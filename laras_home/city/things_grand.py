"""Small things of the Grand Hotel (places_grand.py): palms, brass, silver, velvet that has seen better behaviour. See room_things.py."""
import math
from random import Random

import numpy as np

import paint_grand  # noqa: F401
from kit import rgb
from room_kit import LIT, SHINY
from room_things import BLACK, BRASS, PI, STEEL, TAU, dyed, thing

GILT = ('gilt', rgb(255, 236, 196))
SILVER = ('chrome', rgb(236, 234, 228))
CHINA = ('gloss', rgb(246, 243, 234), SHINY)
WALNUT, WALNUTD = ('oak', rgb(140, 88, 58), SHINY), ('oak', rgb(92, 56, 40), SHINY)
WINE, SEA = ('cloth', rgb(142, 34, 48)), ('cloth', rgb(74, 124, 112))
LINEN = ('cloth', rgb(246, 244, 238))
FERN = [('gloss', rgb(58, 112, 52)), ('gloss', rgb(76, 136, 62)), ('gloss', rgb(48, 92, 50))]
CRYSTAL = ('stucco', rgb(255, 236, 206), LIT)


def ring(k, r, y, thick, m, n=24, c=(0, 0)):
    k.tube([(c[0]+r*math.cos(TAU*i/n), y, c[1]+r*math.sin(TAU*i/n)) for i in range(n+1)], thick, m, 5, closed=True)


def frond(k, a, long, up, droop, m, leaves=13, wide=.030):
    """A palm leaf from the origin: a rib that bends, leaflets in two rows."""
    c, s = math.cos(a), math.sin(a)
    rib = [(long*t*(1-.10*t), up*t-droop*t*t) for t in np.linspace(0, 1, 5)]
    k.tube([(r*c, y, r*s) for r, y in rib], [.008*(1-.8*i/4) for i in range(5)], m, 3, cap=False)
    q = []
    for i in range(2, leaves+2):
        t = i/(leaves+1.5)
        r, y = long*t*(1-.10*t), up*t-droop*t*t
        l = .30*long*math.sin(PI*min(1., t*.86+.10))
        for side in (-1, 1):
            dx, dz = c*.62-side*s*.78, s*.62+side*c*.78        # forward and outward
            w = wide*.5
            q.append([(r*c-dx*0-c*w, y, r*s-s*w), (r*c+c*w, y, r*s+s*w), (r*c+dx*l*.6+c*w*.8, y-.05*l, r*s+dz*l*.6+s*w*.8), (r*c+dx*l, y-.42*l, r*s+dz*l)])
    k.quads(np.array(q), m, two=True)


@thing
def gr_palm(k):
    """A kentia in a brass tub, taller than the page boy. It has been here longer, too."""
    k.lathe([(.20, 0), (.235, .03), (.245, .20), (.262, .34), (.275, .36), (.262, .372), (.240, .345)], 22, BRASS, cap=False)
    k.lathe([(.258, .352), (0, .362)], 16, 'soil', cap=False)
    for s in (-1, 1):
        k.tube([(s*.262, .27, -.04), (s*.305, .25, 0), (s*.262, .27, .04)], .009, BRASS, 6)
    r = Random(11)
    for i in range(4):                                       # stems, then the heads
        a = TAU*i/4+.4
        x, z, h = .07*math.cos(a), .07*math.sin(a), (.95, .70, 1.15, .82)[i]
        k.tube([(x*.6, .33, z*.6), (x, .33+h*.5, z), (x*1.7, .33+h, z*1.7)], [.020, .015, .011], ('oak', rgb(112, 118, 72)), 6)
        with k.at(x*1.7, .33+h, z*1.7):
            for j in range(5):
                frond(k, a+(j-2)*.98+r.uniform(-.2, .2), r.uniform(.72, .98), r.uniform(.52, .80), r.uniform(.62, .95), FERN[(i+j) % 3], 8, .044)


@thing
def gr_fern(k):
    """A fern for the top of a planter."""
    r = Random(5)
    for i in range(15):
        frond(k, i*2.4, r.uniform(.24, .38), r.uniform(.16, .34), r.uniform(.26, .42), FERN[i % 3], 6, .030)


@thing
def gr_tub(k):
    """A tub chair in sea green, buttoned; brass casters that have made their own way round the carpet."""
    m, wood = SEA, WALNUTD
    for x in (-.24, .24):
        for z in (-.22, .22):
            k.tube([(x, .02, z), (x*.98, .16, z*.98)], [.013, .020], wood, 7)
            k.lathe([(0, 0), (.018, .006), (.018, .030), (0, .036)], 8, BRASS, (x, 0, z), cap=False)
    k.lathe([(.29, .15), (.315, .19), (.315, .33), (.30, .36)], 22, m, cap=False)
    k.lathe([(.285, .345), (.292, .40), (.262, .445), (0, .452)], 22, m, (0, 0, .015), sharp=179, cap=False)
    g = []                                                   # the back goes round from arm to arm
    for i in range(23):
        a = PI*(1.5+1.16*(i-11)/22)
        t = abs(i-11)/11
        top = .80-.17*t**2.2
        c, s = math.cos(a), math.sin(a)
        g.append([(c*.275, .36, s*.275), (c*.262, .52, s*.262), (c*.275, top-.05, s*.275), (c*.310, top, s*.310), (c*.352, top-.05, s*.352), (c*.345, .46, s*.345), (c*.318, .20, s*.318)])
    k.sheet(np.array(g), m, two=True)
    for i in range(5):
        a = PI*(1.5+(i-2)*.17)
        k.lathe([(.013, 0), (.009, .007), (0, .009)], 8, ('cloth', rgb(56, 98, 88)), (.258*math.cos(a), .60, .258*math.sin(a)), cap=False)


@thing
def gr_table(k):
    """A tea table: linen to the shins, folds where it has nowhere to go."""
    n = 48
    def fold(y, r, deep):
        return [((r+deep*math.sin(i*TAU/n*12))*math.cos(TAU*i/n), y, (r+deep*math.sin(i*TAU/n*12))*math.sin(TAU*i/n)) for i in range(n+1)]
    k.lathe([(.405, .716), (.400, .728), (0, .730)], 32, LINEN, cap=False)
    k.sheet(np.array([fold(.722, .404, 0), fold(.60, .418, .010), fold(.42, .430, .022), fold(.24, .440, .030)]), LINEN, two=True)
    k.lathe([(.035, .03), (.030, .24)], 10, WALNUTD, cap=False)
    k.lathe([(.21, 0), (.20, .025), (.04, .05)], 16, WALNUTD, cap=False)


@thing
def gr_stand(k):
    """Three tiers of silver: sandwiches, scones, four small cakes nobody has ever managed."""
    k.tube([(0, .01, 0), (0, .40, 0)], .006, SILVER, 6)
    ring(k, .030, .425, .004, SILVER, 14)
    for y, r in ((.012, .130), (.150, .110), (.285, .088)):
        k.lathe([(0, y-.001), (r*.55, y), (r*.95, y+.004), (r, y+.012), (r*.94, y+.009), (0, y+.007)], 26, CHINA, cap=False)
        k.lathe([(r, y+.0115), (r*1.012, y+.0135), (r, y+.0155)], 26, BRASS, cap=False)
    b, crust = ('gloss', rgb(244, 236, 214)), ('gloss', rgb(118, 168, 92))
    for i in range(6):                                       # crusts off
        a = TAU*i/6
        with k.at(.082*math.cos(a), .021, .082*math.sin(a), turn=-math.degrees(a)+90):
            k.box(-.034, 0, -.012, .034, .012, .012, b)
            k.box(-.034, .012, -.012, .034, .016, .012, crust if i % 2 else ('gloss', rgb(222, 150, 128)))
            k.box(-.034, .016, -.012, .034, .028, .012, b)
    for i in range(4):
        a = TAU*i/4+.4
        k.lathe([(.022, 0), (.024, .016), (.020, .028), (0, .032)], 12, ('gloss', rgb(214, 160, 92)), (.064*math.cos(a), .158, .064*math.sin(a)), cap=False)
    for i, c in enumerate((rgb(236, 158, 172), rgb(92, 56, 40), rgb(244, 214, 110), rgb(246, 240, 226))):
        a = TAU*i/4
        x, z = .046*math.cos(a), .046*math.sin(a)
        k.box(x-.014, .293, z-.014, x+.014, .317, z+.014, ('gloss', c, SHINY), bevel=.003)
        k.lathe([(.005, .317), (.005, .324), (0, .326)], 7, ('gloss', rgb(170, 24, 32), SHINY), (x, 0, z), cap=False)


@thing
def gr_pot(k):
    """Silver plate, dented once, in 1911, by a duke."""
    k.lathe([(.036, 0), (.040, .006), (.030, .014), (.062, .040), (.072, .072), (.060, .102), (.040, .112), (.038, .118), (.014, .130), (.008, .138), (.010, .148), (0, .153)], 22, SILVER, cap=False)
    k.tube([(.060, .060, 0), (.092, .076, 0), (.106, .108, 0), (.118, .116, 0)], [.014, .010, .007, .006], SILVER, 8)
    k.tube([(-.054, .100, 0), (-.090, .110, 0), (-.104, .080, 0), (-.088, .050, 0), (-.064, .052, 0)], .0055, BLACK, 7)


@thing
def gr_cup(k):
    k.lathe([(.030, 0), (.066, .006), (.072, .012), (.064, .009), (0, .007)], 22, CHINA, cap=False)
    k.lathe([(.016, .010), (.020, .014), (.036, .034), (.040, .058), (.037, .056), (.030, .030), (0, .020)], 20, CHINA, cap=False)
    k.lathe([(.0375, .048), (0, .048)], 18, ('gloss', rgb(146, 78, 32), SHINY), cap=False)
    k.lathe([(.0402, .055), (.0408, .058), (.0396, .059)], 20, BRASS, cap=False)
    k.tube([(.036, .048, 0), (.056, .050, 0), (.058, .032, 0), (.034, .024, 0)], .0032, CHINA, 6)


@thing
def gr_bell(k):
    """The bell on the desk. One tap is a request, two are a character."""
    k.lathe([(.046, 0), (.046, .008), (.040, .012)], 22, WALNUTD)
    k.lathe([(.042, .014), (.041, .024), (.032, .044), (.014, .054), (0, .056)], 24, BRASS, cap=False)
    k.lathe([(.0045, .054), (.0045, .064), (.010, .066), (.010, .071), (0, .074)], 12, BRASS, cap=False)


@thing
def gr_lampdesk(k):
    k.lathe([(.075, 0), (.078, .010), (.050, .022), (.016, .040), (.013, .20), (.020, .22), (.012, .24), (.012, .33)], 18, BRASS, cap=False)
    k.lathe([(.125, .27), (.070, .40)], 22, ('cloth', rgb(250, 214, 150), LIT), cap=False)
    k.lathe([(.0698, .400), (.1248, .27)], 22, ('cloth', rgb(250, 214, 150), LIT), cap=False)       # and from within
    k.lathe([(.126, .268), (.128, .274), (.124, .276)], 22, BRASS, cap=False)


@thing
def gr_key(k):
    """A room key on a brass pear too heavy to walk off with."""
    k.lathe([(0, -.092), (.012, -.086), (.015, -.070), (.008, -.050), (.003, -.040), (0, -.038)], 10, BRASS, cap=False)
    ring(k, .008, -.030, .0014, STEEL, 10)
    k.box(-.0022, -.030, -.0015, .0022, 0, .0015, STEEL)
    k.box(-.0022, -.030, -.0015, .010, -.024, .0015, STEEL)


@thing
def gr_chandelier(k):
    """Two crowns of candles that have been electric since 1902, chains of glass between them."""
    k.tube([(0, 0, 0), (0, -.62, 0)], .009, GILT, 6)
    k.lathe([(.02, -.05), (.08, -.03), (.09, 0)], 18, GILT, cap=False)
    k.lathe([(0, -1.36), (.03, -1.33), (.05, -1.28), (.02, -1.22), (.024, -.80), (.06, -.74), (.03, -.66), (.012, -.60)], 16, GILT, cap=False)
    for r, y, n in ((.56, -1.06, 12), (.32, -.74, 6)):
        ring(k, r, y, .012, GILT, 24)
        for i in range(n):
            a = TAU*i/n
            c, s = math.cos(a), math.sin(a)
            k.tube([(.02*c, y-.12, .02*s), (r*.5*c, y-.18, r*.5*s), (r*.95*c, y-.06, r*.95*s), (r*1.08*c, y+.03, r*1.08*s)], .0075, GILT, 4)
            k.lathe([(.009, .024), (.034, .034), (.012, .040), (.011, .110)], 7, ('gloss', rgb(246, 238, 214)), (r*1.08*c, y, r*1.08*s), cap=False)
            k.lathe([(.009, .112), (.017, .134), (0, .176)], 6, CRYSTAL, (r*1.08*c, y, r*1.08*s), ao=1., cap=False)
            for j in range(1, 3):                            # drops
                t = a+TAU/n*j/3
                sag = .10*math.sin(PI*j/3)
                k.lathe([(0, -.030), (.0085, -.012), (0, .006)], 4, STEEL, (r*math.cos(t), y-.02-sag, r*math.sin(t)), cap=False)
                k.tube([(r*math.cos(t), y, r*math.sin(t)), (r*math.cos(t), y-.022-sag, r*math.sin(t))], .0024, GILT, 3, cap=False)
    for i in range(12):
        a = TAU*(i+.5)/12
        path = []
        for t in np.linspace(0, 1, 6):
            x, y = .32+.24*t, -.74-.32*t-.16*math.sin(PI*t)
            path.append((x*math.cos(a), y, x*math.sin(a)))
            k.lathe([(0, -.015), (.011, 0), (0, .015)], 4, STEEL, path[-1], cap=False)
        k.tube(path, .003, GILT, 3, cap=False)


@thing
def gr_bracket(k):
    """Two candles on the wall."""
    k.box(-.045, -.14, 0, .045, .14, .018, GILT, 'b', bevel=.008)
    for s in (-1, 1):
        k.tube([(0, -.05, .02), (s*.05, -.09, .08), (s*.12, -.06, .11), (s*.13, 0, .11)], .008, GILT, 6)
        k.lathe([(0, -.004), (.026, 0), (.030, .006), (.011, .010), (.010, .075)], 10, ('gloss', rgb(246, 238, 214)), (s*.13, 0, .11), cap=False)       # closed below: one looks up at it
        k.lathe([(.060, .080), (.036, .165)], 14, ('cloth', rgb(250, 206, 142), LIT), (s*.13, 0, .11), cap=False)
        k.lathe([(.035, .164), (.058, .080)], 14, ('cloth', rgb(250, 206, 142), LIT), (s*.13, 0, .11), cap=False)


@thing
def gr_post(k):
    """A brass post for the rope."""
    k.lathe([(.15, 0), (.155, .012), (.13, .026), (.03, .046), (.020, .07), (.018, .86), (.028, .88), (.022, .90), (.034, .925), (.030, .955), (0, .972)], 18, BRASS, cap=False)


@thing
def gr_trolley(k):
    """The luggage cart: a birdcage of brass on a red carpet, for people who travel with hats."""
    k.box(-.58, .20, -.30, .58, .245, .30, ('cloth', rgb(126, 26, 36)), bevel=.012)
    k.box(-.60, .175, -.32, .60, .205, .32, BRASS, bevel=.01)
    for x in (-.50, .50):
        for z in (-.24, .24):
            with k.at(x, .068, z, roll=90):
                k.lathe([(0, -.020), (.066, -.016), (.066, .016), (0, .020)], 16, BLACK, cap=False)
            k.box(x-.012, .10, z-.028, x+.012, .18, z+.028, BRASS)
        k.tube([(x, .24, -.25), (x, 1.40, -.25), (x*.92, 1.66, -.17), (x*.86, 1.76, 0), (x*.92, 1.66, .17), (x, 1.40, .25), (x, .24, .25)], .016, BRASS, 8)
    k.tube([(-.43, 1.76, 0), (.43, 1.76, 0)], .016, BRASS, 8)


@thing
def gr_case(k):
    """A suitcase that has been somewhere: straps, corners, a label or two."""
    m = dyed('cloth')
    k.box(-.31, 0, -.095, .31, .43, .095, m, bevel=.02)
    k.box(-.315, .20, -.102, .315, .215, .102, BLACK)
    for x in (-.17, .17):
        k.box(x-.018, -.002, -.099, x+.018, .434, .099, ('cloth', rgb(92, 58, 36)))
        k.box(x-.024, .25, .097, x+.024, .29, .103, BRASS)
    k.tube([(-.06, .432, 0), (-.045, .468, 0), (.045, .468, 0), (.06, .432, 0)], .010, ('cloth', rgb(70, 44, 30)), 7)
    k.box(.02, .06, .096, .11, .13, .0985, ('gloss', rgb(228, 214, 170)))


@thing
def gr_hatbox(k):
    m = dyed('gloss')
    k.lathe([(.18, 0), (.18, .17)], 24, m, cap=False)
    k.lathe([(.188, .165), (.188, .215), (.184, .222), (0, .222)], 24, m, cap=False)
    k.tube([(-.18, .20, 0), (-.10, .32, 0), (.10, .32, 0), (.18, .20, 0)], .005, WINE, 6)


@thing
def gr_piano(k):
    """A grand for the Grand. Black, two metres, tuned on Thursdays."""
    m = ('gloss', rgb(16, 16, 18), SHINY)
    out = [(-.74, .66), (.74, .66), (.74, .10), (.70, -.30), (.52, -.62), (.40, -.95), (.22, -1.22), (-.10, -1.34), (-.46, -1.26), (-.70, -1.0), (-.74, -.60)]
    n = len(out)
    for a, b in zip(out, out[1:]+out[:1]):
        dx, dz = b[0]-a[0], b[1]-a[1]
        l = math.hypot(dx, dz)
        nx, nz = -dz/l, dx/l
        if nx*(a[0]+b[0])/2+nz*((a[1]+b[1])/2+.3) < 0:
            nx, nz = -nx, -nz
        k.quads([[(a[0], .66, a[1]), (b[0], .66, b[1]), (b[0], .96, b[1]), (a[0], .96, a[1])]], m, two=True)
    k.slab([(x, z) for x, z in out], .665, m, up=False)
    k.slab(out, .67, m)
    k.slab([(x*.97, -.30+(z+.30)*.97) for x, z in out if z < .15]+[(-.70, .12), (.70, .12)], .90, ('gilt', rgb(200, 160, 90)))
    with k.at(-.74, .965, 0, roll=32):                       # the lid, open to the room
        lid = [(0, .14), (1.42, .14), (1.42, .10), (1.38, -.30), (1.20, -.62), (1.08, -.95), (.92, -1.22), (.62, -1.34), (.26, -1.26), (.03, -1.0), (0, -.60)]
        k.slab(lid, .02, m)
        k.slab(lid, 0, m, up=False)
        k.quads([[(*a[:1], 0, a[1]), (*b[:1], 0, b[1]), (*b[:1], .02, b[1]), (*a[:1], .02, a[1])] for a, b in zip(lid, lid[1:]+lid[:1])], m, two=True)
    k.tube([(.60, .95, -.30), (.42, 1.66, -.34)], .010, m, 6)
    k.box(-.74, .70, .14, .74, .74, .68, m, bevel=.008)
    k.box(-.66, .745, .50, .66, .762, .655, ('gloss', rgb(246, 243, 232), SHINY))
    k.boxes([(-.66+i*.0254+.0245, .7625, .50, -.66+i*.0254+.0256, .764, .655) for i in range(51)], ('gloss', rgb(120, 116, 108)))
    k.boxes([(-.66+i*.0254+.018, .762, .50, -.66+i*.0254+.032, .775, .595) for i in range(51) if i % 7 not in (2, 6)], m)
    k.box(-.74, .74, .44, .74, .98, .49, m, bevel=.006)
    for s in (-1, 1):
        k.box(s*.70-.04, .74, .48, s*.70+.04, .84, .68, m, bevel=.01)
    with k.at(0, .985, .40, tilt=-18):                       # what is being played
        k.box(-.24, 0, 0, .24, .26, .012, m)
        k.box(-.15, .015, .012, .15, .235, .016, ('gloss', rgb(238, 232, 214)))
        k.boxes([(-.13, .04+i*.032, .0162, .13, .043+i*.032, .0182) for i in range(6)], ('gloss', rgb(110, 106, 100)))
    for x, z in ((-.62, .40), (.62, .40), (-.12, -1.02)):
        k.lathe([(.040, .06), (.036, .30), (.060, .60), (.064, .665)], 12, m, (x, 0, z), cap=False)
        k.lathe([(0, 0), (.028, .008), (.028, .05), (0, .058)], 10, BRASS, (x, 0, z), cap=False)
    k.box(-.02, .10, .20, .02, .66, .24, m)
    k.boxes([(-.09+i*.075, .06, .24, -.06+i*.075, .075, .34) for i in range(3)], BRASS)


@thing
def gr_pianostool(k):
    k.box(-.34, .40, -.18, .34, .49, .18, ('cloth', rgb(24, 24, 26), SHINY), bevel=.02)
    for x in (-.30, .30):
        for z in (-.14, .14):
            k.tube([(x, 0, z), (x, .41, z)], [.014, .022], BLACK, 7)


@thing
def gr_longcase(k):
    """Two metres thirty of walnut with a slow opinion."""
    w = WALNUT
    k.box(-.27, 0, -.17, .27, .14, .17, WALNUTD, 'b', bevel=.012)
    k.box(-.25, .14, -.16, .25, .58, .155, w, 'b', bevel=.008)
    k.box(-.27, .56, -.17, .27, .61, .17, WALNUTD, 'b', bevel=.014)
    k.box(-.185, .61, -.13, .185, 1.62, .10, w, 'b')
    k.box(-.125, .70, .098, .125, 1.52, .104, ('gloss', rgb(20, 16, 14), SHINY))
    k.boxes([(-.145, .68, .10, -.125, 1.54, .118), (.125, .68, .10, .145, 1.54, .118), (-.145, .68, .10, .145, .70, .118), (-.145, 1.52, .10, .145, 1.54, .118)], WALNUTD, 'b')
    k.box(-.27, 1.61, -.17, .27, 1.67, .15, WALNUTD, 'b', bevel=.014)
    k.box(-.235, 1.67, -.155, .235, 2.16, .13, w, 'b')
    for s in (-1, 1):
        k.lathe([(.022, 1.67), (.018, 1.72), (.018, 2.10), (.024, 2.16)], 12, WALNUTD, (s*.215, 0, .145), cap=False)
    k.picture('gr_clock', -.18, 1.73, .18, 2.09, .1315)
    k.box(-.28, 2.15, -.17, .28, 2.21, .17, WALNUTD, 'b', bevel=.014)
    k.lathe([(.26, 0), (.20, .05), (0, .10)], 16, w, (0, 2.20, 0), cap=False, arc=1.)
    for x in (-.24, 0, .24):
        k.lathe([(.012, 0), (.026, .022), (.012, .048), (0, .066)], 10, BRASS, (x, 2.21 if x else 2.29, .06), cap=False)


@thing
def gr_pendulum(k):
    """Hangs from the origin."""
    k.box(-.004, -.62, -.002, .004, 0, .002, BRASS)
    with k.at(0, -.66, 0, tilt=90):
        k.lathe([(0, -.006), (.060, -.003), (.060, .003), (0, .008)], 22, BRASS, cap=False)


@thing
def gr_hand_h(k):
    k.box(-.0042, -.012, 0, .0042, .078, .002, BLACK)
    k.lathe([(.010, 0), (.010, .002), (0, .002)], 10, BLACK, (0, .056, 0), cap=False)


@thing
def gr_hand_m(k):
    k.box(-.0026, -.016, .003, .0026, .128, .0045, BLACK)


@thing
def gr_arrow(k):
    """The arrow over the lift; it points up from the origin."""
    k.box(-.006, 0, 0, .006, .30, .004, BRASS)
    k.poly([(-.020, .27, .005), (.020, .27, .005), (0, .335, .005)], BRASS)
    k.lathe([(.024, 0), (.024, .004), (0, .006)], 14, BRASS, cap=False)


@thing
def gr_flowers(k):
    """The arrangement: it takes one woman two hours and a ladder."""
    k.lathe([(.11, 0), (.13, .02), (.07, .07), (.10, .16), (.19, .32), (.22, .42), (.215, .435), (.20, .42)], 26, CHINA, cap=False)
    k.lathe([(.204, .424), (0, .432)], 20, ('gloss', rgb(40, 62, 36)), cap=False)
    for y in (.045, .30):
        r = .095 if y < .1 else .184
        k.lathe([(r, y), (r+.006, y+.006), (r, y+.012)], 26, BRASS, cap=False)
    r = Random(68)
    with k.at(y=.416):
        for i in range(6):
            frond(k, i*2.4, r.uniform(.34, .56), r.uniform(.40, .62), r.uniform(.38, .62), FERN[i % 3], 8, .026)
    for i in range(34):                                      # lilies, roses, whatever the boat brought
        a, t = i*2.39996, math.sqrt((i+.5)/34)
        R, y = .46*t, .56+.52*math.cos(t*1.45)+r.uniform(-.04, .04)
        x, z = R*math.cos(a), R*math.sin(a)
        c = (rgb(250, 246, 232), rgb(236, 128, 140), rgb(250, 214, 178), rgb(178, 40, 56), rgb(248, 240, 220))[i % 5]
        k.tube([(x*.25, .42, z*.25), (x, y, z)], .004, FERN[0], 3, cap=False)
        with k.at(x, y, z, turn=-math.degrees(a)+90, tilt=52*t):
            if i % 3:
                for q, (s, h) in enumerate(((.056, .012), (.034, .028))):
                    k.lathe([(.006, 0), (s*.8, h*.6), (s, h+.012), (s*.72, h+.007), (.006, h*.4+.004)], 7, ('gloss', c), (0, q*.006, 0), cap=False)
                k.lathe([(.013, .030), (0, .046)], 7, ('gloss', c), cap=False)
            else:
                p = []
                for j in range(6):
                    b = TAU*j/6
                    d = (math.cos(b), math.sin(b))
                    e = (-d[1], d[0])
                    p.append([(0, .0, 0), (d[0]*.05-e[0]*.020, .045, d[1]*.05-e[1]*.020), (d[0]*.092, .050, d[1]*.092), (d[0]*.05+e[0]*.020, .045, d[1]*.05+e[1]*.020)])
                k.quads(np.array(p), ('gloss', c), two=True)
                k.tube([(0, .01, 0), (0, .062, 0)], .003, ('gloss', rgb(226, 160, 40)), 4)


@thing
def gr_paperrack(k):
    """Newspapers on sticks, as in Vienna, where the manager once had a nice week."""
    for x in (-.32, .32):
        k.tube([(x, 0, -.14), (x, 1.12, 0)], .015, WALNUTD, 7)
        k.tube([(x, 0, .14), (x, .56, -.06)], .013, WALNUTD, 7)
    for y, z in ((.62, -.055), (.90, -.03), (1.10, 0)):
        k.tube([(-.34, y, z), (.34, y, z)], .012, WALNUTD, 7)
    for i in range(4):
        y, z = (1.08, .82)[i // 2], (.03, .0)[i // 2]
        x0 = -.28+(i % 2)*.30
        k.tube([(x0-.02, y, z+.02), (x0+.29, y, z+.02)], .008, WALNUT, 6)
        k.box(x0, y-.40, z+.014, x0+.25, y-.004, z+.028, ('gloss', rgb(226, 220, 204)))
        k.boxes([(x0+.02, y-.10-j*.026, z+.0282, x0+.23, y-.09-j*.026, z+.0288) for j in range(9)], ('gloss', rgb(130, 126, 118)))
        k.box(x0+.02, y-.07, z+.0282, x0+.23, y-.035, z+.0290, ('gloss', rgb(40, 38, 38)))


@thing
def gr_trolleycake(k):
    """The cake trolley. It squeaks at exactly the tables that said no."""
    for y in (.30, .80):
        k.box(-.42, y, -.25, .42, y+.022, .25, WALNUT, bevel=.006)
        k.boxes([(-.42, y+.022, -.25, .42, y+.05, -.24), (-.42, y+.022, .24, .42, y+.05, .25)], BRASS, 'd')
    for x in (-.39, .39):
        for z in (-.22, .22):
            k.tube([(x, .09, z), (x, .86, z)], .011, BRASS, 7)
            with k.at(x, .055, z, roll=90):
                k.lathe([(0, -.012), (.054, -.010), (.054, .010), (0, .012)], 14, BLACK, cap=False)
    k.tube([(.39, .86, -.22), (.50, .92, -.22), (.50, .92, .22), (.39, .86, .22)], .011, BRASS, 7)


@thing
def gr_sofa(k):
    """A chesterfield in wine-red hide for two who are not speaking, or three who are."""
    m = ('cloth', rgb(120, 34, 40), SHINY)
    for x in (-.86, .86):
        for z in (-.30, .30):
            k.lathe([(.020, 0), (.034, .03), (.028, .10)], 10, WALNUTD, (x, 0, z), cap=False)
    k.box(-.92, .09, -.38, .92, .30, .38, m, bevel=.03)
    for i in range(3):
        k.box(-.72+i*.48, .29, -.24, -.72+(i+1)*.48-.008, .45, .39, m, bevel=.04)
    k.box(-.92, .28, -.40, .92, .70, -.22, m, bevel=.03)
    k.tube([(-.94, .72, -.33), (.94, .72, -.33)], .095, m, 14)
    for s in (-1, 1):
        k.box(s*.83-.10, .28, -.38, s*.83+.10, .64, .38, m, bevel=.03)
        k.tube([(s*.85, .66, -.34), (s*.85, .66, .40)], .098, m, 14)
    for j in range(2):
        for i in range(10):
            k.lathe([(.013, 0), (.008, .006), (0, .008)], 7, ('cloth', rgb(84, 22, 28), SHINY), (-.66+i*.146+(j*.073), .50+j*.10, -.216), cap=False)


@thing
def gr_low(k):
    """A low table with a brass edge, for hats, papers and elbows."""
    k.box(-.46, .40, -.28, .46, .43, .28, WALNUT, bevel=.006)
    k.box(-.47, .395, -.29, .47, .42, .29, BRASS)
    for x in (-.40, .40):
        for z in (-.22, .22):
            k.tube([(x, 0, z), (x, .40, z)], [.013, .022], WALNUTD, 7)


def stair_post(k):
    """Octagonal plinth, fluted shaft and a brass pineapple in a cup."""
    wood = ('oak', rgb(211, 157, 116), SHINY)
    k.lathe([(.126, 0), (.126, .046), (.109, .068), (.107, .21), (.12, .238), (.12, .26),
             (.076, .32), (.055, .39), (.07, .63), (.052, .74), (.094, .80), (.094, .978),
             (.108, .998), (.105, 1.018), (.064, 1.045)], 12, wood, a0=PI/12)
    for r, y in ((.121, .249), (.077, .32), (.094, .811), (.107, 1.009)):
        ring(k, r, y, .009, BRASS, 12)
    for a in np.arange(8)*PI/4:
        with k.at(turn=math.degrees(a)):
            k.tube([(0, .40, .054), (0, .63, .069), (0, .72, .054)], .006, GILT, 4)
    k.lathe([(.061, 1.037), (.074, 1.054), (.048, 1.078), (.080, 1.12), (.072, 1.18),
             (.049, 1.217), (.021, 1.231), (0, 1.26)], 16, BRASS, cap=False)
    for i in range(8):
        with k.at(turn=45*i):
            k.tube([(0, 1.063, .056), (0, 1.115, .081), (0, 1.186, .071)], [.011, .013, .001], wood, 5)


def stair_table(k):
    """Two drawers, tapered legs with brass socks, green marble top."""
    for x in (-.46, .46):
        for z in (.12, .39):
            k.lathe([(.023, .04), (.024, .09), (.041, .49), (.029, .52), (.048, .56), (.042, .63)], 10, WALNUT, (x, 0, z))
            k.lathe([(.030, 0), (.030, .025), (.022, .035), (.025, .075)], 10, BRASS, (x, 0, z))
    k.box(-.51, .62, .079, .51, .787, .43, WALNUTD)
    for x in (-.247, .247):
        k.box(x-.23, .64, .43, x+.23, .766, .449, WALNUT, 'b', bevel=.008)
        with k.at(x, .705, .449, tilt=90):
            k.lathe([(.026, 0), (.026, .01), (.01, .014), (.019, .034), (0, .044)], 10, BRASS)
    k.box(-.55, .787, .05, .55, .802, .46, GILT)
    k.box(-.56, .802, .04, .56, .846, .47, ('gloss', rgb(50, 89, 78), SHINY), bevel=.012)
    k.put('gr_lampdesk', .31, .846, .25, scale=1.12)
    k.put('gr_flowers', -.21, .846, .282, scale=.49)
