"""Photographic foliage, deeply furrowed English bark, and 1.2m tree-pit/litter textures for fit_s_trees2.py."""
import math
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.ndimage import binary_closing, binary_dilation, binary_fill_holes, distance_transform_edt, gaussian_filter
from scipy.spatial import cKDTree

N = 1024
HALF = N // 2
ART_OBJ = Path(r'build\street\job_s_cx_objects\art')
ART_GND = Path(r'build\street\job_s_cx_ground\art')

# Quad layout in leaves (u0, v0, u1, v1) with v upwards (matches trees.CELLS & city_shaders.h):
# TL: lime (oval), TR: plane/sycamore (lobed), BL: birch/willow (bough), BR: cherry/hawthorn blossom+green (small)
LEAF_CELLS = dict(
    lime=(0.0, 0.5, 0.5, 1.0),
    plane=(0.5, 0.5, 1.0, 1.0),
    birch=(0.0, 0.0, 0.5, 0.5),
    blossom=(0.5, 0.0, 1.0, 0.5),
)


def _bleed_rgb(rgb, alpha, thresh=0.35):
    """Bleed solid leaf/petal colour outward into transparent pixels before mip generation."""
    solid = alpha > thresh
    if not solid.any() or solid.all():
        return rgb
    idx = distance_transform_edt(~solid, return_distances=False, return_indices=True)
    return rgb[tuple(idx)]


def _voronoi_leaf_ids(size, n_pts, seed):
    """Smooth leaf-sized Voronoi cells for per-leaf autumn turn and winter fall."""
    g = np.random.default_rng(seed)
    pts = g.uniform(0, size, (n_pts, 2))
    yy, xx = np.mgrid[:size, :size]
    _, idx = cKDTree(pts).query(np.column_stack([xx.ravel(), yy.ravel()]))
    idx = idx.reshape(size, size)
    fall = g.random(n_pts).astype(np.float32)[idx]
    turn = g.random(n_pts).astype(np.float32)[idx]
    return fall, turn


def _orient_twig(im, rot_deg, scale=1.0, flip_x=False):
    """Rotate botanical twig so its bottom-left stem points straight up and return cropped RGBA."""
    if flip_x:
        im = im.transpose(Image.FLIP_LEFT_RIGHT)
        rot_deg = -rot_deg
    rot = im.rotate(rot_deg, resample=Image.BICUBIC, expand=True)
    bbox = rot.getbbox()
    if bbox:
        rot = rot.crop(bbox)
    if scale != 1.0:
        rot = rot.resize((max(4, int(round(rot.width * scale))), max(4, int(round(rot.height * scale)))), Image.LANCZOS)
    return rot


def _place_on_canvas(canvas, sprig, cx, bottom_y, margin=8):
    """Paste sprig with its bottom stalk anchored cleanly at (cx, bottom_y)."""
    w, h = canvas.size
    a = np.asarray(sprig.getchannel('A'))
    bot = a[int(a.shape[0] * 0.88):, :]
    xs = np.nonzero(bot > 100)[1]
    stalk_x = float(xs.mean()) if len(xs) else sprig.width * 0.5
    max_w, max_h = w - 2 * margin, bottom_y - margin
    fit = min(1.0, max_w / max(sprig.width, 1), max_h / max(sprig.height, 1))
    if fit < 0.999:
        sprig = sprig.resize((max(4, int(round(sprig.width * fit))), max(4, int(round(sprig.height * fit)))), Image.LANCZOS)
        stalk_x *= fit
    px = int(round(cx - stalk_x))
    py = int(round(bottom_y - sprig.height))
    px = max(margin, min(w - margin - sprig.width, px))
    py = max(margin, min(h - margin - sprig.height, py))
    canvas.alpha_composite(sprig, (px, py))


def _segment_twig(rgb, alpha):
    """Identify woody brown/grey twigs and branches (shape.b)."""
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    g_ex = g - np.maximum(r, b)
    bright = np.maximum(r, np.maximum(g, b))
    raw = (alpha > 0.45) & (g_ex < 0.018) & (bright < 0.56) & ((r >= g * 0.90) | (bright < 0.34))
    cleaned = binary_closing(raw, iterations=1) & (alpha > 0.35) & (g_ex < 0.03)
    return cleaned.astype(np.float32)


def _segment_blossom(rgb, alpha):
    """Identify white petals, pink buds, and enclosed flower centres on hawthorn blossom (shape.a)."""
    h, w = alpha.shape
    yy = np.arange(h)[:, None]
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    g_ex = g - np.maximum(r, b)
    bright = np.maximum(r, np.maximum(g, b))
    low_c = np.minimum(r, np.minimum(g, b))
    # Pure white/ivory petals (high brightness, high blue, NOT brown wood!)
    white_pet = (alpha > 0.42) & (bright > 0.58) & (b > 0.42) & (g_ex < 0.04) & ((r - b) < 0.22)
    # Pink buds (distinct pink hue with high R and decent B, NOT woody brown stems at bottom!)
    pink_bud = (alpha > 0.42) & (r > g + 0.020) & (r > 0.50) & (b > 0.36) & (g_ex < 0.015) & (low_c > 0.30)
    core = (white_pet | pink_bud) & (yy < int(h * 0.84))
    mask = binary_closing(core, iterations=2)
    mask = binary_fill_holes(mask)
    green_leaf = (g_ex > 0.05) & (b < 0.32)
    wood_stem = (r > b + 0.14) & (bright < 0.54) & (g_ex < 0.02)
    mask = binary_dilation(mask, iterations=1) & (alpha > 0.35) & (~green_leaf) & (~wood_stem) & (yy < int(h * 0.86))
    return mask.astype(np.float32)


def _build_leaf_cell(kind, size=HALF):
    """Build one 512x512 leaf cell -> (rgba_colour, rgba_shape) float32 in [0, 1]."""
    canvas = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    bot = size - 6
    if kind == 'lime':
        src = Image.open(ART_OBJ / 'twig_lime.png').convert('RGBA')
        s1 = _orient_twig(src, rot_deg=41, scale=0.45, flip_x=False)
        s2 = _orient_twig(src, rot_deg=52, scale=0.31, flip_x=True)
        _place_on_canvas(canvas, s2, size * 0.48, bot - 4, margin=8)
        _place_on_canvas(canvas, s1, size * 0.51, bot, margin=8)
        grade = np.array([0.76, 0.81, 0.70], np.float32)
        seed = 101
    elif kind == 'plane':
        src = Image.open(ART_OBJ / 'twig_plane.png').convert('RGBA')
        s1 = _orient_twig(src, rot_deg=42, scale=0.45, flip_x=False)
        s2 = _orient_twig(src, rot_deg=50, scale=0.29, flip_x=True)
        _place_on_canvas(canvas, s2, size * 0.48, bot - 4, margin=8)
        _place_on_canvas(canvas, s1, size * 0.51, bot, margin=8)
        grade = np.array([0.74, 0.80, 0.67], np.float32)
        seed = 202
    elif kind == 'birch':
        src = Image.open(ART_OBJ / 'twig_birch.png').convert('RGBA')
        s1 = _orient_twig(src, rot_deg=39, scale=0.45, flip_x=False)
        s2 = _orient_twig(src, rot_deg=44, scale=0.36, flip_x=True)
        _place_on_canvas(canvas, s2, size * 0.48, bot - 4, margin=8)
        _place_on_canvas(canvas, s1, size * 0.52, bot, margin=8)
        grade = np.array([0.78, 0.83, 0.69], np.float32)
        seed = 303
    elif kind == 'blossom':
        haw = Image.open(ART_OBJ / 'twig_hawthorn_blossom.png').convert('RGBA')
        lime = Image.open(ART_OBJ / 'twig_lime.png').convert('RGBA')
        # Lush olive-green leaf bed underneath so cherry & hawthorn stay airy in May and full dark green in July/Oct
        g1 = _orient_twig(lime, rot_deg=44, scale=0.42, flip_x=True)
        ga = np.asarray(g1, np.float32) / 255.0
        ga[..., :3] *= np.array([0.70, 0.78, 0.62], np.float32)
        g1 = Image.fromarray((np.clip(ga, 0, 1) * 255).astype(np.uint8), 'RGBA')
        _place_on_canvas(canvas, g1, size * 0.50, bot - 2, margin=10)
        # Two crisp overlapping hawthorn blossom boughs
        b2 = _orient_twig(haw, rot_deg=47, scale=0.38, flip_x=True)
        b1 = _orient_twig(haw, rot_deg=40, scale=0.44, flip_x=False)
        _place_on_canvas(canvas, b2, size * 0.48, bot - 4, margin=8)
        _place_on_canvas(canvas, b1, size * 0.52, bot, margin=8)
        # Layer airy photographic blossom clusters on top (allowing olive leaves & sky to peek through like 06_corner_target)
        from scipy.ndimage import binary_opening
        haw_arr = np.asarray(haw, np.float32) / 255.0
        haw_blos = binary_opening(_segment_blossom(haw_arr[..., :3], haw_arr[..., 3]) > 0.5, iterations=2)
        blos_only = haw_arr.copy()
        blos_only[..., 3] = np.where(haw_blos, haw_arr[..., 3], 0.0)
        blos_im = Image.fromarray((np.clip(blos_only, 0, 1) * 255).astype(np.uint8), 'RGBA')
        for rot_d, sc_b, cx_f, by_off, fx in (
            (18, 0.39, 0.52, 28, False),
            (60, 0.36, 0.46, 42, True),
            (-12, 0.33, 0.50, 66, False),
        ):
            bf = _orient_twig(blos_im, rot_deg=rot_d, scale=sc_b, flip_x=fx)
            _place_on_canvas(canvas, bf, size * cx_f, bot - by_off, margin=10)
        grade = np.array([0.78, 0.82, 0.72], np.float32)
        seed = 404
    else:
        raise ValueError(kind)

    arr = np.asarray(canvas, np.float32) / 255.0
    rgb, alpha = arr[..., :3], arr[..., 3]
    twig = _segment_twig(rgb, alpha)
    blossom = _segment_blossom(rgb, alpha) if kind == 'blossom' else np.zeros((size, size), np.float32)
    twig = np.where(blossom > 0.5, 0.0, twig)
    if kind == 'blossom':
        rgb = np.where(blossom[..., None] > 0.5, np.clip(rgb * np.array([1.02, 1.00, 0.98], np.float32), 0, 1), rgb * grade)
    else:
        rgb = rgb * grade
    rgb = np.where(twig[..., None] > 0.5, rgb * 0.76, rgb)

    # Clear strict 6px border gutter so bilinear filtering never bleeds across cells
    g = 6
    alpha[:g, :] = alpha[-g:, :] = alpha[:, :g] = alpha[:, -g:] = 0.0
    twig[:g, :] = twig[-g:, :] = twig[:, :g] = twig[:, -g:] = 0.0
    blossom[:g, :] = blossom[-g:, :] = blossom[:, :g] = blossom[:, -g:] = 0.0

    rgb_bled = _bleed_rgb(rgb, alpha, thresh=0.35)
    fall, turn = _voronoi_leaf_ids(size, 220, seed)
    solid = alpha > 0.45
    if solid.any() and not solid.all():
        idx = distance_transform_edt(~solid, return_distances=False, return_indices=True)
        fall = fall[tuple(idx)]
        turn = turn[tuple(idx)]

    colour = np.dstack([np.clip(rgb_bled, 0, 1), np.clip(alpha, 0, 1)]).astype(np.float32)
    shape = np.dstack([fall, turn, twig, blossom]).astype(np.float32)
    jul_cov = ((alpha > 0.5) & (blossom <= 0.5)).mean()
    print(f'  leaves[{kind:7s}]: opaque={100*(alpha>.5).mean():4.1f}%  july={100*jul_cov:4.1f}%  twig={100*(twig>.5).mean():4.1f}%  blossom={100*(blossom>.5).mean():4.1f}%', flush=True)
    return colour, shape


def build_leaves():
    """Build 1024x1024 photographic leaves sheet (colour, shape)."""
    colour = np.zeros((N, N, 4), np.float32)
    shape = np.zeros((N, N, 4), np.float32)
    for name, (u0, v0, _, v1) in LEAF_CELLS.items():
        x, y = int(u0 * N), int((1.0 - v1) * N)
        c, s = _build_leaf_cell(name, HALF)
        colour[y:y + HALF, x:x + HALF] = c
        shape[y:y + HALF, x:x + HALF] = s
    return colour, shape


def _cover(a, share):
    if share <= 0 or a.max() <= 0:
        return a
    t = np.quantile(a, 1.0 - min(share, 1.0))
    return np.clip(a * 0.5 / max(t, 1e-3), 0.0, 1.0)


def leaves_levels(colour, shape):
    """Custom alpha-, twig-, and blossom-coverage-preserving mip chain (1024 down to 1)."""
    out, g = [(colour, shape)], np.random.default_rng(7)
    share = {}
    for n, (u0, v0, _, v1) in LEAF_CELLS.items():
        q = np.s_[int((1.0 - v1) * N):int((1.0 - v0) * N), int(u0 * N):int((u0 + 0.5) * N)]
        share[n] = (
            float((colour[q][..., 3] > 0.5).mean()),
            float((shape[q][..., 2] > 0.5).mean()),
            float((shape[q][..., 3] > 0.5).mean()),
        )
    lin = np.clip(colour[..., :3], 0, 1) ** 2.2
    a = colour[..., 3].copy()
    twig = shape[..., 2].copy()
    blos = shape[..., 3].copy()
    ids = shape[..., :2].copy()
    half = lambda f: f.reshape(f.shape[0] // 2, 2, f.shape[1] // 2, 2, *f.shape[2:]).mean((1, 3))
    while len(a) > 1:
        w = a + 0.02
        lin = half(lin * w[..., None]) / half(w)[..., None]
        a, twig, blos = half(a), half(twig), half(blos)
        k = len(a)
        i, j = g.integers(0, 2, (2, k, k))
        y, x = np.mgrid[:k, :k]
        ids = ids[2 * y + i, 2 * x + j]
        c = np.dstack([np.clip(lin, 0, 1) ** (1.0 / 2.2), a]).astype(np.float32)
        s = np.dstack([ids[..., 0], ids[..., 1], twig, blos]).astype(np.float32)
        if k < 4:
            c[..., 3] = 0.62
        else:
            for n, (u0, v0, _, v1) in LEAF_CELLS.items():
                q = np.s_[int((1.0 - v1) * k):int((1.0 - v0) * k), int(u0 * k):int((u0 + 0.5) * k)]
                c[q][..., 3] = _cover(c[q][..., 3], share[n][0])
                # Preserve twig coverage on crisp close mips only; let distant winter mips stay lacy instead of bloating
                if k >= 128:
                    s[q][..., 2] = _cover(s[q][..., 2], share[n][1])
                if share[n][2] > 0.005:
                    s[q][..., 3] = _cover(s[q][..., 3], share[n][2])
        out.append((c, s))
    return out


# --------------------------------------------------------------------------------------------- deeply furrowed bark
def _periodic_noise(shape, fx, fy, seed):
    g = np.random.default_rng(seed)
    grid = g.random((fy, fx), dtype=np.float32)
    h, w = shape
    y = np.linspace(0, fy, h, endpoint=False)
    x = np.linspace(0, fx, w, endpoint=False)
    iy, ix = np.floor(y).astype(int), np.floor(x).astype(int)
    ty, tx = (y - iy).astype(np.float32), (x - ix).astype(np.float32)
    ty = ty * ty * (3.0 - 2.0 * ty)
    tx = tx * tx * (3.0 - 2.0 * tx)
    iy1, ix1 = (iy + 1) % fy, (ix + 1) % fx
    a = grid[iy[:, None], ix[None, :]]
    b = grid[iy[:, None], ix1[None, :]]
    c = grid[iy1[:, None], ix[None, :]]
    d = grid[iy1[:, None], ix1[None, :]]
    return (a * (1 - tx) + b * tx) * (1 - ty[:, None]) + (c * (1 - tx) + d * tx) * ty[:, None]


def _periodic_voronoi_fissures(size, nx, ny, stretch_y, seed, warp_x=None, warp_y=None):
    """Seamless periodic anisotropic Voronoi F2-F1 edge distance for craggy irregular bark plates."""
    g = np.random.default_rng(seed)
    # Jittered grid sites in [0, 1) x [0, 1)
    gx, gy = np.meshgrid(np.arange(nx), np.arange(ny))
    pts = np.column_stack([
        (gx.ravel() + g.uniform(0.12, 0.88, nx * ny)) / nx,
        (gy.ravel() + g.uniform(0.12, 0.88, nx * ny)) / ny,
    ])
    # Tile 3x3 for strict periodic wrap, scaled anisotropically (tall vertical plates!)
    tiled = []
    for ox in (-1.0, 0.0, 1.0):
        for oy in (-1.0, 0.0, 1.0):
            tiled.append(np.column_stack([(pts[:, 0] + ox) * nx, (pts[:, 1] + oy) * ny * stretch_y]))
    all_pts = np.vstack(tiled)
    tree = cKDTree(all_pts)
    yy, xx = np.mgrid[:size, :size]
    u = xx.astype(np.float32) / size
    v = yy.astype(np.float32) / size
    if warp_x is not None:
        u = (u + warp_x) % 1.0
    if warp_y is not None:
        v = (v + warp_y) % 1.0
    q = np.column_stack([u.ravel() * nx, v.ravel() * ny * stretch_y])
    dists, idxs = tree.query(q, k=2)
    f2_f1 = (dists[:, 1] - dists[:, 0]).reshape(size, size).astype(np.float32)
    cell_id = (idxs[:, 0] % (nx * ny)).reshape(size, size)
    cell_val = g.random(nx * ny).astype(np.float32)[cell_id]
    return f2_f1, cell_val


def _bumps_seamless(high, strength, rough, ao):
    dx = (np.roll(high, -1, 1) - np.roll(high, 1, 1)) * strength
    dy = (np.roll(high, -1, 0) - np.roll(high, 1, 0)) * strength
    l = np.sqrt(dx * dx + dy * dy + 1.0)
    return np.dstack([0.5 - dx / l * 0.5, 0.5 - dy / l * 0.5, rough, ao]).astype(np.float32)


def build_bark():
    """Seamless 1024x1024 craggy deeply furrowed English hardwood bark (colour, shape)."""
    # Multi-scale domain warp for natural gnarled vertical fissures (zero regular stripes!)
    wx = (_periodic_noise((N, N), 8, 4, 501) - 0.5) * 0.055 + (_periodic_noise((N, N), 24, 12, 502) - 0.5) * 0.018
    wy = (_periodic_noise((N, N), 8, 6, 503) - 0.5) * 0.025

    # Primary deep anastomosing bark plates (tall vertical diamonds ~16 wide x 5 tall)
    f1, c1 = _periodic_voronoi_fissures(N, 18, 5, 0.34, 511, warp_x=wx, warp_y=wy)
    # Secondary broken bark scales inside primary plates
    f2, c2 = _periodic_voronoi_fissures(N, 34, 11, 0.42, 512, warp_x=wx * 0.7, warp_y=wy * 0.7)

    # Sharp deep V-furrows where f1 is small, broken flakiness from f2, crisp micro-fibres
    furrow1 = np.clip(f1 / 0.24, 0.0, 1.0) ** 0.58
    furrow2 = np.clip(f2 / 0.18, 0.0, 1.0) ** 0.65
    plates = furrow1 * (0.48 + 0.52 * furrow2) * (0.76 + 0.24 * c1)
    # High-frequency rough fibrous micro-grain (makes close-up bark look tactile, never blurry!)
    f_med = _periodic_noise((N, N), 64, 24, 513)
    f_fine = _periodic_noise((N, N), 192, 64, 514)
    f_micro = _periodic_noise((N, N), 512, 160, 515)
    # Horizontal cracks across ridge plates
    h_cracks = 1.0 - 0.36 * np.clip((_periodic_noise((N, N), 20, 96, 516) - 0.74) * 5.0, 0.0, 1.0) * furrow1

    high = np.clip(plates * h_cracks + (f_med - 0.5) * 0.14 + (f_fine - 0.5) * 0.10 + (f_micro - 0.5) * 0.07, 0.0, 1.0)

    # Colour: deep charcoal-umber crevices, weathered dark grey-brown ridges, subtle pale ash/lichen flakes
    c_deep = np.array([0.09, 0.078, 0.065], np.float32)
    c_mid = np.array([0.27, 0.240, 0.205], np.float32)
    c_hi = np.array([0.43, 0.405, 0.360], np.float32)
    t1 = np.clip(high * 1.48, 0.0, 1.0)
    t2 = np.clip((high - 0.52) * 2.15, 0.0, 1.0)
    rgb = c_deep * (1.0 - t1[..., None]) + c_mid * t1[..., None]
    rgb = rgb * (1.0 - t2[..., None]) + c_hi * t2[..., None]
    # Per-plate tone & warmth variation
    plate_tint = np.stack([0.88 + 0.24 * c1, 0.90 + 0.20 * c2, 0.85 + 0.22 * (0.5 * c1 + 0.5 * c2)], -1)
    rgb *= plate_tint
    # Crustose pale sage-grey lichen patches on exposed outer plates
    lich_n = _periodic_noise((N, N), 24, 24, 517) * 0.55 + _periodic_noise((N, N), 72, 72, 518) * 0.45
    lich = np.clip((lich_n - 0.67) * 5.2, 0.0, 1.0) * np.clip((high - 0.56) * 3.0, 0.0, 1.0)
    rgb = rgb * (1.0 - 0.48 * lich[..., None]) + np.array([0.44, 0.48, 0.37], np.float32) * (0.48 * lich[..., None])

    ao = np.clip(0.16 + 0.84 * (plates ** 0.72), 0.16, 1.0).astype(np.float32)
    rough = np.clip(0.95 - 0.15 * high + (f_fine - 0.5) * 0.08, 0.74, 0.98).astype(np.float32)
    colour = np.dstack([np.clip(rgb, 0, 1), np.ones((N, N), np.float32)]).astype(np.float32)
    shape = _bumps_seamless(high, 8.0, rough, ao)
    print(f'  bark: mean_srgb={np.round(rgb.reshape(-1,3).mean(0), 3)}  ao_min={ao.min():.2f}  ao_max={ao.max():.2f}', flush=True)
    return colour, shape


# --------------------------------------------------------------------------------------------- tree_ground 2x2 atlas
def _bumps_local(high, strength, rough, ao):
    dx = np.gradient(high, axis=1) * strength
    dy = np.gradient(high, axis=0) * strength
    l = np.sqrt(dx * dx + dy * dy + 1.0)
    return np.dstack([0.5 - dx / l * 0.5, 0.5 - dy / l * 0.5, rough, ao]).astype(np.float32)


def _cell_autumn_leaves(size=HALF):
    """TL: crisp fallen autumn leaves ring (individual sharp leaves at outer edge, zero blurry halo!)."""
    canvas = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    drift = Image.open(ART_GND / 'leaves_drift.png').convert('RGBA')
    few = Image.open(ART_GND / 'leaves_few.png').convert('RGBA')
    # Crop the 4 crisp single autumn leaves from leaves_few.png for razor-sharp outer scatter
    fw, fh = few.size
    singles = [
        few.crop((0, 0, int(fw * 0.72), int(fh * 0.72))),
        few.crop((int(fw * 0.50), int(fh * 0.32), fw, int(fh * 0.80))),
        few.crop((int(fw * 0.12), int(fh * 0.58), int(fw * 0.56), fh)),
        few.crop((int(fw * 0.52), int(fh * 0.68), int(fw * 0.94), fh)),
    ]
    singles = [s.crop(s.getbbox()) for s in singles if s.getbbox()]

    g = np.random.default_rng(601)
    cx, cy = size * 0.5, size * 0.5
    # Inner dense leaf drift around the trunk pit perimeter (kept cleanly inside r=0.40 so nothing hits border!)
    for k in range(10):
        ang = k * (360.0 / 10.0) + g.uniform(-10, 10)
        sc = g.uniform(0.17, 0.22)
        im = drift.resize((int(drift.width * sc), int(drift.height * sc)), Image.LANCZOS).rotate(ang + g.uniform(-40, 40), Image.BICUBIC, expand=True)
        rad = size * g.uniform(0.18, 0.26)
        px = int(round(cx + math.cos(math.radians(ang)) * rad - im.width * 0.5))
        py = int(round(cy + math.sin(math.radians(ang)) * rad - im.height * 0.5))
        if 8 <= px <= size - 8 - im.width and 8 <= py <= size - 8 - im.height:
            canvas.alpha_composite(im, (px, py))
    # Outer crisp scattered individual yellow/russet leaves extending naturally to r=0.44
    for k in range(52):
        ang = g.uniform(0, 360)
        leaf = singles[int(g.integers(0, len(singles)))]
        sc = g.uniform(0.055, 0.105)
        im = leaf.resize((max(6, int(leaf.width * sc)), max(6, int(leaf.height * sc))), Image.LANCZOS).rotate(g.uniform(0, 360), Image.BICUBIC, expand=True)
        rad = size * g.uniform(0.19, 0.41)
        px = int(round(cx + math.cos(math.radians(ang)) * rad - im.width * 0.5))
        py = int(round(cy + math.sin(math.radians(ang)) * rad - im.height * 0.5))
        if 8 <= px <= size - 8 - im.width and 8 <= py <= size - 8 - im.height:
            canvas.alpha_composite(im, (px, py))

    arr = np.asarray(canvas, np.float32) / 255.0
    rgb, alpha = arr[..., :3], arr[..., 3]
    # Organic inner pit cutout around the 1.2x1.2 m tree pit kerb (leaves drift outside & against kerb)
    yy, xx = np.mgrid[:size, :size]
    rr = np.hypot(xx - cx, yy - cy) / (size * 0.5)
    ang = np.arctan2(yy - cy, xx - cx)
    inner_cut = 0.34 + 0.03 * np.cos(ang * 4.0)
    alpha = np.where(rr < inner_cut, 0.0, alpha)
    alpha[:8, :] = alpha[-8:, :] = alpha[:, :8] = alpha[:, -8:] = 0.0
    rgb = np.clip(rgb * np.array([1.14, 1.00, 0.68], np.float32), 0, 1)
    rgb = _bleed_rgb(rgb, alpha, 0.25)
    high = gaussian_filter(rgb.mean(-1) * alpha, sigma=1.1)
    ao = np.clip(0.68 + 0.32 * high, 0.55, 1.0).astype(np.float32)
    rough = np.full((size, size), 0.84, np.float32)
    return np.dstack([rgb, alpha]).astype(np.float32), _bumps_local(high, 3.0, rough, ao)


def _cell_may_petals(size=HALF):
    """TR: drifted fallen white & pale-pink May blossom petals on transparent alpha."""
    g = np.random.default_rng(602)
    yy, xx = np.mgrid[:size, :size]
    cx, cy = size * 0.5, size * 0.5
    rr = np.hypot(xx - cx, yy - cy) / (size * 0.5)
    rgb = np.zeros((size, size, 3), np.float32)
    alpha = np.zeros((size, size), np.float32)
    for _ in range(3000):
        r0 = g.uniform(0.35, 0.92)
        if r0 > 0.74 and g.random() > 0.42:
            r0 = g.uniform(0.36, 0.72)
        a0 = g.uniform(0, math.tau)
        if g.random() > 0.42 + 0.58 * (0.5 + 0.5 * math.cos(a0 - 0.8)):
            continue
        px = cx + math.cos(a0) * r0 * (size * 0.46)
        py = cy + math.sin(a0) * r0 * (size * 0.46)
        rx = g.uniform(2.8, 7.2)
        ry = rx * g.uniform(0.55, 0.95)
        th = g.uniform(0, math.tau)
        ix0, ix1 = max(8, int(px - rx - 2)), min(size - 8, int(px + rx + 3))
        iy0, iy1 = max(8, int(py - rx - 2)), min(size - 8, int(py + rx + 3))
        if ix1 <= ix0 or iy1 <= iy0:
            continue
        dx = xx[iy0:iy1, ix0:ix1] - px
        dy = yy[iy0:iy1, ix0:ix1] - py
        c, s = math.cos(th), math.sin(th)
        u = (dx * c + dy * s) / rx
        v = (-dx * s + dy * c) / ry
        k = np.clip((1.0 - (u * u + v * v)) * 3.0, 0.0, 1.0)
        blush = g.random()
        col = np.array([
            g.uniform(0.90, 0.99),
            g.uniform(0.82, 0.96) if blush < 0.55 else g.uniform(0.90, 0.97),
            g.uniform(0.84, 0.94) if blush < 0.55 else g.uniform(0.86, 0.95),
        ], np.float32) * g.uniform(0.88, 1.02)
        sl = np.s_[iy0:iy1, ix0:ix1]
        rgb[sl] = rgb[sl] * (1.0 - k[..., None]) + col * k[..., None]
        alpha[sl] = np.maximum(alpha[sl], k)

    ang = np.arctan2(yy - cy, xx - cx)
    inner_cut = 0.34 + 0.03 * np.cos(ang * 4.0)
    alpha = np.where((rr < inner_cut) | (rr > 0.93), 0.0, alpha)
    alpha[:8, :] = alpha[-8:, :] = alpha[:, :8] = alpha[:, -8:] = 0.0
    rgb = _bleed_rgb(rgb, alpha, 0.25)
    high = gaussian_filter(alpha, sigma=0.8)
    ao = np.full((size, size), 0.94, np.float32)
    rough = np.full((size, size), 0.76, np.float32)
    return np.dstack([np.clip(rgb, 0, 1), np.clip(alpha, 0, 1)]).astype(np.float32), _bumps_local(high, 1.8, rough, ao)


def _cell_iron_grate(size=HALF):
    """BL: 1.2 x 1.2 m British cast-iron slotted street tree grating over dark damp pit soil."""
    soil = np.asarray(Image.open(ART_GND / 'soil_b.png').convert('RGB').resize((size, size), Image.LANCZOS), np.float32) / 255.0
    soil *= 0.50

    yy, xx = np.mgrid[:size, :size]
    u = (xx - size * 0.5) / (size * 0.5 - 8.0)
    v = (yy - size * 0.5) / (size * 0.5 - 8.0)
    r = np.hypot(u, v)
    sq = np.maximum(np.abs(u), np.abs(v))
    ang = np.arctan2(v, u)

    outer_frame = (sq >= 0.87) & (sq <= 1.0)
    mid_ring1 = (r >= 0.36) & (r <= 0.43)
    mid_ring2 = (r >= 0.62) & (r <= 0.68)
    mid_ring3 = (r >= 0.84) & (r <= 0.90) & (sq < 0.94)
    spokes = (r >= 0.36) & (sq <= 0.92) & (np.abs(np.sin(ang * 8.0)) * r < 0.042)
    diag = (r >= 0.65) & (sq <= 0.92) & (np.abs(np.sin((ang - math.pi * 0.25) * 2.0)) < 0.075)
    seam = (np.abs(u) < 0.032) & (r >= 0.36) & (sq <= 0.96)
    iron = (outer_frame | mid_ring1 | mid_ring2 | mid_ring3 | spokes | diag | seam) & (sq <= 1.0) & (r >= 0.355)

    iron_f = iron.astype(np.float32)
    bevel = gaussian_filter(iron_f, sigma=1.6)
    g = np.random.default_rng(603)
    grain = gaussian_filter(g.normal(0, 1, (size, size)).astype(np.float32), sigma=1.1)
    bolts = np.zeros((size, size), np.float32)
    for bx in (-0.93, 0.93):
        for by in (-0.93, 0.93):
            bolts = np.maximum(bolts, np.clip(1.0 - np.hypot(u - bx, v - by) / 0.045, 0.0, 1.0))
    high = np.clip(bevel * 0.85 + bolts * 0.20 + grain * 0.025 * iron_f, 0.0, 1.0)

    rust_n = gaussian_filter(g.random((size, size)).astype(np.float32), sigma=6.0)
    iron_col = np.array([0.20, 0.21, 0.22], np.float32) * (0.85 + 0.30 * (grain * 0.25 + 0.5))[..., None]
    rust_col = np.array([0.32, 0.19, 0.11], np.float32)
    rm = np.clip((rust_n - 0.52) * 3.5, 0, 1)[..., None] * 0.28
    iron_col = iron_col * (1.0 - rm) + rust_col * rm
    wear = np.clip((bevel - 0.65) * 3.0, 0.0, 1.0)
    iron_col *= (0.82 + 0.32 * wear[..., None])

    slot_ao = np.clip(0.24 + 0.76 * bevel, 0.22, 1.0)
    trunk_shadow = np.clip((r - 0.20) / 0.25, 0.35, 1.0)
    rgb = (soil * (1.0 - bevel[..., None]) + iron_col * bevel[..., None]) * trunk_shadow[..., None]
    alpha = (sq <= 1.02).astype(np.float32)
    rgb = _bleed_rgb(rgb, alpha, 0.5)
    rough = np.where(bevel > 0.5, 0.52 + 0.14 * (1.0 - wear), 0.94).astype(np.float32)
    ao = (slot_ao * trunk_shadow).astype(np.float32)
    return np.dstack([np.clip(rgb, 0, 1), alpha]).astype(np.float32), _bumps_local(high, 6.5, rough, ao)


def _cell_soil_pit(size=HALF):
    """BR: 1.2 x 1.2 m damp dark earth tree pit with natural mossy perimeter edge and corner tufts."""
    soil = Image.open(ART_GND / 'soil_b.png').convert('RGBA').resize((size, size), Image.LANCZOS)
    moss = Image.open(ART_GND / 'moss_edge.png').convert('RGBA')
    weeds = Image.open(ART_GND / 'weeds_joint.png').convert('RGBA')
    # Rotate moss 45 deg clockwise -> horizontal strip! (moss_edge runs from bottom-left to top-right)
    m_horiz = moss.rotate(-45, Image.BICUBIC, expand=True)
    bbox = m_horiz.getbbox()
    if bbox:
        m_horiz = m_horiz.crop(bbox)
    canvas = soil.copy()
    # Lay natural mossy strips cleanly along all 4 inside kerb edges (right at the perimeter!)
    mw, mh = int(size * 0.56), int(size * 0.16)
    m_strip = m_horiz.resize((mw, mh), Image.LANCZOS)
    for x0 in (4, int(size * 0.42)):
        canvas.alpha_composite(m_strip, (x0, 2))
        canvas.alpha_composite(m_strip.transpose(Image.FLIP_TOP_BOTTOM), (size - x0 - mw, size - mh - 2))
    m_v = m_strip.rotate(90, expand=True)
    for y0 in (4, int(size * 0.42)):
        canvas.alpha_composite(m_v, (2, y0))
        canvas.alpha_composite(m_v.transpose(Image.FLIP_LEFT_RIGHT), (size - mh - 2, size - y0 - mw))
    # Tuck tiny kerb-edge weeds cleanly in two corners
    w_horiz = weeds.rotate(-45, Image.BICUBIC, expand=True)
    wb = w_horiz.getbbox()
    if wb:
        w_horiz = w_horiz.crop(wb)
    w_sm = w_horiz.resize((int(size * 0.28), int(size * 0.10)), Image.LANCZOS)
    canvas.alpha_composite(w_sm, (10, 6))
    canvas.alpha_composite(w_sm.rotate(90, expand=True), (size - int(size * 0.10) - 6, size - int(size * 0.28) - 10))

    arr = np.asarray(canvas, np.float32) / 255.0
    rgb = arr[..., :3] * np.array([0.82, 0.84, 0.78], np.float32)
    yy, xx = np.mgrid[:size, :size]
    u = (xx - size * 0.5) / (size * 0.5 - 8.0)
    v = (yy - size * 0.5) / (size * 0.5 - 8.0)
    r = np.hypot(u, v)
    sq = np.maximum(np.abs(u), np.abs(v))
    collar = np.clip((r - 0.14) / 0.30, 0.48, 1.0)
    kerb_ao = np.clip((1.02 - sq) / 0.14, 0.52, 1.0)
    rgb *= (collar * (0.72 + 0.28 * kerb_ao))[..., None]
    alpha = (sq <= 1.02).astype(np.float32)
    rgb = _bleed_rgb(rgb, alpha, 0.5)
    high = gaussian_filter(rgb.mean(-1), sigma=1.0)
    ao = np.clip(collar * kerb_ao * (0.68 + 0.55 * high), 0.25, 1.0).astype(np.float32)
    rough = np.full((size, size), 0.93, np.float32)
    return np.dstack([np.clip(rgb, 0, 1), alpha]).astype(np.float32), _bumps_local(high, 4.2, rough, ao)


def build_tree_ground():
    """Build 1024x1024 tree_ground 2x2 sheet (TL autumn leaves, TR May petals, BL iron grate, BR soil pit)."""
    colour = np.zeros((N, N, 4), np.float32)
    shape = np.zeros((N, N, 4), np.float32)
    cells = [
        ((0, 0), _cell_autumn_leaves(HALF)),
        ((HALF, 0), _cell_may_petals(HALF)),
        ((0, HALF), _cell_iron_grate(HALF)),
        ((HALF, HALF), _cell_soil_pit(HALF)),
    ]
    for (x, y), (c, s) in cells:
        colour[y:y + HALF, x:x + HALF] = c
        shape[y:y + HALF, x:x + HALF] = s
    print('  tree_ground: built 2x2 atlas (autumn, petals, iron grate, soil+moss)', flush=True)
    return colour, shape


def save_previews(out_dir):
    out = Path(out_dir)
    out.mkdir(parents=True, exist_ok=True)
    lc, ls = build_leaves()
    bc, bs = build_bark()
    gc, gs = build_tree_ground()
    def _save(arr, name, mode='RGBA'):
        Image.fromarray((np.clip(arr, 0, 1) * 255 + 0.5).astype(np.uint8), mode).save(out / name)
    sky = np.array([0.45, 0.62, 0.82], np.float32)
    l_vis = lc[..., :3] * lc[..., 3:4] + sky * (1.0 - lc[..., 3:4])
    _save(l_vis, 'leaves_on_sky.png', 'RGB')
    is_leaf = (lc[..., 3] > 0.5) & (ls[..., 2] <= 0.5) & (ls[..., 3] <= 0.5)
    mask_vis = np.dstack([ls[..., 3], is_leaf.astype(np.float32) * 0.75, ls[..., 2]])
    _save(mask_vis, 'leaves_masks.png', 'RGB')
    a_jul = np.where(ls[..., 3] > 0.5, 0.0, lc[..., 3])
    l_jul = lc[..., :3] * a_jul[..., None] + sky * (1.0 - a_jul[..., None])
    _save(l_jul, 'leaves_july_on_sky.png', 'RGB')
    _save(bc[..., :3], 'bark_col.png', 'RGB')
    pave = np.array([0.46, 0.45, 0.43], np.float32)
    g_vis = gc[..., :3] * gc[..., 3:4] + pave * (1.0 - gc[..., 3:4])
    _save(g_vis, 'tree_ground_on_pave.png', 'RGB')
    print(f'Saved previews to {out}', flush=True)


if __name__ == '__main__':
    import sys
    save_previews(sys.argv[1] if len(sys.argv) > 1 else r'build\street\job_s2_trees\tex_preview')
