"""A flock of rooks for `ancient.film`: `up`, they rise from the field and go away together; `wheel`, they go round high over it (a loop). Every bird steers by its neighbours, as birds in a flock do:
not too near, the same way, back to the middle; it flaps when it climbs and glides when it does not. Metres; the flock rises about 0 0 0 and leaves along +x +z."""
import math

import numpy as np

COUNT, FPS = 36, 30


def bird():
    """one rook, .46 long, .92 across: body with bill and tail; a wing (to +x) as a curved blade with parted tips"""
    z = np.array([.235, .165, .13, .07, -.02, -.10, -.15, -.24]); r = np.array([.002, .012, .030, .046, .055, .036, .016, .006]); wide = np.array([1, 1, 1, 1, 1.05, 1.1, 1.8, 7.5]); high = np.array([-.012, -.004, .006, .004, 0, .004, .008, .008]); k = 8; V, F = [], []
    for i in range(len(z)):
        for j in range(k): b = 2*math.pi*j/k; V.append((r[i]*wide[i]*math.cos(b), high[i]+r[i]*math.sin(b)*(.35 if i == len(z)-1 else 1), z[i]))
    F = [f for i in range(len(z)-1) for j in range(k) for f in ((i*k+j, i*k+(j+1) % k, (i+1)*k+(j+1) % k), (i*k+j, (i+1)*k+(j+1) % k, (i+1)*k+j))]
    x = np.array([0, .10, .20, .30, .385]); front = np.array([.075, .115, .105, .055, .02]); back = np.array([-.075, -.095, -.105, -.10, -.09]); up = np.array([0, .014, .018, .010, -.004]); W, G = [], []
    for i in range(5): W += [(x[i], up[i], front[i]), (x[i], up[i]+.006, (front[i]+back[i])/2), (x[i], up[i]-.002, back[i])]
    for i in range(4):
        for j in range(2): a, b, c, d = 3*i+j, 3*i+j+1, 3*i+3+j, 3*i+4+j; G += [(a, c, b), (b, c, d)]
    for q in range(4):                                      # the parted feathers at the tip
        s = q/3; root = .02+(-.09-.02)*s; n = len(W); W += [(.375, -.004, root+.014), (.375, -.004, root-.014), (.465-.055*s, .004, root+.012-.055*s)]; G.append((n, n+2, n+1))
    W, G = np.array(W, float), np.array(G); n = len(W); return (np.array(V), np.array(F)), (np.concatenate([W, W-[0, .0015, 0]]), np.concatenate([G[:, ::-1], G+n]))


def quat(yaw, pitch, roll):
    """+z ahead; pitch up, roll to the right -> x y z w"""
    def q(ax, a): v = np.zeros(a.shape+(4,)); v[..., ax] = np.sin(a/2); v[..., 3] = np.cos(a/2); return v
    def mul(a, b): ax, ay, az, aw = np.moveaxis(a, -1, 0); bx, by, bz, bw = np.moveaxis(b, -1, 0); return np.stack([aw*bx+ax*bw+ay*bz-az*by, aw*by-ax*bz+ay*bw+az*bx, aw*bz+ax*by-ay*bx+az*bw, aw*bw-ax*bx-ay*by-az*bz], -1)
    return mul(mul(q(1, yaw), q(0, -pitch)), q(2, roll))


def rows(P, V, climb, seed, seconds=None):
    """places and speeds (frames x birds x 3) -> rows of body, right wing, left wing"""
    n, m = P.shape[:2]; rng = np.random.default_rng(seed); yaw = np.unwrap(np.arctan2(V[..., 0], V[..., 2]), axis=0); level = np.hypot(V[..., 0], V[..., 2]); pitch = np.arctan2(V[..., 1], np.maximum(level, 1.5))*.75
    turn = np.gradient(yaw, axis=0)*FPS; roll = np.clip(-np.arctan(turn*np.maximum(level, 2)/9.8), -1.1, 1.1); beat = rng.uniform(3.7, 4.6, m); beat = np.round(beat*seconds)/seconds if seconds else beat; k = np.clip(climb, .08, 1.); t = np.arange(n)[:, None]/FPS; a = 2*np.pi*beat*t+rng.uniform(0, 6.28, m)
    lift = .16+(.80*np.sin(a)+.12*np.sin(2*a+.8))*k; P = P-[0, 1, 0]*(.035*np.sin(a)*k)[..., None]; out = np.zeros((n, m*3, 7), np.float32); out[..., 6] = 1
    out[:, 0::3, :3] = P; out[:, 0::3, 3:] = quat(yaw, pitch, roll)
    for w, s in ((1, 1), (2, -1)): out[:, w::3, 0] = s*.035; out[:, w::3, 1] = .018; out[:, w::3, 3:] = quat(0*lift, 0*lift, s*lift)
    return out


def up(seconds=8.):
    rng = np.random.default_rng(97); n, sub = int(seconds*FPS), 4; dt = 1/FPS/sub; r = 7*np.sqrt(rng.random(COUNT)); a = rng.random(COUNT)*6.28; X = np.stack([r*np.cos(a), np.full(COUNT, .12), r*.7*np.sin(a)], 1); v = np.zeros((COUNT, 3)); away = np.array([.78, .30, .55])
    off = np.clip(.05+.045*np.hypot(X[:, 0]+5, X[:, 2])+rng.exponential(.12, COUNT), 0, 1.3); face = rng.normal(.75, .8, COUNT); want = rng.uniform(8.0, 10.5, COUNT); P, S, C = [], [], []      # the first one goes, the others after it, nearest first
    for f in range(n):
        for _ in range(sub):
            t = f/FPS; on = t > off; d = X[:, None]-X[None]; L = np.linalg.norm(d, axis=-1)+np.eye(COUNT)*99; near = np.exp(-(L/1.1)**2)[..., None]*d/L[..., None]; w = np.exp(-(L/4.)**2); w /= w.sum(1, keepdims=True)+1e-9
            acc = 16*near.sum(1)+1.6*(w@v-v)+.55*(w@X-X); age = np.maximum(t-off, 0)[:, None]; goal = np.array([.25, 1., .2])*3.2*np.exp(-age/.55)+away*want[:, None]*(1-np.exp(-age/1.1)); acc += 3.2*(goal-v)+1.1*np.stack([np.sin(1.3*t+face*3), .5*np.sin(1.9*t+face*5), np.cos(1.1*t+face*4)], 1); v = np.where(on[:, None], v+acc*dt, 0); X = X+v*dt; X[:, 1] = np.maximum(X[:, 1], .10)
        P.append(X.copy()); S.append(np.where(on[:, None], v, np.stack([np.sin(face), 0*face, np.cos(face)], 1)*.01)); C.append(np.where(on, np.clip(1.15-np.maximum(t-off-2.2, 0)*.16, .35, 1), 0.))
    from scipy import ndimage; return rows(np.array(P), ndimage.gaussian_filter1d(np.array(S), 2.5, axis=0), ndimage.gaussian_filter1d(np.array(C), 2, axis=0)-.08*(np.array(C) == 0), 5)


def wheel(seconds=20.):
    """round and round, each on its own ring; the rings breathe with whole periods, so the end is the beginning"""
    rng = np.random.default_rng(41); n = int(seconds*FPS); w = 2*np.pi/seconds; t = np.arange(n)[:, None]/FPS; R = rng.uniform(9, 22, COUNT); a0 = rng.random(COUNT)*6.28; a = a0-w*t*np.where(R < 14, 2, 1); h = rng.uniform(-5, 6, COUNT); b, c, d = rng.random((3, COUNT))*6.28
    r = R*(1+.14*np.sin(2*w*t+b)+.06*np.sin(3*w*t+c)); P = np.stack([r*np.cos(a)+2.5*np.sin(w*t+c), h+1.7*np.sin(2*w*t+d)+.7*np.sin(3*w*t+b), r*np.sin(a)+2.5*np.cos(w*t+d)], -1); V = (np.roll(P, -1, 0)-np.roll(P, 1, 0))*FPS/2; g = np.clip(.10+.55*np.maximum(np.sin(3*w*t+d), 0)**2+.12*V[..., 1], .08, .9); return rows(P, V, g, 6, seconds)


def build(M):
    (V, F), (W, G) = bird(); names, parent, rest = [], [], []
    for i in range(COUNT): names += [f'b{i}', f'r{i}', f'l{i}']; parent += [-1, 3*i, 3*i]; rest += [[i % 6, 0, i//6, 0, 0, 0, 1.], [.035, .018, 0, 0, 0, 0, 1.], [-.035, .018, 0, 0, 0, 0, 1.]]
    M.bones(names, parent, np.array(rest)); black = M.material('feather', colour=(.035, .036, .045), rough=.55)
    for i in range(COUNT): at = np.array([i % 6, 0., i//6]); M.mesh(V+at, F, black, bone=f'b{i}'); M.mesh(W+at+[.035, .018, 0], G, black, bone=f'r{i}'); M.mesh(W*[-1, 1, 1]+at+[-.035, .018, 0], G[:, ::-1], black, bone=f'l{i}')
    M.clip('up', up()[::2], FPS/2); M.clip('wheel', wheel()[::2], FPS/2, True)
