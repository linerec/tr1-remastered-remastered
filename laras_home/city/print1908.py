"""Run with the directory holding print1908.png. Writes data/print1908.dds."""
from pathlib import Path
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageOps


def silver(source, rng):
    # Trim the left and foot of the plate to place the palm on the pale tile.
    w, h = source.size
    im = ImageOps.fit(source.crop((15, 0, w, h-12)).convert("L"), (1024, 819), Image.Resampling.LANCZOS)
    grey = np.asarray(im, dtype=np.float32)
    y, x = np.mgrid[:819, :1024]
    grey += rng.normal(0, 1.8, x.shape)

    # A faint whorl in the skylight. Break the ridges where the grease ran out.
    a = (x - 207) * .88 + (y - 38) * .47
    b = (y - 38) * .88 - (x - 207) * .47
    d = np.hypot(a + 4 * np.sin(b * .09), b * .71)
    ridges = np.sin(d * 1.6 + np.arctan2(b, a))
    grey -= np.exp(-(d / 24)**3) * (9 + 9 * ridges) * rng.uniform(.35, 1.45, d.shape)

    # The paper turned up once at the lower left.
    fold = x * .71 + 819 - y - 65 + .35 * np.sin(x * .21) + rng.normal(0, .23, x.shape)
    grey += (fold < 0) * 5 + 52 * np.exp(-fold**2) - 27 * np.exp(-((fold - 1.7) / 1.2)**2)
    edge = np.minimum(np.minimum(x, 1023-x), np.minimum(y, 818-y))
    edge = edge + .65*np.sin(.054*x+.036*y) + rng.normal(0, .46, x.shape)
    grey = 9 + (grey - 9) * np.clip((edge-3.8)*.72, 0, 1)
    return Image.fromarray(np.clip(grey, 0, 255).astype('uint8'))


def mount(print_, rng):
    y, x = np.mgrid[:916, :1120]
    outside = np.maximum(abs(x-559.5)-512, abs(y-457)-409.5)
    dist = np.minimum(np.minimum(x, 1119-x), np.minimum(y, 915-y))
    paper = 211 + rng.normal(0, 2.7, x.shape)
    paper -= 63*np.exp(-dist/6) + 33*np.exp(-np.maximum(outside, 0)/2.2)
    card = Image.fromarray(paper.astype('uint8'))
    card.paste(print_, (48, 48))
    pencil = Image.new("L", (1120, 48))
    font = ImageFont.truetype("segoesc.ttf", 25)
    ImageDraw.Draw(pencil).text((560, 21), "Home. Private platform. 1908.",
                                font=font, anchor="mm", fill=193, stroke_width=0)
    ink = np.asarray(pencil.rotate(.45, resample=Image.Resampling.BICUBIC))
    card.paste(32, (0, 868), Image.fromarray((ink*rng.uniform(.8, 1.2, ink.shape)).astype('uint8')))
    return card


def bc1(im):
    # Monochrome endpoints. Refine both against the four interpolants of each block.
    w, h = im.size
    p = np.pad(np.asarray(im, np.float32), ((0, -h % 4), (0, -w % 4)), mode='edge')
    p = p.reshape((h+3)//4, 4, (w+3)//4, 4).transpose(0, 2, 1, 3).reshape(-1, 16)
    lo, hi = p.min(1), p.max(1)
    for _ in range(2):
        t = np.clip(np.rint((p-lo[:, None])*3 / np.maximum(hi-lo, 1)[:, None]), 0, 3)/3
        u = 1 - t
        aa, ab, bb = (u*u).sum(1), (u*t).sum(1), (t*t).sum(1)
        a, b = (p*u).sum(1), (p*t).sum(1)
        det = aa*bb - ab*ab
        lo = np.where(det > 0, (a*bb-b*ab)/np.maximum(det, .01), lo)
        hi = np.where(det > 0, (b*aa-a*ab)/np.maximum(det, .01), hi)
    table = np.arange(64, dtype=np.uint32)
    rb = np.rint(table*31/63).astype(np.uint32)
    rgb = rb*2049 + table*32
    value = (.5*((rb << 3) | (rb >> 2)) + .5*((table << 2) | (table >> 4))).astype(np.float32)
    def nearest(v):
        return np.searchsorted((value[:-1]+value[1:])*.5, v)
    i = np.minimum(62, nearest(lo))
    j = np.maximum(i+1, nearest(hi))
    q = (p-value[i, None])*3 / (value[j]-value[i])[:, None]
    code = np.array([1, 3, 2, 0], np.uint32)[np.clip(np.rint(q), 0, 3).astype(int)]
    bits = np.bitwise_or.reduce(code << np.arange(0, 32, 2, dtype=np.uint32), axis=1)
    return np.stack((rgb[j] + (rgb[i] << 16), bits), axis=1).astype('<u4').tobytes()


def bake(folder):
    rng = np.random.default_rng(1908)
    plate = silver(Image.open(folder/'print1908.png'), rng)
    plate.save(folder/'silver.png')
    card = mount(plate, rng)
    card.save(folder/'mount.png')
    w, h = card.size
    levels = max(w, h).bit_length()
    data = folder/'data'
    data.mkdir(exist_ok=True)
    path = data/'print1908.dds'
    with path.open('wb') as f:
        f.write(struct.pack('<4s31I', b'DDS ', 124, 0xa1007, h, w, w*h//2, 0, levels,
                            *([0]*11), 32, 4, 0x31545844, *([0]*5), 0x401008, 0, 0, 0, 0))
        for n in range(levels):
            size = max(w >> n, 1), max(h >> n, 1)
            f.write(bc1(card.resize(size, Image.Resampling.LANCZOS)))
    print(path, path.stat().st_size, 'bytes,', levels, 'levels')


if __name__ == '__main__':
    bake(Path(sys.argv[1]))
