"""Red rock: the gorge with the gate of Khamoon (before_khamoon.film) and the way from the canyon's mouth to the sea (before_mines.film).

x east, y up, z north, metres.
- The gorge: x 0, from z -420 to a court before the gate at z 258 (@gate); behind the gate a tunnel as far as z 420.
- The shelf with the door in the rock (@way_out, 385 20 28; its passage bends away east behind z 32): its middle 400 20 0; its east edge falls 42 m to a river (x 440 to 466, water y SEA).
- The track (TRACK) goes north from there: an arch, a gorge, a ledge, a gap, a hump, a crest, down to the bay (@bay); the sea begins at z 640.
  The coast road (ROAD) runs along it to the headland that serves as a ramp (@ramp).
"""
import math

import numpy as np

from scipy import ndimage

from carpentry import Work
from painted import height_map, painted
from setkit import BEDS, fbm, smooth, tiling, value

SIDE = 1024
SEA = -22.
# x, z, floor, half width
GORGE = [(0, -430, 1, 15), (3, -330, 0, 13), (-3, -230, 0, 12), (0, -140, 0, 12), (0, -30, 0, 12), (0, 90, 0, 13), (0, 170, 0, 14), (0, 205, 0, 21), (0, 252, 0, 21)]
SHELF = [(386, 20, 20, 11), (406, 4, 20, 31), (413, -24, 20.4, 26)]
TRACK = [(398, 24, 20, 16), (392, 66, 20, 11), (388, 95, 20.5, 9), (380, 130, 22, 8), (373, 162, 23.6, 5.5), (372, 190, 24, 5), (368, 226, 23.6, 6.5), (361, 256, 21.4, 8), (354, 290, 18.8, 8.5), (353, 318, 18, 9), (356, 340, 17.2, 9),
         (366, 356, 16.4, 8), (374, 368, 15.6, 6), (380, 388, 14.6, 5), (385, 400, 14.2, 4.6), (390, 416, 12.4, 5), (394, 434, 12, 6), (398, 455, 13, 7), (402, 474, 11.4, 8), (412, 512, 9, 7), (418, 541, 10.2, 5), (420, 566, 3, 7), (425, 600, -7, 12),
         (429, 636, -17.6, 20), (430, 652, -18.4, 24)]
VALLEY = [(385, 318, -2, 9), (398, 354, -8, 21), (413, 388, -9, 23), (424, 420, -10, 25), (436, 480, -9, 22), (446, 530, -9, 16)]              # what the ledge looks down into
ROAD = [(400, 662, -17.5, 10), (432, 682, -16.6, 9), (462, 706, -15, 8), (478, 716.5, -14, 6), (490, 725, -12, 4.2), (497, 730.6, -9.4, 3.2), (503.5, 735.6, -6.4, 2.6)]
RIVER = [(453, -900, -27, 13), (453, 500, -27, 13), (462, 600, -28, 20), (480, 660, -30, 40)]


def line(P, x, z):
    """Distance to a way of points beyond its width (below 0: on it), and its floor there."""
    best, floor = np.full(x.shape, 1e9), np.zeros(x.shape)
    for a, b in zip(P[:-1], P[1:]):
        dx, dz = b[0]-a[0], b[1]-a[1]
        t = np.clip(((x-a[0])*dx+(z-a[1])*dz)/(dx*dx+dz*dz), 0, 1)
        d = np.hypot(x-a[0]-t*dx, z-a[1]-t*dz)-(a[3]+(b[3]-a[3])*t)
        s = t*t*(3-2*t)
        near = d < best
        best, floor = np.where(near, d, best), np.where(near, a[2]+(b[2]-a[2])*s, floor)
    return best, floor


def wall(d):
    """How high the rock stands so many metres beyond a floor's edge: a foot of rubble, a sheer face with two ledges."""
    return 1.1*smooth(d, -1.6, .6)+17*smooth(d, .4, 3.4)+2*smooth(d, 3.4, 6)+18*smooth(d, 6., 8.6)+2.5*smooth(d, 8.6, 13)+40*smooth(d, 13, 19)


def height(x, z):
    x, z = np.asarray(x, float), np.asarray(z, float)
    x, z = np.broadcast_arrays(x, z)
    w = fbm(x*.045, z*.045, 4, 3)
    fine = fbm(x*.21, z*.21, 3, 4)
    top = 52+9*fbm(x*.008, z*.008, 4, 5)+22*smooth(fbm(x*.0042+3, z*.0042+1, 4, 6)*.5+.5, .52, .60)+16*smooth(fbm(x*.006+7, z*.006+4, 4, 8)*.5+.5, .58, .64)
    coast = smooth(z+18*fbm(x*.01, 0*x+3, 3, 9), 520, 632)*smooth(x, 180, 330)              # the land comes down to the bay
    top = top*(1-coast)+(-19+26*np.clip(w+.35, 0, 1)*(1-smooth(z, 640, 760)))*coast
    far = smooth(np.hypot(x-250, z-150), 900, 1700)
    top = top+far*(18*smooth(fbm(x*.0016, z*.0016, 4, 10), .02, .10)+40*smooth(fbm(x*.0013+5, z*.0013, 4, 11), .10, .16))*(1-coast)
    y = top
    jag = 2.2*w+.9*fine
    for P, soft in ((GORGE, 1.), (SHELF, 1.), (TRACK, 1.), (VALLEY, 1.)):
        d, f = line(P, x, z)
        y = np.minimum(y, f+.10*fine+wall(d-jag*soft))
    d, f = line(ROAD, x, z)
    d_road = d                                                                          # the coast road lies on a rib of rock above the water
    rib = f-7*smooth(d+2.2*w, 0, 6)-14*smooth(d+4*w, 5, 17)-14*smooth(d, 14, 29)
    y = np.where(z > 620, np.maximum(np.minimum(y, 60), np.where(d < 30, rib+.08*fine, -90)), y)
    d, f = line(RIVER, x+16*fbm(0*x+2.3, z*.011, 3, 12)*smooth(np.abs(z+4), 70, 190)*(1-smooth(z, 470, 600)), z)      # it winds, but not under the shelf
    y = np.minimum(y, f+(wall(d-1.2*w)*1.9))
    out = np.maximum(smooth(x+5*w, 436, 454)*smooth(z+5*w, 640, 658), smooth(z+9*w, 742, 772))      # the open sea in the north and the east
    y = y*(1-out)-34*out
    y = np.where((z > 640) & (d_road < 30), np.maximum(y, rib+.08*fine), y)
    d1, _ = line([(384.5, 398.5, 0, 3.), (390.5, 415, 0, 3.)], x, z)                   # the gap in the ledge
    along = (x-387.4)*.32+(z-407)*.95
    y = np.where((d1 < 9) & (np.abs(along) < 4.4), np.minimum(y, 2+3*np.abs(fine)+14*smooth(np.abs(along), 2.6, 4.4)), y)
    y = np.where(np.hypot(x-427.5, z+15) < 9, np.maximum(y, 20+9.2*smooth(-np.hypot((x-427.5)*1.05, (z+15)*.8), -8.2, -.9)+(1.5*w+1.1*fine)*smooth(np.hypot(x-427.5, z+15), .9, 3.5)), y)      # the crest she jumps from
    return y


def mix(x, z, y, up):
    """The second ground is packed earth, the third dry scrub."""
    steep = smooth(1-up, .12, .34)
    flat = 1-steep
    bush = flat*smooth(value(x*.05, z*.05, 21)*.6+value(x*.31, z*.31, 22)*.4, .50, .66)*smooth(z, 480, 600)
    return np.clip(flat*(.88+.3*value(x*.2, z*.2, 23)), 0, 1)*(1-bush), bush


def rock_wall(n):
    """Red sandstone in layers, varnish running down it: the picture's v goes down the wall."""
    v = (np.arange(n)/n)[:, None]
    y = v+.012*tiling(n, 61, 3.2, 1, 12)
    r = np.random.default_rng(15)
    band, tone = np.zeros((n, n), np.float32), np.zeros((n, n), np.float32)
    for a, b, h, t in zip(r.integers(2, 46, 24), r.uniform(0, 6.28, 24), r.uniform(.2, 1, 24), r.uniform(-1, 1, 24)):
        s = np.sin(6.2831853*a*y+b)
        band += h*np.sign(s)*abs(s)**.35/(1+a*.03)
        tone += t*s/(1+a*.05)
    band, tone = band/band.std(), tone/tone.std()
    joint = np.exp(-(tiling(n, 63, 2.2, 2, 120, (.22, 1.))/.06)**2)
    runs = np.clip(tiling(n, 64, 2.2, 2, 90, (.10, 1.))*.8-.2, 0, 1)
    rough = tiling(n, 65, 1.6, 6, 500)
    c = np.array([176, 84, 50], np.float32)*(1+.17*tone[..., None]*np.array([.8, 1.15, 1.3])+.06*rough[..., None])
    c = c*(1-.42*joint[..., None])*(1-.45*runs[..., None]*np.array([1., .9, .8]))
    return dict(colour=np.clip(c/255, 0, 1), high=np.clip(.5+.13*band+.06*rough-.22*joint, 0, 1), rough=np.full((n, n), .88, np.float32), relief=.16)


def earth(n):
    a, b, c = tiling(n, 71, 1.3, 9, 120), tiling(n, 72, .7, 40, 500), tiling(n, 73, 1.5, 14, 200)          # nothing broad: from a height one would count its repeats
    q = np.array([184, 104, 64], np.float32)*(1+.10*a[..., None]+.09*b[..., None])
    st = smooth(c, 1.0, 1.7)[..., None]
    q = q*(1-.45*st)+np.array([150, 116, 92], np.float32)*.45*st
    return dict(colour=np.clip(q/255, 0, 1), high=np.clip(.4+.05*a+.06*b+.35*st[..., 0], 0, 1), rough=np.full((n, n), .93, np.float32), relief=.05)


def scrub(n):
    a, b, c = tiling(n, 81, 2.3, 3, 60), tiling(n, 82, .8, 40, 500), tiling(n, 83, 1.4, 9, 60)
    g = (.55*smooth(a, -.9, 1.6)+.25)[..., None]
    q = np.array([174, 100, 61], np.float32)*(1-g)+np.array([128, 108, 62], np.float32)*(1+.08*b[..., None]+.12*c[..., None])*g          # dry: from a horse's back it is a tint, no green sparks
    return dict(colour=np.clip(q/255, 0, 1), high=np.clip(.42+.08*a+.09*b, 0, 1), rough=np.full((n, n), .95, np.float32), relief=.035)


def rim_line():
    """Where the shelf ends towards the river between z -31 and 9: x for each z."""
    z = np.arange(-31, 9, .2)
    x_ = np.arange(428, 441, .05)
    H = np.minimum.accumulate(height(*np.meshgrid(x_, z)), 1)
    return z, ndimage.gaussian_filter1d(np.array([x_[max(int((h > 17.6).sum())-1, 0)] for h in H]), 3)


def drawn(x, z):
    """The land as it is drawn: a man's height lower where the rock of rim() lies over it (its metre-wide triangles came through between the two in 15)."""
    y = height(x, z)
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
    if x.max() < 425 or x.min() > 445 or z.max() < -32 or z.min() > 10:
        return y
    zr, xr = rim_line()
    a = x-np.interp(z, zr, xr)
    return y-2.2*smooth(a, -.75, -.35)*smooth(-a, -9, -6)*smooth(z, -29.5, -27.5)*smooth(-z, -7.5, -5.5)


def ground(S):
    """Tiles of 64 m and their quarters, finer the nearer they lie to where the films go."""
    ways = [(GORGE, 1.), (SHELF, 1.), (TRACK, 1.), (VALLEY, 1.), (ROAD, 1.)]

    def near(x0, z0, w):
        g = np.linspace(0, w, 5)
        X, Z = np.meshgrid(x0+g, z0+g, indexing='ij')
        return min(float(line(P, X, Z)[0].min()) for P, _ in ways)
    tiles = []
    stack = [(-2400.+i*600, -2400.+j*600, 600.) for i in range(8) for j in range(8)]
    while stack:
        x0, z0, w = stack.pop()
        d = near(x0, z0, w)
        want = 1. if d < 14 else 2. if d < 45 else 4.7 if d < 160 else 9.4 if d < 420 else 19. if d < 1000 else 38.
        if w/48 > want*1.01 and w > 40:
            h = w/2
            stack += [(x0, z0, h), (x0+h, z0, h), (x0, z0+h, h), (x0+h, z0+h, h)]
            continue
        m = int(min(64, max(16, round(w/want))))
        tiles.append((x0, z0, w, m))
    for i in range(-3, 3):                                    # and on to where the haze has it all
        for j in range(-3, 3):
            if not (-2 <= i < 2 and -2 <= j < 2):
                tiles.append((i*1200., j*1200., 1200., 16))
    T = np.array(tiles)
    for i, (x0, z0, w, m) in enumerate(tiles):
        S._patch(f'land{i}', met(T, x0, z0, w, m), x0, z0, w, m, 'land', mix, None, True, 0, (0, 0), False)
    S.grounds.append(height)
    print('tiles', len(tiles), 'kinds', len(S.kinds))


def met(T, x0, z0, w, m):
    """The land for one tile: where its neighbour is coarser, its edge lies on the neighbour's straight lines, so nothing stands open between them."""
    s = w/m

    def edge(x, z, dx, dz):
        """Heights along an edge (x or z an array), dx dz: which way out."""
        x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
        y = drawn(x, z)
        px, pz = x+dx*.01, z+dz*.01
        for k in (1e-3, -1e-3):                              # a corner of two neighbours belongs to both: the coarser one counts
            qx, qz = px+(k if dz else 0), pz+(k if dx else 0)
            o = (T[:, 0] <= qx[:, None]) & (qx[:, None] < T[:, 0]+T[:, 2]) & (T[:, 1] <= qz[:, None]) & (qz[:, None] < T[:, 1]+T[:, 2])
            there, t = o.any(1), T[o.argmax(1)]
            s2 = t[:, 2]/t[:, 3]
            along, from_ = (z, t[:, 1]) if dx else (x, t[:, 0])
            u = (along-from_)/s2
            a = np.floor(u+1e-6)
            f = np.clip(u-a, 0, 1)
            lo, hi = from_+a*s2, from_+(a+1)*s2
            flat = (drawn(x, lo), drawn(x, hi)) if dx else (drawn(lo, z), drawn(hi, z))
            use = there & (s2 > s*1.01) & (f > 1e-5)
            y = np.where(use, flat[0]*(1-f)+flat[1]*f, y)
        return y

    def h(X, Z):
        Y = np.array(drawn(X, Z), float)
        if X.shape != (m+3, m+3):
            return Y
        x, z = X[1:-1, 1], Z[1, 1:-1]
        Y[1, 1:-1], Y[m+1, 1:-1] = edge(x0, z, -1, 0), edge(x0+w, z, 1, 0)
        Y[1:-1, 1], Y[1:-1, m+1] = edge(x, z0, 0, -1), edge(x, z0+w, 0, 1)
        return Y
    return h


def boulders():
    """Those in the river below the shelf: x, z, size, turn, which. The model `white_water` lays its foam round them."""
    r = np.random.default_rng(19)
    out = []
    while len(out) < 46:
        x, z = r.uniform(438, 468), r.uniform(-90, 90)
        if height(x, z) > SEA-.8 or (abs(x-446) < 4 and (abs(z+15) < 6 or abs(z-38) < 7)):
            continue
        out.append((x, z, r.uniform(.5, 1.9), r.uniform(0, 360), int(r.integers(6))))
    return out


def river(S):
    for x, z, k, yaw, kind in boulders():
        S.put(f'block{kind}', x, SEA-.35*k, z, yaw, k*.55)


def caprock(S):
    """Broken slabs along the edge of the shelf and of the ledge: rock ends in blocks there, and the first steep metre of the land lies under them."""
    r = np.random.default_rng(23)
    for k in range(5):
        S.rock(f'cap{k}', 540+k, (r.uniform(1.9, 2.6), r.uniform(.7, 1.0), r.uniform(1.3, 1.9)), 'crag', rough=.5, cuts=13, detail=4, sink=.42)
    out = []
    for x0, z0, x1, z1 in ((372, -80, 450, 48), (340, 300, 440, 560)):
        X, Z = np.meshgrid(np.arange(x0, x1, .7), np.arange(z0, z1, .7), indexing='ij')
        H = height(X, Z)
        gx, gz = np.gradient(H, .7)
        low = np.min([height(X+dx, Z+dz) for dx, dz in ((1.7, 0), (-1.7, 0), (0, 1.7), (0, -1.7))], 0)
        d, f = line(SHELF if z0 < 0 else TRACK, X, Z)
        t, _ = line(TRACK, X, Z)
        ok = (np.abs(H-f) < 1.3) & (H-low > 2.6) & ((t > -1.4) if z0 > 0 else True)
        for x, z, a, b, h in zip(X[ok], Z[ok], gx[ok], gz[ok], H[ok]):
            if any(math.hypot(x-px, z-pz) < q for px, pz, q in ((429, -15, 5.0), (435.2, -11.6, 1.9), (432.6, -8.8, 1.3), (434.1, -9.7, 1.9))):
                continue
            if all((x-o[0])**2+(z-o[1])**2 > (.85+.62*o[4])**2 for o in out[-400:]):
                k = r.uniform(.65, 1.15)+.5*r.random()**4
                n = math.hypot(a, b)+1e-6
                out.append((x-.42*a/n, z-.42*b/n, h-.16, math.degrees(math.atan2(-b, -a))+90+r.uniform(-25, 25), k))
    for x, z, h, yaw, k in out:
        S.put(f'cap{r.integers(5)}', x, h+.02, z, yaw, k)
        t = math.radians(yaw-90)                             # and a second row a step lower, before the drawn-out faces
        S.put(f'cap{r.integers(5)}', x+.85*math.cos(t)*r.uniform(.8, 1.2), h-1.35*r.uniform(.8, 1.25), z+.85*math.sin(t)*r.uniform(.8, 1.2), yaw+r.uniform(-40, 40), k*r.uniform(1.0, 1.35))
    print('cap rocks', len(out))


def rim(S):
    """The edge of the shelf where the two look down after her (15), seen from above: a rock lip and broken ledges down to the drop, laid over the land's steep
    faces, whose picture is drawn out there. It follows the land's own contour; where he stands it reaches a boot's length further out."""
    z, xr = rim_line()
    dx = np.gradient(xr, z)
    n = np.stack([np.ones_like(z), -dx], 1)/np.sqrt(1+dx*dx)[:, None]
    s = np.arange(-1.6, 9, .1)
    along = height(xr[:, None]+n[:, :1]*s, z[:, None]+n[:, 1:]*s)
    top = ndimage.gaussian_filter1d(along[:, np.searchsorted(s, -.4)], 2)
    fall = np.minimum.accumulate(along, 1)
    lip = .30+.38*np.exp(-((z+11.6)/1.5)**2)+.20*fbm(z*.9, z*0+3, 3, 71)
    end = 1-smooth(np.minimum(z-z[0], z[-1]-z), 0, 3.)                                     # at both ends it goes into the land
    rows = []
    for a, d in ((-1.6, -.08), (-1.1, .0), (-.6, .012), (-.2, .012), (.1, .0)):
        y = np.array([np.interp(a, s, q) for q in along])
        y = np.where(a < -.4, np.maximum(y, y*0+np.minimum(y, top+.4)), top)+d
        rows.append((np.full_like(z, a)-.9*end*(a > -.5), y-.35*end))
    rows.append((lip-1.2*end, top-.05-.4*end))
    drop = np.concatenate([np.linspace(.12, 11, 52), np.linspace(11.4, 23, 22)])
    for d in drop:
        y = top-d
        bed_ = 1.15+.35*fbm(z*.05, z*0+9, 2, 72)
        phase = (d+.45*fbm(z*.22, z*0+d*.12, 3, 73))/bed_
        ledge = (np.floor(phase)+smooth(phase % 1, .62, 1.))*bed_                          # steps: a face, then a tread
        out = np.array([np.interp(-(t-min(q, 40)), -f, s) for t, q, f in zip(top, ledge, fall)])
        out = .72*out+.28*np.array([np.interp(-(t-d), -f, s) for t, f in zip(top, fall)])
        rough = .55*fbm(z*.55, z*0+d*.30, 4, 74, ridged=True)+.30*fbm(z*1.7, z*0+d*1.3, 3, 75)
        rows.append((np.maximum(out+.22+rough, lip*(1-min(d/1.2, 1)))-1.6*end, y))
    A, Y = np.array([r[0] for r in rows]), np.array([r[1] for r in rows])
    V = np.stack([xr+n[:, 0]*A, Y, z+n[:, 1]*A], -1)
    m, k = A.shape
    i, j = np.meshgrid(np.arange(m-1), np.arange(k-1), indexing='ij')
    a = (i*k+j).ravel()
    F = np.concatenate([np.stack([a, a+1, a+k+1], 1), np.stack([a, a+k+1, a+k], 1)])
    W = V.reshape(-1, 3)
    if (-np.cross(W[F[:, 1]]-W[F[:, 0]], W[F[:, 2]]-W[F[:, 0]]))[:, 0].sum() < 0:          # out over the river is +x
        F = F[:, ::-1]
    hollow = np.clip((ndimage.gaussian_filter(A, (3, 3))-A)/.35, -1, 1)
    tone = 1.+.12*fbm(V[..., 2]*.4, V[..., 1]*.7, 3, 76)-.20*hollow
    S.mesh('rim', W, F, 'crag', smooth_=46, far=900, tint=np.clip(tone[..., None]*np.array([1., .93, .88]), .2, 1).reshape(-1, 3), ao=np.clip(.86-.34*hollow, .35, 1).reshape(-1))
    S.put('rim', 0, 0, 0)


def gate(S):
    """The front of Khamoon: a pylon out of the living rock, a rounded cornice, a door six metres high, four seated cats before it."""
    from scipy.interpolate import interp1d
    w = Work()
    red, pale = (.90, .62, .42), (1., .78, .55)              # hewn, so paler than the weathered rock round it
    z = 258.
    for s in (-1, 1):                                        # the two towers lean back and inwards
        a = [(s*3.2, 0, z), (s*15., 0, z), (s*13.6, 25, z+2.2), (s*3.2, 25, z+2.2)]
        a = a if s > 0 else [a[1], a[0], a[3], a[2]]
        w.quad(*a, 'carved', red)
        o = [(s*15., 0, z), (s*15., 0, z+20), (s*13.6, 25, z+20), (s*13.6, 25, z+2.2)]
        w.quad(*(o if s > 0 else o[::-1]), 'carved', red)
        i = [(s*3.2, 0, z), (s*3.2, 0, z+3), (s*3.2, 25, z+3), (s*3.2, 25, z+2.2)]
        w.quad(*(i if s < 0 else i[::-1]), 'carved', red)
        t = np.linspace(0, math.pi/2, 9)                     # the cavetto over them
        p = [(25+1.0+2.6*math.sin(u), -1.6*(1-math.cos(u))) for u in t]
        P = np.array([[(x, h, z+2.0+d) for x in np.linspace(min(s*3.0, s*13.9), max(s*3.0, s*13.9), 3)] for h, d in p])
        w.grid(P, 'carved', pale)
        w.box((min(s*2.9, s*14.0), 28.6, z+.1), (max(s*2.9, s*14.0), 29.4, z+18), 'carved', pale)
        w.tube([(s*3.0, 25.4, z+1.9), (s*13.8, 25.4, z+1.9)], .42, 'carved', pale, sides=12)
        w.tube([(s*14.9, 0, z), (s*13.6, 25.2, z+2.1)], .40, 'carved', pale, sides=12)
        for k in range(3):                                   # sunk panels with bundles of reeds
            x0, x1 = s*(4.4+k*3.1), s*(6.9+k*3.1)
            a, b = min(x0, x1), max(x0, x1)
            f = lambda x, h: (x, h, z+2.2*h/25-.02)
            for h0, h1 in ((3.2, 10.6), (12.0, 22.6)):
                w.quad(f(a, h0), f(b, h0), f(b, h1), f(a, h1), 'carved', (.40, .18, .11))
                for j in range(5):
                    x = a+(j+.5)*(b-a)/5
                    w.tube([(x, h0+.3, z+2.2*h0/25-.10), (x, h1-1.0, z+2.2*h1/25-.12)], .15, 'carved', pale, sides=8)
                    w.lathe([(.12, 0), (.30, .35), (.26, .75), (0, 1.0)], 'carved', pale, sides=10, at=(x, h1-1.2, z+2.2*h1/25-.12))
    w.box((-3.2, 6.4, z+.5), (3.2, 27, z+3), 'carved', red, skip='b')                    # over the door
    w.box((-3.4, 6.2, z-.2), (3.4, 7.6, z+.6), 'carved', pale)
    art = height_map('gate_height', 1024)                    # over the door: two cats, reeds and a disc, cut into the living rock
    if art is not None:
        i, j = np.meshgrid(np.linspace(0, 1, 150), np.linspace(0, 1, 270), indexing='ij')
        from scipy import ndimage
        d = ndimage.map_coordinates(ndimage.gaussian_filter(art, 1.6), [i*1023, j*1023], order=1)
        edge = np.minimum(np.minimum(i, 1-i)*8, np.minimum(j, 1-j)*14).clip(0, 1)
        w.grid(np.stack([-3.18+6.36*j, 11.32-3.62*i, z+.49-.30*np.clip((d-.30)/.62, 0, 1)*edge], -1)[:, ::-1], 'carved', pale)
    a = np.linspace(0, math.tau, 41)
    w.lathe([(1.75, 0), (1.75, .35), (1.45, .5), (0, .5)], 'carved', (.86, .60, .34), sides=36, at=(0, 13.2, z+.5), pitch=90)    # a sun without a face
    for s in (-1, 1):
        for k in range(9):
            t = np.linspace(0, 1, 7)
            w.tube(np.stack([s*(1.6+(1.6-.10*k)*t), 13.2-.12*k*t*3+.9*np.sin(t*1.7)-.18*k, 0*t+z+.35], 1), .13, 'carved', pale, sides=6)
        q = Work()
        q.box((-.95, 0, 0), (.95, 6.3, 2.6), 'carved', red, skip='b')
        w.join(q, (s*2.25, 0, z+.2))
    w.into_set(S, 'gate', smooth_=35)
    c = cat()
    c.into_set(S, 'cat', put=False, smooth_=70)
    for x, dz, s in ((-6.2, -3.4, 1.), (6.2, -3.4, 1.), (-12.6, -5.2, .82), (12.6, -5.2, .82)):
        S.put('cat', x, 0, z+dz, 180, s)
    t = Work()                                               # the way in
    m, k = 46, 22
    T, A = np.meshgrid(np.linspace(0, 1, m), np.linspace(0, math.tau, k, endpoint=False), indexing='ij')
    zz = z+1.2+T*165
    R = 2.1+.5*fbm(np.cos(A)*2+zz*.25, np.sin(A)*2+7, 4, 31)+.9*smooth(zz, 262, 300)
    P = np.stack([R*np.cos(A)+2.2*np.sin((zz-258)*.03)*smooth(zz, 300, 340), np.maximum(2.6+R*np.sin(A)*1.25, .02), zz], -1)
    t.grid(P, 'crag', (.8, .7, .65), close=True)
    t.into_set(S, 'tunnel', smooth_=70)
    S.inside(-5, -1, 262, 5, 8, 425, .02)


def cat():
    """A seated cat of an invented people: tall, narrow, ears like horns, 6 m with its block. Looks along +z."""
    w = Work()
    stone = (.74, .42, .28)
    w.box((-1.35, 0, -2.0), (1.35, 1.0, 1.9), 'carved', (.80, .50, .33), bevel=.08)
    w.lathe([(1.15, 1.0), (1.18, 1.7), (.98, 2.7), (.74, 3.6), (.56, 4.25), (.50, 4.6), (0, 4.7)], 'carved', stone, sides=24, at=(0, 0, -.55))
    from setkit import ball
    V, F = ball(3)
    w.add(V*(.62, .66, .70)+(0, 4.95, -.10), F, 'carved', stone)
    w.add(V*(.34, .27, .40)+(0, 4.78, .42), F, 'carved', stone)
    for s in (-1, 1):
        w.add(V*(.40, .95, .95)+(s*.80, 1.75, -.35), F, 'carved', stone)
        w.tube([(s*.42, 3.7, .10), (s*.44, 2.4, .62), (s*.44, 1.12, .78)], [.34, .28, .27], 'carved', stone, sides=12)
        w.add(V*(.30, .20, .46)+(s*.44, 1.16, 1.02), F, 'carved', stone)
        w.lathe([(.27, 0), (.20, .45), (.05, 1.0), (0, 1.02)], 'carved', stone, sides=10, at=(s*.36, 5.35, -.15), roll=-s*9)
    w.tube([(1.0, 1.15, -1.0), (1.32, 1.15, .1), (1.05, 1.15, 1.1), (.2, 1.15, 1.45)], [.17, .17, .16, .12], 'carved', stone, sides=10)
    return w


def way_out(S):
    """The door in the rock at the canyon's end: a frame of three great stones, darkness, a strip of light on the floor."""
    x, y, z = 385., 20., 28.
    w = Work()
    c, p = (.74, .42, .28), (.82, .52, .35)
    for s in (-1, 1):
        w.box((x+s*2.1-.55, y-.5, z-.3), (x+s*2.1+.55, y+3.5, z+1.6), 'carved', c, bevel=.10)
    w.box((x-3.0, y+3.4, z-.5), (x+3.0, y+4.6, z+1.6), 'carved', p, bevel=.12)
    w.box((x-1.6, y-.4, z-.6), (x+1.6, y+.05, z+1.), 'carved', c, bevel=.05)
    w.into_set(S, 'way_out', smooth_=30)
    # The rock it is cut into, and the passage behind it, which turns away into the dark.
    m, k = 26, 34
    T, A = np.meshgrid(np.linspace(0, 1, m), np.linspace(-.12, math.pi+.12, k), indexing='ij')
    c, q = np.cos(A), np.sin(A)
    zz = z+.4+T*20
    box = np.maximum(np.abs(c), np.abs(q))
    n = fbm(c*2+zz*.4, q*2+3, 4, 43)*smooth(T, .03, .2)
    inner = np.stack([x+6*smooth(T, .2, 1)+2.35*c/box**.8*(1+.13*n), y-.3+4.6*q/box**.8*(1+.10*n), zz], -1)
    n2 = fbm(c*2.2+zz*.09, q*2.2+9, 5, 44)
    Ro = (8.6+2.6*n2)/box**.8*(1-.30*smooth(T, .6, 1))
    top = y+Ro*q*1.2
    outer = np.stack([x+1.5*T+Ro*1.05*c, .35*top+.65*(np.round((top-1.2)/3.1)*3.1+1.2), zz+1.1*n2], -1)
    v = Work()
    v.grid(inner, 'crag', (.55, .50, .48))
    v.grid(outer[:, ::-1], 'crag')
    for e in (0, -1):
        P = np.stack([inner[e], outer[e]*.45+inner[e]*.55+(0, 0, (-1 if e == 0 else 1)*.7), outer[e]])
        v.grid(P if e else P[:, ::-1], 'crag', both=True)
    v.add(np.concatenate([[inner[-1].mean(0)], inner[-1]]), [t for i in range(1, k) for t in ((0, i, i+1), (0, i+1, i))], 'crag', (.16, .15, .15))
    v.into_set(S, 'knoll', smooth_=35)
    S.inside(x-3.2, y-1, z+1.7, x+9.5, y+5.2, z+20.6, .02)


def arch(S):
    """Rock over the track at z 168 to 212: the terrain runs open there, this closes it above."""
    m, k = 26, 30
    T, A = np.meshgrid(np.linspace(0, 1, m), np.linspace(-.15, math.pi+.15, k), indexing='ij')
    zz = 166+T*46
    xc = np.interp(zz, [p[1] for p in TRACK], [p[0] for p in TRACK])
    yc = np.interp(zz, [p[1] for p in TRACK], [p[2] for p in TRACK])
    n = fbm(np.cos(A)*3+zz*.13, np.sin(A)*3+zz*.09, 5, 41)
    R = 6.6*(1+.22*n)
    w = Work()
    inner = np.stack([xc+R*np.cos(A), yc-.5+R*np.sin(A)*1.0, zz], -1)
    w.grid(inner, 'crag', (.95, .95, .95))
    n2 = fbm(np.cos(A)*2+zz*.06, np.sin(A)*2+3, 5, 42)       # above it lies the same rock as beside it: broad, stepped, nowhere round
    box = np.maximum(np.abs(np.cos(A)), np.abs(np.sin(A)))
    Ro = (13.5+3.5*n2)/box**.8
    top = yc+Ro*np.sin(A)*1.45
    outer = np.stack([xc+Ro*1.15*np.cos(A), .35*top+.65*(np.round(top/3.4)*3.4), zz+2.2*n2], -1)
    w.grid(outer[:, ::-1], 'crag')
    for e in (0, -1):
        P = np.stack([inner[e], outer[e]*.5+inner[e]*.5+(0, 0, (-1 if e == 0 else 1)*1.4), outer[e]])
        w.grid(P if e else P[:, ::-1], 'crag', both=True)
    w.into_set(S, 'arch', smooth_=35)


def loose(S):
    """Boulders along the walls, stones on the way."""
    r = np.random.default_rng(12)
    for k in range(6):
        S.rock(f'block{k}', 500+k, (1, r.uniform(.6, .9), r.uniform(.8, 1.2)), 'crag', rough=.45, cuts=12, detail=4, sink=.22)
    for P, n in ((GORGE, 260), (SHELF, 60), (TRACK, 420), (ROAD, 70)):
        for _ in range(n):
            i = r.integers(len(P)-1)
            t = r.random()
            a, b = np.array(P[i], float), np.array(P[i+1], float)
            q = a+(b-a)*t
            d = (b-a)[:2]/np.linalg.norm((b-a)[:2])
            side = r.choice((-1, 1))
            if r.random() < .62:                             # at the wall's foot
                off, s = q[3]*r.uniform(.82, 1.12), .35+r.pareto(2.2)*.5
            else:
                off, s = q[3]*r.uniform(.25, .8), r.uniform(.05, .22)
            x, z = q[0]-d[1]*side*off, q[1]+d[0]*side*off
            if abs(x) < 3 and s > .1 and P is GORGE or math.hypot(x-385, z-24) < 7 and s > .15:
                continue
            S.put(f'block{r.integers(6)}', x, None, z, r.uniform(0, 360), min(s, 3.2))


def build(S):
    n = SIDE
    w, e, s = painted('canyon_wall', lambda: rock_wall(n), .30, plain=True), painted('canyon_floor', lambda: earth(n), .05, .93, even=True), scrub(n)
    S.ground_material('land', w, e, s, metres=9., deep=False, flags=BEDS)
    S.material('crag', like=('land', 0), metres=6.)
    S.material('carved', metres=3.4, relief=.02, colour=np.clip(np.asarray(w['colour'])*.35+.55*np.array([1., .95, .9]), 0, 1), high=w['high']*.3+.5*e['high'], rough=.86, tint=(1, 1, 1), flags=2)
    S.material('black', colour=(.002, .0015, .001), rough=1.)
    ground(S)
    gate(S)
    way_out(S)
    arch(S)
    loose(S)
    river(S)
    caprock(S)
    rim(S)
    import cars                                              # the town's own: her saloon in white, the company's van
    import townkit
    townkit.thing_into_set(S, 'executive_white', cars.built('executive', 0))
    townkit.thing_into_set(S, 'company_van', cars.built('van_large', 0))
    x, z = np.arange(334, 520.1, .8), np.arange(-60, 760.1, .8)
    X, Z = np.meshgrid(x, z, indexing='ij')
    S.fine = (x[0], z[0], .8, np.asarray(height(X, Z), np.float32))
    for name, x, y, z, yaw in (('gate', 0, 0, 258, 180), ('way_out', 385, 20, 28, 180), ('bay', 430, -18, 642, 45), ('ramp', 503.5, -6.4, 735.6, 53), ('crest', 427.5, 29, -15, 90)):
        S.mark(name, x, y, z, yaw)
    S.sky(hour=9.4, cloud=.15)
