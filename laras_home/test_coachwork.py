"""Offline checks for the town bus, cab articulation and left-hand traffic."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import traffic_cabins as cabins
from coachwork import body


class CoachworkTest(unittest.TestCase):
    def test_remastered_bus(self):
        # Exercise the same writer used by traffic_cabins with a synthetic
        # Classic palette. The level and all game textures stay on disk.
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'WBBUS.TRM'
            cab = cabins.Cabin(138)
            pal = np.repeat(np.arange(256)[:, None], 3, axis=1)
            _, box = cabins.traffic.meshes(138, path, pal, 1, cab)
            raw = path.read_bytes()
        self.assertEqual(box, [-524, 524, -1667, 0, -1396, 1396])
        self.assertEqual(cab.pivots, [(466, -403, 1210), (-466, -403, 1210)])
        self.assertEqual(struct.unpack_from('<4sI', raw), (b'TRM\x02', 1))
        self.assertEqual(struct.unpack_from('<IH', raw, 52), (1, 1490))
        _, ni, nv = struct.unpack_from('<3I', raw, 60)
        idx = np.frombuffer(raw, '<u2', ni, 72).reshape(-1, 3)
        self.assertLess(idx.max(), nv)
        verts = np.frombuffer(raw[-24*nv:], 'u1').reshape(-1, 24)
        self.assertEqual(set(verts[:, 16]), {0, 1, 2})
        self.assertTrue(np.all(verts[:, 20] == 255))
        xyz = np.frombuffer(raw[-24*nv:], '<f4').reshape(-1, 6)[:, :3]
        a, b, c = xyz[idx].transpose(1, 0, 2)
        self.assertTrue(np.all(np.linalg.norm(np.cross(b-a, c-a), axis=1) > 0))

    def test_number_plate_mounts(self):
        # Bind-space coordinates must agree with rk_veh_plate.
        points, paint = body(138)
        for side, swatch in ((-1, 15), (1, 6)):
            face = points[(paint == swatch) & (points[:, :, 2] == side*1394).all(1)]
            self.assertTrue(len(face))
            self.assertGreaterEqual(np.ptp(face[:, :, 0]), 196)
            self.assertGreaterEqual(np.ptp(face[:, :, 1]), 39)

    def test_left_hand_traffic(self):
        loop = cabins.traffic.loop(12, 80, 34, 104)
        self.assertEqual(len(loop), 28)
        # Eastbound (+X) runs north of the centre line. Northbound
        # (+Z) runs west of it, and the opposite approaches mirror them.
        x, z = np.array(loop).T
        self.assertTrue(x[1] > x[0] and z[0] > 80)
        self.assertTrue(z[8] > z[7] and x[7] < 34)
        self.assertTrue(x[15] < x[14] and z[14] < 104)
        self.assertTrue(z[22] < z[21] and x[21] > 12)


if __name__ == '__main__':
    unittest.main()
