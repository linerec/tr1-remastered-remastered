"""Pennington & Son: a shop as deep as a counter, and behind its arch the bakehouse, where the day begins at four. The bread itself is
the game's: it comes at six and has gone by three (Dressed in src/city_rooms_trade_bakery.inl; the marks pn_s0 .. pn_s4 are its shelves)."""
import math
import os
from random import Random

import numpy as np

import paint_b_shop  # noqa: F401
import paint_pubs  # noqa: F401
import paint_trade_bakery  # noqa: F401
import things_b_news  # noqa: F401
import things_d  # noqa: F401
import things_trade_bakery  # noqa: F401
from things_card import hang_shut
from kit import arch, rect, rgb, strokes
from room_kit import FRONT, LIT, SHINY, WALL
from room_parts import door_frame, door_leaf, frame, front_wall, glazed, hole, plain_door, shelf, skirting, steps_out

G = 'gloss'
TEAL, DUCK, CREAM = (G, rgb(36, 66, 74), SHINY), (G, rgb(158, 192, 188), SHINY), (G, rgb(242, 234, 214), SHINY)
PALE, SEA = rgb(255, 248, 230), rgb(164, 200, 196)
MARBLE, WOOD, OAK = (G, rgb(226, 224, 218), SHINY), ('oak', rgb(206, 160, 108), SHINY), ('oak', rgb(122, 82, 52), SHINY)
IRON = (G, rgb(34, 34, 38))
BULB, TUBE, FIRE = (1., .77, .52), (.88, 1., .94), (1., .42, .12)
SHELVES, SLOTS, SLOT = 5, 5, .625                             # what C++ counts on as well


DAY = ((5., 0.), (6., .75), (6.6, .94), (7.7, .94), (9., .55), (9.8, .42), (10.2, .80), (11.5, .72), (13.2, .28), (14.2, .10), (15., 0.))
KIND = ('tin', 'bloom', 'cott', 'cob', 'plait')


def share(hour):
    """How much of the bread there is at an hour: the oven gives twice, the town takes all day. The same in city_rooms_trade_bakery.inl."""
    return float(np.interp(hour, *zip(*DAY)))


def demo(k, hour):
    """What the game puts there, for a picture without the game (ROOM_DEMO=7.5)."""
    m = {n: (p, -1000.-q) for n, p, q in k.uses if q < -500}

    def put(name, mark, x=0., y=0., z=0., tilt=0., turn=0.):
        p, yaw = m[mark]
        with k.at(*p, turn=yaw):
            with k.at(x, y, z, tilt=tilt, turn=turn):
                k.put(name, 0, 0, 0)
    left = round(75*share(hour))
    for i in range(5):
        for j in range(5):
            n = sum((i*15+j*3+q)*29 % 75 < left for q in range(3))
            if n:
                put(f'pn_{KIND[i]}{n}{"ab"[(i+j) % 2]}', f'pn_s{i}', SLOT*j, tilt=7)
    if not left:
        put('pn_sold', 'pn_s2', SLOT*1.5, .02, .08)
    q = share(hour)
    for i, n in enumerate(('pn_rolls' if q > .5 else 'pn_rolls_half' if q > .06 else 'pn_tray', 'pn_cakes' if q > .1 else 'pn_tray', 'pn_pasties' if q > .2 else 'pn_tray', 'pn_cakes' if q > .3 else 'pn_tray')):
        put(n, f'pn_c{i}')
    if q > .15:
        for i, n in enumerate(('pn_cob3a', 'pn_bloom3a', 'pn_rolls', 'pn_cott2a', 'pn_plait3b', 'pn_batons')):
            put(n, f'pn_w{i}')
    for i in range(3):
        for j in range(0, 9, 3 if hour < 12 else 9):
            put('pn_rolls' if hour < 12 and (i+j) % 2 == 0 else 'pn_tray', f'pn_r{i}', 0, .155*(j+i % 2))
    put('pn_ovendoor', 'pn_door')
    (p, yaw), q = m['pn_clock'], hour % 12
    for n, a, z in (('d_hand_h', q/12, 0), ('d_hand_m', q % 1, .006)):
        with k.at(*p, turn=yaw):
            k.put(n, 0, 0, z, roll=-360*a, scale=.43)
    if hour < 4 or hour > 20:
        put('pn_night', 'pn_night')
    put('pn_pane2' if 8 < hour < 17 else 'pn_pane1' if 6 < hour < 19 else 'pn_pane0', 'pn_light')
    put('pn_bag', 'pn_ledge0')
    put('pn_roll1' if 5 < hour < 20 else 'pn_roll3', 'pn_ledge0', 0, .006)
    put('pn_sparrow0', 'pn_ledge0', .20, 0, -.06, turn=-50)


def pennington(k):
    with k.papered('pn_floor', 1.1, shiny=True):
        _shop(k)
        if os.environ.get('ROOM_DEMO'):
            demo(k, 23. if os.environ['ROOM_DEMO'] == 'night' else float(os.environ['ROOM_DEMO']))


def _tiles(k, a, b, y0, y1, c, z=.0, t=.006):
    """Glazed tiles in a wall's frame: the city's own white ones under a colour."""
    k.box(a, y0, z, b, y1, z+t, ('metro', c, SHINY), 'b')


def _shop(k):
    s, r = k.site, Random(7)
    w, d = s.w, s.d
    h = min(s.h, 3.15)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    zp, zo = zf-4.25, zb+1.25                                 # the wall with the arch; the face of the oven
    k.marks.update(eye=(.4, 1.5, zf-1.6), name='Pennington & Son', height=h)
    k.mark('keeper_oldman', 0, 0, 0)
    k.mark('steam', 0, 0, 0)
    dx = float(np.clip(s.door, x1-1.20, x1-.78))
    door, over = hole(dx-.48, 0, dx+.48, 2.18), hole(dx-.48, 2.27, dx+.48, 2.62)
    show = hole(x0+.14, .66, dx-.68, 2.62)
    stone = ('stucco', rgb(232, 222, 198))

    # ------------------------------------------------------------------------------------------ the front
    front_wall(k, [door, over, show], TEAL, y1=2.78)
    front_wall(k, [], stone, y0=2.78)
    with k.of(group=FRONT):
        c = (s.left+s.right)/2
        fw = min(6.2, s.right-s.left-.24)
        fh = fw*104/1024
        k.box(s.left, 2.78, 0, s.right, 2.88, .16, TEAL, 'b', bevel=.02)
        k.box(s.left, 2.88, 0, s.right, 2.92+fh, .07, TEAL, 'b')
        k.picture('pn_fascia', c-fw/2, 2.90, c+fw/2, 2.90+fh, .073, flags=SHINY)
        k.box(s.left, 2.92+fh, 0, s.right, 3.03+fh, .24, TEAL, 'b', bevel=.03)
        with k.at(c, 2.72, .13, roll=90):                     # the blind, rolled up since the summer of whichever year
            n = 26
            for i in range(n):
                y = -fw/2+.2+(fw-.4)*i/n
                k.lathe([(.062, y), (.062, y+(fw-.4)/n)], 10, ('cloth', rgb(70, 118, 126) if i % 2 else rgb(238, 232, 214)), cap=False)
        for x in (c-1.7, c, c+1.7):                           # lamps on necks
            k.tube([(x, 3.03+fh, .10), (x, 3.16+fh, .20), (x, 3.16+fh, .52), (x, 3.06+fh, .60)], .011, 'gilt', 6)
            k.lathe([(.095, -.05), (.05, .03), (.016, .07)], 12, TEAL, (x, 3.02+fh, .60), cap=False)
            k.lathe([(0, -.045), (.03, -.03), (.02, .02)], 8, ('stucco', rgb(255, 226, 176), LIT), (x, 3.02+fh, .60), ao=.8, cap=False)
            k.lamp(x, 2.95+fh, .62, [v*.85 for v in BULB], .05, (0, -.75, -.66), .0, .6)
        for x in (s.left+.10, dx-.58, dx+.58, s.right-.10):
            k.box(x-.085, s.foot, 0, x+.085, 2.78, .06, TEAL, 'b', bevel=.014)
            k.box(x-.05, .32, .06, x+.05, 2.56, .068, (G, rgb(52, 88, 96), SHINY), 'b')
            k.box(x-.10, s.foot, 0, x+.10, .22, .085, TEAL, 'b', bevel=.014)
        a, b = show.lo[0]-.03, show.hi[0]+.03
        k.box(a, s.foot, 0, b, .60, .02, CREAM, 'b')          # under the window: tiles, an ear of wheat in them
        _tiles(k, a, b, .02, .60, SEA, .02, .008)
        m = (a+b)/2
        for i in range(9):
            for q in (-1, 1):
                with k.at(m+q*(.020+.006*i), .16+.040*i, .0285, roll=-q*28):
                    k.box(-.011, 0, 0, .011, .040, .003, 'gilt', 'b')
        k.box(m-.004, .06, .028, m+.004, .50, .031, 'gilt', 'b')
    door_frame(k, door, TEAL, step='slate')
    steps_out(k, door, 'slate')
    glazed(k, show, TEAL, cols=3, z=-.12, bar=.045, rim=.055, sill=MARBLE, clear=.82, transoms=(2.22,))
    glazed(k, over, TEAL, cols=1, z=-.12, rim=.045, clear=.82)
    i = door_leaf(k, door, TEAL, glass=(.86, 2.04), left=False, panels=1)
    with k.of(group=f'leaf{i}', dark=True, shade=False):
        k.picture('pn_open', dx-.15, 1.46, dx+.15, 1.46+.214, -.0945)
        k.quads([[(dx+.15, 1.46, -.0955), (dx-.15, 1.46, -.0955), (dx-.15, 1.674, -.0955), (dx+.15, 1.674, -.0955)]], ('stucco', rgb(236, 230, 212)))
    hang_shut(k, 'pn', dx, 1.46, -.0910)
    k.use('door', dx, 1.0, -.4)

    # ------------------------------------------------------------------------------------------ the shop
    k.floor(x0, zp, x1, zf, 0, None)
    plaster = ('stucco', rgb(240, 230, 204))
    k.floor(x0, zp, x1, zf, h, ('stucco', rgb(236, 230, 214)), up=False)
    long = zf-zp
    zm = (zf+zp)/2
    for sg, x in ((1, x0), (-1, x1)):
        with k.at(x, 0, zm, turn=90*sg):
            k.plate([(-long/2, 0), (long/2, 0), (long/2, h), (-long/2, h)], [], -.2, 0, plaster)
            _tiles(k, -long/2, long/2, .12, 1.32, PALE)
            k.box(-long/2, 1.32, 0, long/2, 1.395, .010, DUCK, 'b')
            k.box(-long/2, 1.395, 0, long/2, 1.425, .022, TEAL, 'b', bevel=.006)
            k.box(-long/2, 0, 0, long/2, .12, .02, TEAL, 'bd')
            k.box(-long/2, h-.09, 0, long/2, h, .06, ('stucco', rgb(238, 232, 216)), 'bu', bevel=.02)
    with k.against('front'):
        k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in (door, show, over)], -.10, 0, plaster)
        skirting(k, w, TEAL, .12, [(-dx-.54, -dx+.54)])
    # the wall with the arch, and through it the other half of the house
    way = arch(1.72 if x1 > 2.5 else x1-.95, 0, 1.44, 2.44, .42)
    with k.at(0, 0, zp):
        k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [way], -.21, 0, plaster, reveal=CREAM)
        a, b = -w/2, way.lo[0]-.06
        _tiles(k, a, b, .12, 1.0, PALE)
        k.box(a, 0, 0, b, .12, .02, TEAL, 'bd')
        edge = way.grown(.075)
        k.plate(edge, [way], 0, .020, DUCK, edge=True)
    k.solid(-w/2, zp-.22, way.lo[0], zp, 0, h, True)
    k.solid(way.hi[0], zp-.22, w/2, zp, 0, h, True)
    k.solid(way.lo[0], zp-.22, way.hi[0], zp, 2.2, h, True)
    # shelves for bread, slats of beech one can see the wall through
    sa = x0+.12
    sb = sa+SLOTS*SLOT+.02
    with k.at(0, 0, zp):
        for x in (sa-.02, (sa+sb)/2, sb):
            k.box(x-.014, .86, 0, x+.014, 2.66, .30, WOOD, 'b', bevel=.004)
        for i in range(SHELVES):
            y = 1.00+.335*i
            with k.at(0, y, .01, tilt=7):
                k.boxes([(sa, -.018, .012+.062*j, sb-.01, 0, .062+.062*j) for j in range(5)], WOOD, '')
                k.box(sa, -.018, .315, sb-.01, .022, .330, WOOD, 'b')
                k.mark(f'pn_s{i}', sa+SLOT/2, .001, .165)
                t = i
                k.box(sa+.24, -.030, .331, sa+.24+.21, .026, .333, ('stucco', rgb(250, 246, 232)), 'b')
                k.picture(f'pn_t{t}', sa+.245, -.028, sa+.445, .025, .3352)
        k.box(sa-.04, 2.66, 0, sb+.02, 2.69, .34, WOOD, 'b', bevel=.006)
        for i in range(4):                                    # tins of the old kind, and what the show gave them
            k.box(sa+.10+.19*i, 2.69, .10, sa+.24+.19*i, 2.69+.12, .30, ('steel', rgb(120, 116, 110)), '', bevel=.01)
        frame(k, 'pn_award', sa+1.35, 2.90, .20, .26, OAK, z=.02, border=.02)
        k.solid(sa-.04, 0, sb+.02, .34, .8, 2.7)
        k.box(sa-.03, .12, 0, sb, .84, .26, OAK, 'bd', bevel=.006)          # drawers for paper and string
        k.boxes([(sa+.02+j*(sb-sa-.03)/5, .18+.31*i, .26, sa+(j+1)*(sb-sa-.03)/5-.02, .45+.31*i, .272) for i in range(2) for j in range(5)], ('oak', rgb(138, 94, 60), SHINY), 'b')
        k.boxes([(sa+(j+.5)*(sb-sa-.03)/5-.03, .31+.31*i, .272, sa+(j+.5)*(sb-sa-.03)/5+.03, .325+.31*i, .29) for i in range(2) for j in range(5)], 'gilt', 'b')
        k.solid(sa-.04, 0, sb, .28, 0, .9)
    # ---- the counter: marble on duck-egg tiles, a glass case, a till that has to be spoken to
    ca, cb, cf, cz = x0, way.lo[0]-.10, zf-2.30, zf-2.92
    k.box(ca, .10, cz, cb, .90, cf, OAK, 'd', bevel=.006)
    k.box(ca, 0, cz+.04, cb, .10, cf-.05, TEAL, 'd')
    with k.at(0, 0, cf):
        _tiles(k, ca+.03, cb-.03, .16, .84, SEA)
        for i in range(int((cb-ca)/.565)):                    # a flower of four tiles, again and again
            m = ca+.32+.565*i
            with k.at(m, .50, .0072, roll=45):
                k.box(-.06, -.06, 0, .06, .06, .002, (G, rgb(232, 190, 90), SHINY), 'b')
                k.box(-.025, -.025, .002, .025, .025, .004, TEAL, 'b')
    k.box(ca, .90, cz-.03, cb+.04, .94, cf+.05, MARBLE, '', bevel=.010)
    k.solid(ca, cz, cb+.02, cf+.04, 0, .98)
    # the case
    ga, gb = ca+.16, ca+1.62
    gz0, gz1 = cz+.10, cf-.06
    for y in (.945, 1.185):
        k.box(ga, y-.006, gz0, gb, y, gz1, 'glass' if y > 1 else MARBLE)
    for x in (ga, gb):
        for z in (gz0, gz1):
            k.box(x-.008, .94, z-.008, x+.008, 1.44, z+.008, 'gilt', 'd')
    k.boxes([(ga-.01, 1.44, gz0-.01, gb+.01, 1.452, gz0+.014), (ga-.01, 1.44, gz1-.014, gb+.01, 1.452, gz1+.01), (ga-.01, 1.44, gz0+.014, ga+.014, 1.452, gz1-.014), (gb-.014, 1.44, gz0+.014, gb+.01, 1.452, gz1-.014)], 'gilt')
    k.quads([[(ga+.014, 1.447, gz1-.014), (gb-.014, 1.447, gz1-.014), (gb-.014, 1.447, gz0+.014), (ga+.014, 1.447, gz0+.014)]], 'glass')
    k.quads([[(ga, .945, gz1), (gb, .945, gz1), (gb, 1.44, gz1), (ga, 1.44, gz1)], [(gb, .945, gz1), (gb, .945, gz0), (gb, 1.44, gz0), (gb, 1.44, gz1)], [(ga, .945, gz0), (ga, .945, gz1), (ga, 1.44, gz1), (ga, 1.44, gz0)]], 'glass')
    k.tube([(ga+.03, 1.43, gz1-.03), (gb-.03, 1.43, gz1-.03)], .008, ('stucco', rgb(255, 240, 210), LIT), 6, ao=.5)
    k.lamp((ga+gb)/2, 1.40, gz1-.06, [v*.35 for v in BULB], .06)
    for i in range(2):                                        # C++ puts cakes and pasties here
        for j, y in enumerate((.946, 1.186)):
            k.mark(f'pn_c{i*2+j}', ga+.38+.70*i, y, (gz0+gz1)/2)
    k.put('pn_till', cb-.32, .94, (cz+cf)/2-.02, 180)
    k.put('scale_b', cb-.86, .94, (cz+cf)/2-.06, 180)
    k.mark('pn_desk', cb-.62, .941, cf-.12, 0)
    k.put('charity', cb-.10, .94, cf-.10, 12)
    with k.at(cb-1.22, .941, cf-.10, turn=8, tilt=-14):
        k.box(-.084, 0, -.005, .084, .108, -.0025, CREAM)
        k.picture('pn_change', -.084, 0, .084, .108, 0)
    k.lathe([(.008, 0), (.006, .02), (.006, .22), (0, .222)], 8, 'gilt', (ga+1.60, .94, cz+.12), cap=False)      # a spike of orders
    for i in range(6):
        k.box(ga+1.56, .96+.012*i, cz+.08, ga+1.64, .9615+.012*i, cz+.17, ('stucco', rgb(246, 242, 226) if i % 2 else rgb(236, 222, 190)), 'd')
    # the gate beside it: low, with a card on it
    gx0, gx1 = cb+.04, x1
    k.boxes([(gx0+.03+.105*i, .12, cz+.30, gx0+.03+.105*i+.092, .92, cz+.325) for i in range(int((gx1-gx0-.05)/.105))], TEAL, 'd')
    for y in (.22, .78):
        k.box(gx0, y, cz+.27, gx1, y+.08, cz+.30, TEAL)
    k.box(gx0, .92, cz+.25, gx1, .955, cz+.37, OAK, bevel=.008)
    k.picture('pn_gate', (gx0+gx1)/2-.21, .56, (gx0+gx1)/2+.21, .56+.42*64/220, cz+.3275)
    k.solid(gx0, cz+.24, gx1, cz+.38, 0, .96)
    # ---- the window: steps of marble on the left for what is to be admired, a ledge on the right for whoever cannot wait
    la = dx-1.66                                              # where the steps end and the ledge begins
    k.box(x0, 0, zf-.62, la, .72, zf, OAK, 'd', bevel=.006)
    k.box(x0, .72, zf-.62, la+.02, .75, zf, MARBLE, 'd')
    for i, (hh, dd) in enumerate(((.90, .44), (1.05, .24))):
        k.box(x0+.02, .75, zf-dd, la-.02, hh, zf-.02 if i else zf-.22, MARBLE, 'd', bevel=.004)
    k.solid(x0, zf-.64, la+.02, zf, 0, 1.0)
    for i in range(3):
        k.mark(f'pn_w{i}', x0+.52+.68*i, .751, zf-.52)
        k.mark(f'pn_w{i+3}', x0+.52+.68*i, 1.051, zf-.13)
    # a sheaf of wheat, baked for the harvest supper of 1987 and varnished
    with k.at(x0+1.18, .90, zf-.34, tilt=-8):
        q = Random(3)
        for i in range(26):
            a = (i-12.5)*3.1
            with k.at(0, .13, 0, roll=-a, turn=q.uniform(-6, 6)):
                with k.papered('crust_pn', .2, rgb(206, 132, 68)):
                    k.tube([(0, -.13, 0), (0, .10+.05*q.random(), .004)], .0055, None, 5)
                    k.lathe([(.002, .10), (.012, .13), (.010, .17), (.001, .20)], 6, None, (0, .02+.03*q.random(), .006), cap=False)
        with k.papered('crust_pn', .2, rgb(190, 116, 56)):
            k.tube([(-.075, .115, .012), (0, .105, .028), (.075, .115, .012)], .013, None, 6)
    k.box(la+.06, .985, zf-.36, dx-.70, 1.02, zf-.01, MARBLE, '', bevel=.008)
    for x in (la+.14, dx-.80):
        k.tube([(x, .985, zf-.30), (x, .74, zf-.03)], .012, 'gilt', 7)
    k.mark('pn_ledge0', (la+dx-.64)/2, 1.0205, zf-.17, 180)
    k.put('stool_bar', (la+dx-.64)/2, 0, zf-.66, 0, tint=rgb(70, 118, 126))
    k.drum((la+dx-.64)/2, zf-.66, .17, 0, .8)
    k.use('pn_ledge', (la+dx-.64)/2, 1.0, zf-.62, .95)
    # ---- on the walls
    with k.at(x0, 0, zm, turn=90):
        frame(k, 'pn_queue', .55, 1.86, .60, .38, OAK, border=.03)
        k.mark('pn_night', .55, 1.86, 0)
        k.tube([(.55, 2.10, 0), (.55, 2.175, .06), (.55, 2.17, .15)], .006, 'gilt', 6)        # and a lamp of its own over it
        with k.at(.55, 2.165, .15, roll=90):
            k.lathe([(0, -.15), (.017, -.15), (.017, .15), (0, .15)], 10, 'gilt', cap=False, arc=.5, a0=-math.pi/2)
        k.picture('pn_prices', -.86, 1.52, -.42, 2.094, .012)
        k.box(-.875, 1.505, 0, -.405, 2.109, .010, OAK, 'b')
        k.use('pn_photo', .55, 1.6, .5, .9)
    with k.at(x1, 0, zm, turn=-90):
        frame(k, 'calendar97', .10, 1.80, .24, .33, (G, rgb(230, 226, 214)), border=.004)
        k.put('coat', 1.15, 1.92, .02, 0, tint=rgb(226, 222, 212))
        k.box(.95, 1.90, 0, 1.55, 1.98, .025, OAK, 'b', bevel=.006)
        for i in range(3):
            k.tube([(1.02+.22*i, 1.94, .02), (1.02+.22*i, 1.92, .08), (1.02+.22*i, 1.97, .09)], .006, 'gilt', 5)
    k.box(dx-.55, .001, zf-.95, dx+.55, .013, zf-.10, ('cloth', rgb(120, 96, 66)), 'd')
    # ---- who comes and who serves
    for i, (x, z) in enumerate(((cb-.55, cf+.40), (cb-1.20, cf+.46), (cb-1.85, cf+.42), (cb-2.45, cf+.50))):
        if x > x0+.3:
            k.seat('queue', x, z, 180 if i < 2 else 150, 'ActWait')
    k.seat('serve', cb-.55, cz-.34, 0, 'ActStand', post='counter')
    k.seat('serve', ca+1.05, cz-.36, 0, 'ActStand', post='keeper')
    k.use('h_pn_roll', cb-.62, 1.1, cf-.05, 1.25)
    k.use('h_pn_ask', cb-.80, 1.1, cf-.05, 1.25)
    k.use('pn_talk', cb-.55, 1.2, cz-.3, 11.9)
    k.use('pn_oven', (gx0+gx1)/2, 1.0, cz+.40, .85)

    # ------------------------------------------------------------------------------------------ the bakehouse
    z1 = zp-.22
    with k.papered('pn_quarry', 1.2):
        k.floor(x0, zb, x1, z1, 0, None)
    k.floor(x0, zb, x1, z1, h, ('stucco', rgb(222, 214, 196)), up=False)
    white = rgb(246, 242, 232)
    zc, l2 = (z1+zb)/2, z1-zb
    with k.papered('brick_painted', 1.35, white):
        with k.at(0, 0, z1, turn=180):                        # the back of the wall with the arch
            k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [way.__class__(way.p[::-1]*(-1, 1))], -.01, 0, None)
        for sg, x in ((1, x0), (-1, x1)):
            with k.at(x, 0, zc, turn=90*sg):
                k.plate([(-l2/2, 0), (l2/2, 0), (l2/2, h), (-l2/2, h)], [], -.2, 0, None)
        ox0 = -.55                                            # the oven begins here; left of it one gets to the yard
        light = rect((x0+ox0)/2, 1.42, 1.72, .74)
        with k.against('back'):
            k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [light], -.14, 0, None)
    with k.against('back'):                                   # whitened glass to the yard
        q = light
        k.box(q.lo[0]-.02, q.lo[1]-.03, -.14, q.hi[0]+.02, q.lo[1]+.002, .05, ('concrete', rgb(210, 204, 190)), 'b')
        k.boxes([(q.lo[0]+.02+.56*i, q.lo[1], -.135, q.lo[0]+.05+.56*i, q.hi[1], -.10) for i in range(4)]+[(q.lo[0], q.lo[1]+.35, -.135, q.hi[0], q.lo[1]+.38, -.10)], TEAL, 'b')
        k.rect(q.lo[0], q.lo[1], q.hi[0], q.hi[1], -.139, ('stucco', rgb(150, 156, 160)))
        k.mark('pn_light', q.c[0], q.lo[1], -.134)
    with k.at((x0+ox0)/2, 0, zb-.10, turn=180):               # its sky, for the light of the room: it faces out
        k.window(-.86, 1.42, .86, 2.16, 0, -1, .75)
    # beams
    for z in np.arange(z1-1.4, zb+.6, -1.75):
        k.box(x0, h-.20, z-.09, x1, h, z+.09, ('oak', rgb(214, 206, 188)), 'ulr', bevel=.015)
    # ---- the oven: white glazed brick, iron, two decks. 1911, and never cold since
    oc = 1.36
    up, low = rect(oc, 1.34, 1.16, .35), rect(oc, .74, 1.16, .35)
    with k.at(0, 0, zo):
        k.plate([(ox0, 0), (x1, 0), (x1, h), (ox0, h)], [up, low], -.10, 0, ('metro', rgb(250, 242, 222), SHINY), reveal=IRON)
        for t in (up, low):
            k.plate(t.grown(.075), [t], 0, .030, IRON, edge=True)
        for y in (1.20, 1.98):
            k.box(ox0, y, .010, x1, y+.055, .024, IRON, 'b')
        for x in (ox0+.05, x1-.05):
            k.box(x-.03, 0, .010, x+.03, h, .026, IRON, 'b')
        k.put('pn_embers', oc, 1.345, -.005)
        with k.at(oc, .745, .022):
            k.put('pn_ovendoor', 0, 0, 0)
        k.mark('pn_door', oc, 1.345, .022)
        with k.at(oc+.86, 1.60, .024, tilt=90):               # how hot it is; it has never been wrong and never been checked
            k.lathe([(.088, 0), (.088, .03), (.080, .034), (.078, .030)], 24, 'gilt', cap=False)
        with k.at(oc+.86, 1.60, .024):
            c_ = [(.0785*math.cos(a), .0785*math.sin(a), .031) for a in np.linspace(0, math.tau, 25)[:-1]]
            k.poly(c_, ('@pn_heat', None), uv=np.array([(.5+p[0]/.165, .5-p[1]/.165) for p in c_]))
            with k.at(0, 0, .034, roll=-68):                  # it has pointed there since the war
                k.box(-.0035, -.018, 0, .0035, .056, .002, (G, rgb(190, 30, 26)), 'b')
            with k.at(0, 0, .034, tilt=90):
                k.lathe([(.007, 0), (.007, .004), (0, .005)], 10, 'gilt', cap=False)
        k.box(oc-.30, 2.10, .012, oc+.30, 2.24, .024, IRON, 'b')
        for ln in strokes('1911', .085)[0]:
            k.line([(oc+a, 2.128+b, .028) for a, b in ln], .012, 'gilt', .006, up=(0, 0, 1))
        with k.at(.12, 2.42, .012):                            # the clock everybody in the shop sees through the arch
            c_ = [(.20*math.cos(a), .20*math.sin(a), .03) for a in np.linspace(0, math.tau, 33)[:-1]]
            k.poly(c_, ('@pn_clock', None), uv=np.array([(.5+p[0]/.41, .5-p[1]/.41) for p in c_]))
            with k.at(0, 0, 0, tilt=90):
                k.lathe([(.215, 0), (.215, .035), (.200, .040), (.198, .030)], 28, IRON, cap=False)
            k.mark('pn_clock', 0, 0, .032)
        k.box(oc-.75, .60, .03, oc+.75, .63, .30, ('steel', rgb(150, 150, 150)), 'b')
        k.solid(ox0, -1.3, x1, .06, 0, h, True)
    with k.at(ox0, 0, zo, turn=-90):                          # its flank, towards the yard door
        with k.papered('brick_painted', 1.35, white):
            k.plate([(-1.25, 0), (0, 0), (0, h), (-1.25, h)], [], -.1, 0, None)
    k.lamp(oc, 1.50, zo+.45, [v*.55 for v in FIRE], .16)
    k.put('pn_peel', x1-.20, 2.08, zo+.70, 0, roll=90)
    k.put('pn_peel', x1-.10, 2.30, zo+.55, 0, roll=90)
    for y in (2.02, 2.26):
        for z in (zo+.80, zo+2.4):
            k.box(x1-.28, y, z-.02, x1, y+.03, z+.02, IRON)
    # ---- the table, and who works at it
    tz = (z1+zo)/2-.35
    k.put('pn_table', -.62, 0, tz, 90)
    k.solid(-.62-.42, tz-1.25, -.62+.42, tz+1.25, 0, .9)
    k.seat('work', .12, tz+.55, -90, 'ActWork', post='kitchen')
    k.seat('work', -1.36, tz-.45, 90, 'ActWork', post='kitchen')
    k.mark('pn_peel', oc, 1.352, zo+.05, 0)
    # ---- along the left wall: the mixer, racks, a sink; along the right one: flour
    k.put('pn_mixer', x0+.62, 0, z1-.82, 90)
    k.solid(x0+.05, z1-1.30, x0+1.20, z1-.36, 0, 1.2)
    for i in range(3):
        z = z1-1.95-.72*i
        k.put('pn_rack', x0+.28, 0, z, 90)
        k.mark(f'pn_r{i}', x0+.28, .20, z, 90)
        k.solid(x0+.04, z-.33, x0+.52, z+.33, 0, 1.7)
    for i, z in enumerate((z1-.62, z1-1.48)):
        k.put('pn_sacks', x1-.30, 0, z, 90, tilt=0)
        k.solid(x1-.56, z-.38, x1-.03, z+.38, 0, .7)
    k.put('pn_sacks', x1-.30, 0, z1-2.34, -84, scale=.98)
    k.solid(x1-.56, z1-2.72, x1-.03, z1-1.96, 0, .7)
    with k.at(x1, 0, zc, turn=-90):
        # x of this frame: from the back to the street
        a = l2/2-1.3
        k.picture('pn_orders', a-.30, 1.42, a+.34, 1.92, .014)
        k.box(a-.32, 1.40, 0, a+.36, 1.94, .012, OAK, 'b')
        shelf(k, a-1.65, a-.55, 1.72, WOOD, .22)
        k.put('radio_b', a-1.36, 1.72, .11, 6)
        for i in range(4):
            k.put('tin_big', a-1.06+.165*i, 1.72, .12, 20*i, tint=(rgb(190, 60, 40), rgb(230, 200, 120), rgb(80, 120, 90), rgb(226, 222, 206))[i], scale=.9)
    with k.at((x0+ox0)/2, 0, zb):                             # a sink under the window, a door to the yard
        china = (G, rgb(236, 234, 224), SHINY)
        k.boxes([(-.36, .58, .04, .36, .62, .50), (-.36, .62, .04, -.31, .90, .50), (.31, .62, .04, .36, .90, .50), (-.31, .62, .04, .31, .90, .08), (-.31, .62, .45, .31, .90, .50)], china)
        for x in (-.28, .28):
            k.box(x-.05, 0, .10, x+.05, .58, .44, ('brick_red', rgb(236, 226, 214)), 'ud')
        for x in (-.10, .10):
            k.tube([(x, 1.24, 0), (x, 1.24, .10), (x, 1.17, .14)], .012, 'gilt', 7)
        k.solid(-.38, 0, .38, .52, 0, .9)
    with k.at(x0, 0, zb+.62, turn=90):
        plain_door(k, 0, TEAL, .76, 2.0)
    k.put('mop', ox0-.25, 0, zb+.95, 30)
    for i in range(7):                                        # where he walks, the flour has kept it: a sole, a heel
        x, z = .60+(.09 if i % 2 else -.09), zo+.62+.52*i
        for cz_, a, b in ((-.05, .044, .075), (.085, .034, .036)):
            k.poly([(x+a*math.cos(t), .0018, z+cz_-b*math.sin(t)) for t in np.linspace(0, math.tau, 13)[:-1]], ('stucco', rgb(214, 196, 176)))

    # ------------------------------------------------------------------------------------------ light
    for x, z in ((-1.55, zf-1.45), (.55, zf-1.45), (-.60, zf-3.55)):
        k.put('pn_lamp', x, h, z)
        k.lamp(x, h-.66, z, [v*1.65 for v in BULB], .06)
    for z in (tz+.75, tz-.75):
        k.put('tube_light', -.62, h-.20, z, 90)
        for q in (-.32, .32):
            k.lamp(-.62, h-.33, z+q, [v*1.0 for v in TUBE], .10)
    k.put('bulb', oc, h, zo+1.05)
    k.lamp(oc, h-.44, zo+1.05, [v*1.5 for v in BULB], .05)
    k.put('bulb', (x0+ox0)/2, h, zb+.62)
    k.lamp((x0+ox0)/2, h-.44, zb+.62, [v*.55 for v in BULB], .05)
    k.boundary([(dx-.41, dx+.41)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)

