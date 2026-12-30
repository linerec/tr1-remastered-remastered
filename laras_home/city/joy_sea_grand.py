"""The hotel service alley and the four net lofts."""
import numpy as np
import holds
from kit import rgb
from joy_sea import Yard, M, X, Y, Z, red, white, blue, cream, green, iron, gold, sheet, oak, zinc
from toykit import SOUND, WET, rect


def chute(y, path, name, half, paint):
    # Brackets at each change of fall. No automatic posts down through roofs.
    points = np.asarray(path,float)
    y.k.chute([y.p(*a) for a in points],half,speed=8,end=3,name=name,flags=WET,use=[])
    for a,b in zip(points,points[1:]):
        r = np.cross(Y,b-a)
        r /= np.linalg.norm(r)
        y.m.bars(a-.073*Y,b-.073*Y,half*2,zinc,.142,caps=True)
        for f in (-1,1):
            s = f*r*half
            y.m.bars(a+s+.06*Y,b+s+.06*Y,.04,paint,.258,caps=True)
            y.m.bars(a+s+.19*Y,b+s+.19*Y,.042,iron)
        y.m.bars(a-r*(half+.07)-.16*Y,a+r*(half+.07)-.16*Y,.082,iron)


def basket(k, centre, name, coal=False):
    y = Yard(k,centre)
    h = .66 if coal else .91
    k.soft(y.p(-1.2,-.08,-.99),y.p(1.2,h,.99),stuff=6 if coal else 2,depth=.29,name=name,use=[])
    m = y.m
    if coal:
        m.box(-1.2,-.08,-.99,1.2,h-.12,.99,'rust')
    else:
        m.box(-1.2,.18,-.99,1.2,h-.12,.99,('fabric',rgb(174,141,97)))
        castors(m,1.04,.83,.09)
        m.box(-1.21,.152,-1,1.21,.23,1,green)
        for s in [-1,1]:
            for x in np.linspace(-1.17,1.17,9):
                m.box(x-.016,.21,.99*s-.02,x+.016,h,.99*s+.02,oak)
            for z in np.linspace(-.96,.96,7):
                m.box(1.2*s-.02,.21,z-.016,1.2*s+.02,h,z+.016,oak)
            for t in [-1,1]:
                m.bars([1.2*s,.21,.98*t],[1.2*s,h,.98*t],.051,green)
        m.tube([(-.7,.7,.99),(-.7,1.06,1.23),(.7,1.06,1.23),(.7,.7,.99)],.024,green)
    for i in range(4):
        for j in range(3):
            with m.at(-.89+i*.59,h-.12,-.65+j*.65,roll=(i+j)%3*6-6):
                m.box(-.31,-.08,-.34,.31,.14,.34,('metal',rgb(44,42,40)) if coal else (sheet if i==j else white),bevel=.068)
    for f in (-1,1):
        m.box(-1.24,h-.19,.99*f-.04,1.24,h,.99*f+.04,iron if coal else green)
        m.box(1.2*f-.04,h-.19,-1.02,1.2*f+.04,h,1.02,iron if coal else green)
    y.save(name,far=95)


def castors(m, dx, dz, r):
    for s in [-1,1]:
        for t in [-1,1]:
            with m.at(dx*s,r,dz*t,tilt=90):
                m.lathe([(r,-.034),(r,.034)],10,iron)
                m.lathe([(r*.41,-.041),(r*.41,.041)],7,'alu')


def linens(y):
    m = y.m
    # A raised sash in the attic service bay. Leave a head's clearance under it.
    with m.at(-24.28,27,-3.9):
        for s in [-1,1]:
            m.box(-.08,0,s*.753-.071,.1,2.55,s*.753+.071,cream)
            m.box(.08,0,s*.753-.045,1.93,2.56,s*.753+.045,('stucco',rgb(239,222,204)))
        m.box(-.17,2.54,-.95,2.01,2.67,.95,iron)
        m.box(-.06,2.05,-.71,.04,2.55,.71,blue)
        for h in [2.05,2.47]:
            m.box(-.115,h,-.72,.1,h+.078,.72,cream)
        m.box(-.11,2.05,-.036,.1,2.52,.036,cream)
        m.box(-.22,-.066,-.87,1.95,.025,.87,cream)
    # The maid has left a cake of soap and the last folded towels on the cart.
    with m.at(-24.84,27,-5.35):
        castors(m,.26,.39,.066)
        for h in [.13,.53,.94]:
            m.box(-.33,h,-.49,.33,h+.048,.49,green)
        for s in [-1,1]:
            m.tube([(-.31,.14,.462*s),(-.31,1.1,.48*s),(.31,1.1,.48*s),(.31,.14,.462*s)],.019,'alu')
        for i in range(3):
            for h in [.19,.59,.997]:
                m.box(-.28,h+i*.102,-.4,.28,h+.098+i*.102,.13,white if i!=1 else sheet,bevel=.029)
        m.box(-.2,.993,.23,-.07,1.05,.32,cream,bevel=.018)
        m.lathe([(.07,0),(.07,.18),(.033,.21),(.033,.31)],8,blue,(.128,.991,.31))
    # A corner caught on the outside rail at the middle dogleg.
    for i in range(9):
        def fold(j):
            x = -28.14+.116*j
            z = 3.071+.045*np.sin(j*2.43)
            return [(x,17.78+.065*j,2.77),(x,17.99+.065*j,z-.055),
                    (x,17.81+.065*j,z+.053),(x,16.43+.081*j,z+.105+.09*np.sin(j))]
        a,b = fold(i),fold(i+1)
        m.quads([[a[h],b[h],b[h+1],a[h+1]] for h in range(3)],('fabric',rgb(197,186,166)),two=True)
        m.quads([[a[3],b[3],np.array(b[3])-.043*Y,np.array(a[3])-.043*Y]],green,two=True)


def stairs(y):
    # Narrow return flights in the alley. Share the same endpoints with the rails.
    p,m,k = y.p,y.m,y.k
    for i in range(6):
        left = -13.6 if i%2==0 else -6
        right = -19.6-left
        z = -9.65 if i%2==0 else -10.56
        top = (i+1)*4.5
        y.slab(right if i%2==0 else right-1.13,-11.02,right+1.13 if i%2==0 else right,
               -9.12,top,'metal',.11,11)
        for j in range(24):
            a,b = sorted((left+(right-left)*j/24,left+(right-left)*(j+1)/24))
            y.slab(a,z-.435,b,z+.435,top-4.5+(j+1)*.1875,'metal',.089,11)
        for f in (-1,1):
            a = np.array([left,top-4.5,z+.41*f])
            b = np.array([right,top,z+.41*f])
            m.bars(a-.08*Y,b-.08*Y,.071,iron,.216)
            m.bars(a+.88*Y,b+.88*Y,.059,green)
            for v in np.linspace(a,b,7):
                m.bars(v,v+.88*Y,.041,iron)
            k.chute([p(*(b+.91*Y)),p(*(a+.91*Y))],.084,name='sea_fire%d%s'%(i,'a' if f>0 else 'b'),
                    stand=True,flags=WET,use=[])
    for x in [-14.62,-4.97]:
        for z in [-10.94,-9.24]:
            y.post(x,z,y.ground(x,z)-.05,27,.124,green)
    y.slab(-14.7,-9.13,-13.59,-7.13,27,'metal',.12,11)


def hotel(k):
    anchor, = k.near('grand.0.0',332.83,115.57,5)
    y = Yard(k,k.things['p'][anchor],81)
    m,p = y.m,y.p
    stairs(y)
    # The existing porch roof is one continuous span, including its end bays.
    k.spring([p(x,4.31,z) for x,z in [(-4.59,10.49),(4.59,10.49),(4.59,13.41),(-4.59,13.41)]],
             name='sea_portico',use=[],throw=2.45,high=4.36)
    for f in (-1,1):
        x = 7.2*f
        m.bars([x,5.52,10.37],[x,5.92,10.37],.14,iron)
        m.bars([x,5.92,10.37],[x,9.03,13.71],.104,cream,caps=True)
        m.lathe([(.105,-.09),(.14,0),(.035,.115)],8,gold,(x,9.03,13.71))
        # Lounge silk, ivory and gilt from the lobby.
        a,b = np.array([[x,8.94,13.65],[x+1.37*f,8.87,13.48]])
        c,d = np.array([[x,8.21,13.65],[x+1.24*f,8.14,13.34]])
        for l,h,mat in zip([0,.31,.45,.55,.69],[.31,.45,.55,.69,1],[green,cream,gold,cream,green]):
            m.quads([[a+(c-a)*l,b+(d-b)*l,b+(d-b)*h,a+(c-a)*h]],mat,two=True)
        k.swing(p(x,8.04,12.65),p(x,5.83,12.65),style='rope',kind=1,angle=55,
                name='sea_flag%d'%(f+1),flags=SOUND)
    # The laundry travels along the south end. The two elbows alternate across the yard.
    path = [(-24.4,27,-3.9),(-26.79,25.91,-3.9),(-26.79,19,2.42),
            (-28.34,17.6,2.42),(-28.34,10.2,-4.65),(-29.94,8.62,-4.65),(-29.94,1.08,1.56)]
    chute(y,path,'sea_laundry',.59,green)
    for x,h,z in path[1:-1]:
        m.bars([x,h-.232,z],[-24.92,h-.232,z],.119,iron)
        m.bars([x,h-.232,z],[-24.92,h-1.04,z],.083,green)
    centre = p(-29.94,y.ground(-29.94,2.34),2.34)
    basket(k,centre,'sea_linen')
    # Goods lift and the lost property on its upper landing.
    x,z = -26.45,-8.34
    foot = p(x,y.ground(x,z)+.165,z)
    k.lift([(*foot,0),(*p(x,27,z),12.8)],length=.88,width=.78,yaw=9,rail=.79,
           style='cradle',name='sea_goods')
    for f in [-1,1]:
        y.post(x,z+f*1.06,y.ground(x,z+f*1.06),29.84,.119,green)
        m.bars([x,29.74,z+f*1.06],[-24.54,29.74,z+f*1.06],.151,green)
        m.bars([-24.54,27,z+f*1.06],[-24.54,29.74,z+f*1.06],.119,green)
    y.slab(-25.66,-9.28,-21.97,-5.86,27,'metal')
    for z0 in (-9.02,-7.48):
        m.bars([-25.49,26.84,z0],[-24.71,24.32,z0+.36],.139,iron)
    y.slab(-25.66,-5.9,-22.12,-3.28,27,'metal')
    for j in range(5):
        x,z = -24.89,-8.89+j*.268
        m.lathe([(.04,0),(.128,.19),(.026,.77)],7,(red,blue,sheet,green,iron)[j],(x,27,z))
        m.tube([(x,27.72,z),(x,27.93,z),(x+.08,28,z),(x+.144,27.93,z),(x+.144,27.86,z)],.019,oak,5)
    m.box(-25,27.15,-9.04,-24.76,27.31,-7.64,green)
    linens(y)
    y.save('grand',far=226)
    k.gap('sea_dirty_wash','Same Day Service','당일 세탁',[p(*path[0]),p(*path[3]),centre+.91*M*Y],seconds=11,radius=1.46)
    k.gap('sea_room_only','Room Without Bath','욕실 없는 방',
          [p(-14.14,27,-10),p(-5.5,22.5,-10),p(-14.14,18,-10)],seconds=10,radius=1.64)


def wharf(k):
    anchor, = k.near('bq_lofts',344.2,131.5,5)
    y = Yard(k,k.things['p'][anchor],81)
    m,p = y.m,y.p
    # Give the existing fall ropes their swing. The hooks are on the loft mesh.
    for i,(x,z,h) in enumerate([(-8.18,1.14,7.6),(-3.31,1.49,8.6),(2.14,.92,7.93),(7.96,1.35,8.26)]):
        k.swing(p(x,h+.107,z+1.58),p(x,2.84+.42*i,z+1.58),kind=1,angle=51,
                name='sea_loft%d'%i,flags=SOUND,use=[])
    for i,r in enumerate(k.things):
        if k.labels[i]!='grip_hoist_0' or r['far']<=0:
            continue
        u,v = r['p'][::2]/1024
        if 295<u<330 and 112<v<170:
            f = Yard(k,r['p'],float(r['yaw'])*180/32768)
            k.swing(f.p(0,0,.86),f.p(0,-1.19,.86),style='hook',name='sea_hook%d'%round(v),flags=SOUND)
    k.spring([p(x,2.78,z) for x,z in [(-.82,1.16),(1.19,1.16),(1.19,4.83),(-.82,4.83)]],
             name='sea_sail',style='awning',high=5.12)
    line = [(9.35,8.36,.36),(10.65,7.87,.36),(11.62,5.43,1.21),
            (12.82,2.21,2.78),(13.97,1,3.66)]
    chute(y,line,'sea_coal',.52,red)
    for x,h,z in line[1:-1]:
        y.post(x,z,-.07,h-.16,.103,iron)
    centre = p(14.61,0,4.26)
    basket(k,centre,'sea_scuttle',True)
    y.save('coal')
    k.gap('sea_collar','A Clean Collar','깨끗한 옷깃',[p(*line[0]),p(*line[2]),centre+.66*M*Y],seconds=6,radius=1.37)

