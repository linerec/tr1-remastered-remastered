"""Takes the avatars apart so that any head goes on any body: every neck is cut by one tilted plane and led there into one
ring, the same for all men, all women, all boys and all girls."""
import numpy as np
from scipy.spatial import cKDTree

import people_cloth as C
import rocketbox as X

# From the joint of the neck: how high the cut is over it at z = 0 there, how it falls towards the front, the ring's middle.
PLANE = {'man': (.040, -.40, .004), 'woman': (.031, -.47, -.000), 'boy': (.031, -.40, .004), 'girl': (.024, -.47, .0)}
FULL = {'man': 'Male_Adult_16', 'woman': 'Female_Adult_17', 'boy': 'Male_Child_01', 'girl': 'Female_Child_01'}      # who shows a whole neck
BINS = 72
LAP = .006                                                  # so far the head goes on under the edge


def family(name):
    w = 'Female' in name
    return ('girl' if w else 'boy') if 'Child' in name else 'woman' if w else 'man'


class Neck:
    """The plane, and polar numbers round the neck in it."""

    def __init__(self, fam, joint):
        self.o = np.asarray(joint, float)
        self.high, self.slope, self.mid = PLANE[fam]
        self.k = 1/np.sqrt(1+self.slope**2)

    def over(self, v):
        """Metres over the plane."""
        d = v-self.o
        return (d[:, 1]-self.high-self.slope*(d[:, 2]-self.mid))*self.k

    def polar(self, v):
        d = v-self.o
        x, z = d[:, 0], (d[:, 2]-self.mid)/self.k
        return np.arctan2(x, z), np.hypot(x, z)


def welded(v, t):
    """Corners at one place as one: seams of the picture do not part a surface."""
    _, at = np.unique(np.rint(v*20000).astype(np.int64), axis=0, return_inverse=True)
    return at.ravel()


def skin_of(a, neck):
    """Triangles of the head's own surface: the piece the face is on."""
    t = a['t'][a['part'][a['t'][:, 0]] == 1]
    at = welded(a['v'], t)
    l = C.pieces(at[t], at.max()+1)[at]
    face = (a['part'] == 1) & (np.linalg.norm(a['v']-(a['face']['MNose']), axis=1) < .03)
    return t, t[l[t[:, 0]] == np.bincount(l[face]).argmax()]


def ring(a, neck, like=None):
    """How far the skin is from the middle, by angle; nan where there is none. like: a ring it cannot be far from, for
    hair crosses the plane too."""
    _, t = skin_of(a, neck)
    v = a['v']
    g = neck.over(v)
    p = []
    for i, j in ((0, 1), (1, 2), (2, 0)):
        x, y = t[:, i], t[:, j]
        m = (g[x] > 0) != (g[y] > 0)
        s = (g[x]/(g[x]-g[y]+1e-15))[m, None]
        p.append(v[x][m]*(1-s)+v[y][m]*s)
    p = np.concatenate(p)
    th, r = neck.polar(p)
    m = r < (.078 if neck.o[1] > 1.3 else .062) if like is None else np.abs(r/at_angle(like, th)-1) < .2
    th, r = th[m], r[m]
    out = np.full(BINS, np.nan)
    k = ((th/(2*np.pi)+.5)*BINS).astype(int) % BINS
    for b in range(BINS):
        if (k == b).any():
            out[b] = np.median(r[k == b])
    # Fill gaps of a bin or two; a real gap stays.
    for b in range(BINS):
        if np.isnan(out[b]) and not (np.isnan(out[b-1]) or np.isnan(out[(b+1) % BINS])):
            out[b] = (out[b-1]+out[(b+1) % BINS])/2
    return out


def at_angle(q, th):
    x = (th/(2*np.pi)+.5)*BINS-.5
    i = np.floor(x).astype(int)
    f = x-i
    return q[i % BINS]*(1-f)+q[(i+1) % BINS]*f


class Rings:
    """What every neck of a family is led into."""

    def __init__(self, avatars):
        """avatars: all of those that are used, by name."""
        self.neck, self.r, self.mine = {}, {}, {}
        for fam in PLANE:
            q = {n: a for n, a in avatars.items() if family(n) == fam}
            if not q:
                continue
            self.neck[fam] = Neck(fam, next(iter(q.values()))['j'][4])
            r = ring(q[FULL[fam]], self.neck[fam])
            for _ in range(8):
                r = np.where(np.isnan(r), np.nanmean([np.roll(r, 1), np.roll(r, -1)], 0), r)
            for n, a in q.items():
                self.mine[n] = ring(a, self.neck[fam], r)
            r = (r+r[::-1])/2                               # the same left and right
            for _ in range(2):
                r = r*.5+(np.roll(r, 1)+np.roll(r, -1))*.25
            self.r[fam] = r

    def lead(self, name, v, own=None):
        """Moves what is near the cut so that the skin there lies on the family's ring."""
        fam = family(name)
        neck, mine = self.neck[fam], self.mine[name] if own is None else own
        k = np.where(np.isnan(mine), 1., self.r[fam]/np.where(np.isnan(mine), 1., mine))
        k = np.clip(k, .8, 1.25)
        for _ in range(2):
            k = k*.5+(np.roll(k, 1)+np.roll(k, -1))*.25
        k = np.where(np.isnan(mine), k, self.r[fam]/np.where(np.isnan(mine), 1., mine))
        th, r = neck.polar(v)
        g = neck.over(v)
        w = (1-C.ease(np.abs(g), .004, .038))*(1-C.ease(r, .10, .15))
        f = 1+w*(at_angle(k, th)-1)
        out = v.copy()
        out[:, 0] = neck.o[0]+(v[:, 0]-neck.o[0])*f
        dz = v[:, 2]-neck.o[2]-neck.mid
        out[:, 2] = v[:, 2]+dz*(f-1)
        out[:, 1] = v[:, 1]+neck.slope*dz*(f-1)*w
        return out

    def outward(self, fam, v):
        """The normal of the ring at a corner."""
        th, _ = self.neck[fam].polar(v)
        e = .05
        p = lambda a: np.stack([np.sin(a)*at_angle(self.r[fam], a), np.cos(a)*at_angle(self.r[fam], a)], 1)
        d = p(th+e)-p(th-e)
        n = np.stack([d[:, 1]*-1, d[:, 0]], 1)*-1
        n /= np.linalg.norm(n, axis=1, keepdims=True)
        n *= np.sign((n*p(th)).sum(1, keepdims=True))
        out = np.stack([n[:, 0], np.zeros(len(n)), n[:, 1]], 1)
        return out


def plaits(v, t, neck, like):
    """Which triangles of the skin's piece are hair that hangs down past the cut: what crosses the plane away from the
    neck, and all below that hangs on it rather than on the neck."""
    g = neck.over(v)
    th, r = neck.polar(v)
    near = r < at_angle(like, th)*1.27
    q = g[t] > 0
    over, under = q.all(1), ~q.any(1)
    cross = ~over & ~under
    at_neck = cross & near[t].all(1)
    hair = cross & ~at_neck
    if not hair.any():
        return hair
    at = welded(v, t)
    low = np.flatnonzero(under)
    l = C.pieces(at[t[low]], at.max()+1)[at]
    n = l.max()+1
    by_neck, by_hair = np.bincount(l[t[at_neck].ravel()], minlength=n), np.bincount(l[t[hair].ravel()], minlength=n)
    hair[low] = (by_hair > by_neck)[l[t[low][:, 0]]]
    return hair


class Under:
    """What something is laid over: the clothes of some avatars, whichever sticks out most; as points, close together."""

    def __init__(self, avatars, collars=False, step=.006):
        self.q = []
        r = np.random.default_rng(3)
        for a in avatars:                                   # not the inside of collars
            v, t = a['v'], a['t'][a['part'][a['t'][:, 0]] == 0]
            area = np.linalg.norm(np.cross(v[t[:, 1]]-v[t[:, 0]], v[t[:, 2]]-v[t[:, 0]]), axis=1)/2
            t = np.repeat(t, r.poisson(area/step**2)+1, axis=0)
            b = r.dirichlet((1, 1, 1), len(t))[..., None]
            x, n, w = ((a[k][t]*b).sum(1) for k in 'vnw')
            n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
            d = x-a['j'][3]
            d[:, 1] = np.maximum(d[:, 1], 0)
            m = ((n*d).sum(1) > 0) & (collars | (np.abs(x[:, 0]) > .085) | (x[:, 1] < a['j'][7, 1]))
            self.q.append((x[m], n[m], w[m], cKDTree(x[m])))

    def beside(self, p):
        """Of the first of them: how far, and the weights and normals there."""
        v, n, w, tree = self.q[0]
        e, i = tree.query(p, k=5)
        m = n[i].sum(1)
        return e[:, 0], w[i].mean(1), m/np.maximum(np.linalg.norm(m, axis=1, keepdims=True), 1e-6)

    @staticmethod
    def off(q, p):
        """How far over that cloth, which way is out, and how far from it at all."""
        v, n, _, tree = q
        e, i = tree.query(p, k=6)
        d = n[i].sum(1)
        d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-6)
        return ((p-v[i].mean(1))*d).sum(1), d, e[:, 0]

    def over(self, p, t, gap, rounds=6, reach=.09, down=None):
        """Corners p of a mesh, pushed out until they lie gap over everything; neighbours share a push, as cloth does.
        down: 0..1, how much a corner also sinks until it lies on it."""
        at = welded(p, t)

        def shared(d, times):
            k = np.zeros((at.max()+1, 3))
            np.add.at(k, at, d)
            k /= np.bincount(at)[:, None]
            return k, C.relax(k, at[t], times)
        for _ in range(12 if down is not None else 0):
            s, d, e = self.off(self.q[0], p)
            p = p+shared(-d*(np.clip(s-gap, 0, .015)*down)[:, None], 2)[1][at]
        for turn in range(rounds):
            push = np.zeros_like(p)
            for q in self.q:
                s, d, e = self.off(q, p)
                d = d*(np.clip(gap-s, 0, .06)*(e < reach))[:, None]
                more = np.linalg.norm(d, axis=1) > np.linalg.norm(push, axis=1)
                push[more] = d[more]
            k, soft = shared(push, 5)
            if turn >= rounds-2:                            # at last everything that is still under comes out by itself
                soft = np.where(np.linalg.norm(k, axis=1, keepdims=True) > np.linalg.norm(soft, axis=1, keepdims=True), k, soft)
            p = p+soft[at]
        return p


def take(a, t, v=None):
    """The corners some triangles need, with all they carry."""
    u = np.unique(t)
    back = np.zeros(len(a['v']), int)
    back[u] = np.arange(len(u))
    w = np.concatenate([a['w'][u], np.zeros((len(u), 10))], 1)
    return dict(v=(a['v'] if v is None else v)[u], n=a['n'][u], uv=a['uv'][u], w=w, t=back[t], moves={k: d[u] for k, d in a['shapes'].items()}, old=u)


def cut(m, g, keep_lap=0.):
    """What of a mesh lies over g = -keep_lap; everything it carries is carried along."""
    names = sorted(m['moves'])
    q = C.clip(m['v'], m['t'], g+keep_lap, m['n'], m['uv'], m['w'], g, *[m['moves'][k] for k in names])
    v, t, n, uv, w, g = q[:6]
    n = n/np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    return dict(v=v, n=n, uv=uv, w=w/w.sum(1, keepdims=True), t=t, moves=dict(zip(names, q[6:])), g=g)


def joined(*ms):
    ms = [m for m in ms if m is not None and len(m['t'])]
    at = np.cumsum([0]+[len(m['v']) for m in ms])
    names = set().union(*[m['moves'] for m in ms])
    out = {k: np.concatenate([m[k] for m in ms]) for k in ('v', 'n', 'uv', 'w')}
    out['t'] = np.concatenate([m['t']+a for m, a in zip(ms, at)])
    out['moves'] = {k: np.concatenate([m['moves'].get(k, np.zeros((len(m['v']), 3))) for m in ms]) for k in names}
    out['g'] = np.concatenate([m.get('g', np.full(len(m['v']), 1.)) for m in ms])
    return out


SCHOOL = {'Female_Adult_02'}                                # goes to school too, where no beads are worn


def apart(a, rings, donor, whole=False):
    """head, cards, body, stump and the rest of an avatar. donor: one of the family with a whole neck. whole: a head that
    goes with its own body only (scarves): it is not cut."""
    fam = family(a['name'])
    neck = rings.neck[fam]
    v = rings.lead(a['name'], a['v'])
    b = dict(a, v=v)
    parts = a['part'][a['t'][:, 0]]
    out = {}
    t1, skin = skin_of(a, neck)
    is_skin = np.zeros(len(a['v']), bool)
    is_skin[skin] = True
    s = parts == 1
    rest = a['t'][s][~is_skin[a['t'][s][:, 0]]]             # eyes, teeth, plaits, beads
    low = np.zeros(len(a['v']), bool)
    if len(rest):                                           # beads lie under the cut as a whole
        at = welded(a['v'], rest)
        l = C.pieces(at[rest], at.max()+1)[at]
        g = neck.over(v)
        r = neck.polar(v)[1]
        for k in np.unique(l[rest]):
            m = np.unique(rest[l[rest[:, 0]] == k])
            low[m] = g[m].mean() < .004 and np.linalg.norm(a['v'][m].mean(0)-a['j'][5]) > .06 and r[m].max() < .16 and a['v'][m][:, 2].mean() > neck.o[2]
    if a['name'] in SCHOOL:
        rest = rest[~low[rest[:, 0]]]
    if whole:
        out['head'] = take(b, a['t'][s])
        out['head']['g'] = np.full(len(out['head']['v']), 1.)
    else:
        h = plaits(b['v'], skin, neck, rings.r[fam])
        hair = take(b, skin[h]) if h.any() else None
        if hair is not None:
            hair['g'] = np.full(len(hair['v']), 1.)
        skin = skin[~h]
        q = take(b, skin)
        g = neck.over(q['v'])
        head = cut(q, g)
        lap = cut(q, np.where(g > -LAP*2.5, -g, -1.))
        lap['g'] = -np.abs(lap['g'])
        lap['v'] = lap['v']-rings.outward(fam, lap['v'])*(.0012*C.ease(-lap['g'], .0, .002))[:, None]
        # Where a collar hid the neck there is none: the same place of a whole one, a little inside.
        extra = None
        if np.isnan(rings.mine[a['name']]).any():
            _, ds = skin_of(donor, neck)
            dv = rings.lead(donor['name'], donor['v'])
            q = take(dict(donor, v=dv, shapes={}), ds)
            extra = cut(q, neck.over(q['v']), LAP)
            m = extra['g'] < .075
            keep = m[extra['t']].all(1) & (np.abs(extra['v'][extra['t']][..., 0]).max(1) < .085)
            u = np.unique(extra['t'][keep])
            back = np.zeros(len(m), int)
            back[u] = np.arange(len(u))
            extra = dict({k: extra[k][u] for k in ('v', 'n', 'uv', 'w', 'g')}, t=back[extra['t'][keep]], moves={})
            inside = .0012+.004*C.ease(extra['g'], .03, .07)
            extra['v'] = extra['v']-extra['n']*(inside*C.ease(extra['g'], 0, .006))[:, None]
        others = take(b, rest[~low[rest[:, 0]]]) if len(rest) and (~low[rest[:, 0]]).any() else None
        if others is not None:
            others['g'] = np.full(len(others['v']), 1.)
        out['head'] = joined(head, lap, extra, others, hair)
        q = take(b, skin)
        g = neck.over(q['v'])
        if (g < 0).any():
            out['stump'] = cut(q, -g)
            out['stump']['g'] *= -1
        # Long hair hid the nape: the same place of a whole one, a little inside.
        if np.isnan(rings.mine[a['name']]).any() and 'stump' in out:
            _, ds = skin_of(donor, neck)
            q = take(dict(donor, v=rings.lead(donor['name'], donor['v']), shapes={}), ds)
            g = neck.over(q['v'])
            nape = cut(q, np.where(g > -.055, -g, -1))
            nape['g'] *= -1
            deep = np.abs(np.minimum(nape['g'], 0))
            nape['v'] = nape['v']-nape['n']*(C.ease(deep, 0, .006)*(.0012+.05*deep))[:, None]
            nape['moves'] = {}
            out['stump'] = joined(out['stump'], nape)
        beads = rest[low[rest[:, 0]]] if len(rest) else rest
        if len(beads):
            q = take(b, beads)
            q['g'] = np.full(len(q['v']), -1.)
            out['stump'] = joined(out.get('stump'), q)
        # On the ring both have the ring's normal.
        for k in ('head', 'stump'):
            if k in out:
                q = out[k]
                n = rings.outward(fam, q['v'])
                n[:, 1] = q['n'][:, 1]*.6
                near = (1-C.ease(np.abs(q['g']), .0, .020))[:, None]*(np.abs(q['g']) < .02)[:, None]
                q['n'] = q['n']*(1-near)+n/np.linalg.norm(n, axis=1, keepdims=True)*near
                q['n'] /= np.linalg.norm(q['n'], axis=1, keepdims=True)
    for p, name in [(0, 'body'), (2, 'cards')]+[(3+i, m) for i, m in enumerate(a['more'])]:
        t = a['t'][parts == p]
        if len(t):
            out[name] = take(b, t)
    return out
