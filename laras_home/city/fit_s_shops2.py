"""run.py fit_s_shops2 OLD NEW.

Round 5 Kingsmere realism pass: SHOP FRONTS, PUBS, AWNINGS AND THE STALLS OF THE MARKET.

Upgrades (idempotent from m10c/out, writes ONLY city.trc and city.tex via atomic os.replace):
1. Textures (city.tex: +1 layer only 109 -> 110, +2.8 MB):
   - Replaces 'fabric' (pic 32) in-place: heavy woven canvas, faded stripes, stitched seams,
     subtle water stains, crease normal map.
   - Replaces tSigns (2048x2048) in-place: 2x-supersampled raised gilt/painted serif letters
     with dark 3D extruded bevel sides + glossy 1980s moulded plastic lettering on #26, #36, #44,
     full RGB edge bleed into alpha=0 before mip generation.
   - Appends 1 new 1024x1024 layer 'shops2_sheet' (flags 32769):
     * 8 pictorial English pub hanging signs (matching the real pub fascia names)
     * Alpha-keyed + colour-bled hanging flower basket from job_s_cx_objects/art/hanging_basket.png
     * Weathered cast-iron diamond-tread barrels' cellar flap + bump/roughness map
     * 4 pub dish-of-the-day chalk slates
     * OPEN / CLOSED hanging door cards, 2 corner sticker clusters, 4 interior sale banners
2. Shopfront modules (MESH[37..42]):
   - Painted wood with real 15-17 cm thickness, pilasters with carved volute consoles & gilt
     rosettes, fielded stall risers with granite kick plinths, roller blind box tucked under
     moulded fascia, graceful curved enamel swan-neck lamps, upgraded recessed glazed shop door
     with worn brass pull handle, kickplate & letterbox, and upgraded sagging shop awning keeping
     exact front bar coordinates (z=740, y=fascia-266) for all 179 AWNING holds.
   - Surgically removes the 416 bogus static-chunk house-door 'plate' quads glued inside
     non-ROOM shop recesses by fit_s_fronts.py (leaving residential doors & alarms untouched).
   - Recolours unlocked shop facades (FACD.paint) with curated English high-street colours so
     adjacent shops never share the same paint colour.
3. Market stalls & all 11 trades (stall, stall_top, stall_half, stall_rolled, market_*):
   - Heavy sagging waxed canvas (4-5.5 cm sag between rafters), irregular non-uniform scalloped
     valance, side valances, steel poles with bolted clamps, spring clips & sandbags/weights at
     all 4 feet.
   - Full-drop pleated stall cloth down to the setts (y0 = 0.02 m) with visible stacked crates &
     bags tucked underneath; paper bags on front corner S-hook, prominent dial scales & till box.
   - Dense individual 3D fruit & vegetables (varied size, turn, colour — not a flat carpet),
     28+ sculpted 3D wet fish & shellfish on glistening crushed ice, upgraded bread/cheese/
     flowers/cloth/crockery/books/records/tools with tipped boxes and genuine sold gaps.
4. Pub 3D props (placed once per contiguous pub frontage with strict door/A-board/bike clearance):
   - Wrought-iron bracket hanging pub signs (matched by pub name), coach wall lanterns,
     hanging flower baskets, slope-aligned flush cast-iron barrels' cellar flaps in the pavement,
     and framed dish-of-the-day chalk slates.

Preserves exact DOOR, ROOM, HOLD (including all 179 AWNING holds), LFST, LFMS, and stall pitch
counts and positions, and verifies bike-to-shopfront clearance.
"""
from collections import Counter, defaultdict
import math
import os
from pathlib import Path
from random import Random
import shutil
import struct
import sys
import time

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from scipy.ndimage import binary_dilation, binary_fill_holes, distance_transform_edt, gaussian_filter
from scipy.spatial import cKDTree

import bodies
import facade
import kit
import market
import market_paint
import textures
from kit import M, Kit, rgb
from mesh import FRAME, MAT, PAINT, TRIM, VERTEX, WALL, Mesh

S = 1024.0
WHITE = 0xFFFFFFFF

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

SIGN_NAMES = [t for line in textures.SIGNS.split('\n') for t in line.split('|')]
K_TRADES = (
    1, 2, 7, 6, 19, 4, 2, 4, 5, 5, 1, 3, 2, 11, 23, 2,
    8, 9, 5, 10, 11, 1, 20, 5, 17, 12, 2, 14, 20, 24, 13, 2,
    0, 7, 21, 5, 19, 16, 2, 3, 5, 22, 4, 5, 14, 5, 15, 15,
    4, 4, 5, 16, 18, 0, 2, 0, 15, 3, 23, 11, 23, 5, 25, 20,
)
# Pub sign index in textures.SIGNS -> tile index 0..7 in shops2_sheet
PUB_SIGN_TILE = {
    8: 0,   # The Three Herons
    9: 1,   # Mariners' Arms
    18: 2,  # The Crossed Keys
    23: 3,  # The Anchor
    35: 4,  # The Mitre
    40: 3,  # The Old Dock (maritime anchor/dock)
    43: 5,  # Moon & Sixpence
    45: 6,  # Seven Stars
    50: 7,  # The Weaver / Ferryman
    61: 7,  # The Ferryman
}
# Curated English high-street shopfront colours (AABBGGRR via rgb(r,g,b))
HIGH_STREET_PALETTE = [
    rgb(26, 56, 32),   # 0 bottle green
    rgb(84, 26, 34),   # 1 oxblood
    rgb(22, 38, 70),   # 2 deep navy
    rgb(198, 182, 160),# 3 heritage cream
    rgb(28, 30, 32),   # 4 satin black
    rgb(36, 68, 46),   # 5 racing green
    rgb(64, 26, 52),   # 6 claret plum
    rgb(48, 68, 86),   # 7 Georgian slate-blue
    rgb(62, 43, 30),   # 8 dark mahogany
    rgb(30, 64, 66),   # 9 deep coastal teal
]
BASKET_ART_PATH = Path('build/street/job_s_cx_objects/art/hanging_basket.png')
PREFIX = 'shops2_'


# ---------------------------------------------------------------------------------------------------- utilities
def gl_hash(x):
    x = int(x) & 0xFFFFFFFF
    x ^= (x >> 16)
    x = (x * 0x7FEB352D) & 0xFFFFFFFF
    x ^= (x >> 15)
    x = (x * 0x846CA68B) & 0xFFFFFFFF
    return (x ^ (x >> 16)) & 0xFFFFFFFF


def yaw_from_normal(nx, nz):
    """Thing.yaw whose local +z faces (nx, nz) and local +x faces (-nz, nx)."""
    return int(round(math.atan2(nx, -nz) * 32768.0 / math.pi)) & 65535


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
    tmp = str(path) + '.tmp'
    with open(tmp, 'wb') as f:
        f.write(struct.pack('<8s6I', b'TRCITY01', *head) + table)
        for p, data in body:
            f.write(b'\0' * (p - f.tell()))
            f.write(data)
    os.replace(tmp, str(path))


def ground_fn(sec):
    hill = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, 1025)
    road = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048)

    def height(x, z):
        gx = float(np.clip(x / 512.0, 0.0, 1023.999))
        gz = float(np.clip(z / 512.0, 0.0, 1023.999))
        i, j = int(gx), int(gz)
        a, b = gx - i, gz - j
        h = ((1.0 - a) * hill[i, j] + a * hill[i + 1, j]) * (1.0 - b) + \
            ((1.0 - a) * hill[i, j + 1] + a * hill[i + 1, j + 1]) * b
        r_flag = int(road[min(2047, int(gx * 2.0)), min(2047, int(gz * 2.0))])
        return h - 6.0 * (r_flag & 8), r_flag
    return height


def bleed_alpha_rgb(rgba_u8, thresh=16):
    """Fill RGB of alpha<=thresh pixels from nearest solid pixel so mips/bilinear never form dark halos."""
    arr = rgba_u8.copy()
    solid = arr[..., 3] > thresh
    if solid.all() or not solid.any():
        return arr
    _, idx = distance_transform_edt(~solid, return_indices=True)
    arr[~solid, :3] = arr[idx[0, ~solid], idx[1, ~solid], :3]
    return arr


def _find_font(preferred):
    base = Path('C:/Windows/Fonts')
    for name in preferred:
        p = base / name
        if p.exists():
            return str(p)
    for name in ('georgiab.ttf', 'timesbd.ttf', 'arialbd.ttf', 'arial.ttf'):
        p = base / name
        if p.exists():
            return str(p)
    raise RuntimeError('No Windows font found')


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


def encode_mips(rgba_u8, srgb, mips_n, texconv=None, cutout_boost=0.0):
    """Encode RGBA uint8 into BC7 mip levels with straight-alpha RGB bleed on every mip so cutouts never rim."""
    cur = rgba_u8.astype(np.float32) / 255.0
    has_alpha = float(cur[..., 3].min()) < 0.99
    out = []
    for m_i in range(mips_n):
        u8 = np.clip(cur * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8)
        out.append(_bc7_mode6_level(u8))
        if cur.shape[0] == 1 and cur.shape[1] == 1:
            break
        nh, nw = max(1, cur.shape[0] // 2), max(1, cur.shape[1] // 2)
        sy, sx = cur.shape[0] // nh, cur.shape[1] // nw
        if has_alpha:
            a_blk = cur[..., 3].reshape(nh, sy, nw, sx)
            a_ds = a_blk.mean(axis=(1, 3))
            # Alpha-weighted colour downsample prevents transparent-pixel bleed from darkening solid edges
            w_blk = np.maximum(a_blk, 1e-4)
            rgb_src = np.power(np.clip(cur[..., :3], 0.0, 1.0), 2.2) if srgb else cur[..., :3]
            rgb_blk = rgb_src.reshape(nh, sy, nw, sx, 3)
            w_sum = w_blk.sum(axis=(1, 3), keepdims=False)[..., None]
            rgb_ds = (rgb_blk * w_blk[..., None]).sum(axis=(1, 3)) / np.maximum(w_sum, 1e-4)
            if srgb:
                rgb_ds = np.power(np.clip(rgb_ds, 0.0, 1.0), 1.0 / 2.2)
            if cutout_boost > 0.0 and m_i < 5:
                boost = cutout_boost if m_i < 3 else cutout_boost * 0.4
                a_ds = np.where((a_ds > 0.06) & (a_ds < 0.98), np.clip(a_ds * (1.0 + boost), 0.0, 1.0), a_ds)
            nxt = np.empty((nh, nw, 4), np.float32)
            nxt[..., :3] = rgb_ds
            nxt[..., 3] = a_ds
            # Re-bleed solid RGB into alpha<=0.12 pixels so next mip level has clean colours
            nxt_u8 = bleed_alpha_rgb(np.clip(nxt * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8), thresh=30)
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


def periodic_fbm(n, seed, freqs=(4, 8, 16, 32), weights=(0.40, 0.30, 0.18, 0.12)):
    rng = np.random.default_rng(seed)
    acc = np.zeros((n, n), np.float32)
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32) / n
    for f, w in zip(freqs, weights):
        g = rng.random((f, f), dtype=np.float32)
        u, v = xx * f, yy * f
        i0, j0 = np.floor(u).astype(np.int32) % f, np.floor(v).astype(np.int32) % f
        i1, j1 = (i0 + 1) % f, (j0 + 1) % f
        fu, fv = u - np.floor(u), v - np.floor(v)
        fu = fu * fu * (3.0 - 2.0 * fu)
        fv = fv * fv * (3.0 - 2.0 * fv)
        val = (g[j0, i0] * (1 - fu) * (1 - fv) + g[j0, i1] * fu * (1 - fv)
               + g[j1, i0] * (1 - fu) * fv + g[j1, i1] * fu * fv)
        acc += w * val
    return acc


def height_to_shape(h, strength=1.8, rough=0.82, ao=None):
    """Build RGBA uint8 shape texture (normal.xy, rough, ao) from float height field."""
    dx = np.gradient(h, axis=1) * strength
    dy = np.gradient(h, axis=0) * strength
    inv = 1.0 / np.sqrt(dx * dx + dy * dy + 1.0)
    nx = np.clip(0.5 - dx * inv * 0.5, 0.0, 1.0)
    ny = np.clip(0.5 + dy * inv * 0.5, 0.0, 1.0)
    r_arr = np.broadcast_to(np.asarray(rough, np.float32), h.shape)
    if ao is None:
        ao_arr = np.clip(1.0 - 0.55 * np.clip(gaussian_filter(h, 4.0) - h, 0.0, 1.0), 0.35, 1.0)
    else:
        ao_arr = np.broadcast_to(np.asarray(ao, np.float32), h.shape)
    out = np.dstack([nx, ny, np.clip(r_arr, 0.04, 1.0), np.clip(ao_arr, 0.1, 1.0)])
    return np.clip(out * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8)


# ---------------------------------------------------------------------------------------------------- Pillar A: Textures
def make_weathered_fabric(n=1024):
    """Heavy woven waxed awning canvas with faded stripes, stitched vertical panel seams, water stains, creases."""
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    # 4 vertical stripe bands across U (2 painted / 2 unbleached ecru) with slightly soft woven transition
    stripe_pos = (xx / n) * 4.0
    stripe_idx = np.floor(stripe_pos) % 2.0
    # Slight yarn bleed along stripe edge
    edge_d = np.minimum(stripe_pos % 1.0, 1.0 - (stripe_pos % 1.0))
    yarn_jitter = 0.004 * np.sin(yy * 0.45) + 0.003 * periodic_fbm(n, 701, (16, 64), (0.6, 0.4))
    alpha = np.where(stripe_idx > 0.5, np.clip((edge_d - yarn_jitter) * 55.0, 0.0, 1.0),
                     np.clip(1.0 - (edge_d - yarn_jitter) * 55.0, 0.0, 1.0))
    # Heavy duck-canvas basket weave (warp + weft) + slub streaks
    warp = 0.5 + 0.5 * np.sin(xx * math.pi * 0.66)
    weft = 0.5 + 0.5 * np.sin(yy * math.pi * 0.66)
    weave = 0.89 + 0.075 * (warp * 0.55 + weft * 0.45) + 0.035 * np.sin(xx * math.pi * 0.33 + yy * math.pi * 0.33)
    slub = periodic_fbm(n, 702, (8, 32, 64), (0.45, 0.35, 0.20))
    # Sun fading + brownish-ochre water-stain tide marks
    stain_f = periodic_fbm(n, 703, (4, 8, 16), (0.50, 0.32, 0.18))
    ring = np.clip((stain_f - 0.56) * 5.0, 0.0, 1.0) * (1.0 - 0.45 * np.clip((stain_f - 0.72) * 5.0, 0.0, 1.0))
    # Vertical stitched panel seams at x = 0, 512 (every 2 stripes) with twin needle lines
    seam_dist = np.minimum(xx % 512.0, 512.0 - (xx % 512.0))
    seam_groove = np.exp(-(seam_dist / 3.2) ** 2)
    stitch_dash = ((yy % 14.0) < 7.0).astype(np.float32)
    stitch_line = (np.exp(-((seam_dist - 8.5) / 1.4) ** 2) + np.exp(-((seam_dist - 15.0) / 1.4) ** 2)) * stitch_dash
    # Diagonal soft cloth creases
    crease = 0.5 * np.sin((xx * 0.018 + yy * 0.011) + 2.8 * stain_f) + \
             0.35 * np.sin((xx * 0.029 - yy * 0.017) + 2.1 * slub)

    # Unbleached warm canvas ecru base (slightly warmer/dustier than pure white; shader tints where alpha=1)
    base_l = weave * (0.86 + 0.14 * slub) * (1.0 - 0.18 * seam_groove - 0.10 * stitch_line)
    # Soft sun-bleached tint variation & warm water-stain edges
    r = base_l * (0.95 - 0.10 * ring)
    g = base_l * (0.925 - 0.13 * ring)
    b = base_l * (0.865 - 0.19 * ring)
    # Slightly bleach dyed stripe alpha (0.82..0.96) so harsh saturated dyes look realistically sun-faded
    fade_a = alpha * (0.80 + 0.17 * (1.0 - 0.65 * stain_f))
    col = np.dstack([r, g, b, fade_a])
    col_u8 = np.clip(col * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8)

    # Height for normal map: weave + creases + stitched panel lap seam
    h = 0.25 * weave + 0.45 * crease - 0.65 * seam_groove - 0.25 * stitch_line + 0.18 * slub
    rough = np.clip(0.87 + 0.08 * slub - 0.06 * ring, 0.72, 0.97)
    ao = np.clip(1.0 - 0.22 * seam_groove - 0.08 * stitch_line - 0.08 * np.maximum(0.0, -crease), 0.68, 1.0)
    shp_u8 = height_to_shape(h, strength=1.5, rough=rough, ao=ao)
    return col_u8, shp_u8


def make_upgraded_signs():
    """2048x2048 tSigns atlas: 2x-supersampled raised gilt serif letters with dark 3D side + 3 loud 1980s plastic signs."""
    w, h = 512, 128
    ss = 2
    W, H = w * ss, h * ss
    im = Image.new('RGBA', (4 * w, 16 * h), (0, 0, 0, 0))
    serif_faces = [
        _find_font(['georgiab.ttf']),
        _find_font(['BASKVILL.TTF', 'timesbd.ttf']),
        _find_font(['GARABD.TTF', 'palab.ttf']),
        _find_font(['BOD_B.TTF', 'georgiab.ttf']),
        _find_font(['COPRGTB.TTF', 'cambriab.ttf']),
        _find_font(['palab.ttf', 'timesbd.ttf']),
        _find_font(['timesbd.ttf']),
        _find_font(['ROCKB.TTF', 'georgiab.ttf']),
    ]
    plastic_face = _find_font(['impact.ttf', 'arialbd.ttf'])
    plastic_face2 = _find_font(['arialbd.ttf', 'trebucbd.ttf'])
    gilt_inks = [
        (238, 198, 102),  # classic burnished gold leaf
        (246, 212, 124),  # bright 23ct gilt
        (244, 234, 206),  # heritage warm cream
        (228, 186, 86),   # aged antique gold
        (250, 246, 232),  # ivory enamel
    ]
    r = Random(1997)
    for i, raw_t in enumerate(SIGN_NAMES[:64]):
        cell = Image.new('RGBA', (W, H), (0, 0, 0, 0))
        d = ImageDraw.Draw(cell)
        is_80s = i in (26, 36, 44)  # Golden Fry, Victory Video, Portside Radio
        if is_80s:
            t = raw_t.upper()
            face = plastic_face if i != 44 else plastic_face2
            size = 178
            while size > 32:
                f = ImageFont.truetype(face, size)
                b = d.textbbox((0, 0), t, font=f)
                if b[2] - b[0] < W - 90 and b[3] - b[1] < H - 58:
                    break
                size -= 4
            tw, th = b[2] - b[0], b[3] - b[1]
            x = (W - tw) / 2 - b[0]
            y = (H - th) / 2 - b[1] - 6
            if i == 26:  # Golden Fry (bright yellow moulded acrylic on red fascia)
                side_c, face_c, hi_c, bar_c = (48, 12, 8), (252, 216, 46), (255, 246, 175), (252, 230, 92)
            elif i == 36:  # Victory Video (loud chrome-white/yellow on electric blue)
                side_c, face_c, hi_c, bar_c = (12, 18, 52), (248, 250, 255), (255, 255, 255), (236, 44, 42)
            else:  # Portside Radio (chunky charcoal/red-rimmed plastic on mustard)
                side_c, face_c, hi_c, bar_c = (16, 14, 14), (28, 30, 36), (118, 122, 130), (196, 34, 28)
            # Chunky 1980s moulded plastic 3D side extrusion (10 steps at 2x = 5 px depth)
            for s in range(11, 0, -1):
                shade = 0.65 + 0.35 * (1.0 - s / 11.0)
                sc = tuple(int(c * shade) for c in side_c) + (255,)
                d.text((x + s, y + s * 1.15), t, font=f, fill=sc)
            d.text((x - 1, y - 1), t, font=f, fill=hi_c + (255,))
            d.text((x, y), t, font=f, fill=face_c + (255,))
            # Bold 1980s accent stripe underneath
            d.rectangle([int((W - tw) / 2), int(H - 36), int((W + tw) / 2), int(H - 22)], fill=bar_c + (255,))
        else:
            is_pub = (K_TRADES[i] == 5)
            up = is_pub or (r.random() < 0.58)
            t = raw_t.upper() if up else raw_t
            face = serif_faces[i % len(serif_faces)]
            ink = gilt_inks[0 if is_pub else (i * 3 + 1) % len(gilt_inks)]
            size = 166
            while size > 28:
                f = ImageFont.truetype(face, size)
                b = d.textbbox((0, 0), t, font=f)
                if b[2] - b[0] < W - 110 and b[3] - b[1] < H - 64:
                    break
                size -= 4
            tw, th = b[2] - b[0], b[3] - b[1]
            x = (W - tw) / 2 - b[0]
            y = (H - th) / 2 - b[1] - 2
            # Dark extruded bevel side (raised gilt / painted wood lettering)
            for s in range(8, 0, -1):
                d.text((x + s * 1.05, y + s * 1.25), t, font=f, fill=(14, 11, 8, 255))
            # Subtle upper-left specular bevel catch on raised gilt edge
            hi = tuple(min(255, int(c * 1.12 + 12)) for c in ink)
            d.text((x - 1.5, y - 1.5), t, font=f, fill=hi + (255,))
            # Main letter face
            d.text((x, y), t, font=f, fill=ink + (255,))
            # Subtle vertical metallic gilt shading across the face
            arr = np.asarray(cell, np.float32)
            yy = np.linspace(0.0, 1.0, H, dtype=np.float32)[:, None]
            sheen = 0.90 + 0.14 * np.cos((yy - 0.34) * math.pi * 1.8)
            # Only modulate bright face pixels (not the dark extruded side)
            face_m = (arr[..., 3] > 200) & (arr[..., 0] > 90)
            sheen_2d = np.broadcast_to(sheen, (H, W))
            arr[face_m, :3] = np.clip(arr[face_m, :3] * sheen_2d[face_m, None], 0, 255)
            cell = Image.fromarray(arr.astype(np.uint8), 'RGBA')
            d = ImageDraw.Draw(cell)
            # Heritage pin-stripe border or flanking gilt diamond flourishes
            style_b = i % 3
            if style_b == 0:
                d.rectangle([16, 16, W - 17, H - 17], outline=(16, 13, 10, 255), width=6)
                d.rectangle([14, 14, W - 19, H - 19], outline=ink + (255,), width=4)
                d.rectangle([26, 26, W - 29, H - 29], outline=ink + (210,), width=2)
            elif style_b == 1 and tw < W - 240:
                for sg in (-1, 1):
                    cx = W / 2 + sg * (tw / 2 + 58)
                    cy = H / 2
                    pts = [(cx - 22, cy), (cx, cy - 18), (cx + 22, cy), (cx, cy + 18)]
                    d.polygon([(px + 4, py + 5) for px, py in pts], fill=(16, 13, 10, 255))
                    d.polygon(pts, fill=ink + (255,))
                    d.line([(cx + sg * 30, cy), (cx + sg * 68, cy)], fill=ink + (220,), width=4)
            else:
                # Top & bottom heritage gold rule lines
                d.line([(36, 22), (W - 36, 22)], fill=(16, 13, 10, 255), width=5)
                d.line([(34, 20), (W - 38, 20)], fill=ink + (235,), width=3)
                d.line([(36, H - 20), (W - 36, H - 20)], fill=(16, 13, 10, 255), width=5)
                d.line([(34, H - 22), (W - 38, H - 22)], fill=ink + (235,), width=3)

        down = cell.resize((w, h), Image.Resampling.LANCZOS)
        im.paste(down, ((i % 4) * w, (i // 4) * h))

    # Bleed solid RGB outward into alpha=0 so bilinear filtering & mips never produce black outlines
    arr_u8 = bleed_alpha_rgb(np.asarray(im, np.uint8), thresh=24)
    return arr_u8


def _draw_pub_sign_tile(idx):
    """Paint one 256x256 pictorial English pub hanging sign tile (RGBA)."""
    w = h = 256
    im = Image.new('RGBA', (w, h), (22, 24, 26, 255))
    d = ImageDraw.Draw(im)
    f_title = ImageFont.truetype(_find_font(['georgiab.ttf', 'timesbd.ttf']), 22)
    f_sub = ImageFont.truetype(_find_font(['georgiab.ttf', 'timesbd.ttf']), 14)

    # Palette & title per sign 0..7
    specs = [
        ('THE THREE HERONS', 'EST. 1842', (24, 38, 52), (56, 86, 108)),
        ("MARINERS' ARMS", 'FINE ALES', (78, 22, 26), (112, 38, 36)),
        ('CROSSED KEYS', 'FREE HOUSE', (20, 52, 34), (34, 78, 52)),
        ('THE ANCHOR', 'HARBOUR TAVERN', (20, 32, 58), (38, 58, 92)),
        ('THE MITRE', 'COACHING INN', (72, 20, 40), (104, 34, 62)),
        ('MOON & SIXPENCE', 'ALES & SPIRITS', (18, 24, 54), (36, 48, 96)),
        ('SEVEN STARS', 'TRADITIONAL INN', (16, 22, 48), (32, 44, 88)),
        ('THE FERRYMAN', 'QUAYSIDE INN', (22, 48, 54), (44, 84, 92)),
    ]
    title, sub, bg0, bg1 = specs[idx]
    # Rich vertical painted-board gradient
    arr = np.zeros((h, w, 4), np.uint8)
    t = np.linspace(0.0, 1.0, h)[:, None]
    for c in range(3):
        arr[:, :, c] = np.clip((bg1[c] * (1 - t) + bg0[c] * t), 0, 255).astype(np.uint8)
    arr[:, :, 3] = 255
    # Subtle woodboard grain & varnish patina
    gn = periodic_fbm(256, 810 + idx, (4, 16, 32), (0.45, 0.35, 0.20))
    arr[..., :3] = np.clip(arr[..., :3].astype(np.float32) * (0.86 + 0.26 * gn[..., None]), 0, 255).astype(np.uint8)
    im = Image.fromarray(arr, 'RGBA')
    d = ImageDraw.Draw(im)

    gold = (232, 194, 96, 255)
    gold_dk = (146, 112, 44, 255)
    cream = (242, 232, 204, 255)
    dark = (18, 15, 12, 255)

    # Outer timber rebate + double gilt moulding border
    d.rectangle([0, 0, w - 1, h - 1], outline=(34, 26, 18, 255), width=8)
    d.rectangle([10, 10, w - 11, h - 11], outline=gold, width=3)
    d.rectangle([16, 16, w - 17, h - 17], outline=gold_dk, width=2)

    cx, cy = 128, 116
    if idx == 0:  # Three Herons
        d.rectangle([20, 154, 236, 198], fill=(32, 54, 48, 255))
        for rx in range(28, 232, 14):
            d.line([(rx, 196), (rx + (rx % 5) - 2, 142 + (rx % 17))], fill=(142, 128, 72, 255), width=2)
        for hx, hy, sc in ((76, 148, 0.88), (128, 138, 1.0), (182, 150, 0.86)):
            d.ellipse([hx - 16 * sc, hy - 10 * sc, hx + 18 * sc, hy + 12 * sc], fill=(228, 232, 234, 255), outline=(140, 148, 154, 255), width=2)
            d.line([(hx - 2, hy + 10 * sc), (hx - 5, hy + 42 * sc)], fill=(196, 162, 86, 255), width=2)
            d.line([(hx + 4, hy + 10 * sc), (hx + 7, hy + 42 * sc)], fill=(196, 162, 86, 255), width=2)
            d.line([(hx + 10 * sc, hy - 6 * sc), (hx + 6 * sc, hy - 34 * sc), (hx + 16 * sc, hy - 42 * sc)], fill=(238, 240, 242, 255), width=4)
            d.polygon([(hx + 16 * sc, hy - 44 * sc), (hx + 34 * sc, hy - 40 * sc), (hx + 16 * sc, hy - 36 * sc)], fill=(224, 174, 62, 255))
    elif idx == 1:  # Mariners' Arms (ship's wheel & heraldic shield)
        d.ellipse([cx - 56, cy - 56, cx + 56, cy + 56], outline=gold, width=8)
        d.ellipse([cx - 42, cy - 42, cx + 42, cy + 42], outline=gold_dk, width=3)
        for k in range(8):
            a = k * math.pi / 4.0
            d.line([(cx + 16 * math.cos(a), cy + 16 * math.sin(a)), (cx + 70 * math.cos(a), cy + 70 * math.sin(a))], fill=gold, width=5)
        d.polygon([(cx - 26, cy - 26), (cx + 26, cy - 26), (cx + 24, cy + 12), (cx, cy + 34), (cx - 24, cy + 12)], fill=(28, 52, 88, 255), outline=gold, width=3)
        d.line([(cx, cy - 26), (cx, cy + 32)], fill=gold, width=2)
        d.line([(cx - 24, cy - 4), (cx + 24, cy - 4)], fill=gold, width=2)
    elif idx == 2:  # Crossed Keys
        for sg in (-1, 1):
            x0, y0 = cx - sg * 48, cy - 42
            x1, y1 = cx + sg * 48, cy + 48
            d.line([(x0, y0), (x1, y1)], fill=dark, width=11)
            d.line([(x0, y0), (x1, y1)], fill=gold, width=7)
            d.ellipse([x0 - 18, y0 - 18, x0 + 18, y0 + 18], outline=gold, width=6)
            d.ellipse([x0 - 10, y0 - 10, x0 + 10, y0 + 10], outline=gold_dk, width=2)
            # Key bit teeth
            d.rectangle([x1 - 10, y1 - 8, x1 + 10, y1 + 12], fill=gold, outline=dark, width=2)
    elif idx == 3:  # The Anchor
        d.ellipse([cx - 14, cy - 60, cx + 14, cy - 34], outline=gold, width=6)
        d.line([(cx, cy - 36), (cx, cy + 52)], fill=gold, width=9)
        d.line([(cx - 40, cy - 22), (cx + 40, cy - 22)], fill=gold, width=8)
        d.arc([cx - 52, cy - 6, cx + 52, cy + 58], 12, 168, fill=gold, width=9)
        d.polygon([(cx - 54, cy + 20), (cx - 38, cy + 10), (cx - 42, cy + 32)], fill=gold)
        d.polygon([(cx + 54, cy + 20), (cx + 38, cy + 10), (cx + 42, cy + 32)], fill=gold)
        # Rope coil wrapping shank
        for rj in range(3):
            ry = cy - 12 + rj * 20
            d.arc([cx - 24, ry, cx + 24, ry + 18], 180, 360, fill=(208, 182, 128, 255), width=4)
    elif idx == 4:  # The Mitre
        pts = [(cx, cy - 58), (cx + 46, cy - 6), (cx + 38, cy + 46), (cx - 38, cy + 46), (cx - 46, cy - 6)]
        d.polygon(pts, fill=gold, outline=dark, width=3)
        d.line([(cx, cy - 54), (cx, cy + 44)], fill=(138, 30, 38, 255), width=8)
        d.rectangle([cx - 40, cy + 28, cx + 40, cy + 46], fill=(138, 30, 38, 255), outline=gold, width=3)
        for jx in (-24, 0, 24):
            d.ellipse([cx + jx - 5, cy + 32, cx + jx + 5, cy + 42], fill=cream)
    elif idx == 5:  # Moon & Sixpence
        d.ellipse([cx - 58, cy - 48, cx + 22, cy + 32], fill=gold)
        d.ellipse([cx - 38, cy - 52, cx + 32, cy + 22], fill=bg1 + (255,))
        d.ellipse([cx + 4, cy - 2, cx + 58, cy + 52], fill=(214, 218, 224, 255), outline=(120, 126, 134, 255), width=4)
        d.ellipse([cx + 12, cy + 6, cx + 50, cy + 44], outline=(168, 174, 182, 255), width=2)
        d.text((cx + 22, cy + 15), '6d', font=f_title, fill=(84, 88, 96, 255))
    elif idx == 6:  # Seven Stars
        d.ellipse([cx - 60, cy - 60, cx + 60, cy + 60], outline=gold_dk, width=2)
        star_pts = [(cx, cy)] + [(cx + 44 * math.cos(k * math.tau / 6 - 0.5), cy + 44 * math.sin(k * math.tau / 6 - 0.5)) for k in range(6)]
        for sx, sy in star_pts:
            poly = []
            for k in range(16):
                rr = 14 if k % 2 == 0 else 5.5
                a = k * math.tau / 16
                poly.append((sx + rr * math.cos(a), sy + rr * math.sin(a)))
            d.polygon(poly, fill=gold, outline=dark, width=1)
    else:  # The Ferryman (boat & crossed oars)
        for sg in (-1, 1):
            d.line([(cx - sg * 54, cy - 42), (cx + sg * 54, cy + 40)], fill=gold, width=6)
            d.polygon([(cx + sg * 40, cy + 24), (cx + sg * 62, cy + 36), (cx + sg * 54, cy + 48), (cx + sg * 34, cy + 34)], fill=gold)
        d.polygon([(cx - 56, cy + 12), (cx + 56, cy + 12), (cx + 38, cy + 36), (cx - 38, cy + 36)], fill=(62, 38, 22, 255), outline=gold, width=3)
        for wy in (cy + 40, cy + 50):
            d.line([(36, wy), (220, wy)], fill=(110, 168, 186, 220), width=3)

    # Banner plate at bottom with crisp title
    d.rectangle([18, 188, w - 19, 238], fill=(16, 18, 20, 235), outline=gold, width=2)
    bb = d.textbbox((0, 0), title, font=f_title)
    d.text(((w - (bb[2] - bb[0])) / 2 - bb[0], 193 - bb[1]), title, font=f_title, fill=gold)
    bb2 = d.textbbox((0, 0), sub, font=f_sub)
    d.text(((w - (bb2[2] - bb2[0])) / 2 - bb2[0], 218 - bb2[1]), sub, font=f_sub, fill=cream)
    return im


def _key_hanging_basket():
    """Load real hanging_basket.png, preserve its existing clean RGBA alpha (bleeding RGB BEFORE resize!),
    crop out the top empty hook so flowers & basket fill the 256x256 tile cleanly, return RGBA + shape.
    """
    src = Image.open(BASKET_ART_PATH).convert('RGBA')
    arr = np.array(src, np.uint8)
    if int(arr[..., 3].min()) < 200:
        # Image already has a real transparent background! Preserve it cleanly.
        out = arr.copy()
    else:
        # Fallback if opaque white background
        rgb_f = arr[..., :3].astype(np.float32)
        lum = rgb_f.mean(axis=-1)
        sat = rgb_f.max(axis=-1) - rgb_f.min(axis=-1)
        white_cand = (lum > 224.0) & (sat < 28.0)
        from scipy.ndimage import label as cc_label
        lab, _ = cc_label(white_cand)
        border_labels = set(np.unique(np.concatenate([lab[0, :], lab[-1, :], lab[:, 0], lab[:, -1]])))
        border_labels.discard(0)
        bg = np.isin(lab, list(border_labels))
        dist = distance_transform_edt(~bg)
        out = arr.copy()
        out[..., 3] = np.clip(((dist - 0.5) / 1.8) * 255.0 + 0.5, 0, 255).astype(np.uint8)

    # Crop below the top hook (y >= 22% where flowers begin) so foliage & blooms fill the 256x256 tile generously
    y_cut = int(out.shape[0] * 0.22)
    sub = out[y_cut:, :]
    ys, xs = np.nonzero(sub[..., 3] > 32)
    y0, y1 = max(0, int(ys.min()) - 6), min(sub.shape[0], int(ys.max()) + 6)
    x0, x1 = max(0, int(xs.min()) - 6), min(sub.shape[1], int(xs.max()) + 6)
    crop = sub[y0:y1, x0:x1].copy()

    # Bleed solid RGB outward BEFORE resizing so Lanczos never pulls black (0,0,0) into flower/leaf edges!
    crop_bled = bleed_alpha_rgb(crop, thresh=80)
    rgb_im = Image.fromarray(crop_bled[..., :3], 'RGB')
    a_im = Image.fromarray(crop[..., 3], 'L')
    cw, ch = rgb_im.size
    sc = min(244.0 / cw, 244.0 / ch)
    nw, nh = max(1, int(round(cw * sc))), max(1, int(round(ch * sc)))
    rgb_rs = np.array(rgb_im.resize((nw, nh), Image.Resampling.LANCZOS), np.uint8)
    a_rs = np.array(a_im.resize((nw, nh), Image.Resampling.LANCZOS), np.uint8)
    # Crisp up alpha slightly so fine ivy leaves survive alpha-test cleanly
    a_rs = np.where(a_rs > 24, np.clip(a_rs.astype(np.float32) * 1.18, 0, 255).astype(np.uint8), np.uint8(0))

    tile_arr = np.zeros((256, 256, 4), np.uint8)
    ox, oy = (256 - nw) // 2, (256 - nh) // 2
    tile_arr[oy:oy + nh, ox:ox + nw, :3] = rgb_rs
    tile_arr[oy:oy + nh, ox:ox + nw, 3] = a_rs
    tile_arr = bleed_alpha_rgb(tile_arr, thresh=48)
    # Botanical bump from luminance
    lum_t = tile_arr[..., :3].astype(np.float32).mean(axis=-1) / 255.0
    shp = height_to_shape(lum_t, strength=2.2, rough=0.74, ao=np.clip(0.56 + 0.44 * lum_t, 0.42, 1.0))
    return tile_arr, shp


def _draw_cellar_flap():
    """256x256 weathered cast-iron diamond-tread double barrels' cellar flap (RGBA + shape)."""
    n = 256
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    # Diamond chequer tread grid
    u = ((xx + yy) * 0.125) % 1.0 - 0.5
    v = ((xx - yy) * 0.125) % 1.0 - 0.5
    # Alternating horizontal/vertical raised diamond lozenges
    cell_parity = ((np.floor((xx + yy) * 0.125) + np.floor((xx - yy) * 0.125)) % 2.0) > 0.5
    d_loz = np.where(cell_parity, np.abs(u) * 2.5 + np.abs(v) * 6.5, np.abs(u) * 6.5 + np.abs(v) * 2.5)
    tread = np.clip(1.0 - d_loz, 0.0, 1.0)
    # Outer iron frame border + central vertical twin-leaf seam + hinge straps
    border = (xx < 14) | (xx > n - 15) | (yy < 14) | (yy > n - 15)
    seam = np.abs(xx - 128.0) < 5.5
    hinges = ((yy > 34) & (yy < 58) | (yy > n - 58) & (yy < n - 34)) & ((xx < 52) | (xx > n - 53))
    # Two recessed lifting ring wells near center
    ring_l = np.hypot(xx - 102.0, yy - 128.0)
    ring_r = np.hypot(xx - 154.0, yy - 128.0)
    well = (ring_l < 13.0) | (ring_r < 13.0)
    ring_m = ((ring_l > 6.5) & (ring_l < 10.5)) | ((ring_r > 6.5) & (ring_r < 10.5))

    gn = periodic_fbm(n, 821, (4, 16, 32), (0.45, 0.35, 0.20))
    rust = np.clip((gn - 0.50) * 2.4, 0.0, 1.0)
    h = np.where(border, 0.72, np.where(hinges, 0.85, tread * 0.75))
    h = np.where(seam, 0.08, h)
    h = np.where(well, 0.15, h)
    h = np.where(ring_m, 0.82, h)
    h += 0.08 * gn

    # Cast iron colour: aged dark gunmetal on tread peaks, gritty charcoal + subtle rust in recesses
    base_g = 36.0 + 34.0 * h + 15.0 * tread
    r = base_g * (1.03 + 0.34 * rust * (1.0 - 0.55 * tread))
    g = base_g * (0.98 + 0.08 * rust)
    b = base_g * (0.96 - 0.14 * rust)
    col = np.dstack([r, g, b, np.full((n, n), 255.0)])
    col_u8 = np.clip(col, 0.0, 255.0).astype(np.uint8)
    rough = np.clip(0.86 - 0.40 * tread - 0.22 * border.astype(np.float32) + 0.12 * rust, 0.34, 0.96)
    ao = np.clip(0.55 + 0.45 * h, 0.25, 1.0)
    shp_u8 = height_to_shape(h, strength=3.2, rough=rough, ao=ao)
    return col_u8, shp_u8


def _draw_pub_slate(idx):
    """Draw one 128x256 pub Dish-of-the-Day chalk slate (RGBA)."""
    w, h = 128, 256
    gn = periodic_fbm(256, 830 + idx, (4, 16, 32), (0.45, 0.35, 0.20))[:h, :w]
    # Matte charcoal slate with dusty wiped chalk haze
    arr = np.zeros((h, w, 4), np.uint8)
    dust = np.clip((gn - 0.38) * 1.4, 0.0, 1.0) * 22.0
    arr[..., 0] = np.clip(32 + dust, 0, 255).astype(np.uint8)
    arr[..., 1] = np.clip(34 + dust, 0, 255).astype(np.uint8)
    arr[..., 2] = np.clip(36 + dust, 0, 255).astype(np.uint8)
    arr[..., 3] = 255
    im = Image.fromarray(arr, 'RGBA')
    d = ImageDraw.Draw(im)

    f_hdr = ImageFont.truetype(_find_font(['georgiab.ttf', 'timesbd.ttf']), 15)
    f_item = ImageFont.truetype(_find_font(['trebucbd.ttf', 'arialbd.ttf']), 13)
    f_sub = ImageFont.truetype(_find_font(['georgiai.ttf', 'georgia.ttf', 'arial.ttf']), 12)

    menus = [
        ("TODAY'S", "SPECIALS", [
            ("Steak & Ale Pie", "£5.25"),
            ("Fresh Cod & Chips", "£4.95"),
            ("Ploughman's", "£3.80"),
            ("Cask Hargraves", "£1.65"),
        ], "Served 12 - 2.30"),
        ("DISH OF", "THE DAY", [
            ("Lamb Hotpot", "£5.40"),
            ("Bangers & Mash", "£4.50"),
            ("Soup & Crusty Roll", "£2.40"),
            ("Real Ales on Tap", ""),
        ], "Hot Bar Food"),
        ("HARBOUR", "KITCHEN", [
            ("Fisherman's Pie", "£5.50"),
            ("Scampi & Chips", "£4.85"),
            ("Cheddar Toastie", "£2.20"),
            ("Local Cider", "£1.75"),
        ], "All Home Made"),
        ("CHEF'S", "BOARD", [
            ("Roast Beef", "£5.95"),
            ("Cottage Pie", "£4.60"),
            ("Crab Sandwich", "£3.20"),
            ("Apple Crumble", "£2.10"),
        ], "Fresh Daily"),
    ]
    h1, h2, items, foot = menus[idx]
    chalk_w = (232, 228, 214, 240)
    chalk_y = (238, 210, 126, 240)
    chalk_c = (206, 222, 212, 225)

    d.rectangle([5, 5, w - 6, h - 6], outline=chalk_y, width=2)
    y = 14
    for line in (h1, h2):
        bb = d.textbbox((0, 0), line, font=f_hdr)
        d.text(((w - (bb[2] - bb[0])) / 2 - bb[0], y), line, font=f_hdr, fill=chalk_y)
        y += 20
    d.line([(16, y + 3), (w - 16, y + 3)], fill=chalk_c, width=2)
    y += 14
    for name, price in items:
        d.text((11, y), name, font=f_item, fill=chalk_w)
        if price:
            bb = d.textbbox((0, 0), price, font=f_item)
            d.text((w - 11 - (bb[2] - bb[0]), y + 15), price, font=f_item, fill=chalk_y)
            y += 37
        else:
            y += 26
    d.line([(18, h - 34), (w - 18, h - 34)], fill=chalk_c, width=1)
    bb = d.textbbox((0, 0), foot, font=f_sub)
    d.text(((w - (bb[2] - bb[0])) / 2 - bb[0], h - 27), foot, font=f_sub, fill=chalk_c)
    return im


def make_shops2_sheet():
    """Build the single 1024x1024 shops2_sheet atlas matching city_shops2.inl pixel coords."""
    col = Image.new('RGBA', (1024, 1024), (0, 0, 0, 0))
    shp_arr = np.zeros((1024, 1024, 4), np.uint8)
    shp_arr[..., 0] = 128
    shp_arr[..., 1] = 128
    shp_arr[..., 2] = 180
    shp_arr[..., 3] = 255

    # Row 0-1 (y=0..512): 8 pictorial pub hanging signs (256x256 each)
    for idx in range(8):
        tile = _draw_pub_sign_tile(idx)
        x0, y0 = (idx % 4) * 256, (idx // 4) * 256
        col.paste(tile, (x0, y0))
        # Subtle bevelled woodboard normal & varnished satin roughness (0.38)
        yy, xx = np.mgrid[0:256, 0:256].astype(np.float32)
        h_sign = np.where((xx < 10) | (xx > 245) | (yy < 10) | (yy > 245), 0.75, 0.35) + \
                 0.06 * periodic_fbm(256, 850 + idx, (8, 32), (0.6, 0.4))
        shp_arr[y0:y0 + 256, x0:x0 + 256] = height_to_shape(h_sign, strength=1.4, rough=0.38)

    # Row 2 left (0, 512, 256, 768): hanging flower basket cutout
    b_col, b_shp = _key_hanging_basket()
    col.paste(Image.fromarray(b_col, 'RGBA'), (0, 512))
    shp_arr[512:768, 0:256] = b_shp

    # Row 2 mid (256, 512, 512, 768): cast-iron barrels' cellar flap
    cf_col, cf_shp = _draw_cellar_flap()
    col.paste(Image.fromarray(cf_col, 'RGBA'), (256, 512))
    shp_arr[512:768, 256:512] = cf_shp

    # Row 2 right (512..1024, 512..768): 4 pub Dish-of-the-Day chalk slates (128x256 each)
    for idx in range(4):
        sl = _draw_pub_slate(idx)
        x0 = 512 + idx * 128
        col.paste(sl, (x0, 512))
        gn = periodic_fbm(256, 870 + idx, (8, 32), (0.55, 0.45))[:, :128]
        shp_arr[512:768, x0:x0 + 128] = height_to_shape(gn * 0.25, strength=0.8, rough=0.88, ao=0.95)

    # Row 3 (y=768..1024): OPEN/CLOSED cards, Corner Stickers A & B, 4 Sale Banners
    d = ImageDraw.Draw(col)
    f_big = ImageFont.truetype(_find_font(['georgiab.ttf', 'timesbd.ttf']), 42)
    f_sm = ImageFont.truetype(_find_font(['georgiab.ttf', 'arialbd.ttf']), 17)
    f_ban = ImageFont.truetype(_find_font(['arialbd.ttf', 'impact.ttf']), 30)
    f_stk = ImageFont.truetype(_find_font(['arialbd.ttf']), 14)

    # OPEN card (0, 768, 256, 896)
    d.rounded_rectangle([14, 780, 242, 884], radius=12, fill=(22, 62, 38, 255), outline=(228, 194, 108, 255), width=5)
    d.rounded_rectangle([22, 788, 234, 876], radius=8, outline=(240, 230, 198, 210), width=2)
    bb = d.textbbox((0, 0), "COME IN WE'RE", font=f_sm)
    d.text((128 - (bb[2] - bb[0]) / 2, 796), "COME IN WE'RE", font=f_sm, fill=(242, 234, 206, 255))
    bb = d.textbbox((0, 0), "OPEN", font=f_big)
    d.text((128 - (bb[2] - bb[0]) / 2, 822), "OPEN", font=f_big, fill=(248, 224, 134, 255))

    # CLOSED card (256, 768, 512, 896)
    d.rounded_rectangle([270, 780, 498, 884], radius=12, fill=(104, 22, 28, 255), outline=(232, 206, 152, 255), width=5)
    d.rounded_rectangle([278, 788, 490, 876], radius=8, outline=(240, 230, 206, 200), width=2)
    bb = d.textbbox((0, 0), "SORRY WE'RE", font=f_sm)
    d.text((384 - (bb[2] - bb[0]) / 2, 796), "SORRY WE'RE", font=f_sm, fill=(244, 234, 210, 255))
    bb = d.textbbox((0, 0), "CLOSED", font=f_big)
    d.text((384 - (bb[2] - bb[0]) / 2, 822), "CLOSED", font=f_big, fill=(252, 246, 232, 255))

    # Corner Stickers Cluster A (0, 896, 256, 1024)
    # 1) Blue/cream card sticker, 2) round green trader decal, 3) yellow alarm decal
    d.rounded_rectangle([18, 916, 114, 976], radius=8, fill=(26, 62, 124, 248), outline=(242, 242, 238, 255), width=3)
    d.rectangle([22, 932, 110, 944], fill=(236, 186, 46, 255))
    d.text((30, 949), "CARDS", font=f_stk, fill=(248, 248, 244, 255))
    d.ellipse([128, 912, 206, 990], fill=(28, 98, 56, 245), outline=(244, 238, 212, 255), width=3)
    d.text((142, 938), "LOCAL", font=f_stk, fill=(248, 242, 210, 255))
    d.text((141, 954), "GUILD", font=f_stk, fill=(248, 242, 210, 255))
    d.rounded_rectangle([42, 982, 146, 1014], radius=4, fill=(232, 194, 38, 245), outline=(24, 24, 24, 255), width=2)
    d.text((54, 990), "ALARMED", font=f_stk, fill=(20, 20, 22, 255))

    # Corner Stickers Cluster B (256, 896, 512, 1024)
    d.rounded_rectangle([274, 914, 382, 964], radius=6, fill=(244, 240, 228, 248), outline=(36, 58, 96, 255), width=3)
    d.text((284, 922), "MON - SAT", font=f_stk, fill=(32, 46, 82, 255))
    d.text((288, 940), "9am - 5pm", font=f_stk, fill=(148, 34, 32, 255))
    d.ellipse([396, 916, 468, 988], fill=(244, 244, 240, 248), outline=(186, 30, 32, 255), width=5)
    d.line([(410, 930), (454, 974)], fill=(186, 30, 32, 255), width=5)
    d.rounded_rectangle([296, 974, 412, 1012], radius=6, fill=(34, 72, 118, 245), outline=(232, 200, 92, 255), width=2)
    d.text((310, 985), "WELCOME", font=f_stk, fill=(248, 232, 152, 255))

    # 4 Interior Sale Banners (512, 768..1024, 1024, +64 each) — compact single-pane 1997 printed card stock
    f_ban = ImageFont.truetype(_find_font(['georgiab.ttf', 'arialbd.ttf']), 34)
    banners = [
        ((142, 26, 28, 248), (222, 206, 152, 255), (244, 240, 228, 255), "SPRING SALE"),
        ((226, 214, 178, 248), (138, 28, 30, 255), (124, 24, 26, 255), "CLEARANCE SALE"),
        ((26, 44, 76, 248), (218, 192, 118, 255), (240, 236, 224, 255), "SPECIAL OFFERS"),
        ((232, 226, 208, 248), (34, 58, 42, 255), (34, 58, 42, 255), "NEW STOCK IN"),
    ]
    for bi, (bg, bord, txt_c, label) in enumerate(banners):
        y0 = 768 + bi * 64
        d.rectangle([518, y0 + 5, 1018, y0 + 59], fill=bg, outline=bord, width=3)
        bb = d.textbbox((0, 0), label, font=f_ban)
        d.text((768 - (bb[2] - bb[0]) / 2, y0 + 32 - (bb[3] - bb[1]) / 2 - bb[1]), label, font=f_ban, fill=txt_c)

    # Bleed solid RGB into alpha=0 for all Row 3 transparent cutout areas (keep Row 0-2 solid/already-bled)
    col_u8 = np.array(col, np.uint8)
    col_u8[768:1024, :] = bleed_alpha_rgb(col_u8[768:1024, :], thresh=20)
    return col_u8, shp_arr


def refit_city_tex(old_tex, new_tex, sec):
    """Replace fabric & tSigns in-place and append 1 new layer 'shops2_sheet' (+2.8 MB max)."""
    raw = Path(old_tex).read_bytes()
    head = list(struct.unpack_from('<8I', raw))
    magic, side, n_pic_old, mips, sw, sh, pw, ph = head
    assert magic == 0x58455454 and side == 1024

    mats = sec[b'MATS'].decode().split('\0')[:-1]
    mtab = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8).copy()

    fabric_layer = int(round(float(mtab[mats.index('fabric'), 0])))
    if 'shops2_sheet' in mats:
        sheet_mat_idx = mats.index('shops2_sheet')
        sheet_layer = int(round(float(mtab[sheet_mat_idx, 0])))
        n_pic_new = n_pic_old
    else:
        sheet_layer = n_pic_old
        n_pic_new = n_pic_old + 1
        row = mtab[mats.index('wares')].copy()
        row[0] = float(sheet_layer)
        row[7] = 32769.0
        mats.append('shops2_sheet')
        mtab = np.vstack([mtab, row[None, :]])
        sheet_mat_idx = len(mats) - 1
        sec[b'MATS'] = b''.join(n.encode() + b'\0' for n in mats)
        sec[b'MTAB'] = mtab.astype('<f4').tobytes()

    assert n_pic_new - n_pic_old <= 1, f'Budget: adding {n_pic_new - n_pic_old} layers (> 1)'

    texconv = None
    for cand in (os.environ.get('TEXCONV'), shutil.which('texconv')):
        if cand and Path(cand).exists():
            texconv = cand
            break

    fab_c, fab_s = make_weathered_fabric(side)
    sh_c, sh_s = make_shops2_sheet()
    signs_u8 = make_upgraded_signs()

    fab_c_m = encode_mips(fab_c, True, mips, texconv)
    fab_s_m = encode_mips(fab_s, False, mips, texconv)
    sh_c_m = encode_mips(sh_c, True, mips, texconv, cutout_boost=0.22)
    sh_s_m = encode_mips(sh_s, False, mips, texconv)

    # Count tSigns & tPosters mips exactly as textures.py writes them
    m_signs = 1
    while (sw >> m_signs) >= 4 and (sh >> m_signs) >= 4:
        m_signs += 1
    m_post = 1
    while (pw >> m_post) >= 4 and (ph >> m_post) >= 4:
        m_post += 1
    sign_mips = encode_mips(signs_u8, True, m_signs, texconv)
    sign_bytes = sum(max(1, ((sw >> k) + 3) // 4) * max(1, ((sh >> k) + 3) // 4) * 16 for k in range(m_signs))
    post_bytes = sum(max(1, ((pw >> k) + 3) // 4) * max(1, ((ph >> k) + 3) // 4) * 16 for k in range(m_post))
    new_signs_blob = b''.join(sign_mips)
    assert len(new_signs_blob) == sign_bytes

    head[2] = n_pic_new
    out, at = [], 32
    for set_idx, (f_mips, s_mips) in enumerate(((fab_c_m, sh_c_m), (fab_s_m, sh_s_m))):
        for m in range(mips):
            bsize = max(1, ((side >> m) + 3) >> 2) ** 2 * 16
            for k in range(n_pic_old):
                if k == fabric_layer:
                    out.append(f_mips[m])
                elif k == sheet_layer:
                    out.append(s_mips[m])
                else:
                    out.append(raw[at + k * bsize:at + (k + 1) * bsize])
            for k in range(n_pic_old, n_pic_new):
                out.append(s_mips[m])
            at += n_pic_old * bsize

    tail_len = len(raw) - at
    assert tail_len == sign_bytes + post_bytes, f'Unexpected city.tex tail {tail_len} != {sign_bytes + post_bytes}'
    out.append(new_signs_blob)
    out.append(raw[at + sign_bytes:])

    tmp = str(new_tex) + '.tmp'
    with open(tmp, 'wb') as f:
        f.write(struct.pack('<8I', *head))
        for chunk in out:
            f.write(chunk)
    os.replace(tmp, str(new_tex))
    delta_mb = (Path(new_tex).stat().st_size - Path(old_tex).stat().st_size) / 1e6
    print(f'city.tex refit: {n_pic_old} -> {n_pic_new} layers (+{n_pic_new - n_pic_old}, {delta_mb:+.2f} MB, '
          f'fabric={fabric_layer}, shops2_sheet={sheet_layer}, tSigns replaced, '
          f'{"texconv" if texconv else "native BC7"})', flush=True)
    return mats, sheet_mat_idx


# ---------------------------------------------------------------------------------------------------- Pillar B: Shopfront Modules
def _swan_neck_lamp(m, x, y_base, z_out=255.0):
    """Graceful curved black-enamel swan-neck bracket lamp with brass neck collar over a shop fascia."""
    iron = 'rubber'  # heritage satin black vitreous enamel / wrought iron
    # Wall rosette backing plate
    m.box(x - 16, y_base - 18, 46, x + 16, y_base + 18, 62, iron, 'b')
    # True arched S-curve swan-neck arm rising above cornice then curving forward & down
    pts = [
        (x, y_base, 54),
        (x, y_base + 38, 86),
        (x, y_base + 78, 134),
        (x, y_base + 90, 186),
        (x, y_base + 66, 232),
        (x, y_base + 32, z_out),
        (x, y_base + 8, z_out),
    ]
    m.tube(pts, 7.5, iron, 6, cap=False)
    # Small brass neck collar above enamel dome
    m.lathe([(14, 16), (17, 12), (17, 4), (14, 4)], 8, 'gilt', (x, y_base + 8, z_out), cap=False)
    # Flared dark-enamel ribbed dome shade (~23 cm diameter)
    m.lathe([
        (16, 10), (24, 4), (48, -14), (62, -32), (62, -38), (56, -38), (22, -16), (0, -8)
    ], 10, iron, (x, y_base + 8, z_out), cap=False)
    # Warm glowing bulb tucked cleanly beneath the dome rim
    m.lathe([(0, -40), (14, -36), (17, -26), (10, -14)], 8, 'lamp', (x, y_base + 8, z_out), cap=False)


def _upgraded_pilaster(m, x0, x1, hi, top, body, wood):
    """16 cm thick shop pilaster with granite plinth foot, fielded shaft, and carved volute console."""
    xc = 0.5 * (x0 + x1)
    # Solid 15.5 cm deep timber/stone body from wall out to z = 54..66
    m.box(x0, 0, -40, x1, hi + 24, 44, body, 'bdu')
    if not wood:
        m.box(x0, 0, 42, x1, 180, 68, 'granite', 'bd')
        facade.field(m, x0 + 6, 204, x1 - 6, hi - 110, 44, 9, body)
        facade.moulding(m, x0, x1, hi - 74, [(40, 0), (54, 0), (80, 52), (80, 74), (40, 74)], body)
        return
    # Granite scuffed kick plinth at the very foot + painted stepped wood base moulding
    m.box(x0, 0, 42, x1, 56, 72, 'granite', 'bd')
    facade.moulding(m, x0, x1, 56, [(42, 0), (70, 0), (70, 26), (60, 38), (60, 126), (68, 136), (68, 150), (42, 160)], body)
    m.rect(x0 + 2, 194, x1 - 2, 200, 69, 'gilt')
    # Recessed fielded panel on pilaster shaft
    facade.field(m, x0 + 7, 224, x1 - 7, hi - 118, 44, 10, body)
    # Necking astragal moulding beneath the console
    facade.moulding(m, x0, x1, hi - 102, [(42, 0), (58, 0), (58, 14), (48, 22), (48, 52), (76, 78), (84, 86), (84, 102), (42, 102)], body)
    # Carved scrolled volute console bracket projecting cleanly out to z = 148 beneath the cornice
    facade.moulding(m, x0 + 3, x1 - 3, hi, [
        (30, 0), (88, 0), (102, 22), (96, 56), (82, 78), (88, 138),
        (124, 186), (146, 208), (146, top - hi), (30, top - hi)
    ], body, 0.94)
    # Raised gilt rosette medallion on console scroll face
    facade.field(m, xc - 18, top - 56, xc + 18, top - 20, 146, 8, body, 'gilt')


def _upgraded_recess(m, c0, c, hi, dw, fine):
    """Recessed glazed shop door with worn brass handle, kickplate, letterbox & granite threshold."""
    z = -330.0
    m.poly([(c0, 0, 0), (c0, 0, z), (c0, hi, z), (c0, hi, 0)], 'shop', 0.8, uv=[(0.3, 0), (0.7, 0), (0.7, 1), (0.3, 1)])
    m.poly([(c, 0, z), (c, 0, 0), (c, hi, 0), (c, hi, z)], PAINT, [0.55, 0.9, 0.9, 0.55])
    m.poly([(c0, 4, 0), (c, 4, 0), (c, 4, z), (c0, 4, z)], 'setts', [0.8, 0.8, 0.5, 0.5])
    m.poly([(c0, hi, z), (c, hi, z), (c, hi, 0), (c0, hi, 0)], PAINT, 0.52)
    m.rect(c0, 0, c, hi, z - 18, PAINT, 0.65)
    m.box(c0, 0, z, c, 8, 6, 'granite', 'blr')
    if fine:
        m.box(c0, 8, z - 4, c, 21, z + 86, 'yorkstone', 'bdlr')
        m.extrude([(z + 64, 21), (z + 72, 25), (z + 86, 25), (z + 89, 17)], c0, c, 'gilt', caps=False)
        m.box(c0, 8, z - 15, c0 + 10, 128, 0, PAINT, 'bdl')
        for x in (c0, c - 15):
            m.box(x, 8, z - 18, x + 15, hi, z + 26, PAINT, 'bdu')
        m.box(c0, 924, z - 16, c, 956, z + 24, PAINT, 'blr')
        m.extrude([(z, 932), (z + 30, 932), (z + 30, 948), (z + 20, 958)], c0, c, PAINT, caps=False)
    leaf = Mesh()
    lw = dw - 20.0
    leaf.box(-lw / 2, 0, -22, lw / 2, 236, 0, PAINT, 'b')
    # Upper glazed door pane: UV x in [.55..90], y in [.15..60] matches shops2_glass OPEN/CLOSED card!
    leaf.poly([(-lw / 2 + 34, 236, -10), (lw / 2 - 34, 236, -10), (lw / 2 - 34, 862, -10), (-lw / 2 + 34, 862, -10)],
              'shop', uv=[(0.55, 0.15), (0.90, 0.15), (0.90, 0.60), (0.55, 0.60)])
    for x in (-lw / 2, lw / 2 - 34):
        leaf.box(x, 236, -22, x + 34, 862, 0, PAINT, 'b')
    leaf.box(-lw / 2, 862, -22, lw / 2, 922, 0, PAINT, 'b')
    leaf.poly([(-lw / 2, 940, -12), (lw / 2, 940, -12), (lw / 2, hi, -12), (-lw / 2, hi, -12)],
              'shop', uv=[(0.50, 0.60), (0.90, 0.60), (0.90, 0.80), (0.50, 0.80)])
    if fine:
        # Worn brass kickplate, brass letterbox with flap, curved brass D-pull handle on backplate
        facade.field(leaf, -lw / 2 + 8, 12, lw / 2 - 8, 118, 0, 5, 'gilt')
        facade.field(leaf, -68, 150, 68, 196, 0, 6, 'gilt')
        leaf.rect(-52, 165, 52, 178, 7, 'rubber')
        leaf.extrude([(6, 174), (15, 181), (6, 188)], -56, 56, 'gilt', caps=False)
        hx = lw / 2 - 20
        facade.field(leaf, hx - 13, 336, hx + 13, 592, 0, 5, 'gilt')
        leaf.tube([(hx, 358, 4), (hx - 14, 374, 46), (hx - 14, 554, 46), (hx, 570, 4)], 9, 'gilt', 7, cap=False)
        for hy in (106, 692):
            leaf.tube([(-lw / 2 + 5, hy, 3), (-lw / 2 + 5, hy + 68, 3)], 6, 'gilt', 5, cap=False)
        for s in (-1, 1):
            facade.stile(leaf, s * (lw / 2 - 36), 6, 234, 862, -10, 8, PAINT)
        leaf.extrude([(-10, 222), (14, 222), (14, 236), (-12, 242)], -lw / 2, lw / 2, PAINT, caps=False)
    m.add(leaf, ((c0 + c) / 2, 8, z))


def _upgraded_shop_awning(m, a, c, y, w, fine):
    """Sagging heavy canvas shop awning with irregular scallops & scissor arms.
    CRITICAL: preserves EXACT front bar at (z = 40 + 700 = 740, y_front = y - 260) for all 179 AWNING holds!
    """
    d, drop = 700.0, 260.0
    yy = y - drop
    z_front = 40.0 + d
    if not fine:
        for i in range(2):
            t0, t1 = i / 2.0, (i + 1) / 2.0
            p = [(40 + d * t, y - drop * t - 20 * math.sin(math.pi * t)) for t in (t0, t1)]
            q = [(a, p[1][1], p[1][0]), (c, p[1][1], p[1][0]), (c, p[0][1], p[0][0]), (a, p[0][1], p[0][0])]
            uv = [(0, 1 - t1), (w / 512, 1 - t1), (w / 512, 1 - t0), (0, 1 - t0)]
            m.poly(q, 'fabric', uv=uv)
            m.poly(q[::-1], 'fabric', 0.62, uv=uv[::-1])
        q = [(a, yy - 82, z_front), (c, yy - 82, z_front), (c, yy, z_front), (a, yy, z_front)]
        uv = [(0, 1), (w / 512, 1), (w / 512, 0.8), (0, 0.8)]
        m.poly(q, 'fabric', uv=uv)
        m.poly(q[::-1], 'fabric', 0.70, uv=uv[::-1])
        return

    # 18 x 10 sagging heavy canvas mesh (zero sag on rafters s=0, 0.5, 1.0 and along front bar t=1 -> exact AWNING holds!)
    nx, nt = 18, 10
    xs = np.linspace(a, c, nx + 1)
    ts = np.linspace(0.0, 1.0, nt + 1)
    pts = np.zeros((nx + 1, nt + 1, 3), float)
    uvs = np.zeros((nx + 1, nt + 1, 2), float)
    for ix, x in enumerate(xs):
        s = ix / nx
        # Two open bays between 3 rafters (s=0, 0.5, 1.0): 4.5 to 5.5 cm sag (20..24 u) + diagonal cloth creases
        bay_sag = abs(math.sin(s * math.tau))
        for it, t in enumerate(ts):
            z = 40.0 + d * t
            # Zero sag at t=0 (blind box) and t=1 (front roller bar), natural catenary belly in between
            sag = (21.0 * bay_sag + 7.0) * math.sin(math.pi * t)
            crease = 3.2 * math.sin(s * 17.0 + t * 11.0) * math.sin(math.pi * t) * math.sin(math.pi * s)
            pts[ix, it] = (x, y - drop * t - sag - crease, z)
            uvs[ix, it] = (s * (w / 512.0), 1.0 - t)
    for ix in range(nx):
        for it in range(nt):
            q = [pts[ix, it + 1], pts[ix + 1, it + 1], pts[ix + 1, it], pts[ix, it]]
            uv = [uvs[ix, it + 1], uvs[ix + 1, it + 1], uvs[ix + 1, it], uvs[ix, it]]
            m.poly(q, 'fabric', uv=uv)
            m.poly(q[::-1], 'fabric', 0.62, uv=uv[::-1])

    # Irregular non-uniform scalloped front valance (hand-cut look, varied lobe widths & depths, subtle Z wind wave)
    nv = 44
    vx = np.linspace(a, c, nv + 1)
    # Non-uniform scallop phase warp so teeth are never equal
    lobe_u = np.linspace(0.0, 1.0, nv + 1)
    phase = lobe_u * 9.3 + 0.28 * np.sin(lobe_u * 13.7 + 0.6) + 0.14 * np.cos(lobe_u * 23.1)
    scallop = np.abs(np.sin(phase * math.pi)) ** 0.72
    depth_var = 68.0 + 18.0 * np.sin(lobe_u * 7.3 + 1.1) + 12.0 * np.cos(lobe_u * 15.1)
    v_low = yy - (depth_var * (0.68 + 0.32 * scallop))
    v_z = z_front + 6.5 * np.sin(lobe_u * 19.4 + 0.4) + 3.0 * np.cos(lobe_u * 31.0)
    for ix in range(nv):
        u0, u1 = (ix / nv) * (w / 512.0), ((ix + 1) / nv) * (w / 512.0)
        q = [(vx[ix], v_low[ix], v_z[ix]), (vx[ix + 1], v_low[ix + 1], v_z[ix + 1]),
             (vx[ix + 1], yy, z_front), (vx[ix], yy, z_front)]
        uv = [(u0, 1.0), (u1, 1.0), (u1, 0.80), (u0, 0.80)]
        m.poly(q, 'fabric', uv=uv)
        m.poly(q[::-1], 'fabric', 0.68, uv=uv[::-1])

    # Front steel roller bar, end clamps & folding steel scissor arms
    m.tube([(a - 4, yy - 6, z_front - 6), (c + 4, yy - 6, z_front - 6)], 8, 'steel', 6)
    for x in (a + 24, c - 24):
        m.box(x - 14, y - 455, 30, x + 14, y - 405, 58, 'metal', 'b')  # wall pivot plate
        mid_z = 40.0 + d * 0.52
        mid_y = y - 245.0
        m.tube([(x, y - 430, 46), (x + (18 if x < 0 else -18), mid_y, mid_z), (x, yy - 12, z_front - 18)], 8, 'steel', 6)
        m.tube([(x, y - 28, 48), (x + (18 if x < 0 else -18), mid_y, mid_z)], 6, 'steel', 5)
        m.box(x - 10, yy - 20, z_front - 28, x + 10, yy + 4, z_front - 2, 'metal')  # front bar clamp


def make_upgraded_shop(w, h, door=False, awning=False, bays=2, style='wood'):
    """Rebuild shop_wood, shop_door, shop_awning, shop_plate, shop_plate_door with full English joinery craft."""
    wood = style == 'wood'
    body = PAINT if wood else TRIM

    def make(fine):
        m = Mesh()
        facade.lining(m, w, h, 360 if door else 46, body)
        fascia, top = h - 330.0, h - 96.0
        pw = 168.0 if fine and wood else 112.0  # ~16 cm thick pilasters on each bay edge
        for sx in (-1, 1):
            x0, x1 = (-w / 2, -w / 2 + pw / 2) if sx < 0 else (w / 2 - pw / 2, w / 2)
            if fine:
                _upgraded_pilaster(m, x0, x1, fascia - 34, top, body, wood)
            else:
                m.box(x0, 0, -40, x1, fascia + 40, 40, body, 'bdu')
                m.box(x0, 0, 40, x1, 155, 52, body, 'bd')
        a, c = -w / 2 + pw / 2, w / 2 - pw / 2
        dw = 390.0 if door else 0.0
        c0 = c - dw
        riser = 172.0 if wood else 64.0
        m.box(a, 0, -40, c0, riser, 0, PAINT if wood else 'granite', 'blr')
        if fine and wood:
            # Granite kick plinth & heavily moulded sill nosing
            m.extrude([(0, 0), (42, 0), (42, 28), (32, 36), (0, 36)], a, c0, 'granite', caps=False)
            m.extrude([(0, riser - 20), (30, riser - 14), (40, riser), (54, riser + 7),
                       (54, riser + 26), (42, riser + 33), (-28, riser + 40)], a, c0, PAINT, caps=False)
        else:
            m.extrude([(0, riser), (18, riser + 6), (18, riser + 22), (-24, riser + 34)], a, c0, PAINT if wood else 'alu', caps=False)

        hi = fascia - 34.0
        light = hi - 210.0 if wood else hi
        t = PAINT if wood else 'alu'

        def pane(x0, y0, x1, y1, z):
            m.poly([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], 'shop',
                   uv=[(x / w + 0.5, y / h) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))])

        n = bays if not door else max(1, bays - 1)
        for i in range(n):
            x0, x1 = a + (c0 - a) * i / n, a + (c0 - a) * (i + 1) / n
            pane(x0, riser, x1, light, -26)
            if fine:
                if not i:
                    facade.stile(m, a + 12, 12, riser + 30, hi, -28, 18, t)
                facade.stile(m, x1 - 12 if i == n - 1 else x1, 12 if i == n - 1 else 22, riser + 30, hi, -28, 20, t)
                if wood:
                    # Deep double-fielded raised stall-riser panels with gilt beading
                    facade.field(m, x0 + 20, 42, x1 - 20, riser - 24, 0, 15)
                    facade.field(m, x0 + 44, 62, x1 - 44, riser - 44, 15, 8)
                    m.rect(x0 + 52, 68, x1 - 52, 73, 24, 'gilt')
            else:
                facade.bar(m, x0, riser + 30, x0 + 22, hi, 0, 34, t, False)
                facade.bar(m, x1 - 22, riser + 30, x1, hi, 0, 34, t, False)
            if wood:
                pane(x0, light, x1, hi, -26)
                if fine:
                    m.extrude([(-26, light - 18), (10, light - 18), (20, light - 8), (20, light + 10),
                               (10, light + 18), (-26, light + 20)], x0 + 16, x1 - 16, t, caps=False)
                else:
                    facade.bar(m, x0 + 22, light - 15, x1 - 22, light + 15, 2, 34, t, False)
                for j in (range(1, 4) if fine else ()):
                    x = x0 + (x1 - x0) * j / 4
                    facade.stile(m, x, 6, light + 16, hi, -26, -2, t)

        if door:
            _upgraded_recess(m, c0, c, hi, dw, fine)
            if fine:
                m.box(c0 - 18, 0, -34, c0 + 10, hi, 24, t, 'bdu')
                m.box(c0 - 24, 0, -34, c0 + 12, riser + 34, 52, t, 'bd')

        # Roller blind box tucked directly under the fascia bottom (painted timber housing + underside lath slot)
        if fine:
            m.box(a - 4, hi - 14, 10, c + 4, fascia + 4, 72, body, 'bd')
            m.box(a + 8, hi - 18, 30, c - 8, hi - 10, 56, 'wood', 'u')  # retracted blind lath in underside slot
            m.rect(a + 8, hi - 19, c - 8, hi - 14, 57, 'gilt' if wood else 'alu')
        else:
            m.poly([(-w / 2, hi, 0), (w / 2, hi, 0), (w / 2, fascia, 34), (-w / 2, fascia, 34)], PAINT if wood else 'alu')

        for x, s in ((w / 2, 1), (-w / 2, -1)):
            m.poly([(x, hi, 0), (x, fascia, 34), (x, top, 68), (x, top, 0)][::-s], body, 0.8)
        m.extrude([(-30, hi), (10, hi)], a, c, body, 0.65, caps=False)

        # Sloping moulded fascia board & proud signboard
        m.poly([(-w / 2, fascia, 34), (w / 2, fascia, 34), (w / 2, top, 68), (-w / 2, top, 68)], PAINT)
        sw = min(w * 0.80, 1500.0)
        # Sign mounted 7 u (~1.6 cm) proud of fascia so raised gilt/plastic lettering reads cleanly
        m.poly([(-sw / 2, fascia + 22, 41), (sw / 2, fascia + 22, 41), (sw / 2, top - 22, 72), (-sw / 2, top - 22, 72)],
               'sign', uv=[(0, 0), (1, 0), (1, 1), (0, 1)])

        if fine:
            # Moulded fascia bottom bead, deep profiled cornice, and graceful swan-neck lamps
            facade.moulding(m, -w / 2, w / 2, top, [
                (0, 0), (82, 0), (96, 10), (110, 14), (128, 30), (156, 34),
                (156, 52), (144, 56), (156, 68), (174, 76), (174, 86), (0, h - top)
            ], body)
            m.extrude([(10, fascia - 26), (58, fascia - 18), (62, fascia - 8), (50, fascia + 4),
                       (50, fascia + 16), (36, fascia + 22)], -w / 2, w / 2, PAINT, caps=False)
            m.rect(-w / 2, fascia + 6, w / 2, fascia + 12, 52, 'gilt' if wood else 'alu')
            if wood:
                m.rect(-w / 2, top + 40, w / 2, top + 46, 158, 'gilt')
            lamp_xs = (-w * 0.25, w * 0.25) if wood else (0.0,)
            for lx in lamp_xs:
                _swan_neck_lamp(m, lx, top + 28, 252.0)
        else:
            facade.moulding(m, -w / 2, w / 2, top, [(0, 0), (74, 0), (104, 54), (0, h - top)], body)

        if awning:
            _upgraded_shop_awning(m, a, c, fascia - 6.0, w, fine)
        return m
    return make


def make_upgraded_timber_shop(w=1500.0, h=1408.0):
    """Upgraded Tudor/heritage timber shopfront with painted stall riser, thicker pilasters, swan-neck lamp."""
    def make(fine):
        m = Mesh()
        facade.lining(m, w, h, 34, TRIM)
        fascia = h - 250.0
        a = w / 2 - 96.0
        m.box(-w / 2, 0, -30, -a, fascia, 40, TRIM, 'bd')
        m.box(a, 0, -30, w / 2, fascia, 40, TRIM, 'bd')
        m.box(-a, 0, -30, a, 330, 14, PAINT, 'blr')
        if fine:
            m.extrude([(0, 0), (36, 0), (36, 26), (26, 34), (0, 34)], -a, a, 'granite', caps=False)
        m.extrude([(0, 330), (66, 338), (66, 362), (-30, 374)], -a, a, TRIM, caps=False)
        m.poly([(-a, 360, -20), (a, 360, -20), (a, fascia, -20), (-a, fascia, -20)], 'shop',
               uv=[(x / w + 0.5, y / h) for x, y in ((-a, 360), (a, 360), (a, fascia), (-a, fascia))])
        n = 5 if fine else 3
        for i in range(1, n):
            x = -a + 2 * a * i / n
            if fine:
                facade.stile(m, x, 9, 372, fascia, -20, 8, TRIM)
            else:
                facade.bar(m, x - 9, 372, x + 9, fascia, 4, 24, TRIM, False)
        for y in ((620, 860) if fine else ()):
            m.box(-a, y - 7, -20, a, y + 7, 2, TRIM, 'blr')
        m.box(-w / 2, fascia, -20, w / 2, h, 46, PAINT, 'bu')
        if fine:
            for s in (-1, 1):
                facade.knee(m, s * (w / 2 - 50), h)
            _swan_neck_lamp(m, 0.0, h - 36.0, 210.0)
            for i in range(3):
                x = -a + 2 * a * i / 3
                facade.field(m, x + 22, 44, x + 2 * a / 3 - 22, 304, 14, 16)
            m.extrude([(34, fascia), (78, fascia), (78, fascia + 18), (46, fascia + 32)], -a, a, TRIM, caps=False)
            m.extrude([(46, h - 34), (84, h - 26), (92, h - 10), (46, h)], -a, a, TRIM, caps=False)
        sw = w * 0.72
        m.poly([(-sw / 2, fascia + 42, 52), (sw / 2, fascia + 42, 52), (sw / 2, h - 42, 52), (-sw / 2, h - 42, 52)],
               'sign', uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
        return m
    return make


def strip_bogus_shop_recess_doors(sec, mats):
    """Surgically remove static-chunk 'plate' house-door quads pasted at z=-274 inside non-ROOM shop recesses."""
    facs = np.frombuffer(sec[b'FACD'], FACADE)
    grid = np.frombuffer(sec[b'GRID'], '<u2')
    owner = np.frombuffer(sec[b'CELL'], '<u4')
    rooms = np.frombuffer(sec[b'ROOM'], '<u4').reshape(-1, 21)
    room_facs = set(int(x) for x in rooms[:, 12] if int(x) < len(facs))
    for g in rooms[:, 18]:
        if int(g) < len(owner):
            room_facs.add(int(owner[int(g)]))

    mod_shop_door = facade.NAMES.index('shop_door')
    mod_plate_door = facade.NAMES.index('shop_plate_door')
    plate_mat = mats.index('plate')

    # Collect exact world-space recess planes (origin, along, out, x0, x1, y0, y1) per chunk
    chunk_targets = defaultdict(list)
    for fi, f in enumerate(facs):
        if fi in room_facs:
            continue
        cw, ch = float(f['cell'][0]), float(f['cell'][1])
        if cw <= 1280.0 or ch < 1010.0:
            continue
        g0, cols = int(f['grid']), int(f['cols'])
        ox, oy, oz = map(float, f['o'])
        ax, az = float(f['along'][0]), float(f['along'][1])
        nx, nz = az, -ax
        for k in range(cols):
            m_id = int(grid[g0 + k])
            if m_id not in (mod_shop_door, mod_plate_door):
                continue
            edge = cw * (0.5 - (86.0 if m_id == mod_shop_door else 52.0) / 2048.0)
            xl0 = (k + 0.5) * cw + edge - cw * 374.0 / 2048.0
            xl1 = (k + 0.5) * cw + edge - cw * 16.0 / 2048.0
            xc = 0.5 * (xl0 + xl1)
            px = ox + ax * xc + nx * (-274.0)
            pz = oz + az * xc + nz * (-274.0)
            cx_i = max(0, min(15, int(px / 32768.0)))
            cz_i = max(0, min(15, int(pz / 32768.0)))
            chunk_targets[cx_i * 16 + cz_i].append((ox, oy, oz, ax, az, nx, nz, xl0 - 24.0, xl1 + 24.0, ch * 0.58))

    chunks = np.frombuffer(sec[b'CHNK'], CHNK)
    meshes = np.frombuffer(sec[b'MESH'], MESH)
    verts = np.frombuffer(sec[b'VERT'], VERTEX)
    indx = np.frombuffer(sec[b'INDX'], '<u4')

    chunk_updates = {}  # mesh_idx -> (kept_vert_subset_bytes, new_indx_u32_array)
    removed_tris = 0
    side = 16  # 16x16 chunks of 32768 u
    middle_y = 0.0  # head[5] is middle, read below if needed
    return chunk_targets, plate_mat


def apply_strip_shop_recess_doors(head, sec, mats):
    """Identify and strip static-chunk bogus house-door quads inside shop recesses; return dict of mesh_idx -> (v, t)."""
    chunk_targets, plate_mat = strip_bogus_shop_recess_doors(sec, mats)
    chunks = np.frombuffer(sec[b'CHNK'], CHNK)
    meshes = np.frombuffer(sec[b'MESH'], MESH)
    verts = np.frombuffer(sec[b'VERT'], VERTEX)
    indx = np.frombuffer(sec[b'INDX'], '<u4')
    side = head[1] // head[2]  # 512 // 32 = 16
    chunk_sz = float(head[2]) * 1024.0  # 32768.0
    middle_y = float(head[5])

    replacements = {}
    removed_tris = 0
    for c_idx, targets in chunk_targets.items():
        if c_idx >= len(chunks):
            continue
        mi = int(chunks[c_idx]['mesh'])
        row = meshes[mi]
        base = int(row['base'])
        f0, cnt0 = int(row['first'][0]), int(row['count'][0])
        if cnt0 == 0:
            continue
        tri = indx[f0:f0 + cnt0].reshape(-1, 3)
        # In city_shaders.h, static chunk vertex positions are chunk_origin + aPos * 2.0
        cx_w = (c_idx // side + 0.5) * chunk_sz
        cz_w = (c_idx % side + 0.5) * chunk_sz
        v_last = verts[base + tri[:, 2].astype(np.int64)]
        is_plate = v_last['m'] == plate_mat
        if not is_plate.any():
            continue
        # Decode uv.y: (aUV.y * 16.0 / 65535.0) - 8.0; door leaves have digit 100..107 -> uv.y in [6.0, 7.0)
        uv_y = v_last['uv'][:, 1].astype(np.float32) * (16.0 / 65535.0) - 8.0
        cand_ids = np.flatnonzero(is_plate & (uv_y >= 5.95) & (uv_y < 7.05))
        if len(cand_ids) == 0:
            continue
        # Centroid of candidate triangles in world coordinates
        p0 = verts[base + tri[cand_ids, 0].astype(np.int64)]['p'].astype(np.float64) * 2.0
        p1 = verts[base + tri[cand_ids, 1].astype(np.int64)]['p'].astype(np.float64) * 2.0
        p2 = verts[base + tri[cand_ids, 2].astype(np.int64)]['p'].astype(np.float64) * 2.0
        ctr = (p0 + p1 + p2) / 3.0
        ctr[:, 0] += cx_w
        ctr[:, 1] += middle_y
        ctr[:, 2] += cz_w

        kill = np.zeros(len(cand_ids), dtype=bool)
        for ox, oy, oz, ax, az, nx, nz, xl0, xl1, yh in targets:
            dx = ctr[:, 0] - ox
            dy = ctr[:, 1] - oy
            dz = ctr[:, 2] - oz
            along_p = dx * ax + dz * az
            out_p = dx * nx + dz * nz
            hit = (out_p > -300.0) & (out_p < -248.0) & (along_p >= xl0) & (along_p <= xl1) & (dy >= -10.0) & (dy <= yh)
            kill |= hit

        if not kill.any():
            continue
        keep_mask = np.ones(len(tri), dtype=bool)
        keep_mask[cand_ids[kill]] = False
        removed_tris += int(kill.sum())
        kept_tri = tri[keep_mask].ravel()
        # Compact static chunk mesh (strictly using np.unique on kept indices!)
        used, inv = np.unique(kept_tri, return_inverse=True)
        v_new = verts[base + used.astype(np.int64)].copy()
        t_new = inv.astype(np.uint32)
        replacements[mi] = (v_new, t_new)

    print(f'stripped bogus shop-recess house doors: {removed_tris} tris ({removed_tris // 2} quads) across {len(replacements)} chunks', flush=True)
    return replacements


def diversify_shop_paints(sec):
    """Recolour unlocked shop facades with English high-street colours so adjacent shops are never alike."""
    facs = np.frombuffer(sec[b'FACD'], FACADE).copy()
    grid = np.frombuffer(sec[b'GRID'], '<u2')
    owner = np.frombuffer(sec[b'CELL'], '<u4')
    rooms = np.frombuffer(sec[b'ROOM'], '<u4').reshape(-1, 21)
    room_facs = set(int(x) for x in rooms[:, 12] if int(x) < len(facs))
    for g in rooms[:, 18]:
        if int(g) < len(owner):
            room_facs.add(int(owner[int(g)]))

    shop_mods = {facade.NAMES.index(n) for n in ('timber_shop', 'shop_wood', 'shop_door', 'shop_awning', 'shop_plate', 'shop_plate_door')}
    timber_mod = facade.NAMES.index('timber_shop')

    shop_ids = []
    centers = []
    is_timber = {}
    for fi, f in enumerate(facs):
        g0, cols = int(f['grid']), int(f['cols'])
        row = grid[g0:g0 + cols]
        if any(int(m) in shop_mods for m in row):
            shop_ids.append(fi)
            cw = float(f['cell'][0])
            cx = float(f['o'][0]) + float(f['along'][0]) * (0.5 * cols * cw)
            cz = float(f['o'][2]) + float(f['along'][1]) * (0.5 * cols * cw)
            centers.append((cx, cz))
            is_timber[fi] = all(int(m) == timber_mod or int(m) not in shop_mods for m in row)

    if not shop_ids:
        return
    tree = cKDTree(np.asarray(centers, float))
    chosen = {}
    recoloured = 0
    for idx_pos, fi in enumerate(shop_ids):
        if fi in room_facs:
            continue
        f = facs[fi]
        # Gather colours already assigned to nearby shop facades within 14 m
        nbrs = tree.query_ball_point(centers[idx_pos], 14.0 * M)
        used_idx = {chosen[shop_ids[j]] for j in nbrs if shop_ids[j] in chosen}
        base_i = gl_hash(int(f['seed']) ^ 0x3C71) % len(HIGH_STREET_PALETTE)
        pick = None
        for step in range(len(HIGH_STREET_PALETTE)):
            cand = (base_i + step * 3) % len(HIGH_STREET_PALETTE)
            if is_timber[fi] and cand == 3:  # keep timber_shop dark heritage, not cream
                continue
            if cand not in used_idx:
                pick = cand
                break
        if pick is None:
            pick = base_i
        chosen[fi] = pick
        facs[fi]['paint'] = HIGH_STREET_PALETTE[pick]
        recoloured += 1

    sec[b'FACD'] = facs.tobytes()
    print(f'diversified shopfront paints: {recoloured} unlocked shop facades across {len(HIGH_STREET_PALETTE)} English high-street colours', flush=True)


# ---------------------------------------------------------------------------------------------------- Pillar C: Market Stalls & 11 Trades
def _stall_sandbag(k, x, z, turn_deg, seed):
    """Tied hessian sandbag slumped tightly against a stall pole foot on the setts."""
    r = np.random.default_rng(seed)
    n, rows = (14, 6) if k.fine else (6, 3)
    th, u = np.meshgrid(np.linspace(0, math.tau, n + 1), np.linspace(0, 1, rows), indexing='ij')
    # Pillow-like slumped cylinder lying flat along local x, pinched at tied ends
    rx = np.interp(u, (0.0, 0.12, 0.5, 0.88, 1.0), (0.02, 0.12, 0.175, 0.12, 0.025))
    ry = np.interp(u, (0.0, 0.15, 0.5, 0.85, 1.0), (0.02, 0.055, 0.068, 0.052, 0.018))
    rz = np.interp(u, (0.0, 0.15, 0.5, 0.85, 1.0), (0.02, 0.095, 0.115, 0.092, 0.022))
    lump = (0.008 * np.sin(th * 3 + r.random() * 6) + 0.005 * np.cos(u * 14 + th * 2)) if k.fine else 0.0
    lx = (u - 0.5) * 0.36
    ly = np.maximum(0.0, (ry + lump) * (0.55 + 0.50 * np.sin(th)))
    lz = (rz + lump) * np.cos(th)
    with k.at(x, 0.0, z, turn=turn_deg):
        k.sheet(np.stack([lx, ly, lz], -1), ('cloth', rgb(156, 136, 100)), around=True)
        if k.fine:
            # Rope tie around pinched neck
            k.tube([(-0.155, 0.036 + 0.028 * math.cos(a), 0.028 * math.sin(a)) for a in np.linspace(0, math.tau, 8)],
                   0.005, ('cloth', rgb(92, 76, 54)), 4, closed=True)


def _stall_iron_weight(k, x, z, turn_deg):
    """Heavy slotted cast-iron gazebo/market leg weight sitting around the pole foot."""
    iron = ('metal', rgb(44, 46, 50))
    with k.at(x, 0.0, z, turn=turn_deg):
        k.lathe([(0.125, 0.0), (0.125, 0.045), (0.112, 0.056), (0.030, 0.056), (0.030, 0.0)],
                12 if k.fine else 6, iron, cap=False)
        if k.fine:
            k.lathe([(0.115, 0.056), (0.115, 0.098), (0.102, 0.106), (0.030, 0.106), (0.030, 0.056)],
                    12, ('metal', rgb(54, 56, 62)), cap=False)


def _upgraded_stall_frame(k):
    """Steel poles with bolted corner clamps, gusset braces, planked boards, and sandbags/weights at all 4 feet."""
    b = 0.021
    clamp_m = ('metal', rgb(72, 76, 82))
    bolt_m = ('chrome', rgb(186, 190, 194))
    for x in (-1.29, 1.29):
        for z, h in ((-0.78, 2.55), (0.76, 2.27)):
            k.box(x - b, -0.18, z - b, x + b, h, z + b, market.STEEL, 'd')
            if k.fine:
                # Bolted steel corner sleeve clamps at top & counter rail heights
                for cy in (h - 0.06, 0.71):
                    k.box(x - 0.034, cy - 0.038, z - 0.034, x + 0.034, cy + 0.038, z + 0.034, clamp_m)
                    k.box(x + (0.032 if x > 0 else -0.044), cy - 0.012, z - 0.012,
                          x + (0.044 if x > 0 else -0.032), cy + 0.012, z + 0.012, bolt_m)
        k.bars([(x, 2.53, -0.78), (x, 0.72, -0.78)], [(x, 2.25, 0.78), (x, 0.72, 0.78)], 0.034, market.STEEL)
        if k.fine:
            # Diagonal corner wind-brace struts
            k.bars([(x, 2.15, -0.76), (x, 1.92, 0.74)], [(x, 2.48, -0.44), (x, 2.25, 0.42)], 0.022, clamp_m)
    # Cross rails + central rafter pole supporting canvas sag bays
    k.bars([(-1.32, 2.53, -0.78), (-1.32, 2.25, 0.76), (-1.29, 0.70, -0.76), (-1.29, 0.70, 0.76),
            (-1.29, 0.10, -0.78), (0.0, 2.53, -0.78)],
           [(1.32, 2.53, -0.78), (1.32, 2.25, 0.76), (1.29, 0.70, -0.76), (1.29, 0.70, 0.76),
            (1.29, 0.10, -0.78), (0.0, 2.25, 0.76)], 0.034, market.STEEL)
    if k.fine:
        # Center rafter T-clamps
        k.box(-0.035, 2.49, -0.815, 0.035, 2.565, -0.745, clamp_m)
        k.box(-0.035, 2.21, 0.725, 0.035, 2.285, 0.795, clamp_m)
    # Planked stall counter boards
    n = 7 if k.fine else 1
    w, gap = (market.FRONT - market.BACK) / n, 0.004 if k.fine else 0.0
    for i in range(n):
        k.box(-market.SIDE, market.TOP - 0.055, market.BACK + w * i + gap,
              market.SIDE, market.TOP, market.BACK + w * (i + 1) - gap, 'planks', bevel=0.006)
    # Sandbags & heavy cast-iron leg weights grounded at all 4 pole feet!
    _stall_sandbag(k, -1.24, 0.76, 18.0, 11)
    _stall_iron_weight(k, 1.29, 0.76, 0.0)
    _stall_sandbag(k, 1.24, 0.72, -162.0, 12)
    _stall_iron_weight(k, -1.29, -0.78, 0.0)
    _stall_sandbag(k, 1.23, -0.78, 12.0, 13)


def _upgraded_stall_canvas(k):
    """Heavy canvas sagging 4.5-5.5 cm between bars, creases, irregular scalloped edge, spring clamps, bulbs."""
    nx, nt = (24, 12) if k.fine else (2, 2)
    s, t = np.meshgrid(np.linspace(0, 1, nx + 1), np.linspace(0, 1, nt + 1), indexing='ij')
    if k.fine:
        # Genuine 5.2 cm catenary sag in the two bays between rafters (s=0, 0.5, 1.0) + diagonal tension creases
        bay_sag = np.abs(np.sin(s * math.tau)) ** 0.85
        sag = (0.052 * bay_sag + 0.012 * np.sin(s * math.pi)) * np.sin(t * math.pi)
        crease = (0.009 * np.sin(s * 19.0 + t * 11.0 + 0.7) + 0.006 * np.cos(s * 13.0 - t * 15.0)) * np.sin(t * math.pi)
    else:
        sag = crease = 0.0 * s
    g = np.stack([-1.52 + 3.04 * s, 2.60 - 0.39 * t - sag - crease, -0.97 + 2.17 * t], -1)
    uv = np.stack([2.6 * s, 1.0 - t], -1)
    k.sheet(g, 'fabric', flip=True, uv=uv)
    k.sheet(g - (0, 0.006, 0), 'fabric', uv=uv, ao=0.62)

    # Irregular non-uniform scalloped front valance (NEVER equal sine teeth!)
    if k.fine:
        nv = 56
        u_lin = np.linspace(0.0, 1.0, nv + 1)
        x = -1.52 + 3.04 * u_lin
        # Non-uniform warped scallop phase + varied lobe depth
        phase = u_lin * 10.7 + 0.34 * np.sin(u_lin * 11.3 + 0.9) + 0.16 * np.cos(u_lin * 21.7)
        lobe = np.abs(np.sin(phase * math.pi)) ** 0.70
        drop_d = 0.165 + 0.036 * np.sin(u_lin * 8.1 + 0.4) + 0.022 * np.cos(u_lin * 17.3)
        low = 2.21 - drop_d * (0.72 + 0.28 * lobe)
        zw = 1.208 + 0.016 * np.sin(u_lin * 16.5 + 0.8) + 0.009 * np.cos(u_lin * 29.0)
        f = np.stack([np.stack([x, low, zw], -1), np.stack([x, np.full_like(x, 2.21), np.full_like(x, 1.20)], -1)], 1)
        u = u_lin * 2.6
        k.sheet(f, 'fabric', uv=np.stack([np.stack([u, np.zeros_like(x)], -1), np.stack([u, np.full_like(x, 0.12)], -1)], 1), two=True)
        # Side eaves valances hanging 15 cm down left & right edges with folds
        for sx in (-1.52, 1.52):
            tz = np.linspace(0.0, 1.0, 12)
            zy = -0.97 + 2.17 * tz
            top_y = 2.60 - 0.39 * tz
            bot_y = top_y - (0.145 + 0.022 * np.sin(tz * 11.0 + sx))
            xw = sx + (0.012 * np.sin(tz * 15.0 + sx)) * (1 if sx > 0 else -1)
            sf = np.stack([np.stack([xw, bot_y, zy], -1), np.stack([np.full_like(tz, sx), top_y, zy], -1)], 1)
            suv = np.stack([np.stack([tz * 1.4, np.zeros_like(tz)], -1), np.stack([tz * 1.4, np.full_like(tz, 0.10)], -1)], 1)
            k.sheet(sf, 'fabric', uv=suv, two=True)
        # 6 steel spring tarp clamps gripping canvas onto front & rear rails
        clamp_c = ('metal', rgb(62, 66, 72))
        for cx in (-1.26, 0.0, 1.26):
            k.box(cx - 0.024, 2.22, 0.72, cx + 0.024, 2.29, 0.80, clamp_c)
            k.box(cx - 0.024, 2.50, -0.82, cx + 0.024, 2.58, -0.74, clamp_c)
    else:
        x = np.array([-1.52, 1.52])
        f = np.stack([np.stack([x, np.array([2.02, 2.02]), np.array([1.21, 1.21])], -1),
                      np.stack([x, np.array([2.21, 2.21]), np.array([1.20, 1.20])], -1)], 1)
        u = np.array([0.0, 2.6])
        k.sheet(f, 'fabric', uv=np.stack([np.stack([u, np.zeros(2)], -1), np.stack([u, np.full(2, 0.1)], -1)], 1), two=True)

    # Back wind-sheet with fuller irregular folds
    market.folds(k, -1.36, 1.36, 1.66, 2.56, -0.90, 'fabric', uv=(0.0, 0.0, 2.4, 0.5), two=True, deep=0.028)
    if k.fine:
        x = np.linspace(-1.29, 1.29, 9)
        k.line(np.stack([x, 2.20 - 0.05 * np.sin((x + 1.29) / 2.58 * math.pi * 4) ** 2, x * 0 + 0.70], 1), 0.008, market.BLACK)
    for x in (-0.97, -0.32, 0.32, 0.97):
        k.lathe([(0, 2.075), (0.030, 2.09), (0.034, 2.12), (0.012, 2.17)], 8 if k.fine else 4, 'lamp', (x, 0, 0.70), cap=False)


def _pleated_skirt_to_setts(k, m, seed=1, uv=None, part_right=False):
    """Heavy stall cloth hanging with deep non-uniform vertical folds all the way down to the setts
    (ragged/natural hem at y = 0.03..0.06 m), plus wrapped side returns and stacked crates & bags
    visible tucked beneath the hem and at the open corners!
    """
    y0, y1 = 0.032, market.TOP + 0.012
    z = market.FRONT + 0.032
    x_l = -market.SIDE - 0.012
    x_r = market.SIDE + 0.012

    def _drape_strip(xa, xb, zf, sd, uv_box=None):
        n = max(6, int((xb - xa) / 0.042)) if k.fine else 2
        xs = np.linspace(xa, xb, n + 1)
        u = np.linspace(0.0, 1.0, n + 1)
        r = np.random.default_rng(sd)
        p1, p2, p3 = r.random(3) * math.tau
        if k.fine:
            # Multi-harmonic irregular cloth pleats (3.5..5.6 cm deep at bottom, shallower near table edge)
            w = (0.030 * np.sin(u * 13.7 + p1) + 0.020 * np.sin(u * 29.3 + p2) + 0.012 * np.cos(u * 47.1 + p3))
            # Natural uneven hem clearance (2.5..6.5 cm) so crates & sacks underneath peep through naturally
            hem_var = 0.018 * np.sin(u * 9.4 + p2) + 0.012 * np.cos(u * 21.0 + p1)
            rows = 5
            ys_f = np.linspace(0.0, 1.0, rows)
            grid = np.zeros((n + 1, rows, 3), float)
            for ri, yf in enumerate(ys_f):
                flare = (1.0 - yf) ** 1.20
                grid[:, ri, 0] = xs
                grid[:, ri, 1] = (y0 + hem_var) * (1.0 - yf) + y1 * yf
                grid[:, ri, 2] = zf + w * (0.22 + 0.78 * flare) + 0.016 * flare
            if uv_box is not None:
                uu = np.linspace(uv_box[0], uv_box[2], n + 1)
                vv = np.linspace(uv_box[1], uv_box[3], rows)
                uv_g = np.stack(np.meshgrid(uu, vv, indexing='ij'), -1)
            else:
                uv_g = None
            k.sheet(grid, m, uv=uv_g, two=True)
        else:
            grid = np.stack([np.stack([xs, np.full_like(xs, y0), np.full_like(xs, zf)], -1),
                             np.stack([xs, np.full_like(xs, y1), np.full_like(xs, zf)], -1)], 1)
            uv_g = None
            if uv_box is not None:
                uu = np.linspace(uv_box[0], uv_box[2], n + 1)
                uv_g = np.stack([np.stack([uu, np.full_like(uu, uv_box[1])], -1),
                                 np.stack([uu, np.full_like(uu, uv_box[3])], -1)], 1)
            k.sheet(grid, m, uv=uv_g, two=True)

    _drape_strip(x_l, x_r, z, seed * 17 + 3, uv)
    if k.fine:
        # Side skirt returns wrapping partway along left & right sides (leaving rear/corner crates visible!)
        for sx in (x_l, x_r):
            nz = 7
            zs = np.linspace(-0.32, z, nz + 1)
            uz = np.linspace(0.0, 1.0, nz + 1)
            sw = 0.024 * np.sin(uz * 11.4 + seed) + 0.013 * np.cos(uz * 23.0 + sx)
            rows = 4
            yf = np.linspace(0.0, 1.0, rows)
            sg = np.zeros((nz + 1, rows, 3), float)
            for ri, rv in enumerate(yf):
                sg[:, ri, 0] = sx + (1 if sx > 0 else -1) * sw * (0.25 + 0.75 * (1.0 - rv))
                sg[:, ri, 1] = y0 + (y1 - y0) * rv
                sg[:, ri, 2] = zs
            suv = None
            if uv is not None:
                uu = np.linspace(uv[0], uv[2], nz + 1)
                vv = np.linspace(uv[1], uv[3], rows)
                suv = np.stack(np.meshgrid(uu, vv, indexing='ij'), -1)
            k.sheet(sg, m, flip=(sx < 0), uv=suv, two=True)

        # Stacked wooden & plastic crates + crumpled sacks tucked under the stall & protruding neatly at the side ends
        r = Random(seed * 31 + 7)
        for cx, cz, nstack, mat_c in (
            (1.12, -0.45, 2, 'planks'),
            (0.45, 0.36, 2, ('gloss', rgb(38, 92, 58))),
            (-1.08, -0.42, 2, ('gloss', rgb(42, 78, 128))),
        ):
            for st in range(nstack):
                with k.at(cx + r.uniform(-0.02, 0.02), 0.23 * st, cz + r.uniform(-0.03, 0.03), turn=r.uniform(-11, 11)):
                    k.boxes([
                        (-0.22, 0, -0.16, -0.20, 0.22, 0.16), (0.20, 0, -0.16, 0.22, 0.22, 0.16),
                        (-0.20, 0, -0.16, 0.20, 0.018, 0.16),
                        (-0.22, 0.02, -0.17, 0.22, 0.09, -0.155), (-0.22, 0.13, -0.17, 0.22, 0.21, -0.155),
                        (-0.22, 0.02, 0.155, 0.22, 0.09, 0.17), (-0.22, 0.13, 0.155, 0.22, 0.21, 0.17),
                    ], mat_c, 'd')
        # Stuffed burlap / carrier bags tucked beside the side legs under the stall
        for bx, bz, bc in ((1.14, 0.28, rgb(172, 138, 92)), (-1.12, 0.22, rgb(198, 192, 178))):
            k.lathe([(0.09, 0.0), (0.13, 0.08), (0.12, 0.19), (0.06, 0.27), (0.08, 0.31), (0.0, 0.32)],
                    8, ('cloth', bc), (bx, 0.0, bz))


def _front_bags_and_till(k, seed, scales_on_front=False):
    """Compact strung bunch of brown kraft paper bags on an S-hook tucked along the front pole,
    plus a neat counter stack of paper bags, brass-latched cash till box, and scales.
    """
    if k.fine:
        # Neat S-hook & small drooping sheaf of 5 kraft-brown paper bags tucked INSIDE the front-left pole (not sticking out!)
        px, pz = -1.25, 0.74
        k.tube([(px - 0.04, 1.56, pz + 0.02), (px, 1.56, pz), (px + 0.03, 1.51, pz - 0.02)], 0.005, market.STEEL, 4)
        kraft_cols = (('cloth', rgb(176, 132, 78)), ('cloth', rgb(164, 122, 72)), ('cloth', rgb(186, 144, 88)))
        # Drooping curved paper-bag sheaf hanging naturally downward along the pole's inner face
        s_u, s_v = np.meshgrid(np.linspace(-0.058, 0.058, 4), np.linspace(0.0, 1.0, 5), indexing='ij')
        for bi in range(4):
            bow = 0.012 * np.sin(s_v * math.pi) + 0.004 * bi
            bx = px + 0.045 + 0.004 * bi + bow * 0.6
            by = 1.51 - 0.19 * s_v
            bz = pz - 0.02 + s_u + 0.003 * bi
            k.sheet(np.stack([bx, by, bz], -1), kraft_cols[bi % 3], two=True)
        # Small flat pile of paper bags tucked neatly on the rear-right corner beside the till
        with k.at(0.74, market.TOP + 0.006, -0.46, turn=8):
            for bi in range(4):
                k.box(-0.085, 0.004 * bi, -0.115, 0.085, 0.004 * bi + 0.0035, 0.115, kraft_cols[bi % 3], 'd')
        # Classic dark-green enamel metal cash tin box with brass latch & chrome handle on keeper's corner
        with k.at(1.02, market.TOP + 0.006, -0.44, turn=-18):
            k.box(-0.135, 0.0, -0.095, 0.135, 0.092, 0.095, ('gloss', rgb(32, 62, 46)), 'd', bevel=0.008)
            k.box(-0.139, 0.086, -0.099, 0.139, 0.110, 0.099, ('gloss', rgb(24, 48, 36)), 'd', bevel=0.006)
            k.box(-0.020, 0.060, 0.095, 0.020, 0.090, 0.107, ('gilt', rgb(198, 162, 66)))
            k.tube([(-0.042, 0.110, 0.0), (-0.042, 0.132, 0.0), (0.042, 0.132, 0.0), (0.042, 0.110, 0.0)],
                   0.005, 'chrome', 5)
    if scales_on_front:
        market.scales(k, 1.02, 0.36, y=market.TOP + 0.02, turn=-22)


def _upgraded_produce_tray(k, x, y, z, kind, seed, w=0.49, d=0.42, stock=1.0, tilt=20.0):
    """Wooden/plastic produce crate tipped 20 deg toward buyer, densely filled with individual 3D produce
    of varied size, rotation, and colour (NOT a flat photo carpet!), with authentic sold gaps.
    """
    r = Random(seed)
    m = r.choice(('planks', 'planks', ('gloss', rgb(38, 82, 132)), ('gloss', rgb(34, 96, 60))))
    with k.at(x, y, z, tilt=tilt, turn=r.uniform(-2.2, 2.2)):
        t, h = 0.013, 0.105
        if k.fine:
            k.boxes([
                (-w / 2, 0, d / 2 - t, w / 2, h * 0.78, d / 2),
                (-w / 2, 0, -d / 2, w / 2, h, -d / 2 + t),
                (-w / 2, 0, -d / 2, -w / 2 + t, h * 0.90, d / 2),
                (w / 2 - t, 0, -d / 2, w / 2, h * 0.90, d / 2),
                (-w / 2 + t, 0, -d / 2 + t, w / 2 - t, 0.012, d / 2 - t),
            ], m, 'd')
        else:
            k.box(-w / 2, 0, -d / 2, w / 2, h * 0.80, d / 2, m, 'dbu')

        if stock < 0.25:
            # Empty sold-out crate showing dark slatted bottom & a stray lining paper!
            if k.fine:
                k.box(-w / 2 + 0.03, 0.013, -d / 2 + 0.03, w / 2 - 0.04, 0.018, d / 2 - 0.05, ('cloth', rgb(172, 158, 128)), 'd')
            return

        # Subtle dark lining / deep photo underbed so zero floor gaps peep between 3D fruit/veg
        y_bed = h * (0.48 if stock > 0.7 else 0.24)
        if kind in market.PHOTO_KIND:
            market_paint.relief_bed(k, -w / 2 + t, -d / 2 + t, w / 2 - t, d / 2 - t, y_bed,
                                    market.PHOTO_KIND[kind], ox=(seed * 0.37) % 1.0, oy=(seed * 0.61) % 1.0,
                                    bulge=0.014 * stock, relief=0.008, nx=3 if k.fine else 1, nz=2 if k.fine else 1, ao=0.72)
        if not k.fine:
            return

        # Natural sold scoop corner (even at morning stock some crates have a small sold corner)
        has_gap = (stock < 0.85) or (r.random() < 0.22)
        gap_cx = r.choice((-0.11, 0.11))
        gap_cz = 0.09
        gap_r = 0.16 if stock < 0.85 else 0.11

        def in_gap(px, pz):
            return has_gap and math.hypot(px - gap_cx, pz - gap_cz) < gap_r

        # Individual 3D produce pieces by kind (varied size, turn, tilt, colour!)
        if kind == 'carrot':
            # Messy fanned bundles of individual tapered 3D orange carrots + green leafy tops
            cols = [('gloss', rgb(222, 92, 22)), ('gloss', rgb(236, 108, 28)), ('gloss', rgb(198, 76, 18))]
            for idx in range(22 if stock > 0.7 else 12):
                px = r.uniform(-w * 0.37, w * 0.37)
                pz = r.uniform(-d * 0.22, d * 0.24)
                if in_gap(px, pz):
                    continue
                py = y_bed + 0.018 + 0.026 * (idx % 3) * 0.5
                with k.at(px, py, pz, turn=r.uniform(-22, 22), tilt=r.uniform(-10, 12)):
                    l_c = r.uniform(0.14, 0.19)
                    r_c = r.uniform(0.013, 0.019)
                    k.tube([(0, 0, -l_c * 0.5), (0, 0, 0.0), (0, 0, l_c * 0.5)], [r_c, r_c * 0.72, 0.004], cols[idx % 3], 6)
        elif kind == 'cucumber':
            cols = [('gloss', rgb(34, 86, 36)), ('gloss', rgb(44, 102, 42)), ('gloss', rgb(28, 72, 32))]
            for idx in range(13 if stock > 0.7 else 7):
                px = r.uniform(-w * 0.36, w * 0.36)
                pz = r.uniform(-d * 0.18, d * 0.18)
                if in_gap(px, pz):
                    continue
                py = y_bed + 0.022 + 0.028 * (idx // 7)
                with k.at(px, py, pz, turn=r.uniform(-14, 14), roll=r.uniform(-8, 8)):
                    k.tube([(0, 0, -0.12), (0.008, 0.006, 0.0), (0, 0, 0.12)], [0.016, 0.022, 0.015], cols[idx % 3], 6)
        elif kind == 'banana':
            cols = [('gloss', rgb(228, 192, 44)), ('gloss', rgb(214, 178, 38)), ('gloss', rgb(206, 186, 62))]
            for b_i in range(4 if stock > 0.7 else 2):
                bx = (-0.12 if b_i % 2 == 0 else 0.11) + r.uniform(-0.02, 0.02)
                bz = (-0.07 if b_i < 2 else 0.07) + r.uniform(-0.02, 0.02)
                if in_gap(bx, bz):
                    continue
                with k.at(bx, y_bed + 0.028, bz, turn=r.uniform(-35, 35)):
                    for fi in range(5):
                        ox = (fi - 2) * 0.028
                        k.tube([(ox, 0.0, -0.07), (ox, 0.032, 0.0), (ox, 0.010, 0.085)], [0.010, 0.016, 0.009], cols[(b_i + fi) % 3], 5)
        elif kind == 'pepper':
            cols = [('gloss', rgb(198, 28, 24)), ('gloss', rgb(226, 176, 22)), ('gloss', rgb(44, 118, 38)), ('gloss', rgb(218, 86, 20))]
            for idx in range(18 if stock > 0.7 else 10):
                px = r.uniform(-w * 0.36, w * 0.36)
                pz = r.uniform(-d * 0.32, d * 0.32)
                if in_gap(px, pz):
                    continue
                py = y_bed + 0.030 + 0.032 * (idx // 10)
                sz = r.uniform(0.030, 0.040)
                with k.at(px, py, pz, turn=r.uniform(0, 360), tilt=r.uniform(-18, 18)):
                    k.box(-sz, -sz * 0.9, -sz, sz, sz * 1.1, sz, cols[idx % 4], bevel=sz * 0.42)
        elif kind == 'leek':
            for idx in range(12 if stock > 0.7 else 6):
                px = -w * 0.38 + (idx / 11.0) * w * 0.76 + r.uniform(-0.01, 0.01)
                if in_gap(px, 0.05):
                    continue
                py = y_bed + 0.020 + 0.022 * (idx % 2)
                with k.at(px, py, r.uniform(-0.03, 0.03), turn=r.uniform(-8, 8)):
                    k.tube([(0, 0, 0.14), (0, 0, -0.02)], [0.016, 0.014], ('gloss', rgb(228, 230, 198)), 6)
                    k.tube([(0, 0, -0.02), (0, 0.012, -0.15)], [0.015, 0.022], ('cloth', rgb(58, 102, 48)), 5)
        elif kind == 'pear':
            cols = [('gloss', rgb(146, 168, 52)), ('gloss', rgb(172, 166, 48)), ('gloss', rgb(132, 148, 46))]
            for idx in range(20 if stock > 0.7 else 11):
                px = r.uniform(-w * 0.36, w * 0.36)
                pz = r.uniform(-d * 0.32, d * 0.32)
                if in_gap(px, pz):
                    continue
                py = y_bed + 0.018 + 0.028 * (idx // 11)
                sc = r.uniform(0.86, 1.14)
                with k.at(px, py, pz, turn=r.uniform(0, 360), tilt=r.uniform(-24, 24), scale=sc):
                    k.lathe([(0, 0), (0.026, 0.012), (0.033, 0.032), (0.024, 0.058), (0.016, 0.076), (0.008, 0.088), (0, 0.090)],
                            7, cols[idx % 3], cap=False)
        else:
            # Dense mounded individual 3D apples, russets, oranges, lemons, tomatoes, potatoes, onions,
            # plums, strawberries, mushrooms, cabbages, cauliflowers, lettuces, melons!
            a, longer, tall = market.SIZE.get(kind, (0.038, 1.0, 0.92))
            skin_name = kind if kind in market_paint.SKINS else 'apple'
            cell = market_paint.uv('skins', market_paint.SKINS.index(skin_name), 4)
            pts = []
            if a > 0.068:
                # 6-7 large individual cabbages / cauliflowers / lettuces / melons with ruffled outer leaves
                coords = [(-0.14, -0.09), (0.0, -0.10), (0.14, -0.09), (-0.13, 0.09), (0.01, 0.10), (0.14, 0.08), (-0.02, 0.01)]
                leaf_c = ('cloth', rgb(64, 96, 48)) if kind == 'cabbage' else \
                         ('cloth', rgb(82, 116, 54)) if kind == 'lettuce' else \
                         ('cloth', rgb(72, 104, 52))
                for ci, (gx, gz) in enumerate(coords[: (7 if stock > 0.7 else 4)]):
                    px, pz = gx + r.uniform(-0.02, 0.02), gz + r.uniform(-0.02, 0.02)
                    if in_gap(px, pz):
                        continue
                    sc = r.uniform(0.84, 1.12)
                    ang = r.random() * math.tau
                    layer_y = y_bed + a * (0.42 if ci < 6 else 0.98)
                    pts.append((px, layer_y, pz, sc, ang))
                    if kind in ('cabbage', 'lettuce', 'cauliflower'):
                        # 5 cupped outer rosette leaves cradling the head so silhouette is leafy, not a ball!
                        rad = a * sc * 0.96
                        for li in range(5):
                            la = ang + li * math.tau / 5.0 + r.uniform(-0.2, 0.2)
                            ca, sa = math.cos(la), math.sin(la)
                            tx, tz = -sa, ca
                            p0 = (px + ca * rad * 0.45, layer_y - a * 0.25, pz + sa * rad * 0.45)
                            p1 = (px + ca * rad * 1.12 + tx * rad * 0.48, layer_y + a * 0.22, pz + sa * rad * 1.12 + tz * rad * 0.48)
                            p2 = (px + ca * rad * 1.24, layer_y + a * 0.48, pz + sa * rad * 1.24)
                            p3 = (px + ca * rad * 1.12 - tx * rad * 0.48, layer_y + a * 0.22, pz + sa * rad * 1.12 - tz * rad * 0.48)
                            k.quads([[p0, p1, p2, p3]], leaf_c, two=True)
                market.domes(k, pts, (a * longer, a * tall, a), cell, 9, 4)
            else:
                # 24-30 individual 3D pieces piled in 2 natural mounded layers with varied size & turn!
                nx_g = max(3, int((w - 2 * t) / (a * 1.95)))
                nz_g = max(3, int((d - 2 * t) / (a * 1.95)))
                # Layer 1 (base)
                for ix in range(nx_g):
                    for iz in range(nz_g):
                        px = -w * 0.40 + (ix + 0.5) / nx_g * w * 0.80 + r.uniform(-a * 0.25, a * 0.25)
                        pz = -d * 0.39 + (iz + 0.5) / nz_g * d * 0.78 + r.uniform(-a * 0.25, a * 0.25)
                        if in_gap(px, pz):
                            continue
                        sc = r.uniform(0.82, 1.18)
                        pts.append((px, y_bed + a * tall * 0.55, pz, sc, r.random() * math.tau))
                # Layer 2 (mounded top pyramid crest)
                if stock > 0.65:
                    for ix in range(max(2, nx_g - 1)):
                        for iz in range(max(2, nz_g - 1)):
                            if r.random() < 0.24:
                                continue
                            px = -w * 0.30 + (ix + 0.5) / max(1, nx_g - 1) * w * 0.60 + r.uniform(-a * 0.22, a * 0.22)
                            pz = -d * 0.28 + (iz + 0.5) / max(1, nz_g - 1) * d * 0.56 + r.uniform(-a * 0.22, a * 0.22)
                            if in_gap(px, pz):
                                continue
                            sc = r.uniform(0.84, 1.16)
                            pts.append((px, y_bed + a * tall * 1.38 + r.uniform(-0.006, 0.008), pz, sc, r.random() * math.tau))
                market.domes(k, pts, (a * longer, a * tall, a), cell, 7, 3)


def _upgraded_shelf(k, m=None, tiers=3, step=0.165, deep=0.45, tilt=20.0, seed=1):
    """Stepped stall shelves tilted 20 deg toward the buyer + weathered pleated canvas cloth to setts."""
    if m is None:
        m = ('cloth', rgb(42, 82, 50))  # weathered waxed canvas green so deep cloth folds read clearly
    for i in range(tiers):
        with k.at(0, market.TOP + 0.02 + step * i, 0.62 - deep * i, tilt=tilt):
            k.box(-market.SIDE + 0.03, -0.012, -0.215, market.SIDE - 0.03, 0.008, 0.235, m, 'd')
    for i in range(1, tiers):
        k.box(-market.SIDE + 0.05, market.TOP, 0.62 - deep * i - 0.2,
              market.SIDE - 0.05, market.TOP + step * i - 0.04, 0.62 - deep * i + 0.19, m, 'db')
    _pleated_skirt_to_setts(k, m, seed=seed, part_right=False)


def _upgraded_fruit(k, stock=1.0, winter=False):
    _upgraded_shelf(k, seed=1 if not winter else 2)
    if winter:
        rows = [['orange', 'apple', 'pear', 'russet', 'lemon'],
                ['russet', 'orange', 'apple', 'plum', 'banana'],
                ['apple', 'pear', 'russet', 'orange', 'plum']]
    else:
        rows = [['strawberry', 'apple', 'pear', 'plum', 'orange'],
                ['tomato', 'lemon', 'russet', 'banana', 'apple'],
                ['russet', 'melon', 'orange', 'pear', 'plum']]
    r = Random(5 if winter else 4)
    for i, row in enumerate(rows):
        y, z = market.TOP + 0.035 + 0.165 * i, 0.62 - 0.45 * i
        for j, kind in enumerate(row):
            x = -1.08 + 0.54 * j
            # Realistic sold gap even at morning stock (one slightly lower tray), bigger gaps in _late
            full = (0.72 if (i == 0 and j == 3) else 1.0) if stock >= 1.0 else r.choice((0.0, 0.45, 0.55, 1.0))
            _upgraded_produce_tray(k, x, y, z, kind, (5 if winter else 4) * 100 + i * 10 + j, stock=full, tilt=20.0)
            if (i + j) % 2 == 0 and full > 0.25:
                market.card(k, x + r.uniform(-0.09, 0.09), y + 0.12, z + 0.17, (i * 5 + j + 4) % 8)
    for i, x in enumerate((-0.90, -0.35, 0.30, 0.95) if stock >= 1 else (-0.35, 0.95)):
        market.bananas(k, x, 1.95, 0.84, i)
    market.scales(k, 0.0, -0.58)
    _front_bags_and_till(k, 1, scales_on_front=False)
    market.behind(k, 1)


def _upgraded_sack(k, x, z, kind, seed):
    """Rolled-down hessian sack on the setts overflowing with real individual 3D potatoes or carrots."""
    market.sack(k, x, z, kind, seed)
    if not k.fine:
        return
    r = Random(seed * 97 + 13)
    if kind == 'potato':
        cell = market_paint.uv('skins', market_paint.SKINS.index('potato'), 4)
        pts = [(x + r.uniform(-0.10, 0.10), 0.375 + r.uniform(0.0, 0.045), z + r.uniform(-0.09, 0.09),
                r.uniform(0.85, 1.18), r.random() * math.tau) for _ in range(14)]
        market.domes(k, pts, (0.044, 0.028, 0.034), cell, 7, 3)
    else:
        for i in range(12):
            with k.at(x + r.uniform(-0.09, 0.09), 0.37 + r.uniform(0.0, 0.03), z + r.uniform(-0.08, 0.08),
                      turn=r.uniform(0, 360), tilt=r.uniform(-25, 25)):
                k.tube([(0, 0, -0.07), (0, 0, 0.07)], [0.017, 0.005], ('gloss', rgb(228, 98, 24)), 6)


def _upgraded_veg(k, stock=1.0):
    _upgraded_shelf(k, seed=3)
    rows = [['potato', 'carrot', 'tomato', 'pepper', 'onion'],
            ['mushroom', 'cabbage', 'cauliflower', 'cucumber', 'lettuce'],
            ['cauliflower', 'leek', 'pepper', 'onion', 'cabbage']]
    r = Random(7)
    for i, row in enumerate(rows):
        y, z = market.TOP + 0.035 + 0.165 * i, 0.62 - 0.45 * i
        for j, kind in enumerate(row):
            x = -1.08 + 0.54 * j
            full = (0.68 if (i == 0 and j == 2) else 1.0) if stock >= 1.0 else r.choice((0.0, 0.45, 0.55, 1.0))
            _upgraded_produce_tray(k, x, y, z, kind, 700 + i * 10 + j, stock=full, tilt=20.0)
            if (i + j) % 2 == 0 and full > 0.25:
                market.card(k, x + r.uniform(-0.09, 0.09), y + 0.12, z + 0.17, (i * 5 + j + 7) % 8)
    market.leeks(k, -0.82, market.TOP + 0.52, -0.36, 10, 3)
    for i, x in enumerate((-1.13, -0.72, 1.10)):
        _upgraded_sack(k, x, 1.10 + 0.04 * i, 'potato' if i != 1 else 'carrot', i)
    market.scales(k, 0.10, -0.58)
    _front_bags_and_till(k, 2, scales_on_front=False)
    market.behind(k, 2)


def _sculpted_fish(k, x, y, z, length, width, thick, turn_deg, back_mat, flank_mat, eye_mat=('gloss', rgb(16, 18, 22))):
    """Realistic flattened-oval 3D whole fish lying on its side on crushed ice:
    wide horizontal profile, sleek curved dorsal spine, wet chrome-silver flank, dark glossy eye, and V-forked tail!
    """
    if not k.fine:
        return
    with k.at(x, y, z, turn=turn_deg):
        # Build flattened oval upper fish hull (nx=8 lengthwise stations x nt=7 cross-section ribs)
        us = np.array([0.0, 0.10, 0.24, 0.42, 0.60, 0.78, 0.90, 1.0])
        ws = np.array([0.08, 0.34, 0.50, 0.52, 0.44, 0.26, 0.13, 0.06]) * width
        hs = np.array([0.14, 0.48, 0.84, 1.00, 0.82, 0.46, 0.22, 0.10]) * thick
        th = np.linspace(0.0, math.pi, 7)
        # Slight natural body curve along z
        spine_z = 0.009 * np.sin(us * math.pi)
        # Upper silver flank (full convex dome)
        g = np.zeros((len(us), len(th), 3), float)
        for iu, u in enumerate(us):
            lx = (u - 0.48) * length
            for it, a in enumerate(th):
                g[iu, it] = (lx, 0.002 + hs[iu] * math.sin(a), spine_z[iu] + ws[iu] * math.cos(a))
        k.sheet(g, flank_mat, flip=True)
        # Darker blue-grey dorsal ridge strip along the back edge (cos(a) < -0.25)
        k.sheet(g[:, 4:, :] + (0.0, 0.0018, 0.0), back_mat, flip=True)
        # Crisp V-forked caudal tail fin + pectoral fin
        tx = 0.52 * length
        k.quads([
            [(tx - 0.008, 0.006, spine_z[-1]), (tx + length * 0.12, 0.011, spine_z[-1] - width * 0.48),
             (tx + length * 0.05, 0.009, spine_z[-1]), (tx + length * 0.12, 0.011, spine_z[-1] + width * 0.40)],
        ], back_mat, two=True)
        # Glossy dark eye bead near the snout on the upward flank
        ex, ez = -0.34 * length, spine_z[1] + width * 0.10
        k.box(ex - 0.005, thick * 0.46, ez - 0.005, ex + 0.005, thick * 0.62, ez + 0.005, eye_mat, bevel=0.0025)


def _sculpted_flatfish(k, x, y, z, length, width, turn_deg, mat_body):
    """Flat diamond-oval British plaice/sole (only 1.5 cm thick!) lying sleekly on crushed ice."""
    if not k.fine:
        return
    with k.at(x, y, z, turn=turn_deg):
        us = np.array([0.0, 0.18, 0.42, 0.68, 0.88, 1.0])
        ws = np.array([0.08, 0.38, 0.52, 0.40, 0.16, 0.06]) * width
        hs = np.array([0.003, 0.012, 0.016, 0.013, 0.007, 0.003])
        th = np.linspace(0.0, math.pi, 7)
        g = np.zeros((len(us), len(th), 3), float)
        for iu, u in enumerate(us):
            lx = (u - 0.48) * length
            for it, a in enumerate(th):
                g[iu, it] = (lx, 0.002 + hs[iu] * math.sin(a), ws[iu] * math.cos(a))
        k.sheet(g, mat_body, flip=True)
        # Delicate orange-speckle dots on plaice back
        spot_m = ('gloss', rgb(206, 108, 42))
        for sx, sz in ((-0.05, 0.02), (0.01, -0.02), (0.05, 0.015), (-0.01, 0.035)):
            k.box(sx - 0.005, 0.014, sz - 0.005, sx + 0.005, 0.018, sz + 0.005, spot_m)
        tx = 0.52 * length
        k.quads([[(tx - 0.006, 0.004, 0.0), (tx + 0.042, 0.007, -0.028),
                  (tx + 0.025, 0.006, 0.0), (tx + 0.042, 0.007, 0.028)]], mat_body, two=True)


def _upgraded_fish(k, stock=1.0):
    """Wet fresh fish & shellfish on sparkling crystalline crushed ice + weathered off-white pleated skirt + scales."""
    r = Random(9)
    full = stock >= 1.0
    _pleated_skirt_to_setts(k, ('cloth', rgb(216, 212, 204)), seed=4, part_right=False)
    with k.at(0, market.TOP + 0.03, 0.87, tilt=14.0):
        k.box(-market.SIDE, 0, -1.32, market.SIDE, 0.055, 0, market.WHITE, 'd')
        k.box(-market.SIDE, 0.055, -0.022, market.SIDE, 0.120, 0, ('chrome', rgb(202, 208, 214)), 'd')
        k.box(-market.SIDE, 0.055, -1.32, -market.SIDE + 0.022, 0.120, 0, market.WHITE, 'd')
        k.box(market.SIDE - 0.022, 0.055, -1.32, market.SIDE, 0.120, 0, market.WHITE, 'd')
        k.box(-market.SIDE, 0.055, -1.32, market.SIDE, 0.130, -1.298, market.WHITE, 'd')

        # High-relief glistening wet crushed ice base + 140 sparkling crystal chunks across all 5 bays
        ice_mat = ('gloss', rgb(232, 242, 248))
        ice_spark = ('gloss', rgb(246, 250, 254))
        for i in range(5):
            if not full and i == 4:
                continue
            x0, x1 = -market.SIDE + 0.028 + i * 0.542, -market.SIDE + 0.028 + (i + 1) * 0.542 - 0.014
            if i > 0:
                k.box(x0 - 0.014, 0.055, -1.29, x0, 0.112, -0.025, ('chrome', rgb(194, 200, 206)), 'd')
            if k.fine:
                nx, nz = 12, 14
                ix, iz = np.meshgrid(np.linspace(x0, x1, nx + 1), np.linspace(-1.28, -0.03, nz + 1), indexing='ij')
                s = (ix - x0) / (x1 - x0)
                t = (iz + 1.28) / 1.25
                mound = 0.026 * np.sin(s * math.pi) ** 0.45 * np.sin(t * math.pi) ** 0.45
                lumps = 0.008 * np.sin(ix * 47.0 + iz * 31.0 + i) + 0.006 * np.cos(ix * 79.0 - iz * 61.0)
                if not full and i == 1:
                    mound *= 0.45
                k.sheet(np.stack([ix, 0.068 + mound + lumps, iz], -1), ice_mat, flip=True)
                # Sparkling crushed-ice crystal shards scattered over the mound
                for _ in range(30):
                    cx = r.uniform(x0 + 0.03, x1 - 0.03)
                    cz = r.uniform(-1.24, -0.06)
                    sz = r.uniform(0.007, 0.015)
                    with k.at(cx, 0.092 + r.uniform(0.0, 0.010), cz, turn=r.uniform(0, 360), tilt=r.uniform(-35, 35)):
                        k.box(-sz, -sz * 0.5, -sz * 0.8, sz, sz * 0.65, sz * 0.8, ice_spark)
            else:
                k.box(x0, 0.055, -1.28, x1, 0.095, -0.03, ice_mat, 'd')

        if k.fine:
            mackerel_bk = ('gloss', rgb(38, 66, 92))
            mackerel_fl = ('chrome', rgb(206, 218, 228))
            haddock_bk = ('gloss', rgb(86, 96, 106))
            haddock_fl = ('gloss', rgb(224, 230, 234))
            plaice_b = ('gloss', rgb(104, 96, 74))
            salmon_f = ('gloss', rgb(224, 110, 70))
            salmon_fat = ('gloss', rgb(244, 198, 178))
            prawn_m = ('gloss', rgb(226, 108, 86))
            mussel_m = ('gloss', rgb(22, 26, 38))
            parsley_m = ('cloth', rgb(38, 96, 40))

            # Bay 0: 10 wet sleek silver-blue mackerel sitting proud on top of the crushed ice
            for mi in range(10 if full else 6):
                row_i, col_i = divmod(mi, 5)
                fx = -market.SIDE + 0.11 + col_i * 0.096 + r.uniform(-0.008, 0.008)
                fz = -0.32 - row_i * 0.54 + r.uniform(-0.03, 0.03)
                _sculpted_fish(k, fx, 0.104, fz, r.uniform(0.29, 0.34), 0.076, 0.034, 84 + r.uniform(-10, 10), mackerel_bk, mackerel_fl)

            # Bay 1: 7 plump wet silver-grey cod & haddock sitting proud on crushed ice
            for hi in range(7 if full else 3):
                fx = -market.SIDE + 0.58 + (hi % 3) * 0.145 + r.uniform(-0.012, 0.012)
                fz = -0.28 - (hi // 3) * 0.42 + r.uniform(-0.025, 0.025)
                _sculpted_fish(k, fx, 0.106, fz, r.uniform(0.36, 0.44), 0.102, 0.042, 72 + r.uniform(-12, 12), haddock_bk, haddock_fl)

            # Bay 2: flat speckled diamond plaice (bottom) + sculpted glossy salmon fillets with pale fat stripes (top)
            for pi in range(4 if full else 3):
                fx = -market.SIDE + 1.15 + (pi % 2) * 0.22 + r.uniform(-0.015, 0.015)
                fz = -0.24 - (pi // 2) * 0.30 + r.uniform(-0.015, 0.015)
                _sculpted_flatfish(k, fx, 0.104, fz, 0.29, 0.160, 88 + r.uniform(-14, 14), plaice_b)
            for si in range(6 if full else 4):
                fx = -market.SIDE + 1.13 + (si % 2) * 0.22 + r.uniform(-0.01, 0.01)
                fz = -0.78 - (si // 2) * 0.17 + r.uniform(-0.01, 0.01)
                with k.at(fx, 0.104, fz, turn=r.uniform(-8, 8)):
                    k.box(-0.095, 0.0, -0.044, 0.095, 0.022, 0.044, salmon_f, 'd', bevel=0.008)
                    for st_x in (-0.055, -0.015, 0.025, 0.062):
                        k.box(st_x, 0.021, -0.034, st_x + 0.007, 0.024, 0.034, salmon_fat, 'd')

            # Bay 3: dense mounded wet pink prawns + glossy blue-black mussels on ice
            for gi in range(36 if full else 18):
                px = -market.SIDE + 1.66 + r.uniform(0.05, 0.44)
                pz = -0.14 - r.uniform(0.06, 0.46)
                with k.at(px, 0.102, pz, turn=r.uniform(0, 360)):
                    k.tube([(-0.022, 0.0, 0.0), (0.0, 0.013, 0.012), (0.022, 0.004, 0.0)], [0.008, 0.011, 0.006], prawn_m, 5)
            for mi in range(42 if full else 20):
                mx = -market.SIDE + 1.66 + r.uniform(0.05, 0.44)
                mz = -0.72 - r.uniform(0.06, 0.46)
                with k.at(mx, 0.100, mz, turn=r.uniform(0, 360), tilt=r.uniform(-25, 25)):
                    k.box(-0.026, -0.010, -0.014, 0.026, 0.013, 0.014, mussel_m, bevel=0.007)

            # Bay 4 (morning): dressed brown crabs with pincers
            if full:
                crab_m = ('gloss', rgb(164, 62, 40))
                for ci in range(5):
                    cx = -market.SIDE + 2.22 + (ci % 2) * 0.22 + r.uniform(-0.02, 0.02)
                    cz = -0.28 - (ci // 2) * 0.36 + r.uniform(-0.02, 0.02)
                    with k.at(cx, 0.102, cz, turn=r.uniform(-35, 35)):
                        k.lathe([(0.0, 0.042), (0.066, 0.036), (0.086, 0.018), (0.072, 0.0)], 9, crab_m, cap=False)
                        for s_c in (-1, 1):
                            k.tube([(s_c * 0.055, 0.016, 0.03), (s_c * 0.084, 0.024, 0.082), (s_c * 0.056, 0.022, 0.112)],
                                   [0.010, 0.017, 0.013], crab_m, 5)

            # Fresh bright yellow lemon halves + crisp green parsley garnish nestled along the crushed ice
            lem_pts = [(-market.SIDE + 0.26 + i * 0.54 + r.gauss(0, 0.03), 0.104, -0.14 + r.gauss(0, 0.02),
                        r.uniform(0.9, 1.1), r.random() * math.tau) for i in range(5 if full else 4)]
            lem_pts += [(-market.SIDE + 0.30 + i * 0.54 + r.gauss(0, 0.03), 0.104, -0.74 + r.gauss(0, 0.02),
                         r.uniform(0.85, 1.05), r.random() * math.tau) for i in range(4)]
            market.domes(k, lem_pts, (0.032, 0.022, 0.024), market_paint.uv('skins', 3, 4), 8, 3)
            for pi in range(12):
                px = -market.SIDE + 0.16 + pi * 0.22 + r.uniform(-0.04, 0.04)
                pz = r.choice((-0.11, -0.58, -1.16)) + r.uniform(-0.04, 0.04)
                with k.at(px, 0.102, pz, turn=r.uniform(0, 360)):
                    k.box(-0.024, 0.0, -0.016, 0.024, 0.015, 0.016, parsley_m, bevel=0.006)

    for i, x in enumerate((-1.06, -0.52, 0.04, 0.60)):
        market.card(k, x, market.TOP + 0.17, 0.82, (0, 2, 7, 3)[i], 0.16)
    with k.at(-0.62, 1.32, -0.66):
        k.box(-0.36, -0.03, -0.014, 0.36, 0.62, 0, market.WOOD)
        market.pane(k, -0.33, 0, 0.33, 0.59, 0.003, market_paint.uv('slate'))
    market.scales(k, 0.55, -0.60, market.TOP + 0.25)
    for i in range(3):
        k.box(0.75 - 0.32 * i, 0, 1.02, 1.02 - 0.32 * i, 0.17, 1.38, ('cloth', rgb(236, 240, 242)), 'd', bevel=0.012)
    _front_bags_and_till(k, 3, scales_on_front=False)
    market.behind(k, 3, ('cloth', rgb(226, 232, 234)))


def _wrap_other_trade(orig_fn, skirt_mat, skirt_uv, seed, add_scales=False):
    """Enhance remaining trades (bread, cheese, flowers, cloth, crockery, books, records, tools):
    full-drop pleated skirt down to setts with visible crates/bags beneath, plus front paper bags on hook & cash tin.
    """
    def built(k, stock=1.0, **kw):
        # Temporarily intercept market.folds / market.shelf skirt so skirt reaches y0=0.02 with deep pleats!
        orig_folds = market.folds
        used_skirt = [False]

        def patched_folds(kk, x0, x1, y0, y1, z, m, deep=0.03, wave=0.23, uv=None, two=False, seed=1):
            if abs(z - (market.FRONT + 0.03)) < 0.02 and y0 <= 0.45:
                if not used_skirt[0]:
                    used_skirt[0] = True
                    _pleated_skirt_to_setts(kk, skirt_mat if skirt_mat is not None else m, seed=seed + 20,
                                            uv=skirt_uv if skirt_uv is not None else uv, part_right=True)
                return
            orig_folds(kk, x0, x1, y0, y1, z, m, deep=deep, wave=wave, uv=uv, two=two, seed=seed)

        market.folds = patched_folds
        try:
            orig_fn(k, stock=stock, **kw)
        finally:
            market.folds = orig_folds
        _front_bags_and_till(k, seed + 10, scales_on_front=add_scales)
    return built


def build_upgraded_market_props():
    """Return dict of prop_name -> (m_fine_mesh_or_ready, m_coarse_mesh_or_ready) for all stalls & trades."""
    over = (_upgraded_stall_canvas, _upgraded_stall_frame)

    def run_maker(build_fn, shade=(), **kw):
        pair = []
        for fine in (True, False):
            k = Kit(fine, 1)
            build_fn(k, **kw)
            own = sum(len(q[0]) for q in k.parts)
            for f in shade:
                f(k)
            p, n, m, ao, uv, tri = k.arrays()
            petals = np.isin(m, [kit.mat(x) for x in ('leaves', 'flowers')])
            if len(tri) and not petals[tri[:, 0]].all():
                ao = kit.lighten(p / M, n, tri, ao, 3.0, True, 32 if fine else 16, skip=petals)
            data = (
                p[:own].astype(np.float32), n[:own].astype(np.float32), m[:own].astype(np.int16),
                ao[:own].astype(np.float32), uv[:own].astype(np.float64), tri[(tri < own).all(1)].astype(np.int32),
            )
            pair.append(kit.Ready(data))
        return pair

    out = {}
    out['stall'] = run_maker(_upgraded_stall_frame)
    out['stall_top'] = run_maker(_upgraded_stall_canvas, shade=(_upgraded_stall_frame,))
    out['stall_half'] = run_maker(market.half, shade=(_upgraded_stall_frame,))
    out['stall_rolled'] = run_maker(market.rolled, shade=(_upgraded_stall_frame,))

    trades = {
        'fruit':    (_upgraded_fruit, True),
        'veg':      (_upgraded_veg, False),
        'fish':     (_upgraded_fish, False),
        'bread':    (_wrap_other_trade(market.baker, 'wares', market_paint.uv('check'), 4, add_scales=False), False),
        'cheese':   (_wrap_other_trade(market.cheeses, 'wares', market_paint.uv('towel'), 5, add_scales=False), False),
        'flowers':  (_wrap_other_trade(market.florist, market.GREEN, None, 6, add_scales=False), True),
        'cloth':    (_wrap_other_trade(market.draper, ('cloth', rgb(60, 58, 66)), None, 7, add_scales=False), False),
        'crockery': (_wrap_other_trade(market.potter, ('cloth', rgb(40, 60, 92)), None, 8, add_scales=False), False),
        'books':    (_wrap_other_trade(market.books, ('cloth', rgb(86, 40, 40)), None, 9, add_scales=False), False),
        'records':  (_wrap_other_trade(market.records, ('cloth', rgb(34, 34, 40)), None, 10, add_scales=False), False),
        'tools':    (_wrap_other_trade(market.ironmonger, ('cloth', rgb(70, 74, 60)), None, 11, add_scales=False), False),
    }
    for tname, (fn, has_winter) in trades.items():
        for w in ((False, True) if has_winter else (False,)):
            for late in (False, True):
                pname = f'market_{tname}{"_winter" if w else ""}{"_late" if late else ""}'
                kw = {'stock': 0.5 if late else 1.0}
                if w:
                    kw['winter'] = True
                out[pname] = run_maker(fn, shade=over, **kw)
    return out


# ---------------------------------------------------------------------------------------------------- Pillar D: Pub 3D Props
def _sheet_uv(x0, y0, x1, y1, pad=3.0):
    """Convert PIL pixel rect (x0,y0,x1,y1) in 1024x1024 shops2_sheet to Mesh UV for LEAVES/wares (1.-v_uv.y)."""
    u0, u1 = (x0 + pad) / 1024.0, (x1 - pad) / 1024.0
    v_top = 1.0 - (y0 + pad) / 1024.0
    v_bot = 1.0 - (y1 - pad) / 1024.0
    return u0, v_bot, u1, v_top


def make_pub_sign_prop(tile_idx, sheet_mat, fine):
    """Wrought-iron scrolled wall bracket + double-sided pictorial hanging pub sign + twin tiny downlight hoods.
    Origin at wall mount point; +z projects outward over pavement, +x along facade, +y up.
    """
    m = Mesh()
    iron = 'rubber'  # deep wrought-iron black
    gold = 'gilt'
    # Wall mounting backplate (z = 0..14)
    m.box(-22, -165, 0, 22, 165, 16, iron, 'b', bevel=3 if fine else 0)
    # Horizontal top bracket bar projecting out to z = 420 (~0.97 m)
    m.box(-10, 128, 12, 10, 148, 420, iron, 'b')
    # Diagonal iron wall stay & scrolled volute under-bracket
    m.tube([(0, -138, 14), (0, 136, 310)], 9, iron, 6 if fine else 4)
    if fine:
        # Ornate wrought-iron C-scrolls above & beneath bracket bar
        th = np.linspace(0.0, math.pi * 1.45, 10)
        m.tube([(0, 146 + 42 * (1 - math.cos(a)), 88 + 42 * math.sin(a)) for a in th], 6, iron, 5)
        m.tube([(0, 74 + 34 * math.cos(a), 146 + 34 * math.sin(a)) for a in th], 6, iron, 5)
        # Decorative spear finial at outer tip
        m.lathe([(0, 0), (16, 14), (6, 26), (12, 42), (0, 62)], 6, gold, (0, 138, 420))
        # Twin iron hanging rings & eye-straps
        for hz in (136, 338):
            m.tube([(0, 128, hz), (0, 96, hz)], 7, iron, 5)
    # Framed double-sided hanging sign board (0.64 m wide along z x 0.72 m tall along y, centered z=237)
    z0, z1 = 96.0, 378.0
    y0, y1 = -222.0, 94.0
    t_b = 14.0
    # Outer dark timber frame & gilt corner strips
    m.box(-t_b, y0, z0, t_b, y0 + 18, z1, 'wood')
    m.box(-t_b, y1 - 18, z0, t_b, y1, z1, 'wood')
    m.box(-t_b, y0, z0, t_b, y1, z0 + 18, 'wood')
    m.box(-t_b, y0, z1 - 18, t_b, y1, z1, 'wood')
    m.box(-t_b + 5, y0 + 16, z0 + 16, t_b - 5, y1 - 16, z1 - 16, 'wood')
    # Pictorial sign faces on +x and -x sides (readable from both directions along the street!)
    px0, py0 = (tile_idx % 4) * 256, (tile_idx // 4) * 256
    u0, vb, u1, vt = _sheet_uv(px0, py0, px0 + 256, py0 + 256, pad=3.0)
    # +x face
    m.poly([(t_b + 1, y0 + 14, z1 - 14), (t_b + 1, y0 + 14, z0 + 14),
            (t_b + 1, y1 - 14, z0 + 14), (t_b + 1, y1 - 14, z1 - 14)],
           sheet_mat, uv=[(u0, vb), (u1, vb), (u1, vt), (u0, vt)])
    # -x face
    m.poly([(-t_b - 1, y0 + 14, z0 + 14), (-t_b - 1, y0 + 14, z1 - 14),
            (-t_b - 1, y1 - 14, z1 - 14), (-t_b - 1, y1 - 14, z0 + 14)],
           sheet_mat, uv=[(u0, vb), (u1, vb), (u1, vt), (u0, vt)])
    # Twin small curved bracket lamps illuminating both faces of the pub sign
    if fine:
        zc = 0.5 * (z0 + z1)
        for sx in (-1, 1):
            m.tube([(0, 144, zc), (sx * 48, 162, zc), (sx * 82, 134, zc)], 4.5, iron, 5)
            m.lathe([(22, -16), (14, -4), (8, 4), (0, 6)], 7, iron, (sx * 82, 134, zc), cap=False)
            m.lathe([(0, -18), (9, -12), (7, -4)], 6, 'lamp', (sx * 82, 134, zc), cap=False)
    return m


def make_pub_lantern_prop(fine):
    """Heritage open-cage hexagonal wrought-iron & brass coach lantern with inner glowing 'lamp' bulb.
    By day, the delicate iron cage and brass holder read naturally; at night, the inner bulb glows warm amber!
    """
    m = Mesh()
    iron = 'rubber'
    # Wall rosette & scrolled mounting arm projecting outward (+z)
    m.box(-18, -48, 0, 18, 48, 13, iron, 'b')
    m.tube([(0, -12, 11), (0, 24, 68), (0, 12, 122)], 6.5, iron, 6 if fine else 4)
    if fine:
        m.tube([(0, -40, 11), (0, 16, 88)], 4.8, iron, 5)
    # Hexagonal iron cage centered at (0, 0, 122)
    zc = 122.0
    n = 6
    a = np.linspace(0, math.tau, n + 1)
    r_bot, r_top = 38.0, 54.0
    y_bot, y_top = -64.0, 42.0
    # Upper & lower octagonal/hexagonal iron rim bands + 6 slender corner glazing bars
    for i in range(n):
        c0, s0 = math.cos(a[i]), math.sin(a[i])
        c1, s1 = math.cos(a[i + 1]), math.sin(a[i + 1])
        m.tube([(r_bot * c0, y_bot, zc + r_bot * s0), (r_top * c0, y_top, zc + r_top * s0)], 3.8, iron, 4)
        if fine:
            m.tube([(r_bot * c0, y_bot, zc + r_bot * s0), (r_bot * c1, y_bot, zc + r_bot * s1)], 3.5, iron, 4)
            m.tube([(r_top * c0, y_top, zc + r_top * s0), (r_top * c1, y_top, zc + r_top * s1)], 4.0, iron, 4)
    # Brass socket stem + glowing pear-shaped incandescent bulb INSIDE the open iron cage!
    m.lathe([(6, y_bot + 2), (10, y_bot + 16), (12, y_bot + 24), (8, y_bot + 26)], 6, 'gilt', (0, 0, zc), cap=False)
    m.lathe([(0, y_bot + 22), (16, y_bot + 34), (24, y_bot + 54), (22, y_bot + 72), (12, y_bot + 86), (0, y_bot + 90)],
            8 if fine else 6, 'lamp', (0, 0, zc), cap=False)
    # Stepped pitched roof cap + brass finial & base tail
    m.lathe([(64, y_top), (58, y_top + 10), (32, y_top + 46), (16, y_top + 56), (12, y_top + 68), (0, y_top + 90)],
            6, iron, (0, 0, zc))
    m.lathe([(44, y_bot), (36, y_bot - 12), (14, y_bot - 28), (0, y_bot - 42)], 6, iron, (0, 0, zc))
    if fine:
        m.lathe([(0, y_top + 86), (9, y_top + 96), (0, y_top + 108)], 6, 'gilt', (0, 0, zc))
    return m


def make_hanging_basket_prop(sheet_mat, fine):
    """Wrought-iron wall bracket, 3 hanging chains, compact inner coir bowl, and lush crossed alpha-cutout flower sprays."""
    m = Mesh()
    iron = 'rubber'
    zc = 166.0
    # Wall bracket & scroll
    m.box(-14, -74, 0, 14, 74, 12, iron, 'b')
    m.tube([(0, 62, 10), (0, 62, zc + 12)], 6.5, iron, 5 if fine else 4)
    m.tube([(0, -62, 10), (0, 60, zc - 22)], 5.5, iron, 5 if fine else 4)
    # Three slender chains down to basket rim
    y_rim = -58.0
    r_b = 64.0
    for k in range(3):
        ang = k * math.tau / 3.0 + 0.3
        m.tube([(0, 58, zc), (r_b * math.cos(ang), y_rim, zc + r_b * math.sin(ang))], 2.6, iron, 4)
    # Compact inner coir bowl (tucked cleanly inside the photographic trailing flowers & ivy!)
    m.lathe([(0, y_rim - 64), (36, y_rim - 56), (56, y_rim - 30), (r_b, y_rim), (r_b - 6, y_rim)],
            10 if fine else 6, 'bark', (0, 0, zc), cap=False)
    # Lush alpha-cutout photographic flower sprays (4 crossed double-sided planes from hanging_basket.png!)
    u0, vb, u1, vt = _sheet_uv(0, 512, 256, 768, pad=3.0)
    hw, y_lo, y_hi = 148.0, y_rim - 130.0, y_rim + 126.0
    angles = (0.0, 45.0, 90.0, 135.0) if fine else (0.0, 90.0)
    for deg in angles:
        ca, sa = math.cos(math.radians(deg)), math.sin(math.radians(deg))
        p0 = (-hw * ca, y_lo, zc - hw * sa)
        p1 = (hw * ca, y_lo, zc + hw * sa)
        p2 = (hw * ca, y_hi, zc + hw * sa)
        p3 = (-hw * ca, y_hi, zc - hw * sa)
        m.poly([p0, p1, p2, p3], sheet_mat, uv=[(u0, vb), (u1, vb), (u1, vt), (u0, vt)], n=(0, 0.85, 0.52))
        m.poly([p1, p0, p3, p2], sheet_mat, uv=[(u1, vb), (u0, vb), (u0, vt), (u1, vt)], n=(0, 0.85, -0.52))
    return m


def make_cellar_flap_prop(sheet_mat, fine):
    """Heavy flush cast-iron double barrels' cellar flap (1.30 x 0.88 x 0.015 m) grounded smoothly in pavement."""
    m = Mesh()
    hw, hd, h = 282.0, 190.0, 6.5  # 1.30 m wide x 0.88 m deep x 1.5 cm proud of setts
    # Tight dark weathered cast-iron surround rebate (sunk -22 u beneath pavement so slopes never expose gaps!)
    m.box(-hw - 14, -24, -hd - 14, hw + 14, h - 1.2, hd + 14, 'rubber', 'd', bevel=3 if fine else 0)
    # Cast-iron diamond-tread double-leaf top face using shops2_sheet (256, 512, 512, 768)
    u0, vb, u1, vt = _sheet_uv(256, 512, 512, 768, pad=4.0)
    m.poly([(-hw, h, hd), (hw, h, hd), (hw, h, -hd), (-hw, h, -hd)],
           sheet_mat, uv=[(u0, vb), (u1, vb), (u1, vt), (u0, vt)], n=(0, 1, 0))
    if fine:
        # Raised dark iron central seam bar, 4 forged hinge knuckles, and weathered dark iron lifting rings
        m.box(-6, h, -hd + 4, 6, h + 3.0, hd - 4, 'rubber', 'd')
        for sx in (-hw + 5, hw - 5):
            for sz in (-hd * 0.55, hd * 0.55):
                m.box(sx - 8, h, sz - 22, sx + 8, h + 5.5, sz + 22, 'rubber', 'd')
        for rx in (-60.0, 60.0):
            m.tube([(rx + 17 * math.cos(a), h + 2.2, 17 * math.sin(a)) for a in np.linspace(0, math.tau, 9)],
                   3.0, 'metal', 4, cap=False)
    return m


def make_pub_slate_prop(slate_idx, sheet_mat, fine):
    """Timber-framed 'DISH OF THE DAY' pub wall chalk slate (0.46 x 0.76 m) mounted flush on a pub pier."""
    m = Mesh()
    hw, hh, d = 104.0, 168.0, 11.0
    # Dark weathered oak frame
    m.box(-hw, -hh, 0, hw, hh, d, 'wood', 'b', bevel=3 if fine else 0)
    # Recessed slate graphic face (+z facing street)
    px0 = 512 + slate_idx * 128
    u0, vb, u1, vt = _sheet_uv(px0, 512, px0 + 128, 768, pad=2.0)
    m.poly([(-hw + 12, -hh + 12, d + 1.2), (hw - 12, -hh + 12, d + 1.2),
            (hw - 12, hh - 12, d + 1.2), (-hw + 12, hh - 12, d + 1.2)],
           sheet_mat, uv=[(u0, vb), (u1, vb), (u1, vt), (u0, vt)], n=(0, 0, 1))
    return m


def place_pub_props(sec, pnames, mesh_map):
    """Place hanging pub signs, lanterns, hanging baskets, cellar flaps, and dish-of-the-day slates
    cleanly on Kingsmere's pubs with strict clearance against doors, A-boards, bikes, and street furniture.
    """
    facs = np.frombuffer(sec[b'FACD'], FACADE)
    grid = np.frombuffer(sec[b'GRID'], '<u2')
    owner = np.frombuffer(sec[b'CELL'], '<u4')
    rooms = np.frombuffer(sec[b'ROOM'], '<u4').reshape(-1, 21)
    doors = np.frombuffer(sec[b'DOOR'], '<f4').reshape(-1, 8)
    things = np.frombuffer(sec[b'THNG'], THING)
    first_prop = len(facade.NAMES)

    room_facs = set(int(x) for x in rooms[:, 12] if int(x) < len(facs))
    for g in rooms[:, 18]:
        if int(g) < len(owner):
            room_facs.add(int(owner[int(g)]))

    shop_mods = {facade.NAMES.index(n) for n in ('timber_shop', 'shop_wood', 'shop_door', 'shop_awning', 'shop_plate', 'shop_plate_door')}
    awning_mod = facade.NAMES.index('shop_awning')

    # Obstacle KD-tree (bikes, A-boards, price boards, bins, bollards, lamp posts, benches, stalls, trees, postboxes)
    block_kw = ('bicycle', 'bike', 'aboard', 'board', 'bin', 'bollard', 'lamp', 'bench', 'stall', 'tree', 'post', 'phone', 'kiosk', 'planter', 'hydrant')
    obs_pts, board_pts = [], []
    for t in things:
        mi = int(t['mesh'] & 0xFFFF) - first_prop
        if 0 <= mi < len(pnames):
            nm = pnames[mi].lower()
            if 'board' in nm or 'aboard' in nm:
                board_pts.append((float(t['p'][0]), float(t['p'][2])))
            elif any(k in nm for k in block_kw):
                obs_pts.append((float(t['p'][0]), float(t['p'][2])))
    # Also avoid existing doors for ground-level cellar flaps
    door_pts = [(float(d[0]), float(d[2])) for d in doors]
    obs_tree = cKDTree(np.asarray(obs_pts, float)) if obs_pts else None
    board_tree = cKDTree(np.asarray(board_pts, float)) if board_pts else None
    door_tree = cKDTree(np.asarray(door_pts, float)) if door_pts else None

    g_height = ground_fn(sec)
    additions = []
    counts = Counter()

    def is_clear_ground(wx, wz, min_obs=1.15 * M, min_board=1.75 * M, min_door=1.35 * M):
        if obs_tree is not None:
            d_o, _ = obs_tree.query((wx, wz))
            if d_o < min_obs:
                return False
        if board_tree is not None:
            d_b, _ = board_tree.query((wx, wz))
            if d_b < min_board:
                return False
        if door_tree is not None:
            d_d, _ = door_tree.query((wx, wz))
            if d_d < min_door:
                return False
        return True

    def add_thing(name, wx, wy, wz, yaw, seed=0, scale_u16=4096):
        mi, far_u = mesh_map[name]
        additions.append((
            (float(wx), float(wy), float(wz)),
            int(yaw) & 65535, int(scale_u16), int(mi), WHITE, int(seed) & 0xFFFFFFFF, float(far_u),
        ))
        counts[name.rsplit('_', 1)[0] if name[-1].isdigit() else name] += 1

    # Group contiguous pub bays per facade so a 2-bay pub gets ONE hanging sign + balanced lanterns/baskets/flap/slate
    placed_flaps = []
    for fi, f in enumerate(facs):
        g0, cols = int(f['grid']), int(f['cols'])
        cw, ch = float(f['cell'][0]), float(f['cell'][1])
        if ch < 1100.0 or cw < 1100.0:
            continue
        ox, oy, oz = map(float, f['o'])
        ax, az = float(f['along'][0]), float(f['along'][1])
        nx, nz = az, -ax
        yaw = yaw_from_normal(nx, nz)
        is_locked = fi in room_facs

        # Find contiguous runs of pub bays on ground row
        runs = []
        cur = []
        for k in range(cols):
            mod = int(grid[g0 + k])
            if mod in shop_mods:
                seed_k = int(f['seed']) ^ (k * 2654435)
                sid = gl_hash(seed_k) % 64
                if K_TRADES[sid] == 5:
                    cur.append((k, mod, sid, seed_k))
                    continue
            if cur:
                runs.append(cur)
                cur = []
        if cur:
            runs.append(cur)

        for run in runs:
            k0, mod0, sid0, seed0 = run[0]
            k1 = run[-1][0]
            has_awning = any(m == awning_mod for _, m, _, _ in run)

            # For locked real-room pubs (The Old Dock, Oddfellows Arms), do NOT double-place signs/lanterns;
            # ONLY place a clean flush barrels' cellar flap on the footway apron if completely clear!
            if not is_locked:
                # 1. Hanging pictorial pub sign on wrought-iron bracket (high above transom, clear of baskets & alarms)
                tile_idx = PUB_SIGN_TILE.get(sid0, seed0 % 8)
                sign_name = f'{PREFIX}pub_sign_{tile_idx}'
                sx_loc = k0 * cw + 60.0
                sy_loc = ch - (40.0 if has_awning else 105.0)
                wx = ox + ax * sx_loc + nx * 56.0
                wz = oz + az * sx_loc + nz * 56.0
                add_thing(sign_name, wx, oy + sy_loc, wz, yaw, seed=seed0)

                # 2. Coach wall lanterns flanking the pub bay(s) at y ~ 2.48 m (1075 u)
                lan_xs = [k0 * cw + 52.0, (k1 + 1) * cw - 52.0]
                if len(run) >= 2:
                    lan_xs.append((k0 + 1) * cw)
                for li, lx in enumerate(lan_xs):
                    if has_awning and li == 1:
                        continue
                    wx = ox + ax * lx + nx * 48.0
                    wz = oz + az * lx + nz * 48.0
                    add_thing(f'{PREFIX}pub_lantern', wx, oy + min(ch - 520.0, 1085.0), wz, yaw, seed=seed0 + li + 1)

                # 3. Hanging flower baskets (centered gracefully over window bays, well clear of pilaster sign & lanterns)
                if not has_awning:
                    bask_xs = [(k0 + 0.34) * cw] if len(run) == 1 else [(k0 + 0.34) * cw, (k1 + 0.66) * cw]
                    for bi, bx in enumerate(bask_xs):
                        wx = ox + ax * bx + nx * 44.0
                        wz = oz + az * bx + nz * 44.0
                        add_thing(f'{PREFIX}hanging_basket', wx, oy + min(ch - 440.0, 1180.0), wz, yaw, seed=seed0 + bi + 11)

                # 4. Dish-of-the-Day chalk slate mounted flat on right pilaster/pier at eye level (~1.52 m)
                slate_idx = (gl_hash(seed0 + 47) % 4)
                sl_x = (k1 + 1) * cw - 54.0 if (k1 - k0 >= 1 or mod0 != facade.NAMES.index('shop_door')) else k0 * cw + 54.0
                wx = ox + ax * sl_x + nx * 48.0
                wz = oz + az * sl_x + nz * 48.0
                add_thing(f'{PREFIX}pub_slate_{slate_idx}', wx, oy + 665.0, wz, yaw, seed=seed0 + 31)

            # 5. Flush cast-iron barrels' cellar flap on the footway outside the pub (checked for footway, doors, A-boards, bikes!)
            # Try candidate offsets along the pub frontage (preferring window side away from door)
            cand_xs = [(k0 + 0.36) * cw, (k1 + 0.64) * cw, (0.5 * (k0 + k1 + 1)) * cw]
            for fx_loc in cand_xs:
                wx = ox + ax * fx_loc + nx * (0.66 * M)
                wz = oz + az * fx_loc + nz * (0.66 * M)
                if any(math.hypot(wx - px, wz - pz) < 3.5 * M for px, pz in placed_flaps):
                    continue
                if not is_clear_ground(wx, wz):
                    continue
                # Verify all 4 corners are on footway (not carriageway: (r_flag & 8) == 0) and close to facade y
                gy, rf = g_height(wx, wz)
                if (rf & 8) != 0 or abs(gy - oy) > 130.0:
                    continue
                ok_surf = True
                for s_a in (-0.55 * M, 0.55 * M):
                    for s_n in (-0.36 * M, 0.36 * M):
                        _, rf_c = g_height(wx + ax * s_a + nx * s_n, wz + az * s_a + nz * s_n)
                        if (rf_c & 8) != 0:
                            ok_surf = False
                            break
                if not ok_surf:
                    continue
                # Pack exact pavement slope into Thing.seed for mesh.flags |= 4 slope alignment!
                h_xp, _ = g_height(wx + ax * 120.0, wz + az * 120.0)
                h_xm, _ = g_height(wx - ax * 120.0, wz - az * 120.0)
                h_zp, _ = g_height(wx + nx * 120.0, wz + nz * 120.0)
                h_zm, _ = g_height(wx - nx * 120.0, wz - nz * 120.0)
                slope_x = (h_xp - h_xm) / 240.0
                slope_z = (h_zp - h_zm) / 240.0
                kx = int(np.clip(round(slope_z * 256.0), -48, 48)) & 0xFF
                ky = int(np.clip(round(slope_x * 256.0), -48, 48)) & 0xFF
                slope_seed = (seed0 & 0xFFFF) | (kx << 16) | (ky << 24)
                add_thing(f'{PREFIX}cellar_flap', wx, gy + 1.5, wz, yaw, seed=slope_seed)
                placed_flaps.append((wx, wz))
                break

    print('pub props placed:', dict(sorted(counts.items())), flush=True)
    return additions


# ---------------------------------------------------------------------------------------------------- Mesh packing & thing insertion
def encode_lods_pair(pair):
    """Encode (fine, coarse) pair of Mesh or kit.Ready into (v_fine, t_fine), (v_coarse, t_coarse), scale."""
    pts = [a.arrays()[0] for a in pair if len(a.arrays()[0])]
    mx = max(float(np.abs(p).max()) for p in pts) if pts else 1.0
    scale = max(1.0 / 16.0, mx / 32000.0)
    out = []
    for a in pair:
        v, t, sc = a.finish(scale)
        out.append((v, t.astype('<u4')))
    return out, scale


def compact_and_replace_meshes(sec, module_or_prop_repls, static_chunk_repls):
    """Replace selected MESH entries and compact VERT/INDX strictly via np.unique on live indices."""
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    vert = np.frombuffer(sec[b'VERT'], VERTEX)
    indx = np.frombuffer(sec[b'INDX'], '<u4')

    vs, ts = [], []
    nv = ni = 0
    for i, r in enumerate(mesh):
        base = int(r['base'])
        if i in module_or_prop_repls:
            lods, sc = module_or_prop_repls[i]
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
        elif i in static_chunk_repls:
            v_new, t_new = static_chunk_repls[i]
            vs.append(v_new)
            ts.append(t_new.astype('<u4'))
            r['first'][0] = ni
            r['count'][0] = len(t_new)
            r['first'][1] = ni
            r['count'][1] = len(t_new)
            r['first'][2] = ni
            r['count'][2] = len(t_new)
            size = len(v_new)
            ni += len(t_new)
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
    """Append new prop meshes before chunk meshes (updating CHNK.mesh, BODY, PNAM, head[4])."""
    start = head[4]
    rows = np.zeros(len(prop_specs), MESH)
    vout = [sec[b'VERT']]
    iout = [sec[b'INDX']]
    nv = len(sec[b'VERT']) // VERTEX.itemsize
    ni = len(sec[b'INDX']) // 4
    names = []
    mesh_map = {}

    for j, (name, m_fine, m_coarse, near_m, far_m, flags) in enumerate(prop_specs):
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
        row['flags'] = int(flags)
        names.append(name)
        mesh_map[name] = (start + j, far_m * M)

    sec[b'BODY'] += np.zeros(len(names), bodies.BODY).tobytes()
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
    """Insert new Thing records into chunk-sorted THNG and remap ROOM, HOLD, CFIT thing indices exactly."""
    if not additions:
        sec[b'THNG'] = original.tobytes()
        return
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


# ---------------------------------------------------------------------------------------------------- Invariants & Bike Audit
def measure_invariants(head, sec):
    pnames = sec[b'PNAM'].decode().split('\0')[:-1]
    first_prop = head[3]
    things = np.frombuffer(sec[b'THNG'], THING)
    holds = np.frombuffer(sec[b'HOLD'], '<u4').reshape(-1, 12)
    awning_holds = int(np.sum((holds[:, 8] & 0xFFFF) == 5))
    stall_idx = first_prop + pnames.index('stall')
    stall_n = int(np.sum((things['mesh'] & 0xFFFF) == stall_idx))
    inv = {
        'DOOR': len(sec[b'DOOR']) // 32,
        'ROOM': len(sec[b'ROOM']) // 84,
        'HOLD': len(holds),
        'AWNING_HOLD': awning_holds,
        'LFST': len(sec[b'LFST']) // 16,
        'LFMS': len(sec[b'LFMS']) // 4,
        'stalls': stall_n,
    }
    if b'PLAC' in sec:
        inv['PLAC'] = len(sec[b'PLAC']) // 28
    return inv


def check_bikes_clearance(head, sec):
    pnames = sec[b'PNAM'].decode().split('\0')[:-1]
    first_prop = head[3]
    things = np.frombuffer(sec[b'THNG'], THING)
    facs = np.frombuffer(sec[b'FACD'], FACADE)
    grid = np.frombuffer(sec[b'GRID'], '<u2')
    shop_mods = {facade.NAMES.index(n) for n in ('timber_shop', 'shop_wood', 'shop_door', 'shop_awning', 'shop_plate', 'shop_plate_door')}
    bike_exact = {'bicycle', 'shopper', 'trail', 'club', 'post', 'junior', 'motorcycle', 'moped'}
    bike_ids = {first_prop + i for i, n in enumerate(pnames) if n.lower() in bike_exact or 'bicycle' in n.lower() or 'bike' in n.lower()}
    bikes = things[np.isin(things['mesh'] & 0xFFFF, list(bike_ids))]
    min_dn = 1e9
    for b in bikes:
        bx, by, bz = map(float, b['p'])
        for f in facs:
            g0, cols = int(f['grid']), int(f['cols'])
            if not any(int(m) in shop_mods for m in grid[g0:g0 + cols]):
                continue
            cw = float(f['cell'][0])
            ax, az = float(f['along'][0]), float(f['along'][1])
            nx, nz = az, -ax
            dx, dz = bx - float(f['o'][0]), bz - float(f['o'][2])
            al = dx * ax + dz * az
            dn = dx * nx + dz * nz
            if -60.0 <= al <= cols * cw + 60.0 and -120.0 <= dn <= 3.0 * M and abs(by - float(f['o'][1])) < 1.5 * M:
                min_dn = min(min_dn, dn)
    return len(bikes), min_dn


# ---------------------------------------------------------------------------------------------------- Entrypoint
def fit(old, new):
    t0 = time.time()
    old, new = Path(old), Path(new)
    assert old.resolve() != new.resolve(), 'OLD and NEW folders must differ'
    new.mkdir(parents=True, exist_ok=True)
    for fn in ('city.trc', 'city.tex'):
        if (new / fn).exists() and (old / fn).exists() and (new / fn).samefile(old / fn):
            raise ValueError('destination shares source file: ' + fn)

    head, order, sec = load_trc(old / 'city.trc')
    before_inv = measure_invariants(head, sec)
    print('BEFORE invariants:', before_inv, flush=True)

    # 1. Textures: refit fabric & tSigns in-place, append 1 new layer 'shops2_sheet'
    mats, sheet_mat_idx = refit_city_tex(old / 'city.tex', new / 'city.tex', sec)

    # Register extra market_paint sheets from MATS so relief_bed uses exact m10c material IDs
    market_paint.set_extra_mats({n: mats.index(n) for n in market_paint.EXTRA_SHEETS if n in mats})

    # 2. Rebuild all 6 shopfront modules (MESH[37..42]) + strip 416 bogus static-chunk recess doors + paint diversity
    module_specs = {
        'timber_shop':     make_upgraded_timber_shop(1500.0, 1408.0),
        'shop_wood':       make_upgraded_shop(2048.0, 1792.0, bays=3),
        'shop_door':       make_upgraded_shop(2048.0, 1792.0, door=True, bays=3),
        'shop_awning':     make_upgraded_shop(2048.0, 1792.0, awning=True, bays=3),
        'shop_plate':      make_upgraded_shop(2048.0, 1792.0, bays=2, style='metal'),
        'shop_plate_door': make_upgraded_shop(2048.0, 1792.0, door=True, bays=2, style='metal'),
    }
    repls = {}
    for mod_name, fn in module_specs.items():
        mi = facade.NAMES.index(mod_name)
        repls[mi] = encode_lods_pair((fn(True), fn(False)))
    print(f'rebuilt {len(module_specs)} shopfront modules', flush=True)

    static_repls = apply_strip_shop_recess_doors(head, sec, mats)
    diversify_shop_paints(sec)

    # 3. Rebuild outdoor market stall frame, sagging awnings, and all 11 trades (26 prop meshes)
    pnames = sec[b'PNAM'].decode().split('\0')[:-1]
    first_prop = head[3]
    mkt_props = build_upgraded_market_props()
    rebuilt_mkt = 0
    for pname, pair in mkt_props.items():
        if pname in pnames:
            mi = first_prop + pnames.index(pname)
            repls[mi] = encode_lods_pair(pair)
            rebuilt_mkt += 1
    print(f'rebuilt {rebuilt_mkt} outdoor market stall & trade prop meshes', flush=True)

    # Compact & write all replaced shopfront modules, market props, and stripped static chunks
    compact_and_replace_meshes(sec, repls, static_repls)

    # 4. Append pub 3D props (8 pictorial hanging signs, lantern, hanging basket, cellar flap, 4 slates)
    prop_specs = []
    for ti in range(8):
        prop_specs.append((f'{PREFIX}pub_sign_{ti}',
                           make_pub_sign_prop(ti, sheet_mat_idx, True),
                           make_pub_sign_prop(ti, sheet_mat_idx, False), 18.0, 95.0, 0))
    prop_specs.append((f'{PREFIX}pub_lantern',
                       make_pub_lantern_prop(True),
                       make_pub_lantern_prop(False), 14.0, 75.0, 0))
    prop_specs.append((f'{PREFIX}hanging_basket',
                       make_hanging_basket_prop(sheet_mat_idx, True),
                       make_hanging_basket_prop(sheet_mat_idx, False), 14.0, 75.0, 0))
    # flags=4 tells mesh_vs to align the cellar flap to the exact local pavement slope packed in Thing.seed!
    prop_specs.append((f'{PREFIX}cellar_flap',
                       make_cellar_flap_prop(sheet_mat_idx, True),
                       make_cellar_flap_prop(sheet_mat_idx, False), 16.0, 70.0, 4))
    for si in range(4):
        prop_specs.append((f'{PREFIX}pub_slate_{si}',
                           make_pub_slate_prop(si, sheet_mat_idx, True),
                           make_pub_slate_prop(si, sheet_mat_idx, False), 14.0, 65.0, 0))

    mesh_map = append_new_props(head, sec, prop_specs)
    pub_things = place_pub_props(sec, pnames, mesh_map)
    original_things = np.frombuffer(sec[b'THNG'], THING).copy()
    insert_things(sec, original_things, pub_things)

    # 5. Save city.trc atomically & verify all invariants
    save_trc(new / 'city.trc', head, order, sec)
    after_inv = measure_invariants(head, sec)
    n_bikes, min_bike_dn = check_bikes_clearance(head, sec)
    trc_mb = (new / 'city.trc').stat().st_size / 1e6
    tex_mb = (new / 'city.tex').stat().st_size / 1e6

    print('AFTER  invariants:', after_inv, flush=True)
    for k in before_inv:
        assert before_inv[k] == after_inv[k], f'Invariant mismatch on {k}: {before_inv[k]} -> {after_inv[k]}'
    print(f'BIKES: {n_bikes} total, closest bike to any shopfront at dn = +{min_bike_dn:.1f} u (+{min_bike_dn / M:.2f} m), '
          f'shopfront ground projection <= 0.17 m -> CLEAR', flush=True)
    print(f'DONE fit_s_shops2 in {time.time() - t0:.1f}s (city.trc {trc_mb:.2f} MB, city.tex {tex_mb:.2f} MB)', flush=True)


if __name__ == '__main__':
    fit(sys.argv[1], sys.argv[2])
