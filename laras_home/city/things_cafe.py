"""Small things of the Copper Kettle (places_cafe.py): kettles, cakes, a machine called Gina, marble, zinc. See room_things.py."""
import math
from random import Random

import numpy as np

import paint_cafe  # noqa: F401
from kit import rgb
from room_kit import LIT, SHINY
from room_things import BLACK, BRASS, PI, STEEL, TAU, dyed, thing

COPPER = ('chrome', rgb(232, 138, 92))
OLDCOPPER = ('chrome', rgb(188, 106, 72))
TIN = ('chrome', rgb(196, 194, 188))
ZINC = ('metal', rgb(150, 156, 158))
IRON = ('gloss', rgb(22, 24, 24))
GREEN = ('gloss', rgb(26, 62, 48), SHINY)
CREAMY = ('gloss', rgb(238, 230, 208), SHINY)
CHINA = ('gloss', rgb(246, 243, 234), SHINY)
WOOD, DARK = ('oak', rgb(150, 98, 62), SHINY), ('oak', rgb(92, 58, 40), SHINY)
MARBLE = ('@ck_marble', None, SHINY)
TEA, COFFEE = ('gloss', rgb(150, 76, 30), SHINY), ('gloss', rgb(58, 32, 20), SHINY)


def ball(k, r, m, c=(0, 0, 0), n=16, lo=0., hi=1., squash=1.):
    k.lathe([(r*math.sin(PI*(lo+(hi-lo)*i/10)), -r*squash*math.cos(PI*(lo+(hi-lo)*i/10))) for i in range(11)], n, m, c, sharp=179, cap=False)


# ---------------------------------------------------------------------------------------------------- copper
@thing
def ck_kettle(k):
    """The shape on the sign: wide, flat in the shoulder, a spout like a swan that has thought better of it."""
    k.lathe([(.098, 0), (.112, .006), (.128, .05), (.132, .085), (.122, .125), (.094, .152), (.060, .163)], 26, COPPER, cap=False)
    k.lathe([(.100, .001), (.103, .012), (.100, .02)], 26, OLDCOPPER, cap=False)
    k.lathe([(.062, .161), (.060, .168), (.040, .178), (.012, .182), (.008, .190), (.017, .198), (.018, .208), (.010, .216), (0, .217)], 20, COPPER, cap=False)
    k.tube([(.108, .055, 0), (.150, .075, 0), (.172, .115, 0), (.182, .150, 0), (.202, .168, 0)], [.030, .023, .017, .013, .0125], COPPER, 10)
    for s in (-1, 1):
        k.box(s*.052-.010, .150, -.006, s*.052+.010, .172, .006, BRASS, bevel=.003)
    k.tube([(-.054, .165, 0), (-.070, .235, 0), (-.048, .292, 0), (0, .305, 0), (.048, .292, 0), (.070, .235, 0), (.054, .165, 0)], .0062, BRASS, 8)
    k.tube([(-.036, .299, 0), (0, .306, 0), (.036, .299, 0)], .0125, BLACK, 9)


@thing
def ck_kettle_tall(k):
    """A chocolate pot, or what the auctioneer said was one."""
    k.lathe([(.080, 0), (.084, .008), (.070, .16), (.054, .235), (.056, .245)], 22, COPPER, cap=False)
    k.lathe([(.058, .243), (.050, .262), (.020, .278), (.010, .284), (.012, .298), (0, .304)], 18, OLDCOPPER, cap=False)
    k.tube([(.060, .19, 0), (.095, .225, 0), (.108, .250, 0)], [.022, .013, .010], COPPER, 9)
    k.tube([(0, .13, .070), (0, .13, .115)], .008, BRASS, 7)
    k.tube([(0, .13, .11), (0, .135, .26)], [.011, .013], DARK, 9)


@thing
def ck_jug(k):
    k.lathe([(.062, 0), (.070, .006), (.082, .06), (.070, .12), (.048, .155), (.050, .185), (.058, .20)], 20, COPPER, cap=False)
    k.lathe([(.054, .198), (.046, .18), (.045, .16), (0, .158)], 18, OLDCOPPER, cap=False)
    k.tube([(-.050, .185, 0), (-.105, .175, 0), (-.112, .10, 0), (-.078, .055, 0)], .0065, COPPER, 8)


@thing
def ck_pan(k):
    """Hung by its handle; the origin is the nail."""
    with k.at(0, -.44, .012, tilt=90):
        k.lathe([(.130, 0), (.127, .044), (.118, .052), (0, .053)], 30, COPPER, cap=False)      # its bottom to the room, which is where one looks
    k.bars([(0, -.31, .02)], [(0, -.012, .012)], .022, IRON, .007)
    k.tube([(.010*math.cos(TAU*i/10), -.004+.010*math.sin(TAU*i/10), .010) for i in range(11)], .003, IRON, 5, closed=True)


@thing
def ck_tub(k):
    """A preserving pan, grown into a pot for a fern."""
    k.lathe([(.12, 0), (.15, .01), (.175, .16), (.182, .17), (.175, .175)], 24, COPPER, cap=False)
    k.lathe([(.17, .165), (0, .16)], 20, ('soil', rgb(80, 60, 44)), cap=False)
    r = Random(8)
    for i in range(46):                                     # fronds, each a strip that hangs over
        a, l, h = r.random()*TAU, r.uniform(.26, .50), r.uniform(.14, .34)
        p = [(math.cos(a)*l*t, .165+h*4*t*(1-t*.86), math.sin(a)*l*t) for t in np.linspace(0, 1, 7)]
        side = np.array([-math.sin(a), 0, math.cos(a)])
        w = [.006, .024, .034, .036, .030, .018, .002]
        g = np.array([[np.array(q)+side*w[i]*s-(np.array([0, .008*abs(s), 0])) for s in (-1, 0, 1)] for i, q in enumerate(p)])
        k.sheet(g, ('cloth', rgb(int(r.uniform(52, 78)), int(r.uniform(92, 126)), int(r.uniform(40, 58)))), two=True)


# ---------------------------------------------------------------------------------------------------- Gina
@thing
def ck_machine(k):
    """Gina: a lever machine of 1961 out of the officers' mess of a ship that no longer sails. 0.96 wide, the customers' side is -z."""
    k.boxes([(sx*.40-.022, 0, sz*.17-.022, sx*.40+.022, .05, sz*.17+.022) for sx in (-1, 1) for sz in (-1, 1)], BLACK)
    k.box(-.47, .05, -.23, .47, .14, .25, STEEL, bevel=.012)                                        # the tray
    k.boxes([(-.43+.0215*i, .1385, .02, -.4185+.0215*i, .1425, .235) for i in range(41)], BLACK)
    for x in (-.44, .44):
        k.box(x-.025, .14, -.21, x+.025, .40, -.02, STEEL, bevel=.010)
    with k.at(0, .455, -.075, roll=90):                     # the boiler, lying: copper under chrome bands
        k.lathe([(.02, -.475), (.10, -.472), (.140, -.455), (.150, -.43)], 30, STEEL, cap=False)
        k.lathe([(.150, -.43), (.150, .43)], 30, COPPER, cap=False)
        k.lathe([(.150, .43), (.140, .455), (.10, .472), (.02, .475)], 30, STEEL, cap=False)
        for y in (-.43, -.14, .14, .43):
            k.lathe([(.151, y-.014), (.156, y-.010), (.156, y+.010), (.151, y+.014)], 30, STEEL, cap=False)
        for y in (-.476, .476):
            k.lathe([(.0, y-.006), (.03, y-.004), (.03, y+.004), (0, y+.006)], 16, BRASS, cap=False)
    k.box(-.45, .30, -.236, .45, .60, -.222, GREEN, bevel=.006)                                      # her face to the room
    with k.at(0, 0, -.2368, turn=180):
        k.picture('ck_gina', -.28, .375, .28, .525, 0)
        k.boxes([(-.44, .312, 0, .44, .318, .004), (-.44, .582, 0, .44, .588, .004)], BRASS)
    k.box(-.46, .605, -.20, .46, .618, .13, STEEL, bevel=.005)                                        # where the cups keep warm
    k.tube([(-.45, .66, .125), (.45, .66, .125)], .006, BRASS, 7)
    k.tube([(-.45, .66, -.195), (.45, .66, -.195)], .006, BRASS, 7)
    for x in (-.45, 0, .45):
        for z in (-.195, .125):
            k.tube([(x, .615, z), (x, .662, z)], .005, BRASS, 6)
    r = Random(3)
    for i in range(9):
        for j in range(3):
            if r.random() < .9:
                k.lathe([(.020, .62), (.024, .622), (.036, .655), (.038, .672), (.036, .672)], 12, CHINA, (-.40+i*.10, 0, -.13+j*.10), cap=False)
    for x in (-.20, .20):                                   # two groups, their pistons standing up
        k.lathe([(.040, .285), (.046, .29), (.046, .33), (.034, .335), (.034, .40), (.040, .405), (.040, .52), (.030, .53), (.030, .70), (.034, .705), (.030, .72), (0, .722)], 20, STEEL, (x, 0, .150), cap=False)
        k.lathe([(.047, .287), (.050, .30), (.047, .312)], 20, BRASS, (x, 0, .150), cap=False)
        k.box(x-.022, .40, -.02, x+.022, .455, .13, STEEL, bevel=.008)
        k.lathe([(.036, .262), (.040, .266), (.040, .285)], 18, STEEL, (x, 0, .150), cap=False)       # the handles that are in
        k.tube([(x, .272, .185), (x, .262, .31)], [.012, .016], BLACK, 9)
        for s in (-.012, .012):
            k.tube([(x+s, .262, .150), (x+s*1.4, .238, .150)], .005, STEEL, 6)
    for s in (-1, 1):                                       # steam to the left, water to the right
        k.lathe([(.020, 0), (.024, .008), (.024, .022), (0, .026)], 12, BLACK, (s*.40, .52, .115))
        k.tube([(s*.40, .50, .09), (s*.42, .47, .19), (s*.435, .30, .23), (s*.43, .20, .24)], .0055, STEEL, 7)
    with k.at(0, .40, .075, tilt=90):
        k.lathe([(.045, 0), (.045, .02), (.040, .024)], 22, BRASS, cap=False)
    k.picture('ck_gauge', -.040, .36, .040, .44, .0965)


@thing
def ck_lever(k):
    """One of her levers: it turns about the origin, which is the pin. At rest it stands up and leans back a little."""
    k.tube([(0, 0, 0), (0, .10, .004), (0, .26, .02)], [.010, .008, .007], STEEL, 9)
    k.tube([(0, .25, .02), (0, .38, .034)], [.015, .018], BLACK, 11)
    k.lathe([(.018, 0), (.012, .016), (0, .019)], 11, BLACK, (0, .376, .034))
    with k.at(0, 0, 0, roll=90):
        k.lathe([(.013, -.026), (.013, .026)], 12, STEEL, cap=False)


@thing
def ck_grinder(k):
    k.box(-.10, 0, -.15, .10, .05, .15, GREEN, bevel=.012)
    k.box(-.075, .05, -.12, .075, .30, .05, GREEN, bevel=.02)
    k.lathe([(.05, .30), (.075, .33), (.105, .50), (.105, .52)], 20, 'glass', (0, 0, -.035), cap=False)
    k.lathe([(.048, .305), (.072, .335), (.090, .43), (.05, .445), (0, .45)], 18, ('gloss', rgb(52, 28, 18)), (0, 0, -.035), cap=False)
    k.lathe([(.107, .518), (.110, .528), (.03, .545), (0, .55)], 20, BLACK, (0, 0, -.035), cap=False)
    k.box(-.028, .16, .05, .028, .21, .10, STEEL, bevel=.006)
    k.tube([(0, .06, .09), (0, .09, .09)], .034, STEEL, 14)


@thing
def ck_can(k):
    """The little steel jug the milk goes round in."""
    k.lathe([(.040, 0), (.046, .004), (.047, .05), (.036, .085), (.040, .10)], 18, STEEL, cap=False)
    k.lathe([(.037, .072), (0, .070)], 16, CHINA, cap=False)
    k.tube([(-.040, .092, 0), (-.075, .085, 0), (-.074, .035, 0), (-.046, .025, 0)], .004, STEEL, 6)


# ---------------------------------------------------------------------------------------------------- the china: white, a green line, a kettle nobody looks at
def _cup(k, m=None, full=1.):
    k.lathe([(0, .006), (.045, .002), (.075, .013), (.073, .017), (.030, .009), (0, .009)], 20, CHINA, cap=False)
    k.lathe([(.0745, .0128), (.0762, .0145), (.0742, .0162)], 20, GREEN, cap=False)
    k.lathe([(.022, .009), (.026, .011), (.040, .038), (.044, .064), (.042, .064), (.039, .05)], 20, CHINA, cap=False)
    k.lathe([(.0437, .056), (.0443, .0585), (.0439, .061)], 20, GREEN, cap=False)
    if m:
        k.lathe([(.039, .050+.006*full), (0, .050+.006*full)], 18, m, cap=False)
    k.tube([(.041, .054, 0), (.060, .054, 0), (.062, .032, 0), (.036, .026, 0)], .0036, CHINA, 6)


@thing
def ck_cup(k):
    _cup(k, TEA)


@thing
def ck_cup_done(k):
    """A brown ring, a spoon."""
    _cup(k)
    k.lathe([(.030, .024), (0, .018)], 14, ('gloss', rgb(120, 70, 40)), cap=False)
    k.tube([(.052, .017, .03), (-.02, .018, .062)], [.006, .003], STEEL, 6)


@thing
def ck_coffee0(k):
    _cup(k)


@thing
def ck_coffee1(k):
    _cup(k, COFFEE, -1.5)


@thing
def ck_coffee2(k):
    _cup(k, ('gloss', rgb(150, 92, 48), SHINY), 0)


@thing
def ck_coffee3(k):
    """With milk that has been told off by steam."""
    _cup(k, ('gloss', rgb(222, 190, 150)), 1.2)
    k.lathe([(.020, .0585), (.012, .0592), (0, .0592)], 14, ('gloss', rgb(246, 236, 218)), cap=False)


@thing
def ck_stream(k):
    """What comes down out of the handle: 0.10 long, the origin is where it ends."""
    for s in (-.012, .012):
        k.tube([(s, 0, 0), (s*1.1, .10, 0)], [.0016, .0024], COFFEE, 5, cap=False)


@thing
def ck_teapot(k):
    """Brown Betty's quiet cousin: green, for two."""
    k.lathe([(.050, 0), (.058, .004), (.082, .04), (.086, .07), (.070, .105), (.044, .118)], 24, GREEN, cap=False)
    k.lathe([(.046, .117), (.044, .123), (.020, .134), (.008, .137), (.012, .148), (0, .154)], 18, GREEN, cap=False)
    k.tube([(.074, .045, 0), (.112, .070, 0), (.128, .108, 0), (.140, .116, 0)], [.018, .012, .009, .008], GREEN, 9)
    k.tube([(-.064, .100, 0), (-.112, .098, 0), (-.122, .052, 0), (-.078, .034, 0)], .0068, GREEN, 8)


@thing
def ck_milk(k):
    k.lathe([(.024, 0), (.030, .004), (.034, .035), (.026, .060), (.030, .072)], 18, CHINA, cap=False)
    k.lathe([(.027, .055), (0, .054)], 14, ('gloss', rgb(250, 248, 240)), cap=False)
    k.tube([(-.026, .064, 0), (-.052, .058, 0), (-.050, .024, 0), (-.032, .018, 0)], .0036, CHINA, 6)


@thing
def ck_sugar(k):
    """A shaker with a spout, which gives nothing and then everything."""
    k.lathe([(.034, 0), (.038, .004), (.038, .085), (.032, .095)], 16, 'glass', cap=False)
    k.lathe([(.035, .004), (.035, .062), (0, .066)], 14, ('gloss', rgb(248, 246, 240)), cap=False)
    k.lathe([(.034, .092), (.034, .108), (.012, .122), (0, .123)], 16, STEEL, cap=False)
    k.tube([(.006, .115, 0), (.022, .135, 0)], .006, STEEL, 7)


@thing
def ck_vase(k):
    """Three daffodils in what was a fish paste jar. It is spring for a week or two at a time."""
    k.lathe([(.022, 0), (.026, .004), (.026, .05), (.020, .062), (.022, .07)], 14, 'glass', cap=False)
    for i, (a, l) in enumerate(((.3, .20), (2.5, .17), (4.4, .225))):
        x, z = math.cos(a)*.034, math.sin(a)*.034
        k.tube([(0, .01, 0), (x*.5, l*.6, z*.5), (x, l, z)], .0026, ('gloss', rgb(84, 126, 52)), 5)
        with k.at(x, l, z, turn=90-math.degrees(a), tilt=62):
            for j in range(6):
                with k.at(0, 0, 0, turn=60*j):
                    k.sheet(np.array([[(-.004, 0, 0), (.004, 0, 0)], [(-.012, .003, .016), (.012, .003, .016)], [(-.002, .001, .032), (.002, .001, .032)]]), ('cloth', rgb(252, 214, 58)), two=True)
            k.lathe([(.007, 0), (.009, .014), (.012, .019)], 10, ('cloth', rgb(244, 160, 30)), cap=False)


@thing
def ck_card(k):
    """The card on every table, in its wooden foot."""
    k.box(-.03, 0, -.018, .03, .018, .018, WOOD, bevel=.004)
    k.box(-.052, .012, -.0012, .052, .165, .0012, ('gloss', rgb(238, 232, 214)))
    k.picture('ck_card', -.050, .014, .050, .163, .0018)
    with k.at(0, 0, 0, turn=180):
        k.picture('ck_card', -.050, .014, .050, .163, .0018)


@thing
def ck_ash(k):
    """Glass, heavy, and used."""
    k.lathe([(.058, 0), (.062, .004), (.062, .026), (.050, .030)], 16, 'glass', cap=False)
    k.lathe([(.048, .012), (0, .010)], 14, ('cloth', rgb(120, 118, 114)), cap=False)
    k.tube([(-.01, .02, .0), (.03, .026, .03)], .004, ('cloth', rgb(226, 206, 170)), 6)


@thing
def ck_tray(k):
    """Tea for two, on its way."""
    k.lathe([(.205, .004), (.215, .008), (.215, .022), (.208, .022), (.204, .010), (0, .010)], 28, COPPER, cap=False)


# ---------------------------------------------------------------------------------------------------- cakes
def _round(k, r, layers, y=.0, cut=0., n=30):
    """A layered cake; cut: how much of it has been eaten, in turns. layers: (thickness, bulge, material)"""
    arc, a0 = 1-cut, TAU*cut
    for h, b, m in layers:
        prof = [(r*(1-b*.02), y), (r*(1+b*.03), y+h*.3), (r*(1+b*.03), y+h*.7), (r*(1-b*.02), y+h)]
        if cut:
            k.lathe(prof, n, m, arc=arc, a0=a0, cap=False)
            for a in (0, a0):
                d = np.array([math.cos(a), 0, -math.sin(a)])
                q = [np.array([0, y, 0]), d*r+[0, y, 0], d*r+[0, y+h, 0], np.array([0, y+h, 0])]
                k.poly(q if a else q[::-1], m)
        else:
            k.lathe(prof, n, m, cap=False)
        y += h
    if cut:
        a = np.linspace(a0, TAU, n)
        k.poly([(0, y, 0)]+[(r*math.cos(t), y, -r*math.sin(t)) for t in a], layers[-1][2])
    else:
        k.lathe([(r*.985, y), (0, y)], n, layers[-1][2], cap=False)
    return y


SPONGE, JAM, SNOW = ('cloth', rgb(232, 186, 104)), ('gloss', rgb(158, 24, 34), SHINY), ('cloth', rgb(250, 246, 236))
CHOC, GANACHE = ('cloth', rgb(74, 40, 26)), ('gloss', rgb(60, 30, 20), SHINY)


@thing
def ck_plate(k):
    """A cake plate on a foot."""
    k.lathe([(.075, 0), (.070, .008), (.022, .022), (.018, .075), (.05, .088), (.15, .092), (.165, .098), (.163, .102), (.02, .096), (0, .096)], 30, CHINA, cap=False)


@thing
def ck_dome(k):
    k.lathe([(.158, .0), (.158, .10), (.135, .155), (.085, .185), (.02, .194)], 28, 'glass', cap=False)
    k.lathe([(.008, .192), (.016, .206), (.012, .218), (0, .222)], 14, BRASS, cap=False)


@thing
def ck_victoria(k):
    """Two sponges and a quarrel about whether cream belongs in it."""
    y = _round(k, .118, [(.034, 1, SPONGE), (.006, 3, JAM), (.009, 3, SNOW), (.034, 1, SPONGE)], cut=.17)
    a = np.linspace(TAU*.17, TAU, 26)
    k.poly([(0, y+.001, 0)]+[(.110*math.cos(t), y+.001, -.110*math.sin(t)) for t in a], SNOW)


@thing
def ck_choc(k):
    y = _round(k, .115, [(.030, 1, CHOC), (.008, 3, GANACHE), (.030, 1, CHOC), (.010, 2, GANACHE)], cut=.33)
    for i in range(3, 12):
        a = TAU*(.02+i/12.)
        if a > TAU*.35:
            ball(k, .011, GANACHE, (.092*math.cos(a), y+.006, -.092*math.sin(a)), 10)


@thing
def ck_lemon(k):
    """A loaf with a crust of sugar; two slices gone."""
    g = []
    for x in np.linspace(-.07, .11, 8):
        t = 1-((x-.02)/.14)**4*.3
        g.append([(x, .002, -.050), (x, .045*t, -.056), (x, .078*t, -.040), (x, .092*t, 0), (x, .078*t, .040), (x, .045*t, .056), (x, .002, .050)])
    k.sheet(np.array(g), ('cloth', rgb(214, 156, 70)), flip=True)
    k.poly([g[0][i] for i in range(7)], ('cloth', rgb(250, 214, 120)))
    k.poly([g[-1][i] for i in range(6, -1, -1)], ('cloth', rgb(206, 146, 64)))
    k.sheet(np.array([[(x, y+.002, z*.86) for x, y, z in q[2:5]] for q in g]), SNOW, flip=True)
    for x, t in ((-.090, 12), (-.119, 20)):
        with k.at(x, .004, 0, roll=t):
            shape = [(0, y, z) for _, y, z in g[0]]
            left = [(-.014, y, z) for _, y, z in shape]
            crumb = ('cloth', rgb(250, 214, 120))
            k.poly(shape, crumb)
            k.poly(left[::-1], crumb)
            k.quads([[a, c, d, b] for a, b, c, d in zip(shape, shape[1:]+shape[:1], left, left[1:]+left[:1])], ('cloth', rgb(201, 136, 63)))


@thing
def ck_scones(k):
    r = Random(4)
    for i, (x, y, z) in enumerate(((-.07, 0, -.04), (0, 0, -.06), (.07, 0, -.03), (-.05, 0, .04), (.03, 0, .05), (-.03, .042, -.01), (.04, .042, 0), (0, .082, 0))):
        k.lathe([(.034, y), (.037, y+.008), (.035, y+.022), (.036, y+.034), (.030, y+.044), (0, y+.047)], 14, ('cloth', rgb(int(r.uniform(214, 232)), 168, 98)), (x, 0, z), cap=False)


@thing
def ck_tarts(k):
    """Jam tarts by the dozen: red, red, red, and one of lemon curd for the person who asks."""
    for i in range(12):
        x, z = (i % 4-1.5)*.066, (i//4-1)*.066
        k.lathe([(.020, 0), (.029, .015), (.030, .017), (.025, .013)], 12, ('cloth', rgb(226, 184, 116)), (x, 0, z), cap=False)
        k.lathe([(.0255, .013), (0, .015)], 12, ('gloss', rgb(238, 196, 40), SHINY) if i == 6 else JAM, (x, 0, z), cap=False)


@thing
def ck_eclairs(k):
    for i in range(6):
        x = (i-2.5)*.045
        k.tube([(x, .018, -.062), (x, .020, -.05), (x, .020, .05), (x, .018, .062)], [.008, .018, .018, .008], ('cloth', rgb(212, 158, 84)), 10)
        k.tube([(x, .030, -.05), (x, .031, .05)], [.010, .010], GANACHE, 8)


@thing
def ck_teacakes(k):
    r = Random(7)
    for i, (x, y, z) in enumerate(((-.08, 0, 0), (.02, 0, -.05), (.03, 0, .055), (-.02, .036, 0), (.10, 0, 0))):
        k.lathe([(.046, y), (.054, y+.010), (.050, y+.026), (.030, y+.036), (0, y+.038)], 16, ('gloss', rgb(186, 116, 52)), (x, 0, z), cap=False)
        for _ in range(4):
            a, q = r.random()*TAU, r.uniform(.01, .034)
            ball(k, .004, ('gloss', rgb(54, 28, 26)), (x+q*math.cos(a), y+.034, z+q*math.sin(a)), 6)


@thing
def ck_slice(k):
    """Hers: a slice of the Victoria on a plate, a fork."""
    k.lathe([(0, .004), (.055, .002), (.088, .012), (.086, .015), (.05, .007), (0, .007)], 24, CHINA, cap=False)
    k.lathe([(.0872, .0118), (.0888, .0134), (.0870, .015)], 24, GREEN, cap=False)
    y = .008
    for h, m in ((.034, SPONGE), (.006, JAM), (.009, SNOW), (.034, SPONGE), (.0015, SNOW)):
        a = [(-.055, 0), (.050, -.030), (.052, .030)]
        k.poly([(x, y+h, z) for x, z in a[::-1]], m)
        for (x0, z0), (x1, z1) in ((a[0], a[1]), (a[1], a[2]), (a[2], a[0])):
            k.poly([(x1, y, z1), (x0, y, z0), (x0, y+h, z0), (x1, y+h, z1)], m)
            k.poly([(x0, y, z0), (x1, y, z1), (x1, y+h, z1), (x0, y+h, z0)], m)
        y += h
    k.tube([(-.02, .014, .058), (.05, .016, .062)], [.004, .003], STEEL, 6)


@thing
def ck_slice_done(k):
    """Crumbs."""
    k.lathe([(0, .004), (.055, .002), (.088, .012), (.086, .015), (.05, .007), (0, .007)], 24, CHINA, cap=False)
    k.lathe([(.0872, .0118), (.0888, .0134), (.0870, .015)], 24, GREEN, cap=False)
    r = Random(5)
    for _ in range(16):
        x, z, s = r.uniform(-.045, .045), r.uniform(-.045, .045), r.uniform(.0015, .004)
        k.box(x-s, .007, z-s, x+s, .007+s*1.5, z+s, SPONGE)
    k.tube([(-.03, .012, -.03), (.045, .016, .010)], [.004, .003], STEEL, 6)


# ---------------------------------------------------------------------------------------------------- furniture
@thing
def ck_marble(k):
    """A round table: an iron foot with three claws, a marble top with sixty years of elbows. .68 across, .74 high."""
    k.lathe([(.335, .712), (.340, .716), (.340, .736), (.334, .740)], 34, ('gloss', rgb(226, 224, 220), SHINY), cap=False)
    a = np.linspace(0, TAU, 35)[:-1]
    k._put(np.array([(0, .7402, 0)]+[(.334*math.cos(t), .7402, -.334*math.sin(t)) for t in a]), np.tile((0, 1., 0), (35, 1)), MARBLE, 1.,
           np.array([(.5, .5)]+[(.5+.48*math.cos(t), .5+.48*math.sin(t)) for t in a]), [(0, i+1, (i+1) % 34+1) for i in range(34)])
    k.lathe([(.30, .705), (.30, .712)], 30, IRON, cap=False)
    k.lathe([(.055, .13), (.034, .17), (.030, .30), (.044, .33), (.030, .36), (.026, .58), (.05, .63), (.10, .69), (.16, .706)], 14, IRON, cap=False)
    for i in range(3):
        t = TAU*i/3+.4
        c, s = math.cos(t), math.sin(t)
        k.tube([(.03*c, .20, .03*s), (.10*c, .185, .10*s), (.20*c, .09, .20*s), (.27*c, .022, .27*s), (.300*c, .016, .300*s)], [.026, .024, .018, .016, .022], IRON, 8)
        k.tube([(.05*c, .55, .05*s), (.11*c, .60, .11*s), (.17*c, .69, .17*s)], .008, IRON, 6)


@thing
def ck_marble_long(k):
    """The same for two against the glass: .66 by .56."""
    k.box(-.33, .712, -.28, .33, .740, .28, ('gloss', rgb(226, 224, 220), SHINY), 'u', bevel=.004)
    k.lying('ck_marble', -.328, -.278, .328, .278, .7402, flags=SHINY)
    for s in (-1, 1):
        k.tube([(s*.21, .70, -.18), (s*.21, .52, -.07), (s*.21, .30, -.05), (s*.21, .10, -.14), (s*.21, .016, -.24)], [.012, .016, .018, .015, .020], IRON, 8)
        k.tube([(s*.21, .70, .18), (s*.21, .52, .07), (s*.21, .30, .05), (s*.21, .10, .14), (s*.21, .016, .24)], [.012, .016, .018, .015, .020], IRON, 8)
        k.box(s*.21-.012, .30, -.06, s*.21+.012, .52, .06, IRON, bevel=.004)
        k.box(s*.21-.014, .695, -.24, s*.21+.014, .712, .24, IRON)
    k.box(-.21, .39, -.010, .21, .43, .010, IRON)


@thing
def ck_chair(k):
    """Bentwood number fourteen: two hoops, a cane seat, screws one tightens on Mondays."""
    m = dyed('oak', SHINY)
    k.lathe([(.205, .440), (.212, .448), (.212, .462), (.203, .470), (.182, .470), (.180, .458)], 26, m, cap=False)
    a = np.linspace(0, TAU, 25)[:-1]
    k._put(np.array([(0, .461, 0)]+[(.182*math.cos(t), .464, -.182*math.sin(t)) for t in a]), np.tile((0, 1., 0), (25, 1)), ('@ck_cane', None), 1.,
           np.array([(.5, .5)]+[(.5+.49*math.cos(t), .5+.49*math.sin(t)) for t in a]), [(0, i+1, (i+1) % 24+1) for i in range(24)])
    k._put(np.array([(0, .455, 0)]+[(.182*math.cos(t), .456, -.182*math.sin(t)) for t in a]), np.tile((0, -1., 0), (25, 1)), ('@ck_cane', None), .6,
           np.array([(.5, .5)]+[(.5+.49*math.cos(t), .5+.49*math.sin(t)) for t in a]), [(0, (i+1) % 24+1, i+1) for i in range(24)])
    for s in (-1, 1):
        k.tube([(s*.150, .445, .125), (s*.165, .22, .155), (s*.180, 0, .185)], [.0155, .0145, .0125], m, 8)
    out = [(-.190, 0, -.225), (-.168, .25, -.180), (-.168, .455, -.160), (-.196, .66, -.185), (-.180, .82, -.215), (-.105, .905, -.235), (0, .925, -.240)]
    k.tube(out+[(-x, y, z) for x, y, z in out[-2::-1]], .0135, m, 9)
    inn = [(-.110, .455, -.165), (-.112, .62, -.186), (-.085, .75, -.206), (0, .800, -.214)]
    k.tube(inn+[(-x, y, z) for x, y, z in inn[-2::-1]], .0105, m, 8)
    k.tube([(.150*math.cos(TAU*i/18), .245, -.005+.158*math.sin(TAU*i/18)) for i in range(19)], .0085, m, 7, closed=True)


@thing
def ck_stool(k):
    """At the counter: an iron stem, a brass ring for the feet, green leather."""
    k.lathe([(.20, 0), (.205, .012), (.17, .032), (.05, .05), (.032, .07), (.028, .30), (.040, .32), (.028, .34), (.026, .70), (.06, .725), (.15, .735)], 20, IRON, cap=False)
    k.lathe([(.168, .732), (.178, .745), (.180, .790), (.165, .812), (.10, .822), (0, .824)], 24, ('cloth', rgb(30, 74, 56), SHINY), cap=False)
    k.lathe([(.179, .742), (.183, .750), (.179, .758)], 24, BRASS, cap=False)
    k.tube([(.165*math.cos(TAU*i/20), .27, .165*math.sin(TAU*i/20)) for i in range(21)], .009, BRASS, 7, closed=True)
    for i in range(3):
        t = TAU*i/3
        k.tube([(.03*math.cos(t), .32, .03*math.sin(t)), (.165*math.cos(t), .27, .165*math.sin(t))], .006, BRASS, 6)


@thing
def ck_hatstand(k):
    k.lathe([(.035, .03), (.026, .06), (.024, 1.0), (.034, 1.05), (.024, 1.1), (.020, 1.78), (.03, 1.82), (0, 1.87)], 14, DARK, cap=False)
    for i in range(4):
        t = TAU*i/4+.3
        c, s = math.cos(t), math.sin(t)
        k.tube([(.02*c, .30, .02*s), (.12*c, .24, .12*s), (.22*c, .10, .22*s), (.27*c, .012, .27*s)], .014, DARK, 8)
        k.tube([(.02*c, 1.60, .02*s), (.11*c, 1.58, .11*s), (.17*c, 1.66, .17*s), (.13*c, 1.75, .13*s), (.17*c, 1.84, .17*s)], [.012, .012, .011, .010, .012], DARK, 8)
        k.tube([(.02*c, 1.42, .02*s), (.08*c, 1.40, .08*s), (.11*c, 1.46, .11*s)], .010, DARK, 7)
    k.tube([(.17*math.cos(TAU*i/18), .62, .17*math.sin(TAU*i/18)) for i in range(19)], .010, DARK, 7, closed=True)


@thing
def ck_hat(k):
    """A gentleman's, brown; it has been here since Tuesday."""
    k.lathe([(.145, .0), (.150, .006), (.10, .010), (.088, .014), (.084, .075), (.070, .10), (0, .096)], 22, dyed('cloth'), cap=False)
    k.lathe([(.0885, .014), (.0885, .034)], 22, ('cloth', rgb(34, 28, 26)), cap=False)


@thing
def ck_brollies(k):
    """A jar for umbrellas, salt-glazed. More go in than come out."""
    k.lathe([(.10, 0), (.115, .01), (.125, .25), (.115, .44), (.122, .46), (.110, .46), (.105, .42)], 20, ('gloss', rgb(150, 116, 78), SHINY), cap=False)
    r = Random(6)
    for i, c in enumerate(((26, 26, 30), (26, 26, 30), (108, 26, 34), (32, 58, 84))):
        a = TAU*i/4+.5
        x, z, lean = .05*math.cos(a), .05*math.sin(a), r.uniform(5, 9)
        with k.at(x, .04, z, turn=-math.degrees(a), roll=-lean):
            k.tube([(0, 0, 0), (0, .12, 0), (0, .60, 0), (0, .66, 0)], [.006, .030, .022, .008], ('cloth', rgb(*c)), 9)
            k.tube([(0, .64, 0), (0, .82, 0), (.018, .855, 0), (.05, .85, 0), (.062, .82, 0)], .009, DARK, 8)


@thing
def ck_rack(k):
    """Papers on sticks, as in Vienna; only it is the Courier, four times."""
    k.box(-.34, 0, 0, .34, .05, .02, DARK, bevel=.005)
    for i in range(4):
        x = -.255+i*.17
        k.tube([(x, .02, .02), (x, .015, .075), (x, .035, .085)], .005, BRASS, 6)
        with k.at(x, .02, .075, roll=(-2, 1.5, -1, 2)[i]):
            k.tube([(0, .02, 0), (0, -.60, 0)], .009, WOOD, 8)
            k.box(-.002, -.56, .004, .060, -.02, .012, ('cloth', rgb(222, 214, 194)))
            k.box(-.062, -.55, -.004, .002, -.03, .010, ('cloth', rgb(206, 198, 178)))
            k.picture('ck_paper', -.060, -.55, .058, -.03, .0128)


# ---------------------------------------------------------------------------------------------------- light
def _school(k, y, r=.17):
    """An opal glass with a shoulder, as schools had them, in a copper gallery."""
    k.lathe([(.055, y+.015), (.075, y), (.078, y-.02), (.066, y-.03)], 22, COPPER, cap=False)
    m = y-.205
    side = [(r*math.sin(a)**.92, m-.158*math.cos(a)) for a in np.linspace(.02, 2.42, 16)]+[(.090, y-.062), (.076, y-.03)]
    k.lathe(side, 30, ('stucco', rgb(255, 230, 190), LIT), sharp=179, ao=.16, cap=False)


@thing
def ck_globe(k):
    """The origin is the ceiling; the light hangs 1.38 below it."""
    k.lathe([(.09, 0), (.085, -.02), (.03, -.045), (.012, -.06)][::-1], 20, COPPER, cap=False)
    k.tube([(0, -.05, 0), (0, -1.17, 0)], .008, COPPER, 8)
    _school(k, -1.16)


@thing
def ck_dish(k):
    """Hammered copper, white inside; the origin is the ceiling, the bulb 1.95 below."""
    k.lathe([(.06, 0), (.055, -.018), (.012, -.035)][::-1], 16, COPPER, cap=False)
    k.tube([(0, -.03, 0), (0, -1.70, 0)], .0045, ('cloth', rgb(60, 40, 30)), 6)
    k.lathe([(.205, -1.955), (.210, -1.95), (.190, -1.88), (.120, -1.79), (.045, -1.735), (.030, -1.69), (.012, -1.68)], 26, COPPER, cap=False)
    k.lathe([(.203, -1.953), (.186, -1.885), (.117, -1.80), (.03, -1.755)][::-1], 24, ('stucco', rgb(255, 226, 178), LIT), ao=.10, cap=False)
    k.lathe([(.0, -1.965), (.030, -1.95), (.036, -1.92), (.020, -1.87), (.014, -1.83)], 12, ('stucco', rgb(255, 232, 190), LIT), ao=.9, cap=False)


# ---------------------------------------------------------------------------------------------------- on walls and shelves
@thing
def ck_radio(k):
    """Bakelite, 1948: Kingsmere, Light, Hilversum, and between them the sea."""
    k.box(-.20, 0, -.09, .20, .24, .09, ('gloss', rgb(66, 34, 22), SHINY), bevel=.035)
    k.box(-.17, .10, .088, .03, .21, .093, ('cloth', rgb(176, 150, 106)))
    k.boxes([(-.17+.025*i, .10, .093, -.164+.025*i, .21, .097) for i in range(9)], ('gloss', rgb(66, 34, 22), SHINY))
    k.box(.05, .12, .088, .17, .20, .094, ('stucco', rgb(255, 214, 130), LIT), ao=.10)
    for x in (.08, .14):
        with k.at(x, .06, .09, tilt=90):
            k.lathe([(.022, 0), (.020, .018), (0, .020)], 14, CREAMY, cap=False)


@thing
def ck_barometer(k):
    """It has pointed to Fair since the day it was hung, which is why it was cheap. The wall is z = 0."""
    k.plate([(-.06, 0), (.06, 0), (.045, .62), (0, .70), (-.045, .62)], [], 0, .022, WOOD, edge=True)
    with k.at(0, .20, .022, tilt=90):
        k.lathe([(.135, -.02), (.135, .004), (.122, .014), (.115, .012)], 30, WOOD, cap=False)
        k.lathe([(.116, .010), (.112, .016), (.108, .010)], 30, BRASS, cap=False)
    k.picture('ck_baro', -.108, .092, .108, .308, .032)
    k.picture('ck_thermo', -.022, .38, .022, .58, .026)


@thing
def ck_clockface(k):
    """Its hands are the game's. The wall is z = 0."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.185, 0), (.185, .035), (.165, .055), (.150, .05)], 34, DARK, cap=False)
        k.lathe([(.152, .046), (.147, .056), (.142, .048)], 34, BRASS, cap=False)
    k.picture('ck_dial', -.143, -.143, .143, .143, .045)
    k.box(-.05, -.27, 0, .05, -.17, .04, DARK, bevel=.008)


@thing
def ck_till(k):
    """1958, cream and brown, in shillings underneath."""
    k.box(-.20, 0, -.19, .20, .13, .19, ('gloss', rgb(104, 68, 46), SHINY), bevel=.01)
    k.box(-.19, .13, -.18, .19, .32, .02, CREAMY, bevel=.02)
    k.poly([(-.18, .13, .17), (.18, .13, .17), (.18, .30, .0), (-.18, .30, .0)], CREAMY)
    for s in (-1, 1):
        k.poly([(s*.18, .13, .17), (s*.18, .30, 0), (s*.18, .13, 0)][::s], CREAMY)
    for i in range(5):
        for j in range(4):
            t = (j+.6)/4.6
            y, z = .13+.17*t+.004, .17-.17*t+.004
            k.box(-.14+i*.055, y, z-.012, -.108+i*.055, y+.014, z+.014, ('gloss', rgb(40, 40, 42) if i < 4 else rgb(150, 40, 34), SHINY), bevel=.003)
    k.box(-.13, .32, -.13, .13, .42, -.08, CREAMY, bevel=.012)
    for z, t in ((-.0795, 0), (-.1305, 180)):
        with k.at(0, 0, z, turn=t):
            k.picture('ck_sum', -.10, .345, .10, .395, 0)
    k.tube([(.20, .16, .05), (.25, .20, .05), (.25, .28, .07)], [.008, .008, .014], STEEL, 7)


@thing
def ck_bell(k):
    """Ring if Len is out at the back. Len is never out at the back."""
    k.lathe([(.046, 0), (.046, .006), (.040, .012), (.036, .030), (.020, .046), (.004, .050), (.004, .060), (.008, .062), (0, .066)], 20, BRASS, cap=False)


@thing
def ck_tips(k):
    """A jar for the lifeboat, or for tips; it depends on who is asking."""
    k.lathe([(.05, 0), (.055, .005), (.055, .12), (.042, .14), (.044, .155)], 18, 'glass', cap=False)
    r = Random(2)
    for i in range(34):
        a, q = r.random()*TAU, r.uniform(0, .036)
        with k.at(q*math.cos(a), .008+i*.0016, q*math.sin(a), turn=r.random()*180, tilt=r.uniform(-14, 14)):
            k.lathe([(.011, 0), (.011, .002), (0, .002)], 9, COPPER if r.random() < .6 else TIN, cap=False)


@thing
def ck_jar(k):
    """Biscuits, two for ten pence, and one free for the honest."""
    k.lathe([(.070, 0), (.078, .006), (.078, .19), (.060, .215), (.062, .225)], 20, 'glass', cap=False)
    k.lathe([(.064, .222), (.066, .240), (.030, .252), (.014, .262), (.018, .278), (0, .284)], 18, 'glass', cap=False)
    r = Random(9)
    for i in range(15):
        a, q = r.random()*TAU, r.uniform(.0, .030)
        with k.at(q*math.cos(a), .012+i*.0098, q*math.sin(a), turn=r.random()*90, tilt=r.uniform(-16, 16)):
            k.lathe([(.034, 0), (.036, .004), (.034, .009), (0, .010)], 12, ('cloth', rgb(int(r.uniform(196, 220)), 146, 78)), cap=False)


@thing
def ck_spike(k):
    """Orders, done with."""
    k.lathe([(.04, 0), (.04, .008), (.01, .014)], 14, IRON, cap=False)
    k.tube([(0, .01, 0), (0, .16, 0)], [.002, .001], STEEL, 5)
    r = Random(1)
    for i in range(9):
        with k.at(0, .018+i*.006, 0, turn=r.uniform(-30, 30), tilt=r.uniform(-5, 5)):
            k.box(-.035, 0, -.05, .035, .0012, .05, ('cloth', rgb(240, 236, 222)))


# ---------------------------------------------------------------------------------------------------- the leak
@thing
def ck_bucket(k):
    """Zinc, galvanised in 1954, and older than the leak by a week."""
    k.lathe([(.105, 0), (.108, .004), (.145, .27), (.152, .275), (.150, .285), (.142, .280)], 26, ZINC, cap=False)
    k.lathe([(.141, .278), (.112, .06), (.105, .02), (0, .018)], 24, ('metal', rgb(126, 132, 134)), cap=False)
    for y in (.08, .20):
        k.lathe([(.108+.037*y/.27, y-.004), (.112+.037*y/.27, y), (.108+.037*y/.27, y+.004)], 26, ZINC, cap=False)
    k.lathe([(.122, .135), (0, .135)], 24, ('gloss', rgb(70, 84, 88), SHINY), cap=False)
    for s in (-1, 1):
        k.box(s*.148-.010, .235, -.02, s*.148+.010, .285, .02, ZINC, bevel=.004)
    k.tube([(.152*math.cos(PI*i/12), .262-.115*math.sin(PI*i/12), .05*math.sin(PI*i/12)+.004) for i in range(13)], .0038, IRON, 6)


@thing
def ck_drop(k):
    """It is long when it falls."""
    k.lathe([(0, -.012), (.0055, -.006), (.0062, 0), (.0035, .010), (0, .020)], 9, ('chrome', rgb(200, 220, 230)), cap=False)


@thing
def ck_ripple(k):
    """A ring on the water; the game lets it grow."""
    k.lathe([(1., .0), (.90, .05), (.80, .0)], 26, ('stucco', rgb(196, 214, 220), LIT), ao=.07, cap=False)


@thing
def ck_crown(k):
    """What a drop leaves in the air for a moment."""
    for i in range(7):
        a = TAU*i/7
        ball(k, .0036, ('stucco', rgb(210, 226, 232), LIT), (.022*math.cos(a), .018+.006*(i % 3), .022*math.sin(a)), 6)


# ---------------------------------------------------------------------------------------------------- outside
@thing
def ck_pavement(k):
    """A folding table, green, one leg on a beer mat."""
    k.lathe([(.29, .705), (.30, .710), (.30, .722), (.29, .725), (0, .725)], 26, ('gloss', rgb(38, 82, 62), SHINY), cap=False)
    k.lathe([(0, .703), (.29, .705)], 22, ('gloss', rgb(30, 66, 50)), cap=False)
    for s in (-1, 1):
        k.tube([(s*.20, .70, -.17), (s*.02, .38, 0), (-s*.17, .012, .20)], .010, IRON, 7)
        k.tube([(s*.20, .70, .17), (s*.02, .38, 0), (-s*.17, .012, -.20)], .010, IRON, 7)
    k.tube([(-.17, .10, -.20), (.17, .10, -.20)], .007, IRON, 6)
    k.tube([(-.17, .10, .20), (.17, .10, .20)], .007, IRON, 6)


@thing
def ck_folding(k):
    """Slats on iron; it folds when it wants to."""
    m = ('gloss', rgb(38, 82, 62), SHINY)
    k.boxes([(-.19, .440, -.17+.062*i, .19, .455, -.125+.062*i) for i in range(6)], m)
    k.boxes([(-.18, y, -.235-(y-.6)*.16, .18, y+.055, -.223-(y-.6)*.16) for y in (.62, .71, .80)], m)
    for s in (-1, 1):
        x = s*.185
        k.tube([(x, 0, .20), (x, .44, -.12), (x, .87, -.28)], .0085, IRON, 7)
        k.tube([(x*.93, 0, -.22), (x*.93, .445, .17)], .0085, IRON, 7)
    k.tube([(-.185, .16, .085), (.185, .16, .085)], .006, IRON, 6)


@thing
def ck_aboard(k):
    """The board that stands in everybody's way."""
    for s, t in ((1, 0), (-1, 180)):
        with k.at(0, 0, 0, turn=t), k.at(0, .98, 0, tilt=-11):
            k.box(-.30, -.98, .0, .30, 0, .022, WOOD, bevel=.005)
            k.picture('ck_aboard', -.265, -.86, .265, -.05, .0235)


@thing
def ck_bay(k):
    """A bay tree cut to a ball, in a tub with copper hoops."""
    k.lathe([(.17, 0), (.185, .01), (.215, .36), (.205, .365)], 18, GREEN, cap=False)
    for y, r in ((.07, .192), (.29, .211)):
        k.lathe([(r, y-.016), (r+.006, y-.012), (r+.006, y+.012), (r, y+.016)], 18, OLDCOPPER, cap=False)
    k.lathe([(.205, .345), (0, .35)], 16, ('soil', rgb(80, 60, 44)), cap=False)
    k.tube([(0, .34, 0), (.012, .7, .01), (0, 1.05, 0)], .020, ('bark', rgb(130, 110, 90)), 8)
    r = Random(11)
    for i in range(520):
        u, v = r.uniform(-1, 1), r.random()*TAU
        q = math.sqrt(1-u*u)
        d = np.array([q*math.cos(v), u, q*math.sin(v)])
        c = np.array([0, 1.28, 0])+d*r.uniform(.235, .285)
        with k.at(*c, turn=math.degrees(math.atan2(d[0], d[2]))+r.uniform(-50, 50), tilt=r.uniform(-70, 20)):
            g = rgb(int(r.uniform(38, 66)), int(r.uniform(78, 112)), int(r.uniform(34, 52)))
            k.quads([[(-.018, 0, 0), (0, -.034, .004), (.018, 0, 0), (0, .040, .002)]], ('cloth', g), two=True)
    ball(k, .235, ('cloth', rgb(24, 42, 24)), (0, 1.28, 0), 14)
