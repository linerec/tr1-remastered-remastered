"""run.py fit_j_mend2 OLD NEW. Follow the six walks on the merged town."""
import sys
import math
import numpy as np

import bodies
import holds
from fit_j_eye_climber import fixed, locate
from fit_j_mend import Fit, Y, place
from toykit import Toys, M, rgb

cream = ('gloss', rgb(234, 229, 206))
red = ('gloss', rgb(169, 51, 32))
green = ('gloss', rgb(43, 96, 71))


def corner(k, fit):
    # The two white rails meet above a five metre drop. Turn along either
    # one on foot or jump from the rail. Keep the beach side closed below.
    walls = np.frombuffer(k.sec[b'WALL'], bodies.WALL)
    corner = np.array([342.307, 98.108])*1024
    rails = []
    for a, b, half, low, high, mat in walls:
        if abs(high/M-1.06) > .02 or abs(half/M-.05) > .012:
            continue
        if np.linalg.norm(a-corner) < 3:
            rails.append((a, b, high))
        elif np.linalg.norm(b-corner) < 3:
            rails.append((b, a, high))
    assert len(rails) == 2
    a, _, height = rails[0]
    top = np.array([a[0], height, a[1]])
    with fixed(k, 'sea_turn_post', top) as m:
        m.lathe([(.066, -1.), (.066, -.09), (.09, -.08), (.09, -.02),
                 (.071, 0), (.071, .07), (.095, .08), (.095, .11)], 12, cream)
        m.lathe([(.072, .016), (.072, .06)], 12, red)
        m.lathe([(.06, .105), (.113, .15), (.135, .22), (.113, .29),
                 (.06, .338), (0, .35)], 16, cream)
    for _, b, h in rails:
        end = np.array([b[0], h, b[1]])
        fit.grip(top, end, holds.BEAM, holds.TOP | holds.SOUND, width=.1*M)


def vaults(k):
    # A removable water board barrier on trestles beside the drain.
    def on_ground(u, v):
        p = place(u, v, 0.)
        p[1] = k.ground(*p[::2])
        return p

    def wall(p, a, b, half, lo, hi, mat):
        k.collision.append((p[::2]+np.array(a)*M, p[::2]+np.array(b)*M,
                            half*M, p[1]+lo*M, p[1]+hi*M, mat))

    p = on_ground(51.23, 233.52)
    with fixed(k, 'water_board', p) as m:
        for x in (-.72, .67):
            for sign in (-1, 1):
                m.bars((x, -.045, sign*.29), (x, .89, sign*.035), .072, 'boards', .09, caps=True)
                m.box(x-.048, -.03, sign*.274-.056, x+.048, .067, sign*.274+.056, 'rubber')
            m.box(x-.05, .19, -.22, x+.05, .255, .22, 'wood')
            m.box(x-.063, .785, -.115, x+.063, .875, .115, 'steel')
            wall(p, (x, -.285), (x, .285), .047, -.05, .8, 10)
        m.box(-1.06, .65, -.055, 1.06, .909, .055, cream)
        for j in range(-2, 3):
            x = j*.425
            m.box(x-.105, .649, -.058, x+.105, .91, .058, red)
        for x in (-.72, .67):
            for z in (-.06, .06):
                m.box(x-.015, .75, z-.006, x+.015, .78, z+.006, 'steel')
        wall(p, (-1.06, 0), (1.06, 0), .058, .649, .91, 10)
    print('trestle', p/[1024, M, 1024])

    # The park keeper has one last roll of turf left in the barrow.
    p = on_ground(297.78, 398.30)
    with fixed(k, 'turf_barrow', p) as m:
        with m.at(0, .194, -.61, roll=90):
            m.lathe([(.152, -.068), (.212, -.04), (.212, .04), (.152, .068)], 16, 'rubber')
            m.lathe([(.128, -.076), (.128, .076)], 16, red)
            m.lathe([(.036, -.15), (.036, .15)], 10, 'steel')
        wall(p, (0, -.82), (0, -.43), .075, -.05, .4, 11)
        for sign in (-1, 1):
            x = sign*.269
            m.bars((sign*.115, .195, -.61), (x, .73, 1.04), .048, green, caps=True)
            m.bars((x, .73, 1.04), (x, .78, 1.21), .056, 'rubber', caps=True)
            m.tube([(x, .45, .14), (x, -.05, .24), (x, -.05, .43), (x, .57, .51)], .026, 'steel')
            wall(p, (x, .15), (x, .49), .031, -.05, .52, 11)
            wall(p, (x, .46), (x, 1.21), .029, .52, .78, 11)
            m.bars((sign*.294, .54, -.04), (sign*.393, .8, -.04), .029, green, 1.04, up=(0, 0, 1), caps=True)
        # Flare the pan under the rolled lip. Darken the lower folds.
        def ring(w, y, a, b):
            return [(w, y, a), (-w, y, a), (-w, y, b), (w, y, b)]
        base = ring(.276, .39, -.37, .36)
        rim = ring(.38, .79, -.56, .48)
        m.quads([[base[i-1], base[i], rim[i], rim[i-1]] for i in range(4)],
                green, ao=[.56, .56, 1., 1.])
        m.quads([base], green, ao=.55)
        m.tube(rim, .019, 'steel', 8, closed=True)
        m.box(-.367, .78, -.55, .367, .799, .47, 'soil')
        for x in (-.243, .243):
            m.bars((x, .374, -.37), (x, .374, .36), .044, 'steel', caps=True)
            m.bars((x, .365, -.35), (x, .797, -.565), .026, green, caps=True)
        with m.at(0, .864, -.18, roll=90):
            m.lathe([(.139, -.308), (.139, .308)], 14, 'grass')
            m.lathe([(.105, -.31), (.105, .31)], 14, 'soil')
            m.lathe([(.069, -.312), (.069, .312)], 12, 'grass')
        wall(p, (0, -.57), (0, .49), .38, .39, .81, 11)
        wall(p, (-.31, -.18), (.31, -.18), .12, .82, 1., 10)
    print('barrow', p/[1024, M, 1024])


def roses(k):
    # Carry the side ironwork and both rows of flower beds with the walk.
    walls = np.frombuffer(k.sec[b'WALL'], bodies.WALL).copy()
    def move(name, u, v):
        i, = k.find(name, place(u, v, .41), .08)
        p = k.things[i]['p']
        before = p.copy()
        p[2] -= .80*1024
        p[1] += k.ground(*p[::2])-k.ground(*before[::2])
        return before, p-before
    for u in (316.1, 317.9, 319.7):
        p, d = move('greens_rose_arch', u, 397.5)
        mid = (walls['a']+walls['b'])*.5
        sides = (abs(mid[:, 0]-p[0]) < 2) & (abs(abs(mid[:, 1]-p[2])-1.2*M) < 2)
        assert sides.sum() == 2
        for col in ('a', 'b'):
            walls[col][sides] += d[::2]
        for col in ('low', 'high'):
            walls[col][sides] += d[1]
    for u in (316.7, 319.1):
        for v in (395.9, 399.1):
            move('greens_council_bed_sm', u, v)
    k.sec[b'WALL'] = walls.tobytes()


def caps(k, fit):
    # industry.stack has a hollow head. The existing tread is the top
    # annulus only. Back it with brick so lateral camera rays meet the lip.
    base, x, z = locate(k, 'powerstation.0.0', 37, 277)
    angle = np.arange(28)*math.tau/28
    ring = M*(np.outer(np.cos(angle), x)-np.outer(np.sin(angle), z))
    for offset, height in ((-13, 86), (0, 92), (13, 86)):
        p = base+M*(offset*x-2.5*z+height*Y)
        for r, lo, hi in ((2.4, -.88, 0), (2.67, -1.94, -.88)):
            for i, a in enumerate(ring):
                b = ring[i-1]
                fit.block([p+r*a, p+r*b, p+1.85*b, p+1.85*a], p[1]+lo*M, p[1]+hi*M)


def drains(k, fit):
    # Extend six warehouse rain pipes down to a hand above the pavement.
    # Leave headroom across the shutters. Dogleg around the yard light.
    pipes = fit.h[fit.h['kind'] == holds.PIPE]
    sites = [(302.475, 499.149), (313.073, 488.460), (216.321, 498.251),
             (395.925, 474.193), (397.758, 469.601), (456.918, 496.854)]
    for u, v in sites:
        near = pipes[np.linalg.norm(pipes['a'][:, ::2]-place(u, v, 0)[::2], axis=1) < 4]
        h = near[np.argmin(near['a'][:, 1])]
        top = h['a'].astype(float)
        nx, nz = h['n']
        out, side = np.array([nx, 0, nz]), np.array([nz, 0, -nx])
        length = top[1]-k.ground(*top[::2])-890
        assert 1200 < length < 1600
        low = top-length*Y
        path = [low, top]
        if u == 397.758:
            path = [low-164*side, low-260*side+270*Y, top-260*side-205*Y, top]
            # Here the upper grip ends at the hopper. Follow the last
            # iron and take the top of the coping above the old ledge.
            end = h['b'].astype(float)
            lip = end+369*Y-18*out
            fit.grip(end, lip, holds.PIPE, holds.SOUND | holds.WET | holds.TOP,
                     h['n'], owner=int(h['owner']))
        with fixed(k, 'yard_outlet_%d_%d' % (u, v), low) as m:
            pts = (np.array(path)-low)/M
            m.tube(pts, .055, 'metal', 12)
            for a, b in ((pts[0], pts[1]), (pts[-1], pts[-2])):
                d = (b-a)/np.linalg.norm(b-a)
                m.tube([a, a+.09*d], .071, 'steel', 12)
                m.tube([a+.11*d, a+.15*d], .06, red, 12)
            p = pts[-2]-.22*Y if len(pts) > 2 else pts[-1]-.32*Y
            m.tube([p, p+.07*Y], .068, 'steel', 12)
            m.bars(p+.035*Y, p+.035*Y-.285*out, .05, 'steel', caps=True)
        for a, b in zip(path, path[1:]):
            fit.grip(a, b, holds.PIPE, holds.SOUND | holds.WET, h['n'], owner=int(h['owner']))
        print('yard pipe', u, v, 'extension cm', round(length*100/M))


def fit(old, new):
    k = Toys(old, checks='off')
    m = Fit(k)
    corner(k, m)
    vaults(k)
    roses(k)
    caps(k, m)
    drains(k, m)
    m.finish()
    k.save(new)


if __name__ == '__main__':
    fit(*sys.argv[1:])
