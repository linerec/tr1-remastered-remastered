"""Her boots as she stepped out of them, for telephone.film: one stands, one has fallen over, and the desert has run out of both on to the carpet.
0 0 0 on the floor between them; they point along z. By program."""
import numpy as np

from setkit import tiling, tube

SIDE = 512


def hide():
    n = SIDE
    a, b = tiling(n, 25, 1.7, 2, 200), tiling(n, 26, 1., 20, 300)
    c = np.array([118, 74, 42], np.float32)*(1+.14*a[..., None]+.10*b[..., None])
    y = np.linspace(0, 1, n)[:, None]
    d = np.clip(1.5*(y-.45)+.5*a, 0, 1)[..., None]*.7
    c = c*(1-d)+np.array([200, 164, 116], np.float32)*d*(1+.05*b[..., None])
    return np.clip(c, 0, 255).astype(np.uint8), np.clip(.5+.2*b+.2*a, 0, 1)


def sand():
    n = SIDE
    a, b = tiling(n, 35, 1.5, 2, 100), tiling(n, 36, .4, 60, 256)
    c = np.array([206, 170, 120], np.float32)*(1+.06*a[..., None]+.16*b[..., None])
    return np.clip(c, 0, 255).astype(np.uint8), np.clip(.5+.35*b, 0, 1)


def loft(rings):
    """Rings of equal length one over the other -> corners, triangles, uv."""
    R = np.asarray(rings, float)
    m, n = R.shape[:2]
    V = np.concatenate([R, R[:, :1]], 1).reshape(-1, 3)
    F = [(i*(n+1)+j, i*(n+1)+j+1, (i+1)*(n+1)+j+1) for i in range(m-1) for j in range(n)]+[(i*(n+1)+j, (i+1)*(n+1)+j+1, (i+1)*(n+1)+j) for i in range(m-1) for j in range(n)]
    uv = np.stack(np.meshgrid(np.linspace(0, 2, n+1), np.linspace(1, 0, m)), -1).reshape(-1, 2)
    return V, np.array(F), uv


def outline(t, wide, back, front, toe):
    """A foot seen from above: t round it; heel at -back, toe at front."""
    x = np.sin(t)
    z = np.cos(t)
    half = np.where(z > 0, wide*(1+.10*np.sin(np.clip(z, 0, 1)*np.pi)), wide*.82)
    return np.sign(x)*np.abs(x)**(.80 if toe else 1)*half, np.where(z > 0, front*np.abs(z)**.92, -back*np.abs(z)**.9)


def boot(M, put):
    t = np.arange(36)*2*np.pi/36
    ring = lambda y, w, b, f, toe=True: np.stack([outline(t, w, b, f, toe)[0], np.full(36, y), outline(t, w, b, f, toe)[1]], 1)
    sole = [ring(0, .046, .088, .176), ring(.004, .049, .092, .181), ring(.022, .049, .092, .181), ring(.026, .046, .089, .177)]
    V, F, uv = loft(sole)
    M.mesh(put(V), F, 'sole', uv=uv, smooth_=35, flags=1)
    c = put(np.concatenate([sole[0], [[0, 0, .04]]]))
    M.mesh(c, [(j, 36, (j+1) % 36) for j in range(36)], 'sole', flags=1)
    up = []
    for y, w, b, f in ((.026, .0445, .087, .174), (.045, .0450, .087, .172), (.062, .0435, .086, .160), (.080, .0420, .085, .128), (.098, .0410, .083, .088), (.118, .0415, .081, .064),
                       (.145, .0430, .080, .056), (.175, .0460, .082, .058), (.205, .0490, .086, .062), (.228, .0510, .090, .066)):
        up.append(ring(y, w, b, f, y < .09))
    rnd = np.random.default_rng(6)
    for i, r in enumerate(up):                                                          # it has been walked in: folds over the instep, the shaft leans
        s = np.clip((r[:, 1]-.09)/.14, 0, 1)
        r[:, 0] += .010*s*s
        r += .0016*np.sin(t*5+i*1.7)[:, None]*[1, 0, 1]*(1 if i > 2 else .2)
    V, F, uv = loft(up)
    M.mesh(put(V), F, 'hide', uv=uv, smooth_=70, flags=1)
    inn = [r*[.93, 1, .95]-[0, .002+.0*i, 0] for i, r in enumerate(up[::-1][:5])]
    V, F, uv = loft([up[-1]+[0, .003, 0]]+inn)
    M.mesh(put(V), F, 'lining', uv=uv, flags=1)
    front = lambda y: np.interp(y, [.080, .098, .118, .145, .175, .205, .228], [.128, .088, .064, .056, .058, .062, .066])
    for k, y in enumerate((.088, .104, .124, .148, .174, .200)):                          # laces, loose
        z = front(y)+.004
        lean = .010*np.clip((y-.09)/.14, 0, 1)**2
        for s in (1, -1):
            V, F = tube(put(np.array([[lean-s*.020, y-.004, z-.010], [lean, y+.004, z+.004], [lean+s*.020, y+.012, z-.010]])), .0020, 6)
            M.mesh(V, F, 'lace')
    for s in (1, -1):
        z = front(.21)
        V, F = tube(put(np.array([[.008+s*.014, .212, z+.002], [.010+s*.034, .196, z+.022], [.010+s*.046, .150, z+.030], [.012+s*.060, .100, z+.050+.01*s]])), .0019, 6)
        M.mesh(V, F, 'lace')


def build(M):
    c, h = hide()
    M.material('hide', c, high=h, rough=.86, relief=.0012, metres=.22, flags=1)
    M.material('sole', (.035, .030, .026), rough=.9)
    M.material('lining', (.16, .115, .07), rough=.95, flags=1)
    M.material('lace', (.34, .25, .15), rough=.9)
    c, h = sand()
    M.material('sand', c, high=h, rough=.98, relief=.0012, metres=.25)
    a = np.radians(14)
    turn = np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])
    boot(M, lambda V: np.asarray(V)@turn.T+[-.105, 0, 0])
    b, e = np.radians(-86), np.radians(-38)                                             # on its side
    roll = np.array([[np.cos(b), -np.sin(b), 0], [np.sin(b), np.cos(b), 0], [0, 0, 1]])
    yaw = np.array([[np.cos(e), 0, np.sin(e)], [0, 1, 0], [-np.sin(e), 0, np.cos(e)]])
    boot(M, lambda V: (np.asarray(V)*[-1, 1, 1])[:, :]@roll.T@yaw.T+[.080, .049, -.04])
    # What ran out of them: a low fan, thin at its edge, grains beside it.
    n = 44
    x, z = np.meshgrid(np.linspace(-.02, .46, n), np.linspace(-.26, .16, n))
    r = np.hypot((x-.20)/.20, (z+.07)/.15)
    an = np.arctan2(z+.07, x-.20)
    y = .020*np.clip(1-r*(1+.16*np.sin(3*an+1)+.10*np.sin(7*an)), 0, 1)**1.3-.0008+.0011*np.sin(x*160+4*np.sin(z*30))*(r < 1)
    V = np.stack([x, y, z], -1).reshape(-1, 3)
    F = [(i*n+j, (i+1)*n+j+1, i*n+j+1) for i in range(n-1) for j in range(n-1)]+[(i*n+j, (i+1)*n+j, (i+1)*n+j+1) for i in range(n-1) for j in range(n-1)]
    F = np.array([f for f in F if V[list(f), 1].max() > -.0006])[:, ::-1]
    M.mesh(V, F, 'sand', uv=V[:, [0, 2]]*4, smooth_=80, flags=1)
    g = np.random.default_rng(8)
    for k in range(150):
        q, s = g.normal([.20, -.07], [.15, .11]), g.uniform(.0008, .0020)
        T = np.array([[1, 0, -.7], [-1, 0, -.7], [0, 0, 1.2], [0, 1.4, 0]])*s+[q[0], .0002, q[1]]
        M.mesh(T, [(0, 1, 3), (1, 2, 3), (2, 0, 3)], 'sand', uv=T[:, [0, 2]]*4, smooth_=0, flags=1)
