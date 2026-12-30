"""A winter paint contract on top of the two amusement halls."""
from math import pi, sin, cos, ceil
import numpy as np
from scipy.interpolate import PchipInterpolator
from joy_sea import Yard, X, Y, Z, M, iron, green, red, gold, cream, white, oak, sheet
from toykit import SOUND, CALLED, KEPT, WET, rect
import holds
from kit import rgb
from joy_sea import blue


def course():
    # Start in the chain house. Cross the north bend before the big drop.
    radius = 3.32
    turn = pi*radius
    lap = 76+2*turn
    d = turn+4
    marks = [0,4,d,d+19,d+28,d+38,d+38+turn,lap-23,lap-16,lap]
    hill = PchipInterpolator(marks,[17,17,16.6,9.4,12,9.65,9.65,11.9,10.4,17])
    # The long haul home takes most of the time. There is a stop to load paint.
    time = PchipInterpolator([0,4,d-2.1,d+.34,d+19,d+28,d+38,d+38+turn,lap-23,lap-16,lap],
                             [0,1.35,3.69,5.19,7.73,9.16,11.2,14.3,18.8,21.2,29])
    path = []
    for a,b in zip(marks,marks[1:]):
        for s in np.linspace(a,b,max(1,round((b-a)/.552)),endpoint=False):
            if s < 4:
                x,z,t = 13+s,-11.52,0
            elif s < d:
                t = (s-4)/radius
                x,z = 17+radius*sin(t),-8.2-radius*cos(t)
            elif s < d+38:
                x,z,t = 17-(s-d),-4.88,pi
            elif s < d+38+turn:
                t = pi+(s-d-38)/radius
                x,z = -21+radius*sin(t),-8.2-radius*cos(t)
            else:
                x,z,t = 13+s-lap,-11.52,0
            path.append((np.array([x,float(hill(s)),z]),np.array([-sin(t),0,cos(t)]),float(time(s))))
    return path


def railway(yard, route):
    k,m,p = yard.k,yard.m,yard.p
    # Each sleeper is a level step. On the bends wedge joints meet at the bisectors.
    q = np.array([a for a,n,t in route])
    side = np.array([n for a,n,t in route])
    mid = (q+np.roll(q,-1,axis=0))/2
    for i,(a,n,t) in enumerate(route):
        b = q[(i+1)%len(q)]
        top = (a+b)/2
        dx = (b-a)*[1,0,1]
        depth = np.linalg.norm(dx)
        k.wall(p(*(top-dx*.51)),p(*(top+dx*.51)),1.8,.154)
        m.bars(top-.913*n-.073*Y,top+.913*n-.073*Y,depth-.014,oak if i%7 else ('boards',rgb(147,107,71)),.144,caps=True)
    joints = np.unique(np.r_[np.arange(0,len(q),2),len(q)-1])
    for f in [-1,1]:
        rail = (q+.66*f*side)[joints]
        m.line(rail-.19*Y,.19,cream,.23,closed=True)
        m.line(rail+.013*Y,.093,'steel',.062,closed=True)
        m.line((q+.894*f*side-.064*Y)[joints],.073,red,.113,closed=True)
        m.bars(mid[::3]+f*.8*side[::3],mid[::3]+f*.8*side[::3]+Y*.017,.051,iron,caps=True)
    # The outer handrail is open at the painters' cradle.
    for start,stop in [(0,14.3),(15.8,29.1)]:
        sel = [i for i in joints if start<=route[i][2]<stop]
        rim = q[sel]-1.028*side[sel]
        m.line(rim+.84*Y,.086,white,.106)
        m.line(rim+.44*Y,.042,cream,.079)
        m.bars(rim[::2]-.12*Y,rim[::2]+.85*Y,.088,cream)
        for a,b in zip(rim,rim[1:]):
            top = (a[1]+b[1])/2+.893
            k.wall(p(a[0],top,a[2]),p(b[0],top,b[2]),.085,.87)
    # Bents stand on spreaders over the two roof slabs, never in their gap.
    frames = []
    for i in range(0,len(q),5):
        a,n = q[i],side[i]
        if -1.24<a[0]<3.05 or (a[0]>15 and a[2]>-7 and a[2]<-5.3):
            continue
        h = a[1]-.24
        frames.append((a,n))
        m.bars(a-n*1.08-Y*.307,a+n*1.08-Y*.307,.23,white,.21,caps=True)
        for f in [-1,1]:
            x,_,z = a+f*.72*n
            base = 7 if z < -12.64 else 6.8
            yard.slab(x-.235,z-.22,x+.235,z+.22,base+.15,iron,.16)
            yard.post(x,z,base+.15,h-.08,.183,cream)
            m.bars([x,base+.18,z],[x,base+.45,z],.206,green,caps=True)
        if h>10:
            m.bars(a-n*.79-1.64*Y,a+n*.79-1.64*Y,.115,cream,.152)
    for (a,n),(b,r) in zip(frames,frames[1:]+frames[:1]):
        for f in (-1,1):
            u,v = a+f*.824*n,b+f*.824*r
            foot = 7.19
            layers = max(1,round((min(a[1],b[1])-7)/3.1))
            for j in range(layers):
                l = np.linspace(foot,u[1]-.46,layers+1)
                h = np.linspace(foot,v[1]-.46,layers+1)
                m.bars([u[0],l[j],u[2]],[v[0],h[j+1],v[2]],.092,white,.136)
                m.bars([v[0],h[j],v[2]],[u[0],l[j+1],u[2]],.093,cream,.136)
                m.bars([u[0],l[j],u[2]],[v[0],h[j],v[2]],.12,cream,.14)
    # The paired steel teeth identify the chain side.
    for a in q[(q[:,2]<-11.51)&(q[:,0]>-3)]:
        m.box(*(a-[.052,.01,.068]),*(a+[.052,.048,.068]),iron)
    yard.save('dipper',far=385)


def brake(yard, route):
    k,p = yard.k,yard.p
    path = []
    stopped = False
    for a,n,t in route:
        point = p(*(a+.39*Y))
        path.append((*point,t+2*stopped))
        if t>=14.3 and not stopped:
            stopped = True
            path.append((*point,t+2))
    path.append((*path[0][:3],31))
    k.lift(path,length=.69,width=.68,yaw=999,dwell=4,loop=True,rail=0,name='sea_brake',
           flags=CALLED|KEPT|SOUND|1024,link='sea_bridge',use=[])
    # Short square maintenance truck with brake lever and hub covers.
    car = Yard(k,path[0][:3],90)
    m = car.m
    m.box(-.69,-.151,-.68,.69,-.025,.68,red,bevel=.021)
    m.box(-.59,-.23,-.5,.57,-.145,.5,iron)
    for x in np.arange(-.68,.67,.17):
        m.box(x,-.03,-.67,x+.164,0,.67,oak)
    for f in [-1,1]:
        m.box(-.68,0,.635*f-.045,.68,.115,.635*f+.045,red)
        m.box(-.52,.037,.686*f-.005,.52,.061,.686*f+.005,gold)
        for x in [-.37,.37]:
            with m.at(x,-.227,.622*f,tilt=90):
                m.lathe([(.112,-.065),(.127,-.046),(.127,.046),(.075,.054),(.06,.085)],10,iron)
    m.bars([.41,.04,-.58],[.22,.56,-.58],.046,'steel')
    m.bars([.22,.56,-.58],[.17,.69,-.58],.078,red,caps=True)
    car.save('truck',True)
    k.way(p(15,16.98,-10.61),p(15,16.38,-5.79),half=.64,name='sea_bridge')
    k.switch(p(14.3,18.12,-9.84),p(13.76,17,-9.84),'sea_brake',stays=True,
             flags=KEPT|SOUND,name='sea_chain')


def paint(yard):
    k,m,p = yard.k,yard.m,yard.p
    yard.slab(11.8,-10.62,14.6,-9.12,17)
    for x in [12.05,14.3]:
        yard.post(x,-9.33,6.79,16.84,.186)
        m.bars([x,14.5,-9.33],[x,16.87,-10.87],.122,cream)
    # Watch box, bar for the kettle, three enamel mugs.
    yard.slab(-23.2,-9.99,-17.9,-6.37,9.65)
    yard.slab(-22.95,-9.86,-21.1,-6.56,11.94,green,.17)
    for x in (-22.76,-21.29):
        for z in (-9.69,-6.75):
            yard.post(x,z,6.8,11.8,.13,red)
    yard.slab(-22.78,-9.7,-22.66,-6.71,11.78,'boards',2.13)
    for z in [-9.72,-6.77]:
        yard.slab(-22.76,z-.045,-21.3,z+.045,10.57,green,.92)
        m.box(-22.76,10.57,z-.025,-21.3,11.78,z+.025,'glass')
    yard.slab(-22.64,-9.6,-22.15,-7.73,10.55,'boards',.084)
    with m.at(-22.38,10.55,-9.19):
        m.lathe([(.12,0),(.15,.04),(.14,.19),(.065,.23),(.023,.26)],12,'alu')
        m.tube([(0,.07,.09),(0,.09,.18),(0,.19,.23)],.036,'alu')
        m.tube([(0,.14,-.14),(0,.34,-.14),(0,.34,.14),(0,.14,.14)],.014,iron)
        for j in range(3):
            m.lathe([(.048,0),(.055,.11),(.043,.11),(.041,.076)],8,(white,red,green)[j],(0,0,.43+.21*j))
    for i in range(5):
        x,z = -20.43+(i%2)*.37,-7.14-(i//2)*.4
        m.lathe([(.134,0),(.15,.27),(.162,.282),(.14,.29)],10,'alu',(x,9.65,z))
        m.lathe([(.154,.043),(.154,.191)],10,green,(x,9.65,z))
        m.lathe([(.138,.29),(.139,.297)],10,white,(x,9.65,z))
        if not i%2:
            m.bars([x,9.94,z],[x+.105,10.22,z],.039,oak,caps=True)
    m.box(-21.24,11.38,-9.88,-21.07,11.94,-6.54,red)
    with m.at(-21.06,11.52,-8.21,turn=90):
        m.letters('WET PAINT',0,0,0,.245,cream,deep=.025,wide=2.96,backs=False)
    # Tied dust sheets sag from the station edge.
    for i in range(14):
        z = -9.98+i*.25
        a,b = 7.97+.12*sin(i),7.97+.12*sin(i+1)
        m.quads([[(-17.87,9.68,z),(-17.87,9.68,z+.25),(-17.78,b,z+.25),(-17.78,a,z)]],sheet,two=True)
    yard.slab(-21.18,-10.7,-18.4,-9.92,9.65)
    yard.slab(-21.18,-6.45,-18.4,-5.72,9.65)
    for x in [-19.7,-17.6]:
        yard.post(x,-12.99,7,10.85,.12,green)
        m.bars([x,10.8,-12.99],[x,10.8,-14.45],.128,green,caps=True)
        m.bars([x,10.8,-14.32],[x,yard.ground(x,-14.32),-14.32],.044,'steel')
    yard.ladder(-12,-13.24,yard.ground(-12,-13.24),7,-1)
    yard.ladder(12,-9.15,6.81,17)
    yard.ladder(-18.6,-6.19,6.8,9.65)
    foot = p(-18.65,yard.ground(-18.65,-14.32)+.17,-14.32)
    k.lift([(*foot,0),(*p(-18.65,9.65,-14.32),5.8)],dwell=3.8,length=1.04,width=.77,yaw=4,rail=0,
           style='cradle',name='sea_scaffold')
    # Yard behind the arcade. Leap to canvas or take the stairs between the rails.
    k.spring(rect(p(-9,7.54,-8.2),2.72,3.23),throw=2.8,high=5.4,name='sea_dust',style='mattress')
    for x in [-10.22,-7.78]:
        yard.slab(x-.07,-9.82,x+.07,-6.58,7.38,'boards',.58)
    yard.save('painters',far=230)


def entrance(y):
    m,p,k = y.m,y.p,y.k
    # Limewashed sign on the landward brick. Slender lines leave the joints legible.
    faded = ('gloss',rgb(190,165,132))
    clay = ('brick_red',rgb(148,88,66))
    with m.at(-6.15,4.12,-13.028,turn=180):
        m.letters('BIG DIPPER',0,0,0,1.23,faded,deep=.025,wide=10.36,backs=False)
        for h in (-.27,1.48):
            m.box(-5.05,h,0,5.05,h+.046,.022,faded)
    with m.at(11.53,4.03,-13.028,turn=180):
        m.letters('PLEASURE PIER',0,0,0,1.45,faded,deep=.025,wide=14,backs=False)
        m.letters('OPEN DAILY',0,-.92,0,.47,faded,deep=.02,backs=False)
    for x in [-24.7,-16.1,-.97,3.2,20.4]:
        base = y.ground(x,-13.31)
        for j in range(4):
            z = -14.15+j*.273
            h = base+(6.86-base)/(4-j)
            y.slab(x-.41,z,x+.41,-12.99,h-.085,clay,h-base+.087,9)
            y.slab(x-.44,z-.043,x+.44,-12.99,h,'limestone',.093,8)
            k.hold(p(x-.43,h,z-.05),p(x+.43,h,z-.05),holds.LEDGE,-y.axes[2,::2],2.3,holds.TOP if j==3 else holds.HANDS)
            base = h
    for j in range(6):
        x = -10.41+.73*j
        with m.at(x,1.46+.071*sin(3*j),-13.023,turn=180,roll=3*sin(j)):
            m.box(-.34,0,0,.33,.91,.017,'poster')
            m.box(-.31,.59,.02,.31,.83,.029,(red,green,blue)[j%3])
            m.letters(('RIDE','GALA','SHOW')[j%3],0,.645,.032,.122,cream,deep=.012,backs=False)
    for j in range(4):
        for r in range(8-j):
            x = -14.92+r*.29+(j%2)*.145
            m.box(x,1.1+j*.124,-13.052,x+.281,1.214+j*.124,-13.012,clay)
    lo = y.ground(-12,-13.24)
    with m.at(-12,lo+1.1,-13.34,turn=180):
        m.box(-.48,-.29,0,.48,.29,.056,red)
        m.letters('CLOSED',0,-.072,.058,.143,cream,deep=.01,wide=.84,backs=False)
        for x in (-.31,.31):
            m.tube([(x,-.29,-.09),(x,-.29,.081),(x+.019,.29,.081),(x,.29,-.09)],.014,oak,5)
    # A red bucket and a dripping roller at the landing, clear of the moving cage.
    x = -16.87
    lo = y.ground(x,-13.9)
    m.lathe([(.181,0),(.225,.37),(.242,.39),(.211,.401)],12,red,(x,lo,-13.9))
    m.lathe([(.208,.393),(.209,.402)],12,cream,(x,lo,-13.9))
    m.bars([x,lo+.38,-13.9],[x-.27,lo+1.21,-13.71],.04,oak)
    m.bars([x-.43,lo+1.21,-13.71],[x-.12,lo+1.21,-13.71],.092,white,caps=True)
    y.save('limewash',far=200)


def dipper(k):
    a, = k.near('arcade_a',331,86.7,5)
    origin = k.things['p'][a].astype(float)
    yard = Yard(k,origin,86)
    origin += yard.axes[0]*13.4*M
    path = course()
    railway(yard,path)
    brake(yard,path)
    paint(Yard(k,origin,86))
    entrance(Yard(k,origin,86))
    p = yard.p
    k.gap('sea_white_knuckle','Still Wet','아직 안 말랐어요',
          [p(13,17,-11.52),p(20.3,16.8,-8.2),p(-2,9.4,-4.88)],seconds=13,radius=1.45)
    k.gap('sea_three_mugs','Tea for Three','세 사람의 찻잔',
          [p(-9,7.54,-8.2),p(-11,12,-4.88),p(-19,9.65,-7.5)],seconds=12,radius=1.6)
    q = [p(*(a-1.03*n+.90*Y)) for a,n,t in path if 4.6<=t<=7.3]
    k.chute(q[::3]+[q[-1]] if (len(q)-1)%3 else q[::3],.126,stand=True,speed=10,
            flags=WET,name='sea_outside',use=[])
    return yard

