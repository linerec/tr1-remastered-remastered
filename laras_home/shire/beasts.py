"""The animals of the country: sheep, cows, rooks and gulls, in parts that turn on each other (src/country_life.cpp moves
them by gait.json). Metres, y up, z the way they look; every part's own zero is the joint it hangs on.

    python -B -I run.py beasts OUT.png       a look at them
"""
import sys
from math import cos, pi, sin
from pathlib import Path

import numpy as np

sys.path.append(str(Path(__file__).resolve().parents[1]/'city'))
import people_cloth as C
from people_layers import open_sky

METRE = 434.
VERTEX = np.dtype([('p', '<f4', 3), ('n', 'i1', 4), ('uv', '<f4', 2), ('c', 'u1', 4), ('k', 'u1', 4)])
PLAIN, CLOTH = 0, 13                                                             # machine_kit.h, Kind


def waves(p, seed, size):
    """Soft noise in space, -1..1."""
    r = np.random.default_rng(seed)
    out = np.zeros(p.shape[:-1])
    for _ in range(7):
        d = r.normal(size=3); d /= np.linalg.norm(d)
        out += np.sin(p@d*2*pi/size*r.uniform(.7, 1.4)+r.uniform(0, 6.3))
    return out/3.2


class Clay:
    """A lump in space: eggs and bones that run into each other."""

    def __init__(self, lo, hi, step):
        self.s, self.f = C.Space(lo, hi, step), None

    def add(self, e, k=.03):
        self.f = e if self.f is None else C.merge(e, self.f, k)
        return self

    def egg(self, c, r, tilt=0., k=.03, bumps=None):
        p = self.s.p-np.array(c, float)
        y, z = p[..., 1]*cos(tilt)+p[..., 2]*sin(tilt), p[..., 2]*cos(tilt)-p[..., 1]*sin(tilt)
        e = (np.sqrt((p[..., 0]/r[0])**2+(y/r[1])**2+(z/r[2])**2)-1)*min(r)
        return self.add(e+(bumps(self.s.p) if bumps else 0), k)

    def bone(self, a, b, ra, rb, k=.02, flat=1.):
        a, b = np.array(a, float), np.array(b, float)
        p, d = self.s.p-a, b-a
        t = np.clip((p@d)/(d@d), 0, 1)
        q = p-t[..., None]*d
        return self.add(np.sqrt((q[..., 0]*flat)**2+q[..., 1]**2+q[..., 2]**2)-(ra+(rb-ra)*t), k)

    def skin(self, colour, count, rough=.9, kind=PLAIN, soften=1):
        """Vertices and about count triangles; colour(p, n) gives 0..255."""
        v, t = self.s.skin(self.f.astype(np.float32))
        v = C.relax(v, t, soften)
        n = C.normals(v, t)
        ao = np.clip(open_sky(v, n, t, rays=48, size=200), .25, 1)
        c = np.clip(colour(v, n), 0, 255)
        o = np.zeros(len(v), VERTEX)
        o['p'], o['n'][:, :3] = v*METRE, np.rint(n*127)
        o['c'][:, :3], o['c'][:, 3] = np.rint(c), 255
        o['k'] = np.stack([np.full(len(v), rough*255), np.zeros(len(v)), np.full(len(v), kind), ao*255], 1).astype('u1')
        return thin(o, t, count)


def thin(o, t, count):
    """Fewer triangles, few where it is round and one colour, and only the corners they use."""
    a = np.concatenate([o['n'][:, :3]/127., o['c'][:, :3]/255.], 1)
    t = C.fewer(o['p']/METRE, t, a, [.25, .25, .25, .55, .55, .55], count)
    u, t = np.unique(t, return_inverse=True)
    t = C.order(t.reshape(-1, 3), len(u))
    return o[u], t.astype('<u4')


def join(*parts):
    """(mesh, offset, pitch) put together into one mesh, for animals far away."""
    V, T, base = [], [], 0
    for (v, t), at, a in parts:
        v = v.copy()
        c, s = cos(a), sin(a)
        for f in ('p', 'n'):
            y, z = v[f][:, 1].astype(float), v[f][:, 2].astype(float)
            v[f][:, 1], v[f][:, 2] = y*c-z*s, y*s+z*c
        v['p'] += np.array(at, 'f4')*METRE
        V.append(v); T.append(t+base); base += len(v)
    return thin(np.concatenate(V), np.concatenate(T), 460)


# ---------------------------------------------------------------------------------------------- sheep
def fleece(v, n, base=(226, 218, 196)):
    k = 1+.05*waves(v, 5, .09)+.05*waves(v, 6, .30)-.20*np.clip((.50-v[:, 1])/.25, 0, 1)
    return np.array(base)*k[:, None]


def sheep(step=.021):
    """A Down ewe: a cloud on black sticks."""
    curls = lambda p: .013*waves(p, 1, .11)+.006*waves(p, 2, .05)
    m = {}
    b = Clay((-.40, .20, -.72), (.40, 1.02, .66), step)
    b.egg((0, .62, .02), (.215, .225, .43), bumps=curls).egg((0, .63, -.34), (.215, .225, .235), k=.09, bumps=curls).egg((0, .66, .30), (.185, .215, .22), k=.09, bumps=curls)
    b.egg((0, .47, .22), (.135, .10, .17), k=.08).bone((0, .66, -.55), (0, .50, -.605), .036, .026, k=.03)
    m['sheep_body'] = b.skin(fleece, 900)
    a = Clay((-.22, -.24, -.20), (.22, .26, .52), step)
    a.bone((0, .0, -.06), (0, .01, .325), .145, .084)
    a.f = a.f+curls(a.s.p)
    m['sheep_neck'] = a.skin(fleece, 260)
    h = Clay((-.16, -.16, -.11), (.16, .14, .27), step*.6)
    h.egg((0, .01, .0), (.074, .082, .098)).bone((0, -.004, .06), (0, -.034, .185), .060, .036, k=.03).egg((0, -.036, .195), (.034, .030, .026), k=.02)
    for x in (1, -1):
        h.bone((x*.055, .035, -.020), (x*.135, .022, -.030), .023, .012, k=.012, flat=1)
    face = lambda v, n: np.where((np.hypot(abs(v[:, 0])-.052, v[:, 1]-.022) < .016)[:, None] & (v[:, 2] > .02)[:, None], (12, 10, 10), np.array((44, 40, 38))*(1+.10*waves(v, 9, .05))[:, None])
    m['sheep_head'] = h.skin(face, 340, .7)
    black = lambda v, n: np.array((40, 36, 34))*(1+.12*waves(v, 4, .06))[:, None]
    u = Clay((-.09, -.30, -.10), (.09, .10, .10), step*.62)
    u.bone((0, .02, 0), (0, -.245, .0), .066, .029)
    m['sheep_upper'] = u.skin(lambda v, n: np.where((v[:, 1] > -.10+.03*waves(v, 3, .05))[:, None], fleece(v+[0, .5, 0], n, (214, 205, 182)), black(v, n)), 130)
    l = Clay((-.07, -.29, -.07), (.07, .06, .09), step*.55)
    l.bone((0, .0, 0), (0, -.215, .0), .027, .018).bone((0, -.225, .004), (0, -.246, .014), .021, .025, k=.012)
    m['sheep_lower'] = l.skin(black, 90, .8)
    lie = Clay((-.44, -.02, -.72), (.44, .86, .66), step)
    lie.egg((.02, .255, .02), (.235, .235, .43), bumps=curls).egg((.03, .245, -.33), (.255, .225, .245), k=.09, bumps=curls).egg((0, .30, .30), (.19, .225, .22), k=.09, bumps=curls)
    lie.bone((-.12, .085, .28), (-.10, .040, .50), .050, .030, k=.05).bone((.14, .085, .26), (.15, .040, .46), .050, .030, k=.05).bone((-.20, .080, -.40), (-.25, .042, -.12), .060, .030, k=.05)
    m['sheep_lie'] = lie.skin(lambda v, n: np.where((v[:, 1] < .075)[:, None], (44, 40, 38), fleece(v+[0, .33, 0], n)), 950)
    return m


# ---------------------------------------------------------------------------------------------- cows
def patches(seed):
    """Black on white, as Friesians are."""
    def f(v, n, base=(214, 208, 196)):
        k = waves(v*[1, .8, 1], seed, 1.05)+.35*waves(v, seed+1, .42)
        dark = np.clip((k+.10)/.05+.5, 0, 1)[:, None]
        soil = np.clip((.62-v[:, 1])/.4, 0, 1)[:, None]*.3
        c = np.array(base)*(1-dark)+np.array((30, 27, 26))*dark
        return c*(1-soil)+np.array((120, 100, 74))*soil*(.6+.4*(1-dark))
    return f


def cow(seed, step=.040):
    p = patches(seed)
    m = {}
    b = Clay((-.50, .30, -1.10), (.50, 1.62, 1.02), step)
    b.egg((0, .98, .05), (.325, .365, .74)).egg((0, 1.04, -.55), (.29, .30, .40), k=.16).egg((0, 1.04, .54), (.235, .33, .36), k=.16)
    b.bone((0, 1.34, .52), (0, 1.33, -.62), .055, .050, k=.10).bone((-.23, 1.26, -.52), (.23, 1.26, -.52), .055, .055, k=.08).bone((0, 1.27, -.86), (0, 1.33, -.70), .045, .05, k=.06)
    b.egg((0, .78, .64), (.13, .20, .16), k=.12).egg((0, .60, -.46), (.155, .125, .19), k=.07)
    b.bone((0, 1.27, -.86), (0, 1.00, -.95), .042, .034, k=.05).bone((0, 1.00, -.95), (0, .60, -.945), .034, .044, k=.03)
    pink = lambda v, n: np.where(((v[:, 1] < .60) & (abs(v[:, 2]+.46) < .24) & (abs(v[:, 0]) < .2))[:, None], (206, 160, 146), p(v, n))
    m['cow_body'] = b.skin(pink, 1500, .75)
    a = Clay((-.26, -.36, -.26), (.26, .36, .88), step*.8)
    a.bone((0, .0, -.12), (0, .0, .67), .225, .118, flat=1.25)
    m['cow_neck'] = a.skin(lambda v, n: p(v+[0, 1.2, .72], n), 320, .75)
    h = Clay((-.34, -.26, -.18), (.34, .26, .52), step*.5)
    h.egg((0, .02, .02), (.112, .125, .15)).bone((0, .005, .12), (0, -.05, .33), .098, .076, k=.05).egg((0, -.06, .37), (.085, .068, .058), k=.04)
    for x in (1, -1):
        h.bone((x*.10, .055, -.055), (x*.255, .040, -.085), .040, .020, k=.02).bone((x*.075, .12, -.06), (x*.13, .20, -.035), .020, .010, k=.012)
    blaze = np.random.default_rng(seed).uniform(.02, .055)

    def face(v, n):
        c = np.where(((abs(v[:, 0]) < blaze+.03*np.clip(v[:, 2]-.1, 0, 1)) & (n[:, 1]+n[:, 2]*.4 > .1))[:, None], (212, 206, 196), (34, 30, 29))
        c = np.where((v[:, 2] > .375)[:, None], (150, 118, 112), c)
        c = np.where(((np.hypot(v[:, 1]-.035, v[:, 2]-.075) < .026) & (abs(v[:, 0]) > .07))[:, None], (8, 7, 8), c)
        return np.where((v[:, 1] > .125)[:, None], (196, 184, 158), c)
    m['cow_head'] = h.skin(face, 460, .6)
    u = Clay((-.17, -.60, -.18), (.17, .20, .18), step*.6)
    u.bone((0, .06, 0), (0, -.46, .0), .135, .062)
    m['cow_upper'] = u.skin(lambda v, n: p(v+[.3, 1.0, .5], n), 200, .75)
    l = Clay((-.12, -.60, -.12), (.12, .10, .14), step*.5)
    l.bone((0, .0, 0), (0, -.41, .0), .058, .040).bone((0, -.43, .006), (0, -.475, .020), .046, .056, k=.02)
    m['cow_lower'] = l.skin(lambda v, n: np.where((v[:, 1] < -.425)[:, None], (52, 46, 42), np.array((196, 188, 172))*(1-.30*np.clip((-v[:, 1]-.1)/.3, 0, 1))[:, None]), 130, .8)
    lie = Clay((-.62, -.04, -1.10), (.62, 1.16, 1.02), step)
    # On her belly, one hip under her: the paunch spreads, the hips and the shoulder blades stand out of it.
    lie.egg((.04, .36, .04), (.405, .335, .60)).egg((.05, .46, -.56), (.315, .315, .31), k=.13).egg((0, .52, .50), (.235, .335, .29), k=.13)
    lie.bone((0, .85, .56), (.02, .765, .02), .050, .045, k=.09).bone((.02, .765, .02), (.03, .80, -.60), .045, .050, k=.09)
    lie.bone((-.20, .735, -.54), (.27, .725, -.54), .058, .058, k=.05).egg((-.16, .60, .44), (.075, .19, .12), k=.07).egg((.16, .60, .44), (.075, .19, .12), k=.07)
    lie.egg((-.335, .285, -.50), (.125, .235, .30), k=.05).egg((.385, .235, -.52), (.115, .195, .27), k=.05).egg((0, .33, .74), (.12, .20, .15), k=.10)
    lie.bone((-.19, .17, .50), (-.13, .080, .84), .090, .052, k=.05).bone((-.13, .080, .84), (-.15, .062, .93), .052, .050, k=.03)
    lie.bone((.24, .20, .48), (.30, .085, .72), .090, .058, k=.05).bone((.30, .085, .72), (.27, .055, .42), .052, .045, k=.03)
    lie.bone((-.40, .13, -.62), (-.47, .070, -.10), .085, .052, k=.05).bone((-.47, .070, -.10), (-.47, .058, -.01), .052, .050, k=.03)
    lie.bone((.03, .75, -.84), (.10, .40, -.93), .036, .028, k=.04).bone((.10, .40, -.93), (.20, .075, -.90), .028, .046, k=.03)
    hoof = lambda v: ((v[:, 1] < .13) & ((v[:, 2] > .885) & (abs(v[:, 0]+.15) < .1) | (abs(v[:, 2]+.02) < .055) & (v[:, 0] < -.40)))[:, None]
    m['cow_lie'] = lie.skin(lambda v, n: np.where(hoof(v), (52, 46, 42), p(v+[0, .52, 0], n)), 1900, .75)
    return m


# ---------------------------------------------------------------------------------------------- birds
def bird(body, wing, tip, beak, size=1.):
    m = {}
    b = Clay((-.09, -.10, -.32), (.09, .11, .26), .013)
    b.egg((0, 0, 0), (.052, .050, .145)).egg((0, .018, .150), (.034, .034, .044), k=.03).bone((0, .014, .180), (0, .004, .232), .013, .004, k=.008)
    b.egg((0, .006, -.20), (.050, .011, .085), k=.02)
    m['body'] = b.skin(lambda v, n: np.where((v[:, 2] > .188)[:, None], beak, body), 190, .55)
    # A wing: the arm and the hand, with fingers; flat, seen from both sides (the renderer turns normals to the eye).
    out = np.array([(0, .075), (.16, .095), (.30, .075), (.40, .045), (.47, .010), (.455, -.020), (.40, -.030), (.42, -.060), (.35, -.062), (.355, -.090), (.28, -.085), (.18, -.095), (.08, -.10), (0, -.090)])
    v = np.zeros(len(out)+1, VERTEX)
    v['p'][:-1, 0], v['p'][:-1, 2] = out.T*METRE
    v['p'][-1] = (.20*METRE, 0, 0)
    far = np.append(out[:, 0], .2)
    v['n'][:, 1] = 127
    v['c'][:, :3] = np.where((far > .33)[:, None], tip, wing)
    v['c'][:, 3] = 255
    v['k'] = (150, 0, PLAIN, 255)
    k = np.arange(len(out))
    t = np.stack([np.full(len(out), len(out)), k, np.roll(k, -1)], 1)
    m['wing'] = v, np.concatenate([t, t[:, ::-1]]).astype('<u4')
    for q in m.values():
        q[0]['p'] *= size
    return m


def every():
    out = sheep()
    J = JOINTS['sheep']
    stand = lambda b, neck, head, kind: join((b[kind+'_body'], (0, 0, 0), 0), (b[kind+'_neck'], JOINTS[kind]['neck'], neck), (b[kind+'_head'], tip(kind, neck), head),
                                             *[(b[kind+'_upper'], q, 0) for q in JOINTS[kind]['legs']], *[(b[kind+'_lower'], (q[0], q[1]-JOINTS[kind]['knee'], q[2]), 0) for q in JOINTS[kind]['legs']])
    lying = lambda b, neck, head, kind: join((b[kind+'_lie'], (0, 0, 0), 0), (b[kind+'_neck'], JOINTS[kind]['neck_lie'], neck), (b[kind+'_head'], tip(kind, neck, 'neck_lie'), head))
    out['sheep_far_graze'], out['sheep_far_stand'] = stand(out, *J['graze'], 'sheep'), stand(out, *J['up'], 'sheep')
    out['sheep_far_lie'] = lying(out, *J['up'], 'sheep')
    for i, seed in enumerate((11, 37, 58)):
        c = cow(seed)
        J = JOINTS['cow']
        c['cow_far_graze'], c['cow_far_stand'], c['cow_far_lie'] = stand(c, *J['graze'], 'cow'), stand(c, *J['up'], 'cow'), lying(c, *J['up'], 'cow')
        out.update({k.replace('cow', f'cow{i}'): v for k, v in c.items()})
    for name, m in (('rook', bird((22, 22, 26), (24, 24, 29), (18, 18, 22), (92, 88, 82))), ('gull', bird((232, 232, 230), (150, 158, 166), (40, 42, 46), (206, 168, 52), 1.15))):
        out.update({f'{name}_{k}': v for k, v in m.items()})
    return out


# Where the parts hang (metres in the animal), and how neck and head are held: angles about x, down is positive.
JOINTS = {
    'sheep': dict(neck=(0, .62, .39), neck_lie=(0, .36, .39), length=.335, legs=[(.115, .490, .27), (-.115, .490, .27), (.120, .490, -.36), (-.120, .490, -.36)], knee=.245, foot=.246,
                  graze=(1.16, 1.28), up=(-.80, .26), stride=.62),
    'cow': dict(neck=(0, 1.08, .68), neck_lie=(0, .60, .68), length=.67, legs=[(.17, .94, .50), (-.17, .94, .50), (.18, .94, -.58), (-.18, .94, -.58)], knee=.46, foot=.48,
                graze=(1.12, 1.32), up=(-.14, .42), stride=1.15),
}


def tip(kind, neck, joint='neck'):
    j = JOINTS[kind]
    x, y, z = j[joint]
    return x, y-sin(neck)*j['length'], z+cos(neck)*j['length']


if __name__ == '__main__':
    m = every()
    print('\n'.join(f'{k:18s} {len(v):6d} corners {len(t):6d} triangles' for k, (v, t) in m.items()))
