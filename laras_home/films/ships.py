"""M.V. SECOND WIND, Kingsmere: the company's supply boat of before_mines.film, 34 metres, built with the town's kit (city/boats.py).

Kit axes: x to the bow, y up from the waterline, z to starboard; 0 amidships. The foredeck lies at y DECK, the hatch's middle at x HATCH.
"""
import math

import numpy as np

import boats
from boats import ANTIFOUL, BLACK, GREY, ORANGE, WHITE, Hull, funnel, house, portholes, ring_buoy, shell, strake
from kit import rgb

DECK, HATCH = 2.6, 8.8
LINES = Hull(34., 7.8, 2.3, (3.5, 3.35, 4.15), .80, .24, .58, 2.0, 3.2, .085)
P, W = 'plating', ('gloss', WHITE)
GREEN = rgb(66, 92, 88)                                      # the deck's paint
OPEN = (.95, 1.0, .42)                                       # the hatch: half its width, half its length, the coaming's height


def second_wind(k, lid=True):
    h, hull, grey = LINES, (P, WHITE), ('gloss', rgb(150, 158, 160))
    deck, inside = (P, rgb(74, 104, 98)), (P, rgb(226, 224, 214))                # worked on for thirty years: rust runs inside as well as outside
    shell(k, h, [((P, ANTIFOUL), .30), ((P, rgb(36, 46, 58)), .95), (hull, None)], 0, deck, inside, rail=W, n=34 if k.fine else 13, thick=.10, deck_y=DECK)
    strake(k, h, .42, ('gloss', rgb(28, 60, 74)), .06, None, .16)
    strake(k, h, .72, ('gloss', rgb(28, 60, 74)), .05, None, .05)
    y = DECK
    # the house: crew below, the bridge over it, wings
    house(k, -12., -1.4, 5.6, 5.2, y, y+2.45, W, 0, 1., .7, .10, W, .25, 0)
    portholes(k, [-11.0+1.35*i for i in range(7)], y+1.5, 2.72, .17)
    for s in (1, -1):                                        # doors to the side decks
        k.box(-3.9, y+.15, s*2.72-.04, -3.1, y+2.0, s*2.72+.04, ('gloss', rgb(36, 72, 84)))
    house(k, -7.2, -1.9, 4.9, 4.5, y+2.5, y+4.75, W, 6, .95, .35, .55, ('gloss', rgb(210, 214, 212)), .35, 3, 3, taper=.12)
    k.box(-4.2, y+2.44, -3.9, -2.4, y+2.55, 3.9, W)
    funnel(k, -9.6, y+2.5, .72, 2.3, [((P, rgb(28, 60, 74)), .55), (W, .12), ((P, rgb(28, 60, 74)), .15), ((P, BLACK), .18)], 14)
    k.tube([(-5.2, y+4.8, 0), (-5.6, y+8.4, 0)], [.09, .05], W, 8)
    k.box(-5.5, y+6.4, -.95, -5.3, y+6.55, .95, W)           # radar
    k.lathe([(.32, 0), (.34, .28), (.0, .42)], 12, W, (-6.6, y+4.8, .9))
    for a, c in ((8.2, WHITE), (7.6, rgb(255, 90, 60))):
        k.lathe([(.09, 0), (.09, .18), (0, .22)], 8, ('lamp', c), (-5.6, y+a, 0))
    for s, c in ((1, rgb(40, 220, 110)), (-1, rgb(255, 50, 40))):
        k.box(-2.6, y+3.0, s*3.9-.05, -2.3, y+3.25, s*3.9+.05, ('lamp', c))
    with k.at(-9.2, y+2.55, -1.8, 0, 0, 90):                 # the raft in its drum, the orange boat
        k.lathe([(.42, -.75), (.46, -.7), (.46, .7), (.42, .75)], 14, W)
    with k.at(-9.4, y+2.75, 1.7):
        shell(k, Hull(3.6, 1.5, .3, (.5, .45, .6), .5, .5, .5, 1.6, 2.4, .05), [(('gloss', ORANGE), None)], 0, ('cloth', rgb(170, 90, 40)), n=10 if k.fine else 6)
    # the after deck: bollards, a rail, a stack of crates under a net
    for s in (1, -1):
        for x in (-15.6, 11.9):
            z = float(h.half(h.t(x)))-.55
            k.boxes([(x-.45, y, s*z-.12, x+.45, y+.06, s*z+.12)], ('gloss', BLACK))
            for d in (-.25, .25):
                k.lathe([(.10, 0), (.10, .38), (.14, .40), (.14, .46), (0, .48)], 10, ('gloss', BLACK), (x+d, y+.05, s*z))
    for x, z, w in ((-13.6, 1.4, 1.1), (-13.3, .1, .9), (-14.7, 1.5, .9)):
        k.box(x-w/2, y, z-w/2, x+w/2, y+w*.8, z+w/2, 'planks', bevel=.02)
    # the foredeck: the hatch's coaming, a derrick with its boom laid down, a winch, a locker, coils of rope
    a, b, c = OPEN[1], OPEN[0], OPEN[2]
    for q in ((-a-.09, -b-.09, a+.09, -b), (-a-.09, b, a+.09, b+.09), (-a-.09, -b, -a, b), (a, -b, a+.09, b)):
        k.box(HATCH+q[0], y, q[1], HATCH+q[2], y+c, q[3], W, bevel=.012)
    k.box(HATCH-a-.13, y+c-.03, -b-.13, HATCH+a+.13, y+c, -b-.09, ('gloss', rgb(28, 60, 74)))
    if lid:
        hatch_lid(k, HATCH, y+c, 0)
    yellow = ('gloss', rgb(206, 158, 44))
    k.tube([(1.2, y, 1.9), (1.2, y+4.6, 1.9)], [.16, .11], yellow, 10)
    k.tube([(1.2, y+.9, 1.9), (6.0, y+1.75, 2.75)], [.11, .07], yellow, 10)
    k.bars([(1.2, y+4.5, 1.9)], [(5.9, y+1.8, 2.75)], .025, 'steel')
    k.box(5.8, y, 2.65, 6.1, y+1.68, 2.85, yellow)
    k.box(.5, y, .9, 1.4, y+.75, 1.6, grey, bevel=.05)
    k.box(13.4, y, -.55, 14.2, y+.45, .55, grey, bevel=.05)     # the windlass and its chain
    for z in (-.68, .68):
        with k.at(13.8, y+.32, z, 0, 90):
            k.lathe([(.26, -.12), (.26, -.10), (.17, -.08), (.17, .08), (.26, .10), (.26, .12)], 12, 'rust')
    k.bars([(14.2, y+.30, .3), (14.2, y+.30, -.3)], [(15.3, y+.5, .3), (15.3, y+.5, -.3)], .06, 'rust')
    k.box(3.6, y, -3.2, 5.4, y+.62, -2.5, W, bevel=.04)      # life jackets
    for x, z, a, e, h_ in ((10.75, 2.02, .74, 8, .62), (11.62, 1.72, .62, -14, .50), (10.80, 2.00, .52, 21, 1.02)):          # what stands about: crates, one on the other
        with k.at(x, y+(h_-.40 if h_ > 1 else 0), z, e):
            k.box(-a/2, 0, -a/2, a/2, (h_ if h_ < 1 else .40), a/2, 'planks', bevel=.012)
            for q in (-a*.36, a*.36):
                k.box(q-.04, .0, a/2, q+.04, (h_ if h_ < 1 else .40), a/2+.02, 'planks')
    a_ = np.linspace(0, math.tau*5, 121)                     # a heap of rope, its end over the deck
    k.tube(np.stack([9.35+(.34+.03*np.sin(a_*1.7))*np.cos(a_), y+.035+.032*a_/math.tau+.012*np.sin(a_*3.1), 2.55+(.27+.03*np.cos(a_*2.3))*np.sin(a_)], 1), .027, ('gloss', rgb(168, 146, 104)), 6)
    a_ = np.linspace(0, 1, 25)
    k.tube(np.stack([9.62+1.25*a_, 0*a_+y+.028, 2.45-.75*a_+.16*np.sin(a_*9)], 1), .027, ('gloss', rgb(168, 146, 104)), 6)
    for i in range(4):
        a_ = np.linspace(0, math.tau, 25)
        r = .32-.012*i
        k.tube(np.stack([3.6+r*np.cos(a_), y+.04+.055*i+0*a_, 3.0+r*np.sin(a_)*.8], 1), .032, ('gloss', rgb(190, 170, 120)), 6, closed=True)
    # rails along the bulwark, lettering, rings
    for s in (1, -1):                                        # a wooden rail lies on the bulwark all round
        k.tube([h.at(t, h.sheer(t))*(1, 1, s)+(0, .02, -.05*s) for t in np.linspace(.01, .988, 60 if k.fine else 16)], .075, ('gloss', rgb(112, 68, 36)), 6)
    for s in (1, -1):
        if k.fine:
            k.rail([h.at(t, h.sheer(t))*(1, 1, s) for t in (.06, .16, .26)], .55, 'chrome', 1.4, 2, .014, .016)
            for ts in ((.52, .60, .66, .705), (.778, .81, .84)) if s > 0 else ((.52, .60, .68, .76, .84),):          # a gap for the gangway beside the hatch: there somebody comes aboard who has paid nothing
                k.rail([h.at(t, h.sheer(t))*(1, 1, s) for t in ts], .30, 'chrome', 1.4, 1, .016, .016)
            ring_buoy(k, -6.4, y+1.5, s*2.80, 0 if s > 0 else 180)
        p, a_ = h.bow(.80, .90, 2.9)
        with k.at(p[0], p[1], s*p[2], a_ if s > 0 else 180-a_, 8):
            k.letters('SECOND WIND', 0, 0, .05, .42, ('gloss', rgb(28, 60, 74)), deep=.01)
        t = np.linspace(.90, .965, 4)
        p = h.at(.93, 3.0)
        k.box(p[0]-.35, p[1]-.9, s*(p[2]+.10)-.10, p[0]+.35, p[1]+.5, s*(p[2]+.10)+.10, 'rust')
    with k.at(float(h.at(0., 2.4)[0]), 0, 0, -90):
        k.letters('SECOND WIND', 0, 2.55, .03, .38, ('gloss', rgb(28, 60, 74)), deep=.01)
        k.letters('KINGSMERE', 0, 1.85, .03, .26, ('gloss', rgb(28, 60, 74)), deep=.01)


def hatch_lid(k, x, y, z):
    """The hatch's cover, shut; its hinge runs along the port side."""
    a, b = OPEN[1]+.10, OPEN[0]+.10
    k.box(x-a, y, z-b, x+a, y+.11, z+b, W, bevel=.05)
    k.box(x-a+.12, y+.10, z-b+.12, x+a-.12, y+.17, z+b-.12, W, bevel=.03)
    for d in (-.5, .5):
        k.tube([(x+d-.12, y+.16, z+b-.22), (x+d-.12, y+.24, z+b-.22), (x+d+.12, y+.24, z+b-.22), (x+d+.12, y+.16, z+b-.22)], .012, 'chrome', 6)
        k.box(x+d-.07, y-.06, z-b-.05, x+d+.07, y+.06, z-b+.03, 'steel')


def propeller(k):
    """The screw, 0 its hub."""
    k.lathe([(0, -.2), (.16, -.16), (.18, .1), (0, .3)], 10, 'gilt')
    for i in range(4):
        a = i*math.pi/2
        r = np.linspace(.12, .75, 6)
        w = .22*np.sin(np.clip((r-.05)/.8, 0, 1)*math.pi)**.7
        c, s = math.cos(a), math.sin(a)
        g = [np.stack([.30*u*w, r*c-u*w*s, r*s+u*w*c], 1) for u in (-1, 1)]
        k.sheet(np.stack(g, 1), 'gilt', two=True)


def alone(k):
    """The ship as she sails: her own axes, lid shut."""
    second_wind(k)
    k.box(-16.4, -2.2, -.06, -15.8, -.2, .06, ('plating', ANTIFOUL))


def foredeck(k):
    """For the deck set: everything, the lid left to its own model."""
    second_wind(k, False)
