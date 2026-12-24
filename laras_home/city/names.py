"""Every street of Kingsmere by name: python -B -I run.py names EDGE.npy ../../src/city_names.h

growth.py names the streets it needs; the rest get theirs here, by the part of town they lie in. The exchange, the
directory's street plan and the name plates read the header, so an address always is where it says it is. Run it again
when growth.py lays the streets differently.
"""
import sys

import numpy as np

import growth

OLD = ['Tallow Lane', 'Pudding Lane', 'Needle Alley', 'Oystergate', 'Bell Yard', 'Candlewick Lane', 'Paternoster Lane', 'Saddler\'s Row',
       'Butter Walk', 'Friar\'s Entry', 'Cutler\'s Lane', 'Mint Yard', 'Sexton\'s Lane', 'Lamb Court']
PORT = ['Ropewalk', 'Anchor Street', 'Chandler Street', 'Bonded Way', 'Cable Street', 'Capstan Road', 'Tidewaiter\'s Lane', 'Lighterman Street',
        'Customs Road', 'Halyard Road', 'Ballast Road', 'Gantry Road', 'Mole End', 'Cooper\'s Quay Road', 'Signal Street', 'Pilot Street',
        'Bollard Street', 'Hawser Street', 'Winch Road', 'Keel Street', 'Pontoon Road', 'Quarantine Road', 'Dredger Street', 'Spar Street']
WEST = ['Weir Lane', 'Clerk Street', 'Provost Street', 'Almoner\'s Road', 'Tithe Street', 'Abbot\'s Close', 'Cellarer Street', 'Infirmary Road', 'Vesper Street',
        'Lychgate Road', 'Sundial Street', 'Cloister Road', 'Orchard Street', 'Eel Street']
NORTH = ['Jubilee Road', 'Larch Street', 'Coronation Road', 'Mafeking Street', 'Allotment Road', 'Quarry Road', 'Brickfield Road', 'Laundry Street',
         'Tramway Road', 'Depot Road', 'Rowan Street', 'Hazel Street', 'Plane Street', 'Hornbeam Road', 'Reservoir Road', 'Beacon Road', 'Beech Street',
         'Sycamore Street', 'Kitchener Street', 'Observatory Road', 'Poplar Street', 'Willow Road', 'Elder Street', 'Thornfield Road', 'Copse Road']
SOUTH = ['Seaview Road', 'Primrose Road', 'Ferry Road', 'Marine Street', 'Beacon Street', 'Lavender Street', 'Gasworks Road', 'Pump Street',
         'Albert Street', 'Balaclava Street', 'Paragon Street', 'Tannery Road', 'Mill Race Road', 'Osier Road', 'Withy Lane', 'Kiln Road', 'Inkerman Street',
         'Garibaldi Street', 'Temperance Street', 'Alma Street', 'Hope Street', 'Prospect Road', 'Library Road', 'Bathhouse Road', 'Nelson Street',
         'Chapel Road', 'Gladstone Road', 'Palmerston Road', 'Fever Hospital Road', 'Racecourse Road', 'Belvedere Road', 'Windmill Road',
         'Coastguard Road', 'Tern Street', 'Curlew Street', 'Whimbrel Road', 'Heron Road', 'Plover Road', 'Sandpiper Road', 'Avocet Road']


def lists(s):
    m = s.line.interpolate(.5, normalized=True)
    if s.kind in ('lane', 'mews', 'old') or (150 < m.x < 250 and 262 < m.y < 335):
        return OLD
    if m.y < 240:
        return SOUTH
    if m.x > 290:
        return PORT
    if m.x < 150 and m.y < 360:
        return WEST
    return NORTH


def main(edge, out):
    c = growth.build(1190, np.load(edge))
    left = {id(k): list(k) for k in (OLD, PORT, WEST, NORTH, SOUTH)}
    rows, points = [], []
    for s in c.streets:
        name = s.name
        if not name:
            pool = left[id(lists(s))] or left[id(SOUTH)]
            name = pool.pop(0)
        line = s.line.simplify(.35)
        xy = [(int(round(x*16)), int(round(z*16))) for x, z in line.coords]
        rows.append((name, len(points), len(xy), int(round(s.width*8)), 1 if s.kind in ('bridge', 'dual') else 0))
        points += xy
    assert len({r[0] for r in rows}) == len(rows), 'two streets of one name'
    with open(out, 'w', newline='\n') as f:
        f.write('// Written by laras_home/city/names.py. Sixteenths of a block from the city\'s corner; width in eighths.\n#pragma once\n'
                'namespace trmod { namespace city {\nstruct StreetRow { const char* name; short first, count; unsigned char width, bare; };\n')
        f.write(f'constexpr int kStreets = {len(rows)}, kStreetPoints = {len(points)};\n')
        f.write('inline const StreetRow kStreet[kStreets] = {\n')
        for r in rows:
            f.write('    {"%s", %d, %d, %d, %d},\n' % r)
        f.write('};\ninline const short kStreetPoint[kStreetPoints][2] = {\n')
        for i in range(0, len(points), 12):
            f.write('    '+' '.join('{%d, %d},' % p for p in points[i:i+12])+'\n')
        f.write('};\n} }\n')
    print(len(rows), 'streets', len(points), 'points')


if __name__ == '__main__':
    main(*sys.argv[1:3])
