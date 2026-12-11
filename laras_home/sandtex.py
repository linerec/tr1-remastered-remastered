"""A sand texture without straight bands: TR3's coastal sand (3\\TEX\\232.DDS) has a strong brightness gradient
across its tile, so tiled it draws light and dark stripes. Here its low frequencies are divided out (local mean,
reflect-padded so the bright edge is corrected too) and the tile is made seamless by cross-fading its border with a
half-offset copy of itself. Large-scale colour comes from the vertex colours instead (coastland.light)."""
import os
import subprocess

import numpy as np
from PIL import Image

TEXC = (os.environ.get('TEXCONV') or os.path.expanduser(r'~\tools\texconv\texconv.exe'))


def _blur(a, r):
    """reflect-padded box blur, 3 passes (~ gaussian)"""
    out = a.astype(np.float64)
    for _ in range(3):
        for ax in (0, 1):
            pad = [(0, 0)] * out.ndim
            pad[ax] = (r + 1, r)
            p = np.pad(out, pad, mode='reflect')
            c = np.cumsum(p, axis=ax)
            n = out.shape[ax]
            out = (c.take(range(2 * r + 1, 2 * r + 1 + n), axis=ax) - c.take(range(0, n), axis=ax)) / (2 * r + 1)
    return out


def make(dds, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    name = os.path.splitext(os.path.basename(dds))[0]
    png = os.path.join(out_dir, name + '.png')
    if not os.path.exists(png):
        subprocess.run([TEXC, '-nologo', '-y', '-ft', 'png', '-f', 'R8G8B8A8_UNORM', '-m', '1', '-o', out_dir, dds],
                       check=True, capture_output=True)
    src = np.asarray(Image.open(png).convert('RGBA')).astype(np.float64)
    rgb, alpha = src[..., :3], src[..., 3:]
    n = rgb.shape[0]
    low = _blur(rgb, max(6, n // 14))
    flat = np.clip(rgb / np.maximum(low, 1.0) * rgb.reshape(-1, 3).mean(0), 0, 255)
    tile = np.concatenate([flat, alpha], -1)
    # seamless: near the border use the half-offset copy (whose own border is in the middle)
    half = np.roll(tile, (n // 2, n // 2), (0, 1))
    yy, xx = np.mgrid[0:n, 0:n].astype(float)
    d = np.minimum(np.minimum(xx, n - 1 - xx), np.minimum(yy, n - 1 - yy))
    w = np.clip(1 - d / (n * 0.22), 0, 1)
    w = (w * w * (3 - 2 * w))[..., None]
    out = tile * (1 - w) + half * w
    # the cross-fade softens the grain where it blends: restore contrast there
    m = out[..., :3].mean((0, 1))
    gain = 1 + 0.35 * w * (1 - w) * 4
    out[..., :3] = np.clip(m + (out[..., :3] - m) * gain, 0, 255)
    p = os.path.join(out_dir, 'sand_flat.png')
    Image.fromarray(out.astype(np.uint8), 'RGBA').save(p)
    return p


if __name__ == '__main__':
    import sys
    print(make(sys.argv[1], sys.argv[2]))
