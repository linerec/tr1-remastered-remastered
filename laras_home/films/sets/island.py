"""The island that has no name on the chart: a hill of rock over something older, dunes, palms, a long beach, and the sea all round.

For pyramid.film and shots 1 to 6 of end.film; `hill()` for whoever sees the island from far away (FILM3's ship). 0 0 0 is the middle of
the hill, the sea lies at y 0, the long beach in the south (-z), a point in the east (+x), the works' landing in the south-west, the jetty
with its two lamps in the west. What moves is not here: the gold (models/gold.py), the skin of rock that bursts (models/shell.py), which
takes its shape from rock() and open_() below, the mast, the palm in front of the lens, the yacht.
"""
import numpy as np

from art4 import art, grey
from setkit import fbm, smooth, tiling, value

SIDE = 1024
TOP, HALF_TOP, FOOT = 60., 9., 63.                               # of the gold: height, half its flat top, half its square foot


# ---------------------------------------------------------------------------------------------- the shape, as formulas of arrays
def ring(x, z):
    """Distance from the middle, and the direction as a compass has it: 0 north, 90 east, 180 south."""
    return np.hypot(x, z), np.degrees(np.arctan2(x, z)) % 360


def shore(a):
    """How far the land reaches into direction a."""
    d = lambda at, wide: np.exp(-((((a-at+180) % 360)-180)/wide)**2)
    return 196+92*d(188, 30)+62*d(98, 20)-34*d(143, 20)+34*d(262, 16)+16*d(330, 25)+9*np.sin(np.radians(a*5))+6*np.sin(np.radians(a*11+40))


def rock(x, z):
    """The hill while its skin is whole, metres."""
    r, _ = ring(x, z)
    a = 78*np.maximum(1-r/137., 0)**1.13
    crags = fbm(x*.021+3, z*.021-7, 5, 3, .55, ridged=True)
    layers = np.sin((a+3*fbm(x*.03, z*.03, 3, 8))*1.35)
    a = a+(crags-.45)*13*smooth(a, 2, 26)*smooth(-r, -128, -60)+.5*layers*smooth(a, 8, 24)
    return np.minimum(a, 66+2.6*fbm(x*.09, z*.09, 4, 5))


def gold(x, z):
    """The stepped pyramid's own slope (without its steps)."""
    return TOP-(np.maximum(abs(x), abs(z))-HALF_TOP)*TOP/(FOOT-HALF_TOP)


def open_(x, z):
    """0 .. 1: where the skin bursts off: the top, and the whole south side down to the hill's foot, a valley in which the gold stands free."""
    r, a = ring(x, z)
    w = 15*fbm(x*.045, z*.045, 4, 31)
    side = smooth(a+w-.12*np.maximum(r-60, 0), 104, 116)*(1-smooth(a+w+.12*np.maximum(r-60, 0), 214, 226))*(1-smooth(r+w*.4, 124, 146))
    crown = 1-smooth(r+w*.35, 17, 23)
    return np.maximum(side, crown)


def dunes(x, z):
    r, a = ring(x, z)
    s = shore(a)
    inland = s-r                                                  # metres from the water
    y = 5.2*smooth(inland, -6, 42)-5.4*smooth(-inland, -5, 60)-.4
    wave = fbm(x*.017, z*.026, 4, 41)
    y = y+3.4*wave*smooth(inland, 22, 70)+.35*fbm(x*.11, z*.15, 3, 43)*smooth(inland, 4, 20)
    # the slope she runs down, south-east of the hill
    return y


def height(x, z, whole=False):
    x, z = np.asarray(x, float), np.asarray(z, float)
    y, h = dunes(x, z), rock(x, z)
    y = np.maximum(y, h+4.6)*smooth(h, .5, 3)+y*(1-smooth(h, .5, 3))
    if whole:
        return y
    o = open_(x, z)
    g = gold(x, z)
    low = np.where(np.maximum(abs(x), abs(z)) < FOOT+1, np.minimum(y, g-3.2), -9e9)
    rubble = 1.6*(value(x*.35, z*.35, 51)-.3)+.9*fbm(x*.9, z*.9, 3, 52)
    return y*(1-o)+np.maximum(low, np.where(g < 3, 3.2+rubble, -9e9))*o


def stony(x, z, up):
    """0 sand .. 1 the rock's layers; up: the height of the ground's normal."""
    return np.clip(smooth(1-up, .10, .30)*smooth(rock(x, z), 1, 7)+.35*smooth(rock(x, z), 14, 40), 0, 1)


def hill(S, at=(0., 0.), step=7., name='far_island', material='rock_far'):
    """The island whole and from far away: about 9,000 triangles. at: where its middle lies in the set of the caller, who has made `material`."""
    u = np.arange(-330, 330+step, step)
    X, Z = np.meshgrid(u, u, indexing='ij')
    Y = height(X, Z, True)
    n = len(u)
    i, j = np.meshgrid(np.arange(n-1), np.arange(n-1), indexing='ij')
    a, b, c, d = i*n+j, (i+1)*n+j, (i+1)*n+j+1, i*n+j+1
    dry = np.maximum.reduce([Y[:-1, :-1], Y[1:, :-1], Y[1:, 1:], Y[:-1, 1:]]) > -.6
    F = np.concatenate([np.stack([a, b, c], -1)[dry], np.stack([a, c, d], -1)[dry]])
    V = np.stack([X+at[0], Y, Z+at[1]], -1).reshape(-1, 3)
    S.far(name, V, F, material, smooth_=80)


# ---------------------------------------------------------------------------------------------- pictures
def sand():
    n = SIDE
    ripple, grit, soft = tiling(n, 101, 3., 5, 70, (1, .28)), tiling(n, 102, .5, 90, 500), tiling(n, 103, 3.4, 1, 8)
    c = np.array([206, 170, 122], np.float32)*(1+.030*ripple[..., None]+.055*grit[..., None]+.035*soft[..., None])
    return dict(colour=np.clip(c/255, 0, 1), high=np.clip(.5+.15*ripple+.035*grit, 0, 1), rough=np.full((n, n), .93, np.float32), relief=.035)


def strata():
    """Rock in flowing layers, ochre and rust, sand in the cracks."""
    n = SIDE
    v = (np.arange(n)/n)[:, None]
    y = v+.045*tiling(n, 111, 3.0, 1, 9)+.012*tiling(n, 112, 2.2, 6, 60)
    r = np.random.default_rng(17)
    band, tone = np.zeros((n, n), np.float32), np.zeros((n, n), np.float32)
    for a, b, h, t in zip(r.integers(2, 46, 24), r.uniform(0, 6.28, 24), r.uniform(.2, 1, 24), r.uniform(-1, 1, 24)):
        s = np.sin(6.2831853*a*y+b)
        band += h*np.sign(s)*abs(s)**.45/(1+a*.04)
        tone += t*s/(1+a*.06)
    band, tone = band/band.std(), tone/tone.std()
    crack = np.exp(-(tiling(n, 113, 2.1, 2, 90, (.4, 1.))/.055)**2)
    grain = tiling(n, 114, 1.5, 8, 500)
    high = np.clip(.52+.12*band+.06*grain-.26*crack, 0, 1)
    q = art('island_rock', n)
    own = grey(q)
    high = np.clip(.45*high+.55*own, 0, 1)
    c = 255*(q*np.array([.96, 1.0, .92], np.float32))*(1+.10*tone[..., None]*np.array([.75, 1.05, 1.2])+.04*grain[..., None])
    c = c*(1-.30*crack[..., None])
    return dict(colour=np.clip(c/255, 0, 1), high=high, rough=np.full((n, n), .90, np.float32), relief=.55)


def wet():
    """Sand the sea has just left."""
    q = sand()
    return dict(colour=q['colour']*np.array([.46, .45, .47], np.float32), high=q['high']*.3+.35, rough=np.full((SIDE, SIDE), .32, np.float32), relief=.02)


# ---------------------------------------------------------------------------------------------- palms
def palm_parts(seed, tall):
    """A coconut palm: a trunk with rings, fifteen fronds of thin leaflets that hang. All of it geometry: no picture is cut out.
    -> trunk (V, F), top, fronds [(V, F, colours)]"""
    from setkit import tube
    r = np.random.default_rng(seed)
    lean, turn = r.uniform(.08, .22)*tall, r.uniform(0, 6.28)
    t = np.linspace(0, 1, 13)
    path = np.stack([np.cos(turn)*lean*t**1.8, tall*t, np.sin(turn)*lean*t**1.8], -1)
    trunk = tube(path, .17*(1-.35*t)*(1+.10*(np.arange(13) % 2))+.07*np.exp(-t*16), 9)
    top, fronds = path[-1], []
    for k in range(15):
        yaw, up = k*2.39996+r.uniform(-.2, .2), r.uniform(-.25, 1.15)
        fronds.append(frond(r, top, yaw, up, r.uniform(2.9, 3.9)*tall/8.5, tall/8.5))
    return trunk, top, fronds


def frond(r, top, yaw, up, long_, size=1.):
    v, f, tint, n = [], [], [], 0
    s = np.linspace(0, 1, 9)
    el = up-2.1*s**1.35                                           # it rises, bends over, hangs
    q = np.cumsum(np.stack([np.cos(el), np.sin(el)], -1)*long_/8, 0)
    q = np.concatenate([[[0, 0]], q[:-1]])
    out = np.array([np.cos(yaw), 0, np.sin(yaw)])
    side = np.array([-np.sin(yaw), 0, np.cos(yaw)])
    rib = top+q[:, :1]*out+q[:, 1:]*np.array([0, 1, 0])
    green = r.uniform(.75, 1.1)
    for a in range(8):
        for b in np.linspace(0, 1, 4, endpoint=False):
            p = rib[a]*(1-b)+rib[a+1]*b
            along = rib[a+1]-rib[a]
            along /= np.linalg.norm(along)
            at = (a+b)/8
            leaf = long_*.27*np.sin(np.pi*min(at*.92+.12, 1))**.7+.10*size
            for e in (-1, 1):
                d = side*e*.80+along*.55+np.array([0, -.30-.45*at, 0])
                d /= np.linalg.norm(d)
                w = along*.030*size
                v += [p-w, p+w, p+d*leaf*.6+w*.9+np.array([0, .02*size, 0]), p+d*leaf+np.array([0, -.10*leaf, 0])]
                f += [(n, n+1, n+2), (n, n+2, n+3), (n, n+2, n+1), (n, n+3, n+2)]
                g = green*r.uniform(.8, 1.15)
                tint += [(.20*g, .29*g, .09*g)]*3+[(.36*g, .36*g, .12*g)]
                n += 4
    for a in range(8):                                            # the rib itself, three-sided
        w = .028*(1-a/9)*size
        for e in (side*w, -side*w):
            v += [rib[a]-e, rib[a]+np.array([0, w, 0]), rib[a+1]+np.array([0, w*.9, 0]), rib[a+1]-e*.9]
            f += [(n, n+1, n+2), (n, n+2, n+3), (n, n+2, n+1), (n, n+3, n+2)]
            tint += [(.42, .40, .18)]*4
            n += 4
    return np.array(v), np.array(f), np.array(tint)


def palm(S, name, seed, tall):
    (V, F), top, fronds = palm_parts(seed, tall)
    S.mesh(name+'_t', V, F, 'palm_trunk', smooth_=60, far=900)
    n = np.cumsum([0]+[len(q[0]) for q in fronds])
    S.mesh(name+'_f', np.concatenate([q[0] for q in fronds]), np.concatenate([q[1]+k for q, k in zip(fronds, n)]), 'palm_leaf', smooth_=0, tint=np.concatenate([q[2] for q in fronds]), far=900)


def grove(S):
    for k in range(4):
        palm(S, f'palm{k}', 60+k, (8.2, 10.4, 7.0, 11.6)[k])
    r = np.random.default_rng(9)
    # by hand where a shot counts on them, the rest by chance along the beach
    at = [(-17, -250), (-12, -262), (13, -246), (19, -258), (25, -243), (-31, -238), (72, -150), (77, -163), (69, -171), (-46, -205), (118, -95), (127, -88), (150, -72), (163, -80), (171, -66), (180, -58), (-120, -118)]
    n = 0
    while n < 34:
        a, d = r.uniform(0, 360), r.uniform(18, 60)
        s = shore(np.array(a))-d
        x, z = s*np.sin(np.radians(a)), s*np.cos(np.radians(a))
        if min(np.hypot(x-p, z-q) for p, q in at) > 7 and 90 < a < 300 and not (20 < x < 60 and z < -80):
            at.append((float(x), float(z)))
            n += 1
    for i, (x, z) in enumerate(at):
        k, yaw = i % 4, r.uniform(0, 360)
        s = r.uniform(.85, 1.15)
        y = float(height(x, z))-.12
        S.put(f'palm{k}_t', x, y, z, yaw, s)
        S.put(f'palm{k}_f', x, y, z, yaw, s)


def build(S):
    sa, st = sand(), strata()
    S.ground_material('shore', sa, st, wet(), metres=7., deep=False)
    S.material('boulder', colour=st['colour'], high=st['high'], rough=.9, relief=.25, metres=5.)
    c = art('palm_bark')
    S.material('palm_trunk', colour=c, high=grey(c), rough=.95, relief=.03, metres=1.1)
    S.material('palm_leaf', colour=(1, 1, 1), rough=.55)
    S.table['palm_leaf'][5] |= 2                                  # its colour lies in the corners (materials.TINTED)

    def mix(x, z, y, up):
        _, a = ring(x, z)
        steep = smooth(1-up, .10, .30)*smooth(rock(x, z), 1, 7)
        edge = shore(a)-np.hypot(x, z)+3*fbm(x*.05, z*.05, 2, 71)
        return stony(x, z, up), np.clip(1-smooth(y+.35*fbm(x*.05, z*.05, 2, 71), .15, .95), 0, 1)*(1-steep)

    S.terrain(height, [(75, .75), (252, 1.5), (384, 4.)], 'shore', mix)
    S.terrain(height, [(9, .09), (22, .35)], 'shore', mix, at=(46, -138), name='run')          # where she runs at the lens (0.09 m: her tracks and the ripples)
    # The sea is the films' own: `air ... sea 0`.
    grove(S)
    # What has rolled down since before anybody was here.
    r = np.random.default_rng(4)
    for k in range(6):
        S.rock(f'boulder{k}', 300+k, (1, r.uniform(.6, .9), r.uniform(.8, 1.2)), 'boulder', rough=.45, detail=4 if k < 3 else 3, sink=.2)
    n = 0
    while n < 330:
        a, d = r.uniform(0, 360), 58+r.exponential(34)
        x, z = d*np.sin(np.radians(a)), d*np.cos(np.radians(a))
        if d < shore(np.array(a))-12 and not (24 < x < 70 and -175 < z < -90) and not (-72 < x < 6 and z < -96):      # (clear before the lenses)
            S.put(f'boulder{r.integers(0, 6)}', x, None, z, r.uniform(0, 360), min(.35+r.pareto(1.9)*.7, 6.))
            n += 1
    # What the hill leaves lying in the valley: until it bursts its skin covers all of this. Not where she runs (x 40..66, z below -112).
    S.rock('block', 812, (1.25, .85, 1.), 'boulder', rough=.30, cuts=14, detail=4, sink=.30)
    for x, z, yaw, s in ((-29., -101., 35., 10.5), (-57., -84., 140., 5.2), (21., -92., 250., 4.4)):
        S.put('block', x, None, z, yaw, s)
    r = np.random.default_rng(19)
    n = 0
    while n < 52:
        a, d = r.uniform(122, 212), r.uniform(72, 122)
        x, z = d*np.sin(np.radians(a)), d*np.cos(np.radians(a))
        if open_(np.array(x), np.array(z)) > .97 and max(abs(x), abs(z)) > FOOT+4 and not (x > 34 and z < -100) and np.hypot(x+29, z+101) > 9:
            S.put(f'boulder{r.integers(0, 6)}', x, None, z, r.uniform(0, 360), min(.7+r.pareto(1.7)*.9, 3.6))
            n += 1
    # The jetty in the west with its two lamps, and one light in the gallery: somebody works late.
    S.box('jetty_deck', 26, .3, 3.2, 'planks')
    S.cylinder('jetty_pile', .16, 5.2, 'wood', 8)
    S.cylinder('lamp_post', .06, 3.6, 'steel', 8)
    q = shore(np.array(273.))
    S.put('jetty_deck', -q-4, 1.5, 12)
    for k in range(6):
        for e in (-1.4, 1.4):
            S.put('jetty_pile', -q-15+k*5, -3.4, 12+e)
    for x in (-q-15.5, -q+6):
        S.put('lamp_post', x, 1.8, 13.4)
        S.lamp(x, 5.2, 13.4, 13, 'ffcf8a', 2.4, name='jetty')
    S.mark('jetty', -q-14, 1.8, 12, 90)
    S.mark('gallery', -52, 30, 20, 270)
    S.mark('top', 0, TOP, 0, 0)
    u = np.arange(-330, 330.1, .75)                              # what her feet, the mast and everything without a height of its own stand on
    S.stand_on(-330, -330, .75, height(*np.meshgrid(u, u, indexing='ij')))
    S.sky(hour=16.2)
