"""Things of Marlowe Books: shelves full by the metre, piles, a cat, a lamp of green glass. Metres, the front to +z, on y = 0, corners to the millimetre."""
import math
from random import Random

import numpy as np

from kit import rgb
from paint_b_books import STRIP_H, STRIP_W, STRIPS, TALL
from room_kit import LIT, SHINY
from room_things import BLACK, BRASS, STEEL, dyed, thing
from things_b import named

TAU = math.tau
LEAVES = [('stucco', rgb(214, 200, 168)), ('stucco', rgb(196, 178, 140)), ('stucco', rgb(226, 214, 186))]
LONG = .94                                                    # what one row of books measures


def _back(k, strip, b, w, h, z, x=0.):
    """The back of a book of a strip, w wide and h high, its left foot at x, 0, z."""
    m = f'@books_b{strip}'
    e = .8/STRIP_W
    u0, u1, v = b['x0']/STRIP_W+e, b['x1']/STRIP_W-e, 1-b['h']/TALL+.006
    q = np.array([(x, 0, z), (x+w, 0, z), (x+w, h, z), (x, h, z)])
    k._put(q, np.tile((0, 0, 1.), (4, 1)), (m, None, 0), 1., np.array([(u0, 1), (u1, 1), (u1, v), (u0, v)]), [(0, 1, 2), (0, 2, 3)])


def _book(k, strip, b, x, z, r, deep=.15, scale=1., sides=(True, True)):
    w, h = (b['x1']-b['x0'])/STRIP_W*LONG*scale, b['h']*scale
    _back(k, strip, b, w-.001, h, z, x)
    c = ('cloth', rgb(*b['c']))
    k.quads([q for q, there in zip(([(x, 0, z-deep), (x, 0, z), (x, h, z), (x, h, z-deep)], [(x+w-.001, 0, z), (x+w-.001, 0, z-deep), (x+w-.001, h, z-deep), (x+w-.001, h, z)]), sides) if there], c)
    k.quads([[(x, h-.002, z-.004), (x+w-.001, h-.002, z-.004), (x+w-.001, h-.002, z-deep), (x, h-.002, z-deep)]], LEAVES[r.randrange(3)], ao=.8)
    return w


def _rows():
    for i in range(8):
        def full(k, i=i):
            """A shelf without a gap: one strip, begun somewhere else each time, the books pushed in as people push them."""
            r = Random(60+i)
            books = STRIPS[i % 4]
            j = r.randrange(len(books))
            books = books[j:]+books[:j]
            x, line = -LONG/2, []
            for b in books:
                w = (b['x1']-b['x0'])/STRIP_W*LONG
                if x+w > LONG/2+.001:
                    break
                line.append((b, x, r.choice((-.004, -.004, -.004, -.010, -.016, -.034))))
                x += w
            for j, (b, x, z) in enumerate(line):              # a side is only there where it can be seen
                near = [line[q] if 0 <= q < len(line) else None for q in (j-1, j+1)]
                _book(k, i % 4, b, x, z, r, sides=[q is not None and (q[0]['h'] < b['h']-.012 or q[2] < z-.005) for q in near])
        named(f'shelf_b{i}', full)
    for i in range(4):
        def flat(k, i=i):
            """The same for shelves over our heads: one picture, whose dark is the shadow of the shelf."""
            k.picture(f'books_b{i}', -LONG/2, 0, LONG/2, TALL, 0)
        named(f'high_b{i}', flat)
    for i in range(6):
        def loose(k, i=i):
            """One that has been sold from: a gap, a few that lean, a few that lie."""
            r = Random(80+i)
            s = (i+1) % 4
            books = STRIPS[s][:]
            r.shuffle(books)
            x, stop = -LONG/2, LONG/2-r.uniform(.05, .22)
            lie = r.uniform(-.2, .15)
            while books and x < stop:
                b = books.pop()
                w, h = (b['x1']-b['x0'])/STRIP_W*LONG, b['h']
                if lie is not None and x > lie:               # a heap in the middle of it
                    y = 0.
                    for q in range(r.randrange(3, 7)):
                        c = books.pop()
                        t, l = (c['x1']-c['x0'])/STRIP_W*LONG, c['h']
                        with k.at(x+l+.004, y, -r.uniform(0, .02), roll=90):
                            _book(k, s, c, 0, 0, r, .14)
                        y += t
                        if y > .2:
                            break
                    x += .268
                    lie = None
                    continue
                if x+w > stop:
                    break
                _book(k, s, b, x, -r.uniform(0, .02), r)
                x += w
            for q in range(2):                                # against the last of them
                if len(books) and x+.09 < LONG/2:
                    b = books.pop()
                    a = r.uniform(9, 17)
                    w = (b['x1']-b['x0'])/STRIP_W*LONG
                    with k.at(x+.002+b['h']*math.sin(math.radians(a)), 0, -.01, roll=a):
                        _book(k, s, b, 0, 0, r)
                    x += w/math.cos(math.radians(a))+.004
        named(f'gaps_b{i}', loose)
    for i in range(6):
        def pile(k, i=i):
            """A heap on the floor, on a stair, on a chair: the largest are not at the bottom."""
            r = Random(120+i)
            s = i % 4
            books = STRIPS[s][:]
            r.shuffle(books)
            y = 0.
            for b in books[:(5, 8, 11, 6, 9, 14)[i]]:
                t, l = (b['x1']-b['x0'])/STRIP_W*LONG, b['h']
                with k.at(r.uniform(-.012, .012), y, r.uniform(-.012, .012), turn=r.uniform(-13, 13)+(180 if r.random() < .25 else 0)):
                    with k.at(l/2, 0, .075, roll=90):
                        _book(k, s, b, 0, 0, r, .15)
                    k.quads([[(-l/2, t-.001, .073), (l/2, t-.001, .073), (l/2, t-.001, -.075), (-l/2, t-.001, -.075)]], ('cloth', rgb(*b['c'])))
                y += t
        named(f'pile_b{i}', pile)


_rows()


@thing
def book_open(k):
    """Open, its leaves in two waves."""
    for s in (-1, 1):
        g = np.array([[(s*x, .006+.018*math.sin(min(1., x/.05)*math.pi/2)*(1-.55*x/.135), z) for z in (-.10, .10)] for x in np.linspace(0, .135, 8)])
        uv = np.array([[(.5+s*x/.27, v) for v in (0., 1.)] for x in np.linspace(0, .135, 8)])
        k.sheet(g, ('@leaves_b', None), uv=uv, flip=s > 0)
        k.box(min(0, s*.14), 0, -.104, max(0, s*.14), .004, .104, ('cloth', rgb(60, 40, 34)), 'd')
        k.box(min(s*.02, s*.135), .004, -.10, max(s*.02, s*.135), .012, .10, LEAVES[0], 'du')


@thing
def carton_b(k):
    """A box that once held bananas."""
    m = ('stucco', rgb(170, 128, 82))
    for s in (-1, 1):
        k.box(s*.24-.004, 0, -.17, s*.24+.004, .22, .17, m, 'd')
        k.box(-.24, 0, s*.17-.004, .24, .22, s*.17+.004, m, 'd')
        with k.at(s*.244, .22, 0, roll=-s*38):
            k.box(-.002, 0, -.165, .002, .11, .165, m)
    k.box(-.236, 0, -.166, .236, .03, .166, m, 'd')
    r = Random(8)
    s = 2
    books = [b for b in STRIPS[s] if b['h'] < .21]
    for z in (.13, -.02):
        x = -.225
        for b in books if z > 0 else books[::-1]:
            w = (b['x1']-b['x0'])/STRIP_W*LONG
            if x+w > .226:
                break
            with k.at(0, .03, 0):
                _book(k, s, b, x, z, r, .12)
            x += w


@thing
def spinner_b(k):
    """A turning rack of paperbacks, bent by the summer of 1976."""
    wire = ('gloss', rgb(228, 224, 212))
    k.lathe([(.22, 0), (.22, .02), (.05, .04), (.022, .06), (.022, 1.62), (0, 1.63)], 16, ('gloss', rgb(60, 60, 62)), cap=False)
    r = Random(5)
    for lv in range(5):
        y = .22+lv*.27
        for a in range(6):
            with k.at(0, y, 0, turn=a*60+lv*7):
                k.box(-.06, 0, .10, .06, .004, .185, wire)
                for s in (-.058, .058):
                    k.tube([(s, .002, .185), (s, .055, .187)], .0022, wire, 4)
                k.tube([(-.06, .055, .187), (.06, .055, .187)], .0022, wire, 4)
                n = r.randrange(1, 5)
                for q in range(n):
                    with k.at(0, .005, .112+.016*q, tilt=-7):
                        k.box(-.0555, 0, -.013, .0555, .172, 0, LEAVES[r.randrange(3)], 'f')
                        k.picture(f'cover_b{(lv*5+a*3+(q == n-1)) % 8}', -.0555, 0, .0555, .172, .0005)


@thing
def banker(k):
    """The lamp on the desk: green glass, a brass foot, a chain."""
    k.lathe([(.085, 0), (.088, .008), (.05, .020), (.014, .032), (.009, .06), (.009, .27)], 20, BRASS, cap=False)
    k.tube([(0, .27, 0), (0, .31, .0), (0, .335, .03)], .007, BRASS, 7)
    a = np.linspace(-1.9, 1.35, 12)
    for m, d, flip in ((('gloss', rgb(20, 104, 58), LIT), .0, False), (('stucco', rgb(255, 236, 196), LIT), -.003, True)):
        g = np.array([[(x, .305+(.062+d)*math.cos(t), .055+(.062+d)*math.sin(t)) for x in np.linspace(-.125, .125, 5)] for t in a])
        k.sheet(g, m, flip=flip, ao=.08 if d == 0 else .40)
    for x in (-.125, .125):
        k.box(x-.003, .295, .0, x+.003, .345, .10, BRASS)
    k.tube([(.05, .30, .08), (.05, .20, .085)], .0012, BRASS, 4)


def limb(k, path, radii, u0=0., u1=1., n=14, flat=1., pic='fur_b'):
    """A round thing of fur along a line: u runs along it, v round it, the back at a quarter."""
    p = np.asarray(path, float)
    q = np.linspace(0, len(p)-1, max(2, (len(p)-1)*4+1))
    i = np.minimum(q.astype(int), len(p)-2)
    f = (q-i)[:, None]
    m = np.gradient(p, axis=0)                                # Hermite between the points given
    h = lambda t: (2*t**3-3*t**2+1, t**3-2*t**2+t, -2*t**3+3*t**2, t**3-t**2)                             # noqa: E731
    c0, c1, c2, c3 = h(f)
    way = c0*p[i]+c1*m[i]+c2*p[i+1]+c3*m[i+1]
    r = np.interp(q, np.arange(len(p)), radii)
    t = np.gradient(way, axis=0)
    t /= np.linalg.norm(t, axis=1, keepdims=True)
    side = np.cross((0, 1, 0), t)
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    up = np.cross(t, side)
    w = np.linspace(0, TAU, n+1)
    g = way[:, None]+r[:, None, None]*(np.cos(w)[None, :, None]*side[:, None]+flat*np.sin(w)[None, :, None]*up[:, None])
    uv = np.stack(np.meshgrid(np.linspace(u0, u1, len(way)), w/TAU, indexing='ij'), 2)
    k.sheet(g, ('@'+pic, None), uv=uv, flip=True, along=True)


@thing
def cat_b(k):
    """Marlowe: a tabby, asleep in a ring, his chin on his tail."""
    pale, dark, pink = ('cloth', rgb(214, 204, 188)), ('cloth', rgb(44, 38, 36)), ('cloth', rgb(196, 130, 122))
    ring = lambda a, r, y, rx=1.35: (rx*r*math.cos(math.radians(a)), y, r*math.sin(math.radians(a)))      # noqa: E731
    limb(k, [ring(140, .070, .052), ring(172, .072, .072), ring(210, .070, .084), ring(250, .066, .088), ring(290, .064, .085), ring(328, .066, .076), ring(0, .070, .064), ring(28, .074, .058)],
         [.004, .062, .084, .090, .088, .078, .062, .044], 0, 1, 16, .98)
    limb(k, [ring(205, .050, .050), ring(168, .064, .058), ring(128, .080, .046), ring(100, .098, .026)], [.03, .070, .058, .014], .2, .5, 12)       # his haunch
    limb(k, [ring(165, .108, .024), ring(140, .134, .024), ring(112, .146, .023), ring(84, .146, .023), ring(58, .142, .022), ring(36, .132, .020)], [.017, .022, .022, .021, .019, .007], 0, 1, 10)
    limb(k, [(-.05, .030, .035), (.0, .040, .040), (.06, .034, .035)], [.03, .046, .03], .3, .5, 10)
    with k.at(.078, .066, .084, turn=8, tilt=18, scale=1.08):       # the head
        g, uv = np.zeros((15, 10, 3)), np.zeros((15, 10, 2))
        for i in range(15):
            for j in range(10):
                t, u = TAU*i/14, math.pi*j/9
                z = math.sin(u)*math.sin(t)
                g[i, j] = (.050*math.sin(u)*math.cos(t)*(1+.10*max(0, -z)), .041*math.cos(u), .049*z+(.010*max(0, z)**2))
                uv[i, j] = .5+.46*math.sin(u)*math.cos(t), .5-.46*z
        k.sheet(g, ('@face_b', None), uv=uv, around=True)
        k.lathe([(0, -.010), (.017, -.008), (.021, .001), (.013, .010), (0, .012)], 10, pale, (0, -.012, .044), cap=False)
        k.box(-.004, -.006, .062, .004, -.001, .066, pink)
        for sd in (-1, 1):
            a, b, c, tip = (sd*.012, .034, .012), (sd*.046, .016, .006), (sd*.028, .026, -.018), (sd*.040, .068, .000)     # an ear
            for q, m in (((a, b, tip), pink), ((b, c, tip), ('cloth', rgb(110, 94, 82))), ((c, a, tip), ('cloth', rgb(110, 94, 82)))):
                k.poly(q if sd > 0 else q[::-1], m)
            k.tube([(sd*.012, .010, .048), (sd*.021, .006, .047), (sd*.030, .010, .040)], .0014, dark, 4)
            for q in (-1, 1):
                k.tube([(sd*.012, -.012+.003*q, .056), (sd*.056, -.016+.012*q, .054)], .0008, pale, 3, cap=False)
    limb(k, [(.155, .034, .02), (.150, .022, .07), (.128, .018, .108)], [.024, .022, .015], .1, .4, 9)       # a paw before his chin


@thing
def cushion_b(k):
    """A jersey, folded, that has become a bed."""
    k.box(-.24, 0, -.15, .24, .030, .15, ('cloth', rgb(150, 60, 44)), bevel=.014)
    k.box(-.235, .030, -.145, .235, .052, .14, ('cloth', rgb(160, 66, 48)), bevel=.011)


@thing
def typewriter_b(k):
    m = ('gloss', rgb(26, 28, 30), SHINY)
    k.box(-.16, .012, -.15, .16, .055, .16, m, bevel=.012)
    k.box(-.15, .05, -.15, .15, .135, .02, m, bevel=.03)
    for j in range(4):
        for i in range(10):
            k.lathe([(.0075, .0), (.0075, .004), (0, .0045)], 8, ('gloss', rgb(230, 224, 206)), (-.115+i*.0245+j*.006, .062+.012*(3-j), .045+j*.027), cap=False)
    k.tube([(-.185, .150, -.09), (.185, .150, -.09)], .019, ('rubber', rgb(255, 255, 255)), 12)
    for s in (-1, 1):
        k.tube([(s*.185, .150, -.09), (s*.205, .150, -.09)], .013, BLACK, 10)
    k.sheet([[(x, .155+.10*t, -.108-.05*t*t) for x in (-.10, .10)] for t in np.linspace(0, 1.6, 5)], ('stucco', rgb(238, 234, 222)), two=True)


@thing
def till_old(k):
    """A cash register of brass and mahogany that stops at nineteen shillings; under its flap lies a biscuit tin."""
    k.box(-.21, 0, -.19, .21, .11, .20, ('oak', rgb(120, 66, 40), SHINY), bevel=.01)
    k.box(-.18, .015, .20, .18, .095, .208, ('oak', rgb(140, 80, 48), SHINY), 'b', bevel=.004)
    k.box(-.03, .05, .208, .03, .062, .222, BRASS, 'b')
    k.plate([(-.19, .11), (.19, .11), (.19, .30), (.15, .40), (-.15, .40), (-.19, .30)], [], -.17, .02, BRASS, back=True, edge=True)
    for j in range(3):
        with k.at(0, .125+.036*j, .165-.05*j):
            for i in range(8):
                k.tube([(-.13+i*.037, -.02, -.03), (-.13+i*.037, .012, .0)], .003, STEEL, 4)
                k.lathe([(.0125, .010), (.0125, .016), (0, .018)], 10, ('gloss', rgb(236, 230, 214)), (-.13+i*.037, 0, 0), cap=False)
    k.box(-.13, .32, .021, .13, .375, .023, ('gloss', rgb(20, 20, 22), SHINY), 'b')
    for i, w in enumerate((.04, .04)):
        k.box(-.06+i*.07, .328, .023, -.02+i*.07, .368, .025, ('gloss', rgb(240, 234, 214)), 'b')


@thing
def gas_fire(k):
    """Three white grates in a brown frame, lit: the origin is the hearth, its back at z = 0."""
    k.box(-.28, .04, 0, .28, .60, .14, ('gloss', rgb(150, 126, 92)), bevel=.014)
    k.box(-.30, .60, -.01, .30, .63, .17, ('oak', rgb(110, 70, 44), SHINY), bevel=.006)
    k.box(-.245, .10, .14, .245, .50, .150, STEEL, 'b')
    k.box(-.225, .12, .150, .225, .48, .152, ('gloss', rgb(40, 22, 16)), 'b')
    for i in range(4):
        x = -.166+i*.111
        k.box(x-.046, .14, .152, x+.046, .46, .164, ('stucco', rgb(255, 128, 40), LIT), 'b', ao=.13)
        for j in range(7):
            k.box(x-.040, .155+j*.043, .164, x+.040, .167+j*.043, .170, ('stucco', rgb(240, 206, 180)), 'b')
        k.box(x-.046, .14, .164, x+.046, .19, .167, ('stucco', rgb(70, 90, 255), LIT), 'b', ao=.025)
    for q in range(6):
        k.tube([(-.24, .15+q*.06, .185), (.24, .15+q*.06, .185)], .0025, STEEL, 4)
    k.lathe([(.016, 0), (.014, .012), (0, .013)], 10, BLACK, (.255, .636, .10), cap=False)
    k.tube([(.28, .06, .05), (.34, .05, .04), (.36, .0, .03)], .008, ('copper', rgb(200, 140, 100)), 6)


@thing
def wing_chair(k):
    """An armchair that has read more than most: wings, a cushion with a dent, a rug over one arm."""
    m, wood = ('cloth', rgb(96, 108, 78)), ('oak', rgb(70, 46, 32))
    for x in (-.30, .30):
        for z in (-.28, .28):
            k.tube([(x, 0, z), (x*.97, .14, z*.96)], [.015, .024], wood, 7)
    k.box(-.36, .12, -.34, .36, .30, .34, m, 'd', bevel=.03)
    k.box(-.26, .30, -.22, .26, .43, .36, ('cloth', rgb(108, 120, 86)), 'd', bevel=.05)
    with k.at(0, .30, -.26, tilt=-11):
        k.box(-.31, 0, -.10, .31, .80, .06, m, bevel=.06)
        for s in (-1, 1):
            with k.at(s*.30, .30, .05, turn=-s*16):
                k.box(-.035, 0, -.10, .035, .46, .15, m, bevel=.03)
    for s in (-1, 1):
        k.box(s*.32-.055, .28, -.26, s*.32+.055, .53, .34, m, bevel=.03)
        k.tube([(s*.32, .535, -.26), (s*.32, .54, .34)], .062, m, 12)
    k.box(.255, .50, -.05, .392, .612, .22, ('cloth', rgb(150, 50, 44)), 'd', bevel=.014)
    k.box(.385, .30, -.05, .398, .60, .22, ('cloth', rgb(150, 50, 44)), 'l')
    for q in range(4):
        k.box(.386, .33+q*.07, -.052, .400, .35+q*.07, .222, ('cloth', rgb(206, 176, 90)), 'l')


@thing
def lamp_tall(k):
    """A standard lamp with a fringe."""
    k.lathe([(.15, 0), (.15, .02), (.05, .045), (.02, .06), (.024, .30), (.016, .34), (.022, .80), (.015, .84), (.014, 1.40)], 14, ('oak', rgb(96, 58, 36), SHINY), cap=False)
    k.lathe([(.235, 1.32), (.20, 1.46), (.13, 1.60)], 20, ('cloth', rgb(240, 186, 116), LIT), ao=.17, cap=False)
    k.lathe([(.13, 1.60), (.20, 1.46), (.234, 1.32)], 20, ('cloth', rgb(255, 214, 150), LIT), ao=.24, cap=False)
    for i in range(40):
        a = TAU*i/40
        k.box(.234*math.cos(a)-.004, 1.275, .234*math.sin(a)-.004, .234*math.cos(a)+.004, 1.325, .234*math.sin(a)+.004, ('cloth', rgb(196, 140, 74)), 'ud')


@thing
def shade_b(k):
    """A shade of white enamel, green outside, on a long flex; the origin is the ceiling, the bulb hangs at -1.02."""
    k.lathe([(.05, 0), (.045, -.03), (.008, -.035)][::-1], 12, ('gloss', rgb(230, 224, 206)), cap=False)
    k.tube([(0, -.03, 0), (0, -.88, 0)], .004, ('fabric', rgb(120, 90, 60)), 5)
    k.lathe([(.17, -1.03), (.165, -1.02), (.12, -.965), (.045, -.925), (.030, -.90), (.028, -.86), (0, -.855)], 20, ('gloss', rgb(30, 66, 48), SHINY), cap=False)
    k.lathe([(0, -.93), (.05, -.932), (.118, -.968), (.164, -1.024)], 20, ('gloss', rgb(250, 240, 214), LIT), ao=.10, cap=False)
    k.lathe([(0, -1.035), (.026, -1.025), (.034, -.995), (.026, -.965), (.014, -.94)], 12, ('stucco', rgb(255, 224, 170), LIT), ao=.85, cap=False)


@thing
def steps_b(k):
    """A library ladder, its hooks over a rail at 3.0 m; it leans out .55 m at the foot. The wall is at z = 0."""
    wood = ('oak', rgb(150, 104, 66), SHINY)
    for s in (-1, 1):
        k.bars([(s*.21, .0, .62)], [(s*.19, 3.08, .10)], .024, wood, .055, up=(0, 0, 1), caps=True)
        k.tube([(s*.19, 3.02, .13), (s*.19, 3.10, .09), (s*.19, 3.10, .02), (s*.19, 3.04, .0)], .008, BRASS, 6)
    for i in range(10):
        y = .28+i*.29
        z = .62-.52*y/3.08
        k.box(-.20, y-.012, z-.045, .20, y+.012, z+.045, wood, bevel=.004)


@thing
def spike_b(k):
    """Bills on a nail."""
    k.lathe([(.045, 0), (.045, .010), (0, .012)], 14, BLACK, cap=False)
    k.tube([(0, .01, 0), (0, .16, 0)], .0015, STEEL, 5)
    r = Random(3)
    for i in range(12):
        with k.at(0, .02+i*.007, 0, turn=r.uniform(-50, 50)):
            k.box(-.045, 0, -.07, .045, .002, .06, ('stucco', r.choice((rgb(240, 236, 224), rgb(230, 216, 180), rgb(236, 206, 200)))))


assert STRIP_H
