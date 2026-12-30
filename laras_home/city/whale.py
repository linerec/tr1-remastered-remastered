"""The great whale of the sea sparkle (GLOW.md): a humpback after its real measures, in units of its own length.

x runs forward (0 at the snout, -1 at the notch of the flukes), y up, z to its right. Every corner carries where it sits, so that the
picture can draw the lines of light and the bend of the body by itself:
  p, n     place and way out
  a        t (0 snout .. 1 tail) or, on a fin, how far out; angle round the body in half turns (-1..1, 0 = right side, .5 = back, -.5 = belly) or, on a fin, along the chord
  kind     0 body, 1 right breast fin, 2 left breast fin, 3 flukes; bump: how much of a knob it is
file: '<8s4I' KMSWHAL1, corners, triangles * 3, 0, 0; corners of 40 bytes '<3f3f2f2f'; indices u4
"""
import sys, struct
import numpy as np
from scipy.interpolate import PchipInterpolator as P

T = [0, .008, .03, .08, .15, .22, .30, .38, .48, .58, .68, .78, .86, .93, .975, 1.0]
WIDE = P(T, [.0, .021, .042, .062, .077, .088, .099, .104, .097, .079, .056, .034, .021, .0135, .010, .004])
UP = P(T, [.0, .011, .020, .030, .041, .053, .068, .077, .076, .067, .053, .040, .032, .0245, .014, .004])
LOW = P(T, [.0, .014, .032, .054, .073, .088, .097, .097, .086, .068, .050, .037, .029, .0225, .013, .004])
MID = P(T, [-.006, -.006, -.005, -.002, .001, .002, .001, .0, .0, .001, .003, .006, .007, .006, .005, .005])
MOUTH = P([0, .02, .06, .12, .18, .225, .25], [.10, .10, .085, .05, -.02, -.115, -.17])         # the line of the mouth, half turns
EYE = (.243, -.070)
FIN = (.300, -.150)


def bumps():
    """the knobs of head and jaw: t, half turns, size"""
    r = np.random.RandomState(7); out = []
    for i in range(9): out.append((.016 + .0205 * i + .003 * r.randn(), .5 + .010 * r.randn(), .85 + .35 * r.rand()))                    # along the middle of the upper jaw
    for side in (0, 1):
        for i in range(8):
            t = .020 + .024 * i + .004 * r.randn(); a = .5 - (.23 - .06 * t / .2) + .020 * r.randn(); out.append((t, a if side == 0 else 1 - a, .70 + .40 * r.rand()))
        for i in range(10):
            t = .010 + .0195 * i + .004 * r.randn(); a = float(MOUTH(max(t, 0))) - .075 - .045 * r.rand(); out.append((max(t, .006), a if side == 0 else 1 - a, .60 + .40 * r.rand()))
        for i in range(5):
            t = .008 + .013 * i; a = -.27 - .12 * r.rand(); out.append((t, a if side == 0 else 1 - a, .6 + .5 * r.rand()))
    return out


def around(a):  # to -1..1 half turns
    return (a + 1) % 2 - 1


def body(n=560, m=288):
    t = np.concatenate([np.linspace(0, 1, n // 7) ** 1.8 * .05, np.linspace(.05, 1, n - n // 7 + 1)[1:]]); n = len(t)
    # the corners round the body lie closer along the back's ridge
    b = np.linspace(-1, 1, m, endpoint=False); b = b + .012 * np.sin(2 * np.pi * (b - .5) * 1) * 0
    tt, aa = np.meshgrid(t, b, indexing='ij'); ang = aa * np.pi
    c, s = np.cos(ang), np.sin(ang); w, u, l, mid = (f(tt) for f in (WIDE, UP, LOW, MID))
    head = np.clip(1 - tt / .27, 0, 1)
    # the upper jaw is flat and narrow, the lower one a wide scoop that holds it
    e = np.where(s > 0, 2.0 + .5 * head, 2.0 + .35 * head); r = (np.abs(c) ** e + np.abs(s) ** e) ** (-1 / e)
    side = np.where(c >= 0, aa, np.where(aa >= 0, 1 - aa, -1 - aa))                                    # as on the right side
    over = side - MOUTH(np.clip(tt, 0, .25)); jaw = np.clip(head * 2.2, 0, 1)
    narrow = 1 - .17 * jaw * (1 / (1 + np.exp(-over / .012))) * np.clip((.42 - over) / .25, 0, 1)
    z = c * r * w * narrow; y = mid + s * r * np.where(s > 0, u, l)
    x = -tt.copy()
    # throat: a fuller chin and the pleats, wide soft folds with a sharp groove between them
    chin = np.exp(-((tt - .055) / .05) ** 2) * np.clip(-s, 0, 1) ** 2 * .008; y -= chin
    nx = np.zeros_like(x); ny = s * w; nz = c * np.where(s > 0, u, l); q = np.sqrt(ny ** 2 + nz ** 2) + 1e-9; ny, nz = ny / q, nz / q
    under = 1 / (1 + np.exp(-(-.115 - .10 * np.clip((.26 - tt) / .26, 0, 1) * 0 - side) / .012)); under *= np.where(tt < .25, 1 / (1 + np.exp(-(-.045 - over) / .012)), 1)
    along = np.clip(tt / .02, 0, 1) * np.clip((.585 - .05 * np.abs(s + 1) * 6 - tt) / .10, 0, 1)
    phase = side * 58; fold = np.abs(np.sin(phase * np.pi / 2)); groove = (fold ** .55 - .72)
    d = groove * .0042 * under * along * np.clip(.35 + 1.3 * np.sin(np.clip(tt / .5, 0, 1) * np.pi), .3, 1)
    # the lips: a crease along the mouth
    d -= .0045 * np.exp(-(over / .010) ** 2) * np.clip((.245 - tt) / .02, 0, 1) * np.clip(tt / .004, 0, 1)
    # brow and eye
    es = np.hypot((tt - EYE[0]) / .012, (side - EYE[1]) / .030); d += .0062 * np.exp(-(es / 1.5) ** 2) - .0040 * np.exp(-(np.abs(es - 1) / .28) ** 2) * (es < 1.8)
    # blow holes
    d += .0055 * np.exp(-((tt - .205) / .020) ** 2 - ((np.abs(aa - .5)) / .055) ** 2) - .006 * np.exp(-((tt - .216) / .011) ** 2 - ((np.abs(aa - .5) - .020) / .010) ** 2)
    knob = np.zeros_like(x)
    for bt, ba, size in bumps():
        k = np.exp(-(((tt - bt) / (.0044 * size)) ** 2 + (around(aa - ba) * np.pi * np.maximum(w * .8, .012) / (.0044 * size)) ** 2) ** 1.5); knob = np.maximum(knob, k); d += .0036 * size * k
    # the hump with the small hooked fin, and the knuckles behind it
    off = np.abs(aa - .5) * np.pi * u; ridge = np.exp(-(off / .0125) ** 2); ft = tt - .635
    tall = np.clip(np.where(ft < 0, 1 + ft / .055, 1 - ft / .012), 0, 1); tall = np.where(ft < 0, tall ** 1.7, tall ** .5)
    fin = .0225 * tall * np.exp(-(off / .0066) ** 4) * np.clip((tt - .578) / .01, 0, 1); d += .010 * np.exp(-((tt - .62) / .055) ** 2) * ridge
    knuckle = .0015 * np.maximum(0, np.sin((tt - .69) * 2 * np.pi / .031 + 1.5 * np.sin(tt * 40))) * np.exp(-(off / .006) ** 2) * np.clip((tt - .69) / .02, 0, 1) * np.clip((.93 - tt) / .02, 0, 1); d += knuckle
    y = y + ny * d + fin; z = z + nz * d; x = x - fin * 1.25
    p = np.stack([x, y, z], -1).reshape(-1, 3); a = np.stack([tt, aa], -1).reshape(-1, 2); k = np.stack([np.zeros_like(tt), knob], -1).reshape(-1, 2)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(m), indexing='ij'); j2 = (j + 1) % m
    f = np.stack([i * m + j, i * m + j2, (i + 1) * m + j, i * m + j2, (i + 1) * m + j2, (i + 1) * m + j], -1).reshape(-1, 3)
    return p, a, k, f


def wing(front, back, thick, length, n, m, knobs=None, ragged=None):
    """a fin in its own frame: out along s, the chord toward +x; closed round: returns places (chord, height, out)"""
    s = 1 - (1 - np.linspace(0, 1, n)) ** 1.25; u = np.linspace(0, 2, m, endpoint=False); ss, uu = np.meshgrid(s, u, indexing='ij')
    top = uu < 1; c = np.where(top, uu, 2 - uu); c = .5 - .5 * np.cos(np.pi * c)                      # 0 leading edge .. 1 trailing edge
    lead, trail = front(ss), back(ss); knob = np.zeros_like(ss); push = np.zeros_like(ss)
    if knobs is not None:
        for ks, size in knobs:
            g = np.exp(-((ss - ks) / (.021 * size)) ** 2); knob = np.maximum(knob, g * np.exp(-(c / .10) ** 2)); push = push + .0072 * size * g * np.exp(-(c / .15) ** 2)
    chord = lead - trail; x = lead - c * chord + push + (ragged(ss) * c ** 4 if ragged is not None else 0)
    sect = 2.9690 * np.sqrt(np.clip(c, 0, 1)) - 1.2600 * c - 3.516 * c ** 2 + 2.843 * c ** 3 - 1.036 * c ** 4   # a wing's section, closed behind
    h = sect * .5 * thick(ss) * chord * np.where(top, 1, -.86) * (1 + .5 * knob)
    p = np.stack([x, h, ss * length], -1); a = np.stack([ss, np.where(top, c, -c)], -1); k = np.stack([np.zeros_like(ss), knob], -1)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(m), indexing='ij'); j2 = (j + 1) % m
    f = np.stack([i * m + j, (i + 1) * m + j, i * m + j2, i * m + j2, (i + 1) * m + j, (i + 1) * m + j2], -1).reshape(-1, 3)
    return p.reshape(-1, 3), a.reshape(-1, 2), k.reshape(-1, 2), f


def breast():
    front = P([0, .12, .32, .55, .76, .91, 1], [.036, .039, .036, .021, -.004, -.032, -.0615]); back = P([0, .10, .3, .55, .8, .94, 1], [-.042, -.032, -.030, -.036, -.051, -.0645, -.0630])
    thick = P([0, .06, .2, .6, 1], [.46, .33, .23, .17, .15])
    knobs = [(.10, .8), (.19, 1.25), (.275, .95), (.36, 1.3), (.445, 1.0), (.53, 1.2), (.61, .95), (.69, 1.1), (.765, .85), (.835, .9), (.90, .7), (.955, .6)]
    return wing(front, back, thick, .322, 190, 72, knobs, lambda s: (.0011 * np.sin(s * 37) + .0005 * np.sin(s * 83 + 1)) * np.clip((s - .1) * 4, 0, 1))


def fluke():
    front = P([0, .10, .30, .55, .78, .93, 1], [.052, .043, .024, -.004, -.037, -.066, -.090]); back = P([0, .035, .10, .28, .5, .72, .9, 1], [-.026, -.036, -.047, -.054, -.053, -.058, -.075, -.0915])
    thick = P([0, .08, .3, 1], [.26, .20, .14, .12])
    return wing(front, back, thick, .168, 150, 64, None, lambda s: (.0022 * np.abs(np.sin(s * 47)) + .0016 * np.abs(np.sin(s * 101 + 1.3))) * np.clip(s * 12, 0, 1) * np.clip((1 - s) * 8, 0, 1))


def whale():
    parts = []; p, a, k, f = body(); parts.append((p, a, k, f))
    p, a, k, f = breast()                                                                            # stays in its own frame (chord, thickness, out): the picture sets it on the shoulder
    for kind in (1, 2):
        q = p.copy(); g = f.copy(); kk = k.copy(); kk[:, 0] = kind
        if kind == 2: q[:, 2] *= -1; g = g[:, ::-1]
        parts.append((q, a, kk, g))
    p, a, k, f = fluke()
    for side in (1, -1):
        q = p.copy(); q[:, 0] -= .948; q[:, 1] += .0055 + .010 * a[:, 0] ** 2; q[:, 2] *= side; kk = k.copy(); kk[:, 0] = 3; aa = a.copy(); aa[:, 0] *= side
        parts.append((q, aa, kk, f if side == 1 else f[:, ::-1]))
    P_, A, K, F = [], [], [], []; base = 0
    for p, a, k, f in parts: P_.append(p); A.append(a); K.append(k); F.append(f + base); base += len(p)
    p, a, k, f = (np.concatenate(v) for v in (P_, A, K, F))
    n = np.zeros_like(p); e = np.cross(p[f[:, 1]] - p[f[:, 0]], p[f[:, 2]] - p[f[:, 0]])
    for i in range(3):
        for c in range(3): n[:, c] += np.bincount(f[:, i], e[:, c], len(p))
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    return p, n, a, k, f


def posed(p, n, k, lift=(0., 0.)):
    """as the picture sets the breast fins, for a look: out to the side and back"""
    p, n = p.copy(), n.copy()
    for kind, side in ((1, 1), (2, -1)):
        i = k[:, 0] == kind; up, sweep = lift[kind - 1], .45
        def turn(v):
            x, y, z = v[:, 0], v[:, 1], v[:, 2] * side
            y, z = y * np.cos(up) + z * np.sin(up), z * np.cos(up) - y * np.sin(up); x, z = x * np.cos(sweep) - z * np.sin(sweep), z * np.cos(sweep) + x * np.sin(sweep)
            return np.stack([x, y, z * side], -1)
        a = FIN[1] * np.pi; at = np.array([-FIN[0], MID(FIN[0]) + np.sin(a) * LOW(FIN[0]) * .93, np.cos(a) * WIDE(FIN[0]) * .93 * side]); p[i] = turn(p[i]) + at; n[i] = turn(n[i])
    return p, n


def write(path):
    p, n, a, k, f = whale(); v = np.concatenate([p, n, a, k], 1).astype('<f4')
    with open(path, 'wb') as o: o.write(struct.pack('<8s4I', b'KMSWHAL1', len(v), f.size, 0, 0)); o.write(v.tobytes()); o.write(f.astype('<u4').tobytes())
    print('whale:', len(v), 'corners', len(f), 'triangles', path)


if __name__ == '__main__': write(sys.argv[1])
