"""Small belongings to put together: chairs, cups, hats, shoes, cases, birds, bottles. In metres (kit.py), each at the frame it is
called in, standing on y = 0 with its front to z. nods.py stands them about the town.
"""
import math

import numpy as np

from kit import rect, rgb

G, C, W = 'gloss', 'cloth', 'cloth'                      # paint, stuff, bare wood (the beams' picture is too dark for a chair)
BLACK, WHITE, CREAM, GREY = rgb(22, 22, 24), rgb(240, 238, 230), rgb(236, 226, 196), rgb(120, 122, 124)
RED, YELLOW, BLUE, GREEN, BROWN = rgb(176, 26, 24), rgb(228, 178, 30), rgb(40, 74, 128), rgb(44, 82, 54), rgb(92, 58, 34)
OAK, DEAL, DARK, LEATHER = (W, rgb(136, 92, 54)), (W, rgb(204, 168, 116)), (W, rgb(74, 48, 34)), (G, rgb(96, 54, 30))
CLEAR = [(0., 0.)]*4


def ink(*c):
    return G, rgb(*c)


def loft(k, secs, m, n=10, caps=True, ao=1.):
    """A skin through ovals along z: (x, y, z, half width, half height)."""
    n = n if k.fine else max(4, n//2)
    if not k.fine and len(secs) > 4:
        secs = [secs[i] for i in np.unique(np.linspace(0, len(secs)-1, 4).round().astype(int))]
    w = np.linspace(0, 2*math.pi, n+1)
    g = np.array([np.stack([x+a*np.cos(w), y+b*np.sin(w), np.full(n+1, z)], 1) for x, y, z, a, b in secs])
    k.sheet(g, m, flip=True, along=True, ao=ao)
    if caps:
        k.poly(g[-1][:-1], m, ao)
        k.poly(g[0][:-1][::-1], m, ao)
    return k


def thrift(build, least=.04):
    """The same model with no more corners than its size earns; least: what one sees of it from where the far version starts, metres."""
    def made(k, **a):
        lathe, tube, boxes, box, bars, sheet = k.lathe, k.tube, k.boxes, k.box, k.bars, k.sheet

        def size():
            return float(np.linalg.norm(k.R[0]))

        def lost(*d):
            """Too thin or too small to be seen from afar."""
            d = np.sort(np.array(d, float))*size()
            return not k.fine and (d[1] < .5*least or d[2] < 1.6*least)

        def my_lathe(profile, n, m, centre=(0, 0, 0), **o):
            q = np.asarray(profile, float)
            r = q[:, 0].max()
            if lost(2*r, 2*r, np.ptp(q[:, 1])):
                return k
            r *= size()
            if not k.fine and len(q) > 6:
                profile = q[np.unique(np.linspace(0, len(q)-1, 6).round().astype(int))]
            most = (6 if r < .02 else 8 if r < .05 else 10 if r < .12 else 13 if r < .3 else 20 if r < .7 else 99) if k.fine else (3 if r < .05 else 4 if r < .12 else 6 if r < .5 else 10)
            return lathe(profile, min(n, most), m, centre, **o)

        def my_tube(path, r, m, n=6, ao=1., cap=True, closed=False):
            p = np.asarray(path, float)
            r = np.broadcast_to(np.asarray(r, float), (len(p),))
            big = r.max()
            if lost(2*big, 2*big, np.ptp(p, axis=0).max()):
                return k
            big *= size()
            if not k.fine and len(p) > 5:
                i = np.unique(np.linspace(0, len(p)-1, 7 if closed else 5).round().astype(int))
                p, r = p[i], r[i]
            most = (3 if big < .006 else 4 if big < .014 else 5 if big < .03 else 7 if big < .07 else 99) if k.fine else (3 if big < .05 else 4)
            return tube(p, r, m, min(n, most), ao, cap and big > .01, closed)

        def my_boxes(b, m, skip='', ao=1.):
            b = np.asarray(b, float).reshape(-1, 6)
            if not k.fine and len(b):
                d = np.sort(b[:, 3:]-b[:, :3], 1)*size()
                b = b[(d[:, 1] > .5*least) & (d[:, 2] > 1.6*least)]
            return boxes(b, m, skip, ao)

        def my_box(x0, y0, z0, x1, y1, z1, m, skip='', bevel=0., ao=1.):
            return box(x0, y0, z0, x1, y1, z1, m, skip, bevel if min(x1-x0, y1-y0, z1-z0)*size() > .07 else 0., ao)

        def my_bars(a, b, w, m, d=None, up=(0, 1, 0), caps=False):
            thick = max(np.max(w), 0. if d is None else np.max(d))
            return k if not k.fine and thick*size() < .5*least else bars(a, b, w, m, d, up, caps)

        def my_sheet(g, m, *q, **o):
            e = np.ptp(np.asarray(g, float).reshape(-1, 3), axis=0)
            return k if lost(*e) else sheet(g, m, *q, **o)
        k.lathe, k.tube, k.boxes, k.box, k.bars, k.sheet = my_lathe, my_tube, my_boxes, my_box, my_bars, my_sheet
        build(k, **a)
    made.__module__, made.__name__ = build.__module__, build.__name__
    return made


def flat(k, pts, y, m, two=False):
    """A shape lying down: (x, z) corners."""
    p = [(x, y, z) for x, z in pts]
    a = sum(p[i][0]*p[(i+1) % len(p)][2]-p[(i+1) % len(p)][0]*p[i][2] for i in range(len(p)))
    p = p if a < 0 else p[::-1]
    k.poly(p, m)
    if two:
        k.poly(p[::-1], m)


def blot(r, x, z, a, b, n=14, rough=.22):
    """Corners of a spill."""
    t = np.linspace(0, 2*math.pi, n, endpoint=False)
    q = 1+rough*(np.array([r.random() for _ in t])-.5)*2
    return [(x+a*c*s, z+b*d*s) for c, d, s in zip(np.cos(t), np.sin(t), q)]


# ---------------------------------------------------------------------------------------------------- furniture
def chair(k, m=DARK, kind='wood', seat=None):
    """wood: kitchen chair; bent: cafe chair; arm: armchair in cloth; fold: slatted folding chair."""
    if kind == 'arm':
        k.box(-.36, .12, -.38, .36, .42, .36, m, bevel=.05)
        k.box(-.36, .4, -.42, .36, .98, -.2, m, bevel=.07)
        for s in (-1, 1):
            a, b = sorted((s*.36, s*.48))
            k.box(a, .1, -.4, b, .62, .38, m, bevel=.05)
            k.box(a+.02, 0, .26, b-.02, .12, .34, DARK)
            k.box(a+.02, 0, -.36, b-.02, .12, -.28, DARK)
        k.box(-.33, .42, -.2, .33, .52, .34, seat or m, bevel=.04)
        return
    if kind == 'fold':
        for x in (-.21, .21):
            k.bars([(x, 0, .22), (x, 0, -.2)], [(x*.96, .84, -.22), (x*.96, .44, .2)], .025, m)
        for i in range(5):
            k.box(-.21, .43, -.16+.075*i, .21, .45, -.10+.075*i, seat or m, 'd')
        for y in (.62, .74):
            k.box(-.2, y, -.19-.02*(y-.6)*5, .2, y+.07, -.17-.02*(y-.6)*5, seat or m)
        return
    n = 6 if k.fine else 4
    for x in (-.18, .18):
        k.bars([(x, 0, .19), (x, 0, -.2)], [(x*.95, .44, .17), (x*.95, .46, -.17)], .036, m)
        if kind == 'wood':
            k.bars([(x*.95, .44, -.17)], [(x*.92, .92, -.24)], .034, m)
    k.box(-.2, .44, -.19, .2, .475, .2, seat or m, bevel=.012)
    if k.fine:
        k.bars([(-.18, .2, .19), (-.18, .24, -.19), (-.18, .2, .19), (.18, .2, .19)], [(.18, .2, .19), (.18, .24, -.19), (-.18, .2, -.2), (.18, .2, -.2)], .02, m)
    if kind == 'wood':
        for y in (.6, .72, .84) if k.fine else (.74,):
            k.box(-.17, y, -.235, .17, y+.06, -.215, m)
    else:
        t = np.linspace(0, math.pi, 9 if k.fine else 5)
        for q, h in ((1., .44), (.62, .32)):
            k.tube([(-.18*q*math.cos(a), .46+h*math.sin(a)**.8, -.17-.09*math.sin(a)) for a in t], .013, m, n, cap=False)


def table(k, w=.8, d=.8, h=.74, m=DARK, top=None, round_=False):
    if round_:
        k.lathe([(.22, 0), (.22, .03), (.03, .06), (.03, h-.03)], 12 if k.fine else 6, m, cap=False)
        k.lathe([(w/2, h-.03), (w/2, h), (0, h+.001)], 20 if k.fine else 10, top or m, cap=False)
        k.lathe([(0, h-.031), (w/2, h-.03)], 20 if k.fine else 10, top or m, cap=False)
        return
    for x in (-w/2+.05, w/2-.05):
        for z in (-d/2+.05, d/2-.05):
            k.box(x-.025, 0, z-.025, x+.025, h-.03, z+.025, m, 'ud')
    k.box(-w/2+.03, h-.12, -d/2+.03, w/2-.03, h-.03, d/2-.03, m, 'ud')
    k.box(-w/2, h-.03, -d/2, w/2, h, d/2, top or m, bevel=.008)


def shelf(k, w, h, d, n, m=DEAL):
    for x in (-w/2, w/2-.02):
        k.box(x, 0, -d/2, x+.02, h, d/2, m)
    for i in range(n):
        y = (h-.02)*i/(n-1)
        k.box(-w/2, y, -d/2, w/2, y+.02, d/2, m)


# ---------------------------------------------------------------------------------------------------- on the table
def cup(k, m=(G, WHITE), tea=ink(70, 34, 16), saucer=True, paper=False):
    n = 14 if k.fine else 6
    if paper:
        k.lathe([(.028, 0), (.04, .1), (.043, .1), (.043, .106)], n, m)
        k.lathe([(.043, .104), (.043, .112), (.036, .118), (0, .119)], n, tea)
        return
    if saucer:
        k.lathe([(.04, 0), (.075, .014), (.078, .018), (.04, .008), (0, .007)], n, m)
    k.lathe([(.022, .008), (.026, .014), (.04, .04), (.043, .072), (.039, .072)], n, m, cap=False)
    k.lathe([(.04, .06), (0, .0605)], n, tea)
    if k.fine:
        k.tube([(.041, .062, 0), (.062, .055, 0), (.06, .032, 0), (.036, .026, 0)], .005, m, 5)


def tumbler(k, h=.11, r=.034, fill=None, m='carglass', stem=False):
    """A drinking glass; fill: (material, share)."""
    n = 14 if k.fine else 6
    if stem:
        k.lathe([(.03, 0), (.028, .004), (.004, .012), (.004, h*.5), (r*.5, h*.56)], n, ink(206, 216, 218), cap=False)
        k.lathe([(r*.5, h*.56), (r, h*.75), (r*.86, h)], n, m, cap=False)
        base = h*.56
    else:
        k.lathe([(r*.8, 0), (r, h)], n, m, cap=False)
        base = .006
    if fill:
        q, s = fill
        top = base+(h-base)*s
        k.lathe([(r*(.5 if stem else .78), base), (r*.95, top), (0, top+.0005)], n, q)


def bottle(k, h=.3, r=.038, m=ink(28, 52, 30), label=None, neck=.35, cork=False):
    n = 12 if k.fine else 6
    s = h*(1-neck)
    k.lathe([(r*.9, 0), (r, .01), (r, s), (r*.75, s+h*.09), (r*.32, s+h*.16), (r*.3, h*.96), (r*.36, h*.97), (r*.36, h)], n, m)
    if label and k.fine:
        k.lathe([(r*1.02, s*.25), (r*1.02, s*.75)], n, label, cap=False)
    if cork:
        k.lathe([(r*.28, h), (r*.3, h+.012), (0, h+.013)], n, 'planks')


def tin(k, h=.11, r=.042, m=ink(214, 168, 40), open_=True):
    n = 14 if k.fine else 6
    k.lathe([(r, 0), (r, h)], n, m, cap=False)

    k.lathe([(r*1.03, h-.006), (r*1.03, h)], n, 'alu', cap=False)
    k.lathe([(r*.98, h-.02 if open_ else h-.003), (0, h-.0195 if open_ else h-.0028)], n, ink(40, 36, 34) if open_ else 'alu')


def plate(k, r=.12, m=(G, WHITE)):
    n = 18 if k.fine else 8
    k.lathe([(r*.55, 0), (r*.95, .014), (r, .02), (r*.94, .02), (r*.6, .008), (0, .0075)], n, m)


def book(k, w=.13, d=.2, h=.025, m=ink(110, 34, 30)):
    k.box(-w/2+.004, .003, -d/2+.004, w/2-.003, h-.003, d/2-.004, ink(232, 224, 204), 'ud')
    k.box(-w/2, 0, -d/2, w/2, .003, d/2, m)
    k.box(-w/2, h-.003, -d/2, w/2, h, d/2, m)
    k.box(-w/2, 0, -d/2, -w/2+.004, h, d/2, m)


def paper(k, w=.21, d=.29, m=ink(240, 238, 230), curl=.012, n=3):
    x = np.linspace(-w/2, w/2, n+1)
    g = np.stack([np.stack([x, .004+curl*(np.abs(x/w*2)**2)*s, np.full(n+1, z)], 1) for z, s in ((-d/2, 1.), (0, .3), (d/2, .9))], 1)
    k.sheet(g, m, flip=True, two=True)


# ---------------------------------------------------------------------------------------------------- to wear
def hat(k, kind='felt', m=(C, rgb(70, 52, 38)), band=(C, BLACK)):
    """felt: dented crown and brim; straw: flat boater; bowler; cap: a flat cap; cowboy."""
    n = 20 if k.fine else 8
    if kind == 'straw':
        k.lathe([(.16, .004), (.16, .012), (.092, .014), (.09, .085), (0, .088)], n, m)
        k.lathe([(0, .003), (.16, .004)], n, m, cap=False)
        k.lathe([(.094, .016), (.093, .045)], n, band, cap=False)
        return
    if kind == 'bowler':
        k.lathe([(.148, .03), (.15, .034), (.135, .012), (.095, .01), (.097, .05), (.088, .09), (.06, .118), (0, .128)], n, m)
        k.lathe([(.099, .012), (.1, .036)], n, band, cap=False)
        return
    if kind == 'cap':
        loft(k, [(0, .02, -.12, .05, .015), (0, .035, -.09, .11, .034), (0, .038, 0, .13, .04), (0, .03, .09, .11, .03), (0, .014, .15, .07, .01)], m, 14)
        return
    wide = .2 if kind == 'cowboy' else .155
    a = np.linspace(0, 2*math.pi, n+1)
    curl = (np.abs(np.cos(a))**3)*(.07 if kind == 'cowboy' else .018)-(np.abs(np.sin(a))**3)*(.012 if kind != 'cowboy' else 0)
    ring = lambda r, y, s=1.12: np.stack([r*np.cos(a), np.full(n+1, y)+0*a, r*s*np.sin(a)], 1)  # noqa: E731
    rim = ring(wide, .012)
    rim[:, 1] += curl
    dent = ring(.045, .098)
    dent[:, 1] -= .02*np.abs(np.sin(a))
    crown = ring(.083, .118)
    crown[:, 1] += .012*np.cos(2*a)*-1
    for g, mm, two in ((np.array([ring(.092, .012), rim]), m, True), (np.array([crown, ring(.095, .05), ring(.094, .012)]), m, False), (np.array([ring(.002, .094), dent, crown]), m, False)):
        k.sheet(g, mm, flip=True, along=True, two=two)
    k.lathe([(.0975, .014), (.0965, .042)], n, band, cap=False) if False else k.sheet(np.array([ring(.0975, .042), ring(.098, .013)]), band, flip=True, along=True)


def shoe(k, kind='man', m=(G, rgb(38, 26, 20)), s=1.):
    """One shoe, its toe to z. man, heel, trainer, boot, ballet, clog. s: size."""
    with k.at(scale=s):
        if kind == 'heel':
            loft(k, [(0, .078, -.10, .024, .022), (0, .066, -.07, .029, .022), (0, .035, 0, .026, .013), (0, .016, .06, .036, .012), (0, .014, .10, .03, .011), (0, .009, .135, .006, .005)], m, 10)
            k.lathe([(.006, 0), (.009, .03), (.02, .066)], 6, m, (0, 0, -.095))
            return
        if kind == 'ballet':
            loft(k, [(0, .02, -.105, .016, .018), (0, .021, -.08, .027, .021), (0, .016, 0, .024, .014), (0, .02, .07, .035, .018), (0, .019, .11, .027, .018), (0, .017, .13, .012, .013)], m, 10)
            k.poly([(-.018, .036, -.08), (-.02, .031, .02), (0, .036, .05), (.02, .031, .02), (.018, .036, -.08)], ink(236, 200, 186))
            return
        if kind == 'slipper':
            loft(k, [(0, .009, -.12, .03, .009), (0, .009, -.08, .042, .009), (0, .009, .03, .046, .009), (0, .009, .11, .036, .009), (0, .009, .135, .014, .007)], m, 10)
            t = np.linspace(0, math.pi, 7)
            k.sheet(np.array([np.stack([.047*np.cos(t), .012+.045*np.sin(t), np.full(7, z)], 1)*(1, q, 1) for z, q in ((-.0, 1.), (.05, .95), (.1, .6))]), m, two=True)
            return
        sole = ink(22, 20, 20) if kind != 'trainer' else ink(228, 226, 218)
        out = [(-.03, -.13), (.03, -.13), (.038, -.09), (.033, -.02), (.046, .06), (.04, .12), (.015, .152), (-.015, .152), (-.04, .12), (-.046, .06), (-.033, -.02), (-.038, -.09)]
        h = .028 if kind == 'trainer' else .018
        k.sweep([(x, z) for x, z in out], [(0, 0), (.002, h)], sole)
        k.slab(out, h, sole)
        top = .095 if kind != 'boot' else .24
        loft(k, [(0, .045, -.128, .024, .026), (0, .055, -.105, .035, .045), (0, .056, -.06, .037, .045), (0, .05, -.01, .035, .04), (0, .04, .05, .044, .028), (0, .034, .11, .037, .02), (0, .028, .147, .014, .011)], m, 12)
        k.lathe([(.037, .05), (.036, top), (.03, top), (.03, top-.03)], 12 if k.fine else 6, m, (0, 0, -.075), cap=False)
        k.lathe([(.031, top-.028), (0, top-.027)], 8, ink(20, 16, 14), (0, 0, -.075))
        if k.fine:
            for i in range(4):
                z = -.03+.02*i
                k.bars([(-.017, .086-.009*i, z)], [(.017, .086-.009*i, z+.006)], .005, ink(226, 222, 210) if kind == 'trainer' else ink(24, 18, 16))
        if kind == 'trainer' and k.fine:
            for s_ in (-1, 1):
                k.bars([(s_*.036, .06, -.02)], [(s_*.043, .028, .03)], .012, ink(40, 60, 130), .004, up=(1, 0, 0))


def shoes(k, kind='man', m=(G, rgb(38, 26, 20)), gap=.055, splay=6., s=1.):
    for q in (-1, 1):
        with k.at(q*gap, 0, 0, q*-splay):
            shoe(k, kind, m, s)


def coat(k, m=(C, rgb(66, 62, 58)), long=1.05, wide=.46):
    """Hung up by its collar at the frame's origin, falling down; its back to z."""
    a = np.linspace(0, 2*math.pi, 17 if k.fine else 9)
    rows = [(-.02, .07, .05), (-.09, wide*.5, .07), (-.3, wide*.46, .09), (-.62, wide*.5, .11), (-long, wide*.6, .14)]
    g = np.array([np.stack([w*np.cos(a), np.full(len(a), y), d*np.sin(a)+.012*np.cos(a*6)*(-y)], 1) for y, w, d in rows])
    k.sheet(g, m, along=True, two=True)
    for s in (-1, 1):
        k.tube([(s*wide*.44, -.1, 0), (s*wide*.62, -.32, .02), (s*wide*.6, -.66, .05)], [.06, .062, .056], m, 8 if k.fine else 4)
    k.lathe([(.07, -.03), (.075, .02), (.055, .03)], 10, m, cap=False)


def glove(k, m=(C, WHITE), hang=False):
    """Lying on its back, fingers to z."""
    loft(k, [(0, .012, -.11, .034, .012), (0, .012, -.05, .031, .012), (0, .013, 0, .042, .013), (0, .012, .035, .042, .011)], m, 10)
    for i, (x, l) in enumerate(((-.031, .06), (-.0105, .075), (.0105, .07), (.031, .05))):
        k.tube([(x, .012, .03), (x*1.12, .013, .03+l*.6), (x*1.2, .009, .03+l)], [.010, .010, .007], m, 6 if k.fine else 4)
    k.tube([(.038, .012, -.02), (.066, .012, .012), (.075, .011, .04)], [.011, .011, .008], m, 6 if k.fine else 4)


# ---------------------------------------------------------------------------------------------------- to carry
def case(k, w=.52, h=.36, d=.16, m=LEATHER, strap=None, corners=True):
    """A small suitcase standing up, its handle on top."""
    k.box(-w/2, 0, -d/2, w/2, h, d/2, m, bevel=.018)
    k.box(-w/2-.002, h*.0+.004, -.004, w/2+.002, h+.002, .004, ink(30, 20, 14), 'd')
    k.tube([(-.05, h, 0), (-.045, h+.03, 0), (.045, h+.03, 0), (.05, h, 0)], .008, ink(40, 26, 18), 6 if k.fine else 4)
    if k.fine:
        for s in (-1, 1):
            k.box(s*w*.3-.02, h*.86, d/2, s*w*.3+.02, h*.95, d/2+.006, 'gilt', 'b')
            if corners:
                for y in (0, h-.05):
                    a, b = sorted((s*(w/2+.002), s*(w/2-.05)))
                    k.box(a, y, -d/2-.003, b, y+.05, d/2+.003, ink(60, 34, 20))
    if strap:
        for x in (-w*.3, w*.3):
            k.box(x-.014, -.001, -d/2-.004, x+.014, h+.004, d/2+.004, strap)


def lying(k, w=.52, h=.36, d=.16, **o):
    """The same case on its broad side."""
    with k.at(0, d/2, h/2, 0, -90):
        case(k, w, h, d, **o)


def umbrella(k, m=(C, BLACK), open_=True, lining=None, r=.52, grip=(W, rgb(120, 76, 44))):
    """Open: its stick upright, the hook at y = 0. Furled: the same way up, point above."""
    n = 8
    if open_:
        k.tube([(0, .1, 0), (0, .86, 0)], .006, 'steel', 5)
        t = np.linspace(0, 2*math.pi, n+1)
        rows = [(0., .8), (r*.35, .77), (r*.7, .68), (r, .53)] if k.fine else [(0., .8), (r*.6, .71), (r, .53)]
        g = np.array([np.stack([a*np.cos(t), np.full(n+1, y), a*np.sin(t)], 1) for a, y in rows])
        k.sheet(g, m, flip=True, smooth=False)
        k.sheet(g-(0, .002, 0), lining or m, smooth=False)
        if k.fine:
            k.bars([(0, .8, 0)]*n, [(r*math.cos(a), .53, r*math.sin(a)) for a in t[:-1]], .005, 'steel')
    else:
        k.tube([(0, .1, 0), (0, .2, 0), (0, .3, 0), (0, .55, 0), (0, .8, 0), (0, .9, 0)], [.006, .012, .026, .022, .011, .004], m, 8 if k.fine else 5)
    t = np.linspace(0, math.pi, 7)
    k.tube([(0, .12, 0), (0, .04, 0)]+[(.03-.03*math.cos(a), .03-.034*math.sin(a), 0) for a in t], .0095, grip, 6 if k.fine else 4)


def basket(k, r=.17, h=.16, m=(W, rgb(196, 150, 92)), handle=True, n=12):
    n = n if k.fine else 6
    k.lathe([(r*.8, 0), (r, h), (r*1.05, h+.012), (r*.95, h), (r*.78, .02), (0, .021)], n, m, cap=False)
    if k.fine:
        for y in np.linspace(.04, h-.03, 2):
            q = r*(.8+.2*y/h)
            k.lathe([(q, y), (q+.008, y+.008), (q, y+.016)], n, (W, rgb(170, 122, 70)), cap=False)
    if handle:
        t = np.linspace(0, math.pi, 9)
        k.tube([(r*math.cos(a), h+.16*math.sin(a), 0) for a in t], .009, m, 5)


# ---------------------------------------------------------------------------------------------------- toys, games, music
def ball(k, r, m, n=16, band=None):
    n = n if k.fine else 8
    a = np.linspace(-math.pi/2, math.pi/2, n//2+1)
    k.lathe([(max(1e-7, r*math.cos(t)), r+r*math.sin(t)) for t in a], n, m, cap=False)
    if band:
        k.lathe([(r*1.004*math.cos(t), r+r*1.004*math.sin(t)) for t in (-.2, 0, .2)], n, band, cap=False)


def balloon(k, m, r=.15, string=1.1, sway=.05):
    """Floats above its string: the knot at the end of it."""
    n = 16 if k.fine else 7
    k.lathe([(1e-7, 0), (r*.10, .012), (r*.32, r*.35), (r*.8, r*1.05), (r, r*1.75), (r*.86, r*2.35), (r*.5, r*2.72), (1e-7, r*2.84)], n, m, (sway, string, 0), cap=False)
    k.lathe([(.012, -.02), (.004, .004)], 6, m, (sway, string, 0))
    t = np.linspace(0, 1, 7 if k.fine else 3)
    k.tube([(sway*q*q+.02*math.sin(q*5), string*q, .012*math.sin(q*7)) for q in t], .002 if k.fine else .003, ink(236, 236, 230), 3, cap=False)


def drumkit(k):
    n = 24 if k.fine else 10
    k.lathe([(.14, 0), (.14, .13)], n, (G, WHITE), cap=False)
    for i in range(n//2):                                   # the pattern all toy drums have
        a, b, c_ = (2*math.pi*(i+q)/(n//2) for q in (0, .5, 1))
        k.poly([(.1412*math.cos(a), .012, -.1412*math.sin(a)), (.1412*math.cos(c_), .012, -.1412*math.sin(c_)), (.1412*math.cos(b), .118, -.1412*math.sin(b))], (G, RED))
    for y in (0, .118):
        k.lathe([(.145, y), (.145, y+.013), (.138, y+.013)], n, (G, RED), cap=False)
    k.lathe([(.138, .128), (0, .1285)], n, ink(238, 232, 214))
    for s in (-1, 1):
        k.bars([(s*.02-.09, .137, -.05*s-.03)], [(s*.02+.13, .137, .05*s+.03)], .009, DEAL)


def piano(k, m=(W, rgb(74, 46, 34)), lid=True):
    """An upright: keys to z."""
    k.box(-.74, .06, -.3, .74, 1.2, .02, m, bevel=.012)
    k.box(-.78, 1.2, -.33, .78, 1.235, .06, m, bevel=.008)
    k.box(-.74, .06, .02, .74, .6, .06, m)
    for s in (-1, 1):
        a, b = sorted((s*.74, s*.68))
        k.box(a, .56, .02, b, .74, .33, m, bevel=.01)
        k.box(a, .06, .27, b, .58, .33, m)
    k.box(-.68, .56, .02, .68, .635, .33, m)
    k.box(-.66, .635, .12, .66, .652, .315, ink(242, 238, 222))
    if k.fine:
        x = np.linspace(-.66, .66, 53)
        k.boxes([(q-.0008, .6525, .12, q+.0008, .6535, .315) for q in x[1:-1]], ink(60, 56, 50), 'dlr')
        k.boxes([(q-.0065, .652, .12, q+.0065, .663, .24) for i, q in enumerate(x[1:-1]) if i % 7 not in (1, 4)], (G, BLACK), 'd')
        k.box(-.4, .8, .02, .4, .84, .06, m)
        k.poly([(-.38, .84, .055), (.38, .84, .055), (.36, 1.08, .025), (-.36, 1.08, .025)], m)
        for q in (-.06, .06):
            k.box(q-.02, .1, .06, q+.02, .115, .14, 'gilt')
    if lid:
        k.poly([(-.68, .655, .11), (.68, .655, .11), (.68, .82, .075), (-.68, .82, .075)], m)


def horn(k, m='gilt', r=.24):
    """A gramophone, its horn to z."""
    k.box(-.18, 0, -.18, .18, .16, .18, OAK, bevel=.012)
    k.lathe([(.14, .16), (.14, .175), (0, .176)], 18 if k.fine else 8, (G, BLACK))
    k.tube([(.16, .08, 0), (.22, .08, 0), (.22, .03, 0)], .006, 'steel', 4)
    n = 14 if k.fine else 7
    p = [(-.02, .2, -.16, .012), (-.02, .33, -.17, .016), (0, .41, -.1, .03), (0, .45, .0, .055), (0, .49, .1, .1), (0, .52, .2, r*.72), (0, .54, .26, r)]
    t = np.linspace(0, 2*math.pi, n+1)
    rings = []
    for i, (x, y, z, q) in enumerate(p):
        a = np.array(p[min(i+1, len(p)-1)][:3])-np.array(p[max(i-1, 0)][:3])
        a /= np.linalg.norm(a)
        u = np.array([1., 0, 0])
        v = np.cross(a, u)
        rings.append(np.array([x, y, z])+q*(np.cos(t)[:, None]*u+np.sin(t)[:, None]*v))
    k.sheet(np.array(rings), m, along=True, two=True)


def television(k, w=.62, h=.5, d=.46, m=(W, rgb(96, 66, 46)), picture=None):
    """A set of about 1980. picture: a material for a screen that is on."""
    k.box(-w/2, 0, -d/2, w/2, h, d/2, m, bevel=.014)
    k.box(-w/2+.02, .02, d/2, w/2-.02, h-.02, d/2+.008, ink(30, 28, 28), 'b')
    x0, x1, y0, y1 = -w/2+.045, w/2-.15, .055, h-.055
    n = 6 if k.fine else 2
    x, y = np.meshgrid(np.linspace(x0, x1, n+1), np.linspace(y0, y1, n+1), indexing='ij')
    u, v = (x-x0)/(x1-x0)*2-1, (y-y0)/(y1-y0)*2-1
    k.sheet(np.stack([x, y, d/2+.012+.016*(1-u*u)*(1-v*v)], -1), picture or ink(34, 40, 38))
    for i in range(6 if k.fine else 0):
        k.box(w/2-.12, .06+.03*i, d/2+.008, w/2-.04, .075+.03*i, d/2+.012, ink(70, 66, 62), 'b')
    for y in (h-.1, h-.18):
        with k.at(w/2-.08, y, d/2+.008, 0, 90):
            k.lathe([(.024, 0), (.02, .018), (0, .0185)], 10 if k.fine else 5, 'chrome')
    k.box(-w*.32, .04, -d/2-.12, w*.32, h-.08, -d/2, ink(38, 36, 36), 'f', bevel=.03)


# ---------------------------------------------------------------------------------------------------- beasts
def crow(k, m=(C, rgb(18, 18, 22)), look=0., wings=False, s=1., beak=ink(26, 26, 28), legs=True):
    """Sitting, .3 m high; look: the head's turn. A dove or a gull in other colours."""
    with k.at(scale=s):
        up = .065 if legs else 0.
        with k.at(0, up, 0, 0, -18):
            loft(k, [(0, .02, -.30, .018, .004), (0, .035, -.20, .03, .010), (0, .055, -.12, .045, .034), (0, .07, -.03, .062, .055), (0, .085, .05, .058, .058), (0, .12, .10, .036, .04)], m, 10)
            if wings:
                for q in (-1, 1):
                    p = [(q*.04, .12, .06), (q*.2, .24, .08), (q*.42, .27, -.02), (q*.34, .2, -.12), (q*.18, .14, -.12), (q*.04, .09, -.1)]
                    k.poly(p if q < 0 else p[::-1], m)
                    k.poly(p[::-1] if q < 0 else p, m)
            else:
                for q in (-1, 1):
                    loft(k, [(q*.02, .06, -.27, .006, .008), (q*.052, .075, -.12, .014, .034), (q*.062, .088, .0, .014, .046), (q*.05, .1, .07, .012, .03)], m, 6)
        with k.at(0, up+.175, .095, look):
            loft(k, [(0, -.03, -.045, .02, .022), (0, .008, -.03, .034, .034), (0, .016, .005, .035, .035), (0, .012, .035, .02, .021)], m, 10)
            loft(k, [(0, .01, .03, .013, .014), (0, .008, .06, .009, .010), (0, .001, .092, .002, .002)], beak, 6)
            if k.fine:
                for q in (-1, 1):
                    k.box(q*.029-.003, .019, .014, q*.029+.003, .026, .021, ink(210, 210, 200))
        if legs:
            for q in (-1, 1):
                k.bars([(q*.024, 0, .012)], [(q*.026, up+.045, 0)], .007, beak)
                k.bars([(q*.024, .004, .012)]*3, [(q*.024-.014, .004, .045), (q*.024+.014, .004, .045), (q*.024, .004, -.018)], .006, beak) if k.fine else None


def cat(k, m=(C, rgb(24, 23, 24)), pose='sit', look=0., eyes=ink(196, 180, 60)):
    """sit: upright; wash: a paw at its face; .4 m high."""
    loft(k, [(0, .085, -.13, .05, .06), (0, .10, -.09, .085, .10), (0, .13, -.02, .08, .115), (0, .185, .04, .062, .10), (0, .25, .06, .05, .07)], m, 12)
    k.tube([(0, .17, -.04), (0, .25, .035), (0, .31, .06)], [.08, .062, .045], m, 10 if k.fine else 5)
    for q in (-1, 1):
        if pose == 'wash' and q > 0:
            k.tube([(q*.035, .2, .08), (q*.05, .24, .15), (q*.02, .325, .15)], [.024, .02, .018], m, 7 if k.fine else 4)
        else:
            k.tube([(q*.035, .21, .07), (q*.036, .1, .1), (q*.036, .012, .11), (q*.036, .012, .14)], [.026, .021, .018, .016], m, 7 if k.fine else 4)
        loft(k, [(q*.075, .03, -.09, .03, .028), (q*.085, .045, -.02, .035, .045), (q*.075, .02, .07, .02, .02)], m, 8)
    k.tube([(0, .03, -.16), (.1, .02, -.2), (.19, .018, -.12), (.2, .018, .0), (.15, .018, .07)], [.022, .02, .019, .017, .01], m, 7 if k.fine else 4)
    with k.at(0, .345, .075, look, 14 if pose == 'wash' else 0, -12 if pose == 'wash' else 0):
        loft(k, [(0, 0, -.05, .025, .03), (0, .01, -.03, .05, .046), (0, .01, .005, .054, .048), (0, .0, .035, .036, .034), (0, -.012, .055, .018, .017)], m, 12)
        for q in (-1, 1):
            p = [(q*.018, .045, -.005), (q*.052, .035, -.008), (q*.044, .092, -.012)]
            k.poly(p if q > 0 else p[::-1], m)
            k.poly((p if q > 0 else p[::-1])[::-1], m)
            if k.fine:
                k.box(q*.022-.007, .012, .036, q*.022+.007, .022, .043, eyes)


def frog(k, m=ink(74, 104, 44), s=1.):
    with k.at(scale=s):
        loft(k, [(0, .02, -.05, .018, .014), (0, .03, -.03, .034, .026), (0, .037, .0, .037, .032), (0, .042, .03, .032, .026), (0, .036, .05, .016, .013)], m, 10)
        for q in (-1, 1):
            loft(k, [(q*.018, .062, .02, .004, .004), (q*.018, .064, .027, .009, .009), (q*.018, .062, .034, .004, .004)], ink(206, 180, 60), 6)
            k.tube([(q*.03, .03, -.03), (q*.056, .03, .0), (q*.05, .008, -.034), (q*.062, .004, .008)], [.014, .012, .008, .006], m, 6 if k.fine else 4)
            k.tube([(q*.026, .03, .03), (q*.042, .016, .036), (q*.044, .004, .054)], [.009, .007, .006], m, 5 if k.fine else 4)


# ---------------------------------------------------------------------------------------------------- odds and ends
def candle(k, h=.12, r=.014, lit=True, m=ink(238, 230, 206)):
    k.lathe([(r*1.9, 0), (r*1.2, .006), (r, .014), (r, h), (0, h-.002)], 8 if k.fine else 5, m)
    k.bars([(0, h-.004, 0)], [(.001, h+.012, 0)], .002, ink(30, 26, 24))
    if lit:
        k.lathe([(1e-7, h+.008), (.007, h+.02), (.004, h+.036), (1e-7, h+.052)], 6, ('lamp', rgb(255, 176, 74)), cap=False)


def coil(k, r=.18, n=3, m=(C, rgb(196, 176, 130)), t=.014):
    for i in range(n if k.fine else 1):
        a = np.linspace(0, 2*math.pi, 17 if k.fine else 9)
        q = r*(1-.06*i)
        k.tube([(q*math.cos(b), t*(1+2*i), q*math.sin(b)) for b in a], t if k.fine else t*2, m, 5, closed=True)


def bucket(k, h=.28, r=.15, m='alu', fill=None):
    n = 16 if k.fine else 8
    k.lathe([(r*.76, 0), (r, h), (r*1.05, h+.006), (r*.96, h), (r*.75, .02), (0, .021)], n, m, cap=False)
    if fill:
        k.lathe([(r*.93, h*.8), (0, h*.801)], n, fill)
    t = np.linspace(0, math.pi, 9)
    with k.at(0, h, 0, 0, 62):
        k.tube([(r*math.cos(a), r*.95*math.sin(a), 0) for a in t], .005, 'steel', 4)


def ladder(k, h=3., w=.42, m=DEAL):
    for x in (-w/2, w/2):
        k.box(x-.02, 0, -.035, x+.02, h, .035, m)
    n = int(h/.28)
    for i in range(n):
        y = .25+i*.28
        k.bars([(-w/2, y, 0)], [(w/2, y, 0)], .03, m)


def potted(k, r=.11, h=.5, m='tiles', broad=True, seed=2, pot=True):
    """A house plant."""
    q = np.random.default_rng(seed)
    base = 0.
    if pot:
        base = r*1.5
        n = 14 if k.fine else 7
        k.lathe([(r*.7, 0), (r*.95, base*.82), (r*1.05, base*.82), (r*1.05, base), (r*.92, base)], n, m, cap=False)
        k.lathe([(r*.92, base*.94), (0, base*.945)], n, 'soil')
    green = [ink(46, 92, 50), ink(66, 112, 58), ink(38, 78, 44)]
    for i in range(13 if k.fine else 6):
        a, l = i*2.4+q.random()*.5, h*(.55+.45*q.random())
        d = np.array([math.cos(a), 0, math.sin(a)])
        lean = .25+.75*(i % 5)/4
        tip = np.array([0, base+l*(1.05-.35*lean), 0])+d*l*.55*lean
        w = np.array([-d[2], 0, d[0]])*(.055 if broad else .02)
        s0, mid = np.array([0, base, 0]), np.array([0, base+l*.62, 0])+d*l*.26*lean
        k.bars([s0], [mid], .006, green[2])
        p = [mid-d*.02, mid+(tip-mid)*.45+w, tip, mid+(tip-mid)*.45-w]
        k.poly(p, green[i % 3])
        k.poly(p[::-1], green[i % 3])


def tuft(k, r=.2, h=.35, n=14, m=ink(92, 116, 50), seed=1, head=None):
    """Long grass."""
    q = np.random.default_rng(seed)
    for i in range(n if k.fine else n//3):
        a, d = q.random()*6.28, r*math.sqrt(q.random())
        x, z = d*math.cos(a), d*math.sin(a)
        l, b = h*(.6+.5*q.random()), q.random()*6.28
        w = .008 if k.fine else .02
        t = (x+.3*l*math.cos(b), l, z+.3*l*math.sin(b))
        p = [(x-w*math.sin(b), 0, z+w*math.cos(b)), (x+w*math.sin(b), 0, z-w*math.cos(b)), t]
        k.poly(p, m)
        k.poly(p[::-1], m)
        if head:
            k.tube([(x+.27*l*math.cos(b), l*.86, z+.27*l*math.sin(b)), (x+.33*l*math.cos(b), l*1.12, z+.33*l*math.sin(b))], [.018, .004], head, 4)


def planks(k, w, h, n, m='boards', gap=.004, thick=.025, seed=3, crooked=0.):
    """Upright boards side by side, facing z."""
    q = np.random.default_rng(seed)
    for i in range(n):
        x0, x1 = -w/2+w*i/n, -w/2+w*(i+1)/n
        k.box(x0+gap/2, 0, 0, x1-gap/2, h+crooked*(q.random()-.5), thick, m)


def window(k, w, h, z, lit=None, bars=(2, 2), frame=(G, WHITE), glass='glass'):
    """A pane with its frame on a wall that faces z; the middle of its sill at the origin."""
    o = rect(0, 0, w, h)
    if lit:
        k.ngon(o, z+.01, ('lamp', lit))
    else:
        k.windows += 1
        a, b = k.room()
        k.ngon(o, z+.01, glass, np.array([(a+.02, b+.02), (a+.98, b+.02), (a+.98, b+.98), (a+.02, b+.98)]))
    t = .05
    for x0, y0, x1, y1 in ((-w/2-t, -t, w/2+t, 0), (-w/2-t, h, w/2+t, h+t), (-w/2-t, 0, -w/2, h), (w/2, 0, w/2+t, h)):
        k.box(x0, y0, z, x1, y1, z+.05, frame, 'b')
    for i in range(1, bars[0]):
        x = -w/2+w*i/bars[0]
        k.box(x-.015, 0, z+.01, x+.015, h, z+.035, frame, 'b')
    for i in range(1, bars[1]):
        y = h*i/bars[1]
        k.box(-w/2, y-.015, z+.01, w/2, y+.015, z+.035, frame, 'b')


def door(k, w=.86, h=2.05, z=0., m=(G, GREEN), knob='gilt', panels=True):
    k.box(-w/2-.08, 0, z, w/2+.08, h+.08, z+.05, (G, WHITE), 'b')
    k.box(-w/2, .02, z, w/2, h, z+.065, m, 'b')
    if panels and k.fine:
        for x in (-w*.24, w*.24):
            for y0, y1 in ((.18, .85), (1., h-.15)):
                k.box(x-w*.17, y0, z+.065, x+w*.17, y1, z+.075, m, 'b')
    with k.at(w/2-.09, 1., z+.065, 0, 90):
        k.lathe([(.02, 0), (.012, .02), (.03, .04), (.028, .06), (0, .068)], 10 if k.fine else 5, knob)


def rail(k, pts, h=1., m=(G, BLACK), post=1.2):
    k.rail(pts, h, m, post, 2, .018, .02)
