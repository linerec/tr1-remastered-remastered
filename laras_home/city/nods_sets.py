"""Set pieces of nods.py: a few things that belong together. Metres (kit.py), round the middle of their place, the front to z."""
import math
from random import Random

import numpy as np

from kit import Hole, disc, rect, rgb
from oddments import (BLACK, C, DARK, DEAL, G, LEATHER, OAK, W, WHITE, ball, balloon, basket, blot, bottle, bucket, candle, case, cat, chair, coat, cup, flat, glove, hat, ink, ladder,
                      loft, lying, paper, piano, plate, potted, shoe, shoes, table, television, tin, tuft, tumbler, umbrella, window)

STONE, SAND, TIMBER, IRON = ('limestone', rgb(255, 255, 255)), ('sandstone', rgb(255, 255, 255)), ('boards', rgb(196, 186, 170)), (G, rgb(34, 36, 38))
MILK = ink(246, 244, 236)
TAU = 2*math.pi


def seat(k):
    """props.py's park bench again, in metres: what lies on it goes with it."""
    for x in (-.69, .69):
        k.boxes([(x-.05, 0, -.25, x+.05, .41, -.16), (x-.05, 0, .18, x+.05, .41, .28), (x-.05, .37, -.28, x+.05, .44, .3), (x-.05, .41, -.3, x+.05, .97, -.23)], 'metal')
        if k.fine:
            k.tube([(x, .44, .28), (x, .67, .25), (x, .69, -.25)], .028, 'metal', 6)
    for i in range(5):
        k.box(-.88, .44, -.22+.1*i, .88, .48, -.14+.1*i, 'planks', bevel=.01)
    for i in range(3):
        k.box(-.88, .58+.134*i, -.23, .88, .68+.134*i, -.19, 'planks', bevel=.01)


def grate(k, w=.45, d=.36):
    """A drain in the gutter."""
    k.box(-w/2, -.02, -d/2, w/2, .012, d/2, IRON, 'd')
    k.boxes([(-w/2+.04, .012, -d/2+.05+i*(d-.1)/6, w/2-.04, .0135, -d/2+.078+i*(d-.1)/6) for i in range(6)], ink(6, 6, 6), 'dlrfb')


def chain(k, p, w=.022):
    """Links along the points p."""
    p = np.asarray(p, float)
    for i in range(len(p)-1):
        d = p[i+1]-p[i]
        k.bars([p[i]-d*.15], [p[i]+d*1.15], w if i % 2 else w*.45, 'steel', w*.45 if i % 2 else w)


def drain_balloon(k):
    """Origin at the gutter, z towards the road."""
    grate(k)
    with k.at(.06, .01, .02):
        balloon(k, (G, rgb(196, 24, 22)), .155, .95, .09)
    with k.at(-.42, .012, .06, 62):                          # folded from a sheet of newspaper
        m = ink(232, 230, 220)
        for s in (1, -1):
            p = [(0, 0, -.12), (s*.055, .004, 0), (0, 0, .12), (s*.02, .075, .17), (s*.075, .06, 0), (s*.02, .075, -.17)]
            k.poly(p[::-s], m)
            k.poly(p[::s], m)
            k.poly([(0, .0, -.07), (0, .0, .07), (0, .135, 0)][::s], m)
        k.boxes([(.045, .02+.012*i, -.05, .0665+.004*i, .0225+.012*i, .05) for i in range(4 if k.fine else 0)], ink(120, 118, 112))


def bench_box(k):
    seat(k)
    k.box(.22, .48, -.12, .5, .51, .1, ink(238, 232, 220), bevel=.004)      # an open box, two gone
    r = Random(3)
    for i in range(4):
        for j in range(3):
            at = (.255+.07*i, .511, -.08+.07*j)
            if (i, j) in ((3, 2), (2, 0)):
                k.lathe([(.024, 0), (.03, .012), (.022, .012), (.02, .003), (0, .0035)], 8, ink(214, 206, 190), at, cap=False)
            else:
                k.lathe([(.024, 0), (.026, .014), (.012, .024), (0, .025)], 8 if k.fine else 5, ink(*((74, 42, 26), (52, 28, 18), (206, 176, 136))[r.randrange(3)]), at)
    with k.at(.36, .49, -.17, 0, -68):
        k.box(-.14, 0, -.008, .14, .22, .008, ink(196, 44, 52))
    with k.at(-.72, 0, .42, 12):
        case(k, .46, .32, .14, ink(116, 92, 62), ink(70, 50, 34))


def rear_landing(k):
    """An iron landing on a back wall (z = 0, the wall behind it), 3 m up, with stairs down one side; y = 0 is the yard."""
    y = 2.95
    k.box(-1.9, y-.06, .0, 1.9, y, 1.35, IRON)
    k.boxes([(x-.01, y, .02, x+.01, y+.012, 1.33) for x in np.arange(-1.8, 1.9, .3 if k.fine else 9)], ink(70, 74, 76), 'dlrfb')
    k.rail([(-1.88, y, .05), (-1.88, y, 1.32), (1.88, y, 1.32), (1.88, y, 1.25)], .95, IRON, .9, 3, .014, .02)
    for x in (-1.8, 1.8):
        k.box(x-.05, -.4, 1.2, x+.05, y-.06, 1.3, IRON, 'ud')
        k.bars([(x, y-.9, .02)], [(x, y-.06, 1.1)], .05, IRON)
    n = 15
    for i in range(n):                                      # down to the yard
        k.box(1.95+.21*i, y-(i+1)*y/n, .3, 2.2+.21*i, y-(i+1)*y/n+.03, 1.2, IRON)
    for z in (.28, 1.22):
        k.bars([(1.92, y, z)], [(1.95+.21*n, 0, z)], .05, IRON, .2)
        k.bars([(1.92, y+.9, z)], [(1.95+.21*n, .9, z)], .03, IRON)
    with k.at(-.35, y+.12, 0):                              # a tall window onto it, its blind half up
        window(k, 1.5, 2.05, .02, bars=(3, 1), frame=(G, rgb(222, 216, 200)))
        k.box(-.74, 1.63, .05, .74, 2.04, .065, ink(206, 196, 164))
    with k.at(-.45, y, .72, 6):                             # the wheel chair
        t = np.linspace(0, TAU, 21 if k.fine else 9)
        for s in (-1, 1):
            with k.at(s*.29, .3, -.02, 0, 0, 90):
                k.tube([(.3*math.cos(a), 0, .3*math.sin(a)) for a in t], .014, ink(30, 30, 30), 5, closed=True)
                k.bars([(0, 0, 0)]*len(t[:-1:2]), [(.29*math.cos(a), 0, .29*math.sin(a)) for a in t[:-1:2]], .004, 'chrome')
            with k.at(s*.25, .08, .4, 0, 0, 90):
                k.lathe([(.08, -.015), (.08, .015), (0, .016)], 10, ink(30, 30, 30))
            k.tube([(s*.25, .1, .38), (s*.25, .48, .3), (s*.25, .48, -.2), (s*.25, .95, -.28), (s*.25, .95, -.4)], .012, 'chrome', 6)
            k.box(s*.25-.03, .66, -.2, s*.25+.03, .7, .2, ink(40, 34, 30))
            k.bars([(s*.25, .48, .18)], [(s*.25, .67, .18)], .02, 'chrome')
            k.box(s*.13-.07, .12, .36, s*.13+.07, .135, .5, 'chrome')
        k.box(-.24, .46, -.2, .24, .51, .24, ink(48, 40, 36), bevel=.012)
        k.box(-.24, .5, -.27, .24, .95, -.23, ink(48, 40, 36))
        k.box(-.2, .5, .05, .2, .54, .3, (C, rgb(130, 46, 44)))       # a rug
        k.box(-.21, .2, .28, .21, .52, .31, (C, rgb(130, 46, 44)))
        with k.at(0, .54, .06, 14):                         # a camera with a lens as long as an arm
            k.box(-.07, 0, -.05, .07, .09, .02, ink(24, 24, 26), bevel=.008)
            k.box(-.03, .09, -.04, .03, .12, .01, 'chrome')
            with k.at(0, .045, .02, 0, 90):
                k.lathe([(.032, 0), (.032, .08), (.04, .1), (.04, .3), (.055, .36), (.055, .42), (.045, .42), (.045, .4), (0, .401)], 14 if k.fine else 7, ink(30, 30, 32))
    with k.at(1.05, y, .7):
        table(k, .42, .42, .6, OAK)
        for s in (-1, 1):                                   # field glasses
            with k.at(s*.032, .64, -.06, 0, 90):
                k.lathe([(.018, 0), (.02, .05), (.027, .07), (.028, .13), (0, .1301)], 9 if k.fine else 5, ink(26, 26, 28))
        with k.at(.12, .6, .1):
            tumbler(k, .1, .03, (ink(200, 150, 70), .4), ink(214, 222, 220))
    k.tube([(1.6, y+.95, 1.34), (1.6, y-.6, 1.42), (1.6, .75, 1.42)], .008, (C, rgb(206, 190, 150)), 4)       # a very small dog's lift
    with k.at(1.6, .5, 1.42):
        basket(k, .19, .15)
    with k.at(-1.62, y, 1.1):
        potted(k, .1, .35, seed=4)


def dug_bed(k):
    """A border: roses at both ends, bare turned earth between, the plants from there laid aside, a trowel."""
    k.box(-2.2, -.2, -.55, 2.2, .1, .55, 'sandstone', 'd')
    k.box(-2.1, 0, -.46, 2.1, .12, .46, 'soil', 'd')
    for x, tint in ((-1.85, ink(214, 70, 80)), (-1.4, ink(236, 190, 70)), (1.35, ink(214, 70, 80)), (1.8, ink(230, 226, 214))):
        for z in (-.24, .22):
            with k.at(x, .1, z):
                tuft(k, .16, .55, 9, ink(64, 104, 50), int(x*9+z*20)+40, tint)
    r = Random(2)
    for i in range(22 if k.fine else 7):
        x, z, s = r.uniform(-.95, .85), r.uniform(-.38, .38), r.uniform(.03, .08)
        with k.at(x, .11, z, r.uniform(0, 90), r.uniform(-20, 20)):
            k.box(-s, -s*.5, -s*.8, s, s*.8, s*.8, 'soil')
    for i in range(4):
        with k.at(-.6+.35*i, .03, .75, 80+20*i, 86):
            tuft(k, .05, .5, 7, ink(120, 116, 60), i+70)
    with k.at(.95, .22, .1, 30, 160):
        p = [(-.035, 0, 0), (.035, 0, 0), (.03, .11, .012), (0, .16, .014), (-.03, .11, .012)]
        k.poly(p, 'steel')
        k.poly([(x, y, z-.004) for x, y, z in p[::-1]], 'steel')
        k.tube([(0, 0, 0), (0, -.04, .02), (0, -.16, .02)], .013, OAK, 6)


def firewood(k):
    """A junk dealer's wood: broken furniture and logs against a wall behind (z = 0); a child's sledge, face out, among them."""
    r = Random(4)
    for i in range(38 if k.fine else 14):                    # split logs
        with k.at(-1.3+.135*(i % 10)+.06*(i//10 % 2), .07+.13*(i//10), .02, 0, 90, r.uniform(-8, 8)):
            k.lathe([(.062, 0), (.066, .5+.1*r.random())], 7 if k.fine else 4, 'bark', cap=False)
            k.lathe([(.062, .5), (0, .501)], 7 if k.fine else 4, DEAL)
    for i in range(9):                                      # boards, a chair back, table legs
        with k.at(.2+.16*i, 0, .2+.03*(i % 3), r.uniform(-14, 14), -r.uniform(6, 15), r.uniform(-9, 9)):
            k.box(-.05, 0, -.012, .05, 1.1+.5*r.random(), .012, (OAK, DARK, DEAL, (W, rgb(150, 170, 160)))[i % 4])
    with k.at(1.35, 0, .4, -30, -20):
        chair(k, OAK)
    with k.at(.35, .5, .5, 8, -70, 24):                      # the sledge
        red = (W, rgb(176, 64, 48))
        for x in (-.13, 0, .13):
            k.box(x-.055, .02, -.4, x+.055, .036, .4, red, bevel=.004)
        for z in (-.27, .2):
            k.box(-.21, .0, z, .21, .02, z+.07, OAK)
        for s in (-1, 1):
            k.tube([(s*.17, -.02, -.42), (s*.17, -.08, -.36), (s*.17, -.09, .3), (s*.17, -.05, .44), (s*.17, .03, .5)], .011, 'rust', 6)
            for z in (-.24, .24):
                k.box(s*.17-.012, -.09, z-.012, s*.17+.012, .02, z+.012, OAK)
        k.lathe([(.07, .037), (.0, .0385)], 5, ink(236, 226, 206))      # a flower painted on it, worn
        k.lathe([(.024, .039), (0, .04)], 8, ink(214, 176, 70))
        k.tube([(-.13, .02, .42), (0, .03, .62), (.13, .02, .42)], .006, (C, rgb(206, 190, 150)), 4)
    with k.at(-.75, .6, .12):                               # a glass ball, a cabin in the snow
        k.lathe([(.05, 0), (.045, .03), (.04, .035)], 12, DARK)
        k.lathe([(max(1e-6, .05*math.cos(a)), .078+.05*math.sin(a)) for a in np.linspace(-1.0, 1.57, 8)], 14 if k.fine else 7, 'carglass', cap=False)
        k.lathe([(.044, .05), (0, .056)], 10, MILK)
        k.box(-.014, .054, -.01, .014, .07, .01, OAK)
        k.poly([(-.018, .07, .013), (.018, .07, .013), (0, .083, 0)], MILK)


def lamp_umbrella(k):
    """For the foot of a lamp post at the origin: the umbrella hangs by its hook from a ring of the post."""
    k.tube([(.17*math.cos(a), 1.12, .17*math.sin(a)) for a in np.linspace(0, TAU, 13)], .012, IRON, 6)
    with k.at(.03, 1.15, .2, 90, 0, 176):
        umbrella(k, open_=False)
    with k.at(.42, 0, .3, 30):                              # a wet newspaper
        paper(k, .3, .42, ink(206, 202, 190), .03)


def pram(k):
    """Coach-built, 1920; its hood half down. Front to z."""
    body, hood = (G, rgb(28, 34, 46)), (C, rgb(38, 38, 44))
    a = np.linspace(-math.pi/2, math.pi/2, 9 if k.fine else 5)
    prof = [(-.46, .62), (-.40, .46), (-.2, .36), (.2, .36), (.44, .5), (.52, .74)]
    for s in (-1, 1):
        p = [(s*.2, y, z) for z, y in prof]+[(s*.21, .8, .5), (s*.21, .78, -.46)]
        k.poly(p if s < 0 else p[::-1], body, n=(s, 0, 0))
        k.line([(s*.215, .8, .5), (s*.215, .78, -.46)], .02, 'chrome')
    for (z0, y0), (z1, y1) in zip(prof[:-1], prof[1:]):
        k.poly([(-.2, y0, z0), (-.2, y1, z1), (.2, y1, z1), (.2, y0, z0)][::-1], body)
    k.poly([(-.2, .74, .52), (.2, .74, .52), (.21, .8, .5), (-.21, .8, .5)], body)
    k.poly([(.2, .62, -.46), (-.2, .62, -.46), (-.21, .78, -.46), (.21, .78, -.46)], body)
    k.box(-.19, .66, -.4, .19, .74, .3, (C, rgb(240, 236, 226)), bevel=.02)
    m = len(a)//2+3
    g = np.array([np.stack([np.full(len(a), x), .78+.36*np.cos(a*.98), -.35+.30*np.sin(a)], 1) for x in (-.215, .215)])[:, :m]
    k.sheet(g, hood, two=True)
    t = np.linspace(0, TAU, 21 if k.fine else 9)
    for s in (-1, 1):
        p = [(s*.215, .78, -.35)]+[tuple(q) for q in g[0 if s < 0 else 1]]
        k.poly(p, hood)
        k.poly(p[::-1], hood)
        for z in (.2, -.2):
            k.tube([(s*.17, .36, z), (s*.2, .3, z*1.75), (s*.24, .25, z*1.85)], .009, 'chrome', 5)
        k.tube([(s*.19, .74, -.44), (s*.2, .9, -.66)], .01, 'chrome', 5)
        for z, r in ((.38, .23), (-.36, .25)):
            with k.at(s*.25, r, z, 0, 0, 90):
                k.tube([(r*math.cos(b), 0, r*math.sin(b)) for b in t], .012, ink(228, 224, 214), 5, closed=True)
                q = t[:-1:2 if k.fine else 3]
                k.bars([(0, 0, 0)]*len(q), [(r*math.cos(b), 0, r*math.sin(b)) for b in q], .004, 'chrome')
                k.lathe([(.022, -.02), (.022, .02), (0, .024)], 8, 'chrome')
    k.tube([(-.2, .9, -.66), (.2, .9, -.66)], .014, ink(236, 232, 220), 7)


def spectacles(k):
    """Pince-nez on a ribbon."""
    t = np.linspace(0, TAU, 15 if k.fine else 7)
    for s in (-1, 1):
        k.tube([(s*.024+.017*math.cos(a), .004, .017*math.sin(a)) for a in t], .0014, 'gilt', 4, closed=True)
    k.tube([(-.008, .004, 0), (0, .005, -.007), (.008, .004, 0)], .0014, 'gilt', 4)
    k.tube([(.04, .004, .002), (.07, .003, .03), (.05, .003, .07), (.09, .003, .1)], .0014, ink(20, 20, 20), 3)


def stone_face(k):
    """A round relief in an old wall (z = 0): a sea god with a wide mouth one can put a hand in; a glove in it."""
    a, b = (32, 11) if k.fine else (14, 6)
    R = .62
    t, r = np.meshgrid(np.linspace(0, TAU, a+1), np.linspace(1, .02, b+1), indexing='ij')
    x, y = R*r*np.cos(t), R*r*np.sin(t)

    def bump(cx, cy, sx, sy, h):
        return h*np.exp(-((x-cx)/sx)**2-((y-cy)/sy)**2)
    z = .10+.10*(1-r**2)+bump(0, .02, .07, .16, .09)+bump(0, .24, .3, .05, .035)-bump(.2, .13, .085, .045, .09)-bump(-.2, .13, .085, .045, .09)
    z = z+bump(.24, -.06, .1, .1, .035)+bump(-.24, -.06, .1, .1, .035)-bump(0, -.22, .17, .055, .22)+bump(0, -.12, .2, .025, .03)
    z = z+.022*np.sin(t*16)*np.exp(-((r-.9)/.1)**2)+.018*np.sin(x*40)*(y < -.32)
    k.sheet(np.stack([x, y, z], -1), STONE, around=True)
    q = np.linspace(0, TAU, a+1)
    k.sheet(np.array([np.stack([R*np.cos(q), R*np.sin(q), np.full(a+1, h)], 1) for h in (0., .1)]), STONE, flip=True, smooth=False)
    k.box(-.13, -.265, .02, .13, -.18, .11, ink(14, 12, 11), 'b')
    with k.at(.05, -.235, .17, 8, 74):
        glove(k, (C, rgb(236, 230, 214)))


def hat_bag(k):
    """Set down below a street lamp by somebody who looks up at a window."""
    m = ink(26, 22, 22)
    with k.at(-.1, 0, .32, 14):
        k.box(-.2, 0, -.09, .2, .2, .09, m, bevel=.02)
        for s in (1, -1):
            k.poly([(-.19, .2, s*.085), (.19, .2, s*.085), (.17, .28, s*.012), (-.17, .28, s*.012)][::s], m)
            k.poly([(s*.19, .2, .085), (s*.19, .2, -.085), (s*.17, .28, 0)][::s], m)
        k.box(-.17, .275, -.014, .17, .29, .014, 'gilt')
        k.tube([(-.06, .28, 0), (-.05, .34, 0), (.05, .34, 0), (.06, .28, 0)], .009, m, 6)
        with k.at(.02, .3, .0, 20, 8):
            hat(k, 'felt', (C, rgb(24, 24, 26)))


def beach_piano(k):
    """In what is left of its crate, one side off, its lid up; kelp round it."""
    piano(k, (G, rgb(58, 32, 22)))
    for s in (-1, 1):
        for z in (-.42, .1):
            k.box(s*.92-.035, -.3, z-.035, s*.92+.035, 1.5, z+.035, DEAL)
        for y in (.12, .75, 1.38) if s < 0 else (.12, 1.38):
            k.box(s*.965-.012, y, -.44, s*.965+.012, y+.11, .13, DEAL)
    for y in (.15, .8, 1.36):
        k.box(-1., y, -.49, 1., y+.11, -.465, DEAL)
    k.box(-1., -.12, -.5, 1., .055, .6, DEAL)
    for x, z, a in ((1.6, .4, 20), (1.75, .9, -35), (-1.5, 1., 70)):
        with k.at(x, .02, z, a):
            k.box(-.55, 0, -.055, .55, .022, .055, DEAL)
    q = np.random.default_rng(3)
    for i in range(9):
        x, z = q.uniform(-1.3, 1.5), q.uniform(.6, 1.5)
        k.tube([(x, .02, z), (x+.2*q.normal(), .03, z+.15*q.normal()), (x+.5*q.normal(), .015, z+.3*q.normal())], [.012, .03, .008], ink(58, 52, 26), 4)


MEN = {'p': [(.017, 0), (.017, .006), (.007, .012), (.006, .028), (.010, .031), (.0105, .038), (.006, .045), (0, .046)],
       'r': [(.02, 0), (.02, .008), (.011, .014), (.010, .042), (.015, .046), (.015, .058), (0, .057)],
       'n': [(.02, 0), (.02, .008), (.011, .014), (.013, .034), (.018, .044), (.010, .062), (0, .064)],
       'b': [(.02, 0), (.02, .008), (.009, .014), (.007, .048), (.012, .052), (.009, .066), (0, .076)],
       'q': [(.022, 0), (.022, .009), (.011, .016), (.008, .058), (.014, .062), (.017, .076), (.005, .08), (0, .086)],
       'k': [(.022, 0), (.022, .009), (.011, .016), (.009, .062), (.015, .066), (.016, .082), (.004, .086), (.004, .1), (0, .101)]}


def chess(k, u=.052):
    """A game well on; white has the better of it on the board only."""
    pale, dark = ink(236, 226, 200), ink(24, 20, 20)
    k.box(-4.6*u, 0, -4.6*u, 4.6*u, .018, 4.6*u, OAK)
    for i in range(8):
        for j in range(8):
            k.poly([((i-4)*u, .0185, (j-3)*u), ((i-3)*u, .0185, (j-3)*u), ((i-3)*u, .0185, (j-4)*u), ((i-4)*u, .0185, (j-4)*u)], ink(228, 208, 170) if (i+j) % 2 else ink(60, 38, 28))
    white = [('k', 6, 0), ('q', 3, 1), ('r', 5, 0), ('r', 0, 0), ('b', 6, 1), ('n', 5, 2), ('p', 0, 1), ('p', 1, 2), ('p', 5, 1), ('p', 7, 1), ('p', 3, 3), ('p', 6, 2)]
    black = [('k', 6, 7), ('q', 4, 4), ('r', 3, 7), ('n', 4, 5), ('b', 1, 6), ('p', 0, 6), ('p', 1, 5), ('p', 5, 6), ('p', 6, 5), ('p', 7, 6)]
    n = 6 if k.fine else 3
    for side, m in ((white, pale), (black, dark)):
        for p, i, j in side:
            k.lathe([(a, y+.0185) for a, y in MEN[p]], n, m, ((i-3.5)*u, 0, (3.5-j)*u), sharp=80)
    for x, z in ((.27, .08), (.29, .02), (-.28, -.05)):
        k.lathe(MEN['p'], n, dark if x > 0 else pale, (x, 0, z), sharp=80)


def rock(k, r=.8, h=.62, seed=1, m=('rustic', rgb(196, 190, 180))):
    """A flat-topped boulder; its top at y = h."""
    q = np.random.default_rng(seed)
    a, b = (14, 6) if k.fine else (8, 3)
    t = np.linspace(0, TAU, a+1)
    rows = []
    for j in range(b+1):
        f = j/b
        w = r*(1.08-.10*f-.22*max(0, f-.75)/.25)*(1+.10*q.standard_normal(a+1))
        w[-1] = w[0]
        y = np.full(a+1, -.35+(h+.35)*f)+(.05*q.standard_normal(a+1) if 0 < j < b else 0)
        y[-1] = y[0]
        rows.append(np.stack([w*np.cos(t), y, w*np.sin(t)], 1))
    rows.append(np.stack([np.zeros(a+1), np.full(a+1, h), np.zeros(a+1)], 1))
    k.sheet(np.array(rows), m, along=True, smooth=False)


def shore_chess(k):
    rock(k, .62, .58, 2)
    with k.at(0, .58, 0, 12):
        chess(k)
    for x, a in ((-1.15, 80), (1.15, -95)):
        with k.at(x, -.05, .05, a):
            rock(k, .36, .34, int(x*3)+9)


def cogs(k):
    """Two cast wheels that mesh, on bearings and trestles; the big one 3 m across. They stand in the xy plane."""
    def wheel(x, y, r, n, w, a0, m):
        s = TAU/n
        if k.fine:
            out = [(x+q*math.cos(a0+s*i+d*s), y+q*math.sin(a0+s*i+d*s)) for i in range(n) for d, q in ((-.27, r-.13), (-.17, r), (.17, r), (.27, r-.13))]
        else:
            out = [(x+r*math.cos(a), y+r*math.sin(a)) for a in np.linspace(0, TAU, 16, endpoint=False)]
        holes, inner = [], r-.36
        for i in range(6):
            u0, u1 = TAU*i/6+.17, TAU*(i+1)/6-.17
            p = [(x+inner*math.cos(u), y+inner*math.sin(u)) for u in np.linspace(u0, u1, 5)]+[(x+r*.24*math.cos(u), y+r*.24*math.sin(u)) for u in np.linspace(u1-.12, u0+.12, 3)]
            holes.append(Hole(p))
        k.plate(out, holes, -w/2, w/2, m, back=True, edge=True, open_=True)
        for t in (0, 180):
            with k.at(x, y, 0, t, 90):
                k.lathe([(r*.17, 0), (r*.17, w*.9), (.07, w*.9), (.07, w*1.5), (0, w*1.5+.001)], 14 if k.fine else 7, m, cap=False)
    iron = ('metal', rgb(120, 122, 126))
    wheel(-.75, 1.72, 1.5, 24, .22, 0, iron)
    wheel(1.48, 1.25, .78, 12, .24, .26, ('metal', rgb(146, 112, 90)))
    for x, y in ((-.75, 1.72), (1.48, 1.25)):
        for z in (-.42, .42):
            k.bars([(x-.55, 0, z*1.2), (x+.55, 0, z*1.2)], [(x, y-.02, z), (x, y-.02, z)], .12, TIMBER)
            k.box(x-.17, y-.14, z-.08, x+.17, y+.1, z+.08, iron)
    for z in (-.62, .42):
        k.box(-1.6, -.2, z, 2.3, .1, z+.2, TIMBER)
    for x, y, a in ((-.45, 1.82, 20), (-1.02, 1.6, -160)):    # two spanners, one on each side of the hub
        with k.at(x, y, .36, 0, 0, a):
            k.box(-.03, -.014, 0, .5, .014, .02, 'steel')
            for q in (-1, 1):
                k.box(.48, q*.045-.018, 0, .6, q*.045+.018, .022, 'steel')
            k.box(.46, -.06, 0, .51, .06, .022, 'steel')


def bus_stop(k, jacket=True):
    """A flag on a post with nothing round it."""
    k.lathe([(.17, 0), (.17, .1), (.05, .12), (.034, .14), (.034, 2.7), (0, 2.73)], 10 if k.fine else 5, 'concrete')
    k.box(.04, 2.2, -.02, .5, 2.66, .02, (G, rgb(196, 160, 50)))
    k.box(.08, 2.24, .02, .46, 2.36, .024, ink(30, 32, 36), 'b')
    k.box(-.11, 1.25, .035, .11, 1.62, .05, ink(226, 224, 214))
    if jacket:
        with k.at(.02, 1.62, -.1, 15):
            coat(k, (C, rgb(118, 122, 130)), .74, .42)


def fountain_milk(k):
    """On the rim of a big basin."""
    with k.at(-.28, 0, 0):
        tumbler(k, .13, .036, (MILK, .75))
    with k.at(.0, 0, .02, -25, scale=.62):
        cat(k, ink(226, 206, 180), look=40, eyes=ink(90, 140, 120))
    with k.at(.42, 0, .05, 30):
        shoe(k, 'heel', ink(18, 16, 18))
    with k.at(.56, .03, -.02, 100, 0, 84):
        shoe(k, 'heel', ink(18, 16, 18))


def torn_fence(k):
    """Three and a half metres of steel mesh between posts, the middle bay torn and folded out towards z. 12 m long."""
    steel = 'steel'
    for x in (-6, -3, 0, 3, 6):
        k.box(x-.06, -.5, -.06, x+.06, 3.6, .06, steel)
        k.bars([(x, 3.6, 0)], [(x, 4.05, .4)], .07, steel)

    def mesh(p00, p10, p11, p01, nx, ny):
        c = [np.array(q, float) for q in (p00, p10, p11, p01)]
        at = lambda u, v: c[0]*(1-u)*(1-v)+c[1]*u*(1-v)+c[2]*u*v+c[3]*(1-u)*v  # noqa: E731
        a = [at(i/nx, 0) for i in range(nx+1)]+[at(0, j/ny) for j in range(ny+1)]
        b = [at(i/nx, 1) for i in range(nx+1)]+[at(1, j/ny) for j in range(ny+1)]
        k.bars(a, b, .016 if k.fine else .03, steel)
    n = (15, 17) if k.fine else (4, 5)
    for x in (-6, -3, 3):
        mesh((x, 0, 0), (x+3, 0, 0), (x+3, 3.55, 0), (x, 3.55, 0), *n)
    flaps = ((0, 0, 0), (.9, 0, 1.2), (.25, 3.55, .25), (0, 3.55, 0)), ((3, 0, 0), (1.9, .25, 1.5), (2.75, 3.1, .3), (3, 3.55, 0))
    for q in flaps:
        mesh(*q, 5 if k.fine else 2, n[1])
        k.bars([q[1]], [q[2]], .03, steel)
    for y in (3.75, 3.92):
        k.line([(x, y, (y-3.6)*.9) for x in (-6, -3, 0)], .012, steel)
        k.line([(x, y, (y-3.6)*.9) for x in (3, 6)], .012, steel)
    k.line([(0, 3.8, .2), (.5, 3., .7), (.4, 2.3, .8)], .012, steel)


def tether(k):
    """A stake, two metres of chain, an open collar."""
    k.tube([(0, -.2, 0), (.03, .42, .02)], .022, 'rust', 7)
    k.tube([(.03+.04*math.cos(a), .42+.04*math.sin(a), .02) for a in np.linspace(0, math.pi, 7)], .008, 'rust', 5)
    p = [(.06, .03, .03), (.4, .02, .2), (.7, .02, .02), (1.1, .02, .25), (1.5, .02, .12), (1.8, .02, .35)]
    chain(k, np.array([np.interp(np.linspace(0, 5, 36 if k.fine else 9), range(6), [v[i] for v in p]) for i in range(3)]).T)
    k.tube([(1.93+.075*math.cos(a), .02, .4+.075*math.sin(a)) for a in np.linspace(.35, 5.9, 13 if k.fine else 7)], .013, ink(110, 60, 36), 5)
    k.lathe([(.016, 0), (.022, .025), (.012, .03)], 7, 'gilt', (2.0, 0, .46))


def leaf_stop(k):
    """Where a lane meets trees: a round flag on a post in a tub of concrete, a black umbrella and a leaf as wide side by side, a parcel tied with grass."""
    k.lathe([(.24, 0), (.24, .16), (.035, .2), (.03, 2.3)], 14 if k.fine else 7, 'concrete', cap=False)
    for t in (0, 180):
        with k.at(0, 2.35, 0, t, 90):
            k.lathe([(.23, 0), (.23, .012), (0, .013)], 18 if k.fine else 9, (G, rgb(232, 214, 160)))
    k.box(-.19, 2.3, -.018, .19, 2.4, .018, (G, rgb(40, 74, 96)))
    k.box(-.13, 1.2, .03, .13, 1.55, .045, ink(224, 218, 200))
    with k.at(.72, .5, .1, 20, 64):                          # open, lying on its rim
        umbrella(k, (C, rgb(30, 30, 34)), r=.6)
    with k.at(-.62, .02, -.05, -10, -14, 6):                 # the leaf
        green, dark = ink(86, 138, 60), ink(60, 104, 46)
        k.tube([(0, 0, 0), (.02, .5, .02), (0, .95, .0)], [.016, .013, .01], ink(120, 150, 80), 6)
        t = np.linspace(-math.pi/2+.25, 1.5*math.pi-.25, 18 if k.fine else 9)
        rim = [(.52*math.cos(a)*(1-.08*math.sin(a)), 1.12+.55*math.sin(a)-.12*(abs(math.cos(a))), .10+.10*math.sin(a)**2-.12) for a in t]
        for a, b in zip(rim[:-1], rim[1:]):
            k.poly([(0, .95, 0), a, b], green)
            k.poly([(0, .95, 0), b, a], dark)
        for a in t[1:-1:3]:
            k.bars([(0, .95, .004)], [(.46*math.cos(a), 1.12+.48*math.sin(a)-.11*abs(math.cos(a)), .09*math.sin(a)**2-.01)], .010, ink(150, 176, 104))
    with k.at(-.12, .0, .42, 30):
        k.box(-.09, 0, -.06, .09, .09, .06, ink(140, 146, 84), bevel=.02)
        k.box(-.092, .0, -.012, .092, .093, .012, ink(196, 186, 130))
        k.box(-.012, .0, -.062, .012, .094, .062, ink(196, 186, 130))
        for x, z in ((.15, .03), (.18, -.02), (.21, .05), (.14, .1)):      # acorns
            k.lathe([(.002, 0), (.011, .01), (.012, .02), (.002, .03)], 7, ink(150, 104, 50), (x, 0, z), cap=False)
            k.lathe([(.013, .02), (.012, .028), (0, .032)], 7, ink(96, 70, 44), (x, 0, z))


def old_well(k):
    """A ring of old stones 1 m high, a round lid of boards shoved half off it."""
    q = np.random.default_rng(6)
    n = 11
    if k.fine:
        for j in range(4):
            for i in range(n):
                a, r = TAU*(i+.5*(j % 2))/n, .68+.02*q.standard_normal()
                with k.at(r*math.cos(a), -.2+.29*j, r*math.sin(a), -math.degrees(a)+q.uniform(-3, 3)):
                    k.box(-.13, .0, -.2, .13, .28, .2, ('rustic', rgb(*([180+int(24*q.random())]*3))), 'd')
    else:
        k.lathe([(.78, -.2), (.78, .96)], n, 'rustic', cap=False)
    t = np.linspace(0, TAU, 15)
    k.sheet(np.array([np.stack([.56*np.cos(t), np.full(15, y), .56*np.sin(t)], 1) for y in (.94, -.5)]), ink(20, 22, 21), along=True)
    k.slab([(.56*math.cos(a), .56*math.sin(a)) for a in t[:-1]], -.4, ink(4, 5, 6))
    with k.at(.52, 1.0, .12, 20, 0, -5):
        for i in range(6):
            x = -.56+.19*i
            z = math.sqrt(max(.02, .62**2-(x+.09)**2))
            k.box(x+.004, 0, -z, x+.186, .05, z, TIMBER)
        for z in (-.25, .25):
            k.box(-.5, .05, z-.05, .5, .09, z+.05, TIMBER)
    for i in range(6):
        a = i*1.05+.2
        with k.at(1.02*math.cos(a), 0, 1.02*math.sin(a)):
            tuft(k, .2, .34, 10, ink(96, 118, 56), i+3)


def dumped_tv(k):
    with k.at(0, 0, 0, 0, -4, 5):
        television(k, m=ink(40, 38, 38))
    k.tube([(-.05, .1, -.5), (-.25, .02, -.7), (-.55, .015, -.6), (-.75, .015, -.8)], .006, ink(20, 20, 20), 4)


def tv_table(k):
    """Carried out onto the grass and still going: a set on a low table, a small chair a yard from it. The screen looks to z."""
    table(k, .75, .5, .32, OAK)
    with k.at(0, .32, 0):
        television(k, .68, .54, .46, picture=ink(20, 22, 26))
    with k.at(.05, 0, 1.15, 176, scale=.62):
        chair(k, (W, rgb(214, 74, 60)))
    m = (C, rgb(214, 196, 176))
    with k.at(.42, 0, 1.25, 30):                            # somebody's rag rabbit
        loft(k, [(0, .04, -.09, .04, .04), (0, .045, 0, .045, .042), (0, .05, .08, .035, .035)], m, 8)
        for s in (-1, 1):
            loft(k, [(s*.02, .06, .08, .014, .006), (s*.035, .03, .17, .016, .006), (s*.04, .012, .24, .008, .004)], m, 6)


def tv_picture(k, phase=0):
    """What tv_table's screen shows when nobody sends: grey squares. Two of them take turns."""
    r = Random(phase)
    x0, x1, y0, y1 = -.34+.045, .34-.15, .32+.055, .32+.54-.055
    n = 12 if k.fine else 5
    for i in range(n):
        for j in range(n):
            u, v = (i+.5)/n*2-1, (j+.5)/n*2-1
            z = .23+.016+.016*(1-u*u)*(1-v*v)
            a = int(60+190*r.random())
            k.rect(x0+(x1-x0)*i/n, y0+(y1-y0)*j/n, x0+(x1-x0)*(i+1)/n, y0+(y1-y0)*(j+1)/n, z, ('lamp', rgb(a, a, min(255, a+12))))


def low_window(k):
    """At the foot of a wall (z = 0): a window with bars, socks on a round hanger inside them; folded boxes, a stone on a stand on the sill."""
    k.box(-1.05, -.3, .02, 1.05, .06, .62, 'concrete', 'd')          # the kerb of the area
    k.box(-.92, .061, .1, .92, .063, .54, ink(18, 18, 20), 'd')
    with k.at(0, .16, 0):
        window(k, 1.5, .72, .02, bars=(3, 1), frame=(G, rgb(150, 154, 156)), lit=rgb(250, 240, 214))
        for x in np.arange(-.7, .71, .14 if k.fine else .35):
            k.box(x-.007, -.04, .17, x+.007, .76, .184, IRON)
        for y in (-.02, .74):
            k.box(-.75, y-.01, .165, .75, y+.01, .19, IRON)
        k.tube([(-.3+.14*math.cos(a), .66, .1+.05*math.sin(a)) for a in np.linspace(0, TAU, 13)], .005, ink(90, 150, 200), 4, closed=True)
        for i in range(6):
            x, z = -.3+.14*math.cos(i*1.05), .1+.05*math.sin(i*1.05)
            k.tube([(x, .65, z), (x, .5, z), (x, .44, z), (x+.05, .41, z)], [.018, .02, .022, .016], (C, (rgb(70, 74, 86), rgb(220, 216, 206), rgb(120, 60, 60))[i % 3]), 6)
        with k.at(.42, .0, .1):                              # the stone: a small mountain, waterworn
            k.box(-.16, 0, -.05, .16, .035, .05, ink(44, 26, 20), bevel=.01)
            q = np.random.default_rng(4)
            t = np.linspace(0, TAU, 15 if k.fine else 7)
            w = 1+.10*q.standard_normal(len(t))
            w[-1] = w[0]
            k.sheet(np.array([np.stack([r*w*np.cos(t)+o, np.full(len(t), y)+.012*np.sin(t*3), r*.36*w*np.sin(t)], 1)
                              for y, r, o in ((.03, .13, 0), (.08, .125, 0), (.14, .085, -.02), (.2, .05, -.04), (.25, .02, -.045), (.262, .001, -.045))]), ink(66, 70, 72), along=True)
    with k.at(1.32, 0, .3, 8):                               # flat boxes in a stack, badly folded
        for i in range(14 if k.fine else 1):
            with k.at(0, .021*i, 0, (i*37 % 11)-5):
                k.box(-.17, 0, -.17, .17, .019 if k.fine else .28, .17, ink(206+(i % 3)*8, 186, 150), 'd')


def river_hut(k):
    """A snack hut for the river bank: shutters up, stools, a string of dried squid; a bow leans at its corner."""
    k.box(-1.5, -.4, -1., 1.5, .12, .9, 'planks', 'd')
    body = ('corrugated', rgb(176, 206, 196))
    k.box(-1.4, .1, -.95, 1.4, 1.0, .75, body, 'ud')
    k.box(-1.4, 1., -.95, 1.4, 2.3, -.85, body)
    for x in (-1.4, 1.3):
        k.box(x, 1., -.9, x+.1, 2.3, .75, body)
    k.box(-1.5, 2.3, -1.1, 1.5, 2.42, 1.35, ('corrugated', rgb(196, 84, 60)))
    k.box(-1.5, .98, .55, 1.5, 1.04, 1.0, 'planks')
    k.box(-1.3, 1.04, -.84, 1.3, 1.9, -.6, ink(60, 58, 54))         # shelves in the dark, bright packets
    r = Random(6)
    n = 13 if k.fine else 5
    w = 2.4/n
    for j in range(3):
        for i in range(n):
            k.box(-1.2+w*i+.01, 1.08+.29*j, -.6, -1.2+w*(i+1)-.01, 1.25+.29*j+.06*r.random(), -.52, ink(*((206, 60, 44), (226, 176, 60), (60, 120, 90), (220, 214, 200), (70, 90, 150))[r.randrange(5)]))
    k.lathe([(.05, 2.05), (.06, 2.12), (.02, 2.18)], 8, ('lamp', rgb(255, 230, 180)), (.0, 0, .2), cap=False)
    k.line([(-1.25, 2.2, 1.2), (0, 2.12, 1.2), (1.25, 2.2, 1.2)], .008, (C, rgb(200, 190, 160)))
    m = (C, rgb(206, 158, 112))
    for i in range(5):                                      # squid, dried flat: ten arms, one has nine
        with k.at(-1.+.5*i, 2.14, 1.2, 6*(i % 3)-5):
            p = [(-.09, -.06), (-.075, -.26), (.075, -.26), (.09, -.06), (0, .0)]
            for s in (1, -1):
                k.poly([(x, y, .004*s) for x, y in p[::s]], m)
            arms = [-.07+.0155*a for a in range(10 if i != 3 else 9)]
            k.bars([(x, -.25, 0) for x in arms], [(x*1.25, -.52 if j in (3, 6) else -.42, .01) for j, x in enumerate(arms)], .008, m)
    for x in (-.8, 0, .85):
        k.lathe([(.14, .0), (.12, .44), (.15, .46), (0, .47)], 12 if k.fine else 6, ink(200, 50, 40), (x, 0, 1.45), cap=False)
    with k.at(1.72, 0, .7, -40, -10):                        # a bow for the butts
        t = np.linspace(-1, 1, 13 if k.fine else 7)
        k.tube([(.0, .82+.8*a, .22*(1-a*a)-(.1*max(0, abs(a)-.8)/.2)) for a in t], [.012+.01*(1-a*a) for a in t], ink(60, 62, 70), 6)
        k.box(-.018, .7, .2, .018, .95, .25, OAK)
        k.line([(0, .03, -.03), (0, 1.61, -.03)], .004, ink(230, 230, 220))
    with k.at(1.95, 0, .62, 0, -9):
        k.lathe([(.05, 0), (.055, .52), (.045, .52)], 9, LEATHER, cap=False)
        for i in range(5):
            x, z = .03*math.cos(i), .03*math.sin(i)
            k.bars([(x, .1, z)], [(x, .82, z)], .007, 'alu')
            k.box(x-.012, .7, z-.002, x+.012, .8, z+.002, ink(210, 60, 50))


def bottle_row(k, n=12):
    """Brown chemists' bottles, all empty, in two rows; one has fallen."""
    r = Random(8)
    for i in range(n):
        with k.at(-.95+.175*(i//2)+.01*r.random(), .05 if i == 13 else 0, .1*(i % 2)+.015*r.random(), r.uniform(0, 90), 90 if i == 13 else 0):
            bottle(k, .24, .047, ink(84, 46, 22), ink(214, 206, 180) if i % 2 else None, .25)


def hatch_door(k):
    """Steel, riveted, in a wall (z = 0): a hatch at its foot stands open with a tray in it."""
    m = (G, rgb(96, 104, 100))
    k.box(-.62, -.1, 0, .62, 2.25, .08, 'concrete', 'b')
    k.box(-.48, .02, .0, .48, 2.1, .1, m, 'b')
    if k.fine:
        k.boxes([(x-.012, .12+.17*i, .1, x+.012, .144+.17*i, .108) for x in (-.43, .43) for i in range(12)], m, 'b')
    for y in (.45, 1.65):
        k.box(-.56, y, .08, -.42, y+.13, .13, IRON)
    k.box(.3, 1., .1, .4, 1.22, .15, IRON)
    k.box(-.2, .06, .1, .2, .28, .104, ink(10, 10, 12), 'b')
    with k.at(0, .28, .104, 0, 100):
        k.box(-.2, 0, 0, .2, .22, .008, m)
    with k.at(0, .0, .36, 4):
        k.box(-.21, 0, -.15, .21, .018, .15, 'alu')
        with k.at(-.05, .018, 0):
            plate(k, .115)
            for i in range(7):                              # dumplings, fried on one side
                a = i*1.05
                x, z = (.0, 0) if i == 6 else (.062*math.cos(a), .062*math.sin(a))
                with k.at(x, .012, z, 60*i+20):
                    loft(k, [(0, .008, -.036, .003, .003), (0, .013, -.018, .012, .012), (0, .015, 0, .015, .014), (0, .013, .018, .012, .012), (0, .008, .036, .003, .003)], ink(*((226, 186, 116), (206, 150, 80))[i % 2]), 8)
        k.bars([(.1, .022, -.11), (.115, .022, -.11)], [(.125, .024, .1), (.135, .024, .1)], .006, DEAL)
    with k.at(.62, .0, .42, 40):                            # a claw hammer
        k.tube([(0, .018, -.14), (0, .018, .17)], .013, OAK, 7)
        k.box(-.055, .003, .15, .015, .033, .185, 'steel')
        k.box(-.075, .0, .147, -.052, .036, .188, 'steel')
        for s in (-1, 1):
            k.bars([(.01, .018, .167+s*.008)], [(.075, .01, .167+s*.018)], .012, 'steel')


def lone_gate(k):
    """Two posts, a tiled hood, two leaves with worn painted figures of guardians, one ajar. No wall to either side."""
    red, tile = ('boards', rgb(150, 74, 52)), ('tiles', rgb(150, 150, 150))
    for s in (-1, 1):
        k.box(s*1.05-.11, -.6, -.11, s*1.05+.11, 2.6, .11, red)
        k.box(s*1.05-.2, -.4, -.2, s*1.05+.2, .16, .2, 'granite', 'd')
    k.box(-1.35, 2.42, -.09, 1.35, 2.62, .09, red)
    k.box(-1.05, -.2, -.1, 1.05, .1, .1, red)
    for s in (1, -1):
        p = [(-1.6, 2.62, s*.62), (1.6, 2.62, s*.62), (1.45, 3.12, 0), (-1.45, 3.12, 0)]
        k.poly(p[::s], tile)
        k.poly([(x, y-.05, z) for x, y, z in p][::-s], red)
    k.tube([(-1.6, 3.14, 0), (-1.2, 3.12, 0), (1.2, 3.12, 0), (1.6, 3.14, 0)], .07, tile, 7)
    for s, turn in ((-1, 0), (1, 38)):
        with k.at(s*.94, .12, 0, turn):
            a, b = (0., .92) if s < 0 else (-.92, 0.)
            cx = (a+b)/2
            k.box(a, 0, -.03, b, 2.26, .03, ('boards', rgb(92, 120, 104)))
            for f in (1, -1):                               # a figure: robe, halo, face, long ago
                for i, (shape, tone) in enumerate(((disc(cx, 1.66, .24, 14), rgb(196, 160, 84)), (rect(cx, .3, .5, 1.1), rgb(166, 72, 56)), (rect(cx, .3, .26, 1.0), rgb(70, 92, 120)),
                                                   (disc(cx, 1.6, .13, 12), rgb(214, 176, 146)))):
                    k.poly([(x, y, f*(.031+.0015*i)) for x, y in shape.p][::f], (G, tone))


def mint_picnic(k):
    """A mat for eight, a cassette radio, paper cups, a bag of white mints; a wild flower at the edge."""
    n = 12 if k.fine else 1
    w = 2.4/n
    for i in range(n):
        k.box(-1.2+w*i, 0, -.8, -1.2+w*(i+1), .008, .8, (C, (rgb(196, 70, 60), rgb(220, 206, 170), rgb(70, 110, 96))[i % 3]), 'd')
    with k.at(-.7, .008, -.35, 20):
        k.box(-.23, 0, -.055, .23, .15, .055, ink(150, 152, 156), bevel=.012)
        for s in (-1, 1):
            with k.at(s*.145, .07, .055, 0, 90):
                k.lathe([(.055, 0), (.05, .008), (0, .004)], 14, ink(26, 26, 28))
        k.box(-.06, .04, .055, .06, .1, .06, ink(50, 54, 60))
        k.tube([(-.2, .15, 0), (-.2, .2, 0), (.2, .2, 0), (.2, .15, 0)], .008, ink(26, 26, 28), 5)
        k.line([(.19, .15, -.04), (.5, .55, -.12)], .004, 'chrome')
    for i, (x, z) in enumerate(((.2, -.4), (.45, .1), (-.1, .35), (.75, .45), (-.6, .4))):
        with k.at(x, .05 if i == 3 else .008, z, 0, 90 if i == 3 else 0):
            cup(k, ink(240, 238, 230), paper=True)
    with k.at(.05, .008, 0):                                # a paper bag of mints
        k.lathe([(.05, 0), (.06, .07), (.055, .1)], 8, ink(236, 232, 220), cap=False)
        r = Random(1)
        for i in range(16 if k.fine else 5):
            a, d = r.random()*6.3, .02+.1*r.random()*(i > 7)
            k.lathe([(.0095, 0), (.012, .004), (.0095, .008), (0, .0085)], 8, MILK, (d*math.cos(a)+(.1 if i > 7 else 0), .06 if i < 8 else 0, d*math.sin(a)+(.06 if i > 7 else 0)))
    with k.at(1.32, 0, .55):
        tuft(k, .06, .2, 7, ink(90, 120, 60), 5)
        k.line([(0, 0, 0), (.03, .2, .02)], .005, ink(90, 120, 60))
        for i in range(6):
            a = i*1.05
            p = [(.03, .2, .02), (.03+.03*math.cos(a), .21, .02+.03*math.sin(a)), (.03+.03*math.cos(a+.8), .21, .02+.03*math.sin(a+.8))]
            k.poly(p[::-1], ink(232, 226, 240))
            k.poly(p, ink(232, 226, 240))
    for x, z in ((-1., .95), (-.8, 1.)):
        with k.at(x, 0, z, 170+int(x*9)):
            shoe(k, 'trainer', ink(226, 224, 214))


def photo_case(k):
    """A photographer's show case on a wall (z = 0): portraits of people one will never know, and one pale place where a picture was."""
    k.box(-.62, .85, 0, .62, 1.95, .1, OAK, 'b')
    k.box(-.56, .91, .1, .56, 1.89, .103, (C, rgb(196, 190, 176)), 'b')
    k.box(-.68, 1.95, 0, .68, 2.02, .2, OAK, 'b')
    spots = [(-.36, 1.52, .3, .38), (0, 1.5, .26, .34), (.36, 1.53, .3, .36), (-.38, 1.08, .24, .3), (-.06, 1.07, .3, .32), (.34, 1.08, .28, .32)]
    tones = [(150, 140, 126), (120, 132, 140), (140, 120, 110), (126, 140, 120), (150, 150, 150)]
    for i, (x, y, w, h) in enumerate(spots):
        if i == 4:
            k.box(x-w/2, y-h/2, .103, x+w/2, y+h/2, .1036, ink(222, 218, 206), 'b')
            for s in (-1, 1):
                k.box(x+s*w/2-.008, y+h/2-.012, .1036, x+s*w/2+.008, y+h/2+.004, .108, 'gilt', 'b')
            continue
        t = tones[i % 5]
        k.box(x-w/2, y-h/2, .103, x+w/2, y+h/2, .118, DARK, 'b')
        k.box(x-w/2+.025, y-h/2+.025, .118, x+w/2-.025, y+h/2-.025, .119, ink(*t), 'b')
        dark, skin = ink(*(int(v*.35) for v in t)), ink(*(min(255, int(v*1.45)) for v in t))
        k.poly([(x-w*.3, y-h/2+.025, .1195), (x+w*.3, y-h/2+.025, .1195), (x+w*.2, y-h*.12, .1195), (x-w*.2, y-h*.12, .1195)], dark)
        k.ngon(disc(x, y+h*(.16 if i % 2 else .13), w*(.17 if i % 2 else .2), 12), .1192, dark)
        k.ngon(disc(x, y+h*.08, w*.15, 12), .12, skin)
    k.poly([(-.56, .91, .135), (.56, .91, .135), (.56, 1.89, .135), (-.56, 1.89, .135)], 'carglass')


def bridge_line(k, w=2.4):
    """Laid across a pavement: a strip of concrete a hand high; x along it. What each side left for the other."""
    k.box(-w/2, -.1, -.09, w/2, .05, .09, 'concrete', 'd', bevel=.01)
    with k.at(-.25, 0, -.3, 10):                             # biscuits, two out of the box
        k.box(-.1, 0, -.07, .1, .04, .07, ink(196, 46, 40))
        k.box(-.095, .04, -.065, .095, .041, .065, ink(236, 226, 206))
    for x, z in ((-.03, -.24), (.04, -.3)):
        k.lathe([(.032, 0), (.037, .006), (.037, .02), (.03, .026), (0, .027)], 12 if k.fine else 6, ink(62, 34, 22), (x, 0, z))
    with k.at(.2, 0, .24, -24):
        k.box(-.028, 0, -.044, .028, .022, .044, ink(232, 228, 214))
        k.box(-.029, 0, -.045, .029, .023, -.02, ink(150, 40, 40))
        for i in range(2):
            k.tube([(-.01+.016*i, .015, .04), (-.01+.02*i, .015, .075)], .004, MILK, 5)
    with k.at(.32, 0, .27, 60):
        k.box(-.018, 0, -.028, .018, .012, .028, 'chrome', bevel=.003)
    for x in (.05, .14):
        with k.at(x, .05, 0, 90):
            cup(k, ink(220, 226, 224), ink(214, 220, 214), saucer=False)


def pine(k):
    """An old pine that grew in the wind: a leaning trunk, flat plates of needles. 6 m."""
    bark, m = ('bark', rgb(230, 170, 130)), ('hedge', rgb(180, 210, 190))
    p = [(0, -.3, 0), (.1, .9, .05), (.5, 2.2, .1), (.62, 3.4, -.1), (.35, 4.6, -.1), (.55, 5.6, 0)]
    k.tube(p, [.26, .2, .17, .14, .1, .05], bark, 10 if k.fine else 5)
    r = Random(3)
    for (x, y, z), a, l, s in (((.45, 2.5, .1), 2.7, 1.5, 1.), ((.6, 3.2, 0), -.3, 1.9, 1.15), ((.5, 3.9, -.1), 1.5, 1.3, .9), ((.45, 4.2, -.1), 3.6, 1.6, 1.), ((.42, 4.8, 0), .4, 1.2, .9),
                               ((.5, 5.4, 0), 2.2, .5, 1.05), ((.5, 5.2, 0), 4.8, .9, .8)):
        e = np.array([x+l*math.cos(a), y+.35, z+l*math.sin(a)])
        k.tube([(x, y, z), ((x+e[0])/2, y+.28, (z+e[2])/2), e], [.06, .045, .03], bark, 5)
        for i in range(2 if k.fine else 1):
            d = np.array([r.uniform(-.35, .35), .05+.16*i, r.uniform(-.35, .35)])*(1 if k.fine else 0)
            with k.at(*(e+d), r.uniform(0, 90), scale=(1, .28, 1)):
                q = .62*s*(1-.14*i)*(1 if k.fine else 1.15)
                k.lathe([(q*math.cos(t), q*math.sin(t)) for t in np.linspace(-1.4, 1.5, 6 if k.fine else 4)], 9 if k.fine else 6, m, cap=False)


def pine_tin(k):
    """At the foot of a tree: a small hole with its earth beside it, a biscuit tin half out of it; ladies' shoes and a man's trainers set down side by side."""
    q = np.random.default_rng(2)
    for i in range(16 if k.fine else 6):
        a, s = q.uniform(2.4, 4.6), q.uniform(.04, .09)
        with k.at(.42*math.cos(a)*q.uniform(.8, 1.3), 0, .42*math.sin(a)*q.uniform(.8, 1.2), q.uniform(0, 90)):
            k.box(-s, -.03, -s*.8, s, s, s*.8, 'soil')
    k.slab([(.3*math.cos(a), .26*math.sin(a)) for a in np.linspace(0, TAU, 12)[:-1]], .012, ink(40, 28, 20))
    with k.at(.02, -.05, 0, 24, 14, 6):
        k.box(-.14, 0, -.1, .14, .13, .1, ink(150, 164, 170), bevel=.012)
        k.box(-.143, .1, -.103, .143, .135, .103, ink(176, 60, 56), bevel=.01)
        k.box(-.05, .135, -.04, .05, .1365, .04, ink(226, 206, 150))
    with k.at(.7, 0, .3, 200):
        shoes(k, 'heel', ink(196, 60, 66), .045, 4)
    with k.at(1.05, 0, .28, 192):
        shoes(k, 'trainer', ink(228, 226, 218), .06, 6, 1.08)


def foil_umbrella(k):
    """An umbrella on its back lined with foil, a record player with a saw blade on it, a coat hanger and forks, wires, a coffee tin; all rather careful work."""
    with k.at(0, .92, 0, 0, 180, 0):
        umbrella(k, (C, rgb(60, 66, 90)), lining='alu', r=.56)
    beige = ink(206, 196, 170)
    with k.at(.85, 0, .1, 20):
        k.box(-.2, 0, -.17, .2, .11, .17, beige, bevel=.012)
        with k.at(-.03, .13, 0):
            t = np.linspace(0, TAU, 40 if k.fine else 12, endpoint=False)
            flat(k, [((.125 if i % 2 else .145)*math.cos(a), (.125 if i % 2 else .145)*math.sin(a)) for i, a in enumerate(t)], 0, 'steel', two=True)
            k.lathe([(.012, -.02), (.012, .012), (0, .013)], 8, 'chrome')
        with k.at(.14, .11, .12, 160):                       # the arm: a hanger with two forks
            k.tube([(0, 0, 0), (0, .09, 0), (0, .09, .16), (.02, .03, .2)], .004, 'chrome', 4)
            for s in (-1, 1):
                k.bars([(s*.015, .085, .14)], [(s*.018, .035, .21)], .007, 'chrome', .002)
        k.box(-.2, .11, -.175, .2, .34, -.165, beige)
    with k.at(-.75, 0, .35, 15):
        tin(k, .17, .06, ink(170, 60, 40))
        k.line([(0, .16, 0), (.12, .28, .05), (.4, .2, -.15), (.75, .35, -.35)], .004, ink(40, 90, 150))
    k.line([(.85, .1, .1), (.5, .02, .3), (.2, .02, .1), (.05, .25, 0)], .004, ink(190, 50, 40))
    with k.at(.3, 0, .75, -40):                              # a geranium that has no business to flower here
        potted(k, .08, .26, seed=7)
        for x, z in ((.02, .03), (-.05, 0), (.03, -.05)):
            k.lathe([(.01, .36), (.035, .38), (.028, .41), (0, .42)], 7, ink(214, 50, 60), (x, 0, z))


def sweets(k):
    """A dozen coloured sweets, a yard and a half of them, one after another along z."""
    r = Random(4)
    for i in range(14):
        k.lathe([(.009, 0), (.015, .005), (.009, .011), (0, .0115)], 7 if k.fine else 4, ink(*((196, 60, 40), (226, 170, 40), (110, 60, 34), (90, 140, 60), (222, 120, 40))[r.randrange(5)]),
                (r.uniform(-.05, .05), 0, -.8+.12*i))


def quay_coach(k):
    """A touring coach of the sixties, 9.6 m, on its wheels at y = 0; its nose to z. The rear wheels have nothing under them."""
    cream, blue, dark = (G, rgb(232, 224, 200)), (G, rgb(60, 98, 134)), ink(24, 26, 28)
    L0, L1, w = -5.6, 4.0, 1.22
    prof = [(-w, .55), (-w-.02, 1.1), (-w, 1.55), (-w+.08, 2.45), (-w+.3, 2.8), (-w+.7, 2.92)]
    ring = np.array(prof+[(-x, y) for x, y in prof[::-1]])
    g = np.array([np.stack([ring[:, 0]*q, .5+(ring[:, 1]-.5)*(.93+.07*q), np.full(len(ring), a)+d*(ring[:, 1]-1)], 1)
                  for a, q, d in ((L0, .86, .1), (L0+.25, .96, 0), (L0+.6, 1., 0), (3.2, 1., 0), (3.75, .95, 0), (L1, .84, 0))])
    k.sheet(g[:, :3], blue)
    k.sheet(g[:, -3:], blue)
    k.sheet(g[:, 2:-2], cream)
    k.poly([tuple(p) for p in g[-1][::-1]], cream)
    k.poly([tuple(p) for p in g[0]], cream)
    k.poly([(-w, .55, L0+.2), (w, .55, L0+.2), (w, .55, 3.6), (-w, .55, 3.6)], dark)
    sky = [(-7, 0)]*4
    for q in (-1, 1):
        for i in range(7):
            a = L0+.75+i*1.25
            p = [(q*(w+.005), 1.62, a), (q*(w+.005), 1.62, a+1.12), (q*(w-.066), 2.4, a+1.1), (q*(w-.066), 2.4, a+.03)]
            k.poly(p if q < 0 else p[::-1], 'glass', uv=sky)
        k.box(min(q*w, q*(w+.03)), 1.5, L0+.3, max(q*w, q*(w+.03)), 1.56, 3.6, 'chrome')
        for a in (-3.1, 2.3):
            for f in (0, 180):
                with k.at(q*(w-.13), .48, a, f, 0, 90):
                    k.lathe([(.48, 0), (.46, .14), (.28, .14), (.28, .1), (0, .101)], 18 if k.fine else 8, ink(26, 26, 26), cap=False)
                    k.lathe([(.27, .103), (.1, .12), (0, .13)], 14 if k.fine else 7, 'chrome', cap=False)
        with k.at(q*.78, .95, L1, 0, 90):
            k.lathe([(.13, -.02), (.13, .04), (.1, .07), (0, .08)], 12 if k.fine else 6, ink(226, 230, 226))
        with k.at(q*.8, .9, L0+.05, 180, 90):
            k.lathe([(.07, -.02), (.07, .03), (0, .035)], 10, ink(170, 30, 26))
    k.poly([(-.92, 1.6, L1+.012), (.92, 1.6, L1+.012), (.84, 2.42, L1+.012), (-.84, 2.42, L1+.012)], 'glass', uv=sky)
    k.box(-.02, 1.6, L1, .02, 2.42, L1+.03, cream)
    k.box(-1.1, .52, L1, 1.1, .66, L1+.1, 'chrome')
    k.poly([(.75, 1.7, L0+.06), (-.75, 1.7, L0+.06), (-.7, 2.4, L0+.13), (.7, 2.4, L0+.13)], 'glass', uv=sky)
    for q in (-1, 1):                                       # chocks under the front wheels
        for a, t in ((2.75, 0), (1.85, 180)):
            with k.at(q*(w-.13), 0, a, t):
                k.poly([(-.14, 0, .3), (.14, 0, .3), (.14, .24, 0), (-.14, .24, 0)], TIMBER)
                for x, o in ((-.14, 1), (.14, -1)):
                    k.poly([(x, 0, 0), (x, 0, .3), (x, .24, 0)][::o], TIMBER)


def sand_plinth(k):
    """Where a small statue stood: a pedestal, and a bag of sand of just its weight."""
    k.box(-.36, -.4, -.36, .36, .14, .36, STONE, 'd', bevel=.02)
    k.box(-.26, .14, -.26, .26, .98, .26, STONE, bevel=.02)
    k.sweep([(-.26, .26), (.26, .26), (.26, -.26), (-.26, -.26)], [(0, .9), (.03, .94), (.07, .97), (.09, 1.02), (.09, 1.08), (0, 1.1)], STONE)
    k.slab([(-.3, .3), (.3, .3), (.3, -.3), (-.3, -.3)], 1.1, STONE)
    k.lathe([(.13, 1.1), (.132, 1.104), (0, 1.105)], 14, ink(236, 232, 222))
    m = (C, rgb(196, 176, 134))
    k.lathe([(.05, 1.105), (.092, 1.12), (.1, 1.155), (.085, 1.205), (.05, 1.237), (.024, 1.251), (.036, 1.275), (.044, 1.293), (0, 1.275)], 14 if k.fine else 7, m, cap=False)
    k.lathe([(.027, 1.245), (.029, 1.255), (.027, 1.263)], 9, LEATHER, cap=False)
    r = Random(1)
    for i in range(5):
        k.lathe([(.012, 1.1), (0, 1.108)], 6, ink(214, 190, 140), (.16+.05*r.random(), 0, .1*r.random()-.05))


def stone_ball(k, r=.95):
    """A gate pier's ball from up the hill, but far larger; it came down the lane and stuck."""
    a, b = (28, 14) if k.fine else (12, 7)
    t, f = np.meshgrid(np.linspace(0, TAU, a+1), np.linspace(-math.pi/2, math.pi/2, b+1), indexing='ij')
    n = 1+.014*np.sin(t*5+f*3)*np.cos(f)+.01*np.sin(t*9-f*7)*np.cos(f)
    k.sheet(np.stack([r*n*np.cos(f)*np.cos(t), r+r*n*np.sin(f), -r*n*np.cos(f)*np.sin(t)], -1), ('sandstone', rgb(214, 208, 196)), around=True)
    q = np.random.default_rng(5)
    for i in range(10 if k.fine else 4):
        s = q.uniform(.03, .1)
        with k.at(q.uniform(-1, 1), 0, q.uniform(.6, 1.5), q.uniform(0, 90)):
            k.box(-s, -.02, -s*.7, s, s*.8, s*.7, ('sandstone', rgb(230, 224, 214)))


def booth(k):
    """A side show: canvas painted with crooked windows, a stage a step high, a tall narrow box on it with its doors ajar."""
    m, back, dark, pale = (C, rgb(196, 186, 160)), (C, rgb(170, 160, 140)), ink(34, 32, 34), ink(232, 226, 206)
    k.box(-2.3, -.4, -2., 2.3, .35, .1, 'planks', 'd')
    p = [(-2.3, .35, -1.9), (2.3, .35, -1.9), (2.55, 3.1, -1.9), (-2.05, 2.75, -1.9)]
    k.poly(p, m)
    k.poly([(x, y, z-.03) for x, y, z in p[::-1]], back)
    for s, x0, x1, h0, h1 in ((-1, -2.3, -2.5, 2.75, 2.9), (1, 2.3, 2.6, 3.1, 3.2)):
        p = [(x0, .35, -1.9), (x0*(.9 if s < 0 else 1.1), h0, -1.9), (x1, h1, 0), (x1, .35, 0)]
        k.poly(p[::s], m)
        k.poly(p[::-s], back)
    for q, tone in (([(-2., .5), (-1.1, .5), (-1.35, 1.9), (-1.75, 1.75)], dark), ([(-1.85, .8), (-1.35, .7), (-1.5, 1.5), (-1.72, 1.4)], pale), ([(1.1, .5), (2., .5), (2.25, 2.6), (1.55, 2.3)], dark),
                    ([(1.4, 1.3), (1.75, 1.15), (1.95, 2.1), (1.65, 2.05)], pale), ([(-.95, 2.2), (.9, 2.45), (.2, 2.72), (-.6, 2.6)], dark), ([(-.9, .4), (-.8, .4), (-.95, 2.2), (-1.02, 2.2)], dark),
                    ([(.8, .4), (.92, .4), (1.05, 2.4), (.95, 2.4)], dark)):
        k.poly([(x, y, -1.885 if tone == dark else -1.875) for x, y in q], tone)
    with k.at(.05, .35, -1.1, 3, 0, 1.5):                    # the box
        w, h, d = .34, 1.95, .5
        box = (W, rgb(60, 48, 44))
        for a in ((-w, 0, -d/2, -w+.03, h, d/2), (w-.03, 0, -d/2, w, h, d/2), (-w, 0, -d/2, w, h, -d/2+.03), (-w, h-.03, -d/2, w, h, d/2), (-w, 0, -d/2, w, .03, d/2)):
            k.box(*a, box)
        k.box(-w+.03, .03, -d/2+.03, w-.03, h-.03, -d/2+.035, ink(8, 8, 9))
        for s, a in ((-1, 52), (1, 34)):
            with k.at(s*w, 0, d/2, s*a):
                k.box(min(0, -s*w), .02, 0, max(0, -s*w), h, .025, box)
    k.lathe([(.2, .35), (.2, .85), (0, .851)], 12, ink(150, 40, 36), (-1.55, 0, -.6))
    with k.at(-1.55, .86, -.6, 30):
        hat(k, 'bowler', (C, BLACK))
    k.rail([(-2.3, .0, .6), (-.7, .0, .6)], .8, 'gilt', 1.6, 1, .02, .025)


def moon(k):
    """A shooting stand's prize piece: a plaster moon as big as a cart wheel in a hoop of bulbs, a firework rocket in one eye. It does not look pleased."""
    a, b = (32, 15) if k.fine else (14, 8)
    R = .78
    t, f = np.meshgrid(np.linspace(0, TAU, a+1), np.linspace(0, math.pi/2, b+1), indexing='ij')
    x, y = np.sin(f)*np.cos(t), np.sin(f)*np.sin(t)

    def bump(cx, cy, sx, sy, h):
        return h*np.exp(-((x-cx)/sx)**2-((y-cy)/sy)**2)
    r = 1+bump(0, -.02, .1, .2, .2)+bump(0, .33, .5, .06, .04)-bump(-.3, .16, .13, .07, .1)-bump(.3, .16, .12, .09, .12)+bump(.42, -.18, .17, .16, .07)+bump(-.42, -.18, .17, .16, .07)
    r = r-bump(0, -.44, .24, .04, .11)+bump(0, -.36, .2, .04, .035)+bump(0, -.53, .16, .04, .045)+bump(0, -.75, .14, .1, .05)
    with k.at(0, 1.35, 0):
        k.sheet(np.stack([R*x*r, R*y*r, R*.55*np.cos(f)*r], -1), ('stucco', rgb(248, 240, 214)), around=True, flip=True)
        brown = ink(70, 52, 44)                              # what the painter added: brows, one shut eye, a mouth turned down

        def line(p, w):
            q = [(u*R*1.02, v*R*1.02, R*.55*math.sqrt(max(0., 1-u*u-v*v))*1.02+z) for u, v, z in p]
            k.line(q, w, brown, .012, up=(0, 0, 1))
        line([(-.46, .3, .02), (-.3, .37, .03), (-.13, .31, .05)], .03)
        line([(.46, .37, .02), (.3, .42, .03), (.13, .33, .05)], .03)
        line([(-.44, .13, -.0), (-.3, .08, -.02), (-.17, .14, .03)], .024)
        line([(-.27, -.5, .0), (-.14, -.42, .01), (0, -.40, .02), (.14, -.42, .01), (.27, -.5, .0)], .034)
        for s in (-1, 1):
            line([(s*.17, -.1, .09), (s*.25, -.24, .06), (s*.3, -.36, .03)], .016)
        with k.at(0, 0, 0, 0, 90):
            k.lathe([(0, -.06), (R*1.02, -.06), (R*1.02, .0), (R*.98, .0)], a, OAK, cap=False)
            k.lathe([(R*1.02, -.05), (R*1.17, -.05), (R*1.17, .02), (R*1.02, .02)], a, (G, rgb(40, 52, 96)), cap=False)
        for i in range(16):
            u = TAU*i/16
            k.lathe([(.018, 0), (.026, .02), (.012, .045), (0, .048)], 6, ('lamp', rgb(255, 220, 150)), (R*1.095*math.cos(u), R*1.095*math.sin(u)-.02, .035))
        with k.at(.25, .14, .4, 24, 60):                      # the rocket: card tube, cone, stick
            k.lathe([(.05, .0), (.05, .3), (0, .301)], 12 if k.fine else 6, ink(190, 50, 42))
            k.lathe([(.051, .06), (.051, .12)], 12, ink(236, 190, 70), cap=False)
            k.bars([(.055, .1, 0)], [(.055, .95, 0)], .014, DEAL)
    for s in (-1, 1):
        k.bars([(s*.5, 0, -.35), (s*.5, 0, .3)], [(s*.42, .75, -.05), (s*.42, .75, 0)], .06, OAK)
    k.box(-.62, .0, -.1, .62, .08, .0, OAK)


def candle_basin(k, w=9., d=3.6):
    """A stone tank in the grass, long since dry; stumps of candles along its floor, one alight on the far ledge."""
    for a in ((-w/2-.4, -d/2-.4, w/2+.4, -d/2), (-w/2-.4, d/2, w/2+.4, d/2+.4), (-w/2-.4, -d/2, -w/2, d/2), (w/2, -d/2, w/2+.4, d/2)):
        k.box(a[0], -.6, a[1], a[2], .62, a[3], STONE, 'd', bevel=.03)
    k.box(-w/2, -.3, -d/2, w/2, .23, d/2, ('concrete', rgb(190, 196, 180)), 'd')      # over the grass it was dug into
    r = Random(3)
    for i in range(7 if k.fine else 3):
        flat(k, blot(r, r.uniform(-w*.4, w*.4), r.uniform(-1.2, 1.2), r.uniform(.3, .9), r.uniform(.2, .5)), .234+.001*i, ('soil', rgb(170, 170, 150)))
    wax = ink(238, 230, 206)
    for i, (x, h) in enumerate(((-4.1, .015), (-3.2, .05), (-2.1, .02), (-.6, .035), (1.1, .02), (2.6, .06))):
        with k.at(x, .23, .15*math.sin(i*2.)):
            candle(k, h, .014, False)
            k.lathe([(.03, 0), (.02, .004), (0, .005)], 7, wax)
    with k.at(w/2+.18, .62, .05):
        candle(k, .11, .014, True)
        k.lathe([(.034, 0), (.02, .006), (0, .008)], 7, wax)


def hurdle(k):
    """An athlete's, white; on its bar a glass, full."""
    white = (G, WHITE)
    for s in (-1, 1):
        k.box(s*.55-.02, -.05, -.02, s*.55+.02, 1.0, .02, white)
        k.box(s*.55-.02, 0, 0, s*.55+.02, .04, .6, white)
    k.box(-.6, .93, -.02, .6, 1.0, .02, white)
    for x in (-.4, 0, .4):
        k.box(x-.1, .932, .0205, x+.1, .998, .021, ink(30, 32, 34), 'b')
    with k.at(.2, 1.0, 0):
        tumbler(k, .2, .032, (ink(226, 196, 110), .8), stem=True)


def tennis(k):
    """A net and its posts, an umpire's chair, two folding ones. The lines are on the grass (nods.py). 13 m across."""
    for s in (-1, 1):
        k.lathe([(.06, -.2), (.05, 1.07), (0, 1.1)], 9, (G, rgb(44, 70, 54)), (s*5.5, 0, 0))
    x = np.linspace(-5.45, 5.45, 25 if k.fine else 9)
    y = 1.05-.14*(1-(x/5.45)**2)
    net = ink(40, 44, 42)
    k.bars(np.c_[x, np.full(len(x), .03), 0*x], np.c_[x, y, 0*x], .008, net)
    n = 5 if k.fine else 2
    for j in range(n):
        k.line(np.c_[x, .03+(y-.03)*(j+.5)/n, 0*x], .008, net)
    k.line(np.c_[x, y, 0*x], .012, MILK, .09)
    white = (G, WHITE)
    with k.at(6.3, 0, 0, -90):
        for s in (-.3, .3):
            k.bars([(s, 0, .35), (s, 0, -.35)], [(s, 1.7, .1), (s, 1.7, -.15)], .05, white)
        for i in range(5):
            k.box(-.3, .3+.3*i, .28-.045*i, .3, .33+.3*i, .34-.045*i, white)
        k.box(-.3, 1.5, -.25, .3, 1.54, .25, white)
        k.box(-.3, 1.54, -.27, .3, 2.1, -.23, white)
    for s, z in ((-1, 3.), (1, 4.2)):
        with k.at(s*7.4, 0, z, -s*90):
            chair(k, ink(226, 222, 206), 'fold')


def tripod(k):
    """A press camera of 1965 on legs, pointing at z."""
    k.bars([(.42*math.sin(a), 0, .42*math.cos(a)) for a in (0, 2.1, 4.2)], [(.03*math.sin(a), 1.2, .03*math.cos(a)) for a in (0, 2.1, 4.2)], .025, OAK)
    k.lathe([(.05, 1.18), (.05, 1.25), (0, 1.251)], 9, IRON)
    k.box(-.075, 1.25, -.035, .075, 1.35, .03, ink(24, 24, 26), bevel=.008)
    k.box(-.03, 1.35, -.03, .03, 1.38, .025, 'chrome')
    with k.at(0, 1.3, .03, 0, 90):
        k.lathe([(.035, 0), (.035, .06), (.042, .07), (.042, .1), (.034, .1), (0, .08)], 12 if k.fine else 6, ink(20, 20, 22), cap=False)


def wicker_legs(k):
    """A basket maker's order for a midsummer fair, a long way from done: two legs and feet of woven osier, 3.6 m; bundles, a bench, common baskets."""
    m, d = (W, rgb(206, 160, 98)), (W, rgb(168, 122, 70))
    n = 9 if k.fine else 7
    t = np.linspace(0, TAU, n+1)

    def limb(rows, turns):
        rows = np.array(rows, float)
        q = np.linspace(0, len(rows)-1, turns if k.fine else max(3, turns//5))
        g = np.array([np.interp(q, range(len(rows)), rows[:, i]) for i in range(5)]).T
        r = [np.stack([x+a*np.cos(t), np.full(n+1, y), z+b*np.sin(t)], 1) for x, y, z, a, b in g]
        for i in range(n):                                  # stakes
            k.line([p[i] for p in r], .03, d)
        for j, p in enumerate(r):                           # and what is woven through them
            c = g[j][:3]
            w = c+(p-c)*(1+.02*np.where((np.arange(n+1)+j) % 2, 1, -1)[:, None])
            w[-1] = w[0]
            k.tube(w, .024 if k.fine else .035, m, 3, closed=True)
    for s in (-1, 1):
        x = s*.72
        limb([(x, .28, 0, .3, .32), (x*1., 1.2, .03, .40, .42), (x, 1.75, .06, .34, .36), (x*.98, 2.4, .02, .48, .48), (x*.92, 3.2+.35*(s > 0), 0, .56, .56)], 9)
        limb([(x, .02, .2, .32, .58), (x, .16, .2, .32, .58), (x, .3, .1, .3, .44)], 3)
    k.bars([(-1.9, 0, -.7), (1.9, 0, -.7), (-1.9, 0, .5)], [(-1., 2.7, 0), (1., 2.7, 0), (-1., 2.4, 0)], .07, TIMBER)
    for i in range(3):
        with k.at(2.5+.1*i, .12+.22*(i % 2), -1.2+.32*i, 90):
            k.tube([(-1., 0, 0), (0, .02, 0), (1.1, 0, 0)], [.08, .13, .06], d, 6)
    k.box(-2.9, .4, .2, -1.9, .45, .6, TIMBER)
    for x in (-2.8, -2.):
        k.box(x-.04, 0, .25, x+.04, .4, .55, TIMBER)
    for x, y, z, r in ((-2.6, .45, .4, .16), (-2.9, 0, 1., .22)):
        with k.at(x, y, z):
            basket(k, r, r*.95)
    with k.at(-1.7, 0, .9, 32, -14):
        ladder(k, 2.7)


def wash_stand(k):
    """An institution's wash stand of marble and pipes, torn out of a floor and lying where it landed."""
    with k.at(0, .42, 0, 8, 12, 24):
        k.box(-.75, -.5, -.38, .75, .42, .38, STONE, bevel=.03)
        k.box(-.85, .42, -.46, .85, .52, .46, STONE, bevel=.02)
        for x in (-.36, .36):
            k.lathe([(.22, .521), (.18, .5), (0, .49)], 14 if k.fine else 7, ink(206, 208, 204), (x, 0, 0), cap=False)
        k.box(-.85, .52, -.46, .85, .95, -.38, STONE, bevel=.015)
        for x in np.linspace(-.6, .6, 6):
            k.tube([(x, .62, -.38), (x, .64, -.24), (x, .59, -.22)], .012, 'chrome', 5)
            k.lathe([(.024, .7), (.02, .73), (0, .74)], 6, 'chrome', (x, 0, -.35))
        for x, z, l in ((-.5, 0, .5), (-.2, .15, .28), (.25, -.1, .62), (.55, .1, .35)):
            k.tube([(x, -.5, z), (x+.02, -.5-l*.6, z), (x+.12, -.5-l, z+.05)], .03, 'rust', 7)
        for x in (-.6, .6):
            k.box(x-.13, -.6, -.13, x+.13, -.48, .13, 'concrete', bevel=.02)
    r = Random(3)
    for i in range(12 if k.fine else 4):
        s = r.uniform(.03, .1)
        with k.at(r.uniform(-1.4, 1.4), 0, r.uniform(-1.1, .9), r.uniform(0, 90)):
            k.box(-s, 0, -s*.6, s, s*.5, s*.6, ('concrete', STONE)[i % 2])
    for i in range(7):                                      # bars and glass of the window it went through
        with k.at(r.uniform(-1.3, 1.3), .01, r.uniform(-1.6, -.8), r.uniform(0, 180)):
            if i % 2:
                k.bars([(-.3, .01, 0)], [(.3, .02, .02)], .012, IRON)
            else:
                k.poly([(0, .006, 0), (.09, .006, .02), (.05, .006, -.08)], ink(196, 210, 210))


def broken_grille(k):
    """On a wall (z = 0): a barred window, its middle gone."""
    k.box(-.8, -.05, 0, .8, 0, .1, SAND, 'b')
    k.box(-.7, 0, .0, .7, 1.7, .012, ink(12, 13, 15), 'b')
    for a in ((-.78, 0, .0, -.7, 1.7, .08), (.7, 0, 0, .78, 1.7, .08), (-.78, 1.7, 0, .78, 1.78, .08)):
        k.box(*a, (G, rgb(206, 204, 190)), 'b')
    for i in range(9):
        x = -.64+.16*i
        if 2 <= i <= 6:
            b, o = (.28 if i in (3, 4, 5) else .5), (.05 if i > 4 else -.05)
            k.bars([(x, 0, .07), (x, 1.7, .07)], [(x+o, b, .16), (x+o*.8, 1.7-b*.7, .15)], .02, IRON)
        else:
            k.bars([(x, 0, .07)], [(x, 1.7, .07)], .02, IRON)
    for x, y in ((-.62, .1), (.6, 1.5), (-.5, 1.6), (.52, .2)):
        k.poly([(x, y, .02), (x+(.16 if x < 0 else -.16), y+.02, .02), (x, y+(.2 if y < 1 else -.2), .02)][::1 if (x < 0) == (y < 1) else -1], ink(170, 186, 190))


def lavatory(k):
    """A pan and its cistern put out for the skip, a pair of plimsolls side by side before it."""
    w, n = ink(228, 226, 216), 18 if k.fine else 9
    k.lathe([(.11, 0), (.1, .06), (.075, .16), (.1, .26), (.17, .34), (.2, .4), (.165, .4), (.11, .3), (.05, .26), (0, .255)], n, w, (0, 0, .05), cap=False)
    k.box(-.09, 0, -.24, .09, .34, -.08, w, bevel=.03)
    k.lathe([(.205, .4), (.205, .42), (.13, .42), (.13, .4)], n, ink(40, 34, 30), (0, 0, .05), cap=False)
    with k.at(0, 0, -.42, 0, -6):
        k.box(-.24, 0, -.08, .24, .36, .1, w, bevel=.02)
        k.tube([(.18, .36, .02), (.2, .44, .02), (.28, .2, .08)], .006, 'chrome', 4)
    with k.at(.02, 0, .62, 176):
        shoes(k, 'trainer', ink(206, 200, 184), .062, 5)
    r = Random(2)
    for i in range(3):
        with k.at(-.5+.1*i, 0, -.2+.3*i, r.uniform(0, 90)):
            k.box(-.08, 0, -.05, .08, .035, .05, 'metro')


def case_glow(k):
    """A black case, unlocked, a hand's breadth open."""
    m, light = ink(20, 20, 22), ('lamp', rgb(255, 196, 96))
    k.box(-.21, 0, -.15, .21, .07, .15, m, 'u')
    k.box(-.195, .02, -.135, .195, .066, .135, light, 'dlrfb')
    with k.at(0, .072, -.15, 0, -14):
        k.box(-.21, 0, 0, .21, .035, .3, m, 'd')
        k.poly([(-.2, -.001, .01), (.2, -.001, .01), (.2, -.001, .29), (-.2, -.001, .29)], light)
    k.tube([(-.05, .035, .15), (-.045, .035, .185), (.045, .035, .185), (.05, .035, .15)], .008, m, 5)
    for s in (-1, 1):
        k.box(s*.13-.015, .03, .15, s*.13+.015, .06, .156, 'gilt', 'b')


def poster_column(k):
    """The town's bills are pasted on it. A door in it stands ajar: stairs go down, and somebody has left a light on."""
    green, R, y1 = (G, rgb(64, 78, 66)), .82, 3.0
    n = 26 if k.fine else 12
    a0, a1 = math.radians(66), math.radians(114)
    t = np.linspace(a1, TAU+a0, n+1)

    def tube(rows, m, flip=False, q=t, uv=None):
        k.sheet(np.array([np.stack([r*np.cos(q), np.full(len(q), y), r*np.sin(q)], 1) for r, y in rows]), m, flip=flip, uv=uv)
    tube([(R, .35), (R, y1)], green)
    for i in range(6):                                      # bills
        q = np.linspace(math.radians(130+44*i), math.radians(166+44*i), 5)
        lo, hi = ((.95, 1.95), (1.1, 2.3), (.9, 2.1))[i % 3]
        tube([(R+.006, lo), (R+.006, hi)], 'poster', q=q, uv=[[(i+.99-.98*j/4, v) for j in range(5)] for v in (0., 1.)])
    tube([(R*1.12, -.3), (R*1.12, .3)], 'granite')
    tube([(R*1.12, .3), (R, .36)], 'granite')
    k.lathe([(0, y1), (R*1.02, y1)], 12, IRON, cap=False)
    k.lathe([(R*1.02, y1), (R*1.16, y1+.08), (R*1.16, y1+.2), (R*1.0, y1+.26), (R*.86, y1+.55), (R*.4, y1+.85), (.1, y1+.95), (.08, y1+1.15), (0, y1+1.3)], 26 if k.fine else 12, (G, rgb(44, 56, 48)), cap=False)
    x0, x1, z = R*math.cos(a1), R*math.cos(a0), R*math.sin(a0)
    k.box(x0-.02, 2.35, z-.06, x1+.02, y1, z+.02, green)
    tube([(R-.03, -.1), (R-.03, y1)], ink(120, 112, 92), flip=True)
    for i in range(5):                                      # the first steps of the stair, into the dark
        k.box(x0+.02, -.12, z-.2-.2*i, x1-.02, .26-.09*i, z-.2*i, ('concrete', rgb(230, 214, 180)), 'd')
    k.box(x0, -.1, -.4, x1, .1, -.36, ink(12, 11, 10))
    k.tube([(.4, .0, -.1), (.4, 2.3, -.1)], .03, IRON, 7)
    k.lathe([(.04, 0), (.06, .05), (.03, .1)], 8, ('lamp', rgb(255, 206, 130)), (.25, 1.3, -.5), cap=False)
    with k.at(x0+.01, .3, z, -62):                          # the door
        k.box(0, 0, -.03, x1-x0-.02, 2.05, .01, (G, rgb(58, 70, 60)))
        k.box(x1-x0-.14, .9, .01, x1-x0-.08, 1.02, .05, 'gilt')


def cat_shoes(k):
    """In a doorway (its wall at z = 0): polished black toes in the dark, a cat that knows them."""
    for s in (-1, 1):
        a, b = sorted((s*.5, s*.64))
        k.box(a, -.2, 0, b, 2.35, .42, SAND, 'b', bevel=.02)
    k.box(-.68, 2.35, 0, .68, 2.56, .46, SAND, 'b', bevel=.02)
    k.box(-.5, 0, 0, .5, 2.35, .012, ink(12, 11, 12), 'b')
    k.box(-.5, -.1, 0, .5, .1, .5, SAND, 'b')
    with k.at(.06, .1, .14, 4):
        shoes(k, 'man', ink(16, 15, 16), .06, 7, 1.05)
    with k.at(-.2, .1, .36, 24):
        cat(k, ink(96, 84, 72), look=-40)


def bell_pit(k):
    """A bell 1.7 m high, half out of its clay: the mould knocked away on one side, fire brick round it, sheer legs, a hammer."""
    clay, bronze = ('soil', rgb(255, 214, 180)), ('copper', rgb(255, 214, 160))
    n = 30 if k.fine else 12
    k.box(-2.1, -.4, -2.1, 2.1, .02, 2.1, ('soil', rgb(230, 210, 190)), 'd')
    c = 18 if k.fine else 7
    for i in range(c):
        a = TAU*i/c
        if not 1.0 < a < 2.0:
            with k.at(1.75*math.cos(a), 0, 1.75*math.sin(a), -math.degrees(a)):
                k.box(-.16, -.2, -.3, .16, .42+.12*math.sin(i*2.3), .3, 'brick_red', 'd')
    prof = [(.95, .15), (.97, .2), (.93, .32), (.78, .62), (.66, 1.), (.6, 1.4), (.55, 1.62), (.4, 1.76), (.12, 1.8)]
    k.lathe(prof, n, bronze)
    for y in (.42, .5, 1.45, 1.52):
        r = np.interp(y, [p[1] for p in prof], [p[0] for p in prof])
        k.lathe([(r, y-.012), (r+.018, y), (r-.004, y+.014)], n, bronze, cap=False)
    a = np.linspace(math.radians(120), math.radians(400), n+1)       # what is left of the mould
    q = np.random.default_rng(1)
    rows = [(r+.17+.02*q.standard_normal(n+1), np.full(n+1, y)+(.09*np.sin(a*7)+.06*q.standard_normal(n+1) if y > 1.2 else 0)) for r, y in ((.98, 0), (.96, .3), (.8, .7), (.67, 1.15), (.63, 1.5))]
    g = np.array([np.stack([r*np.cos(a), y, r*np.sin(a)], 1) for r, y in rows])
    h = g*(.93, 1, .93)
    k.sheet(g, clay)
    k.sheet(h, clay, flip=True)
    for e in (np.array([g[:, 0], h[:, 0]]), np.array([g[:, -1], h[:, -1]]), np.array([g[-1], h[-1]])):
        k.sheet(e, clay, two=True)
    for i in range(16 if k.fine else 5):
        s = q.uniform(.06, .16)
        with k.at(q.uniform(-.9, .9), 0, q.uniform(1.1, 1.9), q.uniform(0, 90), q.uniform(-20, 20)):
            k.box(-s, 0, -s*.8, s, s*.7, s*.7, clay)
    legs = [(-1.6, -1.4), (1.6, -1.4), (0, 1.95)]
    k.bars([(x, 0, z) for x, z in legs], [(x*.06, 4.1, z*.06) for x, z in legs], .15, TIMBER)
    k.line([(0, 4., 0), (0, 2.1, 0)], .05, (C, rgb(190, 168, 120)))
    k.tube([(-.18, 1.8, 0), (-.16, 2.02, 0), (0, 2.1, 0), (.16, 2.02, 0), (.18, 1.8, 0)], .05, bronze, 7)
    with k.at(1.5, 0, 1.75, 40):
        k.box(-.03, .0, -.03, .03, .8, .03, OAK)
        k.box(-.14, .0, -.06, .14, .12, .06, 'steel')


def drowned_halt(k, bed=((-46., -3.4), (10., -6.)), long=8.):
    """A platform with a bench and a lamp in the water, 1 m clear of it; y = 0 is its top. A single line runs along x before it, on the
    ground as bed says: (x, y) from the shore outwards."""
    green, half = (G, rgb(40, 60, 52)), long/2
    k.box(-half, -5., -1.3, half, 0, 1.1, ('concrete', rgb(214, 210, 200)), 'd')
    k.box(-half-.08, -.14, 1.0, half+.08, .02, 1.22, SAND)
    x = -half+.7
    k.tube([(x, 0, -.9), (x, 2.9, -.9)], .045, green, 8)
    k.lathe([(.06, 2.9), (.2, 3.0), (.22, 3.04), (.05, 3.16), (0, 3.2)], 12 if k.fine else 6, green, (x, 0, -.9), cap=False)
    k.lathe([(.06, 2.86), (.09, 2.95), (.06, 3.0)], 8, ('lamp', rgb(255, 220, 150)), (x, 0, -.9), cap=False)
    with k.at(half-1.5, 0, -.9):                             # a board that has lost its name to salt
        k.box(-.75, 1.7, -.03, .95, 2.2, .03, (G, rgb(226, 222, 206)), bevel=.01)
        k.boxes([(-.6+.3*i, 1.86, .03, -.42+.3*i, 2.03, .032) for i in range(5)], ink(196, 194, 184), 'b')
        for x in (-.6, .8):
            k.tube([(x, 0, 0), (x, 1.75, 0)], .04, green, 7)
    with k.at(-.4, 0, -.75):
        seat(k)
    with k.at(.95, 0, -.6, 10):
        lying(k, .44, .3, .13, m=ink(120, 84, 54))
    p = np.array(bed, float)
    for z in (1.75, 3.2):
        k.line([(x, y+.14, z) for x, y in p], .07, 'rust', .13)
    n = 1.5 if k.fine else 6.
    for x in np.arange(p[0, 0], p[-1, 0], n):
        y = float(np.interp(x, p[:, 0], p[:, 1]))
        k.box(x-.13, y-.1, 1.2, x+.13, y+.08, 3.75, TIMBER)

__all__ = [n for n in dir() if not n.startswith('_')]
assert ball and bucket
