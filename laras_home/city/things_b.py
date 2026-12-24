"""Small things of Mere Records, Marlowe Books and Oxley the tobacconist, as in room_things.py: metres, the front to +z, standing on y = 0.
Corners are kept to the millimetre: what lies on something else has to lie a whole one higher."""
import math
from random import Random

import numpy as np

from kit import rgb
from room_kit import LIT, SHINY
from room_things import BLACK, BRASS, STEEL, WHITE, dyed, thing

TAU = math.tau
PLY = ('oak', rgb(222, 190, 142))
CREAM = ('stucco', rgb(232, 226, 210))
VINYL = ('gloss', rgb(15, 15, 17), SHINY)


def named(name, f, **k):
    f.__name__ = name
    thing(**k)(f) if k else thing(f)


def card(k, name, x0, y0, x1, y1, z, thick, edge=CREAM, flags=0):
    """A flat thing with a picture on its front: a sleeve, a case."""
    k.box(x0, y0, z-thick, x1, y1, z, edge, 'f')
    k.picture(name, x0, y0, x1, y1, z, flags=flags)


# ---------------------------------------------------------------------------------------------------- records
LPS = 31
EDGES = [rgb(236, 230, 214), rgb(30, 28, 30), rgb(200, 190, 170), rgb(120, 40, 36), rgb(60, 76, 110), rgb(210, 180, 90)]


def _bins():
    """What fills one place of a rack: a dozen sleeves leaning back, as the last customer left them, and a card between them."""
    for i in range(10):
        def lp(k, i=i):
            r = Random(300+i)
            z = -.010
            for j in range(12):
                with k.at(r.uniform(-.006, .006), r.uniform(0, .004), z, tilt=-(9+r.uniform(-1.5, 2.5)+(7 if j < 2+i % 3 else 0))):
                    card(k, f'lp{(i*7+j*11) % LPS}', -.157, 0, .157, .313, 0, .0035, ('stucco', EDGES[r.randrange(6)]))
                z -= r.uniform(.021, .034)
                if j == 4+i % 4:
                    with k.at(0, 0, z, tilt=-10):
                        k.box(-.157, 0, -.002, .157, .345, 0, ('gloss', rgb(238, 236, 228)))
                    z -= .012
        named(f'lpbin{i}', lp)

        def cd(k, i=i):
            r = Random(400+i)
            z = -.008
            for j in range(13):
                with k.at(r.uniform(-.002, .002), 0, z, tilt=-(8+r.uniform(-1, 2)+(8 if j < 2+i % 3 else 0))):
                    card(k, f'lp{(i*5+j*13+3) % LPS}', -.062, .002, .071, .124, 0, .010, ('gloss', rgb(206, 208, 210), SHINY), SHINY)
                    k.box(-.071, .0, -.010, -.062, .125, 0, ('gloss', rgb(22, 22, 24), SHINY), 'r')
                z -= r.uniform(.021, .027)
        named(f'cdbin{i}', cd)

        def row(k, i=i):
            """Eight discs side by side on a ledge, faces to the room."""
            r = Random(500+i)
            for j in range(8):
                if r.random() < .06:
                    continue
                with k.at(-.56+j*.16, 0, 0, turn=r.uniform(-3, 3), tilt=-11):
                    n = f'lp{(i*8+j*3+i) % LPS}'
                    for q in range(r.randrange(1, 4)):
                        card(k, n, -.071, 0, .071, .125, -.0105*q, .010, ('gloss', rgb(206, 208, 210), SHINY), SHINY)
        named(f'cdrow{i}', row)


_bins()


@thing
def lp_spines(k):
    """Sixty centimetres of records, their backs to us."""
    r = Random(8)
    k.box(-.30, 0, -.31, .30, .313, -.002, ('stucco', rgb(120, 112, 104)), 'f')
    x = -.30
    while x < .29:                                            # in handfuls, some pulled out a little
        w = min(r.uniform(.03, .09), .30-x)
        z = r.uniform(0, .010) if r.random() < .7 else .02
        u = r.random()*.6
        q = np.array([(x, 0, z), (x+w, 0, z), (x+w, .311, z), (x, .311, z)])
        k._put(q, np.tile((0, 0, 1.), (4, 1)), ('@spines', None, 0), 1., np.array([(u, 1), (u+w/.6*.62, 1), (u+w/.6*.62, 0), (u, 0)]), [(0, 1, 2), (0, 2, 3)])
        k.box(x, 0, -.01, x+w, .311, z, ('stucco', rgb(170, 160, 146)), 'fbd')
        x += w+.0015


@thing
def crate_lp(k):
    """A milk crate, which belongs to Fernley Dairy, full of singles nobody has looked through."""
    m = dyed('gloss')
    for s in (-1, 1):
        k.boxes([(-.19, y, s*.17-.006, .19, y+.035, s*.17+.006) for y in (0, .075, .15, .225)], m)
        k.boxes([(s*.19-.006, y, -.17, s*.19+.006, y+.035, .17) for y in (0, .075, .15, .225)], m)
        for t in (-1, 1):
            k.box(s*.19-.012, 0, t*.17-.012, s*.19+.012, .27, t*.17+.012, m)
    k.box(-.185, .008, -.165, .185, .02, .165, m)
    r = Random(2)
    z = .145
    while z > -.15:
        with k.at(r.uniform(-.01, .01), .02, z, tilt=-r.uniform(3, 10)):
            card(k, f'lp{r.randrange(LPS)}', -.157, 0, .157, .313, 0, .0035, ('stucco', EDGES[r.randrange(6)]))
        z -= r.uniform(.016, .03)


@thing
def disc12(k):
    """A record, flat, its middle at the origin: it has a light band so that one sees it turn."""
    k.lathe([(.0, -.0006), (.1505, -.0006), (.1505, .0006), (.1495, .0013), (.147, .0012), (.052, .0012), (.050, .0009), (0, .0009)], 40, VINYL, cap=False, sharp=80)
    for a in (22, 202):                                       # the shine of grooves goes round with it
        with k.at(0, .0014, 0, turn=a):
            q = [[(r0*math.cos(t), 0, -r0*math.sin(t)), (r1*math.cos(t), 0, -r1*math.sin(t)), (r1*math.cos(t+.11), 0, -r1*math.sin(t+.11)), (r0*math.cos(t+.11), 0, -r0*math.sin(t+.11))]
                 for r0, r1 in ((.056, .095), (.099, .145)) for t in (0, .11, .22)]
            k.quads(q, ('gloss', rgb(74, 74, 82), SHINY))
    q = np.array([(.0365*math.cos(t), .0017, -.0365*math.sin(t)) for t in np.linspace(0, TAU, 25)[:-1]])
    k.poly(q, ('@label_mere', None), uv=np.stack([.5+q[:, 0]/.0735, .5+q[:, 2]/.0735], 1))
    k.lathe([(.0036, .0017), (.0034, .010), (0, .012)], 8, STEEL, cap=False)


def _sevens():
    for i, (c, l) in enumerate(((rgb(180, 30, 34), 0), (rgb(30, 90, 150), 0), (rgb(236, 190, 40), 0), (rgb(230, 230, 224), 0))):
        def f(k, c=c):
            """A single on a thread; the origin is the knot at the top."""
            k.tube([(0, 0, 0), (0, .5, 0)], .0006, ('gloss', rgb(150, 150, 150)), 3, cap=False)
            with k.at(0, -.0875, 0, tilt=90):
                k.lathe([(.019, -.001), (.0875, -.001), (.0875, .001), (.019, .001)], 28, VINYL, cap=False, sharp=20)
                for y in (-.002, .002):
                    with k.at(0, y, 0, roll=0 if y > 0 else 180):
                        k.lathe([(.043, 0), (.019, 0)], 20, ('gloss', c), cap=False)
        named(f'single{i}', f)


_sevens()


@thing
def deck(k):
    """A belt-driven turntable without its lid: plinth, platter, mat; the arm is a thing of its own. The spindle at x -.05, y .083."""
    k.box(-.225, .015, -.18, .225, .062, .18, ('gloss', rgb(34, 33, 36)), bevel=.006)
    k.box(-.223, .0625, -.178, .223, .064, .178, ('chrome', rgb(150, 150, 154)), 'd')
    for x in (-.19, .19):
        for z in (-.14, .14):
            k.lathe([(.022, 0), (.024, .015)], 10, BLACK, (x, 0, z))
    k.lathe([(.156, .066), (.158, .068), (.158, .078), (.154, .081), (.0, .081)], 40, ('chrome', rgb(176, 176, 180)), (-.05, 0, 0), cap=False)
    k.lathe([(.148, .0812), (.148, .0835), (0, .0835)], 32, ('rubber', rgb(255, 255, 255)), (-.05, 0, 0), cap=False)
    k.lathe([(.004, .083), (.0035, .093), (0, .095)], 8, STEEL, (-.05, 0, 0), cap=False)
    k.lathe([(.030, .064), (.028, .074), (.018, .078), (.012, .105), (.010, .112), (0, .113)], 14, STEEL, (.165, 0, -.115), cap=False)
    k.box(.140, .064, .118, .190, .070, .150, ('gloss', rgb(20, 20, 22)))
    k.box(.150, .070, .124, .166, .073, .144, STEEL)
    k.lathe([(.008, .064), (.008, .069), (0, .070)], 10, ('gloss', rgb(250, 60, 30), LIT), (.115, 0, .150), ao=.25, cap=False)


@thing
def arm_b(k):
    """The arm: it turns round the origin (its post) and lies along +z when at rest."""
    k.tube([(0, .0, -.045), (0, .0, .10), (.004, -.002, .17), (.016, -.004, .215)], .0042, STEEL, 8)
    k.box(-.014, -.013, -.075, .014, .013, -.042, ('gloss', rgb(40, 40, 42), SHINY), bevel=.006)
    with k.at(.020, -.006, .226, turn=18):
        k.box(-.009, -.006, -.018, .009, .004, .018, BLACK)
        k.box(.009, .001, .0, .020, .003, .004, STEEL)


@thing
def phones_b(k):
    """Headphones hung on a hook by their band; the origin is the hook."""
    m = ('gloss', rgb(26, 26, 28), SHINY)
    k.tube([(-.078, -.155, 0), (-.088, -.10, 0), (-.072, -.035, 0), (-.035, -.008, 0), (0, -.001, 0), (.035, -.008, 0), (.072, -.035, 0), (.088, -.10, 0), (.078, -.155, 0)],
           [.004, .0045, .007, .009, .010, .009, .007, .0045, .004], m, 8)
    for s in (-1, 1):
        with k.at(s*.070, -.165, 0, roll=s*90):
            k.lathe([(0, -.021), (.030, -.021), (.038, -.012), (.039, .0), (.034, .004)], 18, m, cap=False)
            k.lathe([(.040, .002), (.043, .010), (.040, .020), (.028, .021), (.024, .012), (0, .012)], 18, ('cloth', rgb(34, 32, 32)), cap=False)
    k.tube([(-.082, -.20, 0), (-.086, -.30, .012), (-.05, -.42, .02), (.03, -.44, .0), (.09, -.36, -.03)], .0022, BLACK, 5)


def _post():
    for i in range(5):
        def f(k, i=i):
            """What stands in the clip of the listening post; the game changes it."""
            card(k, f'lp{i}', -.1575, 0, .1575, .315, .004, .004, ('stucco', EDGES[0]), SHINY)
        named(f'post_lp{i}', f)


_post()


@thing
def led_b(k):
    """The lamp of the record that is on."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.0085, 0), (.008, .003), (0, .005)], 12, ('gloss', rgb(255, 50, 30), LIT), ao=.5, cap=False)
        k.lathe([(.0095, 0), (.0095, .001), (.0085, .0012)], 12, BLACK, cap=False)


@thing
def hook_b(k):
    k.box(-.018, -.03, 0, .018, .03, .006, STEEL)
    k.tube([(0, 0, .004), (0, -.004, .05), (0, .016, .062)], .005, STEEL, 7)


@thing
def spot_b(k):
    """A spotlight on a track in the ceiling, its throat along +z; the origin is the joint under the track."""
    m = ('gloss', rgb(24, 24, 26))
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.0, -.075), (.026, -.072), (.034, -.045), (.036, .0), (.046, .055), (.046, .075)], 16, m, cap=False)
        k.lathe([(.046, .075), (.042, .074), (.030, .045), (.0, .040)], 16, ('chrome', rgb(230, 220, 200)), cap=False)
        k.lathe([(.024, .050), (.018, .058), (0, .060)], 12, ('stucco', rgb(255, 232, 190), LIT), ao=.95, cap=False)


@thing
def speaker_b(k):
    k.box(-.13, -.22, -.11, .13, .22, .11, ('oak', rgb(36, 32, 32)), bevel=.004)
    k.box(-.125, -.215, .11, .125, .215, .114, ('gloss', rgb(18, 18, 20)), 'b')
    with k.at(0, -.07, .114, tilt=90):
        k.lathe([(.10, 0), (.10, .008), (.088, .008), (.05, -.02), (.028, -.012), (0, -.002)], 24, ('gloss', rgb(44, 42, 44)), cap=False)
    with k.at(0, .13, .114, tilt=90):
        k.lathe([(.045, 0), (.045, .006), (.020, .0), (0, .010)], 18, ('gloss', rgb(70, 70, 74)), cap=False)


@thing
def mixer_b(k):
    k.box(-.13, .008, -.16, .13, .085, .16, ('gloss', rgb(36, 36, 40)), bevel=.005)
    for i in range(3):
        for j in range(4):
            k.lathe([(.009, .085), (.008, .102), (0, .103)], 8, ('gloss', rgb(20, 20, 22)) if (i+j) % 3 else ('gloss', rgb(230, 200, 60)), (-.08+i*.055, 0, -.12+j*.042), cap=False)
    for i in range(3):
        k.box(-.082+i*.055, .085, .055, -.078+i*.055, .086, .14, BLACK)
        k.box(-.092+i*.055, .085, .08+i*.02, -.068+i*.055, .097, .094+i*.02, WHITE)
    for i in range(8):
        k.box(.088, .0852, -.12+i*.020, .104, .087, -.106+i*.020, ('gloss', rgb(60, 230, 90) if i > 2 else rgb(240, 180, 40) if i else rgb(240, 40, 30), LIT), ao=.10)


@thing
def tee_b(k):
    """A T-shirt pinned to a wall."""
    m = ('cloth', rgb(30, 28, 30))
    k.plate([(-.24, .0), (.24, .0), (.23, .48), (.37, .38), (.45, .50), (.24, .68), (.10, .72), (.0, .69), (-.10, .72), (-.24, .68), (-.45, .50), (-.37, .38), (-.23, .48)], [], 0, .008, m, edge=True)
    k.picture('tee', -.14, .24, .14, .52, .0092)


@thing
def badges_b(k):
    """A card of badges by the till."""
    with k.at(0, 0, 0, tilt=-16):
        k.box(-.11, 0, -.004, .11, .20, 0, ('stucco', rgb(238, 232, 214)))
        r = Random(4)
        for i in range(4):
            for j in range(4):
                if r.random() < .8:
                    c = r.choice((rgb(236, 60, 40), rgb(30, 28, 30), rgb(246, 196, 30), rgb(40, 110, 180), rgb(250, 90, 160), rgb(240, 240, 236), rgb(40, 190, 120)))
                    with k.at(-.078+i*.052, .03+j*.046, 0, tilt=90):
                        k.lathe([(.0185, 0), (.0185, .002), (.012, .005), (0, .006)], 14, ('gloss', c, SHINY), cap=False)
    k.box(-.04, 0, -.05, .04, .008, .0, ('stucco', rgb(238, 232, 214)))


@thing
def boxes_b(k):
    """Cartons nobody has unpacked."""
    m = ('stucco', rgb(176, 132, 84))
    for x, z, w, h, d, y, t in ((0, 0, .36, .34, .34, 0, 4), (.02, .01, .36, .34, .34, .34, -7), (-.03, 0, .34, .22, .30, .68, 12)):
        with k.at(x, y, z, turn=t):
            k.box(-w/2, 0, -d/2, w/2, h, d/2, m, 'd', bevel=.004)
            k.box(-.025, h*.55, -d/2-.0006, .025, h+.0008, d/2+.0006, ('stucco', rgb(206, 178, 126)), 'd')


@thing
def zines_b(k):
    """A fan of fanzines, badly stapled."""
    r = Random(9)
    for i, c in enumerate((rgb(230, 226, 214), rgb(250, 230, 90), rgb(236, 150, 180), rgb(150, 210, 150))):
        with k.at(i*.028-.04, .004*i, .01*i, turn=r.uniform(-9, 9)):
            k.box(-.075, 0, -.105, .075, .004, .105, ('stucco', c), 'd')
            k.lying(f'lp{(5, 6, 22, 26)[i]}', -.06, -.085, .06, .035, .0044)


@thing
def bucket_b(k):
    """A fire bucket: posters rolled in rubber bands."""
    k.lathe([(.12, 0), (.15, .32), (.156, .33), (.148, .33), (.12, .01), (0, .01)], 18, dyed('gloss'), cap=False)
    r = Random(3)
    for i in range(9):
        a, d = r.random()*TAU, .09*math.sqrt(r.random())
        x, z = d*math.cos(a), d*math.sin(a)
        l = r.uniform(.55, .82)
        k.tube([(x*.7, .02, z*.7), (x*1.7, l, z*1.7)], .019, ('stucco', r.choice((rgb(240, 238, 230), rgb(226, 220, 206), rgb(210, 214, 220)))), 9)


@thing
def cinema_seat(k):
    """Two seats out of the Sovereign when it was done up."""
    red, iron = ('cloth', rgb(150, 30, 42)), ('gloss', rgb(30, 28, 30))
    for s in (-.29, .29):
        k.box(s-.24, .36, -.12, s+.24, .45, .30, red, bevel=.03)
        with k.at(s, .42, -.17, tilt=-12):
            k.box(-.24, 0, -.05, .24, .50, .03, red, bevel=.03)
            k.box(-.235, -.10, -.065, .235, .47, -.05, ('oak', rgb(96, 58, 36)), 'f')
    for x in (-.56, 0, .56):
        k.box(x-.025, 0, -.16, x+.025, .58, .06, iron, bevel=.008)
        k.box(x-.03, .58, -.18, x+.03, .615, .20, ('oak', rgb(120, 74, 44), SHINY), bevel=.01)
        k.box(x-.03, 0, -.20, x+.03, .02, .12, iron)


@thing
def fan_b(k):
    """A fan on a wall, turned off in 1994."""
    k.box(-.05, -.06, 0, .05, .06, .03, WHITE)
    k.tube([(0, 0, .02), (0, .02, .12)], .012, WHITE, 8)
    with k.at(0, .03, .16, tilt=90-14):
        for r in (.05, .10, .15, .17):
            k.tube([(r*math.cos(TAU*i/24), .05-.4*(r-.05)**2*4, r*math.sin(TAU*i/24)) for i in range(25)], .0018, STEEL, 4, closed=True)
        for i in range(16):
            a = TAU*i/16
            k.tube([(.03*math.cos(a), .052, .03*math.sin(a)), (.17*math.cos(a), .012, .17*math.sin(a))], .0012, STEEL, 4, cap=False)
        k.lathe([(.05, -.10), (.055, -.03), (.03, .0)], 14, WHITE)
        for i in range(3):
            with k.at(0, .015, 0, turn=i*120):
                k.quads([[(.02, .008, -.03), (.14, .018, -.05), (.14, -.012, .05), (.02, -.006, .03)]], ('gloss', rgb(150, 170, 180)), two=True)


assert np and BRASS and PLY
