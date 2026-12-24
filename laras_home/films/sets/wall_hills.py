"""The hill behind the manor, where the Wall goes over it: the set of `modern.film` (helicopter and crane).
x east, y up, z north (away). The Wall comes from the west tower down through the saddle and up to the east tower; behind it lies a hollow of high grass, and in its
north side the hole. Far off: the manor's chimneys, a line of sea, the ranges."""
import math
import os
import sys

import numpy as np
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..')]
import pictures as pic                                      # noqa: E402
from longwall import Run, tower                             # noqa: E402
from shapes import Bag, lin, rough, smooth, turned          # noqa: E402
from facing import emit                                     # noqa: E402
from growth import pine, reed, scrub                        # noqa: E402

# x, z, ground
LINE = [(-330, 300, 58), (-250, 262, 52), (-165, 214, 46), (-92, 160, 43), (-62, 128, 38), (-30, 97, 27), (4, 78, 18), (40, 69, 12.5), (78, 70, 11), (118, 79, 13.5), (165, 100, 21), (214, 134, 31), (262, 180, 40), (330, 232, 44), (420, 262, 50)]
TOWERS = (3, 12)                                            # the keys the towers stand on
HOLLOW = (72.0, 95.5)                                        # the landing
HOLE = (77.5, 104.5, 215.)                                  # x z, the way it looks (yaw)
FAR = 2400.
LENSES = ((74., 93.4), (72.9, 93.7), (70.4, 92.9), (69.5, 91.6), (68.7, 90.4))        # where the film's cameras stand in the grass: no blade before the glass
SIDE = 512


def hills(x, z):
    """the bare land"""
    p = np.stack([x, z], -1)
    h = 9+rough(p, 3, 310, 9)+rough(p, 4, 120, 3.2)+rough(p, 5, 34, .55)
    for cx, cz, r, top in ((-92, 168, 70, 34), (-210, 260, 120, 32), (262, 190, 90, 27), (120, 178, 62, 24), (60, 196, 58, 21), (-20, 210, 85, 20), (-70, 40, 80, 15), (20, -30, 60, 20), (170, 20, 75, 13), (-240, 120, 110, 12), (330, 60, 110, 18)):
        h = h+top*np.exp(-((x-cx)**2+(z-cz)**2)/(2*(r*.62)**2))
    r = np.hypot(x-40, z-90)
    h = h+smooth((r-330)/900)*(46+rough(p, 7, 420, 40)+rough(p, 8, 170, 13))
    # the hollow behind the Wall
    d = np.hypot((x-HOLLOW[0])*.8, z-HOLLOW[1]+4); w = np.exp(-(d/25)**2)
    h = h*(1-w)+w*(10.2+rough(p, 9, 22, .5))
    return h


class Land:
    def __init__(self):
        self.run = Run(LINE)
        self.tree = cKDTree(self.run.c)

    def __call__(self, x, z):
        x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
        h = hills(x, z)
        d, i = self.tree.query(np.stack([x, z], -1))
        w = np.exp(-(np.maximum(d-4, 0)/19)**2)
        h = h*(1-w)+w*(self.run.g[i]-.4+.8*rough(np.stack([x, z], -1), 12, 26, .6))
        # the slope the hole is in: steep towards the hollow
        a = math.radians(HOLE[2]); fx, fz = math.sin(a), math.cos(a)
        u = (x-HOLE[0])*fx+(z-HOLE[1])*fz; v = (x-HOLE[0])*fz-(z-HOLE[1])*fx           # out of the hill, along it
        bank = 10.6+7.5*smooth((1.5-u)/9.)
        w = np.exp(-(v/11)**2)*smooth((9-u)/8)*smooth((u+22)/12)
        h = h*(1-w)+w*bank
        # the mouth: level ground as far in as the rock covers it
        m = smooth((2.45-np.abs(v))/.5)*smooth((u+2.3)/.7)*smooth((5-u)/2); return h*(1-m)+m*np.minimum(h, 10.55)


def hole(B, land):
    """an opening of old stone in the bank, two boulders fallen beside it; it goes in and round a corner"""
    n = 40; w = np.linspace(-.18, math.pi+.18, n)           # from the ground over the top to the ground
    rx, ry = 1.55, 2.15
    ring = np.stack([rx*np.cos(w)*(1+.05*np.sin(5*w)), ry*np.sin(w)], 1)
    a = math.radians(HOLE[2]); y = float(land(HOLE[0]+1.5*math.sin(a), HOLE[1]+1.5*math.cos(a)))-.15
    def out(p):                                             # own axes: x along the bank, z out of it
        return turned(p, HOLE[2])+(HOLE[0], y, HOLE[1])
    # the stone's face round the opening: from its lip outwards and back into the bank
    rows = []
    for k, (g, z) in enumerate(((0, .9), (.10, 1.35), (.28, 1.55), (.62, 1.5), (1.1, 1.2), (1.75, .5), (2.4, -.8), (2.9, -2.6))):
        e = np.stack([ring[:, 0]*(1+g/rx*.95), ring[:, 1]*(1+g/ry*.72), np.full(n, z)], 1)
        nz = rough(e, 21, 1.3, .20)+rough(e, 22, .45, .06)
        e = e*(1+nz[:, None]*(.30, .30, 0)); e[:, 2] += nz*1.5*(k > 0); rows.append(e)
    B.grid('rock', out(np.array(rows)), metres=3.)
    # inwards
    rows = []
    for k, z in enumerate(np.linspace(.9, -9, 14)):
        bend = max(0, -z-2)**1.5*.10
        e = np.stack([ring[:, 0]*(1+.10*math.sin(k*1.7))+bend, ring[:, 1]*(1+.08*math.sin(k*2.3)), np.full(n, z)], 1); nz = rough(e, 23, .9, .16); e[:, :2] *= (1+nz)[:, None]
        rows.append(e)
    night = np.interp(np.linspace(.9, -9, 14), (-1.4, -.6, .2, .9), (.0, .10, .26, .42))[:, None, None]        # the light stays outside
    B.grid('rock', out(np.array(rows)), metres=3., tint=np.broadcast_to(night*(1, .95, .90), (14, n, 3)))
    f = np.array([[(sx+max(0, -z-2)**1.5*.10, .06*math.sin(z*3), z) for sx in (-1.9, -.8, .4, 1.9)] for z in np.linspace(2.6, -9, 14)])
    B.grid('earth', out(f), metres=3., tint=np.broadcast_to(np.interp(np.linspace(2.6, -9, 14), (-1.4, -.4, .6, 2.), (0., .10, .30, .5))[:, None, None], (14, 4, 3)))
    # the hill's own ground cannot be cut open: it rises behind the mouth like a wall of earth. Before it, black
    lip = np.concatenate([ring*1.12, [(ring[-1, 0]*1.12, -.6), (ring[0, 0]*1.12, -.6)]]); mid = lip.mean(0); k = len(lip); B.tri('dark', out(np.array([(x, y_, -1.42) for x, y_ in lip]+[(mid[0], mid[1], -1.42)])), [(i, (i+1) % k, k) for i in range(k)])
    B.tri('dark', out(np.array([(-4, -1, -8.9), (6, -1, -8.9), (6, 5, -8.9), (-4, 5, -8.9)])), [(0, 1, 2), (0, 2, 3)])
    for k, (px, pz, s) in enumerate(((2.75, 1.9, (1.15, .85, .95)), (-2.9, 1.5, (.8, .55, .7)), (3.9, 2.9, (.5, .36, .45)), (-2.2, 2.6, (.36, .25, .3)))):
        boulder(B, out(np.array([px, s[1]*.55, pz])), s, 30+k)
    return y


def boulder(B, at, s, seed, m='rock'):
    u = np.linspace(0, 2*math.pi, 22, endpoint=False); v = np.linspace(-math.pi/2, math.pi/2, 13)
    d = np.stack([np.cos(v)[:, None]*np.cos(u), np.repeat(np.sin(v)[:, None], 22, 1), np.cos(v)[:, None]*np.sin(u)], -1)
    d = d*(1+rough(d, seed, 1.6, .22)+rough(d, seed+50, .5, .05))[..., None]
    d = np.sign(d)*np.abs(d)**.86
    B.grid(m, d*np.asarray(s)+np.asarray(at), close=True, metres=2.6)


def manor(B, x, y, z, turn):
    """her house, a kilometre off: gables and chimneys, no more"""
    b = Bag(); b.size = B.size
    def wing(x0, z0, x1, z1, h, r, along='x'):
        b.box('far_stone', (x0, 0, z0), (x1, h, z1), skip='d')
        if along == 'x':
            m = (z0+z1)/2; b.tri('far_slate', [(x0, h, z0), (x1, h, z0), (x1, h+r, m), (x0, h+r, m), (x0, h, z1), (x1, h, z1)], [(0, 1, 2), (0, 2, 3), (3, 2, 5), (3, 5, 4)]); b.tri('far_stone', [(x0, h, z0), (x0, h+r, m), (x0, h, z1), (x1, h, z0), (x1, h+r, m), (x1, h, z1)], [(0, 1, 2), (3, 4, 5)])
        else:
            m = (x0+x1)/2; b.tri('far_slate', [(x0, h, z0), (x0, h, z1), (m, h+r, z1), (m, h+r, z0), (x1, h, z0), (x1, h, z1)], [(0, 1, 2), (0, 2, 3), (3, 2, 5), (3, 5, 4)]); b.tri('far_stone', [(x0, h, z0), (m, h+r, z0), (x1, h, z0), (x0, h, z1), (m, h+r, z1), (x1, h, z1)], [(0, 1, 2), (3, 4, 5)])
    wing(-28, -6, 28, 7, 11, 6); wing(-30, -14, -17, 10, 11, 8, 'z'); wing(17, -14, 30, 10, 11, 8, 'z'); wing(-5, -11, 5, 8, 12, 7, 'z')
    for cx in (-24, -11, -8, 8, 11, 24):
        b.box('far_stone', (cx-1.1, 13, -1), (cx+1.1, 24, 1)); b.box('far_stone', (cx-1.4, 23, -1.3), (cx+1.4, 23.8, 1.3))
    B.add(b, at=(x, y, z), turn=turn)


def scaffold(S, at):
    """the west tower is not finished: tubes, boards and orange netting on its south face"""
    B = Bag(); x0, x1, z = -6., 6., -6.6
    for x in np.linspace(x0, x1, 7):
        for d in (0, -1.1): B.tube('tube', [(x, -13, z+d), (x, 8.4, z+d)], .035, 5)
    for y in np.arange(-11, 8.5, 2.):
        for d in (0, -1.1): B.tube('tube', [(x0-.4, y, z+d), (x1+.4, y, z+d)], .03, 5); B.tube('tube', [(x0-.4, y+1., z-1.1), (x1+.4, y+1., z-1.1)], .025, 5)
        B.box('timber', (x0-.3, y+.03, z-1.1), (x1+.3, y+.08, z-.05))
    for i in range(0, 6, 2): B.tube('tube', [(x0+2*i, -11, z-1.15), (x0+2*i+2, 7, z-1.15)], .025, 5)
    B.quad('orange_net', (x0, -3, z-1.2), (x1*.4, -3, z-1.2), (x1*.4, 5, z-1.2), (x0, 5, z-1.2)); S.material('tube', colour=lin(168, 170, 172), rough=.45, metal=.6); S.material('orange_net', colour=lin(214, 92, 30), rough=.9); emit(S, 'scaffold', B, at[:3], at[3])


def materials(S):
    S.material('wall_brick', metres=1.6, **pic.wall_brick()); S.material('wall_flag', metres=2., **pic.wall_flag())
    q = pic.rock(43, (.86, .88, .90)); q['colour'] = ashlar(q['colour']); S.material('ashlar', metres=3., **q)
    S.material('rock', metres=3., **pic.rock()); S.material('roof_tile', like='ashlar', metres=1.6, tint=(.55, .58, .60))
    S.ground_material('hill', pic.turf(31, .80), pic.turf(37, .25), pic.earth(), metres=5.); S.material('earth', like=('hill', 2), metres=3.)
    S.material('dark', colour=(.0012, .0012, .0016), rough=1.); S.material('blade', colour=(1., 1., 1.), rough=.8)
    S.material('far_stone', colour=lin(150, 146, 136), rough=.9); S.material('far_slate', colour=lin(78, 82, 92), rough=.7); S.material('timber', colour=lin(158, 128, 88), rough=.8); S.material('sea', colour=lin(52, 80, 98), rough=.25)


def grown(x, z, y, up):
    """how much green and how much bare earth: green in the hollows and to the north, earth where it is steep"""
    p = np.stack([x, z], -1); g = np.clip(.42+rough(p, 14, 75, .55)+rough(p, 15, 19, .28), 0, 1); e = np.clip((.87-up)*4.5+rough(p, 16, 11, .35)-.12, 0, 1); return g*(1-e), e


def ashlar(c):
    """the same stone, cut and laid in courses"""
    k, h, l = pic.bricks(1024, 3, 6, 5, joint=4)
    return pic.u8(pic.mix((70, 66, 58), c*(.86+.26*l[..., None]), h*1.5))


RINGS = [(16, .4), (48, 1.), (240, 3.), (960, 15.)]


def build(S):
    materials(S)
    land = Land(); run = land.run
    B = Bag(); B.size = dict(wall_brick=1.6, wall_flag=2., ashlar=3., rock=3., earth=3., roof_tile=1.6)
    S.terrain(land, RINGS, 'hill', mix=grown, at=(72., 96.))
    ranges(S); run.pieces(S)
    for k in TOWERS:
        x, z, g = LINE[k]; i = int(land.tree.query((x, z))[1]); w = run.where(run.s[i]); T = Bag(); tower(T, 0, 0, 0); emit(S, f'tower{k}', T, (w[0], w[1], w[2]), w[3])
    R = Bag(); hole(R, land); emit(S, 'hole', R, smooth=60)
    M = Bag(); manor(M, 0, 0, 0, 0); emit(S, 'manor', M, (-330, float(land(-330., 640.))+6, 640), 24)
    for k in range(6): V, F, U, C = reed(100+k, 1.15+.10*k, 17); S.mesh(f'reed{k}', V, np.concatenate([F, F[:, ::-1]]), 'blade', N=np.tile((0., 1., 0.), (len(V), 1)), tint=C**(1/2.2), far=160.)
    for k in range(4): V, F, U, C = reed(120+k, .50, 12, .009, .7, .16); S.mesh(f'tuft{k}', V, np.concatenate([F, F[:, ::-1]]), 'blade', N=np.tile((0., 1., 0.), (len(V), 1)), tint=C**(1/2.2), far=110.)
    r = np.random.default_rng(6)
    def sow(n, cx, cz, rad, kind, kinds, keep=lambda x, z: True, least=.8, most=1.25, power=.6):
        for _ in range(n):
            a, q = r.random()*6.283, rad*r.random()**power; x, z = cx+q*math.cos(a), cz+q*math.sin(a)
            if land.tree.query((x, z))[0] < 4.2 or not keep(x, z): continue
            S.put(f'{kind}{r.integers(kinds)}', x, None, z, yaw=r.random()*360, scale=least+(most-least)*r.random())
    a = math.radians(HOLE[2])
    def clear(x, z):
        """nothing grows in the hole's mouth, thin where she comes down and before the lens"""
        u, v = (x-HOLE[0])*math.sin(a)+(z-HOLE[1])*math.cos(a), (x-HOLE[0])*math.cos(a)-(z-HOLE[1])*math.sin(a); d = np.hypot(x-HOLLOW[0], z-HOLLOW[1])
        lens = min(math.hypot(x-cx, z-cz) for cx, cz in LENSES)
        return not (abs(v) < 2.6 and -9 < u < 4.5) and d > .45 and lens > .85 and (d > 2.8 or r.random() < .30) and (lens > 2. or r.random() < .35)
    sow(2100, HOLLOW[0], HOLLOW[1], 21, 'reed', 6, clear); sow(3600, HOLLOW[0], HOLLOW[1], 48, 'tuft', 4, clear); sow(6500, 30, 60, 170, 'tuft', 4, least=.9, most=2.2, power=.5)
    # pines, scrub and stones: along the Wall's foot and up the slopes
    S.material('bark', metres=1., **pic.timber(66, (70, 52, 38), None)); g = lambda x, z: float(land(np.float64(x), np.float64(z)))
    trees = {}
    for k, (x, z, high, lean) in enumerate(((-24, 66, 7., 1.4), (-46, 82, 5.5, -1.2), (27, 112, 6.5, 1.5), (104, 116, 7.5, -1.5), (118, 132, 5.5, 1.2), (52, 126, 6., -1.3), (140, 60, 7., 1.4), (-110, 118, 7.5, 1.3))):
        if k < 2: T = Bag(); pine(T, 40+k, high, lean); trees[k] = emit(S, f'pine{k}', T, (x, g(x, z), z), k*47), high       # two trees, turned and in other sizes
        else: [S.put(n, x, g(x, z), z, yaw=k*47+90, scale=high/trees[k % 2][1]) for n in trees[k % 2][0]]
    for k in range(3): V, F, U, C = scrub(60+k); S.mesh(f'scrub{k}', V, np.concatenate([F, F[:, ::-1]]), 'blade', N=np.tile((0., 1., 0.), (len(V), 1)), tint=C**(1/2.2), far=320.)
    for k in range(4): T = Bag(); boulder(T, (0, .1, 0), (.55, .34, .45), 70+k); emit(S, f'stone{k}', T, put=False, smooth=60)
    for _ in range(420):
        x, z = r.uniform(-150, 230), r.uniform(-20, 210)
        if land.tree.query((x, z))[0] > 5 and clear(x, z) and rough(np.array([x, z]), 81, 45, 1.) > .15: S.put(f'scrub{r.integers(3)}', x, None, z, yaw=r.random()*360, scale=r.uniform(.7, 2.1))
    for _ in range(170):
        x, z = r.uniform(-150, 230), r.uniform(-20, 210)
        if land.tree.query((x, z))[0] > 4.5 and clear(x, z): S.put(f'stone{r.integers(4)}_rock', x, None, z, yaw=r.random()*360, scale=r.uniform(.4, 1.)*(3 if r.random() < .12 else 1))
    scaffold(S, run.where(run.s[int(land.tree.query(LINE[3][:2])[1])]))
    S.mark('landing', HOLLOW[0], None, HOLLOW[1], 40); S.mark('hole', HOLE[0], None, HOLE[1], HOLE[2]); S.sky(hour=11.)


def ranges(S):
    """the ranges at the end of sight, and the sea to the west"""
    from setkit import fbm
    a = np.linspace(-2.2, 2.3, 520); rad = np.concatenate([np.linspace(1050, 1900, 26), [2050, 2250, FAR]]); X, Z = rad[:, None]*np.sin(a), rad[:, None]*np.cos(a)
    H = 330*fbm(X/620, Z/620, 6, 31, .5, ridged=True)*smooth((rad[:, None]-1020)/520)*(1-.75*smooth((rad[:, None]-1850)/500))+40*fbm(X/210, Z/210, 4, 32); H *= .22+.78*smooth((a+1.15)/.5)[None]; H = H-14      # to the west the land falls to the sea
    V = np.stack([X, H, Z], -1); h, w = X.shape
    i = (np.arange(h-1)[:, None]*w+np.arange(w-1)).ravel(); F = np.concatenate([np.stack([i, i+1, i+w+1], 1), np.stack([i, i+w+1, i+w], 1)])
    S.material('far_hill', like='rock', metres=160., tint=(.80, .86, .92)); S.far('ranges', V.reshape(-1, 3), F[:, ::-1], 'far_hill', smooth_=80)
    S.far('sea', np.array([(-2400, 1, 500), (-2400, 1, 2400), (900, 1, 2400), (900, 1, 500)], float), np.array([(0, 1, 2), (0, 2, 3)]), 'sea')
