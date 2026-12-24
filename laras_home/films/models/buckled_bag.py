"""An old canvas rucksack that nobody has unpacked, for telephone.film: its flap down, both straps buckled, a rolled blanket on top, desert dust in its
cloth. 0 0 0 on the floor under its middle, y up; its front looks along +z. Everything is made here, the cloth is a picture by program."""
import numpy as np

from setkit import tiling, tube

SIDE = 512
HIGH = .46


def wide(y):
    """Half its width at a height: full below, drawn together at the neck."""
    return .172+.012*np.sin(np.pi*np.clip(y/.34, 0, 1))-.040*np.clip((y-.30)/.16, 0, 1)**1.4-.030*np.clip((.035-y)/.035, 0, 1)**2


def deep(y):
    return .100+.022*np.sin(np.pi*np.clip((y+.02)/.36, 0, 1))-.030*np.clip((y-.28)/.18, 0, 1)**1.3-.026*np.clip((.035-y)/.035, 0, 1)**2


def front(x, y):
    """How far its front stands out."""
    return deep(y)*(1-np.clip(np.abs(x)/wide(y), 0, 1)**2.7)**(1/2.2)


def folds(x, y):
    return .0055*np.sin(9*y/.46*np.pi+7*x+1.3*np.sin(13*x))*np.exp(-((y-.16)/.17)**2)+.0035*np.sin(31*x+9*y)*np.exp(-((y-.30)/.10)**2)


def cloth():
    n = SIDE
    a, b = tiling(n, 31, 1.7, 2, 160), tiling(n, 32, .7, 30, 250)
    i, j = np.mgrid[0:n, 0:n]
    weave = .5*np.sin(i*2*np.pi*96/n)+.5*np.sin(j*2*np.pi*96/n)
    c = np.array([148, 126, 88], np.float32)*(1+.10*a[..., None]+.05*b[..., None]+.05*weave[..., None])
    dust = np.clip(1.5*(i/n-.55)+.35*a, 0, 1)[..., None]*.6                                    # sand sits in its lower half
    c = c*(1-dust)+np.array([206, 170, 122], np.float32)*dust
    return np.clip(c, 0, 255).astype(np.uint8), np.clip(.5+.22*weave+.14*b, 0, 1)


def grid(M, X, Y, Z, material, closed=False, uv=None, smooth=60.):
    """A sheet (or a tube, closed along the second axis) of points r x c; two-sided"""
    r, c = X.shape
    V = np.stack([X, Y, Z], -1).reshape(-1, 3)
    F = []
    for i in range(r-1):
        for j in range(c if closed else c-1):
            k = (j+1) % c
            F += [(i*c+j, i*c+k, (i+1)*c+k), (i*c+j, (i+1)*c+k, (i+1)*c+j)]
    out(M, V, F, material, uv=uv, smooth_=smooth)


def out(M, V, F, material, **k):
    """faces turned outwards, from the middle of what they close in"""
    V, F = np.asarray(V, float), np.asarray(F, int)
    p = V-V.mean(0)
    N = np.cross(p[F[:, 1]]-p[F[:, 0]], p[F[:, 2]]-p[F[:, 0]])
    if (N*p[F].mean(1)).sum() > 0:                                                            # (the kit counts x to the left: outwards is below nought here)
        F = F[:, ::-1]
    M.mesh(V, F, material, flags=1, **k)


def bag(M, at, k, h, material='canvas'):
    """The sack itself, or a pocket of it: at, how much of its size, how high"""
    y = np.concatenate([[0, .004, .012, .024, .040], np.linspace(.07, .40, 12), [.425, .445, HIGH]])
    a = np.linspace(0, 2*np.pi, 57)[:-1]
    X, Y, Z = [], [], []
    for v in y:
        w, d = wide(v), deep(v)
        s, c = np.sin(a), np.cos(a)
        x, z = w*np.sign(s)*np.abs(s)**(2/2.7), d*np.sign(c)*np.abs(c)**(2/2.7)
        o = 1+folds(x, v)/.12
        X.append(x*o), Y.append(np.full(len(a), v)), Z.append(z*o)
    X, Y, Z = map(np.array, (X, Y, Z))
    X[0], Z[0] = X[0]*.02, Z[0]*.02
    X[-1], Z[-1] = X[-1]*.10, Z[-1]*.10
    uv = np.stack([np.broadcast_to(a/(2*np.pi)*3, X.shape), 1-Y/HIGH], -1).reshape(-1, 2)
    grid(M, X*k[0]+at[0], Y*h/HIGH+at[1], Z*k[1]+at[2], material, True, uv)


def strip(M, x0, half, path, thick, material, bend=0.):
    """A strap along points (y, z) of the middle plane, with edges: half as wide as `half`, thick"""
    p = np.asarray(path, float)
    t = np.gradient(p, axis=0)
    t /= np.linalg.norm(t, axis=1, keepdims=True)
    n = np.stack([-t[:, 1], t[:, 0]], 1)
    if n[len(n)//2, 1] < 0:
        n = -n
    ring = [(-half, 0), (-half*.8, thick), (half*.8, thick), (half, 0)]
    X = np.array([[x0+u for u, _ in ring] for _ in p])
    Y = np.array([[q[0]+m[0]*h for _, h in ring] for q, m in zip(p, n)])
    Z = np.array([[q[1]+m[1]*h for _, h in ring] for q, m in zip(p, n)])
    out(M, np.stack([X, Y, Z], -1).reshape(-1, 3), [f for i in range(len(p)-1) for j in range(3) for f in ((i*4+j, i*4+j+1, i*4+j+5), (i*4+j, i*4+j+5, i*4+j+4))], material, smooth_=35)


def over(x, end, off, start=-.045):
    """The way over the top and down the front at x: (y, z), from behind the neck to the height `end`"""
    z = np.linspace(start, front(x, .435)+off*.6, 9)
    top = np.stack([HIGH+off+.004-.020*np.clip(z/.075, 0, 1)**2, z], 1)
    y = np.linspace(.425, end, 16)
    return np.concatenate([top, np.stack([y, front(x, y)*(1+folds(x, y)/.12)+off], 1)])


def buckle(M, x, y, z):
    w, h = .021, .017
    ring = np.array([[-w, -h, 0], [w, -h, 0], [w, h, 0], [-w, h, 0], [-w, -h, 0]])+[x, y, z]
    for a, b in zip(ring, ring[1:]):
        V, F = tube(np.array([a, (a+b)/2, b]), .0026, 6)
        out(M, V, F, 'brass')
    V, F = tube(np.array([[x, y-h, z+.001], [x, y, z+.004], [x, y+h+.004, z+.003]]), .0018, 6)
    out(M, V, F, 'brass')


def build(M):
    c, h = cloth()
    M.material('canvas', c, high=h, rough=.95, relief=.0006, metres=.25, flags=1)
    M.material('flap', np.clip(c*np.array([.86, .84, .82]), 0, 255).astype(np.uint8), high=h, rough=.93, relief=.0006, metres=.25, flags=1)
    M.material('leather', (.145, .072, .034), rough=.55, flags=1)
    M.material('hem', (.090, .048, .024), rough=.7, flags=1)
    M.material('brass', (.60, .44, .19), rough=.32, metal=.9, flags=1)
    M.material('wool', (.19, .055, .045), rough=1., flags=1)
    M.material('wool2', (.34, .30, .24), rough=1., flags=1)
    bag(M, (0, 0, 0), (1, 1), HIGH)
    for s in (-1, 1):
        bag(M, (s*.176, .035, .004), (.30, .62), .235)                                        # a pocket at each side
    # the flap: over the neck, down to half of its height, heavier at its corners
    x = np.linspace(-.150, .150, 21)
    P = np.array([over(v, .215+.018*np.cos(v/.150*np.pi/2)**2-.012, .0065) for v in x])
    X = np.broadcast_to(x[:, None], P.shape[:2])
    uv = np.stack([X.ravel()/.30+.5, np.broadcast_to(np.linspace(0, 1, P.shape[1]), P.shape[:2]).ravel()], 1)
    grid(M, X, P[..., 0], P[..., 1], 'flap', uv=uv)
    edge = np.stack([x, P[:, -1, 0], P[:, -1, 1]+.0015], 1)
    V, F = tube(edge, .0034, 6)
    out(M, V, F, 'hem')
    for s in (-1, 1):
        V, F = tube(np.stack([np.full(P.shape[1], s*.150), P[0 if s < 0 else -1, :, 0], P[0 if s < 0 else -1, :, 1]], 1), .0030, 6)
        out(M, V, F, 'hem')
    # two straps, buckled; what is left of them hangs down
    for s in (-1, 1):
        u = s*.074
        strip(M, u, .0135, over(u, .150, .0105, -.02), .0030, 'leather')
        y = np.linspace(.262, .118, 10)
        strip(M, u+.002*s, .0125, np.stack([y, front(u, y)*(1+folds(u, y)/.12)+.0165+.006*np.linspace(0, 1, 10)**3], 1), .0026, 'leather')
        buckle(M, u, .205, float(front(u, .205)*(1+folds(u, .205)/.12)+.0215))
        for y0 in (.232, .176):                                                               # the two loops that hold the end
            strip(M, u, .0165, np.stack([np.linspace(y0+.005, y0-.005, 3), np.full(3, float(front(u, y0)*(1+folds(u, y0)/.12)+.0215))], 1), .0022, 'hem')
    # the blanket, rolled, and its two thongs
    a = np.linspace(0, 2*np.pi, 25)[:-1]
    xs = np.linspace(-.205, .205, 15)
    r = .060+.0022*np.sin(xs*61)-.006*np.exp(-((np.abs(xs)-.105)/.016)**2)
    cy, cz = HIGH+.058, -.018
    grid(M, np.broadcast_to(xs[:, None], (15, 24)), cy+r[:, None]*np.sin(a), cz+r[:, None]*np.cos(a), 'wool', True)
    for s in (-1, 1):
        t = np.linspace(0, 5.2*np.pi, 90)                                                      # its end: the roll seen from the side
        q = .0585*(1-t/(5.6*np.pi))
        V, F = tube(np.stack([np.full(90, s*.2065), cy+q*np.sin(t), cz+q*np.cos(t)], 1), .0052, 6)
        out(M, V, F, 'wool2')
        b = np.linspace(-.6*np.pi, 1.6*np.pi, 22)
        strip(M, s*.105, .0085, np.stack([cy+.0565*np.sin(b), cz+.0565*np.cos(b)], 1), .0030, 'leather')
        buckle(M, s*.105, cy+.012, cz+.0605)
