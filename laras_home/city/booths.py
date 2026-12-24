"""Three small counters where somebody behind glass, a grille or nobody at all has something to say about a passage. In metres, front +z.

ferry_booth    the ticket window of Night Star Ferries, on the town side of the terminal
purser_desk    in the customs hall at Ocean Quay, as it has stood there since 1936
supply_board   by crane 3: the boat to the rig takes no passengers. supply_card, a card slid in front of it, is a thing of its own

landmarks.py and ocean.py set them down: ferry(p, frame), hall(p, frame), quay(p, frame).
"""
import math

import numpy as np

from kit import model, rect, rgb

NAVY, YELLOW, WHITE, RED = ('gloss', rgb(22, 34, 70)), ('gloss', rgb(244, 196, 52)), ('gloss', rgb(236, 234, 224)), ('gloss', rgb(170, 34, 30))
STEEL, BRASS, BLACK, CREAM = ('metal', rgb(150, 154, 156)), 'gilt', ('gloss', rgb(20, 20, 22)), ('gloss', rgb(228, 220, 196))
OAK, OAKD, GREEN = ('oak', rgb(150, 100, 58)), ('oak', rgb(108, 68, 38)), ('gloss', rgb(74, 98, 78))
LIT = ('port', rgb(255, 222, 158))


def grille(k, x, y, z, r, m=STEEL):
    """A round plate with holes to speak through."""
    n = 20 if k.fine else 8
    k.poly([(x+r*math.cos(a), y+r*math.sin(a), z+.008) for a in np.linspace(0, math.tau, n+1)[:-1]], m)
    if k.fine:
        for q, c in ((0, 1), (.33, 6), (.62, 11)):
            for i in range(c):
                a = i*math.tau/c
                k.poly([(x+r*q*math.cos(a)+.011*math.cos(b), y+r*q*math.sin(a)+.011*math.sin(b), z+.010) for b in np.linspace(0, math.tau, 7)[:-1]], BLACK)


def lines(k, rows, x, y, z, high, step, m, w=None):
    if k.fine:
        for i, s in enumerate(rows):
            if s:
                k.letters(s, x, y-i*step, z, high, m, w=high*.17, deep=.004, wide=w, lift=.002, backs=False)


def ferry_booth(k):
    w, d = 1.2, .7
    k.box(-w, 0, -d, w, .12, d, 'concrete', 'd')
    k.box(-w+.04, .12, -d+.04, w-.04, 1.02, d-.04, NAVY, 'd', bevel=.015)
    k.box(-w+.02, .92, -d+.02, w-.02, 1.02, d-.02, YELLOW, 'd')
    for x0, x1 in ((-w+.04, -.98), (.12, w-.04)):          # what stands beside the window
        k.box(x0, 1.02, -d+.04, x1, 2.28, d-.04, NAVY, 'du')
    k.box(-.98, 1.02, -d+.04, .12, 2.28, d-.22, NAVY, 'du')                                 # behind the glass
    k.box(-w+.04, 1.98, d-.22, w-.04, 2.28, d-.04, NAVY, 'd')
    k.box(-w-.16, 2.28, -d-.12, w+.16, 2.38, d+.30, WHITE, bevel=.02)
    k.box(-w-.12, 2.38, -d-.08, w+.12, 2.46, d+.26, 'felt')
    k.box(-w+.02, 2.02, d-.05, w-.02, 2.26, d+.02, YELLOW)
    k.letters('NIGHT STAR FERRIES', 0, 2.075, d+.02, .13, NAVY, wide=2.1, deep=.012, w=.024, lift=.002, backs=False)
    # The window: frosted, lit from inside, a sill of steel with a dip for the money.
    z = d-.10
    k.poly([(-.94, 1.10, z), (.08, 1.10, z), (.08, 1.96, z), (-.94, 1.96, z)], LIT)
    for x in (-.96, -.44, .08):
        k.box(x-.02, 1.06, z-.02, x+.02, 1.98, z+.03, STEEL)
    for y in (1.06, 1.98):
        k.box(-.98, y-.02, z-.02, .10, y+.02, z+.03, STEEL)
    grille(k, -.70, 1.52, z+.002, .10)
    k.box(-.36, 1.09, z-.004, -.02, 1.16, z+.006, BLACK)
    k.box(-.98, 1.00, z, .10, 1.05, d+.20, STEEL, bevel=.012)
    k.box(-.34, 1.045, z+.04, -.04, 1.056, d+.12, BLACK, 'd')
    # Sailings, under their own little roof.
    k.box(.24, 1.16, d-.045, 1.08, 1.94, d+.01, STEEL, bevel=.01)
    k.box(.28, 1.20, d+.008, 1.04, 1.90, d+.014, CREAM, 'b')
    if k.fine:
        k.box(.28, 1.76, d+.012, 1.04, 1.90, d+.018, NAVY, 'b')
    lines(k, ('SAILINGS',), .66, 1.795, d+.018, .07, .1, YELLOW)
    lines(k, ('NIGHTLY  23.15', 'FOOT PASSENGERS', 'ASK AT THE WINDOW', '', 'DOGS HALF FARE'), .66, 1.64, d+.014, .043, .085, NAVY, .68)
    k.box(-.80, 2.225, d+.10, -.06, 2.28, d+.22, STEEL, 'u', bevel=.01)                  # a lamp under the eaves, clear of the name
    k.box(-.77, 2.215, d+.115, -.09, 2.226, d+.205, 'lamp', 'u')
    k.box(w-.05, 1.2, -d+.25, w-.03, 2.0, .2, STEEL)       # its back door


def purser_desk(k):
    w, d = .9, .55
    k.box(-w, 0, -d, w, .10, d, OAKD, 'd')
    k.box(-w+.03, .10, -d+.03, w-.03, 1.02, d-.03, OAK, 'd')
    if k.fine:                                              # panels
        for i in range(4):
            x = -w+.10+.42*i
            for a, b, e, f in ((x, .20, x+.34, .24), (x, .88, x+.34, .92), (x, .24, x+.04, .88), (x+.30, .24, x+.34, .88)):
                k.box(a, b, d-.03, e, f, d-.012, OAKD, 'b')
    k.box(-w-.04, 1.02, -d-.02, w+.04, 1.08, d+.05, OAKD, bevel=.018)
    for x in (-w+.02, w-.02):                               # the frame over it
        k.box(x-.05, 1.08, .22, x+.05, 2.02, .34, OAK)
    k.box(-w-.06, 1.94, .16, w+.06, 2.20, .40, OAKD, bevel=.02)
    k.letters('PURSER', 0, 1.99, .40, .15, BRASS, deep=.012, w=.028, lift=.003, backs=False)
    k.box(-w+.07, 1.90, .26, w-.07, 1.94, .30, BRASS)
    k.box(-w+.07, 1.30, .26, w-.07, 1.33, .30, BRASS)
    x = np.linspace(-w+.12, w-.12, 19 if k.fine else 7)
    x = x[(x < -.26) | (x > .20)]                           # open in the middle, for passports
    k.bars(np.stack([x, 0*x+1.08, 0*x+.28], 1), np.stack([x, 0*x+1.92, 0*x+.28], 1), .012, BRASS)
    k.bars([(-.26, 1.08, .28), (.20, 1.08, .28)], [(-.26, 1.92, .28), (.20, 1.92, .28)], .02, BRASS)
    with k.at(-.60, 1.08, .02):                             # a lamp with a green shade
        k.lathe([(.075, 0), (.08, .015), (.02, .03), (.013, .30), (0, .31)], 12 if k.fine else 6, BRASS)
        k.tube([(-.13, .33, 0), (.13, .33, 0)], .055, ('gloss', rgb(24, 92, 58)), 10 if k.fine else 5)
        k.box(-.11, .268, -.03, .11, .280, .03, 'lamp')
    k.box(.36, 1.08, -.18, .74, 1.12, .10, ('cloth', rgb(60, 22, 24)), bevel=.008)       # the passenger list
    k.box(.38, 1.12, -.16, .72, 1.126, .08, CREAM)
    k.lathe([(.022, 1.08), (.026, 1.10), (.012, 1.12), (.012, 1.16), (.026, 1.19), (0, 1.21)], 9, OAKD, (.10, 0, .10))      # the stamp
    with k.at(-.02, 1.08, .40, tilt=-16):
        k.box(-.17, 0, -.006, .17, .13, 0, CREAM)
        lines(k, ('LONG PASSAGES', 'ENQUIRE WITHIN'), 0, .072, 0, .026, .042, NAVY, .29)


def supply_board(k):
    for x in (-.7, .7):
        k.box(x-.045, 0, -.045, x+.045, 2.1, .045, ('oak', rgb(120, 116, 108)), 'd')
    k.box(-.78, .92, -.03, .78, 2.0, .03, GREEN, bevel=.008)
    if k.fine:
        for a, b, e, f in ((-.74, .955, .74, .97), (-.74, 1.95, .74, 1.965), (-.74, .955, -.725, 1.965), (.725, .955, .74, 1.965)):
            k.box(a, b, .028, e, f, .034, WHITE, 'b')
    k.letters('SUPPLY BOAT', 0, 1.74, .03, .14, WHITE, wide=1.18, deep=.006, w=.026, lift=.002, backs=False)
    lines(k, ('FREIGHT ONLY', 'NO PASSENGERS'), 0, 1.56, .03, .095, .16, WHITE, 1.1)
    k.box(-.52, 1.02, .03, .52, 1.05, .055, STEEL)          # the rail the card slides in
    k.box(-.52, 1.29, .03, .52, 1.32, .055, STEEL)


def supply_card(k):
    k.box(-.47, 1.045, .036, .47, 1.295, .046, WHITE)
    k.letters('NO SAILING TODAY', 0, 1.13, .046, .075, RED, wide=.84, deep=.003, w=.015, lift=.001, backs=False)


PROPS = {n: (model(b, n, key=n, reach=1.5), far, None) for n, b, far in (
    ('ferry_booth', ferry_booth, 120), ('purser_desk', purser_desk, 60), ('supply_board', supply_board, 70), ('supply_card', supply_card, 60))}


def ferry(p, f):
    """f: the terminal's frame."""
    p.one('ferry_booth', f, -6.1, -8.3, turn=180)
    p.rect(f, -7.3, -9., -4.9, -7.6, 0, 2.6, shade=False)
    p.lamp(*f.uv(-5.7, -9.3), f.y(2.05), 3200, (1., .84, .56), 1.1)


def hall(p, h):
    p.one('purser_desk', h, 5.2, 6.2, turn=180)
    p.rect(h, 4.3, 5.65, 6.1, 6.75, 0, 2.2, shade=False)
    p.lamp(*h.uv(5.8, 5.9), h.y(1.35), 1900, (.86, 1., .66), .8)


def quay(p, q):
    p.one('supply_board', q, 62.5, -2.1, turn=180)
    p.one('supply_card', q, 62.5, -2.1, turn=180)
    p.rect(q, 61.7, -2.16, 63.3, -2.04, 0, 2.1, shade=False)
