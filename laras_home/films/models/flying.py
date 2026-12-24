"""What several things that burst have in common: pieces thrown, turning, gone. Metres, seconds; numpy only."""
import numpy as np

from modelkit import qaxis, qmul

G = 9.81
AWAY = -400.                                                       # where a piece is when it has gone


def thrown(rest, speed, spin, delay, seconds, fps=20., floor=-6., drag=.10):
    """rest n x 7 (place, turn); speed n x 3 metres a second; spin n x 4 (axis, turns a second); delay n. -> frames x n x 7.
    A piece rests until its moment, flies with a little of the air's resistance, and is taken away once it is under `floor`."""
    n = len(rest)
    t = np.arange(int(seconds*fps)+1)/fps
    out = np.tile(np.asarray(rest, float), (len(t), 1, 1))
    speed, spin, delay = np.asarray(speed, float), np.asarray(spin, float), np.asarray(delay, float)
    for f, now in enumerate(t):
        s = np.maximum(now-delay, 0)[:, None]
        k = (1-np.exp(-drag*s))/drag                               # as if the air held it back
        p = rest[:, :3]+speed*k
        p[:, 1] = rest[:, 1]+(speed[:, 1]+G/drag)*k[:, 0]-G/drag*s[:, 0]
        q = qmul(qaxis(spin[:, :3], spin[:, 3]*6.2831853*s[:, 0]), rest[:, 3:])
        gone = (p[:, 1] < floor) & (s[:, 0] > 0)
        p[gone, 1] = AWAY
        out[f, :, :3], out[f, :, 3:] = p, q
    return out


def aimed(p, target, seconds, drag=.10):
    """The speed with which a piece at p is at `target` after so many seconds."""
    p, target = np.asarray(p, float), np.asarray(target, float)
    k = (1-np.exp(-drag*seconds))/drag
    v = (target-p)/k
    v[1] = (target[1]-p[1]+G/drag*seconds)/k-G/drag
    return v


def slab(a, b, c, d, thick, bevel=.12):
    """A plate from four corners (seen from outside: a lower left, b lower right, c upper right, d upper left), its rim bevelled, `thick` deep.
    -> corners, faces (counter-clockwise from outside in a left-handed room), uv in metres along its lower edge and up."""
    a, b, c, d = [np.asarray(q, float) for q in (a, b, c, d)]
    e = (b-a)/np.linalg.norm(b-a)
    n = np.cross(d-a, e)                                           # outwards: x right, y up, z away is left-handed
    n /= np.linalg.norm(n)
    u = np.cross(e, n)
    if u@(d-a) < 0:
        u = -u
    m = (a+b+c+d)/4
    inner = [q+(np.sign((m-q)@e)*e+np.sign((m-q)@u)*u)*bevel for q in (a, b, c, d)]
    V, F, UV = [], [], []

    def quad(q):
        k = len(V)
        V.extend(q)
        F.extend([(k, k+1, k+2), (k, k+2, k+3)])
        UV.extend([((p-a)@e, -((p-a)@u)) for p in q])
    quad(inner)
    outer = [q-n*bevel for q in (a, b, c, d)]
    back = [q-n*thick for q in (a, b, c, d)]
    for i in range(4):
        j = (i+1) % 4
        quad([outer[i], outer[j], inner[j], inner[i]])
        quad([back[i], back[j], outer[j], outer[i]])
    quad([back[1], back[0], back[3], back[2]])
    return np.array(V), np.array(F), np.array(UV), n
