"""What the street's things are to the physics. src/city_physics.cpp reads the three sections made here:

BODY  one record per prop of props.PROPS, in its order: kind, matter, flags, its parts, mass kg, friction, bounce,
      snap (the impulse at its foot, kg m/s, that breaks it off), half size and middle of all parts together
PART  boxes and upright cylinders the props are made of, in the prop's own axes (y up, z the front, level units);
      share is the part of the mass that sits in it
WALL  walls no prop stands for: garden walls, quays, parapets. City units, along the ground from a to b

    python -B -I run.py bodies                     the table, checked against the meshes
    python -B -I run.py bodies IN.trc OUT.trc      a city file with new BODY and PART sections (WALL stays)

A prop without an entry in TABLE gets one from PROPS and the box round its mesh, so new props need nothing here.
"""
import math
import struct
import sys

import numpy as np

S = 1024.
NONE, FIXED, LOOSE = 0, 1, 2
BREAKS, TOPPLES, ROLLS, FLOATS = 1, 2, 4, 8     # off at its foot; pushed high; round; hollow or light
# 0 to 6 are the ground's (SURF): asphalt cobbles gravel grass sand snow water
MATTER = {n: i+8 for i, n in enumerate(('stone', 'brick', 'wood', 'steel', 'plastic', 'glass', 'paper', 'leaves', 'cloth', 'rubber', 'earth'))}
FEEL = {'stone': (.7, .05), 'brick': (.75, .05), 'wood': (.55, .2), 'steel': (.45, .12), 'plastic': (.45, .35), 'glass': (.4, .05),
        'paper': (.6, .02), 'leaves': (.8, 0.), 'cloth': (.7, .02), 'rubber': (.85, .4), 'earth': (.9, 0.)}     # friction, bounce
BODY = np.dtype([('kind', 'u1'), ('matter', 'u1'), ('flags', 'u1'), ('parts', 'u1'), ('first', '<u4'), ('mass', '<f4'), ('friction', '<f4'),
                 ('bounce', '<f4'), ('snap', '<f4'), ('half', '<f4', 3), ('mid', '<f4', 3)])
PART = np.dtype([('shape', '<u2'), ('turn', '<u2'), ('share', '<f4'), ('half', '<f4', 3), ('mid', '<f4', 3)])     # 0 box, 1 cylinder
WALL = np.dtype([('a', '<f4', 2), ('b', '<f4', 2), ('half', '<f4'), ('low', '<f4'), ('high', '<f4'), ('matter', '<u4')])
assert (BODY.itemsize, PART.itemsize, WALL.itemsize) == (48, 32, 32)


def box(x0, y0, z0, x1, y1, z1, share=None, turn=0):
    """turn: degrees about the prop's axis, as Mesh.add turns."""
    h, m = np.subtract((x1, y1, z1), (x0, y0, z0))/2, np.add((x1, y1, z1), (x0, y0, z0))/2
    a = math.radians(turn)
    return 0, turn, share, h, (m[0]*math.cos(a)+m[2]*math.sin(a), m[1], m[2]*math.cos(a)-m[0]*math.sin(a))


def drum(r, y0, y1, x=0., z=0., share=None):
    return 1, 0, share, (r, (y1-y0)/2, r), (x, (y0+y1)/2, z)


def fixed(matter, *parts, mass=1000.):
    return FIXED, matter, mass, parts, 0., 0


def breaks(matter, mass, snap, *parts):
    return FIXED, matter, mass, parts, snap, BREAKS | TOPPLES


def loose(matter, mass, *parts, flags=0):
    return LOOSE, matter, mass, parts, 0., flags


def on_feet(share, x0, y0, z0, x1, y1, z1, high=50, wide=90):
    """A box that stands on its four corners, as containers do: a broad one flat on the ground would be tested against
    every triangle under it."""
    return (box(x0, y0+high, z0, x1, y1, z1, share-.04),
            *(box(x, y0, z, x+wide, y0+high, z+wide, .01) for x in (x0, x1-wide) for z in (z0, z1-wide)))


ROUND = [math.tau*(k+.5)/8 for k in range(8)]
# A saloon of 1200 kg brings 5400 kg m/s at ten miles an hour, a kick 30, a pistol's bullet 4.
TABLE = {
    'lamp_tall': breaks('steel', 115, 4500, drum(60, 0, 420, share=.3), drum(44, 420, 3880, share=.6), box(-62, 3800, 0, 62, 3900, 900, .1)),
    'lamp_double': breaks('steel', 170, 6500, drum(76, 0, 460, share=.3), drum(48, 460, 4180, share=.54), box(-66, 4180, -1020, 66, 4272, 1020, .16)),
    'lamp_old': breaks('steel', 180, 3500, drum(80, 0, 400, share=.45), drum(40, 400, 1800, share=.4), drum(110, 1800, 2300, share=.15)),
    'lamp_quay': breaks('steel', 190, 3500, drum(66, 0, 230, share=.4), drum(36, 230, 1540, share=.35), box(-340, 1540, -110, 340, 1880, 110, .25)),
    'traffic_light': breaks('steel', 60, 2500, drum(48, 0, 1560, share=.7), box(-105, 1010, 40, 105, 1540, 170, .3)),
    'signpost': breaks('steel', 45, 1500, drum(36, 0, 1560, share=.8), box(-400, 940, -400, 400, 1430, 400, .2)),
    'billboard': fixed('steel', box(-940, 0, -700, -860, 900, 40), box(860, 0, -700, 940, 900, 40), box(-1500, 860, -60, 1500, 2230, 34)),
    'bench': loose('wood', 70, box(-322, 0, -120, -278, 180, 120, .2), box(278, 0, -120, 322, 180, 120, .2),
                   box(-380, 160, -130, 380, 208, 130, .35), box(-380, 208, -130, 380, 424, -84, .25)),
    'bench_stone': fixed('stone', box(-420, 0, -110, 420, 205, 110)),
    'bin_street': loose('steel', 38, drum(124, 0, 380, share=.8), drum(136, 440, 545, share=.2), flags=TOPPLES),
    'bollard': fixed('steel', drum(54, 0, 452)),
    'bollard_quay': fixed('steel', drum(118, 0, 290)),
    'phone_box': breaks('steel', 700, 9000, box(-216, 0, -216, 216, 1180, 216)),
    'post_box': breaks('steel', 300, 6000, drum(108, 0, 672)),
    'shelter': fixed('glass', box(-800, 0, -250, 800, 1080, -206), box(-800, 200, 0, -780, 1000, 260), box(-840, 1060, -270, 840, 1210, 332),
                     box(-560, 0, -200, 560, 214, -60)),
    'railing': breaks('steel', 60, 9000, box(-512, 0, -30, 512, 470, 30)),
    'fence_park': fixed('steel', box(-512, 0, -45, 512, 690, 45)),
    'planter': loose('stone', 160, drum(200, 0, 310)),
    'hydrant': breaks('steel', 60, 2500, drum(70, 0, 384)),
    'cafe': loose('steel', 24, drum(100, 0, 300, share=.3), drum(190, 300, 319, share=.15), box(-90, 0, -374, 90, 200, -166, .2, 20),
                  box(-90, 0, -374, 90, 200, -166, .2, 200), box(-90, 200, -376, 90, 400, -354, .075, 20), box(-90, 200, -376, 90, 400, -354, .075, 200)),
    'parasol': loose('cloth', 18, drum(130, 0, 50, share=.75), drum(20, 50, 850, share=.1), drum(600, 850, 1110, share=.15), flags=TOPPLES),
    'newsstand': fixed('wood', box(-700, 0, -420, 700, 1040, 440), box(-740, 380, 440, 740, 440, 560), box(-820, 1040, -480, 820, 1290, 640)),
    'stall': loose('wood', 90, box(-600, 0, -340, 600, 480, 380, .8), box(-660, 960, -420, 660, 1130, 520, .2)),
    'kiosk_clock': fixed('steel', drum(120, 0, 440), drum(60, 440, 1560), box(-200, 1560, -200, 200, 2100, 200)),
    'crate': loose('wood', 22, box(-156, 0, -156, 156, 300, 156), flags=FLOATS),
    'barrel': loose('steel', 26, drum(131, 0, 382), flags=TOPPLES | ROLLS | FLOATS),
    'cone': loose('plastic', 3, box(-90, 0, -90, 90, 18, 90, .7), drum(40, 18, 320, share=.3), flags=FLOATS),
    'barrier': loose('wood', 14, box(-444, 0, -150, -416, 40, 150, .25), box(416, 0, -150, 444, 40, 150, .25), box(-512, 40, -20, 512, 440, 20, .5),
                     flags=TOPPLES | FLOATS),
    'wheelie': loose('plastic', 16, box(-120, 0, -140, 120, 250, 130, .7), box(-138, 250, -170, 138, 452, 164, .3), flags=TOPPLES | FLOATS),
    'bags': loose('paper', 9, drum(130, 0, 230, -120, 0), drum(140, 0, 240, 110, 40), drum(115, 0, 200, 0, -120), drum(100, 0, 190, -10, 130)),
    'pallet': loose('wood', 20, box(-260, 0, -265, 260, 84, 265), flags=FLOATS),
    'skip': fixed('steel', box(-660, 0, -350, 660, 575, 350), mass=4000),
    'container': loose('steel', 2300, *on_feet(1., -1350, 0, -566, 1350, 1131, 566)),
    'chimney_pot': None, 'rooflight': None, 'aerial': None,
    'dormer': fixed('steel', box(-380, 0, -700, 380, 860, 60)),
    'ac_unit': fixed('steel', box(-330, 0, -260, 330, 548, 260)),
    'vent': fixed('steel', drum(120, 0, 440)),
    'duct': fixed('steel', box(-900, 0, -140, 960, 360, 140)),
    'skylight': fixed('glass', box(-520, 0, -360, 520, 300, 360)),
    'water_tank': fixed('wood', box(-420, 0, -420, 420, 760, 420), drum(430, 760, 1700)),
    'mast': fixed('steel', box(-160, 0, -160, 160, 3000, 190), box(-90, 3000, -90, 90, 7400, 110)),
    'tree_a': fixed('wood', drum(100, 0, 1500)), 'tree_b': fixed('wood', drum(115, 0, 1750)), 'tree_c': fixed('wood', drum(95, 0, 1900)),
    'hedge': fixed('leaves', box(-512, 0, -170, 512, 520, 170)),
    'bed': fixed('earth', drum(755, 0, 88)),
    'chimney': fixed('brick', drum(840, -9000, 6000), drum(740, 6000, 19800)),
    'spire': fixed('stone', drum(1650, 0, 3000), drum(1200, 3000, 7000), drum(650, 7000, 12000), drum(200, 12000, 15900)),
    'pinnacle': fixed('stone', box(-230, -400, -230, 230, 980, 230), drum(130, 980, 2600)),
    'cross': fixed('stone', drum(1500, 0, 110), drum(1300, 110, 220), drum(1100, 220, 330), drum(130, 330, 1400), drum(1050, 1400, 2050), drum(260, 2050, 4100),
                   *(drum(90, 330, 1400, 850*math.cos(a), 850*math.sin(a)) for a in ROUND)),
    'fountain': fixed('stone', drum(2270, 0, 420), drum(480, 420, 1000), drum(1130, 1000, 1200), drum(200, 1200, 1800), drum(560, 1800, 1890)),
    'column': fixed('stone', box(-1500, 0, -1500, 1500, 140, 1500), box(-1300, 140, -1300, 1300, 280, 1300), box(-1100, 280, -1100, 1100, 420, 1100),
                    box(-740, 420, -740, 740, 1640, 740), drum(500, 1640, 9680), box(-680, 9680, -680, 680, 9840, 680), drum(560, 9840, 11200)),
    # Two wheels: thin tyres and a stand's foot on the ground, the weight low between them (drive.two_rows).
    'motorcycle': loose('steel', 230, box(-20, 0, 250, 20, 270, 410, .12), box(-24, 0, -392, 24, 270, -232, .12), box(-70, 105, -110, 70, 300, 105, .46),
                        box(-52, 300, -390, 52, 405, 90, .20), box(-155, 400, 100, 155, 470, 190, .08), box(84, 9, 55, 104, 105, 75, .02), flags=TOPPLES),
    'moped': loose('steel', 80, box(-16, 0, 190, 16, 180, 322, .12), box(-18, 0, -322, 18, 180, -190, .14), box(-70, 100, -340, 70, 350, -90, .44),
                   box(-80, 108, -90, 80, 134, 165, .12), box(-80, 140, 140, 80, 415, 200, .10), box(-140, 400, 100, 140, 450, 160, .04),
                   box(55, 2, -84, 70, 100, -64, .02), box(-70, 2, -84, -55, 100, -64, .02), flags=TOPPLES),
    'bicycle': loose('steel', 15, box(-8, 0, 130, 8, 292, 320, .16), box(-8, 0, -316, 8, 292, -126, .18), box(-14, 105, -110, 14, 380, 150, .44),
                     box(-125, 410, 80, 125, 440, 125, .12), box(-28, 400, -170, 28, 432, -60, .06), box(62, 9, -140, 76, 100, -120, .04), flags=TOPPLES),
    'crane_tower': fixed('steel', box(-900, 0, -900, 900, 260, 900), box(-288, 260, -288, 288, 22460, 288)),
}


def entry(name, prop):
    """(kind, matter, mass, parts, snap, flags) of a prop; from PROPS and its mesh when TABLE is silent."""
    if name in TABLE:
        return TABLE[name]
    make, _, body = prop
    if body is None:
        return None
    m = make(False)
    p = np.concatenate([f[0] for f in m.f])
    lo, hi = p.min(0), p.max(0)
    lo[1] = max(lo[1], 0.)
    whole = box(*lo, *hi)
    if body[0] == 'loose':
        round_ = drum(max(hi[0]-lo[0], hi[2]-lo[2])/2, lo[1], hi[1], (lo[0]+hi[0])/2, (lo[2]+hi[2])/2)
        return loose(body[3] if len(body) > 3 else 'wood', body[2], round_ if body[1] == 'cylinder' else whole, flags=TOPPLES if hi[1]-lo[1] > 2.5*min(hi[0]-lo[0], hi[2]-lo[2]) else 0)
    return fixed('steel', drum(body[1], lo[1], hi[1]) if body[1] else whole)


def tables(props):
    """BODY and PART for a dictionary like props.PROPS."""
    rows, parts = np.zeros(len(props), BODY), []
    for row, (name, prop) in zip(rows, props.items()):
        e = entry(name, prop)
        row['first'] = len(parts)
        if e is None:
            continue
        row['kind'], matter, row['mass'], mine, row['snap'], row['flags'] = e
        row['matter'], row['parts'], (row['friction'], row['bounce']) = MATTER[matter], len(mine), FEEL[matter]
        size = np.array([8*np.prod(p[3])*(math.pi/4 if p[0] else 1) for p in mine])
        share = np.array([size[i]/size.sum() if p[2] is None else p[2] for i, p in enumerate(mine)])
        lo, hi = [], []
        for p, k in zip(mine, share/share.sum()):
            q = np.zeros((), PART)
            q['shape'], q['turn'], q['share'], q['half'], q['mid'] = p[0], int(round(p[1]/360*65536)) & 65535, k, p[3], p[4]
            parts.append(q)
            a = math.radians(p[1])
            c, s = abs(math.cos(a)), abs(math.sin(a))
            h = np.array([p[3][0]*c+p[3][2]*s, p[3][1], p[3][2]*c+p[3][0]*s]) if p[0] == 0 else np.array(p[3])
            lo.append(p[4]-h)
            hi.append(p[4]+h)
        lo, hi = np.min(lo, 0), np.max(hi, 0)
        row['half'], row['mid'] = (hi-lo)/2, (hi+lo)/2
    return rows, np.array(parts, PART)


def along(line, off, half, low, high, matter, lie=None, step=2.):
    """WALL rows beside a line of blocks, off to its left. With lie, low and high count from the land under it."""
    p = np.asarray(line, float)
    out = []
    for a, b in zip(p[:-1], p[1:]):
        l = math.dist(a, b)
        if l < 1e-3:
            continue
        n = np.array([a[1]-b[1], b[0]-a[0]])/l*off
        k = max(1, math.ceil(l/step)) if lie else 1
        for i in range(k):
            u, v = a+(b-a)*i/k+n, a+(b-a)*(i+1)/k+n
            y = min(float(lie(*u)), float(lie(*v))) if lie else 0.
            out.append((tuple(u*S), tuple(v*S), half*S, y+low, y+high, MATTER[matter]))
    return out


def sections(props, walls):
    rows, parts = tables(props)
    return [(b'BODY', rows), (b'PART', parts), (b'WALL', np.array(walls, WALL))]


def refit(src, dst, props):
    """Writes a city file again with new BODY and PART."""
    raw = open(src, 'rb').read()
    n = struct.unpack_from('<I', raw, 8)[0]
    keep = []
    for i in range(n):
        tag, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32+24*i)
        if tag not in (b'BODY', b'PART'):
            keep.append((tag, stride, raw[at:at+size]))
    keep += [(t, a.dtype.itemsize, a.tobytes()) for t, a in sections(props, [])[:2]]
    pos, table, body = 32+24*len(keep), b'', []
    for tag, stride, data in keep:
        pos = (pos+15) & ~15
        table += struct.pack('<4sIQQ', tag, stride, pos, len(data))
        body.append((pos, data))
        pos += len(data)
    with open(dst, 'wb') as f:
        f.write(raw[:8]+struct.pack('<I', len(keep))+raw[12:32]+table)
        for p, data in body:
            f.write(b'\0'*(p-f.tell()))
            f.write(data)


def check(props):
    """Every prop's body beside the box round its mesh."""
    rows, parts = tables(props)
    for (name, (make, _, _)), r in zip(props.items(), rows):
        p = np.concatenate([f[0] for f in make(False).f])
        lo, hi = p.min(0), p.max(0)
        a, b = r['mid']-r['half'], r['mid']+r['half']
        print(f"{name:14s} {('-', 'fixed', 'loose')[r['kind']]:5s} {r['mass']:6.0f} kg  snap {r['snap']:5.0f}  flags {r['flags']:2d}  parts {r['parts']:2d}  "
              f"mesh {' '.join(f'{x:6.0f}' for x in (*lo, *hi))}  body {' '.join(f'{x:6.0f}' for x in (*a, *b))}{'' if name in TABLE else '  (derived)'}")
        assert r['kind'] == NONE or abs(parts['share'][r['first']:r['first']+r['parts']].sum()-1) < 1e-4


if __name__ == '__main__':
    from props import PROPS
    if len(sys.argv) > 2:
        refit(sys.argv[1], sys.argv[2], PROPS)
    else:
        check(PROPS)
