"""Lara's hood and cape: a cloth that is let fall over her clips by numbers (position based dynamics), kept as places at each picture and played back.

The pattern is a cone cut open in front: `ROUND` corners from her left front edge round the back to the right one, `DOWN` corners from collar to hem.
simulate() wants, for every tick, the places and turns of her fifteen pieces (level's directions, metres, y up) and returns the corners in the same space.
"""
import numba as nb
import numpy as np

ROUND, DOWN = 61, 45
LONG = 1.34                                            # collar to hem, metres
TOP, SHOULDER, HEM = .60, 1.42, 3.20                   # its width at the collar, over shoulders and pack (at a sixth of the length), at the hem


def pattern():
    """rest places as a cone standing round the axis y, collar at 0"""
    v = np.linspace(0, 1, DOWN)
    width = np.interp(v, [0, .06, .17, .45, 1], [TOP, .92, SHOULDER, 1.86, HEM])
    u = np.linspace(-1, 1, ROUND)
    P = np.zeros((ROUND, DOWN, 3))
    for j in range(DOWN):
        r = width[j]/(2*np.pi*.94)
        a = u*np.pi*.94                                # 0 is the middle of the back; +-1 the front edges
        P[:, j] = np.stack([r*np.sin(a), 0*a, -r*np.cos(a)], 1)
    down = np.zeros(DOWN)
    for j in range(1, DOWN):                           # so far down that the way along the cloth is what the pattern says
        dr = (width[j]-width[j-1])/(2*np.pi*.94)
        down[j] = down[j-1]+np.sqrt(max((LONG/(DOWN-1))**2-dr*dr, 1e-6))
    P[:, :, 1] = -down
    return P


def triangles(flip=False):
    k = np.arange(ROUND*DOWN).reshape(ROUND, DOWN)
    a, b, c, d = k[:-1, :-1].ravel(), k[1:, :-1].ravel(), k[1:, 1:].ravel(), k[:-1, 1:].ravel()
    f = np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, d], 1)])
    return f[:, ::-1] if flip else f


def ties():
    P = pattern().reshape(-1, 3)
    k = np.arange(ROUND*DOWN).reshape(ROUND, DOWN)
    E = []
    for a, b, s in ((k[:-1], k[1:], 1.), (k[:, :-1], k[:, 1:], 1.), (k[:-1, :-1], k[1:, 1:], .5), (k[1:, :-1], k[:-1, 1:], .5),
                    (k[:-2], k[2:], .045), (k[:, :-2], k[:, 2:], .045)):
        E.append(np.stack([a.ravel(), b.ravel(), np.full(a.size, s)], 1))
    E = np.concatenate(E)
    e = E[:, :2].astype(np.int64)
    return e, np.linalg.norm(P[e[:, 0]]-P[e[:, 1]], axis=1), E[:, 2]


@nb.njit(cache=True, fastmath=True)
def _run(x, v, pin, goal0, goal1, e, l, s, A0, B0, A1, B1, R, tri, wind0, wind1, floor, sub, dt, iters, grip=.6):
    n = len(x)
    h = dt/sub
    p = x.copy()
    for q in range(sub):
        t = (q+1)/sub
        wx, wy, wz = wind0[0]+(wind1[0]-wind0[0])*t, wind0[1]+(wind1[1]-wind0[1])*t, wind0[2]+(wind1[2]-wind0[2])*t
        for i in range(n):
            v[i, 1] -= 9.81*h
        # the wind takes each triangle by its face
        for k in range(len(tri)):
            a, b, c = tri[k, 0], tri[k, 1], tri[k, 2]
            ax, ay, az = x[b, 0]-x[a, 0], x[b, 1]-x[a, 1], x[b, 2]-x[a, 2]
            bx, by, bz = x[c, 0]-x[a, 0], x[c, 1]-x[a, 1], x[c, 2]-x[a, 2]
            nx, ny, nz = ay*bz-az*by, az*bx-ax*bz, ax*by-ay*bx
            m = np.sqrt(nx*nx+ny*ny+nz*nz)+1e-9
            rx = wx-(v[a, 0]+v[b, 0]+v[c, 0])/3
            ry = wy-(v[a, 1]+v[b, 1]+v[c, 1])/3
            rz = wz-(v[a, 2]+v[b, 2]+v[c, 2])/3
            f = (rx*nx+ry*ny+rz*nz)/m
            f = f*abs(f)*.6*m*.5/3/(.38*.00098)*h*.82   # air 1.2 kg/m3, cloth .38 kg/m2, about 9.8 cm2 a corner
            lim = 26.*h
            f = max(-lim*6, min(lim*6, f))
            for w in (a, b, c):
                v[w, 0] += f*nx/m
                v[w, 1] += f*ny/m
                v[w, 2] += f*nz/m
        for i in range(n):
            for d in range(3):
                v[i, d] *= 1-.9*h
                p[i, d] = x[i, d]+v[i, d]*h
        for it in range(iters):
            for k in range(len(e)):
                a, b = e[k, 0], e[k, 1]
                wa, wb = 1.-pin[a], 1.-pin[b]
                if wa+wb <= 0:
                    continue
                dx, dy, dz = p[b, 0]-p[a, 0], p[b, 1]-p[a, 1], p[b, 2]-p[a, 2]
                m = np.sqrt(dx*dx+dy*dy+dz*dz)+1e-9
                g = (m-l[k])/m*s[k]/(wa+wb)
                p[a, 0] += dx*g*wa
                p[a, 1] += dy*g*wa
                p[a, 2] += dz*g*wa
                p[b, 0] -= dx*g*wb
                p[b, 1] -= dy*g*wb
                p[b, 2] -= dz*g*wb
            for i in range(n):
                if pin[i] > 0:
                    for d in range(3):
                        p[i, d] += (goal0[i, d]+(goal1[i, d]-goal0[i, d])*t-p[i, d])*pin[i]
                for k in range(len(R) if it == iters-1 or it == iters//2 else 0):
                    ax, ay, az = A0[k, 0]+(A1[k, 0]-A0[k, 0])*t, A0[k, 1]+(A1[k, 1]-A0[k, 1])*t, A0[k, 2]+(A1[k, 2]-A0[k, 2])*t
                    bx, by, bz = B0[k, 0]+(B1[k, 0]-B0[k, 0])*t, B0[k, 1]+(B1[k, 1]-B0[k, 1])*t, B0[k, 2]+(B1[k, 2]-B0[k, 2])*t
                    ux, uy, uz = bx-ax, by-ay, bz-az
                    w = ((p[i, 0]-ax)*ux+(p[i, 1]-ay)*uy+(p[i, 2]-az)*uz)/(ux*ux+uy*uy+uz*uz+1e-9)
                    w = max(0., min(1., w))
                    dx, dy, dz = p[i, 0]-ax-ux*w, p[i, 1]-ay-uy*w, p[i, 2]-az-uz*w
                    r = R[k, 0]+(R[k, 1]-R[k, 0])*w
                    m = np.sqrt(dx*dx+dy*dy+dz*dz)+1e-9
                    if m < r:
                        f = (r-m)/m
                        p[i, 0] += dx*f
                        p[i, 1] += dy*f
                        p[i, 2] += dz*f
                        for d in range(3):             # rubs on her
                            p[i, d] -= (p[i, d]-x[i, d])*.12
                if p[i, 1] < floor[i]:
                    p[i, 1] = floor[i]
                    p[i, 0] += (x[i, 0]-p[i, 0])*grip
                    p[i, 2] += (x[i, 2]-p[i, 2])*grip
        for i in range(n):
            for d in range(3):
                v[i, d] = (p[i, d]-x[i, d])/h
                x[i, d] = p[i, d]


# pieces of hers: 0 hips, 1 2 3 left leg, 4 5 6 right leg, 7 chest, 8 9 10 right arm, 11 12 13 left arm, 14 head; the round bodies the cloth lies on:
# (piece, from, to in metres of that piece, y up at rest, radius at both ends)
BODIES = [(7, (0, .00, .00), (0, .20, .01), .125, .150), (7, (-.07, .20, .035), (.07, .20, .035), .125, .125), (7, (-.14, .295, -.02), (.14, .295, -.02), .092, .092),
          (0, (0, -.04, -.01), (0, .10, 0), .150, .125), (0, (-.08, -.06, 0), (.08, -.06, 0), .125, .125),
          # what she has on her back: a box with round edges, .24 wide, its flap at .51, its back at -.23; and the straps, which come over the shoulders as high as the flap
          (7, (-.045, .415, -.135), (.045, .415, -.135), .105, .105), (7, (-.045, .30, -.140), (.045, .30, -.140), .105, .105), (7, (-.045, .19, -.140), (.045, .19, -.140), .105, .105),
          (7, (-.045, .09, -.135), (.045, .09, -.135), .100, .100), (7, (.088, .455, -.10), (.088, .400, .035), .058, .050), (7, (-.088, .455, -.10), (-.088, .400, .035), .058, .050)]


def bodies(P, R, leg):
    """P n x 15 x 3 places, R n x 15 x 3 x 3 turns (y up)"""
    A, B, r = [], [], []
    for k, a, b, r0, r1 in BODIES:
        A.append(P[:, k]+R[:, k]@np.array(a))
        B.append(P[:, k]+R[:, k]@np.array(b))
        r.append((r0, r1))
    for a, b, r0, r1 in ((1, 2, .105, .075), (2, 3, .070, .055), (4, 5, .105, .075), (5, 6, .070, .055), (8, 9, .075, .060), (9, 10, .055, .045),
                         (11, 12, .075, .060), (12, 13, .055, .045)):
        A.append(P[:, a])
        B.append(P[:, b])
        r.append((r0, r1))
    A.append(P[:, 7]*.35+P[:, 14]*.65)
    B.append(P[:, 14]+R[:, 14]@np.array([0, .09, 0]))
    r.append((.075, .115))
    return np.stack(A, 1), np.stack(B, 1), np.array(r)


def collar(P, R, shut=.94):
    """where the collar's corners belong: round the neck and over the flap of the pack, low before the throat; in the directions of the chest's piece"""
    a = np.linspace(-1, 1, ROUND)*np.pi*shut           # 0 the middle of the back; `shut` .94: closed before the throat, .6: thrown back over the shoulders
    back = .5+.5*np.cos(a)
    X = np.stack([.098*np.sin(a), .425+.115*back**.8, -.030-(.055+.030*back)*np.cos(a)-.020*back], 1)
    m = .35                                            # the neck leans with the head
    lean = (P[:, 14]-P[:, 7]-np.einsum('nij,j->ni', R[:, 7], np.array([.005, .456, -.053])))*m
    return P[:, 7][:, None]+np.einsum('nij,uj->nui', R[:, 7], X)+lean[:, None]


def simulate(P, R, wind, ground=None, fps=30, settle=30, sub=8, iters=4, kept=0., shut=.94):
    """wind(t) -> metres a second (3); ground(x, z) -> height; kept: how firmly it stays on her back when she bends far down (0 .. 1); shut: see collar()"""
    n = len(P)
    A, B, r = bodies(P, R, None)
    C = collar(P, R, shut)
    e, l, s = ties()
    tri = triangles()
    pin = np.zeros((ROUND, DOWN))
    pin[:, 0] = 1
    pin[:, 1] = .55
    round_ = np.linspace(-1, 1, ROUND)*np.pi*.94
    if kept:                                           # on the pack's lower edge and at the small of her back
        for j in range(9, 19):
            pin[:, j] = kept*np.clip(np.cos(round_)*1.6-.25, 0, 1)*np.clip((j-8)/5., 0, 1)
    pin = pin.ravel()
    X = pattern()
    if shut < .9:                                      # begins behind her
        a = np.linspace(-1, 1, ROUND)[:, None]*np.pi*shut
        q = np.hypot(X[:, :, 0], X[:, :, 2])
        X = np.stack([q*np.sin(a), X[:, :, 1], -q*np.cos(a)], -1)
    x = (C[0].mean(0)+(X*[1.45, 1, 1.45]+[0, 0, -.05]).reshape(-1, 3)@R[0, 7].T).copy()
    v = np.zeros_like(x)
    out = np.zeros((n, ROUND*DOWN, 3), np.float32)

    def goals(f):
        g = np.zeros((ROUND, DOWN, 3))
        g[:, 0] = C[f]
        out_ = C[f]-C[f].mean(0)
        g[:, 1] = C[f]+out_*.28+np.array([0, -.006, 0])
        if kept:
            for j in range(9, 19):
                w = np.clip((j-9)/9., 0, 1)            # from the pack to the hips
                y = LONG/(DOWN-1)*j
                X_ = np.stack([.235*np.sin(round_), 0*round_+(.52-y+.16), -.02-.245*np.cos(round_)], 1)
                Y_ = np.stack([.245*np.sin(round_), 0*round_+(.52-y+.16)+.113, -.02-.225*np.cos(round_)], 1)
                g[:, j] = (1-w)*(P[f, 7]+X_@R[f, 7].T)+w*(P[f, 0]+Y_@R[f, 0].T)
        return g.reshape(-1, 3)
    floor = np.full(len(x), -1e9)
    for f in range(-settle, n):
        a, b = max(f-1, 0), max(f, 0)
        if ground is not None:
            floor = ground(x[:, 0], x[:, 2])+.012
        w0, w1 = np.asarray(wind(max(f-1, -settle)/fps), float), np.asarray(wind(f/fps), float)
        _run(x, v, pin, goals(a), goals(b), e, l, s, A[a], B[a], A[b], B[b], r, tri, w0, w1, np.asarray(floor, float), sub, 1./fps, iters)
        if f >= 0:
            out[f] = x
    return out


def carried(P, R, wind, ground, lies=None, taken=None, hand=13, fps=30, settle=75, sub=8, iters=4, over=.006):
    """the cape in her hand, held where the collar's middle is, the rest hanging and trailing behind. lies: (x, z, degrees) where it lies in the snow until
    the frame `taken`; None: she has had it all the time. over: how far over the ground it lies; below nought it drags in the snow. -> corners n x (ROUND*DOWN) x 3, and for the hood its place and turns at each frame"""
    n = len(P)
    A, B, r = bodies(P, R, None)
    k = [0, 1, 2, 3, 4, 11, 12, 13, 14]                          # chest, hips and legs; no rucksack and no arms, they would throw it off
    A, B, r = A[:, k], B[:, k], r[k]
    palm = P[:, hand]+R[:, hand]@np.array([0, -.075, .01])
    way = np.gradient(palm, axis=0)
    e, l, s = ties()
    tri = triangles()
    mid = ROUND//2
    near = np.zeros((ROUND, DOWN, 3))                            # a handful of it: the collar's middle, gathered
    pin = np.zeros((ROUND, DOWN))
    for i in range(-4, 5):
        for j in range(2):
            pin[mid+i, j] = 1
            near[mid+i, j] = (.012*np.sin(i*2.1), -.012*j, .012*np.cos(i*2.1))
    pin, near = pin.ravel(), near.reshape(-1, 3)
    X = pattern()
    q = np.hypot(X[:, :, 0], X[:, :, 2])
    a = np.linspace(-1, 1, ROUND)[:, None]*np.pi*.94
    if lies is None:                                             # let fall from her hand, the back's middle uppermost, and drawn out behind her
        b = np.arctan2(-way[0, 0], -way[0, 2])
        d, w = np.array([np.sin(b), 0, np.cos(b)]), np.array([np.cos(b), 0, -np.sin(b)])
        down = -X[:, :, 1]
        x = palm[0]+(w*(q*np.sin(a)*.45)[..., None])+d*(down*.62+.02*np.cos(a*3))[..., None]+np.array([0, -1., 0])*np.minimum(down*.8, palm[0, 1]-.03)[..., None]+np.array([0, 1., 0])*(.05*np.sin(a*5)*np.minimum(down, .2))[..., None]
    else:                                                        # thrown down: a heap with folds, collar towards her
        c, si = np.cos(np.radians(lies[2])), np.sin(np.radians(lies[2]))
        d, w = np.array([si, 0, c]), np.array([c, 0, -si])
        down = -X[:, :, 1]
        x = np.array([lies[0], 0, lies[1]])+w*(q*np.sin(a)*.62)[..., None]+d*(down*.72)[..., None]+np.array([0, 1., 0])*(.42+.10*np.cos(a)+.09*np.sin(a*4+down*5)+.05*np.sin(down*17))[..., None]
    x = x.reshape(-1, 3).copy()
    v = np.zeros_like(x)
    out = np.zeros((n, ROUND*DOWN, 3), np.float32)
    first = 0 if lies is None else int(taken)
    pace = np.linalg.norm(np.gradient(P[:, 0][:, [0, 2]], axis=0), axis=1)*fps
    pace = np.convolve(np.pad(pace, 6, mode='edge'), np.ones(13)/13, 'valid')
    stood = np.clip((.55-pace)/.35, 0, 1)*(np.arange(n) >= first)
    for f in range(-settle, n):
        t0, t1 = max(f-1, 0), max(f, 0)
        floor = np.asarray(ground(x[:, 0], x[:, 2])+over, float)
        w0, w1 = np.asarray(wind(max(f-1, 0)/fps), float), np.asarray(wind(max(f, 0)/fps), float)
        stands = stood[max(f, 0)] if f >= 0 else 0.              # she has stopped: what was drawn out behind her falls in under the hand
        if stands > 0:
            to = palm[t1][[0, 2]]-x[:, [0, 2]]
            far = np.linalg.norm(to, axis=1, keepdims=True)
            v[:, [0, 2]] += to/np.maximum(far, 1e-6)*np.clip((far-.10)/.25, 0, 1)*(9.*stands/fps)
        still = lies is not None and f < first
        k = pin*(0. if still else np.clip((f-first+1)/4., 0, 1) if lies is not None else 1.)       # the hand closes on it in four frames
        if lies is not None and f == first:                      # the hand has it where it lies
            near = near*.6
        low = np.array([0, -50. if still else 0., 0])            # as long as it lies there nobody treads on it
        _run(x, v, k, palm[t0]+near, palm[t1]+near, e, l, s, A[t0]+low, B[t0]+low, A[t1]+low, B[t1]+low, r, tri, w0, w1, floor, sub, 1./fps, iters, .6-.57*stands)
        if still:
            v *= .9
        if f >= 0:
            out[f] = x
    # the hood hangs from the collar beside the hand, empty and flat; in the snow it lies flat beside it
    c = out.reshape(n, ROUND, DOWN, 3)
    top, below = c[:, mid-3:mid+4, 0].mean(1), c[:, mid-3:mid+4, 5:9].mean((1, 2))
    fall = below-top
    fall /= np.maximum(np.linalg.norm(fall, axis=1, keepdims=True), 1e-6)
    side = c[:, mid+7, 4]-c[:, mid-7, 4]
    side -= fall*(side*fall).sum(1, keepdims=True)
    side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-6)
    for q_ in (fall, side):                                      # no trembling
        for _ in range(2):
            q_[1:-1] = (q_[:-2]+2*q_[1:-1]+q_[2:])/4
        q_ /= np.maximum(np.linalg.norm(q_, axis=1, keepdims=True), 1e-6)
    out_ = np.cross(side, fall)
    return out, (top, np.stack([side, fall, out_], -1))


def empty_hood(place, rings=20, around=33):
    """the hood's corners with nobody in it, at a place and turn of carried(): its crown hangs down over the collar, flat"""
    H, _ = hood(rings, around)
    top, M = place
    q = np.stack([H[:, 0]*.80, (H[:, 1]+.06)*.95, .035+(H[:, 2]+.02)*.16+.012*np.sin(H[:, 0]*30)*(H[:, 1] > .05)], 1)
    return top[:, None]+np.einsum('nij,kj->nki', M, q)


# ------------------------------------------------------------------------------------------------------------------ the hood
def hood(rings=20, around=33):
    """the hood in the head's own directions (y up, z ahead, metres from the joint at the neck): deep in front, a soft point behind, down to the collar"""
    t = np.linspace(0, 1, rings)                       # from the face's edge back to the nape
    turn = np.linspace(-1, 1, around)                  # 0 the crown, +-1 under the chin's corners
    V = np.zeros((rings, around, 3))
    for i, q in enumerate(t):
        back = np.sqrt(max(1-(max(q-.42, 0)/.58)**2, 0))      # closes behind like half an egg
        w, h = .137*(1+.05*np.sin(q*np.pi))*(.10+.90*back), .168*(.16+.84*back)
        z = .150-.335*q
        shut = np.clip((q-.22)/.30, 0, 1)
        # open before the throat, closed below the nape: nobody looks into it from behind
        for j, b in enumerate(turn*np.radians(158+22*shut*shut*(3-2*shut))):
            low = np.clip((abs(b)-1.45)/1.3, 0, 1)
            y = .112+h*np.cos(b)-.030*low-.05*q*low
            x = w*np.sin(b)*(1+.16*np.sin(min(abs(b), 1.7)))
            fold = .006*np.sin(q*19+abs(b)*3.)*(1-low*.4)
            V[i, j] = (x+np.sign(b)*fold, y+.022*np.sin(q*np.pi*1.1)*np.cos(b)*(abs(b) < 1.5)+fold*.6, z+.030*np.cos(b)*(1-q)-.045*low*(1-q))
    V[-1] = V[-1].mean(0)                              # drawn together behind: no hole at its point
    k = np.arange(rings*around).reshape(rings, around)
    p, q, r, s = k[:-1, :-1].ravel(), k[1:, :-1].ravel(), k[1:, 1:].ravel(), k[:-1, 1:].ravel()
    return V.reshape(-1, 3), np.concatenate([np.stack([p, q, r], 1), np.stack([p, r, s], 1)])


# ------------------------------------------------------------------------------------------------------------------ as a model of the film
SIDE = 1024
WORK = 'build/films/snow/baked'            # cape_sNN.npz: V frames x corners x 3, metres in the frame of her mark, 15 a second


def cloth_picture(n=SIDE):
    """the woven cloth with its border: left and right the front edges, below the hem, above the collar's end"""
    from PIL import Image
    import importlib.util
    import os
    s = importlib.util.spec_from_file_location('film_peak_set', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'sets', 'peak.py'))
    peak = importlib.util.module_from_spec(s)
    s.loader.exec_module(peak)
    c = peak.picture('cape_cloth', size=(n, n))
    b = peak.picture('cape_border', size=(n//2, n//11))
    if c is None or b is None:
        c = np.zeros((n, n, 3), np.float32)+(.36, .30, .19)
        b = np.zeros((n//11, n//2, 3), np.float32)+(.62, .46, .20)
    h = b.shape[0]
    c = c.copy()
    c[n-h-6:n-6] = np.concatenate([b, b], 1)
    side = np.rot90(np.asarray(Image.fromarray((b*255).astype(np.uint8)).resize((n//3, n//26), 3), np.float32)/255)
    w = side.shape[1]
    e = np.concatenate([side]*3)[:n-h]
    c[:len(e), 3:3+w] = e
    c[:len(e), n-3-w:n-3] = e[:, ::-1]
    g = c.mean(-1)
    return c, np.clip(.5+(g-np.roll(np.roll(g, 9, 0), 9, 1))*1.2, 0, 1)


def shown():
    """what the film's model keeps of the cloth: every second corner each way"""
    k = np.arange(ROUND*DOWN).reshape(ROUND, DOWN)[::2, ::2]
    return k.ravel(), k.shape


HOOD = 17, 33


def build(M):
    import glob
    import os
    import re
    from modelkit import BOTH_SIDES
    c, h = cloth_picture()
    M.material('cloth', colour=c, high=h, rough=.93, relief=.004, metres=1., flags=BOTH_SIDES)
    pick, (nu, nv) = shown()
    u, v = np.meshgrid(np.linspace(0, 1, nu), np.linspace(0, 1, nv), indexing='ij')
    P = pattern().reshape(-1, 3)[pick]
    k = np.arange(nu*nv).reshape(nu, nv)
    a, b, d, e = k[:-1, :-1].ravel(), k[1:, :-1].ravel(), k[1:, 1:].ravel(), k[:-1, 1:].ravel()
    M.mesh(P, np.concatenate([np.stack([d, b, a], 1), np.stack([e, d, a], 1)]), 'cloth', uv=np.stack([u, v], -1).reshape(-1, 2), smooth_=180)
    H, F = hood(*HOOD)
    r, a = np.meshgrid(np.linspace(0, 1, HOOD[0]), np.linspace(0, 1, HOOD[1]), indexing='ij')
    # the hood is cut from the same cloth: its face edge is the border
    M.mesh(H, F, 'cloth', uv=np.stack([a, .985-.80*r**.8], -1).reshape(-1, 2), smooth_=180)
    for q in sorted(glob.glob(os.path.join(WORK, 'cape_s[0-9][0-9].npz'))):
        z = np.load(q)
        M.shapes('bc_'+re.search(r'(s\d\d)', q)[1], z['V'], fps=15.)
