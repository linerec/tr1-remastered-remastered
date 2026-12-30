"""run.py fit_j_eye_runner OLD NEW. Three places on the long runs."""
from pathlib import Path
import sys

import numpy as np

import addcar
import bodies
from pack import THING


def main(src, dst):
    if src.resolve() == dst.resolve():
        raise ValueError('Use a different output folder')
    head, order, sec = addcar.load(src/'city.trc')
    names = sec[b'PNAM'].decode().rstrip('\0').split('\0')
    things = np.frombuffer(sec[b'THNG'], THING).copy()
    rows = np.frombuffer(sec[b'BODY'], bodies.BODY).copy()
    parts = np.frombuffer(sec[b'PART'], bodies.PART)
    extra = []
    edits = []

    def find(name, u, v, unique=False):
        if name not in names:
            return None
        mesh = names.index(name)
        ids = np.flatnonzero(things['mesh'] == mesh + head[3])
        if unique and len(ids) != 1:
            return None
        here = things['p'][ids][:, ::2]/1024
        ids = ids[np.linalg.norm(here - (u, v), axis=1) < .025]
        if len(ids) != 1 or things[ids[0]]['scale'] != 4096:
            return None
        return things[ids[0]], rows[mesh]

    def replace(row, pieces):
        assert len(pieces) <= 16 and np.isclose(pieces['share'].sum(), 1)
        assert np.all(pieces['half'] > 0)
        row['first'] = len(parts) + len(extra)
        row['parts'] = len(pieces)
        lo = (pieces['mid'] - pieces['half']).min(0)
        hi = (pieces['mid'] + pieces['half']).max(0)
        row['mid'], row['half'] = (lo + hi)/2, (hi - lo)/2
        extra.extend(pieces)

    # On the three 110-unit steps the first foothold rounds down.
    # The next drum then stands a fraction above the 110-unit step limit.
    cross = find('cross', 198.403, 294.815, unique=True)
    if cross is not None:
        _, row = cross
        pieces = parts[row['first']:][:row['parts']].copy()
        drums = pieces[:3]
        if (len(drums) == 3 and np.all(drums['shape'] == 1)
                and np.allclose(drums['half'][:, 0], [1500, 1300, 1100])
                and np.allclose(drums['mid'][:, 1] + drums['half'][:, 1], [110, 220, 330])):
            # Keep the bottom tread. Allow one unit of rounding at each rise.
            drums['half'][:, 1] = [55, 54.5, 54.5]
            drums['mid'][:, 1] = [55, 164.5, 273.5]
            replace(row, pieces)
            edits.append('cross rises 110/110/110 to 110/109/109')

    # The mirrors are wide only at the handlebars. Keep the aerial flexible.
    # Local metres from nods_bits.scooter, shares of the original 105 kg.
    scooter = find('nod_scooter', 323.399, 121.014, unique=True)
    if scooter is not None:
        _, row = scooter
        if (row['kind'] == bodies.LOOSE and row['parts'] == 1
                and np.allclose(row['half'], [242, 467, 472], atol=2)):
            boxes = [
                (-.06, 0, -.76, .06, .42, -.34, .12),
                (-.06, 0, .41, .06, .42, .83, .12),
                (-.22, .28, -.95, .22, .72, -.18, .34),
                (-.14, .72, -.75, .14, .80, -.12, .05),
                (-.20, .18, -.30, .20, .25, .38, .11),
                (-.25, .20, .29, .25, .98, .46, .13),
                (-.11, .26, .46, .11, .46, .82, .04),
                (-.37, .98, .26, .37, 1.09, .50, .06),
                (-.55, 1.09, .39, .55, 1.53, .52, .03),
            ]
            data = np.asarray(boxes)
            lo, hi = data[:, :3]*434, data[:, 3:6]*434
            p = np.zeros(len(lo), bodies.PART)
            p['half'], p['mid'], p['share'] = (hi-lo)/2, (hi+lo)/2, data[:, 6]
            replace(row, p)
            edits.append('scooter 1 box to 9, saddle width 1.12 m to 0.28 m')

    # A bin immediately behind the lamp catches the recovery step.
    # The same kerb has a clear level patch just north, under the footbridge.
    bin_site = find('bin_street', 48.470, 186.300)
    post = find('lamp_double', 48.479, 185.887)
    if bin_site is not None and post is not None:
        item, row = bin_site
        x, z = 48.4589*1024, 187.0997*1024
        ground = np.frombuffer(sec[b'HGHT'], '<i2').reshape((2*head[1]+1,)*2)
        i, j = int(x/512), int(z/512)
        a, b = x/512-i, z/512-j
        y = np.array([1-a, a]) @ ground[i:i+2, j:j+2] @ [1-b, b]
        near = np.linalg.norm(things['p'][:, ::2] - (x, z), axis=1) < 350
        if row['kind'] == bodies.FIXED and abs(y-46) < 5 and not near.any():
            item['p'] = x, y, z
            edits.append('visitors bin 1.89 m north along the kerb')
            sec[b'THNG'] = things.tobytes()

    if extra:
        sec[b'BODY'] = rows.tobytes()
        sec[b'PART'] += np.asarray(extra, dtype=bodies.PART).tobytes()
    if edits:
        dst.mkdir(parents=True, exist_ok=True)
        addcar.save(str(dst/'city.trc'), head, order, sec)
    print(len(edits), 'mends,', len(extra), 'parts appended')
    for line in edits:
        print(line)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
