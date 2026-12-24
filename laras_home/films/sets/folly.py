"""Greece before sunrise is over: a dry river, bare mountains, a pillar of rock with a small monastery on it. For before_folly.film.

The river bed at 0 0 0; the pillar stands at P, its top at TOP metres. On its south side the terrace: the edge at z EDGE, the green doors at z DOOR, x P[0]. Marks: river, edge, doors, fire.
"""
import math

import numpy as np
from scipy import ndimage

from carpentry import Work
from painted import painted
from setkit import fbm, smooth, tiling, value

SIDE = 1024
P, TOP = (22., 168.), 118.
EDGE, DOOR = P[1]-24., P[1]-16.


def picture(n, base, tone, seed, slope=1.8, crack=.3, stretch=(1, 1)):
    """Rock or grit out of noise: colour, height, roughness."""
    a, b, c = tiling(n, seed, slope, 1, 200, stretch), tiling(n, seed+1, 1.1, 8, 500), tiling(n, seed+2, 2.4, 2, 90, stretch)
    k = np.exp(-(c/.07)**2)*crack
    q = np.asarray(base, np.float32)/255*(1+.16*a[..., None]*np.asarray(tone, np.float32)+.07*b[..., None])*(1-.55*k[..., None])
    return dict(colour=np.clip(q, 0, 1), high=np.clip(.5+.13*a+.05*b-.5*k, 0, 1), rough=np.clip(.86-.05*b, 0, 1))


def bed(x, z):
    """How far beside the middle of the river."""
    return x-9*np.sin(z*.021)+14*np.sin(z*.0063+1)-14*math.sin(1)


def height(x, z):
    x, z = np.asarray(x, float), np.asarray(z, float)
    b = np.abs(bed(x, z))
    y = .10*fbm(x*.5, z*.5, 4, 3)+.35*fbm(x*.09, z*.09, 3, 4)+smooth(b, 9, 60)*(7+9*fbm(x*.017, z*.017, 5, 5))
    ridge = fbm(x*.0021+4.2, z*.0021+.7, 6, 7, .52, ridged=True)
    room = smooth(np.hypot(x-P[0]*.4, z-P[1]), 90, 420)                                  # round the pillar
    y = y+smooth(b, 60, 620)*(ridge**1.4*330+24)*(.25+.75*room)
    ahead = np.maximum(smooth(z, 520, 1200), smooth(-z, 700, 1500))*(ridge**1.2*260+90)
    y = np.maximum(y, y*.35+ahead)
    y = y*(1-.92*smooth(np.hypot(x, z), 2300, 2560))                                      # the corners of the land lie low: past 2.7 km the haze burns out, and a white fleck stood on the ridge of 24
    return y+52*np.exp(-((x-843)**2+(z-224)**2)/42.**2)          # a notch in the eastern ridge stopped: through it the sun of 23 lit one single patch, a chip of paper on the far slope


def mix(x, z, y, up):
    steep, off = smooth(1-up, .10, .30), smooth(np.abs(bed(x, z)), 5, 16)
    grass = off*(1-steep)*smooth(value(x*.03, z*.03, 5)*.6+value(x*.3, z*.3, 6)*.4, .45, .7)
    return (1-off)*.95+.35*off*(1-steep)*value(x*.05, z*.05, 3), grass


def turned_out(V, F, up=False):
    """Every face away from the pillar's upright middle (or upwards)."""
    V, F = np.asarray(V, float), np.asarray(F)
    a, b, c = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
    n = -np.cross(b-a, c-a)
    o = (a+b+c)/3-(P[0], 0, P[1])
    o[:, 1] = 0
    bad = n[:, 1] < 0 if up else (n*o).sum(1) < 0
    F = F.copy()
    F[bad] = F[bad][:, ::-1]
    return F


def pillar(S):
    """Old sea bed that stayed when the rest went: steep, fluted, a skirt of rubble; three ledges that run part of the way round, a cleft on the side one comes from,
    a head that hangs over a little, and no side like the other."""
    m, k = 190, 330
    Y, A = np.meshgrid(np.linspace(-6, TOP, m), np.linspace(0, math.tau, k, endpoint=False), indexing='ij')
    u, c, s = np.clip(Y/TOP, 0, 1), np.cos(A), np.sin(A)
    R = 24.5+30*(1-u)**2.6+6.5*np.sin(u*3.1)**2
    flute = fbm(c*5+60, s*5+Y*.012, 4, 51, ridged=True)*.6+fbm(c*3+7, s*3+Y*.02, 5, 52)*.4
    ledge = fbm(c*1.2+9, Y*.09, 4, 53)
    much = smooth(1-u, 0, .10)
    R = R*(1+(.30*(flute-.25)+.10*ledge)*much)+1.2*fbm(c*14, s*14+Y*.3, 3, 54)*much
    wave = 2.2*fbm(c*2+3, s*2+1, 3, 55)
    for at, from_, wide, out in ((.31, 150, 95, 6.5), (.55, 235, 80, 5.0), (.77, 165, 70, 3.6)):      # below a ledge the rock stands further out, on it lies rubble
        lobe = smooth(np.cos(A-math.radians(from_)), math.cos(math.radians(wide)), math.cos(math.radians(wide*.55)))
        h = Y-(at*TOP+wave*2.2+7*np.sin(A-math.radians(from_)))
        R = R+lobe*out*(1-smooth(h, -1.2, 1.0))*(1-.6*smooth(-h, 4, 30))+lobe*1.3*np.exp(-((h+.6)/1.4)**2)*fbm(c*22, s*22, 2, 56)
    cleft = math.radians(196)+.10*np.sin(Y*.05)+.05*np.sin(Y*.17+1)                       # from the head down to the skirt, narrower where a block is jammed in it
    d = (A-cleft+math.pi) % math.tau-math.pi
    R = R-(6.2*np.exp(-(d/.075)**2)+2.5*np.exp(-(d/.18)**2))*smooth(u, .16, .34)*(1-.55*np.exp(-((Y-71)/4.)**2))*(1-smooth(u, .955, .985))
    R = R+2.0*np.exp(-((u-.925)/.035)**2)*(1+.4*np.sin(A*3+1))                            # the head's brow
    lean = 6.*np.sin(u*2.4)*(1-smooth(u, .88, .99))
    Z = P[1]+R*c
    front = EDGE+.9-9*smooth(TOP-Y, 1.3, 4.2)                                            # its last three metres stand behind the terrace's own rock (brow); below that its shape is seen from the river
    Z = np.where((c < 0) & (Y > TOP-4.3), np.maximum(Z, front), Z)
    V = np.stack([P[0]+R*s-lean, np.minimum(Y, TOP-.06), Z], -1).reshape(-1, 3)          # its rim under the slabs: level with them it drew a dotted line across the terrace
    i, j = np.meshgrid(np.arange(m-1), np.arange(k), indexing='ij')
    a, b = (i*k+j).ravel(), (i*k+(j+1) % k).ravel()
    F = np.concatenate([np.stack([a, b, b+k], 1), np.stack([a, b+k, a+k], 1)])          # all one way round: asked triangle by triangle, those deep in the cleft turned inwards, and the sky shone through the rock
    nrm = -np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
    if (nrm*(V[F].mean(1)-[P[0], 0, P[1]])*[1, 0, 1]).sum() < 0:
        F = F[:, ::-1]
    hollow = np.clip((R-ndimage.gaussian_filter(R, (5, 4), mode=('nearest', 'wrap')))/2.2, -1, 1)           # darker where it goes in, paler where it stands out
    tone = 1+.16*fbm(c*2.2+4, s*2.2+Y*.018, 4, 57)+.10*fbm(c*7, s*7+Y*.05, 3, 58)+.17*hollow
    warm = np.clip(.5+.5*fbm(c*1.6+9, s*1.6+Y*.03, 3, 59), 0, 1)[..., None]
    tint = np.clip(tone[..., None]*(np.array([.80, .79, .77])*(1-warm)+np.array([.92, .83, .70])*warm), .2, 1)
    S.mesh('pillar', V, F, 'crag', smooth_=60, far=5000, tint=tint.reshape(-1, 3), ao=np.clip(.80+.30*hollow, .35, 1).reshape(-1))
    S.put('pillar', 0, 0, 0)
    n = 64
    a = np.linspace(0, math.tau, n, endpoint=False)
    top = np.concatenate([[(P[0], TOP-.02, P[1])], np.stack([P[0]+24.4*np.sin(a), 0*a+TOP-.02, np.maximum(P[1]+24.4*np.cos(a), EDGE+.4)], 1)])          # not before the coping: its rim lay on the bevel as white dashes
    S.mesh('pillartop', top, turned_out(top, [(0, 1+i, 1+(i+1) % n) for i in range(n)], up=True), 'slab', smooth_=0, tint=np.tile([.80, .72, .60], (n+1, 1)))
    S.put('pillartop', 0, 0, 0)


def house(S):
    """The monastery: a white church with a dome, a square belfry, cells with tiled roofs round it, walls that grow out of the rock."""
    w = Work()
    x0, z0 = P
    white, stone, tile = (.86, .80, .68), (.62, .57, .48), (.62, .30, .18)

    def hut(x, z, wide, deep, high, yaw, roof=1.6):
        q = Work()
        a, b, d = wide/2, wide/2+.3, deep/2+.3
        q.box((-a, -2, -deep/2), (a, high, deep/2), 'stucco', white, skip='d')
        q.quad((-b, high, -d), (b, high, -d), (b, high+roof, 0), (-b, high+roof, 0), 'tiles', tile)
        q.quad((b, high, d), (-b, high, d), (-b, high+roof, 0), (b, high+roof, 0), 'tiles', tile)
        for s in (-1, 1):
            q.add([(s*a, high, -deep/2), (s*a, high, deep/2), (s*a, high+roof, 0)], [(0, 1, 2)] if s > 0 else [(0, 2, 1)], 'stucco', white)
        k = max(1, int(wide/2.4))
        for i in range(k):
            xx = -a+(i+.5)*wide/k
            q.box((xx-.35, high*.45, -deep/2-.03), (xx+.35, high*.45+1.1, -deep/2+.02), 'gloss', (.02, .02, .02), skip='b')
        w.join(q, (x, TOP, z), yaw)
    hut(x0-11, z0-3, 9, 7, 6.5, 6)
    hut(x0+12, z0-2, 8, 7, 5.2, -8)
    hut(x0-9, z0+8, 11, 7, 8.4, 14)
    hut(x0+9, z0+9, 12, 7, 7.0, -12)
    w.box((x0-7, TOP, z0-8), (x0+7, TOP+10.5, z0+12), 'stucco', white, skip='d')           # the church
    w.box((x0-7.3, TOP+10.5, z0-8.3), (x0+7.3, TOP+11.1, z0+12.3), 'limestone', stone)
    w.lathe([(4.6, 0), (4.6, 3.2), (4.9, 3.3), (4.7, 3.7), (4.2, 5.6), (2.9, 7.2), (1.3, 8.1), (0, 8.4)], 'tiles', (.66, .36, .22), sides=32, at=(x0, TOP+11, z0+3))
    w.lathe([(.08, 0), (.05, 1.8), (0, 1.8)], 'gilt', sides=8, at=(x0, TOP+19.3, z0+3))
    w.box((x0-.5, TOP+20.4, z0+2.95), (x0+.5, TOP+20.5, z0+3.05), 'gilt')
    bx, bz = x0+8.2, z0-5.                                                               # the belfry
    w.box((bx-2, TOP, bz-2), (bx+2, TOP+13.5, bz+2), 'stucco', white, skip='d')
    for sx in (-1, 1):
        for sz in (-1, 1):
            w.box((bx+sx*1.6-.4, TOP+13.5, bz+sz*1.6-.4), (bx+sx*1.6+.4, TOP+17, bz+sz*1.6+.4), 'stucco', white)
    w.box((bx-2.3, TOP+17, bz-2.3), (bx+2.3, TOP+17.5, bz+2.3), 'limestone', stone)
    w.lathe([(3.1, 0), (1.6, 1.4), (0, 3.4)], 'tiles', tile, sides=4, at=(bx, TOP+17.5, bz), a0=45, a1=405)
    w.lathe([(.55, 0), (.5, .2), (.34, .8), (0, 1.)], 'copper', sides=16, at=(bx, TOP+14.8, bz))
    # seen from the river it has to look over the edge: higher than such houses are
    big = Work().join(w, (0, 0, 0))
    V = [(v-(x0, TOP, z0))*(1.12, 1.75, 1.12)+(x0, TOP, z0+1.5) for v in big.v]
    big.v = V
    big.into_set(S, 'monastery', smooth_=40, far=5000)


def brow(S):
    """The rock under the terrace's edge, as near as the lens of 23 comes to it: flutes, beds and grit in the mesh itself, always 10 cm behind the coping.
    No wider than the terrace, round at its corners, and within five metres it has gone back into the pillar: from the river the peak must stay a peak (DIRECTOR, 22 and 90)."""
    n, m = 230, 48
    t = np.linspace(0, 1, m)
    Y, X = np.meshgrid(-.12-4.9*t**1.3, np.linspace(-13.4, 13.4, n), indexing='ij')
    f = 1.*fbm(X*.42+3, Y*.10, 4, 61, ridged=True)+.55*fbm(X*.9, Y*.55+X*.12, 4, 62)+.30*fbm(X*2.1, Y*2.6, 4, 63)
    lo, hi = np.percentile(f, (2, 98))
    f = np.clip((f-lo)/(hi-lo), 0, 1)
    bed_ = Y*1.15+.5*fbm(X*.25, Y*.2, 3, 64)                                              # beds of a hand's height to a man's: each a little further back than the one above
    f = f*.80+.20*(1-(bed_ % 1.))
    d = -.12+1.0*(1-f)
    back_ = 5.5*smooth(-Y, 1.7, 5.0)+5.5*smooth(np.abs(X), 11.7, 13.4)
    V = np.stack([P[0]+X, TOP+Y, EDGE+d+back_], -1)
    back = V[0].copy()
    back[:, 2] = np.maximum(back[:, 2]+.5, EDGE+1.45)
    V = np.concatenate([back[None], V]).reshape(-1, 3)
    i, j = np.meshgrid(np.arange(m), np.arange(n-1), indexing='ij')
    a = (i*n+j).ravel()
    F = np.concatenate([np.stack([a, a+1, a+n+1], 1), np.stack([a, a+n+1, a+n], 1)])
    nrm = -np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
    if nrm[len(F)//4:, 2].sum() > 0:
        F = F[:, ::-1]
    hollow = np.clip((ndimage.gaussian_filter(d, 5)-d)/.22, -1, 1)
    tone = (.98+.14*fbm(X*.3, Y*.3, 4, 65)+.16*hollow)[..., None]*np.array([.92, .85, .74])
    grow = lambda q: np.concatenate([q[:1], q])
    S.mesh('brow', V, F, 'cliff', smooth_=50, far=900, tint=np.clip(grow(tone), .2, 1).reshape(-1, 3), ao=np.clip(grow(.78+.30*hollow), .35, 1).reshape(-1))
    S.put('brow', 0, 0, 0)


def terrace(S):
    """Where she arrives: a wall of old blocks, the green bronze doors between two buttresses, a step, the edge."""
    x, y, zd, ze = P[0], TOP, DOOR, EDGE
    w = Work()
    stone, pale = (.62, .60, .50), (.78, .74, .60)
    w.box((x-13, y-.10, ze), (x+13, y, zd+1), 'yorkstone', (.74, .68, .57), skip='b')          # flagstones, older than the doors
    w.box((x-13, y-.55, ze-.22), (x+13, y+.02, ze+.55), 'limestone', stone, bevel=.05)
    for a, b in ((-13, -1.9), (1.9, 13)):
        w.box((x+a, y, zd), (x+b, y+7.5, zd+2), 'rustic', pale)
        w.box((x+a, y, zd-.18), (x+b, y+.75, zd), 'limestone', stone)
        w.box((x+a, y+7.5, zd-.25), (x+b, y+8., zd+2), 'limestone', stone)
    for s in (-1, 1):
        w.box((x+s*2.45-.55, y, zd-.75), (x+s*2.45+.55, y+6.4, zd+.4), 'limestone', pale, bevel=.04)
        w.box((x+s*2.45-.65, y, zd-.85), (x+s*2.45+.65, y+.5, zd+.4), 'limestone', stone, bevel=.04)
    w.box((x-1.9, y+4.9, zd-.10), (x+1.9, y+7.5, zd+2), 'rustic', pale)
    w.box((x-3.3, y+6.3, zd-1.), (x+3.3, y+6.9, zd+.4), 'limestone', stone, bevel=.05)
    w.box((x-1.9, y, zd-.05), (x+1.9, y+.10, zd+.6), 'limestone', stone)
    w.box((x-1.95, y-.05, zd+.45), (x+1.95, y+4.95, zd+.60), 'coalwood')          # night behind the doors: through the seam between them one saw the sky
    w.into_set(S, 'terrace', smooth_=25)
    d = Work()
    for s in (-1, 1):
        a, b = sorted((s*.015, s*1.88))
        d.box((a, .10, 0), (b, 4.88, .12), 'copper', (.62, .80, .68), skip='b')
        for i in range(5):
            xx = a+(i+.5)*(b-a)/5
            d.box((xx-.16, .16, -.035), (xx+.16, 4.82, 0), 'copper', (.56, .74, .64), bevel=.012)
            for yy in np.linspace(.45, 4.6, 10):
                d.lathe([(.032, 0), (.026, .018), (0, .028)], 'gilt', (.7, .7, .6), sides=10, at=(xx, yy, -.035), pitch=90)
        t = np.linspace(0, math.tau, 25)
        d.tube(np.stack([s*.42+.20*np.sin(t), 1.75+.20*np.cos(t), 0*t-.10], 1), .020, 'gilt', sides=8, cap=False)
        d.lathe([(.07, 0), (.05, .05), (0, .07)], 'gilt', sides=14, at=(s*.42, 1.95, -.035), pitch=90)
    d.into_set(S, 'doors', at=(x, y, zd+.02), smooth_=30)


def camp(S):
    """Last night's fire. (The tin beside it is a model of its own, tin_can.py: she picks it up.)"""
    x, y, zd = P[0], TOP, DOOR
    f, r = Work(), np.random.default_rng(2)
    a = 0.
    for i in range(12):                                      # stones of the place, each another size, some half in the ground; black on the side of the fire
        k = r.uniform(.13, .25)*(1.35 if i in (3, 8) else 1)
        a += (k*.5+.055)/.31*1.02
        q, n = .30+r.uniform(-.02, .045), f'stone{r.integers(0, 6)}'
        X, Z, yaw = x-.75+q*math.cos(a), zd-2.3+q*math.sin(a), r.uniform(0, 360)
        down = -.45*k if i in (2, 7) else -.05*k
        S.put(n, X, y+down, Z, yaw, k, tint=('#8d8272', '#7c7265', '#988b78')[i % 3])
        S.put('soot'+n[5:], X-.030*math.cos(a), y+down+.004, Z-.030*math.sin(a), yaw, k*.93)
        a += (k*.5+.02)/.31
        if a > math.tau-.25:
            break
    for i in range(6):
        a = r.uniform(0, math.tau)
        f.tube([(.26*math.cos(a), .03, .26*math.sin(a)), (-.06*math.cos(a), .10+.02*i, -.05*math.sin(a))], .022, 'coalwood', sides=7)
    f.lathe([(.27, 0), (.20, .015), (0, .03)], 'ash', sides=20)
    f.into_set(S, 'fire', at=(x-.75, y, zd-2.3), smooth_=50)


def build(S):
    n = SIDE
    S.ground_material('land', painted('crag_grey', lambda: picture(n, (112, 104, 88), (1., .95, .8), 11, 1.9, .4), .30), painted('river_stones', lambda: picture(n, (138, 128, 100), (.9, 1., 1.1), 21, 1.2, .0), .09, .9),
                      dict(relief=.08, **picture(n, (96, 98, 66), (1.1, .9, .7), 31, 1.4, .0)), metres=5.)
    S.material('crag', like=('land', 0), metres=34.)          # the picture was drawn for ten metres of cliff; on a hundred its streaks stood in rows
    S.material('slab', like=('land', 0), metres=2.4)
    S.material('cliff', like=('land', 0), metres=9.)
    S.material('coalwood', colour=(.018, .015, .013), rough=1.)
    S.material('ash', colour=(.10, .095, .09), rough=1.)
    S.terrain(height, [(12, .1875), (48, .75), (320, 5.), (1100, 17.1875), (2350, 36.71875)], 'land', mix, patch=64)
    pillar(S)
    house(S)
    brow(S)
    terrace(S)
    r = np.random.default_rng(4)
    for k in range(6):
        size = (1, r.uniform(.5, .8), r.uniform(.7, 1.2))
        S.rock(f'stone{k}', 40+k, size, 'slab', rough=.4, cuts=12, detail=4, sink=.25)
        S.rock(f'soot{k}', 40+k, size, 'coalwood', rough=.4, cuts=12, detail=3, sink=.25)
    camp(S)
    for _ in range(420):
        z = r.uniform(-14, 110)
        x = r.normal(0, 9)-float(bed(0., z))
        s = r.uniform(.05, .35)*(1+abs(z)*.02)*(3 if r.random() < .06 else 1)
        if math.hypot(x, z) > .8+s and not (abs(x+.8) < 1.2+s and 1 < z < 10):
            S.put(f'stone{r.integers(0, 6)}', x, None, z, r.uniform(0, 360), s)
    S.mark('river', -.9, None, 6.5, 8)
    S.mark('edge', P[0], TOP, EDGE, 0)
    S.mark('doors', P[0], TOP, DOOR, 180)
    S.mark('fire', P[0]-.75, TOP, DOOR-2.3, 0)
    S.sky(hour=6.9, cloud=.55)
