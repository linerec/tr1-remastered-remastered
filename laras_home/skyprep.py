"""Turn a generated 4:1 sea panorama into a full-sphere equirectangular sky (2:1) for skybake.

    python skyprep.py pano.png out.png [seam_fix.png] [--width 8192]

- the horizon is found column by column (away from the sun) and made straight, at elevation 0
- the panorama is taken to have square pixels: W pixels = 360 degrees, so its rows cover el_top .. el_bot
- the seam (left and right edges) can be replaced by a repaired square (rolled to the middle, 4096 wide)
- above the panorama the sky is extended to the zenith, below it the sea is extended to the nadir
- the sun ends up in the middle column; prints its elevation
"""
import json
import os
import sys

import numpy as np
from PIL import Image

Image.MAX_IMAGE_PIXELS = None


def smooth1(a, k):
    """box blur along axis 0 (repeated 3 times ~ gaussian), edge padded"""
    for _ in range(3):
        p = np.pad(a, [(k, k)] + [(0, 0)] * (a.ndim - 1), mode='edge')
        c = np.cumsum(p, 0)
        c = np.concatenate([np.zeros_like(c[:1]), c], 0)
        a = (c[2 * k + 1:] - c[:-2 * k - 1]) / (2 * k + 1)
    return a


def wrap_smooth(a, k):
    """box blur along axis 1 with wrap-around"""
    for _ in range(3):
        p = np.concatenate([a[:, -k:], a, a[:, :k]], 1)
        c = np.cumsum(p, 1)
        c = np.concatenate([np.zeros_like(c[:, :1]), c], 1)
        a = (c[:, 2 * k + 1:] - c[:, :-2 * k - 1]) / (2 * k + 1)
    return a


def find_horizon(a, sun_x):
    """row of the horizon per column (float), from the strongest downward drop in a band; robust fit"""
    H, W = a.shape[:2]
    lum = a.mean(2)
    step = 64
    xs, ys = [], []
    for x0 in range(0, W, step):
        dx = min(abs(x0 + step / 2 - sun_x), W - abs(x0 + step / 2 - sun_x))
        xs.append(x0 + step / 2)
        if dx < W * 0.025:
            ys.append(np.nan)                      # the glitter column itself
            continue
        col = lum[:, x0:x0 + step].mean(1)
        c = np.concatenate([[0], np.cumsum(col)])
        win = 24
        r = np.arange(int(H * 0.585), int(H * 0.72))
        d = (c[r] - c[r - win]) / win - (c[r + win] - c[r]) / win      # mean above minus mean below
        ys.append(float(r[int(np.argmax(d))]))
    xs, ys = np.array(xs), np.array(ys, float)
    n = len(ys)
    # outliers against a circular running median, then fill the gaps and smooth
    pad = 6
    ext = np.concatenate([ys[-pad:], ys, ys[:pad]])
    med = np.array([np.nanmedian(ext[i:i + 2 * pad + 1]) for i in range(n)])
    bad = np.isnan(ys) | (np.abs(ys - med) > 10)
    good = np.where(~bad)[0]
    gx = np.concatenate([good - n, good, good + n]).astype(float)
    gy = np.concatenate([ys[good]] * 3)
    y = np.interp(np.arange(n), gx, gy)
    for _ in range(3):
        y = (np.roll(y, 1) + y + np.roll(y, -1)) / 3
    print('horizon: rows %.1f .. %.1f, %d of %d blocks replaced' % (y.min(), y.max(), bad.sum(), n))
    return np.interp(np.arange(W), np.concatenate([xs - W, xs, xs + W]), np.concatenate([y, y, y]))


def main():
    args = [x for x in sys.argv[1:] if not x.startswith('--')]
    width = 8192
    if '--width' in sys.argv:
        width = int(sys.argv[sys.argv.index('--width') + 1])
    src, out = args[0], args[1]
    fix = args[2] if len(args) > 2 else None
    a = np.asarray(Image.open(src).convert('RGB')).astype(np.float32)
    H, W = a.shape[:2]
    if fix:                                        # the repaired seam square goes back, feathered
        r = np.roll(a, W // 2, axis=1)
        f = np.asarray(Image.open(fix).convert('RGB').resize((4096, H), Image.LANCZOS)).astype(np.float32)
        x = np.arange(4096)
        w = np.clip((np.minimum(x, 4095 - x) - 300) / 900.0, 0, 1)[None, :, None]
        w = w * w * (3 - 2 * w)
        r[:, W // 2 - 2048:W // 2 + 2048] = r[:, W // 2 - 2048:W // 2 + 2048] * (1 - w) + f * w
        a = np.roll(r, -(W // 2), axis=1)
    lum = a.mean(2)
    top = lum[:int(H * 0.7)]
    ys, xs = np.where(top > top.max() - 4)
    sun_x, sun_y = float(np.median(xs)), float(np.median(ys))
    hz = find_horizon(a, sun_x)
    # straighten: each column shifted so its horizon sits at the mean horizon row
    h0 = float(np.median(hz))
    yy = np.arange(H)[:, None] + (hz[None, :] - h0)
    y0 = np.clip(np.floor(yy).astype(int), 0, H - 1); y1 = np.clip(y0 + 1, 0, H - 1)
    fy = (yy - np.floor(yy))[..., None]
    cols = np.arange(W)[None, :]
    a = a[y0, cols] * (1 - fy) + a[y1, cols] * fy
    ppd = W / 360.0                                # pixels per degree, square pixels
    el_top, el_bot = h0 / ppd, (h0 - H) / ppd
    sun_el = (h0 - sun_y) / ppd
    print('horizon row %.1f: panorama covers %.1f .. %.1f deg; sun at x %d, elevation %.2f' % (h0, el_top, el_bot, sun_x, sun_el))
    # roll so that the sun is in the middle column
    a = np.roll(a, int(round(W / 2 - sun_x)), axis=1)
    # resample to the output sphere: width x width/2, el +90 .. -90
    Wo, Ho = width, width // 2
    ppo = Wo / 360.0
    small = np.asarray(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).resize((Wo, int(round(H * Wo / W))), Image.LANCZOS)).astype(np.float32)
    hs = small.shape[0]
    out_el = 90 - (np.arange(Ho) + 0.5) / ppo        # elevation of each output row
    src_row = (el_top - out_el) * ppo - 0.5           # row in `small`
    res = np.zeros((Ho, Wo, 3), np.float32)
    inside = (src_row >= 0) & (src_row <= hs - 1)
    r0 = np.clip(np.floor(src_row).astype(int), 0, hs - 1); r1 = np.clip(r0 + 1, 0, hs - 1)
    fr = (src_row - np.floor(src_row))[:, None, None]
    res[:] = small[r0] * (1 - fr) + small[r1] * fr
    # above: blend the top rows (blurred across) into a zenith colour
    band = 24
    top_c = wrap_smooth(small[:band].mean(0, keepdims=True), 300)[0]              # (Wo, 3)
    zen = top_c.mean(0) * np.array([0.92, 0.95, 1.0])
    above = out_el > el_top - 8
    t = np.clip((out_el[above] - (el_top - 8)) / 22.0, 0, 1)[:, None, None]
    tt = np.clip((out_el[above] - (el_top - 8)) / 8.0, 0, 1)[:, None, None]       # 8 degree crossfade
    ext = top_c[None] * (1 - t) + zen[None, None] * t
    ext = wrap_smooth(ext, 4)
    res[above] = res[above] * (1 - tt) + ext * tt
    # below: the bottom rows' colour, darkening a little toward the nadir
    bot_c = wrap_smooth(small[-3 * band:].mean(0, keepdims=True), 260)[0]
    far = np.abs(np.arange(Wo) - Wo / 2) > Wo * 0.25          # away from the glitter path (the sun is in the middle)
    nadir = small[-3 * band:, far].reshape(-1, 3).mean(0) * 0.8
    bot_c = bot_c * 0.6 + nadir / 0.8 * 0.4
    below = out_el < el_bot + 7
    t = np.clip(((el_bot + 7) - out_el[below]) / 18.0, 0, 1)[:, None, None]
    tt = np.clip(((el_bot + 7) - out_el[below]) / 7.0, 0, 1)[:, None, None]
    ext = bot_c[None] * (1 - t) + nadir[None, None] * t
    res[below] = res[below] * (1 - tt) + ext * tt
    Image.fromarray(np.clip(res + 0.5, 0, 255).astype(np.uint8)).save(out)
    meta = dict(sun_el=sun_el, el_top=el_top, el_bot=el_bot, width=Wo)
    json.dump(meta, open(os.path.splitext(out)[0] + '.json', 'w'), indent=1)
    print('wrote', out, meta)


if __name__ == '__main__':
    main()
