"""Things of Oxley the tobacconist: magazines by the shelf, jars, a scale, a freezer. Metres, the front to +z, corners to the millimetre."""
import math
from random import Random

import numpy as np

from kit import rgb
from room_kit import LIT, SHINY
from room_things import BLACK, BRASS, STEEL, WHITE, dyed, thing
from things_b import CREAM, card, named

TAU = math.tau
MAHOG = ('oak', rgb(140, 74, 46), SHINY)


def _shelves():
    for i in range(8):
        def mags(k, i=i):
            """1.18 m of a magazine shelf: covers that overlap, two or three copies behind each."""
            r = Random(900+i)
            x = -.59
            j = i*4
            while x < .59-.12:
                w = .206
                n = f'oxmag{(j*7+i) % 30}'
                j += 1
                step = r.choice((.118, .15, .206, .206))
                with k.at(x+w/2, 0, -.012*(j % 2)-.004, turn=r.uniform(-1.5, 1.5), tilt=-13+r.uniform(-1, 1), roll=r.uniform(-1, 1)):
                    if x+w < .60:
                        for q in range(r.randrange(1, 3)):
                            card(k, n, -w/2+.006*q, 0, w/2+.006*q, .272, -.006*q, .005, ('stucco', rgb(236, 232, 224)), SHINY)
                x += step
        named(f'mags_b{i}', mags)
    for i in range(3):
        def greet(k, i=i):
            """1.18 m of cards for all occasions, envelopes behind them."""
            r = Random(950+i)
            for j in range(8):
                x = -.515+j*.147
                with k.at(x, 0, 0, tilt=-12):
                    if r.random() < .93:
                        k.box(-.058, .004, -.014, .058, .150, -.008, ('stucco', r.choice((rgb(250, 246, 236), rgb(250, 220, 226), rgb(222, 234, 246)))), 'b')
                        card(k, f'greet{(j*3+i) % 8}', -.060, 0, .060, .165, 0, .002, CREAM)
        named(f'greets_b{i}', greet)
    for i in range(8):
        def jar(k, i=i):
            """A jar of sweets: a glass shoulder, a lid of black bakelite, a tag."""
            k.lathe([(0, .002), (.050, 0), (.054, .008), (.054, .150), (.046, .178), (.036, .186)], 14, 'glass', cap=False)
            top = (.146, .11, .13, .07, .15, .12, .09, .14)[i]
            a = np.linspace(0, TAU, 15)
            g = np.array([[(.051*math.cos(t), y, -.051*math.sin(t)) for y in (.005, top)] for t in a])
            uv = np.array([[(q/14*1., 1-y/.156) for y in (.0, top)] for q in range(15)])
            k.sheet(g, (f'@sweet{i}', None), uv=uv, around=True)
            q = np.array([(.051*math.cos(t), top, -.051*math.sin(t)) for t in a[:-1]])
            k.poly(q, (f'@sweet{i}', None), uv=np.stack([.5+q[:, 0]*6, .5+q[:, 2]*8], 1))
            k.lathe([(.038, .184), (.041, .186), (.041, .206), (.036, .211), (0, .212)], 14, BLACK, cap=False)
            with k.at(0, .058, .056):
                k.picture(f'sweet_tag{i}', -.034, 0, .034, .0215, 0)
        named(f'jar_b{i}', jar)
    for i in range(4):
        def pile(k, i=i):
            """This morning's, less what has gone."""
            n = (.13, .09, .11, .06)[i]
            k.box(-.19, 0, -.145, .19, n, .145, ('stucco', rgb(206, 200, 186)), 'd', bevel=.006)
            for q in range(5):
                k.box(-.191, n*(q+.5)/5, -.146, .191, n*(q+.5)/5+.001, .146, ('stucco', rgb(150, 144, 132)), 'ud')
            with k.at(0, n+.001, 0, turn=0):                  # the first fold upwards: half a front page
                k.lying(f'rag{i}', -.188, -.143, .188, .143, 0)
        named(f'rags_b{i}', pile)


_shelves()


@thing
def scale_b(k):
    """A sweet shop's scale: two pans, a pointer that tells the truth on weekdays."""
    red = ('gloss', rgb(150, 26, 30), SHINY)
    k.box(-.15, 0, -.08, .15, .05, .08, red, bevel=.012)
    k.plate([(-.09, .05), (.09, .05), (.06, .24), (0, .27), (-.06, .24)], [], -.035, .035, red, back=True, edge=True)
    with k.at(0, .165, .036, tilt=90):
        k.lathe([(.048, 0), (.050, .003), (.044, .004)], 18, BRASS, cap=False)
        k.lathe([(.044, .002), (0, .002)], 18, ('gloss', rgb(244, 240, 226)), cap=False)
    k.box(-.002, .165, .040, .002, .205, .042, BLACK)
    for s in (-1, 1):
        k.tube([(s*.11, .05, 0), (s*.11, .10, 0)], .008, STEEL, 6)
        k.lathe([(0, .10), (.05, .101), (.082, .118), (.084, .122), (.08, .121), (.05, .105), (0, .104)], 18, BRASS, (s*.115, 0, 0), cap=False)


@thing
def freezer_b(k):
    """A chest for ices, 1.15 m, its lid of glass scratched by ten thousand small elbows."""
    w = ('gloss', rgb(236, 240, 240), SHINY)
    k.box(-.575, .05, -.31, .575, .80, .31, w, 'du', bevel=.015)
    k.box(-.54, 0, -.28, .54, .06, .28, BLACK, 'd')
    k.picture('ices', -.40, .16, .40, .64, .3105)
    k.box(-.575, .80, -.31, .575, .84, -.27, ('gloss', rgb(20, 110, 180)))
    k.box(-.575, .80, .27, .575, .84, .31, ('gloss', rgb(20, 110, 180)))
    for x in (-.575, .545):
        k.box(x, .80, -.27, x+.03, .84, .27, ('gloss', rgb(20, 110, 180)))
    k.box(-.545, .50, -.27, .545, .56, .27, ('gloss', rgb(214, 230, 238)), 'd')
    for x, z, turn, half in ((0, -.27, 0, .545), (0, .27, 180, .545), (-.545, 0, 90, .27), (.545, 0, -90, .27)):        # its walls from within
        with k.at(x, 0, z, turn=turn):
            k.rect(-half, .56, half, .80, 0, ('gloss', rgb(222, 234, 240)))
    r = Random(4)
    cs = (rgb(240, 120, 160), rgb(220, 50, 40), rgb(100, 56, 34), rgb(250, 140, 30), rgb(240, 220, 180), rgb(60, 150, 210), rgb(120, 200, 90))
    for i in range(6):                                        # its boxes, open
        x = -.45+i*.18
        for z in (-.13, .13):
            c = r.choice(cs)
            k.box(x-.082, .56, z-.12, x+.082, .66, z+.12, ('gloss', c), 'd')
            for q in range(4):
                with k.at(x, .661, z-.08+q*.05, turn=r.uniform(-16, 16)):
                    k.box(-.06, 0, -.020, .06, .018, .020, ('gloss', r.choice(cs)), 'd', bevel=.006)
    with k.at(0, .828, 0, tilt=0):
        k.floor(-.545, -.27, .06, .27, 0, 'glass')
        k.floor(0, -.27, .545, .27, -.008, 'glass')
    k.box(-.03, .826, -.27, .0, .842, .27, STEEL)
    k.box(.03, .818, -.27, .06, .834, .27, STEEL)


@thing
def bell_b(k):
    """The bell over the door on its steel spring; the origin is the screw in the frame, the wall behind it."""
    k.box(-.012, -.012, 0, .012, .012, .004, BRASS)
    k.tube([(0, 0, .004), (.0, .05, .05), (0, .055, .12), (0, .01, .155), (0, -.01, .150)], .0035, STEEL, 5)
    k.lathe([(.040, -.070), (.036, -.062), (.026, -.030), (.016, -.012), (0, -.008)], 14, BRASS, (0, 0, .150), cap=False)
    k.lathe([(.037, -.069), (.022, -.030), (0, -.016)][::-1], 14, BRASS, (0, 0, .150), cap=False)
    k.lathe([(0, -.078), (.008, -.072), (0, -.064)], 8, BLACK, (0, 0, .150), cap=False)


@thing
def pipe_sign(k):
    """A pipe a metre long, carved in 1868 and painted by whoever had paint. The origin is the eye it hangs from."""
    briar = ('oak', rgb(150, 72, 40), SHINY)
    k.tube([(0, 0, 0), (0, -.16, 0)], .006, BLACK, 5)
    k.lathe([(0, -.60), (.10, -.585), (.155, -.50), (.165, -.38), (.15, -.24), (.14, -.215), (.115, -.215), (.11, -.26), (0, -.28)], 20, briar, (-.26, 0, 0), cap=False)
    k.lathe([(.145, -.232), (.152, -.226), (.152, -.206), (.142, -.200), (.115, -.206)], 20, BRASS, (-.26, 0, 0), cap=False)
    k.lathe([(.110, -.245), (0, -.235)], 16, ('coals', rgb(255, 255, 255)), (-.26, 0, 0), cap=False)
    k.tube([(-.20, -.50, 0), (-.02, -.40, 0), (.16, -.26, 0), (.34, -.19, 0)], [.075, .058, .044, .040], briar, 12)
    k.tube([(.33, -.193, 0), (.38, -.178, 0)], .046, BRASS, 12)
    k.tube([(.37, -.18, 0), (.52, -.155, 0), (.64, -.165, 0), (.68, -.175, 0)], [.036, .030, .024, .030], BLACK, 10)
    k.tube([(.24, -.15, 0), (.24, 0, 0)], .005, BLACK, 4)


@thing
def stand_b(k):
    """Slips for the draw, a tray, pens on chains; hangs on a wall."""
    k.box(-.24, 0, 0, .24, .012, .24, ('gloss', rgb(40, 30, 110)), bevel=.004)
    k.box(-.24, 0, 0, .24, .36, .014, ('gloss', rgb(40, 30, 110)), bevel=.004)
    for x in (-.15, 0, .15):
        k.box(x-.055, .10, .014, x+.055, .125, .075, ('gloss', rgb(250, 220, 60)))
        k.box(x-.055, .10, .070, x+.055, .17, .076, ('gloss', rgb(250, 220, 60)))
        k.box(x-.048, .125, .020, x+.048, .275, .062, ('stucco', rgb(250, 236, 240)), 'd')
        k.rect(x-.036, .19, x+.036, .262, .063, ('stucco', rgb(226, 80, 110)))
        k.tube([(x+.06, .012, .20), (x+.075, .016, .13), (x+.066, .09, .03)], .0015, STEEL, 4)
        k.tube([(x+.05, .017, .21), (x-.05, .017, .19)], .004, ('gloss', rgb(20, 60, 160)), 6)


@thing
def radio_b(k):
    m = ('gloss', rgb(150, 36, 34), SHINY)
    k.box(-.13, 0, -.04, .13, .15, .04, m, bevel=.012)
    k.box(-.115, .02, .040, .035, .135, .0415, ('gloss', rgb(30, 28, 28)), 'b')
    for i in range(6):
        k.box(-.11, .03+i*.017, .0415, .03, .036+i*.017, .0435, STEEL, 'b')
    k.box(.05, .09, .040, .118, .13, .042, ('stucco', rgb(255, 226, 150), LIT), 'b', ao=.12)
    with k.at(.084, .048, .040, tilt=90):
        k.lathe([(.022, 0), (.020, .014), (0, .015)], 14, BRASS, cap=False)
    k.tube([(.11, .15, -.02), (.02, .46, -.05)], .002, STEEL, 4)


@thing
def tins_b(k):
    """Tobacco tins, too handsome to throw away."""
    r = Random(6)
    x = -.28
    for i in range(6):
        w, h = r.uniform(.07, .11), r.uniform(.06, .17)
        c = r.choice((rgb(120, 26, 30), rgb(30, 60, 50), rgb(210, 160, 60), rgb(24, 40, 90), rgb(190, 90, 40)))
        with k.at(x+w/2, 0, 0, turn=r.uniform(-10, 10)):
            if i % 3 == 1:
                k.lathe([(w*.48, 0), (w*.5, .004), (w*.5, h*.86), (w*.52, h*.87), (w*.52, h), (0, h+.001)], 16, ('gloss', c, SHINY), cap=False)
                k.lathe([(w*.503, h*.25), (w*.503, h*.62)], 16, ('gloss', rgb(236, 214, 150)), cap=False)
            else:
                k.box(-w/2, 0, -.045, w/2, h, .045, ('gloss', c, SHINY), bevel=.006)
                k.box(-w/2+.010, h*.2, .045, w/2-.010, h*.8, .046, ('gloss', rgb(236, 214, 150)), 'b')
                k.box(-w/2+.018, h*.42, .046, w/2-.018, h*.60, .047, ('gloss', c), 'b')
        x += w+.012


@thing
def toys_b(k):
    """Nets with buckets, plastic soldiers, a kite nobody has flown: they hang from a hook at the top."""
    r = Random(8)
    for i in range(5):
        x = -.24+i*.12
        k.tube([(x, 0, .01), (x, -.10, .02)], .002, STEEL, 4)
        c = r.choice((rgb(240, 80, 60), rgb(60, 160, 220), rgb(250, 210, 50), rgb(90, 190, 90), rgb(240, 120, 180)))
        if i % 2:
            k.lathe([(.040, -.30), (.055, -.20), (.057, -.195), (.050, -.20), (.036, -.29), (0, -.29)], 14, ('gloss', c), (x, 0, .04), cap=False)
            k.tube([(x-.055, -.198, .04), (x-.03, -.14, .04), (x, -.12, .04), (x+.03, -.14, .04), (x+.055, -.198, .04)], .003, WHITE, 5)
        else:
            k.box(x-.05, -.34, .01, x+.05, -.10, .03, ('gloss', rgb(244, 240, 230)), bevel=.003)
            k.box(x-.042, -.32, .030, x+.042, -.17, .040, ('gloss', c), 'b', bevel=.006)
            k.box(x-.042, -.155, .030, x+.042, -.115, .032, ('gloss', rgb(220, 40, 40)), 'b')


assert MAHOG and dyed
