"""The table of nods.py: which scene goes where, by the meaning of the place. n is nods.Nods; sizes in metres, distances in blocks."""
import math
from random import Random

import numpy as np
from shapely.geometry import LineString, Point

import bodies
import landmarks
import nods_big as big
import nods_bits as bits
import nods_sets as sets
from kit import M, rgb
from landmarks import Frame
from nods import BED, SEA, K, S, WHEN, when
from nods_big import cinder

FLOATS, ROLLS = bodies.FLOATS, bodies.ROLLS
BRICK = ('brick_red', 'brick_dark', 'brick_stock')
BARE = ('house_ground', 'house_ground_arch', 'timber_ground', 'panel_blank', 'panel')
BACK = ('service', 'mill_blank', 'house_blank', 'panel_blank')
SOOT = rgb(28, 26, 26)


def run(n):
    plots(n)
    shores(n)
    parks(n)
    streets(n)
    walls(n)
    small(n)
    waters(n)
    roofs(n)


# ---------------------------------------------------------------------------------------------------- plots of their own
def plots(n):
    f = n.plot('maze')
    if f:
        n.register('maze', big.maze, 200, reach=5.)
        n.one('maze', f)
        rows, gate = big.paths(10, 12, 237)
        x0, z0 = -10*big.CELL/2, -12*big.CELL-1.2
        for a, b, c, d in rows:
            n.bar(f, [(x0+a*big.CELL, z0+b*big.CELL), (x0+c*big.CELL, z0+d*big.CELL)], .3, 2.15, 'leaves')
        gx = x0+(gate+.5)*big.CELL
        n.register('tricycle', big.tricycle, 40, ('loose', 'steel', 7))
        n.one('tricycle', f, gx+2.3, 0, .1, 214, lie=True)
        n.register('carpet', big.carpet, 60)
        n.one('carpet', f, gx-5.2, 0, .3, -14, lie=True)
    f = n.plot('little_house')
    if f:
        n.register('little_house', big.little_house, 260, near=70, reach=5.)
        n.one('little_house', f)
        n.solids(f, [(-2.9, -10.2, 2.9, -4.6, 0, 5.4), (-4.9, -11.85, -4.8, -.1, 0, .9), (4.8, -11.85, 4.9, -.1, 0, .9), (-4.9, -.25, -.05, -.12, 0, .9), (1.15, -.25, 4.85, -.12, 0, .9)])
        n.register('balloons', big.balloons, 240, near=60, ground=False)
        n.one('balloons', f, 1.58, 6.3, -7.92)
    f = n.plot('guest_house', True)
    if f:
        n.register('guest_house', big.guest_house, 320, near=70, reach=5.)
        n.one('guest_house', f, 0, .02, .2)
        n.solids(f, [(-10.9, -8.8, 10.9, -4.4, 0, 3.5)])
        n.mark(f, [(-12.3, -4.4), (12.3, -4.4), (12.3, .1), (-12.3, .1)], 'gravel', lift=5.)
        n.lamp(f, -10.4, 2.6, 0, 9., (1., .35, .25), 1.)
        top = Frame(*f.uv(2., -21.), f.deg)
        top.level = float(n.lie(top.u, top.v))
        n.register('tall_house', big.tall_house, 420, near=80, reach=5.)
        n.one('tall_house', top)
        n.solids(top, [(-3.2, -7.5, 2.2, 0, 0, 11.), (-1.9, 0, .9, 1.6, 0, .5)])
        foot = Frame(*f.uv(1.5, -10.6), f.deg, 0.)
        foot.level = float(n.lie(foot.u, foot.v))
        rise = max(1., (top.level-foot.level)/M)
        n.register('garden_steps', big.garden_steps, 160, reach=3., run=7., rise=round(rise, 2))
        n.one('garden_steps', foot)
    f = n.plot('mason_yard')
    if f:
        n.register('mason_yard', big.mason_yard, 180, near=60, reach=5.)
        n.one('mason_yard', f)
        n.solids(f, [(-6.4, -.3, -2.1, 0, 0, 1.3), (2.1, -.3, 6.4, 0, 0, 1.3), (-6.4, -10.8, -6.15, -.3, 0, 1.9), (6.15, -10.8, 6.4, -.3, 0, 1.9), (-6.4, -10.8, 6.4, -10.55, 0, 2.4), (3.2, -9.4, 5.2, -8.4, 0, .9)])
        n.register('black_slab', big.black_slab, 160, 'fixed')
        n.one('black_slab', f, 1.25, 0, -8.6, 0, lie=True)
        n.register('bone', big.bone, 24)
        n.one('bone', f, .75, 0, -7.9, 64, lie=True)
    f = n.plot('crooked_house')
    if f:
        n.register('crooked_house', big.crooked_house, 260, near=70, reach=5.)
        n.one('crooked_house', f)
        n.solids(f, [(-3.1, -7.2, 3.1, -1.3, 0, 8.), (-4.45, -.26, .6, -.1, 0, .95), (1.7, -.26, 4.45, -.1, 0, .95)])
        n.register('fiddle_cases', big.fiddle_cases, 45)
        n.one('fiddle_cases', f, 2.45, .02, -.85, scale=.94, lie=True)
        n.register('bird_cage', big.bird_cage, 40, ground=False)
        n.one('bird_cage', f, 2.1, 2.3, -1.2)
        n.lamp(f, 1.4, 4.3, -.2, 6., (1., .8, .5), .6)
    f = n.plot('crow_ground')
    if f:
        n.register('play_yard', big.play_yard, 150, near=45, reach=3.)
        n.one('play_yard', f, 0, 0, -.1)
        for a, b in (((-8, -.1), (-1, -.1)), ((1, -.1), (8, -.1)), ((8, -.1), (8, -12.1)), ((8, -12.1), (-8, -12.1)), ((-8, -12.1), (-8, -.1))):
            n.bar(f, [a, b], .03, 1.1, 'steel')
        n.register('climbing', big.climbing, 100, reach=2.)
        c = Frame(*f.uv(1.2, -6.4), f.deg+12, f.level)
        n.one('climbing', c)
        n.solids(c, [(-1.5, -1., 1.5, 1., 0, 1.6)])
        from oddments import crow
        n.register('crow', crow, 90, near=18, ground=False)
        r = Random(63)
        perch = [c.uv(x, z)+(c.y(y), c.deg+t) for x, y, z, t in big.bars_at()]
        perch += [f.uv(x, z)+(f.y(y), f.deg+t) for x, y, z, t in [(-6.4+.55*i, 2.54, -9.3, 180*(i % 2)) for i in range(8)]+[(-7.5+1.7*i, 1.11, -.1, 0) for i in range(4)]]
        for i, (u, v, y, d) in enumerate(perch):            # the first dozen always; the others come when nobody looks (city_nods.cpp)
            n.out.thing('nod_crow', u*S, y, v*S, d+r.uniform(-25, 25), r.uniform(.92, 1.08), flags=WHEN if i >= 12 else 0, seed=when() | (i << 25 if i >= 12 else 0))
    f = n.plot('boat_hill', True)
    if f:
        y0, y1 = (float(n.lie(*f.uv(0, z))) for z in (-3., -29.))
        tilt = math.degrees(math.atan2((y1-y0)/M, 26.))
        g = Frame(*f.uv(0, -3.), f.deg, y0)
        n.register('slip_way', tilted(big.slip_way), 220, near=60, reach=3., tilt=round(tilt, 1))
        n.one('slip_way', g)
        b = Frame(*f.uv(0, -14.), f.deg, float(n.lie(*f.uv(0, -14.))))
        n.register('river_boat', tilted(big.river_boat), 360, near=70, reach=4., tilt=round(tilt, 1))
        n.one('river_boat', b, 0, .36)
        n.solids(b, [(-1.35, -4.6, 1.35, 4.5, 0, 3.4)])
    f = n.plot('round_villa', True)
    if f:
        n.register('round_villa', big.round_villa, 300, near=70, reach=5.)
        n.one('round_villa', f)
        n.solids(f, [(-3.6, -14., 4.2, -7.6, 0, 5.6), (-7.4, -.18, .1, 0, 0, .8), (1.9, -.18, 7.4, 0, 0, .8), (-7.4, -14.6, -7.2, -.18, 0, .8), (7.2, -14.6, 7.4, -.18, 0, .8), (-4.2, -4.6, -2.2, -2.6, 0, .3)])
        n.register('spout', big.spout, 90, reach=1., ground=False)
        n.one('spout', f, -3.2, .1, -3.6, 20, flags=WHEN, seed=when())
        for x in (-2.1, 1.):
            n.lamp(f, x, 4.2, -5.6, 5., (1., .9, .7), .5)
    f = n.plot('fallen_front')
    if f:
        n.put('fallen_front', f, big.fallen_front, 150, near=45, reach=4., scene=False)
        n.solids(f, [(-2.7, -7.6, 2.7, -7.5, 0, 3.2), (-2.7, -7.6, -2.6, -5.2, 0, 3.2), (2.6, -7.6, 2.7, -5.2, 0, 3.2)])
    f = n.plot('greenhouses')
    if f:
        n.put('greenhouses', f, big.greenhouses, 220, near=55, reach=4., scene=False)
        n.solids(f, [(x-1.35, -9.4, x+1.35, -.4, 0, 1.9) for x in (-5.4, -1.8, 5.4)])
        n.mark(f, cinder(Random(4), .5, -9.6, 3.1, -.4), 'paintline', rgb(26, 24, 24), 4.)
        n.mark(f, cinder(Random(5), .9, -8.8, 2.7, -1.2), 'soil', rgb(120, 116, 116), 6.)
    f = n.plot('earth_hill')
    if f:
        n.register('earth_hill', big.earth_hill, 150, near=40, reach=3.)
        n.one('earth_hill', f, .4, 0, -2.9, lie=True)
        n.solids(f, [(-.4, -3.6, 1.2, -2.2, 0, 2.)])
    f = n.plot('topiary')
    if f:
        n.put('topiary', f, big.topiary, 200, near=50, reach=3., scene=False)
        n.solids(f, [(-4.5, -.35, 4.5, -.05, 0, .55), (-3.25, -4.45, -2.35, -3.55, 0, 1.6), (-.4, -6.3, .8, -4.9, 0, .8), (2.3, -4.4, 3.4, -3.2, 0, 1.6)])
    f = n.plot('duster')
    if f:
        n.register('duster', big.duster, 340, near=70, reach=4.)
        n.one('duster', f, 1.6, 0, -8.6, 152, lie=True)
        g = Frame(*f.uv(1.6, -8.6), f.deg+152, float(n.lie(*f.uv(1.6, -8.6))))
        n.solids(g, [(-.6, -4.6, .6, 3.9, 0, 2.), (-5., .2, 5., 1.7, .2, 1.4)])
        n.register('bus_stop', sets.bus_stop, 90)
        n.one('bus_stop', f, -6.6, 0, -.5, lie=True)
    f = n.plot('wicker_legs')
    if f:
        n.register('wicker_legs', sets.wicker_legs, 200, near=40, reach=2.)
        n.one('wicker_legs', f, 0, 0, -2.3, lie=True)
        n.solids(f, [(-1.1, -2.7, 1.1, -1.4, 0, 3.4)])
    f = n.plot('lantern_court')
    if f:
        n.put('lantern_court', f, big.lantern_court, 170, near=55, reach=4., scene=False)
        n.solids(f, [(-4.5, -9., 4.5, -8.4, 0, 3.6), (-4.5, -8.4, -3.9, 0, 0, 3.6), (3.9, -8.4, 4.5, 0, 0, 3.6), (-4.5, -.3, -1.3, 0, 0, 3.), (1.3, -.3, 4.5, 0, 0, 3.)])
        n.register('lantern', big.lantern, 90, ground=False)
        n.register('lantern_out', big.lantern, 90, ground=False, lit=False)
        doors = [(0, -8.4, 0), (-3.9, -4.4, 90), (3.9, -4.4, -90), (0, -.3, 180)]
        for i, (x, z, a) in enumerate(doors):               # one door an evening, by the date (city_nods.cpp); as generated: the first
            c = Frame(*f.uv(x, z), f.deg+a, f.level)
            for s in (-1, 1):
                for kind in ('lantern', 'lantern_out'):
                    n.one(kind, c, s*1.05, 2.42 if i < 3 else 2.62, .4, flags=WHEN, seed=when() | (i+1) << 25 | (kind == 'lantern') << 24)
    f = n.plot('bell_pit')
    if f:
        n.register('bell_pit', sets.bell_pit, 150, 'fixed', near=40, reach=3.)
        n.one('bell_pit', f, 0, 0, -2.9, lie=True)
    f = n.plot('junk_yard')
    if f:
        n.put('junk_yard', f, big.junk_yard, 150, reach=4., scene=False)
        n.solids(f, [(-4.5, -7., -4.3, 0, 0, 2.3), (4.3, -7., 4.5, 0, 0, 2.3), (-4.5, -7., 4.5, -6.8, 0, 2.3), (-4.5, -.2, -1.7, 0, 0, 1.5), (1.7, -.2, 4.5, 0, 0, 1.5)])
        n.register('firewood', sets.firewood, 50)
        n.one('firewood', f, 2.5, 0, -6.7, lie=True)
        n.register('frame_twice', bits.frame_twice, 60)
        n.one('frame_twice', f, -2.6, 0, -3.2, 62, lie=True)
    f = n.plot('chapel')
    if f:
        n.put('chapel', f, big.chapel, 260, near=60, reach=4., scene=False)
        n.solids(f, [(-3.05, -9.4, 3.05, -1., 0, 5.)])
        n.register('barred_door', bits.barred_door, 80)
        n.one('barred_door', f, 0, 0, -.99)
    f = n.plot('torn_fence')
    if f:
        n.register('torn_fence', sets.torn_fence, 160, near=35, reach=1.)
        n.one('torn_fence', f, 0, 0, -4., lie=True)
        for a, b in (((-6, -4), (0, -4)), ((3, -4), (6, -4))):
            n.bar(f, [a, b], .05, 3.6, 'steel')
        n.register('tether', sets.tether, 45)
        n.one('tether', f, -.4, 0, -5.4, 20, lie=True)
        n.register('big_print', big_print, 60, ground=False)
        n.one('big_print', f, 1.1, 0, -1.9, 196, lie=True)
    f = n.plot('trolley')
    if f:
        n.register('rail_trolley', bits.rail_trolley, 90)
        n.one('rail_trolley', f, 1., 0, -3.4, 14, lie=True)
        n.register('nut', bits.nut, 26)
        for x, z, a in ((-4.2, -1.2, 20), (-3., -3.4, 200), (-1.6, -5.6, 120), (4.9, -.9, 310)):
            n.one('nut', f, x, 0, z, a, lie=True)
    f = n.plot('long_wall')
    if f:
        n.register('long_wall', bits.long_wall, 100, reach=1.5)
        n.one('long_wall', f, 0, 0, -2.9, lie=True)
        n.bar(f, [(-6., -2.9), (6., -2.9)], .3, 1.2)
        n.one('tree_b', f, 3.8, -.1, -4.1, 40, scale=1.35, lie=True)
        n.register('tin_box', bits.tin_box, 22)
        n.one('tin_box', f, 1.75, 0, -2.35, 70, lie=True)
    f = n.plot('zigzag', True)
    if f:
        q = [(-3.5, 21.4), (-2., 18.), (11.5, 14.2), (-10.5, 9.8), (8.5, 5.8), (-6., 2.6), (3.5, .2), (1.2, -.9)]
        from nods import HILLS
        way = LineString([f.uv(x, z) for x, z in q])
        n.turf(way.buffer(.45*K), ('soil', rgb(236, 216, 180)), HILLS['zigzag'], 5.)
        n.one('tree_b', f, 0, -.1, -1.8, 10, scale=1.15, lie=True)
        n.register('exercise_book', exercise_book, 26, ('loose', 'paper', .2))
        n.one('exercise_book', f, -2.7, 0, 20., 25, lie=True)


def tilted(build):
    def made(k, tilt=0., **a):
        with k.at(0, 0, 0, 0, tilt):
            build(k, **a)
    made.__module__, made.__name__ = build.__module__, build.__name__
    return made


def big_print(k):
    """One foot, three toes, as long as an arm: pressed into turf and full of rain."""
    from oddments import flat
    toes = [[(-.1, .1), (.1, .1), (.13, .5), (.05, .78), (0, .86), (-.05, .78), (-.13, .5)], [(-.16, -.05), (.02, .12), (-.2, .46), (-.42, .66), (-.5, .7), (-.46, .56), (-.3, .28)],
            [(-.02, .12), (.16, -.05), (.3, .28), (.46, .56), (.5, .7), (.42, .66), (.2, .46)]]
    heel = [(.2*math.cos(a), -.08+.26*math.sin(a)) for a in np.linspace(0, 2*math.pi, 12)[:-1]]
    for q in toes+[heel]:
        c = np.mean(q, 0)
        flat(k, [tuple(c+(np.array(p)-c)*1.22) for p in q], .006, ('soil', rgb(150, 130, 110)))
        flat(k, q, .010, 'glass')
    for a in np.linspace(.3, 6., 11):                       # turf pushed up round it
        x, z = .52*math.cos(a), .24+.62*math.sin(a)
        with k.at(x, -.01, z, a*57):
            k.box(-.06, 0, -.03, .06, .035, .03, ('soil', rgb(170, 150, 120)))


def exercise_book(k):
    """A child's, face down, a flower between its pages."""
    from oddments import book, ink
    book(k, .165, .21, .006, ink(196, 60, 50))
    k.tube([(.05, .007, .03), (.1, .008, .08), (.13, .006, .1)], .003, ink(70, 110, 50), 4)
    for i in range(5):
        a = i*1.2566
        k.poly([(.13, .008, .1), (.13+.02*math.cos(a), .008, .1+.02*math.sin(a)), (.13+.02*math.cos(a+.9), .008, .1+.02*math.sin(a+.9))][::-1], ink(240, 236, 226))


# ---------------------------------------------------------------------------------------------------- the shore
def beach(n, v, out, kind):
    """A frame on the beach at a height of the map, out metres from its wall, z to the sea; its level is the shingle's."""
    p = n.t.sights
    shore = min((q for q in n.c.wet['sea'].boundary.geoms) if hasattr(n.c.wet['sea'].boundary, 'geoms') else [n.c.wet['sea'].boundary], key=lambda g: g.distance(Point(336, v)))
    line = shore.intersection(LineString([(300, v), (480, v)]))
    u = min((g.x for g in getattr(line, 'geoms', [line]) if g.geom_type == 'Point'), default=338.)
    s = shore.project(Point(u, v))
    a, b = shore.interpolate(s-1.), shore.interpolate(s+1.)
    d = np.array([b.x-a.x, b.y-a.y])/math.hypot(b.x-a.x, b.y-a.y)
    e = np.array([-d[1], d[0]])
    if e[0] < 0:
        e = -e
    wide, foot = (62., 1.7) if kind == 'mud' else (26., 2.1)
    q = out/wide
    y = -p.tide+foot*max(0., 1-q)**1.3-1.1*q**4
    return Frame(u+e[0]*out*K, v+e[1]*out*K, math.degrees(math.atan2(e[0], -e[1])), y*M)


def shores(n):
    p = n.t.sights
    g = beach(n, 31., 19., 'mud')                           # its z looks back at the land
    f = Frame(g.u, g.v, g.deg+180, .4*M)
    n.register('stilt_house', big.stilt_house, 420, near=70, reach=4., ground=False, drop=round(.4-g.level/M, 1), run=18.6)
    n.one('stilt_house', f)
    n.scene('stilt_house', f)
    p.floor(f, (-4.4, 0, 0), (4.4, 0, 0), 3.8)
    p.floor(f, (0, -.08, 3.9), (0, -.08, 18.6), .75)
    n.solids(f, [(-3.1, -2.9, 3.1, 1.7, 0, 2.6)])
    n.lamp(f, 0, 2.6, 2.6, 8., (1., .8, .5), 1.)
    n.register('letter_box', big.letter_box, 60)
    n.one('letter_box', f, 1.25, 0, 20., 0, lie=True)
    f = beach(n, 11., 13., 'mud')
    n.register('shore_statue', big.shore_statue, 420, near=70, reach=3.)
    n.one('shore_statue', f, 0, .1, 0, 200)
    n.scene('shore_statue', f)
    n.solids(f, [(-1.3, -1.3, 1.3, 1.3, -1., 1.)])
    f = beach(n, 53., 50., 'mud')                           # a line that goes on under the sea
    top = SEA/M+1.
    bed = tuple((round(x-50., 1), round(-p.tide+1.7*max(0., 1-x/62)**1.3-1.1*min(1.1, x/62)**4-top+.05, 2)) for x in np.arange(3., 66., 7.))
    h = Frame(f.u, f.v, f.deg-90, top*M)
    n.register('drowned_halt', sets.drowned_halt, 420, near=70, reach=3., ground=False, bed=bed)
    n.one('drowned_halt', h)
    n.scene('drowned_halt', h)
    p.floor(h, (-4., 0, -.1), (4., 0, -.1), 1.2)
    n.lamp(h, -3.3, 2.7, -.9, 9., (1., .86, .58), 1.2)
    f = beach(n, 71., 9., 'beach')
    n.register('beach_piano', sets.beach_piano, 200, 'fixed', near=40, reach=2.)
    n.one('beach_piano', f, 0, .05, 0, 28)
    n.scene('beach_piano', f)
    f = beach(n, 113., 14., 'beach')
    n.register('shore_chess', sets.shore_chess, 90, 'fixed', reach=1.)
    n.one('shore_chess', f, 0, -.05, 0, 90)
    n.scene('shore_chess', f)
    f = beach(n, 99., 11., 'beach')
    n.register('ball_print', bits.ball_print, 40, ('loose', 'plastic', .4, ROLLS | FLOATS), reach=.6)
    n.one('ball_print', f, 0, .02, 0, 130)
    n.scene('ball_print', f)
    # On the quays.
    f = n.edge((458., 314.), (-7.8, -3.2, 7.8, 2.2), reach=150, quay=True, flat=.4)
    if n.put('sky_flats', f, big.sky_flats, 420, (-7.8, -4.5, 7.8, 2.6), near=70, reach=4., turn=180) and f:
        g = Frame(f.u, f.v, f.deg+180, f.level)
        n.register('dinghy', big.dinghy, 100, reach=2.)
        n.one('dinghy', g, -3.1, .1, .75, 12)
        n.solids(g, [(-7., -1.35, 7., -1.1, 0, 6.4)])
        for i in range(6):                                  # its steps can be climbed
            a, b = -.1+.6*i, .5+.6*i
            p.floor(g, (a, 2.2*i/6, -.73), (b, 2.2*(i+1)/6, -.73), .4, 1, .3)
    f = n.edge((340., 243.), (-1.5, -4.2, 1.5, 2.6), reach=60, over=4.1, wet=n.c.wet['docks'])
    if n.put('quay_coach', f, sets.quay_coach, 320, (-1.6, -4.5, 1.6, .2), near=60, reach=4., turn=180) and f:
        n.solids(f, [(-1.25, -4.1, 1.25, 5.6, .5, 2.9)])
    f = n.edge((146., 252.), (-1.3, -.7, 1.3, .1), reach=50, apart=12)
    n.put('bottle_row', f, sets.bottle_row, 34, (-1.2, -.5, 1.2, .1), y=.06, reach=.6)
    f = n.edge((345., 108.), (-.6, -.25, .6, .0), reach=40, apart=10)
    n.put('slippers', f, bits.slippers, 30, (-.6, -.3, .6, 0), y=.065, turn=180)
    f = n.edge((350., 200.), (-1., -.6, .8, .0), reach=40)
    n.put('sea_recorder', f, bits.sea_recorder, 34, (-1., -.6, .8, 0), y=.03)
    tops = []                                               # where long stairs begin that go down to the water
    for a in n.f.plats:
        if a[1] == 0. and a[4] < -1500 and a[7] > 1e5:
            p0, p1 = np.array([a[0], a[2]])/S, np.array([a[3], a[5]])/S
            d = (p1-p0)/np.linalg.norm(p1-p0)
            at = p0-d*.5
            tops.append((math.dist(at, (176., 254.)), *at, math.degrees(math.atan2(d[0], -d[1]))))
    f = next((Frame(*q[1:], 0.) for q in sorted(tops) if n.far_enough(q[1], q[2], 14)), None)
    if n.put('pram', f, sets.pram, 60, None, ('loose', 'steel', 22), y=.02) and f:
        n.register('spectacles', sets.spectacles, 14)
        n.one('spectacles', f, .5, .024, -.5, 40)
    f = n.edge((332., 250.), (-1.3, -2.3, 3.6, 2.2), reach=150, flat=.3)
    n.put('earth_boxes', f, bits.earth_boxes, 80, (-1.3, -2.3, 3.7, 2.2), 'fixed')
    f = n.edge((74., 247.), (-1.8, -1., 1.8, .9), reach=40, quay=True)
    n.put('lone_gate', f, sets.lone_gate, 170, (-1.8, -1.2, 1.8, 1.), near=30)
    if f:
        n.solids(f, [(-1.2, -.12, -.1, .12, 0, 2.6), (.95, -.12, 1.2, .12, 0, 2.6)])
        n.register('pebbles', pebbles, 26, reach=.6, ground=False)
        g = Frame(*f.uv(-1.2, 3.2), f.deg, SEA)
        n.one('boat_row', g, 0, 0, 0, 82, tint=rgb(66, 128, 118))
        n.one('pebbles', g, 0, 0, 0, 82)
    f = n.field((350., 186.), (-.9, -.8, .9, 1.2), n.walk, 40)
    n.put('shells', f, bits.shells, 26, (-.8, -.7, .8, 1.1), reach=.6)
    if f:
        n.one('phone_box', f, tint=rgb(150, 26, 24))


def pebbles(k):
    """Two stones on a boat's boards, tied up with string."""
    from oddments import C, ink, loft
    for x, z in ((.2, .1), (.35, -.05)):
        loft(k, [(x, .33, z-.05, .02, .015), (x, .335, z-.02, .042, .032), (x, .335, z+.02, .045, .034), (x, .33, z+.055, .02, .015)], ink(150, 148, 142), 10)
        t = np.linspace(0, 2*math.pi, 13)
        k.tube([(x+.047*math.cos(a), .335+.037*math.sin(a), z) for a in t], .003, (C, rgb(226, 216, 190)), 4, closed=True)
        k.tube([(x, .372, z), (x+.05, .32, z+.06), (x+.2, .3, z+.1)], .003, (C, rgb(226, 216, 190)), 4)


# ---------------------------------------------------------------------------------------------------- parks and lawns
def parks(n):
    queen, abbey = n.park("Queen's Park"), n.park('Abbey Meadows')
    f = n.field((queen[0]+13, queen[1]+4), (-4.4, -17., 4.4, 1.4), n.green, 34, gap=-1., flat=.9)
    if f:
        n.weed(f.shape(-6, -19, 6, 4))
        f.level = min(float(n.lie(*f.uv(x, 0))) for x in (-2, 0, 2))
        n.put('stair_statues', f, big.stair_statues, 420, (-5, -18, 5, 2), near=70, reach=5.)
        n.t.sights.floor(f, (0, 0, .2), (0, 34*.165, -34*.36), 1.8, 1, .5)
        n.solids(f, [(s*2.15-.35, -12.3+3.1*i, s*2.15+.35, -12.3+3.1*(i+1), -1, (12.24-3.1*i)*.458+.75) for s in (-1, 1) for i in range(4)])
        n.register('rose', big.rose, 24, ground=False)
        n.one('rose', f, .5, 11*.165+.005, -10.5*.36, 60)
    else:
        n.miss('stair_statues')
    f = n.field((queen[0]-16, queen[1]+9), (-7.8, -12., 7.8, 12.), n.green, 34, gap=-1., flat=.7)
    if n.put('tennis', f, sets.tennis, 200, (-8., -13., 8., 13.), near=36, reach=2.) and f:
        n.weed(f.shape(-8., -13., 8., 13.))
        n.mark(f, [(-7., -12.8), (7., -12.8), (7., 12.8), (-7., 12.8)], ('grass'), lift=2.)
        for a, b in (((-5., -11.9), (5., -11.9)), ((-5., 11.9), (5., 11.9)), ((-5., -11.9), (-5., 11.9)), ((5., -11.9), (5., 11.9)), ((-4.1, -11.9), (-4.1, 11.9)), ((4.1, -11.9), (4.1, 11.9)),
                     ((-4.1, -6.4), (4.1, -6.4)), ((-4.1, 6.4), (4.1, 6.4)), ((0, -6.4), (0, 6.4))):
            n.strip(f, [a, b], .06, 'paintline', lift=5.)
        n.register('tripod', sets.tripod, 40, ('loose', 'wood', 4))
        g = n.field(f.uv(11., 9.), (-.5, -.5, .5, .5), n.green, 14, apart=0)
        if g:
            n.one('tripod', g, turn=math.degrees(math.atan2(*(np.array(f.uv(0, 0))-(g.u, g.v))*(1, -1)))-g.deg)
    f = n.field((queen[0]+2, queen[1]-15), (-1.1, -.9, 1.3, 1.2), n.green, 26)
    if n.put('foil_umbrella', f, sets.foil_umbrella, 45, (-1.1, -.9, 1.3, 2.6)) and f:
        n.register('sweets', sets.sweets, 16, ground=False)
        for i in range(3):
            n.one('sweets', f, .2+.12*i, 0, 2.1+1.75*i, 6*i, lie=True)
    f = n.field((queen[0]-4, queen[1]+24), (-2.4, -3., 1.8, 1.1), n.green, 40, flat=.35)
    n.put('rock_picnic', f, bits.rock_picnic, 90, (-2.4, -3., 1.8, 1.3), near=22)
    if f:
        n.solids(f, [(-1., -2.7, 1.4, -.5, 0, 1.9)])
    f = n.field((330., 418.), (-1.3, -1.2, 1.9, 1.5), n.green, 40, flat=.4)
    if n.put('pine', f, sets.pine, 260, (-1.3, -1.2, 1.9, 1.5), near=40, reach=2.) and f:
        n.solids(f, [(-.2, -.2, .2, .2, 0, 3.)])
        n.register('pine_tin', sets.pine_tin, 34)
        n.one('pine_tin', f, .2, 0, .9)
    f = n.field((abbey[0]-13, abbey[1]-3), (-1.3, -1.2, 1.3, 4.2), n.green, 30, flat=.3)
    if n.put('old_well', f, sets.old_well, 90, (-1.3, -1.3, 1.3, 4.6), near=22) and f:
        n.solids(f, [(-.8, -.8, .8, .8, 0, 1.)])
        n.register('dumped_tv', sets.dumped_tv, 60, ('loose', 'wood', 24))
        n.one('dumped_tv', f, .3, 0, 3.6, 176, lie=True)
        n.strip(f, [(.05, .85), (.15, 1.6), (.02, 2.4), (.25, 3.2)], .34, 'paintline', rgb(40, 46, 30), 3.)       # something wet went from one to the other
    f = n.field((abbey[0]+14, abbey[1]+3), (-.8, -10., .8, 9.), n.green, 34, flat=1.2, gap=.0)
    if f:
        n.weed(f.shape(-1.2, -10, 1.2, 9.5))
        n.scene('hurdles', f, (-1.2, -9, 1.2, 9.5))
        n.register('hurdle', sets.hurdle, 70, reach=1.)
        for i in range(5):                                  # each on its own piece of ground
            n.one('hurdle', f, 0, 0, 7.6-4.*i, (i*7 % 5)-2, lie=True)
    else:
        n.miss('hurdles')
    f = n.field((abbey[0]+2, abbey[1]+12), (-1.7, -1.3, 1.7, .8), n.green, 40, flat=.4, apart=13)
    n.put('plugged_wall', f, plugged_wall, 90, (-1.7, -1.3, 1.7, 1.), near=20)
    if f:
        n.solids(f, [(-1.4, -.5, 1.4, 0, 0, 2.2)])
    f = n.field((106., 172.), (-5., -2.3, 5., 2.3), n.green, 24, flat=.36)
    n.put('candle_basin', f, sets.candle_basin, 90, (-5.1, -2.4, 5.1, 2.4), 'fixed', near=24)
    f = n.field((207., 416.), (-.7, -.7, .7, .7), n.green, 20)
    n.put('sand_plinth', f, sets.sand_plinth, 70, (-.7, -.7, .7, .7), 'fixed')
    # Castle Mound: something came down it.
    for a in np.linspace(3.6, 6.2, 27):
        u, v = 168+11.4*math.cos(a), 317+11.4*math.sin(a)
        f = Frame(u, v, math.degrees(a)+90.)                # z outwards, down the slope
        if n.clear(f.shape(-1.2, -1.2, 1.2, 1.2)) and n.green.contains(Point(u, v)):
            f.level = float(n.lie(u, v))-.05*M
            n.put('stone_ball', f, sets.stone_ball, 180, (-1.3, -6, 1.3, 1.5), near=36)
            n.solids(f, [(-.8, -.8, .8, .8, 0, 1.8)])
            n.strip(f, [(0, -13.), (.1, -9.), (-.1, -5.), (0, -.6)], .75, ('soil'), rgb(190, 180, 160), 5.)
            break
    else:
        n.miss('stone_ball')
    f = n.best([(abs(a-1.2)*9, 168+13.2*math.cos(a), 317+13.2*math.sin(a), 0.) for a in np.linspace(0, 6.28, 60)], (-.35, -.3, .35, .3), n.outside, flat=.3, apart=8)
    n.put('coconut', f, bits.coconut, 26, (-.35, -.3, .35, .3), reach=.6)
    # Lawns between the flats and behind the hedges.
    f = n.field((30., 128.), (-1.8, -1.1, 1.8, 1.1), n.lawn, 60)
    if n.put('swing_pair', f, bits.swing_pair, 100, (-1.8, -1.1, 1.8, 1.1)) and f:
        n.register('swing_hat', bits.swing_hat, 100, ground=False)
        n.one('swing_hat', f, .65, 2.3, 0, flags=WHEN, seed=when())
    # At the foot of some flats: a grille gone from a window, and what went through it, on the grass.
    f = n.wall((236., 34.), (-1.6, .06, 1.6, 3.9), 260, ('service', 'mill_blank', 'panel_blank', 'panel', 'house_blank'), False, street=False, off=.27)
    if n.put('broken_grille', f, sets.broken_grille, 70, (-1.6, 0, 1.6, 3.9), y=1.) and f:
        n.register('wash_stand', sets.wash_stand, 80, 'fixed')
        n.one('wash_stand', f, .1, 0, 2.7, 14, lie=True)
    f = n.field((284., 48.), (-.7, -.5, .8, .5), n.lawn, 60)
    n.put('plant_lawn', f, bits.plant_lawn, 40, (-.7, -.5, .8, .5))
    f = n.field((178., 24.), (-.8, -.6, .9, 1.7), n.lawn, 60)
    if f:
        n.register('tv_table', sets.tv_table, 70)
        n.one('tv_table', f)
        n.scene('tv_table', f, (-.8, -.6, .9, 1.7))
        for i in (0, 1):                                    # two pictures of nothing take turns, from dusk (city_nods.cpp)
            n.register(f'tv_picture{i}', sets.tv_picture, 45, ground=False, phase=i)
            n.one(f'tv_picture{i}', f, flags=WHEN, seed=when((16, 3)))
        n.lamp(f, 0, .8, .9, 4.5, (.6, .7, 1.), .5)
    else:
        n.miss('tv_table')
    f = n.field((112., 474.), (-5.6, -.3, 5.6, 1.3), n.lawn, 60, flat=.5)
    n.put('broken_fence', f, bits.broken_fence, 90, (-5.6, -.3, 5.6, 1.3))
    if f:
        n.bar(f, [(-5.4, 0), (-1.5, 0)], .04, 1.5, 'wood')
        n.bar(f, [(-.3, 0), (5.4, 0)], .04, 1.5, 'wood')
    f = n.field((62., 338.), (-2., -.4, 2., 1.4), n.lawn, 70, flat=.4)
    n.put('records', f, bits.records, 80, (-2., -.4, 2., 1.4))
    if f:
        n.bar(f, [(-1.8, 0), (1.8, 0)], .05, 1.4, 'wood')
    f = n.field((214., 36.), (-11., -.5, 11., .5), n.lawn, 120, flat=1.2)
    if f:
        n.scene('scraper', f, (-11., -.5, 11., .5))
        n.register('wire_fence', big.wire_fence, 120)
        n.one('wire_fence', f)
        n.register('scraper', bits.scraper, 34)
        n.one('scraper', f, 2.75, 0, .12, 20, lie=True)
    else:
        n.miss('scraper')
    f = n.field((24., 312.), (-.5, -.5, .5, .7), n.yard, 70) or n.field((30., 330.), (-.5, -.5, .5, .7), n.lawn, 90)
    n.put('hawk', f, bits.hawk, 50, (-.5, -.5, .5, .7))
    i = n.thing((60., 24.), ('tree_a', 'tree_b'), 90, want=lambda th: th['scale'] > 4096*.95)
    if i is not None:
        f = n.of(i)
        k = n.out.things[i]['scale']/4096.
        f.deg = 90*round(f.deg/90)
        n.register('knothole', bits.knothole, 26, ground=False)
        n.one('knothole', f, 0, 1.25*k, .235*k, scale=1.)
        n.scene('knothole', f)
    else:
        n.miss('knothole')


def plugged_wall(k):
    """The last of the abbey: a stump of wall, and in one of its stones a hole that somebody has stopped."""
    big.ruin(k, 2.9, 2.3, 7)
    with k.at(.35, 1.32, 0):
        bits.clay_plug(k)


def faced_wall(k):
    big.ruin(k, 2.6, 2.5, 3)
    with k.at(0, 1.35, 0):
        sets.stone_face(k)


# ---------------------------------------------------------------------------------------------------- streets and squares
def scorch(n):
    """Two lines on the road under the great clock: as from very hot tyres, and they simply stop."""
    hall = next(g for g, what, _ in n.c.sites if what == 'cityhall').centroid
    best = None
    for s in n.c.streets:
        if s.deck < 4 or s.kind in ('bridge', 'dual') or s.line.distance(hall) > 60:
            continue
        for t in np.arange(1, s.line.length-11, 1.):
            p, q, m = (s.line.interpolate(t+x) for x in (0, 10.5, 5.2))
            if math.dist((p.x, p.y), (q.x, q.y)) < 10.35:
                continue
            for side in (1, -1):
                a = math.degrees(math.atan2(q.y-p.y, q.x-p.x))
                f = Frame(m.x, m.y, a+90.)
                x = side*s.deck/4/K
                g = f.shape(x-1.1, -12.4, x+1.1, 12.4)
                if not n.drive.contains(g) or not n.clear(g, .0, False):
                    continue
                cost = m.distance(hall)
                if best is None or cost < best[0]:
                    best = cost, f, x
    if best is None:
        return n.miss('scorch')
    _, f, x = best
    f.level = float(n.lie(f.u, f.v))
    r = Random(1021)
    y = -48.
    for s in (-1, 1):
        w = [(x+s*.72, z) for z in np.arange(-12., 11.6, .6)]
        n.strip(f, w, .24, 'paintline', SOOT, y+4.)
        n.strip(f, w[:26], .34, 'paintline', rgb(74, 70, 68), y+3.)
        for i in range(9):                                  # where it burnt longest
            z = 11.2-1.2*i+r.uniform(-.3, .3)
            a = x+s*.72+r.uniform(-.06, .06)
            n.mark(f, [(a+q*math.cos(t), z+2.*q*math.sin(t)) for q, t in ((r.uniform(.13, .24), u) for u in np.linspace(0, 6.28, 10)[:-1])], 'paintline', SOOT, y+5.)
    n.scene('scorch', f)
    return f


def streets(n):
    hall = next(g for g, what, _ in n.c.sites if what == 'cityhall').centroid
    f = scorch(n)
    if f:
        i = n.thing((f.u, f.v), ('lamp_tall', 'lamp_old', 'lamp_quay', 'lamp_double'), 14, apart=0)
        if i is not None:
            g = n.of(i)
            n.register('loose_cable', loose_cable, 45)
            n.one('loose_cable', g, 0, 0, 0)
    play = n.c.nods.get('crow_ground')
    f = drain(n, (play.u, play.v) if play else (60, 100))
    n.put('drain_balloon', f, sets.drain_balloon, 60, (-.7, -.3, .4, .3))
    i = n.thing(n.street('Station Parade', .8), 'bench', 60)
    if i is not None:
        f = n.of(i)
        n.drop(i)
        n.put('bench_box', f, sets.bench_box, 60, body=('loose', 'wood', 72), reach=1.)
    else:
        n.miss('bench_box')
    i = n.thing(n.c.spots['theatre'].uv(0, 24), ('lamp_old',), 50) or n.thing(n.c.spots['theatre'].uv(0, 24), ('lamp_tall', 'lamp_quay'), 50)
    if i is not None:
        f = n.of(i)
        n.register('lamp_umbrella', sets.lamp_umbrella, 45, ground=False)
        n.one('lamp_umbrella', f, scale=1.)
        n.scene('lamp_umbrella', f)
        n.puddle(f, .75, .45, .8, .5, 3)
        n.puddle(f, -.6, .9, .35, .22, 5)
    else:
        n.miss('lamp_umbrella')
    i = n.thing((150., 352.), ('lamp_old',), 60)
    if i is not None:
        f = n.of(i)
        n.register('hat_bag', sets.hat_bag, 40)
        n.one('hat_bag', f, flags=WHEN, seed=when((18, 4)))
        n.scene('hat_bag', f)
    else:
        n.miss('hat_bag')
    f = n.kerb((98., 412.), (-1.2, -.6, 1.4, .9), look='road', back=.2)
    n.put('leaf_stop', f, sets.leaf_stop, 80, (-1.2, -.6, 1.4, .9))
    # Around the fountains of City Hall Square.
    i = n.thing((hall.x+4, hall.y-14), 'fountain', 40)
    if i is not None:
        g = n.of(i)
        k = n.out.things[i]['scale']/4096.
        a = math.radians(-100)
        f = Frame(g.u+2.19*k*math.cos(a), g.v+2.19*k*math.sin(a), math.degrees(a)+90., g.level+420*k)
        n.put('fountain_milk', f, sets.fountain_milk, 45, reach=1.)
    else:
        n.miss('fountain_milk')
    i = n.thing(n.street('Bankside', .55), 'skip', 90) or n.thing((180., 220.), ('wheelie', 'bags'), 60)
    f = n.field(n.of(i).uv(0, 0), (-.7, -.6, .6, 2.6), n.walk, 14) if i is not None else None
    if n.put('lavatory', f, sets.lavatory, 50, (-.7, -.6, .6, 2.6), 'fixed') and f:
        for j in range(7):                                  # somebody went away barefoot in his shoes
            n.sole(f, .1+(.09 if j % 2 else -.09), .85+.42*j, 4*math.sin(j), j % 2 == 0)
    f = n.field((206., 300.), (-1., -1., 1., 1.4), n.walk, 30, flat=.2)
    if n.put('poster_column', f, sets.poster_column, 160, (-1.1, -1.1, 1.1, 1.5), near=36) and f:
        n.solids(f, [(-.62, -.62, .62, .62, 0, 3.8)])
        n.lamp(f, 0, 1.6, .5, 3.5, (1., .8, .5), .9)
    f = n.field((158., 266.), (-1.6, -1.4, 1.6, 1.4), n.walk, 30, flat=.3)
    n.put('faced_wall', f, faced_wall, 100, (-1.6, -1.4, 1.6, 1.4))
    if f:
        n.solids(f, [(-1.2, -.5, 1.2, 0, 0, 2.3)])
    f = n.field((238., 256.), (-1.7, -1.3, 2.2, 1.9), n.walk, 60, flat=.2)
    if n.put('river_hut', f, sets.river_hut, 180, (-1.7, -1.3, 2.2, 1.9), near=40, reach=3.) and f:
        n.solids(f, [(-1.5, -1., 1.5, 1., 0, 2.4)])
        n.lamp(f, 0, 2., .3, 6., (1., .86, .6), 1.2)
    # The pleasure beach.
    f = n.field((330., 82.), (-2.7, -2.2, 2.7, .9), n.walk, 34, flat=.25)
    if n.put('booth', f, sets.booth, 150, (-2.7, -2.2, 2.7, 1.), near=36, reach=3.) and f:
        n.solids(f, [(-2.4, -2., 2.4, 0, 0, .35), (-2.4, -2., 2.4, -1.85, 0, 2.8)])
    f = n.field((330., 101.), (-1., -.5, 1., .5), n.walk, 34, flat=.2)
    n.put('moon', f, sets.moon, 100, (-1., -.5, 1., 1.), 'fixed')
    if f:
        n.lamp(f, 0, 1.6, .8, 5., (1., .84, .6), .9)
    # Mill Bridge: a line across the pavement.
    s = next((s for s in n.c.streets if s.name == 'Mill Bridge'), None)
    if s:
        m, q = s.line.interpolate(.5, True), s.line.interpolate(.53, True)
        d = np.array([q.x-m.x, q.y-m.y])
        d /= np.linalg.norm(d)
        a = np.array([-d[1], d[0]])
        w = (s.width-s.deck)/2-.35
        f = Frame(*(np.array([m.x, m.y])+a*(s.deck/2+.06+w/2)), math.degrees(math.atan2(a[1], a[0])), float(n.lie(m.x, m.y)))
        n.put('bridge_line', f, sets.bridge_line, 34, (-w/2/K, -.4, w/2/K, .4), reach=1., w=round(w/K, 2))
    # Chairs before the viaduct.
    r = n.c.rail
    tries = []
    for q in np.arange(r.s0+8, r.s1-8, 1.5):
        for o in (13., -13.):
            u, v, _ = r.line.at(q, o)
            u0, v0, _ = r.line.at(q, 0.)
            tries.append((math.dist((u, v), (322., 250.)), float(u), float(v), math.degrees(math.atan2(u-u0, -(v-v0)))))
    f = n.best(tries, (-1.8, -1.2, 2., 1.), n.walk, flat=.25)
    n.put('rail_chairs', f, bits.rail_chairs, 70, (-1.8, -1.2, 2., 1.), near=20)
    f = n.best([(math.dist(q[1:3], (309., 240.)), *q[1:]) for q in tries], (-1.4, -1.3, 1.5, 1.3), n.walk, flat=.2)
    n.put('mint_picnic', f, sets.mint_picnic, 60, (-1.4, -1.3, 1.5, 1.3), near=18)
    f = n.best([(math.dist(q[1:3], (303., 132.)), *q[1:]) for q in tries], (-1., -.5, .6, 1.4), n.walk, flat=.2)
    n.put('wheel_stools', f, bits.wheel_stools, 60, (-1., -.5, .6, 1.4), 'fixed', near=18)
    f = n.best([(math.dist(q[1:3], (332., 414.)), *q[1:]) for q in tries], (-3.6, -.3, 3.9, .3), n.green, flat=.6, apart=12)
    if f:
        n.scene('red_flags', f, (-3.6, -.3, 3.9, .3))
        n.register('flannel', bits.flannel, 90)
        for i in range(3):
            n.one('flannel', f, -3.3+3.2*i, 0, 0, 12*i-10, lie=True)
    else:
        n.miss('red_flags')
    # Tables: three of the cafes' own are taken away for ours.
    for name, build, near in (('cafe_top', bits.cafe_top, (214., 306.)), ('cafe_rolls', bits.cafe_rolls, (262., 318.)), ('cafe_case', bits.cafe_case, (228., 140.))):
        shade = [n.out.things[j]['p'] for j in n.things.get('parasol', ())]
        i = n.thing(near, 'cafe', 130, want=lambda th: all(math.hypot(th['p'][0]-q[0], th['p'][2]-q[2]) > 400 for q in shade))
        if i is None:
            n.miss(name)
            continue
        f = n.of(i)
        n.drop(i)
        n.put(name, f, build, 45, body=('loose', 'wood', 26), reach=1.)
        if name == 'cafe_top':
            n.register('top', bits.top, 14, near=8, ground=False)
            n.one('top', f, .02, .731, .02, flags=WHEN, seed=when())
        if name == 'cafe_case':
            n.lamp(f, 0, 1.1, .3, 1.8, (1., .75, .35), .9)


def loose_cable(k):
    """A thick black cable that came down: from high up a lamp post, round its foot, a hook at the end."""
    from oddments import coil, ink
    m = ink(24, 24, 26)
    p = [(.05, 4.6, .06), (.12, 3.2, .1), (.09, 1.6, .12), (.2, .3, .2), (.45, .02, .35), (.8, .02, .2), (1.1, .02, .5), (1.5, .02, .45)]
    q = np.linspace(0, len(p)-1, 26 if k.fine else 9)
    k.tube(np.stack([np.interp(q, range(len(p)), [v[i] for v in p]) for i in range(3)], 1), .016, m, 6 if k.fine else 4)
    with k.at(.5, 0, .55):
        coil(k, .3, 3, m, .016)
    k.tube([(1.5, .02, .45), (1.62, .02, .43), (1.68, .025, .36), (1.62, .03, .3), (1.55, .03, .31)], .014, 'steel', 6)


def drain(n, near):
    """In the gutter nearest to a point: z towards the road, level with the carriageway."""
    tries = []
    for s in n.c.streets:
        if not s.deck or s.kind in ('bridge', 'dual') or s.line.distance(Point(near)) > 50:
            continue
        for t in np.arange(2, s.line.length-2, .7):
            p, q = s.line.interpolate(t-.3), s.line.interpolate(t+.3)
            d = np.array([q.x-p.x, q.y-p.y])/.6
            for side in (1, -1):
                w = np.array([-d[1], d[0]])*side
                at = np.array([(p.x+q.x)/2, (p.y+q.y)/2])+w*(s.deck/2-.11)
                if not n.walk.contains(Point(at+w*.45)) or n.roads.drive.contains(Point(at+w*.3)):
                    continue                                # no kerb here
                tries.append((math.dist(at, near), *at, math.degrees(math.atan2(-w[0], w[1]))))
    f = n.best(tries, (-.7, -.05, .4, .6), n.drive, apart=8, reach=60)
    if f:
        f.level -= 46.
    return f


# ---------------------------------------------------------------------------------------------------- against walls
def walls(n):
    # A court behind houses that one can walk into.
    f = n.wall((226., 330.), (-2., .06, 5.3, 1.7), 260, BACK, False, street=False)
    if n.put('rear_landing', f, sets.rear_landing, 130, (-2., 0, 5.3, 1.8), near=36, reach=3.) and f:
        n.solids(f, [(-1.9, .02, 1.9, 1.35, 2.9, 2.96), (-1.85, 1.2, -1.75, 1.3, 0, 2.9), (1.75, 1.2, 1.85, 1.3, 0, 2.9)])
        g = n.field(f.uv(1.5, 7.), (-2.3, -.7, 2.3, 1.), n.yard, 14, f.deg, apart=0)
        if g:
            n.register('dug_bed', sets.dug_bed, 70, near=20)
            n.one('dug_bed', g)
            n.mine.append(g.shape(-2.3, -.7, 2.3, 1.))
    f = n.wall((150., 300.), (-1.1, .02, 1.6, .64), 90, BARE, True)
    n.put('low_window', f, sets.low_window, 60, (-1.1, 0, 1.6, .7), near=20)
    f = n.wall((262., 214.), (-.65, .06, .85, .62), 150, ('service',), False, off=.27, street=False, door=False)
    n.put('hatch_door', f, sets.hatch_door, 60, (-.7, 0, .9, .7), near=18)
    f = n.wall((196., 436.), (-.7, .02, .7, .25), 90, BARE, True)
    if n.put('photo_case', f, sets.photo_case, 50, (-.7, 0, .7, .3), y=base(n, f)) and f:
        i = n.out.number.get('moped')
        g = n.kerb((f.u, f.v), (-.4, -.9, .4, .9), 10, apart=0) if i is not None else None
        if g:
            n.one('moped', g, turn=90, tint=rgb(170, 24, 22) | 255 << 24)
            n.mine.append(g.shape(-.4, -.9, .4, .9))
    f = n.wall((96., 268.), (-.9, .02, .9, .55), 90, ('timber_ground',)+BARE, True)
    n.put('cat_shoes', f, sets.cat_shoes, 45, (-.9, 0, .9, .6), near=18, scale=.92)
    if f:
        n.lamp(f, .2, 2.9, 1.6, 4., (1., .9, .7), .8)
    f = n.wall((150., 150.), (-.4, .02, .4, .25), 90, BARE, True, BRICK)
    n.put('chalk_door', f, bits.chalk_door, 50, (-.4, 0, .4, .3))
    f = n.wall((62., 178.), (-1.2, .02, 1.35, .9), 110, BARE, True)
    n.put('bill_ladder', f, bits.bill_ladder, 70, (-1.2, 0, 1.35, .95))
    f = n.wall((240., 392.), (-.65, .02, .65, .25), 110, BARE, True)
    n.put('clock_radio', f, bits.clock_radio, 45, (-.65, 0, .65, .3), y=1.05)
    if f:
        n.lamp(f, .1, 1.5, .5, 2.4, (1., .85, .6), .6)
        n.puddle(f, .5, 1.5, .55, .35, 9)

    f = n.wall((300., 140.), (-.6, .02, 1.6, .6), 90, BARE+BACK, True)
    n.put('tubes', f, bits.tubes, 60, (-.6, 0, 1.6, .6))
    if f:
        n.lamp(f, 0, .8, .8, 3., (.8, .4, .9), .7)
    f = n.wall((292., 428.), (-.5, .02, .9, .85), 110, BARE+('lobby',), True)
    n.put('bass_case', f, bits.bass_case, 60, (-.5, 0, .9, .9), 'fixed')
    f = n.wall((268., 304.), (-.65, .02, .9, .3), 60, ('shop_wood', 'shop_awning'), False)
    if f:
        n.register('sill_breakfast', bits.sill_breakfast, 34, reach=.6, ground=False)
        n.one('sill_breakfast', f, 0, base(n, f)+.46, .05, flags=WHEN, seed=when((5, 8)))
        n.scene('sill_breakfast', f)
    else:
        n.miss('sill_breakfast')
    f = n.wall((120., 330.), (-.4, .02, .4, .5), 90, BARE, True)
    n.put('black_sand', f, bits.black_sand, 26, (-.4, 0, .5, .5), reach=.6)
    f = n.wall((276., 130.), (-.4, .02, .8, .4), 90, BARE, True, BRICK)
    if f:
        n.register('soap', bits.soap, 34, reach=.6)
        n.one('soap', f, 0, 0, .25)
        n.scene('soap', f, (-.4, 0, .8, .5))
    else:
        n.miss('soap')
    f = n.wall((188., 162.), (-.6, .02, .7, .5), 90, BARE, True)
    if f:
        n.register('tins', bits.tins, 40, near=14, reach=.6)
        n.one('tins', f, 0, 0, .08)
        n.scene('tins', f, (-.6, 0, .7, .5))
    else:
        n.miss('tins')
    f = n.wall((168., 180.), (-1., .02, 1., 1.6), 90, BARE, True, BRICK)
    if f:
        n.register('bag', bits.bag, 50, reach=1., ground=False)
        n.one('bag', f, 0, .35, .8, flags=WHEN, seed=when())
        n.scene('bag', f, (-1., 0, 1., 1.6))
    else:
        n.miss('bag')
    # High over a shop: the clock.
    f = n.wall(n.street('Kingsway', .62), (-.2, .02, .2, .3), 60, ('shop_wood', 'shop_door', 'shop_awning', 'shop_plate', 'shop_plate_door'), True, door=False)
    n.put('bent_clock', f, bits.bent_clock, 140, near=30, y=base(n, f)+5.4, reach=2., ground=False)
    if f:
        n.lamp(f, 0, base(n, f)+5.6, 1.6, 5., (1., .9, .7), .7)
    # The porch of a terraced house.
    f = n.wall((206., 78.), (-.8, .02, .8, .8), 120, ('house_door',), False, door=False)
    n.put('paint_tins', f, bits.paint_tins, 60, (-.8, 0, .8, .85), near=18)
    # The theatre's side: a plain door under a lamp.
    t = n.c.spots['theatre']
    for x, a in ((13.52, 90), (-13.52, -90)):
        g = [Frame(*t.uv(x, z), t.deg+a, t.level) for z in (-9., -6., -12., -3., 0., 3., 6., 9., 12.)]
        g = [q for q in g if n.outside.contains(Point(q.uv(0, 1.2))) and n.clear(q.shape(-.7, .9, .7, 2.6))]
        if g:
            drop = max(0., (t.level-min(float(n.lie(*g[0].uv(0, z))) for z in (.6, 1.6)))/M)
            n.put('stage_door', g[0], bits.stage_door, 90, (-.7, 0, .7, .7), drop=round(drop, 2))
            n.lamp(g[0], 0, 2.4, .5, 5., (1., .8, .5), 1.)
            break
    else:
        n.miss('stage_door')
    # A tower of glass, one pane short.
    h = next((h for h in n.t.b.houses if getattr(h, 'name', '') == 'Tern Tower'), None)
    if h:
        ring = [np.array(q) for q in h.ring]
        best = None
        for a, b in zip(ring, ring[1:]+ring[:1]):
            m, d = (a+b)/2, (b-a)/max(np.linalg.norm(b-a), 1e-9)
            o = np.array([d[1], -d[0]])
            if n.outside.contains(Point(m+o*.6)) and (best is None or np.linalg.norm(b-a) > best[0]):
                best = np.linalg.norm(b-a), m+o*.09, math.degrees(math.atan2(d[1], d[0]))
        if best:
            f = Frame(*best[1], best[2], h.base)
            n.put('tower_hose', f, bits.tower_hose, 420, near=60, y=46., ground=False, reach=1.)


def base(n, f):
    """How far a house's floor lies over the pavement at a frame on its wall, metres."""
    if f is None:
        return 0.
    c = min(n.cells, key=lambda c: math.dist(c[1], (f.u, f.v)))
    return (c[4]-f.level)/M


# ---------------------------------------------------------------------------------------------------- things on pavements
def small(n):
    f = n.field((232., 218.), (-.8, -.6, .8, .6), n.walk, 60, flat=.05)
    if f:
        n.register('pavement_grid', bits.pavement_grid, 45)
        n.one('pavement_grid', f, 0, .004)
        n.register('scarf', bits.scarf, 70, reach=1., ground=False)
        n.one('scarf', f, 0, 1.25, 0, 20, flags=WHEN, seed=when())
        n.scene('scarf', f, (-.8, -.6, .8, .6))
    else:
        n.miss('scarf')
    fish = Frame(*landmarks.FISH)
    f = n.field(fish.uv(-12, 12.5), (-.6, -.7, .6, .6), n.walk, 24)
    n.put('slate', f, bits.slate, 60, (-.6, -.7, .6, .6), ('loose', 'wood', 9))
    i = n.thing((198., 296.), 'stall', 40, apart=8)
    f = n.field(n.of(i).uv(0, 3.), (-.9, -.4, .9, 1.7), n.walk, 14, apart=8) if i is not None else None
    n.put('oranges', f, bits.oranges, 40, (-.9, -.4, .9, 1.7), reach=.6)
    # Gloves over the railing at the top of some long steps, a coat over another.
    for name, near, y, z in (('gloves', (284., 232.), .96, .06), ('chalk_coat', (176., 256.), .98, .1)):
        i = n.thing(near, 'railing', 90)
        if i is None:
            n.miss(name)
            continue
        f = n.of(i)
        land = Frame(f.u, f.v, f.deg, f.level)
        if n.roads.wet.contains(Point(land.uv(0, 1.2))):     # its front to the land
            land = Frame(f.u, f.v, f.deg+180, f.level)
        n.put(name, land, getattr(bits, name), 50, y=y, reach=1., ground=False) if name != 'gloves' else n.register('gloves', bits.gloves, 50, reach=1., ground=False)
        if name == 'gloves':
            n.one('gloves', land, .3, y, z)
            n.scene('gloves', land)
            n.register('egg_glass', bits.egg_glass, 24, reach=.6)
            n.one('egg_glass', land, .9, 0, .16)
    hall = next(g for g, what, _ in n.c.sites if what == 'cityhall').centroid
    f = n.field((hall.x+4, hall.y+14), (-1.8, -2.2, 1.8, 1.8), n.walk, 60, flat=.3)
    n.put('twelve_chairs', f, bits.twelve_chairs, 60, (-1.8, -2.2, 1.8, 1.8), near=18)
    station = next(g for g, what, _ in n.c.sites if what == 'station').centroid
    f = n.field((station.x-8, station.y-24), (-.6, -1., .6, 1.1), n.walk, 60)
    n.put('letter_table', f, bits.letter_table, 60, (-.6, -1., .6, 1.1), 'fixed')
    f = n.field((station.x+12, station.y-22), (-.4, -.3, .5, .3), n.walk, 60)
    n.put('case_jar', f, bits.case_jar, 34, (-.4, -.3, .5, .3), ('loose', 'wood', 5), reach=.8)
    ferry = Frame(*landmarks.FERRY)
    f = n.field(ferry.uv(-6, 10.5), (-.35, -.3, .35, .3), n.walk, 50) or n.field(ferry.uv(-6, 10.5), (-.35, -.3, .35, .3), n.yard, 50)
    n.put('gnome', f, bits.gnome, 40, (-.35, -.3, .35, .3), ('loose', 'stone', 14), reach=.8)
    f = n.kerb((246., 190.), (-.4, -.4, .4, .5), look='wall')
    n.put('toy_sheet', f, bits.toy_sheet, 24, (-.4, -.4, .4, .5), reach=.6)
    f = n.kerb((292., 112.), (-.6, -.4, .4, .5), look='wall')
    n.put('drum', f, bits.drum, 34, (-.6, -.4, .4, .5), ('loose', 'steel', 1.), reach=.6)
    f = n.kerb((134., 40.), (-.4, -.9, .6, .8), look='road', reach=70)
    n.put('soldiers', f, bits.soldiers, 18, (-.4, -.9, .6, .8), reach=.3)
    f = n.kerb((176., 92.), (-1., -.4, 1., .7), look='road', reach=70)
    n.put('rug_ball', f, bits.rug_ball, 50, (-1., -.4, 1., .7), ('loose', 'cloth', 14), reach=1.)
    f = n.kerb((330., 122.), (-.5, -1.2, .5, .9), look='road', reach=60)
    n.put('scooter', f, bits.scooter, 80, (-.5, -1.2, .5, .9), ('loose', 'steel', 105), near=22)
    f = n.kerb((306., 156.), (-1.1, -.5, 1.1, .7), look='wall', reach=70)
    n.put('umbrella_stand', f, bits.umbrella_stand, 70, (-1.1, -.5, 1.1, .7), 'fixed', near=22)
    f = n.kerb((186., 372.), (-.8, -.8, .8, .8), look='wall', reach=80)
    n.put('bottle_bank', f, bits.bottle_bank, 70, (-.8, -.8, .8, .8), 'fixed')
    f = n.field((226., 352.), (-1., -.5, 1.6, .8), n.walk, 60)
    n.put('board_mop', f, bits.board_mop, 60, (-1., -.5, 1.6, .8), ('loose', 'wood', 24), near=18)
    f = n.wall((130., 372.), (-.3, .1, .3, .5), 90, BARE, True)
    if f:
        n.register('kettle', bits.kettle, 34, ('loose', 'steel', 1.4), reach=.6)
        n.one('kettle', f, 0, 0, .24, 30)
        n.scene('kettle', f, (-.3, 0, .3, .5))
    else:
        n.miss('kettle')
    # The same cat twice, twenty steps apart, in the same street, at the same business.
    f = n.kerb((250., 156.), (-.3, -.3, .3, .3), look='wall', reach=80)
    if n.put('black_cat', f, bits.black_cat, 45, (-.3, -.3, .3, .3), reach=.8) and f:
        g = n.kerb(f.uv(17., 0), (-.3, -.3, .3, .3), look='wall', reach=8, apart=5)
        if g:
            n.one('black_cat', Frame(g.u, g.v, f.deg, g.level))
            n.mine.append(g.shape(-.3, -.3, .3, .3))
            n.register('bent_spoon', bits.bent_spoon, 14, reach=.3)
            n.one('bent_spoon', g, .5, 0, .1, 40, lie=True)
    # Frogs, where it has just rained hard.
    n.register('frogs', bits.frogs, 34, reach=.4)
    for near in ((214., 118.), (196., 130.), (246., 172.), (152., 186.)):
        f = n.kerb(near, (-1., -.9, .9, .7), look='road', reach=30, apart=6)
        if f:
            n.one('frogs', f, turn=40, flags=WHEN, seed=when(wet=True))
            n.scene('frogs', f, (-1., -.9, .9, .7))
    # Over the way into the village.
    s = min((s for s in n.c.streets if s.deck and s.kind in ('estate', 'road', 'old') and s.line.length > 14 and s.width < 9), key=lambda s: s.line.distance(Point(92, 160)))
    p, q = s.line.interpolate(.5, True), s.line.interpolate(.52, True)
    d = np.array([q.x-p.x, q.y-p.y])/math.dist((p.x, p.y), (q.x, q.y))
    f = Frame(p.x, p.y, math.degrees(math.atan2(d[0], -d[1])), float(n.lie(p.x, p.y)))
    w = round((s.deck+.7)/K, 1)
    n.put('shoe_wire', f, bits.shoe_wire, 100, reach=1., long=w, high=5.9)
    for s in (-1, 1):
        n.mine.append(f.shape(s*w/2-.2, -.2, s*w/2+.2, .2))
        u, v = f.uv(s*w/2, 0)
        n.out.walls += bodies.along([(u-.03, v), (u+.03, v)], 0, .03, f.level-200, f.level+5*M, 'wood')
    # A red balloon at a lamp in the old lanes: it may come along (city_nods.cpp).
    i = n.thing((176., 300.), ('lamp_old',), 60, apart=10)
    if i is not None:
        f = n.of(i)
        n.register('red_balloon', bits.red_balloon, 100, reach=1., ground=False)
        n.one('red_balloon', f, .12, 2.3, .12, flags=WHEN, seed=when())
        n.scene('red_balloon', f)
    else:
        n.miss('red_balloon')


    # The works and the port.
    f = n.field((352., 476.), (-2.4, -.9, 2.5, .9), n.yard, 90, flat=.3)
    if n.put('cogs', f, sets.cogs, 100, (-2.4, -1., 2.5, 1.)) and f:
        n.solids(f, [(-2.2, -.5, 2.2, .5, 0, 3.)])
    f = n.field((414., 462.), (-1.2, -.9, 1.2, .9), n.yard, 90, flat=.2)
    n.put('burnt_plates', f, bits.burnt_plates, 60, (-1.2, -.9, 1.2, 1.4), 'fixed')
    f = n.field((452., 420.), (-.8, -.5, .8, .6), n.yard, 90, flat=.2)
    n.put('hook_glove', f, bits.hook_glove, 45, (-.8, -.5, .8, .9), 'fixed')
    f = n.field((346., 436.), (-.4, -.4, .4, .4), n.yard, 90, flat=.2)
    n.put('plain_box', f, bits.plain_box, 50, (-1.5, -1.5, 1.5, 1.5), ('loose', 'paper', 3))


# ---------------------------------------------------------------------------------------------------- in and under water, on roofs
def waters(n):
    river = n.c.wet['river']

    def afloat(near, off, reach=40):
        """Off a bank, metres: z away from it."""
        q = river.boundary.interpolate(river.boundary.project(Point(near)))
        a, b = (river.boundary.interpolate(river.boundary.project(q)+t) for t in (-.6, .6))
        d = np.array([b.x-a.x, b.y-a.y])/max(math.dist((a.x, a.y), (b.x, b.y)), 1e-6)
        e = np.array([-d[1], d[0]])
        if not river.contains(Point(q.x+e[0], q.y+e[1])):
            e = -e
        return Frame(q.x+e[0]*off*K, q.y+e[1]*off*K, math.degrees(math.atan2(e[0], -e[1])), SEA)
    f = afloat((172., 233.), 3.6)
    n.register('car_roof', big.car_roof, 160, near=36, reach=2.)
    n.one('car_roof', f, 0, -.12, 0, 74)
    n.scene('car_roof', f)
    f = afloat((222., 258.), .9)
    n.register('daisies', bits.daisies, 26, ground=False, reach=.4)
    n.one('daisies', f, 0, .02, 0, -60)
    n.scene('daisies', f)
    f = afloat((146., 230.), 1.6)
    n.register('doll', bits.doll, 26, reach=.6, ground=False)
    n.one('boat_row', f, 0, 0, 0, 100, tint=rgb(120, 110, 92))
    n.one('doll', f, .06, .36, .35, 180)
    n.scene('doll', f)
    f = afloat((86., 224.), 5.4)
    n.register('wedding_dress', bits.wedding_dress, 40, reach=1., ground=False)
    n.one('wedding_dress', f, 0, -1.6, 0, 60, flags=WHEN, seed=when())
    n.scene('wedding_dress', f)
    f = Frame(338.6, 253.2, 12., BED)
    n.register('dock_organ', bits.dock_organ, 40, 'fixed')
    n.one('dock_organ', f, 9., 0, 8., 160)
    n.scene('dock_organ', Frame(*f.uv(9, 8), 12., BED))



def roofs(n):
    """Something for whoever climbs."""
    best = None
    for h in n.t.b.houses:
        if getattr(h, 'style', '') in ('mill', 'ribbon', 'office') and 9000 > h.stand-h.base > 4200 and getattr(h, 'ground', False):
            c = np.mean(h.ring, 0)
            d = math.dist(c, (286., 326.))
            if best is None or d < best[0]:
                best = d, h, c
    if best is None:
        return n.miss('foil_horse')
    _, h, c = best
    a, b = np.array(h.ring[0]), np.array(h.ring[1])
    d = (b-a)/np.linalg.norm(b-a)
    m = (a+b)/2+np.array([-d[1], d[0]])*.45
    f = Frame(*m, math.degrees(math.atan2(d[1], d[0])), h.stand)
    n.put('foil_horse', f, bits.foil_horse, 30, reach=.4)
