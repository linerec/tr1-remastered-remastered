"""Everything that floats at Kingsmere. Local axes: x towards the bow, y up from the waterline, z to starboard. Metres (kit.py).

Faces without paint of their own take the tint of the thing: that is the livery. BOATS lists each model with its liveries
and how it lies in the water (heave in metres, roll and pitch in degrees, seconds a swing).
"""
import math

import numpy as np

from kit import Hole, disc, model, rect, rgb

WHITE, CREAM, BLACK, GREY = rgb(232, 232, 226), rgb(226, 212, 176), rgb(26, 27, 30), rgb(120, 126, 130)
RED, GREEN, BLUE, NAVY, YELLOW, ORANGE = rgb(150, 30, 26), rgb(28, 84, 56), rgb(36, 82, 142), rgb(24, 38, 74), rgb(224, 172, 40), rgb(222, 92, 26)
ANTIFOUL, OCHRE, TEAL = rgb(112, 40, 32), rgb(196, 128, 52), rgb(30, 110, 116)
VARNISH = rgb(176, 104, 50)
VAR = ('gloss', VARNISH)
HALF = math.pi/2


class Hull:
    """The lines of a ship as functions of t, 0 at the stern and 1 at the bow."""

    def __init__(s, long, beam, draught, free, transom=.7, run=.35, entry=.6, sharp=1.8, bilge=3., rake=.1, stern_rake=0., vee=1., counter=.5):
        s.long, s.beam, s.draught, s.free = long, beam, draught, free
        s.transom, s.run, s.entry, s.sharp, s.bilge, s.rake, s.stern_rake, s.vee, s.counter = transom, run, entry, sharp, bilge, rake, stern_rake, vee, counter

    def sheer(s, t):
        a, m, b = s.free
        t = np.asarray(t, float)
        return np.where(t < .5, m+(a-m)*(1-2*t)**2, m+(b-m)*np.abs(2*t-1)**2.2)

    def half(s, t):
        t = np.asarray(t, float)
        aft = s.transom+(1-s.transom)*np.sin(HALF*np.clip(t/s.run, 0, 1))
        fore = (1-np.clip((t-s.entry)/(1-s.entry), 0, 1)**s.sharp)**.85
        return s.beam/2*np.minimum(aft, 1)*fore

    def keel(s, t):
        t = np.asarray(t, float)
        up = np.clip((s.run*.8-t)/(s.run*.8), 0, 1)**1.8*s.counter
        fore = np.clip((t-.93)/.07, 0, 1)**2*.5
        return -s.draught*(1-np.maximum(up, fore))

    def at(s, t, y):
        """A point of the starboard side at height y."""
        t, y = np.broadcast_arrays(np.asarray(t, float), np.asarray(y, float))
        k, h = s.keel(t), s.sheer(t)
        q = np.clip((y-k)/(h-k), 0, 1)
        u = (1-(1-q)**s.bilge)**(1/2.2)
        v = q**(.75*s.vee)
        w = np.clip(np.maximum((t-s.entry)/(1-s.entry), (s.run-t)/s.run*.55), 0, 1)
        z = s.half(t)*(u*(1-w)+v*w)
        x = s.long*(t-.5)+s.long*s.rake*np.clip((t-.6)/.4, 0, 1)**2*(q-1)-s.long*s.stern_rake*np.clip((.3-t)/.3, 0, 1)**2*(q-1)
        return np.stack([x, y, z], -1)

    def x(s, t):
        return s.long*(t-.5)

    def t(s, x):
        return x/s.long+.5

    def bow(s, t0, t1, y):
        """Where to letter the bow: a point between and the way the side runs there (degrees)."""
        p, q = s.at(t0, y), s.at(t1, y)
        return (p+q)/2, math.degrees(math.atan2(-(q[2]-p[2]), q[0]-p[0]))


def shell(k, h, bands, bulwark=0., deck='planks', inside=None, n=None, thick=.08, stem=None, rail=None, deck_y=None):
    """The skin in bands of paint: [(material, top)]; a top is a height, below 0 measured down from the sheer, None the sheer."""
    n = n or (26 if k.fine else 9)
    t = np.linspace(0, 1, n)
    t = t*.35+(1-(1-t)**1.25)*.65
    s, low = h.sheer(t), h.keel(t)
    ends = []
    for m, top in bands:
        up = s if top is None else (s+top if top < 0 else np.minimum(top, s))
        rows = 1+int(np.ceil((up-low).max()/(h.free[1]+h.draught)*(6 if k.fine else 2)))
        y = low[:, None]+(up-low)[:, None]*np.linspace(0, 1, rows+1)
        g = h.at(t[:, None], y)
        for side in (1, -1):
            k.sheet(g*(1, 1, side), m, flip=side < 0)
        ends.append((m, h.at(np.zeros(rows+1), y[0])))
        low = up
    for m, e in ends:                                       # the transom
        if e[:, 2].max() > .02:
            k.sheet(np.stack([e*(1, 1, -1), e], 0), m, smooth=False)
    top = h.at(t, s)
    raised = bulwark > 0 or deck_y is not None
    lay = h.at(t, s-bulwark if deck_y is None else np.minimum(deck_y, s-.02))
    lay[:, 2] = np.maximum(np.minimum(lay[:, 2], top[:, 2])-thick*raised, 0)
    if deck:
        k.sheet(np.stack([lay*(1, 1, -1), lay], 1), deck, smooth=False, flip=True)
    if raised:
        inner = top.copy()
        inner[:, 2] = np.maximum(inner[:, 2]-thick, 0)
        im = inside or bands[-1][0]
        for side in (1, -1):
            k.sheet(np.stack([lay, inner], 1)*(1, 1, side), im, flip=side > 0, smooth=False)
            k.sheet(np.stack([inner, top], 1)*(1, 1, side), rail or im, flip=side < 0, smooth=False)
        a, b = lay[0], inner[0]                             # behind the transom
        k.poly([(a[0]+thick, a[1], a[2]), (a[0]+thick, a[1], -a[2]), (b[0]+thick, b[1], -b[2]), (b[0]+thick, b[1], b[2])], im)
        k.poly([(b[0], b[1], b[2]), (b[0]+thick, b[1], b[2]), (b[0]+thick, b[1], -b[2]), (b[0], b[1], -b[2])], rail or im)
    if stem:
        q = h.at(np.ones(6), np.linspace(float(h.keel(1.)), float(s[-1])+.08, 6))
        k.line(q+(.02, 0, 0), .09, stem)
    return t, top, lay


def strake(k, h, down, m, w=.07, n=None, high=.09):
    """A rubbing strake a little below the sheer."""
    t = np.linspace(0, 1, n or (24 if k.fine else 8))
    p = h.at(t, h.sheer(t)-down)
    for side in (1, -1):
        k.line(p*(1, 1, side)+(0, 0, side*w*.4), high, m, w)


def fender(k, x, y, z, r=.28, m='rubber', n=10):
    """An old tyre against the side."""
    a = np.linspace(0, 2*math.pi, (n if k.fine else 5)+1)
    k.tube(np.stack([x+r*np.cos(a), y+r*np.sin(a), np.full(len(a), z)], 1), r*.34, m, 6 if k.fine else 3, closed=True)


def portholes(k, xs, y, z, r=.19):
    """A row of round lights in both sides of a house z wide on either hand (a number, or one for each)."""
    for i, x in enumerate(xs):
        w = z if np.ndim(z) == 0 else z[i]
        for s in (1, -1):
            with k.at(x, y, s*w, 0 if s > 0 else 180):
                k.glaze(disc(0, 0, r, 12 if k.fine else 6), .02, 0, 1, 1, rim=0)
                if k.fine:
                    k.around(disc(0, 0, r, 12), r*.3, 0, .05, 'chrome')


def house(k, x0, x1, w0, w1, y0, y1, m, windows=0, sill=.5, head=.25, rake=.0, roof=None, over=.12, side_windows=0, back=0, frame=('gloss', BLACK), taper=0., lit=True):
    """A deckhouse, its front to the bow. w0, w1: width aft and forward; rake: how far the front leans back."""
    hx = y1-y0
    a = [(x0, y0, w0/2), (x1, y0, w1/2), (x1-rake, y1, w1/2-taper), (x0, y1, w0/2-taper)]
    b = [(x, y, -z) for x, y, z in a]
    k.poly(a, m)
    k.poly(b[::-1], m)
    k.poly([a[1], b[1], b[2], a[2]], m)
    k.poly([b[0], a[0], a[3], b[3]], m)
    rm = roof or m
    q = [(x0-over, a[3][2]+over), (x1-rake+over*1.6, a[2][2]+over), (x1-rake+over*1.6, -a[2][2]-over), (x0-over, -a[3][2]-over)]
    k.slab(q, y1+.09, rm)
    k.slab(q, y1, rm, up=False)
    k.sweep(q, [(0, y1), (0, y1+.09)], rm)

    def row(p, q, u, v, n, gap=.12):
        """n panes in the wall p q v u, p and q below."""
        p, q, u, v = (np.asarray(c, float) for c in (p, q, u, v))
        l = np.linalg.norm(q-p)
        out = np.cross(q-p, u-p)
        out /= np.linalg.norm(out)

        def spot(s, f):
            return (p+(q-p)*s/l)*(1-f)+(u+(v-u)*s/l)*f
        f0, f1 = sill/hx, 1-head/hx
        for i in range(n):
            s0, s1 = l*i/n+gap/2+.04, l*(i+1)/n-gap/2-.04
            c = [spot(s0, f0), spot(s1, f0), spot(s1, f1), spot(s0, f1)]
            r = k.room()
            uv = [(r[0]+.01+.98*i_, r[1]+.01+.98*j_) if lit else (-7., 0.) for i_, j_ in ((0, 0), (1, 0), (1, 1), (0, 1))]
            k.poly([v+out*.02 for v in c], 'glass', uv=uv)
            if k.fine:
                k.line([v+out*.02 for v in c], .035, frame, .03, up=out, closed=True)
    if windows:
        row(a[1], b[1], a[2], b[2], windows)
    if side_windows:
        row(a[0], a[1], a[3], a[2], side_windows)
        row(b[1], b[0], b[2], b[3], side_windows)
    if back:
        row(b[0], a[0], b[3], a[3], back)


def ring_buoy(k, x, y, z, turn=0., r=.32):
    with k.at(x, y, z, turn):
        n = 12 if k.fine else 4
        a = np.linspace(0, 2*math.pi, n+1)
        for i, m in enumerate((('gloss', ORANGE), ('gloss', WHITE))*2):
            s = slice(i*n//4, (i+1)*n//4+1)
            k.tube(np.stack([r*np.cos(a[s]), r*np.sin(a[s]), np.zeros(len(a[s]))], 1), .055, m, 6 if k.fine else 3, cap=False)


# ---------------------------------------------------------------------------------------------------- small craft
def rowboat(k, kind='clinker'):
    """A clinker dinghy, a flat punt, a yacht's tender with an outboard."""
    if kind == 'punt':
        h = Hull(5.2, 1.5, .16, (.42, .34, .42), .72, .3, .7, 1.2, 9., .06, .06, .6, .9)
    elif kind == 'tender':
        h = Hull(3.3, 1.5, .2, (.4, .42, .62), .86, .3, .5, 2., 3., .10)
    else:
        h = Hull(4.1, 1.55, .22, (.5, .4, .72), .55, .4, .45, 1.7, 2.4, .08)
    skin = VAR if kind == 'clinker' else 'gloss'
    bands = [(('gloss', ANTIFOUL), .06), ('gloss', None)] if kind != 'clinker' else [(('gloss', WHITE), .05), (skin, -.12), ('gloss', None)]
    shell(k, h, bands, deck_y=.07, deck=('gloss', rgb(150, 112, 70)), inside=('gloss', rgb(168, 120, 72)), thick=.03, stem=VAR, rail=VAR,
          n=16 if k.fine else 7)
    if k.fine and kind == 'clinker':
        for d in (.13, .24, .35, .46, .56):
            strake(k, h, d, skin, .025, 14, .02)
    if kind != 'punt':
        strake(k, h, .03, VAR, .05, 14, .05)
    for t in ((.16, .45, .72) if kind != 'punt' else (.12, .88)):                 # thwarts
        w, x = float(h.at(t, .2)[2])-.04, h.x(t)
        k.box(x-.13, .20, -w, x+.13, .235, w, VAR)
    if k.fine and kind != 'tender':
        for s in (-1, 1):                                   # oars, shipped
            k.tube([(-1.4, .42, s*.28), (1.3, .5, s*.36)], .022, ('wood', rgb(214, 180, 126)), 6)
            k.box(1.2, .47, s*.36-.07, 1.75, .49, s*.36+.07, ('gloss', WHITE))
            p = h.at(.5, h.sheer(.5))
            k.box(p[0]-.02, p[1], s*p[2]-.02, p[0]+.02, p[1]+.1, s*p[2]+.02, 'steel')
        k.tube([(1.5, .3, 0), (1.3, .24, .2), (1.05, .22, .05), (1.2, .22, -.2), (1.45, .22, -.05)], .02, ('cloth', rgb(210, 190, 140)), 4)
    if kind == 'tender':
        k.box(-1.86, .1, -.11, -1.6, .72, .11, ('gloss', BLACK), bevel=.05)
        k.box(-1.92, .44, -.16, -1.55, .86, .16, ('gloss', NAVY), bevel=.07)
        k.box(-1.80, -.45, -.04, -1.70, .2, .04, 'steel')
        k.tube([(-1.6, .66, 0), (-1.2, .7, .05)], .02, 'rubber', 5)


def narrowboat(k, kind='trad'):
    """Seven feet wide and as long as a lock allows. trad: a home; work: coal under cloths; hire: windows all along."""
    L = 17.
    h = Hull(L, 2.08, .5, (.72, .62, .95), .80, .14, .86, 2., 7., .035, .05, .7, .9)
    shell(k, h, [(('gloss', BLACK), .5), ('gloss', None)], .0, deck=('gloss', rgb(110, 36, 30)), n=18 if k.fine else 8, stem='steel')
    strake(k, h, .30, ('gloss', BLACK), .06, None, .05)
    x0, x1, y0, y1, w, lean = -L/2+1.9, L/2-3.6, .6, 1.72, .92, .10
    if kind == 'work':                                      # cloths over a ridge plank, the cabin aft
        cx = x0+3.
        for s in (1, -1):
            q = [(cx, y0, w*s), (x1+.9, y0, w*s), (x1+.5, y1+.1, .06*s), (cx, y1+.1, .06*s)]
            k.poly(q if s > 0 else q[::-1], ('cloth', rgb(38, 42, 44)))
            for i in range(9 if k.fine else 0):
                x = cx+.6+(x1-cx-.6)*i/8
                k.bars([(x, y0+.05, s*(w+.02))], [(x, y1+.1, s*.08)], .035, ('wood', rgb(226, 214, 180)))
        k.box(cx, y1+.08, -.13, x1+.6, y1+.13, .13, 'planks')
        k.poly([(x1+.9, y0, w), (x1+.9, y0, -w), (x1+.5, y1+.1, 0)], ('cloth', rgb(30, 34, 36)))
        x1 = cx
    a = [(x0, y0, w), (x1, y0, w), (x1, y1, w-lean), (x0, y1, w-lean)]
    b = [(x, y, -z) for x, y, z in a]
    k.poly(a, 'gloss')
    k.poly(b[::-1], 'gloss')
    k.poly([a[1], b[1], b[2], a[2]], ('gloss', RED))
    k.poly([b[0], a[0], a[3], b[3]], ('gloss', RED))
    t = np.linspace(-1, 1, 7 if k.fine else 3)
    k.sheet(np.stack([np.stack([np.full(len(t), x), y1+.10*(1-t*t), t*(w-lean+.05)], 1) for x in (x0-.1, x1+.1)]), ('gloss', rgb(150, 136, 110)), flip=True)
    hh = math.hypot(y1-y0, lean)
    for s in (1, -1):                                       # panels, lining, windows
        n = {'trad': 4, 'work': 1, 'hire': 8}[kind]
        u0, u1 = (x0, x1) if s > 0 else (-x1, -x0)
        with k.at(0, 0, 0, 0 if s > 0 else 180), k.at(0, y0, w, 0, -math.degrees(math.atan2(lean, y1-y0))):
            for c, e in ((YELLOW, .07), (RED, .13)) if k.fine else ():
                k.plate([(u0+e, e), (u1-e, e), (u1-e, hh-e), (u0+e, hh-e)], [rect((u0+u1)/2, e+.035, u1-u0-2*e-.07, hh-2*e-.07)], 0, .006, ('gloss', c), open_=True)
            for i in range(n):
                x = u0+(u1-u0)*(i+.6)/(n+.2)
                o = disc(x, hh*.58, .19, 14 if k.fine else 8) if kind != 'hire' else rect(x, hh*.36, .95, .52)
                if k.fine:
                    k.around(o, .035, .004, .03, 'gilt' if kind != 'hire' else 'alu')
                k.glaze(o, .012, 0, 1, 1, rim=0)
    k.lathe([(.09, 0), (.08, .55), (.11, .57), (.11, .62), (.07, .64)], 9 if k.fine else 5, ('gloss', BLACK), (x0+.7, y1+.05, -.42))
    if k.fine:                                              # what lives on the roof, and the tiller
        k.box(x0+1., y1+.12, -.2, x0+3.4, y1+.17, .12, 'planks')
        for i, c in enumerate((RED, GREEN, BLUE) if kind != 'work' else ()):
            k.lathe([(.12, 0), (.16, .25), (.13, .25), (.13, .2)], 10, ('gloss', c), (x0+4.3+i*.5, y1+.12, .3), cap=False)
            k.lathe([(.18, .22), (.12, .42), (0, .5)], 7, 'hedge', (x0+4.3+i*.5, y1+.12, .3))
        if kind != 'work':
            k.tube([(x0+1.5, y1+.2, .5), (x1-1, y1+.2, .45)], .03, ('wood', rgb(210, 170, 110)), 5)
            for x in (x0+5.8, x0+8.2):
                k.lathe([(.09, 0), (.09, .06), (.16, .1), (.16, .14), (0, .18)], 8, 'gilt', (x, y1+.1, 0))
        for y in (.36, .42, .48):
            k.lathe([(.1, y), (.104, y+.02), (.1, y+.04)], 9, 'gilt', (x0+.7, y1+.05, -.42), cap=False)
        k.tube([(x0-.35, .75, 0), (x0-.55, 1.25, 0), (x0-.2, 1.42, 0), (x0+.5, 1.36, 0)], .035, ('gloss', RED), 6)
        k.tube([(-L/2+.2, .72, .5), (-L/2+.2, 1.0, .3), (-L/2+.2, 1.0, -.3), (-L/2+.2, .72, -.5)], .025, 'steel', 5)
        k.box(x1+.3, .7, -.5, x1+1., 1.0, .5, ('gloss', GREEN)) if kind != 'work' else None
        fender(k, L/2+.02, .55, 0, .2, ('cloth', rgb(180, 160, 120)))
        ring_buoy(k, x0-.06, 1.2, .45, -90, .2)


def fishing(k, kind='crabber'):
    """crabber 9 m, trawler 17 m, beamer 24 m with her derricks out."""
    L, B, D, F = dict(crabber=(9.2, 3.4, .9, (.95, .85, 1.75)), trawler=(17.2, 5.6, 1.9, (2.1, 1.35, 3.3)), beamer=(24.5, 7., 2.5, (2.4, 1.7, 4.4)))[kind]
    h = Hull(L, B, D, F, .74, .36, .5, 1.9, 3.2, .075)
    small = kind == 'crabber'
    bw = dict(crabber=.55, trawler=.8, beamer=1.)[kind]
    m = 'gloss' if small else 'plating'
    shell(k, h, [((m, ANTIFOUL), .15), ((m, WHITE), .27), (m, -bw*.55), ((m, WHITE), -bw*.42), (m, None)], bw, 'planks', ('gloss', rgb(196, 190, 170)), stem='steel',
          rail='steel' if kind == 'beamer' else VAR)
    strake(k, h, bw*.98, VAR if small else 'rubber', .12, None, .14)
    strake(k, h, .02, ('gloss', WHITE), .10, None, .10)

    def deck(x):
        return float(h.sheer(h.t(x)))-bw
    white = (m, WHITE)
    round_ = 8 if k.fine else 4
    if small:
        house(k, -.3, 2.1, 1.9, 1.75, .35, 2.75, white, 3, 1.35, .22, .3, ('gloss', RED), .14, 2, taper=.08)
        k.box(2.1, .6, -.8, 3.1, 1.35, .8, white, 'd', bevel=.06)
        k.tube([(-.4, .4, 0), (-.4, 4.6, 0)], [.05, .03], ('gloss', OCHRE), round_)
        for i in range(9 if k.fine else 4):
            pot(k, -3.8+.75*(i % 3), .33, -.95+.95*(i//3))
        for i in range(3 if k.fine else 0):
            pot(k, -3.4+.75*i, .71, -.6+.5*i)
        k.lathe([(.2, 0), (.2, .16), (0, .2)], round_+2, 'steel', (.2, 1.4, 1.16))
        ring_buoy(k, .6, 1.5, 1.0) if k.fine else None
        heap = h.x(.13)
    else:
        s, w = (1., B*.62) if kind == 'trawler' else (1.32, B*.62)
        x0 = -L*.10 if kind == 'trawler' else -L*.42
        y = deck(x0+2)-.05
        house(k, x0, x0+4.6*s, w, w*.94, y, y+2.35, white, 0, .8, .5, 0, ('gloss', GREY), .15, 0)
        portholes(k, [x0+(1.+i*1.25)*s for i in range(3)], y+1.5, w/2*.985, .17)
        house(k, x0+.7*s, x0+3.9*s, w*.82, w*.78, y+2.44, y+4.75, white, 5, 1.05, .28, -.25, ('gloss', rgb(200, 200, 196)), .3, 3, 2, taper=.05)
        mx = x0+1.*s
        k.tube([(mx, y+4.8, 0), (mx, y+8.6*s, 0)], [.10, .05], ('gloss', OCHRE), round_)
        k.box(mx-.07, y+7.0*s, -1.3, mx+.07, y+7.0*s+.1, 1.3, ('gloss', OCHRE))
        if k.fine:
            k.box(mx-.9, y+6.2, -.75, mx-.72, y+6.42, .75, ('gloss', WHITE))
            k.lathe([(.22, 0), (.24, .12), (.18, .34), (0, .4)], 10, ('gloss', WHITE), (mx+.5, y+5., .4))
            for z in (-1.2, -.6, .6, 1.2):
                k.tube([(mx, y+7.*s, z), (mx, y+8.4*s, z)], .012, 'steel', 4)
            ring_buoy(k, x0+1.2, y+1.7, w/2+.02)
        k.box(x0+.2, y+2.4, -.45, x0+.75*s, y+4.4, .45, 'gloss', bevel=.1)              # funnel
        k.tube([(x0+.45, y+4.3, .15), (x0+.35, y+5.1, .15)], .09, 'rubber', round_)
        if kind == 'trawler':                               # gallows, trawl doors, net drum
            gx = -L/2+.9
            gy = deck(gx)
            for side in (1, -1):
                k.box(gx-.1, gy, side*1.9-.12, gx+.14, gy+3.7, side*1.9+.12, ('gloss', OCHRE))
                k.bars([(gx+.1, gy+3.4, side*1.9)], [(gx+2., gy+.2, side*1.9)], .12, ('gloss', OCHRE))
                with k.at(gx-.35, gy+1.1, side*1.5, 90):
                    k.box(-.45, -.8, -.05, .45, .8, .05, 'rust', bevel=.03)
            k.box(gx-.12, gy+3.6, -2.1, gx+.16, gy+3.85, 2.1, ('gloss', OCHRE))
            with k.at(gx+1.7, gy+.95, 0, 90):
                drum(k, 1.5)
            k.tube([(x0+4.6*s+.2, y, 0), (x0+4.6*s+.9, y+4.2, 0)], [.1, .06], ('gloss', OCHRE), round_)
            heap = h.x(.13)
        else:                                               # derricks with a beam trawl at each end
            fx = x0+4.6*s+1.2
            for side in (1, -1):
                a, b = (fx, y+1.4, side*1.), (fx+3.4, y+8.2, side*(B/2+3.))
                k.tube([a, b], [.14, .10], ('gloss', OCHRE), round_)
                k.bars([b, b], [(fx, y+9.5, 0), (b[0], 2.3, b[2])], .05, 'steel')
                with k.at(b[0], 2.3, b[2]):
                    k.tube([(-2.6, 0, 0), (2.6, 0, 0)], .1, 'rust', 6 if k.fine else 3)
                    for e in (-2.6, 2.6):
                        k.box(e-.06, -.5, -.4, e+.06, .3, .5, 'rust')
                    v = (0, .35, .7, 1.)
                    g = [[(x, -.1-1.8*q-.4*math.sin(q*3)*(1-(x/2.6)**2), .3+.5*q) for q in v] for x in np.linspace(-2.4, 2.4, 6)]
                    k.sheet(g, 'net', two=True, uv=[[(u, q*.6) for q in v] for u in np.linspace(0, .99, 6)])
            k.tube([(fx, y, 0), (fx, y+9.8, 0)], [.16, .1], ('gloss', OCHRE), round_)
            with k.at(fx+1.3, y+.9, 0, 90):
                drum(k, 1.7, 'steel')
            heap = h.x(.82)
        r = np.random.default_rng(3)
        for i in range(10 if k.fine else 3):                # boxes of fish
            x, z = x0+4.6*s+2.2+.75*(i % 4), -1.1+.55*(i//4)*2
            yy = deck(x)+.02
            k.box(x-.35, yy, z-.24, x+.35, yy+.3, z+.24, ('gloss', (BLUE, ORANGE, YELLOW, WHITE)[r.integers(4)]), 'u')
            k.box(x-.32, yy+.12, z-.21, x+.32, yy+.24, z+.21, ('gloss', rgb(176, 184, 190)), 'd')
    if k.fine:
        nets(k, heap, deck(heap)+.02, .2, .9 if small else 1.5)
        for t in (.22, .4, .58):
            p = h.at(t, h.sheer(t)-bw*.9-.2)
            for side in (1, -1):
                fender(k, p[0], p[1], side*(p[2]+.12), .24 if small else .34)
        bow = [h.at(q, h.sheer(q)) for q in (.74, .85, .94, .995)]
        k.rail(bow+[p*(1, 1, -1) for p in bow[2::-1]], .55, ('gloss', WHITE), 1.4, 2)


def pot(k, x, y, z):
    """A crab pot: hoops and netting."""
    if not k.fine:
        k.box(x-.3, y, z-.2, x+.3, y+.34, z+.2, ('cloth', rgb(60, 84, 70)), 'd')
        return
    a = np.linspace(0, math.pi, 6)
    k.box(x-.32, y, z-.22, x+.32, y+.05, z+.22, 'planks')
    k.sheet([[(x+e, y+.04+.34*math.sin(q), z-.21*math.cos(q)) for q in a] for e in (-.3, 0, .3)], 'net', two=True, uv=[[(i*.24, j*.06) for j in range(6)] for i in range(3)])
    for e in (-.3, 0, .3):
        k.line([(x+e, y+.04+.35*math.sin(q), z-.22*math.cos(q)) for q in a], .03, ('cloth', rgb(200, 110, 40)))


def drum(k, w, m='rust'):
    """A net drum, its axle along x."""
    n = 14 if k.fine else 6
    with k.at(-w/2, 0, 0, roll=-90):
        k.lathe([(.8, 0), (.8, .07), (.18, .08)], n, m, cap=False)
        k.lathe([(.18, .07), (.55, .08), (.62, w*.5), (.55, w-.08)], n, ('cloth', rgb(52, 110, 92)), cap=False)
        k.lathe([(.55, w-.08), (.8, w-.07), (.8, w), (0, w+.001)], n, m)
    k.boxes([(-w/2-.1, -1., -.1, -w/2, .1, .1), (w/2, -1., -.1, w/2+.1, .1, .1)], m)


def nets(k, x, y, z, r):
    """A heap of net with its floats."""
    for i, c in enumerate((rgb(40, 116, 96), rgb(30, 92, 110), rgb(190, 92, 40))):
        a = i*2.2
        k.lathe([(r*.62, 0), (r*.6, r*.14), (r*.4, r*.34), (r*.12, r*.42), (0, r*.43)], 9, ('cloth', c), (x+r*.42*math.cos(a), y, z+r*.42*math.sin(a)), a0=i)
    a = np.arange(12)*1.7
    p, q = x+r*.8*np.cos(a), z+r*.8*np.sin(a)
    k.boxes(np.stack([p-.07, np.full(12, y+.2*r), q-.07, p+.07, np.full(12, y+.2*r+.14), q+.07], 1), ('gloss', ORANGE))


# ---------------------------------------------------------------------------------------------------- yachts
def yacht(k, kind='sloop'):
    """sloop 10 m, ketch 14 m of the thirties in varnish, cruiser: a motor boat."""
    white, var = ('gloss', WHITE), VAR
    if kind == 'cruiser':
        h = Hull(10.5, 3.5, .7, (1.1, 1.15, 1.75), .88, .25, .5, 1.9, 2.6, .12)
        shell(k, h, [(('gloss', ANTIFOUL), .08), (('gloss', NAVY), .2), ('gloss', None)], 0, ('gloss', rgb(216, 208, 190)))
        strake(k, h, .12, ('gloss', NAVY), .05)
        house(k, -2.6, 1.6, 2.7, 2.2, 1.1, 2.35, white, 3, .5, .15, .9, None, .1, 4, taper=.2)
        house(k, -2.9, .2, 2.3, 2., 2.4, 3.0, white, 0, taper=.1, roof='gloss')
        k.box(1.6, 1.1, -.8, 3.2, 1.5, .8, white, 'd', bevel=.12)
        k.tube([(-2., 3.1, 0), (-2.4, 4.5, 0)], .04, white, 6)
        k.box(-5.1, .3, -1.4, -4.9, 1.3, 1.4, var)
        return
    big = kind == 'ketch'
    L, B = (14., 3.8) if big else (10.2, 3.3)
    h = Hull(L, B, .75 if big else .6, (1.0, .85, 1.35), .35 if big else .62, .5, .42, 1.8, 2.3, .14, .10 if big else -.02, 1., .7)
    skin = var if big else 'gloss'
    shell(k, h, [(('gloss', GREEN if big else ANTIFOUL), .06), (white, .15), (skin, -.14), (('gloss', rgb(210, 170, 70) if big else NAVY), -.10), (skin, None)], .06, 'planks', var, rail=var)
    k.box(-1., -1.9, -.09, .9, -.4, .09, ('gloss', ANTIFOUL))
    y = .85
    k.box(-1.0, y, -.95, L*.22, y+.45, .95, var if big else white, 'd', bevel=.09)
    for s in (1, -1):
        for x in (-.5, .5, 1.5):
            k.poly([(x, y+.14, s*.96), (x+.7, y+.14, s*.96), (x+.62, y+.34, s*.96), (x+.05, y+.34, s*.96)][::s], 'glass', uv=[(-7, 0)]*4)
        k.box(-L*.35, y, s*.85-.1, -1.05, y+.28, s*.85+.1, var, 'd')
    k.box(-L*.33, y-.35, -.7, -1.1, y-.3, .7, 'planks')
    spar = var if big else ('gloss', rgb(208, 212, 214))
    n = 8 if k.fine else 4
    for mx, mh in [(L*.08, L*1.18)]+([(-L*.33, L*.72)] if big else []):
        k.tube([(mx, y, 0), (mx, y+mh, 0)], [.1 if big else .07, .04], spar, n)
        bl = L*.36 if mx > 0 else L*.17
        k.tube([(mx-.08, y+1.15, 0), (mx-bl, y+1.2, 0)], .05, spar, n)
        q = np.linspace(0, 1, 6 if k.fine else 3)           # the sail stowed under its cover, the thing's colour
        k.tube(np.stack([mx-.1-(bl-.2)*q, y+1.32+.05*np.sin(q*9), 0*q], 1), .05+.10*(1-q)**.5, 'cloth', n)
        t = h.t(mx-.1)
        wires = [((mx, y+mh*.97, 0), h.at(t, h.sheer(t))*(1, 1, s)) for s in (1, -1)]
        for up in ((.45, .75) if big else (.62,)):
            k.bars([(mx, y+mh*up, -.55)], [(mx, y+mh*up, .55)], .05, spar)
        if mx > 0:
            wires += [((mx, y+mh*.97, 0), h.at(.995, h.sheer(.995))), ((mx, y+mh*.98, 0), (-L*.49, y+.2, 0))]
        k.bars([a for a, _ in wires], [b for _, b in wires], .02 if k.fine else .03, 'steel')
    if k.fine:
        for s in (1, -1):
            k.rail([h.at(t, h.sheer(t))*(1, 1, s) for t in (.08, .3, .55, .8, .97)], .6, 'chrome', 1.9, 2, .008, .012)
            for t in (.3, .5, .7):
                p = h.at(t, h.sheer(t)-.45)
                k.lathe([(.05, -.3), (.12, -.22), (.12, .2), (.04, .3)], 7, white, (p[0], p[1], s*(p[2]+.13)))
        k.tube([h.at(.995, h.sheer(.995))+(-.1, .1, 0), (L*.08+.2, y+L*1.05, .02)], [.06, .03], 'cloth', 6)          # the jib, rolled
        k.lathe([(.28, 0), (.3, .02), (.28, .04)], 12, 'steel', (-L*.30, y+.55, 0), cap=False)


def dinghies(k):
    """Laid up on the slip under covers."""
    for i, c in enumerate((BLUE, RED, GREEN, OCHRE)):
        with k.at(0, .25, (i-1.5)*2.1, 0, 0, 7*(-1)**i):
            h = Hull(4.2, 1.6, .25, (.4, .4, .55), .8, .3, .5, 1.8, 3., .08)
            shell(k, h, [(('gloss', WHITE), None)], 0, ('cloth', c), n=10 if k.fine else 6)
            k.tube([(.4, .4, 0), (.4, 5.6, 0)], .035, 'alu', 5 if k.fine else 3)


# ---------------------------------------------------------------------------------------------------- working ships
def funnel(k, x, y, r, high, bands, n=18):
    """bands: [(material, share of the height)] from below, in the owners' colours."""
    n = n if k.fine else 8
    f = 0.
    for m, s in bands:
        k.lathe([(r*(1-.05*f), y+high*f), (r*(1-.05*(f+s)), y+high*(f+s))], n, m, (x, 0, 0), cap=False)
        f += s
    k.lathe([(r*.95, y+high), (r*1.03, y+high+.05), (r*1.03, y+high+.2), (r*.8, y+high+.2), (r*.8, y+high-.4)], n, ('plating', BLACK), (x, 0, 0), cap=False)
    k.lathe([(r*.8, y+high-.3), (0, y+high-.29)], n, 'rubber', (x, 0, 0))


def tug(k):
    """A harbour tug, 28 m: high bow, low towing deck, one fat funnel in her owners' bands."""
    h = Hull(28., 8.6, 3.2, (1.7, 1.4, 4.2), .72, .3, .52, 2.1, 3.4, .05)
    P = 'plating'
    white, black, ochre = (P, WHITE), (P, BLACK), ('gloss', OCHRE)
    shell(k, h, [((P, ANTIFOUL), .2), (white, .34), (black, -1.05), (P, -.9), (black, None)], .95, (P, rgb(66, 96, 78)), (P, OCHRE), stem='rubber', rail=black, thick=.16)
    strake(k, h, .95, 'rubber', .34, None, .34)
    n = 22 if k.fine else 8
    for i in range(n):                                      # tyres all round
        t = .06+.90*i/(n-1)
        p = h.at(t, h.sheer(t)-1.35)
        for s in (1, -1):
            fender(k, p[0], p[1], s*(p[2]+.22), .52, n=9)
    a = h.at(.955, h.sheer(.955)-.2)
    k.tube([a+(.1, 0, .2), h.at(.99, h.sheer(.99))+(.25, -.2, 0), a*(1, 1, -1)+(.1, 0, -.2)], .42, ('cloth', rgb(90, 74, 54)), 8 if k.fine else 5)
    y = .55
    house(k, -3.5, 8.2, 5.2, 4.6, y, y+3.0, white, 0, 1., .7, .2, (P, OCHRE), .2, 0)
    portholes(k, [-2.4+i*1.8 for i in range(6)], y+1.9, [2.58-.045*i for i in range(6)], .2)
    for s in (1, -1):
        with k.at(-3., y+.1, s*2.6, 0 if s > 0 else 180):
            k.box(-.4, 0, 0, .4, 1.9, .06, ('gloss', VARNISH), 'b')
    house(k, 1.2, 6.6, 4.3, 3.9, y+3.1, y+5.5, white, 0, 1., .6, .1, (P, rgb(200, 200, 190)), .2, 3)
    house(k, 2.2, 6.4, 3.8, 3.4, y+5.6, y+8.1, ('gloss', VARNISH), 5, 1.05, .3, -.35, ('gloss', WHITE), .4, 4, 3, taper=.05)
    funnel(k, -1.3, y+3., 1.15, 3.8, [(P, .55), (white, .2), (black, .25)])
    k.tube([(1.7, y+8., 0), (1.3, y+13.2, 0)], [.13, .06], ochre, 8 if k.fine else 4)
    k.box(1.4, y+10.4, -1.2, 1.5, y+10.5, 1.2, ochre)
    gw = ('gloss', WHITE)
    if k.fine:
        k.box(1.8, y+9.4, -.9, 2., y+9.65, .9, gw)
        for i in range(3):
            k.lathe([(.1, 0), (.1, .22), (0, .26)], 7, ('lamp', WHITE), (1.38-.04*i, y+11.2+.6*i, .0))
        k.rail([(1.1, y+3.1, 2.4), (-3.4, y+3.1, 2.5), (-3.4, y+3.1, -2.5), (1.1, y+3.1, -2.4)], 1., gw, 1.5, 3)
        for s in (1, -1):
            with k.at(-1.4, y+4., s*2.2):
                shell(k, Hull(3.6, 1.4, .3, (.5, .4, .6), .3, .5, .5, 1.6, 2.4, .05), [(('gloss', ORANGE), None)], 0, ('cloth', rgb(150, 150, 140)), n=9)
            ring_buoy(k, 3., y+4.4, s*2.18)
            k.rail([h.at(q, h.sheer(q))*(1, 1, s) for q in (.62, .75, .88, .985)], .8, gw, 1.4, 2)
        k.tube([(8.6, 3., 0), (9.2, 3., .9), (9.8, 3.1, .3), (9.4, 3.1, -.8), (8.7, 3.1, -.3)], .09, ('cloth', rgb(200, 180, 130)), 6)
        k.tube([(-11.5+.9*math.cos(a), .7+.02*a, .9*math.sin(a)) for a in np.linspace(0, 16, 40)], .09, ('cloth', rgb(200, 180, 130)), 5)
    k.box(-7.2, .5, -.6, -6.2, 1.9, .6, ochre, bevel=.12)   # the towing hook, the bitts, the towing arch
    k.lathe([(.45, .5), (.4, .7), (.4, 1.3), (.55, 1.45), (0, 1.5)], 10 if k.fine else 5, 'steel', (-8.4, 0, 0))
    k.tube([(-4.5, .6, -2.6), (-4.5, 2.7, -1.4), (-4.5, 2.7, 1.4), (-4.5, .6, 2.6)], .12, ochre, 6 if k.fine else 4)
    p, a = h.bow(.82, .90, 2.35)
    for s in (1, -1):
        with k.at(p[0], p[1], s*p[2], a if s > 0 else 180-a, 12):
            k.letters('STALWART', 0, 0, .06, .42, gw, deep=.01)


def dredger(k):
    """A bucket dredger of 1951, all girders and rust: an endless chain of buckets climbs a tower amidships."""
    L, B = 44., 11.
    h = Hull(L, B, 2.4, (2.1, 1.8, 2.5), .85, .12, .86, 1.4, 6., .03, .03, .6, .9)
    P = 'plating'
    shell(k, h, [((P, ANTIFOUL), .2), (P, None)], .0, (P, rgb(110, 84, 62)))
    strake(k, h, .3, 'rubber', .3, None, .3)
    y = 1.8
    a, b = np.array([21., -3., 0]), np.array([-1., 14., 0])                     # the ladder, from the well in the bow to the tumbler
    l = np.linalg.norm(b-a)
    d = (b-a)/l
    up = np.array([d[1], -d[0], 0])*(1 if -d[0] > 0 else -1)
    for z in (1., -1.):
        o = np.array([0, 0, z])
        k.lattice(a+o, b+o, a-up*1.5+o, b-up*1.5+o, 12 if k.fine else 6, .22, 'rust')
    q = a+d*np.arange(0, 27, 3)[:, None]
    k.bars(q-(0, 0, 1.), q+(0, 0, 1.), .2, 'rust')
    n = 26 if k.fine else 13
    ang = math.degrees(math.atan2(d[1], -d[0]))
    for i in range(n):
        p = a+d*(i+.5)/n*l
        with k.at(*(p+up*.55), 180, 0, -ang):
            c = [(-.45, -.35), (.45, -.35), (.6, .45), (-.35, .45)]
            for i0, i1 in ((0, 1), (1, 2), (2, 3), (3, 0)):
                if i0 != 2:
                    k.poly([(*c[i0], -.62), (*c[i1], -.62), (*c[i1], .62), (*c[i0], .62)], 'rust')
            k.poly([(*v, .62) for v in c], 'rust')
            k.poly([(*v, -.62) for v in c[::-1]], 'rust')
            k.poly([(-.33, .3, .6), (.55, .3, .6), (.55, .3, -.6), (-.33, .3, -.6)], 'mud')
        if k.fine or i % 2:
            p = p-up*2.1
            k.box(p[0]-.4, p[1]-.3, -.6, p[0]+.4, p[1]+.3, .6, 'rust')

    def leg(x, f, s):
        return x+(-1+(x+.6)*.28-x)*f, y+(13.6-y)*f, s*(3.2-1.6*f)
    for s in (1, -1):                                       # the tower and its house
        for x in (-3.4, 2.2):
            k.bars([leg(x, 0, s)], [leg(x, 1, s)], .38, P)
        for f in (0, .25, .5, .75):
            g = f+.25
            k.bars([leg(-3.4, f, s), leg(2.2, f, s), leg(-3.4, g, s)], [leg(2.2, g, s), leg(-3.4, g, s), leg(2.2, g, s)], .16, P)
        k.bars([(-1., 11.8, s*2.)], [(-1., 5.4, s*8.6)], 1.3, 'rust', .9)       # chutes over the sides
        k.bars([(-1., 13.5, s*2.4)], [(-1., 6.6, s*8.2)], .06, 'steel')
    iron = ('corrugated', rgb(150, 70, 50))
    k.box(-3.2, 12.6, -2.6, 1.2, 16., 2.6, iron, 'd')
    k.gable(-3.2, 1.2, -2.6, 2.6, 16., 1.1, ('corrugated', rgb(110, 110, 104)), .25, iron)
    house(k, -19., -8., 7.4, 7.4, y, y+2.8, (P, CREAM), 0, .9, .8, 0, (P, GREY), .3, 7)
    house(k, -10.8, -8.2, 5., 5., y+2.9, y+5.3, ('gloss', CREAM), 5, 1., .3, 0, (P, GREY), .4, 2, 2)
    funnel(k, -14.5, y+2.8, 1., 4.6, [((P, BLACK), .5), (P, .25), ((P, BLACK), .25)], 16)
    for s in (1, -1):                                       # winches along the split bow
        for x in (7., 12., 17.):
            with k.at(x, y, s*3.8):
                k.box(-.9, 0, -.7, .9, .2, .7, 'steel')
                with k.at(-.6, .75, 0, roll=-90):
                    k.lathe([(.55, 0), (.55, .06), (.25, .07), (.25, 1.13), (.55, 1.14), (.55, 1.2)], 12 if k.fine else 6, 'rust')
        k.rail([(-20.5, y, s*4.6), (19., y, s*4.6)], 1.05, ('gloss', rgb(170, 160, 130)), 2., 2)
        for x in (14., 20.5):                               # the bow gantry
            k.bars([(x, y, s*3.)], [(17.4, 11.5, s*1.7)], .3, P)
    k.box(17., 11.2, -2., 17.8, 11.9, 2., P)
    k.bars([(17.4, 11.2, -.6), (17.4, 11.2, .6), (17.4, 11.5, 0)], [(18.5, .6, -.6), (18.5, .6, .6), (-1, 16.3, 0)], .07, 'steel')


def launch(k, h, bands, deck, top, word=None):
    """What the pilot's boat and the lifeboat share."""
    shell(k, h, bands, .0, deck)
    for s in (1, -1):
        k.rail([h.at(t, h.sheer(t))*(1, 1, s) for t in (.06, .3, .55, .8, .985)], .9, 'chrome', 1.5, 2, .015, .018)
        if word:
            with k.at(0, 1.62, s*1.6, 0 if s > 0 else 180, -4):
                k.letters(word, 0, 0, .0, .72, ('gloss', WHITE), deep=.01)


def pilot(k):
    """The pilot launch: a fast 14 m boat, orange wheelhouse, PILOT in letters one can read a mile off."""
    h, white, orange = Hull(14., 4.4, .9, (1.3, 1.4, 2.2), .88, .2, .5, 1.9, 2.4, .11), ('gloss', WHITE), ('gloss', ORANGE)
    launch(k, h, [(('gloss', ANTIFOUL), .12), (white, .24), ('plating', None)], ('gloss', rgb(100, 112, 116)), 0, 'PILOT')
    strake(k, h, .12, 'rubber', .22, None, .24)
    house(k, -3.2, 3.2, 3.3, 2.9, 1.45, 3.9, orange, 4, 1.15, .3, .75, white, .16, 4, 2, taper=.18)
    k.box(3.2, 1.5, -1., 4.6, 2.1, 1., orange, 'd', bevel=.1)
    k.tube([(-1.2, 4., 0), (-1.6, 6.6, 0)], .05, white, 6)
    k.box(-1.75, 5.2, -.75, -1.45, 5.35, .75, white)
    k.box(-.4, 4.0, -.55, -.1, 4.24, .55, ('lamp', rgb(60, 110, 255)))
    k.lathe([(.16, 6.5), (.16, 6.75), (0, 6.8)], 8, ('lamp', WHITE), (-1.6, 0, 0))
    k.lathe([(.16, 6.15), (.16, 6.4), (0, 6.45)], 8, ('lamp', RED), (-1.55, 0, 0))
    if k.fine:
        ring_buoy(k, -3.3, 2.7, .8, -90)
        fender(k, -6.9, 1., -.9, .3)
        fender(k, -6.9, 1., .9, .3)


def lifeboat(k):
    """The lifeboat, 12 m, on her slip or afloat."""
    h, white, orange, red = Hull(12., 3.9, .9, (1.35, 1.2, 2.1), .7, .3, .5, 1.8, 2.6, .09), ('gloss', WHITE), ('gloss', ORANGE), ('gloss', RED)
    launch(k, h, [(red, .12), (white, .24), (('gloss', NAVY), -.2), (red, None)], ('gloss', rgb(150, 150, 146)), 0)
    strake(k, h, .16, orange, .16, None, .2)
    house(k, -2.4, 2.6, 2.7, 2.4, 1.2, 3.2, orange, 3, .95, .28, .7, orange, .08, 3, 2, taper=.22)
    k.box(2.6, 1.3, -.9, 4., 1.95, .9, orange, 'd', bevel=.12)
    k.tube([(-.8, 3.2, 0), (-1.3, 5.6, 0)], .05, white, 6)
    k.lathe([(.5, 3.28), (.52, 3.5), (.4, 3.8), (0, 3.9)], 12 if k.fine else 6, white, (.4, 0, 0))
    k.box(-1.1, 4.4, -.4, -.9, 4.6, .4, ('lamp', rgb(60, 110, 255)))


def coaster(k):
    """A coaster of the sixties, 52 m: bridge aft, two holds, derricks, rust under every scupper."""
    L, P = 52., 'plating'
    h = Hull(L, 8.8, 3.1, (3.0, 1.9, 4.6), .72, .26, .72, 2.2, 5.5, .045)
    white, buff, red = (P, WHITE), ('gloss', OCHRE), (P, rgb(120, 62, 46))
    shell(k, h, [((P, ANTIFOUL), .35), (P, -1.0), (white, None)], .95, red, (P, rgb(150, 90, 70)), rail=('gloss', WHITE), n=30 if k.fine else 11, thick=.1)
    strake(k, h, 1.05, (P, BLACK), .1, None, .12)

    def deck(x):
        return float(h.sheer(h.t(x)))-.95
    y, n8 = 1.2, 10 if k.fine else 5
    for x0, x1 in ((-9.5, 4.), (6.5, 18.)):                 # hatches with their boards and tarpaulins
        k.box(x0, y-.4, -2.9, x1, y+1.15, 2.9, (P, rgb(150, 90, 70)), 'd')
        n = 9 if k.fine else 1
        for i in range(n):
            a, b = x0+(x1-x0)*i/n, x0+(x1-x0)*(i+1)/n
            k.box(a+.03, y+1.15, -3., b-.03, y+1.3+.05*(i % 2), 3., ('cloth', rgb(60, 72, 62)) if i % 4 else 'planks', 'd')
    for x in (5.2, 19.4):                                   # masts and derricks
        yy = deck(x)
        k.tube([(x, yy, 0), (x, yy+11.5, 0)], [.24, .14], buff, n8)
        k.box(x-.12, yy+8.8, -1.6, x+.12, yy+9., 1.6, buff)
        for s in (1, -1):
            for w in ((1, -1) if x < 10 else (-1,)):
                k.tube([(x+w*.4, yy+1.3, s*1.2), (x+w*9., yy+4.4, s*1.9)], [.13, .09], buff, n8)
                k.bars([(x+w*9., yy+4.4, s*1.9)], [(x, yy+11., s*.1)], .05, 'steel')
            t = h.t(x-1.5)
            k.bars([(x, yy+11., 0)], [h.at(t, h.sheer(t))*(1, 1, s)], .05, 'steel')
            if k.fine:
                with k.at(x-.5, yy+.55, s*1.3, 0, 0, -90):
                    k.lathe([(.4, 0), (.4, .05), (.2, .06), (.2, .9), (.4, .92), (.4, .97)], 10, 'rust')
    x0, y = -23., deck(-15)                                 # the after house, three decks
    house(k, x0, -11.2, 7.8, 7.6, y, y+2.7, white, 0, 1., .8, 0, red, .3, 0)
    portholes(k, [x0+1.4+i*1.5 for i in range(7)], y+1.6, 3.87, .2)
    house(k, x0+1.8, -12., 6.4, 6.2, y+2.8, y+5.3, white, 4, .9, .7, 0, red, .5, 5)
    house(k, -16.6, -12.3, 5.8, 5.6, y+5.4, y+7.9, ('gloss', WHITE), 7, 1.05, .3, -.2, ('gloss', WHITE), .5, 3, 3)
    k.box(-14.6, y+5.3, -4.3, -12.6, y+5.42, 4.3, white)
    funnel(k, -19.4, y+5.3, 1., 3.6, [(P, .3), (white, .2), (P, .25), ((P, BLACK), .25)], 14)
    k.tube([(-15.5, y+7.9, 0), (-15.8, y+12.6, 0)], [.12, .06], buff, n8)
    k.box(-15.8, y+10.2, -.9, -15.5, y+10.45, .9, ('gloss', WHITE))
    gw = ('gloss', WHITE)
    for s in (1, -1):
        if k.fine:
            k.rail([(x0+.2, y+2.8, s*3.7), (-11.4, y+2.8, s*3.6)], 1., gw, 1.6, 3)
            k.rail([(-20.8, y+5.35, s*3.), (-16.7, y+5.35, s*3.)], 1., gw, 1.6, 3)
            for x in (-21.6, -18.4):
                k.tube([(x, y+2.8, s*3.1), (x, y+5., s*3.2), (x, y+5.6, s*3.8)], .07, gw, 5)
            k.rail([h.at(t, h.sheer(t))*(1, 1, s) for t in (.80, .88, .95, .99)], .9, gw, 1.6, 2)
        with k.at(-20., y+3.5, s*3.4):
            shell(k, Hull(5., 1.8, .4, (.6, .5, .7), .2, .5, .5, 1.6, 2.4, .05), [(('gloss', ORANGE), None)], 0, ('cloth', rgb(150, 150, 140)), n=10 if k.fine else 6)
        p, a = h.bow(.87, .95, 2.9)
        with k.at(p[0], p[1], s*p[2], a if s > 0 else 180-a, 10):
            k.letters('ELLEN MARSH', 0, 0, .06, .55, gw, deep=.01)
        p = h.at(.955, 2.4)                                 # anchors
        for b in ((-.1, -1.2, .1, .3), (-.6, -1.35, .6, -1.05)):
            k.box(p[0]-.2+b[0], p[1]+b[1], s*(p[2]+.16)-.12, p[0]-.2+b[2], p[1]+b[3], s*(p[2]+.16)+.12, 'rust')
    k.box(20.4, deck(20.5), -.9, 21.6, deck(20.5)+.9, .9, 'rust', bevel=.1)
    with k.at(float(h.at(0., 1.6)[0]), 0, 0, -90):
        k.letters('KINGSMERE', 0, 1.3, .03, .4, gw, deep=.01)


def barge(k, kind='lighter'):
    """A dumb lighter; or the hopper that takes the dredger's mud."""
    P = 'plating'
    h = Hull(22., 6., 1.1, (1.1, .95, 1.2), .82, .14, .84, 1.6, 5., .05, .05, .7, .9)
    shell(k, h, [((P, ANTIFOUL), .15), (P, None)], 0, (P, rgb(90, 80, 70)))
    strake(k, h, .2, 'rubber', .16, None, .2)
    a = [(-7., 2.3), (6.6, 2.3), (6.6, -2.3), (-7., -2.3)]
    k.sweep(a, [(.12, .95), (.12, 1.7), (0, 1.7)], 'rust')
    if kind == 'hopper':
        k.sheet([[(x, 1.25+.35*math.sin(x*.9)*math.cos(z*1.1), z) for z in np.linspace(-2.3, 2.3, 5)] for x in np.linspace(-7, 6.6, 12 if k.fine else 5)], 'mud', flip=True)
    else:
        k.box(-7., 1.68, -2.35, 6.6, 1.8, 2.35, ('cloth', rgb(52, 62, 58)), 'd')
        house(k, -9.6, -7.6, 2., 2., 1., 2., ('gloss', GREEN), 0, roof=('gloss', BLACK))
    for x in (-9.5, 9.):
        for s in (1, -1):
            k.lathe([(.14, .95), (.14, 1.4), (.2, 1.45), (0, 1.5)], 8 if k.fine else 4, 'rust', (x, 0, s*1.6))


def buoy(k, kind='port'):
    """port: a red can; star: a green cone; card: yellow and black, two cones."""
    n = 14 if k.fine else 7
    c = dict(port=RED, star=GREEN, card=YELLOW)[kind]
    c2 = BLACK if kind == 'card' else c
    k.lathe([(.9, -.5), (1.15, -.2), (1.15, .55), (1., .7)], n, ('plating', c))
    k.lathe([(1., .7), (.3, .75)], n, ('plating', c2), cap=False)
    k.mast(1.2, .55, 2.6, 4 if k.fine else 2, .07, ('gloss', c2), y=.7)
    for profile in dict(port=[[(.36, 3.3), (.36, 4.)]], star=[[(.42, 3.3), (0, 4.1)]], card=[[(.36, 3.3), (0, 3.95)], [(.36, 4.0), (0, 4.65)]])[kind]:
        k.lathe(profile, n, ('gloss', c2))
    y = dict(port=4., star=4.1, card=4.65)[kind]
    k.lathe([(.1, y), (.1, y+.25), (0, y+.3)], 7, ('lamp', dict(port=rgb(255, 40, 20), star=rgb(40, 255, 110), card=rgb(255, 250, 230))[kind]))


# ---------------------------------------------------------------------------------------------------- great ships
STEEL_BLUE, LIME = rgb(38, 74, 96), rgb(118, 150, 60)
BOXES = [rgb(214, 84, 56), rgb(62, 120, 178), rgb(78, 150, 112), rgb(240, 190, 84), rgb(206, 206, 200), rgb(160, 58, 62), rgb(244, 240, 226), rgb(250, 134, 56), rgb(110, 98, 94),
         rgb(56, 158, 168)]
CL, CW, CH = 6.06, 2.44, 2.59                               # a twenty foot box


def boxes(k, nx, nz, high, seed, x0=0., y0=0., z0=0., forty=.5, gap=.09):
    """Stacked containers in many colours, only the sides that can be seen. x along the boxes; high: how many at [i, j]."""
    r = np.random.default_rng(seed)
    top = np.broadcast_to(np.asarray(high, int), (nx, nz))
    by, doors = {}, []
    for j in range(nz):
        for l in range(int(top.max())):
            i = 0
            while i < nx:
                two = 2 if i % 2 == 0 and i+1 < nx and r.random() < forty and top[i+1, j] > l else 1
                c = BOXES[r.integers(len(BOXES))]
                if top[i, j] > l:
                    x, z, w = x0+i*(CL+gap), z0+j*(CW+gap), two*CL+(two-1)*gap
                    hide = 'd'
                    hide += 'b' if j and (top[i:i+two, j-1] > l).all() else ''
                    hide += 'f' if j+1 < nz and (top[i:i+two, j+1] > l).all() else ''
                    end = i+two >= nx or top[i+two, j] <= l
                    if not k.fine:
                        hide += '' if i == 0 or top[i-1, j] <= l else 'l'
                        hide += '' if end else 'r'
                    hide += 'u' if (top[i:i+two, j] > l+1).all() else ''
                    by.setdefault((c, hide), []).append((x, y0+l*CH, z, x+w, y0+(l+1)*CH-.03, z+CW))
                    if end:
                        doors.append((x+w, y0+l*CH, z))
                i += two
    for (c, hide), b in by.items():
        k.boxes(np.array(b), ('corrugated', c), hide)
    if doors and k.fine:
        d = np.array(doors)
        for o in (.35, .85, 1.55, 2.05):
            k.bars(d+(.05, .1, o), d+(.05, 2.4, o), .05, 'steel')


def container_ship(k):
    """The Meridian Tern: 166 m and 25 m wide, her deck five metres over the quay, boxes five high. A wall with a name on it."""
    L, B, P = 166., 25.4, 'plating'
    h = Hull(L, B, 6., (12.4, 11.2, 16.4), .84, .16, .74, 2.3, 7.5, .05, .012, .95, .75)
    gw, deckc, white, grey, straw = ('gloss', WHITE), (P, rgb(116, 60, 46)), (P, rgb(222, 222, 216)), (P, rgb(130, 134, 130)), (P, rgb(196, 170, 60))
    shell(k, h, [((P, rgb(120, 44, 34)), 1.7), ((P, rgb(196, 196, 190)), 2.0), (P, None)], 0., deckc, n=44 if k.fine else 14)
    y = 11.2
    for s in (1, -1):
        for x in np.arange(-52, 60, 14.) if k.fine else ():
            z = s*h.at(h.t(x), 6.)[2]
            k.box(x-.06, 1.8, z-.05, x+.06, y-.1, z+.05, P)
        with k.at(0, 4.6, s*B/2, 0 if s > 0 else 180):
            k.letters('MERIDIAN', 8*s, 0, .02, 4.2, gw, w=.75, deep=.015)
        p, a = h.bow(.91, .965, 13.2)
        with k.at(p[0], p[1], s*p[2], a if s > 0 else 180-a, 14):
            k.letters('MERIDIAN TERN', 0, 0, .22, 1.25, gw, deep=.02)
        for t in (.03, .55, .965) if k.fine else ():        # draught marks
            for i in range(8):
                p = h.at(t, .4+i*.75)
                k.box(p[0]-.18, p[1], s*p[2]-.06, p[0]+.18, p[1]+.32, s*p[2]+.06, gw)
        p = h.at(.945, 9.6)                                 # the anchor in its pocket
        k.box(p[0]-.25, 7., s*(p[2]-.1)-.4, p[0]+.25, 10., s*(p[2]-.1)+.4, 'rust')
        k.box(p[0]-1.5, 6.5, s*(p[2]-.4)-.4, p[0]+1.5, 7.2, s*(p[2]-.4)+.4, 'rust')
        t = np.linspace(.03, .97, 32 if k.fine else 8)
        k.rail(h.at(t, h.sheer(t))*(1, 1, s), 1.1, gw, 2.5, 3, .03, .04)
        strake(k, h, .15, (P, rgb(210, 210, 204)), .12, 30 if k.fine else 9, .3)
    with k.at(-L/2, 0, 0, -90):
        k.letters('MERIDIAN TERN', 0, 9., .06, 1.3, gw, deep=.02)
        k.letters('KINGSMERE', 0, 7.2, .06, .9, gw, deep=.02)
    # Hatches and their loads: bays of two boxes, lashing bridges between.
    r = np.random.default_rng(97)
    for i in range(8):
        x = -34.+i*13.3
        wide = 9 if x < 38 else (7 if x < 55 else 5)
        w = wide*(CW+.09)
        k.box(x-.2, y-.3, -w/2-.1, x+12.4, y+1.9, w/2+.1, grey, 'd')
        high = np.repeat(r.integers(3, 6, (1, wide))-(1 if x > 50 else 0), 2, 0)
        if i == 4:                                          # the crane is at work here
            high = np.array([[1, 1, 2, 2, 3, 4, 4, 4, 4]]*2)
        boxes(k, 2, wide, high, 40+i, x, y+1.9, -w/2, .65)
        z = np.linspace(-w/2, w/2, 6 if k.fine else 3)
        o = np.ones(len(z))
        k.boxes(np.stack([o*(x+12.55), o*y, z-.12, o*(x+12.8), o*(y+6.4), z+.12], 1), straw)
        k.box(x+12.4, y+6.2, -w/2-.2, x+12.95, y+6.45, w/2+.2, straw)
    x0, x1 = -56., -43.                                     # the house aft
    for f in range(7):
        low = f < 2
        w, a, yy = 21. if low else 17.6, x0+(0 if low else 1.5), y+f*2.8
        house(k, a, x1, w, w, yy, yy+2.7, white, 14 if f == 6 else 0, 1., .25 if f == 6 else .5, 0, deckc, 1.2 if f == 5 else .5, 5 if f == 6 else 0, 0)
        if f < 6:
            for i in range(8 if low else 6):
                with k.at(x1, yy+1.15, (i-(3.5 if low else 2.5))*2.3, 90):
                    k.glaze(rect(0, 0, .75, .85), .03, 0, 1, 1, rim=0)
            for s in (1, -1):
                for i in range(4):
                    with k.at(a+2.2+i*2.7, yy+1.15, s*w/2, 0 if s > 0 else 180):
                        k.glaze(rect(0, 0, .7, .85), .03, 0, 1, 1, rim=0)
        for s in (1, -1) if k.fine and f else ():
            k.rail([(a-.4, yy+.1, s*(w/2+.45)), (x1, yy+.1, s*(w/2+.45))], 1., gw, 2., 3)
    yb = y+6*2.8
    k.box(x1-3.4, yb-.2, -B/2, x1-.4, yb+.05, B/2, white)   # bridge wings
    for s in (1, -1):
        k.rail([(x1-3.4, yb, s*8.9), (x1-3.4, yb, s*B/2), (x1-.4, yb, s*B/2), (x1-.4, yb, s*8.9)], 1.15, white, 2., 3)
        k.box(x1-2.8, yb+.1, s*(B/2-1.4)-.5, x1-1.2, yb+1.3, s*(B/2-1.4)+.5, white)
        covered(k, x0+1., y+5.8, s*10.4, 7.6, -s)
    with k.at(x0+6., yb+2.8, 0):
        k.mast(1.6, .8, 8.5, 6 if k.fine else 3, .15, gw)
        k.boxes([(-.15, 6., -3.4, .15, 6.25, 3.4), (1., 4., -2., 1.3, 4.5, 2.), (1., 7., -1.3, 1.3, 7.3, 1.3)], gw)
        k.lathe([(.2, 8.5), (.2, 8.9), (0, 9.)], 7, ('lamp', WHITE))
        for s in (1, -1):
            k.lathe([(1.0, 0), (1.1, 1.), (.8, 1.9), (0, 2.2)], 12 if k.fine else 6, gw, (-2.4, 0, s*4.5))
    fx = x0-7.4                                             # the funnel in the line's colours
    k.box(fx-4., y, -6.5, fx+4.4, y+8.6, 6.5, white, 'd')
    q = [(fx+3., 2.4), (fx+1.6, 3.6), (fx-2.6, 3.6), (fx-3.4, 2.4), (fx-3.4, -2.4), (fx-2.6, -3.6), (fx+1.6, -3.6), (fx+3., -2.4)]
    for m, a, b in ((P, 8.6, 13.), (white, 13., 15.2), ((P, LIME), 15.2, 16.4), ((P, BLACK), 16.4, 18.6)):
        k.sweep(q, [(0, y+a), (0, y+b)], m)
    k.slab(q, y+18.4, 'rubber')
    for z in (-1.4, 0, 1.4):
        k.tube([(fx-.6, y+18., z), (fx-1., y+20.2, z)], .42, 'rust', 8 if k.fine else 5)
    k.lathe([(.35, 13.8), (.3, 24.3)], 8 if k.fine else 5, gw, (71., 0, 0))             # the forecastle
    k.box(70.8, 20.8, -1.2, 71.2, 21., 1.2, gw)
    for s in (1, -1):
        with k.at(72.5, 15.6, s*3.2-.9, 90, 0, -90):
            k.lathe([(1., 0), (1., .15), (.5, .16), (.5, 1.6), (1., 1.62), (1., 1.8)], 12 if k.fine else 6, 'rust')
    w = float(h.half(.90))*.95
    k.box(L*.395, y-.2, -w, L*.395+.3, 15.4, w, white)


def covered(k, x, y, z, long, inward):
    """A closed lifeboat in its davits."""
    orange, a = ('gloss', ORANGE), long*.38
    with k.at(x, y, z):
        shell(k, Hull(long, long*.34, .75, (.95, .85, 1.05), .3, .5, .5, 1.6, 2.4, .05), [(orange, None)], 0, orange, n=12 if k.fine else 7)
        k.box(-a, .6, -long*.125, a, 1.75, long*.125, orange, 'd', bevel=.3)
        for e in (-a, a):
            k.tube([(e, -2.4, inward*1.2), (e, 1.8, inward*1.), (e, 2.7, inward*.3), (e, 2.6, -inward*.3)], .12, ('gloss', WHITE), 6 if k.fine else 3)


def ferry(k):
    """The night ferry Eventide: 96 m, white over dark blue, a yellow star on the funnel."""
    L, B, P = 96., 17., 'plating'
    h = Hull(L, B, 4.6, (6.2, 6., 8.6), .9, .14, .6, 2., 6., .07, .01, .95, .7)
    white, navy, green, gw = (P, WHITE), (P, NAVY), (P, rgb(70, 110, 96)), ('gloss', WHITE)
    shell(k, h, [((P, ANTIFOUL), .4), (white, .8), (navy, None)], 0, green, n=36 if k.fine else 13)

    def plan(a, b, w):
        return [(a, w/2), (b-7, w/2), (b, w*.24), (b, -w*.24), (b-7, -w/2), (a, -w/2)]
    yy, wide = 6., B
    for i, (a, b, w, hh) in enumerate([(-46., 36., B-.1, 2.9), (-44., 33., B-.5, 2.8), (-38., 30., B-1.6, 2.8), (-14., 26., B-3., 2.7)]):
        q = plan(a, b, w)
        o = [(x+(.5 if x > 0 else -.5), z*1.02) for x, z in q]
        k.sweep(q, [(0, yy), (0, yy+hh)], white)
        k.slab(o, yy+hh+.06, green)
        k.sweep(o, [(0, yy+hh-.12), (0, yy+hh+.08)], white)
        for s in (1, -1):
            with k.at(0, yy, s*w/2, 0 if s > 0 else 180):
                for j in range(int((b-7-a)/2.6)):
                    k.glaze(rect((a+1.4+j*2.6)*s, 1.1, 1.8 if i else .7, 1.0 if i else .7), .02, 0, 1, 1, rim=0)
            if k.fine and i:
                k.rail([(a, yy+.1, s*(wide/2-.1)), (b-8., yy+.1, s*(wide/2-.1))], 1.05, gw, 2., 3)
        if i == 2:
            fy = yy+hh
        yy, wide = yy+hh+.05, w
    q = plan(12., 24., B-3.6)                               # the bridge
    for m, p in ((white, [(0, yy), (0, yy+1.)]), ('glass', [(0, yy+1.), (.25, yy+2.1)]), (white, [(.25, yy+2.1), (.25, yy+2.7)])):
        k.sweep(q, p, m)
    k.slab([(x, z*1.03) for x, z in q], yy+2.7, white)
    k.box(18., yy-.1, -B/2-.8, 20.5, yy+.05, B/2+.8, white)
    with k.at(14., yy+2.7, 0):
        k.mast(1.4, .7, 6.5, 5 if k.fine else 3, .13, gw)
        k.box(.8, 3., -1.8, 1.1, 3.4, 1.8, gw)
        k.lathe([(.2, 6.5), (.2, 6.9), (0, 7.)], 7, ('lamp', WHITE))
    fx, w = -20., 4.4                                       # the funnel and its star
    q = [(fx+4., 1.2), (fx+2., w/2), (fx-3., w/2), (fx-3., -w/2), (fx+2., -w/2), (fx+4., -1.2)]
    k.sweep(q, [(0, fy), (-.2, fy+6.4)], navy)
    k.sweep(q, [(-.15, fy+6.4), (-.15, fy+7.8)], (P, BLACK))
    k.slab(q, fy+7.6, 'rubber')
    a = np.arange(10)*math.pi/5+HALF
    star = Hole(np.stack([np.where(np.arange(10) % 2, .62, 1.6)*f(a) for f in (np.cos, np.sin)], 1))
    for s in (1, -1):
        with k.at(fx-.6, fy+3.4, s*(w/2-.08), 0 if s > 0 else 180):
            p = np.c_[star.p, np.full(10, .08)]
            for i in range(1, 10, 2):
                k.poly([(0, 0, .08), p[i], p[(i+1) % 10], p[(i+2) % 10]], ('gloss', YELLOW))
        for i in range(4):
            covered(k, -34.+i*9.5, fy+.6, s*(B/2-.2), 7., -s)
        with k.at(-4, 2.6, s*B/2, 0 if s > 0 else 180):
            k.letters('NIGHT STAR LINE', 0, 0, .03, 2.1, gw, deep=.015)
        p, a2 = h.bow(.89, .945, 5.4)
        with k.at(p[0], p[1], s*p[2], a2 if s > 0 else 180-a2, 14):
            k.letters('EVENTIDE', 0, 0, .12, 1.1, gw, deep=.015)
    with k.at(-L/2, 0, 0, -90):
        k.box(-5.2, 1.6, 0, 5.2, 6.6, .25, navy)
        for x in np.linspace(-4.6, 4.6, 7) if k.fine else ():
            k.box(x-.1, 1.7, .25, x+.1, 6.5, .45, navy)
        k.letters('EVENTIDE', 0, 7.2, 1.6, .9, ('gloss', NAVY), deep=.02)


def garland(k, pts, sag=1.2, step=1.3, colours=(rgb(255, 200, 90), rgb(255, 90, 60), rgb(110, 220, 120)), size=.09):
    """Coloured bulbs on a wire between points."""
    for a, b in zip(pts[:-1], pts[1:]):
        a, b = np.array(a, float), np.array(b, float)
        n = max(2, int(np.linalg.norm(b-a)/step)) if k.fine else max(2, int(np.linalg.norm(b-a)/step/2))
        t = np.arange(n+1)/n
        q = a+(b-a)*t[:, None]-np.stack([0*t, sag*np.sin(math.pi*t), 0*t], 1)
        k.line(q, .025, 'steel')
        q = q[1:-1]
        for i, c in enumerate(colours):
            p = q[i::len(colours)]
            if len(p):
                k.boxes(np.c_[p-(size, size*2, size), p+(size, 0, size)], ('lamp', c))


def paddle(k):
    """The Mere Belle, a pleasure steamer of 1899, now moored for good and serving beer."""
    P, gw, var = 'plating', ('gloss', WHITE), VAR
    h = Hull(46., 6.4, 1.6, (1.9, 1.5, 2.8), .4, .5, .5, 1.8, 3., .07, .04)
    shell(k, h, [((P, ANTIFOUL), .2), ((P, BLACK), -.35), (('gloss', rgb(210, 170, 70)), -.28), ((P, BLACK), None)], .0, 'planks')
    for s in (1, -1):                                       # paddle boxes with a fan of gilt slats
        with k.at(-1., 0, s*3.1, 0 if s > 0 else 180):
            a = np.linspace(0, math.pi, 15 if k.fine else 7)
            k.plate(Hole(np.stack([4.2*np.cos(a), 1.2+3.6*np.sin(a)], 1)), [], 0, 1.9, gw, edge=True)
            a = np.linspace(.15, math.pi-.15, 11 if k.fine else 5)
            o = np.full(len(a), 1.95)
            k.bars(np.stack([1.2*np.cos(a), 1.5+np.sin(a), o], 1), np.stack([3.8*np.cos(a), 1.3+3.2*np.sin(a), o], 1), .16, 'gilt', .06, up=(0, 0, 1))
            k.ngon(disc(0, 1.6, .9, 12), 1.98, ('gloss', RED))
            k.letters('MERE BELLE', 0, 1.32, 1.98, .42, 'gilt', deep=.02)
        k.box(-15., 1.5, s*3.9-.75, 13., 1.75, s*3.9+.75, 'planks')
        k.rail([(-20., 1.7, s*2.6), (-5.4, 1.75, s*4.6)], 1.05, gw, 1.6, 3)
        k.rail([(3.6, 1.75, s*4.6), (18., 2., s*2.4)], 1.05, gw, 1.6, 3)
    for x0, x1, w in ((-16., -6., 4.6), (4., 14., 4.2)):
        house(k, x0, x1, 4.6, w, 1.5, 3.9, ('boards', CREAM), 0, .9, .5, 0, ('gloss', rgb(200, 196, 184)), .5, 6)
    house(k, 1.6, 4., 3., 3., 4., 6.2, ('gloss', VARNISH), 3, .9, .3, 0, gw, .3, 1)
    funnel(k, -2.6, 1.6, .85, 8., [((P, OCHRE), .78), ((P, BLACK), .22)], 16)
    for x, hh in ((14.8, 11.), (-17., 10.)):
        k.tube([(x, 1.6, 0), (x-.5, hh, 0)], [.14, .06], var, 7 if k.fine else 4)
    garland(k, [(-22.8, 3.2, 0), (-17.4, 9.8, 0), (-2.8, 10., 0), (14.4, 10.8, 0), (22.8, 3.4, 0)])


def wreck(k, kind='ribs'):
    """ribs: a wooden trader's bones in the mud; barge: an iron one, broken."""
    if kind == 'ribs':
        h = Hull(24., 6.4, 1.2, (2.6, 1.7, 3.4), .35, .45, .5, 1.7, 2.6, .10, .06)
        r = np.random.default_rng(8)
        m = ('wood', rgb(92, 84, 70))
        for t in np.linspace(.06, .94, 26 if k.fine else 11):
            for s in (1, -1):
                a, b = float(h.keel(t)), float(h.sheer(t))
                y = np.linspace(a+.02, a+(b-a)*r.uniform(.45, 1.)*(1 if s > 0 else .8), 7 if k.fine else 4)
                k.line(h.at(np.full(len(y), t), y)*(1, 1, s), .20, m, .26, up=(1, 0, 0))
        t = np.linspace(.02, .98, 14)
        k.line(np.stack([h.x(t), h.keel(t)+.1, 0*t], 1), .42, m)
        for d, a, b in ((.7, .1, .55), (1.1, .15, .8), (1.5, .1, .7), (1.9, .3, .9)):
            t = np.linspace(a, b, 9)
            for s in (1, -1):
                k.line(h.at(t, h.keel(t)+d*(1 if s > 0 else .8))*(1, 1, s)+(0, 0, s*.14), .05, 'planks', .3)
        k.line(h.at(np.ones(5), np.linspace(float(h.keel(1.)), 4.2, 5)), .34, m)
        k.line([(-11.6, -1., 0), (-11.9, 2.6, 0)], .34, m)
        return
    h = Hull(26., 6., 1.4, (1.2, 1.1, 1.8), .8, .16, .8, 1.6, 5., .05, .04)
    for a, b, x, y, roll in ((.0, .52, 0, 0, 9.), (.5, 1., 1.4, -.35, -14.)):
        with k.at(x, y, 0, 0, roll):
            t = np.linspace(a, b, 12 if k.fine else 5)
            g = h.at(t[:, None], h.keel(t)[:, None]+(h.sheer(t)-h.keel(t))[:, None]*np.linspace(0, 1, 6 if k.fine else 3))
            for s in (1, -1):
                k.sheet(g*(1, 1, s), 'rust', flip=s < 0, two=True)
            e = h.at(t, h.sheer(t)-.05)[::2]
            k.bars(e, e*(1, 1, -1), .16, 'rust')
    k.tube([(5., 0, 0), (6.4, 5.4, 1.4)], [.16, .1], 'rust', 6)


# name: (build, arguments, liveries, how far one sees it, heave, roll, pitch, period)
BOATS = {
    'boat_row': (rowboat, {}, (GREEN, BLUE, RED, WHITE, OCHRE), 160, .06, 4., 2., 3.1),
    'boat_punt': (rowboat, dict(kind='punt'), (GREEN, BLACK, TEAL), 160, .03, 2.5, 1., 3.4),
    'boat_tender': (rowboat, dict(kind='tender'), (WHITE, GREY, ORANGE), 160, .06, 4., 2.5, 2.8),
    'narrow_trad': (narrowboat, {}, (GREEN, NAVY, RED), 300, .015, .8, .1, 4.5),
    'narrow_work': (narrowboat, dict(kind='work'), (NAVY, GREEN, OCHRE), 300, .01, .6, .1, 4.8),
    'narrow_hire': (narrowboat, dict(kind='hire'), (TEAL, RED, CREAM), 300, .015, .8, .1, 4.4),
    'fish_crabber': (fishing, {}, (BLUE, RED, GREEN, YELLOW), 320, .08, 4., 2., 3.6),
    'fish_trawler': (fishing, dict(kind='trawler'), (BLUE, RED, GREEN, TEAL), 420, .10, 3., 1.5, 4.6),
    'fish_beamer': (fishing, dict(kind='beamer'), (RED, NAVY, GREEN), 520, .10, 2.4, 1.1, 5.4),
    'yacht_sloop': (yacht, {}, (WHITE, NAVY, RED, TEAL, CREAM), 420, .06, 3.5, 1.4, 3.8),
    'yacht_ketch': (yacht, dict(kind='ketch'), (RED, GREEN, OCHRE), 420, .06, 2.6, 1.1, 4.6),
    'yacht_cruiser': (yacht, dict(kind='cruiser'), (WHITE, CREAM, NAVY), 320, .06, 3., 1.6, 3.6),
    'tug': (tug, {}, (RED, GREEN), 600, .07, 1.6, .8, 5.6),
    'dredger': (dredger, {}, (GREY, rgb(90, 110, 90)), 700, .05, .8, .4, 6.5),
    'pilot': (pilot, {}, (NAVY, BLACK), 420, .10, 3.6, 1.8, 3.8),
    'lifeboat': (lifeboat, {}, (ORANGE,), 420, .10, 3.6, 1.8, 3.8),
    'coaster': (coaster, {}, (GREEN, NAVY, rgb(84, 88, 92)), 800, .05, .9, .4, 6.2),
    'barge_lighter': (barge, {}, (BLACK, NAVY, rgb(100, 60, 44)), 360, .03, .9, .4, 5.4),
    'barge_hopper': (barge, dict(kind='hopper'), (BLACK, GREY), 360, .03, .9, .4, 5.4),
    'buoy_port': (buoy, {}, (WHITE,), 300, .16, 9., 9., 3.2), 'buoy_star': (buoy, dict(kind='star'), (WHITE,), 300, .16, 9., 9., 3.3),
    'buoy_card': (buoy, dict(kind='card'), (WHITE,), 300, .16, 9., 9., 3.4),
    'container_ship': (container_ship, {}, (STEEL_BLUE,), 900, .03, .15, .05, 9.),
    'ferry': (ferry, {}, (WHITE,), 900, .04, .4, .15, 8.),
    'paddle': (paddle, {}, (WHITE,), 700, .03, .6, .2, 6.5),
    'wreck_ribs': (wreck, {}, (WHITE,), 420, 0, 0, 0, 0), 'wreck_barge': (wreck, dict(kind='barge'), (WHITE,), 420, 0, 0, 0, 0),
    'dinghies': (dinghies, {}, (WHITE,), 220, 0, 0, 0, 0),
}
PROPS = {n: (model(b[0], n, key=n, ground=not b[4], reach=2.5 if n.startswith(('boat', 'yacht', 'narrow', 'fish_c')) else 5., **b[1]), b[3], None) for n, b in BOATS.items()}
