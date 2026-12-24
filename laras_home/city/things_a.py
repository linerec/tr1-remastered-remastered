"""Small things of the Crossed Keys, Nell's Cafe and the Golden Fry. See room_things.py."""
import math
from random import Random

import numpy as np

from kit import rgb
from room_kit import DYE, LIT, SHINY
from room_things import BLACK, BRASS, DARK, MID, STEEL, WHITE, bottle, cushion, dyed, fill, thing, tumbler

PI, TAU = math.pi, math.tau
MAHOGANY = ('oak', rgb(112, 50, 32), SHINY)


# ---------------------------------------------------------------------------------------------------- the Crossed Keys
@thing
def stool_drum(k):
    """1974: a drum of buttoned vinyl on a foot of steel."""
    v = dyed('gloss')
    k.lathe([(.19, 0), (.195, .008), (.19, .018), (.035, .030), (.028, .05), (.028, .20)], 18, STEEL, cap=False)
    k.lathe([(.0, .20), (.17, .205), (.198, .225), (.205, .30), (.202, .395)][::1], 18, v, cap=False)
    k.lathe([(.2035, .392), (.2065, .398), (.2065, .408), (.2035, .414)], 18, BRASS, cap=False)
    k.lathe([(.202, .412), (.203, .44), (.185, .462), (.11, .468), (0, .460)], 18, v, cap=False)
    k.lathe([(.013, .458), (.010, .468), (0, .470)], 8, v, cap=False)


@thing
def stool_high(k):
    """A bar stool on one leg, bolted in 1974 and never straight since."""
    v = dyed('gloss')
    k.lathe([(.20, 0), (.205, .008), (.20, .02), (.05, .05), (.028, .08), (.026, .66), (.05, .70)], 18, STEEL, cap=False)
    k.lathe([(.145, .255), (.155, .245), (.165, .255), (.155, .265), (.145, .255)], 20, STEEL, cap=False)
    for i in range(3):
        a = TAU*i/3
        k.tube([(.024*math.cos(a), .255, .024*math.sin(a)), (.148*math.cos(a), .255, .148*math.sin(a))], .007, STEEL, 5, cap=False)
    k.lathe([(.15, .70), (.175, .705), (.18, .72)], 18, STEEL)
    cushion(k, .182, .715, .80, v, 18)


@thing
def pool_ball(k):
    r = .0254
    k.lathe([(r*math.sin(PI*i/10), -r*math.cos(PI*i/10)) for i in range(11)], 16, dyed('gloss', SHINY), sharp=179, cap=False)


@thing
def cue(k):
    """Its tip at the origin, the butt towards +z."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(0, 0), (.0045, .001), (.0048, .006)], 10, ('stucco', rgb(60, 90, 130)), cap=False)
        k.lathe([(.0050, .006), (.0053, .028)], 10, WHITE, cap=False)
        k.lathe([(.0053, .028), (.0095, .98)], 10, ('oak', rgb(228, 190, 134), SHINY), cap=False)
        k.lathe([(.0096, .98), (.0142, 1.42)], 10, ('oak', rgb(70, 34, 24), SHINY), cap=False)
        k.lathe([(.0144, 1.42), (.0136, 1.44), (0, 1.442)], 10, BLACK, cap=False)


@thing
def aim_dot(k):
    k.lathe([(.0038, 0), (0, .0005)], 8, ('stucco', rgb(240, 244, 236), LIT), ao=.09, cap=False)
    k.lathe([(0, -.0004), (.002, -.0004)], 6, WHITE, cap=False)


@thing
def aim_ring(k):
    """Where the white will be when it meets something."""
    k.lathe([(.0254, 0), (.0262, .0004), (.0236, .0006), (.0230, 0)], 24, ('stucco', rgb(240, 244, 236), LIT), ao=.09, cap=False)
    k.lathe([(0, -.0004), (.002, -.0004)], 6, WHITE, cap=False)


@thing
def triangle(k):
    """For racking the balls; nobody remembers where it lives."""
    s, m = .155, ('gloss', rgb(24, 24, 28), SHINY)
    p = [(s*math.sin(TAU*i/3), s*math.cos(TAU*i/3)) for i in range(3)]
    for i in range(3):
        (ax, az), (bx, bz) = p[i], p[(i+1) % 3]
        k.line([(ax, .018, az), (bx, .018, bz)], .010, m, d=.036)


@thing
def chalk(k):
    k.box(-.011, 0, -.011, .011, .022, .011, ('gloss', rgb(40, 90, 150)), 'd', bevel=.002)
    k.lathe([(.006, .0222), (0, .0205)], 8, ('stucco', rgb(150, 190, 220)), cap=False)


@thing
def dock_hook(k):
    """What a docker carried in his belt: a claw of steel through a wooden grip, hung up by the grip."""
    k.tube([(0, .02, -.02), (0, .02, .02)], .004, STEEL, 5)
    k.tube([(-.055, .0, .012), (.055, .0, .012)], [.013, .013], ('oak', rgb(140, 92, 56), SHINY), 8)
    k.tube([(0, -.005, .012), (0, -.10, .012), (.012, -.155, .012), (.045, -.185, .012), (.078, -.165, .012), (.086, -.125, .012), (.078, -.10, .012)], [.0055, .0055, .0055, .005, .0045, .0035, .001], ('steel', rgb(120, 122, 126)), 7)
    k.box(-.012, -.075, .019, .020, -.030, .0205, ('stucco', rgb(224, 214, 180)))


@thing
def mic_stand(k):
    k.lathe([(.15, 0), (.155, .008), (.15, .018), (.02, .03), (.012, .05)], 18, BLACK, cap=False)
    k.tube([(0, .04, 0), (0, 1.38, 0)], [.011, .009], STEEL, 8)
    k.tube([(0, 1.36, 0), (0, 1.40, .01), (0, 1.43, .06)], .008, BLACK, 7)
    with k.at(0, 1.43, .05, tilt=58):
        k.lathe([(.010, -.10), (.013, .02), (.016, .06)], 10, BLACK, cap=False)
        k.lathe([(.017, .06), (.026, .08), (.027, .098), (.018, .118), (0, .124)], 12, ('chrome', rgb(180, 180, 184)), cap=False)
    k.tube([(0, 1.35, -.02), (.03, .8, -.03), (.02, .3, -.05), (.14, .02, -.10), (.5, .008, -.16), (.9, .008, -.3)], .004, BLACK, 5)


@thing
def speaker(k):
    """A cabinet on a tripod, one corner chewed by years of vans."""
    for i in range(3):
        a = TAU*i/3+.4
        k.tube([(0, .42, 0), (.38*math.cos(a), .01, .38*math.sin(a))], .013, BLACK, 6)
    k.tube([(0, .30, 0), (0, 1.12, 0)], .018, BLACK, 8)
    k.box(-.20, 1.10, -.17, .20, 1.74, .17, ('cloth', rgb(30, 30, 32)), '', bevel=.014)
    k.box(-.175, 1.13, .168, .175, 1.71, .176, ('net', rgb(46, 46, 48)) if False else ('gloss', rgb(26, 26, 28)), 'b')
    for y, r in ((1.33, .135), (1.60, .065)):
        with k.at(0, y, .176, tilt=90):
            k.lathe([(r*1.06, 0), (r*1.06, .006), (r, .006), (r*.8, -.02+.022), (r*.3, .002), (r*.28, .010), (0, .016)], 20, BLACK, cap=False)
            k.lathe([(r*1.06, .0062), (r*1.0, .0065)], 20, STEEL, cap=False)
    k.box(.10, 1.665, .176, .165, 1.69, .178, BRASS, 'b')


@thing
def globe(k):
    """An opal globe on a long brass rod; the origin is the ceiling, the light .95 below."""
    k.lathe([(.075, 0), (.07, -.02), (.02, -.045)][::-1], 16, BRASS, cap=False)
    k.tube([(0, -.03, 0), (0, -.80, 0)], .009, BRASS, 7)
    k.lathe([(.055, -.835), (.06, -.82), (.03, -.795), (.012, -.78)], 16, BRASS, cap=False)
    r = .135
    k.lathe([(r*math.sin(PI*i/10), -.955-r*math.cos(PI*i/10)) for i in range(10)], 20, ('stucco', rgb(255, 218, 160), LIT), sharp=179, ao=.16, cap=False)


@thing
def tulip(k):
    """A wall bracket: one arm, a frilled glass."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.055, 0), (.05, .012), (.016, .022), (0, .024)], 16, BRASS, cap=False)
    k.tube([(0, -.01, .015), (0, -.055, .06), (0, -.045, .115), (0, .01, .125)], .007, BRASS, 7)
    k.lathe([(.024, .005), (.028, .02), (.014, .03)], 12, BRASS, (0, 0, .125), cap=False)
    for s in (1, -1):
        g = np.array([[((.030+.050*t+.006*t*t*math.cos(a*6))*math.cos(a), .03+.11*t, .125+(.030+.050*t+.006*t*t*math.cos(a*6))*math.sin(a)) for t in (0, .35, .7, 1)] for a in np.linspace(0, TAU, 25)])
        k.sheet(g, ('stucco', rgb(255, 206, 140), LIT), flip=s > 0, around=True, ao=.12)


@thing
def whisky_giant(k):
    """A bottle from a promotion, now full of coppers for the lifeboat."""
    k.lathe([(0, .003), (.085, 0), (.092, .01), (.092, .30), (.07, .36), (.028, .41), (.028, .47), (.033, .475), (.033, .49)], 18, 'glass', sharp=60, cap=False)
    k.lathe([(.082, .012), (.084, .17), (.05, .205), (0, .215)], 16, ('gilt', rgb(170, 96, 44)), cap=False)
    k.lathe([(.0925, .10), (.0925, .23)], 18, ('stucco', rgb(224, 206, 160)), cap=False)


@thing
def cloth_bar(k):
    """A tea towel nobody has wrung."""
    g = np.array([[(-.16+.32*i/7, .012+.010*math.sin(i*1.7+j)+.006*math.cos(j*2.1), -.09+.18*j/5+.012*math.sin(i*1.3)) for j in range(6)] for i in range(8)])
    k.sheet(g, dyed('cloth'), flip=True, two=True)


@thing
def cap(k):
    """A flat cap, left as a claim to a seat."""
    m = dyed('cloth')
    k.lathe([(.105, .008), (.125, .02), (.13, .045), (.10, .075), (.04, .085), (0, .084)], 16, m, cap=False)
    k.sheet([[(x*math.cos(0), .012-.010*abs(x)/.10, z*(1-.5*(x/.10)**2)+.06) for z in (.03, .10)] for x in np.linspace(-.09, .09, 7)], m, two=True)


# ---------------------------------------------------------------------------------------------------- Nell's Cafe
RED_V, PIPING = ('gloss', rgb(158, 26, 28), SHINY), ('gloss', rgb(236, 228, 206), SHINY)


@thing
def booth(k):
    """Half a booth, 1.1 m wide, its back at z = 0, screwed to the floor in 1962. One sits looking along +z."""
    wood = ('oak', rgb(120, 82, 54), SHINY)
    k.box(-.55, 0, .03, .55, .36, .38, wood, 'd', bevel=.006)
    k.box(-.55, 0, .37, .55, .08, .385, ('gloss', rgb(30, 28, 28)), 'db')
    k.box(-.555, .36, .02, .555, .39, .43, 'chrome', 'd', bevel=.006)
    for i in range(6):                                      # stuffed ribs, one of them mended with tape
        a, b = -.55+1.1*i/6, -.55+1.1*(i+1)/6
        k.box(a, .385, .05, b, .465, .43, RED_V, 'db', bevel=.022)
        with k.at(0, .44, .055, tilt=-5):
            k.box(a, 0, -.03, b, .56, .035, RED_V, 'db', bevel=.020)
    with k.at(0, .44, .055, tilt=-5):
        k.box(-.555, .55, -.052, .555, .585, .042, PIPING, '', bevel=.012)
        k.box(-.55, -.10, -.052, .55, .555, -.030, wood, 'd')
    k.box(-.55, .0, .0, .55, .36, .03, wood, 'df')
    k.box(.10, .466, .20, .17, .4675, .34, ('gloss', rgb(120, 122, 124)), 'd')


@thing
def stool_bolt(k):
    """A round seat on a post that goes into the floor."""
    k.lathe([(.11, 0), (.115, .008), (.10, .018), (.034, .03), (.030, .60), (.06, .64)], 16, STEEL, cap=False)
    k.lathe([(.165, .635), (.172, .645), (.172, .655)], 18, STEEL, cap=False)
    cushion(k, .172, .65, .715, RED_V, 18)


@thing
def sauce_tomato(k):
    """A tomato the size of a fist, with a green stalk that spits."""
    k.lathe([(0, .004), (.026, .0), (.045, .014), (.052, .036), (.046, .060), (.026, .074), (.010, .072)], 16, ('gloss', rgb(206, 28, 24), SHINY), cap=False)
    k.lathe([(.024, .073), (.012, .080), (.008, .102), (.003, .112), (0, .1125)], 10, ('gloss', rgb(40, 130, 50), SHINY), cap=False)
    for i in range(5):
        a = TAU*i/5
        k.quads([[(.008*math.cos(a+.6), .078, .008*math.sin(a+.6)), (.008*math.cos(a-.6), .078, .008*math.sin(a-.6)), (.034*math.cos(a-.1), .071, .034*math.sin(a-.1)), (.034*math.cos(a+.1), .071, .034*math.sin(a+.1))]],
                ('gloss', rgb(40, 130, 50), SHINY), two=True)


@thing
def sauce_brown(k):
    """Brown sauce in a bottle that is nothing but a bottle, its neck glued up with itself."""
    m = ('gloss', rgb(58, 28, 16), SHINY)
    k.lathe([(.028, 0), (.030, .006), (.030, .11), (.024, .135), (.0125, .155), (.0125, .185)], 8, m, cap=False, sharp=60)
    k.lathe([(.015, .182), (.0155, .186), (.0155, .204), (.012, .207), (0, .208)], 12, ('gloss', rgb(228, 222, 206), SHINY), cap=False)
    k.lathe([(.0306, .030), (.0306, .098)], 8, ('stucco', rgb(226, 190, 90)), cap=False)
    k.lathe([(.0310, .052), (.0310, .078)], 8, ('stucco', rgb(130, 24, 24)), cap=False)


@thing
def sugar(k):
    k.lathe([(0, .003), (.030, .0), (.033, .006), (.036, .085)], 12, 'glass', cap=False)
    k.lathe([(.029, .008), (.032, .052), (0, .060)], 12, ('stucco', rgb(246, 244, 236)), cap=False)
    k.lathe([(.037, .084), (.038, .092), (.030, .108), (.012, .116), (.007, .135), (0, .136)], 12, STEEL, cap=False)


@thing
def ash_foil(k):
    k.lathe([(0, .003), (.040, .003), (.050, .016), (.056, .016), (.052, .012), (.043, 0), (0, 0)][::-1], 14, STEEL, cap=False)
    for a in (.4, 2.2):
        k.tube([(.018*math.cos(a), .008, .018*math.sin(a)), (.044*math.cos(a+.5), .015, .044*math.sin(a+.5))], .0036, ('stucco', rgb(214, 160, 90)), 5)


def _mug(k, level):
    """A white pint of a mug, chipped; level: how full."""
    m = ('gloss', rgb(238, 236, 226), SHINY)
    k.lathe([(0, .002), (.038, 0), (.041, .006), (.043, .098), (.0405, .1005), (.0385, .096), (.037, .010), (0, .008)], 18, m, cap=False, sharp=60)
    k.tube([(.041, .082, 0), (.062, .080, 0), (.071, .055, 0), (.062, .030, 0), (.041, .024, 0)], .0058, m, 7)
    k.lathe([(.0434, .064), (.0436, .072)], 18, ('gloss', rgb(70, 110, 160), SHINY), cap=False)
    if level > 0:
        y, r = .010+.080*level, .0372+.0013*level
        k.lathe([(r, y), (0, y)], 18, ('gloss', rgb(156, 88, 44), SHINY), cap=False)
    else:                                                   # leaves, which know everything
        k.lathe([(.0370, .0105), (0, .0105)], 18, ('gloss', rgb(150, 92, 52), SHINY), cap=False)
        r = Random(5)
        for i in range(26):
            a, d = r.random()*TAU, .034*math.sqrt(r.random())*(1 if i % 3 else .5)
            with k.at(d*math.cos(a), .0112, d*math.sin(a), r.random()*180):
                k.box(-.0022, 0, -.0008, .0022, .0006, .0008, ('stucco', rgb(40, 22, 14)), 'd')


for _i, _l in enumerate((0., .22, .46, .72, 1.)):
    def _make(k, l=_l):
        _mug(k, l)
    _make.__name__ = f'nell_mug{_i}'
    thing(_make)


@thing
def urn(k):
    """Four gallons, a glass on its side that shows how many are left, and a tap that has scalded everybody once."""
    k.lathe([(.17, 0), (.18, .015), (.18, .05), (.165, .06)], 24, BLACK, cap=False)
    k.lathe([(.165, .055), (.175, .065), (.175, .43), (.168, .45), (.15, .458)], 26, STEEL, cap=False)
    k.lathe([(.156, .455), (.156, .47), (.12, .50), (.04, .515), (.012, .518), (.012, .535), (.026, .545), (.026, .56), (0, .568)], 24, STEEL, cap=False)
    for x in (-.182, .182):
        k.tube([(x, .33, -.03), (x*1.18, .34, -.03), (x*1.18, .34, .03), (x, .33, .03)], .008, BLACK, 6)
    k.tube([(0, .10, .17), (0, .10, .235), (0, .062, .245)], [.013, .012, .010], BRASS, 8)
    k.lathe([(.008, .10), (.009, .145), (.004, .15)], 8, BLACK, (0, 0, .215))
    k.box(-.028, .144, .208, .028, .156, .222, BLACK, bevel=.004)
    k.tube([(.075, .12, .162), (.075, .40, .162)], .006, 'glass', 6)
    for y in (.115, .405):
        k.box(.064, y-.008, .15, .086, y+.008, .176, BRASS)
    with k.at(-.07, .30, .160, tilt=90):
        k.lathe([(.03, 0), (.03, .012), (.026, .014), (0, .014)], 16, WHITE, cap=False)


@thing
def buns(k):
    """The glass case, 1.1 m: iced fingers, bread pudding in slabs, a pork pie that has seen the week."""
    for x in (-.54, .54):
        for z in (-.20, .20):
            k.box(x-.010, 0, z-.010, x+.010, .44, z+.010, STEEL, 'd')
    k.box(-.55, 0, -.21, .55, .03, .21, STEEL, 'd', bevel=.004)
    k.box(-.55, .43, -.21, .55, .45, .21, STEEL, '', bevel=.004)
    for a, b in (((-.54, .03, .20), (.54, .43, .20)), ((-.54, .03, -.20), (.54, .43, -.20))):
        k.quads([[(a[0], a[1], a[2]), (b[0], a[1], a[2]), (b[0], b[1], a[2]), (a[0], b[1], a[2])]], 'glass', two=True)
    for x in (-.54, .54):
        k.quads([[(x, .03, .2), (x, .03, -.2), (x, .43, -.2), (x, .43, .2)]], 'glass', two=True)
    k.box(-.53, .232, -.19, .53, .24, .15, STEEL, 'd')
    r = Random(8)
    dough = ('stucco', rgb(196, 132, 66))
    for i in range(7):                                      # iced fingers above
        with k.at(-.44+i*.085, .24, -.02+r.uniform(-.01, .01), turn=r.uniform(-6, 6)):
            k.tube([(0, .022, -.075), (0, .026, -.04), (0, .026, .04), (0, .022, .075)], [.016, .026, .026, .016], dough, 8)
            k.tube([(0, .036, -.066), (0, .041, -.03), (0, .041, .03), (0, .036, .066)], [.010, .019, .019, .010], ('gloss', rgb(246, 226, 230) if i % 3 else rgb(240, 150, 176), SHINY), 8)
    for i in range(3):                                      # and doughnuts
        with k.at(.24+i*.115, .24, .0):
            k.tube([(.036*math.cos(TAU*j/12), .020, .036*math.sin(TAU*j/12)) for j in range(13)], .020, dough, 8, closed=True)
    for i in range(4):                                      # bread pudding below
        with k.at(-.42+i*.125, .03, r.uniform(-.03, .03), turn=r.uniform(-9, 9)):
            k.box(-.048, 0, -.055, .048, .045, .055, ('stucco', rgb(110, 66, 36)), 'd', bevel=.006)
            k.box(-.046, .045, -.053, .046, .047, .053, ('stucco', rgb(226, 206, 170)), 'd')
    for i in range(2):
        k.lathe([(.05, 0), (.056, .045), (.060, .050), (.050, .062), (.010, .064), (0, .058)], 16, ('stucco', rgb(176, 104, 44)), (.16+i*.14, .03, -.02), cap=False)
    k.box(.36, .03, -.10, .50, .10, .04, ('stucco', rgb(232, 206, 150)), 'd', bevel=.02)


@thing
def helmet(k):
    m = dyed('gloss', SHINY)
    k.lathe([(.150, 0), (.152, .004), (.132, .012), (.128, .05), (.108, .10), (.066, .136), (0, .150)], 20, m, cap=False)
    k.box(-.012, .06, -.10, .012, .156, .10, m, 'd', bevel=.006)
    k.sheet([[(x, .006-.004*abs(x)/.1, z*(1-.35*(x/.11)**2)+.10) for z in (.02, .09)] for x in np.linspace(-.11, .11, 7)], m, two=True)


@thing
def plate_done(k):
    """What a set three leaves behind."""
    k.lathe([(0, .003), (.075, .004), (.10, .014), (.128, .018), (.126, .021), (.098, .017), (.074, .008), (0, .007)], 20, WHITE, cap=False)
    r = Random(6)
    for c, n, s in ((rgb(226, 170, 40), 4, .016), (rgb(196, 70, 30), 7, .009), (rgb(120, 60, 24), 3, .010)):
        for i in range(n):
            a, d = r.random()*TAU, .055*math.sqrt(r.random())
            k.lathe([(s*r.uniform(.6, 1.3), .0083), (0, .0098)], 9, ('gloss', c, SHINY), (d*math.cos(a), 0, d*math.sin(a)), cap=False)
    k.box(-.09, .018, -.03, -.045, .030, .012, ('stucco', rgb(196, 140, 74)), 'd', bevel=.004)
    for x, t in ((.02, -12), (.045, -7)):                   # knife and fork side by side, as one was taught
        with k.at(x, .021, .02, turn=t):
            k.box(-.006, 0, -.09, .006, .003, .10, STEEL, 'd')


@thing
def tin_big(k):
    """Three kilos of something."""
    k.lathe([(.078, 0), (.080, .004), (.078, .010), (.078, .165), (.080, .171), (.078, .175), (.074, .172), (0, .172)], 16, STEEL, cap=False)
    k.lathe([(.0787, .016), (.0787, .160)], 16, dyed('stucco'), cap=False)
    k.lathe([(.0793, .06), (.0793, .115)], 16, ('stucco', rgb(238, 230, 206)), cap=False)


@thing
def loaf(k):
    for i in range(13):
        k.box(-.055, 0, -.10+i*.0155, .055, .105, -.10+i*.0155+.012, ('stucco', rgb(240, 226, 192)), 'd', bevel=.004)
    k.box(-.057, 0, -.115, .057, .108, -.101, ('stucco', rgb(176, 110, 54)), 'd', bevel=.01)


@thing
def tea_pot(k):
    """Aluminium, for twelve."""
    m = ('chrome', rgb(190, 190, 188))
    k.lathe([(.09, 0), (.115, .02), (.125, .09), (.105, .16), (.07, .18)], 18, m, cap=False)
    k.lathe([(.072, .178), (.05, .20), (.012, .208), (.016, .225), (0, .232)], 16, m, cap=False)
    k.tube([(.11, .06, 0), (.17, .10, 0), (.20, .17, 0)], [.024, .016, .011], m, 8)
    k.tube([(-.10, .15, 0), (-.18, .155, 0), (-.19, .09, 0), (-.115, .05, 0)], .009, BLACK, 7)


@thing
def gumball(k):
    """Twopence once; tenpence now; the same balls."""
    k.lathe([(.16, 0), (.165, .01), (.15, .03), (.03, .05), (.026, .62), (.06, .66)], 16, ('gloss', rgb(150, 24, 24), SHINY), cap=False)
    k.box(-.085, .66, -.085, .085, .84, .085, ('gloss', rgb(176, 28, 26), SHINY), bevel=.012)
    k.box(-.04, .68, .085, .04, .73, .10, STEEL, bevel=.004)
    with k.at(0, .79, .085, tilt=90):
        k.lathe([(.028, 0), (.028, .006), (.012, .010), (.012, .022), (0, .023)], 14, STEEL, cap=False)
    k.lathe([(.07, .84), (.105, .88), (.125, .95), (.12, 1.03), (.09, 1.09), (.06, 1.11)], 18, 'glass', cap=False)
    k.lathe([(.065, 1.105), (.07, 1.12), (.05, 1.15), (.012, 1.16), (0, 1.17)], 16, ('gloss', rgb(176, 28, 26), SHINY), cap=False)
    r = Random(12)
    for i in range(46):
        y = .86+.15*(i/46)
        a, q = r.random()*TAU, (.045+.055*min(1, (y-.85)/.07))*(1 if i % 3 else .4)
        k.lathe([(0, -.013), (.0113, -.0065), (.0113, .0065), (0, .013)], 6, ('gloss', r.choice((rgb(214, 40, 40), rgb(240, 200, 50), rgb(60, 130, 210), rgb(70, 170, 80), rgb(240, 240, 236))), SHINY),
                (q*math.cos(a), y, q*math.sin(a)), cap=False, sharp=179)


@thing
def mop(k):
    """In its bucket, in the corner, never quite dry."""
    k.lathe([(.12, 0), (.15, .28), (.155, .285), (.148, .28), (.118, .012), (0, .012)], 16, ('gloss', rgb(60, 110, 160)), cap=False)
    k.lathe([(.130, .11), (0, .11)], 16, ('gloss', rgb(120, 116, 100), SHINY), cap=False)
    k.tube([(.02, .10, 0), (.10, 1.35, -.10)], .012, MID, 7)
    for i in range(10):
        a = TAU*i/10
        k.tube([(.02, .30, 0), (.02+.05*math.cos(a), .24, .05*math.sin(a)), (.02+.075*math.cos(a), .12, .075*math.sin(a))], .012, ('cloth', rgb(170, 164, 150)), 5)


@thing
def bread_tray(k):
    """Blue plastic, the property of somebody else, as it says on the side."""
    m = dyed('gloss')
    for z in (-.20, .20):
        k.box(-.32, 0, z-.008, .32, .13, z+.008, m, 'd')
    for x in (-.32, .32):
        k.box(x-.008, 0, -.20, x+.008, .13, .20, m, 'd')
    k.box(-.32, .01, -.20, .32, .02, .20, m, 'd')
    k.box(-.10, .045, .208, .10, .085, .2095, ('stucco', rgb(236, 236, 230)), 'b')


@thing
def holdall(k):
    """Somebody's tools and somebody's lunch."""
    m = dyed('cloth')
    k.lathe([(.13, -.25), (.14, -.22), (.14, .22), (.13, .25)], 12, m) if False else k.box(-.26, 0, -.12, .26, .23, .12, m, 'd', bevel=.06)
    k.box(-.24, .225, -.006, .24, .235, .006, STEEL, 'd')
    for z in (-.05, .05):
        k.tube([(-.13, .20, z*1.6), (-.10, .33, z*.8), (.10, .33, z*.8), (.13, .20, z*1.6)], .009, m, 6)


@thing
def tube_dead(k):
    """The tube that went in January, black at both ends; the origin is the ceiling."""
    k.box(-.62, -.05, -.03, .62, 0, .03, WHITE)
    k.tube([(-.48, -.075, 0), (.48, -.075, 0)], .0135, ('stucco', rgb(196, 200, 196)), 8)
    for s in (-1, 1):
        k.tube([(s*.60, -.075, 0), (s*.48, -.075, 0)], .0136, ('stucco', rgb(56, 52, 50)), 8)
        k.box(s*.61-.012, -.095, -.018, s*.61+.012, -.05, .018, WHITE)


@thing
def radio(k):
    """Kingsmere 97.1 and nothing else: the knob came off."""
    k.box(-.14, 0, -.045, .14, .155, .045, ('gloss', rgb(44, 40, 38)), bevel=.012)
    k.picture('radio_face', -.132, .008, .132, .147, .0475)
    k.tube([(-.12, .15, -.02), (-.12, .19, -.02), (.12, .19, -.02), (.12, .15, -.02)], .006, STEEL, 6)
    k.tube([(.10, .15, -.03), (.26, .46, -.05)], [.0025, .0015], STEEL, 5)


assert LIT and BRASS

# ---------------------------------------------------------------------------------------------------- the Golden Fry
GOLDEN, CHIP = ('stucco', rgb(214, 142, 50)), ('stucco', rgb(236, 190, 96))
WRAP = ('stucco', rgb(238, 236, 226))


def a_chip(k, x, y, z, turn, tilt, long, r):
    with k.at(x, y, z, turn=turn, tilt=tilt):
        c = ('stucco', rgb(int(226+16*r.random()), int(168+36*r.random()), int(70+44*r.random())))
        k.box(-.0058, -.0058, -long/2, .0058, .0058, long/2, c, bevel=.0014 if long > .07 else 0)


def heap(k, n, seed, wide, high, y=.0):
    """n chips, as they fall."""
    r = Random(seed)
    for i in range(n):
        a, q = r.random()*TAU, wide*math.sqrt(r.random())
        a_chip(k, q*math.cos(a), y+high*(1-(q/wide)**2)*r.uniform(.35, 1.)+.006, q*math.sin(a)*.8, r.random()*180, r.uniform(-26, 26), r.uniform(.045, .085), r)


def paper_sheet(k, size, lift, seed, m=WRAP, y=0.):
    """White paper that has been handled; lift: how far its edges stand up."""
    r = Random(seed)
    g = np.array([[(size*(i/6-.5), y+.0015+lift*max(abs(i/6-.5), abs(j/6-.5))**2*4+.004*r.random(), size*.82*(j/6-.5)) for j in range(7)] for i in range(7)])
    k.sheet(g, m, flip=True, smooth=False, two=True)


@thing
def chip_paper(k):
    paper_sheet(k, .40, .012, 1)
    paper_sheet(k, .30, .010, 2, ('stucco', rgb(224, 224, 214)), .004)


def _heaps():
    for i, n in enumerate((3, 14, 26, 44)):
        def make(k, i=i, n=n):
            paper_sheet(k, .38, .050, 4)
            heap(k, n, 7, .030+.022*i, .010+.014*i, .010)
        make.__name__ = f'chips_{i}'
        thing(make)


_heaps()


@thing
def chip_half(k):
    """Two sides folded in."""
    heap(k, 26, 7, .08, .045, .008)
    for s in (-1, 1):
        g = np.array([[(s*(.02+.085*i/4), .062-.050*(i/4)**2+.004*math.sin(j*2+i), .115*(j/3-.5)*1.8) for j in range(4)] for i in range(5)])
        k.sheet(g, WRAP, smooth=False, two=True)
    paper_sheet(k, .24, .02, 5)


@thing
def chip_parcel(k):
    """Wrapped: warm, square, already going see-through at one corner."""
    k.box(-.105, 0, -.068, .105, .060, .068, WRAP, 'd', bevel=.016)
    k.quads([[(-.105, .0605, .030), (.060, .0605, .068), (.105, .0605, .010), (-.02, .0615, -.050)]], ('stucco', rgb(250, 248, 240)))
    k.lathe([(.024, .0618), (0, .0620)], 9, ('stucco', rgb(206, 196, 160)), (.06, 0, -.03), cap=False)


@thing
def chip_fork(k):
    """One chip on a wooden fork, the chip away from her."""
    a_chip(k, 0, .012, .030, 4, 8, .072, Random(3))
    w = ('stucco', rgb(226, 194, 136))
    k.box(-.0055, -.001, -.085, .0055, .0012, -.010, w)
    for x in (-.0045, .0045):
        k.box(x-.0016, -.001, -.012, x+.0016, .0012, .022, w)


@thing
def scoop(k):
    """An aluminium shovel, its load on it."""
    m = ('chrome', rgb(200, 200, 196))
    g = np.array([[(-.055+.110*i/6, .030*abs(i/3-1)**2.2, -.09+.17*j/3) for j in range(4)] for i in range(7)])
    k.sheet(g, m, flip=True, two=True)
    k.tube([(0, .014, .075), (0, .030, .12), (0, .034, .22)], [.010, .011, .013], ('oak', rgb(120, 80, 50), SHINY), 7)
    heap(k, 18, 9, .046, .034, .006)


@thing
def salt_big(k):
    """Holds a pound of it."""
    k.lathe([(.036, 0), (.040, .006), (.036, .10), (.038, .108), (.030, .128), (.012, .137), (0, .138)], 16, ('chrome', rgb(200, 200, 200)), cap=False)
    k.lathe([(.0385, .036), (.0375, .066)], 16, ('gloss', rgb(40, 110, 96)), cap=False)


@thing
def vinegar(k):
    """Brown, cut glass, a hole in its cork."""
    k.lathe([(0, .003), (.028, 0), (.031, .006), (.031, .10), (.022, .122), (.012, .134), (.012, .152)], 10, ('gloss', rgb(92, 44, 16), SHINY), cap=False, sharp=40)
    k.lathe([(.0142, .148), (.0142, .164), (.006, .180), (.004, .184), (0, .184)], 10, ('gloss', rgb(236, 230, 214), SHINY), cap=False)
    k.lathe([(.0316, .036), (.0316, .078)], 10, ('stucco', rgb(232, 224, 196)), cap=False)


@thing
def forks(k):
    """A pot of wooden forks. Take one."""
    k.lathe([(.036, 0), (.042, .075), (.040, .075), (.034, .006), (0, .006)], 14, ('gloss', rgb(40, 110, 96), SHINY), cap=False)
    r = Random(4)
    for i in range(22):
        a, q = r.random()*TAU, .024*math.sqrt(r.random())
        with k.at(q*math.cos(a), .02, q*math.sin(a), turn=r.random()*360, tilt=r.uniform(-14, 14)):
            k.box(-.005, 0, -.0008, .005, .082+.012*r.random(), .0008, ('stucco', rgb(226, 194, 136)), 'd')


@thing
def fish_fried(k):
    """In batter, a hand and a half long, bent as it was when it hit the fat."""
    p = [(-.125, .018, .0), (-.10, .024, .004), (-.05, .032, .010), (.0, .034, .008), (.05, .030, .0), (.09, .024, -.010), (.115, .030, -.016), (.140, .034, -.020)]
    k.tube(p, [.010, .026, .038, .040, .034, .020, .024, .008], GOLDEN, 9)
    r = Random(6)
    for i in range(16):
        x, a = r.uniform(-.10, .10), r.uniform(-.2, math.pi+.2)
        k.lathe([(0, -.006), (.007, 0), (0, .006)], 5, ('stucco', rgb(230, 164, 70)), (x, .032+.030*math.sin(a), .004+.034*math.cos(a)), cap=False, sharp=179)


@thing
def fry_glass(k):
    """One bay of the hot cabinet, 1.0 m: glass to both sides, chrome round it, a rail of light above."""
    for z0, z1 in ((.17, .10), (-.17, -.17)):
        k.quads([[(-.49, .02, z0), (.49, .02, z0), (.49, .44, z1), (-.49, .44, z1)]], 'glass', two=True)
        k.box(-.5, .0, z0-.008, .5, .022, z0+.008, STEEL)
        k.box(-.5, .43, z1-.010, .5, .455, z1+.010, STEEL)
    for x in (-.495, .495):
        k.bars([(x, .01, .17), (x, .01, -.17)], [(x, .44, .10), (x, .44, -.17)], .014, STEEL)


@thing
def chip_heap_big(k):
    """What waits in the hot end of the range."""
    heap(k, 150, 21, .20, .15, .0)


@thing
def pie(k):
    k.lathe([(.05, 0), (.058, .030), (.062, .034), (.052, .042), (.010, .044), (0, .038)], 14, ('stucco', rgb(196, 124, 54)), cap=False)


@thing
def saveloy(k):
    k.tube([(-.07, .014, 0), (-.05, .016, .004), (.05, .016, .004), (.07, .014, 0)], [.006, .0135, .0135, .006], ('gloss', rgb(190, 60, 34), SHINY), 8)


@thing
def fish_gold(k):
    """In the tank by the door: it has seen what goes on. It swims along +x."""
    m = dyed('gloss', SHINY)
    k.tube([(-.030, 0, 0), (-.018, 0, 0), (0, .001, 0), (.018, 0, 0), (.028, -.001, 0)], [.002, .009, .013, .010, .003], m, 8)
    for s in (-1, 1):
        k.quads([[(-.028, 0, 0), (-.052, s*.016, 0), (-.050, s*.004, 0), (-.044, 0, 0)]], m, two=True)
        k.lathe([(0, -.002), (.002, 0), (0, .002)], 6, BLACK, (.021, .003, s*.0075), cap=False)
    k.quads([[(-.012, .010, 0), (.010, .011, 0), (.002, .024, 0), (-.012, .021, 0)]], m, two=True)


@thing
def tank(k):
    """Ninety centimetres of water, gravel, a diver, a castle. Its light is on the lid."""
    k.box(-.46, 0, -.19, .46, .025, .19, BLACK)
    k.box(-.46, .44, -.19, .46, .52, .19, BLACK, bevel=.008)
    for x in (-.452, .452):
        for z in (-.182, .182):
            k.box(x-.007, .025, z-.007, x+.007, .44, z+.007, BLACK, 'ud')
    for z in (-.186, .186):
        k.quads([[(-.45, .025, z), (.45, .025, z), (.45, .44, z), (-.45, .44, z)]], 'glass', two=True)
    for x in (-.456, .456):
        k.quads([[(x, .025, .185), (x, .025, -.185), (x, .44, -.185), (x, .44, .185)]], 'glass', two=True)
    k.quads([[(-.44, .025, -.175), (.44, .025, -.175), (.44, .44, -.175), (-.44, .44, -.175)]], ('stucco', rgb(20, 70, 90), LIT), ao=.05)
    r = Random(14)
    g = np.array([[(-.445+.89*i/12, .045+.018*r.random()+.02*math.sin(i*.7), -.175+.35*j/5) for j in range(6)] for i in range(13)])
    k.sheet(g, ('gravel', rgb(255, 230, 200)), flip=True, smooth=False)
    for i in range(9):                                      # weed
        x, z = r.uniform(-.40, .40), r.uniform(-.15, .06)
        for j in range(3):
            a = r.random()*TAU
            q = [(x, .05, z), (x+.02*math.cos(a), .16, z+.02*math.sin(a)), (x+.035*math.cos(a+.6), .24+.12*r.random(), z+.03*math.sin(a+.6))]
            k.tube(q, [.004, .0035, .001], ('gloss', rgb(50, 120, 60), SHINY), 4, cap=False)
    k.box(-.30, .05, -.12, -.16, .14, -.02, ('stucco', rgb(170, 160, 150)), 'd', bevel=.006)          # the castle
    for x in (-.30, -.16):
        k.lathe([(.028, .05), (.028, .20), (.034, .205), (.034, .225), (.026, .225)], 10, ('stucco', rgb(170, 160, 150)), (x, 0, -.07), cap=False)
    k.lathe([(.016, .05), (.020, .075), (.014, .095), (.018, .115), (.010, .128), (0, .130)], 10, ('gilt', 0xFFFFFFFF), (.20, 0, .04), cap=False)                  # the diver
    k.box(-.44, .425, -.12, .44, .438, .12, ('stucco', rgb(210, 246, 240), LIT), 'u', ao=.18)


@thing
def sack(k):
    """Half a hundredweight of King Edwards, eyes still in."""
    m = ('cloth', rgb(176, 146, 100))
    r = Random(2)
    prof = [(.150, 0), (.205, .045), (.222, .16), (.205, .30), (.212, .40), (.185, .47), (.196, .505), (.170, .515), (.155, .46)]
    bump = [[r.uniform(-.013, .013) for _ in range(12)] for _ in prof]
    g = np.array([[((q+bump[j][i % 12]*(1 if 0 < j else .4))*math.cos(TAU*i/12), y+(.020*math.sin(i*1.9) if j > 4 else 0), -(q+bump[j][i % 12]*(1 if 0 < j else .4))*math.sin(TAU*i/12)) for j, (q, y) in enumerate(prof)]
                  for i in range(13)])
    k.sheet(g, m, around=True)
    k.lathe([(.17, .43), (0, .45)], 10, ('soil', rgb(150, 110, 80)), cap=False)
    for i in range(16):                                     # what is in it
        a, q = r.random()*TAU, .125*math.sqrt(r.random())
        with k.at(q*math.cos(a), .455+.03*(1-q/.13)+.012*r.random(), q*math.sin(a), turn=r.random()*360):
            s = r.uniform(.026, .038)
            k.lathe([(0, -s*.75), (s*.75, -s*.45), (s, 0), (s*.75, s*.45), (0, s*.75)], 8, ('stucco', r.choice((rgb(176, 136, 84), rgb(158, 118, 70), rgb(190, 152, 100)))), sharp=179, cap=False)


@thing
def trays(k):
    """White foam, for those who want theirs open."""
    for i in range(12):
        k.box(-.085+.001*(i % 3), .011*i, -.06, .085+.001*(i % 2), .011*i+.009, .06, ('stucco', rgb(240, 240, 234) if i % 2 else rgb(226, 226, 220)), 'd')


@thing
def bin(k):
    """For papers. Two thirds of the town uses it."""
    k.lathe([(.13, 0), (.165, .60), (.17, .61), (.158, .60), (.128, .02), (0, .02)], 18, ('gloss', rgb(26, 78, 70)), cap=False)
    r = Random(3)
    for i in range(7):
        a, q = r.random()*TAU, .08*math.sqrt(r.random())
        with k.at(q*math.cos(a), .52+.05*r.random(), q*math.sin(a), turn=r.random()*360, tilt=r.uniform(-40, 40)):
            g = np.array([[(.055*(u-1.5)+r.uniform(-.012, .012), r.uniform(-.018, .03), .055*(v-1.5)+r.uniform(-.012, .012)) for v in range(4)] for u in range(4)])
            k.sheet(g, WRAP, smooth=False, two=True)


assert bottle and fill and tumbler and Random and DARK and DYE
