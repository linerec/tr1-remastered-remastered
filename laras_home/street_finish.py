"""Optional Westborough HD surfaces. The classic room and all collision stay as built."""
from pathlib import Path
import shutil
import struct

import numpy as np

import trg

# HD picture and vertex colour. Paint, brass, road markings and foliage keep their own swatches.
SURFACES = {
    'road':   (6100, (1.00, 1.06, 1.13)),
    'walk':   (6101, (0.93, 0.95, 0.97)),
    'court':  (6101, (1.03, 1.01, 0.97)),
    'brick':  (6102, (1.02, 0.99, 0.95)),
    'brick2': (6102, (0.85, 0.86, 0.90)),
    'shop':   (6103, (1.25, 1.20, 1.12)),
    'sash':   (6104, (1.07, 1.03, 1.00)),
    'pale':   (6105, (1.00, 1.01, 1.03)),
    'door':   (6106, (1.07, 1.05, 1.03)),
    'bay':    (6107, (1.01, 1.00, 0.97)),
    'base':   (6108, (0.87, 0.87, 0.87)),
    'cap':    (6108, (0.97, 0.98, 1.00)),
    'ital':   (6105, (1.04, 1.00, 0.94)),
}
PICTURES = sorted({id for id, _ in SURFACES.values()} | {6109, 6110, 6111})


def checked(path):
    """The same format that the game's level loader and trr_materials accept."""
    with path.open('rb') as f:
        header = f.read(148)
    if (len(header) != 148 or header[:4] != b'DDS ' or header[84:88] != b'DX10'
            or struct.unpack_from('<II8xI', header, 12) != (512, 512, 6)
            or struct.unpack_from('<I', header, 128)[0] != 98 or path.stat().st_size != 349588):
        raise ValueError(f'expected a 512 square, six-level BC7_UNORM texture in {path}')
    return path


class Streets:
    def __init__(self, root, level):
        self.root = Path(root)
        self.ids = [i for i in PICTURES if (self.root / 'TEX' / f'{i}.DDS').is_file()]
        if not self.ids:
            raise ValueError('no Westborough pictures under TEX')
        if set(self.ids).intersection(level['ids']):
            raise ValueError('Westborough picture numbers already in use')
        self.files = []
        for i in self.ids:
            self.files.append(checked(self.root / 'TEX' / f'{i}.DDS'))
            height = self.root / 'trr_materials' / f'{i}.DDS'
            if height.exists():
                self.files.append(checked(height))
        for i in (17, 23, 25, 34):  # the existing hall floor and oak panelling
            height = self.root / 'trr_materials' / f'{i}.DDS'
            if height.exists() and i in level['ids']:
                self.files.append(checked(height))
        trg.append_pictures(level, self.ids)
        self.layers = {i: level['ids'].index(i) + 1 for i in self.ids}

    @classmethod
    def existing(cls, layers):
        """Paint extra geometry with textures already in an assembled level."""
        obj = cls.__new__(cls)
        obj.files = []
        obj.ids = [i for i in PICTURES if i in layers]
        obj.layers = {i: layers[i] for i in obj.ids}
        return obj

    def copy(self, dest):
        for src in self.files:
            folder = dest / src.parent.name
            folder.mkdir(exist_ok=True, parents=True)
            shutil.copyfile(src, folder / src.name)

    def paint(self, v, quads, mats, tint, old):
        """Apply after the classic brightness has been computed. Quads use the original winding."""
        layer = v['n'][:, 3].reshape(-1, 4)
        u = v['l'][:, 3].reshape(-1, 4)
        t = v['c'][:, 3].reshape(-1, 4)
        shades = tint.reshape(-1, 4, 3)
        for j, name in enumerate(mats):
            if name not in SURFACES:
                continue
            picture, colour = SURFACES[name]
            q = quads[j]
            # Alternate shop windows every two sectors along a street, independent of the camera.
            if name in ('shop', 'sash', 'pale'):
                key = (int(q[0, 0]) // 1024 + 5 * (int(q[0, 2]) // 1024) + int(q[0, 1]) // 256)
                if name == 'shop' and 6109 in self.layers and (key // 2) % 2:
                    picture, colour = 6109, (1.18, 1.13, 1.07)
                if name in ('sash', 'pale') and 6110 in self.layers and key % 7 == 0:
                    picture = 6110
            if picture not in self.layers:
                continue
            layer[j] = self.layers[picture]
            shades[j] *= np.divide(colour, old[name][2])
            w, h = 255, 255
            if name in ('road', 'walk', 'court'):
                # Merged ground rectangles are 1..3 sectors wide. A half-width slab gets half a tile.
                span = 3072 if name != 'walk' else 2048
                w = max(1, min(255, round(255 * abs(int(q[1, 0] - q[0, 0])) / span)))
                h = max(1, min(255, round(255 * abs(int(q[2, 2] - q[1, 2])) / span)))
            elif name in ('base', 'cap', 'brick', 'brick2'):
                # Keep the grain on narrow stone string courses and projecting sills.
                w = min(255, max(2, round(np.linalg.norm(q[1] - q[0]) * 255 / 2048)))
                h = min(255, max(2, round(np.linalg.norm(q[2] - q[1]) * 255 / 1536)))
            u[j] = (0, w, w, 0)
            t[j] = (0, 0, h, h)

    def trim(self, b, box, heights):
        """HD-only masonry at street level. The caps cast narrow shadows along the facade."""
        b.hd_mode = True
        try:
            self.kerbs(b, box, heights)
            for q, n, material, *_ in b.faces:
                if material not in ('sash', 'pale', 'ital', 'bay', 'shop', 'door'):
                    continue
                if SURFACES[material][0] not in self.layers or n[1] or q[0][1] < -3200:
                    continue
                dx, _, dz = n
                plane = q[0][0 if dx else 2] / 1024
                a, end = sorted((q[0][2 if dx else 0] / 1024, q[1][2 if dx else 0] / 1024))
                lo, hi = (2560 - q[2][1]) / 256, (2560 - q[0][1]) / 256
                if end - a < .75 or hi - lo < 2.5:
                    continue

                def moulding(left, right, bottom, top, out, surface):
                    # The inside edge is behind the wall, keeping the rear out of the depth buffer.
                    along = (left + right) / 2
                    across = plane + (dx + dz) * (out / 2 - .006)
                    w = right - left
                    if dx:
                        b.box(across, along, out + .012, w, bottom, top, surface)
                    else:
                        b.box(along, across, w, out + .012, bottom, top, surface)

                if lo == 0:
                    if material != 'shop':
                        moulding(a, end, 0, .26, .035, 'base')
                    moulding(a, end, hi - .09, hi + .02, .063, 'iron' if material == 'shop' else 'cap')
                    if material == 'shop':
                        moulding(a, end, hi - .14, hi - .09, .041, 'gold')
                else:
                    moulding(a, end, lo, lo + .14, .055, 'cap')
                    if material == 'sash':
                        for centre in (.25, .75):
                            x = a + (end - a) * centre
                            w = (end - a) * .142
                            sill = lo + (hi - lo) * .145
                            moulding(x - w, x + w, sill, sill + .09, .054, 'cap')
        finally:
            b.hd_mode = False

    def kerbs(self, b, box, heights):
        if 6101 not in self.layers:
            return
        x0, z0, x1, z1 = box
        for x in range(x0, x1):
            for z in range(z0, z1):
                if heights.get((x, z)) != 0 or b.surface(x, z, 0) != 'walk':
                    continue
                for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    if heights.get((x + dx, z + dz)) != 0:
                        continue
                    if b.surface(x + dx, z + dz, 0) != 'road':
                        continue
                    b.box(x + .5 + dx * .438, z + .5 + dz * .438, .12 if dx else .99, .99 if dx else .12,
                          -.01, .074, 'base', 'cap')
