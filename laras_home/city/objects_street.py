"""The council yard and the high street."""
from objects_kit import *

benches = 'slatted park_seat settle stone_seat perch memorial_seat'.split()
bins = 'basket_bin hoop_bin dog_bin litter drum_bin'.split()
posts = 'cast_post timber_post hazard_post loop_post sphere_post chain_post'.split()
street = 'phone cabinet meter pay grit rack tub sign notice trough memorial fountain barrow board'.split()
shelters = 'tram_shelter concrete_shelter glazed_shelter'.split()
works = 'skip barrier cone excavation tea_hut compressor scaffold'.split()


def seats(k, name):
    s, b, f = k.s, k.block, k.fine
    w = 1.69+.29*s
    i = benches.index(name)
    m = [oak, k.wood, k.trim, 'granite', zinc, 'teak'][i]
    k.matter = 'stone' if i == 3 else 'wood'
    for a in pair:
        x = a*w*.38
        if i in (0, 2):
            for t in pair:
                k.rod((x, -.04, t*.26), (x, .426, t*.188), .085, iron)
        else:
            b(x, -.051, 0, .194 if i == 3 else .091, .478, .413, 'concrete' if i == 3 else iron, .011)
        b(x, .362, 0, .082, .064, .54, iron)
        if i in (1, 2, 5):
            b(x, .466, .184, .051, .21, .061, iron)
            b(x, .65, 0, .074, .047, .54, m, .013)
    n = 5 if f and i != 3 else 1
    for j in range(n):
        b(0, .42, ((j+.5)/n-.5)*.51, w, .067, .51/n-.008, m, .009)
    k.solid(0, 0, 0, w, .487, .52)
    if i in (3, 4):
        return
    h = .38+.06*(i == 2)
    for a in pair:
        k.rod((a*w*.38, .35, -.222), (a*w*.38, .54+h, -.329), .053, iron)
    with k.at(y=.536, z=-.236, tilt=-10):
        n = [3, 4, 1, 0, 0, 2][i] if f else 1
        for j in range(n):
            b(0, j*h/n, 0, w, h/n-.019, .051, m, .009)
        if f:
            for a in pair:
                for y in (.033, h-.05):
                    k.ball(a*w*.38, y, .026, .014, zinc)
            if i == 5:
                b(0, .24, .028, .316, .091, .013, 'gilt')
                k.sign('1991', 0, .26, .036, .041, iron)
    k.solid(0, .48, -.26, w, h+.049, .104)


def litter(k, name):
    i, f, b, c = bins.index(name), k.fine, k.block, k.drum
    r = .248+.044*k.s
    m = [iron, k.trim, red, k.trim, green][i]
    base = .29 if i == 2 else .034
    if i == 2:
        b(0, -.05, -.205, .083, 1.25, .081, zinc)
        r = .194+k.s*.021
    else:
        c(0, -.04, 0, r*.83, .097, iron)
    if i == 3:
        b(0, .04, 0, r*2, .935, r*2, m, .036)
        for a in pair:
            b(0, .639, a*r, r*1.62, .183, .011, black)
        b(0, .974, 0, r*2.05, .086, r*2.05, iron, .022)
        k.sign('LITTER', 0, .413, r, .072)
        return
    h = base+.74
    c(0, base, 0, r*.92, .74, m, r)
    c(0, h-.035, 0, r*1.04, .066, zinc if i == 1 else m)
    c(0, h+.026, 0, r*.9, .009, black)
    if i in (2, 4):
        for a in pair:
            b(a*r*.91, h, 0, .042, .211, .14, iron)
        c(0, h+.191, 0, r*1.106, .083, m, r*.72)
    if f:
        if i == 0:
            for a in range(0, 360, 15):
                with k.at(turn=a):
                    b(0, .076, r, .041, .68, .039, oak)
        for y in (base+.061, h-.136):
            c(0, y, 0, r*1.026, .025, gold if i == 4 else iron)
        if i == 2:
            b(0, .524, r, .22, .168, .012, chalk)
            k.sign('DOG', 0, .58, r+.008, .05, black)
    k.solid(0, base, 0, r*2, h-base+.028, r*2, True)


def post(k, name):
    i, c, b, f = posts.index(name), k.drum, k.block, k.fine
    h = .81+.16*k.s
    if i == 1:
        b(0, -.08, 0, .17, h+.08, .17, oak, .017)
        b(0, h-.17, 0, .18, .046, .18, chalk)
        k.matter = 'wood'
    elif i == 3:
        k.tube([(-.22, -.057, 0), (-.22, h-.15, 0), (-.174, h-.035, 0), (0, h, 0), (.174, h-.035, 0),
                (.22, h-.15, 0), (.22, -.057, 0)], .041, zinc, 8 if f else 5)
    else:
        m = gold if i == 2 else iron
        k.lathe([(.138, -.05), (.138, .111), (.093, .156), (.074, h-.189), (.104, h-.154),
                 (.104, h-.116), (.084, h-.109), (.093, h), (.056, h+.047)], 12 if f else 6, m)
        if i == 4:
            k.ball(0, h+.079, 0, .121, iron)
        if i == 5:
            for a in pair:
                with k.at(a*.113, h-.066, 0, tilt=90):
                    c(0, -.022, 0, .051, .044, zinc)
        if f or i == 2:
            c(0, h-.287, 0, .092, .095, black if i == 2 else chalk)
        k.solid(0, 0, 0, .217, h+.05, .217, True)


def civic(k, name):
    s, f, b, c = k.s, k.fine, k.block, k.drum
    m = k.trim
    if name == 'phone':
        m = (red, zinc)[s]
        b(0, -.046, 0, .994, .157, .994, 'granite')
        b(0, .109, 0, .931, 2.094, .931, 'glass')
        k.feet(.913, .913, 2.33, m, .092, .11)
        b(0, 2.19, 0, 1.047, .229, 1.047, m, .029)
        b(0, 2.418, 0, .983, .092, .983, m, .031)
        if f:
            for a in range(0, 360, 90):
                with k.at(turn=a):
                    b(0, 2.22, .526, .89, .158, .013, chalk)
                    k.sign('TELEPHONE', 0, 2.251, .534, .094, iron)
                    b(0, .115, .468, .844, .236, .047, m)
                    for y in np.linspace(.36, 2.15, 4 if s else 8):
                        b(0, y, .472, .857, .041, .033, m)
                    for x in (-.165, .165):
                        b(x, .37, .473, .03, 1.81, .031, m)
            b(.34, .918, .532, .031, .269, .065, zinc)
    elif name in ('cabinet', 'pay', 'meter', 'grit'):
        w, h, d = dict(cabinet=(1.17, 1.13, .41), pay=(.52, 1.67, .4), meter=(.28, .49, .203), grit=(1.13, .69, .73))[name]
        w += .081*s
        y = .94 if name == 'meter' else 0
        if y:
            c(0, -.04, 0, .051, 1, zinc)
        if name == 'grit':
            m = gold
        b(0, y-.032, 0, w, h+.032, d, m, .035)
        b(0, y+h, 0, w+.051, .074, d+.051, iron if name != 'meter' else zinc, .018)
        if f:
            if name == 'cabinet':
                for a in pair:
                    b(a*w/4, .13, d/2, w*.472, h-.17, .03, m, .011)
                    for i in range(7):
                        b(a*w/4, .17+i*.046, d/2+.016, .34, .015, .023, black)
                    b(a*.062, .61, d/2+.03, .029, .081, .02, zinc)
            elif name == 'grit':
                k.sign('GRIT', 0, .26, d/2, .139, iron)
            else:
                b(0, y+h-.227, d/2, .25, .196, .029, black, .012)
                k.sign('P', 0, y+h-.181, d/2+.017, .115)
                b(.039, y+h-.32, d/2, .081, .022, .018, zinc)
                if name == 'pay':
                    b(0, .794, d/2, .32, .146, .032, black)
                    k.sign('PAY', 0, 1.03, d/2, .101)
    elif name == 'rack':
        for x in np.linspace(-.877, .877, 3+s):
            k.tube([(x, -.06, -.37), (x, .71, -.37), (x, .82, -.26), (x, .82, .26), (x, .71, .37),
                    (x, -.06, .37)], .032, zinc, 8 if f else 4)
            k.solid(x, 0, 0, .075, .84, .797)
    elif name == 'tub':
        from objects_gardens import flowerpot
        flowerpot(k, .81+.14*s, .53, ('concrete', k.trim)[s], 'shrub_2')
    elif name in ('sign', 'notice', 'board'):
        if name == 'sign':
            c(0, -.079, 0, .056, 2.86, iron)
            for i in range(2+s):
                with k.at(y=2.113+.213*i, turn=i*128):
                    b(.512, 0, 0, 1.016, .186, .043, green, .012)
                    k.sign(('QUAY', 'TOWN', 'RAIL')[i], .515, .04, .024, .104)
            k.solid(0, 0, 0, .116, 2.78, .116, True)
        elif name == 'notice':
            for a in pair:
                b(.672*a, -.04, 0, .092, 1.94, .092, m)
                k.solid(.672*a, 0, 0, .093, 1.94, .093)
            b(0, .92, 0, 1.34, .98, .077, oak)
            b(0, 1.9, 0, 1.59, .06, .23, m, .015)
            k.solid(0, .92, 0, 1.34, .98, .077)
            if f:
                for i in range(5):
                    with k.at(.243*(i-2), 1.34+.074*sin(i), .041, roll=6*sin(i)):
                        b(0, -.222, 0, .215, .42, .012, (chalk, gold)[(s+i)%2])
                        for y in np.arange(-.079, .16, .046):
                            b(0, y, .007, .139, .012, .004, iron)
        else:
            for a in pair:
                with k.at(y=.994, tilt=a*16):
                    b(0, -1.06, 0, .63, 1.066, .038, oak, .009)
                    b(0, -.844, -.022*a, .56, .788, .018, black)
                    if a < 0:
                        k.sign(('PIES', 'TEA')[s], 0, -.32, .033, .121)
                        k.sign('65P', 0, -.623, .033, .101)
    elif name in ('trough', 'memorial', 'fountain'):
        m = ('granite', 'sandstone')[s]
        k.matter = 'stone'
        if name == 'trough':
            k.feet(1.39, .384, .43, m, .244)
            b(0, .354, 0, 1.93, .394, .698, m, .041)
            b(0, .746, 0, 1.71, .012, .531, blue)
            for a in pair:
                b(0, .732, .316*a, 1.87, .053, .083, stone, .012)
        elif name == 'memorial':
            for i in range(4):
                b(0, i*.159-.036, 0, 2.4-i*.31, .175, 2.4-i*.31, m, .018)
            b(0, .599, 0, .97, 1.137, .97, m, .025)
            b(0, 1.72, 0, 1.114, .176, 1.114, stone, .024)
            b(0, 1.89, 0, .319, 1.87+.29*s, .319, m, .018)
            b(0, 3.11, 0, 1.328, .28, .264, m, .016)
            b(0, .732, .494, .788, .861, .036, iron)
            k.sign('1914', 0, 1.259, .515, .135, gold)
            k.sign('1918', 0, .929, .515, .135, gold)
        else:
            k.lathe([(.32, -.055), (.32, .094), (.198, .14), (.166, .77), (.35, .893), (.35, .968), (.28, .969), (.22, .91)], 16 if f else 6, m)
            k.tube([(0, .924, -.24), (0, 1.17+.07*s, -.24), (0, 1.22+.07*s, -.11), (0, 1.149+.07*s, -.061)], .032, 'copper')
    else:
        for a in pair:
            k.wheel(a*.696, .34, 0, .346, .084, m)
            b(a*.49, -.028, -.38, .061, .656, .062, oak)
        b(0, .556, 0, 1.29, .195, .886, oak, .021)
        if f:
            k.feet(1.181, .772, 1.872, m, .052, .72)
            for i in range(9):
                b((i-4)*.18, 1.84, 0, .18, .112, 1.12, chalk if i%2 else k.body)
                for z in (-.24, 0, .24):
                    k.ball((i-4)*.132, .787, z, .078, (red, green, gold)[i%3])
        else:
            k.feet(1.181, .772, 1.872, m, .052, .72)
            b(0, 1.84, 0, 1.62, .112, 1.12, k.body)
        k.solid(0, 0, 0, 1.42, .75, .91)
        k.solid(0, 1.84, 0, 1.62, .112, 1.12)



def shelter(k, name):
    b, f, s = k.block, k.fine, k.s
    i = shelters.index(name)
    w, m = 3.31+s*.45, (k.trim, 'concrete', red)[i]
    for a in pair:
        x = a*w/2
        b(x, -.06, 0, .084, 2.34, 1.18, m if i == 1 else 'glass')
        k.solid(x, 0, 0, .093, 2.29, 1.18)
    b(0, -.043, -.54, w, 2.34, .084, 'glass' if i == 2 else m)
    b(0, 2.26, 0, w+.19, .158, 1.49, m, .028)
    b(0, .409, -.29, w-.6, .079, .405, oak)
    k.solid(0, 0, -.54, w, 2.29, .084)
    k.solid(0, 2.26, 0, w+.19, .158, 1.49)
    k.solid(0, 0, -.29, w-.6, .488, .405)
    k.feet(w, 1.15, 2.3, m, .085)
    if i == 0:
        k.gable(-w/2, w/2, -.64, .64, 2.4, .41, 'slate', over=.11, wall=m)
    if f:
        for x in (-.9, .9):
            b(x, 0, -.27, .065, .43, .28, iron)
        b(-.56, 1.113, -.428, .53, .811, .034, chalk)
        for y in np.arange(1.24, 1.83, .047):
            b(-.56, y, -.408, .443, .012, .012, iron)
        for x in (-w*.27, 0, w*.27):
            b(x, .03, -.48, .049, 2.22, .048, m)
        for y in (.18, 1.069, 2.18):
            b(0, y, -.49, w, .041, .07, m)
            for a in pair:
                b(a*w/2, y, 0, .109, .059, 1.19, m)
        k.sign('BUS', 0, 2.29, .749, .105, chalk if i != 1 else black)


def repair(k, name):
    b, f, s, c = k.block, k.fine, k.s, k.drum
    if name == 'cone':
        b(0, -.03, 0, .48, .087, .48, rubber, .016)
        h = .69+.21*s
        c(0, .055, 0, .196, h, red, .041)
        c(0, h*.44+.055, 0, .131, h*.24, chalk, .094)
    elif name == 'barrier':
        for a in pair:
            b(a*.85, -.04, 0, .205, .144, .61, rubber)
            b(a*.85, .087, 0, .073, 1.139, .087, red, .009)
            c(a*.85, 1.218, 0, .071, .124, gold)
        for y in (.39, .9):
            b(0, y, 0, 2, .198, .072, red)
            if f:
                for x in np.arange(-.787, .9, .395):
                    with k.at(x, y+.1, 0, roll=12+11*s):
                        b(0, -.08, 0, .184, .16, .079, chalk)
    elif name == 'skip':
        b(0, -.061, 0, 2.49, 1.077, 1.54, k.body, .047)
        for a in pair:
            with k.at(a*1.34, .475, 0, roll=-a*22):
                b(0, -.53, 0, .25, 1.146, 1.538, k.body)
            b(0, .94, a*.77, 3.04, .126, .091, k.body)
            for x in (-1, 1):
                b(x, .74, a*.79, .154, .142, .118, 'rust')
        if f:
            for i in range(23):
                with k.at(k.r.uniform(-1.15, 1.15), 1, k.r.uniform(-.6, .6), turn=i*137, roll=i*53):
                    b(0, -.067, 0, .36, .257, .29, ('brick_red', 'concrete', 'granite')[i%3])
    elif name == 'excavation':
        b(0, -.028, 0, 2.81, .086, 1.18, 'soil')
        b(0, .057, 0, 2.41, .014, .81, black)
        if f:
            for a in pair:
                for x in np.arange(-1.33, 1.34, .173):
                    with k.at(x, .124, a*.52, turn=x*43, roll=x*26):
                        b(0, -.058, 0, .19, .178, .24, 'asphalt_old')
                b(a*1.292, .05, 0, .173, .159, .93, 'soil')
        for a in pair:
            with k.at(-1.23, .136, .196*a, roll=-90):
                c(0, 0, 0, .096, 2.46, ('rust', blue)[s])
                for x in (.411, 1.819):
                    c(0, x, 0, .117, .093, zinc)
            b(0, .05, .544*a, 2.8, .138, .158, 'asphalt_old')
    elif name == 'compressor':
        b(0, .302, 0, 1.44, .73, .846, k.body, .065)
        for a in pair:
            with k.at(.076, .229, a*.47, turn=90):
                k.wheel(0, 0, 0, .242, .124)
        b(-.647, -.03, 0, .082, .39, .093, zinc)
        b(-.94, .31, 0, .61, .092, .092, iron)
        if f:
            for x in np.arange(-.51, .5, .088):
                b(x, .486, .429, .038, .37, .016, iron)
            c(.411, .99, -.21, .063, .264, iron)
    elif name == 'tea_hut':
        b(0, -.04, 0, 2.75, 2.32, 1.98, 'corrugated')
        b(0, 2.28, 0, 2.9, .139, 2.14, 'felt')
        if f:
            b(.443, .878, 1.044, .146, .047, .078, zinc)
            for y in (.93, 1.83):
                b(-.578, y, 1.029, 1.28, .052, .057, iron)
            b(-.578, .94, 1.03, .053, .92, .058, iron)
            for x in (-.919, -.188):
                c(x, .951, 1.17, .049, .108, chalk)
        b(.754, 0, 1, .892, 2.05, .041, k.trim)
        b(-.578, .941, 1, 1.229, .903, .038, 'glass')
        b(-.578, .862, 1.177, 1.34, .089, .43, oak)
        c(-.58, .95, 1.184, .11, .18, zinc, .076)
        k.rod((-.521, 1, 1.18), (-.404, 1.14, 1.18), .048, zinc)
        k.tube([(-.67, 1.09, 1.18), (-.645, 1.24, 1.18), (-.53, 1.24, 1.18), (-.5, 1.09, 1.18)], .014, black, 5)
    else:
        h = 5.64+.62*s
        k.feet(3, 1, h, zinc, .061)
        for y in (h*.4, h*.8):
            b(0, y, 0, 3.25, .084, 1.071, 'planks')
            k.solid(0, y, 0, 3.25, .084, 1.071)
            b(0, y+.93, .5, 3.23, .056, .054, zinc)
        for a in pair:
            k.rod((1.5*a, .264, .52), (-1.5*a, h-.238, .52), .055, zinc)
            k.solid(a*1.5, 0, 0, .066, h, 1.05)
        if f:
            for y in np.arange(.47, h, .134):
                b(0, y, .56, 3, .025, .012, k.trim)
            for x in np.arange(-1.43, 1.5, .142):
                b(x, .426, .56, .019, h-.423, .014, k.trim)

