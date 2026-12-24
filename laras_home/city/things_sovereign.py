"""Small things of the Sovereign cinema (places_sovereign.py): seats that remember, a box office like a small liner, ices. See room_things.py."""
import math

import numpy as np

import paint_sovereign  # noqa: F401
from kit import rgb
from room_kit import LIT, SHINY
from room_things import BLACK, BRASS, STEEL, TAU, thing

PLUSH, PLUSHD = ('cloth', rgb(146, 30, 40)), ('cloth', rgb(104, 20, 30))
IRON = ('gloss', rgb(34, 30, 32), SHINY)
WOOD = ('oak', rgb(116, 70, 44), SHINY)
CREAMY = ('gloss', rgb(244, 232, 200), SHINY)
GLOW, AMBER = ('stucco', rgb(255, 238, 206), LIT), ('stucco', rgb(255, 176, 92), LIT)


@thing
def sv_seat3(k):
    """Three seats side by side, tipped up: they face +z. One is always warm; nobody knows why."""
    for i in range(3):
        x = (i-1)*.58
        with k.at(x, .44, -.16, tilt=-14):                   # the back: a rounded top, like everything here
            top = [(-.255, .36), (-.235, .43), (-.17, .47), (.17, .47), (.235, .43), (.255, .36)]
            k.plate([(-.255, -.06), (.255, -.06), *top[::-1]], [], -.05, .030, PLUSH, back=True, edge=True)
            k.box(-.20, .04, .030, .20, .36, .050, PLUSHD, 'b', bevel=.012)
            k.box(-.235, -.14, -.064, .235, .42, -.050, WOOD)
        with k.at(x, .42, -.06, tilt=-66):                   # the seat, up
            k.box(-.235, -.02, 0, .235, .07, .40, PLUSHD)
    for i in range(4):
        x = (i-1.5)*.58
        k.box(x-.022, 0, -.16, x+.022, .60, .10, IRON, 'd')
        k.box(x-.034, .60, -.19, x+.034, .64, .20, WOOD)


@thing
def sv_seat1(k):
    """One of them let down: hers."""
    with k.at(0, .44, -.16, tilt=-14):
        k.box(-.255, -.06, -.05, .255, .47, .035, PLUSH, 'd', bevel=.03)
    k.box(-.235, .36, -.14, .235, .45, .30, PLUSHD, bevel=.03)


@thing
def sv_sconce(k):
    """Light that runs up the wall out of three plaster shells."""
    for i, (w, y) in enumerate(((.34, 0), (.26, .16), (.18, .30))):
        g = []
        for j in range(13):
            a = math.pi*j/12
            g.append([(w*math.cos(a)*.35, y-.20, w*.5*math.sin(a)*.35), (w*math.cos(a)*.8, y-.06, w*.5*math.sin(a)*.8), (w*math.cos(a), y+.05, w*.5*math.sin(a))])
        k.sheet(np.array(g)[::-1], CREAMY, two=True)
        k.poly([(w*.96*math.cos(math.pi*j/12), y+.035, w*.48*math.sin(math.pi*j/12)) for j in range(13)][::-1], GLOW)


@thing
def sv_lamp(k):
    """The foyer's lamps: discs of milk glass under a chrome plate, stepped."""
    k.tube([(0, 0, 0), (0, -.30, 0)], .014, STEEL, 8)
    k.lathe([(.10, 0), (.09, -.025), (.014, -.03)], 20, STEEL, cap=False)
    k.lathe([(.40, -.312), (.44, -.31), (.45, -.29), (.02, -.27)], 36, STEEL, cap=False)
    for r, y in ((.42, -.31), (.32, -.36), (.21, -.41)):
        k.lathe([(0, y-.05), (r*.96, y-.05), (r, y-.04), (r, y)], 36, GLOW, cap=False)


@thing
def sv_hand_h(k):
    k.box(-.014, -.04, .002, .014, .22, .006, BRASS)


@thing
def sv_hand_m(k):
    k.box(-.009, -.05, .008, .009, .33, .012, BRASS)
    k.lathe([(.030, 0), (.030, .014), (0, .018)], 14, BRASS, cap=False)


@thing
def sv_rope(k):
    k.lathe([(.14, 0), (.145, .012), (.03, .03), (.018, .06), (.018, .90), (.032, .92), (.032, .96), (0, .985)], 18, STEEL, cap=False)


@thing
def sv_till(k):
    """The ticket machine in the counter: it says shunk, and there is your evening."""
    k.box(-.22, 0, -.16, .22, .05, .16, STEEL, bevel=.01)
    for x in (-.13, 0, .13):
        k.box(x-.045, .05, -.03, x+.045, .056, .10, BLACK)
        k.lathe([(.016, .05), (.016, .066), (0, .07)], 10, ('gloss', rgb(176, 36, 36), SHINY), (x, 0, -.09), cap=False)


@thing
def sv_ticket(k):
    """It lies in the slot and sticks up a little."""
    k.box(-.030, 0, -.0008, .030, .055, .0008, ('gloss', rgb(236, 170, 150)))
    k.box(-.026, .030, .0008, .026, .034, .0012, BLACK)


@thing
def sv_popmachine(k):
    """Popcorn under glass: a red cart from the funfair that came to stay."""
    red = ('gloss', rgb(168, 32, 34), SHINY)
    k.box(-.36, .0, -.30, .36, .86, .30, red, 'd', bevel=.02)
    k.box(-.38, .84, -.32, .38, .90, .32, BRASS, bevel=.01)
    for x in (-.345, .345):
        for z in (-.285, .285):
            k.box(x-.015, .90, z-.015, x+.015, 1.52, z+.015, BRASS)
    k.box(-.40, 1.50, -.34, .40, 1.60, .34, red, bevel=.02)
    k.lathe([(.30, 1.60), (.20, 1.70), (0, 1.74)], 20, red, cap=False)
    k.lying('sv_popcorn', -.33, -.27, .33, .27, 1.10)
    for a, b, t in ((0, .27, 0), (0, -.27, 180)):
        with k.at(0, 0, b, turn=t):
            k.picture('sv_popcorn', -.33, .91, .33, 1.10, .002)
    for x, t in ((-.33, -90), (.33, 90)):
        with k.at(x, 0, 0, turn=t):
            k.picture('sv_popcorn', -.27, .91, .27, 1.10, .002)
    k.lathe([(.10, 1.30), (.13, 1.34), (.13, 1.44), (.05, 1.47)], 18, STEEL, cap=False)
    k.box(-.06, 1.485, -.06, .06, 1.50, .06, GLOW)
    for x in (-.33, .33):
        k.quads([[(x, .90, -.27), (x, .90, .27), (x, 1.50, .27), (x, 1.50, -.27)]], 'glass', two=True)
    for z in (-.27, .27):
        k.quads([[(-.33, .90, z), (.33, .90, z), (.33, 1.50, z), (-.33, 1.50, z)]], 'glass', two=True)


@thing
def sv_bag(k):
    """A bag of it, striped."""
    n = 16
    for i in range(n):
        a, b = TAU*i/n, TAU*(i+1)/n
        c = ('gloss', rgb(246, 240, 224)) if i % 2 else ('gloss', rgb(196, 40, 40))
        k.quads([[(.045*math.cos(b), 0, .045*math.sin(b)), (.045*math.cos(a), 0, .045*math.sin(a)), (.062*math.cos(a), .16, .062*math.sin(a)), (.062*math.cos(b), .16, .062*math.sin(b))]], c, two=True)
    for i in range(22):
        a, r = i*2.4, .052*math.sqrt((i+.5)/22)
        k.lathe([(0, -.012), (.013, 0), (0, .012)], 5, ('gloss', rgb(250, 240, 206) if i % 3 else rgb(240, 212, 140)), (r*math.cos(a), .160+.016*(1-r/.052), r*math.sin(a)), cap=False)


@thing
def sv_tray(k):
    """The usherette's tray: ices, and a small light so that they can be found in the dark."""
    k.box(-.26, 0, -.17, .26, .02, .17, CREAMY)
    k.boxes([(-.26, .02, -.17, .26, .09, -.155), (-.26, .02, .155, .26, .09, .17), (-.26, .02, -.155, -.245, .09, .155), (.245, .02, -.155, .26, .09, .155)], CREAMY)
    for i in range(12):
        x, z = -.19+(i % 4)*.125, -.10+(i//4)*.10
        c = (rgb(240, 226, 180), rgb(226, 130, 140), rgb(120, 76, 50))[i//4]
        k.lathe([(.030, .02), (.038, .075), (.040, .080)], 12, ('gloss', rgb(238, 236, 228)), (x, 0, z), cap=False)
        k.lathe([(.0395, .0795), (0, .082)], 12, ('gloss', c), (x, 0, z), cap=False)


@thing
def sv_projector(k):
    """What one sees of it from below: a square of light in a dark window."""
    k.box(-.40, -.25, -.02, .40, .25, 0, BLACK)
    k.box(-.13, -.10, 0, .13, .10, .004, ('stucco', rgb(255, 250, 236), LIT))


@thing
def sv_ashstand(k):
    k.lathe([(.13, 0), (.135, .012), (.02, .03), (.014, .06), (.014, .60), (.03, .62)], 18, STEEL, cap=False)
    k.lathe([(.09, .64), (.10, .66), (.085, .65), (0, .63)], 18, STEEL, cap=False)


@thing
def sv_tub(k):
    """A round armchair in green leather, for whoever waits for whoever is late."""
    m = ('cloth', rgb(44, 82, 70), SHINY)
    k.lathe([(.34, 0), (.34, .06), (.30, .07)], 26, ('gloss', rgb(30, 26, 26), SHINY), cap=False)
    k.lathe([(.36, .07), (.38, .12), (.38, .30), (.36, .34), (0, .345)], 26, m, cap=False)
    k.lathe([(.28, .33), (.29, .39), (.25, .43), (0, .44)], 26, m, (0, 0, .03), sharp=179, cap=False)
    g = []
    for i in range(21):
        a = math.pi*(1.5+1.10*(i-10)/20)
        c, s = math.cos(a), math.sin(a)
        g.append([(c*.27, .34, s*.27), (c*.27, .60, s*.27), (c*.29, .68, s*.29), (c*.335, .71, s*.335), (c*.38, .68, s*.38), (c*.39, .30, s*.39)])
    k.sheet(np.array(g), m, two=True)
