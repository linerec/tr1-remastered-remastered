"""Iron, brass, flowers and other things seen at walking speed. Metres, +z to the customer."""
from math import sin, cos, tau, pi
from random import Random

import numpy as np

from kit import Kit, M, rgb

IRON = 'metal', rgb(45, 56, 59)
BLACK = 'rubber', rgb(32, 32, 31)
GOLD = 'gilt', rgb(225, 169, 78)
CREAM = 'gloss', rgb(246, 230, 192)
TIN = 'steel', rgb(164, 171, 169)
WOOD = 'wood', rgb(186, 126, 73)
OAK = 'wood', rgb(120, 70, 43)
GREEN = 'gloss', rgb(30, 94, 75)
RED = 'gloss', rgb(183, 46, 37)
NAVY = 'gloss', rgb(39, 63, 101)
POT = 'rustic', rgb(198, 91, 51)
LEAF = 'cloth', rgb(48, 98, 40)
PAINT = [GREEN, NAVY, RED, ('gloss', rgb(46, 126, 139)), ('gloss', rgb(111, 44, 52))]
BLOOM = [('cloth', rgb(*c)) for c in [(237, 43, 83), (255, 192, 44), (246, 130, 95), (175, 111, 228), (255, 237, 204)]]
BOTH = (-1, 1)


class StreetKit(Kit):
    def __init__(self, level, seed):
        super().__init__(level == 0, seed)
        self.level = level
        self.mid = level < 2
        self.n = (16, 8, 5)[level]
        self.rand = Random(seed)
        self.paint = PAINT[seed%len(PAINT)]

    def block(self, x, y, z, w, h, d, m, b=.008):
        self.box(x-w/2, y, z-d/2, x+w/2, y+h, z+d/2, m, bevel=b)

    def pot(self, r, y, h, m, x=0, z=0, r0=None, lid=True):
        self.lathe([(r if r0 is None else r0, y), (r, y+h)], self.n, m, (x, 0, z), cap=lid)

    def rod(self, m, r, *p):
        self.tube(p, r, m, (8, 5, 3)[self.level])

    def ball(self, x, y, z, r, m, h=None, d=None):
        h, d = h or r, d or r
        with self.at(x, y, z, scale=(r, h, d)):
            count = (6, 4, 3)[self.level]
            self.lathe([(sin(a), -cos(a)) for a in np.linspace(0, pi, count+1)], (9, 6, 4)[self.level], m)

    def hoop(self, x, y, z, r, t, m, up=False):
        with self.at(x, y, z, tilt=90 if up else 0):
            self.tube([(r*cos(a), 0, r*sin(a)) for a in np.linspace(0, tau, self.n+1)], t, m, (6, 4, 3)[self.level], closed=True)

    def paper(self, name, x, y, z, w, h):
        if self.mid:
            from street_print import uv
            self.rect(x-w/2, y, x+w/2, y+h, z, 'poster', uv=uv(name))


def flowers(k, x, y, z, r, h):
    rng = k.rand
    main = rng.choice(BLOOM)
    k.ball(x, y+.28*h, z, r*.84, LEAF, h*.4)
    if k.mid:
        for i in range(22 if k.fine else 7):
            a = i*2.4
            f = rng.uniform(.15, 1.)
            u, v = r*cos(a)*f, r*sin(a)*f
            l = h*(1-f*f*.63)*rng.uniform(.72, 1.16)
            with k.at(x+u, y+l, z+v):
                if k.fine:
                    k.rod(LEAF, .004, (-u*.6, -l, -v*.6), (0, 0, 0))
                    with k.at(turn=i*137, roll=-35):
                        k.ball(.024, -.07, 0, .019, ('cloth', rgb(86, 136, 49)), .073, .012)
                q = r*rng.uniform(.115, .21)
                k.ball(0, 0, 0, q, main if i%3 else rng.choice(BLOOM), q*.87)
                if k.fine:
                    k.ball(0, q*.8, 0, q*.43, GOLD)


def garden(k, name):
    if name == 'window_box':
        k.block(0, 0, .13, 1.19, .22, .27, k.paint, .02)
        k.block(0, .19, .14, 1.23, .045, .3, CREAM)
        for x in (-.4, 0, .4):
            flowers(k, x, .22, .16, .21, .23)
        if k.mid:
            for x in BOTH:
                k.block(x*.43, -.065, .13, .045, .30, .33, IRON)
    elif name == 'basket':
        k.rod(IRON, .022, (0, .46, -.16), (0, .69, .48), (0, .61, .52))
        k.rod(IRON, .019, (0, .72, -.16), (0, .68, .44))
        with k.at(z=.52):
            for i in range(3):
                a = i*tau/3
                k.rod(IRON, .006, (0, .63, 0), (.23*cos(a), .18, .23*sin(a)))
            k.pot(.245, 0, .18, OAK, r0=.11)
            k.hoop(0, .18, 0, .245, .016, IRON)
            flowers(k, 0, .19, 0, .32, .22)
    else:
        tub = name in ('bay', 'planter')
        h, r = (.52, .34) if tub else (.36, .203)
        m = dict(bay=POT, planter=GREEN, bouquet=TIN, roses=POT)[name]
        k.pot(r, 0, h, m, r0=r*.72)
        if k.mid:
            for y, w in [(.028, .75), (h*.84, .97), (h, 1)]:
                k.pot(w*r+.012, y-.02, .035, GOLD if tub else m)
            k.pot(.95*r, h, .005, OAK)
            if k.fine:
                for i in range(16):
                    with k.at(turn=i*22.5):
                        k.rod(m, .008, (0, .06, r*.765), (0, h*.83, r*.95))
        if name == 'bay':
            k.pot(.035, h, .66, OAK)
            k.ball(0, 1.31, 0, .303, LEAF, .369)
            if k.mid:
                for i in range(82 if k.fine else 21):
                    a = i*2.4
                    b = i*.618%1*2-1
                    t = .325*(1-b*b)**.5
                    k.ball(t*cos(a), 1.31+b*.38, t*sin(a), .085 if k.fine else .118, ('cloth', rgb(75, 125+i%5*12, 49)))
        else:
            flowers(k, 0, h, 0, r*1.1, .36 if tub else .28)


def fittings(k, name):
    m = k.paint
    if name == 'downpipe':
        k.rod(IRON, .061, (0, 0, .11), (0, 3.45, .11), (0, 3.72, .27), (0, 6.61, .27))
        if k.mid:
            for y in (.2, 1.6, 3.1, 4.4, 6.25):
                z = .11 if y < 3.45 else .27
                k.block(0, y, 0, .23, .07, z*2, IRON)
                k.pot(.078, y-.012, .094, IRON, z=z)
                if k.fine:
                    for i in BOTH:
                        k.ball(.09*i, y+.03, z, .012, TIN)
        k.pot(.197, 6.58, .23, IRON, z=.27, r0=.082)
        k.pot(.21, 6.81, .04, IRON, z=.27)
    elif name == 'lamp':
        k.block(0, .06, -.025, .14, .42, .31, IRON)
        k.rod(IRON, .025, (0, .15, .08), (0, .39, .29), (0, .39, .47), (0, .31, .47))
        with k.at(z=.47):
            k.lathe([(.07, -.15), (.16, .19), (.08, .23)], 6, 'lamp')
            k.lathe([(.19, .19), (.19, .217), (.046, .317)], 6, m)
            k.pot(.093, -.19, .055, IRON)
            if k.mid:
                k.ball(0, -.217, 0, .036, GOLD)
                for i in range(6):
                    with k.at(turn=i*60):
                        k.rod(IRON, .012, (.07, -.15, 0), (.16, .19, 0))
    elif name == 'dish':
        k.rod(TIN, .03, (0, 0, 0), (0, 0, .44), (0, .35, .44))
        with k.at(0, .35, .44, tilt=72):
            k.lathe([(.1, -.04), (.29, 0), (.36, .068), (.36, .087), (.28, .02), (.05, 0)], k.n, IRON)
            k.rod(TIN, .014, (-.28, 0, 0), (-.24, .31, 0), (0, .36, 0))
            k.ball(0, .36, 0, .061, CREAM)
    elif name == 'cable':
        for i in range(2 if k.mid else 1):
            k.rod(BLACK, .013, (0, 0, -.06), (0, 0, .09), (0, .45, .09), (.13, .61, .085),
                  (.13, 2.7, .085), (.35, 2.9, .085), (1.8, 2.9+i*.044, .085), (1.8, 2.9+i*.044, -.08))
        k.block(0, -.082, .04, .142, .158, .132, IRON)
        k.block(1.8, 2.84, .046, .153, .163, .146, TIN)
        if k.fine:
            for y in (.7, 1.2, 1.8, 2.56):
                k.block(.13, y, .045, .073, .035, .13, TIN)
    else:
        w, h, d, m = dict(meter_box=(.43, .52, .14, TIN), alarm=(.3, .28, .18, CREAM), vent=(.4, .22, .05, IRON),
                       bell=(.064, .132, .04, GOLD), letterbox=(.36, .105, .05, GOLD), hydrant=(.2, .25, .025, BLOOM[1]),
                       post_slot=(.34, .43, .18, RED), street_plate=(.82, .22, .03, NAVY))[name]
        k.block(0, 0, d/2, w, h, d, m, .017)
        k.block(0, h*.1, -.071, w*.83, h*.8, .159, IRON, 0)
        if k.mid:
            if name in ('meter_box', 'vent', 'alarm'):
                k.block(0, .024, d, w*.87, h-.048, .016, m)
                for y in np.linspace(.04, h*.46, 5 if k.fine else 3):
                    k.block(0, y, d+.01, w*.67, .009, .014, BLACK, 0)
                if name == 'alarm':
                    k.block(0, h-.04, d, .22, .04, .084, RED)
                if name == 'meter_box':
                    k.ball(.145, .33, d+.022, .019, GOLD)
            if name in ('post_slot', 'letterbox'):
                k.block(0, h-.075, d, w*.8, .043, .015, BLACK)
                k.block(0, h-.05, d+.01, w*.83, .035, .041, GOLD)
            if name == 'bell':
                k.ball(0, .05, d, .022, BLACK)
            if name in ('hydrant', 'street_plate'):
                k.letters('H' if name == 'hydrant' else 'HIGH STREET', 0, h*.3, d+.003, .103, BLACK if name == 'hydrant' else CREAM, wide=w*.82, lift=0, deep=.002)
            if k.fine:
                for i in BOTH:
                    for j in (.12, .88):
                        k.ball(i*w*.42, j*h, d, .004, TIN)


def civic(k, name):
    if name == 'seat':
        for i in BOTH:
            with k.at(x=i*.67):
                for j in BOTH:
                    k.rod(IRON, .04, (0, .005, .24*j), (0, .41, .18*j), (0, .43, .05*j))
                    k.block(0, 0, .24*j, .15, .04, .14, IRON)
                k.rod(IRON, .033, (0, .39, -.19), (0, .91, -.34))
                k.rod(IRON, .026, (0, .43, .2), (0, .65, .15), (0, .68, -.25))
                k.block(0, .65, -.045, .075, .046, .48, OAK)
        for i in range(5):
            k.block(0, .43, i*.104-.19, 1.74, .041, .093, WOOD)
        with k.at(0, .5, -.2, tilt=-16):
            for i in range(4):
                k.block(0, .105*i, 0, 1.74, .092, .05, WOOD)
                if k.fine:
                    for j in BOTH:
                        k.ball(.67*j, .105*i+.05, .027, .011, TIN)
            k.block(0, .22, .029, .25, .075, .008, GOLD)
            k.paper('plate_08', 0, .221, .035, .24, .074)
    elif name in ('bollard', 'ash', 'meter', 'fountain'):
        k.lathe([(.134, 0), (.134, .08), (.112, .11), (.096, .25), (.071, .29), (.055, .79), (.083, .82)], k.n, IRON)
        if k.mid:
            for y in (.11, .26, .68, .76):
                k.pot(.119 if y < .27 else .076, y, .019, GOLD)
        if name == 'bollard':
            k.ball(0, .87, 0, .089, IRON)
        elif name == 'ash':
            k.pot(.155, .8, .18, TIN, r0=.11)
            k.pot(.13, .98, .009, BLACK)
            k.hoop(0, .986, 0, .145, .013, TIN)
        elif name == 'meter':
            k.pot(.052, .8, .36, TIN)
            k.block(0, 1.09, 0, .31, .43, .215, k.paint, .056)
            k.block(0, 1.31, .11, .25, .157, .02, CREAM)
            if k.mid:
                k.block(.063, 1.21, .109, .089, .015, .026, BLACK)
                k.ball(-.068, 1.177, .116, .041, GOLD)
                k.rod(RED, .01, (0, 1.32, .123), (.063, 1.44, .123))
        else:
            k.lathe([(.075, .72), (.27, .88), (.29, .92), (.26, .941), (.068, .827)], k.n, GREEN)
            k.rod(GOLD, .026, (0, .89, -.22), (0, 1.15, -.22), (0, 1.19, -.15), (0, 1.15, .033))
    elif name == 'stand':
        k.rod(TIN, .035, (-.44, 0, 0), (-.44, .69, 0), (-.38, .76, 0), (.38, .76, 0), (.44, .69, 0), (.44, 0, 0))
        for i in BOTH:
            k.pot(.094, 0, .032, IRON, x=.44*i)
            if k.mid:
                k.pot(.037, .46, .13, RED, x=.44*i)
    elif name == 'grit':
        k.block(0, 0, 0, 1.08, .72, .59, BLOOM[1], .046)
        k.block(0, .69, 0, 1.15, .076, .65, IRON, .026)
        if k.mid:
            k.letters('GRIT', 0, .32, .3, .124, IRON, lift=0, deep=.002)
            for i in BOTH:
                k.block(.43*i, .03, .286, .061, .6, .054, BLOOM[1])
    elif name == 'bin':
        k.pot(.281, 0, .79, GREEN, r0=.225)
        k.pot(.31, .75, .066, IRON)
        k.pot(.265, .815, .01, BLACK)
        k.pot(.29, .994, .062, GREEN)
        k.pot(.126, 1.056, .074, GREEN, r0=.29)
        for i in BOTH:
            k.block(.26*i, .79, 0, .056, .23, .12, IRON)
        if k.mid:
            for i in range(18):
                with k.at(turn=i*20):
                    k.rod(GREEN, .017, (0, .05, .225), (0, .76, .281))
            k.pot(.288, .7, .034, GOLD)
            k.letters('LITTER', 0, .47, .302, .057, CREAM, lift=0, deep=.002)
            for i in range(5):
                with k.at(turn=72*i):
                    k.ball(.15, .84, 0, .076, CREAM if i%2 else RED, .068)


def model(name, level, seed):
    k = StreetKit(level, seed)
    if name in ('window_box', 'basket', 'bay', 'planter', 'bouquet', 'roses'):
        garden(k, name)
    elif name in ('seat', 'bollard', 'ash', 'meter', 'fountain', 'stand', 'grit', 'bin'):
        civic(k, name)
    else:
        if name in ('downpipe', 'lamp', 'dish', 'cable', 'meter_box', 'alarm', 'vent', 'bell', 'letterbox', 'hydrant', 'post_slot', 'street_plate'):
            fittings(k, name)
        elif name in ('chalk', 'plaque', 'pillar', 'headline', 'news', 'notice'):
            board(k, name, seed)
        elif name in ('fruit', 'books', 'cards', 'parcel', 'carton', 'bargain', 'milk', 'bread', 'cheese', 'singles', 'empties', 'crate'):
            groceries(k, name, seed)
        elif name in ('bucket', 'mop', 'broom', 'gas', 'dustbin', 'wicker', 'barrel', 'bags', 'paint', 'umbrellas', 'scuttle', 'bowl'):
            buckets(k, name)
        elif name in ('phone', 'finger', 'trough', 'tree', 'net'):
            council(k, name)
        elif name in ('scooter', 'pram', 'trolley', 'bicycle', 'stripped'):
            wheels(k, name)
        elif name in ('flag', 'crank', 'washing', 'football', 'wire', 'pennants'):
            overhead(k, name, seed)
        elif name in ('coal_hole', 'grating', 'drain', 'mat', 'cup', 'paper', 'butts', 'leaves', 'wrapper', 'flat_box', 'cone', 'hopscotch'):
            ground_bits(k, name)
        else:
            trade(k, name)
    assert k.parts, name
    return k


def board(k, name, seed):
    if name == 'notice':
        for i in BOTH:
            k.block(.676*i, 0, 0, .082, 2.13, .105, GREEN)
            k.ball(.676*i, 2.13, 0, .068, GOLD)
        k.block(0, .71, 0, 1.29, 1.28, .102, OAK)
        k.block(0, 1.97, 0, 1.55, .08, .22, GREEN)
        k.block(0, .7, 0, 1.39, .048, .162, GREEN)
        k.letters('KINGSMERE', 0, 1.82, .055, .108, CREAM, lift=0, deep=.003)
        if k.mid:
            for i, n in enumerate((1, 2, 12, 17, 21, 26, 34, 38, 44, 46, 47, 5)):
                with k.at((i%3-1)*.408, .775+(3-i//3)*.25, .057, roll=k.rand.uniform(-3, 3)):
                    k.paper(f'card_{n:02}', 0, 0, 0, .381, .22)
                    if k.fine:
                        k.ball(0, .204, .007, .01, RED)
            for i in BOTH:
                with k.at(x=i*.304, turn=180):
                    k.paper('poster_17' if i == 1 else 'poster_21', 0, .87, .053, .555, .857)
    elif name == 'pillar':
        k.pot(.457, 0, .167, IRON)
        k.lathe([(.425, .16), (.399, .218), (.395, 2.1), (.46, 2.18), (.46, 2.24), (.082, 2.46)], 12, GREEN)
        k.ball(0, 2.48, 0, .077, GOLD)
        if k.mid:
            for y in (.21, 2.14, 2.23):
                k.hoop(0, y, 0, .41 if y < 1 else .45, .017, GOLD)
            for i in range(6):
                with k.at(turn=60*i):
                    k.block(0, .26, .377, .426, 1.826, .055, OAK)
                    # Permanent notices on the pillar. Keep dated sheets on the boards.
                    copy = (('TOLL HOUSE', 'MUSEUM'), ('HARBOUR', 'WALKS'), ('MINSTER', 'CHOIR'),
                            ('BOOK', 'EXCHANGE'), ('ART', 'CLASSES'), ('RIVER', 'TRIPS'))
                    for j in range(2):
                        y = .28+j*.9
                        index = (i+3*j)%6
                        paper, ink = ((CREAM, NAVY), (RED, CREAM), (GREEN, CREAM),
                                      (NAVY, GOLD), (GOLD, IRON), (CREAM, RED))[index]
                        k.block(0, y, .409, .403, .874, .007, paper, 0)
                        k.block(0, y+.046, .414, .349, .014, .003, ink, 0)
                        k.block(0, y+.813, .414, .349, .014, .003, ink, 0)
                        if k.fine:
                            for row, line in enumerate(copy[index]):
                                k.letters(line, 0, y+.706-row*.099, .415, .069, ink,
                                          wide=.351, deep=.002, lift=0, backs=False)
                            # A two-colour printer's mark under the heading.
                            for side in BOTH:
                                with k.at(.051*side, y+.322, .418, roll=side*(15+index*7)):
                                    k.block(0, -.124, 0, .106, .248, .005, ink, 0)
                            k.block(0, y+.154, .424, .314, .016, .003, ink, 0)
    elif name == 'news':
        k.block(0, 0, 0, .6, .058, .44, IRON)
        k.block(0, .047, 0, .547, 1.23, .32, NAVY)
        for y in (.14, 1.04):
            k.block(0, y, 0, .582, .038, .37, RED)
        k.letters('EVENING', 0, 1.121, .164, .093, CREAM, wide=.49, lift=0, deep=.004)
        if k.mid:
            for i in BOTH:
                k.block(.269*i, .17, .151, .024, .86, .039, TIN)
    elif name == 'headline':
        k.block(0, 0, 0, .5, .81, .008, CREAM, .003)
        k.paper(f'headline_{seed:02}', 0, .002, .006, .498, .806)
    elif name == 'plaque':
        k.block(0, .022, -.097, .345, .197, .201, OAK)
        k.block(0, 0, 0, .38, .244, .025, GOLD)
        k.paper(f'plate_{seed:02}', 0, .008, .014, .36, .228)
    else:
        for i in BOTH:
            with k.at(turn=(0 if i == 1 else 180)):
                with k.at(z=.239, tilt=-11):
                    k.block(0, .151, 0, .524, .857, .032, BLACK)
                    if k.mid:
                        for j in BOTH:
                            k.block(.28*j, 0, 0, .044, 1.081, .051, WOOD)
                            k.block(0, .128 if j == 1 else 1., 0, .56, .052, .05, OAK)
                        k.paper(f'chalk_{seed:02}', 0, .186, .018, .512, .799)
                    if k.fine:
                        for j in BOTH:
                            k.ball(.28*j, .22, .03, .007, GOLD)
                            k.ball(.28*j, .932, .03, .007, GOLD)
        k.rod(GOLD, .019, (-.31, 1.034, 0), (.31, 1.034, 0))
        if k.mid:
            for i in BOTH:
                k.rod(TIN, .005, (i*.303, .3, -.177), (i*.303, .226, 0), (i*.303, .3, .177))


def crate(k, m=WOOD):
    k.block(0, 0, 0, .544, .032, .395, m)
    for i in BOTH:
        for j in BOTH:
            k.block(.244*i, .03, .172*j, .038, .243, .038, OAK)
        for j in range(3 if k.mid else 1):
            y, h = (.033+j*.083, .074) if k.mid else (.033, .238)
            k.block(0, y, .195*i, .545, h, .021, m, .002)
            k.block(.273*i, y, 0, .019, h, .41, m, .002)
            if k.fine:
                for x in (-.24, .24):
                    k.ball(x, y+.021, i*.206, .005, IRON)


def ticket(k, n, x, y, z):
    if k.mid:
        k.block(x, y-.168, z-.012, .015, .24, .014, WOOD, 0)
        k.block(x, y, z, .214, .156, .01, CREAM, 0)
        k.paper(f'price_{n:02}', x, y+.004, z+.006, .206, .148)


def groceries(k, name, seed):
    if name == 'fruit':
        for i in BOTH:
            for j in BOTH:
                k.block(.5*i, 0, .22*j, .057, .692-.071*j, .06, OAK)
            k.rod(WOOD, .024, (.5*i, .1, -.22), (.5*i, .6, .22))
        with k.at(y=.706, tilt=18):
            k.block(0, -.03, 0, 1.23, .05, .586, WOOD)
            k.block(0, 0, 0, 1.245, .014, .605, GREEN, 0)
            k.block(0, -.18, .304, 1.243, .187, .015, GREEN, 0)
            if k.mid:
                for i in range(12):
                    k.block(i*.105-.576, -.176, .314, .016, .178, .009, CREAM, 0)
            for i in BOTH:
                with k.at(x=.293*i, y=.012):
                    crate(k)
                    m = RED if i < 0 else ('cloth', rgb(183, 174, 68))
                    k.block(0, .04, 0, .497, .193, .32, m)
                    for j in range(24 if k.fine else 8 if k.mid else 0):
                        x = (j%6-2.5)*.08 if k.fine else (j%4-1.5)*.12
                        z = (j//6-1.5)*.084 if k.fine else (j//4-.5)*.144
                        y = k.rand.uniform(.255, .286)
                        x += k.rand.uniform(-.009, .009)
                        z += k.rand.uniform(-.008, .008)
                        red = rgb(k.rand.randrange(164, 228), k.rand.randrange(31, 78), 33)
                        green = rgb(k.rand.randrange(136, 187), k.rand.randrange(138, 174), 55)
                        k.ball(x, y, z, k.rand.uniform(.038, .046) if k.fine else .072, ('cloth', red if i < 0 else green))
                        if k.fine:
                            k.rod(OAK, .002, (x, y+.037, z), (x-.009, y+.055, z))
                            if j%4 == 0:
                                k.ball(x-.013, y+.046, z, .014, LEAF, .004, .006)
                    with k.at(0, .402, -.09, tilt=-21):
                        ticket(k, 9 if i < 0 else 14, 0, 0, 0)
    elif name == 'books':
        for j in BOTH:
            k.block(.385*j, 0, 0, .03, 1.24, .293, OAK)
        k.block(0, .078, -.144, .76, 1.135, .02, WOOD)
        for i in range(4):
            y = .08+i*.283
            k.block(0, y, 0, .78, .026, .31, WOOD)
            if k.mid:
                for j in range(16):
                    h = k.rand.uniform(.162, .248)
                    z = k.rand.uniform(.079, .123)
                    x = (j-7.5)*.045
                    k.block(x, y+.026, z-.1, .043, h, .2, k.rand.choice(PAINT+[OAK, CREAM]), .003)
                    if k.fine:
                        k.block(x, y+h-.024, z+.002, .039, .005, .002, GOLD, 0)
                        k.block(x, y+.06, z+.002, .029, .015, .002, CREAM, 0)
        k.block(0, 1.237, 0, .856, .052, .37, GREEN)
        k.letters('BOOKS', 0, 1.118, .16, .083, CREAM, lift=0, deep=.005)
    elif name == 'cards':
        k.pot(.24, 0, .06, IRON)
        k.pot(.021, .04, 1.66, TIN)
        for i in range(4):
            with k.at(turn=i*90):
                k.block(0, .405, .14, .28, 1.104, .018, NAVY)
                if k.mid:
                    for j in range(6):
                        for u in BOTH:
                            x, y = u*.067, .435+j*.177
                            k.block(x, y, .157, .124, .157, .016, CREAM, 0)
                            k.paper('poster_%02d'%(i*6+j+1), x, y+.006, .167, .115, .146)
                        k.rod(TIN, .005, (-.14, y+.035, .183), (.14, y+.035, .183))
        k.block(0, 1.55, 0, .32, .095, .31, RED)
        k.letters('CARDS', 0, 1.57, .158, .052, CREAM, lift=0, deep=.003)
    elif name in ('parcel', 'carton'):
        k.block(0, 0, 0, .493, .308, .345, WOOD, .012)
        if k.mid:
            for x in (-.147, .147):
                k.block(x, 0, 0, .011, .312, .35, CREAM, 0)
            k.block(0, .02, 0, .498, .24, .002, OAK, 0)
            k.paper(f'label_{seed:02}', 0, .111, .175, .251, .139)
    else:
        crate(k, NAVY if name == 'milk' else WOOD)
        if name == 'empties':
            k.paper('label_22', 0, .082, .209, .295, .157)
        if name == 'singles':
            k.paper('price_23', 0, .09, .209, .24, .157)
            for i in range(10 if k.mid else 1):
                k.block(0, .061, .152-i*.031, .366, .348, .026, k.rand.choice(PAINT))
            if k.mid:
                with k.at(y=.325, z=.17, tilt=90):
                    k.pot(.081, 0, .004, BLACK)
                    k.pot(.024, .004, .002, RED)
        if name == 'bargain':
            k.block(0, .058, .21, .225, .17, .01, CREAM)
            k.letters('50P', 0, .093, .22, .09, RED, lift=0, deep=.002)
            for i in range(10 if k.mid else 2):
                k.block(.048*(i-4.5), .034, 0, .043, k.rand.uniform(.24, .342), .231, k.rand.choice(PAINT))
        if name in ('bread', 'milk', 'empties', 'cheese'):
            for i in range(3 if name == 'cheese' else 12 if k.mid else 3):
                x, z = (i%4-1.5)*.115, (i//4-1)*.111
                if name == 'bread':
                    with k.at(x, .215, z, roll=k.rand.uniform(-6, 6)):
                        k.ball(0, .107, 0, .052, WOOD, .287)
                        if k.fine:
                            for j in range(3):
                                k.rod(CREAM, .006, (-.025, .18+j*.061, .038), (.021, .206+j*.061, .038))
                elif name == 'cheese':
                    k.pot(.156, .04+i*.103, .103, ('cloth', rgb(232, 174, 86)) if i != 1 else RED)
                    if k.fine:
                        k.hoop(0, .136+i*.103, 0, .154, .004, OAK)
                else:
                    h = .346 if name == 'milk' else .384
                    k.lathe([(.043, .03), (.046, .17), (.044, .235), (.022, .282), (.018, h)], k.n, CREAM if name == 'milk' else GREEN, (x, 0, z))
                    k.pot(.022, h, .017, TIN if name == 'milk' else OAK, x, z)
            if name != 'empties':
                if name == 'milk':
                    k.paper('label_06', 0, .09, .21, .24, .15)
                else:
                    ticket(k, 37 if name == 'bread' else 29, 0, .445, .152)


def buckets(k, name):
    m = dict(scuttle=IRON, paint=CREAM, wicker=WOOD, dustbin=TIN, bowl=RED, gas=RED, barrel=OAK, bags=BLACK)
    if name == 'bags':
        for i in BOTH:
            with k.at(x=.225*i, z=.052*i):
                k.ball(0, .244, 0, .245, BLACK, .244)
                k.pot(.038, .422, .135, BLACK, r0=.163)
                k.ball(.014, .548, 0, .063, IRON, .025)
                k.pot(.086, .56, .066, BLACK, r0=.02)
    elif name in ('barrel', 'gas', 'dustbin'):
        r = .159 if name == 'gas' else .271
        k.lathe([(r*.93, 0), (r, .04), (r*1.03, .38), (r, .64), (r*.98, .69), (r*.7, .743)], k.n, m[name])
        if k.mid:
            for y in (.05, .16, .54, .665):
                k.pot(r*1.053, y, .026, IRON if name == 'barrel' else TIN)
            if name == 'dustbin':
                k.pot(.309, .67, .062, TIN)
                for i in range(24 if k.fine else 10):
                    with k.at(turn=i*15):
                        k.rod(TIN, .009, (0, .095, r), (0, .629, r))
            k.rod(IRON, .015, (-.07, .736, 0), (-.07, .794, 0), (.07, .794, 0), (.07, .736, 0))
            if name == 'gas':
                k.pot(.028, .74, .08, GOLD)
            if name == 'barrel':
                k.paper('label_20', 0, .28, .283, .204, .127)
    elif name == 'bowl':
        k.pot(.127, 0, .083, NAVY, r0=.169)
        k.pot(.113, .083, .003, TIN)
        k.hoop(0, .085, 0, .124, .009, CREAM)
    else:
        r = .21 if name == 'wicker' else .155
        h = .22 if name == 'wicker' else .314
        k.pot(r, 0, h, m.get(name, TIN), r0=r*.79, lid=False)
        k.pot(r*.91, h*.89, .008, k.paint if name == 'paint' else BLACK)
        k.hoop(0, h, 0, r, .012, m.get(name, TIN))
        if k.mid:
            if name == 'wicker':
                for i in range(10):
                    k.hoop(0, .023*i+.007, 0, r*(.8+.021*i), .012, WOOD if i%2 else OAK)
            if name == 'paint':
                k.paper('label_05', 0, .08, .153, .179, .139)
                k.block(.031, .26, .021, .045, .269, .03, WOOD)
                k.block(.031, .257, .021, .085, .09, .04, k.paint)
            if name == 'bucket':
                ticket(k, 43, 0, .36, .095)
            k.tube([(r*cos(a), h+.163*sin(a), 0) for a in np.linspace(0, pi, 11)], .009, WOOD if name == 'wicker' else TIN, 5)
        if name in ('mop', 'broom', 'umbrellas', 'scuttle'):
            for i in range(5 if name == 'umbrellas' else 2):
                with k.at(x=(i-2)*.05 if name == 'umbrellas' else .084*(2*i-1), y=.273, roll=i*4-6):
                    if name == 'umbrellas':
                        k.pot(.057, 0, .568, PAINT[i], r0=.027)
                        k.rod(OAK, .014, (0, .55, 0), (0, .722, 0), (.03, .76, 0), (.064, .733, 0), (.064, .694, 0))
                    elif name == 'scuttle':
                        k.ball(0, .052, 0, .076, BLACK)
                    else:
                        k.pot(.015, 0, 1.016, WOOD)
                        k.block(0, 1, 0, .092, .049, .23, OAK)
                        k.block(0, 1.046, 0, .081, .117, .212, CREAM if name == 'mop' else WOOD)
                        if k.fine:
                            for j in range(13):
                                k.rod(OAK, .002, (.04, 1.047, j*.016-.1), (.046, 1.175, j*.016-.1))
            if name == 'umbrellas':
                ticket(k, 46, 0, .446, .151)

def trade(k, name):
    if name in ('ladder', 'barrow'):
        with k.at(z=.155, tilt=-9):
            h = 2.11 if name == 'ladder' else 1.16
            for i in BOTH:
                k.block(i*.21, 0, 0, .051, h, .074, WOOD if name == 'ladder' else RED)
                k.block(i*.21, 0, 0, .062, .076, .08, BLACK)
                if name == 'barrow':
                    with k.at(i*.246, .109, -.009, roll=90):
                        k.pot(.117, -.03, .06, BLACK)
                        k.pot(.059, -.032, .065, TIN)
                    k.rod(BLACK, .027, (i*.21, h, 0), (i*.21, h, -.215))
            for y in np.arange(.184, h, .27):
                k.rod(TIN, .02, (-.21, y, 0), (.21, y, 0))
                if k.fine:
                    for j in BOTH:
                        k.ball(.21*j, y, .038, .009, IRON)
        if name == 'barrow':
            k.block(0, 0, .275, .494, .033, .298, TIN)
    elif name == 'rope':
        for i in range(7 if k.mid else 1):
            k.hoop(0, .033+.057*i, 0, .185, .032, WOOD)
            if k.fine:
                for a in np.linspace(0, tau, 18):
                    k.ball(.211*cos(a), .033+.057*i, .211*sin(a), .009, OAK, .018)
        if k.mid:
            ticket(k, 41, 0, .465, .154)
            for i in BOTH:
                k.block(i*.188, 0, 0, .068, .418, .043, OAK)
    elif name == 'floats':
        crate(k)
        for i in range(5):
            x = .096*(i-2)
            k.ball(x, .286, 0, .064, RED if i%2 else BLOOM[1], .18)
            k.pot(.066, .274, .038, CREAM, x=x)
            k.hoop(x, .478, 0, .021, .008, IRON, True)
    elif name == 'anchor':
        k.rod(IRON, .035, (0, 0, 0), (0, .846, 0))
        k.rod(IRON, .029, (-.283, .671, 0), (.283, .671, 0))
        for i in BOTH:
            k.rod(IRON, .035, (0, .103, 0), (.237*i, .174, 0), (.368*i, .337, 0))
            k.rod(IRON, .057, (.34*i, .29, 0), (.356*i, .388, 0))
        k.hoop(0, .905, 0, .071, .019, IRON, True)
        k.block(0, 0, 0, .382, .061, .324, WOOD)
    elif name == 'rail':
        k.rod(TIN, .023, (-.53, .061, 0), (-.53, 1.42, 0), (.53, 1.42, 0), (.53, .061, 0))
        for i in BOTH:
            k.block(.53*i, 0, 0, .064, .079, .5, IRON)
        for i in range(8):
            with k.at(x=i*.129-.456, turn=73):
                m = PAINT[i%5]
                k.block(0, .431, 0, .374, .773, .079, m, .027)
                k.rod(m, .043, (-.19, .71, 0), (-.23, 1.124, 0), (0, 1.236, 0), (.23, 1.124, 0), (.19, .71, 0))
                k.rod(TIN, .009, (0, 1.19, 0), (0, 1.42, 0), (.03, 1.45, 0), (.04, 1.4, 0))
                if k.mid:
                    k.block(0, 1.118, .046, .121, .122, .045, CREAM)
                    k.block(0, .54, .044, .016, .59, .009, GOLD, 0)
    elif name == 'table':
        k.pot(.22, 0, .04, IRON)
        k.pot(.036, .04, .68, IRON)
        k.pot(.33, .714, .051, WOOD)
        if k.mid:
            k.pot(.091, .765, .012, CREAM, -.082, .076)
            k.pot(.061, .777, .091, CREAM, -.082, .076, r0=.044)
            k.pot(.053, .868, .002, OAK, -.082, .076)
            k.hoop(-.016, .825, .076, .037, .006, CREAM, True)
            k.pot(.044, .765, .155, GREEN, .08, -.088)
            k.rod(LEAF, .004, (.08, .914, -.088), (.1, 1.107, -.074))
            k.ball(.1, 1.11, -.074, .051, RED)
    elif name in ('chair', 'stack'):
        for j in range(4 if name == 'stack' else 1):
            with k.at(y=j*.089, z=-j*.03):
                for i in BOTH:
                    k.rod(IRON, .018, (i*.231, 0, .182), (i*.193, .43, .18), (i*.193, .43, -.18), (i*.231, 0, -.193))
                    k.rod(IRON, .017, (i*.193, .43, -.18), (i*.195, .865, -.231))
                k.block(0, .43, 0, .415, .036, .389, GREEN)
                k.block(0, .744, -.214, .423, .123, .045, GREEN)
    elif name == 'tree_sale':
        k.pot(.177, 0, .261, POT, r0=.128)
        k.pot(.039, .26, .513, OAK)
        for i in range(6):
            k.pot(.02, .38+i*.166, .467, LEAF if i%2 else GREEN, r0=.332-i*.042)
    elif name == 'wreath':
        k.hoop(0, 0, 0, .188, .056, LEAF, True)
        k.rod(GREEN, .01, (0, .166, 0), (0, .53, -.048))
        for i in range(18 if k.mid else 5):
            a = tau*i/18
            k.ball(.188*cos(a), .188*sin(a), .057, .023, RED if i%2 else GOLD)
            if k.fine:
                with k.at(roll=i*20):
                    k.ball(.197, .06, 0, .063, GREEN, .07)
        k.ball(0, -.153, .083, .098, RED, .044, .028)
    elif name == 'clock':
        k.rod(IRON, .024, (0, 0, -.214), (0, .28, .477), (0, .28, .83))
        k.rod(IRON, .02, (0, .36, 0), (0, .28, .477))
        with k.at(0, -.086, .55, turn=90):
            k.rod(GOLD, .023, (0, .28, 0), (0, .38, 0))
            for j in BOTH:
                with k.at(turn=90+90*j):
                    with k.at(tilt=90):
                        k.pot(.314, 0, .074, IRON)
                        k.pot(.286, .074, .014, CREAM)
                    k.hoop(0, 0, .091, .281, .019, GOLD, True)
                    if k.mid:
                        for a in range(12):
                            with k.at(roll=30*a):
                                k.block(0, .19, .091, .014, .071, .01, IRON, 0)
                        k.rod(BLACK, .01, (.027, .19, .1), (0, 0, .1), (-.096, .083, .1))
                        k.ball(0, 0, .109, .02, GOLD)
    elif name in ('fish', 'pretzel', 'scissors', 'key', 'note'):
        k.rod(IRON, .019, (0, .12, -.22), (0, .36, .28), (0, .36, .937))
        k.rod(IRON, .017, (0, .36, 0), (0, .36, .33))
        with k.at(0, 0, .577, turn=90):
            for j in BOTH:
                k.rod(GOLD, .007, (.217*j, .36, 0), (.217*j, .208, 0))
            k.block(0, -.22, 0, .678, .44, .076, k.paint, .036)
            for j in BOTH:
                with k.at(turn=90+90*j, z=.042*j):
                    if name == 'fish':
                        k.ball(0, 0, 0, .193, GOLD, .106, .034)
                        k.ball(.122, .025, .034, .023, BLACK)
                        k.poly([(-.255, -.112, .018), (-.122, 0, .018), (-.255, .112, .018)], GOLD)
                    if name == 'pretzel':
                        for i in BOTH:
                            k.hoop(.095*i, .035, .025, .092, .026, GOLD, True)
                        k.rod(GOLD, .026, (-.176, 0, .025), (-.12, -.094, .025), (0, -.126, .025), (.12, -.094, .025), (.176, 0, .025))
                    if name == 'scissors':
                        for i in BOTH:
                            k.hoop(-.149, .07*i, .018, .054, .014, GOLD, True)
                            k.rod(TIN, .017, (-.116, .053*i, .018), (.226, -.092*i, .018))
                    if name == 'key':
                        k.hoop(-.132, 0, .025, .097, .021, GOLD, True)
                        k.rod(GOLD, .024, (-.039, 0, .025), (.231, 0, .025))
                        for x in (.134, .201):
                            k.block(x, -.071, .021, .033, .07, .03, GOLD)
                    if name == 'note':
                        k.rod(CREAM, .012, (-.08, -.083, .016), (-.08, .106, .016), (.126, .139, .016), (.126, -.05, .016))
                        for i in BOTH:
                            k.ball(.103*i, -.08+.014*i, .018, .054, CREAM, .038, .017)

def wheel(k, x, y, z, r):
    k.hoop(x, y, z, r*.936, r*.064, BLACK, True)
    k.ball(x, y, z, .027, TIN, d=.061)
    if k.mid:
        k.hoop(x, y, z, r*.861, .009, TIN, True)
        for j in range(20 if k.fine else 6):
            a = j*tau/(20 if k.fine else 6)
            k.rod(TIN, .002 if k.fine else .004, (x, y, z+.023*(-1)**j), (x+.86*r*cos(a), y+.86*r*sin(a), z))


def wheels(k, name):
    if name == 'scooter':
        for i in BOTH:
            wheel(k, .33*i, .081, 0, .081)
        k.block(0, .061, 0, .61, .042, .118, RED)
        k.rod(TIN, .017, (.33, .081, 0), (.268, .793, 0))
        k.rod(RED, .022, (.268, .793, -.167), (.268, .793, .167))
        k.rod(IRON, .01, (-.18, .088, 0), (-.19, .006, .11))
    elif name in ('pram', 'trolley'):
        pram = name == 'pram'
        r = .144 if pram else .068
        for i in BOTH:
            for j in BOTH:
                wheel(k, .302*j, r, .226*i, r)
                k.rod(TIN, .018, (.302*j, r, .226*i), (-.173*j, .418, .226*i))
            k.rod(TIN, .019, (.251, .392, i*.214), (-.473, .756, i*.214), (-.602, .973, i*.214))
        k.rod(BLACK, .027, (-.602, .973, -.226), (-.602, .973, .226))
        k.block(0, .4, 0, .81, .041, .46, TIN)
        if pram:
            k.block(0, .437, 0, .833, .286, .48, NAVY, .064)
            k.block(0, .677, 0, .844, .024, .49, CREAM)
            k.ball(.214, .724, 0, .217, NAVY, .312, .24)
            if k.mid:
                for j in range(4):
                    with k.at(.232, .728, 0, roll=j*26-12):
                        k.rod(CREAM, .009, (0, 0, -.231), (0, .229, -.182), (0, .31, 0), (0, .229, .182), (0, 0, .231))
        else:
            for i in BOTH:
                k.block(.392*i, .435, 0, .022, .387, .466, TIN)
                for j in range(12 if k.mid else 3):
                    x = -.376+j*.068
                    k.rod(TIN, .006, (x, .419, .22*i), (x, .816, .22*i))
                for j in range(5):
                    k.block(0, .499+j*.081, i*.224, .82, .012, .012, TIN, 0)
            k.block(0, .821, 0, .848, .022, .49, RED)
    else:
        # Sheffield hoop, padlock and a step-through frame.
        k.rod(IRON, .029, (-.396, 0, -.126), (-.396, .687, -.126), (-.337, .771, -.126), (.347, .771, -.126), (.39, .704, -.126), (.39, 0, -.126))
        wheel(k, -.54, .331, 0, .331)
        if name != 'stripped':
            wheel(k, .54, .331, 0, .331)
        k.rod(k.paint, .019, (-.54, .331, 0), (-.17, .812, 0), (-.035, .306, 0), (-.54, .331, 0))
        k.rod(k.paint, .021, (-.035, .306, 0), (.362, .771, 0), (-.17, .812, 0))
        for i in BOTH:
            k.rod(k.paint, .014, (.54, .331, .039*i), (.412, .66, .039*i), (.332, .832, 0))
        k.rod(TIN, .014, (.359, .813, 0), (.312, .999, 0), (.39, 1.035, 0))
        k.rod(TIN, .014, (.315, 1.088, -.222), (.39, 1.035, -.121), (.39, 1.035, .121), (.315, 1.088, .222))
        k.rod(TIN, .017, (-.17, .812, 0), (-.202, .948, 0))
        k.ball(-.19, .943, 0, .136, OAK, .039, .074)
        k.ball(-.03, .306, 0, .089, IRON, d=.041)
        if k.mid:
            for i in BOTH:
                k.rod(BLACK, .023, (.31, 1.088, .224*i), (.384, 1.045, .139*i))
                k.rod(TIN, .012, (-.03, .306, .05*i), (.09*i, .306-.07*i, .071*i))
                k.block(.09*i, .293-.07*i, .11*i, .062, .024, .089, BLACK)
                k.rod(BLACK, .005, (-.54, .331+.037*i, .044), (-.03, .306+.078*i, .048))
            k.rod(GOLD, .015, (-.3, .622, -.157), (-.3, .622, .046), (-.3, .804, .044), (-.3, .804, -.157), (-.3, .622, -.157))
            k.rod(BLACK, .006, (.312, 1.072, .184), (.566, .953, .193), (.514, .793, .093), (.43, .62, .04))
            k.block(-.605, .685, 0, .427, .027, .146, IRON)
            k.rod(IRON, .01, (-.54, .331, .055), (-.739, .69, .055))
            k.ball(-.8, .681, 0, .033, RED)


def council(k, name):
    if name == 'phone':
        k.block(0, 0, 0, .952, .105, .942, 'granite', .025)
        k.block(0, .1, -.401, .855, 2.128, .034, GREEN)
        k.block(0, .115, -.375, .766, 2, .038, CREAM)
        for i in BOTH:
            for j in BOTH:
                k.block(i*.405, .08, j*.411, .089, 2.16, .089, GREEN, .014)
            k.block(0, .1, i*.406, .813, .278, .061, GREEN)
            k.block(i*.407, .1, 0, .072, .278, .81, GREEN)
            if k.mid:
                for j in range(6):
                    y = .368+j*.279
                    k.block(i*.404, y, 0, .047, .036, .84, GREEN, 0)
                    if i == 1:
                        k.block(0, y, .405, .814, .036, .048, GREEN, 0)
                for j in BOTH:
                    k.block(.137*j, .354, .405, .026, 1.701, .037, GREEN, 0)
                    k.block(i*.407, .354, .137*j, .037, 1.703, .026, GREEN, 0)
        k.block(0, 2.019, 0, .918, .283, .917, GREEN)
        k.block(0, 2.307, 0, .981, .053, .985, IRON, .023)
        k.block(0, 2.356, 0, .86, .093, .867, GREEN, .04)
        k.block(0, 2.443, 0, .774, .048, .78, GREEN, .021)
        if k.mid:
            with k.at(turn=180):
                k.paper('poster_17', 0, .92, .456, .534, .72)
            k.block(0, .846, -.442, .61, .862, .024, IRON)
        if k.mid:
            for i in range(4):
                with k.at(turn=i*90):
                    k.block(0, 2.063, .461, .794, .19, .019, 'lamp')
                    k.letters('TELEPHONE', 0, 2.11, .474, .096, GREEN, wide=.71, lift=0, deep=.003)
            k.block(0, 1.066, -.29, .396, .632, .181, IRON)
            k.block(.041, 1.12, -.19, .232, .503, .043, TIN)
            k.block(.055, 1.461, -.162, .179, .091, .023, BLACK)
            k.rod(BLACK, .032, (-.146, 1.263, -.171), (-.146, 1.217, -.098), (-.146, 1.523, -.098), (-.146, 1.503, -.171))
            k.rod(BLACK, .009, (-.146, 1.213, -.098), (-.205, .822, -.088), (-.062, .757, -.133), (-.051, 1.109, -.182))
            k.rod(GOLD, .019, (.29, .99, .412), (.29, .99, .509), (.29, 1.312, .509), (.29, 1.312, .412))
            if k.fine:
                for j in range(12):
                    k.block(.045+(j%3-1)*.05, 1.23+j//3*.049, -.163, .042, .035, .019, BLACK, .002)
    elif name == 'finger':
        k.pot(.122, 0, .277, IRON)
        k.pot(.052, .26, 3.19, GREEN)
        k.ball(0, 3.459, 0, .098, GOLD)
        # Post yaw 299 degrees. Bearings from this corner to the bridge,
        # market cross, Bankside at the river and Minster Close (growth.py).
        for i, word in enumerate(['OLD BRIDGE', 'MARKET', 'BANKSIDE', 'MINSTER']):
            with k.at(y=2.352+i*.27, turn=(-6, 153, -29, -123)[i]):
                k.block(.538, 0, 0, 1.052, .201, .063, CREAM)
                k.pot(.077, .018, .16, IRON)
                for j in BOTH:
                    with k.at(.55, 0, 0, turn=90+90*j):
                        k.letters(word, 0, .048, .032, .103, IRON, wide=.82, lift=0, deep=.004)
    elif name == 'trough':
        for i in BOTH:
            k.block(.516*i, 0, 0, .238, .265, .532, 'granite', .029)
        k.block(0, .19, 0, 1.646, .361, .598, 'limestone', .039)
        k.block(0, .511, 0, 1.707, .087, .652, 'granite')
        k.block(0, .595, 0, 1.562, .021, .524, OAK)
        for x in (-.62, -.31, 0, .31, .62):
            flowers(k, x, .611, 0, .211, .304)
    elif name == 'tree':
        k.block(0, 0, 0, .829, .022, .814, IRON, 0)
        k.rod('bark', .092, (0, 0, 0), (.041, 1.994, 0), (-.046, 3.424, 0))
        for i in range(8):
            with k.at(turn=i*45):
                k.rod(GREEN, .014, (0, .023, .303), (0, 1.36, .22))
                if k.mid:
                    for j in range(3):
                        k.block(.049, .023, j*.073+.18, .029, .004, .189, TIN, 0)
        for y in (.156, .833, 1.353):
            k.hoop(0, y, 0, .31-.066*y, .023, GREEN)
        # Fold the town's leaf sprays over little forks. Twigs stay when the leaves fall.
        import trees
        for i in range(17):
            a = i*2.4
            r = .91-i*.039
            b = np.array([0., 1.87+i*.094, 0.])
            mid = b+np.array([.57*r*cos(a), .76, .57*r*sin(a)])
            tip = b+np.array([r*cos(a), 1.37, r*sin(a)])
            k.tube([b, mid, tip], [.042, .026, .009], 'bark', 5 if k.mid else 3)
            for j in range((17, 6, 3)[k.level]):
                base = mid+(tip-mid)*k.r.uniform(.04, 1.)
                out = trees.unit(base-[0, 3.65, 0])
                up = trees.unit(out*.64+k.r.normal(size=3)*.58+[0, .57, 0])
                if base[1] < 3.29:
                    up[1] = abs(up[1])
                side = trees.frame(k.r, up, out+[0, .35, 0])
                size = k.r.uniform(.56, .73)*(1, 1.53, 1.86)[k.level]
                norm = np.tile(trees.unit(out+up*.41+[0, .31, 0]), (4, 1))
                trees.card(k, base, up, side, size, size, 'lobed' if k.fine else 'bough', norm,
                           [.56, .56, .96, .96], fold=k.fine, flip=bool(j%2))
    elif name == 'net':
        for i in range(6):
            y, r = 2.84+i*.371, 1.381-i*.139
            k.hoop(0, y, 0, r, .007, IRON)
            for j in range(14):
                with k.at(turn=(j+i*.5)*360/14):
                    k.ball(r, y, 0, .038, 'lamp')
                    if k.mid and i < 5:
                        k.rod(IRON, .004, (r, y, 0), (r-.16, y+.371, -.22*(r-.139)))


def overhead(k, name, seed):
    if name in ('wire', 'pennants', 'washing'):
        length = seed/100.
        sag = min(.94, length*.063)
        def y(t):
            return -4*sag*t*(1-t)
        k.tube([(length*t, y(t), 0) for t in np.linspace(0, 1, 19 if k.mid else 8)], .011, BLACK, 6 if k.fine else 4)
        if name == 'pennants':
            for i in range(1, int(length/.58)):
                x = i*.58
                with k.at(x, y(x/length), 0, tilt=k.rand.uniform(-17, 17)):
                    m = k.rand.choice([RED, GREEN, CREAM, NAVY, BLOOM[1]])
                    pts = [(-.216, .006, 0), (.041, -.493, .047), (.216, .006, 0)]
                    k.poly(pts, m)
                    k.poly(pts[::-1], m)
        if name == 'washing':
            for x in (0, length):
                k.rod(IRON, .018, (x, 0, -.41), (x, 0, .02))
            for i in range(5):
                x = (i+1)*length/6
                with k.at(x, y(x/length), 0):
                    k.block(0, -.692, 0, .424, .701, .021, k.rand.choice(PAINT+[CREAM]), 0)
                    for j in BOTH:
                        k.block(.166*j, -.059, 0, .027, .108, .034, WOOD)
        if name == 'wire':
            for j in BOTH:
                with k.at(.377*length, y(.377), 0, turn=j*30):
                    k.rod(CREAM, .006, (0, 0, 0), (.124*j, -.291, 0))
                    k.block(.124*j, -.421, 0, .142, .18, .244, RED, .04)
                    k.block(.124*j, -.434, 0, .147, .041, .257, CREAM)
    elif name == 'flag':
        k.rod(IRON, .02, (0, 0, 0), (0, .75, 1.36))
        k.ball(0, .75, 1.36, .047, GOLD)
        for j, m in enumerate((NAVY, CREAM, RED)):
            z = .441+j*.282
            y = .55*z
            q = [(0, y, z), (0, y+.155, z+.282), (.09, y-.593, z+.282), (.09, y-.748, z)]
            k.poly(q, m)
            k.poly(q[::-1], m)
    elif name == 'football':
        k.ball(0, .115, 0, .117, CREAM)
        for i in range(8):
            with k.at(y=.115, turn=45*i, tilt=(-1)**i*20):
                k.ball(0, 0, .111, .029, BLACK, d=.012)
    elif name == 'crank':
        k.rod(TIN, .013, (0, 0, -.11), (0, 0, .139), (0, -1.03, .139), (.123, -1.093, .139), (.123, -1.242, .139))
        k.pot(.024, -1.248, .13, WOOD, .123, .139)

def ground_bits(k, name):
    if name in ('coal_hole', 'drain', 'grating'):
        if name == 'coal_hole':
            k.pot(.239, 0, .009, IRON)
            k.hoop(0, .012, 0, .214, .006, TIN)
            if k.mid:
                for i in range(10):
                    with k.at(turn=i*36):
                        k.block(0, .011, .124, .009, .004, .132, BLACK, 0)
        else:
            k.block(0, 0, 0, .379, .009, .286, IRON, 0)
            k.block(0, .009, 0, .351, .004, .25, BLACK, 0)
            for x in np.linspace(-.151, .151, 10 if k.fine else 7 if k.mid else 5):
                k.block(x, .012, 0, .013, .005, .261, IRON, 0)
            if name == 'grating':
                for z in np.arange(-.112, .12, .042):
                    k.block(0, .016, z, .353, .003, .009, IRON, 0)
    elif name == 'mat':
        k.block(0, 0, 0, .758, .021, .431, OAK)
        if k.mid:
            for x in np.linspace(-.32, .32, 19 if k.fine else 8):
                k.block(x, .021, 0, .009, .005, .361, WOOD, 0)
    elif name == 'cup':
        k.pot(.049, 0, .108, CREAM, r0=.033)
        k.pot(.05, .059, .043, RED, r0=.044)
        k.pot(.051, .108, .009, CREAM)
        k.pot(.04, .117, .001, OAK)
    elif name == 'paper':
        with k.at(y=.006, tilt=-90):
            k.block(0, -.086, 0, .127, .173, .005, CREAM, .002)
            k.paper('left_01', 0, -.085, .005, .125, .17)
    elif name == 'butts':
        for i in range(11 if k.fine else 4):
            with k.at(k.rand.uniform(-.24, .24), .011, k.rand.uniform(-.127, .127), turn=k.rand.random()*360):
                k.rod(WOOD, .005, (0, 0, 0), (.019, 0, 0))
                k.rod(CREAM, .005, (.019, 0, 0), (.032, 0, 0))
                k.ball(.033, 0, 0, .006, BLACK)
    elif name == 'leaves':
        for i in range(29 if k.fine else 9 if k.mid else 4):
            with k.at(k.rand.uniform(-.285, .285), .008+i*.0005, k.rand.uniform(-.094, .094), turn=k.rand.random()*360):
                m = k.rand.choice([OAK, WOOD, LEAF, BLOOM[1]])
                k.poly([(-.056, 0, 0), (0, .01, .023), (.045, 0, 0), (0, .008, -.029)], m)
                if k.fine:
                    k.rod(OAK, .001, (-.065, .003, 0), (0, .01, 0), (.038, .002, 0))
    elif name == 'wrapper':
        with k.at(y=.032, tilt=-82, roll=19):
            k.block(0, -.072, 0, .093, .154, .046, k.paint, .019)
            for j in BOTH:
                k.block(0, .074*j, 0, .101, .014, .009, TIN, 0)
            k.ball(0, .016, .024, .031, BLOOM[1], .022, .002)
    elif name == 'flat_box':
        k.block(0, 0, 0, .697, .017, .456, WOOD, .004)
        with k.at(y=.009, tilt=-90):
            for i in BOTH:
                k.block(i*.153, -.198, 0, .259, .396, .022, OAK, 0)
            k.paper('label_10', .156, -.023, .014, .232, .16)
    elif name == 'cone':
        k.block(0, 0, 0, .346, .053, .344, BLACK)
        k.pot(.029, .046, .579, RED, r0=.147)
        k.pot(.066, .301, .155, CREAM, r0=.099)
        k.pot(.022, .625, .002, BLACK)
    elif name == 'hopscotch':
        with k.at(y=.011, tilt=-90):
            for i, n in enumerate((1, 2, 3, 4, 5, 7, 6, 8)):
                x, y = ((0, 0), (-1, 1), (1, 1), (0, 2), (-1, 3), (1, 3), (0, 4), (0, 5))[i]
                with k.at(.165*x, .331*y, 0, roll=k.rand.uniform(-3, 3)):
                    if k.mid:
                        k.letters(str(n), 0, -.08, 0, .16, CREAM, lift=0, deep=.001)
                    if k.fine:
                        k.block(0, .146, 0, .264, .005, .002, CREAM, 0)
                    for j in BOTH:
                        k.block(j*.16, -.16, 0, .011, .32, .002, CREAM, 0)
                        k.block(0, j*.16, 0, .32, .009, .002, CREAM, 0)
