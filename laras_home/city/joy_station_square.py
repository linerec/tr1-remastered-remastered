"""Exchange Square on moving day and the two stage doors."""
from joy_station import *


def removals(s):
    m, w, k = s.m, s.w, s.k
    y = s.ground(3, 20.5)
    # A high box van with the shutters rolled up and a pair of backed doors.
    s.deck(.6, 19.43, 6.17, 21.57, y+.87, .26, 'steel')
    s.deck(.6, 19.43, 6.17, 21.57, y+3.31, .12, cream)
    s.deck(.6, 19.43, .73, 21.57, y+3.21, 2.34, cream)
    for z in (19.43, 21.5):
        s.deck(.6, z, 6.17, z+.074, y+3.21, 2.34, cream)
        m.box(.58, y+1.04, z-.024, 6.18, y+1.42, z+.1, blue)
    with m.at(3.35, y+1.9, 19.39, turn=180, scale=(-1, 1, 1)):
        m.letters('REMOVALS', 0, 0, 0, .51, blue, deep=.03)
    s.deck(-1.36, 19.48, .57, 21.52, y+2.54, 1.97, blue)
    m.box(-1.4, y+1.58, 19.46, .41, y+2.33, 21.54, 'carglass')
    m.box(-1.52, y+.53, 19.35, -1.34, y+.71, 21.65, 'rubber')
    for j in (-1, 1):
        z = 20.5+j*.87
        m.box(-1.45, y+1.05, z-.125, -1.37, y+1.26, z+.125, cream)
        m.box(6.18, y+.66, z-.11, 6.23, y+.86, z+.11, red)
        for x in (-.47, 4.94):
            with m.at(x, s.ground(x, z)+.42, z, tilt=90):
                m.lathe([(.42, -.24), (.42, .24)], 14, 'rubber')
                m.lathe([(.21, -.25), (.21, .25)], 12, 'steel')
                m.lathe([(.08, -.27), (.08, .27)], 8, blue)
    a, b = s(6.17, y+.88, 20.5), s(9.67, s.ground(9.67, 20.5)+.09, 20.5)
    k.chute([a, b], .72, speed=5, stand=True, name='st_tailboard', use=[])
    u, v = (a-s.o)/M, (b-s.o)/M
    w.strip(a, b, 1.44)
    for i in range(12):
        h = u+(v-u)*(i+.5)/12-.044*Y
        m.bars(h-.72*Z, h+.72*Z, .286, ('boards', rgb(121, 107, 89)), .086)
    for j in (-.72, .72):
        m.bars(u+j*Z, v+j*Z, .061, red, .16)
    for i, (x, z) in enumerate(((11, 20.5), (9, 23.6))):
        y = s.ground(x, z)
        k.spring(rect(s(x, y+.29, z), 2.15, 1.57), style='mattress', throw=2.6, high=4.34,
                 name='st_feathers'+str(i))
    # Piano in a web sling. Leave a board to stand on above the closed lid.
    a, b = s(8.9, 3.36, 27.06), s(8.9, 18.36, 27.06)
    k.lift([(*a, 0), (*b, 9)], width=1.14, length=.67, rail=0, name='st_upright', use=[], dwell=4)
    p = model()
    p.box(-1.14, -.1, -.67, 1.14, 0, .67, ('boards', rgb(113, 101, 85)))
    p.box(-.91, -1.43, -.21, .91, -.11, .34, 'wood')
    p.box(-.94, -.75, -.59, .94, -.65, .34, 'wood')
    p.box(-.83, -.65, -.57, .83, -.58, -.35, cream)
    for i in range(35):
        if i%7 not in (2, 6):
            x = -.81+i*.047
            p.box(x, -.58, -.49, x+.026, -.543, -.35, 'soot')
    for x in (-.74, .74):
        p.box(x-.04, -1.45, -.54, x+.04, -.75, -.46, 'wood')
        p.line([(x, .12, -.61), (x, -1.49, -.61), (x, -1.49, .44), (x, .12, .44)], .082, red, .035)
    w.put('upright', a, p, moving=True)
    for x in (7.92, 9.88):
        s.post(x, 27.5, 21, .126, blue)
        m.bars((x, 20.82, 27.52), (x, 20.82, 26.12), .16, 'steel')
        m.tube([(x, 1.47, 26.5), (x, 20.88, 26.5)], .027, 'steel')
        m.bars((x, 18.9, 27.52), (x, 20.73, 26.17), .088, blue)
    m.bars((7.84, 20.77, 27.5), (9.96, 20.77, 27.5), .17, 'steel')
    s.lift('st_glassmen', 4.3, 28.82, 1.76, 29.56, 14, called=True, width=1.29, length=.72)
    k.switch(s(2.61, 2.6, 28.56), s(2.61, s.ground(2.61, 28), 28), 'st_glassmen',
             look=1, flags=SOUND, name='st_rope')
    m.tube([(2.61, 2.63, 28.56), (2.61, 31.97, 28.82), (5.78, 31.97, 28.82)], .025, 'wood')
    for x in (2.84, 5.67):
        m.bars((x, 31.93, 28.82), (x, 31.93, 32.5), .134, blue)
        m.bars((x, 29.32, 32.5), (x, 31.93, 32.5), .138, blue)
    c = s(.27, s.ground(.27, 29.8)+.15, 29.8)
    k.spin(c, c+1.43*M*X, speed=23, leaves=3, fling=4.4, name='st_policy')
    y = c[1]/M
    m.lathe([(1.59, y+2.17), (1.59, y+2.43)], 24, blue, (.27, 0, 29.8))
    for x in (-1.23, 1.77):
        s.post(x, 29.8, y+2.24, .11, 'chrome')


def square(w):
    s = Site(w, [266*1024, 0, 339*1024])
    removals(s)
    for i, (u, v) in enumerate(((274.69, 338.83), (257.31, 343.17))):
        c = w.find('fountain', u, v)['p'].astype(float)
        rim = [c+np.array([2135*cos(a), 420, 2135*sin(a)]) for a in np.linspace(0, 2*pi, 41)]
        for a, b in zip(rim, rim[1:]):
            w.hold(a, b, room=.44, flags=1)
        for j in (0, 20):
            s.k.chute(rim[j:j+21], .221, speed=5.2, stand=True, flags=WET,
                      name='st_basin'+str(2*i+j//20), use=[])
    row = w.find('column', 266, 341)
    c = Site(w, row['p'], 20)
    for j, x in enumerate((-2.11, 2.11)):
        a, b = (x, 1.93, -2.2), (x, 1.08, -3.57)
        c.m.tube([a, b], .053, 'chrome', 8)
        c.m.bars([(x, .96, -2.2), (x, -.05, -3.57)], [a, b], .059, blue)
        s.k.chute([c(*a), c(*b)], .17, stand=True, name='st_plinth'+str(j), use=[])
    c.save('plinth')
    s.save('square')
    return s


def backcloth(m):
    # Three painted flats. One moon above the chimneys of a sleeping town.
    sky = ('fabric', rgb(55, 86, 120))
    light = ('fabric', rgb(224, 175, 90))
    near = ('fabric', rgb(34, 45, 62))
    for y in (.54, 3.06):
        m.bars((-14.46, y, 21.61), (-14.46, y, 28.49), .086, 'wood')
    for i in range(3):
        with m.at(-14.52, .42, 22.89+2*i, turn=-90):
            m.box(-.945, 0, -.036, .945, 2.79, .036, sky)
            if i == 1:
                with m.at(.25, 2.12, .041, tilt=90):
                    m.lathe([(.346, 0), (.346, .005)], 24, light)
            for j in range(5):
                x = -.76+j*.38
                h = .75+.47*sin(i+j*3)+.17*j
                m.box(x-.183, 0, .049, x+.183, h, .058, near)
                m.box(x-.1, h, .05, x-.03, h+.28, .059, near)
                m.quads([[(x-.19, h, .06), (x+.19, h, .06),
                          (x+.026, h+.2, .06), (x-.026, h+.2, .06)]], red, two=True)
                for a in (-.09, .09):
                    m.box(x+a-.036, h-.22, .059, x+a+.036, h-.084, .068, light)
            for j in range(5):
                x, y = -.78+j*.37, 2.56-.23*(j%2)
                m.box(x, y, .047, x+.043, y+.042, .054, cream)
            m.box(-.94, .024, .069, .94, .19, .08, blue)
            for x in (-.92, .92):
                m.box(x-.025, -.02, -.067, x+.025, 2.81, .072, 'wood')


def trampoline(w, a):
    w.k.spring(rect(a, 4.2, 3.24), throw=3.4, high=5.6, give=.43, name='st_matinee', use=[])
    m = model()
    for turn, x, z, n in ((0, 2.1, 1.62, 32), (90, 1.62, 2.1, 24)):
        with m.at(turn=turn):
            for j in (-1, 1):
                m.bars((-x, -.04, z*j), (x, -.04, z*j), .087, red, caps=True)
                m.bars((.14-x, 0, (z-.14)*j), (x-.14, 0, (z-.14)*j), .056, canvas)
            for i, u in enumerate(np.linspace(.14-x, x-.14, n+1)):
                m.bars((u, 0, .14-z), (u, 0, z-.14), .025, blue if i%5 else canvas, .02)
                for j in (-1, 1):
                    m.bars((u, 0, (z-.14)*j), (u+.061*(-1)**i, -.02, z*j), .024, canvas)
    w.k.canvas.add(len(w.k.models))
    w.put('lace', a, m, moving=True)


def stages(w):
    row = w.find('theatre.0.0', 239, 347)
    s = Site(w, row['p'], 84.5)
    m, k = s.m, s.k
    s.ladder(-8.19, 20.71, 25.14, (0, 1))
    s.deck(-9.2, 19.9, -6.9, 20.64, 25.14)
    s.lift('st_fly', -4.2, 22.35, s.ground(-4.2, 22.35)+.23, 25.17, 11)
    s.deck(-5.22, 19.98, -3.1, 21.15, 25.17)
    for x in (-5.12, -3.28):
        m.bars((x, 27.75, 22.35), (x, 25.07, 19.6), .16, blue)
    y = s.ground(-9, 26.63)
    a = s(-9, y+.82, 26.63)
    trampoline(w, a)
    for x in (-1.98, 1.98):
        for z in (-1.49, 1.49):
            p = a+M*(x*X+z*Z)
            j = (p-s.o)@s.r.T/M
            s.post(j[0], j[2], j[1], .067, red)
    s.deck(-14.54, 21.47, -12.31, 28.58, 4.36)
    for z in (21.6, 25, 28.49):
        for x in (-14.46, -12.43):
            s.post(x, z, 5.42, .073)
            m.bars((x, 1.2, z), (x, 4.26, z-2.8 if z>22 else z+2.8), .057, 'steel')
    s.ladder(-13.4, 28.73, 4.36, (0, 1))
    backcloth(m)
    m.bars((-12.43, 5.3, 28.49), (-12.43, 5.3, 21.61), .069, blue)
    k.chute([s(-12.43, 5.3, 28.49), s(-12.43, 5.3, 21.61)], .14,
            stand=True, name='st_bill', use=[])
    # A tiny proscenium with one stool and a pair of abandoned red shoes.
    m.box(-14.31, y, 25.53, -13.86, y+.42, 25.95, 'wood')
    for j in (-1, 1):
        with m.at(-14.12, y+.42, 25.74+j*.084, turn=12*j):
            m.box(-.12, 0, -.048, .14, .067, .048, red, bevel=.03)
            m.box(-.11, .065, -.047, .016, .14, .047, red)
    s.save('stage')
    c = Site(w, w.find('cinema.0.0', 210, 178)['p'], 2)
    c.ladder(10.4, -2.69, 5.48, (0, -1))
    c.deck(6.38, -2.53, 11.1, -.15, 5.46, .07, 'felt')
    c.ladder(7.61, -1.99, 14.8, (0, -1), 5.46)
    for j in (-1, 1):
        x = 7.6+j*1.03
        n = j*c.r[0, [0, 2]]
        c.deck(x-.41, -.83, x+.41, 3.41, 14.83, .14, 'steel')
        for z in (-.62, 3.1):
            for top in (14.83, 35.09):
                if top > 15 and z < 0:
                    continue
                c.m.bars((x-j*.35, top-1, z), (x+j*.35, top-.12, z), .085, blue)
        for i in range(9):
            y = 32.6-i*2.12+1.61
            a, b = c(x, y, 2.05), c(x, y, 3.16)
            c.m.bars((x, y-.04, 2.05), (x, y-.04, 3.16), .12, 'chrome', .07)
            w.hold(a, b, holds.LEDGE, n, flags=18, room=0)
        c.ladder(x, 3.55, 35.09, (j, 0), 14.83)
        c.deck(x-.4, 1.67, x+.4, 3.96, 35.09, .13, 'steel')
    c.save('letters')
    return s, c
