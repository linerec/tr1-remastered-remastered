"""The ironmonger's stock, and what was left on the roofs. Local metres, +z out."""
from math import cos, pi, sin

import numpy as np

from kit import Kit, M, rgb
from pack import CHNK, MESH, THING, VERTEX

IRON = 'gloss', rgb(51, 64, 65)
EDGE = 'steel', rgb(175, 167, 145)
OX = 'rust', rgb(187, 121, 85)
OAK = 'oak', rgb(174, 136, 94)
RED = 'gloss', rgb(166, 53, 39)
CREAM = 'cloth', rgb(235, 224, 192)
SEA = 'gloss', rgb(43, 105, 109)
GREEN = 'cloth', rgb(76, 119, 45)
FINDS = ('wireless', 'pigeon_loft', 'weathercock', 'tomatoes', 'telescope', 'ginger_cat', 'football', 'kite',
         'sailing_dinghy', 'violin_case', 'tea_tray', 'windmill', 'bee_skep', 'watering_can', 'seedlings', 'paint_tins',
         'railway_lantern', 'dovecote', 'toy_plane', 'deckchair')


def globe(k, x, y, z, r, paint, height=1.):
    k.lathe([(r*cos(a*pi/6), y+height*r*sin(a*pi/6)) for a in range(-3, 4)], 9 if k.fine else 6, paint, (x, 0, z))


def upright(k, style, h, lod):
    fine = lod == 0
    if style == 'drain':
        if lod == 2:
            k.box(-.06, 0, -.06, .06, h, .06, IRON, 'ud')
            return
        k.lathe([(.063, 0), (.063, h)], 10 if fine else 5, 'gloss', cap=False)
        for y in np.arange(.32, h, 2.1):
            k.lathe([(.07, y-.06), (.086, y-.044), (.086, y+.045), (.078, y+.063)], 9 if fine else 5, OX, cap=False)
            k.box(-.105, y-.034, -.23, .105, y+.034, 0, IRON, 'b')
            if fine:
                k.lathe([(.089, y+.015), (.089, y+.036)], 10, EDGE, cap=False)
                for x in (-.1, .1):
                    k.tube([(x, y, -.1), (x, y, .044)], .022, 'steel', 6)
        k.lathe([(.064, h-.29), (.155, h-.14), (.155, h-.045), (.17, h-.04), (.17, h)], 9 if fine else 5, IRON)
        if fine:
            k.tube([(0, .16, 0), (0, .06, .055), (0, 0, .18)], .065, IRON, 9)
        return
    if style == 'fall':
        k.lathe([(.028, 0), (.028, h)], 5, 'steel')
        if fine:
            for i, y in enumerate(np.arange(.07, h, .11)):
                with k.at(y=y, turn=i*90):
                    k.tube([(.039*cos(i*pi/4), .076*sin(i*pi/4), 0) for i in range(8)], .013, EDGE, 4, closed=True)
        return
    wood, stage = style == 'trellis', style == 'stage'
    paint = OAK if wood else IRON
    w = .49 if wood else .34
    for x in (-w, w):
        k.box(x-.03, 0, -.04, x+.03, h, .04, paint, 'ud')
        if fine:
            for y in np.arange(.3, h-.04, 1.65):
                k.box(x-.055, y-.048, -.34, x+.055, y+.048, 0, OX, 'b')
                k.tube([(x, y, 0), (x, y, .065)], .024, EDGE)
    for i, y in enumerate(np.arange(.25, h, .3 if wood else .295)):
        if wood:
            for s in (-1, 1):
                k.tube([(-w, y, .02*s), (w, min(y+s*.44, h), .02*s)], .024, paint, 4)
            if fine and i % 2:
                globe(k, w-.08, y, .04, .095, GREEN, 1.8)
        elif lod:
            k.box(-w, y-.022, -.02, w, y+.022, .02, 'steel', 'b')
        else:
            k.tube([(-w, y, 0), (w, y, 0)], .025, 'steel', 7)
            k.tube([(-.17, y+.003, 0), (.13, y+.003, 0)], .026, EDGE, 7)
    if stage or style == 'escape':
        width = 2.6 if stage else 1.32
        for s in (-1, 1):
            k.tube([(s*width, 0, .56), (s*width, h, .56)], .045, 'steel')
        for i, y in enumerate(np.arange(2.35, h, 2.35)):
            for z in (-.12, .5):
                k.box(-width, y-.08, z, width, y, z+.18, OAK if stage else 'steel')
            for s in (-1, 1):
                k.tube([(s*width, y-1., .56), (s*width, y, -.29)], .037, OX)
                k.tube([(s*width, y, .56), (s*width, y, -.3)], .05, IRON)
                k.box(min(s*width, s*.43), y-.055, .04, max(s*width, s*.43), y, .5, 'planks' if stage else IRON)
                if fine:
                    k.tube([(s*width, y+.04, .54), (s*.57, y+.04, .54)], .021, EDGE)
            if stage:
                k.tube([(-width, y-2.35, .59), (width, y, .59)], .027, 'steel')


def span(k, style, slope, lod):
    # The bearing between the two eyes is four metres on the pattern.
    h = slope*4
    if style == 'boards':
        with k.at(roll=np.degrees(np.arctan(slope)), scale=(np.hypot(1., slope), 1., 1.)):
            boards(k)
        return
    if style == 'post':
        k.lathe([(.066, -1.25), (.066, .02), (.079, .04), (.079, .11)], 7, IRON)
        k.lathe([(.17, -1.25), (.17, -1.15)], 8, OX)
        return
    k.tube([(0, 0, 0), (2, h*.5-.038, 0), (4, h, 0)], .025, IRON, 7 if k.fine else 4)
    for x, y in ((0, 0), (4, h)):
        k.box(x-.038, y-.16, -.08, x+.038, y+.052, .08, OX)
        if k.fine:
            k.tube([(x-.09, y, 0), (x+.09, y, 0)], .041, EDGE, 8)
    if style in ('linen', 'flags'):
        for i in range(3 if style == 'linen' else 9):
            x = .6+(.97 if style == 'linen' else .32)*i
            y = x*slope-.04
            w, l = (.35, (.56, .88, .71)[i]) if style == 'linen' else (.142, .36)
            p = [(x-w, y-w*slope, 0), (x+w, y+w*slope, 0)]
            p += [(x+w, y-l, .13), (x-w, y-l+.04, .17)] if style == 'linen' else [(x-.02, y-l, .12)]
            for q in (p, p[::-1]):
                k.poly(q, (CREAM, SEA, RED)[i % 3])
            if k.fine:
                k.box(x-w, y-.05, -.012, x-w+.024, y+.046, .023, OAK)


def boards(k):
    for side in (-1, 1):
        a, b = sorted((.014*side, .34*side))
        k.box(-.12, -.083, a, 4.12, 0, b, OAK if side > 0 else 'planks')
    for x in (.08, 3.92):
        k.box(x-.07, -.14, -.38, x+.07, -.078, .38, IRON)
        if k.fine:
            for z in (-.22, .22):
                k.lathe([(.021, 0), (.021, .011)], 6, 'steel', (x, 0, z))


def bracket(k, style):
    for x in (-.74, .74):
        k.box(x-.06, -.74, -.07, x+.06, .09, .06, IRON)
        k.tube([(x, -.7, 0), (x, 0, .86), (x, 0, 0)], .048, 'steel')
        if k.fine:
            k.tube([(x, -.22, .09), (x, -.21, .58)], .023, OX)
    k.tube([(-.82, 0, .86), (.82, 0, .86)], .045, EDGE)
    if style == 'lamp':
        k.lathe([(.065, -.42), (.16, -.33), (.13, -.12)], 6, 'lamp', (.65, 0, .86))
        k.lathe([(.21, -.12), (.062, -.06), (.046, 0)], 6, IRON, (.65, 0, .86))
    else:
        k.box(-.79, -.15, .63, .79, -.055, .88, OAK)
        with k.at(.63, -.16, .86, tilt=90):
            k.lathe([(.13, -.03), (.13, .03)], 10, OX)


def find(k, name, lod):
    if lod == 2:
        k.box(-.22, .01, -.16, .22, .33, .16, OAK, 'd')
        return
    if name in ('wireless', 'deckchair'):
        for x in (-.32, .32):
            for z in (-1, 1):
                k.tube([(x, .02, .47*z), (x, .64, -.4*z)], .025, OAK)
            k.tube([(x, .3, .05), (x, .98, -.55)], .03, OAK)
        for y, z in ((.98, -.55), (.54, .39), (.3, .05)):
            k.tube([(-.345, y, z), (.345, y, z)], .026, OAK)
        for x in (-.32, .32):
            k.tube([(x, .64, .4), (x, .51, -.22)], .027, OAK)
            k.tube([(x, .54, .39), (x, .64, .4)], .026, OAK)
            if k.fine:
                for y, z in ((.29, .05), (.64, .4), (.54, .39)):
                    globe(k, x, y, z, .034, 'gilt')
        for i in range(7):
            x = -.315+i*.09
            for z, y in ((-.55, .98), (.39, .54)):
                p = [(x, .3, .05), (x+.09, .3, .05), (x+.09, y, z), (x, y, z)]
                for q in (p, p[::-1]):
                    k.poly(q, CREAM if i%2 else SEA)
        if name == 'wireless':
            k.box(.48, 0, 0, .99, .34, .2, IRON)
            k.box(.52, .05, .2, .79, .3, .21, 'rubber')
            if k.fine:
                for l in range(10):
                    k.box(.529, .061+.023*l, .21, .782, .07+.023*l, .221, EDGE, 'b')
                k.tube([(.53, .33, .1), (.57, .43, .1), (.82, .43, .1), (.86, .33, .1)], .014, OAK)
                k.box(.81, .286, .203, .968, .316, .216, 'gilt')
                for l in range(7):
                    k.box(.824+.02*l, .29, .217, .828+.02*l, .308, .22, IRON)
                for x in (.55, .9):
                    k.box(x, -.01, .015, x+.045, .02, .18, 'rubber')
            k.tube([(.9, .33, .1), (1.15, .89, .1)], .009, EDGE)
            for y in (.11, .23):
                globe(k, .89, y, .21, .042, 'gilt')
    elif name in ('pigeon_loft', 'dovecote'):
        y = .42 if name == 'pigeon_loft' else 1.
        k.box(-.08, 0, -.08, .08, y, .08, OAK)
        k.box(-.47, y, -.26, .47, y+.51, .26, 'boards')
        k.box(-.54, y+.02, .23, .54, y+.07, .45, OAK)
        for s in (-1, 1):
            k.tube([(0, y-.34, 0), (s*.39, y, 0)], .036, OAK, 4)
            k.box(s*.44-.02, y, .26, s*.44+.02, y+.49, .29, SEA)
            k.box(s*.44-.032, y+.44, .275, s*.44+.032, y+.475, .313, EDGE)
        k.box(-.25, 0, -.14, .25, .052, .14, OAK)
        k.box(-.042, y+.74, -.35, .042, y+.815, .35, RED)
        for x in (-.27, 0, .27):
            with k.at(x, y+.22, .26, tilt=90):
                k.lathe([(.098, 0), (.098, .02)], 10, 'rubber')
        for s in (-1, 1):
            with k.at(s*.25, y+.63, 0, roll=-s*25):
                k.box(-.32, -.043, -.34, .32, .02, .36, RED)
    elif name in ('weathercock', 'windmill'):
        k.tube([(0, 0, 0), (0, 1.38, 0)], .034, 'steel')
        k.lathe([(.25, 0), (.06, .32)], 8, 'copper')
        globe(k, 0, 1.32, 0, .09, 'gilt')
        if name == 'weathercock':
            k.tube([(-.59, 1., 0), (.57, 1., 0)], .029, 'gilt')
            globe(k, .04, 1.55, 0, .19, IRON, .86)
            globe(k, .21, 1.72, 0, .094, RED)
            k.tube([(.13, 1.49, 0), (.21, 1.71, 0)], [.093, .074], IRON)
            k.tube([(.257, 1.718, 0), (.397, 1.69, 0)], [.044, .004], 'gilt')
            for i in range(3):
                globe(k, .14+.051*i, 1.8, 0, .031, RED, 1.62)
            for z in (-.086, .086):
                globe(k, .237, 1.746, z, .016, 'gilt')
            for x in (-.08, .08):
                k.tube([(x, 1.27, 0), (x, 1.46, 0)], .019, 'gilt')
            k.poly([(.45, .9, 0), (.68, 1., 0), (.45, 1.1, 0)], 'gilt')
            k.tube([(-.34, .89, 0), (-.51, 1., 0), (-.34, 1.11, 0)], .026, 'gilt')
            for i in range(3):
                k.tube([(-.07, 1.52, 0), (-.33, 1.71+.07*i, 0), (-.48, 1.54+.09*i, 0)], .03, IRON)
        else:
            for i in range(6):
                with k.at(0, 1.32, .09, roll=60*i):
                    k.box(0, .06, 0, .13, .52, .035, RED if i%2 else CREAM)
    elif name in ('tomatoes', 'seedlings'):
        k.box(-.59, 0, -.23, .59, .26, .23, OAK)
        k.box(-.57, .26, -.21, .57, .28, .21, 'soil')
        for x in (-.56, .56):
            k.box(x-.046, .01, -.245, x+.046, .286, .245, OAK)
            for y in (.06, .22):
                globe(k, x, y, .249, .013, EDGE)
        for j, x in enumerate((-.36, 0, .36)):
            h = (.91, 1.14, 1.)[j]
            k.tube([(x, .28, -.063), (x+.05, h, -.063)], .014, OAK)
            k.tube([(x-.04, .28, .04), (x, .56, .074), (x+.03, h-.06, 0)], .013, GREEN)
            for i in range(4):
                y = .39+i*(h-.53)/4
                s = (-1)**(i+j)
                k.tube([(x, y, .052), (x+.13*s, y+.064, .13)], .009, GREEN)
                if k.fine:
                    for turn in (0, 110, 220):
                        with k.at(x+.09*s, y+.056, .1, turn=turn+j*23, roll=15*i):
                            p = [(0, 0, 0), (.067, .057, -.044), (.16, .033, 0), (.071, .055, .047)]
                            k.poly(p, GREEN)
                            k.poly(p[::-1], ('cloth', rgb(105, 148, 49)))
                else:
                    globe(k, x+.08*s, y+.056, .078, .11, GREEN, .61)
                if name == 'tomatoes':
                    globe(k, x+.09*s, y+.001, .136, .046, RED if i != 3 else ('gloss', rgb(212, 113, 42)))
                    globe(k, x+.09*s, y+.044, .136, .026, GREEN, .53)
    elif name in ('telescope', 'toy_plane'):
        if name == 'telescope':
            for t in (0, 120, 240):
                with k.at(turn=t):
                    k.tube([(.41, .02, 0), (0, 1.07, 0)], .027, OAK)
                    k.tube([(.41, .015, 0), (.38, .13, 0)], .042, IRON)
                    k.tube([(0, .56, 0), (.21, .55, 0)], .018, 'gilt')
            k.lathe([(.114, .53), (.114, .58)], 8, OAK)
            k.lathe([(.1, 1.), (.1, 1.08), (.062, 1.12)], 9, 'gilt')
            globe(k, 0, 1.12, 0, .077, IRON)
            with k.at(0, 1.16, 0, roll=23.3):
                for a, b, r, colour in ((-.65, -.51, .044, IRON), (-.51, -.24, .059, 'gilt'),
                                          (-.24, .66, .097, 'gilt'), (.66, .79, .128, IRON),
                                          (.79, .796, .107, SEA)):
                    k.tube([(a, 0, 0), (b, 0, 0)], r, colour, 12)
                for x in (-.24, .05, .59):
                    k.tube([(x, 0, 0), (x+.033, 0, 0)], .104, IRON, 12)
        else:
            k.tube([(0, .1, -.44), (0, .1, .42)], [.039, .1], RED)
            for z, w in ((-.32, .24), (.1, .73)):
                k.box(-w, .12, z-.081, w, .155, z+.09, CREAM)
            k.box(-.02, .1, -.43, .02, .28, -.26, RED)
            k.tube([(0, .09, .43), (0, .09, .486)], .027, EDGE)
            k.tube([(-.21, .045, .45), (.21, .135, .45)], .016, OAK)
            globe(k, 0, .165, -.05, .082, SEA, .75)
            for x in (-.62, .62):
                k.box(x-.028, .155, .019, x+.028, .158, .19, RED)
    elif name == 'football':
        globe(k, 0, .126, 0, .126, CREAM)
        for turn in range(0, 360, 60):
            with k.at(turn=turn):
                k.tube([(0, .126, .114), (0, .126, .129)], .041, IRON, 5)
    elif name == 'kite':
        for i in range(4):
            with k.at(0, .07, 0, roll=0, turn=90*i):
                p = [(0, 0, 0), (.44, -.04, 0), (0, -.04, .44)]
                k.poly(p[::-1], SEA if i%2 else RED)
                k.tube([(0, .01, 0), (.44, -.035, 0)], .014, OAK)
        k.tube([(0, .04, .44), (-.14, .02, .57), (.16, .03, .73)], .012, CREAM)
    elif name == 'sailing_dinghy':
        k.box(-.5, .01, -.18, .5, .16, .18, RED)
        k.tube([(0, .16, 0), (0, 1., 0)], .018, OAK)
        for x in (-.39, .47):
            p = [(x, .19, 0), (0, .2, 0), (0, .94, 0)]
            for q in (p, p[::-1]):
                k.poly(q, CREAM)
    elif name == 'violin_case':
        for x, r in ((-.24, .22), (.07, .16)):
            k.lathe([(r, 0), (r, .124), (r*.93, .15)], 12, IRON, (x, 0, 0))
        k.box(.13, 0, -.075, .58, .14, .075, IRON)
        k.box(.05, .036, .16, .16, .084, .18, 'gilt')
    elif name == 'tea_tray':
        k.box(-.38, 0, -.26, .38, .034, .26, OAK)
        globe(k, 0, .171, 0, .139, SEA)
        k.tube([(.1, .15, 0), (.2, .244, 0)], [.044, .027], SEA)
        k.tube([(-.076, .246, 0), (-.184, .254, 0), (-.218, .186, 0), (-.11, .099, 0)], .018, SEA)
        k.lathe([(.102, .266), (.103, .288), (.026, .316), (.026, .333)], 12, SEA)
        for x in (-.22, .22):
            k.lathe([(.075, .034), (.09, .044), (.044, .051), (.061, .15)], 10, CREAM, (x, 0, .13))
            k.lathe([(.054, .148), (.054, .151)], 10, OAK, (x, 0, .13))
            k.tube([(x+.05, .13, .13), (x+.089, .13, .13), (x+.089, .084, .13), (x+.05, .08, .13)], .009, CREAM)
    elif name == 'bee_skep':
        for i in range(9):
            r = .29-.0029*i*i
            k.lathe([(r, i*.068), (r+.02, i*.068+.04), (r, i*.068+.071)], 11, OAK)
        k.box(-.06, .04, .28, .06, .1, .32, IRON)
    elif name == 'railway_lantern':
        k.lathe([(.19, 0), (.19, .09), (.11, .14), (.11, .32), (.17, .37), (.06, .45)], 9, IRON)
        globe(k, 0, .215, 0, .145, RED)
        k.tube([(-.16, .32, 0), (0, .61, 0), (.16, .32, 0)], .019, EDGE)
    else:
        for x in ((0.,) if name == 'watering_can' else (-.28, 0., .28)):
            k.lathe([(.114, 0), (.121, .23), (.127, .26)], 10, SEA if x == 0 else RED, (x, 0, 0))
            k.tube([(x-.12, .21, 0), (x, .39, 0), (x+.12, .21, 0)], .014, EDGE)
        if name == 'watering_can':
            k.tube([(.1, .05, 0), (.33, .31, 0)], [.038, .02], SEA)
            globe(k, .34, .32, 0, .046, 'gilt')


def pattern(key, lod):
    style, measure = key
    k = Kit(lod == 0)
    if style == 'wheel_steps':
        # The wheel itself turns. Bolt the service ladder only to the two stationary A frames.
        for side in (-1, 1):
            for s in (-1, 1):
                a = np.array([side*7.86, 0., s*6.31])
                b = np.array([side*4.1, 9.66, s*5.26])
                c = np.array([side*.35, 21., s*4.53])
                for dx in (-.31, .31):
                    u = np.array([dx, 0, 0])
                    k.tube([a+u, b+u, c+u], .041, IRON, 6 if not lod else 4)
                for p, q in ((a, b), (b, c)):
                    for i in range(0, 34, (1, 2, 5)[lod]):
                        x, y, z = p+(q-p)*i/34
                        k.box(x-.32, y-.023, z-.029, x+.32, y+.023, z+.029, EDGE, 'ud' if lod else '')
                        if i%8 == 0:
                            k.tube([(x, y, z), (x, y, z-s*(1.48-y*.028))], .048, OX, 5)
        return k
    if style == 'crate':
        from props import crate
        return crate(lod == 0)
    if style == 'ginger_cat':
        from holds_tabby import tabby
        tabby(k, bool(measure), lod)
    elif style in FINDS:
        find(k, style, lod)
    elif style in ('lamp', 'hoist'):
        bracket(k, style)
    elif style in ('boards', 'wire', 'flags', 'linen', 'post'):
        span(k, style, measure/100, lod)
    elif style == 'bins':
        for x, h in ((-.41, .86), (.38, 1.05)):
            k.lathe([(.29, 0), (.34, h-.095), (.37, h-.08), (.37, h-.04), (.28, h)], 12 if k.fine else 6, 'steel', (x, 0, 0))
            k.tube([(x-.08, h, 0), (x+.08, h, 0)], .024, IRON)
            if k.fine:
                for j in range(12):
                    with k.at(x, 0, 0, turn=j*30):
                        k.tube([(0, .09, .292), (0, h-.13, .337)], .016, 'alu', 4)
    else:
        upright(k, style, measure/M, lod)
    return k


def fit(t):
    """Old kinds keep their numbers. Merge instances in CHNK order, leaving the unchunked spares last."""
    import bodies
    sec, head = t.sec, t.head
    keys = list(dict.fromkeys(q[0] for q in t.extra))
    last = head[4]
    lookup = {k: last+i for i, k in enumerate(keys)}
    mesh = np.frombuffer(sec[b'MESH'], MESH)
    ch = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    old = t.th
    n = sum(map(int, ch['things'][:, 1]))
    new = np.zeros(len(t.extra), THING)
    for i, (key, p, angle, size, colour, reach) in enumerate(t.extra):
        row = new[i]
        row['p'], row['mesh'] = p, lookup[key]
        row['yaw'], row['scale'] = round(angle*32768/pi) & 65535, round(size*4096)
        row['tint'], row['far'], row['seed'] = colour, reach*1024, i+1
    th = np.concatenate((old[:n], new, old[n:]))
    cell = np.clip((new['p'][:, [0, 2]]/32768).astype(int), 0, 15)
    bucket = np.r_[np.repeat(np.arange(256), ch['things'][:, 1]), cell[:, 0]*16+cell[:, 1], np.full(len(old)-n, 256)]
    perm = np.argsort(bucket, kind='stable')
    pos = np.argsort(perm)
    remap = np.r_[pos[:n], pos[n+len(new):], pos[n:n+len(new)]]
    th = th[perm]
    if b'ROOM' in sec:
        # rooms.ROW ends in the THNG row of the distant frontage that gives way on approach.
        room = np.frombuffer(sec[b'ROOM'], '<i4').reshape(-1, 21).copy()
        plug = room[:, -1]
        plug[plug >= 0] = remap[plug[plug >= 0]]
        sec[b'ROOM'] = room.tobytes()
    starts = np.searchsorted(bucket[perm], np.arange(257))
    ch['things'] = np.stack([starts[:-1], np.diff(starts)], axis=1)
    ch['mesh'] += len(keys)
    vs = [np.frombuffer(sec[b'VERT'], VERTEX)]
    ts = [np.frombuffer(sec[b'INDX'], '<u4')]
    nv, ni = len(vs[0]), len(ts[0])
    more = np.zeros(len(keys), MESH)
    for row, key in zip(more, keys):
        row['base'] = base = nv
        models = [pattern(key, lod) for lod in range(3)]
        points = np.concatenate([m.arrays()[0] for m in models])
        scale = max(1/16, np.abs(points).max()/32000)
        row['scale'] = scale
        row['c'], row['r'] = (points.max(0)+points.min(0))/2, np.linalg.norm(np.ptp(points, axis=0))/2
        row['near'] = (8900, 21600, 0)
        for i, m in enumerate(models):
            v, ix, _ = m.finish(scale)
            vs.append(v)
            ts.append(ix+(nv-base))
            row['first'][i], row['count'][i] = ni, len(ix)
            nv, ni = nv+len(v), ni+len(ix)
    for i, q in enumerate(new):
        c = ch[bucket[n+i]]
        m = more[int(q['mesh'])-last]
        size = int(q['scale'])/4096
        p = q['p'].astype(float)
        p[1] += float(m['c'][1])*size
        pad = np.linalg.norm(p-c['c'])+(m['r']+hypot_xz(m['c']))*size-c['r']
        c['pad'] = max(int(c['pad']), int(pad)+1)
    sec[b'VERT'], sec[b'INDX'] = np.concatenate(vs).tobytes(), np.concatenate(ts).tobytes()
    sec[b'MESH'] = np.concatenate((mesh[:last], more, mesh[last:])).tobytes()
    sec[b'PNAM'] += b''.join(f'grip_{name}_{k}\0'.encode() for name, k in keys)
    sec[b'BODY'] += np.zeros(len(keys), bodies.BODY).tobytes()
    sec[b'CHNK'], sec[b'THNG'] = ch.tobytes(), th.tobytes()
    head[4] += len(keys)
    print(len(keys), 'patterns', len(new), 'new things', more['count'].sum(axis=0)//3, 'triangles', flush=True)
    return remap


def hypot_xz(p):
    return float(np.hypot(p[0], p[2]))
