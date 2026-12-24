"""The street trees: branches that grew, sprays of leaves on their twigs, and the picture those are cut from.

A crown is filled with points that want a branch; the tree grows towards them, step by step (space colonization, after
Runions and others, 2007). The branches get as thick as what hangs on them. Near by, every twig carries sprays with leaves
of their true size; from some thirty metres on, whole boughs hang on the limbs.

The picture 'leaves' holds four of these (CELLS), its opacity only their leaves. In its second half (roughness and so on,
which leaves have no use for) lie, leaf by leaf, a number that says when it falls and one that says when it turns, and the
twigs, which stay all winter. The smaller copies keep the share that is covered, and each of their pixels belongs to one
leaf: levels(). src/city_shaders.h reads them. python -B -I run.py trees RAW OUT.png draws the picture alone.
"""
import math
from functools import lru_cache
from random import Random

import numpy as np
from scipy.spatial import cKDTree

from mesh import Mesh

# Where a spray lies in the picture: left, bottom, right, top, v upwards. All their stalks are at the bottom's
# middle.
CELLS = dict(oval=(0., .5, .5, 1.), lobed=(.5, .5, 1., 1.), bough=(0., 0., .5, .5), small=(.5, 0., 1., .5))
NEAR = 13.                      # blocks: up to here the twigs, beyond the boughs
# kind: height of the crown's middle, its half sizes, trunk's radius, points, spray, its size, how many
KINDS = {
    'tree_a': dict(seed=1, mid=2180., size=(1480., 1360., 1480.), trunk=92., points=520, spray='oval', long=340., count=760, bough=860.),
    'tree_b': dict(seed=2, mid=2560., size=(1740., 1620., 1740.), trunk=108., points=620, spray='lobed', long=420., count=700, bough=1000.),
    'tree_c': dict(seed=3, mid=2820., size=(1060., 2330., 1060.), trunk=86., points=560, spray='small', long=320., count=800, bough=800.),
}


def unit(v):
    return v/np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


class Skeleton:
    """at: nodes; parent; r: how thick the branch from the parent to it is."""


@lru_cache(maxsize=None)
def grow(name):
    k = KINDS[name]
    g = np.random.default_rng(k['seed'])
    mid, size = np.array([0., k['mid'], 0.]), np.array(k['size'])
    # Points in the crown, more of them outside; its outline has bays, and it is flatter below.
    d = unit(g.normal(size=(k['points'], 3)))
    a = np.arctan2(d[:, 2], d[:, 0])
    out = 1+.10*np.sin(3*a+g.random()*6)+.08*np.sin(5*a+4*d[:, 1]+g.random()*6)
    p = mid+d*size*(out*g.random(k['points'])**.42)[:, None]*np.where(d[:, 1:2] < 0, (1., .82, 1.), (1., 1., 1.))
    step, low = 118., mid[1]-size[1]*.80
    n = max(3, int(low/step))
    bend = g.uniform(-34, 34, 2)
    nodes = [np.array([bend[0]*math.sin(1.9*i/n), low*i/n, bend[1]*math.sin(2.3*i/n)]) for i in range(n+1)]
    parent = [-1]+list(range(n))
    heading = [np.array([0., 1., 0.])]*(n+1)
    # The leader goes on into the crown for a while.
    for i in range(int(size[1]*(.55 if name != 'tree_c' else 1.25)/step)):
        q = unit(heading[-1]+np.array([g.uniform(-.16, .16), .25, g.uniform(-.16, .16)]))
        nodes.append(nodes[-1]+q*step)
        parent.append(len(nodes)-2)
        heading.append(q)
    left = p
    for _ in range(140):
        if not len(left):
            break
        tree = cKDTree(np.array(nodes))
        dist, who = tree.query(left)
        pull = {}
        for q, i, r in zip(left, who, dist):
            if r < 1100:
                pull.setdefault(i, []).append((q-nodes[i])/r)
        grown = 0
        for i, v in pull.items():
            q = unit(np.sum(v, 0)/len(v)+.35*heading[i]+(0, .12, 0)+g.normal(size=3)*.10)
            at = nodes[i]+q*step
            if tree.query(at)[0] < step*.55:
                continue
            nodes.append(at)
            parent.append(int(i))
            heading.append(q)
            grown += 1
        left = left[cKDTree(np.array(nodes)).query(left)[0] > 165]
        if not grown:
            break
    s = Skeleton()
    s.at, s.parent, s.way = np.array(nodes), np.array(parent), np.array(heading)
    tips = len(nodes)-len(set(parent))
    e = math.log(max(tips, 2))/math.log(k['trunk']/4.6)
    much = np.zeros(len(nodes))
    child = np.bincount(s.parent[1:], minlength=len(nodes))
    much[child == 0] = 1.
    for i in range(len(nodes)-1, 0, -1):
        much[s.parent[i]] += much[i]
    s.r = 4.6*much**(1/e)
    s.mid, s.size = mid, size
    return s


def chains(s, least=0.):
    """Branches from fork to tip, each going on where the thicker child does: (points, radii)."""
    kids = {}
    for i in range(1, len(s.at)):
        kids.setdefault(int(s.parent[i]), []).append(i)
    out, todo = [], [[0]]
    while todo:
        c = todo.pop()
        while True:
            k = sorted(kids.get(c[-1], ()), key=lambda i: -s.r[i])
            k = [i for i in k if s.r[i] >= least]
            if not k:
                break
            for i in k[1:]:
                todo.append([c[-1], i])
            c.append(k[0])
        r = s.r[c].copy()
        if c[0]:
            r[0] = min(r[0], r[1]*1.35)                     # a side branch begins in its parent, not as thick as it
        out.append((s.at[c], r))
    return out


def thin(p, r, tol):
    """Fewer points on a line that stay within tol of it."""
    keep = np.zeros(len(p), bool)
    keep[[0, -1]] = True
    todo = [(0, len(p)-1)]
    while todo:
        a, b = todo.pop()
        if b-a < 2:
            continue
        d = p[b]-p[a]
        t = np.clip((p[a+1:b]-p[a]) @ d/max(d @ d, 1e-9), 0, 1)
        e = np.linalg.norm(p[a+1:b]-p[a]-t[:, None]*d, axis=1)
        i = int(e.argmax())
        if e[i] > tol:
            keep[a+1+i] = True
            todo += [(a, a+1+i), (a+1+i, b)]
    return p[keep], r[keep]


def card(m, base, up, side, long, wide, cell, normal, ao, fold=True, flip=False):
    """One spray, both its faces. up: along its stalk, side: across it (units)."""
    u0, v0, u1, v1 = CELLS[cell]
    e = 3/1024
    u0, v0, u1, v1 = u0+e, v0+e, u1-e, v1-e
    if flip:
        u0, u1 = u1, u0
    o = base-up*long*.015
    if not fold:
        parts = ((o-side*wide/2, o+side*wide/2, u0, u1),)
    else:                                                   # folded along its middle, so it never shows as a line
        back = np.cross(side, up)*wide*(.17 if normal[0] @ np.cross(side, up) > 0 else -.17)
        um = (u0+u1)/2
        parts = ((o-side*wide*.46-back, o, u0, um), (o, o+side*wide*.46-back, um, u1))
    for a, b, ua, ub in parts:
        q = np.array([a, b, b+up*long, a+up*long])
        uv = np.array([(ua, v0), (ub, v0), (ub, v1), (ua, v1)])
        m.poly(q, 'leaves', ao, uv=uv, n=normal)
        m.poly(q[::-1], 'leaves', ao[::-1], uv=uv[::-1], n=normal[::-1])


def frame(g, up, look):
    """A side for a card along up that shows its face to look, more or less."""
    n = look-up*(look @ up)
    n = unit(n+unit(np.cross(up, g.normal(size=3)))*.55)
    return unit(np.cross(up, n))


def bright(s, p):
    """How open a place in the crown is: outside and above more, 0..1."""
    d = (p-s.mid)/s.size
    r = np.linalg.norm(d, axis=-1)
    return np.clip(.24+.62*np.clip(r, 0, 1.05)**1.6+.16*d[..., 1], .16, 1.)


def tree(name):
    k = KINDS[name]

    def make(fine):
        s, m, g = grow(name), Mesh(), np.random.default_rng(k['seed']+50)
        for p, r in chains(s, 0. if fine else 9.5):
            p, r = thin(p, r, 16. if fine else 55.)
            t = r.max()
            m.tube(p, r, 'bark', (9 if t > 60 else 6 if t > 26 else 4 if t > 12 else 3) if fine else (6 if t > 60 else 3), cap=False)
        w = k['trunk']
        m.lathe([(w*1.75, 0), (w*1.25, 70), (w, 190)], 9 if fine else 6, 'bark', cap=False)      # where the roots begin
        thinner = np.flatnonzero((s.r < 15) & (s.at[:, 1] > s.mid[1]-s.size[1]*.86))
        away = lambda p: unit((p-s.mid)/s.size**1.2*s.size[0])
        if fine:
            # Sprays along the twigs, the tips first, then round and round until there are enough.
            tips = np.setdiff1d(np.arange(len(s.at)), s.parent)
            order = np.concatenate([np.intersect1d(tips, thinner), g.permutation(thinner), g.permutation(thinner)])
            for i in np.resize(order, k['count']):
                j = s.parent[i]
                t = 1. if i in tips and g.random() < .5 else g.random()
                base = s.at[j]+(s.at[i]-s.at[j])*t
                o = away(base)
                up = unit(s.way[i]*.75+o*.45+g.normal(size=3)*.42+(0, -.10, 0))
                side = frame(g, up, o*.5+np.array([0., .9, 0.]))
                long = k['long']*g.uniform(.78, 1.15)
                n = np.cross(side, up)
                n = n if n @ (o+(0, .6, 0)) > 0 else -n
                end = np.array([base, base, base+up*long, base+up*long])
                nn = unit(away(end)*.8+n*.45+(0, .22, 0))
                card(m, base, up, side, long, long, k['spray'], nn, bright(s, end), flip=g.random() < .5)
            return m
        # From afar: whole boughs, evenly over the crown, each on the branch it stands for.
        p = s.at[thinner]
        got = [int(np.linalg.norm(p-s.mid, axis=1).argmax())]
        d = np.linalg.norm((p-p[got[0]])/s.size, axis=1)
        while len(got) < min(128, len(p)):
            got.append(int(d.argmax()))
            d = np.minimum(d, np.linalg.norm((p-p[got[-1]])/s.size, axis=1))
        for i in got:
            j = thinner[i]
            tip = s.at[j]
            for _ in range(4):
                j = max(s.parent[j], 0)
            base = s.at[j]
            up = unit(tip-base+away(tip)*110+g.normal(size=3)*60)
            side = frame(g, up, away(tip)+(0, .3, 0))
            long = max(k['bough']*g.uniform(.85, 1.1), np.linalg.norm(tip-base)+k['long']*.8)
            end = np.array([base, base, base+up*long, base+up*long])
            card(m, base, up, side, long, k['bough'], 'bough', unit(away(end)+(0, .22, 0)), bright(s, end), fold=False, flip=g.random() < .5)
        return m
    make.near = NEAR
    return make


# ------------------------------------------------------------------------------------------------- the picture
N, FINE = 1024, 2               # drawn twice as large


class Sheet:
    """One cell while it is drawn, from the back to the front. Colours 0..1."""
    def __init__(self, n):
        self.n = n
        self.rgb, self.a = np.zeros((n, n, 3), np.float32), np.zeros((n, n), np.float32)
        self.fall, self.turn, self.twig = (np.zeros((n, n), np.float32) for _ in range(3))

    def leaf(self, im, x, y, light, fall, turn):
        """im: a leaf turned and sized, an RGBA picture; x, y: its middle."""
        q = np.asarray(im, np.float32)/255
        h, w = q.shape[:2]
        x0, y0 = int(round(x-w/2)), int(round(y-h/2))
        a, b, c, d = max(0, -y0), max(0, -x0), min(h, self.n-y0), min(w, self.n-x0)
        if c <= a or d <= b:
            return
        q = q[a:c, b:d]
        v = np.s_[y0+a:y0+c, x0+b:x0+d]
        k = q[..., 3]
        # What lies below is darker close to the edge of what lies on it.
        self.rgb[v] *= (1-.22*k)[..., None]
        self.rgb[v] = self.rgb[v]*(1-k[..., None])+q[..., :3]*light*k[..., None]
        self.a[v] = np.maximum(self.a[v], k)
        on = k > .5
        for f, z in ((self.fall, fall), (self.turn, turn)):
            f[v] = np.where(on, z, f[v])

    def line(self, p, q, r0, r1):
        """A piece of twig, thinner towards q. All twigs lie behind the leaves."""
        p, q = np.asarray(p, float), np.asarray(q, float)
        lo, hi = np.floor(np.minimum(p, q)-r0-2).astype(int), np.ceil(np.maximum(p, q)+r0+2).astype(int)
        lo, hi = np.clip(lo, 0, self.n), np.clip(hi, 0, self.n)
        if (hi <= lo).any():
            return
        x, y = np.meshgrid(np.arange(lo[0], hi[0])+.5, np.arange(lo[1], hi[1])+.5)
        d = q-p
        t = np.clip(((x-p[0])*d[0]+(y-p[1])*d[1])/max(d @ d, 1e-6), 0, 1)
        e = np.hypot(x-p[0]-t*d[0], y-p[1]-t*d[1])
        k = np.clip(r0+(r1-r0)*t-e+.5, 0, 1)
        v = np.s_[lo[1]:hi[1], lo[0]:hi[0]]
        self.twig[v] = np.maximum(self.twig[v], k)


def spray(single, r, long, count, forks, bough=False):
    """long: a leaf's length in cells, count: leaves, forks: side twigs."""
    from PIL import Image
    n = N//2*FINE
    s = Sheet(n)
    lines, sites = [], []

    def branch(p, a, length, thick, depth):
        """A twig from p, its heading a (0 is up), in cells."""
        k = max(3, int(length/.09))
        q = np.array(p, float)
        for i in range(k):
            a += r.uniform(-.20, .20)
            e = q+np.array([math.sin(a), -math.cos(a)])*length/k
            t = (i+1)/k
            lines.append((q*n, e*n, thick*(1-.6*(t-1/k)), thick*(1-.6*t)))
            if depth or i > 0:
                for side in (-1, 1):
                    sites.append((e, a, side, t, depth))
            if depth < (3 if bough else 2) and i and r.random() < forks:
                branch(e, a+r.choice((-1, 1))*r.uniform(.55, 1.05), length*r.uniform(.34, .58)*(1.15-.5*t), thick*.6, depth+1)
            q = e
        sites.append((q, a, 0, 1., depth))
    branch((.5, .985), r.uniform(-.05, .05), .80, 5.2 if not bough else 3.8, 0)
    if bough:
        sides = [((-1)**i*r.uniform(.75, 1.1), .93-.055*i) for i in range(12)]
    else:
        sides = ((-.95, .86), (.95, .80), (-.80, .66), (.85, .58), (-.7, .46), (.7, .40))
    stem = lines[:max(3, int(.80/.09))]
    for a, y in sides:
        p, q = min(((p, q) for p, q, _, _ in stem), key=lambda l: abs((l[0][1]+l[1][1])/2-y*n))
        branch((p+q)/2/n, a+r.uniform(-.12, .12), r.uniform(.34, .44)*(1.02 if y > .5 else .8), 3.6 if not bough else 2.4, 1)
    for l in lines:
        s.line(*l)
    # Three layers: the ones behind hide in the shade of the ones before.
    for layer, light in ((0, .46), (1, .70), (2, 1.)):
        for _ in range(int(count*(.40, .34, .26)[layer])):
            p, a, side, t, depth = r.choice(sites)
            q = r.choice(single)
            size = long*r.uniform(.70, 1.12)*(1-.22*t*(depth > 0))*n
            turn = a+side*r.uniform(.45, 1.25)+r.gauss(0, .22)
            # Foreshortened: hardly a leaf is seen flat.
            w, h = max(3, int(size*q.width/q.height*r.uniform(.55, 1.))), max(3, int(size*r.uniform(.74, 1.)))
            im = q.resize((w, h), Image.LANCZOS)
            c = np.array([math.sin(turn), -math.cos(turn)])*h*.55
            im = im.rotate(-math.degrees(turn), Image.BICUBIC, expand=True)
            x, y = p[0]*n+c[0]+r.gauss(0, 3), p[1]*n+c[1]+r.gauss(0, 3)
            m = max(im.size)*.42+6
            if not (m < x < n-m and m < y < n-m):
                continue
            tone = light*r.uniform(.82, 1.12)
            s.leaf(im, x, y, np.array([tone*r.uniform(.90, 1.10), tone, tone*r.uniform(.82, 1.08)], np.float32), r.random(), r.random())
    return s


def halve(a):
    n = a.shape[0]//FINE
    return a.reshape(n, FINE, n, FINE, *a.shape[2:]).mean((1, 3))


def picture(oval, lobed, r):
    """-> colour with the cut-out of the leaves; when each falls, when it turns, and the twigs. oval, lobed: single leaves, RGBA."""
    from scipy.ndimage import distance_transform_edt
    cells = dict(oval=spray(oval, r, .146, 190, .55), lobed=spray(lobed, r, .185, 84, .45), bough=spray(oval, r, .066, 2300, .62, True), small=spray(oval, r, .104, 330, .60))
    colour, shape = np.zeros((N, N, 4), np.float32), np.zeros((N, N, 4), np.float32)
    grade = dict(oval=(.60, .66, .48), lobed=(.70, .80, .60), bough=(.60, .66, .48), small=(.54, .62, .44))
    for name, s in cells.items():
        u0, v0, _, v1 = CELLS[name]
        x, y, h = int(u0*N), int((1-v1)*N), N//2
        a = halve(s.a)
        full = halve(s.rgb*s.a[..., None])/np.maximum(a, 1e-3)[..., None]
        full = full*np.array(grade[name], np.float32)
        # Beyond the edge the nearest leaf's colour and numbers go on, so no smaller copy of the picture turns grey there.
        q = s.a > .5
        near = distance_transform_edt(~q, return_distances=False, return_indices=True)[:, ::FINE, ::FINE]
        c = np.stack([f[tuple(near)] for f in (s.fall, s.turn)]+[halve(s.twig), np.ones((h, h), np.float32)], -1)
        solid = a > .35
        near = distance_transform_edt(~solid, return_distances=False, return_indices=True)
        full = full[tuple(near)]
        colour[y:y+h, x:x+h, :3], colour[y:y+h, x:x+h, 3] = full, a
        shape[y:y+h, x:x+h] = c
        print(f'  {name}: {100*(a > .5).mean():.0f} % leaf', flush=True)
    return colour, shape


def cover(a, share):
    """a, so that as much of it is over a half as share says."""
    if share <= 0 or a.max() <= 0:
        return a
    t = np.quantile(a, 1-min(share, 1))
    return np.clip(a*.5/max(t, 1e-3), 0, 1)


def levels(colour, shape):
    """The picture and its smaller copies, down to one pixel: [(colour, shape)]."""
    out, g = [(colour, shape)], np.random.default_rng(2)
    share = {}
    for n, (u0, v0, _, v1) in CELLS.items():
        q = np.s_[int((1-v1)*N):int((1-v0)*N), int(u0*N):int((u0+.5)*N)]
        share[n] = (colour[q][..., 3] > .5).mean(), (shape[q][..., 2] > .5).mean()
    lin, a, twig, ids = colour[..., :3]**2.2, colour[..., 3], shape[..., 2], shape
    half = lambda f: f.reshape(f.shape[0]//2, 2, f.shape[1]//2, 2, *f.shape[2:]).mean((1, 3))
    while len(a) > 1:
        w = a+.02
        lin = half(lin*w[..., None])/half(w)[..., None]
        a, twig = half(a), half(twig)
        k = len(a)
        # One of the four, not their mean: a mean of leaves would fall all on one day.
        i, j = g.integers(0, 2, (2, k, k))
        y, x = np.mgrid[:k, :k]
        ids = ids[2*y+i, 2*x+j]
        c, s = np.dstack([lin**(1/2.2), a]).astype(np.float32), ids.copy()
        s[..., 2] = twig
        if k < 4:
            c[..., 3] = .6
        else:
            for n, (u0, v0, _, v1) in CELLS.items():
                q = np.s_[int((1-v1)*k):int((1-v0)*k), int(u0*k):int((u0+.5)*k)]
                c[q][..., 3] = cover(c[q][..., 3], share[n][0])
                s[q][..., 2] = cover(s[q][..., 2], share[n][1])
        out.append((c, s))
    return out


if __name__ == '__main__':
    import sys
    import time
    from pathlib import Path

    from PIL import Image

    import textures
    if len(sys.argv) > 2:
        f = Path(sys.argv[1])
        c, s = picture(textures.leaves(f, 'leafset', 3, 3), textures.leaves(f, 'leafset2', 2, 3), Random('leaves'))
        Image.fromarray((np.clip(c, 0, 1)*255+.5).astype(np.uint8), 'RGBA').save(sys.argv[2])
        Image.fromarray((np.clip(s, 0, 1)*255+.5).astype(np.uint8), 'RGBA').save(sys.argv[2].replace('.png', '_n.png'))
        sys.exit()
    for n in KINDS:
        t = time.time()
        s = grow(n)
        a, b = (tree(n)(q) for q in (True, False))
        tri = [sum(len(f[0])-2 for f in q.f) for q in (a, b)]
        leaf = [sum(len(f[0])-2 for f in q.f if f[2] == 35 or len(f[0]) == 4 and f[4].any()) for q in (a, b)]
        p = a.arrays()[0]
        print(f'{n}: {len(s.at)} nodes, {len(chains(s))} branches, trunk {s.r[0]:.0f}; {tri[0]} and {tri[1]} triangles ({leaf}), {p.min(0).round()} to {p.max(0).round()}, {time.time()-t:.1f} s')
