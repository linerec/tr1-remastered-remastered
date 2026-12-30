"""Fittings. The back face sits on the brick, the sill or the stack cap."""
from objects_kit import *

pots = 'rolltop cannon crown bishop pepper louvre square flared saddle vented'.split()
door = 'number alarm porch milk scraper basket lamp'.split()
wall = 'tie_s tie_x airbrick extractor cable awning vent_pipe downpipe aerial dish flowerbox balcony escape'.split()
steps = 'cellar coalhole'.split()


def pot(k, name):
    k.matter = 'brick'
    i, f = pots.index(name), k.fine
    h = .42+.052*(i%5)+.098*k.s
    m = (clay, paint(101, 58, 45))[k.s]
    n = 4 if name == 'square' else (12 if f else 6)
    r = [.14, .11, .162, .121, .105, .122, .16, .166, .113, .142][i]
    if f:
        k.lathe([(.178, 0), (.178, .05), (.148, .074), (.14, h*.63), (r, h-.05), (r+.016, h-.041),
                 (r+.016, h), (r-.019, h), (r-.022, h-.089)], n, m)
        k.drum(0, h-.087, 0, r-.02, .003, black, n=n)
    else:
        k.drum(0, 0, 0, .154, h, m, r)
    if name in ('bishop', 'crown'):
        for a in range(0, 360, 45 if f else 90):
            with k.at(turn=a):
                k.drum(r-.012, h-.007, 0, .035, .19 if i == 3 else .11, m, .011, 4)
    elif name in ('pepper', 'vented', 'louvre', 'saddle') or k.s:
        for a in pair:
            k.block(a*r*.8, h-.005, 0, .026, .15, .046, iron)
        if name == 'saddle':
            k.gable(-.16, .16, -.14, .14, h+.14, .11, m, over=.013, thick=.039)
        else:
            for j in range(3 if i == 5 else 1):
                k.drum(0, h+.13+j*.067, 0, r+.035, .071 if i != 4 else .13, zinc if k.s else m, .088)
    k.solid(0, 0, 0, 2*r, h, 2*r, True)


def fitting(k, name):
    b, s, f, c = k.block, k.s, k.fine, k.drum
    if name == 'number':
        b(0, 0, .019, .2+.06*s, .149, .042, (iron, blue)[s], .013)
        k.sign(('16', '29')[s], 0, .03, .04, .092)
    elif name == 'alarm':
        b(0, 0, .083, .35, .31, .17, (chalk, gold)[s], .038)
        b(0, .02, .168, .31, .056, .027, blue, .008)
        if f:
            for x in np.arange(-.12, .13, .03):
                b(x, .11, .169, .009, .138, .008, iron)
    elif name in ('porch', 'awning'):
        w = (1.97 if name == 'porch' else 2.73)+.18*s
        b(0, .03, .39, w, .095, .804, k.trim, .018)
        if name == 'porch':
            k.gable(-w/2, w/2, .06, .81, .12, .28, ('slate', 'tiles')[s], over=.05, wall=chalk, thick=.062)
        else:
            b(0, -.105, .738, w, .15, .13, chalk, .018)
            if f:
                for x in np.arange(.1-w/2, w/2, .235):
                    b(x, -.104, .806, .12, .143, .013, k.body)
        for a in pair:
            x = a*(w*.5-.14)
            k.rod((x, -.41, 0), (x, .05, .65), .064, iron)
            if f:
                b(x, -.43, .023, .091, .462, .051, k.trim)
        if f and name == 'porch':
            b(0, -.04, .795, w+.028, .105, .041, chalk)
            b(0, -.082, .824, w+.079, .058, .079, iron)
    elif name == 'milk':
        for i in range(2+s):
            x = .097*(i-.5-s*.5)
            k.lathe([(.04, 0), (.044, .015), (.044, .143), (.021, .181), (.021, .21)], 10 if f else 5, chalk, (x, 0, 0))
            c(x, .209, 0, .025, .011, (zinc, red)[s], n=8)
    elif name == 'scraper':
        b(0, -.026, 0, .4, .054, .26, 'granite', .016)
        b(0, .104, 0, .31, .05, .016, iron)
        for a in pair:
            c(a*.15, .022, 0, .017, .155+.04*s, iron)
    elif name in ('basket', 'lamp'):
        b(0, .4, .253, .036, .041, .52, iron)
        k.rod((0, .13, 0), (0, .411, .373), .024, iron)
        b(0, .11, .014, .064, .37, .037, iron)
        if name == 'basket':
            c(0, -.25, .494, .09, .203, (oak, clay)[s], .226)
            for a in pair:
                k.rod((0, .407, .494), (a*.2, -.052, .494), .012, iron)
            k.foliage(0, -.09, .49, .56, .32, ('shrub_6', 'rose_1')[s], True)
            k.solid(0, -.25, .49, .43, .35, .43, True)
        else:
            c(0, .27, .49, .029, .15, iron)
            c(0, .077, .49, .155, .218, k.trim, .045)
            k.ball(0, .059, .49, .087, chalk)
    elif name in ('tie_s', 'tie_x'):
        if name == 'tie_s':
            k.tube([(.14, .43, .021), (.14, .55, .021), (.012, .59, .021), (-.107, .499, .021),
                    (-.08, .37, .021), (.104, .25, .021), (.118, .117, .021), (0, .02, .021),
                    (-.13, .054, .021), (-.145, .155, .021)], .023+.006*s, iron, 6 if f else 4)
        else:
            for a in pair:
                k.rod((.18*a, .028, .018), (-.18*a, .58+.05*s, .018), .047, iron)
        b(0, .258, .05, .087, .091, .066, 'rust', .009)
    elif name in ('airbrick', 'extractor'):
        fan = name == 'extractor'
        w, h = (.53, .52) if fan else (.28, .14)
        b(0, 0, .027, w, h, .058, (zinc, chalk)[s] if fan else (clay, stone)[s], .007)
        b(0, .021, .058, w-.04, h-.04, .009, black)
        if f:
            if fan:
                with k.at(0, h/2, .069, tilt=90):
                    c(0, 0, 0, .059, .035, zinc)
                    for i in range(6):
                        with k.at(turn=i*60):
                            b(.116, 0, 0, .167, .021, .064, zinc, .009)
            for y in np.linspace(.031, h-.03, 8 if fan else 4):
                b(0, y, .11 if fan else .067, w-.033, .013, .013, iron if fan else clay)
    elif name in ('cable', 'downpipe', 'vent_pipe'):
        h = 2.44+.47*s
        r = .011 if name == 'cable' else .052
        c(0, 0, .068, r, h, iron)
        if f:
            for y in (.12, h*.53, h-.18):
                b(0, y, .034, r*3, .038, .085, iron)
                c(0, y, .068, r*1.24, .058, zinc)
        if name == 'downpipe':
            c(0, h, .089, .074, .179, iron, .17)
            b(0, h+.178, .084, .35, .038, .28, iron)
            k.rod((0, .04, .07), (0, -.073, .197), .096, iron)
        elif name == 'vent_pipe':
            c(0, h, .071, .069, .108, iron)
            c(0, h+.103, .071, .097, .052, zinc, .037)
        else:
            b(0, -.056, .054, .16, .18, .113, iron, .012)
    elif name in ('dish', 'aerial'):
        b(0, .11, .137, .05, .057, .29, zinc)
        c(0, .037, .28, .024, .6 if name == 'dish' else 1.9, zinc)
        if name == 'dish':
            with k.at(0, .576, .272, tilt=65, turn=12-31*s):
                k.lathe([(.1, 0), (.28+.071*s, .119), (.28+.071*s, .133), (.012, .015)], 16 if f else 7, iron)
                k.rod((0, .11, .262), (0, .419, 0), .024, zinc)
                c(0, .367, 0, .044, .078, black)
        else:
            with k.at(0, 1.83, .28, turn=14+34*s):
                b(0, 0, 0, 1.37, .028, .027, zinc)
                for x in np.linspace(-.64, .65, 10 if f else 5):
                    b(x, .024, 0, .018, .022, .54-.27*x, zinc)
    elif name == 'flowerbox':
        w = .94+.22*s
        b(0, 0, .147, w, .177, .29, (clay, green)[s], .02)
        b(0, .16, .147, w+.029, .045, .319, (clay, green)[s], .009)
        for a in pair:
            b(a*.322, -.12, .12, .044, .124, .246, iron)
        for x in (-.3, 0, .3) if f else (0,):
            k.foliage(x, .176, .166, .39 if f else .81, .28, ('rose_1', 'shrub_6')[s], True)
        k.solid(0, 0, .15, w, .204, .3)
    elif name == 'coalhole':
        c(0, -.057, 0, .276+.049*s, .078, iron, n=18)
        if f:
            c(0, .02, 0, .247, .008, 'rust')
            for x in np.arange(-.17, .2, .04):
                b(x, .028, 0, .012, .006, .3, iron)
    else:
        w = 1.83+.24*s
        b(0, -.133, .406, w+.1, .144, .827, 'concrete', .017)
        if f or name == 'balcony':
            k.railings(w, .974, .8)
        else:
            b(0, .914, .8, w, .051, .05, iron)
            for a in pair:
                b(a*w/2, 0, .8, .055, .96, .057, iron)
        for a in pair:
            if a > 0 and name != 'balcony':
                continue
            for y in ((.15, .887) if f else (.887,)):
                b(a*w/2, y, .397, .047, .04, .8, iron)
        k.solid(0, -.132, .409, w, .143, .82)
        k.solid(0, 0, .799, w, .98, .074)
        if name in ('escape', 'cellar'):
            n = 20 if name == 'escape' else 4
            if name == 'cellar':
                b(0, -.81, .401, w, .68, .78, 'brick_dark')
                k.solid(0, -.81, .401, w, .68, .78)
                if f:
                    b(0, -.773, .798, 1.04, .58, .028, black)
                    for a in pair:
                        b(a*.239, -.745, .819, .47, .524, .024, k.trim)
                        for y in (-.68, -.32):
                            b(a*.376, y, .84, .22, .044, .024, iron)
                        b(a*.06, -.5, .843, .042, .064, .032, zinc)
            if not f:
                k.rod((w/2, -.11, .4), (w/2+.239*n, -.176*n, .4), .795, iron, .122)
            for i in range(n) if f else ():
                x = w/2+.239*(i+.5)
                b(x, -.176*(i+1), .4, .241, .055, .798, iron if name == 'escape' else stone)
                k.solid(x, -.176*(i+1), .4, .241, .055, .798)
            for z in (.05, .761):
                for y in (-.148, .89):
                    k.rod((w/2, y, z), (w/2+.239*n, y-.176*n, z), .049, iron)
                for i in [*range(0, n, 3), n] if f else (n,):
                    b(w/2+.239*i, -.176*i-(.048 if i == n else .13), z, .037, 1.01 if i == n else 1.06, .037, iron)

