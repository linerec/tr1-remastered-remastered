"""The two pairs of gates of the lock turn. run.py fit_v_lock OLD NEW

Until now each pair was one model that stood shut, with a floor over it. Now the masonry and the ram houses stay
as things of the town, and the four leaves, the rods and the signal lights are models the engine moves (src/lock.cpp).
A real pair points to the higher water, that is the dock, and opens towards it.
"""
import math
import sys
from pathlib import Path

import numpy as np

import harbour
from joy_docks import Port, M, MESH
from pack import CHNK
from kit import Kit, disc, rgb

WIDE, OUT = 30., 30.                                        # metres between the walls; each pair so far from the middle
SHUT = math.radians(18)
LEAF = WIDE/2/math.cos(SHUT)
TOP = .4
P, G = 'plating', 'gloss'
DARK, WEED, WET = rgb(74, 61, 47), rgb(58, 74, 44), rgb(52, 44, 36)
IRON, WHITE, BLACK, GREEN = rgb(58, 62, 62), rgb(228, 226, 214), rgb(24, 26, 27), rgb(38, 84, 66)
AT = {1: (476.5418396, 335.0903015), -1: (451.4581604, 330.9096985)}


def leaf(k, low=-9.):
    """One leaf from its post at 0 along x. The same from both faces, so both sides use it."""
    tide = -harbour.TIDE
    n = 19
    x = np.linspace(.55, LEAF-.55, n+1)
    for i in range(n):                                      # upright planks, each its own age
        c = rgb(*(int(v*(.86+.28*((i*37) % 11)/10)) for v in (88, 72, 55)))
        k.box(x[i]+.012, tide+.9, -.3, x[i+1]-.012, TOP-.3, .3, ('planks', c), 'd')
        k.box(x[i]+.012, tide-.2, -.31, x[i+1]-.012, tide+.9, .31, ('planks', WEED if i % 3 else WET), 'ud')
        k.box(x[i]+.012, low, -.3, x[i+1]-.012, tide-.2, .3, ('planks', WET), 'u')
    for y in (tide-1.6, tide+.35, tide+1.9, tide+3.4, tide+4.8, TOP-.5):    # the great timbers across, bowed towards the water
        for s in (-1, 1):
            k.box(.4, y, min(s*.3, s*.72), LEAF-.4, y+.42, max(s*.3, s*.72), ('planks', DARK), '', bevel=.04)
    for at in (.34, .5, .72):                               # iron straps and their bolts
        for s in (-1, 1):
            k.box(LEAF*at-.16, tide-1.8, min(s*.72, s*.77), LEAF*at+.16, TOP-.1, max(s*.72, s*.77), (P, IRON))
            if k.fine:
                for y in (tide+.55, tide+2.1, tide+3.6, tide+5.):
                    k.box(LEAF*at-.07, y-.07, min(s*.77, s*.82), LEAF*at+.07, y+.07, max(s*.77, s*.82), (P, IRON))
    k.lathe([(.72, low), (.72, TOP+.1), (.6, TOP+.25), (0, TOP+.26)], 14 if k.fine else 7, ('planks', DARK))       # the turning post
    k.lathe([(.8, TOP-.35), (.8, TOP-.1)], 14 if k.fine else 7, (P, IRON), cap=False)                              # its collar
    k.box(LEAF-.62, low, -.62, LEAF-.02, TOP+.12, .62, ('planks', DARK), 'd', bevel=.05)                          # the mitre post
    k.box(LEAF-.64, TOP-.35, -.66, LEAF+.0, TOP-.05, .66, (P, IRON))
    boards = 30 if k.fine else 6                            # the way over: boards across, a gap between each two
    q = np.linspace(.35, LEAF-.05, boards+1)
    for i in range(boards):
        c = rgb(*(int(v*(.88+.2*((i*29) % 7)/6)) for v in (142, 126, 104)))
        k.box(q[i]+.012, TOP+.02, -.78, q[i+1]-.012, TOP+.12, .78, ('boards', c), 'd')
    for s in (-1, 1):
        k.box(.35, TOP-.1, min(s*.62, s*.76), LEAF-.05, TOP+.02, max(s*.62, s*.76), (P, IRON))
        k.rail([(.5, TOP+.12, s*.74), (LEAF-.1, TOP+.12, s*.74)], 1.05, (G, WHITE), 2.1, 2)


def houses(k):
    """What stays: granite quoins the posts turn in, the sill below, the two houses the rods come out of."""
    for s in (-1, 1):
        k.box(s*(WIDE/2+.95)-.75, -harbour.TIDE-3, -1.7, s*(WIDE/2+.95)+.75, .22, 1.7, 'granite')
        x, z = s*(WIDE/2+6.5), 5.                          # a model's z runs away from the sea
        k.box(x-1.6, 0, z-1.3, x+1.6, 1.05, z+1.3, (P, GREEN), bevel=.08)
        k.box(x-1.7, 1.05, z-1.4, x+1.7, 1.13, z+1.4, (P, IRON))
        k.box(x-s*1.75-.16, .38, z-.3, x-s*1.75+.16, .92, z+.3, (P, IRON))
        k.box(x-.4, 1.13, z-.34, x+.4, 1.36, z+.34, (P, IRON), bevel=.05)
        if k.fine:
            for i in range(5):
                k.box(x-1.2+i*.52, .3, z+1.3, x-.92+i*.52, .8, z+1.33, (G, BLACK))


def head(k):
    """The pier head on the south of the sea gates. The quay ends twelve metres short of them: their post, the ram house and
    the mast stood over open water. Masonry down to the bed, paved, railed; open where the way over the gates begins."""
    tide = -harbour.TIDE
    stone = lambda *c: ('limestone', rgb(*c))
    x0, x1 = -WIDE/2-9.6, -WIDE/2-.4                        # its sides; z is metres seaward of the gates
    def box(x, y, za, xb, yb, zb, *q, **o):                 # and here it runs towards it
        k.box(x, y, -zb, xb, yb, -za, *q, **o)
    for a, za, zb, skip in ((x0, -6.6, 5.1, 'd'), (-21.9, -12., -6.6, 'dfb'), (-19.2, -14.4, -12., 'dfb')):
        box(a, tide-4, za, x1, tide-.6, zb, stone(66, 62, 54), skip+'u')
        box(a, tide-.6, za, x1, tide+1.5, zb, stone(78, 88, 66), skip+'u')
        box(a, tide+1.5, za, x1, -.38, zb, stone(178, 172, 160), skip+'u')
        box(a, -.38, za, x1, .012, zb, ('setts', rgb(214, 208, 198)), skip)
    for a, b in (((x0-.06, 5.05), (x1+.06, 5.66)), ((x1-.5, -11.9), (x1+.06, 5.05)), ((x0-.06, -6.6), (x0+.5, 5.05))):
        box(a[0], -.42, a[1], b[0], .09, b[1], 'granite', 'd', bevel=.03)                                        # the coping
    for z in (-10., -5.4, 3.6):
        box(x1, tide-2, z-.17, x1+.2, -.5, z+.17, ('planks', WET), 'd')                                         # fenders
    for x in (-23., -20., -17.):
        box(x-.17, tide-2, 5.1, x+.17, -.5, 5.82, ('planks', WET), 'd')
    for lo, hi, c in ((tide-4, tide-.6, (66, 62, 54)), (tide-.6, tide+1.5, (78, 88, 66)), (tide+1.5, -.4, (178, 172, 160))):
        box(x0, lo, 5.1, x1, hi, 5.6, stone(*c), 'ud')
    for way in RAILS:
        k.rail([(x, .09, -z) for x, z in way], 1.05, (G, WHITE), 1.9, 2)


RAILS = (((-15.62, -12.7), (-15.62, -1.9)), ((-15.62, 1.9), (-15.62, 5.36), (-24.4, 5.36), (-24.4, -6.3)))        # across, seaward


def rod(k):
    """One metre of the thrust rod, along x."""
    k.tube([(-.02, 0, 0), (1.02, 0, 0)], .13, 'steel', 10 if k.fine else 5)


def shoe(k):
    """Where the rod takes hold of the leaf."""
    k.box(-.34, -.22, -.24, .34, .02, .24, (P, IRON), bevel=.03)
    k.lathe([(.12, -.02), (.12, .34), (.17, .36), (.17, .44), (0, .46)], 10 if k.fine else 6, 'steel')


def mast(k):
    """The signal at the water's edge: two lights in black shields one over the other, dark; the engine puts the lit one before its glass."""
    k.box(-.5, 0, -.5, .5, .28, .5, 'granite')
    k.tube([(0, .28, 0), (0, 6.6, 0)], [.13, .08], (G, WHITE), 10 if k.fine else 5)
    for y in (5.2, 6.1):
        k.box(-.44, y-.42, .06, .44, y+.42, .2, (G, BLACK), bevel=.05)
        k.ngon(disc(0, y, .28, 14), .205, (G, rgb(30, 27, 26)))
        k.box(-.36, y+.3, .2, .36, y+.35, .62, (G, BLACK))
        for s in (-1, 1):
            k.box(s*.36-.02, y-.05, .2, s*.36+.02, y+.33, .55, (G, BLACK))
    k.tube([(.1, 1.1, .05), (.1, 5., .05)], .025, (G, BLACK), 4)


def light(color):
    def build(k):
        k.ngon(disc(0, 0, .29, 16), .0, ('lamp', color))
    return build


def part(town, name, build):
    """One model, no thing of its own. Its number among the meshes is returned."""
    k = Kit()
    k.R[2, 2] = -1
    k.fine = True
    build(k)
    before = len(town.props)
    town._mesh('vn_lock_'+name, (0, 0, 0), k, 3)
    row = town.props.pop()
    assert len(town.props) == before
    return int(row['mesh'])


def fit(old, new):
    town = Port(old)
    made = {n: part(town, n, f) for n, f in dict(leaf=leaf, houses=houses, head=head, rod=rod, shoe=shoe, mast=mast,
            red=light(rgb(255, 46, 26)), green=light(rgb(46, 255, 120)), keeper=lambda k: harbour.lockhouse(k, False)).items()}
    gates, = np.flatnonzero(town.kind == 'lock_gates')[None]
    assert len(gates) == 2
    house, = np.flatnonzero(town.kind == 'lockhouse')
    yaw = float(town.things['yaw'][gates[0]])*math.pi/32768
    across = np.array([math.cos(yaw), math.sin(yaw)])
    sea = np.array([math.sin(yaw), -math.cos(yaw)])
    town.things['mesh'][gates] = made['houses']
    town.things['mesh'][house] = made['keeper']
    far = town.things[gates[0]].copy()
    for pair in (1, -1):                                    # a mast on both sides before each pair, looking away from the lock
        for s in (-1, 1):
            p = np.array(AT[pair])*1024+(across*s*18.4+sea*pair*3.4)*M
            row = far.copy()
            row['p'] = p[0], town.ground(*p), p[1]
            row['yaw'] = int(round((yaw+math.pi if pair > 0 else yaw)*32768/math.pi)) % 65536
            row['mesh'], row['seed'] = made['mast'], 0x766c6b00+(pair+1)*2+(s+1)//2
            town.props.append(row)
    # The floor over the shut gates and the holds on their rails belonged to something that stood still.
    plat = np.frombuffer(town.sec[b'PLAT'], '<f4').reshape(-1, 12).copy()
    gone = 0
    holds = town.original
    keep = np.ones(len(holds), bool)
    for at in AT.values():
        at = np.array(at)*1024
        local = lambda q: ((q-at)@across/M, (q-at)@sea/M)
        a, b = local(plat[:, [0, 2]]), local(plat[:, [3, 5]])
        hit = (np.abs(a[0]) < 15.3) & (np.abs(b[0]) < 15.3) & (np.abs(a[1]) < 6) & (np.abs(b[1]) < 6) & (np.abs(plat[:, 1]/M-.55) < .02)
        for i in np.flatnonzero(hit):                       # rows keep their numbers: a hand's breadth, far below the bed
            plat[i, [0, 2]], plat[i, [3, 5]], plat[i, [1, 4]] = at, at+4, -40*M
            gone += 1
        a, b = local(holds['a'][:, ::2]), local(holds['b'][:, ::2])
        up = holds['a'][:, 1]/M
        keep &= ~((np.abs(a[0]) < 15.1) & (np.abs(b[0]) < 15.1) & (a[1] > -1.2) & (a[1] < 6) & (b[1] > -1.2) & (b[1] < 6) &
                  ((np.abs(up-.55) < .02) | (np.abs(up-1.57) < .02)))
    assert gone == 4 and (~keep).sum() == 24, (gone, int((~keep).sum()))
    # The pier head: one block to stand on, its rails, and the quay's own edge and railing gone where the two meet.
    post = np.array(AT[1])*1024
    spot = lambda x, z, y=0.: np.array([*(post+(across*x+sea*z)*M), y])[[0, 2, 1]]
    row = far.copy()
    row['p'], row['mesh'], row['seed'] = far['p'], made['head'], 0x766c6b10
    town.props.append(row)
    town.deck(spot(-20, -14.4), spot(-20, 5.6), 9.2, 10.)
    for way in RAILS:
        for a, b in zip(way, way[1:]):
            town.wall(spot(*a), spot(*b), .04, 0, 1.12*M)
            town.grip(spot(*a, 1.1*M), spot(*b, 1.1*M), flags=17)
    seen = lambda q, at: (((q-np.array(at)*1024)@across)/M, ((q-np.array(at)*1024)@sea)/M)
    x, z = seen(town.at[:, [0, 2]], AT[1])
    rails = np.char.find(town.kind.astype(str), 'railing') >= 0
    old = rails & (x > -23.6) & (x < -15.45) & (z > -15.5) & (z < -5) | rails & (abs(x-15.4) < .3) & (abs(z+.7) < .5)      # and before the way over
    x, z = seen(town.at[:, [0, 2]], AT[-1])
    old |= rails & (abs(abs(x)-15.4) < .3) & (z > -1.6) & (z < 1.6)
    old = np.flatnonzero(old)
    mid = (holds['a']+holds['b'])/2
    for i in old:
        town.things['p'][i, 1] -= 60*M
        keep &= ~((holds['kind'] == 6) & (np.hypot(mid[:, 0]-town.at[i, 0], mid[:, 2]-town.at[i, 2]) < .75*M) & (np.abs(mid[:, 1]) < 2*M))
    edge = np.frombuffer(town.sec[b'WALL'], '<f4').reshape(-1, 8).copy()
    a, b = seen(edge[:, [0, 1]], AT[1]), seen(edge[:, [2, 3]], AT[1])
    meets = (a[0] < -14.7) & (b[0] < -14.7) & (a[0] > -22) & (b[0] > -22) & (a[1] < -7) & (b[1] < -7) & (a[1] > -15) & (b[1] > -15) & (edge[:, 4] > 0)
    edge[meets, 4] = -.3*M
    town.sec[b'WALL'] = edge.tobytes()
    print('rails gone', len(old), 'their holds', int((~keep).sum())-24, 'edges lowered', int(meets.sum()))
    town.original = holds[keep]
    town.sec[b'PLAT'] = plat.tobytes()
    fresh = len(town.things)
    town.finish()
    # Things added at the end belong to no chunk yet: the nearest one with a free second span takes them all.
    spans = np.frombuffer(town.sec[b'GDS3'], '<u4').reshape(-1, 2).copy()
    chunks = np.frombuffer(town.sec[b'CHNK'], CHNK).copy()
    middle = np.array(AT[1])*1024
    free, = np.nonzero(spans[:, 1] == 0)
    pick = free[np.linalg.norm(chunks['c'][free][:, ::2]-middle, axis=1).argmin()]
    spans[pick] = fresh, len(town.props)
    c = chunks[pick]
    for q in town.props:
        c['r'] = max(c['r'], np.linalg.norm(q['p']-c['c'])+24*M)
        c['high'], c['low'] = max(c['high'], q['p'][1]+7*M), min(c['low'], q['p'][1]-10*M)
    town.sec[b'GDS3'], town.sec[b'CHNK'] = spans.tobytes(), chunks.tobytes()
    mesh = np.frombuffer(town.sec[b'MESH'], MESH).copy()    # thirty metres of gate are seen from the pier
    mesh['near'][list(made.values()), 1] = 700*M
    town.sec[b'MESH'] = mesh.tobytes()
    print(made, 'floors gone', gone, 'holds gone', int((~keep).sum()))
    town.save(new)


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
