"""The top of the hill behind the house: the last slope, the wall of rock, the great doors, the passage; the country and the sea below.

Metres; 0 0 0 is the middle of the doors' threshold, x east, y up, z north, the same directions and the same place as the level's gateway
(laras_home/mountain.py: x = (X-161280)/434, y = (-19456-Y)/434, z = (Z-34816)/434). Everything here is modelled by numbers; the carvings are ours.
"""
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage

M = 434.
OX, OY, OZ = 161280., -19456., 34816.
DOOR_W, DOOR_H, LEAN = 1536/M, 3072/M, 300/M           # half the opening at the floor, its height, how far the jambs lean in: the level's own
LINTEL = DOOR_H, DOOR_H+1100/M                         # from .. to
FRIEZE = LINTEL[1]+640/M
FACE = 6.84                                            # half the dressed front
EYE = 4.53, 8.49                                       # the wolf's eye, x and y
LINTEL_Z = .72                                         # the lintel's front
SEA = (-2560-22016)/M
SHADE = {}                                             # number of corners -> how open each lies (what carvings have in their grounds)
SLAB = 6.75, 8.55                                      # the leaning slab's two sides at its top


ART = os.environ.get('TRR_FILM_ART', 'build/film_art').split(';')


SIDE = 1024


def picture(name, mode='RGB', size=(1024, 1024)):
    """an ordered picture, or None while it is not there"""
    for p in (os.path.join(d, name+e) for d in ART for e in ('.png', '.jpg')):
        if os.path.exists(p):
            return np.asarray(Image.open(p).convert(mode).resize(size, 3), np.float32)/255
    return None


# ------------------------------------------------------------------------------------------------------------------ noise
def _lattice(ix, iz, seed):
    h = (ix.astype(np.int64)*374761393+iz.astype(np.int64)*668265263+seed*982451653) & 0xFFFFFFFF
    h = ((h ^ (h >> 13))*1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF)/32767.5-1


def noise(x, z, seed=0):
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
    ix, iz = np.floor(x), np.floor(z)
    fx, fz = x-ix, z-iz
    fx, fz = fx*fx*fx*(fx*(fx*6-15)+10), fz*fz*fz*(fz*(fz*6-15)+10)
    a, b = _lattice(ix, iz, seed), _lattice(ix+1, iz, seed)
    c, d = _lattice(ix, iz+1, seed), _lattice(ix+1, iz+1, seed)
    return (a+(b-a)*fx)*(1-fz)+(c+(d-c)*fx)*fz


def fbm(x, z, seed=0, octaves=4, gain=.5):
    out, a, total = 0., 1., 0.
    for k in range(octaves):
        out = out+a*noise(np.asarray(x, float)*2**k, np.asarray(z, float)*2**k, seed+k*17)
        total += a
        a *= gain
    return out/total


def ridged(x, z, seed=0, octaves=5):
    out, a, w, total = 0., 1., 1., 0.
    for k in range(octaves):
        n = (1-np.abs(noise(np.asarray(x, float)*2**k, np.asarray(z, float)*2**k, seed+k*31)))**2
        out = out+a*n*w
        w = np.clip(n*1.6, 0, 1)
        total += a
        a *= .5
    return out/total


def facets(x, y, sx, sy, seed):
    """rock that breaks in faces: every cell a plane of its own height and tilt, -1..1"""
    x, y = np.broadcast_arrays(np.asarray(x, float)/sx, np.asarray(y, float)/sy)
    ix, iy = np.floor(x), np.floor(y)
    best, out = np.full(x.shape, 9e9), np.zeros(x.shape)
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            i, j = ix+a, iy+b
            px, py = i+.5+.45*_lattice(i, j, seed), j+.5+.45*_lattice(i, j, seed+1)
            d = (x-px)**2+(y-py)**2
            h = .75*_lattice(i, j, seed+2)+.75*_lattice(i, j, seed+3)*(x-px)+.75*_lattice(i, j, seed+4)*(y-py)
            near = d < best
            out = np.where(near, h, out)
            best = np.where(near, d, best)
    return out


def step(a, b, x):
    t = np.clip((np.asarray(x, float)-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


# ------------------------------------------------------------------------------------------------------------------ the snow
def bare(x, z):
    """the ground without its small forms: forecourt, the slope that comes up to it, the steep side under the parapet"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
    up = np.where(z < 40, -(np.maximum(z-9.4, 0))*.5, -15.3-(z-40)*.28)
    up = up+.35*np.exp(-((z-9.4)/2.2)**2)*0-.0
    side = -np.maximum(z-11.2, 0)*.82-1.1*step(10.9, 12.4, z)
    side = np.where(z > 40, side-(z-40)*.2, side)
    west = step(4.5, 13.5, x+.12*np.maximum(z-10, 0))
    y = side*(1-west)+up*west
    y = y-.030*np.maximum(x-19.5, 0)**1.75*step(8.5, 13, z)            # the eastern edge rounds off and falls to the sea
    y = np.where(x > 20, y-.10*np.maximum(x-22.5, 0)**1.5*(1-step(8.5, 13, z)), y)
    return y


_LAND = {}


def land(x, z):
    """the hill's flanks and the country below as the level has them (peak_land.npz: the country's field, decimetres, cut out round the hill)"""
    if not _LAND:
        f = np.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'peak_land.npz'))
        _LAND.update(h=f['dm'].astype(np.float32)/10, x=float(f['x0']), z=float(f['z0']), s=float(f['step']))
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
    q = ndimage.map_coordinates(_LAND['h'], [((x-_LAND['x'])/_LAND['s']).ravel(), ((z-_LAND['z'])/_LAND['s']).ravel()], order=1, mode='nearest')
    return q.reshape(x.shape)


def green(x, z, y):
    """where the snow of the hill ends: True on the meadows below"""
    return y < -29+5*fbm(np.asarray(x, float)/14., np.asarray(z, float)/14., 140, 3)


def snow(x, z):
    y = bare(x, z)
    b = step(33, 55, np.hypot(np.asarray(x, float)-2, np.asarray(z, float)-9))
    y = y*(1-b)+(land(x, z)+1.4*fbm(np.asarray(x, float)/9., np.asarray(z, float)/9., 7, 3))*b
    near = 1-step(60, 90, np.hypot(x, z))
    y = y+.16*fbm(x/5.5, z/4.2, 5, 3)*near*step(0, 2.2, z)
    # what the wind has carved: long low ripples across it, sharper on the lee side
    s = (x*.86+z*.5)/.62+1.3*fbm(x/2.1, z/2.1, 9, 2)
    r = (s-np.floor(s))
    y = y+.032*np.where(r < .72, r/.72, (1-r)/.28)*(.35+.65*step(-.2, .5, fbm(x/7., z/7., 12, 2)))*near
    # drifts: against the rock, highest beside the jambs, swept clean before the doors; against the parapet
    wall = np.exp(-np.maximum(z, 0)/.95)
    open_ = 1-step(2.6, 4.1, np.abs(x))
    peaks = 1.05*np.exp(-((np.abs(x)-4.7)/1.25)**2)+.38+.3*fbm(x/2.7, 0*x, 21, 2)
    y = y+wall*(peaks*(1-open_)+.05*open_)*(np.abs(z) < 12)
    y = y+.62*np.exp(-((z-9.2)/1.1)**2)*(1-step(11.6, 13.2, x))*(.75+.5*fbm(x/3.1, 0*x, 23, 2))
    return np.where(z < 0, np.minimum(y, .03), y)


# ------------------------------------------------------------------------------------------------------------------ the rock
def rock_out(x, y):
    """how far the wall comes out to the north at x along it and y up it"""
    wx, wy = x+.9*fbm(x/3.3, y/3.3, 38, 2), y+.7*fbm(x/3.1, y/2.7, 39, 2)
    big = 2.3*fbm(x/10.5+3.1, y/8.2, 40, 2)+1.15*facets(wx, wy, 6.2, 3.9, 41)+.42*facets(wx+3, wy, 2.4, 1.25, 43)
    ledge = np.floor(y/2.7+.55*fbm(x/9., y/5., 47, 2))
    strata = .34*noise(ledge*.731, x/6.5, 49)+.10*noise(ledge*1.7, x/1.7, 50)
    small = .16*fbm(x/1.15, y/.85, 52, 3)
    back = -.055*y-1.9*step(13.0, 15.0, y)-.42*np.maximum(y-14, 0)-.9*np.maximum(x-20.5, 0)**1.35-.06*np.maximum(-x-22, 0)
    out = big+strata+small+back+.45
    frame = (1-step(FACE-.15, FACE+1.5, np.abs(x)))*(1-step(FRIEZE-.05, FRIEZE+1.2, y))
    return out*(1-frame)+(-.32+.03*small)*frame


def grid(nu, nv):
    k = np.arange(nu*nv).reshape(nu, nv)
    a, b, c, d = k[:-1, :-1].ravel(), k[1:, :-1].ravel(), k[1:, 1:].ravel(), k[:-1, 1:].ravel()
    return np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, d], 1)])


def toward(V, F, d):
    """a sheet turned so that its outside looks along d (setkit: x right, y up, z away is left-handed, the outside is minus the right-hand rule)"""
    a, b, c = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
    n = -np.cross(b-a, c-a).sum(0)
    return F if n @ np.asarray(d, float) >= 0 else F[:, ::-1]


def away(V, F, middle):
    """every face by itself looks away from the middle"""
    a, b, c = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
    turn = (-np.cross(b-a, c-a)*((a+b+c)/3-middle)).sum(1) < 0
    F = F.copy()
    F[turn] = F[turn][:, ::-1]
    return F


def cliff(x0=-46., x1=34., y1=54., st=.25):
    x, y = np.arange(x0, x1+st/2, st), np.arange(-3, y1+st/2, st)
    X, Y = np.meshgrid(x, y, indexing='ij')
    V = np.stack([X, Y, rock_out(X, Y)], -1).reshape(-1, 3)
    F = grid(len(x), len(y))
    c = V[F].mean(1)                                   # the doorway stays open
    lean = LEAN*np.clip(c[:, 1]/DOOR_H, 0, 1)
    hole = (np.abs(c[:, 0]) < DOOR_W-lean+.5) & (c[:, 1] < DOOR_H+.3)
    return V, toward(V, F[~hole], (0, 0, 1))


def crags(x0, z0, x1, z1, st, seed=70):
    """the massif over the doors and the walls of the gorge in the east, seen from the slope: plateaus with fluted sides, peaks on their backs"""
    x, z = np.arange(x0, x1+st/2, st), np.arange(z0, z1+st/2, st)
    X, Z = np.meshgrid(x, z, indexing='ij')
    wx, wz = X+16*fbm(X/52., Z/52., seed+1, 3), Z+16*fbm(X/52.+9, Z/52., seed+2, 3)
    m = fbm(wx/86., wz/86., seed, 3)+.085*ridged(X/9.5, Z/9.5, seed+3, 3)+.07*fbm(X/21., Z/21., seed+4, 2)
    here = np.hypot((X-16)/1.0, (Z-24)/1.15)            # the slope stands free: a gorge all round it
    m = m-.75*(1-step(30, 74, here))+.34*step(95, 190, X)
    wall = 0.
    for k, (a, w) in enumerate(((.00, .22), (.045, .20), (.085, .20), (.15, .16), (.24, .22))):      # ledge over ledge, each with a rim of its own: snow lies on them
        wall = wall+w*step(a, a+.030+.05*(k == 4), m+.060*fbm(X/15., Z/15., seed+20+k, 3))
    top = 24+34*fbm(X/70., Z/70., seed+6, 2)+58*ridged(wx/58., wz/58., seed+7, 5)**1.4+4*fbm(X/7., Z/7., seed+8, 3)
    H = -62+(top+62)*wall+5*fbm(X/13., Z/13., seed+9, 3)
    back = step(-14, -30, Z)*step(-150, -70, X)*(1-step(20, 48, X))     # over the doors: always rock, never in front of the wall
    H = np.maximum(H, (30+44*ridged(X/44., Z/44., seed+11, 5)+.35*np.minimum(-Z, 90)+62)*back-62)
    front = step(-26, -10, Z)*(1-step(30, 52, X))
    H = np.where(front > 0, np.minimum(H, 46*(1-front)-62*front), H)
    west = (X < 6) & (Z > -8)
    return x, z, np.where(west | (here < 34), -64., H)


# ------------------------------------------------------------------------------------------------------------------ carvings
def _stroke(d, pts, w, fill):
    d.line(pts, fill=fill, width=w, joint='curve')
    for p in pts:
        d.ellipse([p[0]-w/2, p[1]-w/2, p[0]+w/2, p[1]+w/2], fill=fill)


def _arc(cx, cy, r, a0, a1, n=24):
    a = np.radians(np.linspace(a0, a1, n))
    return [(cx+r*np.cos(t), cy+r*np.sin(t)) for t in a]


def wolf(d, x, y, s, left=True):
    """a head in profile: long jaw with square teeth, laid-back ears, a ring for the eye, the ruff in steps. (x, y): the eye"""
    k = -1 if left else 1
    q = lambda pts: [(x+k*a*s, y+b*s) for a, b in pts]
    d.polygon(q([(-1.35, 1.05), (-1.45, .35), (-1.15, -.35), (-1.30, -1.05), (-.72, -.78), (-.30, -1.0), (.05, -.62), (.62, -.45), (1.20, -.12), (1.86, .02),
                 (2.02, .26), (1.86, .44), (.62, .52), (.34, .74), (.80, .92), (1.62, .80), (1.72, .98), (1.38, 1.12), (.40, 1.16), (-.30, 1.12)]), fill=255)
    for a in (.72, 1.02, 1.32, 1.62):
        d.rectangle([*np.minimum(q([(a, .50)])[0], q([(a+.15, .72)])[0]), *np.maximum(q([(a, .50)])[0], q([(a+.15, .72)])[0])], fill=255)
    for i in range(4):                                  # the ruff
        _stroke(d, q([(-1.12+.23*i, -.52+.05*i), (-1.22+.23*i, .20), (-1.05+.23*i, .92)])[:3], int(.065*s), 0)
    _stroke(d, q([(1.62, .10), (1.80, .14)]), int(.09*s), 0)
    for r, f in ((.46, 0), (.38, 255), (.24, 0), (.205, 255)):
        d.ellipse([x-r*s, y-r*s, x+r*s, y+r*s], fill=f)


def hare(d, x, y, s, left=True):
    k = -1 if left else 1
    q = lambda pts: [(x+k*a*s, y+b*s) for a, b in pts]
    d.polygon(q([(-1.5, .10), (-1.2, -.42), (-.5, -.50), (.2, -.40), (.55, -.62), (-.45, -1.05), (-.35, -1.18), (.75, -.86), (1.08, -.66), (1.30, -.40), (1.22, -.22), (.78, -.10),
                 (.62, .12), (1.45, .55), (1.40, .70), (.30, .32), (-.45, .30), (-1.0, .52), (-1.75, .92), (-1.86, .78), (-1.30, .38)]), fill=255)
    d.ellipse([*np.array(q([(.98, -.50)])[0])-.07*s, *np.array(q([(.98, -.50)])[0])+.07*s], fill=0)
    _stroke(d, _arc(*q([(-.82, -.02)])[0], .24*s, 0, 340), int(.06*s), 0)


def owl(d, x, y, s):
    d.polygon([(x+a*s, y+b*s) for a, b in ((-.78, -.95), (-.42, -.78), (0, -.86), (.42, -.78), (.78, -.95), (.86, -.2), (.70, .62), (.32, 1.05), (-.32, 1.05), (-.70, .62), (-.86, -.2))], fill=255)
    for a in (-.36, .36):
        for r, f in ((.32, 0), (.25, 255), (.12, 0)):
            d.ellipse([x+(a-r)*s, y+(-.36-r)*s, x+(a+r)*s, y+(-.36+r)*s], fill=f)
    d.polygon([(x-.09*s, y-.18*s), (x+.09*s, y-.18*s), (x, y+.10*s)], fill=0)
    for i in range(3):
        for a in range(-2+i % 2, 3):
            _stroke(d, _arc(x+a*.24*s, y+(.28+.22*i)*s, .10*s, 0, 180, 8), int(.045*s), 0)


def fret(d, x0, x1, y, h, w):
    """a border of steps, up and down like a hill"""
    n = max(1, round((x1-x0)/(h*2.4)))
    p = (x1-x0)/n
    for i in range(n):
        a = x0+i*p
        _stroke(d, [(a, y+h), (a+.25*p, y+h), (a+.25*p, y+h/2), (a+.4*p, y+h/2), (a+.4*p, y), (a+.65*p, y), (a+.65*p, y+h/2), (a+.8*p, y+h/2), (a+.8*p, y+h), (a+p, y+h)], w, 255)


def lintel_picture(px=80):
    """height of the lintel's front, 0..1; px a metre; left in the picture is east, as one sees it from the forecourt"""
    w, h = int(2*6.14*px), int((LINTEL[1]-LINTEL[0])*px)
    q = picture('relief_lintel', 'L', (w, h))
    if q is not None:                                   # the drawing that was ordered: wolves, hares and the owl white on grey
        q = np.clip((q-.56)/.36, 0, 1)
        return ndimage.gaussian_filter(q, .020*px)*(.86+.14*ndimage.gaussian_filter(q, .10*px))
    im = Image.new('L', (w, h), 0)
    d = ImageDraw.Draw(im)
    X = lambda x: (6.14-x)*px
    Y = lambda y: (LINTEL[1]-y)*px
    wolf(d, X(EYE[0]), Y(EYE[1]), .62*px, left=False)
    hare(d, X(1.55), Y(8.30), .60*px, left=False)
    owl(d, X(-.55), Y(8.30), .80*px)
    hare(d, X(-2.45), Y(8.30), .60*px, left=True)
    wolf(d, X(-4.75), Y(8.32), .62*px, left=True)
    fret(d, .12*px, w-.12*px, .10*px, .17*px, max(2, int(.05*px)))
    fret(d, .12*px, w-.12*px, h-.29*px, .17*px, max(2, int(.05*px)))
    a = np.asarray(im.filter(ImageFilter.GaussianBlur(.022*px)), float)/255
    return a


def carved(q, px, origin, right, up, out, depth, cells, dive=.03, seed=0, part=None, base=.005, wear=.30):
    """heights (rows from above, px a metre) cut out of a dressed face: the ground keeps the tone of the stone, only the angle between figure and ground is a little
    darker; at its edge the piece goes under the face it stands on, so nothing shows where it ends. -> corners, faces, openness, directions of the corners (they agree where two pieces meet)"""
    h, w = (np.array(q.shape)-1)/px
    dark = np.clip(ndimage.gaussian_filter(q, .035*px)-q, 0, 1)
    nu, nv = int(np.ceil(w/cells))+1, int(np.ceil(h/cells))+1
    a, b = part or (0, w)                                          # only from here to there along it
    nu = int(np.ceil((b-a)/cells))+1
    du, dv = (b-a)/(nu-1), h/(nv-1)
    u, v = np.meshgrid(a+du*np.arange(-1, nu+1), dv*np.arange(-1, nv+1), indexing='ij')        # a row more on each side, for the directions
    at = [(h-v)*px, u*px]
    z = ndimage.map_coordinates(q, at, order=1, mode='nearest')
    n = fbm(u*1.7+seed, v*1.7, 90+seed, 4)
    edge = np.minimum(np.minimum(u, w-u), np.minimum(v, h-v))
    z = z*depth*(1-wear*step(.10, .55, n))+.004*fbm(u*7+seed, v*7, 95+seed, 3)
    z = z*step(-.02, .06, edge)+base-(dive+base)*(1-step(0, .10, edge))
    o, r, t, n_ = (np.asarray(k, float) for k in (origin, right, up, out))
    G = o+u[..., None]*r+v[..., None]*t+z[..., None]*n_
    N = np.cross(G[2:, 1:-1]-G[:-2, 1:-1], G[1:-1, 2:]-G[1:-1, :-2])
    N /= np.linalg.norm(N, axis=-1, keepdims=True)
    N *= np.sign((N*n_).sum(-1, keepdims=True).mean())
    inner = (slice(1, -1), slice(1, -1))
    V = G[inner].reshape(-1, 3)
    return V, toward(V, grid(nu, nv), out), (1-.75*ndimage.map_coordinates(dark, at, order=1, mode='nearest'))[inner].ravel(), N.reshape(-1, 3)


def relief(a, size, origin, right, up, out, depth, px, cells=.035, wear=.25, seed=0):
    """a picture of heights as a carved panel: origin = its lower left corner as one looks at it"""
    w, h = size
    nu, nv = int(w/cells)+1, int(h/cells)+1
    u, v = np.meshgrid(np.linspace(0, w, nu), np.linspace(0, h, nv), indexing='ij')
    z = ndimage.map_coordinates(a, [np.clip((h-v)*px, 0, a.shape[0]-1), np.clip(u*px, 0, a.shape[1]-1)], order=1)
    n = fbm(u*1.9+seed, v*1.9, 90+seed, 4)
    z = z*depth*(1-wear*step(.05, .5, n))+.018*fbm(u*5+seed, v*5, 95+seed, 3)
    o, r, t, n_ = (np.asarray(q, float) for q in (origin, right, up, out))
    V = o+u[..., None]*r+v[..., None]*t+z[..., None]*n_
    V = V.reshape(-1, 3)
    SHADE[len(V)] = (.34+.66*np.clip(z/max(depth, 1e-6), 0, 1)**.7).ravel()
    return V, toward(V, grid(nu, nv), out)


def box(x0, y0, z0, x1, y1, z1, lean0=0., lean1=0., chip=.0, cells=.25, seed=0):
    """a block whose left and right sides may lean (metres at the top); its edges are worn"""
    P = []
    F = []
    n = 0
    for ax in range(3):
        for side in (0, 1):
            a, b = [i for i in range(3) if i != ax]
            size = (x1-x0, y1-y0, z1-z0)
            nu, nv = (max(1, int(np.ceil(size[i]/cells))) for i in (a, b))
            u, v = np.meshgrid(np.linspace(0, 1, nu+1), np.linspace(0, 1, nv+1), indexing='ij')
            q = np.zeros(u.shape+(3,))
            q[..., ax], q[..., a], q[..., b] = side, u, v
            P.append(q.reshape(-1, 3))
            d = np.zeros(3)
            d[ax] = 2*side-1
            F.append(toward(P[-1], grid(nu+1, nv+1), d)+n)
            n += len(P[-1])
    q = np.concatenate(P)
    lo, hi = np.array([x0, y0, z0]), np.array([x1, y1, z1])
    V = lo+q*(hi-lo)
    V[:, 0] += (lean0*(1-q[:, 0])+lean1*q[:, 0])*q[:, 1]
    if chip:
        e = np.sort(np.minimum(q, 1-q)*(hi-lo), 1)[:, 1]       # how far from an edge
        k = chip*(np.exp(-e/.12)*(.6+.8*np.abs(fbm(V[:, 0]*1.7+V[:, 2], V[:, 1]*1.7+seed, 60+seed, 3))))
        V = V+(((lo+hi)/2+[0, 0, 0])-V)/np.maximum(np.linalg.norm((lo+hi)/2-V, axis=1, keepdims=True), 1e-6)*k[:, None]
    return V, np.concatenate(F)


def leaf(side, open_=0.):
    """one leaf of the doors in the place of the set; side +1 east, -1 west; open_ 0 shut .. 1 along the wall of the passage. Its hinge is the jamb's foot; it leans with it."""
    px = 60
    w, h = DOOR_W, DOOR_H
    im = Image.new('L', (int(w*px), int(h*px)), 0)
    d = ImageDraw.Draw(im)
    W, H = im.size
    k = side > 0
    inner = LEAN*px                                     # what the lean takes away at the top on the hinge's side
    cx = W*.5+(inner*.45 if k else -inner*.45)
    owl_y, s = H*.20, W*.27
    for r, f in ((1.30, 255), (1.16, 0)):               # a disc: the moon on one, the sun on the other
        d.ellipse([cx-r*s, owl_y-r*s, cx+r*s, owl_y+r*s], fill=f)
    if k:
        d.ellipse([cx-.9*s, owl_y-.9*s, cx+.9*s, owl_y+.9*s], fill=255)
        d.ellipse([cx-.35*s, owl_y-1.05*s, cx+1.25*s, owl_y+.62*s], fill=0)
    else:
        for i in range(12):
            a = i*np.pi/6
            _stroke(d, [(cx+.62*s*np.cos(a), owl_y+.62*s*np.sin(a)), (cx+1.0*s*np.cos(a), owl_y+1.0*s*np.sin(a))], int(.10*s), 255)
        d.ellipse([cx-.44*s, owl_y-.44*s, cx+.44*s, owl_y+.44*s], fill=255)
    hare(d, cx, H*.47, W*.20, left=not k)
    wolf(d, cx+(-1 if k else 1)*W*.02, H*.68, W*.185, left=not k)
    fret(d, W*.10, W*.90, H*.845, H*.028, int(W*.02))
    a = np.asarray(im.filter(ImageFilter.GaussianBlur(1.4)), float)/255
    art = picture('relief_leaf', 'L', (W, H)) if k else picture('relief_leaf_west', 'L', (W, H))
    if art is None and not k and picture('relief_leaf', 'L', (W, H)) is not None:
        art = picture('relief_leaf', 'L', (W, H))[:, ::-1]
    if art is not None:
        a = ndimage.gaussian_filter(np.clip((art-.62)/.24, 0, 1), 1.1)
    cells = .045
    nu, nv = int(w/cells)+1, int(h/cells)+1
    u, v = np.meshgrid(np.linspace(0, 1, nu), np.linspace(0, 1, nv), indexing='ij')
    pic = ndimage.map_coordinates(a, [(1-v)*(H-1), (1-u if k else u)*0+(u if k else u)*(W-1)], order=1)
    # u goes from the viewer's left to his right; the hinge is left on the east leaf, right on the west one
    lean = LEAN*v
    left = (w-lean) if k else 0*v+.004
    right = 0*v+.004 if k else -(w-lean)
    x = left+(right-left)*u if k else -.004+(right+.004)*u
    y = v*(h+.08)-.06
    rough = .10*fbm(x*.8+7*side, y*.8, 80, 4)+.05*ridged(x*.5, y*.5+3*side, 84, 4)
    edge = np.minimum(np.minimum(u, 1-u)*w, np.minimum(v, 1-v)*h)
    z = -.30+rough*step(0, .3, edge)+pic*.16*(1-.25*step(0, .5, fbm(x*1.3, y*1.3, 88, 3)))-.10*np.exp(-edge/.07)
    SHADE[2*nu*nv] = np.concatenate([(.34+.66*np.clip(pic, 0, 1)**.7*step(0, .1, edge)).ravel(), np.ones(nu*nv)])
    front = np.stack([x, y, z], -1)
    back = np.stack([x, y, 0*x-.78+.06*fbm(x, y, 89, 3)], -1)
    G = grid(nu, nv)
    rim = np.concatenate([np.arange(nv), np.arange(1, nu)*nv+nv-1, (nu-1)*nv+np.arange(nv-2, -1, -1), np.arange(nu-2, 0, -1)*nv])
    n = nu*nv
    r2 = np.roll(rim, -1)
    V = np.concatenate([front.reshape(-1, 3), back.reshape(-1, 3)])
    F = np.concatenate([toward(V, G, (0, 0, 1)), toward(V, G+n, (0, 0, -1)),
                        away(V, np.concatenate([np.stack([rim, r2, r2+n], 1), np.stack([rim, r2+n, rim+n], 1)]), V.mean(0))])
    return swing(V, side, open_), F


def swing(V, side, open_):
    """turned about the hinge, which leans as the jamb does"""
    a = -np.radians(88.*open_)*side                    # inwards
    foot = np.array([side*DOOR_W, 0, -.54])
    ax = np.array([-side*LEAN, DOOR_H, 0.])
    ax /= np.linalg.norm(ax)
    q = V-foot
    c, s = np.cos(a), np.sin(a)
    return foot+q*c+np.cross(ax, q)*s+ax*(q@ax)[:, None]*(1-c)


def passage(length=29.):
    """floor, walls, vault from the threshold to the south"""
    V, F, n = [], [], 0
    w0, w1, h = DOOR_W, DOOR_W-LEAN, DOOR_H
    prof = [(-w0, 0.), (-w1, h), (w1, h), (w0, 0.), (-w0, 0.)]
    for (xa, ya), (xb, yb) in zip(prof, prof[1:]):
        L = np.hypot(xb-xa, yb-ya)
        nu, nv = int(L/.3)+1, int(length/.3)+1
        u, v = np.meshgrid(np.linspace(0, 1, nu), np.linspace(0, -length, nv), indexing='ij')
        P = np.stack([xa+(xb-xa)*u, ya+(yb-ya)*u, v], -1)
        nrm = np.array([yb-ya, -(xb-xa), 0])/L
        floor = ya == yb == 0
        e = np.minimum(u, 1-u)*L
        blocks = np.floor(v/1.35+.5*np.floor(u*L/1.2))
        r = (.05 if floor else .16)*fbm(P[..., 2]*.9+xa*3, u*L*.9+3*ya, 100, 4)+(0 if floor else .07)*noise(blocks*.77, np.floor(u*L/1.2)*1.3, 104)
        P = P+nrm*(r*step(0, .3, e)*step(0, .4, -v))[..., None]
        V.append(P.reshape(-1, 3))
        F.append(toward(V[-1], grid(nu, nv), nrm)+n)
        n += len(V[-1])
    return np.concatenate(V), np.concatenate(F)


def slab(side, down=1.):
    """the great slab that leans against the front beside the doors. The one in the west has broken in the middle. -> rock, snow on its back"""
    x0, x1 = SLAB
    top, foot = np.array([0, 9.55, .55]), np.array([1.25, -.6, 6.2])
    n, m = 70, 26
    T, U = np.meshgrid(np.linspace(0, 1, n+1)*down+(1-down), np.linspace(0, 1, m), indexing='ij')
    wide = 1+.45*T
    edge = .28*fbm(T*6+3*side, 0*T, 111, 3)*np.where(U < .5, 1-2*U, 2*U-1)
    x = x0+(x1-x0)*((U-.5)*wide+.5)+foot[0]*T+edge
    P = np.stack([x, top[1]+(foot[1]-top[1])*T, top[2]+(foot[2]-top[2])*T], -1)
    nrm = np.array([0, foot[2]-top[2], top[1]-foot[1]])/np.hypot(foot[2]-top[2], top[1]-foot[1])
    e = np.minimum(U, 1-U)*(x1-x0)*wide
    rough = .16*facets(x, T*11, .8, 1.1, 112)+.05*fbm(x*2, T*22, 113, 3)
    a = P+nrm*(rough-.16*np.exp(-e/.10))[..., None]
    lie = .13+.10*fbm(T*7, U*2.2+side, 114, 3)+.10*np.sin(np.pi*U)
    lie = lie*step(.02, .30, e+.10*fbm(T*17, U*3, 115, 2))-.10*(1-step(0, .22, e))
    b = P+nrm*(lie+.02)[..., None]
    under = P-nrm*(.85+.25*fbm(x, T*8, 116, 3))[..., None]
    V = np.concatenate([a.reshape(-1, 3), under.reshape(-1, 3)])
    k = len(V)//2
    G = grid(n+1, m)
    rim = np.concatenate([np.arange(m), np.arange(1, n+1)*m+m-1, n*m+np.arange(m-2, -1, -1), np.arange(n-1, 0, -1)*m])
    r2 = np.roll(rim, -1)
    F = np.concatenate([toward(V, G, nrm), toward(V, G+k, -nrm), away(V, np.concatenate([np.stack([rim, r2, r2+k], 1), np.stack([rim, r2+k, rim+k], 1)]), V.mean(0))])
    S = b.reshape(-1, 3)
    FS = toward(S, G, nrm)
    V[:, 0] *= side
    S[:, 0] *= side
    return (V, F if side > 0 else F[:, ::-1]), (S, FS if side > 0 else FS[:, ::-1])


def parapet():
    """the copy of the Great Wall as far as it has got: a breast-high wall along the edge, snowed in, gaps where bricks are still to come"""
    V, F, n = [], [], 0
    x = -22.
    i = 0
    while x < 12.6:
        for b in ((x, .0, 9.7, x+2.2, .78, 10.5), (x+.15, .78, 9.72, x+1.35, 1.34, 10.48)):
            if b[1] > 0 and i in (6, 7, 11):
                continue
            p, f = box(*b, chip=.05, cells=.3, seed=i)
            V.append(p)
            F.append(f+n)
            n += len(p)
        x += 2.22
        i += 1
    return np.concatenate(V), np.concatenate(F)


# ------------------------------------------------------------------------------------------------------------------ what lies below
def meadows():
    """the green country in two finenesses, without what the snow or the hill covers"""
    out = []
    for name, x0, x1, z0, z1, st, inner in (('near', -150, 138, -60, 236, 2.4, None), ('far', -416, 138, -66, 1076, 9.6, (-150, 138, -60, 236))):
        x, z = np.arange(x0, x1+.01, st), np.arange(z0, z1+.01, st)
        X, Z = np.meshgrid(x, z, indexing='ij')
        Y = snow(X, Z) if name == 'near' else land(X, Z)
        V = np.stack([X, Y, Z], -1).reshape(-1, 3)
        F = toward(V, grid(len(x), len(z)), (0, 1, 0))
        c = V[F].mean(1)
        own = (np.abs(c[:, 0]) < 66) & (c[:, 2] > -1.5) & (c[:, 2] < 66)
        keep = (V[F][:, :, 1].max(1) > SEA-.5) & ~((c[:, 2] < 2) & (c[:, 0] > -75) & (c[:, 0] < 60))
        if inner:
            keep &= ~((c[:, 0] > inner[0]) & (c[:, 0] < inner[1]) & (c[:, 2] > inner[2]) & (c[:, 2] < inner[3]))
        g = green(c[:, 0], c[:, 2], c[:, 1])
        keep &= ~own | g
        out.append((name, V, F[keep], g[keep]))
    return out


def dressed_picture():
    """hewn stone, colour and height"""
    q = picture('dressed')
    if q is None:
        return cloth_of_rock(1024, 20, (.31, .30, .28), (.34, .27, .20), .15)
    g = q.mean(-1)
    return q, np.clip(.5+(g-ndimage.gaussian_filter(g, 80, mode='wrap'))*2.0, 0, 1)


def cloth_of_rock(n, seed, base, warm, strata=0.):
    """a stand-in by numbers: colour and height, tiling"""
    from setkit import tiling
    a, b, c = tiling(n, seed, 2.2), tiling(n, seed+1, 1.4, low=6), tiling(n, seed+2, 2.6, stretch=(1, 5))
    h = .5+.13*a+.09*b+strata*.2*c
    k = np.clip(.5+.5*tiling(n, seed+3, 2.4), 0, 1)[..., None]
    col = (np.asarray(base)*(1-k*.45)+np.asarray(warm)*k*.45)*(1+.16*a+.12*b)[..., None]
    return np.clip(col, 0, 1), np.clip(h, 0, 1)


def crag_picture(n=1024):
    """a rock wall from afar, 60 m to the picture: blue-grey, snow in the gullies and on the ledges; the ordered one if it is there"""
    q = picture('crag_far')
    if q is not None:
        g = q.mean(-1)
        return q, np.clip(.5+(ndimage.gaussian_filter(g, 40, mode='wrap')-g)*1.6, 0, 1)
    from setkit import tiling
    rib = tiling(n, 60, 1.9, low=2, stretch=(4.5, 1))   # ribs from top to bottom
    band = tiling(n, 61, 2.0, low=3, stretch=(1, 5))    # beds across
    fine = tiling(n, 62, 1.2, low=12)
    h = rib+.55*band+.35*fine
    snow_ = np.clip((-.9*rib+.35*np.roll(band, 7, 0)-.35*band+.45*tiling(n, 63, 2.3)-.75)*2.2, 0, 1)
    col = np.array([.20, .225, .27])*(1+.30*fine+.22*band-.18*rib)[..., None]
    col = np.clip(col, .03, 1)*(1-snow_[..., None])+np.array([.83, .87, .94])*snow_[..., None]
    return np.clip(col, 0, 1), np.clip(.5+.17*h+.12*snow_, 0, 1)


def pictures(n=1024):
    """snow and rock, colour and height of each"""
    snow_c = picture('snow_wind')
    if snow_c is None:
        from setkit import tiling
        a, b = tiling(n, 1, 2.4, low=3), tiling(n, 2, 1., low=60)
        r = tiling(n, 3, 2.6, low=4, stretch=(1, 4))
        snow_h = np.clip(.5+.16*a+.12*r+.03*b, 0, 1)
        snow_c = np.clip(np.array([.86, .89, .94])*(1+.035*a+.02*b)[..., None], 0, 1)
    else:
        g = snow_c.mean(-1)
        snow_h = np.clip(.5+(g-ndimage.gaussian_filter(g, 60, mode='wrap'))*2.2, 0, 1)
    q = picture('cliff')
    if q is None:
        return (snow_c, snow_h, *cloth_of_rock(n, 10, (.23, .22, .21), (.30, .23, .17), .6))
    g = q.mean(-1)
    return snow_c, snow_h, q, np.clip(.5+(g-ndimage.gaussian_filter(g, 80, mode='wrap'))*2.0, 0, 1)


def grounds(S):
    """the materials, once: the pictures ordered for the film, or numbers in their place"""
    from setkit import VEIL
    snow_c, snow_h, rock_c, rock_h = pictures()
    dress_c, dress_h = dressed_picture()
    S.ground_material('snow', dict(colour=snow_c, high=snow_h, rough=.62, relief=.05), dict(colour=np.clip(snow_c*.5+.46, 0, 1), high=snow_h*.4+.3, rough=.55, relief=.02),
                      dict(colour=rock_c, high=rock_h, rough=.85, relief=.12), metres=3.4, flags=VEIL)
    S.material('snowed', colour=snow_c, high=snow_h, rough=.6, relief=.04, metres=3.4, flags=VEIL)
    S.material('cliff', colour=rock_c, high=rock_h, rough=.86, relief=.22, metres=6.5)
    crag_c, crag_h = crag_picture()
    S.material('crag', colour=crag_c, high=crag_h, rough=.8, relief=2.6, metres=60.)
    S.material('dressed', colour=dress_c, high=dress_h, rough=.82, relief=.05, metres=3.2)


def parts():
    """name -> (corners, faces, material), everything but the ground"""
    out = {'cliff': (*cliff(), 'cliff')}
    a = lintel_picture()
    out['lintel_front'] = (*relief(a, (12.28, LINTEL[1]-LINTEL[0]), (6.14, LINTEL[0], .72), (-1, 0, 0), (0, 1, 0), (0, 0, 1), .11, 80), 'dressed')
    V, F, m = out['lintel_front']
    c = V[F].mean(1)
    out['lintel_front'] = (V, F[np.hypot(c[:, 0]-EYE[0], c[:, 1]-EYE[1]) > .175], m)
    out['lintel'] = (*box(-6.14, LINTEL[0], -.4, 6.14, LINTEL[1], .70, chip=.03, seed=3), 'dressed')
    out['frieze'] = (*box(-6.75, LINTEL[1], -1.2, 6.75, FRIEZE, .12, chip=.05, seed=4), 'dressed')
    for s in (1, -1):
        V, F = box(DOOR_W+.02, -.3, -.5, 5.55, DOOR_H, .53, lean0=-LEAN, lean1=-.45, chip=.05, seed=6+s)
        V[:, 0] *= s
        w = 'e' if s > 0 else 'w'
        out['jamb'+w] = (V, F if s > 0 else F[:, ::-1], 'dressed')
        r, q = slab(s, 1. if s > 0 else .52)
        out['slab'+w] = (*r, 'cliff')
        out['slabsnow'+w] = (*q, 'snowed')
    out['passage'] = (*passage(), 'dressed')
    out['parapet'] = (*parapet(), 'dressed')
    return out


def build(S):
    real = hasattr(S, 'terrain')
    open_ = lambda x, z: (np.abs(x) < DOOR_W+.4) & (z < 0)
    if real:
        grounds(S)

        def mix(x, z, y, up):
            steep = step(.16, .34, 1-up)
            return step(-.1, .5, fbm(x/6., z/6., 130, 3))*(1-steep), steep
        S.terrain(lambda x, z: np.where(np.asarray(z) < -1.4, -3., snow(x, z)), [(12, .06), (30, .15), (66, .6)], 'snow', mix, at=(0, 0),
                  hole=lambda x, z: open_(x, z) | (z < -1.5) | green(x, z, snow(x, z)))
        for name, V, F, g in meadows():
            k = V[F].mean(1)
            shore = k[:, 1] < SEA+4
            S.mesh('land_'+name, V, F, material=['grass' if a and not b else 'gravel' if b else 'snowed' for a, b in zip(g, shore)], smooth_=60)
            S.put('land_'+name, 0, 0, 0)
        q = np.linspace(-2300, 2300, 47)
        X, Z = np.meshgrid(q, q, indexing='ij')
        V = np.stack([X, 0*X+SEA, Z], -1).reshape(-1, 3)
        S.mesh('sea', V, toward(V, grid(47, 47), (0, 1, 0)), material='water')
        S.put('sea', 0, 0, 0)
    else:
        x, z = np.arange(-46, 64.01, .3), np.arange(-1.5, 64.01, .3)
        X, Z = np.meshgrid(x, z, indexing='ij')
        S.ground(snow(X, Z), x[0], z[0], .3, 'snow', hole=open_(X, Z))
    x, z, H = crags(-140, -140, 300, 190, 2.0)
    for name, (V, F, m) in parts().items():
        S.mesh(name, V, F, material=m if real or name != 'passage' else 'dressed_dark', ao=SHADE.get(len(V)))
        if real:
            S.put(name, 0, 0, 0)
    X, Z = np.meshgrid(x, z, indexing='ij')
    V = np.stack([X, H, Z], -1).reshape(-1, 3)
    F = toward(V, grid(len(x), len(z)), (0, 1, 0))
    F = F[(V[F][:, :, 1] > SEA-3).any(1)]
    S.mesh('crags', V, F, material='crag')
    if real:
        S.put('crags', 0, 0, 0)
        S.sky(hour=9.5, cloud=.45, wind=.8, day=356)
        S.mark('ledge', 3.5, LINTEL[1], .5, 200)
        S.mark('end', 0, 0, -5, 180)
