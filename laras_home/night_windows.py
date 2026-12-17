"""Night variants of the Westborough shop and house textures.

Usage: python -B -I night_windows.py DAY_TEX OUT_TEX --texconv texconv
Optional --references points to square relighting studies named <day id>.jpg
or .png. Only positive, warm illumination inside the original panes is used.
The game controls overall darkness, so never darken the facade in these maps.
"""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile

import numpy as np
from PIL import Image


DAY = (6103, 6104, 6105, 6106, 6107, 6109, 6110, 6111)
BULB = 6322
SIZE = 512
MIPS = 6
Y, X = np.ogrid[:SIZE, :SIZE]


def intervals(axis, limits):
    """Pairs of pixel boundaries, excluding the sash bars."""
    return np.logical_or.reduce([(axis >= lo) & (axis < hi)
                                 for lo, hi in zip(limits[::2], limits[1::2])])


def panes(xs, ys):
    return intervals(X, xs) & intervals(Y, ys)


def pool(x, y, width, height):
    return np.exp(-.5*(((X-x)/width)**2+((Y-y)/height)**2))


def lighting(tid, rgb):
    """Per-pane transmission and warm pools around lamps already in the texture."""
    if tid == 6103:  # Bookshop
        glass = panes((46,61,64,114,117,133,141,157,160,211,214,229,
                       238,253,256,307,310,325,336,350), (116,132,135,389,393,408))
        fan = panes((374,385,388,445,448,459), (127,137,140,192,195,205))
        door = panes((380,390,393,440,443,453), (236,247,250,375,378,388))
        lamp = pool(195,194,68,92)
        return glass*(.36+.92*lamp+.28*pool(278,353,86,59)) + fan*.56 + door*.32
    if tid == 6104:  # Two brick terrace windows, one dim
        rows = (97,172,176,251,257,332,336,410)
        left = panes((80,110,113,143,147,176), rows)
        right = panes((336,366,369,399,403,432), rows)
        return left*(.14+.6*pool(163,307,45,76)) + right*(.45+.8*pool(399,294,49,78))
    if tid == 6105:  # Arched townhouse
        rows = (177,230,233,285,291,343,346,399)
        left = panes((77,110,114,147,150,184), rows)
        right = panes((328,361,365,398,401,435), rows)
        arch = ((X-130)**2+(Y-159)**2 < 54**2) & (Y < 158)
        fan = arch*np.clip((rgb[...,0]-29)/26, 0, 1)
        return left*(.45+.78*pool(111,315,50,86)) + right*(.12+.21*pool(400,315,42,79)) + fan*.39
    if tid == 6106:  # Entrance and porch lantern
        glass = panes((330,363,367,400,403,436), (147,193,196,241,248,293,296,342))
        arch = ((X-129)**2+(Y-194)**2 < 54**2) & (Y < 194)
        fan = arch*np.clip((113-rgb[...,0])/56, 0, 1)
        lamp = panes((248,267), (220,245))
        return glass*(.39+.72*pool(408,274,46,80)) + fan*.65 + lamp*.93
    if tid == 6107:  # Bay window, with a flower box across the two centre panes
        cols = (148,177,204,248,264,308,335,367)
        upper = panes(cols, (135,185))
        glass = panes(cols, (204,286,291,378))
        # Fade behind the silhouette of the geraniums, leaving the petals alone.
        centre = (204 <= X) & (X < 308)
        pink = (Y >= 340) & (rgb[...,0] > rgb[...,1]+25)
        glass = glass*np.where(centre, np.clip((355-Y)/16, 0, 1)*(~pink), 1)
        lamps = pool(212,309,25,44) + pool(298,309,25,44)
        return upper*.33 + glass*(.33+.69*lamps)
    if tid == 6109:  # Antiques
        windows = panes((47,83,87,122,125,161,351,386,390,425,429,465),
                        (122,185,189,254,258,322,326,391))
        fan = panes((215,239,243,269,273,297), (133,205))
        door = panes((221,238,241,271,274,291), (233,250,254,357,361,378))
        lamps = panes((165,182,331,347), (219,240))
        pools = pool(111,223,55,84) + pool(400,223,55,84)
        return windows*(.39+.88*pools) + fan*.52 + door*.34 + lamps
    if tid == 6110:  # Pots on the right-hand sill
        rows = (131,190,194,254,261,321,325,385)
        left = panes((73,108,112,146,150,185), rows)
        right = panes((327,362,366,401,404,439), rows)
        rim = 391 - 9*pool(402,384,9,28) - 21*pool(428,372,11,32)
        right = right*np.clip((rim-Y)/11, 0, 1)
        return left*(.13+.42*pool(126,294,38,52)) + right*(.39+.7*pool(415,296,42,69))
    if tid == 6111:  # Bakery above, public house below. Don't bleed across the atlas.
        bakery = sum(pool(x,25,39,102) for x in (49,154,256,357,463))
        bar = sum(pool(x,370,38,53) for x in (0,161,351,511))
        bar += pool(43,407,48,45) + pool(467,407,48,45)
        return (Y < 221)*(.14+.63*bakery) + ((Y >= 300) & (Y < 454))*(.19+.79*bar)
    raise ValueError(tid)


def relight(tid, pixels, reference=None):
    rgb = pixels[..., :3].astype(np.float32)
    strength = lighting(tid, rgb)[..., None]
    # Keep the shop displays legible. Dark wood and small objects behind glass
    # receive less light than lace, paper and the lamps themselves.
    luma = rgb @ np.array([.299, .587, .114], dtype=np.float32)
    shop = tid in (6103, 6109, 6111)
    boost = (.035 if shop else .24) + .86*np.clip((luma-12)/92, 0, 1)
    light = np.array([255, 156, 62]) * boost[..., None]
    if reference is not None:
        with Image.open(reference) as img:
            if img.width != img.height:
                raise ValueError(f'expected a square reference: {reference}')
            guide = np.asarray(img.convert('RGB').resize((SIZE, SIZE), Image.Resampling.LANCZOS),
                               dtype=np.float32)
        # Preserve the supplied framing even if the study shifted slightly.
        warmth = np.clip((guide[...,0]-guide[...,2]-8)/48, 0, 1)
        add = np.maximum(guide-rgb, 0)*warmth[..., None]
        light[...,0] *= 1 + .18*warmth
        light[...,2] *= 1 - .34*warmth
        light += add*(.35 if shop else 1.15)
    # Soft shoulder for bright highlights, with a strict zero outside each pane.
    headroom = 255-rgb
    lifted = headroom * (-np.expm1(-strength*light/np.maximum(headroom, 1)))
    out = pixels.copy()
    out[..., :3] = np.rint(rgb+lifted).astype(np.uint8)
    return out


def bc7(path):
    data = path.read_bytes()
    # Six mip levels, one DX10 2D BC7_UNORM surface, 16 bytes per 4x4 texels.
    length = 148 + sum((SIZE >> level)**2 for level in range(MIPS))
    if (len(data) != length or data[:4] != b'DDS ' or data[84:88] != b'DX10'
            or struct.unpack_from('<II', data, 12) != (SIZE, SIZE)
            or struct.unpack_from('<I', data, 28)[0] != MIPS
            or struct.unpack_from('<IIII', data, 128) != (98, 3, 0, 1)):
        raise ValueError(f'{path}: expected {SIZE} x {SIZE} BC7_UNORM, {MIPS} mips')
    return data


def patch(day, night, changed):
    """Copy unchanged 4x4 blocks bit for bit, including the smaller mip levels."""
    merged = bytearray(day)
    offset = 148
    for level in range(MIPS):
        n = SIZE >> level
        blocks = changed.reshape(n//4, 4, n//4, 4).any(axis=(1, 3)).ravel()
        target = np.frombuffer(merged, np.uint8, n*n, offset).reshape(-1, 16)
        source = np.frombuffer(night, np.uint8, n*n, offset).reshape(-1, 16)
        target[blocks] = source[blocks]
        offset += n*n
        changed = changed.reshape(n//2, 2, n//2, 2).any(axis=(1, 3))
    return merged


def bulb():
    pixels = np.full((SIZE, SIZE, 4), 255, np.uint8)
    # Neutral glass for vertex-tinted lamps, full white across the centre.
    shade = np.clip(((X-255.5)**2+(Y-255.5)**2)/256**2-.25, 0, 1)
    pixels[..., :3] = np.rint(255-21*shade[..., None]).astype(np.uint8)
    return pixels


def build(day_tex, out_tex, texconv, references=None):
    if day_tex.resolve() == out_tex.resolve():
        raise ValueError('Use a separate staging directory for night textures')
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        originals = {}
        for tid in DAY:
            src = day_tex / f'{tid}.DDS'
            raw = bc7(src)
            with Image.open(src) as img:
                pixels = np.asarray(img.convert('RGBA'))
            ref = None
            if references:
                ref = next((p for p in (references/f'{tid}.jpg', references/f'{tid}.png')
                            if p.is_file()), None)
            result = relight(tid, pixels, ref)
            originals[tid+210] = raw, (pixels != result).any(axis=2)
            Image.fromarray(result).save(work/f'{tid+210}.png')
        Image.fromarray(bulb()).save(work/f'{BULB}.png')
        ids = [*originals, BULB]
        subprocess.run([str(texconv), '-nologo', '-f', 'BC7_UNORM', '-m', str(MIPS),
                        '-if', 'BOX', '-o', str(work), *(str(work/f'{i}.png') for i in ids)],
                       check=True)
        encoded = {i: bc7(work/f'{i}.DDS') for i in ids}
        out_tex.mkdir(parents=True, exist_ok=True)
        for i, data in encoded.items():
            if i in originals:
                raw, changed = originals[i]
                data = patch(raw, data, changed)
            (out_tex/f'{i}.DDS').write_bytes(data)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('day_tex', type=Path)
    parser.add_argument('out_tex', type=Path)
    parser.add_argument('--texconv', default=os.environ.get('TEXCONV', 'texconv'))
    parser.add_argument('--references', type=Path)
    args = parser.parse_args()
    build(args.day_tex, args.out_tex, args.texconv, args.references)
