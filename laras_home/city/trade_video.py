"""Victory Video: violet carpet, white tubes, four hundred films face outwards, and at the back two seats out of a cinema in Dundee."""
import math
import os
from random import Random

import numpy as np

import paint_a  # noqa: F401
import paint_b  # noqa: F401
import paint_trade_video as paint
import things_a  # noqa: F401
import things_b  # noqa: F401
import things_trade_video as things
from kit import rgb, strokes
from room_kit import FRONT, LIT, SHINY, WALL
from room_parts import door_frame, door_leaf, frame, front_wall, glazed, hole, plain_door, skirting, steps_out
from things_c import glow
from things_card import hang_shut
from things_trade_video import always

G = 'gloss'
WHITE, VIOLET, YELLOW, BLACK = (G, rgb(236, 236, 238), SHINY), (G, rgb(70, 30, 122), SHINY), (G, rgb(252, 208, 36), SHINY), (G, rgb(22, 20, 26), SHINY)
TUBE, BULB = (.90, 1., .95), (1., .74, .50)
BAY = things.LONG*things.STEP+.02
ROWS = 6


def bay(k, x, genre, i, rows=ROWS, low=.30, rise=.285, deep=.20):
    """A length of shelves in a wall's frame, its middle at x: strips of boxes, the edge of the board in yellow."""
    for j in range(rows):
        y = low+rise*j
        k.put(f'vv_r_{genre}{(i+j) % 3}', x, y, deep-.062, tilt=-5)


def carcase(k, a, b, rows=ROWS, low=.30, rise=.285, deep=.20, high=2.06, bays=1):
    """What the strips stand on: white laminate, a lip with a strip for prices."""
    k.box(a, 0, 0, b, .10, deep+.02, BLACK, 'bd')
    k.box(a, .10, 0, b, high, .014, WHITE, 'bd')
    for j in range(rows):
        y = low+rise*j
        k.box(a, y-.020, .01, b, y, deep, WHITE, 'b')
        k.box(a, y-.020, deep, b, y+.012, deep+.006, YELLOW, 'b')
    k.box(a, .10, .01, b, low-.02, deep-.01, WHITE, 'bu')
    for i in range(bays+1):
        x = a+(b-a)*i/bays
        k.box(x-.010, .10, 0, x+.010, high, deep+.01, WHITE, 'bd')
    k.box(a-.01, high, 0, b+.01, high+.022, deep+.03, WHITE, 'b')


def victory_video(k):
    s, r = k.site, Random(12)
    w, d = s.w, s.d
    h = min(s.h, 2.95)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    k.marks.update(eye=(0., 1.5, -d*.42), name='Victory Video', height=h)
    k.mark('keeper_youngman', 0, 0, 0)
    dx = float(np.clip(s.door, x0+.70, x0+1.05))
    door = hole(dx-.48, 0, dx+.48, 2.16)
    over = hole(dx-.48, 2.24, dx+.48, 2.62)
    show = hole(dx+.66, .40, x1-.10, 2.62)
    brick = ('stucco', rgb(214, 206, 196))

    # ------------------------------------------------------------------------------------------ the front
    front_wall(k, [door, over, show], VIOLET, y1=2.74)
    front_wall(k, [], brick, y0=2.74)
    with k.of(group=FRONT):
        c = (s.left+s.right)/2
        fw = s.right-s.left-.16
        fh = fw*112/1024
        f0 = 2.74
        k.box(s.left, f0, 0, s.right, f0+fh+.10, .20, BLACK, 'b', bevel=.012)                  # a box with light in it
        glow(k, 'vv_fascia', c-fw/2, f0+.05, c+fw/2, f0+.05+fh, .2025, .15)
        k.box(s.left, f0+fh+.10, 0, s.right, f0+fh+.14, .24, VIOLET, 'b')
        for x in np.linspace(s.left+.7, s.right-.7, 4):
            k.lamp(x, f0+.25, .55, (.62, .42, .80), .3)
        for x in (s.left+.07, dx-.57, dx+.57, s.right-.07):
            k.box(x-.07, s.foot, 0, x+.07, f0, .045, VIOLET, 'b', bevel=.010)
        a, b = show.lo[0]-.03, show.hi[0]+.03
        k.box(a, s.foot, 0, b, .34, .03, YELLOW, 'b')
        k.boxes([(a, .10, .03, b, .13, .034), (a, .17, .03, b, .20, .034)], VIOLET, 'b')
        # the slot for whoever brings them back at night
        rx = b-.62
        k.box(rx-.19, .115, .03, rx+.19, .325, .045, ('steel', rgb(200, 200, 204), SHINY), 'b', bevel=.004)
        k.box(rx-.155, .135, .045, rx+.155, .185, .048, (G, rgb(10, 10, 12)), 'b')
        k.picture('vv_return', rx-.155, .20, rx+.155, .31, .0475)
        if dx-.64-s.left > .8:                                  # a case for bills beside the door
            m = (s.left+.14+dx-.64)/2
            ww = min(.56, dx-.64-s.left-.34)
            k.box(m-ww/2-.04, 1.0, .0, m+ww/2+.04, 1.0+ww*1.704+.08, .04, ('alu', rgb(198, 198, 204), SHINY), 'b', bevel=.008)
            k.picture('vv_big_limpets', m-ww/2, 1.04, m+ww/2, 1.04+ww*1.704, .0425, flags=SHINY)
    alu = ('alu', rgb(198, 198, 204), SHINY)
    door_frame(k, door, alu, step='concrete')
    steps_out(k, door, 'concrete')
    glazed(k, show, alu, cols=2, z=-.12, bar=.045, rim=.05, sill='concrete', clear=.82)
    glazed(k, over, alu, cols=1, z=-.12, rim=.045, clear=.82)
    i = door_leaf(k, door, alu, glass=(.30, 2.02), left=True, panels=1, knob='chrome')
    with k.of(group=f'leaf{i}', dark=True, shade=False):
        k.picture('vv_shut', dx-.15, 1.44, dx+.15, 1.64, -.110)
        k.quads([[(dx+.15, 1.44, -.111), (dx-.15, 1.44, -.111), (dx-.15, 1.64, -.111), (dx+.15, 1.64, -.111)]], ('stucco', rgb(226, 220, 236)))
        k.rect(dx-.36, 1.06, dx+.36, 1.10, -.110, YELLOW)
    hang_shut(k, 'vv', dx, 1.44, -.1065)
    k.use('door', dx, 1.0, -.4)
    with k.at(0, 0, -.135):                                    # bills behind the glass, their backs to the shop
        for n, x, y, ww, t in (('red', show.lo[0]+.36, .56, .46, 0), ('nuns', show.hi[0]-.36, .56, .46, 0)):
            hh = ww*1.5
            always(k, f'vv_big_{n}', x-ww/2, y, x+ww/2, y+hh, 0, .050)          # with a lamp behind them, day and night
            with k.at(x, 0, -.002, turn=180):
                k.rect(-ww/2, y, ww/2, y+hh, 0, ('stucco', rgb(228, 224, 214)))

    # ------------------------------------------------------------------------------------------ the shell
    with k.papered('carpet_vv', 1.7):
        k.floor(x0, zb, x1, zf, 0, None)
    k.box(dx-.60, .001, zf-1.05, dx+.60, .013, zf-.08, ('cloth', rgb(48, 44, 50)), 'd')
    k.boxes([(dx-.585, .013, zf-1.04+.09*j, dx+.585, .017, zf-1.0+.09*j) for j in range(11)], ('cloth', rgb(30, 28, 32)), 'd')
    tile = .605
    k.floor(x0, zb, x1, zf, h, ('stucco', rgb(222, 222, 220)), up=False)
    bars = (G, rgb(240, 240, 238))
    k.boxes([(x0+i*tile-.011, h-.005, zb, x0+i*tile+.011, h, zf) for i in range(1, int(w/tile)+1)], bars, 'ufb')
    k.boxes([(x0, h-.005, zf-i*tile-.011, x1, h, zf-i*tile+.011) for i in range(1, int(d/tile)+1)], bars, 'ulr')
    violet = ('stucco', rgb(96, 58, 150))
    for sd, long in (('left', d), ('right', d), ('back', w)):
        with k.against(sd):
            k.plate([(-long/2, 0), (long/2, 0), (long/2, h), (-long/2, h)], [], -.2, 0, violet)
            k.box(-long/2, 2.36, 0, long/2, 2.44, .005, YELLOW, 'b')
            k.box(-long/2, 2.47, 0, long/2, 2.49, .005, YELLOW, 'b')
            skirting(k, long, BLACK, .10)
    with k.against('front'):
        k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in (door, show, over)], -.10, 0, violet)
        skirting(k, w, BLACK, .10, [(-dx-.53, -dx+.53)])
    # what stands in the window: a stage, the Sergeant, a word of bent glass
    a, b = show.lo[0]-.10, x1
    k.box(a, 0, zf-.62, b, .43, zf, VIOLET, 'd', bevel=.006)
    k.solid(a, zf-.64, b, zf, 0, .9)
    k.put('vv_standee', a+1.40, .43, zf-.34, 6)
    k.put('vv_beanbag', b-.98, .43, zf-.33, 0, scale=.62)
    for j, (n, t) in enumerate((('beryl', 14), ('moonbase', -10))):           # on the bag, on the stage: for people who are not tall yet
        k.put('vv_b_'+n, b-1.62+.17*j, .43, zf-.26-.05*j, t, tilt=-8)
    cx, cz = b-1.12, zf-.06
    for text, y, high, thick, c_ in (('OPEN', 2.27, .23, .0125, rgb(255, 50, 150)), ('TILL TEN', 2.03, .13, .0085, rgb(255, 210, 60))):
        for q in strokes(text, high)[0]:
            k.tube([(cx+u, y+v, cz) for u, v in q], thick, ('stucco', c_, LIT), 7, ao=.55)
    k.tube([(cx-.50, 1.97, cz), (cx+.50, 1.97, cz)], .007, ('stucco', rgb(60, 220, 255), LIT), 7, ao=.42)
    for q in (-.42, .42):                                     # what it hangs by
        k.tube([(cx+q, 1.97, cz), (cx+q, 2.62, cz)], .0022, BLACK, 4)
    k.lamp(cx-.3, 2.30, cz-.05, (.28, .06, .16), .12)
    k.lamp(cx+.3, 2.20, cz-.05, (.28, .08, .13), .12)

    # ------------------------------------------------------------------------------------------ the long wall
    with k.against('left'):                                    # x of this frame: from the street to the back
        c = WALL+d/2
        a = -c-(zf-1.55)
        n = int((-c-(zb+.12)-a)/BAY)
        plan = (['NEW', 'NEW', 'ACTION', 'HORROR', 'COMEDY', 'DRAMA', 'FUTURE', 'WORLD', 'FACTS'] if n >= 9 else ['NEW', 'ACTION', 'HORROR', 'COMEDY', 'DRAMA', 'FUTURE', 'WORLD', 'FACTS'])[:n]
        b = a+len(plan)*BAY
        carcase(k, a, b, bays=len(plan))
        for i, g in enumerate(plan):
            x = a+(i+.5)*BAY
            bay(k, x, g, i)
            if i == 1 and g == 'NEW':
                continue
            wide = 2 if plan[:2] == ['NEW', 'NEW'] and i == 0 else 1
            xm = a+(i+wide/2)*BAY
            k.box(xm-.46, 2.09, .02, xm+.46, 2.27, .20, BLACK, 'b', bevel=.006)
            glow(k, f'vv_s_{g}', xm-.45, 2.10, xm+.45, 2.255, .2024, .125)
            if i % 2 == 0:
                k.lamp(xm, 2.16, .42, (.20, .19, .17), .15)
        k.solid(a-.01, 0, b+.01, .25, 0, 2.2)
        for i in range(0, len(plan)):
            k.seat('browse', a+(i+.5)*BAY, .72, 180, ('ActBrowse', 'ActBrowse', 'ActWait')[i % 3])
        for i, (nm, row) in enumerate((('vv_note0', 3), ('vv_note1', 2), ('vv_note2', 4))):       # what he thinks of some of them
            x = a+(2.3+2.1*i)*BAY
            if x < b:
                k.picture(nm, x-.055, .30+.285*row-.062, x+.055, .30+.285*row-.007, .213)
        k.tube([(a, 2.31, .10), (b, 2.31, .10)], .011, ('stucco', rgb(255, 60, 170), LIT), 7, ao=.42)       # a line of pink over all of it
        for x in np.linspace(a+.6, b-.6, 5):
            k.lamp(x, 2.36, .14, (.17, .03, .10), .14)
        k.use('vv_shelf', a+2.5*BAY, 1.1, .5, 1.0)
        k.use('vv_shelf2', a+5.5*BAY, 1.1, .5, 1.0)
    # ------------------------------------------------------------------------------------------ the island
    ix, iz0 = x0+2.30, zf-2.55
    nb = 4 if d > 9.6 else 3
    long = nb*BAY
    for turn, gs in ((-90, ('COMEDY', 'DRAMA', 'FACTS', 'ACTION')), (90, ('CHILDREN', 'CHILDREN', 'HORROR', 'FUTURE'))):
        with k.at(ix, 0, iz0-long/2, turn=turn):
            carcase(k, -long/2, long/2, rows=4, low=.24, deep=.25, high=1.34, bays=nb)
            for i in range(nb):
                g = gs[i if turn < 0 else nb-1-i]
                for j in range(4):
                    k.put(f'vv_r_{g}{(i+j+1) % 3}', -long/2+(i+.5)*BAY, .24+.285*j, .25-.062, tilt=-5)
                k.seat('browse', -long/2+(i+.5)*BAY, .80, 180, 'ActBrowse' if i % 2 else 'ActWait')
    k.box(ix-.29, 1.34, iz0-long-.01, ix+.29, 1.375, iz0+.01, WHITE, '', bevel=.006)
    k.solid(ix-.28, iz0-long-.01, ix+.28, iz0+.01, 0, 1.4)
    k.box(ix-.01, 1.375, iz0-long+.3, ix+.01, 1.72, iz0-.3, WHITE)                             # a board along its back
    for turn, gs in ((-90, ('COMEDY', 'FACTS')), (90, ('CHILDREN', 'FUTURE'))):
        with k.at(ix, 0, iz0-long/2, turn=turn):
            for i, g in enumerate(gs):
                x = (-long/4, long/4)[i if turn < 0 else 1-i]
                k.picture(f'vv_s_{g}', x-.75, 1.42, x+.75, 1.42+1.5*44/256, .0125)
    with k.at(ix, 0, iz0+.012):                                # its end towards the door: thirty of the same
        k.box(-.30, 0, 0, .30, 1.62, .02, BLACK, 'bd')
        for j in range(4):
            y = .22+.27*j
            k.box(-.28, y-.018, .02, .28, y, .13, BLACK, 'b')
            k.box(-.28, y-.018, .13, .28, y+.010, .136, (G, rgb(230, 40, 50)), 'b')
            k.put('vv_same', 0, y, .055, tilt=-5)
        k.picture('vv_s_NEW', -.28, 1.34, .28, 1.34+.56*44/256, .022)
        k.picture('vv_note2', -.09, 1.47, .09, 1.56, .022)
        k.solid(-.31, 0, .31, .15, 0, 1.6)
        k.use('vv_red', 0, 1.0, .3, .9)

    # ------------------------------------------------------------------------------------------ the counter, along the other wall
    kx, kz0, kz1 = x1-1.62, zf-1.35, zf-4.75
    k.box(kx, 0, kz1, kx+.55, 1.0, kz0, VIOLET, 'd', bevel=.006)
    k.box(kx-.05, 1.0, kz1-.04, kx+.60, 1.04, kz0+.04, WHITE, '', bevel=.010)
    k.box(kx-.056, 1.008, kz1-.046, kx-.05, 1.032, kz0+.046, YELLOW, 'r')
    with k.at(kx, 0, (kz0+kz1)/2, turn=-90):                    # its front: posters under plastic, sweets
        long = kz0-kz1
        for i, n in enumerate(('pudding', 'limpets', 'nuns', 'red')):
            x = -long/2+long*(i+.5)/4
            k.picture(f'vv_big_{n}', x-.245, .095, x+.245, .93, .0045, flags=SHINY)
            k.box(x-.258, .083, 0, x+.258, .942, .0022, YELLOW, 'b')
        k.box(-long/2, 0, 0, long/2, .07, .004, BLACK, 'b')
        k.solid(-long/2, -.56, long/2, .06, 0, 1.05)
        for i in range(3):
            k.seat('queue', -long/2+long*(.25+.26*i), .46, 180, ('ActWait', 'ActLean', 'ActWait')[i])
        k.use('h_vv_lend', .25, 1.1, .2, 1.25)
        k.use('h_vv_back', .55, 1.1, .2, 1.25)
        k.use('vv_talk', .05, 1.2, .1, 11.9)
    k.solid(kx, kz1-.02, x1, kz1+.03, 0, 1.0)                   # a flap closes it at the back; at the window it ends before the stage
    k.box(kx+.55, .97, kz1-.02, x1-.30, 1.0, kz1+.40, WHITE)
    # on it
    k.put('vv_monitor', kx+.34, 1.04, kz0-1.05, 78)
    k.put('vv_rewind', kx+.17, 1.04, kz0-1.62, 64)
    k.mark('vv_car', kx+.17, 1.04, kz0-1.62, 64)
    k.mark('vv_desk', kx+.20, 1.04, kz0-2.12, -90)              # where the box she has chosen is laid
    k.put('vv_corn', kx+.29, 1.04, kz0-.42, -90)
    k.put('vv_tape', kx+.42, 1.04, kz0-1.98, 30)
    k.put('vv_tape', kx+.43, 1.065, kz0-1.985, 44)
    k.put('vv_tape', kx+.42, 1.09, kz0-1.98, 26)
    k.put('mug', kx+.44, 1.04, kz0-1.38, 40, tint=rgb(40, 60, 120))
    k.put('charity', kx+.12, 1.04, kz1+.30, -100)
    with k.at(kx+.10, 1.04, kz1+.72, turn=-90, tilt=-16):
        k.box(-.105, 0, -.008, .105, .150, -.0025, YELLOW)
        k.picture('vv_quiz', -.10, .005, .10, .145, 0)
    with k.at(kx-.0, 0, kz0-.95, turn=-90):
        k.picture('vv_member', -.09, .80, .09, .92, .006)
    # behind it: what is really in stock
    with k.against('right'):                                   # x of this frame: from the back to the street
        c = WALL+d/2
        a, b = c+kz1+.10, c+kz0+.60
        n = int((b-a)/.98)
        b = a+n*.98
        for j in range(6):
            y = .16+.265*j
            k.box(a, y-.018, 0, b, y, .16, WHITE, 'b')
            for i in range(n):
                k.put('vv_cases', a+(i+.5)*.98, y, .012)
        for i in range(n+1):
            k.box(a+i*.98-.012, 0, 0, a+i*.98+.012, 1.76, .17, WHITE, 'bd')
        k.box(a-.012, 1.76, 0, b+.012, 1.785, .18, WHITE, 'b')
        k.solid(a, 0, b, .19, 0, 1.8)
        for x, nm, ww, hh in ((a+.30, 'vv_late', .24, .32), (a+.66, 'vv_prices', .28, .35), (b-.40, 'vv_rules', .27, .375)):
            frame(k, nm, x, 1.99+.05, ww, hh, BLACK, z=.0, border=.012)
        k.seat('serve', a+1.05, .62, 0, 'ActStand', post='keeper')
        k.seat('serve', a+2.35, .60, 0, 'ActStand', post='clerk')
    k.put('stool_bar', x1-.52, 0, kz0-.30, 0, tint=rgb(40, 34, 60))
    # the set over the counter's end: it shows what is coming, whether one wants it or not
    tx, ty, tz = x1-.92, 2.02, kz1+.02
    with k.at(tx, ty, tz, turn=-38, tilt=8):
        k.put('vv_tv_small', 0, 0, 0)
        k.mark('vv_tv0', 0, .33*.555, .0025)
        glow(k, 'vv_big_limpets', -.38*.42, .33*.555-.33*.395, .38*.42, .33*.555+.33*.395, .0008, .09)
        k.box(-.20, -.02, -.32, .20, 0, .02, BLACK)
    k.tube([(tx, ty, tz-.16), (tx, h, tz-.16)], .020, BLACK, 8)
    k.lamp(tx-.25, ty+.12, tz+.30, (.10, .14, .20), .10)
    k.mark('vv_night', x1, 0, kz1)
    if os.environ.get('ROOM_DEMO') == 'night':
        k.put('vv_night', x1, 0, kz1)

    # ------------------------------------------------------------------------------------------ beyond it: the shelf that asks, and the front row
    with k.against('right'):
        a = c+kz1-.42-2*BAY
        b = a+2*BAY
        carcase(k, a, b, bays=2)
        bay(k, a+.5*BAY, 'WORLD', 1)
        bay(k, a+1.5*BAY, 'FACTS', 2, rows=3)
        k.box(a+BAY+.02, 1.12, .015, b-.02, 1.98, .018, (G, rgb(30, 26, 40)), 'b')
        for q, g in ((a+.5*BAY, 'WORLD'), (a+1.5*BAY, 'PICKS')):
            k.box(q-.46, 2.09, .02, q+.46, 2.27, .20, BLACK, 'b', bevel=.006)
            glow(k, f'vv_s_{g}', q-.45, 2.10, q+.45, 2.255, .2024, .125)
        k.mark('vv_ask', a+1.5*BAY, 2.10, .2050)
        for i, n in enumerate(('vv_b_umbrella3', 'vv_b_tide', 'vv_b_moonbase')):
            k.put(n, a+BAY+.22+.25*i, .30+.285*(3+(i % 2)), .13, r.uniform(-8, 8), tilt=-5)
        k.solid(a-.01, 0, b+.01, .25, 0, 2.2)
        k.seat('browse', a+BAY, .72, 180, 'ActBrowse')
    # the front row, before a set on a cupboard
    fz = zb+1.30
    with k.at(x1, 0, fz, turn=-90):                            # x of this frame: from the back to the street
        k.box(-.45, 0, .06, .45, .58, .50, ('oak', rgb(92, 58, 40), SHINY), 'bd', bevel=.008)
        k.boxes([(-.42, .06, .50, -.01, .30, .512), (.01, .06, .50, .42, .30, .512)], ('oak', rgb(108, 70, 48), SHINY), 'b')
        k.box(-.42, .33, .42, .42, .55, .505, (G, rgb(14, 12, 14)), 'b')
        k.put('vv_vcr', 0, .345, .512)
        k.mark('vv_slot', -.08, .395, .515)
        k.put('vv_tv', 0, .58, .46)
        k.mark('vv_tv1', 0, .58+.47*.555, .464)
        glow(k, 'vv_big_limpets', -.56*.42, .58+.47*.555-.47*.395, .56*.42, .58+.47*.555+.47*.395, .4615, .05)
        k.solid(-.46, 0, .46, .54, 0, 1.1)
        k.picture('vv_row', -.45, 1.62, .45, 1.62+.9*96/256, .008)
        k.box(-.47, 1.60, 0, .47, 1.64+.9*96/256, .006, YELLOW, 'b')
        k.put('cinema_seat', 0, 0, 2.02, 180)
        k.solid(-.60, 1.80, .60, 2.28, 0, .9)
        k.mark('vv_seat', -.29, .45, 1.98)
        k.seat('bench', .29, 1.96, 180, 'ActSit', .02, 1, (.80, 1.62))
        k.use('vv_watch', -.29, .8, 1.75, .95)
        k.lying('vv_note0', .10, 1.18, .22, 1.24, .004)
        with k.papered('rug_vv', 1.):
            k.floor(-.75, .70, .75, 2.35, .006, None)
    # a lamp from somebody's aunt
    lx, lz = x1-.30, zb+.32
    k.lathe([(.14, 0), (.14, .02), (.03, .04), (.014, .08), (.014, 1.42)], 14, 'gilt', (lx, 0, lz), cap=False)
    k.lathe([(.20, 1.40), (.12, 1.66)], 18, ('cloth', rgb(236, 150, 80), LIT), (lx, 0, lz), ao=.14, cap=False)
    k.lamp(lx, 1.55, lz, [v*1.5 for v in BULB], .09)
    k.drum(lx, lz, .15, 0, 1.5)

    # ------------------------------------------------------------------------------------------ the back wall
    with k.against('back'):
        plain_door(k, x0+1.35, BLACK, .76, 2.0, frame_m=WHITE)
        k.picture('vv_staff', x0+1.35-.16, 1.50, x0+1.35+.16, 1.50+.128, .020)
        for i, n in enumerate(('limpets', 'pudding')):
            x = x0+2.42+i*.80
            if x < x1-1.3:
                frame(k, f'vv_big_{n}', x, 1.50, .60, 1.02, BLACK, border=.016)
        k.put('gumball', x0+2.10, 0, .24, 0)
        k.solid(x0+1.94, 0, x0+2.26, .42, 0, 1.2)
        k.put('exit_box', x0+1.35, 2.22, 0)
    # ------------------------------------------------------------------------------------------ overhead
    for i in range(3):
        for x in (-w*.23, w*.23):
            z = zf-1.55-i*(d-2.6)/2.6
            px, pz = x0+(round((x-x0)/tile-.5)+.5)*tile+tile/2, zf-(round((zf-z)/tile-.5)+.5)*tile
            k.put('vv_troffer', px, h, pz)
            for q in (-.30, .30):
                k.lamp(px+q, h-.10, pz, [v*1.05 for v in TUBE], .16, (0, -1, 0), -.45, .35)
    k.boundary([(dx-.41, dx+.41)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)


assert math and paint
