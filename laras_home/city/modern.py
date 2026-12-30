"""The castle's ruin and what the twentieth century put beside it: the football ground, the seafront hotels, council towers, the crowns
of the glass towers. Metres; z is the front, y from the ground there.
"""
import math

import numpy as np

from boats import BLACK, CREAM, NAVY, RED, WHITE, YELLOW
from civic import dome
from harbour import clock
from kit import Hole, arch, pointed, rect, rgb
from masonry import RED_BRICK, SAND, SLATE, STOCK, chimney, cornice, mansard, pediment, storeys

G, P = 'gloss', 'plating'
OLD = ('rustic', rgb(236, 228, 214))
GOLD, SKY = rgb(255, 196, 80), rgb(110, 210, 255)


# ---------------------------------------------------------------------------------------------------- the castle
def castle(k, land=(), half=34.):
    """What is left of it: a round keep open to the sky, half a gatehouse, lengths of curtain wall going down the mound. land: heights on a square grid."""
    g = np.asarray(land, float)
    n = len(g)
    fine = k.fine
    r = np.random.default_rng(1088)

    def lie(x, z):
        a, b = np.clip((x+half)/(2*half)*(n-1), 0, n-1.001), np.clip((z+half)/(2*half)*(n-1), 0, n-1.001)
        i, j = int(a), int(b)
        f, h = a-i, b-j
        return (g[i, j]*(1-f)+g[i+1, j]*f)*(1-h)+(g[i, j+1]*(1-f)+g[i+1, j+1]*f)*h

    def broken(x0, x1, y0, h0, h1, step=1.1, crenel=False):
        """An outline whose top has been falling for five hundred years."""
        m = max(2, int((x1-x0)/(step if fine else step*3)))
        x = np.linspace(x0, x1, m+1)
        top = np.interp(x, [x0, x1], [h0, h1])
        q = [(x0, y0), (x1, y0)]
        for i in range(m, 0, -1):
            t = top[i]+(r.uniform(-.7, .5) if not crenel else (.0 if i % 2 else 1.1))
            q += [(x[i], t), (x[i-1]+.02, t+r.uniform(-.25, .25)*(not crenel))]
        return Hole(q)

    def length(a, b, h0, h1, thick, holes=(), crenel=False, ivy=0.):
        """A piece of wall between two points of the plan, outside to the right of the way."""
        (xa, za), (xb, zb) = a, b
        l = math.hypot(xb-xa, zb-za)
        ya, yb = lie(xa, za), lie(xb, zb)
        base = min(ya, yb)
        with k.at(xa, base, za, -math.degrees(math.atan2(zb-za, xb-xa))):
            o = broken(0, l, -1.6, h0, h1, crenel=crenel)
            k.plate(o, [h for h in holes if h.hi[1] < min(h0, h1)-1.], -thick/2, thick/2, OLD, back=True, edge=True, open_=True)
            k.sheet([[(x, -1.6, thick/2+.5), (x, 1.2, thick/2)] for x in (0, l)], OLD, smooth=False)
            for h in holes if fine else ():
                if h.hi[1] < min(h0, h1)-1.:
                    k.around(h, .3, thick/2, .07, SAND, h.lo[1])
            if ivy and fine:                                # ivy where the sun does not come
                for side in (1, -1):
                    c = l*r.uniform(.2, .8)
                    w = ivy*r.uniform(1.4, 2.6)
                    t = np.linspace(0, 1, 6)
                    s = np.linspace(-1, 1, 6)
                    gg = [[(c+w*u*(1-.55*v)+r.normal(0, .1), -.4+v*min(h0, h1)*.86, side*(thick/2+.05+.12*r.random())) for v in t] for u in s]
                    k.sheet(gg, 'ivy', flip=side < 0)
    # the keep: sixteen flats of wall round the top of the mound
    m, R = 16, 11.
    for i in range(m):
        a0, a1 = 2*math.pi*i/m, 2*math.pi*(i+1)/m
        h = [9.5+3.6*math.cos(a-.6)-(6.5 if 2.2 < a % (2*math.pi) < 3. else 0) for a in (a0, a1)]
        p, q = [(R*math.cos(a), R*math.sin(a)) for a in (a1, a0)]
        l = math.dist(p, q)
        holes = [pointed(l/2, 5.6, 1.1, 2.6, 1., 4)] if i % 2 == 0 else [rect(l/2, 2.2, .3, 1.7)]
        if i == 12:
            holes = [arch(l/2, .1, 2.4, 3.4)]
        length(p, q, max(1.6, h[1]), max(1.6, h[0]), 2.2, holes, ivy=.6 if i % 3 == 0 else 0)
    for i in (1, 7, 13):                                    # the stumps of cross walls and a chimney flue
        a = 2*math.pi*i/m
        length((R*.95*math.cos(a), R*.95*math.sin(a)), (R*.3*math.cos(a), R*.3*math.sin(a)), 6., 1.2, 1.3)
    # the gatehouse: two drums and the arch between, one drum split from top to foot
    gx, gz, ga = 9., 25., 14.
    base = lie(gx, gz)
    with k.at(gx, base, gz, ga):
        for s, hh in ((-1, 13.5), (1, 9.)):
            nn = 20 if fine else 10
            t = np.linspace(0, 2*math.pi, nn+1)
            top = hh+(0*t if s < 0 else 2.8*np.cos(t*1.)-1.2*np.sin(3*t))
            for rr, fl in ((3.6, False), (2.4, True)):
                q = np.stack([np.stack([s*4.8+rr*np.cos(t), np.full(nn+1, y), -rr*np.sin(t)], 1) for y in (-1.6, 3.)]+[np.stack([s*4.8+rr*np.cos(t), top, -rr*np.sin(t)], 1)], 1)
                k.sheet(q, OLD, flip=fl, around=True)
            k.sheet(np.stack([np.stack([s*4.8+rr*np.cos(t), top, -rr*np.sin(t)], 1) for rr in (3.6, 2.4)], 1), OLD, smooth=False)
            k.lathe([(4.1, -1.6), (3.62, 1.3)], nn, OLD, (s*4.8, 0, 0), cap=False)
            if s < 0:
                for i in range(8 if fine else 4):           # battlements are left on the better one
                    with k.at(s*4.8, hh, 0, i*360/(8 if fine else 4)):
                        k.box(-.75, 0, 2.3, .75, 1.2, 3.65, OLD, 'd')
            for y in (4.2, 8.):
                with k.at(s*4.8, 0, 0, s*14):
                    k.box(-.12, y, 3.5, .12, y+1.6, 3.64, (G, BLACK), 'b')
        o = arch(0, 0, 3.2, 4.4)
        k.wall(-2.4, -1.4, 2.4, 8.6, 1.4, OLD, [o], 3.4, open_=True, back=True)
        k.around(o, .45, 1.4, .12, SAND, 0.)
        k.box(-2.4, 8.6, -2., 2.4, 8.9, 1.5, OLD)
        for x in np.linspace(-1.2, 1.2, 5):                 # the teeth of the portcullis
            k.box(x-.06, 3.1, .5, x+.06, 4.6, .62, 'rust')
        k.box(-1.6, 3.6, .5, 1.6, 3.72, .62, 'rust')
        k.box(-.7, 6., 1.4, .7, 7.6, 1.52, SAND, 'b')
    # curtain walls round the foot, with gaps where people took the stone home
    R = 26.5
    for a0, a1, h0, h1, cr in ((1.5, 1.75, 5.5, 3., False), (1.02, .72, 6.5, 6.5, True), (.72, .42, 6.5, 6., True), (.42, .16, 6., 2.4, False), (-.5, -.8, 3.4, 5.6, False), (-.8, -1.1, 5.6, 1.6, False),
                               (2.5, 2.8, 2.2, 4.6, False), (2.8, 3.1, 4.6, 5., False), (3.1, 3.4, 5., 1.8, False)):
        p, q = [(R*math.cos(a), R*math.sin(a)) for a in ((a0, a1) if a0 > a1 else (a1, a0))]
        if a0 < a1:
            h0, h1 = h1, h0
        length(p, q, h0, h1, 1.7, [rect(4., 2., .25, 1.5)], cr, .7)
    x, z = R*math.cos(.42), R*math.sin(.42)                 # a corner tower that still has its height
    with k.at(x, lie(x, z), z):
        nn = 18 if fine else 9
        k.lathe([(3.4, -1.8), (2.9, 1.), (2.8, 10.4), (3.2, 11.), (3.2, 11.8)], nn, OLD, cap=False)
        k.lathe([(3.2, 11.8), (2.4, 11.8), (2.4, 10.8), (0, 10.81)], nn, OLD, cap=False)
        for i in range(8):
            with k.at(0, 11.8, 0, i*45):
                k.box(-.62, 0, 2.35, .62, 1.1, 3.2, OLD, 'd')
        for i in range(4):
            with k.at(0, 0, 0, i*90+20):
                k.box(-.11, 3.+i*1.6, 2.75, .11, 4.6+i*1.6, 2.86, (G, BLACK), 'b')
    for i in range(26 if fine else 6):                      # stones in the grass
        a, d = r.uniform(0, 6.28), r.uniform(12.5, 30.)
        s = r.uniform(.25, .8)
        with k.at(d*math.cos(a), lie(d*math.cos(a), d*math.sin(a))+s*.2, d*math.sin(a), r.uniform(0, 90), r.uniform(-14, 14), r.uniform(-14, 14)):
            k.box(-s, -s*.5, -s*.7, s, s*.5, s*.7, OLD)
    y = lie(0, 0)
    k.tube([(-7., y, -7.), (-7., y+19., -7.)], [.12, .06], (G, WHITE), 6)
    for f in (1, -1):
        k.poly([(-7., y+16.6, -7.), (-3.6, y+16.8, -6.6), (-3.6, y+18.7, -6.6), (-7., y+18.8, -7.)][::f], ('cloth', rgb(28, 44, 90)))
        k.poly([(-7., y+17.4, -7.+.03*f), (-3.6, y+17.5, -6.6+.03*f), (-3.6, y+17.9, -6.6+.03*f), (-7., y+17.85, -7.+.03*f)][::f], ('cloth', rgb(230, 190, 70)))


# ---------------------------------------------------------------------------------------------------- football
def football(k):
    """Weir Park, home of the City Rovers: the pitch along x, a gabled main stand of 1912, a barrel roof over the popular end, four pylons. 126 x 98 m."""
    fine = k.fine
    blue, white = rgb(40, 78, 150), (G, WHITE)
    a, b = 46., 29.
    for i in range(12):                                     # mown stripes
        k.floor(-a-3+i*(2*a+6)/12, -b-3, -a-3+(i+1)*(2*a+6)/12, b+3, .02, ('grass', rgb(236, 250, 200) if i % 2 else rgb(170, 206, 140)))
    y, w = .05, .09
    lines_ = [(-a, -b, a, -b), (-a, b, a, b), (0, -b, 0, b)]
    for s in (-1, 1):
        lines_ += [(s*a, -b, s*a, b), (s*(a-16.5), -20.1, s*(a-16.5), 20.1), (s*(a-5.5), -9.2, s*(a-5.5), 9.2)]
        lines_ += [(s*a, q, s*(a-16.5), q) for q in (-20.1, 20.1)]+[(s*a, q, s*(a-5.5), q) for q in (-9.2, 9.2)]
    k.boxes([(min(p, r)-w, y-.02, min(q, s)-w, max(p, r)+w, y, max(q, s)+w) for p, q, r, s in lines_], 'paintline', 'dlrfb')
    t = np.linspace(0, 2*math.pi, 40 if fine else 14)
    k.sheet(np.stack([np.stack([r*np.cos(t), 0*t+y, r*np.sin(t)], 1) for r in (9.06, 9.24)], 1), 'paintline', smooth=False, flip=False)
    for s in (-1, 1):                                       # goals
        for z in (-3.66, 3.66):
            k.box(s*a-.06, 0, z-.06, s*a+.06, 2.5, z+.06, white)
        k.box(s*a-.06, 2.44, -3.72, s*a+.06, 2.56, 3.72, white)
        q = [(s*a, 2.44, -3.66), (s*a, 2.44, 3.66), (s*(a+2.), 0, 3.66), (s*(a+2.), 0, -3.66)]
        k.quads([q], 'net', uv=[(0, 0), (.99, 0), (.99, .5), (0, .5)], two=True)

    def rows(x0, x1, z0, n, y0, seats, tread=.78, rise=.36):
        """Terraces that climb away from the pitch, seats on them."""
        m = n if fine else max(2, n//4)
        i = np.arange(m)
        s, h = tread*n/m, rise*n/m
        k.boxes(np.stack([0*i+x0, 0*i, z0+i*s, 0*i+x1, y0+(i+1)*h, z0+(i+1)*s], 1), 'concrete', 'bd')
        if seats:
            gang = np.arange(x0, x1+.1, 9.6)
            for g0, g1 in zip(gang[:-1], gang[1:]):
                q = np.stack([0*i+g0+.6, y0+(i+1)*h, z0+i*s+.34*s, 0*i+g1-.6, y0+(i+1)*h+.42, z0+i*s+.62*s], 1)
                k.boxes(q[i % 7 != 3], (G, seats))
                k.boxes(q[i % 7 == 3], (G, WHITE))
        return z0+n*tread, y0+n*rise
    # main stand (z+): seats under a long pitched roof with a gable and a clock in the middle
    zs, ys = rows(-48., 48., b+6., 11, 1.2, blue)
    k.box(-48., 0, b+5.6, 48., 1.5, b+6., STOCK, 'b')
    n = 11
    for i in range(n):
        x = -46.+92*i/(n-1)
        k.column(x, b+7.4, 1.2, 12.5, .16, (P, blue), 10 if fine else 5, square=False)
        k.lattice((x, 12.4, b+4.6), (x, 14.6, zs+1.), (x, 13.5, b+4.6), (x, 17.4, zs+1.), 8 if fine else 4, .2, (P, blue))
    k.poly([(-49., 13.6, b+3.6), (49., 13.6, b+3.6), (49., 17.6, zs+2.), (-49., 17.6, zs+2.)], ('corrugated', rgb(120, 130, 134)))
    k.poly([(-49., 13.5, b+3.6), (-49., 17.5, zs+2.), (49., 17.5, zs+2.), (49., 13.5, b+3.6)], (G, rgb(206, 206, 198)))
    k.box(-49., 12.6, b+3.4, 49., 13.7, b+3.65, (P, blue))
    with k.at(0, 0, b+3.4, 180):
        k.letters('CITY ROVERS FOOTBALL CLUB', 0, 12.78, 0, .75, white, deep=.04)
        k.wall(-6., 13.7, 6., 15.2, .1, ('boards', CREAM), [], .2)
        pediment(k, -6.2, 6.2, 15.2, 4., .1, .2, (G, blue), back=.6)
        clock(k, 0, 16.7, .3, 1.05)
    k.box(-48., 0, zs, 48., 16.5, zs+5., STOCK, 'bd')       # offices behind it, the street front
    with k.at(0, 0, zs+5.):
        storeys(k, -48., 48., 0, [dict(h=5.6, kind='seg', w=1.6, sill=1.2, top=3., head='wedge', band=.4), dict(h=5.4, kind='seg', w=1.6, sill=1.1, top=2.8, head='wedge', band=.3),
                                  dict(h=5.5, kind='seg', w=1.6, sill=1.1, top=2.6, head='wedge', band=.4)], 20, STOCK, .02, SAND, (G, rgb(60, 80, 90)))
        k.box(-5., 0, 0, 5., 7., 1.4, RED_BRICK, 'b')
        for x in (-3., 0, 3.):
            k.rect(x-1.1, .05, x+1.1, 3.4, 1.42, (G, blue))
        k.letters('WEIR PARK', 0, 5.1, 1.42, 1.1, (G, CREAM), deep=.06)
        k.slab([(-48., .3), (48., .3), (48., -5.), (-48., -5.)], 16.52, 'felt')
    # the popular side (z-): standing under a barrel roof
    with k.at(0, 0, 0, 180):
        z1, y1 = rows(-46., 46., b+6., 17, .9, None, .62, .30)
        k.box(-46., 0, b+5.7, 46., 1.2, b+6., (G, blue))
        for j in range(3, 17, 6):
            for q in np.arange(-44., 45, 6.) if fine else ():
                yy, zz = .9+(j+1)*.30, b+6.+j*.62+.2
                k.line([(q-1.8, yy, zz), (q-1.8, yy+1.1, zz), (q+1.8, yy+1.1, zz), (q+1.8, yy, zz)], .07, (G, RED))
        t = np.linspace(.12, .62, 9 if fine else 4)*math.pi
        c = [(b+13.-10.5*math.cos(q), .6+11.*math.sin(q)) for q in t]
        k.sheet([[(x, yy, zz) for zz, yy in c] for x in (-47., 47.)], ('corrugated', rgb(150, 156, 156)))
        k.sheet([[(x, yy-.12, zz) for zz, yy in c] for x in (-47., 47.)], (G, rgb(190, 194, 188)), flip=True)
        for x in np.linspace(-45., 45., 11):
            k.column(x, b+10., 2.6, float(np.interp(b+10., [q[0] for q in c], [q[1] for q in c]))-.1, .14, (P, blue), 8 if fine else 4, square=False)
        k.wall(-46., 0, 46., y1+3., z1, ('corrugated', rgb(120, 136, 150)), [], .2)
    for s in (-1, 1):                                       # open ends with a low roof over seats
        with k.at(0, 0, 0, 90*s):
            z1, y1 = rows(-24., 24., a+6., 8, .9, rgb(190, 60, 50) if s > 0 else blue)
            k.wall(-24.4, 0, 24.4, y1+1.6, z1+.3, ('brick_stock', rgb(255, 255, 255)), [], .3, back=True)
            for x in np.linspace(-22., 22., 6):
                k.box(x-.14, 2., z1-.4, x+.14, 8.2, z1-.1, (P, blue))
                k.bars([(x, 7.6, z1-.2)], [(x, 8.8, a+6.)], .3, (P, blue))
            k.poly([(-25., 8.9, a+5.2), (25., 8.9, a+5.2), (25., 8., z1+.4), (-25., 8., z1+.4)], ('corrugated', rgb(160, 164, 160)))
            k.poly([(-25., 8.8, a+5.2), (-25., 7.9, z1+.4), (25., 7.9, z1+.4), (25., 8.8, a+5.2)], (G, rgb(206, 206, 198)))
            with k.at(0, 0, a+5.2, 180):
                k.box(-25., 8.3, -.1, 25., 9.2, .1, (G, blue if s > 0 else rgb(150, 30, 26)))
                k.letters('HOME OF THE ROVERS' if s > 0 else 'VISITORS', 0, 8.42, .1, .62, white, deep=.03)
        for z in (-1, 1):                                   # pylons at the corners
            with k.at(s*(a+10.), 0, z*(b+10.), math.degrees(math.atan2(-s*(a+10.), -z*(b+10.)))):
                k.mast(4.4, 1.6, 34., 13 if fine else 6, .3, (P, rgb(150, 156, 158)))
                k.box(-3.6, 34., .3, 3.6, 41., .8, (P, rgb(110, 116, 118)))
                for i in range(6):
                    for j in range(6):
                        c = -3.+i*1.2, 34.7+j*1.1
                        if fine:
                            k.box(c[0]-.42, c[1]-.38, .8, c[0]+.42, c[1]+.38, .96, ('lamp', rgb(240, 246, 255)), 'b')
                    if not fine:
                        k.box(-3.3, 34.6+i*1.1, .8, 3.3, 35.3+i*1.1, .92, ('lamp', rgb(240, 246, 255)), 'b')
    for i in range(33 if fine else 0):                      # boards round the pitch
        x = -48.+3.*i
        for z, turn in ((b+4.4, 180), (-b-4.4, 0)):
            with k.at(x, 0, z, turn):
                k.poly([(-1.45, .1, 0), (1.45, .1, 0), (1.45, 1., 0), (-1.45, 1., 0)], (G, (NAVY, RED, rgb(230, 226, 210), YELLOW, rgb(30, 100, 70))[(i*3+turn) % 5]))


# ---------------------------------------------------------------------------------------------------- the seafront
GRAND_WAY = 10.8                                             # half of the ground storey that opens into the lobby: six bays


def grand_storeys():
    ice, pink = ('stucco', rgb(250, 244, 230)), ('stucco', rgb(226, 196, 176))
    row = dict(kind='seg', w=1.5, sill=.7, head='hood', m=ice, trim=ice, cols=2, rows=2, deep=.25, band=.25)
    floors = [dict(row, h=5.4, kind='arch', w=2., sill=.8, top=3.8, head='arch', band=.4, m=pink)]+[dict(row, h=4.2, top=2.7), dict(row, h=3.9, top=2.5), dict(row, h=3.7, top=2.3), dict(row, h=3.6, top=2.2, band=.3)]
    return ice, pink, row, floors


def grand_ground(k):
    """The Grand's middle bays at street level, with the door: until somebody comes near enough to see the lobby (rooms.py)."""
    ice, pink, row, floors = grand_storeys()
    storeys(k, -GRAND_WAY, GRAND_WAY, 0, floors[:1], 6, ice, 9., ice, (G, WHITE))
    with k.at(0, 0, 9.):
        k.box(-1.6, .1, .02, 1.6, 3.2, .1, (G, rgb(84, 46, 28)))
        k.glaze(rect(0, .3, 2.6, 2.7), .12, 0, 2, 1, 'gilt', .08, glass='shop')


def grand(k):
    """The Grand, 1868: seven floors of white stucco and bay windows, a tower at either end with a dome like a pepper pot. 50 x 18 m."""
    fine = k.fine
    ice, pink, row, floors = grand_storeys()
    L, D = 25., 9.
    for turn, a, b, n, z in ((0, -18., 18., 10, D), (180, -L, L, 14, D), (90, -D, D, 5, L), (270, -D, D, 5, L)):
        with k.at(0, 0, 0, turn):
            if turn:
                H = storeys(k, a, b, 0, floors, n, ice, z, ice, (G, WHITE))
            else:                                           # between the outer bays the ground storey is grand_ground()
                w = (b-a)/n
                m = round((b-GRAND_WAY)/w)
                for c, d in ((a, -GRAND_WAY), (GRAND_WAY, b)):
                    storeys(k, c, d, 0, floors[:1], m, ice, z, ice, (G, WHITE))
                H = storeys(k, a, b, floors[0]['h'], floors[1:], n, ice, z, ice, (G, WHITE))
            if turn:
                if turn == 180:
                    for x in (-24.85, -17.9, 17.9, 24.85):
                        k.box(x-.14, .1, z-.04, x+.14, H, z+.13, ice)
                    for x in (-14., 14.):
                        k.tube([(x, .1, z+.24), (x, H-.3, z+.24), (x, H, z+.4)], .067, ('metal', WHITE), 8)
                        for y in (1., 5.5, 9.8, 13.8, 17.4):
                            k.box(x-.1, y, z, x+.1, y+.08, z+.32, ('metal', WHITE))
                continue
            for s in (-1, 1):
                with k.at(s*21.5, 0, z):
                    storeys(k, -3.5, 3.5, 0, floors, 2, ice, 0, ice, (G, WHITE))
            w = (b-a)/n
            for i in (1, 3, 6, 8):                          # canted bays through four floors
                c = a+w*(i+.5)
                q = [(c-1.6, z), (c-.95, z+1.15), (c+.95, z+1.15), (c+1.6, z)]
                y = 5.4
                for h in (4.2, 3.9, 3.7):
                    k.sweep(q, [(0, y), (0, y+.8)], ice, closed=False)
                    k.sweep(q, [(0, y+h-.75), (.12, y+h-.6), (.12, y+h-.35), (.2, y+h-.3), (.2, y+h)], ice, closed=False)
                    for (x0, z0), (x1, z1) in zip(q[:-1], q[1:]):
                        l = math.hypot(x1-x0, z1-z0)
                        with k.at(x0, 0, z0, -math.degrees(math.atan2(z1-z0, x1-x0))):
                            k.glaze(rect(l/2, y+.8, l-.12, h-1.55), 0, 0, 2 if l > 1.4 else 1, 2, (G, WHITE), .06)
                    y += h
                k.slab(q, y+.02, 'copper')
            k.box(-18., 5.3, z, 18., 5.5, z+1.5, ice)       # a balcony along the first floor
            k.rail([(-18., 5.5, z+1.4), (18., 5.5, z+1.4)], 1.05, (G, BLACK), .45, 2)
            for x in np.arange(-17., 18., 3.6):
                k.box(x-.15, 4.7, z, x+.15, 5.3, z+1.3, ice, 'b')
    ring = [(-L, D), (L, D), (L, -D), (-L, -D)]
    cornice(k, ring, H, 1.2, ice, brackets=.8)
    well = [(-3., -2.), (3., -2.), (3., 2.), (-3., 2.)]
    roof = H+6.52
    lead = ('metal', rgb(111, 123, 126))
    mansard(k, -L+.2, L-.2, -D+.2, D-.2, H+1.2, 5.2, 2.4, SLATE, lead, dormers=3.6, win=1.3, trim=ice, curve=.05, wells=[well])
    k.slab(well, roof-2., ('concrete', rgb(80, 78, 74)))
    for turn, a, b in ((0, 3., 2.), (180, 3., 2.), (90, 2., 3.), (270, 2., 3.)):
        with k.at(0, roof, 0, turn):
            k.box(-a-.15, -2.1, -b-.24, a+.15, .18, -b, ice)
            k.box(-a-.18, .18, -b-.31, a+.18, .25, -b+.05, lead)
    for s in (-1, 1):
        k.poly([(-3.1, roof+.26, s*2.1), (3.1, roof+.26, s*2.1), (3.1, roof+1., 0), (-3.1, roof+1., 0)][::s], ('port', rgb(250, 212, 144)))
        k.poly([(s*3.08, roof+.25, 2.1), (s*3.08, roof+.25, -2.1), (s*3.08, roof+1., 0)][::s], lead)
        for x in np.linspace(-3.1, 3.1, 11 if fine else 3):
            k.bars([(x, roof+.22, s*2.13)], [(x, roof+1.04, 0)], .085, lead, caps=True)
    k.tube([(-3.24, roof+1., 0), (3.24, roof+1., 0)], .095, lead)
    for x in range(-22, 23, 2):
        if abs(x) > 3:
            k.box(x-.03, roof-.02, -6.42, x+.03, roof+.05, 6.42, lead, 'd')
    for x in (-13., -4.5, 4.5, 13.):
        for z in (-5., 5.):
            chimney(k, x, z, H+3., H+9.5, 2.4, 1., ice, 6)
            k.box(x-1.37, roof-.03, z-.68, x+1.37, roof+.12, z+.68, lead, 'd')
            k.box(x-1.24, roof+.09, z-.54, x+1.24, roof+.32, z+.54, lead, 'd')
    for s in (-1, 1):                                       # the towers
        with k.at(s*(L-3.2), 0, D-2.4):
            r, n = 4.2, 8
            t = (np.arange(n)+.5)*2*math.pi/n
            o = np.stack([r*np.cos(t), r*np.sin(t)], 1)
            ap, w = r*math.cos(math.pi/n), r*math.sin(math.pi/n)
            for i in range(n):
                with k.at(0, 0, 0, i*45):
                    lower = [] if i in (3, 4, 5) else [dict(floors[0], w=1.4)]+[dict(f, w=1.3) for f in floors[1:]]
                    storeys(k, -w, w, 0 if lower else H, lower+[dict(row, h=4.2, top=2.6, kind='arch', w=1.4)], 1, ice, ap, ice, (G, WHITE))
            for y in (5.4, H):
                k.sweep(o, [(0, y-.3), (.3, y-.15), (.3, y+.1), (0, y+.15)], ice)
            y = H+4.2
            k.slab(o, y+.06, ice)
            cornice(k, o, y, 1., ice, brackets=.7)
            dome(k, 0, y+1., 0, r+.1, 5.6, 'copper', 8, True, 24, ice)
            k.lathe([(4.37, y+.86), (4.37, y+1.05), (4.3, y+1.14)], 24, lead, cap=False)
            k.tube([(0, y+10., 0), (0, y+14.5, 0)], .06, (G, WHITE), 6)
            for f in (1, -1):
                k.poly([(0, y+12.6, 0), (2.2, y+12.8, .3), (2.2, y+14.1, .3), (0, y+14.2, 0)][::f], ('cloth', rgb(170, 40, 36) if s < 0 else rgb(40, 70, 130)))
    pediment(k, -5., 5., H+1.2, 3.4, D-.2, .5, ice, back=1.5)
    k.letters('THE GRAND', 0, H+1.7, D+.1, 1.15, (G, rgb(150, 110, 50)), deep=.1, neon=GOLD)
    with k.at(0, 0, D):                                     # a glass porch and steps
        for x in (-4., -1.4, 1.4, 4.):
            k.column(x, 3.8, 0, 3.9, .16, (G, BLACK), 10 if fine else 5, square=False)
        k.box(-4.6, 3.9, 0, 4.6, 4.3, 4.4, (G, BLACK))
        k.boxes(np.stack([np.linspace(-4.3, 4.2, 16)-.07, np.full(16, 3.95), np.full(16, 4.4), np.linspace(-4.3, 4.2, 16)+.07, np.full(16, 4.1), np.full(16, 4.5)], 1), ('lamp', GOLD))
        k.box(-3.4, 0, 0, 3.4, .16, 3., 'granite')


def asteria(k):
    """The Asteria, 1935: a white liner that came ashore, decks with rails, one rounded end, a stair in a glass drum. 40 x 13 m."""
    fine = k.fine
    white, dark = ('stucco', rgb(250, 250, 244)), (P, rgb(60, 78, 92))
    n = 12 if fine else 5
    L, D = 17., 6.5

    def plan(x1, z0, z1, x0=-L):
        r = (z1-z0)/2
        a = np.linspace(-math.pi/2, math.pi/2, n+1)
        return [(x0, z1)]+[(x1-r+r*math.cos(q), (z0+z1)/2-r*math.sin(q)) for q in a]+[(x0, z0)]
    y = 0.
    for f in range(7):
        h = 4.2 if f == 0 else 3.3
        x1 = L-(0 if f < 5 else 5.*(f-4))
        x0 = -L+(0 if f < 6 else 8.)
        q = plan(x1, -D, D, x0)
        k.sweep(q, [(0, y), (0, y+.9)], white, corner=False)
        k.sweep(q, [(-.06, y+.9), (-.06, y+h-.7)], 'glass', corner=False)
        k.sweep(q, [(0, y+h-.7), (0, y+h)], white, corner=False)
        for i in range(int((x1-x0-4)/2.6)):                 # rooms behind the ribbon
            for s in (0, 180):
                with k.at(0, 0, 0, s):
                    xx = (x0+1.8+i*2.6)*(1 if s == 0 else -1)
                    k.glaze(rect(xx, y+.9, 2.45, h-1.6), D-.02, 0, 2, 2, dark, .05, rim=0)
        o = plan(x1+1.4, -D-.0, D+1.5, x0)                  # the deck outside
        k.slab(o, y+h+.02, 'planks')
        k.slab(o, y+h-.2, white, up=False)
        k.sweep(o, [(0, y+h-.22), (.06, y+h-.2), (.06, y+h+.04), (0, y+h+.06)], white, corner=False)
        if f < 6:
            p = [(a, y+h, b) for a, b in o[:-1]]
            k.rail(p, 1.05, (G, WHITE), 1.9, 3, .02, .025)
        y += h
    k.sweep(plan(L-9., -4., 4., -8.), [(0, y), (0, y+2.4), (.3, y+2.5), (.3, y+2.8)], white, corner=False)
    k.slab(plan(L-9., -4., 4., -8.), y+2.7, 'felt')
    with k.at(-L+3.4, 0, D-.6):                             # the stair
        m = 28 if fine else 12
        k.lathe([(3., 0), (3., .9), (2.9, .95), (2.9, y+4.2), (3.3, y+4.3), (3.3, y+4.8), (0, y+4.9)], m, white)
        for i in range(-3, 4):
            with k.at(0, 0, 0, i*17):
                for f in range(7):
                    k.glaze(rect(0, 1.4+f*3.4, .72, 3.), 2.93, 0, 1, 2, dark, .05, rim=0)
        k.tube([(0, y+4.8, 0), (0, y+13., 0)], [.14, .05], white, 7)
        for i, c in enumerate('ASTERIA'):
            k.letters(c, 3.9, y+2.6-i*2.25, 0, 1.75, (P, rgb(40, 60, 80)), deep=.12, neon=SKY)
        k.bars([(3.9, y+4.6, .02)], [(3.9, y-12., .02)], .3, white, .16)
    k.box(-6., 3.1, D, 8., 3.5, D+4., white)
    k.sweep([(-6., D), (-6., D+4.), (8., D+4.), (8., D)], [(.02, 3.2), (.02, 3.4)], ('lamp', SKY), closed=False)
    for x in (-5., 1., 7.):
        k.column(x, D+3.5, 0, 3.1, .13, 'chrome', 8 if fine else 4, square=False)
    k.glaze(rect(1., .1, 5., 2.8), D+.03, 0, 5, 1, 'chrome', .06, glass='shop')


# ---------------------------------------------------------------------------------------------------- council towers
def larch(k, floors=19, tint=rgb(214, 120, 60)):
    """A point block of 1967: rough concrete, balconies in stacks with painted fronts, and its lifts in a tower of their own, bridged across. 24 x 15 m."""
    fine = k.fine
    con, pale = ('stucco', rgb(176, 170, 158)), ('stucco', rgb(206, 200, 188))
    H, F = 5.2, 2.75
    W, D = 12., 7.5
    for x in np.linspace(-W+1.4, W-1.4, 5):                 # it stands on legs
        for z in (-D+1.2, D-1.2):
            k.bars([(x-.5, 0, z), (x+.5, 0, z)], [(x-1.1, H, z), (x+1.1, H, z)], .7, con, 1.)
    k.box(-W+4, 0, -D+2.4, W-4, H, D-2.4, 'brick_blue', 'd')
    k.glaze(rect(0, .1, 6., 3.4), D-2.38, 0, 5, 1, (G, rgb(60, 70, 74)))
    top = H+floors*F
    k.box(-W, H, -D+1.3, W, top, D-1.3, con, 'd')
    for f in range(floors):
        y = H+f*F
        for turn in (0, 180):
            with k.at(0, 0, 0, turn):
                k.box(-W-.15, y-.12, D-1.3, W+.15, y+.22, D+.1, pale, 'b')
                for i in range(4):
                    x = -W+3.+i*6.
                    if fine:
                        k.glaze(rect(x-1.35, y+.25, 2.3, 2.15), D-1.28, 0, 2, 1, (G, WHITE), .07, rim=0)
                        k.glaze(rect(x+1.35, y+1.0, 1.9, 1.4), D-1.28, 0, 2, 1, (G, WHITE), .07, rim=0)
                    else:
                        k.glaze(rect(x, y+.6, 4.6, 1.7), D-1.28, 0, 2, 1, (G, WHITE), .1)
                    if (f+i) % 5 != 4:                      # painted fronts, a few glazed in
                        k.box(x-2.7, y+.2, D-.08, x+2.7, y+1.15, D+.08, (G, tint if (i+f//3) % 2 else rgb(226, 220, 204)), 'd')
                    else:
                        k.box(x-2.7, y+.2, D-.08, x+2.7, y+1.0, D+.02, (G, rgb(226, 220, 204)), 'd')
                        k.glaze(rect(x, y+1., 5.4, 1.5), D, 0, 4, 1, (G, WHITE), .06, rim=0)
        for turn in (90, 270):
            with k.at(0, 0, 0, turn):
                k.glaze(rect(0, y+.9, 1.2, 1.3), W+.02, 0, 1, 1, (G, WHITE), rim=0)
    for x in np.linspace(-W, W, 5):
        for z in (-1, 1):
            k.box(x-.22, H-.3, min(z*(D-1.35), z*(D+.3)), x+.22, top+1., max(z*(D-1.35), z*(D+.3)), con, 'd')
    k.box(-W-.2, top, -D-.2, W+.2, top+1.1, D+.2, pale, 'd')
    k.box(-6., top+1.1, -3.4, 4., top+3.8, 3.4, con, 'd')
    # the lift tower, higher than the flats, slit windows, a boiler house at the top like a ship's bridge
    tx = W+7.
    k.box(tx-2.6, 0, -2.9, tx+2.6, top+5., 2.9, con, 'd')
    for y in np.arange(4., top+2, F):
        k.box(tx-.25, y, 2.9, tx+.25, y+1.5, 2.94, 'glass', 'b')
    k.box(tx-3.8, top+5., -4.2, tx+3.8, top+5.6, 4.2, pale)
    k.box(tx-3.4, top+5.6, -3.8, tx+3.4, top+8.4, 3.8, 'brick_blue', 'd')
    for i in range(7):
        k.glaze(rect(tx-3.+i*1., top+6.4, .8, 1.3), 3.82, 0, 1, 1, (G, rgb(60, 70, 74)), rim=0)
    k.box(tx-3.8, top+8.4, -4.2, tx+3.8, top+9.2, 4.2, pale)
    for z in (-1.6, 1.6):
        k.lathe([(.55, top+9.2), (.5, top+13.4), (.6, top+13.5)], 10 if fine else 5, con, (tx+1., 0, z), cap=False)
    for f in range(2, floors+1, 3):                         # bridges every third floor
        y = H+(f-1)*F
        k.box(W, y-.2, -1.1, tx-2.6, y+.12, 1.1, pale)
        for z in (-1.1, 1.1):
            k.box(W, y+.12, z-.08, tx-2.6, y+1.2, z+.08, con)
        k.box(W, y+2.5, -1.3, tx-2.6, y+2.7, 1.3, pale)


# ---------------------------------------------------------------------------------------------------- glass
def crown_tern(k, long=40., wide=19., y=0.):
    """A blade of white steel and glass that rises off a tower shaped like a hull."""
    fine = k.fine
    n = 22 if fine else 9
    x = np.linspace(-long/2, long/2, n+1)
    z = wide/2*(1-(2*x/long)**2)**.72
    top = y+1.5+25.*np.clip((x+long/2)/long, 0, 1)**2.1
    steel = (P, rgb(226, 230, 230))
    for s in (1, -1):
        k.sheet(np.stack([np.stack([x, 0*x+y, z*s*.97], 1), np.stack([x, top, z*s*.97*(1-.5*np.clip((x+long/2)/long, 0, 1))], 1)], 1), 'soot', flip=s < 0)
        k.sheet(np.stack([np.stack([x, 0*x+y, z*s*.95], 1), np.stack([x, top, z*s*.95*(1-.5*np.clip((x+long/2)/long, 0, 1))], 1)], 1), 'soot', flip=s > 0, uv=np.full((n+1, 2, 2), (1., 0.)))
        zt = z*s*.97*(1-.5*np.clip((x+long/2)/long, 0, 1))
        k.line(np.stack([x, top, zt], 1), .7, steel)
        k.bars(np.stack([x, 0*x+y, z*s], 1), np.stack([x, top, zt], 1), .22, steel, .5)
        for f in (.33, .66):
            k.line(np.stack([x, y+(top-y)*f, z*s*(1-f)+zt*f], 1), .2, steel)
    k.bars(np.stack([x, top, z*.97*(1-.5*np.clip((x+long/2)/long, 0, 1))], 1)[1:-1], np.stack([x, top, -z*.97*(1-.5*np.clip((x+long/2)/long, 0, 1))], 1)[1:-1], .22, steel)
    k.tube([(long/2-1.5, y, 0), (long/2-.5, y+44., 0)], [.5, .12], steel, 8 if fine else 5)
    k.lathe([(.4, y+44.), (.4, y+44.8), (0, y+45.)], 7, ('lamp', rgb(255, 40, 24)), (long/2-.5, 0, 0))
    k.line(np.stack([x, top+.5, 0*x+z*.5], 1), .16, ('lamp', SKY)) if fine else None


def crown_drum(k, r=12.5):
    """Fins round a set-back drum, a ring held over it."""
    fine = k.fine
    n = 32 if fine else 12
    steel = (P, rgb(210, 214, 212))
    k.lathe([(r*.74, 0), (r*.74, 7.)], n, 'glass', cap=False)
    k.lathe([(r*.78, 7.), (r*.78, 7.8), (r*.5, 9.6), (0, 10.4)], n, 'copper', cap=False)
    a = np.arange(16)*math.pi/8
    c = np.stack([np.cos(a), 0*a, np.sin(a)], 1)
    k.bars(c*r*.99, c*r*.99+(0, 10.5, 0), .3, steel, 1.1)
    k.bars(c*r*.74+(0, 6.5, 0), c*r*1.02+(0, 9.8, 0), .24, steel)
    for y, w in ((10.4, 1.), (7., .4)):
        t = np.linspace(0, 2*math.pi, n+1)
        k.line(np.stack([r*np.cos(t), 0*t+y, r*np.sin(t)], 1), w, steel, .5)
    t = np.linspace(0, 2*math.pi, n+1)
    k.line(np.stack([r*1.03*np.cos(t), 0*t+10.4, r*1.03*np.sin(t)], 1), .16, ('lamp', GOLD))


def crown_wedge(k, w=24., d=17., h=16.):
    """A sloping glass roof over a winter garden, high at the front."""
    fine = k.fine
    steel = (P, rgb(120, 150, 150))
    x0, x1, z0, z1 = -w/2, w/2, -d/2, d/2
    q = [(x0, 1., z0), (x1, 1., z0), (x1, h, z1), (x0, h, z1)]
    k.poly(q[::-1], 'soot')
    k.poly([(x, y-.1, z) for x, y, z in q], 'soot', uv=[(1, 0)]*4)
    k.poly([(x0, 0, z1), (x1, 0, z1), (x1, h, z1), (x0, h, z1)], 'glass', uv=[(-7, 0)]*4)
    for x, s in ((x1, 1), (x0, -1)):
        p = [(x, 0, z1), (x, 0, z0), (x, 1., z0), (x, h, z1)]
        k.poly(p if s > 0 else p[::-1], 'glass', uv=[(-7, 0)]*4)
    k.poly([(x1, 0, z0), (x0, 0, z0), (x0, 1., z0), (x1, 1., z0)], steel)
    n = 13 if fine else 5
    x = np.linspace(x0, x1, n)
    k.bars(np.stack([x, 0*x+1., 0*x+z0], 1), np.stack([x, 0*x+h, 0*x+z1], 1), .2, steel, .4)
    k.bars(np.stack([x, 0*x, 0*x+z1], 1), np.stack([x, 0*x+h, 0*x+z1], 1), .2, steel, .4, up=(0, 0, 1))
    for f in np.linspace(0, 1, 6 if fine else 3):
        k.bars([(x0, 1+(h-1)*f, z0+d*f)], [(x1, 1+(h-1)*f, z0+d*f)], .24, steel)
    k.box(x0-.2, h-.5, z1-.3, x1+.2, h+.4, z1+.3, steel)


def lobby(k, w=14.):
    """A canopy, revolving doors, a name in steel letters: put before a tower's foot."""
    steel = (P, rgb(200, 206, 206))
    k.sheet([[(x, 4.6+.9*math.sin(t), 5.5*(1-math.cos(t))) for t in np.linspace(0, math.pi/2, 7)] for x in (-w/2, w/2)], steel, two=True)
    for x in (-w/2+.6, 0, w/2-.6):
        k.tube([(x, 0, 4.8), (x, 5.2, 4.8)], .16, 'chrome', 8 if k.fine else 4)
    for x in (-3., 3.):
        k.lathe([(1.4, 0), (1.4, 2.9)], 16 if k.fine else 8, 'glass', (x, 0, .8), cap=False)
        k.lathe([(1.5, 2.9), (1.5, 3.3), (0, 3.31)], 16 if k.fine else 8, steel, (x, 0, .8))
    k.letters('MERIDIAN QUAY', 0, 3.6, 5.55, .7, 'chrome', deep=.08, neon=SKY)



