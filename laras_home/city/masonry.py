"""Parts that great buildings share: storeys of windows, arches of cut stone, roofs with dormers, turrets, pinnacles, statues.

All take a Kit (kit.py) and work in its present frame: x along the front, y up, z out of it. Metres.
"""
import math

import numpy as np

from kit import Hole, arch, disc, foil, pointed, rect, rgb

G, P = 'gloss', 'plating'
WHITE, BLACK, CREAM = rgb(234, 232, 224), rgb(28, 28, 30), rgb(226, 212, 176)
STONE, SAND, SLATE = ('limestone', rgb(255, 250, 240)), ('sandstone', rgb(255, 250, 240)), 'slate'
RED_BRICK, BLUE_BRICK, STOCK = ('brick_red', rgb(255, 255, 255)), ('brick_blue', rgb(255, 255, 255)), ('brick_stock', rgb(255, 255, 255))


def voussoirs(k, h, z, wide=.42, out=.06, m=(STONE, RED_BRICK), n=None, foot=None):
    """The wedge stones of an arch in two colours; the jambs in blocks too when foot is given."""
    p = h.p[2:]                                             # from the right springing over the crown
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    if d[-1] < 1e-6:
        return
    g = h.grown(wide).p[2:]
    if not k.fine:
        k.sheet(np.stack([np.c_[p, np.full(len(p), z+out)], np.c_[g, np.full(len(g), z+out)]], 1), m[0], smooth=False, flip=False)
        return
    n = n or max(5, int(d[-1]/.42)) | 1
    t = np.linspace(0, d[-1], n+1)
    a = np.stack([np.interp(t, d, p[:, i]) for i in (0, 1)], 1)
    b = np.stack([np.interp(t, d, g[:, i]) for i in (0, 1)], 1)
    for j in (0, 1):
        i = np.arange(j, n, 2)
        q = np.stack([np.c_[a[i], 0*i+z+out], np.c_[b[i], 0*i+z+out], np.c_[b[i+1], 0*i+z+out], np.c_[a[i+1], 0*i+z+out]], 1)
        k.quads(q, m[j])
    c = np.stack([np.c_[b, 0*t+z], np.c_[b, 0*t+z+out]], 1)
    k.sheet(c, m[0], smooth=False, flip=False)
    c = np.stack([np.c_[a, 0*t+z+out], np.c_[a, 0*t+z-.02]], 1)
    k.sheet(c, m[0], smooth=False, flip=False)
    if foot is not None:
        spring = p[0, 1]
        rows = max(1, int(round((spring-foot)/.5)))
        for s, x in ((1, h.hi[0]), (-1, h.lo[0])):
            y = np.linspace(foot, spring, rows+1)
            for j in range(rows):
                w = wide*(1.25 if j % 2 else .85)
                k.box(min(x, x+s*w), y[j], z, max(x, x+s*w), y[j+1], z+out, m[j % 2], 'b')


def quoins(k, x, y0, y1, z, m=STONE, w=.5, h=.45, out=.05, side=1):
    """Corner stones, long and short; side: which way they reach along the wall."""
    n = max(1, int((y1-y0)/h))
    if not k.fine:
        k.box(min(x, x+side*w*.8), y0, z, max(x, x+side*w*.8), y1, z+out, m, 'bud')
        return
    i = np.arange(n)
    b = np.where(i % 2, w, w*.62)
    x0, x1 = np.minimum(x, x+side*b), np.maximum(x, x+side*b)
    y = y0+(y1-y0)*i/n
    k.boxes(np.stack([x0, y+.015, 0*b+z, x1, y+(y1-y0)/n-.015, 0*b+z+out], 1), m, 'b')


def pediment(k, x0, x1, y, h, z, out, m, back=0.):
    """A triangular gable with raking mouldings, standing out from z."""
    c = (x0+x1)/2
    k.poly([(x0, y, z+out*.6), (x1, y, z+out*.6), (c, y+h, z+out*.6)], m)
    if back:
        k.poly([(x1, y, z-back), (x0, y, z-back), (c, y+h, z-back)], m)
    t = .16*h**.5
    for a, b in (((x0-.1, y), (c, y+h)), ((c, y+h), (x1+.1, y))):
        for d0, d1, o in ((0, t, out), (t, t*1.6, out*1.35)):
            q = [(a[0], a[1]+d0), (b[0], b[1]+d0), (b[0], b[1]+d1), (a[0], a[1]+d1)]
            k.poly([(x, yy, z+o) for x, yy in q], m)
            k.poly([(q[0][0], q[0][1], z-back), (q[0][0], q[0][1], z+o), (q[1][0], q[1][1], z+o), (q[1][0], q[1][1], z-back)][::-1], m)
            k.poly([(q[3][0], q[3][1], z-back), (q[3][0], q[3][1], z+o), (q[2][0], q[2][1], z+o), (q[2][0], q[2][1], z-back)], m)
    k.box(x0-.1, y-t, z-back, x1+.1, y, z+out*1.2, m, 'b')


def storeys(k, x0, x1, y, rows, n, m, z=0., trim=STONE, frame=(G, WHITE), lit=True, skip=()):
    """Floors of windows over one another. rows: dicts from below:

    h height; w width of the opening; top its height; sill where it starts; kind rect, seg, arch, pair, gothic, door, none;
    head wedge, arch, hood, pediment, plain; cols rows bars; band a string course on top; deep. skip: (row, bay) left blank."""
    b = (x1-x0)/n
    for j, r in enumerate(rows):
        r = dict(dict(w=1.2, top=None, sill=.9, kind='rect', head='plain', cols=2, rows=4, band=0., deep=.22, m=m, trim=trim, glass='glass', lit=lit), **r)
        hh = r['h']
        t = (r['top'] or hh-.7-r['sill'])
        holes, plain = [], []
        for i in range(n):
            c = x0+b*(i+.5)
            if r['kind'] == 'none' or (j, i) in skip:
                continue
            for dx in ((-r['w']*.62, r['w']*.62) if r['kind'] == 'pair' else (0.,)):
                f = {'rect': rect, 'pair': arch, 'arch': arch, 'gothic': pointed}.get(r['kind'])
                o = arch(c+dx, y+r['sill'], r['w'], t, r['w']*.16, n=6 if k.fine else 3) if r['kind'] == 'seg' else (
                    f(c+dx, y+r['sill'], r['w'], t) if f is rect else f(c+dx, y+r['sill'], r['w'], t, n=(8 if f is arch else 5) if k.fine else 3))
                holes.append(o)
                plain.append(c)
        k.wall(x0, y, x1, y+hh, z, r['m'], holes, r['deep'], cell=b if n > 3 and b > 1.4 else 0.)
        tm = r['trim']
        for o in holes:
            if r['kind'] in ('arch', 'pair', 'seg', 'gothic') and r['head'] in ('wedge', 'arch'):
                voussoirs(k, o, z, .30, .06, (tm, r['m']) if r['head'] == 'wedge' else (tm, tm))
            elif r['head'] == 'wedge' and k.fine:
                p = [(o.lo[0]-.18, o.hi[1]+.36), (o.lo[0], o.hi[1]), (o.hi[0], o.hi[1]), (o.hi[0]+.18, o.hi[1]+.36)]
                k.plate(Hole(p), [], z, z+.05, tm, edge=True)
            elif r['head'] in ('hood', 'pediment'):
                k.around(o, .16, z, .06, tm) if k.fine else None
                k.box(o.lo[0]-.3, o.hi[1]+.22, z, o.hi[0]+.3, o.hi[1]+.42, z+.24, tm, 'b')
                if r['head'] == 'pediment':
                    pediment(k, o.lo[0]-.3, o.hi[0]+.3, o.hi[1]+.42, .5, z, .2, tm)
            elif r['head'] == 'plain' and k.fine and tm:
                k.around(o, .13, z, .045, tm)
            k.glaze(o, z, r['deep'], r['cols'], r['rows'], frame, .045, r['glass'], r['lit'], tm if r['sill'] > .05 and tm else None)
        if r['band']:
            q = r['band']
            k.sheet([[(x, y+hh-q, z), (x, y+hh-q*.8, z+q*.35), (x, y+hh-q*.2, z+q*.45), (x, y+hh, z+q*.2), (x, y+hh, z)] for x in (x0, x1)], tm, smooth=False)
        y += hh
    return y


def cornice(k, path, y, size, m, closed=True, brackets=0., side=1.):
    """A classical cornice round a plan, on brackets if they are wanted (their distance)."""
    s = size
    k.sweep(path, [(0, y), (.12*s, y+.05*s), (.12*s, y+.3*s), (.3*s, y+.42*s), (.75*s, y+.5*s), (.75*s, y+.72*s), (1.*s, y+.9*s), (1.*s, y+s), (0, y+1.04*s)], m, closed=closed, side=side)
    if brackets and k.fine:
        p = np.asarray(path, float)
        if closed:
            x, z = p.T
            if (x*np.roll(z, -1)-np.roll(x, -1)*z).sum() > 0:
                p = p[::-1]
            p = np.concatenate([p, p[:1]])
        for a, b in zip(p[:-1], p[1:]):
            d = b-a
            l = np.linalg.norm(d)
            if l < brackets*1.5:
                continue
            d /= l
            with k.at(a[0], y, a[1], -math.degrees(math.atan2(d[1], d[0]))):
                n = int(l/brackets)
                x = (np.arange(n)+.5)*l/n
                k.boxes(np.stack([x-.11*s, 0*x+.02*s, 0*x, x+.11*s, 0*x+.42*s, 0*x+.62*s], 1), m, 'b')


def mansard(k, x0, x1, z0, z1, y, h, lean, m=SLATE, top='copper', dormers=0., win=1.1, trim=STONE, curve=0., sides='fblr', wells=()):
    """A steep roof with a flat on it; dormers: their distance along the long sides."""
    ring = [(x0, z1), (x1, z1), (x1, z0), (x0, z0)]
    t = np.linspace(0, 1, 6 if curve and k.fine else 2)
    prof = [(-lean*(q-curve*math.sin(math.pi*q)), y+h*q) for q in t]
    k.sweep(ring, prof, m)
    q = [(x0+lean, z1-lean), (x1-lean, z1-lean), (x1-lean, z0+lean), (x0+lean, z0+lean)]
    k.sweep(q, [(0, y+h-.05), (.16, y+h), (.16, y+h+.2), (0, y+h+.22)], top)
    k.slab(q, y+h+.12, 'felt', holes=wells)
    if dormers:
        for s, (a, b, w, turn) in dict(f=(x0, x1, z1, 0), b=(-x1, -x0, -z0, 180)).items():
            if s not in sides:
                continue
            n = max(1, int(round((b-a-lean)/dormers)))
            for i in range(n):
                with k.at(0, 0, 0, turn), k.at(a+lean*.5+(b-a-lean)*(i+.5)/n, y+h*.12, w-lean*.1):
                    dormer(k, win, h*.5, lean*.75+.3, m, trim)


def dormer(k, w, h, d, m=SLATE, trim=STONE, round_=False):
    """A window that stands in a slope, its face at z=0."""
    o = rect(0, .12, w, h*.86) if not round_ else arch(0, .12, w, h)
    k.wall(-w/2-.22, 0, w/2+.22, h+.1, 0, trim, [o] if not round_ else [], .12)
    k.glaze(o, 0, .1, 2, 3)
    for s in (-1, 1):
        p = [(s*(w/2+.22), 0, 0), (s*(w/2+.22), 0, -d*.15), (s*(w/2+.22), h+.1, -d), (s*(w/2+.22), h+.1, 0)]
        k.poly(p if s > 0 else p[::-1], m)
    r = w*.42
    for s in (-1, 1):
        p = [(s*(w/2+.34), h+.05, .14), (0, h+.05+r, .14), (0, h+.05+r, -d*1.25), (s*(w/2+.34), h+.05, -d)]
        k.poly(p if s > 0 else p[::-1], m)
    k.poly([(-w/2-.3, h+.06, .06), (w/2+.3, h+.06, .06), (0, h+.02+r, .06)], trim)


def pyramid(k, x0, x1, z0, z1, y, h, m=SLATE, flare=.35, cap=0.):
    """A steep hat on a tower, bell-cast at the eaves. cap: half the side of the flat at its top."""
    ring = [(x0, z1), (x1, z1), (x1, z0), (x0, z0)]
    w = min(x1-x0, z1-z0)/2-cap
    p = [(flare, y-.1), (0, y+h*.10), (-w*.96+0., y+h)] if flare else [(0, y), (-w*.98, y+h)]
    k.sweep(ring, p, m)


def pinnacle(k, x, y, z, w, h, m=STONE, crockets=True, turn=45.):
    """A gothic spike on a square shaft: h over all, w the shaft's side."""
    with k.at(x, y, z):
        k.box(-w/2, 0, -w/2, w/2, h*.36, w/2, m, 'd')
        k.lathe([(w*.86, h*.36), (w*.86, h*.40), (w*.62, h*.42), (w*.05, h*.93), (w*.16, h*.95), (w*.16, h*.975), (0, h)], 4, m, a0=math.pi/4, cap=False)
        if k.fine:
            for i in range(4):
                a = math.pi/2*i
                with k.at(0, 0, 0, i*90):
                    k.poly([(-w*.5, h*.26, w*.52), (w*.5, h*.26, w*.52), (0, h*.46, w*.52)], m)
            for t in (.2, .4, .6, .8) if crockets else ():
                r = w*.62*(1-t)+w*.05*t
                for i in range(4):
                    a = math.pi/2*i+math.pi/4
                    c = np.array([r*math.cos(a), h*(.42+.51*t), r*math.sin(a)])
                    k.box(c[0]-w*.08, c[1]-w*.06, c[2]-w*.08, c[0]+w*.08, c[1]+w*.1, c[2]+w*.08, m)


def chimney(k, x, z, y0, y1, w=1.2, d=.7, m=RED_BRICK, pots=4, along=True):
    if not along:
        w, d = d, w
    k.box(x-w/2, y0, z-d/2, x+w/2, y1, z+d/2, m, 'd')
    k.box(x-w/2-.08, y1-.55, z-d/2-.08, x+w/2+.08, y1-.35, z+d/2+.08, m)
    k.box(x-w/2-.12, y1, z-d/2-.12, x+w/2+.12, y1+.16, z+d/2+.12, STONE)
    for i in range(pots if k.fine else 0):
        t = (i+.5)/pots-.5
        k.lathe([(.14, 0), (.12, .06), (.10, .5), (.14, .55), (.14, .62)], 7, 'tiles', (x+t*w*(1 if along else 0), y1+.16, z+t*d*(0 if along else 1)), cap=False)


def cresting(k, pts, y, h=.6, m=(G, BLACK), step=.45, closed=False):
    """Iron lace along a ridge."""
    p = np.asarray(pts, float)
    if closed:
        p = np.concatenate([p, p[:1]])
    a = []
    for s, e in zip(p[:-1], p[1:]):
        l = np.linalg.norm(e-s)
        n = max(1, int(l/(step if k.fine else step*3)))
        a += [s+(e-s)*i/n for i in range(n+1)]
    a = np.array(a)
    lo = np.c_[a[:, 0], np.full(len(a), y), a[:, 1]]
    k.line(lo+(0, h*.12, 0), .05, m)
    k.line(lo+(0, h*.62, 0), .035, m)
    k.bars(lo, lo+(0, h, 0), .03, m, up=(0, 0, 1))


def statue(k, x, y, z, h=1.9, m=STONE, arm=True):
    """Somebody in a long robe."""
    n = 9 if k.fine else 5
    s = h/1.9
    with k.at(x, y, z, scale=s):
        k.lathe([(.32, 0), (.27, .25), (.24, .9), (.29, 1.25), (.27, 1.42), (.1, 1.5), (.09, 1.56), (.13, 1.64), (.14, 1.74), (.1, 1.86), (0, 1.9)], n, m, sharp=80)
        if arm and k.fine:
            k.tube([(.24, 1.38, 0), (.42, 1.1, .14), (.3, .98, .34)], .07, m, 5)
            k.tube([(-.24, 1.38, 0), (-.4, 1.1, .05), (-.38, .8, .1)], .07, m, 5)


def tracery(k, o, z, deep, m, lights=2, glass='stained', inside=False, bar=.13):
    """Stone tracery in a pointed window and coloured glass behind it."""
    zg = z-deep if k.fine else z+.02
    uv = np.tile((1. if inside else 0., 0.), (len(o.p), 1))
    k.ngon(o, zg, glass, uv)
    w, x0 = o.w, o.lo[0]
    if not k.fine:
        for i in range(1, lights):
            x = x0+w*i/lights
            y0, y1 = o.span(x)
            k.box(x-bar*.6, y0, zg, x+bar*.6, y1-.02, zg+.02, m, 'blrud')
        return
    lw = w/lights
    spring = o.hi[1]-w*.866                                 # where an equilateral arch starts
    holes = [pointed(x0+lw*(i+.5), o.lo[1]+.05, lw-bar, spring-o.lo[1]+lw*(.45 if lights > 1 else 0), n=4) for i in range(lights)]
    c = o.c[0]
    r = w*.215 if lights > 1 else 0
    if lights == 2:
        holes.append(foil(c, spring+w*.44, r, 4))
    elif lights == 3:
        holes[1] = pointed(c, o.lo[1]+.05, lw-bar, spring-o.lo[1]+lw*.95, n=4)
        holes += [foil(c-w*.24, spring+w*.34, w*.10, 3, a0=math.pi/2), foil(c+w*.24, spring+w*.34, w*.10, 3, a0=math.pi/2), foil(c, spring+w*.62, w*.10, 4)]
    elif lights >= 4:
        holes += [foil(c-w*.25, spring+w*.27, w*.105, 4), foil(c+w*.25, spring+w*.27, w*.105, 4), foil(c, spring+w*.52, w*.17, 6, a0=math.pi/2)]
    k.plate(o, holes, zg+.01, zg+deep*.55, m)


def rose(k, x, y, z, r, m, deep=.4, petals=12, inside=False):
    """A wheel window."""
    o = disc(x, y, r, 36 if k.fine else 16)
    zg = z-deep if k.fine else z+.03
    k.ngon(o, zg, 'stained', np.tile((1. if inside else 0., 0.), (len(o.p), 1)))
    if not k.fine:
        a = np.arange(petals//2)*2*math.pi/(petals//2)
        k.bars(np.stack([x+r*.2*np.cos(a), y+r*.2*np.sin(a), 0*a+zg+.04], 1), np.stack([x+r*np.cos(a), y+r*np.sin(a), 0*a+zg+.04], 1), .14, m, up=(0, 0, 1))
        return
    holes = [foil(x, y, r*.2, 6)]
    for i in range(petals):
        a = 2*math.pi*(i+.5)/petals
        c, s = math.cos(a), math.sin(a)
        w = 2*math.sin(math.pi/petals)
        pts = [(r*.27, -r*.27*w*.36), (r*.62, -r*.62*w*.40)]
        t = np.linspace(-math.pi/2, math.pi/2, 6)
        pts += [(r*.62+r*.62*w*.42*math.cos(q), r*.62*w*.42*math.sin(q)) for q in t[1:-1]]
        pts += [(r*.62, r*.62*w*.40), (r*.27, r*.27*w*.36)]
        holes.append(Hole([(x+p*c-q*s, y+p*s+q*c) for p, q in pts]))
        b = 2*math.pi*i/petals
        holes.append(foil(x+r*.885*math.cos(b), y+r*.885*math.sin(b), r*.095, 4))
    k.plate(o, holes, zg+.01, zg+deep*.6, m)
