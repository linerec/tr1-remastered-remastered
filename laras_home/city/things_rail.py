"""Small things of the post office, the booking hall and the buffet (places_rail.py). Metres, the front to +z, standing on y = 0."""
import math
from random import Random

import numpy as np

import paint_rail  # noqa: F401
from kit import rect, rgb
from room_kit import ALWAYS, DYE, LIT, SHINY
from room_things import thing

PI, TAU = math.pi, math.tau
G = 'gloss'
BRASS, STEEL, BLACK = 'gilt', 'chrome', (G, rgb(20, 20, 22), SHINY)
MAHOG, MAHOGD = ('oak', rgb(150, 84, 58), SHINY), ('oak', rgb(104, 56, 40), SHINY)
IRON = (G, rgb(30, 32, 34))
REDP = (G, rgb(170, 24, 26), SHINY)
KRAFT = ('stucco', rgb(190, 142, 92))
SAILCLOTH = ('cloth', rgb(196, 180, 146))
assert DYE and ALWAYS


def ball(k, r, m, c=(0, 0, 0), n=14, squash=1.):
    k.lathe([(r*math.sin(PI*i/8), r*squash*(1-math.cos(PI*i/8))-r*squash) for i in range(9)], n, m, c, sharp=179, cap=False)


# ==================================================================================================== the post office
@thing
def pr_post(k):
    """A brass post that people stand behind because it is there."""
    k.lathe([(.155, 0), (.158, .012), (.13, .030), (.05, .042), (.024, .056), (.021, .10), (.021, .90), (.034, .915), (.034, .935), (.020, .95)], 18, BRASS, cap=False)
    ball(k, .034, BRASS, (0, .980, 0), 14)
    for a in range(4):
        with k.at(0, .905, 0, turn=a*90):
            k.tube([(0, 0, .02), (0, .012, .040), (0, -.006, .046)], .005, BRASS, 5)


@thing
def pr_rope(k):
    """1.4 m of red rope along x, hanging from one post to the next; it starts at the origin."""
    n = 13
    p = [(1.32*i/(n-1)+.04, .895-.20*(1-(2*i/(n-1)-1)**2), 0) for i in range(n)]
    k.tube(p, .017, ('cloth', rgb(150, 24, 30)), 8, cap=False)
    for x, s in ((.04, 1), (1.36, -1)):
        k.tube([(x, .895, 0), (x+s*.04, .876, 0)], .021, BRASS, 8)


@thing
def pr_rope_x(k):
    """The one by the opening, let down."""
    k.tube([(.04, .89, 0), (.05, .60, .02), (.07, .30, .03), (.10, .06, .05), (.24, .02, .10), (.42, .02, .02), (.52, .02, -.10)], .017, ('cloth', rgb(150, 24, 30)), 8)


@thing
def pr_penholder(k):
    """An inkwell nobody has filled since 1961, a pen on a chain of brass beads."""
    k.box(-.075, 0, -.05, .075, .018, .05, MAHOGD, 'd', bevel=.004)
    k.lathe([(.026, .018), (.028, .024), (.026, .042), (.016, .048), (.013, .044)], 14, (G, rgb(236, 236, 230), SHINY), (-.035, 0, -.005), cap=False)
    k.lathe([(.013, .044), (0, .040)], 12, (G, rgb(26, 24, 40)), (-.035, 0, -.005), cap=False)
    k.lathe([(.011, .018), (.012, .022), (.007, .030), (0, .031)], 10, BRASS, (.045, 0, .01), cap=False)
    r = Random(3)
    p = []
    for i in range(15):
        a = i/14
        p.append((.045+.20*a+.02*math.sin(a*9), .031*(1-a)**3+.003, .01+.10*a+.03*math.sin(a*6+1)+r.uniform(-.002, .002)))
    k.tube(p, .0022, BRASS, 5, cap=False)
    x, y, z = p[-1]
    with k.at(x, .005, z, turn=38):
        k.tube([(0, 0, 0), (.135, .002, 0)], [.0045, .0055], BLACK, 7)
        k.tube([(.135, .002, 0), (.158, .001, 0)], [.004, .001], BRASS, 6)


@thing
def pr_rack(k):
    """Forms in three heaps behind a brass rail."""
    k.box(-.20, 0, -.10, .20, .012, .10, MAHOGD, 'd', bevel=.003)
    with k.at(0, .014, .045, tilt=-34):
        k.picture('pr_forms', -.19, 0, .19, .19, .0145)
        k.box(-.19, 0, 0, .19, .19, .0115, ('stucco', rgb(236, 230, 214)), 'b')
    k.tube([(-.20, .012, .09), (-.20, .055, .09), (.20, .055, .09), (.20, .012, .09)], .004, BRASS, 6)
    k.box(-.20, .012, -.10, .20, .20, -.090, MAHOGD, 'd')


@thing
def pr_blotter(k):
    k.box(-.21, 0, -.14, .21, .007, .14, (G, rgb(60, 30, 26), SHINY), 'd', bevel=.002)
    k.lying('pr_blot', -.185, -.12, .185, .12, .0095)


@thing
def pr_banklamp(k):
    """Brass and green: the light of anybody who has ever filled in a form."""
    k.lathe([(.085, 0), (.088, .010), (.06, .026), (.016, .036), (.011, .06)], 16, BRASS)
    k.tube([(0, .05, 0), (0, .36, 0)], .008, BRASS, 8)
    t = np.linspace(-1.3, 1.3, 9)
    for r, m, ao, up in ((.080, (G, rgb(14, 96, 56), LIT), .11, True), (.075, ('stucco', rgb(255, 226, 176), LIT), .22, False)):
        g = np.array([[(x, .325+r*math.cos(a), r*math.sin(a)) for a in t] for x in (-.19, .19)])
        k.sheet(g, m, flip=up, ao=ao)
    for s in (-1, 1):
        q = [(s*.19, .325+.080*math.cos(a), .080*math.sin(a)) for a in t]
        k.poly(q[::-1] if s < 0 else q, BRASS)
    k.tube([(-.15, .345, 0), (.15, .345, 0)], .012, ('stucco', rgb(255, 236, 200), LIT), 6, ao=.8)


@thing
def pr_globe(k):
    """An opal globe on a brass rod; the origin is the ceiling."""
    k.lathe([(.085, 0), (.075, -.02), (.03, -.045), (.016, -.05)][::-1], 18, BRASS, cap=False)
    k.tube([(0, -.04, 0), (0, -.46, 0)], .010, BRASS, 8)
    k.lathe([(.075, -.545), (.078, -.525), (.060, -.49), (.018, -.46)], 18, BRASS, cap=False)
    k.lathe([(.18*math.sin(PI*i/12)+.0, -.70-.18*math.cos(PI*i/12)*.96) for i in range(11)], 22, ('stucco', rgb(255, 238, 208), LIT), ao=.24, cap=False, sharp=179)


@thing
def pr_trough(k):
    """The Ministry's idea of light, 1968: two tubes in a tin trough on two chains; the origin is the ceiling."""
    for x in (-.55, .55):
        k.tube([(x, 0, 0), (x, -.42, 0)], .004, STEEL, 4, cap=False)
    m = (G, rgb(222, 224, 216))
    k.box(-.64, -.47, -.045, .64, -.42, .045, m, '', bevel=.006)
    g = np.array([[(x, -.470-.055*abs(u), .17*u) for u in (-1, -.35, .35, 1)] for x in (-.64, .64)])
    k.sheet(g, m, flip=True)
    k.sheet(g-(0, .003, 0), (G, rgb(236, 244, 236), LIT), ao=.06)
    for z in (-.075, .075):
        k.tube([(-.60, -.515, z), (.60, -.515, z)], .013, (G, rgb(236, 255, 244), LIT), 8, ao=.75)
        for s in (-1, 1):
            k.box(s*.615-.015, -.535, z-.016, s*.615+.015, -.475, z+.016, m)


@thing
def pr_dater(k):
    """The clerk's stamps on their little roundabout, and the pad."""
    k.lathe([(.055, 0), (.055, .008), (.010, .014), (.006, .18), (.012, .19)], 14, BLACK, cap=False)
    k.lathe([(0, .163), (.060, .165), (.064, .170), (.060, .175), (0, .176)], 14, STEEL, cap=False)
    for i in range(6):
        a = i*PI/3
        with k.at(.062*math.cos(a), 0, .062*math.sin(a)):
            k.lathe([(.013, .060), (.014, .075), (.006, .082), (.006, .115), (.012, .130), (.012, .160), (0, .168)], 10, (MAHOG, (G, rgb(40, 40, 44), SHINY))[i % 2], cap=False)
    k.box(.09, 0, -.045, .20, .016, .045, (G, rgb(40, 44, 50), SHINY), 'd', bevel=.003)
    k.box(.097, .016, -.038, .193, .0175, .038, ('cloth', rgb(30, 20, 60)), 'd')


@thing
def pr_stamper(k):
    """The date stamp itself, as it comes down."""
    k.lathe([(.017, 0), (.017, .018), (.008, .026), (.008, .055), (.015, .075), (.016, .105), (0, .116)], 12, MAHOG)


@thing
def pr_sheets(k):
    """Sheets of stamps in a folder, a sponge in a dish."""
    k.box(-.16, 0, -.11, .16, .012, .11, (G, rgb(120, 30, 30)), 'd', bevel=.003)
    k.box(-.15, .012, -.10, .15, .014, .10, ('stucco', rgb(246, 240, 226)), 'd')
    r = Random(4)
    for i in range(9):
        for j in range(5):
            if r.random() < .8:
                k.box(-.142+i*.032, .014, -.092+j*.038, -.142+i*.032+.026, .0146, -.092+j*.038+.032, (G, (rgb(150, 40, 40), rgb(30, 80, 120))[i > 4]), 'd')
    k.lathe([(.036, 0), (.040, .010), (.038, .018), (.030, .012)], 14, (G, rgb(230, 230, 224), SHINY), (.22, 0, .03), cap=False)
    k.lathe([(.029, .010), (.026, .024), (0, .026)], 10, ('stucco', rgb(226, 170, 70)), (.22, 0, .03), cap=False)


@thing
def pr_terminal(k):
    """The new counter machine: it came in January and is still being introduced."""
    beige = (G, rgb(206, 200, 184))
    k.box(-.17, 0, -.16, .17, .055, .15, beige, 'd', bevel=.008)
    k.box(-.15, .055, -.15, .15, .29, .10, beige, 'd', bevel=.016)
    k.rect(-.125, .085, .125, .265, .1015, (G, rgb(20, 60, 40), LIT), .10)
    for i in range(6):
        k.rect(-.11, .240-i*.024, -.11+(.10, .18, .14, .06, .20, .03)[i], .247-i*.024, .1022, (G, rgb(120, 255, 170), LIT), .10)
    k.box(-.17, 0, .17, .17, .022, .30, beige, 'd', bevel=.005)
    k.boxes([(-.155+i*.026, .022, .180+j*.027, -.155+i*.026+.021, .029, .180+j*.027+.021) for i in range(12) for j in range(4)], (G, rgb(180, 176, 164)), 'd')


def parcel(k, w, h, d, m=KRAFT, tape=False):
    """Its middle over the origin, string both ways, a label."""
    k.box(-w/2, 0, -d/2, w/2, h, d/2, m, 'd', bevel=.006)
    s = ('stucco', rgb(232, 220, 190)) if not tape else (G, rgb(170, 120, 60), SHINY)
    t = .0035 if not tape else .024
    for a in ((-t, 0, -d/2-.002, t, h+.002, d/2+.002), (-w/2-.002, 0, -t, w/2+.002, h+.002, t)):
        k.box(*a, s, 'd')
    k.lying('pr_parcel_label', w*.08, d*.04, w*.08+min(.13, w*.4), d*.04+min(.087, d*.42), h+.0032)


for _i, (_w, _h, _d, _t) in enumerate(((.34, .20, .24, False), (.46, .30, .32, True), (.22, .12, .30, False), (.60, .10, .20, True), (.28, .28, .28, False))):
    def _p(k, w=_w, h=_h, d=_d, t=_t):
        parcel(k, w, h, d, ('stucco', rgb(190, 142, 92) if w != .60 else rgb(206, 166, 118)), t)
    _p.__name__ = f'pr_parcel{_i}'
    thing(_p)


@thing
def pr_tube(k):
    """A tube with somebody's map in it."""
    k.tube([(-.38, .045, 0), (.38, .045, 0)], .045, KRAFT, 12)
    for s in (-1, 1):
        k.tube([(s*.38, .045, 0), (s*.395, .045, 0)], .047, (G, rgb(236, 232, 220)), 12)


@thing
def pr_scale(k):
    """Cast iron and enamel, a glass-fronted dial on a neck: accurate since 1934, except for the clerk's elbow."""
    k.box(-.24, 0, -.20, .24, .05, .20, IRON, 'd', bevel=.014)
    k.box(-.20, .05, -.16, .20, .085, .16, (G, rgb(120, 26, 26), SHINY), 'd', bevel=.012)
    k.lathe([(.05, .085), (.05, .12)], 14, STEEL, cap=False)
    k.box(-.26, .12, -.19, .26, .138, .19, STEEL, '', bevel=.004)
    with k.at(0, 0, -.235):
        k.box(-.045, .05, -.03, .045, .62, .03, (G, rgb(120, 26, 26), SHINY), 'd', bevel=.012)
        with k.at(0, .80, 0, tilt=90):
            k.lathe([(.195, -.055), (.205, -.03), (.205, .05), (.190, .062), (.178, .055)], 32, (G, rgb(120, 26, 26), SHINY), cap=False)
            k.lathe([(.180, .056), (.172, .062), (.168, .050)], 32, BRASS, cap=False)
        with k.at(0, .80, 0, turn=180, tilt=90):
            k.lathe([(.195, .055), (0, .058)], 32, (G, rgb(120, 26, 26), SHINY), cap=False)
        a = np.linspace(0, TAU, 32, endpoint=False)
        k.poly([(.172*math.cos(q), .80+.172*math.sin(q), .048) for q in a], ('@pr_dial', None), uv=[(.5+.5*math.cos(q), .5-.5*math.sin(q)) for q in a])


@thing
def pr_needle(k):
    """Of the scale: straight up from the origin, turned by the game."""
    k.plate([(-.006, -.03), (.006, -.03), (.002, .135), (-.002, .135)], [], 0, .002, (G, rgb(150, 20, 20)), edge=True)
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.013, 0), (.012, .007), (0, .010)], 12, BLACK, cap=False)


@thing
def pr_lens(k):
    """The glass before the dial."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.172, 0), (.12, .010), (0, .014)], 26, 'glass', cap=False)


@thing
def pr_sack(k):
    """A mail bag in its frame, mouth open, letters in it."""
    iron = (G, rgb(90, 94, 96))
    for x in (-.24, .24):
        for z in (-.20, .20):
            k.tube([(x*1.08, 0, z*1.1), (x, .88, z)], .012, iron, 6)
    k.line([(-.24, .88, -.20), (.24, .88, -.20), (.24, .88, .20), (-.24, .88, .20)], .022, iron, closed=True)
    n, r = 16, Random(6)
    g = []
    for y, a, b in ((.90, .235, .195), (.80, .25, .21), (.55, .29, .25), (.28, .30, .26), (.08, .25, .22), (.04, .14, .12)):
        ring = []
        for i in range(n):
            t = TAU*i/n
            e = 1+.05*math.sin(t*5+y*9)+r.uniform(-.015, .015)
            sq = 1/max(abs(math.cos(t)), abs(math.sin(t)))**.55
            ring.append((a*e*sq*math.cos(t), y, b*e*sq*math.sin(t)))
        g.append(ring)
    k.sheet(np.array(g), SAILCLOTH, around=True, two=True)
    k.slab([(-.21, -.17), (.21, -.17), (.21, .17), (-.21, .17)], .74, ('stucco', rgb(196, 186, 160)))
    for i in range(16):
        with k.at(r.uniform(-.13, .13), .745+.004*i, r.uniform(-.10, .10), r.random()*360, r.uniform(-14, 14), r.uniform(-14, 14)):
            k.box(-.09, 0, -.055, .09, .003, .055, ('stucco', r.choice((rgb(244, 238, 222), rgb(220, 196, 150), rgb(214, 226, 236)))), 'd')


@thing
def pr_sacks(k):
    """Three full ones against each other, tied, with labels."""
    r = Random(9)
    for x, z, h, t in ((-.30, 0, .74, 8), (.24, -.06, .66, -10), (0, .34, .50, 30)):
        with k.at(x, 0, z, t):
            n = 14
            g = []
            for y, a in ((0, .19), (.03, .25), (h*.35, .28), (h*.7, .24), (h*.88, .11), (h*.92, .06), (h, .11), (h*1.03, .08), (h*1.01, .001)):
                g.append([(a*(1+.06*math.sin(4*TAU*i/n+y*7)+r.uniform(-.02, .02))*math.cos(TAU*i/n), y, a*.9*(1+.05*math.cos(3*TAU*i/n))*math.sin(TAU*i/n)) for i in range(n)])
            k.sheet(np.array(g), SAILCLOTH, around=True)
            k.lathe([(.064, h*.905), (.070, h*.92), (.064, h*.935)], 12, ('cloth', rgb(60, 44, 34)), cap=False)
            with k.at(0, h*.52, .255, tilt=-6):
                k.box(-.075, -.05, 0, .075, .05, .004, ('stucco', rgb(244, 234, 200)))
                k.boxes([(-.055, -.02+.022*q, .004, .055-.03*(q % 2), -.015+.022*q, .006) for q in range(3)], BLACK)


@thing
def pr_trolley(k):
    """A two-decker for parcels; one wheel has opinions."""
    iron = (G, rgb(60, 78, 70))
    for x in (-.52, .52):
        for z in (-.30, .30):
            k.tube([(x, .11, z), (x, .96 if x < 0 else .86, z)], .014, iron, 7)
            with k.at(x, .055, z+.015, tilt=90):
                k.lathe([(0, -.014), (.050, -.014), (.055, -.008), (.055, .008), (.050, .014), (0, .014)], 14, ('rubber', rgb(60, 60, 60)))
    k.tube([(-.52, .96, -.30), (-.52, .96, .30)], .015, iron, 7)
    for y in (.20, .60):
        k.box(-.54, y, -.32, .54, y+.03, .32, 'planks', '', bevel=.004)


@thing
def pr_slotbox(k):
    """Three slots of brass on a plate, flaps that have bitten."""
    k.box(-.62, -.20, 0, .62, .26, .02, BRASS, 'b', bevel=.008)
    k.picture('pr_slots', -.60, -.18, .60, .24, .0225)
    for i in range(3):
        x = -.40+i*.40
        k.box(x-.145, -.018, .02, x+.145, .062, .036, BRASS, 'b', bevel=.006)
        k.box(x-.12, .004, .0365, x+.12, .030, .0372, (G, rgb(10, 8, 8)), 'b')
        with k.at(x, .044, .036, tilt=24):
            k.box(-.128, -.030, 0, .128, .010, .005, BRASS, 'b', bevel=.002)


@thing
def pr_cardrack(k):
    """A wire rack that turns, squeaks, and has three views of Kingsmere on every side."""
    k.lathe([(.17, 0), (.17, .015), (.03, .03), (.014, .05), (.014, 1.62), (0, 1.64)], 16, BLACK, cap=False)
    for a in range(3):
        with k.at(0, 0, 0, turn=a*120+20):
            for y in (.98, 1.29):
                k.picture('pr_cards', -.185, y, .185, y+.27, .1195)
                k.boxes([(-.19, y-.012, .10, .19, y-.004, .135)]+[(x-.002, y-.01, .122, x+.002, y+.10, .126) for x in (-.185, -.0625, .0625, .185)], STEEL)
            k.box(-.19, .97, .09, .19, 1.57, .117, (G, rgb(206, 200, 184)), 'f')


@thing
def pr_stampdesk(k):
    """What the competition gives you: a board with squares on it, two pencils, a rubber that has seen all the others."""
    k.box(-.17, 0, -.13, .17, .010, .13, MAHOGD, 'd', bevel=.002)
    k.box(-.10, .010, -.115, .10, .0115, .115, ('stucco', rgb(248, 246, 238)), 'd')
    k.boxes([(-.09+i*.009, .0115, -.105, -.0895+i*.009, .0135, .105) for i in range(21)]+[(-.09, .0115, -.105+j*.0075, .09, .0135, -.1045+j*.0075) for j in range(29)], (G, rgb(170, 190, 206)), 'd')
    for x, c, t in ((.135, rgb(200, 60, 40), 4), (.152, rgb(230, 180, 40), -3)):
        with k.at(x, .016, 0, turn=t):
            k.tube([(0, 0, -.08), (0, 0, .07)], .0038, (G, c, SHINY), 6)
            k.tube([(0, 0, .07), (0, 0, .085)], [.0036, .0006], ('oak', rgb(220, 180, 130)), 6)
    k.box(-.155, .010, .06, -.12, .022, .085, ('stucco', rgb(216, 130, 140)), 'd', bevel=.004)


@thing
def pr_bin(k):
    """For second thoughts."""
    k.lathe([(.12, 0), (.125, .01), (.155, .34), (.163, .345), (.150, .34), (.12, .02)], 16, (G, rgb(60, 74, 64)), cap=False)
    r = Random(2)
    for i in range(8):
        ball(k, r.uniform(.025, .042), ('stucco', r.choice((rgb(244, 240, 228), rgb(236, 214, 214)))), (r.uniform(-.07, .07), .29+r.uniform(0, .05), r.uniform(-.07, .07)), 6)


def _panes():
    for name, w, h in (('pr_pane', 1.735, .84), ('pr_pane_low', .6275, .32), ('bh_pane', 1.10, .49)):
        def _p(k, w=w, h=h):
            """A pane of a counter, clear from both sides."""
            for turn in (0, 180):
                with k.at(0, 0, 0, turn=turn):
                    k.rect(-w/2, 0, w/2, h, .003, 'glass')
        _p.__name__ = name
        thing(_p)


_panes()


@thing
def pr_grille(k):
    """A round of brass one speaks through, and one's breath with it: 30 cm."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.138, -.010), (.150, -.010), (.156, 0), (.150, .012), (.138, .012), (.134, 0), (.138, -.010)], 24, BRASS, cap=False)
    k.boxes([(-.135, y-.005, -.003, .135, y+.005, .005) for y in (-.09, -.055, -.02, .02, .055, .09)], BRASS)


@thing
def pr_letters(k):
    """A bundle tied with string, nobody's yet."""
    r = Random(5)
    for i in range(9):
        c = r.choice((rgb(244, 238, 222), rgb(222, 200, 156), rgb(214, 226, 238), rgb(240, 236, 214)))
        with k.at(r.uniform(-.004, .004), i*.0042, r.uniform(-.004, .004), r.uniform(-3, 3)):
            k.box(-.11, 0, -.06, .11, .0038, .06, ('stucco', c), 'd')
    k.box(-.003, 0, -.062, .003, .040, .062, ('stucco', rgb(200, 170, 120)), 'd')


@thing
def pr_clockface(k):
    """An office clock, 48 cm, wound on Mondays by the only man who may."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.275, 0), (.285, .02), (.270, .055), (.245, .060), (.240, .045)], 36, MAHOG, cap=False)
        k.lathe([(.243, .046), (.236, .056), (.230, .044)], 36, BRASS, cap=False)
    a = np.linspace(0, TAU, 36, endpoint=False)
    k.poly([(.236*math.cos(t), .236*math.sin(t), .040) for t in a], ('@pr_dialface', None), uv=[(.5+.5*math.cos(t), .5-.5*math.sin(t)) for t in a])


def _hands():
    for n, l, w in (('h', .125, .0085), ('m', .195, .0055)):
        def _hand(k, l=l, w=w):
            k.plate([(-w, -.035), (w, -.035), (w*.9, l*.72), (w*2.2, l*.80), (0, l), (-w*2.2, l*.80), (-w*.9, l*.72)], [], 0, .002, BLACK, edge=True)
            with k.at(0, 0, 0, tilt=90):
                k.lathe([(.012, 0), (.010, .004), (0, .006)], 12, BLACK, cap=False)
        _hand.__name__ = f'pr_hand_{n}'
        thing(_hand)


_hands()


def _views():
    for i in range(3):
        def _v(k, i=i):
            """A view card lying on the desk, its picture up; .148 by .105."""
            k.box(-.074, 0, -.0525, .074, .0008, .0525, ('stucco', rgb(246, 242, 230)), 'd')
            x0, y0 = (4+i*127)/384, 4/280
            u0, v0, u1, v1 = x0, y0, x0+120/384, y0+132/280
            k._put([(-.074, .0028, .0525), (.074, .0028, .0525), (.074, .0028, -.0525), (-.074, .0028, -.0525)], np.tile((0, 1., 0), (4, 1)), ('@pr_cards', None, 0), 1.,
                   [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], [(0, 1, 2), (0, 2, 3)])
        _v.__name__ = f'pr_view{i}'
        thing(_v)


_views()


# ==================================================================================================== the booking hall
PINE, PINED = ('oak', rgb(222, 150, 84), SHINY), ('oak', rgb(168, 104, 58), SHINY)
PRUSS = (G, rgb(32, 52, 92), SHINY)
OPAL = ('stucco', rgb(255, 236, 204), LIT)


@thing
def bh_bench(k):
    """Two metres and a half of slats, back to back; the iron ends have the company's letters, in case anybody carries them off."""
    for x in (-1.2, 0, 1.2):
        for s in (-1, 1):
            k.tube([(x, .0, s*.44), (x, .20, s*.36), (x, .42, s*.42), (x, .44, s*.10), (x, .92, s*.03)], [.026, .018, .020, .020, .016], IRON, 6)
        k.tube([(x, .20, -.36), (x, .25, 0), (x, .20, .36)], .014, IRON, 6)
        for s in (-1, 1):
            k.tube([(x, .43, s*.40), (x, .60, s*.42), (x, .64, s*.30), (x, .62, s*.08)], [.012, .014, .016, .010], IRON, 6)
    for s in (-1, 1):
        k.boxes([(-1.26, .445, min(s*(.12+i*.078), s*(.18+i*.078)), 1.26, .470, max(s*(.12+i*.078), s*(.18+i*.078))) for i in range(4)], PINE)
        for i in range(4):
            a, b = .55+i*.105, .62+i*.105
            z = .095-.017*i
            k.box(-1.26, a, min(s*z, s*(z-.022)), 1.26, b, max(s*z, s*(z-.022)), PINE)
    k.box(-1.28, .955, -.06, 1.28, .985, .06, PINED, '', bevel=.010)


@thing
def bh_corona(k):
    """An iron hoop with six opal bowls that burnt gas once; the origin is the ceiling, the bowls hang 1.9 m under it."""
    k.lathe([(.12, 0), (.10, -.03), (.03, -.06)][::-1], 16, IRON, cap=False)
    k.tube([(0, -.04, 0), (0, -1.45, 0)], .014, IRON, 7)
    k.lathe([(.02, -1.52), (.06, -1.48), (.06, -1.40), (.02, -1.34)], 12, BRASS, cap=False)
    a = np.linspace(0, TAU, 31)
    k.tube([(.70*math.cos(t), -1.72, .70*math.sin(t)) for t in a], .018, IRON, 6, cap=False)
    k.tube([(.70*math.cos(t), -1.66, .70*math.sin(t)) for t in a], .008, IRON, 5, cap=False)
    for i in range(6):
        t = TAU*i/6
        c, s = math.cos(t), math.sin(t)
        k.tube([(.05*c, -1.42, .05*s), (.40*c, -1.50, .40*s), (.70*c, -1.72, .70*s)], .011, IRON, 6)
        k.tube([(.70*c, -1.72, .70*s), (.80*c, -1.74, .80*s), (.82*c, -1.80, .82*s)], .010, BRASS, 6)
        k.lathe([(.035, -1.80), (.07, -1.83), (.115, -1.92), (.120, -1.97), (.10, -2.03), (0, -2.06)][::-1], 14, OPAL, (.82*c, 0, .82*s), ao=.24, cap=False)


def case_(k, w, h, d, m, strap=None, label=False):
    """Standing on its long side, handle up."""
    k.box(-w/2, .008, -d/2, w/2, h, d/2, m, '', bevel=.022)
    k.boxes([(-w/2-.002, .008, -.004, w/2+.002, h+.002, .004)], ('metal', rgb(150, 130, 90)))
    for sx in (-1, 1):                                        # corners
        for y in (.02, h-.05):
            k.box(sx*(w/2-.03)-.032, y, -d/2-.003, sx*(w/2-.03)+.032, y+.045, d/2+.003, ('cloth', rgb(70, 44, 30)), '', bevel=.004)
    k.tube([(-.06, h, 0), (-.055, h+.035, 0), (.055, h+.035, 0), (.06, h, 0)], .010, ('cloth', rgb(50, 32, 24)), 6)
    for x in (-w*.30, w*.30):
        k.box(x-.018, h-.03, d/2-.004, x+.018, h+.004, d/2+.006, BRASS, 'b')
    if strap:
        for x in (-w*.24, w*.24):
            k.box(x-.018, .005, -d/2-.004, x+.018, h+.004, d/2+.004, strap, 'd')


@thing
def bh_case(k):
    case_(k, .62, .42, .19, ('cloth', DYE))


@thing
def bh_case_b(k):
    case_(k, .50, .34, .15, ('cloth', DYE), ('cloth', rgb(60, 36, 24)))


@thing
def bh_trunk(k):
    """It has been to London and says so."""
    k.box(-.46, .02, -.27, .46, .52, .27, ('cloth', rgb(44, 58, 52)), '', bevel=.012)
    k.box(-.47, .38, -.28, .47, .40, .28, BRASS)
    for x in (-.455, -.16, .16, .455):
        k.box(x-.022, .015, -.277, x+.022, .527, .277, ('oak', rgb(150, 96, 60)), '')
    for sx in (-1, 1):
        for sz in (-1, 1):
            k.box(sx*.44-.035, .02, sz*.25-.035, sx*.44+.035, .09, sz*.25+.035, BRASS, '')
    k.box(-.045, .34, .27, .045, .43, .285, BRASS, 'b', bevel=.004)
    for i, (x, y) in enumerate(((-.30, .14), (.20, .20), (.31, .08))):
        u, v = (i % 2)*.5, (i//2)*.5
        a, b = .105, .062
        k._put([(x-a, y-b, .2755), (x+a, y-b, .2755), (x+a, y+b, .2755), (x-a, y+b, .2755)], np.tile((0, 0, 1.), (4, 1)), ('@bh_labels', None, 0), 1.,
               [(u+.01, v+.49), (u+.49, v+.49), (u+.49, v+.01), (u+.01, v+.01)], [(0, 1, 2), (0, 2, 3)])


@thing
def bh_barrow(k):
    """A porter's barrow, standing on its nose plate."""
    wood = ('oak', rgb(150, 60, 44))
    for x in (-.21, .21):
        k.bars([(x, .06, .12)], [(x*.86, 1.30, -.16)], .035, wood, .05)
        with k.at(x*1.25, .13, .02, turn=90, tilt=90):
            k.lathe([(0, -.018), (.10, -.018), (.13, -.022), (.13, .022), (.10, .018), (0, .018)], 16, IRON)
    for y in (.22, .50, .78, 1.05):
        z = .12-.28*(y-.06)/1.24
        k.box(-.21, y-.02, z-.012, .21, y+.02, z+.012, wood)
    k.box(-.24, .045, .10, .24, .060, .36, IRON)
    k.tube([(-.26, .13, .02), (.26, .13, .02)], .012, IRON, 6)


@thing
def bh_weigher(k):
    """Cast iron, bottle green and gold: it says what others only think."""
    green, gold = (G, rgb(22, 70, 54), SHINY), (G, rgb(206, 164, 84), SHINY)
    k.box(-.27, 0, -.30, .27, .10, .36, green, 'd', bevel=.02)
    k.box(-.22, .10, .02, .22, .115, .33, ('steel', rgb(150, 150, 146)), 'd', bevel=.004)
    k.boxes([(-.21, .115, .04+i*.035, .21, .118, .052+i*.035) for i in range(8)], IRON, 'd')
    k.box(-.17, .10, -.28, .17, .34, -.02, green, 'd', bevel=.03)
    k.lathe([(.12, .34), (.085, .42), (.080, .98), (.10, 1.06), (.14, 1.10), (0, 1.102)], 18, green, (0, 0, -.15), cap=False)
    for y in (.44, .96):
        k.lathe([(.078, y), (.088, y), (.092, y+.012), (.088, y+.024), (.076, y+.024)], 18, gold, (0, 0, -.15), cap=False)
    with k.at(0, 1.40, -.15, tilt=90):
        k.lathe([(0, -.12), (.30, -.12), (.335, -.08), (.335, .07), (.31, .10), (.285, .09)], 32, green, cap=False)
        k.lathe([(.290, .092), (.280, .104), (.268, .086)], 32, gold, cap=False)
    a = np.linspace(0, TAU, 32, endpoint=False)
    k.poly([(.27*math.cos(q), 1.40+.27*math.sin(q), -.062) for q in a], (G, rgb(236, 226, 196), SHINY))
    k.picture('bh_weigh', -.155, 1.17, .155, 1.62, -.058)
    k.box(-.055, .74, -.075, .055, .90, -.045, gold, 'b', bevel=.008)
    k.box(-.004, .80, -.045, .004, .86, -.043, BLACK, 'b')
    k.box(-.06, .52, -.08, .06, .62, -.05, gold, 'b', bevel=.008)
    k.box(-.045, .535, -.050, .045, .60, -.046, BLACK, 'b')


@thing
def bh_card(k):
    """What drops out of it."""
    k.box(-.030, 0, -.0016, .030, .092, .0016, ('stucco', rgb(248, 240, 218)))
    k.boxes([(-.022, .070-i*.014, .0017, .022-.010*(i % 2), .074-i*.014, .0019) for i in range(4)], (G, rgb(60, 50, 44)))


@thing
def bh_booth(k):
    """Photographs: a cabin 1.72 long, the seat on the left, the works on the right, a curtain that ends above the knee."""
    w, d, h = 1.72, .78, 1.98
    cream, red, grey = (G, rgb(228, 218, 188), SHINY), (G, rgb(196, 54, 34), SHINY), (G, rgb(120, 122, 120), SHINY)
    k.box(-w/2, 0, -d/2, w/2, .06, d/2, grey, 'd', bevel=.006)
    k.box(-.02, .06, -d/2, w/2, h, d/2, cream, 'du', bevel=.012)
    k.box(-w/2, .06, -d/2, -w/2+.05, h, d/2, cream, 'du', bevel=.012)
    k.box(-w/2+.05, .06, -d/2, -.02, h, -d/2+.03, cream, 'dulr')
    k.box(-w/2-.015, h, -d/2-.015, w/2+.015, h+.10, d/2+.015, red, '', bevel=.02)
    k.box(-w/2+.05, h-.05, -d/2+.03, -.02, h, d/2, cream, 'ulrb')
    k.rect(-w/2+.05, .06, -.02, h, -d/2+.031, (G, rgb(206, 116, 50)))                       # what is behind one's head
    with k.at(-w/2+.052, 0, 0, turn=90):                      # and what one has behind it in the picture: pleats, orange, 1971
        k.sheet(np.array([[(-.35+.70*i/28, y, .010+.010*math.cos(i*math.pi)) for y in (.07, h-.06)] for i in range(29)]), ('cloth', rgb(206, 116, 50)), smooth=False)
    with k.at(-.02, 0, 0, turn=-90):                          # the wall with the eye in it. All of it flat: the game's eye stands behind, and sees whatever has a side
        k.rect(-.24, 1.02, .24, 1.50, .003, BLACK)
        for y0, y1 in ((1.55, 1.68), (.82, .94)):
            k.rect(-.17, y0, .17, y1, .003, ('stucco', rgb(255, 250, 236), LIT), ao=.12)
        with k.at(0, 1.27, .006, tilt=90):
            k.lathe([(.045, 0), (.041, .004), (.028, .005), (0, .001)], 18, STEEL, cap=False)
    k.lathe([(.05, .06), (.022, .10), (.022, .44), (.05, .46)], 14, STEEL, (-.46, 0, 0), cap=False)
    k.lathe([(.155, .46), (.165, .47), (.165, .50), (.15, .515), (0, .52)], 20, (G, rgb(40, 40, 44), SHINY), (-.46, 0, 0), cap=False)
    k.tube([(-w/2+.04, h-.10, d/2-.03), (0, h-.10, d/2-.03)], .010, STEEL, 6)
    n = 30                                                    # the curtain, drawn two thirds
    g = [[(-.02-.56*i/(n-1), y, d/2-.03+.018*math.sin(i*1.35)*(1 if y < 1.6 else .6)) for y in (h-.11, 1.4, .84)] for i in range(n)]
    k.sheet(np.array(g), ('cloth', rgb(34, 60, 116)), two=True)
    k.picture('bh_booth', .06, 1.02, w/2-.05, 1.60, d/2+.004)
    k.box(.12, .62, d/2, .30, .92, d/2+.03, STEEL, 'b', bevel=.006)                        # where the strip comes out
    k.box(.165, .65, d/2+.03, .255, .89, d/2+.032, BLACK, 'b')
    k.box(.46, .74, d/2, .62, .94, d/2+.02, STEEL, 'b', bevel=.005)
    k.box(.535, .80, d/2+.02, .543, .87, d/2+.022, BLACK, 'b')
    with k.of(shade=False):
        k.box(.06, 1.68, d/2+.001, w/2-.05, 1.90, d/2+.02, red, 'b', bevel=.004)
        k.letters('PHOTOS', (.06+w/2-.05)/2, 1.725, d/2+.02, .12, (G, rgb(250, 240, 216)), w=.022, deep=.003, lift=0.)


@thing
def bh_machine(k):
    """Platform tickets, one penny: it has been empty since 1968 and is kept for its manners."""
    red = (G, rgb(160, 30, 28), SHINY)
    k.box(-.20, 0, -.16, .20, .10, .16, IRON, 'd', bevel=.012)
    k.box(-.16, .10, -.13, .16, 1.42, .13, red, 'd', bevel=.02)
    k.box(-.18, 1.42, -.15, .18, 1.50, .15, red, '', bevel=.03)
    k.box(-.12, 1.00, .13, .12, 1.34, .140, ('gloss', rgb(246, 240, 222)), 'b', bevel=.004)
    k.letters('PLATFORM', 0, 1.24, .14, .035, BLACK, w=.007, deep=.001, lift=0.)
    k.letters('TICKETS', 0, 1.17, .14, .035, BLACK, w=.007, deep=.001, lift=0.)
    k.letters('1D', 0, 1.03, .14, .09, (G, rgb(160, 30, 28)), w=.016, deep=.001, lift=0.)
    k.box(-.05, .78, .13, .05, .90, .150, BRASS, 'b', bevel=.006)
    k.box(-.004, .815, .150, .004, .865, .152, BLACK, 'b')
    k.box(-.07, .52, .13, .07, .62, .165, BRASS, 'b', bevel=.008)
    k.box(-.05, .54, .165, .05, .60, .167, BLACK, 'b')


@thing
def bh_bin(k):
    """For return halves."""
    k.lathe([(.16, 0), (.17, .02), (.15, .06), (.19, .70), (.215, .74), (.20, .78), (.17, .74), (.16, .40)], 18, PRUSS, cap=False)
    k.lathe([(.158, .45), (0, .47)], 14, ('stucco', rgb(176, 160, 130)), cap=False)
    for i in range(12):
        a = TAU*i/12
        k.tube([(.158*math.cos(a), .10, .158*math.sin(a)), (.194*math.cos(a), .68, .194*math.sin(a))], .007, PRUSS, 4, cap=False)


@thing
def bh_press(k):
    """The clerk's dating press: ker-chunk."""
    k.box(-.07, 0, -.10, .07, .03, .10, IRON, 'd', bevel=.008)
    k.box(-.028, .03, -.08, .028, .17, -.01, IRON, 'd', bevel=.012)
    k.box(-.022, .10, -.05, .022, .16, .09, IRON, '', bevel=.012)
    k.lathe([(.016, .055), (.016, .10)], 10, STEEL, (0, 0, .055), cap=False)
    k.tube([(0, .16, -.03), (0, .24, .02), (0, .26, .10)], [.012, .010, .009], IRON, 7)
    ball(k, .020, MAHOG, (0, .275, .12), 12)


@thing
def bh_ticket(k):
    """A card ticket, 57 by 30, of the thickness that made them last."""
    k.box(-.0285, 0, -.015, .0285, .0009, .015, ('stucco', rgb(226, 196, 130)), 'd')
    k.boxes([(-.022, .0009, -.009+i*.007, .022-.012*(i % 2), .0010, -.007+i*.007) for i in range(3)], (G, rgb(50, 40, 36)), 'd')


@thing
def bh_luggage_heap(k):
    """What one family takes to Netherfold for a night."""
    for (w, h, d, c), (x, y, z, t, roll) in zip(((.74, .22, .46, rgb(96, 60, 40)), (.62, .20, .42, rgb(40, 60, 84)), (.50, .18, .36, rgb(130, 90, 50))), ((0, 0, 0, 6, 0), (.03, .23, .01, -8, 0), (-.04, .44, 0, 14, 0))):
        with k.at(x, y, z, t):
            k.box(-w/2, 0, -d/2, w/2, h, d/2, ('cloth', c), 'd', bevel=.024)
            k.box(-w/2-.002, h*.5-.004, -d/2-.002, w/2+.002, h*.5+.004, d/2+.002, ('metal', rgb(150, 130, 90)))
            k.tube([(-.06, h*.5, d/2), (-.05, h*.5, d/2+.035), (.05, h*.5, d/2+.035), (.06, h*.5, d/2)], .009, ('cloth', rgb(44, 28, 22)), 6)
    k.lathe([(.12, .62), (.125, .63), (.09, .70), (.02, .735)], 16, ('cloth', rgb(150, 130, 96)), (.02, 0, .0), cap=False)


# ==================================================================================================== the Refreshment Room
DUCK, DUCKD = (G, rgb(136, 178, 184), SHINY), (G, rgb(84, 126, 134), SHINY)
CHINA, BAND = (G, rgb(240, 240, 234), SHINY), (G, rgb(40, 66, 120), SHINY)


@thing
def rf_urn(k):
    """Two boilers side by side, chrome, 1955, thirty-two pints each: the left one is for tea, the right one is for tea as well."""
    k.box(-.50, 0, -.20, .50, .10, .22, STEEL, 'd', bevel=.012)
    k.box(-.46, .10, .205, .46, .105, .34, ('steel', rgb(120, 124, 124)), 'd')
    k.boxes([(-.44+i*.044, .105, .22, -.44+i*.044+.018, .109, .33) for i in range(21)], STEEL, 'd')
    for x in (-.25, .25):
        k.lathe([(.19, .10), (.20, .12), (.20, .56), (.205, .57), (.205, .60), (.19, .62)], 30, STEEL, (x, 0, -.01), cap=False)
        k.lathe([(.196, .615), (.15, .68), (.06, .715), (.02, .72), (.02, .74), (.034, .755), (.030, .775), (0, .785)], 26, STEEL, (x, 0, -.01), cap=False)
        k.lathe([(.202, .20), (.2045, .205), (.202, .21)], 30, BAND, (x, 0, -.01), cap=False)
        k.tube([(x, .22, .18), (x, .22, .275), (x, .16, .285)], [.017, .015, .011], STEEL, 9)
        k.tube([(x, .235, .235), (x, .30, .24)], .008, STEEL, 7)
        ball(k, .017, BLACK, (x, .318, .24), 10)
        k.tube([(x+.10, .18, .175), (x+.10, .50, .175)], .008, 'glass', 7)
        k.tube([(x+.10, .18, .175), (x+.10, .18+.20*(1 if x < 0 else .7), .175)], .005, (G, rgb(120, 60, 24)), 6)
        for y in (.17, .51):
            k.box(x+.088, y-.012, .165, x+.112, y+.012, .188, STEEL)
    k.tube([(0, .10, -.10), (0, .82, -.10), (-.06, .86, -.10)], .014, STEEL, 8)
    k.box(-.05, .40, .10, .05, .50, .115, BLACK, 'b', bevel=.004)
    k.lathe([(0, 0), (.008, .004)], 8, (G, rgb(255, 70, 40), LIT), (0, .45, .118), cap=False)


def _railcup(k, full):
    """Thick white china with a blue band and the company's three letters: it bounces once."""
    k.lathe([(0, .004), (.046, .001), (.078, .013), (.076, .018), (.034, .009), (0, .009)], 20, CHINA, cap=False)
    k.lathe([(.0745, .0165), (.0765, .0178), (.0735, .0182)], 20, BAND, cap=False)
    k.lathe([(.024, .009), (.029, .012), (.040, .036), (.043, .066), (.040, .067), (.037, .040), (.028, .016)], 18, CHINA, cap=False)
    k.lathe([(.0426, .056), (.0434, .0562), (.0438, .0605), (.0430, .0608)], 18, BAND, cap=False)
    k.tube([(.040, .055, 0), (.060, .054, 0), (.060, .030, 0), (.036, .026, 0)], .0046, CHINA, 6)
    y = .018+.036*full
    k.lathe([(.029+.009*full, y), (0, y)], 16, (G, rgb(126, 70, 34), SHINY) if full > .1 else (G, rgb(180, 130, 90), SHINY), cap=False)
    with k.at(.050, .021, .030, turn=30):
        k.box(-.045, 0, -.004, .030, .0015, .004, STEEL, 'd')
        k.lathe([(.010, 0), (.008, .003), (0, .002)], 10, STEEL, (-.050, .001, 0), cap=False)


for _n, _f in (('rf_cup', 1.), ('rf_cup2', .66), ('rf_cup1', .33), ('rf_cup_done', 0.)):
    def _c(k, f=_f):
        _railcup(k, f)
    _c.__name__ = _n
    thing(_c)


@thing
def rf_cups(k):
    """Cups upside down in threes: the night shift's architecture."""
    for i in range(4):
        for j in range(3):
            x, z = -.15+i*.10, -.09+j*.09
            for y, s in ((0, 1.), (.052, 1.)) if (i+j) % 3 else ((0, 1.),):
                k.lathe([(.043*s, y), (.040, y+.030), (.029, y+.056), (.024, y+.060), (.022, y+.056), (0, y+.056)], 10, CHINA, (x, 0, z), cap=False)
                k.lathe([(.0438, y+.006), (.0434, y+.011)], 10, BAND, (x, 0, z), cap=False)


@thing
def rf_cuprow(k):
    """Five cups on their saucers in a row, handles to the right, as she wants them."""
    for i in range(5):
        x = -.34+i*.17
        k.lathe([(0, .002), (.030, .002), (.062, .012), (.061, .015), (.030, .006), (0, .006)], 12, CHINA, (x, 0, 0), cap=False)
        k.lathe([(.022, .006), (.024, .010), (.034, .034), (.043, .064), (.041, .064), (.031, .034), (.020, .014), (0, .013)], 10, CHINA, (x, 0, 0), cap=False)
        k.lathe([(.0418, .054), (.0436, .059)], 10, BAND, (x, 0, 0), cap=False)
        k.tube([(x+.036, .052, 0), (x+.058, .048, 0), (x+.056, .030, 0), (x+.032, .026, 0)], .0035, CHINA, 5)


@thing
def rf_platestack(k):
    """Eleven plates. The twelfth is why there are eleven."""
    q = [(0, .002)]
    for i in range(11):
        y = .009*i
        q += [(.050, y+.002), (.084, y+.012), (.084, y+.014), (.056, y+.0105)]
    k.lathe(q+[(.05, .098), (0, .098)], 16, CHINA, cap=False)
    k.lathe([(.0800, .1044), (.0845, .1056), (.0800, .1062)], 16, BAND, cap=False)


@thing
def rf_tins(k):
    """Tea, sugar, and one nobody opens."""
    for x, r_, h, c in ((-.115, .052, .150, rgb(150, 36, 34)), (0, .056, .170, rgb(34, 70, 62)), (.118, .046, .125, rgb(196, 152, 62))):
        k.lathe([(0, 0), (r_, 0), (r_, h-.03)], 14, (G, c, SHINY), (x, 0, 0), sharp=40, cap=False)
        k.lathe([(r_*1.03, h-.032), (r_*1.03, h-.006), (r_*.96, h), (r_*.2, h+.002), (r_*.14, h+.012), (0, h+.014)], 14, (G, c, SHINY), (x, 0, 0), sharp=40, cap=False)
        k.lathe([(r_*1.008, h*.24), (r_*1.008, h*.60)], 14, ('stucco', rgb(236, 224, 188)), (x, 0, 0), cap=False)


@thing
def rf_plate(k):
    k.lathe([(0, .003), (.052, .003), (.085, .013), (.084, .017), (.050, .008), (0, .007)], 22, CHINA, cap=False)
    k.lathe([(.080, .0142), (.084, .0162), (.0795, .0164)], 22, BAND, cap=False)


def sandwich(k, curl=.022, bites=0):
    """White bread, cheese, no second thoughts: two triangles whose corners have been trying to leave."""
    bread, crumb, cheese = ('stucco', rgb(214, 158, 92)), ('stucco', rgb(248, 238, 214)), ('stucco', rgb(238, 178, 60))
    a, n = .098, 7
    for half, (ox, oz, t) in enumerate(((-.012, -.016, 0), (.012, .018, 180))):
        if bites >= 2 and half:
            continue
        with k.at(ox, 0, oz, turn=t):
            def y(u, v, base, c):                             # lifts towards the corners
                e = max(0., (abs(u-.33)+abs(v-.33))-.38)
                return base+c*e*e*3.0
            g = []
            for q, (base, m, c) in enumerate(((.0, crumb, .3), (.013, crumb, .4), (.0135, cheese, .5), (.018, cheese, .9), (.0185, crumb, 1.), (.033, crumb, 1.))):
                g.append((base, m, c))
            cut = 1. if not (bites == 1 and half) else .62
            for i in range(n):
                for j in range(n-i):
                    u0, u1, v0, v1 = i/n*cut, (i+1)/n*cut, j/n*cut, (j+1)/n*cut
                    for top, m, c, up in ((.0335, crumb, 1., True), (.0185, crumb, 1., False), (.018, cheese, .9, True), (.013, crumb, .4, True)):
                        p = [(u0*a*1.42-.045, y(u0, v0, top, c*curl/.022*.013), v0*a*1.42-.045), (u1*a*1.42-.045, y(u1, v0, top, c*curl/.022*.013), v0*a*1.42-.045), (u0*a*1.42-.045, y(u0, v1, top, c*curl/.022*.013), v1*a*1.42-.045)]
                        if up:
                            p = p[::-1]
                        k.poly(p, m)
                        if j < n-i-1:
                            q = [(u1*a*1.42-.045, y(u1, v0, top, c*curl/.022*.013), v0*a*1.42-.045), (u1*a*1.42-.045, y(u1, v1, top, c*curl/.022*.013), v1*a*1.42-.045), (u0*a*1.42-.045, y(u0, v1, top, c*curl/.022*.013), v1*a*1.42-.045)]
                            k.poly(q[::-1] if up else q, m)
            def edge(p0, p1, lo, hi, m, cl, ch):
                s = 6
                for i in range(s):
                    q0, q1 = (p0[0]+(p1[0]-p0[0])*i/s*cut, p0[1]+(p1[1]-p0[1])*i/s*cut), (p0[0]+(p1[0]-p0[0])*(i+1)/s*cut, p0[1]+(p1[1]-p0[1])*(i+1)/s*cut)
                    f = [(q[0]*a*1.42-.045, y(q[0], q[1], h, c*curl/.022*.013), q[1]*a*1.42-.045) for q, h, c in ((q0, lo, cl), (q1, lo, cl), (q1, hi, ch), (q0, hi, ch))]
                    k.quads([f], m, two=True)
            for p0, p1, m in (((0, 0), (1, 0), bread), ((0, 0), (0, 1), bread), ((1, 0), (0, 1), crumb)):
                edge(p0, p1, 0, .013, m, .3, .4)
                edge(p0, p1, .013, .018, cheese, .5, .9)
                edge(p0, p1, .0185, .0335, m, 1., 1.)


for _n, _c, _b in (('rf_sand', .040, 0), ('rf_sand1', .040, 1), ('rf_sand2', .040, 2), ('rf_sand_new', .004, 0)):
    def _s(k, c=_c, b=_b):
        with k.at(0, .008, 0):
            sandwich(k, c, b)
    _s.__name__ = _n
    thing(_s)


@thing
def rf_crumbs(k):
    r = Random(7)
    for _ in range(16):
        x, z, e = r.uniform(-.045, .045), r.uniform(-.045, .045), r.uniform(.0015, .004)
        k.box(x-e, .008, z-e, x+e, .008+e, z+e, ('stucco', rgb(226, 178, 110)), 'd')


@thing
def rf_dome(k):
    """Glass with a knob, chipped where it was put down on a Thursday."""
    k.lathe([(.118, .006), (.120, .010), (.120, .085), (.108, .128), (.070, .158), (.016, .168)], 26, 'glass', cap=False)
    k.lathe([(.016, .166), (.012, .175), (.020, .188), (.014, .202), (0, .205)], 14, 'glass', cap=False)
    k.lathe([(.116, .007), (.119, .004), (.124, .007), (.119, .011), (.116, .007)], 22, (G, rgb(206, 220, 216), SHINY), cap=False)


@thing
def rf_stand(k):
    """The plate under a dome, on a foot."""
    k.lathe([(.075, 0), (.078, .006), (.018, .024), (.014, .070), (.030, .084), (.128, .092), (.134, .098), (.130, .101), (0, .096)], 26, CHINA, cap=False)
    k.lathe([(.130, .0985), (.1345, .0995), (.130, .1015)], 26, BAND, cap=False)


@thing
def rf_rocks(k):
    """Rock cakes. The name is not a boast."""
    r = Random(11)
    for i, (x, z, y) in enumerate(((-.05, -.04, 0), (.05, -.045, 0), (-.045, .05, 0), (.052, .046, 0), (0, 0, .040))):
        g = []
        for a in range(5):
            t = a/4
            g.append([(x+(.036*math.sin(PI*(.12+.88*(1-t)))+.004)*(1+r.uniform(-.16, .16))*math.cos(TAU*b/10), y+.044*t, z+(.036*math.sin(PI*(.12+.88*(1-t)))+.004)*(1+r.uniform(-.16, .16))*math.sin(TAU*b/10)) for b in range(10)])
        k.sheet(np.array(g), ('stucco', rgb(196, 136, 74)), around=True, smooth=False)
        for _ in range(7):
            a, e = r.random()*TAU, r.uniform(.004, .030)
            k.box(x+e*math.cos(a)-.004, y+.034, z+e*math.sin(a)-.004, x+e*math.cos(a)+.004, y+.046, z+e*math.sin(a)+.004, (G, rgb(40, 22, 26)))


@thing
def rf_rolls(k):
    """Sausage rolls, of an age to vote."""
    for i in range(7):
        with k.at(-.075+.05*(i % 4), .022+.034*(i//4), -.045+.075*((i//2) % 2)+(.02 if i > 3 else 0), turn=80+i*7):
            k.tube([(-.045, 0, 0), (.045, 0, 0)], .021, ('stucco', rgb(206, 140, 66)), 9)
            for s in (-1, 1):
                k.tube([(s*.045, 0, 0), (s*.047, 0, 0)], .013, ('stucco', rgb(150, 96, 84)), 8)


@thing
def rf_table(k):
    """Formica, 1955, a chrome edge, four legs that disagree."""
    k.box(-.36, .700, -.36, .36, .728, .36, (G, rgb(206, 220, 214), SHINY), '', bevel=.004)
    for a in range(4):
        with k.at(0, 0, 0, turn=a*90):
            k.box(-.363, .698, .355, .363, .7277, .364, STEEL, 'b')
            k.tube([(.30, .70, .30), (.345, .0, .345)], [.013, .011], STEEL, 7)
    k.box(-.31, .66, -.31, .31, .70, .31, DUCKD, 'u')


@thing
def rf_things(k):
    """In the middle of each: sugar with a chained spoon, salt, a menu nobody has needed."""
    k.lathe([(.040, 0), (.046, .02), (.046, .055), (.042, .060), (.038, .052)], 14, CHINA, (-.05, 0, 0), cap=False)
    k.lathe([(.043, .052), (.02, .058), (0, .056)], 12, ('stucco', rgb(250, 248, 240)), (-.05, 0, 0), cap=False)
    k.tube([(-.05, .055, 0), (-.02, .095, .02)], .003, STEEL, 5)
    for x, c in ((.03, rgb(236, 236, 230)), (.065, rgb(80, 70, 60))):
        k.lathe([(.016, 0), (.018, .006), (.014, .045), (.015, .055), (.008, .064), (0, .065)], 10, (G, c, SHINY), (x, 0, .02), cap=False)
    k.box(-.02, 0, -.055, .08, .11, -.050, DUCK, 'd')


@thing
def rf_lustre(k):
    """Three arms of brass and three tulips of etched glass, 1908; the origin is the ceiling."""
    k.lathe([(.11, 0), (.09, -.03), (.03, -.05)][::-1], 18, BRASS, cap=False)
    k.tube([(0, -.04, 0), (0, -1.05, 0)], .013, BRASS, 8)
    k.lathe([(0, -1.24), (.03, -1.20), (.055, -1.14), (.04, -1.08), (.016, -1.04)], 14, BRASS, cap=False)
    for i in range(3):
        a = TAU*i/3+.3
        c, s = math.cos(a), math.sin(a)
        k.tube([(.04*c, -1.12, .04*s), (.20*c, -1.26, .20*s), (.38*c, -1.20, .38*s), (.42*c, -1.08, .42*s)], .010, BRASS, 7)
        k.lathe([(.03, -1.08), (.05, -1.06), (.03, -1.04)], 12, BRASS, (.42*c, 0, .42*s), cap=False)
        k.lathe([(.035, -1.045), (.075, -.99), (.088, -.93), (.110, -.885), (.106, -.883), (.084, -.93), (.070, -.985), (.02, -1.03)], 16, OPAL, (.42*c, 0, .42*s), ao=.24, cap=False)


@thing
def rf_heater(k):
    """An electric fire in the grate where the coal was: two bars, one of them on."""
    k.box(-.30, 0, -.06, .30, .52, .02, ('metal', rgb(150, 140, 110)), 'd', bevel=.012)
    k.box(-.25, .06, .02, .25, .46, .024, STEEL, 'b')
    for y, on in ((.16, True), (.34, False)):
        k.tube([(-.23, y, .06), (.23, y, .06)], .011, (G, rgb(255, 104, 30), LIT) if on else ('stucco', rgb(206, 196, 180)), 8, ao=.5)
    k.boxes([(-.26, .08+i*.055, .092, .26, .083+i*.055, .095) for i in range(7)], STEEL)


@thing
def rf_tilly(k):
    """The till: a drawer, a bell, and a brass lever polished by one thumb."""
    k.box(-.21, 0, -.20, .21, .13, .20, MAHOGD, 'd', bevel=.008)
    k.box(-.18, .025, .20, .18, .105, .206, MAHOG, 'b', bevel=.004)
    k.box(-.03, .055, .206, .03, .072, .222, BRASS, 'b', bevel=.003)
    g = np.array([[(x, .13+.26*math.sin(t), .16-.30*(1-math.cos(t))) for t in np.linspace(0, 1.5, 7)] for x in (-.18, .18)])
    k.sheet(g, (G, rgb(60, 62, 66), SHINY), two=True)
    k.box(-.18, .13, -.132, .18, .392, -.118, (G, rgb(60, 62, 66), SHINY))
    for s in (-1, 1):
        k.poly([(s*.18, .13+.26*math.sin(t), .16-.30*(1-math.cos(t))) for t in np.linspace(0, 1.5, 7)][::-s]+[(s*.18, .13, -.13)], (G, rgb(60, 62, 66), SHINY))
    for i in range(5):
        for j in range(3):
            t = .35+j*.30
            with k.at(-.12+i*.06, .13+.265*math.sin(t), .16-.30*(1-math.cos(t))+.006, tilt=60-t*50):
                k.lathe([(.013, 0), (.013, .008), (0, .010)], 10, CHINA if j else (G, rgb(180, 40, 36), SHINY), cap=False)
    k.box(-.10, .38, -.14, .10, .47, -.08, BLACK, 'd', bevel=.006)
    k.box(-.085, .395, -.08, .085, .455, -.078, ('stucco', rgb(240, 236, 216)), 'b')


@thing
def rf_jar(k):
    """Tolliver's by the pair."""
    k.lathe([(.062, 0), (.066, .01), (.066, .17), (.050, .19)], 18, 'glass', cap=False)
    k.lathe([(.052, .19), (.054, .205), (.020, .215), (.018, .235), (0, .24)], 16, BRASS, cap=False)
    r = Random(5)
    for i in range(16):
        with k.at(r.uniform(-.03, .03), .010+i*.0095, r.uniform(-.03, .03), r.random()*180):
            k.box(-.032, 0, -.012, .032, .008, .012, ('stucco', rgb(222, 178, 108)))
    k.picture('rf_biscuit', -.045, .06, .045, .096, .0672)


@thing
def rf_traypile(k):
    for i in range(9):
        k.box(-.21+.002*(i % 3), i*.011, -.15, .21, i*.011+.007, .15+.002*(i % 2), (G, (rgb(190, 60, 44), rgb(84, 126, 134), rgb(214, 190, 130))[i % 3], SHINY), '', bevel=.003)


@thing
def rf_ladle(k):
    """Milk in a white enamel can, with a measure hung on the rim."""
    k.lathe([(.085, 0), (.090, .01), (.090, .20), (.094, .205), (.088, .21), (.084, .20), (.084, .03)], 18, CHINA, cap=False)
    k.lathe([(.084, .15), (0, .15)], 16, ('stucco', rgb(250, 248, 240)), cap=False)
    k.tube([(.085, .215, 0), (.10, .23, 0), (.10, .14, .01)], .004, STEEL, 5)


@thing
def rf_stool(k):
    """Chrome and red, bolted to the floor."""
    k.lathe([(.17, 0), (.172, .012), (.10, .028), (.040, .045), (.032, .07), (.032, .62), (.06, .655), (.10, .665)], 18, STEEL, cap=False)
    a = np.linspace(0, TAU, 17)
    k.tube([(.16*math.cos(t), .27, .16*math.sin(t)) for t in a], .010, STEEL, 6, cap=False)
    for i in range(3):
        t = TAU*i/3
        k.tube([(.03*math.cos(t), .27, .03*math.sin(t)), (.16*math.cos(t), .27, .16*math.sin(t))], .007, STEEL, 5, cap=False)
    k.lathe([(.175, .665), (.180, .675), (.180, .70), (.176, .705)], 20, STEEL, cap=False)
    k.lathe([(.174, .700), (.182, .715), (.178, .745), (.150, .760), (0, .766)], 20, ('cloth', rgb(150, 36, 34), SHINY), cap=False)


@thing
def rf_cone(k):
    """A cone of spun aluminium, duck-egg outside; the origin is the ceiling, the cone hangs 3.2 m under it."""
    k.lathe([(.05, 0), (.045, -.03), (.008, -.05)][::-1], 14, DUCKD, cap=False)
    k.tube([(0, -.04, 0), (0, -3.05, 0)], .007, BLACK, 5, cap=False)
    k.lathe([(.165, -3.35), (.168, -3.34), (.045, -3.09), (.022, -3.05), (0, -3.045)], 22, DUCK, cap=False)
    k.lathe([(.163, -3.348), (.042, -3.095), (0, -3.09)][::-1], 22, ('stucco', rgb(255, 238, 206), LIT), ao=.13, cap=False)
    k.lathe([(0, -3.29), (.026, -3.265), (.026, -3.22), (.014, -3.17)], 12, ('stucco', rgb(255, 238, 206), LIT), ao=.9, cap=False)


@thing
def rf_stream(k):
    """Tea on its way down: 6 cm of it."""
    k.tube([(0, .062, 0), (.0004, .030, 0), (0, 0, 0)], [.0042, .0034, .0030], (G, rgb(120, 62, 26), SHINY), 7)


assert rect
