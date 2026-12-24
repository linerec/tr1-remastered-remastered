"""Single things of nods.py. Metres (kit.py), round the middle of their place, the front to z; what hangs, hangs from the origin."""
import math
from random import Random

import numpy as np

from kit import disc, rgb
from nods_sets import IRON, MILK, SAND, TAU, TIMBER, case_glow, chain, rock
from oddments import (C, DARK, DEAL, G, LEATHER, OAK, W, WHITE, ball, balloon, bottle, bucket, case, cat, chair, coat, crow, cup, door, drumkit, frog, glove, hat, ink, ladder, loft, paper,
                      planks, plate, potted, shelf, shoe, shoes, table, tin, tuft, tumbler, umbrella, window)

UP = (0, 0, 1)                                              # for lines drawn on something that faces z


def ball_print(k):
    ball(k, .105, ink(236, 232, 220))
    for t in (0, 60, 120):                                  # seams
        with k.at(0, .105, 0, t, 90):
            for x in (-.035, .035):
                a = np.linspace(-1.2, 1.2, 9 if k.fine else 4)
                k.line([(x, .0992*math.cos(b), .0992*math.sin(b)) for b in a], .0022, ink(150, 146, 134))
    m = ink(150, 34, 26)

    def spot(u, v, r):
        c = np.array([math.sin(u)*math.cos(v), math.cos(u)*math.cos(v), math.sin(v)])*.1062
        e, f = np.array([math.cos(u), -math.sin(u), 0]), np.array([-math.sin(u)*math.sin(v), -math.cos(u)*math.sin(v), math.cos(v)])
        p = [c+e*r*math.cos(a)+f*r*math.sin(a) for a in np.linspace(0, TAU, 8)[:-1]]
        p = [q/np.linalg.norm(q)*.1064 for q in p]
        k.poly(p[::-1], m, n=c/np.linalg.norm(c))
    with k.at(0, .105, 0, 8, 62):                            # a palm and five fingers in rust red
        for u, v, r in ((0, .05, .028), (.12, .15, .02), (-.12, .15, .02), (0, .22, .022)):
            spot(u, v, r)
        for a in (-.42, -.16, .1, .36):
            for j in range(4):
                spot(a*(1.+.12*j), -.18-.11*j, .0085)
        for j in range(3):
            spot(.42+.1*j, .16-.1*j, .009)


def top(k):
    """A small spinning top on its point."""
    k.lathe([(.0005, 0), (.0015, .008), (.017, .016), (.019, .02), (.016, .0235), (.0033, .027), (.003, .045), (0, .0455)], 18 if k.fine else 8, 'chrome', cap=False)


def cafe(k):
    """A round table and two chairs of our own, so that what lies on the table goes with it. The top at .73."""
    k.lathe([(.23, 0), (.23, .03), (.035, .06), (.035, .7)], 14 if k.fine else 7, 'metal', cap=False)
    k.lathe([(.0, .699), (.36, .7), (.36, .728), (0, .73)], 22 if k.fine else 10, 'limestone', cap=False)
    for a in (20, 200):
        with k.at(.72*math.sin(math.radians(a)), 0, .72*math.cos(math.radians(a)), 180-a):
            chair(k, OAK, 'bent')


def cafe_top(k):
    cafe(k)
    with k.at(-.15, .73, .12):
        cup(k)
    with k.at(.15, .73, .2, 30):
        paper(k, .1, .16, ink(240, 236, 226), .004)


def cafe_rolls(k):
    """The guest got bored: two rolls on two forks, side by side like feet."""
    cafe(k)
    with k.at(.02, .73, .02):
        plate(k, .14)
        for s in (-1, 1):
            with k.at(s*.035, .012, .03, s*14):
                loft(k, [(0, .02, -.04, .008, .008), (0, .024, -.02, .021, .022), (0, .024, .012, .023, .022), (0, .02, .04, .016, .016), (0, .016, .052, .004, .004)], ink(206, 150, 82), 10)
                k.bars([(0, .035, -.012)], [(-s*.012, .19, -.03)], .008, 'chrome', .003)
                k.bars([(-.006, .035, -.012), (.006, .035, -.012)], [(-.006, .06, -.014), (.006, .06, -.014)], .003, 'chrome')
    for a in (-.2, .2):
        with k.at(a, .73, -.12):
            tumbler(k, .16, .03, (ink(120, 24, 34), .3), stem=True)


def cafe_case(k):
    cafe(k)
    with k.at(0, .73, .0, 12):
        case_glow(k)
    with k.at(-.24, .73, -.12):
        cup(k)


def clay_plug(k):
    """In a wall (z = 0): one old stone with a hole somebody spoke into and stopped with clay; grass has taken in it."""
    k.box(-.34, -.22, 0, .34, .22, .05, ('sandstone', rgb(214, 206, 192)), 'b', bevel=.03)
    with k.at(.03, .02, .05, 0, 90):
        k.lathe([(.055, -.01), (.048, .008), (.03, .014), (0, .016)], 12 if k.fine else 6, ('soil', rgb(255, 220, 190)))
    with k.at(.03, .0, .055, 0, 55):
        tuft(k, .028, .15, 12, ink(112, 134, 62), 9)


def tins(k):
    """Pineapple, by the pictures on them: thirty, all empty, stacked like bricks on a step."""
    q, m = Random(5), ink(222, 176, 44)
    for j, n in enumerate((8, 7, 6, 5)):
        for a in range(n):
            with k.at(-.36+.09*a+.045*j, .112*j, .01*q.random(), q.uniform(-40, 40)):
                tin(k, .11, .042, m)
                k.boxes([(-.018, .035, .0415, .018, .075, .0435)] if k.fine else [], ink(70, 120, 60), 'b')
    for x, z, r in ((.42, .12, 0), (.52, -.02, 90), (-.46, .14, 0), (.36, .22, 90)):
        with k.at(x, .042 if r else 0, z, 30, r):
            tin(k, .11, .042, m)
    with k.at(-.3, 0, .2, 20):
        k.lathe([(.05, 0), (.05, .004)], 12, 'alu')
        k.bars([(-.02, .006, .02), (0, .006, .02)], [(-.03, .008, .16), (.004, .008, .16)], .006, 'chrome', .002)


def seat_on_chains(k):
    k.bars([(-.22, 0, 0), (.22, 0, 0)], [(-.22, -1.8, 0), (.22, -1.8, 0)], .012, 'steel')
    k.box(-.25, -1.83, -.1, .25, -1.79, .1, OAK)


def swing_pair(k):
    """Two swings of the flats' children: the frame and the empty seat. The other one is swing_hat()."""
    m = (G, rgb(110, 124, 110))
    for x in (-1.5, 1.5):
        k.bars([(x, -.1, -.9), (x, -.1, .9)], [(x, 2.3, 0), (x, 2.3, 0)], .06, m)
    k.tube([(-1.5, 2.3, 0), (1.5, 2.3, 0)], .035, m, 8 if k.fine else 5)
    with k.at(-.65, 2.3, 0):
        seat_on_chains(k)


def swing_hat(k):
    seat_on_chains(k)
    with k.at(.02, -1.79, 0, 80):
        hat(k, 'felt', (C, rgb(206, 200, 186)), (C, rgb(60, 54, 50)))


def slippers(k):
    """Two pairs of straw, toes to the sea (-z)."""
    straw = (W, rgb(222, 190, 130))
    p = [(-.035, -.12), (.035, -.12), (.042, .02), (.044, .08), (.028, .125), (-.028, .125), (-.044, .08), (-.042, .02)]
    for x, t in ((-.42, (C, rgb(60, 70, 110))), (.12, (C, rgb(150, 60, 70)))):
        for s in (0, 1):
            with k.at(x+.115*s, 0, 0, 178+s*3):
                k.sweep(p, [(0, 0), (.002, .02)], straw)
                k.slab(p, .02, straw)
                for a in (-1, 1):
                    k.tube([(a*.038, .02, -.0), (a*.03, .035, .05), (0, .024, .085)], .006, t, 5)


def foil_horse(k):
    """Folded from silver paper, as long as a thumb; beside it a dove."""
    m = 'alu'
    for q in (1, -1):
        for p in ([(-.02, .03, 0), (.02, .03, .003), (.018, .0, .008), (.012, .02, .006)], [(-.02, .03, 0), (-.012, .02, .006), (-.02, 0, .008)], [(-.02, .03, 0), (.02, .03, .003), (.0, .02, .010)],
                  [(.02, .03, .003), (.032, .058, 0), (.036, .05, .002), (.024, .026, .006)], [(.032, .058, 0), (.05, .05, 0), (.036, .05, .003)], [(-.02, .03, 0), (-.034, .02, 0), (-.018, .024, .003)],
                  [(.036, .058, 0), (.046, .075, 0), (.04, .055, .001)]):
            p = [(x*1.4, y*1.4, z*q*1.4) for x, y, z in p]
            k.poly(p, m)
            k.poly(p[::-1], m)
    with k.at(-.35, 0, -.06, 40):
        crow(k, ink(240, 240, 238), look=-30, s=.8, beak=ink(214, 150, 130))


def tubes(k):
    """Strip lights leaning crossed on a wall behind (z = 0): a red one, a blue one. They are only tubes; a box of dead ones stands by."""
    for s, tone in ((-1, rgb(255, 34, 26)), (1, rgb(50, 110, 255))):
        with k.at(s*.42, 0, .32, 0, -13, s*33):
            k.tube([(0, .05, 0), (0, 1.2, 0)], .019, ('lamp', tone), 8 if k.fine else 5)
            for y in (0, 1.2):
                k.lathe([(.02, y), (.02, y+.05), (0, y+.051)], 8, 'alu')
    with k.at(1.1, 0, .3):
        k.box(-.4, 0, -.16, .4, .3, .16, ink(176, 146, 104), 'u')
        for i in range(4):
            with k.at(-.25+.16*i, .05, 0, 0, 8*(i % 2)-4, 10*i-15):
                k.tube([(0, 0, 0), (0, .75+.1*i, 0)], .019, ink(232, 236, 234), 7)


def pavement_grid(k):
    """Ventilation of something below, a yard and a half square, flush with the stones."""
    k.box(-.75, -.05, -.5, .75, .008, .5, IRON, 'd')
    n = 24 if k.fine else 6
    k.boxes([(-.7+1.4*(i+.5)/n-.35/n, .008, -.45, -.7+1.4*(i+.5)/n+.35/n, .0095, .45) for i in range(n)], ink(4, 4, 4), 'dlrfb')


def scarf(k):
    """White silk, a metre and a half, seen from its middle; it lies on the air."""
    x = np.linspace(-.7, .7, 19 if k.fine else 7)
    y = .09*np.sin(x*6)-.12*np.abs(x)**1.6
    k.sheet(np.array([np.stack([x, y+.05*np.sin(x*9+z*6), z+.08*np.sin(x*3)], 1) for z in (-.14, 0, .14)]), (C, WHITE), two=True)


def red_shoes(k):
    """Tied by their ribbons to a door handle at the origin."""
    m, r = ink(196, 22, 28), (C, rgb(206, 60, 66))
    for s, y in ((-1, -.52), (1, -.6)):
        k.line([(0, 0, .02), (s*.02, y*.5, .03), (s*.03, y+.1, .04)], .012, r, .003)
        with k.at(s*.035, y, .05, 14*s, 82):
            shoe(k, 'ballet', m)
        k.line([(0, 0, .02), (s*.06, .03, .03), (s*.07, -.03, .03), (0, 0, .022), (s*.05, -.22, .03)], .012, r, .003)


def stage_door(k, drop=0.):
    """A plain door with a lamp over it (the wall at z = 0), a pair of red shoes on its handle; steps down to the lane."""
    n = int(round(drop/.17))
    for i in range(n):
        k.box(-.62, -drop-.4, .5+.27*i, .62, -(i+1)*drop/(n+1), .77+.27*i, 'granite', 'b')
    door(k, .95, 2.1, 0, ink(44, 52, 48), panels=False)
    k.lathe([(.05, 2.35), (.09, 2.4), (.05, 2.5)], 8, ('lamp', rgb(255, 214, 150)), (0, 0, .16), cap=False)
    k.tube([(0, 2.62, 0), (0, 2.62, .16), (0, 2.5, .16)], .012, IRON, 5)
    k.box(-.62, -.3, 0, .62, .02, .5, 'granite', 'b')
    with k.at(.385, 1.0, .12):
        red_shoes(k)


def slate(k):
    """A fishmonger's board on legs: prices no one reads, a drawn fish with a great many teeth, five long scratches right across."""
    for s in (-1, 1):
        k.bars([(s*.5, 0, .0), (s*.5, 0, -.5)], [(s*.48, 1.55, -.18), (s*.48, 1.5, -.22)], .045, DEAL)
    chalk = ink(222, 224, 218)

    def stroke(p, w=.008):
        k.line([(x, y, .0045) for x, y in p], w, chalk, .0004, up=UP)
    with k.at(0, .45, -.03, 0, -7):
        k.box(-.52, 0, -.02, .52, 1.08, .0, DEAL)
        k.box(-.48, .04, 0, .48, 1.04, .004, ink(34, 38, 40), 'b')
        r = Random(4)
        for i in range(4):
            stroke([(-.42+.05*j, .96-.075*i+.012*r.uniform(-1, 1)) for j in range(6-i % 2)], .007)
            stroke([(.24, .96-.075*i), (.3, .955-.075*i), (.37, .965-.075*i)], .007)
        stroke([(-.4, .3), (-.2, .43), (.05, .46), (.24, .4), (.34, .32), (.42, .42), (.41, .2), (.34, .29), (.2, .2), (-.05, .17), (-.26, .2), (-.4, .3)])
        stroke([(-.05, .46), (.0, .58), (.09, .455)])
        stroke([(-.4, .3), (-.3, .285), (-.2, .24)])
        for i in range(6 if k.fine else 2):
            stroke([(-.37+.03*i, .296-.007*i), (-.36+.03*i, .262-.006*i), (-.345+.03*i, .29-.008*i)], .005)
        stroke([(-.24, .36), (-.23, .365)], .016)
        for i in range(5):                                  # the scratches: through chalk and slate
            y = .72-.055*i
            k.line([(-.44+.02*i, y+.05, .0056), (-.1, y+.015, .0056), (.2, y-.012, .0056), (.45-.03*i, y-.05, .0056)], .006, ink(170, 174, 172), .0004, up=UP)


def oranges(k):
    """A paper bag that gave way."""
    r, m = Random(2), ink(232, 122, 24)
    t = np.linspace(0, TAU, 9)
    with k.at(0, .1, 0, 20, 86):
        k.sheet(np.array([np.stack([q*np.cos(t), np.full(9, y), q*np.sin(t)], 1) for q, y in ((.02, -.2), (.1, -.18), (.12, 0), (.13, .16), (.11, .2))]), ink(186, 146, 96), two=True, along=True)
    for i in range(11):
        a, d = r.uniform(-.9, 1.0), .2+1.6*(i/11)**1.4
        with k.at(d*math.sin(a), 0, d*math.cos(a)):
            ball(k, .037+.003*r.random(), m, 10)


def gloves(k):
    """Boxing gloves tied by their laces over a rail at the origin."""
    m = ink(150, 40, 32)
    for s, y in ((-1, -.3), (1, -.38)):
        k.line([(0, .0, 0), (s*.03, y*.5, s*.05), (s*.03, y+.09, s*.07)], .006, ink(236, 230, 214))
        with k.at(s*.03, y, s*.075, 90-20*s, 86):
            loft(k, [(0, 0, -.1, .042, .04), (0, 0, -.05, .042, .04), (0, .005, 0, .06, .05), (0, .01, .06, .075, .06), (0, .01, .12, .07, .058), (0, .0, .165, .035, .03)], m, 12)
            loft(k, [(.06, .0, -.0, .02, .02), (.085, .01, .05, .026, .026), (.075, .015, .1, .016, .016)], m, 8)


def egg_glass(k):
    tumbler(k, .15, .036, (ink(214, 210, 190), .55), ink(214, 222, 220))
    k.lathe([(.014, .078), (.016, .084), (0, .09)], 9, ink(236, 170, 40), (.006, 0, 0), cap=False)
    with k.at(.12, 0, .03, 30):
        for x, a in ((0, 0), (.07, 160)):
            with k.at(x, .024 if a else 0, 0, 0, a, 12):
                k.lathe([(.002, 0), (.016, .006), (.022, .02), (.021, .028)], 9, ink(226, 196, 166), cap=False)


def coconut(k):
    """Two halves, one on its face, one on its back."""
    n = 14 if k.fine else 7
    for x, z, t, up in ((-.13, 0, 20, 180), (.14, .06, 70, 14)):
        with k.at(x, .076 if up == 180 else 0, z, t, up):
            a = np.linspace(-math.pi/2, 0, 6)
            k.lathe([(max(1e-6, .075*math.cos(b)), .075+.075*math.sin(b)) for b in a], n, ('bark', rgb(196, 150, 110)), cap=False)
            k.lathe([(.075, .075), (.066, .0755)], n, MILK, cap=False)
            k.lathe([(.066, .0755), (.05, .035), (0, .02)], n, ink(230, 224, 208), cap=False)


def chalk_coat(k):
    """Hung over a railing from the origin, its back to the street; a chalk mark on one shoulder."""
    coat(k, (C, rgb(50, 48, 50)), 1.0)
    p = [(.05, -.30, .085), (.062, -.14, .076), (.105, -.25, .079), (.148, -.14, .066), (.162, -.30, .076)]
    k.line(p, .012, ink(232, 232, 226), .004, up=UP)


def twelve_chairs(k):
    """Waiting for the van: eleven together, and one that faces them."""
    r = Random(12)
    for i in range(11):
        near, k.fine = k.fine, k.fine and i < 5             # rungs only where one sees them
        with k.at(-1.2+.62*(i % 5)+(.3 if i > 9 else 0), 0, -.55-.62*(i//5), r.uniform(-9, 9)):
            chair(k, OAK)
        k.fine = near
    with k.at(.15, 0, 1.35, 177):
        chair(k, OAK)


def rail_chairs(k):
    """Two rows of cafe chairs that look at the line (-z); the front row has been left in a hurry."""
    near, k.fine = k.fine, False                            # the row behind: the plain sort
    for i in range(5):
        with k.at(-1.4+.7*i, 0, .6, 180+(i*37 % 9)-4):
            chair(k, OAK, 'bent')
    k.fine = near
    for x, z, t, tilt, roll in ((-1.4, -.4, 150, 84, 0), (-.6, -.5, 230, 0, 86), (.2, -.15, 172, 0, 0), (.9, -.45, 100, 82, 0), (1.6, .0, 160, 0, -86)):
        with k.at(x, .2 if roll else .02 if tilt else 0, z, t, tilt, roll):
            chair(k, OAK, 'bent')


def bass_case(k):
    """A double bass in its case, leaning on a wall behind (z = 0). Somebody has used it badly: seven small round holes in a row."""
    p = [(-.2, 0), (.2, 0), (.34, .1), (.37, .32), (.33, .52), (.22, .68), (.24, .86), (.25, 1.0), (.18, 1.16), (.1, 1.24), (.085, 1.72), (.1, 1.8), (.06, 1.9)]
    p = p+[(-x, y) for x, y in p[:1:-1]]
    with k.at(0, 0, .5, 4, -13):
        k.plate(p, [], 0, .3, (C, rgb(44, 42, 46)), back=True, edge=True)
        k.line([(x, y, .302) for x, y in p+p[:1]], .012, ink(24, 22, 22), .004, up=UP)
        for i in range(7):
            k.ngon(disc(-.21+.07*i, .43+.028*i, .018, 8), .3008, ink(110, 100, 92))
            k.ngon(disc(-.21+.07*i, .43+.028*i, .012, 8), .3015, ink(6, 6, 6))
        k.tube([(.26, .5, .3), (.34, .55, .33), (.33, .75, .33), (.25, .8, .3)], .014, ink(24, 22, 22), 6)
    with k.at(.62, 0, .3, -24, -12):                         # and a very small guitar's case
        q = [(-.09, 0), (.09, 0), (.11, .08), (.075, .2), (.085, .3), (.035, .36), (.035, .56), (-.035, .56), (-.035, .36), (-.085, .3), (-.075, .2), (-.11, .08)]
        k.plate(q, [], 0, .09, ink(70, 44, 32), back=True, edge=True)


def barred_door(k):
    """A pair of church doors in a wall (z = 0), iron rings for handles, a processional cross pushed through them; something white on the step."""
    o = ('boards', rgb(120, 84, 58))
    k.box(-.95, -.4, 0, .95, .12, .7, SAND, 'b')
    k.plate([(-1., 0), (1., 0), (1., 2.1), (.72, 2.55), (.36, 2.85), (0, 2.98), (-.36, 2.85), (-.72, 2.55), (-1., 2.1)], [], .0, .06, SAND, edge=True)
    k.plate([(-.82, .12), (.82, .12), (.82, 2.05), (.58, 2.42), (.3, 2.66), (0, 2.76), (-.3, 2.66), (-.58, 2.42), (-.82, 2.05)], [], .06, .1, o, edge=True)
    k.box(-.008, .12, .1, .008, 2.75, .104, ink(26, 18, 14), 'b')
    t = np.linspace(0, TAU, 13)
    for s in (-1, 1):
        for y in (.5, 1.75):
            k.box(min(s*.12, s*.8), y, .1, max(s*.12, s*.8), y+.05, .112, IRON, 'b')
        k.tube([(s*.13+.06*math.cos(a), 1.15+.06*math.sin(a), .14) for a in t], .011, IRON, 5, closed=True)
        k.box(s*.13-.02, 1.19, .1, s*.13+.02, 1.23, .15, IRON, 'b')
    with k.at(0, 1.13, .165, 0, 0, 87):                      # the cross lies across both rings
        k.box(-.022, -.95, -.01, .022, .62, .012, 'gilt')
        k.box(-.24, .22, -.01, .24, .27, .012, 'gilt')
        for x, y in ((-.24, .245), (.24, .245), (0, .62)):
            k.box(x-.035, y-.035, -.012, x+.035, y+.035, .014, 'gilt')
    x = np.linspace(-.5, .55, 15 if k.fine else 6)
    k.sheet(np.array([np.stack([x, .125+.035*np.abs(np.sin(x*9+z*7)), np.full(len(x), z)+.05*np.sin(x*5)], 1) for z in (.36, .48, .6, .69)]), (C, WHITE), two=True)


def knothole(k):
    """For the trunk of a thick tree (its bark at z = 0): a hole at a child's height, and what somebody keeps putting in it."""
    a = np.linspace(0, TAU, 17 if k.fine else 9)
    q = 1+.12*np.sin(a*3)
    rows = [(.17, .19, -.09), (.14, .165, .035), (.105, .125, .05), (.09, .11, .02), (.085, .1, .005)]
    k.sheet(np.array([np.stack([w*q*np.cos(a), h*q*np.sin(a), np.full(len(a), z)], 1) for w, h, z in rows]), 'bark', flip=True, along=True)
    k.poly([(.095*q_*math.cos(b), .11*q_*math.sin(b), .004) for q_, b in zip(q[:-1], a[:-1])], ink(16, 12, 10))
    k.box(-.075, -.095, .0, .075, -.075, .05, 'bark')
    soap = ink(236, 226, 206)
    for s in (-1, 1):                                       # two dolls carved in soap
        with k.at(s*.028, -.075, .024, s*8):
            k.lathe([(.012, 0), (.011, .03), (.006, .036), (.0085, .046), (.004, .056), (0, .057)], 8, soap)
            if s < 0:
                k.lathe([(.017, 0), (.011, .024)], 8, soap, cap=False)
    with k.at(.055, -.074, .034, 30):
        k.lathe([(.014, 0), (.015, .003), (.013, .006), (0, .0065)], 12, 'gilt')
        k.line([(-.01, .004, .01), (-.03, .004, .018), (-.05, .004, .01)], .002, 'gilt')
    for x, z, m in ((-.055, .035, ink(60, 120, 150)), (-.045, .043, ink(170, 60, 50))):
        k.lathe([(1e-5, 0), (.006, .003), (.0075, .0075), (.006, .012), (1e-5, .015)], 8, m, (x, -.075, z), cap=False)


def sill_breakfast(k):
    """On the stone sill of a jeweller's window (z = 0 the shop front), .5 m up."""
    k.box(-.35, -.07, .0, .65, 0, .24, SAND, 'b', bevel=.01)
    for x in (-.25, .55):
        k.box(x-.05, -.3, .0, x+.05, -.07, .16, SAND, 'b')
    with k.at(-.1, 0, .13):
        cup(k, ink(236, 234, 226), paper=True)
    with k.at(.1, 0, .13, 30):
        k.poly([(-.08, .002, -.07), (-.08, .002, .07), (.09, .002, .08), (.08, .002, -.07)], ink(196, 170, 130))
        k.tube([(-.05, .018, .02), (-.02, .022, -.015), (.025, .022, -.012), (.045, .016, .02)], [.008, .02, .019, .01], ink(196, 134, 66), 7)
    with k.at(.36, .006, .12, -80):
        glove(k, ink(238, 236, 228))


def toy_sheet(k):
    """A wind-up monkey on its back on the pavement, tucked up in a newspaper."""
    fur, face = (C, rgb(96, 62, 42)), ink(214, 170, 136)
    with k.at(0, .04, .0):
        loft(k, [(0, 0, -.09, .03, .03), (0, .005, -.04, .042, .038), (0, .005, .02, .038, .035), (0, .0, .05, .02, .02)], (C, rgb(170, 40, 40)), 9)
        loft(k, [(0, .0, .05, .02, .02), (0, .008, .075, .037, .034), (0, .008, .11, .034, .032), (0, .004, .135, .012, .012)], fur, 10)
        k.lathe([(.024, .032), (.018, .044), (0, .047)], 9, face, (0, 0, .092))
        for s in (-1, 1):
            k.lathe([(.013, -.004), (.013, .004), (0, .005)], 7, face, (s*.04, .008, .095))
            k.tube([(s*.035, .01, .02), (s*.075, .03, .0), (s*.05, .06, -.01)], [.012, .010, .008], fur, 5)
            with k.at(s*.05, .066, -.012, 0, s*8):
                k.lathe([(.028, 0), (.02, .004), (.006, .01), (0, .011)], 10, 'gilt')
    x = np.linspace(-.17, .17, 9 if k.fine else 4)
    g = np.array([np.stack([x, .008+.085*np.exp(-(x/.075)**2)*f+.004*np.sin(x*50), np.full(len(x), z)], 1) for z, f in ((-.26, .2), (-.16, .8), (-.07, 1.), (.0, .95))])
    k.sheet(g, ink(224, 220, 206), two=True)


def doll(k):
    """Rag doll with a worn seam; the corner of a banknote looks out of it."""
    dress, skin = (C, rgb(120, 146, 170)), (C, rgb(232, 206, 176))
    with k.at(0, .035, 0):
        k.poly([(-.075, .015, -.1), (-.03, .02, .06), (.03, .02, .06), (.075, .015, -.1)], dress)
        loft(k, [(0, 0, -.1, .07, .02), (0, 0, .0, .045, .028), (0, 0, .06, .03, .022)], dress, 9)
        loft(k, [(0, 0, .06, .012, .012), (0, .003, .085, .034, .03), (0, .003, .12, .034, .03), (0, 0, .145, .012, .012)], skin, 10)
        for s in (-1, 1):
            k.tube([(s*.035, 0, .045), (s*.08, -.01, .01), (s*.1, -.015, -.03)], [.012, .010, .010], skin, 5)
            k.tube([(s*.03, 0, -.1), (s*.034, -.012, -.17), (s*.04, -.014, -.215)], [.014, .012, .011], skin, 5)
            k.box(s*.012-.003, .032, .104, s*.012+.003, .036, .11, ink(30, 30, 40))
            for i in range(3):
                k.tube([(s*(.01+.012*i), .02, .14), (s*(.04+.006*i), .012, .12), (s*.045, -.01, .07)], .005, (C, rgb(190, 140, 60)), 4)
        with k.at(.01, .03, -.03, 20, 8):
            k.box(-.02, 0, -.012, .02, .0015, .02, ink(150, 176, 146))


def drum(k):
    drumkit(k)
    r = Random(3)
    for i in range(9 if k.fine else 3):                      # what sang too high
        x, z, s = r.uniform(-.5, .5), r.uniform(-.35, .4), r.uniform(.015, .04)
        if abs(x) > .17 or abs(z) > .17:
            k.poly([(x, .004, z), (x+s*.3, .006, z+s), (x+s, .003, z+s*.4)], ink(206, 220, 218))


def chalk_door(k):
    """Outlined on a brick wall (z = 0) by a child: low, arched, a round handle. The stub lies below."""
    m = ink(236, 236, 230)
    t = np.linspace(0, math.pi, 9)
    p = [(-.34, .02), (-.33, .5), (-.335, .92)]+[(-.33*math.cos(a), .92+.3*math.sin(a)) for a in t[1:-1]]+[(.335, .92), (.33, .45), (.345, .02)]
    for d in (0, .012):
        k.line([(x+d*math.sin(i*2.1), y+d, .004) for i, (x, y) in enumerate(p)], .016, m, .002, up=UP)
    k.line([(.22+.03*math.cos(a), .58+.03*math.sin(a), .004) for a in np.linspace(0, TAU, 9)], .01, m, .002, up=UP)
    k.line([(-.35, .02, .004), (.0, .025, .004), (.35, .015, .004)], .014, m, .002, up=UP)
    k.tube([(.1, .008, .16), (.15, .008, .2)], .008, m, 6)


def soldiers(k):
    """Green plastic, two inches high: a file of nine, an officer ahead, a parachute that missed."""
    m = ink(62, 92, 48)
    for i in range(9):
        with k.at(.02*math.sin(i*2.), 0, .5-.13*i, 6*math.sin(i*3.)):
            k.lathe([(.016, 0), (.014, .003)], 8 if k.fine else 5, m)
            s = .006 if i % 2 else -.006
            for q in (-1, 1):
                k.tube([(q*.005, .003, q*s), (q*.005, .015, q*s*.4), (q*.003, .026, 0)], [.0035, .004, .0045], m, 4)
            k.tube([(0, .025, 0), (0, .036, .001), (0, .042, .001)], [.006, .008, .004], m, 5)
            k.lathe([(.0045, .042), (.0055, .046), (.0065, .049), (.0045, .054), (0, .055)], 7, m, (0, 0, .002))
            if i:
                k.bars([(-.007, .03, .008)], [(.012, .036, .012)] if i % 3 else [(.0, .018, .03)], .003, m)
            else:
                k.tube([(.007, .037, 0), (.016, .045, .006), (.018, .056, .01)], .003, m, 4)
    t = np.linspace(0, TAU, 11)
    k.sheet(np.array([np.stack([.3+r*np.cos(t), y+.01*np.sin(t*5), -.2+r*np.sin(t)], 1) for r, y in ((.12, .006), (.07, .03), (.001, .02))]), (C, rgb(190, 60, 50)), two=True)


def rug_ball(k):
    """Put out for the dustmen: a rug that must have held a room together, rolled; a ball with three holes; a carton."""
    n = 18 if k.fine else 8
    with k.at(0, .12, 0, 8, 0, 90):
        for y0, y1, c in ((-.9, -.84, (206, 186, 140)), (-.84, -.7, (110, 26, 30)), (-.7, -.64, (30, 40, 70)), (-.64, .64, (150, 40, 38)), (.64, .7, (30, 40, 70)), (.7, .84, (110, 26, 30)), (.84, .9, (206, 186, 140))):
            k.lathe([(.12, y0), (.12, y1)], n, (C, rgb(*c)), cap=False)
        for i in range(8 if k.fine else 0):
            for q in range(5):
                with k.at(0, -.56+.16*i, 0, math.degrees(q*1.26+.3*(i % 2))):
                    k.poly([(-.024, 0, .1206), (0, -.05, .1206), (.024, 0, .1206), (0, .05, .1206)], (C, (rgb(206, 176, 110), rgb(40, 56, 90))[i % 2]))
        t = np.linspace(0, 6*math.pi, 60 if k.fine else 16)
        k.line([(.12*(1-u/(6.6*math.pi))*math.cos(u), .901, .12*(1-u/(6.6*math.pi))*math.sin(u)) for u in t], .012, (C, rgb(96, 60, 46)), .006)
        k.lathe([(.12, .9), (0, .9005)], n, (C, rgb(170, 130, 96)), cap=False)
    with k.at(.35, 0, .42, 30):
        ball(k, .108, ink(40, 54, 96), 18)
        with k.at(0, .108, 0, 0, 28):
            for x, z in ((-.016, .0), (.016, 0), (0, .034)):
                k.lathe([(.0105, .1045), (.0105, .1062), (0, .1063)], 8, ink(8, 8, 10), (x, 0, z))
    with k.at(-.4, 0, .38, -20):
        carton(k, ink(60, 110, 170))
    with k.at(.72, 0, .2, 70):
        tumbler(k, .09, .038, (ink(196, 160, 126), .6), ink(214, 222, 220))


def carton(k, m):
    """Milk."""
    k.box(-.035, 0, -.035, .035, .15, .035, ink(240, 240, 236))
    k.box(-.0355, .04, -.0355, .0355, .08, .0355, m, 'ud')
    for s in (1, -1):
        k.poly([(-.035, .15, s*.035), (.035, .15, s*.035), (.035, .2, 0), (-.035, .2, 0)][::s], ink(240, 240, 236))
        k.poly([(s*.035, .15, .035), (s*.035, .15, -.035), (s*.035, .2, 0)][::s], ink(240, 240, 236))


def black_cat(k):
    cat(k, ink(20, 19, 21), 'wash', 18, ink(176, 190, 70))


def bent_spoon(k):
    loft(k, [(0, .006, -.018, .004, .0015), (0, .0055, -.004, .012, .0025), (0, .006, .012, .008, .002), (0, .007, .022, .002, .0015)], 'chrome', 8)
    k.line([(0, .007, .02), (0, .008, .05), (.012, .034, .062), (.02, .054, .05), (.022, .059, .02), (.016, .054, -.01)], .0045, 'chrome', .0015)


def bag(k):
    """A thin white carrier, half full of wind."""
    a = np.linspace(0, TAU, 13 if k.fine else 7)
    q = np.random.default_rng(3)
    rows = []
    for y, r in ((-.17, .02), (-.15, .09), (-.05, .14), (.06, .13), (.15, .1), (.2, .085)):
        w = r*(1+.16*q.standard_normal(len(a)))
        w[-1] = w[0]
        rows.append(np.stack([w*np.cos(a), np.full(len(a), y)+.012*np.sin(a*3), .72*w*np.sin(a)], 1))
    m = (C, rgb(244, 244, 242))
    k.sheet(np.array(rows), m, two=True, along=True)
    for s in (-1, 1):
        k.tube([(-.05, .19, s*.055), (-.04, .3, s*.045), (.04, .3, s*.045), (.05, .19, s*.055)], .008, m, 4)


def soap(k):
    """A wire tray of it, and a big glass jar of something white in flakes."""
    k.box(-.3, 0, -.2, .3, .02, .2, 'alu')
    for i in range(5):
        for j in range(3):
            for l in range(2):
                if (i, j, l) not in ((4, 2, 1), (3, 2, 1), (0, 0, 1)):
                    k.box(-.28+.115*i, .02+.034*l, -.18+.125*j, -.185+.115*i, .05+.034*l, -.075+.125*j, ink(222, 142+6*((i+j) % 2), 150), bevel=.006)
    n = 14 if k.fine else 7
    k.lathe([(.1, 0), (.11, .02), (.11, .24), (.08, .28), (.08, .3)], n, ink(196, 208, 204), (.52, 0, .02), cap=False)
    k.lathe([(.086, .3), (.086, .33), (0, .331)], n, ink(40, 40, 44), (.52, 0, .02))


def gnome(k):
    """Two feet of painted concrete, red cap, a white beard, a small case: on his way somewhere."""
    skin, green, cap = ink(222, 170, 140), ink(56, 96, 66), ink(190, 36, 30)
    n = 14 if k.fine else 7
    for s in (-1, 1):
        k.box(min(s*.02, s*.095), 0, -.05, max(s*.02, s*.095), .05, .1, ink(60, 44, 34), bevel=.015)
        k.tube([(s*.05, .04, 0), (s*.05, .16, 0)], .042, ink(70, 74, 96), 8)
    k.lathe([(.1, .13), (.125, .2), (.115, .3), (.07, .36), (.05, .38)], n, green, cap=False)
    k.lathe([(.126, .2), (.125, .225)], n, ink(40, 30, 24), cap=False)
    k.box(-.02, .195, .112, .02, .23, .133, 'gilt')
    k.lathe([(1e-5, .33), (.06, .36), (.072, .41), (.06, .46), (1e-5, .49)], n, skin, cap=False)
    loft(k, [(0, .415, .02, .066, .04), (0, .36, .075, .06, .055), (0, .3, .1, .035, .045), (0, .26, .105, .01, .015)], ink(236, 234, 226), 10)
    k.lathe([(1e-5, 0), (.014, .008), (.014, .018), (1e-5, .026)], 8, ink(214, 120, 104), (0, .4, .077), cap=False)
    k.tube([(0, .43, 0), (0, .5, -.005), (0, .58, -.02), (.01, .65, -.05)], [.077, .064, .036, .008], cap, n)
    for s in (-1, 1):
        k.box(s*.025-.006, .424, .062, s*.025+.006, .436, .072, ink(30, 30, 34))
    k.tube([(-.1, .3, 0), (-.16, .23, .03), (-.17, .17, .05)], [.034, .03, .024], green, 7)
    k.tube([(.1, .3, 0), (.17, .3, .06), (.13, .37, .1)], [.034, .03, .024], green, 7)
    with k.at(-.175, 0, .06, 84):
        case(k, .17, .12, .05, ink(150, 104, 60), corners=False)


def plant_lawn(k):
    """Planted out where no plant is wanted: its pot on its side, a carton."""
    k.slab([(.17*math.cos(a), .15*math.sin(a)) for a in np.linspace(0, TAU, 11)[:-1]], .012, 'soil')
    potted(k, .1, .5, seed=5, pot=False)
    with k.at(.42, .1, .08, 30, 88):
        k.lathe([(.07, 0), (.092, .12), (.1, .12), (.1, .15), (.088, .15), (.066, .01), (0, .011)], 12 if k.fine else 6, 'tiles', cap=False)
    with k.at(-.36, 0, .12, 18):
        carton(k, ink(190, 40, 36))


def shoe_wire(k, long=9., high=5.2):
    """Two posts and a wire over a lane, x along it; pairs of shoes thrown over it by everybody who meant to stay."""
    for s in (-1, 1):
        k.tube([(s*long/2, -.4, 0), (s*long/2, high+.3, 0)], .07, ('bark', rgb(190, 170, 150)), 7)
    x = np.linspace(-long/2, long/2, 25 if k.fine else 9)
    k.line(np.c_[x, high-.45*(1-(2*x/long)**2), 0*x], .012, IRON)
    r = Random(6)
    kinds = [('man', ink(40, 30, 26)), ('trainer', ink(226, 222, 212)), ('heel', ink(150, 40, 50)), ('boot', ink(80, 54, 36)), ('ballet', ink(222, 176, 170)), ('man', ink(120, 74, 44)), ('trainer', ink(70, 90, 140))]
    for i in range(9):
        u = -long/2+.9+(long-1.8)*(i+r.uniform(-.25, .25))/8
        v = high-.45*(1-(2*u/long)**2)
        size = r.choice((.7, 1., 1.05))
        for s in (-1, 1):
            l = r.uniform(.16, .34)
            k.line([(u, v, 0), (u+.02*s, v-l, .03*s)], .005, ink(220, 216, 204))
            near, k.fine = k.fine, False                    # high up: the plain sort will do
            with k.at(u+.02*s, v-l-.02, .03*s, r.uniform(0, 360), 78+r.uniform(-10, 10)), k.at(0, -.05, .08):
                shoe(k, *kinds[i % 7], size)
            k.fine = near


def records(k):
    """A garden fence with long-playing records stuck in it edge on, some on the grass, a bat with a red end against the post."""
    planks(k, 3.6, 1.35, 24 if k.fine else 6, crooked=.05)
    for y in (.3, 1.0):
        k.box(-1.8, y, -.05, 1.8, y+.08, 0, TIMBER)
    for x in (-1.8, 0, 1.8):
        k.box(x-.05, -.4, -.14, x+.05, 1.45, -.05, TIMBER)
    vinyl, n = ink(14, 14, 16), 24 if k.fine else 10
    lab = [ink(200, 50, 40), ink(40, 90, 150), ink(230, 180, 50), ink(230, 226, 214)]
    r = Random(3)

    def record(m):
        k.lathe([(0, -.001), (.15, -.001), (.15, .001), (0, .0012)], n, vinyl, cap=False)
        k.lathe([(.05, .0014), (0, .0016)], 12, m, cap=False)
    for i, (x, y) in enumerate(((-1.35, .72), (-.7, 1.05), (-.2, .55), (.5, .9), (1.2, .6))):
        with k.at(x, y, .1, r.uniform(-25, 25), 0, r.uniform(-70, 70)):
            record(lab[i % 4])
    for i, (x, z) in enumerate(((-.9, .8), (.2, 1.1), (1.1, .7))):
        with k.at(x, .09, z, r.uniform(0, 90), 72):
            record(lab[(i+1) % 4])
    with k.at(1.62, 0, .16, 10, -8):
        k.box(-.054, 0, -.02, .054, .56, .025, (W, rgb(230, 200, 150)), bevel=.01)
        k.box(-.0545, 0, -.0205, .0545, .16, .0255, ink(170, 40, 36), bevel=.01)
        k.tube([(0, .55, 0), (0, .86, 0)], .017, ink(40, 44, 60), 7)


def broken_fence(k, bays=6):
    """Garden after garden, the same panels between concrete posts; x along it. The third has gone through the middle."""
    w = 1.8
    for i in range(bays+1):
        x = (i-bays/2)*w
        k.box(x-.05, -.4, -.05, x+.05, 1.55, .05, 'concrete')
    n = 11 if k.fine else 3
    for i in range(bays):
        x0, x1 = (i-bays/2)*w+.06, (i+1-bays/2)*w-.06
        for j in range(n):
            y0, y1 = .08+1.36*j/n, .08+1.36*(j+1)/n+.02
            if i == 2 and (.12 < y0 < 1.22 or not k.fine):
                a, b = .34+.10*math.sin(j*2.7), .36+.12*math.sin(j*1.9+1)
                k.box(x0, y0, -.012, x0+a, y1, .012, TIMBER)
                k.box(x1-b, y0, -.012, x1, y1, .012, TIMBER)
            else:
                k.box(x0, y0, -.012+.006*(j % 2), x1, y1, .012+.006*(j % 2), TIMBER)
        k.box(x0, 1.46, -.03, x1, 1.5, .03, TIMBER)
    r = Random(8)
    for i in range(10 if k.fine else 3):
        with k.at((2.5-bays/2)*w+r.uniform(-.7, .7), .01, r.uniform(.2, 1.1), r.uniform(0, 180)):
            k.box(-.22*r.uniform(.5, 1), 0, -.06, .22, .018, .06, TIMBER)


def case_jar(k):
    """Small and well travelled; a jar of something orange and a label with nothing on it one could read from here."""
    case(k, .4, .27, .13, ink(120, 78, 44), ink(70, 44, 26))
    n = 12 if k.fine else 6
    k.lathe([(.036, 0), (.04, .006), (.04, .075), (.032, .085)], n, ink(206, 104, 24), (.32, 0, .05), cap=False)
    k.lathe([(.035, .085), (.035, .1), (0, .101)], n, ink(226, 220, 200), (.32, 0, .05))
    k.box(.296, .022, .086, .344, .062, .091, ink(238, 232, 214), 'b')
    k.line([(-.05, .3, .0), (-.09, .24, .075), (-.1, .2, .08)], .003, (C, rgb(206, 190, 150)))
    with k.at(-.1, .2, .082, 0, 6, 14):
        k.poly([(-.02, -.07, 0), (.02, -.07, 0), (.02, 0, 0), (-.02, 0, .0)], ink(214, 190, 140))


def letter_table(k):
    """Folding table, two chairs, a stack of paper, envelopes in a shoe box: letters written here."""
    table(k, .8, .5, .72, (W, rgb(150, 120, 90)), DEAL)
    with k.at(-.05, 0, -.55):
        chair(k, DARK, 'fold')
    with k.at(.1, 0, .62, 185):
        chair(k, DEAL)
    for i in range(3):
        with k.at(-.1+.01*i, .72+.003*i, -.02, 4*i-4):
            paper(k, .19, .26, ink(240, 238, 228), .003)
    with k.at(.24, .72, .02, 8):
        k.box(-.08, 0, -.14, .08, .09, .14, ink(176, 146, 110), 'u')
        r = Random(2)
        for i in range(12 if k.fine else 4):
            with k.at(0, .02, -.12+.02*i, 0, r.uniform(-10, 10)):
                k.box(-.07, 0, -.001, .07, .095, .001, ink(*((238, 236, 226), (214, 222, 232), (236, 216, 190))[i % 3]))
    k.tube([(-.05, .735, .05), (.06, .735, .09)], .004, ink(30, 50, 120), 5)
    with k.at(-.31, .72, .1):
        cup(k, ink(236, 236, 230), saucer=False)


def flannel(k):
    """A stick with a red petticoat's worth of flannel nailed to it."""
    k.tube([(0, -.2, 0), (.03, 1.45, .0)], .016, ('bark', rgb(200, 180, 150)), 6)
    x = np.linspace(0, .52, 9 if k.fine else 4)
    k.sheet(np.array([np.stack([.03+x, y-.10*x+.02*np.sin(x*14+y*3), .045*np.sin(x*11+y*2)*x/.5], 1) for y in (1.42, 1.2, .98)]), (C, rgb(178, 30, 30)), two=True)


def umbrella_stand(k):
    """A shop's rack: open ones above in the colours of sugared almonds, furled ones below."""
    k.box(-.8, 0, -.2, .8, .5, .2, (W, rgb(236, 220, 226)), 'u', bevel=.01)
    tones = [rgb(238, 130, 160), rgb(250, 214, 110), rgb(130, 200, 190), rgb(236, 120, 90), rgb(160, 150, 210), rgb(120, 170, 220), rgb(250, 236, 210)]
    for i in range(8):
        with k.at(-.7+.2*i, .98, .09*(1 if i % 2 else -1), 40*i, 180+5*math.sin(i*2), 6*math.sin(i)):
            umbrella(k, (C, tones[i % 7]), False)
    white = (G, WHITE)
    for x in (-.78, .78):
        k.tube([(x, 0, -.18), (x, 2.05, -.18)], .02, white, 6)
    k.tube([(-.78, 2.05, -.18), (.78, 2.05, -.18)], .02, white, 6)
    for i, (x, y, z) in enumerate(((-.62, 1.25, .1), (.0, 1.42, .05), (.64, 1.22, .12))):
        with k.at(x, y, z-.15, 0, 52, 8*(i-1)):
            umbrella(k, (C, tones[i*2]), True, r=.44)


def scooter(k):
    """A motor scooter of the sixties, leaning on its stand, with a fan of mirrors and a row of lamps; a fox's brush on an aerial. Its nose to z."""
    m, dark, n = ink(196, 190, 170), ink(28, 28, 30), 16 if k.fine else 8
    for z in (-.55, .62):
        for t in (90, 270):
            with k.at(0, .21, z, t, 90):
                k.lathe([(.21, 0), (.205, .035), (.13, .045), (.12, .03), (0, .031)], n, dark, cap=False)
                k.lathe([(.11, .032), (.03, .05), (0, .051)], n, 'alu', cap=False)
    loft(k, [(0, .5, -.95, .03, .05), (0, .52, -.85, .15, .17), (0, .5, -.6, .22, .22), (0, .48, -.35, .2, .2), (0, .42, -.18, .10, .13)], m, 16)      # the tail
    k.box(-.19, .19, -.3, .19, .235, .38, m, bevel=.012)     # the floor
    x = np.linspace(-1, 1, 9 if k.fine else 5)
    k.sheet(np.array([np.stack([w*x, np.full(len(x), y), z-.10*np.abs(x)**2], 1) for y, z, w in ((.2, .40, .18), (.5, .44, .25), (.85, .40, .2), (.98, .36, .09))]), m, two=True)       # the shield
    loft(k, [(0, .36, .38, .03, .06), (0, .38, .5, .09, .1), (0, .36, .68, .10, .1), (0, .3, .82, .05, .06)], m, 12)       # the front mudguard
    k.tube([(0, .25, .62), (0, 1.0, .36)], .035, m, 8)
    loft(k, [(0, .72, -.75, .07, .02), (0, .75, -.6, .13, .05), (0, .74, -.3, .13, .05), (0, .72, -.12, .05, .03)], ink(110, 30, 34), 12)      # the seat
    k.tube([(-.33, 1.04, .3), (-.12, 1.05, .37), (.12, 1.05, .37), (.33, 1.04, .3)], .017, 'chrome', 7)
    for s in (-1, 1):
        k.tube([(s*.25, 1.04, .325), (s*.37, 1.04, .285)], .022, dark, 7)
        k.box(s*.21-.02, .3, -.75, s*.21+.02, .42, -.4, 'chrome')
    with k.at(0, 1.03, .36):
        k.tube([(-.34, -.28, .14), (.34, -.28, .14)], .011, 'chrome', 6)
        k.tube([(-.3, .02, .1), (0, .1, .1), (.3, .02, .1)], .011, 'chrome', 6)
        for i in range(14):                                 # fourteen mirrors
            s, j = (1 if i % 2 else -1), i//2
            root = np.array([s*.12, .0, .06])
            tip = np.array([s*(.16+.055*j+.12*math.cos(.2+.2*j)), .12+.33*math.sin(.5+j*.32), .1+.02*(j % 3)])
            k.line([root, (root+tip)/2+(s*.03, .02, 0), tip], .009, 'chrome')
            q = .055 if j % 2 else .048
            with k.at(*tip, 0, 90):
                k.lathe([(q, -.006), (q, .008), (0, .014)], 8 if k.fine else 6, 'chrome', cap=False)
            with k.at(*tip, 180, 90):
                k.lathe([(q*.95, .006), (0, .0065)], 8 if k.fine else 6, 'glass', cap=False)
        for i in range(6):                                  # six lamps
            with k.at(-.26+.104*i, -.24, .17, 0, 90):
                k.lathe([(.03, -.05), (.048, 0), (.048, .02), (.04, .026)], 12 if k.fine else 6, 'chrome', cap=False)
                k.lathe([(.042, .024), (0, .034)], 12 if k.fine else 6, ink(240, 232, 190) if i % 3 else ink(220, 140, 40))
    with k.at(0, .97, .455, 0, 90):
        k.lathe([(.05, -.06), (.08, 0), (.08, .02)], n, 'chrome', cap=False)
        k.lathe([(.075, .018), (0, .035)], n, ink(236, 236, 226))
    k.tube([(.05, .6, -.9), (.06, 1.4, -1.0), (.12, 2.15, -1.25)], .005, 'steel', 4)
    k.tube([(.12, 2.1, -1.25), (.16, 1.95, -1.3), (.17, 1.75, -1.3)], [.02, .045, .01], (C, rgb(170, 96, 50)), 7)
    k.bars([(.1, .2, -.05)], [(.24, .0, .02)], .02, 'steel')


def shells(k):
    """For the roof of a phone box and the stones beside its door; the box stands at the origin."""
    t = np.linspace(0, 5*math.pi, 22 if k.fine else 10)

    def whelk(x, y, z, a, s, m):
        with k.at(x, y+s*.42, z, a, 62):
            k.tube([(s*(1-u/17)*.55*math.cos(u), s*(.35+1.2*u/16), s*(1-u/17)*.55*math.sin(u)) for u in t], [s*.42*(1-u/16.4)+.0005 for u in t], m, 6 if k.fine else 4)
    for x, z, s, a in ((-.62, .5, .06, 0), (-.52, .66, .042, 80), (.6, .62, .055, 200), (.72, .48, .035, 30), (-.74, .7, .035, 140)):
        whelk(x, 0, z, a, s, ink(226, 206, 180))
    with k.at(.5, .0, .82, 20):
        for i in range(5):
            a = i*1.2566
            k.tube([(.0, .012, 0), (.05*math.cos(a), .012, .05*math.sin(a)), (.11*math.cos(a), .006, .11*math.sin(a))], [.03, .02, .004], ink(214, 110, 60), 6)
    k.box(-.62, 0, .78, -.3, .02, .98, DEAL)                 # a tide table under a stone
    k.box(-.58, .02, .8, -.34, .022, .96, ink(238, 236, 226))


def bill_ladder(k):
    """Against a wall (z = 0): a bill half pasted, its corner hanging; a ladder, a bucket, a brush. To the left a chain with nothing locked to it."""
    k.poly([(-.15, 1.5, .012), (.85, 1.5, .012), (.85, 2.9, .012), (-.15, 2.9, .012)], 'poster', uv=[(3, 0), (4, 0), (4, 1), (3, 1)])
    p = [(.85, 1.05, .1), (.85, 1.5, .014), (.3, 1.5, .014), (.42, 1.2, .16)]
    k.poly(p, ink(226, 222, 208))
    k.poly(p[::-1], ink(232, 228, 214))
    with k.at(.55, 0, .82, 0, -15):
        ladder(k, 3.1)
    with k.at(1.12, 0, .5, 40):
        bucket(k, fill=ink(222, 214, 190))
        with k.at(.02, .06, 0, 0, -12, 14):
            k.bars([(0, 0, 0)], [(0, .75, 0)], .025, DEAL)
            k.box(-.09, .0, -.03, .09, .1, .03, ink(170, 140, 96))
    t = np.linspace(0, 1, 30 if k.fine else 9)
    chain(k, np.stack([-1.1+.02*np.sin(t*20), np.interp(t, (0, .4, .6, 1), (.85, .2, .03, .03)), .1+np.interp(t, (0, .5, 1), (0, .05, .4))], 1), .02)
    k.box(-1.14, .8, 0, -1.06, .92, .06, IRON, 'b')
    with k.at(-1.05, .02, .52, 30):
        k.box(-.03, 0, -.022, .03, .025, .022, 'gilt')


def sea_recorder(k):
    """Reels, a carrying handle; the microphone held out over the edge (z) on a stick; a postman's bag."""
    n = 18 if k.fine else 8
    k.box(-.21, 0, -.16, .21, .13, .16, ink(150, 150, 140), bevel=.012)
    k.box(-.19, .13, -.14, .19, .134, .14, ink(60, 62, 62))
    for s in (-1, 1):
        k.lathe([(.072, .142), (.072, .146), (.05, .146)], n, ink(120, 70, 40) if s < 0 else ink(200, 200, 196), (s*.09, 0, -.035), cap=False)
        k.lathe([(.05, .147), (0, .1475)], n, ink(214, 214, 206), (s*.09, 0, -.035), cap=False)
    k.boxes([(-.12+.05*i, .134, .08, -.085+.05*i, .148, .115) for i in range(5)], ink(226, 222, 206))
    k.tube([(-.21, .09, -.06), (-.27, .09, -.05), (-.27, .09, .05), (-.21, .09, .06)], .008, LEATHER, 5)
    k.bars([(.45, .02, -.2)], [(.42, .32, .85)], .025, ('bark', rgb(210, 190, 160)))
    k.tube([(.2, .05, .12), (.32, .01, .3), (.44, .1, .3), (.43, .28, .75)], .004, ink(20, 20, 20), 4)
    with k.at(.42, .33, .86, 0, 70):
        k.lathe([(.013, -.09), (.014, .02), (.024, .035), (.026, .06), (.016, .075), (0, .078)], 10, 'alu')
    hide, dark = ink(122, 80, 46), ink(104, 66, 38)
    with k.at(-.62, 0, .0, 24):
        k.box(-.2, 0, -.06, .2, .27, .06, hide, bevel=.025)
        k.box(-.202, .26, -.062, .202, .276, .066, dark)
        k.poly([(-.19, .1, .072), (.19, .1, .072), (.202, .276, .066), (-.202, .276, .066)], dark)
        k.tube([(-.2, .24, 0), (-.3, .1, .1), (-.1, .01, .22), (.2, .01, .2), (.3, .1, .08), (.2, .24, 0)], .012, dark, 5)


def rock_picnic(k):
    """In the lee of a boulder: a white cloth, a cake somebody cut in haste, four straw hats, gloves, a parasol, a watch that says twelve."""
    with k.at(.2, 0, -1.5):
        rock(k, 1.25, 1.9, 21)
    with k.at(-1.5, 0, -1.3):
        rock(k, .7, 1.1, 22)
    x = np.linspace(-.9, .9, 7)
    k.sheet(np.array([np.stack([x, .012+.012*np.abs(np.sin(x*4+z*3)), np.full(7, z)], 1) for z in (-.62, 0, .62)]), (C, WHITE))
    crumb, icing = ink(236, 214, 160), ink(246, 242, 236)
    with k.at(-.1, .02, -.1):
        plate(k, .15)
        a = np.linspace(.7, TAU, 15 if k.fine else 7)
        for y0, y1, m in ((.012, .05, crumb), (.05, .062, ink(200, 60, 70)), (.062, .1, crumb), (.1, .112, icing)):
            k.sheet(np.array([np.stack([.105*np.cos(a), np.full(len(a), y), .105*np.sin(a)], 1) for y in (y0, y1)]), m)
            for b in (a[0], a[-1]):
                p = [(0, y0, 0), (.105*math.cos(b), y0, .105*math.sin(b)), (.105*math.cos(b), y1, .105*math.sin(b)), (0, y1, 0)]
                k.poly(p, m)
                k.poly(p[::-1], m)
        k.slab([(0, 0)]+[(.105*math.cos(b), .105*math.sin(b)) for b in a], .112, icing)
    for i, (u, v, t) in enumerate(((.62, .3, 0), (.95, -.25, 24), (-.72, .42, 0), (.3, .85, 0))):
        with k.at(u, .02, v, 40*i, t):
            hat(k, 'straw', (W, rgb(236, 214, 160)), (C, (rgb(40, 60, 110), rgb(150, 40, 44), rgb(40, 40, 44), rgb(60, 100, 70))[i]))
    for x, z, t in ((-.45, .12, 50), (-.36, .2, 74)):
        with k.at(x, .024, z, t):
            glove(k)
    with k.at(.32, .03, .05, 15):                            # the watch
        n = 16 if k.fine else 8
        k.lathe([(.024, 0), (.026, .004), (.025, .008)], n, 'gilt', cap=False)
        k.lathe([(.024, .0082), (0, .0083)], n, MILK, cap=False)
        k.boxes([(-.001, .0086, -.018, .001, .009, .001), (-.0015, .0086, -.012, .0015, .009, .001)], ink(10, 10, 10))
        k.line([(0, .004, -.026), (.03, .004, -.05), (.02, .004, -.09), (.06, .004, -.11)], .002, 'gilt')
    with k.at(-1.05, .3, .1, 30, 62):
        umbrella(k, (C, rgb(240, 232, 214)), True, r=.42)


def tower_hose(k, down=42.):
    """From a pane that is gone, on the face of a tower (z = 0, y = 0 at the sill): a flat red hose, a brass end that swings short of the ground."""
    k.box(-1.15, 0, .02, 1.15, 2.6, .12, ink(10, 11, 13), 'b')
    r = Random(3)
    for i in range(12):                                     # teeth of glass round the edge
        s, y = (1 if i % 2 else -1), .1+2.3*r.random()
        k.poly([(s*1.15, y, .13), (s*(1.15-r.uniform(.1, .45)), y+.1, .13), (s*1.15, y+.3, .13)][::-s], 'glass', uv=[(-7, 0)]*3)
    q = np.linspace(0, 1, 26 if k.fine else 8)
    p = np.stack([.2+.10*np.sin(q*9), .12-down*q, .28+.16*np.sin(q*5)*q], 1)
    k.tube(np.concatenate([[(.1, .2, .0), (.15, .2, .2)], p]), .085, (C, rgb(170, 48, 40)), 6 if k.fine else 4)
    k.lathe([(.03, -.5), (.045, -.46), (.035, -.4), (.06, -.05), (.05, 0)], 8, 'gilt', tuple(p[-1]))


def paint_tins(k):
    """In a porch: two tins of paint on lengths of string from the lintel, marbles on the mat, an iron on the step. The wall is at z = 0."""
    white = (G, WHITE)
    k.box(-.75, 2.5, 0, .75, 2.58, .75, white, 'b')
    for s in (-1, 1):
        k.box(s*.7-.04, -.3, .62, s*.7+.04, 2.5, .7, white)
    n = 14 if k.fine else 7
    for x, y, a, m in ((-.22, 1.35, 9, ink(236, 236, 230)), (.26, 1.5, -13, ink(190, 60, 46))):
        with k.at(x, 2.5, .42, 20, a), k.at(0, y-2.5, 0):
            k.line([(0, 2.5-y, 0), (0, 0, 0)], .008, (C, rgb(214, 200, 160)))
            k.tube([(.085*math.cos(b), -.1+.09*math.sin(b), 0) for b in np.linspace(0, math.pi, 7)], .004, 'steel', 4)
            k.lathe([(.085, -.3), (.088, -.29), (.085, -.1), (.09, -.095), (.09, -.085), (0, -.084)], n, 'alu')
            k.lathe([(.0865, -.26), (.0865, -.14)], n, m, cap=False)
            k.tube([(.03, -.1, .083), (.032, -.2, .09), (.03, -.26, .088)], .008, m, 4)

    r = Random(1)
    for i in range(26 if k.fine else 8):
        c = ((60, 130, 170), (190, 60, 50), (226, 180, 60), (80, 150, 90), (226, 226, 220))[r.randrange(5)]
        k.lathe([(1e-5, 0), (.007, .003), (.009, .009), (.007, .015), (1e-5, .018)], 7 if k.fine else 4, ink(*c), (r.uniform(-.55, .55), 0, r.uniform(.78, 1.05)), cap=False)
    with k.at(.5, 0, .9, 24):
        p = [(-.05, -.1), (.05, -.1), (.05, .02), (0, .12), (-.05, .02)]
        k.sweep(p, [(0, 0), (-.006, .045)], 'chrome')
        k.slab(p, .044, 'chrome')
        k.tube([(0, .045, -.08), (0, .1, -.07), (0, .1, .04), (0, .05, .05)], .011, ink(30, 28, 28), 6)


def wheel_stools(k):
    """A potter's wheel with something tall that has folded up on it; two stools, one close behind the other."""
    k.box(-.36, 0, -.3, .36, .5, .3, TIMBER, 'ud')
    k.box(-.4, .5, -.34, .4, .54, .34, TIMBER)
    k.lathe([(.05, .54), (.05, .6), (.16, .6), (.16, .625), (0, .626)], 18 if k.fine else 9, 'steel', cap=False)
    clay = ('soil', rgb(255, 214, 190))
    a = np.linspace(0, TAU, 17 if k.fine else 9)
    rows = [(.085, .626, 0), (.09, .66, 0), (.07, .71, .01), (.055, .75, .035), (.06, .775, .075), (.075, .765, .12), (.07, .74, .15)]
    k.sheet(np.array([np.stack([r*np.cos(a), y-(.25*(i > 3))*r*np.sin(a), r*np.sin(a)+o], 1) for i, (r, y, o) in enumerate(rows)]), clay, two=True)
    k.lathe([(.05, .54), (.08, .59), (.07, .59), (.045, .55), (0, .551)], 12, ink(120, 140, 150), (.3, 0, .2), cap=False)
    for z in (.72, 1.06):
        b = np.arange(3)*2.094
        k.bars(np.c_[.16*np.cos(b), 0*b, z+.16*np.sin(b)], np.c_[.09*np.cos(b), 0*b+.44, z+.09*np.sin(b)], .032, OAK)
        k.lathe([(.16, .44), (.165, .47), (0, .475)], 14 if k.fine else 7, OAK, (0, 0, z), cap=False)
    with k.at(-.75, 0, -.1, 90):
        shelf(k, .9, 1.3, .3, 4)
        r = Random(5)
        for j in range(3):
            for i in range(4):
                k.lathe([(.03, .0), (.05, .05), (.04, .11), (.028, .13), (.036, .15)], 9 if k.fine else 5, (clay, ink(196, 186, 170), ink(120, 134, 140))[r.randrange(3)], (-.33+.22*i, .02+.427*j, 0), cap=False)


def bottle_bank(k):
    """A green iron igloo with round mouths; in one of them a bottle stuck half way."""
    m, n = (G, rgb(40, 96, 70)), 18 if k.fine else 9
    a = np.linspace(0, math.pi/2, 8 if k.fine else 4)
    k.lathe([(.62, -.1), (.66, .1), (.66, .75)]+[(.66*math.cos(b)**.75, .75+.72*math.sin(b)) for b in a[1:-1]]+[(.1, 1.47)], n, m)
    k.tube([(-.08, 1.46, 0), (-.06, 1.6, 0), (.06, 1.6, 0), (.08, 1.46, 0)], .02, 'steel', 6)
    for t in (90, 0, 180, 270):
        with k.at(0, 1.02, 0, t), k.at(0, 0, .6, 0, 78):
            k.lathe([(.12, -.02), (.12, .05), (.095, .05), (.095, .02), (0, .021)], 12 if k.fine else 7, ink(18, 20, 20), cap=False)
    with k.at(0, 1.05, .56, 0, 78), k.at(0, -.12, 0):
        bottle(k, .31, .038, ink(34, 66, 40), ink(226, 220, 200))
    for x, z, m in ((.75, .2, ink(196, 206, 200)), (-.8, .1, ink(84, 52, 24))):
        with k.at(x, 0, z):
            bottle(k, .28, .036, m)


def long_wall(k, n=6):
    """Dry stone, 12 m, chest high; x along it. One stone near its foot is black glass."""
    q = np.random.default_rng(7)
    L = n*2.
    for j in range(5):
        x = -L/2
        while x < L/2:
            w = q.uniform(.42, .85) if k.fine else 2.
            g = int(170+40*q.random())
            k.box(x+.01, -.3+.27*j, -.30+.025*j, min(x+w, L/2)-.01, -.04+.27*j, .30-.025*j, ('rustic', rgb(g, g, 168)), 'd' if j else '')
            x += w
    for x in np.arange(-L/2, L/2, .34 if k.fine else .8):     # a course on edge
        k.box(x+.01, 1.05, -.16, x+.32, 1.05+q.uniform(.18, .27), .16, ('rustic', rgb(190, 188, 178)))
    t = np.linspace(0, TAU, 8)                               # the odd one
    r0, r1 = .15+.03*np.sin(t*3), .11+.03*np.sin(t*2+1)
    r0[-1], r1[-1] = r0[0], r1[0]
    k.sheet(np.array([np.stack([1.2+r*np.cos(t), np.full(8, y), .34+.62*r*np.sin(t)], 1) for r, y in ((r0, .0), (r0*1.08, .1), (r1, .2), (r1*.01, .215))]), ink(10, 11, 13), along=True, smooth=False)


def tin_box(k):
    """An old lunch tin with an envelope under its lid."""
    k.box(-.11, 0, -.07, .11, .07, .07, ink(110, 60, 50), bevel=.01)
    with k.at(0, .072, -.07, 0, -7):
        k.box(-.113, 0, 0, .113, .02, .143, ink(120, 68, 56), bevel=.006)
    k.box(-.07, .068, .03, .07, .073, .09, ink(238, 232, 214))


def scraper(k):
    """For car windows, red, stuck upright by its handle."""
    m = ink(200, 26, 24)
    k.box(-.016, -.05, -.006, .016, .2, .006, m)
    p = [(-.016, .2), (.016, .2), (.05, .27), (-.05, .27)]
    k.poly([(x, y, .005) for x, y in p], m)
    k.poly([(x, y, -.005) for x, y in p[::-1]], m)
    k.box(-.05, .27, -.005, .05, .285, .005, ink(236, 236, 230))


def board_mop(k):
    """A school board on castors, drawings of dots and lines and two rows of signs on it; a caretaker's mop and bucket."""
    for s in (-1, 1):
        k.box(s*.85-.03, .06, -.03, s*.85+.03, 1.95, .03, OAK)
        k.box(s*.85-.03, .04, -.3, s*.85+.03, .1, .3, OAK)
        for z in (-.26, .26):
            k.lathe([(.03, 0), (.03, .04), (0, .041)], 7, ink(30, 30, 30), (s*.85, 0, z))
    k.box(-.82, .8, -.018, .82, 1.88, .018, OAK)
    k.box(-.77, .85, .018, .77, 1.83, .021, ink(38, 58, 50), 'b')
    k.box(-.77, .78, .018, .77, .8, .07, OAK)
    chalk = ink(228, 230, 222)

    def graph(cx, cy, s, dots, links):
        p = [(cx+x*s, cy+y*s) for x, y in dots]
        for a, b in links:
            k.line([(*p[a], .0216), (*p[b], .0216)], .006, chalk, .0006, up=UP)
        for x, y in p:
            k.ngon(disc(x, y, .012, 7), .0222, chalk)
    star = [(0, 0)]+[(.6*math.cos(a), .6*math.sin(a)) for a in np.arange(6)*math.pi/3]
    graph(-.6, 1.55, .2, [(0, 0), (.5, 0), (1, 0), (1.5, 0), (.5, .5), (1, -.5), (2, .35), (2, -.35)], ((0, 1), (1, 2), (2, 3), (1, 4), (2, 5), (3, 6), (3, 7)))
    graph(.1, 1.6, .2, star, tuple((0, i) for i in range(1, 7)))
    graph(.5, 1.6, .2, star[1:5], ((0, 1), (1, 2), (2, 3), (3, 0), (0, 2)))
    r = Random(5)
    for j in range(2):
        for i in range(13 if k.fine else 5):
            x, y = -.66+.1*i, 1.18-.16*j
            k.line([(x+.02*r.uniform(-1, 1)+.012*q, y+.03*r.uniform(-1, 1), .0216) for q in range(4)], .006, chalk, .0006, up=UP)
    with k.at(1.25, 0, .25, 20):
        bucket(k, .3, .16, ink(196, 160, 50), ink(120, 128, 124))
        with k.at(.02, .1, 0, 0, -10, 16):
            k.bars([(0, 0, 0)], [(0, 1.25, 0)], .024, DEAL)
            for i in range(9 if k.fine else 4):
                a = i*.7
                k.tube([(0, .12, 0), (.06*math.cos(a), .06, .06*math.sin(a)), (.08*math.cos(a), -.04, .08*math.sin(a))], .012, ink(206, 200, 184), 4)


def frogs(k):
    """Five of one sort or another."""
    for x, z, t, s, m in ((0, 0, 20, 1., ink(74, 104, 44)), (.6, .35, 200, 1.2, ink(104, 92, 50)), (-.55, .5, 95, .9, ink(60, 96, 50)), (.3, -.7, 310, 1.1, ink(84, 112, 56)), (-.8, -.45, 150, 1.3, ink(110, 100, 60))):
        with k.at(x, 0, z, t):
            frog(k, m, s)


def red_balloon(k):
    """The knot at the origin; its string hangs below."""
    balloon(k, (G, rgb(206, 26, 24)), .17, 0., 0.)
    k.tube([(.03*math.sin(u*5), -1.05*u, .02*math.sin(u*7)) for u in np.linspace(0, 1, 9 if k.fine else 3)], .0025 if k.fine else .004, ink(236, 236, 230), 3, cap=False)


def wedding_dress(k):
    """Empty, spread by the water, a veil that trails; about its own middle, lying forward along z."""
    m = (C, rgb(250, 248, 240))
    a = np.linspace(0, TAU, 21 if k.fine else 9)
    rows = [(.62, .1, -.95), (.55, .13, -.7), (.4, .14, -.35), (.2, .11, 0), (.15, .1, .1), (.2, .12, .32), (.12, .08, .42)]
    k.sheet(np.array([np.stack([w*np.cos(a)*(1+.10*np.sin(a*5)*(z < -.3)), h*np.sin(a)+.05*np.sin(z*5)+.05*np.sin(a*6)*(z < -.3), z+.05*np.sin(a*4)*(z < -.8)], 1) for w, h, z in rows]), m, two=True, along=True)
    for s in (-1, 1):
        k.tube([(s*.17, .02, .34), (s*.42, .08, .5), (s*.6, .02, .78)], [.06, .05, .055], m, 8 if k.fine else 5)
    x = np.linspace(-.3, .3, 9)
    k.sheet(np.array([np.stack([x*f, .16+.1*np.sin(z*4+x*6)+.1*(z < 0), np.full(9, z)], 1) for z, f in ((.5, .4), (.2, .8), (-.3, 1.2), (-.9, 1.5), (-1.4, 1.3))]), m, two=True)


def dock_organ(k):
    """A harmonium with seven brass pipes on the bed of a dock, weed on it, a diver's helmet beside it. Its stool stands ready."""
    m, n = (W, rgb(110, 92, 70)), 10 if k.fine else 5
    k.box(-.62, -.2, -.28, .62, .78, .1, m, bevel=.012)
    k.box(-.62, .78, -.28, .62, 1.35, -.05, m, bevel=.012)
    k.box(-.58, .7, .1, .58, .76, .3, m)
    k.box(-.55, .76, .12, .55, .775, .29, ink(214, 210, 180))
    k.boxes([(-.53+.048*i, .775, .12, -.508+.048*i, .785, .21) for i in range(22 if k.fine else 0) if i % 7 not in (2, 6)], ink(24, 24, 22), 'd')
    for i in range(7):
        h = .55+.4*(1-abs(i-3)/3.5)
        k.lathe([(.035, 1.35), (.055, 1.45), (.055, 1.35+h), (.045, 1.35+h)], n, ('copper', rgb(255, 226, 150)), (-.42+.14*i, 0, -.17), cap=False)
    k.lathe([(.2, 0), (.05, .05), (.05, .42), (.18, .46), (.18, .5), (0, .51)], 14 if k.fine else 7, m, (0, 0, .75))
    b = ('copper', rgb(255, 214, 150))
    with k.at(.95, .05, .35, -30, 12, 8):                    # the helmet
        k.lathe([(.23, 0), (.24, .06), (.17, .12), (.16, .16), (.19, .24), (.19, .34), (.14, .43), (.05, .47), (0, .475)], 20 if k.fine else 9, b, cap=False)
        for t in (0, 90, 270):
            with k.at(0, .29, 0, t), k.at(0, 0, .18, 0, 90):
                k.lathe([(.075, -.02), (.08, .02), (.06, .024), (.058, .01)], 14 if k.fine else 7, b, cap=False)
                k.lathe([(.058, .012), (0, .0125)], 10, ink(20, 30, 30))
    q = np.random.default_rng(2)
    for i in range(14 if k.fine else 5):
        x, z = q.uniform(-.7, .9), q.uniform(-.3, .3)
        y = .78 if abs(x) < .6 and z < .1 else 0
        k.tube([(x, y, z), (x+.05, y+.25, z+.03), (x+.12*q.normal(), y+.5, z+.1*q.normal())], [.012, .02, .004], ink(70, 96, 50), 4)


def rail_trolley(k):
    """A plate-layers' trolley on two lengths of rail in the grass, x along them; nobody has moved it for years."""
    for z in (-.72, .72):
        k.box(-3.2, -.05, z-.035, 3.2, .1, z+.035, 'rust')
    for x in np.arange(-3., 3.1, .75):
        k.box(x-.12, -.16, -1.2, x+.12, -.03, 1.2, TIMBER)
    for x in (-.6, .6):
        k.tube([(x, .33, -.8), (x, .33, .8)], .035, 'rust', 6)
        for z in (-.72, .72):
            for t in (0, 180):
                with k.at(x, .33, z, t, 90):
                    k.lathe([(.23, 0), (.23, .05), (0, .051)], 16 if k.fine else 8, 'rust')
    k.box(-1.05, .46, -.85, 1.05, .54, .85, 'planks')
    for z in (-.6, .5):
        k.box(-.95, .36, z, .95, .46, z+.1, TIMBER)
    k.box(.35, .54, -.3, .95, .8, .3, 'rust', bevel=.02)
    k.lathe([(.05, .8), (.05, 1.0), (.07, 1.0)], 8, 'rust', (.6, 0, .1), cap=False)
    for i in range(14):
        with k.at(-2.9+.45*i, -.02, .95*math.sin(i*2.2)):
            tuft(k, .25, .55, 12, ink(120, 128, 66), i+11)


def nut(k):
    """An iron nut with a yard of white gauze tied to it, where it fell."""
    n = [(.03*math.cos(a), .03*math.sin(a)) for a in np.arange(6)*math.pi/3]
    k.sweep(n, [(0, 0), (0, .022)], 'rust')
    k.slab(n, .022, 'rust')
    k.lathe([(.014, .0225), (0, .0226)], 8, ink(10, 10, 10), cap=False)
    t = np.linspace(0, 1, 13 if k.fine else 5)
    c = np.stack([.02+.5*t+.04*np.sin(t*9), .02+.012*np.abs(np.sin(t*14)), .16*np.sin(t*5)], 1)
    k.sheet(np.array([c-(0, 0, .022), c+(0, 0, .022)]), (C, WHITE), two=True)


def bent_clock(k):
    """A shop's clock on its bracket out from a wall (z = 0): a face to either side of the street, the long hand bent right down, a flat straw hat hooked on it."""
    m, w = (G, rgb(36, 40, 44)), ('lamp', rgb(255, 244, 214))
    k.bars([(0, .95, 0), (0, -.7, 0)], [(0, .95, 1.5), (0, .3, .7)], .07, m)
    k.box(-.08, -.9, 0, .08, 1.1, .05, m)
    R, n = .62, 30 if k.fine else 12
    with k.at(0, .1, 1.35):
        k.line([(0, .85, 0), (0, R+.05, 0)], .06, m)
        for t in (90, 270):
            with k.at(0, 0, 0, t):
                with k.at(0, 0, 0, 0, 90):
                    k.lathe([(R*1.02, 0), (R*1.08, .05), (R*1.08, .13), (R, .15), (R, .12)], n, m, cap=False)
                k.ngon(disc(0, 0, R, n), .12, w)
                for i in range(12):
                    s, c = math.sin(i*math.pi/6), math.cos(i*math.pi/6)
                    k.bars([(s*R*.76, c*R*.76, .128)], [(s*R*.93, c*R*.93, .128)], .05 if i % 3 == 0 else .025, m, .008, up=UP)
                k.bars([(0, 0, .14)], [(-.28, -.2, .14)], .05, m, .01, up=UP)      # the short hand
                if t == 90:                                  # the long one hangs out of the face
                    k.line([(0, 0, .15), (.2, .12, .2), (.36, .02, .34), (.4, -.28, .42)], .035, m, .01, up=UP)
                    with k.at(.4, -.42, .44, 20, 74, 10):
                        hat(k, 'straw', (W, rgb(236, 214, 160)), (C, rgb(30, 30, 34)))
                else:
                    k.bars([(0, 0, .14)], [(.42, .24, .14)], .035, m, .01, up=UP)
                k.box(-.035, -.035, .14, .035, .035, .16, m)


def frame_twice(k):
    """An empty gilt frame, man-high, on its feet; a stool, a hat and shoes before it and the same behind it."""
    for a in ((-.56, .1, -.04, -.46, 2.1, .04), (.46, .1, -.04, .56, 2.1, .04), (-.56, .1, -.04, .56, .2, .04), (-.56, 2., -.04, .56, 2.12, .04)):
        k.box(*a, 'gilt', bevel=.018)
    k.plate([(.3, 2.1), (.2, 2.26), (.08, 2.3), (0, 2.4), (-.08, 2.3), (-.2, 2.26), (-.3, 2.1)], [], -.03, .03, 'gilt', back=True, edge=True)
    for s in (-1, 1):
        k.box(s*.51-.05, 0, -.32, s*.51+.05, .1, .32, OAK, bevel=.01)
        with k.at(-.08, 0, s*.85, 0 if s > 0 else 180, scale=(1 if s > 0 else -1, 1, 1)):
            near, k.fine = k.fine, False
            chair(k, DARK, 'bent')
            k.fine = near
            with k.at(.01, .475, 0, 25):
                hat(k, 'bowler', (C, rgb(28, 28, 30)))
            with k.at(.33, 0, .05, 20):
                shoes(k, 'man', ink(26, 24, 24), .055, 6)


def hawk(k):
    """A small falcon on a fence post, its jesses hanging; a gauntlet and a lure at the foot."""
    k.box(-.06, -.4, -.06, .06, 1.25, .06, TIMBER)
    with k.at(0, 1.25, 0, 12):
        with k.at(0, 0, 0, 0, -38):
            crow(k, (C, rgb(158, 100, 60)), look=50, s=.85, beak=ink(70, 70, 76))
        for s in (-1, 1):
            k.line([(s*.02, .03, .02), (s*.05, -.03, .065), (s*.06, -.16, .07)], .006, LEATHER)
    with k.at(.2, 0, .16, 60, scale=1.15):
        glove(k, ink(150, 104, 62))
    k.tube([(-.16, .02, .12), (-.3, .015, .25), (-.15, .012, .4), (.05, .012, .36)], .005, (C, rgb(220, 206, 170)), 4)
    loft(k, [(-.16, .02, .07, .02, .015), (-.16, .025, .12, .035, .022), (-.16, .02, .17, .02, .015)], ink(110, 70, 44), 8)
    for s in (-1, 1):
        p = [(-.16+s*.02, .03, .12), (-.16+s*.12, .02, .17), (-.16+s*.1, .02, .09)]
        k.poly(p, ink(80, 66, 56))
        k.poly(p[::-1], ink(80, 66, 56))


def daisies(k):
    """Flower heads on still water, a dozen, drifting from one place."""
    r = Random(3)
    for i in range(13):
        a, d = r.uniform(-.7, .7), .15+1.5*(i/13)
        at = (d*math.sin(a), 0, d*math.cos(a))
        k.lathe([(.034, .010), (.038, .014), (.012, .013)], 9 if k.fine else 5, MILK, at)
        k.lathe([(.013, .014), (.008, .02), (0, .021)], 7, ink(230, 180, 40), at)


def black_sand(k):
    """A bottle that came down from a rack: green glass, a good label, and what ran out of it was not wine."""
    glass = ink(30, 50, 32)
    with k.at(0, .037, 0, 30, 90):
        bottle(k, .19, .038, glass, ink(232, 224, 200), .02)
    with k.at(.16, .03, .16, -30, 88):
        k.lathe([(.034, 0), (.028, .03), (.012, .06), (.012, .13), (.015, .135)], 10, glass, cap=False)
    a = np.linspace(0, TAU, 15 if k.fine else 7)
    q = 1+.14*np.sin(a*3+1)
    k.sheet(np.array([np.stack([.07+w*q*np.cos(a), np.full(len(a), h), .17+w*.8*q*np.sin(a)], 1) for w, h in ((.13, .001), (.07, .022), (.001, .034))]), ink(30, 30, 34), along=True)
    r = Random(2)
    for i in range(7 if k.fine else 2):
        x, z = r.uniform(-.2, .3), r.uniform(-.05, .4)
        k.poly([(x, .004, z), (x+.012, .008, z+.03), (x+.03, .004, z+.01)], ink(60, 96, 62))


def earth_boxes(k):
    """Six long boxes, deal, roped, foreign earth in them; one lid has been pushed off. Rats."""
    def one(open_=False):
        k.box(-.98, 0, -.32, .98, .46, .32, DEAL, 'u')
        for x in (-.7, .7):
            k.box(x-.04, 0, -.335, x+.04, .47, .335, (W, rgb(196, 160, 116)), 'u')
        k.box(-.95, .3, -.29, .95, .38, .29, ('soil', rgb(200, 190, 180)), 'd')
        if not open_:
            k.box(-1., .46, -.34, 1., .49, .34, DEAL)
            for x in (-.4, .4):
                k.box(x-.012, 0, -.345, x+.012, .505, .345, (C, rgb(190, 170, 120)))
    for x, y, z, t in ((0, 0, 0, 0), (.1, 0, -.78, 2), (0, 0, .82, -1), (.05, .5, -.36, 3), (2.2, 0, -.3, 86)):
        with k.at(x, y, z, t):
            one()
    with k.at(2.4, 0, .95, -38):
        one(True)
        with k.at(.35, .5, .3, 14, 24):
            k.box(-1., 0, -.34, 1., .03, .34, DEAL)
    r = Random(4)
    for i in range(6 if k.fine else 2):
        s = r.uniform(.02, .05)
        with k.at(2.+r.uniform(-.6, .8), 0, 1.5+r.uniform(-.2, .4), r.uniform(0, 90)):
            k.box(-s, 0, -s, s, s*.7, s, 'soil')
    fur, pink = (C, rgb(74, 64, 58)), ink(170, 130, 120)
    for x, z, t in ((1.2, 1.3, 30), (1.5, 1.6, 200)):
        with k.at(x, 0, z, t):
            loft(k, [(0, .022, -.07, .012, .012), (0, .032, -.03, .03, .03), (0, .03, .03, .024, .024), (0, .025, .08, .008, .008)], fur, 8)
            k.tube([(0, .015, -.07), (.03, .008, -.14), (0, .006, -.21)], [.005, .004, .002], pink, 4)
            for s in (-1, 1):
                k.lathe([(.009, 0), (0, .003)], 6, pink, (s*.014, .045, .045))


def clock_radio(k):
    """A ground-floor window (z = 0 the wall, y = 0 its sill): net curtain, a radio with leaves for numbers, and always the same three."""
    window(k, .95, 1.25, .02, bars=(1, 2), frame=(G, WHITE), lit=rgb(230, 214, 176))
    k.box(-.475, .0, .035, -.16, 1.25, .045, (C, rgb(236, 232, 222)), 'b')
    k.box(-.6, -.09, 0, .6, -.05, .22, SAND, 'b')
    with k.at(.12, -.05, .13):
        k.box(-.14, 0, -.06, .14, .1, .055, (W, rgb(112, 72, 44)), bevel=.006)
        k.box(-.125, .012, .055, .055, .088, .058, ink(16, 16, 18), 'b')
        for x, d in ((-.095, '6'), (-.045, '0'), (-.005, '0')):
            k.box(x-.018, .022, .058, x+.018, .078, .0595, ink(40, 40, 42), 'b')
            k.letters(d, x, .029, .0597, .042, ink(240, 238, 226), w=.007, deep=.0004, lift=.0002)
        k.boxes([(.068, .02+.014*i, .055, .128, .026+.014*i, .058) for i in range(5)], ink(60, 40, 26), 'b')


def kettle(k):
    """Enamelled, red."""
    m, n = ink(196, 32, 26), 18 if k.fine else 9
    k.lathe([(.075, 0), (.1, .02), (.105, .06), (.085, .115), (.045, .135)], n, m, cap=False)
    k.lathe([(.047, .133), (.03, .148), (.008, .152), (.012, .17), (0, .176)], n, m)
    k.tube([(.09, .05, 0), (.14, .08, 0), (.155, .12, 0), (.175, .125, 0)], [.022, .017, .013, .012], m, 8)
    t = np.linspace(0, math.pi, 9)
    k.tube([(.075*math.cos(a), .115+.115*math.sin(a), 0) for a in t], .008, ink(30, 26, 24), 6)


def burnt_plates(k):
    """Four sheets of deck plate on bearers, and one hole that went through them all, wider at the top; a travelling basket with a cat in it on the pile."""
    steel, burnt = ('metal', rgb(124, 128, 130)), ink(24, 20, 18)
    q = Random(6)
    for z in (-.55, .55):
        k.box(-1.1, 0, z-.07, 1.1, .12, z+.07, TIMBER)
    for i in range(4):
        y = .12+.17*i
        r = .13+.045*i
        t = np.linspace(0, TAU, 14 if k.fine else 7, endpoint=False)
        rim = [((r+.02*math.sin(3*a+i)+.015*q.uniform(-1, 1))*math.cos(a)-.35, (r+.02*math.cos(2*a))*math.sin(a)+.05) for a in t]
        a, b = 1.1-.03*(i % 2), .72+.03*(i % 3)
        k.slab([(-a, -b), (a, -b), (a, b), (-a, b)], y+.022, steel, holes=[rim[::-1]])
        for (x0, z0), (x1, z1) in zip([(-a, -b), (a, -b), (a, b), (-a, b)], [(a, -b), (a, b), (-a, b), (-a, -b)]):
            k.poly([(x1, y, z1), (x0, y, z0), (x0, y+.022, z0), (x1, y+.022, z1)], steel)
            k.poly([(x0, y, z0), (x1, y, z1), (x1, y+.022, z1), (x0, y+.022, z0)], steel)
        g = np.array([[(x, h, z) for x, z in rim+rim[:1]] for h in (y+.024, y-.03)])
        k.sheet(g, burnt, two=True)
        if i < 3:
            for x in (-.9, .9):
                k.box(x-.05, y+.022, -.6, x+.05, y+.17, .6, TIMBER)
    k.lathe([(.09, .004), (0, .006)], 12, burnt, (-.35, 0, .05))
    with k.at(.55, .652, .1, -24):
        cat_basket(k)


def cat_basket(k):
    """Wire front, a ginger cat that has had enough of travelling."""
    m = ink(214, 210, 196)
    for a in ((-.2, 0, -.26, .2, .02, .26), (-.2, .3, -.26, .2, .32, .26), (-.2, 0, -.26, .2, .32, -.24), (-.2, 0, -.26, -.18, .32, .26), (.18, 0, -.26, .2, .32, .26)):
        k.box(*a, m)
    for x in np.linspace(-.16, .16, 6 if k.fine else 3):
        k.box(x-.004, .02, .25, x+.004, .3, .258, 'steel')
    for y in (.1, .2):
        k.box(-.18, y, .25, .18, y+.007, .258, 'steel')
    k.tube([(-.06, .32, 0), (-.05, .37, 0), (.05, .37, 0), (.06, .32, 0)], .01, ink(60, 60, 60), 5)
    with k.at(0, .02, -.02, 10, scale=.68):
        cat(k, ink(206, 124, 56), look=10, eyes=ink(150, 190, 90))


def hook_glove(k):
    """A docker's hook driven into a crate, and on the crate one white glove, a lady's."""
    k.box(-.4, 0, -.3, .4, .55, .3, DEAL, bevel=.01)
    for z in (-.305, .295):
        for y in (.0, .46):
            k.box(-.41, y, z, .41, y+.09, z+.01, (W, rgb(186, 148, 100)))
    with k.at(-.16, .55, .02, 30):
        t = np.linspace(-.4, 3.0, 9)
        k.tube([(.07*math.cos(a), .07+.07*math.sin(a), 0) for a in t]+[(-.07, -.01, 0)], .009, 'steel', 6)
        k.tube([(.065, .045, 0), (.09, .1, 0), (.12, .19, 0)], .009, 'steel', 6)
        k.tube([(.12, .19, -.06), (.12, .19, .06)], .017, OAK, 7)
    with k.at(.18, .552, .06, -40):
        glove(k)
    for x, z in ((.62, .15), (-.62, -.1)):                   # two pigeons, one either side
        with k.at(x, 0, z, 70 if x < 0 else -60):
            crow(k, (C, rgb(120, 126, 140)), look=20, s=.72, beak=ink(80, 70, 70))


def plain_box(k):
    """Brown card, taped, delivered to a place where nobody lives."""
    m = ink(172, 134, 90)
    k.box(-.2, 0, -.2, .2, .36, .2, m, bevel=.006)
    k.box(-.028, .0, -.2015, .028, .3615, .2015, ink(196, 164, 116), 'd')
    k.box(-.2015, .30, -.004, .2015, .3612, .004, ink(140, 106, 70), 'd')
