"""The country between Lara's gate and Kingsmere: one height field, one road, a brook, hedges, woods and a few houses.

Everything the builder, the engine's floor (src/country_floor.cpp) and the horizon (src/home_land.inl) need to agree on
is decided here. Blocks east (x) and north (z) as in the level; heights in units (1024 to a block) above the old street,
y = 2560 - height. The field has two samples a block.

    python -B -I laras_home/shire/run.py plan KEEP.npz EDGE.npz OUT.npz      solve the field
"""
from dataclasses import dataclass, field
from functools import lru_cache

import numpy as np
from scipy import ndimage, sparse
from scipy.interpolate import PchipInterpolator, splev, splprep
from scipy.sparse.linalg import splu, spsolve
from scipy.spatial import cKDTree
import shapely
from shapely.geometry import LineString, Point, Polygon

X0, Z0, X1, Z1, SUB = -112, -56, 216, 500, 2       # the field; two samples a block
LAND = -48, 162                                     # where one can walk, west to east (the coast ends it earlier)
SEA = -2560
NORTH = 488                                         # Kingsmere's own ground begins

# ---------------------------------------------------------------------------------------------- the road and its lanes
A37 = [(89.5, 76), (89.5, 80), (89.6, 86), (90.6, 96), (92.4, 108), (92.2, 121), (88.4, 135), (84.8, 149), (81, 163), (72, 179),
       (57, 194), (42, 210), (32, 228), (29, 248), (35, 268), (50, 283), (70, 293), (90, 304), (105, 320), (111, 340), (107, 361),
       (94, 379), (76, 391), (57, 402), (42, 416), (31, 433), (24.6, 451), (22.7, 462), (22.6, 469.2)]
ROAD = 2.05                                         # half the carriageway; it widens to Kingsway's four at the end
VERGE = 1.15                                        # mown verge beside it

LANES = {
    # name: half width, surface, points
    'coast': (1.45, 'lane', [(80.6, 164.2), (90, 169.4), (104, 172.6), (120, 171.4), (136, 172.6), (150, 171), (159, 168.4), (163.6, 166.6), (166.6, 166.2)]),
    'slip': (1.1, 'path', [(166, 166.2), (169, 166.1), (172, 166), (176, 166)]),
    'farm': (1.25, 'track', [(43.4, 208.6), (34, 199), (26, 189), (18, 183)]),
    'mill': (1.15, 'track', [(18, 183), (6, 178), (-8, 171), (-17, 165.5), (-23.4, 162.6)]),
    'orchard': (1.25, 'track', [(29.1, 251), (20, 262), (12, 279), (4, 296), (-2.5, 309), (-5, 319.5)]),
    'light': (1.3, 'track', [(110.6, 344), (118, 343), (128, 336.6), (138, 330.4), (145, 325.4)]),
    'ridge': (1.2, 'track', [(23, 459.6), (33, 462.4), (48, 461.4), (66, 464), (84, 467.4), (100, 470), (113.6, 471)]),
    'church': (.62, 'path', [(133, 127.6), (133.4, 135), (132.6, 144), (132, 152), (133.6, 162), (135.2, 171.6)]),
    'lychgate': (.7, 'path', [(94.3, 101), (96.4, 100.6), (100.2, 100.5)]),
    'green': (.7, 'path', [(93.5, 126.3), (95.4, 126.4), (98, 126.6), (100.1, 126.6)]),
    'west': (.7, 'path', [(27, 45), (21, 45.4), (14, 50), (9, 60), (12, 71), (24, 79), (42, 84), (62, 86.4), (78, 89), (83.2, 89.9)]),
    'cliff': (.55, 'path', [(163, 172), (160.6, 184), (163, 200), (161, 216), (160.6, 232), (156, 247), (151.6, 262), (147.6, 280), (146, 300),
                            (146.4, 318), (145.6, 332), (143, 352), (141.4, 374), (145, 396), (149.6, 418), (147, 440), (140, 458), (128, 467), (113.6, 471)]),
}
BROOK = [(-112, 176), (-90, 166), (-70, 160), (-48, 153.6), (-36, 148.6), (-22, 148.8), (-8, 152), (8, 157), (26, 156), (42, 150.6), (58, 148), (72, 151),
         (85, 149.4), (98, 146.4), (112, 149.6), (125, 150), (138, 146.6), (149, 146.8), (158, 143.6), (166, 141), (176, 140)]
BRIDGE = 84.8, 149.2                                # where the A37 crosses it

KERB = 48                                           # as high as Kingsmere's, which begin where our road ends

LAYBY = (47.5, 409.6), (34.6, 425.6)                # the lay-by with the view, on the outside of the bend: from .. to along the road

# ---------------------------------------------------------------------------------------------- houses: {name: (x, z, level pad)}
MILL = Polygon([(-29, 151.4), (-18.4, 151.4), (-18.4, 163.6), (-29, 163.6)])
BARN = Polygon([(-8.4, 312.6), (-1.6, 312.6), (-1.6, 323), (-8.4, 323)])
LIGHT = Polygon([(144.8, 317.6), (152.8, 317.6), (152.8, 331.6), (144.8, 331.6)])
POST = Polygon([(103.4, 470.2), (123, 470.2), (123, 482.4), (103.4, 482.4)])
FARM = Polygon([(2, 180), (24, 180), (24, 204), (2, 204)])
CORNER = Polygon([(89.6, 155.6), (103, 155.6), (103, 163.4), (89.6, 163.4)])       # a cottage by the bridge
SANDS = Polygon([(161.6, 160.4), (167.6, 160.4), (167.6, 172.6), (161.6, 172.6)])      # where the cars stop above the beach
PADS = {'mill': (MILL, None), 'barn': (BARN, None), 'light': (LIGHT, None), 'post': (POST, None), 'farm': (FARM, None),
        'corner': (CORNER, None), 'sands': (SANDS, 60)}


# The turning place west of the road at the manor's gate, where the bus goes round a green island.
TURN = Polygon([(83.00, 88.88), (83.15, 90.53), (83.57, 91.64), (84.22, 92.55), (84.65, 92.96), (85.59, 93.62), (86.77, 94.26), (87.52, 95.09),
                (87.95, 95.84), (88.48, 97.09), (89.10, 99.32), (88.20, 93.17), (87.21, 92.33), (88.14, 93.12), (87.60, 87.10), (87.48, 83.53),
                (87.50, 81.03), (87.22, 80.92), (86.59, 80.98), (85.44, 81.34), (84.45, 82.01), (83.68, 82.93), (83.59, 83.23), (83.39, 83.48),
                (83.08, 84.62), (82.98, 86.30)])
ISLAND = Polygon([(88.14, 93.12), (86.06, 91.33), (85.33, 90.40), (84.95, 89.41), (84.84, 88.22), (85.07, 85.94), (85.28, 85.09), (85.58, 84.36),
                (85.93, 83.87), (86.35, 83.53), (86.85, 83.31), (87.40, 83.24), (87.47, 83.25), (87.70, 88.65)])
TURN = TURN.buffer(0).difference(ISLAND.buffer(0))


@lru_cache(maxsize=None)
def curve(name='a37', step=.5):
    """The centre line as an array of points `step` blocks apart."""
    pts = A37 if name == 'a37' else BROOK if name == 'brook' else LANES[name][2]
    p = np.array(pts, float)
    if name == 'a37':                                                          # straight out of the gate, straight into the city's piece
        p = np.concatenate([[(89.5, 74)], p, [(22.6, 473), (22.55, 493)]])
    t, _ = splprep(p.T, s=0, k=min(3, len(p)-1))
    q = np.stack(splev(np.linspace(0, 1, 6000), t), 1)
    if name == 'a37':
        a = np.argmin(abs(q[:3000, 1]-76)); b = 3000+np.argmin(abs(q[3000:, 1]-NORTH)); q = q[a:b+1]
        q[0], q[-1] = (89.5, 76), (q[-1, 0], NORTH)
    s = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]
    n = max(2, int(round(s[-1]/step))+1)
    u = np.linspace(0, s[-1], n)
    q = np.stack([np.interp(u, s, q[:, 0]), np.interp(u, s, q[:, 1])], 1)
    if name == 'a37':
        q[-4:, 0] = q[-1, 0]                                                   # square to the town's edge
    if name == 'cliff':
        # Give the projecting ironwork at the lighthouse a clear walking line.
        q[:, 0] -= .18*ease(1-abs(q[:, 1]-323.2)/3.5)
    return q


def road_half(i, step=.25):
    """Half the carriageway at a point of curve('a37', step). On the last rise it grows to a street of the town."""
    left = (len(curve('a37', .5))-1)*.5-np.asarray(i)*step
    return ROAD+(4-ROAD)*ease((27-left)/25)


def bank(i, step=.5):
    """How much the A37 leans into its bends at a point of curve('a37', step): block for block, positive where its right side
    is the higher one. Level at the gate, on the bridge and in the town."""
    q = ndimage.gaussian_filter1d(curve('a37', .5), 7, axis=0)
    a = np.gradient(q, .5, axis=0)
    b = np.gradient(a, .5, axis=0)
    turn = ndimage.gaussian_filter1d(a[:, 0]*b[:, 1]-a[:, 1]*b[:, 0], 8)          # one over the radius in blocks, to the left positive
    z = q[:, 1]
    flat = ease((z-100)/9)*(1-ease((9-abs(z-BRIDGE[1]))/5))*(1-ease((z-463)/9))
    return np.interp(np.asarray(i)*step/.5, np.arange(len(z)), np.clip(turn*2.9, -.062, .062)*flat)


@lru_cache(maxsize=None)
def tree_of(name):
    return cKDTree(curve(name, .25))


def along(name, x, z):
    """(distance, index into curve(name, .25)) from points to a line."""
    return tree_of(name).query(np.stack([np.asarray(x, float).ravel(), np.asarray(z, float).ravel()], 1))


def grid():
    return np.meshgrid(np.arange((X1-X0)*SUB+1)/SUB+X0, np.arange((Z1-Z0)*SUB+1)/SUB+Z0, indexing='ij')


def ease(t):
    t = np.clip(t, 0, 1)
    return t*t*(3-2*t)


def noise(x, z, seed):
    """Smooth value noise, about -1..1."""
    i, j = np.floor(x).astype(int), np.floor(z).astype(int)
    f, g = ease(x-i), ease(z-j)

    def h(a, b):
        n = np.sin(a*127.1+b*311.7+seed*74.7)*43758.5453
        return (n-np.floor(n))*2-1
    return (h(i, j)*(1-f)+h(i+1, j)*f)*(1-g)+(h(i, j+1)*(1-f)+h(i+1, j+1)*f)*g


COAST = [(120, 170), (128, 170), (134, 171), (140, 173), (146, 175), (152, 178), (156, 204), (246, 204), (250, 199.4), (256, 187), (262, 174), (268, 165), (276, 160.6),
         (286, 158.6), (300, 156), (318, 157.6), (330, 156.6), (346, 152.2), (362, 150.2), (380, 152.6), (400, 157), (418, 160.4), (434, 158.6), (452, 155), (468, 157.4),
         (480, 161), (488, 163.4), (500, 164)]


def headland(z):
    """Where the land's edge drops into the sea, for each z: from the headland north a cliff of chalk; south of it the
    edge lies under water, before the brook's mouth and the sands."""
    k = np.array(COAST, float)
    z = np.asarray(z, float)
    wob = 1.1*noise(z/5.3, 0*z, 5)+.55*noise(z/2.1, 0*z, 6)
    return PchipInterpolator(k[:, 0], k[:, 1])(np.clip(z, 120, 500))+wob*ease((z-250)/12)*(1-ease((z-478)/9))


WALL_X = 150.                                       # u 330, the end of the sea wall
BEND = 474.


def coast_x(z):
    """Turn the chalk into the last pier of the sea wall, square on at the joint."""
    z = np.asarray(z, float)
    x = headland(z)
    return x+(WALL_X-x)*ease((z-BEND)/(NORTH-BEND-1))


def seabed(edge, x):
    """The submerged end of the beach, in units above the street. Old surveys lack SAND."""
    if 'SAND' in edge:
        return np.interp(x, np.arange(193)/4+148, edge['SAND'][:, 0], right=-4260)
    # The original survey stored only H and F. The same beach at half-block intervals.
    bed = [-3444, -3424, -3502, -3614, -3686, -3736, -3816, -3920, -3994, -4020, -4040,
           -4064, -4066, -4094, -4112, -4124, -4132, -4138, -4140, -4142, -4144, -4148,
           -4152, -4160, -4172, -4186, -4202, -4218, -4232, -4244, -4254, -4260]
    return np.interp(x, WALL_X+np.arange(len(bed))/2, bed)


def shore_x(z):
    """The water's edge between the old cove and the sands."""
    k = np.array([(120, 149.4), (128, 149.8), (133, 151.6), (138, 153.6), (143, 157.5), (148, 160.5), (152, 170), (156, 176)], float)
    return PchipInterpolator(k[:, 0], k[:, 1])(np.clip(z, 120, 156))+.8*noise(np.asarray(z, float)/3.1, 0*np.asarray(z, float), 8)


# Where the scarp of Long Hare Down begins to rise, from the brook round to the north-west; the hill lies west of it.
SCARP = [(-125, 176), (-98, 178), (-74, 180), (-55, 186), (-41, 196), (-31, 209), (-25, 224), (-22.3, 238), (-22, 252), (-22.6, 266), (-25, 281), (-30, 297), (-39, 313),
         (-52, 327), (-70, 336), (-92, 338), (-125, 336)]


@lru_cache(maxsize=None)
def scarp():
    t, _ = splprep(np.array(SCARP, float).T, s=0, k=3)
    return np.stack(splev(np.linspace(0, 1, 3000), t), 1)


def shape(x, z):
    """The downs as water and frost left them, before anybody dug: heights without the works of man."""
    # The old hills, before the weather: broad backs that lean, in a chain from the brook round to the ridge.
    gx, gz = np.meshgrid(np.arange(X0, X1+1.), np.arange(Z0, Z1+1.), indexing='ij')
    u, v, p, q = .83*gx+.56*gz, .83*gz-.56*gx, .31*gx+.95*gz, .31*gz-.95*gx         # the noise's own grid lies aslant
    a = gx+14*noise(u/47, v/47, 21)+6.5*noise(p/21, q/21, 22)
    b = gz+16*noise(p/43+9, q/43, 23)+6.5*noise(u/19+4, v/19, 24)

    def hill(cx, cz, rx, rz, h, turn=0.):
        c, s = np.cos(turn), np.sin(turn)
        k, l = (a-cx)*c+(b-cz)*s, -(a-cx)*s+(b-cz)*c
        return h*np.exp(-(k/rx)**2-(l/rz)**2)
    h = 520+0*gx
    h += hill(-70, 106, 46, 40, 6400, .5)+hill(-44, 84, 22, 34, 1900, -.5)           # Ravens Down, west of the house
    h += hill(-72, 26, 40, 46, 4800, -.35)+hill(-46, 8, 24, 30, 1500, .7)
    h += hill(0, 100, 26, 20, 900)
    h += hill(74, 246, 34, 34, 7100, -.3)                    # the round hill the road goes about
    h += hill(-78, 366, 40, 44, 8900, .55)+hill(-50, 392, 26, 36, 3700, -.4)+hill(-34, 340, 24, 22, 1700, .3)
    h += hill(-8, 352, 30, 34, 2300, .5)
    h += hill(140, 292, 30, 34, 3900, .2)                    # the headland behind the lighthouse
    h += hill(150, 398, 26, 40, 5300)
    h += hill(66, 352, 26, 30, 2300)
    ridge = 6500+1500*np.exp(-((a-104)/34)**2)+3700*np.exp(-((a+34)/36)**2)-1500*np.exp(-((a-44)/18)**2)
    h += ridge*np.exp(-((b-(424-.05*(a-60)))/25)**2)          # the ridge before Kingsmere
    h += hill(20, 468, 62, 16, 1050)                         # and behind it no hole before the town's first houses
    # Long Hare Down: a scarp to the east and the south, a hare cut into its chalk; behind the brow it leans away to the north-west.
    d, i = cKDTree(scarp()).query(np.stack([gx.ravel(), gz.ravel()], 1))
    inside = shapely.contains_xy(Polygon([*scarp(), (-200, 336), (-200, 176)]), gx.ravel(), gz.ravel())
    d, t = np.where(inside, d, 0).reshape(gx.shape), (i/2999).reshape(gx.shape)
    even = 1-ease((abs(gz-246)-22)/17)                      # the hare's own slope, z 222..271, is even and steep
    brow = 8500*np.interp(t, [0, .16, .30, .42, .56, .68, .80, 1], [.30, .42, .74, 1, 1, .84, .58, .42])*(1+.14*(1-even)*noise(t*11, 0*t, 25))
    h += brow*ease(d/(19+9*(1-even)*(1+noise(t*9+3, 0*t, 28))))*(1-.62*ease((d-22)/64))
    h += 520*noise(gx/29, gz/29, 1)+420*noise(gx/12, gz/12, 2)+160*noise(gx/5.3, gz/5.3, 3)
    # What the weather does not touch: the hare, the plain by the road, the brook's floor, whatever the old map keeps.
    calm = np.maximum(even*ease((-14-gx)/5)*ease((gx+50)/5), ease((gx-150)/20)*(gz < 250))
    h = weather(h, 1-calm)
    f = lambda q: ndimage.map_coordinates(q, [x-X0, z-Z0], order=3, mode='nearest')
    h = f(h)+60*noise(x/6, z/6, 3)
    # The brook's valley, wider down towards the sea.
    d, i = along('brook', x, z)
    d = d.reshape(x.shape)
    t = (curve('brook', .25)[i, 0].reshape(x.shape)+112)/280
    low = bed(curve('brook', .25)[i, 0]).reshape(x.shape)+330
    return low+(h-low)*ease((d-1.5)/(17+13*t))


def weather(h, bare, rounds=34):
    """Ten thousand winters on chalk: water runs together and cuts coombes, frost and worms round what is left.
    h on a grid of whole blocks; bare 0..1 how much of it a place takes."""
    n, m = h.shape
    rows = np.arange(n*m).reshape(n, m)
    steps = [(-1, 0, 1.), (1, 0, 1.), (0, -1, 1.), (0, 1, 1.), (-1, -1, 2**.5), (-1, 1, 2**.5), (1, -1, 2**.5), (1, 1, 2**.5)]
    for _ in range(rounds):
        fall, to = [], []
        g = np.pad(h, 1, mode='edge')
        for a, b, l in steps:
            fall.append(np.maximum(0, h-g[1+a:n+1+a, 1+b:m+1+b])/l)
            to.append(np.clip(np.arange(n)[:, None]+a, 0, n-1)*m+np.clip(np.arange(m)[None]+b, 0, m-1))
        fall = np.array(fall)
        steep = fall.max(0)
        w = fall**1.5
        w /= np.maximum(w.sum(0), 1e-9)
        # Everybody's rain and what comes from above: (1-W') a = 1, solved from the summits down.
        W = sparse.csr_matrix((w.ravel(), (np.array(to).ravel(), np.tile(rows.ravel(), 8))), shape=(n*m, n*m))
        order = np.argsort(-h, axis=None, kind='stable')
        L = (sparse.identity(n*m, format='csr')-W[order][:, order]).tocsc()
        run = np.empty(n*m)
        run[order] = splu(L, permc_spec='NATURAL', diag_pivot_thresh=0, options={'SymmetricMode': True}).solve(np.ones(n*m))
        run = run.reshape(n, m)
        cut = np.minimum(.060*np.sqrt(np.maximum(0, run-26))*steep, .32*steep)
        h = h-cut*bare
        soft = ndimage.gaussian_filter(h, 1.5)
        h = h+(soft-h)*.34*bare
    return h


def bed(x):
    """The water of the brook, by its place east."""
    return np.interp(x, [-112, -48, -24, -16, 30, 85, 125, 150, 157.5, 162, 170], [2300, 1090, 640, 420, 60, -470, -900, -1330, -1800, -2330, -2600])


@dataclass
class Field:
    h: np.ndarray                                    # units, (nx, nz)
    kept: np.ndarray                                 # bool: the old map's own ground lies here
    road: np.ndarray = None                          # the A37's height at curve('a37', .5)
    lanes: dict = field(default_factory=dict)

    def at(self, x, z):
        return ndimage.map_coordinates(self.h, [(np.asarray(x, float)-X0)*SUB, (np.asarray(z, float)-Z0)*SUB], order=1, mode='nearest')


LYCH = 1280., 105.                                   # the path's height at x 100, and where it is its old self again


def lych(x):
    return LYCH[0]+(x-100)*(2560-LYCH[0])/(LYCH[1]-100)


def ground_of(keep):
    """The kept rooms' natural ground on our samples (NaN where there is none), and where they cover the land."""
    y, l = keep['y'], keep['l']
    x0, z0, sc = int(keep['x0']), int(keep['z0']), int(keep['sc'])
    k = sc//SUB
    nx, nz = (X1-X0)*SUB+1, (Z1-Z0)*SUB+1
    val, cover = np.full((nx, nz), np.nan), np.zeros((nx, nz), bool)                    # (samples on the border count as covered)
    a, b = (x0-X0)*SUB, (z0-Z0)*SUB
    yy, ll = y[::k, ::k], l[::k, ::k]
    n, m = min(yy.shape[0], nx-a), min(yy.shape[1], nz-b)
    yy, ll = yy[:n, :m], ll[:n, :m]
    xx, zz = np.arange(n)[:, None]/SUB+x0, np.arange(m)[None]/SUB+z0
    good = (np.isin(ll, (3041, 1103, 1188, 1106)) | np.isin(ll, (1189, 1190)) & (xx > 147) & (zz > 120)) & (yy < 1e8)
    good &= ~((xx < 171) & (zz > 129)) & ~((xx < 70) & (zz > 66.9))               # the promenade and the lawns behind the wall go
    good &= ~((xx > 149.6) & (zz > 127.6) & (zz < 129))                             # the quay's wall stood on this line
    good &= ~((xx > 84) & (xx < 95) & (zz > 76.1) & (zz < 81))                      # beside the gate the road shapes the banks
    good |= np.isin(ll, (3037, 6101, 1201)) & (xx > 99.4) & (xx < 148) & (zz > 92) & (zz < 128.1) & (yy < 1e8)      # the green's paths
    val[a:a+n, b:b+m][good] = 2560-yy[good]
    # The church's lower path fell away to the level of the old street; now it leaves the green where the lane is.
    px, pz = np.arange(nx)/SUB+X0, np.arange(nz)/SUB+Z0
    low = np.ix_((px >= 100) & (px < LYCH[1]), (pz > 99) & (pz < 101))
    val[low] = lych(px[(px >= 100) & (px < LYCH[1])])[:, None]
    cover[a:a+n, b:b+m] = (yy < 1e8) & ~((xx < 171) & (zz > 129)) & ~((xx < 70) & (zz > 66.9))
    return val, cover


def profile(field_h, name, fixed, length, limit):
    """A height for each point of a line: the land's own with waves shorter than `length` blocks taken out, through the
    fixed places, stiffer and stiffer until nothing is steeper than the limit (units a block)."""
    c = curve(name, .5)
    raw = ndimage.map_coordinates(field_h, [(c[:, 0]-X0)*SUB, (c[:, 1]-Z0)*SUB], order=1)
    n = len(raw)
    d2 = sparse.diags([1., -2., 1.], [0, 1, 2], shape=(n-2, n))
    hold = np.ones(n)
    raw = raw.copy()
    for i, v in fixed.items():
        hold[i], raw[i] = 1e7, v
    while True:
        lam = (length*2/(2*np.pi))**4
        h = spsolve((sparse.diags(hold)+lam*(d2.T@d2)).tocsc(), hold*raw)
        if abs(np.diff(h)).max()*2 <= limit or length > 400:
            return h
        length *= 1.12


def slope(name, x, z):
    """Two of the old houses were built into a slope, and keep it."""
    if name == 'mill':
        return 256*np.interp(x, [-27.8, -24, -21], [4.7, 1, 0])
    if name == 'post':
        return 256*(np.interp(z, [464, 478, 488], [0, 8, 12])-4)
    return 0.


def solve(keep, edge):
    x, z = grid()
    N = shape(x, z)
    val, cover = ground_of(keep)
    fixed = ~np.isnan(val)
    # The land leans towards what stays: its border's heights fade out over some twenty blocks.
    rim = fixed & ndimage.binary_dilation(~cover, iterations=2)
    rim &= ~((z < 23) & (x < 71) & (z > -8) & (x > 1)) | (abs(z+7) < 1) | (abs(x-1) < 1)
    px, pz, pv = x[rim], z[rim], val[rim]
    e = edge['H'][:, 0].astype(float)                                            # Kingsmere's first row, two samples a block from x -180
    ex = x[:, 0]
    k = ((ex+180)*2).round().astype(int)
    ev = e[np.clip(k, 0, len(e)-1)]
    land = ex < 162
    px, pz, pv = np.r_[px, ex[land]], np.r_[pz, np.full(land.sum(), float(NORTH))], np.r_[pv, ev[land]]
    near = ndimage.map_coordinates(N, [(px-X0)*SUB, (pz-Z0)*SUB], order=1)
    T = cKDTree(np.stack([px, pz], 1))
    d, i = T.query(np.stack([x.ravel(), z.ravel()], 1), k=24)
    w = 1/(d*d+.02)**1.6
    corr = (w*(pv-near)[i]).sum(1)/w.sum(1)
    H = N+(corr*(1-ease(d[:, 0]/24))).reshape(x.shape)
    H[fixed & cover] = val[fixed & cover]
    H[:, (NORTH-Z0)*SUB:] = np.where((ex >= -180) & (ex <= 332), ev, 3072)[:, None]
    f = Field(H, cover)

    # ---- the works of man
    def press(line, prof, half, soft, sink=0.):
        """Lay a band of the given profile into the field, easing out over `soft` blocks each side."""
        c = curve(line, .5)
        n = len(c)
        fine = np.linspace(0, n-1, (n-1)*10+1)                                      # a twentieth of a block along
        line_ = np.stack([np.interp(fine, np.arange(n), c[:, k]) for k in (0, 1)], 1)
        d, i = cKDTree(line_).query(np.stack([x.ravel(), z.ravel()], 1))
        d = d.reshape(x.shape)
        y = np.interp(fine, np.arange(n), prof)[i].reshape(x.shape)-sink
        if line == 'a37':
            t = np.gradient(line_, axis=0)[i]
            right = ((x.ravel()-line_[i, 0])*t[:, 1]-(z.ravel()-line_[i, 1])*t[:, 0] > 0).reshape(x.shape)
            wide = half+road_half(i, .05).reshape(x.shape)-ROAD
            # Over the ridge one looks across the inside of the bend, not into its bank. The summit itself stays blind for some
            # fifty metres: to see eighty it would lie three metres lower, and nobody would see Kingsmere from the lay-by.
            at_ = line_[i, 1].reshape(x.shape)
            wide = wide+np.where(right, 3.4*ease((at_-396)/12)*(1-ease((at_-440)/10)), 0)
            y = y+1024*bank(i, .05).reshape(x.shape)*np.where(right, 1, -1)*np.minimum(d, wide)
            k = 1-ease((d-wide)/np.maximum(soft, np.minimum(3*soft, abs(f.h-y)/330)))
            f.h = np.where(~(fixed & cover) & (z < NORTH), f.h+(y-f.h)*k, f.h)
            return
        reach = np.maximum(soft, np.minimum(3*soft, abs(f.h-y)/330))               # cuttings and banks no steeper than one in three
        k = 1-ease((d-half)/reach)
        free = ~(fixed & cover) & (z < NORTH)
        f.h = np.where(free, f.h+(y-f.h)*k, f.h)

    c = curve('a37', .5)
    at = lambda p, line='a37': int(np.argmin(np.hypot(*(curve(line, .5)-p).T)))
    n = len(c)
    f.road = profile(f.h, 'a37', {0: 768, 8: 768, at(BRIDGE): 330, at((22.7, 462)): 1700, n-4: 3024, n-3: 3024, n-2: 3024, n-1: 3024}, 46, 100)
    for name, pad, extra in (('mill', MILL, 1.5), ('barn', BARN, 2.5), ('light', LIGHT, 2.5), ('post', POST, 3), ('farm', FARM, 3), ('corner', CORNER, 2), ('sands', SANDS, 1.5)):
        pts = shapely.points(x.ravel(), z.ravel())
        dist = shapely.distance(pad, pts).reshape(x.shape)
        level = PADS[name][1]
        if level is None:
            level = float(np.median(f.h[dist == 0]))
            if name == 'mill':
                level = float(bed(-24.))+620
        PAD[name] = 4*256 if name == 'post' else round(level/256)*256           # whole steps: the old floors of a house fit them
        k = 1-ease((dist-extra)/9)
        free = ~(fixed & cover)
        f.h = np.where(free, f.h+(PAD[name]+slope(name, x, z)-f.h)*k, f.h)
    press('a37', f.road, ROAD+VERGE, 7.)
    ends = {'coast': {0: f.road[at(LANES['coast'][2][0])], -1: PAD['sands']}, 'slip': {}, 'farm': {0: f.road[at(LANES['farm'][2][0])], -1: PAD['farm']},
            'mill': {0: PAD['farm'], -1: PAD['mill']}, 'orchard': {0: f.road[at((29.1, 251))], -1: PAD['barn']},
            'light': {0: f.road[at((110.6, 344))], -1: PAD['light']}, 'ridge': {0: f.road[at((23, 459.6))], -1: PAD['post']},
            'lychgate': {0: f.road[at((92.6, 101))], -1: LYCH[0]}, 'green': {0: f.road[at((91.4, 126))], -1: 0}, 'church': {0: 0}, 'west': {0: 20, -1: f.road[at((89.8, 90))]+0}, 'cliff': {}}
    for name in ('coast', 'farm', 'mill', 'orchard', 'light', 'ridge'):
        f.lanes[name] = profile(f.h, name, ends[name], 26, 135)
        press(name, f.lanes[name], LANES[name][0]+.5, 4.)
    press('a37', f.road, ROAD+VERGE, 3.)                                          # the lanes end at its edge
    # The windmill's yard keeps the slope its house was built into, whatever the track did to it.
    k = 1-ease((shapely.distance(POST, shapely.points(x.ravel(), z.ravel())).reshape(x.shape)-.2)/1.8)
    f.h = np.where(~(fixed & cover), f.h+(PAD['post']+slope('post', x, z)-f.h)*k, f.h)
    # The turning place lies as high as the road beside it, all across.
    d = shapely.distance(TURN.convex_hull, shapely.points(x.ravel(), z.ravel())).reshape(x.shape)
    beside = f.road[along('a37', x, z)[1]//2].reshape(x.shape)
    f.h = np.where(~(fixed & cover) & (d < 6), f.h+(beside-f.h)*(1-ease((d-.6)/5)), f.h)
    press('a37', f.road, ROAD+VERGE, 1.)
    # The brook in its bed, and the bridge over it.
    d, i = along('brook', x, z)
    d, bx = d.reshape(x.shape), curve('brook', .25)[i, 0].reshape(x.shape)
    water = bed(bx)
    half = np.interp(bx, [-112, -20, 90, 150, 166], [1., 1.5, 2., 2.6, 4.5])
    free = ~(fixed & cover)
    cut = water-70-210*ease((half-d)/1.2)                                          # knee deep in the middle
    k = 1-ease((d-half)/2.6)
    f.h = np.where(free, np.minimum(f.h, f.h+(cut-f.h)*k), f.h)
    f.water = water
    f.wet = d-half
    deck = cKDTree(c).query(np.stack([x.ravel(), z.ravel()], 1))
    dd, ii = deck[0].reshape(x.shape), deck[1].reshape(x.shape)
    on = (dd < ROAD+.75) & (abs(z-BRIDGE[1]) < 9)
    f.h = np.where(on, f.road[ii], f.h)
    # South of the sands the land runs out under the sea.
    out = x-shore_x(z)
    k = ease((out+9)/9)*((z > 127.9) & (z < 156))
    shelf = SEA-np.clip(out, -9, 9)*np.where(out > 0, 170, 60)
    f.h = np.where(free & (out > -9), np.minimum(f.h, f.h+(shelf-f.h)*k), f.h)
    # The last blocks before the town: the verge comes up to the height of the kerbs that begin there, the road does not.
    d, i = along('a37', x, z)
    off = d.reshape(x.shape)-road_half(i).reshape(x.shape)
    f.h = np.where((z > 478) & (z < NORTH) & (off < 9), f.h+KERB*ease((z-479)/8.5)*ease((off+.02)/.4)*(1-ease((off-3)/6)), f.h)
    for name in ('lychgate', 'green', 'church', 'west'):
        f.lanes[name] = profile(f.h, name, ends[name], 12, 230)
    # A road is a kerb below HGHT. Water has no street there at all. Keep the shared
    # top corner at the wall, then follow the submerged apron from the first wet post.
    surf = edge['F'][:, 0]
    wet = (surf & 7) == 6
    if not np.array_equal(wet, np.arange(len(surf)) >= (WALL_X+180)*4):
        raise ValueError('Check where the sea wall meets the country')
    row = (NORTH-Z0)*SUB
    f.h[:, row] = ev-KERB*((surf[((ex+180)*4).astype(int)] & 8) != 0)
    off = ex > WALL_X
    f.h[off, row:] = seabed(edge, ex[off])[:, None]
    return f


PAD = {}
