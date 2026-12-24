"""Mere Records: black ceiling, spotlights, plywood bins, a wall of sleeves, a counter nobody has seen the front of since 1980."""
import math

import numpy as np

import paint_b  # noqa: F401
import paint_b_shop  # noqa: F401
import paint_pubs  # noqa: F401
import things_b  # noqa: F401
from kit import Hole, rgb, strokes
from room_kit import FRONT, LIT, SHINY, WALL
from room_parts import door_frame, door_leaf, front_wall, glazed, hole, plain_door, steps_out
from things_card import hang_shut
from things_b import EDGES

PLY = None                                                    # birch: the tile of k.papered('birch', ..) round everything
BLACK, SATIN = ('gloss', rgb(20, 19, 21)), ('oak', rgb(34, 31, 33))
YELLOW = ('gloss', rgb(240, 186, 30))
HALOGEN, TUBE = (1., .83, .64), (.86, 1., .93)
LPS = 31


def spot(k, x, y, z, to, power=3.4, wide=(.80, .95)):
    """A head on the track, pointing at a place of the room."""
    d = np.array(to, float)-(x, y, z)
    d /= np.linalg.norm(d)
    k.box(x-.012, y+.06, z-.012, x+.012, y+.12, z+.012, BLACK)
    k.put('spot_b', x, y, z, math.degrees(math.atan2(d[0], d[2])), -math.degrees(math.asin(d[1])))
    p = np.array((x, y, z))+d*.09
    k.lamp(*p, tuple(q*power for q in HALOGEN), .045, tuple(d), *wide)


def rack(k, x0, x1, what, tiers, step=.345, low=.60, deep=.40, rise=.17, r=None, label=None, rim=.17):
    """Browsing bins of plywood in the frame of a wall: places side by side along x, tiers behind each other."""
    n = max(1, int((x1-x0)/step))
    w = (x1-x0)/n
    front = tiers*deep
    k.box(x0+.03, 0, 0, x1-.03, .08, front-.06, BLACK, 'bd')
    k.box(x0, .08, 0, x1, low-.02, front, PLY, 'b', bevel=.004)
    m = max(1, int(round((x1-x0)/.8)))
    for i in range(m):                                        # doors under the bins, with holes for fingers
        a, b = x0+(x1-x0)*i/m+.015, x0+(x1-x0)*(i+1)/m-.015
        k.box(a, .11, front, b, low-.05, front+.014, PLY, 'b', bevel=.003)
        with k.at((a+b)/2, low-.11, front+.0145, tilt=90):
            k.lathe([(.020, 0), (0, .0004)], 14, ('gloss', rgb(20, 14, 10)), cap=False)
    for t in range(tiers):                                    # t = 0 in front
        y, z1 = low+rise*t, front-deep*t
        z0 = z1-deep
        k.box(x0, y-.02, z0, x1, y, z1, PLY, 'b')
        k.box(x0, y-.02, z1-.012, x1, y+rim, z1, PLY, 'd', bevel=.003)
        for i in range(n+1):
            x = x0+w*i
            wide = .009 if 0 < i < n else .012
            k.box(x-wide, y, z0, x+wide, y+rim+(.02 if rim > .1 else 0), z1-.012, PLY, 'dbf')
        last = []
        for i in range(n):
            q = r.choice([q for q in range(10) if q not in last])
            last = [*last, q][-4:]
            k.put(f'{what}{q}', x0+w*(i+.5), y+.004, z1-.02, 0)
    k.box(x0, low, 0, x1, low+rise*(tiers-1)+rim+.07, .014, PLY, 'bd')
    if label:
        for i, (a, name) in enumerate(label):
            k.box(a-.155, low+.045, front, a+.155, low+.107, front+.005, BLACK, 'b')
            k.picture(name, a-.150, low+.048, a+.150, low+.104, front+.0055)
    k.solid(x0, 0, x1, front+.02, 0, low+.2)


def mere_records(k):
    with k.papered('birch', 1.2):
        shop(k)


def shop(k):
    s = k.site
    r = __import__('random').Random(11)
    w, d = s.w, s.d
    h = min(s.h, 3.30)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    # ------------------------------------------------------------------------------------------ the front
    brick, wood = ('stucco', rgb(238, 236, 230)), ('gloss', rgb(24, 23, 25), SHINY)
    dx = float(np.clip(s.door, x0+1.6, x1-1.6))
    door = hole(dx-.50, 0, dx+.50, 2.18)
    top, sill = 2.62, .52
    left, right = hole(x0+.12, sill, dx-.62, top), hole(dx+.62, sill, x1-.12, top)
    over = hole(dx-.50, 2.28, dx+.50, top)
    front_wall(k, [door, left, right, over], wood, y1=2.72)
    front_wall(k, [], brick, y0=2.72)
    with k.of(group=FRONT):
        k.box(s.left, 2.70, 0, s.right, 3.34, .16, SATIN, 'b', bevel=.012)                 # board and shutter box in one
        fw = min(6.2, s.right-s.left-.5)
        c = (s.left+s.right)/2
        k.picture('fascia_mere', c-fw/2, 2.70+.32-fw*112/1024/2, c+fw/2, 2.70+.32+fw*112/1024/2, .1615)
        k.box(s.left-.0, 3.34, 0, s.right+.0, 3.41, .22, wood, 'b', bevel=.012)
        k.box(c-1.9, 3.41, .10, c+1.9, 3.47, .40, ('alu', rgb(150, 150, 152)), '', bevel=.01)             # a trough that lights the board
        with k.at(0, 3.409, .33, tilt=90):
            k.box(c-1.8, -.02, 0, c+1.8, .02, .008, ('stucco', rgb(240, 246, 236), LIT), ao=.7)
        for q in (-1.3, 0, 1.3):
            k.lamp(c+q, 3.38, .36, tuple(v*.75 for v in TUBE), .10, (0, -.93, -.36), .0, .5)
        for q in (left, right):                                # black glazed tiles under the windows
            a, b = q.lo[0]-.02, q.hi[0]+.02
            k.box(a, .0, 0, b, .44, .03, ('metro', rgb(38, 36, 40), SHINY), 'b')
            k.box(a-.03, .44, 0, b+.03, .50, .07, wood, 'b', bevel=.01)
            for x in (a+.01, b-.01):                          # rails of the roller shutter
                k.box(x-.03, .5, 0, x+.03, 2.70, .045, ('alu', rgb(120, 120, 122)), 'b')
        for x in (s.left+.08, s.right-.08):
            k.box(x-.08, s.foot, 0, x+.08, 2.70, .06, wood, 'b', bevel=.012)
        # twelve inches of the wrong scale, over the street
        bx, by = s.right-.34, 3.98 if s.head > 4.05 else s.head-.2
        k.tube([(bx, 3.52, 0), (bx, 3.52, 1.02)], .018, BLACK, 8)
        k.tube([(bx, 3.42, .0), (bx, 3.50, .5)], .010, BLACK, 6)
        with k.at(bx, 3.06, .62, turn=90):
            for turn in (0, 180):
                with k.at(0, 0, 0, turn=turn, tilt=90):
                    k.lathe([(.42, 0), (.42, .010), (.405, .014), (.30, .016), (.29, .013), (.28, .016), (.20, .017), (.19, .013), (.16, .015), (.155, .012), (0, .012)], 48, ('gloss', rgb(16, 16, 18), SHINY), cap=False, sharp=70)
                with k.at(0, 0, 0, turn=turn):
                    q = np.array([(.145*math.cos(t), .145*math.sin(t), .0135) for t in np.linspace(0, math.tau, 33)[:-1]])
                    k.poly(q, ('@label_mere', None), uv=np.stack([.5+q[:, 0]/.30, .5-q[:, 1]/.30], 1))
        for q in (-.2, .2):
            k.tube([(bx, 3.52, .62+q), (bx, 3.42, .62+q*.9)], .006, BLACK, 5)
        # bills on the glass and beside it, their faces to the street
        k.picture('gig1', left.lo[0]+.10, .62, left.lo[0]+.10+.44, .62+.63, -.118)
        k.picture('gig0', right.hi[0]-.62, .60, right.hi[0]-.62+.44, .60+.63, -.118)
        k.picture('gig2', right.hi[0]-1.13, .60, right.hi[0]-1.13+.44, .60+.63, -.118)
        k.picture('rules', dx+.70, 1.72, dx+.70+.24, 1.72+.30, -.118)
    door_frame(k, door, wood, step='slate')
    steps_out(k, door, 'slate')
    glazed(k, left, wood, cols=1, z=-.13, rim=.06, sill=None, clear=.8)
    glazed(k, right, wood, cols=2, z=-.13, rim=.06, bar=.05, sill=None, clear=.8)
    glazed(k, over, wood, cols=1, z=-.13, rim=.05, clear=.8)
    i = door_leaf(k, door, ('gloss', rgb(238, 184, 30), SHINY), glass=(.42, 2.0), left=True, panels=1, knob='chrome', letter=False)
    with k.of(group=f'leaf{i}', dark=True, shade=False):
        k.picture('shut_card', dx-.13, 1.42, dx+.13, 1.42+.195, -.119)
        k.picture('gig3', dx-.36, .56, dx-.36+.26, .56+.37, -.119)
    hang_shut(k, 'mere', dx, 1.4165, -.1155)
    k.use('door', dx, 1.0, -.4)
    # backs of the bills
    with k.against('front'):
        for a, b, y, hh in ((left.lo[0]+.10, .44, .62, .63), (right.hi[0]-.62, .44, .60, .63), (right.hi[0]-1.13, .44, .60, .63), (dx+.70, .24, 1.72, .30)):
            k.rect(-a-b, y, -a, y+hh, -(WALL-.142), ('stucco', rgb(226, 222, 210)))

    # ------------------------------------------------------------------------------------------ the shell
    with k.papered('carpet_mere', 2.):
        k.floor(x0, zb, x1, zf, 0, None)
    ceil = ('stucco', rgb(26, 24, 27))
    k.floor(x0, zb, x1, zf, h, ceil, up=False)
    k.box(dx-.62, .001, zf-1.02, dx+.62, .014, zf-.10, ('cloth', rgb(96, 74, 48)), 'd')                 # a mat with a rim of brass
    k.boxes([(dx-.64, .0, zf-1.04, dx-.62, .016, zf-.08), (dx+.62, .0, zf-1.04, dx+.64, .016, zf-.08), (dx-.62, .0, zf-1.04, dx+.62, .016, zf-1.02)], 'gilt', 'd')
    with k.papered('brick_painted', 1.35, rgb(232, 172, 44)):
        with k.against('right'):
            k.plate([(-d/2, 0), (d/2, 0), (d/2, h), (-d/2, h)], [], -.2, 0, None)
    with k.against('left'):                                   # slatted board for hooks, a groove every ten centimetres
        k.plate([(-d/2, 0), (d/2, 0), (d/2, h), (-d/2, h)], [], -.2, 0, ('stucco', rgb(104, 92, 108)))
        for y in np.arange(.15, h-.1, .10):
            k.rect(-d/2, y, d/2, y+.006, .001, ('cloth', rgb(22, 18, 24)))
            k.rect(-d/2, y+.006, d/2, y+.009, .001, ('gloss', rgb(150, 138, 152)))
    with k.papered('brick_painted', 1.35, rgb(58, 54, 62)):
        with k.against('back'):
            k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [], -.2, 0, None)
        with k.against('front'):
            k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in (door, left, right, over)], -.12, 0, None)
    for z in np.arange(zf-.35, zb+.1, -.55):                 # joists, a duct, a pipe, all under one coat of black
        k.box(x0, h-.13, z-.03, x1, h, z+.03, ceil, 'ulr')
    k.tube([(2.35, h-.36, zf-.3), (2.35, h-.36, zb+.3)], .17, ('alu', rgb(60, 58, 62)), 14)
    for z in np.arange(zf-1.0, zb+.4, -1.25):
        k.tube([(2.35+.174*math.cos(t), h-.36+.174*math.sin(t), z) for t in np.linspace(0, math.tau, 15)], .008, ('alu', rgb(90, 88, 92)), 5, closed=True)
    k.tube([(x0+.10, h-.2, zf), (x0+.10, h-.2, zb)], .022, ceil, 7)
    k.box(x0, 0, zb, x1, .12, zb+.016, BLACK, 'bd')
    k.box(x1-.016, 0, zb, x1, .12, zf, BLACK, 'rd')
    for q in (left, right):                                  # the stage of the windows
        a, b = q.lo[0]-.10, q.hi[0]+.10
        k.box(a, 0, zf-.52, b, sill+.03, zf, SATIN, 'd', bevel=.006)
        k.box(a, sill+.03, zf-.52, b, sill+.32, zf-.50, SATIN, 'd')
        k.solid(a, zf-.54, b, zf, 0, sill+.3)

    # what is in the windows
    def stand(name, x, z, y=sill+.03, size=.315, turn=0.):
        with k.at(x, y, z, turn=turn, tilt=-14):
            k.box(-size/2, 0, -.004, size/2, size, 0, ('stucco', EDGES[0]), 'f')
            k.picture(name, -size/2, 0, size/2, size, .0006, flags=SHINY)
    for x, n, t in ((left.lo[0]+.85, 'lp0', -6), (left.lo[0]+1.28, 'lp5', 5)):
        stand(n, min(x, left.hi[0]-.2), zf-.26, turn=t)
    span = right.hi[0]-right.lo[0]
    for j, (q, n, t) in enumerate(((.10, 'lp1', 8), (.26, 'lp29', -4), (.42, 'lp15', 6))):
        k.box(right.lo[0]+span*q-.2, sill+.03, zf-.40, right.lo[0]+span*q+.2, sill+.03+.14*(j % 2)+.02, zf-.10, YELLOW if j % 2 else SATIN, 'd')
        stand(n, right.lo[0]+span*q, zf-.24, sill+.05+.14*(j % 2), turn=t)
    for j in range(13):                                       # singles on threads
        x = right.lo[0]+.22+j*(span-.4)/12+r.uniform(-.05, .05)
        k.put(f'single{r.randrange(4)}', x, r.uniform(1.55, 2.12) if x < right.hi[0]-1.2 or r.random() < .5 else 1.95, zf-r.uniform(.10, .34), r.uniform(-50, 50))
    for j in range(5):
        k.put(f'single{r.randrange(4)}', left.lo[0]+.75+j*.24, r.uniform(1.75, 2.0), zf-r.uniform(.12, .32), r.uniform(-50, 50))
    # the word in the window: glass bent by a man in Port Road
    glass = ('stucco', rgb(255, 40, 80), LIT)
    lines, _ = strokes('VINYL', .27)
    cx, cy, cz = (left.lo[0]+left.hi[0])/2, 2.20, zf-.02
    for q in lines:
        k.tube([(cx+a, cy+b, cz) for a, b in q], .012, glass, 7, ao=.55)
    k.tube([(cx-.62, cy-.06, cz), (cx+.62, cy-.06, cz)], .0075, ('stucco', rgb(40, 190, 255), LIT), 7, ao=.42)
    for x in (-.5, 0, .5):
        k.lamp(cx+x, cy+.10, cz-.03, (.24, .035, .07), .12)
    k.box(cx-.68, cy-.12, cz-.05, cx+.68, cy-.10, cz-.02, BLACK)
    for x in (-.66, .66):
        k.tube([(cx+x, cy-.11, cz-.035), (cx+x, top-.02, cz-.035)], .003, BLACK, 4)

    # ------------------------------------------------------------------------------------------ along the left wall: records
    lz0, lz1 = zf-1.35, zf-1.35-min(6.9, d-3.6)
    with k.against('left'):                                   # x of this frame: from the street to the back
        c = WALL+d/2
        a, b = -c-lz0, -c-lz1
        rack(k, a, b, 'lpbin', 2, r=r, label=[(a+(b-a)*(i+.5)/7, f'rack{(11, 1, 2, 3, 4, 5, 6)[i]}') for i in range(7)])
        # the wall of sleeves: three rows, on little ledges
        cols = int((b-a-.1)/.362)
        order = [(i*11+j*4+j) % LPS for j in range(3) for i in range(cols)]
        used, q = set(), 0
        for j in range(3):
            y = 1.36+j*.385
            k.box(a+.02, y-.012, 0, b-.02, y, .030, ('chrome', rgb(170, 170, 172)), 'b')
            for i in range(cols):
                x = a+.05+.362*(i+.5)+((b-a-.1)-cols*.362)/2
                n = order[(j*cols+i) % len(order)]
                while n in used and len(used) < LPS:
                    n = (n+1) % LPS
                used.add(n)
                if len(used) >= LPS:
                    used.clear()
                q += 1
                if r.random() < .03:
                    continue                                  # sold this morning
                with k.at(x, y, .022, tilt=-2.2, roll=r.uniform(-.8, .8)):
                    k.box(-.1575, 0, -.004, .1575, .315, 0, ('stucco', EDGES[r.randrange(4)]), 'fb')
                    k.picture(f'lp{n}', -.1575, 0, .1575, .315, .0002, flags=SHINY)
                    if r.random() < .8:                       # its price, on a sticker the colour of road works
                        k.rect(.092, .012, .148, .040, .001, ('gloss', r.choice((rgb(255, 120, 30), rgb(250, 240, 90), rgb(255, 120, 30)))))
                        for g in range(3):
                            k.rect(.100+g*.014, .020, .108+g*.014, .032, .002, ('gloss', rgb(30, 24, 26)))
        k.box(a+.4, 2.56, 0, a+.4+2.3, 2.92, .012, BLACK, 'b')
        lines, wide = strokes('TWELVE INCH', .17)
        for q in lines:
            k.line([(a+.4+1.15+x, 2.655+y, .016) for x, y in q], .020, YELLOW, .006, up=(0, 0, 1))
        k.put('fan_b', b-.5, 2.72, .0)
        # beyond the bins: the board, a shirt, bills one over the other
        k.put('tee_b', b+.62, 1.66, .006)
        k.picture('top_ten', a-1.04, 1.36, a-.46, 1.94, .012)
        k.box(a-1.07, 1.33, 0, a-.43, 1.97, .010, PLY, 'b')
        for i, (n, x, y, t) in enumerate((('gig4', b+.32, .92, 2), ('gig2', b+.80, .90, -1.5), ('gig1', b+1.28, .94, 1))):
            with k.at(x, y, .004+.001*i, roll=t):
                k.picture(n, -.22, 0, .22, .63, 0)
        k.put('speaker_b', a-.42, h-.62, .16, 0, 12)
        browse = [(a+(b-a)*(i+.5)/5, .8+.36) for i in range(5)]
        for x, z in browse:
            k.seat('browse', x, z, 180, 'ActBrowse')
    k.put('crate_lp', x0+.26, .0, zf-.96, 90, tint=rgb(40, 70, 130))
    k.drum(x0+.26, zf-.96, .2, 0, .4)

    # ------------------------------------------------------------------------------------------ the island
    ix, iz0, iz1 = -.42, zf-2.55, zf-2.55-min(3.45, d-7.4)
    long = iz0-iz1
    with k.at(ix, 0, (iz0+iz1)/2, turn=-90):                  # LPs, towards the left wall
        rack(k, -long/2, long/2, 'lpbin', 2, r=r, deep=.37, label=[(-long/2+long*(i+.5)/3, f'rack{(7, 8, 9)[i]}') for i in range(3)])
        for i in range(3):
            k.seat('browse', -long/2+long*(i+.5)/3, .74+.36, 180, 'ActBrowse')
    with k.at(ix, 0, (iz0+iz1)/2, turn=90):                   # discs of silver, towards the counter
        rack(k, -long/2, long/2, 'cdbin', 2, step=.158, r=r, deep=.37, rise=.15, low=.70, rim=.07, label=[(-long/2+long*(i+.5)/3, f'rack{(11, 1, 2)[i]}') for i in range(3)])
        for i in range(3):
            k.seat('browse', -long/2+long*(i+.5)/3, .74+.36, 180, 'ActBrowse')
    k.box(ix-.012, .70, iz1, ix+.012, 1.42, iz0, PLY, 'd', bevel=.004)
    for turn, names in ((-90, ('rack3', 'rack4', 'rack5')), (90, ('rack11', 'rack9', 'rack10'))):
        with k.at(ix, 0, (iz0+iz1)/2, turn=turn):
            for i, n in enumerate(names):
                x = -long/2+long*(i+.5)/3
                k.picture(n, x-.45, 1.21, x+.45, 1.39, .013)
    for z in (iz0+.012, iz1-.012):                            # its ends, papered over
        with k.at(ix, 0, z, turn=0 if z > iz1 else 180):
            k.box(-.76, 0, -.02, .76, .92, 0, PLY, 'bd', bevel=.004)
            for i, (n, x, t) in enumerate((('gig3', -.52, 1.4), ('gig0', -.02, -1), ('gig4', .48, .8)) if z > iz1 else (('gig1', -.46, -1), ('gig2', .08, 1.2), ('gig0', .55, 0))):
                with k.at(x, .16, .002+.0012*i, roll=t):
                    k.picture(n, -.21, 0, .21, .60, 0)
    k.solid(ix-.78, iz1-.03, ix+.78, iz0+.03, 0, 1.4)

    # ------------------------------------------------------------------------------------------ the right wall: discs of silver, then the counter
    cz0, cz1 = zf-6.05, zf-6.05-min(3.0, d-7.6)               # the counter's ends along the room
    with k.against('right'):                                  # x of this frame: from the back to the street
        c = WALL+d/2
        a, b = c+cz0+.62, c+zf-1.45
        k.box(a, 0, 0, b, .58, .30, PLY, 'bd', bevel=.004)
        m = max(1, int((b-a)/.62))
        for i in range(m):
            q0, q1 = a+(b-a)*i/m+.012, a+(b-a)*(i+1)/m-.012
            for y in (.06, .32):
                k.box(q0, y, .30, q1, y+.24, .314, PLY, 'b', bevel=.003)
                k.box((q0+q1)/2-.05, y+.17, .314, (q0+q1)/2+.05, y+.185, .33, 'chrome', 'b')
        rows = max(1, int((b-a)/1.29))
        for j in range(7):
            y = .66+j*.178
            z = .235-j*.018
            k.box(a, y-.010, 0, b, y, z, PLY, 'b')
            k.box(a, y-.010, z, b, y+.018, z+.008, PLY, 'b')
            for i in range(rows):
                k.put(f'cdrow{r.randrange(8)}', a+(b-a)*(i+.5)/rows, y+.001, z-.012)
        for x in np.linspace(a, b, rows+1):
            k.box(x-.010, .58, 0, x+.010, 1.90, .235, PLY, 'bd')
        k.box(a, 1.89, 0, b, 1.91, .16, PLY, 'b')
        k.solid(a, 0, b, .33, 0, 1.9)
        for i in range(3):
            k.seat('browse', a+(b-a)*(i+.5)/3, .33+.38, 180, 'ActBrowse')
        for i, (n, x) in enumerate((('gig2', a+.30), ('gig1', a+.80), ('gig3', a+1.30), ('gig0', a+1.80), ('gig4', a+2.34))):
            if x+.24 < b:
                with k.at(x, 1.98, .012, roll=(-1.2, .6, -.4, 1.4, -.8)[i]):
                    k.picture(n, -.23, 0, .23, .657, 0)
        k.put('speaker_b', b+.42, h-.98, .16, 0, 12)
        # behind the counter: the discs that belong into the sleeves, and what plays them
        a, b = c+cz1, c+cz0-.02
        for y in (.10, .46, .82):
            k.box(a, y-.02, 0, b, y, .34, SATIN, 'b')
            m = int(round((b-a)/.62))
            for i in range(m):
                if (y, i) != (.82, 2):
                    k.put('lp_spines', a+(b-a)*(i+.5)/m, y, .315, scale=((b-a)/m-.026)/.60)
        k.box(a, .0, 0, b, .08, .30, BLACK, 'bd')
        k.box(a, 1.17, 0, b, 1.20, .42, PLY, 'b', bevel=.004)
        for x in np.linspace(a, b, m+1):
            k.box(x-.012, .08, 0, x+.012, 1.17, .34, SATIN, 'b')
        for i, x in enumerate((a+.45, a+1.02)):              # amplifier, tuner, tape
            k.box(x-.215, 1.205, .04, x+.215, 1.205+(.14, .10)[i], .36, ('gloss', rgb(150, 150, 152) if i else rgb(26, 26, 28), SHINY), 'd', bevel=.004)
            for j in range(4):
                with k.at(x-.14+j*.085, 1.255, .36, tilt=90):
                    k.lathe([(.016, 0), (.014, .02), (0, .021)], 12, 'chrome', cap=False)
            k.rect(x+.06, 1.29 if i == 0 else 1.275, x+.19, 1.315 if i == 0 else 1.29, .3608, ('gloss', rgb(70, 220, 250), LIT), .5)
        k.put('telephone', a+1.62, 1.20, .20, 14, tint=rgb(180, 40, 36))
        k.put('mug', a+1.88, 1.20, .22, 40, tint=rgb(240, 200, 60))
        k.put('ashtray', a+2.12, 1.20, .24, tint=rgb(40, 40, 44))
        k.put('boxes_b', a-.36, 0, .32, 20)
        with k.at(a+.10, 1.62, .008):                         # a row of the dear ones, over it
            for i, n in enumerate((2, 8, 24, 11, 13, 21, 3)):
                x = .20+i*.40
                if a+.10+x+.18 < b+.1:
                    k.picture(f'lp{n}', x-.1575, 0, x+.1575, .315, .004, flags=SHINY)
                    k.box(x-.17, -.012, -.008, x+.17, .327, .003, BLACK, 'b')
        k.picture('rules', a+.24, 2.10, a+.24+.42, 2.10+.525, .012)
        k.put('tee_b', a+1.42, 1.98, .012)
        for i in range(2):
            k.seat('serve', a+.7+i*1.2, .42+.36, 0, 'ActStand')
    kx = x1-1.62                                              # the edge the customers lean on
    deep = .58
    for (xa, za, xb, zb_, turn) in ((kx, cz0, kx, cz1, 0),):
        k.box(xa, 0, cz1, xa+deep, .96, cz0, SATIN, 'd', bevel=.006)
        k.box(xa-.05, .96, cz1-.03, xa+deep, 1.0, cz0+.03, PLY, '', bevel=.004)
        k.box(xa-.054, .966, cz1-.034, xa-.05, .994, cz0+.034, 'chrome', 'r')
    with k.at(kx, 0, (cz0+cz1)/2, turn=-90):                  # its front, under paper
        long = cz0-cz1
        z = .0012                                            # one over the other, seventeen years deep
        for i in range(24):
            what, ww, hh = (('stickers', .56, .28), ('gig0', .30, .43), ('flyers', .52, .335), ('gig1', .30, .43), ('stickers', .44, .22), ('gig3', .30, .43), ('gig4', .30, .43), ('stickers', .60, .30), ('gig2', .30, .43),
                            ('lp5', .20, .20), ('lp9', .20, .20), ('listen_card', .30, .15))[i % 12]
            x = -long/2+ww/2+.03+(long-ww-.06)*((i*.618) % 1)
            with k.at(x, .10+(.80-hh)*r.random(), z, roll=r.uniform(-7, 7)):
                k.picture(what, -ww/2, 0, ww/2, hh, 0)
            z += .0008
        k.solid(-long/2, -deep, long/2, .05, 0, 1.0)
        for i in range(2):
            k.seat('queue', -long/2+long*(.30+.42*i), .05+.32, 180, 'ActWait' if i else 'ActLean')
        k.use('mere_till', -long/2+long*.7, 1.1, .2, 11.9)
        k.mark('keeper_youngman', 0, 0, 0)
    # on the counter
    tz = cz0-.45
    k.box(kx+.16, 1.0, tz-.21, kx+.52, 1.14, tz+.21, ('gloss', rgb(58, 56, 54)), 'd', bevel=.01)
    with k.at(kx+.36, 1.16, tz, turn=90, tilt=22):          # its keys to whoever sells
        k.box(-.20, -.02, -.10, .20, .02, .12, ('gloss', rgb(66, 62, 58)), 'd')
        k.lying('till', -.18, -.08, .18, .11, .0215)
    k.box(kx+.22, 1.16, tz-.07, kx+.28, 1.30, tz+.07, ('gloss', rgb(48, 46, 44)), '', bevel=.006)
    with k.at(kx+.219, 1.24, tz, turn=-90):
        k.picture('till_sum', -.06, -.03, .06, .04, .0015, flags=LIT)
    k.put('badges_b', kx+.10, 1.0, tz-.52, -78)
    k.put('zines_b', kx+.10, 1.0, tz-.86, -84)
    k.put('charity', kx+.42, 1.0, tz-.42, -90)
    dz = cz1+.98
    k.put('deck', kx+.30, 1.0, dz+.0, 90)
    k.put('mixer_b', kx+.32, 1.0, dz-.40, 90)
    k.put('deck', kx+.30, 1.0, dz-.76, 90)
    for q in (dz, dz-.76):                                    # +x of the deck runs to -z here
        k.put('disc12', kx+.30, 1.086, q+.05, 40)
        k.put('arm_b', kx+.30-.115, 1.113, q-.165, 90-(27 if q == dz else 0))
    k.lying('lp1', kx+.02, dz+.24, kx+.335, dz+.555, 1.006, flags=SHINY)
    k.box(kx+.02, 1.0, dz+.24, kx+.335, 1.0055, dz+.555, ('stucco', EDGES[0]), 'd')

    # ------------------------------------------------------------------------------------------ the back: listening posts
    with k.against('back'):
        for i in range(3):
            x = -w/2+.62+i*.92
            k.box(x-.40, .86, 0, x+.40, 2.02, .035, PLY, 'b', bevel=.004)
            k.box(x-.40, .82, .035, x+.40, .86, .42, PLY, 'b', bevel=.004)
            for q in (-.38, .36):
                k.box(x+q, .60, .035, x+q+.02, .82, .30, PLY, 'bu')
            k.put('deck', x-.06, .86, .225)
            with k.at(x-.02, 1.13, .035):                     # the sleeve that is playing stands in a clip
                k.box(-.17, -.012, 0, .17, 0, .022, 'chrome', 'b')
                if i:
                    k.box(-.1575, 0, .003, .1575, .315, .007, ('stucco', EDGES[0]), 'fb')
                    k.picture(f'lp{(0, 11, 26)[i]}', -.1575, 0, .1575, .315, .0074, flags=SHINY)
                else:
                    k.mark('post_sleeve', 0, 0, .006)
            for j in range(5 if i == 0 else 0):               # a lamp for every record: which one it is
                with k.at(x-.02-.12+j*.06, 1.495, .035, tilt=90):
                    k.lathe([(.011, 0), (.011, .006), (0, .008)], 12, BLACK, cap=False)
                k.mark(f'post_lamp{j}', x-.02-.12+j*.06, 1.495, .044)
            k.picture('listen_card', x-.30, 1.62, x+.26, 1.90, .0365)
            k.put('hook_b', x+.31, 1.56, .035)
            if i:
                k.put('phones_b', x+.31, 1.575, .085, r.uniform(-12, 12))
                k.put('disc12', x-.11, .946, .225, 30*i)
                k.put('arm_b', x+.105, .973, .110, 0)
            else:
                k.mark('post_phones', x+.31, 1.575, .085)
                k.mark('post_disc', x-.11, .946, .225)
                k.mark('post_arm', x+.105, .973, .110)
                k.use('mere_listen', x, 1.15, .45, 1.0)
            k.solid(x-.40, 0, x+.40, .42, 0, 1.0)
            if i:
                k.seat('stand', x, .42+.32, 180, 'ActListen')
        xx = w/2-1.0
        plain_door(k, xx, ('gloss', rgb(40, 38, 42)), .76, 2.0, knob='chrome', frame_m=BLACK)
        k.picture('gig0', xx-.24, 1.18, xx+.20, 1.81, .022)
        k.box(-w/2+.10, 2.22, 0, -w/2+2.9, 2.62, .012, BLACK, 'b')
        lines, wide = strokes('TRY BEFORE YOU SULK', .17)
        for q in lines:
            k.line([(-w/2+1.5+a*.86, 2.335+b, .016) for a, b in q], .018, YELLOW, .006, up=(0, 0, 1))
        for n, x, y, t in (('gig3', w/2-2.36, 1.24, -1.6), ('gig4', w/2-1.86, 1.27, 1.1)):
            with k.at(x, y, .004, roll=t):
                k.picture(n, -.21, 0, .21, .60, 0)
        k.put('cinema_seat', w/2-2.05, 0, .36) if w > 6 else None
        for q in (-.29, .29):
            if w > 6:
                k.seat('bench', w/2-2.05+q, .34, 0, 'ActSitRead' if q < 0 else 'ActSit', .01, 8, (w/2-2.05+q, .95))
        if w > 6:
            k.solid(w/2-2.63, 0, w/2-1.47, .50, 0, .6)
    k.put('bucket_b', kx+.30, 0, cz1-.24, 0, tint=rgb(180, 30, 26))
    k.drum(kx+.30, cz1-.24, .16, 0, .4)
    k.put('crate_lp', x1-.30, 0, zf-1.00, 90, tint=rgb(200, 60, 40))
    k.drum(x1-.30, zf-1.00, .2, 0, .4)

    # ------------------------------------------------------------------------------------------ light
    tx = x0+1.75
    ly = h-.32
    for x, a, b in ((tx, zf-1.0, lz1-.3), (ix+.95, zf-1.4, cz1+.2)):
        k.box(x-.018, ly+.12, b, x+.018, ly+.155, a, BLACK)
        for z in np.arange(a-.4, b+.2, -1.6):
            k.box(x-.004, ly+.15, z-.004, x+.004, h, z+.004, BLACK)
    for i, z in enumerate(np.linspace(lz0-.45, lz1+.45, 6)):
        spot(k, tx, ly, z, (x0, 1.72, z-.1), 7.5, (.72, .95))
    for z in np.linspace(iz0-.4, iz1+.4, 3):
        spot(k, ix+.95, ly, z+.25, (ix+.30, .8, z), 5.5, (.74, .95))
    for z in (zf-2.3, zf-4.0):
        spot(k, ix+.95, ly, z, (x1, 1.35, z), 7., (.70, .94))
    spot(k, ix+.95, ly, cz0-.5, (kx+.3, 1.0, cz0-.55), 5., (.74, .95))
    for x in (left.lo[0]+.95, right.lo[0]+.75, right.lo[0]+2.05):       # the windows by night
        spot(k, x, ly, zf-1.0, (x, .75, zf-.22), 5., (.70, .93))
    for i in range(3):
        spot(k, -w/2+.62+i*.92, h-.34, zb+1.25, (-w/2+.60+i*.92, 1.20, zb), 4., (.80, .96))
    k.put('bulb', w/2-1.6, h, zb+1.2)                         # nobody has bought a shade for this one
    k.lamp(w/2-1.6, h-.46, zb+1.2, (.75, .58, .41), .04)
    for z in (cz0-.7, cz1+.6):                                # a tube over whoever has to add up
        k.box(x1-.86, h-.60, z-.62, x1-.74, h-.55, z+.62, BLACK)
        k.tube([(x1-.80, h-.615, z-.58), (x1-.80, h-.615, z+.58)], .0135, ('stucco', rgb(250, 240, 216), LIT), 8, ao=.8)
        for q in (-.34, .34):
            k.lamp(x1-.80, h-.66, z+q, (.62, .56, .44), .12)
        for q in (-.5, .5):
            k.box(x1-.803, h-.55, z+q-.003, x1-.797, h, z+q+.003, BLACK)
    k.boundary([(dx-.45, dx+.45)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    k.marks.update(eye=(.9, 1.6, -d*.42), name='Mere Records', height=h)


assert Hole
