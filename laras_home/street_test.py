"""Offline checks for optional Westborough surfaces. Run with python -I street_test.py."""
from pathlib import Path
import sys
import unittest

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from market_mews import Street
from street_finish import Streets, PICTURES
import trg


class StreetTest(unittest.TestCase):
    def test_pavement_and_bays(self):
        # Deliberately put all added layers past 255.
        pack = Streets.__new__(Streets)
        pack.layers = {n: k + 256 for k, n in enumerate(PICTURES)}
        panel = np.array([[0, 0, 0], [2048, 0, 0], [2048, 1280, 0], [0, 1280, 0]])
        pavement = np.array([[0, 0, 2048], [1024, 0, 2048], [1024, 0, 0], [0, 0, 0]])
        mats = ['walk', 'shop', 'shop', 'grass']
        quads = np.array([pavement, panel, panel + [2048, 0, 0], pavement])
        v = np.zeros(16, trg.VDT)
        v['n'][:, 3] = 1
        v['l'][:, 3] = 106
        tints = np.ones((len(v), 3))
        old = {name: (None, None, (1., 1., 1.)) for name in mats}
        pack.paint(v, quads, mats, tints, old)
        self.assertEqual(v['n'][::4, 3].tolist(),
                         [pack.layers[6101], pack.layers[6103], pack.layers[6109], 1])
        self.assertEqual(v['l'][:4, 3].tolist(), [0, 128, 128, 0])
        self.assertEqual(v['c'][:4, 3].tolist(), [0, 0, 255, 255])
        self.assertEqual(v['l'][-4:, 3].tolist(), [106] * 4)
        np.testing.assert_array_equal(tints[-4:], 1.)
        self.assertTrue(np.isfinite(tints).all())

    def test_lantern_preserves_classic_material(self):
        from unittest.mock import patch
        import architecture
        import westborough as wb
        with patch.dict(wb.M), patch.dict(wb.UV):
            architecture.materials({})
            fallback = wb.M['lantern']
            self.assertEqual(fallback, wb.M['bulb'])
            architecture.materials({6322: 271})
            self.assertEqual(wb.M['lantern'][0], 6322)
            # Classic vertex deduplication also depends on the RGB tint.
            self.assertEqual(wb.M['lantern'][2:], fallback[2:])

    def test_night_blocks(self):
        import night_windows as night
        from layby import NIGHT_IDS
        self.assertEqual(NIGHT_IDS, tuple(i+210 for i in night.DAY) + (night.BULB,))
        sizes = [night.SIZE >> i for i in range(night.MIPS)]
        length = 148 + sum(n*n for n in sizes)
        changed = np.zeros((night.SIZE, night.SIZE), bool)
        changed[13, 41] = True
        data = night.patch(bytes(length), bytes([255])*length, changed)
        self.assertEqual(data[:148], bytes(148))
        pos = 148
        for i, n in enumerate(sizes):
            blocks = np.frombuffer(data, np.uint8, n*n, pos).reshape(n//4, n//4, 16)
            self.assertEqual(np.count_nonzero(blocks), 16)
            self.assertTrue((blocks[13 >> (i+2), 41 >> (i+2)] == 255).all())
            pos += n*n

    def test_shop_displays(self):
        for layers in ({}, {6111: 262, 6103: 254, 6107: 258, 6109: 260}):
            shop = Street(layers).build()
            v = shop.vertices(9)
            self.assertEqual(set(v['n'][:, 3]), {9, *layers.values()})
            self.assertTrue((v['n'][:, 3].reshape(-1, 4) == v['n'][::4, 3, None]).all())
            if not layers:
                self.assertTrue((v['l'][:, 3] == 106).all())
                continue
            self.assertEqual(len(shop.displays), 11)
            self.assertEqual(set(v['c'][v['n'][:, 3] == 262, 3]), {4, 123, 132, 251})


if __name__ == '__main__':
    unittest.main()
