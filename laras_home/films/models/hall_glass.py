"""The tall window over the porch in mansion.film, where the flight ends: leaded lights in the two lancets and the quatrefoil, a finger's
breadth before the brown panes of the level. Two models of one shape: hall_glass by day (it mirrors the sky), hall_light when the lamps are on.
In the film's metres (0 0 0 the doorstep): the window lies in the plane x 0, its picture z -2.36 .. 2.36, y 7.08 .. 14.16."""
import numpy as np

from modelkit import BOTH_SIDES, GLOW
from setkit import smooth, tiling

SIDE = 1024
LOW, SIZE, WIDE = 7.08, 7.08, 4.72                                  # where the picture begins, how high and wide it is
# Measured on the picture: along it (upwards), across it. A lancet's half, from its foot to its tip.
HALF = [(.113, .131), (.41, .131), (.440, .122), (.462, .098), (.466, .068), (.476, .050), (.500, .052), (.526, .040), (.560, .0)]
FOIL = [(.0, .127), (.036, .108), (.052, .078), (.052, .052), (.078, .050), (.103, .034), (.126, .0)]          # a quarter of the quatrefoil


def lancet(mid):
    h = np.array(HALF)
    p = np.concatenate([np.stack([h[:, 0], mid+h[:, 1]], 1), np.stack([h[::-1, 0], mid-h[::-1, 1]], 1)[1:]])
    return p


def foil(u, v):
    q = np.array(FOIL)
    a = np.stack([q[:, 0], q[:, 1]], 1)
    p = np.concatenate([a, (a*[1, -1])[::-1][1:], (a*[-1, -1])[1:], (a*[-1, 1])[::-1][1:-1]])
    return p+[u, v]


def leads(lit):
    """Diamond panes in lead, each a little pillow and a little different: what one sees of the hall behind, or of the sky before."""
    n = SIDE
    y, x = np.mgrid[0:n, 0:n]/n
    k = 9.
    a, b = (x+y)*k, (x-y)*k
    ia, ib = np.floor(a), np.floor(b)
    fa, fb = a-ia, b-ib
    edge = np.minimum(np.minimum(fa, 1-fa), np.minimum(fb, 1-fb))
    r = np.random.default_rng(6).random((18, 18))
    own = r[(ia % 9).astype(int), (ib % 9).astype(int)]
    lead = 1-smooth(edge, .045, .075)
    pillow = np.sin(np.pi*fa)*np.sin(np.pi*fb)
    wave = tiling(n, 9, 2.6, 2, 40)
    high = np.clip(.45+.40*pillow+.05*wave+.35*lead*(1-smooth(edge, 0, .05)*.4), 0, 1)
    if lit:
        warm = np.stack([1.+0*own, .62+.10*own, .24+.10*own], -1)*(.45+.55*own+.35*pillow)[..., None]*(1+.10*wave[..., None])
        c = warm*(1-lead[..., None])+np.array([.02, .012, .006])*lead[..., None]
    else:
        c = np.stack([.040+.03*own, .055+.035*own, .075+.045*own], -1)*(1-lead[..., None])+np.array([.10, .10, .105])*lead[..., None]
    return np.clip(c, 0, 1).astype(np.float32), high.astype(np.float32), np.clip(.10+.06*own+.45*lead, 0, 1).astype(np.float32)


def build(M, lit=False):
    import mapbox_earcut as earcut
    c, h, r = leads(lit)
    if lit:
        M.material('panes', colour=c, emit=2.1, flags=GLOW | BOTH_SIDES)
    else:
        M.material('panes', colour=c, high=h, rough=r, relief=.018, metres=1.1, flags=BOTH_SIDES)
    for p in (lancet(.345), lancet(.675), foil(.665, .510)):
        z = -WIDE/2+p[:, 1]*WIDE
        y = LOW+p[:, 0]*SIZE
        f = np.asarray(earcut.triangulate_float64(np.stack([z, y], 1), np.array([len(p)], np.uint32))).reshape(-1, 3)
        V = np.stack([np.full(len(p), .035), y, z], 1)
        n = -np.cross(V[f[:, 1]]-V[f[:, 0]], V[f[:, 2]]-V[f[:, 0]])
        f[n[:, 0] < 0] = f[n[:, 0] < 0][:, ::-1]
        M.mesh(V, f, 'panes', uv=np.stack([z/1.1, -y/1.1], 1), smooth_=0)
    M.spot('middle', at=(.2, 9.6, 0))
