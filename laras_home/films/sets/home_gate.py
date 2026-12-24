"""The entrance of the caves on the hill behind the house, as it stands in the game: wall of rock, dressed front with the carved lintel, the two
leaning slabs, the parapet's stones. src/home_gate.cpp draws it at its true place, in play and in the film before Caves.

Metres; 0 0 0 is the middle of the threshold = level 161280, -19456, 34816; x east, y up, z north, a block is 2.36 m. The snow under her feet, the drifts
and the collision are the level's own (laras_home/mountain.py, laras_home/shire). The leaves are models/peak_doors.py.
Everything stands a hand's breadth in front of the level's old gateway, so it covers that where it is still drawn.
"""
import importlib.util
import os

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
_s = importlib.util.spec_from_file_location('film_peak_set', os.path.join(HERE, 'peak.py'))
P = importlib.util.module_from_spec(_s)
_s.loader.exec_module(P)
SIDE = 1024
step, fbm, ridged, facets, noise = P.step, P.fbm, P.ridged, P.facets, P.noise
grid, toward, box = P.grid, P.toward, P.box
WEST, EAST, TOP = -15.1, 24.8, 12.7                     # the rock: from the cliff tower's side to the east; the ridge wall of the Great Wall stands on it
FRONT = .84                                             # the lintel's face


def out(x, y):
    """how far the rock comes out to the north; under 2 m never more than .4, for she walks there"""
    wx, wy = x+.9*fbm(x/3.3, y/3.3, 38, 2), y+.7*fbm(x/3.1, y/2.7, 39, 2)
    big = 1.7*fbm(x/9.5+3.1, y/7.2, 40, 2)+1.0*facets(wx, wy, 5.2, 3.3, 41)+.50*facets(wx+3, wy, 2.1, 1.1, 43)+.20*facets(wx, wy+5, .9, .55, 45)
    ledge = np.floor(y/2.2+.55*fbm(x/9., y/5., 47, 2))
    strata = .26*noise(ledge*.731, x/6.5, 49)+.09*noise(ledge*1.7, x/1.7, 50)
    small = .13*fbm(x/1.15, y/.85, 52, 3)
    o = .62+big+strata+small-.10*y
    low = 1-step(1.7, 3.6, y)
    near_ = .21+.115*facets(wx+3, wy, 2.1, 1.1, 43)+.07*facets(wx, wy+5, .9, .55, 45)+.06*fbm(x/.5, y/.4, 55, 3)
    o = o*(1-low)+low*np.clip(near_, .06, .40)
    o = np.maximum(o, .07-.17*y*step(6.9, 8.2, np.abs(x)))                    # before the level's old rock, which leans back
    frame = (1-step(P.FACE+.05, P.FACE+1.3, np.abs(x)))*(1-step(P.FRIEZE-.05, P.FRIEZE+.9, y))
    o = o*(1-frame)+(.06+.02*small)*frame
    o = o*(1-step(11.2, TOP, y))-(.4+.17*y)*step(11.4, TOP, y)                # its head goes back under the wall's foot
    side = step(WEST-.1, WEST+1.0, x)*(1-step(EAST-2.6, EAST-.2, x))         # one end goes into the tower, the other into the level's rock
    return o*side+(-.9-.17*y)*(1-side)


def edge(x):
    """the wall's upper edge: broken, 11.7 to 17 m, over the doors never lower than the frieze's snow"""
    e = TOP+1.1+1.5*np.sin(x*.52+1.1)+1.2*np.sin(x*.23-2.0)+1.7*facets(x, x*0+2, 3.4, 2, 331)+.7*facets(x, x*0+5, 1.25, 2, 332)
    w = 1-step(7.4, 10., np.abs(x))
    e = 14+2.4*np.tanh((e-14)/2.9)+.7*facets(x, x*0+7, .9, 2, 335)
    return np.maximum(e, 11.75)*(1-w)+(12.45+.5*fbm(x/2.1, x*0+9, 334, 3))*w


def wall(st):
    x, y = np.arange(WEST, EAST+st/2, st), np.arange(-.6, TOP+st/2, st)
    X, Y = np.meshgrid(x, y, indexing='ij')
    Z = out(X, Y)
    Y = np.where(Y < 9.2, Y, 9.2+(Y-9.2)*(edge(X)-9.2)/(TOP-9.2))
    V = np.stack([X, Y, Z], -1).reshape(-1, 3)
    F = grid(len(x), len(y))
    c = V[F].mean(1)
    lean = P.LEAN*np.clip(c[:, 1]/P.DOOR_H, 0, 1)
    F = F[~((np.abs(c[:, 0]) < P.DOOR_W-lean+.45) & (c[:, 1] < P.DOOR_H+.3))]
    return V, toward(V, F, (0, 0, 1))


def lying(V, F, lo=.50, hi=.74, seed=210):
    """how much snow lies on each corner of a rock: by how level it is"""
    a, b, c = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
    n = -np.cross(b-a, c-a)
    s = np.zeros_like(V)
    for k in range(3):
        np.add.at(s, F[:, k], n)
    up = s[:, 1]/np.maximum(np.linalg.norm(s, axis=1), 1e-9)
    w = step(lo, hi, up+.16*fbm(V[:, 0]*.9+V[:, 1]*.3, V[:, 2]*.9+V[:, 1]*.7, seed, 3))
    return np.stack([w, 0*w], 1)


def slab(side, down=1.):
    """a great slab that leans on the front beside the doors; the western one has broken in the middle -> rock, the snow on its back"""
    n, m = 64, 24
    x0, x1, dx = 6.95, 8.65, 1.62
    top, foot = np.array([9.5, .85]), np.array([-.5, 4.45])                   # height, z
    T, U = np.meshgrid(np.linspace(0, 1, n+1)*down+(1-down), np.linspace(0, 1, m), indexing='ij')
    wide = 1+.22*T
    edge = .20*fbm(T*6+3*side, 0*T, 111, 3)*np.where(U < .5, 1-2*U, 2*U-1)
    x = x0+(x1-x0)*((U-.5)*wide+.5)+dx*T+edge
    A = np.stack([x, top[0]+(foot[0]-top[0])*T, top[1]+(foot[1]-top[1])*T], -1)
    nrm = np.array([0, foot[1]-top[1], top[0]-foot[0]])
    nrm = nrm/np.linalg.norm(nrm)
    e = np.minimum(U, 1-U)*(x1-x0)*wide
    end = np.minimum(T-(1-down), 1e9)*10 if down < 1 else 9+0*T                # the break
    rough = .13*facets(x, T*11, .8, 1.1, 112)+.04*fbm(x*2, T*22, 113, 3)-.20*np.exp(-end/.25)
    a = A+nrm*(rough-.15*np.exp(-e/.10))[..., None]
    lie = .12+.09*fbm(T*7, U*2.2+side, 114, 3)+.09*np.sin(np.pi*U)
    lie = lie*step(.02, .30, e+.10*fbm(T*17, U*3, 115, 2))*step(.05, .5, end)-.10*(1-step(0, .22, e))
    b = A+nrm*(lie+.02)[..., None]
    under = A-nrm*(.72+.22*fbm(x, T*8, 116, 3))[..., None]
    V = np.concatenate([a.reshape(-1, 3), under.reshape(-1, 3)])
    k = len(V)//2
    G = grid(n+1, m)
    rim = np.concatenate([np.arange(m), np.arange(1, n+1)*m+m-1, n*m+np.arange(m-2, -1, -1), np.arange(n-1, 0, -1)*m])
    r2 = np.roll(rim, -1)
    F = np.concatenate([toward(V, G, nrm), toward(V, G+k, -nrm), P.away(V, np.concatenate([np.stack([rim, r2, r2+k], 1), np.stack([rim, r2+k, rim+k], 1)]), V.mean(0))])
    S = b.reshape(-1, 3)
    FS = toward(S, G, nrm)
    V[:, 0] *= side
    S[:, 0] *= side
    return (V, F if side > 0 else F[:, ::-1]), (S, FS if side > 0 else FS[:, ::-1])


# the door posts' animals in the picture that was ordered (rows and columns of its 1344 x 448), without its borders
ANIMALS = (932, 1274, 120, 330), (534, 866, 108, 340), (74, 456, 106, 340)          # owl, snake, stag


def jamb(side, cells=.016):
    """a door post of four blocks, each set down a little otherwise than the one below: a plain foot, and an owl, a snake and a stag, a block for each. -> the blocks; the animals, near and from afar"""
    from scipy import ndimage
    art = P.picture('relief_jamb', 'L', (448, 1344))
    h = [-.4, .56, 2.47, 4.42, P.DOOR_H]
    out, faces = [], []
    for i in range(4):
        r = np.random.default_rng(40+i+10*(side > 0))
        x0, x1 = P.DOOR_W+.03-P.LEAN*max(h[i], 0)/P.DOOR_H, 5.92-.55*max(h[i], 0)/P.DOOR_H
        y0, y1 = h[i]+.018, h[i+1]-.018
        z1 = .64+r.uniform(-.055, .045)
        dx = r.uniform(-.03, .05)
        V, F = box(x0, y0, -.45, x1+dx, y1, z1, lean0=-P.LEAN*(y1-y0)/P.DOOR_H, lean1=-.55*(y1-y0)/P.DOOR_H, chip=.075, cells=.08, seed=60+i+7*side)
        front = V[:, 2] > z1-.09
        e = np.minimum(np.minimum(V[:, 1]-y0, y1-V[:, 1]), .5)
        n = fbm(V[:, 0]*1.1+side*9, V[:, 1]*1.1+i*3, 230, 4)
        rise = .035*n-.05*step(.35, .8, ridged(V[:, 0]*.8+3*side, V[:, 1]*.8+i, 231, 3))*step(.05, .3, e)
        middle = lambda y: (x0+x1)/2-(P.LEAN+.55)/2*(y-y0)/P.DOOR_H
        if art is not None and i > 0:
            a, b, c, d = ANIMALS[i-1]
            tall = min(y1-y0-.26, 2.05)
            px = (b-a)/tall
            q = np.zeros((b-a+int(.16*px), d-c+int(.30*px)))       # with bare ground round it
            q[int(.08*px):int(.08*px)+b-a, int(.15*px):int(.15*px)+d-c] = np.clip((art[a:b, c:d]-.60)/.26, 0, 1)
            q = ndimage.gaussian_filter(q, 1.2)
            if side < 0:                                           # the stags look to the doors
                q = q[:, ::-1]
            hh, w = (np.array(q.shape)-1)/px
            low = (y0+y1)/2-hh/2
            rise = rise*step(w/2, w/2+.14, np.abs(V[:, 0]-middle(V[:, 1])))        # dressed flat where the mason had his figure
            for step_ in (cells, .05):
                W, G, ao, N = P.carved(q, px, (middle(low)*side+w/2, low, z1), (-1, 0, 0), (-side*(P.LEAN+.55)/2/P.DOOR_H, 1, 0), (0, 0, 1), .085, step_, seed=11*i+3*side, base=.005 if step_ == cells else .012)
                faces.append((W, G, ao*(.62+.38*step(0, .14, np.minimum(np.minimum(W[:, 1]-y0, y1-W[:, 1]), .5))), lying(W, G, .44, .80, 233)*[.45, 0], N))
        V[:, 2] += np.where(front, rise, 0)
        V[:, 0] *= side
        out.append((V, F if side > 0 else F[:, ::-1], .62+.38*step(0, .14, e), lying(V, F if side > 0 else F[:, ::-1], .30, .70, 233)*[.8, 0]))
    return out, faces


# The course with the wolves: on both walls of the passage, from behind the open leaf to the corner of the hall. Cut as people cut in places where the light comes from
# one side: a groove goes round every figure, and the figure stands as high as the wall. It is drawn by the light alone (a picture of heights, 4 mm a dot), the stone is flat.
WOLF = 1.032                                                        # one wolf's length, tail to the next one's nose, metres
FOUR = 4*WOLF                                                       # a picture holds four of them, and is laid by the place itself: along z, and down from y = FOUR
SUN = .62                                                           # half of the sun's place
BAND = dict(y0=1.06, h=1.24, z1=-28.20, inside=.105)
BAND['mid'] = BAND['z1']+11*WOLF+SUN                                # eleven wolves from the corner to the sun, eleven from the leaf
BAND['z0'] = BAND['mid']+SUN+11*WOLF


def gloom(z):
    """how much of the day reaches so far into the passage: the leaves' whole length still has it, at the level's own wall (7 m) it has sunk to that wall's tone, and then it goes on into black"""
    return .045+.135*step(-15., -7.05, z)+.82*step(-7.05, -3.4, z)


def figures(q):
    """a drawing (0..1, FOUR x FOUR metres, any size) as heights in metres, and how much soot lies at a place"""
    from scipy import ndimage
    n = q.shape[0]
    m = FOUR/n
    body = ndimage.grey_closing(np.pad(q, 32, mode='wrap'), size=(17, 17))[32:-32, 32:-32] > .5
    wide = np.pad(body, 64, mode='wrap')
    outside = (ndimage.distance_transform_edt(~wide)[64:-64, 64:-64])*m
    inside = (ndimage.distance_transform_edt(wide)[64:-64, 64:-64])*m
    groove = np.where(body, 0, np.clip(1-(outside-m)/.016, 0, 1))    # steep at the figure, running out into the wall
    soot = np.where(body, step(.012, .0, inside)*.6, step(.034, .013, outside))      # and what time has left in it: thick for 15 mm, thin over the edge
    lines = body*np.clip(1-q, 0, 1)*step(.004, .012, inside)         # what is drawn within it: scratched, not cut
    h = -.015*groove+body*.007*np.clip(inside/.06, 0, 1)**.7-.0035*lines
    return h, np.maximum(soot, .55*lines)


def course(which):
    """'in': four wolves on their way to the sun from the door; 'out': from the hall; 'sun'. -> colour, normals (x along the hall, y down), openness; None without the ordered picture"""
    from scipy import ndimage
    art = P.picture('relief_frieze', 'L', (1344, 224))
    if art is None:
        return None
    n = 2048                                                        # worked out twice as fine as it is kept: no steps in the grooves
    px = n/FOUR
    q = np.clip((art-.60)/.26, 0, 1)
    a = np.zeros((n, n), np.float32)
    row = lambda y: int(round((FOUR-y)*px))                         # of a height over the floor
    column = lambda z: int(round((-z/FOUR % 1)*n))
    foot = row(BAND['y0']+.27)
    if which == 'sun':
        f = q[19:181, 594:750]
        f = ndimage.zoom(f, .86*px/f.shape[0], order=1)
        top, left = row(BAND['y0']+BAND['h']/2+.02)-f.shape[0]//2, column(BAND['mid'])-f.shape[1]//2
    else:
        f = q[88:181, 6:578]
        f = ndimage.zoom(f, n/(f.shape[1]+6), order=1)
        top = foot-f.shape[0]
        if which == 'in':
            left = column(BAND['mid']+SUN)-f.shape[1]                # his nose where the sun's place begins
        else:
            f, left = f[:, ::-1], column(BAND['mid']-SUN)
    for k in range(f.shape[1]):
        a[top:top+f.shape[0], (left+k) % n] = f[:, k]
    h, dark = figures(ndimage.gaussian_filter(a, 3.2, mode='wrap'))
    y = FOUR-(np.arange(n)+.5)/px
    for at in (BAND['y0']+.14, BAND['y0']+BAND['h']-.14):            # a line below, a line above
        h = h-(.011*step(.016, .006, np.abs(y-at)))[:, None]
        dark = np.maximum(dark, step(.030, .008, np.abs(y-at))[:, None])
    c, high = P.dressed_picture()
    c, high = np.asarray(c, np.float32), np.asarray(high, np.float32)
    gx, gy = (np.roll(h, -1, 1)-np.roll(h, 1, 1))/(2*FOUR/n), (np.roll(h, -1, 0)-np.roll(h, 1, 0))/(2*FOUR/n)
    half = lambda k: k.reshape(n//2, 2, n//2, 2).mean((1, 3))
    gx, gy, dark = half(gx), half(gy), half(dark)
    n //= 2
    # At its upper and lower edge it is hewn as the wall is, or it would be a paler strip on it; towards the animals the stone was rubbed smooth.
    y = FOUR-(np.arange(n)+.5)/n*FOUR
    smooth = step(.02, .30, np.minimum(y-BAND['y0'], BAND['y0']+BAND['h']-y))[:, None]
    grain = .045-.034*smooth
    gx, gy = (g+(np.roll(high, -1, e)-np.roll(high, 1, e))*grain/(2*FOUR/n) for g, e in ((gx, 1), (gy, 0)))
    l = np.sqrt(gx*gx+gy*gy+1)
    normal = np.dstack([-gx/l*.5+.5, -gy/l*.5+.5, np.ones((n, n))]).astype(np.float32)
    c = c*(.95-.07*smooth)[..., None]                                # smooth stone gives back more light: so much less, and the course keeps the wall's tone
    from setkit import tiling
    dark = dark*np.clip(.80+.30*tiling(n, 71, 2.0, low=5), .35, 1)   # not everywhere the same
    return c*(1-dark[..., None]*(1-np.array([.27, .25, .23]))), normal, (1-.30*dark)*(.62+.38*step(0, .55, (high-high.min())/np.ptp(high)))


def band():
    """the course's flat faces: name -> corners, faces, material"""
    if P.picture('relief_frieze', 'L', (1344, 224)) is None:
        return {}
    lean = P.LEAN/P.DOOR_H
    x = P.DOOR_W-lean*BAND['y0']-BAND['inside']
    out = np.array([-1, -lean, 0])/np.hypot(lean, 1)
    all_ = {}
    for name, a, b in (('in', BAND['z0'], BAND['mid']+SUN), ('sun', BAND['mid']+SUN, BAND['mid']-SUN), ('out', BAND['mid']-SUN, BAND['z1'])):
        nu = max(2, int((a-b)/.6)+1)
        z, v = np.meshgrid(np.linspace(a, b, nu), [0., .05, BAND['h']-.05, BAND['h']], indexing='ij')
        proud = np.where((v < .01) | (v > BAND['h']-.01), -.006, .004)       # its upper and lower edge go into the wall
        V = np.stack([x-lean*v, BAND['y0']+v, z], -1)+proud[..., None]*out
        V = V.reshape(-1, 3)
        F = toward(V, grid(nu, 4), out)
        all_[name+'_e'] = (V, F, 'gate_wolves_'+name)
        all_[name+'_w'] = (V*[-1, 1, 1], F[:, ::-1], 'gate_wolves_'+name)
    return all_


def lining():
    """stone before the passage's own walls and vault, .03 to .13 inwards, from the threshold to the corner of the hall, and round that corner"""
    V, F, n = [], [], 0
    length, cu, cv = 28.25, .15, .19
    w0, w1, h = P.DOOR_W, P.DOOR_W-P.LEAN, P.DOOR_H
    for (xa, ya), (xb, yb) in (((-w0, -.05), (-w1, h)), ((-w1, h), (w1, h)), ((w1, h), (w0, -.05))):
        L = np.hypot(xb-xa, yb-ya)
        nu, nv = int(L/cu)+1, int(length/cv)+1
        u, v = np.meshgrid(np.linspace(0, 1, nu), np.linspace(0, -length, nv), indexing='ij')
        A = np.stack([xa+(xb-xa)*u, ya+(yb-ya)*u, v], -1)
        nrm = np.array([yb-ya, -(xb-xa), 0])/L
        course = np.floor(u*L/1.18)
        r = .085+.03*fbm(A[..., 2]*.9+xa*3, u*L*.9+3*ya, 100, 4)+.02*noise(np.floor(v/1.6+.5*(course % 2))*.77, course*1.3, 104)
        r = r-.045*np.exp(-np.abs(((v/1.6+.5*(course % 2)) % 1)-.0)*40)-.045*np.exp(-np.abs(((u*L/1.18) % 1)-.0)*30)
        if ya != yb:                                               # dressed where the course with the wolves runs
            y = A[..., 1]
            k = step(BAND['y0']-.12, BAND['y0'], y)*step(BAND['y0']+BAND['h']+.12, BAND['y0']+BAND['h'], y)*step(-3.9, -4.2, v)
            r = r*(1-k)+(BAND['inside']-.002)*k
        A = A+nrm*np.maximum(r, .037)[..., None]
        V.append(A.reshape(-1, 3))
        F.append(toward(V[-1], grid(nu, nv), nrm)+n)
        n += len(V[-1])
    # the corner: from the lining's edge back to the hall's wall
    for (xa, ya), (xb, yb), (xc, yc), (xd, yd) in (((-w0, -.05), (-w1, h), (-w1, 7.16), (-3.66, -.05)), ((w0, -.05), (w1, h), (w1, 7.16), (3.66, -.05)), ((-w1, h-.13), (w1, h-.13), (w1, 7.16), (-w1, 7.16))):
        s_, t = np.meshgrid(np.linspace(0, 1, 30), np.linspace(0, 1, 4), indexing='ij')
        a = np.stack([xa+(xb-xa)*s_, ya+(yb-ya)*s_, 0*s_-length], -1)
        side = ya != yb
        b = np.stack([0*s_+np.sign(xa)*3.66, ya+(7.16-ya)*s_, 0*s_-length], -1) if side else np.stack([xa+(xb-xa)*s_, 0*s_+7.16, 0*s_-length], -1)
        a = a-[np.sign(xa)*.13, 0, 0] if side else a
        V.append((a*(1-t[..., None])+b*t[..., None]).reshape(-1, 3))
        F.append(toward(V[-1], grid(30, 4), (0, 0, -1))+n)
        n += len(V[-1])
    return np.concatenate(V), np.concatenate(F)


def field():
    """the mountain's body, one for the level and for this set (the country's mountain.npz: x, z in blocks of the level, h metres over the threshold, NaN where the ground stays) -> film x, z, h"""
    d = np.load(os.path.join(HERE, 'mountain.npz'))
    return (d['x']*1024-161280)/434, (d['z']*1024-34816)/434, d['h'].astype(float)


BODY = dict(x=(-15.0, 29.4), z=(-42.4, -2.0))                      # what is mine to draw of it: level x 151 to 170, from the wall to behind the crest


def mountain(cell=.29, coarse=False):
    """crags and snow on the body: ledges, broken edges, teeth on the crest; up to 1.2 m over it, never under it"""
    from scipy import ndimage
    fx, fz, h = field()
    ok = np.isfinite(h)
    near = ndimage.distance_transform_edt(~ok, return_distances=False, return_indices=True)
    full = h[near[0], near[1]]
    x0, x1 = BODY['x']
    x, z = np.arange(x0, x1+.01, cell), np.arange(BODY['z'][0], BODY['z'][1]+.01, cell)
    X, Z = np.meshgrid(x, z, indexing='ij')
    at = lambda A, X, Z, o=1: ndimage.map_coordinates(A, [(X-fx[0])/(fx[1]-fx[0]), (Z-fz[0])/(fz[1]-fz[0])], order=o, mode='nearest')
    if not coarse:                                                 # the net itself is broken up, so that no edge runs along it
        X = X+cell*.42*fbm(X*.9, Z*.9, 301, 3)*(np.abs(X-(x0+x1)/2) < (x1-x0)/2-cell)
        Z = Z+cell*.42*fbm(X*.9+7, Z*.9, 302, 3)*(np.abs(Z-(BODY['z'][0]+BODY['z'][1])/2) < (BODY['z'][1]-BODY['z'][0])/2-cell)
    b = at(full, X, Z)
    gx, gz = np.gradient(at(ndimage.gaussian_filter(full, 3), X, Z), cell)
    steep = step(.7, 1.5, np.hypot(gx, gz))
    tall = 3.3+1.6*noise(X*.13, Z*.13, 303)                        # of a ledge: a wall and a shelf of snow above it; the beds dip to the west
    s = (b+.42*X-.16*Z)/tall+1.7*fbm(X*.10, Z*.10, 304, 4)
    k = np.floor(s)
    shelf = (k+step(.58, .97, s-k)-s)*tall
    wx, wz = X+1.6*fbm(X*.3, Z*.3, 305, 3), Z+1.6*fbm(X*.3+5, Z*.3, 306, 3)
    rough = .62+.55*facets(wx, wz+b*.5, 3.1, 2.3, 307)+.26*facets(wx+3, wz+b*.6, 1.3, 1.0, 308)+.20*fbm(X*1.7, Z*1.7+b*.7, 309, 4)
    crest = step(-3.2, 0., b-at(ndimage.maximum_filter(ndimage.gaussian_filter(full, 2), 13), X, Z))
    y = b+np.clip(np.where(coarse, .5, 1.)*(steep*(.55*shelf+rough)+(1-steep)*(.18+.14*fbm(X*.35, Z*.35, 310, 3)))+crest*steep*.8*ridged(X*.5, Z*.5, 311, 3), .04, 1.9)
    low = step(BODY['z'][1]-1.6, BODY['z'][1], Z)                  # down behind the upper edge of the wall
    y = y-low*np.clip(y-(edge(X)-.5), 0, 99)*step(-15.5, -13.5, X)*step(26., 24., X)*(Z > -2.4)
    y = np.maximum(y, np.where((X > -14) & (X < 25), edge(X)-.45-1.15*np.clip(-2.0-Z, 0, 99)+.35*fbm(X*.8, Z*.8, 333, 3), -99))      # behind a high piece of the edge it falls away
    V = np.stack([X, y, Z], -1).reshape(-1, 3)
    F = P.toward(V, P.grid(len(x), len(z)), (0, 1, 0))
    # Where the level's own body takes over (the two sides, behind the crest under 28 m) the skin dives .5 m under it within a block.
    side = np.minimum(X-x0, x1-X)/2.36
    line = fz[np.argmax(np.where(ok, h, -99), axis=1)]             # the crest
    back = (Z-at(np.repeat(ndimage.gaussian_filter1d(line, 6)[:, None], len(fz), 1), X, Z))/2.36+.5
    back = np.maximum(back, (b-28)/2.)
    e = np.minimum(side, back)
    y = np.where(e < 1, b-.5+(y-b+.5)*step(0, 1, e), y)
    V[:, 1] = y.ravel()
    inside = (at(ok.astype(float), X, Z).ravel() > .5) & (back.ravel() > -.05)
    F = F[inside[F].all(1)]
    use, F = np.unique(F, return_inverse=True)
    V, F = V[use], F.reshape(-1, 3)
    # whole fields of snow where the body itself is less steep, bare rock and ledges elsewhere
    m = lying(V, F, .42, .68, 312)*[.97, 0]
    field_ = 1-step(1.02, 1.42, np.hypot(gx, gz)+.42*fbm(X*.085, Z*.085, 313, 3)+.16*fbm(X*.5, Z*.5, 314, 3))
    m[:, 0] = np.maximum(m[:, 0]*(.55+.45*field_.ravel()[use]), .95*field_.ravel()[use])
    return V, F, m


def cap(x0, x1, y, z0, z1, seed, thick=.13, over=.07):
    """snow that lies on a ledge and rounds over its front edge"""
    nx = int((x1-x0)/.09)+1
    prof = 12
    t = np.linspace(0, 1, prof)
    x = np.linspace(x0, x1, nx)
    V = np.zeros((nx, prof, 3))
    q = thick*(.75+.6*fbm(x*1.1, 0*x+seed, seed, 3))*step(0, .5, np.minimum(x-x0, x1-x))
    lip = over*(.6+.9*np.abs(fbm(x*2.3, 0*x+seed, seed+3, 2)))
    for i, a in enumerate(t):
        if a < .6:
            z, h = z0+(z1-z0)*a/.6, q*(1+.15*np.sin(a*9))
        else:
            b = (a-.6)/.4*np.pi*.62
            z, h = z1+lip*np.sin(b), q*np.cos(b)-.02*(b > 1.4)
        V[:, i] = np.stack([x, y+h, z+0*x], 1)
    V = V.reshape(-1, 3)
    return V, toward(V, grid(nx, prof), (0, 1, .5))


def icicles(seed=5):
    """under the lintel's edge, in clusters"""
    r = np.random.default_rng(seed)
    V, F, n = [], [], 0
    for c in (-5.6, -4.1, -2.2, -1.5, .4, 2.6, 3.1, 4.9, 5.7):
        for _ in range(r.integers(4, 9)):
            x = c+r.normal(0, .24)
            l, w = r.uniform(.12, .62)*np.exp(-((x-c)/.4)**2)+.05, r.uniform(.014, .030)
            z = FRONT-.05-r.uniform(0, .22)
            t = np.linspace(0, 1, 6)
            a = np.arange(7)*2*np.pi/7
            ring = np.stack([np.stack([x+w*(1-q)**.8*(1+.15*np.sin(q*17))*np.cos(a), 0*a+P.LINTEL[0]-l*q+.02, z+w*(1-q)**.8*np.sin(a)], 1) for q in t])
            k = np.arange(42).reshape(6, 7)
            b = np.roll(k, -1, 1)
            f = np.concatenate([np.stack([k[:-1], k[1:], b[1:]], -1).reshape(-1, 3), np.stack([k[:-1], b[1:], b[:-1]], -1).reshape(-1, 3)])
            V.append(ring.reshape(-1, 3))
            F.append(P.away(V[-1], f, V[-1].mean(0))+n)
            n += 42
    return np.concatenate(V), np.concatenate(F)


def shifted(m, dz=0., dy=0.):
    V, F = m
    return V+np.array([0, dy, dz]), F


TURNED = {}                                                         # directions of the corners, where they are known
AFAR = {}                                                           # what takes over from a few metres on, by name


def parts():
    """name -> (corners, faces, material, openness or None, snow or None)"""
    o = {}
    V, F = wall(.15)
    o['wall'] = (V, F, 'gate_rock', None, lying(V, F, .47, .92))      # it runs out softly: no patch with a cut edge
    a = P.lintel_picture()
    V, F = P.relief(a, (12.44, P.LINTEL[1]-P.LINTEL[0]+.10), (6.22, P.LINTEL[0]-.05, FRONT), (-1, 0, 0), (0, 1, 0), (0, 0, 1), .17, 80, cells=.04)
    shade = P.SHADE[len(V)]
    c = V[F].mean(1)
    # frost lies in the carvings, on every edge that looks up
    o['lintel_front'] = (V, F[np.hypot(c[:, 0]-P.EYE[0], c[:, 1]-P.EYE[1]) > .175], 'gate_carved', shade, lying(V, F, .24, .62, 215)*[.9, 0])
    o['lintel'] = (*box(-6.22, P.LINTEL[0]-.05, -.3, 6.22, P.LINTEL[1]+.05, FRONT-.02, chip=.03, seed=3), 'gate_stone', None, None)
    o['frieze'] = (*box(-6.95, P.LINTEL[1]+.02, -.9, 6.95, P.FRIEZE+.05, .22, chip=.05, seed=4), 'gate_stone', None, None)
    o['sill'] = (*box(-3.62, -.30, -1.3, 3.62, .012, .16, chip=.02, seed=9), 'gate_stone', None, None)
    for s in (1, -1):
        w = 'e' if s > 0 else 'w'
        blocks, faces = jamb(s)
        for i, (V, F, ao, mix) in enumerate(blocks):
            o[f'jamb_{w}{i}'] = (V, F, 'gate_carved', ao, mix)
        for i in range(0, len(faces), 2):
            V, F, ao, mix, TURNED[f'post_{w}{i//2}'] = faces[i]
            o[f'post_{w}{i//2}'] = (V, F, 'gate_carved', ao, mix)
            AFAR[f'post_{w}{i//2}'] = (faces[i+1][0], faces[i+1][1], faces[i+1][3])
        # behind the joints of the blocks and beside the leaf there is stone, not daylight
        lean = P.LEAN*(P.DOOR_H+.6)/P.DOOR_H
        for name, (x0, x1, l0, l1, z0, z1) in dict(core=(P.DOOR_W+.12, 5.70, -lean, -.60, -.55, .50), cheek=(P.DOOR_W-.02, P.DOOR_W+1.1, -lean, -lean, -1.75, -.40)).items():
            V, F = box(x0, -.5, z0, x1, P.DOOR_H+.1, z1, lean0=l0, lean1=l1, chip=.01, cells=.5, seed=80)
            V[:, 0] *= s
            o[f'{name}_{w}'] = (V, F if s > 0 else F[:, ::-1], 'gate_stone', np.full(len(V), .45), None)
        (V, F), q = slab(s, 1. if s > 0 else .53)
        o['slab_'+w] = (V, F, 'gate_rock', None, None)
        o['slab_snow_'+w] = (*q, 'gate_snow', None, None)
    V, F = lining()
    o['lining'] = (V, F, 'gate_stone', gloom(V[:, 2]), None)
    for name, (V, F, m) in band().items():
        o['band_'+name] = (V, F, m, gloom(V[:, 2]), None)
    V, F = P.parapet()
    o['parapet'] = (V, F, 'gate_stone', None, None)
    o['cap_lintel'] = (*cap(-6.2, 6.2, P.LINTEL[1]+.05, .2, FRONT, 31), 'gate_snow', None, None)
    o['cap_frieze'] = (*cap(-6.9, 6.9, P.FRIEZE+.05, -.5, .22, 32, .16), 'gate_snow', None, None)
    o['icicles'] = (*icicles(), 'gate_ice', None, None)
    V, F, m = mountain()
    o['mountain'] = (V, F, 'gate_rock', None, m)
    return o


def build(S):
    snow_c, snow_h, rock_c, rock_h = P.pictures()
    c, h = P.dressed_picture()
    rock = dict(colour=rock_c, high=rock_h, rough=.86, relief=.16)
    snow = dict(colour=snow_c, high=snow_h, rough=.62, relief=.03)
    S.ground_material('gate_rock', rock, snow, rock, metres=5.)
    stone = dict(colour=c, high=h, rough=.82, relief=.045)
    S.ground_material('gate_carved', stone, snow, stone, metres=3.2)
    S.material('gate_stone', colour=c, high=h, rough=.82, relief=.045, metres=3.2)
    for which in ('in', 'sun', 'out'):
        q = course(which)
        if q is not None:
            S.material('gate_wolves_'+which, colour=q[0], normal=q[1], ao=q[2], rough=.82, metres=FOUR)
    S.material('gate_snow', colour=snow_c, high=snow_h, rough=.6, relief=.03, metres=3.4)
    S.material('gate_ice', colour=(.62, .74, .84), rough=.08)
    for name, (V, F, m, ao, mix) in parts().items():
        more = dict(coarse=mountain(1.3, True), near=110., far=4000.) if name == 'mountain' else dict(far=190.)       # the summit is seen from the whole country
        if name in AFAR:
            more.update(coarse=AFAR[name], near=11., N=TURNED[name])
        S.mesh(name, V, F, material=m, ao=ao, mix=mix, smooth_=50 if m == 'gate_rock' else 35, **more)
        S.put(name, 0, 0, 0)
    S.sky(hour=10.5, cloud=.45, wind=.8, day=356)
    S.mark('ledge', 3.5, P.LINTEL[1]+.05, .5, 200)
    S.mark('end', 0, 0, -5, 180)
