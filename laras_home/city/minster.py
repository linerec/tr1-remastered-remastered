"""The Minster of St Werrin: begun 1190, one tower with its spire, the other never finished, an eight-sided lantern over the crossing.

Metres; x from the west doors (-38) to the great east window (38), z south, y from the floor of the nave. One can walk in.
"""
import math

import numpy as np

from kit import Hole, disc, pointed, rgb
from masonry import pediment, pinnacle, rose, statue, tracery, voussoirs

G = 'gloss'
OUT, IN, PALE, LEAD = ('sandstone', rgb(255, 246, 226)), ('limestone', rgb(255, 248, 232)), ('limestone', rgb(236, 226, 206)), ('metal', rgb(120, 130, 132))
WEB = ('stucco', rgb(232, 220, 196))
OAK, GOLD = ('planks', rgb(150, 110, 80)), 'gilt'
WALL, BAY, AISLE = 5.2, 6., 10.6                            # the arcade's middle, a bay, the outside of the aisle
SPRING, CROWN, HEAD = 11.4, 17.2, 18.2                      # nave: where the vault starts, its top, the wall head
RIDGE = 26.4
NAVE, CROSS, CHOIR = (-27., 9.), (9., 20.), (20., 38.)


def profile(t):
    """A pointed arch from 1 (springing, 0) to 0 (crown, 1)."""
    t = np.abs(t)
    r = 1.25                                                # in half spans
    e = r-1
    top = math.sqrt(r*r-e*e)
    return np.sqrt(np.maximum(r*r-(t+e)**2, 0))/top


def vault(k, x0, x1, z0, z1, y0, y1, m=IN, rib=.17, ribs=PALE, ends=(True, True)):
    """A four-part vault over a bay, its webs seen from below, and the ribs."""
    xc, zc, a, b, h = (x0+x1)/2, (z0+z1)/2, (x1-x0)/2, (z1-z0)/2, y1-y0
    if not k.fine:                                          # nobody sees it from outside
        return
    n = 4
    r, q = np.linspace(0, 1, n+1), np.linspace(-1, 1, 2*n+1)
    R, Q = np.meshgrid(r, q, indexing='ij')
    for s in (1, -1):
        g = np.stack([xc+a*R*Q, y0+h*profile(R*Q), zc+s*b*R], -1)
        k.sheet(g, WEB if m is IN else m, flip=s > 0)
        g = np.stack([xc+s*a*R, y0+h*profile(R*Q), zc+b*R*Q], -1)
        k.sheet(g, WEB if m is IN else m, flip=s < 0)
    t = np.linspace(-1, 1, 11)
    y = y0+h*profile(t)-.05
    for s in (1, -1):
        k.line(np.stack([xc+a*t, y, zc+s*b*t], 1), rib, ribs, rib*1.2)
    if k.fine:
        for x, on in ((x0, ends[0]), (x1, ends[1])):
            if on:
                k.line(np.stack([0*t+x, y, zc+b*t], 1), rib*1.5, ribs, rib*1.6, up=(1, 0, 0))
        k.lathe([(.05, y1-.42), (.3, y1-.3), (.2, y1-.05)], 8, GOLD, (xc, 0, zc), cap=False)


def cluster(k, x, z, y1, r=.52, m=PALE, y0=0.):
    """A pier: a core with eight shafts, moulded foot and cap."""
    n = 8
    if not k.fine:
        k.lathe([(r*1.35, y0), (r*1.35, y0+.5), (r*1.05, y0+.6), (r*1.05, y1-.6), (r*1.5, y1)], 8, m, (x, 0, z), cap=False)
        return
    k.lathe([(r*1.7, y0), (r*1.7, y0+.35), (r*1.4, y0+.5), (r*1.45, y0+.65), (r*1.1, y0+.8), (r, y0+.85), (r, y1-.75), (r*1.15, y1-.7), (r*1.1, y1-.6), (r*1.55, y1-.12), (r*1.6, y1)], 8, m, (x, 0, z),
            cap=False, a0=math.pi/8, sharp=70)
    for i in range(n):
        a = 2*math.pi*i/n
        k.lathe([(r*.27, y0+.8), (r*.22, y0+.95), (r*.22, y1-.7)], 6, m, (x+r*1.02*math.cos(a), 0, z+r*1.02*math.sin(a)), cap=False)


def bay(k, x, side, first, last):
    """One bay of nave or choir on one side: arcade, gallery, high window, aisle with its window, buttress and flyer."""
    c = x+BAY/2
    fine = k.fine
    s = side
    with k.at(c, 0, 0, 0 if s > 0 else 180):                # now the outside is always +z
        a = BAY/2
        o = pointed(0, 0, 4.7, 8.6, 1.05, 7 if fine else 4)
        inner, outer = WALL-.5, WALL+.55
        hi = pointed(0, 12.3, 3.3, 4.5, 1., 6)
        # the wall over the arcade, seen from the nave
        if fine:
            with k.at(0, 0, inner, 180):
                k.wall(-a, 0, a, HEAD, 0, IN, [o, hi], .5, reveal=PALE, open_=True)
                k.around(o, .34, 0, .10, PALE, 5.2)
                k.around(o, .14, -.22, .1, PALE, 5.2)
                k.box(-a, 9.2, 0, a, 9.42, .16, PALE, 'blr')
                k.box(-a, 11.75, 0, a, 11.95, .16, PALE, 'blr')
                for xx in (-1.75, 0, 1.75):                 # a blind gallery
                    h = pointed(xx, 9.7, 1.35, 1.95, 1., 4)
                    k.ngon(h, .012, ('limestone', rgb(96, 88, 78)))
                    k.around(h, .13, 0, .11, PALE)
                    k.lathe([(.07, 9.45), (.07, 10.9)], 5, PALE, (xx, 0, .1), cap=False)
                tracery(k, hi, 0, .5, PALE, 3, inside=True)
            for xx in ((-a, a) if last else (-a,)):         # wall shafts up to the vault
                k.lathe([(.05, 8.7), (.2, 9.1), (.16, 9.2), (.15, SPRING-.6), (.34, SPRING-.1), (.34, SPRING+.1)], 7, PALE, (xx*s, 0, inner-.12), cap=False)
            # aisle side of the arcade, and its vault
            k.wall(-a, 4.8, a, 9.4, inner+1., IN, [Hole(np.maximum(o.p, (-99, 4.8)))], .5, open_=True)
        vault(k, -a, a, WALL+.5, AISLE-.5, 5.3, 8.5, IN, .12)
        # outer wall: seen from inside, then from outside
        w = pointed(0, 2.4, 2.7, 5.2, 1., 6)
        if fine:
            with k.at(0, 0, AISLE-.5, 180):
                k.wall(-a, 0, a, 8.6, 0, IN, [w], .35, reveal=PALE, open_=True)
                tracery(k, w, 0, .35, PALE, 2, inside=True)
                k.around(w, .16, 0, .08, PALE)
                k.box(-a, 1.7, 0, a, 1.9, .14, PALE, 'blr')
                for xx in np.linspace(-a+.6, a-.6, 5):
                    h = pointed(xx, .4, .8, 1.2, 1., 3)
                    k.around(h, .09, 0, .07, PALE)
        k.wall(-a, -1.2, a, 10.2, AISLE, OUT, [w], .45, open_=True)
        tracery(k, w, AISLE, .4, OUT, 2)
        k.around(w, .22, AISLE, .12, OUT)
        for y, q in ((1.6, .22), (9.2, .2)):
            k.box(-a, y, AISLE, a, y+.24, AISLE+q, OUT, 'b')
        parapet(k, -a, a, AISLE+.12, 10.2, 1.1)
        k.poly([(-a, 9.7, AISLE), (a, 9.7, AISLE), (a, 12.0, outer), (-a, 12.0, outer)], LEAD)        # lean-to
        # the high wall outside
        k.wall(-a, 11.6, a, HEAD, outer, OUT, [hi], .5, open_=True)
        tracery(k, hi, outer, .45, OUT, 3)
        k.around(hi, .2, outer, .1, OUT)
        k.box(-a, HEAD-.5, outer, a, HEAD-.2, outer+.22, OUT, 'b')
        parapet(k, -a, a, outer+.12, HEAD, 1.2)
        for xx in ((-a, a) if (last if s > 0 else first) else (-a,)):
            buttress(k, xx, outer)


def parapet(k, x0, x1, z, y, h, m=OUT):
    """Open quatrefoils between posts."""
    k.box(x0, y-.2, z-.3, x1, y+.15, z+.08, m, 'd')
    if not k.fine:
        k.box(x0, y, z-.22, x1, y+h, z, m, 'dlr')
        return
    n = max(1, int(round((x1-x0)/1.2)))
    b = (x1-x0)/n
    holes = [disc(x0+b*(i+.5), y+h*.48, min(b*.36, h*.3), 6) for i in range(n)]
    k.plate([(x0, y), (x1, y), (x1, y+h-.2), (x0, y+h-.2)], holes, z-.2, z, m, back=True, open_=True)
    k.box(x0, y+h-.2, z-.28, x1, y+h, z+.1, m, 'lr')


def buttress(k, x, wall):
    """Stepped, with a pinnacle on it, and the arch that flies to the high wall."""
    w = .62
    z0 = AISLE
    for y0, y1, d in ((-1.2, 2.2, 2.3), (2.2, 6.6, 1.9), (6.6, 11.6, 1.45)):
        k.box(x-w, y0, z0, x+w, y1, z0+d, OUT, 'bd')
        nd = d-.42
        k.poly([(x-w-.05, y1-.05, z0+d+.05), (x+w+.05, y1-.05, z0+d+.05), (x+w+.05, y1+.55, z0+nd-.1), (x-w-.05, y1+.55, z0+nd-.1)], OUT)
    pinnacle(k, x, 11.6, z0+.72, 1.0, 5.6, OUT, k.fine)
    n = 9 if k.fine else 4
    t = np.linspace(0, 1, n)
    z = z0+.6+(wall-z0-.6)*t
    top = 12.2+(16.4-12.2)*t
    low = 11.3+(15.0-11.3)*(1-(1-t)**2)**.62-.1
    for zz in (x-.3, x+.3):
        g = np.stack([np.stack([0*t+zz, low, z], 1), np.stack([0*t+zz, top, z], 1)], 1)
        k.sheet(g, OUT, smooth=False, flip=zz < x)
    k.sheet(np.stack([np.stack([0*t+x-.4, top+.02, z], 1), np.stack([0*t+x+.4, top+.02, z], 1)], 1), OUT, smooth=False)
    k.sheet(np.stack([np.stack([0*t+x-.3, low, z], 1), np.stack([0*t+x+.3, low, z], 1)], 1), OUT, smooth=False, flip=True)


def roof(k, x0, x1, half, y=HEAD, ridge=RIDGE, turn=0.):
    with k.at(0, 0, 0, turn):
        k.gable(x0, x1, -half, half, y+.1, ridge-y-.1, LEAD, .0)
        if k.fine:                                          # rolls of lead
            for x in np.arange(x0+.5, x1, 1.25):
                k.bars([(x, y+.12, half), (x, y+.12, -half)], [(x, ridge+.02, 0), (x, ridge+.02, 0)], .09, LEAD, .1, up=(1, 0, 0))
        k.box(x0, ridge-.1, -.12, x1, ridge+.22, .12, LEAD)


def tower(k, z, top, spire):
    """A west tower, 9.4 m square, on the corner of the front; spire: how far the needle climbs, 0 for the one they never built."""
    w, xc = 4.7, -32.6
    with k.at(xc, 0, z):
        for t in range(4):
            with k.at(0, 0, 0, 90*t):
                hs = [pointed(0, 3., 2.4, 6.4, 1., 6), pointed(0, 13.6, 2., 5.4, 1., 5)]+[pointed(d, top-10.4, 1.7, 8., 1.05, 6) for d in (-1.55, 1.55)]
                k.wall(-w, -1.5, w, top, w, OUT, hs, .7)
                tracery(k, hs[0], w, .6, OUT, 2)
                tracery(k, hs[1], w, .6, OUT, 2)
                for h in hs[2:]:                            # the bells behind louvres
                    k.ngon(h, w-.62 if k.fine else w+.02, (G, rgb(30, 28, 26)))
                    for y in np.arange(top-10., top-3.4, .62) if k.fine else ():
                        a, b = h.span(y, 1)
                        k.poly([(a, y, w-.12), (b, y, w-.12), (b, y+.42, w-.5), (a, y+.42, w-.5)], ('planks', rgb(150, 145, 140)))
                    voussoirs(k, h, w, .32, .14, (OUT, OUT))
                for h in hs[:2]:
                    k.around(h, .26, w, .14, OUT)
                for y in (1.6, 11.6, 20.4, top-12.):
                    k.box(-w, y, w, w, y+.3, w+.25, OUT, 'b')
                if k.fine:                                  # a blind arcade under the belfry
                    for i in range(7):
                        h = pointed(-w+1.6+i*1.05, 21.2, .7, min(3., top-34.6) if top > 39 else 2.4, 1., 3)
                        k.around(h, .12, w, .14, OUT)
                for s in (-1, 1):                           # angle buttresses
                    for y0, y1, d in ((-1.5, 11.6, 1.5), (11.6, 20.6, 1.15), (20.6, top-4., .8)):
                        a, b = sorted((s*(w-.1), s*(w-1.35)))
                        k.box(a, y0, w, b, y1, w+d, OUT, 'bd')
                        k.poly([(a-.05, y1-.05, w+d+.05), (b+.05, y1-.05, w+d+.05), (b+.05, y1+.9, w+d-.38), (a-.05, y1+.9, w+d-.38)], OUT)
                    if t == 3 and k.fine and s*z < 0:
                        statue(k, s*(w-.72), 8.6, w+1.7, 2., OUT)
                parapet(k, -w, w, w+.15, top, 1.6)
        for sx in (-1, 1):
            for sz in (-1, 1):
                pinnacle(k, sx*(w-.35), top-.2, sz*(w-.35), 1.5, 8.6 if spire else 6.4, OUT, k.fine)
        if spire:
            r, n = 4.35, 8
            k.lathe([(r, top-.2), (r, top+.6), (r*.96, top+.8), (.16, top+spire)], n, OUT, a0=math.pi/8, cap=False)
            for i in range(n):                              # crockets up the edges, gabled lights at the foot
                a = 2*math.pi*(i+.5)/n
                m = 15 if k.fine else 5
                f = (np.arange(m)+.7)/m
                q = r*(1-f*.965)+.06
                c = np.stack([q*np.cos(a), top+.8+(spire-.8)*f, -q*np.sin(a)], 1)
                d = .22*(1-f*.6)[:, None]
                k.boxes(np.c_[c-d, c+d*(1, 1.4, 1)], OUT)
            for i in range(4):
                with k.at(0, top, 0, 90*i):
                    for y, zz, ww in ((.6, 4.1, 2.), (9.5, 2.9, 1.2)):
                        h = pointed(0, y+.6, ww*.6, ww*1.9, 1., 4)
                        k.box(-ww/2, y, zz-1.6, ww/2, y+ww*1.7, zz, OUT, 'bd')
                        k.ngon(h, zz+.02, (G, rgb(30, 28, 26)))
                        pediment(k, -ww/2-.1, ww/2+.1, y+ww*1.7, ww*1.15, zz, .12, OUT, back=1.6)
            k.lathe([(.16, top+spire-.1), (.42, top+spire+.1), (.42, top+spire+.4), (.1, top+spire+.7)], 8, OUT)
            k.box(-.05, top+spire+.6, -.05, .05, top+spire+3.2, .05, GOLD)
            k.box(-.7, top+spire+2., -.05, .7, top+spire+2.12, .05, GOLD)
        else:
            k.gable(-4.2, 4.2, -4.2, 4.2, top+.4, 2.6, 'tiles', .1, hip0=4.1, hip1=4.1)
            k.tube([(0, top+2.8, 0), (0, top+8.5, 0)], .06, (G, rgb(230, 230, 224)), 6)            # a flag
            for f in (1, -1):
                k.poly([(0, top+6.6, 0), (2.6, top+6.8, .3), (2.6, top+8.3, .3), (0, top+8.4, 0)][::f], ('cloth', rgb(220, 214, 200)))
                k.poly([(0, top+7.35, .03*f), (2.6, top+7.42, .3+.03*f), (2.6, top+7.7, .3+.03*f), (0, top+7.65, .03*f)][::f], ('cloth', rgb(170, 34, 30)))


def west(k):
    """The front between the towers: a deep door, kings in a row, the great west window."""
    x, half = -36.4, 4.6
    with k.at(x, 0, 0, -90):
        door = pointed(0, 0, 3.6, 5.6, 1., 8)
        win = pointed(0, 9.8, 6.8, 9.2, 1., 10)
        k.wall(-half, -1.5, half, 21.4, 0, OUT, [door, win], .8, open_=True)
        if not k.fine:
            k.ngon(door, -.8, (G, rgb(22, 18, 16)))
        for i, g in enumerate((0., .42, .84, 1.26)):         # orders of the door, each a step further out
            k.around(door.grown(g), .42, .32*i, .32, OUT, 0.) if k.fine or i in (0, 3) else None
        for s in (-1, 1):
            for i in range(3):
                statue(k, s*(2.55+i*.62), 1.7, .95+i*.32, 2.1, OUT)
                k.box(s*(2.55+i*.62)-.28, 0, .5, s*(2.55+i*.62)+.28, 1.7, 1.2+i*.32, OUT, 'bd')
        pediment(k, -3.9, 3.9, 6.9, 3.1, 1.3, .3, OUT, back=1.3)
        tracery(k, win, 0, .8, OUT, 4)
        k.around(win, .36, 0, .22, OUT)
        for i in range(9 if k.fine else 0):                 # the kings
            xx = -4.+i
            h = pointed(xx, 19.6-1.1, .74, 2.3, 1., 3)
            k.around(h, .1, 0, .2, OUT)
            statue(k, xx, 18.6, .14, 1.7, OUT, arm=False)
        k.box(-half, 18.2, 0, half, 18.5, .3, OUT, 'b')
        k.box(-half, 21., 0, half, 21.4, .3, OUT, 'b')
        for s in (-1, 1):                                   # the oak doors stand open
            with k.at(s*1.8, 0, -.9, s*78):
                k.box(min(0, -s*1.75), 0, -.08, max(0, -s*1.75), 3.9, .08, OAK)
    with k.at(-36.4, 21.4, 0, -90):
        pediment(k, -4.8, 4.8, 0, 6.4, -.2, .3, OUT, back=.8)
        rose(k, 0, 2.2, .06, 1.3, OUT, .3, 8)
        pinnacle(k, 0, 6.2, -.3, .7, 3.4, OUT)


def crossing(k):
    """Four great piers, arches seventeen metres high, and the lantern: an eight-sided tower full of windows."""
    x0, x1 = CROSS
    c, h = (x0+x1)/2, (x1-x0)/2
    fine = k.fine
    for x in (x0, x1):
        for s in (-1, 1):
            cluster(k, x, s*WALL, 11.6, .95)
    with k.at(c, 0, 0):
        for t in range(4):
            with k.at(0, 0, 0, 90*t):
                o = pointed(0, 0, 9.0, 17., .82, 9 if fine else 5)
                with k.at(0, 0, h-.6, 180):
                    k.wall(-h, 10., h, 21., 0, IN, [Hole(np.maximum(o.p, (-99, 10.)))], .6, open_=True)
                    k.around(o, .5, 0, .16, PALE, 11.)
                k.wall(-h-.4, 17.5, h+.4, 27.4, h+.4, OUT, [], .3)
                parapet(k, -h-.4, h+.4, h+.55, 27.4, 1.4)
                for s in (-1, 1):
                    pinnacle(k, s*(h+.1), 27.2, h+.1, 1.3, 7., OUT, fine) if s > 0 else None
        # inside: the square turns into eight sides on small arches; a star far up
        r = 5.6
        ring = np.array([(r*math.cos(a), -r*math.sin(a)) for a in (np.arange(8)+.5)*math.pi/4])
        sq = h-.6
        for i in range(8):
            a, b = ring[i], ring[(i+1) % 8]
            m = (a+b)/2
            n = m/np.linalg.norm(m)
            if i % 2 == 0 or abs(abs(n[0])-abs(n[1])) < .3:
                corner = np.sign(m)*sq
                if abs(abs(n[0])-abs(n[1])) < .3:           # a corner: a web from the square's corner up to the side
                    k.poly([(corner[0], 18.2, corner[1]), (a[0], 21., a[1]), (b[0], 21., b[1])], IN)
                    k.poly([(corner[0], 18.2, corner[1]), (b[0], 21., b[1]), (a[0], 21., a[1])], IN)
        oct_out, hi = 6.2, 40.
        for i in range(8):
            ang = i*45.
            ap_in, ap_out = r*math.cos(math.pi/8), oct_out*math.cos(math.pi/8)
            wi, wo = r*math.sin(math.pi/8), oct_out*math.sin(math.pi/8)
            w = pointed(0, 28.6, 2.5, 8.4, 1., 6)
            with k.at(0, 0, 0, ang):
                k.wall(-wo, 26., wo, hi, ap_out, OUT, [w], .5, open_=True)
                tracery(k, w, ap_out, .4, OUT, 2)
                k.around(w, .24, ap_out, .14, OUT)
                k.box(-wo, hi-.5, ap_out, wo, hi-.1, ap_out+.35, OUT, 'b')
                parapet(k, -wo, wo, ap_out+.2, hi, 1.5)
                with k.at(0, 0, ap_in, 180):
                    k.wall(-wi, 21., wi, 38., 0, IN, [w], .3, open_=True)
                    tracery(k, w, 0, .3, PALE, 2, inside=True)
                    k.box(-wi, 27.4, 0, wi, 27.7, .2, PALE, 'b')
                k.poly([(-wi, 38., ap_in), (0, 40.4, 0), (wi, 38., ap_in)], WEB)
                k.bars([(-wi, 37.9, ap_in-.05)], [(0, 40.3, 0)], .2, GOLD, .24)
            a = (i+.5)*math.pi/4
            p = np.array([(oct_out+.1)*math.sin(a), (oct_out+.1)*math.cos(a)])
            k.lathe([(.62, 24.), (.55, hi-.4)], 6, OUT, (p[0], 0, p[1]), cap=False)
            pinnacle(k, p[0], hi-.4, p[1], 1.0, 8.2, OUT, fine)
        k.lathe([(5.9, hi+.2), (5.4, hi+.6), (2.9, hi+4.4), (1.35, hi+9.8)], 8, LEAD, a0=math.pi/8, cap=False)                # the roof and its little lantern
        k.lathe([(1.5, hi+9.7), (1.5, hi+10.1), (1.15, hi+10.2), (1.15, hi+12.6), (1.6, hi+12.8), (1.5, hi+13.), (.9, hi+14.2), (.08, hi+18.6)], 8, LEAD, a0=math.pi/8, cap=False)
        for i in range(8):
            with k.at(0, 0, 0, i*45.):
                k.ngon(pointed(0, hi+10.5, .56, 1.7, 1., 3), 1.08, ('lamp', rgb(255, 214, 140)))
        k.box(-.05, hi+18.4, -.05, .05, hi+21.2, .05, GOLD)
        k.box(-.6, hi+20., -.05, .6, hi+20.1, .05, GOLD)


def transept(k, side):
    """An arm: high walls with lancets, a wheel window over a row of five, a door to the close on the south."""
    x0, x1 = CROSS
    c, h, end = (x0+x1)/2, (x1-x0)/2, 21.
    fine = k.fine
    with k.at(c, 0, 0, 0 if side > 0 else 180):
        o = h-.55
        for z0, z1 in ((h, (h+end)/2), ((h+end)/2, end)):
            vault(k, -o, o, z0, z1, SPRING, CROWN, IN, .17)
        for s in (-1, 1):
            zm, hw = (h+end)/2, (end-h)/2
            with k.at(s*(h+.45), 0, zm, 90*s):              # outside, clear of the aisles
                hs = [pointed(d, 4.6 if (d*s < 0) else 12.6, 1.7, 11. if (d*s < 0) else 4., 1.05, 5) for d in (-3.9, 3.9)]
                k.wall(-hw, -1.5, hw, HEAD, 0, OUT, hs, .4, open_=True)
                for q in hs:
                    tracery(k, q, 0, .35, OUT, 2)
                    k.around(q, .2, 0, .12, OUT)
                k.box(-hw, HEAD-.5, 0, hw, HEAD-.2, .22, OUT, 'b')
                parapet(k, -hw, hw, .12, HEAD, 1.2)
                for d in (-hw+.7, 0, hw-.7):
                    k.box(d-.5, -1.5, 0, d+.5, 14.6, 1.1, OUT, 'bd')
                    k.poly([(d-.55, 14.55, 1.15), (d+.55, 14.55, 1.15), (d+.55, 15.8, -.02), (d-.55, 15.8, -.02)], OUT)
            with k.at(s*o, 0, zm, -90*s):
                hs = [pointed(-d, 4.6 if (d*s < 0) else 12.6, 1.7, 11. if (d*s < 0) else 4., 1.05, 5) for d in (-3.9, 3.9)]
                k.wall(-hw, 0, hw, HEAD, 0, IN, hs, .3, open_=True)
                for q in hs:
                    tracery(k, q, 0, .3, PALE, 2, inside=True)
        door = pointed(0, 0, 2.8, 4.4, 1., 6)
        lancets = [pointed(d, 5.6, 1.25, 5.2+(1.4 if d == 0 else .7 if abs(d) < 2 else 0), 1., 5) for d in (-3.5, -1.75, 0, 1.75, 3.5)]
        r = 3.
        hs = lancets+([door] if side > 0 else [])
        wheel = disc(0, 16.2, r, 32)
        k.wall(-h-.45, -1.5, h+.45, HEAD+2., end+.5, OUT, hs+[wheel], .5, open_=True)
        rose(k, 0, 16.2, end+.5, r, OUT, .45, 12)
        k.around(wheel, .36, end+.5, .2, OUT)
        for q in lancets:
            tracery(k, q, end+.5, .4, OUT, 1)
            k.around(q, .2, end+.5, .14, OUT)
        if side > 0:
            for i, g in enumerate((0., .4, .8)):
                k.around(door.grown(g), .4, end+.5+.28*i, .28, OUT, 0.)
            pediment(k, -2.9, 2.9, 5.1, 2.2, end+1.1, .25, OUT, back=.6) if fine else None
        with k.at(0, 0, end, 180):
            k.wall(-o, 0, o, HEAD, 0, IN, hs+[Hole(np.minimum(wheel.p, (99, HEAD-.05)))], .3, open_=True)
            for q in lancets:
                tracery(k, q, 0, .3, PALE, 1, inside=True)
            rose(k, 0, 16.2, 0, r, PALE, .3, 12, inside=True)
        for s in (-1, 1):
            k.box(s*(h+.45)-.95, -1.5, end-.5, s*(h+.45)+.95, HEAD+1.2, end+1.6, OUT, 'd')
            pinnacle(k, s*(h+.45), HEAD+1.2, end+.5, 1.5, 8., OUT, fine)
        pediment(k, -h-.4, h+.4, HEAD+2., RIDGE-HEAD-.6, end+.2, .4, OUT, back=.6)
        pinnacle(k, 0, RIDGE+1., end+.2, .7, 3.2, OUT)
        with k.at(0, 0, 0, 90):
            roof(k, -end, -h, h)


def east(k):
    """The square end of the choir: one window as wide as the wall."""
    x = CHOIR[1]
    win = pointed(0, 4.4, 7.6, 12.6, .95, 10)
    with k.at(x, 0, 0, 90):
        k.wall(-WALL-.55, -1.5, WALL+.55, HEAD+1.4, .5, OUT, [win], .6, open_=True)
        tracery(k, win, .5, .55, OUT, 5)
        k.around(win, .34, .5, .22, OUT)
        for s in (-1, 1):
            for y0, y1, d in ((-1.5, 9., 2.4), (9., HEAD, 1.6)):
                a, b = sorted((s*(WALL-.4), s*(WALL+.9)))
                k.box(a, y0, .5, b, y1, .5+d, OUT, 'bd')
                k.poly([(a-.05, y1-.05, .55+d), (b+.05, y1-.05, .55+d), (b+.05, y1+1., .5+d-.8), (a-.05, y1+1., .5+d-.8)], OUT)
            pinnacle(k, s*(WALL+.25), HEAD+.8, 1., 1.4, 8., OUT, k.fine)
            with k.at(s*(WALL+AISLE)/2, 0, 0):              # the aisles' ends
                w = (AISLE-WALL)/2
                o = pointed(0, 2.6, 2.2, 4.8, 1., 5)
                k.wall(-w-.1, -1.5, w+.1, 10.4, .3, OUT, [o], .4, open_=True)
                tracery(k, o, .3, .35, OUT, 2)
                k.around(o, .2, .3, .12, OUT)
        pediment(k, -WALL-.5, WALL+.5, HEAD+1.4, RIDGE-HEAD-.4, .2, .35, OUT, back=.6)
        pinnacle(k, 0, RIDGE+1.4, .2, .6, 3., OUT)
        with k.at(0, 0, -.05, 180):
            k.wall(-WALL+.5, 0, WALL-.5, HEAD, 0, IN, [win], .4, open_=True)
            tracery(k, win, 0, .4, PALE, 5, inside=True)
            for s in (-1, 1):
                w = (AISLE-WALL)/2-.5
                with k.at(s*(WALL+AISLE)/2, 0, 0):
                    o = pointed(0, 2.6, 2.2, 4.8, 1., 5)
                    k.wall(-w, 0, w, 8.6, 0, IN, [o], .3, open_=True)
                    tracery(k, o, 0, .3, PALE, 2, inside=True)


def inside(k):
    """The floor the windows paint, pews, the screen with the organ on it, stalls, the high altar, candles, tombs."""
    fine = k.fine
    if not fine:
        return
    x = np.linspace(-36.4, 38., 32 if fine else 2)
    z = np.linspace(-AISLE+.5, AISLE-.5, 11 if fine else 2)
    X, Z = np.meshgrid(x, z, indexing='ij')
    k.sheet(np.stack([X, 0*X+.02, Z], -1), 'stained', flip=True, weld=True, smooth=False, uv=np.stack([0*X+2., 0*X+WALL/4], -1))
    for s in (-1, 1):
        x = np.linspace(9.5, 19.5, 5 if fine else 2)
        z = np.linspace(AISLE-.5, 21., 5 if fine else 2)*s
        X, Z = np.meshgrid(x, z, indexing='ij')
        k.sheet(np.stack([X, 0*X+.02, Z], -1), 'stained', flip=s > 0, weld=True, smooth=False, uv=np.stack([0*X+2., 0*X+21/4.], -1))
    wood = (G, rgb(88, 54, 34))
    for i in range(26 if fine else 13):                     # pews
        xx = -23.5+i*(1.05 if fine else 2.1)
        for s in (-1, 1):
            k.box(xx-.05, 0, min(s*1.1, s*4.2), xx+.05, .95, max(s*1.1, s*4.2), wood, 'd')
            k.box(xx+.02, .42, min(s*1.1, s*4.2), xx+.45, .47, max(s*1.1, s*4.2), wood)
            if fine:
                for zz in (s*1.1, s*4.2):
                    k.box(xx-.08, 0, zz-.05, xx+.5, 1.12, zz+.05, wood, 'd')
    # the pulpitum: a stone screen with a door, organ pipes above it to both sides
    with k.at(CHOIR[0]+.8, 0, 0, -90):
        o = pointed(0, 0, 2.2, 3.6, 1., 6)
        k.wall(-4.7, 0, 4.7, 4.9, .6, PALE, [o], 1.2, open_=True, back=True, thick=1.2)
        k.around(o, .3, .6, .12, PALE, 0.)
        k.box(-4.7, 4.9, -.7, 4.7, 5.2, .75, PALE)
        for d in (-3.8, -2.7, 2.7, 3.8):
            h = pointed(d, .9, .8, 2.9, 1., 4)
            k.ngon(h, .62, (G, rgb(60, 48, 40)))
            k.around(h, .1, .6, .12, PALE)
            statue(k, d, 1.1, .72, 1.7, PALE)
        k.box(-3.9, 5.2, -.6, 3.9, 6.8, .5, wood, 'd')
        n = 25 if fine else 11
        for i in range(n):
            t = i/(n-1)*2-1
            hh = 2.2+2.6*(abs(math.sin(t*math.pi*1.5))**.8)
            r = 3.5/n if fine else 7.2/n/2
            k.lathe([(r*.4, 6.8), (r, 7.05), (r, 6.8+hh), (r*.85, 6.8+hh+.02)], 7 if fine else 4, 'gilt', (t*3.6, 0, .35), cap=False)
        for d in (-3.9, 0, 3.9):
            k.box(d-.28, 5.2, -.6, d+.28, 12.2-abs(d)*.1, .56, wood, 'd')
            pinnacle(k, d, 12., 0, .4, 2.2, 'gilt', False)
    for s in (-1, 1):                                       # stalls under canopies
        for i in range(9 if fine else 4):
            xx = 22.8+i*(1.05 if fine else 2.3)
            k.box(xx-.5, 0, s*4.2-.35, xx+.5, 1., s*4.2+.35, wood, 'd')
            k.box(xx-.5, 0, s*4.6-.06, xx+.5, 3., s*4.6+.06, wood, 'd')
            pinnacle(k, xx, 2.9, s*4.4, .3, 1.9, wood, False)
    for i, (a, b) in enumerate(((31.6, .16), (32.2, .32), (32.8, .48))):                          # steps and the altar
        k.box(a, 0, -4.6, 37.9, b, 4.6, PALE, 'd')
    k.box(35.2, .48, -1.9, 36.3, 1.55, 1.9, ('cloth', rgb(236, 230, 214)), 'd')
    k.box(35.15, 1., -.7, 35.2, 1.55, .7, ('cloth', rgb(150, 24, 30)))
    k.box(36.3, .48, -3., 36.6, 3.6, 3., 'gilt', 'd')
    for i in range(5):
        h = pointed(-2.2+i*1.1, 1.75, .8, 1.6, 1., 4)
        with k.at(36.28, 0, 0, -90):
            k.ngon(h, .02, (G, (rgb(28, 50, 110), rgb(130, 24, 28))[i % 2]))
            statue(k, h.c[0], 1.8, .06, 1.2, 'gilt', False)
    k.box(35.7, 1.55, -.05, 35.8, 2.6, .05, 'gilt')
    k.box(35.7, 2.2, -.3, 35.8, 2.3, .3, 'gilt')
    for s in (-1, 1):
        for zz in (1.1, 1.6):
            k.lathe([(.12, 1.55), (.04, 1.7), (.04, 2.1), (.09, 2.15)], 7, 'gilt', (35.75, 0, s*zz))
            k.lathe([(.03, 2.15), (.03, 2.5), (0, 2.6)], 6, ('lamp', rgb(255, 210, 130)), (35.75, 0, s*zz))
    with k.at(13., 0, 3.4):                                 # an eagle for the lessons, a font by the west doors
        k.lathe([(.4, 0), (.3, .15), (.09, .3), (.09, 1.2), (.2, 1.3), (0, 1.34)], 10, 'gilt')
        for s in (-1, 1):
            k.poly([(0, 1.4, 0), (-.25, 1.75, s*.55), (.2, 1.55, s*.4)][::s], 'gilt')
            k.poly([(0, 1.4, 0), (-.25, 1.75, s*.55), (.2, 1.55, s*.4)][::-s], 'gilt')
    k.lathe([(1.2, 0), (1.2, .2), (.9, .2), (.9, .4), (.35, .5), (.35, .9), (.75, 1.15), (.75, 1.6), (.6, 1.6), (.6, 1.45)], 8, PALE, (-30.5, 0, 0), cap=False)
    k.lathe([(.6, 1.5), (0, 1.51)], 8, 'water', (-30.5, 0, 0))
    for xx, s in ((-18., 1), (-6., 1), (0., -1), (-12., -1), (24., 1)):                            # knights asleep in the aisles
        k.box(xx-1.2, 0, s*9.-.5, xx+1.2, .9, s*9.+.5, PALE, 'd', bevel=.05)
        k.box(xx-.95, .9, s*9.-.24, xx+.75, 1.18, s*9.+.24, PALE, 'd', bevel=.11)
        k.lathe([(.13, 0), (.14, .14), (0, .3)], 8, PALE, (xx+.95, .95, s*9.))
    for xx in (-21., -9., 3., 26.):                         # iron coronas with candles
        k.bars([(xx, CROWN-.4, 0)], [(xx, 5.8, 0)], .05, (G, rgb(30, 30, 30)))
        a = np.linspace(0, 2*math.pi, 13)
        k.line(np.stack([xx+1.5*np.cos(a), 0*a+5.2, 1.5*np.sin(a)], 1), .1, (G, rgb(40, 38, 36)), closed=False)
        k.bars(np.tile((xx, 5.9, 0), (6, 1)), np.stack([xx+1.5*np.cos(a[:-1:2]), 0*a[:-1:2]+5.2, 1.5*np.sin(a[:-1:2])], 1), .04, (G, rgb(40, 38, 36)))
        for t in a[:-1]:
            k.lathe([(.05, 5.25), (.05, 5.5), (0, 5.62)], 5, ('lamp', rgb(255, 206, 120)), (xx+1.5*math.cos(t), 0, 1.5*math.sin(t)))


def minster(k):
    fine = k.fine
    n = int((NAVE[1]-NAVE[0])/BAY)
    for i in range(n):
        for s in (1, -1):
            bay(k, NAVE[0]+i*BAY, s, i == 0, i == n-1)
        vault(k, NAVE[0]+i*BAY, NAVE[0]+(i+1)*BAY, -WALL+.5, WALL-.5, SPRING, CROWN)
    for i in range(3):
        for s in (1, -1):
            bay(k, CHOIR[0]+i*BAY, s, i == 0, i == 2)
        vault(k, CHOIR[0]+i*BAY, CHOIR[0]+(i+1)*BAY, -WALL+.5, WALL-.5, SPRING, CROWN)
    for x in [NAVE[0]+i*BAY for i in range(1, n)]+[CHOIR[0]+i*BAY for i in range(1, 3)]:
        for s in (1, -1):
            cluster(k, x, s*WALL, 5.6)
    for x in (NAVE[0], CHOIR[1]):
        for s in (1, -1):
            cluster(k, x+(.2 if x < 0 else -.2), s*WALL, 5.6, .45)
    vault(k, -36.4, NAVE[0], -4.6, 4.6, SPRING, CROWN)      # the porch under the west window
    for s in (-1, 1):
        with k.at((-36.4+NAVE[0])/2, 0, s*4.6, 0 if s < 0 else 180):
            k.wall(-4.7, 0, 4.7, CROWN+.3, 0, IN, [], .3)
        with k.at(NAVE[0], 0, 0, 90):      # the aisles' west ends
            w = (AISLE-WALL)/2
            with k.at(-s*(WALL+AISLE)/2, 0, 0):
                k.wall(-w, 0, w, 8.8, 0, IN, [], .3)
    with k.at(-36.35, 0, 0, 90):                            # the front seen from within
        door, win = pointed(0, 0, 3.6, 5.6, 1., 8), pointed(0, 9.8, 6.8, 7.2, 1., 10)
        k.wall(-4.6, 0, 4.6, CROWN+.3, 0, IN, [door, win], .4, open_=True)
        tracery(k, win, 0, .4, PALE, 4, inside=True)
    roof(k, -36.6, CROSS[0], WALL+.5)
    roof(k, CROSS[1], CHOIR[1]+.4, WALL+.5)
    tower(k, -9.3, 39., 37.)                                # north: the needle
    tower(k, 9.3, 33., 0)                                   # south: the stump
    west(k)
    crossing(k)
    transept(k, 1)
    transept(k, -1)
    east(k)
    inside(k)
    for i, d in enumerate((0, .35, .7, 1.05)) if fine else ((0, 0.),):                             # steps to the west doors
        k.box(-40.6-d, -1.5, -7.-d, -36.4, -.02-i*.17, 7.+d, 'yorkstone', 'd')
    k.box(9.-1., -1.5, 21., 20.+1., -.02, 24., 'yorkstone', 'd')
