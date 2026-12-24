"""Two plots behind the public house on Northfield Green (quests/errands.quest, "Beans").

Mr Stock's: runner beans on canes, leeks, one tent of sweet peas behind a string, a strip that has been nobody's for years, a butt under the
downpipe, a shed. Mr Vine's: cabbages, onions, peas, two microphones. A paling between them that is not quite straight.

lay() puts them down in a frame of their own: a runs along the wall of the house, b away from it, blocks. at() gives a place of that frame in
blocks of the level, for the quest. Models: units of a 1024th of a block, 434 to the metre; x along the wall, z away from it.
"""
import math
from random import Random

import numpy as np

import bodies
import props
import trees
from buildings import rgb
from mesh import Mesh

S = 1024.
WALL, TURN = (213., 417.17), 11.5              # the house's corner on the plan, how its wall is turned
LEVEL = (-180., 488.)                          # the plan's corner in the level: city_data.h, kX and kZ
LONG = 1480.                                   # a row: 3.4 metres
PLAIN, CREOSOTE, GREY = 0xFFFFFFFF, rgb(120, 84, 58), rgb(96, 98, 100)          # leaves, too, take a thing's colour


def uv(a, b):
    c, s = math.cos(math.radians(TURN)), math.sin(math.radians(TURN))
    return WALL[0]+a*c+b*s, WALL[1]+a*s-b*c


def at(a, b):
    u, v = uv(a, b)
    return u+LEVEL[0], v+LEVEL[1]


# ---------------------------------------------------------------------------------------------------- pieces
def card(m, p, w, h, turn, cell='oval', lean=0., material='leaves', ao=1., n=None):
    """A leaf or a tuft: its foot at p, leaning over by `lean`."""
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    a, up = np.array([c, 0, s])*w/2, np.array([-s*math.sin(lean), math.cos(lean), c*math.sin(lean)])*h
    o = np.asarray(p, float)
    q = [o-a, o+a, o+a+up, o-a+up]
    u0, v0, u1, v1 = trees.CELLS[cell] if material == 'leaves' else (0, 0, 1, 1)
    t = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
    m.poly(q, material, ao, uv=t, n=n)
    m.poly(q[::-1], material, ao, uv=t[::-1], n=n)


def soil(m, wide=250., long_=LONG, high=70., ridges=3, fine=True):
    """Dug ground, a little higher than the grass, in ridges; it goes down far enough for a slope."""
    z = long_/2
    top = [(-wide, -90.), (-wide+34, high*.45)]
    n = ridges*4 if fine else 2
    for i in range(n+1):
        x = -wide+60+(2*wide-120)*i/n
        top.append((x, high*(.62+.38*math.cos(math.tau*ridges*i/n+math.pi)) if fine else high*.8))
    top += [(wide-34, high*.45), (wide, -90.)]
    for (x0, y0), (x1, y1) in zip(top, top[1:]):
        m.poly([(x0, y0, z), (x1, y1, z), (x1, y1, -z), (x0, y0, -z)], 'soil')
    for s in (1, -1):
        q = [(x, y, s*z) for x, y in top]
        m.poly(q[::-1] if s > 0 else q, 'soil', .9)


# ---------------------------------------------------------------------------------------------------- what grows
def beans(fine):
    """Runner beans: canes in pairs, crossed and tied under a ridge pole, green to the top."""
    m, r = Mesh(), Random(11)
    soil(m, 250, ridges=2, fine=fine)
    pairs = 8
    for i in range(pairs):
        z = -LONG/2+90+(LONG-180)*i/(pairs-1)
        for s in (-1, 1):
            m.tube([(s*170, 20, z+r.uniform(-14, 14)), (-s*44, 940+r.uniform(-20, 50), z+r.uniform(-10, 10))], 7, 'planks', 5 if fine else 3)
    m.tube([(0, 812, -LONG/2+30), (4, 822, 0), (0, 814, LONG/2-30)], 8, 'planks', 5 if fine else 3)
    n = 190 if fine else 44
    for i in range(n):
        s, t = r.choice((-1, 1)), r.random()**.8
        z = -LONG/2+90+(LONG-180)*(r.randrange(pairs)+r.gauss(0, .22))/(pairs-1)
        x = s*(170-126*t/.88)+r.uniform(-34, 34)
        w = r.uniform(150, 230)*(1.55 if not fine else 1.)
        card(m, (x, 60+760*t, z), w, w*.9, 90+r.uniform(-60, 60), r.choice(('lobed', 'oval')), s*r.uniform(-.2, .7), ao=.62+.38*t, n=(s*.75, .6, 0))
    for i in range(30 if fine else 0):                      # scarlet, and the odd white one
        s, t = r.choice((-1, 1)), r.uniform(.3, 1.)
        z = r.uniform(-LONG/2+90, LONG/2-90)
        x = s*(200-126*t/.88)
        c = (x, 70+760*t, z)
        m.tube([c, (c[0]+s*20, c[1]+46, c[2])], (13, 5), 'plastic' if i % 5 else 'paintline', 4)
    return m


def leeks(fine):
    """Three rows for the show, blanched in brown paper."""
    m, r = Mesh(), Random(12)
    soil(m, 270, ridges=3, fine=fine)
    for k in (-1, 0, 1):
        for i in range(9 if fine else 5):
            z = -LONG/2+100+(LONG-200)*i/(8 if fine else 4)+r.uniform(-18, 18)
            x = k*140+r.uniform(-10, 10)
            m.lathe([(21, 40), (20, 150)], 7 if fine else 4, 'paintline', (x, 0, z), cap=False)
            for j in range(4 if fine else 2):
                card(m, (x, 135, z), 78, r.uniform(230, 300), 180*j/4+r.uniform(-12, 12), 'oval', r.uniform(.25, .6)*(1 if j % 2 else -1), ao=.8, n=(0, .9, .4))
    return m


def cabbages(fine):
    m, r = Mesh(), Random(13)
    soil(m, 280, ridges=2, fine=fine)
    for k in (-1, 1):
        for i in range(5):
            z, x = -LONG/2+150+(LONG-300)*i/4+r.uniform(-20, 20), k*130+r.uniform(-12, 12)
            g = r.uniform(.85, 1.15)
            m.lathe([(20, 40), (74*g, 88), (86*g, 130), (62*g, 178), (0, 196)], 9 if fine else 5, 'ivy', (x, 0, z), ao=.9)
            for j in range(8 if fine else 4):
                card(m, (x, 58, z), 190*g, 190*g, 360*j/8+r.uniform(-12, 12), 'lobed', .95+r.uniform(-.2, .2), ao=.75, n=(0, .95, .3))
    return m


def onions(fine):
    """The tops are bent over: they are nearly ready."""
    m, r = Mesh(), Random(14)
    soil(m, 270, ridges=3, fine=fine)
    for k in (-1, 0, 1):
        for i in range(10 if fine else 5):
            z, x = -LONG/2+90+(LONG-180)*i/(9 if fine else 4)+r.uniform(-14, 14), k*140+r.uniform(-10, 10)
            m.lathe([(10, 46), (34, 66), (36, 82), (12, 108)], 8 if fine else 4, 'teak', (x, 0, z), cap=False)
            for j in range(3 if fine else 1):
                card(m, (x, 100, z), 60, 210, r.uniform(0, 360), 'oval', r.uniform(.8, 1.35), ao=.85, n=(0, 1, 0))
    return m


def sweet_peas(fine):
    """A tent of six canes, more flower than leaf; a slate with nothing on it that one could read from here."""
    m, r = Mesh(), Random(15)
    m.lathe([(330, -90), (318, 34), (240, 66), (0, 84)], 18 if fine else 9, 'soil')
    for k in range(6):
        a = math.tau*k/6
        m.tube([(200*math.cos(a), 40, 200*math.sin(a)), (-26*math.cos(a), 930, -26*math.sin(a))], 7, 'planks', 5 if fine else 3)
    m.lathe([(30, 820), (34, 834), (30, 848)], 8, 'fabric', cap=False)
    for i in range(110 if fine else 30):
        t, a = r.random()**.75, r.random()*math.tau
        d = 205*(1-t)+26+r.uniform(-16, 26)
        w = r.uniform(110, 170)*(1. if fine else 1.6)
        flower = r.random() < .3+.35*t
        card(m, (d*math.cos(a), 70+700*t, d*math.sin(a)), w, w, math.degrees(a)+90+r.uniform(-40, 40), 'small', r.uniform(-.2, .4), 'flowers' if flower else 'leaves', .7+.3*t, (math.cos(a)*.8, .55, math.sin(a)*.8))
    m.box(-46, 30, 292, 46, 176, 304, 'slate', bevel=3 if fine else 0)
    return m


def idle(fine):
    """Nobody has dug here since Harold."""
    m, r = Mesh(), Random(16)
    soil(m, 250, high=52, ridges=2, fine=False)
    for i in range(46 if fine else 16):
        card(m, (r.uniform(-210, 210), 30, r.uniform(-LONG/2+50, LONG/2-50)), r.uniform(90, 200), r.uniform(70, 220), r.uniform(0, 180), r.choice(('oval', 'small', 'lobed')), r.uniform(-.6, .6), ao=.8, n=(0, 1, 0))
    m.tube([(120, 20, -300), (150, 520, -330)], 9, 'planks', 5)
    return m


def seedlings(fine):
    """The same strip when it is Lara's: dug, a line of string, things two inches high."""
    m, r = Mesh(), Random(17)
    soil(m, 256, high=74, ridges=3, fine=fine)
    for k in (-1, 0, 1):
        for i in range(12 if fine else 6):
            z = -LONG/2+80+(LONG-160)*i/(11 if fine else 5)
            for j in (0, 90):
                card(m, (k*132+r.uniform(-8, 8), 66, z), 62, 70, j+r.uniform(-20, 20), 'small', 0, n=(0, 1, 0))
    for z in (-LONG/2+40, LONG/2-40):
        m.tube([(0, 0, z), (0, 210, z)], 10, 'planks', 5)
    m.tube([(0, 170, -LONG/2+40), (0, 160, 0), (0, 170, LONG/2-40)], 2.4, 'paintline', 3)
    m.box(-88, 210, LONG/2-48, 88, 318, LONG/2-34, 'planks', bevel=4 if fine else 0)
    return m


# ---------------------------------------------------------------------------------------------------- what stands there
def string(fine):
    """Mind the string."""
    m = Mesh()
    for z in (-620, 0, 620):
        m.tube([(0, -60, z), (0, 180, z)], 9, 'planks', 5)
    m.tube([(0, 158, -620), (0, 146, -310), (0, 158, 0), (0, 146, 310), (0, 158, 620)], 2.6, 'paintline', 3)
    return m


def paling(fine):
    """Split chestnut on two wires, a block long. One pale hangs."""
    m, r = Mesh(), Random(18)
    n = 15 if fine else 8
    for i in range(n):
        x = -512+1024*(i+.5)/n
        h, w, lean = r.uniform(360, 410), 16 if fine else 22, r.uniform(-14, 14)+(70 if i == n//2 else 0)
        q = [(x-w, 26), (x+w, 26), (x+w+lean, h), (x+lean, h+34), (x-w+lean, h)]
        for s in (1, -1):
            p = [(a, b, s*7.) for a, b in q]
            m.poly(p if s > 0 else p[::-1], 'planks', .95)
    for y in (112, 300):
        m.tube([(-512, y, 0), (0, y-6, 9), (512, y, 0)], 4, 'rust', 3)
    for x in (-505, 505):
        m.lathe([(30, -90), (28, 430), (6, 470)], 7 if fine else 4, 'planks', (x, 0, 0))
    return m


def shed(fine):
    """Two metres by one and a half, tarred felt, a door that is shut with a bent nail."""
    m = Mesh()
    w, d, e, top = 435, 325, 790, 985
    for s in (1, -1):
        q = [(-w, -120, s*d), (w, -120, s*d), (w, e, s*d), (-w, e, s*d)]
        m.poly(q if s > 0 else q[::-1], 'boards')
        q = [(s*w, -120, d), (s*w, -120, -d), (s*w, e, -d), (s*w, top, 0), (s*w, e, d)]
        m.poly(q if s > 0 else q[::-1], 'boards')
        a, b = d+52, e-32
        roof = [(-w-46, b, s*a), (w+46, b, s*a), (w+46, top+14, 0), (-w-46, top+14, 0)]
        m.poly(roof if s > 0 else roof[::-1], 'felt')
        under = [(x, y-22, z) for x, y, z in roof]
        m.poly(under[::-1] if s > 0 else under, 'planks', .6)
        for x in (-w-46, w+46):                             # the barge boards
            m.tube([(x, b-10, s*a), (x, top+2, 0)], 15, 'planks', 4)
    for x in (-w, w):
        for z in (-d, d):
            m.box(x-20, -120, z-20, x+20, e, z+20, 'planks')
    m.box(-240, 10, d, 60, 716, d+20, 'planks', 'b', bevel=5 if fine else 0)
    for y in (150, 560):
        m.box(-232, y, d+20, 52, y+58, d+34, 'planks', 'b', bevel=4 if fine else 0)
    m.box(130, 420, d, 350, 640, d+12, 'rubber', 'b')
    for q in ((118, 408, 362, 424), (118, 636, 362, 652), (118, 408, 134, 652), (346, 408, 362, 652), (232, 424, 246, 636)):
        m.box(q[0], q[1], d, q[2], q[3], d+22, 'planks', 'b')
    if fine:
        m.tube([(66, 372, d+8), (66, 372, d+44), (30, 352, d+46)], 5, 'metal', 5)
        m.tube([(400, 0, d+90), (396, 560, d+34)], 11, 'planks', 6)         # the spade
        m.box(364, -20, d+74, 436, 180, d+88, 'steel', bevel=4)
        m.box(352, 552, d+24, 440, 574, d+42, 'planks', bevel=4)
    return m


def butt(fine):
    """A barrel on bricks, black hoops, a lid, a brass tap: it is under the downpipe."""
    m = Mesh()
    n = 18 if fine else 9
    for x in (-86, 86):
        for z in (-86, 86):
            m.box(x-58, -80, z-40, x+58, 66, z+40, 'brick_dark')
    m.lathe([(128, 66), (150, 190), (156, 280), (150, 372), (130, 492)], n, 'planks', cap=False)
    for r, y in ((139, 118), (153, 214), (153, 344), (138, 444)):
        m.lathe([(r, y), (r+5, y+4), (r+5, y+26), (r, y+30)], n, 'rust', cap=False)
    m.lathe([(142, 492), (142, 512), (0, 516)], n, 'planks')
    m.box(-22, 512, -22, 22, 536, 22, 'planks')
    m.tube([(0, 132, 136), (0, 132, 192), (0, 104, 200)], 11, 'gilt', 6)
    m.tube([(0, 146, 172), (0, 172, 172)], 6, 'gilt', 5)
    m.tube([(0, 1500, -230), (0, 640, -230), (0, 560, -120), (0, 520, -40)], 24, 'rubber', 8 if fine else 5)
    return m


def compost(fine):
    m, r = Mesh(), Random(19)
    for y in (30, 130, 230, 330):
        for z in (-280, 280):
            m.box(-290, y, z-12, 290, y+72, z+12, 'planks', bevel=4 if fine else 0)
        for x in (-290, 290):
            m.box(x-12, y, -280, x+12, y+72, 280, 'planks', bevel=4 if fine else 0)
    for x in (-262, 262):
        for z in (-252, 252):
            m.box(x-24, -100, z-24, x+24, 440, z+24, 'planks')
    m.poly([(-270, 300, 260), (270, 316, 260), (270, 350, -260), (-270, 330, -260)], 'soil')
    for i in range(26 if fine else 8):
        card(m, (r.uniform(-230, 230), 318, r.uniform(-220, 220)), r.uniform(120, 220), r.uniform(60, 150), r.uniform(0, 180), 'bough' if i % 3 else 'lobed', r.uniform(.8, 1.4), ao=.8, n=(0, 1, 0))
    return m


def can(fine):
    """Two gallons, zinc, a long spout with a rose."""
    m = Mesh()
    n = 16 if fine else 8
    m.lathe([(52, 0), (56, 4), (56, 116), (50, 126)], n, 'metal', cap=False)
    m.lathe([(50, 118), (0, 118.5)], n, 'water')
    m.poly([(50*math.cos(a), 126, 50*math.sin(a)) for a in np.linspace(math.pi*1.5, math.pi*.5, 9)], 'metal')
    m.tube([(48, 22, 0), (110, 66, 0), (176, 148, 0)], (17, 13, 9), 'metal', 7)
    m.tube([(172, 144, 0), (194, 166, 0)], (10, 27), 'metal', 9)
    m.tube([(-50, 26, 0), (-92, 66, 0), (-84, 134, 0), (-40, 172, 0), (18, 166, 0), (44, 126, 0)], 6, 'metal', 6)
    m.tube([(54, 112, 0), (130, 100, 0)], 4, 'metal', 4)
    return m


def storm_lamp(fine):
    """It is put down on the ground beside whoever has come at night."""
    m = Mesh()
    n = 14 if fine else 7
    m.lathe([(40, 0), (43, 5), (43, 26), (28, 38), (20, 42)], n, 'steel', cap=False)
    m.lathe([(20, 42), (31, 58), (33, 78), (22, 104)], n, 'lamp', cap=False)
    m.lathe([(24, 104), (27, 110), (18, 124), (18, 136), (0, 142)], n, 'steel')
    for s in (-1, 1):
        m.tube([(s*40, 20, 0), (s*46, 66, 0), (s*30, 124, 0), (s*12, 130, 0)], 3.6, 'steel', 5)
    m.tube([(-44, 78, 0), (-50, 146, 0), (0, 178, 0), (50, 146, 0), (44, 78, 0)], 2.6, 'steel', 4)
    return m


def chair(fine):
    """From a kitchen; it has been carried here every fine day for years."""
    m = Mesh()
    b = 4 if fine else 0
    for x in (-78, 78):
        m.box(x-9, 0, 62, x+9, 192, 80, 'planks', bevel=b)
        m.tube([(x, 0, -82), (x, 192, -76), (x*1.02, 392, -104)], 10, 'planks', 5)
    m.box(-94, 190, -90, 94, 206, 92, 'planks', bevel=b)
    for y in (268, 330):
        m.box(-76, y, -96, 76, y+38, -84, 'planks', bevel=b)
    for z in (-79, 71):
        m.box(-74, 88, z-6, 74, 104, z+6, 'planks')
    return m


def microphone(fine):
    """On a stand, in a grey windshield, pointing down at something that grows."""
    m = Mesh()
    for k in range(3):
        a = math.tau*k/3+.4
        m.tube([(0, 90, 0), (110*math.cos(a), 4, 110*math.sin(a))], 5, 'rubber', 4)
    m.tube([(0, 80, 0), (0, 330, 0), (-96, 366, 0)], 5, 'rubber', 5)
    m.tube([(-74, 372, 0), (-112, 350, 0), (-172, 296, 0), (-190, 280, 0)], (10, 24, 25, 9), 'fabric', 9 if fine else 5)
    m.tube([(0, 200, 0), (24, 60, 20), (120, 8, 90), (300, 6, 210)], 3, 'rubber', 4)
    return m


def recorder(fine):
    """A tape machine on a crate, both reels half full."""
    m = Mesh()
    m.box(-120, 0, -96, 120, 190, 96, 'planks', bevel=5 if fine else 0)
    m.box(-104, 190, -72, 104, 236, 72, 'soot', bevel=5 if fine else 0)
    for x in (-50, 50):
        m.lathe([(42, 238), (42, 243), (0, 244)], 14 if fine else 7, 'chrome', (x, 0, -14))
        m.lathe([(27, 244), (27, 247), (0, 247.5)], 12 if fine else 6, 'rubber', (x, 0, -14))
    m.box(-60, 236, 40, 60, 246, 58, 'paintline')
    return m


def gravel(fine):
    """A piece of path, one block long; it lies a thumb's breadth above the grass."""
    m = Mesh()
    m.box(-514, -90, -185, 514, 16, 185, 'gravel', 'd')
    for z in (-196, 196):
        m.box(-514, -90, z-12, 514, 30, z+12, 'planks', 'd')
    return m


HALF = LONG/2
MODELS = {      # model, how far it is seen, its body
    'plot_beans': (beans, 90, bodies.fixed('leaves', bodies.box(-150, 0, -HALF, 150, 860, HALF))),
    'plot_leeks': (leeks, 60, bodies.fixed('earth', bodies.box(-250, 0, -HALF, 250, 66, HALF))),
    'plot_cabbages': (cabbages, 60, bodies.fixed('earth', bodies.box(-260, 0, -HALF, 260, 66, HALF))),
    'plot_onions': (onions, 60, bodies.fixed('earth', bodies.box(-250, 0, -HALF, 250, 66, HALF))),
    'plot_sweet_peas': (sweet_peas, 80, bodies.fixed('leaves', bodies.drum(215, 0, 800))),
    'plot_idle': (idle, 60, bodies.fixed('earth', bodies.box(-230, 0, -HALF, 230, 48, HALF))),
    'plot_seedlings': (seedlings, 60, None),
    'plot_string': (string, 40, None),
    'plot_paling': (paling, 80, bodies.fixed('wood', bodies.box(-512, 0, -24, 512, 420, 24))),
    'plot_shed': (shed, 120, bodies.fixed('wood', bodies.box(-440, 0, -330, 440, 970, 330))),
    'plot_butt': (butt, 80, bodies.fixed('wood', bodies.drum(160, 0, 520))),
    'plot_compost': (compost, 60, bodies.fixed('wood', bodies.box(-305, 0, -295, 305, 430, 295))),
    'plot_can': (can, 40, None), 'plot_lamp': (storm_lamp, 60, None),
    'plot_chair': (chair, 45, bodies.loose('wood', 5, bodies.box(-94, 0, -90, 94, 206, 92, .7), bodies.box(-80, 206, -110, 80, 392, -76, .3), flags=bodies.TOPPLES | bodies.FLOATS)),
    'plot_microphone': (microphone, 40, None),
    'plot_recorder': (recorder, 45, bodies.fixed('wood', bodies.box(-122, 0, -98, 122, 238, 98))),
    'plot_gravel': (gravel, 60, None),
}


def register(out):
    """Behind everything else, while the city grows, as nods.py does: the table of things keeps its order in every step of the build, and
    walks.py takes these names and bodies out of the file."""
    for n, (make, far, body) in MODELS.items():
        if n not in out.number:
            props.PROPS[n], bodies.TABLE[n] = (make, far, ('fixed', 0) if body else None), body
            out.number[n] = len(out.names)
            out.names.append(n)


# model, a, b, turned against the wall, colour
PLAN = [
    ('plot_shed', -.48, .52, 0, CREOSOTE), ('plot_butt', .36, .42, 0, PLAIN), ('plot_compost', 1.10, .46, 3, PLAIN),
    ('plot_beans', .38, 2.42, 0, PLAIN), ('plot_beans', 1.06, 2.42, 1, PLAIN), ('plot_leeks', -.42, 2.42, 0, PLAIN),
    ('plot_sweet_peas', -1.38, 2.10, 8, PLAIN), ('plot_string', -.92, 2.42, 0, PLAIN), ('plot_idle', -2.16, 2.42, -1, PLAIN),
    ('plot_paling', 1.60, .72, 90, PLAIN), ('plot_paling', 1.62, 1.72, 87.5, PLAIN), ('plot_paling', 1.58, 2.72, 92, PLAIN),
    ('plot_cabbages', 2.12, 2.36, 0, PLAIN), ('plot_onions', 3.02, 2.36, 0, PLAIN), ('plot_beans', 3.72, 2.30, -1, PLAIN),
    ('plot_microphone', 2.56, 1.92, 0, GREY), ('plot_microphone', 2.58, 2.60, -12, GREY), ('plot_recorder', 2.98, 3.52, -14, PLAIN),
    ('plot_chair', 2.06, 3.58, 24, PLAIN),
] + [('plot_gravel', -2.0+i, 4.02, 0, PLAIN) for i in range(7)]
GROUND = (-2.6, -.02, 4.2, 4.3)                # what they need, a and b


def lay(t):
    """Everything in its place, on the ground there. It takes nothing away: what stands in the way is told."""
    from shapely.geometry import Point, Polygon
    a0, b0, a1, b1 = GROUND
    ours, names = Polygon([uv(a, b) for a, b in ((a0, b0), (a1, b0), (a1, b1), (a0, b1))]), t.out.names
    register(t.out)
    there = [names[int(q['mesh'])] for q in t.out.things if q['p'][1] < 3000 and ours.contains(Point(q['p'][0]/S, q['p'][2]/S))]
    for name, a, b, turn, tint in PLAN:
        u, v = uv(a, b)
        t.out.thing(name, u*S, float(t.lie(u, v)), v*S, TURN+turn, 1., tint)
    return f'allotment: {len(PLAN)} things'+(f', IN THE WAY: {", ".join(there)}' if there else '')


if __name__ == '__main__':
    for _n, (_make, _far, _body) in MODELS.items():
        _a, _b = _make(True), _make(False)
        print(f'{_n:18s} {len(_a.finish()[1])//3:5d} {len(_b.finish()[1])//3:5d} triangles')
    for _n, _p in dict(stock=(.72, 3.74), vine=(2.58, 3.70), fallow_night=(-1.36, 2.92), fallow_tea=(-.06, 3.86), lamp=(-1.80, 2.62), can=(-.98, 2.86), strip=(-2.16, 2.42), mavis=(-1.38, 2.10),
                       hide=(-.48, .02), hears=(-.95, .75)).items():
        print(f'{_n:14s} %.2f %.2f' % at(*_p))
    print('yaw away from the wall %.1f, to it %.1f, along it %.1f; a prop of the quest %.1f' % (180-TURN, 360-TURN, 90-TURN, -TURN))
