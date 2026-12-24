"""The mountain the caves are in. The old hill was a wall of rock with the sea behind it on both sides; from the forecourt one looked
past the doors at the horizon. This lays one body over it: a tooth in the west, a saddle over the doors, the summit a little east of them,
a ridge to the south-east that breaks off into the sea, and a flank that comes down beside the track. The open view is in the north and west.

field() is the shape, metres over the threshold (gate.py's zero) at blocks x, z. The level carries it up to TOP: its corners are 16 bit
and end 30.7 m over the threshold. What stands higher, and the crags over the doors, is drawn by the films' set (laras_home/films/sets/
home_gate.py) on the same field; there the body lies UNDER metres below it."""
from functools import lru_cache

import numpy as np

import trg

M, S = 434., 1024
OY, SEA = -19456., -56.6
STEP = 1/8
X0, X1, Z0, Z1 = 139.75, 177.75, 18.25, 57.75
TOP, UNDER = 29., .6
THEIRS = 151., 170.                                                              # between these the set draws the north face

# (x, z, metres)
# (from the drive of the house the western shoulder must not hide the summit)
CREST = [[(140, 26.2, 9.6), (141.5, 25.6, 12), (143.2, 25, 14.5), (145.5, 25.6, 17.5), (148, 26, 22.5), (151, 26.8, 30), (153.5, 27, 34.5), (155.2, 26.9, 28.5),
          (157.2, 26.4, 25.5), (158.8, 25.6, 33), (160.5, 24.5, 46), (162.4, 23.9, 40.5), (165, 23.1, 33.5), (167.6, 22.2, 26), (169.8, 21.4, 17), (171.6, 20.8, 5)],
         [(160.5, 24.5, 46), (163, 26.4, 38), (165.8, 28.6, 31.5), (168.4, 31, 26.5), (170.2, 33.6, 21.5), (171, 37, 16), (171.1, 40.5, 11), (170.8, 44, 6), (170.7, 47.5, 1.5),
          (170.4, 51, -4.5), (170, 54, -12), (169.6, 56, -21)],
         [(162, 39.6, .1), (161.8, 40.3, .9), (162, 41.3, .4), (161.5, 42.2, 1.6), (161.7, 43, -.2), (162, 43.8, -1.9), (161.6, 44.8, -1.6), (161.5, 45.6, -2.6), (161.9, 46.3, -5.2),
          (161.8, 47.2, -5), (161.4, 48.1, -5.3), (161.5, 49, -7.9), (161.2, 49.9, -10.6), (161, 50.6, -14.2)]]           # the rib between the track and the gorge
RIB_WEST = [-1.3, -2.6, -3.9, -5.2, -6.7, -8.2, -10, -11.7, -13.5, -15.2, -15.3, -15.3, -15.8, -16.3, -16.3, -16.3, -16.1, -15.8, -16.1, -16.4, -16.8, -17.1, -19.8, -22.4]      # x 157, z 39.5 to 51 by halves
RIB_SOUTH = [-1.3, -1.3, -1.2, -1.3, -1.4, -1.3, -1.2, -1.4, -1.6, -.8, 0, -.9, -1.77]                       # z 39.5, x 157 to 163 by halves
WEST = [9, 9.5, 9.7, 10.4, 9.7, 10.9, 9.8, 8, 7, 9.6, 10, 7.3, 8, 7.8, 6.3, 3.5]                                         # the old ground on x 140, z 18 to 33
NORTH = [3.5, 2.2, 2.4, 4, 4.9, 5.9, 6.8, 6.4, 5.]                                                            # on z 33, x 140 to 148
SOUTH = [8.6, 9.7, 10.2, 10.5, 11.2, 13, 14.9, 15.7, 14.5, 12.7, 10.8, 12.2, 12.4, 11.7, 13.6, 15.7, 17.2, 17.4, 17, 15.8, 14.4, 14.1, 15.2, 14.3, 12.4, 10.5, 8.4, 6, 3.4, .5, -2.8, -5.2, -8.6, -58, -60.6, -61.2, -61.5, -61.5, -61.5]   # on z 18.5, from x 140
FOOT = [-24.8, -25.6, -29.2, -34.2, -39.2, -43.5, -48.9, -53.4, -57, -59.8, -60.6, -61.2, -61.4, -61.5]                    # on z 57, from x 165


def track(z):
    """the floor of the track's last leg"""
    return -1.18*np.clip(np.asarray(z, float)-38, 0, 13)


def _noise(x, z, seed, first, octaves, gain=.55, y=0.):
    r = np.random.default_rng(seed)
    out = 0.
    for k in range(octaves):
        for _ in range(4):
            a, b = r.uniform(0, 6.3), r.uniform(-.8, .8)
            f = 2*np.pi/(first*.52**k)*r.uniform(.8, 1.25)
            out = out+np.sin(((x*np.cos(a)+z*np.sin(a))+y*b)*f+r.uniform(0, 6.3))*gain**k
    return out/3.6


def _inside(x, z):
    """What the mountain covers: behind the set's wall, and the flank east of forecourt and track."""
    back = (z <= 33.3) & (x > 148) | (z <= 33) & (x <= 148)
    flank = (x >= 167) & (z <= 38) | (x >= 166) & (z > 38) & (z <= 54) | (x >= 167) & (z > 54)
    return (x >= 140) & (x <= 177.5) & (z >= 18.5) & (z <= 57.5) & (back | flank) | _rib(x, z)


def _rib(x, z):
    return (x >= 157) & (x <= 163) & (z >= 39.5) & (z <= 51)


def _edge(x, z):
    """its height where it leaves the ground: metres, the ground of the old level"""
    grid = np.arange
    h = np.full(np.shape(x), np.nan)
    def put(k, v):
        h[k] = np.broadcast_to(v, h.shape)[k]
    e = 1e-6
    put(abs(x-177.5) < e, np.interp(z, [18, 50, 57.5], [-61.5, -61.5, -61.6]))
    put(abs(z-57.5) < e, np.interp(x, grid(165, 179), FOOT)-1.5)
    put((abs(x-167) < e) & (z >= 54), np.interp(z, [54, 54.6, 56, 57.5], [-13.4, -17.5, -24.4, -31.]))
    put((abs(x-166) < e) & (z >= 38) & (z <= 54), track(z)+.05)
    put((abs(z-54) < e) & (x >= 166) & (x <= 167), np.interp(x, [166, 166.4, 167], [-15.3, -13.6, -13.2]))
    put((abs(z-38) < e) & (x >= 166) & (x <= 167), np.interp(x, [166, 166.5, 167], [.05, 1.4, 1.5]))
    put((abs(x-167) < e) & (z >= 33.3) & (z <= 38), np.interp(z, [33.3, 33.7, 34.2, 38], [10.5, 5., 1.2, 1.3]))
    put((abs(z-33.25) < .06) & (x >= 148) & (x <= 167), np.interp(x, [148, 151, 151.4, 167], [6, 8, 10.3, 10.3]))
    put((abs(z-33) < e) & (x <= 148), np.interp(x, grid(140, 149), NORTH))
    put(abs(x-140) < e, np.interp(z, grid(18, 34), WEST))
    put(abs(z-18.5) < e, np.interp(x, grid(140, 179), SOUTH))
    rib = _rib(x, z)
    put(rib & (abs(x-157) < e), np.interp(z, 39.5+.5*grid(24), RIB_WEST))
    put(rib & (abs(z-39.5) < e), np.interp(x, 157+.5*grid(13), RIB_SOUTH))
    put(rib & (abs(z-51) < e), -22.4+1.18*(x-157))
    put(rib & (abs(x-163) < e), track(z)+.03)
    return h


@lru_cache(1)
def _grid():
    from scipy import sparse
    from scipy.sparse.linalg import spsolve
    gx, gz = np.arange(X0, X1+1e-9, STEP), np.arange(Z0, Z1+1e-9, STEP)
    X, Z = np.meshgrid(gx, gz, indexing='ij')
    inside = _inside(X, Z)
    n = np.zeros(inside.shape, int)
    for a in (-1, 1):                                                              # the rim: inside, with a neighbour that is not
        for ax in (0, 1):
            n += np.roll(inside, a, ax)
    rim = inside & (n < 4)
    fixed = np.where(rim, _edge(X, Z), np.nan)
    lost = rim & np.isnan(fixed)
    if lost.any():                                                                 # corners of the outline: from the next one that is known
        from scipy.spatial import cKDTree
        k = rim & ~lost
        fixed[lost] = fixed[k][cKDTree(np.c_[X[k], Z[k]]).query(np.c_[X[lost], Z[lost]])[1]]
    lip = inside & (abs(Z-33) < 1e-6) & (X > 151.2) & (X < 167.6)                       # as high as the set's upper edge, just behind it
    fixed[lip] = 12.2
    foot = inside & (abs(X-166.5) < 1e-6) & (Z > 38.6) & (Z < 53.6)                      # snow over the masonry beside the track
    fixed[foot] = track(Z[foot])+2.3+.25*_noise(Z[foot], 0, 5, 5., 2)
    for line in CREST:
        P = np.array(line, float)
        for a, b in zip(P, P[1:]):
            t = np.linspace(0, 1, 80)[:, None]
            p = a+(b-a)*t
            i, j = np.rint((p[:, 0]-X0)/STEP).astype(int), np.rint((p[:, 1]-Z0)/STEP).astype(int)
            ok = inside[i, j] & ~rim[i, j]
            fixed[i[ok], j[ok]] = p[ok, 2]
    free = inside & np.isnan(fixed)
    num = np.full(inside.shape, -1)
    num[free] = np.arange(free.sum())
    i, j = np.nonzero(free)
    rows, cols, rhs = [np.arange(len(i))], [np.arange(len(i))], np.zeros(len(i))
    vals = [np.full(len(i), 4.)]
    for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        q = num[i+a, j+b]
        k = q >= 0
        rows.append(np.nonzero(k)[0]); cols.append(q[k]); vals.append(np.full(k.sum(), -1.))
        rhs[~k] += fixed[i[~k]+a, j[~k]+b]
    A = sparse.csc_matrix((np.concatenate(vals), (np.concatenate(rows), np.concatenate(cols))))
    H = fixed.copy()
    H[free] = spsolve(A, rhs)
    from scipy.ndimage import distance_transform_edt
    away = distance_transform_edt(inside & ~rim & ~lip & ~foot)*STEP
    w = np.clip(away/2.2, 0, 1)
    H += w*w*(3-2*w)*1.9*_noise(X, Z, 11, 7.5, 3)
    H[~inside] = np.nan
    return gx, gz, H, away


PALE, EDGE, PATH, TURF, STONE_FACE, HEDGE = 292, 1138, 1004, 1008, 1011, 1049             # object textures of the old picture: snow and gravel under snow
SHEET, PALE_AT, EDGE_AT = 51, (0, 128), (72, 128)                                   # are ours, on two places nobody used and on the empty part of the last page


def old_tiles(level):
    """Snow for the classic picture, and gravel running out under it: 64 x 64 each, painted here in the level's own colours. (Its palest flat
    picture, 1569, came out mint green on the screen.)"""
    from scipy.ndimage import gaussian_filter
    pal = np.frombuffer(bytes(level.palette)[:768], 'u1').reshape(-1, 3).astype(float)*4
    r = np.random.default_rng(1996)

    def grain(size):
        a = gaussian_filter(r.standard_normal((64, 64)), size, mode='wrap')
        return a/a.std()

    def lay(want, few):
        """the nearest of a few colours, the rest handed on to the next dots, round the edges as well"""
        few, out, spill = np.array(few), np.zeros((64, 64), 'u1'), np.zeros((64, 64, 3))
        for _ in range(2):                                                            # the first round only finds what comes over the edge
            carry, spill = spill, np.zeros((64, 64, 3))
            for y in range(64):
                for x in range(64):
                    v = want[y, x]+carry[y, x]
                    out[y, x] = few[((pal[few]-v)**2).sum(1).argmin()]
                    e = (v-pal[out[y, x]])*.94/16
                    for dy, dx, w in ((0, 1, 7), (1, -1, 3), (1, 0, 5), (1, 1, 1)):
                        (spill if y+dy > 63 else carry)[(y+dy) % 64, (x+dx) % 64] += e*w
        return out
    soft = grain(5)*3.2+grain(1.5)*3.5+grain(.6)*3.
    snow = lay(np.array([217.5, 217.5, 223.])+soft[..., None], (181, 177, 123))
    stones = np.array([139, 137, 142, 108, 73, 110, 140, 107, 172, 138, 141, 72])
    x = np.arange(64)[None]
    gravel = r.choice(stones, (64, 64), p=np.array([20, 14, 13, 13, 11, 10, 9, 8, 5, 5, 4, 4])/116)
    twin = r.random((64, 64)) < .35                                                     # some stones are two dots long
    gravel = np.where(twin, np.roll(gravel, 1, 0), gravel)
    line = x/63+.13*grain(6)+.07*grain(2)+.04*grain(.7)                                 # over a half: snow. It lies towards the picture's right
    edge = np.where(line > .5, snow, gravel).astype('u1')
    edge[:, 62:], edge[:, :2] = snow[:, 62:], gravel[:, :2]
    page = np.frombuffer(bytes(level.tiles8[SHEET]), 'u1').reshape(256, 256).copy()
    for tile, (u, v), ot in ((snow, PALE_AT, PALE), (edge, EDGE_AT, EDGE)):
        around = np.s_[v-2:v+66, max(u-2, 0):u+66]
        assert (page[around] == page[0, 255]).all() or not page[around].any(), 'the page is not empty there'
        page[around] = np.pad(tile, 2, mode='edge')[:, 2 if u < 2 else 0:]
        level.objtex[ot] = [0, SHEET, [(1, u, 1, v), (255, u+63, 1, v), (255, u+63, 255, v+63), (1, u, 255, v+63)]]
    level.tiles8[SHEET] = page.tobytes()
    used = {f[-1] & 0xfff for q in level.rooms for f in (*q.quads, *q.tris)}
    assert not used & {PALE, EDGE}, 'somebody uses these pictures'
    return pal[snow].mean((0, 1)), pal[gravel].mean((0, 1))


def _old_ground(land):
    """-> the lowest rock, snow or turf of the old hill that stays, at a corner of blocks (higher ones lie on the wall's towers): (metres, picture) or nothing"""
    from meshes import REC
    ids, heap, P, X = np.array([0]+list(land.hd['ids'])+[0]*8), land.heap, [], []
    for r in STONE:
        q = land.level.rooms[r]
        T = np.concatenate([heap.ix[a[5]:a[5]+a[6]] for a in REC.iter_unpack(land.hd['rooms'][r]['r44']) if a[0] == 0 and a[6]]).reshape(-1, 3)
        tex = ids[heap.layer[T[:, 0]]]
        p = heap.pos[T].astype(float)+[q.x, 0, q.z]
        k = np.isin(tex, (64, 66, 72, 73, ROCK, 1189, 1190, 3041)) & (p[..., 0].min(1) < 179*S) & (p[..., 0].max(1) > 137*S) & (p[..., 2].max(1) > 16*S) & (p[..., 2].min(1) < 58*S)
        k[k] = ~gone(r, p[k], np.where(tex[k] == ROCK, 72, tex[k]))
        P.append(p[k]); X.append(tex[k])
    P, X = np.concatenate(P), np.concatenate(X)
    x, z, y = P[..., 0]/S, P[..., 2]/S, (OY-P[..., 1])/M
    d = (z[:, 1]-z[:, 2])*(x[:, 0]-x[:, 2])+(x[:, 2]-x[:, 1])*(z[:, 0]-z[:, 2])
    k = abs(d) > 1e-7
    x, z, y, d, X = x[k], z[k], y[k], d[k], X[k]

    def at(u, v):
        a = ((z[:, 1]-z[:, 2])*(u-x[:, 2])+(x[:, 2]-x[:, 1])*(v-z[:, 2]))/d
        b = ((z[:, 2]-z[:, 0])*(u-x[:, 2])+(x[:, 0]-x[:, 2])*(v-z[:, 2]))/d
        k = np.nonzero((a > -1e-6) & (b > -1e-6) & (a+b < 1+1e-6))[0]
        if not len(k):
            return None
        h = a[k]*y[k, 0]+b[k]*y[k, 1]+(1-a[k]-b[k])*y[k, 2]
        return float(h.min()), int(X[k[h.argmin()]])
    return at


def classic(land):
    """The ground of the classic picture (F1) on this hill, a face a block, from the new mountain: the old hill's faces keep what still
    stands there (track, forecourt, passage, the walls of the way) and lie on the new ground elsewhere; what had no faces gets some, down
    to the sea, and where two blocks meet at different heights there is a wall. The game takes from these faces where the weather's snow
    may lie; their pictures have no relief of their own, so that they pull at no rock of the modern picture."""
    from scipy.spatial import cKDTree
    print('hill: 1996 snow, mean colour', old_tiles(land.level)[0].round(1))
    new = {**surface(corners=True), **surface(True, corners=True)}
    for x in range(152, 168):                                                     # up to the old cliff's edge over the gateway: no slit
        new[x, 33] = max(new.get((x, 33), 0), 13.4)
    for z in range(34, 39):                                                       # she stands level up to the edge; the bank begins behind it
        new[167, z] = 0.
    mid, white = land.hill
    tree, old = cKDTree(mid[:, [0, 2]]), _old_ground(land)

    def picture(x, z):
        return PALE if white[tree.query([x+.5, z+.5], k=9)[1]].mean() > .5 else STONE_FACE

    def light(c, ot):
        """c: the face's four corners (blocks, metres, blocks)"""
        c = np.array(c, float)*[S/M, 1, S/M]
        n = np.cross(c[2]-c[0], c[3]-c[1])
        n = n/max(np.linalg.norm(n), 1e-9)
        n = -n if n[1] < 0 else n
        sun = min(max(0., float(n@[.533, .71, -.466]))/.71, 1.25)
        return int({PALE: 5500, STONE_FACE: 5600}.get(ot, 4900)-{PALE: 1550, STONE_FACE: 1500}.get(ot, 700)*sun)

    body, count, floors, walls = {90: [], 91: []}, {}, {}, set()                      # faces: [(x, y, z, light)]*4 in level units, picture, whether lit by its slope
    more, face = {87: [], 88: [], 89: []}, {}                                        # the paths below keep their faces and only get the sides

    def lay(r, x, z, y, ot, lit=None):
        """a block of ground; y: metres of (x, z+1), (x+1, z+1), (x+1, z), (x, z); lit: their lights, or the slope gives them"""
        c = [(x, y[0], z+1), (x+1, y[1], z+1), (x+1, y[2], z), (x, y[3], z)]
        p = [(a*S, OY-M*h, b*S, i) for (a, h, b), i in zip(c, lit or [light(c, ot)]*4)]
        body[r].append((p[2:]+p[:2] if ot == PALE and (x*7+z*13) % 5 < 2 else p, ot, lit is None))      # (some turned round: the picture comes again less loudly)
        floors[x, z] = r, dict(zip(((x, z+1), (x+1, z+1), (x+1, z), (x, z)), y))
    for r in (*more, 90, 91):
        rm = land.level.rooms[r]
        for f in rm.quads:
            p = [(rm.verts[k][0]+rm.x, rm.verts[k][1], rm.verts[k][2]+rm.z, rm.verts[k][3]) for k in f[:4]]
            xs, zs, ot = sorted({a[0] for a in p}), sorted({a[2] for a in p}), f[4]
            cell = len(xs) == 2 and len(zs) == 2 and len({(a[0], a[2]) for a in p}) == 4 and xs[1]-xs[0] == S == zs[1]-zs[0] and not (xs[0] % S or zs[0] % S)
            e, g = [np.subtract(p[2][:3], p[0][:3]), np.subtract(p[3][:3], p[1][:3])]
            up = -(e[2]*g[0]-e[0]*g[2]) < 0                                           # as rock.cpp asks it
            x, z = xs[0]//S, zs[0]//S
            y = (OY-np.mean([a[1] for a in p]))/M
            if not cell or not up or 156 <= x < 159 and z < 34 and y < 1:                 # (that is the passage's floor)
                if len(xs) == 1 or len(zs) == 1:
                    walls.add(((xs[0], zs[0]), (xs[-1], zs[-1])))
                if r in body and not ((len(xs) == 1 or len(zs) == 1) and x > 165):         # (the old wall in the east is inside the mountain)
                    body[r].append((p, ot, False))
                continue
            h = {(a[0]//S, a[2]//S): (OY-a[1])/M for a in p}
            if r not in body:
                if (x, z) not in floors:
                    floors[x, z], face[x, z] = (r, h), ot
                continue
            if all(k in new for k in h):
                if (x, z) not in floors:
                    lay(r, x, z, [new[k] for k in ((x, z+1), (x+1, z+1), (x+1, z), (x, z))], picture(x, z))
                continue
            some = any(k in new for k in h)
            if ot == PATH and y > -21.9 or ot == TURF and y > -15:                       # snow lies here in the modern picture
                ot, some = PALE, True
            h, lit = {k: new.get(k, v) for k, v in h.items()}, {(a[0]//S, a[2]//S): a[3] for a in p}
            k = [(x, z+1), (x+1, z+1), (x+1, z), (x, z)]
            lay(r, x, z, [h[a] for a in k], ot, None if some else [lit[a] for a in k])
    for x in range(155, 160):                                                     # over the gateway
        lay(91, x, 33, [13.6, 13.6, 13.4, 13.4], STONE_FACE)
    for z in range(34, 39):                                                       # the forecourt's parapet in the west
        lay(91, 148, z, [1.4]*4, STONE_FACE)
    known = {}
    for (x, z), (_, h) in floors.items():
        if x < 148 or z > 38:
            known.update(h)

    def ground(x, z):
        k = x, z
        if k in new or k in known:
            return new.get(k, known.get(k)), None
        return old(x, z) or (-58., None)
    for x in range(137, 178):                                                     # the ground that was not there before
        for z in range(17, 58):
            if (x, z) in floors or 149 <= x < 167 and z > 32 and not (157 <= x < 163 and 39 <= z < 51):
                continue
            c = [ground(*k) for k in ((x, z+1), (x+1, z+1), (x+1, z), (x, z))]
            if max(a[0] for a in c) < SEA-1:
                continue
            seen = [a[1] for a in c if a[1]]
            ot = picture(x, z) if not seen else {64: PALE, 3041: TURF}.get(max(set(seen), key=seen.count), STONE_FACE)
            lay(91 if z < 47 else 90, x, z, [a[0] for a in c], ot)
    ground_of = {}
    for r, faces in body.items():
        for n, (p, ot, _) in enumerate(faces):
            if len({a[0] for a in p}) == 2 == len({a[2] for a in p}):
                ground_of[int(min(a[0] for a in p))//S, int(min(a[2] for a in p))//S] = r, n, ot
    for (x, z), (r, n, ot) in ground_of.items():                                    # where the gravel goes under the snow: no straight line
        if ot != PATH:
            continue
        for turn, (x2, z2, k) in enumerate(((x+1, z, ((x+1, z), (x+1, z+1))), (x, z-1, ((x, z), (x+1, z))), (x-1, z, ((x, z), (x, z+1))), (x, z+1, ((x, z+1), (x+1, z+1))))):
            if ground_of.get((x2, z2), (0, 0, 0))[2] == PALE and max(abs(floors[x, z][1][a]-floors[x2, z2][1][a]) for a in k) < .1:
                p, _, smooth = body[r][n]
                body[r][n] = p[turn:]+p[:turn], EDGE, smooth
                break
    for (x, z), (r, h) in list(floors.items()):                                     # the sides of what stands higher
        for x2, z2, k in ((x+1, z, ((x+1, z), (x+1, z+1))), (x, z+1, ((x, z+1), (x+1, z+1)))):
            if (x2, z2) not in floors or tuple((a*S, b*S) for a, b in k) in walls or z2 == 34 and 155 <= x < 160:      # (the gateway's own front)
                continue
            r2, h2 = floors[x2, z2]
            d = [h[a]-h2[a] for a in k]
            if max(map(abs, d)) < .05:
                continue
            home = r if r in body else r2 if r2 in body else r
            hedge = face.get((x, z) if sum(d) > 0 else (x2, z2)) == HEDGE
            for sign in (1, -1):
                t = [max(v*sign, 0) for v in d]
                if max(t) < .05:
                    continue
                low = [min(h[a], h2[a]) for a in k]
                p = [(k[0][0]*S, OY-M*(low[0]+t[0]), k[0][1]*S), (k[1][0]*S, OY-M*(low[1]+t[1]), k[1][1]*S), (k[1][0]*S, OY-M*low[1], k[1][1]*S), (k[0][0]*S, OY-M*low[0], k[0][1]*S)]
                n = np.cross(np.subtract(p[2], p[0]), np.subtract(p[3], p[1]))
                out = np.array([x2-x, 0, z2-z])*sign                                   # towards the lower block
                {**body, **more}[home].append(([(*a, 5000) for a in (p if n@out < 0 else p[::-1])], HEDGE if hedge else STONE_FACE, False))
    for r, faces in {**body, **more}.items():
        rm, mean, at = land.level.rooms[r], {}, {}
        verts, quads = (list(rm.verts), list(rm.quads)) if r in more else ([], [])
        faces = [([tuple(int(round(v)) for v in a) for a in p], ot, smooth) for p, ot, smooth in faces]
        for p, ot, smooth in faces:                                                   # neighbours of one picture share their corners' light
            for a in p if smooth else ():
                mean.setdefault((*a[:3], ot), []).append(a[3])
        for p, ot, smooth in faces:
            k = [(*a[:3], int(np.mean(mean[(*a[:3], ot)])) if smooth else a[3]) for a in p]
            for a in k:
                if a not in at:
                    at[a] = len(verts)
                    verts.append((a[0]-rm.x, a[1], a[2]-rm.z, a[3]))
            quads.append((*[at[a] for a in k], ot))
        assert len(verts) < 3900 and max(abs(v) for a in verts for v in a) < 32768, (r, len(verts))
        count[r] = len(rm.quads), len(quads)
        rm.verts, rm.quads = verts, quads
        rm.tris = rm.tris if r in more else []
        rm.vattr, rm.vlight2 = [0]*len(verts), [v[3] for v in verts]
    print('hill: faces of the classic picture, before and now', count)


def field(x, z):
    """metres over the threshold, NaN where the ground stays as it is"""
    gx, gz, H, _ = _grid()
    x, z = np.asarray(x, float), np.asarray(z, float)
    u, v = (x-X0)/STEP, (z-Z0)/STEP
    i, j = np.clip(np.floor(u+1e-9).astype(int), 0, len(gx)-2), np.clip(np.floor(v+1e-9).astype(int), 0, len(gz)-2)
    a, b = np.clip(u-i, 0, 1), np.clip(v-j, 0, 1)
    out = 0.
    for p, q, k in ((0, 0, (1-a)*(1-b)), (1, 0, a*(1-b)), (0, 1, (1-a)*b), (1, 1, a*b)):
        out = out+np.where(k > 1e-9, H[i+p, j+q], 0)*k
    return np.where((x < X0) | (x > X1) | (z < Z0) | (z > Z1), np.nan, out)


# ---------------------------------------------------------------- the body in the level
ROCK, SNOW = 6626, 64
TILES = {ROCK: 2170., SNOW: 2048.}                                                  # level units a picture covers: the rock's five metres, as on the set's wall
WALL = (1195, 1196, 1197, 1198)                                                    # ashlar, cornice, flags and slit of the Great Wall
STONE = 87, 89, 90, 91                                                           # the rooms that draw this hill
SKIN = (64, 66, 72, 73, 76, 82, 85, 1189, 1190, 3041)+WALL


def theirs(x, z, h):
    """1 where the set draws, 0 where the level's own surface is seen, with half a block between"""
    crest = np.interp(x, [150, 153.5, 157.2, 160.5, 165, 170], [26.5, 27, 26.4, 24.5, 23.1, 21.4])
    side = np.clip((x-THEIRS[0]-.4)/.6, 0, 1)*np.clip((THEIRS[1]-.4-x)/.6, 0, 1)
    face = np.clip((z-crest+.3)/.6, 0, 1)*np.clip((h-7)/1.5, 0, 1)
    return np.maximum(side*face, np.clip((h-27)/1.2, 0, 1))


def gone(i, p, tex):
    """Triangles (n, 3, 3 level units) of the old hill that the mountain swallows or that would stick out of it."""
    x, z = p[..., 0]/S, p[..., 2]/S
    cx, cz = x.mean(1), z.mean(1)
    y = (OY-p[..., 1])/M
    cy = y.mean(1)
    out = np.zeros(len(p), bool)
    if i not in (90, 91):
        return out
    floor, wall = _relaid(i, p, tex)
    out |= floor | wall
    skin = np.isin(tex, SKIN)
    gx, gz, H, away = _grid()
    u, v = np.clip(np.rint((x-X0)/STEP).astype(int), 0, len(gx)-1), np.clip(np.rint((z-Z0)/STEP).astype(int), 0, len(gz)-1)
    deep = away[u, v]*((x > X0) & (x < X1) & (z > Z0) & (z < Z1))
    within = (deep.min(1) > .2) | (deep.max(1) > .3) & (deep.min(1) > .05)
    tower = (cx > 147.8) & (cx < 151.06) & (cz > 30.8) & (cz < 34.2)
    roof = (cy > 7.7) | (cx > 166.05) | (cz > 39.4) | (cx < 147.9) & (cz > 23.1)                         # passage and tunnel lie under it
    out |= within & skin & roof & ~tower & (cy > -55)
    over = (y-field(x, z)).mean(1)                                                     # and at the rim what would stand out like battlements
    out |= (over > .3) & skin & roof & ~tower & (cy > -55)
    out |= np.isin(tex, WALL+(64,)) & (cx > 151.06) & (cx < 170.5) & (cz > 30.2) & (cz < 33.6) & (cy > 7.7)        # the wall on the ridge
    out |= (cx > 151.06) & (cx < 168.6) & (cz > 31.9) & (cz < 33.7) & (cy > 7.7) & (cy < 40)                      # the old crags on the cliff's edge: only the set stands there
    out |= np.isin(tex, WALL) & (cx > 165.9) & (cx < 173) & (cz > 30) & (cz < 40) & (cy > -30)                     # and its tower over the sea
    out |= np.isin(tex, (82, 64, 72, 73)) & (cx > 165.95) & (cx < 167.05) & (cz > 38) & (cz < 54) & (cy > -1.18*np.clip(cz-38, 0, 13)+.08)   # masonry beside the track
    return out


def _relaid(i, p, tex):
    """-> which triangles of the old hill are the floor of the track's upper half, and which the wall at its foot: both are laid anew"""
    cx, cy, cz = p[..., 0].mean(1)/S, (OY-p[..., 1].mean(1))/M, p[..., 2].mean(1)/S
    n = np.cross(p[:, 2]-p[:, 0], p[:, 1]-p[:, 0])
    flat = abs(n[:, 1]) > .8*np.linalg.norm(n, axis=1)
    way = (cx > 153) & (cx < 166) & (cz > 51) & (cz < 54) | (cx > 163) & (cx < 166) & (cz > 45.5) & (cz < 51)
    floor = flat & way & np.isin(tex, (1103, 64, 76, 85)) & (i in (90, 91))
    wall = np.isin(tex, (82, 3037)) & (cx > 155) & (cx < 167.1) & (cz > 53.95) & (cz < 55.1) & (i == 90)
    foot = np.isin(tex, WALL) & (cx > 151.2) & (cx < 163.4) & (cz > 37.9) & (cz < 39.3) & (cy < .02) & (i == 91)      # under the set's parapet, seen from the ramp
    return floor, wall | foot


def track_floor(land):
    """Gravel and snow met in steps of a quarter block; now the snow begins in one winding line. The wall at the track's foot was yellow
    brick: it is the hill's grey stone with snow on it."""
    from meshes import REC
    ids, heap, count = np.array([0]+list(land.hd['ids'])+[0]*8), land.heap, 0
    for r in (90, 91):
        q, room = land.level.rooms[r], land.mesh(r)
        T = np.concatenate([heap.ix[a[5]:a[5]+a[6]] for a in REC.iter_unpack(land.hd['rooms'][r]['r44']) if a[0] == 0 and a[6]]).reshape(-1, 3)
        tex = ids[heap.layer[T[:, 0]]]
        floor, wall = _relaid(r, heap.pos[T].astype(float)+[q.x, 0, q.z], np.where(tex == ROCK, 72, tex))
        if wall.any():
            u, k = np.unique(T[wall], return_inverse=True)
            v = heap.vertices(u)
            v['n'][:, 3] = np.where(v['n'][:, 1] < 70, land.layers[SNOW], land.layers[ROCK])
            room.add((0, 0., 0., 0., 0.), v, k.ravel())
        u, k = np.unique(T[floor], return_inverse=True)
        v = heap.vertices(u)
        P = v['p'][:, :3].astype(float)+[q.x, 0, q.z]
        A = np.c_[P[:, 0]/S, (OY-P[:, 1])/M, P[:, 2]/S, v['n'][:, :3], v['l'][:, :3], v['c'][:, :3]]
        s = lambda a: (a[:, 1]+22.2)/6+np.clip((-16.8-a[:, 1])/3, 0, 1)*(.55*_noise(a[:, 0], a[:, 2], 51, 3.2, 2)+.16*_noise(a[:, 0], a[:, 2], 52, .9, 2))
        _, first, same = np.unique(np.rint(A[:, :3]*[4096, 1024, 4096]).astype(np.int64), axis=0, return_index=True, return_inverse=True)
        A, t = A[first], same.ravel()[k.ravel()].reshape(-1, 3)
        A, t, white = _part(A, t, s(A))
        white = _weed(A[:, :3], t, white, 1.5)
        for kind, pic, per in ((True, SNOW, 2), (False, 1103, 1)):
            w = t[white == kind]
            if not len(w):
                continue
            a = A[w]                                                                   # (n, 3, 12): every triangle its own corners, on its own tile
            uv = np.stack([a[..., 0]/per, -a[..., 2]/per], -1)
            uv -= np.floor(uv.mean(1, keepdims=True))
            assert uv.min() > -1e-3 and uv.max() < 1+1e-3, (uv.min(), uv.max())
            b, x = a.reshape(-1, 12), np.zeros(3*len(w), trg.VDT)
            x['p'][:, 0], x['p'][:, 1], x['p'][:, 2] = np.rint(b[:, 0]*S-q.x), np.rint(OY-b[:, 1]*M), np.rint(b[:, 2]*S-q.z)
            x['n'][:, :3], x['n'][:, 3] = np.rint(b[:, 3:6]), land.layers[pic]
            x['l'][:, :3], x['c'][:, :3] = np.clip(np.rint(b[:, 6:9]), 0, 255), np.clip(np.rint(b[:, 9:12]), 0, 255)
            x['l'][:, 3], x['c'][:, 3] = np.rint(np.clip(uv, 0, 1).reshape(-1, 2)*255).T
            room.add((0, 0., 0., 0., 0.), x, np.arange(len(x)))
            count += len(w)
    return count


def _cut(P, N, uv):
    """One triangle on more than one tile of its picture: -> pieces (points, normals, uv 0..1)"""
    out, todo = [], [np.c_[P, N, uv]]
    for ax in (6, 7):
        done = []
        for q in todo:
            for k in range(int(np.floor(q[:, ax].min()+1e-6)), int(np.ceil(q[:, ax].max()-1e-6))):
                part = q
                for lim, sign in ((k, 1.), (k+1, -1.)):
                    if not len(part):
                        break
                    d = (part[:, ax]-lim)*sign
                    new = []
                    for a in range(len(part)):
                        b = (a+1) % len(part)
                        if d[a] >= -1e-9:
                            new.append(part[a])
                        if (d[a] > 1e-9) != (d[b] > 1e-9) and abs(d[a]-d[b]) > 1e-9 and min(d[a], d[b]) < -1e-9:
                            t = d[a]/(d[a]-d[b])
                            new.append(part[a]+(part[b]-part[a])*t)
                    part = np.array(new).reshape(-1, 8)
                if len(part) >= 3:
                    part = part.copy()
                    part[:, ax] -= k
                    part[:, 6+(13-ax-6)] += 0
                    done.append(part)
        todo = done
    return todo


def _sunlit(x, z, h):
    """how much of the sun the mountain leaves: softly, a grey day has no edges"""
    sx, up, sz = .533, .71, -.466
    out = np.ones(len(x))
    for t in np.geomspace(1.2, 60, 22):                                               # metres along the ray
        g = field(x+sx*t*M/S, z+sz*t*M/S)
        over = np.where(np.isnan(g), -99, g)-(h+up*t)
        out = np.minimum(out, 1-np.clip(over/(1+.12*t)+.15, 0, 1))
    return .30+.70*out


def surface(rib=False, corners=False):
    """-> points (blocks x, metres, blocks z), triangles, how much of each point is the set's; the mountain, or the rib on a finer net.
    corners: only {(x, z): metres} at whole blocks, before the rock is pushed sideways"""
    if rib:
        CELL, gx, gz = 1/8, np.arange(157, 163+1e-9, 1/8), np.arange(39.5, 51+1e-9, 1/8)
    else:
        CELL, gx, gz = 1/4, np.arange(140, 177.5+1e-9, 1/4), np.arange(18.5, 57.5+1e-9, 1/4)
    X, Z = np.meshgrid(gx, gz, indexing='ij')
    H = field(X, Z)
    if not rib:
        H[_rib(X, Z)] = np.nan
    ok = ~np.isnan(H)
    _, _, _, away = _grid()
    e = away[np.rint((X-X0)/STEP).astype(int), np.rint((Z-Z0)/STEP).astype(int)]
    free = np.clip(e/(.35 if rib else 1.2), 0, 1)
    H0 = np.where(ok, H, 0)
    mine = 1-theirs(X, Z, H0)
    dx, dz = np.gradient(np.where(ok, H, np.nan), CELL*S/M)
    dx, dz = np.nan_to_num(dx), np.nan_to_num(dz)
    steep = np.hypot(dx, dz)
    beside = (X > 165.9) & (X < 167.6) & (Z > 38) & (Z < 54)
    k = free*mine*np.where(beside, .25, 1)
    # Ledges: the height goes up in steps of its own, softly, the more the steeper it is.
    st = (1.45 if rib else 3.2)+(.35 if rib else .8)*_noise(X, Z, 31, 9, 2)
    lift = 1.05*_noise(X, Z, 33, 2.1, 3) if rib else .9*_noise(X, Z, 33, 6, 2)                  # no ledge runs level
    a = H0/st+lift
    f = a-np.floor(a)
    step = (np.floor(a)+np.clip((f-.42)/.58, 0, 1)**1.0)*st-lift*st
    w = k*np.clip((steep-.7)/.9, 0, 1)*(.58 if rib else .62)
    Y = H0*(1-w)+(step+.21*st)*w+k*(.22 if rib else .32)*_noise(X, Z, 35, 1.3 if rib else 2.2, 3)
    # Broken rock: pushed out and in along the slope, by a noise that knows the height.
    out = k*np.clip((steep-.9)/1.2, 0, 1)*((.34 if rib else .55)*_noise(X, Z, 37, 1.7 if rib else 2.6, 2 if rib else 3, y=Y*.42)+(.0 if rib else .18))
    if rib:
        out = np.minimum(out, np.maximum(np.minimum(162.95-X, 50.95-Z)*S/M*.8, 0))      # never out over the track
    g = np.maximum(steep, 1e-6)
    Y = np.minimum(Y-(UNDER+.8*np.exp(-((Z-33)/.7)**2))*(1-mine), TOP-.02*np.maximum(H0-TOP, 0))
    if corners:
        whole = ok & (abs(X-np.rint(X)) < 1e-6) & (abs(Z-np.rint(Z)) < 1e-6)
        return {(int(round(a)), int(round(b))): float(c) for a, b, c in zip(X[whole], Z[whole], Y[whole])}
    PX, PZ = X-dx/g*out, Z-dz/g*out
    if rib:
        PX, PZ = np.clip(PX, 157, 163), np.clip(PZ, 39.5, 51)
    P = np.stack([PX, Y, PZ], -1)
    num = np.full(ok.shape, -1)
    num[ok] = np.arange(ok.sum())
    a, b, c, d = num[:-1, :-1], num[1:, :-1], num[1:, 1:], num[:-1, 1:]
    full = (a >= 0) & (b >= 0) & (c >= 0) & (d >= 0)
    a, b, c, d = a[full], b[full], c[full], d[full]
    V = P[ok]
    turn = abs(V[a, 1]-V[c, 1]) > abs(V[b, 1]-V[d, 1])                                     # the shorter diagonal
    T = np.where(turn[:, None], np.c_[a, d, b, b, d, c], np.c_[a, c, b, a, d, c]).reshape(-1, 3)
    # A skirt at the rim, down into the ground.
    edges = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]])
    key = np.sort(edges, 1)@[len(V), 1]
    uniq, first, cnt = np.unique(key, return_index=True, return_counts=True)
    rim = edges[first[cnt == 1]]
    low = V.copy()
    low[:, 1] -= 2.2
    door = (low[:, 0] > 155) & (low[:, 0] < 160) & (low[:, 2] > 21) & (low[:, 2] < 34)
    low[door, 1] = np.maximum(low[door, 1], 7.8)                                         # the passage's ceiling is at 7.1
    T = np.concatenate([T, np.c_[rim[:, 1], rim[:, 0], rim[:, 0]+len(V)], np.c_[rim[:, 1], rim[:, 0]+len(V), rim[:, 1]+len(V)]])
    return np.concatenate([V, low]), T, np.tile(1-mine[ok], 2)


def one_stone(land):
    """What stays of the old rock on this hill wears the same stone: its own pictures were drawn block by block and came again every
    two blocks, all over a wall of a hundred metres."""
    ids, heap = np.array([0]+list(land.hd['ids'])+[0]*8), land.heap
    from meshes import REC
    def of(r):
        return np.unique(np.concatenate([heap.ix[q[5]:q[5]+q[6]] for q in REC.iter_unpack(land.hd['rooms'][r]['r44']) if q[0] == 0 and q[6]]))
    i = np.unique(np.concatenate([of(r) for r in STONE]))
    i = i[np.isin(ids[heap.layer[i]], (66, 72, 73))]
    assert not np.isin(i, np.concatenate([of(r) for r in (*range(80, 87), 88, 92, 93, 105)])).any()                 # no corner that another room draws as well
    d, new = heap.raw.view(trg._DISK), land.layers[ROCK]
    w = d['p'][i, 3].astype(np.int32)
    weight = np.where(w < 0, (-1-w) & 4095, (w+4)//8)
    heap.layer[i], d['n'][i, 3] = new, new & 255
    d['p'][i, 3] = -1-((new >> 8 << 12) | weight) if new > 255 else np.where(w < 0, weight*8, w)
    return len(i)


def _normals(W, T):
    """-> each triangle's side that is seen (y down), its length, and each corner's mean"""
    n = np.cross(W[T[:, 2]]-W[T[:, 0]], W[T[:, 1]]-W[T[:, 0]])
    smooth = np.zeros_like(W)
    for k in range(3):
        np.add.at(smooth, T[:, k], n)
    return n, np.linalg.norm(n, axis=1), smooth/np.maximum(np.linalg.norm(smooth, axis=1), 1e-9)[:, None]


def _snowline(V, T, smooth):
    """Where the snow lies: over 0 at a corner, under it on bare rock. Only broad fields: the steepness is taken from round about."""
    x, y, z = V.T
    up = -smooth[:, 1]
    e = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]])
    count = np.maximum(np.bincount(e.ravel(), minlength=len(V)), 1)
    for _ in range(3):
        up = .4*up+.6*(np.bincount(e[:, 0], up[e[:, 1]], len(V))+np.bincount(e[:, 1], up[e[:, 0]], len(V)))/count
    s = up-.60+.085*_noise(x, z, 41, 5, 2)+.03*_noise(x, z, 42, 1.3, 2)
    bank = np.clip((167.9-x)/.9, 0, 1)*((x > 165.8) & (z > 37.8) & (z < 54.3))                    # beside the track the wind has laid a bank
    s = np.maximum(s, bank*.5-.12)
    foot = np.clip((x-162.45)/.4, 0, 1)*((x < 163.1) & (z > 39.4) & (z < 51.1))                  # and at the rib's foot a drift
    s = np.maximum(s, foot*.5-.12)
    sheet = np.clip((170.9-x)/.5, 0, 1)*np.clip((z-40.6-.5*_noise(x, z, 54, 1.5, 2))/.7, 0, 1)*np.clip((46.4-z)/.3, 0, 1)*(x > 165.8)      # two faces stood alone in the
    s = np.maximum(s, sheet*.5-.12)                                                            # snow over the track, like slabs glued on
    sea = np.clip((-24-y-6*_noise(x, z, 43, 8, 2))/8, 0, 1)                                      # towards the sea it is bare
    return s-.6*sea


def _part(V, T, s):
    """Cuts the triangles along s = 0. -> corners, triangles, whether each is on the side over 0"""
    up = s > 0
    k = up[T].sum(1)
    whole = (k == 0) | (k == 3)
    out, kind, new, at = [T[whole]], [k[whole] == 3], [V], len(V)
    for lone in (1, 2):                                                             # one corner over the line, or one under it
        t = T[k == lone]
        first = (up[t] == (lone == 1)).argmax(1)
        t = t[np.arange(len(t))[:, None], (first[:, None]+[0, 1, 2]) % 3]
        a, b, c = t.T
        f, g = np.clip(s[a]/(s[a]-s[b]), .02, .98), np.clip(s[a]/(s[a]-s[c]), .02, .98)
        new += [V[a]+(V[b]-V[a])*f[:, None], V[a]+(V[c]-V[a])*g[:, None]]
        p, q = at+np.arange(len(t)), at+len(t)+np.arange(len(t))
        at += 2*len(t)
        out += [np.c_[a, p, q], np.c_[p, b, c], np.c_[p, c, q]]
        kind += [np.full(len(t), lone == 1), np.full(2*len(t), lone == 2)]
    V, T = np.concatenate(new), np.concatenate(out)
    _, first, same = np.unique(np.rint(V[:, :3]*[4096, 1024, 4096]).astype(np.int64), axis=0, return_index=True, return_inverse=True)      # neighbours cut the same edge: one corner
    return V[first], same.ravel()[T], np.concatenate(kind)


def _weed(V, T, kind, least=6.):
    """A patch of fewer square metres becomes what lies round it."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    area = _normals(np.c_[V[:, 0]*S, OY-V[:, 1]*M, V[:, 2]*S], T)[1]/2/M**2
    e = np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1)
    f = np.tile(np.arange(len(T)), 3)
    o = np.lexsort((e[:, 1], e[:, 0]))
    e, f = e[o], f[o]
    k = (e[1:] == e[:-1]).all(1) & (kind[f[1:]] == kind[f[:-1]])
    n, patch = connected_components(coo_matrix((np.ones(k.sum()), (f[1:][k], f[:-1][k])), shape=(len(T), len(T))), False)
    return kind ^ (np.bincount(patch, area, n) < least)[patch]


def build(land):
    """The body, in the rooms of the hill. -> triangles"""
    print('hill:', track_floor(land), 'triangles of the track anew,', one_stone(land), 'corners of old rock in the new stone')
    units = lambda v: np.c_[v[:, 0]*S, OY-v[:, 1]*M, v[:, 2]*S]
    bodies, at = [], 0
    for rib, least in ((False, 6.), (True, 1.5)):
        V, T, _ = surface(rib)
        V, T, white = _part(V, T, _snowline(V, T, _normals(units(V), T)[2]))
        bodies.append((V, T+at, _weed(V, T, white, least)))
        at += len(V)
    V, T, white = map(np.concatenate, zip(*bodies))
    land.hill = V[T].mean(1), white                                                      # for classic()
    W = units(V)
    n, area, smooth = _normals(W, T)
    k = area > 1
    T, white, flat = T[k], white[k], n[k]/area[k][:, None]
    tex = np.where(white, SNOW, ROCK)
    tile = np.where(white, TILES[SNOW], TILES[ROCK])[:, None]
    sun = _sunlit(V[:, 0], V[:, 2], V[:, 1]+.4)
    ax = abs(flat).argmax(1)
    N = .55*smooth[T]+.45*flat[:, None]
    N /= np.linalg.norm(N, axis=2, keepdims=True)
    C = W[T]
    axis = np.where((white | (ax == 1))[:, None], 1, ax[:, None])
    axis = np.where(white[:, None] & (-flat[:, 1:2] < .35), ax[:, None], axis)
    u = np.where(axis == 0, C[..., 2], C[..., 0])/tile
    v = np.where(axis == 1, -C[..., 2], C[..., 1])/tile
    base = np.stack([np.floor(u.min(1)+1e-6), np.floor(v.min(1)+1e-6)], 1)
    uv = np.stack([u, v], -1)-base[:, None]
    whole = uv.reshape(-1, 6).max(1) <= 1+1e-6
    pos, nrm, tuv, pic, lit = [C[whole].reshape(-1, 3)], [N[whole].reshape(-1, 3)], [uv[whole].reshape(-1, 2)], [np.repeat(tex[whole], 3)], [sun[T[whole]].ravel()]
    for i in np.nonzero(~whole)[0]:
        for q in _cut(np.c_[C[i]], N[i], uv[i]):
            for a in range(1, len(q)-1):
                f = q[[0, a, a+1]]
                if np.linalg.norm(np.cross(f[1, :3]-f[0, :3], f[2, :3]-f[0, :3])) < 40:
                    continue
                pos.append(f[:, :3]); nrm.append(f[:, 3:6]); tuv.append(f[:, 6:]); pic.append(np.full(3, tex[i])); lit.append(np.full(3, sun[T[i]].mean()))
    pos, nrm, tuv, pic, lit = map(np.concatenate, (pos, nrm, tuv, pic, lit))
    tri = np.arange(len(pos)).reshape(-1, 3)
    drift = 1+.10*_noise(pos[:, 0]/S, pos[:, 2]/S, 47, 6, 3)
    tint = np.where((pic == SNOW)[:, None], [.89, .895, .90], [.95, .95, .95])*drift[:, None]
    ao = .80+.20*np.clip(-nrm[:, 1]/np.linalg.norm(nrm, axis=1), 0, 1)
    north = pos[tri].mean(1)[:, 2] > 47*S
    for r, k in ((91, ~north), (90, north)):
        t = tri[k].ravel()
        land.mesh(r).tris(pos[t], nrm[t], tuv[t], np.arange(len(t)), pic[t], tint[t], lit[t], ao[t], amb=np.array([103., 110, 125]))
    print('hill:', len(tri), 'triangles,', int((~whole).sum()), 'cut at a tile; highest', V[:, 1].max().round(1))
    return len(tri)


def inside(x, z):
    """blocks from the rim; 0 outside"""
    gx, gz, _, away = _grid()
    i, j = np.rint((x-X0)/STEP).astype(int), np.rint((z-Z0)/STEP).astype(int)
    ok = (i >= 0) & (j >= 0) & (i < len(gx)) & (j < len(gz))
    return np.where(ok, away[np.clip(i, 0, len(gx)-1), np.clip(j, 0, len(gz)-1)], 0)


def distance(x, h, z):
    """metres from the mountain's surface"""
    from scipy.spatial import cKDTree
    gx, gz, H, _ = _grid()
    X, Z = np.meshgrid(gx, gz, indexing='ij')
    k, b = ~np.isnan(H), S/M
    return cKDTree(np.c_[X[k]*b, H[k], Z[k]*b]).query(np.c_[x*b, h, z*b])[0]


def save(path):
    gx, gz, H, away = _grid()
    np.savez_compressed(path, x=gx, z=gz, h=H.astype('f4'), edge=away.astype('f4'))


if __name__ == '__main__':
    import sys
    save(sys.argv[1])
    gx, gz, H, _ = _grid()
    print('     '+' '.join('%4d' % x for x in range(140, 178, 1)))
    for z in np.arange(57, 18, -1.):
        print('%4.0f ' % z+' '.join('  . ' if np.isnan(v) else '%4.0f' % v for v in field(np.arange(140., 178), np.full(38, z))))
    dx, dz = np.gradient(H, STEP*S/M)
    s = np.degrees(np.arctan(np.hypot(dx, dz)))
    X, Z = np.meshgrid(gx, gz, indexing='ij')
    k = (X > 152) & (X < 167) & (Z > 27) & (Z < 32.8) & ~np.isnan(s)
    print('highest', np.nanmax(H), 'slope of the north face', np.percentile(s[k], [10, 50, 90]).round(), 'holes', int((np.isnan(H) & _inside(X, Z)).sum()))
