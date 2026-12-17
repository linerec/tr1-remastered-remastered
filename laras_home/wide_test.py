"""TRG encoding regression tests. Run with python -I wide_test.py."""
from pathlib import Path
import struct
import sys
import unittest

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import trg


class WideTest(unittest.TestCase):
    def test_encoding(self):
        weights = [0, 1, 3, 4, 7, 8, 12, 16384, 32759, 32760, 32763, 32764, 32767]
        v = np.zeros(len(weights) * 2048, trg.VDT)
        v['n'][:, :3] = [0, 127, 254]
        v['l'][:] = [20, 255, 40, 30]
        v['c'][:] = [45, 78, 112, 90]
        v['p'][:, 3] = np.tile(weights, 2048)
        v['n'][:, 3] = np.repeat(np.arange(2048), len(weights))
        raw = trg.packed_vertices(v).tobytes()
        self.assertEqual(len(raw), 20 * len(v))
        for i, (p3, n3) in enumerate(struct.iter_unpack('<6xh3xB8x', raw)):
            layer, slot = divmod(i, len(weights))
            w = weights[slot]
            self.assertEqual(n3, layer & 255)
            self.assertEqual(p3, w if layer <= 255 else -1 - ((layer >> 8) << 12 | min(4095, (w + 4) // 8)))
        restored = trg.read_vertices(struct.pack('<III', 1, len(v), 0) + raw)
        np.testing.assert_array_equal(restored[:256 * len(weights)], v[:256 * len(weights)])
        np.testing.assert_array_equal(restored['n'], v['n'])
        self.assertEqual(trg.packed_vertices(restored).tobytes(), raw)
        self.assertEqual(int(restored['p'][-1, 3]), 32760)

    def test_invalid(self):
        for layer, weight in [(2048, 0), (0, -1), (300, -32768)]:
            v = np.zeros(1, trg.VDT)
            v['n'][0, 3], v['p'][0, 3] = layer, weight
            with self.assertRaises(ValueError):
                trg.packed_vertices(v)

    def test_budget(self):
        ids = list(range(2042))
        self.assertEqual(trg.check_budget(ids, [1, 2, 3000, 3000]), 2047)
        with self.assertRaises(ValueError):
            trg.check_budget(ids, [3000, 3001])
        with self.assertRaises(ValueError):
            trg.check_budget([0] * 2044)

    def test_append(self):
        v = np.zeros(7, trg.VDT)
        v['n'][:, 3] = [0, 1, 250, 251, 252, 253, 254]
        r = struct.Struct('<i4f6i')
        room = r.pack(13, 0, 250, 251, 2.5, *range(6)) + r.pack(0, 251, 1, 1, 1, *range(6))
        t = dict(ids=list(range(250)), rooms=[dict(r44=room)],
                 blob=struct.pack('<II', 0, len(v)) + trg.packed_vertices(v).tobytes() + b'tail')
        trg.append_pictures(t, range(250, 520))
        self.assertEqual(trg.read_vertices(t['blob'])['n'][:, 3].tolist(), [0, 1, 250, 521, 522, 523, 524])
        self.assertTrue(t['blob'].endswith(b'tail'))
        self.assertEqual(t['rooms'][0]['r44'], r.pack(13, 0, 250, 521, 2.5, *range(6)) + room[r.size:])
        self.assertEqual(t['ids'], list(range(520)))


if __name__ == '__main__':
    unittest.main()
