"""Docklands. The long graving dock with a boat still on its cradle."""
import math
import numpy as np

from deep_ocean import POST_X, waiting, bay, clock, bench, SIDES, island, rail, entrance, stair, deck
from deep_things import IRON, NUT, SOOT
from deep_ocean import BRASS, OPAL, EDGE, light, mist
from room_kit import RoomKit, coat, SHINY, ALWAYS
from kit import rgb
from places_under import deep_room
from things_under import STEEL, board

RUST = coat('gloss', 137, 72, 57, SHINY)
OAK = coat('boards', 217, 161, 112)


def boat(k):
    # Narrow stem, full shoulders, short square transom.
    xx = np.linspace(-7, 7, 31)
    for s in SIDES:
        def seam(t):
            return [(x, 2.86*t+.68*(x/7)**2-.19*x/7,
                     s*(.115+2.18*(1-abs((x-1)/8)**3)*math.sin(t*1.5)**.72)) for x in xx]
        for i in range(14):
            a, b = seam(i/14), seam((i+1)/14)
            with k.papered('cd_teak', 2.62, rgb(193+i*4, 168+5*i, 158+6*i), shiny=True):
                k.quads([[p, q, r, u][::s] for p, q, r, u in zip(a, a[1:], b[1:], b)],
                        None if i > 3 else IRON)
            k.line(a, .036, NUT, .037)
        k.line(seam(1), .2, OAK, .18)
        k.line(seam(4/14), .083, SOOT, .11)
        for j in (8, 11, 19, 24):
            x, h, z = seam(1)[j]
            z += s*.17
            k.tube([(x, h+.11, z-s*.26), (x, h+.05, z), (x, h-.41, z)], .036, NUT)
            k.lathe([(.026, -.92), (.156, -.83), (.155, -.43), (.042, -.36)],
                    10, NUT, (x, h, z))
            rope = coat('fabric', 181, 145, 95)
            k.tube([(x+.135*math.cos(t), h-.84+.008*t, z+.135*math.sin(t))
                    for t in np.linspace(0, math.tau*8, 72)], .032, rope, 5)
    # Join each pair of wales with a planked deck and carry the keel up to both stems.
    sheer = seam(1)
    other = [(x, y, -z) for x, y, z in sheer]
    with k.papered('cd_teak', 1.28, rgb(255, 227, 194)):
        k.quads([[a, b, d, c] for a, b, c, d in zip(sheer, sheer[1:], other, other[1:])], None)
    for end in (0, -1):
        for j in range(14):
            a, b = seam(j/14)[end], seam((j+1)/14)[end]
            k.quads([[a, b, (b[0], b[1], -b[2]), (a[0], a[1], -a[2])]], NUT, two=True)
    k.line([(x, y, 0) for x, y, _ in seam(0)], .24, NUT, .18)
    k.box(-7.11, .75, -.15, -6.88, 3.92, .15, OAK)
    k.box(.3, 2.64, -1.47, 3.4, 4.62, 1.47, NUT)
    k.box(.05, 4.62, -1.66, 3.62, 4.79, 1.66, OAK)
    for x in (-4, 4):
        k.box(x-.19, -.01, -.25, x+.19, .34, .25, NUT)
        k.box(x-.18, -.42, -2.6, x+.18, 0, 2.6, IRON)
        for s in SIDES:
            k.tube([(x, -.22, s*2.4), (x, 17.59, s*1.88)], .046, SOOT)
    for s in SIDES:
        k.box(-4.46, -.54, s*1.9-.13, 4.46, -.25, s*1.9+.13, RUST)


# The seventh cope is level with the booking bridge.
Y = np.r_[np.linspace(0, 12.5, 8), np.linspace(14.375, 20, 4)]
Z = -np.r_[np.linspace(0, 5.92, 8), np.linspace(7.4, 11.84, 4)]


def courses(k, s):
    g = np.random.default_rng(134+s)
    for i, (y, top, z, back) in enumerate(zip(Y, Y[1:], Z, Z[1:])):
        left, right = -19+i*.8, 19.4-i*1.18
        # Recess the flights in the stone. Continue the joints through the returns.
        end = 21 if s > 0 and i < 3 else 32
        cuts = [-32, left-.47, left+.47, right-.47, right+.47, end]
        with k.papered('cd_granite', 2.4):
            for j, (a, b) in enumerate(zip(cuts, cuts[1:])):
                t = z-.22*(j%2)
                k.rect(a, y if i else -.84, b, top, t, None)
                if j%2:
                    for x in (a, b):
                        k.box(x-.025, y, t, x+.025, top, z+.01, None)
                else:
                    # Rough projecting stone arrises and the undercut of the coping.
                    for h in (y+.6, y+1.2):
                        k.box(a, h-.016, z, b, h+.007, z+.025, IRON, ao=.4)
                    k.box(a, top-.17, z-.12, b, top, z+.108, None)
                    k.box(a, top-.216, z, b, top-.17, z+.034, SOOT)
                k.floor(a, back, b, t, top, None)
                k.solid(a, back, b, t, -.86, top, True)
            k.tread((-32, top, (back+z)/2), (end, top, (back+z)/2), (z-back)/2, .4, 257)
            k.grip('LEDGE', (-32, top, z+.09), (end, top, z+.09), (0, 1), 1, 3.6)
        # Drainage runs. Capillary trails at iron anchors and weed in the splash zone.
        with k.of(shade=False, dark=True):
            for a in np.arange(-30, 31, 4):
                if a >= end or min(abs(a-left), abs(a-right)) < 1:
                    continue
                q = []
                for x in a+g.normal(0, .18, 13):
                    r = g.uniform(.006, .054)
                    h = top-g.uniform(.29, 1.69)
                    q.append([(x, h, z+.006), (x+r*.31, h, z+.006),
                              (x+r, top-.18, z+.006), (x-r, top-.18, z+.006)])
                k.quads(q, coat('granite', 100, 111, 55) if a%8 == 2 else coat('granite', 154, 76, 41))
        for a in ((-8, 17) if s < 0 else (8,)):
            for j in range(5):
                x = a+.038*j+.024*g.normal()
                k.tube([(x, top, z+.114), (x, y+.08, z+.18), (x+.035, y+.02, z+.27)],
                       .009+g.random()*.006, coat('gloss', 119, 150, 155, SHINY), 4)
                for h in y+g.uniform(.05, 1.71, 4):
                    k.box(x-.008, h, z+.19, x+.008, h+g.uniform(.017, .088), z+.2,
                          coat('gloss', 81, 98, 115, ALWAYS), ao=.45)


def walls(k):
    for s in SIDES:
        with k.at(z=12*s, turn=90+90*s):
            courses(k, s)
            k.rect(-32, 0, 32, 24, -12, 'concrete')
            k.box(-32, 19.93, -12, 32, 20, -11.84, STEEL)
            k.floor(-32, -12, 32, 10.6, 24, 'concrete', up=False)
        with k.at(32*s, 0, 0, turn=-s*90):
            with k.papered('cd_granite', 2.4):
                k.rect(-24, 5.1, 24, 24, 0, None)
                k.rect(-6.6, 0, 6.6, 5.1, 0, None)
                for side in SIDES:
                    k.rect(min(12*side, 24*side), -.85, max(12*side, 24*side), 5.1, 0, None)
            board(k, 'kd_dock', 0, 2.41, .14, 5.2, .86)
    with k.of(skylight=True, shade=False):
        k.floor(-32, -1.4, 32, 1.4, 24, coat('gloss', 247, 250, 255), up=False)
    for z in (-1.24, 1.24):
        k.box(-32, 23.78, z-.062, 32, 23.87, z+.062, coat('gloss', 176, 213, 236, ALWAYS))
    with k.at(y=24, tilt=90):
        k.window(-32, -1.4, 32, 1.4, 0)
    for x in range(-30, 32, 10):
        for s in SIDES:
            k.box(x-.54, 10, 17*s-.4, x+.54, 23.66, 17*s+.4, 'concrete')
            k.solid(x-.54, 17*s-.4, x+.54, 17*s+.4, 10, 23.66, True)
            k.line([(x, 17, s*17), (x, 21, s*14), (x, 23.66, s*8), (x, 23.66, s*1.36)], 1.03, 'concrete', .87, up=(1, 0, 0))
            k.line([(x, 10.61, 17*s), (x, 15, 12.8*s)], .44, RUST, .51)
            # Beam seats, paired angle irons and cheek plates.
            z = s*16.53
            k.box(x-.43, 10.78, z-.16, x+.43, 15.72, z+.16, RUST)
            k.box(x-.56, 14.29, z-.5, x+.56, 14.49, z+.5, IRON)
            for dx in (-.45, .45):
                k.box(x+dx-.047, 10.69, z-.29, x+dx+.047, 15.72, z+.29, RUST)
                for h in np.arange(10.87, 15.52, .32):
                    k.tube([(x+dx-.08, h, z), (x+dx+.08, h, z)], .051, IRON, 6)
        k.box(x-.32, 14.49, -17, x+.32, 15.56, 17, RUST)
        for y in (14.49, 15.49):
            k.box(x-.5, y, -17, x+.5, y+.11, 17, RUST)


def yard(k):
    # A little dead-end repair road in a recess. Neither main line has stops.
    with k.at(-28, 0, 14.42):
        k.floor(-4, -2.42, 7, 1.92, -.84, 'gravel')
        k.boxes([(x, -.84, -1.51, x+.21, -.71, 1.51) for x in np.arange(-4, 6.8, .58)], NUT)
        for s in SIDES:
            z = .72*s
            k.box(-3.9, -.72, z-.062, 7, -.59, z+.062, STEEL)
            k.line([(-2, -.61, z), (0, .53, z), (1.33, -.61, z)], .19, RUST)
            k.box(-.1, -.62, z-.13, .1, .61, z+.13, RUST)
            k.tube([(.18, .42, z), (.5, .42, z)], .19, IRON, 16)
            k.tube([(.49, .42, z), (.59, .42, z)], .272, SOOT, 16)
        k.box(-.2, .09, -1.49, .2, .72, 1.49, RUST)
        for z in np.arange(-1.37, 1.42, .22):
            for y in (.18, .62):
                k.tube([(-.23, y, z), (.23, y, z)], .044, IRON)
        k.solid(-2, -1.49, 1.3, 1.49, -.84, .72)
        k.box(-4, -.84, 1.91, 7, 5.37, 2.01, 'granite')
        k.box(6.93, -.84, -2.42, 7, 5.37, 1.92, 'granite')
        k.box(-4, 5.1, -2.42, 7, 5.36, 1.92, IRON)
        light(k, .52, 4.52, -.41, 5.1, 8)
    # Sheet-metal shop and welding bench, right of the running line.
    with k.at(-11, Y[2], 13.6, turn=180):
        k.box(-3.72, -.28, -.09, 3.72, -.012, 2.47, IRON)
        deck(k, -3.72, 3.72, -.09, 2.47, 0)
        for x in (-3.63, -.31, 3.63):
            k.line([(x, -1.59, .65), (x, -.23, 2.37)], .15, RUST)
            k.box(x-.08, 0, 2.15, x+.08, 2.74, 2.31, RUST)
        k.box(-3.77, 2.73, -.11, 3.77, 2.93, 2.65, IRON)
        k.box(-3.68, 0, 0, -.34, 2.74, 1.82, RUST)
        k.solid(-3.68, 0, -.34, 1.82, 0, 2.74, True)
        with k.at(-2, .76, 1.82):
            bay(k, 3, 1.63, IRON)
        k.box(.28, .83, .58, 2.77, .92, 1.49, STEEL)
        k.solid(.28, .58, 2.77, 1.49, 0, .92)
        for x in (.36, 2.66):
            for z in (.69, 1.41):
                k.box(x-.06, 0, z-.06, x+.06, .84, z+.06, IRON)
        k.box(.72, .92, .75, 2.27, 1.02, 1.31, RUST)
        k.tube([(2.14, 1.11, 1.18), (2.58, 1.12, 1.37), (2.85, .27, 1.33),
                (3.16, .22, .96), (3.21, 1.43, .57)], .035, SOOT)
        k.mark('weld_0', 2.08, 1.045, 1.18)
        for x in (3.07, 3.43):
            k.lathe([(.14, 0), (.14, 1.23), (.042, 1.35), (.042, 1.46)], 10, RUST, (x, 0, .53))
        light(k, 1, 2.37, 1.84, 2.77, 4.2, .68)
        rail(k, (-3.72, 0, 2.41), (3.72, 0, 2.41), BRASS)
    for x, z in [(-23, 3.94), (-17, -4.09), (2, 5.18), (18, -4.6)]:
        k.drum(x, z, .224, 0, .88)
        k.lathe([(.28, 0), (.28, .08), (.19, .12), (.158, .68), (.24, .76), (.24, .84), (.01, .9)],
                16, BRASS, (x, 0, z))
        for y, r in ((.07, .284), (.77, .244)):
            k.lathe([(r, y), (r, y+.027)], 16, EDGE, (x, 0, z))


def build_dock():
    k = deep_room(64, 50, 24)
    k.floors.clear()
    with k.at(z=-25.35):
        island(k, 7.6, True)
        walls(k)
        mist(k, True)
        maintenance(k)
        stores(k)
        yard(k)
        deck(k, 11, 16, -17.92, 17.92, 12.5)
        k.box(11, 11.71, -17.92, 16, 12.48, 17.92, STEEL)
        entrance(k, 14.33, 12.5, 'ku_h5')
        for l, r in ((-17.92, 7.3), (11, 17.92)):
            rail(k, (11, 12.5, l), (11, 12.5, r))
        rail(k, (16, 12.5, -17.92), (16, 12.5, -3.66))
        rail(k, (16, 12.5, -2.44), (16, 12.5, 17.92))
        for i, offset in enumerate((-.78, .78)):
            with k.at(-10, 0, .45+offset, turn=-22.5):
                stair(k, 0, 21/math.cos(math.pi/8), 0, 0, 12.5, .55, i)
        for z in (-15, -10, -5, 1, 6.42, 12, 15.7):
            light(k, 11.04, 14.68, z, 15.12, 7.8, .67)
            k.tube([(11.04, 12.5, z), (11.04, 15.19, z)], .046, BRASS)
        waiting(k, True)
        fittings(k)
        k.put('cd_boat', -3, 6.42, -4.62, turn=-9)
        for x in POST_X:
            for s in SIDES:
                z = 6.14*s
                k.drum(x, z, .205, 0, 3.5)
                with k.at(x, 0, z, turn=s*82+x*.37):
                    k.put('cd_post', 0, 0, 0)
                    for a in (-.91, .91):
                        k.put('cd_lamp', a, 2.9, 0, turn=x*s*9+a*36, scale=.83)
                        k.lamp(a, 2.74, 0, (10, 6.6, 4.1), .28, group=0)
    return k


def models():
    hull = RoomKit(None)
    boat(hull)
    rig(hull)
    post = RoomKit(None)
    cast_post(post)
    return {'cd_boat': hull, 'cd_post': post}


def fittings(k):
    # The glazed port office under the bridge.
    k.box(12, 0, -4, 21, 4.31, 4, 'granite')
    k.solid(12, -4, 21, 4, 0, 4.31, True)
    k.box(11.58, 4.28, -4.41, 21.42, 4.62, 4.41, IRON)
    for x, z, turn in ((12, 0, -90), (21, 0, 90), (16.5, -4, 180), (16.5, 4, 0)):
        with k.at(x, 0, z, turn=turn):
            with k.papered('kd_cream', .6, rgb(184, 173, 146), shiny=True):
                k.rect(-4, 0, 4, .86, .007, None)
            k.box(-4, .73, 0, 4, .82, .18, BRASS)
            for u in (-1.89, 1.89):
                with k.at(u, .88):
                    bay(k, 3.72, 2.66, IRON)
                k.lamp(u, 2.98, .66, (4.9, 2.93, 1.46), .46, group=0)
            board(k, 'kd_dock', 0, 3.91, .16, 4.2, .62)
    clock(k, 13, 8.68, -1, 11.8)
    for s in SIDES:
        with k.at(z=12*s, turn=90+90*s):
            for i, (y, top, z) in enumerate(zip(Y, Y[1:], Z)):
                for x in range(-28, 32, 8):
                    if s > 0 and i < 3 and x > 20:
                        continue
                    a = x+(.64 if i%2 else -.55)
                    if i%2:
                        k.line([(a, y+1.61, z), (a, y+1.68, z+.72), (a, y+1.5, z+.8)], .063, IRON)
                        k.put('cd_lamp', a, y+1.21, z+.8, turn=i*9+x, scale=.78)
                        k.lamp(a, y+1.16, z+.84, (7.8, 4.94, 3.12), .24, group=0)
                    else:
                        k.tube([(a, y+1.68, z), (a, y+1.68, z+.24)], .135, RUST, 10)
                        k.tube([(a+.30*math.sin(t), y+1.41+.3*math.cos(t), z+.214)
                                for t in np.arange(20)*math.pi/10], .065, RUST, 7, closed=True)
                for x in (-19+i*.8, 19.4-i*1.18):
                    k.grip('LADDER', (x, y, z-.043), (x, top, z-.043), (0, 1), 17)
                    for u in (x-.34, x+.34):
                        k.tube([(u, y, z-.043), (u, top+.31, z-.043), (u, top+.31, z-.27), (u, top, z-.27)], .042, IRON)
                    for h in np.arange(.21, top-y+.02, .27):
                        k.tube([(x-.34, y+h, z-.043), (x+.34, y+h, z-.043)], .026, BRASS)
        for x in (-22, -15, 8, 25):
            bench(k, x, 0, 4.42*s, 90-90*s+x*.27)
    for x in range(-30, 32, 10):
        for sign in SIDES:
            with k.at(x+.327*sign, 14.6, 0, turn=90*sign):
                for a in range(-16, 16, 2):
                    k.picture('cd_scale', a, 0, a+2, .88, 0, flags=SHINY, turn=a%4)
                for h in (.09, .79):
                    k.boxes([(a, h, 0, a+.052, h+.053, .03) for a in np.arange(-16, 16, .34)], IRON)
        for z in range(-15, 16, 5):
            k.box(x-.38, 14.47, z-.52, x+.38, 15.62, z+.52, RUST)
            for u in (-.36, -.19, .19, .36):
                for y in (14.72, 15, 15.32):
                    k.tube([(x-.426, y, z+u), (x+.426, y, z+u)], .048, IRON)
    # Floods standing on the crossbeams, turned up at the vault.
    for x in range(-30, 32, 10):
        for z in (-11, -3.7, 3.7, 11):
            k.box(x-.21, 15.62, z-.27, x+.21, 15.93, z+.27, IRON)
            k.box(x-.16, 15.93, z-.22, x+.16, 15.96, z+.22, OPAL)
            k.lamp(x, 16.18, z, (17, 11, 7), .3, group=0)
    for x in range(-32, 33, 2):
        k.box(x-.042, 23.83, -1.57, x+.042, 24, 1.57, STEEL)
    for z in (-1.42, 1.42):
        k.box(-32, 23.57, z-.1, 32, 24.01, z+.1, IRON)
    for x in (-10, -6, -1, 5):
        k.lamp(x, 8.7, -1.98, (9, 6, 4.8), .72, group=0)


def rig(k):
    # The wheelhouse, its handrails and the mast hoops.
    for x, z, yaw in ((.3, 0, -90), (3.4, 0, 90), (1.85, 1.47, 0), (1.85, -1.47, 180)):
        with k.at(x, 3.3, z, turn=yaw):
            for u in (-.99, -.33, .33, .99):
                k.box(u-.31, .19, -.02, u+.31, 1.16, .053, BRASS)
                k.box(u-.264, .24, .053, u+.264, 1.1, .061, coat('gloss', 34, 55, 68, SHINY))
                k.line([(u-.25, .71, .066), (u+.02, 1.081, .066)], .025, STEEL)
            k.box(-1.41, -.09, 0, 1.41, .08, .1, OAK)
    k.lathe([(.21, 2.94), (.132, 5.38), (.079, 7.45)], 12, OAK, (-1.7, 0, 0))
    for y in (3.43, 4, 5.68, 6.71, 7.19):
        k.lathe([(.17, y), (.17, y+.13)], 12, BRASS, (-1.7, 0, 0))
    k.tube([(-6.93, 3.88, 0), (-1.7, 7.29, 0), (6.92, 3.35, 0)], .021, SOOT)
    for s in SIDES:
        p = np.array([(x, 2.98+.68*(x/7)**2-.19*x/7, s*(.115+2.18*(1-abs((x-1)/8)**3)))
                      for x in np.linspace(-7, 7, 16)])
        k.bars(p, p+[0, .62, 0], .035, BRASS)
        for y in (.27, .61):
            k.tube(p+[0, y, 0], .026, IRON)
        for x in (-4, 4):
            k.line([(x, -.02, 2.33*s), (x, 1.3, (1.64 if x < 0 else 1.97)*s)], .21, NUT)
            k.tube([(x, -.32, s*2.39), (x, 4, s*2.258)], .091, BRASS, 8)
            for y in (1.2, 3.97):
                k.tube([(x+.205*math.cos(t), y+.264*math.sin(t), s*(2.4-y*.032))
                        for t in np.arange(16)*math.pi/8], .059, BRASS, 7, closed=True)


def cast_post(k):
    k.lathe([(.24, 0), (.24, .15), (.19, .21), (.17, .84), (.114, .94), (.084, 3.78),
             (.13, 3.86), (.064, 4.04), (.02, 4.1)], 12, IRON)
    for y, r in ((.21, .204), (.73, .194), (.92, .151), (3.61, .119), (3.87, .146)):
        k.lathe([(r, y), (r, y+.057)], 12, BRASS)
    for s in SIDES:
        k.line([(0, 3.49, 0), (s*.91, 3.49, 0), (s*.91, 3.24, 0)], .048, IRON)
        k.tube([(0, 3.91, 0), (s*.31, 3.84, 0), (s*.56, 3.56, 0), (s*.91, 3.49, 0)], .024, BRASS)
        k.tube([(s*.316+.158*math.sin(t), 3.66+.158*math.cos(t), 0)
                for t in np.arange(15)*math.tau/15], .022, IRON, closed=True)


def maintenance(k):
    # The overflow walk and its iron ladders. On the island a second way up
    # goes over the roof of the office to the back of the bridge.
    for s in SIDES:
        deck(k, -32, 32, min(10.99*s, 12*s), max(10.99*s, 12*s), 0)
        with k.at(z=s*11.98, turn=90+90*s):
            for y in (.16, .37, .5):
                k.tube([(-32, y, .06), (32, y, .06)], .043, IRON, 8)
            for x in range(-31, 32, 4):
                k.box(x-.064, .08, 0, x+.064, .62, .117, RUST)
            for x in (-26, 14):
                k.box(x-.34, 0, .08, x+.34, 1.68, .42, RUST)
                k.box(x-.25, .29, .42, x+.25, 1.42, .448, IRON)
                k.box(x-.22, .32, .448, x+.22, 1.39, .46, RUST)
                k.box(x-.17, 1.12, .46, x+.17, 1.17, .47, BRASS)
    k.tread((11.58, 4.62, 0), (21.42, 4.62, 0), 4.41, .34, 257)
    for x, z, a, b in ((21.42, -2.18, 0, 4.62), (16, -3.05, 4.62, 12.5)):
        with k.at(x, a, z, turn=90):
            h = b-a
            for d in (-.37, .37):
                k.tube([(d, 0, .15), (d, h+.73, .15), (d, h+.73, -.26), (d, h, -.26)], .046, BRASS, 8)
            for y in np.arange(.21, h, .272):
                k.tube([(-.37, y, .15), (.37, y, .15)], .031, STEEL)
            k.grip('LADDER', (0, 0, .15), (0, h, .15), (0, 1), 17)
            k.grip('LEDGE', (-.36, h, 0), (.36, h, 0), (0, 1), 17, 3)
    for x in (11.13, 15.86):
        for z in np.arange(-17, 17, 1.7):
            k.line([(x, 11.58, z), (x, 10.87, z+.85), (x, 11.58, z+1.7)], .093, RUST)
        for y in (10.86, 11.65):
            k.box(x-.125, y-.069, -17.95, x+.125, y+.07, 17.95, IRON)
    for z in (-17.34, 17.34):
        for x in (11.4, 15.52):
            k.box(x-.21, 10, z-.22, x+.21, 11.78, z+.22, RUST)
    for x in (-19.98, 20.02):
        k.grip('BEAM', (x, 15.6, -17), (x, 15.6, 17), flags=16, free=.7)


def stores(k):
    # A coil of hawser and a riveter's chest on a quay truck.
    with k.at(-18.75, 0, 2.74, turn=-19):
        k.solid(-.53, -.7, .53, .7, 0, 1.05)
        for x in (-.41, .41):
            k.line([(x, .26, -.7), (x, .95, -.8), (x, 1.07, -.92)], .043, IRON)
            for z in (-.49, .49):
                k.tube([(x-.068, .137, z), (x+.068, .137, z)], .136, SOOT, 12)
                k.tube([(x-.074, .137, z), (x+.074, .137, z)], .079, STEEL, 10)
        k.tube([(-.44, 1.07, -.92), (.44, 1.07, -.92)], .034, NUT, 9)
        k.box(-.54, .241, -.74, .54, .316, .74, IRON)
        with k.papered('cd_teak', 1.74):
            k.box(-.474, .316, -.659, .474, .813, .64, None)
        for x in (-.331, .331):
            k.box(x-.036, .318, -.671, x+.036, .827, .654, STEEL)
        for z in (-.64, .64):
            for y in (.374, .758):
                k.box(-.481, y-.03, z-.041, .481, y+.03, z+.041, OAK)
        rope = coat('fabric', 209, 174, 118)
        k.tube([(.302*math.sin(t), .864+t*.0117, .457*math.cos(t))
                for t in np.linspace(0, math.tau*4, 128)], .037, rope, 7)
        k.tube([(0, 1.16, .457), (.25, 1.12, .43), (.44, .98, .62),
                (.5, .77, .68), (.525, .49, .7)], .037, rope, 7)
    for x, z, turn in [(-16.98, -4.32, 76), (-13.16, 4.55, 17), (26.9, 4.46, -32)]:
        k.put('kd_bin', x, 0, z, turn=turn)
        k.drum(x, z, .28, 0, .83)
    for x, z in ((-14, -11.52), (5, 11.53)):
        with k.at(x, 0, z, turn=180 if z > 0 else 0):
            rail(k, (-3, 0, .46), (3, 0, .46), BRASS)
            k.box(-.33, 0, -.136, .33, .92, .26, RUST)
            k.box(-.235, .42, .26, .235, .815, .27, IRON)
            k.tube([(.28, .65, .26), (.55, .23, .32), (.8, .05, .24), (2, .05, -.17)], .026, SOOT)
