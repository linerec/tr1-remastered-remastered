"""The small park hall, the open summit pavilion and the cadets' trestles.
Local metres. The same edges define the ironwork and contacts."""
import math
import numpy as np

import cable_halls as hall
from cable_halls import at, unit, circle, DEG, PI, X, Y, Z, IVORY, GOLD, RED, IRON, GREEN, GLASS, SHADE, BULB
import hill_line as line
from kit import Kit


def fan(k, land, o, centre, span):
    # Each cheek starts on the local lawn. The top riser meets the deck.
    u, v = (centre-span)*DEG, (centre+span)*DEG
    n = 8 if k.floor>200 else 6
    radii = k.radius+np.arange(n, -1, -1)*.32
    for a in np.arange(centre-span, centre+span, 3):
        p, q = unit(a*DEG), unit((a+3)*DEG)
        low = float(land.ground(o+radii[0]*(p+q)*.5))-k.floor
        levels = np.arange(n, 0, -1)*low/(n+1)
        k.steps([(p*r, q*r) for r in radii], levels, -2.)
    for p in (unit(u), unit(v)):
        k.fence([at(p*radii[0], float(land.ground(o+radii[0]*p))-k.floor), at(p*k.radius)], mat=k.trim)


def dome(k):
    """Cast spandrels, curved glass roof, a ventilating lantern with a weathercock."""
    h, r = k.eave, k.radius
    for i in range(20):
        a, b = (i+.5)*PI/10, (i+1.5)*PI/10
        p, q = r*unit(a), r*unit(b)
        if not hall.free(k, p, .28):
            continue
        k.post(p, 0, h, .105, IVORY)
        k.lathe([(.235, 0), (.235, .14), (.175, .21), (.158, .82), (.195, .86),
                 (.124, .96), (.104, 1.18)], 16, SHADE, at(p))
        k.lathe([(.114, h-1.1), (.177, h-1.), (.14, h-.84), (.204, h-.56),
                 (.274, h-.49), (.27, h-.27)], 12, IVORY, at(p))
        if k.fine:
            for y in (.16, .88, h-1, h-.52):
                k.lathe([(.191, y), (.202, y+.027), (.188, y+.054)], 16, 'gilt', at(p))
            for t in np.arange(8)*PI/4:
                k.bars(at(p+.104*unit(t), 1), at(p+.104*unit(t), h-1.03), .021, IVORY)
        if hall.free(k, q, .28):
            theta = np.linspace(0, PI, 24 if k.fine else 12)
            arch = [at((p+q)*.5+(p-q)*math.cos(t)*.5, h-1.11+.97*math.sin(t)) for t in theta]
            k.tube(arch, .071, IVORY, 8)
            if k.fine:
                for side in (p, q):
                    d = (p+q)*.5-side
                    centre = at(side+.34*d, h-.387)
                    k.tube([centre+.195*(math.cos(t)*at(d)+math.sin(t)*Y) for t in np.linspace(0, 2*PI, 17)],
                           .034, IVORY, 6, closed=True)
    hall.ring(k, r+.28, h-.16, .51, .43, IVORY)
    hall.ring(k, r+.32, h-.18, .16, .08, GREEN)
    hall.ring(k, r+.36, h+.24, .17, .09, GOLD)
    # The curved profile is also the roof the player can stand on.
    t = np.linspace(0, 1, (11, 7, 5)[k.level])
    profile = list(zip((r+.28)*(1-t)+1.12*t, h+.32+2.58*(1-(1-t)**2)))
    k.lathe(profile, (120, 80, 40)[k.level], GLASS, cap=False)
    k.lathe(profile[::-1], (120, 80, 40)[k.level], GLASS, cap=False)
    for i in range(40):
        p = unit((i+.5)*PI/20)
        k.line([at(p*x, y) for x, y in profile], .085, IVORY, .12)
        if i%2==0:
            k.bars(at(p*.34, h+.05), at(p*r, h+.05), .119, IVORY, .16)
    if k.fine:
        for i in range(120):
            p = unit((i+.5)*PI/60)
            for (a, y), (b, z) in zip(profile, profile[1:]):
                k.plat(at(p*a, y), at(p*b, z), PI*a/120+.004, .105)
            a, b = [unit(t*PI/60)*(r+.28) for t in (i, i+1)]
            k.hold(at(b, h+.32), at(a, h+.32), 0, p)
            k.wall(a, b, .06, h-.16, h+.32)
        for a, b in zip(circle(1.12, 32), circle(1.12, 32)[1:]):
            k.wall(a, b, .05, h+2.8, h+4., 13)
        k.plat(at((-1, 0), h+4.25), at((1, 0), h+4.25), 1., .25)
    y = h+2.9
    for level in (y-.1, y+.94):
        hall.ring(k, 1.26, level, .24, .19, IVORY)
    k.lathe([(1.12, y), (1.12, y+1.)], 40, GLASS, cap=False)
    for i in range(16):
        p = unit(i*PI/8)
        k.bars(at(p*1.13, y), at(p*1.13, y+1.), .078, IVORY)
    k.lathe([(1.33, y+1.07), (.93, y+1.24), (.31, y+1.45), (.12, y+1.64)], 48, GREEN)
    k.lathe([(.13, y+1.5), (.097, y+2), (.176, y+2.1), (.04, y+2.3)], 12, 'gilt')
    for a in (15, 78, 144, 198, 326):
        v = at(unit(a*DEG)*(r-1.), h-.65)
        k.tube([v, v+.74*Y], .024, IRON)
        k.lathe([(.27, -.06), (.19, .12), (.08, .2)], 16, GREEN, v)
        k.lathe([(.07, -.22), (.145, -.16), (.15, -.058)], 12, BULB, v)
        k.lights.append(v-.14*Y)


def station(land, upper, level):
    k = hall.Hall('park', level)
    k.floor = line.hill.CABLE_DECK if upper else line.DECK
    k.radius = 7.8 if upper else 5.74
    k.title = 'BEACON HILL'
    way = -line.D if upper else line.D
    o = line.O+(line.D*line.LENGTH if upper else 0)
    a = hall.angle(-line.line.right(way))
    arc = circle(line.G, 64, a, a+PI)
    k.tracks = [np.vstack([arc[0]+14*way, arc, arc[-1]+14*way])]
    k.path = circle(k.radius)[:-1]
    stairs = [(180, 18), (90, 12), (0, 12)] if upper else [(324, 12), (270, 12)]
    k.outline = []
    for i, (p, q) in enumerate(zip(k.path, np.roll(k.path, -1, 0))):
        door = any(abs((i*3+1.5-c+180)%360-180)<w for c, w in stairs)
        lane = not all(hall.free(k, v, .28) for v in (p, q))
        k.outline.append((i, p, q, 'lane' if lane else 'door' if door else 'pane'))
    k.deck(2., 'paving')
    for c, w in stairs:
        fan(k, land, o, c, w)
    hall.drive(k)
    if upper:
        dome(k)
        rail = []
        for i, p, q, kind in k.outline:
            if kind=='pane':
                if not rail:
                    rail.append(at(p))
                rail.append(at(q))
            elif rail:
                k.fence(rail, mat=IVORY)
                rail = []
    else:
        hall.pavilion(k)
    hall.machine(k)
    return k


def trestle(land, head, level):
    """Local +z downhill. Back stair at the launch, ladder down to the lawn."""
    k = hall.Hall('park', level)
    k.floor = float(line.WIRE[5 if head else 6])-2.60
    o = line.A if head else line.A+line.F*line.RUN
    right = line.line.right(line.F)

    def low(x, z):
        return float(land.ground(o+right*x+line.F*z))-k.floor

    lo, hi = (-3.3, 0.) if head else (-1., 1.45)
    w = 1.47 if head else 1.13
    k.box(-w, -.19, lo, w, -.025, hi, IRON)
    k.plat(at((-w, (lo+hi)*.5)), at((w, (lo+hi)*.5)), (hi-lo)*.5, .2)
    for a, b in zip(np.linspace(lo, hi, 18), np.linspace(lo, hi, 18)[1:]):
        k.box(-w, -.04, a, w, 0, b-.005, 'boards', bevel=.004)
        if k.fine:
            for x in (-w+.15, w-.15):
                k.lathe([(.019, 0), (.019, .012)], 6, 'steel', (x, 0, (a+b)*.5))
    for sign in (-1, 1):
        x = sign*(w-.14)
        for z in (lo+.16, hi-.16):
            foot = low(x, z)
            k.box(x-.23, foot-.35, z-.23, x+.23, foot+.23, z+.23, 'granite')
            k.wall((x-.23, z), (x+.23, z), .23, foot-.35, foot+.23, 8)
            k.box(x-.095, foot+.2, z-.095, x+.095, -.09, z+.095, SHADE)
            k.wall((x-.095, z), (x+.095, z), .095, foot+.2, -.09)
            for y in (foot+.26, -.24):
                k.box(x-.15, y-.028, z-.15, x+.15, y+.028, z+.15, IRON)
                if k.fine:
                    for i in (-.11, .11):
                        for j in (-.11, .11):
                            k.lathe([(.026, 0), (.026, .053)], 6, 'steel', (x+i, y, z+j))
        for a, b in [(lo+.16, hi-.16), (hi-.16, lo+.16)]:
            m = (x+sign*(.039 if a<b else -.039))
            p = np.linspace((m, low(x, a)+.35, a), (m, -.32, b), 20)
            k.bars(p[0], p[-1], .083, SHADE)
            for u, v in zip(p, p[1:]):
                k.wall(u[::2], v[::2], .044, u[1]-.035, v[1]+.035, 267)
        k.fence([(sign*w, 0, lo), (sign*w, 0, hi)], mat=SHADE)
        z = -.16 if head else 1.22
        k.post(np.array([x, z]), 0, 2.89, .083, IRON)
        k.bars((x, 1.04, z+(-1.3 if head else -1.6)), (x, 2.75, z), .092, SHADE)
        for y in (.13, 1.1, 2.63):
            k.lathe([(.105, y), (.105, y+.094)], 12, RED, (x, 0, z))
    z = -.16 if head else 1.22
    k.box(-w, 2.76, z-.109, w, 2.89, z+.109, SHADE)
    k.box(-.085, 2.56, z-.09, .085, 2.79, z+.09, IRON)
    k.plat(at((-w, z), 2.89), at((w, z), 2.89), .11, .13)
    k.hold(at((-w, z), 2.89), at((w, z), 2.89), width=.22)
    # Small return pulley. Its light counter-rope runs alongside the wire.
    k.tube([(.685, 2.87, z), (.795, 2.87, z)], .115, 'gilt', 16)
    if head:
        for side in (-1, 1):
            k.fence([(side*.64, 0, 0), (side*w, 0, 0)], mat=RED)
            k.fence([(side*.85, 0, lo), (side*w, 0, lo)], mat=SHADE)
        # A sprung gate folded back along the rail.
        for y in (.19, .56, 1.04):
            k.bars((-.64, y, 0), (-.71, y, -1.19), .049, RED)
        k.bars((-.71, .12, -1.19), (-.71, 1.09, -1.19), .057, RED)
        k.wall((-.64, 0), (-.71, -1.19), .034, 0, 1.1, 267)
        n = 24
        end = lo-n*.30
        bottom = low(0, end)
        levels = np.arange(n, 0, -1)*bottom/(n+1)
        k.steps(np.array([((-.85, z), (.85, z)) for z in np.linspace(end, lo, n+1)]), levels)
        for x in (-.85, .85):
            k.fence([(x, bottom, end), (x, 0, lo)], mat=SHADE)
            k.bars((x, bottom-.09, end), (x, -.17, lo), .109, IRON, .18)
        k.box(.79, .55, -.095, 1.265, 1., -.062, IVORY)
        if k.fine:
            with k.at(1.026, .59, -.1, turn=180):
                k.letters('1994', 0, .04, 0, .144, RED, wide=.392, deep=.012)
    else:
        for x in (-1, 1):
            k.fence([(x*.45, 0, hi), (x*w, 0, hi)], mat=GREEN)
        # Ladder on the outside, with hand extensions through the rail gap.
        foot = low(0, hi+.23)
        for x in (-.339, .339):
            k.post(np.array([x, hi+.08]), foot, .98, .031, IRON)
        for y in np.linspace(foot, 0, math.ceil(-foot/.28)+1)[1:]:
            k.tube([(-.34, y, hi+.08), (.34, y, hi+.08)], .019, 'steel', 8)
        k.wall((-.34, hi+.08), (.34, hi+.08), .022, foot, 0, 267)
        k.hold(at((0, hi+.104), foot), at((0, hi+.104)), 2, (0, 1), 0.)
        k.tube([(0, 2.60, 0), (0, 2.60, 1.24)], .008, 'steel')
        for j in range(6):
            z = .25+j*.155
            with k.at(0, 2.6, z, tilt=90):
                k.lathe([(.13, -.058), (.21, -.065), (.265, -.043), (.271, .046),
                         (.21, .071), (.13, .063), (.13, -.058)], 24, 'rubber', cap=False)
                if k.fine:
                    for y in (-.03, .002, .035):
                        k.lathe([(.275, y), (.275, y+.009)], 24, IRON, cap=False)
    return k


def trolley(level):
    k = Kit(level==0)
    for z in (-.109, .109):
        k.tube([(-.032, .072, z), (.032, .072, z)], .064, IRON, 20)
        k.tube([(-.081, .072, z), (.081, .072, z)], .023, 'gilt', 10)
    for x in (-.055, .055):
        k.box(x-.01, -.103, -.17, x+.01, .115, .17, RED, bevel=.009)
        k.bars((x, -.08, 0), (x*4.1, -.64, 0), .031, 'steel')
    k.tube([(-.38, -.64, 0), (.38, -.64, 0)], .017, 'steel', 12)
    for sign in (-1, 1):
        k.tube([(sign*.146, -.64, 0), (sign*.37, -.64, 0)], .022, 'rubber', 12)
        if k.fine:
            for x in np.arange(.152, .37, .016):
                k.tube([(sign*x, -.64, 0), (sign*(x+.006), -.64, 0)], .0235, IRON, 10)
    return k
