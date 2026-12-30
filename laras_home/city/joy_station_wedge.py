"""The tower site. Repeating joints round a spiral tipping chute."""
from joy_station import *


def crane(s):
    m, k, w = s.m, s.k, s.w
    with m.at(54, 0, 5.1):
        m.mast(2.28, 1.95, 82, 32, .145, ochre, cross=True)
        m.lathe([(1.64, 81.8), (1.64, 82.46)], 14, 'steel')
        # The mast head leaves a clear passage between the cheeks.
        for j in (-1, 1):
            m.bars((0, 84, j*.93), (0, 92.3, j*.25), .16, red)
            m.bars((-2.2, 84, j*.94), (0, 92.3, j*.25), .105, ochre)
        m.bars((0, 92.28, -.34), (0, 92.28, .34), .19, red)
        for j in (-1, 1):
            m.lattice((-10, 82.53, j), (39, 82.53, j), (-10, 84, 0), (39, 84, 0), 32, .13, ochre)
            m.tube([(-9, 84, 0), (0, 92.2, j*.25), (32, 84, 0)], .051, 'steel')
            m.tube([(0, 92.2, j*.25), (16, 84, 0)], .047, 'steel')
        for x in range(-10, -6):
            m.box(x, 80, -.95, x+.93, 82.6, .95, 'concrete')
        m.box(1, 80.7, 1, 3.2, 82.58, 2.43, red)
        m.box(1.11, 81.35, .94, 3.25, 82.41, 2.49, 'glass')
        m.box(.88, 82.48, .85, 3.32, 82.67, 2.58, cream)
        m.lathe([(.14, 92.28), (.14, 92.6)], 8, 'lamp')
    w.wall(s(52.96, 82, 5.1), s(55.04, 82, 5.1), 2.09, 82.1)
    s.deck(44, 4.85, 93, 5.35, 84.16, .16, 'steel')
    w.hold(s(44, 84.16, 5.1), s(93, 84.16, 5.1), room=.5)
    s.ladder(52.72, 5.1, 81.89, (-1, 0))
    s.deck(51.7, 3.39, 52.96, 5.55, 81.89, .13, 'steel')
    s.ladder(52.22, 3.24, 84.16, (0, -1), 81.89)
    s.deck(51.7, 3.35, 52.77, 4.86, 84.16, .13, 'steel')
    a, b = s(56.8, 82.27, 5.1), s(90, 82.27, 5.1)
    k.lift([(*a, 0), (*b, 14)], name='st_trolley', length=.9, width=.86,
           yaw=-s.angle, rail=0, style='truck', flags=SOUND)
    k.swing(a-.14*M*Y, a-2.94*M*Y, kind=2, angle=54, travel='st_trolley',
            style='hook', name='st_block', flags=SOUND)
    # A landing for the block's return and for the high ladder.
    s.deck(55.07, 3.3, 56.19, 6.35, 79.33)
    for z in (3.48, 6.2):
        m.bars((55, 77.7, z), (56, 79.2, z), .093, 'rust')


def wedge(s):
    w, k, m = s.w, s.k, s.m
    # The occupied glass tower stays entire. The new bays hang off its west face.
    for x in (53.51, 57.12):
        for z in (-7.6, 2.32):
            s.post(x, z, 45.7, .17, 'steel')
        for i in range(12):
            y = i*3.62
            m.bars((x, y, -7.6), (x, y+3.62, -4.75), .059, 'steel')
    for i in range(1, 13):
        y = i*3.62
        if i == 6:
            y = 22.23
        s.deck(53.35, -1.99, 57.34, 2.4, y)
        s.deck(53.35, -7.66, 57.34, -4.68, y)
        s.deck(56.06, -4.68, 57.34, -1.99, y)
        for z in (-7.5, -4.82, -1.83, 2.18):
            m.bars((53.27, y-.19, z), (57.48, y-.19, z), .137, ochre, .21)
        if i%3:
            m.box(53.39, y, -7.55, 53.44, y+1.07, -4.73, 'net')
            m.bars((53.4, y+1.08, -7.57), (53.4, y+1.08, -4.72), .062, red)
        if i in (3, 7, 11):
            for j in range(4):
                m.box(56.6, y+j*.093, -.7, 57.14, y+.087+j*.093, 1.83, 'wood')
    s.lift('st_builders', 54.76, -3.34, .26, 43.44, 18, width=1, length=1.26)
    s.ladder(53.22, 1.68, 43.44, (-1, 0))
    s.deck(53.5, 2.4, 54.5, 4.04, 43.44)
    crane(s)
    # Oversized open sheet-metal chute with a rolled edge and straps to the scaffold.
    run = [np.array([53.53, 43.49, -5.44])]
    for t in np.linspace(0, 1, 73):
        a = -t*4.5*pi
        run.append(np.array([49.27+3.32*cos(a), 43.44-41.85*t, -5.88+3.32*sin(a)]))
    run.append(np.array([48.64, 1.07, -9.2]))
    path = np.array(run)
    tangents = np.gradient(path, axis=0)
    side = np.array([unit(np.cross(Y, d)) for d in tangents])
    left, right = path-side*.69, path+side*.69
    def panel(a, b, mat):
        m.quads(np.stack([a[:-1], a[1:], b[1:], b[:-1]], 1), mat, two=True)
    panel(left, right, 'metal')
    for edge in (left, right):
        panel(edge, edge+.36*Y, red)
        m.line(edge+.37*Y, .064, 'steel')
    m.bars(left[::2]-.07*Y, right[::2]-.07*Y, .11, 'rust', caps=True)
    for i in range(1, 73, 8):
        a = path[i]-.15*Y
        m.bars(a, [49.27, a[1], -5.88], .15, 'steel')
    s.post(49.27, -5.88, 43.4, .42, 'rust')
    for y in (5.98, 24.59, 43.2):
        m.bars((49.27, y, -5.88), (53.48, y, -5.88), .17, 'steel')
    k.chute([s(*p) for p in path], .68, speed=12, end=5, friction=.058,
            name='st_twelve', flags=SOUND | WET, use=[])
    centre = s(48.47, 0, -9.2)
    centre[1] = k.ground(centre[0], centre[2])
    k.soft(centre-np.array([1.31, .04, 1.26])*M,
           centre+np.array([1.31, .84, 1.26])*M, stuff=2, use=[], name='st_dustsheets')
    box = model()
    box.box(-1.31, -.035, -1.26, 1.31, .65, 1.26, blue, bevel=.047)
    for j in (-1, 1):
        with box.at(turn=90+90*j):
            box.box(-1.34, .6, 1.21, 1.34, .69, 1.31, 'rust')
            for x in (-1.18, -.98, .98, 1.18):
                box.box(x-.029, .024, 1.25, x+.029, .616, 1.29, 'steel')
            with box.at(0, .23, 1.269, scale=(-1, 1, 1)):
                box.letters('SHEETS', 0, 0, 0, .174, cream, deep=.009)
    for i in range(6):
        with box.at(-1.05+i*.421, .7, 0, roll=sin(i*4)*5):
            box.box(-.22, -.1, -1.21, .22, .14, 1.21, canvas, bevel=.077)
            box.box(-.18, .137, -.89, .18, .146, -.82, red)
    w.put('sheets', centre, box, moving=True)
    for x, z in ((48, -11.3), (49.7, -10.96), (47.5, -7.1)):
        y = s.ground(x, z)
        m.box(x-.19, y, z-.19, x+.19, y+.044, z+.19, 'rubber')
        m.lathe([(.16, y+.04), (.044, y+.6)], 8, red, (x, 0, z))
        m.lathe([(.12, y+.26), (.09, y+.4)], 8, cream, (x, 0, z))
    k.spring([s(x, 3.74, z) for x, z in [(56.13, -4.47), (57.27, -4.47),
              (57.27, -2.24), (56.13, -2.24)]], style='net', name='st_packing')
    s.save('wedge', 420)
    return path
