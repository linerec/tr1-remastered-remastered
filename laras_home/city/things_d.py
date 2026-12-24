"""Small things of the library, the seamen's church and Mrs Pellow's kitchen (places_d.py), beside those of room_things.py."""
import math
from random import Random

import numpy as np

import paint_d
from kit import rgb
from room_kit import ALWAYS, DYE, LIT, SHINY
from room_things import thing

PI, TAU = math.pi, math.tau
BRASS, STEEL, BLACK = 'gilt', 'chrome', ('gloss', rgb(18, 18, 20))
OAK = ('oak', rgb(214, 170, 120))
OAKD = ('oak', rgb(170, 126, 88))
BEIGE = ('gloss', rgb(206, 198, 174))
PAGES = ('stucco', rgb(226, 214, 184))
assert DYE and ALWAYS


# ==================================================================================================== the library
def books(k, i, y, z):
    """Row i of paint_d.row_of: every book a body of its own, its back a slice of the painted row. Their backs stand at z."""
    face, uv, top, side = [], [], [], {}
    rows = paint_d.row_of(i)
    for n, (a, b, h, d, c, new) in enumerate(rows):
        x0, x1 = a-paint_d.ROW/2+.0004, b-paint_d.ROW/2-.0004
        q = z-(.004 if n % 3 else .010)
        face.append([(x0, y, q), (x1, y, q), (x1, y+h, q), (x0, y+h, q)])
        t = 1-h/paint_d.HIGH
        uv.append([(a/paint_d.ROW, 1), (b/paint_d.ROW, 1), (b/paint_d.ROW, t), (a/paint_d.ROW, t)])
        top.append([(x0, y+h, q), (x1, y+h, q), (x1, y+h, q-d), (x0, y+h, q-d)])
        for s, m in ((-1, n-1), (1, n+1)):                  # a side shows only over a lower neighbour or a gap
            near = 0 <= m < len(rows) and abs((rows[m][1]-a) if s < 0 else (rows[m][0]-b)) < .003
            low = rows[m][2] if near else 0.
            if h-low > .012:
                x = x0 if s < 0 else x1
                f = [(x, y+low, q-d), (x, y+low, q), (x, y+h, q), (x, y+h, q-d)]
                side.setdefault(c, []).append(f if s < 0 else f[::-1])
    k.quads(face, (f'@d_spines{i}', None), uv=uv)
    k.quads(top, PAGES)
    for c, f in side.items():
        k.quads(f, ('cloth', rgb(*c)))


def bay(k, order, gaps=()):
    """Six shelves of an oak case, full of books: .75 wide, 2.2 high, its back at z = 0."""
    w, deep = .75, .25
    k.boxes([(-w/2, 0, 0, -w/2+.018, 2.2, deep), (w/2-.018, 0, 0, w/2, 2.2, deep)], OAKD, 'bd')
    k.box(-w/2, 0, 0, w/2, .09, deep-.012, OAKD, 'bd')
    k.rect(-w/2, .09, w/2, 2.2, .004, OAKD, .45)
    k.boxes([(-w/2+.018, .09+j*.345-.02 if j else .07, 0, w/2-.018, .09+j*.345, deep-.004) for j in range(7)], OAK, 'blr')
    for j, i in enumerate(order):
        if i is not None:
            books(k, i, .09+j*.345, deep-.016)
    for j, x0, x1 in gaps:                                  # some lie down
        r = Random(j)
        y = .09+j*.345
        for q in range(4):
            c = paint_d.CLOTHS[r.randrange(12)]
            k.box(x0+r.uniform(0, .02), y+q*.032, .05, x1-r.uniform(0, .02), y+q*.032+.030, .215, ('cloth', rgb(*c)), 'd')


for _i, (_o, _g) in enumerate((((3, 0, 1, 2, 4, 5), ()), ((1, 2, 0, 4, 3, 1), ()), ((0, 1, 3, 0, 2, 4), ()), ((2, 3, 5, 1, None, 0), ((4, -.30, -.06), (4, .04, .28))))):
    def _bay(k, o=_o, g=_g):
        bay(k, o, g)
    _bay.__name__ = f'd_bay{_i}'
    thing(_bay)


@thing
def d_chair(k):
    """A reading room chair: oak, a leather seat, a back with a slot to carry it by."""
    m = OAK
    for x in (-.20, .20):
        k.tube([(x, 0, .20), (x, .44, .19)], [.016, .021], m, 6)
        k.tube([(x, 0, -.23), (x*.98, .44, -.19), (x*.95, .90, -.265)], [.016, .021, .016], m, 6)
        k.box(min(x*1.0, x)-.011, .20, -.20, max(x*1.0, x)+.011, .235, .19, m)
    k.box(-.215, .40, -.205, .215, .445, .215, m, '', bevel=.006)
    k.box(-.185, .445, -.175, .185, .468, .195, ('cloth', rgb(96, 34, 28)), 'd', bevel=.012)
    k.box(-.20, .21, .185, .20, .235, .205, m)
    with k.at(0, .66, -.226, tilt=-9):
        k.box(-.19, .10, -.010, .19, .245, .012, m, '', bevel=.006)
        k.box(-.055, .16, .0121, .055, .19, .0126, ('gloss', rgb(28, 18, 12)), 'b')
        for x in (-.10, 0, .10):
            k.box(x-.022, -.20, -.006, x+.022, .10, .006, m, 'ud')


@thing
def d_lamp_green(k):
    """A desk lamp: brass, a trough of green glass, white within."""
    k.lathe([(.075, 0), (.078, .008), (.06, .022), (.014, .032), (.010, .05)], 16, BRASS)
    k.tube([(0, .04, 0), (0, .30, 0), (0, .345, .012)], .007, BRASS, 7)
    k.lathe([(.0, .012), (.012, .010), (.012, 0)][::-1], 8, BRASS, (0, .30, 0), cap=False)
    t = np.linspace(-1.25, 1.25, 9)
    for r, flip, m, ao in ((.074, False, ('gloss', rgb(16, 104, 58), LIT), .13), (.070, True, ('stucco', rgb(255, 226, 176), LIT), .22)):
        g = np.array([[(x, .305+r*math.cos(a), r*math.sin(a)) for a in t] for x in (-.135, .135)])
        k.sheet(g, m, flip=not flip, ao=ao)
    for s in (-1, 1):
        q = [(s*.135, .305+.074*math.cos(a), .074*math.sin(a)) for a in t]
        k.poly(q[::-1] if s < 0 else q, ('gloss', rgb(16, 104, 58), LIT), .13)
        k.lathe([(.008, 0), (.010, .006), (0, .010)], 8, BRASS, (s*.10, .378, 0), cap=False)
    k.tube([(-.11, .318, 0), (.11, .318, 0)], .011, ('stucco', rgb(255, 236, 200), LIT), 6, ao=.8)
    k.tube([(.05, .30, .03), (.05, .23, .03)], .0014, BRASS, 4, cap=False)


@thing
def d_globe(k):
    """An opal bowl on three chains; the origin is the ceiling."""
    k.lathe([(.07, 0), (.06, -.025), (.014, -.04)][::-1], 16, BRASS, cap=False)
    k.tube([(0, -.03, 0), (0, -.62, 0)], .008, BRASS, 6)
    for i in range(3):
        a = TAU*i/3
        k.tube([(0, -.60, 0), (.17*math.cos(a), -1.0, .17*math.sin(a))], .004, BRASS, 5, cap=False)
    k.lathe([(0, -1.17), (.09, -1.155), (.155, -1.10), (.185, -1.03), (.188, -.995)], 20, ('stucco', rgb(255, 226, 176), LIT), ao=.25, cap=False)
    k.lathe([(0, -1.16), (.09, -1.145), (.15, -1.09), (.18, -1.03), (.183, -.995)][::-1], 20, ('stucco', rgb(255, 232, 190), LIT), ao=.34, cap=False)
    k.lathe([(.184, -1.004), (.194, -1.0), (.194, -.984), (.184, -.98)], 20, BRASS, cap=False)


@thing
def d_batten(k):
    """A tube of the sixties under the gallery, along x; the origin is what it hangs from."""
    k.box(-.31, -.045, -.028, .31, 0, .028, ('gloss', rgb(222, 218, 204)))
    k.tube([(-.29, -.066, 0), (.29, -.066, 0)], .013, ('stucco', rgb(226, 240, 230), LIT), 8, ao=.62)


@thing
def d_street_globe(k):
    """A white globe on an iron arm, beside a door; the arm comes out of the wall."""
    iron = ('gloss', rgb(20, 28, 26))
    k.box(-.06, -.18, 0, .06, .18, .02, iron, 'b', bevel=.008)
    k.tube([(0, -.10, .02), (0, -.12, .18), (0, -.02, .32), (0, .06, .34)], .016, iron, 8)
    k.tube([(0, .10, .02), (0, .02, .14), (0, -.05, .24)], .009, iron, 6)
    k.lathe([(.05, .05), (.085, .075), (.07, .10)], 14, iron, (0, 0, .34))
    k.lathe([(.06, .09), (.135, .15), (.165, .25), (.135, .35), (.05, .405)], 18, ('stucco', rgb(255, 230, 186), LIT), (0, 0, .34), ao=.34, cap=False)
    k.lathe([(.055, .40), (.05, .43), (.012, .47), (0, .50)], 12, iron, (0, 0, .34), cap=False)


@thing
def d_ladder(k):
    """Runs on a rail along the cases; leans to -z, its foot 0.62 before its head. The head is at 3.0."""
    a, b = np.array([0, .07, .66]), np.array([0, 3.02, .055])
    for x in (-.21, .21):
        k.bars([a+(x, 0, 0)], [b+(x*.86, .16, -.03)], .034, OAK, .062, caps=True)
        with k.at(x+.018, .045, .675, roll=90):
            k.lathe([(.043, 0), (.045, .004), (.045, .020), (.043, .024)], 14, ('gloss', rgb(34, 30, 30)))
        k.tube([(x*.86, 3.02, .07), (x*.86, 3.10, .03), (x*.86, 3.06, -.005)], .009, BRASS, 6)
    for j in range(1, 11):
        p = a+(b-a)*j/10.6
        w = .20-.028*j/10
        k.box(-w, p[1]-.012, p[2]-.045, w, p[1]+.010, p[2]+.045, OAK, '', bevel=.004)


@thing
def d_terminal(k):
    """A beige box with a green mind. The screen is set by whoever puts it there."""
    k.box(-.17, 0, -.15, .17, .035, .14, BEIGE, '', bevel=.008)
    with k.at(0, .20, 0, tilt=-6):
        k.box(-.175, -.155, -.12, .175, .155, .13, BEIGE, '', bevel=.018)
        k.box(-.12, -.11, -.20, .12, .10, -.11, BEIGE, 'f', bevel=.02)
        k.box(-.145, -.115, .128, .145, .125, .134, ('gloss', rgb(60, 58, 52)), 'b')
        k.box(.10, -.142, .13, .14, -.128, .138, ('gloss', rgb(70, 200, 90), ALWAYS), 'b', ao=.05)
    with k.at(0, .012, .29, tilt=5):
        k.box(-.215, -.010, -.08, .215, .014, .08, BEIGE, '', bevel=.006)
        k.boxes([(-.20+i*.0262+(j % 2)*.006, .014, -.062+j*.029, -.20+i*.0262+.021+(j % 2)*.006, .024, -.062+j*.029+.023) for i in range(15) for j in range(4)], ('gloss', rgb(222, 216, 196)), 'd')
        k.box(-.09, .014, .056, .09, .023, .076, ('gloss', rgb(222, 216, 196)), 'd')


for _i in range(4):
    def _rod(k, i=_i):
        """A paper on its stick, hung by the stick's ends; the origin is the stick's middle."""
        k.tube([(0, 0, -.40), (0, 0, .40)], .010, OAK, 7)
        for s, turn in ((1, 90), (-1, -90)):
            with k.at(s*.010, 0, 0, turn=turn, tilt=3 if s > 0 else 3):
                k.picture(f'd_daily{i}', -.20, -.56, .20, -.005, .004)
        k.box(-.008, -.55, -.20, .008, -.005, .20, ('stucco', rgb(208, 200, 180)), 'lr')
    _rod.__name__ = f'd_rod{_i}'
    thing(_rod)
    def _flat(k, i=_i):
        k.box(-.19, 0, -.26, .19, .006, .26, ('stucco', rgb(208, 200, 180)), 'd')
        k.lying(f'd_daily{i}', -.188, -.258, .188, .258, .0066)
    _flat.__name__ = f'd_daily{_i}'
    thing(_flat)


@thing
def d_openbook(k):
    x = np.linspace(-.165, .165, 13)
    y = .0135+.020*np.exp(-((np.abs(x)-.055)/.045)**2)*(np.abs(x) > .002)
    g = np.array([[(a, b, z) for z in (.115, -.115)] for a, b in zip(x, y)])
    uv = np.array([[((a+.165)/.33, v) for v in (1., 0.)] for a in x])
    k.sheet(g, ('@d_openbook', None), uv=uv)
    k.box(-.172, 0, -.120, .172, .006, .120, ('cloth', rgb(44, 60, 84)), 'd')
    k.boxes([(-.165, .006, -.114, .165, .012, .114)], PAGES, 'ud')


@thing
def d_pile(k):
    """Books somebody means to read."""
    r = Random(6)
    y = 0.
    for i in range(5):
        w, d, h = r.uniform(.10, .125), r.uniform(.075, .095), r.uniform(.018, .04)
        with k.at(r.uniform(-.012, .012), y, r.uniform(-.01, .01), turn=r.uniform(-16, 16)):
            c = ('cloth', rgb(*(paint_d.CLOTHS+paint_d.JACKETS)[r.randrange(22)]))
            k.box(-w, 0, -d, w, .003, d, c)
            k.box(-w+.004, .003, -d+.004, w-.004, h-.003, d-.001, PAGES, 'ud')
            k.box(-w, h-.003, -d, w, h, d, c)
            k.box(-w, 0, d-.003, w, h, d, c)
        y += h


@thing
def d_trolley(k):
    """Books come home: two sloping shelves on wheels."""
    iron = ('gloss', rgb(60, 78, 70))
    for x in (-.42, .42):
        k.boxes([(x-.012, .10, -.20, x+.012, 1.0, -.17), (x-.012, .10, .17, x+.012, 1.0, .20), (x-.012, .10, -.20, x+.012, .13, .20), (x-.012, .97, -.20, x+.012, 1.0, .20)], iron)
        for z in (-.17, .17):
            with k.at(x+.012, .05, z, roll=90):
                k.lathe([(.046, 0), (.05, .004), (.05, .020), (.046, .024)], 12, BLACK)
    for y, i in ((.28, 4), (.66, 2)):
        with k.at(0, y, 0, tilt=-14):
            k.box(-.41, -.016, -.18, .41, 0, .19, OAK)
            k.box(-.41, 0, -.18, .41, .24, -.166, OAK, 'd')
            books(k, i, 0., .02)


@thing
def d_kickstool(k):
    """The round stool on hidden wheels that every library had."""
    m = ('gloss', rgb(150, 50, 40))
    k.lathe([(.205, .012), (.20, .10), (.17, .225), (.165, .235)], 22, m)
    k.lathe([(.208, .01), (.212, .02), (.208, .032)], 22, BLACK, cap=False)
    k.lathe([(.168, .232), (.150, .240), (0, .240)], 22, ('rubber', rgb(120, 120, 120)), cap=False)
    k.lathe([(.171, .222), (.176, .230), (.168, .238)], 22, STEEL, cap=False)


@thing
def d_tray(k):
    """A tray of readers' tickets, one pocket for every book that is out."""
    k.box(-.36, 0, -.055, .36, .012, .055, OAK)
    k.boxes([(-.36, .012, -.055, .36, .062, -.048), (-.36, .012, .048, .36, .062, .055), (-.36, .012, -.055, -.352, .062, .055), (.352, .012, -.055, .36, .062, .055)], OAK, 'd')
    r = Random(4)
    c = [rgb(222, 206, 160), rgb(206, 180, 128), rgb(176, 200, 190), rgb(214, 170, 160)]
    for i in range(46):
        x = -.345+i*.0148
        k.box(x, .012, -.044, x+.0095, .068+r.uniform(0, .012), .044, ('stucco', c[i//13 % 4] if i % 13 else rgb(240, 236, 224)), 'd')


@thing
def d_stamp(k):
    """The date stamp and its pad."""
    k.box(-.055, 0, -.035, .055, .012, .035, ('gloss', rgb(46, 46, 50)), 'd', bevel=.003)
    k.box(-.046, .012, -.026, .046, .014, .026, ('cloth', rgb(70, 40, 110)), 'd')
    k.box(.09, 0, -.014, .125, .030, .014, STEEL, 'd')
    k.lathe([(.008, .03), (.008, .05), (.015, .065), (.017, .09), (.010, .104), (0, .106)], 10, ('oak', rgb(110, 40, 26), SHINY), (.107, 0, 0), cap=False)


# Where a Victorian head has its masses: middle, half axes, turn and tilt. Nobody's in particular.
HEAD = [((0, 0, 0), (.074, .104, .088), 0, 0), ((0, -.050, .022), (.056, .052, .060), 0, 0), ((0, .026, .068), (.052, .012, .022), 0, 0),
        ((0, .008, .086), (.0085, .026, .016), 0, -14), ((0, -.013, .098), (.0125, .010, .014), 0, 0), ((0, .064, -.020), (.078, .054, .082), 0, 0), ((.016, .080, .020), (.052, .026, .052), 0, 14),
        ((0, -.090, .056), (.055, .046, .044), 0, 4), ((0, -.130, .058), (.041, .040, .032), 0, 0)]
for _s in (-1, 1):
    HEAD += [((_s*.026, .004, .073), (.015, .0085, .010), 0, 0), ((_s*.036, -.022, .058), (.024, .022, .022), 0, 0), ((_s*.075, -.002, -.004), (.011, .026, .016), _s*14, 0),
             ((_s*.056, .026, -.030), (.026, .052, .050), 0, 0), ((_s*.050, -.062, .036), (.026, .056, .036), _s*30, 0), ((_s*.018, -.043, .086), (.026, .0095, .014), _s*24, 0, -_s*24)]


def head_of(k, m, x, y, z, turn=0., na=60, nb=46, soft=.0028):
    """One skin over all of HEAD, the joints between the masses rounded: from the middle outwards until it is left behind."""
    from kit import turn_matrix
    parts = [(np.array(c), np.array(r), turn_matrix(*t)) for c, r, *t in HEAD]
    u, v = np.meshgrid(np.linspace(-PI, PI, na+1), np.linspace(-PI/2, PI/2, nb+1), indexing='ij')
    d = np.stack([np.cos(v)*np.sin(u), np.sin(v), np.cos(v)*np.cos(u)], -1)

    def field(p):
        q = 0.
        for c, r, R in parts:
            e = np.linalg.norm(((p-c)@R.T)/r, axis=-1)
            q = q+np.exp(-np.clip((e-1)*r.min(), -.2, .2)/soft)
        return -soft*np.log(q)
    lo, hi = np.full(u.shape, .03), np.full(u.shape, .26)
    far = np.linspace(.26, .03, 70)                         # the outermost skin along every ray
    done = np.zeros(u.shape, bool)
    for a_, b_ in zip(far[:-1], far[1:]):
        hit = ~done & (field(d*b_) < 0)
        lo, hi, done = np.where(hit, b_, lo), np.where(hit, a_, hi), done | hit
    for _ in range(12):
        c = (lo+hi)/2
        inside = field(d*c[..., None]) < 0
        lo, hi = np.where(inside, c, lo), np.where(inside, hi, c)
    with k.at(x, y, z, turn=turn):
        k.sheet(d*lo[..., None], m, around=True)


@thing
def d_bust(k):
    """The founder in marble. He looks past everybody to the clock."""
    m = ('gloss', rgb(236, 232, 222))
    k.lathe([(.105, 0), (.11, .02), (.075, .05), (.066, .08), (.085, .11)], 20, m)
    g = []
    for t, (rx, rz, y) in enumerate(((.09, .07, .11), (.19, .11, .15), (.250, .135, .22), (.255, .135, .28), (.215, .125, .33), (.12, .095, .375), (.075, .076, .405), (.064, .068, .44), (.064, .068, .50))):
        g.append([(rx*math.cos(a), y+.016*math.cos(a*2)*(t in (2, 3, 4)), rz*math.sin(a)*(1+.12*(math.sin(a) > 0)*(t in (2, 3)))) for a in np.linspace(0, -TAU, 29)])
    k.sheet(np.array(g).transpose(1, 0, 2), m, around=True)
    for q in range(5):                                      # a cloak thrown over one shoulder
        way = []
        for t in np.linspace(0, 1, 9):
            a, y = 2.75-2.2*t, .345-.028*q-(.135-.012*q)*t
            rx, rz = np.interp(y, [.15, .22, .28, .33, .375], [.19, .250, .255, .215, .12]), np.interp(y, [.15, .22, .28, .33, .375], [.11, .150, .150, .128, .095])
            way.append((rx*math.cos(a), y, rz*math.sin(a)))
        k.tube(way, [.004, .010, .013, .015, .016, .015, .013, .009, .004], m, 7)
    head_of(k, m, 0, .568, .018, turn=6)


@thing
def d_drawer(k):
    """One long drawer of the catalogue, out by its own depth: the front at z = 0, the box behind it."""
    k.box(-.056, -.050, -.012, .056, .050, 0, OAK, '', bevel=.004)
    k.boxes([(-.052, -.045, -.40, -.046, .020, -.012), (.046, -.045, -.40, .052, .020, -.012), (-.052, -.045, -.40, .052, -.040, -.012)], OAKD)
    r = Random(1)
    for i in range(62):
        z = -.022-i*.0057
        h = .036+(.012 if i % 12 == 0 else 0)+r.uniform(0, .002)
        k.box(-.044, -.040, z-.0040, .044, h, z, ('stucco', rgb(236, 226, 196) if i % 12 else rgb(150, 190, 200)), 'd')


for _n, _l, _w in (('h', .27, .020), ('m', .40, .013)):
    def _hand(k, l=_l, w=_w):
        """A hand of the clock, a metre across: points up, turns round the origin."""
        k.poly([(-w, -.08, 0), (w, -.08, 0), (w*1.3, l*.72, 0), (0, l, 0), (-w*1.3, l*.72, 0)], ('gloss', rgb(20, 18, 18)))
        with k.at(0, 0, 0, tilt=90):
            k.lathe([(.030, 0), (.026, .008), (0, .010)], 14, BRASS, cap=False)
    _hand.__name__ = f'd_hand_{_n}'
    thing(_hand)


@thing
def d_plant(k):
    """An aspidistra. It has outlasted four librarians."""
    k.lathe([(.10, 0), (.13, .10), (.15, .22), (.158, .235), (.15, .245), (.135, .22)], 18, ('gloss', rgb(48, 92, 88), SHINY), cap=False)
    k.lathe([(.138, .212), (0, .216)], 18, 'soil', cap=False)
    r = Random(9)
    for i in range(24):
        a, l, lean = i*2.4+r.random()*.4, r.uniform(.30, .56), r.uniform(.16, .44)
        c = ('gloss', rgb(*[int(v*r.uniform(.8, 1.15)) for v in (70, 128, 62)]))
        p = []
        for t, w in ((0, .007), (.25, .012), (.45, .036), (.62, .044), (.8, .034), (.93, .014), (1., .001)):
            q = lean*t*t*1.4
            p.append([(q*math.cos(a)-w*s*math.sin(a), .20+l*t*(1-.22*t*lean*2), q*math.sin(a)+w*s*math.cos(a)) for s in (-1, 1)])
        k.sheet(np.array(p), c, two=True)


# ==================================================================================================== the seamen's church
BIRCH, BLUEW, ENAMEL = ('gloss', rgb(224, 182, 126)), ('cloth', rgb(58, 92, 138)), ('gloss', rgb(236, 238, 236), SHINY)


def hull(k, long, wide, high, bands, sheer=.22, stern=.55, n=24, deck=None, open_=None):
    """A ship's body, bow to +z, its keel at y = 0. bands: (from, to, material) from the keel (0) to the rail (1)."""
    ts = np.linspace(-1, 1, n)

    def at(t, s, side):
        b = wide/2*(max(0., 1-abs(t)**2.4)**.62 if t > 0 else max(0., 1-abs(t)**3.2*(1-stern*min(1, s*1.2)))**.62)
        keel = high*(.42*max(0., t-.55)**2*3.2+.30*max(0., -t-.6)**2*3)
        rail = high*(1+sheer*(t*t if t > 0 else .8*t*t))
        rake = long*.045*s*max(0., t)**4
        q = min(1., s*1.18)
        return side*b*math.sin(PI/2*q)**(.55+.5*abs(t)), keel+(rail-keel)*s, long/2*t+rake
    for side in (1, -1):
        for s0, s1, m in bands:
            m_ = max(2, int((s1-s0)*9)+1)
            g = np.array([[at(t, s, side) for s in np.linspace(s0, s1, m_)] for t in ts])
            k.sheet(g, m, flip=side > 0)
            if open_ and s1 >= 1:
                k.sheet(g*(.93, 1, .985), open_, flip=side < 0)
    if deck:
        a = [at(t, .90, 1) for t in ts]+[at(t, .90, -1) for t in ts[::-1]]
        k.poly([(x*.985, y, z) for x, y, z in a][::-1], deck, n=(0, 1., 0))
    return at


@thing
def d_votive(k):
    """A full-rigged ship as sailors gave them to their churches, four times its size (hang it at a quarter): three masts under all sail."""
    L, W, H = 5.0, 1.05, .95
    black, white, ochre = ('gloss', rgb(28, 30, 34)), ('gloss', rgb(232, 228, 212)), ('gloss', rgb(176, 120, 52))
    spar, rope, sail = ('oak', rgb(190, 140, 90)), ('gloss', rgb(66, 52, 40)), ('stucco', rgb(248, 240, 216))
    at = hull(k, L, W, H, [(0, .42, ('gloss', rgb(120, 50, 40))), (.42, .60, black), (.60, .76, white), (.76, 1., black)], deck=('oak', rgb(206, 160, 104)))
    k.boxes([(s*W*.5-.03 if s > 0 else -W*.5-.012, .63, -1.45+i*.34, s*W*.5+.012 if s > 0 else -W*.5+.03, .74, -1.33+i*.34) for i in range(9) for s in (1, -1)], black)
    for s in (1, -1):
        p = [at(t, 1.0, s) for t in np.linspace(-1, .98, 18)]
        k.tube([(x, y+.01, z) for x, y, z in p], .022, ochre, 5, cap=False)
        p = [at(t, .60, s) for t in np.linspace(-.97, .95, 16)]
        k.tube([(x*1.01, y, z) for x, y, z in p], .012, ochre, 4, cap=False)
    k.box(-.36, .98, -2.42, .36, 1.32, -1.70, white, 'd', bevel=.03)
    k.box(-.40, 1.32, -2.50, .40, 1.36, -1.64, ochre, '', bevel=.015)
    k.boxes([(-.26+i*.19, 1.06, -2.44, -.14+i*.19, 1.22, -2.41) for i in range(3)], 'gilt')
    k.box(-.20, .95, -.30, .20, 1.10, .22, white, 'd', bevel=.02)
    k.boxes([(s*.33-.06, 1.06, z-.16, s*.33+.06, 1.16, z+.16) for s in (1, -1) for z in (-.9, .62)], white)
    tip = (0, 1.86, 3.62)
    k.tube([(0, 1.12, 2.30), (0, 1.52, 3.02), tip], [.050, .036, .014], spar, 7)
    masts = [(1.40, 3.70), (-.05, 4.05), (-1.45, 3.30)]
    line = []
    for q, (z, top) in enumerate(masts):
        rake = -.03*top
        k.tube([(0, .85, z), (0, top*.5, z+rake*.5), (0, top, z+rake)], [.055, .042, .012], spar, 8)
        k.lathe([(.05, 0), (.17, .03), (.17, .05), (.05, .06)], 10, spar, (0, top*.50, z+rake*.5))
        ys = [(.34, .92), (.56, .74), (.74, .56), (.88, .40)]
        for i, (f, half) in enumerate(ys):
            half *= (1, 1.06, .84)[q]
            y, zz = top*f+.16, z+rake*f+.05
            k.tube([(-half, y, zz), (0, y+.012, zz), (half, y, zz)], [.010, .026, .010], spar, 6)
            low = .98+.34 if i == 0 else top*ys[i-1][0]+.20
            wide_ = half*1.0 if i == 0 else ys[i-1][1]*(1, 1.06, .84)[q]*.93
            if q == 2 and i == 0:
                continue
            g = np.array([[((half*.93*(1-v)+wide_*v)*u, y-.03+(low-y)*v+.03*abs(u)*v, zz+.03+.26*half*(1-u*u*.7)*math.sin(PI*min(1, v*.80+.06))) for v in np.linspace(0, 1, 6)] for u in np.linspace(-1, 1, 7)])
            k.sheet(g, sail, flip=True, two=True)
        for s in (1, -1):
            for j in range(5):
                line.append(((s*W*.50, 1.02, z-.12-j*.10), (s*.05, top*.52, z+rake*.5)))
            for j in range(3):
                line.append(((s*W*.47, 1.02, z-.62-j*.08), (0, top*.90, z+rake*.9)))
            for j in range(1, 7):                           # ratlines
                t = j/8
                a, b = (np.array([s*W*.50, 1.02, z-.12-o])*(1-t)+np.array([s*.05, top*.52, z+rake*.5])*t for o in (0, .40))
                line.append((a, b))
    for a, b in (((0, 3.5, 1.30), tip), ((0, 2.6, 1.34), (0, 1.62, 3.2)), ((0, 1.98, 1.37), (0, 1.40, 2.8)), ((0, 3.8, -.16), (0, 1.95, 1.35)), ((0, 2.2, -.09), (0, 1.12, 1.6)), ((0, 3.1, -1.53), (0, 2.1, -.1))):
        line.append((a, b))
    for a, b, c in (((0, 3.35, 1.42), (0, 1.94, 3.42), (0, 1.78, 1.75)), ((0, 2.55, 1.50), (0, 1.74, 3.10), (0, 1.46, 1.85))):
        k.poly([a, c, b], sail)
        k.poly([a, b, c], sail)
    g = np.array([[(.10*math.sin(PI*u), y0+(y1-y0)*u, z) for u, z in ((0, z0), (.5, z0*.97), (1, z0*.94))] for z0, y0, y1 in ((-1.52, 1.52, 2.70), (-2.1, 1.56, 2.92), (-2.75, 1.62, 3.10))])
    k.sheet(g, sail, two=True)
    k.tube([(0, 1.50, -1.46), (0, 1.58, -2.85)], [.026, .012], spar, 6)
    k.tube([(0, 2.62, -1.48), (0, 3.18, -2.70)], [.022, .010], spar, 6)
    k.bars([a for a, b in line], [b for a, b in line], .012, rope)
    with k.at(0, 3.10, -2.66, turn=90):
        k.picture('d_flagno', 0, -.02, .42, .28, 0)
    with k.at(0, 3.10, -2.66, turn=-90):
        k.picture('d_flagno', -.42, -.02, 0, .28, 0)


@thing
def d_lifeboat(k):
    """The model of a rescue boat, sixty centimetres, on its chocks: both ends sharp, a lug sail down, eight oars."""
    white, blue, red = ('gloss', rgb(238, 238, 230), SHINY), ('gloss', rgb(44, 84, 140), SHINY), ('gloss', rgb(186, 54, 42), SHINY)
    wood = ('oak', rgb(214, 164, 108))
    with k.at(0, .05, 0):
        hull(k, .62, .19, .085, [(0, .45, blue), (.45, .85, white), (.85, 1., red)], sheer=.55, stern=0., open_=wood)
        k.boxes([(-.082, .058, -.19+i*.062, .082, .063, -.176+i*.062) for i in range(7)], wood)
        k.box(-.075, .022, -.25, .075, .026, .25, wood)
        for s in (-1, 1):
            k.box(-.045, .06, s*.245-.030, .045, .098, s*.245+.030, white, '', bevel=.008)
            for i in range(4):
                z = -.15+i*.09
                k.tube([(s*.02, .072, z), (s*.10, .084, z+.01), (s*.21, .040, z+.05)], .0024, wood, 5)
                k.box(min(s*.20, s*.25), .024, z+.044, max(s*.20, s*.25), .036, z+.058, wood)
            k.tube([(s*(.098 if abs(t) < .5 else .098*(1-(abs(t)-.5)**2*2.4)), .070+.02*t*t, .28*t) for t in np.linspace(-1, 1, 12)], .003, ('fabric', rgb(214, 200, 160)), 5)
        k.tube([(0, .06, .06), (0, .34, .05)], [.005, .003], wood, 7)
        k.tube([(0, .30, .20), (0, .27, -.10)], [.004, .003], wood, 6)
        for a, b in (((0, .335, .05), (0, .10, .30)), ((0, .335, .05), (.09, .08, .02)), ((0, .335, .05), (-.09, .08, .02))):
            k.bars([a], [b], .0014, ('gloss', rgb(80, 64, 48)))
    k.boxes([(-.05, 0, z-.012, .05, .058, z+.012) for z in (-.15, .15)], ('oak', rgb(120, 80, 50)))


@thing
def d_kirkchair(k):
    """A light chair of birch, a ladder of three for a back, a seat of blue web; a shelf for the hymn book behind."""
    m = BIRCH
    for x in (-.19, .19):
        k.tube([(x, 0, .19), (x*.98, .45, .18)], [.013, .016], m, 6)
        k.tube([(x, 0, -.22), (x*.98, .45, -.18), (x*.95, .90, -.25)], [.013, .016, .012], m, 6)
    for z in (-.18, .18):
        k.tube([(-.19, .40, z), (.19, .40, z)], .011, m, 6, cap=False)
    k.tube([(-.19, .22, .185), (.19, .22, .185)], .009, m, 6, cap=False)
    for x in (-.19, .19):
        k.tube([(x, .18, -.205), (x, .18, .187)], .009, m, 6, cap=False)
    k.box(-.195, .425, -.185, .195, .452, .190, BLUEW, '', bevel=.008)
    k.boxes([(-.18+i*.045, .4525, -.184, -.178+i*.045, .4555, .189) for i in range(1, 8)], ('cloth', rgb(196, 206, 214)), 'd')
    with k.at(0, .66, -.214, tilt=-9):
        k.boxes([(-.185, y, -.006, .185, y+.046, .006) for y in (-.10, .03, .16)], m)
    k.boxes([(-.17, .52, -.30, .17, .53, -.21), (-.17, .53, -.305, .17, .60, -.297)], m)


@thing
def d_pendel(k):
    """A lamp of the sixties: three white shades one in the other, blue within; the origin is the ceiling."""
    k.tube([(0, 0, 0), (0, -.86, 0)], .004, ('gloss', rgb(224, 224, 220)), 5)
    k.lathe([(.05, 0), (.045, -.02), (.008, -.035)][::-1], 14, ENAMEL, cap=False)
    k.lathe([(.05, -.86), (.02, -.84), (.004, -.82)], 14, ENAMEL, cap=False)
    for r, y, h in ((.225, -1.07, .085), (.165, -.98, .070), (.105, -.905, .055)):
        k.lathe([(r, y), (r*.62, y+h)], 26, ENAMEL, cap=False)
        k.lathe([(r*.62, y+h-.003), (r-.004, y)], 26, ('stucco', rgb(206, 226, 246), LIT), ao=.10, cap=False)
    k.lathe([(0, -1.05), (.035, -1.035), (.040, -1.0), (.025, -.95)], 14, ('stucco', rgb(255, 224, 176), LIT), ao=.9, cap=False)


@thing
def d_candle(k):
    """A candle that burns, nine centimetres; the wick's root at the origin of its flame."""
    wax = ('stucco', rgb(250, 240, 214))
    k.lathe([(.0105, 0), (.0105, .078), (.0085, .082), (.004, .080)], 10, wax, cap=False)
    k.lathe([(.0106, .046), (.0106, .078)], 10, ('stucco', rgb(255, 190, 110), ALWAYS), ao=.07, cap=False)
    k.tube([(0, .080, 0), (.001, .090, 0)], .0014, BLACK, 4)


@thing
def d_lick(k):
    """Its flame, by itself, for flames move; the origin is its foot."""
    k.tube([(0, -.004, 0), (.001, .004, 0)], .0014, BLACK, 4)
    k.lathe([(0, 0), (.0052, .008), (.0062, .017), (.0042, .030), (.0016, .043), (0, .050)], 9, ('stucco', rgb(255, 206, 110), ALWAYS), ao=.95, cap=False)


@thing
def d_candle_out(k):
    """One that has not been lit yet, or has gone out."""
    k.lathe([(.0105, 0), (.0105, .080), (.0085, .084), (0, .083)], 10, ('stucco', rgb(250, 242, 222)), cap=False)
    k.tube([(0, .083, 0), (.001, .093, 0)], .0014, BLACK, 4)


@thing
def d_candlebig(k):
    """The one in the middle, which is never let go out."""
    k.lathe([(.036, 0), (.036, .19), (.032, .197), (.016, .190)], 18, ('stucco', rgb(248, 238, 214)), cap=False)
    k.lathe([(.0362, .13), (.0362, .19)], 18, ('stucco', rgb(255, 186, 104), ALWAYS), ao=.08, cap=False)
    k.lathe([(.016, .190), (0, .190)], 14, ('stucco', rgb(255, 206, 130), ALWAYS), ao=.35, cap=False)
    k.lathe([(0, .196), (.0065, .206), (.0078, .218), (.005, .236), (.002, .252), (0, .260)], 10, ('stucco', rgb(255, 206, 110), ALWAYS), ao=.95, cap=False)


# The globe of iron hoops: sixteen cups in two rings and one in the middle. The game puts candles where they say (places_d.py marks them).
GLOBE_R = .34
CUPS = [(GLOBE_R*math.cos(TAU*(i+.5)/9), -.035, GLOBE_R*math.sin(TAU*(i+.5)/9)) for i in range(9)]+[(GLOBE_R*.74*math.cos(TAU*i/7), .20, GLOBE_R*.74*math.sin(TAU*i/7)) for i in range(7)]
CUPS = [CUPS[i] for i in (2, 11, 6, 0, 13, 4, 9, 8, 15, 1, 12, 5, 10, 3, 14, 7)]                      # in the order they are taken


@thing
def d_lysglobe(k):
    """The origin is the middle of the globe, 1.16 over the floor."""
    iron = ('gloss', rgb(34, 36, 40))
    k.lathe([(.24, -1.16), (.23, -1.13), (.05, -1.10), (.022, -1.05), (.020, -.42), (.035, -.38)], 20, iron)
    n = 28
    for y, r in ((-.055, GLOBE_R), (.18, GLOBE_R*.74), (-.24, GLOBE_R*.72)):
        k.tube([(r*math.cos(TAU*i/n), y, r*math.sin(TAU*i/n)) for i in range(n+1)], .006, iron, 6, closed=True)
    for q in range(4):
        a = PI*q/4
        k.tube([(GLOBE_R*math.cos(t)*math.cos(a), GLOBE_R*math.sin(t)-.04, GLOBE_R*math.cos(t)*math.sin(a)) for t in np.linspace(0, TAU, n+1)], .0055, iron, 6, closed=True)
    k.lathe([(.05, -.38), (.075, -.12), (.078, -.105), (.05, -.112), (0, -.112)], 16, iron, cap=False)
    for x, y, z in CUPS:
        k.lathe([(.004, -.022), (.020, -.014), (.024, 0), (.022, .002), (.014, -.004), (0, -.004)], 10, BRASS, (x, y, z), cap=False)


BOARD = (1.06, 1.30)                                          # the oak behind the globe, wide and high
GROVES = [(.70, .47, .27), (.62, .41, .23), (.74, .50, .29), (.66, .44, .25), (.58, .38, .21), (.71, .48, .28), (.64, .42, .24), (.68, .45, .26)]


def oak_glow(k, lit, back=.42):
    """The board behind the candles, brighter by what lit of them give (their places from the globe's middle, which is back
    before it and .30 under the board's own). It glows by itself, for the light of the room is made beforehand."""
    w, h = BOARD
    k.box(-.05, -h/2+.02, -.004, .05, -h/2+.06, -.002, BLACK)         # (lighten() wants something that is not a lamp)
    n = len(GROVES)
    for b, c in enumerate(GROVES):
        x0, x1 = -w/2+w*b/n, -w/2+w*(b+1)/n
        g = np.array([[(x, y, 0) for y in np.linspace(-h/2, h/2, 17)] for x in (x0, (x0+x1)/2, x1)])
        ao = np.zeros(g.shape[:2])
        for x, y, z in lit:
            d2 = (g[..., 0]-x)**2+(g[..., 1]+.30-y-.10)**2+(back+z)**2
            ao += .0105*(back+z)/d2**1.5*.36
        k.sheet(g, ('stucco', rgb(*[int(255*v) for v in c]), ALWAYS), ao=np.minimum(.9, ao))


for _i in range(17):
    def _glow(k, n=_i):
        oak_glow(k, [(0, .10, 0)]*2+CUPS[:n])
    _glow.__name__ = f'd_glow{_i}'
    thing(_glow)


@thing
def d_candlestick(k):
    k.lathe([(.055, 0), (.057, .006), (.030, .018), (.012, .034), (.016, .05), (.010, .07), (.013, .15), (.009, .17), (.024, .186), (.026, .192), (.012, .194), (.012, .186)], 18, BRASS, cap=False)
    k.lathe([(.0105, .186), (.0105, .40), (.0085, .405), (.004, .402)], 10, ('stucco', rgb(250, 242, 222)), cap=False)
    k.lathe([(.0106, .35), (.0106, .40)], 10, ('stucco', rgb(255, 190, 110), ALWAYS), ao=.07, cap=False)
    k.lathe([(0, .406), (.0058, .415), (.0068, .425), (.0046, .441), (.0018, .456), (0, .464)], 9, ('stucco', rgb(255, 206, 110), ALWAYS), ao=.95, cap=False)


@thing
def d_coffeepot(k):
    """Blue enamel, chipped at the spout, never cold."""
    m = ('gloss', rgb(44, 82, 140), SHINY)
    k.lathe([(0, .003), (.088, 0), (.092, .012), (.084, .10), (.064, .19), (.058, .20)], 22, m, cap=False)
    k.lathe([(.060, .20), (.050, .222), (.014, .232), (.012, .244), (.016, .252), (0, .260)], 18, m, cap=False)
    k.lathe([(.0595, .198), (.063, .201), (.0595, .205)], 20, BLACK, cap=False)
    k.tube([(.078, .07, 0), (.118, .11, 0), (.142, .185, 0), (.158, .20, 0)], [.026, .018, .011, .010], m, 9)
    k.tube([(-.064, .185, 0), (-.112, .180, 0), (-.128, .12, 0), (-.112, .055, 0), (-.088, .045, 0)], .009, m, 7)


@thing
def d_waffles(k):
    """Hearts in fives, a pile, under a cloth that does not reach."""
    c = ('stucco', rgb(224, 160, 76))
    k.lathe([(0, .004), (.10, .006), (.155, .016), (.153, .020), (.098, .012), (0, .010)], 24, ('gloss', rgb(238, 238, 232), SHINY), cap=False)
    for q in range(5):
        for i in range(5):
            a = TAU*(i+.18*q)/5
            with k.at(0, .012+q*.011, 0, turn=math.degrees(a)):
                k.poly([(0, .009, .008), (.026, .009, .052), (.038, .009, .084), (.026, .009, .104), (.008, .009, .103), (0, .009, .092), (-.008, .009, .103), (-.026, .009, .104), (-.038, .009, .084), (-.026, .009, .052)][::-1], c)
                k.boxes([(-.030+j*.015, .009, .040+abs(j-2)*.006, -.0275+j*.015, .0115, .096) for j in range(5)]+[(-.026, .009, .056+j*.016, .026, .0115, .0585+j*.016) for j in range(3)], ('stucco', rgb(190, 122, 50)), 'd')
    g = []
    for x in np.linspace(-.185, .012, 13):
        row = []
        for z in np.linspace(-.165, .165, 17):
            q = math.hypot(x, z)
            row.append((x+.010*math.sin(z*30)*(x > -.02), max(.016, .082-1.25*max(0., q-.108)+.0025*math.sin(x*60+z*22)), z))
        g.append(row)
    k.sheet(np.array(g), ('cloth', rgb(226, 230, 234)), flip=True, two=True)
    k.sheet(np.array(g)[10:12]+(0, .0025, 0), ('cloth', rgb(70, 106, 160)), flip=True)


@thing
def d_brunost(k):
    """Brown cheese on its board, and the plane that shaves it."""
    k.box(-.13, 0, -.08, .13, .016, .08, ('oak', rgb(226, 178, 120)), '', bevel=.004)
    k.box(-.09, .016, -.035, .025, .080, .035, ('gloss', rgb(168, 106, 56)), 'd', bevel=.003)
    k.box(-.092, .016, -.037, -.030, .082, .037, ('gloss', rgb(190, 40, 40)), 'd')
    k.boxes([(.045, .017, -.03, .10, .019, .01), (.055, .019, -.022, .108, .021, .018)], ('gloss', rgb(176, 114, 62)), 'd')
    k.box(.055, .024, .034, .115, .026, .060, STEEL)
    k.tube([(.055, .026, .047), (-.02, .030, .056)], .006, ('oak', rgb(150, 96, 60)), 6)


@thing
def d_jam(k):
    """Cloudberries, or what the ship's cook says are cloudberries."""
    k.lathe([(0, .002), (.030, 0), (.033, .006), (.033, .070), (.028, .080)], 14, 'glass', cap=False)
    k.lathe([(0, .005), (.0295, .005), (.0305, .058), (0, .059)], 14, ('gloss', rgb(222, 128, 30)), cap=False)
    k.lathe([(.030, .078), (.031, .092), (0, .094)], 14, ('gloss', rgb(220, 60, 50)), cap=False)
    k.box(-.024, .022, .0325, .024, .050, .035, ('stucco', rgb(240, 236, 220)), 'b')


for _n, _p in (('no', 'd_flagno'), ('se', 'd_flagse')):
    def _flag(k, p=_p):
        """A small flag for a table."""
        k.lathe([(.030, 0), (.031, .006), (.010, .012), (.004, .016)], 14, ('oak', rgb(232, 196, 144)))
        k.tube([(0, .01, 0), (0, .275, 0)], .0025, ('gloss', rgb(240, 240, 236)), 5)
        k.lathe([(0, 0), (.005, .004), (0, .010)], 8, BRASS, (0, .274, 0), cap=False)
        x = np.linspace(0, .115, 8)
        for s in (1, -1):
            g = np.array([[(a, b, .008*math.sin(a*52)+.0012*s) for b in (.185, .268)] for a in x])
            k.sheet(g, ('@'+p, None), flip=s < 0, uv=np.array([[(a/.115, v) for v in (1., 0.)] for a in x]))
    _flag.__name__ = f'd_flag_{_n}'
    thing(_flag)


for _i in range(4):
    def _avis(k, i=_i):
        """A paper from home, folded twice."""
        k.box(-.145, 0, -.10, .145, .010, .10, ('stucco', rgb(214, 210, 196)), 'd')
        k.lying(f'd_avis{i}', -.143, -.099, .143, .099, .0125)
    _avis.__name__ = f'd_avis{_i}'
    thing(_avis)


@thing
def d_armchair(k):
    """An easy chair: bent birch, cushions of grey-blue wool."""
    m = BIRCH
    for x in (-.31, .31):
        k.line([(x, .02, .36), (x, .30, .38), (x, .52, .33), (x, .55, .10), (x, .54, -.30)], .030, m, .045, up=(1, 0, 0))
        k.line([(x, .02, .36), (x, .02, -.36), (x, .54, -.30)], .030, m, .045, up=(1, 0, 0))
    k.boxes([(-.30, .24, .26, .30, .29, .30), (-.30, .20, -.24, .30, .25, -.20)], m)
    w = ('cloth', rgb(92, 116, 142))
    with k.at(0, .33, .02, tilt=7):
        k.box(-.285, -.05, -.29, .285, .075, .31, w, '', bevel=.035)
    with k.at(0, .36, -.26, tilt=-17):
        k.box(-.285, .02, -.075, .285, .60, .055, w, '', bevel=.035)
        k.boxes([(-.16+i*.16-.008, .20+j*.18, .053, -.16+i*.16+.008, .216+j*.18, .060) for i in range(3) for j in range(2)], ('cloth', rgb(60, 80, 104)), 'b')


@thing
def d_harmonium(k):
    """A reed organ: oak, eleven stops, two pedals worn by the same two feet."""
    m, dk = ('oak', rgb(188, 134, 88)), ('oak', rgb(146, 100, 64))
    k.box(-.56, .10, -.24, .56, .66, .10, m, 'u', bevel=.008)
    k.box(-.58, 0, -.25, .58, .10, .13, dk, 'd', bevel=.012)
    k.boxes([(-.58, .10, -.25, -.53, 1.02, .24), (.53, .10, -.25, .58, 1.02, .24)], m, 'd')
    k.box(-.53, .62, -.24, .53, .70, .22, m, '', bevel=.006)
    k.box(-.53, .70, -.24, .53, 1.02, -.02, m, 'd')
    k.box(-.60, 1.02, -.26, .60, 1.055, .06, dk, '', bevel=.010)
    k.box(-.47, .70, -.02, .47, .722, .19, ('gloss', rgb(244, 240, 226), SHINY), 'd')
    k.boxes([(-.47+i*.94/35-.0008, .722, -.02, -.47+i*.94/35+.0012, .7245, .19) for i in range(1, 35)], ('gloss', rgb(60, 56, 50)), 'd')
    k.boxes([(-.47+(i+.72)*.94/35, .722, -.02, -.47+(i+1.28)*.94/35, .738, .10) for i in range(34) if i % 7 not in (2, 6)], ('gloss', rgb(20, 20, 22), SHINY), 'd')
    for i in range(11):
        with k.at(-.40+i*.08, .86, -.02, tilt=90):
            k.lathe([(.006, 0), (.006, .030), (.017, .032), (.018, .040), (0, .042)], 10, ('gloss', rgb(238, 232, 214), SHINY), cap=False)
    with k.at(0, 1.06, -.07, tilt=-16):
        k.box(-.24, 0, -.012, .24, .24, 0, dk, '', bevel=.004)
        k.box(-.25, -.004, -.004, .25, .014, .045, dk, '', bevel=.004)
        k.picture('d_hymnbook', -.17, .014, .17, .212, .006)
    for x in (-.14, .14):
        with k.at(x, .10, .10, tilt=24):
            k.box(-.10, 0, 0, .10, .016, .26, ('cloth', rgb(96, 70, 52)), '', bevel=.004)
    for x in (-.44, .44):
        k.box(x-.012, .80, .0, x+.012, .82, .11, BRASS)
        k.lathe([(.030, .82), (.032, .826), (.012, .832), (.012, .86)], 12, BRASS, (x, 0, .09))
        k.lathe([(.009, .84), (.009, .98), (0, .985)], 9, ('stucco', rgb(250, 242, 222)), (x, 0, .09), cap=False)


@thing
def d_organstool(k):
    k.lathe([(.17, .50), (.175, .51), (.175, .53), (.165, .56), (.10, .572), (0, .574)], 20, BLUEW, cap=False)
    k.lathe([(.05, .10), (.035, .14), (.030, .30), (.045, .34), (.028, .38), (.028, .47), (.16, .485), (.17, .50)], 14, ('oak', rgb(150, 104, 68)), cap=False)
    for i in range(3):
        a = TAU*i/3+.3
        k.tube([(.03*math.cos(a), .14, .03*math.sin(a)), (.14*math.cos(a), .10, .14*math.sin(a)), (.21*math.cos(a), .014, .21*math.sin(a))], [.022, .020, .016], ('oak', rgb(150, 104, 68)), 7)


@thing
def d_anchor(k):
    """An old stocked anchor, a metre and a half, leaning where it was put down; its shank along y."""
    iron = ('metal', rgb(60, 62, 66))
    k.tube([(0, .10, 0), (0, 1.36, 0)], [.050, .034], iron, 9)
    k.tube([(-.42, .42, 0), (-.34, .20, 0), (-.18, .06, 0), (0, .02, 0), (.18, .06, 0), (.34, .20, 0), (.42, .42, 0)], [.014, .036, .045, .052, .045, .036, .014], iron, 9)
    for s in (-1, 1):
        k.poly([(s*.30, .24, .10), (s*.44, .46, 0), (s*.30, .24, -.10), (s*.24, .20, 0)][::s], iron)
        k.poly([(s*.30, .24, .10), (s*.44, .46, 0), (s*.30, .24, -.10), (s*.24, .20, 0)][::-s], iron)
    k.tube([(0, 1.24, -.52), (0, 1.24, .52)], [.026, .026], iron, 8)
    k.tube([(.075*math.cos(TAU*i/16), 1.43+.075*math.sin(TAU*i/16), 0) for i in range(17)], .016, iron, 7, closed=True)


@thing
def d_catkins(k):
    """Pussy willow in a jug: it is March."""
    k.lathe([(0, .003), (.05, 0), (.062, .04), (.058, .10), (.038, .15), (.044, .175), (.040, .176), (.034, .15)], 18, ('gloss', rgb(228, 232, 230), SHINY), cap=False)
    k.lathe([(.0625, .042), (.0605, .062)], 18, ('gloss', rgb(52, 92, 146), SHINY), cap=False)
    r = Random(12)
    for i in range(13):
        a, l, o = r.random()*TAU, r.uniform(.30, .52), r.uniform(.05, .20)
        p = np.array([(.012*math.cos(a), .10, .012*math.sin(a)), (o*.4*math.cos(a), .10+l*.5, o*.4*math.sin(a)), (o*math.cos(a), .10+l, o*math.sin(a))])
        k.tube(p, [.003, .0025, .0014], ('gloss', rgb(96, 58, 40)), 4)
        for q in range(7):
            t = .42+q*.08
            c = p[0]*(1-t)**2+2*p[1]*t*(1-t)+p[2]*t*t
            b = a+q*2.4
            with k.at(*c, turn=math.degrees(b), tilt=38):
                k.lathe([(0, 0), (.0055, .005), (.0062, .012), (0, .020)], 6, ('cloth', rgb(222, 222, 212)), (0, 0, .004), cap=False)


@thing
def d_shipbell(k):
    """A ship's bell on its bracket, by a door."""
    k.box(-.04, -.10, 0, .04, .08, .016, ('oak', rgb(150, 104, 68)), 'b', bevel=.006)
    k.tube([(0, .05, .01), (0, .07, .10), (0, .02, .16)], .009, BRASS, 7)
    k.lathe([(.082, -.17), (.078, -.16), (.058, -.10), (.050, -.04), (.036, -.008), (0, 0)], 20, BRASS, (0, .02, .16), cap=False)
    k.lathe([(.078, -.169), (.054, -.10), (0, -.02)][::-1], 20, BRASS, (0, .02, .16), cap=False)
    k.tube([(0, -.10, .16), (0, -.19, .16), (0, -.34, .165)], [.005, .012, .009], ('fabric', rgb(222, 214, 190)), 6)


@thing
def d_letters(k):
    """What has come for a ship that has not."""
    r = Random(21)
    for i in range(7):
        c = r.choice([(240, 236, 222), (206, 222, 238), (232, 216, 178), (246, 246, 242)])
        with k.at(r.uniform(-.006, .006), .001, -.006-i*.011, tilt=-9+r.uniform(-4, 3), roll=r.uniform(-3, 3)):
            k.box(-.066+r.uniform(0, .02), 0, 0, .066-r.uniform(0, .02), r.uniform(.085, .11), .003, ('stucco', rgb(*c)), 'd')
    k.box(.030, .070, -.0055, .050, .092, -.0025, ('stucco', rgb(190, 60, 60)), 'b')


@thing
def d_glasscase(k):
    """Four panes and a lid over the boat."""
    for a, b in (((-.42, -.21), (.42, -.21)), ((.42, -.21), (.42, .21)), ((.42, .21), (-.42, .21)), ((-.42, .21), (-.42, -.21))):
        k.quads([[(a[0], 0, a[1]), (a[0], .46, a[1]), (b[0], .46, b[1]), (b[0], 0, b[1])]], 'glass')
    k.quads([[(-.42, .46, .21), (.42, .46, .21), (.42, .46, -.21), (-.42, .46, -.21)]], 'glass')
    k.bars([(x, 0, z) for x in (-.42, .42) for z in (-.21, .21)], [(x, .46, z) for x in (-.42, .42) for z in (-.21, .21)], .008, BRASS)
    k.line([(-.42, .46, -.21), (.42, .46, -.21), (.42, .46, .21), (-.42, .46, .21)], .008, BRASS, closed=True)


@thing
def d_caps(k):
    """A basket of knitted caps. Take one; it is cold on deck."""
    k.lathe([(0, .004), (.13, 0), (.165, .10), (.172, .11), (.160, .11), (.12, .02)], 20, ('oak', rgb(214, 160, 100)), cap=False)
    r = Random(8)
    for i in range(7):
        a, d = i*2.4, .085*(i > 0)
        c = [(150, 40, 40), (44, 76, 120), (222, 216, 200), (60, 96, 70), (200, 140, 50), (90, 60, 96), (40, 44, 54)][i]
        with k.at(d*math.cos(a), .085+.022*(i == 0)+r.uniform(0, .012), d*math.sin(a), turn=r.random()*360, tilt=r.uniform(-28, 28)):
            m = ('cloth', rgb(*c))
            k.lathe([(.062, 0), (.066, .012), (.066, .030), (.061, .034), (.058, .060), (.036, .088), (0, .097)], 14, m, cap=False)
            k.lathe([(.0665, .004), (.0675, .016), (.0665, .028)], 14, ('cloth', rgb(*[min(255, int(q*1.35+20)) for q in c])), cap=False)


# ==================================================================================================== Mrs Pellow's kitchen
CREAMY, MINT, CHINA = ('gloss', rgb(236, 228, 200), SHINY), ('gloss', rgb(150, 190, 168), SHINY), ('gloss', rgb(238, 238, 232), SHINY)
DEAL, DARKW = ('oak', rgb(232, 186, 132)), ('oak', rgb(128, 86, 56))


@thing
def d_kettle(k):
    """A whistling kettle, aluminium once bright, a bird's head of black bakelite on the spout."""
    m = ('chrome', rgb(196, 196, 190))
    k.lathe([(0, .002), (.098, 0), (.104, .010), (.100, .050), (.078, .098), (.044, .118), (.040, .122)], 26, m, cap=False)
    k.lathe([(.042, .118), (.036, .130), (.012, .134), (.010, .142)], 18, m, cap=False)
    k.lathe([(.010, .138), (.017, .150), (.012, .162), (0, .164)], 12, BLACK, cap=False)
    k.tube([(.080, .060, 0), (.118, .088, 0), (.140, .118, 0)], [.024, .017, .012], m, 10)
    k.lathe([(.013, -.004), (.016, .006), (.013, .022), (0, .026)], 10, BLACK, (.142, .118, 0), cap=False)
    k.tube([(.060, .110, 0), (.056, .176, 0), (.020, .206, 0), (-.030, .204, 0), (-.062, .170, 0), (-.066, .108, 0)], [.006, .006, .010, .010, .006, .006], BLACK, 8)


@thing
def d_teapot(k):
    """The brown one. It has never met soap."""
    m = ('gloss', rgb(74, 36, 22), SHINY)
    k.lathe([(0, .003), (.045, 0), (.050, .006), (.082, .045), (.084, .078), (.062, .112), (.040, .122)], 24, m, cap=False)
    k.lathe([(.042, .120), (.038, .130), (.016, .138), (.008, .142), (.012, .152), (0, .158)], 18, m, cap=False)
    k.tube([(.074, .050, 0), (.112, .072, 0), (.130, .112, 0), (.142, .122, 0)], [.020, .014, .009, .008], m, 9)
    k.tube([(-.066, .104, 0), (-.112, .104, 0), (-.128, .070, 0), (-.108, .036, 0), (-.074, .034, 0)], .008, m, 7)


def _knit(k, prof, stripes, z=0.):
    for (r0, y0), (r1, y1), c in zip(prof[:-1], prof[1:], stripes):
        g = np.array([[(r*(1+.022*math.cos(a*22))*math.cos(a), y, r*(1+.022*math.cos(a*22))*math.sin(a)+z) for r, y in ((r0, y0), (r1, y1))] for a in np.linspace(0, -TAU, 67)])
        k.sheet(g, ('cloth', rgb(*c)), around=True)


@thing
def d_teapot_cosy(k):
    """The same, dressed: orange, brown and cream, a bobble."""
    m = ('gloss', rgb(74, 36, 22), SHINY)
    k.lathe([(0, .003), (.045, 0), (.050, .006), (.070, .030)], 20, m, cap=False)
    k.tube([(.074, .050, 0), (.112, .072, 0), (.130, .112, 0), (.142, .122, 0)], [.020, .014, .009, .008], m, 9)
    k.tube([(-.066, .104, 0), (-.112, .104, 0), (-.128, .070, 0), (-.108, .036, 0), (-.074, .034, 0)], .008, m, 7)
    A, B, C = (196, 104, 40), (92, 58, 38), (232, 218, 184)
    _knit(k, [(.082, .014), (.094, .034), (.097, .054), (.096, .074), (.088, .096), (.072, .118), (.046, .138), (.014, .150)], [A, C, B, A, C, B, A])
    k.lathe([(0, .144), (.020, .152), (.024, .168), (.016, .184), (0, .188)], 10, ('cloth', rgb(*C)), cap=False)


for _n, _full in (('tea', True), ('dry', False)):
    def _cup(k, full=_full):
        """Her good cups: white, a thin line of gold."""
        k.lathe([(0, .004), (.045, .001), (.076, .013), (.074, .017), (.030, .009), (0, .009)], 22, CHINA, cap=False)
        k.lathe([(.0755, .0125), (.0768, .0148), (.0745, .0165)], 22, BRASS, cap=False)
        k.lathe([(.020, .009), (.030, .013), (.0385, .024), (.0415, .040), (.0425, .068), (.0405, .068), (.0390, .040), (.030, .018), (0, .015)], 20, CHINA, cap=False)
        k.lathe([(.0432, .064), (.0438, .068), (.0420, .0695)], 20, BRASS, cap=False)
        k.tube([(.040, .058, 0), (.060, .058, 0), (.060, .034, 0), (.034, .028, 0)], .0033, CHINA, 6)
        if full:
            k.lathe([(.040, .060), (0, .060)], 18, ('gloss', rgb(158, 92, 44), SHINY), cap=False)
    _cup.__name__ = f'd_cup_{_n}'
    thing(_cup)


@thing
def d_cooker(k):
    """A gas cooker of 1962: cream, a grill at the height of one's eyes, four rings, a door that wants a knee."""
    m, gr = CREAMY, ('gloss', rgb(104, 142, 124), SHINY)
    k.box(-.27, .08, -.27, .27, .88, .28, m, 'b', bevel=.012)
    k.box(-.25, 0, -.24, .25, .08, .22, ('gloss', rgb(40, 40, 42)), 'd')
    k.box(-.225, .16, .28, .225, .66, .300, m, 'b', bevel=.014)
    k.box(-.15, .30, .300, .15, .54, .304, ('gloss', rgb(26, 26, 28), SHINY), 'b')
    k.tube([(-.17, .625, .30), (-.17, .625, .335), (.17, .625, .335), (.17, .625, .30)], .008, STEEL, 7)
    k.box(-.27, .70, .28, .27, .84, .296, gr, 'b', bevel=.004)
    for i in range(5):
        with k.at(-.20+i*.10, .77, .296, tilt=90):
            k.lathe([(.026, 0), (.027, .006), (.018, .012), (.016, .026), (0, .028)], 14, BLACK, cap=False)
        k.box(-.20+i*.10-.002, .792, .3235, -.20+i*.10+.002, .794, .325, ('gloss', rgb(220, 60, 40)), 'b')
    k.box(-.255, .88, -.25, .255, .886, .265, ('gloss', rgb(30, 30, 32), SHINY), 'd')
    for x in (-.125, .125):
        for z in (-.115, .125):
            k.lathe([(.050, .886), (.050, .900), (.030, .904), (0, .903)], 18, ('metal', rgb(120, 120, 122)), (x, 0, z), cap=False)
            k.bars([(x-.10, .915, z), (x, .915, z-.10)], [(x+.10, .915, z), (x, .915, z+.10)], .010, BLACK, .012, caps=True)
            k.line([(x-.10, .912, z-.10), (x+.10, .912, z-.10), (x+.10, .912, z+.10), (x-.10, .912, z+.10)], .008, BLACK, .010, closed=True)
    k.box(-.27, .88, -.27, .27, 1.62, -.245, m, 'b', bevel=.006)
    k.box(-.27, 1.40, -.245, .27, 1.62, .02, m, 'b', bevel=.012)
    k.box(-.235, 1.425, .02, .235, 1.52, .022, ('gloss', rgb(24, 22, 22)), 'b')
    k.boxes([(-.225, 1.455, -.20, .225, 1.462, .055)], STEEL)
    k.tube([(-.10, 1.458, .055), (-.10, 1.458, .115), (.10, 1.458, .115), (.10, 1.458, .055)], .006, BLACK, 6)
    k.boxes([(-.255, 1.622, -.23, .255, 1.632, .0)], gr)


@thing
def d_flame(k):
    """A ring of blue points."""
    k.lathe([(0, -.002), (.004, -.001)], 4, BLACK, cap=False)
    for i in range(22):
        a = TAU*i/22
        with k.at(.049*math.cos(a), .004, .049*math.sin(a), turn=-math.degrees(a)+90, tilt=30):
            k.lathe([(.0045, 0), (.0060, .008), (.0034, .020), (0, .032)], 5, ('stucco', rgb(70, 130, 255), ALWAYS), ao=.42, cap=False)
            k.lathe([(.0030, 0), (.0030, .006), (0, .013)], 4, ('stucco', rgb(190, 226, 255), ALWAYS), (0, .001, .004), ao=.9, cap=False)


@thing
def d_chairkit(k):
    """A kitchen chair, painted eau-de-nil three times."""
    m = ('gloss', rgb(158, 192, 170))
    k.box(-.20, .425, -.19, .20, .452, .20, m, '', bevel=.010)
    for x in (-.165, .165):
        k.tube([(x, .425, .165), (x*1.08, 0, .185)], [.019, .013], m, 7)
        k.tube([(x, .43, -.165), (x*1.05, 0, -.20)], [.019, .013], m, 7)
        k.tube([(x, .44, -.170), (x*1.06, .86, -.245)], [.014, .012], m, 7)
        k.tube([(x*1.04, .20, .175), (x*1.03, .20, -.183)], .009, m, 6, cap=False)
    for x in (-.085, 0, .085):
        k.tube([(x, .45, -.172), (x, .82, -.240)], .0075, m, 6, cap=False)
    with k.at(0, .845, -.244, tilt=-10):
        k.box(-.19, -.035, -.011, .19, .045, .011, m, '', bevel=.008)


@thing
def d_pad(k):
    """A cushion tied to a chair: patchwork."""
    r = Random(4)
    for i in range(4):
        for j in range(4):
            c = [(150, 60, 56), (70, 96, 130), (222, 206, 160), (104, 130, 92), (176, 128, 70), (110, 76, 110)][r.randrange(6)]
            x, z = -.17+i*.085, -.16+j*.085
            h = [.028 if q in (1, 2) else .018 for q in (i, j)]
            k.box(x+.001, 0, z+.001, x+.084, min(h)+.010, z+.084, ('cloth', rgb(*c)), 'd', bevel=.006)


@thing
def d_wing(k):
    """Her chair by the fire: moquette worn at the arms, crochet where the head goes."""
    m, m2 = ('cloth', rgb(116, 72, 62)), ('cloth', rgb(140, 92, 76))
    for x in (-.29, .29):
        for z in (-.26, .30):
            k.lathe([(.016, 0), (.022, .03), (.026, .10)], 9, DARKW, (x, 0, z), cap=False)
    k.box(-.34, .10, -.30, .34, .32, .34, m, '', bevel=.03)
    k.box(-.245, .32, -.20, .245, .435, .355, m2, 'd', bevel=.04)
    for s in (-1, 1):
        x0, x1 = sorted((s*.245, s*.355))
        k.box(x0, .22, -.26, x1, .60, .33, m, 'd', bevel=.035)
        with k.at(s*.300, .82, -.20, turn=s*-10):
            k.box(-.035, -.24, -.10, .035, .26, .14, m, '', bevel=.03)
    with k.at(0, .40, -.235, tilt=-11):
        k.box(-.29, -.10, -.085, .29, .74, .055, m, '', bevel=.045)
        lace = ('cloth', rgb(238, 232, 212))
        g = np.array([[(x, y, .060 if y < .73 else .02) for y in (.42+.012*math.cos(x*70), .56, .70, .748)] for x in np.linspace(-.19, .19, 25)])
        k.sheet(g, lace, flip=False)
    for s in (-1, 1):
        k.box(min(s*.250, s*.352), .601, .02, max(s*.250, s*.352), .606, .28, ('cloth', rgb(238, 232, 212)), 'd')


@thing
def d_knitting(k):
    """Something very small in yellow, on two needles, and the wool in its bag."""
    y = ('cloth', rgb(236, 204, 104))
    g = np.array([[(x, .012+.010*math.sin(x*30)*math.cos(z*24), z+.012*math.sin(x*18)) for z in np.linspace(-.05, .07, 9)] for x in np.linspace(-.085, .085, 13)])
    k.sheet(g, y, flip=True, two=True)
    for i in range(12):
        x = -.082+i*.015
        k.tube([(x, .022, -.052), (x, .024, -.030)], .0035, ('cloth', rgb(246, 220, 128)), 5, cap=False)
    for s in (-1, 1):
        k.tube([(s*.17, .050, -.085), (-s*.09, .024, -.044)], .0026, STEEL, 6)
        k.lathe([(0, -.005), (.006, 0), (0, .005)], 8, ('gloss', rgb(200, 60, 60)), (s*.17, .050, -.085), cap=False)
    k.lathe([(0, 0), (.032, .010), (.042, .036), (.030, .064), (0, .074)], 14, y, (.12, 0, .07), cap=False)
    r = Random(3)
    for i in range(9):
        a = r.random()*PI
        k.tube([(.12+.042*math.cos(t)*math.cos(a), .037+.040*math.sin(t), .07+.042*math.cos(t)*math.sin(a)) for t in np.linspace(0, TAU, 12)], .0015, ('cloth', rgb(250, 226, 140)), 4, cap=False)


@thing
def d_slippers(k):
    m = ('cloth', rgb(120, 56, 70))
    for s in (-1, 1):
        with k.at(s*.055, 0, .01*s, turn=s*-7):
            k.box(-.040, 0, -.12, .040, .014, .12, ('gloss', rgb(60, 48, 42)), '', bevel=.005)
            g = np.array([[(.040*math.cos(a)*(1-.35*t), .012+.055*math.sin(a)*(1-.45*t), .0+.115*t) for t in np.linspace(0, 1, 6)] for a in np.linspace(0, PI, 11)])
            k.sheet(g, m, two=True)
            k.lathe([(0, 0), (.018, .008), (.012, .022), (0, .026)], 9, ('cloth', rgb(222, 206, 206)), (0, .058, .03), cap=False)


@thing
def d_cap(k):
    """A flat cap on a peg. Nobody has moved it since 1983, except to dust."""
    k.tube([(0, 0, 0), (0, .012, .06), (0, .040, .075)], .008, BRASS, 7)
    m = ('cloth', rgb(98, 90, 74))
    with k.at(0, -.012, .070, tilt=66):
        k.lathe([(.090, 0), (.104, .012), (.108, .034), (.092, .052), (.050, .062), (0, .064)], 20, m, cap=False)
        k.lathe([(.106, .030), (.110, .036), (.104, .042)], 20, ('cloth', rgb(80, 74, 62)), cap=False)
        k.poly([(.085*math.sin(t), .004, .060+.085*math.cos(t)) for t in np.linspace(-1.25, 1.25, 11)][::-1], ('cloth', rgb(78, 72, 60)))
        k.poly([(.085*math.sin(t), .002, .060+.085*math.cos(t)) for t in np.linspace(-1.25, 1.25, 11)], ('cloth', rgb(78, 72, 60)))


@thing
def d_boots(k):
    """His, by the back door, blacked every Sunday."""
    m = ('gloss', rgb(26, 22, 20), SHINY)
    for s in (-1, 1):
        with k.at(s*.062, 0, 0, turn=s*4):
            k.box(-.046, 0, -.135, .046, .024, .15, ('gloss', rgb(60, 44, 32)), '', bevel=.006)
            g = np.array([[(.045*math.cos(a)*(1-.10*t*t), .022+(.085-.030*t)*math.sin(a)**.8, .02+.128*t) for t in (0, .35, .7, .9, 1.0)] for a in np.linspace(0, PI, 11)])
            k.sheet(g, m, two=True)
            k.sheet(np.array([[(q[0]*f, .022+(q[1]-.022)*f, q[2]+.012*(1-f)) for f in (1., .5, 0.)] for q in g[:, -1]]), m, two=True)
            k.lathe([(.046, .022), (.047, .09), (.043, .15), (.047, .205), (.044, .207), (.038, .15)], 14, m, (0, 0, -.075), cap=False)
            for i in range(5):
                k.tube([(-.018, .105+i*.020, -.034+(-.002)*i), (.018, .115+i*.020, -.034+(-.002)*i)], .0022, ('gloss', rgb(80, 66, 50)), 4, cap=False)


@thing
def d_milk(k):
    """A pint, delivered before anybody was up; foil top."""
    k.lathe([(0, .004), (.034, .003), (.035, .010), (.035, .105), (.020, .165), (.019, .200)], 16, ('gloss', rgb(246, 244, 236), SHINY), cap=False)
    k.lathe([(.022, .197), (.0225, .206), (0, .210)], 14, STEEL, cap=False)


@thing
def d_geranium(k):
    k.lathe([(.048, 0), (.062, .085), (.068, .086), (.068, .104), (.060, .104), (.058, .092)], 16, ('gloss', rgb(182, 96, 62)), cap=False)
    k.lathe([(.058, .092), (0, .094)], 14, 'soil', cap=False)
    k.lathe([(0, .002), (.075, .002), (.082, .014), (.078, .014), (.070, .006), (0, .006)], 16, ('gloss', rgb(182, 96, 62)), cap=False)
    r = Random(5)
    for i in range(22):
        a, o, y = r.random()*TAU, r.uniform(.03, .12), .10+r.uniform(.02, .16)
        c = np.array([o*math.cos(a), y, o*math.sin(a)])
        k.tube([(0, .09, 0), (c[0]*.6, y*.7+.03, c[2]*.6), c], .002, ('gloss', rgb(110, 136, 80)), 4, cap=False)
        with k.at(*c, turn=r.random()*360, tilt=r.uniform(-30, 30)):
            s = r.uniform(.022, .034)
            k.poly([(s*(1+.14*math.cos(5*t))*math.cos(t), .004*math.cos(2*t), -s*(1+.14*math.cos(5*t))*math.sin(t)) for t in np.linspace(0, TAU, 15)[:-1]], ('cloth', rgb(70, 116, 62)), n=(0, 1., 0))
            k.poly([(s*math.cos(t), -.001, s*math.sin(t)) for t in np.linspace(0, TAU, 11)[:-1]], ('cloth', rgb(56, 94, 52)), n=(0, -1., 0))
    for i in range(3):
        a = i*2.1+.4
        c = (.055*math.cos(a), .31+.02*i, .055*math.sin(a))
        k.tube([(0, .10, 0), (c[0]*.6, .22, c[2]*.6), c], .0024, ('gloss', rgb(110, 136, 80)), 4)
        for q in range(12):
            b, e = r.random()*TAU, r.uniform(-.9, 1.2)
            with k.at(c[0]+.022*math.cos(b)*math.cos(e), c[1]+.022*math.sin(e), c[2]+.022*math.sin(b)*math.cos(e)):
                k.lathe([(0, -.008), (.010, 0), (0, .008)], 6, ('cloth', rgb(206, 44, 40)), cap=False)


@thing
def d_cage(k):
    """The Admiral's quarters: a domed cage on a tall stand. The origin is the floor; his perch is at 1.38 (places_d.py marks it)."""
    m, y0, r = ('gloss', rgb(232, 226, 200), SHINY), 1.20, .185
    k.lathe([(.17, 0), (.165, .02), (.03, .045), (.014, .07), (.013, 1.12), (.03, 1.16)], 18, BRASS)
    k.lathe([(0, y0-.035), (r+.012, y0-.035), (r+.016, y0-.02), (r+.016, y0+.030), (r+.010, y0+.034), (r+.010, y0-.015), (0, y0-.015)], 26, m, cap=False)
    k.lathe([(r+.008, y0-.012), (0, y0-.011)], 24, ('stucco', rgb(222, 208, 170)), cap=False)
    n = 26
    for i in range(n):
        a = TAU*i/n
        c, s = math.cos(a), math.sin(a)
        k.tube([(r*c, y0+.03, r*s), (r*c, y0+.30, r*s), (r*.88*c, y0+.375, r*.88*s), (r*.52*c, y0+.430, r*.52*s), (.012*c, y0+.448, .012*s)], .0016, BRASS, 4, cap=False)
    for y in (y0+.10, y0+.20, y0+.30):
        k.tube([(r*math.cos(TAU*i/28), y, r*math.sin(TAU*i/28)) for i in range(29)], .0020, BRASS, 4, closed=True)
    k.tube([(.022*math.cos(TAU*i/14), y0+.470+.022*math.sin(TAU*i/14), 0) for i in range(15)], .003, BRASS, 5, closed=True)
    k.tube([(-r+.006, y0+.18, 0), (r-.006, y0+.18, 0)], .005, DEAL, 6)
    k.tube([(-r*.7, y0+.09, -r*.66), (-r*.7, y0+.09, r*.66)], .004, DEAL, 6)
    for x in (-.035, .035):                                 # a swing, a bell, a mirror he thinks is a rival
        k.tube([(x, y0+.29, .06), (x*.4, y0+.425, .03)], .0012, BRASS, 4, cap=False)
    k.tube([(-.04, y0+.29, .06), (.04, y0+.29, .06)], .003, DEAL, 6)
    with k.at(r-.018, y0+.245, .02, turn=-90):
        k.box(-.026, -.034, 0, .026, .034, .004, ('gloss', rgb(210, 60, 90)))
        k.box(-.021, -.029, .004, .021, .029, .006, STEEL, 'b')
    for a, c in ((2.4, (90, 140, 190)), (3.6, (232, 232, 226))):
        with k.at((r-.022)*math.cos(a), y0+.045, (r-.022)*math.sin(a)):
            k.lathe([(0, 0), (.018, .002), (.022, .034), (.019, .034), (.016, .020), (0, .020)], 10, ('gloss', rgb(*c)), cap=False)
    k.box(-.03, y0+.12, -r+.010, .03, y0+.20, -r+.022, ('stucco', rgb(244, 240, 226)))


for _n, _turn, _dip in (('a', 0, 0), ('b', 46, 0), ('c', -18, 26)):
    def _bird(k, turn=_turn, dip=_dip):
        """The Admiral, green and yellow, twenty centimetres of opinion, modelled at four times that; his feet at the origin."""
        with k.at(scale=4.):
            green, yellow = ('cloth', rgb(120, 196, 70)), ('cloth', rgb(244, 218, 70))
            body = [(0, -.004), (.013, .004), (.0195, .022), (.0185, .044), (.0145, .060), (.0105, .071), (0, .078)]
            with k.at(0, .006, 0, tilt=-16):
                k.lathe(body, 14, green, cap=False)
                for s in (-1, 1):
                    def lies(t, q, o):                      # on his side, folded: from the shoulder down to a point over the tail
                        y, a = .053-.066*t, .10+1.05*t**1.6+.55*max(0., .22-t)/.22+q*(1.32-.10-1.05*t**1.6-.75*max(0., .22-t)/.22)
                        r_ = max(.0082, np.interp(y, [.004, .022, .044, .060], [.0135, .0200, .0190, .0140]))+o
                        return s*r_*math.cos(a), y, -r_*math.sin(a)
                    k.sheet(np.array([[lies(t, q, .0012*math.sin(math.pi*(.1+.8*q))+.0006) for q in np.linspace(0, 1, 6)] for t in np.linspace(0, 1, 10)]), ('cloth', rgb(196, 200, 60)), two=True)
                    for t in np.linspace(.20, .88, 6):      # the black scallops
                        k.sheet(np.array([[lies(t+.05*math.sin(math.pi*q)+o_, q, .0012*math.sin(math.pi*(.1+.8*q))+.0014) for q in np.linspace(.06, .94, 6)] for o_ in (0, .045)]), ('cloth', rgb(44, 48, 36)), two=True)
                k.poly([(-.007, .010, -.012), (.007, .010, -.012), (.003, -.082, -.034), (-.003, -.082, -.034)], ('cloth', rgb(40, 84, 120)))
                k.poly([(-.007, .010, -.012), (.007, .010, -.012), (.003, -.082, -.034), (-.003, -.082, -.034)][::-1], ('cloth', rgb(40, 84, 120)))
            with k.at(0, .070, .012, turn=turn, tilt=dip):
                k.lathe([(0, -.016), (.0125, -.010), (.0155, .002), (.0130, .013), (.006, .019), (0, .0205)], 14, yellow, cap=False)
                k.lathe([(0, 0), (.0042, .003), (.0030, .010), (0, .013)][::-1], 7, ('gloss', rgb(206, 170, 90)), (0, -.010, .0150), cap=False)
                k.box(-.0035, .0005, .0135, .0035, .0040, .0165, ('gloss', rgb(70, 110, 200)))
                for s in (-1, 1):
                    k.lathe([(0, -.0022), (.0022, 0), (0, .0022)], 7, ('gloss', rgb(14, 12, 14), SHINY), (s*.0118, .004, .0085), cap=False)
                    k.lathe([(0, -.002), (.0022, 0), (0, .002)], 6, ('cloth', rgb(60, 90, 190)), (s*.0100, -.0085, .0090), cap=False)
            for s in (-1, 1):
                k.tube([(s*.006, .010, .002), (s*.007, 0, .004)], .0014, ('gloss', rgb(190, 160, 150)), 4)
    _bird.__name__ = f'd_budgie_{_n}'
    thing(_bird)


@thing
def d_wireless(k):
    """A radio of 1974 in teak veneer: Kingsmere 97.1, all day, low."""
    k.box(-.19, .008, -.06, .19, .22, .06, ('oak', rgb(176, 116, 72), SHINY), '', bevel=.008)
    k.box(-.175, .022, .06, .06, .205, .063, ('cloth', rgb(70, 62, 54)), 'b')
    k.boxes([(-.170+i*.0136, .026, .063, -.163+i*.0136, .201, .065) for i in range(17)], ('gloss', rgb(150, 140, 120)), 'b')
    k.box(.066, .022, .06, .182, .205, .064, ('gloss', rgb(200, 192, 172)), 'b')
    k.picture('d_dial', .072, .140, .176, .182, .066, tint=rgb(150, 150, 150), flags=LIT)
    for x, y in ((.098, .085), (.150, .085)):
        with k.at(x, y, .064, tilt=90):
            k.lathe([(.020, 0), (.020, .010), (.017, .014), (0, .014)], 16, STEEL, cap=False)
    k.tube([(-.14, .222, 0), (-.14, .250, 0), (.14, .250, 0), (.14, .222, 0)], .005, BLACK, 6)
    k.tube([(.17, .215, -.05), (.23, .52, -.07)], .0018, STEEL, 5)


@thing
def d_tin(k):
    """A biscuit tin, dented; there may even be biscuits in it."""
    k.box(-.115, 0, -.085, .115, .125, .085, ('gloss', rgb(140, 28, 34), SHINY), 'd', bevel=.010)
    k.box(-.119, .105, -.089, .119, .134, .089, ('gloss', rgb(126, 24, 30), SHINY), 'd', bevel=.008)
    k.picture('d_tin', -.100, .008, .100, .102, .0875)
    with k.at(0, .1345, 0, tilt=-90):
        k.picture('d_tin', -.100, -.066, .100, .066, .002)


@thing
def d_fridge(k):
    """Small, round-shouldered, and as loud as when it was new."""
    k.box(-.27, .05, -.28, .27, 1.06, .24, CREAMY, '', bevel=.045)
    k.box(-.262, .07, .24, .262, 1.04, .275, CREAMY, 'b', bevel=.030)
    k.box(.18, .62, .275, .205, .80, .305, STEEL, '', bevel=.008)
    k.box(-.23, .94, .275, -.10, .965, .279, STEEL, 'b')
    k.boxes([(x-.02, 0, z-.02, x+.02, .06, z+.02) for x in (-.22, .22) for z in (-.22, .20)], BLACK)


@thing
def d_mantelclock(k):
    """The clock of the mantelpiece: a presentation, walnut, a wedge like Napoleon's hat; its hands are the game's."""
    w = ('oak', rgb(186, 124, 76), SHINY)
    p = [(-.21, 0), (.21, 0), (.21, .035), (.15, .050), (.105, .085), (.085, .150), (.055, .185), (0, .198), (-.055, .185), (-.085, .150), (-.105, .085), (-.15, .050), (-.21, .035)]
    k.plate(p, [], -.05, .035, w, back=True, edge=True)
    with k.at(0, .100, .035, tilt=90):
        k.lathe([(.070, 0), (.073, .006), (.066, .010), (.062, .006)], 24, BRASS, cap=False)
    a = np.linspace(0, TAU, 24, endpoint=False)
    k.poly([(.063*math.cos(t), .100+.063*math.sin(t), .040) for t in a], ('@d_clockface', None), uv=[(.5+.5*math.cos(t), .5-.5*math.sin(t)) for t in a])
    k.box(-.05, .012, .035, .05, .026, .037, BRASS, 'b')


for _n, _w, _h in (('yard', .10, .133), ('wrens', .15, .10), ('far', .15, .10)):
    def _pho(k, n=_n, w=_w, h=_h):
        """A photograph that stands by itself."""
        with k.at(0, 0, 0, tilt=-9):
            k.box(-w/2-.012, 0, -.008, w/2+.012, h+.024, 0, BRASS if n == 'yard' else DARKW, '', bevel=.003)
            k.picture(f'd_photo_{n}', -w/2, .012, w/2, h+.012, .002)
        k.box(-.012, 0, -.065, .012, .004, -.01, DARKW)
    _pho.__name__ = f'd_pho_{_n}'
    thing(_pho)


@thing
def d_plateblue(k):
    """A blue plate on its edge, leaning on what is behind it."""
    with k.at(0, .118, -.032, tilt=74):
        k.lathe([(0, .003), (.075, .004), (.100, .014), (.124, .019), (.122, .022)], 24, CHINA, cap=False)
        a = np.linspace(0, TAU, 25)
        for r0, r1, y0, y1 in ((0, .072, .0075, .0085), (.072, .098, .0085, .0175), (.098, .122, .0175, .0225)):
            k.quads([[(r1*math.cos(s), y1, r1*math.sin(s)), (r1*math.cos(t), y1, r1*math.sin(t)), (r0*math.cos(t), y0, r0*math.sin(t)), (r0*math.cos(s), y0, r0*math.sin(s))][::-1] for s, t in zip(a[:-1], a[1:])], ('@d_willow', None),
                    uv=[[(.5+.5*q/.124*math.cos(v), .5+.5*q/.124*math.sin(v)) for q, v in ((r1, s), (r1, t), (r0, t), (r0, s))][::-1] for s, t in zip(a[:-1], a[1:])])


@thing
def d_jug(k):
    """Hangs from a hook by its handle; blue rings."""
    with k.at(0, -.070, 0, roll=-24):
        k.lathe([(0, .002), (.030, 0), (.038, .030), (.034, .062), (.036, .082), (.033, .082), (.030, .060)], 14, CHINA, cap=False)
        k.lathe([(.0385, .026), (.0386, .034)], 14, ('gloss', rgb(60, 92, 156), SHINY), cap=False)
        k.lathe([(.0352, .056), (.0350, .060)], 14, ('gloss', rgb(60, 92, 156), SHINY), cap=False)
        k.tube([(-.032, .072, 0), (-.058, .070, 0), (-.062, .040, 0), (-.036, .022, 0)], .0045, CHINA, 6)


@thing
def d_cake(k):
    """Seed cake, cut. It comes out at four."""
    k.lathe([(0, .004), (.10, .005), (.128, .012), (.126, .016), (.098, .010), (0, .009)], 22, CHINA, cap=False)
    m, inside = ('stucco', rgb(186, 120, 62)), ('stucco', rgb(238, 212, 142))
    a0, a1 = .35, TAU-.55
    a = np.linspace(a0, a1, 20)
    g = np.array([[(.088*math.cos(t), y, .088*math.sin(t)) for y in (.010, .070, .078)] for t in a])
    k.sheet(g, m, flip=False)
    k.poly([(0, .078, 0)]+[(.088*math.cos(t), .078, .088*math.sin(t)) for t in a][::-1], m, n=(0, 1., 0))
    for t, s in ((a0, 1), (a1, -1)):
        q = [(0, .010, 0), (.088*math.cos(t), .010, .088*math.sin(t)), (.088*math.cos(t), .076, .088*math.sin(t)), (0, .076, 0)]
        k.poly(q[::-s], inside)
    k.box(.05, .016, -.012, .20, .020, .012, STEEL)
    k.box(.20, .012, -.012, .29, .026, .012, ('oak', rgb(110, 70, 46)))


@thing
def d_stdlamp(k):
    """A standard lamp with a fringe."""
    k.lathe([(.14, 0), (.13, .02), (.04, .04), (.022, .07), (.030, .10), (.016, .14), (.015, 1.36), (.02, 1.38)], 18, DARKW, cap=False)
    k.lathe([(.23, 1.24), (.20, 1.33), (.12, 1.56)], 24, ('cloth', rgb(232, 178, 112), LIT), ao=.17, cap=False)
    k.lathe([(.12, 1.56), (.197, 1.33), (.227, 1.24)], 24, ('stucco', rgb(255, 220, 160), LIT), ao=.22, cap=False)
    k.bars([(.23*math.cos(TAU*i/60), 1.24, .23*math.sin(TAU*i/60)) for i in range(60)], [(.232*math.cos(TAU*i/60), 1.195, .232*math.sin(TAU*i/60)) for i in range(60)], .004, ('cloth', rgb(196, 140, 80)))


@thing
def d_shade(k):
    """The lamp over the table: glass once white, a flex, the origin at the ceiling."""
    k.lathe([(.045, 0), (.040, -.022), (.008, -.03)][::-1], 14, CREAMY, cap=False)
    k.tube([(0, -.02, 0), (0, -.72, 0)], .0035, ('cloth', rgb(120, 92, 60)), 5)
    k.lathe([(.205, -.93), (.200, -.90), (.115, -.80), (.045, -.755), (.022, -.74)], 26, ('stucco', rgb(250, 232, 190), LIT), ao=.10, cap=False)
    k.lathe([(.022, -.745), (.112, -.805), (.200, -.93)], 26, ('stucco', rgb(255, 238, 206), LIT), ao=.26, cap=False)
    k.lathe([(0, -.905), (.030, -.89), (.034, -.862), (.016, -.82)], 12, ('stucco', rgb(255, 226, 176), LIT), ao=.9, cap=False)


@thing
def d_sauce(k):
    """Under the grill's eye: salt, a brown bottle, a jar of spills."""
    k.lathe([(0, 0), (.045, 0), (.048, .05), (.042, .09), (.046, .094), (0, .096)], 14, CHINA, cap=False)
    k.lathe([(0, 0), (.026, 0), (.027, .10), (.012, .135), (.012, .16), (0, .162)], 12, ('gloss', rgb(70, 28, 18), SHINY), (.10, 0, .01), cap=False)


@thing
def d_towel_hung(k):
    """The tea towel nobody may dry with, on its nail."""
    x = np.linspace(-.12, .12, 9)
    g = np.array([[(a*(1-.10*b), -.36*b, .008+.006*math.sin(a*40)*b) for b in (0, .5, 1.)] for a in x])
    k.sheet(g, ('@d_towel', None), uv=np.array([[((a+.12)/.24, b) for b in (0, .5, 1.)] for a in x]), two=True)


@thing
def d_candlestick_low(k):
    k.lathe([(.034, 0), (.036, .005), (.018, .014), (.008, .024), (.012, .040), (.008, .062), (.017, .078), (.018, .083), (.009, .084)], 16, BRASS, cap=False)


@thing
def d_sugar(k):
    """A pressed glass bowl, lumps."""
    k.lathe([(.026, 0), (.030, .004), (.022, .012), (.044, .034), (.050, .062)], 16, 'glass', cap=False)
    r = Random(2)
    for i in range(14):
        a, q = r.random()*TAU, .030*math.sqrt(r.random())
        with k.at(q*math.cos(a), .030+.004*(i//3), q*math.sin(a), turn=r.random()*90, tilt=r.random()*40):
            k.box(-.007, -.006, -.009, .007, .006, .009, ('stucco', rgb(248, 246, 238)))
