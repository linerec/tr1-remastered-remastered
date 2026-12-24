"""Small things of the Kingsmere Courier and of Radio Kingsmere 97.1 (places_press.py). np_: the paper, ra_: the wireless. See room_things.py."""
import math
from random import Random

import numpy as np

import paint_press  # noqa: F401
from kit import rgb
from room_kit import ALWAYS, LIT, SHINY
from room_things import BLACK, BRASS, PI, STEEL, TAU, dyed, thing

G = 'gloss'
BEIGE, BEIGED = (G, rgb(206, 198, 176)), (G, rgb(178, 170, 148))
GREY, GREYD, CHAR = (G, rgb(136, 140, 138)), (G, rgb(92, 96, 96)), (G, rgb(44, 46, 48))
PAPER, NEWS = ('stucco', rgb(236, 232, 220)), ('stucco', rgb(206, 200, 184))
LEAF = ('gloss', rgb(240, 236, 224))                          # one sheet that stands up by itself: the relief of stucco makes it a rag
OAK, OAKD = ('oak', rgb(150, 106, 68)), ('oak', rgb(98, 68, 46), SHINY)
STEELG = ('metal', rgb(108, 120, 112))
RED = (G, rgb(170, 34, 28), SHINY)


def flat(k, x, y, z, w, d, m, turn=0., thick=.0016):
    """A sheet of paper on something level."""
    with k.at(x, y, z, turn=turn):
        k.box(-w/2, 0, -d/2, w/2, thick, d/2, m, 'd')


# ---------------------------------------------------------------------------------------------------- to work at
@thing
def np_desk(k):
    """A steel desk of 1958 with a lino top; somebody has kept every drawer from shutting. The one who sits looks to -z."""
    w, d, h = .70, .38, .735
    k.box(-w, h-.035, -d, w, h, d, dyed('gloss'), 'd', bevel=.008)
    k.box(-w+.015, h, -d+.015, w-.015, h+.003, d-.015, (G, rgb(78, 96, 80)), 'd')
    for s in (-1, 1):
        a, b = sorted((s*(w-.02), s*(w-.40)))
        k.box(a, .10, -d+.02, b, h-.035, d-.02, dyed('gloss'), 'u', bevel=.006)
        for j, (y0, y1) in enumerate(((.13, .33), (.345, .545), (.56, .685))):
            out = .012+.030*((j+(s > 0)) % 3 == 1)
            k.box(a+.015, y0, d-.02, b-.015, y1, d-.02+out, dyed('gloss'), 'b', bevel=.004)
            k.box((a+b)/2-.045, (y0+y1)/2+.01, d-.02+out, (a+b)/2+.045, (y0+y1)/2+.026, d-.006+out, STEEL, 'b')
        for x in (a+.03, b-.03):
            for z in (-d+.05, d-.05):
                k.box(x-.018, 0, z-.018, x+.018, .10, z+.018, CHAR, 'u')
    k.box(-w+.40, .30, -d+.02, w-.40, h-.035, -d+.035, dyed('gloss'), 'u')


@thing
def np_chair(k):
    """A typist's chair: a star of five, a pad, a back on a spring."""
    for i in range(5):
        a = TAU*i/5
        c, s = math.cos(a), math.sin(a)
        k.tube([(.03*c, .10, .03*s), (.24*c, .055, .24*s)], [.020, .013], GREYD, 6)
        k.lathe([(.020, .0), (.024, .02), (.018, .045)], 8, CHAR, (.245*c, 0, .245*s))
    k.lathe([(.028, .08), (.028, .24), (.016, .25), (.016, .42)], 10, STEEL, cap=False)
    k.box(-.20, .425, -.19, .20, .475, .20, dyed('cloth'), '', bevel=.022)
    k.tube([(0, .43, -.17), (0, .47, -.27), (0, .72, -.25)], .013, STEEL, 7)
    with k.at(0, .74, -.245, tilt=-5):
        k.box(-.19, -.13, -.022, .19, .13, .022, dyed('cloth'), '', bevel=.020)


def crt(k, picture, y=.0, s=1.):
    """Fourteen inches of beige; its foot at y."""
    with k.at(0, y, 0, scale=s):
        k.lathe([(.11, 0), (.115, .008), (.06, .026), (.05, .045)], 16, BEIGED, cap=False)
        with k.at(0, .205, 0, tilt=-5):
            k.box(-.185, -.165, -.10, .185, .165, .13, BEIGE, '', bevel=.016)
            k.box(-.13, -.12, -.24, .13, .11, -.10, BEIGED, 'f', bevel=.03)
            k.boxes([(-.10, -.09+i*.022, -.2430, .10, -.082+i*.022, -.238) for i in range(8)], CHAR, 'f')
            k.box(-.155, -.110, .126, .155, .135, .1325, CHAR, 'b')
            k.picture(picture, -.142, -.100, .142, .125, .1350, flags=ALWAYS)
            k.boxes([(.05+i*.022, -.145, .13, .064+i*.022, -.134, .136) for i in range(4)], BEIGED, 'b')
            k.box(.15, -.145, .13, .160, -.137, .134, (G, rgb(90, 230, 110), ALWAYS), 'b', ao=.12)


def keyboard(k, x=0., z=.33, turn=0.):
    with k.at(x, .010, z, turn=turn, tilt=5):
        k.box(-.225, -.010, -.080, .225, .012, .080, BEIGE, '', bevel=.006)
        k.boxes([(-.212+i*.0245+(j % 2)*.006, .012, -.066+j*.027, -.212+i*.0245+.020+(j % 2)*.006, .021, -.066+j*.027+.022) for i in range(17) for j in range(4)], (G, rgb(224, 219, 202)), 'd')
        k.box(-.10, .012, .046, .08, .020, .068, (G, rgb(224, 219, 202)), 'd')


for _i in range(4):
    def _pc(k, i=_i):
        """One of the first computers: the box lies under its screen, a list of who may use it is taped to the side."""
        k.box(-.20, 0, -.20, .20, .105, .19, BEIGE, 'd', bevel=.006)
        k.box(.02, .060, .19, .17, .088, .194, BEIGED, 'b')
        k.box(.03, .072, .194, .16, .075, .1965, CHAR, 'b')
        k.box(-.17, .02, .19, -.02, .035, .193, CHAR, 'b')
        crt(k, f'np_screen{i}', .105)
        keyboard(k, .01, .33, (3, -4, 0, 6)[i])
        k.tube([(.24, .012, .24), (.27, .010, .18), (.24, .010, .05), (.21, .02, -.05)], .003, BEIGED, 4)
        k.box(.225, 0, .235, .275, .028, .330, BEIGE, 'd', bevel=.010)
        if i % 2:
            flat(k, -.185, .32, .131, .05, .05, (G, rgb(248, 228, 90)), 8)
    _pc.__name__ = f'np_pc{_i}'
    thing(_pc)


@thing
def np_golf(k):
    """An electric typewriter of 1973, the colour of a filing cabinet; it hums when it is thinking."""
    m = dyed('gloss')
    k.box(-.23, .0, -.18, .23, .05, .20, m, 'd', bevel=.018)
    k.sheet([[(x, y, z) for x in (-.23, -.12, .12, .23)] for y, z in ((.05, .055), (.105, .01), (.145, -.05), (.150, -.14), (.05, -.18))], m, flip=True)
    for s in (-1, 1):
        k.poly([(s*.23, .05, .055), (s*.23, .105, .01), (s*.23, .145, -.05), (s*.23, .150, -.14), (s*.23, .05, -.18)][::-s], m)
    k.boxes([(-.175+i*.0265+j*.007, .05, .060+j*.030, -.175+i*.0265+.021+j*.007, .064-.004*j, .060+j*.030+.022) for i in range(12) for j in range(4)], BLACK, 'd')
    k.tube([(-.215, .160, -.095), (.215, .160, -.095)], .021, CHAR, 12)
    for s in (-1, 1):
        k.tube([(s*.215, .160, -.095), (s*.250, .160, -.095)], .016, CHAR, 10)
    k.sheet([[(x, .170+.11*t, -.112-.035*t*t) for x in (-.105, .105)] for t in np.linspace(0, 1.9, 6)], LEAF, two=True)
    lie = lambda y: -.112-.035*((y-.170)/.11)**2              # noqa: E731    how the sheet falls back; what is typed stands on its front
    k.boxes([(-.085, y, lie(y)+.0002, .06+.02*(i % 3), y+.003, lie(y)+.0024) for i, y in enumerate(.215+.018*j for j in range(6))], (G, rgb(60, 60, 66)), 'b')


@thing
def np_old(k):
    """The one nobody dares to throw out: 1931, black, gold lines, a page still in it. The origin is the desk."""
    m, gold = (G, rgb(16, 16, 18), SHINY), BRASS
    k.box(-.17, .012, -.17, .17, .045, .19, m, '', bevel=.010)
    for x in (-.15, .15):
        for z in (-.15, .16):
            k.lathe([(.016, 0), (.016, .014)], 8, CHAR, (x, 0, z))
    for s in (-1, 1):
        k.box(s*.155-.014, .045, -.16, s*.155+.014, .215, .03, m, 'd', bevel=.010)
        k.box(s*.155-.010, .10, .030, s*.155+.010, .104, .0315, gold, 'b')
    k.box(-.145, .045, -.16, .145, .19, -.11, m, 'd', bevel=.012)
    a = np.linspace(.15, PI-.15, 26)
    k.bars([(.02*math.cos(t), .125, .015) for t in a], [(.115*math.cos(t), .128+.028*math.sin(t), -.085+.10*(1-math.sin(t))) for t in a], .003, STEEL)     # the basket of types
    k.box(-.12, .19, -.10, .12, .215, -.085, m, '', bevel=.004)
    k.picture('np_oldname', -.075, .193, .075, .211, -.0828)
    for j in range(4):
        for i in range(10):
            c = (-.118+i*.0255+j*.006, .072+.017*(3-j), .055+j*.031)
            k.tube([(c[0], .05, c[2]-.05), (c[0], c[1]-.004, c[2]-.004), c], .0018, STEEL, 4, cap=False)
            k.lathe([(.0100, -.001), (.0105, .002), (.0100, .004)], 10, STEEL, c, cap=False)
            k.lathe([(.0092, .0035), (0, .0042)], 10, (G, rgb(236, 230, 212), SHINY), c, cap=False)
    k.box(-.075, .052, .176, .075, .062, .186, m, 'd', bevel=.003)
    k.tube([(-.20, .235, -.115), (.20, .235, -.115)], .021, ('rubber', rgb(60, 60, 62)), 14)
    for s in (-1, 1):
        k.tube([(s*.20, .235, -.115), (s*.235, .235, -.115)], .017, BLACK, 12)
    k.tube([(-.21, .245, -.10), (-.245, .262, -.05), (-.262, .285, .01)], [.006, .005, .007], STEEL, 6)      # the lever one throws
    for s in (-1, 1):
        k.lathe([(.034, 0), (.036, .004), (.034, .010), (0, .011)], 16, STEEL, (s*.065, .192, -.03), cap=False)
    k.sheet([[(x, .245+.12*t, -.138-.03*t*t) for x in (-.105, .105)] for t in np.linspace(0, 1.55, 6)], LEAF, two=True)


@thing
def np_crane(k):
    """A lamp on two arms with springs; its clamp or foot at the origin, the head hangs forward to +z."""
    m = dyed('gloss', SHINY)
    k.lathe([(.085, 0), (.088, .010), (.080, .020), (.020, .026), (.014, .05)], 20, m, cap=False)
    p = [(0, .05, 0), (0, .36, -.16), (0, .60, .14)]
    for x in (-.009, .009):
        k.tube([(x, p[0][1], p[0][2]), (x, p[1][1], p[1][2])], .0045, m, 6)
        k.tube([(x, p[1][1], p[1][2]), (x, p[2][1], p[2][2])], .0045, m, 6)
    for x in (-.018, .018):
        k.tube([(x, .10, -.015), (x, .19, -.055)], .006, STEEL, 6)
    k.tube([(-.02, .36, -.16), (.02, .36, -.16)], .010, m, 8)
    with k.at(0, .60, .14, tilt=24):
        k.lathe([(.075, -.13), (.068, -.075), (.040, -.030), (.030, .022), (.020, .030), (0, .032)], 20, m, cap=False)
        k.lathe([(.075, -.13), (.073, -.128), (.066, -.075), (.038, -.030), (0, -.026)][::-1], 20, (G, rgb(240, 236, 224), LIT), ao=.10, cap=False)
        k.lathe([(0, -.112), (.024, -.096), (.026, -.075), (.014, -.045)], 12, ('stucco', rgb(255, 226, 176), LIT), ao=.9, cap=False)


# ---------------------------------------------------------------------------------------------------- paper
@thing
def np_tray(k):
    """IN, OUT, and the one in the middle where things stay."""
    r = Random(5)
    for j in range(3):
        y = .012+j*.085
        k.line([(-.13, y, -.17), (.13, y, -.17), (.13, y, .17), (-.13, y, .17)], .006, CHAR, closed=True)
        k.line([(-.13, y+.045, .10), (-.13, y+.045, -.17), (.13, y+.045, -.17), (.13, y+.045, .10)], .005, CHAR)
        for i in range(5):
            k.tube([(-.10+i*.05, y, -.17), (-.10+i*.05, y, .17)], .0025, CHAR, 4, cap=False)
        for i in range((3, 8, 5)[j]):
            flat(k, r.uniform(-.01, .01), y+.004+i*.0042, r.uniform(-.01, .012), .21, .297, PAPER if i % 3 else NEWS, r.uniform(-5, 5), .003)
    for x in (-.13, .13):
        for z in (-.17, .10):
            k.box(x-.004, 0, z-.004, x+.004, .235, z+.004, CHAR)


for _i in range(4):
    def _heap(k, i=_i):
        """Copy, proofs, cuttings: what a desk grows when nobody looks."""
        r = Random(30+i)
        y = 0.
        for n in range((9, 16, 7, 22)[i]):
            big = r.random() < .3
            t = r.choice((.0016, .0016, .004, .010))
            flat(k, r.uniform(-.02, .02), y, r.uniform(-.02, .02), .297 if big else .21, .42 if big and i % 2 else .297, r.choice((PAPER, PAPER, NEWS, NEWS, ('stucco', rgb(238, 216, 150)), ('stucco', rgb(214, 226, 230)))), r.uniform(-14, 14), t)
            y += t
        k.lying(('np_copy0', 'np_copy1', 'np_galley', 'np_copy0')[i], -.095, -.135, .095, .135, y+.0022)
    _heap.__name__ = f'np_heap{_i}'
    thing(_heap)


for _i in range(2):
    def _sheetcopy(k, i=_i):
        k.box(-.105, 0, -.148, .105, .0024, .148, PAPER, 'ud')
        k.lying(f'np_copy{i}', -.105, -.148, .105, .148, .0024)
    _sheetcopy.__name__ = f'np_sheet{_i}'
    thing(near=True)(_sheetcopy)


@thing(near=True)
def np_strip(k):
    """A galley: a yard of story, not yet cut."""
    k.box(-.055, 0, -.26, .055, .0024, .26, PAPER, 'ud')
    k.lying('np_galley', -.055, -.26, .055, .26, .0024)


@thing
def np_spike(k):
    """What was not printed. The newest one on top is about a cat."""
    k.lathe([(.048, 0), (.050, .008), (.040, .014), (.004, .018), (.0025, .20), (0, .212)], 16, BRASS, cap=False)
    r = Random(6)
    for i in range(17):
        flat(k, r.uniform(-.012, .012), .024+i*.0062, r.uniform(-.012, .012), r.uniform(.09, .14), r.uniform(.07, .15), PAPER if i % 3 else NEWS, r.uniform(0, 90))


@thing
def np_bundle(k):
    """Fifty Couriers in string, as they leave by the back door."""
    r = Random(9)
    for i in range(13):
        k.box(-.19+r.uniform(-.006, .006), i*.0165, -.15+r.uniform(-.006, .006), .19+r.uniform(-.006, .006), (i+1)*.0165-.0012, .15+r.uniform(-.006, .006), NEWS, 'd' if i else '')
    k.lying('np_front', -.185, -.145, .185, .145, .2156)
    for a, b in (((-.20, 0), (.20, 0)), ((0, -.16), (0, .16))):
        k.tube([(a[0], .0, a[1]), (a[0], .217, a[1]), (b[0], .217, b[1]), (b[0], .0, b[1])], .0025, ('fabric', rgb(214, 196, 150)), 5, cap=False)


@thing
def np_bin(k):
    """A wire basket, and the first line of the leader in eleven versions."""
    k.lathe([(.115, .0), (.15, .30)], 16, ('metal', rgb(96, 100, 98)), cap=False)
    k.lathe([(.113, .004), (.148, .30)][::-1], 16, ('metal', rgb(70, 72, 72)), cap=False)
    k.lathe([(.113, .004), (0, .004)], 16, CHAR, cap=False)
    r = Random(2)
    for i in range(16):
        a, d = r.random()*TAU, .105*math.sqrt(r.random())
        with k.at(d*math.cos(a), .20+.10*r.random(), d*math.sin(a), r.random()*360, r.random()*180):
            k.lathe([(0, -.040), (.030, -.026), (.041, .002), (.026, .028), (0, .038)], 6, PAPER if i % 3 else NEWS, sharp=10, cap=False)


@thing
def np_bike(k):
    """The evening round: a carrier cycle of 1948, small wheel in front, a plate in the frame, forty Couriers over the wheel. It goes
    along x; the origin is the ground between its wheels."""
    m, tyre = (G, rgb(30, 62, 48), SHINY), ('rubber', rgb(70, 70, 72))
    def wheel(x, r):
        a = np.linspace(0, TAU, 25)
        k.tube([(x+r*math.cos(t), r+.012+r*math.sin(t), 0) for t in a], .017, tyre, 6, closed=True)
        k.tube([(x+(r-.024)*math.cos(t), r+.012+(r-.024)*math.sin(t), 0) for t in a], .008, STEEL, 5, closed=True)
        k.tube([(x, r+.012, -.045), (x, r+.012, .045)], .018, STEEL, 8)
        k.bars([(x+.016*math.cos(t), r+.012+.016*math.sin(t), .02*(-1)**i) for i, t in enumerate(np.linspace(0, TAU, 18, endpoint=False))],
               [(x+(r-.03)*math.cos(t+.25*(-1)**i), r+.012+(r-.03)*math.sin(t+.25*(-1)**i), 0) for i, t in enumerate(np.linspace(0, TAU, 18, endpoint=False))], .0022, STEEL)
    wheel(-.52, .315)
    wheel(.56, .235)
    seat, crank, head, low = (-.24, .74, 0), (-.08, .29, 0), (.36, .80, 0), (.42, .56, 0)
    for a, b, r in ((seat, crank, .015), (crank, low, .017), (seat, head, .015), ((.35, .86, 0), (.44, .50, 0), .018)):
        k.tube([a, b], r, m, 8)
    for z in (-.05, .05):
        k.tube([(seat[0]+.02, seat[1]-.06, z*.3), (-.52, .327, z)], .009, m, 6)
        k.tube([crank[:2]+(z*.5,), (-.52, .327, z)], .010, m, 6)
        k.tube([(.44, .50, z*.6), (.50, .44, z), (.56, .247, z)], .010, m, 6)
        k.tube([(.36, .56, z*3.6), (.80, .56, z*3.6)], .008, m, 6)
        k.tube([(.56, .247, z*1.1), (.62, .56, z*3.6)], .007, m, 6)
    k.box(-.17, .36, -.006, .32, .66, .006, m, '', bevel=.004)
    for turn in (0, 180):
        with k.at(.075, .51, 0, turn=turn):
            k.picture('np_bikeplate', -.225, -.11, .225, .11, .0084)
    k.tube([(-.26, .72, 0), (-.27, .90, 0)], .011, STEEL, 7)                                                   # the saddle
    k.box(-.40, .90, -.085, -.16, .945, .085, ('cloth', rgb(70, 42, 28), SHINY), '', bevel=.022)
    k.tube([(.35, .86, 0), (.345, 1.0, 0)], .011, STEEL, 7)
    k.tube([(.18, 1.03, -.29), (.30, 1.04, -.24), (.35, 1.0, -.08), (.35, 1.0, .08), (.30, 1.04, .24), (.18, 1.03, .29)], .010, STEEL, 7)
    for z in (-.29, .29):
        k.tube([(.18, 1.03, z), (.08, 1.02, z*1.02)], .014, BLACK, 7)
    with k.at(-.08, .29, .07, tilt=90):
        k.lathe([(.085, 0), (.085, .006), (.03, .008)], 22, STEEL, cap=False)
    k.tube([(-.08, .29, .09), (-.01, .15, .09)], .008, STEEL, 6)
    k.tube([(-.08, .29, -.09), (-.15, .43, -.09)], .008, STEEL, 6)
    k.box(-.05, .135, .09, .03, .155, .17, CHAR)
    k.box(-.19, .42, -.17, -.11, .44, -.09, CHAR)
    k.tube([(-.55, .02, .06), (-.44, .22, .05)], .007, STEEL, 5)                                              # the stand
    wick = ('oak', rgb(196, 150, 96))                          # the basket: wicker in bands
    for i in range(6):
        y, g = .57+i*.045, .006*(i % 2)
        for a, b in (((.36, -.20-g), (.82, -.20-g)), ((.82+g, -.20), (.82+g, .20)), ((.82, .20+g), (.36, .20+g)), ((.36-g, .20), (.36-g, -.20))):
            k.tube([(a[0], y+.018, a[1]), (b[0], y+.018, b[1])], .020, wick, 5)
    k.box(.37, .57, -.19, .81, .59, .19, wick, 'd')
    r = Random(3)
    for q, z in ((.485, 0), (.69, 0)):
        for i in range(17):
            k.box(q-.095, .59+i*.015, -.165+r.uniform(-.004, .004), q+.095, .59+(i+1)*.015-.001, .165+r.uniform(-.004, .004), NEWS, 'd')
        k.lying('np_front', q-.092, -.155, q+.092, .155, .8465, turn=1)


# ---------------------------------------------------------------------------------------------------- machines of the paper
@thing
def np_station(k):
    """One end of the pneumatic post, 1931: a brass mouth with a flap, a basket under it. The wall is z = 0."""
    k.box(-.11, -.34, 0, .11, .34, .022, OAKD, 'b', bevel=.006)
    k.tube([(0, .75, .085), (0, .10, .085)], .040, BRASS, 16)
    for y in (.20, .10, .52):
        k.lathe([(.040, 0), (.052, .004), (.052, .022), (.040, .026)], 16, BRASS, (0, y, .085), cap=False)
    k.tube([(0, .10, .085), (0, .03, .092), (0, -.03, .125)], [.040, .041, .044], BRASS, 16, cap=False)
    with k.at(0, -.035, .130, tilt=62):
        k.lathe([(.047, 0), (.047, .006), (0, .010)], 18, BRASS)
    k.box(-.075, .27, .022, .075, .33, .030, BRASS, 'b')
    k.picture('np_tubeplate', -.070, .273, .070, .327, .0322)
    for x in (-.10, .10):
        k.tube([(x, -.18, .02), (x, -.18, .20)], .004, STEEL, 5)
    k.box(-.10, -.30, .022, .10, -.29, .20, ('metal', rgb(120, 122, 116)), '')
    k.boxes([(-.10, -.29+.03*i, .194, .10, -.284+.03*i, .200) for i in range(5)], STEEL)


@thing
def np_carrier(k):
    """What travels in it: a tin with felt ends."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(0, -.085), (.030, -.085), (.036, -.080), (.036, -.064), (.030, -.064)], 14, ('felt', rgb(140, 34, 30)), cap=False)
        k.lathe([(.030, -.064), (.031, .060)], 14, BRASS, cap=False)
        k.lathe([(.030, .060), (.036, .060), (.036, .078), (.030, .084), (0, .084)], 14, ('felt', rgb(140, 34, 30)), cap=False)


@thing
def np_ticker(k):
    """The wire: a teleprinter in a box with a lid of glass, because of the noise. The paper runs over the back into a basket."""
    k.box(-.30, 0, -.27, .30, .62, .27, (G, rgb(96, 108, 100)), 'd', bevel=.010)
    k.boxes([(-.24, .08+i*.032, .27, .24, .094+i*.032, .274) for i in range(8)], CHAR, 'b')
    k.box(-.31, .62, -.28, .31, .66, .28, (G, rgb(80, 90, 84)), 'd', bevel=.008)
    k.box(-.21, .66, -.16, .21, .72, .14, CHAR, 'd', bevel=.010)
    k.boxes([(-.17+i*.030+j*.005, .72, .015+j*.030, -.17+i*.030+.022+j*.005, .732, .015+j*.030+.022) for i in range(11) for j in range(3)], BEIGE, 'd')
    k.tube([(-.20, .775, -.09), (.20, .775, -.09)], .024, ('rubber', rgb(70, 70, 72)), 12)
    for s in (-1, 1):
        k.box(s*.205-.008, .70, -.15, s*.205+.008, .80, -.03, CHAR, 'd')
    for m, a in ((OAKD, 1),):                                # the hood: posts and glass
        for x in (-.29, .29):
            for z in (-.26, .26):
                k.box(x-.012, .66, z-.012, x+.012, .98, z+.012, m, 'ud')
        k.box(-.302, .98, -.272, .302, 1.0, .272, m, '', bevel=.004)
    for x0, z0, turn, w in ((0, .262, 0, .28), (-.292, 0, -90, .25), (.292, 0, 90, .25)):
        with k.at(x0, .66, z0, turn=turn):
            k.rect(-w, 0, w, .32, 0, 'glass', uv=[(0, 0), (.5, 0), (.5, .3), (0, .3)])
    k.box(-.16, 1.001, .15, .16, 1.03, .26, BEIGE, 'd')
    k.quads([[(-.115, .80, -.0965), (-.115, .965, -.1515), (.115, .965, -.1515), (.115, .80, -.0965)]], LEAF)            # the back of what it types; the front is painted in the game
    k.box(-.20, .20, -.42, .20, .23, -.27, ('metal', rgb(110, 112, 108)))
    r = Random(4)
    for i in range(7):                                        # folds of what nobody has read
        k.quads([[(-.12, .23+i*.014, -.40+.004*r.random()), (.12, .23+i*.014, -.40), (.12, .237+i*.014, -.29), (-.12, .237+i*.014, -.29)][::-1]], PAPER, two=True)


@thing
def np_cabinet(k):
    """Four drawers of other people's lives."""
    k.box(-.23, .04, -.31, .23, 1.32, .30, dyed('gloss'), 'd', bevel=.006)
    k.box(-.21, 0, -.29, .21, .04, .27, CHAR, 'u')
    for j in range(4):
        y = .06+j*.314
        k.box(-.215, y, .30, .215, y+.300, .318, dyed('gloss'), 'b', bevel=.005)
        k.box(-.055, y+.20, .318, .055, y+.245, .322, STEEL, 'b')
        k.box(-.045, y+.206, .322, .045, y+.239, .3242, PAPER, 'b')
        k.box(-.06, y+.105, .318, .06, y+.122, .342, STEEL, 'b', bevel=.004)
    k.box(.16, 1.27, .30, .185, 1.295, .325, STEEL, 'b')


@thing
def np_drawer(k):
    """One of the drawers, pulled out: C for Croft is the fat one."""
    k.box(-.205, 0, 0, .205, .02, .52, dyed('gloss'), '')
    for s in (-1, 1):
        k.box(s*.205-.004, 0, 0, s*.205+.004, .15, .52, dyed('gloss'), 'd')
    k.box(-.215, -.02, .52, .215, .28, .538, dyed('gloss'), '', bevel=.005)
    k.box(-.055, .18, .538, .055, .225, .542, STEEL, 'b')
    k.picture('np_tab_c', -.045, .186, .045, .219, .5442)
    k.box(-.06, .085, .538, .06, .102, .562, STEEL, 'b', bevel=.004)
    r = Random(12)
    for i in range(20):
        z = .03+i*.024
        fat = i == 12
        c = ('stucco', rgb(214, 180, 120) if not fat else rgb(196, 150, 92))
        with k.at(0, .02, z, tilt=r.uniform(6, 13)):
            k.box(-.18, 0, -.004 if not fat else -.016, .18, .20+r.uniform(-.004, .008), .004 if not fat else .016, c, 'd')
            x = -.14+(i % 5)*.062
            k.box(x, .20, -.002, x+.055, .222, .002, c, 'd')


for _i in range(3):
    def _files(k, i=_i):
        """A yard of box files, KEEP on every one."""
        r = Random(50+i)
        x, inks = -.46, ((70, 74, 84), (60, 84, 72), (120, 46, 40), (150, 140, 118), (44, 46, 52))
        while x < .46-.07:
            if r.random() < .10:
                x += r.uniform(.03, .09)
                continue
            c = r.choice(inks)
            with k.at(x, 0, 0, roll=r.choice((0, 0, 0, -5))):
                k.box(0, 0, -.26, .074, .345, 0, ('cloth', rgb(*c)), 'db', bevel=.002)
                k.box(.012, .20, 0, .062, .30, .0022, PAPER, 'b')
                with k.at(.037, .07, .0, tilt=90):
                    k.lathe([(.012, 0), (.012, .0036), (.007, .0036)], 10, STEEL, cap=False)
                    k.lathe([(.007, .0024), (0, .0024)], 10, BLACK, cap=False)
            x += .0765
    _files.__name__ = f'np_files{_i}'
    thing(_files)


@thing
def np_volume(k):
    """A year of the Courier, bound; it takes two to lift 1940."""
    k.box(-.225, 0, -.31, .225, .055, .31, ('cloth', rgb(74, 34, 30)), '', bevel=.004)
    k.box(-.215, .004, -.300, .228, .051, .300, NEWS, 'l')
    k.box(-.2274, .010, -.10, -.225, .045, .10, BRASS, 'r')


@thing
def np_clockface(k):
    """A slave clock in a steel ring; its middle at the origin, the wall behind it. C++ has the hands."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.168, 0), (.172, .012), (.166, .045), (.150, .048), (.148, .036)], 32, STEELG, cap=False)
    k.poly([(.150*math.cos(TAU*i/32), .150*math.sin(TAU*i/32), .034) for i in range(32)], ('@np_dial', None), uv=[(.5+.5*math.cos(TAU*i/32), .5-.5*math.sin(TAU*i/32)) for i in range(32)])


@thing
def np_hand_h(k):
    k.box(-.0075, -.022, 0, .0075, .082, .0014, BLACK, 'b')


@thing
def np_hand_m(k):
    k.box(-.0048, -.030, 0, .0048, .126, .0014, BLACK, 'b')


@thing
def np_batten(k):
    """Two tubes on a white tray with louvres, 1.5 m along x; the origin is the ceiling, it hangs on two chains."""
    for x in (-.55, .55):
        k.tube([(x, 0, 0), (x, -.32, 0)], .003, STEEL, 4, cap=False)
    k.box(-.76, -.38, -.06, .76, -.32, .06, (G, rgb(228, 228, 220)), '')
    for z in (-.045, .045):
        k.tube([(-.74, -.400, z), (.74, -.400, z)], .0130, ('stucco', rgb(232, 244, 236), LIT), 8, ao=.72)
        for x in (-.75, .75):
            k.box(x-.010, -.418, z-.014, x+.010, -.38, z+.014, (G, rgb(228, 228, 220)), 'u')


@thing
def np_batten_dead(k):
    """The same; one of its tubes has been going to be changed since the autumn."""
    for x in (-.55, .55):
        k.tube([(x, 0, 0), (x, -.32, 0)], .003, STEEL, 4, cap=False)
    k.box(-.76, -.38, -.06, .76, -.32, .06, (G, rgb(214, 212, 200)), '')
    for z, m in ((-.045, ('stucco', rgb(200, 200, 196))), (.045, ('stucco', rgb(232, 244, 236), LIT))):
        k.tube([(-.74, -.400, z), (.74, -.400, z)], .0130, m, 8, ao=.62)
        for x in (-.75, .75):
            k.box(x-.010, -.418, z-.014, x+.010, -.38, z+.014, (G, rgb(214, 212, 200)), 'u')


@thing
def np_deco(k):
    """A lamp of the front office: three rings of milk glass, nineteen thirty-one and never dusted; the origin is the ceiling."""
    k.lathe([(.075, 0), (.070, -.020), (.016, -.030)][::-1], 18, STEEL, cap=False)
    k.tube([(0, -.02, 0), (0, -.34, 0)], .010, STEEL, 8)
    for y, r in ((-.34, .15), (-.43, .23), (-.52, .15)):
        k.lathe([(0, y-.074), (r-.02, y-.070), (r, y-.064), (r, y-.012), (r-.02, y-.006), (.02, y)], 28, ('stucco', rgb(255, 238, 206), LIT), ao=.16, cap=False)
        k.lathe([(r+.004, y-.012), (r+.010, y-.006), (r+.004, y)], 28, STEEL, cap=False)
    k.lathe([(0, -.625), (.035, -.605), (.13, -.590)], 24, ('stucco', rgb(255, 238, 206), LIT), ao=.16, cap=False)


# ---------------------------------------------------------------------------------------------------- the darkroom, and its owner
def _bath(name, liquid):
    def make(k):
        """A dish of enamel with an inch of something in it."""
        m = dyed('gloss', SHINY)
        k.sheet([[(-.21, .062, z) for z in (-.17, .17)], [(-.19, .004, z*.90) for z in (-.17, .17)], [(.19, .004, z*.90) for z in (-.17, .17)], [(.21, .062, z) for z in (-.17, .17)]], m, two=True, smooth=False)
        for s in (-1, 1):
            k.quads([[(-.21, .062, s*.17), (.21, .062, s*.17), (.19, .004, s*.153), (-.19, .004, s*.153)][::s]], m, two=True)
        k.line([(-.212, .063, -.172), (.212, .063, -.172), (.212, .063, .172), (-.212, .063, .172)], .008, m, closed=True)
        with k.at(0, .038, 0, tilt=-90):
            k.rect(-.198, -.160, .198, .160, 0, liquid)
    make.__name__ = name
    thing(make)


_bath('np_dish', (G, rgb(196, 196, 186), SHINY))


@thing
def np_tongs(k):
    k.bars([(-.006, .068, -.11), (.006, .068, -.11)], [(-.010, .060, .05), (.010, .060, .05)], .008, ('oak', rgb(206, 168, 116)))
    k.box(-.014, .052, .045, -.004, .064, .070, RED, '')
    k.box(.004, .052, .045, .014, .064, .070, RED, '')


@thing
def np_enlarger(k):
    """It makes small things large, which is what a newspaper is for."""
    k.box(-.24, 0, -.24, .24, .025, .24, OAK, '', bevel=.004)
    k.tube([(0, .025, -.20), (0, .86, -.10)], .018, STEEL, 10)
    k.box(-.05, .52, -.16, .05, .62, -.08, CHAR, '', bevel=.008)
    k.lathe([(.030, .40), (.034, .43), (.050, .455), (.052, .47), (.085, .50), (.088, .52)], 18, CHAR, (0, 0, .02), cap=False)       # lens, bellows
    k.box(-.085, .52, -.075, .085, .55, .115, GREY, '', bevel=.006)
    k.lathe([(.082, .55), (.088, .60), (.088, .74), (.060, .80), (.020, .82), (0, .822)], 20, GREY, (0, 0, .02), cap=False)
    k.tube([(.05, .80, -.02), (.12, .86, -.10), (.10, .60, -.20), (.14, .10, -.22)], .005, BLACK, 6)
    k.box(-.14, .025, -.10, .14, .036, .12, CHAR, 'd')
    k.box(-.12, .036, -.08, .12, .0386, .10, PAPER, 'd')


@thing
def np_jug_dark(k):
    """A brown bottle with a skull on it, drawn by the photographer and wearing a hat."""
    k.lathe([(.050, 0), (.056, .008), (.056, .17), (.030, .215), (.018, .225), (.018, .245), (.022, .247), (.022, .270), (0, .272)], 16, (G, rgb(66, 34, 16), SHINY), cap=False)
    k.sheet([[(math.sin(t)*.0586, y, math.cos(t)*.0586) for y in (.04, .13)] for t in np.linspace(-1, 1, 7)], ('@np_poison', None), uv=np.array([[(i/6, 1.), (i/6, 0.)] for i in range(7)]))


for _i in range(4):
    def _print(k, i=_i):
        """Wet, on a peg; the origin is the line."""
        k.box(-.008, -.030, -.006, .008, .030, .006, ('oak', rgb(216, 180, 128)))
        k.sheet([[(x*.115, -.015-y*.165, .012*math.sin(y*2.2+i)*(1-abs(x)*.3)) for x in (-1, -.3, .3, 1)] for y in (0, .33, .66, 1)], PAPER, two=True)
        k.sheet([[(x*.106, -.024-y*.147, .0035+.012*math.sin(y*2.2+i)*(1-abs(x)*.3)) for x in (-1, -.3, .3, 1)] for y in (0, .33, .66, 1)], (f'@np_photo{i}', None),
                uv=np.array([[(u, v) for u in (0, .35, .65, 1)] for v in (0, .33, .66, 1)]))
    _print.__name__ = f'np_print{_i}'
    thing(_print)


@thing
def np_safe(k):
    """The red lamp: a box on the wall with a pane; the wall is z = 0."""
    k.box(-.085, -.11, 0, .085, .11, .10, CHAR, 'b', bevel=.008)
    k.box(-.066, -.09, .10, .066, .09, .104, ('stucco', rgb(255, 46, 26), LIT), 'b', ao=.34)
    k.tube([(0, .11, .05), (0, .30, .03)], .005, BLACK, 5)


@thing
def np_camera(k):
    """His camera: brass where the black has gone, one long lens, one strap that has been knotted twice."""
    k.box(-.070, 0, -.022, .070, .085, .026, (G, rgb(26, 26, 28)), '', bevel=.006)
    k.box(-.070, .066, -.020, .070, .086, .024, STEEL, 'd', bevel=.004)
    k.plate([(-.026, .085), (.026, .085), (.016, .110), (-.016, .110)], [], -.018, .024, STEEL, back=True, edge=True)
    for x, r in ((-.050, .012), (.045, .014)):
        k.lathe([(r, .085), (r, .096), (0, .097)], 12, STEEL, (x, 0, 0), cap=False)
    with k.at(0, .042, .026, tilt=90):
        k.lathe([(.032, 0), (.033, .030), (.030, .034), (.031, .11), (.036, .118), (.036, .155), (.030, .155), (.028, .140)], 20, CHAR, cap=False)
        k.lathe([(.028, .141), (0, .146)], 18, (G, rgb(40, 30, 70), SHINY), cap=False)
    k.tube([(-.072, .07, 0), (-.13, .01, .05), (-.10, .004, .16), (.05, .004, .20), (.14, .004, .10), (.072, .07, 0)], .004, ('cloth', rgb(60, 40, 28)), 5, cap=False)


# ==================================================================================================== Radio Kingsmere
@thing
def ra_fader(k):
    """The cap of a fader: the origin in its slot, it runs along z."""
    k.box(-.0015, -.010, -.004, .0015, .008, .004, STEEL)
    k.box(-.0075, .006, -.014, .0075, .018, .014, dyed('gloss', SHINY), 'd', bevel=.003)
    k.box(-.0076, .0182, -.0012, .0076, .0204, .0012, (G, rgb(250, 250, 246)), 'd')


@thing
def ra_needle(k):
    """Of a meter: its pivot at the origin, pointing up, before the dial."""
    k.box(-.0009, 0, 0, .0009, .046, .0008, BLACK, 'b')


@thing
def ra_platter(k):
    """Record and mat, turning; the origin is the spindle at the plinth's top."""
    k.lathe([(.152, 0), (.155, .004), (.155, .016), (.150, .020), (0, .020)], 40, STEEL, cap=False)
    k.lathe([(.1505, .0205), (.1505, .0235), (.1480, .0245), (.050, .0245)], 40, (G, rgb(16, 16, 18), SHINY), cap=False)
    k.poly([(.050*math.cos(TAU*i/24), .0247, -.050*math.sin(TAU*i/24)) for i in range(24)], ('@ra_label', None), uv=[(.5+.5*math.cos(TAU*i/24), .5-.5*math.sin(TAU*i/24)) for i in range(24)])
    k.lathe([(.0035, .024), (.0035, .036), (0, .038)], 8, STEEL, cap=False)
    for a in range(3):                                        # light on the grooves, so that one sees it turn
        with k.at(0, .02462, 0, turn=a*120):
            k.quads([[(.052, 0, -.004), (.052, 0, .004), (.146, 0, .012), (.146, 0, -.012)]], (G, rgb(58, 58, 64), SHINY))


@thing
def ra_arm(k):
    """A pick-up arm on its pillar; at turn 0 it lies on its rest, along +z."""
    k.lathe([(.024, 0), (.024, .012), (.014, .016), (.014, .042), (.017, .044), (.017, .058), (0, .060)], 16, STEEL, cap=False)
    k.tube([(0, .050, -.055), (0, .050, .10), (.006, .046, .19), (-.004, .040, .222)], .0045, STEEL, 8)
    with k.at(0, .050, -.075, tilt=90):
        k.lathe([(0, 0), (.015, 0), (.0155, .006), (.015, .036), (0, .037)], 14, CHAR, cap=False)
    k.box(-.012, .028, .214, .006, .042, .250, CHAR, '', bevel=.003)


@thing
def ra_deck(k):
    """A broadcast turntable: a plinth like a gravestone, so that nobody can make it jump. Platter and arm are C++'s."""
    k.box(-.235, 0, -.19, .235, .075, .19, (G, rgb(70, 74, 78)), 'd', bevel=.008)
    k.box(-.225, .075, -.18, .225, .079, .18, (G, rgb(148, 150, 146)), 'd')
    k.lathe([(.162, .079), (.162, .081), (.156, .081)], 36, CHAR, (-.055, 0, 0), cap=False)
    k.box(.165, .079, .10, .215, .089, .15, RED, 'd', bevel=.003)
    k.box(.165, .079, .04, .215, .086, .08, CHAR, 'd', bevel=.003)
    for x in (-.20, .20):
        for z in (-.15, .15):
            k.lathe([(.022, -.012), (.022, .0)], 10, CHAR, (x, 0, z))


@thing
def ra_mic(k):
    """A microphone on a sprung arm: the foot at the origin, the head hangs .55 m over it and .42 m out to +z, looking back along -z... at whoever sits there."""
    k.lathe([(.035, 0), (.036, .012), (.016, .016), (.014, .07), (0, .071)], 16, CHAR, cap=False)
    a, b, c = (0, .07, 0), (0, .50, -.13), (0, .62, .32)
    for x in (-.010, .010):
        k.tube([(x, a[1], a[2]), (x, b[1], b[2])], .0055, CHAR, 6)
        k.tube([(x, b[1], b[2]), (x, c[1], c[2])], .0055, CHAR, 6)
    for p, q in (((0, .16, -.012), (0, .34, -.066)), ((0, .53, -.03), (0, .575, .15))):
        k.tube([p, q], .0085, STEEL, 7)
    k.tube([(-.018, b[1], b[2]), (.018, b[1], b[2])], .013, CHAR, 8)
    k.tube([c, (0, .60, .37), (0, .545, .385)], .007, CHAR, 7)
    k.lathe([(0, -.012), (.030, -.012), (.033, -.004), (.033, .006), (.030, .012), (0, .012)], 16, STEEL, (0, .505, .385), cap=False)
    with k.at(0, .46, .385, tilt=-14):
        k.lathe([(.024, .025), (.027, .035), (.027, .085), (.018, .092), (0, .093)], 16, (G, rgb(96, 98, 100), SHINY), cap=False)
        k.lathe([(0, -.105), (.030, -.098), (.046, -.070), (.050, -.030), (.044, .008), (.026, .032)], 18, dyed('felt'), cap=False)
    k.tube([(0, .60, .36), (.012, .54, .20), (.012, .47, -.10), (.014, .20, -.03), (.02, .02, -.02), (.05, .004, -.08)], .0032, BLACK, 5, cap=False)


@thing
def ra_cans(k):
    """Headphones, thrown down."""
    for s in (-1, 1):
        with k.at(s*.075, .030, 0, turn=s*14, roll=s*62):
            k.lathe([(0, -.018), (.030, -.016), (.044, -.012), (.046, .004), (.030, .012), (0, .013)], 18, CHAR, cap=False)
            k.lathe([(.044, -.013), (.044, -.028), (.022, -.030)][::-1], 18, ('cloth', rgb(34, 32, 32)), cap=False)
    k.tube([(-.082, .045, 0), (-.085, .050, -.09), (-.045, .046, -.155), (.045, .046, -.155), (.085, .050, -.09), (.082, .045, 0)], .0065, CHAR, 7)
    k.tube([(.09, .02, .03), (.13, .004, .08), (.08, .004, .15), (.16, .004, .19), (.21, .004, .10)], .0028, BLACK, 5, cap=False)


@thing
def ra_carts(k):
    """Three slots for cartridges: the jingle, the adverts, and the sound of a door, for emergencies."""
    k.box(-.11, 0, -.15, .11, .30, .13, GREY, 'd', bevel=.006)
    for j in range(3):
        y = .02+j*.092
        k.box(-.095, y, .13, .060, y+.052, .134, CHAR, 'b')
        if j != 1:
            k.box(-.088, y+.004, .10, .053, y+.034, .152, (G, (rgb(210, 206, 190), 0, rgb(120, 40, 40))[j]), 'b', bevel=.002)
            k.picture('ra_cart', -.082, y+.006, .046, y+.032, .1542)
        k.box(.070, y+.028, .13, .098, y+.048, .137, (G, rgb(70, 210, 90), ALWAYS if j == 0 else 0), 'b', ao=.05 if j == 0 else 1.)
        k.box(.070, y+.004, .13, .098, y+.022, .137, (G, rgb(160, 40, 34)), 'b')


@thing
def ra_carousel(k):
    """A tower of cartridges that turns: sixty jingles, of which three are used."""
    k.lathe([(.12, 0), (.125, .010), (.03, .018)], 20, CHAR, cap=False)
    k.box(-.075, .018, -.075, .075, .62, .075, GREYD, 'd')
    r = Random(15)
    for turn in range(4):
        with k.at(0, 0, 0, turn=turn*90):
            for j in range(16):
                if r.random() < .84:
                    y = .030+j*.036
                    c = r.choice((rgb(214, 208, 190), rgb(214, 208, 190), rgb(110, 40, 38), rgb(60, 76, 110), rgb(60, 92, 66)))
                    k.box(-.070, y, .05, .040, y+.024, .118+r.uniform(-.006, .010), (G, c), 'b', bevel=.002)
                    k.box(-.062, y+.004, .118, .032, y+.020, .1285, PAPER, 'b')


@thing
def ra_reel(k):
    """A tape machine the size of a cooker, leaning back; the spools are C++'s. The one before it stands at +z."""
    k.box(-.29, 0, -.30, .29, .62, .28, (G, rgb(78, 84, 88)), 'd', bevel=.010)
    k.boxes([(-.24, .06+i*.03, .28, .24, .072+i*.03, .284) for i in range(7)], CHAR, 'b')
    with k.at(0, .62, .28, tilt=-62):
        k.box(-.30, 0, -.03, .30, .58, .02, (G, rgb(168, 170, 164)), '', bevel=.008)
        for s in (-1, 1):                                    # the hubs
            with k.at(s*.145, .40, .02, tilt=90):
                k.lathe([(.030, 0), (.030, .006), (.012, .008), (.010, .030), (0, .031)], 16, STEEL, cap=False)
        k.box(-.09, .13, .02, .09, .20, .055, CHAR, 'b', bevel=.006)
        for x in (-.20, .20, -.13, .13):
            with k.at(x, .17 if abs(x) > .15 else .20, .02, tilt=90):
                k.lathe([(.013, 0), (.013, .030), (0, .031)], 12, STEEL, cap=False)
        for i, c in enumerate((rgb(230, 226, 210), rgb(230, 226, 210), rgb(60, 180, 80), rgb(200, 40, 34))):
            k.box(-.12+i*.062, .045, .02, -.07+i*.062, .078, .032, (G, c), 'b', bevel=.004)
        for s in (-1, 1):
            k.box(s*.235-.045, .04, .02, s*.235+.045, .095, .026, CHAR, 'b')
            k.picture('ra_vu', s*.235-.040, .044, s*.235+.040, .091, .0282, flags=ALWAYS)
        k.quads([[(-.145-.055, .36, .040), (-.20, .172, .040), (-.196, .172, .046), (-.145-.051, .36, .046)]], ('metal', rgb(70, 40, 24)), two=True)
        k.quads([[(.145+.051, .36, .040), (.196, .172, .040), (.20, .172, .046), (.145+.055, .36, .046)]], ('metal', rgb(70, 40, 24)), two=True)
        k.box(-.20, .166, .038, .20, .172, .046, ('metal', rgb(70, 40, 24)), '')


@thing
def ra_spool(k):
    """Ten and a half inches of tape: the origin its middle, it faces +z."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.030, .003), (.108, .003)][::-1], 28, ('metal', rgb(66, 40, 26)), cap=False)
        k.lathe([(.108, .001), (.108, .009)], 28, ('metal', rgb(66, 40, 26)), cap=False)
        k.lathe([(.108, .009), (.030, .009)], 28, ('metal', rgb(66, 40, 26)), cap=False)
    for i in range(3):
        a = TAU*i/3
        c, s = math.cos(a), math.sin(a)
        for z in (.0105,):
            pts = [(.030*c-.012*s, .030*s+.012*c, z), (.030*c+.012*s, .030*s-.012*c, z), (.128*math.cos(a-.42), .128*math.sin(a-.42), z), (.133*c, .133*s, z), (.128*math.cos(a+.42), .128*math.sin(a+.42), z)]
            k.poly(pts, STEEL)
    with k.at(0, 0, .0100, tilt=90):
        k.lathe([(.040, 0), (.040, .002), (.018, .002)], 18, STEEL, cap=False)


@thing
def ra_rack(k):
    """Six foot of boxes with lamps on them. One lamp must never go out; it has a sticker."""
    k.box(-.27, 0, -.27, .27, 1.86, .25, (G, rgb(52, 56, 60)), 'd', bevel=.006)
    r, y = Random(8), .10
    while y < 1.74:
        h = r.choice((.044, .088, .088, .132, .176))
        if y+h > 1.80:
            break
        c = r.choice((rgb(150, 152, 146), rgb(96, 100, 102), rgb(38, 40, 42), rgb(170, 160, 130)))
        k.box(-.240, y+.002, .25, .240, y+h-.002, .256, (G, c), 'b')
        for x in (-.228, .228):
            k.box(x-.004, y+h/2-.004, .256, x+.004, y+h/2+.004, .258, STEEL, 'b')
        kind = r.randrange(4)
        if kind == 0:
            for i in range(int(r.uniform(4, 9))):
                with k.at(-.19+i*.046, y+h/2, .256, tilt=90):
                    k.lathe([(.013, 0), (.012, .016), (0, .017)], 10, CHAR, cap=False)
        elif kind == 1:
            k.boxes([(-.20+i*.026, y+h*.35, .256, -.186+i*.026, y+h*.62, .259) for i in range(12)], (G, rgb(220, 214, 190)), 'b')
        elif kind == 2:
            for i in range(10):
                k.box(-.19+i*.034, y+h*.4, .256, -.180+i*.034, y+h*.4+.010, .2585, (G, (rgb(90, 230, 110), rgb(90, 230, 110), rgb(250, 180, 60), rgb(240, 60, 50))[min(3, i//3)], ALWAYS), 'b', ao=.16)
        else:
            k.picture('ra_vu', -.19, y+.006, -.19+min(.16, (h-.012)*1.7), y+h-.006, .2584, flags=ALWAYS)
            k.box(.12, y+h*.35, .256, .20, y+h*.65, .259, CHAR, 'b')
        y += h+.002
    k.box(.17, 1.20, .2585, .23, 1.235, .2592, (G, rgb(250, 226, 80)), 'b')


@thing
def ra_jacks(k):
    """A field of holes with cords: which of them goes to the mast is known to one man, and he is in Majorca."""
    k.box(-.24, 0, -.10, .24, .22, .02, CHAR, '', bevel=.004)
    for j in range(4):
        k.box(-.23, .024+j*.050, .02, .23, .032+j*.050, .0222, PAPER, 'b')
        for i in range(20):
            k.box(-.222+i*.0228, .040+j*.050, .02, -.214+i*.0228, .048+j*.050, .0224, STEEL, 'b')
    r = Random(3)
    for c in (rgb(200, 40, 34), rgb(240, 200, 60), rgb(60, 110, 190), rgb(70, 160, 80), rgb(200, 40, 34)):
        a, b = -.218+r.randrange(20)*.0228, -.218+r.randrange(20)*.0228
        y0, y1 = .044+r.randrange(4)*.050, .044+r.randrange(4)*.050
        k.tube([(a, y0, .02), (a, y0, .055), ((a+b)/2, min(y0, y1)-.10-.05*r.random(), .085), (b, y1, .055), (b, y1, .02)], .0035, (G, c), 5)


for _i in range(11):
    def _sleeve(k, i=_i):
        """One of the eleven: standing on its lower edge, its face to +z."""
        k.box(-.157, 0, -.0022, .157, .314, .0022, ('stucco', rgb(222, 216, 200)), 'f')
        k.picture(f'ra_sleeve{i}', -.157, 0, .157, .314, .0022)
        if i in (3, 7):                                      # one has lost its corner
            k.box(-.1582, .28, -.0044, -.130, .3152, .0044, ('stucco', rgb(206, 190, 160)), '')
    _sleeve.__name__ = f'ra_sleeve{_i}'
    thing(_sleeve)


@thing
def ra_crate(k):
    """What the eleven stand in: a wire rack that was made for toast."""
    for z in (-.17, .17):
        k.tube([(-.17, .012, z), (.17, .012, z)], .005, STEEL, 6)
    for x in (-.17, .17):
        k.tube([(x, .012, -.17), (x, .012, .17)], .005, STEEL, 6)
        k.tube([(x, .012, -.17), (x, .17, -.17), (x, .17, .17), (x, .012, .17)], .005, STEEL, 6)
    for i in range(6):
        k.tube([(-.17, .012, -.14+i*.056), (.17, .012, -.14+i*.056)], .003, STEEL, 5, cap=False)


@thing
def ra_kettle(k):
    """A jug kettle, white once. On its lid: OFF BEFORE 'ON'."""
    k.lathe([(.075, 0), (.080, .006), (.080, .022), (.074, .026)], 20, CHAR, cap=False)
    k.lathe([(.074, .026), (.078, .06), (.070, .17), (.062, .225), (.055, .235), (.020, .243), (.018, .256), (0, .257)], 20, (G, rgb(226, 220, 200), SHINY), cap=False)
    k.tube([(.062, .215, 0), (.105, .215, 0), (.122, .17, 0), (.112, .08, 0), (.074, .05, 0)], .011, (G, rgb(226, 220, 200), SHINY), 8)
    k.plate([(-.085, .225), (-.050, .165), (-.050, .230)], [], -.016, .016, (G, rgb(226, 220, 200), SHINY), back=True, edge=True)
    k.box(-.012, .07, .068, .012, .16, .078, (G, rgb(150, 180, 190), SHINY), 'b')
    k.box(.092, .222, -.008, .112, .230, .008, (G, rgb(240, 70, 50), ALWAYS), 'd', ao=.12)
    k.tube([(.07, .012, 0), (.14, .006, -.05), (.18, .02, -.16)], .004, BLACK, 5)


@thing
def ra_speaker(k):
    """A studio loudspeaker in teak; the grille has been off since somebody had to see for himself."""
    k.box(-.16, 0, -.15, .16, .52, .14, ('teak', rgb(150, 104, 70)), '', bevel=.004)
    k.box(-.145, .015, .14, .145, .505, .143, CHAR, 'b')
    for y, r in ((.17, .105), (.375, .045), (.455, .020)):
        with k.at(0, y, .143, tilt=90):
            k.lathe([(r+.012, 0), (r+.012, .006), (r, .009), (r*.92, .004), (r*.40, -.030 if r > .03 else .0), (r*.38, -.020 if r > .03 else .004), (0, -.012 if r > .03 else .008)], 24, (G, rgb(34, 34, 36), SHINY), cap=False)
    k.picture('ra_make', .06, .035, .13, .055, .1452)


@thing
def ra_chair(k):
    """The presenter's: high in the back, foam showing where three breakfast shows have sat."""
    for i in range(5):
        a = TAU*i/5
        c, s = math.cos(a), math.sin(a)
        k.tube([(.03*c, .10, .03*s), (.28*c, .055, .28*s)], [.022, .014], CHAR, 6)
        k.lathe([(.022, .0), (.026, .02), (.020, .045)], 8, CHAR, (.285*c, 0, .285*s))
    k.lathe([(.030, .08), (.030, .24), (.018, .25), (.018, .42)], 10, STEEL, cap=False)
    k.box(-.24, .42, -.22, .24, .485, .24, dyed('cloth'), '', bevel=.028)
    for i in range(5):                                        # the back: five rolls, the middle one sat flat
        with k.at(0, .50+i*.128, -.225-.012*i+.010*(i == 1), tilt=-6):
            half = .235-.010*max(0, i-2)
            k.box(-half, 0, -.045, half, .134, .045, dyed('cloth'), '', bevel=.034)
    for s in (-1, 1):
        k.tube([(s*.23, .46, -.10), (s*.275, .52, -.10), (s*.275, .665, -.10)], .011, CHAR, 6)
        k.box(s*.275-.030, .665, -.16, s*.275+.030, .69, .12, CHAR, '', bevel=.010)
    k.box(.10, .483, .10, .17, .4875, .17, ('stucco', rgb(226, 196, 120)), 'd')


@thing
def np_swindon(k):
    """The machine that is going to pick the records from June. By day it wears a tea towel; it was found to be rude to guests."""
    k.box(-.20, 0, -.20, .20, .105, .19, BEIGE, 'd', bevel=.006)
    k.box(.03, .072, .19, .16, .088, .1935, CHAR, 'b')
    crt(k, 'ra_swindon', .105)
    keyboard(k, .01, .33, -5)
    rows = ((.12, -.265), (.30, -.25), (.355, -.18), (.387, -.06), (.388, .08), (.372, .155), (.315, .178), (.268, .184))
    with k.at(0, .105, 0):
        k.sheet([[(x, y+.004*math.sin(x*31+z*17), z) for x in (-.198, -.08, .06, .198)] for y, z in rows], ('cloth', rgb(222, 218, 200)), two=True)
        for s in (-1, 1):                                    # and down both sides, or one sees under it
            k.sheet([[(s*(.198+.010*v), y+.004*math.sin(s*.198*31+z*17)-.115*v*(1-.25*math.sin(z*23)), z) for v in (0, .35, 1)] for y, z in rows[1:-1]], ('cloth', rgb(222, 218, 200)), two=True)
        for x in (-.15, -.10, .10, .15):
            k.sheet([[(u, y+.0024+.004*math.sin(u*31+z*17), z+.0024) for u in (x-.004, x+.004)] for y, z in rows], ('cloth', rgb(60, 90, 150)), two=True)


@thing
def ra_eye_on(k):
    """The red eye, when a microphone is open."""
    k.lathe([(.028, 0), (.028, .021), (.016, .036), (0, .039)], 14, ('stucco', rgb(255, 40, 24), ALWAYS), ao=.6, cap=False)


@thing
def np_proofs(k):
    """Galleys on a rail, a yard long each: tomorrow, still wet, hanging like washing. The wall is z = 0, the rail y = 0."""
    k.box(-.78, -.02, .0, .78, .03, .03, OAKD, 'b', bevel=.004)
    r = Random(21)
    for i in range(9):
        x = -.68+i*.17
        k.box(x-.022, -.035, .030, x+.022, .012, .044, STEEL)
        l, z, lean = r.uniform(.62, .98), .040+.012*(i % 3), r.uniform(-1.6, 1.6)
        with k.at(x, -.02, z, roll=lean):
            k.sheet([[(u, -l*v, .012*math.sin(v*3+i)) for u in (-.058, .058)] for v in np.linspace(0, 1, 6)], LEAF, two=True)
            k.sheet([[(u, -.01-(l-.02)*v, .0034+.012*math.sin(v*3+i)) for u in (-.054, .054)] for v in np.linspace(0, 1, 6)], ('@np_galley', None), uv=np.array([[(u, v*l/1.0) for u in (0, 1)] for v in np.linspace(0, 1, 6)]))


@thing
def np_sign(k):
    """A plate on two chains; the origin is the ceiling. Its words are another model."""
    for x in (-.24, .24):
        k.tube([(x, 0, 0), (x, -.62, 0)], .003, STEEL, 4, cap=False)
    k.box(-.30, -.80, -.010, .30, -.62, .010, BLACK, '', bevel=.003)


for _n in ('news', 'subs', 'sport'):
    def _sign(k, n=_n):
        for turn in (0, 180):
            with k.at(0, 0, 0, turn=turn):
                k.picture(f'np_{n}', -.225, -.80, .225, -.62, .0124)
    _sign.__name__ = f'np_sign_{_n}'
    thing(_sign)


@thing
def np_cooler(k):
    """Water, since 1995. Nobody has seen it being filled."""
    k.box(-.16, 0, -.16, .16, .96, .16, (G, rgb(226, 226, 220)), 'd', bevel=.012)
    k.box(-.11, .60, .10, .11, .82, .1626, GREYD, 'b')
    for x, c in ((-.045, rgb(60, 100, 190)), (.045, rgb(200, 50, 40))):
        k.box(x-.014, .74, .155, x+.014, .80, .195, (G, c), 'b', bevel=.004)
    k.lathe([(.07, .96), (.075, 1.0), (.128, 1.05), (.132, 1.30), (.12, 1.35), (0, 1.36)], 20, 'glass', cap=False)
    k.lathe([(.122, 1.05), (.124, 1.20)], 20, (G, rgb(150, 186, 206), SHINY), cap=False)
    k.lathe([(.124, 1.20), (0, 1.20)], 20, (G, rgb(170, 204, 220), SHINY), cap=False)


@thing
def np_trolley(k):
    """Four small wheels, a loop to push it by, and more of tomorrow than one man should pull. It goes along x."""
    k.box(-.52, .15, -.30, .52, .19, .30, OAKD, '', bevel=.006)
    for x in (-.40, .40):
        for z in (-.24, .24):
            with k.at(x, .065, z, tilt=90):
                k.lathe([(0, -.018), (.062, -.018), (.065, -.012), (.065, .012), (.062, .018), (0, .018)], 14, CHAR, cap=False)
            k.box(x-.02, .06, z-.028, x+.02, .15, z+.028, STEELG, 'u')
    k.tube([(-.50, .19, -.26), (-.54, .86, -.26), (-.56, .96, -.20), (-.56, .96, .20), (-.54, .86, .26), (-.50, .19, .26)], .014, STEELG, 8)
    r = Random(17)
    for ix, n in ((-.26, 3), (.18, 2)):
        for j in range(n):
            with k.at(ix+r.uniform(-.015, .015), .19+j*.216, r.uniform(-.02, .02), turn=90+r.uniform(-5, 5)):
                for i in range(13):
                    k.box(-.19+r.uniform(-.005, .005), i*.0165, -.15+r.uniform(-.005, .005), .19+r.uniform(-.005, .005), (i+1)*.0165-.0012, .15+r.uniform(-.005, .005), NEWS, 'd')
                for a in ((-.20, 0), (0, -.16)):
                    k.tube([(a[0], .0, a[1]), (a[0], .217, a[1]), (-a[0], .217, -a[1]), (-a[0], .0, -a[1])], .0025, ('fabric', rgb(214, 196, 150)), 5, cap=False)
                if j == n-1:
                    k.lying('np_front', -.185, -.145, .185, .145, .2156)


@thing
def np_clips(k):
    """Bicycle clips. They have been here longer than the bicycle."""
    for x, t in ((0, 0), (.055, 40)):
        with k.at(x, 0, .01*(x > 0), turn=t):
            k.tube([(.034*math.cos(a), .008, .034*math.sin(a)) for a in np.linspace(.5, TAU-.5, 14)], .003, STEEL, 5)


@thing
def np_plant(k):
    """It was a gift from a reader."""
    k.lathe([(.09, 0), (.12, .17), (.125, .18), (.11, .18), (.10, .15)], 14, ('tiles', rgb(180, 120, 90)), cap=False)
    k.lathe([(.105, .155), (0, .16)], 14, 'soil', cap=False)
    r = Random(5)
    for i in range(7):
        a, l = i*.92, r.uniform(.30, .62)
        c, s = math.cos(a), math.sin(a)
        droop = r.uniform(.5, 1.5)
        p = [(c*.30*t, .16+l*t-droop*.42*t*t, s*.30*t) for t in np.linspace(0, 1, 6)]
        k.tube(p, [.006, .005, .005, .004, .003, .002], ('gloss', rgb(110, 104, 60)), 5, cap=False)
        for t in (2, 3, 4, 5):
            q = np.array(p[t])
            with k.at(*q, turn=math.degrees(-a)+r.uniform(-60, 60), tilt=r.uniform(20, 80)):
                k.quads([[(0, 0, -.012), (.05, .0, -.026), (.11, -.012, 0), (.05, 0, .026)]], ('gloss', rgb(150, 124, 62) if r.random() < .6 else rgb(104, 122, 62)), two=True)


@thing
def ra_trophy(k):
    """Best Local Station (South), 1979. Second."""
    k.box(-.045, 0, -.045, .045, .035, .045, (G, rgb(30, 26, 24), SHINY), '', bevel=.004)
    k.lathe([(.018, .035), (.008, .05), (.007, .08), (.020, .095), (.045, .13), (.050, .175), (.048, .176)], 18, BRASS, cap=False)
    k.lathe([(.048, .176), (.030, .12), (0, .11)], 18, BRASS, cap=False)
    for s in (-1, 1):
        k.tube([(s*.046, .165, 0), (s*.078, .160, 0), (s*.074, .125, 0), (s*.040, .125, 0)], .004, BRASS, 6)


@thing
def ra_globe(k):
    """A ball of milk glass on a rod with a bronze gallery; it weighed and measured the people below for sixty years. The origin is the ceiling."""
    k.lathe([(.07, 0), (.065, -.02), (.014, -.035)][::-1], 16, BRASS, cap=False)
    k.tube([(0, -.03, 0), (0, -.86, 0)], .008, BRASS, 7)
    k.lathe([(.075, -.90), (.080, -.88), (.050, -.86), (.012, -.85)], 18, BRASS, cap=False)
    k.lathe([(.18*math.sin(PI*i/12), -1.05-.18*math.cos(PI*i/12)) for i in range(12)], 24, ('stucco', rgb(255, 240, 212), LIT), ao=.20, cap=False, sharp=170)
