"""run.py fit_s_big2 OLD NEW.

Round 5 Kingsmere realism pass: THE BIG THINGS —
1. Glass office towers & lobbies (proud 8 cm mullions, 1.4 x 2.4 m pane grid, lobby doors/canopy,
   architectural plant tubs & corporate name boards).
2. Cranes & straddle carriers (flanged plate girders with stiffeners/bolts, lattice bracing,
   caged ladders with hoops, walkways with rails, sheaves & multi-part hoist ropes, glazed cab,
   bogies with rail wheels, invented fleet numbers).
3. Container ship & shipping containers (slightly dished 2 x 6 m hull plates, scuppers/hawsepipes,
   draught marks, upgraded superstructure/lifeboats/rails, bow-to-bollard mooring hawsers,
   real 3.6 cm 3D corrugated container walls on LOD0, corner castings, locking bars, stack jitter).
4. Quay apron & yards (pallets, timber dunnage, wheel stops, yard bollards, galvanized mesh gas cage
   with painted cylinders, weathered steel skip, parked 1990s counterbalance forklift truck).
5. Warehouses, Market Hall & Station (1.5 x 1.9 m cast-iron windows set back 12 cm, stone dressings,
   hoist beam & pulley over yard, cast-iron downpipes, copper dome standing seams, raised gilt
   letters with dark extruded 3D sides).

Idempotent from m11b/out. Appends +1 texture layer ('big2_sheet', 1024x1024, +2.88 MB) to city.tex,
compacts VERT/INDX via np.unique, keeps total triangle delta <= +400,000, preserves all existing
BODY/HOLD/LADR/PLAT/PRSM/DOOR/ROOM geometry, appends BODY/PART only for new ground-level props,
and writes atomically via .new + os.replace.
"""
from collections import Counter
import json
import math
import os
from pathlib import Path
from random import Random
import struct
import sys
import time

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from scipy.ndimage import distance_transform_edt, gaussian_filter

import bodies
import boats
import facade
import kit
from kit import Hole, Kit, M, arch, disc, rect, rgb
from mesh import FRAME, PAINT, TRIM, VERTEX, WALL, Mesh

S = 1024.0
WHITE = 0xFFFFFFFF
PREFIX = 'big2_'

MESH = np.dtype([
    ('c', '<3f4'), ('r', '<f4'), ('scale', '<f4'), ('base', '<u4'),
    ('first', '<3u4'), ('count', '<3u4'), ('near', '<3f4'), ('flags', '<u4'),
])
THING = np.dtype([
    ('p', '<3f4'), ('yaw', '<u2'), ('scale', '<u2'),
    ('mesh', '<u4'), ('tint', '<u4'), ('seed', '<u4'), ('far', '<f4'),
])
CHNK = np.dtype([
    ('c', '<3f4'), ('r', '<f4'), ('mesh', '<u4'), ('things', '<2u4'),
    ('low', '<f4'), ('high', '<f4'), ('cells', '<2u4'), ('pad', '<u4'),
])
FACADE = np.dtype([
    ('o', '<3f4'), ('along', '<2f4'), ('cell', '<2f4'),
    ('cols', '<u2'), ('rows', '<u2'), ('grid', '<u4'), ('mats', '4u1'),
    ('wall', '<u4'), ('trim', '<u4'), ('paint', '<u4'), ('frame', '<u4'),
    ('seed', '<u4'), ('chunk', '<u4'),
])
W4 = np.array([0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64], dtype=np.float32)

ART_DIR = Path('build/street/job_s_cx_objects/art')
FONT_DIR = Path('build/fonts')

# Quiet, salt-weathered 1990s container colours (AABBGGRR via rgb(r,g,b))
QUIET_BOXES = [
    rgb(138, 56, 44),   # weathered marine oxide red
    rgb(54, 82, 108),   # faded slate blue
    rgb(56, 92, 72),    # dull pine green
    rgb(154, 124, 66),  # dusty ochre
    rgb(142, 144, 138), # chalky light grey
    rgb(112, 48, 44),   # dark rust burgundy
    rgb(162, 154, 136), # faded bone cream
    rgb(158, 92, 46),   # oxidised burnt orange
    rgb(84, 78, 74),    # weathered charcoal brown
    rgb(48, 98, 102),   # faded sea teal
]

P, G = 'plating', 'gloss'
BLACK = boats.BLACK
GREY = boats.GREY
WHITE_C = boats.WHITE
NAVY = boats.NAVY
ORANGE = boats.ORANGE
YELLOW = rgb(206, 158, 42)  # realistic weathered industrial yellow
SEA_BLUE = rgb(72, 104, 132)
DARK_IRON = rgb(34, 36, 38)


# ---------------------------------------------------------------------------------------------------- utilities
def mix32(x):
    x = int(x) & 0xFFFFFFFF
    x ^= (x >> 16)
    x = (x * 0x7FEB352D) & 0xFFFFFFFF
    x ^= (x >> 15)
    x = (x * 0x846CA68B) & 0xFFFFFFFF
    return (x ^ (x >> 16)) & 0xFFFFFFFF


def load_trc(path):
    raw = Path(path).read_bytes()
    if raw[:8] != b'TRCITY01':
        raise SystemExit('not a city: ' + str(path))
    head = list(struct.unpack_from('<6I', raw, 8))
    order, sec = [], {}
    for i in range(head[0]):
        tag, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32 + 24 * i)
        order.append((tag, stride))
        sec[tag] = raw[at:at + size]
    return head, order, sec


def save_trc(path, head, order, sec):
    head[0] = len(order)
    pos, table, body = 32 + 24 * len(order), b'', []
    for tag, stride in order:
        pos = (pos + 15) & ~15
        table += struct.pack('<4sIQQ', tag, stride, pos, len(sec[tag]))
        body.append((pos, sec[tag]))
        pos += len(sec[tag])
    tmp = str(path) + '.new'
    with open(tmp, 'wb') as f:
        f.write(struct.pack('<8s6I', b'TRCITY01', *head) + table)
        for p, data in body:
            f.write(b'\0' * (p - f.tell()))
            f.write(data)
    os.replace(tmp, str(path))


def ground_fn(sec):
    size = int(math.isqrt(len(sec[b'HGHT']) // 2)) - 1
    hill = np.frombuffer(sec[b'HGHT'], '<i2').reshape(size + 1, size + 1)
    s_side = int(math.isqrt(len(sec[b'SURF'])))
    surf = np.frombuffer(sec[b'SURF'], 'u1').reshape(s_side, s_side)

    def query(x, z):
        gx = float(np.clip(x / 512.0, 0.0, size - 0.001))
        gz = float(np.clip(z / 512.0, 0.0, size - 0.001))
        i, j = int(gx), int(gz)
        a, b = gx - i, gz - j
        h = ((1.0 - a) * hill[i, j] + a * hill[i + 1, j]) * (1.0 - b) + \
            ((1.0 - a) * hill[i, j + 1] + a * hill[i + 1, j + 1]) * b
        sf = int(surf[min(s_side - 1, int(x // 256)), min(s_side - 1, int(z // 256))])
        return h - 6.0 * (sf & 8), sf
    return query


def _font(names, size):
    for n in names:
        p = FONT_DIR / n
        if p.exists():
            return ImageFont.truetype(str(p), size)
    for n in ('VeraBd.ttf', 'Vera.ttf', 'VeraBI.ttf'):
        p = FONT_DIR / n
        if p.exists():
            return ImageFont.truetype(str(p), size)
    try:
        return ImageFont.load_default(size=size)
    except TypeError:
        return ImageFont.load_default()


def _fit_font(draw, text, names, start_size, max_w, min_size=14):
    sz = start_size
    while sz >= min_size:
        f = _font(names, sz)
        bb = draw.textbbox((0, 0), text, font=f)
        if (bb[2] - bb[0]) <= max_w:
            return f, bb
        sz -= 2
    f = _font(names, min_size)
    return f, draw.textbbox((0, 0), text, font=f)


def bleed_alpha_rgb(rgba_u8, thresh=16):
    arr = rgba_u8.copy()
    solid = arr[..., 3] > thresh
    if solid.all() or not solid.any():
        return arr
    _, idx = distance_transform_edt(~solid, return_indices=True)
    arr[~solid, :3] = arr[idx[0, ~solid], idx[1, ~solid], :3]
    return arr


def height_to_shape(h, strength=1.6, rough=0.78, ao=None):
    dx = np.gradient(h, axis=1) * strength
    dy = np.gradient(h, axis=0) * strength
    inv = 1.0 / np.sqrt(dx * dx + dy * dy + 1.0)
    nx = np.clip(0.5 - dx * inv * 0.5, 0.0, 1.0)
    ny = np.clip(0.5 + dy * inv * 0.5, 0.0, 1.0)
    r_arr = np.broadcast_to(np.asarray(rough, np.float32), h.shape)
    if ao is None:
        ao_arr = np.clip(1.0 - 0.5 * np.clip(gaussian_filter(h, 3.0) - h, 0.0, 1.0), 0.35, 1.0)
    else:
        ao_arr = np.broadcast_to(np.asarray(ao, np.float32), h.shape)
    out = np.dstack([nx, ny, np.clip(r_arr, 0.04, 1.0), np.clip(ao_arr, 0.1, 1.0)])
    return np.clip(out * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8)


def _bc7_mode6_level(rgba_u8):
    h, w, _ = rgba_u8.shape
    pw, ph = (w + 3) & ~3, (h + 3) & ~3
    if pw != w or ph != h:
        pad = np.empty((ph, pw, 4), np.uint8)
        pad[:h, :w] = rgba_u8
        if pw > w:
            pad[:h, w:] = rgba_u8[:, w - 1:w]
        if ph > h:
            pad[h:, :] = pad[h - 1:h, :]
        rgba_u8 = pad
    bh, bw = ph // 4, pw // 4
    px = rgba_u8.reshape(bh, 4, bw, 4, 4).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 4).astype(np.float32)
    nb = px.shape[0]
    lo, hi, mu = px.min(axis=1), px.max(axis=1), px.mean(axis=1, keepdims=True)
    d = px - mu
    axis = hi - lo
    norm = np.linalg.norm(axis, axis=1, keepdims=True)
    axis = np.where(norm > 1e-4, axis / np.maximum(norm, 1e-4), np.array([1., 1., 1., 0.], np.float32))
    cov = np.einsum('bpi,bpj->bij', d, d)
    for _ in range(3):
        nxt = np.einsum('bij,bj->bi', cov, axis)
        nn = np.linalg.norm(nxt, axis=1, keepdims=True)
        axis = np.where(nn > 1e-4, nxt / np.maximum(nn, 1e-4), axis)
    proj = np.einsum('bpi,bi->bp', d, axis)
    pmin, pmax = proj.min(axis=1, keepdims=True), proj.max(axis=1, keepdims=True)
    span = np.maximum(pmax - pmin, 1e-4)
    c0 = np.clip(mu[:, 0, :] + pmin * axis, 0.0, 255.0)
    c1 = np.clip(mu[:, 0, :] + pmax * axis, 0.0, 255.0)
    idx = np.clip(np.rint(15.0 * (proj - pmin) / span), 0, 15).astype(np.int32)
    for _ in range(2):
        w1 = W4[idx] / 64.0
        w0 = 1.0 - w1
        a00, a01, a11 = (w0 * w0).sum(axis=1), (w0 * w1).sum(axis=1), (w1 * w1).sum(axis=1)
        det = a00 * a11 - a01 * a01
        r0, r1 = np.einsum('bp,bpc->bc', w0, px), np.einsum('bp,bpc->bc', w1, px)
        good = det > 1e-3
        inv = np.where(good, 1.0 / np.where(good, det, 1.0), 0.0)[:, None]
        nc0 = np.clip((a11[:, None] * r0 - a01[:, None] * r1) * inv, 0.0, 255.0)
        nc1 = np.clip((a00[:, None] * r1 - a01[:, None] * r0) * inv, 0.0, 255.0)
        c0 = np.where(good[:, None], nc0, lo)
        c1 = np.where(good[:, None], nc1, hi)
        vec = c1 - c0
        denom = (vec * vec).sum(axis=1, keepdims=True)
        t = np.where(denom > 1e-4, np.einsum('bpc,bc->bp', px - c0[:, None, :], vec) / np.maximum(denom, 1e-4), 0.0)
        idx = np.clip(np.rint(t * 15.0), 0, 15).astype(np.int32)

    def best_ep(ep):
        q0 = np.clip(np.rint(ep * 0.5), 0, 127).astype(np.int32)
        q1 = np.clip(np.rint((ep - 1.0) * 0.5), 0, 127).astype(np.int32)
        e0 = ((ep - (q0 * 2)) ** 2).sum(axis=1)
        e1 = ((ep - (q1 * 2 + 1)) ** 2).sum(axis=1)
        p = (e1 < e0).astype(np.uint64)
        q = np.where((e1 < e0)[:, None], q1, q0).astype(np.uint64)
        return q, p, (q * 2 + p[:, None]).astype(np.float32)

    q0, p0, rec0 = best_ep(c0)
    q1, p1, rec1 = best_ep(c1)
    vec = rec1 - rec0
    denom = (vec * vec).sum(axis=1, keepdims=True)
    t = np.where(denom > 1e-4, np.einsum('bpc,bc->bp', px - rec0[:, None, :], vec) / np.maximum(denom, 1e-4), 0.0)
    idx = np.clip(np.rint(t * 15.0), 0, 15).astype(np.uint64)
    flip = idx[:, 0] >= 8
    q0_f, q1_f = np.where(flip[:, None], q1, q0), np.where(flip[:, None], q0, q1)
    p0_f, p1_f = np.where(flip, p1, p0), np.where(flip, p0, p1)
    idx = np.where(flip[:, None], 15 - idx, idx)
    lo64 = (
        np.uint64(64)
        | (q0_f[:, 0] << np.uint64(7)) | (q1_f[:, 0] << np.uint64(14))
        | (q0_f[:, 1] << np.uint64(21)) | (q1_f[:, 1] << np.uint64(28))
        | (q0_f[:, 2] << np.uint64(35)) | (q1_f[:, 2] << np.uint64(42))
        | (q0_f[:, 3] << np.uint64(49)) | (q1_f[:, 3] << np.uint64(56))
        | (p0_f << np.uint64(63))
    )
    hi64 = p1_f | (idx[:, 0] << np.uint64(1))
    for k in range(1, 16):
        hi64 |= idx[:, k] << np.uint64(4 * k)
    out = np.empty((nb, 2), dtype='<u8')
    out[:, 0], out[:, 1] = lo64, hi64
    return out.tobytes()


def encode_mips(rgba_u8, srgb, mips_n):
    cur = rgba_u8.astype(np.float32) / 255.0
    has_alpha = float(cur[..., 3].min()) < 0.99
    out = []
    for _ in range(mips_n):
        u8 = np.clip(cur * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8)
        out.append(_bc7_mode6_level(u8))
        if cur.shape[0] == 1 and cur.shape[1] == 1:
            break
        nh, nw = max(1, cur.shape[0] // 2), max(1, cur.shape[1] // 2)
        sy, sx = cur.shape[0] // nh, cur.shape[1] // nw
        if has_alpha:
            a_blk = cur[..., 3].reshape(nh, sy, nw, sx)
            a_ds = a_blk.mean(axis=(1, 3))
            w_blk = np.maximum(a_blk, 1e-4)
            rgb_src = np.power(np.clip(cur[..., :3], 0.0, 1.0), 2.2) if srgb else cur[..., :3]
            rgb_blk = rgb_src.reshape(nh, sy, nw, sx, 3)
            w_sum = w_blk.sum(axis=(1, 3), keepdims=False)[..., None]
            rgb_ds = (rgb_blk * w_blk[..., None]).sum(axis=(1, 3)) / np.maximum(w_sum, 1e-4)
            if srgb:
                rgb_ds = np.power(np.clip(rgb_ds, 0.0, 1.0), 1.0 / 2.2)
            nxt = np.empty((nh, nw, 4), np.float32)
            nxt[..., :3], nxt[..., 3] = rgb_ds, a_ds
            nxt_u8 = bleed_alpha_rgb(np.clip(nxt * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8), thresh=24)
            cur = nxt_u8.astype(np.float32) / 255.0
        else:
            if srgb:
                lin = np.empty_like(cur)
                lin[..., :3] = np.power(np.clip(cur[..., :3], 0.0, 1.0), 2.2)
                lin[..., 3] = cur[..., 3]
                ds = lin.reshape(nh, sy, nw, sx, 4).mean(axis=(1, 3))
                nxt = np.empty_like(ds)
                nxt[..., :3] = np.power(np.clip(ds[..., :3], 0.0, 1.0), 1.0 / 2.2)
                nxt[..., 3] = ds[..., 3]
                cur = nxt
            else:
                cur = cur.reshape(nh, sy, nw, sx, 4).mean(axis=(1, 3))
    return out


def _to_ready(m, bake_ao=True, fine=True):
    """Convert Kit -> AO-baked kit.Ready (in memory, zero temp files), or keep Mesh as-is."""
    if isinstance(m, Kit):
        p, n, mat_a, ao, uv, tri = m.arrays()
        if bake_ao and len(tri) and len(tri) < 85000:
            try:
                ao = kit.lighten(p / M, n, tri, ao, reach=4.5, ground=True, rays=24 if fine else 12)
            except Exception:
                pass
        return kit.Ready((p.astype(np.float32), n.astype(np.float32), mat_a.astype(np.int16),
                          ao.astype(np.float32), uv.astype(np.float64), tri.astype(np.int32)))
    return m


def encode_lods_pair(pair, bake_ao=True):
    m0 = _to_ready(pair[0], bake_ao=bake_ao, fine=True)
    m1 = _to_ready(pair[1], bake_ao=bake_ao, fine=False)
    p0 = m0.arrays()[0]
    p1 = m1.arrays()[0]
    mx = max(float(np.abs(p0).max()) if len(p0) else 1.0,
             float(np.abs(p1).max()) if len(p1) else 1.0)
    scale = max(1.0 / 16.0, mx / 32000.0)
    out = []
    for m in (m0, m1):
        v, t, _ = m.finish(scale)
        out.append((v, t.astype('<u4')))
    return out, scale


def compact_and_replace_meshes(sec, repls, near_overrides=None):
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    vert = np.frombuffer(sec[b'VERT'], VERTEX)
    indx = np.frombuffer(sec[b'INDX'], '<u4')
    near_overrides = near_overrides or {}

    vs, ts = [], []
    nv = ni = 0
    for i, r in enumerate(mesh):
        base = int(r['base'])
        if i in repls:
            lods, sc = repls[i]
            r['scale'] = sc
            size = 0
            pts = []
            for j, (v, t) in enumerate(lods):
                vs.append(v)
                ts.append((t + np.uint32(size)).astype('<u4'))
                r['first'][j] = ni
                r['count'][j] = len(t)
                size += len(v)
                ni += len(t)
                if len(v):
                    pts.append(v['p'].astype(float) * sc)
            for j in range(len(lods), 3):
                r['first'][j] = r['first'][j - 1]
                r['count'][j] = r['count'][j - 1]
            if pts:
                p = np.concatenate(pts)
                r['c'] = (p.min(0) + p.max(0)) * 0.5
                r['r'] = float(np.linalg.norm(p.max(0) - p.min(0)) * 0.5)
            if i in near_overrides:
                r['near'][0] = near_overrides[i] * M
        else:
            spans = list(dict.fromkeys((int(a), int(b)) for a, b in zip(r['first'], r['count']) if b > 0))
            if not spans:
                size = 0
            else:
                used = np.unique(np.concatenate([indx[a:a + b] for a, b in spans]))
                ranges, size = {}, len(used)
                for a, b in spans:
                    ranges[a, b] = ni
                    ts.append(np.searchsorted(used, indx[a:a + b]).astype('<u4'))
                    ni += b
                for j in range(3):
                    a, b = int(r['first'][j]), int(r['count'][j])
                    r['first'][j] = ranges[a, b] if b > 0 else ni
                vs.append(vert[base + used.astype(np.int64)])
        r['base'] = nv
        nv += size

    sec[b'VERT'] = np.concatenate(vs).tobytes()
    sec[b'INDX'] = np.concatenate(ts).tobytes()
    sec[b'MESH'] = mesh.tobytes()


def append_new_props(head, sec, prop_specs):
    """Append new prop meshes with optional BODY/PART specs at the end of BODY/PART."""
    start = head[4]
    rows = np.zeros(len(prop_specs), MESH)
    vout = [sec[b'VERT']]
    iout = [sec[b'INDX']]
    nv = len(sec[b'VERT']) // VERTEX.itemsize
    ni = len(sec[b'INDX']) // 4
    names = []
    body_table = {}
    mesh_map = {}

    for j, (name, m_fine, m_coarse, near_m, far_m, b_spec) in enumerate(prop_specs):
        lods, sc = encode_lods_pair((m_fine, m_coarse))
        row = rows[j]
        row['base'] = base = nv
        pts = []
        for lod, (v, t) in enumerate(lods):
            row['first'][lod] = ni
            row['count'][lod] = len(t)
            vout.append(v.tobytes())
            iout.append((t + np.uint32(nv - base)).tobytes())
            nv += len(v)
            ni += len(t)
            pts.append(v['p'].astype(float) * sc)
        row['first'][2] = row['first'][1]
        row['count'][2] = row['count'][1]
        p = np.concatenate(pts)
        lo, hi = p.min(0), p.max(0)
        row['c'] = (lo + hi) * 0.5
        row['r'] = float(np.linalg.norm(hi - lo) * 0.5)
        row['scale'] = sc
        row['near'] = (near_m * M, far_m * M, 0.0)
        names.append(name)
        mesh_map[name] = (start + j, far_m * M)
        body_table[name] = b_spec

    bodies.TABLE.update({k: v for k, v in body_table.items() if v is not None})
    try:
        shapes = np.zeros(len(names), bodies.BODY)
        parts_list = []
        p_off = len(sec[b'PART']) // bodies.PART.itemsize
        for j, name in enumerate(names):
            b = body_table[name]
            if b is None:
                continue
            s_one, p_one = bodies.tables({name: b})
            s_one['first'] += p_off
            shapes[j] = s_one[0]
            parts_list.append(p_one)
            p_off += len(p_one)
    finally:
        for k in body_table:
            if k in bodies.TABLE:
                del bodies.TABLE[k]

    sec[b'BODY'] += shapes.tobytes()
    if parts_list:
        sec[b'PART'] += np.concatenate(parts_list).tobytes()
    sec[b'VERT'] = b''.join(vout)
    sec[b'INDX'] = b''.join(iout)
    old_mesh = np.frombuffer(sec[b'MESH'], MESH)
    sec[b'MESH'] = np.concatenate([old_mesh[:start], rows, old_mesh[start:]]).tobytes()
    sec[b'PNAM'] += b''.join((n + '\0').encode() for n in names)
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    chunks['mesh'] += len(rows)
    sec[b'CHNK'] = chunks.tobytes()
    head[4] += len(rows)
    return mesh_map


def insert_things(sec, original, additions):
    if not additions:
        sec[b'THNG'] = original.tobytes()
        return np.arange(len(original))
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    extra = np.array(additions, THING)
    cells = np.clip((extra['p'][:, [0, 2]] / 32768.0).astype(int), 0, 15)
    ids = np.repeat(np.arange(256), chunks['things'][:, 1])
    ids = np.r_[ids, np.full(len(original) - len(ids), 256), cells[:, 0] * 16 + cells[:, 1]]
    perm = np.argsort(ids, kind='stable')
    remap = np.argsort(perm)[:len(original)]
    edges = np.searchsorted(ids[perm], np.arange(257))
    chunks['things'] = np.stack((edges[:-1], np.diff(edges)), 1)
    table = np.concatenate((original, extra))[perm]
    assert np.array_equal(table[remap], original)
    meshes = np.frombuffer(sec[b'MESH'], MESH)
    for chunk in chunks:
        i, n = chunk['things']
        if n:
            t = table[i:i + n]
            m = meshes[t['mesh'] & 0xFFFF]
            reach = np.linalg.norm(t['p'] - chunk['c'], axis=1) + (
                np.linalg.norm(m['c'], axis=1) + m['r']
            ) * t['scale'] / 4096.0
            chunk['pad'] = max(int(chunk['pad']), int(np.ceil(reach.max() - chunk['r'])))
    sec[b'THNG'], sec[b'CHNK'] = table.tobytes(), chunks.tobytes()
    for tag, stride, col, bit in ((b'ROOM', 21, -1, 0), (b'HOLD', 12, 10, 1 << 31), (b'CFIT', 1, 0, 0)):
        if tag not in sec:
            continue
        data = np.frombuffer(sec[tag], '<u4').copy().reshape(-1, stride)
        refs = data[:, col]
        active = (refs >= bit) & (refs != 0xFFFFFFFF)
        old_i = refs[active] - bit
        refs[active] = remap[old_i] + bit
        assert np.array_equal(table[refs[active] - bit], original[old_i])
        sec[tag] = data.tobytes()
    return remap


def make_thing(p, yaw_deg, mesh_idx, far, tint=WHITE, seed=0, scale=1.0):
    t = np.zeros(1, THING)[0]
    t['p'] = p
    t['yaw'] = int(round((yaw_deg % 360.0) * 65536.0 / 360.0)) & 0xFFFF
    t['scale'] = int(round(scale * 4096.0))
    t['mesh'] = mesh_idx
    t['tint'] = tint
    t['seed'] = seed & 0xFFFFFFFF
    t['far'] = far
    return t


def _quad_rev(q):
    """Reverse quad facing normal while keeping bottom/top and left-to-right UV upright."""
    return [q[1], q[0], q[3], q[2]]


# ---------------------------------------------------------------------------------------------------- Texture Atlas (+1 layer: big2_sheet)
def make_big2_sheet():
    """Single 1024x1024 RGBA atlas + shape map for big2 container logos, warehouse ghost signs,
    real skip/pallet/gas-bottle art, office tower directory boards, and crane/forklift plates."""
    col = Image.new('RGBA', (1024, 1024), (0, 0, 0, 0))
    shp = np.zeros((1024, 1024, 4), np.uint8)
    shp[..., 0] = 128
    shp[..., 1] = 128
    shp[..., 2] = 195
    shp[..., 3] = 255

    # Row 0 (y=0..256): 8 bold invented shipping-line container stencils (512x64 each, 2x supersampled)
    lines = [
        ('MERIDIAN LINE',   'MRDU 482190 6', (240, 236, 224)),
        ('NORTH SEA',       'NSCL 219405 3', (244, 226, 170)),
        ('ALDER CARGO',     'ALDU 704318 9', (238, 240, 236)),
        ('KINGSMERE',       'KMSU 331842 1', (242, 232, 200)),
        ('EASTCOAST',       'ECLU 590214 7', (238, 240, 236)),
        ('SOLENT LINE',     'SLFU 847620 4', (244, 234, 190)),
        ('HUMBER PORT',     'HMRU 163954 2', (240, 238, 228)),
        ('TYNE FREIGHT',    'TNFU 625071 8', (242, 238, 226)),
    ]
    f_test = _font(['VeraBd.ttf'], 64)
    assert f_test.getbbox('A')[3] >= 36, f'TrueType font failed to load from {FONT_DIR}!'
    for idx, (brand, code, rgb_c) in enumerate(lines):
        tile = Image.new('RGBA', (1024, 128), (0, 0, 0, 0))
        d = ImageDraw.Draw(tile)
        # Bold solid maritime chevron emblem + crisp auto-fitted brand name + clean ISO reporting code right
        d.polygon([(16, 98), (48, 24), (80, 98), (64, 98), (48, 60), (32, 98)], fill=(*rgb_c, 242))
        f_b, bb_b = _fit_font(d, brand, ['VeraBd.ttf'], 68, 595)
        bh = bb_b[3] - bb_b[1]
        d.text((96, (128 - bh) / 2 - bb_b[1]), brand, font=f_b, fill=(*rgb_c, 246))
        f_c, _ = _fit_font(d, code, ['VeraBd.ttf'], 30, 290)
        d.text((714, 22), code, font=f_c, fill=(*rgb_c, 240))
        f_c2, _ = _fit_font(d, '22G1  MAX 30T', ['Vera.ttf'], 24, 290)
        d.text((716, 70), '22G1  MAX 30T', font=f_c2, fill=(*rgb_c, 215))
        tile_sm = tile.resize((512, 64), Image.LANCZOS)
        x0, y0 = (idx % 2) * 512, (idx // 2) * 64
        col.paste(tile_sm, (x0, y0))

    # Row 1 (y=256..512): 4 bold Victorian brick warehouse frieze ghost signs (512x128 each, 2x supersampled)
    ware_signs = [
        ('ALDER & CO. - WHARFINGERS', 'BONDED STORAGE & LIGHTERMEN   EST. 1884'),
        ('KINGSMERE BONDED WAREHOUSES', 'TEA  -  GRAIN  -  TIMBER  -  GENERAL GOODS'),
        ('MARSH & SONS - CORN MERCHANTS', 'NORTH QUAY GRANARY & FLOUR MILLERS'),
        ('EAST QUAY STEAM SHIPPING CO.', 'WHARFINGERS  -  CARGO & STORAGE'),
    ]
    for idx, (l1, l2) in enumerate(ware_signs):
        tile = Image.new('RGBA', (1024, 256), (0, 0, 0, 0))
        d = ImageDraw.Draw(tile)
        cream = (236, 224, 194, 244)
        ochre = (224, 204, 158, 232)
        f1, bb1 = _fit_font(d, l1, ['VeraBd.ttf'], 64, 956)
        tw1 = bb1[2] - bb1[0]
        d.text((512 - tw1 / 2 - bb1[0], 30 - bb1[1]), l1, font=f1, fill=cream)
        d.line([(44, 128), (980, 128)], fill=(224, 208, 170, 210), width=5)
        f2, bb2 = _fit_font(d, l2, ['VeraBd.ttf'], 36, 940)
        tw2 = bb2[2] - bb2[0]
        d.text((512 - tw2 / 2 - bb2[0], 150 - bb2[1]), l2, font=f2, fill=ochre)
        tile_sm = tile.resize((512, 128), Image.LANCZOS)
        x0, y0 = (idx % 2) * 512, 256 + (idx // 2) * 128
        col.paste(tile_sm, (x0, y0))

    # Row 2 (y=512..768): Real photographic textures from job_s_cx_objects/art
    def paste_art(fname, box_dst, crop_frac=(0.06, 0.14, 0.94, 0.96), rough=0.76, strength=1.5, brighten=1.0):
        p = ART_DIR / fname
        w_d, h_d = box_dst[2] - box_dst[0], box_dst[3] - box_dst[1]
        if p.exists():
            im = Image.open(p).convert('RGBA')
            iw, ih = im.size
            im = im.crop((int(iw * crop_frac[0]), int(ih * crop_frac[1]),
                          int(iw * crop_frac[2]), int(ih * crop_frac[3])))
            im = im.resize((w_d, h_d), Image.LANCZOS)
            arr = np.array(im, np.uint8)
            if brighten != 1.0:
                arr[..., :3] = np.clip(arr[..., :3].astype(np.float32) * brighten, 0, 255).astype(np.uint8)
            arr[..., 3] = 255
            col.paste(Image.fromarray(arr, 'RGBA'), (box_dst[0], box_dst[1]))
            gray = (0.299 * arr[..., 0] + 0.587 * arr[..., 1] + 0.114 * arr[..., 2]).astype(np.float32) / 255.0
            shp[box_dst[1]:box_dst[3], box_dst[0]:box_dst[2]] = height_to_shape(gray, strength=strength, rough=rough)
        else:
            d = ImageDraw.Draw(col)
            d.rectangle(box_dst, fill=(175, 142, 48, 255))

    paste_art('skip_yellow_s.png', (0, 512, 512, 768), (0.10, 0.18, 0.90, 0.92), rough=0.70, strength=2.0, brighten=1.22)
    paste_art('pallet_top_f.png',  (512, 512, 768, 768), (0.02, 0.02, 0.98, 0.98), rough=0.88, strength=2.2)
    paste_art('gas_bottle_f.png',  (768, 512, 1024, 768), (0.08, 0.28, 0.92, 0.94), rough=0.64, strength=1.7)
    paste_art('skip_yellow_f.png', (0, 896, 512, 1024), (0.12, 0.16, 0.88, 0.92), rough=0.70, strength=2.0, brighten=1.22)

    # Row 3 top-left (0..512, 768..896): 2 tall bold corporate office tower directory boards (256x128 each)
    boards = [
        ('ONE MERIDIAN PLACE', 'THE DRUM  ·  RECEPTION', [
            'G    RECEPTION & ATRIUM',
            '1-4  HARGREAVES MARINE',
            '5-10 ALDER & WEBB SURVEYORS',
            '11+  KINGSMERE EXCHANGE',
        ]),
        ('MERIDIAN QUAY HOUSE', 'OFFICES & EXCHANGE', [
            'G    RECEPTION & POST',
            '1-6  EAST COAST FREIGHT',
            '7-12 SOLENT MARITIME',
            '14+  NORTH SEA ASSURANCE',
        ]),
    ]
    for bi, (title, sub, rows_t) in enumerate(boards):
        tile = Image.new('RGBA', (512, 256), (34, 44, 54, 255))
        d = ImageDraw.Draw(tile)
        d.rectangle([4, 4, 508, 252], outline=(218, 224, 228, 255), width=5)
        d.rectangle([10, 10, 502, 86], fill=(18, 28, 40, 255))
        ft, bbt = _fit_font(d, title, ['VeraBd.ttf'], 36, 464)
        d.text((22, 16 - bbt[1]), title, font=ft, fill=(248, 250, 250, 255))
        fs, bbs = _fit_font(d, sub, ['VeraBd.ttf'], 20, 464)
        d.text((24, 56 - bbs[1]), sub, font=fs, fill=(224, 200, 132, 255))
        y = 98
        for ln in rows_t:
            fr, bbr = _fit_font(d, ln, ['VeraBd.ttf'], 24, 464)
            d.text((22, y - bbr[1]), ln, font=fr, fill=(238, 242, 244, 255))
            d.line([(20, y + 30), (492, y + 30)], fill=(96, 112, 128, 255), width=1)
            y += 37
        tile_sm = tile.resize((256, 128), Image.LANCZOS)
        col.paste(tile_sm, (bi * 256, 768))
        shp[768:896, bi * 256:(bi + 1) * 256, 2] = 92

    # Row 3 top-right (512..1024, 768..896): 2 bold crane/straddle fleet plates (256x128 each)
    for fi, (code, sub) in enumerate((('KPA 04', 'SWL 40 TONNES'), ('SC 07', 'KINGSMERE PORT'))):
        tile = Image.new('RGBA', (512, 256), (52, 76, 100, 255) if fi == 0 else (196, 148, 36, 255))
        d = ImageDraw.Draw(tile)
        d.rectangle([4, 4, 508, 252], outline=(28, 34, 40, 255), width=6)
        # Yellow/black diagonal hazard bar along bottom
        if fi == 0:
            d.rectangle([4, 206, 508, 252], fill=(208, 160, 38, 255))
        for hx in range(-64, 576, 48):
            d.polygon([(hx, 208), (hx + 24, 208), (hx + 44, 256), (hx + 20, 256)], fill=(24, 24, 24, 255))
        d.rectangle([0, 204, 512, 210], fill=(22, 22, 22, 255))
        fg = (242, 240, 232, 255) if fi == 0 else (20, 20, 20, 255)
        f_big, bb = _fit_font(d, code, ['VeraBd.ttf'], 116, 464)
        d.text((256 - (bb[2] - bb[0]) / 2 - bb[0], 18 - bb[1]), code, font=f_big, fill=fg)
        f_sub, bb2 = _fit_font(d, sub, ['VeraBd.ttf'], 36, 464)
        d.text((256 - (bb2[2] - bb2[0]) / 2 - bb2[0], 148 - bb2[1]), sub, font=f_sub, fill=fg)
        tile_sm = tile.resize((256, 128), Image.LANCZOS)
        col.paste(tile_sm, (512 + fi * 256, 768))
        shp[768:896, 512 + fi * 256:512 + (fi + 1) * 256, 2] = 175

    # Row 3 bottom-right (512..1024, 896..1024): hazard sign & forklift livery plate
    # Gas cage placard (512..768, 896..1024)
    tile_g = Image.new('RGBA', (512, 256), (196, 158, 34, 255))
    d = ImageDraw.Draw(tile_g)
    d.rectangle([10, 10, 502, 246], outline=(24, 24, 24, 255), width=10)
    d.rectangle([22, 22, 490, 96], fill=(168, 32, 26, 255))
    fg1, bbg1 = _fit_font(d, 'FLAMMABLE GAS', ['VeraBd.ttf'], 44, 444)
    d.text((256 - (bbg1[2] - bbg1[0]) / 2 - bbg1[0], 38 - bbg1[1]), 'FLAMMABLE GAS', font=fg1, fill=(242, 238, 228, 255))
    fg2, bbg2 = _fit_font(d, 'HIGHLY INFLAMMABLE', ['VeraBd.ttf'], 32, 444)
    d.text((256 - (bbg2[2] - bbg2[0]) / 2 - bbg2[0], 122 - bbg2[1]), 'HIGHLY INFLAMMABLE', font=fg2, fill=(22, 22, 22, 255))
    fg3, bbg3 = _fit_font(d, 'NO SMOKING - NO NAKED LIGHTS', ['VeraBd.ttf'], 22, 444)
    d.text((256 - (bbg3[2] - bbg3[0]) / 2 - bbg3[0], 178 - bbg3[1]), 'NO SMOKING - NO NAKED LIGHTS', font=fg3, fill=(22, 22, 22, 255))
    col.paste(tile_g.resize((256, 128), Image.LANCZOS), (512, 896))

    # Forklift side counterweight badge (768..1024, 896..1024)
    tile_f = Image.new('RGBA', (512, 256), (176, 92, 30, 255))
    d = ImageDraw.Draw(tile_f)
    d.rectangle([0, 172, 512, 256], fill=(32, 32, 34, 255))
    ff1, bbf1 = _fit_font(d, 'LIFT-KING 3000', ['VeraBd.ttf'], 52, 456)
    d.text((256 - (bbf1[2] - bbf1[0]) / 2 - bbf1[0], 46 - bbf1[1]), 'LIFT-KING 3000', font=ff1, fill=(236, 228, 208, 255))
    ff2, bbf2 = _fit_font(d, 'KINGSMERE CARGO HANDLING', ['VeraBd.ttf'], 24, 456)
    d.text((256 - (bbf2[2] - bbf2[0]) / 2 - bbf2[0], 122 - bbf2[1]), 'KINGSMERE CARGO HANDLING', font=ff2, fill=(22, 22, 22, 255))
    col.paste(tile_f.resize((256, 128), Image.LANCZOS), (768, 896))

    col_u8 = np.array(col, np.uint8)
    # Alpha bleed transparent rows 0..512 so mipmaps never get dark halos
    col_u8[0:512, :] = bleed_alpha_rgb(col_u8[0:512, :], thresh=16)
    return col_u8, shp


def refit_city_tex(old_tex, new_tex, sec):
    """Append 1 new 1024x1024 layer 'big2_sheet' (+2.88 MB) to city.tex cleanly."""
    raw = Path(old_tex).read_bytes()
    head = list(struct.unpack_from('<8I', raw))
    magic, side, n_pic_old, mips, sw, sh, pw, ph = head
    assert magic == 0x58455454 and side == 1024

    mats = sec[b'MATS'].decode().split('\0')[:-1]
    mtab = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8).copy()

    if 'big2_sheet' in mats:
        sheet_mat_idx = mats.index('big2_sheet')
        sheet_layer = int(round(float(mtab[sheet_mat_idx, 0])))
        n_pic_new = n_pic_old
    else:
        sheet_layer = n_pic_old
        n_pic_new = n_pic_old + 1
        row = mtab[mats.index('wares')].copy()
        row[0] = float(sheet_layer)
        row[7] = 32769.0
        mats.append('big2_sheet')
        mtab = np.vstack([mtab, row[None, :]])
        sheet_mat_idx = len(mats) - 1
        sec[b'MATS'] = b''.join(n.encode() + b'\0' for n in mats)
        sec[b'MTAB'] = mtab.astype('<f4').tobytes()

    assert n_pic_new - n_pic_old <= 1, f'Budget exceeded: +{n_pic_new - n_pic_old} layers'
    sh_c, sh_s = make_big2_sheet()
    sh_c_m = encode_mips(sh_c, True, mips)
    sh_s_m = encode_mips(sh_s, False, mips)

    head[2] = n_pic_new
    out, at = [], 32
    for s_mips in (sh_c_m, sh_s_m):
        for m in range(mips):
            bsize = max(1, ((side >> m) + 3) >> 2) ** 2 * 16
            for k in range(n_pic_old):
                if k == sheet_layer:
                    out.append(s_mips[m])
                else:
                    out.append(raw[at + k * bsize:at + (k + 1) * bsize])
            for _ in range(n_pic_old, n_pic_new):
                out.append(s_mips[m])
            at += n_pic_old * bsize
    out.append(raw[at:])

    tmp = str(new_tex) + '.new'
    with open(tmp, 'wb') as f:
        f.write(struct.pack('<8I', *head))
        for chunk in out:
            f.write(chunk)
    os.replace(tmp, str(new_tex))
    delta_mb = (Path(new_tex).stat().st_size - Path(old_tex).stat().st_size) / 1e6
    print(f'city.tex: {n_pic_old} -> {n_pic_new} layers ({delta_mb:+.2f} MB, big2_sheet={sheet_layer}, mat={sheet_mat_idx})', flush=True)
    return mats, sheet_mat_idx


# ---------------------------------------------------------------------------------------------------- Pillar 1: Glass Towers & Lobbies
def make_curtain_module(w, h, spandrel=0.28, mull=35.0, deep=46.0, fin=False, dark='alu'):
    """Glass office module: 2 panes (~1.4 x 2.4 m) in proud 8 cm (35 u) anodised mullions,
    deep shadow-box spandrel, projecting sill drip ledge."""
    def make(fine):
        m = Mesh()
        facade.lining(m, w, h, 24, dark)
        s = h * spandrel
        # Clean dark anodised architectural shadow-box spandrel panel (no rusty steel spots!)
        m.rect(-w / 2, 0, w / 2, s, -14, 'alu', 0.44)
        if fine:
            m.box(-w / 2, 0, -14, w / 2, 18, 10, 'alu', 'blr')
            m.box(-w / 2, s - 22, -14, w / 2, s + 14, deep * 0.85, 'alu', 'blr')
            # Projecting anodised sill drip edge right under the vision glass
            m.extrude([(-14, s - 8), (deep * 0.92, s - 12), (deep * 0.92, s + 8), (-14, s + 12)],
                      -w / 2, w / 2, 'alu', caps=False)
        else:
            m.box(-w / 2, s - 16, -14, w / 2, s + 16, deep * 0.72, 'alu', 'blr')
        # Vision glazing pane (UV 0..1 across cell, matched with big2_office_glass 2-pane split at x=0)
        m.poly([(-w / 2, s, -18), (w / 2, s, -18), (w / 2, h, -18), (-w / 2, h, -18)], 'glass',
               uv=[(0, s / h), (1, s / h), (1, 1), (0, 1)])
        # Proud 8 cm (35 u) anodised vertical mullions at edges AND center (dividing every cell into ~1.4 m panes)
        for x in (-w / 2, 0.0, w / 2):
            x0 = max(x - mull * 0.5, -w / 2)
            x1 = min(x + mull * 0.5, w / 2)
            d = deep * (2.6 if fin and x != 0.0 else 1.0)
            m.box(x0, 0, -18, x1, h, d - 14, dark, 'bdu')
            if fine:
                # Chamfered cap cover plate on face of anodised mullion
                m.box(x0 + 3, 0, d - 14, x1 - 3, h, d - 6, 'alu', 'bdu')
        # Top transom cap at floor slab
        m.box(-w / 2, h - 18, -18, w / 2, h, deep * 0.70 - 14, dark, 'blr')
        if fine:
            # Subtle mid-spandrel transom rail
            m.box(-w / 2, s * 0.5 - 8, -14, w / 2, s * 0.5 + 8, deep * 0.35, dark, 'blr')
        return m
    return make


def make_lobby_module(w, h, doors=False):
    """Upgraded corporate office tower street floor: granite piers, brushed-steel canopy with downlights,
    double automatic glass doors with stainless pull handles, recessed architectural framing."""
    def make(fine):
        m = Mesh()
        facade.lining(m, w, h, 240, 'granite')
        p = 175.0
        for sx in (-1, 1):
            x0, x1 = (-w / 2, -w / 2 + p / 2) if sx < 0 else (w / 2 - p / 2, w / 2)
            m.box(x0, 0, -230, x1, h, 42, 'granite', 'bdu')
            if fine:
                # Brushed stainless corner kick & vertical trim strips on granite piers
                m.box(x0, 0, 40, x1, 95, 50, 'steel', 'bd')
                m.box(x0 + 8, 95, 42, x1 - 8, h - 280, 48, 'alu', 'bdu')
        a, c = -w / 2 + p / 2, w / 2 - p / 2
        # Upper stone/aluminium entablature header
        m.box(a, h - 310, -200, c, h, 28, 'granite', 'bulr')
        m.box(a, h - 335, -195, c, h - 305, 46, 'alu', 'bulr')
        # Tall corporate lobby glazing (uses 'shop' with kind==26 -> big2_office_glass corporate lobby!)
        m.poly([(a, 0, -185), (c, 0, -185), (c, h - 310, -185), (a, h - 310, -185)], 'shop',
               uv=[(0, 0), (1, 0), (1, 0.86), (0, 0.86)])
        # Dark granite threshold plinth
        m.box(a, 0, -195, c, 24, 38, 'granite', 'bd')
        # Proud anodised mullions & door transom bar
        for x in np.linspace(a, c, 4)[1:-1]:
            facade.bar(m, x - 14, 0, x + 14, h - 310, -135, 52, 'alu', fine)
        facade.bar(m, a, 1020, c, 1054, -132, 56, 'alu', fine)
        if doors:
            # Projecting brushed-steel & glass entrance canopy (1.35 m deep) with warm soffit downlights
            m.box(a - 20, 1050, -185, c + 20, 1148, 560, 'steel', 'b')
            m.box(a - 24, 1044, 540, c + 24, 1156, 580, 'alu', 'b')
            if fine:
                # Tension rods supporting canopy from upper pier
                for sx in (-1, 1):
                    tx = sx * (c - 120)
                    m.tube([(tx, 1152, 480), (tx, h - 330, 30)], 9, 'chrome', 6)
                # Recessed warm soffit downlights under canopy
                for lx in (a * 0.45, 0.0, c * 0.45):
                    m.lathe([(32, 1046), (26, 1042), (0, 1041)], 8, 'lamp', (lx, 0, 260), cap=False)
                # Double automatic glass entrance door stiles & vertical tubular stainless pull handles
                m.box(-8, 24, -186, 8, 1020, -155, 'alu', 'bdu')
                for sx in (-1, 1):
                    m.tube([(sx * 48, 390, -142), (sx * 48, 690, -142)], 11, 'chrome', 7)
                    m.box(sx * 48 - 8, 410, -184, sx * 48 + 8, 424, -142, 'chrome')
                    m.box(sx * 48 - 8, 656, -184, sx * 48 + 8, 670, -142, 'chrome')
                # Automatic door radar sensor box above transom
                m.box(-95, 1028, -142, 95, 1056, -108, 'rubber', 'b')
        return m
    return make


def make_tower_planter(fine):
    """Architectural granite square office lobby planter tub (1.05 x 1.05 m) with dense evergreen bush."""
    k = Kit(fine)
    # Tapered honed dark-granite planter tub with rim lip & base plinth
    k.box(-0.46, 0.0, -0.46, 0.46, 0.10, 0.46, 'granite', 'd')
    k.box(-0.52, 0.10, -0.52, 0.52, 0.68, 0.52, 'granite', 'd', bevel=0.02 if fine else 0.0)
    k.box(-0.56, 0.66, -0.56, 0.56, 0.74, 0.56, 'granite', 'd', bevel=0.015 if fine else 0.0)
    k.box(-0.46, 0.62, -0.46, 0.46, 0.69, 0.46, 'soil', 'd')
    # Full lush rounded evergreen boxwood bush filling the granite planter tub cleanly
    k.lathe([(0.0, 0.68), (0.44, 0.76), (0.50, 1.02), (0.44, 1.28), (0.26, 1.44), (0.0, 1.49)],
            12 if fine else 6, 'hedge_privet')
    if fine:
        rng = Random(404)
        for i in range(6):
            a = math.pi * i / 6.0 + rng.uniform(-0.12, 0.12)
            r = 0.52
            ca, sa = math.cos(a) * r, math.sin(a) * r
            k.quads([[( -ca, 0.72, -sa), (ca, 0.72, sa),
                      (ca * 0.88, 1.54, sa * 0.88), (-ca * 0.88, 1.54, -sa * 0.88)]],
                    'leaves', uv=[[(0, 0), (1, 0), (1, 1), (0, 1)]], two=True)
    return k


def make_tower_board(sheet_mat, board_idx, fine):
    """Freestanding brushed-aluminium & dark-enamel corporate office tower directory / name board."""
    k = Kit(fine)
    # Granite base plinth + twin brushed aluminium side columns + dark enamel cabinet
    k.box(-0.74, 0.0, -0.18, 0.74, 0.14, 0.18, 'granite', 'd', bevel=0.02 if fine else 0.0)
    for sx in (-1, 1):
        k.box(sx * 0.64 - 0.06, 0.14, -0.10, sx * 0.64 + 0.06, 2.18, 0.10, 'alu', 'd')
    k.box(-0.62, 0.42, -0.07, 0.62, 2.12, 0.07, (G, rgb(32, 36, 40)), 'd')
    k.box(-0.70, 2.12, -0.11, 0.70, 2.22, 0.11, 'alu', 'd')
    # UV-mapped corporate directory face filling the monolith cleanly (0.72..2.06 m, zero empty black void!)
    u0, u1 = board_idx * 0.25 + 0.004, (board_idx + 1) * 0.25 - 0.004
    v0, v1 = 0.754, 0.871
    # Note: mesh_fs samples texture(tColour, vec3(v_uv.x, 1.-v_uv.y, layer)) -> invert V!
    uv_front = [(u0, 1.0 - v1), (u1, 1.0 - v1), (u1, 1.0 - v0), (u0, 1.0 - v0)]
    k.poly([(-0.58, 0.74, 0.074), (0.58, 0.74, 0.074), (0.58, 2.06, 0.074), (-0.58, 2.06, 0.074)],
           sheet_mat, uv=uv_front)
    k.poly([(0.58, 0.74, -0.074), (-0.58, 0.74, -0.074), (-0.58, 2.06, -0.074), (0.58, 2.06, -0.074)],
           sheet_mat, uv=uv_front)
    return k


# ---------------------------------------------------------------------------------------------------- Pillar 2: Cranes & Straddle Carriers
def _add_plate_girder(k, x0, y0, z0, x1, y1, z1, mat, axis='x', fl_over=0.10, fl_t=0.10, stiff_step=2.2, fine=True):
    """Real flanged steel box/I plate girder with recessed web, protruding flange plates & vertical stiffeners."""
    if not fine:
        k.box(x0, y0, z0, x1, y1, z1, mat)
        return
    if axis == 'x':
        # Horizontal girder along X: web recessed in Z, proud top & bottom flange plates
        k.box(x0, y0 + fl_t, z0 + fl_over, x1, y1 - fl_t, z1 - fl_over, mat)
        k.box(x0, y0, z0, x1, y0 + fl_t, z1, mat)
        k.box(x0, y1 - fl_t, z0, x1, y1, z1, mat)
        n = max(2, int((x1 - x0) / stiff_step))
        xs = np.linspace(x0 + 0.35, x1 - 0.35, n)
        k.boxes(np.stack([xs - 0.04, np.full(n, y0 + fl_t), np.full(n, z0 + 0.01),
                          xs + 0.04, np.full(n, y1 - fl_t), np.full(n, z1 - 0.01)], 1), mat)
    elif axis == 'z':
        # Horizontal girder along Z: web recessed in X, proud top & bottom flange plates
        k.box(x0 + fl_over, y0 + fl_t, z0, x1 - fl_over, y1 - fl_t, z1, mat)
        k.box(x0, y0, z0, x1, y0 + fl_t, z1, mat)
        k.box(x0, y1 - fl_t, z0, x1, y1, z1, mat)
        n = max(2, int((z1 - z0) / stiff_step))
        zs = np.linspace(z0 + 0.35, z1 - 0.35, n)
        k.boxes(np.stack([np.full(n, x0 + 0.01), np.full(n, y0 + fl_t), zs - 0.04,
                          np.full(n, x1 - 0.01), np.full(n, y1 - fl_t), zs + 0.04], 1), mat)
    else:
        # Vertical leg/column along Y: recessed web in Z, proud X flanges + horizontal diaphragm stiffeners
        k.box(x0, y0, z0 + fl_over, x1, y1, z1 - fl_over, mat, 'ud')
        k.box(x0 - fl_over * 0.5, y0, z0, x0 + fl_t, y1, z1, mat, 'ud')
        k.box(x1 - fl_t, y0, z0, x1 + fl_over * 0.5, y1, z1, mat, 'ud')
        n = max(2, int((y1 - y0) / stiff_step))
        ys = np.linspace(y0 + 1.0, y1 - 1.0, n)
        k.boxes(np.stack([np.full(n, x0 - fl_over * 0.3), ys - 0.05, np.full(n, z0 - 0.02),
                          np.full(n, x1 + fl_over * 0.3), ys + 0.05, np.full(n, z1 + 0.02)], 1), mat)


def _add_caged_ladder(k, x, y0, y1, z, facing='z+', mat='steel', fine=True):
    """Vertical steel access ladder with rungs and circular safety cage hoops (r=0.38 m every 1.15 m)."""
    dx, dz = (0.0, 1.0) if facing == 'z+' else (0.0, -1.0) if facing == 'z-' else (1.0, 0.0) if facing == 'x+' else (-1.0, 0.0)
    tx, tz = -dz, dx
    # Twin side stringers
    for s in (-0.21, 0.21):
        k.bars([(x + tx * s, y0, z + tz * s)], [(x + tx * s, y1, z + tz * s)], 0.045, mat)
    # Rungs every 0.32 m (or 0.64 m coarse)
    step = 0.34 if fine else 0.85
    ys = np.arange(y0 + 0.28, y1 - 0.15, step)
    if len(ys):
        a = np.stack([np.full(len(ys), x - tx * 0.21), ys, np.full(len(ys), z - tz * 0.21)], 1)
        b = np.stack([np.full(len(ys), x + tx * 0.21), ys, np.full(len(ys), z + tz * 0.21)], 1)
        k.bars(a, b, 0.024, mat)
    if not fine:
        return
    # Safety hoops starting at y0 + 2.3 m up to y1 + 0.9 m
    r = 0.38
    cx, cz = x + dx * r, z + dz * r
    ang = np.linspace(-math.pi * 0.62, math.pi * 0.62, 9)
    for yh in np.arange(y0 + 2.3, y1 + 0.85, 1.15):
        pts = [(cx + (dx * math.cos(a) + tx * math.sin(a)) * r,
                yh,
                cz + (dz * math.cos(a) + tz * math.sin(a)) * r) for a in ang]
        k.line(pts, 0.032, mat, 0.022)
    # 3 vertical cage safety straps
    for a in (-math.pi * 0.38, 0.0, math.pi * 0.38):
        px = cx + (dx * math.cos(a) + tx * math.sin(a)) * r
        pz = cz + (dz * math.cos(a) + tz * math.sin(a)) * r
        k.bars([(px, y0 + 2.3, pz)], [(px, y1 + 0.85, pz)], 0.024, mat)


def _add_sheave(k, x, y, z, r=0.42, axis='x', mat='steel', fine=True):
    """Grooved steel crane sheave pulley wheel."""
    if axis == 'x':
        with k.at(x, y, z, 0, 0, 90):
            k.lathe([(r, -0.07), (r, -0.03), (r * 0.86, 0.0), (r, 0.03), (r, 0.07), (0.08, 0.08), (0.0, 0.08)],
                    12 if fine else 6, mat)
    else:
        with k.at(x, y, z, 90, 0, 90):
            k.lathe([(r, -0.07), (r, -0.03), (r * 0.86, 0.0), (r, 0.03), (r, 0.07), (0.08, 0.08), (0.0, 0.08)],
                    12 if fine else 6, mat)


def make_upgraded_gantry(sheet_mat, load=True, fine=True):
    """Upgraded 50 m container gantry crane: flanged plate girders with stiffeners & splice plates,
    lattice bracing, caged ladders with hoops, walkways with rails, sheaves & 8-part hoist ropes,
    glazed cab with mullions, detailed 8-wheel rail bogies, invented number plate."""
    k = Kit(fine)
    zf, zb, w, y0, yg = -3.0, -21.0, 8.2, 1.6, 31.0
    dark, white, yel = (G, BLACK), (P, WHITE_C), (G, YELLOW)
    steel_d = (P, rgb(64, 70, 76))

    # 1. Rail bogies & flanged plate-girder legs, sill beams, portal beams
    for z in (zf, zb):
        for x in (-w, w):
            _add_plate_girder(k, x - 0.78, y0 + 1.0, z - 0.78, x + 0.78, yg - 1.0, z + 0.78,
                              P, axis='y', fl_over=0.12, fl_t=0.11, stiff_step=2.6, fine=fine)
            # 4 twin-wheel articulated steel rail bogie trucks seated cleanly on the recessed rail
            for i in range(4):
                bx = x - 3.0 + i * 1.60
                k.box(bx, 0.42, z - 0.46, bx + 1.32, 1.18, z + 0.46, dark, 'd')
                if fine:
                    # Bogie equalizer rocker bar & storm rail sweep bumper
                    k.box(bx - 0.08, 0.24, z - 0.36, bx + 1.40, 0.44, z + 0.36, steel_d)
                    for d in (0.30, 1.02):
                        with k.at(bx + d, 0.36, z, 0, 90, 0):
                            k.lathe([(0.36, -0.14), (0.36, -0.10), (0.32, -0.09), (0.32, 0.09),
                                     (0.36, 0.10), (0.36, 0.14), (0.12, 0.15), (0.0, 0.15)], 10, 'steel')
                else:
                    k.box(bx + 0.2, 0.06, z - 0.22, bx + 1.1, 0.48, z + 0.22, 'steel')
            # Bolted bogie bolster & equalizer beam
            _add_plate_girder(k, x - 3.35, 1.16, z - 0.62, x + 3.35, 1.82, z + 0.62, P, axis='x', fl_over=0.08, fl_t=0.08, stiff_step=1.6, fine=fine)
        # Main sill beam & upper portal beam as flanged plate girders with vertical web stiffeners
        _add_plate_girder(k, -w - 1.1, y0 + 0.22, z - 0.82, w + 1.1, y0 + 1.78, z + 0.82, P, axis='x', fl_over=0.11, fl_t=0.11, stiff_step=2.1, fine=fine)
        _add_plate_girder(k, -w - 0.7, yg - 2.65, z - 0.82, w + 0.7, yg - 0.88, z + 0.82, P, axis='x', fl_over=0.11, fl_t=0.11, stiff_step=2.1, fine=fine)
        _add_plate_girder(k, -w, 13.15, z - 0.54, w, 14.45, z + 0.54, P, axis='x', fl_over=0.09, fl_t=0.09, stiff_step=2.2, fine=fine)
        # Corner bolted gusset knee plates at portal junctions
        if fine:
            for sx in (-1, 1):
                for yc in (13.15, yg - 2.65):
                    k.poly([(sx * (w - 0.78), yc, z + 0.45), (sx * (w - 2.4), yc, z + 0.45),
                            (sx * (w - 0.78), yc - 1.65, z + 0.45)][::sx], P)
                    k.poly([(sx * (w - 0.78), yc, z - 0.45), (sx * (w - 0.78), yc - 1.65, z - 0.45),
                            (sx * (w - 2.4), yc, z - 0.45)][::sx], P)

    # 2. Longitudinal portal ties, A-frame portal diagonals & lattice side bracing
    for x in (-w, w):
        _add_plate_girder(k, x - 0.54, 13.15, zb, x + 0.54, 14.45, zf, P, axis='z', fl_over=0.09, fl_t=0.09, stiff_step=2.4, fine=fine)
        _add_plate_girder(k, x - 0.54, yg - 2.45, zb, x + 0.54, yg - 1.05, zf, P, axis='z', fl_over=0.09, fl_t=0.09, stiff_step=2.4, fine=fine)
        # Heavy braced diagonal struts + portal X-lattice
        k.bars([(x, 14.0, zb), (x, 14.0, zf)], [(x, yg - 1.4, (zb + zf) / 2)] * 2, 0.82, P, 0.72)
        if fine:
            k.lattice((x, 14.45, zb + 1.0), (x, 14.45, zf - 1.0),
                      (x, 16.0, zb + 2.4), (x, 16.0, zf - 2.4), 6, 0.16, P)
            # Portal beam inspection walkway & yellow safety rail along y=14.45 m
            k.box(x - 0.85, 14.45, zb, x + 0.85, 14.54, zf, steel_d)
            sx = 1.0 if x > 0 else -1.0
            k.rail([(x + sx * 0.82, 14.54, zb + 0.5), (x + sx * 0.82, 14.54, zf - 0.5)], 1.05, yel, 2.2, 2)

    # 3. Twin 72 m flanged boom plate girders + Warren lattice cross-bracing + boom walkways & handrails
    for x in (-2.6, 2.6):
        _add_plate_girder(k, x - 0.58, yg - 0.92, -36.0, x + 0.58, yg + 1.12, 36.0, P, axis='z', fl_over=0.10, fl_t=0.11, stiff_step=3.0, fine=fine)
        # Trolley rail steel bar & side grated walkway with toe kickboard and yellow safety handrail
        k.box(x - 0.12, yg - 1.02, -35.8, x + 0.12, yg - 0.90, 35.8, 'steel')
        sx = 1.0 if x > 0 else -1.0
        k.box(x + sx * 0.58, yg + 1.08, -36.0, x + sx * 1.38, yg + 1.18, 36.0, steel_d)
        if fine:
            k.box(x + sx * 1.34, yg + 1.18, -36.0, x + sx * 1.40, yg + 1.34, 36.0, yel)  # kickboard
        k.rail([(x + sx * 1.36, yg + 1.18, -36.0), (x + sx * 1.36, yg + 1.18, 36.0)], 1.08, yel, 2.4, 2)
    # Open lattice horizontal cross-bracing between twin boom girders
    k.lattice((-2.5, yg + 0.85, -35.2), (-2.5, yg + 0.85, 35.2),
              (2.5, yg + 0.85, -35.2), (2.5, yg + 0.85, 35.2), 18 if fine else 6, 0.24, P, cross=fine)
    if fine:
        # Boom-tip sheave block & bumper buffer stops
        for x in (-2.1, 2.1):
            _add_sheave(k, x, yg + 0.25, 35.4, r=0.48, axis='x', mat='steel', fine=True)
            _add_sheave(k, x, yg + 0.25, -35.2, r=0.42, axis='x', mat='steel', fine=True)

    # 4. Upper A-frame apex (50 m), lattice cross-ties, forestay/backstay forestays with clevis pins & apex sheaves
    top = 50.0
    for sx in (-1.0, 1.0):
        k.bars([(sx * 2.6, yg + 1.0, zf + 0.5), (sx * 2.6, yg + 1.0, zb + 6.0)],
               [(sx * 1.0, top, zf - 2.0)] * 2, 0.86, P)
        k.bars([(sx * 2.6, yg + 1.0, zb)], [(sx * 1.0, top - 1.0, zf - 2.0)], 0.46, P)
        # Paired steel stay bars to boom suspension points
        k.bars([(sx * 1.0, top, zf - 2.0)] * 3,
               [(sx * 2.6, yg + 1.1, 17.0), (sx * 2.6, yg + 1.1, 34.0), (sx * 2.6, yg + 1.1, -34.0)], 0.28, P)
        k.bars([(sx * 2.0, 39.5, zf - 0.4)], [(sx * 2.3, 39.5, zb + 4.0)], 0.42, P)
        if fine:
            # Stay-boom clevis lug plates
            for zp in (-34.0, 17.0, 34.0):
                k.box(sx * 2.6 - 0.14, yg + 1.1, zp - 0.55, sx * 2.6 + 0.14, yg + 2.15, zp + 0.55, steel_d)
            # Apex sheave wheels for boom-hoist wire ropes
            _add_sheave(k, sx * 1.15, top + 0.1, zf - 2.0, r=0.55, axis='x', mat='steel', fine=True)
    # Lattice bracing across A-frame front face
    k.lattice((-2.5, yg + 1.4, zf + 0.4), (-1.05, top - 0.5, zf - 2.0),
              (2.5, yg + 1.4, zf + 0.4), (1.05, top - 0.5, zf - 2.0), 7 if fine else 3, 0.22, P)
    k.box(-1.7, top - 0.45, zf - 2.65, 1.7, top + 0.55, zf - 1.35, P)
    k.box(-2.25, 39.2, zf - 0.9, 2.25, 39.95, zf - 0.1, P)
    k.lathe([(0.25, top + 0.55), (0.25, top + 1.25), (0, top + 1.35)], 7, ('lamp', rgb(255, 40, 24)), (0, 0, zf - 2.0))

    # 5. Machine house with ventilation louvres, crane number plate (KPA 04 / KPA 07) & service jib
    k.box(-3.4, yg + 1.2, -33.0, 3.4, yg + 5.4, -23.5, ('corrugated', rgb(194, 196, 188)), 'd')
    k.gable(-3.6, 3.6, -33.2, -23.3, yg + 5.4, 0.8, ('corrugated', GREY), 0.1, ('corrugated', rgb(194, 196, 188)))
    # High-contrast invented fleet number plates on BOTH sides and front of machine house (big2_sheet Row 3)
    u0, u1 = 0.504, 0.746
    v0, v1 = 0.754, 0.871
    uv_pl = [(u0, 1.0 - v1), (u1, 1.0 - v1), (u1, 1.0 - v0), (u0, 1.0 - v0)]
    for sx in (-1, 1):
        px = sx * 3.44
        q = [(px, yg + 2.1, -30.8), (px, yg + 2.1, -25.6), (px, yg + 4.4, -25.6), (px, yg + 4.4, -30.8)]
        k.poly(q if sx > 0 else _quad_rev(q), sheet_mat, uv=uv_pl)
    k.poly([(-2.2, yg + 2.2, -23.46), (2.2, yg + 2.2, -23.46), (2.2, yg + 4.2, -23.46), (-2.2, yg + 4.2, -23.46)],
           sheet_mat, uv=uv_pl)
    if fine:
        # Upright crisp KPA 04 fleet plates on portal beam AND lower sill beam (visible & readable at 15 m!)
        k.poly([(-2.2, 13.32, zf + 0.57), (2.2, 13.32, zf + 0.57), (2.2, 14.32, zf + 0.57), (-2.2, 14.32, zf + 0.57)],
               sheet_mat, uv=uv_pl)
        k.poly([(2.2, 13.32, zb - 0.57), (-2.2, 13.32, zb - 0.57), (-2.2, 14.32, zb - 0.57), (2.2, 14.32, zb - 0.57)],
               sheet_mat, uv=uv_pl)
        # Landside lower sill beam face (normal -Z: right-to-left in +X -> _quad_rev keeps text upright!)
        q_sill = [(-w + 1.8, 2.02, zb - 0.86), (-w + 4.4, 2.02, zb - 0.86), (-w + 4.4, 3.22, zb - 0.86), (-w + 1.8, 3.22, zb - 0.86)]
        k.poly(_quad_rev(q_sill), sheet_mat, uv=uv_pl)
        # Yellow safety storm-bumper stripe on bogie sweep ends
        for z in (zf, zb):
            for x in (-w, w):
                k.box(x - 3.38, 1.18, z - 0.65, x - 2.95, 1.78, z + 0.65, yel)
                k.box(x + 2.95, 1.18, z - 0.65, x + 3.38, 1.78, z + 0.65, yel)

    # 6. Trolley, sheaves, detailed glazed operator cab with mullions & seat, hoist ropes & corrugated container
    zt = 15.0 if load else -8.0
    k.box(-3.3, yg - 1.75, zt - 2.7, 3.3, yg - 1.05, zt + 2.7, dark)
    if fine:
        for sx in (-2.5, 2.5):
            for sz in (-1.8, 1.8):
                _add_sheave(k, sx, yg - 1.15, zt + sz, r=0.38, axis='x', mat='steel', fine=True)
    # Detailed underslung glazed operator cab
    k.box(3.35, yg - 4.55, zt - 1.45, 5.85, yg - 1.55, zt + 1.35, white)
    # Sloped front & panoramic side/bottom observation glass with dark mullions
    k.poly([(3.52, yg - 4.35, zt + 1.38), (5.68, yg - 4.35, zt + 1.38),
            (5.68, yg - 2.05, zt + 1.38), (3.52, yg - 2.05, zt + 1.38)], 'glass', uv=[(-7, 0)] * 4)
    k.poly([(5.88, yg - 4.35, zt + 1.2), (5.88, yg - 4.35, zt - 1.1),
            (5.88, yg - 2.05, zt - 1.1), (5.88, yg - 2.05, zt + 1.2)], 'glass', uv=[(-7, 0)] * 4)
    k.poly([(3.55, yg - 4.58, zt - 1.1), (5.65, yg - 4.58, zt - 1.1),
            (5.65, yg - 4.58, zt + 1.2), (3.55, yg - 4.58, zt + 1.2)], 'glass', uv=[(-7, 0)] * 4)
    if fine:
        for mx in (3.52, 4.60, 5.68):
            k.box(mx - 0.04, yg - 4.40, zt + 1.34, mx + 0.04, yg - 2.00, zt + 1.42, dark)
        for my in (yg - 4.38, yg - 3.25, yg - 2.04):
            k.box(3.50, my - 0.04, zt + 1.34, 5.70, my + 0.04, zt + 1.42, dark)
        # Operator cab roof rail & suspension hanger struts
        k.bars([(3.4, yg - 1.55, zt - 1.3), (5.6, yg - 1.55, zt - 1.3),
                (3.4, yg - 1.55, zt + 1.2), (5.6, yg - 1.55, zt + 1.2)],
               [(3.1, yg - 1.05, zt - 1.6), (3.1, yg - 1.05, zt - 1.6),
                (3.1, yg - 1.05, zt + 1.6), (3.1, yg - 1.05, zt + 1.6)], 0.10, dark)

    if load:
        yb = 19.4
        # Yellow telescopic container spreader with corner twist-lock flippers & headblock sheaves
        k.box(-3.12, yb + 2.72, zt - 1.25, 3.12, yb + 3.18, zt + 1.25, yel)
        k.box(-1.35, yb + 3.18, zt - 0.95, 1.35, yb + 4.02, zt + 0.95, yel)
        if fine:
            for sx in (-3.08, 3.08):
                for sz in (-1.22, 1.22):
                    k.box(sx - 0.14, yb + 2.48, zt + sz - 0.14, sx + 0.14, yb + 2.74, zt + sz + 0.14, dark)
            for sx in (-1.05, 1.05):
                for sz in (-0.82, 0.82):
                    _add_sheave(k, sx, yb + 3.85, zt + sz, r=0.28, axis='x', mat='steel', fine=True)
        # Suspended container with real 3D corrugation on LOD0
        _add_corrugated_container(k, -3.03, yb, zt - 1.22, 6.06, 2.44, 2.59, QUIET_BOXES[1], fine=fine, hide='')
        # 8-part wire hoist ropes from trolley down to headblock sheaves
        a_pts = [(sx * 1.05 + dx, yb + 3.85, zt + sz * 0.82)
                 for sx in (-1, 1) for sz in (-1, 1) for dx in ((-0.12, 0.12) if fine else (0.0,))]
        b_pts = [(x * 1.15, yg - 1.25, z) for x, _, z in a_pts]
        k.bars(a_pts, b_pts, 0.045, 'steel')
    else:
        # Parked spreader tucked high under boom on idle crane with ropes
        ys_p = yg - 5.2
        k.box(-3.1, ys_p, zt - 1.2, 3.1, ys_p + 0.45, zt + 1.2, yel)
        a_pts = [(sx * 1.05, ys_p + 0.45, zt + sz * 0.82) for sx in (-1, 1) for sz in (-1, 1)]
        k.bars(a_pts, [(x * 1.15, yg - 1.25, z) for x, _, z in a_pts], 0.045, 'steel')

    # 7. Stairs up back-right leg + CAGED VERTICAL LADDERS with safety hoops on front-left & A-frame!
    if fine:
        for i in range(9):
            y = 2.4 + i * 3.0
            s = 1 if i % 2 else -1
            k.bars([(w + 1.3, y, zb - 1.2 * s)], [(w + 1.3, y + 3.0, zb + 1.2 * s)], 0.72, 'steel', 0.12, up=(1, 0, 0))
            k.box(w + 0.8, y + 2.95, zb + 1.2 * s - 0.5, w + 1.8, y + 3.05, zb + 1.2 * s + 0.5, 'steel')
            k.rail([(w + 1.75, y, zb - 1.2 * s), (w + 1.75, y + 3.0, zb + 1.2 * s)], 0.98, yel, 3.0, 1)
        # Caged ladders with safety hoops on front-left leg (facing quay/yard, unobstructed!) and up A-frame to 50 m apex!
        _add_caged_ladder(k, -w - 0.84, 1.8, yg + 1.1, zf, facing='x-', mat='steel', fine=True)
        _add_caged_ladder(k, -2.55, yg + 1.2, top - 0.6, zf - 0.6, facing='x-', mat='steel', fine=True)
        # Proper mounted motorized steel power-cable reel drum (with dark coiled rubber cable & A-frame stand) + floodlights
        rx_c, ry_c, rz_c = -w + 2.4, 4.45, zf
        k.bars([(rx_c - 0.55, 3.32, rz_c - 0.38), (rx_c + 0.55, 3.32, rz_c - 0.38),
                (rx_c - 0.55, 3.32, rz_c + 0.38), (rx_c + 0.55, 3.32, rz_c + 0.38)],
               [(rx_c, ry_c, rz_c - 0.36), (rx_c, ry_c, rz_c - 0.36),
                (rx_c, ry_c, rz_c + 0.36), (rx_c, ry_c, rz_c + 0.36)], 0.11, steel_d)
        with k.at(rx_c, ry_c, rz_c, tilt=90):
            k.lathe([(1.15, -0.32), (1.15, -0.25), (0.85, -0.24), (0.85, 0.24),
                     (1.15, 0.25), (1.15, 0.32), (0.20, 0.34), (0.0, 0.34)], 14, steel_d)
            k.lathe([(0.92, -0.22), (0.92, 0.22)], 14, 'rubber', cap=False)
        for x in (-w, w):
            for y in (13.0, yg - 3.0):
                k.box(x - 0.35, y - 0.35, zf + 0.8, x + 0.35, y, zf + 1.1, (G, WHITE_C))
                k.poly([(x - 0.3, y - 0.36, zf + 0.85), (x + 0.3, y - 0.36, zf + 0.85),
                        (x + 0.3, y - 0.36, zf + 1.1), (x - 0.3, y - 0.36, zf + 1.1)], 'lamp', n=(0, -1, 0))
    return k


def make_upgraded_luffing(slew=30.0, reach=24.0, fine=True):
    """Upgraded dockside portal luffing crane with flanged legs, bogies, caged ladder, lattice jib & sheaves."""
    k = Kit(fine)
    m = P
    dark, yel = (G, BLACK), (G, YELLOW)
    for x in (-3.2, 3.2):
        for z in (-3.2, 3.2):
            k.bars([(x, 0.5, z)], [(x * 0.62, 8.2, z * 0.62)], 0.66, m)
            k.box(x - 0.95, 0.22, z - 0.38, x + 0.95, 0.78, z + 0.38, dark)
            if fine:
                for dx in (-0.52, 0.52):
                    with k.at(x + dx, 0.28, z, 0, 90, 0):
                        k.lathe([(0.28, -0.10), (0.28, 0.10), (0.0, 0.11)], 8, 'steel')
    for y, q in ((3.2, 0.85), (8.0, 0.64)):
        for s in (-1, 1):
            _add_plate_girder(k, -3.2 * q, y - 0.32, s * 3.2 * q - 0.28, 3.2 * q, y + 0.32, s * 3.2 * q + 0.28, m, 'x', 0.06, 0.06, 1.8, fine)
            _add_plate_girder(k, s * 3.2 * q - 0.28, y - 0.32, -3.2 * q, s * 3.2 * q + 0.28, y + 0.32, 3.2 * q, m, 'z', 0.06, 0.06, 1.8, fine)
    if fine:
        _add_caged_ladder(k, 2.95, 0.9, 8.2, 2.95, facing='x+', mat='steel', fine=True)
        # Portal inspection walkway & safety railing at y=8.2 m
        k.box(-2.35, 8.2, -2.35, 2.35, 8.32, 2.35, (P, rgb(70, 74, 78)))
        k.rail([(-2.3, 8.32, -2.3), (2.3, 8.32, -2.3), (2.3, 8.32, 2.3), (-2.3, 8.32, 2.3), (-2.3, 8.32, -2.3)], 1.0, yel, 2.0, 2)
    k.lathe([(2.1, 8.2), (2.1, 8.8), (1.5, 8.9), (1.4, 11.0)], 16 if fine else 8, (G, GREY))
    with k.at(0, 11.0, 0, slew):
        k.box(-1.9, 0, -4.6, 1.9, 3.4, 2.0, ('corrugated', rgb(176, 182, 178)), 'd')
        k.box(-1.9, 0.2, -6.0, 1.9, 2.4, -4.6, (P, rgb(66, 70, 72)))
        k.gable(-2.05, 2.05, -4.7, 2.1, 3.4, 0.7, ('corrugated', GREY), 0.1, ('corrugated', rgb(176, 182, 178)))
        k.box(-1.95, 0.4, 2.0, -0.35, 3.0, 3.5, (G, WHITE_C))
        k.poly([(-1.85, 0.7, 3.52), (-0.45, 0.7, 3.52), (-0.45, 2.7, 3.52), (-1.85, 2.7, 3.52)], 'glass', uv=[(-7, 0)] * 4)
        k.poly([(-1.97, 0.9, 2.2), (-1.97, 0.9, 3.4), (-1.97, 2.7, 3.4), (-1.97, 2.7, 2.2)], 'glass', uv=[(-7, 0)] * 4)
        tip = np.array([0.0, 18.0, reach])
        c = 12 if fine else 5
        for s in (-1, 1):
            a = np.array([0.4 + s * 0.9, 1.2, 2.2])
            k.lattice(a, tip + (s * 0.25, 0, 0), a + (0, 1.6, -0.6), tip + (s * 0.25, 0.5, -0.3), c, 0.20, m)
        for i in range(1, c):
            f = i / c
            a, b = np.array([-0.5, 1.2, 2.2]), np.array([1.3, 1.2, 2.2])
            k.bars([a + (tip - a) * f], [b + (tip - b) * f], 0.12, m)
        if fine:
            _add_sheave(k, 0.0, 18.1, reach, r=0.45, axis='x', mat='steel', fine=True)
            _add_sheave(k, 0.0, 9.5, -1.6, r=0.40, axis='x', mat='steel', fine=True)
        k.bars([(-1.5, 3.4, -0.5), (1.5, 3.4, -0.5), (-1.5, 3.4, -4.0), (1.5, 3.4, -4.0)],
               [(-0.3, 9.4, -1.6), (0.3, 9.4, -1.6), (-0.3, 9.4, -1.6), (0.3, 9.4, -1.6)], 0.30, m)
        k.box(-0.6, 9.1, -2.0, 0.6, 9.8, -1.2, m)
        k.bars([(-0.3, 9.6, -1.6), (0.3, 9.6, -1.6)], [tip + (-0.2, 0.3, 0), tip + (0.2, 0.3, 0)], 0.065, 'steel')
        y = -7.6
        k.bars([tip + (-0.12, 0, 0), tip + (0.12, 0, 0)], [(-0.12, y + 1.0, reach), (0.12, y + 1.0, reach)], 0.045, 'steel')
        k.box(-0.32, y, reach - 0.32, 0.32, y + 1.0, reach + 0.32, yel)
        with k.at(0, y - 0.35, reach):
            k.tube([(0, 0.4, 0), (0.22, 0.1, 0), (0, -0.2, 0), (-0.2, 0, 0)], 0.07, 'steel', 6 if fine else 3)
        k.lathe([(0.14, 18.4), (0.14, 18.7), (0, 18.8)], 6, ('lamp', rgb(255, 40, 24)), (0, 0, reach))
    return k


def make_upgraded_straddle(sheet_mat, fine=True):
    """Upgraded yellow straddle carrier: flanged plate-girder portal legs with stiffeners & braces,
    8 wheel bogie pods with tyres & mudguards, caged ladder with hoops, top walkway & rails,
    detailed panoramic glazed cabin, hydraulic spreader + 3D corrugated container, fleet number SC 07."""
    k = Kit(fine)
    m = (G, YELLOW)
    dark, steel_d = (G, BLACK), (P, rgb(56, 60, 64))

    # 1. Four flanged portal legs + diagonal gusset knees + top & bottom side bogie beams
    for x in (-3.8, 3.8):
        for z in (-1.9, 1.9):
            _add_plate_girder(k, x - 0.36, 1.25, z - 0.32, x + 0.36, 9.65, z + 0.32, m, 'y', 0.07, 0.07, 1.8, fine)
    for z in (-1.9, 1.9):
        _add_plate_girder(k, -4.65, 0.92, z - 0.44, 4.65, 1.72, z + 0.44, m, 'x', 0.07, 0.07, 1.5, fine)
        _add_plate_girder(k, -4.25, 9.0, z - 0.42, 4.25, 9.92, z + 0.42, m, 'x', 0.07, 0.07, 1.6, fine)
        # Diagonal portal bracing on side beams
        if fine:
            for sx in (-1, 1):
                k.bars([(sx * 3.8, 7.6, z)], [(sx * 2.4, 9.4, z)], 0.22, m)
                k.bars([(sx * 3.8, 2.8, z)], [(sx * 2.7, 1.5, z)], 0.20, m)
        # 8 chunky steerable wheel bogie units with rims, hubs & black rubber mudguards
        for x in (-3.6, -1.3, 1.3, 3.6):
            with k.at(x, 0.65, z, tilt=90):
                k.lathe([(0.65, -0.26), (0.65, 0.26), (0.34, 0.27), (0.0, 0.27)], 14 if fine else 7, 'rubber')
                k.lathe([(0.01, -0.27), (0.65, -0.26)], 14 if fine else 7, 'rubber', cap=False)
                if fine:
                    k.lathe([(0.32, 0.27), (0.32, 0.30), (0.14, 0.31), (0.0, 0.31)], 10, 'steel')
            if fine:
                k.box(x - 0.72, 1.24, z - 0.36, x + 0.72, 1.36, z + 0.36, dark)
    # Transverse overhead frame cross-beams
    for x in (-3.8, 0.0, 3.8):
        _add_plate_girder(k, x - 0.32, 9.15, -1.9, x + 0.32, 9.88, 1.9, m, 'z', 0.06, 0.06, 1.2, fine)

    # 2. Engine housing, louvres, exhaust stacks, top walkway & safety rails, caged ladder with hoops!
    k.box(-4.05, 9.9, -2.25, 1.65, 11.05, 2.25, steel_d)
    if fine:
        # Exhaust stack + diesel tank + top service walkway & yellow handrail
        k.tube([(-3.5, 11.0, 1.6), (-3.5, 12.15, 1.6), (-3.8, 12.35, 1.6)], 0.10, 'rust', 6)
        k.box(-4.2, 9.88, -2.38, 4.3, 9.96, 2.38, steel_d)
        k.rail([(-4.15, 9.96, 2.32), (4.15, 9.96, 2.32)], 1.0, m, 1.8, 2)
        k.rail([(-4.15, 9.96, -2.32), (4.15, 9.96, -2.32)], 1.0, m, 1.8, 2)
        _add_caged_ladder(k, 4.22, 1.6, 9.95, 1.9, facing='x+', mat='steel', fine=True)
        # Fleet number plate (SC 07) on BOTH sides of top beam (big2_sheet Row 3: 0.75..1.0, y=0.75..0.875)
        u0, u1 = 0.754, 0.996
        v0, v1 = 0.754, 0.871
        uv_sc = [(u0, 1.0 - v1), (u1, 1.0 - v1), (u1, 1.0 - v0), (u0, 1.0 - v0)]
        for sz in (-1, 1):
            pz = sz * 2.28
            q = [(-2.6, 10.02, pz), (-0.4, 10.02, pz), (-0.4, 10.95, pz), (-2.6, 10.95, pz)]
            k.poly(q if sz > 0 else _quad_rev(q), sheet_mat, uv=uv_sc)
        # Front-facing fleet plate on overhead cross-beam so straddle number reads head-on in 11_docks!
        k.poly([(4.15, 9.18, -0.95), (4.15, 9.18, 0.95), (4.15, 9.86, 0.95), (4.15, 9.86, -0.95)],
               sheet_mat, uv=uv_sc)
        k.poly([(-4.15, 9.18, 0.95), (-4.15, 9.18, -0.95), (-4.15, 9.86, -0.95), (-4.15, 9.86, 0.95)],
               sheet_mat, uv=uv_sc)

    # 3. Panoramic glazed operator cabin with mullions, amber roof beacon & headlights
    k.box(2.15, 9.9, -1.02, 4.35, 12.05, 1.02, (G, WHITE_C))
    k.poly([(4.38, 10.18, 0.92), (4.38, 10.18, -0.92), (4.38, 11.86, -0.92), (4.38, 11.86, 0.92)], 'glass', uv=[(-7, 0)] * 4)
    for sz in (-1, 1):
        pz = sz * 1.05
        q = [(2.4, 10.22, pz), (4.25, 10.22, pz), (4.25, 11.82, pz), (2.4, 11.82, pz)]
        k.poly(q if sz > 0 else q[::-1], 'glass', uv=[(-7, 0)] * 4)
    if fine:
        for mz in (-0.92, 0.0, 0.92):
            k.box(4.34, 10.15, mz - 0.035, 4.41, 11.88, mz + 0.035, dark)
        k.lathe([(0.12, 12.05), (0.12, 12.26), (0.0, 12.30)], 8, ('lamp', rgb(255, 165, 24)), (3.3, 0, 0))

    # 4. Hydraulic spreader + hoist wires + 3D corrugated shipping container between legs
    _add_corrugated_container(k, -3.03, 3.4, -1.22, 6.06, 2.44, 2.59, QUIET_BOXES[7], fine=fine, hide='')
    k.box(-3.12, 6.0, -1.25, 3.12, 6.45, 1.25, dark)
    for sx in (-2.7, 2.7):
        for sz in (-1.15, 1.15):
            k.bars([(sx, 6.45, sz)], [(sx, 9.65, sz)], 0.04, 'steel')
    return k


# ---------------------------------------------------------------------------------------------------- Pillar 3: Corrugated Containers & Container Ship
def _add_corrugated_container(k, x0, y0, z0, L, W, H, colour, fine=True, hide='', yaw_deg=0.0):
    """Real ISO container with 3.6 cm deep 3D trapezoidal corrugation on LOD0, 8 corner castings,
    and recessed double doors with 4 locking bars & handles."""
    mat = ('corrugated', colour)
    steel_c = (P, rgb(66, 70, 74))
    cx, cz = x0 + L * 0.5, z0 + W * 0.5

    def build_local():
        lx0, lx1 = -L * 0.5, L * 0.5
        lz0, lz1 = -W * 0.5, W * 0.5
        ly0, ly1 = 0.0, H
        if not fine:
            k.box(lx0, ly0, lz0, lx1, ly1, lz1, mat, hide)
            return

        # Top & bottom steel side rails + end header/sill frames + 4 vertical corner posts
        rail_h = 0.13
        post_w = 0.15
        # ALWAYS build closed top header rail box (NEVER omit top cap -> ZERO horizontal sky slivers between stacked tiers!)
        k.box(lx0, ly1 - rail_h, lz0, lx1, ly1, lz1, mat, 'd')
        # Bottom sill frame
        k.box(lx0, ly0, lz0, lx1, ly0 + rail_h, lz1, mat, 'u')
        # 4 Corner posts + 8 proud corner castings (18 x 18 x 18 cm steel blocks!)
        for sx in (-1, 1):
            px0, px1 = (lx0, lx0 + post_w) if sx < 0 else (lx1 - post_w, lx1)
            for sz in (-1, 1):
                pz0, pz1 = (lz0, lz0 + post_w) if sz < 0 else (lz1 - post_w, lz1)
                k.box(px0, ly0 + rail_h, pz0, px1, ly1 - rail_h, pz1, mat, 'ud')
                # Bottom & top corner castings slightly proud (8 mm)
                for cy0, cy1 in ((ly0, ly0 + 0.18), (ly1 - 0.18, ly1)):
                    k.box(px0 - 0.008, cy0, pz0 - 0.008, px1 + 0.008, cy1, pz1 + 0.008, steel_c)

        # REAL 3.6 cm DEEP 3D CORRUGATED SIDE WALLS (+z and -z)!
        # Trapezoidal wave along X: pitch ~0.28 m -> ~20 ribs per 6 m container, ~40 per 12 m container
        depth = 0.036
        x_in0, x_in1 = lx0 + post_w, lx1 - post_w
        y_in0, y_in1 = ly0 + rail_h, ly1 - rail_h
        n_ribs = max(6, int(round((x_in1 - x_in0) / 0.28)))
        pitch = (x_in1 - x_in0) / n_ribs
        # Build 4 x-samples per rib (flat crest, sloped web, flat trough, sloped web)
        xs = []
        zs_off = []
        for i in range(n_ribs):
            xb = x_in0 + i * pitch
            xs.extend([xb, xb + 0.30 * pitch, xb + 0.45 * pitch, xb + 0.78 * pitch])
            zs_off.extend([0.0, 0.0, -depth, -depth])
        xs.append(x_in1)
        zs_off.append(0.0)
        xs = np.array(xs, dtype=float)
        zs_off = np.array(zs_off, dtype=float)

        for sz, skip_c in ((1, 'f'), (-1, 'b')):
            if skip_c in hide:
                continue
            z_vals = sz * (W * 0.5 + zs_off)
            row_bot = np.stack([xs, np.full_like(xs, y_in0), z_vals], 1)
            row_top = np.stack([xs, np.full_like(xs, y_in1), z_vals], 1)
            grid = np.stack([row_bot, row_top], 1)
            k.sheet(grid, mat, flip=(sz < 0), smooth=False)

        # Left end (-x): corrugated end wall
        if 'l' not in hide:
            z_in0, z_in1 = lz0 + post_w, lz1 - post_w
            nr_e = max(4, int(round((z_in1 - z_in0) / 0.28)))
            pe = (z_in1 - z_in0) / nr_e
            ze, xo = [], []
            for i in range(nr_e):
                zb = z_in0 + i * pe
                ze.extend([zb, zb + 0.30 * pe, zb + 0.45 * pe, zb + 0.78 * pe])
                xo.extend([0.0, 0.0, depth, depth])
            ze.append(z_in1)
            xo.append(0.0)
            ze = np.array(ze, dtype=float)
            xo = np.array(xo, dtype=float)
            x_vals = lx0 + xo
            grid_l = np.stack([
                np.stack([x_vals, np.full_like(ze, y_in0), ze], 1),
                np.stack([x_vals, np.full_like(ze, y_in1), ze], 1),
            ], 1)
            k.sheet(grid_l, mat, flip=False, smooth=False)

        # Right end (+x): recessed double cargo doors, center seal seam, 4 steel locking bars & handles!
        if 'r' not in hide:
            z_in0, z_in1 = lz0 + post_w, lz1 - post_w
            # Recessed door leaves (set back 4.5 cm inside end frame)
            k.box(lx1 - 0.08, y_in0, z_in0, lx1 - 0.04, y_in1, -0.015, mat, 'l')
            k.box(lx1 - 0.08, y_in0, 0.015, lx1 - 0.04, y_in1, z_in1, mat, 'l')
            # Center vertical rubber door gasket
            k.box(lx1 - 0.05, y_in0, -0.018, lx1 - 0.03, y_in1, 0.018, 'rubber', 'l')
            # 4 galvanized vertical locking bars + cam keepers + lever handles
            for zo in (-0.84, -0.34, 0.34, 0.84):
                k.bars([(lx1 - 0.01, y_in0 + 0.04, zo)], [(lx1 - 0.01, y_in1 - 0.04, zo)], 0.036, 'steel')
                k.box(lx1 - 0.04, y_in0 + 0.82, zo - 0.04, lx1 + 0.03, y_in0 + 0.88, zo + 0.20, 'steel')

    if abs(yaw_deg) > 1e-4:
        with k.at(cx, y0, cz, yaw_deg):
            build_local()
    else:
        with k.at(cx, y0, cz):
            build_local()


def make_upgraded_stack(which=1, nx=4, nz=6, most=4, fine=True):
    """Upgraded container yard stack: real 3.6 cm corrugated walls, corner castings, door locking bars,
    quiet weathered colours, and realistic non-aligned stack jitter (2-4 cm, 0.5-1.2 deg)."""
    k = Kit(fine)
    r = np.random.default_rng(which)
    high = np.clip(np.round(most - 0.4 - np.abs(np.arange(nz) - nz / 2 + 0.5) * 0.15 + r.normal(0, 0.8, (nx // 2, nz))), 0, most).astype(int)
    high = np.repeat(high, 2, 0)
    CL, CW, CH, gap = boats.CL, boats.CW, boats.CH, 0.10
    x0, z0 = -(nx * (CL + gap)) / 2, -(nz * (CW + gap)) / 2
    r2 = np.random.default_rng(which + 100)
    for j in range(nz):
        for l in range(int(high.max())):
            i = 0
            while i < nx:
                two = 2 if i % 2 == 0 and i + 1 < nx and r2.random() < 0.58 and high[i + 1, j] > l else 1
                c = QUIET_BOXES[int(r2.integers(len(QUIET_BOXES)))]
                if high[i, j] > l:
                    w = two * CL + (two - 1) * gap
                    # Subtle realistic crane-operator stack misalignment (never laser straight!)
                    jx = float(r2.uniform(-0.035, 0.035)) * (1.0 + 0.25 * l) if fine else 0.0
                    jz = float(r2.uniform(-0.028, 0.028)) * (1.0 + 0.25 * l) if fine else 0.0
                    jyaw = float(r2.uniform(-0.95, 0.95)) if fine and (j == 0 or j == nz - 1 or l == high[i, j] - 1) else 0.0
                    bx = x0 + i * (CL + gap) + jx
                    bz = z0 + j * (CW + gap) + jz
                    hide = 'd'
                    if j > 0 and (high[i:i + two, j - 1] > l).all():
                        hide += 'b'
                    if j + 1 < nz and (high[i:i + two, j + 1] > l).all():
                        hide += 'f'
                    if i > 0 and high[i - 1, j] > l:
                        hide += 'l'
                    if i + two < nx and high[i + two, j] > l:
                        hide += 'r'
                    if (high[i:i + two, j] > l + 1).all():
                        hide += 'u'
                    _add_corrugated_container(k, bx, l * CH, bz, w, CW, CH, c, fine=fine, hide=hide, yaw_deg=jyaw)
                i += two
    return k


def make_single_container(fine=True):
    k = Kit(fine)
    _add_corrugated_container(k, -3.03, 0.0, -1.22, 6.06, 2.44, 2.59, WHITE_C, fine=fine, hide='d')
    return k


def make_upgraded_container_ship(fine=True):
    """Upgraded Meridian Tern (166 m x 25.4 m): dished 2 x 6 m welded hull plates, scuppers & anchor
    pockets, crisp draught marks, upgraded white superstructure with recessed window frames,
    external companionways, lifeboats on davits, and corrugated deck containers."""
    k = Kit(fine)
    L, B = 166.0, 25.4
    h = boats.Hull(L, B, 6.0, (12.4, 11.2, 16.4), 0.84, 0.16, 0.74, 2.3, 7.5, 0.05, 0.012, 0.95, 0.75)
    gw = ('gloss', WHITE_C)
    deckc = (P, rgb(104, 54, 42))
    white = (P, rgb(216, 216, 208))
    grey = (P, rgb(120, 124, 120))
    straw = (P, rgb(186, 158, 56))
    antifoul = (P, rgb(108, 38, 30))
    boot = (P, rgb(188, 188, 180))

    # 1. Subdivided hull skin with subtle 2 x 6 m inter-frame plate dish on LOD0!
    n_len = 56 if fine else 14
    t_arr = np.linspace(0.0, 1.0, n_len)
    t_arr = t_arr * 0.35 + (1.0 - (1.0 - t_arr) ** 1.25) * 0.65
    s_arr, low_arr = h.sheer(t_arr), h.keel(t_arr)
    bands = [(antifoul, 1.4), (boot, 1.85), (P, None)]
    ends = []
    for m_band, top_b in bands:
        up = s_arr if top_b is None else np.minimum(top_b, s_arr)
        rows = 1 + int(np.ceil((up - low_arr).max() / 2.0)) if fine else 2
        y_grid = low_arr[:, None] + (up - low_arr)[:, None] * np.linspace(0.0, 1.0, rows + 1)
        g = h.at(t_arr[:, None], y_grid)
        if fine and m_band == P:
            # Subtle physical inter-frame concave plate dish (2.5 cm) between welded 6 m frames & 2 m strakes
            dish_x = np.sin(np.arange(n_len)[:, None] * math.pi * 0.5) ** 2
            dish_y = np.sin(np.arange(rows + 1)[None, :] * math.pi) ** 2
            dish = -0.026 * dish_x * (0.4 + 0.6 * dish_y) * (g[..., 2] > 2.0)
            g = g.copy()
            g[..., 2] = np.maximum(0.0, g[..., 2] + dish)
        for side in (1, -1):
            k.sheet(g * (1, 1, side), m_band, flip=side < 0)
        ends.append((m_band, h.at(np.zeros(rows + 1), y_grid[0])))
        low_arr = up
    for m_band, e in ends:
        if e[:, 2].max() > 0.02:
            k.sheet(np.stack([e * (1, 1, -1), e], 0), m_band, smooth=False)
    top_pts = h.at(t_arr, s_arr)
    k.sheet(np.stack([top_pts * (1, 1, -1), top_pts], 1), deckc, smooth=False, flip=True)

    y = 11.2
    for s in (1, -1):
        # Vertical hull weld strakes & deck scupper slots along sheer
        if fine:
            for x in np.arange(-54, 62, 12.0):
                z = s * h.at(h.t(x), 6.0)[2]
                k.box(x - 0.05, 1.9, z - 0.04, x + 0.05, y - 0.1, z + 0.04, P)
                # Recessed dark scupper clearing port near deck edge
                zs = s * h.at(h.t(x), y - 0.35)[2]
                k.box(x - 0.38, y - 0.55, zs - 0.06, x + 0.38, y - 0.25, zs + 0.06, (G, BLACK))
        with k.at(0, 4.6, s * B / 2, 0 if s > 0 else 180):
            k.letters('MERIDIAN', 8 * s, 0, 0.025, 4.2, gw, w=0.75, deep=0.015)
        p, a = h.bow(0.91, 0.965, 13.2)
        with k.at(p[0], p[1], s * p[2], a if s > 0 else 180 - a, 14):
            k.letters('MERIDIAN TERN', 0, 0, 0.22, 1.25, gw, deep=0.02)
        # Crisp painted white metric draught marks (bow, midship, stern)
        for t_dm in (0.03, 0.55, 0.962) if fine else ():
            for i in range(10):
                p_dm = h.at(t_dm, 0.3 + i * 0.65)
                k.box(p_dm[0] - 0.22, p_dm[1], s * p_dm[2] - 0.06, p_dm[0] + 0.22, p_dm[1] + 0.26, s * p_dm[2] + 0.06, gw)
        # Recessed hawsepipe bolster & heavy dark-iron stockless bower anchor + Panama bow fairlead chock
        p_anc = h.at(0.942, 9.5)
        iron_a = (P, rgb(56, 48, 44))
        k.box(p_anc[0] - 0.55, 8.8, s * (p_anc[2] - 0.05) - 0.32, p_anc[0] + 0.55, 10.2, s * (p_anc[2] - 0.05) + 0.32, (G, BLACK))
        k.box(p_anc[0] - 0.24, 7.0, s * (p_anc[2] + 0.06) - 0.30, p_anc[0] + 0.24, 9.6, s * (p_anc[2] + 0.06) + 0.30, iron_a)
        k.box(p_anc[0] - 1.15, 6.4, s * (p_anc[2] - 0.14) - 0.32, p_anc[0] + 1.15, 7.15, s * (p_anc[2] - 0.14) + 0.32, iron_a)
        # Forecastle Panama fairlead chock ring where bow hawsers pass through bulwark
        p_ch = h.at(0.958, 13.4)
        k.box(p_ch[0] - 0.50, 12.8, s * p_ch[2] - 0.26, p_ch[0] + 0.50, 13.65, s * p_ch[2] + 0.26, (G, DARK_IRON))
        k.box(p_ch[0] - 0.32, 12.98, s * p_ch[2] - 0.30, p_ch[0] + 0.32, 13.48, s * p_ch[2] + 0.30, (G, BLACK))
        t_r = np.linspace(0.03, 0.97, 32 if fine else 8)
        k.rail(h.at(t_r, h.sheer(t_r)) * (1, 1, s), 1.15, gw, 2.4, 3, 0.03, 0.04)
        boats.strake(k, h, 0.15, (P, rgb(206, 206, 200)), 0.12, 30 if fine else 9, 0.3)

    with k.at(-L / 2, 0, 0, -90):
        k.letters('MERIDIAN TERN', 0, 9.0, 0.06, 1.3, gw, deep=0.02)
        k.letters('KINGSMERE', 0, 7.2, 0.06, 0.9, gw, deep=0.02)

    # 2. Hatches & deck container stacks (outer visible walls use real 3D corrugation on LOD0!)
    r = np.random.default_rng(97)
    for i in range(8):
        x = -34.0 + i * 13.3
        wide = 9 if x < 38 else (7 if x < 55 else 5)
        w = wide * (boats.CW + 0.09)
        k.box(x - 0.2, y - 0.3, -w / 2 - 0.1, x + 12.4, y + 1.9, w / 2 + 0.1, grey, 'd')
        high = np.repeat(r.integers(3, 6, (1, wide)) - (1 if x > 50 else 0), 2, 0)
        if i == 4:
            high = np.array([[1, 1, 2, 2, 3, 4, 4, 4, 4]] * 2)
        r_b = np.random.default_rng(40 + i)
        for j in range(wide):
            for l in range(int(high[:, j].max())):
                c = QUIET_BOXES[int(r_b.integers(len(QUIET_BOXES)))]
                # Only outer port/starboard rows (j==0, j==wide-1) and top tier need full 3D corrugation
                outer = (j == 0 or j == wide - 1 or l == high[0, j] - 1)
                hide = 'd'
                if j > 0 and high[0, j - 1] > l:
                    hide += 'b'
                if j + 1 < wide and high[0, j + 1] > l:
                    hide += 'f'
                if high[0, j] > l + 1:
                    hide += 'u'
                _add_corrugated_container(k, x, y + 1.9 + l * boats.CH, -w / 2 + j * (boats.CW + 0.09),
                                          12.21, boats.CW, boats.CH, c, fine=(fine and outer), hide=hide)
        z_lb = np.linspace(-w / 2, w / 2, 6 if fine else 3)
        o = np.ones(len(z_lb))
        k.boxes(np.stack([o * (x + 12.55), o * y, z_lb - 0.12, o * (x + 12.8), o * (y + 6.4), z_lb + 0.12], 1), straw)
        k.box(x + 12.4, y + 6.2, -w / 2 - 0.2, x + 12.95, y + 6.45, w / 2 + 0.2, straw)

    # 3. Upgraded white accommodation superstructure (recessed framed windows, external stairs, rails, lifeboats)
    x0, x1 = -56.0, -43.0
    for f in range(7):
        low = f < 2
        w, a, yy = 21.0 if low else 17.6, x0 + (0 if low else 1.5), y + f * 2.8
        boats.house(k, a, x1, w, w, yy, yy + 2.7, white, 14 if f == 6 else 0, 0.95, 0.25 if f == 6 else 0.45,
                    0, deckc, 1.25 if f == 5 else 0.55, 5 if f == 6 else 0, 0)
        if f < 6:
            for i in range(8 if low else 6):
                with k.at(x1, yy + 1.15, (i - (3.5 if low else 2.5)) * 2.3, 90):
                    k.glaze(rect(0, 0, 0.82, 0.92), 0.04, 0, 1, 1, frame=(G, DARK_IRON), rim=0.05)
            for s in (1, -1):
                for i in range(5):
                    with k.at(a + 1.6 + i * 2.3, yy + 1.15, s * w / 2, 0 if s > 0 else 180):
                        k.glaze(rect(0, 0, 0.78, 0.92), 0.04, 0, 1, 1, frame=(G, DARK_IRON), rim=0.05)
        for s in (1, -1) if fine and f else ():
            k.rail([(a - 0.4, yy + 0.1, s * (w / 2 + 0.45)), (x1, yy + 0.1, s * (w / 2 + 0.45))], 1.05, gw, 1.8, 3)
            # External inclined steel companionway ladder connecting decks on superstructure sides!
            if f < 6:
                k.bars([(a + 0.8 + (f % 2) * 3.5, yy + 0.1, s * (w / 2 + 0.28))],
                       [(a + 2.6 + (f % 2) * 3.5, yy + 2.85, s * (w / 2 + 0.28))], 0.10, (G, DARK_IRON))
    yb = y + 6 * 2.8
    k.box(x1 - 3.4, yb - 0.2, -B / 2, x1 - 0.4, yb + 0.05, B / 2, white)
    for s in (1, -1):
        k.rail([(x1 - 3.4, yb, s * 8.9), (x1 - 3.4, yb, s * B / 2),
                (x1 - 0.4, yb, s * B / 2), (x1 - 0.4, yb, s * 8.9)], 1.15, white, 2.0, 3)
        k.box(x1 - 2.8, yb + 0.1, s * (B / 2 - 1.4) - 0.5, x1 - 1.2, yb + 1.3, s * (B / 2 - 1.4) + 0.5, white)
        boats.covered(k, x0 + 1.0, y + 5.8, s * 10.4, 7.6, -s)
    with k.at(x0 + 6.0, yb + 2.8, 0):
        k.mast(1.6, 0.8, 8.5, 6 if fine else 3, 0.15, gw)
        k.boxes([(-0.15, 6.0, -3.4, 0.15, 6.25, 3.4), (1.0, 4.0, -2.0, 1.3, 4.5, 2.0), (1.0, 7.0, -1.3, 1.3, 7.3, 1.3)], gw)
        k.lathe([(0.2, 8.5), (0.2, 8.9), (0, 9.0)], 7, ('lamp', WHITE_C))
        for s in (1, -1):
            k.lathe([(1.0, 0), (1.1, 1.0), (0.8, 1.9), (0, 2.2)], 12 if fine else 6, gw, (-2.4, 0, s * 4.5))
    fx = x0 - 7.4
    k.box(fx - 4.0, y, -6.5, fx + 4.4, y + 8.6, 6.5, white, 'd')
    q_fn = [(fx + 3.0, 2.4), (fx + 1.6, 3.6), (fx - 2.6, 3.6), (fx - 3.4, 2.4),
            (fx - 3.4, -2.4), (fx - 2.6, -3.6), (fx + 1.6, -3.6), (fx + 3.0, -2.4)]
    for m_fn, a_fn, b_fn in ((P, 8.6, 13.0), (white, 13.0, 15.2), ((P, boats.LIME), 15.2, 16.4), ((P, BLACK), 16.4, 18.6)):
        k.sweep(q_fn, [(0, y + a_fn), (0, y + b_fn)], m_fn)
    k.slab(q_fn, y + 18.4, 'rubber')
    for z_ex in (-1.4, 0.0, 1.4):
        k.tube([(fx - 0.6, y + 18.0, z_ex), (fx - 1.0, y + 20.2, z_ex)], 0.42, 'rust', 8 if fine else 5)
    k.lathe([(0.35, 13.8), (0.3, 24.3)], 8 if fine else 5, gw, (71.0, 0, 0))
    k.box(70.8, 20.8, -1.2, 71.2, 21.0, 1.2, gw)
    for s in (1, -1):
        with k.at(72.5, 15.6, s * 3.2 - 0.9, 90, 0, -90):
            k.lathe([(1.0, 0), (1.0, 0.15), (0.5, 0.16), (0.5, 1.6), (1.0, 1.62), (1.0, 1.8)], 12 if fine else 6, 'rust')
    w_fc = float(h.half(0.90)) * 0.95
    k.box(L * 0.395, y - 0.2, -w_fc, L * 0.395 + 0.3, 15.4, w_fc, white)
    return k


def make_bow_hawser(length_m, rise_m, fine=True):
    """Taut heavy ship bow mooring hawser from bollard (origin) straight up to bow chock (+X)."""
    k = Kit(fine)
    rope = ('cloth', rgb(174, 154, 114))
    seg = 6 if fine else 4
    # Loop around bollard waist at y=0.30 m
    n = 12 if fine else 6
    loop = [(0.22 * math.cos(math.tau * i / n), 0.30, 0.22 * math.sin(math.tau * i / n)) for i in range(n + 1)]
    k.tube(loop, 0.048, rope, seg)
    # Taut braided hawser with subtle natural catenary sag
    steps = 12 if fine else 4
    pts = []
    for i in range(steps + 1):
        t = i / steps
        pts.append((0.18 + t * length_m, 0.32 + t * rise_m - 0.28 * 4.0 * t * (1.0 - t), 0.0))
    k.tube(pts, 0.045, rope, seg)
    return k


# ---------------------------------------------------------------------------------------------------- Pillar 4: Quay Apron & Yard Props
def make_forklift(sheet_mat, fine=True):
    """Detailed 1990s counterbalance port forklift truck (~3.4 x 1.35 x 2.3 m)."""
    k = Kit(fine)
    body_c = (G, rgb(186, 94, 30))  # faded industrial orange-ochre
    dark, steel_d = (G, BLACK), (P, rgb(52, 56, 60))

    # Chassis & rounded heavy cast-iron rear counterweight
    k.box(-1.18, 0.24, -0.58, 0.65, 0.96, 0.58, body_c, 'd', bevel=0.06 if fine else 0.0)
    k.box(-1.38, 0.28, -0.56, -0.78, 1.06, 0.56, body_c, 'd', bevel=0.12 if fine else 0.0)
    k.box(-1.42, 0.36, -0.44, -1.34, 0.60, 0.44, dark)  # counterweight bumper & tow pin
    k.box(-0.62, 0.94, -0.52, 0.40, 1.06, 0.52, dark)   # engine deck cover
    # Side counterweight livery badge (big2_sheet Row 3 bottom-right: 0.75..1.0, y=0.875..1.0)
    u0, u1, v0, v1 = 0.754, 0.996, 0.879, 0.996
    uv_fl = [(u0, 1.0 - v1), (u1, 1.0 - v1), (u1, 1.0 - v0), (u0, 1.0 - v0)]
    for sz in (-1, 1):
        pz = sz * 0.595
        q = [(-1.12, 0.42, pz), (-0.18, 0.42, pz), (-0.18, 0.88, pz), (-1.12, 0.88, pz)]
        k.poly(q if sz > 0 else _quad_rev(q), sheet_mat, uv=uv_fl)

    # 4 rubber pneumatic tyres (larger front drive wheels r=0.34 m, smaller rear steer wheels r=0.25 m)
    for wx, wr, wz in ((0.44, 0.34, 0.58), (0.44, 0.34, -0.58), (-0.98, 0.25, 0.52), (-0.98, 0.25, -0.52)):
        with k.at(wx, wr, wz, tilt=90):
            k.lathe([(wr, -0.14), (wr, 0.14), (wr * 0.52, 0.15), (0.0, 0.15)], 12 if fine else 6, 'rubber')
            if fine:
                k.lathe([(wr * 0.48, 0.15), (wr * 0.48, 0.17), (0.0, 0.17)], 8, 'steel')

    # Driver seat, steering wheel & tubular ROPS overhead safety guard cage
    k.box(-0.55, 1.06, -0.24, -0.15, 1.20, 0.24, dark)
    k.box(-0.55, 1.20, -0.24, -0.44, 1.62, 0.24, dark)
    k.bars([(0.32, 0.95, 0.0)], [(0.12, 1.48, 0.0)], 0.055, dark)
    if fine:
        with k.at(0.10, 1.48, 0.0, 0, 28, 0):
            k.lathe([(0.19, -0.02), (0.19, 0.02), (0.15, 0.02), (0.15, -0.02)], 10, dark, cap=False)
    for sx, x0_p, x1_p in ((-1, -0.92, -0.78), (1, 0.48, 0.34)):
        for sz in (-0.52, 0.52):
            k.bars([(x0_p, 0.98, sz)], [(x1_p, 2.18, sz)], 0.065, dark)
    k.box(-0.82, 2.15, -0.55, 0.38, 2.24, 0.55, dark)
    if fine:
        for rz in np.linspace(-0.42, 0.42, 5):
            k.box(-0.78, 2.16, rz - 0.02, 0.34, 2.23, rz + 0.02, dark)
        k.lathe([(0.08, 2.24), (0.08, 2.38), (0.0, 2.40)], 8, ('lamp', rgb(255, 165, 24)), (-0.55, 0, 0))

    # Twin vertical hydraulic mast channels (2.65 m tall), lift cylinder, carriage backrest & forged steel forks!
    for sz in (-0.36, 0.36):
        k.box(0.68, 0.14, sz - 0.07, 0.86, 2.68, sz + 0.07, dark)
    k.tube([(0.77, 0.16, 0.0), (0.77, 2.42, 0.0)], 0.055, 'chrome', 8 if fine else 4)
    k.box(0.70, 2.54, -0.40, 0.86, 2.66, 0.40, dark)
    # Carriage & load backrest grid
    k.box(0.84, 0.16, -0.56, 0.94, 0.92, 0.56, steel_d)
    if fine:
        for gz in np.linspace(-0.48, 0.48, 5):
            k.box(0.86, 0.92, gz - 0.02, 0.92, 1.38, gz + 0.02, dark)
        k.box(0.86, 1.34, -0.52, 0.92, 1.40, 0.52, dark)
    # Tapered forged steel forks
    for sz in (-0.32, 0.32):
        k.box(0.92, 0.14, sz - 0.065, 1.00, 0.62, sz + 0.065, steel_d)
        k.box(0.92, 0.10, sz - 0.065, 2.12, 0.16, sz + 0.065, steel_d)
    return k


def make_weathered_skip(sheet_mat, fine=True):
    """Battered 8-yard yellow steel port/builder's skip UV-mapped to real skip_yellow_s/f.png, loaded with scrap."""
    k = Kit(fine)
    steel_r = 'rust'
    # Flared trapezoidal steel trough: bottom (2.1 x 1.55 m), top (3.55 x 1.72 m), height 1.32 m
    xb0, xb1 = -1.05, 1.05
    xt0, xt1 = -1.78, 1.78
    zb0, zb1 = -0.78, 0.78
    zt0, zt1 = -0.86, 0.86
    H = 1.32

    # Side panels UV-mapped to skip_yellow_s.png (0..0.5, y=0.5..0.75 in big2_sheet)
    uv_s = [(0.005, 0.255), (0.495, 0.255), (0.495, 0.495), (0.005, 0.495)]
    for sz in (-1, 1):
        p_b, p_t = sz * zb1, sz * zt1
        q = [(xb0, 0.0, p_b), (xb1, 0.0, p_b), (xt1, H, p_t), (xt0, H, p_t)]
        k.poly(q if sz > 0 else _quad_rev(q), sheet_mat, uv=uv_s)
        # Inner rusty steel wall
        p_bi, p_ti = sz * (zb1 - 0.05), sz * (zt1 - 0.05)
        qi = [(xb0 + 0.04, 0.06, p_bi), (xb1 - 0.04, 0.06, p_bi), (xt1 - 0.04, H - 0.04, p_ti), (xt0 + 0.04, H - 0.04, p_ti)]
        k.poly(_quad_rev(qi) if sz > 0 else qi, steel_r)
    # Sloped end plates UV-mapped to skip_yellow_f.png (0..0.5, y=0.875..1.0 in big2_sheet)
    uv_e = [(0.005, 0.005), (0.495, 0.005), (0.495, 0.120), (0.005, 0.120)]
    for sx in (-1, 1):
        pb, pt = sx * xb1, sx * xt1
        q = [(pb, 0.0, zb0), (pb, 0.0, zb1), (pt, H, zt1), (pt, H, zt0)]
        k.poly(q if sx > 0 else _quad_rev(q), sheet_mat, uv=uv_e)
        qi = [(pb - sx * 0.05, 0.06, zb0 + 0.05), (pb - sx * 0.05, 0.06, zb1 - 0.05),
              (pt - sx * 0.05, H - 0.04, zt1 - 0.05), (pt - sx * 0.05, H - 0.04, zt0 + 0.05)]
        k.poly(_quad_rev(qi) if sx > 0 else qi, steel_r)

    # Top rolled steel channel rim & 4 proud lifting lugs
    k.box(xt0 - 0.04, H - 0.05, zt0 - 0.04, xt1 + 0.04, H + 0.05, zt0 + 0.06, steel_r)
    k.box(xt0 - 0.04, H - 0.05, zt1 - 0.06, xt1 + 0.04, H + 0.05, zt1 + 0.04, steel_r)
    k.box(xt0 - 0.04, H - 0.05, zt0, xt0 + 0.06, H + 0.05, zt1, steel_r)
    k.box(xt1 - 0.06, H - 0.05, zt0, xt1 + 0.04, H + 0.05, zt1, steel_r)
    if fine:
        for sx in (-1.35, 1.35):
            for sz in (-0.88, 0.88):
                k.box(sx - 0.08, 0.55, sz - 0.06, sx + 0.08, 0.72, sz + 0.06, steel_r)
        # Scrap timber planks, broken pallet & rusted steel rubble inside skip
        k.box(-1.35, 0.45, -0.68, 1.35, 0.92, 0.68, 'gravel', 'd')
        k.bars([(-1.2, 0.85, -0.35), (-0.8, 0.88, 0.25), (0.3, 0.82, -0.42)],
               [(0.9, 1.48, 0.15), (1.35, 1.32, -0.15), (1.55, 1.56, 0.35)], 0.11, 'planks')
    return k


def make_gas_cage(sheet_mat, fine=True):
    """Galvanized mesh gas-cylinder storage cage (1.8 x 1.15 x 2.05 m) with 6 real painted gas bottles."""
    k = Kit(fine)
    galv = 'steel'
    W, D, H = 0.90, 0.58, 2.02
    # Concrete pad + angle-iron steel posts & rails
    k.box(-W - 0.04, 0.0, -D - 0.04, W + 0.04, 0.06, D + 0.04, 'concrete', 'd')
    for sx in (-W, 0.0, W):
        for sz in (-D, D):
            if sx == 0.0 and sz > 0:
                continue
            k.box(sx - 0.03, 0.06, sz - 0.03, sx + 0.03, H, sz + 0.03, galv)
    for y in (0.08, 1.04, H - 0.04):
        k.box(-W, y - 0.025, -D - 0.02, W, y + 0.025, -D + 0.02, galv)
        k.box(-W, y - 0.025, D - 0.02, W, y + 0.025, D + 0.02, galv)
        k.box(-W - 0.02, y - 0.025, -D, -W + 0.02, y + 0.025, D, galv)
        k.box(W - 0.02, y - 0.025, -D, W + 0.02, y + 0.025, D, galv)
    # Sloping corrugated galvanized roof
    k.poly([(-W - 0.08, H + 0.12, -D - 0.08), (W + 0.08, H + 0.12, -D - 0.08),
            (W + 0.08, H, D + 0.10), (-W - 0.08, H, D + 0.10)], ('corrugated', rgb(164, 168, 166)))
    # Wire mesh cage panels (existing 'fence_mesh' alpha-cutout material!)
    k.quads([[(-W, 0.08, D), (W, 0.08, D), (W, H - 0.04, D), (-W, H - 0.04, D)],
             [(W, 0.08, -D), (-W, 0.08, -D), (-W, H - 0.04, -D), (W, H - 0.04, -D)],
             [(-W, 0.08, -D), (-W, 0.08, D), (-W, H - 0.04, D), (-W, H - 0.04, -D)],
             [(W, 0.08, D), (W, 0.08, -D), (W, H - 0.04, -D), (W, H - 0.04, D)]],
            'fence_mesh', uv=[[(0, 0), (3, 0), (3, 3), (0, 3)]] * 4, two=True)
    # Hazard placard on front gate (FLAMMABLE GAS: big2_sheet Row 3 0.5..0.75, y=0.875..1.0)
    uv_haz = [(0.504, 0.005), (0.746, 0.005), (0.746, 0.120), (0.504, 0.120)]
    k.poly([(-0.34, 1.32, D + 0.03), (0.34, 1.32, D + 0.03), (0.34, 1.66, D + 0.03), (-0.34, 1.66, D + 0.03)],
           sheet_mat, uv=uv_haz)
    # 6 upright gas cylinders inside (blue propane & oxblood acetylene/oxygen bottles!)
    b_cols = [rgb(56, 118, 162), rgb(156, 46, 38), rgb(56, 118, 162), rgb(156, 46, 38), rgb(48, 112, 84), rgb(56, 118, 162)]
    spots = [(-0.56, -0.22), (-0.02, -0.24), (0.52, -0.20), (-0.50, 0.22), (0.06, 0.20), (0.56, 0.24)]
    for (bx, bz), bc in zip(spots, b_cols):
        bh = 1.28 if bc == rgb(156, 46, 38) else 0.92
        br = 0.14 if bh > 1.0 else 0.17
        k.lathe([(br, 0.06), (br, bh - 0.18), (br * 0.85, bh - 0.06), (0.04, bh), (0.04, bh + 0.10), (0.0, bh + 0.11)],
                10 if fine else 5, (G, bc), (bx, 0, bz))
    return k


def make_pallet_stack(sheet_mat, fine=True):
    """Weathered stack of 5 slightly skewed timber pallets UV-mapped to real pallet_top_f.png."""
    k = Kit(fine)
    uv_p = [(0.505, 0.255), (0.745, 0.255), (0.745, 0.495), (0.505, 0.495)]
    wood_d = ('wood', rgb(134, 110, 78))
    rng = Random(77)
    for tier in range(5):
        y = tier * 0.155
        yaw = rng.uniform(-5.5, 5.5) if fine else 0.0
        ox, oz = (rng.uniform(-0.04, 0.04), rng.uniform(-0.04, 0.04)) if fine else (0.0, 0.0)
        with k.at(ox, y, oz, yaw):
            # 3 wooden stringer runners + top deck face UV-mapped to real nailed pallet planks
            for sz in (-0.44, 0.0, 0.44):
                k.box(-0.60, 0.0, sz - 0.055, 0.60, 0.115, sz + 0.055, wood_d, 'd')
            k.box(-0.60, 0.115, -0.50, 0.60, 0.148, 0.50, wood_d, 'du')
            k.poly([(-0.60, 0.150, 0.50), (0.60, 0.150, 0.50), (0.60, 0.150, -0.50), (-0.60, 0.150, -0.50)],
                   sheet_mat, uv=uv_p)
    return k


def make_dunnage_pile(fine=True):
    """Stacked rough-sawn timber port dunnage beams with steel strapping bands."""
    k = Kit(fine)
    wood_a = ('planks', rgb(146, 122, 86))
    wood_b = ('wood', rgb(118, 96, 68))
    # Bottom bearers + 3 staggered tiers of heavy square dunnage baulks
    for sx in (-0.95, 0.0, 0.95):
        k.box(sx - 0.08, 0.0, -0.52, sx + 0.08, 0.12, 0.52, wood_b, 'd')
    for row in range(3):
        y = 0.12 + row * 0.17
        n_b = 4 if row < 2 else 3
        for i in range(n_b):
            z = -0.42 + i * 0.27 + (0.05 if row == 1 else 0.0)
            k.box(-1.28 + (i % 2) * 0.06, y, z - 0.08, 1.24 - ((i + row) % 2) * 0.08, y + 0.155, z + 0.08,
                  wood_a if (i + row) % 2 == 0 else wood_b, 'd')
    if fine:
        for sx in (-0.72, 0.72):
            k.box(sx - 0.02, 0.11, -0.51, sx + 0.02, 0.63, 0.51, 'rust')
    return k


def make_wheel_stop(fine=True):
    """Chipped precast concrete / faded yellow parking & loading-bay wheel stop kerb."""
    k = Kit(fine)
    k.extrude([(-0.12, 0.0), (0.12, 0.0), (0.08, 0.15), (-0.08, 0.15)], -0.98, 0.98, 'concrete')
    if fine:
        for sx in (-0.65, 0.0, 0.65):
            k.box(sx - 0.16, 0.145, -0.075, sx + 0.16, 0.158, 0.075, (G, YELLOW))
    return k


def make_yard_bollard(fine=True):
    """Battered steel yellow-and-black banded yard safety bollard (h=1.05 m)."""
    k = Kit(fine)
    n = 10 if fine else 6
    k.lathe([(0.16, 0.0), (0.16, 0.03), (0.10, 0.04), (0.10, 0.68)], n, (G, YELLOW))
    k.lathe([(0.101, 0.68), (0.101, 0.84)], n, (G, BLACK), cap=False)
    k.lathe([(0.10, 0.84), (0.10, 0.99), (0.07, 1.04), (0.0, 1.05)], n, (G, YELLOW), cap=False)
    return k


# ---------------------------------------------------------------------------------------------------- Pillar 5: Warehouses, Market Hall & Station
def make_mill_window_module():
    """Victorian brick warehouse cast-iron window: 1.5 x 1.9 m (651 x 825 u) set back 12 cm (52 u),
    dressed sandstone sill & voussoir segmental arch, dark cast-iron 5x5 glazing bars."""
    w, h = 1280.0, 1536.0
    ow = 651.0       # 1.50 m
    y0 = 330.0
    y1 = 1155.0      # height 825 u = 1.90 m
    reveal = 56.0    # ~12.9 cm real setback
    rise = 112.0

    def make(fine):
        m = Mesh()
        facade.wall(m, w, h, ow, y0, y1, rise, fine, reveal, WALL)
        # Dark cast-iron multi-pane frame & slender glazing bars (rubber/steel dark iron, NOT pale grey!)
        facade.glazing(m, w, h, ow, y0, y1, -reveal + 18.0, kind='casement', cols=5, rows=5,
                       rise=rise, fine=fine, frame='rubber', f=18.0, b=9.0)
        # Dressed sandstone sill projecting with drip edge + voussoir segmental arch
        facade.sill(m, ow, y0, over=52.0, deep=56.0, t=42.0, s=TRIM, fine=fine)
        facade.surround(m, ow, y0, y1, 'voussoir', fine=fine, rise=rise)
        if fine:
            # Subtle stone sill corbel ears & stone tie-plate patress star on pier
            for sx in (-1, 1):
                m.box(sx * (ow / 2 + 12) - 18, y0 - 74, 0, sx * (ow / 2 + 12) + 18, y0 - 40, 32, TRIM, 'b')
            # Cast-iron wall tie patress plate between bays
            m.box(w / 2 - 58, h * 0.50 - 52, 0, w / 2 - 34, h * 0.50 + 52, 14, 'rubber', 'b')
            m.box(w / 2 - 74, h * 0.50 - 12, 0, w / 2 - 18, h * 0.50 + 12, 14, 'rubber', 'b')
        return m
    return make


def make_mill_door_module():
    """Victorian brick warehouse loading bay door with heavy braced timber double doors,
    stone dressings, and projecting iron HOIST BEAM & PULLEY WHEEL over the yard."""
    w, h = 1280.0, 1536.0

    def make(fine):
        m = Mesh()
        ow, y1 = w - 280.0, h - 310.0
        facade.wall(m, w, h, ow, 0, y1, 0, fine, 140.0)
        m.rect(-ow / 2, 0, ow / 2, y1, -136, 'planks', 0.5)
        for i in range(2):
            x0, x1 = (-ow / 2, -6) if i == 0 else (6, ow / 2)
            m.box(x0, 12, -132, x1, y1, -104, 'planks', 'b')
            for y in (170, y1 * 0.5, y1 - 150):
                m.box(x0 + 18, y, -104, x1 - 18, y + 66, -86, PAINT, 'b')
            if fine:
                # Heavy iron strap hinges
                for hy in (200, y1 - 120):
                    hx0, hx1 = (x0 + 6, x0 + 210) if i == 0 else (x1 - 210, x1 - 6)
                    m.box(hx0, hy, -86, hx1, hy + 26, -78, 'rubber', 'b')
        # Dressed stone lintel & granite wheel-guard bollards at jambs
        m.box(-ow / 2 - 70, y1, -20, ow / 2 + 70, y1 + 132, 22, TRIM, 'b', bevel=6 if fine else 0)
        for sx in (-1, 1):
            x = sx * (ow / 2 + 34)
            m.box(x - 36, 0, 0, x + 36, 330, 48, 'granite', 'bd', bevel=8 if fine else 0)
        # Projecting steel I-beam HOIST CATHEAD + pulley wheel over the yard!
        yb = y1 + 160.0
        m.box(-28, yb, -20, 28, yb + 74, 440, 'rubber', 'b')
        m.box(-46, yb, -20, 46, yb + 14, 440, 'rubber', 'b')
        m.box(-46, yb + 60, -20, 46, yb + 74, 440, 'rubber', 'b')
        if fine:
            # Diagonal iron brace + pulley wheel & hanging chain hook
            m.tube([(0, y1 + 35, 16), (0, yb + 12, 310)], 14, 'rubber', 6)
            m.lathe([(64, -18), (64, 18), (22, 22), (0, 22)], 10, 'steel', (0, yb - 46, 385), cap=False)
            m.tube([(0, yb - 46, 385), (0, yb - 280, 385)], 7, 'rust', 5)
        return m
    return make


def make_mill_blank_module():
    """Warehouse brick pier with heavy cast-iron rainwater downpipe, hopper head & ear brackets."""
    w, h = 1280.0, 1536.0

    def make(fine):
        m = Mesh().rect(-w / 2, 0, w / 2, h, 0, WALL)
        if fine:
            # Heavy dark cast-iron downpipe + rectangular decorative hopper head
            m.lathe([(24, 0), (24, h - 135), (68, h - 72), (68, h - 22), (76, h - 18), (76, h)],
                    8, 'rubber', (0, 0, 62), cap=False)
            for y in (160, h * 0.5, h - 240):
                m.box(-54, y - 16, 0, 54, y + 16, 54, 'rubber', 'bdu')
                m.lathe([(30, y - 14), (30, y + 14)], 6, 'rubber', (0, 0, 62), cap=False)
        else:
            m.box(-22, 0, 14, 22, h, 62, 'rubber', 'bdu')
        return m
    return make


def make_warehouse_hoist_prop(fine=True):
    """Standalone roof-level warehouse hoist beam cathead, diagonal strut, pulley wheel, chain & loading hatch
    for brick warehouses that have upper-floor mill windows over yards."""
    k = Kit(fine)
    iron = (P, DARK_IRON)
    # Recessed dark timber loading door surround (1.6 x 2.2 m) + stone lintel
    k.box(-0.92, -2.35, -0.04, 0.92, 0.08, 0.14, 'sandstone', 'b')
    k.box(-0.78, -2.28, -0.02, 0.78, -0.08, 0.07, ('planks', rgb(72, 50, 34)), 'b')
    k.box(-0.025, -2.28, 0.06, 0.025, -0.08, 0.10, iron)
    # Heavy projecting steel I-beam hoist cathead (1.80 m out over the yard!)
    k.box(-0.08, 0.18, -0.10, 0.08, 0.48, 1.80, iron)
    k.box(-0.16, 0.14, -0.10, 0.16, 0.21, 1.80, iron)
    k.box(-0.16, 0.45, -0.10, 0.16, 0.52, 1.80, iron)
    # Diagonal iron brace back to wall + cast-iron pulley sheave & hanging chain/hook
    k.bars([(0.0, -0.58, 0.06)], [(0.0, 0.18, 1.25)], 0.085, iron)
    if fine:
        _add_sheave(k, 0.0, -0.04, 1.60, r=0.26, axis='x', mat='steel', fine=True)
        k.bars([(0.0, -0.04, 1.60)], [(0.0, -2.10, 1.60)], 0.032, 'rust')
        k.box(-0.09, -2.32, 1.52, 0.09, -2.06, 1.68, iron)
    return k


def _add_gilt_extruded_letters(k, text, x, y, z, height, wide=0.0, deep=0.14, face_extra=0.015):
    """Raised gilt letters with dark bronze-black extruded 3D side returns so they pop crisply."""
    dark_side = (G, rgb(24, 20, 16))
    # Dark 3D extruded body
    k.letters(text, x, y, z, height, dark_side, wide=wide, deep=deep)
    # Bright raised gilt front face cleanly proud of the dark side!
    k.letters(text, x, y, z + deep, height, 'gilt', wide=wide, deep=face_extra)


def _add_dome_standing_seams(k, x, y, z, r, h, n_seams=24, mat='copper', fine=True):
    """24 raised standing-seam batten rolls running from dome cornice up to lantern collar."""
    if not fine:
        n_seams = max(8, n_seams // 3)
    t = np.linspace(0.0, math.pi / 2 - 0.16, 10 if fine else 5)
    sin_max = math.sin(math.pi / 2 - 0.16)
    for i in range(n_seams):
        a = math.tau * i / n_seams
        ca, sa = math.cos(a), math.sin(a)
        pts = np.array([
            (x + (r * math.cos(q) + 0.032) * ca,
             y + h * math.sin(q) / sin_max,
             z - (r * math.cos(q) + 0.032) * sa)
            for q in t
        ])
        k.line(pts, 0.048, mat, 0.052, up=(ca, 0.35, -sa))


def make_market_trim(fine=True):
    """Overlay architectural upgrade for Market Hall (aligned to market.0.0 local frame):
    - 24 raised copper standing seams on all 4 corner domes + 16 on central cupola
    - Raised gilt MARKET letters with dark 3D extruded sides over both front & back arches
    - Cast-iron rainwater downpipes & hoppers at corner tower junctions."""
    k = Kit(fine)
    D = 30.0
    for turn in (0, 180):
        with k.at(0, 0, 0, turn):
            # Raised gilt MARKET letters with dark extruded side (exact 1.10 m match -> zero double edge!)
            _add_gilt_extruded_letters(k, 'MARKET', 0.0, 10.35, D + 0.005, 1.10, deep=0.14, face_extra=0.018)
            # 4 corner tower copper domes: 24 raised standing seams each + cornice copper drip flashing
            for s in (-1, 1):
                _add_dome_standing_seams(k, s * 12.6, 15.5, D - 3.1, 2.86, 3.62, n_seams=24, mat='copper', fine=fine)
                # Cast-iron rainwater downpipe tucked beside corner tower
                if fine:
                    px, pz = s * 9.35, D + 0.08
                    k.tube([(px, 0.1, pz), (px, 12.0, pz)], 0.065, (P, DARK_IRON), 6)
                    k.box(px - 0.16, 11.75, pz - 0.12, px + 0.16, 12.12, pz + 0.14, (P, DARK_IRON))
    # Central octagonal cupola: 16 copper standing seams
    if fine:
        _add_dome_standing_seams(k, 0.0, 19.1, 0.0, 3.65, 3.8, n_seams=16, mat='copper', fine=True)
    return k


def make_station_trim(fine=True):
    """Overlay architectural upgrade for Kingsmere Central station (aligned to station.0.0 local frame):
    - Raised gilt KINGSMERE CENTRAL letters with dark 3D extruded sides over front arches
    - Copper standing seams on clock tower copper lantern spire
    - Cast-iron rainwater downpipes flanking central pavilion."""
    k = Kit(fine)
    FRONT = 26.0
    zc = FRONT + 1.6
    # Raised gilt KINGSMERE CENTRAL letters with dark extruded sides (z = zc + 0.10..0.28)
    _add_gilt_extruded_letters(k, 'KINGSMERE CENTRAL', 0.0, 13.05, zc + 0.10, 1.36, wide=23.0, deep=0.16, face_extra=0.020)
    # Standing seams on clock tower copper spire at (-32.5, 46.0..50.6, FRONT - 3.0)
    if fine:
        tx, tz = -32.5, FRONT - 3.0
        for i in range(16):
            a = math.tau * i / 16
            ca, sa = math.cos(a), math.sin(a)
            pts = np.array([
                (tx + 1.18 * ca, 48.2, tz + 1.18 * sa),
                (tx + 0.14 * ca, 50.65, tz + 0.14 * sa),
            ])
            k.line(pts, 0.04, 'copper', 0.045, up=(ca, 0.4, sa))
        # Cast-iron rainwater downpipes flanking the central entrance pavilion
        for sx in (-13.65, 13.65):
            k.tube([(sx, 0.1, zc - 0.1), (sx, 17.0, zc - 0.1)], 0.07, (P, DARK_IRON), 6)
            k.box(sx - 0.18, 16.7, zc - 0.24, sx + 0.18, 17.1, zc + 0.08, (P, DARK_IRON))
    return k


# ---------------------------------------------------------------------------------------------------- Placement Helpers
def check_clear(x, z, tpnt, wpnt, trkp, existing_xy, min_car=4.2, min_walk=2.2, min_rail=4.5, min_prop=2.4):
    if len(tpnt) and float(np.hypot(tpnt[:, 0] - x, tpnt[:, 2] - z).min()) / M < min_car:
        return False
    if len(trkp) and float(np.hypot(trkp[:, 0] - x, trkp[:, 2] - z).min()) / M < min_rail:
        return False
    if len(wpnt):
        valid_w = wpnt[np.isfinite(wpnt[:, 0]) & np.isfinite(wpnt[:, 1])]
        if len(valid_w) and float(np.hypot(valid_w[:, 0] - x, valid_w[:, 1] - z).min()) / M < min_walk:
            return False
    if existing_xy is not None and len(existing_xy):
        if float(np.hypot(existing_xy[:, 0] - x, existing_xy[:, 1] - z).min()) / M < min_prop:
            return False
    return True


# ---------------------------------------------------------------------------------------------------- Main Refit
def refit(old_dir, new_dir):
    t0 = time.time()
    old_dir, new_dir = Path(old_dir), Path(new_dir)
    if old_dir.resolve() == new_dir.resolve():
        raise ValueError('OLD and NEW folders must differ')
    new_dir.mkdir(parents=True, exist_ok=True)

    head, order, sec = load_trc(old_dir / 'city.trc')
    pnam = sec[b'PNAM'].decode().rstrip('\0').split('\0')
    if any(n.startswith(PREFIX) for n in pnam):
        print('fit_s_big2 already applied')
        return

    # Snapshot strict collision/climbing invariants before any edit
    body_old = sec[b'BODY']
    part_old = sec[b'PART']
    ladr_old = sec[b'LADR']
    plat_old = sec[b'PLAT']
    prsm_old = sec[b'PRSM']
    door_old = sec[b'DOOR']
    n_hold_old = len(sec[b'HOLD']) // 48
    n_room_old = len(sec[b'ROOM']) // 84
    old_meshes = np.frombuffer(sec[b'MESH'], MESH)
    tris_before_0 = int(old_meshes['count'][:, 0].sum() // 3)
    tris_before_1 = int(old_meshes['count'][:, 1].sum() // 3)

    # 1. Append +1 texture layer 'big2_sheet' (1024x1024) to city.tex
    mats, sheet_mat_idx = refit_city_tex(old_dir / 'city.tex', new_dir / 'city.tex', sec)
    # Register ALL city.trc MATS (including fence_mesh, shrub_2, big2_sheet) in mesh.MAT
    import mesh as mesh_mod
    for idx_m, nm_m in enumerate(mats):
        mesh_mod.MAT[nm_m] = idx_m
    assert kit.mat('big2_sheet') == sheet_mat_idx

    first_prop = head[3]
    repls = {}
    near_ov = {}

    # 2. Pillar 1 & 5: Rebuild glass tower, lobby, and warehouse facade modules in-place
    H = 1536.0
    mod_builders = {
        'glass_a':    make_curtain_module(1024.0, H, spandrel=0.28, mull=35.0, deep=48.0, fin=False, dark='alu'),
        'glass_b':    make_curtain_module(1024.0, H, spandrel=0.20, mull=35.0, deep=46.0, fin=False, dark='alu'),
        'glass_fin':  make_curtain_module(1024.0, H, spandrel=0.24, mull=38.0, deep=58.0, fin=True,  dark='steel'),
        'glass_dark': make_curtain_module(1536.0, H, spandrel=0.30, mull=44.0, deep=64.0, fin=False, dark='metal'),
        'lobby':      make_lobby_module(2048.0, 2304.0, doors=False),
        'lobby_door': make_lobby_module(2048.0, 2304.0, doors=True),
        'mill':       make_mill_window_module(),
        'mill_door':  make_mill_door_module(),
        'mill_blank': make_mill_blank_module(),
    }
    for mname, fn in mod_builders.items():
        mi = facade.NAMES.index(mname)
        repls[mi] = encode_lods_pair((fn(True), fn(False)))
    print(f'Rebuilt {len(mod_builders)} facade modules (glass towers, lobbies, warehouses)', flush=True)

    # 3. Pillar 2 & 3: Rebuild cranes, straddle carriers, container ship & container stacks in-place
    prop_builders = {
        'gantry':         (lambda f: make_upgraded_gantry('big2_sheet', load=True, fine=f), 120.0),
        'gantry_idle':    (lambda f: make_upgraded_gantry('big2_sheet', load=False, fine=f), 120.0),
        'luffing_a':      (lambda f: make_upgraded_luffing(32.0, 24.0, fine=f), 120.0),
        'luffing_b':      (lambda f: make_upgraded_luffing(-18.0, 26.0, fine=f), 120.0),
        'luffing_c':      (lambda f: make_upgraded_luffing(12.0, 22.0, fine=f), 120.0),
        'straddle':       (lambda f: make_upgraded_straddle('big2_sheet', fine=f), 120.0),
        'stack_a':        (lambda f: make_upgraded_stack(1, 4, 6, 4, fine=f), 120.0),
        'stack_b':        (lambda f: make_upgraded_stack(2, 4, 6, 4, fine=f), 120.0),
        'stack_c':        (lambda f: make_upgraded_stack(3, 4, 5, 3, fine=f), 120.0),
        'container':      (lambda f: make_single_container(fine=f), 120.0),
        'container_ship': (lambda f: make_upgraded_container_ship(fine=f), 120.0),
    }
    for pname, (fn, near_m) in prop_builders.items():
        if pname in pnam:
            mi = first_prop + pnam.index(pname)
            m0, m1 = fn(True), fn(False)
            repls[mi] = encode_lods_pair((m0, m1))
            near_ov[mi] = near_m
            print(f'  rebuilt prop {pname:16s} lod0={m0.triangles():6d} lod1={m1.triangles():5d} tris', flush=True)

    # Compact & apply all in-place mesh replacements
    compact_and_replace_meshes(sec, repls, near_ov)

    # 4. Append new Big2 props (ground-level props get real BODY specs appended at end; >3 m props get None)
    def _fbox(matter, x0, y0, z0, x1, y1, z1, mass=1500.0):
        return bodies.fixed(matter, bodies.box(x0 * M, y0 * M, z0 * M, x1 * M, y1 * M, z1 * M), mass=mass)

    prop_specs = [
        # Ground-level yard & lobby props (each has its own BODY appended at end of BODY/PART!)
        (f'{PREFIX}forklift',      make_forklift('big2_sheet', True),       make_forklift('big2_sheet', False),       55.0, 280.0,
         _fbox('steel', -1.42, 0.0, -0.68, 2.12, 2.25, 0.68, 3200.0)),
        (f'{PREFIX}skip',          make_weathered_skip('big2_sheet', True), make_weathered_skip('big2_sheet', False), 55.0, 280.0,
         _fbox('steel', -1.78, 0.0, -0.88, 1.78, 1.35, 0.88, 2500.0)),
        (f'{PREFIX}gas_cage',      make_gas_cage('big2_sheet', True),       make_gas_cage('big2_sheet', False),       45.0, 220.0,
         _fbox('steel', -0.94, 0.0, -0.62, 0.94, 2.08, 0.62, 1200.0)),
        (f'{PREFIX}pallet_stack',  make_pallet_stack('big2_sheet', True),   make_pallet_stack('big2_sheet', False),   40.0, 200.0,
         _fbox('wood', -0.64, 0.0, -0.54, 0.64, 0.80, 0.54, 240.0)),
        (f'{PREFIX}dunnage_pile',  make_dunnage_pile(True),                 make_dunnage_pile(False),                 40.0, 200.0,
         _fbox('wood', -1.30, 0.0, -0.54, 1.30, 0.65, 0.54, 480.0)),
        (f'{PREFIX}wheel_stop',    make_wheel_stop(True),                   make_wheel_stop(False),                   30.0, 140.0,
         None),  # low 15 cm kerb stop
        (f'{PREFIX}bollard_yard',  make_yard_bollard(True),                 make_yard_bollard(False),                 35.0, 180.0,
         bodies.fixed('steel', bodies.drum(0.14 * M, 0.0, 1.05 * M), mass=350.0)),
        (f'{PREFIX}tower_planter', make_tower_planter(True),                make_tower_planter(False),                40.0, 220.0,
         _fbox('stone', -0.56, 0.0, -0.56, 0.56, 0.76, 0.56, 650.0)),
        (f'{PREFIX}tower_board_0', make_tower_board('big2_sheet', 0, True), make_tower_board('big2_sheet', 0, False), 40.0, 220.0,
         _fbox('steel', -0.74, 0.0, -0.18, 0.74, 2.22, 0.18, 400.0)),
        (f'{PREFIX}tower_board_1', make_tower_board('big2_sheet', 1, True), make_tower_board('big2_sheet', 1, False), 40.0, 220.0,
         _fbox('steel', -0.74, 0.0, -0.18, 0.74, 2.22, 0.18, 400.0)),
        # Overhead (>3 m) architectural trims & ship bow mooring hawser (no player body needed!)
        (f'{PREFIX}hoist_beam',    make_warehouse_hoist_prop(True),         make_warehouse_hoist_prop(False),         55.0, 260.0, None),
        (f'{PREFIX}market_trim',   make_market_trim(True),                  make_market_trim(False),                 120.0, 520.0, None),
        (f'{PREFIX}station_trim',  make_station_trim(True),                 make_station_trim(False),                120.0, 560.0, None),
        (f'{PREFIX}bow_hawser',    make_bow_hawser(15.5, 7.2, True),        make_bow_hawser(15.5, 7.2, False),        65.0, 340.0, None),
    ]
    mesh_map = append_new_props(head, sec, prop_specs)

    # 5. Place new Things with strict ground height & clearance verification
    th = np.frombuffer(sec[b'THNG'], THING).copy()
    live = th[th['far'] > 0]
    tpnt = np.frombuffer(sec[b'TPNT'], '<f4').reshape(-1, 3)
    wpnt = np.frombuffer(sec[b'WPNT'], '<f4').reshape(-1, 2)
    trkp = np.frombuffer(sec[b'TRKP'], '<f4').reshape(-1, 4)
    q_ground = ground_fn(sec)
    additions = []
    counts = Counter()

    def add_ground(pname, u, v, yaw_deg, tint=WHITE, seed=0, force_y=None):
        x, z = u * S, v * S
        h_g, sf = q_ground(x, z)
        y = force_y if force_y is not None else h_g
        mi, far = mesh_map[pname]
        additions.append(make_thing((x, y, z), yaw_deg, mi, far, tint, seed or mix32(int(x) ^ int(z))))
        counts[pname] += 1

    # 5a. Market Hall & Station architectural trim overlays (exact origin & yaw of market.0.0 and station.0.0!)
    for src_name, trim_name in (('market.0.0', f'{PREFIX}market_trim'), ('station.0.0', f'{PREFIX}station_trim')):
        if src_name in pnam:
            smi = first_prop + pnam.index(src_name)
            rows = live[(live['mesh'] & 0xFFFF) == smi]
            if len(rows):
                r0 = rows[0]
                mi, far = mesh_map[trim_name]
                yaw_d = float(r0['yaw']) * 360.0 / 65536.0
                additions.append(make_thing(tuple(map(float, r0['p'])), yaw_d, mi, far, WHITE, mix32(smi)))
                counts[trim_name] += 1

    # 5b. Warehouse upper-floor hoist beams over the yard (12_offices right warehouse & 14_warehouse_12m)
    facs = np.frombuffer(sec[b'FACD'], FACADE)
    grid = np.frombuffer(sec[b'GRID'], '<u2')
    mill_id = facade.NAMES.index('mill')
    mi_hoist, far_hoist = mesh_map[f'{PREFIX}hoist_beam']
    for fi, f in enumerate(facs):
        u, v = float(f['o'][0]) / S, float(f['o'][2]) / S
        # Target upper mill walls (y >= 3.5 m, rows >= 2) of docks/offices brick warehouses
        if not (360.0 < u < 448.0 and 385.0 < v < 450.0 and f['o'][1] / M > 3.2 and f['rows'] >= 2):
            continue
        g = grid[f['grid']:f['grid'] + f['cols'] * f['rows']]
        if mill_id not in g:
            continue
        # Place hoist beam cleanly at top-storey loading bay (bay 1 or center bay) facing outward
        ax, az = float(f['along'][0]), float(f['along'][1])
        nx, nz = az, -ax  # outward wall normal
        bay_i = int(f['cols']) // 2
        s_along = (bay_i + 0.5) * float(f['cell'][0])
        wx = float(f['o'][0]) + ax * s_along + nx * 12.0
        wz = float(f['o'][2]) + az * s_along + nz * 12.0
        wy = float(f['o'][1]) + (float(f['rows']) - 0.12) * float(f['cell'][1])
        # Local +z of hoist_beam points outward along (nx, nz): a = atan2(nx, -nz)
        yaw_h = math.degrees(math.atan2(nx, -nz))
        additions.append(make_thing((wx, wy, wz), yaw_h, mi_hoist, far_hoist, WHITE, mix32(fi)))
        counts[f'{PREFIX}hoist_beam'] += 1

    # 5c. Glass Tower Lobby Plant Tubs & Corporate Name Boards (around The Drum, Wedge B, Wedge A, Tern Tower)
    # Verified open plaza spots around lobbies (clear of carriageway & kerb)
    lobby_placements = [
        # The Drum (center 412, 385, r=12.5m ~ 5.3 blk -> wall at ~417.3, 381..389): visible in 12_offices, 06_drum_40m & 13_drum_lobby_8m!
        (f'{PREFIX}tower_planter', 417.9, 382.2, 18.0),
        (f'{PREFIX}tower_planter', 418.4, 386.8, -12.0),
        (f'{PREFIX}tower_planter', 415.8, 379.5, 42.0),
        (f'{PREFIX}tower_board_0', 419.1, 384.2, 58.0),
        # Wedge B (center 420, 372, north/east faces visible in 06_drum_40m left!)
        (f'{PREFIX}tower_planter', 426.2, 373.5, 9.0),
        (f'{PREFIX}tower_planter', 425.2, 376.4, 9.0),
        (f'{PREFIX}tower_board_1', 426.6, 374.9, 62.0),
        # Wedge A (center 378, 366, facing docks road)
        (f'{PREFIX}tower_planter', 376.8, 359.2, 32.0),
        (f'{PREFIX}tower_planter', 380.8, 361.4, 32.0),
        (f'{PREFIX}tower_board_0', 378.8, 360.2, 148.0),
        # Tern Tower lobby (394.09, 378.66)
        (f'{PREFIX}tower_planter', 392.4, 376.6, 32.0),
        (f'{PREFIX}tower_planter', 396.4, 379.0, 32.0),
    ]
    for pname, u, v, yaw_d in lobby_placements:
        x, z = u * S, v * S
        _, sf = q_ground(x, z)
        if (sf & 8) == 0 and (sf & 4) == 0:  # never on road carriageway or water!
            add_ground(pname, u, v, yaw_d)

    # 5d. Quay Apron & Yard Clutter (View 12 right yard: u=432..443, v=379..392; View 11 left apron: u=382..404, v=344..356)
    # Carefully curated on verified SURF==0 open yard concrete (zero road/rail/walker obstruction!)
    yard_placements = [
        # --- View 12 RIGHT YARD (directly visible in 05_12_offices right beside red-brick warehouse!) ---
        (f'{PREFIX}forklift',      437.4, 383.8, 138.0),  # parked counterbalance forklift truck!
        (f'{PREFIX}skip',          438.2, 382.0, 26.0),   # battered yellow steel skip loaded with scrap (cleanly inside frame!)
        (f'{PREFIX}gas_cage',      438.4, 386.6, 145.0),  # galvanized mesh gas-cylinder cage facing street
        (f'{PREFIX}pallet_stack',  435.5, 385.8, 14.0),   # weathered timber pallet stack
        (f'{PREFIX}pallet_stack',  436.3, 386.3, 28.0),   # second slightly skewed stack
        (f'{PREFIX}dunnage_pile',  438.4, 381.4, -22.0),  # rough-sawn timber dunnage baulks
        (f'{PREFIX}wheel_stop',    434.8, 383.2, -32.0),  # bay wheel stops
        (f'{PREFIX}wheel_stop',    436.4, 380.6, -32.0),
        (f'{PREFIX}bollard_yard',  434.2, 386.6, 0.0),    # yellow/black yard protection bollards
        (f'{PREFIX}bollard_yard',  437.8, 389.2, 0.0),
        (f'{PREFIX}bollard_yard',  433.6, 388.5, 0.0),
        # --- View 11 LEFT APRON & CONTAINER YARD (directly visible in 04_11_docks left & 07_crane_15m!) ---
        (f'{PREFIX}forklift',      387.8, 353.2, -38.0),  # forklift truck parked near straddle apron!
        (f'{PREFIX}skip',          386.4, 354.4, 18.0),   # weathered yellow skip on port apron
        (f'{PREFIX}gas_cage',      389.4, 352.6, 132.0),  # galvanized gas cage near quay works
        (f'{PREFIX}pallet_stack',  384.6, 352.2, 22.0),   # wooden pallets right on View 11 left apron
        (f'{PREFIX}pallet_stack',  385.3, 351.8, -8.0),
        (f'{PREFIX}dunnage_pile',  386.4, 350.6, 115.0),  # timber dunnage baulks
        (f'{PREFIX}wheel_stop',    384.2, 353.8, 125.0),
        (f'{PREFIX}wheel_stop',    386.8, 355.2, 125.0),
        (f'{PREFIX}bollard_yard',  383.6, 351.2, 0.0),
        (f'{PREFIX}bollard_yard',  389.2, 352.8, 0.0),
        (f'{PREFIX}bollard_yard',  395.2, 346.2, 0.0),
        (f'{PREFIX}pallet_stack',  397.8, 345.2, 9.0),    # apron pallet stack near crane leg
        (f'{PREFIX}dunnage_pile',  400.6, 345.6, 18.0),
        # --- Near container stacks (08_containers_6m background yard edge) ---
        (f'{PREFIX}bollard_yard',  446.2, 366.8, 0.0),
        (f'{PREFIX}bollard_yard',  445.4, 371.6, 0.0),
        (f'{PREFIX}pallet_stack',  444.8, 373.8, 16.0),
    ]
    for pname, u, v, yaw_d in yard_placements:
        x, z = u * S, v * S
        h_g, sf = q_ground(x, z)
        # Strict safety: NEVER place on road (sf&8), water (sf&4), or building (sf&16), or close to railway tracks!
        if (sf & (4 | 8 | 16)) != 0:
            print(f'  SKIP {pname} at ({u:.1f},{v:.1f}) surf={sf}', flush=True)
            continue
        if len(trkp) and float(np.hypot(trkp[:, 0] - x, trkp[:, 2] - z).min()) / M < 4.0:
            print(f'  SKIP {pname} at ({u:.1f},{v:.1f}) near rail', flush=True)
            continue
        add_ground(pname, u, v, yaw_d)

    # 5e. Taut bow mooring hawsers from container_ship bow fairlead to nearest quay bollards!
    if 'container_ship' in pnam and 'bollard_quay' in pnam:
        si = first_prop + pnam.index('container_ship')
        bi = first_prop + pnam.index('bollard_quay')
        s_rows = live[(live['mesh'] & 0xFFFF) == si]
        b_rows = live[(live['mesh'] & 0xFFFF) == bi]
        if len(s_rows) and len(b_rows):
            st = s_rows[0]
            sa_rad = float(st['yaw']) * math.tau / 65536.0
            ca, sa = math.cos(sa_rad), math.sin(sa_rad)
            # Ship forecastle bow chock at local (x=+76.0 m, z=-4.5 m quay-side)
            bx_ship = float(st['p'][0]) + (ca * 76.0 - sa * 4.5) * M
            bz_ship = float(st['p'][2]) + (sa * 76.0 + ca * 4.5) * M
            # Find 2 quay bollards closest to the bow fairlead (ahead of bow, u ~ 438..452)
            dists = np.hypot(b_rows['p'][:, 0] - bx_ship, b_rows['p'][:, 2] - bz_ship) / M
            order_b = np.argsort(dists)
            mi_haw, far_haw = mesh_map[f'{PREFIX}bow_hawser']
            placed_bow = 0
            for idx_b in order_b[:6]:
                bp = b_rows['p'][idx_b]
                d_m = float(dists[idx_b])
                if 8.0 < d_m < 24.0 and placed_bow < 2:
                    ang = math.degrees(math.atan2(bz_ship - float(bp[2]), bx_ship - float(bp[0])))
                    sc_haw = d_m / 15.5
                    additions.append(make_thing((float(bp[0]), float(bp[1]), float(bp[2])), ang,
                                                mi_haw, far_haw, WHITE, mix32(idx_b), scale=sc_haw))
                    counts[f'{PREFIX}bow_hawser'] += 1
                    placed_bow += 1

    # 6. Insert all new Things & remap ROOM/HOLD/CFIT/finds.json cleanly
    remap = insert_things(sec, th, additions)

    # 7. Verify ALL strict budgets & invariants
    assert sec[b'BODY'][:len(body_old)] == body_old, 'Existing BODY rows modified!'
    assert sec[b'PART'][:len(part_old)] == part_old, 'Existing PART rows modified!'
    assert sec[b'LADR'] == ladr_old, 'LADR modified!'
    assert sec[b'PLAT'] == plat_old, 'PLAT modified!'
    assert sec[b'PRSM'] == prsm_old, 'PRSM modified!'
    assert sec[b'DOOR'] == door_old, 'DOOR modified!'
    assert len(sec[b'HOLD']) // 48 == n_hold_old, 'HOLD count changed!'
    assert len(sec[b'ROOM']) // 84 == n_room_old, 'ROOM count changed!'
    assert head[4] - head[3] == len(sec[b'BODY']) // bodies.BODY.itemsize, 'BODY length mismatch!'
    assert head[4] - head[3] == len(sec[b'PNAM'].decode().rstrip('\0').split('\0')), 'PNAM length mismatch!'

    new_meshes = np.frombuffer(sec[b'MESH'], MESH)
    tris_after_0 = int(new_meshes['count'][:, 0].sum() // 3)
    tris_after_1 = int(new_meshes['count'][:, 1].sum() // 3)
    delta_0 = tris_after_0 - tris_before_0
    delta_1 = tris_after_1 - tris_before_1
    delta_tot = delta_0 + delta_1
    print(f'TRIANGLES: lod0 {tris_before_0:,} -> {tris_after_0:,} ({delta_0:+,}) | '
          f'lod1 {tris_before_1:,} -> {tris_after_1:,} ({delta_1:+,}) | total delta {delta_tot:+,}', flush=True)
    assert delta_tot <= 400000, f'Triangle budget exceeded: {delta_tot:+,} > +400,000!'

    # Write finds.json atomically if present
    finds = old_dir / 'finds.json'
    if finds.exists():
        records = json.loads(finds.read_text('utf8'))
        for rec in records:
            rec['thing'] = int(remap[rec['thing']])
        tmp_f = new_dir / 'finds.json.new'
        tmp_f.write_text(json.dumps(records, indent=2) + '\n', encoding='utf8', newline='\n')
        os.replace(tmp_f, new_dir / 'finds.json')

    save_trc(new_dir / 'city.trc', head, order, sec)
    trc_mb = (new_dir / 'city.trc').stat().st_size / 1e6
    tex_mb = (new_dir / 'city.tex').stat().st_size / 1e6
    print(f'fit_s_big2 DONE in {time.time() - t0:.1f}s | city.trc={trc_mb:.2f} MB, city.tex={tex_mb:.2f} MB | '
          f'added={dict(sorted(counts.items()))}', flush=True)


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit('usage: run.py fit_s_big2 OLD NEW')
    refit(sys.argv[1], sys.argv[2])
