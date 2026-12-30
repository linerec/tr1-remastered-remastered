"""run.py fit_s_objects2 OLD NEW.

Round 5 objects refit: front doors, garages, roller shutters, fences, gates,
hedges, garden walls, doorsteps, brass numbers, and threshold details.

Reads OLD (e.g. data_deep/m9/out) and writes only changed files (city.trc,
city.tex, street.tex, finds.json) into NEW using atomic os.replace.
Idempotent from m9 and safe after ground2 / gables2: looks up everything by
material/prop/module name and geometry, never hardcoded row numbers.
Keeps DOOR, ROOM and HOLD places, sizes and counts intact.
"""
import json
import math
import os
import struct
import sys
import time
from collections import Counter, defaultdict
from pathlib import Path
from random import Random

import numpy as np
import shapely as geo
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter, uniform_filter
from scipy.spatial import cKDTree

import addcar
import bodies
import facade
import kit
from buildings import rgb
from lotsof import PRISM, mix
from mesh import FRAME, MAT, MATS, PAINT, TRIM, WALL, VERTEX, Mesh
from pack import CHNK, FACADE, MESH, THING, tint565

M = 434.0
S = 1024.0
N_TEX = 1024
PLAIN = 65535
WHITE = 0xFFFFFFFF

ROOT = Path('build/street')
PIC_ART = ROOT / 'job_s_pic_objects/art'
CX_ART = ROOT / 'job_s_cx_objects/art'

W4 = np.array([0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64], dtype=np.float32)

# ---------------------------------------------------------------------------
# UV sub-tile definitions (in 1024x1024 PIL pixel coords: x0, y0, x1, y1,
# where y=0 is TOP of PIL image; converted to OpenGL v_uv with y-flip).
# 8px bleed gutters on every tile prevent mip bleeding across atlases.
# ---------------------------------------------------------------------------
def tile_uv(x0, y0, x1, y1, pad=8, size=1024):
    """Return (u0, v0, u1, v1) for kit/Mesh quad uv where v=0 is bottom, v=1 is top."""
    u0 = (x0 + pad + 0.5) / size
    u1 = (x1 - pad - 0.5) / size
    # Shader samples (v_uv.x, 1.0 - v_uv.y). Bottom of tile is y1 - pad -> v_uv.y = 1 - (y1 - pad)/size
    v0 = 1.0 - (y1 - pad - 0.5) / size
    v1 = 1.0 - (y0 + pad + 0.5) / size
    return u0, v0, u1, v1


def quad_uv(rect):
    u0, v0, u1, v1 = rect
    return [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]


# Sheet A (city.tex layer of 'garage_1', 2x2 of 512x512):
UV_GARAGE_1 = tile_uv(0, 0, 512, 512)
UV_GARAGE_2 = tile_uv(512, 0, 1024, 512)
UV_GARAGE_3 = tile_uv(0, 512, 512, 1024)
UV_GATE_WOOD = tile_uv(512, 512, 1024, 1024)

# Sheet B (city.tex layer of 'garage_2', 2x2 of 512x512):
UV_SHUTTER_1 = tile_uv(0, 0, 512, 512)
UV_SHUTTER_2 = tile_uv(512, 0, 1024, 512)
UV_FENCE_PANEL = tile_uv(0, 512, 512, 1024)
UV_FENCE_BOARDS = tile_uv(512, 512, 1024, 1024)

# Sheet C (NEW +1 layer in city.tex, 'obj_sheet_cut'):
UV_GATE_IRON = tile_uv(0, 0, 512, 512)
UV_FENCE_IRON = tile_uv(512, 0, 1024, 512)
UV_WALL_GARDEN = tile_uv(0, 512, 512, 768)
UV_DOORMAT = tile_uv(0, 768, 512, 1024)
UV_LEAF_PRIVET_0 = tile_uv(512, 512, 768, 768, pad=6)
UV_LEAF_PRIVET_1 = tile_uv(768, 512, 1024, 768, pad=6)
UV_LEAF_CONIFER_0 = tile_uv(512, 768, 768, 1024, pad=6)
UV_LEAF_CONIFER_1 = tile_uv(768, 768, 1024, 1024, pad=6)


# ---------------------------------------------------------------------------
# Pure-NumPy BC7 encoder & image processing (alpha de-magenta, colour bleed)
# ---------------------------------------------------------------------------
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


def bleed_rgb(rgb_arr, alpha, thresh=0.85):
    """Spread nearest opaque pixel colour outward under alpha before filtering/mipping."""
    bad = alpha <= thresh
    if bad.all():
        bad = alpha < 0.8 * max(float(alpha.max()), 1e-4)
    if bad.any() and not bad.all():
        ij = distance_transform_edt(bad, return_distances=False, return_indices=True)
        return rgb_arr[tuple(ij)].copy()
    return rgb_arr.copy()


def demagenta(rgb_arr, low=0.09, span=0.38):
    """Extract clean alpha from #FF00FF magenta, remove edge pink, and bleed colour outward."""
    a = np.asarray(rgb_arr, np.float32)
    over = np.minimum(a[..., 0], a[..., 2]) - a[..., 1]
    alpha = 1.0 - np.clip((over - low) / span, 0.0, 1.0)
    c = a.copy()
    spill = np.maximum(over, 0.0)
    c[..., 0] -= spill
    c[..., 2] -= spill
    # Neutralize residual pink fringe on semi-transparent edges
    edge = (alpha > 0.02) & (alpha < 0.95) & (over > 0.03)
    if edge.any():
        lum = c[edge, 1:2]
        c[edge] = np.clip(c[edge] * 0.4 + lum * 0.6, 0.0, 1.0)
    c = np.clip(c, 0.0, 1.0)
    c = bleed_rgb(c, alpha, thresh=0.82)
    return c, alpha.astype(np.float32)


def encode_mips(rgba_f32, srgb=True, mips=11, cutout_boost=0.0):
    """Encode 11 BC7 mip levels. Bleeds RGB under alpha before downsampling so cutouts never rim."""
    cur = np.clip(rgba_f32, 0.0, 1.0).astype(np.float32)
    has_alpha = float(cur[..., 3].min()) < 0.99
    if has_alpha:
        cur[..., :3] = bleed_rgb(cur[..., :3], cur[..., 3], thresh=0.75)
    out = []
    for m in range(mips):
        u8 = np.clip(cur * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8)
        out.append(_bc7_mode6_level(u8))
        if cur.shape[0] == 1 and cur.shape[1] == 1:
            break
        nh, nw = max(1, cur.shape[0] // 2), max(1, cur.shape[1] // 2)
        if srgb:
            lin = np.power(cur[..., :3], 2.2)
            a = cur[..., 3]
            if has_alpha:
                w = np.maximum(a, 1e-4)
                lin_b = (lin * w[..., None]).reshape(nh, 2, nw, 2, 3).sum(axis=(1, 3))
                w_b = w.reshape(nh, 2, nw, 2).sum(axis=(1, 3))
                rgb_n = np.power(np.clip(lin_b / np.maximum(w_b[..., None], 1e-4), 0.0, 1.0), 1.0 / 2.2)
                a_grid = a.reshape(nh, 2, nw, 2)
                a_mean = a_grid.mean(axis=(1, 3))
                a_max = a_grid.max(axis=(1, 3))
                # Gently preserve thin iron pickets / chain-link wires on mips 1..4
                boost = cutout_boost if m < 4 else cutout_boost * 0.25
                a_n = np.clip(a_mean * (1.0 + boost) + a_max * (0.28 * boost), 0.0, 1.0)
                rgb_n = bleed_rgb(rgb_n, a_n, thresh=0.55)
            else:
                rgb_n = np.power(np.clip(lin.reshape(nh, 2, nw, 2, 3).mean(axis=(1, 3)), 0.0, 1.0), 1.0 / 2.2)
                a_n = a.reshape(nh, 2, nw, 2).mean(axis=(1, 3))
            cur = np.dstack([rgb_n, a_n]).astype(np.float32)
        else:
            cur = cur.reshape(nh, 2, nw, 2, 4).mean(axis=(1, 3)).astype(np.float32)
    return out


def make_shape_map(rgb_f32, bump=1.4, rough=(0.72, 0.94), grain=45, tile=False, flip=1.0):
    """Build (nx, ny, rough, ao) shape map matching textures.bumps / art.draw."""
    grey = rgb_f32 @ np.array([0.30, 0.55, 0.15], np.float32)
    mode = 'wrap' if tile else 'nearest'
    fine = gaussian_filter(grey, 1.0, mode=mode) - uniform_filter(grey, grain, mode=mode)
    high = np.clip(0.76 + flip * fine / (5.0 * max(float(fine.std()), 1e-3)), 0.0, 1.0)
    dx = (np.roll(high, -1, 1) - np.roll(high, 1, 1)) * bump
    dy = (np.roll(high, -1, 0) - np.roll(high, 1, 0)) * bump
    if not tile:
        dx[:, 0] = dx[:, -1] = 0.0
        dy[0, :] = dy[-1, :] = 0.0
    l = np.sqrt(dx * dx + dy * dy + 1.0)
    r_lo, r_hi = rough
    r = r_hi + (r_lo - r_hi) * high
    ao = 0.55 + 0.45 * high
    return np.dstack([0.5 - dx / l * 0.5, 0.5 - dy / l * 0.5, r, ao]).astype(np.float32)


def close_seams(a):
    """Relax seam mismatch over 6px on wrapped edges without blurring interior detail."""
    for x in (a, a.swapaxes(0, 1)):
        step = (x[-1] - x[0]) * 0.5
        for i in range(6):
            w = (1.0 - i / 6.0) ** 2
            x[i] += step * w
            x[-1 - i] -= step * w


def load_rgb(path):
    with Image.open(path) as im:
        return np.asarray(im.convert('RGB'), np.float32) / 255.0


def resize_rgba(rgb_arr, alpha, w, h):
    """Resize straight RGB and alpha separately (after colour bleed) to avoid dark fringes."""
    c_u8 = (np.clip(rgb_arr, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
    a_u8 = (np.clip(alpha, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
    c_res = np.asarray(Image.fromarray(c_u8, 'RGB').resize((w, h), Image.LANCZOS), np.float32) / 255.0
    a_res = np.asarray(Image.fromarray(a_u8, 'L').resize((w, h), Image.LANCZOS), np.float32) / 255.0
    if float(a_res.min()) < 0.99:
        c_res = bleed_rgb(c_res, a_res, thresh=0.72)
    return c_res, a_res


def paste_tile(col_atlas, shp_atlas, x0, y0, x1, y1, rgb_tile, alpha_tile, shape_tile, pad=8, zero_alpha_pad=False):
    tw, th = x1 - x0 - 2 * pad, y1 - y0 - 2 * pad
    c_r, a_r = resize_rgba(rgb_tile, alpha_tile, tw, th)
    s_u8 = (np.clip(shape_tile, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
    s_r = np.asarray(Image.fromarray(s_u8, 'RGBA').resize((tw, th), Image.LANCZOS), np.float32) / 255.0
    c_pad = np.pad(np.dstack([c_r, a_r]), ((pad, pad), (pad, pad), (0, 0)), mode='edge')
    if zero_alpha_pad:
        c_pad[:pad, :, 3] = c_pad[-pad:, :, 3] = c_pad[:, :pad, 3] = c_pad[:, -pad:, 3] = 0.0
    s_pad = np.pad(s_r, ((pad, pad), (pad, pad), (0, 0)), mode='edge')
    col_atlas[y0:y1, x0:x1] = c_pad
    shp_atlas[y0:y1, x0:x1] = s_pad


def make_navy_door(door01_rgb):
    """Create a 1997 Victorian deep navy-blue door from door_01, keeping white frame & brass untouched."""
    a = door01_rgb.copy()
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    # Dark bottle green painted wood panels: green clearly dominates red and blue, low luminance
    green_paint = (g > r + 0.025) & (g > b + 0.012) & (r < 0.42) & (g < 0.55)
    mask = gaussian_filter(green_paint.astype(np.float32), 1.2)
    lum = 0.28 * r + 0.58 * g + 0.14 * b
    navy = np.stack([lum * 0.52, lum * 0.72, np.clip(lum * 1.48, 0.0, 1.0)], axis=-1)
    out = a * (1.0 - mask[..., None]) + navy * mask[..., None]
    return np.clip(out, 0.0, 1.0).astype(np.float32)


def make_coir_doormat(w=496, h=240):
    """Synthesize a realistic woven brown coconut-coir doormat with subtle dark woven border."""
    rng = np.random.default_rng(199708)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    # Coarse coir fibre weave + bristle speckle
    weave = 0.5 + 0.25 * np.sin(xx * 0.65) * np.sin(yy * 0.55) + 0.25 * np.sin(xx * 1.9 + yy * 0.2)
    bristle = rng.normal(0.0, 0.09, (h, w)).astype(np.float32)
    fine = gaussian_filter(bristle, 0.6)
    coarse = gaussian_filter(rng.normal(0.0, 0.08, (h, w)).astype(np.float32), 5.0)
    # Foot-wear darkening in the centre
    cx, cy = (xx / w - 0.5) * 2.0, (yy / h - 0.5) * 2.0
    wear = np.exp(-(cx * cx * 1.6 + cy * cy * 2.2)) * 0.14
    base = np.array([0.52, 0.37, 0.21], np.float32)[None, None, :]
    col = base * (0.86 + 0.22 * weave + fine + coarse - wear)[..., None]
    # Dark brown woven rubber/dyed coir border
    ex = np.minimum(xx, w - 1 - xx)
    ey = np.minimum(yy, h - 1 - yy)
    border = (ex < 22) | (ey < 18) | ((ex > 28) & (ex < 36) & (ey > 24)) | ((ey > 24) & (ey < 32) & (ex > 28))
    col[border] *= 0.48
    col = np.clip(col, 0.04, 0.92).astype(np.float32)
    shp = make_shape_map(col, bump=2.2, rough=(0.88, 0.98), grain=18, tile=False)
    return col, np.ones((h, w), np.float32), shp


def make_hedge_edge_card(hedge_rgb, seed, is_conifer=False, size=244):
    """Build an organic ragged leaf/twig cluster cutout from the actual privet/conifer hedge photo."""
    rng = np.random.default_rng(seed)
    H, W, _ = hedge_rgb.shape
    crop_sz = 384
    oy = int(rng.integers(0, H - crop_sz))
    ox = int(rng.integers(0, W - crop_sz))
    patch = hedge_rgb[oy:oy + crop_sz, ox:ox + crop_sz]
    c_u8 = (np.clip(patch, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
    rgb_p = np.asarray(Image.fromarray(c_u8, 'RGB').resize((size, size), Image.LANCZOS), np.float32) / 255.0

    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32)
    nx = (xx / (size - 1) - 0.5) * 2.0
    ny = (yy / (size - 1) - 0.5) * 2.0  # -1 top, +1 bottom

    # Build a botanical silhouette of overlapping twigs / leaves, solid near base/centre,
    # ragged protruding sprigs along top and sides.
    mask = np.zeros((size, size), np.float32)
    # Core anchor mound near lower-middle
    core = ((nx / 0.72) ** 2 + ((ny - 0.35) / 0.62) ** 2) < 1.0
    mask[core] = 1.0
    n_lobes = 72 if not is_conifer else 95
    for _ in range(n_lobes):
        ang = rng.uniform(-math.pi * 0.92, -math.pi * 0.08)  # fan upward & outward
        rad = rng.uniform(0.18, 0.86)
        cx = math.cos(ang) * rad * 0.95
        cy = 0.30 + math.sin(ang) * rad * 1.15
        if is_conifer:
            rx = rng.uniform(0.05, 0.12)
            ry = rng.uniform(0.12, 0.24)
        else:
            rx = rng.uniform(0.08, 0.16)
            ry = rng.uniform(0.09, 0.17)
        th = ang + rng.uniform(-0.5, 0.5)
        ct, st = math.cos(th), math.sin(th)
        dx, dy = nx - cx, ny - cy
        u = (dx * ct + dy * st) / rx
        v = (-dx * st + dy * ct) / ry
        lobe = np.clip(1.0 - (u * u + v * v), 0.0, 1.0)
        mask = np.maximum(mask, (lobe > 0.12).astype(np.float32))
    # Modulate edge with high-frequency luminance from the leaf photo so real leaf outlines poke out
    lum = rgb_p @ np.array([0.25, 0.60, 0.15], np.float32)
    edge_band = (gaussian_filter(mask, 3.2) > 0.18) & (mask < 0.9)
    mask[edge_band & (lum > float(np.percentile(lum, 52)))] = 1.0
    # Fade bottom margin slightly out of boundary edges so card never shows a hard box edge
    border = (xx < 6) | (xx > size - 7) | (yy < 6) | (yy > size - 4)
    mask[border] = 0.0
    alpha = np.clip(gaussian_filter(mask, 0.85) * 1.25 - 0.12, 0.0, 1.0).astype(np.float32)
    # Match body brightness & add fresh outer-tip green lift so cards blend seamlessly with hedge mass
    gain_c = 1.28 if is_conifer else 1.22
    tip_lift = np.clip((1.0 - ny) * 0.5, 0.0, 1.0)[..., None] * np.array([0.028, 0.048, 0.014], np.float32)
    rgb_bright = np.clip(rgb_p * gain_c + tip_lift, 0.0, 1.0).astype(np.float32)
    rgb_bled = bleed_rgb(rgb_bright, alpha, thresh=0.70)
    shp = make_shape_map(rgb_bled, bump=0.65, rough=(0.82, 0.96), grain=20, tile=False)
    shp[..., 3] = np.clip(shp[..., 3] * 0.20 + 0.80, 0.90, 1.0)
    return rgb_bled, alpha, shp


def grade_hedge(rgb_arr, target_albedo):
    """Level broad illumination across seamless hedge texture and match Kingsmere linear albedo."""
    a = rgb_arr.copy()
    y = a.mean(2)
    broad = uniform_filter(uniform_filter(y, N_TEX // 5, mode='wrap'), N_TEX // 6, mode='wrap')
    a = a * np.clip(broad.mean() / np.maximum(0.05, broad), 0.78, 1.28)[..., None] ** 0.75
    lin = np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)
    w = np.array([0.213, 0.715, 0.072], np.float32)
    grey = (lin @ w)[..., None]
    c = grey + (lin - grey) * 0.88
    target = np.array(target_albedo, np.float32)
    scale = target / np.maximum(c.mean((0, 1), dtype=np.float64), 1e-4)
    c = np.clip(c * scale.astype(np.float32), 0.004, 0.95)
    out = np.clip(1.055 * np.power(c, 1.0 / 2.4) - 0.055, 0.0, 1.0).astype(np.float32)
    close_seams(out)
    return out


# ---------------------------------------------------------------------------
# Texture refits: street.tex (0 bytes added) and city.tex (+1 layer = 2.8 MB)
# ---------------------------------------------------------------------------
def refit_street_tex(old_path, new_path):
    """Replace layers 93..96 (16 door slots) in street.tex with the crisp new door photos."""
    t0 = time.time()
    raw = bytearray(old_path.read_bytes())
    h = list(struct.unpack_from('<8I', raw))
    magic, side, layers, dirt_n, mips = h[:5]
    if (magic, side, layers, mips) != (0x54525453, 1024, 124, 11):
        raise ValueError(f'Unexpected street.tex header: {h}')

    # 16 door slots (id 0..15 -> layers 93, 94, 95, 96, 2x2 tiles of 512x512):
    door_01_rgb = load_rgb(PIC_ART / 'door_01.png')
    door_02_rgb = load_rgb(PIC_ART / 'door_02.png')
    # Gently lift crushed blacks on gloss-black door_02 so panelling reads crisply in reveal shade
    door_02_rgb = np.clip(door_02_rgb * 0.94 + 0.032, 0.0, 1.0).astype(np.float32)

    slots = [
        (0, door_01_rgb),                                 # Victorian dark bottle green
        (1, door_02_rgb),                                 # Victorian gloss black
        (2, load_rgb(PIC_ART / 'door_03.png')),           # Victorian oxblood red
        (3, load_rgb(PIC_ART / 'door_04.png')),           # 1930s sunburst muted blue
        (4, load_rgb(PIC_ART / 'door_05.png')),           # 1930s varnished oak diamond glass
        (5, load_rgb(PIC_ART / 'door_06.png')),           # Council blue flush wired glass
        (6, load_rgb(PIC_ART / 'door_07.png')),           # 1970s dark brown aluminium
        (7, load_rgb(PIC_ART / 'door_08.png') * 0.91),    # White uPVC fanlight (tamed highlight)
        (8, load_rgb(PIC_ART / 'door_09.png')),           # Sage-green cottage stable
        (9, load_rgb(CX_ART / 'door_10.png')),            # Peeling empty house (rare)
        (10, load_rgb(PIC_ART / 'door_11.png')),          # Pub / grand double mahogany
        (11, load_rgb(PIC_ART / 'door_12.png') * 0.94),   # Cream-white timber + cat flap
        (12, make_navy_door(door_01_rgb)),                # Victorian deep navy blue (1997 classic)
        (13, load_rgb(CX_ART / 'door_14.png')),           # Red steel fire exit (service/works)
        (14, load_rgb(CX_ART / 'door_15.png')),           # Boarded-up plywood (rare empty)
        (15, load_rgb(PIC_ART / 'door_16.png')),          # Church hall / civic double green Gothic
    ]

    pages = [np.zeros((1024, 1024, 4), np.float32) for _ in range(4)]
    for idx, rgb_im in slots:
        p = pages[idx // 4]
        qx, qy = (idx % 2) * 512, ((idx // 2) % 2) * 512
        # Slight brightness balance for dark doors so reveal shadows don't swallow them
        c_r, _ = resize_rgba(np.clip(rgb_im, 0.0, 1.0), np.ones(rgb_im.shape[:2], np.float32), 496, 496)
        rgba = np.dstack([c_r, np.ones((496, 496), np.float32)])
        p[qy:qy + 512, qx:qx + 512] = np.pad(rgba, ((8, 8), (8, 8), (0, 0)), mode='edge')

    encoded = [encode_mips(p, srgb=True, mips=mips) for p in pages]
    at = 32
    for m in range(mips):
        sz = max(1, (side >> m) + 3 >> 2) ** 2 * 16
        for k in range(4):
            layer = 93 + k
            raw[at + layer * sz:at + (layer + 1) * sz] = encoded[k][m]
        at += layers * sz

    new_path.parent.mkdir(parents=True, exist_ok=True)
    tmp = new_path.with_suffix('.tex.new')
    tmp.write_bytes(raw)
    os.replace(tmp, new_path)
    print(f'street.tex refit: 16 doors in layers 93..96, +0 MB ({time.time() - t0:.1f}s)', flush=True)


def refit_city_tex(old_path, new_path, sec):
    """Replace 5 existing object layers (85,86,87,92,93) and add 1 new layer (+2.8 MB max)."""
    t0 = time.time()
    raw = old_path.read_bytes()
    h = list(struct.unpack_from('<8I', raw))
    magic, side, n_old, mips = h[:4]
    if (magic, side, mips) != (0x58455454, 1024, 11):
        raise ValueError(f'Unexpected city.tex header: {h}')

    mt = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8).copy()
    names = sec[b'MATS'].decode().split('\0')
    tail = names[len(mt):]
    names = names[:len(mt)]

    # Look up existing layer numbers by material name (never hardcoded)
    l_privet = int(round(mt[names.index('hedge_privet'), 0]))
    l_conifer = int(round(mt[names.index('hedge_conifer'), 0]))
    l_mesh = int(round(mt[names.index('fence_mesh'), 0]))
    l_sheet_a = int(round(mt[names.index('garage_1'), 0]))
    l_sheet_b = int(round(mt[names.index('garage_2'), 0]))

    if 'obj_sheet_cut' in names:
        l_sheet_c = int(round(mt[names.index('obj_sheet_cut'), 0]))
        n_new = n_old
    else:
        l_sheet_c = n_old
        n_new = n_old + 1
        names.append('obj_sheet_cut')
        row = np.array([float(l_sheet_c), 1.0 / (2.0 * M), 1.0, 0.0, 1.0, 1.0, 1.0, 32769.0], np.float32)
        mt = np.vstack([mt, row[None, :]])

    assert n_new - n_old <= 1, f'city.tex layer budget exceeded: +{n_new - n_old}'
    assert len(names) <= 255 and n_new <= 512

    # Ensure MTAB flags for Sheet A, Sheet B, fence_mesh, Sheet C are 32769 (CUTOUT | WARES)
    for mname in ('fence_mesh', 'garage_1', 'garage_2', 'obj_sheet_cut'):
        idx = names.index(mname)
        mt[idx, 2] = 1.0
        mt[idx, 3] = 0.0
        mt[idx, 4:7] = (1.0, 1.0, 1.0)
        mt[idx, 7] = 32769.0

    # 1. Layer l_privet & l_conifer: seamless clipped British hedges
    privet_raw = load_rgb(PIC_ART / 'hedge_privet.png')
    conifer_raw = load_rgb(PIC_ART / 'hedge_conifer.png')
    privet_rgb = grade_hedge(privet_raw, [0.068, 0.118, 0.044])
    conifer_rgb = grade_hedge(conifer_raw, [0.052, 0.095, 0.038])
    privet_col = np.dstack([privet_rgb, np.ones((N_TEX, N_TEX), np.float32)])
    privet_shp = make_shape_map(privet_rgb, bump=1.55, rough=(0.80, 0.96), grain=40, tile=True)
    close_seams(privet_shp)
    conifer_col = np.dstack([conifer_rgb, np.ones((N_TEX, N_TEX), np.float32)])
    conifer_shp = make_shape_map(conifer_rgb, bump=1.65, rough=(0.82, 0.97), grain=35, tile=True)
    close_seams(conifer_shp)

    # 2. Layer l_mesh: seamless galvanized chain-link mesh (de-magenta'd & bled)
    mesh_c, mesh_a = demagenta(load_rgb(PIC_ART / 'fence_mesh.png'), low=0.08, span=0.35)
    mesh_col = np.dstack([mesh_c, mesh_a])
    mesh_shp = make_shape_map(mesh_c, bump=1.4, rough=(0.38, 0.65), grain=18, tile=True)

    # 3. Sheet A (l_sheet_a): garage_1, garage_2, garage_3, gate_wood
    sa_col = np.zeros((N_TEX, N_TEX, 4), np.float32)
    sa_shp = np.zeros((N_TEX, N_TEX, 4), np.float32)
    for (x0, y0, x1, y1), fname, gain, rough, bump in (
        ((0, 0, 512, 512), 'garage_1.png', 0.92, (0.44, 0.72), 1.6),
        ((512, 0, 1024, 512), 'garage_2.png', 1.12, (0.48, 0.78), 1.6),
        ((0, 512, 512, 1024), 'garage_3.png', 0.98, (0.46, 0.76), 1.5),
        ((512, 512, 1024, 1024), 'gate_wood.png', 1.14, (0.76, 0.94), 1.8),
    ):
        im = np.clip(load_rgb(PIC_ART / fname) * gain, 0.0, 1.0)
        al = np.ones(im.shape[:2], np.float32)
        sh = make_shape_map(im, bump=bump, rough=rough, grain=36, tile=False)
        paste_tile(sa_col, sa_shp, x0, y0, x1, y1, im, al, sh)

    # 4. Sheet B (l_sheet_b): shutter_1, shutter_2, fence_panel, fence_boards
    sb_col = np.zeros((N_TEX, N_TEX, 4), np.float32)
    sb_shp = np.zeros((N_TEX, N_TEX, 4), np.float32)
    for (x0, y0, x1, y1), fname, gain, rough, bump in (
        ((0, 0, 512, 512), 'shutter_1.png', 1.06, (0.50, 0.82), 1.9),
        ((512, 0, 1024, 512), 'shutter_2.png', 1.18, (0.54, 0.86), 1.9),
        ((0, 512, 512, 1024), 'fence_panel.png', 1.04, (0.78, 0.95), 1.7),
        ((512, 512, 1024, 1024), 'fence_boards.png', 1.06, (0.78, 0.95), 1.7),
    ):
        im = np.clip(load_rgb(PIC_ART / fname) * gain, 0.0, 1.0)
        al = np.ones(im.shape[:2], np.float32)
        sh = make_shape_map(im, bump=bump, rough=rough, grain=36, tile=False)
        paste_tile(sb_col, sb_shp, x0, y0, x1, y1, im, al, sh)

    # 5. Sheet C (l_sheet_c, NEW +1 layer): gate_iron, fence_iron, wall_garden, doormat, 4 ragged hedge cards
    sc_col = np.zeros((N_TEX, N_TEX, 4), np.float32)
    sc_shp = np.zeros((N_TEX, N_TEX, 4), np.float32)
    # gate_iron (top-left, magenta alpha)
    gi_c, gi_a = demagenta(load_rgb(PIC_ART / 'gate_iron.png'), low=0.09, span=0.36)
    gi_s = make_shape_map(gi_c, bump=1.5, rough=(0.38, 0.68), grain=22, tile=False)
    paste_tile(sc_col, sc_shp, 0, 0, 512, 512, gi_c, gi_a, gi_s, pad=8, zero_alpha_pad=True)
    # fence_iron (top-right, magenta alpha)
    fi_c, fi_a = demagenta(load_rgb(PIC_ART / 'fence_iron.png'), low=0.09, span=0.36)
    fi_s = make_shape_map(fi_c, bump=1.5, rough=(0.38, 0.68), grain=22, tile=False)
    paste_tile(sc_col, sc_shp, 512, 0, 1024, 512, fi_c, fi_a, fi_s, pad=8, zero_alpha_pad=True)
    # wall_garden (bottom-left top half, opaque red-brick + concrete coping)
    wg_c = np.clip(load_rgb(PIC_ART / 'wall_garden.png') * 1.05, 0.0, 1.0)
    wg_s = make_shape_map(wg_c, bump=1.8, rough=(0.76, 0.95), grain=32, tile=False)
    paste_tile(sc_col, sc_shp, 0, 512, 512, 768, wg_c, np.ones(wg_c.shape[:2], np.float32), wg_s, pad=8)
    # coir doormat (bottom-left bottom half, opaque)
    dm_c, dm_a, dm_s = make_coir_doormat()
    paste_tile(sc_col, sc_shp, 0, 768, 512, 1024, dm_c, dm_a, dm_s, pad=8)
    # 4 ragged hedge edge cutout cards (bottom-right 512x512 -> 2x2 of 256x256)
    for (x0, y0, x1, y1), src_rgb, sd, is_con in (
        ((512, 512, 768, 768), privet_rgb, 101, False),
        ((768, 512, 1024, 768), privet_rgb, 202, False),
        ((512, 768, 768, 1024), conifer_rgb, 303, True),
        ((768, 768, 1024, 1024), conifer_rgb, 404, True),
    ):
        lc, la, ls = make_hedge_edge_card(src_rgb, sd, is_conifer=is_con, size=244)
        paste_tile(sc_col, sc_shp, x0, y0, x1, y1, lc, la, ls, pad=6, zero_alpha_pad=True)

    updates = {
        l_privet: (privet_col, privet_shp, 0.0),
        l_conifer: (conifer_col, conifer_shp, 0.0),
        l_mesh: (mesh_col, mesh_shp, 0.65),
        l_sheet_a: (sa_col, sa_shp, 0.0),
        l_sheet_b: (sb_col, sb_shp, 0.0),
        l_sheet_c: (sc_col, sc_shp, 0.45),
    }

    enc_col = {l: encode_mips(c, srgb=True, mips=mips, cutout_boost=b) for l, (c, _, b) in updates.items()}
    enc_shp = {l: encode_mips(s, srgb=False, mips=mips, cutout_boost=0.0) for l, (_, s, _) in updates.items()}

    out = []
    at = 32
    for enc in (enc_col, enc_shp):
        for m in range(mips):
            sz = max(1, (side >> m) + 3 >> 2) ** 2 * 16
            for l in range(n_new):
                if l in enc:
                    out.append(enc[l][m])
                else:
                    out.append(raw[at + l * sz:at + (l + 1) * sz])
            at += n_old * sz
    tail_bytes = raw[at:]
    h[2] = n_new
    payload = struct.pack('<8I', *h) + b''.join(out) + tail_bytes
    if len(payload) > 330000000:
        raise ValueError(f'city.tex exceeds 330 MB: {len(payload)}')

    new_path.parent.mkdir(parents=True, exist_ok=True)
    tmp = new_path.with_suffix('.tex.new')
    tmp.write_bytes(payload)
    os.replace(tmp, new_path)

    sec[b'MTAB'] = mt.astype('<f4').tobytes()
    sec[b'MATS'] = '\0'.join(names + tail).encode()
    print(f'city.tex refit: {n_old} -> {n_new} layers (+{n_new - n_old}), '
          f'{len(payload) / 1048576:.1f} MB ({time.time() - t0:.1f}s)', flush=True)
    return {
        'hedge_privet': names.index('hedge_privet'),
        'hedge_conifer': names.index('hedge_conifer'),
        'fence_mesh': names.index('fence_mesh'),
        'sheet_a': names.index('garage_1'),
        'sheet_b': names.index('garage_2'),
        'sheet_c': names.index('obj_sheet_cut'),
    }


# ---------------------------------------------------------------------------
# Facade module rebuilds: house_door (10-12 cm reveal, 95x30x18 cm stone step),
# garage & mill_door (clean 12 cm reveal backing for photographic panels).
# ---------------------------------------------------------------------------
def build_house_door_module(fine):
    """Victorian/terrace house doorway: 12 cm reveal, worn 95x30x18 cm stone step, no cloned scraper."""
    w, h = 1280.0, 1536.0
    m = Mesh()
    dw, dh = 430.0, 980.0
    y0 = 78.0                  # 18.0 cm step height!
    top = y0 + dh + 224.0      # 1282 (leaves arch + voussoir cleanly inside 1536)
    rise = 148.0
    reveal = 52.0              # 12.0 cm reveal!
    facade.wall(m, w, h, dw + 56.0, 0.0, top, rise, fine, reveal)
    # Recessed fallback door leaf at z = -56 (behind our photographic plate at z = -48)
    z = -56.0
    m.rect(-dw / 2 - 28.0, 0.0, dw / 2 + 28.0, top, z - 4.0, PAINT, 0.58)
    m.box(-dw / 2, y0, z - 8.0, dw / 2, y0 + dh, z, PAINT, 'b')
    # Outer jamb frame & transom bar
    for x in (-dw / 2 - 28.0, dw / 2):
        m.box(x, y0, z - 6.0, x + 28.0, top - rise, z + 14.0, FRAME, 'b')
    m.box(-dw / 2 - 28.0, y0 + dh, z - 6.0, dw / 2 + 28.0, y0 + dh + 32.0, z + 18.0, FRAME, 'b')
    # Glazed semicircular fanlight
    head = facade._arc(dw + 56.0, top, rise, 10 if fine else 4)
    pts = [(-dw / 2 - 28.0, y0 + dh + 32.0, z + 2.0), (dw / 2 + 28.0, y0 + dh + 32.0, z + 2.0)] + [
        (x, y, z + 2.0) for x, y in head[::-1]
    ]
    m.poly(pts, 'glass', uv=[(x / w + 0.5, y / h) for x, y, _ in pts])
    if fine:
        for a in (45, 90, 135):
            c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
            y = y0 + dh + 32.0
            m.tube([(0.0, y, z + 6.0), (c * 195.0, y + s * 195.0, z + 6.0)], 4.5, FRAME, 4)
        # Discreet brass bell push beside the door (NO automatic scraper on every house!)
        bx, by = dw / 2 + 165.0, y0 + 480.0
        facade.field(m, bx - 19.0, by - 31.0, bx + 19.0, by + 31.0, 0.0, 5.5, 'gilt')
        m.tube([(bx, by, 5.5), (bx, by, 13.0)], [11.0, 9.5], 'rubber', 7)
        m.tube([(bx, by, 13.0), (bx, by, 18.5)], [7.0, 6.0], 'faience', 7)
        facade.air_brick(m, -dw / 2 - 198.0)
        for s in (-1, 1):
            facade.stile(m, s * (dw / 2 + 48.0), 20.0, y0, top - rise, 0.0, 28.0, TRIM)
    # Worn stone doorstep: 95 x 30 x 18 cm (412 x 130 x 78 units), slightly dished in middle!
    sw = 216.0     # 432 units = 99.5 cm (spans the 95 cm step + frame bedding cleanly)
    sd = 130.0     # 30.0 cm forward projection
    sh = 78.0      # 18.0 cm high
    if fine:
        # Grounded skirt base under step so sloping pavements never show a gap
        m.box(-sw, -48.0, -reveal, sw, 0.0, sd - 4.0, 'yorkstone', 'u', ao=0.72)
        # Main bullnose body + subtly dished centre tread (worn by 100 years of boots)
        m.box(-sw, 0.0, -reveal, sw, sh - 6.0, sd, 'yorkstone', 'bd', bevel=5.0, ao=0.92)
        xs = np.linspace(-sw + 4.0, sw - 4.0, 7)
        # Dip 7 units (~1.6 cm) in the centre of the nosing
        dip = 7.0 * np.cos(xs / sw * (math.pi * 0.5)) ** 2
        for i in range(len(xs) - 1):
            x0_, x1_ = xs[i], xs[i + 1]
            y_b0, y_b1 = sh - dip[i] * 0.35, sh - dip[i + 1] * 0.35
            y_f0, y_f1 = sh - dip[i], sh - dip[i + 1]
            m.poly([(x0_, y_f0, sd - 4.0), (x1_, y_f1, sd - 4.0),
                    (x1_, y_b1, -reveal), (x0_, y_b0, -reveal)], 'yorkstone',
                   ao=[0.88, 0.88, 0.72, 0.72])
            m.poly([(x0_, sh - 6.0, sd), (x1_, sh - 6.0, sd),
                    (x1_, y_f1, sd - 4.0), (x0_, y_f0, sd - 4.0)], 'yorkstone', ao=0.94)
    else:
        m.box(-sw, -16.0, -reveal, sw, sh, sd, 'yorkstone', 'bd', ao=0.88)
    facade.surround(m, dw + 56.0, y0, top, 'voussoir', fine, rise)
    return m


def build_garage_module(w, h, kind):
    """Clean 13 cm recessed masonry opening for photographic garage doors, shutters & yard gates."""
    def make(fine):
        m = Mesh()
        ow = w - 240.0
        y1 = h - (310.0 if kind == 'roller' else 290.0)
        facade.wall(m, w, h, ow, 0.0, y1, 0.0, fine, 62.0)
        # Dark recessed backing well behind our photographic prop (z = -60 vs prop at -46)
        back_m = 'corrugated' if kind == 'roller' else 'planks'
        m.rect(-ow / 2, 0.0, ow / 2, y1, -60.0, back_m, [0.55, 0.55, 0.85, 0.85])
        m.box(-ow / 2 - 55.0, y1, -18.0, ow / 2 + 55.0, y1 + 125.0, 16.0,
              'steel' if kind == 'roller' else TRIM, 'b')
        for sx in (-1, 1):
            x = sx * ow / 2 + 28.0 * sx
            m.box(x - 30.0, 0.0, 0.0, x + 30.0, 310.0, 38.0, 'granite', 'bd', bevel=6.0 if fine else 0.0)
        return m
    return make


# ---------------------------------------------------------------------------
# Kit-based photographic prop builders (in metres: +z out towards street)
# ---------------------------------------------------------------------------
IRON = ('metal', rgb(42, 46, 46))
IRON_DARK = ('metal', rgb(28, 30, 32))
STEEL_GALV = ('steel', rgb(156, 160, 162))
WOOD_WEATHER = ('wood', rgb(118, 96, 74))
WOOD_DARK = ('wood', rgb(74, 56, 40))
CONCRETE_CAP = ('concrete', rgb(174, 170, 162))
BRICK_PIER = ('brick_red', rgb(154, 78, 56))
YORK = ('yorkstone', rgb(186, 178, 162))
MILK_WHITE = ('gloss', rgb(232, 232, 226))
FOIL_SILVER = ('chrome', rgb(206, 210, 214))
FOIL_RED = ('gloss', rgb(176, 36, 32))
FOIL_GOLD = ('gilt', rgb(224, 178, 54))


def _new_kit(fine, seed):
    return kit.Kit(fine, seed)


def _brick_pier_box(k, x0, y0, z0, x1, y1, z1, mat_c, u_span=0.17, v_frac=0.80):
    """Build a brick pier or dwarf wall textured directly from wall_garden.png's brickwork
    so piers, gate pillars and low walls match 100% in brick tone and 22.5x7.5 cm course scale."""
    u0, v0, u1, v1 = UV_WALL_GARDEN
    du = (u1 - u0) * u_span
    dv = (v1 - v0) * v_frac
    uv_f = [(u0, v0), (u0 + du, v0), (u0 + du, v0 + dv), (u0, v0 + dv)]
    u_s = u0 + (u1 - u0) * 0.22
    uv_s = [(u_s, v0), (min(u1, u_s + du), v0), (min(u1, u_s + du), v0 + dv), (u_s, v0 + dv)]
    k.quads([
        [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)],  # +z front
        [(x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)],  # -z back
        [(x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)],  # +x right
        [(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)],  # -x left
    ], mat_c, uv=[uv_f, uv_f, uv_s, uv_s], ao=[0.78, 0.78, 1.0, 1.0])


def make_hedge_model(species, style, fine, mats, width=2.36):
    """Organic hedge with non-level hand-trimmed top and two-sided ragged leaf-tuft edge cards."""
    k = _new_kit(fine, 500 + style * 37 + (11 if species == 'conifer' else 0))
    rng = k.r
    mat_body = mats['hedge_conifer'] if species == 'conifer' else mats['hedge_privet']
    mat_cut = mats['sheet_c']
    leaf_uvs = (UV_LEAF_CONIFER_0, UV_LEAF_CONIFER_1) if species == 'conifer' else (UV_LEAF_PRIVET_0, UV_LEAF_PRIVET_1)

    h_base = (1.44 if species == 'conifer' else 1.00) + 0.14 * style
    depth = 0.68 if species == 'conifer' else 0.62
    n_seg = 7 if fine else 3
    xs = np.linspace(-width / 2.0, width / 2.0, n_seg + 1)

    # Hand-trimmed non-level top wave (+-9 to +-14 cm variation along length!)
    phase = rng.uniform(0.0, math.tau)
    amp1 = 0.125 if species == 'conifer' else 0.095
    amp2 = 0.055 if species == 'conifer' else 0.042
    tilt = rng.uniform(-0.062, 0.062)
    t_norm = np.linspace(-1.0, 1.0, n_seg + 1)
    top_h = h_base + tilt * t_norm + amp1 * np.sin(phase + t_norm * 2.5) + amp2 * np.cos(phase * 1.7 - t_norm * 5.3)
    sway_z = 0.038 * np.sin(phase * 0.9 + t_norm * 3.1)
    half_d = depth * 0.5 * (1.0 + 0.08 * np.sin(phase + t_norm * 4.2))

    # Build continuous organic lofted body (slightly battered narrower at foot, rounded shoulder)
    prof_rows = []
    for i in range(n_seg + 1):
        x = xs[i]
        ht = top_h[i]
        hd = half_d[i]
        sz = sway_z[i]
        ring = [
            (x, -0.06, sz - hd * 0.86),
            (x, ht * 0.76, sz - hd),
            (x, ht - 0.05, sz - hd * 0.60),
            (x, ht + rng.uniform(-0.025, 0.03), sz),
            (x, ht - 0.05, sz + hd * 0.60),
            (x, ht * 0.76, sz + hd),
            (x, -0.06, sz + hd * 0.86),
        ]
        prof_rows.append(ring)
    grid = np.array(prof_rows, float)
    ao = np.tile(np.array([0.55, 0.84, 0.96, 1.0, 0.96, 0.84, 0.55]), (n_seg + 1, 1))
    k.sheet(grid, mat_body, flip=True, smooth=True, ao=ao)
    # Close both ends
    for end_i, flip_e in ((0, True), (n_seg, False)):
        pts = list(grid[end_i])
        k.poly(pts[::-1] if flip_e else pts, mat_body, ao=0.76)

    # Ragged silhouette: two-sided leaf-tuft cards along top crest and upper shoulders!
    # Tilted gently UPWARD so they catch sky & sun instead of dipping into ground shadow.
    n_cards = (22 if fine else 6)
    for i in range(n_cards):
        u_t = (i + rng.uniform(0.12, 0.88)) / n_cards
        x = -width * 0.49 + u_t * width * 0.98
        ht = float(np.interp(x, xs, top_h))
        hd = float(np.interp(x, xs, half_d))
        sz = float(np.interp(x, xs, sway_z))
        cw = rng.uniform(0.24, 0.36) if species == 'conifer' else rng.uniform(0.28, 0.44)
        ch = rng.uniform(0.20, 0.31) if species == 'conifer' else rng.uniform(0.24, 0.38)
        uv_q = quad_uv(leaf_uvs[i % 2])
        if i % 3 != 2:
            # Top-crest ragged protruding leaf shoots (clearly breaks the skyline!)
            cy = ht - ch * 0.42
            cz = sz + rng.uniform(-hd * 0.58, hd * 0.58)
            yaw = rng.uniform(-70.0, 70.0)
            tilt_c = rng.uniform(-24.0, -6.0)
        else:
            # Upper shoulder / end ragged edge sprigs (tilted upward to catch sky!)
            side = 1.0 if ((i // 3) % 2 == 0) else -1.0
            cy = rng.uniform(ht * 0.62, ht * 0.86)
            cz = sz + side * (hd * 0.78)
            yaw = rng.uniform(-38.0, 38.0) + (0.0 if side > 0 else 180.0)
            tilt_c = -rng.uniform(16.0, 34.0)
        with k.at(x, cy, cz, turn=yaw, tilt=tilt_c):
            k.quads([[(-cw * 0.5, 0.0, 0.0), (cw * 0.5, 0.0, 0.0),
                      (cw * 0.5, ch, 0.0), (-cw * 0.5, ch, 0.0)]],
                    mat_cut, uv=[uv_q], two=True, ao=[0.90, 0.90, 1.0, 1.0])
    return k


def make_wall_garden_model(style, fine, mats, width=2.36):
    """Low red-brick garden wall (wall_garden.png at exact 9-brick x 11-course scale) + piers & coping."""
    k = _new_kit(fine, 600 + style)
    h = 0.90 + 0.06 * style
    pier_w = 0.34
    panel_w = width - pier_w        # 2.02 m -> exact 9 bricks * 0.225 m!
    thick = 0.23
    mat_c = mats['sheet_c']
    uv_q = quad_uv(UV_WALL_GARDEN)
    # Photographed brick wall + concrete coping on BOTH front and back faces!
    k.quads([
        [(-panel_w / 2, 0.0, thick / 2), (panel_w / 2, 0.0, thick / 2),
         (panel_w / 2, h, thick / 2), (-panel_w / 2, h, thick / 2)],
        [(panel_w / 2, 0.0, -thick / 2), (-panel_w / 2, 0.0, -thick / 2),
         (-panel_w / 2, h, -thick / 2), (panel_w / 2, h, -thick / 2)],
    ], mat_c, uv=[uv_q, uv_q], ao=[0.78, 0.78, 1.0, 1.0])
    # Solid ground apron & weathered concrete coping slab on top
    k.box(-width / 2, -0.08, -thick / 2, width / 2, 0.01, thick / 2, 'brick_dark', 'u')
    k.box(-panel_w / 2 - 0.01, h - 0.075, -thick / 2 - 0.03, panel_w / 2 + 0.01, h + 0.01, thick / 2 + 0.03,
          CONCRETE_CAP, 'd', bevel=0.012 if fine else 0.0)
    # Matching photographic brick piers at both ends!
    for sx in (-1, 1):
        px = sx * (width / 2 - pier_w * 0.5)
        _brick_pier_box(k, px - pier_w * 0.5, -0.07, -0.17, px + pier_w * 0.5, h + 0.14, 0.17, mat_c)
        k.box(px - pier_w * 0.5 - 0.03, h + 0.14, -0.20, px + pier_w * 0.5 + 0.03, h + 0.22, 0.20,
              CONCRETE_CAP, 'd', bevel=0.014 if fine else 0.0)
    return k


def make_fence_iron_model(style, fine, mats, width=2.36):
    """Victorian fleur-de-lis wrought-iron railings (fence_iron.png two-sided alpha cutout) on plinth."""
    k = _new_kit(fine, 620 + style)
    mat_c = mats['sheet_c']
    uv_q = quad_uv(UV_FENCE_IRON)
    # Style 0: low matching brick dwarf wall (0.34 m) + iron railings (0.94 m) = 1.28 m
    # Style 1: weathered stone kerb (0.16 m) + taller iron railings (1.12 m) = 1.28 m
    plinth_h = 0.34 if style == 0 else 0.16
    rail_h = 0.96 if style == 0 else 1.12
    if style == 0:
        _brick_pier_box(k, -width / 2, -0.06, -0.12, width / 2, plinth_h - 0.05, 0.12, mat_c, u_span=0.98, v_frac=0.35)
        k.box(-width / 2, plinth_h - 0.05, -0.14, width / 2, plinth_h, 0.14, CONCRETE_CAP, 'd')
    else:
        k.box(-width / 2, -0.06, -0.11, width / 2, plinth_h, 0.11, YORK, 'd')
    # Solid cast-iron end standards
    for sx in (-1, 1):
        px = sx * (width / 2 - 0.03)
        k.box(px - 0.03, plinth_h - 0.02, -0.03, px + 0.03, plinth_h + rail_h + 0.04, 0.03, IRON_DARK)
    # Two-sided alpha-cutout wrought-iron panel!
    k.quads([
        [(-width / 2 + 0.03, plinth_h, 0.0), (width / 2 - 0.03, plinth_h, 0.0),
         (width / 2 - 0.03, plinth_h + rail_h, 0.0), (-width / 2 + 0.03, plinth_h + rail_h, 0.0)]
    ], mat_c, uv=[uv_q], two=True, ao=[0.84, 0.84, 1.0, 1.0])
    return k


def make_fence_timber_model(kind, height, fine, mats, width=2.36):
    """Photographed larch-lap (fence_panel.png) or close-board (fence_boards.png) timber fence."""
    k = _new_kit(fine, 640 + (1 if kind == 'boards' else 0) + int(height * 10))
    mat_b = mats['sheet_b']
    uv_rect = UV_FENCE_BOARDS if kind == 'boards' else UV_FENCE_PANEL
    # For low front fences (~1.18 m), crop cleanly from the lower 68% of the 1.8m photo so boards stay true scale!
    if height < 1.4:
        u0, v0, u1, v1 = uv_rect
        uv_rect = (u0, v0, u1, v0 + (v1 - v0) * (height / 1.80))
    uv_q = quad_uv(uv_rect)
    post_w = 0.10
    pw = width - post_w
    thick = 0.038
    # Front and back photographic timber faces
    k.quads([
        [(-pw / 2, 0.0, thick / 2), (pw / 2, 0.0, thick / 2), (pw / 2, height, thick / 2), (-pw / 2, height, thick / 2)],
        [(pw / 2, 0.0, -thick / 2), (-pw / 2, 0.0, -thick / 2), (-pw / 2, height, -thick / 2), (pw / 2, height, -thick / 2)],
    ], mat_b, uv=[uv_q, uv_q], ao=[0.74, 0.74, 1.0, 1.0])
    # Top capping rail & concrete/timber posts
    k.box(-pw / 2, height - 0.02, -thick / 2 - 0.015, pw / 2, height + 0.025, thick / 2 + 0.015, WOOD_WEATHER)
    post_mat = CONCRETE_CAP if kind == 'panel' and height > 1.4 else WOOD_WEATHER
    for sx in (-1, 1):
        px = sx * (width / 2 - post_w * 0.5)
        k.box(px - post_w * 0.5, -0.07, -0.055, px + post_w * 0.5, height + 0.06, 0.055, post_mat, 'd')
    return k


def make_fence_mesh_model(height, fine, mats, width=2.36):
    """Galvanized chain-link fence (fence_mesh.png two-sided cutout) on tubular steel posts."""
    k = _new_kit(fine, 660 + int(height * 10))
    mat_m = mats['fence_mesh']
    for sx in (-1, 1):
        px = sx * (width / 2 - 0.03)
        k.lathe([(0.026, -0.06), (0.026, height + 0.04), (0.0, height + 0.06)], 6 if fine else 4, STEEL_GALV, (px, 0.0, 0.0))
    for y in (0.08, height * 0.5, height - 0.04):
        k.box(-width / 2 + 0.03, y - 0.01, -0.01, width / 2 - 0.03, y + 0.01, 0.01, STEEL_GALV)
    # Chain-link is 1.0 x 1.0 m xy-seamless! Tile UV by (width, height)
    uv_tile = [(0.0, 0.0), (width, 0.0), (width, height), (0.0, height)]
    k.quads([[(-width / 2 + 0.03, 0.04, 0.0), (width / 2 - 0.03, 0.04, 0.0),
              (width / 2 - 0.03, height, 0.0), (-width / 2 + 0.03, height, 0.0)]],
            mat_m, uv=[uv_tile], two=True, ao=[0.85, 0.85, 1.0, 1.0])
    return k


def make_gate_iron_model(ajar_deg, fine, mats, width=2.36, height=1.35):
    """Victorian double wrought-iron gate (gate_iron.png two-sided alpha cutout) between brick piers."""
    k = _new_kit(fine, 680 + int(ajar_deg))
    mat_c = mats['sheet_c']
    pier_w = 0.34
    open_w = width - 2.0 * pier_w
    leaf_w = open_w * 0.5
    u0, v0, u1, v1 = UV_GATE_IRON
    um = 0.5 * (u0 + u1)
    # Flanking matching photographic brick piers with stone caps
    for sx in (-1, 1):
        px = sx * (width / 2 - pier_w * 0.5)
        _brick_pier_box(k, px - pier_w * 0.5, -0.07, -0.17, px + pier_w * 0.5, height + 0.08, 0.17, mat_c)
        k.box(px - pier_w * 0.5 - 0.03, height + 0.08, -0.20, px + pier_w * 0.5 + 0.03, height + 0.17, 0.20,
              CONCRETE_CAP, 'd', bevel=0.014 if fine else 0.0)
    # Left leaf (closed) + Right leaf (optionally standing ajar inward!)
    uv_left = [(u0, v0), (um, v0), (um, v1), (u0, v1)]
    uv_right = [(um, v0), (u1, v0), (u1, v1), (um, v1)]
    k.quads([[(-open_w / 2, 0.04, 0.0), (0.0, 0.04, 0.0), (0.0, height, 0.0), (-open_w / 2, height, 0.0)]],
            mat_c, uv=[uv_left], two=True)
    with k.at(open_w / 2, 0.0, 0.0, turn=ajar_deg):
        k.quads([[(-leaf_w, 0.04, 0.0), (0.0, 0.04, 0.0), (0.0, height, 0.0), (-leaf_w, height, 0.0)]],
                mat_c, uv=[uv_right], two=True)
    return k


def make_gate_wood_model(ajar_deg, fine, mats, width=2.36, height=1.28):
    """Weathered timber garden/yard gate (gate_wood.png) between piers/posts, optional ajar leaf."""
    k = _new_kit(fine, 700 + int(ajar_deg))
    mat_a = mats['sheet_a']
    pier_w = 0.28 if width > 2.0 else 0.24
    open_w = width - 2.0 * pier_w
    leaf_w = open_w * 0.5
    u0, v0, u1, v1 = UV_GATE_WOOD
    um = 0.5 * (u0 + u1)
    thick = 0.045
    mat_c = mats['sheet_c']
    for sx in (-1, 1):
        px = sx * (width / 2 - pier_w * 0.5)
        _brick_pier_box(k, px - pier_w * 0.5, -0.07, -0.14, px + pier_w * 0.5, height + 0.06, 0.14, mat_c)
        k.box(px - pier_w * 0.5 - 0.025, height + 0.06, -0.165, px + pier_w * 0.5 + 0.025, height + 0.14, 0.165,
              CONCRETE_CAP, 'd')
    uv_l = [(u0, v0), (um, v0), (um, v1), (u0, v1)]
    uv_r = [(um, v0), (u1, v0), (u1, v1), (um, v1)]
    # Left leaf (two-sided wood board)
    k.quads([
        [(-open_w / 2, 0.04, thick / 2), (0.0, 0.04, thick / 2), (0.0, height, thick / 2), (-open_w / 2, height, thick / 2)],
        [(0.0, 0.04, -thick / 2), (-open_w / 2, 0.04, -thick / 2), (-open_w / 2, height, -thick / 2), (0.0, height, -thick / 2)],
    ], mat_a, uv=[uv_l, uv_l])
    k.box(-open_w / 2, height - 0.02, -thick / 2, 0.0, height + 0.015, thick / 2, WOOD_WEATHER)
    # Right leaf (swings ajar if ajar_deg != 0)
    with k.at(open_w / 2, 0.0, 0.0, turn=ajar_deg):
        k.quads([
            [(-leaf_w, 0.04, thick / 2), (0.0, 0.04, thick / 2), (0.0, height, thick / 2), (-leaf_w, height, thick / 2)],
            [(0.0, 0.04, -thick / 2), (-leaf_w, 0.04, -thick / 2), (-leaf_w, height, -thick / 2), (0.0, height, -thick / 2)],
        ], mat_a, uv=[uv_r, uv_r])
        k.box(-leaf_w, height - 0.02, -thick / 2, 0.0, height + 0.015, thick / 2, WOOD_WEATHER)
    return k


def make_greens_garden_gate_model(fine, mats):
    """Upgrade the 168 suburban greens_garden_gate props with real photographed wood/iron gate ajar."""
    return make_gate_wood_model(ajar_deg=22.0, fine=fine, mats=mats, width=1.64, height=0.98)


def make_greens_garage_row_model(fine, mats, n=6):
    """Upgrade council lock-up garage rows with recessed photographed garage_1/2/3 doors."""
    k = _new_kit(fine, 740)
    w = 2.6 * n
    mat_a = mats['sheet_a']
    uvs = [UV_GARAGE_1, UV_GARAGE_2, UV_GARAGE_3, UV_GARAGE_1, UV_GARAGE_3, UV_GARAGE_2]
    # Back, roof, side walls & dividing piers (brick_stock, recessed 12 cm bays!)
    k.box(0.0, -0.05, -5.5, w, 2.34, -0.14, ('brick_stock', rgb(162, 142, 112)), 'd')
    k.box(-0.10, 2.34, -5.6, w + 0.10, 2.50, 0.14, ('felt', rgb(52, 52, 56)))
    k.box(-0.10, 2.28, 0.10, w + 0.10, 2.38, 0.15, WOOD_DARK)  # fascia board
    for i in range(n + 1):
        px = 2.6 * i
        pw = 0.20 if i in (0, n) else 0.18
        k.box(px - pw / 2, -0.05, -0.16, px + pw / 2, 2.34, 0.02, ('brick_stock', rgb(156, 136, 108)), 'd')
    for i in range(n):
        x0, x1 = 2.6 * i + 0.12, 2.6 * (i + 1) - 0.12
        # Concrete lintel above each lock-up
        k.box(x0 - 0.04, 2.08, -0.14, x1 + 0.04, 2.24, 0.04, CONCRETE_CAP)
        # Timber/steel outer frame inside reveal
        for sx in (x0, x1 - 0.06):
            k.box(sx, 0.0, -0.14, sx + 0.06, 2.08, -0.06, WOOD_DARK)
        k.box(x0, 2.02, -0.14, x1, 2.08, -0.06, WOOD_DARK)
        # Photographed garage door recessed 11 cm (-0.11 m)
        uv_q = quad_uv(uvs[i % len(uvs)])
        k.quads([[(x0 + 0.04, 0.02, -0.10), (x1 - 0.04, 0.02, -0.10),
                  (x1 - 0.04, 2.04, -0.10), (x0 + 0.04, 2.04, -0.10)]],
                mat_a, uv=[uv_q], ao=[0.82, 0.82, 0.96, 0.96])
        if fine:
            k.letters(str(i + 1), 0.5 * (x0 + x1), 2.10, 0.042, 0.11, ('gloss', rgb(232, 228, 218)), deep=0.004, lift=0.002)
    return k


def make_opening_panel_model(kind, wide, fine, mats):
    """Recessed photographed garage door / roller shutter / timber yard gate for facade openings.
    Local origin at bottom-centre of opening on wall plane (z=0), panel sits at z = -0.105 m (10.5 cm reveal!)."""
    k = _new_kit(fine, 760 + hash(kind) % 97 + (1 if wide else 0))
    # Nominal sizes matching facade garage (2048x1792 -> opening 1808x1482 = 4.17x3.41m)
    # and mill_door (1280x1536 -> opening 1040x1246 = 2.40x2.87m)
    w = 4.16 if wide else 2.40
    h = 3.40 if wide else 2.86
    z_face = -0.105        # 10.5 cm inside the masonry reveal!
    if kind.startswith('garage_'):
        mat = mats['sheet_a']
        uv_r = {'garage_1': UV_GARAGE_1, 'garage_2': UV_GARAGE_2, 'garage_3': UV_GARAGE_3}[kind]
        frame_m = WOOD_DARK
        is_shutter = False
    elif kind == 'yard_gate':
        mat = mats['sheet_a']
        uv_r = UV_GATE_WOOD
        frame_m = WOOD_DARK
        is_shutter = False
    else:
        mat = mats['sheet_b']
        uv_r = UV_SHUTTER_1 if kind == 'shutter_1' else UV_SHUTTER_2
        frame_m = IRON_DARK
        is_shutter = True

    # Wide side cheek trims tucked inside wall jambs so uneven opening ratios NEVER expose backing gaps
    fw = 0.085
    cheek = 0.24
    k.box(-w / 2 - cheek, 0.0, -0.145, -w / 2 + fw, h + 0.08, -0.055, frame_m)
    k.box(w / 2 - fw, 0.0, -0.145, w / 2 + cheek, h + 0.08, -0.055, frame_m)
    if is_shutter:
        # Rolled shutter box housing at top of opening
        k.box(-w / 2 - cheek, h - 0.30, -0.145, w / 2 + cheek, h + 0.08, 0.02, IRON_DARK if kind == 'shutter_2' else STEEL_GALV)
        ph = h - 0.28
    else:
        k.box(-w / 2 - cheek, h - 0.09, -0.145, w / 2 + cheek, h + 0.08, -0.055, frame_m)
        ph = h - 0.08
    uv_q = quad_uv(uv_r)
    k.quads([[(-w / 2 + fw * 0.6, 0.0, z_face), (w / 2 - fw * 0.6, 0.0, z_face),
              (w / 2 - fw * 0.6, ph, z_face), (-w / 2 + fw * 0.6, ph, z_face)]],
            mat, uv=[uv_q], ao=[0.80, 0.80, 0.94, 0.94])
    return k


def make_shop_shutter_model(style, fine, mats):
    """Rolled-down security shutter over a closed side-street shopfront (nominal 4.0 x 3.1 m)."""
    k = _new_kit(fine, 810 + style)
    w, h = 3.90, 3.05
    mat = mats['sheet_b']
    uv_q = quad_uv(UV_SHUTTER_1 if style == 0 else UV_SHUTTER_2)
    box_m = STEEL_GALV if style == 0 else IRON_DARK
    # Shutter roller housing box mounted right under fascia, guide channels on pilasters
    k.box(-w / 2 - 0.06, h - 0.30, -0.04, w / 2 + 0.06, h + 0.02, 0.24, box_m)
    for sx in (-1, 1):
        x = sx * (w / 2 + 0.02)
        k.box(x - 0.04, 0.0, -0.02, x + 0.04, h - 0.28, 0.14, box_m)
    k.quads([[(-w / 2, 0.02, 0.09), (w / 2, 0.02, 0.09), (w / 2, h - 0.28, 0.09), (-w / 2, h - 0.28, 0.09)]],
            mat, uv=[uv_q], ao=[0.82, 0.82, 0.96, 0.96])
    # Heavy bottom T-bar & padlock hasps
    k.box(-w / 2, 0.0, 0.07, w / 2, 0.055, 0.125, IRON_DARK)
    return k


def make_doormat_model(fine, mats):
    """Woven natural brown coir door mat (70 x 45 x 2.4 cm)."""
    k = _new_kit(fine, 840)
    w, d, h = 0.70, 0.45, 0.024
    mat_c = mats['sheet_c']
    uv_q = quad_uv(UV_DOORMAT)
    k.box(-w / 2, 0.0, -d / 2, w / 2, h - 0.002, d / 2, ('rubber', rgb(62, 44, 28)), 'du')
    k.quads([[(-w / 2, h, d / 2), (w / 2, h, d / 2), (w / 2, h, -d / 2), (-w / 2, h, -d / 2)]],
            mat_c, uv=[uv_q], ao=[0.86, 0.86, 0.86, 0.86])
    return k


def make_milk_holder_model(style, fine, mats):
    """1997 British wire-frame 4-bottle doorstep milk bottle carrier with 2-3 glass milk bottles."""
    k = _new_kit(fine, 850 + style)
    # Wire basket carrier (20 x 20 x 19 cm, looped wire handle to 28 cm)
    w, d = 0.19, 0.19
    if fine:
        for y in (0.012, 0.085, 0.155):
            k.line([(-w / 2, y, -d / 2), (w / 2, y, -d / 2), (w / 2, y, d / 2), (-w / 2, y, d / 2)],
                   0.006, STEEL_GALV, closed=True)
        for sx in (-1, 1):
            for sz in (-1, 1):
                k.line([(sx * w / 2, 0.01, sz * d / 2), (sx * w / 2, 0.16, sz * d / 2)], 0.006, STEEL_GALV)
        k.line([(-w / 2, 0.155, 0.0), (-w / 2, 0.27, 0.0), (w / 2, 0.27, 0.0), (w / 2, 0.155, 0.0)], 0.007, STEEL_GALV)
    else:
        k.box(-w / 2, 0.0, -d / 2, w / 2, 0.15, d / 2, STEEL_GALV, 'ud')
    # 2 or 3 traditional pint glass milk bottles inside carrier
    spots = [(-0.046, -0.044, FOIL_SILVER), (0.046, -0.044, FOIL_RED), (-0.046, 0.044, FOIL_GOLD)]
    for bx, bz, cap_m in spots[:2 + style]:
        k.lathe([(0.036, 0.008), (0.038, 0.02), (0.038, 0.145), (0.019, 0.185), (0.019, 0.214)],
                10 if fine else 5, MILK_WHITE, (bx, 0.0, bz))
        k.lathe([(0.022, 0.210), (0.022, 0.224), (0.0, 0.225)], 8 if fine else 5, cap_m, (bx, 0.0, bz))
    return k


def make_boot_scraper_model(fine, mats):
    """Victorian cast-iron boot scraper set into a worn granite stone base (34 x 24 x 20 cm)."""
    k = _new_kit(fine, 860)
    k.box(-0.17, -0.02, -0.12, 0.17, 0.045, 0.12, ('granite', rgb(150, 148, 144)), 'd', bevel=0.01 if fine else 0.0)
    for sx in (-1, 1):
        k.lathe([(0.016, 0.04), (0.012, 0.055), (0.010, 0.17), (0.016, 0.19), (0.0, 0.205)],
                7 if fine else 4, IRON_DARK, (sx * 0.115, 0.0, 0.0))
    k.box(-0.115, 0.095, -0.008, 0.115, 0.135, 0.008, IRON_DARK)
    return k


def make_yard97_garage_model(style, fine, mats):
    """Rebuild yard97_garage_0/1 with our Layer 92 atlas UV (preserving the car & brick garage)."""
    import objects_gardens as og
    from objects_kit import Shop
    photos = {'garage_1': mats['sheet_a'], 'garage_2': mats['sheet_a']}
    k = Shop(fine, style, photos)
    og.yard(k, 'garage')
    # Remap the garage door quad UV from (0..1, 0..1) -> UV_GARAGE_1 / UV_GARAGE_2 / UV_GARAGE_3
    target_mat = mats['sheet_a']
    u0, v0, u1, v1 = UV_GARAGE_1 if style == 0 else UV_GARAGE_2
    new_parts = []
    for p, n, m, ao, uv, tri in k.parts:
        if len(m) and m[0] == target_mat:
            uv = uv.copy()
            uv[:, 0] = u0 + uv[:, 0] * (u1 - u0)
            uv[:, 1] = v0 + uv[:, 1] * (v1 - v0)
        ao = ao * (0.71 + 0.29 * np.clip(p[:, 1] * 3.0, 0.0, 1.0))
        new_parts.append((p, n, m, ao, uv, tri))
    k.parts = new_parts
    return k


def encode_lods(m_fine, m_coarse):
    """Encode (fine, coarse) meshes at a shared int16 scale."""
    p0 = m_fine.arrays()[0]
    p1 = m_coarse.arrays()[0]
    mx = max(float(np.abs(p0).max()) if len(p0) else 1.0, float(np.abs(p1).max()) if len(p1) else 1.0)
    scale = max(1.0 / 16.0, mx / 32000.0)
    return [m_fine.finish(scale), m_coarse.finish(scale)]


# ---------------------------------------------------------------------------
# Static chunk helpers (clean old plate doors & enamel numbers, add new doors
# & metallic brass house numbers!)
# ---------------------------------------------------------------------------
class ChunkWall:
    """Append faces into the existing static chunks (local +z faces street)."""
    def __init__(self, bank, p, d):
        self.p = np.asarray(p, float)
        self.d = np.array([[d[0], 0.0, d[1]], [0.0, 1.0, 0.0], [d[1], 0.0, -d[0]]])
        x, z = np.clip((self.p[::2] / 32768.0).astype(int), 0, 15)
        self.rows = bank[16 * x + z]

    def face(self, points, mat_id, tint=WHITE, ao=1.0, plate_id=None):
        self.rows.append((np.asarray(points) @ self.d + self.p, int(mat_id), tint565(int(tint)), round(255 * ao), plate_id))

    def panel(self, a, y, b, t, z, mat_id, tint=WHITE, ao=1.0, plate_id=None):
        self.face([(a, y, z), (b, y, z), (b, t, z), (a, t, z)], mat_id, tint, ao, plate_id)

    def block(self, a, y, b, t, z, mat_id, back=-4.0, tint=WHITE, ao=1.0):
        self.panel(a, y, b, t, z, mat_id, tint, ao)
        self.face([(a, y, back), (a, y, z), (a, t, z), (a, t, back)], mat_id, tint, 0.80 * ao)
        self.face([(b, y, z), (b, y, back), (b, t, back), (b, t, z)], mat_id, tint, 0.80 * ao)
        self.face([(a, t, z), (b, t, z), (b, t, back), (a, t, back)], mat_id, tint, ao)

    def brass_number(self, text, cx, cy, z, high=36.0):
        """3D metallic brass ('gilt') house number strokes — never covers the knocker!"""
        lines_, _ = kit.strokes(text, high)
        if not lines_:
            return
        w = max(4.2, high * 0.19)
        gilt = MAT['gilt']
        for q in lines_:
            for i in range(len(q) - 1):
                a, b = q[i], q[i + 1]
                dv = b - a
                ln = math.hypot(dv[0], dv[1])
                if ln < 1e-4:
                    continue
                dv = dv / ln
                nv = np.array([-dv[1], dv[0]]) * (w * 0.5)
                a0 = a - dv * (w * 0.45)
                b0 = b + dv * (w * 0.45)
                pts = [
                    (cx + a0[0] - nv[0], cy + a0[1] - nv[1], z),
                    (cx + b0[0] - nv[0], cy + b0[1] - nv[1], z),
                    (cx + b0[0] + nv[0], cy + b0[1] + nv[1], z),
                    (cx + a0[0] + nv[0], cy + a0[1] + nv[1], z),
                ]
                self.face(pts, gilt, WHITE, ao=0.96)


def ground_fn(sec):
    hill = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, 1025)
    road = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048)

    def height(p):
        arr = np.asarray(p, float)
        single = arr.ndim == 1
        if single:
            arr = arr[None, :]
        x, z = np.clip(arr / 512.0, 0.0, 1023.999).T
        i, j = x.astype(int), z.astype(int)
        a, b = x - i, z - j
        y = ((1 - a) * hill[i, j] + a * hill[i + 1, j]) * (1 - b) + (
            (1 - a) * hill[i, j + 1] + a * hill[i + 1, j + 1]
        ) * b - 6.0 * (road[(x * 2).astype(int), (z * 2).astype(int)] & 8)
        return float(y[0]) if single else y

    return height


def pack_chunk_rows(rows, centre):
    pts = np.array([r[0] for r in rows])
    p = np.rint((pts - centre) / 2.0)
    normal = -np.cross(p[:, 1] - p[:, 0], p[:, 3] - p[:, 0])
    length = np.linalg.norm(normal, axis=1)
    good = length > 0
    assert np.abs(p).max() < 32768
    v = np.zeros((len(rows), 4), VERTEX)
    v['p'] = p
    v['n'] = np.rint(127.0 * normal / np.maximum(1.0, length[:, None]))[:, None, :]
    v['m'] = np.array([r[1] for r in rows])[:, None]
    v['ao'] = np.array([r[3] for r in rows])[:, None]
    v['uv'][:, :, 0] = np.array([r[2] for r in rows])[:, None]
    for i, row in enumerate(rows):
        pid = row[4]
        if pid is not None:
            x, y = (pid % 16) - 8, 6 + (pid // 16)
            uv = np.array([(x + 0.01, y + 0.01), (x + 0.99, y + 0.01),
                           (x + 0.99, y + 0.99), (x + 0.01, y + 0.99)])
            v['uv'][i] = np.rint((0.5 + uv / 16.0) * 65535.0)
    v = v[good].ravel()
    t = np.arange(0, len(v), 4, dtype='<u4')[:, None] + np.array([0, 1, 2, 0, 2, 3], '<u4')
    return v, t.ravel()


def strip_old_door_plates_and_append(sec, door_xy_tree, house_xy_tree, house_y_arr, bank, counts):
    """Remove old fit_s_fronts door/workshop plate quads, enamel numbers, wide sandstone stoop
    aprons & orphan granite scraper plinths from static chunks, then append our upgraded faces."""
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    vert = np.frombuffer(sec[b'VERT'], VERTEX)
    indx = np.frombuffer(sec[b'INDX'], '<u4')
    plate_m = MAT['plate']
    metal_m = MAT['metal']
    sand_m = MAT['sandstone']
    gran_m = MAT['granite']
    lead_tint = tint565(rgb(116, 112, 105))
    stone_tint = tint565(rgb(219, 211, 198))
    white_tint = tint565(WHITE)

    vout = [sec[b'VERT']]
    iout = [sec[b'INDX']]
    nv, ni = len(vert), len(indx)
    removed_tris = 0

    for j, ch in enumerate(chunks):
        m = mesh[ch['mesh']]
        start, n = int(m['first'][0]), int(m['count'][0])
        centre = np.array([(j // 16 + 0.5) * 32768.0, 26000.0, (j % 16 + 0.5) * 32768.0])
        tri = indx[start:start + n].reshape(-1, 3)
        v_tri = vert[tri + int(m['base'])]
        m0 = v_tri[:, 0]['m']

        drop = np.zeros(len(tri), bool)
        # 1. Old plate door/workshop leaves (uv.y >= 6, id <= 15) & enamel numbers near re-dressed doors
        is_plate = m0 == plate_m
        if is_plate.any():
            p_idx = np.flatnonzero(is_plate)
            uv = v_tri[p_idx, 0]['uv'].astype(np.float64) * (16.0 / 65535.0) - 8.0
            enam_mask = uv[:, 1] < -5.0
            if enam_mask.any():
                en_idx = p_idx[enam_mask]
                pos_e = v_tri[en_idx]['p'].astype(float).mean(axis=1) * 2.0 + centre
                dists_e, _ = door_xy_tree.query(pos_e[:, [0, 2]])
                drop[en_idx[dists_e < 1.6 * M]] = True
            hi_mask = uv[:, 1] >= 6.0
            if hi_mask.any():
                hi_idx = p_idx[hi_mask]
                pid = np.floor(uv[hi_mask, 0]).astype(int) + 8 + 16 * (np.floor(uv[hi_mask, 1]).astype(int) - 6)
                cand = hi_idx[(pid >= 0) & (pid <= 15)]
                if len(cand):
                    pos = v_tri[cand]['p'].astype(float).mean(axis=1) * 2.0 + centre
                    dists, _ = door_xy_tree.query(pos[:, [0, 2]])
                    drop[cand[dists < 1.6 * M]] = True

        # 2. Small LEAD backing plaques behind old enamel house numbers
        is_lead = (m0 == metal_m) & (v_tri[:, 0]['uv'][:, 0] == lead_tint) & (np.abs(v_tri[:, 0]['n'][:, 1]) < 15)
        if is_lead.any():
            l_idx = np.flatnonzero(is_lead)
            pts = v_tri[l_idx]['p'].astype(float) * 2.0
            area = 0.5 * np.linalg.norm(np.cross(pts[:, 1] - pts[:, 0], pts[:, 2] - pts[:, 0]), axis=1)
            small = l_idx[area < 12000.0]
            if len(small):
                pos = v_tri[small]['p'].astype(float).mean(axis=1) * 2.0 + centre
                dists, _ = door_xy_tree.query(pos[:, [0, 2]])
                drop[small[dists < 1.1 * M]] = True

        # 3. Old fit_s_fronts sandstone stoop aprons & lower treads protruding past our 95x30x18 cm Yorkstone step!
        if house_xy_tree is not None:
            is_stoop = (m0 == sand_m) & ((v_tri[:, 0]['uv'][:, 0] == stone_tint) | (v_tri[:, 0]['uv'][:, 0] == white_tint))
            if is_stoop.any():
                s_idx = np.flatnonzero(is_stoop)
                pts_s = v_tri[s_idx]['p'].astype(float) * 2.0
                area_s = 0.5 * np.linalg.norm(np.cross(pts_s[:, 1] - pts_s[:, 0], pts_s[:, 2] - pts_s[:, 0]), axis=1)
                small_s = s_idx[area_s < 160000.0]
                if len(small_s):
                    pos_s = v_tri[small_s]['p'].astype(float).mean(axis=1) * 2.0 + centre
                    dists_s, nn_s = house_xy_tree.query(pos_s[:, [0, 2]])
                    near_s = (dists_s < 1.28 * M) & (pos_s[:, 1] < house_y_arr[nn_s] + 24.0)
                    if near_s.any():
                        drop[small_s[near_s]] = True
                        counts['removed_old_stoop_tris'] += int(near_s.sum())

            # 4. Old fit_s_fronts orphan granite scraper support pads right beside house steps
            is_gpad = (m0 == gran_m) & (v_tri[:, 0]['uv'][:, 0] == white_tint)
            if is_gpad.any():
                g_idx = np.flatnonzero(is_gpad)
                pts_g = v_tri[g_idx]['p'].astype(float) * 2.0
                area_g = 0.5 * np.linalg.norm(np.cross(pts_g[:, 1] - pts_g[:, 0], pts_g[:, 2] - pts_g[:, 0]), axis=1)
                small_g = g_idx[area_g < 38000.0]
                if len(small_g):
                    pos_g = v_tri[small_g]['p'].astype(float).mean(axis=1) * 2.0 + centre
                    dists_g, nn_g = house_xy_tree.query(pos_g[:, [0, 2]])
                    near_g = (dists_g < 1.25 * M) & (pos_g[:, 1] < house_y_arr[nn_g] + 20.0)
                    if near_g.any():
                        drop[small_g[near_g]] = True
                        counts['removed_old_scraper_pad_tris'] += int(near_g.sum())

        rows = bank.get(j, [])
        if not drop.any() and not rows:
            continue
        removed_tris += int(drop.sum())
        kept = tri[~drop].ravel()
        if rows:
            v_new, t_new = pack_chunk_rows(rows, centre)
            vout.append(v_new.tobytes())
            # Relative to chunk's existing base!
            new_t = np.concatenate([kept, t_new + np.uint32(nv - int(m['base']))])
            nv += len(v_new)
            p_world = v_new['p'].astype(float) * 2.0 + centre
            ch['r'] = max(ch['r'], float(np.linalg.norm(p_world - ch['c'], axis=1).max()) + 2.0)
            ch['low'] = min(ch['low'], float(p_world[:, 1].min()))
            ch['high'] = max(ch['high'], float(p_world[:, 1].max()))
            m['r'] = max(m['r'], float(np.linalg.norm(p_world - centre - m['c'], axis=1).max()) + 2.0)
            counts['added_chunk_tris'] += len(t_new) // 3
        else:
            new_t = kept
        iout.append(new_t.tobytes())
        m['first'] = ni
        m['count'] = len(new_t)
        ni += len(new_t)
        mesh[ch['mesh']] = m
        chunks[j] = ch

    sec[b'VERT'] = b''.join(vout)
    sec[b'INDX'] = b''.join(iout)
    sec[b'MESH'] = mesh.tobytes()
    sec[b'CHNK'] = chunks.tobytes()
    counts['removed_old_plate_tris'] = removed_tris


# ---------------------------------------------------------------------------
# In-place mesh replacement & new prop registration
# ---------------------------------------------------------------------------
def replace_meshes_inplace(sec, replacements):
    """Replace existing MESH rows (facade modules or props) by appending new VERT/INDX at end.
    Keeps every MESH row index identical so no FACD/GRID/THNG/ROOM/HOLD index changes!"""
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    vout = [sec[b'VERT']]
    iout = [sec[b'INDX']]
    nv = len(sec[b'VERT']) // VERTEX.itemsize
    ni = len(sec[b'INDX']) // 4
    for mesh_idx, (m_fine, m_coarse) in replacements.items():
        lods = encode_lods(m_fine, m_coarse)
        row = mesh[mesh_idx].copy()
        row['base'] = base = nv
        pts = []
        for lod, (v, t, sc) in enumerate(lods):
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
        row['scale'] = lods[0][2]
        mesh[mesh_idx] = row
    sec[b'VERT'] = b''.join(vout)
    sec[b'INDX'] = b''.join(iout)
    sec[b'MESH'] = mesh.tobytes()


def append_new_props(head, sec, prop_specs):
    """Append new prop meshes at head[4], shifting CHNK['mesh'] and appending BODY/PART/PNAM.
    prop_specs: list of (name, m_fine, m_coarse, near_m, far_m, body_obj_or_None)."""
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
        lods = encode_lods(m_fine, m_coarse)
        row = rows[j]
        row['base'] = base = nv
        pts = []
        for lod, (v, t, sc) in enumerate(lods):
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
        row['scale'] = lods[0][2]
        row['near'] = (near_m * M, far_m * M, 0.0)
        names.append(name)
        mesh_map[name] = (start + j, far_m * M)
        if b_spec is None:
            # Non-colliding visual detail (mat, facade shutter panel, etc.)
            body_table[name] = None
        else:
            body_table[name] = b_spec

    # Build BODY / PART rows matching bodies.tables()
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
    """Insert new THNG rows into chunk-sorted THNG table and remap ROOM/HOLD/CFIT cleanly."""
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
            m = meshes[t['mesh']]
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


# ---------------------------------------------------------------------------
# Main refit orchestrator
# ---------------------------------------------------------------------------
def refit(old_dir, new_dir):
    t_start = time.time()
    old_dir, new_dir = Path(old_dir), Path(new_dir)
    if old_dir.resolve() == new_dir.resolve():
        raise ValueError('OLD and NEW folders must be distinct')

    head, order, sec = addcar.load(str(old_dir / 'city.trc'))
    pnam_before = sec[b'PNAM'].decode().rstrip('\0').split('\0')
    if any(n.startswith('obj2_') for n in pnam_before):
        print('fit_s_objects2 already applied')
        return

    # Record BEFORE counts for DOOR, ROOM, HOLD (must remain strictly unchanged!)
    door_bytes_before = sec[b'DOOR']
    n_door_before = len(door_bytes_before) // 32
    n_room_before = len(sec[b'ROOM']) // 84 if b'ROOM' in sec else 0
    n_hold_before = len(sec[b'HOLD']) // 48 if b'HOLD' in sec else 0
    print(f'BEFORE: DOOR={n_door_before}, ROOM={n_room_before}, HOLD={n_hold_before}', flush=True)

    counts = Counter()
    rng = Random(19970514)

    # Step 1: Refit street.tex (+0 MB) and city.tex (+1 layer = +2.8 MB)
    refit_street_tex(old_dir / 'street.tex', new_dir / 'street.tex')
    mats = refit_city_tex(old_dir / 'city.tex', new_dir / 'city.tex', sec)

    # Step 2: Build in-place replacements for facade modules & existing boundary/garage props
    N_MOD = facade.NAMES
    inplace = {
        N_MOD.index('house_door'): (build_house_door_module(True), build_house_door_module(False)),
        N_MOD.index('garage'): (build_garage_module(2048.0, 1792.0, 'roller')(True),
                                build_garage_module(2048.0, 1792.0, 'roller')(False)),
        N_MOD.index('mill_door'): (build_garage_module(1280.0, 1536.0, 'doors')(True),
                                   build_garage_module(1280.0, 1536.0, 'doors')(False)),
    }

    pnam = sec[b'PNAM'].decode().rstrip('\0').split('\0')
    def prop_idx(name):
        return head[3] + pnam.index(name) if name in pnam else None

    prop_upgrades = [
        ('hedge', lambda f: make_hedge_model('privet', 0, f, mats, width=2.36)),
        ('yard97_privet_0', lambda f: make_hedge_model('privet', 0, f, mats, width=1.85)),
        ('yard97_privet_1', lambda f: make_hedge_model('privet', 1, f, mats, width=2.25)),
        ('yard97_conifers_0', lambda f: make_hedge_model('conifer', 0, f, mats, width=1.85)),
        ('yard97_conifers_1', lambda f: make_hedge_model('conifer', 1, f, mats, width=2.25)),
        ('yard97_coping_0', lambda f: make_wall_garden_model(0, f, mats, width=1.85)),
        ('yard97_coping_1', lambda f: make_wall_garden_model(1, f, mats, width=2.25)),
        ('yard97_railings_0', lambda f: make_fence_iron_model(0, f, mats, width=1.85)),
        ('yard97_railings_1', lambda f: make_fence_iron_model(1, f, mats, width=2.25)),
        ('yard97_gate_0', lambda f: make_gate_iron_model(0.0, f, mats, width=1.93, height=1.20)),
        ('yard97_gate_1', lambda f: make_gate_iron_model(24.0, f, mats, width=2.13, height=1.24)),
        ('yard97_lap_0', lambda f: make_fence_timber_model('panel', 1.72, f, mats, width=1.85)),
        ('yard97_lap_1', lambda f: make_fence_timber_model('boards', 1.84, f, mats, width=2.25)),
        ('yard97_wire_0', lambda f: make_fence_mesh_model(1.72, f, mats, width=1.85)),
        ('yard97_wire_1', lambda f: make_fence_mesh_model(1.84, f, mats, width=2.25)),
        ('greens_garden_gate', lambda f: make_greens_garden_gate_model(f, mats)),
        ('greens_garage_row', lambda f: make_greens_garage_row_model(f, mats, n=6)),
        ('yard97_garage_0', lambda f: make_yard97_garage_model(0, f, mats)),
        ('yard97_garage_1', lambda f: make_yard97_garage_model(1, f, mats)),
        ('greens_court_fence', lambda f: make_fence_mesh_model(2.72, f, mats, width=3.00)),
    ]
    for name, fn in prop_upgrades:
        mi = prop_idx(name)
        if mi is not None:
            inplace[mi] = (fn(True), fn(False))
            counts['upgraded_meshes'] += 1
    replace_meshes_inplace(sec, inplace)
    print(f'Replaced {len(inplace)} facade/prop meshes in-place', flush=True)

    # Step 3: Append new prop models (boundaries, gates ajar, opening panels, threshold details)
    def box_body(matter, w, h, d):
        return bodies.fixed(matter, bodies.box(-w * M / 2, 0.0, -d * M / 2, w * M / 2, h * M, d * M / 2))

    new_specs = [
        # Modular 2.36m front-garden boundaries
        ('obj2_wall_garden_0', make_wall_garden_model(0, True, mats), make_wall_garden_model(0, False, mats), 28, 125, box_body('brick', 2.36, 0.96, 0.28)),
        ('obj2_wall_garden_1', make_wall_garden_model(1, True, mats), make_wall_garden_model(1, False, mats), 28, 125, box_body('brick', 2.36, 1.02, 0.28)),
        ('obj2_fence_iron_0', make_fence_iron_model(0, True, mats), make_fence_iron_model(0, False, mats), 28, 125, box_body('steel', 2.36, 1.28, 0.22)),
        ('obj2_fence_iron_1', make_fence_iron_model(1, True, mats), make_fence_iron_model(1, False, mats), 28, 125, box_body('steel', 2.36, 1.28, 0.20)),
        ('obj2_fence_panel_low', make_fence_timber_model('panel', 1.16, True, mats), make_fence_timber_model('panel', 1.16, False, mats), 28, 120, box_body('wood', 2.36, 1.16, 0.12)),
        ('obj2_fence_boards_low', make_fence_timber_model('boards', 1.18, True, mats), make_fence_timber_model('boards', 1.18, False, mats), 28, 120, box_body('wood', 2.36, 1.18, 0.12)),
        ('obj2_fence_panel_tall', make_fence_timber_model('panel', 1.80, True, mats), make_fence_timber_model('panel', 1.80, False, mats), 28, 130, box_body('wood', 2.36, 1.80, 0.12)),
        ('obj2_fence_boards_tall', make_fence_timber_model('boards', 1.80, True, mats), make_fence_timber_model('boards', 1.80, False, mats), 28, 130, box_body('wood', 2.36, 1.80, 0.12)),
        ('obj2_fence_mesh_0', make_fence_mesh_model(1.65, True, mats), make_fence_mesh_model(1.65, False, mats), 26, 115, box_body('steel', 2.36, 1.65, 0.10)),
        ('obj2_hedge_privet_0', make_hedge_model('privet', 0, True, mats), make_hedge_model('privet', 0, False, mats), 30, 130, box_body('leaves', 2.36, 1.08, 0.62)),
        ('obj2_hedge_privet_1', make_hedge_model('privet', 1, True, mats), make_hedge_model('privet', 1, False, mats), 30, 130, box_body('leaves', 2.36, 1.20, 0.62)),
        ('obj2_hedge_conifer_0', make_hedge_model('conifer', 0, True, mats), make_hedge_model('conifer', 0, False, mats), 30, 135, box_body('leaves', 2.36, 1.50, 0.68)),
        ('obj2_hedge_conifer_1', make_hedge_model('conifer', 1, True, mats), make_hedge_model('conifer', 1, False, mats), 30, 135, box_body('leaves', 2.36, 1.64, 0.68)),
        ('obj2_gate_iron_shut', make_gate_iron_model(0.0, True, mats), make_gate_iron_model(0.0, False, mats), 28, 120, box_body('steel', 2.36, 1.35, 0.28)),
        ('obj2_gate_iron_ajar', make_gate_iron_model(26.0, True, mats), make_gate_iron_model(26.0, False, mats), 28, 120, None),
        ('obj2_gate_wood_shut', make_gate_wood_model(0.0, True, mats), make_gate_wood_model(0.0, False, mats), 28, 120, box_body('wood', 2.36, 1.28, 0.28)),
        ('obj2_gate_wood_ajar', make_gate_wood_model(24.0, True, mats), make_gate_wood_model(24.0, False, mats), 28, 120, None),
        # Recessed garage doors, roller shutters & yard gates (non-colliding: facade wall already collides)
        ('obj2_garage_1', make_opening_panel_model('garage_1', False, True, mats), make_opening_panel_model('garage_1', False, False, mats), 45, 175, None),
        ('obj2_garage_2', make_opening_panel_model('garage_2', False, True, mats), make_opening_panel_model('garage_2', False, False, mats), 45, 175, None),
        ('obj2_garage_3', make_opening_panel_model('garage_3', False, True, mats), make_opening_panel_model('garage_3', False, False, mats), 45, 175, None),
        ('obj2_garage_1_w', make_opening_panel_model('garage_1', True, True, mats), make_opening_panel_model('garage_1', True, False, mats), 50, 185, None),
        ('obj2_garage_2_w', make_opening_panel_model('garage_2', True, True, mats), make_opening_panel_model('garage_2', True, False, mats), 50, 185, None),
        ('obj2_garage_3_w', make_opening_panel_model('garage_3', True, True, mats), make_opening_panel_model('garage_3', True, False, mats), 50, 185, None),
        ('obj2_shutter_1', make_opening_panel_model('shutter_1', False, True, mats), make_opening_panel_model('shutter_1', False, False, mats), 50, 185, None),
        ('obj2_shutter_2', make_opening_panel_model('shutter_2', False, True, mats), make_opening_panel_model('shutter_2', False, False, mats), 50, 185, None),
        ('obj2_shutter_1_w', make_opening_panel_model('shutter_1', True, True, mats), make_opening_panel_model('shutter_1', True, False, mats), 55, 195, None),
        ('obj2_shutter_2_w', make_opening_panel_model('shutter_2', True, True, mats), make_opening_panel_model('shutter_2', True, False, mats), 55, 195, None),
        ('obj2_yard_gate', make_opening_panel_model('yard_gate', False, True, mats), make_opening_panel_model('yard_gate', False, False, mats), 45, 175, None),
        ('obj2_yard_gate_w', make_opening_panel_model('yard_gate', True, True, mats), make_opening_panel_model('yard_gate', True, False, mats), 50, 185, None),
        ('obj2_shop_shutter_0', make_shop_shutter_model(0, True, mats), make_shop_shutter_model(0, False, mats), 45, 165, None),
        ('obj2_shop_shutter_1', make_shop_shutter_model(1, True, mats), make_shop_shutter_model(1, False, mats), 45, 165, None),
        # Threshold details (non-colliding small doorstep details)
        ('obj2_doormat', make_doormat_model(True, mats), make_doormat_model(False, mats), 18, 55, None),
        ('obj2_milk_0', make_milk_holder_model(0, True, mats), make_milk_holder_model(0, False, mats), 18, 52, None),
        ('obj2_milk_1', make_milk_holder_model(1, True, mats), make_milk_holder_model(1, False, mats), 18, 52, None),
        ('obj2_scraper', make_boot_scraper_model(True, mats), make_boot_scraper_model(False, mats), 18, 52, None),
    ]
    new_props = append_new_props(head, sec, new_specs)
    pnam = sec[b'PNAM'].decode().rstrip('\0').split('\0')

    # Step 4: Inspect FACD, GRID, ROOM, DOOR, PRSM for doors, garages, shutters & clearances
    f = np.frombuffer(sec[b'FACD'], FACADE)
    grid = np.frombuffer(sec[b'GRID'], '<u2')
    owner = np.frombuffer(sec[b'CELL'], '<u4')
    at_gnd = ground_fn(sec)

    # Locked facades & cells belonging to playable ROOMs (NEVER alter their doors!)
    lock_cells = set()
    lock_facs = set()
    if b'ROOM' in sec:
        room = np.frombuffer(sec[b'ROOM'], '<u4').reshape(-1, 21)
        for r in room:
            if r[14] or r[19]:
                lock_facs.add(int(r[12]))
            for c0, cn in ((int(r[13]), int(r[14])), (int(r[18]), int(r[19]))):
                for c in range(c0, min(c0 + cn, len(grid))):
                    lock_cells.add(c)

    # Real DOOR positions (29 entries) — never place props blocking them!
    door_dt = np.dtype([('p', '<f4', 3), ('yaw', '<f4'), ('wide', '<f4'), ('high', '<f4'), ('kind', '<u4'), ('pad', '<u4')])
    door_rows = np.frombuffer(sec[b'DOOR'], door_dt)
    door_pts_tree = cKDTree(door_rows['p'][:, [0, 2]]) if len(door_rows) else None

    # Buried check (same as fit_s_fronts.py: skip back-to-back yard elevations inside an adjoining house)
    pr = np.frombuffer(sec[b'PRSM'], PRISM)
    ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1, 2)
    p_ids = np.flatnonzero((pr['high'] - pr['low'] > 1200) & (pr['count'] >= 3))
    prism_tree = geo.STRtree([geo.Polygon(ring[int(i):int(i) + int(n)]) for i, n in zip(pr['first'][p_ids], pr['count'][p_ids])])

    def is_buried(xy, y_base):
        hits = prism_tree.query(geo.Point(xy), predicate='within')
        for k_i in hits:
            pi = p_ids[k_i]
            if pr['low'][pi] < y_base + 700 and pr['high'][pi] > y_base + 1100:
                return True
        return False

    # Collect all facade door/garage/mill/shop positions for old plate cleanup & new placement
    mod_hd = N_MOD.index('house_door')
    mod_td = N_MOD.index('timber_door')
    mod_gd = N_MOD.index('grand_door')
    mod_sd = N_MOD.index('shop_door')
    mod_spd = N_MOD.index('shop_plate_door')
    mod_sw = N_MOD.index('shop_wood')
    mod_sp = N_MOD.index('shop_plate')
    mod_gar = N_MOD.index('garage')
    mod_mill = N_MOD.index('mill_door')
    all_door_mods = {mod_hd, mod_td, mod_gd, mod_sd, mod_spd, mod_gar, mod_mill}

    mats_names = sec[b'MATS'].decode().split('\0')
    th = np.frombuffer(sec[b'THNG'], THING).copy()
    live = th['far'] > 0

    # Retire old generic '16' / '29' yard97_number plaques (replaced by real sequential brass numbers!)
    retired_nums = 0
    for nm in ('yard97_number_0', 'yard97_number_1'):
        mi = prop_idx(nm)
        if mi is not None:
            sel = live & (th['mesh'] == mi)
            th['far'][sel] = 0.0
            retired_nums += int(sel.sum())
    counts['retired_old_number_plaques'] = retired_nums

    # Existing scrapers & milk bottles so we never double-up on the same doorstep
    existing_scrapers = []
    existing_milks = []
    for nm, bucket in (('yard97_scraper_0', existing_scrapers), ('yard97_scraper_1', existing_scrapers),
                       ('yard97_milk_0', existing_milks), ('yard97_milk_1', existing_milks)):
        mi = prop_idx(nm)
        if mi is not None:
            sel = (th['far'] > 0) & (th['mesh'] == mi)
            if sel.any():
                bucket.append(th['p'][sel][:, [0, 2]])
    scraper_tree = cKDTree(np.vstack(existing_scrapers)) if existing_scrapers else None
    milk_tree = cKDTree(np.vstack(existing_milks)) if existing_milks else None

    # Walkways (WWAY) so ajar gates & props never obstruct walking lines
    walk_pts = np.frombuffer(sec[b'WPNT'], '<u2').reshape(-1, 4)[:, :2].astype(float) * 8.0
    walk_tree = cKDTree(walk_pts) if len(walk_pts) else None

    # Gather all relevant facade opening cells
    cleanup_xy = []
    house_entries = []      # (fac_i, col_k, x_local, pos_xy, along, normal, cw, ch, y_base, mod, wall_mat)
    grand_entries = []
    shop_door_entries = []
    shop_bay_entries = []
    opening_entries = []    # garage & mill_door

    for c_idx in np.flatnonzero(np.isin(grid, list(all_door_mods | {mod_sw, mod_sp}))):
        fi = int(owner[c_idx])
        row = f[fi]
        m = int(grid[c_idx])
        k = int(c_idx - row['grid'])
        cols = int(row['cols'])
        col, r_lvl = k % cols, k // cols
        cw, ch = float(row['cell'][0]), float(row['cell'][1])
        d = row['along'].astype(float)
        nrm = np.array([d[1], -d[0]])
        x_loc = (col + (0.86 if m in (mod_sd, mod_spd) else 0.5)) * cw
        pos = row['o'][[0, 2]].astype(float) + d * x_loc
        y_base = float(row['o'][1]) + r_lvl * ch
        if int(c_idx) in lock_cells or fi in lock_facs:
            counts['skipped_room_doors'] += 1
            continue
        if door_pts_tree is not None and door_pts_tree.query(pos)[0] < 2.2 * M:
            counts['skipped_near_DOOR'] += 1
            continue
        if is_buried(pos + nrm * 112.0, y_base):
            counts['skipped_buried'] += 1
            continue
        wmat = mats_names[int(row['mats'][0])]
        if m in (mod_hd, mod_td) and r_lvl == 0 and ch >= 980.0:
            gy = at_gnd(pos + nrm * 140.0)
            if abs(gy - y_base) <= 850.0:
                house_entries.append((fi, col, x_loc, pos, d, nrm, cw, ch, y_base, m, wmat))
                cleanup_xy.append(pos)
        elif m == mod_gd and r_lvl == 0:
            grand_entries.append((fi, col, x_loc, pos, d, nrm, cw, ch, y_base, wmat))
            cleanup_xy.append(pos)
        elif m in (mod_sd, mod_spd) and r_lvl == 0 and cw > 1250.0:
            shop_door_entries.append((fi, col, x_loc, pos, d, nrm, cw, ch, y_base, m))
            cleanup_xy.append(pos)
        elif m in (mod_sw, mod_sp) and r_lvl == 0 and cw > 1400.0:
            shop_bay_entries.append((fi, col, x_loc, pos, d, nrm, cw, ch, y_base, m, int(row['seed'])))
        elif m in (mod_gar, mod_mill):
            gy = at_gnd(pos + nrm * 140.0)
            is_upper = (y_base - gy) > 1.5 * M
            opening_entries.append((fi, col, x_loc, pos, d, nrm, cw, ch, y_base, m, wmat, is_upper))
            cleanup_xy.append(pos)

    # Step 5: Cluster house doors along streets -> strict 5-house no-repeat door assignment,
    # recessed 11 cm leaves, brass house numbers, and scattered threshold props!
    bank = defaultdict(list)
    additions = []

    def add_thing(prop_name, xyz, yaw_rad, scale=1.0, seed=None):
        mi, far = new_props[prop_name]
        yaw_u16 = int(round(yaw_rad * 32768.0 / math.pi)) & 65535
        sc_u16 = int(np.clip(round(scale * 4096.0), 64, 65535))
        sd = rng.randrange(1 << 24) if seed is None else int(seed) & 0xFFFFFF
        additions.append((tuple(map(float, xyz)), yaw_u16, sc_u16, mi, 0, WHITE, sd, float(far)))

    def prop_yaw_from_along(d_vec):
        # Match objects_sites.py: yaw = atan2(along_z, along_x) maps local +x -> along, local +z -> outward normal!
        return math.atan2(float(d_vec[1]), float(d_vec[0]))

    # Group house_entries into collinear street runs AND enforce spatial 26m no-repeat around bends/corners!
    house_xy_list = []
    house_y_list = []
    if house_entries:
        pts_h = np.array([e[3] for e in house_entries])
        nrm_h = np.array([e[5] for e in house_entries])
        kd_h = cKDTree(pts_h)
        tree_h = geo.STRtree(geo.points(pts_h))
        parent = list(range(len(house_entries)))

        def find_root(x):
            while parent[x] != x:
                parent[x] = parent[parent[x]]
                x = parent[x]
            return x

        for a_i, b_i in tree_h.query(geo.points(pts_h), predicate='dwithin', distance=20.0 * M).T:
            if a_i >= b_i:
                continue
            da, db = house_entries[a_i][4], house_entries[b_i][4]
            na = house_entries[a_i][5]
            if float(da @ db) > 0.985 and abs(float((pts_h[b_i] - pts_h[a_i]) @ na)) < 450.0:
                parent[find_root(a_i)] = find_root(b_i)

        streets = defaultdict(list)
        for idx_e in range(len(house_entries)):
            streets[find_root(idx_e)].append(idx_e)

        # Door ID pools (matching street.tex layers 93..96 slots 0..15):
        # 0:door_01(dark green), 1:door_02(black), 2:door_03(oxblood), 3:door_04(30s blue),
        # 4:door_05(oak), 5:door_06(council blue), 6:door_07(70s brown), 7:door_08(white uPVC),
        # 8:door_09(sage stable), 9:door_10(peeling), 11:door_12(cream cat-flap), 12:Victorian navy
        VICTORIAN_POOL = [0, 1, 2, 3, 4, 12, 7, 8, 11, 6]
        ESTATE_POOL = [5, 6, 7, 3, 11, 0, 4, 12, 8, 2]
        TIMBER_POOL = [8, 4, 0, 2, 11, 1, 12, 3]
        ALL_HOUSE_IDS = (0, 1, 2, 3, 4, 5, 6, 7, 8, 11, 12)

        assigned_door = {}
        repeat_violations = 0
        spatial_violations = 0
        door_hist = Counter()

        for key, idxs in streets.items():
            d0 = house_entries[key][4]
            side = 1 if d0[int(np.argmax(np.abs(d0)))] > 0 else -1
            idxs.sort(key=lambda i_: side * float(pts_h[i_] @ d0))
            recent = []
            for j_seq, idx_e in enumerate(idxs):
                fi, col, x_loc, pos, d, nrm, cw, ch, y_base, mod, wmat = house_entries[idx_e]
                u_blk, v_blk = pos / S
                is_estate = (wmat in ('pebbledash', 'render_grey')) or (u_blk < 120 and 55 < v_blk < 150) or (205 < u_blk < 278 and v_blk < 68)
                if mod == mod_td:
                    pool = TIMBER_POOL
                elif is_estate:
                    pool = ESTATE_POOL
                else:
                    pool = VICTORIAN_POOL

                # Forbid BOTH last 5 along street AND any already-assigned house within 25 m facing same side/corner!
                forbidden = set(recent[-5:])
                for nb in kd_h.query_ball_point(pts_h[idx_e], 25.0 * M):
                    if nb in assigned_door and float(nrm @ nrm_h[nb]) > 0.25:
                        forbidden.add(assigned_door[nb])

                h_seed = mix(int(f[fi]['seed']) ^ (int(col) * 2654435) ^ (int(key) * 131))
                if (h_seed % 41) == 0 and 9 not in forbidden and mod != mod_td:
                    door_id = 9
                else:
                    cands = [did for did in pool if did not in forbidden]
                    if not cands:
                        cands = [did for did in ALL_HOUSE_IDS if did not in forbidden]
                    if not cands:
                        # Relax spatial radius to 16m if hyper-dense courtyard
                        near_forb = set(recent[-5:])
                        for nb in kd_h.query_ball_point(pts_h[idx_e], 15.0 * M):
                            if nb in assigned_door and float(nrm @ nrm_h[nb]) > 0.35:
                                near_forb.add(assigned_door[nb])
                        cands = [did for did in ALL_HOUSE_IDS if did not in near_forb] or [did for did in ALL_HOUSE_IDS if did not in recent[-5:]]
                    door_id = cands[h_seed % len(cands)]
                if door_id in recent[-5:]:
                    repeat_violations += 1
                assigned_door[idx_e] = door_id
                recent.append(door_id)
                door_hist[door_id] += 1

                wall = ChunkWall(bank, (pos[0], y_base, pos[1]), d)
                if mod == mod_hd:
                    house_xy_list.append(pos)
                    house_y_list.append(y_base)
                    sx = cw / 1280.0
                    sy = ch / 1536.0
                    dw = 430.0 * sx
                    # Recessed 11.1 cm (z = -48 units!) right inside the 12 cm reveal!
                    # Bottom sits directly on our 18 cm (78 unit) worn stone doorstep!
                    y_bot = 78.0 * sy
                    y_top = 1058.0 * sy
                    wall.panel(-dw * 0.5, y_bot, dw * 0.5, y_top, -48.0, MAT['plate'], WHITE, ao=0.95, plate_id=door_id)
                    # Subtle brass threshold strip at bottom of door frame
                    wall.panel(-dw * 0.46, y_bot, dw * 0.46, y_bot + 10.0 * sy, -44.0, MAT['gilt'], WHITE, ao=0.92)
                    # Clean matching Yorkstone lower step/apron ONLY when pavement slopes below y_base - 14!
                    step_sw = 216.0 * sx
                    g_step_l = at_gnd(pos - d * step_sw + nrm * 130.0)
                    g_step_r = at_gnd(pos + d * step_sw + nrm * 130.0)
                    g_step_m = at_gnd(pos + nrm * 130.0)
                    g_min = min(g_step_l, g_step_r, g_step_m)
                    gap = y_base - g_min
                    if gap > 18.0:
                        if gap <= 84.0:
                            # Extend Yorkstone step foot cleanly down into sloping pavement (exact 95x30 cm plan!)
                            wall.block(-step_sw, -gap - 44.0, step_sw, 0.0, 128.0, MAT['yorkstone'], back=-52.0, ao=0.86)
                        else:
                            # Genuine 2nd Yorkstone riser on hilly streets
                            n_risers = min(5, max(1, int(math.ceil(gap / 78.0))))
                            for rj in range(n_risers):
                                t_top = -rj * gap / n_risers
                                z_end = 128.0 + rj * 116.0
                                z_bk = -52.0 if rj == 0 else z_end - 118.0
                                wall.block(-step_sw - rj * 5.0, -gap - 54.0, step_sw + rj * 5.0, t_top,
                                           z_end, MAT['yorkstone'], back=z_bk, ao=0.86)
                        counts['yorkstone_slope_risers'] += 1

                    # Sequential metallic brass house number: NEVER covers the knocker, NEVER clipped by jamb!
                    num_str = str(2 * j_seq + (1 if side > 0 else 2))
                    if (h_seed >> 5) & 1:
                        # Centred squarely on the transom bar (y = 1058..1090, front z = -38), below fanlight!
                        wall.brass_number(num_str, 0.0, 1060.0 * sy, -32.5, high=26.0 * sy)
                    else:
                        # Clean dark-backed brass plaque on the brick wall well clear of the stone jamb (-283)!
                        jx = -(dw * 0.5 + 142.0 * sx)
                        jy = 770.0 * sy
                        nh = 32.0
                        pw_n = max(48.0, 24.0 * len(num_str) + 22.0)
                        wall.panel(jx - pw_n * 0.5, jy - 12.0, jx + pw_n * 0.5, jy + nh + 12.0, 6.0,
                                   MAT['metal'], rgb(24, 26, 28), ao=0.92)
                        wall.brass_number(num_str, jx, jy, 11.0, high=nh)
                    counts['house_doors_dressed'] += 1

                    # Threshold props ("here and there a milk bottle holder, boot scraper, door mat")
                    yaw_r = prop_yaw_from_along(d)
                    step_top_y = y_base + y_bot
                    gnd_front = at_gnd(pos + nrm * 180.0)
                    near_walk = walk_tree is not None and walk_tree.query(pos + nrm * 210.0)[0] < 0.72 * M
                    # 1. Coir door mat (~28% of houses, placed neatly on the doorstep or flush outside)
                    if ((h_seed >> 8) % 10) < 3 and not near_walk:
                        if ((h_seed >> 12) & 1) and abs(y_base - gnd_front) < 28.0:
                            mp = pos + nrm * 225.0 + d * (((h_seed >> 14) % 7 - 3) * 8.0)
                            add_thing('obj2_doormat', (mp[0], at_gnd(mp) + 1.0, mp[1]), yaw_r, scale=1.0, seed=h_seed)
                        else:
                            mp = pos + nrm * 42.0
                            add_thing('obj2_doormat', (mp[0], step_top_y + 0.5, mp[1]), yaw_r, scale=0.80, seed=h_seed)
                        counts['doormats_placed'] += 1
                    # 2. Wire milk bottle holder (~22% of houses, tucked on corner of step!)
                    has_milk = milk_tree is not None and milk_tree.query(pos)[0] < 1.3 * M
                    if not has_milk and ((h_seed >> 10) % 9) < 2:
                        side_m = -1.0 if ((h_seed >> 15) & 1) else 1.0
                        mp = pos + d * (side_m * (dw * 0.34)) + nrm * 74.0
                        add_thing('obj2_milk_0' if ((h_seed >> 16) & 1) else 'obj2_milk_1',
                                  (mp[0], step_top_y, mp[1]), yaw_r + rng.uniform(-0.22, 0.22), scale=1.0, seed=h_seed)
                        counts['milk_holders_placed'] += 1
                    # 3. Cast-iron boot scraper (~24% of houses that don't already have yard97_scraper)
                    has_scr = scraper_tree is not None and scraper_tree.query(pos)[0] < 1.5 * M
                    if not has_scr and ((h_seed >> 13) % 8) < 2 and not near_walk:
                        sp = pos + d * (dw * 0.5 + 152.0 * sx) + nrm * 96.0
                        gy_s = at_gnd(sp)
                        if abs(gy_s - y_base) < 120.0:
                            add_thing('obj2_scraper', (sp[0], gy_s, sp[1]), yaw_r, scale=1.0, seed=h_seed)
                            counts['boot_scrapers_placed'] += 1
                else:
                    # timber_door (cottage): nominal 1400 x 1408, opening ow=440, top=1010, reveal=90
                    sx = cw / 1400.0
                    sy = ch / 1408.0
                    dw = 436.0 * sx
                    wall.panel(-dw * 0.5, 22.0 * sy, dw * 0.5, 920.0 * sy, -50.0, MAT['plate'], WHITE, ao=0.92, plate_id=door_id)
                    num_str = str(2 * j_seq + (1 if side > 0 else 2))
                    wall.brass_number(num_str, -(dw * 0.5 + 88.0 * sx), 680.0 * sy, 28.0, high=26.0)
                    counts['timber_doors_dressed'] += 1

        # Verify spatial separation around corners & bends as well as straight streets!
        for a_i, did_a in assigned_door.items():
            for b_i in kd_h.query_ball_point(pts_h[a_i], 14.0 * M):
                if b_i > a_i and assigned_door.get(b_i) == did_a and float(nrm_h[a_i] @ nrm_h[b_i]) > 0.35:
                    spatial_violations += 1

        print(f'Front doors dressed: house={counts["house_doors_dressed"]}, timber={counts["timber_doors_dressed"]}, '
              f'5-house repeat violations={repeat_violations}, corner<14m repeats={spatial_violations}, '
              f'dist={dict(sorted(door_hist.items()))}', flush=True)
        assert repeat_violations == 0, f'Found {repeat_violations} door repeats within 5 houses!'

    # Dress grand_door (pub double mahogany door_11 & church/civic Gothic door_16)
    for fi, col, x_loc, pos, d, nrm, cw, ch, y_base, wmat in grand_entries:
        sx, sy = cw / 2048.0, ch / 1792.0
        dw = 900.0 * sx
        did = 15 if (wmat in ('limestone', 'sandstone', 'rustic') or (int(f[fi]['seed']) % 3 == 0)) else 10
        wall = ChunkWall(bank, (pos[0], y_base, pos[1]), d)
        wall.panel(-dw * 0.5, 42.0 * sy, dw * 0.5, 1170.0 * sy, -104.0, MAT['plate'], WHITE, ao=0.92, plate_id=did)
        counts['grand_doors_dressed'] += 1

    # Dress shop_door & shop_plate_door (non-ROOM shops) with crisp heritage doors
    SHOP_DOORS = (0, 1, 2, 4, 10, 12)
    for fi, col, x_loc, pos, d, nrm, cw, ch, y_base, mod in shop_door_entries:
        # In facade.shop(), door recess is at right side of cell, z = -330
        edge = cw * (0.5 - (86.0 if mod == mod_sd else 52.0) / 2048.0)
        # pos was placed at x_loc = (col + 0.86)*cw; convert relative to cell centre!
        cell_mid = f[fi]['o'][[0, 2]].astype(float) + d * ((col + 0.5) * cw)
        wall = ChunkWall(bank, (cell_mid[0], y_base, cell_mid[1]), d)
        did = SHOP_DOORS[mix(int(f[fi]['seed']) + col) % len(SHOP_DOORS)]
        wall.panel(edge - cw * 374.0 / 2048.0, 20.0, edge - cw * 16.0 / 2048.0, ch * 0.55, -274.0,
                   MAT['plate'], WHITE, ao=0.90, plate_id=did)
        counts['shop_doors_dressed'] += 1

    # Strip old static chunk door/workshop plate quads, enamel numbers, wide stoop aprons & orphan plinths, then append!
    door_xy_tree = cKDTree(np.array(cleanup_xy)) if cleanup_xy else cKDTree(np.zeros((1, 2)))
    house_xy_tree = cKDTree(np.array(house_xy_list)) if house_xy_list else None
    house_y_arr = np.array(house_y_list, float) if house_y_list else np.zeros(1)
    strip_old_door_plates_and_append(sec, door_xy_tree, house_xy_tree, house_y_arr, bank, counts)

    # Step 6: Place recessed photographed garage doors, roller shutters & timber yard gates
    # on EVERY garage (884) and mill_door (488) opening, plus shutters on closed side-street shops!
    # Recognise industrial works accurately (by presence of mill modules on same building stack,
    # corrugated cladding, or harbour/works zones — NOT merely brick_stock!).
    mod_mw = N_MOD.index('mill_window') if 'mill_window' in N_MOD else -1
    works_xy = []
    for c_i in np.flatnonzero(np.isin(grid, [mod_mill, mod_mw])):
        r_f = f[int(owner[c_i])]
        works_xy.append(r_f['o'][[0, 2]].astype(float))
    works_tree = cKDTree(np.array(works_xy)) if works_xy else None

    by_fac = defaultdict(list)
    for entry in opening_entries:
        by_fac[entry[0]].append(entry)

    for fi, entries in by_fac.items():
        entries.sort(key=lambda e: e[1])
        seed_f = int(f[fi]['seed'])
        for seq_i, (_, col, x_loc, pos, d, nrm, cw, ch, y_base, mod, wmat, is_upper) in enumerate(entries):
            u_blk, v_blk = pos / S
            ow_m = (cw - 240.0 * (cw / (2048.0 if mod == mod_gar else 1280.0))) / M
            oh_m = (ch - (310.0 if mod == mod_gar else 290.0) * (ch / (1792.0 if mod == mod_gar else 1536.0))) / M
            wide = (ow_m / max(oh_m, 0.5)) >= 1.12
            nom_w = 4.16 if wide else 2.40
            nom_h = 3.40 if wide else 2.86
            sc = max(ow_m / nom_w, oh_m / nom_h) * 0.995
            # Cap height overshoot so panel stays inside lintel while cheek trims cover width cleanly
            sc = min(sc, (oh_m / nom_h) * 1.03)

            near_mill = works_tree is not None and works_tree.query(pos)[0] < 16.0 * M
            is_works = (mod == mod_mill) or near_mill or (wmat == 'corrugated') or (u_blk > 195 and v_blk > 440) or (u_blk > 282 and 110 < v_blk < 440)
            h_val = mix(int(seed_f) + int(col) * 197 + seq_i * 31)
            if is_upper:
                kind = 'yard_gate' if (h_val % 3) != 0 else ('shutter_1' if (h_val % 2) == 0 else 'shutter_2')
            elif is_works:
                seq_pool = ('shutter_1', 'shutter_2', 'shutter_1', 'yard_gate', 'shutter_2')
                kind = seq_pool[(h_val + seq_i) % len(seq_pool)]
            else:
                # Residential & back-lane garages: real photographed garage_1, garage_2, garage_3 + occasional yard_gate
                seq_pool = ('garage_1', 'garage_2', 'garage_3', 'garage_1', 'garage_3', 'garage_2', 'yard_gate')
                kind = seq_pool[(h_val + seq_i) % len(seq_pool)]

            pname = f'obj2_{kind}' + ('_w' if wide else '')
            yaw_r = prop_yaw_from_along(d)
            add_thing(pname, (pos[0], y_base, pos[1]), yaw_r, scale=sc, seed=h_val)
            counts[f'opening_{kind}'] += 1

    # Closed shops (~7% of non-locked secondary/side-street shops, never Market Sq/High St core!)
    for fi, col, x_loc, pos, d, nrm, cw, ch, y_base, mod, fseed in shop_bay_entries:
        u_blk, v_blk = pos / S
        # Keep Market Square, High Street, Station Square & Quay hero views open and lively!
        if (182 < u_blk < 252 and 250 < v_blk < 340):
            continue
        h_val = mix(fseed ^ (col * 9137))
        if (h_val % 14) != 0:
            continue
        ow_m = (cw * 0.90) / M
        oh_m = (ch - 330.0 * (ch / 1792.0)) / M
        sc = min(ow_m / 3.90, oh_m / 3.05)
        yaw_r = prop_yaw_from_along(d)
        pname = 'obj2_shop_shutter_0' if (h_val & 1) else 'obj2_shop_shutter_1'
        add_thing(pname, (pos[0], y_base, pos[1]), yaw_r, scale=sc, seed=h_val)
        counts['closed_shop_shutters'] += 1

    # Step 7: Re-assign front-garden boundary runs house-by-house!
    # Group all front-garden hedge / yard97 boundary segments into coherent house-front plots
    # changing from house to house (low brick wall, wrought-iron railings, ragged privet, ragged
    # conifer, low board/lap fence) + gates standing ajar here and there!
    boundary_names = {
        'hedge', 'yard97_privet_0', 'yard97_privet_1', 'yard97_conifers_0', 'yard97_conifers_1',
        'yard97_coping_0', 'yard97_coping_1', 'yard97_pickets_0', 'yard97_pickets_1',
        'yard97_railings_0', 'yard97_railings_1', 'yard97_gate_0', 'yard97_gate_1',
        'yard97_wicket_0', 'yard97_wicket_1',
    }
    b_mesh_ids = {prop_idx(n) for n in boundary_names if prop_idx(n) is not None}
    b_idxs = np.flatnonzero((th['far'] > 0) & np.isin(th['mesh'], list(b_mesh_ids)))

    # Exclude any segment referenced by HOLD (keep climbables intact!)
    hold_things = set()
    if b'HOLD' in sec:
        h_owner = np.frombuffer(sec[b'HOLD'], '<u4').reshape(-1, 12)[:, 10]
        hold_things = set((h_owner[(h_owner >= (1 << 31)) & (h_owner != 0xFFFFFFFF)] - (1 << 31)).tolist())
    b_idxs = np.array([i for i in b_idxs if int(i) not in hold_things], int)

    if len(b_idxs):
        b_xy = th['p'][b_idxs][:, [0, 2]].astype(float)
        b_ang = th['yaw'][b_idxs].astype(float) * (math.pi / 32768.0)
        b_dir = np.stack([np.cos(b_ang), np.sin(b_ang)], axis=1)
        b_tree = cKDTree(b_xy)

        # Union-find collinear contiguous boundary segments within 3.2m
        par = list(range(len(b_idxs)))
        def b_root(x):
            while par[x] != x:
                par[x] = par[par[x]]
                x = par[x]
            return x

        for a_i, nbrs in enumerate(b_tree.query_ball_point(b_xy, 3.2 * M)):
            for b_i in nbrs:
                if b_i <= a_i:
                    continue
                if abs(float(b_dir[a_i] @ b_dir[b_i])) > 0.90:
                    delta = b_xy[b_i] - b_xy[a_i]
                    d_len = float(np.linalg.norm(delta))
                    if d_len > 1e-3 and abs(float(delta @ b_dir[a_i])) / d_len > 0.82:
                        par[b_root(a_i)] = b_root(b_i)

        runs = defaultdict(list)
        for k_i in range(len(b_idxs)):
            runs[b_root(k_i)].append(k_i)

        # Styles per house plot (2.36m modular meshes)
        STYLES = [
            ('wall', ('obj2_wall_garden_0', 'obj2_wall_garden_1'), ('obj2_gate_iron_shut', 'obj2_gate_iron_ajar')),
            ('iron', ('obj2_fence_iron_0', 'obj2_fence_iron_1'), ('obj2_gate_iron_shut', 'obj2_gate_iron_ajar')),
            ('privet', ('obj2_hedge_privet_0', 'obj2_hedge_privet_1'), ('obj2_gate_wood_shut', 'obj2_gate_wood_ajar')),
            ('conifer', ('obj2_hedge_conifer_0', 'obj2_hedge_conifer_1'), ('obj2_gate_wood_shut', 'obj2_gate_wood_ajar')),
            ('boards', ('obj2_fence_boards_low', 'obj2_fence_panel_low'), ('obj2_gate_wood_shut', 'obj2_gate_wood_ajar')),
        ]
        style_counts = Counter()

        for rk, members in runs.items():
            d0 = b_dir[rk]
            # Sort segments along the run
            members.sort(key=lambda m_: float(b_xy[m_] @ d0))
            pos_in_run = {m_: idx_r for idx_r, m_ in enumerate(members)}
            run_len = len(members)
            if run_len == 1:
                # Single isolated garden segment (e.g. lawn corner shrub in 09_estates / 10_backs)
                # ALWAYS keep as an organic ragged privet hedge shrub — never a random brick wall on grass!
                ti = int(b_idxs[members[0]])
                u_b, v_b = th['p'][ti, 0] / S, th['p'][ti, 2] / S
                hs = mix(int(round(u_b * 10)) * 73 ^ int(round(v_b * 10)) * 19)
                chosen = 'obj2_hedge_privet_0' if (hs & 1) == 0 else 'obj2_hedge_privet_1'
                mi, far = new_props[chosen]
                th['mesh'][ti] = mi
                th['scale'][ti] = int(round(0.82 * 4096))
                th['far'][ti] = far
                th['tint'][ti] = WHITE
                gy = at_gnd(b_xy[members[0]])
                if abs(th['p'][ti, 1] - gy) < 160.0:
                    th['p'][ti, 1] = gy
                style_counts['isolated_privet'] += 1
                continue

            # Partition run into house-front plots of 3-4 segments (~6.5-9m per house)
            # Never assign the same style to two adjacent houses!
            pos_ptr = 0
            prev_style = -1
            plot_num = 0
            while pos_ptr < run_len:
                # Vary plot length (3 or 4 segments) so houses don't form a rigid grid
                ti0 = int(b_idxs[members[pos_ptr]])
                p_seed = mix(int(round(th['p'][ti0, 0] / 256)) * 31 ^ int(round(th['p'][ti0, 2] / 256)) * 17 ^ plot_num)
                seg_n = 3 if (p_seed & 1) == 0 else 4
                if run_len - (pos_ptr + seg_n) == 1:
                    seg_n += 1
                seg_group = members[pos_ptr:pos_ptr + seg_n]
                pos_ptr += seg_n
                plot_num += 1

                # Keep the very first left-foreground house in 09_suburb (186..197, 471..476)
                # a ragged dark privet hedge (matching 09_suburb_target.png!), while its immediate
                # neighbours switch cleanly to low brick wall, wrought-iron railings, and board fence!
                mid_ti = int(b_idxs[seg_group[len(seg_group) // 2]])
                mu, mv = th['p'][mid_ti, 0] / S, th['p'][mid_ti, 2] / S
                if 191.5 < mu < 197.5 and 471.5 < mv < 475.5:
                    s_idx = 2  # ragged privet hedge right beside the 09_suburb bay windows!
                elif ((p_seed >> 11) % 13) == 0 and not (172 < mu < 210 and 455 < mv < 485):
                    # Occasional chain-link utility/side-garden boundary on outer estates/back lanes
                    s_idx = -1
                else:
                    opts = [i for i in range(len(STYLES)) if i != prev_style]
                    s_idx = opts[p_seed % len(opts)]
                prev_style = s_idx
                if s_idx == -1:
                    s_tag = 'mesh'
                    main_pair = ('obj2_fence_mesh_0', 'obj2_fence_mesh_0')
                    gate_pair = ('obj2_gate_wood_shut', 'obj2_gate_wood_ajar')
                else:
                    s_tag, main_pair, gate_pair = STYLES[s_idx]
                main_prop = main_pair[(p_seed >> 3) & 1]

                # Pick at most one gate segment in a plot of >=3 segments (~42% of plots, never on walk!)
                gate_slot = -1
                if len(seg_group) >= 3 and ((p_seed >> 5) % 5) < 2:
                    gate_slot = 0 if ((p_seed >> 8) & 1) else len(seg_group) - 1

                for local_i, m_i in enumerate(seg_group):
                    ti = int(b_idxs[m_i])
                    # Compute exact span to adjacent segment so bays join cleanly with zero gaps
                    spans = []
                    r_idx = pos_in_run[m_i]
                    if r_idx > 0:
                        prev_m = members[r_idx - 1]
                        d_prev = float(np.linalg.norm(b_xy[m_i] - b_xy[prev_m])) / M
                        if 1.6 < d_prev < 2.9:
                            spans.append(d_prev)
                    if r_idx + 1 < run_len:
                        next_m = members[r_idx + 1]
                        d_next = float(np.linalg.norm(b_xy[next_m] - b_xy[m_i])) / M
                        if 1.6 < d_next < 2.9:
                            spans.append(d_next)
                    span_m = float(np.mean(spans)) if spans else 2.22
                    sc = np.clip(span_m / 2.36, 0.78, 1.15)

                    use_gate = (local_i == gate_slot)
                    if use_gate:
                        # ~45% of gates stand ajar (provided clear of walking path)
                        near_w = walk_tree is not None and walk_tree.query(b_xy[m_i])[0] < 1.1 * M
                        ajar = ((p_seed >> 9) % 10) < 5 and not near_w
                        chosen = gate_pair[1] if ajar else gate_pair[0]
                        if ajar:
                            counts['gates_standing_ajar'] += 1
                        else:
                            counts['gates_closed'] += 1
                    else:
                        # Alternate subtle height/variant on hedges so no two adjacent hedge segments are identical!
                        if s_tag in ('privet', 'conifer'):
                            chosen = main_pair[(local_i + p_seed) & 1]
                        else:
                            chosen = main_prop

                    mi, far = new_props[chosen]
                    th['mesh'][ti] = mi
                    th['scale'][ti] = int(round(sc * 4096.0))
                    th['far'][ti] = far
                    th['tint'][ti] = WHITE
                    # Seat cleanly on actual ground height
                    gy = at_gnd(b_xy[m_i])
                    if abs(th['p'][ti, 1] - gy) < 160.0:
                        th['p'][ti, 1] = gy
                    style_counts[s_tag] += 1

        print(f'Garden boundaries re-dressed across {len(runs)} runs: {dict(style_counts)}, '
              f'gates ajar={counts["gates_standing_ajar"]}, closed={counts["gates_closed"]}', flush=True)

    # Step 8: Insert new THNG rows & remap ROOM, HOLD, CFIT, finds.json
    remap = insert_things(sec, th, additions)
    counts['added_things'] = len(additions)

    # Verify strict invariants (DOOR, ROOM, HOLD, BODY/PNAM)
    assert sec[b'DOOR'] == door_bytes_before, 'DOOR section modified!'
    n_door_after = len(sec[b'DOOR']) // 32
    n_room_after = len(sec[b'ROOM']) // 84 if b'ROOM' in sec else 0
    n_hold_after = len(sec[b'HOLD']) // 48 if b'HOLD' in sec else 0
    assert n_door_after == n_door_before
    assert n_room_after == n_room_before
    assert n_hold_after == n_hold_before
    assert head[4] - head[3] == len(sec[b'BODY']) // bodies.BODY.itemsize
    assert head[4] - head[3] == len(sec[b'PNAM'].decode().rstrip('\0').split('\0'))

    print(f'AFTER:  DOOR={n_door_after} (unchanged), ROOM={n_room_after} (unchanged), HOLD={n_hold_after} (unchanged)', flush=True)
    print(f'Counts: {dict(sorted(counts.items()))}', flush=True)

    new_dir.mkdir(parents=True, exist_ok=True)
    finds = old_dir / 'finds.json'
    if finds.exists():
        records = json.loads(finds.read_text('utf8'))
        for rec in records:
            rec['thing'] = int(remap[rec['thing']])
        tmp_f = new_dir / 'finds.json.new'
        tmp_f.write_text(json.dumps(records, indent=2) + '\n', encoding='utf8', newline='\n')
        os.replace(tmp_f, new_dir / 'finds.json')

    addcar.save(str(new_dir / 'city.trc'), head, order, sec)
    print(f'fit_s_objects2 DONE in {time.time() - t_start:.1f}s', flush=True)


if __name__ == '__main__':
    refit(*sys.argv[1:3])
