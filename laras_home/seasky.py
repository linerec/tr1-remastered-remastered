"""The sky room: a golden-hour dome and an endless moving sea inside it.

The HD sky is the TRG's last room, drawn around the camera (a dome of ~2000 units), and the fog
(exp(-(d / 15000)^2), hard-coded in the shaders) barely touches it. Everything in it looks infinitely far away,
which is what an open sea to the horizon needs: the world's own geometry fogs out within ~20 blocks.

So the sea is painted into the dome (the panorama), and on top of it, inside the dome, lies a flat sea plane
`HS` units below the eye: additive layers (record type 1: scrolling UVs, blended by adding) that make the painted
sea move. A plane at depth HS with its texture scaled by HS / h looks, from the eye, exactly like a sea at depth
h with the texture at full scale; it only lacks parallax when the camera moves, as a far sea does.

Additive layers in this engine: colour = texture * (l * shadow + c) * 2 (vertex colours linearised), added to
what is behind; plus fogColour * alpha * (1 - fog), which in the sky room is ~2% of the fog colour.
"""
import math
import os

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])

HS = 40.0            # the sea plane's depth below the eye (dome units)
R = 1650.0           # its radius (the dome is ~1700 .. 2300 away)


def plane(layer, tile, fn, hs=HS, r=R, uv_v=None):
    """square tiles (one texture repeat each) over a disc; fn(x, z) -> (l rgb, c rgb) arrays (n, 3) 0..255.
    Tiles whose colour is zero at all four corners are skipped."""
    n = int(math.ceil(r / tile))
    xs = np.arange(-n, n) * tile
    X, Z = np.meshgrid(xs, xs, indexing='ij')
    X, Z = X.ravel(), Z.ravel()
    corners = np.array([(0, 1), (1, 1), (1, 0), (0, 0)], float)     # the winding of a floor seen from above
    cx = X[:, None] + corners[None, :, 0] * tile
    cz = Z[:, None] + corners[None, :, 1] * tile
    keep = np.hypot(X + tile / 2, Z + tile / 2) < r
    cx, cz = cx[keep], cz[keep]
    l, c = fn(cx.ravel(), cz.ravel())
    l = np.asarray(l, float).reshape(len(cx), 4, 3); c = np.asarray(c, float).reshape(len(cx), 4, 3)
    live = (l.max((1, 2)) + c.max((1, 2))) > 0.5
    cx, cz, l, c = cx[live], cz[live], l[live], c[live]
    order = [0, 1, 2, 0, 2, 3]
    m = len(cx)
    V = np.zeros(m * 6, VDT)
    V['p'][:, 0] = np.round(cx[:, order]).ravel()
    V['p'][:, 1] = int(round(hs))
    V['p'][:, 2] = np.round(cz[:, order]).ravel()
    V['n'][:, 0] = 127; V['n'][:, 1] = 0; V['n'][:, 2] = 127; V['n'][:, 3] = layer
    V['l'][:, :3] = np.clip(np.round(l[:, order]), 0, 255).reshape(-1, 3)
    V['c'][:, :3] = np.clip(np.round(c[:, order]), 0, 255).reshape(-1, 3)
    u = np.array([0, 255, 255, 0])[order]
    v = np.array([0, 0, 255, 255])[order] if uv_v is None else np.array([uv_v[0], uv_v[0], uv_v[1], uv_v[1]])[order]
    V['l'][:, 3] = np.tile(u, m)
    V['c'][:, 3] = np.tile(v, m)
    return V


def geo(x, z, hs=HS):
    """azimuth (degrees from +z toward +x) and depression below the horizon (degrees) of plane points"""
    az = np.degrees(np.arctan2(x, z))
    dep = np.degrees(np.arctan2(hs, np.hypot(x, z)))
    return az, dep


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def make_sparkle(path, seed=7, n=900, size=512):
    """a tileable map of glints: small bright specks, stretched along u (the glitter path runs along x)"""
    rng = np.random.default_rng(seed)
    img = np.zeros((size, size), float)
    yy, xx = np.mgrid[0:size, 0:size].astype(float)
    for _ in range(n):
        x0, y0 = rng.uniform(0, size, 2)
        b = rng.uniform(0.25, 1.0) ** 2
        sx, sy = rng.uniform(1.6, 4.5), rng.uniform(0.6, 1.2)
        dx = (xx - x0 + size / 2) % size - size / 2
        dy = (yy - y0 + size / 2) % size - size / 2
        m = (np.abs(dx) < 4 * sx) & (np.abs(dy) < 4 * sy)
        img[m] += b * np.exp(-0.5 * ((dx[m] / sx) ** 2 + (dy[m] / sy) ** 2))
    img = np.clip(img, 0, 1)
    rgba = np.zeros((size, size, 4), np.uint8)
    rgba[..., :3] = (img[..., None] * 255).astype(np.uint8)
    rgba[..., 3] = 255
    Image.fromarray(rgba, 'RGBA').save(path)
    return path


# ---------------------------------------------------------------- gulls (drawn on sheets in the coast rooms)
# The sky room's additive layers are not drawn above eye level (tried: vertical bands round the eye, any normals),
# so the gulls live on vertical sheets in the coast rooms (coastland.gulls). A texture covers BIRD_TW world units
# across and BIRD_TH up over its 512 px; the birds are drawn in world units and come out the right shape.
BIRD_TW, BIRD_TH = 8192.0, 2048.0


def make_birds(path, seed, flocks, size=512):
    """gulls on black, alpha = the birds (so distance fog tints only them): each flock (n, spread units) is a loose
    group; wingspans 300..480 units, wing poses vary"""
    rng = np.random.default_rng(seed)
    img = np.zeros((size, size), float)
    sx, sy = size / BIRD_TW, size / BIRD_TH            # px per unit across / up
    yy, xx = np.mgrid[0:size, 0:size].astype(float)

    def seg(ax, ay, bx, by, w, b):
        """an antialiased line (px ends, w in units), wrapping across, max'd into img"""
        x0, x1 = int(min(ax, bx) - 4), int(max(ax, bx) + 5)
        y0, y1 = int(max(min(ay, by) - 8, 0)), int(min(max(ay, by) + 9, size))
        if y1 <= y0:
            return
        X = np.broadcast_to(np.arange(x0, x1)[None, :].astype(float), (y1 - y0, x1 - x0))
        Y = np.broadcast_to(yy[y0:y1, :1], X.shape)
        dx, dy = bx - ax, by - ay
        t = np.clip(((X - ax) * dx + (Y - ay) * dy) / max(dx * dx + dy * dy, 1e-6), 0, 1)
        d = np.hypot((X - (ax + t * dx)) / sx, (Y - (ay + t * dy)) / sy)          # units
        a = np.clip((w / 2 - d) * sy + 0.5, 0, 1) * b
        cols = np.arange(x0, x1) % size
        img[y0:y1, cols] = np.maximum(img[y0:y1, cols], a)

    for n, spread in flocks:
        cx, cy = rng.uniform(0, BIRD_TW), rng.uniform(BIRD_TH * 0.25, BIRD_TH * 0.75)
        for _ in range(n):
            bx = (cx + rng.normal(0, spread)) % BIRD_TW
            by = float(np.clip(cy + rng.normal(0, spread * 0.4), BIRD_TH * 0.12, BIRD_TH * 0.88))
            span = rng.uniform(300, 480)
            pose = rng.uniform(-1, 1)                    # -1 wings down .. 1 wings up
            br = rng.uniform(0.5, 1.0)
            w = 16 + 0.03 * span                         # wing thickness, units
            px, py = bx * sx, by * sy                    # body (py down = lower)
            for side in (-1, 1):
                # body -> elbow (raised) -> tip (raised or lowered by the pose): a gull's shallow M
                ex, ey = px + side * span * 0.26 * sx, py - (0.10 + 0.06 * pose) * span * sy
                tx, ty = px + side * span * 0.5 * sx, py - (0.02 + 0.16 * pose) * span * sy
                seg(px, py, ex, ey, w, br)
                seg(ex, ey, tx, ty, w * 0.8, br)
    m = np.clip(img, 0, 1)
    rgba = np.zeros((size, size, 4), np.uint8)
    rgba[..., :3] = (m[..., None] * np.array([255, 240, 214], float)).astype(np.uint8)
    rgba[..., 3] = (m * 255).astype(np.uint8)
    Image.fromarray(rgba, 'RGBA').save(path)
    return path


def textures(outdir):
    """the sky's and the gulls' new textures: {key: png path}"""
    os.makedirs(outdir, exist_ok=True)
    return dict(sparkle=make_sparkle(os.path.join(outdir, 'sparkle.png')),
                birds_a=make_birds(os.path.join(outdir, 'birds_a.png'), 11, [(3, 650), (1, 0)]),
                birds_b=make_birds(os.path.join(outdir, 'birds_b.png'), 23, [(1, 0), (1, 0)]))


def records(L, sun_az, sun_el):
    """[(type, params, V)] for the sky room: L maps texture keys to layers (sea_b, sea_n, sparkle)"""
    out = []

    def edge(x, z):
        r = np.hypot(x, z)
        return smoothstep(R, R * 0.7, r)

    def path_weight(x, z, width0=1.6, grow=0.35):
        az, dep = geo(x, z)
        d = (az - sun_az + 180) % 360 - 180
        s = width0 + grow * dep
        return np.exp(-0.5 * (d / s) ** 2), dep

    # 1. wave highlights over the whole sea: TR3's smoky wave layer, teal, a bit stronger toward the sun
    def f1(x, z):
        w, dep = path_weight(x, z, 12.0, 0.6)
        k = edge(x, z) * (0.35 + 0.65 * smoothstep(40, 3, dep)) * (0.55 + 0.45 * w)
        c = np.stack([60 + 120 * w, 95 + 80 * w, 100 + 20 * w], -1) * k[:, None]
        return np.zeros_like(c), c
    out.append((1, (0.0, -0.025, 0.0, 0.0), plane(L['sea_b'], 160.0, f1)))
    out.append((1, (0.008, 0.017, 0.0, 0.0), plane(L['sea_b'], 230.0, lambda x, z: tuple(a * 0.7 for a in f1(x, z)))))

    # 2. the glitter path: two sparkle layers drifting through each other, gold, only near the sun's reflection
    def f2(x, z, gain=1.0):
        w, dep = path_weight(x, z)
        k = edge(x, z) * w * smoothstep(0.8, 2.5, dep) * np.exp(-(dep / 16.0) ** 2) * gain
        c = np.stack([255 * k, 205 * k, 130 * k], -1)
        return np.zeros_like(c), c
    out.append((1, (0.02, 0.04, 0.0, 0.0), plane(L['sparkle'], 26.0, f2)))
    out.append((1, (-0.03, 0.025, 0.0, 0.0), plane(L['sparkle'], 34.0, lambda x, z: f2(x, z, 0.85))))

    return out
