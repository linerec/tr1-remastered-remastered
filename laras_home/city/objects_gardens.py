"""Boundaries, garden tools, wash day and the bottom of the garden."""
from objects_kit import *

edges = 'coping wall_glass privet conifers pickets lap wire railings gate wicket'.split()
small = 'birdbath gnome roses border mower bunker butt dustbin hutch sundial compost urn cold_frame wheelbarrow'.split()
large = 'line rotary shed greenhouse swing garage privy'.split()
flat = 'mosaic cobbled_drain'.split()


def boundary(k, name):
    s, f, b = k.s, k.fine, k.block
    w = (1.85, 2.25)[s]
    if name in ('coping', 'wall_glass'):
        h = (.76+.1*s if name == 'coping' else 1.74+.12*s)
        k.matter = 'brick'
        b(0, -.07, 0, w, h+.07, .225, ('brick_dark', 'brick_red')[s])
        b(0, h, 0, w, .09, .29, stone, .013)
        for a in pair:
            x = a*(w/2-.16)
            b(x, -.05, 0, .32, h+.32, .32, 'brick_red' if not s else 'brick_stock')
            b(x, h+.27, 0, .38, .09, .38, 'concrete', .015)
            if f and not s:
                k.drum(x, h+.36, 0, .135, .095, stone, .045, 4)
        if f and name == 'wall_glass':
            for x in np.arange(-w/2+.36, w/2-.32, .069):
                with k.at(x, h+.08, k.r.uniform(-.075, .075), roll=k.r.uniform(-31, 32)):
                    k.drum(0, 0, 0, .032, k.r.uniform(.045, .12), (green, 'chrome')[int(abs(x*27))%2], .002, 3)
        k.solid(0, 0, 0, w, h+.09, .25)
    elif name in ('privet', 'conifers'):
        m = k.photos.get('hedge_privet' if name == 'privet' else 'hedge_conifer', 'hedge')
        k.matter = 'leaves'
        h = (1.08 if name == 'privet' else 1.52)+s*.24
        b(0, -.05, 0, w, h, .74, m, .11)
        if f:
            for i in range(13):
                x = w*(i/13-.46)
                k.ball(x, h-.13, k.r.uniform(-.17, .17), .19, m, (.14+s*k.r.uniform(.04, .27))*(1.55 if name == 'conifers' else 1))
        k.solid(0, 0, 0, w, h, .72)
    elif name in ('railings', 'gate'):
        if name == 'gate':
            w = 1.93+.2*s
        k.railings(w, 1.03+.18*s, 0, m=(iron, green)[s], points=True)
        if name == 'gate':
            b(0, .09, .009, .064, 1.04, .079, iron)
            k.rod((-w/2, .15, -.04), (w/2, .93, -.04), .037, iron)
            b(w/2-.06, .81, .04, .22, .04, .06, zinc)
            if f:
                for y in (.19, .85):
                    k.drum(-w/2, y, .042, .036, .16, iron)
    else:
        k.matter = 'steel' if name == 'wire' else 'wood'
        if name == 'wicket':
            w = 1.92+.17*s
        h = (1.72 if name in ('wire', 'lap') else .87)+s*.12
        m = (chalk, k.wood)[s] if h < 1 else k.wood
        if name == 'wire':
            m = zinc
        for a in pair:
            b(a*w/2, -.05, 0, .084, h+.14, .084, m, .009)
        for y in (.16, h-.16):
            b(0, y, -.013, w, .065, .052, m)
        if name == 'wire':
            if 'fence_mesh' in k.photos:
                k.quads([[(-w/2, .06, .02), (w/2, .06, .02), (w/2, h, .02), (-w/2, h, .02)]],
                        k.photos['fence_mesh'], uv=[np.array(uv)*(w, h)], two=True)
            else:
                for a in pair:
                    for u in np.linspace(.05, w+h-.05, 36 if f else 7):
                        k.rod((a*(min(w, u)-w/2), max(0, u-w), .02), (a*(max(0, u-h)-w/2), min(h, u), .02), .008, zinc)
        elif name == 'lap':
            b(0, -.023, .019, w, h, .016, m)
            n = 14 if f else 1
            for i in range(n):
                b(0, i*h/n-.03, .035+.006*(i%2), w, h/n+.034, .033, m)
            for x in (-.4, .4):
                b(x, 0, .078, .046, h, .052, oak)
        else:
            n = int(w/.126) if f else 8
            for i in range(n):
                x = (w-.1)*((i+.5)/n-.5)
                b(x, .05, .031, .084 if f else w/n*.72, h-.05, .03, m)
                if f:
                    k.poly([(x-.042, h, .046), (x+.042, h, .046), (x, h+.066, .046)], m)
                    k.drum(x, h, .031, .04, .064, m, .001, 4)
            if name == 'wicket':
                k.rod((-w*.46, .14, -.048), (w*.46, h-.13, -.048), .06, oak)
                b(w*.45, .64, .09, .16, .045, .045, iron)


def flowerpot(k, w, h, colour, key):
    k.drum(0, -.023, 0, w*.36, h, colour, w*.49)
    k.drum(0, h-.07, 0, w*.52, .085, colour)
    if k.fine:
        k.drum(0, h+.014, 0, w*.45, .004, 'soil')
    k.foliage(0, h, 0, w*1.44, w*1.28, key, True)
    k.solid(0, 0, 0, w, h, w, True)


def garden(k, name):
    s, f, b, c = k.s, k.fine, k.block, k.drum
    k.matter = 'stone'
    if name in ('mosaic', 'cobbled_drain'):
        w, d = (1.08, 3.5) if name == 'mosaic' else (1.5, 3)
        b(0, -.056, 0, w, .075, d, 'cobbles' if w > 1.2 else 'tiles')
        for a in pair:
            b(a*(w/2-.06), -.04, 0, .12, .068, d, ('brick_blue', 'brick_stock')[s])
        if name == 'cobbled_drain':
            b(0, .018, 0, .17, .006, d, iron)
            if f:
                for z in np.arange(-1.45, 1.5, .05+s*.025):
                    b(0, .024, z, .14, .004, .024, black)
        elif f:
            for i in range(15):
                with k.at(y=.019, z=.22*(i-7), turn=45):
                    b(0, 0, 0, .14, .005, .14, (chalk, iron)[(s+i)%2])
    elif name in ('birdbath', 'sundial', 'urn'):
        h = .72+s*.14
        m = (stone, 'sandstone')[s]
        k.lathe([(.27, -.04), (.27, .064), (.16, .1), (.1, .2), (.078, h-.13), (.15, h-.05), (.15, h)], 14 if f else 6, m)
        if name == 'birdbath':
            k.lathe([(.14, h), (.35, h+.085), (.35, h+.12), (.31, h+.12), (.305, h+.084)], 18 if f else 6, m)
            c(0, h+.082, 0, .304, .007, paint(97, 126, 133))
        elif name == 'urn':
            with k.at(y=h):
                flowerpot(k, .48, .32, m, 'shrub_2')
            k.parts_body.clear()
        else:
            c(0, h, 0, .22, .036, 'copper')
            k.rod((0, h+.03, -.12), (0, h+.21, .09), .026, iron)
            if f:
                for i in range(12):
                    with k.at(turn=30*i):
                        b(0, h+.036, .154, .009, .004, .066, gold)
    elif name == 'gnome':
        c(0, -.02, 0, .129, .062, green)
        k.ball(0, .153, 0, .11, k.trim, .14)
        c(0, .245, 0, .11, .115, chalk, .08)
        c(0, .35, 0, .105, .19+s*.055, k.body, .006)
        if f:
            k.ball(0, .312, .063, .072, paint(203, 150, 109))
            k.ball(0, .3, .13, .023, clay)
            for a in pair:
                k.ball(.054*a, .065, .063, .047, iron)
                k.ball(.028*a, .33, .13, .009, black)
                k.ball(.103*a, .208, .046, .042, k.trim, .06)
            k.ball(0, .253, .094, .06, chalk, .077)
    elif name == 'roses':
        flowerpot(k, .48+.15*s, .38, (clay, blue)[s], 'rose_'+str(s+1))
    elif name == 'border':
        b(0, -.046, 0, 1.9, .15, .51, 'soil')
        for a in pair:
            b(0, -.038, a*.26, 1.92, .17, .05, ('brick_red', oak)[s])
        for i in range(3 if f else 2):
            k.foliage((i/(2 if f else 1)-.5)*1.45, .08, 0, .68 if f else .83, .38+.09*sin(i), ('rose_1', 'shrub_6')[(i+s)%2], True)
        k.solid(0, 0, 0, 1.93, .14, .56)
    elif name in ('mower', 'wheelbarrow'):
        k.matter = 'steel'
        if name == 'mower':
            for a in pair:
                for z in (-.27, .27):
                    k.wheel(.271*a, .09, z, .101, .063)
            b(0, .084, 0, .52, .12, .73, k.body, .043)
            b(0, .204, .04, .32, .19, .36, iron, .041)
            b(0, .115, -.49, .43, .236, .31, green, .028)
            if f:
                c(0, .39, .05, .124, .047, black)
                for i in range(7):
                    b(0, .435, -.017+.023*i, .149, .008, .009, zinc)
            k.solid(0, 0, -.12, .6, .36, 1)
        else:
            k.wheel(0, .179, .54, .185, .095, red)
            b(0, .354, 0, .57, .29, .89, (zinc, green)[s], .036)
            b(0, .634, 0, .63, .04, .95, iron, .01)
            b(0, .671, 0, .566, .008, .883, 'soil')
            for a in pair:
                k.rod((a*.08, .178, .54), (a*.21, .37, 0), .042, iron)
                b(.21*a, -.025, -.32, .045, .4, .05, iron)
            k.solid(0, 0, 0, .6, .67, .94)
        for a in pair:
            k.rod((a*.21, .17 if name == 'mower' else .37, -.2), (a*.24, .93 if name == 'mower' else .49, -1), .033, zinc)
        if name == 'mower':
            b(0, .91, -1, .52, .046, .053, black)
    elif name in ('dustbin', 'butt', 'compost'):
        r, h, m = {'butt': (.345, 1.06, k.trim), 'dustbin': (.25, .72, zinc), 'compost': (.45, .89, green)}[name]
        h += s*.086
        k.matter = 'steel' if name == 'dustbin' else 'plastic'
        c(0, -.04, 0, r*.91, h+.04, m, r)
        c(0, h-.03, 0, r*1.05, .085, m, .13)
        if f:
            for y in (.055, h*.31, h*.73, h-.05):
                c(0, y, 0, r*(.93+.1*y/h), .03, m)
            if name == 'butt':
                b(0, .1, r, .05, .057, .17, iron)
                b(0, .15, r+.05, .09, .023, .028, red)
            elif name == 'compost':
                b(0, .02, r*.95, .29, .26, .046, iron)
            else:
                for a in pair:
                    b(a*r, h*.8, 0, .056, .06, .142, iron)
                b(0, h+.054, 0, .13, .038, .036, iron)
        k.solid(0, 0, 0, 2*r, h+.04, 2*r, True)
    else:
        k.matter = 'wood'
        base = .44 if name == 'hutch' else -.045
        h = {'hutch': .58, 'bunker': .76, 'cold_frame': .4}[name]+s*.1
        m = 'concrete' if name == 'bunker' else k.wood
        if base > 0:
            k.feet(1.24, .6, base, oak)
        b(0, base, 0, 1.35, h, .69, m, .016)
        with k.at(0, base+h, 0, tilt=5):
            b(0, -.02, 0, 1.43, .062, .78, 'glass' if name == 'cold_frame' else 'felt')
            if f:
                for x in (-.68, 0, .68):
                    b(x, .042, 0, .034, .025, .78, oak)
        if name != 'cold_frame':
            b(-.21, base+.063, .353, .784, h-.15, .02, iron)
            if f:
                if name == 'hutch':
                    for x in np.arange(-.58, .18, .045):
                        b(x, base+.065, .372, .009, h-.15, .012, zinc)
                b(.29, base+.22, .38, .162, .038, .048, zinc)



def yard(k, name):
    f, b, s = k.fine, k.block, k.s
    k.matter = 'wood'
    if name in ('line', 'swing', 'rotary'):
        rotary = name == 'rotary'
        w = 2.7 if name == 'swing' else 3.55+.44*s
        h = 2.22 if name == 'swing' else 1.88
        if rotary:
            k.drum(0, -.06, 0, .037, 2, zinc)
            k.solid(0, 0, 0, .08, 1.94, .08, True)
            for a in range(4):
                with k.at(turn=a*90):
                    k.rod((0, 1.32, 0), (1, h, 1), .026, zinc)
                    for z in ((.45, .7, 1) if f else (1,)):
                        k.rod((-z, 1.32+.56*z, z), (z, 1.32+.56*z, z), .009, iron)
        else:
            for a in pair:
                x = a*w/2
                if name == 'line':
                    k.drum(x, -.06, 0, .047, h+.16, zinc)
                    k.solid(x, 0, 0, .1, h, .1, True)
                else:
                    for t in pair:
                        k.rod((x, -.045, .84*t), (x, h+.04, 0), .075, k.trim)
                        k.solid(x, 0, .61*t, .11, 1.22, .47)
                    b(x, 1.13, 0, .06, .06, .86, k.trim)
            b(0, h-.01, 0, w+.09, .016 if name == 'line' else .09, .016 if name == 'line' else .09, iron)
        if name == 'swing':
            for x in (-.59, .59):
                b(x, .46, 0, .49, .064, .225, k.body, .018)
                k.solid(x, .46, 0, .49, .064, .225)
                for a in pair:
                    k.rod((x+a*.2, .5, 0), (x+a*.28, h, 0), .018, zinc)
            return
        for i in range(4 if rotary else 5):
            with k.at(0 if rotary else (i-2)*w/5, h, 0, turn=i*90 if rotary else 0):
                z = 1 if rotary else 0
                m = (chalk, blue, paint(178, 134, 142), chalk, green)[(i+s)%5]
                drop = .51+.13*((i+s)%4)
                if f:
                    x = np.linspace(-.265, .265, 10)
                    k.sheet([[(u, -v*drop, z+.028*sin(u*42)+v*v*.117) for u in x] for v in (0, .5, 1)], m, two=True)
                    for a in pair:
                        b(a*.222, -.044, z, .026, .09, .046, oak)
                else:
                    k.rect(-.265, -drop, .265, 0, z, m)
        return
    w, d, h = dict(shed=(2.33, 2, 1.8), greenhouse=(2, 2.9, 1.69), privy=(1.14, 1.45, 2.03),
                   garage=(3.15, 5.4, 2.29))[name]
    h += .1*s
    m = dict(shed=k.wood, greenhouse='glass', privy='brick_dark', garage='brick_red')[name]
    b(0, -.09, 0, w, h+.09, d, m)
    with k.at(turn=90):
        k.gable(-d/2, d/2, -w/2, w/2, h, .4, 'glass' if name == 'greenhouse' else ('felt', 'tiles')[s], over=.09, wall=m, thick=.074)
    k.solid(0, 0, 0, w, h+.16, d)
    z = d/2
    if name == 'garage':
        b(0, 0, z+.023, 2.45, 2.1, .048, k.trim, .014)
        photo = k.photos.get('garage_'+str(1+s))
        if photo is not None:
            k.rect(-1.18, .04, 1.18, 2.06, z+.051, photo, uv=uv)
        elif f:
            for y in np.arange(.1, 2.1, .145):
                b(0, y, z+.052, 2.39, .013, .014, iron)
            b(0, .93, z+.064, .19, .033, .035, zinc)
        # A restoration project outside on axle stands, bonnet and wheels off.
        if f:
            with k.at(z=z+2.12):
                k.feet(1.17, 2.27, .52, 'concrete', .27)
                b(0, .49, 0, 1.57, .44, 3.5, k.body, .11)
                b(0, .85, -.18, 1.41, .66, 1.98, 'glass', .16)
                b(0, 1.49, -.18, 1.32, .068, 1.72, k.body, .032)
                b(0, .92, 1.29, 1.21, .04, .7, black)
                b(0, .95, 1.26, .7, .15, .49, iron, .025)
                b(0, .676, 1.756, .811, .176, .021, black, .009)
                for x in np.arange(-.37, .41, .062):
                    b(x, .687, 1.773, .015, .149, .014, zinc)
                for x in np.arange(-.28, .32, .109):
                    b(x, 1.097, 1.26, .027, .028, .366, zinc)
                k.drum(.28, 1.122, 1.22, .072, .042, red)
                b(0, .489, 1.816, .432, .109, .018, chalk)
                k.sign('G13 HLD', 0, .511, 1.828, .063, iron)
                for side in pair:
                    b(side*.57, .753, 1.768, .021, .113, .018, iron)
                    b(side*.731, .729, 1.753, .066, .092, .018, gold)
                    k.rod((side*.702, .92, .816), (side*.641, 1.496, .645), .061, k.body)
                    b(side*.581, -.027, 1.14, .35, .19, .35, 'concrete', .011)
                    b(side*.581, .184, 1.14, .35, .03, .35, 'brick_dark')
                b(0, .937, .829, 1.344, .034, .031, rubber)
                b(0, .6, 1.75, 1.52, .089, .096, zinc)
                for a in pair:
                    b(.56*a, .75, 1.746, .29, .11, .029, chalk)
                    for t in pair:
                        b(.68*a, .91, -.18+.87*t, .068, .59, .078, k.body)
                        with k.at(.774*a, .57, 1.14*t, roll=90):
                            k.drum(0, -.066, 0, .257, .135, rubber)
                            k.drum(0, -.081, 0, .148, .165, 'rust')
        else:
            b(0, .46, z+2.12, 1.57, .47, 3.5, k.body)
            b(0, .93, z+1.94, 1.35, .58, 1.9, iron)
            k.feet(1.17, 2.27, .5, 'concrete', .27, 0)
        k.solid(0, 0, z+2.12, 1.57, 1.53, 3.5)
    else:
        b(-w*.25 if name == 'shed' else 0, 0, z+.024, .81, h-.07, .05, 'glass' if name == 'greenhouse' else k.trim)
        if f:
            if name == 'greenhouse':
                for side in pair:
                    for y in (.11, .78, 1.28, h-.05):
                        b(0, y, side*(z+.061), w, .036, .045, zinc)
                        b(side*w/2, y, 0, .043, .035, d, zinc)
                    b(0, 0, side*(z+.059), w+.012, .19, .091, 'brick_dark')
                    for x in (-.74, -.412, 0, .412, .74):
                        b(x, .16, side*(z+.056), .037, h+.23-.4*abs(x), .046, zinc)
                    for a in pair:
                        k.rod((0, h+.392, side*(z+.071)), (a, h-.014, side*(z+.071)), .059, zinc)
                b(.321, .91, z+.098, .15, .046, .06, iron)
                for a in pair:
                    for t in np.linspace(-d/2, d/2, 6):
                        b(w*.5*a, 0, t, .04, h, .04, zinc)
                        k.rod((w*.5*a, h+.08, t), (0, h+.48, t), .045, zinc)
                    b(a*.41, 0, z+.05, .035, h, .034, zinc)
            else:
                x = -w*.25 if name == 'shed' else 0
                for a in pair:
                    b(x+a*.415, 0, z+.05, .046, h, .04, oak)
                    b(x-.255, h*(.49+.32*a), z+.061, .32, .043, .03, iron)
                b(x+.31, .87, z+.071, .124, .038, .05, zinc)
                if name == 'shed':
                    b(.49, .75, z+.01, .85, .73, .05, chalk)
                    b(.49, 1.13, z+.071, .85, .035, .038, chalk)
                    b(.49, .71, z+.064, .917, .062, .129, oak)
                    for a in pair:
                        b(a*(w/2-.04), 0, z+.02, .082, h, .075, oak)
                    for a in pair:
                        b(.49+a*.2, .8, z+.04, .37, .63, .022, 'glass')
                else:
                    b(0, h-.36, z+.053, .37, .16, .02, black)
                    for y in (h-.34, h-.28, h-.22):
                        b(0, y, z+.07, .38, .025, .038, oak)

