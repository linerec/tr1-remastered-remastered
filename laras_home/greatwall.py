"""The Great Wall on the back hill: Lara's copy of the Great Wall of China, to Winston's lasting despair (home.quest).

From the Dragon's Head, a tower on the east cliff over the sea, the wall runs west along the massif's north face, just
behind the cliff over the gateway, to the cliff tower: a keep built against the cliff at the forecourt's west end, its
foot on the lookout terrace (mountain.py: cells x 149..152, z 34..37, parapets of kind gwall round it and along the
forecourt's north edge). From the terrace's north-west corner a second wall runs west along the ridge at the
terrace's height to a tower on the knoll, then turns north and steps down the flank to a tower beside the hill
track's first turn, so the climb starts under it and sees it climb away into the mist. The far ranges with the wall
running on over them are painted into the sky (farrange.py).

HD only (classic mode keeps plain stone boxes on the gwall cells). TR2's Great Wall pictures (2\\TEX, WALL.TRG):
117 ashlar (the body), 113 its cornice band, 130 flagstones (walkway, tops), 132 an arrow slit.
Heights are y down, int16: the merlons on the ridge stay under -32700 (the wall is cut lower where the ground is high).
"""
import math
import os

import numpy as np

import mountain
from mountain import S, FLOOR

GAME = os.environ.get('TR123_GAME') or r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered'   # the game folder (build.ps1 reads TR123_GAME too)
TEXSRC = {k: os.path.join(GAME, '2', 'TEX', f'{i}.DDS') for k, i in
          (('gw_body', 117), ('gw_band', 113), ('gw_walk', 130), ('gw_slit', 132))}
ROOMS = ('MS', 'CWS')

W = 1800.0              # across the wall top, parapets included
H = 2600.0              # walkway above the (smoothed) ground on the centre line
PT = 240.0              # parapet thickness
PH = 560.0              # parapet (crenel bottom) above the walkway
MH = 380.0              # merlons above the parapet
MW, MG = 560.0, 300.0   # merlon width, gap
BAT = 0.06              # batter of the wall's outer faces (outward per unit down)
BAT_T = 0.035           # towers (inward per unit up)
BAND = 150.0            # the cornice band: this far above and below the walkway level on the outer faces
BAND_V = (176, 250)     # its rows in 113
DS = 512.0              # path sample spacing (texture repeats are multiples of it)
YMIN = -32700.0         # int16 heights: nothing higher

RIDGE = [(169.0, 32.8), (167.4, 32.2), (165.4, 31.7), (163.8, 31.5), (162.0, 31.3), (160.0, 31.3), (158.0, 31.4),
         (156.0, 31.5), (154.2, 31.7), (152.4, 31.9), (150.4, 32.1)]
# west from the terrace along the ridge at about its height to the knoll at x 141 (a tower), then north down the
# flank to a tower 4 sectors west of the track's first turn (x 150..152, z 51..53)
SPUR = [(148.0, 37.3), (146.2, 37.5), (144.3, 37.8), (142.4, 38.2), (141.0, 38.7), (141.3, 40.6), (142.0, 42.6),
        (142.9, 44.6), (143.9, 46.6), (145.0, 48.5), (146.0, 50.3)]
SPUR_TOWERS = (((141.0, 38.7), 1250.0), ((142.9, 44.6), 1100.0), ((146.0, 50.3), 1300.0))
CLIFF_TOWER = (148.0, 151.0, 31.0, 34.0)        # base footprint (blocks): its north face on the terrace's back edge
GW_PH = 600.0                                   # the terrace parapets: crenel bottom over FLOOR, merlons on the outer half
GW_RUNS = [((148.5, 34.0), (148.5, 39.0), -1),  # x 148 (outer side west), the corner cell included
           ((149.0, 38.5), (163.0, 38.5), +1)]  # row z 38 (outer side north)


# ---------------------------------------------------------------- textured panels
def panel(T, layer, A, B, C, D, n, Tu=1024.0, Tv=1024.0, u0=0.0, v0=0.0, vrange=(0, 255), urange=(0, 255)):
    """quad A B C D (bottom left, bottom right, top right, top left as seen from outside), cut where the texture
    repeats: u runs along A->B from u0 (units into the texture), v from the top edge down from v0"""
    A, B, C, D = (np.asarray(p, float) for p in (A, B, C, D))
    lu = max(np.linalg.norm(B - A), np.linalg.norm(C - D))
    lv = max(np.linalg.norm(D - A), np.linalg.norm(C - B))
    if lu < 1.0 or lv < 1.0:
        return

    def cuts(o, length, rep):
        c = [0.0]
        k = math.floor(o / rep + 1e-6) + 1
        while k * rep - o < length - 1.0:
            c.append(k * rep - o); k += 1
        return c + [length]

    def at(s, t):                       # s along the edges (0..1), t from the top (0) to the bottom (1)
        top = D + (C - D) * s; bot = A + (B - A) * s
        return top + (bot - top) * t
    us, vs = cuts(u0, lu, Tu), cuts(v0, lv, Tv)
    du, dv = urange[1] - urange[0], vrange[1] - vrange[0]
    for ua, ub in zip(us[:-1], us[1:]):
        k = math.floor((u0 + ua) / Tu + 1e-6)
        ta, tb = (u0 + ua - k * Tu) / Tu, (u0 + ub - k * Tu) / Tu
        tu0, tu1 = urange[0] + du * ta, urange[0] + du * min(tb, 1.0)
        for va, vb in zip(vs[:-1], vs[1:]):
            m = math.floor((v0 + va) / Tv + 1e-6)
            sa, sb = (v0 + va - m * Tv) / Tv, (v0 + vb - m * Tv) / Tv
            tv0, tv1 = vrange[0] + dv * sa, vrange[0] + dv * min(sb, 1.0)
            P = [at(ua / lu, vb / lv), at(ub / lu, vb / lv), at(ub / lu, va / lv), at(ua / lu, va / lv)]
            T.quad(P, n, layer, [(tu0, tv1), (tu1, tv1), (tu1, tv0), (tu0, tv0)])


def _unit(v):
    v = np.asarray(v, float)
    return v / (np.linalg.norm(v) + 1e-12)


def box(T, Lt, Ls, P0, P1, y_bot, y_top, a, m, tops=True):
    """an upright box on the segment P0..P1 (x, z) across m from -m to +m (m: half-depth vector), sides in Ls,
    top in Lt ((layer, Tu)); a: unit vector along"""
    P0, P1 = np.asarray(P0, float), np.asarray(P1, float)
    c = [P0 - m, P1 - m, P1 + m, P0 + m]
    p3 = lambda q, y: (q[0], y, q[1])
    ln = np.linalg.norm(P1 - P0); dp = 2 * np.linalg.norm(m)
    mu = _unit(m)
    for (q0, q1), nn, L in (((c[0], c[1]), -mu, ln), ((c[2], c[3]), mu, ln), ((c[1], c[2]), a, dp),
                            ((c[3], c[0]), -a, dp)):
        panel(T, Ls[0], p3(q0, y_bot), p3(q1, y_bot), p3(q1, y_top), p3(q0, y_top), (nn[0], 0.0, nn[1]), Ls[1], Ls[1])
    if tops:
        panel(T, Lt[0], p3(c[0], y_top), p3(c[1], y_top), p3(c[2], y_top), p3(c[3], y_top), (0.0, -1.0, 0.0),
              Lt[1], Lt[1])


# ---------------------------------------------------------------- paths
def resample(pts, ds=DS):
    """Catmull-Rom through pts (blocks) -> s (units along), C (n, 2) units, tangents (n, 2)"""
    P = np.array(pts, float) * S
    ext = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]])
    dense = []
    for i in range(1, len(ext) - 2):
        p0, p1, p2, p3 = ext[i - 1:i + 3]
        for t in np.linspace(0, 1, 48, endpoint=False):
            dense.append(0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t +
                                (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
    dense.append(P[-1])
    dense = np.array(dense)
    cum = np.concatenate([[0.0], np.cumsum(np.hypot(*np.diff(dense, axis=0).T))])
    s = np.arange(0.0, cum[-1], ds)
    if cum[-1] - s[-1] > 64:
        s = np.append(s, cum[-1])
    else:
        s[-1] = cum[-1]
    C = np.stack([np.interp(s, cum, dense[:, 0]), np.interp(s, cum, dense[:, 1])], 1)
    tg = np.gradient(C, axis=0)
    tg /= np.linalg.norm(tg, axis=1, keepdims=True)
    return s, C, tg


def smooth(v, k):
    if k <= 1:
        return v.copy()
    pad = np.concatenate([np.full(k, v[0]), v, np.full(k, v[-1])])
    ker = np.ones(2 * k + 1) / (2 * k + 1)
    return np.convolve(pad, ker, mode='same')[k:-k]


def profile(F, C, tg, floor_cap=None):
    """walkway (top) and foundation (base) heights along a path"""
    m = np.stack([-tg[:, 1], tg[:, 0]], 1)
    g = F.Y(C[:, 0], C[:, 1])
    across = [F.Y(C[:, 0] + m[:, 0] * o, C[:, 1] + m[:, 1] * o) for o in (-W / 2 - 300, -W / 4, W / 4, W / 2 + 300)]
    hi = np.minimum.reduce([g] + across)              # the highest ground across (y down)
    lo = np.maximum.reduce([g] + across)              # the lowest
    top = smooth(g, 5) - H
    top = np.minimum(top, hi - 700)                   # never buried on a side slope
    if floor_cap is not None:
        top = np.maximum(top, floor_cap)              # not above the terrace it leaves
    top = smooth(top, 2)
    top = np.maximum(top, YMIN + PH + MH)             # int16: the merlons stay in range
    base = np.maximum(smooth(lo, 1), lo) + 420
    return top, base, m


# ---------------------------------------------------------------- the wall
def wall(T, L, s, C, tg, top, base, snowy, caps=(True, True)):
    m = np.stack([-tg[:, 1], tg[:, 0]], 1)
    body, band = L['gw_body'], L['gw_band']

    def tops(x, z, y):
        return L['snow'] if snowy(x, z, y) else L['gw_walk']

    p3 = lambda q, y: (float(q[0]), float(y), float(q[1]))
    for i in range(len(s) - 1):
        j = i + 1
        for sg in (-1.0, 1.0):
            o = W / 2
            n_out = _unit((sg * (m[i, 0] + m[j, 0]) / 2, -BAT, sg * (m[i, 1] + m[j, 1]) / 2))
            n_in = (-n_out[0], 0.0, -n_out[2])
            edge = lambda k, off, dy: C[k] + sg * m[k] * (off + BAT * max(dy, 0.0))
            # outer face: band, body (the side that runs right to left seen from outside is mirrored by T.tri)
            ends = (i, j) if sg > 0 else (j, i)
            a, b = ends
            u0 = s[min(i, j)] if sg > 0 else -s[j]
            panel(T, band[0], p3(edge(a, o, BAND), top[a] + BAND), p3(edge(b, o, BAND), top[b] + BAND),
                  p3(edge(b, o, 0), top[b] - BAND), p3(edge(a, o, 0), top[a] - BAND), n_out, 1024.0, 2 * BAND,
                  u0=u0 % 1024.0, vrange=BAND_V)
            panel(T, body[0], p3(edge(a, o, base[a] - top[a]), base[a]), p3(edge(b, o, base[b] - top[b]), base[b]),
                  p3(edge(b, o, BAND), top[b] + BAND), p3(edge(a, o, BAND), top[a] + BAND), n_out, 1024.0, 1024.0,
                  u0=u0 % 1024.0, v0=BAND + 300)
            # parapet: outer face up from the band, inner face, top
            panel(T, body[0], p3(edge(a, o, 0), top[a] - BAND), p3(edge(b, o, 0), top[b] - BAND),
                  p3(edge(b, o, 0), top[b] - PH), p3(edge(a, o, 0), top[a] - PH), n_out, 1024.0, 1024.0,
                  u0=u0 % 1024.0, v0=1024.0 - (PH - BAND))
            ii = o - PT
            panel(T, body[0], p3(edge(b, ii, 0), top[b]), p3(edge(a, ii, 0), top[a]),
                  p3(edge(a, ii, 0), top[a] - PH), p3(edge(b, ii, 0), top[b] - PH), n_in, 1024.0, 1024.0,
                  u0=(-u0) % 1024.0, v0=1024.0 - PH)
            mid = (C[i] + C[j]) / 2 + sg * (m[i] + m[j]) / 2 * (o - PT / 2)
            Lt = tops(mid[0], mid[1], (top[i] + top[j]) / 2 - PH)
            panel(T, Lt[0], p3(edge(a, ii, 0), top[a] - PH), p3(edge(b, ii, 0), top[b] - PH),
                  p3(edge(b, o, 0), top[b] - PH), p3(edge(a, o, 0), top[a] - PH), (0.0, -1.0, 0.0), Lt[1], Lt[1],
                  u0=u0 % Lt[1])
        # walkway, in two strips
        for o0, o1 in ((-(W / 2 - PT), 0.0), (0.0, W / 2 - PT)):
            q = lambda k, off: C[k] + m[k] * off
            mid = (C[i] + C[j]) / 2 + (m[i] + m[j]) / 2 * (o0 + o1) / 2
            Lt = tops(mid[0], mid[1], (top[i] + top[j]) / 2)
            panel(T, Lt[0], p3(q(i, o0), top[i]), p3(q(j, o0), top[j]), p3(q(j, o1), top[j]), p3(q(i, o1), top[i]),
                  (0.0, -1.0, 0.0), Lt[1], Lt[1], u0=s[i] % Lt[1], v0=(o0 + W) % Lt[1])
    # merlons along both parapets
    for sg in (-1.0, 1.0):
        k = 0
        while True:
            sa = MG / 2 + k * (MW + MG); sb = sa + MW; k += 1
            if sb > s[-1] - 40:
                break
            ip = lambda v: np.array([np.interp(v, s, C[:, 0]), np.interp(v, s, C[:, 1])])
            im = lambda v: _unit([np.interp(v, s, m[:, 0]), np.interp(v, s, m[:, 1])])
            mc = _unit(im(sa) + im(sb))
            c0 = ip(sa) + sg * mc * (W / 2 - PT / 2); c1 = ip(sb) + sg * mc * (W / 2 - PT / 2)
            yb = max(np.interp(sa, s, top), np.interp(sb, s, top)) - PH + 20     # from the lower end (stepped)
            yt = (np.interp(sa, s, top) + np.interp(sb, s, top)) / 2 - PH - MH
            mid = (c0 + c1) / 2
            Lt = tops(mid[0], mid[1], yt)
            box(T, Lt, body, c0, c1, yb, yt, _unit(c1 - c0), mc * PT / 2)
    # end caps
    for k, cap in ((0, caps[0]), (len(s) - 1, caps[1])):
        if not cap:
            continue
        nn = -tg[k] if k == 0 else tg[k]
        n3 = (nn[0], 0.0, nn[1])
        e = lambda sg, off, dy: C[k] + sg * m[k] * (off + BAT * max(dy, 0.0))
        d = base[k] - top[k]
        panel(T, body[0], p3(e(-1, W / 2, d), base[k]), p3(e(1, W / 2, d), base[k]), p3(e(1, W / 2, 0), top[k]),
              p3(e(-1, W / 2, 0), top[k]), n3, 1024.0, 1024.0)
        for sg in (-1.0, 1.0):
            panel(T, body[0], p3(e(sg, W / 2 - PT, 0), top[k]), p3(e(sg, W / 2, 0), top[k]),
                  p3(e(sg, W / 2, 0), top[k] - PH), p3(e(sg, W / 2 - PT, 0), top[k] - PH), n3, 1024.0, 1024.0)


# ---------------------------------------------------------------- towers
def tower(T, L, F, c, a, hw, hd, y_roof, snowy, base=None, slits=True):
    """a battered tower: base footprint centred at c (x, z units), half sizes hw along a (unit), hd across;
    a band under the roof, a crenellated roof parapet, arrow slits on each face where the ground allows"""
    c, a = np.asarray(c, float), _unit(a)
    m = np.array([-a[1], a[0]])
    corners = [c - a * hw - m * hd, c + a * hw - m * hd, c + a * hw + m * hd, c - a * hw + m * hd]
    if base is None:
        g = [F.Y(q[0], q[1]) for q in corners] + [F.Y(c[0], c[1])]
        base = max(float(v) for v in g) + 420
    hgt = base - y_roof
    inset = BAT_T * hgt                         # the roof's outline is this much inside the base's
    sh = lambda q, k: q - (q - c) / np.linalg.norm(q - c) * k * math.sqrt(2)
    top_c = [sh(q, inset) for q in corners]
    p3 = lambda q, y: (float(q[0]), float(y), float(q[1]))
    body, band, slit = L['gw_body'], L['gw_band'], L['gw_slit']
    for f in range(4):
        b0, b1 = corners[f], corners[(f + 1) % 4]          # counter-clockwise from outside: mirrored by T.tri
        t0, t1 = top_c[f], top_c[(f + 1) % 4]
        out = _unit(((b0 + b1) / 2 - c))
        n = _unit((out[0], -BAT_T, out[1]))
        bandb = lambda q0, q1, k: q0 + (q1 - q0) * k
        kb = 300.0 / hgt                                    # the band: the top 300 units of the face
        q0, q1 = bandb(t0, b0, kb), bandb(t1, b1, kb)
        panel(T, band[0], p3(q1, y_roof + 300), p3(q0, y_roof + 300), p3(t0, y_roof), p3(t1, y_roof), n, 1024.0,
              300.0, vrange=BAND_V)
        panel(T, body[0], p3(b1, base), p3(b0, base), p3(q0, y_roof + 300), p3(q1, y_roof + 300), n, 1024.0,
              1024.0, v0=300.0)
        # roof parapet, outer and inner faces
        panel(T, body[0], p3(t1, y_roof), p3(t0, y_roof), p3(t0, y_roof - PH), p3(t1, y_roof - PH), n, 1024.0,
              1024.0, v0=1024.0 - PH)
        i0 = t0 + (c - t0) / np.linalg.norm(c - t0) * PT * math.sqrt(2)
        i1 = t1 + (c - t1) / np.linalg.norm(c - t1) * PT * math.sqrt(2)
        panel(T, body[0], p3(i0, y_roof), p3(i1, y_roof), p3(i1, y_roof - PH), p3(i0, y_roof - PH),
              (-out[0], 0.0, -out[1]), 1024.0, 1024.0, v0=1024.0 - PH)
        Lt = L['snow'] if snowy(c[0], c[1], y_roof) else L['gw_walk']
        panel(T, Lt[0], p3(i0, y_roof - PH), p3(i1, y_roof - PH), p3(t1, y_roof - PH), p3(t0, y_roof - PH),
              (0.0, -1.0, 0.0), Lt[1], Lt[1])
        # merlons
        ln = np.linalg.norm(t1 - t0); dirv = _unit(t1 - t0)
        nm = max(2, int(round((ln - MG) / (MW + MG))))
        step = (ln - MG) / nm
        for k in range(nm):
            pa = t0 + dirv * (MG + k * step); pb = pa + dirv * (step - MG)
            mo = -_unit(out) * PT / 2
            box(T, Lt, body, pa + mo, pb + mo, y_roof - PH + 20, y_roof - PH - MH, dirv, _unit(out) * PT / 2)
        # arrow slits: 520 x 980, a few units proud of the face, where the face stands clear of the ground
        if slits:
            gy = float(F.Y(*((b0 + b1) / 2 + out * 200)))
            fw = np.linalg.norm(b1 - b0)
            yl = y_roof + 1100.0
            while yl + 980 < min(gy, base) - 350:
                kk = (yl + 490 - y_roof) / hgt          # how far down the face (for the batter)
                for frac in ((0.5,) if fw < 2800 else (0.3, 0.7)):
                    qc = (t0 + (t1 - t0) * frac) * (1 - kk) + (b0 + (b1 - b0) * frac) * kk + out * 6
                    qa, qb = qc + dirv * 260, qc - dirv * 260
                    panel(T, slit[0], p3(qa, yl + 980), p3(qb, yl + 980), p3(qb, yl), p3(qa, yl), n, 520.0, 980.0,
                          urange=(40, 215))
                yl += 2600.0
    # the roof
    Lt = L['snow'] if snowy(c[0], c[1], y_roof) else L['gw_walk']
    panel(T, Lt[0], p3(top_c[0], y_roof), p3(top_c[1], y_roof), p3(top_c[2], y_roof), p3(top_c[3], y_roof),
          (0.0, -1.0, 0.0), Lt[1], Lt[1])
    return base


# ---------------------------------------------------------------- the terrace parapets
def terrace(T, L, F, snowy):
    body = L['gw_body']
    y0 = FLOOR * 256.0
    yp = y0 - GW_PH
    p3 = lambda x, y, z: (float(x), float(y), float(z))
    for (xa, za), (xb, zb), side in GW_RUNS:
        a = _unit((xb - xa, zb - za))
        out = np.array([-1.0, 0.0]) if abs(a[1]) > 0.5 else np.array([0.0, 1.0])     # west / north
        A = np.array([xa, za]) * S; B = np.array([xb, zb]) * S
        inner_e = lambda P: P - out * S / 2
        outer_e = lambda P: P + out * S / 2
        ln = np.linalg.norm(B - A)
        # the outer face, down to the ground, in 512 steps (the ground under it varies)
        n_steps = int(math.ceil(ln / 512))
        for k in range(n_steps):
            P0 = A + (B - A) * k / n_steps; P1 = A + (B - A) * (k + 1) / n_steps
            o0, o1 = outer_e(P0), outer_e(P1)
            g0 = float(F.Y(*(o0 + out * 60))) + 300; g1 = float(F.Y(*(o1 + out * 60))) + 300
            g0, g1 = max(g0, y0 + 300), max(g1, y0 + 300)
            panel(T, body[0], p3(o0[0], g0, o0[1]), p3(o1[0], g1, o1[1]), p3(o1[0], yp, o1[1]), p3(o0[0], yp, o0[1]),
                  (out[0], 0.0, out[1]), 1024.0, 1024.0, u0=(k * ln / n_steps) % 1024.0, v0=1024.0 - GW_PH)
        i0, i1 = inner_e(A), inner_e(B)
        panel(T, body[0], p3(i1[0], y0 + 40, i1[1]), p3(i0[0], y0 + 40, i0[1]), p3(i0[0], yp, i0[1]),
              p3(i1[0], yp, i1[1]), (-out[0], 0.0, -out[1]), 1024.0, 1024.0, v0=1024.0 - GW_PH)
        o0, o1 = outer_e(A), outer_e(B)
        panel(T, L['snow'][0], p3(i0[0], yp, i0[1]), p3(i1[0], yp, i1[1]), p3(o1[0], yp, o1[1]), p3(o0[0], yp, o0[1]),
              (0.0, -1.0, 0.0), 2048.0, 2048.0)
        # the end that stands free: the row's east end at the opening of leg C, the west run's north end
        gi = max(float(F.Y(*(i1 + a * 60))) + 300, y0 + 40); go = max(float(F.Y(*(o1 + a * 60))) + 300, y0 + 40)
        panel(T, body[0], p3(i1[0], gi, i1[1]), p3(o1[0], go, o1[1]), p3(o1[0], yp, o1[1]),
              p3(i1[0], yp, i1[1]), (a[0], 0.0, a[1]), 1024.0, 1024.0, v0=1024.0 - GW_PH)
        # merlons on the outer half
        nm = int((ln - MG) // (MW + MG))
        step = (ln - MG) / max(nm, 1)
        for k in range(nm):
            pa = A + a * (MG + k * step); pb = pa + a * (step - MG)
            sh = out * (S / 2 - PT / 2 - 40)
            box(T, L['snow'], body, pa + sh, pb + sh, yp + 20, yp - MH - 40, a, out * (PT / 2 + 40))


# ---------------------------------------------------------------- the whole
def hd(T, L, key, F, fbm):
    snowy = lambda x, z, y: mountain.snowy(x, z, y, fbm)
    # the spur: in both rooms that can see it (identical triangles, so drawing it twice shows nothing)
    s, C, tg = resample(SPUR)
    top, base, _m = profile(F, C, tg, floor_cap=FLOOR * 256.0)
    wall(T, L, s, C, tg, top, base, snowy, caps=(True, False))
    for (bx, bz), hw in SPUR_TOWERS:
        k = int(np.argmin(np.hypot(C[:, 0] - bx * S, C[:, 1] - bz * S)))
        tower(T, L, F, C[k], tg[k], hw, hw, top[k] - 1500, snowy)
    if key != 'MS':
        return
    s, C, tg = resample(RIDGE)
    top, base, _m = profile(F, C, tg)
    wall(T, L, s, C, tg, top, base, snowy, caps=(False, False))
    for (bx, bz), hw in (((169.0, 32.8), 1400.0), ((163.8, 31.5), 1200.0)):
        k = int(np.argmin(np.hypot(C[:, 0] - bx * S, C[:, 1] - bz * S)))
        tower(T, L, F, C[k], tg[k], hw, hw, max(top[k] - 1500, YMIN + PH + MH), snowy)
    # the cliff tower: its roof over the ridge wall's west end, its foot on the terrace
    x0, x1, z0, z1 = CLIFF_TOWER
    cc = np.array([(x0 + x1) / 2, (z0 + z1) / 2 + 8 / S]) * S
    y_roof = max(float(top[-1]) - 1500, YMIN + PH + MH)
    tower(T, L, F, cc, (1.0, 0.0), (x1 - x0) / 2 * S, (z1 - z0) / 2 * S, y_roof, snowy,
          base=FLOOR * 256.0 + 420)
    terrace(T, L, F, snowy)
