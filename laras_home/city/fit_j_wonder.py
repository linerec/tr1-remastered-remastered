"""run.py fit_j_wonder OLD NEW. Small events between the machines."""
import math
import struct
import sys
import numpy as np
from toykit import Toys, TOY, Kit, M, rgb
from fit_j_eye_climber import locate

X, Y, Z = np.eye(3)
red = 'gloss', rgb(179, 42, 34)
blue = 'gloss', rgb(37, 69, 88)
cream = 'gloss', rgb(246, 223, 162)
ink = 'rubber', rgb(27, 25, 28)
brass = 'metal', rgb(186, 130, 46)
row = struct.Struct('<16sII4f')


class Town(Toys):
    def __init__(self, old):
        super().__init__(old, checks='off')
        self.cast = {}
        self.toys = {t[0].rstrip(b'\0').decode(): t for t in TOY.iter_unpack(self.sec[b'TOYS'])}

    def road(self, u, v):
        return np.array([1024*u, self.ground(1024*u, 1024*v), 1024*v])

    def thing(self, name, mesh, p=(0, 0, 0), yaw=0, tint=0xffffffff):
        if isinstance(mesh, Kit):
            self._mesh('wonder_'+name, p, mesh, 0)
            index = int(self.props.pop()['mesh'])-self.head[3]
        else:
            index = self.names.index(mesh)
        assert name not in self.cast and len(name) < 16
        self.cast[name] = row.pack(name.encode(), index, tint, *p, yaw)

    def take(self, kind, u, v):
        i, = self.find(kind, self.road(u, v), .3)
        t = self.things[i]
        self.replaced.append(i)
        t['far'] = 0
        return t

    def belt(self, name):
        t = self.toys[name]
        assert t[1] == 6 and t[4] == 3
        return np.frombuffer(self.sec[b'TPTS'], '<f4').reshape(-1, 4)[t[3]:t[3]+3, :3].astype(float)


def post(k):
    box, = k.find('post_box', k.road(323, 87.69), .4)
    original = k.things[box]
    for name, p in zip(('south', 'boards', 'north'),
                       (k.road(323.59, 76.45), original['p'], k.road(325.05, 101.18))):
        k.thing(name, 'post_box', p, -1.5, int(original['tint']))
    k.thing('van', 'van_small', tint=rgb(184, 37, 31))
    m = Kit()
    m.box(-.165, -.19, -.077, .165, .16, .077, blue, bevel=.03)
    m.box(-.175, .006, -.092, .175, .16, .088, red, bevel=.012)
    m.box(-.018, -.072, -.097, .018, .076, -.09, brass)
    m.line([(-.14, .12, 0), (-.17, .52, .13), (.04, .58, .14), (.14, .12, 0)], .036, blue)
    k.thing('satchel', m)
    m = Kit()
    for h in (.24, 1.06):
        m.box(0, h, -.036, 2.04, h+.075, .036, blue)
    for x in np.linspace(.04, 2, 14):
        m.box(x-.015, .12, -.015, x+.015, 1.23, .015, 'steel')
        m.lathe([(.029, 1.23), (.01, 1.29)], 5, brass, (x, 0, 0))
    m.box(1.76, .93, -.06, 2.09, 1.03, .06, brass)
    m.lathe([(.07, -.08), (.07, 1.32), (.025, 1.4)], 10, blue)
    k.thing('wicket', m, k.road(326.31, 105.21))
    m = Kit()
    m.box(-.15, -.074, -.009, .15, .074, .009, cream)
    m.letters('8 - 18', 0, -.034, .012, .064, blue, deep=.004)
    k.thing('plate', m)

def sweep(k):
    p, x, z = locate(k, 'powerstation.0.0', 37, 277)
    def at(u, h, v):
        return p+M*(x*u+Y*h+z*v)
    # A streak of rising air crosses the gap above the lip. Leave the
    # actual ladder outside the draught, for the journey back down.
    for i in range(4):
        c = at(.95+i*2.53, 91.73-.53*i, -.74)
        d = 1.46*M*np.array([1., 0., .84])
        k.wind(c-d, c+d+Y*6*M, lift=24, height=5.9, pulse=3.2, use=[], name='cap_air'+str(i))
    m = Kit()
    m.lathe([(.118, 0), (.157, .026), (.147, .076), (.105, .112), (.012, .127)], 18, ('fabric', rgb(192, 73, 33)))
    # Close the lining and the underside of the peak for the view from below.
    m.floor(-.067, -.065, .067, .065, .006, ink, up=False)
    m.lathe([(.001, .013), (.121, -.001)], 18, ink, cap=False)
    m.lathe([(.126, -.002), (.127, .025)], 18, ink)
    m.lathe([(.018, .125), (.007, .141)], 8, brass)
    with m.at(z=-.102, scale=(1, 1, .61)):
        m.lathe([(.001, -.006), (.129, -.007)], 14, ink, cap=False)
        m.lathe([(.129, -.007), (.128, .006)], 14, red)
    k.thing('cap', m, at(.65, 93.04, -.22))
    m = Kit()
    m.lathe([(.083, -.93), (.083, -.81), (.023, -.8), (.022, .01)], 9, 'rust')
    m.tube([(0, -.11, 0), (0, 0, -.13), (0, .02, -.13)], .018, 'steel')
    k.thing('peg', m, at(.65, 93.04, -.22))
    k.thing('rung', 'post_box', at(13, 84.08, .34))
    k.thing('sweep', 'post_box', at(11.45, 55.8, 2.55))

def garden(k):
    # Leave the other gardens to the ordinary loose and swinging props.
    seat = k.take('yard97_swing_0', 240.702, 408.19)
    gnome = k.take('yard97_gnome_0', 240.059, 408.011)
    yaw = -int(seat['yaw'])*math.pi/32768
    k.thing('frame', 'j_fixed_yard97_swing_0', seat['p'], yaw, int(seat['tint']))
    k.thing('passenger', 'yard97_gnome_0', gnome['p'], yaw, int(gnome['tint']))
    m = Kit()
    m.box(-.245, -1.792, -.113, .245, -1.728, .113, red, bevel=.015)
    for s in (-1, 1):
        m.tube([(s*.2, -1.74, 0), (s*.28, 0, 0)], .012, 'chrome')
        m.tube([(s*.28, -.08, 0), (s*.28, 0, 0)], .028, 'rust')
        m.lathe([(.022, -1.734), (.015, -1.707)], 7, brass, (s*.2, 0, 0))
    k.thing('swing', m)
    m = Kit()
    m.lathe([(.145, .386), (.15, .413), (.117, .42), (.096, .51), (.057, .55), (.01, .56)], 12, blue)
    m.lathe([(.116, .42), (.107, .444)], 12, cream)
    k.thing('hat', m)
    m = Kit()
    m.lathe([(.118, .198), (.122, .25), (.102, .268)], 14, cream)
    m.bars((-.068, .224, .075), (-.073, .212, .147), .052, cream, caps=True)
    for j in range(6):
        m.box(-.104, .20-.027*j, .125, -.042, .231-.027*j, .161, red if j%2 else cream)
    k.thing('scarf', m)
    m = Kit()
    m.lathe([(.042, .547), (.044, .565), (.037, .576)], 14, brass)
    k.thing('top', m)

def coal(k):
    a, b, c = k.belt('weir_return')
    assert np.allclose(np.array([a,b,c])-k.belt('weir_coal'), 2.1*M*Y, atol=.1)
    m = Kit()
    for x, z, length in [(0, -.096, .048), (0, .056, .101)]:
        with m.at(x, 0, z, scale=(.073, 1, length)):
            m.lathe([(1.1, 0), (1.1, .003)], 12, ('gloss', rgb(122, 128, 118)))
            m.lathe([(1, .004), (.99, .008)], 12, ('gloss', rgb(11, 10, 12)))
    for z in (.02, .058, .096):
        m.box(-.058, .007, z, .058, .009, z+.009, ('gloss', rgb(55, 52, 47)))
    k.thing('boot', m)
    m = Kit()
    m.box(-1.06, .003, -.042, 1.06, .077, .042, 'steel')
    m.box(-1.08, .071, -.052, 1.08, .12, .052, brass)
    for s in (-1, 1):
        m.box(s-.065, -.125, -.09, s+.065, .17, .09, red)
    k.thing('blade', m, a+.41*M*(b-a)/np.linalg.norm(b-a))
    m = Kit()
    for i in range(7):
        m.box(.031*i-.12, 0, -.04*math.sin(i), .031*i-.094, .018, .062, ink)
    k.thing('soot', m)

def cradle(k):
    t = k.toys['fill_wash']
    assert t[1] == 2 and t[11] >= 1
    m = Kit()
    m.lathe([(.13, 0), (.157, .275), (.164, .29), (.14, .29), (.12, .04)], 14, red)
    m.lathe([(.14, .225), (.147, .231)], 14, ('gloss', rgb(182, 212, 214)))
    m.tube([(-.15, .21, 0), (-.11, .4, 0), (.11, .4, 0), (.15, .21, 0)], .011, 'chrome')
    k.thing('pail', m)

def others(k):
    m = Kit()
    rind = ('gloss', rgb(194, 104, 37))
    m.lathe([(.236, -.094), (.261, -.073), (.264, .073), (.236, .094)], 20, rind)
    for s in (-1, 1):
        with m.at(roll=0 if s == 1 else 180):
            m.lathe([(.236, .093), (.001, .094)], 20, rind)
            m.lathe([(.15, .095), (.15, .096)], 20, cream)
            m.lathe([(.081, .097), (.081, .098)], 10, red, (.036, 0, 0))
    m.lathe([(.267, -.017), (.267, .017)], 20, red)
    k.thing('cheese', m, k.road(198.33, 299.35))
    m = Kit()
    m.lathe([(.1, 0), (.071, .048), (.037, .056)], 6, cream)
    k.thing('crumb', m)

    # A gull at the black hull. Wings pivot on either shoulder.
    white = 'gloss', rgb(232, 226, 213)
    grey = 'gloss', rgb(132, 148, 158)
    m = Kit()
    with m.at(scale=(1., 1., 2.1)):
        m.lathe([(.03, -.102), (.106, -.06), (.115, .01), (.08, .085), (.04, .102)], 10, white)
    m.lathe([(.042, .008), (.08, .094), (.058, .15), (.014, .16)], 10, white, (0, 0, .174))
    m.box(-.019, .066, .22, .019, .103, .339, brass)
    for s in (-1, 1):
        m.lathe([(.012, .102), (.011, .119)], 6, ink, (.066*s, 0, .2))
        m.box(.052*s-.008, -.18, -.012, .052*s+.008, -.078, .015, brass)
    m.lathe([(.001, -.102), (.032, -.102)], 10, grey)
    m.bars((0, -.017, -.14), (0, .006, -.337), .122, white, .026, caps=True)
    k.thing('gull', m, (465.159*1024, .84*M, 182.795*1024))
    m = Kit()
    m.quads([[(0, 0, .124), (.34, 0, .114), (.39, 0, -.04), (0, 0, -.133)]], grey, two=True)
    m.quads([[ (.34, 0, .114), (.61, 0, -.055), (.704, 0, -.19), (.39, 0, -.04)]], ink, two=True)
    k.thing('wing', m)
    m = Kit()
    m.box(-.017, -.014, -.078, .017, .014, .078, cream)
    k.thing('chip', m)

    fountain = k.things[k.find('fountain', k.road(309, 393), 5)[0]]
    for i, colour in enumerate((cream, red, blue)):
        m = Kit()
        m.lathe([(.097, -.035), (.143, .07), (.131, .075), (.089, -.021)], 7, colour)
        m.tube([(0, 0, 0), (0, .38, 0)], .008, 'wood')
        m.quads([[(0, .088, 0), (0, .366, 0), (.016, .31, .04), (.053, .088, .208)]], white, two=True)
        m.quads([[(0, .38, 0), (0, .31, 0), (0, .323, -.12), (0, .352, -.103)]], colour, two=True)
        k.thing('boat'+str(i), m, fountain['p'], float(fountain['scale'])/4096)
    m = Kit()
    m.box(-.133, 0, -.088, .133, .005, .088, cream)
    m.box(-.128, .006, .026, -.077, .008, .083, red)
    for i in range(4):
        m.box(-.016, .006, -.063+.024*i, .11, .008, -.057+.024*i, blue)
    k.thing('card', m)
    m = Kit()
    m.lathe([(.01, -.079), (.065, -.052), (.08, 0), (.065, .052), (.01, .079)], 12,
            ('gloss', rgb(190, 183, 52)))
    m.lathe([(.081, -.009), (.081, .009)], 12, cream)
    k.thing('ball', m)


def fit(old, new):
    k = Town(old)
    if b'WNDR' in k.sec:
        raise ValueError('use the unfitted town')
    for make in (post, sweep, garden, coal, cradle, others):
        make(k)
    k.order.append((b'WNDR', row.size))
    k.sec[b'WNDR'] = b''.join(k.cast.values())
    print('parts', len(k.cast), 'meshes', len(k.models), 'triangles', sum(t.size//3 for _, _, t, _ in k.models))
    k.save(new)


if __name__ == '__main__':
    fit(*sys.argv[1:])
