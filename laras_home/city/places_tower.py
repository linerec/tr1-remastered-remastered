"""A council flat on the fourteenth floor and the lobby one comes up from. Stan Ollerton drove a crane in the port for thirty-one
years; he still watches it, through a telescope, and writes it down."""
import math
from random import Random

import numpy as np

import facade
import paint_tower  # noqa: F401
from kit import M, rect, rgb
from lotsof import S, Lot
from pack import FACADE
from room_kit import ALWAYS, FRONT, GLASS, LIT, SHINY, WALL, Site
from room_parts import door_frame, door_leaf, frame, front_wall, glazed, hole, plain_door, radiator, shelf, skirting, steps_out, table_wood
from room_things import dyed, thing

STOREY = 13                                                   # of the windows, the ground floor not counted
CONCRETE = ('concrete', rgb(214, 210, 202))
G = 'gloss'
EBONY_ = (G, rgb(24, 24, 26), SHINY)
IRON = (G, rgb(34, 34, 36), SHINY)
TUBE = (.86, 1., .93)
BULB = (1., .77, .55)


# ---------------------------------------------------------------------------------------------------- where
def towers(town):
    """The fronts of the highest council tower: [(row, its facade)], and its footprint in PRSM."""
    f, grid = town.get(b'FACD', FACADE), town.get(b'GRID', '<u2')
    want = {i for i, n in enumerate(facade.NAMES) if n.startswith('panel')}
    got = [i for i, q in enumerate(f) if q['rows'] > STOREY and int(grid[q['grid']]) in want and q['cols'] >= 5]
    if not got:
        raise SystemExit('no tower high enough for the flat')
    top = max(int(f['rows'][i]) for i in got)
    return [i for i in got if f['rows'][i] == top], f


def lobby_site(town, lots, taken):
    """The ground floor of that tower, at the front with a door in it."""
    from rooms import site
    got, f = towers(town)
    feet = {(round(float(f['o'][i][0])), round(float(f['o'][i][2]))) for i in got}
    mine = [q for q in lots if (round(q.a[0]*S), round(q.a[1]*S)) in feet]
    if not mine:
        raise SystemExit('the tower has no street floor')
    best = max(mine, key=lambda q: (any('door' in n for n in q.names), q.place >= 0))
    door = best.door if best.door is not None else best.wide/2
    best = best._replace(door=door)
    s = site(town, best, dict(size=(6.4, 7.0, 2.9)))
    if s is None:
        raise SystemExit('no room for the lobby')
    return best, *s[1:]


def flat_site(town, lots, taken):
    """Three cells of the fourteenth floor, on the side that looks over the town."""
    got, f = towers(town)
    heart = np.array([198., 294.])

    def faces(i):
        n = np.array([f['along'][i][1], -f['along'][i][0]])
        m = heart-np.array([f['o'][i][0], f['o'][i][2]])/S
        return float(n@m/np.linalg.norm(m))
    i = max(got, key=faces)
    q = f[i]
    cw, ch = float(q['cell'][0]), float(q['cell'][1])
    d = np.asarray(q['along'], float)
    c0 = (int(q['cols'])-3)//2
    a = np.array([q['o'][0], q['o'][2]])/S+d*c0*cw/S
    base = float(q['o'][1])+STOREY*ch
    low = [p for p in lots if abs(p.a[0]*S-q['o'][0]) < 4 and abs(p.a[1]*S-q['o'][2]) < 4]
    ring, prism = low[0].ring, low[0].prism
    lot = Lot(i, int(q['grid'])+STOREY*int(q['cols'])+c0, a, d, 3*cw/S, ch, base, ring, prism, low[0].low, low[0].high, ['panel', 'panel_balcony', 'panel'], [-1]*3, 1.5*cw/S, -1, 'home', 'estate',
              int(q['seed']))
    floor = base+44.
    w = 3*cw/M
    s = Site(w=w-.44, d=9.6, h=(ch-44.)/M-.24, left=-w/2, right=w/2, foot=-44./M, head=(ch-44.)/M, step=.0, door=0., seed=int(q['seed']))
    return lot, s, 1.5*cw/S, floor


# ---------------------------------------------------------------------------------------------------- the lift both share
def lift(k, x, z, turn, floor_word, to):
    """A lift: a steel car 1.5 x 1.5 m behind doors that slide. x, z: the middle of its door, the car behind it."""
    steel = ('alu', rgb(150, 152, 150))
    with k.at(x, 0, z, turn=turn):
        w, d, h = 1.44, 1.42, 2.16
        for s in (-1, 1):                                   # door frame, walls of the car
            k.box(s*(w/2+.06)-.06, 0, -.10, s*(w/2+.06)+.06, h+.02, .05, steel, 'd')
            with k.at(s*w/2, 0, -.10-d/2, turn=-90*s):
                k.rect(-d/2, 0, d/2, h, 0, ('alu', rgb(176, 178, 176)))
                k.box(-d/2, .84, 0, d/2, .90, .05, steel, 'b', bevel=.01)
        k.box(-w/2-.12, h, -.10, w/2+.12, h+.16, .05, steel, 'b')
        k.rect(-w/2, 0, w/2, h, -.10-d, ('alu', rgb(166, 168, 166)))
        k.floor(-w/2, -.10-d, w/2, -.0, .004, ('rubber', rgb(120, 124, 120)))
        k.floor(-w/2, -.10-d, w/2, -.10, h, ('gloss', rgb(210, 212, 206)), up=False)
        k.box(-.34, h-.03, -.94, .34, h-.002, -.60, (G, rgb(236, 244, 236), LIT), 'u', ao=.16)
        k.lamp(0, h-.10, -.78, tuple(.75*c for c in TUBE), .10)
        with k.at(w/2-.0, 0, -.42, turn=-90):               # the buttons, half of them melted
            k.box(-.09, .82, 0, .09, 1.62, .015, steel, 'b', bevel=.004)
            k.picture('lift_buttons', -.08, .86, .08, 1.56, .0158)
        k.picture('lift_plate', -.24, 1.36, .24, 1.62, -.0985-d)
        k.picture('lift_tag', -.52, .96, .30, 1.30, -.0985-d)
        k.picture(floor_word, -.13, h+.03, .13, h+.13, .052, flags=ALWAYS)
        k.solid(-w/2-.12, -.10-d-.1, -w/2, .05, 0, 2.4, True)
        k.solid(w/2, -.10-d-.1, w/2+.12, .05, 0, 2.4, True)
        k.solid(-w/2, -.10-d-.12, w/2, -.10-d, 0, 2.4, True)
        for s, n in ((-1, 'liftl'), (1, 'liftr')):          # two leaves that part
            with k.leaf(n, s*w/4, 0, -.03, w/2-.06, slide=True, axis=(s, 0, 0)):
                a, b = (-w/2, -.004) if s < 0 else (.004, w/2)
                k.box(a, .01, -.05, b, h, -.02, steel, '')
                k.picture('lift_door', a+.02, .02, b-.02, h-.02, -.0195)
        k.use('lift_'+to, 0, 1.1, -.62, .75)
        k.mark('lift', 0, 0, -.62, 0)
        k.box(w/2+.20, 1.0, .0, w/2+.28, 1.12, .02, steel, 'b')


def noticeboard(k, x, y, w, h, names):
    k.box(x-w/2, y-h/2, 0, x+w/2, y+h/2, .02, ('cloth', rgb(120, 92, 60)), 'b')
    for i, n in enumerate(names):
        a = x-w/2+.06+i*(w-.08)/len(names)
        k.picture(n, a, y-h/2+.05, a+(w-.08)/len(names)-.04, y+h/2-.05, .022)


# ---------------------------------------------------------------------------------------------------- the lobby
def slab_lobby(k):
    s, r = k.site, Random(4)
    w, d, h = s.w, s.d, min(s.h, 2.7)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    dx = float(np.clip(s.door, x0+.85, x1-.85))
    door = hole(dx-.62, 0, dx+.62, 2.14)
    side = 1 if dx < 0 else -1
    wa, wb = (dx+.82, min(dx+3.0, x1-.25)) if side > 0 else (max(dx-3.0, x0+.25), dx-.82)
    win = hole(min(wa, wb), .55, max(wa, wb), 2.14)
    blue = (G, rgb(40, 74, 110), SHINY)
    front_wall(k, [door, win], ('stucco', rgb(214, 210, 194)))
    with k.of(group=FRONT):
        for a, b in ((s.left, door.lo[0]-.06), (door.hi[0]+.06, s.right)):
            k.box(a, s.foot, 0, b, .42, .03, ('brick_blue', rgb(150, 156, 170)), 'bd')
        for x in np.arange(s.left, s.right+.1, 3.36):
            k.box(x-.01, s.foot, 0, x+.01, s.head, .004, ('concrete', rgb(150, 148, 144)), 'b')
        k.box(dx-1.5, 2.42, 0, dx+1.5, 2.74, 1.25, ('concrete', rgb(236, 232, 224)), 'b')
        k.picture('tower_name', dx-1.10, 2.44, dx+1.10, 2.72, 1.252)
        k.solid(dx-1.5, 0, dx+1.5, 1.25, 2.4, 2.75)
        k.box(dx-1.0, 2.34, .3, dx+1.0, 2.42, .75, (G, rgb(236, 244, 232), LIT), 'bu', ao=.07)
        k.lamp(dx, 2.28, .5, tuple(1.2*c for c in TUBE), .2)
        k.box(dx+side*-.98-.10, 1.02, 0, dx+side*-.98+.10, 1.62, .03, 'chrome', 'b')
        k.picture('entry_phone', dx+side*-.98-.09, 1.04, dx+side*-.98+.09, 1.60, .0305)
        k.picture('no_ball', min(s.right-1.5, max(wa, wb)+.3), 1.25, min(s.right-1.5, max(wa, wb)+.3)+.55, 1.62, .006)
    door_frame(k, door, blue, wide=.05, step='concrete')
    steps_out(k, door, 'concrete')
    door_leaf(k, door, blue, glass=(.35, 1.96), wide=.05, left=side > 0, knob='chrome', panels=1)
    glazed(k, win, blue, cols=2, rows=1, z=-.14, bar=.05)
    wall = ('metro', rgb(206, 196, 150))
    with k.against('front'):
        k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in (door, win)], -.12, 0, wall)
    for side_, long in (('left', d), ('right', d)):
        with k.against(side_):
            k.rect(-long/2, 0, long/2, 1.5, 0, wall)
            k.rect(-long/2, 1.5, long/2, h, 0, (G, rgb(214, 208, 186)))
            k.box(-long/2, 1.49, 0, long/2, 1.52, .006, blue, 'b')
    lx = x1-1.35 if side > 0 else x0+1.35                    # the lift goes up on the window's side
    lz = zb+1.62
    a, b = (lx-.84, x1) if side > 0 else (x0, lx+.84)
    k.rect(a, 2.32, b, h, lz-.02, wall)
    for p, q in ((a, lx-.84), (lx+.84, b)):
        if q-p > .02:
            k.rect(p, 0, q, h, lz-.02, wall)
            k.solid(p, zb, q, lz, 0, 2.6, True)
    e = a if side > 0 else b
    with k.at(e, 0, (zb+lz)/2, turn=-90 if side > 0 else 90):
        k.rect(-(lz-zb)/2, 0, (lz-zb)/2, h, 0, wall)
    lift(k, lx, lz, 0, 'floor_g', 'slab_flat')
    with k.against('back'):
        k.rect(-w/2, 0, w/2, h, 0, wall)
        px = -w/2+1.0 if side > 0 else w/2-1.0
        plain_door(k, px, (G, rgb(96, 34, 30), SHINY), .84, 2.02, 'stairs_word', 'chrome', panels_=1)
    k.floor(x0, zb, x1, zf, 0, ('lino', rgb(120, 116, 110), SHINY))
    k.floor(x0, zb, x1, zf, h, (G, rgb(190, 190, 180)), up=False)
    for z in (zf-1.6, zf-4.4):                              # bulkheads in cages
        k.lathe([(0, -.10), (.13, -.085), (.17, -.03), (.17, 0)], 16, (G, rgb(232, 244, 230), LIT), (0, h, z), ao=.17, cap=False)
        for a_ in range(4):
            q = a_*math.pi/4
            k.tube([(-.18*math.cos(q), h, z-.18*math.sin(q)), (0, h-.115, z), (.18*math.cos(q), h, z+.18*math.sin(q))], .005, 'steel', 4, cap=False)
        k.lamp(0, h-.16, z, tuple(1.5*c for c in TUBE), .12)
    ws = 'left' if side < 0 else 'right'
    with k.against('left' if side > 0 else 'right'):
        noticeboard(k, 0, 1.62, 1.5, .78, ('note_lift', 'note_rent', 'note_bingo', 'note_cat'))
        for i in range(6):                                  # letter boxes, one forced
            for j in range(3):
                x = -2.4+i*.24
                k.box(x-.11, .86+j*.17, 0, x+.11, 1.01+j*.17, .05, ('metal', rgb(120, 132, 126)), 'b', bevel=.004)
    del ws
    k.box(x0+.30, 0, zf-.95, x0+.62, .28, zf-.62, ('plastic', rgb(60, 90, 190)), 'd') if side < 0 else k.box(x1-.62, 0, zf-.95, x1-.30, .28, zf-.62, ('plastic', rgb(60, 90, 190)), 'd')
    r.random()
    k.boundary([(dx-.55, dx+.55)])
    k.tread((0, 0, zf+.35), (0, 0, zb-.2), w/2)
    k.marks.update(eye=(0, 1.5, -d/2), name='Tower', height=h)


# ---------------------------------------------------------------------------------------------------- the flat
@thing
def spider(k):
    """A spider plant in a pot; nobody has ever killed one."""
    k.lathe([(.055, 0), (.075, .11), (.08, .115), (.07, .115), (.06, .10)], 12, ('tiles', rgb(190, 120, 84)), cap=False)
    k.lathe([(.066, .10), (0, .102)], 12, 'soil', cap=False)
    r = Random(3)
    for i in range(26):
        a, l, up = r.random()*math.tau, r.uniform(.16, .30), r.uniform(.05, .16)
        c, s = math.cos(a), math.sin(a)
        t = np.linspace(0, 1, 5)
        p = np.stack([c*l*t, .10+up*np.sin(t*2.6)*1.3-.10*t*t, s*l*t], 1)
        w = .007*(1-t*.9)
        g = np.stack([p+np.array([-s, 0, c])*w[:, None], p-np.array([-s, 0, c])*w[:, None]], 1)
        k.sheet(g, (G, rgb(92, 140, 60) if i % 3 else rgb(176, 196, 130)), two=True, smooth=False)


@thing
def telescope(k):
    """Brass, from a ship's sale, on a wooden tripod."""
    for i in range(3):
        a = math.tau*i/3+.5
        k.tube([(.03*math.cos(a), 1.10, .03*math.sin(a)), (.36*math.cos(a), 0, .36*math.sin(a))], [.017, .013], ('oak', rgb(120, 78, 48), SHINY), 6)
    k.lathe([(.045, 1.06), (.05, 1.10), (.03, 1.16), (.02, 1.20)], 12, 'gilt', cap=False)


@thing
def telescope_tube(k):
    """Its barrel, pointing to +z, turned by the game."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.036, -.10), (.040, -.09), (.040, .34), (.044, .36), (.044, .40), (.040, .41)], 16, 'gilt', cap=False)
        k.lathe([(.029, -.36), (.029, -.10)], 14, ('oak', rgb(70, 34, 24), SHINY), cap=False)
        k.lathe([(.022, -.46), (.026, -.44), (.022, -.36)], 14, 'gilt', cap=False)
        k.lathe([(.036, .395), (0, .397)], 14, (G, rgb(30, 40, 60), SHINY), cap=False)
        k.lathe([(.0, -.458), (.017, -.456)][::-1], 10, (G, rgb(16, 16, 18), SHINY), cap=False)


@thing
def coaster(k):
    """A model of a coaster in a bottle-green hull."""
    k.plate([(-.24, 0), (.22, 0), (.27, .055), (-.26, .055)], [], -.035, .035, (G, rgb(40, 74, 60), SHINY), back=True, edge=True)
    k.box(-.25, .055, -.033, .25, .06, .033, ('teak', rgb(255, 255, 255)))
    k.box(-.21, .06, -.028, -.11, .12, .028, (G, rgb(236, 232, 220)))
    k.lathe([(.013, .12), (.013, .17)], 8, (G, rgb(190, 60, 40)), (-.17, 0, 0))
    for x in (-.02, .14):
        k.tube([(x, .06, 0), (x, .24, 0)], .003, ('oak', rgb(160, 120, 80)), 5)
        k.tube([(x, .10, 0), (x+.09, .19, 0)], .002, ('oak', rgb(160, 120, 80)), 4)


def slab_flat(k):
    s, r = k.site, Random(9)
    w, h = s.w, s.h
    d = s.d
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    ivory = (G, rgb(232, 226, 208), SHINY)
    frame_m = (G, rgb(238, 236, 228), SHINY)
    cell = (s.right-s.left)/3
    # ---- the outside, as the other flats have it: cast panels, a coloured infill, a balcony in the middle
    big = hole(-cell+.42, .86, -cell/2+cell*.0-.02+cell*.30, 2.02)
    big = hole(-cell-cell*.32, .86, -cell+cell*.32, 2.02)
    kit_ = hole(cell-cell*.30, .98, cell+cell*.30, 2.02)
    door = hole(-.86, 0, .02, 2.06)
    side = hole(.10, .62, cell*.40, 2.06)
    front_wall(k, [big, kit_, door, side], CONCRETE)
    with k.of(group=FRONT):
        for x in (s.left, -cell/2, cell/2, s.right):
            k.box(x-.012, s.foot, 0, x+.012, s.head, .012, ('concrete', rgb(160, 158, 152)), 'b')
        k.box(s.left, s.foot, 0, s.right, s.foot+.03, .012, ('concrete', rgb(160, 158, 152)), 'b')
        for q in (big, kit_):
            k.box(q.lo[0], .10, 0, q.hi[0], q.lo[1]-.05, .014, (G, rgb(70, 110, 130)), 'b')
        bw, bd = cell/2-.05, 1.20                           # the balcony
        k.box(-bw, -.20, 0, bw, -.012, bd, CONCRETE, 'b')
        k.box(-bw, -.012, bd-.08, bw, 1.02, bd, (G, rgb(70, 110, 130)), 'd')
        for q in (-1, 1):
            k.box(min(q*bw, q*(bw-.08)), -.012, 0, max(q*bw, q*(bw-.08)), 1.02, bd-.08, CONCRETE, 'dbf')
        k.box(-bw-.02, 1.02, bd-.11, bw+.02, 1.07, bd+.02, 'metal', 'd')
        k.put('spider', bw-.25, 0, .22)
    k.solid(-bw, bd-.09, bw, bd, -.3, 1.05)
    k.solid(-bw, 0, -bw+.08, bd, -.3, 1.05)
    k.solid(bw-.08, 0, bw, bd, -.3, 1.05)
    k.tread((0, -.012, 0), (0, -.012, bd), bw, .2)
    glazed(k, big, frame_m, cols=3, z=-.15, bar=.045, board=ivory)
    glazed(k, kit_, frame_m, cols=2, z=-.15, bar=.045, board=ivory)
    glazed(k, side, frame_m, cols=1, z=-.15, bar=.045)
    door_frame(k, door, frame_m, wide=.05)
    door_leaf(k, door, frame_m, glass=(.62, 1.94), wide=.05, left=True, knob='chrome', panels=1)

    # ---- walls: the living room to the left, the kitchen right, the hall behind both, the landing behind that
    px = 1.75                                               # between living room and kitchen
    hz = -5.15                                              # their back wall
    lz = -6.55                                              # the flat's own
    k.floor(x0, zb, x1, lz, 0, ('lino', rgb(110, 112, 108), SHINY))
    with k.papered('carpet_seventies', 1.4):
        k.floor(x0, hz, px, zf, 0, None)
        k.floor(x0, lz, x1, hz, 0, None)
    with k.papered('lino_kitchen', 1.2, shiny=True):
        k.floor(px, hz, x1, zf, .002, None)
    k.floor(x0, zb, x1, zf, h, ('stucco', rgb(236, 232, 220)), up=False)
    cuts = [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in (big, kit_, door, side)]
    with k.against('front'):
        with k.papered('paper_stan', .56):
            k.plate([(-px, 0), (w/2, 0), (w/2, h), (-px, h)], [c for c in cuts if c.lo[0] > -px], -.12, 0, None)
        k.plate([(-w/2, 0), (-px, 0), (-px, h), (-w/2, h)], [c for c in cuts if c.lo[0] < -px], -.12, 0, ivory)

    def wall(ax, az, bx, bz, m, holes=(), thick=.10, both=None):
        """An inner wall from a to b; m on its left."""
        l = math.dist((ax, az), (bx, bz))
        t = math.degrees(math.atan2(-(bz-az), bx-ax))
        with k.at((ax+bx)/2, 0, (az+bz)/2, turn=t):
            for turn, mm in ((0, m), (180, both or m)):
                with k.at(0, 0, 0, turn=turn):
                    qs = holes if turn == 0 else [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in holes]
                    args = [(-l/2, 0), (l/2, 0), (l/2, h), (-l/2, h)]
                    if mm is None:
                        with k.papered('paper_stan', .56):
                            k.plate(args, qs, 0, thick/2, None)
                    else:
                        k.plate(args, qs, 0, thick/2, mm)
            x = -l/2
            for a, b in sorted((q.lo[0], q.hi[0]) for q in holes)+[(l/2, l/2)]:
                if a-x > .02:
                    k.solid(x, -thick/2, a, thick/2, 0, h, True)
                x = b
    a0 = hz+.05                                             # doors without leaves: it is a small flat, they came off long ago
    wall(px, hz, px, zf, None, [hole(-1.9, 0, -1.1, 2.02)], both=ivory)
    wall(x0, hz, x1, hz, None, [hole(-1.05, 0, -.25, 2.02)], both=(G, rgb(222, 212, 186)))
    wall(x0, lz, x1, lz, (G, rgb(222, 212, 186)), [hole(-1.03, 0, -.21, 2.03)], both=('metro', rgb(206, 196, 150)))
    del a0
    for sd, long in (('left', 1), ('right', 1)):
        with k.against(sd):
            c = WALL+d/2
            f = -1 if sd == 'left' else 1                   # local x of room z: left -(z+c), right z+c
            spans = [((zf+c), (hz+c), None if sd == 'left' else ivory), ((hz+c), (lz+c), (G, rgb(222, 212, 186))), ((lz+c), (zb+c), ('metro', rgb(206, 196, 150)))]
            for p, q, m in spans:
                p, q = sorted((p*f, q*f))
                if m is None:
                    with k.papered('paper_stan', .56):
                        k.rect(p, 0, q, h, 0, None)
                else:
                    k.rect(p, 0, q, h, 0, m)
    # ---- the flat's front door stands open to the landing: he has seen her come
    fx = -.62
    with k.at(0, 0, lz):
        for turn in (0, 180):
            with k.at(fx, 0, 0, turn=turn):
                for q in (-1, 1):
                    k.box(q*.46-.05, 0, .05, q*.46+.05, 2.06, .075, ivory, 'bd')
                k.box(-.51, 2.03, .05, .51, 2.12, .075, ivory, 'b')
                if turn == 180:
                    k.picture('flat_number', .60, 1.42, .78, 1.54, .056)
    with k.at(-1.03, 0, lz+.03, turn=-82):                  # its leaf, back against the wall of the hall
        k.box(0, .01, -.045, .80, 2.0, 0, (G, rgb(40, 74, 110), SHINY), '')
        k.box(.70, 1.0, 0, .74, 1.04, .05, 'chrome', 'b')
        k.box(.70, 1.0, -.095, .74, 1.04, -.045, 'chrome', 'f')
        k.box(.26, .98, -.05, .54, 1.03, -.044, 'chrome', 'f')
    # ---- the landing and the lift
    lx = x1-1.6
    back = zb+1.62
    tile = ('metro', rgb(206, 196, 150))
    for p, q in ((x0, lx-.84), (lx+.84, x1)):
        k.rect(p, 0, q, h, back-.02, tile)
        k.solid(p, zb, q, back, 0, 2.6, True)
    k.rect(lx-.84, 2.32, lx+.84, h, back-.02, tile)
    lift(k, lx, back, 0, 'floor_14', 'slab_lobby')
    k.lathe([(0, -.10), (.13, -.085), (.17, -.03), (.17, 0)], 16, (G, rgb(232, 244, 230), LIT), (.4, h, lz-.75), ao=.17, cap=False)
    k.lamp(.4, h-.16, lz-.75, tuple(1.1*c for c in TUBE), .12)
    with k.at(-2.6, 0, back-.02):
        k.picture('note_lift', -.2, 1.35, .2, 1.85, .004)
    with k.at(x0+.9, 0, lz-.05, turn=180):
        plain_door(k, 0, (G, rgb(60, 96, 84), SHINY), .84, 2.0, None, 'chrome', panels_=2)

    # ---- the living room
    sofa(k, x0+.50, -3.55, 90, rgb(120, 78, 44))
    armchair(k, -.75, -4.35, 18, rgb(120, 78, 44))
    k.seat('table', -.75, -4.33, 18, 'ActSit', -.02, 1, (-.55, -3.75))
    k.seat('table', x0+.52, -3.2, 90, 'ActSit', -.02, 1, (x0+1.2, -3.2))
    # by the window: his desk, his logbook, the receiver, the telescope beside the balcony door
    dh = table_wood(k, x0+1.25, zf-.52, 1.5, .62, 0, ('oak', rgb(140, 92, 58), SHINY), .74)
    k.lying('logbook', x0+.98, zf-.72, x0+1.42, zf-.40, dh+.012)
    k.box(x0+.97, dh, zf-.73, x0+1.43, dh+.011, zf-.39, ('cloth', rgb(60, 30, 26)), 'd')
    k.box(x0+1.60, dh, zf-.70, x0+1.92, dh+.13, zf-.48, (G, rgb(40, 42, 44)), 'd', bevel=.008)
    k.picture('receiver', x0+1.61, dh+.01, x0+1.91, dh+.12, zf-.4795, flags=LIT)
    k.tube([(x0+1.88, dh+.13, zf-.66), (x0+1.92, dh+.62, zf-.70)], .003, 'chrome', 4)
    k.put('mug', x0+1.50, dh, zf-.40, 40, tint=rgb(220, 214, 200))
    k.put('chair_wheel', x0+1.2, 0, zf-1.12, 4, tint=rgb(140, 96, 62))
    k.drum(x0+1.2, zf-1.12, .18, 0, .5)
    k.seat('serve', x0+1.2, zf-1.10, 0, 'ActSit', .02, 0, (x0+1.2, zf-1.55))
    k.put('telescope', -1.28, 0, zf-.62, 20)
    k.mark('scope', -1.28, 1.26, zf-.62, 0)
    k.drum(-1.28, zf-.62, .24, 0, 1.2)
    k.use('scope', -1.28, 1.3, zf-1.0, .95)
    k.put('spider', x0+.50, dh, zf-.33)
    k.put('spider', x0+.24, .89, zf+.02, 60, scale=.8)
    for x in (big.lo[0]-.10, big.hi[0]+.10):                # curtains with ships on them
        with k.papered('curtain', .9):
            n = 14
            g = np.array([[(x+(i/n-.5)*.34, y, zf-.07-.035*math.sin(i*2.4)) for y in (.62, 2.14)] for i in range(n+1)])
            k.sheet(g, None, two=True)
    k.tube([(big.lo[0]-.35, 2.17, zf-.07), (big.hi[0]+.35, 2.17, zf-.07)], .011, 'gilt', 7)
    # the wall unit with the television
    with k.at(px-.05, 0, -1.55, turn=-90):
        teak = ('oak', rgb(150, 92, 52), SHINY)
        k.box(-.95, 0, 0, .95, .42, .42, teak, 'bd', bevel=.006)
        for x in (-.95, -.30, .32, .95):
            k.box(x-.012, .42, 0, x+.012, 1.86, .30, teak, 'b')
        for y in (.92, 1.36, 1.86):
            k.box(-.95, y-.02, 0, .95, y, .30, teak, 'b')
        k.box(-.26, .42, .04, .28, .86, .44, (G, rgb(34, 32, 32)), 'd', bevel=.02)
        k.box(-.23, .47, .44, .17, .82, .448, (G, rgb(14, 14, 16), SHINY), 'b')
        k.mark('telly', -.03, .645, .4495, 0)
        for i, n in enumerate(('coaster', 'coaster')):
            k.put(n, (-.62, .62)[i], (1.36, .92)[i], .15, 0, tint=None)
        k.put('books1', -.92, .92, .27, scale=.62)
        k.put('books3', .36, 1.36, .27, scale=.66)
        k.put('toby', -.12, 1.36, .15)
        k.put('plate_up', .10, 1.36, .10, tint=rgb(220, 226, 230))
        frame(k, 'stan_crane', 0, 1.10, .26, .19, z=.02, border=.014)
        k.solid(-.95, 0, .95, .44, 0, 1.9)
    # an electric fire that pretends, and the chart over it
    with k.at(-2.6, 0, hz+.05):
        k.box(-.42, 0, 0, .42, .62, .16, ('brick_red', rgb(230, 210, 200)), 'bd')
        k.box(-.48, .62, 0, .48, .66, .22, ('oak', rgb(120, 78, 48), SHINY), 'b', bevel=.008)
        k.box(-.26, .06, .12, .26, .46, .20, (G, rgb(30, 28, 28)), 'b')
        for i in range(12):
            with k.at(-.2+.036*i, .16+.02*(i % 3), .19, i*40, 30):
                k.box(-.03, -.03, -.03, .03, .03, .03, ('coals', rgb(255, 255, 255), LIT), ao=.4)
        for y in (.33, .41):
            k.tube([(-.22, y, .21), (.22, y, .21)], .008, (G, rgb(255, 120, 50), LIT), 7, ao=.6)
        k.lamp(0, .34, .34, (.7, .26, .08), .12)
        k.solid(-.48, 0, .48, .24, 0, .7)
        frame(k, 'chart', 0, 1.42, 1.05, .74, z=.0, border=.02)
        k.put('coaster', -.02, .66, .10)
        with k.at(-1.05, 1.50, .0):                         # a barometer
            with k.at(0, 0, .0, tilt=90):
                k.lathe([(.11, 0), (.115, .012), (.09, .03), (.085, .028)], 24, 'gilt', cap=False)
            k.ngon(rect(0, -.075, .15, .15), .030, (G, rgb(236, 232, 216)))
    for x, y, n in ((x0+.03, 1.5, 'stan_gang'),):
        with k.at(x0, 0, -2.3, turn=90):
            frame(k, n, 0, 1.52, .46, .34)
            frame(k, 'stan_wife', .62, 1.50, .20, .26, mount=(236, 230, 214) and rgb(236, 230, 214))
    # a lamp on a stand, one from the ceiling
    k.tube([(x0+.36, 0, -4.72), (x0+.36, 1.42, -4.72)], .012, 'gilt', 8)
    k.lathe([(.13, 0), (.12, .02), (.02, .03)], 16, 'gilt', (x0+.36, 0, -4.72), cap=False)
    k.lathe([(.19, 1.36), (.11, 1.60)], 18, ('cloth', rgb(236, 190, 130), LIT), (x0+.36, 0, -4.72), ao=.13, cap=False)
    k.lamp(x0+.36, 1.47, -4.72, tuple(.75*c for c in BULB), .06)
    k.put('pendant', -1.6, h, -2.6)
    k.lamp(-1.6, h-.44, -2.6, tuple(1.25*c for c in BULB), .07)
    # low table with the Courier and a tin
    th = table_wood(k, x0+1.62, -3.45, .52, .95, 0, ('oak', rgb(130, 84, 52), SHINY), .42, .045)
    k.put('paper', x0+1.62, th, -3.28, 80)
    k.put('mug', x0+1.52, th, -3.72, 10, tint=rgb(60, 90, 130))
    k.put('ashtray', x0+1.76, th, -3.68, tint=rgb(140, 100, 60))

    # ---- the kitchen
    white = (G, rgb(232, 230, 220), SHINY)
    top = (G, rgb(176, 120, 78), SHINY)
    k.box(x1-.60, 0, hz+.05, x1, .86, -.95, white, 'bd')
    k.box(x1-.63, .86, hz+.05, x1, .90, -.95, top, 'b', bevel=.006)
    for i in range(6):
        z = hz+.10+i*.67
        k.box(x1-.615, .12, z, x1-.60, .80, z+.60, white, 'r', bevel=.008)
        k.box(x1-.64, .66, z+.26, x1-.615, .68, z+.36, 'chrome', 'r')
    k.box(x1-.33, 1.45, hz+.05, x1, 2.05, -2.6, white, 'b', bevel=.006)
    k.box(x1-.50, .90, -2.35, x1-.12, .905, -1.55, 'chrome', 'd')
    k.box(x1-.45, .78, -2.0, x1-.17, .906, -1.62, 'chrome', 'd')
    k.tube([(x1-.12, .90, -1.95), (x1-.12, 1.12, -1.95), (x1-.26, 1.14, -1.95), (x1-.28, 1.08, -1.95)], .012, 'chrome', 8)
    k.put('mug', x1-.42, .906, -2.25, 80, tint=rgb(230, 226, 216))
    k.put('plate', x1-.36, .906, -1.45, tint=rgb(200, 214, 220))
    k.box(x1-.60, 0, -.93, x1-.02, 1.42, -.39, (G, rgb(228, 226, 214), SHINY), 'd', bevel=.02)      # the refrigerator
    with k.at(x1-.60, 0, -.66, turn=-90):
        k.picture('fridge_door', -.24, .55, .24, 1.36, .003)
    k.solid(x1-.63, hz+.05, x1, -.39, 0, .92)
    k.put('tube_light', (px+x1)/2, h, -2.7, 90)
    for q in (-.35, .35):
        k.lamp((px+x1)/2, h-.12, -2.7+q, tuple(1.0*c for c in TUBE), .10)
    k.box(x1-.58, .905, -4.0, x1-.06, .925, -3.45, IRON, 'd')                                      # hob, kettle, one pan
    for a, b in ((-.44, -3.87), (-.20, -3.87), (-.44, -3.58), (-.20, -3.58)):
        k.lathe([(.065, .925), (.07, .932), (.04, .934)], 12, 'steel', (x1+a, 0, b), cap=False)
    k.lathe([(.085, .935), (.10, .98), (.09, 1.06), (.04, 1.09), (.012, 1.12)], 14, 'chrome', (x1-.44, 0, -3.58))
    k.tube([(x1-.36, .99, -3.58), (x1-.28, 1.06, -3.58)], .013, 'chrome', 7)
    k.tube([(x1-.52, 1.06, -3.58), (x1-.44, 1.17, -3.58), (x1-.36, 1.06, -3.58)], .008, EBONY_, 6)
    k.lathe([(.075, .935), (.08, .99), (.076, .99)], 14, (G, rgb(170, 50, 40), SHINY), (x1-.20, 0, -3.87), cap=False)
    k.box(x1-.40, .90, -5.02, x1-.08, 1.08, -4.72, (G, rgb(226, 206, 150), SHINY), 'd', bevel=.02)            # bread bin
    k.box(x1-.36, .90, -4.60, x1-.16, 1.08, -4.32, 'chrome', 'd', bevel=.02)                        # toaster
    for i, c in enumerate(((170, 50, 40), (60, 90, 130), (226, 206, 150))):
        k.lathe([(.05-.005*i, .90), (.05-.005*i, 1.04-.02*i), (.045-.005*i, 1.05-.02*i), (0, 1.06-.02*i)], 14, (G, rgb(*c), SHINY), (x1-.12, 0, -2.95+i*.13))
    for i in range(3):                                      # handles of the wall cupboards, and their doors
        z = hz+.05+i*.84
        k.box(x1-.345, 1.47, z+.02, x1-.33, 2.03, min(z+.82, -2.62), white, 'r', bevel=.006)
        k.box(x1-.365, 1.52, z+.70, x1-.345, 1.64, z+.72, 'chrome', '')
    kx = px+.05
    kt = table_wood(k, kx+.40, -3.1, .72, 1.02, 0, (G, rgb(196, 206, 200), SHINY), .74, .045)
    k.put('chair_plain', kx+.42, 0, -2.22, 176, tint=rgb(206, 196, 170))
    k.put('chair_plain', kx+.42, 0, -3.98, 4, tint=rgb(206, 196, 170))
    k.solid(kx, -4.15, kx+.70, -2.05, 0, .8)
    k.put('plate', kx+.44, kt, -2.85, tint=rgb(220, 214, 196))
    k.put('mug', kx+.24, kt, -2.72, 30, tint=rgb(176, 60, 44))
    k.put('sauce', kx+.16, kt, -3.10)
    k.put('cruet', kx+.18, kt, -3.24)
    k.put('paper', kx+.42, kt, -3.42, 96)
    with k.at(px+.05, 0, -3.1, turn=90):
        k.picture('stan_calendar', -.46, 1.30, -.14, 1.76, .004)
        frame(k, 'stan_tide', .34, 1.52, .46, .34, border=.012)
    k.use('stan', x0+1.2, 1.1, zf-1.10, 11.4)
    k.mark('keeper_oldman', 0, 0, 0)
    k.seat('serve', .62, .78, 0, 'ActStand', way=(-.42, .35), y=-.012)
    k.seat('serve', -.75, -4.33, 18, 'ActSitRead', -.02, way=(-.55, -3.75))
    # a mat, slippers, a coat in the hall
    k.lying('mat_14', -1.0, lz+.10, -.25, lz+.52, .012)
    with k.at(.6, 0, hz-.05, turn=180):
        k.box(-.4, 1.62, 0, .4, 1.70, .02, ('oak', rgb(120, 78, 48), SHINY), 'b')
        for i in (-.25, .05, .28):
            k.tube([(i, 1.66, .02), (i, 1.65, .07), (i, 1.69, .085)], .006, 'gilt', 5)
        k.put('coat', -.25, 1.66, .07, tint=rgb(60, 66, 84))
        k.put('coat', .05, 1.66, .07, tint=rgb(120, 96, 60))
    k.boundary([(-.80, -.04)])
    k.tread((0, 0, .0), (0, 0, zb-.2), w/2)
    k.marks.update(eye=(0, 1.5, -d/2), name='The Flat', height=h, high=True)


def sofa(k, x, z, turn, colour):
    c = ('cloth', colour)
    with k.at(x, 0, z, turn=turn):
        k.box(-.95, .10, -.42, .95, .30, .40, c, 'd', bevel=.02)
        for q in (-1, 0, 1):
            k.box(q*.56-.27, .30, -.28, q*.56+.27, .44, .42, c, 'd', bevel=.04)
            k.box(q*.56-.27, .40, -.42, q*.56+.27, .86, -.22, c, 'd', bevel=.05)
        for q in (-1, 1):
            k.box(q*.93-.10, .10, -.42, q*.93+.10, .60, .40, c, 'd', bevel=.05)
        k.box(-.5, .87, -.40, .5, .875, -.20, ('stucco', rgb(236, 230, 214)), 'd')     # crochet
        k.solid(-1.03, -.42, 1.03, .42, 0, .8)


def armchair(k, x, z, turn, colour):
    c = ('cloth', colour)
    with k.at(x, 0, z, turn=turn):
        k.box(-.40, .10, -.38, .40, .30, .36, c, 'd', bevel=.02)
        k.box(-.28, .30, -.26, .28, .44, .38, c, 'd', bevel=.04)
        k.box(-.30, .40, -.40, .30, .96, -.22, c, 'd', bevel=.05)
        for q in (-1, 1):
            k.box(q*.38-.09, .10, -.38, q*.38+.09, .60, .36, c, 'd', bevel=.05)
        k.solid(-.47, -.40, .47, .38, 0, .9)


ALWAYS_OPEN = [(0, 28)]*7
PLACES = {'slab_lobby': dict(build=slab_lobby, site=lobby_site, size=(6.4, 7.0, 2.9), kind='works', hours=ALWAYS_OPEN),
          'slab_flat': dict(build=slab_flat, site=flat_site, size=(9.6, 9.6, 2.7), kind='home', hours=ALWAYS_OPEN, spare=('telescope_tube',))}
assert GLASS and dyed and shelf
