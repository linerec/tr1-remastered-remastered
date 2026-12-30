"""Light for rooms: every wall, floor and table top gets a picture of the light that falls on it, once from the lamps and
once from the sky through the windows, with three bounces; the air of the room a grid of the same for whoever and whatever
moves through it; and a small round picture for what is polished.

bake(room) takes the pieces of a RoomKit and gives arrays; room_pack.py writes them.
"""
import math

import numpy as np
from numba import njit, prange

from mesh import MATS

# What the pictures of materials.py are on the whole (linear, before the tint). The rest is TABLE's own colour.
ALBEDO = dict(brick_red=(.23, .10, .07), brick_dark=(.10, .07, .055), brick_stock=(.33, .26, .17), brick_blue=(.05, .05, .06), limestone=(.45, .41, .34), rustic=(.25, .21, .16),
              sandstone=(.40, .33, .23), stucco=(.62, .60, .56), concrete=(.31, .30, .28), panel=(.35, .34, .32), granite=(.26, .25, .25), faience=(.62, .61, .57), corrugated=(.35, .36, .37),
              rust=(.17, .07, .03), planks=(.20, .13, .08), beam=(.20, .13, .08), metro=(.62, .62, .60), metal=(.4, .4, .4), boards=(.30, .24, .17), teak=(.26, .17, .10), oak=(.22, .14, .08),
              carpet=(.12, .05, .05), lino=(.20, .18, .15), setts=(.16, .15, .14), slate=(.10, .11, .12), tiles=(.24, .11, .07), paving=(.28, .27, .25), yorkstone=(.33, .30, .25), alu=(.7, .7, .7),
              asphalt=(.06, .06, .06), asphalt_old=(.08, .08, .08), gravel=(.25, .23, .2), felt=(.05, .05, .05), copper=(.2, .3, .25), fabric=(.5, .5, .5), hedge=(.03, .06, .02))


def linear(tint):
    c = np.array([tint & 255, tint >> 8 & 255, tint >> 16 & 255])/255.
    return c*(c*(c*.305306011+.682171111)+.012522878)


def albedo(tag, pictures):
    from materials import TABLE
    t = linear(tag['tint'])
    if tag['pic']:
        return np.asarray(pictures(tag['pic']))*t
    pic, _, _, metal, own, _ = TABLE[MATS[tag['mat']]]
    a = np.array(ALBEDO.get(pic, (.5, .5, .5)) if pic else (1., 1., 1.))*own*t
    return np.minimum(a, .85)*(1-.5*metal)


# ---------------------------------------------------------------------------------------------------- boxes round triangles
@njit(cache=True)
def _build(lo, hi):
    n = len(lo)
    order = np.arange(n)
    box = np.empty((2*n+2, 6), np.float32)
    link = np.zeros((2*n+2, 2), np.int32)
    mid = (lo+hi)*.5
    sa, sb, sn = np.empty(128, np.int64), np.empty(128, np.int64), np.empty(128, np.int64)
    used, top = 1, 1
    sa[0], sb[0], sn[0] = 0, n, 0
    tmp = np.empty(n, np.int64)
    B = 16
    while top:
        top -= 1
        a, b, me = sa[top], sb[top], sn[top]
        for k in range(3):
            l, h, cl, ch = 1e30, -1e30, 1e30, -1e30
            for i in range(a, b):
                j = order[i]
                l, h = min(l, lo[j, k]), max(h, hi[j, k])
            box[me, k], box[me, 3+k] = l, h
        if b-a <= 3:
            link[me, 0], link[me, 1] = -a-1, b-a
            continue
        best, axis, cut, c0, c1 = 1e30, -1, 0, 0., 0.
        for k in range(3):
            cl, ch = 1e30, -1e30
            for i in range(a, b):
                j = order[i]
                cl, ch = min(cl, mid[j, k]), max(ch, mid[j, k])
            if ch-cl < 1e-7:
                continue
            num = np.zeros(B, np.int64)
            bl, bh = np.full((B, 3), 1e30), np.full((B, 3), -1e30)
            for i in range(a, b):
                j = order[i]
                q = min(B-1, int((mid[j, k]-cl)/(ch-cl)*B))
                num[q] += 1
                for m in range(3):
                    bl[q, m], bh[q, m] = min(bl[q, m], lo[j, m]), max(bh[q, m], hi[j, m])
            ra = np.empty(B)
            l, h, c = np.full(3, 1e30), np.full(3, -1e30), 0
            for q in range(B-1, 0, -1):
                c += num[q]
                for m in range(3):
                    l[m], h[m] = min(l[m], bl[q, m]), max(h[m], bh[q, m])
                e = np.maximum(h-l, 0.)
                ra[q] = c*(e[0]*e[1]+e[1]*e[2]+e[2]*e[0])
            l, h, c = np.full(3, 1e30), np.full(3, -1e30), 0
            for q in range(B-1):
                c += num[q]
                for m in range(3):
                    l[m], h[m] = min(l[m], bl[q, m]), max(h[m], bh[q, m])
                if c == 0 or c == b-a:
                    continue
                e = np.maximum(h-l, 0.)
                cost = c*(e[0]*e[1]+e[1]*e[2]+e[2]*e[0])+ra[q+1]
                if cost < best:
                    best, axis, cut, c0, c1 = cost, k, q, cl, ch
        m = (a+b)//2
        if axis >= 0:
            i, j = a, 0
            for q in range(a, b):
                t = order[q]
                if min(B-1, int((mid[t, axis]-c0)/(c1-c0)*B)) <= cut:
                    order[i] = t
                    i += 1
                else:
                    tmp[j] = t
                    j += 1
            for q in range(j):
                order[i+q] = tmp[q]
            if a < i < b:
                m = i
        link[me, 0], link[me, 1] = used, used+1
        sa[top], sb[top], sn[top] = a, m, used
        sa[top+1], sb[top+1], sn[top+1] = m, b, used+1
        used += 2
        top += 2
    return order, box[:used].copy(), link[:used].copy()


@njit(fastmath=True, inline='always')
def _hit(ox, oy, oz, dx, dy, dz, far, p0, e1, e2, box, link, any_):
    """(distance, triangle, u, v); -1 nothing. any_: the first one found will do."""
    ix = 1./dx if abs(dx) > 1e-9 else (1e9 if dx >= 0 else -1e9)
    iy = 1./dy if abs(dy) > 1e-9 else (1e9 if dy >= 0 else -1e9)
    iz = 1./dz if abs(dz) > 1e-9 else (1e9 if dz >= 0 else -1e9)
    stack = np.empty(64, np.int32)
    stack[0] = 0
    top, best, who, bu, bv = 1, far, -1, 0., 0.
    while top:
        top -= 1
        q = stack[top]
        a, b = (box[q, 0]-ox)*ix, (box[q, 3]-ox)*ix
        lo, hi = min(a, b), max(a, b)
        a, b = (box[q, 1]-oy)*iy, (box[q, 4]-oy)*iy
        lo, hi = max(lo, min(a, b)), min(hi, max(a, b))
        a, b = (box[q, 2]-oz)*iz, (box[q, 5]-oz)*iz
        lo, hi = max(lo, min(a, b)), min(hi, max(a, b))
        if hi < max(lo, 0.) or lo > best:
            continue
        l, c = link[q, 0], link[q, 1]
        if l >= 0:
            stack[top], stack[top+1] = c, l
            top += 2
            continue
        for j in range(-l-1, -l-1+c):
            hx, hy, hz = dy*e2[j, 2]-dz*e2[j, 1], dz*e2[j, 0]-dx*e2[j, 2], dx*e2[j, 1]-dy*e2[j, 0]
            det = e1[j, 0]*hx+e1[j, 1]*hy+e1[j, 2]*hz
            if abs(det) < 1e-12:
                continue
            f = 1./det
            rx, ry, rz = ox-p0[j, 0], oy-p0[j, 1], oz-p0[j, 2]
            u = f*(rx*hx+ry*hy+rz*hz)
            if u < 0. or u > 1.:
                continue
            gx, gy, gz = ry*e1[j, 2]-rz*e1[j, 1], rz*e1[j, 0]-rx*e1[j, 2], rx*e1[j, 1]-ry*e1[j, 0]
            v = f*(dx*gx+dy*gy+dz*gz)
            if v < 0. or u+v > 1.:
                continue
            t = f*(e2[j, 0]*gx+e2[j, 1]*gy+e2[j, 2]*gz)
            if 1e-4 < t < best:
                best, who, bu, bv = t, j, u, v
                if any_:
                    return best, who, bu, bv
    return best, who, bu, bv


@njit(inline='always')
def _frame(n0, n1, n2):
    s = 1. if n2 >= 0 else -1.
    a = -1./(s+n2)
    b = n0*n1*a
    return 1.+s*n0*n0*a, s*b, -s*n0, b, s+n1*n1*a, -n1


@njit(inline='always')
def _sky(d0, d1, d2, high):
    """What a window shows by day, the open sky being 1: houses over the way, wet stone below. high: over the roofs."""
    if high:
        return 1. if d1 > .02 else .55 if d1 > -.02 else .16
    if d1 > .42:
        return 1.
    if d1 > .34:
        return .22+(d1-.34)/.08*.78
    if d1 > -.02:
        return .22
    return .17


@njit(parallel=True, fastmath=True, cache=True)
def _direct(P, N, lamps, rays, p0, e1, e2, box, link):
    """Lamps seen from points. lamps: place 3, colour 3, radius, aim 3, lo, hi."""
    out = np.zeros((len(P), 3), np.float32)
    for i in prange(len(P)):
        n0, n1, n2 = N[i]
        still = abs(n0)+abs(n1)+abs(n2) < .5
        s0, s1, s2 = 0., 0., 0.
        seed = (i*2654435761) & 0xFFFFFFFF
        for l in range(len(lamps)):
            L = lamps[l]
            cx, cy, cz = L[0]-P[i, 0], L[1]-P[i, 1], L[2]-P[i, 2]
            d2 = cx*cx+cy*cy+cz*cz
            if (L[3]+L[4]+L[5])/max(d2, 1e-3) < 2e-4:
                continue
            got = 0.
            for k in range(rays):
                seed = (seed*1664525+1013904223) & 0xFFFFFFFF
                z = 2.*((k+.5)/rays)-1.
                a = k*2.399963+(seed >> 8)*3.745e-7
                r = math.sqrt(max(0., 1.-z*z))*L[6]
                x, y, w = cx+r*math.cos(a), cy+r*math.sin(a), cz+z*L[6]
                e2_ = x*x+y*y+w*w
                e = math.sqrt(e2_)
                x, y, w = x/e, y/e, w/e
                c = 1. if still else n0*x+n1*y+n2*w
                if c <= 0.:
                    continue
                f = 1.
                if L[10] > -1.:
                    g = -(x*L[7]+y*L[8]+w*L[9])
                    f = min(1., max(0., (g-L[10])/max(L[11]-L[10], 1e-3)))
                    f = f*f*(3.-2.*f)
                    if f <= 0.:
                        continue
                t, who, _, _ = _hit(P[i, 0], P[i, 1], P[i, 2], x, y, w, e-L[6]*1.05, p0, e1, e2, box, link, True)
                if who < 0:
                    got += c*f/max(e2_, .02)
            got /= rays
            s0 += got*L[3]
            s1 += got*L[4]
            s2 += got*L[5]
        out[i, 0], out[i, 1], out[i, 2] = s0, s1, s2
    return out


@njit(parallel=True, fastmath=True, cache=True)
def _gather(P, N, rays, turn, p0, e1, e2, nt, box, link, rho, glow, luv, inst, pic, flat, sky):
    """What comes back from everything else: (light 3, share of backs that were seen). sky: windows let the day in."""
    out = np.zeros((len(P), 4), np.float32)
    H, W = pic.shape[0], pic.shape[1]
    for i in prange(len(P)):
        n0, n1, n2 = N[i]
        t0, t1, t2, b0, b1, b2 = _frame(n0, n1, n2)
        a0 = (((i*2654435761) >> 7) & 0xFFFF)/65536.*6.2831853+turn
        u0 = (((i*2246822519) >> 9) & 0xFFFF)/65536.
        s0, s1, s2, back = 0., 0., 0., 0.
        for k in range(rays):
            u = (k+u0)/rays
            r, a = math.sqrt(u), k*2.399963+a0
            x, y, z = r*math.cos(a), r*math.sin(a), math.sqrt(1.-u)
            d0, d1, d2 = t0*x+b0*y+n0*z, t1*x+b1*y+n1*z, t2*x+b2*y+n2*z
            t, j, bu, bv = _hit(P[i, 0], P[i, 1], P[i, 2], d0, d1, d2, 60., p0, e1, e2, box, link, False)
            if j < 0:
                if sky:
                    v = _sky(d0, d1, d2, sky == 2)
                    s0 += v
                    s1 += v
                    s2 += v
                continue
            if d0*nt[j, 0]+d1*nt[j, 1]+d2*nt[j, 2] > 0. and inst[j] < 0:
                if t < .5:
                    back += 1.
                continue
            if inst[j] >= 0:
                q = inst[j]
                e0, f0, g0 = flat[q, 0], flat[q, 1], flat[q, 2]
            else:
                w = 1.-bu-bv
                px = luv[j, 0]*w+luv[j, 2]*bu+luv[j, 4]*bv
                py = luv[j, 1]*w+luv[j, 3]*bu+luv[j, 5]*bv
                ix, iy = min(W-1, max(0, int(px))), min(H-1, max(0, int(py)))
                e0, f0, g0 = pic[iy, ix, 0], pic[iy, ix, 1], pic[iy, ix, 2]
            s0 += rho[j, 0]*e0+glow[j, 0]
            s1 += rho[j, 1]*f0+glow[j, 1]
            s2 += rho[j, 2]*g0+glow[j, 2]
        out[i, 0], out[i, 1], out[i, 2], out[i, 3] = s0/rays, s1/rays, s2/rays, back/rays
    return out


@njit(parallel=True, fastmath=True, cache=True)
def _look(P, D, p0, e1, e2, nt, box, link, rho, glow, luv, inst, pic, flat, sky):
    """What an eye sees along rays."""
    out = np.zeros((len(P), 3), np.float32)
    H, W = pic.shape[0], pic.shape[1]
    for i in prange(len(P)):
        d0, d1, d2 = D[i]
        t, j, bu, bv = _hit(P[i, 0], P[i, 1], P[i, 2], d0, d1, d2, 60., p0, e1, e2, box, link, False)
        if j < 0:
            if sky:
                out[i, :] = _sky(d0, d1, d2, sky == 2)
            continue
        if inst[j] >= 0:
            q = inst[j]
            e0, f0, g0 = flat[q, 0], flat[q, 1], flat[q, 2]
        else:
            w = 1.-bu-bv
            ix = min(W-1, max(0, int(luv[j, 0]*w+luv[j, 2]*bu+luv[j, 4]*bv)))
            iy = min(H-1, max(0, int(luv[j, 1]*w+luv[j, 3]*bu+luv[j, 5]*bv)))
            e0, f0, g0 = pic[iy, ix, 0], pic[iy, ix, 1], pic[iy, ix, 2]
        out[i, 0], out[i, 1], out[i, 2] = rho[j, 0]*e0+glow[j, 0], rho[j, 1]*f0+glow[j, 1], rho[j, 2]*g0+glow[j, 2]
    return out


# ---------------------------------------------------------------------------------------------------- charts
@njit(cache=True)
def _islands(tri, n):
    """Which corners hang together."""
    p = np.arange(n)
    for a in range(len(tri)):
        for k in range(1, 3):
            i, j = tri[a, 0], tri[a, k]
            while p[i] != i:
                p[i] = p[p[i]]
                i = p[i]
            while p[j] != j:
                p[j] = p[p[j]]
                j = p[j]
            if i != j:
                p[max(i, j)] = min(i, j)
    for i in range(n):
        j = i
        while p[j] != j:
            j = p[j]
        p[i] = j
    return p


def charts(p, n, tri, least=.02):
    """The flat pieces large enough for a picture of their own: [(corners, origin, u, v, width, height)]; corners of none."""
    if not len(tri):
        return [], np.arange(0)
    root = _islands(np.ascontiguousarray(tri, np.int64), len(p))
    order = np.argsort(root, kind='stable')
    cuts = np.flatnonzero(np.diff(root[order]))+1
    out, rest = [], []
    for c in np.split(order, cuts):
        m = n[c].sum(0)
        l = np.linalg.norm(m)
        if l < 1e-6 or (n[c]@(m/l)).min() < .999 or len(c) < 3:
            rest.append(c)
            continue
        m = m/l
        q = p[c]
        e = np.roll(q, -1, 0)-q
        el = np.linalg.norm(e, axis=1)
        u = e[el.argmax()]/max(el.max(), 1e-9)
        u = u-m*(u@m)
        u /= max(np.linalg.norm(u), 1e-9)
        v = np.cross(m, u)
        a, b = q@u, q@v
        w, h = np.ptp(a), np.ptp(b)
        if w*h < least or min(w, h) < .02:
            rest.append(c)
            continue
        if h > w:
            u, v, a, b, w, h = v, -u, b, -a, h, w
        out.append((c, a.min(), b.min(), u, v, w, h, m))
    return out, np.concatenate(rest) if rest else np.arange(0)


def pack(sizes, side, step=1):
    """Shelves. sizes: whole pixels; gives the corners or None."""
    order = sorted(range(len(sizes)), key=lambda i: (-sizes[i][1], -sizes[i][0]))
    at, x, y, high = [None]*len(sizes), 0, 0, 0
    for i in order:
        w, h = sizes[i]
        if x+w > side:
            x, y, high = 0, y+high, 0
        if w > side or y+h > side:
            return None
        at[i] = (x, y)
        x, high = x+w, max(high, h)
    return at


# ---------------------------------------------------------------------------------------------------- one room
class Bake:
    pass


def bake(pieces, copies, things, lamps, box, pictures, side=512, texel=.045, rays=192, say=print, rounds=3, high=False, closed=False):
    """pieces: RoomKit.pieces() of the groups that count, copies: (name, R, o, tint, seed), things: name -> [(tag, p, n, tri)].
    box: (lo, hi) of the room's air. pictures: average colour of a picture."""
    out = Bake()
    # ---- everything in one heap of triangles
    P, T, NT, rho, glow, inst, part_of = [], [], [], [], [], [], []
    base = 0
    lm = []                                                 # (piece, chart)
    slots = []
    for i, (tag, p, n, ao, uv, tri) in enumerate(pieces):
        got, rest = ([], np.arange(len(p))) if tag['dark'] else charts(p, n, tri)
        for c in got:
            lm.append((i, c))
        slots.append((base, len(p)))
        base += len(p)
    # sizes until they fit
    t = texel
    while True:
        px = [(max(2, int(math.ceil(c[5]/t))+1), max(2, int(math.ceil(c[6]/t))+1)) for _, c in lm]
        at = pack(px, side)
        if at is not None:
            break
        t *= 1.04
    say(f'    {len(lm)} faces with a picture, {t*100:.1f} cm a dot, {sum(w*h for w, h in px)/side/side:.0%} used')
    luv = [np.full((len(p), 2), -1.) for _, p, *_ in pieces]
    pts, nor, dot, chart_of = [], [], [], []
    for k, ((i, (c, a0, b0, u, v, w, h, m)), (x, y), (nx, ny)) in enumerate(zip(lm, at, px)):
        p = pieces[i][1][c]
        s = np.stack([(p@u-a0)/max(w, 1e-9)*(nx-1), (p@v-b0)/max(h, 1e-9)*(ny-1)], 1)
        luv[i][c] = s+(x+.5, y+.5)
        gx, gy = np.meshgrid(np.arange(nx), np.arange(ny))
        gx, gy = gx.ravel(), gy.ravel()
        inset = min(.012, w*.2, h*.2)
        fx, fy = np.clip(gx/(nx-1)*w, inset, w-inset), np.clip(gy/(ny-1)*h, inset, h-inset)
        d = (p@m).mean()
        pts.append((a0+fx)[:, None]*u+(b0+fy)[:, None]*v+m*(d+.004))
        nor.append(np.tile(m, (len(gx), 1)))
        dot.append(np.stack([gx+x, gy+y], 1))
        chart_of.append(np.full(len(gx), k))
    nl = sum(len(q) for q in pts)
    # ---- what throws and stops light
    tint_cache = {}
    n_flat = len(copies)
    loose = {}
    for i, (tag, p, n, ao, uv, tri) in enumerate(pieces):
        if not tag['shade'] or not len(tri) or tag['group'] == 'glass':
            continue
        e = p[tri]
        a = albedo(tag, pictures)
        g = linear(tag['tint'])*(np.mean(ao)*8 if tag['bits'] & 0xC000 else 0.)
        on = luv[i][tri].reshape(len(tri), 6)
        lit = (on >= 0).all(1)
        T.append(e)
        NT.append(np.cross(e[:, 1]-e[:, 0], e[:, 2]-e[:, 0]))
        rho.append(np.tile(a, (len(tri), 1)))
        glow.append(np.tile(g if not tag['bits'] & 0xC000 else np.zeros(3), (len(tri), 1)))
        part_of.append(on)
        k = np.full(len(tri), -1)
        if not lit.all():
            loose[i] = n_flat
            k[~lit] = n_flat
            n_flat += 1
        inst.append(k)
    centre = np.zeros((n_flat, 3))
    for i, k in loose.items():
        centre[k] = pieces[i][1].mean(0)+pieces[i][2].mean(0)*.05
    for q, (name, R, o, tint, seed) in enumerate(copies):
        lo, hi = np.full(3, 1e9), np.full(3, -1e9)
        for tag, p, n, tri in things[name]:
            if not tag['shade'] or not len(tri):
                continue
            w = p@R+o
            lo, hi = np.minimum(lo, w.min(0)), np.maximum(hi, w.max(0))
            e = w[tri]
            k = (name, id(tag), tint)
            if k not in tint_cache:
                tint_cache[k] = albedo(tag, pictures)*(linear(tint) if tag.get('dyed') else 1.)
            T.append(e)
            NT.append(np.cross(e[:, 1]-e[:, 0], e[:, 2]-e[:, 0]))
            rho.append(np.tile(tint_cache[k], (len(tri), 1)))
            glow.append(np.zeros((len(tri), 3)))
            part_of.append(np.zeros((len(tri), 6)))
            inst.append(np.full(len(tri), q))
        centre[q] = (lo+hi)/2 if hi[0] > -1e8 else o
        centre[q][1] = hi[1]+.03 if hi[0] > -1e8 else o[1]
    T, NT = np.concatenate(T), np.concatenate(NT)
    l = np.linalg.norm(NT, axis=1)
    keep = l > 1e-10
    T, NT = T[keep], NT[keep]/l[keep][:, None]
    rho, glow, on, inst = np.concatenate(rho)[keep], np.concatenate(glow)[keep], np.concatenate(part_of)[keep], np.concatenate(inst)[keep]
    order, bx, link = _build(T.min(1).astype(np.float32), T.max(1).astype(np.float32))
    T, NT, rho, glow, on, inst = T[order], NT[order], rho[order], glow[order], on[order], inst[order].astype(np.int64)
    world = (T[:, 0].copy(), T[:, 1]-T[:, 0], T[:, 2]-T[:, 0])
    rho, glow, on = rho.astype(np.float32), glow.astype(np.float32), on.astype(np.float32)
    say(f'    {len(T)} triangles, {nl} dots, {len(copies)} things, {len(lamps)} lamps')
    # ---- points: dots, loose things (six ways), the air
    six = np.concatenate([np.eye(3), -np.eye(3)])
    lo, hi = np.asarray(box[0]), np.asarray(box[1])
    dims = np.maximum(np.ceil((hi-lo)/(.62, .55, .62)).astype(int), 2)+1
    dims = np.minimum(dims, (24, 9, 32))
    grid = np.stack(np.meshgrid(*[np.linspace(a+.06, b-.06, c) for a, b, c in zip(lo, hi, dims)], indexing='ij'), -1).reshape(-1, 3)
    # Nodes inside things borrow from outside.
    fP = np.repeat(centre, 6, 0)
    fN = np.tile(six, (n_flat, 1))
    gP, gN = np.repeat(grid, 6, 0), np.tile(six, (len(grid), 1))
    A, N = np.concatenate(pts+[fP, gP]), np.concatenate(nor+[fN, gN])
    dot, chart_of = np.concatenate(dot), np.concatenate(chart_of)
    nf, ng = len(fP), len(gP)
    L = np.array([(*q.p, *q.c, q.r, *(q.aim or (0, -1, 0)), q.lo, q.hi) for q in lamps], float).reshape(-1, 12)
    # Underground the second exposure has only the unswitched lights.
    permanent = [i for i, q in enumerate(lamps) if not getattr(q, 'group', 0)]
    samples = 3 if closed and side <= 256 else 12
    first = _direct(A, N, L, samples, *world, bx, link).astype(np.float64)
    result = []
    for sky in (False, True):
        now = first.copy() if not sky else np.zeros_like(first)
        if closed and sky:
            if len(permanent) == len(lamps):
                result.append(result[0])
                continue
            now = _direct(A, N, L[permanent], samples, *world, bx, link).astype(np.float64)
            sky = False
        base_ = now.copy()
        soft = None
        for step in range(rounds):
            pic = np.zeros((side, side, 3), np.float32)
            pic[dot[:, 1], dot[:, 0]] = now[:nl]
            flat = now[nl:nl+nf].reshape(-1, 6, 3).mean(1).astype(np.float32) if nf else np.zeros((1, 3), np.float32)
            last = step == rounds-1
            soft = _gather(A, N, rays if last else 48, step*1.7, *world, NT, bx, link, rho, glow, on, inst, pic, flat, 0 if not sky else 2 if high else 1).astype(np.float64)
            now = base_+soft[:, :3]
        result.append((base_, soft))
    bad = np.maximum(result[0][1][:nl, 3], result[1][1][:nl, 3]) > .22
    # The air: a mean and a lean for every node.
    back = np.maximum(result[0][1][nl+nf:, 3], result[1][1][nl+nf:, 3]).reshape(-1, 6).mean(1) > .3
    layers, air, flats = [], [], []
    for base_, soft in result:
        pic = np.zeros((side, side, 3), np.float64)
        mask = np.zeros((side, side), bool)
        s = np.zeros((side, side, 3))
        s[dot[:, 1], dot[:, 0]] = soft[:nl, :3]
        pic[dot[:, 1], dot[:, 0]] = base_[:nl]
        good = ~bad
        mask[dot[good, 1], dot[good, 0]] = True
        who = np.full((side, side), -1)
        who[dot[:, 1], dot[:, 0]] = chart_of
        s = _smooth(s, who, mask, 2)
        pic = _smooth(pic, who, mask, 1)
        both = pic+s
        both = _spread(both, mask, who)
        layers.append(both.astype(np.float32))
        six_ = (base_+soft[:, :3])[nl+nf:].reshape(-1, 6, 3)
        six_[back] = np.nan
        air.append(_probe(six_, dims))
        flats.append((base_+soft[:, :3])[nl:nl+nf].reshape(-1, 6, 3).mean(1))
    out.pics, out.luv, out.air, out.dims, out.lo, out.hi, out.texel = layers, [(q/side) for q in luv], air, dims, lo+.06, hi-.06, t
    # ---- what is polished sees this
    eye = np.array([0., min(1.45, hi[1]*.5), (lo[2]+hi[2])/2])
    out.eye = eye
    size = 64
    D = _cube(size)
    out.cube = []
    for sky in (0, 1):
        flat = flats[sky].astype(np.float32) if nf else np.zeros((1, 3), np.float32)
        got = _look(np.tile(eye, (len(D), 1)), D, *world, NT, bx, link, rho, glow, on, inst, layers[sky], flat, 0 if closed or not sky else 2 if high else 1)
        if not sky or closed:                               # and the lamps themselves
            for q in lamps:
                if (sky and getattr(q, 'group', 0)) or (closed and q.name == 'neck'):
                    continue
                v = np.asarray(q.p)-eye
                far = np.linalg.norm(v)
                if far < 1e-8:                              # in the middle of a bulb every way leads to it
                    got = got+np.asarray(q.c, np.float32)*min(6., .25/max(q.r, .06)**2)
                    continue
                c = D@(v/far)
                wide = max(math.atan2(max(q.r, .06), far), .045)
                k = np.clip((c-math.cos(wide*1.6))/(math.cos(wide*.6)-math.cos(wide*1.6)), 0, 1)
                got = got+(k[:, None]*np.asarray(q.c)*min(6., .25/max(q.r, .06)**2)).astype(np.float32)
        out.cube.append(np.minimum(got*(.37 if closed else 1.), 24.).reshape(6, size, size, 3))
    out.spread = [float(q.mean()) for q in layers]
    return out


def _smooth(a, who, good, times):
    """Neighbours of the same face even each other out."""
    w = np.where(good, 1., 0.)
    for _ in range(times):
        s, c = a*w[..., None]*4, w*4
        for dy, dx, k in ((0, 1, 2), (0, -1, 2), (1, 0, 2), (-1, 0, 2), (1, 1, 1), (1, -1, 1), (-1, 1, 1), (-1, -1, 1)):
            b, v, u = (np.roll(q, (dy, dx), (0, 1)) for q in (a, who, w))
            m = np.where(v == who, u, 0.)*k
            s += b*m[..., None]
            c += m
        a = np.where((c > 0)[..., None], s/np.maximum(c, 1e-9)[..., None], a)
    return a


def _spread(a, good, who):
    """Dots that lie inside something, and the empty ones, take after their neighbours."""
    a, known = np.where(good[..., None], a, 0.), good.copy()
    for step in range(24):
        if known.all():
            break
        s, c = np.zeros_like(a), np.zeros(known.shape)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            b, k, v = np.roll(a, (dy, dx), (0, 1)), np.roll(known, (dy, dx), (0, 1)), np.roll(who, (dy, dx), (0, 1))
            m = k & ((v == who) | (who < 0) | (step > 8))
            s += b*m[..., None]
            c += m
        new = ~known & (c > 0)
        a[new] = s[new]/c[new][:, None]
        known |= new
    return a


def _probe(six, dims):
    """(mean 3, lean 3) of the light at every node, the blind ones filled in."""
    lum = six.mean(2)
    e = six.mean(1)
    g = np.stack([(lum[:, k]-lum[:, 3+k])/np.maximum(lum[:, k]+lum[:, 3+k], 1e-6) for k in range(3)], 1)
    v = np.concatenate([e, g], 1).reshape(*dims, 6)
    for _ in range(12):
        bad = np.isnan(v[..., 0])
        if not bad.any():
            break
        s, c = np.zeros_like(v), np.zeros(v.shape[:3])
        for ax in range(3):
            for d in (1, -1):
                w = np.roll(v, d, ax)
                sl = [slice(None)]*3
                sl[ax] = 0 if d == 1 else -1
                w[tuple(sl)] = np.nan
                ok = ~np.isnan(w[..., 0])
                s[ok] += w[ok]
                c += ok
        fill = bad & (c > 0)
        v[fill] = s[fill]/c[fill][:, None]
    return np.nan_to_num(v).astype(np.float32)


def _cube(n):
    """Directions of the faces +x -x +y -y +z -z as OpenGL lays them."""
    c = (np.arange(n)+.5)/n*2-1
    s, t = np.meshgrid(c, c)
    o = np.ones_like(s)
    f = [(o, -t, -s), (-o, -t, s), (s, o, t), (s, -o, -t), (s, -t, o), (-s, -t, -o)]
    d = np.stack([np.stack(q, -1) for q in f]).reshape(-1, 3)
    return d/np.linalg.norm(d, axis=1, keepdims=True)


# ---------------------------------------------------------------------------------------------------- BC6H, mode 11
@njit(cache=True)
def _half(v):
    """Bits of a small float for the whole range a lightmap has."""
    if v <= 6e-8:
        return 0
    v = min(v, 65000.)
    e = int(math.floor(math.log2(v)))
    if e < -14:
        return int(v*16777216.+.5)
    m = int((v/2.**e-1.)*1024.+.5)
    if m == 1024:
        m, e = 0, e+1
    return (e+15) << 10 | m


@njit(parallel=True, cache=True)
def bc6(a):
    """Blocks of a picture h x w x 3 (whole blocks)."""
    H, W = a.shape[0]//4, a.shape[1]//4
    out = np.zeros((H*W, 16), np.uint8)
    wt = np.array([0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64])
    for b in prange(H*W):
        y, x = b//W*4, b % W*4
        h = np.empty((16, 3))
        for i in range(16):
            for k in range(3):
                h[i, k] = _half(a[y+i//4, x+i % 4, k])*64./31.
        mean = np.zeros(3)
        for i in range(16):
            mean += h[i]
        mean /= 16
        axis = np.ones(3)
        for _ in range(6):
            q = np.zeros(3)
            for i in range(16):
                d = h[i]-mean
                q += d*(d[0]*axis[0]+d[1]*axis[1]+d[2]*axis[2])
            l = math.sqrt(q[0]**2+q[1]**2+q[2]**2)
            if l < 1e-6:
                break
            axis = q/l
        lo, hi = 1e30, -1e30
        for i in range(16):
            d = (h[i, 0]-mean[0])*axis[0]+(h[i, 1]-mean[1])*axis[1]+(h[i, 2]-mean[2])*axis[2]
            lo, hi = min(lo, d), max(hi, d)
        e = np.empty((2, 3), np.int64)
        for k in range(3):
            for s in range(2):
                v = mean[k]+axis[k]*(lo if s == 0 else hi)
                e[s, k] = min(1023, max(0, int(math.floor(v/64.))))
        u = np.empty((2, 3))
        idx = np.empty(16, np.int64)
        for swap in range(2):
            for s in range(2):
                for k in range(3):
                    c = e[s, k]
                    u[s, k] = 0 if c == 0 else 65535 if c == 1023 else ((c << 16)+0x8000) >> 10
            for i in range(16):
                best, pick = 1e30, 0
                for j in range(16):
                    d = 0.
                    for k in range(3):
                        d += (u[0, k]+(u[1, k]-u[0, k])*wt[j]/64.-h[i, k])**2
                    if d < best:
                        best, pick = d, j
                idx[i] = pick
            if idx[0] < 8:
                break
            for k in range(3):
                e[0, k], e[1, k] = e[1, k], e[0, k]
        pos = 0

        bits = np.zeros(128, np.uint8)
        for i in range(5):
            bits[pos] = 3 >> i & 1
            pos += 1
        for s in range(2):
            for k in range(3):
                for i in range(10):
                    bits[pos] = e[s, k] >> i & 1
                    pos += 1
        for i in range(16):
            for j in range(3 if i == 0 else 4):
                bits[pos] = (min(idx[i], 7) if i == 0 else idx[i]) >> j & 1
                pos += 1
        for i in range(16):
            v = 0
            for j in range(8):
                v |= int(bits[i*8+j]) << j
            out[b, i] = v
    return out
