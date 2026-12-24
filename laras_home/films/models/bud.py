"""What lay under the lake: a closed bud of black stone, 3.6 m high, five petals held by two hoops of bronze, and lines in it that wake.

Our own drawing, nobody's capsule. Bones: petal0 .. petal4 (hinged at their feet), hoop0, hoop1, core. Clips: shut, wake (the hoops
spring, the petals start), open (from shut to wide open, 6 s).
"""
import numpy as np

from modelkit import BOTH_SIDES, GLOW, SOFT, qaxis, qmul
from setkit import smooth, tiling

SIDE = 1024
N = SIDE
HIGH, WIDE = 3.6, 1.12
PETALS = 5


def outline(v):
    """How far from the axis, 0 foot .. 1 tip."""
    return WIDE*np.interp(v, [0, .06, .18, .36, .55, .74, .88, .96, 1.], [.46, .60, .84, 1., .96, .70, .38, .17, .03])


def stone():
    """Basalt, polished once: rows of small scales cut into it, and the channels of the lines."""
    u, v = np.meshgrid((np.arange(N)+.5)/N, (np.arange(N)+.5)/N)          # u across a petal, v from its tip to its foot
    x, y = (u-.5)*2, 1-v
    lines = np.zeros((N, N), np.float32)
    glow = np.zeros((N, N), np.float32)

    def cut(d, w):
        nonlocal lines, glow
        lines = np.maximum(lines, smooth(w*1.9-abs(d), 0, w*.9))
        glow = np.maximum(glow, smooth(w-abs(d), 0, w*.7))
    # One stem that divides, again and again, towards the edge: branches like veins in a leaf.
    cut(x+.02*np.sin(y*19), .007)
    for k in range(9):
        at = .10+.092*k
        for s in (-1, 1):
            t = (y-at)/.17
            cut(np.where((t > 0) & (t < 1.6) & (x*s > 0), x*s-.72*np.clip(t, 0, 2)**.62*(1-.25*t), 9.), .0045)
    ring = np.hypot(x*.62, (y-.47)*1.9)
    cut(ring-.21, .006)
    cut(ring-.27, .004)
    fish = np.sin(x*41)*np.sin((y*2.9+.5*(np.floor(x*41/np.pi) % 2))*np.pi*13)
    rows = smooth(abs(fish), .0, .35)*smooth(abs(x), .80, .86)
    wear = tiling(N, 3, 2.2, 1, 60)
    grain = tiling(N, 5, .6, 60, 500)
    chips = smooth(tiling(N, 7, 1.4, 6, 120), 1.7, 2.2)
    c = np.array([34, 33, 36], np.float32)*(1+.18*wear[..., None]+.10*grain[..., None])
    c = c+np.array([70, 62, 54], np.float32)*(.45*chips+.18*smooth(wear, .6, 2.))[..., None]
    c = c*(1-.55*lines[..., None])+np.array([120, 84, 44], np.float32)*(.55*lines*(1-glow))[..., None]
    high = np.clip(.62+.05*wear+.03*grain-.45*lines-.20*chips-.16*(1-rows)*smooth(abs(x), .78, .84), 0, 1)
    rough = np.clip(.42+.12*wear+.30*chips+.05*grain, .15, .95)
    return np.clip(c/255, 0, 1), high, rough, glow


def shell(k, out, thick=.10):
    """One petal: outside, inside, edges. -> V, F, uv for the outside; the same for the rest."""
    n, m = 60, 26
    v, u = np.meshgrid(np.linspace(0, 1, n), np.linspace(-1, 1, m), indexing='ij')
    half = np.pi/PETALS*(1+.10*np.sin(v*np.pi))*np.where(v > .9, np.sqrt(np.clip((1-v)/.1, .02, 1)), 1.)
    a = (k+.5)*2*np.pi/PETALS+u*half
    lap = .030*u                                                          # each lies a little over its neighbour
    r = outline(v)*(1+.030*np.cos(u*np.pi)*np.sin(v*np.pi))+lap*np.sin(v*np.pi)+(0 if out else -thick*(.45+.55*np.sin(v*np.pi)))
    r = np.maximum(r, .015)
    V = np.stack([r*np.sin(a), v*HIGH+(0 if out else -.02), r*np.cos(a)], -1).reshape(-1, 3)
    uv = np.stack([(u+1)/2, 1-v], -1).reshape(-1, 2)
    i, j = np.meshgrid(np.arange(n-1), np.arange(m-1), indexing='ij')
    p, q, s, t = (i*m+j).ravel(), (i*m+j+1).ravel(), ((i+1)*m+j+1).ravel(), ((i+1)*m+j).ravel()
    F = np.concatenate([np.stack([p, q, s], 1), np.stack([p, s, t], 1)])
    c = V[F].mean(1)
    fn = -np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
    away = (fn*c*[1, 0, 1]).sum(1)
    F = np.where(((away > 0) == out)[:, None], F, F[:, ::-1])
    return V, F, uv, n, m


def rim(A, B, n, m):
    """The edge between the outer and the inner side."""
    ring = np.concatenate([np.arange(m), np.arange(1, n)*m+m-1, (n-1)*m+np.arange(m-2, -1, -1), np.arange(n-2, 0, -1)*m])
    k = len(ring)
    V = np.concatenate([A[ring], B[ring]])
    i = np.arange(k)
    j = (i+1) % k
    F = np.concatenate([np.stack([i, j, k+j], 1), np.stack([i, k+j, k+i], 1)])
    return V, F


def hoop(y, r, w):
    a = np.linspace(0, 2*np.pi, 97)
    sec = np.array([(0, -w), (.055, -w*.8), (.075, 0), (.055, w*.8), (0, w)])
    V = np.stack([np.stack([(r+q[0])*np.sin(a), np.full_like(a, y+q[1]), (r+q[0])*np.cos(a)], -1) for q in sec], 1).reshape(-1, 3)
    c = len(sec)
    i, j = np.meshgrid(np.arange(96), np.arange(c-1), indexing='ij')
    p, q, s, t = (i*c+j).ravel(), (i*c+j+1).ravel(), ((i+1)*c+j+1).ravel(), ((i+1)*c+j).ravel()
    F = np.concatenate([np.stack([p, q, s], 1), np.stack([p, s, t], 1)])
    fn = -np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
    bad = (fn*V[F].mean(1)*[1, 0, 1]).sum(1) < 0
    F[bad] = F[bad][:, ::-1]
    return V, F


def build(M):
    c, h, r, glow = stone()
    M.material('stone', c, high=h, rough=r, relief=.05, metres=1.6)
    M.material('lines', np.clip(np.stack([glow*.55, glow*.80, glow], -1)+.0, 0, 1), rough=.3, emit=1., alpha=np.clip(glow*1.2, 0, 1), flags=GLOW | SOFT | BOTH_SIDES)
    M.material('within', c*1.5+.02, high=h, rough=r, relief=.03, metres=1.6)
    M.material('bronze', (.36, .22, .10), rough=.34, metal=.85)
    M.material('edge', (.045, .043, .048), rough=.55, flags=BOTH_SIDES)
    for k in range(PETALS):
        a = (k+.5)*2*np.pi/PETALS
        foot = outline(0.)
        M.bone(f'petal{k}', at=(foot*np.sin(a), 0, foot*np.cos(a)))
    M.bone('hoop0', at=(0, 0, 0))
    M.bone('hoop1', at=(0, 0, 0))
    M.bone('core', at=(0, 1.2, 0))
    for k in range(PETALS):
        A, F, uv, n, m = shell(k, True)
        M.mesh(A, F, 'stone', uv=uv, bone=f'petal{k}')
        B, G, uvb, _, _ = shell(k, False)
        M.mesh(B, G, 'within', uv=uvb, bone=f'petal{k}')
        V, E = rim(A, B, n, m)
        M.mesh(V, E, 'edge', bone=f'petal{k}', smooth_=0)
        M.mesh(A*[1.004, 1, 1.004], F, 'lines', uv=uv, bone=f'petal{k}')
    for i, (y, w) in enumerate(((.86, .075), (2.34, .060))):
        V, F = hoop(y, float(outline(y/HIGH))*1.045, w)
        M.mesh(V, F, 'bronze', bone=f'hoop{i}')
    M.spot('light', 'root', (0, 1.3, 0))
    M.spot('tip', 'root', (0, HIGH, 0))
    fps = 30.
    names = M.bone_names

    def rows(t, lean, spring):
        out = np.tile(np.array(M.rest, float), (len(t), 1, 1))
        for k in range(PETALS):
            a = (k+.5)*2*np.pi/PETALS
            axis = np.array([np.cos(a), 0, -np.sin(a)])                   # tips the petal outwards
            i = names.index(f'petal{k}')
            out[:, i, 3:] = qmul(out[:, i, 3:], qaxis(axis, np.radians(lean(t, k))))
        for q in range(2):
            i = names.index(f'hoop{q}')
            s = spring(t, q)
            out[:, i, 1] += -.4*s*s*(1 if q else .5)-s*(.4 if q else .1)
            out[:, i, 0] += (1.9 if q else -1.4)*s
            out[:, i, 2] += (-1.2 if q else -1.7)*s
            out[:, i, 3:] = qaxis(np.array([.8, .1, .6 if q else -.5]), .9*s*(1 if q else -1))
        return out
    t = np.arange(int(3*fps))/fps
    M.clip('shut', rows(t[:2], lambda t, k: t*0, lambda t, q: t*0), fps)
    shiver = lambda t, k: .55*np.sin(t*31+k*2.1)*smooth(t, .4, 2.6)*.6+1.4*smooth(t, 2.2, 3.)
    # Nearly at the end the upper hoop springs a hand's breadth and rocks to rest, askew.
    give = lambda t, q: (.105*smooth(t, 2.32, 2.40)*(1+.55*np.exp(-np.maximum(t-2.40, 0)*7)*np.sin(np.maximum(t-2.40, 0)*34)) if q else t*0)
    M.clip('wake', rows(t, shiver, give), fps)
    t = np.arange(int(6*fps))/fps
    wide = [66, 50, 58, 74, 62]
    opens = lambda t, k: 1.4+wide[k]*smooth(t, .25+.22*((k*2) % 5), 4.0+.25*((k*2) % 5))**1.15+1.6*np.sin(t*2.4+k)*smooth(t, .4, 1.2)*(1-smooth(t, 3.6, 5.6))
    M.clip('open', rows(t, opens, lambda t, q: (.105 if q else 0)+smooth(t, .0+.12*q, 1.3+.12*q)*(1-(.105 if q else 0))), fps)
