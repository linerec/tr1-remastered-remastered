"""Two flows at Central. Sacks go over the train, water comes off the shed."""
from joy_station import *


def barrow():
    m = model()
    m.box(-1.14, .34, -.55, 1.14, .46, .55, 'boards')
    for j in (-1, 1):
        m.box(-1.17, .32, .49*j-.04, 1.17, .48, .49*j+.04, red)
        for x in (-.79, .79):
            with m.at(x, .19, .48*j, tilt=90):
                m.lathe([(.19, -.06), (.19, .06)], 10, 'rubber')
                m.lathe([(.08, -.08), (.08, .08)], 8, 'steel')
        m.bars((1.06, .41, .44*j), (1.06, 1.02, .44*j), .044, red)
    m.bars((1.06, 1.02, -.44), (1.06, 1.02, .44), .044, red)
    for j in range(3):
        with m.at((j-1)*.67, .46, 0, turn=j*3):
            m.box(-.29, 0, -.42, .29, .43, .42, ('wood', blue, red)[j], bevel=.04)
            for z in (-.26, .26):
                m.box(-.3, .12, z, .3, .442, z+.043, canvas)
            m.box(.04, .434, -.16, .21, .448, .08, cream)
    return m


def parcels(s):
    k, m, w = s.k, s.m, s.w
    # Clear of the stock and the signs by the buffers. Only the platforms carry posts.
    run = np.array([[-30, 7.02, -7], [-24, 9.3, -7], [-16, 11.84, -7],
                    [-15, 11.84, -6], [-15, 11.84, 19], [-14, 11.84, 20],
                    [-5, 7.18, 20]])
    for a, b in zip(run, run[1:]):
        side = unit(np.cross(Y, b-a))
        m.bars(a-Y*.05, b-Y*.05, 1.32, 'rubber', .1, caps=True)
        for j in (-1, 1):
            edge = j*.65*side
            m.bars(a+edge, b+edge, .065, red, .24, caps=True)
        v = np.linspace(a, b, 2+int(np.linalg.norm(b-a)*2))
        m.bars(v-.61*side, v+.61*side, .04, 'steel', .03)
    for x, y, z in [(-29, 7.4, -7), (-24, 9.3, -7), (-16, 11.84, -7),
                    (-15, 11.84, 5), (-15, 11.84, 18), (-10, 9.77, 20)]:
        s.post(x, z, y-.09, .16, blue, 6.62)
        m.bars((x, y-.19, z-.69), (x, y-.19, z+.69), .12, blue, caps=True)
    k.belt([s(*v) for v in run], half=.66, speed=3.8, name='st_nightmail', use=[])
    s.deck(-31.3, -9.3, -28.6, -7.76, 7.48, .84, blue)
    for x in (-30.7, -29.9, -29.1):
        m.lathe([(.34, 7.48), (.36, 7.91), (.105, 8.23), (.16, 8.32)], 9, canvas, (x, 0, -8.53))
        m.lathe([(.149, 8.17), (.11, 8.23)], 9, red, (x, 0, -8.53))
    m.box(-31.5, 6.62, -9.52, -28.4, 9.18, -9.33, red)
    with m.at(-29.95, 8.47, -9.3, scale=(-1, 1, 1)):
        m.letters('PARCELS', 0, 0, 0, .39, cream, deep=.044)
    w.wall(s(-31.5, 9.18, -9.42), s(-28.4, 9.18, -9.42), .19, 2.56)
    # Flush turntable for the little vans between platforms.
    # The middle platform ends at x=-27. Carry the existing bench on
    # the filled-in bay and keep the rotating disc south of the bench.
    s.deck(-35, 2.39, -27.01, 9.61, 6.62, 1.22, 'yorkstone')
    c = s(-30.9, 6.78, .14)
    k.spin(c, c+2.37*M*X, speed=29, fling=5.2, inertia=1.35, name='st_parcelturn', use=[])
    disk = model(4)
    disk.lathe([(2.37, -.16), (2.37, 0)], 36, 'steel')
    for j in range(-4, 5):
        z = j*.48
        dx = (2.36**2-(abs(z)+.22)**2)**.5
        disk.box(-dx, -.02, z-.22, dx, .016, z+.22, 'boards')
    for z in (-.55, .55):
        disk.bars((-2.29, .035, z), (2.29, .035, z), .067, 'steel')
    disk.lathe([(.12, 0), (.084, .89)], 10, red)
    w.put('turn', c, disk, moving=True)
    for x, z in ((-32, 15.2), (-23, -9.9), (-2, 23.3), (6, 18), (5, -6.4), (29, 8)):
        w.put('cart', s(x, 6.64, z), barrow() if 'cart' not in w.library else None, 4)
        w.wall(s(x-1.13, 7.53, z), s(x+1.13, 7.53, z), 1.08, .56, 10)
    c = s(-4.42, 6.61, 20)
    k.soft(c-M*np.array([.85, 0, .91]), c+M*np.array([.85, .49, .91]),
           stuff=2, name='st_sacks')
    # Forgotten allowance of umbrellas, sorted by handle.
    for i in range(6):
        with m.at(-33.7+.33*i, 6.62, 22.8, roll=4*(-1)**i):
            m.lathe([(.02, .07), (.126, .62), (.034, .74)], 8, (red, blue, 'soot')[i%3])
            m.tube([(0, .66, 0), (0, .89, 0), (.07, .96, 0), (.14, .9, 0), (.14, .85, 0)], .019, 'wood')
    m.box(-33.95, 6.63, 22.55, -31.65, 7, 23.05, blue)


def bridge(s):
    k, m, w = s.k, s.m, s.w
    # Match all six existing iron handrails and the boards between them.
    w.wall(s(21, 11.72, -9), s(21, 11.72, 22), 3, .2, 10)
    for i, z in enumerate((-8, 6, 20.8)):
        # Follow the noses of the thirty existing treads. Separate vertical
        # walls catch a walking cylinder before its foot reaches each step.
        w.strip(s(10, 6.62, z), s(19.4, 11.72, z), 2.2)
        w.strip(s(19.4, 11.72, z), s(19.54, 11.72, z), 2.2)
        for j in (-1, 1):
            k.chute([s(19.4, 12.77, z+j*1.1), s(10, 7.67, z+j*1.1)], .17, stand=True,
                    speed=7.9, end=4.3, name='st_banister'+str(i*2+(j+1)//2), flags=WET, use=[])
    for x in (19.5, 22.5):
        w.hold(s(x, 12.97, -9), s(x, 12.97, 22), room=.15)
    # The old lattice crosses the head of each flight. Provide a narrow
    # service step and a tread across its top to meet the two banisters.
    for z in (-8, 6, 20.8):
        s.deck(19.96, z-.86, 20.44, z+.86, 12.12, .4)
        s.deck(19.66, z-.86, 19.96, z+.86, 12.54, .82)
        s.deck(19.25, z-1.19, 19.66, z+1.19, 13, .11, 'steel')
    # Signal gantry just inside the mouth of the shed.
    s.deck(29.3, -5.42, 30.7, 17.83, 11.72, .16, 'steel')
    for x in (29.35, 30.65):
        m.lattice((x, 11.68, -5.4), (x, 11.68, 17.8), (x, 11.07, -5.4), (x, 11.07, 17.8), 17, .063, blue)
        for z in (-5, 5.1, 17.6):
            s.post(x, z, 11.67, .12, blue, 6.62)
    for z in (-2.5, .9, 11.1, 14.5):
        m.box(30.46, 10.48, z-.21, 30.88, 11.64, z+.21, 'soot')
        with m.at(30.89, 10.97, z, roll=-90):
            m.lathe([(.114, 0), (.114, .06)], 10, red)
    s.ladder(30, -5.59, 11.72, (0, -1), 6.62)
    s.ladder(30, 17.96, 11.72, (0, 1), 6.62)
    k.swing(s(30, 11.53, 5.86), s(30, 9.32, 5.86), style='rope', kind=1, name='st_bellpull')


def gutters(s):
    w, k, m = s.w, s.k, s.m
    # Match the shed's 28 roof panels. Keep landings clear of the louvre.
    roof = [s(0, 12.4+13.48*sin(t)**.92, 7-19.08*cos(t)) for t in np.linspace(0, pi, 29)]
    for a, b in zip(roof, roof[1:]):
        w.strip(a, b, 73.2, 'glass')
    w.wall(s(-33, 26.8, 7), s(33, 26.8, 7), 3.8, .91)
    for j in (-1, 1):
        w.strip(s(0, 27.7, 7), s(0, 26.8, 7+j*2.13), 66, 'steel')
    # The rain channels turn out at the slate, clear of the ridge ventilator.
    for i, x in enumerate((-30, -12, 12, 30)):
        q = np.linspace(.54*pi, .96*pi, 14)
        path = np.array([[x, 12.4+13.48*sin(t)**.92+.22, 7-19.08*cos(t)] for t in q])
        path = np.vstack([path, [x, 13.36, 26.68], [x, 13.24, 27.47]])
        m.line(path-.067*Y, .94, ('metal', rgb(113, 131, 133)), .123)
        for j in (-1, 1):
            m.line(path+.46*j*X+.052*Y, .049, blue, .18)
        k.chute([s(*p) for p in path], .46, speed=8.2, flags=WET, name='st_glass'+str(i), use=[])
        s.deck(x-1, 26.72, x+1, 28.51, 13.16, .13, 'steel')
        for j in (-.81, .81):
            m.bars((x+j, 11.27, 26.42), (x+j, 13, 28.42), .092, 'steel')
        s.ladder(x, 28.63, 13.16, (0, 1))
        s.w.hold(s(x-.91, 13.16, 28.51), s(x+.91, 13.16, 28.51), holds.LEDGE,
                 s.r[2, [0, 2]], flags=1, room=3)
    # The old route has a U of boards behind the dial. Complete its balcony.
    s.deck(-36.87, -28.65, -28.09, -26.98, 30.7)
    for x in (-36.55, -34, -31, -28.4):
        m.bars((x, 29.34, -26.54), (x, 30.56, -27.88), .085, blue)
    k.swing(s(-33, 30.51, -27.6), s(-33, 25.04, -27.6), style='rope', kind=1, name='st_minute')
    s.deck(-28.82, -15.7, -27.16, -10.58, 18.04, .16, 'steel')
    for x in (-28.7, -27.3):
        m.bars((x, 14.12, -12.72), (x, 17.97, -10.86), .097, blue)
    s.ladder(-28.94, -12.94, 18.04, (-1, 0), 14.02)


def central(w):
    row = w.find('station.0.0', 260, 420)
    s = Site(w, row['p'], 4)
    parcels(s)
    bridge(s)
    gutters(s)
    s.save('central')
    return s
