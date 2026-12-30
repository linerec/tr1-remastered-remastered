"""Beacon Hill in metres. Array axes east then north, at half-block spacing.

natural() is the survey with its rock and its sea cliffs. heights() lays the works of people into it: the road on its bench, the car park, the terrace,
the becks, the paths. trails() are the paths with their heights and the places where they are stepped.
"""
from functools import lru_cache

import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree

import beacon_line as L

B = L.B
H = B/2
X, Z = L.metres(np.arange(1025)[:, None]*.5, 511+np.arange(1027)[None, :]*.5)
ORIGIN = X[0, 0], Z[0, 0]
SEA = -5.9
TARN, WATER = (-196., 442., 27., 17.), 64.0                 # middle, half axes; its level
CRAG = (182., 246.)                                         # the bare columns: from x to x
SHAFT = 42.                                                 # how high they stand
smooth = L.smooth


def sample(grid, x, z, order=1):
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
    arr = nd.map_coordinates(grid, [(x.ravel()-ORIGIN[0])/H, (z.ravel()-ORIGIN[1])/H], order=order, mode='nearest')
    return arr.reshape(x.shape)


def lerp(a, b, t):
    return a+(b-a)*smooth(t)


def noise(rng, shape, w):
    a = nd.gaussian_filter(rng.standard_normal(shape), w/H)
    return a/a.std()


# ---- the land by itself ----------------------------------------------------

def survey(x, z, order=1):
    """The survey's own two-metre field, also outside the hill's square."""
    s = L.SURVEY
    field = s['h'].astype(float)*.01
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
    return nd.map_coordinates(field, [(x.ravel()-s['corner'][0])/2, (z.ravel()-s['corner'][1])/2], order=order, mode='nearest').reshape(x.shape)


def shore(z):
    """East edge of the land. North of the hill the coast bends out to the old headland."""
    c = L.SURVEY['coast'].astype(float)
    z = np.asarray(z, float)
    line = np.interp(z, L.SURVEY['corner'][1]+2*np.arange(len(c)), c)
    t = np.maximum(z-545, 0)
    return line+t*t/(t+140)*1.25+(9*np.sin(z/37)+5*np.sin(z/15.3+1))*smooth(t/90)


def rock(h, seed=8):
    """Bare rock where soil can not lie: ribs, ledges and gullies."""
    rng = np.random.default_rng(seed)
    n = lambda w: noise(rng, h.shape, w)
    gx, gz = np.gradient(nd.gaussian_filter(h, 3.5/H), H)
    bare = smooth((np.hypot(gx, gz)-.92+.16*n(7)+.10*n(2.5))/.22)
    d = .5*n(1.6)+1.0*n(3.4)+1.7*n(8)-1.7*np.maximum(0, .55-abs(n(5)))-1.3*np.maximum(0, .4-abs(n(2.4)))
    step = 4.6
    q = h+bare*d
    t = (q+2.6*n(16)+1.5*n(6)+.07*step*n(30))/step
    s = np.floor(t)
    return q+bare*(.30+.16*np.clip(n(11), -1, 1))*step*(s+smooth((t-s-.5)/.34+.5)-t), bare


def sea(h, seed=6):
    """Cliffs: broken faces of sixty degrees with ledges and gullies, boulders at the foot, then water."""
    rng = np.random.default_rng(seed)
    f = lambda w: (lambda a: a/a.std())(nd.gaussian_filter1d(rng.standard_normal(h.shape[1]), w/H))
    n = noise(rng, h.shape, 2.4)
    e = X-(shore(Z[0])+3.5*f(9)*smooth((Z[0]+560)/60)+2.*f(3.4))[None]
    # Beds of rock that dip a little to the south, thick and thin, each with its own ledge; gullies cut through them all, blocks lie under each gully.
    gully = np.maximum(0, .42-abs(f(12)))/.42*smooth((Z[0]+540)/60)
    e = e+(5.5*gully-1.6)[None]
    face = -3.-e*(2.35+.35*f(7)[None])-.012*np.minimum(e, 0)*0
    dip = .045*Z+3.*f(45)[None]+1.1*n+.9*noise(rng, h.shape, 5)
    for step, much in ((9.4, .46), (3.7, .40)):
        t = (face+dip)/step
        s = np.floor(t)
        face = face+much*step*(s+smooth((t-s-.5)/.30+.5)-t)
    heap = 3.5+7*gully[None]+1.6*n-.72*np.maximum(e+9, 0)
    face = np.maximum(face, heap)
    shelf = -4.4-.17*np.maximum(e, 0)+1.5*np.maximum(n-.8, 0)*(e < 15)
    return np.where(e > 0, np.maximum(np.minimum(shelf, h), -11.), np.minimum(h, np.maximum(face, -3.2)))


def cliff(x):
    """z of the crag's face. It follows the sill's own bend, with bays between three noses."""
    return (np.interp(x, [140, 150, 160, 170, 180, 190, 200, 210, 220, 230, 240, 252], [-7, -9, -14, -18, -23, -27, -30, -30, -28, -25, -19, -14])
            +1.5*np.sin(x/5.2)+.8*np.sin(x/2.3+1))


@lru_cache(None)
def _edge():
    x = np.arange(130., 270., 1.)
    y = survey(x, cliff(x)+7, 3)
    return x, nd.gaussian_filter1d(y, 3.)+1.2


def shaft(x):
    """How high the bare columns stand: they come out of the hill at both ends."""
    return 3+(SHAFT-3)*smooth((x-CRAG[0])/27)*smooth((CRAG[1]-x)/30)


def crag_top(x):
    return np.interp(x, *_edge())


@lru_cache(None)
def natural():
    h, bare = rock(survey(*np.broadcast_arrays(X, Z), 3))
    # The old quarry of the town: columns stand free along the sill, their waste lies below them.
    l, r = CRAG
    ease = smooth((X-l+16)/16)*smooth((r+16-X)/16)
    face, top = cliff(X), crag_top(X)
    heap = 7*np.exp(-((X-196)/9)**2)+8*np.exp(-((X-223)/11)**2)+2.5
    floor = top-shaft(X)+heap*(shaft(X)/SHAFT)*smooth((Z-face+34)/32)-.55*np.maximum(0, face-3-Z)
    brow = face+2.6                                         # the heads of the columns lie bare that far
    low = np.where(Z < brow, np.minimum(h, floor), h)
    near = smooth((Z-face+34)/16)                           # below: the floor, then the hill's own slope again
    h = h+(np.where(Z < brow, low, np.minimum(h, top-.30+.5*np.maximum(Z-face-8, 0)))-h)*ease*np.where(Z < brow, near, smooth((face+30-Z)/12))
    return sea(h), bare


# ---- road ------------------------------------------------------------------

@lru_cache(None)
def track():
    q = np.arange(0, L.LENGTH+.1, .25)
    return q, cKDTree(np.stack(L.road(q)[:2], 1))


def nearest(x, z):
    """Chainage of the nearest place of the road and the distance to its middle."""
    q, tree = track()
    x, z = np.broadcast_arrays(x, z)
    d, i = tree.query(np.stack((x, z), -1))
    a, b, y, dx, dz = L.road(q[i])[:5]
    t = np.clip(q[i]+(x-a)*dx+(z-b)*dz, 0, L.LENGTH)
    px, pz = L.road(t)[:2]
    return t, np.hypot(x-px, z-pz)


def edges(q):
    """Distance from the middle to the left and to the right edge of the tar."""
    w = L.road(q)[5]*.5
    l, r = L.bays(q)
    return w+l, w+r


def bench(h):
    """Every length of road asks for its own cutting above and bank below. Where two lengths lie close they share the slope.
    -> ground, metres beyond the tar (negative on it)."""
    q = np.arange(L.START-8, L.LENGTH+.1, 1.)
    x, z, y, dx, dz, w, k = L.road(q)
    line = np.stack((x, z), 1)
    left, right = edges(q)
    lo, hi, near = np.full(h.shape, -99.), np.full(h.shape, 999.), np.full(h.shape, 99.)
    deck = np.zeros(h.shape)
    xx, zz = np.broadcast_arrays(X, Z)
    for a in range(0, len(q), 45):
        s = slice(max(0, a-2), min(len(q), a+48))
        c0 = np.maximum(np.floor((line[s].min(0)-ORIGIN-58)/H).astype(int), 0)
        c1 = np.minimum(np.ceil((line[s].max(0)-ORIGIN+58)/H).astype(int), h.shape)
        box = tuple(slice(*c) for c in zip(c0, c1))
        d, i = cKDTree(line[s]).query(np.stack((xx[box], zz[box]), -1))
        ex, ez = xx[box]-x[s][i], zz[box]-z[s][i]
        side = ez*dx[s][i]-ex*dz[s][i]
        along = ex*dx[s][i]+ez*dz[s][i]
        half = np.where(side > 0, left[s][i], right[s][i])
        m = np.hypot(side, np.where(abs(along) > .6, along, 0))-half
        floor = y[s][i]+along*np.gradient(y)[s][i]+k[s][i]*np.clip(side, -half, half)
        e = np.maximum(m-1.2, 0)
        lo[box] = np.maximum(lo[box], floor-.72*e-.022*e*e)
        hi[box] = np.minimum(hi[box], floor+.95*e+.022*e*e)
        better = m < near[box]
        near[box] = np.where(better, m, near[box])
        deck[box] = np.where(better, floor, deck[box])
    new = np.where(lo > hi, .5*(lo+hi), np.clip(h, lo, hi))
    new = np.where(near < 1.2, deck-.06-.10*smooth(near/1.2), new)
    return new, near


def rounded(x, z, x0, z0, x1, z1, r):
    """Distance outside a rounded rectangle."""
    a, b = abs(x-(x0+x1)/2)-(x1-x0)/2+r, abs(z-(z0+z1)/2)-(z1-z0)/2+r
    return np.hypot(np.maximum(a, 0), np.maximum(b, 0))+np.minimum(np.maximum(a, b), 0)-r


def terrace(x, z):
    return rounded(x, z, *L.TERRACE, L.CORNER)


def park(x, z):
    """Distance outside the car park."""
    a, b, u, v = L.PARK
    s, t = (x-a)*u+(z-b)*v, (z-b)*u-(x-a)*v
    return rounded(s, t, -L.PARK_HALF[0], -L.PARK_HALF[1], *L.PARK_HALF, 2.5)


def tarn(x, z):
    a, b, u, v = TARN
    ang = np.arctan2((z-b)/v, (x-a)/u)
    return np.hypot((x-a)/u, (z-b)/v)/(1+.10*np.sin(3*ang+.6)+.06*np.sin(5*ang+2))


# ---- becks -----------------------------------------------------------------

def _outlet():
    """The tarn runs over a sill on its lowest side and down the back of the hill."""
    s = L.SURVEY
    h = nd.gaussian_filter(s['h'].astype(float)*.01, .8)
    c = s['corner']
    a = np.linspace(0, 2*np.pi, 73)[:-1]
    x, z = TARN[0]+TARN[2]*1.5*np.cos(a), TARN[1]+TARN[3]*1.5*np.sin(a)
    y = nd.map_coordinates(h, [(x-c[0])/2, (z-c[1])/2], order=1)
    k = int(y.argmin())
    p = [(int(round((x[k]-c[0])/2)), int(round((z[k]-c[1])/2)))]
    level = h[p[0]]
    for _ in range(600):
        i, j = p[-1]
        near = [(h[i+u, j+v]/1., i+u, j+v) for u in (-1, 0, 1) for v in (-1, 0, 1) if (u or v) and (i+u, j+v) not in p[-30:]]
        if not near:
            break
        y, i, j = min(near)
        p.append((i, j))
        q = c+2*np.array(p[-1])
        if q[0] < X[0, 0]+14 or q[1] > Z[0, -1]-42 or q[0] > 400:
            break
    q = c+2*np.array(p, float)
    q = np.r_[[np.array(TARN[:2])+(q[0]-TARN[:2])*.55], q]
    f = lambda v: nd.gaussian_filter1d(v, 2.5, mode='nearest')
    q = np.stack((f(q[:, 0]), f(q[:, 1])), 1)
    s = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]
    e = np.arange(0, s[-1], 1.)
    return np.stack([np.interp(e, s, q[:, 0]), np.interp(e, s, q[:, 1])], 1)


@lru_cache(None)
def becks():
    """[(x, z, y, half width, under)] one row a metre, downstream. under: inside a culvert."""
    out = []
    ground = natural()[0]
    for line in (L.SURVEY['wwest'][:, :2].astype(float), L.SURVEY['wcrag'][:, :2].astype(float), _outlet()):
        line = line[line[:, 1] > L.FOOT_Z+9]
        x, z = line.T
        y = np.minimum.accumulate(nd.gaussian_filter1d(sample(ground, x, z), 1.5, mode='nearest'))-.35
        if len(out) == 2:
            y = np.minimum(y, WATER)
        q, d = nearest(x, z)
        r = L.road(q)
        under = d < r[5]*.5+1.6
        for a, b in np.flatnonzero(np.diff(np.r_[False, under, False])).reshape(-1, 2):
            sill = r[2][a:b].min()-1.55
            y = np.minimum(y, sill+.30*np.maximum(a-np.arange(len(y)), 0))
        y = np.minimum.accumulate(y)
        half = .45+.75*smooth(np.arange(len(x))/260.)
        out.append((x, z, y, half, under))
    return out


def beck(x, z):
    """Distance to the nearest running water, its level there, its half width."""
    rows = np.concatenate([np.stack(b[:4], 1) for b in becks()])
    d, i = cKDTree(rows[:, :2]).query(np.stack(np.broadcast_arrays(x, z), -1))
    return d, rows[i, 2], rows[i, 3]


# ---- the paths -------------------------------------------------------------

_trails = {}


def trails():
    heights()
    return _trails


def lay(h, near, name):
    """Worn into the ground by feet, stepped where it is steep. Remembers (x, z, y, half width, stepped) along the path."""
    p = L.PATHS[name]
    q = np.arange(len(p))
    y = sample(h, *p.T)
    # Where it runs into a path laid before it takes that one's level and leaves its bed alone.
    before = np.concatenate([np.column_stack((t['p'], t['y'], t['half'], abs(np.gradient(t['y']))))[~t['tar']] for t in _trails.values()] or [np.full((1, 5), 1e6)])
    before_at = cKDTree(before[:, :2])
    gap, who = before_at.query(p)
    met = gap < 1.3
    at, d = nearest(*p.T)
    r = L.road(at)
    tar = d < np.where((p[:, 1]-r[1])*r[3]-(p[:, 0]-r[0])*r[4] > 0, *edges(at))
    tar &= at > L.START-6
    flat = (terrace(*p.T) < .3) | (park(*p.T) < .3)
    fixed = np.where(flat & (terrace(*p.T) < .3), L.TOP, np.where(flat, L.PARK_UP, r[2]))
    fixed = np.where(met & ~tar & ~flat, before[who, 2], fixed)
    set_ = tar | flat | met
    hard = set_ | (p[:, 1] < L.FOOT_Z+4)
    soft = nd.gaussian_filter1d(y, 3., mode='nearest')
    # The path meets tar and paving on their own level: what is missing there is shared out over the last metres.
    off = np.where(set_, fixed, y)-soft
    w = np.zeros(len(p))
    out = soft.copy()
    ends = np.flatnonzero(np.diff(hard.astype(int)))
    for e in ends:
        i, s = (e+1, -1) if hard[e+1] else (e, 1)
        reach = np.clip(1-s*(q-i)/9., 0, 1)*(s*(q-i) >= 0)
        out += off[i]*smooth(reach)*~hard
    y = np.where(hard, np.where(set_, fixed, y), out)
    # No flight steeper than 34 degrees: the steepest places are cut and filled.
    gaps = .66*abs(q[:, None]-q[None])
    y = np.where(hard, y, ((y[None]+gaps).min(1)+(y[None]-gaps).max(1))/2)
    g = np.gradient(nd.gaussian_filter1d(y, 2., mode='nearest'))
    steep = nd.gaussian_filter1d(abs(g), 2.) > (.10 if name == 'crest' else .42)
    # A few steps also where it comes from the side onto another path's flight.
    for e in np.flatnonzero(np.diff(met.astype(int))):
        if before[who[e], 4] > .4:
            steep |= abs(q-e) < 6
    steep = nd.binary_closing(np.pad(steep, 9), iterations=4)[9:-9]
    steep = nd.binary_dilation(nd.binary_opening(steep & ~hard, iterations=2), iterations=2) & ~hard
    # No dips inside a flight.
    for a, b in np.flatnonzero(np.diff(np.r_[False, steep, False])).reshape(-1, 2):
        up = y[b-1] > y[a]
        run = y[a:b] if up else y[a:b][::-1]
        run = np.maximum.accumulate(run)
        run = np.clip(run, y[a:b].min(), max(y[a], y[b-1]))
        y[a:b] = run if up else run[::-1]
    rng = np.random.default_rng(len(name)*7+1)
    half = L.WIDE[name]*(1+(0 if name == 'crest' else .22)*np.clip(nd.gaussian_filter1d(rng.standard_normal(len(p)), 6)*4, -1.5, 1.5))
    t = cKDTree(p)
    xx, zz = np.broadcast_arrays(X, Z)
    c0 = np.maximum(((p.min(0)-ORIGIN-8)/H).astype(int), 0)
    box = tuple(slice(a, b) for a, b in zip(c0, np.minimum(((p.max(0)-ORIGIN+9)/H).astype(int), h.shape)))
    d, i = t.query(np.stack((xx[box], zz[box]), -1), distance_upper_bound=6.)
    ok = np.isfinite(d)
    j = np.where(ok, i, 0)
    slope = np.gradient(y)[j]
    tx, tz = np.gradient(p, axis=0).T
    along = (xx[box]-p[j, 0])*tx[j]+(zz[box]-p[j, 1])*tz[j]
    floor = y[j]+slope*np.clip(along, -1, 1)-np.where(steep[j], .20, .05)
    # At a gate of the terrace the ground comes up to the flags.
    gate = terrace(*p.T) < .3
    keep = ok & (~hard[j] | gate[j]) & (near[box] > .4) & (terrace(xx[box], zz[box]) > -1.) & (park(xx[box], zz[box]) > .5)
    weight = smooth((half[j]+3.-np.where(ok, d, 99))/2.2)*keep
    e, i = before_at.query(np.stack((xx[box], zz[box]), -1), distance_upper_bound=6.)
    weight = weight*np.where(np.isfinite(e), smooth((e-before[np.minimum(i, len(before)-1), 3])/1.), 1.)
    h[box] += (floor-h[box])*weight
    _trails[name] = dict(p=p, y=y, half=half, steep=steep, hard=hard, tar=tar)
    return h


def street(h,x,z):
    # The old streets actually arrive at different levels. Carry the west
    # shoulder along the avenue instead of dropping it all in one junction.
    south = L.SOUTH
    centres = np.array([((a+b)/2-262)*B for a,b in L.STUBS])
    y = sample(h,centres,south)
    y[5:] = 0.
    apron = np.interp(x,np.r_[-610,centres,560],np.r_[y[0],y,0])
    apron = np.where(x>-80,0.,apron*L.smooth((-80-x)/55))
    return lerp(sample(h,x,south)-48/L.M,apron,(z-south)/21)


def foot(h):
    """The first rows are the town's own edge. The foot road lies on a low bank along it; past its end the edge runs out into the shore."""
    old = L.SURVEY['edge'].astype(float)/L.M
    h[:, :3] = old
    p = Z[:, :46]
    bank = street(h, X, p)-.065
    road = lerp(bank, h[:, :46], (p-L.FOOT_Z-5)/9)
    bare = lerp(old[:, 2:3], h[:, :46], (p-L.SOUTH)/15)
    h[:, :46] = lerp(road, bare, (X-514)/14)
    h[:, :3] = old
    return h


@lru_cache(None)
def march():
    """The line of the estate's march wall: up the west side, along the north, down to the cliffs."""
    west, north = -607., 582.
    v = np.arange(L.SOUTH+.5, north, 2.)
    a = np.stack((west+5*np.sin(v/32)+3.6*np.cos(v/17), v), 1)
    u = np.arange(a[-1, 0]+2, float(shore(north-6))-30, 2.)
    b = np.stack((u, north-6+5*np.sin(u/43)+2.4*np.sin(u/18)), 1)
    return np.r_[a[a[:, 1] < b[0, 1]-.8], b]


def settle(h, ways=False):
    """What water and feet do to a hillside: no gully is sharper than its rubble lies, and beside a wall runs a level strip."""
    grid = np.stack(np.broadcast_arrays(X, Z), -1)
    p = march()
    d, i = cKDTree(p).query(grid, distance_upper_bound=16.)
    y = nd.gaussian_filter1d(sample(h, p[:, 0], p[:, 1]), 2.)
    y = np.append(y, 0.)[i]
    e = np.where(np.isfinite(d), np.maximum(d-.8, 0), 0)
    room = np.where(np.isfinite(d), .28*e+.030*e*e, 1e6)+np.where(Z < L.SOUTH+12, 1e3, 0)
    if not ways:
        h = np.clip(h, y-room, y+room)
    g = .5*L.B
    free = np.ones(h.shape, bool)
    free[:, :7] = False
    q, _, half = beck(X, Z)
    free &= q > half+2.
    if ways:                                                # the beds of the paths stay as they were laid
        q, _ = cKDTree(np.concatenate([t['p'] for t in _trails.values()])).query(grid, distance_upper_bound=4.)
        free &= q > 2.2
    pairs = ((1, 0, g), (0, 1, g), (1, 1, g*2**.5), (1, -1, g*2**.5))
    for _ in range(12):
        up = np.full(h.shape, -1e9)
        big = np.pad(h, 1, mode='edge')
        at = lambda a, b: big[1+a:big.shape[0]-1+a, 1+b:big.shape[1]-1+b]
        for a, b, s in pairs:
            up = np.maximum(up, np.minimum(at(a, b), at(-a, -b))-.5*s)
        h = np.where(free & (up > h), up, h)
    return h


def heights():
    h = natural()[0].copy()
    raw = h.copy()
    # The tarn lies in a dish.
    t = tarn(X, Z)
    h = lerp(h, np.minimum(np.maximum(WATER+2.9*(t-1), WATER-3.4), np.where(t > 1, h+1.5, 999)), (2.1-t)/.95)
    # Running water has cut a notch, the deeper the farther it has come.
    d, level, half = beck(X, Z)
    bed = level-.24+.62*np.maximum(0, d-half)
    wet = np.minimum(h, bed)
    h = lerp(h, wet, (8.-d)/6)
    h = lerp(h, bed, (half+1.5-d)/1.2)
    h, near = bench(h)
    # The car park on the back of the northern spur, cut into its south end, banked up at the other.
    e = park(X, Z)
    h = np.where(e < 60, np.clip(h, L.PARK_UP-.06-.70*np.maximum(e-1.2, 0)-.022*e*np.maximum(e, 0), L.PARK_UP-.06+1.05*np.maximum(e-1., 0)+.022*e*np.maximum(e, 0)), h)
    # The terrace. Outside its wall the hill goes on as it was; the rock left standing on the north side leans back from it.
    e = terrace(X, Z)
    h = np.minimum(h, L.TOP-.06+1.0*np.maximum(e-.4, 0)+99*(e > 40))
    h = np.where(e < -.9, L.TOP-.06, h)
    # Where the crest was too narrow it was made up with the rock of the cutting: the wall stands on a rough shoulder, not in the air.
    rng = np.random.default_rng(77)
    r = (noise(rng, h.shape, 4)+1.9*noise(rng, h.shape, 9)-2.6*np.maximum(0, .5-abs(noise(rng, h.shape, 7))))*np.minimum(1, np.maximum(e, 0)/8)
    h = np.where((e > -.9) & (e < 60), np.maximum(h, L.TOP-2.7-.74*np.maximum(e, 0)-.026*np.maximum(e, 0)**2+1.1*r), h)
    m = np.hypot(X-L.MOUND[0], Z-L.MOUND[1])
    h = np.maximum(h, np.where(e > .8, L.MOUND_TOP-.05*np.minimum(m, 2.6)**2-.38*np.maximum(m-2.6, 0)-.05*np.maximum(m-2.6, 0)**2, -99))
    h = settle(foot(h))
    _trails.clear()
    for name in ('spur', 'west', 'crag', 'coast', 'tarn', 'crest'):
        h = lay(h, near, name)
    h = settle(h, True)
    heights.near, heights.change = near, h-raw
    return h


def height(x, z):
    return sample(heights(), x, z)


def works_distance():
    """Metres from the road, the paths, the paving, the becks: where nothing tall may stand."""
    heights()
    free = np.minimum.reduce([heights.near-1.2, terrace(X, Z)-2., park(X, Z)-1.8, beck(X, Z)[0]-1.6, (tarn(X, Z)-1.12)*18])
    for k, t in trails().items():
        free = np.minimum(free, path_distance(k)-1.3)
    return free


def track_distance():
    """Metres from the edge of the tar."""
    heights()
    return heights.near


@lru_cache(None)
def path_distance(name=None):
    names = [name] if name else list(L.PATHS)
    p = np.concatenate([trails()[k]['p'][~trails()[k]['tar']] for k in names])
    t = cKDTree(p)
    d, _ = t.query(np.stack(np.broadcast_arrays(X, Z), -1), distance_upper_bound=40.)
    return np.minimum(d, 40.)


@lru_cache(None)
def path_side():
    """Half widths from the middle of the nearest path, + on its left, - on its right."""
    rows = []
    for t in trails().values():
        p, f = t['p'], np.gradient(t['p'], axis=0)
        rows.append(np.column_stack((p, f/np.maximum(np.hypot(*f.T), 1e-6)[:, None], np.broadcast_to(t['half'], len(p))))[~t['tar']])
    # A sample every hand's breadth: from one a metre the line would be a string of beads.
    fine = [np.column_stack([np.interp(np.arange(0, len(r)-.99, .125), np.arange(len(r)), c) for c in r.T]) for r in rows if len(r) > 1]
    r = np.concatenate(fine)
    x, z = np.broadcast_arrays(X, Z)
    _, i = cKDTree(r[:, :2]).query(np.stack((x, z), -1))
    dx, dz = x-r[i, 0], z-r[i, 1]
    return (dz*r[i, 2]-dx*r[i, 3])/np.maximum(r[i, 4], .2)


def path_wear(x, z):
    """How bare the ground is trodden, 0..1, from the distance to the middle of the nearest path."""
    d = sample(path_distance(), x, z)
    half = sample(path_width(), x, z)
    return smooth((half+.28-d)/.45)


@lru_cache(None)
def path_width():
    p = np.concatenate([t['p'] for t in trails().values()])
    w = np.concatenate([t['half'] for t in trails().values()])
    _, i = cKDTree(p).query(np.stack(np.broadcast_arrays(X, Z), -1))
    return w[i]


def away(x, z, a, b):
    """Distance to a straight line on the plan."""
    dx, dz = b[0]-a[0], b[1]-a[1]
    t = np.clip(((x-a[0])*dx+(z-a[1])*dz)/(dx*dx+dz*dz), 0, 1)
    return np.hypot(x-a[0]-t*dx, z-a[1]-t*dz)


GRASS, BRACKEN, HEATH, ROCK, SCREE, BENT, NEEDLES, BED, WET = range(9)


def vegetation(h):
    """vegetation_ once in a run: (cover, trees), to be copied before anybody writes in them"""
    if vegetation.made is None:
        vegetation.made = vegetation_(h)
    return vegetation.made


vegetation.made = None


def vegetation_(h):
    """What grows where, by the rules of the country: woods in the hollows and on the lower slopes, wind-cut turf and heather on the ridges, bracken
    between, pasture at the foot. -> cover (one of the nine), trees (kind 0 oak 1 pine 2 bush, x, z, height, turn, form of hill_trees.FORMS)."""
    rng = np.random.default_rng(4)
    s2, s8, s30 = (nd.gaussian_filter(h, w/H) for w in (1.3, 8, 34))
    slope = np.hypot(*np.gradient(s8, H))
    fine = np.hypot(*np.gradient(s2, H))
    hollow = (s30-s8)/6.                                    # + in valleys, - on spurs and crests
    f = lambda w: noise(rng, h.shape, w)
    patch, small = .88*f(38)+.38*f(9)+.22*f(3), .80*f(11)+.46*f(3.5)+.36*f(1.6)
    up = (h-120)/60
    cover = np.full(h.shape, GRASS, 'u1')
    cover[(up+.5*patch+.35*small-.6*hollow) > .1] = BENT
    cover[(up+.55*patch+.3*small) > 1.05] = HEATH
    cover[(abs(h-135+20*patch) < 45) & (small+.6*patch > .45) & (slope > .2)] = BRACKEN
    cover[(fine+.34*small+.22*patch) > 1.42] = ROCK                 # turf and heather hold on to fifty degrees, broken by ribs of rock
    cover[(slope > .62) & (nd.gaussian_filter((fine > 1.1).astype(float), 9/H) > .16) & (fine < 1.) & (small > -.2)] = SCREE
    face, l, r = cliff(X), *CRAG
    cover[(X > l-12) & (X < r+12) & (Z < face-3) & (Z > face-44+6*small) & (small+.4*patch > -.9)] = SCREE
    cover[(X > l-6) & (X < r+6) & (Z >= face-3) & (Z < face+8)] = ROCK
    coast = shore(Z)-X
    cover[(coast < 14) & (h > SEA)] = ROCK
    heights()
    near, made = heights.near, heights.change
    cover[(near > 1.2) & (near < 26) & (made < -1.5) & (small > -.75) & (fine > .75)] = ROCK
    cover[(near > 1.2) & (near < 26) & (made > 1.2)] = np.where(small > .4, BRACKEN, BENT)[(near > 1.2) & (near < 26) & (made > 1.2)]
    d, level, half = beck(X, Z)
    cover[(d < half+.8)] = SCREE
    cover[tarn(X, Z) < 1.14] = SCREE
    cover[near < .9] = BED
    cover[park(X, Z) < .8] = BED
    cover[h < SEA] = WET
    # Trees.
    want = 1.15*hollow+.35*patch+.22*small+np.clip((150-h)/70, -2.2, .75)+np.clip(slope-.25, 0, .4)*1.6-np.clip((.10-slope)/.05, 0, 1)*.8
    want = want-1.3*smooth((h-165)/45)-2.4*smooth((-Z-430+45*patch)/60)*(small+.5*patch < .9)-1.4*smooth((60-coast)/50)
    u, v = np.meshgrid(np.arange(X[0, 0]+3, X[-1, 0]-3, 5.4), np.arange(Z[0, 0]+36, Z[0, -1]-3, 5.4), indexing='ij')
    a, b = u.ravel()+rng.uniform(-2.4, 2.4, u.size), v.ravel()+rng.uniform(-2.4, 2.4, u.size)
    at = lambda q: sample(q, a, b)
    w, y, sl = at(want), sample(h, a, b), at(slope)
    p = 1/(1+np.exp(-(w-.25)*5.5))
    free = works_distance()
    on = (rng.random(len(a)) < p*.97+.006) & (y > 1) & (sl < 1.05) & (at(fine) < 1.15)
    on &= at(coast*np.ones_like(h)) > 24
    on &= at(free) > rng.uniform(2.4, 4.6, len(a))
    on &= (a < l-16) | (a > r+16) | (b < cliff(a)-46) | (b > cliff(a)+11)
    on &= (away(a, b, L.CABLE, L.metres(293.5, 401.)) > 12) & (away(a, b, L.ZIP, L.metres(*L.ZIP_FOOT)) > 14)
    on &= (abs(b-582) > 4) & (abs(a+607) > 3) & (np.hypot(a-10, b) > 68)
    a, b, w, y = a[on], b[on], w[on], y[on]
    pine = (at(f(55))+(y-70)/80+rng.normal(0, .55, len(a))) > 1.15
    size = rng.uniform(.75, 1.15, len(a))*(.62+.38*np.clip(w, 0, 1))*(1-.45*smooth((y-120)/90))
    bush = (rng.random(len(a)) < .10+.35*smooth((y-150)/40)) & ~pine
    kind = np.where(bush, 2, np.where(pine, 1, 0))
    tall = np.where(bush, rng.uniform(1.2, 2.6, len(a)), np.where(pine, 17.5, 14.)*size)
    # How deep in the wood each stands: in the open an oak spreads, among others it goes up; birch and ash where the wood is young or high; the
    # old Scots pines on the crests, and in the hollows spruce that somebody once planted in a block.
    roof = np.zeros(h.shape)
    big = kind < 2
    np.add.at(roof, tuple(np.rint((np.stack((a, b), 1)[big]-ORIGIN)/H).astype(int).T), 1.)
    roof = nd.gaussian_filter(roof, 7/H)*(100/H**2)                # trees to a hundred square metres
    deep, lot = at(roof), rng.random(len(a))
    block = at(f(46)) > .55
    form = np.select([kind == 2, kind == 1],
                     [np.where(y > 150, np.where(lot < .6, 2, 0), np.where(lot < .4, 1, np.where(lot < .7, 0, 3))), np.where(block & (y < 175), np.where(lot < .5, 2, 3), np.where((deep < 1.3) | (lot < .3), 0, 1))],
                     np.where(lot < .16+.30*smooth((y-95)/60), 2, np.where(deep < .95, 0, np.where(lot < .62, 1, 3))))
    trees = np.column_stack((kind, a, b, tall, rng.uniform(0, 2*np.pi, len(a)), form))
    # The wood's own edge and floor: hazel, holly, thorn and bramble where light still comes in, thickest where the trees end.
    u, v = np.meshgrid(np.arange(X[0, 0]+3, X[-1, 0]-3, 4.1), np.arange(Z[0, 0]+36, Z[0, -1]-3, 4.1), indexing='ij')
    a, b = u.ravel()+rng.uniform(-1.9, 1.9, u.size), v.ravel()+rng.uniform(-1.9, 1.9, u.size)
    d, y = at(roof), sample(h, a, b)
    rim = np.exp(-((d-.85)/.45)**2)
    on = rng.random(len(a)) < (.50*rim+.13*smooth((d-.9)/.6))*smooth((at(small)+.9)/1.1)
    on &= (y > 1) & (at(slope) < 1.0) & (at(fine) < 1.1) & (at(coast*np.ones_like(h)) > 18) & (at(works_distance()) > rng.uniform(2.2, 4., len(a)))
    on &= (away(a, b, L.CABLE, L.metres(293.5, 401.)) > 6) & (away(a, b, L.ZIP, L.metres(*L.ZIP_FOOT)) > 8) & (np.hypot(a-10, b) > 68) & (abs(b-582) > 4) & (abs(a+607) > 3)
    on &= (a < l-16) | (a > r+16) | (b < cliff(a)-46) | (b > cliff(a)+11)
    at_ = np.rint((np.stack((a, b), 1)-ORIGIN)/H).astype(int)
    on &= np.isin(cover[at_[:, 0], at_[:, 1]], (GRASS, BRACKEN, BENT, HEATH)) & (at(tarn(X, Z)) > 1.3) & (at(beck(X, Z)[0]-beck(X, Z)[2]) > 1.2)
    a, b, d, y = a[on], b[on], d[on], y[on]
    lot = rng.random(len(a))
    form = np.where(d > 1.35, np.where(lot < .55, 3, 1), np.where(lot < .38, 1, np.where(lot < .72, 0, np.where(lot < .8, 2, 3))))
    tall = np.choose(form, (3.6, 4.2, 3., 2.4))*rng.uniform(.55, 1.15, len(a))
    trees = np.concatenate((trees, np.column_stack((np.full(len(a), 2), a, b, tall, rng.uniform(0, 2*np.pi, len(a)), form))))
    # No lawn under a closed roof: leaves and needles, and bracken where a gap lets the sun in.
    under = np.ones(h.shape, bool)
    i, j = np.rint((trees[kind_of(trees, 1), 1:3]-ORIGIN)/H).astype(int).T
    under[i, j] = False
    soft_ = np.isin(cover, (GRASS, BRACKEN, BENT))
    cover[soft_ & (roof+.22*small > 1.02)] = NEEDLES
    cover[soft_ & (roof > .55) & (roof < 2.3) & (small+.5*patch > .62)] = BRACKEN
    cover[(nd.distance_transform_edt(under)*H < 3.) & soft_] = NEEDLES
    return cover, trees


def kind_of(trees, k):
    return trees[:, 0] == k


def report():
    import time
    a = time.time()
    h = heights()
    print('heights', h.shape, h.min().round(1), h.max().round(1), round(time.time()-a, 1), 's; cut', -heights.change.min().round(1), 'bank', heights.change.max().round(1))
    for k in ('TOWER', 'CABLE', 'MOUND', 'ZIP', 'KIOSK'):
        print(k, height(*getattr(L, k)).round(2))
    for k, t in trails().items():
        g = np.diff(t['y'])
        j = np.argsort(-abs(g))[:4]; print('   jumps', [(int(a), t['p'][a].round().tolist(), round(float(t['y'][a]), 1), round(float(t['y'][a+1]), 1), bool(t['hard'][a]), bool(t['steep'][a])) for a in j])
        print(k, len(t['p']), 'm, stepped', int(t['steep'].sum()), 'steepest free', np.max(abs(g[~t['steep'][1:] & ~t['steep'][:-1] & ~t['hard'][1:] & ~t['hard'][:-1]]), initial=0).round(2),
              'steepest stepped', abs(g[t['steep'][1:] & t['steep'][:-1]]).max().round(2) if t['steep'].any() else '', 'climb', (t['y'][-1]-t['y'][0]).round(1))
    for x, z, y, half, under in becks():
        print('beck', len(x), (x[0].round(), z[0].round(), y[0].round(1)), (x[-1].round(), z[-1].round(), y[-1].round(1)), 'under', int(under.sum()), 'steps', np.diff(y).max())


if __name__ == '__main__':
    report()
    c, t = vegetation(heights())
    print('cover', np.bincount(c.ravel(), minlength=9), 'trees', len(t), np.bincount(t[:, 0].astype(int)))
