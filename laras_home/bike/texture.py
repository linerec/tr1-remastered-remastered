"""The motorbike's two pictures (all drawn here, nothing copied): the atlas (512 x 512, alpha = how much it mirrors) and
the octahedral reflection map the game's mirror shaders read (inner diamond = what is overhead, corners = below)."""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from model import PIC, STRIP, STRIP_H, STRIP_W  # noqa: E402

# material: base colour (the game doubles light x picture, so 128 is "full"), grain, mirror share, darkest share
MAT = dict(paint=((34, 17, 92), 0, 0.62, 0.06), chrome=((41, 42, 44), 0, 1.0, 0.10), alu=((64, 65, 67), 3, 0.7, 0.10),
           cast=((62, 63, 65), 6, 0.1, 0.10), enamel=((13, 12, 15), 0, 0.50, 0.12), steel=((46, 46, 48), 3, 0.35, 0.12),
           rubber=((20, 20, 21), 2, 0.06, 0.20), leather=((21, 20, 21), 3, 0.16, 0.15), spring=((48, 49, 51), 0, 1.0, 0.10),
           amber=((150, 74, 20), 4, 0.4, 0.2))


def noise(rng, h, w, cell):
    a = rng.random((h // cell + 2, w // cell + 2)).astype(np.float32)
    im = Image.fromarray(a).resize((w + cell, h + cell), Image.BICUBIC)
    return np.asarray(im)[:h, :w] - 0.5


def atlas():
    rng = np.random.default_rng(7)
    A = np.zeros((512, 512, 4), float); A[..., 3] = 60
    A[:, :, :3] = 24
    ao = np.linspace(1, 0, STRIP_H - 4)
    ao = np.r_[1, 1, ao, 0, 0]                                   # row of a strip -> light share
    for name, k in STRIP.items():
        col, grain, mir, dark = MAT[name]
        n = noise(rng, STRIP_H, STRIP_W, 2) + 0.7 * noise(rng, STRIP_H, STRIP_W, 7)
        if name == 'paint':                                     # metal flake: fine bright grains
            n = rng.random((STRIP_H, STRIP_W)) ** 6
        shade = dark + (1 - dark) * ao ** 1.15
        for c in range(3):
            A[k * STRIP_H:(k + 1) * STRIP_H, :STRIP_W, c] = (col[c] + grain * n * (1.3 if c == 2 and name == 'paint' else 1)) * shade[:, None]
        A[k * STRIP_H:(k + 1) * STRIP_H, :STRIP_W, 3] = 255 * mir * (0.12 + 0.88 * ao[:, None])

    def paste(name, rgb, alpha):
        x, y, w, h = PIC[name]
        A[y:y + h, x:x + w, :3] = rgb
        A[y:y + h, x:x + w, 3] = np.asarray(alpha) * 255
    S = 4
    # tyre tread: centre rib, slanted grooves (two pitches to the picture; runs on at both ends)
    w, h = PIC['tread'][2:]
    im = Image.new('L', (w * S, h * S), 24); d = ImageDraw.Draw(im)
    for k in range(-2, 6):
        x = k * w * S // 2
        for sgn, y0, y1 in ((1, 0, h * S * 0.44), (-1, h * S, h * S * 0.56)):
            d.line([(x, y0), (x + w * S * 0.30, y1)], fill=7, width=3 * S)
            d.line([(x + w * S * 0.25, y0), (x + w * S * 0.42, (y0 * 0.45 + y1 * 0.55))], fill=8, width=2 * S)
    for f in (0.40, 0.60):
        d.line([(0, h * S * f), (w * S, h * S * f)], fill=7, width=2 * S)
    t = np.asarray(im.resize((w, h), Image.LANCZOS)).astype(float) + noise(rng, h, w, 2) * 5
    paste('tread', t[..., None] * (1, 1, 1.03), 0.05)
    # brake disc with drilled holes
    w = PIC['disc'][2]
    im = Image.new('RGBA', (w * S, w * S), (70, 71, 74, 120)); d = ImageDraw.Draw(im)
    c = w * S / 2
    for r in range(20, 62):
        s = 78 + int(10 * math.sin(r * 2.3))
        d.ellipse([c - r * S, c - r * S, c + r * S, c + r * S], outline=(s, s, s + 2, 140), width=S)
    for ring, r in enumerate((30, 38, 46, 54)):
        for k in range(18):
            a = (k + ring * 0.33) * 2 * math.pi / 18
            x, y = c + r * S * math.cos(a), c + r * S * math.sin(a); q = 2.1 * S
            d.ellipse([x - q, y - q, x + q, y + q], fill=(9, 9, 10, 0))
    t = np.asarray(im.resize((w, w), Image.LANCZOS)).astype(float)
    paste('disc', t[..., :3], t[..., 3] / 255)
    # instruments
    for name, top in (('speedo', 12), ('tacho', 8)):
        w = PIC[name][2]
        im = Image.new('RGB', (w * 8, w * 8), (8, 8, 9)); d = ImageDraw.Draw(im); c = w * 4
        for k in range(top * 2 + 1):
            a = math.radians(135 + 270 * k / (top * 2)); r0 = c * (0.70 if k % 2 == 0 else 0.80)
            d.line([(c + r0 * math.cos(a), c + r0 * math.sin(a)), (c + c * 0.90 * math.cos(a), c + c * 0.90 * math.sin(a))],
                   fill=(170, 170, 160), width=12 if k % 2 == 0 else 7)
        if name == 'tacho':
            d.arc([c * 0.12, c * 0.12, c * 1.88, c * 1.88], 345, 405, fill=(160, 20, 14), width=22)
        a = math.radians(135)
        d.line([(c, c), (c + c * 0.72 * math.cos(a), c + c * 0.72 * math.sin(a))], fill=(190, 60, 20), width=14)
        d.ellipse([c - 26, c - 26, c + 26, c + 26], fill=(40, 40, 42))
        d.rectangle([c - 50, c * 1.36, c + 50, c * 1.36 + 34], fill=(30, 30, 30), outline=(110, 110, 105), width=4)
        paste(name, np.asarray(im.resize((w, w), Image.LANCZOS)).astype(float), 0.25)
    # headlight: reflector with ribs, bulb, warm centre
    w = PIC['lens'][2]
    yy, xx = np.mgrid[0:w, 0:w] / (w - 1) * 2 - 1
    r = np.hypot(xx, yy); a = np.arctan2(yy, xx)
    base = 84 + 40 * np.cos(a * 2 - 0.5) * r + 26 * (yy < -0.1) * (1 - r) - 46 * np.clip(r - 0.82, 0, 1) * 5
    rib = 7 * np.sin(xx * 34) * (r < 0.86)
    g = np.exp(-(r / 0.20) ** 2)
    L = np.stack([base + rib + 70 * g, base + rib + 58 * g, base + rib + 34 * g], -1)
    for dx in (-0.02, 0.02):
        L[(np.abs(xx - dx * 0) < 0.028) & (np.abs(yy) < 0.17)] = (52, 48, 44)
    paste('lens', np.clip(L, 14, 190), 0.8)
    # tail light: red ribbed glass; drum: turned alloy; weave: spare
    w = PIC['tail'][2]
    yy, xx = np.mgrid[0:w, 0:w] / (w - 1) * 2 - 1
    r = np.hypot(xx, yy)
    paste('tail', np.stack([128 + 30 * np.sin(xx * 22) - 30 * r, 10 + 8 * (r < 0.3), 9 + 0 * r], -1), 0.45)
    paste('drum', np.repeat((92 + 12 * np.sin(r * 60) - 46 * (np.abs(r - 0.42) < 0.05) - 30 * (r < 0.16))[..., None], 3, 2), 0.35)
    return Image.fromarray(np.clip(A, 0, 255).astype(np.uint8), 'RGBA')


def reflection():
    """direction of the picture's point -> sky, hedge line, lawn. The shader looks up the negated mirror direction, so
    +y of the map (the game's down) is what lies overhead."""
    n = 512
    g = (np.arange(n) + 0.5) / n * 2 - 1
    px, pz = np.meshgrid(g, g)
    y = 1 - np.abs(px) - np.abs(pz)
    x = np.where(y < 0, (1 - np.abs(pz)) * np.sign(px), px); z = np.where(y < 0, (1 - np.abs(px)) * np.sign(pz), pz)
    d = np.stack([x, y, z], -1); d /= np.linalg.norm(d, axis=-1, keepdims=True)
    up = d[..., 1]                                                # 1 = straight up
    az = np.arctan2(-d[..., 0], -d[..., 2])
    rng = np.random.default_rng(3)

    def wob(f, s, ph):
        return sum(np.sin(az * k + p) / k ** 0.7 for k, p in zip(f, ph)) * s
    ph = rng.random(6) * 6.28
    hedge = 0.10 + wob((2, 3, 5, 9, 14, 23), 0.035, ph)          # the skyline of trees and house
    sky_low, sky_high = np.array([236, 226, 206.0]), np.array([84, 120, 176.0])
    t = np.clip(up, 0, 1)[..., None] ** 0.55
    sky = sky_low * (1 - t) + sky_high * t
    cloud = np.clip(sum(np.sin(d[..., 0] * a * 5 + d[..., 2] * b * 5 + c) for a, b, c in rng.random((7, 3)) * 2 * (1.4, 1.4, 3)) / 5, 0, 1)
    sky = sky + (np.array([250, 248, 244.0]) - sky) * (cloud * np.clip(up * 2, 0, 1) * 0.75)[..., None]
    sun = np.array([0.45, 0.66, 0.35]); sun /= np.linalg.norm(sun)
    s = np.clip(-d[..., 0] * sun[0] + d[..., 1] * sun[1] - d[..., 2] * sun[2], 0, 1)
    sky = sky + (np.array([255, 246, 222.0]) - sky) * np.clip(s[..., None] ** 60 * 1.6, 0, 1)
    grass = np.array([22, 24, 18.0]) * (0.55 + 0.9 * np.clip(1 + up * 1.5, 0, 1))[..., None]
    trees = np.array([13, 15, 12.0]) * np.ones_like(sky)
    im = np.where((up > hedge)[..., None], sky, np.where((up > -0.02)[..., None], trees, grass))
    return Image.fromarray(np.clip(im, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2.2)).convert('RGBA')


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else HERE
    atlas().save(os.path.join(out, 'bike_atlas.png')); reflection().save(os.path.join(out, 'bike_env.png'))
