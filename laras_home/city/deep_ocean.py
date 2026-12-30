"""Ocean Terminal, the boat trains. Work along the island from west to east."""
import math
import numpy as np

import paint_deep_cd
from deep_hall import link, wood_door
from deep_things import IRON, NUT, SOOT
from kit import arch, rgb
from places_under import deep_room
from room_kit import RoomKit, coat, SHINY, ALWAYS
from things_under import board, cage, STEEL, MILK, INK

BRASS = coat('gloss', 105, 78, 45, SHINY)
OPAL = coat('gloss', 252, 188, 126, ALWAYS)
EDGE = coat('gloss', 196, 149, 88, SHINY)
SIDES = (-1, 1)
POST_X = (-24, -17.9, -10, -5.6, 5.9, 10, 17.6, 24, 30)
NAVY = coat('gloss', 23, 49, 83, SHINY)
CHROME = coat('gloss', 185, 190, 194, SHINY)
IVORY = coat('gloss', 229, 217, 197, SHINY)
SKY = coat('gloss', 196, 219, 235)


def deck(k, a, b, l, r, y, tint=0xffffffff):
    with k.papered('cd_flags', 2.2, tint, shiny=True):
        k.floor(a, l, b, r, y, None)
    k.tread((a, y, (r+l)/2), (b, y, (r+l)/2), (r-l)/2, .38, 257)


def rail(k, p, q, metal=CHROME):
    n = max(1, math.ceil(math.dist(p, q)/1.46))
    pts = np.linspace(p, q, n+1)
    k.bars(pts, pts+[0, 1.06, 0], .052, metal, caps=True)
    for y in (.2, .55, .83, 1.06):
        k.tube(np.array([p, q])+[0, y, 0], .042 if y > 1 else .024, metal)
    for a, b in zip(pts, pts[1:]):
        link(k, a, b, .088)


def island(k, edge, dock=False):
    for s in SIDES:
        # The service walk beyond each line.
        if not dock:
            a, b = sorted((13.4*s, 17*s))
            deck(k, -32, 32, a, b, 0)
    deck(k, -32, 32, -edge, edge, 0, rgb(219, 217, 212) if dock else 0xffffffff)
    for s in SIDES:
        z = s*(edge+1.7)
        n = int(s < 0)
        k.mark(f'track_{n}', 0, 0, z, 90*s)
        k.mark(f'edge_{n}', -32, 0, s*edge)
        k.mark(f'edge_{n}b', 32, 0, s*edge)
        k.solid(-32, z-1.63, 32, z+1.63, -1, 4.1, True)
        k.floor(-32, z-1.8, 32, z+1.8, -.84, 'gravel')
        k.boxes([(x-.1, -.84, z-1.46, x+.1, -.74, z+1.46) for x in np.arange(-31.88, 32, .58)], NUT)
        for d in SIDES:
            for h in (-.38, -.51, -.65):
                k.tube([(-32, h, z+d*1.58), (32, h, z+d*1.58)], .032, SOOT)
        for d in (-1.27, -.72, .72, 1.27):
            k.box(-32, -.75, z+d-.05, 32, -.61, z+d+.05, IRON)
            k.box(-32, -.63, z+d-.067, 32, -.59, z+d+.067, STEEL)
        for d in SIDES:
            a = z+d*1.7
            k.box(-32, -.88, a-.035, 32, -.01, a+.035, IRON)
            k.box(-32, -.11, a-.068, 32, .005, a+.068, IVORY)
        a = s*(edge-.41)
        k.floor(-32, a-.076, 32, a+.076, .009, coat('gloss', 245, 191, 61))
        for x in (-27.5, -19.3, -11.9, -3.7, 3.7, 11.9, 19.3, 27.5):
            with k.at(x, 0, s*(edge-.206), turn=90-90*s):
                k.lying('ku_gap', -.68, -.083, .68, .083, .012)
        for end in SIDES:
            with k.at(end*32, 0, z, turn=-90*end):
                hole = arch(0, -1, 4.28, 5.2, 2.14, 20)
                k.wall(-2.7, -1.1, 2.7, 5.1, 0, 'granite' if dock else MILK, [hole], reveal=INK)
                k.around(hole, .32, .01, .22, 'yorkstone' if dock else NAVY)
                k.around(hole, .064, .231, .04, BRASS)
                if dock:
                    for j in range(15):
                        start, stop = (math.pi/15*t for t in (j+.025, j+.975))
                        key = j == 7
                        r = 2.69 if key else 2.53
                        q = [(d*math.cos(t), 2.06+d*math.sin(t), .327 if key else .277)
                             for d, t in [(2.14, start), (r, start), (r, stop), (2.14, stop)]]
                        k.quads([q], coat('granite', 255, 245, 215) if key else 'yorkstone')
                    for s1 in SIDES:
                        for j in range(5):
                            k.box(2.36*s1-.22, j*.61-.99, .19, 2.36*s1+.22, j*.61-.395, .305, 'yorkstone')
                # Twin aspect shunting signal on the far side of the track.
                u = end*s*2.41
                k.tube([(u, 0, .39), (u, 2.48, .39)], .068, IRON, 9)
                k.box(u-.2, 2.06, .21, u+.2, 2.88, .48, SOOT)
                for n, c in enumerate(((74, 238, 136), (238, 48, 31))):
                    y = 2.29+n*.36
                    lit = end*s == 1 if n else end*s < 0
                    k.tube([(u, y, .48), (u, y, .58)], .136, coat('gloss', *c, ALWAYS) if lit else IRON, 14)
                for j in range(21):
                    k.put('kd_ring', 0, 0, -2-4*j, turn=90)
                    if j%3 == 1:
                        k.put('cd_lamp', 1.7, 2.26, -2-4*j, turn=17*j, scale=.52)
                        k.put('kd_drop', 1.7, 2.26, -2-4*j)
                        k.lamp(1.7, 2.26, -2-4*j, (1.3, .83, .48), .17, group=0)


def grand_stair(k, a, b, z, low, high, half):
    count = round((high-low)/.16)
    p = np.linspace(0, 1, count+1)
    sign = np.sign(z)
    x = a+(b-a)*p
    y = low+(high-low)*p
    mid = z-sign*(.74*np.sin(math.pi*p)**2+.27*(1-p)**5)
    width = half+.52*(1-p)**7
    for i in range(count):
        u, v = mid[i:i+2]
        l, r = width[i:i+2]
        h = y[i+1]
        k.tread((x[i], y[i], u), (x[i+1], h, v), (l+r)/2, .32, 257)
        k.box(x[i], h-.28, u-l, x[i+1], h, u+l, coat('yorkstone', 218, 210, 196))
        k.box(x[i]-.022, h-.049, u-l, x[i]+.066, h+.004, u+l, CHROME)
    # One skin under the whole flight. Separate slabs left a crack at every tread.
    def edge(s, h):
        return np.stack([x, y+h, mid+s*(width+.05)], 1)
    for (p0, p1) in ((edge(-1, -.49), edge(1, -.49)), (edge(1, -.49), edge(1, -.1)), (edge(-1, -.1), edge(-1, -.49))):
        k.quads([[p0[i], p0[i+1], p1[i+1], p1[i]] for i in range(count)], NAVY)
    for i, d in ((0, 1), (-1, -1)):
        k.quads([[edge(-1, -.49)[i], edge(1, -.49)[i], edge(1, -.1)[i], edge(-1, -.1)[i]][::d]], NAVY)
    for s in SIDES:
        path = np.stack([x, y, mid+s*width], 1)
        k.line(path+[0, .032, 0], .176, IVORY, .42)
        k.bars(path[::2], path[::2]+[0, 1.04, 0], .048, CHROME)
        for h in (.23, .49, .76, 1.04):
            k.tube(path+[0, h, 0], .061 if h > 1 else .021, CHROME, 8)
        for u, v in zip(path[::2], path[2::2]):
            link(k, u, v, .09)


def stair(k, a, b, z, low, high, half, number=None):
    if number is None and low == 0:
        return grand_stair(k, a, b, z, low, high, half)
    moving = number is not None
    k.tread((a, low, z), (b, high, z), half, .32, 257)
    if moving:
        k.mark(f'esc_{number}_foot', a, low, z, 90)
        k.mark(f'esc_{number}_top', b, high, z, 90)
    if not moving:
        count = round((high-low)/.16)
        boxes = []
        for i in range(count):
            x = a+(b-a)*i/count
            y = low+(high-low)*(i+1)/count
            boxes.append((x, y-.24, z-half, x+(b-a)/count, y, z+half))
        k.boxes(boxes, IVORY)
        k.boxes([(x, y-.047, l, x+.042, y+.008, r) for x, _, l, _, y, r in boxes], NAVY)
    else:                                                       # its treads travel: kd_step, put there by the game
        for x, y in ((a, low), (b, high)):
            k.box(x-.33, y-.05, z-half, x+.33, y+.015, z+half, STEEL)
        for s in SIDES:
            for t in np.arange(.02, 1, .09):
                x, y = a+t*(b-a), low+t*(high-low)
                w = z+s*(half+.076)
                k.box(x-.13, y+.42, w-.105, x+.13, y+.51, w+.105, OPAL)
                k.lamp(x, y+.47, w, (.76, .49, .21), .17, group=0)
    d = .37 if moving else .29
    k.bars([(a, low-d, z)], [(b, high-d, z)], half*2+.32, NAVY, .32, caps=True)
    for s in SIDES:
        w = z+s*(half+.07)
        p, q = (a, low, w), (b, high, w)
        k.bars([(a, low+.14, w)], [(b, high+.14, w)], .16, STEEL if moving else IVORY, .94, caps=True)
        rail(k, p, q, CHROME)
        if moving:
            edge = [(a, low, w), (b, high, w)]
            k.line(np.array(edge)+[0, .48, 0], .181, coat('gloss', 150, 151, 148, SHINY), .75)
            k.line(np.array(edge)+[0, .157, 0], .201, coat('gloss', 145, 103, 59, ALWAYS), .041)
            for start in np.arange(0, 1, 1/14):
                t = np.array([start, start+1/14, start+1/14, start])
                xx = a+(b-a)*t
                yy = low+(high-low)*t+[.19, .19, .866, .866]
                for d in SIDES:
                    panel = np.stack([xx, yy, np.full(4, w+d*.092)], 1)
                    k.quads([panel[::d]], ('@cd_brush', None, SHINY),
                            uv=[(0, 1), (1, 1), (1, 0), (0, 0)][::d])
            for t in (.24, .35, .67, .82):
                k.line(np.array(edge)+[0, t, 0], .19, STEEL, .011)


def entrance(k, x, y, hall):
    with k.at(x, y, 0, turn=-90):
        cage(k, 2, 0, 0, hall)
        wood_door(k, -2, 'stairs', 1.7)
        k.use('ku_steps', -2, 1, .18, 1.6)
        k.mark('arrival', 0, 0, 2, 0)
        for a, b in ((-4.1, 1.08), (2.92, 4.1)):
            k.box(a, 0, -1.65, b, 3.27, 0, NAVY)
            k.solid(a, -1.65, b, .015, 0, 3.27, True)
        k.box(-4.1, 2.61, -1.65, 4.1, 3.27, .08, NAVY)
        board(k, 'kd_up', 0, 2.93, .13, 3.11, .45)
        light(k, 0, 2.66, 1.07, 3.24, 4.1, .73)
        k.box(-4.1, 3.24, -1.7, 4.1, 3.42, 1.36, STEEL)


def column(k, x, z, y, top, r):
    k.drum(x, z, r+.07, y, top)
    k.lathe([(r+.13, y), (r+.13, y+.22), (r, y+.4), (r, top)], 24, NAVY, (x, 0, z))
    for a, b in zip(np.linspace(y+1.32, top-.64, 7), np.linspace(y+1.32, top-.64, 7)[1:]):
        k.lathe([(r+.018, a), (r+.018, b)], 24, OPAL, (x, 0, z), ao=.78-.35*b/top)
    for h in np.linspace(y+1.32, top-.64, 7):
        k.lathe([(r+.064, h-.062), (r+.064, h+.062)], 24, CHROME, (x, 0, z))
        for dy in (-.075, .062):
            k.lathe([(r+.074, h+dy), (r+.074, h+dy+.016)], 24, BRASS, (x, 0, z))
    for a in np.arange(0, math.tau, math.pi/6):
        u, v = x+(r+.036)*math.cos(a), z+(r+.036)*math.sin(a)
        k.tube([(u, y+1.32, v), (u, top-.62, v)], .03, BRASS)
    for h in np.arange(y+2.2, top, 3):
        for s in SIDES:
            k.lamp(x, h, z+s*(r+.12), (6.5, 4.55, 2.6), .37, group=0)


def gallery(k, y):
    # Each bulge of the promenade is carried by a fluted pier.
    for s in SIDES:
        start = 2 if s > 0 else -18
        pts = [(x, s*(10.6-1.8*math.cos(x*math.pi/8)-(5.87 if y > 6 else 2.)*math.exp(-((x-9.8)/3.6)**2))) for x in range(-32, 33)]
        for (a, u), (b, v) in zip(pts, pts[1:]):
            if a >= 15:
                break
            if y > 6 and s < 0 and -4 <= a < 8:
                continue
            # The return flights have open headroom through the upper deck.
            t = s*(13 if y > 6 and start <= a < start+10 else 17)
            p = [(a, y, u), (b, y, v), (b, y, t), (a, y, t)]
            k.quads([p[:: -s]], IVORY)
            k.quads([np.array(p[::s])-[0, .76, 0]], MILK)
            k.tread((a, y, (u+t)/2), (b, y, (u+t)/2), abs(t-u)/2, .76, 257)
            for h, w, m in ((-.74, .49, NAVY), (-.81, .08, CHROME), (-.25, .25, IVORY), (-.09, .09, CHROME)):
                k.line([(a, y+h+w/2, u), (b, y+h+w/2, v)], .19 if m == NAVY else .24, m, w)
            if not (-28 <= a < -26 and (s > 0 or y > 6)):
                rail(k, (a, y, u), (b, y, v))
        for x in range(-29, 15, 4):
            if s < 0 and y > 6 and -4 <= x < 8:
                continue
            u = pts[x+32][1]+s*.83
            light(k, x, y-1.01, u, y-.75, 4.8, .49)
        for x in range(-29, 32, 4):
            if not (s < 0 and -4 < x < 12 and y > 6) and (y < 6 or not start < x < start+10):
                light(k, x, y-1.31, 12.9*s, y-.7, 9.2)
        if y > 6:
            deck(k, start, start+10, min(15*s, 17*s), max(15*s, 17*s), y)
            for z in (13*s, 15*s):
                rail(k, (start, y, z), (start+10, y, z))
                k.box(start, y-.76, z-.042, start+10, y, z+.042, NAVY)
            k.floor(start, min(15*s, 17*s), start+10, max(15*s, 17*s), y-.76, MILK, up=False)
            rail(k, (start, y, 13*s), (start, y, 15*s))
            stair(k, start, start+10, 14*s, 4.8, 9.6, .86)
    if y > 6:
        for x in (-4, 8):
            edge = -abs(pts[x+32][1])
            rail(k, (x, y, -17), (x, y, edge))
            k.box(x-.05, y-.76, -17, x+.05, y, edge, NAVY)
    deck(k, 15, 32, -17, 17, y)
    k.box(15, y-.71, -17, 32, y-.02, 17, NAVY)
    for l, r in ([(-8.94, -7.78), (-2.7, 2.7), (7.78, 8.94)] if y < 6 else [(-8.8, -2.85), (2.85, 8.8)]):
        rail(k, (15, y, l), (15, y, r))


def upper(k):
    # The observing galleries are closed to passengers. Rolled fascia, cove,
    # three polished rails and a row of cabins inside the sweep.
    for level, y in enumerate((12.54, 15.34)):
        for s in SIDES:
            xs = np.linspace(-32, 19, 103)
            def radius(x):
                return 8.32-2.5*math.cos((x-10)*math.pi/8)+.47*level
            for a, b in zip(xs, xs[1:]):
                if s < 0 and -5 <= a < 8:
                    continue
                u, v = radius(a)*s, radius(b)*s
                back = (11.55 if level else 14.4)*s
                p = [(a, y, u), (b, y, v), (b, y, back), (a, y, back)]
                k.quads([p[::-s]], IVORY)
                k.quads([np.array(p[::s])-[0, .62, 0]], MILK)
                for h, w, m in ((-.31, .62, IVORY), (-.28, .39, NAVY), (-.55, .06, CHROME),
                                (-.032, .07, CHROME), (-.609, .038, EDGE)):
                    k.line([(a, y+h, u), (b, y+h, v)], .16 if m == IVORY else .21, m, w)
                for h in (.27, .57, .92):
                    k.line([(a, y+h, u), (b, y+h, v)], .053, CHROME)
                if a%1 == 0:
                    k.box(a-.023, y, u-.026, a+.023, y+.95, u+.026, CHROME)
                if a%3 == 1:
                    light(k, a, y-.87, u+.74*s, y-.62, 3.6, .56)
            if s < 0:
                for a in (-5, 8):
                    # Elliptical return at the edges of the liner window.
                    r = (-radius(a)-back)*.5
                    direction = -1 if a > 0 else 1
                    arc = np.array([(a+direction*1.74*math.sin(t), y, back+r*(1-math.cos(t)))
                                    for t in np.linspace(0, math.pi, 17)])
                    k.slab(arc[:, [0, 2]].tolist(), y, IVORY)
                    k.slab(arc[:, [0, 2]].tolist(), y-.62, MILK, up=False)
                    for h, w, m in ((-.31, .62, IVORY), (-.28, .39, NAVY), (-.55, .06, CHROME),
                                    (-.032, .07, CHROME), (-.609, .038, EDGE)):
                        k.line(arc+[0, h, 0], .16 if m == IVORY else .21, m, w)
                    for h in (.27, .57, .92):
                        k.tube(arc+[0, h, 0], .033, CHROME)
                    k.bars(arc[::2], arc[::2]+[0, .94, 0], .052, CHROME)
                    light(k, a+direction*.97, y-.93, back+r, y-.62, 4.2, .55)
            if not level:
                for a in range(-30, 19, 4):
                    if s < 0 and -6 <= a < 10:
                        continue
                    with k.at(a, y, 11.38*s, turn=90+90*s):
                        k.box(-2, 0, -.17, 2, 2.63, 0, IVORY)
                        with k.at(y=.27):
                            bay(k, 3.43, 1.76, BRASS)
        for z in range(-10, 11, 4):
            with k.at(19, y-2.81, z, turn=-90):
                k.box(-2, 0, -.18, 2, 2.81, 0, IVORY)
                with k.at(y=.27):
                    bay(k, 3.48, 1.88, BRASS)
        k.box(18.24, y-.64, -11.6, 31.98, y, 11.6, IVORY)
        k.box(18.18, y-.51, -11.6, 18.26, y-.12, 11.6, NAVY)
        rail(k, (18.2, y, -11), (18.2, y, 11))


def mist(k, dock):
    # Transparent cross sections in the high air. The normals pick up the
    # skylight in the day cube and roll away from it towards the edges.
    with k.of(group='glass', dark=True, shade=False):
        for x in ((-4, 6, 16, 25) if dock else (6, 12, 17, 22)):
            verts, normals = [], []
            for h in np.linspace(0. if dock else 6, 23.84 if dock else 17.6, 10):
                centre = (.032*x-.029)*(24-h)*.17 if dock else 0.
                width = 2.69+.105*(24-h) if dock else 8.66
                for d in np.linspace(-1, 1, 13):
                    verts.append((x, h, centre+width*d*(1+.081*math.sin(.73*h+x+2*d))))
                    t = .36*d+.021*math.sin(h*.64+x+d*7)
                    fade = (1-abs(d)**1.42)*min(1, h/4 if dock else (h-6)/4)
                    normals.append((1., -(.88+.006*h)*fade, t))
            faces = [[i, i+1, i+14, i+13] for i in range(117) if i%13 != 12]
            n = np.asarray(normals)[faces].reshape(-1, 3)
            k.quads(np.asarray(verts)[faces], SKY, n=n/np.linalg.norm(n, axis=1)[:, None])


def canopy(k):
    arc = [(14+4*math.cos(a), 13*math.sin(a)) for a in np.linspace(-math.pi/2, math.pi/2, 25)]
    for (y, z), (h, w) in zip(arc, arc[1:]):
        with k.of(skylight=True, shade=False):
            k.poly([(-32, y, z), (32, y, z), (32, h, w), (-32, h, w)], SKY)
        k.box(-32, y-.08, z-.05, 32, y+.05, z+.05, STEEL)
        for a in (.25, .5, .75):
            yy, zz = y+(h-y)*a, z+(w-z)*a
            k.box(-32, yy-.025, zz-.018, 32, yy+.015, zz+.018, CHROME)
    for x in np.arange(-32, 32, .54):
        k.line([(x, y-.05, z) for y, z in arc], .038, STEEL, .047, up=(1, 0, 0))
    for x in range(-32, 33, 4):
        k.line([(x, y-.17, z) for y, z in arc], .48, CHROME, .6, up=(1, 0, 0))
    with k.at(y=17.96, tilt=90):
        k.window(-32, -11, 32, 11, 0)


def build_ocean():
    k = deep_room(64, 44, 18)
    k.floors.clear()
    with k.at(z=-22.35):
        island(k, 10)
        canopy(k)
        upper(k)
        mist(k, False)
        for s in SIDES:
            with k.at(32*s, 0, 0, turn=-s*90):
                with k.papered('kd_cream', .6, shiny=True):
                    k.rect(-17, 5.1, 17, 18, 0, None)
                for u in range(-16, 17, 4):
                    k.box(u-.145, 5.1, .001, u+.145, 17.94, .24, IVORY)
                for u in (-8.8, -7., -5.2, -3.4, -1.6, .2, 2., 3.8, 5.6, 7.4):
                    for h in (.14, 1.94):
                        k.picture('cd_glaze', u, h, u+1.8, h+1.8, .014, flags=SHINY)
                for u in (-7.2, -3.6, 3.6, 7.2):
                    k.box(u-.18, 0, .01, u+.18, 4.18, .26, IVORY)
                    light(k, u, 3.42, .62, 4.12, 6, .74)
                k.rect(-9, 0, 9, 5.1, 0, IVORY)
                for a in (-17, 14.4):
                    k.rect(a, -.88, a+2.6, 5.1, 0, IVORY)
                board(k, 'kd_ocean', 0, 2.17, .13, 5.7, .89)
            with k.at(z=s*17, turn=90+s*90):
                k.rect(-32, -.9, 32, 4.8, 0, MILK)
                if s < 0:
                    k.rect(-32, 4.8, -4, 14.1, 0, MILK)
                    k.rect(8, 4.8, 32, 14.1, 0, MILK)
                else:
                    k.rect(-32, 4.8, 32, 14.1, 0, MILK)
                k.box(-32, 13.92, 0, 32, 14.2, 4.12, IVORY)
                with k.papered('kd_cream', .6, shiny=True):
                    k.rect(-32, 0, 32, 4.05, .004, None)
                for a in range(-31, 32, 4):
                    k.box(a, .14, 0, a+.18, 4.03, .14, NAVY)
            stair(k, 5.4, 15, s*7.03, 0, 4.8, .55, int(s < 0))
            stair(k, 5.4, 15, s*4.4, 0, 4.8, 1.63)
            for x in (-16, 0, 16):
                column(k, x, s*8.1, 0, 14.15, .48)
                k.line([(x, 13.74, s*8.1), (x, 15.03, s*8.1), (x, 16.91, s*8.1)], .41, NAVY, .56)
                k.line([(x, 13.9, s*8.1), (x, 14.62, s*9.01), (x, 14.11, s*12.98)], .36, IVORY, .39)
                for dy in (.1, .23):
                    k.lathe([(.57, 14+dy), (.58, 14.06+dy)], 24, BRASS, (x, 0, s*8.1))
        gallery(k, 4.8)
        gallery(k, 9.6)
        entrance(k, 22, 4.8, 'ku_h4')
        column(k, 16.26, 0, 9.6, 17.99, .92)
        signal_walk(k)
        waiting(k, False)
        liner(k)
        luggage(k)
        fittings(k)
        angles = np.arange(128)*math.pi/64
        circle = np.stack([np.cos(angles), -np.sin(angles)], 1)
        k.poly([(-5.8+5.72*x, .013, 5.72*z) for x, z in circle], ('@cd_rose', None, SHINY),
               uv=.5+circle[:, [1, 0]]*(.5, -.5))
    return k


def models():
    lamp = RoomKit(None)
    lamp.lathe([(.035, -.48), (.17, -.39), (.204, -.34)], 12, BRASS)
    for i in range(6):
        h = -.34+i*.112
        lamp.lathe([(.186+i*.007, h), (.193+i*.007, h+.112)], 12, OPAL, ao=.96-i*.127)
    lamp.lathe([(.246, .33), (.27, .36), (.161, .43), (.05, .52)], 12, BRASS)
    for h, r in ((-.34, .205), (.325, .251)):
        lamp.lathe([(r, h), (r, h+.027)], 12, EDGE)
    for a in np.arange(6)*math.pi/3:
        c, s = math.cos(a), math.sin(a)
        lamp.tube([(.194*c, -.34, .194*s), (.241*c, .34, .241*s)], .009, EDGE, 4)
    lamp.lathe([(.233, .009), (.234, .027)], 12, EDGE)
    return {**cases(), 'cd_lamp': lamp}


def light(k, x, y, z, top, power=3., scale=1.):
    k.put('cd_lamp', x, y, z, turn=(x*47+z*11)%45, scale=scale)
    if top > y+.49*scale:
        k.tube([(x, y+.49*scale, z), (x, top, z)], .031*scale, IRON)
    k.lamp(x, y, z, (power, power*.49, power*.17), .34*scale)


def clock(k, x, y, z, top):
    k.put('kd_clock', x, y, z)
    k.tube([(x, y+1.7, z), (x, top, z)], .066, IRON)
    for j in range(4):
        with k.at(x, y, z, turn=90*j):
            k.mark(f'clock_{j}', 0, 0, 1.23)


def bay(k, w, h, metal=CHROME):
    k.box(-w/2, 0, 0, w/2, h, .08, IRON)
    k.picture('cd_pane', -w/2+.06, .08, w/2-.06, h-.07, .085, tint=rgb(205, 198, 196), flags=ALWAYS)
    for x in np.linspace(-w/2, w/2, 5):
        k.box(x-.029, 0, .08, x+.029, h, .14, metal)
    for y in (0, h*.68, h):
        k.box(-w/2, y-.035, .076, w/2, y+.035, .156, metal)
    k.box(-w/2-.09, -.084, 0, w/2+.09, .002, .27, metal)


def bench(k, x, y, z, turn):
    with k.at(x, y, z, turn=turn):
        k.put('kd_bench', 0, 0, 0)
        k.solid(-1.24, -.34, 1.24, .28, 0, 1.03)
        for a in (-.78, 0, .78):
            k.mark(f'sit_{len(k.seats)}', a, 0, .071)
            k.seat('bench', a, .071, way=(a, .88))


def fittings(k):
    # Half-round prow of the upper deck.
    pts = [(15-2.85*math.cos(t), 2.85*math.sin(t)) for t in np.linspace(-math.pi/2, math.pi/2, 21)]
    k.slab(pts, 9.6, IVORY)
    k.slab(pts, 8.89, MILK, up=False)
    for (a, u), (b, v) in zip(pts, pts[1:]):
        k.line([(a, 9.25, u), (b, 9.25, v)], .16, NAVY, .71)
        for y in (8.92, 9.57):
            k.line([(a, y, u), (b, y, v)], .23, CHROME, .094)
        rail(k, (a, 9.6, u), (b, 9.6, v))
        k.tread((min(a, b), 9.6, (u+v)/2), (15, 9.6, (u+v)/2), (v-u)/2, .71, 257)
    light(k, 13.6, 8.28, 0, 8.92, 9.4)
    # Cove light along the soffit, stepped reveals about the entrance.
    for h in (4.8, 9.6):
        for u in (-.61, -.17):
            k.box(14.958, h+u, -8.9, 15.075, h+u+.063, 8.9, CHROME)
    for z in (-6.45, -3.66, 3.66, 6.45):
        light(k, 16.19, 8.37, z, 8.92, 9.1, .86)
        k.box(20.46, 4.8, z-.19, 21.05, 8.89, z+.19, IVORY)
        for y in (4.9, 5.87, 8.38):
            k.box(20.4, y, z-.25, 21.1, y+.126, z+.25, BRASS)
        k.solid(20.46, z-.19, 21.05, z+.19, 4.8, 8.89, True)
    for z in (-5.28, 5.28):
        with k.at(19.69, 4.8, z, turn=-90):
            k.box(-1.35, 0, -.22, 1.35, 4.13, 0, IVORY)
            with k.at(y=.59):
                bay(k, 2.57, 2.91, BRASS)
            k.solid(-1.35, -.22, 1.35, 0, 0, 4.13, True)
    for s in SIDES:
        for y in (4.8, 9.6):
            k.grip('LEDGE', (15, y, 7.78*s), (15, y, 8.86*s), (-1, 0), 17, 3.65)
            x = 14.85 if y < 6 else 14.57
            z = 8.34*s
            k.tube([(x, y-4.8, z), (x, y+.41, z), (15.23, y+.41, z)], .071, BRASS, 9)
            k.grip('PIPE', (x, y-4.8, z), (x, y, z), (-1, 0), 17)
    for s in SIDES:
        with k.at(z=s*17, turn=90+90*s):
            for y in (0, 4.8, 9.6):
                for x in range(-30, 32, 4):
                    if s < 0 and -4 < x < 8 and y > 0:
                        continue
                    with k.at(x, y+.63):
                        bay(k, 3.52, 2.39)
                    k.box(x-2, y, 0, x-1.79, y+4.14, .32, IVORY)
        for x in (-25, -19, 22, 27):
            bench(k, x, 0, s*4.96, 90-90*s+x*.24)
        with k.at(32*s, 0, 0, turn=-90*s):
            for y in (5.8, 10.6):
                for a in range(-14, 15, 4):
                    with k.at(a, y):
                        bay(k, 3.47, 2.47)
        for d in SIDES:
            z = s*4.4+d*1.63
            for x, y in ((5.4, 0), (15, 4.8)):
                z = s*4.4+d*1.63+(-s*.27+d*.52 if x < 10 else 0)
                k.lathe([(.22, 0), (.22, .32), (.12, .39), (.115, 1.45), (.21, 1.52)], 12, BRASS, (x, y, z))
                k.lathe([(.08, 1.51), (.21, 1.64), (.25, 1.81), (.19, 1.97), (.04, 2.05)], 14, OPAL, (x, y, z), ao=.47)
                k.lathe([(.248, 1.79), (.258, 1.818)], 14, EDGE, (x, y, z))
                k.lamp(x, y+1.77, z, (4.2, 2.78, 1.18), .32, group=0)
    with k.at(17.6, 0, 0, turn=-90):
        k.box(-4.8, 0, -1.5, 4.8, 4.2, 0, NAVY)
        k.solid(-4.8, -1.5, 4.8, 0, 0, 4.2, True)
        board(k, 'cd_sailings', 0, 2, .15, 6.9, 3.53)
        light(k, 0, 3.67, 2.4, 4.19, 9.3, .74)
    clock(k, -21, 7.1, 0, 18)


def luggage(k):
    # The marks describe the rubber's top. Cases and slats face along local +z.
    # Two long straights jog inwards just before the end carousel.
    path = [(-23, 5.62), (-10, 5.62), (-5, 4.46), (3, 4.46)]
    for x, z, start in ((3, 5.26, 0), (-23, 6.42, math.pi)):
        for t in np.linspace(start, start+math.pi, 9)[1:]:
            path.append((x+.8*math.sin(t), z-.8*math.cos(t)))
        if x == 3:
            path.extend([(-5, 6.06), (-10, 7.22), (-23, 7.22)])
    y = 3.78
    skin = coat('gloss', 64, 65, 64, SHINY)
    for i, ((a, u), (b, v)) in enumerate(zip(path, path[1:])):
        yaw = math.degrees(math.atan2(b-a, v-u))
        k.mark(f'belt_{i}', a, y, u, yaw)
        with k.at(a, y, u, turn=yaw):
            d = math.hypot(a-b, u-v)
            k.box(-.6, -.412, -.05, .6, -.025, d+.05, SOOT)
            for s in SIDES:
                w = s*.61
                k.box(w-.041, -.41, -.096, w+.041, .052, d+.096, skin)
                for h in (-.407, .017):
                    k.box(w-.07, h, -.1, w+.07, h+.052, d+.1, IRON)
                for h in (-.29, -.052):
                    k.boxes([(w-.065, h, t, w+.065, h+.039, t+.038) for t in np.arange(.1, d, .27)], STEEL)
            if d > 2:
                k.boxes([(-.66, -.452, t, .66, -.392, t+.064) for t in np.arange(0, d, .63)], IRON)
                for t in np.arange(.3, d, 1.61):
                    k.box(-.67, -.41, t-.047, .67, .058, t+.047, IRON)
    for x in (-22, -15, -8, -1, 2.6):
        z = 6.42-1.16*np.clip((x+10)/5, 0, 1)
        k.drum(x, z, .177, 0, 3.38)
        k.lathe([(.246, 0), (.246, .33), (.143, .46), (.126, 2.72), (.23, 3.3)], 14, SOOT, (x, 0, z))
        k.lathe([(.15, 2.67), (.18, 2.82), (.37, 3.09), (.39, 3.23)], 16, BRASS, (x, 0, z))
        for h, r in ((.33, .251), (2.7, .183), (3.12, .399)):
            k.lathe([(r, h), (r, h+.044)], 16, EDGE, (x, 0, z))
        k.box(x-.15, 3.21, z-1.45, x+.15, 3.36, z+1.45, IRON)
        for s in SIDES:
            k.line([(x, 2.55, z), (x, 3.03, z+s*.47), (x, 3.24, z+1.12*s)], .083, BRASS)
        light(k, x, 2.78, z-1.16, 3.23, 5.1, .71)
        k.lamp(x, 4.85, z-1.68, (4.1, 2.48, 1.42), .47)
    for x, z, a in [(-10.7, 5.31, -24), (-9.39, 5.8, 12), (1.36, 6.31, 133)]:
        k.put('kd_trolley', x, 0, z, turn=a)
        with k.at(x, 0, z, turn=a):
            k.solid(-.43, -.64, .43, .63, 0, 1.17)


def cases():
    bag = RoomKit(None)
    bag.box(-.431, -.033, -.151, .431, 0, .151, IRON)
    bag.box(-.39, 0, -.13, .39, .011, .13, SOOT)
    stock = {'kd_belt': bag}
    for i, colour in enumerate(((127, 59, 28), (92, 48, 24), (74, 39, 27), (158, 73, 36), (148, 99, 54), (105, 60, 46))):
        m = coat('gloss', *colour, SHINY)
        bag = stock[f'kd_belt_case_{i+1}'] = RoomKit(None)
        with bag.at(y=.01, turn=90+(-1)**i*(i+1), scale=(.89+.04*i, .92+.08*(i%3), 1)):
            bag.box(-.37, 0, -.19, .37, .443, .19, m, bevel=.028)
            bag.box(-.372, .32, -.192, .372, .342, .192, NUT)
            for s in SIDES:
                x = .237*s
                bag.box(x-.027, 0, -.195, x+.027, .446, .195, NUT if i%2 else BRASS)
                for y in (.03, .41):
                    bag.box(s*.342-.031, y-.03, -.196, s*.342+.031, y+.03, .196, BRASS)
                bag.box(x-.037, .271, -.204, x+.037, .365, .204, BRASS)
                bag.box(x-.015, .295, -.21, x+.015, .34, .21, SOOT)
            bag.tube([(-.11, .44, 0), (-.088, .506, 0), (.088, .506, 0), (.11, .44, 0)], .017, BRASS)
            with bag.at(-.1, .19, .194, roll=i*11):
                bag.box(-.083, -.052, 0, .083, .052, .005, IVORY)
                bag.box(-.067, .011, .005, .067, .035, .008, NAVY)
                bag.box(-.058, -.031, .005, .046, -.014, .008, NUT)
            with bag.at(.1, .18, -.194, turn=180, roll=9-i*7):
                bag.box(-.067, -.049, 0, .067, .049, .007, IVORY)
                bag.box(-.058, -.034, .007, .058, .017, .011, NAVY)
    return stock


def liner(k):
    # Look past the quay windows to the riveted hull and the boat deck.
    with k.at(2, 4.8, -14.24, scale=(.75, 1, .49)):
        k.window(-8, .12, 8, 9.12, 0, clear=.49)
        k.rect(-8, 0, 8, 9.2, -4.9, coat('gloss', 104, 127, 153, ALWAYS))
        for s in SIDES:
            k.box(s*8-.08, 0, -5, s*8+.08, 9.25, .16, IVORY)
        k.box(-8, 0, -4.91, 8, .09, 0, IRON)
        for x in np.arange(-7.9, 8, 1.97):
            k.box(x, 0, -.074, x+.042, 9.18, .13, BRASS)
        k.box(-8, 9.06, -5, 8, 9.25, 0, IVORY)
        for x in (-8, 8):
            k.solid(x-.08, -5.52, x+.08, 0, 0, 9.25, True)
        k.box(-8, 0, -4.4, 8, 4.24, -2.8, coat('gloss', 44, 51, 60, SHINY))
        k.box(-8, 4.24, -4.4, 8, 5.8, -3.32, coat('gloss', 130, 141, 150, ALWAYS))
        for y in (1.49, 3.91, 4.24, 5.8):
            z = -2.8 if y < 5 else -3.32
            k.box(-8, y-.08, -4.5, 8, y+.06, z+.083, IRON if y < 4 else IVORY)
        for h in (1.02, 2.8, 4.81):
            for x in range(-7, 8, 3):
                k.lamp(x, h, -1.21, (1.8, 1.2, .87), .4)
        for i in range(-7, 8):
            for y in (.95, 2.83):
                k.tube([(i, y, -2.81), (i, y, -2.71)], .217, BRASS, 14)
                k.tube([(i, y, -2.71), (i, y, -2.7)], .168, OPAL if (i+y)%4 > 1 else SOOT, 14, ao=.42)
            k.box(i-.33, 4.57, -3.33, i+.33, 5.34, -3.29, IRON)
            k.box(i-.016, 5.8, -3.37, i+.016, 6.33, -3.34, STEEL)
        for y in (5.97, 6.28):
            k.tube([(-8, y, -3.35), (8, y, -3.35)], .022, STEEL)
        for x in range(-6, 8, 2):
            k.box(x-.035, 0, -2.8, x+.035, 4.21, -2.77, IRON)
            k.boxes([(x-.018, y, -2.77, x+.018, y+.036, -2.742) for y in np.arange(.15, 4.18, .18)], STEEL)
        with k.at(4.9, 5.79, -4.1, roll=-7, scale=(1, 1, .61)):
            k.lathe([(1.01, 0), (1.01, 2.05)], 24, coat('gloss', 132, 42, 40, ALWAYS))
            k.lathe([(1.02, 2.05), (1.02, 2.9)], 24, SOOT)
        for x in range(-8, 9, 2):
            k.box(x-.064, 0, -.09, x+.064, 9.18, .09, IRON)
        for y in np.arange(.1, 9.22, 1.51):
            k.box(-8, y-.05, -.075, 8, y+.05, .075, IRON)
        rng = np.random.default_rng(1934)
        with k.of(shade=False, dark=True):
            beads = []
            for x, y in rng.uniform((-7.95, .04), (7.95, 9.12), (1100, 2)):
                d = rng.uniform(.003, .012)
                beads.append([(x-d, y, .016), (x, y-d, .016), (x+d, y, .016),
                              (x, y+rng.exponential(.025), .016)])
            k.quads(beads, coat('gloss', 143, 166, 183, ALWAYS), ao=.31)
        k.solid(-8, -.16, 8, .016, 0, 9.2, True)
        rail(k, (-8, 0, .27), (8, 0, .27))


def waiting(k, dock):
    # Leave the full approach to each pair of train doors, and one continuous
    # path just behind the edge strip. The short queues are between those gaps.
    edge = 7.6 if dock else 10
    count = 0
    for s in SIDES:
        for x in (-30.1, -29, -26.1, -25, -23.6, -22.2, -20.9, -17.7, -16.5, -15.1,
                  -13.6, -10.4, -9.2, -7.8, -6.5, -5.2, -2.2, -.93, .4, 1.82,
                  5.23, 6.53, 7.71, 9.06, 10.34, 13.44, 14.8, 16.4, 17.74,
                  20.8, 22.15, 23.51, 24.77, 25.95, 29.07, 30.36):
            z = edge-(1.94 if dock else 1.66)+.22*math.cos(x*2.73+s)
            if dock:
                if any(abs(x-a) < 1.45 for a in (-22, -15, 8, 25)):
                    z = 6.26
                if any(abs(x-a) < .83 for a in POST_X):
                    continue
            else:
                if min(abs(x-a) for a in (-16, 0, 16)) < 1.16:
                    continue
            k.mark(f'stand_{count}', x, 0, z*s, 90-90*s+31*math.sin(x*4+s))
            count += 1
    if dock:
        for j, z in enumerate((-15, -12.6, -9, -6.4, -4.8, 2.16, 3.6, 5.2, 12.2, 15)):
            k.mark(f'lean_{j}', 11.39, 12.5, z, 90)
            k.mark(f'stand_{count}', 12.18, 12.5, z+.66, -93+j*3)
            count += 1
        for x in (-28.8, -25.2, -20.9, -16.8, -13.6, -7.4, -1, 1.3, 6.2, 23.6, 26.1, 30):
            k.mark(f'stand_{count}', x, 0, -3.08, 170+42*math.sin(x))
            count += 1
        k.mark('stall_0', 11.12, 0, 2.15, 90)
        k.mark('stall_1', 11.2, 0, -2.22, 90)
        k.mark('busk_0', -20.45, 0, 2.61, 160)
        k.mark('busk_1', 26, 0, -1.73, -55)
        k.mark('guard_0', -10.8, 0, -2.37, 58)
        k.mark('guard_1', 12.85, 12.5, 6.48, 123)
    else:
        for s in SIDES:
            for j, x in enumerate((-29, -24, -16, -8, 0, 8)):
                z = 11.1-1.8*math.cos(x*math.pi/8)-2.*math.exp(-((x-9.8)/3.6)**2)
                k.mark(f'lean_{j+3*(s+1)}', x, 4.8, s*z, 90-90*s)
                k.mark(f'stand_{count}', x+1.2, 4.8, s*(z+1.23), 90+90*s)
                count += 1
        k.mark('stall_0', 16.37, 0, -1.32, 91)
        k.mark('stall_1', 16.3, 0, 1.87, 76)
        k.mark('busk_0', -15.4, 0, -4.2, 18)
        k.mark('busk_1', 24, 0, 1.71, -80)
        k.mark('guard_0', 4, 0, -2.22, -67)
        k.mark('guard_1', 17.1, 4.8, 4.36, -92)
    assert count >= 60
    k.mark('sweep_0', -28.91, 0, 2.33, 81)
    k.mark('sweep_1', 28.93, 0, -2.02, -124)
    k.mark('barrier_0', 13.39 if dock else 19.73, 12.5 if dock else 4.8, -3.27, -90)
    k.mark('barrier_1', 13.39 if dock else 19.73, 12.5 if dock else 4.8, 3.28, -90)


def signal_walk(k):
    # Two service landings and the crosshead over the luggage line.
    for y, x in ((4.8, -27.5), (9.6, -26.45)):
        deck(k, -28, -26, 6.53, 11.4, y)
        k.box(-28, y-.29, 6.53, -26, y-.025, 11.4, NAVY)
        for a in (-28, -26):
            rail(k, (a, y, 6.53), (a, y, 10.59-1.8*math.cos(a*math.pi/8)))
        k.grip('LEDGE', (-26, y, 6.53), (-28, y, 6.53), (0, -1), 17, 3.9)
        k.grip('PIPE', (x, y-4.8, 6.44), (x, y, 6.44), (0, -1), 17)
        k.tube([(x, y-4.8, 6.44), (x, y, 6.44), (x, y, 6.71)], .086, BRASS, 10)
        for h in np.arange(y-4.65, y, 1.12):
            k.lathe([(.122, h), (.122, h+.117)], 10, STEEL, (x, 0, 6.44))
    k.box(-27.13, 9.32, -11.4, -26.87, 9.59, 6.53, NAVY)
    k.tread((-27, 9.59, -11.4), (-27, 9.59, 6.53), .13, .27, 257)
    k.grip('BEAM', (-27, 9.59, -11.4), (-27, 9.59, 6.53), flags=16, free=.26)
    for z in (-6.6, 6.3):
        k.tube([(-27, 9.36, z), (-27.36, 9.73, z), (-27.36, 17.45, z)], .036, CHROME)
    for z in (-5, 0, 5):
        light(k, -27, 8.56, z, 9.35, 6.7, 1.16)
