"""The dry lake of the prologue: a pan of cracked clay, an outcrop, table mountains, and far out a tower with a hut on it.

The sun comes up behind the lens' right shoulder. The tower stands at @tower. Nothing here is a place on any map.
"""
import numpy as np

from setkit import cells, fbm, photo, smooth, tiling, value

TILE = 4.                       # metres the clay's picture covers; its plates are modelled near the lens as well
N = 2048
TOWER = (88., 640.)
TALL = 1.35


def clay():
    """Plates of dried mud: colour, height 0..1 (0 the bottom of a crack), roughness."""
    k = 13                                                       # plates along one side; the pattern goes on over the edge
    u = (np.arange(N)+.5)/N*k
    U, V = np.meshgrid(u, u)                                    # [row = v, column = u]
    wob = .10*tiling(N, 3, 3., 2, 40), .10*tiling(N, 4, 3., 2, 40)
    edge = np.full((N, N), 9., np.float32)
    own = np.zeros((N, N), np.float32)
    r = np.random.default_rng(12)
    P = r.uniform(0, 1, (k, k, 2))
    C = r.uniform(0, 1, (k, k))
    x, z = U+wob[0], V+wob[1]
    i, j = np.floor(x).astype(int), np.floor(z).astype(int)
    best = np.full((N, N), 9., np.float32)
    bx = bz = np.zeros((N, N), np.float32)
    q = []
    for a in range(-2, 3):
        for b in range(-2, 3):
            ii, jj = (i+a) % k, (j+b) % k
            px, pz = i+a+P[ii, jj, 0], j+b+P[ii, jj, 1]
            d = np.hypot(px-x, pz-z).astype(np.float32)
            near = d < best
            best, bx, bz, own = np.where(near, d, best), np.where(near, px, bx), np.where(near, pz, bz), np.where(near, C[ii, jj], own)
            q.append((px, pz))
    for px, pz in q:
        dx, dz = px-bx, pz-bz
        l = np.hypot(dx, dz)
        edge = np.where(l > 1e-4, np.minimum(edge, (((bx+px)/2-x)*dx+((bz+pz)/2-z)*dz)/np.maximum(l, 1e-4)), edge)
    wide = .035+.030*(tiling(N, 8, 2.5, 1, 14) > .3)+.012*tiling(N, 9, 2., 6, 90)
    crack = smooth(edge, wide*.45, wide*1.6)                    # 0 in the crack, 1 on the plate
    curl = np.exp(-(np.maximum(edge-wide*1.5, 0)/.075)**1.3)    # the rims have dried upwards
    fine = np.zeros((N, N), np.float32)                         # hair cracks across the plates
    w = tiling(N, 21, 2.6, 3, 200)
    fine = np.exp(-(w/.045)**2)*smooth(tiling(N, 22, 3., 1, 9), .3, 1.2)
    grit = tiling(N, 31, .6, 60, 900)
    high = crack*(.70+.20*curl+.06*own)+.018*grit*crack+.022*tiling(N, 33, 2., 8, 200)*crack-.10*fine*crack
    base = np.array([184, 118, 78], np.float32)*(1+.13*(own-.5)[..., None]*np.array([1., 1.05, 1.15]))
    base = base*(1+.045*tiling(N, 41, 1.8, 2, 60)[..., None])*(1+.05*grit[..., None])
    pale = curl[..., None]*crack[..., None]
    base = base*(1-.42*pale)+np.array([226, 172, 126], np.float32)*.42*pale
    c = base*crack[..., None]+np.array([72, 36, 24], np.float32)*(1-crack[..., None])
    c *= 1-.35*fine[..., None]*crack[..., None]
    return np.clip(c/255, 0, 1), np.clip((high-high.min())/np.ptp(high), 0, 1), np.clip(.86-.10*curl+.03*grit, 0, 1)


def sand():
    ripple = tiling(N, 51, 3., 4, 60, (1, .22))
    grit = tiling(N, 52, .4, 100, 1000)
    c = np.array([204, 140, 92], np.float32)*(1+.035*ripple[..., None]+.07*grit[..., None])
    return np.clip(c/255, 0, 1), np.clip(.5+.13*ripple+.04*grit, 0, 1), np.full((N, N), .92, np.float32)


def strata():
    """Rock in layers, for whatever stands upright: the picture's v goes down the wall."""
    v = (np.arange(N)/N)[:, None]
    bend = .010*tiling(N, 61, 3.2, 1, 12)
    y = v+bend
    r = np.random.default_rng(5)
    band = np.zeros((N, N), np.float32)
    tone = np.zeros((N, N), np.float32)
    for a, b, h, t in zip(r.integers(2, 60, 26), r.uniform(0, 6.28, 26), r.uniform(.2, 1, 26), r.uniform(-1, 1, 26)):
        s = np.sin(6.2831853*a*y+b)
        band += h*np.sign(s)*abs(s)**.35/(1+a*.03)
        tone += t*s/(1+a*.05)
    band, tone = band/band.std(), tone/tone.std()
    joints = np.exp(-(tiling(N, 63, 2.2, 2, 120, (.25, 1.))/.06)**2)
    rough = tiling(N, 64, 1.6, 6, 700)
    high = .5+.13*band+.06*rough-.22*joints
    c = np.array([164, 92, 60], np.float32)*(1+.16*tone[..., None]*np.array([.8, 1.1, 1.2])+.06*rough[..., None])
    c = c*(1-.45*joints[..., None])
    return np.clip(c/255, 0, 1), np.clip(high, 0, 1), np.full((N, N), .88, np.float32)


def build(S):
    cc, ch, cr = clay()
    sc, sh, sr = sand()
    rc, rh, rr = strata()
    S.ground_material('pan', dict(colour=cc, high=ch, rough=cr, relief=.055), dict(colour=sc, high=sh, rough=sr, relief=.03),
                      dict(colour=rc, high=rh, rough=rr, relief=.10), metres=TILE)
    S.material('boulder', like=('pan', 2), metres=2.6)

    def plates(x, z):
        """The picture's own height at a place, metres below the plates' tops."""
        a = (np.asarray(x)/TILE % 1.)*N
        b = (-np.asarray(z)/TILE % 1.)*N
        i, j = a.astype(int) % N, b.astype(int) % N
        return (ch[j, i]-.86)*.055

    def drift(x, z):
        return smooth(value(x*.021, z*.021, 7)*.6+value(x*.09, z*.09, 8)*.4, .54, .70)

    def height(x, z):
        x, z = np.asarray(x, float), np.asarray(z, float)
        r = np.hypot(x, z)
        near = 1-smooth(r, 9, 17)
        y = .16*fbm(x*.012, z*.012, 3, 5)
        s = drift(x, z)
        y = y+plates(x, z)*near*(1-s)+.045*s*(.6+.8*value(x*.4, z*.4, 9))
        out = smooth(r, 420, 1500)
        y = y+out*34*(1+.6*fbm(x*.0016, z*.0016, 4, 11))*(1-.75*np.exp(-((np.arctan2(x, z)-np.arctan2(*TOWER))/.15)**4))
        # Table mountains: a cap of hard rock, a wall, a foot of rubble.
        m = fbm(x*.00085+3.1, z*.00085+1.7, 4, 21)*.5+.5
        m = m+.10*fbm(x*.006, z*.006, 4, 23)
        # Behind the tower the land stays low: it stands against the sky.
        gap = np.exp(-((np.arctan2(x, z)-np.arctan2(*TOWER))/.15)**4)
        k = smooth(r, 900, 1500)*(1-.97*gap)
        foot, wall = smooth(m, .52, .60), smooth(m, .585, .612)
        y = y+k*(46*foot+92*wall+34*smooth(m, .655, .672)+5*fbm(x*.02, z*.02, 4, 25))
        return y

    def mix(x, z, y, up):
        r = np.hypot(x, z)
        steep = smooth(1-up, .10, .28)
        return np.clip(drift(x, z)*.95+.7*smooth(r, 500, 900)*(1-steep), 0, 1), steep*smooth(r, 300, 500)

    S.terrain(height, [(4, .015625), (14, .0546875), (64, .4), (300, 1.875), (900, 7.03125), (2350, 14.6875)], 'pan', mix)

    # The outcrop, left of the lens, and what lies about.
    r = np.random.default_rng(3)
    for k in range(7):
        S.rock(f'rock{k}', 100+k, (1, r.uniform(.55, .9), r.uniform(.8, 1.2)), 'boulder', rough=.5, cuts=11, detail=5 if k < 3 else 4, sink=.18)
    for x, z, s, k in ((-3.4, 5.2, 3.1, 0), (-5.4, 7.0, 4.6, 1), (-2.2, 7.6, 2.0, 2), (-7.6, 5.6, 3.4, 3), (-4.4, 3.6, 1.1, 4), (-1.7, 5.7, .7, 5), (-3.0, 3.9, .45, 6), (-6.6, 9.4, 3.9, 0)):
        S.put(f'rock{k}', x, None, z, r.uniform(0, 360), s)
    for _ in range(260):
        a, d = r.uniform(0, 6.283), 2.2*(1+r.pareto(1.1))
        if d < 160:
            s = r.uniform(.03, .16)*(1+d*.02)
            S.put(f'rock{r.integers(3, 7)}', d*np.sin(a), None, d*np.cos(a), r.uniform(0, 360), s)

    # From nine hundred and fifty metres: a ridge of black rock along the lower edge of the picture, sixty metres before a long lens (shot 7).
    q = np.random.default_rng(21)
    along = np.array([TOWER[0]+41., TOWER[1]+301.])/np.hypot(TOWER[0]+41., TOWER[1]+301.)
    for k in range(17):
        a, d = -52+k*6.6+q.uniform(-2, 2), 60+q.uniform(-7, 9)
        x, z = -41+along[0]*d+along[1]*a, -301+along[1]*d-along[0]*a
        S.put(f'rock{q.integers(0, 3)}', x, None, z, q.uniform(0, 360), 9.5+3.6*np.sin(k*.9+.6)+q.uniform(-1.2, 1.2))

    tower(S)
    S.mark('tower', TOWER[0], None, TOWER[1], 180)
    S.mark('lens', 0, None, 0, 0)
    S.sky(hour=11.4, cloud=.05, wind=.15, day=196)


def tower(S):
    """Thirty metres of steel lattice, a tin hut on it, a stair of cable drums and sheds at its foot."""
    V, F = [], []
    from setkit import tube

    def bar(a, b, w):
        nonlocal V, F
        v, f = tube([a, b], w, 4)
        F += (f+len(V)).tolist()
        V += v.tolist()
    top, foot, high, n = 2.4, 5.2, 30., 9
    leg = lambda k, y: np.array([(foot+(top-foot)*y/high)*(1 if k in (0, 1) else -1), y, (foot+(top-foot)*y/high)*(1 if k in (0, 3) else -1)])
    for k in range(4):
        bar(leg(k, 0), leg(k, high), .16)
        for i in range(n):
            y0, y1 = high*i/n, high*(i+1)/n
            bar(leg(k, y0), leg((k+1) % 4, y1), .06)
            bar(leg((k+1) % 4, y0), leg(k, y1), .06)
            bar(leg(k, y1), leg((k+1) % 4, y1), .07)
    # One of the town's metals for all of it, tinted: it stands six hundred metres off, and every picture more costs eight packed megabytes.
    S.mesh('tower', V, F, 'corrugated', smooth_=0, far=4000.)
    S.box('hut', 5.6, 3.2, 5.6, 'corrugated', far=4000.)
    S.box('roof', 6.4, .18, 6.4, 'corrugated', far=4000.)
    S.box('shed', 9., 3.4, 5., 'corrugated', far=4000.)
    x, z = TOWER
    y = float(S.height(x, z))
    S.put('tower', x, y, z, 0, TALL, tint='#6b655e')
    S.put('hut', x, y+30*TALL, z, 0, TALL, tint='#b9b4a6')
    S.put('roof', x, y+33.2*TALL, z, 0, TALL, tint='#8a5a3e')
    for dx, dz, a in ((-31, 8, 12), (-46, -3, 95), (28, 14, -20)):
        S.put('shed', x+dx, None, z+dz, a, tint='#a9a48f')
