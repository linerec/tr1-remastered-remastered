"""Kingsmere's three machines. Metres, z out of the front. Moving parts have
their origins at the bearings, except for a horse (middle of the barrel).
See city_rides.cpp for the stroke and the section through the slide.
"""
from math import pi, sin, cos, tau
import numpy as np
from kit import rgb, arch, rect
from boats import WHITE, CREAM, RED, BLUE, NAVY, TEAL, YELLOW, VARNISH

ivory, scarlet, sea, night, honey = [('gloss', c) for c in
    (rgb(255, 238, 194), rgb(180, 29, 37), TEAL, NAVY, rgb(248, 185, 53))]
enamel, brass, iron = ('plating', WHITE), 'gilt', 'steel'
lamp, ruby = ('lamp', rgb(255, 208, 115)), ('lamp', rgb(255, 70, 44))
dark, hide = ('gloss', rgb(30, 19, 28)), ('gloss', rgb(91, 38, 21))
names = 'PIP DAISY BESS JET CLOUD POPPY ROSE TOBY NELL JUNE BLAZE LADY BOB JASPER DOT STAR MAY IVY DUKE PEARL JIM BELLE KIT JACK'.split()


def bulbs(k, points, r=.065, m=lamp):
    # Faceted cut glass, in one batch.
    p = np.asarray(points).reshape(-1, 1, 3)
    a = np.arange(7)*tau/6
    o = r*np.stack([np.sin(a), a*0, np.cos(a)], 1)
    g = [p+o*w+(0, y*r, 0) for w, y in ((.01, -1), (.87, -.5), (.87, .5), (.01, 1))]
    k.quads(np.concatenate([np.stack([u[:, :-1], u[:, 1:], v[:, 1:], v[:, :-1]], 2).reshape(-1, 4, 3)
                            for u, v in zip(g, g[1:])]), m)


def bead(k, x, y, z, a, b, c, m, n=8):
    with k.at(x, y, z, scale=(a, b, c)):
        k.lathe([(.02, -1), (.81, -.64), (1, 0), (.81, .64), (.02, 1)], n, m, cap=False)


def scroll(k, x, y, z, w, m=brass):
    a = np.linspace(-pi*.45, pi*2.3, 15)
    r = np.linspace(w, .01, len(a))
    k.tube(np.c_[x+r*np.cos(a), y+r*np.sin(a), z+a*0], abs(w)*.105, m, 5)


def horse(k, index):
    # Oval sections along the spine. At the poll the section turns right
    # over, so that the jaw points down and the nose projects ahead.
    coat = 'gloss'
    cloth = (scarlet, sea, night, ('gloss', rgb(93, 43, 107)))[index % 4]
    hair = dark if index % 3 else ('gloss', rgb(245, 193, 110))

    def carve(rows, m=coat, n=10):
        a = np.linspace(0, tau, (n if k.fine else 5)+1)
        rings = []
        for x, y, u, v, w in rows:
            rings.append(np.stack([x+u*np.cos(a), y+v*np.cos(a), w*np.sin(a)], 1))
        k.sheet(rings, m, along=True, flip=True)

    carve([(-.69, .04, 0, .01, .01), (-.64, .03, 0, .17, .15), (-.49, .01, 0, .255, .223),
           (-.31, -.02, 0, .245, .22), (-.11, -.055, 0, .234, .2), (.17, -.05, 0, .239, .205),
           (.41, -.016, 0, .272, .222), (.54, .078, -.118, .229, .189),
           (.555, .25, -.191, .094, .14), (.565, .462, -.17, .04, .105),
           (.62, .61, -.157, .102, .111), (.739, .683, -.074, .16, .123),
           (.853, .677, .062, .144, .118), (.938, .603, .066, .084, .088),
           (1.066, .476, .063, .081, .095), (1.097, .429, .046, .039, .074),
           (1.103, .402, .01, .01, .012)])
    k.tube([(-.59,.16,0),(-.77,.14,0),(-.91,-.025,.03),(-1,-.18,.04),(-1.2,-.26,0),(-1.25,-.23,0)],
           [.055,.114,.108,.073,.037,.003], hair, 8 if k.fine else 4)
    k.tube([(.21,.167,0),(.364,.41,0),(.423,.655,0),(.541,.811,0),(.73,.838,0),(.92,.777,0)],
           [.025,.073,.083,.096,.072,.009], hair, 8 if k.fine else 4)
    for s in (-1, 1):
        z = s*.126
        leg = [(.42,-.04,z),(.48,-.19,z),(.76,-.238,z),(.936,-.245,z),(1.14,-.373,z)] if s > 0 else [
            (.425,0,z),(.51,-.17,z),(.734,-.321,z),(.61,-.52,z),(.483,-.593,z)]
        hind = [(-.46,0,z),(-.51,-.16,z),(-.79,-.305,z),(-.959,-.494,z),(-1.09,-.532,z)] if s < 0 else [
            (-.48,0,z),(-.397,-.207,z),(-.607,-.399,z),(-.45,-.628,z),(-.357,-.68,z)]
        for path in (leg, hind):
            k.tube(path, [.111,.103,.063,.037,.051], coat, 7 if k.fine else 4)
            p, q = np.array(path[-2:])
            k.tube([q, q+(q-p)*.39], [.048,.069], dark, 7 if k.fine else 4)
            if k.fine:
                bead(k, *path[2], .075, .068, .06, coat, 6)
                k.tube([q*.72+p*.28,q], [.046,.054], ivory, 6)
    if not k.fine:
        k.tube([(-.32,.16,0),(.18,.16,0)], .145, cloth, 5)
        return
    k.tube([(.766,.588,0),(.879,.457,0),(1.018,.331,0),(1.067,.334,0)], [.107,.059,.047,.02], coat, 9)
    k.tube([(.84,.52,0),(.995,.417,0),(1.052,.379,0)], [.043,.024,.009], dark, 6)
    k.tube([(1.02,.42,0),(1.055,.399,0)], .025, ivory, 6)
    # Velvet saddlecloth, rolled edges, raised cantle, stirrup irons.
    a = np.linspace(-1.87, 1.87, 13)
    for row, m in (([(-.403,.02),(-.26,.018),(.05,.02),(.224,.02)], cloth),
                   ([(-.332,.118),(-.262,.053),(-.10,.02),(.105,.04),(.17,.092)], hide)):
        k.sheet([np.stack([a*0+x, .27*np.cos(a)+h-.062, (.22+h*.16)*np.sin(a)], 1)
                 for x,h in row], m, flip=True, two=True)
    for x, h in ((-.336,.118),(.17,.092)):
        k.tube(np.stack([a*0+x,.27*np.cos(a)+h-.062,.239*np.sin(a)], 1), .021, brass, 6)
    for s in (1,-1):
        with k.at(scale=(1,1,s)):
            k.tube([(.671,.789,.067),(.634,.892,.076),(.647,.993,.094)], [.047,.036,.002], coat, 7)
            for x,y,r in ((.64,.805,.115),(.539,.761,.142),(.455,.674,.142),(.414,.561,.133),(.367,.437,.112),(.295,.312,.099)):
                k.tube([(x,y,.035),(x-.07,y-.049,.101),(x-.118,y-.147,.134),(x-.216,y-.156,.107)],
                       [.047,r*.48,r*.26,.005], hair, 6)
            bead(k,.842,.704,.117,.042,.041,.017,brass)
            bead(k,.85,.706,.13,.031,.032,.015,dark)
            bead(k,.86,.719,.144,.009,.008,.005,ivory,5)
            bead(k,1.073,.475,.092,.022,.018,.014,dark)
            k.tube([(.677,.84,.093),(.764,.65,.13),(.974,.432,.098),(.99,.383,.052)], .019, cloth, 6)
            k.tube([(1.066,.562,0),(1.035,.517,.087),(.969,.422,.091),(.928,.399,.047)], .016, brass)
            k.tube([(.969,.431,.102),(.686,.294,.17),(.398,.24,.199),(.229,.335,.127)], .012, hide, 5)
            k.tube([(-.401,-.111,.221),(-.25,-.167,.209),(.21,-.104,.225)], .014, brass)
            k.tube([(-.04,.167,.196),(.029,-.127,.246),(.007,-.382,.254)], .023, hide)
            k.tube([(.007,-.372,.254),(-.071,-.461,.254),(-.075,-.517,.254),(.102,-.517,.254),(.087,-.438,.254),(.007,-.372,.254)], .015, brass)
            scroll(k,-.48,.034,.226,.099)
            for x,y,z in ((-.256,-.031,.229),(.433,.091,.222),(.759,.649,.132)):
                for i in range(5):
                    t = i*tau/5
                    bead(k,x+.033*sin(t),y+.033*cos(t),z,.026,.026,.011,scarlet,5)
                bead(k,x,y,z+.01,.024,.024,.013,honey,5)
            with k.at(.538,.404,.151,0 if s==1 else 180,roll=s*21):
                k.box(-.164,-.048,-.049,.164,.048,0,night,bevel=.012)
                k.letters(names[index],0,-.027,0,.057,ivory,deep=.005,lift=.003,wide=.295)


def spindle(k):
    k.lathe([(.065,-1.64),(.065,-.86),(.044,-.8),(.044,1.74),(.097,1.82),(.061,2.53)], 10 if k.fine else 5, brass)
    if k.fine:
        a = np.linspace(0, 11*tau, 120)
        k.tube(np.stack([.044*np.sin(a),np.linspace(-.8,1.79,len(a)),.044*np.cos(a)],1),.013,honey,4)
        for y in (-.8,.38,1.78):
            k.lathe([(.056,0),(.078,.025),(.078,.057),(.052,.08)],10,brass,(0,y,0))


def gallopers(k):
    from seaside import onion
    n = 64 if k.fine else 24
    k.lathe([(7.22,0),(7.22,.19),(7.18,.24),(6.88,.24),(6.88,.44),(6.81,.48),(0,.48)], n, 'planks')
    for r,y in ((7.22,.17),(6.89,.41),(1.81,.55),(1.81,3.25),(1.86,4.08)):
        k.lathe([(r,y-.06),(r+.015,y),(r,y+.05)], n, scarlet, cap=False)
        if k.fine:
            k.lathe([(r+.016,y),(r+.016,y+.024)], n, brass, cap=False)
    k.lathe([(1.81,.48),(1.81,.8),(1.62,.88),(1.62,3.52),(1.84,3.61),(1.84,4.41)], 16, sea, cap=False)
    k.lathe([(0,4.55),(6.97,4.24)], n, ivory, cap=False)
    for i in range(16):
        a, b = tau*i/16, tau*(i+1)/16
        def roof(q,y,t):
            return q*sin(t), y, q*cos(t)
        k.sheet([[roof(q,y,t) for q,y in ((7.13,5.02),(3.5,6.14),(1.04,7.39))] for t in (a,b)],
                ('cloth', RED if i%2 else CREAM))
        with k.at(turn=360*(i+.5)/16):
            k.box(-1.39,4.17,6.87,1.39,5.12,7.04, sea if i%2 else scarlet)
            k.box(-.646,1.1,1.52,.646,3.17,1.644,night)
            if not k.fine:
                bulbs(k,[(x,4.932,7.125) for x in (-1.08,-.36,.36,1.08)],.115)
                continue
            # A looking glass surrounded by two wings of acanthus.
            bead(k,0,4.66,7.077,.602,.481,.116,brass,14)
            bead(k,0,4.66,7.136,.516,.39,.102,'glass',16)
            for s in (-1,1):
                with k.at(scale=(s,1,1)):
                    scroll(k,.865,4.632,7.105,.29)
                    k.tube([(.08,4.19,7.106),(.368,4.092,7.11),(.72,4.154,7.11),(1.19,4.48,7.11),(1.34,4.447,7.107)],
                           [.036,.074,.079,.043,.013],brass)
                    k.tube([(.562,1,1.713),(.562,3.26,1.713)],.048,brass,7)
            bulbs(k,[(x,y,7.15) for x in np.linspace(-1.26,1.26,11) for y in (4.28,5.013) if abs(x)>.52],.075)
            # Alternating pipe ranks and panel mirrors.
            if i%2:
                k.glaze(arch(0,1.24,.96,1.82),1.736,.025,1,1,brass,lit=False)
            else:
                for j in range(-3,4):
                    h = 2.44+.19*abs(j)
                    k.lathe([(.023,1.19),(.073,1.52),(.073,h),(.081,h+.05)],8,'steel',(j*.146,0,1.72))
                    k.rect(j*.146-.048,1.575,j*.146+.048,1.62,1.797,dark)
            k.tube([(0,4.428,1.71),(0,4.177,6.92)],.094,scarlet,7)
            bulbs(k,[(0,4.344-q*.052,q) for q in np.arange(2.1,6.94,.53)],.062)
    onion(k,0,7.25,0,1.07,brass,24)
    for i in range(8):
        with k.at(turn=i*45):
            k.tube([(.28,3.856,1.59),(.28,3.856,6.78)],.067,iron,6)
            for z in (3.24,4.66,6.08):
                k.lathe([(.096,.48),(.125,.52),(.084,.63),(.075,1.075),(.105,1.12)],8,brass,(.28,0,z))
                if k.fine:
                    with k.at(.28,3.856,z-.08,tilt=90):
                        k.lathe([(.266,0),(.266,.12)],12,scarlet)
                    k.tube([(.28,3.85,z+.052),(.28,3.25,z+.052)],.054,brass)


def crank(k):
    k.tube([(0,0,0),(.222,0,0),(.222,0,.115)],.054,brass,6)
    bead(k,.222,0,.11,.084,.084,.08,iron)


def mat(k):
    k.box(-.45,0,-.52,.45,.043,.788,('cloth',rgb(168,99,44)),bevel=.016)
    k.tube([(-.45,.06,.767),(.45,.06,.767)],.066,hide,9)
    for s in (-1,1):
        k.tube([(s*.405,.041,-.51),(s*.405,.041,.785)],.015,honey)
        # Raised loops at the forward corners of the hand hold.
        k.tube([(s*.401,.041,.059),(s*.356,.321,.178),(s*.351,.339,.289),(s*.406,.04,.464)],.023,hide)


def helter(k):
    # The top landing has a break in the rail at +z. A straight tangent
    # follows the spiral on the seaward side; the padding faces the run.
    n = 48 if k.fine else 18
    def radius(y):
        return 3.08-.105*y
    for i in range(9):
        lo, hi = 11.8*i/9, 11.8*(i+1)/9
        k.lathe([(radius(lo),lo),(radius(hi),hi)], n, ('boards', RED if i%2 else CREAM), cap=False)
        if k.fine:
            r = radius(lo)
            k.lathe([(r,lo),(r+.03,lo+.025),(r+.025,lo+.054),(r-.01,lo+.078)],n,ivory,cap=False)
    for i in range(1,9):
        y = 1.24*i
        with k.at(turn=90-i*100+52):
            with k.at(0,y,radius(y)+.045,tilt=-6):
                k.box(-.342,0,-.16,.342,.87,.034,night)
                if k.fine:
                    k.glaze(arch(0,.031,.563,.786),.102,.043,2,2,ivory,.03,lit=False,sill=ivory)
    t = np.linspace(0,1,181 if k.fine else 66)
    a = pi*.5+t*5*pi
    y = 11.8-11.58*t
    r = radius(y)+.628
    c,s = np.cos(a),np.sin(a)
    def path(w,h):
        return np.vstack([np.c_[(r+w)*c,y+h,(r+w)*s],[(x,.22+h,-r[-1]-w) for x in (1.3,2.6,4.45)]])
    def strip(section,m):
        k.sheet(np.stack([path(*q) for q in section],1),m, smooth=False)
    strip([(-.64,.04),(-.48,0),(.44,0),(.627,.039)],honey)
    strip([(.65,.02),(.65,-.122),(-.65,-.122),(-.65,.02)],hide)
    for side in (-1,1):
        strip([(side*w,h) for w,h in ((.566,0),(.566,.411),(.659,.411),(.659,-.133))][::side],night)
        k.tube(path(.618*side,.419),.061,scarlet,7 if k.fine else 4)
        if k.fine:
            k.tube(path(.671*side,.261),.019,ivory,5)
    if k.fine:
        p = path(.66,-.097)[5:-3:6]
        q = path(-.65,-.097)[5:-3:6]
        k.bars(p,q,.112,enamel)
        k.bars(p,q-(0,1.25,0),.084,enamel)
        k.bars(p,p+(0,.52,0),.069,brass,up=(1,0,0))
        bulbs(k,p+(0,.601,0),.089)
        for x in (1.3,2.6,4.34):
            k.box(x-.053,0,-4.351,x+.053,.131,-3.018,night)
    with k.at(3.64,.223,-3.69,turn=90):
        mat(k)
        k.box(-.59,0,.711,.59,.59,.942,scarlet,bevel=.1)
        k.tube([(-.55,.539,.769),(.55,.539,.769)],.121,scarlet,10)
    # Top gallery, lantern and a ribbed cap.
    k.lathe([(1.83,11.41),(1.851,11.8),(0,11.8)],n,sea)
    # Leave the first quarter turn open above the chute.
    k.lathe([(1.83,11.49),(2.76,11.59),(2.931,11.8),(1.82,11.8)],n,sea,cap=False,arc=.708,a0=-pi*.5)
    k.lathe([(2.88,11.59),(2.932,11.74)],n,scarlet,cap=False,arc=.708,a0=-pi*.5)
    arc = np.linspace(0,tau*.708,29 if k.fine else 13)
    k.rail([(2.85*sin(b),11.8,2.85*cos(b)) for b in arc],1.12,ivory,.39 if k.fine else 2,3)
    for b in np.arange(8)*tau/8+pi/8:
        k.tube([(1.641*sin(b),11.75,1.641*cos(b)),(1.641*sin(b),14.15,1.641*cos(b))],.068,ivory)
    k.lathe([(0,14.042),(3.06,14.042),(3.06,14.214),(1.31,15.08),(.831,15.188)],n,scarlet,cap=False)
    k.lathe([(.75,15.18),(.75,16.01)],16,lamp)
    k.lathe([(.97,16.),(.916,16.17),(.21,16.52),(.021,17.16)],n,night)
    if not k.fine:
        u = np.arange(18)*tau/18
        bulbs(k,np.c_[3.08*np.sin(u),u*0+14.129,3.08*np.cos(u)],.115)
        bulbs(k,path(.67,.467)[2:-3:5],.107)
    if k.fine:
        u = np.arange(48)*tau/48
        bulbs(k,np.c_[3.08*np.sin(u),u*0+14.129,3.08*np.cos(u)],.087)
        for b in u[::4]:
            k.tube([(.756*sin(b),15.11,.756*cos(b)),(.756*sin(b),16.028,.756*cos(b))],.032,night)
            k.tube([(3.066*sin(b),14.22,3.066*cos(b)),(1.307*sin(b),15.103,1.307*cos(b))],.034,ivory)
    with k.at(3.08,0,0,90):
        k.box(-1.63,0,-.88,1.63,2.585,.414,('boards',TEAL))
        k.box(-1.781,2.48,-.923,1.781,2.68,.679,scarlet,bevel=.05)
        k.box(-1.772,2.635,-.37,1.772,3.416,.574,night,bevel=.072)
        k.letters('HELTER SKELTER',0,2.835,.572,.435,lamp,wide=3.17,deep=.043,lift=.001)
        k.box(-1.296,0,.402,-.146,2.271,.489,night)
        if not k.fine:
            return
        k.glaze(rect(.761,1.116,1.111,.963),.519,.079,3,1,ivory,lit=False,sill=ivory)
        k.letters('TICKETS',.77,2.191,.416,.151,lamp,deep=.01)
        for x in (-1.34,-.108):
            k.tube([(x,0,.509),(x,2.31,.509)],.066,ivory)
        for x in np.arange(-1.181,-.24,.148):
            k.box(x,0,.491,x+.126,2.222,.516,('boards',BLUE))
        bead(k,-.289,1.11,.546,.061,.062,.061,brass)
        for y in (2.711,3.353):
            bulbs(k,[(x,y,.602) for x in np.linspace(-1.623,1.623,19)],.05)
        for i in range(6):
            with k.at(.846,i*.119,1.158,turn=i%3*5):
                mat(k)


def wheel_frame(k):
    for z in (-3.6,3.6):
        for s in (-1,1):
            k.lattice((s*8.5,.6,z*1.35),(s*.4,21,z),(s*7.2,.6,z*1.35),(s*-.3,21,z),12 if k.fine else 5,.34,enamel)
            k.box(s*8.-1.2,0,z*1.35-.9,s*8.+1.2,.7,z*1.35+.9,'concrete','d')
            if k.fine:
                k.box(s*8.-1.14,.7,z*1.35-.72,s*8.+1.14,.808,z*1.35+.72,night)
                for u in (-.991,.991):
                    for v in (-.541,.541):
                        k.lathe([(.106,.81),(.106,.915),(.061,.921),(.061,.993)],6,iron,(s*8+u,0,z*1.35+v))
                p = np.linspace([s*8.5,.8,z*1.41],[s*.4,21,z*1.054],36)
                bulbs(k,p,.108)
        k.tube([(-4.6,9.66,z*1.17),(4.6,9.66,z*1.17)],.18,enamel)
    with k.at(0,21,-4.4,tilt=90):
        k.lathe([(0,0),(.94,0),(.94,.4),(.45,.5),(.45,8.3),(.94,8.4),(.94,8.8),(0,8.81)],24 if k.fine else 9,scarlet)
    k.box(-7.,0,-5.6,7.,1.1,5.6,'planks','d')
    for s in (-1,1):
        k.rail([(s*7,1.1,-5.6),(s*7,1.1,-1.72)],1.1,enamel,1.6,3)
        k.rail([(s*7,1.1,1.72),(s*7,1.1,5.6),(s*1.61,1.1,5.6)],1.1,enamel,1.6,3)
        k.rail([(s*.805,1.1,2.45),(s*.805,1.1,5.43)],1.,night,1.2,2)
        k.rail([(s*.805,1.1,2.45),(s*6.9,1.1,2.45)],1.,night,1.2,2)
        k.rail([(s*6.9,1.1,-2.47),(s*6.9,1.1,2.45)],1.,night,1.2,2)
        k.tube([(s*.805,1.1,2.45),(s*.805,2.281,2.45)],.074,scarlet)
        bead(k,s*.805,2.32,2.45,.109,.109,.109,lamp)
        k.tube([(s*1.59,.946,7.7),(s*1.59,2.09,5.6)],.054,scarlet)
        for i in (0,3,6):
            k.tube([(s*1.59,i*.157,7.64-i*.3),(s*1.59,1.01+i*.157,7.64-i*.3)],.042,enamel)
    k.rail([(-7,1.1,-5.6),(7,1.1,-5.6)],1.1,enamel,1.6,3)
    k.steps(-1.6,1.6,7.7,0,1.1,'planks',.3,7)
    k.box(-5.7,1.1,3.04,-3.25,2.103,5.08,('boards',RED))
    k.box(-5.7,2.1,3.04,-3.25,3.43,3.201,night)
    k.box(-5.84,3.43,2.91,-3.11,3.733,5.236,scarlet,bevel=.069)
    k.box(-5.84,3.681,2.91,-3.11,3.784,5.236,ivory)
    for x in (-5.621,-3.341):
        k.tube([(x,2.095,5.),(x,3.481,5.)],.081,ivory)
    if k.fine:
        k.box(-5.795,2.104,4.797,-3.202,2.192,5.253,hide)
        k.letters('BIG WHEEL',-4.471,1.453,5.09,.321,ivory,wide=2.18,deep=.031,lift=.004)
        k.letters('TICKETS',-4.471,3.492,5.236,.176,lamp,deep=.011,lift=.005)
        k.box(-5.414,2.19,4.727,-4.992,2.438,5.014,night,bevel=.04)
        bulbs(k,[(x,3.54,5.261) for x in (-5.66,-5.438,-3.473,-3.255)],.067)


def wheel_rim(k):
    a = np.arange(20)*tau/20
    for s in (-1,1):
        z = s*1.7
        def ring(q, angles=a, off=0):
            return np.c_[q*np.cos(angles),q*np.sin(angles),angles*0+z+off*s]
        for r in (17.5,16):
            k.line(ring(r,np.linspace(0,tau,81 if k.fine else 41)),.211,enamel,up=(0,0,1))
        k.bars(ring(.67,a,.91),ring(17.5),.156,enamel,up=(0,0,1))
        mid = ring(17.5,a+pi/20)
        k.bars(np.vstack([ring(16),mid]),np.vstack([mid,np.roll(ring(16),-1,0)]),.105,sea,up=(0,0,1))
        if k.fine:
            k.bars(ring(2,a+pi/10,.62),ring(16),.043,iron,up=(0,0,1))
            for r,m in ((4,ruby),(7,lamp),(10,('lamp',rgb(105,217,255))),(13,ruby),(16,lamp)):
                bulbs(k,ring(r,a,.916*(17.5-r)/17.5+.11),.122,m)
            for t in a:
                with k.at(17.5*cos(t),17.5*sin(t),z,tilt=s*90):
                    k.lathe([(.295,-.23),(.295,.192),(.191,.23),(.191,.29)],10,scarlet)
                    k.lathe([(.121,.29),(.121,.36)],6,brass)
        bulbs(k,ring(17.5,np.arange(80)*tau/80,.381),.147 if k.fine else .203)
        if not k.fine:
            for r,m in ((6,ruby),(11,lamp),(16,ruby)):
                bulbs(k,ring(r,a,.916*(17.5-r)/17.5+.123),.173,m)
            k.line(ring(17.5,np.linspace(0,tau,41),.177),.051,lamp,up=(0,0,1))
        with k.at(0,0,z,tilt=s*90):
            k.lathe([(.98,-.27),(1.351,.063),(1.351,.891),(.916,1.171)],24 if k.fine else 10,night)
            k.lathe([(1.39,.841),(1.39,.941)],24,brass,cap=False)
            if k.fine:
                bulbs(k,[(1.138*sin(t),1.123,1.138*cos(t)) for t in a],.106)
    k.bars(np.c_[17.5*np.cos(a),17.5*np.sin(a),a*0-1.7],np.c_[17.5*np.cos(a),17.5*np.sin(a),a*0+1.7],.155,iron)


def wheel_car(k):
    # A curved transom each side with a gap on the loading side.
    n = 28 if k.fine else 10
    k.lathe([(0,-2.401),(.811,-2.401),(1.062,-2.29),(1.067,-2.224),(0,-2.224)],n,'gloss')
    k.lathe([(1.04,-2.27),(1.128,-1.68),(1.144,-1.591),(1.062,-1.591),(.995,-2.225)],
            n,'gloss',arc=.815,a0=-pi*.315,cap=False)
    k.lathe([(1.14,-1.718),(1.153,-1.63)],n,ivory,arc=.815,a0=-pi*.315,cap=False)
    k.lathe([(0,-.491),(1.316,-.491),(1.316,-.422),(1.23,-.376),(.618,-.184),(.134,-.104),(.099,0)],
            n,'gloss')
    k.lathe([(0,-.513),(1.351,-.513),(1.351,-.442)],n,ivory,cap=False)
    for s in (-1,1):
        k.tube([(0,0,.987*s),(0,-.483,.987*s)],.067,iron)
        k.tube([(-.687,-1.639,.777*s),(-.561,-.457,.808*s),(.561,-.457,.808*s),(.687,-1.639,.777*s)],.044,enamel)
        k.tube([(s*.507,-2.22,-.314),(s*.507,-1.821,-.314)],.068,iron)
    k.box(-.856,-1.864,-.56,.856,-1.748,-.055,hide,bevel=.047)
    k.box(-.823,-1.839,-.659,.823,-1.366,-.54,hide,bevel=.054)
    k.box(-.53,-2.367,.89,.53,-2.284,1.291,iron)
    if k.fine:
        for y in (-1.622,-1.462):
            k.tube([(-.809,y,-.532),(.809,y,-.532)],.024,ivory)
        for x in np.arange(-.48,.49,.097):
            k.tube([(x,-2.279,.998),(x,-2.279,1.27)],.013,ivory,4)
        a = np.arange(16)*tau/16
        bulbs(k,np.c_[1.342*np.cos(a),a*0-.467,1.342*np.sin(a)],.056)
        for x in (-.692,.692):
            bead(k,x,-1.641,.872,.062,.062,.061,brass,6)


def bar(k):
    k.tube([(0,0,0),(1.357,0,0)],.039,iron)
    k.tube([(.136,0,0),(1.212,0,0)],.074,scarlet,9)
    bead(k,0,0,0,.113,.113,.116,brass)


def rope(k):
    a = np.linspace(-.84,.84,13)
    k.tube(np.c_[a,.833+.373*a*a,a*0],.037,scarlet,7)
    for x in (-.84,.84):
        k.lathe([(.151,0),(.151,.055),(.046,.125),(.046,1.074),(.072,1.141),(.01,1.216)],9,brass,(x,0,0))


def gate(k):
    for y in (.265,.589,.935):
        k.tube([(0,y,0),(1.597,y,0)],.049,scarlet)
    for x in (.417,.803,1.195,1.567):
        k.tube([(x,.272,0),(x,.94,0)],.027,ivory)


def mast(k):
    k.lathe([(.23,0),(.17,.067),(.066,.321),(.041,.381),(.041,1.308)],12, 'copper')
    with k.at(0,1.321,-.11,tilt=90):
        k.lathe([(.022,0),(.077,.043),(.077,.242),(.028,.292)],9,brass)


def sails(k):
    # Six curled tin pinwheel vanes instead of rectangular paddles.
    for i in range(6):
        with k.at(roll=i*60):
            points = []
            for j in range(7 if k.fine else 4):
                t=j/(6 if k.fine else 3)
                width=.034+.173*sin(t*pi*.827)
                points.append([(.145*t*t+u*width,.056+.482*t,.072*t*u-.033*t*t) for u in (-.61,0,.61)])
            k.sheet(points,scarlet if i%2 else ivory,two=True)
            if k.fine:
                k.tube([r[1] for r in points],.011,brass,5)
    bead(k,0,0,.043,.08,.08,.052,brass)

