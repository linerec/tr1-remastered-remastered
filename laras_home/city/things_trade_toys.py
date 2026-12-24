"""Models of Tolliver's Toys (places_trade.py): a railway for a ceiling, a dapple grey, bears, tops, tin things that walk, the boats of
Last Boat Home. Metres, the front to +z, standing on y = 0. What runs on rails runs towards +z."""
import math
from random import Random

import numpy as np

import paint_trade_toys as paint
from kit import rgb
from room_kit import ALWAYS, LIT, SHINY
from room_things import BLACK, DYE, STEEL, TAU, THINGS, thing
from things_card import shut_card
from things_trade_video import pool, slab

G = 'gloss'
RED, GREEN, CREAM, YELLOW, BLUE, INK = (G, rgb(196, 34, 34), SHINY), (G, rgb(28, 96, 58), SHINY), (G, rgb(246, 238, 216), SHINY), (G, rgb(248, 200, 52), SHINY), (G, rgb(46, 96, 168), SHINY), (G, rgb(28, 26, 30), SHINY)
PINE, BRASS = ('oak', rgb(226, 186, 128), SHINY), 'gilt'
DY, DYC = (G, DYE, SHINY), ('cloth', DYE)


def named(name, f, near=False):
    f.__name__ = name
    thing(f, near=near)


FINE = [1.]                                                   # how round what is round is made


def egg(k, x, y, z, a, b, c, m, n=10, rows=5, turn=0., tilt=0., roll=0., ao=1., big=False):
    """An egg: half as wide, high, deep as a, b, c; its middle at x y z."""
    if not big:                                               # a bear's head keeps its corners, its ears do not
        rows, n = max(3, round(rows*FINE[0])), max(5, round(n*FINE[0]))
    u, t = np.meshgrid(np.linspace(0, TAU, n+1)[:-1], np.linspace(-math.pi/2, math.pi/2, rows+1)[1:-1], indexing='ij')
    d = np.concatenate([np.stack([np.cos(t)*np.cos(u), np.sin(t), -np.cos(t)*np.sin(u)], -1).reshape(-1, 3), [(0, -1, 0), (0, 1, 0)]])
    w, low, top = rows-1, n*(rows-1), n*(rows-1)+1
    tri = []
    for i in range(n):
        p, q = i*w, (i+1) % n*w
        tri += [(p, low, q), (p+w-1, q+w-1, top)]
        for j in range(w-1):
            tri += [(p+j, q+j, q+j+1), (p+j, q+j+1, p+j+1)]
    s = np.array((a, b, c))
    with k.at(x, y, z, turn=turn, tilt=tilt, roll=roll):
        k._put(d*s, d/s/np.linalg.norm(d/s, axis=1, keepdims=True), m, ao, None, np.array(tri))


def wheel(k, x, y, z, r, w, m, hub=BRASS, n=14):
    with k.at(x, y, z, roll=90):
        k.lathe([(0, -w/2), (r, -w/2), (r, w/2), (0, w/2)], n, m, cap=False)
        for s in (-1, 1):
            k.lathe([(r*.35, s*w*.5), (r*.30, s*w*1.), (0, s*w*1.)][::s], 8, hub, cap=False)


def light(name, q=.6):
    """The same toy for a shelf: rounds with fewer corners. Its name gets an _l."""
    f = THINGS[name][0]

    def make(k):
        lathe, tube, box = k.lathe, k.tube, k.box
        k.box = lambda *a, bevel=0, **o: box(*a, **o)
        k.lathe = lambda p, n, *a, **o: lathe(p, max(9 if n > 11 else 5, round(n*q)), *a, **o)      # above eight it is shaded round
        k.tube = lambda p, t, m, n=6, *a, **o: tube(np.asarray(p, float)[::2 if len(p) > 20 else 1], t, m, max(3, round(n*q)), *a, **o)
        FINE[0] = q
        try:
            f(k)
        finally:
            FINE[0] = 1.
            del k.lathe, k.tube, k.box
    named(name+'_l', make, near=True)


# ==================================================================================================== Harold's line: about an inch and three quarters between the rails
GAUGE = .045


@thing
def tt_loco(k):
    """Number 7, a tank engine, green; H. F. built her in the winter of 1971 out of a cocoa tin and a great deal of patience."""
    k.box(-.040, .030, -.125, .040, .040, .125, INK)
    for s in (-1, 1):
        k.box(-.038, .030, s*.125-.004, .038, .050, s*.125+.004, RED, bevel=.001)
        for x in (-.024, .024):
            with k.at(x, .040, s*.129, tilt=90*s):
                k.lathe([(.0035, 0), (.0035, .008), (.007, .009), (.007, .011), (0, .011)], 8, STEEL, cap=False)
    with k.at(0, .072, 0, tilt=90):
        k.lathe([(0, -.035), (.028, -.035), (.028, .110), (.030, .112), (.030, .120), (.024, .122), (0, .123)], 18, GREEN, cap=False)
        for y in (.0, .04, .08):
            k.lathe([(.0280, y-.001), (.0302, y+.0005), (.0302, y+.0045), (.0280, y+.006)], 18, BRASS, cap=False)
    for s in (-1, 1):                                         # tanks, a line round them
        k.box(s*.032-.008, .040, -.030, s*.032+.008, .088, .072, GREEN, 'd', bevel=.002)
        k.boxes([(s*.0410-.0012, .046, -.024, s*.0410+.0012, .0475, .066), (s*.0410-.0012, .081, -.024, s*.0410+.0012, .0825, .066)], YELLOW)
    k.lathe([(.010, .098), (.0085, .104), (.0085, .128), (.012, .131), (.012, .134), (.0078, .134), (.0068, .122), (0, .122)], 12, INK, (0, 0, .092), cap=False)      # and soot within
    k.lathe([(.0135, .094), (.0118, .0975), (.0115, .101)]+[(.0115*math.cos(a), .104+.0115*math.sin(a)) for a in np.linspace(0, math.pi/2, 8)], 24, BRASS, (0, 0, .040), cap=False, sharp=85)
    k.lathe([(.004, .098), (.004, .112), (.006, .113), (0, .115)], 8, BRASS, (0, 0, .006), cap=False)
    # the cab
    k.box(-.040, .040, -.118, .040, .086, -.034, GREEN, 'd')
    for x in (-.038, .038):
        for z in (-.114, -.038):
            k.box(x-.002, .086, z-.003, x+.002, .122, z+.003, GREEN, 'ud')
    k.sheet([[(x, .122+.007*(1-(x/.045)**2), z) for z in (-.124, -.028)] for x in np.linspace(-.045, .045, 7)], INK, two=True)
    k.box(-.0422, .056, -.100, .0422, .072, -.060, ('stucco', rgb(248, 238, 210)), 'ud')
    egg(k, .012, .098, -.075, .007, .009, .007, (G, rgb(236, 190, 150)), 8, 5)          # he drives; he has his back to nobody
    k.lathe([(.011, .076), (.008, .092), (0, .093)], 8, BLUE, (.012, 0, -.075), cap=False)
    k.box(.004, .105, -.083, .020, .109, -.066, INK)
    for z, r in ((.080, .019), (.028, .022), (-.030, .022), (-.088, .015)):
        for s in (-1, 1):
            wheel(k, s*GAUGE/2, r+.004, z, r, .006, RED, STEEL)
    for s in (-1, 1):
        k.box(s*.029-.0015, .021, -.032, s*.029+.0015, .026, .066, STEEL)
    k.lathe([(.0045, 0), (.0045, .007), (0, .0075)], 8, ('stucco', rgb(255, 240, 190), LIT), (0, .108, .118), ao=.6, cap=False)


def bogie(k, z):
    for s in (-1, 1):
        for q in (-.022, .022):
            wheel(k, s*GAUGE/2, .015, z+q, .011, .005, INK, STEEL, 10)
    k.box(-.018, .014, z-.030, .018, .024, z+.030, INK)


def _coaches():
    for i, m in enumerate((BLUE, RED)):
        def make(k, m=m):
            k.box(-.036, .026, -.128, .036, .056, .128, m, 'd', bevel=.002)
            k.box(-.036, .088, -.128, .036, .098, .128, m, 'd')
            k.boxes([(s*.0345-.0015, .056, -.128+.0365*j, s*.0345+.0015, .088, -.128+.0365*j+.005) for s in (-1, 1) for j in range(8)], CREAM)
            k.box(-.032, .057, -.124, .032, .087, .124, ('stucco', rgb(255, 214, 130), LIT), 'ud', ao=.10)
            k.boxes([(-.036, .056, s*.1265-.0015, .036, .088, s*.1265+.0015) for s in (-1, 1)], CREAM)
            k.sheet([[(x, .098+.012*(1-(x/.040)**2), z) for z in (-.132, .132)] for x in np.linspace(-.040, .040, 7)], (G, rgb(222, 222, 216)), two=True)
            k.boxes([(s*.0370-.0012, .050, -.122, s*.0370+.0012, .0520, .122) for s in (-1, 1)], YELLOW)
            for z in (-.080, .080):
                bogie(k, z)
            for s in (-1, 1):
                k.box(-.004, .028, s*.128-.010, .004, .034, s*.128+.010, INK)
        named(f'tt_coach{i}', make)


_coaches()


def truck(k, m, h=.030):
    k.box(-.034, .024, -.072, .034, .030, .072, INK)
    k.boxes([(-.034, .030, -.072, -.031, .030+h, .072), (.031, .030, -.072, .034, .030+h, .072), (-.031, .030, -.072, .031, .030+h, -.069), (-.031, .030, .069, .031, .030+h, .072)], m)
    for z in (-.044, .044):
        for s in (-1, 1):
            wheel(k, s*GAUGE/2, .016, z, .012, .005, INK, STEEL, 10)
    for s in (-1, 1):
        k.box(-.004, .026, s*.074-.010, .004, .032, s*.074+.010, INK)


@thing
def tt_truck_mouse(k):
    """One sugar mouse, first class."""
    truck(k, (G, rgb(150, 110, 70)), .016)
    pink = (G, rgb(248, 176, 188), SHINY)
    egg(k, 0, .046, -.004, .022, .020, .040, pink)
    egg(k, 0, .050, .032, .013, .013, .018, pink)
    for s in (-1, 1):
        egg(k, s*.011, .064, .022, .007, .008, .003, pink, 8, 5)
        egg(k, s*.007, .053, .045, .0018, .0018, .0018, INK, 6, 4)
    k.tube([(0, .040, -.042), (.010, .042, -.058), (-.006, .044, -.074), (.004, .046, -.088)], .0016, ('cloth', rgb(240, 230, 210)), 5)


@thing
def tt_truck_coal(k):
    truck(k, (G, rgb(110, 116, 122)), .030)
    r = Random(2)
    for i in range(34):
        s = r.uniform(.005, .010)
        with k.at(r.uniform(-.024, .024), .056+.008*r.random(), r.uniform(-.060, .060), r.random()*90, r.random()*60):
            k.box(-s, -s*.7, -s, s, s*.7, s, ('gloss', rgb(26, 26, 28), SHINY))


@thing
def tt_van(k):
    """The guard's: a lamp at the end that somebody has never forgotten."""
    k.box(-.034, .026, -.074, .034, .092, .074, (G, rgb(120, 60, 44), SHINY), 'd', bevel=.002)
    k.boxes([(s*.0350-.0012, .030, -.070+.020*j, s*.0350+.0012, .090, -.070+.020*j+.0018) for s in (-1, 1) for j in range(8)], INK)
    k.sheet([[(x, .092+.010*(1-(x/.038)**2), z) for z in (-.080, .080)] for x in np.linspace(-.038, .038, 7)], (G, rgb(214, 214, 208)), two=True)
    for z in (-.044, .044):
        for s in (-1, 1):
            wheel(k, s*GAUGE/2, .016, z, .012, .005, INK, STEEL, 10)
    k.box(-.012, .058, -.0764, .012, .078, -.074, ('stucco', rgb(255, 214, 130), LIT), 'f', ao=.2)
    egg(k, .022, .044, -.077, .004, .005, .004, ('stucco', rgb(255, 60, 40), LIT), 8, 5)


@thing
def tt_puff(k):
    """Smoke: cotton wool on nothing."""
    r = Random(4)
    for i in range(5):
        egg(k, r.uniform(-.012, .012), r.uniform(-.008, .012), r.uniform(-.014, .014), *(r.uniform(.010, .016) for _ in range(3)), ('cloth', rgb(255, 255, 255)), 14, 8)


@thing
def tt_arches(k):
    """A length of viaduct, half a metre, two arches: brick to a scale of its own. Its deck at y = 0."""
    from kit import arch
    b = ('brick_red', rgb(236, 214, 200))
    line = [(-.25, -.135)]                                    # one outline that goes up and over: a hole cut down to the ground leaves a floor across it
    for x in (-.125, .125):
        p = arch(x, -.135, .170, .105).p
        i = int(np.argmin(p[:, 0]+10*(p[:, 1] > p[:, 1].min()+1e-6)))       # its left foot
        line += [tuple(q) for q in np.roll(p, -i-1, 0)[::-1]]
    k.plate(line+[(.25, -.135), (.25, -.006), (-.25, -.006)], [], -.065, .065, b, back=True, edge=True)
    for a, b in ((-.25, -.207), (-.043, .043), (.207, .25)):    # the feet of the piers
        k.box(a, -.142, -.069, b, -.128, .069, ('limestone', rgb(236, 230, 214)))
    k.box(-.25, -.014, -.075, .25, 0, .075, ('limestone', rgb(236, 230, 214)), 'lr')
    for s in (-1, 1):
        k.box(-.25, 0, s*.070-.004, .25, .016, s*.070+.004, ('limestone', rgb(236, 230, 214)), 'dlr')


@thing
def tt_halt(k):
    """Harold's Halt: a platform, a shelter, a lamp, two people who have been waiting since 1971. The rails run along its front at z = 0."""
    k.box(-.36, 0, .040, .36, .026, .130, ('concrete', rgb(214, 208, 194)), 'd', bevel=.002)
    k.box(-.36, .026, .0375, .36, .0284, .046, (G, rgb(250, 250, 244)), 'd')
    k.box(-.16, .026, .085, .06, .100, .128, (G, rgb(204, 150, 84)), 'df')
    k.boxes([(-.16, .026, .083, -.156, .100, .087), (.056, .026, .083, .060, .100, .087), (-.052, .026, .083, -.048, .100, .087)], GREEN)
    slab(k, [(.070, .100), (.140, .100), (.140, .106), (.105, .118), (.070, .106)], -.175, .075, GREEN)
    k.box(-.14, .026, .108, .04, .044, .122, PINE, 'd')
    with k.at(.20, 0, .110):
        for x in (-.052, .052):
            k.box(x-.002, .026, -.002, x+.002, .086, .002, GREEN)
        k.picture('tt_signal', -.060, .052, .060, .090, .0044)
        with k.at(0, 0, 0, turn=180):
            k.picture('tt_signal', -.060, .052, .060, .090, .0044)
    k.tube([(-.28, .026, .110), (-.28, .112, .110)], .0022, INK, 6)
    egg(k, -.28, .118, .110, .007, .008, .007, ('stucco', rgb(255, 226, 160), LIT), 8, 5)
    for x, m, h in ((-.10, BLUE, .046), (.115, RED, .050)):
        k.lathe([(.012, .026), (.009, .026+h*.55), (.006, .026+h*.66), (0, .026+h*.67)], 10, m, (x, 0, .078), cap=False)
        egg(k, x, .026+h*.80, .078, .0068, .0080, .0068, (G, rgb(240, 200, 160)), 8, 5)
    k.box(.128, .026, .070, .146, .038, .086, (G, rgb(120, 76, 44)), 'd')


@thing
def tt_hill(k):
    """Barrow Knoll in papier mache: a hole through it, sheep on it. The rails go through along z."""
    r = np.random.default_rng(8)
    n, m = 22, 7
    ph, u = np.linspace(0, TAU, n+1), np.linspace(0, 1, m+1)
    rough = 1+.10*r.standard_normal((n+1, m+1))
    rough[-1] = rough[0]
    rough[:, -1] = rough[0, -1]
    rad = .30*(1-u**1.6)**.8*rough
    g = np.stack([rad*np.cos(ph)[:, None]*.86, .34*np.broadcast_to(u, (n+1, m+1))**1.1*(1+.25*(rough-1)), -rad*np.sin(ph)[:, None]*1.15], -1)
    k.sheet(g, ('stucco', rgb(108, 148, 74)), around=True, smooth=False)
    from kit import arch
    for s in (-1, 1):                                         # its mouths, faced with stone
        with k.at(0, 0, s*.335, turn=0 if s > 0 else 180):
            k.plate(arch(0, 0, .170, .205), [arch(0, 0, .112, .160)], -.05, .006, ('limestone', rgb(214, 206, 188)), edge=True, back=True)
    lining = arch(0, 0, .112, .160).p[1:]                      # the tunnel from within
    k.sheet(np.array([[(x, y, z) for z in (-.29, .29)] for x, y in np.r_[lining, [(-.056, 0)]]]), ('stucco', rgb(70, 62, 56)), two=True, smooth=False)
    for i in range(7):
        a = i*2.4
        q = .13+.012*i
        x, z, y = q*math.cos(a), q*math.sin(a), .30-.95*q
        egg(k, x, y+.018, z, .010, .008, .013, ('cloth', rgb(248, 246, 238)), 8, 5, turn=i*50)
        egg(k, x+.012*math.sin(i*.87), y+.022, z+.012*math.cos(i*.87), .004, .005, .005, INK, 6, 4)
    for i in range(5):
        a = 1+i*1.3
        x, z = .20*math.cos(a), .22*math.sin(a)
        k.lathe([(.024, .03), (.018, .07), (.010, .11), (.001, .14)], 7, ('stucco', rgb(48, 92, 56)), (x, .05, z), cap=False)


@thing
def tt_lighthouse(k):
    k.lathe([(.055, 0), (.050, .02), (.034, .25), (.044, .256), (.044, .264)], 16, CREAM, cap=False)
    for y in (.05, .13, .21):
        t = (y-.02)/.23
        k.lathe([(.0500-.016*t, y-.001), (.0525-.016*t, y), (.0525-.016*(t+.15), y+.034), (.0500-.016*(t+.15), y+.035)], 16, RED, cap=False)
    k.lathe([(.022, .264), (.022, .294)], 10, ('stucco', rgb(255, 236, 170), LIT), ao=.5, cap=False)
    k.lathe([(.028, .294), (.020, .306), (.004, .318), (0, .326)], 12, RED, cap=False)


@thing
def tt_minster(k):
    """The Minster, out of matchsticks: eleven thousand, says the card, and one that was a toothpick."""
    m = ('oak', rgb(226, 188, 122))
    k.box(-.075, 0, -.20, .075, .15, .12, m, 'd')
    with k.at(0, 0, -.04, turn=90):
        slab(k, [(-.080, .148), (.080, .148), (0, .235)], -.165, .165, ('oak', rgb(176, 136, 84)))
    k.box(-.13, 0, -.07, .13, .15, .01, m, 'd')
    slab(k, [(-.075, .148), (.015, .148), (-.030, .225)], -.135, .135, ('oak', rgb(176, 136, 84)))
    for x in (-.055, .055):
        k.box(x-.034, 0, .115, x+.034, .28, .185, m, 'd')
        for a, b in ((-.028, -.028), (.028, -.028), (.028, .028), (-.028, .028)):
            k.lathe([(.006, .28), (.001, .315)], 5, m, (x+a, 0, .150+b), cap=False)
    k.box(-.04, .15, -.072, .04, .30, .012, m, 'd')
    k.lathe([(.036, .30), (.001, .47)], 8, ('oak', rgb(176, 136, 84)), (0, 0, -.030), cap=False)
    with k.at(0, .115, .1855, tilt=90):
        k.lathe([(.017, 0), (0, .0006)], 14, (G, rgb(120, 40, 60)), cap=False)


# ==================================================================================================== on the shelves
def _bears():
    """Bears, sitting; each looks as if it had been about to say something."""
    def make(k):
        muzzle = ('cloth', rgb(236, 214, 170))
        egg(k, 0, .085, 0, .062, .075, .056, DYC, big=True)
        egg(k, 0, .190, .010, .056, .052, .050, DYC, big=True)
        for s in (-1, 1):
            egg(k, s*.044, .232, .004, .021, .021, .011, DYC, 10, 6)
            egg(k, s*.044, .231, .010, .013, .013, .007, muzzle, 8, 5)
            egg(k, s*.072, .108, .022, .022, .046, .022, DYC, 10, 6, roll=-s*38, tilt=-30)
            egg(k, s*.046, .030, .060, .025, .025, .052, DYC, 10, 6, turn=s*16)
            egg(k, s*.060, .032, .108, .020, .024, .008, muzzle, 10, 5, turn=s*16)
            egg(k, s*.020, .203, .056, .0055, .0055, .004, INK, 8, 5)
        egg(k, 0, .178, .056, .026, .021, .020, muzzle, 10, 6)
        egg(k, 0, .188, .074, .010, .007, .006, INK, 8, 5)
        for s in (-1, 1):
            k.poly([(0, .140, .062), (s*.032, .126, .058), (s*.032, .154, .058)][::s], RED)
    named('tt_bear', make)


_bears()


@thing
def tt_robot(k):
    """Tin. It walks until there is something in the way, and then it walks on."""
    k.box(-.045, .070, -.030, .045, .165, .030, DY, bevel=.006)
    k.picture('tt_robot', -.036, .080, .036, .152, .0322)
    k.box(-.028, .172, -.024, .028, .222, .024, DY, bevel=.006)
    k.lathe([(.012, .165), (.012, .173)], 10, STEEL, cap=False)
    for s in (-1, 1):
        k.box(s*.024-.018, 0, -.030, s*.024+.018, .022, .036, INK, bevel=.004)
        k.box(s*.024-.012, .022, -.014, s*.024+.012, .072, .014, STEEL, 'ud')
        k.box(s*.054-.008, .085, -.012, s*.054+.008, .155, .012, STEEL, bevel=.003)
        k.box(s*.054-.010, .070, -.012, s*.054+.010, .086, .020, RED, bevel=.003)
        egg(k, s*.012, .200, .024, .007, .007, .003, ('stucco', rgb(255, 220, 90), LIT), 8, 4)
        k.tube([(s*.020, .222, 0), (s*.030, .246, 0)], .0016, STEEL, 5)
        egg(k, s*.030, .248, 0, .004, .004, .004, RED, 6, 4)
    k.box(-.014, .180, .024, .014, .188, .0264, INK, 'b')
    with k.at(.045, .120, 0, roll=-90):                       # its key
        k.tube([(0, 0, 0), (0, .020, 0)], .003, BRASS, 6)
        k.box(-.014, .020, -.0015, .014, .034, .0015, BRASS)


def _tops():
    for i, (a, b) in enumerate(((RED, YELLOW), (BLUE, CREAM), (GREEN, RED))):
        def make(k, a=a, b=b):
            with k.at(0, 0, 0, roll=16):
                k.lathe([(.001, 0), (.004, .008), (.030, .036)], 18, STEEL, cap=False)
                k.lathe([(.030, .036), (.060, .058)], 18, a, cap=False)
                k.lathe([(.060, .058), (.064, .066), (.058, .074)], 18, b, cap=False)
                k.lathe([(.058, .074), (.030, .090), (.010, .096)], 18, a, cap=False)
                k.lathe([(.005, .096), (.004, .150)], 8, STEEL, cap=False)
                egg(k, 0, .156, 0, .011, .011, .011, b, 10, 6)
        named(f'tt_top{i}', make)


_tops()


@thing
def tt_drum(k):
    k.lathe([(.075, 0), (.078, .003), (.078, .016), (.075, .018)], 20, YELLOW, cap=False)
    k.lathe([(.074, .016), (.074, .085)], 20, RED, cap=False)
    k.lathe([(.075, .083), (.078, .085), (.078, .098), (.073, .101), (0, .099)], 20, YELLOW, cap=False)
    k.lathe([(.071, .1008), (0, .1008)], 20, CREAM, cap=False)
    p = [((.0755)*math.cos(TAU*i/20), .018 if i % 2 else .084, .0755*math.sin(TAU*i/20)) for i in range(21)]
    k.tube(p, .0014, ('cloth', rgb(248, 244, 230)), 4, cap=False)
    for s, a in ((-1, 24), (1, -18)):
        with k.at(s*.02, .106, 0, turn=a, roll=90):
            k.lathe([(.003, -.075), (.003, .070), (.006, .076), (.004, .086), (0, .088)], 7, PINE, cap=False)


@thing
def tt_blocks(k):
    r = Random(6)
    for i, (x, y, z) in enumerate(((-.052, 0, 0), (.0, 0, .004), (.052, 0, -.003), (-.024, .046, 0), (.028, .046, .003), (.002, .092, .001))):
        with k.at(x, y, z, turn=r.uniform(-9, 9)):
            k.box(-.022, 0, -.022, .022, .044, .022, PINE, 'd', bevel=.003)
            u = (i*3 % 4)/4
            q = np.array([(-.019, .003, .0242), (.019, .003, .0242), (.019, .041, .0242), (-.019, .041, .0242)])
            k._put(q, np.tile((0, 0, 1.), (4, 1)), ('@tt_abc', None, 0), 1., np.array([(u, 1), (u+.25, 1), (u+.25, 0), (u, 0)]), [(0, 1, 2), (0, 2, 3)])


@thing
def tt_duck(k):
    """On wheels, on a string: it nods."""
    k.box(-.034, .016, -.065, .034, .024, .065, RED, bevel=.003)
    for x in (-.038, .038):
        for z in (-.044, .044):
            wheel(k, x, .016, z, .016, .008, YELLOW, RED, 12)
    egg(k, 0, .062, -.008, .036, .034, .054, YELLOW)
    egg(k, 0, .114, .030, .026, .027, .028, YELLOW)
    egg(k, 0, .108, .062, .013, .006, .017, (G, rgb(240, 120, 30), SHINY), 8, 5)
    egg(k, 0, .076, -.062, .012, .010, .018, YELLOW, 8, 5, tilt=30)
    for s in (-1, 1):
        egg(k, s*.020, .120, .044, .004, .004, .003, INK, 6, 4)
        egg(k, s*.034, .066, -.012, .008, .020, .034, (G, rgb(252, 224, 110), SHINY), 8, 5)
    k.tube([(0, .020, .066), (.010, .004, .096), (-.010, .003, .126), (.014, .003, .156)], .0014, ('cloth', rgb(240, 236, 224)), 4)


def _wind():
    """A penguin of tin with a key in its back, two halves of a waddle."""
    for i in (0, 1):
        def make(k, i=i):
            lean = 7 if i else -7
            with k.at(0, 0, 0, roll=lean):
                egg(k, 0, .056, 0, .030, .052, .028, INK, 14, 8)
                egg(k, 0, .050, .008, .023, .043, .023, CREAM, 14, 8)
                egg(k, 0, .102, .002, .020, .019, .020, INK, 12, 7)
                egg(k, 0, .100, .023, .005, .004, .011, (G, rgb(250, 150, 30), SHINY), 8, 5)
                for s in (-1, 1):
                    egg(k, s*.009, .107, .017, .0042, .0052, .0030, CREAM, 8, 5)
                    egg(k, s*.009, .107, .0196, .0019, .0025, .0014, INK, 6, 4)
                    egg(k, s*.031, .060, 0, .005, .028, .013, INK, 8, 6, roll=s*(-20 if (s > 0) == bool(i) else -8))
                    egg(k, s*.014, .005+(.008 if (s > 0) == bool(i) else 0), .012, .013, .005, .019, (G, rgb(250, 150, 30), SHINY), 8, 5)
                with k.at(0, .060, -.028, tilt=-90):
                    k.tube([(0, 0, 0), (0, .016, 0)], .0024, BRASS, 6)
                    k.box(-.013, .016, -.0014, .013, .030, .0014, BRASS)
        named(f'tt_walk{i}', make)


_wind()


@thing
def tt_jack(k):
    """Out of the box, as usual."""
    k.box(-.050, 0, -.050, .050, .096, .050, BLUE, bevel=.003)
    for i, c in enumerate((RED, YELLOW)):
        k.box(-.053, .004+.082*i, -.053, .053, .0135+.080*i, .053, c)
    with k.at(0, .096, -.050, tilt=-70):
        k.box(-.050, 0, 0, .050, .006, .100, BLUE, bevel=.002)
    t = np.linspace(0, 1, 40)
    k.tube(np.stack([.022*np.cos(t*TAU*5), .05+.10*t, .022*np.sin(t*TAU*5)], 1), .0024, STEEL, 5)
    k.lathe([(.034, .140), (.020, .172), (.012, .180)], 12, YELLOW, cap=False)
    egg(k, 0, .200, .002, .028, .030, .027, (G, rgb(244, 210, 172), SHINY), 12, 8)
    egg(k, 0, .199, .030, .006, .006, .006, RED, 8, 5)
    for s in (-1, 1):
        egg(k, s*.010, .208, .026, .003, .004, .002, INK, 6, 4)
        k.tube([(s*.006, .222, 0), (s*.034, .250, 0), (s*.056, .226, 0)], [.018, .011, .004], RED if s < 0 else GREEN, 8)
        egg(k, s*.057, .222, 0, .007, .007, .007, BRASS, 8, 5)
    k.tube([(-.010, .188, .025), (0, .184, .027), (.010, .188, .025)], .0014, RED, 4)


@thing
def tt_car(k):
    """Pressed tin, a driver painted on the window."""
    side = [(-.080, .014), (.080, .014), (.082, .034), (.050, .042), (.026, .064), (-.030, .066), (-.060, .042), (-.082, .038)]
    slab(k, side, -.032, .032, DY)
    slab(k, [(-.026, .043), (.020, .043), (.012, .059), (-.024, .060)], -.0342, .0342, (G, rgb(200, 224, 232), SHINY))
    for x in (-.032, .032):
        for z in (-.050, .050):
            wheel(k, x, .014, z, .014, .009, INK, CREAM, 12)
    for s in (-1, 1):
        k.box(-.034, .018, s*.083-.003, .034, .024, s*.083+.003, STEEL)
        egg(k, s*.020, .032, .081, .006, .006, .004, YELLOW, 8, 5)


@thing
def tt_boat(k):
    """A sloop for the pond, varnished."""
    n, m = 13, 6
    t, u = np.linspace(-1, 1, n), np.linspace(-1, 1, m+1)
    w = .040*np.sqrt(np.clip(1-np.abs(t)**2.6, 0, 1))
    g = np.array([[(w[i]*math.sin(a*math.pi/2), .050-.030*math.cos(a*math.pi/2)*(1-.3*abs(t[i])), .13*t[i]) for a in u] for i in range(n)])
    k.sheet(g, DY, two=True)
    k.poly([(w[i], .049, .13*t[i]) for i in range(n)]+[(-w[i], .049, .13*t[i]) for i in range(n-1, -1, -1)], PINE, n=(0, 1, 0))
    k.box(-.003, 0, -.040, .003, .024, .040, INK)
    k.tube([(0, .05, .02), (0, .36, .016)], .003, PINE, 6)
    k.tube([(0, .075, .018), (0, .070, -.115)], .0022, PINE, 5)
    k.sheet([[(.0, .076+.27*v, .015-.125*u*(1-v)) for v in np.linspace(0, 1, 5)] for u in np.linspace(0, 1, 4)], ('cloth', rgb(248, 244, 232)), two=True)
    k.sheet([[(.0, .070+.24*v, .024+.095*u*(1-v)) for v in np.linspace(0, 1, 5)] for u in np.linspace(0, 1, 3)], ('cloth', rgb(210, 60, 50)), two=True)


def _dolls():
    """Wood, turned; a painted face with no opinion."""
    def make(k):
        k.lathe([(.040, 0), (.042, .006), (.030, .060), (.018, .096), (.014, .104)], 14, DY, cap=False)
        k.lathe([(.0415, .012), (.0385, .024)], 14, CREAM, cap=False)
        with k.at(0, .128, 0):
            t = np.linspace(-math.pi/2, math.pi/2, 9)
            k.lathe([(max(1e-4, .027*math.cos(q)), .027*math.sin(q)) for q in t], 14, (G, rgb(240, 206, 170), SHINY), cap=False, sharp=85)
            a = np.linspace(-.72, .72, 7)
            b = np.linspace(-.62, .62, 6)
            g = np.array([[(.0274*math.sin(x)*math.cos(y), .0274*math.sin(y), .0274*math.cos(x)*math.cos(y)) for y in b] for x in a])
            uv = np.array([[(i/6, 1-j/5) for j in range(6)] for i in range(7)])
            k.sheet(g, ('@tt_face', None), uv=uv)
        egg(k, 0, .138, -.006, .0295, .024, .0275, ('cloth', rgb(110, 62, 34)), 12, 7)
        for s in (-1, 1):
            egg(k, s*.030, .124, -.004, .009, .015, .009, ('cloth', rgb(110, 62, 34)), 8, 5)
            k.tube([(s*.018, .092, 0), (s*.042, .066, .010)], .0055, DY, 6)
            egg(k, s*.045, .062, .012, .006, .006, .006, (G, rgb(240, 206, 170)), 8, 5)
    named('tt_doll', make)


_dolls()


@thing
def tt_ball(k):
    for i in range(6):
        m = (RED, CREAM, BLUE, CREAM, YELLOW, CREAM)[i]
        t = np.linspace(-math.pi/2, math.pi/2, 9)
        a = np.linspace(TAU*i/6, TAU*(i+1)/6, 4)
        g = np.array([[(.095*math.cos(q)*math.cos(x), .095+.095*math.sin(q), .095*math.cos(q)*math.sin(x)) for q in t] for x in a])
        k.sheet(g, m, flip=True)


def lids(k, names, w, h, d, r, lean=0.):
    """Boxes stood on a shelf, their lids to the customer."""
    x = 0.
    for n in names:
        with k.at(x+w/2+r.uniform(-.003, .003), 0, 0, tilt=lean, turn=r.uniform(-2, 2)):
            c = room_mean(n)
            k.box(-w/2, 0, -d, w/2, h, 0, ('stucco', c), 'fd')
            k.picture(n, -w/2, 0, w/2, h, .0004, flags=SHINY)
        x += w+.012


def room_mean(name):
    import room_paint
    a = room_paint.average(('pic', name))
    return rgb(*(int(255*min(1, max(0, v))**(1/2.2)) for v in a))


def _boxes():
    r = Random(3)
    g, q = [n[0] for n in paint.GAMES], ['tt_k0', 'tt_k1', 'tt_k2', 'tt_k3']
    for i in range(4):
        row = [g[(i*2+j*3) % 8] for j in range(3)]

        def games(k, row=row):
            with k.at(-.42, 0, .05):
                lids(k, row, .27, .2025, .045, r, -7)
        named(f'tt_games{i}', games)

        def pile(k, i=i):
            """Lying, their ends to the front."""
            y = 0.
            for j in range(5):
                n = g[(i*3+j*2) % 8] if j % 2 else q[(i+j) % 4]
                w, d, h = (.27, .20, .042) if j % 2 else (.24, .16, .055)
                with k.at(r.uniform(-.012, .012), y, r.uniform(-.01, .01), turn=r.uniform(-5, 5)):
                    k.box(-w/2, 0, -d/2, w/2, h, d/2, ('stucco', room_mean(n)), 'd')
                    k.lying(n, -w/2+.004, -d/2+.004, w/2-.004, d/2-.004, h+.0022) if j == 4 else k.box(-w*.36, h*.2, d/2, w*.36, h*.8, d/2+.0022, CREAM, 'b')
                y += h
        named(f'tt_pile{i}', pile)
    for i in range(2):
        row = [q[(i+j) % 4] for j in range(3)]

        def kits(k, row=row):
            with k.at(-.40, 0, .05):
                lids(k, row, .25, .1625, .05, r, -7)
        named(f'tt_kits{i}', kits)


_boxes()


@thing
def tt_marbles(k):
    """A jar as high as a knee, glass within glass."""
    k.lathe([(.075, 0), (.080, .006), (.080, .20), (.058, .225), (.058, .240)], 18, 'glass', cap=False)
    r = Random(9)
    many = 96 if FINE[0] == 1 else 36
    for i in range(many):
        a, q = r.random()*TAU, (.050+.019*(i % 3 > 0 or many < 96))*math.sqrt(.55+.45*r.random())
        y = .010+.165*(i/many)
        egg(k, q*math.cos(a), y+.004, q*math.sin(a), .0112, .0112, .0112, (G, r.choice((rgb(40, 120, 200), rgb(220, 60, 50), rgb(240, 200, 60), rgb(60, 170, 100), rgb(230, 240, 240), rgb(150, 70, 170))), SHINY), 5, 3)


@thing
def tt_kite(k):
    """Hung under the ceiling by its middle; the origin is the nail."""
    k.tube([(0, 0, 0), (0, -.30, 0)], .001, ('cloth', rgb(220, 220, 214)), 4)
    with k.at(0, -.30, 0, tilt=62):
        q = [(0, .36, 0), (-.26, .06, 0), (0, -.40, 0), (.26, .06, 0)]
        for i in range(4):
            a, b = q[i], q[(i+1) % 4]
            k.poly([(0, .06, .014), a, b], DYC if i % 2 else ('cloth', rgb(248, 240, 220)))
            k.poly([(0, .06, .014), b, a], DYC if i % 2 else ('cloth', rgb(248, 240, 220)))
        k.tube([(0, .36, 0), (0, -.40, 0)], .004, PINE, 5)
        k.tube([(-.26, .06, 0), (0, .06, .014), (.26, .06, 0)], .004, PINE, 5)
        t = np.linspace(0, 1, 9)
        p = np.stack([.07*np.sin(t*9), -.40-.55*t, .10*t], 1)
        k.tube(p, .0014, ('cloth', rgb(230, 226, 214)), 4)
        for i in range(1, 8):
            with k.at(*p[i], roll=i*40):
                for t_ in (0, 180):
                    with k.at(0, 0, 0, turn=t_):
                        k.poly([(-.030, -.012, 0), (0, 0, 0), (-.030, .012, 0)], DYC)
                        k.poly([(.030, .012, 0), (0, 0, 0), (.030, -.012, 0)], DYC)


@thing
def tt_biplane(k):
    """Balsa and doped paper; the origin is the nail."""
    k.tube([(0, 0, 0), (0, -.26, 0)], .001, ('cloth', rgb(220, 220, 214)), 4)
    with k.at(0, -.36, 0, tilt=8, roll=14):
        k.tube([(0, 0, .16), (0, .004, .08), (0, .004, -.04), (0, .010, -.20)], [.026, .032, .028, .008], RED, 10)
        for y in (-.028, .070):
            k.box(-.30, y, -.012, .30, y+.007, .078, CREAM, bevel=.003)
        for x in (-.20, .20):
            for z in (.0, .066):
                k.tube([(x, -.024, z), (x, .072, z)], .0025, PINE, 5)
        k.box(-.085, .012, -.215, .085, .017, -.165, CREAM)
        k.box(-.003, .010, -.225, .003, .075, -.172, RED)
        for s in (-1, 1):
            wheel(k, s*.046, -.070, .070, .020, .008, INK, CREAM, 12)
            k.tube([(s*.046, -.070, .070), (s*.014, -.020, .060)], .003, INK, 5)
        k.box(-.075, -.007, .186, .075, .007, .190, PINE)
        egg(k, 0, 0, .188, .010, .010, .012, BRASS, 8, 5)
        egg(k, 0, .044, .010, .014, .016, .014, ('cloth', rgb(120, 76, 44)), 8, 5)


@thing
def tt_horse(k):
    """A dapple grey on bow rockers: seventeen hands of patience. Four foot to the ears; he looks along +z."""
    grey, pale, dark = ('stucco', rgb(196, 198, 200)), ('stucco', rgb(232, 232, 230)), ('cloth', rgb(52, 50, 54))
    leather, red = ('cloth', rgb(126, 62, 34), SHINY), ('cloth', rgb(156, 30, 34))
    # body and neck as one swelling line
    p = np.array([(0, .66, -.34), (0, .70, -.22), (0, .68, -.04), (0, .69, .12), (0, .74, .24), (0, .88, .34), (0, 1.02, .39), (0, 1.09, .43)])
    r = [.085, .145, .140, .140, .135, .092, .070, .062]
    t = np.linspace(0, len(p)-1, 26)
    q = np.stack([np.interp(t, np.arange(len(p)), p[:, i]) for i in range(3)], 1)
    for _ in range(2):
        q[1:-1] = (q[:-2]+2*q[1:-1]+q[2:])/4
    k.tube(q, np.interp(t, np.arange(len(p)), r), grey, 16)
    egg(k, 0, .68, -.33, .100, .110, .070, grey, 14, 8)
    k.tube([(0, 1.10, .42), (0, 1.08, .52), (0, 1.02, .62), (0, .99, .67)], [.066, .060, .044, .036], grey, 14)      # head
    egg(k, 0, .985, .675, .036, .034, .030, pale, 12, 7)
    for s in (-1, 1):
        egg(k, s*.012, .995, .702, .005, .007, .004, dark, 6, 4)
        egg(k, s*.052, 1.085, .515, .009, .012, .012, (G, rgb(40, 24, 18), SHINY), 8, 6)
        with k.at(s*.034, 1.155, .435, roll=-s*14, tilt=-8):
            k.lathe([(.020, 0), (.017, .030), (.001, .075)], 8, grey, cap=False)
        # legs, stretched as if he had been about to
        for a in ([(s*.085, .66, .16), (s*.110, .50, .30), (s*.115, .36, .43), (s*.115, .25, .56)], [(s*.085, .66, -.26), (s*.110, .52, -.34), (s*.115, .38, -.42), (s*.115, .25, -.56)]):
            k.tube(a, [.070, .048, .032, .027], grey, 12)
            k.tube([a[3], (a[3][0], .205, a[3][2]+(.02 if a[3][2] > 0 else -.02))], [.030, .038], dark, 10)
        # the rocker under them: a bow of ash
        u = np.linspace(-1, 1, 21)
        bow = np.stack([np.full(21, s*.150), .030+.165*np.abs(u)**2.1, .82*u], 1)
        k.sheet(np.stack([bow+(-.014, -.022, 0), bow+(.014, -.022, 0), bow+(.014, .022, 0), bow+(-.014, .022, 0), bow+(-.014, -.022, 0)], 1), (G, rgb(40, 96, 72), SHINY), smooth=False, flip=True)
        for e in (0, -1):
            egg(k, s*.150, bow[e][1], bow[e][2], .017, .026, .020, (G, rgb(40, 96, 72), SHINY), 8, 5)
    for z in (-.56, .56):
        y = .030+.165*(abs(z)/.82)**2.1+.022
        k.box(-.19, y, z-.035, .19, y+.028, z+.035, (G, rgb(40, 96, 72), SHINY), bevel=.006)
        for s in (-1, 1):
            k.box(s*.115-.02, y+.028, z-.03, s*.115+.02, .22, z+.03, (G, rgb(40, 96, 72), SHINY), bevel=.004)
    g = Random(5)
    for i in range(70):                                       # dapples, paler than he is
        a, z = g.uniform(.3, 2.84), g.uniform(-.36, .20)
        rr = float(np.interp(z, p[:5, 2], r[:5]))
        x, y = math.cos(a)*(rr+.0015), float(np.interp(z, p[:5, 2], p[:5, 1]))+math.sin(a)*(rr+.0015)
        s = g.uniform(.008, .016)
        with k.at(x, y, z, turn=0, roll=math.degrees(a)-90, tilt=0):
            k.poly([(s*math.cos(b), 0, -s*math.sin(b)) for b in np.linspace(0, TAU, 8)[:-1]], pale)
    for i in range(24):                                       # mane, tail
        v = i/23
        y, z = .84+.33*v, .26+.13*v
        for s in (-1, 1):
            k.tube([(s*.010, y+.045, z-.015), (s*(.045+.02*g.random()), y-.01, z-.05), (s*(.055+.02*g.random()), y-.09-.03*g.random(), z-.045)], [.010, .008, .002], dark, 4, cap=False)
    for i in range(12):
        a = TAU*i/12
        k.tube([(.01*math.cos(a), .70, -.40), (.035*math.cos(a), .66+.02*math.sin(a), -.50), (.045*math.cos(a), .50, -.55+.02*math.sin(a)), (.03*math.cos(a), .34+.05*g.random(), -.52)], [.010, .012, .010, .002], dark, 5, cap=False)
    # the saddle, the bridle, the stirrups
    u, v = np.linspace(-1, 1, 11), np.linspace(-1, 1, 9)
    k.sheet([[(.150*math.sin(a*1.35), .690+.150*math.cos(a*1.35)+.030*b*b, -.02+.13*b) for b in v] for a in u], leather, two=True)
    k.sheet([[(.146*math.sin(a*1.9), .688+.146*math.cos(a*1.9), -.02+.16*b) for b in v] for a in u], red, two=True)
    for s in (-1, 1):
        k.tube([(s*.150, .70, .00), (s*.170, .56, .02), (s*.172, .46, .02)], .006, leather, 5)
        k.tube([(s*.172+.028*math.cos(a), .43+.035*math.sin(a), .02) for a in np.linspace(0, TAU, 11)], .004, BRASS, 5, closed=True)
        k.tube([(s*.050, 1.02, .600), (s*.058, 1.09, .500), (s*.048, 1.145, .430)], .005, leather, 5)
        k.tube([(s*.044, 1.00, .620), (s*.070, .93, .42), (s*.050, .86, .20)], .004, leather, 5)
        egg(k, s*.046, 1.005, .622, .010, .010, .004, BRASS, 8, 5)
    k.tube([(-.046, 1.035, .575), (0, 1.075, .588), (.046, 1.035, .575)], .005, leather, 5)


@thing
def tt_dollhouse(k):
    """Open in front: four rooms, a staircase to nowhere, and somebody has left the light on."""
    w, h, d = .33, .46, .30
    wall = (G, rgb(206, 226, 214))
    k.box(-w, 0, -d, w, h, -d+.012, wall)
    for s in (-1, 1):
        k.box(s*w-.006, 0, -d, s*w+.006, h, 0, wall)
    for y in (0, .225, h-.01):
        k.box(-w, y, -d, w, y+.010, 0, PINE)
    k.box(-.004, .01, -d, .004, h, -.004, wall)
    slab(k, [(-d-.03, h), (.03, h), (-d/2, h+.20)], -w-.02, w+.02, (G, rgb(150, 60, 50)))
    k.box(.16, h+.06, -.20, .22, h+.24, -.14, ('brick_red', rgb(236, 214, 200)))
    for i, (x, y, c) in enumerate(((-w, .01, (250, 222, 170)), (.004, .01, (196, 220, 236)), (-w, .235, (240, 190, 196)), (.004, .235, (214, 230, 180)))):
        k.rect(x+.007, y, x+w-.008, y+.213, -d+.0142, ('stucco', rgb(*c)))
    k.box(-.26, .01, -.20, -.10, .055, -.10, RED, bevel=.004)
    k.box(-.26, .055, -.20, -.10, .10, -.18, RED, bevel=.004)
    k.lathe([(.045, .066), (.045, .072), (0, .072)], 14, PINE, (.18, 0, -.13), cap=False)
    k.lathe([(.006, .01), (.006, .066)], 6, PINE, (.18, 0, -.13), cap=False)
    k.box(-.27, .235, -.24, -.09, .275, -.08, CREAM, bevel=.006)
    k.box(-.26, .275, -.23, -.19, .290, -.17, (G, rgb(250, 250, 250)), bevel=.004)
    k.box(.10, .235, -.26, .24, .36, -.18, (G, rgb(120, 80, 50), SHINY), bevel=.004)
    for x, y in ((-.165, .205), (.165, .205), (-.165, .430), (.165, .430)):
        egg(k, x, y, -.14, .010, .010, .010, ('stucco', rgb(255, 230, 170), LIT), 8, 5)


# ==================================================================================================== Last Boat Home
def _fleet():
    """Twelve boats of tin, one inch and a half: three for fish, four for coal, five for people. Bows to +x, out to sea."""
    kinds = ((RED, 'fish'), (INK, 'coal'), (BLUE, 'ferry'))
    for i, (m, sort) in enumerate(kinds):
        def make(k, m=m, sort=sort):
            n = 11
            t = np.linspace(-1, 1, n)
            w = .0115*np.sqrt(np.clip(1-np.maximum(0, t)**2.4-np.maximum(0, -t)**7*.7, 0, 1))
            for y0, y1, c in ((0, .005, (G, rgb(150, 40, 36), SHINY)), (.005, .013, m)):
                g = np.array([[(.030*t[j], y0, s*w[j]*(.86 if y0 == 0 else 1)) if q == 0 else (.030*t[j]+.002*max(0, t[j]), y1, s*w[j]*1.06) for q in (0, 1)] for s, idx in ((1, range(n)), (-1, range(n-1, -1, -1))) for j in idx])
                k.sheet(g, c, smooth=False, two=True)
            k.poly([(.030*t[j], .0118, w[j]) for j in range(n)]+[(.030*t[j], .0118, -w[j]) for j in range(n-1, -1, -1)], PINE, n=(0, 1, 0))
            if sort == 'fish':
                k.box(-.018, .012, -.006, -.006, .023, .006, CREAM, 'd')
                k.tube([(.010, .012, 0), (.010, .038, 0)], .0009, PINE, 5)
                k.tube([(.010, .032, 0), (-.012, .028, 0)], .0007, PINE, 4)
            elif sort == 'coal':
                k.box(-.024, .012, -.007, -.012, .024, .007, CREAM, 'd')
                k.lathe([(.0036, .022), (.0036, .036), (0, .036)], 8, RED, (-.018, 0, 0), cap=False)
                k.box(-.008, .012, -.006, .018, .0165, .006, (G, rgb(20, 20, 22), SHINY), 'd')
            else:
                k.box(-.020, .012, -.008, .014, .021, .008, CREAM, 'd')
                k.box(-.014, .021, -.006, .008, .028, .006, CREAM, 'd')
                k.lathe([(.0036, .028), (.0036, .040), (0, .040)], 8, YELLOW, (-.004, 0, 0), cap=False)
        named(f'tt_ship{i}', make)


_fleet()


@thing
def tt_gameboard(k):
    k.box(-.27, 0, -.20, .27, .010, .20, ('oak', rgb(130, 86, 54), SHINY), 'd', bevel=.003)
    k.lying('tt_board', -.256, -.192, .256, .192, .0126)


def _cards():
    """What stands on the round table: until the longest day it speaks of eggs."""
    for n in ('tt_noegg', 'tt_free'):
        def make(k, n=n):
            w, h = (.150, .205) if n == 'tt_noegg' else (.170, .194)
            with k.at(0, 0, 0, tilt=-12):
                k.box(-w, 0, -.006, w, h, -.0025, CREAM)
                k.picture(n, -w+.002, .002, w-.002, h-.002, 0)
        named(n, make)


_cards()


@thing
def tt_ring(k):
    """Round a boat that is meant."""
    k.lathe([(.0340, .0006), (.0362, .0012), (.0384, .0006)], 24, ('stucco', rgb(255, 210, 70), LIT), ao=.30, cap=False)


@thing
def tt_lens(k):
    """A lamp with a glass in it, on two arms: for the hospital."""
    k.lathe([(.07, 0), (.07, .012), (.012, .018)], 16, INK, cap=False)
    k.tube([(0, .015, 0), (0, .24, -.06), (0, .36, .14)], .006, STEEL, 7)
    with k.at(0, .355, .19, tilt=24):
        k.lathe([(.075, -.012), (.082, -.008), (.082, .012), (.072, .016)], 20, INK, cap=False)
        k.lathe([(.072, .004), (0, .006)], 20, 'glass', cap=False)
        k.lathe([(.078, -.0125), (.062, -.0125)][::-1], 20, ('stucco', rgb(240, 250, 246), LIT), ao=.5, cap=False)


@thing
def tt_patients(k):
    """On the bench: an arm, a head without, a clock that wanted to be a boat."""
    k.box(-.30, 0, -.16, .30, .004, .16, ('cloth', rgb(214, 220, 214)), 'd')
    egg(k, -.18, .040, .02, .034, .036, .034, (G, rgb(240, 206, 170), SHINY), 12, 8)
    egg(k, -.18, .052, .014, .037, .032, .035, ('cloth', rgb(170, 120, 60)), 12, 8)
    for i in range(3):
        k.tube([(-.05+.05*i, .012, -.06), (-.03+.05*i, .010, .0), (-.045+.05*i, .010, .05)], [.011, .009, .007], (G, rgb(240, 206, 170), SHINY), 8)
    with k.at(.17, .004, .02):
        k.lathe([(.034, 0), (.034, .012), (.030, .014), (0, .014)], 16, BRASS, cap=False)
        for i, q in enumerate(((.05, .03), (.06, -.02), (.045, -.06))):
            k.lathe([(.010+.004*i, 0), (.010+.004*i, .003), (0, .003)], 10, BRASS, (q[0], 0, q[1]), cap=False)
    k.tube([(-.06, .008, .11), (.10, .008, .12)], .004, PINE, 6)
    k.box(.10, .004, .115, .15, .008, .125, STEEL)
    k.lathe([(.016, 0), (.018, .035), (.006, .040), (.003, .060), (0, .061)], 10, YELLOW, (.26, .004, -.10), cap=False)


assert BLACK


@thing
def tt_night(k):
    """The dolls' house when the shop is shut: the light nobody has turned off, on its four walls and on the floor before it. Stands where the house stands."""
    w = .33
    for x, y, c, on in ((-w, .01, (250, 206, 140), 1.), (.004, .01, (190, 200, 200), .35), (-w, .235, (240, 176, 160), .5), (.004, .235, (214, 214, 150), 1.)):
        at = (x+w/2, y+.17, -.13)
        pool(k, at, None, .030*on, rgb(*c), (x+.007, y, -.2838), (w-.015, 0, 0), (0, .213, 0), (6, 6))
        pool(k, at, None, .030*on, rgb(236, 190, 130), (x+.007, y+.0005, -.01), (w-.015, 0, 0), (0, 0, -.27), (6, 6))
    for x, y in ((-.165, .205), (.165, .430)):
        egg(k, x, y, -.139, .012, .012, .012, ('stucco', rgb(255, 222, 150), ALWAYS), 8, 5, ao=.8)
    lamp = (0, .30, .02)
    pool(k, lamp, (0, -.4, 1), .10, rgb(250, 206, 150), (-.41, 0, .13), (.82, 0, 0), (0, 0, -.12), (8, 3), .3)
    pool(k, lamp, (0, -.4, 1), .55, rgb(222, 160, 100), (-1.0, -.649, 2.3), (2.0, 0, 0), (0, 0, -2.15), (14, 14), .1)


@thing
def tt_beam(k):
    """The lighthouse, while it is on."""
    k.lathe([(.0235, .266), (.0235, .292)], 12, ('stucco', rgb(255, 236, 170), ALWAYS), ao=.95, cap=False)


for _n in ('tt_bear', 'tt_doll', 'tt_duck', 'tt_jack', 'tt_robot', 'tt_car', 'tt_marbles', 'tt_drum', 'tt_ball', 'tt_top0', 'tt_top1', 'tt_top2', 'tt_boat'):
    light(_n, .56 if _n == 'tt_bear' else .42 if _n in ('tt_duck', 'tt_car') else .50)


shut_card('tt', 'tt_closed', .28, .187)
