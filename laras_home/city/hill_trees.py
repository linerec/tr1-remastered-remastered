"""The twelve trees of the hill, grown rather than built: a crown is a cloud of places with light in it, and the wood grows towards them until each is
reached (space colonisation, Runions, Lane and Prusinkiewicz 2007). Thickness follows from what a limb carries (da Vinci's rule).

grow(kind, variant) -> rows of nine floats, three to a triangle: place (one unit = the height of the tree), normal, picture, and 0 for bark or
1 + light for leaves (how much sky a bough sees within its crown)."""
import numpy as np
from numba import njit

OAK, PINE, BUSH = range(3)
UP = np.array([0., 1., 0.])


def unit(a):
    a = np.asarray(a, float)
    return a/np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-9)


# foot of the crown, its half width, where it is widest (0 low .. 1 high), how it closes above, lobes, trunk's half width, leaders
FORMS = {
    (OAK, 0): dict(base=.17, wide=.43, belly=.42, close=.55, lobes=.17, thick=.0215, fork=.27, places=620, name='oak in the open'),
    (OAK, 1): dict(base=.25, wide=.36, belly=.50, close=.55, lobes=.22, thick=.0195, fork=.36, places=560, name='oak'),
    (OAK, 2): dict(base=.26, wide=.27, belly=.40, close=.80, lobes=.15, thick=.0135, fork=.70, places=470, name='birch and ash'),
    (OAK, 3): dict(base=.36, wide=.31, belly=.55, close=.55, lobes=.24, thick=.0180, fork=.46, places=500, name='oak of the wood'),
    (PINE, 0): dict(base=.50, wide=.24, belly=.52, close=.55, lobes=.34, thick=.0165, fork=.80, places=360, name='old Scots pine'),
    (PINE, 1): dict(base=.36, wide=.22, belly=.42, close=.70, lobes=.28, thick=.0155, fork=.88, places=380, name='Scots pine'),
    (PINE, 2): dict(base=.12, wide=.19, name='larch and spruce', thick=.0135),
    (PINE, 3): dict(base=.18, wide=.155, name='spruce', thick=.0130),
    (BUSH, 0): dict(base=.10, wide=.47, belly=.45, close=.60, lobes=.18, thick=.020, fork=.18, places=430, name='hawthorn'),
    (BUSH, 1): dict(base=.05, wide=.46, belly=.58, close=.60, lobes=.22, thick=.0095, fork=0., places=430, name='hazel'),
    (BUSH, 2): dict(base=.06, wide=.42, belly=.42, close=.55, lobes=.25, thick=.019, fork=.12, places=430, name='thorn in the wind', lean=.22),
    (BUSH, 3): dict(base=.03, wide=.48, belly=.46, close=.62, lobes=.20, thick=.0085, fork=0., places=430, name='holly and bramble'),
}


def lumps(rng, n=14):
    """A crown is made of boughs' ends: soft bulges on a ball."""
    d, s = unit(rng.normal(size=(n, 3))), rng.uniform(.45, 1., n)
    return lambda q: (np.exp((unit(q)@d.T-1)*7.)*s).sum(-1)-.42


def cloud(f, rng):
    """Places with light: the outer part of the crown, thinner below."""
    top, base, out = 1., f['base'], []
    lump = lumps(rng)
    mid = base+(top-base)*f['belly']
    while sum(map(len, out)) < f['places']:
        q = rng.uniform(-1, 1, (4000, 3))
        y = q[:, 1]
        r = np.hypot(q[:, 0], q[:, 2])
        up = y > 0
        p = np.where(up, 2.1, 1.7)
        ball = (r**p+np.abs(y)**np.where(up, 2/f['close']**.6, 2.0))**(1/p)
        far = ball/(1+f['lobes']*lump(q))
        on = (far < 1) & (rng.random(len(q)) < np.clip((far-.30)/.42, 0, 1)**1.4) & (rng.random(len(q)) < np.where(up, 1., .72))
        q = q[on]
        out.append(np.column_stack((q[:, 0]*f['wide'], mid+q[:, 1]*np.where(q[:, 1] > 0, top-.03-mid, mid-base), q[:, 2]*f['wide'])))
    c = np.concatenate(out)[:f['places']]
    c[:, 0] += f.get('lean', 0)*np.maximum(0, c[:, 1]-.15)
    return c


@njit(cache=True)
def colonise(want, node, parent, count, step, reach, kill, pull):
    """Every place calls the nearest wood; the wood goes one step where it is called from."""
    alive = np.ones(len(want), np.bool_)
    near = np.zeros(len(want), np.int64)
    seen = 0
    best = np.full(len(want), 1e9)
    for turn in range(400):
        for a in range(len(want)):
            if not alive[a]:
                continue
            for i in range(seen, count):
                d = (want[a, 0]-node[i, 0])**2+(want[a, 1]-node[i, 1])**2+(want[a, 2]-node[i, 2])**2
                if d < best[a]:
                    best[a], near[a] = d, i
            if best[a] < kill*kill:
                alive[a] = False
        seen = count
        pullx = np.zeros((count, 3))
        called = np.zeros(count, np.int64)
        for a in range(len(want)):
            if alive[a] and best[a] < reach*reach:
                i = near[a]
                l = np.sqrt(best[a])
                for k in range(3):
                    pullx[i, k] += (want[a, k]-node[i, k])/l
                called[i] += 1
        new = 0
        for i in range(seen):
            if not called[i]:
                continue
            d = pullx[i]/called[i]
            j = parent[i]
            if j >= 0:
                old = node[i]-node[j]
                l = np.sqrt((old**2).sum())
                d = d+pull*old/max(l, 1e-9)
            l = np.sqrt((d**2).sum())
            if l < 1e-6 or count >= len(node):
                continue
            q = node[i]+d/l*step
            twin = False
            for m in range(seen, count):
                if parent[m] == i and ((node[m]-q)**2).sum() < (step*.2)**2:
                    twin = True
            for m in range(seen):
                if parent[m] == i and ((node[m]-q)**2).sum() < (step*.35)**2:
                    twin = True
            if twin:
                for a in range(len(want)):                    # called twice to the same place: whoever calls gives up
                    if alive[a] and near[a] == i and best[a] < reach*reach:
                        alive[a] = False
                continue
            node[count] = q
            parent[count] = i
            count += 1
            new += 1
        if not new:
            break
    return count


def skeleton(f, rng):
    want = cloud(f, rng)
    step, size = .024, 4200
    node, parent = np.zeros((size, 3)), np.full(size, -1)
    n = 0
    stems = 1 if f['fork'] > 0 else 5
    lean = unit([rng.normal(), 0, rng.normal()])*(.035 if stems == 1 else 0)
    for s in range(stems):
        top = f['fork'] if stems == 1 else .16
        turn = s*2*np.pi/stems+rng.uniform(-.3, .3)
        way = np.array([np.cos(turn), 0, np.sin(turn)])*(.55 if stems > 1 else 0)
        last = -1
        for y in np.arange(-.05, top, step):
            p = UP*y+(way+lean)*max(0, y+.05)+np.array([np.sin(y*17+s), 0, np.cos(y*13+s)])*.004*(y > 0)
            p[0] += f.get('lean', 0)*max(0, y)*.6
            node[n], parent[n] = p, last
            last, n = n, n+1
    n = colonise(want, node, parent, n, step, .30, .040, .55)
    return node[:n], parent[:n]


def spire(f, rng):
    """A spruce: one mast, its boughs in whorls, long and hanging below, short and lifted above."""
    node, parent = [], []
    def add(p, q):
        node.append(np.asarray(p, float)); parent.append(q); return len(node)-1
    last, mast = -1, {}
    for y in np.arange(-.05, .985, .025):
        last = add([.004*np.sin(y*9), y, .004*np.cos(y*7)], last); mast[len(mast)] = last
    ends = []
    y = f['base']
    while y < .955:
        t = (y-f['base'])/(1-f['base'])
        many = rng.integers(4, 7) if t < .8 else 4
        first = rng.uniform(0, 6.28)
        for k in range(many):
            a = first+k*2*np.pi/many+rng.normal(0, .13)
            long = f['wide']*(1-t)**.86*rng.uniform(.72, 1.13)+.022
            i = mast[int(np.clip(round((y+.05)/.025+rng.normal(0, .3)), 0, len(mast)-1))]
            p = node[i].copy()
            steps = max(2, int(long/.024))
            tilt = .34*t-.20+rng.normal(0, .05)
            for s in range(steps):
                u = (s+1)/steps
                p = p+np.array([np.cos(a), tilt-.30*u*(1-t)+.34*u*u, np.sin(a)])*long/steps
                i = add(p, i)
                if u > .28:
                    for side in (-1, 1):
                        ends.append((i, a+side*rng.uniform(.75, 1.05), .5*long*(1.05-u)+.022))
            ends.append((i, a, .034))
        y += .036+.012*(1-t)
    return np.array(node), np.array(parent), ends


def widths(node, parent, f):
    load = np.zeros(len(node))
    child = np.zeros(len(node), int)
    for i in range(len(node)-1, -1, -1):
        load[i] = max(load[i], 1.)
        if parent[i] >= 0:
            load[parent[i]] += load[i]
            child[parent[i]] += 1
    # A limb is as thick as its twigs together, near the ground a little more.
    foot = load[(parent < 0)].max()
    w = f['thick']*(load/foot)**.46
    w *= 1+.55*np.exp(-np.maximum(node[:, 1]+.012, 0)/.022)
    return w, child, load/foot


def grow(kind, variant, seed=199705):
    rng = np.random.default_rng(seed+kind*10+variant)
    f = FORMS[kind, variant]
    needles = kind == PINE and variant >= 2
    if needles:
        node, parent, ends = spire(f, rng)
    else:
        node, parent = skeleton(f, rng)
    w, child, load = widths(node, parent, f)
    rows = []

    # ---- wood: each limb from its fork to its tip, in strides that grow with nothing but its thinness
    kids = [[] for _ in node]
    for i, p in enumerate(parent):
        if p >= 0:
            kids[p].append(i)
    def tube(path):
        thin = np.flatnonzero(w[path] > (.0014 if kind != BUSH else .0030))
        path = path[:max(2, (thin[-1] if len(thin) else 0)+1)]
        p, r = node[path], w[path]
        keep = [0]
        for i in range(1, len(path)):
            if i == len(path)-1 or np.linalg.norm(p[i]-p[keep[-1]]) > (.045 if r[i] > .009 else .080):
                keep.append(i)
        p, r = p[keep], r[keep].copy()
        if len(p) < 2:
            return
        n = 10 if r[0] > .010 else 5 if r[0] > .0050 else 3
        d = unit(np.gradient(p, axis=0))
        side = unit(np.cross(d[0], [.31, .11, .94]))
        phi = np.arange(n+1)*2*np.pi/n
        rings, normals = [], []
        for k in range(len(p)):
            side = unit(side-d[k]*(side@d[k]))
            m = np.outer(np.cos(phi), side)+np.outer(np.sin(phi), np.cross(d[k], side))
            wave = 1+.10*np.sin(phi*3+k)*(r[k] > .010)
            rings.append(p[k]+m*(r[k]*wave)[:, None]); normals.append(m)
        run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
        turns = max(1, round(2*np.pi*r[0]/.055))*.055
        for k in range(len(p)-1):
            for i in range(n):
                q = ((k, i), (k, i+1), (k+1, i+1), (k, i), (k+1, i+1), (k+1, i))
                for a, b in q:
                    rows.append((*rings[a][b], *normals[a][b], b/n*turns, run[a], 0.))
    for i, p in enumerate(parent):
        if p < 0 or (len(kids[p]) > 1 and max(kids[p], key=lambda q: load[q]) != i):
            path = [i] if p < 0 else [p, i]
            while kids[path[-1]]:
                path.append(max(kids[path[-1]], key=lambda q: load[q]))
            if w[path[min(1, len(path)-1)]] > (.0027 if kind != BUSH else .0040) or p < 0:
                q = np.array(path)
                if p >= 0:                                      # it leaves its limb as thin as it goes on
                    old = w[p]; w[p] = w[i]*1.15; tube(q); w[p] = old
                else:
                    tube(q)

    # ---- leaves: whole boughs on cards, their foot on the twig, their face to the light
    crown = node[node[:, 1] > f['base']]
    heart = crown.mean(0)*[1, .92, 1]
    spread = np.maximum(np.abs(crown-heart).max(0), .05)
    cards = []
    if needles:
        for i, a, long in ends:
            way = np.array([np.cos(a), -.16, np.sin(a)])
            cards.append((node[i], way, max(.040, long*1.25), .84))
    else:
        leafy = (load < (.030 if kind != BUSH else .05)) & (node[:, 1] > f['base']*.55)
        for i in np.flatnonzero(leafy):
            tip = child[i] == 0
            if not tip and rng.random() > (.94 if kind != PINE else .8):
                continue
            old = unit(node[i]-node[parent[i]])
            out = unit((node[i]-heart)/spread)
            for again in range(2 if tip else 1):
                way = unit(old*.75+out*.65+rng.normal(0, .46, 3)+UP*.10)
                cards.append((node[i]-way*.018, way, rng.uniform(.058, .092)*(1.35 if kind == BUSH else .92 if kind == PINE else 1.), 1.))
    ring = np.array([[0, 0], [1, 0], [1, 1], [0, 1]], float)
    places = np.array([c[0]+c[1]*c[2]*.5 for c in cards])
    for (foot, way, size, slim), at in zip(cards, places):
        # Light within the crown: how much leaf stands between it and the sky.
        d = places-at
        over = np.exp(-((d[:, 0]**2+d[:, 2]**2)/.0065))*np.clip(d[:, 1]/.05, 0, 1)
        light = np.exp(-(.034 if not needles else .012)*over.sum())
        out = unit((at-heart)/spread)
        # The card's face looks outwards and up, turned about its twig by some chance.
        face = out*.8+UP*(.62 if not needles else 1.5)+rng.normal(0, .55 if not needles else .22, 3)
        right = unit(np.cross(way, face))
        nor = unit(np.cross(right, way))
        half = size*.5*slim
        pts = [foot-right*half, foot+right*half, foot+right*half+way*size, foot-right*half+way*size]
        uv = [(0, 0), (1, 0), (1, 1), (0, 1)]
        # Lit like the round of the crown it belongs to, a little like itself.
        ns = [unit(.80*unit((p-heart)/spread)+.20*nor*np.sign(nor@out+.35)+.20*UP+.16*right*(u-.5)*2) for p, (u, _) in zip(pts, uv)]
        for a in (0, 1, 2, 0, 2, 3):
            rows.append((*pts[a], *ns[a], *uv[a], 1.+float(np.clip(light, .12, 1.))))
    a = np.asarray(rows, '<f4')
    return a


if __name__ == '__main__':
    import time
    for k in FORMS:
        t = time.time()
        a = grow(*k)
        leaf = a[:, 8] > .5
        print(k, FORMS[k]['name'], 'triangles', len(a)//3, 'wood', (~leaf).sum()//3, 'cards', leaf.sum()//6, 'top', a[:, 1].max().round(2), 'wide', np.abs(a[:, [0, 2]]).max().round(2),
              'light', np.percentile(a[leaf, 8]-1, [5, 50, 95]).round(2), round(time.time()-t, 1), 's')
