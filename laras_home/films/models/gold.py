"""What lies under the hill: a stepped pyramid of gold plates, and something behind them that shines. The two sides that the hill has let go
(east, south) are plates on hinges: they open at the foot and shut again, one course after the other, like gills.
Clips: still, breathe (3.6 s, over and over), gasp (all at once, wide, then shut: the light goes in), broken (it bursts: from 0 s the blow,
from 6 s what is left stands open), gone. Its shape is sets/island.py's."""
import numpy as np

import flying
from modelkit import BOTH_SIDES, GLOW, qaxis
from art4 import FOLDER, art, grey
from setkit import load, smooth, tiling

SIDE = 1024
isle = load('island')
COURSES = 9


def canals(n=1024, seed=3):
    """Plates with a maze of straight canals: height 0..1. The ordered picture, or one by program."""
    if (FOLDER/'gold_canals.png').exists():
        return art('gold_canals', n, 'L')
    r = np.random.default_rng(seed)
    k = 64
    way = np.zeros((k, k), np.float32)
    for _ in range(46):                                              # walks that turn at right angles
        x, y = r.integers(0, k, 2)//2*2
        d = r.integers(0, 4)
        for _ in range(r.integers(4, 13)):
            for _ in range(2*r.integers(1, 5)):
                way[y % k, x % k] = 1
                x, y = x+(1, 0, -1, 0)[d], y+(0, 1, 0, -1)[d]
            d = (d+(1 if r.random() < .5 else 3)) % 4
    big = np.kron(way, np.ones((n//k, n//k), np.float32))
    from scipy import ndimage
    soft = ndimage.uniform_filter(big, 5, mode='wrap')
    tier = np.kron((r.random((16, 16)) > .72).astype(np.float32), np.ones((n//16, n//16), np.float32))
    h = .62-.42*smooth(soft, .25, .8)+.16*ndimage.uniform_filter(tier, 5, mode='wrap')*(1-soft)
    edge = np.minimum.reduce([np.arange(n) % (n//2), n//2-1-np.arange(n) % (n//2)])
    seam = np.minimum(edge[:, None], edge[None])
    return np.clip(h*smooth(seam, 1, 6)+.012*tiling(n, 5, 1., 20, 400), 0, 1).astype(np.float32)


def build(M):
    h = canals()
    grime = tiling(SIDE, 21, 2.4, 1, 40)
    wear = tiling(SIDE, 22, 1.2, 8, 400)
    low = smooth(-h, -.45, -.12)                                     # the canals are dark with age
    skin = art('gold_skin', SIDE)
    dents = grey(skin)
    c = np.array([1.12, .74, .20], np.float32)*(skin/skin.mean((0, 1))*.45+.55)*(1+.03*wear[..., None])*(1-.55*low[..., None])
    h = np.clip(h*.94+.05*dents, 0, 1)
    c = c*(1-.22*np.clip(grime, 0, 2)[..., None]*np.array([.5, .8, 1.]))
    M.material('gold', colour=np.clip(c, 0, 1), high=h, rough=np.clip(.30+.05*grime+.04*wear+.14*(1-dents)+.25*low, .12, .8), metal=.62, relief=.32, metres=9.)
    M.material('dark', colour=(.10, .07, .035), rough=.5, metal=.7)
    q = abs(tiling(SIDE, 31, 2.0, 2, 60))                              # what shines: a melt under a crust, white in the cracks
    q = np.exp(-(q/.16)**2)*.8+.35*np.clip(.5+.5*tiling(SIDE, 32, 2.4, 1, 12), 0, 1)
    q = np.clip(q, 0, 1)[..., None]
    M.material('light', colour=np.array([.34, .085, .012])*(1-q)+np.array([1., .80, .42])*q, emit=5.5, flags=GLOW | BOTH_SIDES)

    high, foot, top = isle.TOP/COURSES, isle.FOOT, isle.HALF_TOP
    lean = (foot-top)/isle.TOP
    ledge = .42*high*lean                                            # of each course: how much of its depth is the step
    bones, hinge, out = [], [], []                                   # name, place, outward side
    r = np.random.default_rng(12)

    def half(k):                                                     # half the side of course k at its foot
        return foot-k*high*lean

    # behind everything: what shines; and the sides nobody sees, in one piece
    for k in range(COURSES):
        a, b, y0, y1 = half(k)-1.1, half(k)-(high*lean-ledge)-1.1, k*high, (k+1)*high
        P = [(-a, y0, -a), (a, y0, -a), (a, y0, a), (-a, y0, a), (-b, y1, -b), (b, y1, -b), (b, y1, b), (-b, y1, b)]
        # south, east
        M.mesh(P, [(0, 1, 5), (0, 5, 4), (1, 2, 6), (1, 6, 5)][0:0]+[(0, 5, 1), (0, 4, 5), (1, 6, 2), (1, 5, 6)], 'light', uv=[((x+z)/34., -y/34.) for x, y, z in P])
        M.mesh([(x*1.0, y, z*1.0) for x, y, z in P], [(2, 7, 3), (2, 6, 7), (3, 4, 0), (3, 7, 4)], 'gold', uv=[(x/9., -y/9.) for x, y, z in P])
        t = half(k+1) if k+1 < COURSES else top
        s = b+1.1
        for q in ([(-s, y1, -s), (s, y1, -s), (t, y1, -t), (-t, y1, -t)], [(s, y1, -s), (s, y1, s), (t, y1, t), (t, y1, -t)], [(s, y1, s), (-s, y1, s), (-t, y1, t), (t, y1, t)], [(-s, y1, s), (-s, y1, -s), (-t, y1, -t), (-t, y1, t)]):
            M.mesh(q, [(0, 2, 1), (0, 3, 2)], 'gold', uv=[(p[0]/9., p[2]/9.) for p in q], smooth_=0)

    plates = []
    for side in range(2):                                            # 0 south (looks to -z), 1 east (looks to +x)
        for k in range(COURSES):
            a0, a1 = half(k), half(k)-(high*lean-ledge)
            y0, y1 = k*high+.05, (k+1)*high-.05
            n = max(2, int(round(2*a0/9.5)))
            for i in range(n):
                u0, u1 = -1+2*i/n, -1+2*(i+1)/n
                gap = .16
                if side == 0:
                    q = [(u0*a0+gap, y0, -a0), (u1*a0-gap, y0, -a0), (u1*a1-gap, y1, -a1), (u0*a1+gap, y1, -a1)]
                else:
                    q = [(a0, y0, u0*a0+gap), (a0, y0, u1*a0-gap), (a1, y1, u1*a1-gap), (a1, y1, u0*a1+gap)]
                plates.append((side, k, i, q))
    for w, (side, k, i, q) in enumerate(plates):
        q = [np.array(p) for p in q]
        V, F, UV, n = flying.slab(*q, .75)
        want = np.array([(0, 0, -1), (1, 0, 0)][side], float)
        if n@want < 0:                                               # the other way round: seen from inside
            V, F, UV, n = flying.slab(q[1], q[0], q[3], q[2], .75)
        at = (q[2]+q[3])/2                                           # hangs on its upper edge
        b = M.bone(f'p{side}_{k}_{i}', at=at)
        off = r.integers(0, 8, 2)/8.
        M.mesh(V, F, 'gold', uv=UV/9.+off, bone=b, smooth_=0)
        bones.append(b); hinge.append(at); out.append(want)
    # The flat top: a slab with a square mouth, out of which the light stands.
    for i, (dx, dz) in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0))):
        o, u = top-.1, 4.2
        e = np.array([dx, 0, dz], float)
        s = np.array([dz, 0, -dx], float)
        q = [e*u-s*u, e*u+s*u, e*o+s*o, e*o-s*o]
        q = [p+np.array([0, isle.TOP+.5, 0]) for p in q]
        V, F, UV, n = flying.slab(q[3], q[2], q[1], q[0], 1.2)
        if n[1] < 0:
            V, F, UV, n = flying.slab(q[2], q[3], q[0], q[1], 1.2)
        b = M.bone(f'top_{i}', at=e*(top+u)/2+np.array([0, isle.TOP, 0]))
        M.mesh(V, F, 'gold', uv=UV/9., bone=b, smooth_=0)
        bones.append(b); hinge.append(e*(top+u)/2+np.array([0, isle.TOP, 0])); out.append(e)
    M.mesh([(-4.2, isle.TOP-2, -4.2), (4.2, isle.TOP-2, -4.2), (4.2, isle.TOP-2, 4.2), (-4.2, isle.TOP-2, 4.2)], [(0, 2, 1), (0, 3, 2)], 'light', uv=[(0, 0), (.25, 0), (.25, .25), (0, .25)])
    M.spot('mouth', at=(0, isle.TOP, 0))

    hinge, out = np.array(hinge), np.array(out)
    rest = np.array(M.rest, float)
    B = len(rest)
    first = B-len(bones)
    axis = np.cross(out, (0, 1, 0))                                  # turning about it lifts the foot outwards
    course = np.array([p[1] for p in plates]+[COURSES]*4)
    some = np.array([p[1]*3+p[2]*5+p[0]*2 for p in plates]+[0]*4) % 7/7.

    def opened(deg):                                                 # frames x plates, degrees
        deg = np.asarray(deg, float)
        rows = np.tile(rest, (len(deg), 1, 1))
        rows[:, first:, 3:] = qaxis(np.broadcast_to(axis, deg.shape+(3,)), np.radians(deg))
        return rows
    fps = 24
    M.clip('still', rest[None], fps)
    t = np.arange(int(3.6*fps))/fps/3.6
    wave = lambda u: np.maximum(np.sin(6.2831853*u), 0)**1.6         # half the time it is shut
    M.clip('breathe', opened(23*wave(t[:, None]-(COURSES-course)*.035-some*.03)*np.where(course < COURSES, 1, 0)), fps, loop=True)
    t = np.arange(int(2.4*fps)+1)/fps
    M.clip('gasp', opened((36*smooth(t, 0, .55)*(1-smooth(t, .95, 1.12))+3*np.sin(t*60)*(t > 1.1)*np.exp(-(t-1.1)*6))[:, None]*np.where(course < COURSES, .7+.6*some, 0)), fps)

    # It bursts from above and behind the plates; what stands lowest stays, bent outwards.
    n = len(bones)
    stay = (course <= 2) | ((course <= 4) & (some > .6))
    v = out*r.uniform(9, 26, n)[:, None]+r.normal(size=(n, 3))*5
    v[:, 1] = r.uniform(12, 38, n)*(1+.35*(course/COURSES))
    spin = np.concatenate([r.normal(size=(n, 3)), r.uniform(.2, 1.1, n)[:, None]], 1)
    fly = flying.thrown(rest[first:], v, spin, (COURSES-course)*.05+r.uniform(0, .2, n), 9, 20)
    t = np.arange(len(fly))/20.
    bent = opened((r.uniform(30, 95, n)*np.where(stay, 1, 0))*(smooth(t, .1, .7)*(1+.12*np.exp(-t*2)*np.sin(t*9)))[:, None])
    rows = bent.copy()
    rows[:, first:][:, ~stay] = fly[:, ~stay]
    M.clip('broken', rows, 20)
    v = out*r.uniform(20, 60, n)[:, None]+r.normal(size=(n, 3))*14
    v[:, 1] = r.uniform(18, 62, n)
    rows = np.tile(rest, (len(t), 1, 1))
    rows[:, first:] = flying.thrown(rest[first:], v, spin, r.uniform(0, .18, n), 9, 20)
    rows[:, 0, 1] = -90*smooth(t, .3, 2.2)                           # and the rest of it goes down: the root takes the core along
    rows[:, first:, 1] -= rows[:, :1, 1]                             # (the plates in the air do not follow it)
    M.clip('gone', rows, 20)
