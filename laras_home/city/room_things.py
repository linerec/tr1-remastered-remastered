"""Small things of the rooms, each modelled once and put about as copies (RoomKit.put). Metres, the front to +z, standing on y = 0.

@thing registers a build function; k is a RoomKit. A material with the paint DYE takes the copy's own colour.
Things made of 'glass' are drawn as glass: the light goes through them.
"""
import math
from random import Random

from kit import rgb
from room_kit import ALWAYS, DYE, LIT, SHINY

THINGS = {}
PI, TAU = math.pi, math.tau
BRASS, STEEL, BLACK = 'gilt', 'chrome', ('gloss', rgb(18, 18, 20))
DARK, MID, LIGHT = ('oak', rgb(96, 70, 52)), ('oak', rgb(150, 112, 78)), ('oak', rgb(214, 176, 128))
WHITE = ('gloss', rgb(238, 236, 228))


def thing(f=None, near=False):
    """near: not worth drawing from further than a few steps."""
    def keep(g):
        THINGS[g.__name__] = (g, near)
        return g
    return keep(f) if f else keep


def dyed(material='gloss', flags=0):
    return (material, DYE, flags)


# ---------------------------------------------------------------------------------------------------- to sit on
def cushion(k, r, y0, y1, m, n=16):
    k.lathe([(r*.96, y0), (r, y0+.012), (r, y1-.03), (r*.93, y1-.008), (r*.6, y1), (0., y1+.004)], n, m, sharp=70, cap=False)


@thing
def stool_low(k):
    """A pub stool: turned legs, a padded top with a row of nails."""
    for i in range(4):
        a = PI/4+i*PI/2
        c, s = math.cos(a), math.sin(a)
        k.tube([(.13*c, .40, .13*s), (.15*c, .22, .15*s), (.165*c, .0, .165*s)], [.017, .021, .013], DARK, 7)
    k.line([(.15*math.cos(PI/4+i*PI/2), .15, .15*math.sin(PI/4+i*PI/2)) for i in range(4)], .018, DARK, closed=True)
    k.lathe([(.165, .375), (.17, .38), (.17, .41), (.165, .415)], 18, DARK)
    cushion(k, .172, .41, .475, dyed('cloth'), 18)


@thing
def stool_bar(k):
    for i in range(4):
        a = PI/4+i*PI/2
        c, s = math.cos(a), math.sin(a)
        k.tube([(.12*c, .71, .12*s), (.155*c, .35, .155*s), (.19*c, .0, .19*s)], [.018, .021, .014], DARK, 7)
    for y, r in ((.24, .168), (.46, .146)):
        k.line([(r*math.cos(PI/4+i*PI/2), y, r*math.sin(PI/4+i*PI/2)) for i in range(4)], .02, DARK, closed=True)
    k.lathe([(.165, .69), (.172, .70), (.172, .73), (.165, .735)], 18, DARK)
    cushion(k, .175, .73, .80, dyed('cloth'), 18)


@thing
def chair_wheel(k):
    """A wheelback chair."""
    k.lathe([(.20, .425), (.213, .435), (.213, .452), (.19, .458), (0, .452)], 16, dyed('oak', SHINY), cap=False)
    m = dyed('oak', SHINY)
    for x, z, lean in ((-.14, .14, 0), (.14, .14, 0), (-.13, -.13, 1), (.13, -.13, 1)):
        k.tube([(x, .43, z), (x*1.22, .21, z*1.2), (x*1.36, 0, z*1.36)], [.014, .019, .012], m, 7)
    k.bars([(-.165, .19, .155), (.165, .19, .155), (-.165, .19, 0)], [(-.16, .19, -.15), (.16, .19, -.15), (.165, .19, 0)], .018, m)
    arc = [(-.185, .44, -.10), (-.21, .66, -.155), (-.18, .84, -.19), (-.09, .92, -.205), (0, .935, -.21), (.09, .92, -.205), (.18, .84, -.19), (.21, .66, -.155), (.185, .44, -.10)]
    k.tube(arc, .0125, m, 7)
    for x, y in ((-.15, .885), (-.105, .91), (.105, .91), (.15, .885)):
        k.tube([(x*.72, .45, -.15), (x*1.02, y, -.20)], .0065, m, 5, cap=False)
    k.plate([(-.03, .45), (.03, .45), (.036, .60), (.026, .92), (-.026, .92), (-.036, .60)], [], -.196, -.186, m, back=True)
    k.lathe([(.056, 0), (.056, .012)], 16, m, (0, .70, -.19))
    with k.at(0, .70, -.186, tilt=90):
        k.lathe([(.056, 0), (.058, .006), (.056, .012)], 16, m)


@thing
def chair_plain(k):
    """A bentwood cafe chair."""
    m = dyed('oak', SHINY)
    k.lathe([(.19, .44), (.20, .445), (.20, .462), (.185, .466), (0, .462)], 18, m, cap=False)
    for x in (-.15, .15):
        k.tube([(x, .44, .13), (x*1.12, .2, .15), (x*1.2, 0, .17)], .0135, m, 8)
    k.tube([(-.2, 0, -.2), (-.17, .45, -.17), (-.19, .75, -.21), (-.12, .88, -.24), (0, .905, -.245), (.12, .88, -.24), (.19, .75, -.21), (.17, .45, -.17), (.2, 0, -.2)], .0135, m, 8)
    k.tube([(-.13, .46, -.17), (-.12, .72, -.21), (0, .80, -.225), (.12, .72, -.21), (.13, .46, -.17)], .010, m, 7)
    k.tube([(.165*math.cos(TAU*i/16), .22, .165*math.sin(TAU*i/16)) for i in range(17)], .009, m, 6, closed=True)


@thing
def chair_stack(k):
    """A stacking chair: steel tube and a plastic shell."""
    for x in (-.21, .21):
        k.tube([(x, 0, .20), (x*.93, .43, .17), (x*.93, .44, -.16), (x, 0, -.22)], .011, STEEL, 6)
    m = dyed('gloss')
    g = [(-.19, .455, .20), (-.2, .445, 0), (-.2, .45, -.15), (-.2, .55, -.205), (-.19, .80, -.25)]
    import numpy as np
    a = np.array([[(x*f, y+.012*abs(f)**2, z) for x, y, z in [(-.2, q[1], q[2])]][0] for q in g for f in (1, .5, 0, -.5, -1)]).reshape(5, 5, 3)
    k.sheet(a, m, two=True)


# ---------------------------------------------------------------------------------------------------- to drink from
def tumbler(k, r0, r1, h, t=.0022, n=14, wall='glass'):
    k.lathe([(0, .0), (r0*.96, .0), (r0, .004), (r1, h), (r1-t, h)], n, wall, cap=False, sharp=60)
    k.lathe([(0, .012), (r0*.86, .012), (r1-t, h)][::-1], n, wall, cap=False, sharp=60)


def fill(k, r0, r1, y0, y1, m, top=None, n=14):
    k.lathe([(r0, y0), (r1, y1)], n, m, cap=False)
    k.lathe([(r1, y1), (0, y1)], n, top or m, cap=False)


def _pints():
    """Bitter and lager on their way down: rings of foam tell how many times he has lifted it."""
    beers = {'bitter': (rgb(112, 48, 12), rgb(232, 214, 178)), 'lager': (rgb(212, 152, 36), rgb(248, 244, 232))}
    for name, (beer, foam) in beers.items():
        for i, y in enumerate((.131, .100, .066, .030)):
            def make(k, i=i, y=y, beer=beer, foam=foam):
                tumbler(k, .030, .0435, .150)
                r = .0268+.0134*(y-.013)/.118
                fill(k, .0268, r, .013, y, ('gloss', beer))
                fill(k, r, r+.0006, y, y+(.012, .005, .003, .0015)[i], ('stucco', foam))
                for j in range(i):                          # one ring a pull
                    q = y+(.134-y)*(j+1)/(i+.4)
                    rr = .0268+.0134*(q-.013)/.118+.0012
                    k.lathe([(rr, q), (rr+.0003, q+.0022+.001*(j % 2))], 14, ('stucco', foam), cap=False)
            make.__name__ = f'{name}{i}'
            thing(make)


_pints()
for _a, _b in (('pint_bitter', 'bitter0'), ('pint_half', 'bitter2'), ('pint_lager', 'lager0')):
    THINGS[_a] = THINGS[_b]


@thing
def pint_empty(k):
    tumbler(k, .030, .0435, .150)
    fill(k, .0268, .0275, .013, .017, ('gloss', rgb(140, 84, 30)))


@thing
def crisps_open(k):
    """A bag torn down one side and laid flat for everybody."""
    import numpy as np
    r = Random(8)
    g = np.array([[(-.10+.20*i/6+.006*r.random(), .004+.010*r.random()+.016*abs(i-3)/3, -.075+.15*j/5+.005*r.random()) for j in range(6)] for i in range(7)])
    k.sheet(g, dyed('chrome'), flip=True, smooth=False)
    k.sheet(g-(0, .001, 0), ('gloss', rgb(196, 40, 36), SHINY), smooth=False)
    for i in range(9):
        a, d = r.random()*TAU, .05*r.random()
        with k.at(d*math.cos(a), .015+.004*r.random(), d*math.sin(a), r.random()*360, r.uniform(-20, 20), r.uniform(-20, 20)):
            k.sheet([[(-.018, .003, -.013), (-.018, .0, .013)], [(0, -.001, -.015), (0, .003, .015)], [(.018, .004, -.012), (.018, .001, .013)]], ('stucco', rgb(226, 178, 84)), two=True, smooth=False)


@thing
def glass_short(k):
    tumbler(k, .031, .034, .082)
    fill(k, .028, .0305, .013, .034, ('gloss', rgb(150, 80, 18)))


@thing
def glass_wine(k):
    k.lathe([(0, 0), (.033, .0), (.030, .004), (.005, .010), (.0035, .06), (.006, .07), (.030, .095), (.034, .12), (.029, .150)], 14, 'glass', cap=False, sharp=50)
    fill(k, .010, .0315, .074, .108, ('gloss', rgb(92, 10, 20)))


@thing
def mug(k):
    m = dyed('gloss', SHINY)
    k.lathe([(0, .002), (.036, 0), (.038, .008), (.039, .092), (.0365, .094), (.035, .078)], 16, m, cap=False)
    k.lathe([(.035, .078), (0, .078)], 16, ('gloss', rgb(110, 62, 34), SHINY), cap=False)
    k.tube([(.036, .076, 0), (.058, .074, 0), (.066, .050, 0), (.056, .026, 0), (.036, .022, 0)], .005, m, 6)


@thing
def cup(k):
    m = dyed('gloss', SHINY)
    k.lathe([(0, .004), (.045, .001), (.074, .012), (.072, .016), (.030, .008), (0, .008)], 18, m, cap=False)
    k.lathe([(.022, .008), (.026, .010), (.038, .040), (.041, .060), (.039, .060), (.037, .052)], 16, m, cap=False)
    k.lathe([(.037, .052), (0, .052)], 16, ('gloss', rgb(112, 64, 36), SHINY), cap=False)
    k.tube([(.038, .050, 0), (.056, .050, 0), (.056, .028, 0), (.034, .024, 0)], .0035, m, 5)


# ---------------------------------------------------------------------------------------------------- bottles
def bottle(k, r, h, neck, m, cap, paper=None, y0=.25, y1=.62, n=14):
    s = h*.66
    k.lathe([(0, .003), (r*.9, 0), (r, .006), (r, s), (r*.86, s+r*.55), (neck, s+r*1.5), (neck, h-.012), (neck*1.15, h-.010), (neck*1.15, h-.002)], n, m, sharp=60)
    k.lathe([(neck*1.12, h-.02), (neck*1.12, h+.006), (0, h+.007)], n, cap, cap=False)
    if paper:
        import numpy as np
        a = np.linspace(-1.15, 1.15, 9)
        g = np.array([[(math.sin(t)*r*1.012, y, math.cos(t)*r*1.012) for y in (s*y0/.66, s*y1/.66*1.3)] for t in a])
        uv = np.array([[(i/8, 1.), (i/8, 0.)] for i in range(9)])
        k.sheet(g, ('@'+paper, None), uv=uv)


def _spirits():
    glass = [('gloss', rgb(150, 92, 30), SHINY), ('gloss', rgb(26, 62, 38), SHINY), ('gloss', rgb(206, 216, 218), SHINY), ('gloss', rgb(40, 20, 12), SHINY), ('gloss', rgb(120, 54, 18), SHINY),
             ('gloss', rgb(168, 106, 36), SHINY), ('gloss', rgb(52, 8, 16), SHINY), ('gloss', rgb(70, 92, 54), SHINY)]
    caps = [rgb(150, 30, 26), rgb(190, 160, 80), rgb(210, 212, 216), rgb(24, 22, 24), rgb(120, 24, 22), rgb(40, 80, 54), rgb(24, 20, 20), rgb(56, 100, 66)]
    for i in range(8):
        def make(k, i=i):
            bottle(k, .039 if i % 3 else .042, .285+.012*(i % 3), .013, glass[i], ('gloss', caps[i], SHINY), f'spirit{i}')
        make.__name__ = f'bottle{i}'
        thing(make)

        def hung(k, i=i):
            """The same upside down in an optic."""
            with k.at(0, .40, .055, roll=180):
                bottle(k, .039 if i % 3 else .042, .285+.012*(i % 3), .013, glass[i], ('gloss', caps[i], SHINY))
            import numpy as np
            a = np.linspace(-1.15, 1.15, 9)
            r = (.039 if i % 3 else .042)*1.012
            g = np.array([[(math.sin(t)*r, y, .055+math.cos(t)*r) for y in (.25, .36)] for t in a])
            k.sheet(g, (f'@spirit{i}', None), uv=np.array([[(j/8, 1.), (j/8, 0.)] for j in range(9)]))
            k.lathe([(.012, .055), (.019, .060), (.019, .108), (.013, .114)], 10, 'glass', (0, 0, .055))
            k.box(-.020, .108, .030, .020, .124, .078, STEEL)
            k.box(-.026, .04, 0, .026, .42, .012, STEEL)
            k.tube([(0, .055, .055), (0, .035, .055)], .005, STEEL, 6)
        hung.__name__ = f'optic{i}'
        thing(hung)


_spirits()


@thing
def bottle_beer(k):
    bottle(k, .030, .23, .012, ('gloss', rgb(62, 30, 10), SHINY), dyed('gloss'), None)
    k.lathe([(.0305, .045), (.0305, .115)], 12, dyed('gloss'), cap=False)


@thing
def bottle_mixer(k):
    """Tonic, ginger, bitter lemon."""
    bottle(k, .024, .155, .011, ('gloss', rgb(196, 208, 206), SHINY), dyed('gloss'), None)
    k.lathe([(.0245, .03), (.0245, .075)], 12, dyed('gloss'), cap=False)


@thing
def can(k):
    k.lathe([(.024, 0), (.030, .006), (.032, .012), (.032, .108), (.026, .116), (.026, .119), (.022, .117), (0, .117)], 14, dyed('gloss', SHINY), cap=False)


# ---------------------------------------------------------------------------------------------------- on a bar
@thing
def handpump(k):
    """A beer engine: porcelain handle, brass, a badge on it."""
    k.lathe([(.034, 0), (.034, .03), (.026, .04), (.022, .10), (.024, .12), (.018, .13)], 14, BRASS)
    k.tube([(0, .13, 0), (0, .20, .002)], .008, STEEL, 8)
    k.lathe([(.012, .19), (.016, .21), (.0205, .30), (.023, .38), (.0185, .46), (.021, .50), (.016, .53), (0, .54)], 14, ('gloss', rgb(28, 40, 34), SHINY), cap=False)
    k.lathe([(.0215, .335), (.0232, .345), (.0232, .355), (.0215, .365)], 14, BRASS, cap=False)
    k.tube([(0, .06, .03), (0, .075, .075), (0, .03, .095), (0, -.02, .10)], .009, STEEL, 8)
    k.box(-.044, .185, .024, .044, .30, .030, ('gloss', rgb(30, 26, 24)))


for _n in ('bitter', 'best', 'porter'):
    def _badge(k, n=_n):
        k.picture(f'clip_{n}', -.043, .187, .043, .298, .0312)
    _badge.__name__ = f'badge_{_n}'
    thing(_badge)


@thing
def fount(k):
    """A lager fount, lit."""
    k.lathe([(.035, 0), (.03, .02), (.022, .03), (.022, .20)], 14, STEEL)
    k.box(-.085, .20, -.045, .085, .42, .045, STEEL, bevel=.012)
    k.picture('fount', -.076, .21, .076, .41, .0465, flags=LIT)
    k.tube([(0, .17, .02), (0, .175, .075), (0, .13, .085)], .009, STEEL, 8)
    k.box(-.008, .155, .078, .008, .235, .092, BLACK)


@thing
def ashtray(k):
    m = dyed('gloss', SHINY)
    k.lathe([(0, .006), (.05, .006), (.056, .026), (.066, .028), (.070, .024), (.064, 0), (0, 0)][::-1], 16, m, cap=False)
    r = Random(4)
    for i in range(4):
        a, d = r.random()*TAU, .02+.02*r.random()
        x, z = d*math.cos(a), d*math.sin(a)
        k.tube([(x, .010, z), (x+.028*math.cos(a+1), .013, z+.028*math.sin(a+1))], .0038, ('stucco', rgb(214, 160, 90)), 5)
    k.lathe([(.034, .0075), (0, .011)], 10, ('concrete', rgb(150, 146, 142)), cap=False)


@thing(near=True)
def mat0(k):
    k.box(-.047, 0, -.047, .047, .0018, .047, ('stucco', rgb(210, 196, 160)), 'd')
    k.lying('mat0', -.046, -.046, .046, .046, .0021)


@thing(near=True)
def mat1(k):
    k.box(-.047, 0, -.047, .047, .0018, .047, ('stucco', rgb(210, 196, 160)), 'd')
    k.lying('mat1', -.046, -.046, .046, .046, .0021)


@thing
def ice(k):
    """A barrel for ice, plastic, with a gilt acorn."""
    k.lathe([(.055, 0), (.07, .05), (.072, .09), (.066, .14)], 16, ('oak', rgb(130, 60, 30), SHINY))
    for y in (.03, .105):
        k.lathe([(.067, y), (.0735, y+.002), (.0735, y+.014), (.067, y+.016)], 16, BRASS, cap=False)
    k.lathe([(.066, .14), (.05, .158), (.012, .166), (.014, .180), (0, .188)], 16, ('oak', rgb(130, 60, 30), SHINY), cap=False)


@thing
def charity(k):
    """A lifeboat to put pennies in."""
    k.box(-.07, 0, -.05, .07, .05, .05, ('gloss', rgb(30, 60, 120)), bevel=.004)
    k.plate([(-.12, .10), (-.09, .055), (.09, .055), (.12, .10)], [], -.03, .03, ('gloss', rgb(30, 60, 120)), back=True, edge=True)
    k.box(-.10, .10, -.026, .10, .118, .026, ('gloss', rgb(210, 80, 30)))
    k.box(-.03, .118, -.016, .04, .15, .016, WHITE)
    k.box(-.02, .1505, -.002, .02, .152, .002, BLACK)


@thing
def bell_bar(k):
    """Last orders."""
    k.box(-.03, .10, -.02, .03, .22, 0, DARK)
    k.tube([(0, .20, 0), (0, .22, .06), (0, .18, .10)], .007, BRASS, 7)
    k.lathe([(.062, .055), (.058, .062), (.045, .10), (.040, .14), (.030, .165), (0, .172)], 18, BRASS, (0, 0, .10), cap=False)
    k.lathe([(.059, .056), (.042, .10), (0, .15)][::-1], 18, BRASS, (0, 0, .10), cap=False)
    k.tube([(0, .12, .10), (0, .03, .10), (0, -.10, .105)], [.004, .004, .008], ('fabric', rgb(150, 30, 30)), 6)


@thing
def toby(k):
    """A jug in the shape of a stout man."""
    k.lathe([(.04, 0), (.052, .03), (.05, .07), (.036, .085)], 12, ('gloss', rgb(38, 70, 120), SHINY), cap=False)
    k.lathe([(.034, .082), (.04, .11), (.034, .135)], 12, ('gloss', rgb(214, 160, 120), SHINY), cap=False)
    k.lathe([(.056, .132), (.058, .138), (.034, .142), (.032, .165), (0, .168)], 12, ('gloss', rgb(30, 26, 24), SHINY), cap=False)
    k.tube([(0, .13, -.035), (0, .12, -.075), (0, .05, -.075), (0, .03, -.045)], .007, ('gloss', rgb(120, 70, 30), SHINY), 6)


@thing
def plate(k):
    k.lathe([(0, .003), (.075, .004), (.10, .014), (.128, .018), (.126, .021), (.098, .017), (.074, .008), (0, .007)], 20, dyed('gloss', SHINY), cap=False)


@thing
def plate_up(k):
    """A plate on its edge against the wall behind it."""
    with k.at(0, .125, -.05, tilt=78):
        k.lathe([(0, .003), (.075, .004), (.10, .014), (.128, .018), (.126, .021), (.098, .017), (.074, .008), (0, .007)], 20, dyed('gloss', SHINY), cap=False)


@thing
def tankard(k):
    m = ('chrome', rgb(170, 168, 160))
    k.lathe([(0, .002), (.048, 0), (.05, .006), (.042, .02), (.038, .10), (.040, .108), (.037, .108), (.036, .02), (0, .02)], 14, m, cap=False)
    k.tube([(.039, .092, 0), (.068, .088, 0), (.072, .05, 0), (.042, .024, 0)], .005, m, 6)


@thing
def eggs(k):
    """Pickled, since when nobody asks."""
    k.lathe([(.066, 0), (.07, .01), (.07, .16), (.055, .185)], 14, 'glass', cap=False)
    k.lathe([(.062, .185), (.062, .215), (0, .217)], 14, ('gloss', rgb(190, 160, 60), SHINY), cap=False)
    for i in range(11):
        a, r = i*2.4, .036 if i % 4 else 0.
        k.lathe([(0, 0), (.018, .008), (.021, .022), (.014, .04), (0, .046)], 8, ('gloss', rgb(232, 218, 186), SHINY), (r*math.cos(a), .008+.042*(i//4), r*math.sin(a)), cap=False)


@thing
def crisp_box(k):
    k.box(-.10, 0, -.06, .10, .17, .06, dyed('stucco'), 'd')
    k.picture('crisps', -.098, .004, .098, .166, .062)


@thing
def cruet(k):
    for x, c in ((-.026, WHITE), (.026, ('gloss', rgb(70, 50, 40)))):
        k.lathe([(.017, 0), (.019, .008), (.013, .045), (.015, .06), (.010, .068), (0, .070)], 10, c, (x, 0, 0), cap=False)


@thing
def sauce(k):
    k.lathe([(.024, 0), (.028, .01), (.028, .10), (.012, .135), (.012, .15), (.004, .185), (0, .186)], 10, dyed('gloss', SHINY), cap=False)


# ---------------------------------------------------------------------------------------------------- lamps
SHADE = ('cloth', rgb(214, 160, 92), LIT)


@thing
def sconce(k):
    """Two arms of brass, two little shades with burnt tops."""
    k.lathe([(.045, 0), (.04, .012), (.012, .02)], 14, BRASS, (0, 0, 0))
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.05, 0), (.045, .012), (.014, .022), (0, .024)], 16, BRASS, cap=False)
    for s in (-1, 1):
        k.tube([(0, 0, .015), (s*.05, -.04, .06), (s*.10, -.03, .09), (s*.105, .02, .09)], .006, BRASS, 7)
        k.lathe([(.016, .02), (.018, .025), (.008, .03), (.008, .075)], 10, WHITE, (s*.105, 0, .09))
        k.lathe([(.062, .055), (.036, .145)], 16, (SHADE[0], SHADE[1], LIT), (s*.105, 0, .09), ao=.16, cap=False)


@thing
def pendant(k):
    """A fluted glass shade on a brass rod; the origin is the ceiling."""
    k.lathe([(.05, 0), (.045, -.02), (.01, -.03)][::-1], 14, BRASS, cap=False)
    k.tube([(0, -.02, 0), (0, -.30, 0)], .006, BRASS, 6)
    k.lathe([(.13, -.42), (.135, -.41), (.10, -.35), (.045, -.31), (.02, -.30)], 20, ('stucco', rgb(255, 214, 150), LIT), ao=.24, cap=False)
    k.lathe([(.05, -.40), (.05, -.36), (.0, -.35)], 12, ('stucco', rgb(255, 230, 180), LIT), ao=.9, cap=False)


@thing
def lantern(k):
    """A ship's lantern hung from a beam; the origin is its hook."""
    k.tube([(0, 0, 0), (0, -.08, 0)], .004, BLACK, 5)
    k.lathe([(.025, -.10), (.05, -.13), (.056, -.15)][::-1], 12, BRASS, cap=False)
    k.lathe([(.04, -.30), (.052, -.28), (.052, -.165), (.045, -.15)], 12, ('stucco', rgb(255, 196, 110), LIT), ao=.35, cap=False)
    k.lathe([(.0, -.345), (.05, -.34), (.058, -.31), (.05, -.295)], 12, BRASS, cap=False)
    for i in range(4):
        a = PI/4+i*PI/2
        k.tube([(.056*math.cos(a), -.30, .056*math.sin(a)), (.056*math.cos(a), -.15, .056*math.sin(a))], .003, BRASS, 5, cap=False)


@thing
def tube_light(k):
    """A fluorescent tube on its tray, 1.2 m along x; the origin is the ceiling."""
    k.box(-.62, -.05, -.03, .62, 0, .03, WHITE)
    k.tube([(-.60, -.075, 0), (.60, -.075, 0)], .0135, ('stucco', rgb(226, 240, 236), LIT), 8, ao=.8)
    for x in (-.61, .61):
        k.box(x-.012, -.095, -.018, x+.012, -.05, .018, WHITE)


@thing
def bulb(k):
    """A bare bulb on a flex; the origin is the ceiling."""
    k.tube([(0, 0, 0), (0, -.34, 0)], .0035, WHITE, 5)
    k.lathe([(.0, -.47), (.022, -.46), (.030, -.435), (.024, -.405), (.013, -.38), (.013, -.34)], 12, ('stucco', rgb(255, 224, 170), LIT), ao=.9, cap=False)


# ---------------------------------------------------------------------------------------------------- odds and ends
def row_of_books(k, long, high, seed, n=None):
    r = Random(seed)
    x = 0.
    inks = [(92, 26, 22), (30, 44, 70), (34, 58, 44), (120, 92, 48), (54, 40, 34), (150, 140, 120), (110, 58, 24), (70, 72, 80), (140, 34, 30), (190, 170, 130), (40, 74, 84), (24, 24, 28)]
    while x < long-.012:
        w = min(r.uniform(.014, .042), long-x)
        h, d = high*r.uniform(.72, .98), r.uniform(.12, .18)
        c = r.choice(inks)
        lean = r.random() < .04
        with k.at(x, 0, 0, roll=-6 if lean else 0):
            k.box(0, 0, -d, w-.0012, h, 0, ('cloth', rgb(*c)), 'db')
            if r.random() < .5:
                k.box(.002, h*.72, 0, w-.0032, h*.80, .0006, ('gilt') if r.random() < .5 else ('gloss', rgb(222, 212, 184)), 'b')
        x += w


for _i in range(4):
    def _row(k, i=_i):
        row_of_books(k, .60, .26, 40+i)
    _row.__name__ = f'books{_i}'
    thing(_row)


@thing
def paper(k):
    """The Courier, folded once, as it lies on a table."""
    k.box(-.15, 0, -.20, .15, .006, .20, ('stucco', rgb(206, 198, 178)), 'd')
    k.lying('courier', -.148, -.198, .148, .198, .0066)


@thing
def scuttle(k):
    k.lathe([(.10, 0), (.13, .02), (.16, .20), (.17, .22)], 14, BRASS, cap=False)
    r = Random(3)
    for i in range(22):
        a, d = r.random()*TAU, .14*math.sqrt(r.random())
        s = r.uniform(.03, .05)
        with k.at(d*math.cos(a), .17+.05*r.random(), d*math.sin(a), r.random()*90, r.random()*60):
            k.box(-s, -s*.7, -s, s, s*.7, s, ('gloss', rgb(20, 20, 22)))
    k.tube([(-.16, .20, 0), (-.13, .34, 0), (0, .40, 0), (.13, .34, 0), (.16, .20, 0)], .006, BRASS, 6)


@thing
def coat(k):
    """A wet coat on a hook."""
    m = dyed('cloth')
    k.lathe([(.16, -.95), (.15, -.6), (.13, -.25), (.10, -.10), (.03, -.02)], 10, m, (0, 0, .09), cap=False)
    for s in (-1, 1):
        k.tube([(s*.09, -.12, .10), (s*.16, -.35, .11), (s*.15, -.68, .12)], [.045, .05, .04], m, 7)


@thing
def umbrella(k):
    k.lathe([(.012, .02), (.03, .12), (.034, .45), (.012, .62)], 9, dyed('cloth'), cap=False)
    k.tube([(0, .6, 0), (0, .80, 0), (.02, .845, 0), (.055, .84, 0), (.065, .80, 0)], .010, DARK, 7)
    k.tube([(0, .03, 0), (0, 0, 0)], .005, STEEL, 5)


@thing
def telephone(k):
    m = dyed('gloss', SHINY)
    k.box(-.09, 0, -.11, .09, .035, .11, m, bevel=.01)
    k.box(-.09, .035, -.08, .09, .06, -.01, m, bevel=.01)
    for i in range(12):
        k.box(-.034+(i % 3)*.026, .036, .005+(i//3)*.022, -.016+(i % 3)*.026, .043, .019+(i//3)*.022, WHITE)
    k.tube([(-.10, .085, -.05), (0, .10, -.05), (.10, .085, -.05)], .017, m, 8)
    for x in (-.10, .10):
        k.lathe([(.026, .058), (.03, .066), (.022, .088)], 10, m, (x, 0, -.05))


@thing
def dart(k):
    """Its point at the origin, flying to -z."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.0004, 0), (.0012, .03), (.0032, .034), (.0034, .075), (.0016, .08), (.0016, .13)], 7, BRASS)
        for a in (0, 90):
            with k.at(0, 0, 0, turn=a):
                k.quads([[(-.017, .118, 0), (.017, .118, 0), (.012, .152, 0), (-.012, .152, 0)]], ('gloss', rgb(190, 30, 34)), two=True)


@thing
def horseshoe(k):
    """Brass off a harness, hung on a strap."""
    k.box(-.018, -.22, 0, .018, 0, .004, ('cloth', rgb(34, 22, 16)))
    for y in (-.05, -.16):
        with k.at(0, y, .004, tilt=90):
            k.lathe([(.040, 0), (.042, .003), (.030, .005), (.028, .002)], 16, BRASS, cap=False)
            k.lathe([(.014, .0), (.014, .004), (0, .006)], 12, BRASS, cap=False)


@thing
def exit_box(k):
    """The green box over a way out (white running man would be too new: words)."""
    k.box(-.17, -.07, 0, .17, .07, .06, WHITE)
    k.box(-.16, -.06, .06, .16, .06, .062, ('gloss', rgb(20, 130, 70), ALWAYS), ao=.12)
