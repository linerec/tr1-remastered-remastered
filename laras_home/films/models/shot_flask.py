"""A desert flask that somebody has shot through, for telephone.film. 0 0 0 on the table under its middle, y up; its broad side looks along z.

The hole goes clean through: in at the front (z > 0) with the tin bent inwards, out at the back with the tin torn outwards. One can see
through it. Spot: hole (its middle). Everything is made here; the felt is a picture by program."""
import numpy as np

from setkit import tiling

SIDE = 512
WIDE, DEEP, HIGH, SQUARE = .078, .034, .205, 2.6          # half of its width and depth, the body's height, how square it is
HOLE, AT = .0078, .122                                    # radius and height of the hole
PATCH = .030                                              # the square round the hole that is laid in rings


def across(x):
    """Half the depth at x of the straight part."""
    return DEEP*(1-np.clip(np.abs(x)/WIDE, 0, 1)**SQUARE)**(1/SQUARE)


def slim(y):
    """How much of its full size the body has at a height: rounded foot and shoulder, straight between .05 and .165."""
    a = np.clip((.022-y)/.022, 0, 1)
    b = np.clip((y-.168)/(HIGH-.168), 0, 1)
    return (1-.16*a**2.2)*np.sqrt(np.clip(1-(.86*b)**2.6, 0, 1))


def felt():
    n = SIDE
    a, b = tiling(n, 15, 1.6, 2, 200), tiling(n, 16, .8, 40, 250)
    c = np.array([104, 96, 70], np.float32)*(1+.10*a[..., None]+.10*b[..., None])
    y = np.linspace(0, 1, n)[:, None]
    dust = np.clip(1.4*(y-.55)+.35*a, 0, 1)[..., None]*.55                              # sand has crept up from its foot
    c = c*(1-dust)+np.array([196, 160, 112], np.float32)*dust*(1+.06*b[..., None])
    return np.clip(c, 0, 255).astype(np.uint8), np.clip(.5+.25*b+.12*a, 0, 1)


def ring(M, p, material, at=(0, 0, 0), n=26):
    p = np.asarray(p, float)
    a = np.arange(n)*2*np.pi/n
    V = np.stack([p[:, None, 0]*np.sin(a), np.broadcast_to(p[:, None, 1], (len(p), n)), p[:, None, 0]*np.cos(a)], -1).reshape(-1, 3)+np.asarray(at, float)
    i, j = np.meshgrid(np.arange(len(p)-1), np.arange(n), indexing='ij')
    b, c, d, e = i*n+j, i*n+(j+1) % n, (i+1)*n+(j+1) % n, (i+1)*n+j
    M.mesh(V, np.concatenate([np.stack([b, d, c], -1).reshape(-1, 3), np.stack([b, e, d], -1).reshape(-1, 3)]), material, smooth_=50)


def body(M):
    # Columns that stand on x = +-PATCH and rows on AT +- PATCH, so that the square round the hole closes with its neighbours.
    m = 8
    inner = np.linspace(-PATCH, PATCH, m+1)
    side = np.linspace(0, 1, 9)[1:]
    x = np.concatenate([-(PATCH+(WIDE-PATCH)*np.sin(side[::-1]*np.pi/2)), inner, PATCH+(WIDE-PATCH)*np.sin(side*np.pi/2)])
    rows = np.concatenate([[0, .004, .010, .016, .022, .036, .052, .072], np.linspace(AT-PATCH, AT+PATCH, m+1), [.158, .168, .176, .184, .191, .197, .201, HIGH]])
    k0 = 8
    for s in (1, -1):
        X, Y = np.meshgrid(x, rows)
        q = slim(Y)
        V = np.stack([X*q, Y, s*across(X)*q], -1)
        V[0], V[-1] = V[0]*[1, 0, 1], V[-1]*[1, 0, 1]+[0, HIGH, 0]
        dent = np.exp(-(((X+.040)/.020)**2+((Y-.055)/.026)**2))                      # it has fallen, too
        V[..., 2] -= s*(.007 if s > 0 else 0)*dent
        nx, F = len(x), []
        for i in range(len(rows)-1):
            for j in range(nx-1):
                if k0 <= i < k0+m and 8 <= j < 8+m:
                    continue
                a, b, c, d = i*nx+j, i*nx+j+1, (i+1)*nx+j+1, (i+1)*nx+j
                F += [(a, b, c), (a, c, d)] if s < 0 else [(a, c, b), (a, d, c)]
        uv = np.stack([.5+s*X.ravel()/(2*WIDE)*.98, 1-Y.ravel()/HIGH], 1)
        M.mesh(V.reshape(-1, 3), F, 'felt', uv=uv, smooth_=55)
        # The square: from its rim, corner by corner the neighbours' own, to the torn edge of the hole.
        g = np.linspace(-PATCH, PATCH, m+1)
        rim = np.array([(g[t], -PATCH) for t in range(m)]+[(PATCH, g[t]) for t in range(m)]+[(g[m-t], PATCH) for t in range(m)]+[(-PATCH, g[m-t]) for t in range(m)])
        # Three corners on every stretch of it, so that the tongues are round.
        rim = np.concatenate([rim+(np.roll(rim, -1, 0)-rim)*k/3 for k in range(3)], 1).reshape(-1, 2)
        n = len(rim)
        ang = np.arctan2(rim[:, 1], rim[:, 0])
        edge = np.stack([np.cos(ang), np.sin(ang)], 1)
        a = ang+(0 if s > 0 else 1.9)
        tongue = .5+.5*np.sin(5*a+.9*np.sin(2*a+.4)+.5)                                # five tongues, none like the next
        uneven = .72+.28*np.sin(a+1.1)+.16*np.sin(3*a+2.)
        burst = 1+.05*np.sin(4*a+1.)+.035*np.sin(9*a)+.02*np.sin(23*a)               # the felt round it is burst, not cut
        tip = HOLE*(1.20-.30*tongue*uneven)
        lip = (.0062 if s < 0 else -.0058)*(.35+.65*tongue*uneven)                     # in at the front, out at the back
        # radius, height over the wall (metres), then the metal comes back .0011 thinner on its other side
        thick = .0011
        rows_ = [(None, 0*a), (.0190+0*a, 0*a), (.0126*burst, .0002+0*a), (.0121*burst, .0009+0*a), (.0114*burst, 0*a),
                 (.0125*burst, -.0008+0*a), (.0112*burst, .0001+0*a), (.0104+0*a, .10*lip), ((.0104+tip)/2, .42*lip), (tip+.0004, .92*lip), (tip, lip), (tip+.0006, lip-np.sign(lip)*-.0004),
                 ((.0104+tip)/2+thick, .42*lip+np.sign(lip)*.4*thick), (.0112+0*a, -.0006+0*a)]
        L, z_ = [], []
        for r, up in rows_:
            L.append(rim if r is None else edge*np.asarray(r)[:, None])
            z_.append(np.broadcast_to(up, n))
        P = np.concatenate(L)
        z = across(P[:, 0])+np.concatenate(z_)
        z[:n] = across(rim[:, 0])
        # On the rim's straight stretches the neighbours are straight, too.
        z[:n] = np.repeat(z[:n:3], 3)+np.tile([0, 1/3, 2/3], n//3)*(np.repeat(np.roll(z[:n:3], -1), 3)-np.repeat(z[:n:3], 3))
        V = np.stack([P[:, 0], AT+P[:, 1], s*z], 1)
        uv = np.stack([.5+s*V[:, 0]/(2*WIDE)*.98, 1-V[:, 1]/HIGH], 1)
        for r0, r1, material in ((0, 4, 'felt'), (5, len(rows_)-1, 'bare')):
            F = []
            for r in range(r0, r1):
                for q in range(n):
                    a_, b, c, d = r*n+q, r*n+(q+1) % n, (r+1)*n+(q+1) % n, (r+1)*n+q
                    F += [(a_, b, c), (a_, c, d)] if s < 0 else [(a_, c, b), (a_, d, c)]
            M.mesh(V, F, material, uv=uv, smooth_=55 if material == 'felt' else 75, flags=0 if material == 'felt' else 1)
    # Inside it is dark: a pipe a little wider than the hole, seen from within.
    a = np.arange(24)*2*np.pi/24
    p = np.stack([np.cos(a)*.0125, AT+np.sin(a)*.0125], 1)
    V = np.concatenate([np.column_stack([p, np.full(24, z)]) for z in (-DEEP*.93, DEEP*.93)])
    F = [(j, (j+1) % 24, 24+j) for j in range(24)]+[((j+1) % 24, 24+(j+1) % 24, 24+j) for j in range(24)]
    M.mesh(V, F, 'dark', flags=1)


def build(M):
    c, h = felt()
    M.material('felt', c, high=h, rough=.95, relief=.0008, metres=.16)
    M.material('bare', (.42, .41, .39), rough=.48, metal=.9, flags=1)
    M.material('dark', (.004, .004, .004), rough=1., flags=1)
    M.material('tin', (.40, .40, .38), rough=.42, metal=.85)
    M.material('strap', (.12, .062, .030), rough=.7)
    body(M)
    ring(M, [(.030, HIGH-.006), (.027, HIGH+.004), (.020, HIGH+.010), (.019, HIGH+.016)], 'tin')
    ring(M, [(.0215, HIGH+.012), (.0225, HIGH+.014), (.0225, HIGH+.031), (.020, HIGH+.035), (0, HIGH+.036)], 'tin')
    # The strap round it, over the shoulders, with its slack on the table's side.
    t = np.linspace(0, 1, 40)
    y = np.linspace(.004, HIGH-.004, 40)
    for s in (1, -1):
        q = slim(y)
        x0 = s*(WIDE*q+.0016)
        V = np.concatenate([np.column_stack([x0, y, np.full(40, z)]) for z in (-.011, .011)])
        F = [(i, i+1, 40+i) for i in range(39)]+[(i+1, 41+i, 40+i) for i in range(39)]
        M.mesh(V, F, 'strap', flags=1)
    M.spot('hole', at=(0, AT, 0))
