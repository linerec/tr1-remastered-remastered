"""home_weave.py on small made-up levels: whatever a builder keeps, moves, doubles or adds has to come back to the byte."""
import struct
import sys
import unittest
from pathlib import Path
from unittest.mock import patch

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import home_town as town  # noqa: E402
import home_weave as weave  # noqa: E402

HEAD = 12


def pack(head, index, rows):
    return head+struct.pack('<II', len(index), len(rows))+np.asarray(index, '<u4').tobytes()+np.asarray(rows, 'u1').tobytes()


def split(data):
    ni, nv = struct.unpack_from('<II', data, HEAD)
    return dict(blob_at=HEAD), np.frombuffer(data, '<u4', ni, HEAD+8), np.frombuffer(data, 'u1', nv*20, HEAD+8+4*ni).reshape(-1, 20)


class Weave(unittest.TestCase):
    def setUp(self):
        r = self.r = np.random.default_rng(5)
        protos = []
        for n, (v, t) in enumerate(((30, 40), (50, 60))):
            rows = r.integers(0, 256, (v, 20), 'u1')
            rows[:, :6] = r.integers(-300, 300, (v, 3)).astype('<i2').view('u1').reshape(-1, 6)
            protos.append((rows, rows[:, :6].copy().view('<i2').astype(np.int32), r.integers(0, v, (t, 3)).astype('<u4')))
        self.protos = protos
        for p in (patch.object(town, 'split', split), patch.object(town, 'prototype', lambda game: protos),
                  patch.object(town, 'PARTS', ((30, 40), (50, 60)))):
            p.start()
            self.addCleanup(p.stop)
        self.poses = [(k % 2, (100.*k, 5., 40.*k, 1.2, .3*k, 1.1, 1., 1., .8 if k == 3 else 1.)) for k in range(6)]
        self.base_rows = r.integers(0, 256, (400, 20), 'u1')
        self.base_rows[7] = self.base_rows[300]                              # two vertices of the first build are the same
        self.base_index = r.integers(0, 400, 3*500).astype('<u4')
        self.base_index[30:60] = self.base_index[600:630]                    # and a run of its triangles comes twice
        self.base = pack(b'first build.', self.base_index, self.base_rows)
        # The map in between: the first build corrected, 25 vertices of its own, then the trees.
        grown = [town.grow(protos[n], p) for n, p in self.poses]
        self.via = np.concatenate([self.base_rows, r.integers(0, 256, (25, 20), 'u1'), *grown]).copy()
        self.via[r.integers(0, 400, 60), 12:15] += 9
        self.via[430:440, 16] ^= 3
        self.town = struct.pack('<16I', town.MAGIC, 0, 400, 0, 0, 0, 25, len(self.poses), 0, 0, 0, 0, 0, 0, 0, 0) + \
            b''.join(town.POSE.pack(n, *p) for n, p in self.poses)
        feet = 425+np.cumsum(np.r_[0, [town.PARTS[n][0] for n, _ in self.poses]])
        self.via_index = np.concatenate([self.base_index]+[(protos[n][2]+f).ravel() for (n, _), f in zip(self.poses, feet)]).astype(np.int64)

    def level(self, blocks):
        """blocks: triangles of VIA to keep, or a number of new vertices. -> the file and the trace, as the country's builder packs them."""
        rows, index, number, base = [], [], [], 0
        for b in blocks:
            if isinstance(b, int):
                v, u = self.r.integers(0, 256, (b, 20), 'u1'), np.full(b, -1)
                i = np.r_[np.arange(b)[:b//3*3], self.r.integers(0, b, 9)]
            else:
                u, i = np.unique(self.via_index.reshape(-1, 3)[b].ravel(), return_inverse=True)
                v = self.via[u]
            rows.append(v)
            index.append(i.ravel()+base)
            number.append(u)
            base += len(v)
        return pack(b'other head!!', np.concatenate(index), np.concatenate(rows)), np.concatenate(number).astype(np.int64)

    def check(self, new, number):
        payload = weave.encode(self.base, new, number, len(self.via), self.town, None, say=lambda *a: None)
        self.assertEqual(weave.rebuild(payload, self.base, self.protos), new)
        return payload

    def test_kept_moved_doubled_and_new(self):
        new, number = self.level([np.arange(0, 200), 40, np.arange(150, 260), np.arange(500, 640), 17, np.arange(640, 760), np.arange(3, 4)])
        self.check(new, number)

    def test_a_piece_set_down_elsewhere(self):
        new, number = self.level([np.arange(20, 90), 12])
        ni = struct.unpack_from('<I', new, HEAD)[0]
        data = bytearray(new)
        for k in range(30):
            data[HEAD+8+4*ni+20*k+2] ^= 0x55                                 # its height
        self.check(bytes(data), number)

    def test_only_new_and_only_old(self):
        self.check(*self.level([60]))
        self.check(*self.level([np.arange(0, 500)]))

    def test_no_vertex_of_the_first_build_is_stored(self):
        new, number = self.level([np.arange(0, 300), 9])
        payload = self.check(new, number)
        same = sum(self.base_rows[k].tobytes() in payload for k in range(400))
        self.assertEqual(same, 0)

    def test_a_trace_of_another_level_is_refused(self):
        new, number = self.level([np.arange(0, 50)])
        with self.assertRaises(ValueError):
            self.check(new, number[:-1])
        wrong = number.copy()
        wrong[0] = len(self.via)
        with self.assertRaises(ValueError):
            self.check(new, wrong)


if __name__ == '__main__':
    unittest.main()
