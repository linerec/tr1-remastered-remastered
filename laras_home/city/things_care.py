"""Small things of the police station and of casualty (places_care.py): what gets lost in a town, and what mends it. See room_things.py."""
import math
from random import Random

import numpy as np

import paint_care  # noqa: F401
from kit import rect, rgb
from room_kit import ALWAYS, LIT, SHINY
from room_things import BLACK, BRASS, PI, STEEL, TAU, dyed
from room_things import thing as _thing


def thing(f):
    """One of the town's things; its pictures stand a little off what they are painted on, or the screen mixes the two."""
    def g(k):
        i = len(k.parts)
        f(k)
        for j in range(i, len(k.parts)):
            t, q = k.tag[j], k.parts[j]
            if t['pic'] and t['pic'][0] == 'pic':
                k.parts[j] = (q[0]+q[1]*.0015, *q[1:])
    g.__name__ = f.__name__
    _thing(g)
    return f

G = 'gloss'
NAVY, CREAM, WHITE = (G, rgb(26, 34, 60), SHINY), (G, rgb(236, 228, 204), SHINY), (G, rgb(240, 240, 234), SHINY)
GREY, DARK, RED = (G, rgb(150, 156, 158)), (G, rgb(40, 44, 48)), (G, rgb(178, 34, 34), SHINY)
OAK, OAKD = ('oak', rgb(168, 118, 78), SHINY), ('oak', rgb(112, 74, 50), SHINY)
HIDE, HIDED = ('cloth', rgb(112, 68, 42), SHINY), ('cloth', rgb(66, 42, 30), SHINY)
RUBBER = (G, rgb(24, 24, 26))
LINEN, BLANKET = ('cloth', rgb(236, 238, 236)), ('cloth', rgb(112, 150, 158))


def ball(k, r, m, c=(0, 0, 0), n=14, squash=1., steps=9):
    k.lathe([(r*math.sin(PI*i/steps), -r*squash*math.cos(PI*i/steps)) for i in range(steps+1)], n, m, c, sharp=179, cap=False)


def egg(k, c, a, m, n=12, steps=8, turn=0., tilt=0., roll=0.):
    """A ball with three radii."""
    with k.at(*c, turn=turn, tilt=tilt, roll=roll, scale=np.array(a, float)):
        k.lathe([(math.sin(PI*i/steps), -math.cos(PI*i/steps)) for i in range(steps+1)], n, m, sharp=179, cap=False)


def wheel(k, x, y, z, r, w, m=RUBBER, hub=STEEL, n=16):
    """It rolls along z."""
    with k.at(x, y, z, roll=90):
        k.lathe([(r*.7, -w/2), (r, -w/2+.004), (r, w/2-.004), (r*.7, w/2)], n, m, cap=False)
        k.lathe([(0, -w/2-.001), (r*.73, -w/2-.001)], n, hub, cap=False)
        k.lathe([(r*.73, w/2+.001), (0, w/2+.001)], n, hub, cap=False)


# ==================================================================================================== the station
@thing
def pd_bluelamp(k):
    """It has said the same thing since 1936. The origin is where it is bolted to the wall, the front +z."""
    iron = (G, rgb(28, 34, 46), SHINY)
    k.box(-.07, -.22, 0, .07, .22, .03, iron, 'b', bevel=.012)
    k.tube([(0, .12, .02), (0, .20, .18), (0, .20, .40), (0, .15, .52)], .018, iron, 8)
    k.tube([(0, -.15, .02), (0, -.02, .16), (0, .17, .30)], .012, iron, 7)
    with k.at(0, 0, .52):
        k.lathe([(.022, .16), (.05, .13), (.20, .06), (.215, .035)][::-1], 6, iron, cap=False, a0=PI/6)
        k.lathe([(.030, .20), (.034, .17), (.022, .15)][::-1], 10, iron, cap=False)
        k.lathe([(.0, -.40), (.10, -.385), (.128, -.36)], 6, iron, cap=False, a0=PI/6)
        r0, r1, y0, y1 = .118, .198, -.355, .040
        for i in range(6):
            a, b = PI/6+i*TAU/6, PI/6+(i+1)*TAU/6
            p = [(r0*math.cos(a), y0, -r0*math.sin(a)), (r0*math.cos(b), y0, -r0*math.sin(b)), (r1*math.cos(b), y1, -r1*math.sin(b)), (r1*math.cos(a), y1, -r1*math.sin(a))]
            k.quads([p], ('@pd_lamp', None, LIT), uv=[(0, 1), (1, 1), (1, 0), (0, 0)], ao=.30)
            k.tube([p[0], p[3]], .008, iron, 5)


@thing
def pd_disc(k):
    """A hall lamp of 1936: three steps of opal on a steel tube; the origin is the ceiling."""
    k.lathe([(.075, 0), (.07, -.03), (.02, -.045)][::-1], 18, STEEL, cap=False)
    k.tube([(0, -.03, 0), (0, -.62, 0)], .011, STEEL, 8)
    k.lathe([(.05, -.66), (.05, -.62), (.0, -.60)], 16, STEEL, cap=False)
    opal = ('stucco', rgb(255, 238, 206), LIT)
    k.lathe([(0, -.86), (.10, -.86), (.10, -.80), (.19, -.80), (.19, -.735), (.29, -.735), (.29, -.67), (.05, -.655)], 28, opal, ao=.22, cap=False)
    for r, y in ((.101, -.80), (.191, -.735), (.291, -.67)):
        k.lathe([(r, y-.006), (r+.004, y), (r, y+.006)], 28, STEEL, cap=False)


@thing
def pd_cage(k):
    """A bulkhead lamp behind wire, on a wall."""
    k.box(-.14, -.09, 0, .14, .09, .03, GREY, 'b', bevel=.01)
    egg(k, (0, 0, .03), (.115, .068, .055), ('stucco', rgb(255, 240, 210), LIT), 14, 8)
    for x in (-.07, 0, .07):
        k.tube([(x, -.085, .025), (x, -.06, .085), (x, .06, .085), (x, .085, .025)], .004, DARK, 5)
    k.tube([(-.13, 0, .025), (-.10, 0, .088), (.10, 0, .088), (.13, 0, .025)], .004, DARK, 5)


@thing
def pd_celldoor(k):
    """Steel, 0.92 by 2.06, hung at the origin, going to +x, its outer side +z. The flap for tea, the eye over it, the number is on the wall."""
    m, e = (G, rgb(96, 116, 116)), (G, rgb(70, 88, 90))
    k.box(0, .01, -.035, .92, 2.06, .035, m, bevel=.008)
    for z, s in ((.035, 1), (-.035, -1)):
        with k.at(.46, 0, z, turn=0 if s > 0 else 180):
            k.boxes([(-.40, .10, 0, .40, .16, .012), (-.40, 1.90, 0, .40, 1.96, .012), (-.40, .16, 0, -.35, 1.90, .012), (.35, .16, 0, .40, 1.90, .012)], e, 'b')
            for y in (.13, .55, .95, 1.45, 1.93):
                for x in (-.375, .375):
                    k.box(x-.009, y-.009, .012, x+.009, y+.009, .019, e, 'b', bevel=.004)
            k.box(-.17, 1.22, 0, .17, 1.45, .016, e, 'b', bevel=.004)                                # the hatch, shut
            k.box(-.155, 1.235, .016, .155, 1.435, .024, m, 'b', bevel=.004)
            k.box(-.03, 1.18, .0, .03, 1.225, .030, STEEL, 'b', bevel=.004)
            with k.at(0, 1.62, 0, tilt=90):
                k.lathe([(.030, 0), (.030, .012), (.016, .016), (.012, .010), (0, .010)], 14, BRASS, cap=False)
    k.box(.70, .92, .035, .86, 1.16, .075, STEEL, 'b', bevel=.01)                                   # the lock, and what it takes to turn it
    k.box(.74, .99, .075, .82, 1.00, .082, DARK, 'b')
    k.tube([(.78, 1.08, .075), (.78, 1.08, .11), (.68, 1.08, .115)], .011, STEEL, 7)
    for y in (.25, 1.0, 1.80):
        k.lathe([(.020, y-.06), (.022, y-.055), (.022, y+.055), (.020, y+.06)], 10, STEEL, (0, 0, .030), cap=True)


@thing
def pd_keys(k):
    """Seven keys on a ring as large as a saucer; the origin is the nail."""
    k.tube([(.075*math.sin(TAU*i/24), -.075-.075*math.cos(TAU*i/24)+.0, .012) for i in range(25)], .0035, STEEL, 6, closed=True)
    r = Random(5)
    for i in range(7):
        a = -.75+i*.25
        with k.at(.075*math.sin(a), -.075-.075*math.cos(a), .012, roll=a*30, turn=r.uniform(-14, 14)):
            k.tube([(0, -.014, 0), (0, -.115, 0)], .0040, STEEL if i % 3 else BRASS, 6)
            k.lathe([(.013, -.003), (.013, .003)], 10, STEEL if i % 3 else BRASS, (0, -.010, 0))
            k.box(0, -.115, -.002, .022, -.092, .002, STEEL if i % 3 else BRASS)


@thing
def pd_helmet(k):
    """On the shelf over the coats: black cloth over cork, a star with a gull on it."""
    b = ('cloth', rgb(24, 26, 36))
    k.lathe([(.125, 0), (.128, .02), (.118, .09), (.092, .155), (.050, .200), (.020, .212)], 20, b, cap=False)
    k.lathe([(.168, -.008), (.126, .012)], 20, b, cap=False)
    k.lathe([(.126, .020), (.129, .024), (.129, .044), (.124, .048)], 20, RUBBER, cap=False)
    k.lathe([(.022, .208), (.024, .216), (.012, .230), (0, .232)], 12, STEEL, cap=False)
    with k.at(0, .092, .118, tilt=72):
        for i in range(8):
            with k.at(0, 0, 0, turn=i*45):
                k.poly([(-.010, .004, 0), (0, .006, .036), (.010, .004, 0)], STEEL, n=(0, 1, 0))
        k.lathe([(.017, .004), (.012, .009), (0, .010)], 12, BRASS, cap=False)


@thing
def pd_chair(k):
    """Steel tube, a seat somebody has sat flat."""
    for s in (-1, 1):
        k.tube([(s*.20, .44, .19), (s*.215, 0, .22)], .011, STEEL, 7)
        k.tube([(s*.21, 0, -.22), (s*.20, .45, -.19), (s*.19, .84, -.25)], .011, STEEL, 7)
        k.tube([(s*.21, .22, .205), (s*.21, .22, -.205)], .008, STEEL, 6)
    k.box(-.21, .435, -.20, .21, .475, .21, dyed('cloth'), bevel=.016)
    with k.at(0, .64, -.215, tilt=-8):
        k.box(-.20, 0, -.022, .20, .22, .018, dyed('cloth'), bevel=.016)


@thing
def pd_drawers(k):
    """A filing cabinet: four drawers, the third of which knows its own mind."""
    k.box(-.23, 0, -.31, .23, 1.32, .30, dyed(G), 'd', bevel=.006)
    for i in range(4):
        z = .318+(.05 if i == 2 else 0)
        k.box(-.215, .035+i*.318, .30, .215, .338+i*.318, z, dyed(G), 'b', bevel=.005)
        k.box(-.05, .20+i*.318, z, .05, .212+i*.318, z+.022, STEEL, 'b', bevel=.004)
        k.box(-.045, .235+i*.318, z, .045, .272+i*.318, z+.003, CREAM, 'b')


@thing
def pd_cone(k):
    k.box(-.19, 0, -.19, .19, .03, .19, RUBBER, 'd', bevel=.01)
    k.lathe([(.135, .03), (.095, .24)], 18, (G, rgb(232, 86, 24)), cap=False)
    k.lathe([(.095, .24), (.062, .42)], 18, WHITE, cap=False)
    k.lathe([(.062, .42), (.030, .60), (.022, .60)], 18, (G, rgb(232, 86, 24)), cap=False)


@thing
def pd_case(k):
    """A suitcase with corners, on its long side."""
    k.box(-.33, 0, -.095, .33, .44, .095, dyed('cloth'), bevel=.018)
    k.boxes([(-.335, .15, -.099, .335, .162, .099), (-.335, .165, -.099, .335, .172, .099)], ('metal', rgb(120, 110, 90)))
    for x in (-.20, .20):
        k.box(x-.022, -.002, -.101, x+.022, .445, .101, HIDED)
        k.box(x-.028, .30, .10, x+.028, .345, .106, BRASS, 'b')
    for sx in (-1, 1):
        for y in (0, .40):
            for sz in (-1, 1):
                k.box(min(sx*.335, sx*.27), y-.003, min(sz*.099, sz*.05), max(sx*.335, sx*.27), y+.045, max(sz*.099, sz*.05), HIDED)
    k.tube([(-.07, .44, 0), (-.06, .475, 0), (.06, .475, 0), (.07, .44, 0)], .010, HIDED, 7)


for _n in ('pd_tag', *(f'pd_tag{_i}' for _i in range(10))):
    def _tag(k, n=_n):
        """A luggage label on a loop of string; the origin is where the string is tied."""
        k.tube([(0, 0, 0), (.012, -.03, .004), (0, -.055, .004)], .0011, ('stucco', rgb(196, 176, 130)), 4, cap=False)
        k.picture(n, -.036, -.142, .036, -.054, .006)
        k.rect(-.036, -.142, .036, -.054, .0050, ('stucco', rgb(214, 190, 140)))
    _tag.__name__ = _n
    thing(_tag)


# ---- what is on the shelves
@thing
def pd_teeth(k):
    """In a tumbler, as he must have left them on the number fourteen bus."""
    k.lathe([(0, 0), (.032, 0), (.032, .005), (.036, .095), (.034, .095)], 16, 'glass', cap=False)
    k.lathe([(0, .068), (.033, .068)][::-1], 16, (G, rgb(196, 214, 216), SHINY), cap=False)
    for y, s in ((.026, 1), (.046, -1)):
        k.tube([(.021*math.cos(a), y, .004+.021*math.sin(a)) for a in np.linspace(-.25, PI+.25, 11)], .0060, (G, rgb(208, 96, 100), SHINY), 6)
        for a in np.linspace(0, PI, 9):
            c, d = math.cos(a), math.sin(a)
            k.box(.021*c-.0027, y+(.004 if s > 0 else -.013), .004+.021*d-.0027, .021*c+.0027, y+(.013 if s > 0 else -.004), .004+.021*d+.0027, WHITE)


@thing
def pd_gnome(k):
    """Handed in by another gnome, the finder said. The finder was on his way home."""
    k.lathe([(.10, 0), (.105, .02), (.085, .05), (0, .058)], 16, (G, rgb(90, 100, 80)), cap=False)
    for s in (-1, 1):
        egg(k, (s*.034, .072, .018), (.030, .022, .052), BLACK, 10, 6)
        k.tube([(s*.036, .08, 0), (s*.036, .15, 0)], .027, (G, rgb(70, 96, 140)), 9)
    k.lathe([(.062, .13), (.078, .17), (.074, .22), (.050, .265), (.030, .28)], 16, (G, rgb(182, 40, 34), SHINY), cap=False)
    k.lathe([(.077, .158), (.080, .164), (.080, .178), (.077, .184)], 16, BLACK, cap=False)
    ball(k, .046, (G, rgb(226, 170, 140), SHINY), (0, .310, 0), 14)
    k.lathe([(.050, .322), (.040, .37), (.020, .43), (.004, .475)], 14, (G, rgb(182, 40, 34), SHINY), (0, 0, -.004), cap=False)
    egg(k, (0, .27, .030), (.040, .055, .028), WHITE, 12, 7)
    egg(k, (0, .312, .046), (.010, .009, .012), (G, rgb(220, 120, 100), SHINY), 8, 6)
    for s in (-1, 1):
        egg(k, (s*.016, .324, .041), (.0045, .0045, .003), BLACK, 6, 5)
        k.tube([(s*.066, .235, .0), (s*.098, .19, .02), (s*.070, .155, .066)], [.022, .020, .015], (G, rgb(182, 40, 34), SHINY), 8)
    k.tube([(.070, .02, .072), (.072, .36, .068)], .006, OAKD, 6)                                    # his rod; the fish is at home
    k.tube([(.072, .36, .068), (.030, .40, .16)], .003, OAKD, 5)


@thing
def pd_pike(k):
    """Stuffed, on an oak board, 91 cm: the one that did not get away. The origin is the nail behind it."""
    k.plate(rect(0, -.17, 1.02, .34), [], 0, .022, OAKD, edge=True)
    k.box(-.50, -.16, .022, .50, .16, .028, OAK, 'b', bevel=.006)
    green, belly = (G, rgb(92, 106, 58), SHINY), (G, rgb(214, 204, 152), SHINY)
    x = np.linspace(-.44, .36, 13)
    h = np.array([.012, .030, .048, .056, .064, .070, .072, .071, .066, .058, .046, .034, .026])
    a = np.linspace(-1.35, 1.35, 9)
    g = np.array([[(p, q*math.sin(t), .030+q*.62*math.cos(t)) for t in a] for p, q in zip(x, h)])
    k.sheet(g[:, 3:], green)
    k.sheet(g[:, :4], belly)
    for s in (-1, 1):                                       # the tail, and the fins far back as a pike has them
        k.poly([(.34, 0, .045), (.46, s*.085, .052), (.41, 0, .05)][::s], (G, rgb(120, 92, 44)))
        k.poly([(.22, s*.050, .05), (.31, s*.115, .056), (.32, s*.030, .05)][::s], (G, rgb(120, 92, 44)))
    k.tube([(-.445, -.004, .036), (-.34, -.010, .064)], .0028, BLACK, 5)
    ball(k, .009, (G, rgb(226, 186, 60), SHINY), (-.335, .022, .062), 10)
    ball(k, .0045, BLACK, (-.336, .022, .069), 8)
    for i in range(16):
        egg(k, (-.26+.036*i, .018*math.sin(i*2.1), .030+.044*(1-abs(i-8)/22)), (.008, .005, .003), belly, 6, 4)
    k.picture('pd_pike', -.13, -.150, .13, -.098, .0288)


@thing
def pd_tuba(k):
    """Nobody loses a tuba by accident."""
    m, n = BRASS, 22
    k.lathe([(.055, .30), (.075, .42), (.11, .55), (.17, .68), (.215, .735), (.222, .74), (.210, .735), (.160, .68), (.100, .55), (.05, .42), (0, .42)], n, m, cap=False)
    k.tube([(0, .32, 0), (-.005, .16, 0), (.05, .045, 0), (.17, .035, 0), (.245, .13, 0), (.25, .30, 0), (.24, .46, 0)], [.054, .050, .046, .040, .034, .030, .024], m, 14)
    k.tube([(.24, .46, 0), (.215, .545, 0), (.165, .555, 0), (.135, .47, 0), (.135, .22, 0), (.165, .13, 0), (.200, .17, 0), (.200, .40, .02)], [.024, .021, .019, .017, .016, .015, .014, .013], m, 10)
    for i in range(3):
        x = .062+i*.050
        k.lathe([(.020, .20), (.022, .205), (.022, .37), (.020, .375)], 12, STEEL, (x, 0, .060))
        k.lathe([(.005, .375), (.005, .405), (.014, .408), (.014, .416), (0, .418)], 10, STEEL, (x, 0, .060), cap=False)
        k.tube([(x, .24, .060), (x+.02, .24, .02)], .012, m, 8)
    k.tube([(.200, .40, .02), (.18, .48, .07), (.09, .52, .13), (.05, .52, .19)], [.012, .010, .008, .007], m, 9)
    with k.at(.05, .52, .19, turn=-20, tilt=90):
        k.lathe([(.006, -.01), (.012, .006), (.021, .024), (.018, .024), (0, .01)], 12, STEEL, cap=False)


@thing
def pd_leg(k):
    """Ash, with a strap. The bus went on; so, it seems, did he."""
    k.lathe([(.026, 0), (.030, .02), (.021, .04), (.024, .20), (.034, .30), (.052, .36), (.068, .45), (.074, .52), (.066, .52), (.054, .44), (0, .40)], 16, ('oak', rgb(206, 160, 108), SHINY), cap=False)
    k.lathe([(.031, 0), (.031, .035)], 14, RUBBER, cap=False)
    for y, r in ((.40, .062), (.485, .074)):
        k.lathe([(r, y-.012), (r+.004, y-.010), (r+.004, y+.010), (r, y+.012)], 16, HIDED, cap=False)
        k.box(-.014, y-.014, r-.002, .014, y+.014, r+.010, BRASS)


@thing
def pd_fiddle(k):
    """A violin case, lying. Inside, says the label: sandwiches."""
    p = [(-.40, -.055), (-.36, -.075), (-.12, -.080), (.06, -.125), (.30, -.130), (.40, -.085), (.40, .085), (.30, .130), (.06, .125), (-.12, .080), (-.36, .075), (-.40, .055)]
    m = (G, rgb(34, 32, 32))
    q = np.array(p)
    k.slab(q[::-1], .115, m)
    for y0, y1 in ((.0, .066), (.069, .115)):
        g = np.array([[(x, y, z) for x, z in p+p[:1]] for y in (y0, y1)])
        k.sheet(g, m, flip=False, two=True, smooth=False)
    g = np.array([[(x*1.004, y, z*1.012) for x, z in p+p[:1]] for y in (.060, .074)])
    k.sheet(g, ('metal', rgb(150, 146, 138)), two=True, smooth=False)
    k.tube([(-.07, .07, .118), (-.06, .075, .150), (.06, .075, .150), (.07, .07, .128)], .008, HIDED, 7)
    for x in (-.24, .24):
        k.box(x-.018, .055, .10 if x < 0 else .128, x+.018, .085, .112 if x < 0 else .142, BRASS)


@thing
def pd_glasses(k):
    """Small, round, amber; one scratch. Whoever lost these has not slowed down since."""
    for s in (-1, 1):
        k.tube([(s*.034+.024*math.cos(TAU*i/18), .026+.024*math.sin(TAU*i/18), 0) for i in range(19)], .0016, BRASS, 6, closed=True)
        k.poly([(s*.034+.0235*math.cos(TAU*i/18), .026+.0235*math.sin(TAU*i/18), .0008) for i in range(18)], (G, rgb(150, 76, 24), SHINY))
        k.poly([(s*.034+.0235*math.cos(TAU*i/18), .026+.0235*math.sin(TAU*i/18), -.0008) for i in range(18)][::-1], (G, rgb(150, 76, 24), SHINY))
        k.tube([(s*.058, .030, 0), (s*.063, .030, -.02), (s*.060, .029, -.10), (s*.057, .012, -.125)], .0014, BRASS, 5)
    k.tube([(-.010, .032, 0), (0, .037, .002), (.010, .032, 0)], .0016, BRASS, 5)


@thing
def pd_bike(k):
    """A lady's bicycle with a basket, the front wheel to +x."""
    m = (G, rgb(38, 92, 84), SHINY)
    for x in (-.52, .52):
        with k.at(x, .34, 0, tilt=90):
            k.lathe([(.312, -.016), (.338, -.010), (.340, 0), (.338, .010), (.312, .016), (.306, 0), (.312, -.016)], 30, RUBBER, cap=False)
            k.lathe([(.020, -.04), (.024, 0), (.020, .04)], 10, STEEL)
        k.bars([(x+.02*math.cos(TAU*i/14), .34+.02*math.sin(TAU*i/14), (.018 if i % 2 else -.018)) for i in range(14)], [(x+.308*math.cos(TAU*i/14+.12), .34+.308*math.sin(TAU*i/14+.12), 0) for i in range(14)], .0026, STEEL)
        k.tube([(x+.36*math.cos(a), .34+.36*math.sin(a), 0) for a in np.linspace(.35, PI-.2, 10)], .010, m, 6)
    bb, seat, head = (-.08, .30, 0), (-.22, .78, 0), (.36, .84, 0)
    for a, b, r in ((bb, seat, .014), (bb, (.37, .66, 0), .016), ((-.14, .52, 0), (.36, .76, 0), .012), ((-.52, .34, 0), bb, .010), ((-.52, .34, 0), seat, .009), (head, (.40, .60, 0), .016), ((.40, .60, 0), (.52, .34, 0), .012)):
        k.tube([a, b], r, m, 8)
    k.tube([seat, (-.235, .90, 0)], .011, STEEL, 7)
    egg(k, (-.23, .93, 0), (.125, .035, .085), HIDED, 12, 7)
    k.tube([head, (.345, .98, 0)], .011, STEEL, 7)
    k.tube([(.20, .98, .28), (.30, 1.00, .22), (.345, .98, 0), (.30, 1.00, -.22), (.20, .98, -.28)], .010, STEEL, 7)
    for s in (-1, 1):
        k.tube([(.28, .995, s*.235), (.16, .97, s*.292)], .015, RUBBER, 8)
    w = ('oak', rgb(196, 150, 92))
    for y in np.linspace(.74, .96, 6):                      # wicker, more or less
        k.line([(.42, y, -.15), (.66+.02*(y-.7)*4, y, -.15), (.66+.02*(y-.7)*4, y, .15), (.42, y, .15)], .010, w, closed=True)
    for z in np.linspace(-.15, .15, 7):
        k.bars([(.665, .73, z), (.42, .73, z)], [(.682, .965, z), (.42, .965, z)], .008, w)
    k.box(.42, .725, -.15, .665, .735, .15, w)
    with k.at(bb[0], bb[1], .05, tilt=90):
        k.lathe([(.075, 0), (.09, .003), (.075, .006)], 20, STEEL, cap=False)
    k.tube([(bb[0], bb[1], .06), (bb[0]+.10, bb[1]-.14, .065)], .008, STEEL, 6)
    k.box(bb[0]+.055, bb[1]-.155, .065, bb[0]+.145, bb[1]-.130, .125, RUBBER)
    k.tube([(-.10, .30, .03), (-.14, .02, .15)], .008, STEEL, 6)


@thing
def pd_swan(k):
    """A hat, or what a hat becomes when a milliner has been left alone with a swan."""
    k.lathe([(.17, 0), (.175, .006), (.10, .02), (.095, .09), (.07, .115), (0, .12)], 22, dyed('cloth'), cap=False)
    k.lathe([(.097, .022), (.100, .03), (.099, .05), (.096, .052)], 22, BLACK, cap=False)
    egg(k, (0, .135, 0), (.085, .045, .055), WHITE, 14, 8)
    k.tube([(.06, .14, 0), (.115, .17, 0), (.10, .235, 0), (.115, .275, 0), (.145, .27, 0)], [.022, .017, .013, .013, .016], WHITE, 9)
    k.tube([(.155, .268, 0), (.182, .258, 0)], [.010, .004], (G, rgb(232, 120, 40)), 7)


# ---- seven things people drop, one for each day of the week
@thing
def pd_glove(k):
    m = ('cloth', rgb(150, 40, 46))
    egg(k, (0, .013, 0), (.043, .013, .052), m, 14, 8)
    k.tube([(0, .012, .045), (0, .012, .085)], [.036, .040], m, 10)
    for i, (x, l, a) in enumerate(((-.032, .056, -14), (-.011, .068, -3), (.011, .064, 5), (.031, .050, 14))):
        t = math.radians(a)
        k.tube([(x, .012, -.040), (x+l*math.sin(t)*.6, .014, -.040-l*.6), (x+l*math.sin(t), .010, -.040-l)], [.0115, .011, .008], m, 8)
    k.tube([(.036, .012, .020), (.068, .012, -.010), (.078, .010, -.034)], [.013, .012, .009], m, 8)


@thing
def pd_whale(k):
    """A door key; its fob is a whale carved by somebody with patience and one knife."""
    egg(k, (-.03, .014, 0), (.040, .014, .018), ('oak', rgb(176, 124, 78), SHINY), 14, 8)
    for s in (-1, 1):
        k.poly([(.006, .016, 0), (.028, .024, s*.018), (.018, .017, 0)][::s], ('oak', rgb(140, 92, 56)))
        k.poly([(.006, .0155, 0), (.028, .0235, s*.018), (.018, .0165, 0)][::-s], ('oak', rgb(140, 92, 56)))
    k.tube([(-.074+.010*math.cos(TAU*i/10), .008, .010*math.sin(TAU*i/10)) for i in range(11)], .0014, STEEL, 5, closed=True)
    k.tube([(-.084, .005, .004), (-.140, .005, .022)], .0028, BRASS, 6)
    k.lathe([(.011, 0), (.011, .004)], 12, BRASS, (-.088, .003, .005))
    k.box(-.140, .003, .022, -.128, .007, .034, BRASS)


@thing
def pd_rabbit(k):
    """Knitted. One ear has been discussed with a dog."""
    m = ('cloth', rgb(196, 188, 176))
    egg(k, (0, .055, 0), (.045, .055, .038), m, 14, 8)
    egg(k, (0, .128, .006), (.034, .032, .030), m, 14, 8)
    k.tube([(-.014, .150, .0), (-.022, .200, -.008), (-.026, .235, .004)], [.012, .013, .006], m, 8)
    k.tube([(.014, .150, .0), (.024, .185, .0), (.044, .178, .018)], [.012, .012, .007], m, 8)
    for s in (-1, 1):
        egg(k, (s*.034, .014, .034), (.016, .014, .034), m, 10, 6)
        k.tube([(s*.038, .085, .012), (s*.056, .050, .028)], [.012, .010], m, 7)
        egg(k, (s*.012, .134, .034), (.004, .0045, .003), BLACK, 7, 5)
    egg(k, (0, .122, .037), (.005, .004, .003), (G, rgb(196, 110, 110)), 7, 5)
    k.lathe([(.034, .094), (.037, .097), (.037, .104), (.034, .107)], 12, ('cloth', rgb(60, 96, 150)), cap=False)


@thing
def pd_harp(k):
    """A mouth organ in C. The C is missing."""
    k.box(-.052, 0, -.014, .052, .020, .014, STEEL, bevel=.004)
    k.box(-.054, .0065, -.0145, .054, .0135, .0155, (G, rgb(150, 40, 34)))
    k.boxes([(-.045+i*.0092, .0075, .0152, -.0385+i*.0092, .0125, .0160) for i in range(10)], BLACK)


@thing
def pd_shoe(k):
    """A left dancing shoe, silver, size five."""
    m = ('chrome', rgb(206, 204, 210))
    s = np.linspace(0, 1, 9)
    w = np.array([.018, .029, .035, .035, .029, .023, .023, .027, .021])
    y = np.array([.006, .006, .006, .010, .026, .044, .056, .060, .060])
    top = np.array([.022, .040, .046, .044, .050, .066, .084, .098, .100])
    g = np.array([[(-w[i]*c, y[i]+(top[i]-y[i])*t, .115-.23*s[i]) for c, t in ((0, 0), (1, .1), (1, .9), (.82, 1), (.60, .92), (-.60, .92), (-.82, 1), (-1, .9), (-1, .1), (0, 0))] for i in range(9)])
    k.sheet(g, m, two=True)
    k.tube([(0, .056, -.098), (0, 0, -.104)], [.012, .006], m, 8)
    k.tube([(-.026, .090, -.075), (0, .108, -.045), (.026, .090, -.075)], .003, m, 6)


@thing
def pd_libbook(k):
    """Due back on the third of May 1971."""
    k.box(-.068, 0, -.098, .068, .024, .098, ('stucco', rgb(226, 216, 190)))
    k.boxes([(-.072, .024, -.102, .070, .0275, .102), (-.072, -.0005, -.102, .070, .003, .102), (-.0745, 0, -.102, -.069, .0275, .102)], ('cloth', rgb(44, 74, 60)))
    k.lying('pd_libbook', -.066, -.098, .066, .098, .0279)


@thing
def pd_flask(k):
    """Tartan, still warm, which is the worrying part."""
    k.lathe([(.040, 0), (.042, .006), (.042, .20), (.034, .222), (.026, .226)], 18, (G, rgb(168, 40, 38), SHINY), cap=False)
    for y in (.03, .075, .12, .165):
        k.lathe([(.0423, y), (.0426, y+.002), (.0426, y+.009), (.0423, y+.011)], 18, (G, rgb(28, 60, 48)), cap=False)
        k.lathe([(.0423, y+.018), (.0426, y+.019), (.0426, y+.022), (.0423, y+.023)], 18, (G, rgb(236, 206, 90)), cap=False)
    k.lathe([(.030, .222), (.034, .226), (.030, .286), (.026, .290), (0, .291)], 16, CREAM, cap=False)


@thing
def pd_tray(k):
    """What a woman has in her pockets: two pistols with a label on each, sunglasses, a small gold thing nobody has asked about."""
    k.box(-.21, 0, -.15, .21, .012, .15, (G, rgb(120, 126, 130)), 'd', bevel=.004)
    k.boxes([(-.21, .010, -.15, -.198, .045, .15), (.198, .010, -.15, .21, .045, .15), (-.198, .010, -.15, .198, .045, -.138), (-.198, .010, .138, .198, .045, .15)], (G, rgb(120, 126, 130)))
    for i, (x, z, t) in enumerate(((-.085, -.045, 24), (-.055, .055, 200))):
        with k.at(x, .012, z, turn=t):
            k.box(-.095, .004, -.013, .085, .024, .013, (G, rgb(52, 54, 58), SHINY), bevel=.004)
            k.box(-.095, .006, -.009, .088, .021, .009, STEEL)
            k.bars([(-.070, .014, 0)], [(-.092, .014, .088)], .032, HIDED, .022)
            k.tube([(-.055, .014, .010), (-.040, .014, .040), (-.075, .014, .046)], .0026, (G, rgb(52, 54, 58)), 5)
            k.lying('pd_tag', .02, .018, .092, .106, .0015)
    with k.at(.115, .013, -.06, turn=-30):
        for s in (-1, 1):
            k.tube([(s*.030+.022*math.cos(TAU*i/14), .022+.022*math.sin(TAU*i/14), 0) for i in range(15)], .0015, BRASS, 5, closed=True)
            k.poly([(s*.030+.0215*math.cos(TAU*i/14), .022+.0215*math.sin(TAU*i/14), .0005) for i in range(14)], (G, rgb(120, 62, 22), SHINY))
        k.tube([(-.008, .028, 0), (.008, .028, 0)], .0015, BRASS, 5)
    k.lathe([(.024, .013), (.026, .018), (.020, .022), (.008, .020), (0, .024)], 16, BRASS, (.12, 0, .06), cap=False)


@thing
def pd_mug(k):
    """A mug as the hatch brings it: steel, one sugar."""
    k.lathe([(0, .002), (.038, 0), (.040, .006), (.041, .086), (.038, .088), (.037, .074)], 16, STEEL, cap=False)
    k.lathe([(.037, .074), (0, .074)], 16, (G, rgb(150, 86, 44), SHINY), cap=False)
    k.tube([(.038, .072, 0), (.062, .070, 0), (.068, .046, 0), (.056, .022, 0), (.038, .020, 0)], .004, STEEL, 6)


@thing
def pd_cup(k):
    """Second place, silver plate. Its ears have been bent straight."""
    m = ('chrome', rgb(226, 226, 222))
    k.lathe([(.075, 0), (.078, .008), (.040, .022), (.016, .05), (.022, .085), (.014, .105), (.030, .13), (.085, .17), (.105, .23), (.110, .30), (.118, .315), (.112, .315), (.10, .23), (.05, .165), (0, .155)], 28, m, cap=False)
    k.lathe([(.017, .080), (.026, .088), (.017, .096)], 16, m, cap=False)
    for s in (-1, 1):
        k.tube([(s*.104, .28, 0), (s*.155, .305, 0), (s*.180, .255, 0), (s*.150, .20, 0), (s*.088, .185, 0)], [.007, .009, .009, .008, .006], m, 8)


@thing
def pd_clock(k):
    """A dial like a dinner plate; its hands are the game's. The wall is z = 0."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.205, 0), (.21, .02), (.20, .040), (.180, .048), (.176, .038)], 36, dyed(G, SHINY), cap=False)
    k.picture('d_clockface', -.178, -.178, .178, .178, .036)
    with k.at(0, 0, .0398, tilt=90):                        # the corners of the picture go under the rim
        k.lathe([(.172, 0), (.255, .0002)][::-1], 36, dyed(G), cap=False)


@thing
def pd_nick(k):
    """One stroke of a nail in plaster."""
    k.box(-.0016, -.030, 0, .0016, .030, .0008, ('stucco', rgb(118, 106, 88)), 'b')
    k.box(.0016, -.029, 0, .0030, .029, .0006, ('stucco', rgb(244, 240, 226)), 'b')


@thing
def pd_deskbell(k):
    """Brass, for one finger."""
    k.lathe([(.046, 0), (.048, .004), (.044, .010), (.012, .012)], 20, OAKD, cap=False)
    k.lathe([(.040, .013), (.041, .018), (.036, .034), (.022, .046), (.006, .050)], 20, BRASS, cap=False)
    k.lathe([(.004, .048), (.004, .058), (.010, .060), (.009, .066), (0, .068)], 12, BRASS, cap=False)


# ==================================================================================================== casualty
@thing
def cs_globe(k):
    """Opal on a chain, a green enamelled cap; the origin is the ceiling."""
    green = (G, rgb(44, 88, 72), SHINY)
    k.lathe([(.07, 0), (.066, -.02), (.02, -.04)][::-1], 16, green, cap=False)
    k.tube([(0, -.03, 0), (0, -1.08, 0)], .007, green, 6)
    k.lathe([(.12, -1.17), (.115, -1.13), (.05, -1.08), (.02, -1.05)], 18, green, cap=False)
    r = .185
    k.lathe([(r*math.sin(PI*i/11), -1.32-r*math.cos(PI*i/11)) for i in range(11)], 22, ('stucco', rgb(255, 240, 212), LIT), sharp=179, ao=.26, cap=False)


@thing
def cs_trolley(k):
    """A casualty trolley, head to -z, lying height .72: rails down, brake on, a clean sheet and a blanket folded over it."""
    fr = (G, rgb(196, 200, 204), SHINY)
    for sx in (-1, 1):
        k.tube([(sx*.27, .16, -.86), (sx*.27, .16, .86)], .018, fr, 8)
        k.tube([(sx*.27, .60, -.95), (sx*.27, .60, .95)], .018, fr, 8)
        k.tube([(sx*.33, .74, -.38), (sx*.345, .80, -.36), (sx*.345, .80, .52), (sx*.33, .74, .54)], .011, STEEL, 7)
        for z in (-.30, .08, .46):
            k.tube([(sx*.30, .60, z), (sx*.345, .80, z)], .008, STEEL, 6)
        for z in (-.72, .72):
            wheel(k, sx*.27, .075, z, .075, .035)
            k.tube([(sx*.27, .075, z), (sx*.27, .16, z)], .014, STEEL, 7)
    for z in (-.72, .72):
        k.tube([(-.27, .16, z), (.27, .16, z)], .014, fr, 7)
        k.bars([(-.20, .17, z*.8), (.20, .17, z*.8)], [(-.20, .60, z*.45), (.20, .60, z*.45)], .034, fr)
    k.tube([(-.22, .60, .97), (-.22, .84, 1.00), (.22, .84, 1.00), (.22, .60, .97)], .013, STEEL, 7)
    k.tube([(-.24, .60, -.97), (-.24, .92, -1.01), (.24, .92, -1.01), (.24, .60, -.97)], .013, STEEL, 7)
    k.box(-.31, .605, -.34, .31, .715, .96, LINEN, bevel=.035)
    with k.at(0, .62, -.33, tilt=22):                        # the head end is raised
        k.box(-.31, -.01, -.66, .31, .10, .02, LINEN, bevel=.035)
        k.box(-.25, .095, -.62, .25, .175, -.24, ('cloth', rgb(246, 248, 246)), bevel=.036)
    k.box(-.325, .56, .10, .325, .728, .93, BLANKET, 'd', bevel=.018)
    k.box(-.328, .56, .02, .328, .734, .14, LINEN, 'd', bevel=.012)
    k.boxes([(-.328, .64, z, .328, .7295, z+.012) for z in (.70, .76)], ('cloth', rgb(196, 214, 216)), 'd')


@thing
def cs_drip(k):
    """A stand, a bag, a line that goes where it is told."""
    for i in range(5):
        a = i*TAU/5+.3
        k.tube([(0, .09, 0), (.24*math.cos(a), .055, .24*math.sin(a))], .010, STEEL, 6)
        wheel(k, .24*math.cos(a), .026, .24*math.sin(a), .025, .018, n=10)
    k.tube([(0, .08, 0), (0, 1.92, 0)], .010, STEEL, 8)
    k.tube([(-.10, 1.90, 0), (-.08, 1.86, 0), (0, 1.90, 0), (.08, 1.86, 0), (.10, 1.90, 0)], .005, STEEL, 6)
    k.box(-.140, 1.62, -.016, -.030, 1.84, .016, ('stucco', rgb(216, 230, 234), SHINY), bevel=.014)
    k.picture('cs_bag', -.128, 1.64, -.042, 1.80, .0165)
    k.tube([(-.085, 1.62, 0), (-.085, 1.55, 0)], .010, ('stucco', rgb(226, 236, 238), SHINY), 8)
    k.tube([(-.085, 1.55, 0), (-.05, 1.2, .03), (.05, .95, .08), (.02, .86, .16)], .003, ('stucco', rgb(226, 236, 238)), 5)


@thing
def cs_monitor(k):
    """Nineteen kilos of beige, and a green line that is glad to see you."""
    k.box(-.17, 0, -.16, .17, .27, .14, (G, rgb(214, 206, 184)), bevel=.012)
    k.box(-.155, .015, .14, .155, .255, .150, (G, rgb(70, 72, 70)), 'b', bevel=.004)
    k.picture('cs_trace', -.115, .085, .115, .240, .1505, flags=ALWAYS)
    for i in range(5):
        with k.at(-.11+i*.055, .048, .150, tilt=90):
            k.lathe([(.013, 0), (.012, .012), (0, .013)], 10, (G, rgb(216, 212, 200)), cap=False)
    k.tube([(-.10, .27, -.02), (-.09, .31, -.02), (.09, .31, -.02), (.10, .27, -.02)], .008, BLACK, 6)


@thing
def cs_lamp(k):
    """An examination lamp on its own arm, from a wall: the origin is the wall, it looks down at +z .7."""
    k.box(-.05, -.09, 0, .05, .09, .05, CREAM, 'b', bevel=.01)
    k.tube([(0, .04, .05), (0, .16, .30)], .012, CREAM, 8)
    k.tube([(0, .16, .30), (0, .05, .64)], .010, CREAM, 8)
    ball(k, .022, CREAM, (0, .16, .30), 10)
    with k.at(0, .03, .68, tilt=18):
        k.lathe([(.105, -.05), (.098, .0), (.050, .05), (.020, .06)], 20, CREAM, cap=False)
        k.lathe([(0, -.038), (.096, -.038)], 20, ('stucco', rgb(248, 250, 255), LIT), ao=.55, cap=False)


@thing
def cs_bin(k):
    """For needles; yellow, and quite serious about it."""
    k.lathe([(.085, 0), (.095, .008), (.105, .24), (.112, .245), (.112, .262), (.06, .275), (0, .276)], 16, (G, rgb(236, 190, 40), SHINY), cap=False)
    k.picture('cs_sharps', -.06, .07, .06, .19, .1035)


@thing
def cs_boxes(k):
    """Three sizes of glove, of which the middle one is empty."""
    for i, c in enumerate((rgb(130, 170, 196), rgb(150, 190, 150), rgb(214, 170, 176))):
        k.box(-.12, i*.082, -.06, .12, .078+i*.082, .06, (G, c), bevel=.002)
        k.box(-.075, .026+i*.082, .06, .075, .056+i*.082, .0605, BLACK, 'b')
        if i != 1:
            k.sheet([[(-.045, .030+i*.082, .058), (-.02, .052+i*.082, .070)], [(0, .026+i*.082, .092), (.01, .050+i*.082, .098)], [(.045, .032+i*.082, .060), (.03, .054+i*.082, .070)]], LINEN, two=True, smooth=False)


@thing
def cs_steel(k):
    """The dressing trolley: two shelves of steel, bowls, rolls, scissors that nobody may borrow."""
    for sx in (-1, 1):
        for sz in (-1, 1):
            k.tube([(sx*.29, .07, sz*.20), (sx*.29, .92, sz*.20)], .011, STEEL, 7)
            wheel(k, sx*.29, .036, sz*.20, .036, .022, n=12)
    for y in (.30, .86):
        k.box(-.30, y, -.21, .30, y+.012, .21, STEEL, bevel=.003)
        k.boxes([(-.30, y+.012, -.21, .30, y+.045, -.202), (-.30, y+.012, .202, .30, y+.034, .21), (-.30, y+.012, -.202, -.292, y+.034, .202), (.292, y+.012, -.202, .30, y+.034, .202)], STEEL)
    for x, z, r in ((-.18, -.07, .075), (.16, .08, .055)):
        k.lathe([(r*.5, .874), (r*.9, .895), (r, .925), (r*.94, .925), (r*.8, .898), (0, .880)], 18, STEEL, (x, 0, z), cap=False)
    for i in range(4):                                       # rolls of bandage
        k.lathe([(.027, .874), (.028, .876), (.028, .936), (.006, .938)], 14, LINEN, (.0+.06*(i % 2), 0, -.10+.062*(i//2)), cap=False)
    k.box(-.23, .874, .06, -.05, .914, .16, WHITE, bevel=.004)
    k.picture('cs_plaster', -.225, .878, -.055, .910, .1605)
    k.tube([(.06, .876, .17), (.16, .876, .13)], .003, STEEL, 5)
    k.tube([(.06, .876, .13), (.16, .876, .17)], .003, STEEL, 5)
    k.box(-.26, .312, -.17, .02, .42, .14, WHITE, bevel=.005)
    k.box(.05, .312, -.16, .26, .39, .15, (G, rgb(120, 170, 190)), bevel=.005)


@thing
def cs_wheelchair(k):
    """Property of the Infirmary, says the back. It has been to the races twice."""
    navy = ('cloth', rgb(34, 52, 84))
    for s in (-1, 1):
        with k.at(s*.30, .30, -.10, roll=90):
            k.lathe([(.278, -.014), (.298, -.010), (.300, 0), (.298, .010), (.278, .014), (.272, 0), (.278, -.014)], 30, RUBBER, cap=False)
            k.lathe([(.255, -s*.030), (.262, -s*.034), (.255, -s*.038), (.248, -s*.034), (.255, -s*.030)], 28, STEEL, cap=False)
            k.lathe([(.02, -.03), (.024, 0), (.02, .03)], 10, STEEL)
        k.bars([(s*.30, .30, -.10)]*14, [(s*.30, .30+.274*math.cos(TAU*i/14), -.10+.274*math.sin(TAU*i/14)) for i in range(14)], .0028, STEEL)
        wheel(k, s*.27, .09, .34, .09, .026)
        k.tube([(s*.245, .92, -.28), (s*.245, .88, -.16), (s*.245, .16, -.14), (s*.245, .18, .34)], .012, STEEL, 7)
        k.tube([(s*.245, .72, -.15), (s*.245, .72, .16), (s*.245, .46, .22), (s*.245, .18, .34), (s*.20, .12, .48)], .012, STEEL, 7)
        k.box(s*.245-.028, .715, -.12, s*.245+.028, .745, .14, RUBBER, bevel=.01)
        k.tube([(s*.245, .92, -.28), (s*.245, .92, -.37)], .015, RUBBER, 8)
        k.box(s*.12-.07, .105, .45, s*.12+.07, .115, .58, STEEL)
    k.box(-.235, .455, -.15, .235, .475, .24, navy)
    k.box(-.235, .50, -.165, .235, .87, -.150, navy)
    with k.at(0, 0, -.1655, turn=180):
        k.picture('cs_property', -.14, .64, .14, .74, 0)
    k.bars([(-.235, .20, -.10), (.235, .20, -.10)], [(.235, .45, .10), (-.235, .45, .10)], .016, STEEL)


@thing
def cs_crutches(k):
    """A pair, leaning; the origin is the foot of the wall behind them."""
    for x, a in ((-.05, 4), (.08, -3)):
        with k.at(x, 0, .20, tilt=-9, roll=a):
            for s in (-1, 1):
                k.tube([(0, .28, 0), (s*.030, .52, 0), (s*.045, 1.16, 0)], .010, ('oak', rgb(206, 164, 110), SHINY), 7)
            k.tube([(0, .02, 0), (0, .50, 0)], .011, ('oak', rgb(206, 164, 110), SHINY), 7)
            k.tube([(-.045, .84, 0), (.045, .84, 0)], .013, ('oak', rgb(150, 104, 68)), 8)
            k.tube([(-.085, 1.17, 0), (0, 1.155, 0), (.085, 1.17, 0)], .020, HIDED, 8)
            k.lathe([(.018, 0), (.020, .008), (.014, .045)], 10, RUBBER)


@thing
def cs_flowers(k):
    """From somebody who asked what one brings."""
    r = Random(4)
    k.lathe([(.040, 0), (.046, .01), (.040, .09), (.052, .15), (.049, .15), (.036, .09), (0, .02)], 16, 'glass', cap=False)
    k.lathe([(.038, .010), (.037, .085), (0, .086)], 14, (G, rgb(168, 190, 178), SHINY), cap=False)
    for i in range(11):
        a, d = i*2.4, .03+.055*r.random()
        x, z, y = d*math.cos(a)*1.4, d*math.sin(a)*1.4, .27+.10*r.random()
        k.tube([(d*.2*math.cos(a), .03, d*.2*math.sin(a)), (x*.6, y*.7, z*.6), (x, y, z)], .0022, (G, rgb(70, 110, 56)), 4)
        c = (rgb(240, 200, 60), rgb(236, 120, 130), rgb(246, 242, 236), rgb(214, 90, 60))[i % 4]
        with k.at(x, y, z, turn=r.random()*90, tilt=30*math.sin(a), roll=30*math.cos(a)):
            for j in range(7):
                with k.at(0, 0, 0, turn=j*360/7):
                    k.quads([[(-.007, .002, .004), (.007, .002, .004), (.010, .010, .030), (-.010, .010, .030)]], ('cloth', c), two=True)
            ball(k, .008, (G, rgb(210, 150, 40)), (0, .005, 0), 8, steps=5)
    for i in range(7):
        a = i*.9
        k.quads([[(0, .12, 0), (.02*math.cos(a+1), .20, .02*math.sin(a+1)), (.09*math.cos(a), .25, .09*math.sin(a)), (.02*math.cos(a-1), .20, .02*math.sin(a-1))]], (G, rgb(84, 122, 62)), two=True)


@thing
def cs_grapes(k):
    """Every hospital has these. Nobody has ever seen them being bought."""
    k.lathe([(.05, 0), (.095, .020), (.115, .048), (.110, .048), (.090, .026), (0, .010)], 20, WHITE, cap=False)
    r = Random(7)
    for i in range(38):
        a, d = r.random()*TAU, .075*math.sqrt(r.random())
        ball(k, .0125, (G, rgb(112, 132, 52) if i % 5 else rgb(140, 156, 74), SHINY), (d*math.cos(a), .030+.045*(1-d/.08)+.012*r.random(), d*math.sin(a)), 8, steps=5)
    k.tube([(0, .06, 0), (.02, .105, .01), (.05, .115, .0)], .003, (G, rgb(110, 90, 50)), 5)


@thing
def cs_post(k):
    """TAKE A NUMBER: a red drum with a paper tongue, on a post."""
    k.lathe([(.17, 0), (.175, .008), (.16, .025), (.03, .035)], 24, STEEL, cap=False)
    k.tube([(0, .02, 0), (0, 1.02, 0)], .022, STEEL, 12)
    with k.at(0, 1.17, .015, tilt=90):
        k.lathe([(.12, -.045), (.135, -.040), (.135, .030), (.120, .045), (0, .046)], 28, RED, cap=False)
        k.lathe([(0, -.0455), (.12, -.0455)], 28, RED, cap=False)
    k.box(-.05, 1.00, -.03, .05, 1.06, .055, RED, bevel=.012)
    k.picture('cs_take', -.075, 1.125, .075, 1.245, .0625)
    k.quads([[(-.022, 1.012, .062), (.022, 1.012, .062), (.022, 1.050, .057), (-.022, 1.050, .057)]], ('stucco', rgb(246, 240, 214)), two=True)
    k.box(-.20, 1.42, -.006, .20, 1.70, .006, (G, rgb(38, 66, 110), SHINY), bevel=.004)
    k.tube([(0, 1.29, 0), (0, 1.43, 0)], .012, STEEL, 8)
    k.picture('cs_takeup', -.19, 1.43, .19, 1.69, .0068)


@thing
def cs_cup(k):
    """A brown plastic cup, ribbed, too hot everywhere but where one drinks."""
    k.lathe([(0, .001), (.023, 0), (.0245, .004), (.034, .082), (.0355, .083), (.034, .086), (.0325, .082), (.0235, .010), (0, .009)], 16, (G, rgb(150, 98, 56)), cap=False)
    for y in (.030, .040, .050):
        r = .0245+(.034-.0245)*y/.082
        k.lathe([(r, y-.002), (r+.0012, y), (r, y+.002)], 16, (G, rgb(150, 98, 56)), cap=False)


for _i, (_n, _c) in enumerate((('cs_tea', rgb(176, 104, 54)), ('cs_soup', rgb(120, 70, 30)), ('cs_water', rgb(196, 204, 200)))):
    def _full(k, c=_c):
        cs_cup(k)
        k.lathe([(.0325, .070), (0, .070)], 16, (G, c, SHINY), cap=False)
    _full.__name__ = _n
    thing(_full)


@thing
def cs_stream(k):
    k.tube([(0, 0, 0), (.0005, -.05, 0), (0, -.11, 0)], [.0022, .0028, .0024], (G, rgb(150, 92, 50), SHINY), 6, cap=False)


@thing
def cs_biscuits(k):
    """Tolliver's Rich Tea, laid out as if somebody were coming."""
    k.lathe([(0, .003), (.075, .004), (.11, .016), (.108, .019), (.074, .008), (0, .007)], 22, WHITE, cap=False)
    r = Random(2)
    for i in range(9):
        a = i*TAU/8
        d = .052 if i < 8 else 0.
        with k.at(d*math.cos(a), .010+.004*(i % 2)+(.006 if i == 8 else 0), d*math.sin(a), r.random()*360, r.uniform(4, 12) if i < 8 else 2):
            k.lathe([(.031, 0), (.0325, .002), (.032, .006), (0, .0066)], 14, ('stucco', rgb(222, 178, 112)), cap=False)
            k.boxes([(-.012+.012*u, .0066, -.012+.012*v, -.0095+.012*u, .0070, -.0095+.012*v) for u in range(3) for v in range(3)], ('stucco', rgb(160, 110, 60)), 'd')


@thing
def cs_biscuit(k):
    k.lathe([(.031, 0), (.0325, .002), (.032, .006), (0, .0066)], 14, ('stucco', rgb(222, 178, 112)), cap=False)


@thing
def cs_whale(k):
    """A whale on rockers, .95 long, ridden by three generations with a temperature."""
    b, w = (G, rgb(58, 116, 158), SHINY), (G, rgb(236, 232, 220), SHINY)
    n = 13
    s = np.linspace(0, 1, n)
    r = np.array([.02, .12, .165, .185, .190, .184, .168, .144, .114, .084, .060, .042, .03])
    y = .36+.10*np.clip((s-.55)/.45, 0, 1)**2
    a = np.linspace(-PI, 0, 9)
    up = np.array([[(-.46+.86*s[i], y[i]+r[i]*math.sin(-t)*.95, r[i]*.86*math.cos(t)) for t in a] for i in range(n)])
    dn = np.array([[(-.46+.86*s[i], y[i]+r[i]*math.sin(t)*.95, r[i]*.86*math.cos(t)) for t in a] for i in range(n)])
    k.sheet(up, b, flip=True)
    k.sheet(dn, w)
    for e in (-1, 1):
        k.quads([[(.34, .455, 0), (.46, .55, e*.05), (.56, .60, e*.17), (.47, .50, 0)]], b, two=True)
        egg(k, (-.30, .385, e*.138), (.017, .017, .010), BLACK, 9, 6)
        k.tube([(-.06, .27, e*.15), (.02, .23, e*.24), (.10, .235, e*.25)], [.030, .024, .010], b, 8)
        k.tube([(-.42, .085, e*.16), (-.25, .030, e*.17), (0, .014, e*.175), (.25, .030, e*.17), (.42, .085, e*.16)], .017, ('oak', rgb(196, 140, 84), SHINY), 8)
        for x in (-.20, .20):
            k.tube([(x, .025, e*.172), (x*.8, .24, e*.085)], .014, ('oak', rgb(196, 140, 84), SHINY), 7)
    k.tube([(-.17, .56, -.12), (-.17, .57, .12)], .013, ('oak', rgb(196, 140, 84), SHINY), 8)
    k.tube([(-.17, .50, 0), (-.17, .57, 0)], .014, ('oak', rgb(196, 140, 84), SHINY), 8)
    k.box(-.06, .525, -.10, .16, .560, .10, ('cloth', rgb(196, 60, 50)), bevel=.014)
    k.tube([(-.445, .32, .055), (-.40, .30, .10), (-.32, .315, .145)], .004, BLACK, 5)


@thing
def cs_beads(k):
    """The bead maze every waiting room has: three wires, and a red bead that will not go round the last bend."""
    k.box(-.17, 0, -.11, .17, .025, .11, ('oak', rgb(210, 170, 116), SHINY), bevel=.008)
    for i, (c, f) in enumerate(((rgb(196, 40, 40), 1.), (rgb(40, 90, 170), 1.6), (rgb(236, 190, 50), 2.2))):
        t = np.linspace(0, 1, 25)
        z = -.07+.07*i
        p = [(-.14+.28*u, .025+.20*math.sin(PI*u)**.6*(1+.22*math.sin(f*TAU*u+i)), z+.035*math.sin(f*PI*u*2)) for u in t]
        k.tube(p, .0030, (G, c, SHINY), 6)
        for j in range(5):
            q = p[4+j*2+(9 if i == 1 else 0)]
            ball(k, .013, (G, (rgb(196, 40, 40), rgb(60, 140, 80), rgb(236, 190, 50), rgb(40, 90, 170), rgb(230, 120, 40))[(i+j) % 5], SHINY), q, 10, steps=6)


@thing
def cs_blocks(k):
    r = Random(9)
    c = [rgb(196, 50, 44), rgb(50, 100, 170), rgb(236, 190, 50), rgb(70, 140, 80), rgb(226, 214, 186)]
    for i, (x, z, y, t) in enumerate(((0, 0, 0, 8), (.075, .01, 0, 30), (.035, .005, .062, 20), (-.10, .09, 0, 50), (.14, .13, 0, 70), (-.03, .15, 0, 12), (.035, .0, .124, 60))):
        with k.at(x, y, z, turn=t):
            k.box(-.030, 0, -.030, .030, .060, .030, (G, c[i % 5], SHINY), bevel=.004)
            k.picture(f'cs_abc{i % 4}', -.022, .008, .022, .052, .0303)


@thing
def cs_chairlet(k):
    """A chair for somebody of four."""
    for x in (-.12, .12):
        k.tube([(x, 0, .12), (x*.95, .27, .10)], .012, dyed(G, SHINY), 7)
        k.tube([(x, 0, -.13), (x*.95, .27, -.11), (x*.9, .52, -.15)], .012, dyed(G, SHINY), 7)
    k.box(-.14, .265, -.13, .14, .290, .13, dyed(G, SHINY), bevel=.01)
    k.box(-.125, .40, -.155, .125, .52, -.130, dyed(G, SHINY), bevel=.01)


@thing
def cs_teddy(k):
    """Admitted in 1988 with a loose arm. He has been held under observation ever since."""
    m, p = ('cloth', rgb(176, 122, 70)), ('cloth', rgb(216, 176, 126))
    egg(k, (0, .105, 0), (.075, .090, .062), m, 16, 9)
    egg(k, (0, .230, .008), (.060, .055, .054), m, 16, 9)
    egg(k, (0, .218, .052), (.026, .020, .020), p, 12, 7)
    egg(k, (0, .226, .070), (.008, .006, .005), BLACK, 8, 5)
    for s in (-1, 1):
        egg(k, (s*.044, .278, .0), (.021, .021, .011), m, 10, 7)
        egg(k, (s*.020, .242, .054), (.0055, .0055, .004), BLACK, 8, 5)
        egg(k, (s*.050, .024, .070), (.027, .024, .060), m, 12, 7)
        k.tube([(s*.066, .165, .008), (s*.098, .120, .030), (s*.092, .085, .058)], [.022, .022, .018], m if s < 0 else LINEN, 9)
    k.lathe([(.0605, .245), (.0625, .248), (.0615, .268), (.056, .272)], 18, LINEN, (0, 0, .006), cap=False)
    k.box(-.006, .240, .062, .022, .246, .066, (G, rgb(196, 40, 40)))
    k.box(.005, .229, .062, .011, .257, .066, (G, rgb(196, 40, 40)))


@thing
def cs_truck(k):
    k.box(-.10, .035, -.045, .10, .055, .045, (G, rgb(40, 90, 160), SHINY), bevel=.004)
    k.box(.035, .055, -.042, .10, .125, .042, (G, rgb(196, 44, 40), SHINY), bevel=.008)
    k.box(-.10, .055, -.045, .025, .100, .045, (G, rgb(236, 190, 50), SHINY), bevel=.006)
    k.box(.098, .080, -.034, .1015, .112, .034, (G, rgb(170, 200, 210), SHINY), 'l')
    for x in (-.065, .065):
        for z in (-.046, .046):
            wheel(k, x, .028, z, .028, .016, hub=(G, rgb(230, 226, 214)), n=14)


for _i, (_c, _d) in enumerate(((rgb(236, 130, 40), rgb(250, 240, 226)), (rgb(90, 130, 200), rgb(236, 210, 80)), (rgb(226, 206, 90), rgb(70, 74, 90)), (rgb(196, 70, 66), rgb(240, 226, 210)))):
    def _fish(k, c=_c, d=_d, i=_i):
        """Looks to +x, .11 long."""
        m, e = (G, c, SHINY), (G, d, SHINY)
        s = np.linspace(0, 1, 9)
        r = np.array([.002, .012, .019, .023, .023, .019, .013, .007, .004])*(1.25 if i == 2 else 1.)
        a = np.linspace(0, TAU, 11)
        g = np.array([[(.048-.088*u, q*math.sin(t), q*.42*math.cos(t)) for t in a] for u, q in zip(s, r)])
        for j in range(8):
            k.sheet(g[j:j+2], e if j in ((3, 6), (2, 5), (3, 5), (4,))[i] else m, two=True, along=True)
        for w in (1, -1):
            k.quads([[(-.038, .003, 0), (-.064, .020, .002*w), (-.058, 0, 0), (-.038, -.003, 0)], [(-.038, .003, 0), (-.058, 0, 0), (-.064, -.020, -.002*w), (-.038, -.003, 0)]], m, two=True)
            egg(k, (.034, .004, w*.0062), (.0032, .0032, .0016), BLACK, 6, 4)
        k.quads([[(.018, .021, 0), (.004, .036, 0), (-.020, .030, 0), (-.018, .015, 0)], [(.004, -.021, 0), (-.012, -.032, 0), (-.022, -.026, 0), (-.016, -.015, 0)]], m, two=True)
    _fish.__name__ = f'cs_fish{_i}'
    thing(_fish)


@thing
def cs_bubble(k):
    ball(k, .0035, ('stucco', rgb(226, 244, 246), SHINY), n=8, steps=5)


@thing
def cs_telly(k):
    """Hung from the ceiling corner by the caretaker, who has the knob. Its tube is the game's; the origin is the middle of the glass."""
    k.box(-.30, -.27, -.40, .30, .24, -.03, (G, rgb(44, 42, 44)), bevel=.03)
    k.plate(rect(0, -.265, .60, .50), [rect(-.03, -.205, .45, .39)], -.06, 0, (G, rgb(58, 56, 58), SHINY), edge=True)
    k.rect(-.255, -.205, .195, .185, -.012, (G, rgb(24, 30, 30), SHINY))
    for y in (.13, .06):
        with k.at(.245, y, 0, tilt=90):
            k.lathe([(.022, 0), (.020, .012), (0, .013)], 12, STEEL, cap=False) if y > .1 else k.lathe([(.006, 0), (.006, .008), (0, .009)], 8, DARK, cap=False)
    k.boxes([(.215, -.20+i*.018, 0, .275, -.192+i*.018, .003) for i in range(9)], DARK, 'b')
    k.boxes([(-.32, -.31, -.38, .32, -.275, -.06), (-.32, -.31, -.38, -.30, .10, -.34), (.30, -.31, -.38, .32, .10, -.34)], GREY)
    k.tube([(0, .20, -.34), (0, .62, -.42)], .022, GREY, 8)


@thing
def cs_curtail(k):
    """A curtain pushed to one side, 2.05 long; the origin is on the rail."""
    n, r = 26, Random(6)
    x = [-.17+.34*i/n for i in range(n+1)]
    z = [(.055 if i % 2 else -.055)*(1+.3*r.random()) for i in range(n+1)]
    g = np.array([[(a*f+.0*b, y, b*f) for y, f in ((-.03, .72), (-.30, .86), (-1.2, .96), (-2.05, 1.06))] for a, b in zip(x, z)])
    with k.papered('cs_curtain', .56):
        k.sheet(g, None, two=True, smooth=False)
    k.boxes([(a*.72-.003, -.03, -.004, a*.72+.003, .0, .004) for a in x[::3]], STEEL)


@thing
def cs_magazines(k):
    """1994, 1991, a 1987 with the recipe torn out."""
    r = Random(12)
    for i in range(6):
        with k.at(r.uniform(-.05, .05), i*.005, r.uniform(-.03, .03), r.uniform(-24, 24)):
            k.box(-.105, 0, -.148, .105, .005, .148, ('stucco', rgb(226, 222, 210)), 'd')
            if i == 5:
                k.lying('cs_mag', -.105, -.148, .105, .148, .0060)


@thing
def cs_leaflets(k):
    """A rack of advice; the origin is on the wall."""
    k.box(-.31, 0, 0, .31, .92, .02, OAK, 'b', bevel=.004)
    for j in range(3):
        k.box(-.31, .03+j*.29, .02, .31, .045+j*.29, .085, OAK, 'b')
        k.box(-.31, .045+j*.29, .078, .31, .105+j*.29, .085, OAK)
        for i in range(4):
            with k.at(-.23+i*.153, .046+j*.29, .040, tilt=-7):
                k.box(-.055, 0, 0, .055, .215, .016, WHITE, bevel=.001)
                k.picture(f'cs_leaf{(j*4+i) % 8}', -.055, 0, .055, .215, .0165)
