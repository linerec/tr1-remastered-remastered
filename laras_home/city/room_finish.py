"""Joinery and fittings in the public rooms. Positions in metres, relative to each room's own doorway."""
import math
import numpy as np

from kit import rgb
from room_kit import LIT, SHINY
from room_parts import plain_door

ASH = ('oak', rgb(225, 185, 147), SHINY)
TEAK = ('oak', rgb(143, 93, 64), SHINY)
CREAM = ('gloss', rgb(225, 209, 170))
BLACK = ('gloss', rgb(30, 32, 33))
GOLD = ('gilt', rgb(247, 224, 163))
RED = ('cloth', rgb(129, 27, 43))
LAMP = ('gloss', rgb(157, 125, 72), LIT)
NICKEL = ('chrome', rgb(220, 231, 235))


def circle(k):
    """The little stair to the closed circle. Two shallow steps given back to the landing."""
    # The stage flats and the last 15 cm above the wall band have no backing.
    k.rect(-10.40, -.12, 10.40, 10, -32.30, ('cloth', rgb(66, 33, 39)))
    for side in (-1, 1):
        with k.at(side*10.4, 0, -21.75, turn=-90*side):
            k.rect(-10.55, 6.6, 10.55, 6.75, 0, TEAK)
    for x, z, turn in ((-5.42, -2.4, 90), (5.42, -2.4, -90), (10.4, -7.4, -90), (10.4, -9.4, -90)):
        with k.at(x, 3.33, z, turn=turn):
            k.box(-.19, -.05, 0, .19, .05, .027, NICKEL)
            for a in (-.15, .15):
                k.tube([(a, 0, .027), (a, 0, .285)], .015, NICKEL, 7)
    with k.at(9.375, .008, -11):
        k.box(-1.025, 0, .03, 1.025, 3.57, .074, BLACK, 'bd')
        for i in range(4):
            z, y = 1.62-.26*i, .17*(i+1)
            k.box(-1.025, 0, z-.26, 1.025, y, z, TEAK, 'bd')
            k.box(-.81, y-.169, z, .81, y+.012, z+.021, RED, 'b')
            k.box(-.81, y, z-.26, .81, y+.012, z, RED, 'd')
            k.box(-1.025, y-.016, z+.021, 1.025, y+.004, z+.036, NICKEL, 'b')
        k.box(-1.025, 0, .074, 1.025, .68, .58, TEAK, 'bdf')
        k.floor(-1.025, .074, 1.025, .58, .692, RED)
        for s in (-1, 1):
            x = s*.923
            for i in range(5):
                z = 1.51-i*.25
                k.tube([(x, min(.68, .17*(i+1)), z), (x, 1.035+.16*i, z)], .021, NICKEL, 8)
            k.tube([(x, 1.047, 1.51), (x, 1.675, .51), (x, 1.675, .08)], .046, TEAK, 10)
            k.lathe([(.055, 0), (.062, .024), (.041, .083), (.041, 1.01), (.069, 1.04), (.064, 1.11), (0, 1.15)], 12, NICKEL, (x, 0, 1.65))
            k.tube([(x, 1.047, 1.65), (x, 1.047, 1.51)], .046, TEAK, 10)
            with k.at(.368*s, .69, .074):
                k.box(-.363, 0, 0, .363, 2.13, .032, RED, 'b')
                k.box(-.35, .024, .032, .35, .202, .042, NICKEL, 'b')
                k.box(-.35, .92, .032, .35, 1.04, .045, TEAK, 'b')
                k.tube([(-.29, .98, .045), (-.26, .98, .105), (.26, .98, .105), (.29, .98, .045)], .014, NICKEL, 8)
                with k.at(0, 1.53, .032, tilt=90):
                    k.lathe([(.173, 0), (.182, .018), (.159, .038), (.135, .033), (.135, .015)], 24, NICKEL, cap=False)
                    k.lathe([(.14, .014), (0, .014)], 24, ('gloss', rgb(102, 74, 39), LIT), cap=False)
                    k.box(-.007, .014, -.14, .007, .031, .14, NICKEL)
            for j, m in enumerate((NICKEL, TEAK, NICKEL)):
                u = (.75+.043*j)*s
                k.box(u-.022, .68, .074, u+.022, 2.92+.05*j, .15-.015*j, m, 'bd')
        for j in range(3):
            w = .77+.043*j
            k.box(-w, 2.82+.05*j, .074, w, 2.86+.05*j, .145, NICKEL, 'b')
        k.box(-.64, 3.01, .074, .64, 3.31, .12, TEAK, 'b')
        k.letters('CIRCLE', 0, 3.075, .121, .16, GOLD, deep=.012)
        k.box(-.76, 3.33, .074, .76, 3.38, .26, LAMP, 'b')
        k.box(-.82, 3.38, .074, .82, 3.46, .29, NICKEL, 'b', bevel=.017)


def stair_end(k, side, w, floor):
    """Small linen cupboard at the top of the turn in number 27."""
    with k.at(-side*(w/2-.008), floor, -4.465, turn=side*90):
        plain_door(k, 0, ASH, w=.66, h=1.46, panels_=1, frame_m=CREAM)
        k.box(-.34, 1.56, 0, .34, 1.62, .012, LAMP, 'b')
        for x in (-.17, 0, .17):
            k.box(x-.008, 1.56, .012, x+.008, 1.62, .026, TEAK)


def tickets(k, i):
    """Through the grille: a roll-top cabinet for tickets, a green lamp and the clerk's door."""
    colours = ((47, 92, 85), (106, 37, 42), (47, 73, 101), (85, 95, 64), (81, 60, 86), (120, 72, 39))
    enamel = ('gloss', rgb(*colours[i]), SHINY)
    with k.at(-2.95, 0, -7.165):
        k.box(-1.78, .01, 0, -.26, 1.95, .16, TEAK, 'bd')
        k.box(-1.82, 1.95, 0, -.22, 2.02, .19, ASH, 'b')
        for j in range(6):
            for l in range(5):
                x, y = -1.61+.295*l, .84+.18*j
                k.box(x-.141, y, .16, x+.141, y+.167, .18, ASH, 'b')
                k.box(x-.066, y+.066, .18, x+.066, y+.147, .194, GOLD, 'b')
                k.box(x-.054, y+.077, .194, x+.054, y+.136, .2, CREAM, 'b')
                k.box(x-.048, y+.024, .18, x+.048, y+.05, .221, BLACK, 'b')
        with k.at(.56, .006, .01):
            plain_door(k, 0, enamel, w=.83, h=2.05, frame_m=ASH)
            k.box(-.18, 1.35, .02, .18, 1.49, .038, TEAK)
            k.letters('PRIVATE', 0, 1.397, .038, .046, GOLD, deep=.005)
            k.box(-.37, 2.16, 0, .37, 2.27, .02, ('gloss', rgb(106, 91, 61), LIT))
            for x in (-.21, 0, .21):
                k.box(x-.012, 2.16, .02, x+.012, 2.27, .04, ASH)
        k.box(-1.8, 1.01, .16, -.2, 1.06, .45, ASH)
        for j in range(3):
            k.box(-1.38, 1.06+j*.05, .2, -.8, 1.108+j*.05, .41, enamel if j%2 else CREAM)
        with k.at(-1.29, 1.045, 1.49):
            k.lathe([(.105, 0), (.10, .02), (.026, .05), (.015, .10), (.015, .34)], 12, GOLD)
            k.lathe([(.146, .25), (.157, .272), (.145, .32), (.075, .41), (0, .42)], 16, enamel)
            k.lathe([(0, .246), (.145, .246)], 16, LAMP, cap=False)


def cooler(k, rows, side):
    """Retain the visible edge of the existing shelf where there is one, add the missing depth."""
    for y in sorted({round(float(q[1]), 2) for q in rows}):
        x = float(rows[0, 0])
        b = sorted(float(q[2]) for q in rows if abs(q[1]-y) < .01)
        left = 0
        for j in range(1, len(b)+1):
            if j == len(b) or b[j]-b[j-1] > .13:
                a, z = b[left]-.041, b[j-1]+.041
                inner, outer = sorted((x-side*(.015 if side > 0 else .005), x+side*.046))
                k.box(inner, y-.015, a, outer, y, z, NICKEL)
                for t in (a, z):
                    k.box(inner, y-.016, t-.007, outer, y+.059, t+.007, TEAK)
                k.tube([(x+side*.042, y+.054, a), (x+side*.042, y+.054, z)], .005, NICKEL, 6)
                left = j


def toys(k, rows, names, corners):
    """Rest each animal on the tray or on the pile. Contact is by vertical projection of the actual meshes."""
    from room_sweep import rotate
    for crane in rows[names == b'crane']:
        origin = crane['p']
        choose = np.flatnonzero(np.char.startswith(names, b'plush_') & (abs(rows['p']-origin)[:, [0, 2]].max(1) < .40))
        # Settle the toys across the whole tray. A vertical drop at the old x,z stacks
        # them up into the claw. Reserve the delivery chute in the near corner.
        heights = np.full((81, 81), .742)
        sign = 1 if rotate(crane['q'])[0, 0] > 0 else -1
        u, v = np.mgrid[-40:41, -40:41]*sign
        chute = (u+24)**2+(v-24)**2 < 11**2
        claw = (u-8)**2+(v-4)**2 < 10**2
        # Lay broad animals down first. Leave enough give for the cloth at each contact.
        for j in choose[rows['p'][choose, 1].argsort()]:
            obj = rows[j]
            old = (obj['p']-origin)[[0, 2]]
            model = corners(obj)@rotate(obj['q'])
            for factor in (.84, .76, .68, .60):
                scale = obj['scale']*factor
                x, y, z = (model*scale).T
                a, b = np.rint(x*100).astype(int), np.rint(z*100).astype(int)
                xx, zz = np.mgrid[-37-a.min():38-a.max():3, -37-b.min():38-b.max():3]
                i, l = xx.reshape(-1, 1)+a+40, zz.reshape(-1, 1)+b+40
                contact = heights[i, l]-y
                at = np.maximum(.742-y.min(), contact.max(1)-.011)
                invalid = chute[i, l].any(1) | ((at+y.max() > 1.17) & claw[i, l].any(1))
                # Prefer broad contacts over balancing a toy on a single projecting claw or ear.
                width = np.minimum(1., (contact > at[:, None]-.018).mean(1)*12)
                merit = at+.09*np.hypot(xx.ravel()*.01-old[0], zz.ravel()*.01-old[1])-.029*width+invalid*2
                best = merit.argmin()
                if at[best]+y.max() < 1.29 and not invalid[best]:
                    break
            obj['scale'] = scale
            obj['p'] = origin+[xx.ravel()[best]*.01, at[best], zz.ravel()[best]*.01]
            for du in (-1, 0, 1):
                for dv in (-1, 0, 1):
                    np.maximum.at(heights, (i[best]+du, l[best]+dv), y+at[best])
    for x, z in ((-2.93, -5.37), (-4.15, -5.95)):
        # The coloured change tubs stand on a lip above the penny falls.
        h = .73 if x > -3 else .72
        k.box(x-.061, h-.019, z-.064, x+.061, h, z+.064, NICKEL)
        k.box(x-.015, .584, z-.026, x+.015, h-.019, z+.026, BLACK)


def fittings(name, p, house, rows, names, corners):
    from room_kit import RoomKit
    from room_sweep import rotate
    k = RoomKit(None)
    if name == 'sovereign':
        circle(k)
    elif name == 'kitchen':
        stair_end(k, 1 if house['door'] > 0 else -1, p['w'], 2.84)
    elif name.startswith('ku_h') and name[4:].isdigit() and int(name[4:]) < 6:
        tickets(k, int(name[4:]))
    elif name == 'ku_spiral':
        spiral_end(k)
    elif name in ('ku_p0', 'ku_p1'):
        # The tiled passage is higher than the spring of the vault. Close the hidden return over its sign.
        k.box(-2.45, 2.86, -6.056, 2.45, 3.05, -5.97, TEAK)
        for x in (-1.13, 1.13):
            k.tube([(x, 2.70, -5.83), (x, 3, -5.83)], .021, GOLD, 6)
        # Feet of the two fire buckets.
        for x in (3.18, 3.60):
            k.lathe([(.147, 0), (.16, .015), (.135, .041), (.122, .114)], 16, TEAK, (x, 0, -6.41))
        # The sign alone used to hang in front of the steel collar over a dark rectangle.
        for side in (-1, 1):
            with k.at(side*13.468, 0, -12.22, turn=-90*side):
                for j in range(3):
                    pts = [(1.87*math.cos(a), 2.02+1.88*math.sin(a), -.021+j*.017) for a in np.linspace(0, math.pi, 19)]
                    k.tube([(-1.87, -.77, -.021+j*.017)]+pts[::-1]+[(1.87, -.77, -.021+j*.017)], .043, TEAK if j != 2 else BLACK, 7)
                for x in (-1.54, 1.54):
                    k.box(x-.057, 1.2, .006, x+.057, 1.6, .09, BLACK)
                    k.lathe([(.049, 1.41), (.051, 1.495)], 10, ('gloss', rgb(154, 38, 29), LIT), (x, 0, .119))
        # The platform side of the stair door has a handle but no casing.
        with k.at(1.72, 0, -2.10, turn=180):
            for s in (-1, 1):
                k.box(s*.593-.037, 0, 0, s*.593+.037, 2.105, .094, ASH, 'bd')
                k.box(s*.568-.008, 0, .094, s*.568+.008, 2.105, .102, GOLD, 'bd')
            k.box(-.652, 2.095, 0, .652, 2.178, .11, ASH)
            k.box(-.65, 2.17, .04, .65, 2.19, .135, GOLD)
    elif name in ('crossed_keys', 'old_dock'):
        q = rows[np.isin(names, [b'bottle_beer', b'bottle_mixer'])]['p']
        side = -1 if name == 'crossed_keys' else 1
        cooler(k, q[(q[:, 1] < .50) & (q[:, 0]*side < -2)], side)
    elif name == 'lucky_tide':
        toys(k, rows, names, corners)
    elif name == 'sjomannskirke':
        # The two rows of books were deeper than the shelves. Bring their spines out past the cupboard back.
        for j in np.flatnonzero(np.char.startswith(names, b'books')):
            obj = rows[j]
            if obj['p'][1] > .5 or abs(obj['p'][2]+4.5) > .15:
                continue
            pts = corners(obj)@rotate(obj['q'])*obj['scale']+obj['p']
            obj['p'][2] += -4.512-pts[:, 2].min()
            a, y, z = pts.min(0)
            b = pts[:, 0].max()
            k.box(a-.004, y-.023, -4.49, b+.004, y, -4.316, CREAM, 'b')
            for x in (a+.07, b-.07):
                k.bars([(x, y-.071, -4.523)], [(x, y-.023, -4.35)], .03, TEAK, .018, caps=True)
    elif name == 'tollivers':
        # Three balls in a triangle and the fourth in the hollow. Rotate about the centre, not the point of contact.
        balls = np.flatnonzero((names == b'tt_ball') & (abs(rows['p'][:, 2]+1.7) < .18) & (abs(rows['p'][:, 0]+p['w']/2-1.62) < .18))
        assert len(balls) == 4
        for j, offset in zip(balls, [(-.095, .131, .055), (.095, .131, .055), (0, .131, -.11), (0, .28, 0)]):
            obj = rows[j]
            centre = np.array([-p['w']/2+1.62, 0, -1.70])+offset
            obj['p'] = centre-np.array([0, .095, 0])@rotate(obj['q'])*obj['scale']
    elif name == 'police_desk':
        # The barrel has a false bottom 30 cm up.
        rows['p'][names == b'umbrella', 1] = .301
    return k


def spiral_end(k):
    """The last tread meets the head landing. The lift and stair animations keep their original path."""
    for i in range(48):
        a, b, y = math.pi*i/8, math.pi*(i+1)/8, i*.18
        rim = [(r*math.sin(t), -2.35+r*math.cos(t)) for r, t in ((.245, a), (1.88, a), (1.88, b), (.245, b))]
        k.slab(rim, y-.039, TEAK, up=False)
        for (x, z), (u, v) in zip(rim, rim[1:]+rim[:1]):
            k.quads([[(x, y, z), (u, y, v), (u, y-.039, v), (x, y-.039, z)]], ASH, two=True)
    k.box(-.58, 8.46, -1.53, .58, 8.64, -.54, TEAK)
    k.box(-.58, 8.64, -1.53, .58, 8.65, -.54, ('rubber', rgb(74, 64, 58)))
    for y, text in ((0, 'TRAINS'), (8.65, 'EXIT')):
        with k.at(0, y, -.55, turn=180):
            plain_door(k, 0, ('gloss', rgb(40, 80, 78), SHINY), w=.89, h=2.04, frame_m=ASH)
            k.box(-.352, 1.59, .02, .352, 1.78, .06, BLACK)
            k.letters(text, 0, 1.63, .061, .105, LAMP, deep=.009)
            k.box(-.41, 1.34, .02, .41, 1.37, .067, GOLD)
    k.tube([(.58, 8.65, -1.48), (.58, 9.57, -1.48), (.58, 9.57, -.55)], .032, GOLD, 8)
    k.tube([(-.249, 9.41, -1.75), (-.40, 9.52, -1.63), (-.58, 9.57, -1.48), (-.58, 8.65, -1.48)], .042, TEAK, 8)
