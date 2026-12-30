"""Festival gondolas and their line, in metres. Cabin front is -z, the rope is y=0."""
import math
import numpy as np

import rope_line as line
from kit import Kit, disc, rgb

PI = math.pi
X, Y, Z = np.eye(3)
W = line.WIDE
H = line.FLOOR-line.ROOF
BOTTOM = line.FLOOR-line.UNDER
SILL = .84
DOOR = 1.92
OPEN = .461
LEAF = .426
G = line.GAUGE/2
WALK = .4-line.ROOF
EDGE = G-W-.45
cream = 'gloss', rgb(249, 234, 199)
white = 'gloss', rgb(251, 248, 231)
rim = 'gloss', rgb(183, 166, 129)
iron = 'gloss', rgb(74, 84, 85)
dark = 'gloss', rgb(34, 44, 48)
red = 'gloss', rgb(187, 46, 31)
gold = 'gloss', rgb(243, 181, 46)
green = 'gloss', rgb(27, 79, 74)
rust = 'gloss', rgb(154, 85, 45)
glass = 'carglass'
paint = 'gloss'                   # leave this to the tint of the moving thing


def ring(k, profile, material, a, b, n, **kw):
    k.lathe(profile, n, material, arc=(b-a)/(2*PI), a0=a, cap=False, **kw)


def circle(r, y, a):
    return np.array([r*math.cos(a), y, -r*math.sin(a)])


def face(k, y, radius, m, n, up=True):
    p = [circle(radius, y, a) for a in np.arange(n)*2*PI/n]
    k.poly(p if up else p[::-1], m)


def band(k, profile, m, a, b, n):
    """Fold a channel round the window opening, including its returns."""
    ring(k, profile, m, a, b, n)
    for t, s in ((a, 1), (b, -1)):
        k.poly([circle(r, h, t) for r, h in profile[:-1]][::s], m)


def waist(k, lod, leaf):
    a, b = (-LEAF, LEAF) if leaf else (OPEN, PI-OPEN)
    n = ((10, 4, 2) if leaf else (24, 8, 3))[lod]
    r = W if leaf else W-.049
    if lod == 2:
        ring(k, [(.86, 0), (r, SILL)], paint, a, b, n)
        return
    if lod:
        ring(k, [(.94, 0), (r, SILL)], paint, a, b, n)
    else:
        ring(k, [(r-(.055 if leaf else .083), 0), (r-.035, .19), (r-.004, .56), (r, SILL)],
             paint, a, b, n)
        ring(k, [(r-.035, SILL), (r-.075, .19), (r-(.08 if leaf else .112), 0)], ('lamp',rgb(142,99,54)), a, b, n, ao=.78)
        # The seams of the pressed skirt, and the two rows of rivets.
        for t in np.linspace(a+.018, b-.018, 2 if leaf else 5):
            with k.at(turn=math.degrees(t)-90):
                k.sheet([[(x,y,r+z) for y,z in ((.02,-.049 if leaf else -.074),(.19,-.032),(.56,-.001),(.82,.002))]
                         for x in (-.004,.004)],rim)
                for h, z in ((.22, r-.028), (.78, r+.004)):
                    k.ngon(disc(0,h,.012,6), z, iron)
                k.poly([(-.011,.77,r+.004), (.002,.66,r+.002), (.006,.77,r+.004)], rust)


def post(k, t, r, wide, jamb=False):
    """Bent extrusions, black rubber showing either side of each one."""
    with k.at(turn=math.degrees(t)-90):
        for lo, hi, w, z, m in ((SILL, DOOR, wide+.011, r-.018, dark),
                                  (0 if jamb else SILL, DOOR, wide, r-.005, cream)):
            path = [(0,lo,z-.038 if jamb else z)]
            if jamb:
                path.append((0,SILL,z))
            path.extend([(0,1.23,z+.012), (0,1.58,z), (0,hi,z-.061)])
            k.line(path, .034, m, w, up=X)
        for y in (SILL+.07, DOOR-.055):
            k.ngon(disc(0,y,.009,6), r+(.016 if y<1 else -.033), iron)


def pane(k, lod, leaf):
    a, b = (-LEAF, LEAF) if leaf else (OPEN, PI-OPEN)
    n = ((10, 4, 2) if leaf else (24, 8, 3))[lod]
    r = W-.032 if leaf else W-.079
    if lod:
        ring(k, [(r,SILL),(r-.03,DOOR)], glass if lod==1 else ('lamp',rgb(128,90,52)), a, b, n)
        if lod == 1:
            ring(k, [(r-.03,DOOR),(r,SILL)], glass,a,b,n)
            ring(k, [(r+.022,SILL-.038),(r+.022,SILL+.025)], white, a, b, n)
            for t in np.linspace(a+.019,b-.019,2 if leaf else 5):
                ring(k, [(r+.015,SILL),(r-.015,DOOR)], cream, t-.03,t+.03,1)
            ring(k, [(r-.031,SILL+.04),(r-.031,SILL-.04)],rim,a,b,n)
        return
    # A second, inward face lets the eye inside see reflections too.
    profile = [(r,SILL), (r+.012,1.23), (r,1.58), (r-.061,DOOR)]
    # Return the last few millimetres into the jamb above the bend.
    edge = 0 if leaf else .02
    ring(k, profile, glass, a+edge,b-edge,n)
    ring(k, profile[::-1], glass, a+edge,b-edge,n)
    band(k, [(r-.028,.81),(r+.031,.81),(r+.031,.86),(r-.028,.86),(r-.028,.81)], cream,a,b,n)
    ring(k, [(r+.025,.789),(r+.025,.812)], dark,a,b,n)
    ring(k, [(r-.025,.861),(r-.025,.876)], rim,a,b,n)
    for t in np.linspace(a+.023,b-.023,2 if leaf else 5):
        if leaf or min(t-a,b-t)>.03:
            post(k,t,r,.043 if leaf else .041,leaf)
    if not leaf:
        # A solid reveal to the cut edge of both skins. Keep a straight .84 m opening.
        for sign in (-1,1):
            with k.at(scale=(sign,1,1)):
                jamb = [(0,.758,.864),(.19,.806,.898),(.84,.858,.906),
                        (1.23,.864,.913),(1.58,.853,.902),(DOOR,.787,.849)]
                for a0,b0,m in ((0,1,cream),(1,2,dark),(2,3,rim),(3,0,cream)):
                    def corner(row,i):
                        y,x,u = row
                        return ((x-.036,x,u,u-.033)[i],y,(-.473,-.473,-.420,-.420)[i])
                    k.sheet([[corner(row,i) for i in (a0,b0)] for row in jamb],m)
    if leaf:
        ring(k, [(r-.035,1.866),(r-.044,1.919)], cream,a,b,n)
        ring(k, [(r+.006,.005),(r+.006,.062)], iron,a,b,n)
        # Pull handle sits outboard, clear of the fixed glass as the leaf slides.
        with k.at(turn=math.degrees(b-.06)-90):
            k.tube([(0,.96,r), (0,.96,r+.012), (0,.989,r+.019),
                    (0,1.25,r+.019), (0,1.27,r+.013), (0,1.27,r)], .013,'chrome')
            k.box(-.055,.655,r,-.015,.78,r+.030,iron)
            k.ngon(disc(-.035,.721,.014,9),r+.031,'chrome')
    else:
        k.tube([circle(.889,.99,t) for t in np.linspace(a+.03,b-.03,22)], .016,'chrome')
        for t in np.linspace(a+.03,b-.03,5):
            k.tube([circle(.887,.99,t),circle(r,.99,t)],.014,iron,5,cap=False)


def bench(k):
    """Varnished curved battens, radiused front edge, two steel knees."""
    for i in range(5):
        z = .52+i*.072
        u = .697-.031*i
        x = np.linspace(-u,u,11)
        p = np.stack([x,x*0+.44,z-.242*x*x],1)
        q = p+Z*.067
        k.sheet([p,q], ('gloss', rgb(195-8*(i%3),121-10*(i%2),58)))
        k.sheet([p-.033*Y,p], ('gloss',rgb(121,66,34)))
        for j in (0,-1):
            k.poly([p[j],q[j],q[j]-.033*Y,p[j]-.033*Y][::1 if j else -1],iron)
    for j in range(4):
        y = .47+j*.081
        ring(k, [(.81+j*.023,y+.073),(.81+j*.023,y)],
             ('gloss',rgb(161+j*7,92+j*5,46)), -2.34,-.80,14)
    for x in (-.46,.46):
        k.line([(x,.026,.414),(x,.372,.385),(x,.392,.402),
                (x,.392,.673),(x,.76,.79)],.04,iron,.043,up=X)
        k.box(x-.045,0,.364,x+.045,.036,.47,'steel')


def floor(k, lod):
    n = (60,20,10)[lod]
    if lod == 2:
        face(k,BOTTOM,.88,iron,n,False)
        ring(k, [(.88,BOTTOM),(.88,0)],iron,0,2*PI,n)
        return
    k.lathe([(.64,BOTTOM),(.80,BOTTOM+.044),(.914,-.034),(.979,0)],n,iron,cap=False)
    face(k,BOTTOM,.64,dark,n,False)
    if lod:
        face(k,0,.986,'rubber',n)
        for turn in (0,180):
            with k.at(turn=turn):
                k.box(-.55,.36,.41,.55,.44,.76,green)
                ring(k, [(.89,.81),(.84,.44)],rim,-2.34,-.80,10)
                ring(k, [(.96,.81),(.93,0)],cream,OPEN,PI-OPEN,10)
        return
    face(k,0,.986,'rubber',n)
    for a in np.arange(6)*60:
        with k.at(turn=a):
            k.box(-.035,BOTTOM,.21,.035,BOTTOM+.067,.77,'steel')

    k.lathe([(.33,BOTTOM),(.33,BOTTOM+.014)],24,iron,cap=False)
    face(k,BOTTOM-.001,.33,iron,24,False)
    for x in np.arange(-.91,.94,.08):
        d = min(.52,math.sqrt(.95**2-x*x))
        k.floor(x,-d,x+.019,d,.005,('gloss',rgb(77,78,71)))
    for turn in (0,180):
        with k.at(turn=turn):
            ring(k, [(.90,.008),(.978,.008),(.993,-.008)],'steel',-OPEN,OPEN,10)
            ring(k, [(.919,.009),(.936,.009)],gold,-OPEN,OPEN,10)
            bench(k)
            # Enamel disc, with the backing following the curve of the skirt.
            k.tube([(0,.514,.974),(0,.514,1.012)], .137,green,20,cap=False)
            k.ngon(disc(0,.514,.137,20),1.012,green)
            k.ngon(disc(0,.514,.119,20),1.014,cream)
    with k.at(z=-1.767):
        k.box(-.209,1.73,.87,.209,1.887,.916,green)
        k.rect(-.201,1.739,.201,1.878,.918,cream)
        k.letters('6 PERSONS',0,1.814,.918,.047,green,deep=0,lift=.002)
        k.letters('480 KG',0,1.753,.918,.042,red,deep=0,lift=.002)


def hood(k, lod):
    n = (60,20,10)[lod]
    if lod == 2:
        k.lathe([(W,DOOR),(W,H)],n,cream)
        k.lathe([(W+.02,DOOR+.02),(W+.02,DOOR+.085)],n,('lamp',rgb(172,130,76)),cap=False)
        return
    k.lathe([(W,DOOR),(W,H-.059),(W-.018,H-.032),(.95,H)],n,cream)
    face(k,DOOR,W,cream,n,False)
    face(k,DOOR-.003,.87,('lamp',rgb(205,147,82)),n,False)
    # Festival bulbs round the brim, one in nine of them long dead.
    for i in range(18):
        a = 2*PI*i/18+.09
        lit = ('lamp',rgb(255,206,128)) if i%9 != 4 else white
        if not lod:
            with k.at(x=(W+.014)*math.cos(a), z=-(W+.014)*math.sin(a), y=(DOOR+H-.059)/2):
                k.lathe([(.004,-.034),(.021,-.024),(.026,-.006),(.017,.013),(.013,.03)],7,lit,cap=False)
                k.lathe([(.0165,.013),(.0165,.036)],7,iron,cap=False)
        elif i%9 != 4:
            ring(k,[(W+.03,(DOOR+H-.059)/2-.03),(W+.03,(DOOR+H-.059)/2+.02)],lit,a-.028,a+.028,1)
    if not lod:
        ring(k, [(.902,1.874),(.914,DOOR)],rim,OPEN,PI-OPEN,24)
        ring(k, [(.902,1.874),(.914,DOOR)],rim,PI+OPEN,2*PI-OPEN,24)
        k.lathe([(W+.001,DOOR),(W+.001,DOOR+.012)],n,iron,cap=False)
        ring(k, [(.86,H+.001),(.852,H+.001)],rim,0,2*PI,n)
        for i in range(24):
            with k.at(turn=i*15):
                k.lathe([(.014,H),(.012,H+.008)],5,'steel',(0,0,.897))
                k.ngon(disc(0,H-.044,.009,6),W-.003,iron)
                if i%3 != 1:
                    k.poly([(-.011,H+.002,.886),(.004,H+.002,.884),
                            (.018,H+.002,.80+.05*math.sin(i))],rust)
    # Shallow ribbed opal globe, set in a brass ceiling rose.
    with k.at(z=-.38, y=DOOR):
        if not lod:
            k.lathe([(.164,-.034),(.198,-.019),(.20,0)],20,rim,cap=False)
        k.lathe([(.042,-.219),(.161,-.163),(.186,-.091),(.144,-.027)],14 if not lod else 8,('lamp',rgb(255,191,102)),cap=False)
        face(k,-.219,.042,rim,10,False)


def hanger(k,lod):
    # The fork clears the inboard sheaves. The bow leaves the roof centre free.
    y = -line.ROOF
    if lod == 2:
        k.bars((0,y,.66),(0,-.04,0),.145,iron)
        return
    a = np.linspace(0,1,13 if not lod else 4)
    bow = np.stack([.21*a**2, y+.1+(-y-.22)*a,
                    .655+.135*np.sin(PI*a)-.655*a**4],1)
    k.box(-.192,y,.49,.192,y+.098,.82,iron,bevel=.021 if not lod else 0)
    if lod:
        k.line(bow,.132,rim,up=X)
        return
    # Continuous curved box section with a darker web and polished flanges.
    v = np.gradient(bow,axis=0)
    s = np.cross(v,X)
    s /= np.linalg.norm(s,axis=1,keepdims=True)
    for sign in (-1,1):
        edge = bow+sign*.071*s
        k.sheet([edge-.069*X,edge+.069*X],cream,flip=sign>0)
        side = bow+sign*.066*X
        k.sheet([side-.073*s,side+.073*s],rim,flip=sign<0)
        k.tube(side+.064*s,.009,'steel',4,cap=False)
        for z in (.547,.769):
            k.lathe([(.031,.095),(.031,.11),(.023,.11),(.023,.131)],6,'steel',(sign*.135,y,z))
        k.box(.069*sign-.019,y+.076,.55,.069*sign+.019,y+.229,.76,cream)
    k.tube([(-.119,y+.182,.67),(.119,y+.182,.67)],.044,'steel',10)
    k.tube([(.208,-.154,.035),(.208,-.143,-.19)],.058,iron,10)
    k.tube([(.208,-.143,-.19),(.171,-.325,.31)],.025,'chrome',8)


def grip(k,lod):
    if lod == 2:
        k.box(-.085,-.118,-.24,.215,.064,.24,iron)
        return
    k.box(-.064,-.024,-.29,.248,.069,.29,iron,bevel=.021 if not lod else 0)
    k.box(.156,-.169,-.115,.264,.052,.115,rim)
    for z in (-.218,.218):
        k.tube([(-.098,.117,z),(.251,.117,z)],.042 if not lod else .079,iron,8 if not lod else 5)
        if lod:
            continue
        k.box(.099,.042,z-.041,.144,.148,z+.041,cream)
        for x in (-.046,.203):
            k.tube([(x-.037,.117,z),(x+.037,.117,z)],.106,'rubber',12)
            k.tube([(x-.041,.117,z),(x+.041,.117,z)],.073,rim,10)
            k.tube([(x-.049,.117,z),(x+.049,.117,z)],.034,'chrome',6)
    if not lod:
        k.tube([(.107,-.104,0),(.295,-.104,0)],.068,'steel',12)
        k.box(-.063,.061,-.133,.058,.112,.133,cream,bevel=.014)
        for z in (-.091,.091):
            k.lathe([(.026,.111),(.026,.134)],6,iron,(0,0,z))


def cabin(lod):
    shell, cab, leaf, clamp = [Kit(lod == 0) for _ in range(4)]
    for turn in (0,180):
        with shell.at(y=-line.FLOOR,turn=turn):
            waist(shell,lod,False)
        with cab.at(y=-line.FLOOR,turn=turn):
            pane(cab,lod,False)
    with cab.at(y=-line.FLOOR):
        floor(cab,lod)
        hood(cab,lod)
    hanger(cab,lod)
    with leaf.at(y=-line.FLOOR):
        waist(leaf,lod,True)
        pane(leaf,lod,True)
    grip(clamp,lod)
    return dict(cable_shell=shell,cable_cab=cab,cable_leaf=leaf,cable_grip=clamp)

# The tower is built looking along the line (+z). Its origin is between the ropes.
SEA = -2560/line.M
WATER = (5,8,9)
TOP = 2.03
RUNG = -.96
CAP = .45
SIDE = line.ROUND-.24


class Tower:
    def __init__(self,row,lod,ground):
        self.number = row['number']
        self.lod = lod
        self.k = Kit(lod==0)
        self.k.R[2,2] = -1       # static pieces use local +z along the way
        self.water = self.number in WATER
        self.ground = (SEA+1.56 if self.water else ground)-row['rope']
        self.foot = self.ground+(.13 if self.number==3 else 0.)
        self.base = self.foot+.28
        self.half = .55 if self.number==2 else .77
        self.walls, self.plats, self.holds, self.lights = [], [], [], []

    def wall(self,a,b,half,low,high,rail=False):
        # Thin metalwork above street height needs the rail bit to survive the physics filter.
        self.walls.append((np.array(a),np.array(b),half,low,high,11+(256 if rail or half<.125 else 0)))

    def floor(self,x,z,u,v,y,depth,m):
        self.k.box(x,y-depth,z,u,y,v,m)
        self.plats.append((np.array([x,y,(z+v)/2]),np.array([u,y,(z+v)/2]),(v-z)/2,depth))

    def hold(self,a,b,kind=6,width=.08,n=(0,0)):
        self.holds.append((np.array(a),np.array(b),kind,width,np.array(n)))

    def rail(self,a,b,y):
        a,b = [np.array([x,y,z]) for x,z in (a,b)]
        self.wall(a[::2],b[::2],.031,y,y+1.02,True)
        self.hold(a+Y*1.02,b+Y*1.02)
        if self.lod==2:
            return
        p = np.linspace(a,b,1+math.ceil(np.linalg.norm(b-a)/1.26))
        self.k.bars(p,p+1.02*Y,.045,cream)
        self.k.bars(a+Y*1.02,b+Y*1.02,.051,gold,caps=True)
        if not self.lod:
            self.k.bars(a+Y*.53,b+Y*.53,.031,cream)
            self.k.bars(a+Y*.065,b+Y*.065,.035,iron,.13)

    def ladder(self,z,foot,top,sign,cage=False):
        k = self.k
        self.hold((0,foot,z+sign*.024),(0,top,z+sign*.024),2,0,(0,sign))
        self.wall((-.31,z),(.31,z),.024,foot,top)
        if self.lod==2:
            return
        for x in (-.315,.315):
            k.box(x-.024,foot,z-.031,x+.024,top+.49,z+.031,cream)
            k.box(x-.028,top+.32,z-.035,x+.028,top+.50,z+.035,gold)
            self.wall((x-.024,z),(x+.024,z),.031,top,top+.49)
        y = np.linspace(top,foot,1+math.ceil((top-foot)/.295))[:-1:1+self.lod]
        rungs = y[:,None]*Y+z*Z
        k.bars(rungs-X*.31,rungs+X*.31,.038,'steel')
        if cage:
            hs = np.arange(foot+2.5,top-.58,1.37)
            for h in hs:
                if self.lod:
                    continue
                t = np.linspace(0,PI,11)
                path = [(-.32,h,z)]+[(-.446*math.cos(a),h,z-(.28+.446*math.sin(a))) for a in t]+[(.32,h,z)]
                k.line(path,.024,cream,.046)
            for x,d in ((0,.726),(-.435,.31),(.435,.31)):
                k.bars((x,hs[0],z-d),(x,hs[-1],z-d),.026,cream)
                self.wall((x-.02,z-d),(x+.02,z-d),.018,hs[0],hs[-1])


def foundation(t):
    k,y,w = t.k,t.ground,t.half
    if t.water:
        # The landing is broad enough to pull up from the water before turning to the mast.
        r = 1.80
        bed = y-1.56-3.9
        t.floor(-r,-r,r,r,y,.34,'concrete')
        for s in (-1,1):
            for z in (-1.08,1.08):
                x = s*1.08
                k.lathe([(.275,bed),(.275,y-.33)],12 if not t.lod else 6,'plating',(x,0,z))
                t.wall((x-.25,z),(x+.25,z),.25,bed,y-.33)
                if t.lod!=2:
                    k.lathe([(.288,y-1.99),(.288,y-1.56),(.284,y-1.16)],10,iron,(x,0,z))
                x = s*(r-.045)
                k.box(x-.113,y-2.36,z-.123,x+.113,y+.12,z+.123,'wood')
                t.wall((x-.113,z),(x+.113,z),.123,y-2.36,y+.12)
                if not t.lod:
                    k.tube([(x-s*.055,y-1.14,z),(x+s*.19,y-1.14,z)],.358,'rubber',16)
                    for h in (-1.81,-.13):
                        k.box(x-.121,y+h,z-.13,x+.121,y+h+.07,z+.13,rim)
            t.rail((s*1.66,-1.67),(s*1.66,1.67),y)
            t.rail((s*1.66,-1.67),(s*.49,-1.67),y)
        t.rail((-1.66,1.67),(1.66,1.67),y)
        t.ladder(-r-.047,y-2.29,y,-1)
        t.hold((-.46,y,-r),(.46,y,-r),0,2.5,(0,-1))
    if t.number==3:
        t.floor(-1.14,-2.58,1.14,2.58,t.foot,.25,'kerb')
        k.floor(-1,-2.44,1,2.44,t.foot+.004,'cobbles')
        for s in (-1,1):
            z = s*2.16
            t.wall((-.099,z),(.099,z),.10,y+.13,y+1.02)
            k.lathe([(.145,.13),(.145,.22),(.088,.27),(.088,.94),(.115,.98),(.079,1.02)],
                    12 if not t.lod else 6,dark,(0,y,z))
            k.lathe([(.092,.69),(.092,.82)],10,gold,(0,y,z),cap=False)
    stone = 'granite' if t.number in (6,7) else 'limestone'
    t.floor(-w,-w,w,w,t.base,t.base-y+.085,stone)
    if t.lod==2:
        return
    for x in (-1,1):
        for z in (-1,1):
            a,b = (w-.18)*x,(w-.18)*z
            k.box(a-.157,t.base,b-.157,a+.157,t.base+.075,b+.157,iron)
            if not t.lod:
                for i in (-.109,.109):
                    for j in (-.109,.109):
                        k.lathe([(.027,.072),(.027,.123)],6,'steel',(a+i,t.base,b+j))


def lattice(t):
    k = t.k
    low,high = t.base,WALK-.14
    n = math.ceil((high-low)/2.85)
    level = np.linspace(low,high,n+1)
    w = np.linspace(t.half-.18,.285,n+1)
    legs = [level[:,None]*Y+w[:,None]*v for v in (X+Z,X-Z,-X-Z,Z-X)]
    k.bars([p[0] for p in legs],[p[-1] for p in legs],.16 if t.lod==2 else .128,cream)
    for a,b in zip(legs,legs[1:]+legs[:1]):
        if t.lod==2:
            # Paired ribbons keep the criss-cross visible from either bank.
            for p,q in ((a[:-1],b[1:]),(b[:-1],a[1:])):
                v = np.sign(a[0]-b[0])*.084
                k.quads(np.stack([p-v,p+v,q+v,q-v],1),white,two=True)
            continue
        k.bars(a,b,.078,cream,.12)
        k.bars(a[:-1],b[1:],.071,white)
        k.bars(b[:-1],a[1:],.071,white)
        if not t.lod:
            for p in a:
                x,y,z = p
                k.box(x-.079,y-.125,z-.079,x+.079,y+.125,z+.079,cream)
                with k.at(x,y,z,turn=0 if z>0 else 180):
                    k.poly([(-.024,.064,.081),(-.008,-.119,.081),(.014,.064,.081)],rust)
                    for h in (-.066,.067):
                        k.ngon(disc(0,h,.018,6),.084,iron)
    # A cage on the park side. Brackets run back to the cross ties.
    for y,r in zip(level,w):
        if t.lod!=2:
            for x in (-.306,.306):
                k.bars((x,y,RUNG),(x,y,-r),.056,rim)
    t.ladder(RUNG,t.foot,WALK,-1,True)
    # Narrow colliders on the four legs and on the actual diagonals. Leave the
    # diamonds open, including the ones beside the foot of the ladder.
    if t.lod:
        return
    for a,b in zip(legs,legs[1:]+legs[:1]):
        for i in range(n):
            p,q = a[i],b[i]
            r,s = a[i+1],b[i+1]
            x,y,z = (p+r)*.5
            t.wall((x-.067,z),(x+.067,z),.067,p[1],r[1])
            t.wall(p[::2],q[::2],.043,p[1]-.06,p[1]+.06)
            for v,u in ((p,s),(q,r)):
                steps = np.linspace(v,u,1+math.ceil(abs(v[1]-u[1])/.38))
                for l,h in zip(steps,steps[1:]):
                    t.wall(l[::2],h[::2],.04,l[1]-.018,h[1]+.018)


def walk(t):
    # The slot in the park end leaves the main ladder open to the sky.
    k = t.k
    z = RUNG+.045
    t.floor(-EDGE,z,EDGE,SIDE,WALK,.146,iron)
    for s in (-1,1):
        x = s*EDGE
        t.floor(min(x,s*.48),-SIDE,max(x,s*.48),z,WALK,.146,iron)
        t.rail((x,-SIDE),(s*.48,-SIDE),WALK)
        t.rail((s*.48,-SIDE),(s*.48,z),WALK)
        for end in (-1,1):
            t.rail((x,end*SIDE),(x,end*.93),WALK)
        t.hold((x,WALK,-s*.93),(x,WALK,s*.93),0,2.8,(s,0))
        k.box(min(x,x-s*.063),WALK-.13,-SIDE,max(x,x-s*.063),WALK+.004,SIDE,gold)
        if not t.lod:
            for q in np.arange(-SIDE+.028,SIDE,.137):
                a,b = (.48 if q<z else 0),EDGE-.055
                k.floor(min(s*a,s*b),q,max(s*a,s*b),q+.093,WALK+.005,'steel')
            for q in (-1.75,1.75):
                k.bars((s*.28,WALK-1.28,0),(s*.75,WALK-.136,q),.107,cream)
    t.rail((-EDGE,SIDE),(EDGE,SIDE),WALK)
    t.ladder(CAP,WALK,TOP,1)
    for x in (-.315,.315):
        for y in (WALK+.17,-.18,TOP-.29):
            k.bars((x,y,.224),(x,y,CAP),.052,iron)


def gantry(t):
    k = t.k
    # Two uprights and a lifting beam. The upper landing lies between the ears.
    for s in (-1,1):
        x = .366*s
        k.box(x-.075,WALK,-.24,x+.075,TOP-.2,.24,cream)
        t.wall((x,-.24),(x,.24),.075,WALK,TOP-.2)
        k.bars((x,.59,0),(s*1.17,TOP-.18,0),.131,white)
        if t.lod!=2:
            for y in (WALK,.27,TOP-.41):
                k.box(x-.103,y,-.262,x+.103,y+.102,.262,rim)
        for l,h in zip(np.linspace(.59,TOP-.18,7),np.linspace(.59,TOP-.18,7)[1:]):
            dx = s*(1.17-.366)/(TOP-.18-.59)
            t.wall((x+(l-.59)*dx,0),(x+(h-.59)*dx,0),.068,l-.035,h+.035)
    t.floor(-G-.36,-.35,G+.36,.35,TOP,.24,cream)
    t.hold((-G-.36,TOP,0),(G+.36,TOP,0),width=.7)
    for s in (-1,1):
        t.hold((s*(G+.36),TOP,s*.35),(-s*(G+.36),TOP,s*.35),0,3.,(0,s))
        if t.lod!=2:
            k.box(-G-.36,TOP-.17,s*.35-.014,G+.36,TOP-.057,s*.35+.014,iron)
            for x in np.arange(-G-.25,G+.34,.48):
                with k.at(x,TOP-.12,s*.37,turn=90-s*90):
                    k.ngon(disc(0,0,.027,6),0,rim)
    # Enamel on the approach side, clear of the ladder on the other.
    k.box(-.55,.31,-.313,.55,1.68,-.235,green)
    t.wall((-.55,-.275),(.55,-.275),.04,.31,1.68)
    with k.at(turn=180,scale=(-1,1,1)):
        k.rect(-.503,.358,.503,1.632,.316,cream)
        k.letters(str(t.number),0,.47,.322,1.025,green,w=.15,deep=0,lift=.003)
    if t.number <= 7:
        x = -G-.18
        k.lathe([(.142,TOP),(.142,TOP+.108)],8,iron,(x,0,0))
        k.lathe([(.111,TOP+.11),(.111,TOP+.293),(.078,TOP+.34)],10,('lamp',rgb(255,28,13)),(x,0,0))
        t.lights.append((np.array([x,TOP+.225,0]),3.8,1.,.037,.012,1.32))
    if t.number in (1,6,9) and t.lod!=2:
        x = G+.19
        k.bars((x,TOP,0),(x,TOP+1.17,0),.046,iron)
        t.wall((x-.022,0),(x+.022,0),.024,TOP,TOP+1.17)
        for a in (0,120,240):
            with k.at(x,TOP+1.13,0,turn=a):
                k.bars((0,0,0),(.286,0,0),.023,cream)
                k.tube([(.286,0,-.06),(.286,0,.044)],[.035,.096],red,8)


def sheaves(t,row):
    k = t.k
    a,b = [math.atan(m) for m in row['slopes']]
    bend = abs(math.degrees(a-b))
    count = 12 if bend>25 else 8 if bend>9 else 6
    t.wheels,t.bend = count,bend
    # Match the actual polygon that carries the grips, even over the short
    # rounded crest. Each guide rolls tangent to the local segment.
    p = row['path'] if 'path' in row else line.loop()[0]  # JOY hill
    d = row['way']
    o = line.metres([row['u'],row['v']])
    v = p[:,::2]-o
    use = (abs(v@d)<7)&(abs(v@line.right(d)-G)<.01)
    z,h = v[use]@d,p[use,1]-row['rope']
    order = np.argsort(z)
    z,h = z[order],h[order]
    centres = np.linspace(-line.ROUND+.215,line.ROUND-.215,count)
    at = np.interp(centres,z,h)
    angles = np.arctan((np.interp(centres+.08,z,h)-np.interp(centres-.08,z,h))/.16)
    run = np.stack([np.zeros(count),at-.209*np.cos(angles),centres+.209*np.sin(angles)],1)
    for s in (-1,1):
        x = s*G
        arm = run+(x-s*.232)*X
        if t.lod!=2:
            k.line(arm,.128,cream,.16)
        for u,w in zip(arm,arm[1:]):
            t.wall(u[::2],w[::2],.064,min(u[1],w[1])-.08,max(u[1],w[1])+.08)
        # Pendants descend on the inside, leaving the outside to the grip.
        for end in (-1,1):
            i = count//2+(0 if end>0 else -1)
            root = np.array([x-s*.39,TOP-.18,end*.23])
            k.bars(root,arm[i],.124,cream)
            k.bars(root,arm[i+end],.068,rim)
            for end_point,r in ((arm[i],.062),(arm[i+end],.034)):
                for l,h in zip(np.linspace(end_point,root,6),np.linspace(end_point,root,6)[1:]):
                    t.wall(l[::2],h[::2],r,l[1],h[1])
        if t.lod==2:
            k.line(run[[0,count//2,-1]]+x*X,.263,iron,.298)
            continue
        for _,y,q in run:
            u = np.array([x,y,q])
            t.wall((x-s*.24,q),(x+s*.071,q),.145,y-.189,y+.189)
            k.tube([u-s*.055*X,u+s*.055*X],.187,'rubber',16 if not t.lod else 8)
            if not t.lod:
                k.tube([u-s*.064*X,u+s*.063*X],.147,rim,12)
                k.tube([u-s*.288*X,u+s*.074*X],.057,'steel',8)
                k.tube([u+s*.073*X,u+s*.094*X],.032,iron,6)
                with k.at(*u,turn=90*s):
                    for phi in range(0,360,60):
                        with k.at(roll=phi):
                            k.ngon(disc(0,.102,.025,7),.065,dark)
        for j in range(0,count,2):
            mid = (arm[j]+arm[j+1])*.5
            k.tube([mid-s*.095*X,mid+s*.092*X],.10,iron,8)


def pylon(row,lod=0,ground=0.):
    t = Tower(dict(row,number=10) if 'path' in row else row,lod,ground)  # JOY hill: land feet
    if 'levels' in row:
        t.ground, t.base, low, t.foot = np.asarray(row['levels'])-row['rope']
        t.floor(-.77,-1.98,.77,-.77,t.foot,t.foot-low,'granite')
    foundation(t)
    t.number = row['number']
    lattice(t)
    walk(t)
    gantry(t)
    sheaves(t,row)
    return t

WIRE = .022


def spans():
    """Split at each head and at both ends of each station curve, on loop vertices."""
    path,_ = line.loop()
    stops = []
    for row in line.pylons():
        p = line.metres([row['u'],row['v']])
        for side in (-G,G):
            stops.append(p+line.right(row['way'])*side)
    cut = line.corner()[2]
    for a,b,start,end in ((line.PARK,line.ISLAND,0,cut),(line.ISLAND,line.PIER,cut,0)):
        o,d,length = line.leg(a,b)
        for s in (start,length-end):
            for side in (-G,G):
                stops.append(o+d*s+line.right(d)*side)
    ids = sorted(int(np.linalg.norm(path[:,::2]-p,axis=1).argmin()) for p in stops)
    assert len(set(ids))==len(ids)
    axis = np.roll(path,-1,0)-np.roll(path,1,0)
    axis /= np.linalg.norm(axis,axis=1,keepdims=True)
    across = np.cross(Y,axis)
    across /= np.linalg.norm(across,axis=1,keepdims=True)
    up = np.cross(axis,across)
    for a,b in zip(ids,ids[1:]+[ids[0]+len(path)]):
        idx = np.arange(a,b+1)%len(path)
        yield path[idx],across[idx],up[idx]


def rope(span,lod):
    """The adjacent spans share the end ring, including its normals."""
    path,across,up = span
    n,r = ((10,WIRE),(6,.039),(4,.083))[lod]
    a = np.arange(n+1)*(2*PI/n)
    normals = across[:,None,:]*np.cos(a)[None,:,None]+up[:,None,:]*np.sin(a)[None,:,None]
    p = path[:,None,:]+normals*r
    i = np.arange((len(path)-1)*(n+1)).reshape(-1,n+1)[:,:-1].ravel()
    tri = np.concatenate([i[:,None]+(0,1,n+2),i[:,None]+(0,n+2,n+1)])
    k = Kit()
    k.R[2,2] = -1
    origin = (path.min(0)+path.max(0))*.5
    k._put(p-origin,normals,('gloss',rgb(67,71,75)),1.,None,tri)
    return k,origin

