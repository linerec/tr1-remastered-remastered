"""A desert viper of 1.2 m, made to be looked at from a hand's breadth: every scale is modelled in the picture and has one colour.

Clips: slide (goes by its path: a body that follows its own track), raise (the forepart lifts, the tongue asks), wary (stays raised, sways).
Everything drawn and counted here; no photograph.
"""
import numpy as np

from modelkit import BOTH_SIDES, WET, qmat
from setkit import smooth, tiling

SIDE = 1024
N = SIDE
LONG, HEAD = 1.16, .056                             # the body behind the head; the head
TILE = .32                                          # metres of body one picture covers
RINGS, ROUND = 420, 40
BONES = 60
COLS, ROWS = 29, 46                                 # scales round the body, rows in one picture (two rows a scale's length)


def girth(s):
    """Half the width at s metres behind the head."""
    k = s/LONG
    r = .0125+.0135*smooth(k, 0, .22)+.0015*np.sin(k*9)
    return r*(1-smooth(k, .50, .97)*.80)*(1-.75*smooth(k, .965, 1.))


def scales(cols, rows, keel, u_warp=None):
    """Tiles on a roof: -> height 0..1, the number of each scale's own middle (u, v), how near its edge (0 at it)."""
    u, v = np.meshgrid((np.arange(N)+.5)/N, (np.arange(N)+.5)/N)
    U, V = u*cols, v*rows
    high = np.zeros((N, N), np.float32)
    edge = np.zeros((N, N), np.float32)
    cu, cv = np.zeros((N, N), np.float32), np.zeros((N, N), np.float32)
    done = np.zeros((N, N), bool)
    base = np.floor(V).astype(int)
    for back in range(3, -2, -1):                   # who begins further forward lies on top
        r = base-back
        odd = (r % 2)*.5
        c = np.floor(U-odd+.5).astype(int)
        a = (U-odd-c)*2.                            # -1 .. 1 across one column
        b = (V-r)/3.1                               # 0 at its root .. 1 at its tip
        wide = 1.16*np.sqrt(np.clip(1-((b-.40)/.60)**2, 0, 1))*np.where(b < .4, 1, 1)
        e = np.minimum(wide-abs(a), (1-b)*2.2)
        hit = (~done) & (e > 0) & (b > 0) & (b < 1)
        h = .22+.62*b-.16*a*a+keel*np.exp(-(a/.13)**2)*smooth(b, .05, .5)*(1-smooth(b, .86, 1))
        h = h-.30*np.exp(-(e/.10)**2)
        high[hit], edge[hit] = h[hit], e[hit]
        cu[hit], cv[hit] = (((c+odd) % cols)/cols)[hit], (((r+1.3) % rows)/rows)[hit]
        done |= hit
    return np.clip(high, 0, 1), cu, cv, edge


def coat(cu, cv, seed):
    """Colour by a scale's own place. cu 0.5 is the ridge of the back, 0 and 1 the belly; cv along, four saddles a picture."""
    d = abs(cu-.5)*2                                # 0 back .. 1 belly
    r = np.random.default_rng(seed)
    own = r.uniform(-1, 1, (512, 512)).astype(np.float32)
    grain = own[(cu*511).astype(int), (cv*511).astype(int)]
    wob = own[7, (cv*97 % 1*511).astype(int)]*.02
    p = (cv*4+.02*np.sin(cv*50.3)) % 1.
    x = abs(p-.5)*2                                 # 0 in the middle of a saddle .. 1 between two
    half = .62-.36*smooth(d, .10, .40)+.10*np.exp(-((d-.33)/.07)**2)+wob
    s = smooth(half-x, -.03, .06)*(d < .50)
    rim = np.exp(-((half-x)/.085)**2)*(d < .53)
    pale = np.exp(-((half-x+.19)/.085)**2)*(d < .52)
    p2 = (cv*4+.5) % 1.                             # smaller spots on the flanks, between the saddles
    e = np.hypot((p2-.5)*2/.40, (d-.62)/.10)
    spot, spot_rim = smooth(1.05-e, -.05, .25), np.exp(-((e-1)/.22)**2)
    sand, brown, dark, light, belly = [np.array(c, np.float32) for c in ((186, 158, 122), (124, 82, 54), (46, 30, 24), (226, 204, 170), (232, 220, 198))]
    m = lambda a, b, k: a*(1-k[..., None])+b*k[..., None]
    c = np.broadcast_to(sand, cu.shape+(3,)).copy()
    c = m(c, light, .55*pale)
    c = m(c, brown*(1+.16*own[(cv*4).astype(int) % 4+3, 5])[..., None], s)
    c = m(c, dark, .86*rim)
    c = m(c, brown*.86, .85*spot)
    c = m(c, dark, .62*spot_rim)
    c = m(c, belly, smooth(d, .74, .86))
    c = m(c, dark*1.6, ((grain > .86) & (d > .5))*.55)
    c *= (1+.085*grain)[..., None]
    c *= (1.05-.13*np.exp(-(d/.10)**2))[..., None]  # the ridge a little darker
    return c


def skin():
    high, cu, cv, edge = scales(COLS, ROWS, .26)
    c = coat(cu, cv, 4)
    u = (np.arange(N)+.5)/N
    d = abs(u-.5)[None, :]*2
    # Under the belly lie broad plates, one behind the other.
    v = (np.arange(N)+.5)/N*ROWS/2
    f = (v % 1.)[:, None]
    plate = np.broadcast_to(.35+.5*f-.45*np.exp(-((f-1)/.05)**2)-.45*np.exp(-(f/.03)**2), (N, N))
    k = smooth(d, .80, .83)
    high = high*(1-k)+plate*k
    fine = tiling(N, 3, 1.2, 40, 900)
    lines = tiling(N, 9, .8, 100, 1000, (.18, 1.))   # each scale is finely grained along
    high = np.clip(high+.012*fine+.016*lines, 0, 1)
    skin_ = np.array([70, 46, 36], np.float32)      # between two scales one sees it
    gap = np.exp(-(edge/.075)**2)*(1-k)
    c = c*(1-.62*gap[..., None])+skin_*.62*gap[..., None]
    c = c*(.90+.16*smooth(high, .2, .9))[..., None]*(1+.025*lines[..., None])
    rough = np.clip(.46-.10*smooth(high, .4, .9)+.05*fine+.12*gap, .2, .9)
    return np.clip(c/255, 0, 1), high, rough


def plates(n, seed, nu, nv, jitter=.42):
    """Small scales of a head: cells that tile round (u) and end along (v). -> distance to the border, a number each, middle u and v."""
    u, v = np.meshgrid((np.arange(n)+.5)/n*nu, (np.arange(n)+.5)/n*nv)
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    r = np.random.default_rng(seed)
    P, C = .5+r.uniform(-jitter, jitter, (nv+4, nu, 2)), r.uniform(0, 1, (nv+4, nu))
    best, second = np.full((n, n), 9., np.float32), np.full((n, n), 9., np.float32)
    own, bu, bv = np.zeros((n, n), np.float32), np.zeros((n, n), np.float32), np.zeros((n, n), np.float32)
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            ii, jj = (i+a) % nu, np.clip(j+b+1, 0, nv+3)
            px, py = i+a+P[jj, ii, 0], j+b+P[jj, ii, 1]
            d = np.hypot(u-px, v-py).astype(np.float32)
            near = d < best
            second = np.where(near, best, np.minimum(second, d))
            own, bu, bv, best = np.where(near, C[jj, ii], own), np.where(near, px, bu), np.where(near, py, bv), np.where(near, d, best)
    return second-best, own, bu/nu, bv/nv


def mask():
    """The head's picture: u round (0.5 the crown), v from the neck to the nose."""
    e1, own1, u1, v1 = plates(N, 5, 40, 26)
    e2, own2, u2, v2 = plates(N, 6, 13, 9, .30)       # shields about nose and lips
    u, v = np.meshgrid((np.arange(N)+.5)/N, (np.arange(N)+.5)/N)
    d = abs(u-.5)*2
    lips = np.exp(-((d-.60)/.075)**2)*smooth(v, .20, .40)
    big = np.clip(smooth(v, .74, .84)+(lips > .5), 0, 1)
    e, own = np.where(big > .5, e2*.55, e1), np.where(big > .5, own2, own1)
    cu, cv = np.where(big > .5, u2, u1), np.where(big > .5, v2, v1)
    cd = abs((cu % 1.)-.5)*2
    high = np.clip(smooth(e, .02, .42)*.72+.10*own+.10, 0, 1)
    sand, dark, light, belly = [np.array(c, np.float32) for c in ((190, 162, 126), (58, 38, 30), (228, 208, 176), (232, 220, 198))]
    m = lambda a, b, k: a*(1-k[..., None])+b*k[..., None]
    c = np.broadcast_to(sand, (N, N, 3)).copy()
    # The dark band from the eye back to the corner of the jaw, pale above and below; two marks on the crown.
    line = .43+.13*(.60-cv)
    band = np.exp(-((cd-line)/.055)**4)*(cv < .66)*smooth(cv, -.05, .06)
    c = m(c, light, .75*np.exp(-((cd-line+.105)/.035)**2)*(cv < .70))
    c = m(c, dark, .92*band)
    crown = np.exp(-((cd-.16-.10*(1-cv))/.055)**4)*(cv < .52)
    c = m(c, dark*1.5, .80*crown)
    c = m(c, light, .55*lips*(1-band))
    c = m(c, belly, smooth(d, .72, .80))
    c *= (1+.16*(own-.5))[..., None]
    pit = np.hypot((d-.41)/.030, (v-.80)/.034)        # what feels warmth, between eye and nostril
    nose = np.hypot((d-.30)/.020, (v-.915)/.020)
    hole = np.exp(-pit**4)+np.exp(-nose**4)
    mouth = np.exp(-((d-.668)/.0085)**2)*smooth(v, .16, .26)*(1-smooth(v, .955, .985))
    dim = np.clip(1-.93*np.clip(hole, 0, 1)-.90*mouth, .03, 1)
    gap = 1-smooth(e, .0, .10)
    c = c*(1-.5*gap[..., None])*dim[..., None]
    high = np.clip(high*(1-hole)*(1-mouth)-.02, 0, 1)
    fine = tiling(N, 13, 1.0, 60, 900)
    return np.clip(c/255*(1+.03*fine[..., None]), 0, 1), np.clip(high+.02*fine, 0, 1), np.clip(.44+.15*gap+.04*fine, .2, .9)


def eye():
    """Looks along +v's middle: gold, veined, an upright slit."""
    y, x = np.meshgrid((np.arange(N)+.5)/N*2-1, (np.arange(N)+.5)/N*2-1, indexing='ij')
    r, a = np.hypot(x, y), np.arctan2(y, x)
    ray = tiling(N, 17, 1.4, 3, 400)
    rays = np.interp((a/6.2831853+.5)*N, np.arange(N), ray[5])*.5+ray*.5
    c = np.array([206, 148, 52], np.float32)*(1+.22*rays[..., None])*(1.15-.55*smooth(r, .25, .92))[..., None]
    c = c*(1-smooth(r, .86, .96))[..., None]+np.array([26, 18, 14], np.float32)*smooth(r, .86, .96)[..., None]
    slit = smooth(.115*np.sqrt(np.clip(1-(y/.80)**2, 0, 1))-abs(x), -.015, .02)*(abs(y) < .8)
    c = c*(1-slit[..., None])+np.array([4, 3, 3], np.float32)*slit[..., None]
    return np.clip(c/255, 0, 1), np.full((N, N), .5, np.float32), np.full((N, N), .16, np.float32)


def body_mesh(M):
    s = np.linspace(0, LONG, RINGS)
    a = np.arange(ROUND+1)/ROUND                     # u: 0 and 1 the belly's middle
    A, S = np.meshgrid(a, s)
    r = girth(S)
    t = (A-.5)*2*np.pi                               # 0 the ridge
    x, y = r*np.sin(t), r*np.cos(t)
    y = np.where(y > 0, y*.94+.05*r*np.exp(-(t/.28)**2), y*.66)      # flat below, a low ridge above
    V = np.stack([x, y, -S], -1).reshape(-1, 3)
    uv = np.stack([A, S/TILE], -1).reshape(-1, 2)
    k = ROUND+1
    i, j = np.meshgrid(np.arange(RINGS-1), np.arange(ROUND), indexing='ij')
    p, q, m, n = (i*k+j).ravel(), (i*k+j+1).ravel(), ((i+1)*k+j+1).ravel(), ((i+1)*k+j).ravel()
    F = np.concatenate([np.stack([p, q, m], 1), np.stack([p, m, n], 1)])
    w = S.ravel()/LONG*(BONES-1)
    b0 = np.clip(np.floor(w).astype(int), 0, BONES-2)
    f = w-b0
    f = f*f*(3-2*f)
    return V, facing(V, F), uv, (np.stack([b0+1, b0+2], 1), np.stack([1-f, f], 1))


def facing(V, F):
    c = V.mean(0)*[1, 1, 0]
    a, b, d = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
    out = (-np.cross(b-a, d-a)*((a+b+d)/3-c)*[1, 1, 0]).sum(1)
    F = F.copy()
    F[out < 0] = F[out < 0][:, ::-1]
    return F


def head_mesh():
    """From the neck (z 0) to the nose (z HEAD): a blunt arrow, brows over the eyes."""
    n, k = 90, 64
    z = np.linspace(0, 1, n)
    z = 1-(1-z)**1.25                                # finer towards the nose
    wide = np.interp(z, [0, .10, .30, .48, .66, .82, .93, .985, 1.], [.0126, .0150, .0208, .0205, .0162, .0124, .0098, .0060, .0])
    up = np.interp(z, [0, .15, .40, .60, .78, .92, .985, 1.], [.0118, .0124, .0142, .0138, .0112, .0082, .0045, .0])
    down = np.interp(z, [0, .15, .40, .70, .90, .985, 1.], [.0083, .0090, .0098, .0080, .0058, .0030, .0])
    for q in (wide, up, down):                       # no corners in the outline
        q[3:-3] = np.convolve(q, np.ones(7)/7, 'same')[3:-3]
    a = np.arange(k+1)/k
    A, Z = np.meshgrid(a, z)
    t = (A-.5)*2*np.pi
    W, U, D = [np.broadcast_to(q[:, None], A.shape) for q in (wide, up, down)]
    e = .72                                          # squarer than round
    x = W*np.sign(np.sin(t))*abs(np.sin(t))**e
    y = np.where(np.cos(t) > 0, U, D)*np.sign(np.cos(t))*abs(np.cos(t))**e
    d = abs(A-.5)*2
    brow = np.exp(-((d-.30)/.055)**2-((Z-.655)/.075)**2)
    socket = np.exp(-((d-.415)/.050)**2-((Z-.655)/.052)**2)
    x = x*(1+.16*brow-.17*socket)
    y = y+.0024*brow-.0004*socket
    jowl = np.exp(-((d-.55)/.16)**2-((Z-.30)/.16)**2)
    x = x*(1+.10*jowl)
    V = np.stack([x, y, Z*HEAD], -1).reshape(-1, 3)
    uv = np.stack([A, Z], -1).reshape(-1, 2)
    c = k+1
    i, j = np.meshgrid(np.arange(n-1), np.arange(k), indexing='ij')
    p, q, m, r = (i*c+j).ravel(), (i*c+j+1).ravel(), ((i+1)*c+j+1).ravel(), ((i+1)*c+j).ravel()
    F = np.concatenate([np.stack([p, q, m], 1), np.stack([p, m, r], 1)])
    return V, facing(V, F), uv


def ball(at, radius, look):
    """A quarter sphere's worth of eye: the picture lies on the side that looks out."""
    n = 28
    th, ph = np.meshgrid(np.linspace(0, np.pi*.62, n), np.linspace(0, 2*np.pi, 2*n+1), indexing='ij')
    look = np.asarray(look, float)/np.linalg.norm(look)
    right = np.cross([0, 1., 0], look)
    right /= np.linalg.norm(right)
    up = np.cross(look, right)
    V = np.asarray(at)+radius*(np.cos(th)[..., None]*look+np.sin(th)[..., None]*(np.cos(ph)[..., None]*right+np.sin(ph)[..., None]*up))
    r = np.sin(np.minimum(th, np.pi/2))*.5
    uv = np.stack([.5+r*np.cos(ph), .5-r*np.sin(ph)], -1).reshape(-1, 2)
    V = V.reshape(-1, 3)
    c = 2*n+1
    i, j = np.meshgrid(np.arange(n-1), np.arange(2*n), indexing='ij')
    p, q, m, s = (i*c+j).ravel(), (i*c+j+1).ravel(), ((i+1)*c+j+1).ravel(), ((i+1)*c+j).ravel()
    F = np.concatenate([np.stack([p, q, m], 1), np.stack([p, m, s], 1)])
    a, b, d = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
    out = (-np.cross(b-a, d-a)*((a+b+d)/3-np.asarray(at))).sum(1)
    F[out < 0] = F[out < 0][:, ::-1]
    return V, F, uv


def tongue_mesh():
    from setkit import tube
    V, F, n = [], [], 0
    stem = np.stack([np.zeros(8), np.zeros(8), np.linspace(-.030, .012, 8)], 1)
    parts = [(stem, np.linspace(.0010, .0008, 8))]
    for side in (-1, 1):
        u = np.linspace(0, 1, 10)
        parts.append((np.stack([side*.0058*u**1.6, .0015*u*u, .012+.017*u], 1), .0008*(1-.72*u)))
    for p, r in parts:
        v, f = tube(p, r, 8, .7)
        V.append(v)
        F.append(f+n)
        n += len(v)
    return np.concatenate(V), np.concatenate(F)


def pose(points):
    """Centre line (from the neck back, BONES points, metres) -> rows: place and turn of every joint; z along the body to the head, y up."""
    P = np.asarray(points)
    f = np.gradient(P, axis=0)
    f = -f/np.linalg.norm(f, axis=1, keepdims=True)
    x = np.cross([0, 1., 0], f)
    l = np.linalg.norm(x, axis=1, keepdims=True)
    x = np.where(l > 1e-4, x/np.maximum(l, 1e-9), [1., 0, 0])
    y = np.cross(f, x)
    return np.concatenate([P, qmat(np.stack([x, y, f], -1))], 1)


def ease(t, a, b):
    return smooth(np.asarray(t, float), a, b)


def flick(t, at):
    """The tongue: out, twice up and down, in; metres out, tilt."""
    k = np.clip((t-at)/.62, 0, 1)
    out = np.sin(np.pi*k)**.5 if 0 < k < 1 else 0.
    return .030*out, .55*np.sin(k*4*np.pi)*out


def build(M):
    sc, sh, sr = skin()
    hc, hh, hr = mask()
    ec, eh, er = eye()
    M.material('skin', sc, high=sh, rough=sr, relief=.0016, metres=.20, flags=WET*0)
    M.material('head', hc, high=hh, rough=hr, relief=.0008, metres=.09)
    M.material('eye', ec, high=eh, rough=er, flags=WET)
    M.material('tongue', (.030, .012, .016), rough=.35, flags=WET)
    s = np.linspace(0, LONG, BONES)
    rest = np.stack([np.zeros(BONES), np.zeros(BONES), -s], 1)
    names, parents = ['root'], [-1]
    rows = [np.array([0, 0, 0, 0, 0, 0, 1.])]
    for i, r in enumerate(pose(rest)):
        names.append(f'v{i}')
        parents.append(0)
        rows.append(r)
    names += ['head', 'tongue']
    parents += [0, len(names)-2]
    rows += [np.array([0, 0, 0, 0, 0, 0, 1.]), np.array([0, -.0032, HEAD*.93-.032, 0, 0, 0, 1.])]
    M.bones(names, parents, rows)
    V, F, uv, bones = body_mesh(M)
    M.mesh(V, F, 'skin', uv=uv, bones=bones)
    V, F, uv = head_mesh()
    w = smooth(V[:, 2], 0, .010)
    M.mesh(V, F, 'head', uv=uv, bones=(np.stack([np.full(len(V), BONES+1), np.ones(len(V), int)], 1), np.stack([w, 1-w], 1)))
    for side in (-1, 1):
        V, F, uv = ball((side*.01165, .0068, HEAD*.655), .0036, (side*.93, .26, .30))
        M.mesh(V, F, 'eye', uv=uv, bone='head')
    V, F = tongue_mesh()
    M.mesh(V, F, 'tongue', bone='tongue')
    M.spot('mouth', 'head', (0, -.002, HEAD))
    M.spot('eyes', 'head', (0, .007, HEAD*.66))
    fps = 30.
    low = lambda q: girth(q)*.66+.0015

    def rows_of(points, head_turn, tongue):
        r = np.zeros((BONES+3, 7))
        r[0] = [0, 0, 0, 0, 0, 0, 1]
        r[1:BONES+1] = pose(points)
        r[BONES+1] = head_turn
        out, tilt = tongue
        r[BONES+2] = [0, -.0032, HEAD*.93-.032+out, np.sin(tilt/2), 0, 0, np.cos(tilt/2)]
        return r

    def head_at(p, forward, up=(0, 1., 0)):
        f = np.asarray(forward, float)/np.linalg.norm(forward)
        x = np.cross(up, f)
        x /= np.linalg.norm(x)
        return np.concatenate([p, qmat(np.stack([x, np.cross(f, x), f], -1))])

    # Every part goes where the part before it went: the track lies still, the animal runs through it.
    wave, wide, rounds = .37, .050, 3
    travel = wave*rounds
    frames = 108
    clip = []
    for f in range(frames):
        way = travel*f/frames
        z = np.linspace(.03, -LONG*1.06, 1400)
        k = 2*np.pi/wave
        env = .34+.66*smooth(.03-z, 0, .20)
        x = wide*env*np.sin(k*(z+way))*(1+.18*np.sin(k*(z+way)/rounds))
        c = np.stack([x, np.zeros_like(z), z], 1)
        l = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(c, axis=0), axis=1))])
        p = np.stack([np.interp(s, l, c[:, i]) for i in range(3)], 1)
        lift = .010*np.exp(-s/.07)
        p[:, 1] = low(s)+lift
        ahead = np.array([(p[0]-p[1])[0]*.45, .0, (p[0]-p[1])[2]])
        nod = .06*np.sin(2*np.pi*f/frames*2)
        ahead[1] = np.linalg.norm(ahead)*(-.10+nod*.5)
        clip.append(rows_of(p, head_at(p[0], ahead), flick(f/fps, 1.1)))
    M.clip('slide', np.array(clip), fps, True, travel=travel)

    # It stops, draws itself together in two bends and lifts its forepart.
    def coil(t, up, look, sway=0.):
        q = np.linspace(0, LONG*1.02, 1400)
        rise = .30*up                                                     # so much of the body stands off the ground
        z = np.cumsum(np.concatenate([[0], np.diff(q)*1.]))
        a = 1.9*np.sin(2*np.pi*(q-.06)/.46)*smooth(q, .10, .32)           # which way the line runs, seen from above
        pitch = 1.25*up*smooth(q, .0, .075)*(1-smooth(q, rise*.55, rise+.03))
        d = np.stack([np.sin(a)*np.cos(pitch), -np.sin(pitch), -np.cos(a)*np.cos(pitch)], 1)
        c = np.cumsum(d*np.gradient(q)[:, None], axis=0)
        p = np.stack([np.interp(s, q, c[:, i]) for i in range(3)], 1)
        p[:, 1] -= p[-12:, 1].mean()
        p[:, 1] = np.maximum(p[:, 1], 0)+low(s)
        p[:, 0] += sway*up*np.maximum(p[:, 1]-.03, 0)
        p -= [p[-20:, 0].mean()*0, 0, 0]
        f = np.array([np.sin(look), .02, np.cos(look)])
        return p, head_at(p[0], f)
    clip = []
    for f in range(int(4.6*fps)):
        t = f/fps
        p, h = coil(t, ease(t, .0, 1.5)*(1+.03*np.sin(t*2.3)), .75*ease(t, 2.3, 3.0), .25*np.sin(t*1.1)*ease(t, 1.2, 2.4))
        clip.append(rows_of(p, h, flick(t, 1.45) if t < 2.4 else flick(t, 3.35)))
    M.clip('raise', np.array(clip), fps)
    clip = []
    n = int(4.*fps)
    for f in range(n):
        t = f/fps
        w = 2*np.pi*t/4
        p, h = coil(t, 1+.03*np.sin(w*2), .75+.10*np.sin(w), .25*np.sin(w+.9))
        clip.append(rows_of(p, h, flick(t, 1.6)))
    M.clip('wary', np.array(clip), fps, True)
