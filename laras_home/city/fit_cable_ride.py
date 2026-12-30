"""run.py fit_cable_ride OLD NEW. What carries whoever is in a cabin of the cable car, or on its roof: two rows of TOYS a cabin.

All of them share one table of the way (rope_line.table), so the town's file holds it once. The engine side is src/ropeway.h.
"""
import struct
import sys
from pathlib import Path

import addcar
import rope_line as rl
from toykit import LIFT, TOY, TPT

CABLE = 32768                                               # src/toys.h
HOLD, DISC, ROOF_DISC = 1.05, .98, .95                      # the rim one hangs from, floor and roof as far as one can stand


def main(old, new):
    old, new = Path(old).resolve(), Path(new).resolve()
    if old == new:
        raise SystemExit('use a separate output folder')
    head, order, s = addcar.load(str(old/'city.trc'))
    rows = [r for r in TOY.iter_unpack(s[b'TOYS'])]
    if any(r[2] & CABLE for r in rows):
        raise SystemExit('the cabins are there already')
    way, lap = rl.table()
    if way[0, 3] != 0 or (way[1:, 3] <= way[:-1, 3]).any() or abs(way[0, :3]-way[-1, :3]).max() > .5:
        raise SystemExit('the table of the way is not a round')
    first = len(s[b'TPTS'])//TPT.size
    s[b'TPTS'] += way.astype('<f4').tobytes()
    for k in range(rl.CABINS):
        ahead = k*lap/rl.CABINS
        for name, drop, disc in (('floor', rl.FLOOR, DISC), ('roof', rl.ROOF, ROOF_DISC)):
            v = [HOLD, HOLD, 999, 0, 1, 0, ahead, drop, k, disc]
            r = TOY.pack(b'cable_%s_%d' % (name.encode(), k), LIFT, CABLE, first, len(way), -1, 0, -1, 0, 24, *v)
            s[b'TOYS'] += r[:-4]+struct.pack('<I', 0)
    new.mkdir(parents=True, exist_ok=True)
    addcar.save(str(new/'city.trc'), head, order, s)
    print(f'{rl.CABINS} cabins, one round {lap:.1f} s, {len(way)} places from {first}')


if __name__ == '__main__':
    main(*sys.argv[1:3])
