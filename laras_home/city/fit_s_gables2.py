"""run.py fit_s_gables2 OLD NEW : Strip stamped gable patterns and give every visible blank flank ONE authentic story.

Reads OLD (e.g. data_deep/m9/out or output of ground2), writes only city.trc, city.tex and street.tex into NEW.
Idempotent, finds everything by kind and position (never row number), keeps existing rows and appends at the end.
Budget: city.tex grows by at most +1 layer (2.8 MB); street.tex grows by 0 MB (in-place gable layers 97..100).
"""
from collections import Counter, defaultdict
from math import cos, hypot, pi, sin
import os
from pathlib import Path
from random import Random
import shutil
import struct
import subprocess
import sys

import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter, uniform_filter
from scipy.spatial import cKDTree

M = 434.0
S = 1024.0
TEX_N = 1024
WHITE = 0xffffffff
PLAIN = 65535
PIC_ROOT = Path('build/street')
TEXCONV = os.environ.get('TEXCONV') or os.path.expanduser(r'~\tools\texconv\texconv.exe')

FACADE = np.dtype([
    ('o', '<f4', 3), ('along', '<f4', 2), ('cell', '<f4', 2),
    ('cols', '<u2'), ('rows', '<u2'), ('grid', '<u4'),
    ('mats', 'u1', 4), ('wall', '<u4'), ('trim', '<u4'), ('paint', '<u4'),
    ('frame', '<u4'), ('seed', '<u4'), ('chunk', '<u4'),
])
MESH = np.dtype([
    ('c', '<f4', 3), ('r', '<f4'), ('scale', '<f4'), ('base', '<u4'),
    ('first', '<u4', 3), ('count', '<u4', 3), ('near', '<f4', 3), ('flags', '<u4'),
])
CHNK = np.dtype([
    ('c', '<f4', 3), ('r', '<f4'), ('mesh', '<u4'),
    ('things', '<u4', 2), ('cells', '<u4', 2),
    ('low', '<f4'), ('high', '<f4'), ('pad', '<u4'),
])
THING = np.dtype([
    ('p', '<f4', 3), ('yaw', '<u2'), ('scale', '<u2'), ('mesh', '<u2'),
    ('flags', '<u2'), ('tint', '<u4'), ('seed', '<u4'), ('far', '<f4'),
])
VERTEX = np.dtype([('p', '<i2', 3), ('m', '<u2'), ('n', 'i1', 3), ('ao', 'u1'), ('uv', '<u2', 2)])
PRISM = np.dtype([('first', '<u4'), ('count', '<u4'), ('low', '<f4'), ('high', '<f4')])
HOLD = np.dtype([
    ('a', '<f4', 3), ('b', '<f4', 3), ('n', '<f4', 2), ('kind', '<u2'),
    ('flags', '<u2'), ('room', '<f4'), ('owner', '<u4'), ('pad', '<u4'),
])
PLAT = np.dtype([
    ('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'),
    ('surface', '<u4'), ('pad', '<u4', 3),
])
LADR = np.dtype([('x', '<f4'), ('z', '<f4'), ('yaw', '<f4'), ('low', '<f4'), ('high', '<f4')])


def rgb(r, g, b):
    return int(r) | (int(g) << 8) | (int(b) << 16) | (255 << 24)


def tint565(c):
    r, g, b = int(c) & 255, (int(c) >> 8) & 255, (int(c) >> 16) & 255
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)


def mix32(x):
    x = int(x) & 0xffffffff
    x ^= x >> 16
    x = (x * 0x7feb352d) & 0xffffffff
    x ^= x >> 15
    x = (x * 0x846ca68b) & 0xffffffff
    return (x ^ (x >> 16)) & 0xffffffff


def load_trc(path):
    raw = Path(path).read_bytes()
    if raw[:8] != b'TRCITY01':
        raise SystemExit('not a TRCITY01 file')
    head = list(struct.unpack_from('<6I', raw, 8))
    order, sec = [], {}
    for i in range(head[0]):
        tag, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32 + 24 * i)
        order.append((tag, stride))
        sec[tag] = raw[at:at + size]
    return head, order, sec


def save_trc(path, head, order, sec):
    head = list(head)
    head[0] = len(order)
    pos, table, body = 32 + 24 * len(order), b'', []
    for tag, stride in order:
        pos = (pos + 15) & ~15
        table += struct.pack('<4sIQQ', tag, stride, pos, len(sec[tag]))
        body.append((pos, sec[tag]))
        pos += len(sec[tag])
    dst = Path(path)
    tmp = dst.with_suffix(dst.suffix + '.new')
    with tmp.open('wb') as f:
        f.write(struct.pack('<8s6I', b'TRCITY01', *head) + table)
        for p, data in body:
            f.write(b'\0' * (p - f.tell()))
            f.write(data)
    os.replace(tmp, dst)


def ground_fn(sec):
    hill = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, 1025)
    road = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048)

    def height(p):
        p = np.atleast_2d(np.asarray(p, float))
        x, z = np.clip(p / 512.0, 0.0, 1023.999).T
        i, j = x.astype(int), z.astype(int)
        a, b = x - i, z - j
        return ((1 - a) * hill[i, j] + a * hill[i + 1, j]) * (1 - b) + \
               ((1 - a) * hill[i, j + 1] + a * hill[i + 1, j + 1]) * b - \
               6.0 * (road[(x * 2).astype(int), (z * 2).astype(int)] & 8)
    return height


# ---------------------------------------------------------------------------
# Image keying, bleed, normal/shape generation, and BC7 encoding
# ---------------------------------------------------------------------------

def bleed(c, alpha):
    """Fill transparent/fringe colour from nearest solid pixel before mip generation."""
    bad = alpha <= 0.88
    if bad.all():
        bad = alpha < 0.9 * max(float(alpha.max()), 1e-4)
    if bad.any():
        ij = distance_transform_edt(bad, return_distances=False, return_indices=True)
        c = c[tuple(ij)]
    return c, alpha


def key_magenta(im, soft=0.44):
    """Turn #FF00FF magenta into clean alpha, remove pink edge spill, and bleed colour outward."""
    a = np.asarray(im.convert('RGB'), np.float32) / 255.0
    over = np.minimum(a[..., 0], a[..., 2]) - a[..., 1]
    alpha = 1.0 - np.clip((over - 0.10) / soft, 0.0, 1.0)
    c = a.copy()
    spill = np.maximum(over, 0.0)
    c[..., 0] -= spill
    c[..., 2] -= spill
    fringe = (alpha > 0.01) & (alpha < 0.96) & (over > 0.015)
    if fringe.any():
        g_val = c[fringe, 1:2]
        c[fringe] = np.clip(c[fringe] * 0.45 + g_val * 0.55, 0.0, 1.0)
    c = np.clip(c, 0.0, 1.0)
    return bleed(c, alpha)


def load_cutout(path, quad=None):
    """Load either magenta-keyed (pic_gables) or RGBA alpha-channel (cx_gables) cutout."""
    im = Image.open(path)
    if quad is not None:
        w, h = im.size
        qw, qh = w // 2, h // 2
        qx, qy = quad
        im = im.crop((qx * qw, qy * qh, (qx + 1) * qw, (qy + 1) * qh))
    arr = np.asarray(im.convert('RGBA'), np.float32) / 255.0
    if arr[..., 3].min() < 0.95:
        c, alpha = bleed(arr[..., :3], arr[..., 3])
    else:
        c, alpha = key_magenta(im)
    return c, alpha


def crop_tight(c, alpha, pad=4, bottom_flush=False):
    ys = np.flatnonzero(alpha.max(axis=1) > 0.12)
    xs = np.flatnonzero(alpha.max(axis=0) > 0.12)
    if not len(ys) or not len(xs):
        return c, alpha
    y0 = max(0, int(ys[0]) - pad)
    y1 = int(ys[-1]) + 1 if bottom_flush else min(c.shape[0], int(ys[-1]) + 1 + pad)
    x0 = max(0, int(xs[0]) - pad)
    x1 = min(c.shape[1], int(xs[-1]) + 1 + pad)
    return c[y0:y1, x0:x1], alpha[y0:y1, x0:x1]


def resize_straight(c, alpha, w, h):
    """Resize colour (already bled!) and alpha separately so no premultiplied edge fringe creeps in."""
    im_c = Image.fromarray((np.clip(c, 0.0, 1.0) * 255.0 + 0.5).astype('u1'), 'RGB').resize((w, h), Image.LANCZOS)
    im_a = Image.fromarray((np.clip(alpha, 0.0, 1.0) * 255.0 + 0.5).astype('u1'), 'L').resize((w, h), Image.LANCZOS)
    cc = np.asarray(im_c, np.float32) / 255.0
    aa = np.asarray(im_a, np.float32) / 255.0
    cc, aa = bleed(cc, aa)
    return cc, aa


def bumps(high, strength, rough, ao=None):
    dx = (np.roll(high, -1, 1) - np.roll(high, 1, 1)) * strength
    dy = (np.roll(high, -1, 0) - np.roll(high, 1, 0)) * strength
    l = np.sqrt(dx * dx + dy * dy + 1.0)
    ao_ch = np.clip(0.45 + 0.75 * high, 0.0, 1.0) if ao is None else ao
    return np.dstack([0.5 - dx / l * 0.5, 0.5 - dy / l * 0.5,
                      np.full(high.shape, rough, np.float32), ao_ch]).astype(np.float32)


def close_tile(a):
    for x in (a, a.swapaxes(0, 1)):
        step = (x[-1] - x[0]) * 0.5
        for i in range(6):
            w = (1.0 - i / 6.0) ** 2
            x[i] += step * w
            x[-1 - i] -= step * w


def make_wall_material(path, albedo, contrast, saturation, rough, bump=1.45, flip=1, grain=55, equalize_rows=False):
    """Prepare a 1024x1024 seamless wall material (colour + normal/rough/height shape)."""
    with Image.open(path) as im:
        a = np.asarray(im.convert('RGB').resize((TEX_N, TEX_N), Image.LANCZOS), np.float32) / 255.0
    if equalize_rows:
        # Remove subtle horizontal brightness bands without touching individual brick tones.
        row_m = uniform_filter(a.mean((1, 2)), 48, mode='wrap')
        broad_r = uniform_filter(row_m, 220, mode='wrap')
        a = a * np.clip(broad_r / np.maximum(0.05, row_m), 0.88, 1.14)[:, None, None]
    y = a.mean(2)
    broad = uniform_filter(uniform_filter(y, TEX_N // 5, mode='wrap'), TEX_N // 6, mode='wrap')
    a = a * (np.clip(broad.mean() / np.maximum(0.05, broad), 0.72, 1.35)[..., None] ** 0.8)
    a = np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)
    weights = np.array([0.213, 0.715, 0.072], np.float32)
    grey = (a @ weights)[..., None]
    c = grey + (a - grey) * saturation
    c = (c - c.mean((0, 1))) * (contrast / max(0.001, float(grey.std())))
    target = np.array(albedo, np.float32)
    c = np.clip(c + target, 0.003, 0.98)
    c = np.clip(c + (target - c.mean((0, 1), dtype=np.float64)).astype(np.float32), 0.003, 0.98)
    srgb = np.clip(1.055 * (c ** (1.0 / 2.4)) - 0.055, 0.0, 1.0)
    close_tile(srgb)
    g2 = srgb @ np.array([0.3, 0.55, 0.15], np.float32)
    fine = gaussian_filter(g2, 1.0, mode='wrap') - uniform_filter(g2, grain, mode='wrap')
    high = np.clip(0.76 + flip * fine / (5.0 * max(float(fine.std()), 1e-3)), 0.0, 1.0)
    top, low = rough
    shape = bumps(high, bump, 0.8, 0.5 + 0.5 * high)
    shape[..., 2] = low + (top - low) * high
    close_tile(shape)
    col_im = Image.fromarray((np.clip(np.dstack([srgb, np.ones((TEX_N, TEX_N), np.float32)]), 0, 1) * 255 + 0.5).astype('u1'), 'RGBA')
    shp_im = Image.fromarray((np.clip(shape, 0, 1) * 255 + 0.5).astype('u1'), 'RGBA')
    return col_im, shp_im


def extract_ghost_paint(path):
    """Extract faded painted lettering from ghost_1..10 so real brick courses or lime render show cleanly through."""
    c, alpha = key_magenta(Image.open(path))
    c, alpha = crop_tight(c, alpha, pad=6)
    h, w = alpha.shape
    yy, xx = np.mgrid[0:h, 0:w]
    yn, xn = (yy + 0.5) / h, (xx + 0.5) / w
    border = (alpha > 0.85) & ((yn < 0.14) | (yn > 0.86) | (xn < 0.10) | (xn > 0.90))
    if border.sum() < 100:
        border = alpha > 0.85
    brick_rgb = np.median(c[border], axis=0)
    brick_lum = float(brick_rgb @ np.array([0.25, 0.55, 0.20]))
    lum = c @ np.array([0.25, 0.55, 0.20])

    bright_diff = np.clip((lum - brick_lum - 0.068) / 0.20, 0.0, 1.0)
    rb_brick = brick_rgb[2] - brick_rgb[0]
    gb_brick = brick_rgb[1] - brick_rgb[0]
    cool_diff = np.clip(((c[..., 2] - c[..., 0]) - rb_brick - 0.068) / 0.21, 0.0, 1.0)
    green_diff = np.clip(((c[..., 1] - c[..., 0]) - gb_brick - 0.058) / 0.19, 0.0, 1.0)
    warm_diff = np.clip((0.5 * (c[..., 0] + c[..., 1]) - 0.5 * (brick_rgb[0] + brick_rgb[1]) - 0.088) / 0.22, 0.0, 1.0)
    light_paint = np.maximum.reduce([bright_diff, cool_diff, green_diff, warm_diff])
    # Keep dark drop-shadow lettering tightly adjacent to bright/coloured painted strokes (never background mortar!)
    near_letter = np.clip(gaussian_filter((light_paint > 0.16).astype(np.float32), 7.0) * 3.6, 0.0, 1.0)
    dark_diff = np.clip((brick_lum - lum - 0.125) / 0.19, 0.0, 1.0) * near_letter * 0.78

    paint = np.maximum(light_paint, dark_diff)
    paint = np.clip((paint - 0.05) / 0.95, 0.0, 1.0)
    edge_fade = np.clip((np.minimum(xn, 1.0 - xn) - 0.025) / 0.09, 0.0, 1.0) * \
                np.clip((np.minimum(yn, 1.0 - yn) - 0.025) / 0.10, 0.0, 1.0)
    a_out = alpha * edge_fade * np.clip(0.95 * (paint ** 0.84), 0.0, 0.94)
    c_bleed, _ = bleed(c, np.where(paint > 0.20, 1.0, 0.0).astype(np.float32))
    c_out = np.where((paint > 0.20)[..., None], c, c_bleed)
    return c_out, a_out


def encode_bc7(images, srgb, workdir):
    """Encode list of PIL RGBA images to BC7 mip chains using texconv in workdir."""
    workdir = Path(workdir)
    workdir.mkdir(parents=True, exist_ok=True)
    paths = []
    for i, im in enumerate(images):
        p = workdir / f'enc_{i}.png'
        im.save(p)
        paths.append(str(p))
    fmt = 'BC7_UNORM_SRGB' if srgb else 'BC7_UNORM'
    cmd = [str(TEXCONV), '-nologo', '-y', '-f', fmt, '-m', '0', '-dx10', '-o', str(workdir), '-sepalpha']
    if srgb:
        cmd.append('-srgb')
    subprocess.run(cmd + paths, check=True, capture_output=True)
    out = []
    for i, im in enumerate(images):
        raw = (workdir / f'enc_{i}.dds').read_bytes()
        if raw[84:88] != b'DX10':
            raise ValueError('unexpected DDS header from texconv')
        at, w, h, mips = 148, im.width, im.height, []
        while True:
            n = max(1, (w + 3) // 4) * max(1, (h + 3) // 4) * 16
            mips.append(raw[at:at + n])
            at += n
            if w == 1 and h == 1:
                break
            w, h = max(1, w // 2), max(1, h // 2)
        out.append(mips)
    return out


# ---------------------------------------------------------------------------
# Gable Atlas packing (4 sheets: street_marks_2/3/4 in-place + gables_marks +1)
# ---------------------------------------------------------------------------

def make_atlas_sheet(items):
    """Pack items [(name, path, quad, (x, y, w, h), real_size_m, rough, relief, bottom_flush)] into 1024x1024 colour+shape.
    Returns (colour_im, shape_im, uv_map) where uv_map[name] = ((u0, v0, u1, v1), (rw, rh))."""
    col_canvas = Image.new('RGBA', (TEX_N, TEX_N), (0, 0, 0, 0))
    shp_canvas = Image.new('RGBA', (TEX_N, TEX_N), (128, 128, 215, 255))
    uv_map = {}
    G = 8
    for name, path, quad, (cx, cy, cw, ch), real_sz, rough_v, relief_s, bflush in items:
        c, a = load_cutout(path, quad=quad)
        c, a = crop_tight(c, a, pad=3, bottom_flush=bflush)
        iw, ih = cw - 2 * G, ch - 2 * G
        # Preserve aspect ratio inside inner box if needed, or fill tight crop cleanly
        src_h, src_w = a.shape
        scale = min(iw / src_w, ih / src_h)
        pw = max(16, min(iw, int(round(src_w * scale))))
        ph = max(16, min(ih, int(round(src_h * scale))))
        cc, aa = resize_straight(c, a, pw, ph)
        # Subtle darkening so photographs match linear outdoor lighting without glowing
        cc_lit = np.clip(cc * 0.90, 0.0, 1.0)
        grey = cc_lit.mean(2)
        high = np.clip(0.76 + (grey - gaussian_filter(grey, 2.5)) * 1.45, 0.18, 1.0)
        shp = bumps(high, relief_s, rough_v, 0.68 + 0.32 * high)
        # Pad with 8 px edge bleed for colour & shape; zero alpha in outer gutter
        ox = cx + (cw - pw) // 2
        oy = cy + (ch - ph) // 2
        pad_c = np.pad(np.dstack([cc_lit, aa]), ((G, G), (G, G), (0, 0)), mode='edge')
        pad_c[:G, :, 3] = pad_c[-G:, :, 3] = pad_c[:, :G, 3] = pad_c[:, -G:, 3] = 0.0
        pad_s = np.pad(shp, ((G, G), (G, G), (0, 0)), mode='edge')
        col_canvas.paste(Image.fromarray((np.clip(pad_c, 0, 1) * 255 + 0.5).astype('u1'), 'RGBA'), (ox - G, oy - G))
        shp_canvas.paste(Image.fromarray((np.clip(pad_s, 0, 1) * 255 + 0.5).astype('u1'), 'RGBA'), (ox - G, oy - G))
        # Exact pixel bounds inside atlas (half-texel inset)
        u0, u1 = (ox + 0.5) / TEX_N, (ox + pw - 0.5) / TEX_N
        v0, v1 = (oy + 0.5) / TEX_N, (oy + ph - 0.5) / TEX_N
        # Adjust real size to match actual cropped aspect ratio cleanly
        if isinstance(real_sz, tuple):
            rw, rh = real_sz
        else:
            # real_sz is height in metres -> derive width from true aspect
            rh = float(real_sz)
            rw = rh * (pw / ph)
        uv_map[name] = ((u0, v0, u1, v1), (rw, rh))
    return col_canvas, shp_canvas, uv_map


def build_textures(old, new, sec, mt, names):
    """Update city.tex (in-place wall materials + street_marks_2/3/4 + 1 new layer gables_marks)
    and street.tex (in-place layers 97..100 for alarm/ivy/ghost_1..10, 0 MB growth)."""
    mat_id = {n: i for i, n in enumerate(names)}
    pic_g = PIC_ROOT / 'job_s_pic_gables/art'
    cx_g = PIC_ROOT / 'job_s_cx_gables/art'
    pic_w = PIC_ROOT / 'job_s_pic_walls/art'

    sheet_2_items = [
        ('mural_1', pic_g / 'mural_1.png', None, (0, 0, 512, 512), 2.85, 0.86, 0.95, False),
        ('mural_2', pic_g / 'mural_2.png', None, (512, 0, 512, 512), 2.75, 0.88, 1.05, False),
        ('mural_3', pic_g / 'mural_3.png', None, (0, 512, 512, 512), 2.30, 0.85, 0.95, False),
        ('wall_scar', pic_g / 'wall_scar.png', None, (512, 512, 512, 512), 6.50, 0.90, 1.15, True),
    ]
    sheet_3_items = [
        ('window_bricked_1', pic_g / 'window_bricked_1.png', None, (0, 0, 341, 512), 2.15, 0.88, 1.35, False),
        ('window_bricked_2', pic_g / 'window_bricked_2.png', None, (341, 0, 341, 512), 2.25, 0.88, 1.35, False),
        ('window_bath', pic_g / 'window_bath.png', None, (682, 0, 342, 512), 1.42, 0.62, 1.10, False),
        ('window_stair', pic_g / 'window_stair.png', None, (0, 512, 290, 512), 2.35, 0.55, 1.10, False),
        ('pipes_soil', pic_g / 'pipes_soil.png', None, (290, 512, 210, 512), 4.60, 0.68, 1.25, True),
        ('pipes_down', pic_g / 'pipes_down.png', None, (500, 512, 180, 512), 3.80, 0.68, 1.25, True),
        ('render_patch', pic_g / 'render_patch.png', None, (680, 512, 344, 256), 1.88, 0.90, 1.15, False),
        ('flyposts', pic_g / 'flyposts.png', None, (680, 768, 344, 256), 0.72, 0.86, 0.55, False),
    ]
    sheet_4_items = [
        ('soot_top_brick', pic_g / 'soot_top.png', None, (0, 0, 1024, 340), 1.05, 0.92, 1.10, False),
        ('damp_foot_brick', pic_g / 'damp_foot.png', None, (0, 340, 1024, 340), 0.82, 0.92, 1.10, True),
        ('graffiti_brick', pic_g / 'graffiti_small.png', None, (0, 680, 512, 344), 0.92, 0.90, 1.00, False),
        ('graffiti_chalk', cx_g / 'graffiti_small.png', None, (512, 680, 512, 344), 0.75, 0.90, 0.35, False),
    ]
    sheet_5_items = [
        ('tie_x1', pic_g / 'tie_plates.png', (0, 0), (0, 0, 256, 256), 0.44, 0.64, 1.45, False),
        ('tie_s1', pic_g / 'tie_plates.png', (1, 0), (256, 0, 256, 256), 0.46, 0.64, 1.45, False),
        ('tie_s2', pic_g / 'tie_plates.png', (0, 1), (512, 0, 256, 256), 0.46, 0.64, 1.45, False),
        ('tie_x2', pic_g / 'tie_plates.png', (1, 1), (768, 0, 256, 256), 0.44, 0.64, 1.45, False),
        ('vent_terra', pic_g / 'vents_bricks.png', (0, 0), (0, 256, 256, 256), 0.16, 0.86, 1.35, False),
        ('vent_iron', pic_g / 'vents_bricks.png', (1, 0), (256, 256, 256, 256), 0.16, 0.68, 1.45, False),
        ('vent_flue', pic_g / 'vents_bricks.png', (0, 1), (512, 256, 256, 256), 0.30, 0.58, 1.35, False),
        ('bib_tap', pic_g / 'vents_bricks.png', (1, 1), (768, 256, 256, 256), 0.24, 0.52, 1.35, False),
        ('cables', pic_g / 'cables.png', None, (0, 512, 256, 256), 0.90, 0.74, 1.15, False),
        ('dish', pic_g / 'dish.png', None, (256, 512, 256, 256), 0.85, 0.56, 1.15, False),
        ('alarm_box', pic_g / 'alarm_box.png', None, (512, 512, 256, 256), 0.40, 0.52, 1.25, False),
        ('flyposts_b', cx_g / 'flyposts.png', None, (768, 512, 256, 256), 0.72, 0.86, 0.55, False),
        ('window_bath_cx', cx_g / 'window_bath.png', None, (0, 768, 256, 256), 1.32, 0.62, 1.10, False),
        ('window_stair_cx', cx_g / 'window_stair.png', None, (256, 768, 256, 256), 2.30, 0.58, 1.10, False),
        ('alarm_box_cx', cx_g / 'alarm_box.png', None, (512, 768, 256, 256), 0.38, 0.52, 1.25, False),
        ('dish_cx', cx_g / 'dish.png', None, (768, 768, 256, 256), 0.85, 0.56, 1.15, False),
    ]

    # Build the 4 atlas sheets and collect UV lookup {feature_name: (mat_name, uv_box, real_size_m)}
    atlas_col, atlas_shp, atlas_uv = {}, {}, {}
    for mname, items in [
        ('street_marks_2', sheet_2_items),
        ('street_marks_3', sheet_3_items),
        ('street_marks_4', sheet_4_items),
        ('gables_marks', sheet_5_items),
    ]:
        c_im, s_im, uvm = make_atlas_sheet(items)
        atlas_col[mname] = c_im
        atlas_shp[mname] = s_im
        for k, (uv_box, rsz) in uvm.items():
            atlas_uv[k] = (mname, uv_box, rsz)

    # Upgrade base wall materials in-place from job_s_pic_walls/art (0 extra layers!)
    wall_specs = [
        # (mat_name, file, size_m, height_m, albedo, contrast, sat, rough, bump, flip, eq_rows)
        ('stucco', pic_w / 'render_cream_a.png', 3.2, None, [0.578, 0.548, 0.495], 0.062, 0.52, (0.84, 0.96), 0.98, 1, False),
        ('brick_stock', pic_w / 'brick_stock_a.png', 2.70, 2.40, [0.301, 0.226, 0.153], 0.065, 0.85, (0.73, 0.95), 1.45, 1, False),
        ('brick_red', pic_w / 'brick_red_a.png', 2.925, 2.40, [0.303, 0.157, 0.111], 0.065, 0.85, (0.73, 0.95), 1.45, -1, True),
        ('brick_brown', pic_w / 'brick_brown_a.png', 2.925, 3.00, [0.212, 0.130, 0.092], 0.065, 0.85, (0.73, 0.95), 1.45, -1, False),
    ]
    wall_col, wall_shp = {}, {}
    for mname, path, sz_m, ht_m, alb, con, sat, rgh, bmp, flp, eqr in wall_specs:
        if mname in mat_id and path.exists():
            c_im, s_im = make_wall_material(path, alb, con, sat, rgh, bmp, flp, 55, eqr)
            wall_col[mname], wall_shp[mname] = c_im, s_im
            row = mt[mat_id[mname]]
            row[1] = 1.0 / (sz_m * M)
            if ht_m is not None:
                row[2] = -sz_m / ht_m

    # Update city.tex
    raw_ct = (old / 'city.tex').read_bytes()
    ch = list(struct.unpack_from('<8I', raw_ct))
    assert ch[0] == 0x58455454 and ch[1] == TEX_N, 'unexpected city.tex header'
    old_n, mips = ch[2], ch[3]

    # Decide layer index for gables_marks (+1 layer if new, else reuse existing)
    if 'gables_marks' in mat_id:
        gm_layer = int(round(mt[mat_id['gables_marks'], 0]))
        append_layer = False
    else:
        gm_layer = old_n
        append_layer = True
        names.append('gables_marks')
        mat_id['gables_marks'] = len(mt)
        mt = np.vstack([mt, np.array([[gm_layer, 1.0, 1.0, 0.0, 1.0, 1.0, 1.0, 32769.0]], '<f4')])

    # Map layer_index -> (colour_im, shape_im) to replace/append
    layer_updates = {}
    for mname in wall_col:
        layer_updates[int(round(mt[mat_id[mname], 0]))] = (wall_col[mname], wall_shp[mname])
    for mname in ('street_marks_2', 'street_marks_3', 'street_marks_4', 'gables_marks'):
        layer_updates[int(round(mt[mat_id[mname], 0]))] = (atlas_col[mname], atlas_shp[mname])

    workdir = new / '_gables_tex_tmp'
    if workdir.exists():
        shutil.rmtree(workdir)
    try:
        upd_keys = sorted(layer_updates)
        enc_c = dict(zip(upd_keys, encode_bc7([layer_updates[k][0] for k in upd_keys], True, workdir / 'c')))
        enc_s = dict(zip(upd_keys, encode_bc7([layer_updates[k][1] for k in upd_keys], False, workdir / 's')))

        new_n = old_n + (1 if append_layer else 0)
        assert new_n - old_n <= 1, 'city.tex budget exceeded'
        out_parts, at = [], 32
        for enc_map in (enc_c, enc_s):
            for m in range(mips):
                size = max(1, ((ch[1] >> m) + 3) // 4) ** 2 * 16
                for layer_i in range(old_n):
                    if layer_i in enc_map:
                        out_parts.append(enc_map[layer_i][m])
                    else:
                        out_parts.append(raw_ct[at + layer_i * size:at + (layer_i + 1) * size])
                if append_layer:
                    out_parts.append(enc_map[gm_layer][m])
                at += old_n * size
        ch[2] = new_n
        ct_payload = struct.pack('<8I', *ch) + b''.join(out_parts) + raw_ct[at:]
        assert len(ct_payload) - len(raw_ct) <= 3_200_000, f'city.tex grew too much: {len(ct_payload) - len(raw_ct)}'
        new.mkdir(parents=True, exist_ok=True)
        tmp_ct = (new / 'city.tex').with_suffix('.tex.new')
        tmp_ct.write_bytes(ct_payload)
        os.replace(tmp_ct, new / 'city.tex')

        # Now update street.tex layers 97..100 in-place (0 MB growth!)
        raw_st = bytearray((old / 'street.tex').read_bytes())
        sh = list(struct.unpack_from('<8I', raw_st))
        assert sh[0] == 0x54525453 and sh[1] == TEX_N and sh[2] == 124 and sh[4] == 11, 'unexpected street.tex'

        def make_quad_tile(c, a, bottom_flush=False):
            c, a = crop_tight(c, a, pad=4, bottom_flush=bottom_flush)
            # Fit into 496x496 preserving aspect ratio (bottom-aligned for ivy, centered for ghost/alarm)
            sh_i, sw_i = a.shape
            sc = min(496.0 / sw_i, 496.0 / sh_i)
            pw, ph = max(16, min(496, int(round(sw_i * sc)))), max(16, min(496, int(round(sh_i * sc))))
            cc, aa = resize_straight(c, a, pw, ph)
            canvas_c = np.zeros((496, 496, 3), np.float32)
            canvas_a = np.zeros((496, 496), np.float32)
            ox = (496 - pw) // 2
            oy = (496 - ph) if bottom_flush else (496 - ph) // 2
            canvas_c[oy:oy + ph, ox:ox + pw] = cc
            canvas_a[oy:oy + ph, ox:ox + pw] = aa
            canvas_c, canvas_a = bleed(canvas_c, canvas_a)
            pad_c = np.pad(np.dstack([canvas_c, canvas_a]), ((8, 8), (8, 8), (0, 0)), mode='edge')
            pad_c[:8, :, 3] = pad_c[-8:, :, 3] = pad_c[:, :8, 3] = pad_c[:, -8:, 3] = 0.0
            return Image.fromarray((np.clip(pad_c, 0, 1) * 255 + 0.5).astype('u1'), 'RGBA')

        st_pages = {}
        # Layer 97: alarm_box, ivy_1, ivy_2, ivy_bare (all from pic_gables, clean magenta key + bleed!)
        p97 = Image.new('RGBA', (TEX_N, TEX_N), (0, 0, 0, 0))
        for qi, (fn, bflush) in enumerate([('alarm_box.png', False), ('ivy_1.png', True), ('ivy_2.png', True), ('ivy_bare.png', True)]):
            c, a = key_magenta(Image.open(pic_g / fn))
            if qi > 0:
                c = np.clip(c * 0.88, 0.0, 1.0)
            if fn == 'ivy_2.png':
                # ivy_2 touches the top edge of its photo; taper top 22% into organic climbing vine tendrils!
                ih, iw = a.shape
                yy, xx = np.mgrid[0:ih, 0:iw]
                yn = yy / float(ih)
                xn = xx / float(iw)
                # Multi-frequency ragged silhouette rising higher on the left corner and breaking into tendrils
                edge = 0.04 + 0.16 * (xn ** 0.9) + 0.055 * np.sin(xn * 29.0) + 0.032 * np.sin(xn * 71.0 + 1.4) + 0.020 * np.cos(xn * 137.0)
                leaf_var = (c.mean(2) - 0.25) * 0.06
                top_mask = np.clip((yn - (edge + leaf_var)) / 0.045, 0.0, 1.0)
                a = a * top_mask
            tile = make_quad_tile(c, a, bottom_flush=bflush)
            p97.paste(tile, (512 * (qi % 2), 512 * (qi // 2)))
        st_pages[97] = p97

        # Layers 98..100: ghost_1..ghost_10 (cells id=4..13 -> layers 98..100)
        for li in (98, 99, 100):
            st_pages[li] = Image.new('RGBA', (TEX_N, TEX_N), (0, 0, 0, 0))
        for gi in range(10):
            c, a = extract_ghost_paint(pic_g / f'ghost_{gi + 1}.png')
            tile = make_quad_tile(c, a, bottom_flush=False)
            cell_id = gi + 4
            st_pages[97 + cell_id // 4].paste(tile, (512 * (cell_id % 2), 512 * ((cell_id // 2) % 2)))

        st_keys = sorted(st_pages)
        enc_st = dict(zip(st_keys, encode_bc7([st_pages[k] for k in st_keys], True, workdir / 'st')))
        at = 32
        for m in range(11):
            size = len(enc_st[97][m])
            for k in st_keys:
                raw_st[at + k * size:at + (k + 1) * size] = enc_st[k][m]
            at += 124 * size
        tmp_st = (new / 'street.tex').with_suffix('.tex.new')
        tmp_st.write_bytes(raw_st)
        os.replace(tmp_st, new / 'street.tex')
    finally:
        if workdir.exists():
            shutil.rmtree(workdir, ignore_errors=True)

    print(f'city.tex: {old_n}->{new_n} layers, {(new / "city.tex").stat().st_size / 1e6:.2f} MB (+{(len(ct_payload) - len(raw_ct)) / 1e6:.2f} MB)', flush=True)
    print(f'street.tex: 124 layers, {(new / "street.tex").stat().st_size / 1e6:.2f} MB (+0.00 MB)', flush=True)
    return mt, names, mat_id, atlas_uv


# ---------------------------------------------------------------------------
# 3D Wall Geometry Builder (real 3D chimneys + pots, plinths, pipes, decals)
# ---------------------------------------------------------------------------

class WallBuilder:
    """Adds solid 3D geometry and normal-mapped atlas quads to chunk static meshes.
    Local axes: +x along facade (d), +y up, +z outward from wall (n)."""
    def __init__(self, bank, origin_xyz, along_xz, mat_id):
        self.o = np.asarray(origin_xyz, float)
        dx, dz = float(along_xz[0]), float(along_xz[1])
        # n = (dz, -dx)
        self.R = np.array([[dx, 0.0, dz], [0.0, 1.0, 0.0], [dz, 0.0, -dx]], float)
        self.bank = bank
        self.mat_id = mat_id

    def _world(self, pts):
        return np.asarray(pts, float) @ self.R + self.o

    def _chunk(self, wpts):
        mid = wpts.mean(0)
        cx = int(np.clip(mid[0] // 32768.0, 0, 15))
        cz = int(np.clip(mid[2] // 32768.0, 0, 15))
        return cx * 16 + cz

    def quad(self, pts, mat_name, tint=WHITE, ao=1.0, uv=None, normal_hint=None):
        """Add a 4-vertex quad. Winding is checked against outward normal automatically."""
        wpts = self._world(pts)
        # Compute geometric normal in Kingsmere CW convention: front normal = -cross(p1-p0, p3-p0)
        n_vec = -np.cross(wpts[1] - wpts[0], wpts[3] - wpts[0])
        nl = float(np.linalg.norm(n_vec))
        if nl < 1e-3:
            return
        n_vec = n_vec / nl
        if normal_hint is not None:
            nh = np.asarray(normal_hint, float) @ self.R
            if float(n_vec @ nh) < 0.0:
                wpts = wpts[::-1]
                if uv is not None:
                    uv = uv[::-1]
                n_vec = -n_vec
        ci = self._chunk(wpts)
        self.bank[ci].append((wpts, n_vec, self.mat_id[mat_name], tint565(tint), round(255 * ao), uv))

    def panel(self, x0, y0, x1, y1, z, mat_name, tint=WHITE, ao=1.0):
        self.quad([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], mat_name, tint, ao, normal_hint=(0, 0, 1))

    def block(self, x0, y0, x1, y1, z1, mat_name, tint=WHITE, z0=-6.0, ao=1.0, skip_bottom=False):
        self.quad([(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], mat_name, tint, ao, normal_hint=(0, 0, 1))
        self.quad([(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)], mat_name, tint, ao * 0.80, normal_hint=(-1, 0, 0))
        self.quad([(x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)], mat_name, tint, ao * 0.80, normal_hint=(1, 0, 0))
        self.quad([(x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0)], mat_name, tint, ao * 0.96, normal_hint=(0, 1, 0))
        if not skip_bottom:
            self.quad([(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], mat_name, tint, ao * 0.56, normal_hint=(0, -1, 0))

    def slope_shoulder(self, x0_bot, x1_bot, x0_top, x1_top, y0, y1, z_bot, z_top, mat_name, tint=WHITE, z0=-6.0, ao=0.92):
        """Sloped stone weathering shoulder stepping a chimney breast inward."""
        # Front sloped face
        self.quad([(x0_bot, y0, z_bot), (x1_bot, y0, z_bot), (x1_top, y1, z_top), (x0_top, y1, z_top)],
                  mat_name, tint, ao, normal_hint=(0, 0.4, 0.9))
        # Left sloped cheek
        self.quad([(x0_bot, y0, z0), (x0_bot, y0, z_bot), (x0_top, y1, z_top), (x0_top, y1, z0)],
                  mat_name, tint, ao * 0.82, normal_hint=(-0.9, 0.3, 0))
        # Right sloped cheek
        self.quad([(x1_bot, y0, z_bot), (x1_bot, y0, z0), (x1_top, y1, z0), (x1_top, y1, z_top)],
                  mat_name, tint, ao * 0.82, normal_hint=(0.9, 0.3, 0))

    def cylinder_pot(self, cx, y0, cz, r_bot, r_top, height, mat_name, tint, sides=6):
        """Real 3D tapered terracotta chimney pot with rolled rim and dark interior."""
        ring_b = [(cx + r_bot * cos(2 * pi * k / sides), y0, cz + r_bot * sin(2 * pi * k / sides)) for k in range(sides)]
        ring_t = [(cx + r_top * cos(2 * pi * k / sides), y0 + height, cz + r_top * sin(2 * pi * k / sides)) for k in range(sides)]
        # Rolled rim collar at top
        r_lip = r_top * 1.18
        y_lip0, y_lip1 = y0 + height * 0.84, y0 + height * 0.96
        ring_l0 = [(cx + r_lip * cos(2 * pi * k / sides), y_lip0, cz + r_lip * sin(2 * pi * k / sides)) for k in range(sides)]
        ring_l1 = [(cx + r_lip * cos(2 * pi * k / sides), y_lip1, cz + r_lip * sin(2 * pi * k / sides)) for k in range(sides)]
        for k in range(sides):
            kn = (k + 1) % sides
            ang = 2 * pi * (k + 0.5) / sides
            nh = (cos(ang), 0.0, sin(ang))
            self.quad([ring_b[k], ring_b[kn], ring_t[kn], ring_t[k]], mat_name, tint, 0.92, normal_hint=nh)
            self.quad([ring_l0[k], ring_l0[kn], ring_l1[kn], ring_l1[k]], mat_name, tint, 0.84, normal_hint=nh)
        # Soot-darkened flue mouth cap on top
        self.quad([ring_t[0], ring_t[1], ring_t[3], ring_t[4]], 'soot', rgb(38, 36, 34), 0.45, normal_hint=(0, 1, 0))
        if sides >= 6:
            self.quad([ring_t[1], ring_t[2], ring_t[3], ring_t[1]], 'soot', rgb(38, 36, 34), 0.45, normal_hint=(0, 1, 0))

    def pipe(self, points, r=18.0, z=48.0, tint=None):
        """Folded 3D cast-iron pipe with wall clips."""
        iron_t = tint if tint is not None else rgb(56, 54, 52)
        for (a, y0), (b, y1) in zip(points, points[1:]):
            L = hypot(b - a, y1 - y0)
            if L < 2.0:
                continue
            dx, dy = (y1 - y0) * r / L, (a - b) * r / L
            for l0, h0, l1, h1 in [(-1.0, -0.45, -0.55, 1.0), (-0.55, 1.0, 0.55, 1.0), (0.55, 1.0, 1.0, -0.45)]:
                self.quad([
                    (a + l0 * dx, y0 + l0 * dy, z + h0 * r),
                    (a + l1 * dx, y0 + l1 * dy, z + h1 * r),
                    (b + l1 * dx, y1 + l1 * dy, z + h1 * r),
                    (b + l0 * dx, y1 + l0 * dy, z + h0 * r),
                ], 'metal', iron_t, 0.88)
        for x, y_j in points[1:-1]:
            self.block(x - r - 6, y_j - r - 5, x + r + 6, y_j + r + 5, z + r + 5, 'metal', iron_t, z0=z - r)

    def decal(self, x0, y0, x1, y1, z, mat_name, uv_box, ao=1.0, flip_x=False):
        """Normal-mapped alpha-cutout photograph quad on the wall."""
        u0, v0, u1, v1 = uv_box
        if flip_x:
            u0, u1 = u1, u0
        # OpenGL shader samples vec2(v_uv.x, 1 - v_uv.y), where PIL y=0 (v0) is top, PIL y=1 (v1) is bottom
        uv_pts = [(u0, 1.0 - v1), (u1, 1.0 - v1), (u1, 1.0 - v0), (u0, 1.0 - v0)]
        self.quad([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], mat_name, WHITE, ao, uv=uv_pts, normal_hint=(0, 0, 1))


def pack_bank_rows(rows, centre):
    """Pack WallBuilder quads for one chunk into VERTEX and index arrays."""
    n = len(rows)
    v = np.zeros((n, 4), VERTEX)
    for i, (wpts, n_vec, m_id, t565, ao_b, uv) in enumerate(rows):
        p = np.rint((wpts - centre) / 2.0)
        if np.abs(p).max() >= 32767:
            p = np.clip(p, -32766, 32766)
        v['p'][i] = p.astype('<i2')
        v['m'][i] = m_id
        v['n'][i] = np.rint(n_vec * 127.0).astype('i1')
        v['ao'][i] = ao_b
        if uv is None:
            v['uv'][i, :, 0] = t565
            v['uv'][i, :, 1] = 1
        else:
            uv_arr = np.asarray(uv, float)
            v['uv'][i] = np.rint((uv_arr / 16.0 + 0.5) * 65535.0).astype('<u2')
    vf = v.ravel()
    tri = (np.arange(0, len(vf), 4, dtype='<u4')[:, None] + np.array([0, 1, 2, 0, 2, 3], '<u4')).ravel()
    return vf, tri


# ---------------------------------------------------------------------------
# Spatial Index, Raycasting, Obstacle Clearance & Gable Profile Extraction
# ---------------------------------------------------------------------------

class WorldQuery:
    def __init__(self, head, sec, fac, grid, mat_id):
        self.head, self.sec, self.fac, self.grid = head, sec, fac, grid
        self.at = ground_fn(sec)
        self.surf = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048)

        # Prisms (houses)
        pr = np.frombuffer(sec[b'PRSM'], PRISM)
        ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1, 2)
        pr_ids = np.flatnonzero((pr['high'] - pr['low'] > 450) & (pr['count'] >= 3))
        self.pr_polys = []
        self.pr_bb = np.zeros((len(pr_ids), 4))
        self.pr_lo = pr['low'][pr_ids].astype(float)
        self.pr_hi = pr['high'][pr_ids].astype(float)
        self.CELL = 8192.0
        self.pr_grid = defaultdict(list)
        for idx, pi in enumerate(pr_ids):
            pts = ring[int(pr[pi]['first']):int(pr[pi]['first']) + int(pr[pi]['count'])].astype(float)
            self.pr_polys.append(pts)
            x0, z0, x1, z1 = pts[:, 0].min(), pts[:, 1].min(), pts[:, 0].max(), pts[:, 1].max()
            self.pr_bb[idx] = [x0, z0, x1, z1]
            for gx in range(int(x0 // self.CELL), int(x1 // self.CELL) + 1):
                for gz in range(int(z0 // self.CELL), int(z1 // self.CELL) + 1):
                    self.pr_grid[gx, gz].append(idx)

        # Walkers + drivers + bus stops (for walker-traffic ranking within 40 m)
        wp_raw = np.frombuffer(sec[b'WPNT'], '<u2').reshape(-1, 4)[:, :2].astype(float) * 8.0
        self.wp_raw = wp_raw
        self.wp_tree = cKDTree(wp_raw)
        wp = np.unique(np.frombuffer(sec[b'WPNT'], '<u2').reshape(-1, 4)[:, :2], axis=0).astype(float) * 8.0
        tp = np.frombuffer(sec[b'TPNT'], '<f4').reshape(-1, 3)[:, :2].astype(float)
        self.view_pts = np.vstack([wp, tp])
        self.view_road = np.r_[np.zeros(len(wp), bool), np.ones(len(tp), bool)]
        self.view_eye = self.at(self.view_pts) + 1.6 * M
        self.vp_tree = cKDTree(self.view_pts)
        if b'TSTP' in sec and len(sec[b'TSTP']) >= 20:
            self.stop_xy = np.frombuffer(sec[b'TSTP'], '<f4').reshape(-1, 5)[:, :2].astype(float)
            self.stop_tree = cKDTree(self.stop_xy)
        else:
            self.stop_xy = np.zeros((0, 2))
            self.stop_tree = None

        # Climbing holds (HOLD), platforms (PLAT), ladders (LADR)
        self.hold = np.frombuffer(sec[b'HOLD'], HOLD) if b'HOLD' in sec else np.zeros(0, HOLD)
        self.hold_mid = 0.5 * (self.hold['a'][:, [0, 2]] + self.hold['b'][:, [0, 2]]).astype(float) if len(self.hold) else np.zeros((0, 2))
        self.hold_tree = cKDTree(self.hold_mid) if len(self.hold) else None

        self.plat = np.frombuffer(sec[b'PLAT'], PLAT) if b'PLAT' in sec else np.zeros(0, PLAT)
        self.plat_mid = 0.5 * (self.plat['a'][:, [0, 2]] + self.plat['b'][:, [0, 2]]).astype(float) if len(self.plat) else np.zeros((0, 2))
        self.plat_tree = cKDTree(self.plat_mid) if len(self.plat) else None

        self.ladr = np.frombuffer(sec[b'LADR'], LADR) if b'LADR' in sec else np.zeros(0, LADR)
        self.ladr_xy = np.column_stack([self.ladr['x'], self.ladr['z']]).astype(float) if len(self.ladr) else np.zeros((0, 2))
        self.ladr_tree = cKDTree(self.ladr_xy) if len(self.ladr) else None

        # Live THNG props with approximate radii/heights from MESH bounds
        mesh = np.frombuffer(sec[b'MESH'], MESH)
        vert = np.frombuffer(sec[b'VERT'], VERTEX)
        indx = np.frombuffer(sec[b'INDX'], '<u4')
        pnames = sec[b'PNAM'].decode().split('\0')
        th = np.frombuffer(sec[b'THNG'], THING)
        live = th['far'] > 0
        self.th = th[live]
        # Compute mesh local bbox for prop meshes
        m_box = np.zeros((head[4], 6))
        for mi in range(head[3], head[4]):
            m = mesh[mi]
            cnt = int(m['count'][0])
            if not cnt:
                continue
            ids = indx[int(m['first'][0]):int(m['first'][0]) + cnt]
            pts = vert['p'][ids + int(m['base'])].astype(float) * float(m['scale'])
            m_box[mi, :3] = pts.min(0)
            m_box[mi, 3:] = pts.max(0)
        sc = self.th['scale'].astype(float) / 4096.0
        mb = m_box[self.th['mesh']] * sc[:, None]
        self.th_xy = self.th['p'][:, [0, 2]].astype(float)
        self.th_r = np.maximum(np.maximum(np.abs(mb[:, 0]), np.abs(mb[:, 3])),
                               np.maximum(np.abs(mb[:, 2]), np.abs(mb[:, 5])))
        self.th_lo = self.th['p'][:, 1].astype(float) + mb[:, 1]
        self.th_hi = self.th['p'][:, 1].astype(float) + mb[:, 4]
        self.th_names = [pnames[int(m) - head[3]] if 0 <= int(m) - head[3] < len(pnames) else '' for m in self.th['mesh']]
        self.th_tree = cKDTree(self.th_xy) if len(self.th_xy) else None

        # Non-plain facades (windows, doors, shop signs)
        non_plain = grid[fac['grid']] != PLAIN
        self.np_ids = np.flatnonzero(non_plain)
        np_a = fac['o'][self.np_ids][:, [0, 2]].astype(float)
        np_d = fac['along'][self.np_ids].astype(float)
        np_w = fac['cell'][self.np_ids, 0].astype(float) * fac['cols'][self.np_ids]
        self.np_mid = np_a + np_d * (np_w[:, None] * 0.5)
        self.np_rad = np_w * 0.5
        self.np_lo = fac['o'][self.np_ids, 1].astype(float)
        self.np_hi = self.np_lo + fac['cell'][self.np_ids, 1].astype(float) * fac['rows'][self.np_ids]
        self.np_a, self.np_d, self.np_w = np_a, np_d, np_w
        self.np_tree = cKDTree(self.np_mid) if len(self.np_mid) else None

        # Locked playable room facades
        self.lock = set()
        if b'ROOM' in sec:
            room = np.frombuffer(sec[b'ROOM'], '<u4').reshape(-1, 21)
            owner = np.frombuffer(sec[b'CELL'], '<u4')
            self.lock.update(int(x) for x in room[:, 12])
            self.lock.update(int(owner[c]) for c, nn in room[:, 18:20] if nn and c < len(owner))

    def ray_blocked(self, p0, p1, y0, y1):
        x0, z0 = min(p0[0], p1[0]), min(p0[1], p1[1])
        x1, z1 = max(p0[0], p1[0]), max(p0[1], p1[1])
        lo_y, hi_y = min(y0, y1), max(y0, y1)
        dx, dz = p1[0] - p0[0], p1[1] - p0[1]
        seen = set()
        for gx in range(int(x0 // self.CELL), int(x1 // self.CELL) + 1):
            for gz in range(int(z0 // self.CELL), int(z1 // self.CELL) + 1):
                for idx in self.pr_grid.get((gx, gz), ()):
                    if idx in seen:
                        continue
                    seen.add(idx)
                    if self.pr_hi[idx] <= lo_y or self.pr_lo[idx] >= hi_y:
                        continue
                    bx0, bz0, bx1, bz1 = self.pr_bb[idx]
                    if bx1 < x0 or bx0 > x1 or bz1 < z0 or bz0 > z1:
                        continue
                    pts = self.pr_polys[idx]
                    ex = np.roll(pts[:, 0], -1) - pts[:, 0]
                    ez = np.roll(pts[:, 1], -1) - pts[:, 1]
                    denom = dx * ez - dz * ex
                    ok = np.abs(denom) > 1e-9
                    if not ok.any():
                        continue
                    qx = pts[ok, 0] - p0[0]
                    qz = pts[ok, 1] - p0[1]
                    t = (qx * ez[ok] - qz * ex[ok]) / denom[ok]
                    u = (qx * dz - qz * dx) / denom[ok]
                    hits = (t > 0.004) & (t < 0.996) & (u >= 0.0) & (u <= 1.0)
                    if hits.any():
                        ys = y0 + (y1 - y0) * t[hits]
                        if np.any((self.pr_lo[idx] < ys) & (self.pr_hi[idx] > ys)):
                            return True
        return False

    def point_inside_prism(self, pt, y_lo, y_hi):
        gx, gz = int(pt[0] // self.CELL), int(pt[1] // self.CELL)
        for idx in self.pr_grid.get((gx, gz), ()):
            if self.pr_hi[idx] <= y_lo or self.pr_lo[idx] >= y_hi:
                continue
            bx0, bz0, bx1, bz1 = self.pr_bb[idx]
            if not (bx0 <= pt[0] <= bx1 and bz0 <= pt[1] <= bz1):
                continue
            # Even-odd ray test
            pts = self.pr_polys[idx]
            x, z = pt[0], pt[1]
            inside = False
            j = len(pts) - 1
            for i in range(len(pts)):
                xi, zi = pts[i]
                xj, zj = pts[j]
                if ((zi > z) != (zj > z)) and (x < (xj - xi) * (z - zi) / (zj - zi + 1e-12) + xi):
                    inside = not inside
                j = i
            if inside:
                return True
        return False

    def surface_kind(self, pt):
        s = self.surf[int(np.clip(pt[0] // 256.0, 0, 2047)), int(np.clip(pt[1] // 256.0, 0, 2047))]
        if s & 8:
            return 'road'
        return {0: 'pave', 1: 'setts', 2: 'road', 3: 'grass', 4: 'gravel', 5: 'yard', 6: 'water'}.get(int(s & 7), 'other')

    def visibility(self, a_pt, d_vec, n_vec, w_u, y_lo, y_hi, radius=95.0 * M):
        """Return (exposure_frac, min_dist_m, seen_walk, seen_drive, clear_cells_mask_3x2)."""
        mid = a_pt + d_vec * (w_u * 0.5)
        near = self.vp_tree.query_ball_point(mid, radius)
        if not near:
            return 0.0, 999.0, False, False, np.zeros((3, 2), bool)
        idx = np.asarray(near, int)
        v = self.view_pts[idx] - mid
        dist = np.hypot(v[:, 0], v[:, 1])
        dot_n = v[:, 0] * n_vec[0] + v[:, 1] * n_vec[1]
        keep = (dist >= 40.0) & (dot_n > 0.14 * dist + 20.0)
        if not keep.any():
            return 0.0, 999.0, False, False, np.zeros((3, 2), bool)
        idx, v, dist = idx[keep], v[keep], dist[keep]
        side = (v[:, 0] * d_vec[0] + v[:, 1] * d_vec[1]) / dist
        sect = np.clip(np.floor(4.0 + 4.0 * side).astype(int), 0, 7)
        order = np.argsort(dist)
        picked = []
        used_s = set()
        for k in order:
            s = int(sect[k])
            if s not in used_s:
                used_s.add(s)
                picked.append((int(idx[k]), float(dist[k])))
        mask = np.zeros((3, 2), bool)
        min_d = 999.0 * M
        sw, sd = False, False
        for ku, fu in enumerate((0.20, 0.50, 0.80)):
            pw = a_pt + d_vec * (w_u * fu) + n_vec * 28.0
            for kv, fv in enumerate((0.25, 0.72)):
                yw = y_lo + (y_hi - y_lo) * fv
                if self.point_inside_prism(pw, yw - 40, yw + 40):
                    continue
                for vp_i, dm in picked:
                    if not self.ray_blocked(pw, self.view_pts[vp_i], yw, self.view_eye[vp_i]):
                        mask[ku, kv] = True
                        if dm < min_d:
                            min_d = dm
                        if self.view_road[vp_i]:
                            sd = True
                        else:
                            sw = True
                        break
        return float(mask.mean()), min_d / M, sw, sd, mask

    def obstacles_on_wall(self, a_pt, d_vec, n_vec, w_u, y_base, h_u):
        """Return list of exclusion rectangles (u0, y0, u1, y1, kind) in facade local coords
        from HOLD, PLAT, LADR, THNG (pipes, ladders, signs, trees, lamps), non-plain FACD."""
        mid = a_pt + d_vec * (w_u * 0.5)
        rad = w_u * 0.5 + 3.5 * M
        y_top = y_base + h_u
        boxes = []

        # 1. HOLD (climbing holds, pipes, ladders, awnings, ledges, bars)
        if self.hold_tree is not None:
            for hi in self.hold_tree.query_ball_point(mid, rad + 2.0 * M):
                h_row = self.hold[hi]
                ha, hb = h_row['a'], h_row['b']
                hy0, hy1 = min(float(ha[1]), float(hb[1])), max(float(ha[1]), float(hb[1]))
                if hy1 < y_base - 150 or hy0 > y_top + 120:
                    continue
                # Roof-eaves horizontal ledges above the wall head do not block features on the wall face below eaves
                if int(h_row['kind']) == 0 and hy0 >= y_top - 45.0:
                    continue
                da = np.array([ha[0] - a_pt[0], ha[2] - a_pt[1]])
                db = np.array([hb[0] - a_pt[0], hb[2] - a_pt[1]])
                za, zb = float(da @ n_vec), float(db @ n_vec)
                # Clip 3D segment to wall slab z in [-70, 340] so perpendicular shopfront ledges behind wall don't bleed in
                t0, t1 = 0.0, 1.0
                dz_s = zb - za
                if abs(dz_s) < 1e-5:
                    if za > 340.0 or za < -70.0:
                        continue
                else:
                    s0, s1 = (-70.0 - za) / dz_s, (340.0 - za) / dz_s
                    if s0 > s1:
                        s0, s1 = s1, s0
                    t0, t1 = max(t0, s0), min(t1, s1)
                    if t0 > t1:
                        continue
                ua0, ub0 = float(da @ d_vec), float(db @ d_vec)
                ua = ua0 + (ub0 - ua0) * t0
                ub = ua0 + (ub0 - ua0) * t1
                u0, u1 = min(ua, ub) - 125.0, max(ua, ub) + 125.0
                if u1 < 0 or u0 > w_u:
                    continue
                boxes.append((u0, hy0 - y_base - 120.0, u1, hy1 - y_base + 120.0, 'hold'))

        # 2. PLAT (stairs, platforms, walkways — ignore roof slabs at/above wall top)
        if self.plat_tree is not None:
            for pi in self.plat_tree.query_ball_point(mid, rad + 4.0 * M):
                pl = self.plat[pi]
                pa, pb = pl['a'], pl['b']
                half = float(pl['half'])
                thick = float(pl['thick'])
                py0, py1 = min(float(pa[1]), float(pb[1])) - thick, max(float(pa[1]), float(pb[1]))
                if py1 < y_base - 150 or py0 >= y_top - 60.0:
                    continue
                da = np.array([pa[0] - a_pt[0], pa[2] - a_pt[1]])
                db = np.array([pb[0] - a_pt[0], pb[2] - a_pt[1]])
                za, zb = float(da @ n_vec), float(db @ n_vec)
                if min(za, zb) - half > 320.0 or max(za, zb) + half < -100.0:
                    continue
                ua, ub = float(da @ d_vec), float(db @ d_vec)
                u0, u1 = min(ua, ub) - half - 140.0, max(ua, ub) + half + 140.0
                if u1 < 0 or u0 > w_u:
                    continue
                boxes.append((u0, py0 - y_base - 100.0, u1, py1 - y_base + 200.0, 'plat'))

        # 3. LADR (ladders)
        if self.ladr_tree is not None:
            for li in self.ladr_tree.query_ball_point(mid, rad):
                lr = self.ladr[li]
                if lr['high'] < y_base - 200 or lr['low'] > y_top + 400:
                    continue
                dl = np.array([lr['x'] - a_pt[0], lr['z'] - a_pt[1]])
                zl = float(dl @ n_vec)
                if -120.0 <= zl <= 420.0:
                    ul = float(dl @ d_vec)
                    if -250.0 <= ul <= w_u + 250.0:
                        boxes.append((ul - 260.0, float(lr['low']) - y_base - 150.0,
                                      ul + 260.0, float(lr['high']) - y_base + 200.0, 'ladr'))

        # 4. THNG (pipes, ladders, signs, trees, lamps, stalls, boxes touching wall)
        if self.th_tree is not None:
            for ti in self.th_tree.query_ball_point(mid, rad + 2.0 * M):
                tlo, thi = float(self.th_lo[ti]), float(self.th_hi[ti])
                if thi < y_base - 150 or tlo > y_top + 120:
                    continue
                dt = self.th_xy[ti] - a_pt
                zt = float(dt @ n_vec)
                tr = float(self.th_r[ti])
                # Ignore roof trims, ground/road overlays, and huge multi-block landmark shells (r > 3.2 m)
                nm = self.th_names[ti]
                if tr > 3.2 * M or nm.startswith(('roof_', 'high_', 'greens_', 'ground_', 'pier.', 'station.', 'market.', 'powerstation.')):
                    continue
                if zt < -min(tr * 0.4, 240.0) or zt - tr > 440.0 or zt + tr < -60.0:
                    continue
                ut = float(dt @ d_vec)
                pad_u = tr + (180.0 if nm.startswith('grip_') else 90.0)
                if ut + pad_u < 0 or ut - pad_u > w_u:
                    continue
                boxes.append((ut - pad_u, tlo - y_base - 80.0, ut + pad_u, thi - y_base + 120.0, 'thing'))

        # 5. Non-plain FACD (windows, doors, shop signs) intersecting/overlapping this plane
        if self.np_tree is not None:
            for ni in self.np_tree.query_ball_point(mid, rad + 8.0 * M):
                if self.np_hi[ni] < y_base - 100 or self.np_lo[ni] > y_top + 100:
                    continue
                pa = self.np_a[ni]
                pb = pa + self.np_d[ni] * self.np_w[ni]
                za = float((pa - a_pt) @ n_vec)
                zb = float((pb - a_pt) @ n_vec)
                if min(za, zb) > 260.0 or max(za, zb) < -80.0:
                    continue
                ua = float((pa - a_pt) @ d_vec)
                ub = float((pb - a_pt) @ d_vec)
                u0, u1 = min(ua, ub), max(ua, ub)
                if u1 < 40.0 or u0 > w_u - 40.0:
                    continue
                # Only block if it genuinely sits on or in front of our wall (not a perpendicular side return at edge)
                if abs(self.np_d[ni] @ d_vec) > 0.7 and abs(0.5 * (za + zb)) < 220.0:
                    boxes.append((u0 - 120.0, self.np_lo[ni] - y_base - 80.0,
                                  u1 + 120.0, self.np_hi[ni] - y_base + 80.0, 'facade'))
        return boxes

    def rect_clear(self, boxes, a_pt, d_vec, n_vec, y_base, u0, y0, u1, y1, z_depth=180.0, ray_dist=3.0 * M):
        """Check local rectangle [u0..u1] x [y0..y1] against obstacle boxes AND outward 3D rays against PRSM."""
        for bu0, by0, bu1, by1, _ in boxes:
            if u0 < bu1 and u1 > bu0 and y0 < by1 and y1 > by0:
                return False
        # Raycast from 3x2 points across the rectangle outward to verify no other house overlaps/blocks it!
        for fu in (0.15, 0.50, 0.85):
            u = u0 + (u1 - u0) * fu
            p_base = a_pt + d_vec * u
            p_near = p_base + n_vec * 24.0
            p_deep = p_base + n_vec * max(z_depth + 40.0, 120.0)
            p_far = p_base + n_vec * ray_dist
            for fv in (0.20, 0.80):
                yw = y_base + y0 + (y1 - y0) * fv
                if self.point_inside_prism(p_near, yw - 30.0, yw + 30.0):
                    return False
                if self.point_inside_prism(p_deep, yw - 30.0, yw + 30.0):
                    return False
                if ray_dist > 0 and self.ray_blocked(p_near, p_far, yw, yw):
                    return False
        return True


# ---------------------------------------------------------------------------
# Natural English Lime Render Colour Calibration
# ---------------------------------------------------------------------------

RENDER_PALETTE = [
    rgb(228, 224, 212),  # dusty cream (#C6C0B2 after shader albedo/lighting)
    rgb(224, 214, 194),  # warm lime cream
    rgb(212, 186, 146),  # aged ochre (#B5966D after shader albedo/lighting)
    rgb(216, 206, 188),  # weathered sandstone buff
    rgb(214, 211, 202),  # chalky lime grey
    rgb(220, 204, 184),  # dusty warm buff (for aged terraced render)
]

HERO_OVERRIDES = [
    # Identified strictly by world location (u, v) in city blocks, never by row number!
    # (label, u_target, v_target, tol_blocks, mat_name, wall_rgb, story)
    ('02_gables', 185.81, 299.83, 1.2, 'stucco', rgb(212, 184, 142), 'hero_02_ghost'),
    ('03_highstreet', 225.12, 301.85, 1.2, 'stucco', rgb(216, 192, 152), 'hero_03_posters'),
    ('06_corner', 221.67, 324.04, 1.2, 'stucco', rgb(230, 226, 216), 'hero_06_quiet_pipe'),
    ('06_bg_gable', 189.63, 351.33, 1.2, 'stucco', rgb(224, 216, 204), 'hero_06_bg_chimney'),
    ('10_backs', 261.24, 70.30, 1.2, 'stucco', rgb(222, 204, 184), 'hero_10_stair_pipe'),
    ('pic5_chimney', 260.58, 286.69, 1.2, 'stucco', rgb(222, 212, 194), 'hero_05_chimney'),
    ('pic5_tall_A', 239.49, 262.87, 1.0, 'stucco', rgb(214, 212, 204), 'hero_05_tall_ghost'),
    ('pic5_tall_B', 237.81, 265.25, 1.0, 'pebbledash', rgb(208, 210, 206), 'hero_05_tall_stair'),
]


def pack_trim(u_frac, y_frac, w_units, kind):
    """Encode sill drip (kind=1), chimney soot (kind=2), or custom ghost box (kind=3) into unused plain f.trim."""
    ux = int(np.clip(round(u_frac * 255.0), 1, 255))
    uy = int(np.clip(round(y_frac * 255.0), 1, 255))
    step = 52.08 if kind == 3 else 17.36
    sw = int(np.clip(round(w_units / step), 1, 63))
    return (0xA << 28) | ((int(kind) & 3) << 22) | (sw << 16) | (uy << 8) | ux


def pack_paint(pipe_u_frac=None, aux_u_frac=None, aux_y_frac=None, aux_half_w=60.0):
    """Encode downpipe/soil pipe drips and/or small companion drip streak into unused plain f.paint."""
    pu = int(np.clip(round(pipe_u_frac * 255.0), 1, 255)) if pipe_u_frac is not None else 0
    au = int(np.clip(round(aux_u_frac * 255.0), 1, 255)) if aux_u_frac is not None else 0
    ay = int(np.clip(round(aux_y_frac * 255.0), 1, 255)) if aux_y_frac is not None else 0
    aw = int(np.clip(round(aux_half_w / 36.0), 1, 15)) if aux_u_frac is not None else 0
    return (0xB << 28) | (aw << 24) | (ay << 16) | (au << 8) | pu


def merge_paint(cur_val, pipe_u_frac=None, aux_u_frac=None, aux_y_frac=None, aux_half_w=60.0):
    """Combine pipe and companion drip anchors cleanly into plain f.paint."""
    if (int(cur_val) >> 28) == 0xB:
        pu = int(cur_val) & 255
        au = (int(cur_val) >> 8) & 255
        ay = (int(cur_val) >> 16) & 255
        aw = (int(cur_val) >> 24) & 15
    else:
        pu, au, ay, aw = 0, 0, 0, 0
    if pipe_u_frac is not None:
        pu = int(np.clip(round(pipe_u_frac * 255.0), 1, 255))
    if aux_u_frac is not None:
        au = int(np.clip(round(aux_u_frac * 255.0), 1, 255))
        ay = int(np.clip(round(aux_y_frac * 255.0), 1, 255))
        aw = int(np.clip(round(aux_half_w / 36.0), 1, 15))
    return (0xB << 28) | (aw << 24) | (ay << 16) | (au << 8) | pu


def desaturate_render_wall(col, seed):
    """Ensure render walls never look saturated orange/peach/pink; steer to dusty cream/ochre/buff."""
    r = float(col & 255)
    g = float((col >> 8) & 255)
    b = float((col >> 16) & 255)
    hi = max(r, g, b, 1.0)
    lo = min(r, g, b)
    sat = (hi - lo) / hi
    # Pull strong pink/peach (r > g+12 and b > g-4) or oversaturated tints toward natural lime palette
    is_pink = (r - g > 12.0) and (b >= g - 8.0)
    if sat > 0.16 or is_pink:
        grey = 0.30 * r + 0.55 * g + 0.15 * b
        # Desaturate gently toward warm dusty ochre/cream
        keep_sat = 0.55 if not is_pink else 0.35
        nr = grey + (r - grey) * keep_sat
        ng = grey + (g - grey) * keep_sat + (4.0 if is_pink else 0.0)
        nb = grey + (b - grey) * keep_sat - (5.0 if is_pink else 0.0)
        nr = np.clip(nr, 168.0, 232.0)
        ng = np.clip(ng, 158.0, 228.0)
        nb = np.clip(nb, 138.0, 218.0)
        return rgb(round(nr), round(ng), round(nb))
    return int(col)


# ---------------------------------------------------------------------------
# Feature Placement Builders (each gives ONE coherent story to a flank)
# ---------------------------------------------------------------------------

def add_plinth(wb, w_u, a_pt, d_vec, n_vec, y_base, at_fn, is_render, wall_mat, wall_tint, rng, skip_spans=()):
    """40 cm weathered plinth following actual ground slope. Cement/stone on render, brick/stone on brick."""
    plinth_h = rng.uniform(162.0, 188.0)  # 37..43 cm
    segs = max(2, min(8, int(round(w_u / (2.5 * M)))))
    if is_render:
        # Weathered warm grey-buff cement plinth (never brick on a render wall!)
        p_mat = 'concrete'
        p_tint = rng.choice([rgb(192, 188, 178), rgb(200, 194, 184), rgb(184, 181, 172)])
        cap_mat = 'sandstone'
        cap_tint = rgb(208, 202, 190)
    else:
        p_mat = wall_mat if rng.random() < 0.55 else 'sandstone'
        p_tint = wall_tint if p_mat == wall_mat else rgb(186, 180, 168)
        cap_mat = 'sandstone'
        cap_tint = rgb(196, 189, 176)
    xs = np.linspace(14.0, w_u - 14.0, segs + 1)
    pts = np.array([a_pt + d_vec * x + n_vec * 35.0 for x in xs])
    gnds = at_fn(pts) - y_base
    if np.abs(gnds).min() > 260.0:
        return 0.0
    for k in range(segs):
        x0, x1 = float(xs[k]), float(xs[k + 1])
        if any(x0 < su1 and x1 > su0 for su0, su1 in skip_spans):
            continue
        g0, g1 = float(gnds[k]), float(gnds[k + 1])
        t0, t1 = g0 + plinth_h, g1 + plinth_h
        b0, b1 = g0 - 85.0, g1 - 85.0
        # Sloped front face + top bevelled cap following the street grade
        wb.quad([(x0, b0, 18.0), (x1, b1, 18.0), (x1, t1, 18.0), (x0, t0, 18.0)], p_mat, p_tint, 0.80, normal_hint=(0, 0, 1))
        wb.quad([(x0, t0, 24.0), (x1, t1, 24.0), (x1, t1 + 18.0, 24.0), (x0, t0 + 18.0, 24.0)], cap_mat, cap_tint, 0.90, normal_hint=(0, 0, 1))
        wb.quad([(x0, t0 + 18.0, 24.0), (x1, t1 + 18.0, 24.0), (x1, t1 + 22.0, -4.0), (x0, t0 + 22.0, -4.0)], cap_mat, cap_tint, 0.96, normal_hint=(0, 1, 0))
        if k == 0:
            wb.quad([(x0, b0, -4.0), (x0, b0, 18.0), (x0, t0, 18.0), (x0, t0, -4.0)], p_mat, p_tint, 0.72, normal_hint=(-1, 0, 0))
        if k == segs - 1:
            wb.quad([(x1, b1, 18.0), (x1, b1, -4.0), (x1, t1, -4.0), (x1, t1, 18.0)], p_mat, p_tint, 0.72, normal_hint=(1, 0, 0))
    return float(np.median(gnds) + plinth_h + 22.0)


def add_downpipe(wb, x, y_bot, y_top, rng):
    """Real 3D cast-iron rainwater downpipe with hopper, swan neck, eared brackets, bottom shoe."""
    iron = rgb(52, 50, 49)
    wb.pipe([(x, y_top - 95.0), (x, y_bot + 70.0), (x, y_bot + 10.0)], r=16.0, z=44.0, tint=iron)
    # Bottom cast-iron shoe curving gently forward
    wb.block(x - 19, y_bot + 5, x + 19, y_bot + 55, 76.0, 'metal', iron, z0=28.0, ao=0.72)
    # Flared hopper head near eaves
    wb.block(x - 54, y_top - 125, x + 54, y_top - 22, 92.0, 'metal', iron, z0=10.0, ao=0.84)
    wb.block(x - 62, y_top - 32, x + 62, y_top - 14, 102.0, 'metal', iron, z0=10.0, ao=0.90)
    # Eared pipe collars every ~1.8 m
    for yc in np.arange(y_bot + 260.0, y_top - 180.0, 780.0):
        wb.block(x - 32, yc - 10, x + 32, yc + 10, 66.0, 'metal', iron, z0=18.0, ao=0.82)


def add_chimney_breast(wb, cx, y_bot, h_u, roof_top_y, is_render, wall_mat, wall_tint, rng):
    """Real 3D stepped chimney breast protruding 24-30 cm with stone shoulders and terracotta pots above."""
    depth_lo = rng.uniform(104.0, 128.0)   # 24..29.5 cm
    depth_hi = depth_lo * 0.78             # ~19..23 cm on upper stack
    half_lo = rng.uniform(340.0, 440.0)    # 1.56..2.03 m wide base
    half_hi = half_lo * 0.64               # 1.0..1.3 m wide upper shaft
    shoulder_y = y_bot + (h_u - y_bot) * rng.uniform(0.56, 0.68)
    stone_t = rgb(196, 189, 174)
    # Brick material for the upper stack rising above the roof
    brick_stack_mat = wall_mat if not is_render else rng.choice(['brick_red', 'brick_stock', 'brick_brown'])
    brick_stack_tint = wall_tint if not is_render else WHITE

    # Main lower breast (24..30 cm proud of wall!)
    wb.block(cx - half_lo, y_bot - 90.0, cx + half_lo, shoulder_y, depth_lo, wall_mat, wall_tint, z0=-10.0, ao=0.94, skip_bottom=True)
    # Foot plinth on the breast
    if y_bot < 220.0:
        wb.block(cx - half_lo - 14.0, y_bot - 95.0, cx + half_lo + 14.0, y_bot + 172.0, depth_lo + 16.0,
                 'concrete' if is_render else 'sandstone', rgb(162, 158, 148), z0=-10.0, ao=0.80, skip_bottom=True)
    # Sloped stone weathering tumble-in shoulders
    wb.slope_shoulder(cx - half_lo - 14.0, cx + half_lo + 14.0, cx - half_hi - 8.0, cx + half_hi + 8.0,
                      shoulder_y, shoulder_y + 115.0, depth_lo + 14.0, depth_hi + 8.0, 'sandstone', stone_t, z0=-10.0)

    # Upper shaft rising cleanly ABOVE the wall head / gable verge!
    stack_rise = rng.uniform(430.0, 650.0)  # 1.0..1.5 m above verge/eaves
    stack_top = max(h_u, roof_top_y) + stack_rise
    split_y = min(h_u, max(shoulder_y + 200.0, h_u - 40.0))
    # Lower part of upper shaft matches wall; chimney stack rising above roofline is soot-weathered brick
    wb.block(cx - half_hi, shoulder_y + 115.0, cx + half_hi, split_y, depth_hi, wall_mat, wall_tint, z0=-10.0, ao=0.91, skip_bottom=True)
    wb.block(cx - half_hi, split_y, cx + half_hi, stack_top, depth_hi, brick_stack_mat,
             rgb(198, 192, 186) if not is_render else brick_stack_tint, z0=-130.0, ao=0.78, skip_bottom=True)
    # Corbelled brick oversailing crown (3 stepped courses + stone flaunching)
    wb.block(cx - half_hi - 18.0, stack_top - 64.0, cx + half_hi + 18.0, stack_top - 30.0, depth_hi + 18.0,
             brick_stack_mat, rgb(162, 152, 144), z0=-148.0, ao=0.76)
    wb.block(cx - half_hi - 30.0, stack_top - 30.0, cx + half_hi + 30.0, stack_top + 12.0, depth_hi + 30.0,
             'sandstone', rgb(162, 156, 146), z0=-160.0, ao=0.84)

    # Real 3D terracotta chimney pots standing 55-72 cm tall above the flaunching!
    n_pots = 2 if half_hi < 250.0 else rng.choice([2, 3, 4])
    pot_xs = np.linspace(cx - half_hi * 0.66, cx + half_hi * 0.66, n_pots)
    pot_cz = (depth_hi - 125.0) * 0.5
    for pk, px in enumerate(pot_xs):
        ph = rng.uniform(235.0, 310.0) * (1.0 if pk % 2 == 0 else rng.uniform(0.86, 1.06))
        ptint = rng.choice([rgb(156, 94, 70), rgb(144, 86, 66), rgb(166, 108, 82), rgb(132, 92, 74)])
        wb.cylinder_pot(float(px), stack_top + 12.0, pot_cz, 48.0, 36.0, ph, 'tiles', ptint, sides=6)
    return shoulder_y, half_lo


def add_bath_with_pipe(wb, atlas_uv, cx, cy, y_gnd, h_u, w_u, rng, use_cx=False):
    """One bathroom window (photographed) with 3D stone sill + real 3D soil/waste stack running to ground."""
    key = 'window_bath_cx' if use_cx else 'window_bath'
    mname, uv_box, (rw, rh) = atlas_uv[key]
    ww, wh = rw * M, rh * M
    x0, x1 = cx - ww * 0.5, cx + ww * 0.5
    y0, y1 = cy - wh * 0.5, cy + wh * 0.5
    wb.decal(x0, y0, x1, y1, 8.0, mname, uv_box, ao=0.96)
    # Real 3D projecting stone sill edge right under the casement
    sill_y = y0 + wh * (0.20 if not use_cx else 0.16)
    wb.block(x0 - 16.0, sill_y - 24.0, x1 + 16.0, sill_y + 6.0, 32.0, 'sandstone', rgb(184, 179, 168), z0=-2.0, ao=0.84)
    # Real 3D cast-iron soil stack to left or right of window + angled waste branch
    side = -1.0 if cx > w_u * 0.5 else 1.0
    px = float(np.clip(cx + side * (ww * 0.5 + rng.uniform(190.0, 290.0)), 110.0, w_u - 110.0))
    iron = rgb(50, 49, 48)
    stack_top = min(h_u + 160.0, y1 + rng.uniform(500.0, 950.0))
    wb.pipe([(px, stack_top), (px, y_gnd - 40.0)], r=22.0, z=50.0, tint=iron)
    # Waste branch from under window sill into soil stack
    wb.pipe([(cx - ww * 0.12, sill_y - 95.0), (px, sill_y - 165.0)], r=12.0, z=48.0, tint=rgb(92, 92, 90))
    # Collars + vent cap
    wb.block(px - 28, stack_top - 18, px + 28, stack_top + 18, 76.0, 'metal', iron, z0=24.0, ao=0.78)
    for yc in np.arange(y_gnd + 300.0, stack_top - 150.0, 760.0):
        wb.block(px - 36, yc - 11, px + 36, yc + 11, 74.0, 'metal', iron, z0=18.0, ao=0.82)
    return sill_y - 24.0, ww * 0.5 + 16.0, px


def add_stair_window(wb, atlas_uv, cx, cy, use_cx=False):
    """Tall narrow Victorian stained/leaded glass landing window with 3D mossy Yorkstone sill and lintel."""
    key = 'window_stair_cx' if use_cx else 'window_stair'
    mname, uv_box, (rw, rh) = atlas_uv[key]
    ww, wh = rw * M, rh * M
    x0, x1 = cx - ww * 0.5, cx + ww * 0.5
    y0, y1 = cy - wh * 0.5, cy + wh * 0.5
    wb.decal(x0, y0, x1, y1, 8.0, mname, uv_box, ao=0.96)
    wb.block(x0 - 20.0, y0 - 22.0, x1 + 20.0, y0 + 18.0, 36.0, 'sandstone', rgb(180, 176, 162), z0=-2.0, ao=0.84)
    wb.block(x0 - 18.0, y1 - 8.0, x1 + 18.0, y1 + 36.0, 24.0, 'sandstone', rgb(184, 178, 166), z0=-2.0, ao=0.88)
    return y0 - 22.0, ww * 0.5 + 20.0


def add_bricked_window(wb, atlas_uv, cx, cy, variant=1):
    """Single bricked-up window on a BRICK wall matched to 22.5 x 7.5 cm course scale."""
    key = 'window_bricked_1' if variant == 1 else 'window_bricked_2'
    mname, uv_box, (rw, rh) = atlas_uv[key]
    ww, wh = rw * M, rh * M
    x0, x1 = cx - ww * 0.5, cx + ww * 0.5
    y0, y1 = cy - wh * 0.5, cy + wh * 0.5
    wb.decal(x0, y0, x1, y1, 7.0, mname, uv_box, ao=0.95)
    # Subtle 3D projecting mossy stone sill
    sill_y = y0 + wh * 0.04
    wb.block(x0 + ww * 0.08, sill_y, x1 - ww * 0.08, y0 + wh * 0.09, 30.0, 'sandstone', rgb(176, 172, 160), z0=-2.0, ao=0.82)
    return sill_y, ww * 0.42


def add_poster_frame(wb, atlas_uv, cx, cy, rng, w_m=1.38, h_m=1.02):
    """3D weathered dark timber/iron street poster frame with layered torn bills low down."""
    pw, ph = w_m * M, h_m * M
    x0, x1 = cx - pw * 0.5, cx + pw * 0.5
    y0, y1 = cy - ph * 0.5, cy + ph * 0.5
    frame_t = rng.choice([rgb(58, 66, 58), rgb(68, 58, 50), rgb(56, 58, 60)])
    back_t = rgb(148, 142, 130)
    # Recessed weathered pasteboard/plywood backing (aged grey-buff, never black!)
    wb.block(x0 + 16.0, y0 + 16.0, x1 - 16.0, y1 - 16.0, 12.0, 'concrete', back_t, z0=-2.0, ao=0.86)
    # Layered torn bills filling the board (primary flyposts + secondary torn overlap)
    k1 = 'flyposts' if rng.random() < 0.65 else 'flyposts_b'
    k2 = 'flyposts_b' if k1 == 'flyposts' else 'flyposts'
    m1, uv1, _ = atlas_uv[k1]
    m2, uv2, _ = atlas_uv[k2]
    wb.decal(x0 + 18.0, y0 + 20.0, x1 - 18.0, y1 - 18.0, 16.0, m1, uv1, ao=0.90)
    wb.decal(x0 + pw * 0.14, y0 + 24.0, x1 - 24.0, y1 - ph * 0.08, 19.0, m2, uv2, ao=0.89, flip_x=(rng.random() < 0.5))
    # Proud 3D bevelled weathered frame rails (top, bottom drip sill, left, right)
    rail = 22.0
    wb.block(x0 - 6.0, y1 - rail, x1 + 6.0, y1 + 6.0, 28.0, 'wood', frame_t, z0=-2.0, ao=0.88)
    wb.block(x0 - 12.0, y0 - 8.0, x1 + 12.0, y0 + rail, 34.0, 'wood', frame_t, z0=-2.0, ao=0.82)
    wb.block(x0 - 4.0, y0 + rail, x0 + rail, y1 - rail, 26.0, 'wood', frame_t, z0=-2.0, ao=0.85)
    wb.block(x1 - rail, y0 + rail, x1 + 4.0, y1 - rail, 26.0, 'wood', frame_t, z0=-2.0, ao=0.85)
    return y0 - 8.0, pw * 0.5 + 12.0


def add_lamp_bracket(wb, cx, cy, rng):
    """Real 3D Victorian/coastal cast-iron wall-mounted lamp bracket with slender arm and conical hood."""
    iron = rgb(46, 48, 50)
    # Cast-iron wall mounting backplate
    wb.block(cx - 20.0, cy - 62.0, cx + 20.0, cy + 48.0, 14.0, 'metal', iron, z0=-2.0, ao=0.82)
    # Slender horizontal cantilevered arm + diagonal brace scroll
    wb.block(cx - 6.5, cy + 20.0, cx + 6.5, cy + 32.0, 156.0, 'metal', iron, z0=10.0, ao=0.84)
    wb.quad([
        (cx - 4.5, cy - 42.0, 12.0), (cx + 4.5, cy - 42.0, 12.0),
        (cx + 4.5, cy + 22.0, 112.0), (cx - 4.5, cy + 22.0, 112.0),
    ], 'metal', iron, 0.78, normal_hint=(0, -0.6, 0.8))
    wb.quad([
        (cx - 4.5, cy - 34.0, 12.0), (cx + 4.5, cy - 34.0, 12.0),
        (cx + 4.5, cy + 26.0, 112.0), (cx - 4.5, cy + 26.0, 112.0),
    ], 'metal', iron, 0.86, normal_hint=(0, 0.6, -0.8))
    # Flanged conical dark-iron lamp shade + glass bulb underneath
    lx, ly, lz = cx, cy + 20.0, 152.0
    wb.block(lx - 14.0, ly - 16.0, lx + 14.0, ly + 6.0, lz + 14.0, 'metal', iron, z0=lz - 14.0, ao=0.84)
    wb.block(lx - 44.0, ly - 28.0, lx + 44.0, ly - 14.0, lz + 44.0, 'metal', iron, z0=lz - 44.0, ao=0.88)
    wb.block(lx - 20.0, ly - 54.0, lx + 20.0, ly - 28.0, lz + 20.0, 'stucco', rgb(224, 220, 208), z0=lz - 20.0, ao=0.94)
    return cy - 62.0, 26.0


# ---------------------------------------------------------------------------
# Main Step
# ---------------------------------------------------------------------------

def main(old, new):
    old, new = Path(old), Path(new)
    if old.resolve() == new.resolve():
        raise ValueError('OLD and NEW must be different folders')
    new.mkdir(parents=True, exist_ok=True)
    for fn in ('city.trc', 'city.tex', 'street.tex'):
        if (new / fn).exists() and (old / fn).exists() and (new / fn).samefile(old / fn):
            raise ValueError(f'refusing to overwrite shared hard-linked file {fn}')

    head, order, sec = load_trc(old / 'city.trc')
    mt = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8).copy()
    raw_mats = sec[b'MATS'].decode().split('\0')
    names = raw_mats[:len(mt)]
    tail = raw_mats[len(mt):]

    # 1. Build upgraded city.tex (+1 layer max) and street.tex (+0 MB)
    mt, names, mat_id, atlas_uv = build_textures(old, new, sec, mt, names)
    sec[b'MTAB'] = mt.tobytes()
    sec[b'MATS'] = '\0'.join(names + tail).encode()

    fac = np.frombuffer(sec[b'FACD'], FACADE).copy()
    grid = np.frombuffer(sec[b'GRID'], '<u2')
    vert = np.frombuffer(sec[b'VERT'], VERTEX).copy()
    indx = np.frombuffer(sec[b'INDX'], '<u4')
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    chnk = np.frombuffer(sec[b'CHNK'], CHNK).copy()

    plain = grid[fac['grid']] == PLAIN
    a = fac['o'][:, [0, 2]].astype(float)
    d = fac['along'].astype(float)
    n = d[:, ::-1] * [1.0, -1.0]
    w = fac['cell'][:, 0].astype(float) * fac['cols']
    h = fac['cell'][:, 1].astype(float) * fac['rows']
    y = fac['o'][:, 1].astype(float)
    mid = a + d * (w[:, None] * 0.5)

    world = WorldQuery(head, sec, fac, grid, mat_id)
    gnd = world.at(mid + n * 50.0)

    # 2. Strip ALL stamped end_wall() triangles from ALL plain facades & ALL old vertical street_marks_1..4 wall decals,
    #    and record gable-triangle roof ridge heights above each plain facade!
    IRON_M, IRON_T = mat_id['metal'], tint565(rgb(78, 74, 70))
    LEAD_M, LEAD_T = mat_id['metal'], tint565(rgb(116, 112, 105))
    STONE_M, STONE_T = mat_id['sandstone'], tint565(rgb(219, 211, 198))
    BLACK_M, BLACK_T = mat_id['rubber'], tint565(WHITE)
    WOOD_M, WOOD_T = mat_id['wood'], tint565(rgb(192, 178, 145))
    SOOT_M, SOOT_T = mat_id['soot'], tint565(rgb(90, 90, 90))
    EW_PAIRS = {(IRON_M, IRON_T), (LEAD_M, LEAD_T), (STONE_M, STONE_T),
                (BLACK_M, BLACK_T), (WOOD_M, WOOD_T), (SOOT_M, SOOT_T)}
    BRICK_FILLS = {mat_id['brick_stock'], mat_id['brick_red'], mat_id['brick_dark']}
    WALL_MATS = {mat_id[k] for k in (
        'stucco', 'render_grey', 'pebbledash', 'brick_red', 'brick_brown', 'brick_orange',
        'brick_stock', 'brick_dark', 'limestone', 'sandstone', 'rustic', 'faience',
        'granite', 'concrete', 'panel', 'corrugated', 'alu',
    ) if k in mat_id}
    SM_WALL_IDS = {mat_id[k] for k in ('street_marks_1', 'street_marks_2', 'street_marks_3', 'street_marks_4', 'gables_marks') if k in mat_id}

    all_plain_big = np.flatnonzero(plain & (h > 500.0) & (y + h > gnd + 320.0))
    plain_by_chunk = defaultdict(list)
    for i in all_plain_big:
        cx = int(np.clip(mid[i, 0] // 32768.0, 0, 15))
        cz = int(np.clip(mid[i, 1] // 32768.0, 0, 15))
        plain_by_chunk[cx * 16 + cz].append(int(i))

    # Clear all old 0xface / 0xfac0 tags and custom drip tags across all plain facades (idempotent!)
    old_face = ((fac['frame'] >> 16) == 0xface) | ((fac['frame'] >> 16) == 0xfac0)
    fac['frame'][plain & old_face] = 0xffdee8ec
    fac['trim'][plain & ((fac['trim'] >> 28) == 0xA)] = WHITE
    fac['paint'][plain & ((fac['paint'] >> 28) == 0xB)] = WHITE

    # Also track pre-edit facade wall mats & tints so we can repaint matching gable triangles seamlessly
    orig_mat = fac['mats'][:, 0].copy()
    orig_wall = fac['wall'].copy()

    # Keep mask per chunk + gable triangle roof heights per facade + gable triangle vertex links
    chunk_keep = {}
    gable_peak = {}       # fid -> (x_peak_local, y_peak_local)
    gable_verts = defaultdict(list)  # fid -> [(chunk_idx, global_vert_idx)]
    removed_ew = 0
    removed_sm = 0

    for ci, ch in enumerate(chnk):
        m = mesh[ch['mesh']]
        centre = np.array([(ci // 16 + 0.5) * 32768.0, float(head[5]), (ci % 16 + 0.5) * 32768.0])
        st, cnt = int(m['first'][0]), int(m['count'][0])
        if not cnt:
            chunk_keep[ci] = np.ones(0, bool)
            continue
        ids = indx[st:st + cnt].reshape(-1, 3) + int(m['base'])
        p = vert['p'][ids].astype(float) * float(m['scale']) + centre
        tm = vert['m'][ids[:, 2]]
        tn = vert['n'][ids[:, 2]]
        tuv0 = vert['uv'][ids[:, 2], 0]
        tuv1 = vert['uv'][ids[:, 2], 1]
        keep = np.ones(len(ids), bool)

        # Strip old vertical wall decals on street_marks_1..4 / gables_marks AND any prior fit_s_gables2 geometry (tuv1 == 1)
        sm_mask = (np.isin(tm, list(SM_WALL_IDS)) & (np.abs(tn[:, 1].astype(int)) < 50)) | (tuv1 == 1)
        if sm_mask.any():
            keep[sm_mask] = False
            removed_sm += int(sm_mask.sum())

        c_tri = p.mean(1)
        for fid in plain_by_chunk.get(ci, ()):
            rad = w[fid] * 0.5 + 180.0
            delta_c = c_tri[:, [0, 2]] - mid[fid]
            near = (np.abs(delta_c[:, 0]) <= rad) & (np.abs(delta_c[:, 1]) <= rad) & \
                   (c_tri[:, 1] >= y[fid] - 180.0) & (c_tri[:, 1] <= y[fid] + h[fid] + 3500.0)
            cand_k = np.flatnonzero(near)
            if not len(cand_k):
                continue
            pk = p[cand_k]
            delta = pk[:, :, [0, 2]] - a[fid]
            u_v = delta @ d[fid]
            z_v = delta @ n[fid]
            y_v = pk[:, :, 1] - y[fid]

            # A) Detect gable triangles directly above this facade (z ~ 0, y >= h-220, matching wall mat; allow stacked eaves strip!)
            gb = (u_v.min(1) >= -95.0) & (u_v.max(1) <= w[fid] + 95.0) & \
                 (y_v.min(1) >= h[fid] - 220.0) & (y_v.min(1) <= h[fid] + 620.0) & (y_v.max(1) > h[fid] + 60.0) & \
                 (np.abs(z_v).max(1) <= 32.0) & (tn[cand_k, 1] == 0) & np.isin(tm[cand_k], list(WALL_MATS))
            for idx_g in cand_k[gb]:
                # Always record roof-peak geometry for ANY wall-material gable triangle above this facade
                pts_g = p[idx_g]
                top_k = int(np.argmax(pts_g[:, 1]))
                pk_y = float(pts_g[top_k, 1] - y[fid])
                pk_u = float((pts_g[top_k, [0, 2]] - a[fid]) @ d[fid])
                if fid not in gable_peak or pk_y > gable_peak[fid][1]:
                    gable_peak[fid] = (pk_u, pk_y)
                if int(tm[idx_g]) == int(orig_mat[fid]) and int(tuv0[idx_g]) == tint565(int(orig_wall[fid])):
                    for gv in ids[idx_g]:
                        gable_verts[fid].append(int(gv))

            # B) Detect stamped end_wall() triangles (strictly inside [4, w-4], y in [-110, h+15], z_max in [5, 130], uv1==0)
            in_ew = (tuv1[cand_k] == 0) & \
                    (u_v.min(1) >= 4.0) & (u_v.max(1) <= w[fid] - 4.0) & \
                    (y_v.min(1) >= -110.0) & (y_v.max(1) <= h[fid] + 15.0) & \
                    (z_v.min(1) >= -8.0) & (z_v.max(1) <= 130.0) & (z_v.max(1) >= 5.0)
            for k in cand_k[in_ew]:
                if not keep[k]:
                    continue
                m_k, uv0_k = int(tm[k]), int(tuv0[k])
                if ((m_k, uv0_k) in EW_PAIRS) or \
                   (m_k in BRICK_FILLS and uv0_k == 65535) or \
                   (m_k in WALL_MATS and (uv0_k == tint565(int(orig_wall[fid])) or
                                          max(abs(float(tn[k, 0]) * n[fid, 0] + float(tn[k, 2]) * n[fid, 1]) / 127.0,
                                              abs(float(tn[k, 0]) * d[fid, 0] + float(tn[k, 2]) * d[fid, 1]) / 127.0,
                                              abs(float(tn[k, 1])) / 127.0) > 0.94)):
                    keep[k] = False
                    removed_ew += 1
        chunk_keep[ci] = keep

    print(f'Cleaned old regularity: removed {removed_ew} end_wall tris, {removed_sm} old wall decal tris, {int((plain & old_face).sum())} old 0xface tags', flush=True)

    # 3. Survey ALL blank flanks visible to walkers or drivers across the whole town!
    RENDER_MATS = {mat_id[k] for k in ('stucco', 'render_grey', 'pebbledash') if k in mat_id}
    BRICK_MATS = {mat_id[k] for k in ('brick_red', 'brick_stock', 'brick_dark', 'brick_brown', 'brick_orange', 'brick_blue') if k in mat_id}
    RED_BRICK_MATS = {mat_id[k] for k in ('brick_red', 'brick_brown', 'brick_orange') if k in mat_id}

    # First desaturate overly bright/peachy render plain facades town-wide (and match hero overrides by position)
    hero_map = {}
    for label, hu, hv, tol, hmat, hrgb, hstory in HERO_OVERRIDES:
        # Find best matching plain facade near (hu, hv)
        best, bd = None, 1e9
        for i in all_plain_big:
            du, dv = mid[i, 0] / S - hu, mid[i, 1] / S - hv
            dist_b = hypot(du, dv)
            if dist_b < tol and w[i] >= 5.0 * M and dist_b < bd:
                best, bd = int(i), dist_b
        if best is not None:
            hero_map[best] = (label, hmat, hrgb, hstory)

    # Index short stacked plain FACD strips (e.g. 50cm eaves/base strips h <= 500) so repaints & gable flags propagate seamlessly
    short_plain = np.flatnonzero(plain & (h <= 500.0))
    sp_tree = cKDTree(mid[short_plain]) if len(short_plain) else None
    stacked_strips = defaultdict(list)  # main_fid -> [short_strip_fid, ...]
    if sp_tree is not None:
        for i in all_plain_big:
            i = int(i)
            for k_sp in sp_tree.query_ball_point(mid[i], 30.0):
                j = int(short_plain[k_sp])
                if abs(w[j] - w[i]) < 16.0 and float(d[j] @ d[i]) > 0.99:
                    if abs(y[j] - (y[i] + h[i])) < 40.0 or abs((y[j] + h[j]) - y[i]) < 40.0:
                        stacked_strips[i].append(j)

    repainted_facs = 0
    for i in all_plain_big:
        i = int(i)
        if i in world.lock:
            continue
        if i in hero_map:
            _, hmat, hrgb, _ = hero_map[i]
            fac['mats'][i, 0] = mat_id[hmat]
            fac['wall'][i] = hrgb
            repainted_facs += 1
        elif int(fac['mats'][i, 0]) in RENDER_MATS:
            new_col = desaturate_render_wall(int(fac['wall'][i]), int(fac['seed'][i]))
            if new_col != int(fac['wall'][i]):
                fac['wall'][i] = new_col
                repainted_facs += 1
        # Propagate any material/tint change to its matching gable triangle vertices AND stacked eaves/base FACD strips!
        if int(fac['mats'][i, 0]) != int(orig_mat[i]) or int(fac['wall'][i]) != int(orig_wall[i]):
            new_m = int(fac['mats'][i, 0])
            new_t = tint565(int(fac['wall'][i]))
            for gv in gable_verts.get(i, ()):
                vert['m'][gv] = new_m
                vert['uv'][gv, 0] = new_t
            for sj in stacked_strips.get(i, ()):
                fac['mats'][sj, 0] = new_m
                fac['wall'][sj] = fac['wall'][i]

    # Full visibility census of every blank flank seen by walkers or drivers
    flanks = []
    for i in all_plain_big:
        i = int(i)
        if i in world.lock or w[i] < 1.8 * M or h[i] < 1.8 * M:
            continue
        y_lo = max(y[i], gnd[i])
        y_hi = y[i] + h[i]
        if y_hi - y_lo < 1.6 * M:
            continue
        exp, min_d, sw, sd, vmask = world.visibility(a[i], d[i], n[i], w[i], y_lo, y_hi, radius=95.0 * M)
        if exp <= 0.0 and i not in hero_map:
            continue
        if i in hero_map and exp <= 0.0:
            exp, min_d, sw, sd = 0.85, 15.0, True, True
        s1 = world.surface_kind(mid[i] + n[i] * (1.5 * M))
        s4 = world.surface_kind(mid[i] + n[i] * (4.0 * M))
        at_gnd = abs(y[i] - gnd[i]) < 0.75 * M
        # Walker footfall ranking within 40 m (WPNT, Market, High Street, Station, Quay, Bus Stops)
        near_wp = world.wp_tree.query_ball_point(mid[i], 40.0 * M)
        wp_all40 = len(near_wp)
        wp_front40 = 0
        if near_wp:
            vv = world.wp_raw[near_wp] - mid[i]
            wp_front40 = int((vv[:, 0] * n[i, 0] + vv[:, 1] * n[i, 1] > 0.0).sum())
        stops45 = len(world.stop_tree.query_ball_point(mid[i], 45.0 * M)) if world.stop_tree is not None else 0
        hub_tags = []
        for hname, hxy, hrad in (
            ('market', (200.0 * S, 300.0 * S), 70.0 * M),
            ('highst', (222.0 * S, 308.0 * S), 65.0 * M),
            ('station', (330.0 * S, 300.0 * S), 85.0 * M),
            ('quay', (240.0 * S, 245.0 * S), 90.0 * M),
        ):
            if hypot(mid[i, 0] - hxy[0], mid[i, 1] - hxy[1]) < hrad:
                hub_tags.append(hname)
        walk_score = wp_front40 + 0.35 * wp_all40 + 80.0 * len(hub_tags) + 45.0 * stops45
        flanks.append({
            'id': i, 'u': mid[i, 0] / S, 'v': mid[i, 1] / S,
            'w_m': w[i] / M, 'h_m': (y_hi - y_lo) / M, 'full_h_m': h[i] / M,
            'y_lo': y_lo, 'y_hi': y_hi, 'at_gnd': at_gnd,
            'mat': names[int(fac['mats'][i, 0])],
            'is_render': int(fac['mats'][i, 0]) in RENDER_MATS,
            'is_brick': int(fac['mats'][i, 0]) in BRICK_MATS,
            'is_red_brick': int(fac['mats'][i, 0]) in RED_BRICK_MATS,
            'exp': exp, 'min_d': min_d, 'walk': sw, 'drive': sd,
            'wp40': wp_front40, 'wp_all40': wp_all40, 'stops45': stops45,
            'hubs': ','.join(hub_tags), 'walk_score': walk_score,
            'front': f'{s1}/{s4}', 'beside_empty': ('grass' in (s1, s4) or 'gravel' in (s1, s4)),
            'vmask': vmask,
        })

    print(f'Town-wide visible blank flanks (walkers or drivers): {len(flanks)} (repainted/desaturated {repainted_facs})', flush=True)

    # 4. Rank all 248 blank flanks strictly by walker traffic within 40 m + hubs & bus stops!
    flanks.sort(key=lambda r: (-r['walk_score'], -r['wp40'], -r['exp'] * r['w_m']))
    for rk, r in enumerate(flanks, 1):
        r['rank'] = rk

    # Process hero panel-view walls first to reserve their spacing, then walk through ranks 1..N!
    proc_order = [r for r in flanks if r['id'] in hero_map] + [r for r in flanks if r['id'] not in hero_map]

    # Spatial registries
    placed_stories = []                 # (story_cat, mid_xy, n_vec, fid)
    placed_companions = []              # (comp_cat, mid_xy, n_vec, fid)
    ghost_positions = defaultdict(list) # ghost_code(1..10) -> [mid_xy, ...]
    mural_used = set()                  # {'mural_1', 'mural_2', 'mural_3'}
    mural_positions = []
    scar_positions = []
    story_counts = Counter()
    comp_counts = Counter()
    detail_counts = Counter()
    top60_quiet = 0
    storied_total = 0
    storied_with_comp = 0

    def nearby_same_story(cat, p_xy, n_vec, radius_m=80.0, sight_m=120.0):
        for sc, q_xy, qn, _ in placed_stories:
            if sc != cat:
                continue
            dist = hypot(*(p_xy - q_xy))
            if dist < radius_m * M:
                return True
            if dist < sight_m * M and float(n_vec @ qn) > -0.20:
                return True
        return False

    def nearby_same_comp(cat, p_xy, n_vec, radius_m=52.0):
        for cc, q_xy, qn, _ in placed_companions:
            if cc != cat:
                continue
            dist = hypot(*(p_xy - q_xy))
            if dist < radius_m * M and float(n_vec @ qn) > -0.25:
                return True
        return False

    def pick_ghost_code(p_xy, rng):
        # Each ghost_1..10 at most TWICE in town, NEVER within 300 m!
        cands = [k for k in range(1, 11) if len(ghost_positions[k]) < 2]
        rng.shuffle(cands)
        cands.sort(key=lambda k: len(ghost_positions[k]))
        for k in cands:
            if all(hypot(*(p_xy - q)) >= 305.0 * M for q in ghost_positions[k]):
                return k
        return 0

    bank = defaultdict(list)
    audit_by_id = {}

    for fl in proc_order:
        i = fl['id']
        rng = Random(mix32(int(fac['seed'][i]) ^ round(mid[i, 0] * 3 + mid[i, 1] * 7)))
        p_xy = mid[i]
        a_i, d_i, n_i = a[i], d[i], n[i]
        w_i, h_i, y_i = w[i], h[i], y[i]
        gnd_rel = float(gnd[i] - y_i)
        y_g = max(0.0, gnd_rel)
        is_ren, is_brk, is_red = fl['is_render'], fl['is_brick'], fl['is_red_brick']
        wmat = fl['mat']
        wtint = int(fac['wall'][i])
        wb = WallBuilder(bank, (a_i[0], y_i, a_i[1]), d_i, mat_id)
        boxes = world.obstacles_on_wall(a_i, d_i, n_i, w_i, y_i, h_i)
        in_top60 = fl['rank'] <= 60

        def find_clear(rect_w, rect_h, y_center_opts, u_frac_opts, z_depth=160.0, ray_d=3.0 * M, extra_boxes=()):
            all_b = boxes + list(extra_boxes) if extra_boxes else boxes
            for yc in y_center_opts:
                y0, y1 = yc - rect_h * 0.5, yc + rect_h * 0.5
                if y0 < y_g + 40.0 or y1 > h_i - 50.0:
                    continue
                for uf in u_frac_opts:
                    xc = w_i * uf
                    x0, x1 = xc - rect_w * 0.5, xc + rect_w * 0.5
                    if x0 < 95.0 or x1 > w_i - 95.0:
                        continue
                    if world.rect_clear(all_b, a_i, d_i, n_i, y_i, x0, y0, x1, y1, z_depth=z_depth, ray_dist=ray_d):
                        return xc, yc
            return None

        def try_add_companion(story_cat, story_box, pl_top_u):
            """Place ONE small companion on a storied wall (~2/3 of storied walls get one), avoiding overlaps & repeats."""
            s_excl = []
            if story_box is not None:
                su0, sy0, su1, sy1 = story_box
                s_excl.append((su0 - 240.0, sy0 - 240.0, su1 + 240.0, sy1 + 240.0, 'story'))
            all_b = boxes + s_excl
            cands = ['downpipe', 'dish', 'alarm_box', 'tie_plate_pair', 'vent', 'cable', 'lamp_bracket']
            if story_cat == 'bath':
                cands.remove('downpipe')  # bath already has a full-height soil stack
            if not is_brk and not is_ren:
                cands = [c for c in cands if c != 'tie_plate_pair']
            rng.shuffle(cands)
            # Prefer companion types not seen nearby
            cands.sort(key=lambda c: 1 if nearby_same_comp(c, p_xy, n_i, 52.0) else 0)
            for comp in cands:
                if comp == 'downpipe' and fl['at_gnd'] and fl['w_m'] >= 3.2:
                    px_opts = [140.0, w_i - 140.0]
                    rng.shuffle(px_opts)
                    for px in px_opts:
                        if world.rect_clear(all_b, a_i, d_i, n_i, y_i, px - 60, y_g + 40, px + 60, h_i - 55, 85.0, 0.7 * M):
                            add_downpipe(wb, px, y_g, h_i, rng)
                            fac['paint'][i] = merge_paint(fac['paint'][i], pipe_u_frac=px / w_i)
                            return 'downpipe'
                elif comp == 'lamp_bracket' and fl['w_m'] >= 3.5 and fl['h_m'] >= 4.2:
                    spot = find_clear(140.0, 220.0, [y_g + rng.uniform(3.0, 3.8) * M], [0.14, 0.86, 0.22, 0.78], 180.0, 1.5 * M, s_excl)
                    if spot:
                        cx, cy = spot
                        by, bw = add_lamp_bracket(wb, cx, cy, rng)
                        fac['paint'][i] = merge_paint(fac['paint'][i], aux_u_frac=cx / w_i, aux_y_frac=by / h_i, aux_half_w=bw)
                        return 'lamp_bracket'
                elif comp == 'dish' and fl['w_m'] >= 4.0 and fl['h_m'] >= 4.5:
                    dkey = rng.choice(['dish', 'dish_cx'])
                    mname, uv_box, (rw, rh) = atlas_uv[dkey]
                    dw, dh = rw * M, rh * M
                    spot = find_clear(dw, dh, [y_g + rng.uniform(3.8, 5.6) * M, y_g + rng.uniform(6.2, 8.0) * M],
                                      [0.18, 0.82, 0.28, 0.72], 70.0, 2.0 * M, s_excl)
                    if spot:
                        cx, cy = spot
                        wb.decal(cx - dw * 0.5, cy - dh * 0.5, cx + dw * 0.5, cy + dh * 0.5, 16.0, mname, uv_box, ao=0.95)
                        fac['paint'][i] = merge_paint(fac['paint'][i], aux_u_frac=cx / w_i, aux_y_frac=(cy - dh * 0.45) / h_i, aux_half_w=dw * 0.35)
                        return 'dish'
                elif comp == 'alarm_box' and fl['w_m'] >= 3.4 and fl['h_m'] >= 4.0:
                    akey = rng.choice(['alarm_box', 'alarm_box_cx'])
                    mname, uv_box, (rw, rh) = atlas_uv[akey]
                    aw, ah = rw * M, rh * M
                    spot = find_clear(aw, ah, [y_g + rng.uniform(3.4, 4.6) * M], [0.14, 0.86, 0.22, 0.78], 40.0, 1.8 * M, s_excl)
                    if spot:
                        cx, cy = spot
                        wb.decal(cx - aw * 0.5, cy - ah * 0.5, cx + aw * 0.5, cy + ah * 0.5, 12.0, mname, uv_box, ao=0.96)
                        fac['paint'][i] = merge_paint(fac['paint'][i], aux_u_frac=cx / w_i, aux_y_frac=(cy - ah * 0.45) / h_i, aux_half_w=aw * 0.45)
                        return 'alarm_box'
                elif comp == 'tie_plate_pair' and fl['w_m'] >= 5.2 and fl['h_m'] >= 4.8:
                    tkey = rng.choice(['tie_s1', 'tie_s2', 'tie_x1', 'tie_x2'])
                    mname, uv_box, (rw, rh) = atlas_uv[tkey]
                    tw, th = rw * M, rh * M
                    fy = y_g + rng.uniform(3.1, 3.7) * M
                    if fy + th * 0.5 < h_i - 120.0:
                        pair_pts = []
                        for uf in (0.16, 0.84):
                            cx = w_i * uf
                            if world.rect_clear(all_b, a_i, d_i, n_i, y_i, cx - tw, fy - th, cx + tw, fy + th, 30.0, 1.8 * M):
                                pair_pts.append(cx)
                        if len(pair_pts) == 2:
                            for cx in pair_pts:
                                wb.decal(cx - tw * 0.5, fy - th * 0.5, cx + tw * 0.5, fy + th * 0.5, 7.0, mname, uv_box, ao=0.92)
                            return 'tie_plate_pair'
                elif comp == 'vent' and fl['at_gnd'] and fl['w_m'] >= 3.2:
                    fkey = rng.choice(['vent_flue', 'vent_terra', 'vent_iron'])
                    mname, uv_box, (rw, rh) = atlas_uv[fkey]
                    fw, fh = rw * M, rh * M
                    yc = (max(y_g + 95.0, pl_top_u * 0.55) if pl_top_u > 100 else y_g + 120.0) if fkey != 'vent_flue' else y_g + rng.uniform(2.2, 3.0) * M
                    spot = find_clear(fw, fh, [yc], [0.18, 0.82, 0.30, 0.70], 35.0, 1.4 * M, s_excl)
                    if spot:
                        cx, cy = spot
                        wb.decal(cx - fw * 0.5, cy - fh * 0.5, cx + fw * 0.5, cy + fh * 0.5, 22.0 if fkey != 'vent_flue' else 9.0, mname, uv_box, ao=0.95)
                        if fkey == 'vent_flue':
                            fac['paint'][i] = merge_paint(fac['paint'][i], aux_u_frac=cx / w_i, aux_y_frac=(cy - fh * 0.45) / h_i, aux_half_w=fw * 0.45)
                        return 'vent'
                elif comp == 'cable' and fl['at_gnd'] and fl['w_m'] >= 3.4:
                    mname, uv_box, (rw, rh) = atlas_uv['cables']
                    fw, fh = rw * M, rh * M
                    spot = find_clear(fw, fh, [y_g + rng.uniform(2.2, 3.0) * M], [0.18, 0.82, 0.28, 0.72], 35.0, 1.4 * M, s_excl)
                    if spot:
                        cx, cy = spot
                        wb.decal(cx - fw * 0.5, cy - fh * 0.5, cx + fw * 0.5, cy + fh * 0.5, 9.0, mname, uv_box, ao=0.95)
                        fac['paint'][i] = merge_paint(fac['paint'][i], aux_u_frac=cx / w_i, aux_y_frac=(cy - fh * 0.45) / h_i, aux_half_w=fw * 0.35)
                        return 'cable'
            return ''

        # --- HERO PANEL-VIEW OVERRIDES (Views 02, 03, 05-tall, 06, 10) ---
        story = None
        comp = ''
        story_box = None
        pl_top_u = 0.0
        if i in hero_map:
            hlabel, _, _, hstory = hero_map[i]
            if fl['at_gnd']:
                pl_top_u = add_plinth(wb, w_i, a_i, d_i, n_i, y_i, world.at, is_ren, wmat, wtint, rng)
            if hstory == 'hero_02_ghost':
                # View 02: 5.5 m wide faded ghost sign on upper two thirds of visible right-half ochre wall + corner downpipe!
                gcode = 1  # HARGREAVE'S HARBOUR ALES
                gx_m, gy_m, gw_m = 3.75, 4.25, 5.50
                fac['frame'][i] = 0xface0000 | (3 << 8) | gcode
                fac['trim'][i] = pack_trim((gx_m * M) / w_i, (gy_m * M) / h_i, gw_m * M, 3)
                ghost_positions[gcode].append(p_xy)
                px = 140.0
                if world.rect_clear(boxes, a_i, d_i, n_i, y_i, px - 55, y_g + 40, px + 55, h_i - 55, 85.0, 0.7 * M):
                    add_downpipe(wb, px, y_g, h_i, rng)
                    fac['paint'][i] = merge_paint(fac['paint'][i], pipe_u_frac=px / w_i)
                    comp = 'downpipe'
                story = f'ghost_{gcode}:{hlabel}'
                story_counts['ghost'] += 1
                placed_stories.append(('ghost', p_xy, n_i, i))
            elif hstory == 'hero_03_posters':
                # View 03: weathered 3D poster frame with torn bills low down on visible left wall + cast-iron wall lamp bracket!
                cx, cy = 6.55 * M, y_g + 1.68 * M
                sy_s, sw_s = add_poster_frame(wb, atlas_uv, cx, cy, rng, w_m=1.40, h_m=1.04)
                fac['trim'][i] = pack_trim(cx / w_i, sy_s / h_i, sw_s, 1)
                lx, ly = 7.90 * M, y_g + 3.80 * M
                by, bw = add_lamp_bracket(wb, lx, ly, rng)
                fac['paint'][i] = merge_paint(fac['paint'][i], aux_u_frac=lx / w_i, aux_y_frac=by / h_i, aux_half_w=bw)
                comp = 'lamp_bracket'
                story = f'poster_frame:{hlabel}'
                story_counts['poster_frame'] += 1
                placed_stories.append(('poster_frame', p_xy, n_i, i))
            elif hstory == 'hero_06_quiet_pipe':
                # View 06: calm weathered cream gable matching target photo + corner cast-iron downpipe with bracket drips
                px = 140.0
                if world.rect_clear(boxes, a_i, d_i, n_i, y_i, px - 55, y_g + 40, px + 55, h_i - 55, 85.0, 0.7 * M):
                    add_downpipe(wb, px, y_g, h_i, rng)
                    fac['paint'][i] = merge_paint(fac['paint'][i], pipe_u_frac=px / w_i)
                    detail_counts['downpipe'] += 1
                story = f'quiet:{hlabel}'
                story_counts['quiet'] += 1
                if in_top60:
                    top60_quiet += 1
                placed_stories.append(('quiet', p_xy, n_i, i))
            elif hstory == 'hero_06_bg_chimney':
                # View 06 background gable behind the green double-deck bus: stepped 3D chimney breast with terracotta pots!
                cx = w_i * 0.44
                roof_y = h_i
                if i in gable_peak:
                    pk_u, pk_y = gable_peak[i]
                    denom = pk_u if cx <= pk_u else (w_i - pk_u)
                    frac = (cx / max(1.0, denom)) if cx <= pk_u else ((w_i - cx) / max(1.0, denom))
                    roof_y = h_i + max(0.0, pk_y - h_i) * np.clip(frac, 0.0, 1.0)
                sh_y, half_lo = add_chimney_breast(wb, cx, y_g, h_i, roof_y, is_ren, wmat, wtint, rng)
                fac['trim'][i] = pack_trim(cx / w_i, sh_y / h_i, half_lo, 2)
                story = f'chimney:{hlabel}'
                story_counts['chimney'] += 1
                placed_stories.append(('chimney', p_xy, n_i, i))
            elif hstory == 'hero_10_stair_pipe':
                # View 10: one tall leaded landing window + 3D cast-iron downpipe at the unobstructed left edge!
                cx, cy = 6.95 * M, y_g + 4.35 * M
                sy_s, sw_s = add_stair_window(wb, atlas_uv, cx, cy, use_cx=False)
                fac['trim'][i] = pack_trim(cx / w_i, sy_s / h_i, sw_s, 1)
                px = 0.65 * M
                if world.rect_clear(boxes, a_i, d_i, n_i, y_i, px - 55, y_g + 40, px + 55, h_i - 55, 85.0, 0.7 * M):
                    add_downpipe(wb, px, y_g, h_i, rng)
                    fac['paint'][i] = merge_paint(fac['paint'][i], pipe_u_frac=px / w_i)
                    comp = 'downpipe'
                story = f'stair:{hlabel}'
                story_counts['stair'] += 1
                placed_stories.append(('stair', p_xy, n_i, i))
            elif hstory == 'hero_05_chimney':
                # View 05 foreground (chimney_2): real 3D stepped chimney breast with terracotta pots + alarm box companion!
                cx = w_i * 0.56
                sh_y, half_lo = add_chimney_breast(wb, cx, y_g, h_i, h_i, is_ren, wmat, wtint, rng)
                fac['trim'][i] = pack_trim(cx / w_i, sh_y / h_i, half_lo, 2)
                akey = 'alarm_box'
                mname, uv_box, (rw, rh) = atlas_uv[akey]
                aw, ah = rw * M, rh * M
                ax, ay = w_i * 0.18, y_g + 4.3 * M
                wb.decal(ax - aw * 0.5, ay - ah * 0.5, ax + aw * 0.5, ay + ah * 0.5, 12.0, mname, uv_box, ao=0.96)
                fac['paint'][i] = merge_paint(fac['paint'][i], aux_u_frac=ax / w_i, aux_y_frac=(ay - ah * 0.45) / h_i, aux_half_w=aw * 0.45)
                comp = 'alarm_box'
                story = f'chimney:{hlabel}'
                story_counts['chimney'] += 1
                placed_stories.append(('chimney', p_xy, n_i, i))
            elif hstory == 'hero_05_tall_ghost':
                # Tall grey-white stucco block behind View 05 (chimney_2): bold dark-slate faded ghost sign high on upper face + full downpipe!
                gcode = 4  # KINGSMERE STEAM LAUNDRY (bold slate-blue/charcoal shadow lettering readable at 65m!)
                gx_m, gy_m, gw_m = 3.62, 18.20, 6.20
                fac['frame'][i] = 0xface0000 | (3 << 8) | gcode
                fac['trim'][i] = pack_trim((gx_m * M) / w_i, (gy_m * M) / h_i, gw_m * M, 3)
                ghost_positions[gcode].append(p_xy)
                px = 0.42 * M
                add_downpipe(wb, px, y_g, h_i, rng)
                fac['paint'][i] = merge_paint(fac['paint'][i], pipe_u_frac=px / w_i)
                comp = 'downpipe'
                story = f'ghost_{gcode}:{hlabel}'
                story_counts['ghost'] += 1
                placed_stories.append(('ghost', p_xy, n_i, i))
            elif hstory == 'hero_05_tall_stair':
                # Adjoining tall grey-white pebbledash block behind View 05: high landing window + right-edge downpipe!
                cx, cy = 4.65 * M, y_g + 15.2 * M
                sy_s, sw_s = add_stair_window(wb, atlas_uv, cx, cy, use_cx=False)
                fac['trim'][i] = pack_trim(cx / w_i, sy_s / h_i, sw_s, 1)
                px = w_i - 0.45 * M
                add_downpipe(wb, px, y_g, h_i, rng)
                fac['paint'][i] = merge_paint(fac['paint'][i], pipe_u_frac=px / w_i)
                comp = 'downpipe'
                story = f'stair:{hlabel}'
                story_counts['stair'] += 1
                placed_stories.append(('stair', p_xy, n_i, i))
            if not story.startswith('quiet'):
                storied_total += 1
                if comp:
                    storied_with_comp += 1
                    comp_counts[comp] += 1
                    placed_companions.append((comp, p_xy, n_i, i))
            audit_by_id[i] = (fl['rank'], fl['wp40'], i, fl['u'], fl['v'], fl['w_m'], fl['h_m'], wmat, fl['front'], story, comp)
            continue

        # --- STORY SELECTION FOR ALL OTHER VISIBLE BLANK FLANKS (RANKED BY WALKERS WITHIN 40 m) ---
        # A. The 3 Murals (EXACTLY 3 in the whole town, prominent red/orange/brown brick flanks >= 250 m apart!)
        if len(mural_used) < 3 and is_red and fl['at_gnd'] and fl['walk'] and fl['w_m'] >= 6.5 and fl['h_m'] >= 5.5 and fl['min_d'] <= 34.0:
            if all(hypot(*(p_xy - q)) >= 250.0 * M for q in mural_positions):
                for mk in ('mural_1', 'mural_2', 'mural_3'):
                    if mk in mural_used:
                        continue
                    mname, uv_box, (rw, rh) = atlas_uv[mk]
                    scale_m = 1.25 if mk in ('mural_1', 'mural_2') else 1.0
                    mw, mh = rw * scale_m * M, rh * scale_m * M
                    yc_opts = [y_g + (3.6 * M if mk == 'mural_3' else 3.0 * M), y_g + 3.4 * M]
                    spot = find_clear(mw, mh, yc_opts, [0.50, 0.42, 0.58], z_depth=40.0, ray_d=5.0 * M)
                    if spot is not None:
                        cx, cy = spot
                        pl_top_u = add_plinth(wb, w_i, a_i, d_i, n_i, y_i, world.at, False, wmat, wtint, rng)
                        wb.decal(cx - mw * 0.5, cy - mh * 0.5, cx + mw * 0.5, cy + mh * 0.5, 8.0, mname, uv_box, ao=0.97)
                        story_box = (cx - mw * 0.5, cy - mh * 0.5, cx + mw * 0.5, cy + mh * 0.5)
                        mural_used.add(mk)
                        mural_positions.append(p_xy)
                        story = mk
                        story_counts['mural'] += 1
                        placed_stories.append(('mural', p_xy, n_i, i))
                        break

        # B. Demolished-house scar beside an empty grass/gravel plot (brick walls only, up to 10 town-wide, >=155m apart)
        if story is None and is_brk and fl['at_gnd'] and fl['beside_empty'] and len(scar_positions) < 10:
            if fl['w_m'] >= 8.2 and fl['h_m'] >= 6.8 and all(hypot(*(p_xy - q)) >= 155.0 * M for q in scar_positions):
                if not nearby_same_story('scar', p_xy, n_i, 150.0, 180.0):
                    mname, uv_box, (rw, rh) = atlas_uv['wall_scar']
                    sw, sh = rw * M, rh * M
                    y0 = y_g - 10.0
                    y1 = y0 + sh
                    if y1 <= h_i - 40.0:
                        for uf in (0.50, 0.42, 0.58, 0.35, 0.65):
                            cx = w_i * uf
                            x0, x1 = cx - sw * 0.5, cx + sw * 0.5
                            if x0 >= 120.0 and x1 <= w_i - 120.0:
                                if world.rect_clear(boxes, a_i, d_i, n_i, y_i, x0, y0 + 80.0, x1, y1, 45.0, 5.0 * M):
                                    wb.decal(x0, y0, x1, y1, 8.0, mname, uv_box, ao=0.96)
                                    story_box = (x0, y0, x1, y1)
                                    scar_positions.append(p_xy)
                                    story = 'scar'
                                    story_counts['scar'] += 1
                                    placed_stories.append(('scar', p_xy, n_i, i))
                                    break

        # C. Faded Painted Advertisement (ghost_1..10): max 2x each (=20 max town-wide), >= 300 m apart!
        ghost_ok_mat = is_brk or (is_ren and (in_top60 or rng.random() < 0.35))
        if story is None and fl['w_m'] >= 6.0 and fl['h_m'] >= 5.5 and ghost_ok_mat:
            if not nearby_same_story('ghost', p_xy, n_i, 95.0, 130.0) and story_counts['ghost'] < 20:
                gcode = pick_ghost_code(p_xy, rng)
                if gcode > 0:
                    max_h = min(2850.0, h_i * 0.66)
                    min_h = min(1736.0, h_i * 0.58)
                    gw_est = min(w_i * 0.84, max_h * 1.45)
                    gh_est = float(np.clip(gw_est * 0.64, min_h, max_h))
                    gw_est = min(w_i * 0.86, gh_est * 1.52)
                    gy1 = min(h_i - min(220.0, h_i * 0.05), max(gh_est + 950.0, 4300.0))
                    gy0 = gy1 - gh_est
                    gx0, gx1 = 0.5 * (w_i - gw_est), 0.5 * (w_i + gw_est)
                    if gy0 > y_g + 1.3 * M and world.rect_clear(boxes, a_i, d_i, n_i, y_i, gx0, gy0, gx1, gy1, 40.0, 4.5 * M):
                        fac['frame'][i] = 0xface0000 | (3 << 8) | gcode
                        if fl['at_gnd']:
                            pl_top_u = add_plinth(wb, w_i, a_i, d_i, n_i, y_i, world.at, is_ren, wmat, wtint, rng)
                        story_box = (gx0, gy0, gx1, gy1)
                        ghost_positions[gcode].append(p_xy)
                        story = f'ghost_{gcode}'
                        story_counts['ghost'] += 1
                        placed_stories.append(('ghost', p_xy, n_i, i))

        # D. Weighted choice among remaining stories:
        #    Top 60 most-seen walls strongly favour a real story (cap top60_quiet <= 13, strictly <= 15!).
        if story is None:
            dom = is_ren or is_brk
            allow_quiet_early = (not in_top60) or (top60_quiet < 11 and (not dom or fl['w_m'] < 4.5 or rng.random() < 0.14))
            q_wt = (0.12 if in_top60 else (0.36 if is_ren else (0.30 if is_brk else 0.72))) if allow_quiet_early else 0.0
            pool = [
                ('quiet', q_wt),
                ('chimney', 0.28 if dom else 0.18),
                ('bath', 0.16 if dom else 0.12),
                ('stair', 0.15 if dom else 0.14),
                ('ivy', 0.16 if (fl['at_gnd'] and dom) else (0.08 if fl['at_gnd'] else 0.0)),
                ('bricked', 0.11 if is_brk else 0.0),
                ('poster_frame', 0.10 if (fl['at_gnd'] and fl['walk'] and fl['min_d'] <= 26.0 and story_counts['poster_frame'] < 9) else 0.0),
            ]
            choices = []
            rem = list(pool)
            while rem:
                tot = sum(wt for _, wt in rem)
                if tot <= 0:
                    break
                pick_v = rng.uniform(0, tot)
                acc = 0.0
                for idx_r, (nm_r, wt_r) in enumerate(rem):
                    acc += wt_r
                    if pick_v <= acc or idx_r == len(rem) - 1:
                        if wt_r > 0:
                            choices.append(nm_r)
                        rem.pop(idx_r)
                        break

            # Try strict spacing first; for top-60 walls approaching the quiet cap, allow tighter cross-street spacing
            # while STILL guaranteeing never two alike in the same sightline!
            passes = [(70.0, 105.0)]
            if in_top60:
                passes.append((36.0, 62.0))

            for rad_m, sight_m in passes:
                if story is not None:
                    break
                for cand_s in choices:
                    if cand_s == 'quiet':
                        if rad_m >= 60.0 and allow_quiet_early:
                            story = 'quiet'
                            break
                        continue
                    if nearby_same_story(cand_s, p_xy, n_i, rad_m, sight_m):
                        continue

                    if cand_s == 'chimney' and fl['w_m'] >= 4.0 and fl['h_m'] >= 4.6:
                        u_opts = [0.34, 0.66, 0.28, 0.72] if i in gable_peak else [0.50, 0.36, 0.64, 0.26, 0.74]
                        rng.shuffle(u_opts)
                        y_bot_c = y_g if fl['at_gnd'] else 0.0
                        for uf in u_opts:
                            cx = w_i * uf
                            if cx < 520.0 or cx > w_i - 520.0:
                                continue
                            if world.rect_clear(boxes, a_i, d_i, n_i, y_i, cx - 450.0, y_bot_c + 40.0, cx + 450.0, h_i - 55.0, 140.0, 2.0 * M):
                                roof_y = h_i
                                if i in gable_peak:
                                    pk_u, pk_y = gable_peak[i]
                                    denom = pk_u if cx <= pk_u else (w_i - pk_u)
                                    frac = (cx / max(1.0, denom)) if cx <= pk_u else ((w_i - cx) / max(1.0, denom))
                                    roof_y = h_i + max(0.0, pk_y - h_i) * np.clip(frac, 0.0, 1.0)
                                if fl['at_gnd']:
                                    pl_top_u = add_plinth(wb, w_i, a_i, d_i, n_i, y_i, world.at, is_ren, wmat, wtint, rng,
                                                          skip_spans=[(cx - 460.0, cx + 460.0)])
                                sh_y, half_lo = add_chimney_breast(wb, cx, y_bot_c, h_i, roof_y, is_ren, wmat, wtint, rng)
                                fac['trim'][i] = pack_trim(cx / w_i, sh_y / h_i, half_lo, 2)
                                story_box = (cx - half_lo - 40.0, y_bot_c, cx + half_lo + 40.0, h_i)
                                story = 'chimney'
                                story_counts['chimney'] += 1
                                placed_stories.append(('chimney', p_xy, n_i, i))
                                break

                    elif cand_s == 'ivy' and fl['at_gnd'] and fl['w_m'] >= 3.6 and fl['h_m'] >= 4.0 and 'road' not in fl['front'].split('/')[0]:
                        ivy_kind = rng.choice([1, 1, 2, 2, 3])
                        pos_k = rng.choice([0, 1, 2]) if ivy_kind != 2 else 0
                        h_k = rng.randint(4, 13)
                        high_est = min(h_i * 0.90, 1350.0 + h_k * 125.0)
                        wi_est = min(w_i * 0.74, high_est * (1.10 if ivy_kind == 1 else 0.76))
                        x0 = 0.0 if pos_k == 0 else (0.5 * (w_i - wi_est) if pos_k == 1 else w_i - wi_est)
                        if world.rect_clear(boxes, a_i, d_i, n_i, y_i, x0 + 60.0, y_g + 80.0,
                                            x0 + wi_est - 60.0, min(h_i - 80.0, high_est), 35.0, 2.2 * M):
                            fac['frame'][i] = 0xface0000 | (h_k << 10) | (pos_k << 8) | (ivy_kind << 6)
                            story_box = (x0, y_g, x0 + wi_est, min(h_i, high_est))
                            story = f'ivy_{ivy_kind}'
                            story_counts['ivy'] += 1
                            placed_stories.append(('ivy', p_xy, n_i, i))

                    elif cand_s == 'bath' and fl['w_m'] >= 3.5 and fl['h_m'] >= 4.4:
                        use_cx = rng.random() < 0.35
                        key = 'window_bath_cx' if use_cx else 'window_bath'
                        _, _, (rw, rh) = atlas_uv[key]
                        yc_opts = [y_g + rng.uniform(3.3, 4.1) * M, y_g + rng.uniform(5.8, 6.7) * M]
                        u_opts = [0.30, 0.70, 0.40, 0.60]
                        rng.shuffle(u_opts)
                        spot = find_clear(rw * M + 420.0, rh * M + 220.0, yc_opts, u_opts, z_depth=90.0, ray_d=2.2 * M)
                        if spot is not None:
                            cx, cy = spot
                            if fl['at_gnd']:
                                pl_top_u = add_plinth(wb, w_i, a_i, d_i, n_i, y_i, world.at, is_ren, wmat, wtint, rng)
                            sy_s, sw_s, px_s = add_bath_with_pipe(wb, atlas_uv, cx, cy, y_g, h_i, w_i, rng, use_cx=use_cx)
                            fac['trim'][i] = pack_trim(cx / w_i, sy_s / h_i, sw_s, 1)
                            fac['paint'][i] = merge_paint(fac['paint'][i], pipe_u_frac=px_s / w_i)
                            story_box = (min(cx - rw * M * 0.5, px_s - 60.0), y_g, max(cx + rw * M * 0.5, px_s + 60.0), cy + rh * M * 0.5 + 300.0)
                            story = 'bath'
                            story_counts['bath'] += 1
                            placed_stories.append(('bath', p_xy, n_i, i))

                    elif cand_s == 'stair' and fl['w_m'] >= 3.2 and fl['h_m'] >= 4.6:
                        use_cx = rng.random() < 0.35
                        key = 'window_stair_cx' if use_cx else 'window_stair'
                        _, _, (rw, rh) = atlas_uv[key]
                        yc_opts = [y_g + rng.uniform(2.6, 3.4) * M, y_g + rng.uniform(4.8, 5.8) * M]
                        u_opts = [0.35, 0.65, 0.50]
                        rng.shuffle(u_opts)
                        spot = find_clear(rw * M + 120.0, rh * M + 120.0, yc_opts, u_opts, z_depth=60.0, ray_d=2.2 * M)
                        if spot is not None:
                            cx, cy = spot
                            if fl['at_gnd']:
                                pl_top_u = add_plinth(wb, w_i, a_i, d_i, n_i, y_i, world.at, is_ren, wmat, wtint, rng)
                            sy_s, sw_s = add_stair_window(wb, atlas_uv, cx, cy, use_cx=use_cx)
                            fac['trim'][i] = pack_trim(cx / w_i, sy_s / h_i, sw_s, 1)
                            story_box = (cx - rw * M * 0.5, cy - rh * M * 0.5, cx + rw * M * 0.5, cy + rh * M * 0.5)
                            story = 'stair'
                            story_counts['stair'] += 1
                            placed_stories.append(('stair', p_xy, n_i, i))

                    elif cand_s == 'bricked' and is_brk and fl['w_m'] >= 3.8 and fl['h_m'] >= 4.4:
                        var = rng.choice([1, 2])
                        key = f'window_bricked_{var}'
                        _, _, (rw, rh) = atlas_uv[key]
                        yc_opts = [y_g + rng.uniform(3.4, 4.3) * M, y_g + rng.uniform(1.8, 2.3) * M]
                        u_opts = [0.35, 0.65, 0.50]
                        rng.shuffle(u_opts)
                        spot = find_clear(rw * M + 100.0, rh * M + 100.0, yc_opts, u_opts, z_depth=55.0, ray_d=2.2 * M)
                        if spot is not None:
                            cx, cy = spot
                            if fl['at_gnd']:
                                pl_top_u = add_plinth(wb, w_i, a_i, d_i, n_i, y_i, world.at, False, wmat, wtint, rng)
                            sy_s, sw_s = add_bricked_window(wb, atlas_uv, cx, cy, variant=var)
                            fac['trim'][i] = pack_trim(cx / w_i, sy_s / h_i, sw_s, 1)
                            story_box = (cx - rw * M * 0.5, cy - rh * M * 0.5, cx + rw * M * 0.5, cy + rh * M * 0.5)
                            story = f'bricked_{var}'
                            story_counts['bricked'] += 1
                            placed_stories.append(('bricked', p_xy, n_i, i))

                    elif cand_s == 'poster_frame' and fl['at_gnd'] and fl['w_m'] >= 3.6 and fl['h_m'] >= 3.5:
                        pw_m, ph_m = rng.uniform(1.22, 1.48), rng.uniform(0.92, 1.08)
                        spot = find_clear(pw_m * M + 80.0, ph_m * M + 80.0, [y_g + rng.uniform(1.45, 1.78) * M],
                                          [0.28, 0.72, 0.50], z_depth=50.0, ray_d=2.0 * M)
                        if spot is not None:
                            cx, cy = spot
                            pl_top_u = add_plinth(wb, w_i, a_i, d_i, n_i, y_i, world.at, is_ren, wmat, wtint, rng)
                            sy_s, sw_s = add_poster_frame(wb, atlas_uv, cx, cy, rng, w_m=pw_m, h_m=ph_m)
                            fac['trim'][i] = pack_trim(cx / w_i, sy_s / h_i, sw_s, 1)
                            story_box = (cx - pw_m * M * 0.5, cy - ph_m * M * 0.5, cx + pw_m * M * 0.5, cy + ph_m * M * 0.5)
                            story = 'poster_frame'
                            story_counts['poster_frame'] += 1
                            placed_stories.append(('poster_frame', p_xy, n_i, i))

                    if story is not None:
                        break

        # If this wall received a real story, give ~two-thirds of stories ONE small companion!
        if story is not None and story != 'quiet':
            storied_total += 1
            base_cat = story.split('_')[0]
            if rng.random() < 0.67:
                comp = try_add_companion(base_cat, story_box, pl_top_u)
                if comp:
                    storied_with_comp += 1
                    comp_counts[comp] += 1
                    placed_companions.append((comp, p_xy, n_i, i))
        else:
            story = 'quiet'
            story_counts['quiet'] += 1
            if in_top60:
                top60_quiet += 1
            placed_stories.append(('quiet', p_xy, n_i, i))
            pl_top = 0.0
            if fl['at_gnd'] and fl['w_m'] >= 2.6:
                pl_top = add_plinth(wb, w_i, a_i, d_i, n_i, y_i, world.at, is_ren, wmat, wtint, rng)
            # Quiet walls stay calm weathered render/brick + 40 cm plinth; some carry ONE small incidental detail
            inc = rng.random()
            if inc < 0.24 and fl['at_gnd'] and fl['w_m'] >= 3.2:
                px = 140.0 if rng.random() < 0.5 else w_i - 140.0
                if world.rect_clear(boxes, a_i, d_i, n_i, y_i, px - 55, y_g + 40, px + 55, h_i - 55, 85.0, 0.7 * M):
                    add_downpipe(wb, px, y_g, h_i, rng)
                    fac['paint'][i] = merge_paint(fac['paint'][i], pipe_u_frac=px / w_i)
                    detail_counts['downpipe'] += 1
            elif inc < 0.32 and fl['w_m'] >= 3.5 and fl['h_m'] >= 4.2:
                spot = find_clear(140.0, 220.0, [y_g + rng.uniform(3.0, 3.8) * M], [0.16, 0.84], 180.0, 1.5 * M)
                if spot:
                    cx, cy = spot
                    by, bw = add_lamp_bracket(wb, cx, cy, rng)
                    fac['paint'][i] = merge_paint(fac['paint'][i], aux_u_frac=cx / w_i, aux_y_frac=by / h_i, aux_half_w=bw)
                    detail_counts['lamp_bracket'] += 1
            elif inc < 0.40 and is_brk and fl['w_m'] >= 4.5 and fl['h_m'] >= 4.5:
                tkey = rng.choice(['tie_s1', 'tie_s2', 'tie_x1', 'tie_x2'])
                mname, uv_box, (rw, rh) = atlas_uv[tkey]
                tw, th = rw * M, rh * M
                fy = y_g + rng.uniform(3.1, 3.6) * M
                u_list = [0.22, 0.78] if rng.random() < 0.6 else [rng.choice([0.28, 0.72])]
                for uf in u_list:
                    cx = w_i * uf
                    if fy + th * 0.5 < h_i - 100 and world.rect_clear(boxes, a_i, d_i, n_i, y_i, cx - tw, fy - th, cx + tw, fy + th, 30.0, 2.0 * M):
                        wb.decal(cx - tw * 0.5, fy - th * 0.5, cx + tw * 0.5, fy + th * 0.5, 7.0, mname, uv_box, ao=0.92)
                        detail_counts['tie_plate'] += 1
            elif inc < 0.48 and fl['w_m'] >= 4.0 and fl['h_m'] >= 4.5:
                dkey = rng.choice(['dish', 'dish_cx'])
                mname, uv_box, (rw, rh) = atlas_uv[dkey]
                dw, dh = rw * M, rh * M
                spot = find_clear(dw, dh, [y_g + rng.uniform(3.6, 5.2) * M], [0.22, 0.78, 0.32, 0.68], 70.0, 2.5 * M)
                if spot:
                    cx, cy = spot
                    wb.decal(cx - dw * 0.5, cy - dh * 0.5, cx + dw * 0.5, cy + dh * 0.5, 16.0, mname, uv_box, ao=0.95)
                    fac['paint'][i] = merge_paint(fac['paint'][i], aux_u_frac=cx / w_i, aux_y_frac=(cy - dh * 0.45) / h_i, aux_half_w=dw * 0.35)
                    detail_counts['dish'] += 1
            elif inc < 0.56 and fl['w_m'] >= 3.5 and fl['h_m'] >= 4.0:
                akey = rng.choice(['alarm_box', 'alarm_box_cx'])
                mname, uv_box, (rw, rh) = atlas_uv[akey]
                aw, ah = rw * M, rh * M
                spot = find_clear(aw, ah, [y_g + rng.uniform(3.4, 4.4) * M], [0.16, 0.84], 40.0, 2.0 * M)
                if spot:
                    cx, cy = spot
                    wb.decal(cx - aw * 0.5, cy - ah * 0.5, cx + aw * 0.5, cy + ah * 0.5, 12.0, mname, uv_box, ao=0.96)
                    fac['paint'][i] = merge_paint(fac['paint'][i], aux_u_frac=cx / w_i, aux_y_frac=(cy - ah * 0.45) / h_i, aux_half_w=aw * 0.45)
                    detail_counts['alarm_box'] += 1
            elif inc < 0.64 and fl['at_gnd'] and fl['w_m'] >= 3.5:
                fkey = rng.choice(['cables', 'vent_flue', 'vent_terra', 'vent_iron', 'bib_tap'])
                mname, uv_box, (rw, rh) = atlas_uv[fkey]
                fw, fh = rw * M, rh * M
                if fkey in ('vent_terra', 'vent_iron'):
                    yc = max(y_g + 95.0, pl_top * 0.55) if pl_top > 100 else y_g + 120.0
                elif fkey == 'bib_tap':
                    yc = y_g + 0.65 * M
                else:
                    yc = y_g + rng.uniform(2.1, 2.8) * M
                spot = find_clear(fw, fh, [yc], [0.22, 0.78, 0.35, 0.65], 35.0, 1.5 * M)
                if spot:
                    cx, cy = spot
                    wb.decal(cx - fw * 0.5, cy - fh * 0.5, cx + fw * 0.5, cy + fh * 0.5, 22.0 if fkey in ('vent_terra', 'vent_iron') else 9.0, mname, uv_box, ao=0.95)
                    detail_counts[fkey] += 1
            elif inc < 0.72 and is_red and fl['w_m'] >= 5.5 and fl['h_m'] >= 4.5:
                bkey = rng.choice(['render_patch', 'soot_top_brick', 'damp_foot_brick', 'graffiti_brick'])
                mname, uv_box, (rw, rh) = atlas_uv[bkey]
                bw, bh = rw * M, rh * M
                if bkey == 'soot_top_brick':
                    yc_o = [h_i - bh * 0.5 - 15.0]
                elif bkey == 'damp_foot_brick':
                    yc_o = [y_g + bh * 0.5 - 5.0]
                elif bkey == 'graffiti_brick':
                    yc_o = [y_g + 1.35 * M]
                else:
                    yc_o = [y_g + rng.uniform(2.2, 3.6) * M]
                spot = find_clear(bw, bh, yc_o, [0.50, 0.36, 0.64], 25.0, 2.0 * M)
                if spot:
                    cx, cy = spot
                    wb.decal(cx - bw * 0.5, cy - bh * 0.5, cx + bw * 0.5, cy + bh * 0.5, 6.0, mname, uv_box, ao=0.95)
                    detail_counts[bkey] += 1

        audit_by_id[i] = (fl['rank'], fl['wp40'], i, fl['u'], fl['v'], fl['w_m'], fl['h_m'], wmat, fl['front'], story, comp)

    audit_rows = [audit_by_id[r['id']] for r in flanks]

    # Flag ALL plain facades (and their stacked eaves strips) that carry a gable triangle above them
    # so front_fs skips flat-parapet coping soot streaks right across the middle of a gabled wall!
    for fid_g in gable_peak:
        if (int(fac['frame'][fid_g]) >> 16) == 0xface:
            fac['frame'][fid_g] = int(fac['frame'][fid_g]) | 0x4000
        else:
            fac['frame'][fid_g] = 0xfac04000
        for sj in stacked_strips.get(fid_g, ()):
            fac['frame'][sj] = 0xfac04000

    # 5. Rebuild chunk INDX and append new VERT cleanly (preserving all existing VERT & prop indices!)
    v_parts = [vert.tobytes()]
    i_parts = [indx.tobytes()]
    nv = len(vert)
    ni = len(indx)
    added_tris = 0

    for ci, ch in enumerate(chnk):
        m = mesh[ch['mesh']]
        keep = chunk_keep[ci]
        rows = bank.get(ci, ())
        if keep.all() and not rows:
            continue
        centre = np.array([(ci // 16 + 0.5) * 32768.0, float(head[5]), (ci % 16 + 0.5) * 32768.0])
        if rows:
            new_v, new_t = pack_bank_rows(rows, centre)
            new_t = new_t + np.uint32(nv - int(m['base']))
            v_parts.append(new_v.tobytes())
            nv += len(new_v)
            added_tris += len(new_t) // 3
            p_new = new_v['p'].astype(float) * float(m['scale']) + centre
            ch['r'] = max(float(ch['r']), float(np.linalg.norm(p_new - ch['c'], axis=1).max()) + 4.0)
            ch['low'] = min(float(ch['low']), float(p_new[:, 1].min()))
            ch['high'] = max(float(ch['high']), float(p_new[:, 1].max()))
            m['r'] = max(float(m['r']), float(np.linalg.norm(p_new - centre - m['c'], axis=1).max()) + 4.0)
        else:
            new_t = np.zeros(0, '<u4')

        spans = {}
        for lod in range(3):
            st, cnt = int(m['first'][lod]), int(m['count'][lod])
            if (st, cnt) not in spans:
                orig_t = indx[st:st + cnt].reshape(-1, 3)
                kept_t = orig_t[keep].ravel() if len(orig_t) == len(keep) else orig_t.ravel()
                comb = np.concatenate([kept_t, new_t]).astype('<u4')
                spans[st, cnt] = (ni, len(comb))
                i_parts.append(comb.tobytes())
                ni += len(comb)
            m['first'][lod], m['count'][lod] = spans[st, cnt]

    sec[b'VERT'] = b''.join(v_parts)
    sec[b'INDX'] = b''.join(i_parts)
    sec[b'MESH'] = mesh.tobytes()
    sec[b'CHNK'] = chnk.tobytes()
    sec[b'FACD'] = fac.tobytes()

    save_trc(new / 'city.trc', head, order, sec)

    print(f'Stories assigned ({len(flanks)} visible flanks): {dict(story_counts)}', flush=True)
    print(f'Top-60 walker-ranked flanks: {60 - top60_quiet} storied, {top60_quiet} quiet (budget <= 15)', flush=True)
    comp_pct = 100.0 * storied_with_comp / max(1, storied_total)
    print(f'Story companions: {storied_with_comp}/{storied_total} ({comp_pct:.1f}%, target ~67%): {dict(comp_counts)}', flush=True)
    print(f'Quiet incidental details: {dict(detail_counts)}', flush=True)
    print(f'Murals placed ({len(mural_used)}): {sorted(mural_used)}, Scars placed: {len(scar_positions)}, '
          f'Ghost signs: {sum(len(v) for v in ghost_positions.values())} ({len(ghost_positions)}/10 distinct)', flush=True)
    print(f'Geometry delta: -{removed_ew + removed_sm} old tris, +{added_tris} new tris', flush=True)

    if os.getenv('GABLES_AUDIT'):
        apath = Path(os.environ['GABLES_AUDIT'])
        apath.parent.mkdir(parents=True, exist_ok=True)
        lines = ['rank\twp40\tfac_id\tu\tv\tw_m\th_m\tmaterial\tfront\tstory\tcompanion']
        for row in audit_rows:
            lines.append('%d\t%d\t%d\t%.2f\t%.2f\t%.1f\t%.1f\t%s\t%s\t%s\t%s' % row)
        apath.write_text('\n'.join(lines) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main(*sys.argv[1:3])
