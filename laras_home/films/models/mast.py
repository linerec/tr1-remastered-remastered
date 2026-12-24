"""The works' lamp mast on the island with a tarpaulin over four crates: what tells how large the hill is, and which way it breathes (it is
drawn towards +x, then blown to -x). The cloth is worked out by weight and wind here, corner by corner. Clips: idle, drawn, blown."""
import numpy as np

from modelkit import BOTH_SIDES, GLOW
from setkit import fbm, tube

SIDE = 256
W, H = 20, 15


def box(M, lo, hi, mat):
    (x0, y0, z0), (x1, y1, z1) = lo, hi
    P = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
    F = [(0, 1, 2), (0, 2, 3), (5, 4, 7), (5, 7, 6), (4, 0, 3), (4, 3, 7), (1, 5, 6), (1, 6, 2), (3, 2, 6), (3, 6, 7)]
    V = np.array(P, float)
    f = np.array(F)
    M.mesh(V[f].reshape(-1, 3), np.arange(len(f)*3).reshape(-1, 3), mat, smooth_=0)


def cloth(start, wind, seconds, fps=15., steps=14):
    """start: H x W x 3 (or the state of the clip before); wind(t, P) -> metres a second; two corners are tied to the mast, one to a crate."""
    P, Q = (start[0].copy(), start[1].copy())
    d = 1/fps/steps
    pins = [(0, 0), (0, W//2), (H-1, 0)]
    held = [P[p].copy() for p in pins]
    long_ = {}
    for (di, dj) in ((0, 1), (1, 0), (1, 1), (1, -1), (0, 2), (2, 0)):
        long_[(di, dj)] = SPAN*np.hypot(di, dj)
    out = []
    for f in range(int(seconds*fps)):
        out.append(P.copy())
        for s in range(steps):
            t = (f+s/steps)/fps
            u, v = np.gradient(P, axis=0), np.gradient(P, axis=1)
            n = np.cross(u, v)
            n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-9)
            w = wind(t, P)-(P-Q)/d*.6
            a = n*(n*w).sum(2, keepdims=True)*2.3+[0, -9.81, 0]
            P, Q = P+(P-Q)*.988+a*d*d, P
            for _ in range(6):
                for (di, dj), l in long_.items():
                    A = (slice(0, H-di), slice(max(0, -dj), W-max(0, dj)))
                    B = (slice(di, H), slice(max(0, dj), W+min(0, dj)))
                    e = P[B]-P[A]
                    m = np.linalg.norm(e, axis=2, keepdims=True)
                    k = (1-l/np.maximum(m, 1e-9))*(.45 if di+abs(dj) < 2 else .22)*np.where(m > l, 1, .35)
                    P[A] += e*k*.5
                    P[B] -= e*k*.5
                for p, q in zip(pins, held):
                    P[p] = q
                # not through the ground and not through the crates
                P[..., 1] = np.maximum(P[..., 1], .04)
                on = (P[..., 0] > .55) & (P[..., 0] < 2.75) & (abs(P[..., 2]) < 1.05) & (P[..., 1] < 1.34)
                P[..., 1] = np.where(on, np.maximum(P[..., 1], 1.34-.4*np.clip((.75-P[..., 0])*5, 0, 1)), P[..., 1])
    return np.array(out), (P, Q)


SPAN = .21


def build(M):
    M.material('steel', colour=(.30, .31, .32), rough=.5, metal=.6)
    M.material('crate', colour=(.30, .20, .11), rough=.85)
    M.material('lamp', colour=(1., .93, .75), emit=4., flags=GLOW)
    M.material('tarp', colour=(.075, .16, .22), rough=.55, flags=BOTH_SIDES)
    for a in range(3):
        e = a*2.0944
        V, F = tube([(.42*np.cos(e), 0, .42*np.sin(e)), (.10*np.cos(e), 6.9, .10*np.sin(e))], .032, 7)
        M.mesh(V, F, 'steel')
        for k in range(9):
            y0, y1 = .1+k*.75, .1+(k+1)*.75
            r0, r1 = .42-.32*y0/6.9, .42-.32*y1/6.9
            g = e+2.0944
            V, F = tube([(r0*np.cos(e), y0, r0*np.sin(e)), (r1*np.cos(g), y1, r1*np.sin(g))], .014, 5)
            M.mesh(V, F, 'steel')
    box(M, (-.75, 6.75, -.06), (.75, 6.87, .06), 'steel')
    for x in (-.55, 0, .55):
        box(M, (x-.17, 6.88, -.12), (x+.17, 7.18, .10), 'steel')
        box(M, (x-.14, 6.91, -.135), (x+.14, 7.15, -.121), 'lamp')
    for lo, hi in (((.62, 0, -.98), (1.62, .66, .0)), ((.66, 0, .06), (1.66, .62, 1.0)), ((1.70, 0, -.55), (2.68, .70, .52)), ((.95, .67, -.52), (1.95, 1.30, .46))):
        box(M, lo, hi, 'crate')
    j, i = np.meshgrid(np.arange(W), np.arange(H))
    P = np.stack([.12+i*SPAN*.93, 1.75-.35*np.clip(i*SPAN-1.6, 0, 9)+0*j, (j-(W-1)/2)*SPAN*.98], -1).astype(float)
    P[0, :, 1] = 1.95-.25*np.abs(j[0]-(W-1)/2)/W
    calm = lambda t, p: np.stack([1.6+1.3*np.sin(t*1.7+p[..., 2]*2), 0*p[..., 0], 1.2*np.sin(t*1.1+p[..., 0]*3)], -1)
    _, state = cloth((P, P), calm, 2.5)                             # it settles first
    idle, state = cloth(state, calm, 3.0)
    drawn, state = cloth(state, lambda t, p: calm(t, p)+np.array([13., 2.5, 0])*min(t/.35, 1), 1.9)
    blown, _ = cloth(state, lambda t, p: np.stack([-24-7*np.sin(t*9+p[..., 2]*3), 5+4*np.sin(t*6+p[..., 0]*2), 7*np.sin(t*5+p[..., 0])], -1), 5.0)
    a = (i[:-1, :-1]*W+j[:-1, :-1]).ravel()
    F = np.concatenate([np.stack([a, a+1, a+W+1], 1), np.stack([a, a+W+1, a+W], 1)])
    M.mesh(idle[0].reshape(-1, 3), F, 'tarp', smooth_=70)
    for name, q, loop in (('idle', idle, True), ('drawn', drawn, False), ('blown', blown, False)):
        M.shapes(name, q.reshape(len(q), -1, 3), 15., loop)
