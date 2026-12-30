"""Quay hardware and waiting loads."""
from objects_kit import *

trade = ('mooring chain anchor nets lobster fish_box cable_drum barrel forklift timber oil_tank bottles '
         'weighbridge trailer tyres site_office crates pallet sacks handcart').split()


def load(k, name):
    s, f, c, b = k.s, k.fine, k.drum, k.block
    m = k.trim
    if name in ('mooring', 'chain'):
        for x in ((-1.29, 1.29) if name == 'chain' else (0,)):
            b(x, -.039, 0, .55, .132, .51, 'rust', .018)
            c(x, .083, 0, .164, .477+.13*s, iron)
            c(x, .544+.13*s, 0, .237, .118, iron)
            k.solid(x, 0, 0, .411, .616+.13*s, .411, True)
            if f:
                for a in pair:
                    for t in pair:
                        c(x+.204*a, .083, t*.178, .027, .035, zinc, n=6)
        if name == 'chain':
            path = [(x, .18+.217*x*x+.13*s, 0) for x in np.linspace(-1.2, 1.2, 13 if f else 6)]
            k.tube(path, .028, 'rust', 5)
            if f:
                for i, (x, y, z) in enumerate(path):
                    with k.at(x, y, z, tilt=90*(i%2), roll=22*x):
                        k.tube([(.118*cos(a), .057*sin(a), 0) for a in np.arange(8)*pi/4], .014, iron, 4, closed=True)
            k.solid(0, .15, 0, 2.54, .22, .064)
    elif name == 'anchor':
        b(0, .018, 0, .162, 1.61, .167, 'rust', .016)
        b(0, 1.32, 0, 1.42+.29*s, .116, .117, iron, .016)
        for a in pair:
            k.rod((0, .078, 0), (.71*a, .491, 0), .154, iron)
            c(.71*a, .429, 0, .191, .352, iron, .008, 4)
        b(0, -.045, 0, 1.66, .142, .617, 'granite')
        k.tube([(.141*cos(a), 1.75+.142*sin(a), 0) for a in np.arange(10)*pi/5], .034, iron, 6, closed=True)
    elif name in ('nets', 'lobster'):
        if name == 'nets':
            cord = paint(69, 86, 59) if s else paint(92, 79, 58)
            if not f:
                b(0, -.02, 0, 1.22, .36, .79, cord)
                return
            for i in range(12):
                q = [(cos(a)*(.6+.047*sin(3*a+i)), .014+i*.037+.025*sin(4*a+i*.3), .39*sin(a))
                     for a in np.arange(14)*pi/7]
                k.tube(q, .026, cord if i%3 else iron, 4, closed=True)
            for i in range(12):
                a = i*pi/6
                k.rod((.604*cos(a), 0, .402*sin(a)), (.61*cos(a+.36), .427, .402*sin(a+.36)), .027, oak)
                k.ball(.57*cos(a), .436, .38*sin(a), .057, (red, chalk)[i%2])
        else:
            b(0, -.029, 0, .91, .093, .59, oak)
            for x in np.linspace(-.44, .44, 6 if f else 3):
                k.tube([(x, .048+.355*sin(a), .28*cos(a)) for a in np.linspace(0, pi, 9 if f else 5)], .019, oak, 4)
            for a in np.linspace(0, pi, 13 if f else 4):
                b(0, .049+.354*sin(a), .28*cos(a), .9, .031, .031, (green, iron)[s])
            if f:
                for a in pair:
                    for z in np.arange(-.24, .26, .048):
                        b(a*.435, .05, z, .017, .34*(1-(z/.281)**2)**.5, .014, iron)
    elif name in ('fish_box', 'crates', 'pallet', 'timber'):
        k.matter = 'wood'
        if name == 'timber':
            n = 7 if f else 1
            for i in range(n):
                for t in range(n):
                    b(.027*sin(i+t), .86*i/n-.029, 1.11*((t+.5)/n-.5), 3.63+s*.8, .86/n-.008, 1.11/n-.006, oak)
            for a in pair:
                b(1.17*a, -.045, 0, .056, .89, 1.13, iron)
        elif name == 'pallet':
            for i in range(3+s):
                for x in (-.49, 0, .49):
                    b(x, i*.149-.017, 0, .109, .117, .99, oak)
                for z in np.linspace(-.44, .44, 6 if f else 1):
                    b(0, i*.149+.1, z if f else 0, 1.2, .033, .126 if f else .97, 'planks')
        else:
            fish = name == 'fish_box'
            w, h, d, mat = (.721, .194, .47, (blue, chalk)[s]) if fish else (.852, .61, .679, 'planks')
            for i in range(3+s if fish else 2+s):
                with k.at(y=i*h-.024, turn=i*4):
                    b(0, 0, 0, w, h-.009, d, mat, .013)
                    b(0, h-.034, 0, w+.04, .034, d+.04, mat)
                    if f:
                        for t in pair:
                            if fish:
                                b(0, .086, d*t/2, .173, .048, .01, iron)
                            else:
                                k.rod((-.35, .045, t*d/2), (.35, h-.032, t*d/2), .073, oak)
                        if fish:
                            b(0, h, 0, w-.034, .006, d-.038, zinc)
                            for t in range(5):
                                with k.at(-.238+.12*t, h, 0, tilt=90):
                                    c(0, -.18, 0, .042, .335, 'steel', .014, 7)
    elif name in ('oil_tank', 'bottles', 'barrel'):
        r, h = dict(oil_tank=(.86, 2.21), bottles=(.154, 1.18), barrel=(.294, .883))[name]
        for x in ((-.178, .178) if name == 'bottles' else (0,)):
            c(x, -.041, 0, r, h+.032, k.body if x < 0 else m, n=18)
            c(x, h-.011, 0, r, .091, m, r*.68)
            for y in (.034, h*.37, h*.72, h-.061) if f else (.034,):
                c(x, y, 0, r+.017, .032, iron)
            c(x+r*.31, h+.079, 0, .044, .093, zinc)
            if f and name == 'oil_tank':
                for a in pair:
                    b(.179*a, 0, r, .044, h+.209, .046, zinc)
                for y in np.arange(.13, h, .26):
                    b(0, y, r+.012, .388, .034, .041, zinc)
                b(-.479, .84, .737, .277, .271, .036, gold)
                k.sign('OIL', -.479, .926, .758, .083, iron)
            if f and name == 'bottles':
                b(x, h+.149, 0, .121, .046, .038, red)
            k.solid(x, 0, 0, r*2, h+.079, r*2, True)
    elif name in ('tyres', 'cable_drum'):
        if name == 'tyres':
            if not f:
                c(0, -.023, 0, .331, .215*(3+s), rubber)
                return
            for i in range(3+s):
                y = .215*i-.023
                k.lathe([(.17, y), (.303, y), (.338, y+.031), (.338, y+.184), (.303, y+.215), (.17, y+.215), (.17, y)],
                        14 if f else 5, rubber, cap=False)
        else:
            c(0, 0, 0, .519, .884, iron)
            for y in (-.046, .873):
                c(0, y, 0, .636+.11*s, .074, 'planks', n=18)
            if f:
                for y in np.arange(.06, .876, .052):
                    c(0, y, 0, .536, .041, black)
                c(0, .946, 0, .093, .01, iron)
    elif name in ('handcart', 'forklift'):
        lift = name == 'forklift'
        w, h = (.996, 2.22) if lift else (.493, 1.27)
        for a in pair:
            x = a*w*.36
            b(x, .081, .67 if lift else 0, .088, h, .076, iron)
            b(x, .061, .99 if lift else .19, .133, .058, .947 if lift else .41, zinc)
            k.wheel(a*w*.49, .243 if lift else .123, .427 if lift else -.075, .254 if lift else .136, .142)
            if lift:
                k.wheel(a*w*.465, .2, -.626, .211, .136)
        if lift:
            b(0, .233, -.16, 1, .487, 1.49, k.body, .062)
            b(0, .699, -.636, 1, .47, .598, k.body, .044)
            b(0, .733, -.29, .48, .24, .43, black, .034)
            b(0, .967, -.438, .46, .42, .115, black, .028)
            k.feet(.884, 1.174, 2.08, iron, .054, .663)
            b(0, 2.074, 0, 1, .094, 1.314, iron)
            c(.316, 2.163, -.378, .083, .133, gold)
            if f:
                for y in (.22, 1.47, 2.21):
                    b(0, y, .66, .77, .064, .078, iron)
                k.rod((0, .67, .39), (0, 1.18, .224), .045, iron)
                c(0, 1.17, .218, .163, .024, black)
            k.solid(0, 0, -.094, 1.077, 1.16, 1.61)
            k.solid(0, 1.99, 0, 1, .18, 1.31)
            k.solid(0, 0, 1, .94, .13, .946)
        else:
            for y in (.19, .47, .96, h):
                b(0, y, 0, .44, .046, .056, k.trim)
            b(0, .119, .179, .43, .42+.12*s, .326, 'boards')
    elif name == 'sacks':
        for i in range(5 if f else 3):
            with k.at(.053*cos(i*2.4), .092+i*.188, .023*sin(i*2.4), turn=7*i-12, scale=(1, 1, .68)):
                cloth = paint(176, 153, 110) if s else paint(148, 126, 92)
                if not f:
                    b(0, -.103, 0, .79, .207, .68, cloth)
                    continue
                k.lathe([(.294, -.12), (.406, -.078), (.435, .013), (.402, .083), (.302, .114)], 11, cloth)
                k.lathe([(.435, -.008), (.44, .002), (.435, .012)], 11, oak, cap=False)
                b(.436, -.027, 0, .089, .06, .117, oak)
                b(0, -.031, .427, .146, .062, .025, k.trim)
    elif name == 'site_office':
        b(0, -.062, 0, 4.41, 2.49, 2.37, 'corrugated')
        b(0, 2.416, 0, 4.52, .146, 2.48, m)
        b(1.51, 0, 1.193, .96, 2.133, .053, m)
        for x in (-1.456, -.191):
            b(x, 1, 1.186, 1.06, .95, .052, 'glass')
            if f:
                for t in np.arange(-.48, .53, .118):
                    b(x+t, 1, 1.224, .022, .96, .021, iron)
        if f:
            b(1.16, .94, 1.247, .163, .039, .077, zinc)
            for x in (-1.456, -.191):
                for a in pair:
                    b(x, 1.46+a*.47, 1.244, 1.14, .062, .08, m)
                    b(x+a*.534, 1.01, 1.234, .046, .914, .062, m)
        k.sign('OFFICE', 1.507, 1.53, 1.224, .125)
    else:
        if name == 'weighbridge':
            b(0, -.05, 0, 3.124, .162, 7.3, 'steel')
            for a in pair:
                b(1.5*a, .108, 0, .121, .171, 7.3, k.body)
            b(1.47, .25, 3, .16, 1.64, .167, iron)
            b(1.47, 1.683, 3, .65, .379, .194, black)
            k.sign('0 KG', 1.47, 1.82, 3.101, .128)
            k.solid(0, 0, 0, 3.124, .114, 7.3)
        else:
            b(0, 1.04, 0, 2.41, .237, 7.29, iron)
            b(0, 1.268, 0, 2.4, 2.41, 7.26, 'corrugated')
            for a in pair:
                b(.841*a, -.044, -2.39, .141, 1.14, .14, zinc)
                b(1.192*a, 1.286, 0, .056, .249, 7.265, m)
                for z in (1.513, 2.569):
                    k.wheel(a*1.02, .472, z, .486, .32)
                if f:
                    b(.605*a, 1.319, 3.647, 1.17, 2.301, .04, chalk)
                    b(.715*a, 1.386, 3.684, .053, 2.141, .043, zinc)
                    b(.89*a, 1.064, 3.661, .36, .106, .039, red)

