"""run.py fit_j_night OLD NEW. From closing time to the first deliveries."""
import math
import sys

import numpy as np

from fit_j_eye_evening import crowded
from fit_j_wonder import Town, row, ink, blue, red, brass, cream
from mesh import VERTEX
from pack import MESH
from toykit import Kit, M, WET, rgb

X, Y, Z = np.eye(3)
green = 'gloss', rgb(29, 94, 78)
white = 'gloss', rgb(239, 233, 209)
bread = 'wood', rgb(195, 99, 31)
bulb = 'lamp', rgb(255, 225, 163)


def kit():
    m = Kit()
    m.R[2, 2] = -1  # moving props face south, our drawings face north
    return m


class Night(Town):
    def __init__(self, old):
        super().__init__(old)
        self.lights = np.frombuffer(self.sec[b'LAMP'], '<f4').reshape(-1, 8).copy()
        self.points0 = np.frombuffer(self.sec[b'TPTS'], '<f4').reshape(-1, 4)

    def thing(self, name, mesh, p=(0, 0, 0), yaw=0, tint=0xffffffff):
        if isinstance(mesh, Kit):
            self._mesh('night_'+name, p, mesh, 0)
            index = int(self.props.pop()['mesh'])-self.head[3]
        else:
            index = self.names.index(mesh)
        assert name not in self.cast and len(name) < 16
        self.cast[name] = row.pack(name.encode(), index, tint, *p, yaw)

    def lamp(self, name, p, reach, power, colour=(1., .62, .29)):
        # Keep the new bulb dark until the shift starts.
        test = np.vstack([self.lights, [-1e6, 0, -1e6, round(reach*M), *colour, 0]]).astype('<f4')
        if crowded(test, -1, p):
            raise ValueError('no room for '+name)
        test[-1, :3] = p
        self.lights = test
        self.thing(name, 'lamp_old', p, power, len(test)-1)

    def wall(self, a, b, half, height):
        self.collision.append((a[::2], b[::2], half*M, min(a[1], b[1])-.025*M,
                               max(a[1], b[1])+height*M, 11))


def tea(k):
    hut, = k.find('sea_painters', k.road(331.4, 92.4), 2)
    origin = k.things[hut]['p'].astype(float)
    a = math.radians(4)
    along = np.array([math.sin(a), 0, math.cos(a)])
    across = np.array([along[2], 0, -along[0]])
    axes = np.array([along, Y, across])

    def at(x, y, z):
        return origin + np.array([x, y, z])@axes*M

    # Lift just the enamel from the original shelf. The kettle stays.
    kinds = np.frombuffer(k.sec[b'MESH'], MESH).copy()
    h = kinds[k.things[hut]['mesh']]
    start, count = int(h['first'][0]), int(h['count'][0])
    ix = np.frombuffer(k.sec[b'INDX'], '<u4', count, start*4).reshape(-1, 3)
    v = np.frombuffer(k.sec[b'VERT'], VERTEX)
    local = v['p'][ix+int(h['base'])].astype(float)*[1, 1, -1]*float(h['scale'])/M@axes.T
    cups = np.all(np.abs(local-[-22.38, 10.605, -8.55]) < [.062, .061, .275], axis=(1, 2))
    assert cups.sum() >= 144 and np.all(h['first'] == start)
    keep = ix[~cups].tobytes()
    h['count'] = len(keep)//4
    i = start*4
    k.sec[b'INDX'] = k.sec[b'INDX'][:i]+keep+k.sec[b'INDX'][i+len(keep):]
    k.sec[b'MESH'] = kinds.tobytes()
    for j, colour in enumerate((white, red, green)):
        m = kit()
        m.lathe([(.049, 0), (.062, .117), (.052, .118), (.048, .077)], 14, colour)
        m.lathe([(.062, .11), (.062, .118)], 14, blue if not j else cream)
        m.lathe([(.049, .094), (.05, .098)], 14, ('gloss', rgb(96, 49, 20)))
        m.tube([(.052, .092, 0), (.095, .091, 0), (.093, .034, 0), (.05, .029, 0)], .009, colour)
        k.thing(('china', 'ruby', 'jade')[j], m, at(-22.38, 10.55, -8.76+j*.21))
    m = kit()
    m.lathe([(.068, .001), (.07, .002), (.06, .003)], 16, ('gloss', rgb(86, 46, 22)), cap=False)
    k.thing('ring', m)
    m = kit()
    for i in range(5):
        m.lathe([(.003, .016*i), (.008, .016*i+.006), (.002, .016*i+.015)], 5,
                ('gloss', rgb(189, 184, 172)), (.009*math.sin(i), 0, 0))
    k.thing('steam', m)
    m = kit()
    m.box(-.06, -.049, -.04, .06, .05, .039, ink, bevel=.018)
    with m.at(tilt=90):
        m.lathe([(.051, .033), (.055, .065)], 10, brass)
        m.lathe([(.049, .065), (.043, .078)], 10, bulb)
    k.thing('torch', m)
    m = kit()
    m.box(-.28, -.029, -.155, .28, 0, .155, green)
    for z in (-.15, .15):
        m.box(-.28, 0, z-.008, .28, .031, z+.008, brass)
    k.thing('tray', m)
    # A narrow inner walk keeps a pair of hot teas clear of the running truck.
    r = k.toys['sea_brake']
    path = (k.points0[r[3]:r[3]+r[4], :3]-origin)/M@axes.T
    path = path[(path[:, 2] < -11.5) & (path[:, 0] < 13.4)]
    path = path[path[:, 0].argsort()]
    m = kit()
    m.R = axes*[1, 1, -1]

    def h(x):
        y = np.interp(x, path[:, 0], path[:, 1])-.39
        # The chain continues past the crew's apron. Reach 17 m before it.
        return max(y, 17-.67*max(0, 11.8-x))

    def board(a, b, width):
        m.bars(a-.05*Y, b-.05*Y, width, 'boards', .094, caps=True)
        count = max(1, math.ceil(abs(a[1]-b[1])/.082))
        for j in range(count):
            left, right = a+(b-a)*j/count, a+(b-a)*(j+1)/count
            level = .5*(left[1]+right[1])
            k.wall(at(left[0], level-.1, left[2]), at(right[0], level-.1, right[2]), width/2, .1)

    joints = np.linspace(-18.4, 12, 62)
    for i, (x, b) in enumerate(zip(joints, joints[1:])):
        for z in (-10.40, -10.02):
            board(np.array([x, h(x), z]), np.array([b, h(b), z]), .369)
            for side in (-1, 1):
                m.lathe([(.022, h(x+.06)), (.022, h(x+.06)+.009)], 6, 'chrome', (x+.06, 0, z+side*.124))
        if not i%3:
            m.bars((x, h(x)-.22, -9.86), (x, h(x)-.22, -11.3), .11, 'steel', .24)
            m.bars((x, h(x)-.23, -10.1), (x, h(x)-1.26, -10.88), .082, green)
    for i in range(5):
        z = -13.42+i*.232
        board(np.array([-18.44, 9.72+.067*i, z]), np.array([-17.56, 9.72+.067*i, z]), .229)
    for x in (-18.39, -17.62):
        m.bars((x, 9.57, -13.54), (x, 9.93, -12.21), .104, green, .16)
    # End of the planks at the hut is just above the fixed staging.
    m.bars((-18.07, 9.91, -10.04), (-18.95, 9.61, -9.62), .74, 'boards', .08, caps=True)
    for j in range(4):
        k.wall(at(-18.07-.22*j, 9.82-.075*j, -10.04+.105*j),
               at(-18.29-.22*j, 9.82-.075*j, -9.935+.105*j), .37, .09)
    k.thing('boards', m, origin)
    k.thing('hut', 'sea_painters', origin, a)
    k.thing('apron', 'sea_painters', at(12.2, 17, -9.83))
    print('hut cups', cups.sum(), 'tea walk', len(path), 'first', h(-18.35))

def bakery(k):
    # The back of the shop, west wall next to the iron escape.
    wall, = k.find('roof_cope_11', np.array([210.65*1024, 17.65*M, 370*1024]), 1.)
    x = k.things[wall]['p'][0]/1024-.22
    p = k.road(x, 369.66)
    m = kit()
    m.box(-.32, -.14, -1.3, .19, 2.86, 1.3, green)
    m.box(-.36, .93, -1.18, -.32, 2.41, 1.18, ink)
    for y in (1.41, 1.85, 2.32):
        m.box(-.38, y, -1.1, -.36, y+.051, 1.1, brass)
    m.box(-.84, 2.8, -1.44, 0, 2.91, 1.44, 'corrugated')
    with m.at(-.33, 2.497, 0, turn=-90, scale=(-1, 1, 1)):
        m.letters('NIGHT BAKE', 0, 0, 0, .194, cream, deep=.014)
    for z in (-.33, .33):
        m.bars((-.36, 1.07, z), (-3.6, .88, z), .068, 'steel', .092)
        m.box(-3.22, -.115, z-.03, -3.15, .9, z+.03, 'steel')
    for f in np.linspace(0, 1, 21):
        m.tube([(-.36-3.24*f, 1.07-.19*f, z) for z in (-.33, .33)], .046, 'alu', 8)
    k.thing('hatch', m, p)
    k.wall(p+M*np.array([-.09, -.1, -1.3]), p+M*np.array([-.09, -.1, 1.3]), .23, 2.96)
    k.wall(p-.34*M*X, p-3.57*M*X, .355, .995)
    m = kit()
    m.box(-.377, .979, -1.12, -.364, 2.355, 1.12, ('lamp', rgb(255, 155, 61)))
    for i in (-1, 0, 1):
        m.box(-.396, .979, i*.69-.025, -.377, 2.37, i*.69+.025, 'steel')
        m.box(-.4, 1.56+i*.43, -1.12, -.38, 1.61+i*.43, 1.12, 'steel')
    k.thing('fire', m, p)
    k.lamp('oven', p+(-.57*X+1.76*Y)*M, 8.6, 2.65)
    m = kit()
    m.box(-.385, 0, -.296, .385, .031, .296, 'alu', bevel=.009)
    for z in (-.283, .283):
        m.box(-.38, .03, z-.012, .38, .094, z+.012, 'metal')
    k.thing('tin', m)
    m = kit()
    with m.at(scale=(1.6, 1, 1)):
        m.lathe([(.084, 0), (.105, .067), (.08, .136), (.018, .154)], 12, bread)
        m.lathe([(.001, .001), (.084, 0)], 12, bread, cap=False)
    for a in (-.079, 0, .079):
        with m.at(a, .131-abs(a)*.19, 0, turn=19, roll=-a*140):
            m.box(-.014, 0, -.063, .014, .023, .063, cream, bevel=.008)
    k.thing('loaf', m)
    van = k.road(x-6.45*M/1024, 369.66)
    k.thing('breadvan', 'van_small', van, math.pi/2, rgb(231, 214, 166))
    m = kit()
    m.box(-.045, 0, -.68, .045, 1.10, .68, green)
    m.box(.045, .02, -.59, .051, .92, .59, ink)
    m.box(-.19, .92, -.68, .51, 1., .68, cream)
    m.box(-.27, 0, -.64, .38, .055, .64, 'steel')
    for j in range(3):
        m.box(.051, .27+j*.22, -.57, .08, .30+j*.22, .57, brass)
    k.thing('rack', m, p+M*(-3.91*X+.81*Y))
    grate = k.road(x-1.55*M/1024, 370.86)
    m = kit()
    m.box(-.82, -.06, -.86, .82, .033, .86, ink)
    for i in range(-8, 9):
        m.box(-.81, .033, .1*i-.022, .81, .052, .1*i+.022, 'steel')
    for j in (-.8, 0, .8):
        m.box(j-.02, .051, -.86, j+.02, .061, .86, brass)
    k.thing('grate', m, grate)
    k.thing('draught', 'loose_loaf', grate)
    k.wind(grate-(X+Z)*.79*M, grate+(X+Z)*.79*M+Y*18*M, lift=20, height=18.25,
           pulse=3.3, use=[], name='night_oven', hour=(3.65, 6.25))
    print('hatch', p/[1024, M, 1024], 'grate', grate/[1024, M, 1024])

def milk(k):
    # From the buffet end of the station to the parcels doors. The two
    # decks share a clock in nights.cpp so the driver can give way.
    a, b = [k.road(x, 403.50) for x in (249.1, 262.2)]
    k.thing('float', 'milk_float', a, -math.pi/2, rgb(245, 245, 230))
    for name, off, length, width in [('step', -2.91*X+.236*Y, .55, .82),
                                     ('roof', -.07*X+2.15*Y, 2.32, .85)]:
        k.lift([(*(a+off*M), 0), (*(b+off*M), (b[0]-a[0])/M*3.6/14)], length=length, width=width,
               yaw=90, rail=0, use=[], name='night_'+name, hour=(4, 7))
    m = kit()
    m.box(-.55, -.11, -.82, .55, 0, .82, green)
    for i in range(-4, 5):
        m.box(.11*i, 0, -.8, .11*i+.043, .012, .8, 'alu')
    for s in (-1, 1):
        m.bars((-.4, -.062, s*.52), (.84, .31, s*.52), .088, 'steel', caps=True)
        m.tube([(.29, -.03, s*.71), (.45, .79, s*.71), (.63, .88, s*.71)], .022, 'chrome')
        m.box(.27, .1, s*.71-.044, .39, .18, s*.71+.044, red)
    m.box(.43, .35, -.54, .57, .63, .54, green)
    m.box(.417, .363, -.45, .431, .605, .45, cream)
    with m.at(.411, .415, 0, turn=-90, scale=(-1, 1, 1)):
        m.letters('DAIRY', 0, 0, 0, .143, green, deep=.009)
    k.thing('board', m)
    m = kit()
    m.lathe([(.055, 0), (.058, .18), (.037, .226), (.029, .261)], 12, white)
    m.lathe([(.036, .257), (.036, .275)], 12, 'chrome')
    m.lathe([(.059, .079), (.059, .119)], 12, blue)
    k.thing('pint', m)
    m = kit()
    m.lathe([(.087, 0), (.142, .044), (.115, .044), (.081, .01)], 14, blue)
    m.lathe([(.111, .031), (.11, .033)], 14, white)
    k.thing('saucer', m)
    # A black coat, white bib, four separate white socks.
    m = kit()
    with m.at(scale=(1, 1, 2.15)):
        m.lathe([(.039, .127), (.089, .169), (.091, .231), (.044, .286)], 12, ink)
    m.lathe([(.065, .165), (.082, .225), (.057, .283)], 9, white, (0, 0, .125))
    m.lathe([(.049, .24), (.089, .296), (.078, .353), (.042, .377)], 10, ink, (0, 0, .181))
    for s in (-1, 1):
        m.lathe([(.037, .34), (.004, .43)], 5, ink, (s*.05, 0, .18))
        m.lathe([(.013, .305), (.012, .328)], 7, bulb, (s*.041, 0, .253))
    m.tube([(0, .233, -.116), (.014, .28, -.27), (.056, .47, -.32), (.013, .56, -.296)], .024, ink)
    k.thing('cat', m)
    m = kit()
    m.lathe([(.026, -.15), (.034, .009)], 7, ink)
    m.box(-.022, -.184, -.022, .022, -.14, .046, white, bevel=.009)
    k.thing('paw', m)

def washer(k):
    # Sample both edges separately over the crown of the setts.
    p = k.road(201.37, 298.18)
    path = [k.road(201.37-.57*t, 298.18-6.91*t)+Y*8 for t in np.linspace(0, 1, 25)]
    k.chute(path, half=.76, friction=.012, speed=6.2, end=4.25, stand=True, flags=WET,
            hour=(22, 2.5), name='night_runoff', use=[])
    m = kit()
    grid = []
    for i, a in enumerate(path):
        strip = []
        for j in range(-4, 5):
            thin = min(1, .16+.3*i, .16+.3*(len(path)-1-i))
            q = a+X*M*thin*(j*(.19+.021*math.cos(i*.7))+(.09*math.sin(i*1.4+j)+.05*math.sin(i*2.9) if abs(j) == 4 else 0))
            q[1] = k.ground(q[0], q[2])+6
            strip.append((q-p)/M)
        grid.append(strip)
    for a, b in zip(grid, grid[1:]):
        m.quads([[a[j], a[j+1], b[j+1], b[j]] for j in range(8)], 'water', two=True)
    k.thing('sheet', m, p)
    m = kit()
    for i in range(4):
        m.box(-.31, .013, -.22+.112*i, .31, .043, -.117+.112*i, 'boards')
    for i in (-1, 1):
        for y in (.03, .14):
            m.box(-.34, y, i*.217-.016, .34, y+.087, i*.217+.016, 'boards')
            m.box(i*.322-.018, y, -.21, i*.322+.018, y+.087, .21, green)
        for j in (-1, 1):
            m.box(i*.28-.021, 0, j*.178-.021, i*.28+.021, .236, j*.178+.021, 'wood')
    k.thing('crate', m)
    m = kit()
    m.lathe([(.028, 0), (.084, .034), (.078, .095), (.036, .138)], 9, ('gloss', rgb(225, 103, 18)))
    k.thing('orange', m)
    m = kit()
    m.tube([(-1.33, 0, .43), (-.88, .037, .22), (-.73, .037, -.22), (-.3, .18, -.25),
            (-.22, .84, .03), (.18, .98, .3)], .034, 'rubber')
    m.tube([(.18, .98, .3), (.38, .91, .45)], .052, brass)
    k.thing('hose', m, k.road(200.76, 298.24))
    m = kit()
    m.tube([(0, 0, 0), (.19, -.057, 0), (.62, -.271, 0), (1.13, -.89, 0)], .026, 'chrome')
    k.thing('jet', m)
    m = kit()
    for j in range(9):
        a = j*2.4
        m.bars((0, 0, 0), (.13*math.cos(a), .08+j*.018, .14*math.sin(a)), .012, white)
    k.thing('spray', m)
    m = kit()
    m.lathe([(.19, 0), (.16, .072), (.05, .11), (.042, 1.11)], 9, green)
    m.box(-.2, 1.07, -.13, .2, 1.37, .113, green, bevel=.04)
    m.box(-.176, 1.092, -.143, .176, 1.345, -.13, bulb)
    k.thing('stand', m)
    for key, u, v in [('washA', 201.89, 298.06), ('washB', 201.49, 291.95)]:
        k.lamp(key, k.road(u, v)+M*(1.22*Y+(-.14 if key=='washA' else .14)*Z), 6.3, 1.39, (1, .82, .57))
    print('gutter heights', np.round(np.array(path)[::4, 1]/M, 3))


def outage(k):
    # Read only ordinary standards and their own glass. Each blackout
    # borrows its row, including the original intensity for restoration.
    candidates = np.where(k.things['mesh'] == k.names.index('lamp_tall')+k.head[3])[0]
    for j, (x, z) in enumerate([(249.5, 347.96), (249.98, 353.1), (250.88, 363.42),
                                (251.30, 368.60), (252.08, 378.93), (252.43, 384.1)]):
        p = k.road(x, z)
        d = np.linalg.norm(k.things['p'][candidates]-p, axis=1)
        assert min(d)<.25*M
        i = candidates[d.argmin()]
        t = k.things[i]
        p = t['p']
        glass = p+M*(1.7*X+8.8*Y-.14*Z)
        d = np.linalg.norm(k.lights[:, :3]-glass, axis=1)
        l = d.argmin()
        assert d[l]<.25*M and k.lights[l, 7]>0
        k.thing('line'+str(j), 'lamp_tall', k.lights[l, :3], k.lights[l, 7], int(l))
        k.thing('post'+str(j), 'lamp_tall', p, -int(t['yaw'])*math.pi/32768, int(i))
    # A spare, unlit head on the same pole, for the dark part of the wave.
    model = np.frombuffer(k.sec[b'MESH'], MESH)[t['mesh']]
    i, n = int(model['first'][0]), int(model['count'][0])
    tris = np.frombuffer(k.sec[b'INDX'], '<u4', n, i*4)
    used, back = np.unique(tris, return_inverse=True)
    vertices = np.frombuffer(k.sec[b'VERT'], VERTEX)[used+int(model['base'])].copy()
    from mesh import MAT
    vertices['m'][vertices['m']==MAT['lamp']] = MAT['metal']
    k.models.append(('night_dark', vertices, back.ravel().astype('<u4'), float(model['scale'])))
    k.cast['dark'] = row.pack(b'dark', k.head[4]+len(k.models)-1-k.head[3], int(t['tint']), 0, 0, 0, t['scale']/4096)
    m = kit()
    for side in [-.28, .28]:
        m.bars((-.94, -.04, side), (-.075, 3.76, side), .059, 'alu', caps=True)
        m.box(-1, -.04, side-.04, -.87, .08, side+.04, red)
    for i in range(12):
        x, y = -.87+i*.069, .24+i*.3
        m.bars((x, y, -.28), (x, y, .28), .041, 'alu')
    m.box(-.25, 2.89, -.16, .03, 3.4, .16, green)
    m.box(-.27, 2.93, -.137, -.25, 3.36, .137, ink)
    for i in (-1, 0, 1):
        m.box(-.29, 3.06, i*.074-.019, -.27, 3.25, i*.074+.019, red if i else white)
    k.thing('ladder', m)
    m = kit()
    m.box(-.018, 0, 0, .018, .51, .33, green)
    k.thing('cover', m)
    m = kit()
    m.box(-.15, 0, -.09, .15, .15, .09, red, bevel=.02)
    m.tube([(-.09, .15, 0), (-.09, .21, 0), (.09, .21, 0), (.09, .15, 0)], .014, ink)
    k.thing('box', m)

def others(k):
    # Birds folded out of yesterday's flour bags. A gust steals the last
    # three from the coping, level with the bakery vent.
    a, = k.find('roof_cope_11', np.array([210.65*1024, 17.65*M, 370*1024]), 1)
    b, = k.find('roof_cope_11', np.array([210.55*1024, 17.65*M, 374.4*1024]), 1)
    m = kit()
    for s in (-1, 1):
        m.quads([[(0, .028, -.221), (.042*s, .086, 0), (0, .23, .15), (0, .011, .048)],
                 [(0, .225, .15), (.028*s, .204, .15), (0, .187, .225), (0, .205, .175)]], cream, two=True)
    k.thing('paper', m, k.things[a]['p'])
    m = kit()
    m.quads([[(0, 0, -.13), (.28, .025, -.066), (.11, 0, .056), (0, 0, .086)]], white, two=True)
    m.quads([[(.16, .021, -.091), (.19, .024, -.081), (.105, .005, .046), (.083, .004, .05)]], red, two=True)
    k.thing('fold', m, k.things[b]['p'])
    m = kit()
    m.lathe([(.15, 0), (.09, .16), (.089, .43)], 12, ink)
    m.lathe([(.068, .43), (.091, .57), (.053, .67)], 12, bulb)
    m.lathe([(.116, .66), (.054, .71)], 12, green)
    m.tube([(-.09, .65, 0), (-.075, .81, 0), (.075, .81, 0), (.09, .65, 0)], .01, brass)
    k.thing('rooflamp', m)

    p = k.road(465.28, 188.42)
    m = kit()
    m.lathe([(.19, 0), (.2, .34), (.182, .34), (.155, .058)], 13, 'alu')
    m.tube([(-.185, .3, 0), (-.104, .5, 0), (.138, .51, 0), (.193, .3, 0)], .011, 'chrome')
    k.thing('pail', m, p)
    m = kit()
    m.lathe([(.118, 0), (.118, .069), (.046, .089)], 10, green)
    m.lathe([(.065, .082), (.094, .154), (.071, .243)], 10, bulb)
    m.lathe([(.108, .243), (.084, .29), (.038, .31)], 10, green)
    m.tube([(-.09, .08, 0), (-.113, .33, 0), (0, .45, 0), (.113, .33, 0), (.09, .08, 0)], .012, 'steel')
    k.thing('lamp', m, k.road(465.21, 187.79))
    m = kit()
    m.tube([(0, 0, 0), (-1.32, .63, 0), (-2.76, .88, 0)], .017, 'wood')
    m.tube([(0, 0, 0), (-.26, .124, 0)], .036, 'rubber')
    m.lathe([(.058, -.131), (.061, -.04)], 8, brass)
    k.thing('rod', m)
    m = kit()
    m.tube([(0, 0, 0), (0, -1, 0)], .002, cream, 4)
    k.thing('line', m)
    m = kit()
    yellow = 'rubber', rgb(224, 155, 36)
    m.box(-.082, 0, -.106, .082, .037, .207, ink, bevel=.014)
    m.box(-.079, .036, -.092, .079, .122, .203, yellow, bevel=.036)
    m.lathe([(.082, .09), (.096, .38), (.082, .38), (.07, .22)], 12, yellow)
    m.lathe([(.098, .354), (.098, .379)], 12, red)
    k.thing('boot', m)

    # A foil moon. A clipped seam and two little brass eyes.
    m = kit()
    pts = [(math.cos(a)*.324, .35+math.sin(a)*.334) for a in np.linspace(1.03, 2*math.pi-1.03, 23)]
    pts += [(.156-.319*math.sin(a), .35-.28*math.cos(a)) for a in np.linspace(.076, math.pi-.076, 17)]
    for s in (-1, 1):
        m.poly([(x, y, s*.078) for x, y in pts[::s]], ('gloss', rgb(255, 211, 104)))
        m.tube([(x, y, s*.079) for x, y in pts[:23]], .009, white, 5)
        m.lathe([(.024, .393), (.024, .432)], 9, ink, (-.231, 0, s*.079))
    for (x, y), (a, b) in zip(pts, pts[1:]+pts[:1]):
        m.quads([[(x, y, -.078), (a, b, -.078), (a, b, .078), (x, y, .078)]], brass, two=True)
    m.tube([(0, .02, 0), (-.01, -.19, .04), (.085, -.57, -.01), (0, -.98, 0)], .006, cream)
    m.box(-.056, -.051, -.023, .056, .019, .023, red)
    k.thing('moon', m)


def check_visitors(k):
    # Guest lights are lent from a separate pair of rows. Check the whole
    # swept rectangle of the moving torch and count both roof lanterns.
    lamps = k.lights
    maximum = 0
    for x0, z0, x1, z1, extra in [(323, 81, 330, 95, 1), (323, 96, 327, 101, 1),
                                   (207, 366, 214, 378, 2),
                                   (463, 185, 468, 191, 1)]:
        for x in range(x0//8, x1//8+1):
            for z in range(z0//8, z1//8+1):
                d = np.maximum(0, abs(lamps[:, [0, 2]]-8192*np.array([x+.5, z+.5]))-4096)
                total = np.count_nonzero(np.sum(d*d, axis=1) <= lamps[:, 3]**2)+extra
                maximum = max(maximum, total)
    print('maximum including guest lamps', maximum)
    assert maximum <= 23


def fit(old, new):
    k = Night(old)
    if b'NGHT' in k.sec:
        raise ValueError('use the unfitted town')
    for make in (tea, bakery, milk, washer, outage, others):
        make(k)
    check_visitors(k)
    k.order.append((b'NGHT', row.size))
    k.sec[b'NGHT'] = b''.join(k.cast.values())
    k.sec[b'LAMP'] = k.lights.tobytes()
    print('parts', len(k.cast), 'meshes', len(k.models), 'triangles', sum(t.size//3 for _, _, t, _ in k.models),
          'walls', len(k.collision), 'props', len(k.props))
    k.save(new)


if __name__ == '__main__':
    fit(*sys.argv[1:])
