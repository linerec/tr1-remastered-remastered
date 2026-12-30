"""run.py fit_s_roofs2 OLD NEW.
Round 5 realism upgrade: roofs, chimneys, gutters, downpipes, aerials/dishes, slates/tiles, and windows.
Idempotent from m9/out (or after prior fit steps); dynamic lookups only; climbing collision verified zero-hit.
"""
from collections import Counter, defaultdict
import json
import math
from math import atan2, cos, hypot, pi, sin
import os
from pathlib import Path
from random import Random
import struct
import sys
import time

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, uniform_filter
import shapely as g
from shapely.geometry import LineString, Point, Polygon

import addcar
import art
import bodies
import facade
import fit_climb
import fit_s_art
import kit
import textures
from holds import (
    AWNING, BAR, BEAM, HOLD, LADDER, LEDGE, LINE, NONE, PIPE, PRISM, PROP, ROPE, TOP,
    right, xyz,
)
from kit import M, rgb
from mesh import FRAME, MAT, PAINT, TRIM, VERTEX, WALL, Mesh
from pack import CHNK, FACADE, MESH, S, THING, tint565

PREFIX = 'roof2_'
WHITE = 0xffffffff

# Shared palette (sRGB -> linear calibrated against city_shaders.h)
BLACK_IRON = ('rubber', WHITE)
DARK_IRON = ('metal', rgb(34, 37, 41))
DARK_AERIAL = ('metal', rgb(64, 68, 74))
DARK_DISH = ('metal', rgb(52, 56, 62))
LEAD_BASE = ('metal', rgb(96, 102, 109))
LEAD_DARK = ('metal', rgb(66, 71, 77))
LEAD_LIGHT = ('metal', rgb(118, 124, 130))
TANK_IRON = ('metal', rgb(92, 98, 105))
TANK_RIB = ('metal', rgb(62, 66, 72))
TANK_RUST = ('rust', rgb(105, 76, 58))
GALV_DULL = ('metal', rgb(126, 130, 134))
MORTAR = ('concrete', rgb(156, 152, 142))
FLAUNCH = ('concrete', rgb(126, 120, 110))
SOOT_BRICK = ('brick_dark', rgb(72, 66, 62))
SOFFIT_WOOD = ('wood', rgb(56, 52, 48))
FASCIA_DARK = ('wood', rgb(48, 46, 44))
CLAY_RIDGE = ('tiles', rgb(172, 114, 92))
SLATE_RIDGE = ('slate', rgb(118, 124, 132))
SLATE_VERGE = ('slate', rgb(104, 110, 118))
CLAY_VERGE = ('tiles', rgb(164, 106, 86))
ROOF_GLASS = ('soot', rgb(74, 82, 88))
WARM_PANE = ('port', rgb(186, 146, 94))
COPING_STONE = ('sandstone', rgb(186, 178, 162))

LANDMARKS = set(
    'grand asteria lifeboat_house lighthouse cityhall theatre cinema market brewery '
    'waterworks powerstation fish_market ferry_terminal minster station castle football'.split()
)
MODERN_MODS = {
    'glass_a', 'glass_b', 'glass_fin', 'glass_dark',
    'ribbon', 'panel', 'panel_small', 'panel_balcony', 'panel_blank',
    'deco', 'deco_strip', 'deco_top', 'capping', 'lobby', 'lobby_door',
}
LISTED_MODS = {
    'timber_window', 'timber_blank', 'timber_oriel', 'timber_ground', 'timber_door',
    'timber_shop', 'timber_eaves', 'stone_hood', 'stone_pediment', 'stone_plain',
    'stone_arch', 'brick_wedge', 'brick_pair', 'cornice', 'balustrade',
    'shop_wood', 'shop_door', 'shop_awning', 'grand_door', 'arcade',
    'sash_6', 'sash_arch', 'house_ground_arch',
}
FRONT_NO_DISH_MODS = LISTED_MODS | {'house_door', 'house_ground', 'shop_plate', 'shop_plate_door'}
OLD_CLUTTER = {
    'ac_unit', 'roof_footac', 'duct', 'roof_footduct', 'vent',
    'roof_wash', 'roof_plant', 'roof_lift', 'aerial', 'roof_footaerial',
    'high_vent.16',
}


# ---------------------------------------------------------------------------------------------------- utilities
def atomic_write_bytes(path, data):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + '.tmp')
    tmp.write_bytes(data)
    os.replace(tmp, path)


def atomic_write_text(path, text):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + '.tmp')
    tmp.write_text(text, encoding='utf-8', newline='\n')
    os.replace(tmp, path)


def axis_of(t):
    a = int(t['yaw']) * pi / 32768.0
    return np.array([cos(a), sin(a)])


def orient2(p, d):
    return np.outer(p[:, 0], d) + np.outer(p[:, 1], right(d))


def rect2(c, d, a, b):
    return c + orient2(np.array([[-a, b], [a, b], [a, -b], [-a, -b]]), d)


def mesh_tris(m, index, lod=0):
    a, n = int(m['first'][lod]), int(m['count'][lod])
    return index[a:a + n].reshape(-1, 3)


def encode_mesh_pair(pair, near, far, flags=0):
    pts = [a.arrays()[0] for a in pair if len(a.arrays()[0])]
    p = np.concatenate(pts)
    scale = max(1 / 16, float(np.abs(p).max()) / 32000.0)
    row = np.zeros((), MESH)
    lo, hi = p.min(0), p.max(0)
    row['c'] = (lo + hi) * 0.5
    row['r'] = float(np.linalg.norm(hi - lo)) * 0.5
    row['scale'] = scale
    row['near'] = (near, far, 0)
    row['flags'] = flags
    vs, ixs, nv, ni = [], [], 0, 0
    for i, a in enumerate(pair):
        b, t, _ = a.finish(scale)
        row['first'][i], row['count'][i] = ni, len(t)
        vs.append(b)
        ixs.append(t + nv)
        nv, ni = nv + len(b), ni + len(t)
    row['first'][2], row['count'][2] = row['first'][1], row['count'][1]
    return row, np.concatenate(vs), np.concatenate(ixs)


def srgb_to_lin(x):
    x = np.clip(x, 0.0, 1.0)
    return np.where(x <= 0.04045, x / 12.92, ((x + 0.055) / 1.055) ** 2.4)


def lin_to_srgb(x):
    x = np.clip(x, 0.0, 1.0)
    return np.where(x <= 0.0031308, x * 12.92, 1.055 * np.power(x, 1.0 / 2.4) - 0.055)


def fbm_periodic(n, seed, octaves=(4, 8, 16, 32, 64), weights=(0.38, 0.28, 0.18, 0.10, 0.06)):
    """Seamless periodic 2D fractal noise on an n x n grid in [0, 1]."""
    rng = np.random.default_rng(seed)
    acc = np.zeros((n, n), np.float32)
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32) / n
    for freq, w in zip(octaves, weights):
        grid = rng.random((freq, freq), dtype=np.float32)
        u = xx * freq
        v = yy * freq
        i0 = np.floor(u).astype(np.int32) % freq
        j0 = np.floor(v).astype(np.int32) % freq
        i1 = (i0 + 1) % freq
        j1 = (j0 + 1) % freq
        fu = u - np.floor(u)
        fv = v - np.floor(v)
        fu = fu * fu * (3.0 - 2.0 * fu)
        fv = fv * fv * (3.0 - 2.0 * fv)
        val = (
            grid[j0, i0] * (1 - fu) * (1 - fv)
            + grid[j0, i1] * fu * (1 - fv)
            + grid[j1, i0] * (1 - fu) * fv
            + grid[j1, i1] * fu * fv
        )
        acc += w * val
    acc -= acc.min()
    if acc.max() > 1e-6:
        acc /= acc.max()
    return acc


def load_source_grain(paths, n=1024):
    """Load an existing photo texture as high-frequency natural grain (mean 0, unit-ish)."""
    for p in paths:
        if Path(p).exists():
            with Image.open(p) as im:
                arr = np.asarray(im.convert('RGB').resize((n, n), Image.LANCZOS), np.float32) / 255.0
            lum = arr @ np.array([0.299, 0.587, 0.114], np.float32)
            broad = uniform_filter(lum, size=n // 8, mode='wrap')
            grain = lum - broad
            sd = float(grain.std())
            if sd > 1e-4:
                grain = np.clip(grain / (sd * 2.5), -1.0, 1.0)
            return grain, arr
    return np.zeros((n, n), np.float32), None


# ---------------------------------------------------------------------------------------------------- Part 1: Textures
def make_slate_textures(art_root, n=1024):
    """Weathered Welsh/Cornish slates: sRGB #5b6066..#3f4348, wavy non-straight courses,
    slipped & replaced single slates, lap shadow, subtle lichen/moss."""
    rng = np.random.default_rng(19970501)
    grain, _ = load_source_grain([
        Path(art_root) / 'job_s_cx_walls/art/slate_b.png',
        Path(art_root) / 'job_s_cx_walls/art/slate_a.png',
    ], n)
    noise_hi = fbm_periodic(n, 101, (8, 16, 32, 64, 128), (0.28, 0.25, 0.22, 0.15, 0.10))
    noise_lo = fbm_periodic(n, 102, (2, 4, 8, 16), (0.40, 0.30, 0.20, 0.10))

    rows, cols = 10, 9  # 2.50m repeat -> ~25 cm gauge x 27.8 cm width
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    u = xx / n
    v = yy / n

    # Wavy, non-straight horizontal courses (sagging battens, subtle hand-laid wobble)
    row_wave = (
        0.085 * np.sin(2 * pi * u * 1.0 + 0.4)
        + 0.055 * np.sin(2 * pi * u * 2.0 + 1.9)
        + 0.045 * np.sin(2 * pi * (u * 3.0 + v * 1.0) + 0.7)
        + 0.040 * (noise_lo - 0.5)
    )
    rf = (v * rows + row_wave) % rows
    ri = np.floor(rf).astype(np.int32)
    ry = rf - np.floor(rf)  # 0 at top of exposed course, 1 at butt lip

    # Staggered vertical joints with slight width irregularity
    stagger = (ri % 2) * 0.5 + 0.04 * np.sin(ri * 2.17)
    cf = (u * cols + stagger + 0.03 * (noise_lo - 0.5)) % cols
    ci = np.floor(cf).astype(np.int32)
    cx = cf - np.floor(cf)

    # Individual slate properties (per-slate colour inside #3f4348..#5b6066)
    # Target linear range: #3f4348 = (0.049, 0.056, 0.065), #5b6066 = (0.105, 0.117, 0.133)
    pal_lo = np.array([0.049, 0.056, 0.065], np.float32)
    pal_hi = np.array([0.104, 0.116, 0.132], np.float32)
    tile_t = rng.uniform(0.12, 0.88, size=(rows, cols)).astype(np.float32)
    tile_warm = rng.uniform(-0.008, 0.008, size=(rows, cols)).astype(np.float32)
    tile_slip = np.zeros((rows, cols), np.float32)
    tile_tilt = np.zeros((rows, cols), np.float32)
    tile_replaced = np.zeros((rows, cols), bool)

    # Single slipped slates (5 per repeat) & single replaced slates (5 per repeat)
    for _ in range(5):
        r0, c0 = int(rng.integers(0, rows)), int(rng.integers(0, cols))
        tile_slip[r0, c0] = rng.uniform(0.14, 0.24)
        tile_tilt[r0, c0] = rng.uniform(-0.07, 0.07)
    for _ in range(5):
        r0, c0 = int(rng.integers(0, rows)), int(rng.integers(0, cols))
        tile_replaced[r0, c0] = True
        tile_t[r0, c0] = rng.choice([0.05, 0.94])

    # Apply per-slate slip + subtle tilt to bottom edge and joint
    slip = tile_slip[ri, ci]
    tilt = tile_tilt[ri, ci]
    ry_eff = np.clip(ry - slip + tilt * (cx - 0.5), 0.0, 1.0)

    # Base linear colour per slate
    t_map = tile_t[ri, ci][..., None]
    w_map = tile_warm[ri, ci][..., None]
    col = pal_lo * (1.0 - t_map) + pal_hi * t_map
    col[..., 0] += w_map[..., 0] * 0.8
    col[..., 2] -= w_map[..., 0] * 0.7

    # Subtle weathered grain + slate cleavage striations (slightly stronger horizontal/vertical grain)
    cleave = 0.55 * grain + 0.45 * (noise_hi - 0.5)
    col *= (1.0 + 0.18 * cleave[..., None])
    col *= (0.90 + 0.18 * noise_lo[..., None])

    # Exposed head-lap shadow (dark line just below upper slate butt at ry ~ 0..0.11)
    lap_shadow = np.clip(ry_eff / 0.13, 0.0, 1.0)
    lap_shadow = 0.48 + 0.52 * (lap_shadow ** 0.75)

    # Slipped slate dark gap exposed at top of slipped slate
    slip_gap = np.where((slip > 0.02) & (ry < slip), 0.34, 1.0)

    # Side joint dark groove (narrow 2-3 px gap between neighbouring slates)
    edge_x = np.minimum(cx, 1.0 - cx)
    joint_w = 0.032 + 0.015 * np.abs(noise_hi - 0.5)
    side_joint = np.clip(edge_x / joint_w, 0.0, 1.0)
    side_dark = 0.56 + 0.44 * side_joint

    # Subtle bevel highlight along bottom lip of slate (ry ~ 0.93..0.99)
    lip_chip = 0.96 + 0.03 * (noise_hi - 0.5)
    lip_hi = np.where((ry_eff > 0.92) & (ry_eff < lip_chip), 1.09, 1.0)

    # Subtle moss in select horizontal lap crevices & tiny pale coastal lichen flecks
    moss_mask = (
        np.clip((0.15 - ry_eff) / 0.15, 0.0, 1.0)
        * np.clip((noise_lo - 0.56) * 4.0, 0.0, 1.0)
        * np.clip((noise_hi - 0.42) * 3.0, 0.0, 1.0)
    )
    moss_col = np.array([0.052, 0.068, 0.026], np.float32)
    lichen_noise = fbm_periodic(n, 107, (16, 32, 64), (0.4, 0.35, 0.25))
    lichen_mask = np.clip((lichen_noise - 0.77) * 9.0, 0.0, 1.0) * np.clip((noise_lo - 0.48) * 3.5, 0.0, 1.0)
    lichen_col = np.array([0.165, 0.168, 0.132], np.float32)

    col = col * (lap_shadow * slip_gap * side_dark * lip_hi)[..., None]
    col = col * (1.0 - 0.58 * moss_mask[..., None]) + moss_col * (0.58 * moss_mask[..., None])
    col = col * (1.0 - 0.45 * lichen_mask[..., None]) + lichen_col * (0.45 * lichen_mask[..., None])

    # Final linear check: keep average squarely in #4a4f55 (between #3f4348 and #5b6066)
    col = np.clip(col, 0.012, 0.26)
    srgb = lin_to_srgb(col)

    # Height / Normal / Roughness / AO map
    height = (
        0.38 + 0.46 * ry_eff
        - 0.26 * (1.0 - side_joint)
        - 0.35 * (slip_gap < 0.5)
        + 0.07 * cleave
        + 0.06 * moss_mask
    )
    height = np.clip(height, 0.02, 0.99)
    ao = np.clip(0.55 + 0.45 * (lap_shadow * side_dark * slip_gap), 0.25, 1.0)
    rough = np.clip(0.68 + 0.22 * (1.0 - ry_eff) + 0.12 * moss_mask - 0.08 * tile_replaced[ri, ci], 0.50, 0.95)
    shape = textures.bumps(height, 2.35, 0.78, ao)
    shape[..., 2] = rough
    art.close(srgb)
    art.close(shape)
    rgba = np.dstack([np.clip(srgb, 0.0, 1.0), np.ones((n, n), np.float32)])
    return textures.image(rgba), textures.image(shape)


def make_tiles_textures(art_root, n=1024):
    """Weathered English clay plain tiles: rendered colour #7a4a38..#5e3a2d (NEVER bright orange).
    Accounts for city_shaders.h chunk multiplier vec3(0.74, 0.79, 0.82) on mat 26."""
    rng = np.random.default_rng(19970502)
    grain, _ = load_source_grain([
        Path(art_root) / 'job_s_cx_walls/art/tiles_b.png',
        Path(art_root) / 'job_s_cx_walls/art/tiles_a.png',
    ], n)
    noise_hi = fbm_periodic(n, 201, (8, 16, 32, 64, 128), (0.28, 0.25, 0.22, 0.15, 0.10))
    noise_lo = fbm_periodic(n, 202, (2, 4, 8, 16), (0.42, 0.28, 0.20, 0.10))

    rows, cols = 13, 12  # 2.10m repeat -> 16.2 cm gauge x 17.5 cm plain tile width
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    u = xx / n
    v = yy / n

    # Noticeably uneven hand-made clay tile courses (sagging roof timbers + slight camber wobble)
    row_wave = (
        0.13 * np.sin(2 * pi * u * 1.0 + 1.2)
        + 0.075 * np.sin(2 * pi * u * 2.0 + 0.3)
        + 0.055 * np.sin(2 * pi * (u * 3.0 - v * 1.0) + 2.1)
        + 0.065 * (noise_lo - 0.5)
    )
    rf = (v * rows + row_wave) % rows
    ri = np.floor(rf).astype(np.int32)
    ry = rf - np.floor(rf)

    stagger = (ri % 2) * 0.5 + 0.03 * np.sin(ri * 1.73)
    cf = (u * cols + stagger + 0.025 * (noise_lo - 0.5)) % cols
    ci = np.floor(cf).astype(np.int32)
    cx = cf - np.floor(cf)

    # Pre-shader linear targets so AFTER chunk * (0.74, 0.79, 0.82), final rendered colour sits in
    # #5e3a2d (lin 0.112, 0.042, 0.026) .. #7a4a38 (lin 0.195, 0.068, 0.039) -> pre-mult (0.145..0.245, 0.052..0.084, 0.031..0.048)
    # Keep saturation earthy brownish-clay, never bright orange!
    clay_dark = np.array([0.132, 0.050, 0.031], np.float32)
    clay_mid = np.array([0.184, 0.068, 0.040], np.float32)
    clay_light = np.array([0.232, 0.084, 0.048], np.float32)
    clay_burnt = np.array([0.095, 0.044, 0.032], np.float32)

    tile_t = rng.uniform(0.0, 1.0, size=(rows, cols)).astype(np.float32)
    tile_slip = np.zeros((rows, cols), np.float32)
    tile_tilt = np.zeros((rows, cols), np.float32)
    tile_burnt = rng.random(size=(rows, cols)) < 0.14
    tile_replaced = np.zeros((rows, cols), bool)

    for _ in range(7):
        r0, c0 = int(rng.integers(0, rows)), int(rng.integers(0, cols))
        tile_slip[r0, c0] = rng.uniform(0.14, 0.24)
        tile_tilt[r0, c0] = rng.uniform(-0.08, 0.08)
    for _ in range(7):
        r0, c0 = int(rng.integers(0, rows)), int(rng.integers(0, cols))
        tile_replaced[r0, c0] = True
        tile_t[r0, c0] = rng.uniform(0.75, 0.96)
        tile_burnt[r0, c0] = False

    slip = tile_slip[ri, ci]
    tilt = tile_tilt[ri, ci]
    ry_eff = np.clip(ry - slip + tilt * (cx - 0.5), 0.0, 1.0)

    t_map = tile_t[ri, ci][..., None]
    col = np.where(
        t_map < 0.5,
        clay_dark * (1.0 - t_map * 2.0) + clay_mid * (t_map * 2.0),
        clay_mid * (1.0 - (t_map - 0.5) * 2.0) + clay_light * ((t_map - 0.5) * 2.0),
    )
    col = np.where(tile_burnt[ri, ci][..., None], clay_burnt, col)

    # Natural weathered clay mottling + soot/ageing toward upper overlap
    mottle = 0.5 * grain + 0.5 * (noise_hi - 0.5)
    col *= (1.0 + 0.20 * mottle[..., None])
    col *= (0.86 + 0.24 * noise_lo[..., None])
    # Slightly weathered darker top of each tile, crisper terracotta butt
    col *= (0.86 + 0.18 * ry_eff[..., None])

    # Deep course lap shadow (keeps tiled courses crisp even at 40m!)
    lap_shadow = np.clip(ry_eff / 0.16, 0.0, 1.0)
    lap_shadow = 0.40 + 0.60 * (lap_shadow ** 0.70)
    slip_gap = np.where((slip > 0.02) & (ry < slip), 0.30, 1.0)

    edge_x = np.minimum(cx, 1.0 - cx)
    joint_w = 0.048 + 0.015 * np.abs(noise_hi - 0.5)
    side_joint = np.clip(edge_x / joint_w, 0.0, 1.0)
    side_dark = 0.52 + 0.48 * side_joint

    # Subtle moss in damp laps & warm grey lichen specks
    moss_mask = (
        np.clip((0.18 - ry_eff) / 0.18, 0.0, 1.0)
        * np.clip((noise_lo - 0.53) * 3.8, 0.0, 1.0)
        * np.clip((noise_hi - 0.38) * 3.0, 0.0, 1.0)
    )
    moss_col = np.array([0.058, 0.072, 0.026], np.float32)
    lichen_noise = fbm_periodic(n, 207, (16, 32, 64), (0.4, 0.35, 0.25))
    lichen_mask = np.clip((lichen_noise - 0.78) * 8.5, 0.0, 1.0) * np.clip((noise_lo - 0.46) * 3.0, 0.0, 1.0)
    lichen_col = np.array([0.195, 0.185, 0.145], np.float32)

    col = col * (lap_shadow * slip_gap * side_dark)[..., None]
    col = col * (1.0 - 0.55 * moss_mask[..., None]) + moss_col * (0.55 * moss_mask[..., None])
    col = col * (1.0 - 0.40 * lichen_mask[..., None]) + lichen_col * (0.40 * lichen_mask[..., None])
    col = np.clip(col, 0.015, 0.32)
    srgb = lin_to_srgb(col)

    # Strong plain-tile height & lap normal
    camber = 0.08 * np.sin(pi * cx)
    height = (
        0.34 + 0.48 * ry_eff + camber
        - 0.28 * (1.0 - side_joint)
        - 0.35 * (slip_gap < 0.5)
        + 0.06 * mottle
        + 0.06 * moss_mask
    )
    height = np.clip(height, 0.02, 0.99)
    ao = np.clip(0.50 + 0.50 * (lap_shadow * side_dark * slip_gap), 0.22, 1.0)
    rough = np.clip(0.74 + 0.20 * (1.0 - ry_eff) + 0.10 * moss_mask, 0.60, 0.96)
    shape = textures.bumps(height, 2.60, 0.84, ao)
    shape[..., 2] = rough
    art.close(srgb)
    art.close(shape)
    rgba = np.dstack([np.clip(srgb, 0.0, 1.0), np.ones((n, n), np.float32)])
    return textures.image(rgba), textures.image(shape)


def make_lead_flat_textures(art_root, n=1024):
    """Weathered British rolled lead flat roof sheet (replaces felt layer in-place).
    Muted oxidized blue-grey lead #4f545b..#646970 with subtle wood-core roll seams & damp patina."""
    grain, _ = load_source_grain([Path(art_root) / 'job_s_cx_walls/art/felt_a.png'], n)
    noise_hi = fbm_periodic(n, 301, (8, 16, 32, 64), (0.35, 0.30, 0.20, 0.15))
    noise_lo = fbm_periodic(n, 302, (2, 4, 8), (0.50, 0.30, 0.20))

    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    u = xx / n
    v = yy / n

    # 4 lead bays across 3.0m (0.75m lead sheet roll pitch) + 1 subtle transverse drip step
    bay = (u * 4.0) % 1.0
    roll_d = np.minimum(bay, 1.0 - bay)
    roll = np.exp(-((roll_d / 0.022) ** 2))  # raised wooden-core lead roll rib
    roll_shadow = 1.0 - 0.24 * np.exp(-(((bay - 0.035) / 0.025) ** 2))
    drip_d = np.abs(v - 0.5)
    drip_shadow = 1.0 - 0.14 * np.exp(-((drip_d / 0.012) ** 2))

    # Oxidized lead carbonate grey with subtle rain streaks & damp darkening
    base = np.array([0.084, 0.090, 0.098], np.float32)
    streak = fbm_periodic(n, 305, (4, 16, 32), (0.4, 0.35, 0.25))
    col = base * (0.80 + 0.34 * noise_lo[..., None] + 0.12 * grain[..., None])
    # Slightly brighter chalky carbonate highlights along raised rolls
    col = col * (roll_shadow * drip_shadow)[..., None] + roll[..., None] * np.array([0.028, 0.030, 0.032], np.float32)
    # Subtle dark rain-water pooling stains
    pool = np.clip((0.36 - streak) * 3.0, 0.0, 1.0)
    col *= (1.0 - 0.22 * pool[..., None])
    col = np.clip(col, 0.025, 0.22)
    srgb = lin_to_srgb(col)

    height = np.clip(0.50 + 0.34 * roll + 0.06 * (noise_hi - 0.5) + 0.04 * grain - 0.08 * np.exp(-((drip_d / 0.008) ** 2)), 0.05, 0.98)
    ao = np.clip(0.76 + 0.24 * (roll_shadow * drip_shadow) - 0.10 * pool, 0.40, 1.0)
    rough = np.clip(0.72 + 0.16 * (noise_hi - 0.5) - 0.10 * roll + 0.08 * pool, 0.55, 0.92)
    shape = textures.bumps(height, 1.75, 0.74, ao)
    shape[..., 2] = rough
    art.close(srgb)
    art.close(shape)
    rgba = np.dstack([np.clip(srgb, 0.0, 1.0), np.ones((n, n), np.float32)])
    return textures.image(rgba), textures.image(shape)


def make_roof_marks_sheet(n=1024):
    """Single 2x2 alpha-cutout sheet (flags=32769) with 8px transparent gutters + colour bleed:
    (0,0) north-side roof moss cushions, (1,0) coastal lichen rosettes,
    (0,1) dark chimney soot wash fan, (1,1) slipped/replaced tile cluster."""
    half = n // 2
    inner = half - 16
    c_sheet = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    s_sheet = Image.new('RGBA', (n, n), (128, 128, 220, 255))

    yy, xx = np.mgrid[0:inner, 0:inner].astype(np.float32) / inner
    cx, cy = xx - 0.5, yy - 0.5
    rad = np.hypot(cx, cy) * 2.0

    def paste_cell(gx, gy, col_lin, alpha, height, rough_val):
        srgb = lin_to_srgb(np.clip(col_lin, 0.004, 0.95))
        c_bled, a_bled = art.bleed(srgb.astype(np.float32), np.clip(alpha, 0.0, 1.0).astype(np.float32))
        ao = np.clip(0.68 + 0.32 * height, 0.35, 1.0)
        shp = textures.bumps(np.clip(height, 0.05, 0.98), 1.35, rough_val, ao)
        col_rgba = np.dstack([c_bled, a_bled])
        col_pad = np.pad(col_rgba, ((8, 8), (8, 8), (0, 0)), mode='edge')
        col_pad[:8, :, 3] = col_pad[-8:, :, 3] = col_pad[:, :8, 3] = col_pad[:, -8:, 3] = 0.0
        shp_pad = np.pad(shp, ((8, 8), (8, 8), (0, 0)), mode='edge')
        c_sheet.paste(textures.image(col_pad), (gx * half, gy * half))
        s_sheet.paste(textures.image(shp_pad), (gx * half, gy * half))

    # Cell (0,0): North-side moss micro-tufts clinging along horizontal tile laps (crisp organic stipple for cutout)
    n1 = fbm_periodic(inner, 401, (4, 8, 16, 32, 64), (0.24, 0.24, 0.22, 0.18, 0.12))
    n2 = fbm_periodic(inner, 402, (12, 24, 48, 96), (0.30, 0.30, 0.25, 0.15))
    lap_band = np.clip((np.cos(2 * pi * (yy * 6.0 + 0.14 * n1)) + 0.18) * 1.18, 0.0, 1.0)
    envelope = np.clip(1.0 - rad * 1.15, 0.0, 1.0)
    tufts = envelope * (0.45 + 0.55 * lap_band) * (0.28 + 1.32 * n1) * (0.45 + 0.95 * n2)
    alpha_moss = np.clip((tufts - 0.31) * 4.5, 0.0, 1.0) * (1.0 - np.clip((rad - 0.86) * 7.0, 0.0, 1.0))
    moss_dark = np.array([0.036, 0.050, 0.020], np.float32)
    moss_mid = np.array([0.058, 0.076, 0.028], np.float32)
    moss_tip = np.array([0.082, 0.098, 0.038], np.float32)
    t_m = np.clip(n2 * 1.20 - 0.1, 0.0, 1.0)[..., None]
    col_moss = np.where(t_m < 0.55, moss_dark * (1 - t_m / 0.55) + moss_mid * (t_m / 0.55),
                        moss_mid * (1 - (t_m - 0.55) / 0.45) + moss_tip * ((t_m - 0.55) / 0.45))
    paste_cell(0, 0, col_moss, alpha_moss, 0.44 + 0.48 * alpha_moss * n2, 0.94)

    # Cell (1,0): Subtle coastal crustose lichen rosettes (weathered sage-grey & muted pale-stone, NEVER bright yellow!)
    rng = np.random.default_rng(403)
    n3 = fbm_periodic(inner, 404, (12, 24, 48, 96), (0.30, 0.30, 0.25, 0.15))
    alpha_lich = np.zeros((inner, inner), np.float32)
    warm_lich = np.zeros((inner, inner), np.float32)
    for k in range(42):
        px, py = rng.uniform(0.14, 0.86), rng.uniform(0.14, 0.86)
        rr = rng.uniform(0.018, 0.058)
        d = np.hypot(xx - px, yy - py) / rr + 0.42 * (n3 - 0.5)
        spot = np.clip((1.0 - d) * 3.8, 0.0, 1.0)
        alpha_lich = np.maximum(alpha_lich, spot)
        if k % 4 == 0:
            warm_lich = np.maximum(warm_lich, spot)
    alpha_lich *= (1.0 - np.clip((rad - 0.86) * 7.0, 0.0, 1.0))
    lich_grey = np.array([0.088, 0.094, 0.084], np.float32)
    lich_ochre = np.array([0.118, 0.114, 0.088], np.float32)
    col_lich = (lich_grey * (1 - warm_lich[..., None]) + lich_ochre * warm_lich[..., None]) * (0.82 + 0.28 * n3[..., None])
    paste_cell(1, 0, col_lich, alpha_lich, 0.54 + 0.22 * alpha_lich, 0.90)

    # Cell (0,1): Chimney soot wash fan (broken fine coal-soot stipple radiating downslope from chimney apron)
    n4 = fbm_periodic(inner, 405, (6, 12, 24, 48), (0.26, 0.28, 0.26, 0.20))
    n5 = fbm_periodic(inner, 406, (16, 32, 64, 96), (0.25, 0.30, 0.25, 0.20))
    fan_w = 0.26 + 0.26 * yy
    horiz = np.clip(1.0 - np.abs(cx) / fan_w, 0.0, 1.0)
    vert = np.clip(1.0 - yy * 1.08, 0.0, 1.0) ** 0.85 * np.clip(yy / 0.04, 0.0, 1.0)
    streaks = 0.35 + 0.65 * np.sin(2 * pi * (xx * 15.0 + 0.28 * n4))
    stipple = (0.35 + 0.95 * n5) * (0.52 + 0.58 * n4 + 0.35 * streaks)
    alpha_soot = np.clip((horiz * vert * stipple - 0.32) * 3.8, 0.0, 1.0)
    col_soot = np.array([0.015, 0.014, 0.014], np.float32) * (0.75 + 0.50 * n5[..., None])
    paste_cell(0, 1, col_soot, alpha_soot, 0.48 - 0.08 * alpha_soot, 0.95)

    # Cell (1,1): Slipped/replaced weathered slate-tile cluster
    alpha_slip = np.zeros((inner, inner), np.float32)
    col_slip = np.full((inner, inner, 3), np.array([0.068, 0.074, 0.082], np.float32))
    h_slip = np.full((inner, inner), 0.45, np.float32)
    n6 = fbm_periodic(inner, 407, (8, 16, 32, 64), (0.3, 0.3, 0.25, 0.15))
    pieces = [
        (0.32, 0.40, 0.16, 0.22, -0.07, np.array([0.044, 0.050, 0.058], np.float32)),
        (0.56, 0.46, 0.17, 0.23, 0.05, np.array([0.098, 0.108, 0.122], np.float32)),
        (0.45, 0.66, 0.16, 0.21, -0.04, np.array([0.056, 0.062, 0.070], np.float32)),
        (0.68, 0.64, 0.15, 0.20, 0.08, np.array([0.048, 0.054, 0.062], np.float32)),
    ]
    for px, py, pw, ph, ang, cval in pieces:
        dx, dy = xx - px, yy - py
        ca, sa = cos(ang), sin(ang)
        lx, ly = dx * ca - dy * sa, dx * sa + dy * ca
        in_box = (np.abs(lx) < pw * 0.5) & (np.abs(ly) < ph * 0.5)
        edge = np.minimum(pw * 0.5 - np.abs(lx), ph * 0.5 - np.abs(ly))
        a_p = np.clip(edge * 60.0, 0.0, 1.0)
        mask = in_box & (a_p > 0.1)
        alpha_slip = np.where(mask, np.maximum(alpha_slip, a_p), alpha_slip)
        col_slip = np.where(mask[..., None], cval * (0.85 + 0.30 * n6[..., None]), col_slip)
        h_slip = np.where(mask, 0.55 + 0.32 * ((ly + ph * 0.5) / ph), h_slip)
    paste_cell(1, 1, col_slip, alpha_slip, h_slip, 0.72)

    return c_sheet, s_sheet


def update_city_tex(old_dir, new_dir, sec):
    """Replace slate, tiles, felt layers in-place (+0 layers) and append 1 layer roof_marks (+2.8 MB)."""
    mt = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8).copy()
    names = sec[b'MATS'].decode().split('\0')
    tail = names[len(mt):]
    names = names[:len(mt)]

    raw = (Path(old_dir) / 'city.tex').read_bytes()
    h = list(struct.unpack_from('<8I', raw))
    if h[0] != 0x58455454 or h[1] != textures.N:
        raise RuntimeError('Unexpected city.tex header')
    n_layers, mips = h[2], h[3]

    idx_slate = names.index('slate')
    idx_tiles = names.index('tiles')
    idx_felt = names.index('felt')
    lay_slate = int(round(mt[idx_slate, 0]))
    lay_tiles = int(round(mt[idx_tiles, 0]))
    lay_felt = int(round(mt[idx_felt, 0]))

    art_root = Path('build/street')
    c_slate, s_slate = make_slate_textures(art_root)
    c_tiles, s_tiles = make_tiles_textures(art_root)
    c_felt, s_felt = make_lead_flat_textures(art_root)
    c_marks, s_marks = make_roof_marks_sheet()

    enc_c = textures.encode([c_slate, c_tiles, c_felt, c_marks], fit_s_art.TEXCONV, True)
    enc_s = textures.encode([s_slate, s_tiles, s_felt, s_marks], fit_s_art.TEXCONV, False)
    replacements = {lay_slate: 0, lay_tiles: 1, lay_felt: 2}

    out = []
    at = 32
    for enc_set in (enc_c, enc_s):
        for m in range(mips):
            page_sz = max(1, (h[1] >> m) + 3 >> 2) ** 2 * 16
            block = bytearray(raw[at:at + n_layers * page_sz])
            for lay_id, k in replacements.items():
                block[lay_id * page_sz:(lay_id + 1) * page_sz] = enc_set[k][m]
            out.append(bytes(block))
            out.append(enc_set[3][m])  # append 1 new layer (roof_marks)
            at += n_layers * page_sz

    tail_tex = raw[at:]
    new_layer = n_layers
    h[2] = n_layers + 1
    payload = struct.pack('<8I', *h) + b''.join(out) + tail_tex
    if len(payload) > 330_000_000:
        raise ValueError(f'city.tex exceeds 330 MB: {len(payload)}')
    atomic_write_bytes(Path(new_dir) / 'city.tex', payload)

    # Update MTAB rows for slate, tiles, felt and append roof_marks
    mt[idx_slate, 1] = 1.0 / (2.50 * M)
    mt[idx_slate, 2] = 1.0
    mt[idx_slate, 3] = 2.0 / 100.0 * M
    mt[idx_slate, 4:7] = (1.0, 1.0, 1.0)
    mt[idx_slate, 7] = float(art.DEEP | art.BEDS)

    mt[idx_tiles, 1] = 1.0 / (2.10 * M)
    mt[idx_tiles, 2] = 1.0
    mt[idx_tiles, 3] = 2.2 / 100.0 * M
    mt[idx_tiles, 4:7] = (1.0, 1.0, 1.0)
    mt[idx_tiles, 7] = float(art.DEEP | art.BEDS)

    mt[idx_felt, 1] = 1.0 / (3.00 * M)
    mt[idx_felt, 2] = 1.0
    mt[idx_felt, 3] = 0.0
    mt[idx_felt, 4:7] = (1.0, 1.0, 1.0)
    mt[idx_felt, 7] = float(art.BEDS)

    roof_marks_id = len(mt)
    names.append('roof_marks')
    mt = np.vstack([mt, np.array([[float(new_layer), 1.0, 1.0, 0.0, 1.0, 1.0, 1.0, 32769.0]], '<f4')])
    sec[b'MTAB'] = mt.tobytes()
    sec[b'MATS'] = '\0'.join(names + tail).encode()
    print(
        f'city.tex updated: layers {n_layers} -> {h[2]} ({len(payload) / (1024 * 1024):.2f} MB), '
        f'replaced slate={lay_slate}, tiles={lay_tiles}, felt={lay_felt}, added roof_marks={new_layer} (mat {roof_marks_id})',
        flush=True,
    )
    return roof_marks_id


# ---------------------------------------------------------------------------------------------------- Part 2: Windows & Eaves
def _wall_with_sill_shadow(m, w, h, ow, y0, y1, rise=0.0, fine=True, reveal=50.0,
                           lining_mat=WALL, lime=False, sill_shadow=True, sill_over=46.0, sill_t=34.0):
    """Window wall with crisp 10cm reveal and baked downward shadow directly beneath the projecting sill."""
    head = facade._arc(ow, y1, rise, 10 if fine else 4)
    a, b = -ow / 2.0, ow / 2.0

    def panel(x0, u0, x1, v0):
        if x1 - x0 < 0.5 or v0 - u0 < 0.5:
            return
        if lime:
            facade.plaster(m, x0, u0, x1, v0)
        else:
            m.rect(x0, u0, x1, v0, 0, WALL)

    if sill_shadow and y0 > sill_t + 16.0:
        sa = max(-w / 2.0, a - sill_over)
        sb = min(w / 2.0, b + sill_over)
        sy_top = y0 - sill_t
        sy_mid = max(0.0, sy_top - 22.0)
        sy_bot = max(0.0, sy_top - 64.0)

        # Left & right outer wall flanking the sill shadow zone
        panel(-w / 2.0, 0, sa, h)
        panel(sb, 0, w / 2.0, h)
        # Narrow strips between sill overhang and jamb above sill_top
        panel(sa, sy_top, a, h)
        panel(b, sy_top, sb, h)
        # Clear wall below the sill shadow
        panel(sa, 0, sb, sy_bot)
        # Lower shadow gradient (sy_bot -> sy_mid: ao 1.0 -> 0.52)
        if sy_mid > sy_bot + 1.0:
            m.poly([(sa, sy_bot, 0), (sb, sy_bot, 0), (sb, sy_mid, 0), (sa, sy_mid, 0)],
                   WALL, [1.0, 1.0, 0.52, 0.52])
        # Deep contact shadow directly under the sill lip (sy_mid -> sy_top: ao 0.52 -> 0.24)
        if sy_top > sy_mid + 1.0:
            m.poly([(sa, sy_mid, 0), (sb, sy_mid, 0), (sb, sy_top, 0), (sa, sy_top, 0)],
                   WALL, [0.52, 0.52, 0.24, 0.24])
        # Behind sill body
        panel(a, sy_top, b, y0)
    else:
        panel(-w / 2.0, 0, a, h)
        panel(b, 0, w / 2.0, h)
        if y0 > 1.0:
            panel(a, 0, b, y0)

    # Arch head + deep reveal soffit/jambs/sill return
    for (x, y), (u, v) in zip(head[:-1], head[1:]):
        m.poly([(x, y, 0), (u, v, 0), (u, h, 0), (x, h, 0)], WALL)
        m.poly([(x, y, 0), (x, y, -reveal), (u, v, -reveal), (u, v, 0)], lining_mat, [0.92, 0.44, 0.44, 0.92])
    top = head[0, 1]
    m.poly([(a, y0, -reveal), (a, y0, 0), (a, top, 0), (a, top, -reveal)][::-1],
           lining_mat, [0.52, 0.94, 0.94, 0.52][::-1])
    m.poly([(b, y0, 0), (b, y0, -reveal), (b, top, -reveal), (b, top, 0)][::-1],
           lining_mat, [0.94, 0.52, 0.52, 0.94][::-1])
    m.poly([(a, y0, -reveal), (b, y0, -reveal), (b, y0, 0), (a, y0, 0)][::-1],
           lining_mat, [0.68, 0.68, 1.0, 1.0][::-1])
    return head


def _sill_shadowed(m, ow, y0, over=46.0, deep=52.0, t=34.0, s=TRIM, fine=True):
    """Projecting stone sill with deep shadowed underside (ao=0.28) and crisp top drip."""
    x = ow / 2.0 + over
    if fine:
        # Underside face in deep shadow
        m.poly([(-x, y0 - t, 0), (x, y0 - t, 0), (x, y0 - t, deep - 6), (-x, y0 - t, deep - 6)][::-1], s, 0.26)
        # Drip edge + crisp front nosing + weathered top slope
        m.poly([(-x, y0 - t, deep - 6), (x, y0 - t, deep - 6), (x, y0 - t + 6, deep), (-x, y0 - t + 6, deep)], s, 0.55)
        m.poly([(-x, y0 - t + 6, deep), (x, y0 - t + 6, deep), (x, y0 - 11, deep), (-x, y0 - 11, deep)], s, 0.96)
        m.poly([(-x, y0 - 11, deep), (x, y0 - 11, deep), (x, y0 - 6, deep - 5), (-x, y0 - 6, deep - 5)], s, 1.0)
        m.poly([(-x, y0 - 6, deep - 5), (x, y0 - 6, deep - 5), (x, y0, 0), (-x, y0, 0)], s, 1.0)
        # Closed ends
        for side_x, flip in ((-x, 1), (x, -1)):
            pts = [
                (side_x, y0 - t, 0), (side_x, y0 - t, deep - 6), (side_x, y0 - t + 6, deep),
                (side_x, y0 - 11, deep), (side_x, y0 - 6, deep - 5), (side_x, y0, 0),
            ]
            m.poly(pts[::flip], s, 0.78)
    else:
        m.poly([(-x, y0 - t, 0), (x, y0 - t, 0), (x, y0 - t, deep), (-x, y0 - t, deep)][::-1], s, 0.26)
        m.poly([(-x, y0 - t, deep), (x, y0 - t, deep), (x, y0 - 8, deep), (-x, y0 - 8, deep)], s, 0.95)
        m.poly([(-x, y0 - 8, deep), (x, y0 - 8, deep), (x, y0, 0), (-x, y0, 0)], s, 1.0)
        for side_x, flip in ((-x, 1), (x, -1)):
            m.poly([(side_x, y0 - t, 0), (side_x, y0 - t, deep), (side_x, y0 - 8, deep), (side_x, y0, 0)][::flip], s, 0.78)


def _glazing_crisp(m, w, h, ow, y0, y1, z, kind='sash', cols=2, rows=1, rise=0.0, fine=True,
                   frame=FRAME, pane='glass', f=28.0, b=16.0):
    """Crisp sash/casement glazing with legible glazing bars both near and in far tModule portraits."""
    a, c = -ow / 2.0, ow / 2.0
    inner = y1 - rise

    def glass(x0, v0, x1, v1, zz):
        m.poly([(x0, v0, zz), (x1, v0, zz), (x1, v1, zz), (x0, v1, zz)], pane,
               uv=[(x / w + 0.5, y / h) for x, y in ((x0, v0), (x1, v0), (x1, v1), (x0, v1))])

    def arched(low, zz):
        head = facade._arc(ow, y1, rise, 10 if fine else 4)
        pts = [(a, low, zz), (c, low, zz)] + [(x, y, zz) for x, y in head[::-1]]
        m.poly(pts, pane, uv=[(x / w + 0.5, y / h) for x, y, _ in pts])

    def mbar(x0, v0, x1, v1, zz, d):
        if fine:
            m.box(x0, v0, zz - d, x1, v1, zz, frame, skip='b', ao=1.0)
        else:
            m.rect(x0, v0, x1, v1, zz, frame, ao=1.0)

    if not fine:
        arched(y0, z - 22 if kind == 'sash' else z - 16)

    # Outer sash/casement box frame (crisp painted white/cream, ao=1.0)
    mbar(a, y0, a + f, inner, z, 28)
    mbar(c - f, y0, c, inner, z, 28)
    mbar(a + f, y0, c - f, y0 + f * 1.25, z, 28)
    if rise <= 0:
        mbar(a + f, y1 - f, c - f, y1, z, 28)

    if kind == 'sash':
        mid = (y0 + y1) * 0.5
        if fine:
            for x in (a + f, c - f - 14):
                m.box(x, y0 + f, z - 26, x + 14, mid, z - 12, frame, 'bdu', ao=1.0)
                m.box(x, mid, z - 16, x + 14, inner, z, frame, 'bdu', ao=1.0)
            m.extrude([(z - 24, mid - 22), (z - 8, mid - 22), (z - 4, mid - 16), (z - 4, mid)],
                      a + f, c - f, frame, ao=1.0, caps=False)
            glass(a + f, y0 + f, c - f, mid, z - 22)
            if rise > 0:
                arched(mid, z - 12)
            else:
                glass(a + f, mid, c - f, y1 - f, z - 12)
        # Bold meeting rail
        mbar(a + f, mid - 15, c - f, mid + 15, z - 2, 24)
        # Vertical glazing bars in both sashes (ensure >= 2 cols so NO flat panes!)
        for i in range(1, cols):
            x = a + (c - a) * i / cols
            mbar(x - b / 2, y0 + f, x + b / 2, mid - 14, z - 14, 14)
            mbar(x - b / 2, mid + 14, x + b / 2, y1 - f * (rise <= 0), z - 4, 14)
        # Horizontal glazing bars inside upper and lower sashes
        for j in range(1, rows):
            for lo, hi, zz in ((y0 + f, mid - 14, z - 14), (mid + 14, inner if rise > 0 else y1 - f, z - 4)):
                y = lo + (hi - lo) * j / rows
                mbar(a + f, y - b / 2, c - f, y + b / 2, zz, 14)
    else:
        if fine:
            if rise > 0:
                arched(y0, z - 16)
            else:
                glass(a + f, y0 + f, c - f, y1 - f, z - 16)
        for i in range(1, cols):
            x = a + (c - a) * i / cols
            mbar(x - b / 2, y0 + f, x + b / 2, y1 - f * (rise <= 0), z - 2, 18)
        for j in range(1, rows):
            y = y0 + f + (inner - y0 - f) * j / rows
            mbar(a + f, y - b / 2, c - f, y + b / 2, z - 4, 16)


def make_window_module(w, h, ow, y0, y1, reveal=48.0, kind='sash', cols=2, rows=1, head='lintel',
                       rise=0.0, rail=False, band=False, apron=None, sills=True, lining_mat=WALL,
                       frame=FRAME, f=28.0, b=16.0, vent=False):
    def make(fine):
        m = Mesh()
        # Authentic 10-12 cm reveal (~44-56 units) so painted white frames catch daylight cleanly
        depth = reveal + 10.0 if fine and kind == 'sash' else reveal
        _wall_with_sill_shadow(m, w, h, ow, y0, y1, rise, fine, depth, lining_mat, sill_shadow=sills)
        _glazing_crisp(m, w, h, ow, y0, y1, -depth + 26.0, kind, cols, rows, rise, fine, frame, f=f, b=b)
        if fine and kind == 'sash':
            for x in (-ow / 2.0, ow / 2.0 - 14.0):
                m.box(x, y0, -depth + 24, x + 14.0, y1 - rise, -depth + 46, frame, 'bdu', ao=0.95)
            if not rise:
                m.extrude([(-depth + 24, y1 - 15), (-depth + 44, y1 - 15), (-depth + 48, y1 - 8), (-depth + 48, y1)],
                          -ow / 2.0, ow / 2.0, frame, ao=0.95, caps=False)
            if head in ('wedge', 'architrave', 'hood', 'pediment', 'voussoir'):
                for s in (-1, 1):
                    facade.stile(m, s * (ow / 2.0 + 15), 15, y0, y1 - rise, 0, 26 if head != 'wedge' else 12, TRIM)
        if fine and vent:
            facade.air_brick(m, -w / 2.0 + 134)
        if sills:
            _sill_shadowed(m, ow, y0, fine=fine)
        facade.surround(m, ow, y0, y1, head, fine, rise)
        if rail:
            facade.guard(m, -ow / 2.0 - 30, ow / 2.0 + 30, y0, 330, 96, fine)
            m.box(-ow / 2.0 - 46, y0 - 26, 0, ow / 2.0 + 46, y0, 104, TRIM, 'b')
        if band:
            facade.string(m, w, 0)
        if apron:
            m.box(-ow / 2.0, y0 - 34 - apron, 0, ow / 2.0, y0 - 40, 14, TRIM, 'b', bevel=4 if fine else 0)
        return m
    return make


def make_bay_module(w, h, ow, y0, y1, deep=300.0):
    """Canted Victorian bay window: adds 2-over-2 glazing bars, true 10cm reveal, and sill shadows."""
    def make(fine):
        m = Mesh()
        a, c, k = -ow / 2.0, ow / 2.0, ow * 0.27
        m.rect(-w / 2.0, 0, a, h, 0, WALL)
        m.rect(c, 0, w / 2.0, h, 0, WALL)
        m.rect(a, 0, c, h, 0, WALL, 0.55)
        plan = [(a, 0), (a + k, deep), (c - k, deep), (c, 0)]
        for (x, z), (u, v) in zip(plan[:-1], plan[1:]):
            side = Mesh()
            length = math.hypot(u - x, v - z)
            hole = length - 140.0
            _wall_with_sill_shadow(side, length, h, hole, y0, y1, 0, fine, 50.0, sill_shadow=True, sill_over=30.0)
            _glazing_crisp(side, length, h, hole, y0, y1, -24.0, 'sash', 2, 1, 0, fine, FRAME, f=24.0, b=15.0)
            _sill_shadowed(side, hole, y0, over=30.0, deep=28.0, fine=fine)
            side.box(-length / 2.0, y1, 0, length / 2.0, y1 + 96, 10, TRIM, 'b')
            side.box(-length / 2.0, h - 60, 0, length / 2.0, h, 22, TRIM, 'b')
            m.add(side, ((x + u) / 2.0, 0, (z + v) / 2.0), -math.degrees(math.atan2(v - z, u - x)))
        m.poly([(x, 0, z) for x, z in plan][::-1], TRIM, 0.35)
        m.poly([(x, h, z) for x, z in plan], TRIM)
        return m
    return make


def make_timber_window_module(w, h, kind='window', brace=1):
    """Tudor/half-timbered windows with full 10cm reveal, crisp leaded/wooden bars, and sill shadow."""
    def make(fine):
        m = Mesh()
        m.box(-w / 2.0, 0, -316, w / 2.0, h, 0, WALL, 'bfud')
        ow, y0, y1 = (w * 0.46, h * 0.36, h * 0.84) if kind != 'blank' else (0, 0, 0)
        if kind == 'window':
            _wall_with_sill_shadow(m, w, h, ow, y0, y1, 0, fine, 52.0, lime=fine, sill_shadow=True, sill_over=44.0, sill_t=40.0)
            _glazing_crisp(m, w, h, ow, y0, y1, -28.0, 'casement', 3, 4 if fine else 2, 0, fine, TRIM, f=22.0, b=13.0)
            facade.beam(m, (-ow / 2.0 - 50, y0 - 20), (ow / 2.0 + 50, y0 - 20), 56, 32, fine=fine)
        elif kind == 'oriel':
            box_ = Mesh()
            d = 230.0
            m.rect(-w / 2.0, 0, -ow / 2.0 - 90, h, 0, WALL)
            m.rect(ow / 2.0 + 90, 0, w / 2.0, h, 0, WALL)
            a = ow / 2.0 + 90
            m.rect(-a, 0, a, y0 - 90, 0, WALL)
            m.rect(-a, y1 + 80, a, h, 0, WALL)
            m.rect(-a, y0 - 90, a, y1 + 80, 0, TRIM, 0.6)
            _wall_with_sill_shadow(box_, 2 * a, y1 + 170 - y0, ow + 60, 90, y1 - y0 + 90, 0, fine, 48.0, TRIM, sill_shadow=False)
            _glazing_crisp(box_, 2 * a, y1 + 170 - y0, ow + 60, 90, y1 - y0 + 90, -24.0, 'casement', 4, 4 if fine else 2, 0, fine, TRIM, f=22.0, b=13.0)
            box_.recolour({WALL: TRIM})
            m.add(box_, (0, y0 - 90, d))
            for s in (-1, 1):
                m.poly([(s * a, y0 - 90, 0), (s * a, y0 - 90, d), (s * a, y1 + 80, d), (s * a, y1 + 80, 0)][::-s], TRIM, 0.85)
            m.poly([(-a, y0 - 90, 0), (a, y0 - 90, 0), (a, y0 - 90, d), (-a, y0 - 90, d)], TRIM, 0.30)
            m.poly([(-a - 30, y1 + 80, d + 40), (a + 30, y1 + 80, d + 40), (a + 30, y1 + 230, 0), (-a - 30, y1 + 230, 0)], 'tiles')
            for s in (-1, 1) if fine else ():
                m.extrude([(0, y0 - 330), (60, y0 - 250), (d - 40, y0 - 120), (d, y0 - 90), (0, y0 - 90)],
                          s * a * 0.7 - 22, s * a * 0.7 + 22, TRIM)
        t = 74.0
        if fine:
            for s in (-1, 1):
                facade.peg(m, s * (ow / 2.0 + 30 if kind == 'window' else w / 2.0 - 28), h - t / 2, 36)
                if kind == 'window':
                    facade.peg(m, s * (ow / 2.0 + 26), y0 - 20, 45)
        facade.beam(m, (-w / 2.0, t / 2), (w / 2.0, t / 2), t, 24, fine=fine)
        facade.beam(m, (-w / 2.0, h - t / 2), (w / 2.0, h - t / 2), t, 24, fine=fine)
        for s in (-1, 1):
            facade.beam(m, (s * (w / 2.0 - t / 4), 0), (s * (w / 2.0 - t / 4), h), t / 2, 20, fine=fine)
            if kind == 'window':
                facade.beam(m, (s * (ow / 2.0 + 30), t), (s * (ow / 2.0 + 30), h - t), 58, 18, fine=fine)
        if kind == 'window':
            facade.beam(m, (0, t), (0, y0 - 40), 50, 16, fine=fine)
            for s in (-1, 1) if brace else ():
                facade.beam(m, (s * (w / 2.0 - 30), h * 0.30), (s * (ow / 2.0 + 60), h * 0.80), 46, 13, fine=fine)
        return m
    return make


def make_timber_ground_window(w, h):
    def make(fine):
        m = Mesh()
        ow, y0, y1 = 620.0, 420.0, 1080.0
        _wall_with_sill_shadow(m, w, h, ow, y0, y1, 0, fine, 56.0, lime=fine, sill_shadow=True, sill_over=44.0, sill_t=40.0)
        _glazing_crisp(m, w, h, ow, y0, y1, -30.0, 'casement', 4, 4 if fine else 2, 0, fine, TRIM, f=24.0, b=13.0)
        m.rect(-w / 2.0, 0, w / 2.0, 300, 10, 'rustic')
        m.poly([(-w / 2.0, 300, 10), (w / 2.0, 300, 10), (w / 2.0, 300, 0), (-w / 2.0, 300, 0)], 'rustic')
        for s in (-1, 1):
            facade.beam(m, (s * (ow / 2.0 + 34), 300), (s * (ow / 2.0 + 34), h), 60, 20, fine=fine)
        facade.beam(m, (-w / 2.0, y0 - 30), (w / 2.0, y0 - 30), 58, 24, fine=fine)
        facade.beam(m, (-w / 2.0, h - 60), (w / 2.0, h - 60), 120, 34, fine=fine)
        for s in (-1, 1):
            if fine:
                facade.knee(m, s * (w / 2.0 - 90), h)
                facade.peg(m, s * (ow / 2.0 + 30), h - 76, 51)
            facade.beam(m, (s * (w / 2.0 - 22), 0), (s * (w / 2.0 - 22), h), 44, 24, fine=fine)
        return m
    return make


def make_gutter_module(w, h):
    """Module 51 (gutter): 12cm black cast-iron half-round gutter (rubber mat), roof edge thickness,
    deeply shadowed soffit (ao=0.22..0.32), black iron brackets. Outer edge z=128 matches holds.py."""
    def make(fine):
        m = Mesh()
        # Wall with deep shadow gradient directly under overhanging eaves soffit
        m.rect(-w / 2.0, 0, w / 2.0, h * 0.35, 0, WALL, 1.0)
        m.poly([(-w / 2.0, h * 0.35, 0), (w / 2.0, h * 0.35, 0), (w / 2.0, h * 0.72, 0), (-w / 2.0, h * 0.72, 0)],
               WALL, [0.95, 0.95, 0.28, 0.28])
        m.rect(-w / 2.0, h * 0.72, w / 2.0, h, 0, WALL, 0.25)

        # Brick dentil/corbel course in eaves shadow
        if fine:
            n = max(3, int(w / 128))
            for i in range(n):
                x = -w / 2.0 + w * (i + 0.5) / n
                m.box(x - 24, h * 0.26, 0, x + 24, h * 0.56, 30, WALL, 'b', ao=0.58)

        # Shadowed overhanging soffit (projecting out to z=74) & roof-edge fascia with thickness
        m.poly([(-w / 2.0, h * 0.62, 0), (w / 2.0, h * 0.62, 0), (w / 2.0, h * 0.62, 74), (-w / 2.0, h * 0.62, 74)][::-1],
               TRIM, 0.22)
        m.box(-w / 2.0, h * 0.62, 62, w / 2.0, h * 0.98, 76, TRIM, 'b', ao=0.56)
        # Roof eaves tile/slate edge lip with thickness projecting slightly over the back of gutter
        m.box(-w / 2.0, h * 0.92, 62, w / 2.0, h + 10, 92, 'slate', 'b', ao=0.68)

        # 12 cm black cast-iron half-round gutter: r = 0.06m = 26 units, centred at z=102 (outer lip z=128)
        gy = h * 0.88
        gz = 102.0
        r = 26.0
        if fine:
            # Concave half-round trough: outer goes back->bottom->front (faces down/out), inner reversed (faces up/in)
            ang = np.linspace(pi, 0.0, 7)
            outer = [(gz + r * cos(a), gy - r * sin(a)) for a in ang]
            inner = [(gz + (r - 5) * cos(a), gy - (r - 5) * sin(a)) for a in ang[::-1]]
            m.extrude(outer, -w / 2.0, w / 2.0, 'rubber', ao=0.85, smooth=True, caps=False)
            m.extrude(inner, -w / 2.0, w / 2.0, 'rubber', ao=0.35, smooth=True, caps=False)
            # Rolled front bead lip (bottom->front->top)
            m.extrude([(gz + r - 3, gy - 4), (gz + r + 3, gy - 2), (gz + r + 3, gy + 5), (gz + r - 4, gy + 5)],
                      -w / 2.0, w / 2.0, 'rubber', ao=0.95, caps=False)
            # Black cast-iron rise-and-fall brackets (3 per module)
            for x in (-w * 0.34, 0.0, w * 0.34):
                m.box(x - 7, gy - r - 10, 62, x + 7, gy - r + 2, gz + r + 2, 'rubber', 'b', ao=0.75)
                m.box(x - 7, gy - r - 8, gz + r - 4, x + 7, gy + 4, gz + r + 4, 'rubber', 'b', ao=0.85)
        else:
            m.extrude([(gz - r, gy), (gz - r * 0.7, gy - r), (gz + r * 0.7, gy - r), (gz + r, gy), (gz + r, gy + 5), (gz - r, gy + 5)],
                      -w / 2.0, w / 2.0, 'rubber', ao=0.82, caps=False)
        return m
    return make


def make_black_pipe_blank(w, h):
    """Upgrade house_pipe / mill_blank / service downpipe to matte black cast-iron 8cm (collars every 1.8m),
    keeping pipe centre at z=52 so existing climbable PIPE holds stay aligned."""
    def make(fine):
        m = Mesh().rect(-w / 2.0, 0, w / 2.0, h, 0, WALL)
        r = 18.0  # ~8.3 cm diameter
        zc = 52.0
        if fine:
            m.lathe([(r, 0), (r, h - 100), (50, h - 52), (50, h - 18), (56, h - 14), (56, h)],
                    8, 'rubber', (0, 0, zc), ao=0.88, cap=False)
            # Collars / brackets spaced cleanly
            for y in np.arange(180.0, h - 160.0, 781.0):
                m.box(-38, y - 12, 0, 38, y + 12, zc - r + 4, 'rubber', 'bdu', ao=0.78)
                m.lathe([(r + 5, y - 14), (r + 5, y + 14)], 8, 'rubber', (0, 0, zc), ao=0.92, cap=False)
        else:
            m.box(-r, 0, zc - r, r, h, zc + r, 'rubber', 'bdu', ao=0.85)
        return m
    return make


def rebuild_facade_modules(mesh_arr, change_dict, sec):
    """Rebuild window modules and gutter/pipe modules in MESH[0..head[3]-1] + fix dark historic frame tints."""
    H = facade.H
    rebuilds = {
        'timber_window': make_timber_window_module(1100, 1152, 'window'),
        'timber_oriel': make_timber_window_module(1400, 1152, 'oriel'),
        'timber_ground': make_timber_ground_window(1400, 1408),
        # Houses: NO flat barless panes! sash_1 -> 2-over-2, sash_2 -> 4-over-4, sash_6 -> 6-over-6, bay -> 2-over-2
        'sash_1': make_window_module(1280, 1280, 500, 330, 1080, reveal=48, kind='sash', cols=2, rows=1, f=28, b=16),
        'sash_2': make_window_module(1280, 1280, 520, 330, 1080, reveal=48, kind='sash', cols=2, rows=2, f=28, b=16),
        'sash_6': make_window_module(1280, 1280, 520, 300, 1090, reveal=48, kind='sash', cols=3, rows=2, head='wedge', f=26, b=15),
        'sash_arch': make_window_module(1280, 1280, 520, 330, 1110, reveal=48, kind='sash', cols=2, rows=2, rise=110, head='voussoir', f=28, b=16),
        'bay': make_bay_module(1536, 1280, 1120, 300, 1060),
        'house_ground': make_window_module(1280, 1536, 560, 420, 1240, reveal=48, kind='sash', cols=2, rows=2, head='wedge', vent=True, f=28, b=16),
        'house_ground_arch': make_window_module(1280, 1536, 560, 420, 1270, reveal=48, kind='sash', cols=2, rows=2, rise=120, head='voussoir', vent=True, f=28, b=16),
        'house_pipe': make_black_pipe_blank(640, 1280),
        # Stone & brick mansions/offices
        'stone_hood': make_window_module(1024, H, 500, 340, 1230, reveal=50, kind='sash', cols=2, rows=2, head='hood', band=True, f=28, b=16),
        'stone_pediment': make_window_module(1024, H, 520, 200, 1180, reveal=50, kind='sash', cols=2, rows=2, head='pediment', rail=True, sills=False, f=28, b=16),
        'stone_plain': make_window_module(1024, H, 480, 360, 1180, reveal=50, kind='sash', cols=2, rows=2, head='architrave', f=28, b=16),
        'stone_arch': make_window_module(1024, H, 560, 300, 1290, reveal=50, kind='casement', cols=2, rows=3, rise=280, head='voussoir', f=28, b=16),
        'brick_wedge': make_window_module(1024, H, 480, 360, 1190, reveal=48, kind='sash', cols=2, rows=2, head='wedge', band=True, f=28, b=16),
        'brick_pair': make_window_module(1536, H, 960, 360, 1190, reveal=48, kind='casement', cols=4, rows=2, head='lintel', f=28, b=16),
        'mill': make_window_module(1280, H, 760, 320, 1240, reveal=52, kind='casement', cols=5, rows=5, rise=130, head='voussoir', frame='metal', f=22, b=14),
        'mill_blank': make_black_pipe_blank(1280, H),
        'service': make_black_pipe_blank(2048, 1792),
        # Eaves gutter module (51)
        'gutter': make_gutter_module(1280, 224),
    }

    for name, maker in rebuilds.items():
        idx = facade.NAMES.index(name)
        old_m = mesh_arr[idx]
        pair = [maker(True), maker(False)]
        new_row, vs, ixs = encode_mesh_pair(pair, float(old_m['near'][0]), float(old_m['near'][1]), int(old_m['flags']))
        change_dict[idx] = (new_row, vs, ixs)

    # Fix dark-grey frame=(60,62,58) on historic brick/stone/stucco window facades -> painted off-white/cream
    fac = np.frombuffer(sec[b'FACD'], FACADE).copy()
    grid = np.frombuffer(sec[b'GRID'], '<u2')
    names_mat = sec[b'MATS'].decode().split('\0')
    alu_id = names_mat.index('alu')
    fixed_frames = 0
    for i in range(len(fac)):
        fr = int(fac[i]['frame'])
        if (fr >> 16) == 0xface:  # skip gable art bitfield!
            continue
        r, g_, b_ = fr & 255, (fr >> 8) & 255, (fr >> 16) & 255
        if max(r, g_, b_) < 90 and int(fac[i]['mats'][0]) != alu_id:
            g0 = int(fac[i]['grid'])
            nc = int(fac[i]['cols']) * int(fac[i]['rows'])
            mods = {facade.NAMES[m] for m in grid[g0:g0 + nc] if m < len(facade.NAMES)}
            if mods and not (mods & MODERN_MODS) and any(
                k.startswith(('sash', 'house_ground', 'stone_', 'brick_', 'bay')) for k in mods
            ):
                fac[i]['frame'] = rgb(228, 224, 214)
                fixed_frames += 1
    sec[b'FACD'] = fac.tobytes()
    print(f'rebuilt {len(rebuilds)} facade modules (windows+gutter+pipes), fixed {fixed_frames} dark historic window frames', flush=True)


# ---------------------------------------------------------------------------------------------------- Part 3: Roof Models
def build_eaves_kit(k, w):
    """Authentic 12 cm black cast-iron half-round gutter, roof edge with thickness, deeply shadowed soffit."""
    a = w * 0.5
    fine = k.fine
    # Shadowed soffit + dark fascia board (NO glaring bone white!)
    k.box(-a, -0.105, -0.34, a, -0.025, 0.015, SOFFIT_WOOD, 'ub' if fine else 'ublr', ao=0.32)
    k.box(-a, -0.108, 0.005, a, -0.008, 0.032, FASCIA_DARK, 'b', ao=0.58)
    # Roof edge with real thickness (dark slate/tile overhang lip projecting slightly past fascia)
    k.box(-a, -0.012, -0.18, a, 0.024, 0.068, ('slate', rgb(88, 93, 100)), 'b', ao=0.72)
    # 12 cm black cast-iron half-round gutter (r=0.060m, centre z=0.100, y=-0.058)
    r = 0.060
    gz, gy = 0.100, -0.056
    if fine:
        ang = np.linspace(pi, 0.0, 7)
        prof_out = [(gz + r * cos(t), gy - r * sin(t)) for t in ang]
        prof_in = [(gz + (r - 0.010) * cos(t), gy - (r - 0.010) * sin(t)) for t in ang[::-1]]
        k.extrude(prof_out, -a, a, BLACK_IRON, ao=0.88, smooth=True, caps=False)
        k.extrude(prof_in, -a, a, BLACK_IRON, ao=0.35, smooth=True, caps=False)
        # Rolled lip
        k.extrude([(gz + r - 0.008, gy - 0.008), (gz + r + 0.008, gy - 0.004), (gz + r + 0.008, gy + 0.010),
                   (gz + r - 0.010, gy + 0.010)], -a, a, BLACK_IRON, ao=0.95, caps=False)
        # Black cast-iron brackets every ~0.9 m
        nb = max(2, int(round(w / 0.90)) + 1)
        for x in np.linspace(-a + 0.16, a - 0.16, nb):
            k.box(x - 0.014, gy - r - 0.022, 0.015, x + 0.014, gy - r + 0.004, gz + r + 0.006, BLACK_IRON, ao=0.78)
            k.box(x - 0.014, gy - r - 0.016, gz + r - 0.008, x + 0.014, gy + 0.008, gz + r + 0.010, BLACK_IRON, ao=0.85)
    else:
        k.extrude([(gz - r, gy), (gz - r * 0.7, gy - r), (gz + r * 0.7, gy - r), (gz + r, gy + 0.008), (gz - r, gy + 0.008)],
                  -a, a, BLACK_IRON, ao=0.82, caps=False)


def build_ridge_kit(k, w, mat_ridge):
    """Authentic 22 cm half-round ridge tiles with subtle 0.45 m mortared butt joints (no 37 cm sausages!)."""
    a = w * 0.5
    fine = k.fine
    r = 0.106  # 21.2 cm wide half-round ridge tile
    ang = np.linspace(0.0, pi, 9 if fine else 5)
    prof = [(r * cos(t), -0.025 + r * sin(t)) for t in ang]
    k.extrude(prof, -a, a, mat_ridge, ao=0.92, smooth=True, caps=True)
    # Mortar bed tucked just under the ridge flanges
    k.box(-a, -0.042, -r * 0.96, a, -0.018, r * 0.96, MORTAR, 'du', ao=0.62)
    if fine:
        step = 0.45
        n = max(1, int(round(w / step)))
        for i in range(n + 1):
            x = -a + i * (w / n)
            if abs(x) < a - 0.04:
                # Thin raised tile-joint / mortar collar between individual ridge tiles
                prof_j = [((r + 0.008) * cos(t), -0.022 + (r + 0.008) * sin(t)) for t in ang]
                k.extrude(prof_j, x - 0.014, x + 0.014, MORTAR, ao=0.74, smooth=True, caps=False)


def build_verge_kit(k, w, roll_deg, tile_mat):
    """Verge of overhanging tiles/slates bedded in grey-buff lime mortar over dark undercloak."""
    a = w * 0.5
    fine = k.fine
    with k.at(roll=roll_deg):
        # Recessed lime mortar bed (visible from gable end)
        k.box(-a - 0.01, -0.072, -0.088, a + 0.01, 0.012, 0.088, MORTAR, 'u', ao=0.74)
        # Thin dark undercloak board underneath
        k.box(-a - 0.015, -0.082, -0.102, a + 0.015, -0.064, 0.102, SLATE_VERGE, 'u', ao=0.45)
        # Overhanging slate/tile verge cap with thickness
        k.box(-a - 0.02, 0.008, -0.118, a + 0.02, 0.044, 0.118, tile_mat, 'd', ao=0.90)
        if fine:
            # Individual stepped tile laps along the gable verge
            n = max(2, int(round(w / 0.24)))
            for i in range(n):
                x0 = -a + i * (w / n)
                x1 = x0 + (w / n) * 0.88
                k.box(x0, 0.036, -0.122, x1, 0.052, 0.122, tile_mat, 'd', ao=0.95)


def build_dormer_kit(k):
    """Authentic British lead-cheeked dormer with weathered lead roof, white 2-over-2 sash, 10cm reveal."""
    fine = k.fine
    w, h, d = 0.76, 1.75, 1.62
    # Weathered grey rolled lead cheeks (NO bright green copper!)
    for s in (-1, 1):
        x0, x1 = (s * w - 0.14, s * w) if s > 0 else (s * w, s * w + 0.14)
        k.box(x0, -0.06, -d, x1, h, 0.14, LEAD_BASE, 'd', ao=0.88)
        if fine:
            for z in (-d + 0.35, -d + 0.90, -0.18):
                k.box(s * (w + 0.015) - 0.012, 0.0, z - 0.015, s * (w + 0.015) + 0.012, h - 0.02, z + 0.015, LEAD_DARK, ao=0.80)
    # Lead apron flashing along base
    k.box(-w - 0.08, -0.14, -0.06, w + 0.08, 0.26, 0.18, LEAD_DARK, ao=0.78)
    # White painted apron/sill with shadow under sill
    k.box(-w + 0.14, 0.0, 0.02, w - 0.14, 0.26, 0.10, ('wood', rgb(224, 219, 208)), 'b', ao=0.78)
    k.box(-w + 0.10, 0.26, 0.02, w - 0.10, 0.33, 0.20, ('wood', rgb(232, 228, 218)), 'b', ao=0.92)
    # 10 cm reveal jambs + white sash frame + 2-over-2 glazing bars
    ww = w - 0.14
    k.box(-ww, 0.33, -0.04, -ww + 0.07, h - 0.04, 0.12, ('wood', rgb(235, 232, 224)), 'b', ao=0.96)
    k.box(ww - 0.07, 0.33, -0.04, ww, h - 0.04, 0.12, ('wood', rgb(235, 232, 224)), 'b', ao=0.96)
    k.box(-ww, h - 0.11, -0.04, ww, h - 0.02, 0.12, ('wood', rgb(235, 232, 224)), 'b', ao=0.96)
    # Glass set 10 cm back
    k.poly([(-ww + 0.06, 0.33, 0.02), (ww - 0.06, 0.33, 0.02), (ww - 0.06, h - 0.08, 0.02), (-ww + 0.06, h - 0.08, 0.02)],
           'glass', uv=[(0.2, 0.2), (0.8, 0.2), (0.8, 0.9), (0.2, 0.9)])
    # Meeting rail + central vertical bar + horizontal bars
    ym = 0.33 + (h - 0.41) * 0.50
    k.box(-ww + 0.06, ym - 0.032, 0.02, ww - 0.06, ym + 0.032, 0.085, ('wood', rgb(236, 233, 225)), 'b', ao=1.0)
    k.box(-0.020, 0.33, 0.02, 0.020, h - 0.08, 0.075, ('wood', rgb(236, 233, 225)), 'b', ao=1.0)
    # Weathered rolled lead pitched roof cap with cornice & lead ridge roll
    k.extrude([(-d, h), (0.22, h), (0.25, h + 0.045), (0.25, h + 0.105), (0.14, h + 0.20), (-d, h + 0.40)],
              -w - 0.11, w + 0.11, LEAD_BASE, ao=0.90)
    if fine:
        k.box(-w - 0.12, h - 0.02, -d, w + 0.12, h + 0.03, 0.24, LEAD_DARK, ao=0.65)
        k.box(-0.035, h + 0.38, -d, 0.035, h + 0.44, 0.18, LEAD_LIGHT, ao=0.95)


def build_skylight_kit(k):
    """Victorian glazed roof lantern / skylight on lead-clad curb with dark cast-iron glazing bars."""
    fine = k.fine
    a, b, ch = 1.15, 0.80, 0.34
    # Lead apron flashing skirt on flat roof + lead-clad upstand curb
    k.box(-a - 0.12, -0.02, -b - 0.12, a + 0.12, 0.035, b + 0.12, LEAD_DARK, 'd', ao=0.80)
    k.box(-a, 0.03, -b, a, ch, b, LEAD_BASE, 'd', ao=0.88)
    k.box(-a - 0.04, ch - 0.04, -b - 0.04, a + 0.04, ch + 0.04, b + 0.04, DARK_IRON, ao=0.82)
    # Pitched multi-pane glass lantern
    peak = ch + 0.58
    for turn in (0, 180):
        with k.at(turn=turn):
            k.poly([(-a + 0.04, ch + 0.02, b - 0.04), (a - 0.04, ch + 0.02, b - 0.04),
                    (a - 0.04, peak, 0.0), (-a + 0.04, peak, 0.0)], ROOF_GLASS, ao=0.92)
            # Glazing bars (5 bays)
            xs = np.linspace(-a + 0.04, a - 0.04, 6 if fine else 3)
            for x in xs:
                k.poly([(x - 0.022, ch + 0.04, b - 0.02), (x + 0.022, ch + 0.04, b - 0.02),
                        (x + 0.022, peak + 0.025, 0.01), (x - 0.022, peak + 0.025, 0.01)], DARK_IRON, ao=0.90)
            if fine:
                # Mid horizontal purlin bar
                ym = (ch + peak) * 0.5 + 0.02
                zm = (b - 0.04) * 0.5 + 0.015
                k.box(-a + 0.04, ym - 0.016, zm - 0.016, a - 0.04, ym + 0.016, zm + 0.016, DARK_IRON, ao=0.85)
    # Gable ends with lead/iron frame + glazing
    for s in (-1, 1):
        x = s * (a - 0.03)
        tri = [(x, ch + 0.02, b - 0.04), (x, ch + 0.02, -b + 0.04), (x, peak, 0.0)]
        k.poly(tri if s > 0 else tri[::-1], DARK_IRON, ao=0.85)
    # Ridge capping bar
    k.box(-a - 0.02, peak - 0.02, -0.042, a + 0.02, peak + 0.045, 0.042, LEAD_DARK, ao=0.92)


def build_water_tank_kit(k):
    """Authentic 1997 English grey iron sectional Braithwaite roof water tank on low brick piers."""
    fine = k.fine
    # Low weathered brick sleeper piers + steel bearers (total height ~1.78m, realistic English scale)
    for x in (-0.64, 0.0, 0.64):
        k.box(x - 0.14, -0.03, -0.66, x + 0.14, 0.28, 0.66, 'brick_dark', 'd', ao=0.72)
    for z in (-0.54, 0.0, 0.54):
        k.box(-0.88, 0.28, z - 0.055, 0.88, 0.38, z + 0.055, DARK_IRON, ao=0.78)
    # Main grey cast-iron sectional bolted tank body (1.72m x 1.32m x 1.24m)
    tx, tz = 0.86, 0.66
    y0, y1 = 0.38, 1.62
    k.box(-tx, y0, -tz, tx, y1, tz, TANK_IRON, ao=0.88)
    if fine:
        # Raised bolted plate flanges (3x2 panels on long sides, 2x2 on short sides)
        for y in (y0 + 0.02, (y0 + y1) * 0.5, y1 - 0.02):
            k.box(-tx - 0.028, y - 0.022, -tz - 0.028, tx + 0.028, y + 0.022, tz + 0.028, TANK_RIB, ao=0.82)
        for x in (-tx, -tx / 3.0, tx / 3.0, tx):
            k.box(x - 0.022, y0, -tz - 0.028, x + 0.022, y1, tz + 0.028, TANK_RIB, ao=0.82)
        for z in (-tz, 0.0, tz):
            k.box(-tx - 0.028, y0, z - 0.022, tx + 0.028, y1, z + 0.022, TANK_RIB, ao=0.82)
        # Subtle rust weeping band along lower seam
        k.box(-tx - 0.010, y0 + 0.02, -tz - 0.010, tx + 0.010, y0 + 0.14, tz + 0.010, TANK_RUST, 'du', ao=0.72)
    # Low pitched grey iron weatherproof lid + inspection hatch (dz < 0 faces UP!)
    k.box(-tx - 0.05, y1, -tz - 0.05, tx + 0.05, y1 + 0.06, tz + 0.05, TANK_RIB, ao=0.90)
    k.extrude([(tz + 0.03, y1 + 0.05), (0.0, y1 + 0.19), (-tz - 0.03, y1 + 0.05)], -tx - 0.03, tx + 0.03, TANK_IRON, ao=0.92)
    if fine:
        k.box(0.20, y1 + 0.08, 0.14, 0.62, y1 + 0.21, 0.48, TANK_RIB, ao=0.90)
        # Insulated feed/overflow pipe dropping into roof through lead sleeve
        k.tube([(tx, y0 + 0.24, 0.28), (tx + 0.22, y0 + 0.24, 0.28), (tx + 0.22, -0.02, 0.28)], 0.042, BLACK_IRON, 7)
        k.tube([(tx, y1 - 0.18, -0.32), (tx + 0.18, y1 - 0.18, -0.32), (tx + 0.18, 0.10, -0.32)], 0.024, LEAD_DARK, 6)
        k.lathe([(0.10, -0.02), (0.08, 0.12), (0.055, 0.14)], 8, LEAD_BASE, (tx + 0.22, 0.0, 0.28))


def build_chimney_head_kit(k, n_pots):
    """Upgrade existing roof_head_1..4 with deep soot-darkened upper brick courses,
    3-course stepped brick corbelling, and sloped cement flaunching."""
    a, b = (0.11 * n_pots + 0.05) * S / M, 0.15 * S / M
    # Soot-darkened brick sleeve hugging top 78 cm of stack shaft (stronger near top)
    k.box(-a - 0.018, -0.78, -b - 0.018, a + 0.018, -0.44, b + 0.018, SOOT_BRICK, 'du', ao=0.64)
    k.box(-a - 0.022, -0.46, -b - 0.022, a + 0.022, -0.25, b + 0.022, SOOT_BRICK, 'du', ao=0.44)
    # 3-course stepped brick corbelling flaring gracefully outward
    k.box(-a - 0.048, -0.27, -b - 0.048, a + 0.048, -0.19, b + 0.048, 'brick_dark', 'd', ao=0.58)
    k.box(-a - 0.082, -0.19, -b - 0.082, a + 0.082, -0.11, b + 0.082, 'brick_dark', 'd', ao=0.70)
    k.box(-a - 0.112, -0.11, -b - 0.112, a + 0.112, -0.025, b + 0.112, 'brick_dark', 'd', ao=0.78)
    # Cement flaunching cap (slightly sloped shedding crown)
    k.box(-a - 0.085, -0.025, -b - 0.085, a + 0.085, 0.030, b + 0.085, FLAUNCH, 'd', ao=0.76)
    k.box(-a - 0.045, 0.026, -b - 0.045, a + 0.045, 0.056, b + 0.045, FLAUNCH, 'd', ao=0.68)


def build_apron_kit(k, w_n, k_slope, crest):
    """Upgrade existing roof_apron_* meshes from pale blue-grey to weathered dark matte rolled lead flashing."""
    fine = k.fine
    a, b = (0.11 * w_n + 0.05) * S / M, 0.15 * S / M
    slope = k_slope / 40.0

    def level(x):
        peak = (0.0, a * 0.78, a + 1.0)[crest]
        return slope * (peak - abs(x - peak))

    steps = max(1, round(a * 6)) if slope and fine else 1
    for i in range(steps):
        x = -a + i * 2.0 * a / steps
        z = -a + (i + 1) * 2.0 * a / steps
        y = max(level(x), level(z), level((x + z) * 0.5))
        k.box(x - 0.025, min(level(x), level(z)) - 0.17, -b - 0.036, z + 0.025, y + 0.21, b + 0.036, LEAD_BASE, 'd', ao=0.80)
        if fine:
            k.box(x - 0.030, y + 0.19, -b - 0.050, z + 0.026, y + 0.23, b + 0.050, LEAD_DARK, 'd', ao=0.72)
    for s in (-1, 1):
        x = s * (a + 0.078)
        k.box(x - 0.105, level(x) - 0.24, -b - 0.17, x + 0.105, level(x) + 0.24, b + 0.17, LEAD_BASE, ao=0.80)
        for u in (-1, 1):
            k.bars([(s * a, level(s * a) + 0.07, u * b)], [(0.0, 0.08, u * b)], 0.27, LEAD_DARK, 0.127, caps=True)
    if slope:
        k.bars([(a - 0.08, level(a) + 0.19, 0.0)], [(a + 0.36, level(a + 0.36) + 0.04, 0.0)], 0.88, LEAD_DARK, 0.135, caps=True)


def build_pot_kit(k, variant):
    """14 authentic British terracotta chimney pots (55 to 75 cm tall), including leaning pots,
    clay & metal cowls, and an empty/capped flue."""
    fine = k.fine
    n = 12 if fine else 6
    clays = [
        ('tiles', rgb(170, 108, 84)),  # #7a4a38 rendered
        ('tiles', rgb(150, 94, 74)),   # #6a4133
        ('tiles', rgb(134, 84, 66)),   # #5e3a2d
        ('tiles', rgb(176, 128, 98)),  # buff-terracotta
        ('tiles', rgb(120, 78, 64)),   # weathered dark clay
    ]
    clay = clays[variant % len(clays)]
    soot_lip = ('tiles', rgb(64, 48, 42))

    # Variant 13: Empty flue / flat weathered slate cap (no standing pot)
    if variant == 13:
        k.lathe([(0.155, 0.0), (0.145, 0.055), (0.115, 0.075), (0.100, 0.075), (0.095, 0.02)], n, FLAUNCH, ao=0.65)
        k.lathe([(0.098, 0.025), (0.0, 0.028)], n, BLACK_IRON, ao=0.25)
        # Occasional weathered slate cap propped on 2 small bricks over empty flue
        k.box(-0.15, 0.11, -0.15, 0.15, 0.135, 0.15, ('slate', rgb(86, 92, 98)), ao=0.78)
        for s in (-1, 1):
            k.box(s * 0.10 - 0.025, 0.05, -0.04, s * 0.10 + 0.025, 0.11, 0.04, 'brick_dark', ao=0.65)
        return

    # Subtle leaning variants (10, 11, 12): 5 to 7.5 degrees natural lean
    tilt_deg = 0.0
    roll_deg = 0.0
    if variant == 10:
        tilt_deg, roll_deg = 6.2, 2.0
    elif variant == 11:
        tilt_deg, roll_deg = -3.0, -7.2
    elif variant == 12:
        tilt_deg, roll_deg = 4.8, -3.5

    heights = [0.64, 0.72, 0.60, 0.58, 0.68, 0.62, 0.74, 0.62, 0.60, 0.58, 0.63, 0.59, 0.62]
    h = heights[variant]
    r_base = 0.158 if variant in (1, 5, 6) else 0.148
    r_top = {
        0: 0.118, 1: 0.136, 2: 0.106, 3: 0.152, 4: 0.118, 5: 0.132,
        6: 0.128, 7: 0.116, 8: 0.114, 9: 0.112, 10: 0.118, 11: 0.108, 12: 0.116,
    }[variant]
    sides = 8 if variant == 5 else n

    with k.at(tilt=tilt_deg, roll=roll_deg):
        # Main terracotta body
        if variant == 2 or variant == 11:  # Cannon-head tapered with collar rings
            prof = [(r_base, 0.0), (r_base, 0.05), (r_base - 0.018, 0.08), (0.126, h * 0.55),
                    (0.136, h * 0.58), (0.122, h * 0.62), (r_top, h - 0.08), (r_top + 0.016, h - 0.06)]
        elif variant == 3:  # Flared bell-mouth
            prof = [(r_base, 0.0), (r_base - 0.015, 0.06), (0.114, h * 0.55), (0.124, h * 0.80), (r_top, h - 0.05)]
        else:  # Classic roll-top / crown / octagonal
            prof = [(r_base, 0.0), (r_base + 0.006, 0.04), (r_base - 0.016, 0.075),
                    (r_top + 0.014, h * 0.62), (r_top, h - 0.065), (r_top + 0.018, h - 0.05)]
        k.lathe(prof, sides, clay, ao=0.90, cap=False)
        # Soot-blackened upper lip + dark flue mouth
        k.lathe([(r_top + 0.018, h - 0.055), (r_top + 0.018, h), (r_top - 0.018, h), (r_top - 0.020, h - 0.07)],
                sides, soot_lip, ao=0.52, cap=False)
        k.lathe([(r_top - 0.019, h - 0.065), (0.0, h - 0.062)], sides, BLACK_IRON, ao=0.18)

        # Distinctive tops & cowls
        if variant in (1, 6):  # Crown / Bishop crenellated points
            step = 45 if fine else 90
            ph = 0.14 if variant == 6 else 0.095
            for a_deg in range(0, 360, step):
                with k.at(turn=a_deg):
                    k.box(r_top - 0.022, h - 0.005, -0.024, r_top + 0.012, h + ph, 0.024, soot_lip, ao=0.68)
        elif variant == 4:  # Louvered clay rings
            for j in range(3 if fine else 2):
                yj = h + 0.025 + j * 0.048
                k.lathe([(r_top + 0.032, yj), (r_top + 0.008, yj + 0.036)], sides, soot_lip, ao=0.72, cap=False)
        elif variant == 7:  # Terracotta saddle/ridge cowl
            for sx in (-1, 1):
                k.box(sx * (r_top - 0.018) - 0.014, h - 0.01, -0.04, sx * (r_top - 0.018) + 0.014, h + 0.09, 0.04, clay, ao=0.75)
            k.extrude([(0.145, h + 0.075), (0.0, h + 0.145), (-0.145, h + 0.075), (-0.125, h + 0.065),
                       (0.0, h + 0.125), (0.125, h + 0.065)], -0.145, 0.145, clay, ao=0.80)
        elif variant == 8:  # Weathered galvanized H-cowl (anti-downdraught)
            k.lathe([(r_top + 0.01, h - 0.02), (r_top - 0.01, h + 0.08)], 8, GALV_DULL, ao=0.82, cap=False)
            k.tube([(-0.145, h + 0.08, 0), (0.145, h + 0.08, 0)], 0.044, GALV_DULL, 7)
            for sx in (-1, 1):
                k.lathe([(0.056, h - 0.01), (0.056, h + 0.17)], 8, GALV_DULL, (sx * 0.145, 0.0, 0.0), ao=0.84, cap=False)
        elif variant in (9, 12):  # Metal rain-hood / spinning cowl
            for sx in (-1, 1):
                k.box(sx * (r_top - 0.012) - 0.010, h - 0.01, -0.010, sx * (r_top - 0.012) + 0.010, h + 0.11, 0.010, DARK_IRON, ao=0.75)
            k.lathe([(r_top + 0.052, h + 0.095), (r_top + 0.025, h + 0.145), (0.0, h + 0.165)],
                    10 if fine else 6, DARK_IRON if variant == 9 else GALV_DULL, ao=0.84)


def build_stack_kit(k, brick_mat, n_flues):
    """Self-contained party-wall brick chimney stack:
    - Soot-darkened upper brick courses
    - 3-course corbelled brick top
    - Cement flaunching at y=stack_h
    - Integral base shaft extending 1.8m below y=0 (never floats on steep pitches!)
    - Stepped weathered lead flashing collar at roof intersection."""
    fine = k.fine
    if n_flues == 2:
        a, b, sh = 0.48, 0.27, 1.25
    elif n_flues == 4:
        a, b, sh = 0.78, 0.27, 1.38
    elif n_flues == 6:
        a, b, sh = 0.80, 0.40, 1.48
    else:  # 8-flue grand party-wall stack
        a, b, sh = 1.06, 0.40, 1.56

    # Deep base shaft extending -1.85m below roof seating height y=0
    k.box(-a, -1.85, -b, a, sh * 0.56, b, brick_mat, 'du', ao=0.90)
    # Upper soot-darkened shaft
    k.box(-a - 0.004, sh * 0.54, -b - 0.004, a + 0.004, sh - 0.26, b + 0.004, brick_mat, 'du', ao=0.56)
    # 3-course stepped corbelled brick crown
    k.box(-a - 0.036, sh - 0.27, -b - 0.036, a + 0.036, sh - 0.19, b + 0.036, brick_mat, 'd', ao=0.62)
    k.box(-a - 0.072, sh - 0.19, -b - 0.072, a + 0.072, sh - 0.10, b + 0.072, brick_mat, 'd', ao=0.72)
    k.box(-a - 0.104, sh - 0.10, -b - 0.104, a + 0.104, sh - 0.02, b + 0.104, 'brick_dark', 'd', ao=0.78)
    # Cement flaunching top (pots stand at y = sh + 0.035)
    k.box(-a - 0.075, sh - 0.02, -b - 0.075, a + 0.075, sh + 0.035, b + 0.075, FLAUNCH, 'd', ao=0.74)

    # Stepped weathered lead flashing skirt wrapping around the stack base (spans y = -0.65..+0.26)
    k.box(-a - 0.045, -0.65, -b - 0.045, a + 0.045, 0.18, b + 0.045, LEAD_BASE, 'd', ao=0.80)
    if fine:
        k.box(-a - 0.055, 0.16, -b - 0.055, a + 0.055, 0.22, b + 0.055, LEAD_DARK, 'd', ao=0.75)
        k.box(-a - 0.13, -0.06, -b - 0.13, a + 0.13, 0.025, b + 0.13, LEAD_BASE, 'd', ao=0.78)
    return a, b, sh


def stack_pot_slots(n_flues, rng):
    """Return local (x, z) offsets for 2 to 8 pots on a stack of n_flues capacity."""
    if n_flues == 2:
        count = rng.choice([2, 2, 3])
        xs = np.linspace(-0.30, 0.30, count)
        return [(float(x), 0.0) for x in xs]
    if n_flues == 4:
        count = rng.choice([3, 4, 4, 5])
        xs = np.linspace(-0.58, 0.58, count)
        return [(float(x), 0.0) for x in xs]
    if n_flues == 6:
        cols = rng.choice([3, 3, 4])
        xs = np.linspace(-0.56, 0.56, cols)
        pts = [(float(x), z) for z in (-0.18, 0.18) for x in xs]
        if len(pts) > 6 and rng.random() < 0.5:
            pts.pop(rng.randrange(len(pts)))
        return pts
    # 8-flue stack: 6 to 8 pots in two rows
    xs = np.linspace(-0.82, 0.82, 4)
    pts = [(float(x), z) for z in (-0.18, 0.18) for x in xs]
    if rng.random() < 0.35:
        pts.pop(rng.randrange(len(pts)))
    return pts


def build_tv_aerial_kit(k, variant):
    """Thin, dark weathered 1997 UK television aerial lashed to a chimney stack (NEVER white!)."""
    fine = k.fine
    mast_h = [1.55, 1.85, 2.05, 1.70][variant]
    # Chimney lashing bracket at y=0 (clips onto brickwork) + slim dark 2.8cm mast
    k.box(-0.045, -0.18, -0.06, 0.045, 0.14, 0.05, DARK_IRON, ao=0.70)
    if variant == 3:  # Cranked coastal chimney mast
        k.tube([(0, -0.16, 0.04), (0, 0.35, 0.04), (0, 0.58, 0.24), (0, mast_h, 0.24)], 0.014, DARK_AERIAL, 6 if fine else 4)
        mz = 0.24
    else:
        k.tube([(0, -0.16, 0.04), (0, mast_h, 0.04)], 0.014, DARK_AERIAL, 6 if fine else 4)
        mz = 0.04

    # Main UHF Yagi boom pointing along +z (transmitter bearing controlled by yaw)
    boom_l = [1.02, 1.38, 1.18, 1.15][variant]
    by = mast_h - 0.08
    k.tube([(0, by, mz - boom_l * 0.36), (0, by, mz + boom_l * 0.64)], 0.009, DARK_AERIAL, 4)
    # Black dipole balun box
    k.box(-0.025, by - 0.032, mz - 0.16, 0.025, by + 0.022, mz - 0.08, BLACK_IRON, ao=0.70)
    # Thin cross-elements (directors)
    n_el = (10 if variant == 1 else 7) if fine else 4
    zs = np.linspace(mz - boom_l * 0.20, mz + boom_l * 0.62, n_el)
    for i, z in enumerate(zs):
        half_w = 0.165 - 0.055 * (i / max(1, n_el - 1))
        if variant == 1 and fine and i % 2 == 1:
            # X-element high-gain coastal array
            k.tube([(-half_w, by - 0.055, z), (half_w, by + 0.055, z)], 0.0045, DARK_AERIAL, 3)
            k.tube([(-half_w, by + 0.055, z), (half_w, by - 0.055, z)], 0.0045, DARK_AERIAL, 3)
        else:
            k.tube([(-half_w, by, z), (half_w, by, z)], 0.0045, DARK_AERIAL, 3)
    # Rear reflector grid (angled corner reflector)
    rz = mz - boom_l * 0.34
    for dy in (-0.11, 0.0, 0.11) if fine else (-0.09, 0.09):
        k.tube([(-0.20, by + dy, rz - abs(dy) * 0.35), (0.20, by + dy, rz - abs(dy) * 0.35)], 0.005, DARK_AERIAL, 3)
    # Variant 2: second lower VHF/FM dipole bar
    if variant == 2:
        fy = mast_h - 0.56
        k.tube([(0, fy, mz - 0.24), (0, fy, mz + 0.42)], 0.008, DARK_AERIAL, 4)
        for z, hw in ((mz - 0.22, 0.42), (mz + 0.12, 0.38), (mz + 0.40, 0.32)):
            k.tube([(-hw, fy, z), (hw, fy, z)], 0.005, DARK_AERIAL, 3)


def build_dish_kit(k, variant):
    """Dark charcoal-grey 60cm 1997 satellite dish (rear walls only, NEVER bright silver/white)."""
    fine = k.fine
    # Slim dark wall mount & J-arm
    k.box(-0.045, -0.09, 0.0, 0.045, 0.09, 0.025, DARK_IRON, ao=0.75)
    k.tube([(0, 0, 0.02), (0, 0, 0.24), (0, 0.24, 0.24)], 0.017, DARK_IRON, 6 if fine else 4)
    yaw_off = 16.0 if variant == 0 else -18.0
    rad = 0.30 if variant == 0 else 0.34
    with k.at(0.0, 0.26, 0.25, turn=yaw_off, tilt=62.0):
        k.lathe([(0.05, 0.0), (rad * 0.65, 0.045), (rad, 0.105), (rad, 0.118), (0.02, 0.015)],
                14 if fine else 7, DARK_DISH, ao=0.86)
        # Offset LNB feed arm + black LNB
        k.tube([(0, 0.04, 0.0), (0, 0.06, rad * 0.85), (0, 0.34, 0.06)], 0.011, DARK_IRON, 5 if fine else 3)
        k.lathe([(0.032, 0.31), (0.034, 0.38), (0.022, 0.40)], 8 if fine else 5, BLACK_IRON, (0, 0, 0.06), ao=0.70)


def build_downpipe_kit(k, height_m):
    """Black cast-iron 8cm (r=0.04m) downpipe, bracketed 3cm off the wall (back z=0.03, centre z=0.07),
    eared collars every 1.8m, rainwater hopper at top, discharge shoe into cast-iron pavement gully."""
    fine = k.fine
    r = 0.040          # 8 cm diameter
    zc = 0.070         # 3 cm stand-off from wall (z=0.030 back, z=0.070 centre, z=0.110 front)
    # Main vertical pipe from shoe (y=0.14m) up to swan-neck below hopper (y=height_m - 0.36m)
    top_pipe = max(0.8, height_m - 0.34)
    k.lathe([(r, 0.15), (r, top_pipe)], 8 if fine else 5, BLACK_IRON, (0, 0, zc), ao=0.86, cap=False)

    # Eared cast-iron pipe collars & 3cm wall brackets every 1.8 m!
    y_col = 0.90
    while y_col < top_pipe - 0.25:
        # Stand-off bracket with wall ears
        k.box(-0.085, y_col - 0.022, 0.0, 0.085, y_col + 0.022, 0.032, BLACK_IRON, 'b', ao=0.74)
        k.box(-0.046, y_col - 0.026, 0.025, 0.046, y_col + 0.026, zc + 0.01, BLACK_IRON, ao=0.78)
        # Cast-iron socket collar ring around pipe
        k.lathe([(r + 0.011, y_col - 0.032), (r + 0.013, y_col - 0.024), (r + 0.013, y_col + 0.024),
                 (r + 0.011, y_col + 0.032)], 8 if fine else 5, DARK_IRON, (0, 0, zc), ao=0.90, cap=False)
        y_col += 1.80

    # Top swan-neck & flared cast-iron rainwater hopper head meeting eaves gutter
    k.tube([(0, top_pipe - 0.02, zc), (0, top_pipe + 0.12, zc + 0.045), (0, height_m - 0.04, zc + 0.055)],
           r * 0.96, BLACK_IRON, 7 if fine else 4)
    k.lathe([(0.055, height_m - 0.24), (0.115, height_m - 0.06), (0.130, height_m - 0.02), (0.130, height_m + 0.02)],
            8 if fine else 5, BLACK_IRON, (0, 0, zc + 0.045), ao=0.88)

    # Bottom discharge shoe (curved forward over gully)
    k.tube([(0, 0.20, zc), (0, 0.13, zc + 0.035), (0, 0.08, zc + 0.095)], r * 1.04, BLACK_IRON, 7 if fine else 4)

    # Recessed black cast-iron pavement gully grating right beneath the shoe!
    gz = zc + 0.125
    k.box(-0.145, -0.02, gz - 0.145, 0.145, 0.012, gz + 0.145, ('granite', rgb(118, 116, 112)), 'd', ao=0.74)
    k.box(-0.110, 0.008, gz - 0.110, 0.110, 0.020, gz + 0.110, BLACK_IRON, 'd', ao=0.52)
    if fine:
        for gx in np.linspace(-0.082, 0.082, 6):
            k.box(gx - 0.008, 0.018, gz - 0.096, gx + 0.008, 0.026, gz + 0.096, DARK_IRON, 'd', ao=0.82)


def build_parapet_kit(k, brick_mat, w):
    """Low weathered brick parapet wall (~0.52m high, 0.24m thick) with sandstone coping & lead upstand."""
    a = w * 0.5
    fine = k.fine
    h = 0.50
    # Brick body extending slightly down into roof edge (-0.08..h)
    k.box(-a, -0.08, -0.12, a, h, 0.12, brick_mat, 'd', ao=0.90)
    # Stone coping with drip overhang
    k.box(-a - 0.01, h, -0.155, a + 0.01, h + 0.075, 0.155, COPING_STONE, 'd', ao=0.95)
    # Weathered lead upstand flashing along the inner (-z) roof side
    k.box(-a, -0.02, -0.165, a, 0.18, -0.118, LEAD_BASE, 'd', ao=0.78)
    if fine:
        k.box(-a, -0.01, -0.26, a, 0.025, -0.15, LEAD_DARK, 'd', ao=0.72)


def build_slipped_tile_kit(k, is_slate, variant, slope_deg=0.0):
    """Thin 3D single slipped/replaced slate or clay tile cluster lying flush on a pitched roof."""
    if is_slate:
        colors = [
            ('slate', rgb(92, 98, 106)),
            ('slate', rgb(68, 72, 78)),
            ('slate', rgb(110, 116, 124)),
        ]
        tw, tl = 0.28, 0.34
    else:
        colors = [
            ('tiles', rgb(174, 110, 86)),
            ('tiles', rgb(132, 82, 64)),
            ('tiles', rgb(156, 98, 76)),
        ]
        tw, tl = 0.18, 0.24
    # 2 to 3 slightly cocked/slipped individual tiles lying flush with a subtle 1.2-2.2 cm step
    layout = (
        [(-0.18, 0.0, 0.012, 5.0), (0.14, 0.04, 0.018, -4.0)]
        if variant == 0
        else [(-0.26, -0.02, 0.014, -6.0), (0.04, 0.05, 0.020, 3.5), (0.30, -0.03, 0.012, 7.0)]
    )
    with k.at(tilt=slope_deg):
        for idx, (ox, oz, oy, turn_deg) in enumerate(layout):
            with k.at(ox, oy, oz, turn=turn_deg):
                k.box(-tw * 0.5, -0.008, -tl * 0.5, tw * 0.5, 0.014, tl * 0.5, colors[idx % len(colors)], 'd', ao=0.88)


def build_roof_mark_card(k, roof_marks_mat, cell_x, cell_y, sx, sz, slope_deg=0.0):
    """Organic polygon-trimmed roof moss / lichen / soot card using roof_marks (flags=32769)."""
    # UV cell inside 2x2 sheet with 8px gutter margin (cell span = 0.5, inset = 10/1024)
    ins = 10.0 / 1024.0
    u0 = cell_x * 0.5 + ins
    u1 = (cell_x + 1) * 0.5 - ins
    # Remember city_shaders.h samples texture at (v_uv.x, 1 - v_uv.y), so image top (gy=0) is v in [0.5, 1.0]
    v_top = 1.0 - (cell_y * 0.5 + ins)
    v_bot = 1.0 - ((cell_y + 1) * 0.5 - ins)

    # 10-vertex organic octagon/blob silhouette (avoids any square look even in shadows/glancing)
    ang = np.linspace(0.0, 2.0 * pi, 10, endpoint=False)
    radii = np.array([0.48, 0.44, 0.49, 0.43, 0.47, 0.45, 0.48, 0.42, 0.49, 0.45])
    xs = np.cos(ang) * radii
    zs = np.sin(ang) * radii
    with k.at(tilt=slope_deg):
        pts = [(float(x * sx), 0.014, float(z * sz)) for x, z in zip(xs, zs)]
        uvs = [(float(u0 + (x + 0.5) * (u1 - u0)), float(v_top + (z + 0.5) * (v_bot - v_top)))
               for x, z in zip(xs, zs)]
        # Fan triangles facing +y
        for i in range(1, len(pts) - 1):
            k.poly([pts[0], pts[i + 1], pts[i]], roof_marks_mat, ao=0.95,
                   uv=[uvs[0], uvs[i + 1], uvs[i]], n=(0.0, 1.0, 0.0))


def upgrade_existing_props(head, names, mesh_arr, change_dict, roof_marks_mat):
    """Upgrade existing roof_* and legacy roof props in-place without shifting ANY mesh index."""
    name_to_idx = {n: head[3] + i for i, n in enumerate(names)}
    upgraded = 0

    def swap(prop_name, builder, near_s=None, far_s=None, flags=None):
        nonlocal upgraded
        if prop_name not in name_to_idx:
            return
        idx = name_to_idx[prop_name]
        old_m = mesh_arr[idx]
        pair = []
        for fine in (True, False):
            k = kit.Kit(fine)
            builder(k)
            pair.append(k)
        row, vs, ixs = encode_mesh_pair(
            pair,
            float(old_m['near'][0]) if near_s is None else near_s * S,
            float(old_m['near'][1]) if far_s is None else far_s * S,
            int(old_m['flags']) if flags is None else flags,
        )
        change_dict[idx] = (row, vs, ixs)
        upgraded += 1

    # 1. roof_eaves_* (5,154): black iron 12cm gutter, shadowed soffit, roof edge thickness
    for w in (1, 2, 4, 7, 11, 16):
        swap(f'roof_eaves_{w}', lambda k, w=w: build_eaves_kit(k, w))

    # 2. roof_ridge_* (1,061): slim 22 cm half-round clay ridge tiles
    for w in (1, 2, 4, 7, 11, 16):
        swap(f'roof_ridge_{w}', lambda k, w=w: build_ridge_kit(k, w, CLAY_RIDGE))

    # 3. roof_roll_* (6,713): overhanging slate verge bedded in grey-buff lime mortar
    for w in (2, 5, 9, 15):
        for ang in (22, 67):
            swap(f'roof_roll_{w}_{ang}', lambda k, w=w, ang=ang: build_verge_kit(k, w, ang, SLATE_VERGE))

    # 4. roof_head_1..4 (1,596) & roof_apron_* (1,596): soot-darkened top + corbelling + dark weathered lead flashing
    for n in (1, 2, 3, 4):
        swap(f'roof_head_{n}', lambda k, n=n: build_chimney_head_kit(k, n), near_s=24.0, far_s=165.0)
    for pname in names:
        if pname.startswith('roof_apron_'):
            parts_a = pname.split('_')
            if len(parts_a) == 5:
                wn, ks, cr = int(parts_a[2]), int(parts_a[3]), int(parts_a[4])
                swap(pname, lambda k, wn=wn, ks=ks, cr=cr: build_apron_kit(k, wn, ks, cr), near_s=22.0, far_s=140.0)

    # 5. dormer (341): weathered grey lead cheeks & roof + crisp white 2-over-2 sash
    swap('dormer', build_dormer_kit)

    # 6. roof_cheeks (341): dull weathered matte lead apron flashing
    def _cheeks(k):
        for s in (-1, 1):
            with k.at(0.76 * s):
                k.box(-0.028, -0.12, -2.72, 0.028, 1.79, 0.15, LEAD_BASE, ao=0.84)
                k.box(-0.048, 1.72, -2.62, 0.048, 1.80, 0.22, LEAD_DARK, ao=0.80)
        k.box(-0.78, -0.22, -0.20, 0.78, 0.20, 0.16, LEAD_DARK, ao=0.78)
        k.box(-0.84, 1.70, -2.72, 0.84, 1.76, 0.19, LEAD_DARK, ao=0.82)
        k.box(-0.76, 0.10, -2.70, 0.76, 1.73, -2.65, LEAD_BASE, ao=0.84)
    swap('roof_cheeks', _cheeks)

    # 7. skylight (73): Victorian leaded roof lantern with dark glazing bars
    swap('skylight', build_skylight_kit)

    # 8. water_tank (22) & roof_footwater (22): English grey iron sectional Braithwaite tank!
    swap('water_tank', build_water_tank_kit)

    def _footwater(k):
        k.box(-0.96, -0.02, -0.78, 0.96, 0.032, 0.78, LEAD_DARK, 'd', ao=0.78)
    swap('roof_footwater', _footwater)

    # 9. roof_seam_* & roof_drip_*: convert green copper ribs to weathered grey rolled lead!
    for w in (1, 2, 4, 7, 11, 16):
        def _seam(k, w=w):
            a = w * 0.5
            k.box(-a, -0.015, -0.018, a, 0.032, 0.018, LEAD_BASE, 'd', ao=0.86)
            if k.fine:
                k.box(-a, 0.026, -0.022, a, 0.040, 0.022, LEAD_LIGHT, 'd', ao=0.92)
        swap(f'roof_seam_{w}', _seam)

        def _drip(k, w=w):
            a = w * 0.5
            k.box(-a, -0.088, -0.035, a, 0.028, 0.032, LEAD_DARK, ao=0.80)
        swap(f'roof_drip_{w}', _drip)

    # 10. roof_moss_* (689) & roof_patch_* (738): crisp subtle moss micro-tufts & thin slipped slates
    for pname in names:
        if pname.startswith('roof_moss_'):
            sl = int(pname.split('_')[-1])
            deg = math.degrees(math.atan(sl / 20.0))
            swap(pname, lambda k, d=deg: build_roof_mark_card(k, roof_marks_mat, 0, 0, 0.90, 0.72, d))
        elif pname.startswith('roof_patch_'):
            sl = int(pname.split('_')[-1])
            deg = math.degrees(math.atan(sl / 20.0))
            def _patch(k, d=deg):
                with k.at(tilt=d):
                    build_slipped_tile_kit(k, True, 1)
            swap(pname, _patch)

    # 11. Tone down modern ac_unit, duct, vent from bright white alu to dull galvanized grey
    def _ac_dull(k):
        b = 0.022 if k.fine else 0.0
        k.box(-0.76, 0.09, -0.60, 0.76, 1.18, 0.60, GALV_DULL, ao=0.86)
        k.box(-0.64, 0.0, -0.55, -0.46, 0.09, 0.55, DARK_IRON, ao=0.75)
        k.box(0.46, 0.0, -0.55, 0.64, 0.09, 0.55, DARK_IRON, ao=0.75)
        for x in (-0.36, 0.36):
            k.lathe([(0.30, 1.18), (0.30, 1.24), (0.25, 1.24), (0.25, 1.20), (0, 1.20)],
                    12 if k.fine else 6, DARK_IRON, (x, 0, 0), ao=0.80)
        k.box(-0.66, 0.20, 0.58, 0.66, 1.06, 0.615, DARK_IRON, 'b', ao=0.72)
    swap('ac_unit', _ac_dull)

    def _vent_dull(k):
        k.lathe([(0.20, 0), (0.20, 0.58), (0.32, 0.68), (0.34, 0.80), (0.26, 0.94), (0, 0.98)],
                10 if k.fine else 6, GALV_DULL, ao=0.84)
    swap('vent', _vent_dull)

    def _duct_dull(k):
        k.box(-2.05, 0.20, -0.30, 1.60, 0.78, 0.30, GALV_DULL, ao=0.85)
        k.box(1.60, 0.0, -0.34, 2.20, 0.82, 0.34, GALV_DULL, ao=0.85)
        for x in (-1.82, -0.68, 0.46):
            k.box(x - 0.05, 0.0, -0.32, x + 0.05, 0.20, 0.32, DARK_IRON, ao=0.75)
            k.box(x - 0.04, 0.19, -0.32, x + 0.04, 0.80, 0.32, DARK_IRON, ao=0.78)
    swap('duct', _duct_dull)

    # 12. Tone down yard97_aerial_0/1, yard97_dish_0/1 & yard97_downpipe_0/1 (dark weathered metal/black iron!)
    for s in (0, 1):
        swap(f'yard97_aerial_{s}', lambda k, s=s: build_tv_aerial_kit(k, s))
        swap(f'yard97_dish_{s}', lambda k, s=s: build_dish_kit(k, s))
        swap(f'yard97_downpipe_{s}', lambda k, s=s: build_downpipe_kit(k, 2.6 + 0.45 * s))

    print(f'upgraded {upgraded} existing roof/prop meshes in-place', flush=True)


# ---------------------------------------------------------------------------------------------------- Part 4: New Catalog
def build_new_catalog(roof_marks_mat):
    """Build all new roof2_* meshes and their BODY definitions."""
    specs = []  # (short_name, builder(k), near_m, far_m, flags, body_spec)
    # body_spec: None (pass-through) or ('brick'|'metal'|'stone', (x0, y0, z0, x1, y1, z1) in metres)

    # 14 chimney pot variants (55-75cm, leaning, cowls, empty) - long far distance so distant terraces keep skyline pots!
    for v in range(14):
        specs.append((f'pot_{v}', lambda k, v=v: build_pot_kit(k, v), 22.0, 185.0, 0, None))

    # 12 party-wall brick chimney stacks (3 brick types x 4 flue capacities) with solid BODY!
    stack_meta = {}  # short_name -> (half_x, half_z, top_y) in metres
    for bkey, bmat in (('red', 'brick_red'), ('stock', 'brick_stock'), ('dark', 'brick_dark')):
        for nf in (2, 4, 6, 8):
            sname = f'stack_{bkey}_{nf}'
            if nf == 2:
                hx, hz, sh = 0.48, 0.27, 1.25
            elif nf == 4:
                hx, hz, sh = 0.78, 0.27, 1.38
            elif nf == 6:
                hx, hz, sh = 0.80, 0.40, 1.48
            else:
                hx, hz, sh = 1.06, 0.40, 1.56
            stack_meta[sname] = (hx, hz, sh)
            specs.append((
                sname,
                lambda k, bm=bmat, nf=nf: build_stack_kit(k, bm, nf),
                28.0, 200.0, 0,
                ('brick', (-hx - 0.06, -0.35, -hz - 0.06, hx + 0.06, sh + 0.04, hz + 0.06)),
            ))

    # 4 thin dark TV aerials for chimney stacks
    for v in range(4):
        specs.append((f'aerial_{v}', lambda k, v=v: build_tv_aerial_kit(k, v), 18.0, 125.0, 0, None))

    # 2 dark-grey satellite dishes for rear walls
    for v in range(2):
        specs.append((f'dish_{v}', lambda k, v=v: build_dish_kit(k, v), 16.0, 56.0, 0, None))

    # Slate ridge tiles (matching roof_ridge_2..16 widths)
    for w in (1, 2, 4, 7, 11, 16):
        specs.append((f'ridge_slate_{w}', lambda k, w=w: build_ridge_kit(k, w, SLATE_RIDGE), 14.0, 68.0, 0, None))

    # Clay-tile verges in mortar (matching roof_roll_* widths & slopes)
    for w in (2, 5, 9, 15):
        for ang in (22, 67):
            specs.append((f'verge_clay_{w}_{ang}', lambda k, w=w, ang=ang: build_verge_kit(k, w, ang, CLAY_VERGE),
                          12.0, 56.0, 4, None))

    # Brick parapets for old flat roofs (with solid BODY!)
    for bkey, bmat in (('red', 'brick_red'), ('stock', 'brick_stock'), ('dark', 'brick_dark')):
        for w in (2, 4, 7, 11):
            a = w * 0.5
            specs.append((
                f'parapet_{bkey}_{w}',
                lambda k, bm=bmat, w=w: build_parapet_kit(k, bm, w),
                18.0, 88.0, 0,
                ('brick', (-a, -0.05, -0.15, a, 0.58, 0.15)),
            ))

    # Cast-iron 8cm street downpipes with 1.8m collars & pavement gully (discrete 1m height steps 4..14m)
    for hm in range(4, 15):
        specs.append((f'dp_{hm}', lambda k, hm=hm: build_downpipe_kit(k, float(hm)), 18.0, 64.0, 0, None))

    # Thin 3D slipped/replaced single slates & clay tiles (pre-tilted 32 deg so flags=4 covers 8..56 deg with 0 error!)
    for v in (0, 1):
        specs.append((f'slip_slate_{v}', lambda k, v=v: build_slipped_tile_kit(k, True, v, 32.0), 12.0, 50.0, 4, None))
        specs.append((f'slip_tile_{v}', lambda k, v=v: build_slipped_tile_kit(k, False, v, 32.0), 12.0, 50.0, 4, None))

    # Organic polygon-trimmed moss / lichen / soot roof cards (pre-tilted 32 deg so flags=4 hugs 8..56 deg roofs flush!)
    specs.append(('mark_moss_0', lambda k: build_roof_mark_card(k, roof_marks_mat, 0, 0, 0.98, 0.80, 32.0), 16.0, 66.0, 4, None))
    specs.append(('mark_moss_1', lambda k: build_roof_mark_card(k, roof_marks_mat, 0, 0, 1.32, 1.00, 32.0), 16.0, 70.0, 4, None))
    specs.append(('mark_lichen_0', lambda k: build_roof_mark_card(k, roof_marks_mat, 1, 0, 0.94, 0.78, 32.0), 14.0, 58.0, 4, None))
    specs.append(('mark_soot_0', lambda k: build_roof_mark_card(k, roof_marks_mat, 0, 1, 1.48, 1.72, 32.0), 18.0, 74.0, 4, None))

    # New skylight & grey iron water tank copies with solid BODY (so newly placed ones on old flat roofs are 100% solid!)
    specs.append((
        'skylight',
        build_skylight_kit,
        20.0, 92.0, 0,
        ('steel', (-1.18, 0.0, -0.82, 1.18, 0.92, 0.82)),
    ))
    specs.append((
        'water_tank',
        build_water_tank_kit,
        24.0, 110.0, 0,
        ('steel', (-0.90, 0.0, -0.70, 0.90, 1.80, 0.70)),
    ))

    built = []
    for sname, builder, near_m, far_m, flags, bspec in specs:
        pair = []
        for fine in (True, False):
            k = kit.Kit(fine)
            builder(k)
            pair.append(k)
        row, vs, ixs = encode_mesh_pair(pair, near_m * M, far_m * M, flags)
        if sname.startswith('pot_'):
            row['r'] = max(float(row['r']), 0.62 * M)
        elif sname.startswith('aerial_'):
            row['r'] = max(float(row['r']), 0.95 * M)
        built.append((PREFIX + sname, sname, row, vs, ixs, bspec))
    print(f'built {len(built)} new roof2_* models', flush=True)
    return built, stack_meta


# ---------------------------------------------------------------------------------------------------- Part 5: Climbing Guard
class ClimbingGuard:
    """Checks candidate collision boxes & wall/roof placements against ALL holds, ladders, pipes,
    zip lines, roof beams, swing bars, PLAT walks, finds.json collectibles, and rooftop jumps."""

    def __init__(self, head, sec, th, names, old_dir):
        self.holds = np.frombuffer(sec[b'HOLD'], HOLD) if b'HOLD' in sec else np.empty(0, HOLD)
        self.plats = np.frombuffer(sec[b'PLAT'], np.dtype([
            ('a', '<3f4'), ('b', '<3f4'), ('half', '<f4'), ('thick', '<f4'), ('surface', '<u4'), ('pad', '<3u4')
        ])) if b'PLAT' in sec else np.empty(0)
        self.keep_polys = []   # (geom_2d, low_y, high_y, kind_str)
        self.hold_boxes = []   # dedicated list for strict hold audit: (geom_2d, low_y, high_y, hold_kind)

        # 1. All HOLD rows (LEDGE, PIPE, LADDER, BAR, LINE, AWNING, BEAM, ROPE)
        for row in self.holds:
            a, b = row['a'].astype(float), row['b'].astype(float)
            p, q = a[[0, 2]], b[[0, 2]]
            n = row['n'].astype(float)
            kind = int(row['kind'])
            flags = int(row['flags'])
            y_lo, y_hi = min(a[1], b[1]), max(a[1], b[1])
            seg = Point(p) if hypot(*(q - p)) < 1.0 else LineString([p, q])

            if kind in (LEDGE, AWNING):
                # Direct hold line
                self.hold_boxes.append((seg.buffer(44.0, quad_segs=3), y_lo - 45.0, y_hi + 65.0, kind))
                # Hanging body corridor (+n * 110)
                sh = seg if hypot(*n) < 0.1 else (
                    Point(p + n * 110.0) if hypot(*(q - p)) < 1.0 else LineString([p + n * 110.0, q + n * 110.0])
                )
                self.hold_boxes.append((sh.buffer(148.0, quad_segs=3), y_lo - 910.0, y_hi + 100.0, kind))
                # Pull-up corridor (-n * 260) if TOP
                if flags & TOP:
                    sp = seg if hypot(*n) < 0.1 else (
                        Point(p - n * 260.0) if hypot(*(q - p)) < 1.0 else LineString([p - n * 260.0, q - n * 260.0])
                    )
                    self.hold_boxes.append((sp.buffer(188.0, quad_segs=3), y_lo - 10.0, y_hi + 790.0, kind))
            elif kind in (PIPE, LADDER, ROPE):
                c = p + n * 80.0
                self.hold_boxes.append((Point(p).buffer(210.0, quad_segs=4), y_lo - 120.0, y_hi + 790.0, kind))
                self.hold_boxes.append((Point(c).buffer(175.0, quad_segs=4), y_lo - 120.0, y_hi + 790.0, kind))
            elif kind in (LINE, BEAM):
                pad = max(145.0, float(row['room']) * 0.55 + 60.0) if kind == BEAM else 145.0
                self.hold_boxes.append((seg.buffer(pad, quad_segs=3), y_lo - 860.0, y_hi + 810.0, kind))
            elif kind == BAR:
                self.hold_boxes.append((seg.buffer(155.0, quad_segs=3), y_lo - 940.0, y_hi + 230.0, kind))

        # 2. All PLAT strips (inclined roof walks & bridges)
        self.plat_boxes = []
        for pl in self.plats:
            a, b = pl['a'].astype(float), pl['b'].astype(float)
            p, q = a[[0, 2]], b[[0, 2]]
            half = max(60.0, float(pl['half']))
            seg = Point(p) if hypot(*(q - p)) < 1.0 else LineString([p, q])
            self.plat_boxes.append((seg.buffer(half + 85.0, cap_style='flat', quad_segs=2),
                                    min(a[1], b[1]) - 30.0, max(a[1], b[1]) + 790.0))

        # 3. Collectibles (finds.json) & climbing props (roof_ladder_*, grip_*, roof_stairs)
        self.find_boxes = []
        finds_p = Path(old_dir) / 'finds.json'
        if finds_p.exists():
            for rec in json.loads(finds_p.read_text('utf-8-sig')):
                ti = int(rec['thing'])
                if 0 <= ti < len(th):
                    px, py, pz = th[ti]['p'].astype(float)
                    self.find_boxes.append((Point(px, pz).buffer(360.0, quad_segs=4), py - 120.0, py + 820.0))
        for t in th:
            if t['far'] <= 0:
                continue
            k = int(t['mesh']) - head[3]
            if 0 <= k < len(names):
                nm = names[k]
                if nm.startswith(('roof_ladder_', 'grip_', 'roof_stairs', 'rooflight', 'dormer')):
                    px, py, pz = t['p'].astype(float)
                    rad = 480.0 if nm.startswith(('roof_stairs', 'dormer')) else 340.0
                    self.find_boxes.append((Point(px, pz).buffer(rad, quad_segs=4), py - 150.0, py + 1100.0))

        # 4. Rooftop jump corridors between nearby roof PRSMs (matches holds_roofs.links budget=1433)
        self.jump_boxes = []
        ship = np.frombuffer(sec.get(b'SHIP', bytes(40)), '<u4')
        pr = np.frombuffer(sec[b'PRSM'], PRISM)
        ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1, 2)
        cut = len(pr) - int(ship[1])
        # Build polygons only for building-height PRSMs (>3m tall, area >12m2)
        b_idx, b_polys, b_top = [], [], []
        for i in range(cut):
            if pr[i]['high'] - pr[i]['low'] > 1300 and pr[i]['count'] >= 3:
                poly = Polygon(ring[int(pr[i]['first']):int(pr[i]['first']) + int(pr[i]['count'])])
                if poly.is_valid and poly.area > 12.0 * M * M:
                    b_idx.append(i)
                    b_polys.append(poly)
                    b_top.append(float(pr[i]['high']))
        if b_polys:
            b_arr = np.array(b_polys)
            b_top = np.array(b_top)
            bt = g.STRtree(b_arr)
            ii, jj = bt.query(b_arr, predicate='dwithin', distance=1433.0)
            m_ij = ii < jj
            ii, jj = ii[m_ij], jj[m_ij]
            for a_i, b_i in zip(ii, jj):
                dy = abs(b_top[a_i] - b_top[b_i])
                if dy > 1350.0:
                    continue
                ray = g.shortest_line(b_arr[a_i], b_arr[b_i])
                if 10.0 < ray.length <= 1433.0:
                    coords = np.asarray(ray.coords)
                    d = coords[1] - coords[0]
                    L = hypot(*d)
                    if L > 1.0:
                        u = d / L
                        # Extend 450 units onto both landing roofs
                        ext = LineString([coords[0] - u * 450.0, coords[1] + u * 450.0])
                        self.jump_boxes.append((ext.buffer(155.0, quad_segs=2),
                                                min(b_top[a_i], b_top[b_i]) + 20.0,
                                                max(b_top[a_i], b_top[b_i]) + 840.0))

        self.hold_geoms = np.array([x[0] for x in self.hold_boxes], dtype=object) if self.hold_boxes else np.empty(0, object)
        self.hold_lo = np.array([x[1] for x in self.hold_boxes], np.float64)
        self.hold_hi = np.array([x[2] for x in self.hold_boxes], np.float64)
        self.hold_kind = np.array([x[3] for x in self.hold_boxes], np.int32)
        self.hold_tree = g.STRtree(self.hold_geoms) if len(self.hold_geoms) else None

        self.plat_geoms = np.array([x[0] for x in self.plat_boxes], dtype=object) if self.plat_boxes else np.empty(0, object)
        self.plat_lo = np.array([x[1] for x in self.plat_boxes], np.float64)
        self.plat_hi = np.array([x[2] for x in self.plat_boxes], np.float64)
        self.plat_tree = g.STRtree(self.plat_geoms) if len(self.plat_geoms) else None

        self.find_geoms = np.array([x[0] for x in self.find_boxes], dtype=object) if self.find_boxes else np.empty(0, object)
        self.find_lo = np.array([x[1] for x in self.find_boxes], np.float64)
        self.find_hi = np.array([x[2] for x in self.find_boxes], np.float64)
        self.find_tree = g.STRtree(self.find_geoms) if len(self.find_geoms) else None

        self.jump_geoms = np.array([x[0] for x in self.jump_boxes], dtype=object) if self.jump_boxes else np.empty(0, object)
        self.jump_lo = np.array([x[1] for x in self.jump_boxes], np.float64)
        self.jump_hi = np.array([x[2] for x in self.jump_boxes], np.float64)
        self.jump_tree = g.STRtree(self.jump_geoms) if len(self.jump_geoms) else None

        print(
            f'ClimbingGuard ready: {len(self.holds)} HOLDs ({len(self.hold_boxes)} corridors), '
            f'{len(self.plat_boxes)} PLATs, {len(self.find_boxes)} finds/ladders, {len(self.jump_boxes)} jump corridors',
            flush=True,
        )

    def clear(self, poly2d, lo_y, hi_y, check_plats=True, check_jumps=True, check_finds=True):
        """Return True iff poly2d x [lo_y, hi_y] has ZERO hits against holds, plats, jumps, finds."""
        if self.hold_tree is not None:
            ids = self.hold_tree.query(poly2d, predicate='intersects')
            if len(ids) and np.any((self.hold_hi[ids] > lo_y) & (self.hold_lo[ids] < hi_y)):
                return False
        if check_plats and self.plat_tree is not None:
            ids = self.plat_tree.query(poly2d, predicate='intersects')
            if len(ids) and np.any((self.plat_hi[ids] > lo_y) & (self.plat_lo[ids] < hi_y)):
                return False
        if check_jumps and self.jump_tree is not None:
            ids = self.jump_tree.query(poly2d, predicate='intersects')
            if len(ids) and np.any((self.jump_hi[ids] > lo_y) & (self.jump_lo[ids] < hi_y)):
                return False
        if check_finds and self.find_tree is not None:
            ids = self.find_tree.query(poly2d, predicate='intersects')
            if len(ids) and np.any((self.find_hi[ids] > lo_y) & (self.find_lo[ids] < hi_y)):
                return False
        return True

    def audit_box(self, poly2d, lo_y, hi_y):
        """Return dict of hit counts for strict final report."""
        hits = Counter()
        if self.hold_tree is not None:
            ids = self.hold_tree.query(poly2d, predicate='intersects')
            bad = ids[(self.hold_hi[ids] > lo_y) & (self.hold_lo[ids] < hi_y)]
            for k in self.hold_kind[bad]:
                hits[int(k)] += 1
        if self.plat_tree is not None:
            ids = self.plat_tree.query(poly2d, predicate='intersects')
            if len(ids) and np.any((self.plat_hi[ids] > lo_y) & (self.plat_lo[ids] < hi_y)):
                hits['PLAT'] += 1
        if self.jump_tree is not None:
            ids = self.jump_tree.query(poly2d, predicate='intersects')
            if len(ids) and np.any((self.jump_hi[ids] > lo_y) & (self.jump_lo[ids] < hi_y)):
                hits['JUMP'] += 1
        return hits


# ---------------------------------------------------------------------------------------------------- Part 6: Town Fitter
class RoofFitter:
    def __init__(self, old_dir, new_dir):
        self.old_dir = Path(old_dir)
        self.new_dir = Path(new_dir)
        self.head, self.order, self.sec = addcar.load(str(self.old_dir / 'city.trc'))
        self.names = self.sec[b'PNAM'].decode().split('\0')[:-1]
        self.name_to_idx = {n: self.head[3] + i for i, n in enumerate(self.names)}
        self.mesh = np.frombuffer(self.sec[b'MESH'], MESH).copy()
        self.v = np.frombuffer(self.sec[b'VERT'], VERTEX).copy()
        self.ix = np.frombuffer(self.sec[b'INDX'], '<u4')
        self.ch = np.frombuffer(self.sec[b'CHNK'], CHNK).copy()
        self.th = np.frombuffer(self.sec[b'THNG'], THING).copy()
        self.ship = np.frombuffer(self.sec.get(b'SHIP', bytes(40)), '<u4')
        self.ring = np.frombuffer(self.sec[b'RING'], '<f4').reshape(-1, 2)
        self.pr = np.frombuffer(self.sec[b'PRSM'], PRISM).copy()
        self.fac = np.frombuffer(self.sec[b'FACD'], FACADE)
        self.grid = np.frombuffer(self.sec[b'GRID'], '<u2')
        self.hght = np.frombuffer(self.sec[b'HGHT'], '<i2').reshape(1025, 1025)
        self.surf = np.frombuffer(self.sec[b'SURF'], 'u1').reshape(2048, 2048)

        self.change = {}       # mesh_idx -> (mesh_row, vert_arr, indx_arr)
        self.new_things = []   # (short_name, (x, y, z), yaw_rad, scale, far_units, tint, tilt_byte)
        self.new_step_faces = []   # walkable top triangles for STEP
        self.new_solid_boxes = []  # (poly2d, lo_y, hi_y, label) for final climbing audit
        self.retired_boxes = []    # (poly2d, lo_y, hi_y) for neutralizing old clutter collision
        self.retired_th_idx = set()
        self.chunk_decals = defaultdict(list)  # chunk_idx -> list of (vert_arr, tri_arr)
        self.counts = Counter()

    def ground_at(self, xz):
        x = min(1023.99, max(0.0, float(xz[0]) / 512.0))
        z = min(1023.99, max(0.0, float(xz[1]) / 512.0))
        i, j = int(x), int(z)
        u, v = x - i, z - j
        h = self.hght
        return float(((1 - u) * h[i, j] + u * h[i + 1, j]) * (1 - v) + ((1 - u) * h[i, j + 1] + u * h[i + 1, j + 1]) * v)

    def survey_buildings_and_roofs(self):
        """Classify OLD vs MODERN PRSMs, map facades to PRSMs, and index all chunk roof triangles."""
        self.cut = len(self.pr) - int(self.ship[1])
        self.pr_polys = []
        self.pr_area = np.zeros(self.cut, np.float64)
        for i in range(self.cut):
            a, n = int(self.pr[i]['first']), int(self.pr[i]['count'])
            poly = Polygon(self.ring[a:a + n])
            if not poly.is_valid:
                poly = poly.buffer(0)
            self.pr_polys.append(poly)
            self.pr_area[i] = poly.area
        self.pr_arr = np.array(self.pr_polys, dtype=object)
        self.pr_tree = g.STRtree(self.pr_arr)

        # Match FACD rows to owning PRSM + record wall materials, modules, and listed status
        self.pr_mods = defaultdict(set)
        self.pr_wall_mats = defaultdict(Counter)
        self.pr_facades = defaultdict(list)
        self.fac_owner = np.full(len(self.fac), -1, np.int32)
        self.fac_listed = np.zeros(len(self.fac), bool)

        mat_names = self.sec[b'MATS'].decode().split('\0')
        modern_mats = {mat_names.index(k) for k in ('alu', 'panel', 'concrete') if k in mat_names}

        for fi, f in enumerate(self.fac):
            o = f['o'][[0, 2]].astype(float)
            d = f['along'].astype(float)
            n = right(d)
            span = float(f['cell'][0]) * int(f['cols'])
            mid = o + d * (span * 0.5)
            top = float(f['o'][1]) + float(f['cell'][1]) * int(f['rows'])
            g0 = int(f['grid'])
            nc = int(f['cols']) * int(f['rows'])
            mods = {facade.NAMES[m] for m in self.grid[g0:g0 + nc] if m < len(facade.NAMES)}
            if mods & LISTED_MODS:
                self.fac_listed[fi] = True

            owner = -1
            for step in (24.0, 220.0):
                cands = self.pr_tree.query(Point(mid - n * step), predicate='within')
                if len(cands):
                    ok = [int(c) for c in cands if self.pr[c]['high'] > f['o'][1] - 600 and self.pr_area[c] > 6.0 * M * M]
                    if ok:
                        owner = min(ok, key=lambda c: abs(float(self.pr[c]['high']) - top))
                        break
            if owner >= 0:
                self.fac_owner[fi] = owner
                self.pr_mods[owner].update(mods)
                self.pr_wall_mats[owner][int(f['mats'][0])] += max(1, nc)
                self.pr_facades[owner].append(fi)

        # Classify every building PRSM as OLD vs MODERN vs CLUTTER/SMALL
        self.is_old = np.zeros(self.cut, bool)
        self.is_modern = np.zeros(self.cut, bool)
        self.is_building = np.zeros(self.cut, bool)
        self.pr_brick = {}

        # Landmark footprints (never treat landmarks as ordinary old houses to add stacks/parapets to)
        lm_pts = []
        for t in self.th:
            if t['far'] <= 0:
                continue
            k = int(t['mesh']) - self.head[3]
            if 0 <= k < len(self.names):
                root = self.names[k].split('.')[0]
                if root in LANDMARKS:
                    lm_pts.append(Point(float(t['p'][0]), float(t['p'][2])).buffer(18.0 * M, quad_segs=4))
        lm_tree = g.STRtree(np.array(lm_pts, dtype=object)) if lm_pts else None

        brick_dark_id = mat_names.index('brick_dark')
        brick_stock_id = mat_names.index('brick_stock')
        for i in range(self.cut):
            if self.pr_area[i] < 10.0 * M * M:
                continue
            c = np.asarray(self.pr_polys[i].centroid.coords[0])
            gr = self.ground_at(c)
            lo, hi = float(self.pr[i]['low']), float(self.pr[i]['high'])
            if lo > gr + 2.5 * M or hi - lo < 2.8 * M:
                continue
            self.is_building[i] = True
            mods = self.pr_mods[i]
            wm = self.pr_wall_mats[i]
            top_mat = wm.most_common(1)[0][0] if wm else -1
            if (mods & MODERN_MODS) or (top_mat in modern_mats and not (mods & LISTED_MODS)):
                self.is_modern[i] = True
            else:
                # Exclude big landmark footprints from ordinary old-house stack additions
                in_lm = False
                if lm_tree is not None and not mods:
                    in_lm = len(lm_tree.query(self.pr_polys[i], predicate='intersects')) > 0
                if not in_lm:
                    self.is_old[i] = True
            # Choose matching stack brick style for this house
            if top_mat == brick_dark_id:
                self.pr_brick[i] = 'dark'
            elif top_mat in (brick_stock_id, mat_names.index('sandstone'), mat_names.index('limestone'),
                             mat_names.index('stucco'), mat_names.index('pebbledash')):
                self.pr_brick[i] = 'stock'
            else:
                self.pr_brick[i] = 'red'

        # Index ALL roof chunk triangles (slate, tiles, felt, copper)
        roof_mats = [MAT['slate'], MAT['tiles'], MAT['felt'], MAT['copper']]
        pts, v_ids, ch_ids, mats, normals = [], [], [], [], []
        for ci, m in enumerate(self.mesh[self.ch['mesh']]):
            t = mesh_tris(m, self.ix) + int(m['base'])
            if not len(t):
                continue
            v0 = self.v[t[:, 0]]
            take = np.isin(v0['m'], roof_mats) & (v0['n'][:, 1] > 18)
            if not np.any(take):
                continue
            o = np.array([(ci // 16 + 0.5) * 32768.0, float(self.head[5]), (ci % 16 + 0.5) * 32768.0])
            sel = t[take]
            p = self.v['p'][sel].astype(float) * float(m['scale']) + o
            pts.append(p)
            v_ids.append(sel)
            ch_ids.append(np.full(len(sel), ci, np.int32))
            mats.append(self.v['m'][sel[:, 0]].copy())
            normals.append(self.v['n'][sel[:, 0]].astype(float) / 127.0)

        self.rp = np.concatenate(pts)
        self.rv = np.concatenate(v_ids)
        self.rch = np.concatenate(ch_ids)
        self.rmat = np.concatenate(mats)
        self.rn = np.concatenate(normals)
        self.rpolys = g.polygons(self.rp[:, :, [0, 2]])
        self.rarea = g.area(self.rpolys)
        self.rtree = g.STRtree(self.rpolys)
        self.rlo = self.rp[:, :, 1].min(1)
        self.rhi = self.rp[:, :, 1].max(1)
        cr = np.cross(self.rp[:, 1] - self.rp[:, 0], self.rp[:, 2] - self.rp[:, 0])
        self.rgrad = -cr[:, [0, 2]] / np.where(np.abs(cr[:, 1:2]) < 1e-6, 1.0, cr[:, 1:2])

        print(
            f'survey: {int(self.is_building.sum())} buildings ({int(self.is_old.sum())} old, '
            f'{int(self.is_modern.sum())} modern), {len(self.rp)} roof chunk triangles',
            flush=True,
        )

    def roof_at(self, c, top_y, near=16.0):
        """Return (roof_tri_idx, height_y) of highest roof triangle below top_y at 2D point c."""
        best, y = None, -1e9
        for i in self.rtree.query(Point(c), predicate='dwithin', distance=near):
            if self.rarea[i] < 12000.0:
                continue
            h = float(self.rp[i, 0, 1] + (c - self.rp[i, 0, [0, 2]]) @ self.rgrad[i])
            if y < h < top_y:
                best, y = int(i), h
        return best, y

    def prsm_at(self, c, y=None):
        """Return owning building PRSM index at 2D point c, or -1."""
        ids = self.pr_tree.query(Point(c), predicate='within')
        cand = [int(i) for i in ids if self.is_building[i]]
        if not cand:
            return -1
        if y is None:
            return max(cand, key=lambda i: float(self.pr[i]['high']))
        return min(cand, key=lambda i: abs(float(self.pr[i]['high']) - y))

    def add_thing(self, sname, pos, yaw_rad, scale=1.0, far_m=60.0, tint=WHITE, tilt=0):
        self.new_things.append((sname, tuple(map(float, pos)), float(yaw_rad), float(scale),
                                float(far_m) * M, int(tint), int(tilt)))

    def add_step_top_box(self, c, d, hx, hz, top_y):
        """Append two walkable top triangles (STEP layer=4 FITTING) for a new solid roof object."""
        q = rect2(c, d, hx, hz)
        p3 = np.column_stack([q[:, 0], np.full(4, top_y), q[:, 1]])
        self.new_step_faces.append(np.array([p3[0], p3[1], p3[2]], np.float32))
        self.new_step_faces.append(np.array([p3[0], p3[2], p3[3]], np.float32))

    # -------------------------------------------------------------------------------- 1. Old Flat Roofs
    def clean_old_flat_roofs(self, guard):
        """Remove white boxes/tubes/aerials/sheets from old roofs; convert flat copper decks to lead flats;
        add skylights, occasional grey iron water tanks, and brick parapets where clear of climbing holds."""
        rng = Random(1997101)

        # A. Retire clutter props sitting on OLD buildings
        for ti, t in enumerate(self.th):
            if t['far'] <= 0:
                continue
            k = int(t['mesh']) - self.head[3]
            if not (0 <= k < len(self.names)):
                continue
            nm = self.names[k]
            if nm not in OLD_CLUTTER:
                continue
            c = t['p'][[0, 2]].astype(float)
            y = float(t['p'][1])
            owner = self.prsm_at(c, y)
            if owner >= 0 and self.is_old[owner]:
                t['far'] = 0.0
                self.retired_th_idx.add(ti)
                self.counts[f'retired_{nm}'] += 1
                # Record collision cleanup box
                m = self.mesh[int(t['mesh'])]
                rad = max(140.0, min(1100.0, float(m['r']) * float(t['scale']) / 4096.0))
                d = axis_of(t)
                if nm == 'duct':
                    poly = Polygon(rect2(c, d, 1020.0, 220.0))
                    top_h = y + 480.0
                elif nm == 'roof_wash':
                    poly = Polygon(rect2(c, d, 750.0, 200.0))
                    top_h = y + 880.0
                else:
                    poly = Point(c).buffer(rad + 40.0, quad_segs=4)
                    top_h = y + max(450.0, float(m['c'][1]) * 2.1 * float(t['scale']) / 4096.0)
                self.retired_boxes.append((poly, y - 40.0, top_h))

        # B. Convert ALL chunk copper triangles on ordinary houses (both flat tops AND vertical mansard parapet strips!)
        # to weathered rolled-lead flats (felt); landmark domes are prop meshes, never chunk copper.
        copper_flat = np.flatnonzero((self.rmat == MAT['copper']) & (self.rhi - self.rlo < 4.0))
        for i in copper_flat:
            self.v['m'][self.rv[i]] = MAT['felt']
            c = self.rp[i].mean(0)[[0, 2]]
            seed = int(c[0] * 0.013 + c[1] * 0.029) & 7
            shade = 198 + (seed % 5) * 6
            self.v['uv'][self.rv[i], 0] = tint565(rgb(shade - 4, shade, shade + 6))
            self.rmat[i] = MAT['felt']
        vert_cop_cnt = 0
        for ci, m in enumerate(self.mesh[self.ch['mesh']]):
            t = mesh_tris(m, self.ix) + int(m['base'])
            if not len(t):
                continue
            mask = self.v['m'][t[:, 0]] == MAT['copper']
            if np.any(mask):
                sel = t[mask]
                self.v['m'][sel] = MAT['felt']
                self.v['uv'][sel, 0] = tint565(rgb(184, 188, 194))
                vert_cop_cnt += int(mask.sum())
        self.counts['flat_copper_to_lead_tris'] = len(copper_flat)
        self.counts['vert_copper_to_lead_tris'] = vert_cop_cnt

        # C. Neutralize flat felt tint slightly toward weathered grey lead across old flat roofs
        felt_flat = np.flatnonzero((self.rmat == MAT['felt']) & (self.rhi - self.rlo < 8.0))
        for i in felt_flat:
            c = self.rp[i].mean(0)[[0, 2]]
            owner = self.prsm_at(c, float(self.rlo[i]))
            if owner >= 0 and self.is_old[owner]:
                s = (owner * 17) % 5
                val = 194 + s * 6
                self.v['uv'][self.rv[i], 0] = tint565(rgb(val - 4, val, val + 5))

        # D. Collect existing flat-roof fixtures so we never overlap them
        used_flat = []
        for ti, t in enumerate(self.th):
            if t['far'] <= 0 or ti in self.retired_th_idx:
                continue
            k = int(t['mesh']) - self.head[3]
            if 0 <= k < len(self.names):
                nm = self.names[k]
                if nm in ('skylight', 'water_tank', 'roof_stairs', 'roof_garden', 'roof_rest', 'roof_loft') or nm.startswith(('roof_ladder_', 'grip_', 'roof_head_')):
                    used_flat.append((t['p'][[0, 2]].astype(float), float(t['p'][1])))

        # Group flat felt/lead triangles by height & union into flat roof decks on OLD buildings
        flat_by_y = defaultdict(list)
        for i in np.flatnonzero((self.rmat == MAT['felt']) & (self.rhi - self.rlo < 10.0) & (self.rarea > 4000.0)):
            yk = int(round(self.rlo[i] / 8.0) * 8)
            flat_by_y[yk].append(i)

        # Also identify which flat edges ALREADY have parapets (roof_cope_* or adjacent higher walls)
        cope_pts = []
        for t in self.th:
            if t['far'] <= 0:
                continue
            k = int(t['mesh']) - self.head[3]
            if 0 <= k < len(self.names) and self.names[k].startswith('roof_cope_'):
                cope_pts.append(Point(float(t['p'][0]), float(t['p'][2])))
        cope_tree = g.STRtree(np.array(cope_pts, dtype=object)) if cope_pts else None

        placed_skylights, placed_tanks, placed_parapets = 0, 0, 0
        tank_pts = [t['p'][[0, 2]].astype(float) for ti, t in enumerate(self.th)
                    if t['far'] > 0 and ti not in self.retired_th_idx
                    and 0 <= int(t['mesh']) - self.head[3] < len(self.names)
                    and self.names[int(t['mesh']) - self.head[3]] == 'water_tank']
        for yk, ids in sorted(flat_by_y.items()):
            y = float(np.median(self.rlo[ids]))
            for poly in g.get_parts(g.union_all(self.rpolys[ids])):
                if poly.geom_type != 'Polygon' or poly.area < 14.0 * M * M:
                    continue
                centre = np.asarray(poly.centroid.coords[0])
                owner = self.prsm_at(centre, y)
                if owner < 0 or not self.is_old[owner]:
                    continue
                p = np.asarray(g.orient_polygons(poly).exterior.coords)
                edges = p[1:] - p[:-1]
                elens = np.linalg.norm(edges, axis=1)
                if not len(elens):
                    continue
                j = int(np.argmax(elens))
                d = edges[j] / max(1.0, elens[j])
                n = right(d)
                area_m2 = poly.area / (M * M)
                brick = self.pr_brick.get(owner, 'stock')

                # 1) Add weathered brick parapet along bare outer edges (only where no cope exists & clear of holds!)
                for a_pt, b_pt, L in zip(p[:-1], p[1:], elens):
                    if L < 2.2 * M:
                        continue
                    mid = (a_pt + b_pt) * 0.5
                    u = (b_pt - a_pt) / L
                    out_n = right(u)
                    # Check if already has coping
                    if cope_tree is not None and len(cope_tree.query(LineString([a_pt, b_pt]), predicate='dwithin', distance=260.0)):
                        continue
                    # Only place on true outer/open edge (not against a taller adjacent wall)
                    probe = mid + out_n * 220.0
                    adj = self.prsm_at(probe)
                    if adj >= 0 and adj != owner and float(self.pr[adj]['high']) > y + 180.0:
                        continue
                    # Inset slightly from corners so corners stay clean & never clip holds
                    seg_L = (L - 0.55 * M) / M
                    if seg_L < 1.8:
                        continue
                    c_par = mid - out_n * (0.14 * M)
                    w_choice = min((2, 4, 7, 11), key=lambda w: abs(w - seg_L))
                    scale = seg_L / w_choice
                    if not (0.72 <= scale <= 1.38):
                        continue
                    par_poly = Polygon(rect2(c_par, u, seg_L * 0.5 * M, 0.16 * M))
                    if not guard.clear(par_poly, y - 20.0, y + 0.62 * M, check_plats=True, check_jumps=True, check_finds=True):
                        continue
                    sname = f'parapet_{brick}_{w_choice}'
                    self.add_thing(sname, xyz(c_par, y), atan2(u[1], u[0]), scale=scale, far_m=88.0)
                    self.add_step_top_box(c_par, u, seg_L * 0.5 * M, 0.15 * M, y + 0.58 * M)
                    self.new_solid_boxes.append((par_poly, y - 20.0, y + 0.60 * M, sname))
                    placed_parapets += 1

        # 2) Place 1-2 Victorian skylights on genuine old flat roofs (not cramped narrow mansard strips)
                pts_rel = p - centre
                u_min, u_max = (pts_rel @ d).min(), (pts_rel @ d).max()
                v_min, v_max = (pts_rel @ n).min(), (pts_rel @ n).max()
                span_u, span_v = (u_max - u_min) / M, (v_max - v_min) / M
                had_retired = any(poly.intersects(rb[0]) and abs(rb[1] - y) < 220.0 for rb in self.retired_boxes)
                if area_m2 >= 16.5 and min(span_u, span_v) >= 3.2 and (had_retired or rng.random() < 0.55):
                    want_sky = 2 if area_m2 > 68.0 else 1
                    got_sky = 0
                    for _ in range(18):
                        if got_sky >= want_sky:
                            break
                        c_try = centre + d * rng.uniform(u_min + 1.55 * M, max(u_min + 1.56 * M, u_max - 1.55 * M)) \
                                       + n * rng.uniform(v_min + 1.25 * M, max(v_min + 1.26 * M, v_max - 1.25 * M))
                        sky_poly = Polygon(rect2(c_try, d, 1.25 * M, 0.90 * M))
                        if not poly.buffer(-0.22 * M).contains(sky_poly):
                            continue
                        if any(abs(uy - y) < 300 and hypot(*(c_try - up)) < 2.6 * M for up, uy in used_flat):
                            continue
                        if not guard.clear(sky_poly, y - 20.0, y + 1.05 * M):
                            continue
                        self.add_thing('skylight', xyz(c_try, y), atan2(d[1], d[0]), scale=1.0, far_m=92.0)
                        self.add_step_top_box(c_try, d, 1.15 * M, 0.80 * M, y + 0.92 * M)
                        self.new_solid_boxes.append((Polygon(rect2(c_try, d, 1.18 * M, 0.82 * M)), y, y + 0.92 * M, 'roof2_skylight'))
                        used_flat.append((c_try, y))
                        got_sky += 1
                        placed_skylights += 1

                # 3) Occasional grey iron sectional water tank on larger old flat roofs (> 42 m2, >= 14m apart)
                if area_m2 > 42.0 and min(span_u, span_v) >= 4.2 and rng.random() < 0.18:
                    for _ in range(14):
                        c_try = centre + d * rng.uniform(u_min + 1.5 * M, max(u_min + 1.51 * M, u_max - 1.5 * M)) \
                                       + n * rng.uniform(v_min + 1.3 * M, max(v_min + 1.31 * M, v_max - 1.3 * M))
                        if any(hypot(*(c_try - tp)) < 14.0 * M for tp in tank_pts):
                            continue
                        tk_poly = Polygon(rect2(c_try, d, 1.08 * M, 0.88 * M))
                        if not poly.contains(tk_poly):
                            continue
                        if any(abs(uy - y) < 300 and hypot(*(c_try - up)) < 2.8 * M for up, uy in used_flat):
                            continue
                        if not guard.clear(tk_poly, y - 20.0, y + 1.95 * M):
                            continue
                        self.add_thing('water_tank', xyz(c_try, y), atan2(d[1], d[0]), scale=1.0, far_m=120.0)
                        self.add_step_top_box(c_try, d, 0.88 * M, 0.68 * M, y + 1.78 * M)
                        self.new_solid_boxes.append((Polygon(rect2(c_try, d, 0.90 * M, 0.70 * M)), y, y + 1.80 * M, 'roof2_water_tank'))
                        used_flat.append((c_try, y))
                        tank_pts.append(c_try)
                        placed_tanks += 1
                        break

        self.counts['added_skylights'] = placed_skylights
        self.counts['added_water_tanks'] = placed_tanks
        self.counts['added_brick_parapets'] = placed_parapets
        print(
            f'old flat roofs: retired {len(self.retired_th_idx)} clutter props, '
            f'{len(copper_flat)} copper->lead tris, +{placed_skylights} skylights, '
            f'+{placed_tanks} grey iron tanks, +{placed_parapets} brick parapets',
            flush=True,
        )

    # -------------------------------------------------------------------------------- 2 & 3. Chimneys, Pots, Aerials & Dishes
    def fit_chimneys_aerials_dishes(self, guard, stack_meta):
        """Upgrade all existing stacks with 2-8 varied 55-75cm pots + thin dark TV aerials;
        add new party-wall brick stacks on every old house lacking one; audit/place rear dishes."""
        rng = Random(1997202)
        tx_bearing = math.radians(305.0)  # consistent Kingsmere TV transmitter direction (~NW)
        all_stack_sites = []  # (c_2d, roof_y, stack_top_y, axis_2d) for soot weathering

        # A. Collect existing chimney_pot and roof_head_* positions
        pot_idx_set = {self.name_to_idx['chimney_pot']} if 'chimney_pot' in self.name_to_idx else set()
        for nm, idx in self.name_to_idx.items():
            if nm.startswith('yard97_') and any(nm.startswith(f'yard97_{p}_') for p in (
                'rolltop', 'cannon', 'crown', 'bishop', 'pepper', 'louvre', 'square', 'flared', 'saddle', 'vented'
            )):
                pot_idx_set.add(idx)

        existing_pot_rows = [i for i, t in enumerate(self.th) if t['far'] > 0 and int(t['mesh']) in pot_idx_set]
        existing_pot_pts = np.array([self.th[i]['p'].astype(float) for i in existing_pot_rows]) if existing_pot_rows else np.empty((0, 3))
        pot_tree = g.STRtree(g.points(existing_pot_pts[:, [0, 2]])) if len(existing_pot_pts) else None

        head_rows = []
        for i, t in enumerate(self.th):
            if t['far'] <= 0:
                continue
            k = int(t['mesh']) - self.head[3]
            if 0 <= k < len(self.names) and self.names[k].startswith('roof_head_'):
                head_rows.append((i, int(self.names[k].split('_')[-1])))

        # Upgrade EVERY existing roof_head_* stack with varied 2-8 pots (55-75cm, leaning, cowls, empty) + ~50% TV aerials
        upgraded_pot_rows = set()
        stack_centers = []
        for hi, n_cap in head_rows:
            ht = self.th[hi]
            ht['far'] = max(float(ht['far']), 165.0 * M)
            c = ht['p'][[0, 2]].astype(float)
            top_y = float(ht['p'][1])
            d = axis_of(ht)
            n_dir = right(d)
            half_len = (0.11 * n_cap + 0.05) * S  # matches build_chimney_head_kit
            stack_centers.append(c)

            # Find existing pots on this stack cap & retire them so we lay a clean varied 2-8 pot group
            if pot_tree is not None:
                near = pot_tree.query(Point(c), predicate='dwithin', distance=half_len + 120.0)
                for k_loc in near:
                    ti = existing_pot_rows[int(k_loc)]
                    if abs(float(self.th[ti]['p'][1]) - top_y) < 120.0:
                        self.th[ti]['far'] = 0.0
                        upgraded_pot_rows.add(ti)

            # Decide 2 to 8 pots fitting strictly inside this stack cap width!
            if n_cap <= 1:
                slots = [(-0.15 * M, 0.0), (0.15 * M, 0.0)]
            elif n_cap == 2:
                cnt = rng.choice([2, 2, 3])
                slots = [(x, 0.0) for x in np.linspace(-half_len * 0.72, half_len * 0.72, cnt)]
            elif n_cap == 3:
                cnt = rng.choice([3, 4, 4])
                slots = [(x, 0.0) for x in np.linspace(-half_len * 0.78, half_len * 0.78, cnt)]
            else:
                # Wide 4-unit cap (~1.00m x 0.35m): 4 to 6 pots (sometimes 2 staggered rows of 3-4)
                if rng.random() < 0.34:
                    cols = rng.choice([3, 4])
                    xs = np.linspace(-half_len * 0.80, half_len * 0.80, cols)
                    slots = [(x, z) for z in (-0.11 * M, 0.11 * M) for x in xs]
                else:
                    cnt = rng.choice([4, 5, 5, 6])
                    slots = [(x, 0.0) for x in np.linspace(-half_len * 0.82, half_len * 0.82, cnt)]

            # Pick varied pot shapes per stack (include leaning, cowls, occasional empty flue!)
            base_style = rng.choice([0, 1, 2, 3, 4, 5, 6])
            for j_s, (ox, oz) in enumerate(slots):
                r_roll = rng.random()
                if r_roll < 0.12 and len(slots) >= 3:
                    pv = 13  # empty/slate-capped flue
                elif r_roll < 0.25:
                    pv = rng.choice([10, 11, 12])  # leaning pot
                elif r_roll < 0.45:
                    pv = rng.choice([7, 8, 9])  # clay saddle / H-cowl / spinning cowl
                elif r_roll < 0.72:
                    pv = base_style
                else:
                    pv = rng.choice([0, 1, 2, 3, 4, 5, 6])
                pos_2d = c + d * ox + n_dir * oz
                sc = rng.uniform(0.94, 1.05)  # keeps height strictly 55-75cm!
                self.add_thing(f'pot_{pv}', xyz(pos_2d, top_y + 18.0), rng.uniform(0.0, 2.0 * pi), scale=sc, far_m=185.0)
                self.counts['upgraded_pots'] += 1

            # Lash a thin dark TV aerial onto ~50% of stacks (consistent transmitter direction!)
            if rng.random() < 0.50:
                av = rng.choice([0, 1, 2, 3])
                side_s = rng.choice([-1, 1])
                ap = c + d * (side_s * (half_len + 0.03 * M))
                ayaw = tx_bearing + rng.uniform(-0.14, 0.14)
                self.add_thing(f'aerial_{av}', xyz(ap, top_y - 0.18 * M), ayaw, scale=rng.uniform(0.92, 1.08), far_m=125.0)
                self.counts['stack_aerials'] += 1

            # Record for soot weathering below stack
            _, ry = self.roof_at(c, top_y - 20.0)
            if ry > -1e8:
                all_stack_sites.append((c, ry, top_y, d))

        # Raise far reach on all existing roof_apron_* so flashing stays visible with stacks
        for t in self.th:
            if t['far'] > 0:
                k = int(t['mesh']) - self.head[3]
                if 0 <= k < len(self.names) and self.names[k].startswith('roof_apron_'):
                    t['far'] = max(float(t['far']), 140.0 * M)

        # Any remaining standalone old chimney_pot not near a roof_head -> upgrade in-place too
        for ti in existing_pot_rows:
            if ti in upgraded_pot_rows:
                continue
            t = self.th[ti]
            c = t['p'][[0, 2]].astype(float)
            py = float(t['p'][1])
            t['far'] = 0.0
            pv = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11])
            self.add_thing(f'pot_{pv}', xyz(c, py), rng.uniform(0.0, 2.0 * pi), scale=rng.uniform(0.94, 1.05), far_m=185.0)
            self.counts['standalone_pots_upgraded'] += 1
            stack_centers.append(c)

        # B. Add NEW brick chimney stacks over party walls on EVERY old house lacking one!
        # 1) Shared party walls between adjacent old building PRSMs
        old_ids = np.flatnonzero(self.is_old)
        old_polys = self.pr_arr[old_ids]
        old_tree = g.STRtree(old_polys)
        # Fast spatial grid (cell=8m) for stack proximity checks instead of O(N^2) Shapely scans!
        stack_grid = defaultdict(list)

        def add_stack_pt(pt):
            gx, gz = int(pt[0] // (8.0 * M)), int(pt[1] // (8.0 * M))
            stack_grid[(gx, gz)].append(pt)

        for sc in stack_centers:
            add_stack_pt(sc)

        def near_existing_stack(pt, dist=3.2 * M):
            gx, gz = int(pt[0] // (8.0 * M)), int(pt[1] // (8.0 * M))
            r_cells = int(math.ceil(dist / (8.0 * M)))
            for dx in range(-r_cells, r_cells + 1):
                for dz in range(-r_cells, r_cells + 1):
                    for sc in stack_grid.get((gx + dx, gz + dz), ()):
                        if hypot(*(pt - sc)) < dist:
                            return True
            return False

        def try_place_stack(c, d, owner_pr, nf_choices=(4, 2, 6, 8), min_sep=3.2 * M):
            if near_existing_stack(c, min_sep):
                return False
            owner_top = float(self.pr[owner_pr]['high'])
            ri, ry = self.roof_at(c, owner_top + 2800.0, near=160.0)
            if ri is None:
                return False
            # Make sure stack is not buried beneath a taller neighbour
            n_dir = right(d)
            for s in (-1, 1):
                adj = self.prsm_at(c + n_dir * (s * 0.65 * M))
                if adj >= 0 and adj != owner_pr and float(self.pr[adj]['high']) > ry + 650.0:
                    return False

            brick = self.pr_brick.get(owner_pr, 'red')
            for nf in nf_choices:
                sname = f'stack_{brick}_{nf}'
                hx, hz, sh = stack_meta[sname]
                # Keep stack above local roof slope so pots stand cleanly above ridge/slope
                slope_mag = hypot(*self.rgrad[ri])
                seat_y = ry + min(0.45 * M, slope_mag * hz * M)
                top_y = seat_y + sh * M
                box_poly = Polygon(rect2(c, d, (hx + 0.08) * M, (hz + 0.08) * M))
                if not guard.clear(box_poly, ry - 40.0, top_y + 0.78 * M):
                    continue
                self.add_thing(sname, xyz(c, seat_y), atan2(d[1], d[0]), scale=1.0, far_m=200.0)
                self.add_step_top_box(c, d, hx * M, hz * M, top_y + 0.035 * M)
                self.new_solid_boxes.append((box_poly, ry - 40.0, top_y + 0.05 * M, PREFIX + sname))

                # Place 2-8 varied terracotta pots on top of the new stack!
                slots = stack_pot_slots(nf, rng)
                base_st = rng.choice([0, 1, 2, 3, 4, 5, 6])
                for ox, oz in slots:
                    rr = rng.random()
                    if rr < 0.12 and len(slots) >= 3:
                        pv = 13
                    elif rr < 0.25:
                        pv = rng.choice([10, 11, 12])
                    elif rr < 0.46:
                        pv = rng.choice([7, 8, 9])
                    elif rr < 0.74:
                        pv = base_st
                    else:
                        pv = rng.choice([0, 1, 2, 3, 4, 5, 6])
                    p2 = c + d * (ox * M) + n_dir * (oz * M)
                    self.add_thing(f'pot_{pv}', xyz(p2, top_y + 0.032 * M), rng.uniform(0.0, 2.0 * pi),
                                   scale=rng.uniform(0.95, 1.05), far_m=185.0)
                    self.counts['new_stack_pots'] += 1

                # Lash thin dark TV aerial onto ~52% of new stacks
                if rng.random() < 0.52:
                    av = rng.choice([0, 1, 2, 3])
                    side_s = rng.choice([-1, 1])
                    ap = c + d * (side_s * (hx + 0.03) * M)
                    ayaw = tx_bearing + rng.uniform(-0.14, 0.14)
                    self.add_thing(f'aerial_{av}', xyz(ap, top_y - 0.18 * M), ayaw,
                                   scale=rng.uniform(0.94, 1.08), far_m=125.0)
                    self.counts['stack_aerials'] += 1

                add_stack_pt(c)
                all_stack_sites.append((c, ry, top_y, d))
                self.counts['new_party_stacks'] += 1
                return True
            return False

        # Pass 1: Shared party walls between adjacent old buildings
        ii, jj = old_tree.query(old_polys, predicate='dwithin', distance=180.0)
        pair_mask = ii < jj
        for a_loc, b_loc in zip(ii[pair_mask], jj[pair_mask]):
            pa, pb = int(old_ids[a_loc]), int(old_ids[b_loc])
            if abs(float(self.pr[pa]['high']) - float(self.pr[pb]['high'])) > 4.5 * M:
                continue
            inter = self.pr_polys[pa].buffer(120.0).intersection(self.pr_polys[pb].buffer(120.0))
            if inter.is_empty:
                continue
            rect = inter.minimum_rotated_rectangle
            if rect.geom_type != 'Polygon':
                continue
            pts = np.asarray(rect.exterior.coords)[:4]
            e0, e1 = pts[1] - pts[0], pts[2] - pts[1]
            l0, l1 = hypot(*e0), hypot(*e1)
            wall_len = max(l0, l1)
            if wall_len < 2.8 * M:
                continue
            d = (e0 / l0) if l0 >= l1 else (e1 / l1)
            mid = np.asarray(inter.centroid.coords[0])
            # Pick the higher of the two neighbouring roofs as primary seating owner
            owner = pa if float(self.pr[pa]['high']) >= float(self.pr[pb]['high']) else pb
            # Try middle of party wall (right over the ridge/centre of party wall!) then offset positions
            for frac in (0.0, 0.16, -0.16, 0.30, -0.30, 0.42, -0.42):
                c_try = mid + d * (frac * wall_len)
                if try_place_stack(c_try, d, owner, nf_choices=(6, 4, 8, 2), min_sep=3.6 * M):
                    break

        # Pass 2: Every remaining old house PRSM that still has ZERO chimney stacks within 5.5m!
        for pr_i in old_ids:
            poly = self.pr_polys[pr_i]
            if poly.area < 14.0 * M * M:
                continue
            # Check if any stack already stands on or right next to this house (fast grid query!)
            minx, minz, maxx, maxz = poly.bounds
            pad_b = 1.2 * M
            gx0, gx1 = int((minx - pad_b) // (8.0 * M)), int((maxx + pad_b) // (8.0 * M))
            gz0, gz1 = int((minz - pad_b) // (8.0 * M)), int((maxz + pad_b) // (8.0 * M))
            has_st = False
            pbuf = poly.buffer(pad_b)
            for gx in range(gx0, gx1 + 1):
                for gz in range(gz0, gz1 + 1):
                    for sc in stack_grid.get((gx, gz), ()):
                        if pbuf.covers(Point(sc)):
                            has_st = True
                            break
                    if has_st:
                        break
                if has_st:
                    break
            if has_st:
                continue
            rect = poly.minimum_rotated_rectangle
            if rect.geom_type != 'Polygon':
                continue
            pts = np.asarray(rect.exterior.coords)[:4]
            e0, e1 = pts[1] - pts[0], pts[2] - pts[1]
            l0, l1 = hypot(*e0), hypot(*e1)
            # Align stack along the shorter party/gable side or longer ridge depending on geometry
            long_d, short_d = ((e0 / l0, e1 / l1) if l0 >= l1 else (e1 / l1, e0 / l0))
            long_l, short_l = max(l0, l1), min(l0, l1)
            cen = np.asarray(poly.centroid.coords[0])
            # Place on the side/party edge (near +-0.42 * long_l along long axis, centred on ridge)
            candidates = [
                (cen + long_d * (0.40 * long_l), short_d),
                (cen - long_d * (0.40 * long_l), short_d),
                (cen + short_d * (0.36 * short_l), long_d),
                (cen, long_d),
            ]
            # For long terraces (>12m), allow multiple party-wall stacks every ~6.5m!
            if long_l > 12.0 * M:
                n_div = max(2, int(round(long_l / (6.5 * M))))
                candidates = [(cen + long_d * ((k / n_div - 0.5) * long_l), short_d) for k in range(1, n_div)] + candidates
            nf_pref = (6, 4, 2) if poly.area > 55.0 * M * M else (4, 2)
            placed_any = False
            for c_try, d_try in candidates:
                if try_place_stack(c_try, d_try, int(pr_i), nf_choices=nf_pref, min_sep=4.5 * M):
                    placed_any = True
                    if long_l <= 12.0 * M:
                        break
            if not placed_any:
                self.counts['old_houses_no_stack_room'] += 1

        # C. Audit ALL existing satellite dishes (yard97_dish_*, high_dish.12):
        # ZERO on listed fronts, shopfronts, or road-facing street fronts! Allow ONLY on genuine residential BACKS!
        dish_mesh_ids = {self.name_to_idx[n] for n in ('yard97_dish_0', 'yard97_dish_1', 'high_dish.12') if n in self.name_to_idx}

        def surf_kind_at(pt2):
            sx = int(np.clip(pt2[0] // 256, 0, 2047))
            sz = int(np.clip(pt2[1] // 256, 0, 2047))
            return int(self.surf[sx, sz]) & 7  # 0 = road/carriageway, 1 = pavement, 3 = rear yard/lawn/garden

        forbidden_segs = []
        rear_candidates = []  # (origin_2d, along_2d, normal_2d, y_base, span, total_h, pr_owner)
        for fi, f in enumerate(self.fac):
            o = f['o'][[0, 2]].astype(float)
            d = f['along'].astype(float)
            n = right(d)
            span = float(f['cell'][0]) * int(f['cols'])
            tot_h = float(f['cell'][1]) * int(f['rows'])
            g0 = int(f['grid'])
            nc = int(f['cols']) * int(f['rows'])
            mods = {facade.NAMES[m] for m in self.grid[g0:g0 + nc] if m < len(facade.NAMES)}
            mid = o + d * (span * 0.5)
            s_near = surf_kind_at(mid + n * (2.5 * M))
            s_mid = surf_kind_at(mid + n * (5.5 * M))
            s_far = surf_kind_at(mid + n * (9.0 * M))
            faces_road = (s_near == 0 or s_mid == 0 or s_far == 0)
            is_listed_or_shop = bool(self.fac_listed[fi] or (mods & LISTED_MODS) or any('shop' in m for m in mods))
            if is_listed_or_shop or faces_road:
                forbidden_segs.append(LineString([o, o + d * span]).buffer(1.4 * M, quad_segs=2))
            # Genuine non-listed residential BACK wall facing rear yard/garden (surf==3, zero road within 9m)
            elif ('house_pipe' in mods or 'sash_1' in mods) and not (mods & MODERN_MODS) and s_near == 3:
                owner_i = int(self.fac_owner[fi])
                if owner_i >= 0 and self.is_old[owner_i] and not (
                    self.pr_mods[owner_i] & {'timber_window', 'timber_blank', 'timber_oriel', 'stone_pediment', 'stone_arch', 'grand_door', 'arcade'}
                ):
                    if float(f['o'][1]) > self.ground_at(o) + 2.4 * M and span > 2.2 * M:
                        rear_candidates.append((o, d, n, float(f['o'][1]), span, tot_h, owner_i))

        forbidden_tree = g.STRtree(np.array(forbidden_segs, dtype=object)) if forbidden_segs else None
        for ti, t in enumerate(self.th):
            if t['far'] <= 0 or int(t['mesh']) not in dish_mesh_ids:
                continue
            pt = Point(float(t['p'][0]), float(t['p'][2]))
            if forbidden_tree is not None and len(forbidden_tree.query(pt, predicate='intersects')):
                t['far'] = 0.0
                self.retired_th_idx.add(ti)
                self.counts['dishes_removed_listed_fronts'] += 1

        # Sparingly add dark-grey satellite dishes on non-listed residential BACKS (~14% of qualifying rear walls)
        dish_pts = []
        for o, d, n, y0, span, tot_h, owner in rear_candidates:
            # Must face generally south/east/west (Astra 19.2E satellite visibility) and never near a listed/street wall
            if n[1] > 0.45:
                continue
            if rng.random() > 0.14:
                continue
            pos2 = o + d * (span * rng.uniform(0.14, 0.28)) + n * 4.0
            if any(hypot(*(pos2 - dp)) < 9.5 * M for dp in dish_pts):
                continue
            if forbidden_tree is not None and len(forbidden_tree.query(Point(pos2), predicate='intersects')):
                continue
            dy = y0 + min(tot_h * 0.55, 1.45 * M)
            d_poly = Point(pos2 + n * 120.0).buffer(240.0, quad_segs=4)
            if not guard.clear(d_poly, dy - 180.0, dy + 420.0, check_plats=False, check_jumps=False):
                continue
            dv = rng.choice([0, 1])
            self.add_thing(f'dish_{dv}', xyz(pos2, dy), atan2(d[1], d[0]), scale=1.0, far_m=62.0)
            dish_pts.append(pos2)
            self.counts['rear_dishes_added'] += 1

        print(
            f'chimneys & aerials: upgraded {self.counts["upgraded_pots"]} existing pots, '
            f'+{self.counts["new_party_stacks"]} new party-wall stacks (+{self.counts["new_stack_pots"]} pots), '
            f'+{self.counts["stack_aerials"]} thin dark TV aerials, '
            f'removed {self.counts["dishes_removed_listed_fronts"]} listed-front dishes, '
            f'+{self.counts["rear_dishes_added"]} rear dishes',
            flush=True,
        )
        return all_stack_sites

    # -------------------------------------------------------------------------------- 4. Ridges, Verges & Street Downpipes
    def fit_ridges_verges_downpipes(self, guard):
        """Match ridge tiles & mortar verges to slate vs clay roofs; add 8cm black cast-iron street downpipes
        with collars every 1.8m, 3cm stand-off, hopper head, and recessed cast-iron pavement gully."""
        # A. Re-assign roof_ridge_* on slate roofs -> roof2_ridge_slate_*
        #    and roof_roll_* on clay-tile roofs -> roof2_verge_clay_*
        ridge_ids = {self.name_to_idx[f'roof_ridge_{w}']: w for w in (1, 2, 4, 7, 11, 16) if f'roof_ridge_{w}' in self.name_to_idx}
        roll_ids = {self.name_to_idx[f'roof_roll_{w}_{a}']: (w, a) for w in (2, 5, 9, 15) for a in (22, 67)
                    if f'roof_roll_{w}_{a}' in self.name_to_idx}

        # Map each ridge/roll instance to replacement short_name by inspecting the dominant adjacent pitched roof
        # (avoids picking narrow clay ridge beds that buildings.py placed over slate ridges!)
        def dominant_pitch_mat(c, y, search_r=520.0):
            slate_a, tile_a = 0.0, 0.0
            for idx_r in self.rtree.query(Point(c), predicate='dwithin', distance=search_r):
                mm = self.rmat[idx_r]
                if mm not in (MAT['slate'], MAT['tiles']):
                    continue
                if self.rarea[idx_r] < 0.7 * M * M or self.rhi[idx_r] - self.rlo[idx_r] < 35.0:
                    continue
                if self.rlo[idx_r] - 320.0 <= y <= self.rhi[idx_r] + 320.0:
                    if mm == MAT['slate']:
                        slate_a += float(self.rarea[idx_r])
                    else:
                        tile_a += float(self.rarea[idx_r])
            if slate_a == 0.0 and tile_a == 0.0:
                return -1
            return MAT['slate'] if slate_a >= tile_a else MAT['tiles']

        self.mesh_reassign = []  # (th_index, new_short_name)
        for ti, t in enumerate(self.th):
            if t['far'] <= 0:
                continue
            mid = int(t['mesh'])
            if mid in ridge_ids:
                c = t['p'][[0, 2]].astype(float)
                y = float(t['p'][1])
                if dominant_pitch_mat(c, y) == MAT['slate']:
                    self.mesh_reassign.append((ti, f'ridge_slate_{ridge_ids[mid]}'))
                    self.counts['ridges_matched_slate'] += 1
            elif mid in roll_ids:
                c = t['p'][[0, 2]].astype(float)
                y = float(t['p'][1])
                if dominant_pitch_mat(c, y) == MAT['tiles']:
                    w, ang = roll_ids[mid]
                    self.mesh_reassign.append((ti, f'verge_clay_{w}_{ang}'))
                    self.counts['verges_matched_clay'] += 1

        # B. Add black cast-iron 8 cm street-front downpipes (3 cm off wall, 1.8 m collars, pavement gully!)
        # Build spatial index of vertical climb holds (PIPE, LADDER, ROPE) & existing downpipes so we never overlap them
        vert_hold_pts = []
        for row in guard.holds:
            if int(row['kind']) in (PIPE, LADDER, ROPE):
                vert_hold_pts.append(Point(float(row['a'][0]), float(row['a'][2])).buffer(280.0, quad_segs=3))
        vert_hold_tree = g.STRtree(np.array(vert_hold_pts, dtype=object)) if vert_hold_pts else None

        existing_pipes = []
        for t in self.th:
            if t['far'] <= 0:
                continue
            k = int(t['mesh']) - self.head[3]
            if 0 <= k < len(self.names) and ('downpipe' in self.names[k] or 'grip_drain' in self.names[k]):
                existing_pipes.append(t['p'][[0, 2]].astype(float))

        # Index all house_pipe / service facades so we don't duplicate existing pipe columns
        pipe_fac_pts = []
        for f in self.fac:
            g0 = int(f['grid'])
            nc = int(f['cols']) * int(f['rows'])
            for k_c, m in enumerate(self.grid[g0:g0 + nc]):
                if m < len(facade.NAMES) and facade.NAMES[m] in ('house_pipe', 'service', 'mill_blank'):
                    col_i = k_c % int(f['cols'])
                    pt = f['o'][[0, 2]].astype(float) + f['along'].astype(float) * ((col_i + 0.5) * float(f['cell'][0]))
                    pipe_fac_pts.append(pt)

        pipe_grid = defaultdict(list)

        def add_pipe_pt(pt):
            pipe_grid[(int(pt[0] // (6.0 * M)), int(pt[1] // (6.0 * M)))].append(pt)

        def near_pipe(pt, dist=4.2 * M):
            gx, gz = int(pt[0] // (6.0 * M)), int(pt[1] // (6.0 * M))
            for dx in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for ep in pipe_grid.get((gx + dx, gz + dz), ()):
                        if hypot(*(pt - ep)) < dist:
                            return True
            return False

        for ep in existing_pipes:
            add_pipe_pt(ep)
        for ep in pipe_fac_pts:
            add_pipe_pt(ep)
        placed_dp = 0

        # Walk every eaves FACD strip (gutter / cornice / coping; skip jettied timber_eaves where wall steps back)
        for fi, f in enumerate(self.fac):
            owner = self.fac_owner[fi]
            if owner < 0 or not self.is_old[owner]:
                continue
            g0 = int(f['grid'])
            m_top = self.grid[g0]
            top_name = facade.NAMES[m_top] if m_top < len(facade.NAMES) else ''
            if top_name not in ('gutter', 'cornice', 'coping'):
                continue
            span = float(f['cell'][0]) * int(f['cols'])
            if span < 2.2 * M:
                continue
            o = f['o'][[0, 2]].astype(float)
            d = f['along'].astype(float)
            n = right(d)
            eaves_y = float(f['o'][1]) + float(f['cell'][1]) * int(f['rows']) - (0.06 * M if top_name == 'gutter' else 0.14 * M)

            # Place at left or right party-wall pier edge (12 cm inside edge, clear of windows/doors)
            side_order = (0.12 * M, span - 0.12 * M) if ((int(o[0] + o[1]) // 100) % 2 == 0) else (span - 0.12 * M, 0.12 * M)
            for off_x in side_order:
                pos2 = o + d * off_x
                shoe_pt = pos2 + n * (0.20 * M)
                sx = int(np.clip(shoe_pt[0] // 256, 0, 2047))
                sz = int(np.clip(shoe_pt[1] // 256, 0, 2047))
                code = int(self.surf[sx, sz])
                if (code & 7) in (4, 6) or (code & 32):
                    continue
                if near_pipe(pos2, 3.2 * M):
                    continue
                # Verify ground wall directly below this edge is on the SAME plane (no jetty step-back!)
                wall_probe = pos2 - n * 30.0
                if not self.pr_polys[owner].buffer(45.0).covers(Point(wall_probe)):
                    continue
                # Ensure clear of vertical climb holds (PIPE, LADDER, ROPE)
                if vert_hold_tree is not None and len(vert_hold_tree.query(Point(pos2), predicate='intersects')):
                    continue
                gy = self.ground_at(shoe_pt) - (48.0 if (code & 8) else 0.0)
                pipe_h_m = (eaves_y - gy) / M
                if not (3.8 <= pipe_h_m <= 14.4):
                    continue
                hm = int(np.clip(round(pipe_h_m), 4, 14))
                self.add_thing(f'dp_{hm}', xyz(pos2 + n * 2.0, gy), atan2(d[1], d[0]), scale=1.0, far_m=64.0)
                add_pipe_pt(pos2)
                placed_dp += 1
                break

        self.counts['street_downpipes_added'] = placed_dp
        print(
            f'ridges/verges/downpipes: {self.counts["ridges_matched_slate"]} slate ridges, '
            f'{self.counts["verges_matched_clay"]} clay verges, +{placed_dp} black iron 8cm downpipes w/ gullies',
            flush=True,
        )

    # -------------------------------------------------------------------------------- 5. Roof Weathering & Soot
    def weather_roofs(self, stack_sites, roof_marks_mat):
        """Per-roof natural tint variation, north-side moss/lichen, chimney soot below every stack,
        and scattered 3D slipped/replaced slates & tiles."""
        rng = Random(1997303)

        # Build spatial index of all chimney stacks for downslope soot darkening
        stack_pts = np.array([s[0] for s in stack_sites]) if stack_sites else np.empty((0, 2))
        stack_ys = np.array([s[1] for s in stack_sites]) if stack_sites else np.empty(0)
        stack_tree = g.STRtree(g.points(stack_pts)) if len(stack_pts) else None

        # Retire any legacy roof_moss_* on non-north-facing slopes (so moss only grows on the NORTH side!)
        for ti, t in enumerate(self.th):
            if t['far'] <= 0:
                continue
            k = int(t['mesh']) - self.head[3]
            if 0 <= k < len(self.names) and self.names[k].startswith('roof_moss_'):
                c = t['p'][[0, 2]].astype(float)
                y = float(t['p'][1])
                ri, _ = self.roof_at(c, y + 120.0, near=140.0)
                if ri is None or float(self.rn[ri, 2]) <= 0.25 or not self.rpolys[ri].buffer(-0.75 * M).covers(Point(c)):
                    t['far'] = 0.0
                    self.counts['retired_south_moss'] += 1

        # A. Per-roof natural colour variation + north-slope mossy cast + soot vertex AO on chunk roofs
        sloped_idx = np.flatnonzero(np.isin(self.rmat, [MAT['slate'], MAT['tiles']]) & (self.rhi - self.rlo > 20.0))
        roof_mark_props = 0
        slipped_props = 0

        for i in sloped_idx:
            is_slate = (self.rmat[i] == MAT['slate'])
            tri = self.rp[i]
            cen = tri.mean(0)
            c2 = cen[[0, 2]]
            owner = self.prsm_at(c2, float(cen[1]))
            seed = owner if owner >= 0 else int(c2[0] * 0.017 + c2[1] * 0.031)
            north = float(self.rn[i, 2])  # +z is North in Kingsmere!

            # Subtle per-roof tint variation strictly inside target colour palettes!
            # Slate target: #5b6066..#3f4348 (base texture is ~#4d5257, so tint 0.86..1.10 keeps exact range)
            # Clay tile target: #7a4a38..#5e3a2d (base texture after chunk mult is ~#684131, tint 0.88..1.10)
            r_h = ((seed * 2654435761) & 0xffffffff) / 4294967295.0
            r_w = (((seed * 2246822519 + 17) & 0xffffffff) / 4294967295.0) - 0.5
            if is_slate:
                lum = 216 + int((r_h - 0.5) * 38)  # 197..235
                cr_ = lum - 3 + int(r_w * 8)
                cg_ = lum + int(r_w * 4)
                cb_ = lum + 5 - int(r_w * 6)
            else:
                lum = 224 + int((r_h - 0.5) * 36)  # 206..242
                cr_ = lum + 4 + int(r_w * 10)
                cg_ = lum - 2 + int(r_w * 6)
                cb_ = lum - 4 - int(r_w * 6)

            # North-facing slope subtle mossy cool-olive patina
            if north > 0.25:
                m_f = min(1.0, (north - 0.25) * 1.15)
                cr_ = int(cr_ * (1.0 - 0.07 * m_f))
                cg_ = int(cg_ * (1.0 + 0.01 * m_f))
                cb_ = int(cb_ * (1.0 - 0.09 * m_f))

            # Soot darkening near & downslope of any chimney stack!
            soot_k = 0.0
            if stack_tree is not None:
                near = stack_tree.query(Point(c2), predicate='dwithin', distance=3.4 * M)
                for si in near:
                    dy = float(stack_ys[si]) - float(cen[1])
                    if -0.8 * M < dy < 2.8 * M:
                        d_s = hypot(*(c2 - stack_pts[si])) / M
                        if d_s < 3.4:
                            soot_k = max(soot_k, (1.0 - d_s / 3.4) * 0.42)

            if soot_k > 0.04:
                dark = 1.0 - soot_k * 0.55
                cr_, cg_, cb_ = int(cr_ * dark), int(cg_ * dark), int(cb_ * dark)
                cur_ao = self.v['ao'][self.rv[i]].astype(float)
                self.v['ao'][self.rv[i]] = np.clip(cur_ao * (1.0 - soot_k * 0.48), 118, 255).astype(np.uint8)

            tint_val = tint565(rgb(int(np.clip(cr_, 115, 255)), int(np.clip(cg_, 115, 255)), int(np.clip(cb_, 115, 255))))
            self.v['uv'][self.rv[i], 0] = tint_val

            # B. Scatter organic north-side moss, lichen, and thin 3D slipped/replaced slates on larger slopes
            if self.rarea[i] < 1.8 * M * M:
                continue
            slope = hypot(*self.rgrad[i])
            if not (0.28 <= slope <= 1.35):
                continue
            # Local frame: d along horizontal eaves, n_down pointing downslope
            down = -self.rgrad[i] / slope
            eaves_d = np.array([-down[1], down[0]])
            yaw = atan2(eaves_d[1], eaves_d[0])
            # Local frame: d=eaves_d along horizontal eaves; right(eaves_d) = +down (local +z runs DOWNSLOPE!).
            # Cards & slipped tiles are pre-tilted by +32 deg in kit.py; flags=4 adds delta = -(atan(slope) - 32 deg),
            # keeping |k.x| <= 0.45 (< 126/256) so EVERY 8..56 deg roof pitch matches the roof plane to < 1 mm!
            kx = -math.tan(math.atan(slope) - math.radians(32.0))
            kx_byte = int(np.clip(round(kx * 256.0), -126, 126)) & 255
            tilt_pack = kx_byte

            # 1) North-facing slope moss cushions & subtle coastal lichen (strictly inset >= 0.85m from verges/ridges!)
            if north > 0.25 and rng.random() < 0.38:
                u_f = rng.uniform(0.28, 0.72)
                v_f = rng.uniform(0.25, 0.68)
                if u_f + v_f > 0.88:
                    u_f, v_f = 0.34, 0.34
                pt3 = tri[0] * (1 - u_f - v_f) + tri[1] * u_f + tri[2] * v_f
                if self.rpolys[i].buffer(-0.85 * M).covers(Point(pt3[0], pt3[2])):
                    mname = 'mark_moss_0' if rng.random() < 0.70 else 'mark_moss_1'
                    self.add_thing(mname, (pt3[0], pt3[1] + 2.0, pt3[2]), yaw,
                                   scale=rng.uniform(0.78, 1.08), far_m=66.0, tilt=tilt_pack)
                    roof_mark_props += 1
            elif rng.random() < 0.11:
                # Subtle coastal lichen rosette on older slopes
                u_f = rng.uniform(0.28, 0.68)
                v_f = rng.uniform(0.28, 0.68)
                if u_f + v_f > 0.88:
                    u_f, v_f = 0.33, 0.33
                pt3 = tri[0] * (1 - u_f - v_f) + tri[1] * u_f + tri[2] * v_f
                if self.rpolys[i].buffer(-0.85 * M).covers(Point(pt3[0], pt3[2])):
                    self.add_thing('mark_lichen_0', (pt3[0], pt3[1] + 2.0, pt3[2]), yaw,
                                   scale=rng.uniform(0.74, 1.04), far_m=58.0, tilt=tilt_pack)
                    roof_mark_props += 1

            # 2) Thin 3D single slipped/replaced slates or clay tiles (~22% of slopes)
            if rng.random() < 0.22:
                u_f, v_f = rng.uniform(0.24, 0.68), rng.uniform(0.24, 0.68)
                if u_f + v_f > 0.90:
                    u_f, v_f = 0.35, 0.32
                pt3 = tri[0] * (1 - u_f - v_f) + tri[1] * u_f + tri[2] * v_f
                if self.rpolys[i].buffer(-0.45 * M).covers(Point(pt3[0], pt3[2])):
                    sv = rng.choice([0, 1])
                    sname = f'slip_slate_{sv}' if is_slate else f'slip_tile_{sv}'
                    self.add_thing(sname, (pt3[0], pt3[1] + 2.0, pt3[2]), yaw,
                                   scale=rng.uniform(0.92, 1.16), far_m=50.0, tilt=tilt_pack)
                    slipped_props += 1

        # C. Chimney soot wash fans placed directly downslope below chimney stacks (flush via 32 deg pre-tilt!)
        soot_fans = 0
        for sc, ry, top_y, sd in stack_sites:
            ri, h0 = self.roof_at(sc, top_y - 10.0, near=160.0)
            if ri is None or self.rmat[ri] not in (MAT['slate'], MAT['tiles']):
                continue
            slope = hypot(*self.rgrad[ri])
            if not (0.25 <= slope <= 1.35):
                continue
            down = -self.rgrad[ri] / slope
            eaves_d = np.array([-down[1], down[0]])
            yaw = atan2(eaves_d[1], eaves_d[0])
            kx_soot = -math.tan(math.atan(slope) - math.radians(32.0))
            kx_byte = int(np.clip(round(kx_soot * 256.0), -126, 126)) & 255
            # Centre the soot wash 0.92m downslope from the chimney stack apron
            p_soot = sc + down * (0.92 * M)
            if self.rpolys[ri].buffer(-0.32 * M).covers(Point(p_soot)):
                sy = float(self.rp[ri, 0, 1] + (p_soot - self.rp[ri, 0, [0, 2]]) @ self.rgrad[ri])
                self.add_thing('mark_soot_0', (p_soot[0], sy + 2.0, p_soot[1]), yaw,
                               scale=rng.uniform(0.85, 1.15), far_m=72.0, tilt=kx_byte)
                soot_fans += 1

        self.counts['roof_mark_moss_lichen'] = roof_mark_props
        self.counts['roof_soot_fans'] = soot_fans
        self.counts['roof_slipped_tiles_3d'] = slipped_props
        print(
            f'weathering: tinted {len(sloped_idx)} pitched roof tris, '
            f'+{roof_mark_props} moss/lichen overlays, +{soot_fans} stack soot fans, +{slipped_props} 3D slipped tiles',
            flush=True,
        )

    # -------------------------------------------------------------------------------- 6. Pack, Collision & Verify
    def finalize_and_save(self, built_models, guard):
        """Append new meshes/BODY/PART/THNG/STEP, neutralize retired clutter PRSM/CLMB/STEP/CFIT,
        reindex CHNK + ROOM + HOLD + CFIT + finds.json, audit ZERO climbing hits, and save atomically."""
        s, h = self.sec, self.head
        base_mesh = int(h[4])

        # 1. Build new MESH rows, BODY/PART rows, and short_name -> global mesh_idx map
        sname_to_mesh = {}
        new_mesh_rows = np.zeros(len(built_models), MESH)
        body_table = {}
        new_names = []
        for j, (full_name, sname, row, vs, ixs, bspec) in enumerate(built_models):
            sname_to_mesh[sname] = base_mesh + j
            new_names.append(full_name)
            self.change[base_mesh + j] = (row, vs, ixs)
            if bspec is not None:
                matter, (x0, y0, z0, x1, y1, z1) = bspec
                body_table[full_name] = bodies.fixed(
                    matter, bodies.box(x0 * M, y0 * M, z0 * M, x1 * M, y1 * M, z1 * M)
                )

        # Resolve deferred ridge/verge mesh reassignments
        for ti, new_sn in getattr(self, 'mesh_reassign', []):
            self.th[ti]['mesh'] = sname_to_mesh[new_sn]

        # Append BODY & PART rows (matching fit_s_objects.py + zero rows for pass-through props)
        old_body = np.frombuffer(s[b'BODY'], bodies.BODY)
        old_part = np.frombuffer(s[b'PART'], bodies.PART)
        new_bodies = np.zeros(len(built_models), bodies.BODY)
        extra_parts = []
        if body_table:
            bodies.TABLE.update(body_table)
            try:
                shapes, parts = bodies.tables(body_table)
            finally:
                for fn in body_table:
                    del bodies.TABLE[fn]
            shapes = shapes.copy()
            shapes['first'] += len(old_part)
            extra_parts.append(parts)
            fn_to_shape = {fn: sh for fn, sh in zip(body_table.keys(), shapes)}
            for j, fn in enumerate(new_names):
                if fn in fn_to_shape:
                    new_bodies[j] = fn_to_shape[fn]
        s[b'BODY'] = old_body.tobytes() + new_bodies.tobytes()
        if extra_parts:
            s[b'PART'] = old_part.tobytes() + b''.join(p.tobytes() for p in extra_parts)

        # Append PNAM & shift chunk mesh indices (chunks live after head[4])
        s[b'PNAM'] += b''.join((fn + '\0').encode() for fn in new_names)
        h[4] += len(built_models)
        self.ch['mesh'] += len(built_models)

        # 2. Repack MESH / VERT / INDX cleanly (preserving ALL existing prop indices!)
        combined_mesh = np.concatenate((self.mesh[:base_mesh], new_mesh_rows, self.mesh[base_mesh:]))
        vs_out, ix_out, nv, ni = [], [], 0, 0
        for i, m in enumerate(combined_mesh):
            if i in self.change:
                m_new, v_new, t_new = self.change[i]
                combined_mesh[i] = m_new
                v_arr, t_arr = v_new, t_new
            else:
                spans = [mesh_tris(m, self.ix, lod).ravel() for lod in range(3)]
                spans_at, parts_ix, sz = {}, [], 0
                for lod, t in enumerate(spans):
                    key = (int(m['first'][lod]), len(t))
                    if key not in spans_at:
                        spans_at[key] = sz
                        parts_ix.append(t)
                        sz += len(t)
                    combined_mesh[i]['first'][lod] = spans_at[key]
                t_arr = np.concatenate(parts_ix) if parts_ix else np.empty(0, '<u4')
                used, t_arr = np.unique(t_arr, return_inverse=True)      # only the corners in use: other steps lay theirs at the end of the list
                v_arr = self.v[used.astype(np.int64) + int(m['base'])]
            combined_mesh[i]['base'] = nv
            combined_mesh[i]['first'] += ni
            vs_out.append(v_arr)
            ix_out.append(t_arr.astype('<u4', copy=False))
            nv += len(v_arr)
            ni += len(t_arr)

        s[b'VERT'] = np.concatenate(vs_out).tobytes()
        s[b'INDX'] = np.concatenate(ix_out).tobytes()
        s[b'MESH'] = combined_mesh.tobytes()

        # 3. Create new THNG rows & stably reindex into CHNK buckets
        fresh = np.zeros(len(self.new_things), THING)
        for i, (sname, pos, yaw, scale, far_u, tint, tilt) in enumerate(self.new_things):
            t = fresh[i]
            t['p'] = pos
            t['mesh'] = sname_to_mesh[sname]
            t['yaw'] = round(yaw * 32768.0 / pi) & 65535
            t['scale'] = round(scale * 4096.0)
            t['far'] = far_u
            t['tint'] = tint
            # Pack tilt byte into byte 2 (seed<<8 >> 24 = k.x in city_shaders.h!) for flags=4 props
            t['seed'] = ((i + 1) & 65535) | ((tilt & 255) << 16)

        n_chunked = int(self.ch['things'][:, 1].sum())
        cells = np.clip((fresh['p'][:, [0, 2]] / 32768.0).astype(int), 0, 15) if len(fresh) else np.empty((0, 2), int)
        bucket = np.r_[
            np.repeat(np.arange(256), self.ch['things'][:, 1]),
            np.full(len(self.th) - n_chunked, 256),
            cells[:, 0] * 16 + cells[:, 1] if len(fresh) else np.empty(0, int),
        ]
        perm = np.argsort(bucket, kind='stable')
        remap = np.argsort(perm)[:len(self.th)]
        table = np.concatenate((self.th, fresh))[perm]
        assert np.array_equal(table[remap], self.th)
        edges = np.searchsorted(bucket[perm], np.arange(257))
        self.ch['things'] = np.stack((edges[:-1], np.diff(edges)), 1)

        # Update chunk pad for new props
        for chunk in self.ch:
            i0, cnt = int(chunk['things'][0]), int(chunk['things'][1])
            if cnt:
                sub = table[i0:i0 + cnt]
                ms = combined_mesh[sub['mesh']]
                reach = (
                    np.linalg.norm(sub['p'] - chunk['c'], axis=1)
                    + (np.linalg.norm(ms['c'], axis=1) + ms['r']) * sub['scale'] / 4096.0
                )
                chunk['pad'] = max(int(chunk['pad']), int(np.ceil(reach.max() - chunk['r'])))

        s[b'THNG'] = table.tobytes()
        s[b'CHNK'] = self.ch.tobytes()

        # Remap THNG references in ROOM, HOLD, CFIT, and finds.json!
        if b'ROOM' in s:
            rm = np.frombuffer(s[b'ROOM'], '<i4').copy().reshape(-1, 21)
            k = rm[:, -1]
            k[k >= 0] = remap[k[k >= 0]]
            s[b'ROOM'] = rm.tobytes()
        if b'HOLD' in s:
            hd = np.frombuffer(s[b'HOLD'], HOLD).copy()
            k = hd['owner']
            act = (k >= PROP) & (k != NONE)
            k[act] = remap[k[act] - PROP] + PROP
            s[b'HOLD'] = hd.tobytes()
        if b'CFIT' in s:
            cf = np.frombuffer(s[b'CFIT'], '<u4').copy()
            cf = remap[cf]
            # Also add newly retired clutter prop indices to CFIT so any BODY they had is ignored
            if self.retired_th_idx:
                ret_mapped = np.array([remap[idx] for idx in sorted(self.retired_th_idx)], '<u4')
                cf = np.unique(np.concatenate((cf, ret_mapped)))
            s[b'CFIT'] = cf.tobytes()

        # 4. Neutralize retired clutter PRSMs (keep PRSM indices invariant!), filter CLMB & STEP, append new STEP
        if self.retired_boxes:
            ret_geoms = np.array([b[0] for b in self.retired_boxes], dtype=object)
            ret_lo = np.array([b[1] for b in self.retired_boxes], np.float64)
            ret_hi = np.array([b[2] for b in self.retired_boxes], np.float64)
            ret_tree = g.STRtree(ret_geoms)

            # Never touch any PRSM referenced by HOLD or CEAV!
            protected_pr = set()
            if b'HOLD' in s:
                hd = np.frombuffer(s[b'HOLD'], HOLD)
                own = hd['owner']
                protected_pr.update(int(x) for x in own[(own < self.cut)])
            if b'CEAV' in s:
                ce = np.frombuffer(s[b'CEAV'], fit_climb.CUT)
                protected_pr.update(int(x) for x in ce['index'])

            pr_neutral = 0
            for i in range(self.cut):
                if i in protected_pr or self.is_building[i] or self.pr_area[i] > 28.0 * M * M:
                    continue
                cen = np.asarray(self.pr_polys[i].centroid.coords[0])
                gr = self.ground_at(cen)
                if float(self.pr[i]['low']) < gr + 2.2 * M:
                    continue
                ids = ret_tree.query(Point(cen), predicate='intersects')
                if len(ids) and np.any((ret_hi[ids] > self.pr[i]['low']) & (ret_lo[ids] < self.pr[i]['high'])):
                    self.pr[i]['low'] = -6000.0
                    self.pr[i]['high'] = -5999.0
                    pr_neutral += 1
            s[b'PRSM'] = self.pr.tobytes()
            self.counts['neutralized_clutter_prsm'] = pr_neutral

            if b'CLMB' in s:
                clmb = np.frombuffer(s[b'CLMB'], fit_climb.SOLID)
                keep_c = np.ones(len(clmb), bool)
                for idx_c, row in enumerate(clmb):
                    if int(row['layer']) != fit_climb.FITTING:
                        continue
                    nc = int(row['n'])
                    if nc < 3:
                        continue
                    cen = row['p'][:nc].mean(0)
                    ids = ret_tree.query(Point(float(cen[0]), float(cen[1])), predicate='intersects')
                    if len(ids) and np.any((ret_hi[ids] > row['low'] - 20) & (ret_lo[ids] < row['high'] + 20)):
                        keep_c[idx_c] = False
                self.counts['removed_clutter_clmb'] = int((~keep_c).sum())
                s[b'CLMB'] = clmb[keep_c].tobytes()

            if b'STEP' in s:
                step = np.frombuffer(s[b'STEP'], fit_climb.FACE)
                keep_s = np.ones(len(step), bool)
                fit_ids = np.flatnonzero(step['layer'] == fit_climb.FITTING)
                if len(fit_ids):
                    c3 = step['p'][fit_ids].mean(1)
                    pts_s = g.points(c3[:, [0, 2]])
                    a_s, b_s = ret_tree.query(pts_s, predicate='intersects')
                    hit = (c3[a_s, 1] >= ret_lo[b_s] - 20.0) & (c3[a_s, 1] <= ret_hi[b_s] + 40.0)
                    keep_s[fit_ids[a_s[hit]]] = False
                self.counts['removed_clutter_step'] = int((~keep_s).sum())
                step_kept = step[keep_s]
            else:
                step_kept = np.empty(0, fit_climb.FACE)
        else:
            step_kept = np.frombuffer(s[b'STEP'], fit_climb.FACE) if b'STEP' in s else np.empty(0, fit_climb.FACE)

        # Append walkable STEP top faces for all new solid roof objects (stacks, skylights, water tanks, parapets)
        if self.new_step_faces and b'STEP' in s:
            add_s = np.empty(len(self.new_step_faces), fit_climb.FACE)
            add_s['p'] = np.array(self.new_step_faces, np.float32)
            add_s['layer'] = fit_climb.FITTING
            s[b'STEP'] = np.concatenate((step_kept, add_s)).tobytes()
            self.counts['added_step_faces'] = len(add_s)
        elif b'STEP' in s:
            s[b'STEP'] = step_kept.tobytes()

        # 5. Final strict climbing collision audit across EVERY new solid box!
        total_hits = Counter()
        for poly2d, lo_y, hi_y, label in self.new_solid_boxes:
            hits = guard.audit_box(poly2d, lo_y, hi_y)
            total_hits.update(hits)
        hit_sum = sum(total_hits.values())
        print(
            f'CLIMBING AUDIT: checked {len(self.new_solid_boxes)} new solid collision boxes against '
            f'{len(guard.holds)} HOLDs, {len(guard.plat_boxes)} PLATs, {len(guard.jump_boxes)} rooftop jumps -> '
            f'TOTAL HITS = {hit_sum} ({dict(total_hits)})',
            flush=True,
        )
        assert hit_sum == 0, f'Climbing collision violation: {dict(total_hits)}'

        # 6. Sanity assertions matching fit_s_objects.py & city_physics.cpp
        assert h[4] - h[3] == len(s[b'BODY']) // bodies.BODY.itemsize, 'BODY count mismatch!'
        assert len(s[b'PNAM'].decode().split('\0')[:-1]) == h[4] - h[3], 'PNAM count mismatch!'

        # 7. Save finds.json & city.trc atomically
        self.new_dir.mkdir(parents=True, exist_ok=True)
        finds = self.old_dir / 'finds.json'
        if finds.exists():
            recs = json.loads(finds.read_text('utf-8-sig'))
            for rec in recs:
                rec['thing'] = int(remap[rec['thing']])
            atomic_write_text(self.new_dir / 'finds.json', json.dumps(recs, indent=2) + '\n')

        tmp_trc = self.new_dir / 'city.trc.tmp'
        addcar.save(str(tmp_trc), h, self.order, s)
        os.replace(tmp_trc, self.new_dir / 'city.trc')
        print(
            f'saved {self.new_dir / "city.trc"} ({(self.new_dir / "city.trc").stat().st_size / (1024 * 1024):.2f} MB), '
            f'+{len(self.new_things)} new things, counts={dict(sorted(self.counts.items()))}',
            flush=True,
        )


def refit(old, new):
    t0 = time.monotonic()
    old_p, new_p = Path(old), Path(new)
    if old_p.resolve() == new_p.resolve():
        raise ValueError('OLD and NEW must be different folders')

    fitter = RoofFitter(old_p, new_p)
    mat_names = fitter.sec[b'MATS'].decode().split('\0')
    if 'roof_marks' in mat_names or any(n.startswith(PREFIX) for n in fitter.names):
        print('fit_s_roofs2 already fitted')
        return

    # 1. Textures (in-place slate/tiles/felt replacement + 1 new layer roof_marks)
    roof_marks_mat = update_city_tex(old_p, new_p, fitter.sec)

    # 2. Facade windows (10cm reveal, glazing bars on all panes, sill shadow) + black iron gutter module
    rebuild_facade_modules(fitter.mesh, fitter.change, fitter.sec)

    # 3. Existing roof prop upgrades (eaves, ridges, verges, dormers, heads, skylights, grey iron tank, moss/patch)
    upgrade_existing_props(fitter.head, fitter.names, fitter.mesh, fitter.change, roof_marks_mat)

    # 4. Build new roof2_* models catalog
    built_models, stack_meta = build_new_catalog(roof_marks_mat)

    # 5. Survey town buildings & roof triangles + initialize strict ClimbingGuard
    fitter.survey_buildings_and_roofs()
    guard = ClimbingGuard(fitter.head, fitter.sec, fitter.th, fitter.names, old_p)

    # 6. Execute world passes
    fitter.clean_old_flat_roofs(guard)
    stack_sites = fitter.fit_chimneys_aerials_dishes(guard, stack_meta)
    fitter.fit_ridges_verges_downpipes(guard)
    fitter.weather_roofs(stack_sites, roof_marks_mat)

    # 7. Finalize, verify ZERO climbing hits, save atomically
    fitter.finalize_and_save(built_models, guard)
    print(f'fit_s_roofs2 completed in {time.monotonic() - t0:.1f}s', flush=True)


if __name__ == '__main__':
    refit(*sys.argv[1:3])
