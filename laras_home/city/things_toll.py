"""The things of the Toll House Museum (places_toll.py): Lady Constance, and what fifteen people wanted kept, in their real sizes.

Her face is an average of eight heads of the Rocketbox library (MIT, ROCKETBOX-LICENSE.txt), one half laid over the other, kept
as distances from the middle of the head in toll_lady.npz: a regular face, and nobody's. So is her hand.
"""
import math
from pathlib import Path
from random import Random

import numpy as np

import paint_toll
from kit import rgb
from room_kit import ALWAYS, LIT, SHINY
from room_things import thing

PI, TAU = math.pi, math.tau
BRASS, STEEL, BLACK = 'gilt', 'chrome', ('gloss', rgb(18, 18, 20))
OAK, OAKD = ('oak', rgb(200, 152, 104)), ('oak', rgb(150, 106, 70))
SKIN, HAIR, BARE = ('gloss', rgb(238, 194, 161)), ('gloss', rgb(74, 42, 26)), ('stucco', rgb(176, 148, 116))
BLUE, BLUED = ('stucco', rgb(46, 104, 150)), ('stucco', rgb(34, 74, 108))
STRING = ('cloth', rgb(214, 196, 150))
BIG = 4.                                                      # small things are modelled larger: corners are kept in millimetres


def step(t):
    t = np.clip(t, 0, 1)
    return t*t*(3-2*t)


# ==================================================================================================== Lady Constance
_lady = {}


def lady_data():
    if not _lady:
        with np.load(Path(__file__).with_name('toll_lady.npz')) as z:
            _lady.update({q: z[q].astype(float) for q in z.files})
    return _lady


def skull(u, v):
    """How far her head goes that way without hair: the face where it is known, an egg elsewhere."""
    from scipy.ndimage import map_coordinates
    q = lady_data()
    if not np.shape(u):
        return float(skull(np.array([u]), np.array([v]))[0])
    cu, cv = np.cos(u), np.cos(v)
    egg = 1/np.sqrt((cv*np.sin(u)/.080)**2+(np.sin(v)/np.where(v > 0, .134, .100))**2+(cv*cu/np.where(cu > 0, .108, .112))**2)
    i = (np.clip(u, q['u'][0], q['u'][-1])-q['u'][0])/(q['u'][-1]-q['u'][0])*(len(q['u'])-1)
    j = (np.clip(v, q['v'][0], q['v'][-1])-q['v'][0])/(q['v'][-1]-q['v'][0])*(len(q['v'])-1)
    face = map_coordinates(q['r'], [i, j], order=1)
    t = step((1.62-np.abs(u))/.25)*step((v+.98)/.12)*step((1.34-v)/.2)
    return egg*(1-t)+face*t


def along(u, v, r):
    return np.stack([r*np.cos(v)*np.sin(u), r*np.sin(v), r*np.cos(v)*np.cos(u)], -1)


def hairline(u):
    """Where the hair begins over the face, going round: high in the middle, down before the ears, low on the neck."""
    a = np.abs(u)
    return np.interp(a, [0, .10, .35, .62, .85, 1.02, 1.18, 1.36, 1.7, 2.2, PI], [.86, .80, .765, .68, .52, .30, .02, -.24, -.52, -.66, -.70])


def lady_face(k):
    """Skin over the averaged head; lids, lips and nose cut a little deeper than life, as for eyes that look from a quay."""
    nu, nv = 81, 85
    u = np.linspace(-1.42, 1.42, nu)
    u = u*(.70+.30*np.abs(u)/1.42)                          # closer together in front
    v = np.linspace(-.90, 1.06, nv)
    U, V = np.meshgrid(u, v, indexing='ij')
    r = skull(U, V)
    P = along(U, V, r)
    x, y = P[..., 0], P[..., 1]
    ax = np.abs(x)

    def spot(cx, cy, sx, sy):
        return np.exp(-((ax-cx)/sx)**2-((y-cy)/sy)**2)
    lid = .0222+.0078-((ax-.0312)/.0172)**2*.0078
    d = .0030*spot(.0312, .0222, .0125, .0066)              # the ball of the eye
    d = d-.0024*np.exp(-((y-lid-.0030)/.0020)**2)*(np.abs(ax-.0312) < .0185)+.0014*np.exp(-((y-lid)/.0016)**2)*(np.abs(ax-.0312) < .0180)
    d = d+.0022*spot(.030, .0440, .018, .0040)-.0016*spot(.0165, .020, .0040, .008)
    lip = -.0366+.0014*(ax/.0245)**2
    d = d+.0026*np.exp(-((y-lip-.0040)/.0036)**2)*step((.0255-ax)/.008)+.0032*np.exp(-((y-lip+.0052)/.0040)**2)*step((.0225-ax)/.009)
    d = d-.0030*np.exp(-((y-lip)/.0013)**2)*step((.0265-ax)/.005)-.0012*spot(.0255, -.0350, .0035, .004)
    d = d-.0014*spot(0, -.0250, .0026, .0050)+.0012*spot(.0046, -.0250, .0020, .0050)                      # under the nose
    d = d-.0018*spot(.0078, -.0190, .0034, .0018)+.0024*spot(0, -.0745, .013, .010)-.0012*spot(0, -.0535, .016, .0036)
    d = d-.0010*np.exp(-((ax-.0265-.010*(-.02-y)/.03)/.0035)**2)*step((-.012-y)/.006)*step((y+.036)/.006)                # from nose to mouth
    P = along(U, V, r+d)
    uv = np.stack([.5+P[..., 0]/(2*paint_toll.FX), (paint_toll.FY1-P[..., 1])/(paint_toll.FY1-paint_toll.FY0)], -1)
    k.sheet(P, ('@toll_face', None), uv=np.clip(uv, .004, .996))


def lady_hair(k):
    """Parted in the middle, in deep waves over the ears to a knot; two long locks; a diadem of rope and a star."""
    nu, nv = 109, 50
    u = np.linspace(-PI, PI, nu)
    g = np.zeros((nu, nv, 3))
    for i, a in enumerate(u):
        h = float(hairline(a))
        v = h-.045+(PI/2-.002-h+.045)*np.linspace(0, 1, nv)**1.12
        t = v-h
        b = abs(a)
        thick = .0215*step((t+.012)/.085)+.010*math.exp(-((b-1.45)/.42)**2)*step(t/.3)*(v < .7)
        flow = v+.30*b**1.15-.10*np.sin(2.6*b)              # one runs along a strand where this stays the same
        waves = .0042*np.sin(26*flow+.8*np.sin(5*b))+.0020*np.sin(61*flow+1.7*math.sin(9*b))+.0030*np.sin(5.2*b-2.4*v)
        part = np.exp(-(np.sin(a)*np.cos(v)/.028)**2)*(math.cos(a) > -.2)*step((v-.8)/.1)
        r = skull(np.full(nv, a), v)+thick*(1-.62*part)+waves*step(t/.09)*(1-part)-.0045*(1-step((t+.030)/.03))
        g[i] = along(np.full(nv, a), v, r)
    k.sheet(g, HAIR, around=True)
    # the knot behind
    for i in range(3):
        y = -.012+.030*i
        k.tube([(.050*math.cos(t)*(1-.18*i), y+.006*math.sin(3*t), -.128-.034*math.sin(t)*(1-.12*i)) for t in np.linspace(0, TAU, 17)], .0215-.002*i, HAIR, 9, closed=True)
    for s in (-1, 1):                                       # a lock over each shoulder, twisted as a rope is
        way = np.array([(s*.084, .002, -.030), (s*.094, -.050, -.018), (s*.088, -.105, .004), (s*.098, -.160, .034), (s*.112, -.215, .072), (s*.096, -.262, .102), (s*.076, -.300, .124), (s*.084, -.334, .128),
                        (s*.102, -.342, .124), (s*.104, -.326, .134)])
        lock(k, way, [.013, .0225, .0215, .0225, .0205, .0190, .0165, .0125, .0095, .003], s)
    # the diadem: gilt rope from ear to ear, a star at its middle
    a = np.linspace(-1.36, 1.36, 33)
    v = .985-.135*a**2
    p = along(a, v, skull(a, v)+.0285)
    k.tube(p, .0052*(1+.22*np.cos(np.arange(33)*2.4)), BRASS, 7)
    q = along(a, v+.050, skull(a, v+.050)+.0300)
    k.tube(q[2:-2], .0026, BRASS, 5)
    for i in range(3, 30, 3):
        if i != 16 and i not in (15, 18):
            c = along(a[i], v[i]+.026, skull(a[i], v[i]+.026)+.0315)
            k.lathe([(0, -.0052), (.0048, -.0020), (.0052, .0012), (0, .0052)], 7, ('gloss', rgb(222, 224, 214), SHINY), tuple(c), cap=False)
    c = p[16]
    with k.at(c[0], c[1]+.016, c[2]+.0045, tilt=-42):
        pts = [((.0265 if j % 2 == 0 else .0100)*math.sin(PI*j/5), (.0265 if j % 2 == 0 else .0100)*math.cos(PI*j/5)) for j in range(10)]
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]+pts[:1]):
            k.poly([(0, 0, .0095), (x1, y1, 0), (x0, y0, 0)], BRASS)


def lock(k, way, r, s):
    """Hair in a rope of three strands along points."""
    from numpy import interp
    n = 38
    t = np.linspace(0, len(way)-1, n)
    p = np.stack([smooth_interp(way[:, j], t) for j in range(3)], 1)
    rr = interp(t, np.arange(len(r)), r)
    d = np.gradient(p, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    a = np.cross((0., 0., 1.), d[0])
    g = []
    th = np.linspace(0, TAU, 16)
    for i in range(n):
        a = a-d[i]*(a@d[i])
        a /= np.linalg.norm(a)
        c = np.cross(d[i], a)
        q = rr[i]*(1+.26*np.cos(3*th+s*i*.62))
        g.append(p[i]+q[:, None]*(np.cos(th)[:, None]*a+np.sin(th)[:, None]*c))
    k.sheet(np.array(g), HAIR, flip=True, along=True)


def smooth_interp(y, t):
    """Through every point without a corner."""
    y = np.asarray(y, float)
    i = np.clip(t.astype(int), 0, len(y)-2)
    f = t-i
    q = np.r_[2*y[0]-y[1], y, 2*y[-1]-y[-2]]
    a, b, c, d = q[i], q[i+1], q[i+2], q[i+3]
    return .5*(2*b+(c-a)*f+(2*a-5*b+4*c-d)*f*f+(3*b-a-3*c+d)*f**3)


# Her body: heights under the middle of the head, half its width and depth there, how far forward its middle is
SHAPE = np.array([(-.030, .044, .050, -.034), (-.100, .052, .055, -.031), (-.150, .057, .055, -.030), (-.172, .086, .062, -.030), (-.192, .146, .076, -.032), (-.216, .182, .088, -.034), (-.250, .190, .098, -.030), (-.300, .172, .106, -.018),
                  (-.350, .156, .106, -.012), (-.410, .136, .096, -.012), (-.470, .117, .086, -.016), (-.525, .110, .082, -.022), (-.590, .126, .092, -.032), (-.670, .154, .112, -.052), (-.760, .168, .124, -.086),
                  (-.860, .158, .122, -.136), (-.950, .130, .108, -.190), (-1.030, .092, .086, -.240), (-1.090, .056, .060, -.280)])


def body(a, y, out=0.):
    """A point of her: a is the way round (0 before her), y the height."""
    h = -SHAPE[:, 0]
    w, d, z = (np.interp(-y, h, SHAPE[:, j]) for j in (1, 2, 3))
    s, c = np.sin(a), np.cos(a)
    e = 2/2.25
    x, zz = np.sign(s)*np.abs(s)**e*w, np.sign(c)*np.abs(c)**e*d
    bust = .047*(np.exp(-((a-.47)/.40)**2-((y+.338)/.055)**2)+np.exp(-((a+.47)/.40)**2-((y+.338)/.055)**2))*(np.cos(a) > -.1)
    fold = .013*step((-.52-y)/.22)*np.cos(13*a+2.2*np.sin(3*a)+5*y)+.0045*step((-.27-y)/.05)*step((y+.53)/.06)*np.cos(17*a*(1+.2*np.cos(a))-20*(y+.4)*np.sin(a))
    n = np.maximum(np.hypot(x, zz), 1e-6)
    q = 1+(bust+fold+out)/n
    return np.stack([x*q, np.broadcast_to(y, np.shape(q)), zz*q+z], -1)


def neck_edge(a):
    """How low her gown is cut."""
    c = np.cos(a)
    return np.where(c > 0, -.208-.066*np.clip(c, 0, 1)**1.5+.012*np.exp(-(a/.16)**2), -.200)


def lady_body(k):
    a = np.linspace(-PI, PI, 61)
    top = -.036
    g = np.array([[body(q, y) for y in np.linspace(float(neck_edge(q))-.018, top, 15)] for q in a])
    k.sheet(g, SKIN, around=True)
    a = np.linspace(-PI, PI, 109)
    y = [np.r_[np.linspace(-1.09, -.56, 22), np.linspace(-.545, float(neck_edge(q)), 19)] for q in a]
    g = np.array([[body(q, h, .0055) for h in yy] for q, yy in zip(a, y)])
    uv = np.array([[(q/TAU*2+.5, -h*1.1) for h in yy] for q, yy in zip(a, y)])
    front = np.abs(a) < 1.85                                # the gown's painted front; its back faces a wall
    i0, i1 = np.flatnonzero(front)[[0, -1]]
    k.sheet(g[i0:i1+1], ('@toll_gown', None), uv=np.stack([(uv[i0:i1+1, :, 0]+.09)/1.18*.99+.004, np.clip(uv[i0:i1+1, :, 1]/1.21, .004, .996)], -1))
    for part in (g[:i0+1], g[i1:]):
        k.sheet(part, BLUED)
    # gilt: round the neck of the gown, a girdle with its ends, bands on the sleeves
    e = np.array([body(q, float(neck_edge(q))+.001, .0085) for q in np.linspace(-PI, PI, 73)])
    k.tube(e, .0062, BRASS, 7, closed=True)
    e = np.array([body(q, -.522-.016*math.cos(q), .0120) for q in np.linspace(-PI, PI, 61)])
    k.tube(e, .0105*(1+.18*np.cos(np.arange(61)*2.1)), BRASS, 8, closed=True)
    e = np.array([body(q, -.540-.018*math.cos(q), .0105) for q in np.linspace(-PI, PI, 61)])
    k.tube(e, .0050, BRASS, 6, closed=True)
    c = body(0., -.540, .018)
    with k.at(*c, tilt=84):
        k.lathe([(.0250, 0), (.0265, .004), (.0190, .010), (.0130, .009), (0, .014)], 18, BRASS, cap=False)
    for s, l in ((-1, .23), (1, .19)):
        k.tube([body(s*(.05+.10*t), -.552-l*t, .013+.004*math.sin(9*t)) for t in np.linspace(0, 1, 12)], [.0085, .0080, .0075, .0075, .0075, .0075, .0075, .0075, .0080, .0090, .0110, .0050], BRASS, 7)
    choker = [(.0565*math.cos(t)*1.02, -.128+.004*math.sin(t), -.030+.0585*math.sin(t)) for t in np.linspace(0, TAU, 41)]
    for x, y_, z in choker[:-1]:
        k.lathe([(0, -.0044), (.0044, 0), (0, .0044)], 6, ('gloss', rgb(232, 232, 220), SHINY), (x, y_, z), cap=False)


def limb(k, way, r, m, n=12, folds=0., cap=False, steps=22):
    way = np.array(way, float)
    t = np.linspace(0, len(way)-1, steps)
    p = np.stack([smooth_interp(way[:, j], t) for j in range(3)], 1)
    rr = smooth_interp(np.array(r, float), t)
    d = np.gradient(p, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    a = np.cross((0., 0., 1.), d[0])
    th = np.linspace(0, TAU, n*2+1 if folds else n+1)
    g = []
    for i in range(steps):
        a = a-d[i]*(a@d[i])
        a /= np.linalg.norm(a)
        c = np.cross(d[i], a)
        q = rr[i]*(1+folds*np.cos(7*th+i*.25)*step(np.array(min(i, steps-1-i)/4)))
        g.append(p[i]+q[:, None]*(np.cos(th)[:, None]*a+np.sin(th)[:, None]*c))
    g = np.array(g)
    k.sheet(g, m, flip=True, along=True)
    if cap:
        k.poly(g[-1][:-1], m)
    return p, d


def hand(k, at, fingers, back, m, mirror=False, curl=1.2, chipped=(), size=1.):
    """The hand laid somewhere: at the wrist, its fingers that way, its back looking there. chipped: fingers that ended in some gale,
    as (from, to) across the hand and what is left of them."""
    q = lady_data()
    g, t = q['hand'].astype(float), q['tri'].astype(int)
    broken = np.zeros(len(g), bool)
    for y0, y1, far in chipped:                             # pressed flat where the wood gave way, a little askew
        gone = (g[:, 1] > y0) & (g[:, 1] < y1) & (g[:, 0] > far)
        g[gone, 0] = far+(g[gone, 1]-y0)*.28+g[gone, 2]*.20
        broken |= gone
    g *= size
    x = np.maximum(0, g[:, 0]-.070)                         # bent a little, to lie on something round
    ang = x*curl*8
    g[:, 0], g[:, 2] = np.where(x > 0, .070+np.sin(ang)/(curl*8), g[:, 0]), g[:, 2]-np.where(x > 0, (1-np.cos(ang))/(curl*8), 0)
    if mirror:
        g[:, 1] *= -1
        t = t[:, ::-1]
    e0 = np.array(fingers, float)
    e0 /= np.linalg.norm(e0)
    e2 = np.array(back, float)
    e2 -= e0*(e2@e0)
    e2 /= np.linalg.norm(e2)
    e1 = np.cross(e2, e0)
    w = np.array(at)+g[:, :1]*e0+g[:, 1:2]*e1+g[:, 2:]*e2
    end = broken[t].all(1)
    for some, mat_ in ((t[~end], m), (t[end], BARE)):
        if not len(some):
            continue
        n = np.zeros_like(w)
        f = np.cross(w[some[:, 1]]-w[some[:, 0]], w[some[:, 2]]-w[some[:, 0]])
        whole = np.linalg.norm(f, axis=1) > 1e-9
        some, f = some[whole], f[whole]
        for c in range(3):
            np.add.at(n, some[:, c], f)
        if mat_ is BARE:
            n[:] = e0
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        used, some = np.unique(some, return_inverse=True)
        k._put(w[used], n[used], mat_, 1., None, some.reshape(-1, 3))


def lady_arms(k):
    # her right one comes across to the breast
    p, d = limb(k, [(-.150, -.200, -.036), (-.198, -.250, -.030), (-.232, -.330, -.012), (-.244, -.400, .012), (-.226, -.440, .046)], [.040, .062, .060, .052, .047], BLUE, 13, .10)
    ring_at(k, p[-1], d[-1], .050)
    limb(k, [(-.234, -.428, .036), (-.200, -.440, .082), (-.148, -.412, .128), (-.098, -.384, .152), (-.074, -.372, .158)], [.042, .040, .034, .028, .027], SKIN, 12)
    hand(k, (-.090, -.381, .158), (.90, .36, .10), (.05, .16, .98), SKIN, chipped=((-.050, -.0215, .116), (-.0205, -.0060, .150)), size=1.02, curl=1.0)
    ring_at(k, np.array([-.092, -.3815, .1575]), np.array([.90, .36, .10])/.974, .0335)               # bracelets, where her hands were pegged on
    # her left one hangs, and holds a fold of the gown out of the spray
    p, d = limb(k, [(.150, -.200, -.036), (.198, -.250, -.034), (.226, -.330, -.036), (.236, -.410, -.040), (.238, -.450, -.036)], [.040, .062, .060, .052, .047], BLUE, 13, .10)
    ring_at(k, p[-1], d[-1], .050)
    limb(k, [(.238, -.430, -.038), (.240, -.500, -.024), (.232, -.580, -.006), (.216, -.650, .008), (.210, -.672, .012)], [.042, .040, .034, .028, .027], SKIN, 12)
    hand(k, (.212, -.660, .014), (-.26, -.95, .14), (.80, -.10, .60), SKIN, mirror=True, size=1.02, curl=1.6)
    ring_at(k, np.array([.2125, -.662, .0135]), np.array([-.26, -.95, .14])/.995, .0335)
    for i in range(3):                                      # the fold
        limb(k, [(.150-.018*i, -.590-.02*i, .046), (.158-.016*i, -.700, .050-.004*i), (.142-.010*i, -.830-.03*i, .004), (.100, -.950, -.080)], [.005, .017, .020, .006], ('stucco', rgb(46+8*i, 104+6*i, 150)), 9)


def ring_at(k, p, d, r):
    a = np.cross((0., 0., 1.), d)
    a /= np.linalg.norm(a)
    c = np.cross(d, a)
    k.tube([p+r*(math.cos(t)*a+math.sin(t)*c) for t in np.linspace(0, TAU, 21)], .0068, BRASS, 7, closed=True)


def lady_scroll(k):
    """What she grows out of: a gilt volute on either side of a blue wheel, a row of acanthus, the ship's own oak with its bolts."""
    c, r0 = np.array([-.105, -1.150]), .132                 # seen from the side: z and y
    for s in (-1, 1):
        q = []
        for t in np.linspace(0, 1, 44):
            a, r = .95-t*1.72*TAU, r0*(1-.80*t**.8)
            q.append((s*(.060+.026*t), c[1]+r*math.sin(a), c[0]+r*math.cos(a)))
        way = q
        k.tube(way, np.interp(np.linspace(0, 1, 44), [0, .10, .35, .8, 1], [.004, .023, .022, .015, .011]), BRASS, 8)
        k.lathe([(0, -.026), (.026, -.012), (.026, .012), (0, .026)], 11, BRASS, (s*.088, c[1]+.004, c[0]), cap=False)
        for i in range(6):                                  # leaves lie one over the other, back along the timber
            t = i/5
            leaf(k, (s*(.070-.004*i), -.905-.300*t, -.060-.085*t), .200-.020*t, 158+34*t, s, i)
    with k.at(-.056, c[1], c[0], roll=-90):
        k.lathe([(0, 0), (.112, 0), (.118, .010), (.118, .102), (.112, .112), (0, .112)], 28, BLUED, cap=False)
    k.box(-.075, -1.30, -.46, .075, -.10, -.20, OAKD, '', bevel=.014)                                      # sawn off in a car park
    k.box(-.060, -.72, -.215, .060, -.12, -.06, OAKD, '', bevel=.02)
    for y in (-.32, -.78, -1.12):
        for s in (-1, 1):
            with k.at(s*.076, y, -.37, turn=90*s), k.at(0, 0, 0, tilt=90):
                k.lathe([(.017, 0), (.017, .010), (.010, .014), (0, .014)], 6, ('metal', rgb(70, 66, 64)), cap=False)


def leaf(k, p, long, up, s, i):
    """An acanthus leaf along her side: a rib, three pairs of lobes, its tip turned out."""
    g, a = [], math.radians(up)
    for t in np.linspace(0, 1, 13):
        w = (.044*math.sin(PI*min(1, t*.90+.10))**.8)*(1+.20*math.cos(t*TAU*3+.4))*(1-.30*t)
        bend = a+.55*t*t*(1 if i % 2 else -1)
        c = np.array([p[0]+s*(.010+.020*t+.030*t**3), p[1]+long*t*math.sin(bend), p[2]+long*t*math.cos(bend)])
        across = np.array([0, math.cos(bend), -math.sin(bend)])
        g.append([c+across*w*e+np.array([s*(.010*(1-abs(e))-.012*e*e+.004*(e == 0)), 0, 0]) for e in (-1, -.6, -.25, 0, .25, .6, 1)])
    k.sheet(np.array(g), BRASS if i % 2 == 0 else ('stucco', rgb(86, 130, 106)), two=True)


@thing
def toll_lady(k):
    """Four times round the Horn, and then a car park. Four times her size here; the origin is the middle of her head."""
    with k.at(scale=BIG):
        with k.at(0, 0, 0, tilt=5):                         # she looks a little down, at whoever comes in
            lady_face(k)
            lady_hair(k)
        lady_body(k)
        lady_arms(k)
        lady_scroll(k)


# ==================================================================================================== the fifteen, and their labels
def egg(k, m, x, y, z, rx, ry, rz, turn=0., tilt=0., n=12):
    with k.at(x, y, z, turn=turn, tilt=tilt):
        g = np.array([[(rx*math.cos(v)*math.sin(u), ry*math.sin(v), rz*math.cos(v)*math.cos(u)) for v in np.linspace(-PI/2, PI/2, n//2+2)] for u in np.linspace(-PI, PI, n+1)])
        k.sheet(g, m, around=True)


def tag(k, i, knot, down=(0, -1, 0), turn=0., lean=0., name=None, size=1.):
    """A luggage label: tied on at the knot, hanging that way, its face turned. Five centimetres by ten."""
    k0, d = np.array(knot, float), np.array(down, float)
    d /= np.linalg.norm(d)
    e = k0+d*.045*size
    k.tube([k0, (k0+e)/2+np.array([.003, 0, .003]), e], .0008, STRING, 4)
    k.tube([k0+np.array([.0015, 0, 0]), (k0+e)/2+np.array([-.003, 0, .004]), e], .0008, STRING, 4)
    with k.at(*e, turn=turn, tilt=lean):
        w, h = .025*size, .0985*size
        k.picture(name or f'toll_tag{i}', -w, -h+.006*size, w, .006*size, .0004)
        with k.at(0, 0, 0, turn=180):
            k.rect(-w, -h+.006*size, w, .006*size, .0004, ('stucco', rgb(206, 168, 112)))


def item(i):
    """The i-th thing, modelled four times its size; its own frame is the place it goes to."""
    def keep(f):
        def build(k):
            with k.at(scale=BIG):
                f(k)
        build.__name__, build.__doc__ = f'toll_t{i}', f.__doc__
        thing(build)
        return f
    return keep


@item(0)
def _(k):
    """A video recorder. It has said twelve o'clock since 1991, and says it here."""
    grey, dark = ('gloss', rgb(58, 60, 64)), ('gloss', rgb(26, 27, 30), SHINY)
    k.box(-.215, .012, -.170, .215, .098, .165, grey, '', bevel=.006)
    k.boxes([(x-.018, 0, z-.018, x+.018, .013, z+.018) for x in (-.18, .18) for z in (-.13, .13)], BLACK, 'u')
    k.box(-.210, .018, .165, .210, .094, .172, dark, 'b', bevel=.003)
    k.box(-.190, .052, .172, -.010, .084, .174, ('gloss', rgb(16, 16, 18)), 'b')
    k.box(-.186, .055, .174, -.014, .081, .1752, ('gloss', rgb(40, 42, 46), SHINY), 'b')
    k.box(.030, .050, .172, .150, .084, .1735, ('gloss', rgb(6, 14, 12), SHINY), 'b')
    on = ('gloss', rgb(70, 240, 170), ALWAYS)
    seg = {'1': 'bc', '2': 'abged', '0': 'abcdef'}
    for x, c in ((.050, '1'), (.068, '2'), (.094, '0'), (.112, '0')):
        w, h = .010, .022
        y = .056
        for s in seg[c]:
            b = dict(a=(x, y+h-.002, x+w, y+h), b=(x+w-.002, y+h/2, x+w, y+h), c=(x+w-.002, y, x+w, y+h/2), d=(x, y, x+w, y+.002), e=(x, y, x+.002, y+h/2), f=(x, y+h/2, x+.002, y+h), g=(x, y+h/2-.001, x+w, y+h/2+.001))[s]
            k.rect(b[0], b[1], b[2], b[3], .1742, on, .11)
    for y in (.062, .071):
        k.rect(.0855, y, .0880, y+.0025, .1742, on, .11)
    k.boxes([(.030+i*.021, .028, .172, .047+i*.021, .040, .1755) for i in range(6)]+[(-.190+i*.030, .028, .172, -.166+i*.030, .042, .176) for i in range(5)], ('gloss', rgb(150, 152, 156)), 'b')
    k.boxes([(-.17+i*.017, .098, -.13, -.162+i*.017, .0985, -.03) for i in range(20)], BLACK, 'd')
    k.tube([(.10, .05, -.17), (.13, .02, -.22), (.22, .006, -.20), (.26, .005, -.10)], .0035, BLACK, 6)
    tag(k, 0, (.180, .070, .176), (0, -.6, .8), 0, 12)


def coin(k, r, x, y, z, tilt=90., m=STEEL):
    with k.at(x, y, z, tilt=tilt):
        k.lathe([(r*.96, 0), (r, .0003), (r, .0015), (r*.95, .0019), (r*.86, .0015), (0, .0016)], 26, m, cap=False)


@item(1)
def _(k):
    """A gauge for the two sizes of ten pence, cut from a fruit box."""
    w = ('oak', rgb(240, 200, 146))
    from kit import Hole
    outer = [(-.105, 0), (.105, 0), (.105, .108), (-.105, .108)]

    def slot(x, r):                                         # a coin drops in from above and stands in its half round
        a = np.linspace(PI, TAU, 13)
        return [(x+r*math.cos(t), .054+r*math.sin(t)) for t in a]
    pts = [(-.105, 0), (.105, 0), (.105, .108), (.050+.0125, .108), *slot(.050, .0125)[::-1], (.050-.0125, .108), (-.050+.0146, .108), *slot(-.050, .0146)[::-1], (-.050-.0146, .108), (-.105, .108)]
    k.plate(Hole(pts), [], -.009, .009, w, back=True, edge=True)
    k.box(-.115, -.0, -.040, .115, .012, .040, w, 'd', bevel=.002)
    assert outer
    coin(k, .01425, -.050, .0546, .0008)
    coin(k, .01225, .050, .0546, .0008)
    for x, t in ((-.050, 1.), (.050, .72)):                 # ten, and ten: burnt in with a wire
        k.boxes([(x-.012*t, .018, .009, x-.008*t, .036, .0096), (x+.001*t, .018, .009, x+.004*t, .036, .0096), (x+.010*t, .018, .009, x+.013*t, .036, .0096), (x+.001*t, .033, .009, x+.013*t, .036, .0096), (x+.001*t, .018, .009, x+.013*t, .021, .0096)],
                ('gloss', rgb(50, 30, 20)), 'b')
    tag(k, 1, (.098, .070, .010), (.10, -.55, .85), 6, 34)


@item(2)
def _(k):
    """Two units left on it. On a scrap of cork, with a brass pin."""
    k.box(-.070, -.052, 0, .070, .052, .008, ('stucco', rgb(196, 150, 100)), 'b', bevel=.002)
    with k.at(0, .004, .0085, roll=-3):
        k.box(-.0428, -.027, 0, .0428, .027, .0010, ('gloss', rgb(58, 138, 122), SHINY), 'b')
        k.picture('toll_card', -.0428, -.027, .0428, .027, .0014)
    egg(k, BRASS, 0, .036, .0115, .0036, .0036, .0030, n=8)
    tag(k, 2, (.030, -.046, .010), (.1, -1, .12), 4, -4)


@item(3)
def _(k):
    """KINGSMERE CENTRAL, enamel on steel; the one screw he could not get out is still in it."""
    k.box(-.655, -.198, .012, .655, .198, .024, ('gloss', rgb(112, 26, 34), SHINY), 'b', bevel=.004)
    k.picture('toll_station', -.650, -.194, .650, .194, .0252, flags=SHINY)
    for x, y in ((-.63, .17), (.63, -.17), (.63, .17)):
        with k.at(x, y, .0250, tilt=90):
            k.lathe([(.007, 0), (.0075, .001), (.006, .002), (0, .002)], 10, BLACK, cap=False)
    with k.at(-.63, -.17, .0250, tilt=90):
        k.lathe([(.009, 0), (.0095, .003), (.006, .006), (0, .0066)], 12, BRASS, cap=False)
    with k.at(-.63, -.17, .0318, roll=24):
        k.box(-.007, -.0009, 0, .007, .0009, .0006, BLACK, 'b')
    tag(k, 3, (.60, -.196, .020), (0, -1, .08), 0, -3)


@item(4)
def _(k):
    """Forty-one octopuses in a sweet jar, and one that is said to be a dragon."""
    k.lathe([(0, .003), (.058, .002), (.064, .012), (.065, .150), (.050, .188), (.044, .196), (.044, .208)], 26, 'glass', cap=False)
    k.lathe([(.047, .204), (.048, .206), (.048, .226), (.044, .230), (0, .231)], 24, ('gloss', rgb(206, 52, 42), SHINY), cap=False)
    k.box(-.034, .070, .0652, .034, .112, .0658, ('stucco', rgb(244, 238, 220)), 'b')
    r = Random(41)
    inks = [(46, 154, 74), (216, 64, 44), (232, 184, 42), (48, 120, 208), (232, 122, 42), (122, 74, 160)]
    for i in range(42):
        q, a = .046*math.sqrt(r.random()), r.random()*TAU
        m = ('gloss', rgb(*(inks[i % 6] if i != 30 else (30, 160, 120))), SHINY)
        with k.at(q*math.cos(a), .013+.0034*i+r.uniform(0, .003), q*math.sin(a), turn=r.random()*360, tilt=r.uniform(-50, 50), roll=r.uniform(-50, 50)):
            egg(k, m, 0, .006, 0, .0066, .0078, .0066, n=8)
            if i == 30:                                     # nobody is saying where
                k.tube([(0, .010, .003), (.002, .018, .008), (0, .022, .013)], [.003, .0026, .0014], m, 5)
                k.poly([(0, .012, -.002), (.014, .024, -.006), (.010, .008, -.004)], m)
                k.poly([(0, .012, -.002), (.010, .008, -.004), (.014, .024, -.006)], m)
            for j in range(5):
                b = TAU*j/5
                k.bars([(.004*math.cos(b), .003, .004*math.sin(b))], [(.014*math.cos(b), -.003, .014*math.sin(b))], .0032, m)
    tag(k, 4, (.030, .200, .036), (.10, -1, .62), 12, 8)


@item(5)
def _(k):
    """A year of days torn off, on a spike beside the till."""
    k.lathe([(.052, 0), (.054, .004), (.040, .012), (.010, .015), (0, .016)], 22, ('gloss', rgb(34, 36, 38), SHINY), cap=False)
    k.tube([(0, .014, 0), (0, .285, 0)], [.0016, .0008], STEEL, 6)
    r = Random(5)
    for i in range(74):
        with k.at(r.uniform(-.004, .004), .017+i*.0021, r.uniform(-.004, .004), turn=r.uniform(-26, 26)+i*.7):
            red = i % 7 == 6
            k.box(-.027, 0, -.033, .027, .0012, .033, ('stucco', rgb(214, 110, 100) if red else rgb(240, 232, 212)), 'd')
    with k.at(0, .1738, 0, turn=12):
        k.lying('toll_days', -.027, -.033, .027, .033, 0)
    tag(k, 5, (.045, .010, .026), (.75, -.12, .6), 36, -66)


@item(6)
def _(k):
    """Bess's lead: red leather, a brass snap; and her collar with it."""
    red, dark = ('gloss', rgb(142, 38, 32)), ('gloss', rgb(96, 24, 22))
    way = [(-.012, .004, .012), (-.050, -.10, .014), (-.052, -.28, .016), (-.020, -.40, .018), (.022, -.40, .020), (.048, -.27, .018), (.044, -.10, .016), (.014, .004, .014)]
    ribbon(k, way, .0150, .0016, red)
    ribbon(k, [(.004, .002, .020), (-.022, -.13, .022), (-.012, -.33, .024), (.004, -.52, .022)], .0150, .0016, red)
    k.lathe([(.0052, -.004), (.0060, 0), (.0048, .014), (.0030, .020)], 10, BRASS, (.004, -.546, .022), cap=False)
    k.tube([(.004, -.546, .022), (.010, -.560, .022), (.010, -.582, .022), (.001, -.592, .022), (-.005, -.582, .022), (-.004, -.566, .022)], .0024, BRASS, 6)
    a = np.linspace(0, TAU, 25)
    k.sheet(np.array([[(.060*math.cos(t)+.03, -.075+.012*math.sin(t)+y-.055*abs(math.sin(t/2)), .030+.030*math.sin(t)) for y in (0, .018)] for t in a]), dark, two=True)
    with k.at(.090, -.078, .036, tilt=90):
        k.lathe([(.0135, 0), (.014, .001), (0, .0014)], 14, BRASS, cap=False)
    tag(k, 6, (-.030, -.020, .020), (-.35, -1, .25), -10, 4)


def ribbon(k, way, wide, thick, m, n=26):
    way = np.array(way, float)
    t = np.linspace(0, len(way)-1, n)
    p = np.stack([smooth_interp(way[:, j], t) for j in range(3)], 1)
    k.sheet(np.array([[q-np.array([.34, .10, -.36])*wide, q+np.array([.34, .10, .64])*wide] for q in p]), m, two=True)
    assert thick


@item(7)
def _(k):
    """A deckchair, folded, and mended with a summer dress. The origin is where it stands; it leans back to z = 0."""
    w = ('oak', rgb(222, 178, 126))
    with k.at(0, 0, .285, tilt=-12.5):
        for x, z in ((-.270, .020), (.270, .020), (-.235, -.012), (.235, -.012)):
            k.box(x-.018, 0, z-.012, x+.018, 1.24, z+.012, w, '', bevel=.004)
        for y, z in ((.05, .020), (1.20, .020), (.10, -.012), (1.14, -.012)):
            k.tube([(-.262, y, z), (.262, y, z)], .0115, w, 8)
        for s in (-1, 1):
            with k.at(s*.254, .62, .004, turn=90*s), k.at(0, 0, 0, tilt=90):
                k.lathe([(.010, .02), (.010, .036), (0, .038)], 8, ('metal', rgb(90, 90, 92)), cap=False)
        n = 11
        for i in range(n):                                  # canvas in stripes, slack between its rods
            x0, x1 = -.215+.43*i/n, -.215+.43*(i+1)/n
            g = np.array([[(x, y, .034+.030*math.sin(PI*(y-.10)/1.08)+.004*math.sin(x*30+y*9)) for y in np.linspace(.10, 1.18, 9)] for x in (x0, x1)])
            k.sheet(g, ('cloth', rgb(48, 112, 176) if i % 2 == 0 else rgb(236, 232, 216)), two=True)
        with k.at(.040, .62, .0660, roll=7):
            g = np.array([[(x, y, .004*math.cos(y*7)) for y in (-.105, 0, .105)] for x in (-.088, .088)])
            k.sheet(g, ('@toll_dress', None), uv=np.array([[(s, 1-t) for t in (0, .5, 1)] for s in (0, 1)]))
            for q in np.linspace(-.1, .1, 13):              # her stitches
                k.boxes([(-.092, q-.003, .003, -.082, q+.001, .0055), (.082, q-.003, .003, .092, q+.001, .0055)], ('cloth', rgb(196, 60, 80)), 'b')
        tag(k, 7, (.272, 1.02, .036), (.05, -1, .12), 6, 10)


@item(8)
def _(k):
    """Miss Okoro's bell."""
    k.lathe([(.070, 0), (.066, .006), (.050, .040), (.040, .080), (.032, .104), (.014, .114), (.012, .120)], 28, BRASS, cap=False)
    k.lathe([(.067, .001), (.047, .040), (.030, .100), (0, .108)][::-1], 24, BRASS, cap=False)
    for y in (.012, .072):
        r = np.interp(y, [.006, .040, .080], [.066, .050, .040])
        k.lathe([(r-.001, y-.002), (r+.0016, y), (r-.002, y+.002)], 28, BRASS, cap=False)
    k.lathe([(.012, .118), (.016, .124), (.011, .132), (.0145, .160), (.0165, .200), (.0130, .228), (.0170, .246), (.0130, .262), (0, .268)], 18, ('oak', rgb(120, 72, 44), SHINY), cap=False)
    k.tube([(0, .100, 0), (.006, .030, 0)], .002, STEEL, 5)
    egg(k, STEEL, .008, .018, 0, .009, .011, .009, n=10)
    tag(k, 8, (.010, .130, .010), (.35, -.55, 1.0), 14, 27)


@item(9)
def _(k):
    """The front of his boat: LADY CONSTANCE, sold in March."""
    k.box(-.62, -.084, .010, .62, .084, .034, ('oak', rgb(110, 76, 52)), 'b', bevel=.008)
    k.picture('toll_boat', -.590, -.074, .590, .074, .0365)
    for s in (-1, 1):
        k.tube([(s*(.655+.040*math.cos(t)*(1-t/14)), .046*math.sin(t)*(1-t/14), .024) for t in np.linspace(0, 9.4, 30)], np.linspace(.010, .005, 30), BRASS, 6)
        with k.at(s*.602, 0, .0350, tilt=90):
            k.lathe([(.008, 0), (.0085, .002), (0, .003)], 10, BRASS, cap=False)
    tag(k, 9, (.560, -.080, .030), (.06, -1, .12), 3, -4)


@item(10)
def _(k):
    """The Vanes' wireless, red. It takes a minute to warm up."""
    red = ('gloss', rgb(152, 40, 34), SHINY)
    k.box(-.185, .010, -.075, .185, .235, .070, red, '', bevel=.026)
    k.boxes([(x-.014, 0, z-.014, x+.014, .014, z+.014) for x in (-.14, .14) for z in (-.045, .045)], BLACK, 'u')
    k.box(-.165, .034, .070, .010, .212, .073, ('cloth', rgb(196, 170, 120)), 'b')
    k.boxes([(-.165+i*.0165, .034, .073, -.160+i*.0165, .212, .076) for i in range(11)], BRASS, 'b')
    k.box(.026, .098, .070, .168, .212, .074, ('gloss', rgb(232, 214, 168)), 'b')
    k.picture('toll_dialw', .031, .103, .163, .207, .0752, tint=rgb(80, 74, 60), flags=LIT)
    for x, r in ((.060, .017), (.134, .017)):
        with k.at(x, .062, .070, tilt=90):
            k.lathe([(r, 0), (r*1.05, .003), (r*.9, .016), (r*.5, .018), (0, .018)], 18, ('gloss', rgb(236, 226, 196), SHINY), cap=False)
    k.tube([(.15, .225, -.05), (.19, .52, -.09)], .0013, STEEL, 5)
    k.tube([(-.10, .05, -.075), (-.15, .03, -.12), (-.24, .004, -.10), (-.29, .003, .02)], .0032, ('cloth', rgb(120, 84, 50)), 6)
    tag(k, 10, (.150, .034, .074), (.2, -.55, .75), 6, 34)


@item(11)
def _(k):
    """Number 14's flowerpot. There is nothing under it."""
    clay = ('stucco', rgb(224, 130, 88))
    with k.at(0, .006, 0, roll=5):
        k.lathe([(0, .002), (.044, 0), (.060, .088), (.066, .089), (.067, .112), (.060, .112), (.057, .094)], 26, clay, cap=False)
        k.lathe([(.057, .096), (0, .101)], 18, 'soil', cap=False)
        r = Random(2)
        for i in range(5):                                  # last year's geranium
            a = r.random()*TAU
            k.tube([(.01*math.cos(a), .098, .01*math.sin(a)), (.03*math.cos(a), .15, .03*math.sin(a)), (.055*math.cos(a), .16+.03*r.random(), .055*math.sin(a))], [.0028, .0022, .0012], ('oak', rgb(150, 110, 74)), 5)
    k.lathe([(.0125, -.0012), (.0145, .001), (.0125, .0032), (.0085, .001), (.0125, -.0012)], 16, BRASS, (.062, .003, .062), cap=False)      # well
    k.box(.0585, .0015, .010, .0655, .0055, .052, BRASS)
    k.boxes([(.0655, .0015, .014, .0745, .0055, .018), (.0655, .0015, .022, .0720, .0055, .026)], BRASS)
    tag(k, 11, (-.036, .098, .054), (-.14, -1, .55), -12, 9)


@item(12)
def _(k):
    """D. Pike's boots, as they came off in 1974. They hang by their laces from a peg."""
    m, trim = ('gloss', rgb(34, 28, 26)), ('gloss', rgb(222, 212, 186))
    for s in (-1, 1):
        o = (s*.052, -.300-.045*(s > 0), .066)
        k.tube([(s*.006, .004, .010), (s*.020, -.12, .040), (o[0], o[1]+.075, o[2]+.004)], .0018, trim, 5)
        with k.at(*o, turn=s*16, tilt=52, roll=s*5):
            k.box(-.036, -.070, -.085, .036, -.060, .150, m, '', bevel=.004)
            g = []
            for t in np.linspace(0, 1, 12):                 # from the heel to the toe
                w, h = .034+.008*math.sin(PI*min(1, t*1.5))*(t > .3), np.interp(t, [0, .10, .34, .48, .62, .85, 1.], [.075, .092, .088, .062, .046, .036, .006])
                if t > .9:
                    w *= .72
                g.append([(w*math.cos(a), -.062+h*max(0., math.sin(a))**.75, -.084+.236*t) for a in np.linspace(0, PI, 13)])
            k.sheet(np.array(g).transpose(1, 0, 2), m, two=True)
            k.lathe([(.030, .028), (.033, .034), (.030, .040), (.024, .030)], 16, ('gloss', rgb(110, 82, 58)), (0, 0, -.045), cap=False)
            for i in range(4):
                z = -.004+i*.017
                k.tube([(-.017, .018-i*.0085, z), (.017, .012-i*.0085, z+.012)], .0016, trim, 4, cap=False)
            for x in (-.02, .02):
                for z in (-.065, -.035, .045, .085, .120):
                    k.lathe([(.0060, 0), (.0048, -.011), (0, -.0115)][::-1], 8, ('gloss', rgb(150, 142, 126)), (x, -.069, z), cap=False)
            egg(k, ('stucco', rgb(134, 104, 72)), .012, -.064, .10, .02, .010, .03, n=8)                  # some of the pitch
    tag(k, 12, (0, -.030, .030), (.0, -1, .30), 0, 8)


@item(13)
def _(k):
    """Two pints and a small miracle: the bottle, and the note in its neck."""
    k.lathe([(0, .004), (.034, .003), (.036, .010), (.036, .108), (.0215, .165), (.0205, .196), (.0235, .200), (.0235, .212), (.0195, .213), (.0170, .200)], 24, 'glass', cap=False)
    k.lathe([(0, .006), (.033, .006), (.0335, .013), (0, .0135)], 18, ('stucco', rgb(236, 236, 226)), cap=False)
    x = np.linspace(0, 1, 15)
    g = np.array([[(.0125*(1-.25*t)*math.cos(t*7.4), y, .0125*(1-.25*t)*math.sin(t*7.4)) for y in (.108, .262)] for t in x])
    k.sheet(g, ('stucco', rgb(246, 240, 214)), two=True)
    with k.at(.006, .252, .0145, tilt=-24, roll=6):
        k.picture('toll_note', -.020, -.010, .020, .040, .001)
        k.rect(-.020, -.010, .020, .040, 0, ('stucco', rgb(246, 240, 214)))
    tag(k, 13, (.008, .178, .021), (.10, -1, .55), 6, 8)


@item(14)
def _(k):
    """The Society's telescope. Nobody has moved it. It looks along z, a little up; the eye end is 1.38 over the floor."""
    w, iron = ('oak', rgb(150, 100, 64), SHINY), ('gloss', rgb(30, 32, 34))
    for i in range(3):
        a = TAU*i/3+.52
        c, s = math.cos(a), math.sin(a)
        for e in (-1, 1):
            k.tube([(.035*c-e*.022*s, 1.22, .035*s+e*.022*c), (.27*c-e*.010*s, .30, .27*s+e*.010*c)], .0095, w, 6)
        k.tube([(.24*c, .42, .24*s), (.345*c, .005, .345*s)], [.012, .009], w, 7)
        k.lathe([(0, 0), (.011, .004), (.013, .020)], 8, BRASS, (.345*c, 0, .345*s), cap=False)
        k.bars([(.21*c, .52, .21*s)], [(0, .56, 0)], .008, BRASS)
    k.lathe([(.050, 1.20), (.052, 1.225), (.030, 1.240), (.022, 1.30), (.028, 1.325)], 18, BRASS, cap=False)
    with k.at(0, 1.36, 0, tilt=-9):
        k.box(-.030, -.040, -.030, .030, -.012, .030, BRASS, '', bevel=.004)
        with k.at(0, .010, 0, tilt=90):
            k.lathe([(.034, -.40), (.034, .40), (.039, .404), (.039, .47), (.036, .474), (.033, .47)], 22, ('gloss', rgb(28, 62, 56), SHINY), cap=False)
            for y in (-.40, -.10, .10, .38):
                k.lathe([(.0345, y), (.0375, y+.004), (.0375, y+.020), (.0345, y+.024)], 22, BRASS, cap=False)
            k.lathe([(0, .455), (.033, .456)][::-1], 18, ('gloss', rgb(20, 34, 44), SHINY), cap=False)
            k.lathe([(0, -.585), (.012, -.583), (.018, -.570), (.018, -.545), (.013, -.54), (.013, -.50), (.022, -.495), (.022, -.44), (.034, -.42), (.034, -.40)], 18, BRASS, cap=False)
        k.tube([(.045, .045, -.32), (.045, .045, .02)], .0075, BRASS, 8)
        k.boxes([(.030, .030, z-.004, .050, .040, z+.004) for z in (-.24, -.06)], BRASS)
    tag(k, 14, (.036, 1.30, .02), (.3, -1, .35), 26, 6)
    assert iron


# ==================================================================================================== from a Tuesday
def ordinary(i):
    def keep(f):
        def build(k):
            with k.at(scale=BIG):
                k.box(-.075, 0, -.050, .075, .004, .050, ('cloth', rgb(56, 72, 104)), 'd')                  # what it lies on
                k.box(-.080, 0, -.055, .080, .003, .055, ('stucco', rgb(238, 232, 214)), 'd')
                with k.at(0, .0045, 0, turn=-14):
                    f(k)
        build.__name__, build.__doc__ = f'toll_tue{i}', f.__doc__
        thing(build)
        return f
    return keep


@ordinary(0)
def _(k):
    """A bus ticket. Single."""
    k.box(-.016, 0, -.030, .016, .0008, .030, ('stucco', rgb(240, 226, 202)), 'd')
    k.boxes([(-.016, .0008, .010, .016, .0014, .018)], ('stucco', rgb(232, 118, 48)), 'd')
    k.boxes([(-.011, .0008, -.022+i*.006, .004+.003*(i % 3), .0013, -.020+i*.006) for i in range(5)], ('gloss', rgb(70, 60, 90)), 'd')


@ordinary(1)
def _(k):
    """Eggs, bulbs, something for the cough."""
    x = np.linspace(-.028, .028, 5)
    k.sheet(np.array([[(a, .001+.002*abs(math.sin(a*60)), b) for b in (.042, -.042)] for a in x]), ('@toll_list', None), uv=np.array([[((a+.028)/.056, v) for v in (1., 0.)] for a in x]))


@ordinary(2)
def _(k):
    """A chip fork."""
    w = ('oak', rgb(255, 226, 176))
    with k.at(0, .0005, 0, tilt=-90):
        k.plate([(-.0035, -.045), (.0035, -.045), (.0065, .012), (.0085, .036), (.0062, .044), (.0040, .026), (0, .022), (-.0040, .026), (-.0062, .044), (-.0085, .036), (-.0065, .012)], [], 0, .0018, w, edge=True)


@ordinary(3)
def _(k):
    """The top of a milk bottle. The birds have been."""
    k.lathe([(.019, 0), (.0195, .003), (.0180, .0050), (.0160, .0042), (0, .0040)], 26, ('chrome', rgb(230, 90, 80)), cap=False)
    k.poly([(.004+.004*math.cos(t)*(1+.3*math.cos(3*t)), .0062, .003+.004*math.sin(t)*(1+.3*math.cos(3*t))) for t in np.linspace(0, TAU, 11)[:-1]][::-1], ('gloss', rgb(30, 24, 24)), n=(0, 1., 0))


@ordinary(4)
def _(k):
    """Cloakroom, two hundred and six."""
    k.box(-.020, 0, -.014, .020, .0008, .014, ('stucco', rgb(60, 124, 90)), 'd')
    k.lying('toll_206', -.020, -.014, .020, .014, .0013)


@ordinary(5)
def _(k):
    """Half a pencil, bitten."""
    with k.at(0, .0036, 0, roll=90):
        k.lathe([(.0036, -.034), (.0036, .026)], 6, ('gloss', rgb(48, 126, 78), SHINY), cap=False)
        k.lathe([(.0036, .026), (.0010, .038), (0, .040)], 8, ('oak', rgb(240, 200, 150)), cap=False)
        k.lathe([(.0011, .0375), (0, .0412)], 6, BLACK, cap=False)
        k.lathe([(0, -.0352), (.0030, -.0345), (.0037, -.031)], 7, ('oak', rgb(220, 176, 128)), cap=False)


@ordinary(6)
def _(k):
    """A matchbox, and one match kept back."""
    k.box(-.027, 0, -.018, .027, .014, .018, ('stucco', rgb(226, 206, 146)), 'd', bevel=.0006)
    k.lying('toll_match', -.0265, -.0175, .0265, .0175, .0146)
    k.boxes([(-.026, .002, .0178, .026, .012, .0184)], ('gloss', rgb(84, 46, 34)), 'b')
    k.bars([(-.020, .0012, .030)], [(.022, .0012, .027)], .0020, ('oak', rgb(250, 214, 164)))
    egg(k, ('gloss', rgb(170, 40, 36)), .0232, .0014, .0268, .0024, .0015, .0016, n=8)


@ordinary(7)
def _(k):
    """A rubber band the postman dropped."""
    a = np.linspace(0, TAU, 33)
    k.tube([(.030*math.cos(t)*(1+.12*math.sin(2*t)), .0014+.0010*max(0., math.sin(3*t)), .017*math.sin(t)*(1-.25*math.cos(t))) for t in a], .0012, ('gloss', rgb(196, 122, 60)), 5, closed=True)


@thing
def toll_space(k):
    """The space for one, dusted every morning."""
    with k.at(scale=BIG):
        with k.at(0, 0, .006, tilt=-26):
            k.box(-.062, 0, -.001, .062, .076, 0, ('stucco', rgb(242, 236, 218)), '')
            k.picture('toll_space', -.061, .001, .061, .075, .0008)
        with k.at(0, .068, -.027, tilt=30):
            k.rect(-.062, -.075, .062, 0, 0, ('stucco', rgb(226, 220, 200)))


@thing
def toll_moon(k):
    """How she put the moon into words, on a wire."""
    with k.at(scale=BIG):
        k.lathe([(.018, 0), (.019, .003), (.004, .006), (0, .007)], 14, BRASS, cap=False)
        k.tube([(0, .005, 0), (0, .150, 0), (.004, .156, .004), (.004, .150, .008)], .0011, BRASS, 5)
        tag(k, 0, (.004, .150, .008), (0, -1, .10), 0, -6, name='toll_tagmoon')


# ==================================================================================================== what has always been here
for _i in range(4):
    def _mug(k, i=_i):
        """A coronation, for tea."""
        with k.at(scale=BIG):
            w = ('gloss', rgb(238, 234, 222), SHINY)
            k.lathe([(0, .004), (.034, .002), (.038, .008), (.039, .088), (.0365, .090), (.0345, .080), (.0330, .014), (0, .012)], 22, w, cap=False)
            a = np.linspace(-1.25, 1.25, 13)
            for s in (0, PI):
                g = np.array([[(.0397*math.sin(t+s), y, .0397*math.cos(t+s)) for y in (.014, .080)] for t in a])
                k.sheet(g, ('@toll_mugs', None), uv=np.array([[(i*.25+.002+.246*(t+1.25)/2.5, v) for v in (1., 0.)] for t in a]))
            k.tube([(.036, .074, 0), (.058, .072, 0), (.066, .050, 0), (.056, .026, 0), (.036, .022, 0)], [.0042, .0048, .0050, .0048, .0042], w, 7)
    _mug.__name__ = f'toll_mug{_i}'
    thing(_mug)


@thing
def toll_buttons(k):
    """A tin of somebody's buttons, labelled by coat."""
    with k.at(scale=BIG):
        red = ('gloss', rgb(168, 44, 40), SHINY)
        k.lathe([(0, .002), (.070, 0), (.072, .004), (.072, .042), (.070, .043), (.068, .040), (.068, .024)], 28, red, cap=False)
        k.lathe([(.068, .025), (0, .031)], 20, ('gloss', rgb(70, 50, 44)), cap=False)
        r = Random(9)
        inks = [(230, 226, 214), (36, 34, 36), (150, 40, 40), (44, 76, 130), (190, 150, 70), (90, 130, 90), (120, 70, 44), (220, 180, 190)]
        for i in range(66):
            q, a = .062*math.sqrt(r.random()), r.random()*TAU
            s = r.uniform(.005, .0105)
            with k.at(q*math.cos(a), .028+.009*(1-q/.062)+r.uniform(0, .005), q*math.sin(a), turn=r.random()*360, tilt=r.uniform(-34, 34)):
                k.lathe([(s, 0), (s*1.04, .0012), (s*.92, .0026), (s*.70, .0018), (0, .0018)], 11, ('gloss', rgb(*inks[i % 8]), SHINY), cap=False)
                k.boxes([(x-.0006, .0018, z-.0006, x+.0006, .0024, z+.0006) for x in (-s*.25, s*.25) for z in (-s*.25, s*.25)], BLACK, 'd')
        with k.at(-.052, 0, .066):
            k.tube([(0, .036, .006), (.004, .010, .014)], .0008, STRING, 4)
            with k.at(.004, .003, .030, tilt=-84):
                k.picture('toll_tagblank', -.012, -.024, .012, .024, .0006)


@thing
def toll_globe(k):
    """A snow globe with no snow: the minster stands in clear weather."""
    with k.at(scale=BIG):
        k.lathe([(0, .001), (.040, 0), (.044, .006), (.038, .024), (.036, .028)], 26, ('gloss', rgb(46, 84, 122), SHINY), cap=False)
        k.lathe([(.036, .026), (0, .027)], 22, ('stucco', rgb(196, 204, 204)), cap=False)
        a = np.linspace(-.93, PI/2-.001, 14)
        k.lathe([(.046*math.cos(t), .062+.046*math.sin(t)) for t in a], 26, 'glass', cap=False)
        st = ('stucco', rgb(220, 178, 110))
        k.box(-.010, .027, -.018, .010, .046, .016, st, 'd')
        k.quads([[(-.011, .046, .016), (.0, .057, .016), (.0, .057, -.018), (-.011, .046, -.018)], [(.0, .057, .016), (.011, .046, .016), (.011, .046, -.018), (.0, .057, -.018)]], ('gloss', rgb(70, 84, 96)), two=True)
        k.poly([(-.010, .046, .0162), (.010, .046, .0162), (0, .056, .0162)], st)
        for x in (-.010, .010):
            k.box(x-.0048, .027, .012, x+.0048, .064, .0216, st, 'd')
            k.lathe([(.0062, .064), (0, .084)], 4, ('gloss', rgb(70, 84, 96)), (x, 0, .0168), cap=False)
        k.box(-.020, .008, .040, .020, .019, .0425, BRASS, 'b')


@thing
def toll_tapes(k):
    """Cassettes nobody plays. A pile, and one that came out."""
    with k.at(scale=BIG):
        r = Random(7)
        inks = [(228, 80, 60), (240, 196, 60), (60, 140, 190), (236, 232, 220), (120, 180, 110), (200, 110, 170)]
        for i in range(6):
            with k.at(r.uniform(-.004, .004), i*.0172, r.uniform(-.004, .004), turn=r.uniform(-13, 13)):
                k.box(-.0545, 0, -.035, .0545, .0164, .035, ('gloss', rgb(30, 32, 36), SHINY), 'd', bevel=.001)
                k.box(-.0525, .0022, .035, .0525, .0142, .0356, ('stucco', rgb(*inks[i])), 'b')
                k.boxes([(-.045, .0068, .0356, .010+.02*r.random(), .0090, .0361)], ('gloss', rgb(40, 40, 60)), 'b')
        with k.at(.098, 0, .028, turn=34):
            k.box(-.050, 0, -.032, .050, .0085, .032, ('gloss', rgb(222, 218, 204)), 'd', bevel=.001)
            k.boxes([(-.040, .0085, -.012, .040, .0092, .020)], ('stucco', rgb(228, 120, 60)), 'd')
            for x in (-.021, .021):
                k.lathe([(.0060, .0092), (.0062, .0100), (.0040, .0100), (.0040, .0092)], 10, ('gloss', rgb(250, 250, 244)), (x, 0, .002), cap=False)
            k.tube([(.030, .004, .032), (.052, .002, .050), (.036, .002, .068), (.060, .002, .078), (.050, .002, .094)], .0008, ('gloss', rgb(84, 50, 34), SHINY), 4)


@thing
def toll_labels(k):
    """A box of labels nobody has written on yet, and the string she only leaves out."""
    card = ('stucco', rgb(206, 168, 112))
    k.box(-.105, 0, -.075, .105, .004, .075, card, 'd')
    k.boxes([(-.105, .004, -.075, .105, .058, -.071), (-.105, .004, .071, .105, .046, .075), (-.105, .004, -.071, -.101, .058, .071), (.101, .004, -.071, .105, .058, .071)], card, 'd')
    r = Random(3)
    for i in range(30):
        with k.at(-.086+i*.0050, .008, r.uniform(-.004, .004), turn=90, tilt=r.uniform(-12, -2)):
            k.picture('toll_tagblank', -.032, 0, .032, .064+r.uniform(0, .010), 0)
            with k.at(0, 0, -.0012, turn=180):
                k.rect(-.032, 0, .032, .068, 0, card)
    egg(k, STRING, .150, .034, .020, .036, .033, .036, n=16)
    for i in range(9):
        b, c = r.random()*PI, r.uniform(-.5, .5)
        k.tube([(.150+.0366*(math.cos(t)*math.cos(b)-math.sin(t)*math.sin(c)*math.sin(b)), .034+.0338*math.sin(t)*math.cos(c), .020+.0366*(math.cos(t)*math.sin(b)+math.sin(t)*math.sin(c)*math.cos(b))) for t in np.linspace(0, TAU, 17)], .0012, ('cloth', rgb(236, 220, 176)), 4, cap=False)
    k.tube([(.170, .006, .046), (.150, .0015, .090), (.090, .0015, .100), (.060, .0015, .118), (-.010, .0015, .104)], .0012, STRING, 4)


@thing
def toll_book(k):
    """The day-book, open; its pages are the game's (places_toll.py leaves the mark), and ruled when it is not there."""
    k.box(-.158, 0, -.108, .158, .008, .108, ('cloth', rgb(122, 42, 36)), 'd', bevel=.002)
    for s in (-1, 1):
        k.box(min(0, s*.150), .008, -.102, max(0, s*.150), .020, .102, ('stucco', rgb(238, 230, 208)), 'd', bevel=.003)
    k.lying('toll_daybook', -.146, -.098, .146, .098, .0225)
    k.tube([(.105, .0345, .084), (.262, .0052, .004)], .0044, ('gloss', rgb(30, 44, 92), SHINY), 7)


@thing
def toll_box(k):
    """An honesty box of oak and iron, on its post; a button is as good as fifty pence."""
    iron = ('gloss', rgb(36, 38, 40))
    k.box(-.022, 0, -.022, .022, .86, .022, OAKD, 'd', bevel=.004)
    k.box(-.11, 0, -.11, .11, .03, .11, OAKD, 'd', bevel=.006)
    k.box(-.092, .86, -.070, .092, 1.01, .070, OAK, '', bevel=.005)
    k.box(-.100, 1.01, -.078, .100, 1.026, .078, OAK, '', bevel=.004)
    k.box(-.030, 1.026, -.0035, .030, 1.030, .0035, BLACK, 'd')
    for x in (-.065, .065):
        k.boxes([(x-.009, .862, .070, x+.009, 1.012, .0735)], iron, 'b')
    k.box(-.016, .885, .070, .016, .925, .086, BRASS, 'b', bevel=.003)
    k.tube([(-.010, .925, .078), (-.010, .942, .078), (.010, .942, .078), (.010, .925, .078)], .0026, STEEL, 6)
    with k.at(0, 1.026, -.030, tilt=-18):
        k.box(-.064, 0, -.002, .064, .072, 0, ('stucco', rgb(240, 234, 214)), '')
        k.picture('toll_box', -.063, .001, .063, .071, .0012)
    for x, z, c in ((.050, .036, (44, 76, 130)), (.072, .020, (230, 226, 214))):
        k.lathe([(.009, 1.026), (.0095, 1.028), (0, 1.0285)], 12, ('gloss', rgb(*c), SHINY), (x, 0, z), cap=False)


@thing
def toll_stove(k):
    """A round stove, blackleaded, its window orange; the pipe is the room's."""
    m = ('gloss', rgb(34, 36, 38), SHINY)
    for i in range(3):
        a = TAU*i/3+.5
        k.tube([(.13*math.cos(a), .16, .13*math.sin(a)), (.17*math.cos(a), .06, .17*math.sin(a)), (.21*math.cos(a), 0, .21*math.sin(a))], [.018, .014, .020], m, 7)
    k.lathe([(.12, .13), (.19, .15), (.20, .18), (.175, .21), (.170, .62), (.195, .65), (.200, .67), (.19, .685), (.10, .70), (.062, .71), (.060, .76)], 28, m, cap=False)
    for y in (.30, .52):
        k.lathe([(.171, y), (.177, y+.006), (.171, y+.012)], 28, m, cap=False)
    k.box(-.085, .32, .135, .085, .50, .182, m, 'b', bevel=.012)
    k.box(-.060, .345, .182, .060, .475, .184, ('coals', rgb(255, 255, 255), LIT), 'b', ao=.55)
    k.boxes([(-.060+i*.030-.002, .345, .184, -.060+i*.030+.002, .475, .189) for i in range(1, 4)]+[(-.060, .408, .184, .060, .412, .189)], m, 'b')
    k.tube([(.092, .41, .165), (.105, .41, .205)], .006, BRASS, 7)
    k.box(-.07, .19, .150, .07, .27, .185, m, 'b', bevel=.006)


@thing
def toll_lamp(k):
    """The brass lamp over the case: oil once, a bulb since 1934. The origin is what it hangs from; its shade is 1.06 down."""
    for i in range(3):
        a = TAU*i/3
        k.tube([(0, 0, 0), (.150*math.cos(a), -.80, .150*math.sin(a))], .0032, BRASS, 5)
        k.tube([(.150*math.cos(a), -.80, .150*math.sin(a)), (.090*math.cos(a), -1.17, .090*math.sin(a))], .0036, BRASS, 5)
    k.lathe([(.030, .0), (.026, -.02), (0, -.03)][::-1], 14, BRASS, cap=False)
    k.lathe([(.230, -1.06), (.226, -1.045), (.100, -.93), (.055, -.905), (.052, -.90)], 30, ('gloss', rgb(28, 86, 66), SHINY), cap=False)
    k.lathe([(.050, -.905), (.098, -.935), (.224, -1.050), (.228, -1.06)], 30, ('stucco', rgb(255, 232, 190), LIT), ao=.22, cap=False)
    k.lathe([(.228, -1.062), (.234, -1.058), (.230, -1.052)], 30, BRASS, cap=False)
    k.lathe([(0, -1.26), (.020, -1.258), (.074, -1.225), (.080, -1.195), (.066, -1.165), (.030, -1.150), (.028, -1.128)], 24, BRASS, cap=False)
    k.lathe([(.024, -1.128), (.036, -1.085), (.030, -1.035), (.020, -.93), (.019, -.87)], 16, 'glass', cap=False)
    k.lathe([(0, -1.110), (.020, -1.098), (.025, -1.070), (.012, -1.035), (0, -1.030)], 14, ('stucco', rgb(255, 224, 170), LIT), ao=.9, cap=False)


@thing
def toll_glass(k):
    """The panes of the case: 1.46 by .56, .27 high. They have been dusted this morning."""
    x, z, h = .73, .28, .27
    for a, b in (((-x, z), (x, z)), ((x, z), (x, -z)), ((x, -z), (-x, -z)), ((-x, -z), (-x, z))):
        k.quads([[(a[0], 0, a[1]), (b[0], 0, b[1]), (b[0], h, b[1]), (a[0], h, a[1])]], 'glass')
    k.quads([[(-x, h, z), (x, h, z), (x, h, -z), (-x, h, -z)]], 'glass')


@thing
def toll_hook(k):
    """A brass hook that waits. The origin is the wall behind it."""
    k.box(-.012, -.026, 0, .012, .026, .004, BRASS, 'b', bevel=.002)
    k.tube([(0, .010, .004), (0, .012, .026), (0, -.006, .038), (0, -.018, .030)], [.0042, .0042, .0040, .0034], BRASS, 7)
    k.lathe([(0, -.005), (.0056, 0), (0, .005)], 8, BRASS, (0, -.018, .030), cap=False)


@thing
def toll_ghost(k):
    """Where something will stand: a square of blue felt under brass corners, dusted."""
    k.box(-.115, 0, -.090, .115, .004, .090, ('cloth', rgb(48, 70, 92)), 'd')
    for x in (-1, 1):
        for z in (-1, 1):
            k.boxes([(min(x*.115, x*.085), .004, min(z*.090, z*.082), max(x*.115, x*.085), .0065, max(z*.090, z*.082)), (min(x*.115, x*.107), .004, min(z*.090, z*.062), max(x*.115, x*.107), .0065, max(z*.090, z*.062))], BRASS, 'd')
