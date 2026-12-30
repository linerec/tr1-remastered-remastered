"""Ironwork and moving stock of the Lantern line. Metres of the room."""
import math
import numpy as np
from kit import rgb
from room_kit import RoomKit, SHINY, ALWAYS, LIT

INK = ('gloss', rgb(29, 37, 41))
OAK = ('gloss', rgb(120, 65, 37), SHINY)
RED = ('gloss', rgb(162, 38, 24), SHINY)
JADE = ('gloss', rgb(21, 92, 87), SHINY)
MILK = ('gloss', rgb(227, 215, 184))
GOLD = ('alu', rgb(216, 157, 71), SHINY)
STEEL = ('alu', rgb(168, 175, 173))
BULB = ('gloss', rgb(255, 219, 150), LIT)
NEON = ('gloss', rgb(221, 249, 255), LIT)
TRIM = (('gloss', rgb(127, 35, 31), SHINY), JADE)


def board(k, name, x, y, z, w, h, turn=0, edge=GOLD, flags=0):
    with k.at(x, y, z, turn=turn):
        k.box(-w/2-.025, -h/2-.025, -.04, w/2+.025, h/2+.025, 0, edge)
        k.picture(name, -w/2, -h/2, w/2, h/2, .002, flags=flags)


def cage(k, x, z, turn, to):
    with k.at(x, 0, z, turn=turn):
        for s in (-1, 1):
            a = .84*s
            k.box(a-.08, 0, -1.55, a+.08, 2.55, .035, OAK)
            k.solid(a-.08, -1.55, a+.08, .035, 0, 3, True)
            k.box(a-.09, 0, -.09, a+.09, 2.25, .065, GOLD)
            k.tube([(s*.70, .91, -.2), (s*.70, .91, -1.3)], .026, GOLD)
            with k.at(s*.75, 0, -.75, turn=-90*s):
                for i in range(6):
                    k.box(i*.24-.72, .06, 0, i*.24-.49, 1.93, .012, OAK, bevel=.006)
                k.box(-.50, 1.04, .02, -.31, 1.59, .04, STEEL)
                for y in (1.15, 1.34, 1.48):
                    k.box(-.45, y, .04, -.36, y+.06, .06, BULB if y == 1.34 else INK)
        k.box(-.77, 0, -1.6, .77, 2.42, -1.5, INK)
        k.solid(-.8, -1.61, .8, -1.5, 0, 3, True)
        k.box(-.9, 2.18, -1.55, .9, 2.62, .04, OAK)
        k.box(-.32, 2.14, -1.04, .32, 2.17, -.45, BULB, ao=.32)
        k.lamp(0, 2.04, -.74, (1.3, .95, .58), .14)
        board(k, 'ku_lift', 0, 2.4, .06, 1.25, .26)
        k.floor(-.76, -1.5, .76, 0, .009, 'rubber')
        for side in (-1, 1):
            for back in (False, True):
                a, b = sorted((side*.75, side*.01))
                def lattice():
                    with k.at(z=-1.466 if back else -.03):
                        k.box(a, .03, -.02, a+.04, 2.16, .02, GOLD)
                        k.box(b-.04, .03, -.02, b, 2.16, .02, GOLD)
                        for sign in (-1, 1):
                            starts, ends = [], []
                            for i in range(4):
                                for j in range(5):
                                    u, v = a+i*.185, .045+j*.42
                                    starts.append((u, v+.21-.21*sign, 0))
                                    ends.append((u+.185, v+.21+.21*sign, 0))
                            k.bars(starts, ends, .024, STEEL, .018)
                if back:
                    with k.of(dark=True, shade=False):
                        lattice()
                else:
                    with k.leaf('lift_gate', 0, 0, 0, .73, slide=True, axis=(side, 0, 0)):
                        lattice()
        k.use('lift_'+to, 0, 1, -.69, .62)
        k.mark('lift', 0, 0, -.62)


def spiral(k):
    """48 risers over three turns. The camera traces the inside of the rail."""
    k.floor(-2, -4.35, 2, -.35, 0, 'granite')
    k.floor(-2, -4.35, 2, -.35, 11, INK, up=False)
    k.tube([(0, 0, -2.35), (0, 11, -2.35)], .24, JADE, 16)
    def p(a, y, r):
        return (r*math.sin(a), y, -2.35+r*math.cos(a))
    rail = []
    for i in range(48):
        y, a, b = i*.18, i*math.pi/8, (i+1)*math.pi/8
        path = [p(t, y, r) for r, t in ((.21, a), (1.88, a), (1.88, b), (.21, b))]
        k.slab([(x, z) for x, _, z in path], y, 'granite')
        k.bars([p(a, y-.09, .21)], [p(a, y-.09, 1.88)], .18, JADE, .045)
        k.tube([p(a, y, .21), p(a, y, 1.88)], .018, GOLD)
        k.tube([p(a, y, .65), p(a, y+.95, .65)], .02, INK)
        rail.append(p(a, y+.95, .65))
    k.tube(rail, .042, OAK, 8)
    for i in range(24):
        with k.at(turn=15*i, z=-2.35):
            with k.at(z=-1.92):
                with k.papered('ku_ivory', 1.28, shiny=True):
                    k.rect(-.26, 0, .26, 11, 0, None)
                if i%4 == 0:
                    y = 1.3+i*.37
                    k.box(-.1, y, .02, .1, y+.31, .12, BULB)
                    k.lamp(0, y+.14, .28, (1.3, 1, .6), .15)


def train(k):
    # One double-ended car. The two pairs of sliding leaves travel in separate records.
    k.box(-7.56, -.18, -2.95, 7.56, -.03, 0, INK)
    k.box(-7.47, -.035, -2.91, 7.47, .008, -.03, ('gloss', rgb(133, 114, 92)))
    k.box(-7.63, 2.19, -2.98, 7.63, 2.42, .02, JADE, bevel=.08)
    k.box(-7.5, 2.42, -2.75, 7.5, 2.6, -.24, STEEL, bevel=.088)
    k.box(-7.4, 2.6, -2.4, 7.4, 2.71, -.6, ('alu', rgb(113, 126, 123)))
    k.box(-7.5, 0, -2.96, 7.5, 2.2, -2.88, MILK)
    for x in range(-6, 7, 2):
        k.box(x-.83, 1, -2.87, x+.83, 2, -2.85, INK)
        k.box(x-.67, 2.14, -1.71, x+.67, 2.2, -1.27, BULB, ao=.34)
        k.tube([(x, 0, -2.12), (x, 2.21, -2.12)], .03, GOLD)
    k.box(-7.45, 0, -2.87, 7.45, .46, -2.25, JADE)
    k.box(-7.45, .46, -2.87, 7.45, .99, -2.7, JADE)
    for a, b in ((-7.5, -3.75), (-2.25, 2.25), (3.75, 7.5)):
        k.box(a, 0, -.12, b, .83, 0, JADE)
        k.box(a, .78, 0, b, .835, .014, GOLD)
        k.box(a, .84, -.12, b, 1.01, 0, MILK)
        k.box(a, 1.96, -.12, b, 2.19, 0, MILK)
        for x in np.linspace(a+.12, b-.12, 4):
            k.box(x-.12, .8, -.12, x+.12, 2, 0, MILK)
            k.box(x-.143, 1, -.045, x+.143, 1.98, -.013, INK)
        k.box(a, 1, -.045, b, 1.035, -.013, INK)
        k.box(a, 1.93, -.045, b, 1.98, -.013, INK)
        k.box(a, 1.74, -.045, b, 1.77, -.013, STEEL)
    board(k, 'ku_k', 0, .45, .02, .37, .47)
    for s in (-1, 1):
        with k.at(s*7.5, 0, -1.48, turn=s*90):
            k.box(-1.48, 0, -.06, 1.48, 2.37, .07, RED, bevel=.06)
            k.box(-1.32, .96, .066, 1.32, 2.1, .09, INK)
            k.box(-.37, .01, .086, .37, 2.14, .11, RED)
            k.box(-.32, 1.03, .11, .32, 1.99, .12, INK)
            for x in (-1, 1):
                with k.at(x, .46, .07, tilt=90):
                    k.lathe([(.19, 0), (.16, .075)], 12, STEEL)
                    k.lathe([(.134, .075), (.125, .10)], 12, BULB)
        k.box(s*5-1.2, -.5, -2.44, s*5+1.2, -.18, -.52, INK)


def doors(k, s):
    for x in (-3, 3):
        a, b = sorted((x, x+s*.75))
        k.box(a, .015, -.048, b, .91, 0, RED)
        k.box(a, 1.91, -.048, b, 2.2, 0, RED)
        for u in (a+.065, b-.065):
            k.box(u-.065, .9, -.048, u+.065, 1.94, 0, RED)
            k.box(u-.014, .04, 0, u+.014, 2.15, .01, INK)


def models():
    out = {}
    def make(name):
        k = RoomKit(None)
        out['ku_'+name] = k
        return k
    train(make('stock'))
    doors(make('left'), -1)
    doors(make('right'), 1)
    for i in range(2):
        for m in range(17):
            make(f'dot{i}{m}').picture(f'ku_dot{i}{m}', -1.27, -.195, 1.27, .195, .01, flags=LIT)
    k = make('mouse')
    k.lathe([(.045, .012), (.056, .04), (.02, .07)], 8, OAK)
    k.tube([(0, .036, 0), (.09, .019, 0)], .026, OAK)
    k.tube([(0, .024, 0), (-.09, .006, -.03), (-.18, .006, .02)], .006, MILK)
    for s in (-1, 1):
        k.box(.029, .049, s*.028-.008, .049, .071, s*.028+.008, OAK)
    k = make('paper')
    k.box(-.13, 0, -.11, .13, .005, .11, MILK)
    for j in range(5):
        k.box(-.1, .005, -.09+j*.022, .095, .006, -.08+j*.022, INK)
    k = make('beam')
    with k.at(turn=90):
        for x in (-1, 1):
            with k.at(x, 0, 0, tilt=90):
                k.lathe([(.14, 0), (.14, .025)], 12, BULB)
    return out


def wayside(out):
    k = RoomKit(None)
    out['ku_wire'] = k
    for j in range(4):
        k.tube([(-3, .74+j*.113, 0), (0, .71+j*.113, .04), (3, .74+j*.113, 0)], .044, STEEL if j==1 else INK)
    k.box(-.06, .66, .08, .06, 2.24, .15, INK)
    k.box(-.12, 1.57, .16, .12, 1.96, .23, ('gloss', rgb(218, 163, 94), ALWAYS))
    for i in range(3):
        k = RoomKit(None)
        out['ku_stop'+str(i)] = k
        with k.papered('ku_ivory', 1.28, rgb(135, 126, 96) if i==2 else 0xffffffff, shiny=True):
            k.rect(-7.5, 0, 7.5, 3, 0, None)
        k.box(-7.5, .05, 0, 7.5, .9, .07, GOLD if i==2 else TRIM[i%2])
        k.box(-7.5, 1.81, 0, 7.5, 2.09, .06, TRIM[i%2])
        for x in ((0,) if i==2 else (-5, 0, 5)):
            board(k, 'ku_head'+str(i), x, 1.56, .13, 2.26, .43, flags=0)
            if i!=2 or x==0:
                k.box(x-.38, 1.86, .03, x+.38, 1.98, .29, BULB, ao=.23)
    return out


def fittings(out):
    for name, height, width in [('ku_hour', .2, .025), ('ku_min', .285, .014)]:
        k = RoomKit(None)
        out[name] = k
        k.box(-width, -.045, 0, width, height, .01, INK)
    for name in ('ku_single', 'ku_return'):
        k = RoomKit(None)
        out[name] = k
        k.box(-.082, 0, -.041, .082, .005, .041, MILK)
        if name == 'ku_return':
            k.lying('ku_slip', -.08, -.04, .08, .04, .006)
        else:
            k.box(-.08, .005, .012, .08, .007, .026, OAK)
    return out
