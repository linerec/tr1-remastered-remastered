"""Bake a sky panorama into the sky dome's own textures.

The HD sky is the TRG's last room: a dome of about 2048 radius drawn around the camera, 20 tiles of 512 x 512
(GYM: ids 2000-2020, a horizon band of 8, a cap of 4, a lower band of 8). The dome's geometry and UVs stay as
they are; every texel of every tile gets the colour of the panorama in the direction of the dome point it shows.

    sky = Dome(trg_path)
    imgs = sky.bake(sample, size=512)      # {tile id: HxWx3 uint8}; sample(dirs (n,3), y down) -> (n,3) floats 0..1

Directions are TR axes: x east, y down, z north, from the dome centre CY (y of the eye in dome coordinates).
"""
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg  # noqa: E402

VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
CY = 0.0            # the dome's eye height (dome coordinates); the original horizon band ends at y = +320


class Dome:
    def __init__(self, path):
        T = read_trg(path, False)
        blob = T['blob']
        ni, nv = struct.unpack_from('<II', blob, 0)
        idx = np.frombuffer(blob, '<u4', ni, 8)
        V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
        sky = T['rooms'][-1]
        tris = []
        for k in range(sky['n44']):
            rec = struct.unpack_from('<iffffiiiiii', sky['r44'], k * 44)
            s, tot = rec[5], rec[6] + rec[8] + rec[10]
            tris.append(idx[s:s + tot])
        t = np.concatenate(tris).reshape(-1, 3)
        self.P = V['p'][t][:, :, :3].astype(float)                     # (n, 3 corners, xyz)
        self.UV = np.stack([V['l'][t][:, :, 3], V['c'][t][:, :, 3]], -1).astype(float)   # 0..255
        lay = V['n'][t][:, 0, 3].astype(int)
        self.ids = np.array([T['ids'][l - 1] for l in lay])
        self.tiles = sorted(set(self.ids.tolist()))

    def bake(self, sample, size=512, cy=CY, pad=2):
        """-> {id: (size, size, 3) uint8}. Texels outside every triangle get the nearest triangle's colour
        (pad pixels around each triangle are filled by dilation, for the sampler's filtering)."""
        out = {}
        for tid in self.tiles:
            img = np.zeros((size, size, 3), float)
            hit = np.zeros((size, size), bool)
            for P, UV in zip(self.P[self.ids == tid], self.UV[self.ids == tid]):
                uv = UV / 255.0 * size                                   # texel space (u right, v down)
                x0, y0 = np.floor(uv.min(0) - pad).astype(int)
                x1, y1 = np.ceil(uv.max(0) + pad).astype(int)
                x0, y0 = max(x0, 0), max(y0, 0); x1, y1 = min(x1, size - 1), min(y1, size - 1)
                if x1 < x0 or y1 < y0:
                    continue
                gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
                a, b, c = uv
                m = np.array([[b[0] - a[0], c[0] - a[0]], [b[1] - a[1], c[1] - a[1]]])
                if abs(np.linalg.det(m)) < 1e-9:
                    continue
                mi = np.linalg.inv(m)
                d = np.stack([gx - a[0], gy - a[1]], -1) @ mi.T
                w1, w2 = d[..., 0], d[..., 1]
                w0 = 1 - w1 - w2
                # inside, with a margin of pad texels (the barycentrics extrapolate: same plane)
                tol = pad / max(1.0, np.abs(m).max())
                inside = (w0 > -tol) & (w1 > -tol) & (w2 > -tol)
                if not inside.any():
                    continue
                pts = w0[..., None] * P[0] + w1[..., None] * P[1] + w2[..., None] * P[2]
                pts = pts[inside]
                dirs = pts - np.array([0.0, cy, 0.0])
                dirs /= np.linalg.norm(dirs, axis=1, keepdims=True)
                col = sample(dirs)
                yy = (gy[inside] - 0.5).astype(int); xx = (gx[inside] - 0.5).astype(int)
                strict = (w0[inside] >= 0) & (w1[inside] >= 0) & (w2[inside] >= 0)
                # strict texels win; margin texels only where nothing else wrote yet
                put = strict | ~hit[yy, xx]
                img[yy[put], xx[put]] = col[put]
                hit[yy[put], xx[put]] = True
            out[tid] = np.clip(img * 255 + 0.5, 0, 255).astype(np.uint8)
        return out

    def directions(self):
        """(elevation deg, azimuth deg) of every dome corner, for checks"""
        p = self.P.reshape(-1, 3) - np.array([0.0, CY, 0.0])
        el = np.degrees(np.arctan2(-p[:, 1], np.hypot(p[:, 0], p[:, 2])))
        az = np.degrees(np.arctan2(p[:, 0], p[:, 2]))
        return el, az


def equirect_sampler(img, az0=0.0, el_top=90.0, el_bot=-90.0, cap=None):
    """sample(dirs) for an equirectangular RGB float image (H, W, 3): column 0 at azimuth az0 - 180 (azimuth
    measured from +z (north) toward +x (east), degrees), rows from el_top down to el_bot. Above el_top the
    colour `cap` (callable el, az -> rgb) or the top row's mean blended toward the zenith."""
    H, W, _ = img.shape

    def bil(fx, fy):
        fx = np.mod(fx, W); fy = np.clip(fy, 0, H - 1.001)
        x0 = np.floor(fx).astype(int); y0 = np.floor(fy).astype(int)
        tx = (fx - x0)[:, None]; ty = (fy - y0)[:, None]
        x1 = (x0 + 1) % W; y1 = np.minimum(y0 + 1, H - 1)
        return (img[y0, x0] * (1 - tx) * (1 - ty) + img[y0, x1] * tx * (1 - ty) +
                img[y1, x0] * (1 - tx) * ty + img[y1, x1] * tx * ty)

    def sample(d):
        el = np.degrees(np.arctan2(-d[:, 1], np.hypot(d[:, 0], d[:, 2])))
        az = np.degrees(np.arctan2(d[:, 0], d[:, 2]))
        fx = (az - az0 + 180.0) / 360.0 * W - 0.5
        fy = (el_top - el) / (el_top - el_bot) * H - 0.5
        col = bil(fx, fy)
        if cap is not None:
            above = el > el_top
            if above.any():
                col[above] = cap(el[above], az[above], col[above])
        return col
    return sample
