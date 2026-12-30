"""Single articles for fit_loose. Metres. Nothing is painted into the street atlas."""
from math import pi, sin, cos
import numpy as np

from kit import Kit, rgb


def ink(r, g, b):
    return 'gloss', rgb(r, g, b)


def sack(k, style, slack, torn=False):
    # Gusset, belly, shoulder, gathered pleats. The ribs converge on an off-centre knot.
    white = style == 2
    shade = [ink(39, 42, 47), ink(24, 88, 65), ink(212, 212, 202), ink(32, 37, 40)][style]
    a = np.linspace(0, 2*pi, 65 if k.fine else 13)
    phase = style*1.71 + slack*.72
    r = (.251, .246, .216, .258)[style]*(1.04 if slack else 1.)
    h = (.541, .597, .441, .522)[style]*(.76 if slack else 1.)
    profile = [(0, .02), (0, .59), (.035, .81), (.09, .91), (.18, .97), (.32, 1.), (.44, .97),
               (.53, .98), (.66, .9), (.74, .8), (.81, .66), (.89, .44), (.96, .24), (1, .108)]
    if k.fine:
        profile = [p for i, row in enumerate(profile[:-1])
                   for p in (row, tuple((x+y)/2 for x, y in zip(row, profile[i+1])))] + [profile[-1]]
    else:
        profile = [profile[j] for j in (0, 2, 5, 8, 10, 13)]
    lean = (-.065, .026, .044, -.024)[style]
    rings, shade_at = [], []
    for t, w in profile:
        q = a+phase+.26*sin(5*t+phase)+.31*t
        crease = np.maximum(0, np.cos(9*q+.9*np.sin(3*a+5*t)))**3
        buckle = .059*np.cos(3*a+phase+t*3)+.044*np.sin(5*a-phase-t*4)
        fold = .039*np.sin(13*q+np.sin(7*a)) - crease*(.078+.27*t**3)
        fold += .025*np.sin(44*t+5*np.sin(3*a+phase))*np.exp(-((t-.24)/.22)**2)
        if white:
            fold *= .63
        corner = .069*np.cos(4*a+.3) if white else .026*np.cos(2*a+phase)
        rad = r*w*(1+buckle+corner+fold*(.42+1.23*t))
        y = h*t + .023*np.sin(2*a+phase+6*t)*sin(pi*t) + .009*np.cos(7*q)*sin(pi*t)
        x = rad*np.cos(a)+lean*t*t
        z = rad*np.sin(a)*(.79 if white else .93)+.032*t*sin(phase)
        rings.append(np.stack((x, y, z), 1))
        shade_at.append((.51+.49*min(1, 4*t))*(1-.3*crease)*(1-.28*t**12))
    if torn:
        # Ragged opening with turned-in edges and a little newsprint left caught on it.
        g = np.array(rings)
        for j in range(2, len(g)-1):
            s = sin(pi*j/(len(g)-1))
            g[j, 0, 2] += .067*s
            g[j, -1, 2] -= .053*s
            g[j, [0, -1], 0] += .018*cos(4*j)
        k.sheet(g, shade, two=True, ao=shade_at)
        k.poly([(r*.7, h*.32, -.06), (r+.06, h*.33, -.015), (r+.038, h*.56, .03), (r*.6, h*.6, .038)], ink(166, 154, 134))
        k.lathe([(.087, h*.1), (.127, h*.48), (.055, h*.8)], 9, 'rubber')
    else:
        k.sheet(rings, shade, along=True, ao=shade_at)
    k.poly(rings[0][:-1], shade, .32)
    with k.at(lean, h, .032*sin(phase), turn=phase*67, tilt=14+style*8):
        k.lathe([(.026, -.018), (.04, -.008), (.038, .015), (.022, .022)], 12 if k.fine else 6, shade, ao=.75)
        if white:
            for s in (-1, 1):
                with k.at(turn=s*21, scale=(1, 1, .57)):
                    k.tube([(0, .001, 0), (s*.048, .025, -.013), (s*.082, .067, 0),
                            (s*.052, .092, .023), (.003*s, .05, .013), (0, 0, 0)], [.021, .013, .009, .012, .014, .018], shade, 6)
        else:
            lip = []
            for y, b in ((.012, .018), (.042, .041), (.078, .079)):
                v = b*(1+.24*np.cos(6*a)+.18*np.sin(3*a))
                lip.append(np.stack((v*np.cos(a)+.31*y, y+.23*v*np.sin(3*a), .72*v*np.sin(a)), 1))
            k.sheet(lip, shade, two=True, along=True)
            k.lathe([(.042, -.006), (.043, 0), (.041, .009)], 18, ink(145, 154, 122), cap=False)
            if k.fine:
                k.tube([(0, 0, .034), (.052, -.002, .04), (.068, -.048, .038)], .004, ink(166, 166, 123), 4)


def carton(k):
    kraft, edge, tape = ('cloth', rgb(181, 135, 84)), ('cloth', rgb(137, 91, 63)), ink(207, 163, 105)
    k.box(-.247, 0, -.171, .247, .008, .171, edge)
    for i in range(4):
        w, d = (.245, .171) if i%2 == 0 else (.171, .245)
        with k.at(turn=90*i):
            k.box(-w, .004, d-.006, w, .303, d, kraft)
            with k.at(0, .301, d, tilt=(-64, -27, -99, -69)[i]):
                k.box(-w+.004, 0, -.005, w-.004, .148, .001, kraft)
                k.box(-w+.004, .144, -.005, w-.004, .148, .001, edge)
                if i == 0:
                    k.box(-.022, 0, .001, .022, .156, .002, tape)
    k.box(-.203, .076, .171, -.029, .18, .173, ('cloth', rgb(221, 215, 190)))
    if k.fine:
        for j in range(15):
            x = -.18+.008*j
            k.box(x, .095, .173, x+.002*(1+j%3), .136, .174, 'rubber')


def tin(k):
    a = np.linspace(0, 2*pi, 25 if k.fine else 10)
    rings = []
    for y in (0, .009, .031, .05, .061, .08, .102, .11):
        d = np.exp(-((a-1.2-3*y)/.59)**2-((y-.055)/.022)**2)
        r = .041-.018*d
        rings.append(np.stack((r*np.cos(a), y+.004*d*np.cos(5*a), r*np.sin(a)), 1))
    k.sheet(rings, ink(214, 146, 37), along=True, two=True)
    k.lathe([(.042, 0), (.043, .004), (.04, .006)], 16, 'alu')
    k.lathe([(.042, .103), (.043, .109), (.039, .111), (.038, .103)], 16, 'alu', cap=False)
    k.lathe([(.037, .002), (.037, .095)], 12, 'metal')
    if k.fine:
        k.lathe([(.0415, .019), (.0415, .026)], 24, ink(47, 94, 49), cap=False)


def bottle(k, milk=False):
    n = 16 if k.fine else 8
    m = ink(219, 215, 185) if milk else ink(65, 85, 43)
    k.lathe([(.037, 0), (.044, .013), (.044, .177), (.042, .208), (.021, .252), (.02, .301), (.024, .307), (.024, .32), (.017, .32), (.017, .276)], n, m, cap=False)
    k.lathe([(.038, 0), (.04, .012)], n, m)
    k.lathe([(.0447, .064), (.0447, .148)], n, ('cloth', rgb(209, 198, 152)), cap=False)
    k.lathe([(.045, .117), (.045, .132)], n, ink(74, 117, 141) if milk else ink(137, 58, 29), cap=False)
    if milk:
        k.lathe([(.025, .31), (.025, .325)], n, 'alu')


def news(k):
    for i in range(6 if k.fine else 2):
        h = .018 if k.fine else .054
        with k.at(y=i*h, turn=1.4*sin(i*3)):
            k.box(-.198, 0, -.145, .198, h, .145, ('cloth', rgb(185+i*5, 184+i*5, 168+i*5)), bevel=.004)
    k.box(-.17, .108, .074, .17, .109, .118, ink(43, 47, 57))
    if k.fine:
        for i in range(4):
            for j in range(10):
                x, z = -.17+i*.09, -.117+j*.016
                k.box(x, .108, z, x+.07, .109, z+.006, ink(112, 107, 94))
    for x in (-.093, .093):
        k.box(x, 0, -.147, x+.006, .112, .147, ink(157, 107, 58))


def bin_(k, h):
    n = 22 if k.fine else 10
    k.lathe([(.28, 0), (.295, .036), (.34, h-.095), (.37, h-.08), (.37, h-.04), (.28, h)], n, 'steel')
    k.tube([(-.08, h, 0), (-.08, h+.05, 0), (.08, h+.05, 0), (.08, h, 0)], .015, 'metal')
    if k.fine:
        for j in range(24):
            with k.at(turn=j*15):
                k.tube([(0, .086, .297), (0, h-.13, .337)], .011, 'alu', 4)


def model(name, fine):
    k = Kit(fine)
    if name.startswith(('sack', 'torn')):
        sack(k, int(name[4]), int(name[5]), name.startswith('torn'))
    elif name == 'carton':
        carton(k)
    elif name == 'tin':
        tin(k)
    elif name in ('bottle', 'milk'):
        bottle(k, name == 'milk')
    elif name == 'bundle':
        news(k)
    elif name.startswith('bin'):
        bin_(k, .86 if name == 'bin0' else 1.05)
    elif name == 'fruit':
        from nods_bits import ball
        ball(k, .039, ink(231, 122, 26), 14 if fine else 7)
        k.tube([(0, .075, 0), (.007, .084, 0)], .004, 'wood', 4)
    elif name == 'pot':
        with k.at(y=.1, tilt=88):
            k.lathe([(.07, 0), (.092, .12), (.1, .12), (.1, .15), (.088, .15), (.066, .01), (0, .011)], 16 if fine else 8, 'tiles', cap=False)
    elif name == 'planted':
        from oddments import potted
        k.slab([(.17*cos(a), .15*sin(a)) for a in np.linspace(0, 2*pi, 11)[:-1]], .012, 'soil')
        potted(k, .1, .5, seed=5, pot=False)
    elif name == 'drinks':
        from nods_bits import carton as milk_carton
        milk_carton(k, ink(190, 40, 36))
    elif name == 'carrier':
        t = np.linspace(0, 2*pi, 13)
        with k.at(0, .123, 0, 20, 86):
            k.sheet([np.stack((r*np.cos(t), np.full_like(t, y), r*np.sin(t)), 1)
                     for r, y in ((.02, -.2), (.1, -.18), (.12, 0), (.13, .16), (.11, .2))],
                    ('cloth', rgb(186, 146, 96)), two=True, along=True)
    elif name == 'milkcrate':
        m = ink(40, 74, 106)
        k.box(-.25, 0, -.205, .25, .024, .205, m)
        for i in range(4):
            x, z = (.25, .204) if i%2 == 0 else (.205, .25)
            with k.at(turn=90*i):
                for y in (.028, .093, .177):
                    k.box(-x, y, z-.018, x, y+.026, z, m)
                for j in range(7):
                    u = (x-.01)*(j/3-1)
                    k.box(u-.009, .019, z-.018, u+.009, .182, z, m)
    elif name == 'paint':
        k.lathe([(.114, 0), (.121, .23), (.127, .26)], 14, ink(66, 119, 117))
        k.tube([(-.12, .21, 0), (0, .39, 0), (.12, .21, 0)], .014, 'steel')
    elif name in ('chair', 'bent'):
        from nods_bits import chair, OAK
        if name == 'chair':
            chair(k, OAK)
        else:
            chair(k, OAK, 'bent')
    elif name == 'table':
        k.lathe([(.23, 0), (.23, .028), (.037, .055), (.037, .69), (.43, .69), (.447, .71), (.436, .733)], 20 if fine else 10, 'alu')
    elif name == 'paper':
        k.sheet([[(-.10, .008, -.093), (.02, .011, -.093), (.10, .04, -.08)],
                 [(-.095, .0, .098), (.02, .003, .09), (.11, .024, .10)]], ('cloth', rgb(221, 212, 188)), two=True)
    else:
        raise ValueError(name)
    return k
