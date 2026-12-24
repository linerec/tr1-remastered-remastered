"""The railway: out of the hill, over the roofs on brick arches, across the river, round the park and into the terminus.

ROUTE is the main line's middle in blocks of the plan with the height of the rails in metres over the quays. Line measures
along it; spans() decides where arches, girders and the river bridge go; the builders below draw them in metres (kit.py).
Vehicles: x is the way they face, y from the rail, z to their right.
"""
import math

import numpy as np

from boats import BLACK, BOXES, CREAM, GREEN, GREY, NAVY, OCHRE, ORANGE, RED, TEAL, WHITE, YELLOW, CH, CL
from growth import smooth
from kit import Hole, arch, disc, model, rect, rgb

M = 434.
K = M/1024.
G, P = 'gloss', 'plating'
SOOT, BLUE_BRICK, STONE = ('brick_red', rgb(214, 196, 186)), 'brick_blue', ('sandstone', rgb(214, 208, 198))
IRONGREEN, IRONRED = rgb(48, 84, 66), rgb(122, 44, 36)

# u, v, height of the rails
ROUTE = [(296.0, 6, 9.0), (296.0, 26, 9.0), (296.8, 52, 9.1), (299.0, 84, 9.3), (302.5, 120, 9.5), (306.3, 158, 9.6), (309.2, 196, 9.7), (311.4, 222, 9.7), (312.6, 244, 9.6),
         (313.4, 266, 9.4), (316.4, 287, 9.1), (325.0, 306, 8.8), (334.6, 330, 8.3), (341.6, 352, 7.9), (345.2, 374, 7.5), (343.0, 394, 7.1), (334.6, 409.6, 6.7), (321.0, 419.6, 6.3),
         (306.0, 423.4, 6.0), (290.0, 422.8, 5.8), (276.0, 421.6, 5.7), (244.0, 419.4, 5.7)]
TUNNEL = 26.                                                # v of the portal
HALF = 4.55                                                 # half the width between the parapets
APART = 3.4                                                 # from track to track


class Line:
    """A path in the plan with heights: s in metres along it."""

    def __init__(self, pts, step=.4, ease=13):
        p = np.asarray(pts, float)
        q = smooth(p[:, :2], step)
        q = q[np.r_[True, np.linalg.norm(np.diff(q, axis=0), axis=1) > 1e-3]]
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
        for _ in range(3):                                  # even steps, and curves that ease in and out as rails must
            t = np.linspace(0, s[-1], int(s[-1]/step)+1)
            q = np.stack([np.interp(t, s, q[:, i]) for i in (0, 1)], 1)
            w = np.concatenate([2*q[:1]-q[ease:0:-1], q, 2*q[-1:]-q[-2:-ease-2:-1]])
            q = np.stack([np.convolve(w[:, i], np.ones(2*ease+1)/(2*ease+1), 'valid') for i in (0, 1)], 1)
            s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
        self.p = q
        self.s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]/K
        knots = [self.s[np.argmin(np.linalg.norm(q-c[:2], axis=1))] for c in p]
        h = np.interp(self.s, knots, p[:, 2])
        n = 50                                              # no kinks in the gradient
        self.h = np.convolve(np.pad(h, n, 'edge'), np.ones(2*n+1)/(2*n+1), 'valid')
        self.long = self.s[-1]

    def at(self, s, off=0.):
        """-> u, v, height; off: metres to the right of the way."""
        s = np.asarray(s, float)
        u, v = np.interp(s, self.s, self.p[:, 0]), np.interp(s, self.s, self.p[:, 1])
        if np.any(off):
            d = self.way(s)
            u, v = u+d[..., 1]*off*K, v-d[..., 0]*off*K
        return u, v, np.interp(s, self.s, self.h)

    def way(self, s):
        a, b = (np.stack([np.interp(q, self.s, self.p[:, 0]), np.interp(q, self.s, self.p[:, 1])], -1) for q in (np.asarray(s)-1.2, np.asarray(s)+1.2))
        d = b-a
        return d/np.maximum(np.linalg.norm(d, axis=-1, keepdims=True), 1e-9)

    def find(self, v, u=None):
        """The s where the line passes a v (the first time), or comes nearest to a point."""
        if u is not None:
            return float(self.s[np.argmin((self.p[:, 0]-u)**2+(self.p[:, 1]-v)**2)])
        return float(self.s[np.argmax(self.p[:, 1] >= v)])


# ---------------------------------------------------------------------------------------------------- the viaduct
TRADES = ['KEMP TYRES', 'ARCH 9 GARAGE', 'J. DOBB JOINER', 'MERE CYCLES', 'UPHOLSTERY', 'SCRAP METALS', 'PRINT WORKS', 'BOXING CLUB', 'PIANOS', 'STATION CARS', 'WELDING', 'COALS',
          'SIGNS & LETTERS', 'TILES', 'REHEARSALS', 'FURNITURE', 'BRASS FOUNDRY', 'ICE']


def viaduct(k, spans=()):
    """spans: dicts with x z of the two ends in metres, their heights (y: rails, g: ground), half widths l r, kind, and what fills the arch."""
    for i, s in enumerate(spans):
        a, b = np.array(s['a']), np.array(s['b'])
        d = b-a
        l = np.linalg.norm(d)
        turn = -math.degrees(math.atan2(d[1], d[0]))
        with k.at(a[0], 0, a[1], turn):
            dict(arch=arch_span, girder=girder_span, bow=bow_span)[s['kind']](k, l, s)
            if s['kind'] != 'bow':
                pier(k, 0., s['y0'], s['g0'], s, first=True)
        if i == len(spans)-1 or spans[i+1]['kind'] == 'bow':
            with k.at(b[0], 0, b[1], turn):
                pier(k, 0., s['y1'], s['g1'], s, first=False)


def pier(k, x, y, g, s, first):
    """Brick on a blue foot, a stone band where the arches spring, a pilaster up to a cap in the parapet."""
    l, r, big = s['l'], s['r'], s.get('big', False)
    w = 1.25 if big else .85
    top = y-.2
    low = max(g+1.8, min(y-1.3-s.get('rise', 4.4), top-1.2))
    k.box(x-w-.14, g-1.4, -l-.24, x+w+.14, min(g+.9, low-.3), r+.24, BLUE_BRICK, 'd')
    k.box(x-w, g+.7, -l-.1, x+w, low, r+.1, SOOT, 'du')
    k.box(x-w-.16, low-.34, -l-.26, x+w+.16, low, r+.26, STONE)
    for z, q in ((-l, -1), (r, 1)):
        o = .14 if not big else .3
        k.box(x-w*.8, low, min(z, z+q*o), x+w*.8, y+1.25, max(z, z+q*o), SOOT, 'd')
        k.box(x-w*.8-.1, y+1.25, min(z-q*.42, z+q*(o+.1)), x+w*.8+.1, y+1.5, max(z-q*.42, z+q*(o+.1)), STONE)
        if big and k.fine:
            k.box(x-w*.8, y+.0, min(z, z-q*.4), x+w*.8, y+1.3, max(z, z-q*.4), SOOT, 'd')
            k.lathe([(.5, y+1.5), (.42, y+1.75), (.5, y+1.95), (.18, y+2.3), (0, y+2.5)], 8, STONE, (x, 0, z))


def arch_span(k, l, s):
    y0, y1, a, b = s['y0'], s['y1'], .8, l-.8
    fill, side = s.get('fill', 0), s.get('side', 1)
    left, right = s['l'], s['r']
    g = min(s['g0'], s['g1'])
    crown = min(y0, y1)-1.25
    c = b-a
    rise = min(s.get('rise', 4.4), c*.5, max(crown-g-1.9, 1.2))
    spring = crown-rise
    n = 14 if k.fine else 6
    t = np.linspace(math.pi, 0, n+1)
    ax, ay = (a+b)/2+c/2*np.cos(t), spring+rise*np.sin(t)
    # the faces: outline of the spandrel
    q = [(0, spring)]+list(zip(ax, ay))+[(l, spring), (l, y1-.2), (0, y0-.2)]
    for z, w in ((right, 1), (-left, -1)):
        p = np.array([(x, y, z) for x, y in q])
        k.poly(p if w > 0 else p[::-1], SOOT)
        if k.fine:                                          # two rings of headers
            for e, o, m in ((.42, .05, SOOT), (.75, .02, BLUE_BRICK)):
                px, py = (a+b)/2+(c/2+e)*np.cos(t), spring+(rise+e)*np.sin(t)
                ring = np.stack([np.stack([ax, ay, 0*ax+z+w*o], 1), np.stack([px, py, 0*ax+z+w*o], 1)], 1)
                k.sheet(ring, m, flip=w > 0, smooth=False)
        k.sheet([[(0, y0-.2, z), (0, y0-.45, z+w*.18), (0, y0-.05, z+w*.18), (0, y0+.05, z)], [(l, y1-.2, z), (l, y1-.45, z+w*.18), (l, y1-.05, z+w*.18), (l, y1+.05, z)]], STONE, smooth=False,
                flip=w < 0)
        parapet(k, 0, l, y0, y1, z, w)
    g2 = np.stack([np.stack([ax, ay, 0*ax-left], 1), np.stack([ax, ay, 0*ax+right], 1)], 1)
    k.sheet(g2, SOOT, flip=False)
    k.poly([(0, y0-.32, right), (l, y1-.32, right), (l, y1-.32, -left), (0, y0-.32, -left)], 'gravel')
    if fill and fill != 6:                                  # 6: somebody works in there, rooms.py builds what is in it
        o = Hole([(a, g-.2), (b, g-.2)]+[(x, y) for x, y in zip(ax[::-1], ay[::-1])])
        with k.at(l/2, 0, 0, 0 if side > 0 else 180), k.at(-l/2, 0, 0):
            infill(k, o, (right if side > 0 else left)-.5, g, spring, crown, fill, s.get('text', ''))
        with k.at(l/2, 0, 0, 180 if side > 0 else 0), k.at(-l/2, 0, 0):
            k.ngon(o, (left if side > 0 else right)-.7, ('brick_stock', rgb(190, 176, 160)))
            if k.fine:
                k.glaze(arch(o.c[0], spring-.4, 1.6, 2.), (left if side > 0 else right)-.68, 0, 3, 4, (G, rgb(90, 96, 90)))


def parapet(k, x0, x1, y0, y1, z, w):
    """w: which way is out."""
    i = z-w*.36
    k.poly([(x0, y0-.35, z), (x1, y1-.35, z), (x1, y1+1.05, z), (x0, y0+1.05, z)][::w], SOOT)
    k.poly([(x0, y0-.35, i), (x1, y1-.35, i), (x1, y1+1.05, i), (x0, y0+1.05, i)][::-w], SOOT)
    a, b = sorted((z+w*.1, i-w*.08))
    q = [(a, 1.05), (b, 1.05), (b, 1.22), (a, 1.22)]
    k.sheet([[(x0, y0+h, zz) for zz, h in q+q[:1]], [(x1, y1+h, zz) for zz, h in q+q[:1]]], STONE, smooth=False, flip=True)


def infill(k, o, z, g, spring, crown, kind, text):
    """What people built into the arches. kind: 1 big doors, 2 a shop, 3 bricked up with a window, 4 a roller shutter, 5 dark and open."""
    c, w = o.c[0], o.w
    if kind == 5:
        k.ngon(o, z-6., (G, rgb(16, 15, 14)))
        return
    wall = {1: ('boards', rgb(56, 84, 74)), 2: ('boards', rgb(110, 40, 36)), 3: 'brick_stock', 4: ('brick_red', rgb(255, 255, 255))}[kind]
    k.ngon(o, z, wall)
    head = g+4.1
    if kind == 1:
        for s in (-1, 1):
            k.box(c+(s-1)*1.15+.03, g, z, c+(s+1)*1.15-.03, g+3.7, z+.09, ('planks', rgb(255, 255, 255)), 'b')
            for y in (.5, 1.9, 3.3) if k.fine else ():
                k.box(c+(s-1)*1.15+.03, g+y, z+.09, c+(s+1)*1.15-.03, g+y+.18, z+.14, ('planks', rgb(200, 200, 200)), 'b')
        k.box(c-2.5, g+3.7, z, c+2.5, g+3.95, z+.16, 'planks', 'b')
        fan = arch(c, head+.25, w*.62, max(1.2, crown-head-.9))
        k.glaze(fan, z+.02, 0, 6, 2, (G, CREAM))
    elif kind == 2:
        for x in (-2.7, 1.):
            k.glaze(rect(c+x+.85, g+.7, 1.7*1.6, 2.6), z+.04, 0, 3, 1, (G, CREAM), glass='shop')
        k.box(c-.72+.0, g, z, c-.72+1., g+2.3, z+.07, (G, CREAM), 'b')
        k.poly([(c-.62, g+.9, z+.08), (c+.18, g+.9, z+.08), (c+.18, g+2.1, z+.08), (c-.62, g+2.1, z+.08)], 'glass', uv=[(-7, 0)]*4)
    elif kind == 3:
        k.glaze(arch(c-1.6, g+1.1, 2.6, 2.9, .5), z+.02, 0, 5, 4, (G, rgb(70, 78, 76)), sill=STONE)
        k.box(c+1.4, g, z, c+2.5, g+2.2, z+.07, (G, NAVY), 'b')
    else:
        k.box(c-2.3, g, z, c+2.3, g+3.6, z+.06, ('corrugated', (rgb(120, 140, 150), rgb(170, 90, 60), rgb(90, 120, 90))[len(text) % 3]), 'b')
        k.box(c-2.45, g+3.6, z, c+2.45, g+3.95, z+.3, 'steel', 'b')
    if text and kind != 3:
        y = head+.0
        k.box(c-2.9, y, z, c+2.9, y+.85, z+.12, (G, (NAVY, rgb(110, 36, 30), GREEN, rgb(30, 30, 34), OCHRE)[len(text) % 5]), 'b')
        k.letters(text, c, y+.2, z+.1, .45, (G, CREAM), wide=5.3, deep=.02)
        k.tube([(c, y+1.0, z), (c, y+1.25, z+.5), (c, y+1.15, z+.8)], .03, 'steel', 5 if k.fine else 3)
        k.lathe([(.22, y+.98), (.05, y+1.18)], 8 if k.fine else 4, (G, GREEN), (c, 0, z+.8))
        k.poly([(c-.12, y+.99, z+.68), (c-.12, y+.99, z+.92), (c+.12, y+.99, z+.92), (c+.12, y+.99, z+.68)][::-1], 'lamp', n=(0, -1, 0))


def girder_span(k, l, s):
    """Riveted plate girders over a street."""
    y0, y1, left, right = s['y0'], s['y1'], s['l'], s['r']
    m = (P, s.get('paint', IRONGREEN))

    def y(x):
        return y0+(y1-y0)*x/l
    for z, w in ((right, 1), (-left, -1)):
        for a, b, d0, d1 in ((-1.5, 1.25, z-.12, z+.12), (1.2, 1.32, z-.34, z+.34), (-1.6, -1.45, z-.34, z+.34)):
            q = [(d0, a), (d1, a), (d1, b), (d0, b), (d0, a)]
            k.sheet([[(-.5, y(-.5)+h, zz) for zz, h in q], [(l+.5, y(l+.5)+h, zz) for zz, h in q]], m, smooth=False, flip=True)
        n = max(2, int(l/1.5))
        x = np.linspace(.2, l-.2, n+1)
        if k.fine:
            k.bars(np.stack([x, y(x)-1.45, 0*x+z], 1), np.stack([x, y(x)+1.2, 0*x+z], 1), .1, m, .52, up=(0, 0, 1))
        if s.get('text') and l > 9:
            with k.at(l/2, y(l/2), z+w*.12, 0 if w > 0 else 180):
                k.letters(s['text'], 0, -.55, .02, .95, (G, CREAM), wide=l-3, deep=.02)
    n = max(2, int(l/(2.2 if k.fine else 5.)))
    x = np.linspace(0, l, n+1)
    o = np.ones(n+1)
    k.boxes(np.stack([x-.14, y(x)-1.25, -o*left, x+.14, y(x)-.55, o*right], 1), m, 'u')
    k.poly([(0, y0-.55, -left), (l, y1-.55, -left), (l, y1-.55, right), (0, y0-.55, right)], m)
    k.poly([(0, y0-.32, right), (l, y1-.32, right), (l, y1-.32, -left), (0, y0-.32, -left)], 'gravel')
    for x, z in s.get('posts', ()):                         # iron columns at the kerb
        k.column(x, z, min(s['g0'], s['g1'])-.3, y(x)-1.55, .3, m)


def bow_span(k, l, s):
    """One bowstring of the river bridge: two arched trusses with the trains between them."""
    y = min(s['y0'], s['y1'])
    m, w = (P, IRONRED), HALF+.75
    n = 9 if k.fine else 6
    x = np.linspace(0, l, n+1)
    top = y+1.1+8.6*(1-((x-l/2)/(l/2))**2)
    fx = np.linspace(0, l, 21 if k.fine else 9)
    ft = y+1.1+8.6*(1-((fx-l/2)/(l/2))**2)
    for z in (-w, w):
        k.box(-.6, y-1.7, z-.4, l+.6, y-.4, z+.4, m)
        k.line(np.stack([fx, ft, 0*fx+z], 1), .8, m, .7, up=(0, 0, 1))
        if k.fine:
            for d in (-.42, .42):
                k.line(np.stack([fx, ft+.36, 0*fx+z+d], 1), .16, m, .1, up=(0, 0, 1))
        for i in range(1, n):
            k.bars([(x[i], y-.4, z)], [(x[i], top[i], z)], .34, m, .42, up=(0, 0, 1))
        a, b = [], []
        for i in range(n):
            if 0 < i < n-1:
                a += [(x[i], y-.4, z), (x[i], top[i], z)]
                b += [(x[i+1], top[i+1], z), (x[i+1], y-.4, z)]
        k.bars(a, b, .16, m, .24, up=(0, 0, 1))
        k.rail([(0, y-.2, z*.9), (l, y-.2, z*.9)], 1.1, (G, IRONRED), 2.4, 3)
    for i in range(2, n-1):                                 # over the trains
        if top[i] > y+5.6:
            k.bars([(x[i], top[i]-.1, -w)], [(x[i], top[i]-.1, w)], .42, m)
            if i < n-2:
                k.bars([(x[i], top[i], -w), (x[i], top[i], w)], [(x[i+1], top[i+1], w), (x[i+1], top[i+1], -w)], .16, m)
    c = np.linspace(0, l, int(l/(2.4 if k.fine else 6.))+1)
    o = np.ones(len(c))
    k.boxes(np.stack([c-.16, o*(y-1.6), -o*w, c+.16, o*(y-.6), o*w], 1), m, 'u')
    k.poly([(0, y-.6, -w), (l, y-.6, -w), (l, y-.6, w), (0, y-.6, w)], m)
    k.poly([(0, y-.32, w), (l, y-.32, w), (l, y-.32, -w), (0, y-.32, -w)], 'gravel')


def river_pier(k, y=9.7, low=-12.):
    """Rough stone with pointed ends to the stream and a little castle on either side of the line. x along the line."""
    w = HALF+2.6
    ring = [(-1.9, w), (-1.2, w+2.4), (0, w+3.4), (1.2, w+2.4), (1.9, w), (1.9, -w), (1.2, -w-2.4), (0, -w-3.4), (-1.2, -w-2.4), (-1.9, -w)]
    k.sweep(ring, [(.7, low), (.5, -4.4), (.2, -4.), (0, y-3.4), (.35, y-3.1), (.35, y-2.4), (0, y-2.3), (0, y-1.7)], 'rustic')
    k.slab(ring, y-1.7, 'granite')
    towers(k, y, w+.6)


def towers(k, y, w):
    for s in (-1, 1):
        with k.at(0, y-1.8, s*w):
            n = 8
            a = (np.arange(n)+.5)*2*math.pi/n
            r = np.stack([1.65*np.cos(a), 1.65*np.sin(a)], 1)
            k.sweep(r, [(0, 0), (0, 6.4), (.3, 6.8), (.3, 7.1), (.12, 7.1)], ('sandstone', rgb(255, 255, 255)))
            for i in range(8):
                with k.at(0, 0, 0, i*45+0.):
                    k.box(-.38, 7.1, 1.4, .38, 7.8, 1.85, ('sandstone', rgb(255, 255, 255)), 'd')
                    if i % 2 == 0:
                        k.ngon(arch(0, 3.4, .32, 1.7), 1.53, (G, BLACK))
            k.slab(r, 7.05, 'slate')
            k.lathe([(1.2, 7.05), (0.04, 9.6)], 8, 'copper')


def track(k, pts=(), slab=False):
    """Rails and sleepers along points (x, y, z), y the top of the rails."""
    p = np.asarray(pts, float)
    d = np.gradient(p, axis=0)
    d[:, 1] = 0
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    n = np.stack([-d[:, 2], 0*d[:, 0], d[:, 0]], 1)
    for s in (-.72, .72):
        c = p+n*s
        if k.fine:
            q = [(-.035, 0), (.035, 0), (.035, -.13), (.07, -.15), (-.07, -.15), (-.035, -.13), (-.035, 0)]
            g = np.stack([c+n*a+(0, b, 0) for a, b in q], 1)
            k.sheet(g[:, :2], 'steel', flip=True, smooth=False)
            k.sheet(g[:, 1:], 'rust', flip=True, smooth=False)
        else:
            k.sheet(np.stack([c-n*.06, c+n*.06], 1), 'steel', flip=True, smooth=False)
    if not k.fine or slab:
        return
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    at = np.arange(.3, s[-1], .72)
    c = np.stack([np.interp(at, s, p[:, i]) for i in range(3)], 1)
    dd = np.stack([np.interp(at, s, d[:, i]) for i in range(3)], 1)
    nn = np.stack([-dd[:, 2], 0*at, dd[:, 0]], 1)
    k.bars(c-nn*1.25-(0, .24, 0), c+nn*1.25-(0, .24, 0), .25, 'planks', .16)
    r = np.random.default_rng(5)                            # ballast heaped between
    e = np.stack([p-n*1.75-(0, .3, 0), p-n*1.45-(0, .2, 0), p+n*1.45-(0, .2, 0), p+n*1.75-(0, .3, 0)], 1)
    e[..., 1] += r.normal(0, .012, e.shape[:2])
    k.sheet(e, 'gravel', flip=True, smooth=False)


def tunnel(k, land=(), high=10.5, wide=32., deep=58.):
    """Barrow Knoll and the mouth under it. z points out along the line, y from the rails; land: how far it lies below at a grid."""
    g = np.asarray(land, float)                             # [ix, iz] over x -wide..wide, z -deep..0
    nx, nz = g.shape
    x, z = np.meshgrid(np.linspace(-wide, wide, nx), np.linspace(-deep, 0, nz), indexing='ij')
    f = np.clip(1-(x/wide)**2, 0, 1)**1.35*np.clip(1-((z+20)/(deep-20))**2*(z < -20), 0, 1)**1.2
    y = g+(high-g)*f+(-.3)*(f < .02)
    r = np.random.default_rng(3)
    y = y+r.normal(0, .16, y.shape)*(f > .05)*(z < -.5)
    step = 1 if k.fine else 2
    k.sheet(np.stack([x, y, z], -1)[::step, ::step], 'grass', flip=True)
    top = [(a, b+.55) for a, b in zip(x[:, -1], y[:, -1])]
    foot = float(g[:, -1].min())-1.
    mouth = Hole([(-4.2, -.4), (4.2, -.4)]+[(4.45*math.cos(a), 2.3+4.1*math.sin(a)) for a in np.linspace(0, math.pi, 17)])
    k.plate([(-wide, foot), (wide, foot)]+top[::-1], [mouth], -.9, 0, ('rustic', rgb(230, 220, 206)), edge=False, open_=True, reveal=SOOT)
    k.around(mouth, .85, 0, .28, STONE, -.4)
    k.sheet([[(a, b, .22), (a, b+.0, -.9)] for a, b in top], STONE, flip=False, smooth=False)
    k.sheet([[(a, b-.5, .22), (a, b, .22)] for a, b in top], STONE, flip=False, smooth=False)
    k.box(-.55, 6.5, .2, .55, 7.9, .75, STONE, bevel=.06)
    for s in (-1, 1):                                       # two stout turrets
        with k.at(s*7., 0, .4):
            t = float(np.interp(s*7., x[:, -1], y[:, -1]))
            n = 16 if k.fine else 8
            k.lathe([(2., foot), (2., foot+1.2), (1.7, foot+1.5), (1.7, t+1.6), (2.05, t+2.1), (2.05, t+2.5)], n, ('rustic', rgb(230, 220, 206)), cap=False)
            k.lathe([(2.05, t+2.5), (0, t+2.51)], n, 'slate')
            for i in range(8):
                with k.at(0, t+2.5, 0, i*45):
                    k.box(-.42, 0, 1.6, .42, .8, 2.06, ('rustic', rgb(230, 220, 206)), 'd')
            for i in range(3):
                k.box(-.12, 1.5+i*2.6, 1.6, .12, 2.9+i*2.6, 1.76, (G, BLACK))
    with k.at(0, float(np.interp(0, x[:, -1], y[:, -1]))-1.5, .22):
        k.box(-2.7, -.1, 0, 2.7, 1.15, .14, STONE)
        k.letters('KM 1868', 0, .15, .1, .75, (G, rgb(80, 72, 60)), deep=.03)
    a = np.linspace(0, math.pi, 13 if k.fine else 7)        # the bore, dark after a few metres
    ring = [(4.2, -.4)]+[(4.45*math.cos(q), 2.3+4.1*math.sin(q)) for q in a]+[(-4.2, -.4)]
    k.sheet([[(px, py, zz) for px, py in ring] for zz in (-.9, -12., -30.)], ('brick_blue', rgb(120, 112, 108)), flip=True, ao=np.array([[.8]*len(ring), [.25]*len(ring), [.05]*len(ring)]))
    k.poly([(px, py, -30.) for px, py in ring], (G, rgb(3, 3, 4)))
    k.poly([(-4.2, -.35, 0), (4.2, -.35, 0), (4.2, -.35, -30.), (-4.2, -.35, -30.)], 'gravel')


# ---------------------------------------------------------------------------------------------------- beside the line
def signal(k, arms=1, clear=False, high=7.4):
    """A semaphore on a lattice post; z faces the driver."""
    white = (G, WHITE)
    k.mast(.42, .3, high, 7 if k.fine else 3, .06, white)
    k.box(-.4, -.6, -.4, .4, .1, .4, 'concrete')
    k.lathe([(.2, high), (.06, high+.5), (.12, high+.62), (0, high+1.1)], 8, (G, RED), cap=False)
    for i in range(arms):
        y = high-.5-1.6*i
        with k.at(-.1, y, .2, 0, 0, -45 if clear and i == 0 else 0):
            k.box(-1.35, -.16, 0, .1, .16, .05, (G, RED if i == 0 else YELLOW))
            k.box(-1.1, -.16, .05, -.92, .16, .07, (G, WHITE if i == 0 else BLACK))
            k.ngon(disc(.22, .0, .13, 8), .04, ('lamp', rgb(255, 40, 24) if not clear else rgb(60, 255, 130)))
            k.box(.05, -.2, -.02, .4, .2, .03, (G, BLACK))
    k.line([(.3, 0, -.2), (.3, high-.4, -.2)], .05, 'steel')
    for i in range(int(high/.3) if k.fine else 0):
        k.box(.28, .3*i, -.35, .32, .3*i+.03, 0, 'steel')


def signal_box(k):
    """Brick below, a lantern of windows above, stairs up the side, KINGSMERE EAST on a board."""
    w, d, h = 9., 4., 3.
    k.box(-w/2, -3.4, -d/2, w/2, 0, d/2, SOOT, 'du')
    k.box(-w/2-.1, 0, -d/2-.1, w/2+.1, .18, d/2+.1, STONE)
    m = ('boards', CREAM)
    for t, l, dd in ((0, w, d), (90, d, w), (180, w, d), (270, d, w)):
        with k.at(0, .18, 0, t):
            n = int(l/1.0)
            hs = [rect(-l/2+l*(i+.5)/n, .9, l/n-.08, 1.6) for i in range(n)]
            k.wall(-l/2, 0, l/2, h, dd/2, m, hs if t != 180 else [], .1)
            for o in hs if t != 180 else ():
                k.glaze(o, dd/2, .05, 2, 3, (G, WHITE), .035, rim=.04)
    k.gable(-w/2, w/2, -d/2, d/2, h+.18, 1.5, 'slate', .5, m, hip0=1.2, hip1=1.2)
    k.box(2.4, h+.8, -.4, 3., h+2.9, .3, SOOT)
    with k.at(0, 0, d/2):
        k.box(-3., -.9, 0, 3., -.2, .1, (G, NAVY))
        k.letters('KINGSMERE EAST', 0, -.75, .08, .42, (G, WHITE), wide=5.6, deep=.02)
    k.steps(w/2+.1, w/2+1.2, d/2+.6, -3.4, .1, 'planks', .27, 14)
    k.rail([(w/2+1.2, -3.4, d/2+.6), (w/2+1.2, .1, d/2-3.2)], 1., (G, WHITE), 1.2, 2)


def buffer_stop(k):
    """Two bent rails and a red beam. The train comes from -x."""
    for z in (-.72, .72):
        k.line([(1.6, 0, z), (0, 1.1, z), (-.1, 1.1, z)], .14, 'rust')
        k.line([(-1., 0, z), (0, 1.05, z)], .14, 'rust')
    k.box(-.25, .85, -1.3, .1, 1.3, 1.3, (G, RED))
    for z in (-.86, .86):
        with k.at(-.25, 1.07, z, -90):
            k.ngon(disc(0, 0, .22, 12), .12, 'steel')
    k.box(-.1, 1.35, -.12, .05, 1.65, .12, ('lamp', rgb(255, 40, 24)))


def goods_shed(k):
    """The goods shed: brick, a track in at one end, hoods over the cart doors, KINGSMERE GOODS in white brick letters."""
    L, W, H = 34., 13., 6.4
    for s in (0, 180):
        with k.at(0, 0, 0, s):
            hs = [arch(-L/2+3.4+i*6.8, 0, 3.6, 3.7, .6) if i % 2 == s // 180 else arch(-L/2+3.4+i*6.8, 1.6, 2.6, 2.8) for i in range(5)]
            k.wall(-L/2, 0, L/2, H, W/2, SOOT, hs, .4)
            for i, o in enumerate(hs):
                k.around(o, .36, W/2, .07, BLUE_BRICK, 0. if i % 2 == s//180 else None)
                if i % 2 == s//180:
                    k.rect(o.lo[0], 0, o.hi[0], o.hi[1], W/2-.38, 'planks')
                    k.poly([(o.lo[0]-.6, 4.3, W/2+1.8), (o.hi[0]+.6, 4.3, W/2+1.8), (o.hi[0]+.6, 5., W/2), (o.lo[0]-.6, 5., W/2)], 'slate')
                else:
                    k.glaze(o, W/2, .3, 5, 4, (G, rgb(90, 96, 90)), sill=STONE)
                k.box(o.c[0]+3.1, 0, W/2, o.c[0]+3.7, H-.6, W/2+.14, SOOT, 'b') if i < 4 else None
            k.sweep([(-L/2, W/2), (L/2, W/2)], [(0, H-.6), (.16, H-.5), (.16, H-.2), (.3, H-.1), (.3, H)], STONE, closed=False)
        with k.at(L/2 if s == 0 else -L/2, 0, 0, 90+s):
            o = arch(0, 0, 4.6, 5.4)
            k.wall(-W/2, 0, W/2, H, 0, SOOT, [o], .4, open_=True)
            k.around(o, .4, 0, .08, BLUE_BRICK, 0.)
            k.rect(-2.3, 0, 2.3, 5.4, -4., (G, rgb(14, 13, 12)))
    k.gable(-L/2, L/2, -W/2, W/2, H, 3.6, 'slate', .3, SOOT)
    for s in (1, -1):
        with k.at(0, 0, 0, 0 if s > 0 else 180):
            k.letters('KINGSMERE GOODS', 0, 5.15, W/2, .7, (G, CREAM), deep=.03)
    k.box(-L/2+3, H+3., -.8, L/2-3, H+4.2, .8, 'planks', 'd')
    k.gable(-L/2+3, L/2-3, -.8, .8, H+4.2, .5, 'slate', .2, 'planks')


# ---------------------------------------------------------------------------------------------------- what runs on it
CAR = 2.74                                                  # width of a body


def skin(k, x0, x1, m, low=.9, roof=3.72, shoulder=3.1, w=CAR, rm=None, bands=()):
    """A coach body: a waisted side and a round roof, painted in bands [(material, top)]."""
    s = w/2
    side = [(s-.10, low), (s, low+.45), (s, 2.1), (s-.06, shoulder)]
    n = 7 if k.fine else 3
    top = [(math.cos(t)*(s-.06), shoulder+(roof-shoulder)*math.sin(t)) for t in np.linspace(0, math.pi/2, n+1)[1:]]
    cuts = [low]+[b for _, b in bands]
    ms = [q for q, _ in bands] or [m]
    if not bands:
        cuts = [low, shoulder]
    z = np.interp
    sy, sz = [p[1] for p in side], [p[0] for p in side]
    for q, a, b in zip(ms, cuts[:-1], cuts[1:]):
        ys = np.unique(np.r_[a, [y for y in sy if a < y < b], b])
        g = np.array([[(x, y, z(y, sy, sz)) for y in ys] for x in (x0, x1)])
        k.sheet(g, q, smooth=False)
        k.sheet(g*(1, 1, -1), q, flip=True, smooth=False)
    g = np.array([[(x, y, zz) for zz, y in [(s-.06, shoulder)]+top+[(-zz, y) for zz, y in top[::-1][1:]]+[(-s+.06, shoulder)]] for x in (x0, x1)])
    k.sheet(g, rm or (P, GREY), weld=True)
    return side, top


def end(k, x, m, way, low=.9, roof=3.72, shoulder=3.1, w=CAR):
    """The flat end of a body."""
    s = w/2
    t = np.linspace(0, math.pi, 9)
    o = [(s-.10, low), (s, low+.45), (s, 2.1)]+[((s-.06)*math.cos(q), shoulder+(roof-shoulder)*math.sin(q)) for q in t]+[(-s, 2.1), (-s, low+.45), (-s+.10, low)]
    p = [(x, y, zz) for zz, y in o]
    k.poly(p[::-1] if way > 0 else p, m)


def side_glass(k, xs, y0, y1, wide, z=CAR/2, frame='alu', doors=()):
    """Windows and doors along both sides."""
    for s in (1, -1):
        with k.at(0, 0, 0, 0 if s > 0 else 180):
            for x in xs:
                o = rect(x*s, y0, wide, y1-y0)
                k.glaze(o, z+.012, 0, 1, 1, rim=0)
                if k.fine:
                    k.around(o, .05, z, .02, frame)
            for x, m in doors:
                k.box(x*s-.62, 1.0, z, x*s+.62, 3.0, z+.02, m, 'b')
                for d in (-.3, .3):
                    k.glaze(rect(x*s+d, 1.75, .42, 1.0), z+.03, 0, 1, 1, rim=0)
                if k.fine:
                    k.box(x*s-.01, 1.0, z+.02, x*s+.01, 3.0, z+.03, 'rubber', 'b')


def under(k, x0, x1, r=None):
    """Boxes and tanks between the bogies."""
    k.box(x0, .55, -1.05, (x0*2+x1)/3, .95, 1.05, (P, rgb(44, 44, 46)))
    k.box((x0+x1*2)/3, .5, -1.1, x1, .95, 1.1, (P, rgb(40, 42, 44)))
    k.tube([((x0*2+x1)/3+.2, .72, .7), ((x0+x1*2)/3-.2, .72, .7)], .2, (P, rgb(52, 52, 54)), 8 if k.fine else 4)


def dmu(k, cab=True):
    """A car of the Coastway sets of 1986, 19 m: grey over teal with an orange line. cab: a driving end at +x."""
    L = 18.8
    teal, grey, orange = (P, TEAL), (P, rgb(206, 208, 202)), (G, ORANGE)
    x1 = L/2-(1.1 if cab else 0)
    skin(k, -L/2, x1, teal, bands=[((P, rgb(52, 56, 60)), 1.05), (teal, 1.62), (orange, 1.74), (grey, 3.1)], rm=(P, rgb(120, 124, 126)))
    end(k, -L/2, (P, rgb(60, 62, 64)), -1)
    doors = [(-L*.27, orange), (L*.27, orange)]
    side_glass(k, [x for x in np.arange(-L/2+1.35, x1-.6, 1.62) if all(abs(x-d) > 1.35 for d, _ in doors)], 1.95, 2.85, 1.34, doors=doors)
    k.box(-L/2-.22, 1.0, -.55, -L/2, 3.2, .55, 'rubber')
    if cab:                                                 # a raked face: black visor, yellow nose
        s = CAR/2
        low = [(x1, 1.05, s), (L/2, 1.05, s*.86), (L/2, 1.05, -s*.86), (x1, 1.05, -s)]
        mid = [(x1, 2.0, s), (L/2-.05, 2.0, s*.86), (L/2-.05, 2.0, -s*.86), (x1, 2.0, -s)]
        up = [(x1, 3.1, s-.06), (L/2-.62, 3.12, s*.74), (L/2-.62, 3.12, -s*.74), (x1, 3.1, -s+.06)]
        roof = [(x1, 3.72, 0), (L/2-1.0, 3.60, 0)]
        yellow, black = (P, rgb(238, 190, 40)), (G, rgb(22, 24, 28))
        for a, b, m in ((low, mid, yellow), (mid, up, black)):
            for i in range(3):
                k.poly([a[i], a[i+1], b[i+1], b[i]], m)
        k.poly([up[0], up[1], roof[1], roof[0]], (P, rgb(120, 124, 126)))
        k.poly([up[1], up[2], roof[1]], (P, rgb(120, 124, 126)))
        k.poly([up[2], up[3], roof[0], roof[1]], (P, rgb(120, 124, 126)))
        k.poly([(L/2-.1, 2.1, .98), (L/2-.1, 2.1, .06), (L/2-.55, 2.98, .06), (L/2-.55, 2.98, .9)], 'glass', uv=[(-7, 0)]*4)
        k.poly([(L/2-.1, 2.1, -.06), (L/2-.1, 2.1, -.98), (L/2-.55, 2.98, -.9), (L/2-.55, 2.98, -.06)], 'glass', uv=[(-7, 0)]*4)
        for z in (-.82, .82):
            k.box(L/2-.02, 1.35, z-.2, L/2+.03, 1.62, z+.2, ('lamp', rgb(255, 250, 226)))
            k.box(L/2-.02, 1.66, z-.12, L/2+.03, 1.78, z+.12, ('lamp', rgb(255, 30, 20)))
        k.box(L/2-.55, 2.98, -.5, L/2-.42, 3.2, .5, ('lamp', rgb(255, 190, 60)))
        k.box(L/2-.7, .35, -1.2, L/2+.02, 1.05, 1.2, (P, rgb(40, 42, 44)), bevel=.12)
        k.box(L/2, .85, -.2, L/2+.35, 1.12, .2, 'steel')
    under(k, -L*.2, L*.2)
    for x in (-L*.12, L*.2) if k.fine else ():
        k.box(x-.7, 3.62, -.45, x+.7, 3.86, .45, (P, rgb(96, 100, 102)))


def bogie(k, base=2.4, r=.42):
    """Two axles, side frames, springs. The origin on the rail between the wheels' middle."""
    dark = (P, rgb(46, 44, 42))
    n = 16 if k.fine else 8
    for x in (-base/2, base/2):
        for s in (-1, 1):
            with k.at(x, r, s*.70, 0 if s > 0 else 180, 90):
                k.lathe([(r*1.06, -.08), (r*1.06, -.04), (r, -.03), (r, .06), (r*.82, .07), (r*.3, .03), (0, .04)], n, 'steel')
        k.tube([(x, r, -.72), (x, r, .72)], .08, dark, 6 if k.fine else 4)
    for s in (-1, 1):
        k.box(-base/2-.45, r+.02, s*.98-.09, base/2+.45, r+.24, s*.98+.09, dark)
        for x in (-base/2, base/2):
            k.box(x-.17, r-.2, s*.98-.12, x+.17, r+.22, s*.98+.14, (P, rgb(70, 66, 60)))
        if k.fine:
            k.lathe([(.16, r+.1), (.16, r+.5)], 8, 'steel', (0, 0, s*.98))
    k.box(-.35, r, -.95, .35, r+.3, .95, dark)


def loco(k):
    """A diesel of her own class, 17 m, two noses: the thing's tint below, cream above, KINGSMERE plates."""
    L, w = 16.8, 2.78
    dark, cream, yellow = (P, rgb(40, 42, 44)), (P, CREAM), (P, rgb(236, 186, 36))
    a = L/2-2.3
    skin(k, -a, a, P, low=.95, roof=3.86, shoulder=3.2, w=w, bands=[(P, 2.0), (cream, 2.16), (P, 3.2)], rm=(P, rgb(96, 98, 98)))
    for t in (0, 180):
        with k.at(0, 0, 0, t):
            s = w/2
            n0 = [(a, .95, s-.1), (L/2-.3, .95, s*.80), (L/2-.3, .95, -s*.80), (a, .95, -s+.1)]
            n1 = [(a, 2.35, s), (L/2-.12, 2.2, s*.72), (L/2-.12, 2.2, -s*.72), (a, 2.35, -s)]
            c1 = [(a, 3.25, s-.06), (L/2-1.35, 3.25, s*.72), (L/2-1.35, 3.25, -s*.72), (a, 3.25, -s+.06)]
            c0 = [(a, 2.35, s), (L/2-1.05, 2.33, s*.8), (L/2-1.05, 2.33, -s*.8), (a, 2.35, -s)]
            for p, q, m in ((n0, n1, P), (c0, c1, cream)):
                for i in (0, 2):
                    k.poly([p[i], p[i+1], q[i+1], q[i]], m)
            k.poly([n0[1], n0[2], n1[2], n1[1]], yellow)
            k.poly([n1[0], n1[1], n1[2], n1[3]], P)
            k.poly([c1[0], c1[1], (L/2-1.7, 3.8, 0), (a, 3.86, 0)], (P, rgb(96, 98, 98)))
            k.poly([c1[1], c1[2], (L/2-1.7, 3.8, 0)], (P, rgb(96, 98, 98)))
            k.poly([c1[2], c1[3], (a, 3.86, 0), (L/2-1.7, 3.8, 0)], (P, rgb(96, 98, 98)))
            k.poly([c0[1], c0[2], c1[2], c1[1]], cream)
            for z0, z1 in ((.95, .08), (-.08, -.95)):
                k.poly([(L/2-1.03, 2.46, z0), (L/2-1.03, 2.46, z1), (L/2-1.3, 3.14, z1*.96), (L/2-1.3, 3.14, z0*.96)], 'glass', uv=[(-7, 0)]*4)
            for zz in (1, -1):
                q = [(a+.1, 2.5, zz*(s-.005)), (L/2-1.35, 2.5, zz*(s*.86)), (L/2-1.5, 3.1, zz*(s*.80)), (a+.1, 3.1, zz*(s-.04))]
                k.poly(q if zz > 0 else q[::-1], 'glass', uv=[(-7, 0)]*4)
                k.box(L/2-.2, 1.2, zz*.75-.17, L/2-.08, 1.54, zz*.75+.17, ('lamp', rgb(255, 250, 226)))
                k.box(L/2-.2, 1.6, zz*.75-.1, L/2-.09, 1.76, zz*.75+.1, ('lamp', rgb(255, 30, 20)))
                with k.at(L/2-.3, 1.06, zz*.87, 90):
                    k.box(-.12, -.12, 0, .12, .12, .5, dark)
                    k.ngon(disc(0, 0, .25, 12), .52, 'steel')
            k.box(L/2-.35, .3, -1.25, L/2-.2, .95, 1.25, dark)
            k.box(L/2-.16, 1.62, -.4, L/2-.07, 1.95, .4, ('lamp', rgb(255, 236, 190)))
            with k.at(0, 0, w/2):
                for x in (-3.4, -1.6, .2, 2.) if k.fine else (-.6,):          # grilles
                    k.box(x-.7, 2.3, 0, x+.7, 3.0, .02, 'corrugated', 'b')
                k.box(-a+.6, 1.35, 0, -a+3.2, 1.66, .02, (G, RED), 'b')
                k.letters('KINGSMERE', -a+1.9, 1.41, 0, .2, 'chrome', wide=2.4, deep=.03)
    k.box(-2.6, .42, -1.2, 2.6, .98, 1.2, dark, bevel=.15)
    for x in (-4., -1.4, 1.6):
        k.lathe([(.55, 3.8), (.55, 3.98), (.46, 3.98), (0, 3.9)], 12 if k.fine else 6, dark, (x, 0, 0))


def coach(k):
    """A bogie coach of the sixties, 18.6 m, the thing's tint below the waist and cream above."""
    L = 18.6
    cream = (P, CREAM)
    skin(k, -L/2, L/2, P, bands=[(P, 1.78), (('gloss', rgb(214, 176, 70)), 1.83), (cream, 3.0), (P, 3.1)], rm=(P, rgb(110, 110, 106)))
    for s in (-1, 1):
        end(k, s*L/2, (P, rgb(56, 48, 44)), s)
        k.box(min(s*L/2, s*(L/2+.3)), .95, -.6, max(s*L/2, s*(L/2+.3)), 3.3, .6, 'rubber')
    doors = [(-L/2+.95, cream), (L/2-.95, cream)]
    side_glass(k, np.linspace(-L/2+2.7, L/2-2.7, 8), 1.93, 2.82, 1.24, frame='chrome', doors=doors)
    under(k, -L*.18, L*.16)
    x = np.linspace(-L/2+2., L/2-2., 7 if k.fine else 0)
    k.boxes(np.stack([x-.2, 0*x+3.66, 0*x-.2, x+.2, 0*x+3.82, 0*x+.2], 1), (P, rgb(90, 90, 88)))


def shunter(k):
    """The dock's little diesel: a long bonnet, a cab, coupling rods. Wasp stripes at both ends."""
    m, dark = (P, rgb(228, 170, 40)), (P, rgb(40, 42, 44))
    k.box(-3.9, .85, -1.25, 3.9, 1.2, 1.25, dark)
    k.box(-.9, 1.2, -.8, 3.6, 2.7, .8, m, 'd', bevel=.14)
    k.box(-3.1, 1.2, -1.25, -.9, 3.3, 1.25, m, 'd')
    t = np.linspace(0, math.pi, 7)
    k.sheet([np.stack([0*t+x, 3.3+.3*np.sin(t), 1.32*np.cos(t)], 1) for x in (-3.25, -.75)], dark, two=True)
    for x in (-3.1, -.9):
        q = np.stack([0*t+x, 3.29+.28*np.sin(t), 1.25*np.cos(t)], 1)
        k.poly(q if x < -2 else q[::-1], m)
    for s in (-1, 1):
        with k.at(-2., 0, s*1.25, 0 if s > 0 else 180):
            k.poly([(-.8, 2.2, .02), (.8, 2.2, .02), (.8, 3.05, .02), (-.8, 3.05, .02)], 'glass', uv=[(-7, 0)]*4)
        for x in (-1.7, 0, 1.7):
            with k.at(x, .52, s*.72, 0 if s > 0 else 180, 90):
                k.lathe([(.56, -.08), (.56, -.04), (.52, -.03), (.52, .06), (0, .07)], 16 if k.fine else 8, 'steel')
        k.box(-1.8, .42, s*.95-.05, 1.8, .56, s*.95+.05, (G, RED))
        k.poly([(s*3.62, 2.3, -.6*s), (s*3.62, 2.3, .6*s), (s*3.62, 2.6, .6*s), (s*3.62, 2.6, -.6*s)], 'glass', uv=[(-7, 0)]*4) if s < 0 else None
        for i in range(5):                                  # stripes on the beams
            z = -1.2+i*.5
            x = s*3.92
            q = [(x, .86, z), (x, .86, z+.24), (x, 1.19, z+.44), (x, 1.19, z+.2)]
            k.poly(q if s < 0 else q[::-1], (G, YELLOW))
        for z in (-.86, .86):
            with k.at(s*3.9, 1.02, z, 90*s):
                k.ngon(disc(0, 0, .22, 12), .34, 'steel')
                k.box(-.08, -.08, 0, .08, .08, .33, dark)
    k.poly([(-.88, 2.85, .7), (-.88, 2.85, -.7), (-.88, 3.2, -.7), (-.88, 3.2, .7)], 'glass', uv=[(-7, 0)]*4)
    k.lathe([(.13, 2.7), (.13, 3.5), (.18, 3.52), (.1, 3.52)], 8, dark, (2.5, 0, 0), cap=False)
    k.box(3.6, 2.2, -.2, 3.7, 2.45, .2, ('lamp', rgb(255, 250, 226)))


def wagon(k, kind='flat'):
    """flat: two boxes; tank; van; coal. Two axles but for the flat, which runs on bogies."""
    dark = (P, rgb(52, 48, 46))
    L = 13.4 if kind == 'flat' else 7.4
    k.box(-L/2, .82, -1.15, L/2, 1.1, 1.15, dark if kind != 'flat' else (P, rgb(110, 50, 40)))
    for s in (-1, 1):
        for z in (-.86, .86):
            with k.at(s*L/2, .98, z, 90*s):
                k.ngon(disc(0, 0, .2, 10), .42, 'steel')
                k.box(-.07, -.07, 0, .07, .07, .4, dark)
    if kind != 'flat':
        for x in (-2.1, 2.1):
            for s in (-1, 1):
                with k.at(x, .46, s*.72, 0 if s > 0 else 180, 90):
                    k.lathe([(.5, -.08), (.5, -.04), (.46, -.03), (.46, .06), (0, .05)], 14 if k.fine else 7, 'steel')
                k.box(x-.6, .5, s*.98-.05, x+.6, .84, s*.98+.05, dark)
    if kind == 'flat':
        r = np.random.default_rng(6)
        for x in (-CL-.06, .06):
            k.box(x, 1.12, -1.22, x+CL, 1.12+CH, 1.22, ('corrugated', BOXES[r.integers(8)]), 'd')
    elif kind == 'tank':
        with k.at(-3.3, 2.15, 0, 0, 0, -90):
            k.lathe([(0.01, 0), (.6, .06), (1., .22), (1.12, .45), (1.12, 6.15), (1., 6.38), (.6, 6.54), (0, 6.6)], 18 if k.fine else 9, (P, rgb(196, 194, 186)))
        k.lathe([(.35, 3.2), (.35, 3.5), (0, 3.52)], 10, dark)
        for x in (-2.2, 2.2):
            k.box(x-.15, 1.1, -1., x+.15, 1.6, 1., dark)
        k.box(-1.5, 2.05, -1.14, 1.5, 2.35, 1.14, (G, ORANGE))
        k.rail([(-2.6, 3.27, .3), (2.6, 3.27, .3)], .5, dark, 1.6, 1)
    elif kind == 'van':
        k.box(-L/2+.1, 1.1, -1.2, L/2-.1, 3.1, 1.2, ('boards', rgb(120, 62, 44)), 'd')
        t = np.linspace(0, math.pi, 7)
        k.sheet([np.stack([0*t+x, 3.1+.42*np.sin(t), 1.28*np.cos(t)], 1) for x in (-L/2, L/2)], (P, rgb(150, 150, 146)), two=True)
        for s in (-1, 1):
            q = np.stack([0*t+s*(L/2-.1), 3.1+.4*np.sin(t), 1.2*np.cos(t)], 1)
            k.poly(q[::-1] if s > 0 else q, ('boards', rgb(120, 62, 44)))
        for s in (-1, 1):
            k.box(-.9, 1.15, s*1.2-.04, .9, 3.0, s*1.2+.04, ('boards', rgb(104, 50, 36)))
    else:
        k.sweep([(-L/2, 1.2), (L/2, 1.2), (L/2, -1.2), (-L/2, -1.2)], [(0, 1.1), (0, 2.6), (-.08, 2.6), (-.08, 1.3)], 'rust')
        g = [[(x, 2.25+.3*math.cos(x*1.1)*math.cos(z), z) for z in np.linspace(-1.12, 1.12, 5)] for x in np.linspace(-L/2+.1, L/2-.1, 9)]
        k.sheet(g, ('gravel', rgb(50, 48, 50)), flip=True)


# name: (length over buffers, bogie pivots from the middle, bogie's prop)
STOCK = {'dmu_cab': (18.8, 6.6, 'bogie'), 'dmu_mid': (18.8, 6.6, 'bogie'), 'loco': (16.8, 4.7, 'bogie_loco'), 'coach': (18.9, 6.5, 'bogie'), 'shunter': (8.4, 0, ''),
         'wagon_flat': (14.2, 4.6, 'bogie_goods'), 'wagon_tank': (8.2, 0, ''), 'wagon_van': (8.2, 0, ''), 'wagon_coal': (8.2, 0, '')}
KINDS = {
    'dmu_cab': (dmu, {}, 700), 'dmu_mid': (dmu, dict(cab=False), 700), 'loco': (loco, {}, 700), 'coach': (coach, {}, 700), 'shunter': (shunter, {}, 420),
    'bogie': (bogie, {}, 160), 'bogie_loco': (bogie, dict(base=3., r=.5), 160), 'bogie_goods': (bogie, dict(base=1.8, r=.42), 160),
    'wagon_flat': (wagon, {}, 420), 'wagon_tank': (wagon, dict(kind='tank'), 420), 'wagon_van': (wagon, dict(kind='van'), 420), 'wagon_coal': (wagon, dict(kind='coal'), 420),
    'signal_stop': (signal, {}, 420), 'signal_clear': (signal, dict(clear=True), 420), 'signal_two': (signal, dict(arms=2, high=9.), 420),
    'buffer_stop': (buffer_stop, {}, 160), 'signal_box': (signal_box, {}, 500), 'goods_shed': (goods_shed, {}, 600), 'river_pier': (river_pier, {}, 800),
}
PROPS = {n: (model(b, n, key=n, **a), far, None) for n, (b, a, far) in KINDS.items()}


def sample(k):
    """A stretch of everything, for the stage."""
    x, s = 0., []
    for i, (kind, l, fill) in enumerate((('arch', 11.5, 1), ('arch', 11.5, 2), ('girder', 18., 0), ('arch', 11.5, 4), ('arch', 11.5, 3), ('arch', 11.5, 0), ('bow', 38., 0))):
        s.append(dict(kind=kind, a=(x, 0), b=(x+l, 0), y0=9.6, y1=9.6, g0=0., g1=0., l=HALF, r=HALF, fill=fill, text=TRADES[i], big=i == 4))
        x += l
    viaduct(k, s)
    with k.at(x, 0, 0):
        river_pier(k)
    for o in (-APART/2, APART/2):
        track(k, [(q, 9.6, o) for q in np.arange(0, x, 2.)])


def knoll(k):
    tunnel(k, np.full((25, 19), -3.4))
