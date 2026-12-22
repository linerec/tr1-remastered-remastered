"""Run with python -B -I laras_home/test_town_edges.py [DATA]."""
from pathlib import Path
import struct
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import town_edges as edges
from town_edges import S, Y, HEDGE_TOP, covered


def check_masks():
    def cell(x, z, y):
        return [(a*S, y, b*S) for a, b in ((x,z), (x+1,z), (x+1,z+1), (x,z+1))]

    fields = np.array([cell(71,80,768), cell(99,98,1536), cell(99,79,768),
                       cell(100,82,512), cell(90,95,Y), cell(74,99,512)])
    for part in (fields, fields[:, [0,1,2]], fields[:, [0,2,3]]):
        assert covered(82, part).tolist() == [True, True, False, False, False, False]

    a, b = 100*S, 100*S + round(.8*S)
    cap = [(a,HEDGE_TOP,92*S), (b,HEDGE_TOP,92*S), (b,Y,92*S), (a,Y,92*S)]
    ends = np.array([cap, [cap[i] for i in (1,0,3,2)]])
    for part in (ends, ends[:, [0,1,2]], ends[:, [0,2,3]]):
        assert covered(123, part).tolist() == [True, False]
        assert not covered(123, part - [0,0,S]).any()
        assert not covered(127, part + [0,0,31*S]).any()


def check_level(data):
    import trlev
    import trg
    level = trlev.read_level(data/'GYM.PHD')
    hd = trg.read_trg(data/'GYM.TRG', False)
    # No further cuts or new faces when processing an already repaired map.
    assert edges.join(level, hd, None, None) == (0, 0)
    assert trlev.write_tr1(level) == (data/'GYM.PHD').read_bytes()
    assert trg.write_trg(hd) == (data/'GYM.TRG').read_bytes()
    r = level.rooms[123]
    for *corners, mat in r.quads:
        if mat != edges.M['brick2'][3]:
            continue
        x, y, z, _ = np.asarray([r.verts[i] for i in corners]).T
        if np.all(z+r.z == 80*S) and max(y) == HEDGE_TOP:
            assert max(x)+r.x <= 88*S or min(x)+r.x >= 91*S, 'blocked manor approach'
    drv = (data/'GYM.DRV').read_bytes()
    for tag, offset in ((b'CAB2', 4), (b'VEH2', 8)):
        if tag in drv:
            size, = struct.unpack_from('<I', drv, drv.index(tag)+offset)
            assert size == (data/'GYM.PHD').stat().st_size


if __name__ == '__main__':
    check_masks()
    if len(sys.argv) == 2:
        check_level(Path(sys.argv[1]))
    print('ALL PASS')
