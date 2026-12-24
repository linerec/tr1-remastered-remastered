"""Build the level with the country and note where each of its vertices comes from. Developer side only.

    python -B -I laras_home/home_trace.py DATA KEEP.npz EDGE.npz OUT

The same as `shire/run.py build`, the same bytes. OUT also gets trace.npz: for every vertex of GYM.TRG its number in
DATA's GYM.TRG, or -1 for one the country's builder made. Kept vertices are known by number, pieces that were lifted out
and set down elsewhere by what they became. home_weave.py takes it from there, so no game model has to be recognised.
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE/'shire'), str(HERE)]
import build  # noqa: E402
import meshes  # noqa: E402
import trg  # noqa: E402

taken, moved, blocks = [], [], []       # (array handed out, its numbers), (packed rows, numbers), numbers of each block


class Heap(meshes.Heap):
    def vertices(self, u):
        v = super().vertices(u)
        taken.append((v, np.asarray(u, np.int64)))
        return v

    def put(self, packed, idx):
        blocks.append(np.full(len(packed), -1, np.int64))
        return super().put(packed, idx)

    def keep(self, tri):
        out = super().keep(tri)
        blocks[-1] = np.unique(tri.ravel()).astype(np.int64)
        return out


class Room(meshes.Room):
    def add(self, key, v, tri):
        for a, u in taken:
            if a is v:
                moved.append((trg.packed_vertices(v).copy(), u))
                break
        super().add(key, v, tri)


def main(data, keep, edge, out):
    build.Heap = meshes.Heap = Heap
    build.meshes.Room = meshes.Room = Room
    Path(out).mkdir(parents=True, exist_ok=True)
    build.main(data, keep, edge, out)
    number = np.concatenate(blocks)
    rows = np.frombuffer(trg.read_trg(Path(out)/'GYM.TRG', False)['blob'][-20*len(number):], 'V20')
    lifted = np.zeros(len(number), bool)
    if moved:
        have = np.concatenate([a for a, _ in moved])
        ids = np.concatenate([u for _, u in moved])
        order = np.argsort(have, kind='stable')
        at = np.minimum(np.searchsorted(have[order], rows), len(have)-1)
        lifted = (have[order][at] == rows) & (number < 0)
        number[lifted] = ids[order][at][lifted]
    np.savez(Path(out)/'trace.npz', number=number)
    print(len(number), 'vertices,', int((number >= 0).sum()), 'of them from DATA,', int(lifted.sum()), 'of those lifted out')


if __name__ == '__main__':
    main(*sys.argv[1:])
