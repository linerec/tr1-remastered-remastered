"""Meridian Quay. The low bell, the paint gang and the new floors of the Wedge."""
from joy_station import *
from pack import MESH, VERTEX
from toykit import SKIRT


def separate(w, row):
    # The frame, its plinths, finials, stair and tank are already good.
    # Only the three nested brown cylinders and their crown go.
    sec = w.k.sec
    meshes = np.frombuffer(sec[b'MESH'], MESH).copy()
    m = meshes[row['mesh']]
    vertex = np.frombuffer(sec[b'VERT'], VERTEX)[m['base']:]
    ix = np.frombuffer(sec[b'INDX'], '<u4').copy()
    done = {}
    for j, (start, size) in enumerate(zip(m['first'], m['count'])):
        if not size:
            continue
        if start not in done:
            t = ix[start:start+size].reshape(-1, 3)
            p = vertex[t]['p'].astype(float)*(m['scale']/M)
            r = np.hypot(p[:, :, 0], p[:, :, 2])
            bell = (r.max(1) < 16.53) & (p[:, :, 1].max(1) < 14.1)
            # Leave an opening in the lower lattice for the loading stage.
            angle = np.arctan2(-p[:, :, 2].mean(1), p[:, :, 0].mean(1))
            gate = ((r.min(1) > 16.65) & (r.max(1) < 17.2) & (np.ptp(p[:, :, 1], axis=1) > 7)
                    & (p[:, :, 1].max(1) < 9.3) & (angle > radians(35)) & (angle < radians(55)))
            keep = t[~(bell | gate)].ravel()
            ix[start:start+len(keep)] = keep
            done[start] = len(keep)
        m['count'][j] = done[start]
    sec[b'MESH'], sec[b'INDX'] = meshes.tobytes(), ix.tobytes()
    # Shrink the old 39 m wide stopping volume to the bottom of the bell.
    pr = np.frombuffer(sec[b'PRSM'], holds.PRISM).copy()
    ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1, 2).copy()
    centre = row['p'][[0, 2]]
    for i in np.where(pr['count'] == 16)[0]:
        first = pr['first'][i]
        poly = ring[first:first+16]
        if np.linalg.norm(poly.mean(0)-centre) < 10 and abs(pr['high'][i]-row['p'][1]-10.8*M) < 50:
            poly[:] = centre+(poly-centre)*(15.98/19.5)
            pr['high'][i] = row['p'][1]+4.96*M
    sec[b'PRSM'], sec[b'RING'] = pr.tobytes(), ring.tobytes()


def lid(angle):
    m = model(angle)
    coat = ('metal', rgb(129, 106, 87))
    m.lathe([(15.96, -30.2), (15.96, -.22), (16.09, -.18), (16.09, -.03),
             (15.99, 0), (.14, 0)], 72, coat)
    for y in (-24, -18, -12, -6, -.32):
        m.lathe([(16, y-.17), (16.1, y-.12), (16.1, y), (16, y+.04)], 64, 'rust', cap=False)
    for r in (3.7, 7.8, 12.1, 15.65):
        m.lathe([(r-.05, .012), (r+.05, .012)], 64, 'rust', cap=False)
    for i in range(32):
        with m.at(turn=i*11.25):
            m.box(-.024, .001, 1.1, .024, .016, 15.98, 'rust')
            m.box(-.055, -30, 15.94, .055, -.28, 16.03, 'rust')
            for j in (4, 8, 12, 15):
                m.lathe([(.034, .013), (.031, .034)], 5, 'steel', (0, 0, j))
    m.lathe([(1.24, 0), (1.24, .14), (1.18, .16)], 24, 'steel')
    for x, z, r in ((-6, 4, 1.6), (5, -2, 1.25), (5.9, -1, .45), (3, 9, 2.1),
                    (-6.8, 4.8, .53), (3.92, 9.52, .85), (-9, -4.1, 1.43)):
        with m.at(x, .009, z, turn=x*13, scale=(1, 1, .49)):
            m.lathe([(r, -.006), (r, 0)], 19, 'glass')
    chalk = ('gloss', rgb(207, 195, 166))
    with m.at(10.5, .025, 2.5, turn=-58):
        for i, j in enumerate((0, 1, 2, 2, 3, 4, 4, 5)):
            x = {2: -.3, 3: .3, 5: -.3, 6: .3}.get(i, 0)
            with m.at(x, 0, .6*j, turn=1.6*sin(i*4)):
                m.line([(-.3, 0, 0), (.3, 0, 0), (.3, 0, .6), (-.3, 0, .6), (-.3, 0, 0)],
                       .028, chalk, .004)
                with m.at(0, .003, .16, tilt=-90):
                    m.letters(str(i+1), 0, 0, 0, .27, chalk, deep=.002)
        m.lathe([(.067, .007), (.052, .041)], 8, 'granite', (.25, 0, 2.36))
    for i in range(15):
        with m.at(15.36-.56*i, .023, 1.6+.18*i+.1*(-1)**i, turn=-69+9*(-1)**i):
            for z, length in ((-.082, .078), (.055, .162)):
                m.box(-.054, 0, z-length/2, .054, .003, z+length/2, ('metal', rgb(72, 61, 51)))
    # A deckchair, a vacuum flask and three expectant birds.
    with m.at(6, 0, 5, turn=-48):
        for j in (-.31, .31):
            m.bars([(j, 0, -.48), (j, 0, .46)], [(j, .59, .46), (j, 1.05, -.48)], .049, 'wood', caps=True)
        for i in range(8):
            x = -.32+i*.08
            m.line([(x, 1.02, -.45), (x, .38, .08), (x, .58, .45)], .081, red if i%2 else canvas, .025)
        m.lathe([(.076, 0), (.076, .31), (.06, .34)], 10, red, (.55, 0, .2))
        m.lathe([(.064, .34), (.064, .41)], 10, 'chrome', (.55, 0, .2))
    for x, z in [(7, 4), (7.4, 4.6), (6.6, 4.3)]:
        with m.at(x, 0, z, turn=160*x):
            m.lathe([(.04, 0), (.12, .12), (.05, .22)], 8, 'steel')
            m.lathe([(.055, .15), (.07, .26), (.024, .3)], 8, blue, (0, 0, .082))
            m.bars((0, .25, .14), (0, .23, .2), .026, ochre)
            m.bars((0, .12, -.06), (0, .17, -.24), .094, 'soot', .025)
    return m


def governor(s):
    m, k = s.m, s.k
    # Open front to the street. A bypass pipe, gauge and cast wheel.
    s.deck(21, -7, 25, -3.6, 2.97, .17, 'steel')
    for x in (21.2, 24.8):
        for z in (-6.8, -3.8):
            s.post(x, z, 2.82, .13, blue)
    s.deck(21.12, -6.92, 21.28, -3.72, 2.81, 2.96, blue)
    m.box(24.84, 2.25, -6.94, 24.96, 2.83, -3.68, blue)
    with m.at(24.98, 2.49, -5.3, turn=90, scale=(-1, 1, 1)):
        m.letters('GAS B', 0, 0, 0, .29, cream, deep=.023)
    m.tube([(19.9, .9, -5.3), (21.8, .9, -5.3), (21.8, 1.1, -5.3),
            (21.8, 1.1, -6.5), (21.8, -.1, -6.5)], .13, 'rust', 10)
    m.lathe([(.22, .84), (.22, 1.24), (.1, 1.37)], 12, blue, (21.8, 0, -5.3))
    with m.at(22.1, 1.6, -5.3, roll=-90):
        m.lathe([(.16, -.18), (.16, 0)], 16, 'steel')
        m.lathe([(.13, 0), (.13, .01)], 16, cream)
        m.bars((0, .015, 0), (.075, .015, .04), .014, 'soot')
    y = s.ground(23, -5.3)
    hand = s(22.36, 1.08, -5.3)
    k.switch(hand, s(23, y, -5.3), link='st_bell', look=3, flags=SOUND, name='st_governor', use=[])
    wheel = model(s.angle)
    wheel.tube([(0, .31*cos(a), .31*sin(a)) for a in np.linspace(0, 2*pi, 25)], .034, red)
    for i in range(5):
        wheel.bars((0, 0, 0), (0, .31*cos(i*2*pi/5), .31*sin(i*2*pi/5)), .034, red)
    wheel.bars((-.5, 0, 0), (.06, 0, 0), .09, 'steel', caps=True)
    s.w.put('wheel', hand, wheel, moving=True)
    s.ladder(23, -7.13, 2.97, (0, -1))
    for j in (-4.35, -4):
        m.lathe([(.14, y), (.14, y+.29)], 10, cream, (22, 0, j))
        m.lathe([(.15, y+.28), (.15, y+.31)], 10, blue, (22, 0, j))


def gasworks(w):
    k = w.k
    row = w.find('gasholder_b.0.0', 358, 351)
    separate(w, row)
    s = Site(w, row['p'], 32)
    m = s.m
    low, high = s(0, 5, 0), s(0, 30, 0)
    k.lift([(*low, 0), (*high, 90)], width=16, length=16, rail=0, dwell=0,
           flags=SOUND | CALLED | SKIRT, byday=(13, 18, 20), radius=16, name='st_bell', use=[])
    w.put('bell', low, lid(s.angle), moving=True, far=400)
    governor(s)
    # Steel spiral follows the original 59 sections and its handrail.
    yaw = int(row['yaw'])*2*pi/65536-radians(32)
    def radial(a, y, r):
        return s(r*cos(a), y, r*sin(a))
    q = [radial(yaw-t, t*30/5.6+.06, 19) for t in np.linspace(0, 5.6, 60)]
    for a, b in zip(q, q[1:]):
        w.strip(a, b, .91)
    k.chute([radial(yaw-t, t*30/5.6+1.05, 19.4) for t in np.linspace(5.6, .26, 57)],
            .18, speed=10, end=4, stand=True, flags=WET, name='st_corkscrew', use=[])
    for i in range(48):
        a, b = [radial(yaw+j*pi/24, 1.5, 19.95) for j in (i, i+1)]
        w.wall(a, b, .5, 1.58, 9)
    for i in range(20):
        a = yaw+i*pi/10
        w.wall(radial(a, 30, 16.93), radial(a, 30, 18.18), .24, 30)
        p, q = [radial(t, 30.08, 18.42) for t in (a, a+pi/10)]
        m.bars((p-s.o)@s.r.T/M-Y*.06, (q-s.o)@s.r.T/M-Y*.06, .51, 'steel', .12)
        m.bars((18*cos(a), 29.7, 18*sin(a)), (18.48*cos(a), 30, 18.48*sin(a)), .16, 'rust')
        w.strip(p, q, .51)
        w.hold(p, q, room=.51)
    s.deck(16.34, -2.9, 20.9, 1.42, 30.08)
    s.deck(16.32, -2.8, 20.4, -.7, 5)
    s.ladder(20.55, -1.85, 5, (1, 0))
    s.ladder(20.31, 1.57, 30.08, (0, 1))
    s.lift('st_painter', 21.94, -.64, .37, 30.08, 12, width=.81, length=.87)
    s.deck(20.9, .27, 22.82, 1.42, 30.08)
    # A latch on the crown lets the gang lower the missing service bridge.
    s.deck(21, -6.8, 24.1, -5, 30.08)
    for x in (21.2, 23.9):
        s.post(x, -6.6, 30, .16, blue, 2.97)
        m.bars((x, 27, -6.6), (x, 30, -5.1), .1, 'steel')
    s.ladder(24.22, -5.55, 30.08, (1, 0), 2.97)
    k.switch(s(19.9, 31.2, -2.32), s(19.35, 30.08, -2.3), 'st_drawbridge',
             flags=KEPT | SOUND, stays=True, name='st_latch')
    k.way(s(22.9, 30.09, -5), s(20.15, 30.09, -2.85), name='st_drawbridge')
    s.wire((22.56, 32.3, .34), (53.86, 24.45, -.18))
    # Second strand takes the boots, clear of the hand wire. Both bolt to the same landings.
    p, q = np.array([22.55, 30.15, 1.14]), np.array([53.78, 22.24, .62])
    m.tube([p, q], .049, 'steel', 8)
    k.chute([s(*p), s(*q)], .17, stand=True, end=3.2, name='st_haul', flags=SOUND, use=[])
    s.save('guides', 320)
    return s
