"""No stretch of ground twice. Pass the directory containing GYM.PHD and GYM.TRG of a finished Home."""
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import one_ground as og
import trg
import trlev


def shapes():
    """The pass on squares made by hand."""
    def square(x, z, y, size=1024):
        a, b, c, d = (x, y, z+size), (x+size, y, z+size), (x+size, y, z), (x, y, z)
        return np.array([[a, b, c], [a, c, d]], np.int32)

    ground = np.concatenate([square(x*1024, z*1024, 100) for x in range(3) for z in range(3)])
    assert og.covered(ground, square(1024, 1024, 160), 100).min() == 1
    assert og.covered(ground, square(1024, 1024, 260), 100).max() == 0
    assert og.covered(ground, square(1024, 1024, 160)[:, ::-1], 100).max() == 0     # the underside
    assert 0 < og.covered(ground, square(2560, 1024, 100), 100).max() < 1
    twice = np.concatenate([ground, ground[4:6], ground[4:5, [1, 2, 0]]])
    assert og.doubled(twice).nonzero()[0].tolist() == [4, 5, 18]                    # the last one stays
    assert og.owned_cells(ground) == {(x, z) for x in range(3) for z in range(3)}


def finished(data):
    level = trlev.read_level(data/'GYM.PHD')
    hd = trg.read_trg(data/'GYM.TRG', False)
    before = hd['blob'], [r['r44'] for r in hd['rooms']]
    removed = og.bake(level, hd)
    assert not any(removed.values()), {k: v for k, v in removed.items() if v}
    assert (hd['blob'], [r['r44'] for r in hd['rooms']]) == before
    quads = [len(r.quads) for r in level.rooms]
    og.classic(level)
    assert quads == [len(r.quads) for r in level.rooms]
    mesh = og.Mesh(level, hd)
    for i in range(len(level.rooms)):
        assert not og.doubled(mesh.triangles(i)).any(), i


if __name__ == '__main__':
    shapes()
    if len(sys.argv) > 1:
        finished(Path(sys.argv[1]))
    print('ALL PASS')
