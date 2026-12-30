"""run.py fit_s_market OLD_FOLDER NEW_FOLDER.

Composable market, halls, kiosks & seaside goods refit:
  - Refits 'goods' and 'wares' and appends 6 new photographic sheets ('goods_food',
    'goods_misc', 'goods_back_a'..'d') into city.tex (99 -> 105 pics) & city.trc MATS/MTAB.
  - Rebuilds all outdoor market stall & trade props (grounded frame, separate stall_rolled,
    6x4 brightness-relief beds at true physical scale, zero repeats, 3D edge-breaking pieces).
  - Surgically upgrades Market Hall (market.0.*) near LOD (preserving architecture, lights,
    fascia signs & far LOD untouched): 34 interior stalls, 24 interior 25 cm deep back-wall
    shelves, and 24 exterior arched shop windows with 25 cm deep shelves + sill displays.
  - Surgically upgrades Fish Market (fish_market.0.0) near LOD (preserving architecture, clock,
    signs & far LOD untouched): 16 chilled stainless-rimmed ice counters with relief & 3D fish.
  - Rebuilds Pier (pier.*.*) with 25 cm deep photographic kiosk back shelves, upgraded counter
    wares, no baked winter deckchairs, disabled old chair prisms, and pier_chair_g/w props.
  - Upgrades all 13 front_* beach kiosk counters in near form (far form untouched at 48 tris).
All lookups are by PNAM / MATS / PICTURES name, never hardcoded row numbers.
"""
import math
import os
import shutil
import struct
import sys
import types
from pathlib import Path

import numpy as np
from PIL import Image


def _install_fallbacks():
    """Provide lightweight pure-NumPy shims ONLY when optional packages (mapbox_earcut, scipy) are absent."""
    try:
        import mapbox_earcut  # noqa: F401
    except ImportError:
        mod = types.ModuleType('mapbox_earcut')

        def _area2(pts, ring):
            x = pts[ring, 0]
            y = pts[ring, 1]
            return float(np.sum(x * np.roll(y, -1) - np.roll(x, -1) * y))

        def _in_tri(ax, ay, bx, by, cx, cy, px, py):
            c1 = (bx - ax) * (py - ay) - (by - ay) * (px - ax)
            c2 = (cx - bx) * (py - by) - (cy - by) * (px - bx)
            c3 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx)
            return c1 >= -1e-11 and c2 >= -1e-11 and c3 >= -1e-11

        def _bridge_hole(pts, poly, hole):
            hm = max(range(len(hole)), key=lambda i: (pts[hole[i], 0], -pts[hole[i], 1]))
            mi = hole[hm]
            mx, my = float(pts[mi, 0]), float(pts[mi, 1])
            n = len(poly)
            best_x = float('inf')
            best_edge = -1
            for i in range(n):
                a, b = poly[i], poly[(i + 1) % n]
                ax, ay = float(pts[a, 0]), float(pts[a, 1])
                bx, by = float(pts[b, 0]), float(pts[b, 1])
                if (ay > my) == (by > my) or ay == by:
                    continue
                ix = ax + (my - ay) * (bx - ax) / (by - ay)
                if ix >= mx - 1e-11 and ix < best_x:
                    best_x = ix
                    best_edge = i
            if best_edge < 0:
                bridge_pos = max(range(n), key=lambda i: (-math.hypot(pts[poly[i], 0] - mx, pts[poly[i], 1] - my)))
            else:
                a_pos, b_pos = best_edge, (best_edge + 1) % n
                p_pos = a_pos if pts[poly[a_pos], 0] >= pts[poly[b_pos], 0] else b_pos
                px, py = float(pts[poly[p_pos], 0]), float(pts[poly[p_pos], 1])
                ix, iy = best_x, my
                t_cr = (ix - mx) * (py - my) - (iy - my) * (px - mx)
                if abs(t_cr) > 1e-11:
                    tx0, ty0 = mx, my
                    tx1, ty1 = (ix, iy) if t_cr > 0 else (px, py)
                    tx2, ty2 = (px, py) if t_cr > 0 else (ix, iy)
                    best_ang = best_d = float('inf')
                    for i in range(n):
                        if i == p_pos:
                            continue
                        vi = poly[i]
                        vx, vy = float(pts[vi, 0]), float(pts[vi, 1])
                        if abs(vx - mx) < 1e-11 and abs(vy - my) < 1e-11:
                            continue
                        if _in_tri(tx0, ty0, tx1, ty1, tx2, ty2, vx, vy):
                            ang = abs(math.atan2(vy - my, vx - mx))
                            d = math.hypot(vx - mx, vy - my)
                            if ang < best_ang - 1e-9 or (abs(ang - best_ang) <= 1e-9 and d < best_d):
                                best_ang, best_d, p_pos = ang, d, i
                bridge_pos = p_pos
            rot = hole[hm:] + hole[:hm]
            return poly[:bridge_pos + 1] + rot + [mi, poly[bridge_pos]] + poly[bridge_pos + 1:]

        def triangulate_float64(pts, ends):
            pts = np.asarray(pts, dtype=np.float64)
            ends = [int(e) for e in ends]
            if not ends or ends[0] < 3:
                return np.zeros(0, dtype=np.uint32)
            rings, prev = [], 0
            for e in ends:
                clean = []
                for idx in range(prev, e):
                    if not clean or math.hypot(pts[idx, 0] - pts[clean[-1], 0], pts[idx, 1] - pts[clean[-1], 1]) > 1e-11:
                        clean.append(idx)
                if len(clean) > 1 and math.hypot(pts[clean[0], 0] - pts[clean[-1], 0], pts[clean[0], 1] - pts[clean[-1], 1]) <= 1e-11:
                    clean.pop()
                rings.append(clean)
                prev = e
            poly = rings[0]
            if len(poly) < 3:
                return np.zeros(0, dtype=np.uint32)
            if _area2(pts, poly) < 0:
                poly = poly[::-1]
            holes = []
            for h in rings[1:]:
                if len(h) >= 3:
                    if _area2(pts, h) > 0:
                        h = h[::-1]
                    holes.append(h)
            holes.sort(key=lambda h: max(pts[i, 0] for i in h), reverse=True)
            for h in holes:
                poly = _bridge_hole(pts, poly, h)
            out, guard, i = [], len(poly) * len(poly) + 64, 0
            while len(poly) > 3 and guard > 0:
                guard -= 1
                n, found = len(poly), False
                for step in range(n):
                    idx = (i + step) % n
                    a, b, c = poly[(idx - 1) % n], poly[idx], poly[(idx + 1) % n]
                    ax, ay, bx, by, cx, cy = pts[a, 0], pts[a, 1], pts[b, 0], pts[b, 1], pts[c, 0], pts[c, 1]
                    if (bx - ax) * (cy - ay) - (by - ay) * (cx - ax) <= 1e-12:
                        continue
                    ok = True
                    for j in range(n):
                        v = poly[j]
                        if v == a or v == b or v == c:
                            continue
                        vx, vy = pts[v, 0], pts[v, 1]
                        if (abs(vx - ax) < 1e-11 and abs(vy - ay) < 1e-11) or \
                           (abs(vx - bx) < 1e-11 and abs(vy - by) < 1e-11) or \
                           (abs(vx - cx) < 1e-11 and abs(vy - cy) < 1e-11):
                            continue
                        if _in_tri(ax, ay, bx, by, cx, cy, vx, vy):
                            ok = False
                            break
                    if ok:
                        out.extend((a, b, c))
                        poly.pop(idx)
                        i = idx % len(poly)
                        found = True
                        break
                if not found:
                    dropped = False
                    for idx in range(n):
                        a, b, c = poly[(idx - 1) % n], poly[idx], poly[(idx + 1) % n]
                        cr = (pts[b, 0] - pts[a, 0]) * (pts[c, 1] - pts[a, 1]) - (pts[b, 1] - pts[a, 1]) * (pts[c, 0] - pts[a, 0])
                        if abs(cr) <= 1e-9:
                            poly.pop(idx)
                            i = idx % len(poly)
                            dropped = True
                            break
                    if not dropped:
                        out.extend((poly[0], poly[1], poly[2]))
                        poly.pop(1)
                        i = 0
            if len(poly) == 3:
                out.extend((poly[0], poly[1], poly[2]))
            return np.asarray(out, dtype=np.uint32)

        mod.triangulate_float64 = triangulate_float64
        sys.modules['mapbox_earcut'] = mod

    try:
        import scipy.spatial  # noqa: F401
    except ImportError:
        sci = sys.modules.get('scipy') or types.ModuleType('scipy')
        sp = types.ModuleType('scipy.spatial')
        sp.cKDTree = None
        sci.spatial = sp
        sys.modules['scipy'] = sci
        sys.modules['scipy.spatial'] = sp


_install_fallbacks()

import bodies
import front_goods
import kit
import market
import market_paint
import materials
import pavilion
import pier_furniture
import seaside
import textures
from kit import M, rgb
from mesh import MAT, VERTEX

try:
    import numba  # noqa: F401
except ImportError:
    def _fast_ao(pts, nor, boxes, links, p0, e1, e2, rays, reach, ground):
        sky = 0.72 + 0.28 * np.clip(nor[:, 1], -0.6, 1.0)
        gnd = (0.78 + 0.22 * np.clip(pts[:, 1] / 0.75, 0.0, 1.0)) if ground else 1.0
        top_y = float(boxes[0, 4]) if len(boxes) else 3.0
        under = np.where((pts[:, 1] < top_y - 0.35) & (nor[:, 1] < 0.7), 0.88, 1.0)
        return np.clip(sky * gnd * under, 0.35, 1.0).astype(np.float64)
    kit._bake = _fast_ao

S = 1024.
THING = np.dtype([('p', '<f4', 3), ('yaw', '<u2'), ('scale', '<u2'), ('mesh', '<u2'), ('flags', '<u2'), ('tint', '<u4'), ('seed', '<u4'), ('far', '<f4')])
MESH = np.dtype([('c', '<f4', 3), ('r', '<f4'), ('scale', '<f4'), ('base', '<u4'), ('first', '<u4', 3), ('count', '<u4', 3), ('near', '<f4', 3), ('flags', '<u4')])
CHNK = np.dtype([('c', '<f4', 3), ('r', '<f4'), ('mesh', '<u4'), ('things', '<u4', 2), ('cells', '<u4', 2), ('low', '<f4'), ('high', '<f4'), ('pad', '<u4')])
PRISM = np.dtype([('first', '<u4'), ('count', '<u4'), ('low', '<f4'), ('high', '<f4')])
W4 = np.array([0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64], dtype=np.float32)

HALL_TRADES = ('FRUIT', 'CHEESE', 'FISH', 'FLOWERS', 'MEAT', 'BREAD', 'EGGS', 'TEA', 'BOOKS', 'WOOL', 'SWEETS', 'POTS')
# Non-repeating complementary back-wall pairs for the 12 Market Hall trades (zero adjacent bays share a back!).
HALL_BACKS = {
    'FRUIT':   ('back_tins_plain', 'back_flowers'),
    'CHEESE':  ('back_cheeses', 'back_bread'),
    'FISH':    ('back_fishing_tackle', 'back_tins_plain'),
    'FLOWERS': ('back_flowers', 'back_hats'),
    'MEAT':    ('back_meat_hanging', 'back_tins_plain'),
    'BREAD':   ('back_bread', 'back_tea_caddies'),
    'EGGS':    ('back_cheeses', 'back_crockery'),
    'TEA':     ('back_tea_caddies', 'back_sweet_jars'),
    'BOOKS':   ('back_books', 'back_bags_hanging'),
    'WOOL':    ('back_wool_balls', 'back_haberdashery'),
    'SWEETS':  ('back_sweet_jars', 'back_toys'),
    'POTS':    ('back_crockery', 'back_tins_plain'),
}


def load_city(path):
    raw = open(path, 'rb').read()
    if raw[:8] != b'TRCITY01':
        raise SystemExit('not a city: ' + str(path))
    head = list(struct.unpack_from('<6I', raw, 8))
    order, sec = [], {}
    for i in range(head[0]):
        tag, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32 + 24 * i)
        order.append((tag, stride))
        sec[tag] = raw[at:at + size]
    return head, order, sec


def save_city(path, head, order, sec):
    head[0] = len(order)
    pos, table, body = 32 + 24 * len(order), b'', []
    for tag, stride in order:
        pos = (pos + 15) & ~15
        table += struct.pack('<4sIQQ', tag, stride, pos, len(sec[tag]))
        body.append((pos, sec[tag]))
        pos += len(sec[tag])
    new = str(path) + '.new'
    with open(new, 'wb') as f:
        f.write(struct.pack('<8s6I', b'TRCITY01', *head) + table)
        for p, data in body:
            f.write(b'\0' * (p - f.tell()))
            f.write(data)
    os.replace(new, str(path))


def _bc7_mode6_level(rgba_u8):
    """Vectorized BC7 Mode 6 (4-channel RGBA, 1 subset, 7-bit endpoints + 2 P-bits, 4-bit indices) encoder."""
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


def _encode_mips_native(arr_f32, srgb, mips):
    cur = np.clip(arr_f32, 0.0, 1.0).astype(np.float32)
    out = []
    for _ in range(mips):
        u8 = np.clip(cur * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8)
        out.append(_bc7_mode6_level(u8))
        if cur.shape[0] == 1 and cur.shape[1] == 1:
            break
        nh, nw = max(1, cur.shape[0] // 2), max(1, cur.shape[1] // 2)
        if srgb:
            lin = np.empty_like(cur)
            lin[..., :3] = np.power(cur[..., :3], 2.2)
            lin[..., 3] = cur[..., 3]
            ds = lin.reshape(nh, cur.shape[0] // nh, nw, cur.shape[1] // nw, 4).mean(axis=(1, 3))
            nxt = np.empty_like(ds)
            nxt[..., :3] = np.power(np.clip(ds[..., :3], 0.0, 1.0), 1.0 / 2.2)
            nxt[..., 3] = ds[..., 3]
            cur = nxt
        else:
            cur = cur.reshape(nh, cur.shape[0] // nh, nw, cur.shape[1] // nw, 4).mean(axis=(1, 3))
    return out


def refit_tex(old_tex, new_tex, town):
    """Refit 'goods' and 'wares' in place and append the 6 new photographic sheets into city.tex & city.trc MATS/MTAB."""
    raw = old_tex.read_bytes()
    head = list(struct.unpack_from('<8I', raw))
    size_px, n_pic_old, mips = head[1], head[2], head[3]

    mats = town.s[b'MATS'].decode().split('\0')[:-1]
    mtab = np.frombuffer(town.s[b'MTAB'], '<f4').reshape(-1, 8).copy()
    wares_row = mtab[mats.index('wares')].copy()

    # Map every sheet name we are writing -> target layer index in city.tex.
    target_layer = {
        'goods': int(round(float(mtab[mats.index('goods'), 0]))),
        'wares': int(round(float(mtab[mats.index('wares'), 0]))),
    }
    n_pic_new = n_pic_old
    new_mat_rows = []
    for name in market_paint.EXTRA_SHEETS:
        if name in mats:
            target_layer[name] = int(round(float(mtab[mats.index(name), 0])))
        else:
            layer = n_pic_new
            n_pic_new += 1
            target_layer[name] = layer
            row = wares_row.copy()
            row[0] = float(layer)
            row[7] = 32769.0
            mats.append(name)
            new_mat_rows.append(row)

    added = n_pic_new - n_pic_old
    assert added <= 6, f'Budget exceeded: adding {added} pictures (max 6)'
    assert len(mats) <= 256, f'Too many materials: {len(mats)}'
    if new_mat_rows:
        mtab = np.vstack([mtab, np.asarray(new_mat_rows, np.float32)])
        town.s[b'MATS'] = b''.join(n.encode() + b'\0' for n in mats)
        town.s[b'MTAB'] = mtab.astype('<f4').tobytes()

    market_paint.set_extra_mats({name: mats.index(name) for name in market_paint.EXTRA_SHEETS})

    all_names = ('goods', 'wares') + tuple(market_paint.EXTRA_SHEETS)
    anew = market_paint.pictures()

    texconv = None
    for cand in (os.environ.get('TEXCONV'), shutil.which('texconv'), str(Path.home() / 'tools/texconv/texconv.exe')):
        if cand and Path(cand).exists():
            texconv = cand
            break

    sets = []
    for i in range(2):
        used_texconv = False
        if texconv is not None:
            try:
                q = textures.encode([textures.image(anew[k][i]) for k in all_names], texconv, not i)
                sets.append(dict(zip(all_names, q)))
                used_texconv = True
            except OSError:
                texconv = None
        if not used_texconv:
            sets.append({k: _encode_mips_native(anew[k][i], not i, mips) for k in all_names})

    by_layer = {target_layer[k]: k for k in all_names}
    head[2] = n_pic_new
    out, at = [], 32
    for new in sets:
        for m in range(mips):
            bsize = max(1, ((size_px >> m) + 3) >> 2) ** 2 * 16
            for k in range(n_pic_old):
                name = by_layer.get(k)
                out.append(new[name][m] if name is not None else raw[at + k * bsize:at + (k + 1) * bsize])
            for k in range(n_pic_old, n_pic_new):
                out.append(new[by_layer[k]][m])
            at += n_pic_old * bsize
    new_tex.write_bytes(struct.pack('<8I', *head) + b''.join(out) + raw[at:])
    print(f'city.tex refit {len(all_names)} sheets ({n_pic_old} -> {n_pic_new} pics, +{added}, '
          f'{new_tex.stat().st_size // 1000000} MB, {"texconv" if texconv else "native BC7"})', flush=True)


# ------------------------------------------------------------------------------------------------- Market Hall & Fish Market near-LOD builders
def _tray_box(k, cx, y, cz, w, d, photo, ox=0., oy=0., tilt=8., bulge=.022, relief=.018, rim='planks', rot=0):
    with k.at(cx, y, cz, tilt=tilt):
        k.boxes([(-w/2, 0, d/2-.016, w/2, .062, d/2), (-w/2, 0, -d/2, w/2, .068, -d/2+.016),
                 (-w/2, 0, -d/2, -w/2+.016, .064, d/2), (w/2-.016, 0, -d/2, w/2, .064, d/2)], rim, 'd')
        market_paint.relief_bed(k, -w/2+.017, -d/2+.017, w/2-.017, d/2-.017, .052, photo,
                                ox=ox, oy=oy, bulge=bulge, relief=relief, nx=6, nz=4, rot=rot)


def _3d_fish(k, x, y, z, turn=0., length=.29):
    """Sleek 3D silver mackerel / haddock breaking the ice crest."""
    with k.at(x, y, z, turn=turn, tilt=90.):
        k.lathe([(.004, -length*.5), (.028, -length*.22), (.030, .02), (.014, length*.34), (.004, length*.44), (.020, length*.54)],
                7, ('chrome', rgb(176, 194, 210)), cap=False)


def _dress_hall_stall(k, trade, j):
    """Dress one Market Hall stall tabletop (y_local = 1.02, x in [-1.52..1.52], z in [-0.96..1.04]) with true-scale 6x4 relief & 3D pieces."""
    var = j // 12
    ox0 = (var * 0.37 + (j % 5) * 0.13) % 1.0
    oy0 = (var * 0.29 + (j % 3) * 0.21) % 1.0
    oak = ('oak', rgb(178, 136, 90))
    jade = ('gloss', rgb(26, 78, 60))
    red = ('gloss', rgb(166, 38, 32))
    ink = ('gloss', rgb(34, 34, 38))
    cream = ('gloss', rgb(236, 232, 222))

    if trade == 'FRUIT':
        items = [('apples_red', 'oranges', 'apples_green', 'strawberries', 'bananas', 'pears'),
                 ('oranges', 'apples_green', 'tomatoes', 'plums', 'apples_red', 'carrots'),
                 ('apples_red', 'bananas', 'cabbage_cauliflower', 'strawberries', 'oranges', 'potatoes')][var % 3]
        for u in range(3):
            _tray_box(k, (u - 1) * .98, 1.03, .50, .92, .82, items[u], ox=(ox0 + u*.19) % 1., oy=oy0, tilt=9., bulge=.026, relief=.020)
            _tray_box(k, (u - 1) * .98, 1.10, -.44, .92, .80, items[u + 3], ox=(ox0 + .41 + u*.23) % 1., oy=(oy0 + .3) % 1., tilt=7., bulge=.026, relief=.020)
        # Single real 3D fruit pieces breaking front crate rims.
        for u, col in enumerate((rgb(186, 36, 28), rgb(228, 122, 18), rgb(118, 166, 46))):
            cx = (u - 1) * .98
            for dx, dz in ((-.28, .78), (.22, .80), (0., .64)):
                k.lathe([(.022, 0), (.036, .022), (.034, .050), (.012, .066)], 7, ('gloss', col), (cx + dx, 1.06, dz))
        market.card(k, -.82, 1.07, 1.01, j % 8)
        market.card(k, .45, 1.07, 1.01, (j + 3) % 8)
    elif trade == 'CHEESE':
        dark_oak = ('oak', rgb(118, 86, 54))
        k.box(-1.52, 1.02, -.98, 1.52, 1.045, 1.02, dark_oak, 'd')
        # 4 non-overlapping front boards (0.68 x 0.44 m): top cheese_wedges, 3D whole cheese wheels on slate, bottom cheese_wedges, eggs!
        _tray_box(k, -1.08, 1.045, .56, .68, .46, 'cheese_wedges', ox=ox0, oy=0.0, tilt=9., bulge=.022, relief=.020, rim=oak)
        # Bay 2: dark slate cheese platter with 4 real 3D artisan wheels + cut wedge!
        k.box(-.68, 1.045, .30, -.04, 1.068, .82, ('slate', rgb(54, 58, 62)), 'd')
        for cx, cz, r, h, col in ((-.50, .46, .125, .095, rgb(212, 174, 102)), (-.22, .48, .105, .082, rgb(174, 34, 30)),
                                  (-.48, .68, .098, .108, rgb(218, 212, 186)), (-.20, .68, .112, .062, rgb(232, 224, 198))):
            k.lathe([(r, 1.068), (r, 1.068 + h), (0, 1.068 + h + .004)], 11, ('cloth', col), (cx, 0, cz), cap=False)
        _tray_box(k, .36, 1.045, .56, .68, .46, 'cheese_wedges', ox=(ox0 + .35) % 1., oy=1.0, tilt=9., bulge=.022, relief=.020, rim=oak, rot=2)
        _tray_box(k, 1.08, 1.045, .56, .68, .46, 'eggs_trays', ox=ox0, oy=0.1, tilt=9., bulge=.018, relief=.016, rim=oak)
        # Raised back tier: artisan bread loaves & walnuts/chutneys + dial scales (zero repeats!)
        _tray_box(k, -.96, 1.12, -.36, .92, .62, 'bread_loaves', ox=(ox0 + .2) % 1., oy=0.0, tilt=7., bulge=.024, relief=.020, rim=oak)
        _tray_box(k, .04, 1.12, -.36, .92, .62, 'nuts_dried_fruit', ox=(ox0 + .4) % 1., oy=0.5, tilt=7., bulge=.022, relief=.018, rim=oak)
        market.card(k, -.96, 1.09, 1.00, 2)
        market.card(k, .36, 1.09, 1.00, 7)
        market.scales(k, 1.02, 1.05, -.34)
    elif trade == 'FISH':
        k.box(-1.52, 1.02, -.98, 1.52, 1.05, 1.02, 'steel', 'd')
        _tray_box(k, -.98, 1.05, .48, .92, .82, 'fish_whole', ox=ox0, oy=0.0, tilt=9., bulge=.024, relief=.020, rim='steel')
        _tray_box(k, 0.00, 1.05, .48, .92, .82, 'shellfish', ox=(ox0 + .3) % 1., oy=0.0, tilt=9., bulge=.024, relief=.020, rim='steel')
        _tray_box(k, .98, 1.05, .66, .92, .44, 'shellfish_top', ox=(ox0 + .15) % 1., oy=0.0, tilt=9., bulge=.020, relief=.018, rim='steel')
        _tray_box(k, .98, 1.09, .18, .92, .44, 'shellfish_bot', ox=(ox0 + .55) % 1., oy=0.0, tilt=8., bulge=.020, relief=.018, rim='steel')
        _tray_box(k, -.76, 1.12, -.46, 1.36, .74, 'fish_whole', ox=(ox0 + .6) % 1., oy=1.0, tilt=7., bulge=.022, relief=.018, rim='steel', rot=2)
        for fx, fz, ft in ((-1.05, .64, 24), (-.72, .56, 12), (.18, .66, -18), (.88, .58, 30)):
            _3d_fish(k, fx, 1.12, fz, turn=ft)
        market.card(k, -.48, 1.09, 1.00, 7)
        market.scales(k, .96, 1.05, -.46)
    elif trade == 'FLOWERS':
        for u, ph in enumerate(('flowers_tulips', 'flowers_mixed', 'seeds_packets')):
            _tray_box(k, (u - 1) * .98, 1.03, .50, .92, .82, ph, ox=(ox0 + u*.25) % 1., oy=0.0, tilt=9., bulge=.026, relief=.022)
        for u, ph in enumerate(('flowers_mixed', 'flowers_tulips', 'flowers_mixed')):
            _tray_box(k, (u - 1) * .98, 1.12, -.44, .92, .78, ph, ox=(ox0 + .5 + u*.22) % 1., oy=1.0, tilt=7., bulge=.026, relief=.022, rot=(u + 1) % 2)
        # 4 zinc flower buckets with rounded bloom heads breaking front edge.
        for bx, col in ((-1.24, rgb(216, 46, 56)), (-.38, rgb(242, 198, 42)), (.44, rgb(228, 118, 152)), (1.22, rgb(146, 76, 178))):
            k.lathe([(.075, 1.02), (.098, 1.28), (.092, 1.28)], 9, 'steel', (bx, 0, .82), cap=False)
            k.lathe([(.04, 1.25), (.125, 1.33), (.115, 1.42), (.03, 1.47)], 9, ('cloth', col), (bx, 0, .82))
        market.card(k, 0., 1.09, 1.00, 3)
    elif trade == 'MEAT':
        k.box(-1.52, 1.02, -.98, 1.52, 1.05, 1.02, cream, 'd')
        # 4 crisp stainless butcher trays (0.68 x 0.44 m) with ZERO pixel overlap (top vs bottom halves of chops & sausages!).
        _tray_box(k, -1.08, 1.05, .56, .68, .46, 'chops_joints',   ox=ox0, oy=0.0, tilt=10., bulge=.024, relief=.022, rim='steel')
        _tray_box(k, -.36,  1.05, .56, .68, .46, 'sausages_bacon', ox=ox0, oy=0.0, tilt=10., bulge=.024, relief=.022, rim='steel')
        _tray_box(k,  .36,  1.05, .56, .68, .46, 'chops_joints',   ox=(ox0 + .3) % 1., oy=1.0, tilt=10., bulge=.024, relief=.022, rim='steel', rot=2)
        _tray_box(k, 1.08,  1.05, .56, .68, .46, 'sausages_bacon', ox=(ox0 + .3) % 1., oy=1.0, tilt=10., bulge=.024, relief=.022, rim='steel', rot=2)
        # Raised back tier: butcher's heavy oak chopping block with tied rolled roast joint + deli tray + dial scales!
        k.box(-1.32, 1.05, -.76, -.52, 1.15, -.12, oak, 'd')
        with k.at(-.92, 1.195, -.44, turn=18, roll=90.):
            k.lathe([(.052, -.14), (.068, -.09), (.072, 0.), (.068, .09), (.052, .14)], 10, ('cloth', rgb(154, 48, 42)), cap=False)
            for ty in (-.08, 0., .08):
                k.lathe([(.073, ty - .005), (.073, ty + .005)], 10, cream, cap=False)
        _tray_box(k, .04, 1.11, -.40, .86, .62, 'eggs_trays' if var % 2 else 'cheese_wedges', ox=ox0, oy=0.2, tilt=7., bulge=.018, relief=.016, rim='steel')
        for px in (-.72, 0., .72):
            k.box(px - .024, 1.07, .32, px + .024, 1.12, .80, ('cloth', rgb(38, 108, 38)), 'd')
        market.card(k, -.72, 1.09, 1.00, 7)
        market.card(k, .72, 1.09, 1.00, 1)
        market.scales(k, 1.02, 1.05, -.40)
    elif trade == 'BREAD':
        for u, (ph, ox) in enumerate((('bread_loaves', ox0), ('buns_cakes', (ox0 + .2) % 1.), ('bread_loaves', (ox0 + .55) % 1.))):
            _tray_box(k, (u - 1) * .98, 1.03, .50, .92, .82, ph, ox=ox, oy=oy0, tilt=9., bulge=.026, relief=.022, rim=oak, rot=u % 2)
        for u, (ph, ox) in enumerate((('buns_cakes', (ox0 + .6) % 1.), ('bread_loaves', (ox0 + .3) % 1.), ('buns_cakes', (ox0 + .1) % 1.))):
            _tray_box(k, (u - 1) * .98, 1.10, -.44, .92, .78, ph, ox=ox, oy=(oy0 + .35) % 1., tilt=7., bulge=.024, relief=.020, rim=oak)
        # Real 3D crusty cob & tin loaves (~25 cm long!) breaking the basket front rims.
        for lx, lz in ((-1.12, .74), (-.78, .66), (.82, .74), (1.16, .68)):
            k.lathe([(.095, 0), (.115, .04), (.105, .085), (.045, .112)], 9, ('cloth', rgb(178, 114, 48)), (lx, 1.07, lz))
        market.card(k, -.50, 1.07, 1.01, 1)
        market.card(k, .65, 1.07, 1.01, 3)
    elif trade == 'EGGS':
        for u, (ph, ox) in enumerate((('eggs_trays', ox0), ('eggs_trays', (ox0 + .52) % 1.), ('cheese_wedges', ox0))):
            _tray_box(k, (u - 1) * .98, 1.03, .50, .92, .82, ph, ox=ox, oy=oy0, tilt=9., bulge=.018, relief=.016, rim=oak)
        for u, (ph, ox) in enumerate((('nuts_dried_fruit', ox0), ('eggs_trays', (ox0 + .28) % 1.), ('buns_cakes', ox0))):
            _tray_box(k, (u - 1) * .98, 1.10, -.44, .92, .78, ph, ox=ox, oy=(oy0 + .35) % 1., tilt=7., bulge=.018, relief=.016, rim=oak)
        # Wicker basket of brown eggs at front centre.
        k.lathe([(.13, 1.03), (.17, 1.15), (.16, 1.15)], 10, oak, (-.18, 0, .78), cap=False)
        for dx, dz in ((-.05, -.03), (.05, -.03), (0., .04), (-.04, .05), (.05, .04)):
            k.lathe([(.014, 0), (.022, .016), (.018, .038), (.006, .048)], 6, ('gloss', rgb(194, 138, 92)), (-.18 + dx, 1.11, .78 + dz))
        market.card(k, -.88, 1.07, 1.01, 0)
        market.scales(k, 1.04, 1.04, .02)
    elif trade == 'TEA':
        for u, ph in enumerate(('nuts_dried_fruit', 'sweets_loose', 'nuts_dried_fruit')):
            _tray_box(k, (u - 1) * .98, 1.03, .50, .92, .82, ph, ox=(ox0 + u*.35) % 1., oy=oy0, tilt=9., bulge=.022, relief=.018, rim=oak)
        for u, ph in enumerate(('sweets_loose', 'nuts_dried_fruit', 'buns_cakes')):
            _tray_box(k, (u - 1) * .98, 1.10, -.44, .92, .78, ph, ox=(ox0 + .4 + u*.28) % 1., oy=(oy0 + .35) % 1., tilt=7., bulge=.020, relief=.018, rim=oak)
        # Heritage brass-lidded tea caddies (compact realistic 18 cm tins, not 50 cm blocks!).
        for u, col in enumerate((jade, red, ink, jade)):
            cx = -1.10 + u * .72
            k.box(cx - .09, 1.08, .70, cx + .09, 1.32, .88, col, 'd')
            k.box(cx - .096, 1.32, .694, cx + .096, 1.35, .886, ('gloss', rgb(208, 168, 66)), 'd')
        market.card(k, -.72, 1.07, 1.01, 4)
        market.scales(k, 1.05, 1.04, .05)
    elif trade == 'BOOKS':
        for u, ph in enumerate(('books_spines', 'videos_boxes', 'birthday_cards')):
            _tray_box(k, (u - 1) * .98, 1.03, .50, .92, .82, ph, ox=(ox0 + u*.27) % 1., oy=oy0, tilt=10., bulge=.014, relief=.014, rim=oak)
        for u, ph in enumerate(('records_sleeves', 'books_spines', 'videos_boxes')):
            _tray_box(k, (u - 1) * .98, 1.11, -.44, .92, .78, ph, ox=(ox0 + .45 + u*.23) % 1., oy=(oy0 + .35) % 1., tilt=8., bulge=.014, relief=.014, rim=oak)
        # Real 3D hardback stacks breaking the front edge.
        for bx, col in ((-1.18, red), (-1.00, jade), (.96, ink)):
            for s in range(3):
                k.box(bx - .08, 1.07 + s*.028, .72, bx + .08, 1.096 + s*.028, .92, col if s % 2 == 0 else cream, 'd')
        market.card(k, -.46, 1.07, 1.01, 6)
    elif trade == 'WOOL':
        for u, ph in enumerate(('jumpers_folded', 'towels_folded', 'socks_pairs')):
            _tray_box(k, (u - 1) * .98, 1.03, .50, .92, .82, ph, ox=(ox0 + u*.25) % 1., oy=oy0, tilt=9., bulge=.022, relief=.018, rim=oak)
        for u, ph in enumerate(('fabric_rolls', 'buttons_ribbon', 'jumpers_folded')):
            _tray_box(k, (u - 1) * .98, 1.10, -.44, .92, .78, ph, ox=(ox0 + .5 + u*.23) % 1., oy=(oy0 + .35) % 1., tilt=7., bulge=.022, relief=.018, rim=oak)
        # 3D folded wool stacks & yarn balls breaking front rim.
        for wx, col in ((-1.10, rgb(164, 48, 52)), (-.24, rgb(42, 74, 118)), (.78, rgb(196, 152, 68))):
            k.lathe([(.03, 0), (.068, .035), (.065, .085), (.02, .11)], 8, ('cloth', col), (wx, 1.07, .82))
        market.card(k, .18, 1.07, 1.01, 5)
    elif trade == 'SWEETS':
        # 4 non-overlapping front oak trays (0.68 x 0.46 m: top/bottom halves of sweets_loose & nuts_dried_fruit) + back buns & vintage apothecary jars!
        _tray_box(k, -1.08, 1.04, .56, .68, .46, 'sweets_loose',     ox=ox0, oy=0.0, tilt=10., bulge=.024, relief=.020, rim=oak)
        _tray_box(k, -.36,  1.04, .56, .68, .46, 'nuts_dried_fruit', ox=ox0, oy=0.0, tilt=10., bulge=.022, relief=.018, rim=oak)
        _tray_box(k,  .36,  1.04, .56, .68, .46, 'sweets_loose',     ox=(ox0 + .3) % 1., oy=1.0, tilt=10., bulge=.024, relief=.020, rim=oak, rot=2)
        _tray_box(k, 1.08,  1.04, .56, .68, .46, 'nuts_dried_fruit', ox=(ox0 + .3) % 1., oy=1.0, tilt=10., bulge=.022, relief=.018, rim=oak, rot=2)
        _tray_box(k, -.12,  1.12, -.38, .96, .62, 'buns_cakes', ox=ox0, oy=0.2, tilt=7., bulge=.024, relief=.020, rim=oak)
        # Vintage labelled glass apothecary jars grouped cleanly on a stepped timber riser at back-left!
        k.box(-1.44, 1.04, -.64, -.72, 1.13, -.24, oak, 'd')
        jar_fills = (rgb(138, 52, 46), rgb(162, 118, 48), rgb(64, 108, 82), rgb(118, 46, 62), rgb(146, 86, 44))
        for i, jc in enumerate(jar_fills):
            market_paint.sweet_jar(k, -1.36 + i * .145, 1.13, -.44 + (i % 2) * .05, jc,
                                   ('gloss', rgb(48, 36, 28)) if i % 2 else ('gloss', rgb(176, 138, 56)), scale=.95)
        market.card(k, -.72, 1.09, 1.00, 4)
        market.card(k, .72, 1.09, 1.00, 0)
        market.scales(k, 1.04, 1.05, -.38)
    else:  # POTS
        k.box(-1.52, 1.02, -.98, 1.52, 1.04, 1.02, ('cloth', rgb(34, 68, 52)), 'd')
        for u, (ph, ox) in enumerate((('crockery_plates', ox0), ('saucepans', (ox0 + .2) % 1.), ('crockery_plates', (ox0 + .55) % 1.))):
            _tray_box(k, (u - 1) * .98, 1.04, .50, .92, .82, ph, ox=ox, oy=oy0, tilt=8., bulge=.018, relief=.018, rim=oak, rot=u % 2)
        for u, (ph, ox) in enumerate((('saucepans', (ox0 + .55) % 1.), ('crockery_plates', (ox0 + .28) % 1.), ('saucepans', (ox0 + .08) % 1.))):
            _tray_box(k, (u - 1) * .98, 1.11, -.44, .92, .78, ph, ox=ox, oy=(oy0 + .40) % 1., tilt=6., bulge=.018, relief=.018, rim=oak)
        # 3D true-size 26 cm stacked dinner plates & mugs breaking the front edge.
        for px in (-1.12, -.14, .88):
            for s in range(4):
                k.lathe([(.08, 0), (.13, .016), (.125, .020)], 11, cream if s % 2 == 0 else ('gloss', rgb(56, 94, 148)), (px, 1.06 + s*.018, .78), cap=False)
        market.card(k, -.62, 1.07, 1.01, 6)


def _dress_hall_window(k, trade, i, side):
    """Build 25 cm deep shelves + tilted front sill trays + 3D edge pieces inside one Market Hall exterior arch window."""
    oak = ('oak', rgb(174, 132, 86))
    dark = ('gloss', rgb(32, 28, 24))
    b1, b2 = HALL_BACKS[trade]
    ox = (0.18 if side == 90 else 0.62) + (i % 3) * 0.11
    # Enclosed oak wainscot under the back shelves + dark soffit behind strip light above.
    k.box(-1.50, .85, 15.06, 1.50, 1.24, 15.30, oak, 'db')
    k.rect(-1.52, 2.86, 1.52, 3.16, 15.06, dark)
    # 25 cm deep photographic timber shelving unit (y = 1.24..2.86 = 1.62 m exact 1:1 true scale!).
    market_paint.back_shelf(k, -1.48, 1.24, 1.48, 2.86, 15.06, b1, depth=.25, frame_mat=oak, back_name2=b2, ox=ox % 1.0)
    # Front tilted window-sill display trays (z = 15.32..15.69, y = 0.86, facing +z shopper!)
    win_trays = {
        'FRUIT':   ('apples_red', 'oranges', 'strawberries'),
        'CHEESE':  ('cheese_wedges', 'eggs_trays', 'cheese_wedges'),
        'FISH':    ('fish_whole', 'prawns', 'mussels'),
        'FLOWERS': ('flowers_tulips', 'flowers_mixed', 'seeds_packets'),
        'MEAT':    ('chops_joints', 'sausages_bacon', 'chops_joints'),
        'BREAD':   ('bread_loaves', 'buns_cakes', 'bread_loaves'),
        'EGGS':    ('eggs_trays', 'cheese_wedges', 'buns_cakes'),
        'TEA':     ('nuts_dried_fruit', 'sweets_loose', 'nuts_dried_fruit'),
        'BOOKS':   ('books_spines', 'birthday_cards', 'records_sleeves'),
        'WOOL':    ('jumpers_folded', 'towels_folded', 'buttons_ribbon'),
        'SWEETS':  ('sweets_loose', 'nuts_dried_fruit', 'sweets_loose'),
        'POTS':    ('crockery_plates', 'saucepans', 'crockery_plates'),
    }[trade]
    rim = 'steel' if trade in ('FISH', 'MEAT') else oak
    for u in range(3):
        cx = (u - 1) * .94
        # Left tray uses top 0.35 m strip (oy=0.0), right tray uses bottom 0.35 m strip (oy=1.0) -> ZERO pixel overlap!
        uy = 0.0 if u == 0 else (0.45 if u == 1 else 1.0)
        _tray_box(k, cx, .865, 15.51, .88, .35, win_trays[u], ox=(ox + u*.23) % 1., oy=uy,
                  tilt=22., bulge=.020, relief=.018, rim=rim, rot=2 if u == 2 else 0)
    # Trade-specific single real 3D pieces breaking the window sill edge + unobstructed central price card!
    if trade == 'BREAD':
        for lx in (-1.08, -.26, .92):
            with k.at(lx, .89, 15.59, turn=14 if lx < 0 else -12, scale=(1.22, .85, .92)):
                k.lathe([(.082, 0), (.100, .034), (.092, .072), (.042, .092)], 10, ('cloth', rgb(156, 98, 46)))
                k.lathe([(.058, .078), (.034, .093), (0., .096)], 10, ('cloth', rgb(218, 206, 180)))
    elif trade == 'POTS':
        for px in (-1.02, .16, .96):
            for s in range(3):
                k.lathe([(.075, 0), (.128, .015), (.122, .019)], 10, ('gloss', rgb(236, 234, 228) if s % 2 == 0 else rgb(54, 92, 146)), (px, .89 + s*.018, 15.59), cap=False)
    elif trade == 'SWEETS':
        jar_fills = (rgb(138, 52, 46), rgb(162, 118, 48), rgb(64, 108, 82), rgb(124, 48, 60))
        for j, (jx, jc) in enumerate(zip((-1.06, -.24, .26, 1.06), jar_fills)):
            market_paint.sweet_jar(k, jx, .86, 15.55, jc, ('gloss', rgb(48, 36, 28)) if j % 2 else ('gloss', rgb(176, 138, 56)), scale=.92)
    elif trade == 'FRUIT':
        for j, fc in enumerate((rgb(188, 36, 28), rgb(230, 124, 18), rgb(118, 168, 48))):
            k.lathe([(.020, 0), (.036, .022), (.034, .048), (.012, .064)], 7, ('gloss', fc), (-0.95 + j * .95, .89, 15.61))
    elif trade == 'CHEESE':
        for cx, col in ((-.92, rgb(218, 182, 112)), (.92, rgb(188, 34, 30))):
            k.lathe([(.11, .87), (.11, .95), (0, .955)], 10, ('cloth', col), (cx, 0, 15.59), cap=False)
    elif trade == 'FISH':
        for fx in (-.92, .12, .94):
            _3d_fish(k, fx, .92, 15.58, turn=18, length=.26)
    elif trade == 'FLOWERS':
        for bx, col in ((-.96, rgb(218, 48, 58)), (.96, rgb(242, 198, 42))):
            k.lathe([(.065, .86), (.085, 1.08), (.080, 1.08)], 8, 'steel', (bx, 0, 15.59), cap=False)
            k.lathe([(.03, 1.06), (.11, 1.13), (.095, 1.21), (.02, 1.25)], 8, ('cloth', col), (bx, 0, 15.59))
    # Centre price card cleanly inside the middle window pane (100% clear of blue/red vertical mullions!).
    # A card that suits the trade: weights and FRESH only for what is eaten.
    market.card(k, .0, .94, 15.67, (3, 6, 7)[i % 3] if trade in ('BOOKS', 'WOOL', 'POTS', 'FLOWERS') else (0, 2, 7, 3)[i % 4])


def _build_market_hall_goods():
    """Near-LOD kit containing all 24 interior back-wall shelves, 24 exterior arched shop windows, and 34 interior stalls."""
    k = kit.Kit(True)
    oak = ('oak', rgb(172, 130, 84))
    dark_oak = ('oak', rgb(112, 82, 52))
    for turn in (90, 270):
        with k.at(turn=turn):
            for i in range(12):
                x = -23.8 + (i + .5) * 47.6 / 12
                trade = HALL_TRADES[i]
                b1, b2 = HALL_BACKS[trade]
                with k.at(x, 0, 0):
                    # Exterior arched shop window
                    _dress_hall_window(k, trade, i, turn)
                    # Interior back-wall 25 cm deep shelving unit (directly beneath the green TRADES[i] fascia sign!)
                    with k.at(0, 0, 14.87, turn=180):
                        k.box(-1.46, .36, .02, 1.46, .88, .27, oak, 'db')
                        for px in (-.94, 0., .94):
                            k.box(px - .36, .43, .265, px + .36, .81, .282, dark_oak, 'b')
                        market_paint.back_shelf(k, -1.46, .88, 1.46, 2.52, .02, b1, depth=.25, frame_mat=oak, back_name2=b2,
                                                ox=(0.05 if turn == 90 else 0.48) + (i % 2) * 0.14)
    # 34 interior Market Hall stalls
    j = 0
    for x in (-11.6, -3.3, 3.3, 11.6):
        for z in range(-24, 25, 6):
            if not z and abs(x) < 5:
                continue
            with k.at(x, .08, z, turn=0 if x < 0 else 180):
                _dress_hall_stall(k, HALL_TRADES[j % 12], j)
            j += 1
    return kit.Ready(k.arrays())


def _build_fish_market_goods():
    """Near-LOD kit containing all 16 chilled stainless-rimmed Fish Market counters at exact 1:1 scale with 6x4 ice relief & 3D mackerel."""
    k = kit.Kit(True)
    # 3 distinct bay modes per counter (exact 1:1 true scale: full fish_whole, full shellfish, or 2 split 0.48 m shellfish pans!), rotated across neighbours.
    for j, x in enumerate(range(-24, 25, 6)):
        if x == 0:
            continue
        for si, z in enumerate((-3.15, 3.15)):
            with k.at(x, .12, z, turn=180 if z > 0 else 0):
                ox0 = ((j * 0.27) + (si * 0.43)) % 1.0
                order = [(0, 1, 2), (1, 2, 0), (2, 0, 1)][(j + si) % 3]
                for u, mode in enumerate(order):
                    cx = (u - 1) * 1.08
                    if mode == 0:
                        with k.at(cx, .945, .02, tilt=9.):
                            k.boxes([(-.50, 0, .504, .50, .062, .52), (-.50, 0, -.52, .50, .068, -.504),
                                     (-.50, 0, -.52, -.484, .064, .52), (.484, 0, -.52, .50, .064, .52)], 'steel', 'd')
                            market_paint.relief_bed(k, -.483, -.503, .483, .503, .054, 'fish_whole', ox=ox0, oy=0.0, bulge=.028, relief=.022, nx=6, nz=4, ao=1.0, rot=(j + si) % 2 * 2)
                    elif mode == 1:
                        with k.at(cx, .945, .02, tilt=9.):
                            k.boxes([(-.50, 0, .504, .50, .062, .52), (-.50, 0, -.52, .50, .068, -.504),
                                     (-.50, 0, -.52, -.484, .064, .52), (.484, 0, -.52, .50, .064, .52)], 'steel', 'd')
                            market_paint.relief_bed(k, -.483, -.503, .483, .503, .054, 'shellfish', ox=(ox0 + .2) % 1., oy=0.0, bulge=.026, relief=.020, nx=6, nz=4, ao=1.0, rot=2 if si else 0)
                    else:
                        # Two crisp 0.48 m front/back chilled pans at exact 1:1 true scale (shellfish_top front, shellfish_bot back!).
                        for sz, nm, srot in ((.27, 'shellfish_top', 0), (-.25, 'shellfish_bot', 2)):
                            with k.at(cx, .945 + (.04 if sz < 0 else 0.), sz, tilt=9.):
                                k.boxes([(-.50, 0, .234, .50, .060, .25), (-.50, 0, -.25, .50, .064, -.234),
                                         (-.50, 0, -.25, -.484, .062, .25), (.484, 0, -.25, .50, .062, .25)], 'steel', 'd')
                                market_paint.relief_bed(k, -.483, -.233, .483, .233, .052, nm, ox=(ox0 + .35) % 1., oy=0.0, bulge=.022, relief=.018, nx=6, nz=4, ao=1.0, rot=srot)
                # Four gleaming 3D silver mackerel & bright lemon halves breaking the ice crest.
                _3d_fish(k, -1.14 + (j % 3) * .10, 1.05, .20, turn=22)
                _3d_fish(k, -.28, 1.05, .14, turn=-14)
                _3d_fish(k, .22, 1.05, .26, turn=18)
                _3d_fish(k, 1.04, 1.05, .18, turn=-26)
                for lx in (-.78, -.08, .66):
                    k.lathe([(.022, 0), (.028, .016), (.012, .026)], 6, ('gloss', rgb(238, 210, 48)), (lx, 1.03, .38))
                market.card(k, -.54, 1.06, .57, (0, 2, 7, 3)[(j + si * 3) % 4])
                if (j + si) % 2 == 1:
                    market.scales(k, 1.18, .945, -.28)
    return kit.Ready(k.arrays())


# ------------------------------------------------------------------------------------------------- Town updater
class Town:
    def __init__(self, path):
        self.h, self.order, self.s = load_city(str(path / 'city.trc'))
        self.names = self.s[b'PNAM'].decode().split('\0')[:-1]
        self.things = np.frombuffer(self.s[b'THNG'], THING)
        self.mesh = list(np.frombuffer(self.s[b'MESH'], MESH).copy())
        self.prism = np.frombuffer(self.s[b'PRSM'], PRISM).copy()
        self.ring = np.frombuffer(self.s[b'RING'], '<f4').reshape(-1, 2).copy()
        self.new = {}
        self.added_props = 0
        self.first, self.end = self.h[3:5]
        assert self.first + len(self.names) == self.end
        self.base_near = sum(int(r['count'][0]) // 3 for r in self.mesh)
        self.base_far = sum(int(r['count'][1]) // 3 for r in self.mesh)

    def mat_id(self, name):
        mats = self.s[b'MATS'].decode().split('\0')[:-1]
        return mats.index(name) if name in mats else -1

    def read_lod(self, idx, lod):
        m = self.mesh[idx]
        a, n = int(m['first'][lod]), int(m['count'][lod])
        ix = np.frombuffer(self.s[b'INDX'], '<u4', n, a * 4).reshape(-1, 3)
        used, t = np.unique(ix, return_inverse=True)
        v = np.frombuffer(self.s[b'VERT'], VERTEX)[used + int(m['base'])]
        return (v['p'].astype(float) * float(m['scale']),
                v['n'].astype(float) / 127.,
                v['m'].astype(np.uint16),
                v['ao'].astype(float) / 255.,
                (v['uv'].astype(float) / 65535. - .5) * 16.,
                t.reshape(-1, 3))

    def prop_slot(self, name, near_m, far_m):
        if name in self.names:
            return self.first + self.names.index(name)
        idx = self.h[4]
        row = np.zeros(1, MESH)[0]
        row['near'] = (near_m * S, far_m * S, 0)
        self.mesh.insert(idx, row)
        self.h[4] += 1
        self.names.append(name)
        self.added_props += 1
        return idx

    def set_mesh(self, idx, pair, near_m=None, far_m=None):
        row = self.mesh[idx]
        scale = max(1 / 16, max(abs(q.arrays()[0]).max() for q in pair) / 32000)
        row['scale'] = scale
        if near_m is not None:
            row['near'][0] = near_m * S
        if far_m is not None:
            row['near'][1] = far_m * S
        self.new[idx] = [q.finish(scale)[:2] for q in pair]

    def replace_prop(self, name, make_fn, far_m=90):
        pair = [make_fn(True), make_fn(False)]
        near_m = getattr(make_fn, 'near', 16.)
        idx = self.prop_slot(name, near_m, far_m)
        self.set_mesh(idx, pair, near_m=near_m, far_m=far_m)

    def upgrade_market_hall(self):
        """Surgically upgrade market.0.* near LOD while preserving builds_halls architecture, lights & far LOD."""
        cells = [tuple(map(int, n.split('.')[1:])) for n in self.names if n.startswith('market.')]
        assert cells, 'No market.*.* chunks in PNAM'
        m_hall = self.mat_id('hall_trays')
        m_planks = self.mat_id('planks')
        m_boards = self.mat_id('boards')
        m_gloss = self.mat_id('gloss')
        m_steel = self.mat_id('steel')

        added_ready = _build_market_hall_goods()
        split = kit.split(added_ready, 40., set(cells))
        before_n = after_n = stripped_total = 0

        for key in cells:
            name = f'market.{key[0]}.{key[1]}'
            idx = self.first + self.names.index(name)
            off = np.array([key[0] * 40., 0., key[1] * 40.])
            p, n, m, ao, uv, t = self.read_lod(idx, 0)
            before_n += len(t)
            pts_m = p[t] / M + off
            ctr = pts_m.mean(1)
            x, y, z = ctr.T
            ymin = pts_m[:, :, 1].min(1)
            ymax = pts_m[:, :, 1].max(1)
            mat = m[t[:, 0]]

            # Surgical removal: ONLY old trays, stickers, tea blocks, old scales, and old primary-colour window boxes.
            rem = (mat == m_hall) if m_hall >= 0 else np.zeros(len(t), bool)
            # Interior stall tabletops (keeps stall bases y<=1.10, corner posts y=0.08..2.6, canopies & lamps untouched!)
            rem |= ((np.abs(x) < 13.8) & (np.abs(z) < 25.5) & (ymin >= 1.105) & (ymax <= 1.73) &
                    ((mat == m_planks) | (mat == m_gloss) | (mat == m_steel)))
            # Interior back-wall old oak ledge beneath old stickers
            rem |= ((np.abs(x) > 14.65) & (np.abs(x) < 14.90) & (np.abs(z) < 24.2) &
                    (ymin >= 1.47) & (ymax <= 1.58) & (mat == m_boards))
            # Exterior window dark backing & primary-colour rectangles (keeps oak sill y<=0.85, strip light, fascia!)
            rem |= ((np.abs(x) > 15.03) & (np.abs(x) < 15.60) & (np.abs(z) < 24.2) &
                    (ymin >= 0.84) & (ymax <= 3.17) & (mat == m_gloss))
            # Exterior window 3 old thin shelves (keeps oak sill top face at y=0.85 untouched!)
            rem |= ((np.abs(x) > 15.03) & (np.abs(x) < 15.60) & (np.abs(z) < 24.2) &
                    (ymin >= 0.875) & (ymax <= 2.26) & (mat == m_boards))

            stripped_total += int(rem.sum())
            t_keep = t[~rem]
            if key in split:
                u = split[key][1].arrays()
                merged = kit.Ready(tuple(np.concatenate([v, w]) for v, w in zip((p, n, m, ao, uv, t_keep), (*u[:5], u[5] + len(p)))))
            else:
                merged = kit.Ready((p, n, m, ao, uv, t_keep))
            far_ready = kit.Ready(self.read_lod(idx, 1))
            after_n += merged.triangles()
            self.set_mesh(idx, [merged, far_ready])
        print(f'market hall upgraded: near {before_n} -> {after_n} ({after_n - before_n:+d}, stripped {stripped_total}), far +0', flush=True)

    def upgrade_fish_market(self):
        """Surgically upgrade fish_market.0.0 near LOD while preserving architecture, signs, clock & far LOD."""
        if 'fish_market.0.0' not in self.names:
            return
        idx = self.first + self.names.index('fish_market.0.0')
        m_hall = self.mat_id('hall_trays')
        m_planks = self.mat_id('planks')
        m_gloss = self.mat_id('gloss')
        m_steel = self.mat_id('steel')

        p, n, m, ao, uv, t = self.read_lod(idx, 0)
        before_n = len(t)
        pts_m = p[t] / M
        x, y, z = pts_m.mean(1).T
        ymin = pts_m[:, :, 1].min(1)
        ymax = pts_m[:, :, 1].max(1)
        mat = m[t[:, 0]]

        in_fc = (np.abs(z) > 2.3) & (np.abs(z) < 4.0) & (np.abs(x) < 26.5)
        rem = (mat == m_hall) if m_hall >= 0 else np.zeros(len(t), bool)
        rem |= in_fc & (mat == m_planks) & (ymin >= 1.055) & (ymax <= 1.24)
        rem |= in_fc & ((mat == m_gloss) | (mat == m_steel)) & (ymin >= 1.20) & (ymax <= 1.62)

        t_keep = t[~rem]
        u = _build_fish_market_goods().arrays()
        merged = kit.Ready(tuple(np.concatenate([v, w]) for v, w in zip((p, n, m, ao, uv, t_keep), (*u[:5], u[5] + len(p)))))
        far_ready = kit.Ready(self.read_lod(idx, 1))
        self.set_mesh(idx, [merged, far_ready])
        print(f'fish market upgraded: near {before_n} -> {merged.triangles()} ({merged.triangles() - before_n:+d}, stripped {int(rem.sum())}), far +0', flush=True)

    def replace_front_goods(self):
        """Upgrade all 13 front_* beach kiosk counters in near form (far form unchanged at 48 tris each)."""
        before_n = after_n = 0
        for name in front_goods.NAMES:
            pname = 'front_' + name
            if pname not in self.names:
                continue
            idx = self.first + self.names.index(pname)
            before_n += int(self.mesh[idx]['count'][0]) // 3
            pair = []
            for fine in (True, False):
                k = kit.Kit(fine)
                front_goods.piece(k, name)
                pair.append(kit.Ready(k.arrays()))
            after_n += pair[0].triangles()
            self.set_mesh(idx, pair)
        print(f'front_goods counters upgraded: near {before_n} -> {after_n} ({after_n - before_n:+d}), far +0', flush=True)

    def replace_pier(self):
        cells = [tuple(map(int, n.split('.')[1:])) for n in self.names if n.startswith('pier.')]
        assert cells, 'No pier.*.* chunks in PNAM'
        before_n = sum(int(self.mesh[self.first + self.names.index(f'pier.{i}.{j}')]['count'][0]) // 3 for i, j in cells)
        before_f = sum(int(self.mesh[self.first + self.names.index(f'pier.{i}.{j}')]['count'][1]) // 3 for i, j in cells)
        pair = []
        for fine in (True, False):
            k = pavilion.Joiner(fine)
            seaside.pier(k)
            ready = k.finish_piece()
            split = kit.split(ready, 60., set(cells))
            pair.append({f'pier.{i}.{j}': piece for (i, j), (_, piece) in split.items()})
        assert pair[0].keys() == pair[1].keys()
        for n in pair[0]:
            idx = self.first + self.names.index(n)
            self.set_mesh(idx, [pair[0][n], pair[1][n]], near_m=32.)
        after_n = sum(a.triangles() for a in pair[0].values())
        after_f = sum(a.triangles() for a in pair[1].values())
        print(f'pier upgraded: near {before_n} -> {after_n} ({after_n - before_n:+d}), far {before_f} -> {after_f} ({after_f - before_f:+d})', flush=True)

        # Disable the 20 old baked deckchair collision prisms in place (preserve every PRSM index).
        p0 = self.first + self.names.index('pier.0.0')
        t = self.things[self.things['mesh'] == p0][0]
        a = int(t['yaw']) * math.tau / 65536.0
        c, s = math.cos(a), math.sin(a)
        orig = t['p'].astype(float)
        axes = np.array([[c, s], [s, -c]])
        side = np.array(seaside.edge()[:8])
        targets = []
        for si in (-1, 1):
            for x in (31., 57., 82., 140., 160., 176., 199., 202., 205., 219.):
                w = float(np.interp(x, *side.T)) - .61
                targets.append(np.array([x, si * (w - 1.43)]))
        cleared = 0
        for r in self.prism:
            if r['count'] != 4:
                continue
            if abs(r['low'] - orig[1]) > 8.0 or abs(r['high'] - (orig[1] + .68 * M)) > 16.0:
                continue
            pts = (self.ring[r['first']:r['first'] + 4] - orig[[0, 2]]) @ axes / M
            ctr = pts.mean(0)
            if any(np.hypot(ctr[0] - tx, ctr[1] - tz) < .25 for tx, tz in targets):
                r['low'] = -99999.0
                r['high'] = -99999.0
                cleared += 1
        print(f'pier baked deckchair prisms disabled in place: {cleared}', flush=True)

    def add_pier_chairs(self):
        for name, fn in (('pier_chair_g', pier_furniture.chair_green), ('pier_chair_w', pier_furniture.chair_wine)):
            pair = []
            for fine in (True, False):
                k = pavilion.Joiner(fine)
                fn(k)
                pair.append(k.finish_piece())
            idx = self.prop_slot(name, 22., 180.)
            self.set_mesh(idx, pair, near_m=22., far_m=180.)

    def save(self, dst):
        if self.added_props:
            chunks = np.frombuffer(self.s[b'CHNK'], CHNK).copy()
            chunks['mesh'] += self.added_props
            self.s[b'CHNK'] = chunks.tobytes()
            self.s[b'PNAM'] = b''.join(n.encode() + b'\0' for n in self.names)
            self.s[b'BODY'] += np.zeros(self.added_props, bodies.BODY).tobytes()
        self.s[b'PRSM'] = self.prism.tobytes()
        vert = np.frombuffer(self.s[b'VERT'], VERTEX)
        ix = np.frombuffer(self.s[b'INDX'], '<u4')
        vs, ts = [], []
        nv = ni = 0
        for i, r in enumerate(self.mesh):
            base = int(r['base'])
            if i in self.new:
                pair = self.new[i]
                size = 0
                for j, (v, t) in enumerate(pair):
                    vs.append(v)
                    ts.append((t + size).astype('<u4'))
                    r['first'][j], r['count'][j] = ni, len(t)
                    size += len(v)
                    ni += len(t)
                for j in range(len(pair), 3):
                    r['first'][j], r['count'][j] = r['first'][j - 1], r['count'][j - 1]
                p = np.concatenate([v['p'] for v, t in pair]).astype(float) * r['scale']
                r['c'], r['r'] = (p.min(0) + p.max(0)) / 2, np.linalg.norm(np.ptp(p, 0)) / 2
            else:
                spans = list(dict.fromkeys((int(a), int(b)) for a, b in zip(r['first'], r['count'])))
                used = np.unique(np.concatenate([ix[a:a + b] for a, b in spans]))
                ranges, size = {}, len(used)
                for a, b in spans:
                    ranges[a, b] = ni
                    ts.append(np.searchsorted(used, ix[a:a + b]).astype('<u4'))
                    ni += b
                for j in range(3):
                    r['first'][j] = ranges[int(r['first'][j]), int(r['count'][j])]
                vs.append(vert[base + used.astype(np.int64)])
            r['base'] = nv
            nv += size
        self.s[b'VERT'] = np.concatenate(vs).tobytes()
        self.s[b'INDX'] = np.concatenate(ts).tobytes()
        self.s[b'MESH'] = np.array(self.mesh, MESH).tobytes()
        save_city(str(dst / 'city.trc'), self.h, self.order, self.s)

        after_near = sum(int(r['count'][0]) // 3 for r in self.mesh)
        after_far = sum(int(r['count'][1]) // 3 for r in self.mesh)
        d_near = after_near - self.base_near
        d_far = after_far - self.base_far
        trc_bytes = (dst / 'city.trc').stat().st_size
        print(f'BUDGET: near {self.base_near} -> {after_near} ({d_near:+d}, limit <= +60000); '
              f'far {self.base_far} -> {after_far} ({d_far:+d}, limit <= 0); '
              f'city.trc {trc_bytes:,} B ({trc_bytes / 1e6:.2f} MB, limit < 400 MB); +{self.added_props} props', flush=True)
        assert d_near <= 60000, f'Near triangle budget exceeded: {d_near:+d} > +60000'
        assert d_far <= 0, f'Far triangle budget exceeded: {d_far:+d} > 0'
        assert trc_bytes < 400_000_000, f'city.trc exceeds 400 MB: {trc_bytes:,} B'


def fit(old, new):
    old, new = Path(old), Path(new)
    assert old.resolve() != new.resolve(), 'OLD and NEW folders must differ'
    new.mkdir(exist_ok=True, parents=True)
    for name in ('city.trc', 'city.tex'):
        if (new / name).exists() and (old / name).exists() and (new / name).samefile(old / name):
            raise ValueError('destination shares source file: ' + name)

    town = Town(old)
    # 1. Refit 'goods' and 'wares' + append 6 new photographic sheets to city.tex & city.trc MATS/MTAB
    refit_tex(old / 'city.tex', new / 'city.tex', town)

    # 2. Rebuild all outdoor Market Square stall & trade props
    st_before_n = sum(int(town.mesh[town.first + town.names.index(n)]['count'][0]) // 3
                      for n in (['stall'] + list(market.PROPS.keys())) if n in town.names)
    st_before_f = sum(int(town.mesh[town.first + town.names.index(n)]['count'][1]) // 3
                      for n in (['stall'] + list(market.PROPS.keys())) if n in town.names)
    town.replace_prop('stall', market.stall, far_m=120)
    for name, (maker, far_m, _) in market.PROPS.items():
        town.replace_prop(name, maker, far_m=far_m)
    st_after_n = sum(len(town.new[town.first + town.names.index(n)][0][1]) // 3
                     for n in (['stall'] + list(market.PROPS.keys())))
    st_after_f = sum(len(town.new[town.first + town.names.index(n)][1][1]) // 3
                     for n in (['stall'] + list(market.PROPS.keys())))
    print(f'market props rebuilt ({1 + len(market.PROPS)}): near {st_before_n} -> {st_after_n} ({st_after_n - st_before_n:+d}), '
          f'far {st_before_f} -> {st_after_f} ({st_after_f - st_before_f:+d})', flush=True)

    # 3. Surgically upgrade Market Hall, Fish Market, Beach Kiosks, and Pier
    town.upgrade_market_hall()
    town.upgrade_fish_market()
    town.replace_front_goods()
    town.replace_pier()
    town.add_pier_chairs()
    town.save(new)


if __name__ == '__main__':
    fit(sys.argv[1], sys.argv[2])
