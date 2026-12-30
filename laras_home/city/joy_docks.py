"""Quay survey and joinery. Local coordinates are metres east, up and north."""
import math
from collections import Counter
import numpy as np
from toykit import (Toys, Kit, M, rgb, rect, holds, MESH, VERTEX, SOUND, KEPT,
                    WET, DAILY, CALLED, SKIRT)

X,Y,Z = np.eye(3)
iron = ('plating',rgb(61,83,89))
wash = ('gloss',rgb(226,218,191))
red = ('gloss',rgb(164,59,36))
tar = ('plating',rgb(42,49,51))
oak = ('wood',rgb(145,115,81))
boards = [('boards',rgb(*c)) for c in ((129,111,91),(121,106,92),(145,125,101),
                                      (133,117,104),(130,113,92),(164,146,119),(138,118,96))]
sea = ('plating',rgb(79,116,112))


def uv(u,v,h=0):
    return np.array([1024*u,M*h,1024*v])


def frame():
    m = Kit()
    m.R[2,2] = -1
    return m


def side(a,b):
    d = np.cross(Y,b-a)
    return d/np.linalg.norm(d)


class Port(Toys):
    def __init__(self,old):
        super().__init__(old,checks='off')
        self.grips = []
        self.cache = {}
        self.kind = np.asarray(self.names)[self.things['mesh'].astype(int)-self.head[3]]
        self.at = self.things['p'].astype(float)
        self.prism = np.frombuffer(self.sec[b'PRSM'],holds.PRISM).copy()
        self.ring = np.frombuffer(self.sec[b'RING'],'<2f')
        self.original = np.frombuffer(self.sec[b'HOLD'],holds.HOLD)
        self.geometry = np.frombuffer(self.sec[b'MESH'],MESH)
        self.corners = np.frombuffer(self.sec[b'VERT'],VERTEX)
        self.indices = np.frombuffer(self.sec[b'INDX'],'<u4')

    def triangles(self,i):
        m = self.geometry[self.things['mesh'][i]]
        start = int(m['first'][0])
        t = self.indices[start:start+int(m['count'][0])].reshape(-1,3)
        return m,t,self.corners[int(m['base']):int(m['base'])+int(t.max())+1]

    def join(self,m,pos,moving=False,key=None):
        # The current toy owns this part. Role three is fixed, even on a lift.
        j = len(self.things)+len(self.props)
        row = list(self.add[-1])
        if row[6]==0:
            row[5] = j
        assert row[5]+row[6]==j
        role = 0 if moving else 3
        if key in self.cache:
            r = self.cache[key].copy()
            r['p'] = pos
            r['seed'] = 0x6a790000+role
            self.props.append(r)
        else:
            self._mesh('quay_'+row[0]+'_'+str(row[6]),pos,m,role)
            if key is not None:
                self.cache[key] = self.props[-1]
        row[6] += 1
        self.add[-1] = tuple(row)

    def grip(self,a,b,kind=6,width=.22,n=(0,0),flags=1):
        # Keep long lines whole for the descent. Short spans index the walk.
        count = 1 if kind in (2,4) else max(1,math.ceil(np.linalg.norm(b-a)/3900))
        for u,v in zip(np.linspace(a,b,count+1),np.linspace(a,b,count+1)[1:]):
            self.grips.append((u,v,n,kind,flags,width*M,holds.NONE,0))

    def wall(self,a,b,half,lo,hi,mat=11):
        self.collision.append((a[::2],b[::2],half*M,lo,hi,mat))

    def deck(self,a,b,width,deep=.15,mat=10):
        self.wall(a,b,width/2,a[1]-deep*M,a[1],mat)

    def save(self,new):
        self.sec[b'PRSM'] = self.prism.tobytes()
        a = np.concatenate([self.original,np.array(self.grips,holds.HOLD)])
        c = ((a['a']+a['b'])[:,::2]/8192).astype(int)
        ids = c[:,1]*128+c[:,0]
        self.sec[b'HOLD'] = a[np.argsort(ids,kind='stable')].tobytes()
        self.sec[b'HCEL'] = np.searchsorted(np.sort(ids),np.arange(129*129)).astype('<u4').tobytes()
        total = sum(len(t)//3 for _,_,t,_ in self.models)
        print('triangles',total,'models',len(self.models),'props',len(self.props),
              'walls',len(self.collision),'holds',Counter(q[3] for q in self.grips),
              'toys',len(self.add),Counter(q[1] for q in self.add))
        assert total<=60000 and len(self.props)<=900
        super().save(new)


class Yard:
    def __init__(self,k,p):
        self.k,self.p,self.m = k,p,frame()

    def __call__(self,x,y,z):
        return self.p+np.array([x,y,z])*M

    def box(self,x,y,z,u,h,v,paint,mat=11):
        if paint in ('boards','planks'):
            # Weathered boards on joists. Break joints every four metres.
            count = max(1,round((v-z)/.28))
            if v-z>u-x:
                count = max(1,round((u-x)/.28))
                for j in range(count):
                    self.m.box(x+(u-x)*j/count,y,z,x+(u-x)*(j+1)/count-.008,h,v,boards[j%7])
            else:
                for j in range(count):
                    self.m.box(x,y,z+(v-z)*j/count,u,h,z+(v-z)*(j+1)/count-.008,boards[j%7])
            for f in np.arange(x+3.8,u,3.8):
                self.m.box(f,y,z,f+.024,h+.005,v,tar)
        else:
            self.m.box(x,y,z,u,h,v,paint)
        a,b = self(x,h,(z+v)/2),self(u,h,(z+v)/2)
        self.k.deck(a,b,v-z,h-y,mat)

    def ladder(self,x,z,foot,top,sign=1):
        for dx in [-.29,.29]:
            self.m.box(x+dx-.027,foot,z-.03,x+dx+.027,top+.49,z+.03,iron)
        for y in np.arange(foot+.18,top+.08,.29):
            self.m.box(x-.29,y,z-.022,x+.29,y+.042,z+.022,'steel')
        self.k.grip(self(x,foot,z),self(x,top,z),2,0,(0,sign),17)

    def beam(self,a,b,w=.26,mat='wood'):
        a,b = np.array(a,float),np.array(b,float)
        self.m.bars(a-.085*Y,b-.085*Y,w,mat,.17,caps=True)
        self.k.deck(self(*a),self(*b),w,.17)
        self.k.grip(self(*a),self(*b),width=w)

    def finish(self):
        self.k.join(self.m,self.p)


def rack(k,p,name,throw=3.1,w=3.6,d=2.6):
    k.spring(rect(p,w,d),throw=throw,high=throw+2.4,style='net',name=name,use=[])
    m = frame()
    for j in [-1,1]:
        for i in [-1,1]:
            a = p+M*(X*i*w+Z*j*d)/2
            k.wall(a-X*.06*M,a+X*.06*M,.06,p[1]-.84*M,p[1])
            m.box(i*w/2-.06,-.84,j*d/2-.06,i*w/2+.06,.045,j*d/2+.06,oak)
        m.box(-w/2,-.15,j*d/2-.06,w/2,-.035,j*d/2+.06,iron)
        m.box(j*w/2-.06,-.15,-d/2,j*w/2+.06,-.035,d/2,iron)
    k.join(m,p,key=('rack',w,d))
    m = frame()
    for i in range(3):
        for j in range(3):
            a,b = -w/2+i*w/3,-d/2+j*d/3
            m.quads([[(a,0,b),(a+w/3,0,b),(a+w/3,0,b+d/3),(a,0,b+d/3)]],'net',two=True)
    for i in range(1,5):
        m.box(-w/2,-.027,d*(i/5-.5),w/2,.004,d*(i/5-.5)+.026,oak)
    k.join(m,p,True,('net',w,d))


def brake(k):
    idx = k.find('luffing_c',uv(467.33,185.31),2)[0]
    p = k.at[idx]
    y = Yard(k,p)
    m = y.m
    # Retire the old hanging wire only on the working portal.
    mesh,t,v = k.triangles(idx)
    pts = v['p'][t]*mesh['scale']/M
    hang = (pts[:,:,2].min(1)>20)&(pts[:,:,1].min(1)<6)
    if hang.any():
        use,back = np.unique(t[~hang],return_inverse=True)
        k.things['mesh'][idx] = k.head[4]+len(k.models)
        k.models.append(('quay_portal',v[use],back.ravel().astype('<u4'),mesh['scale']))
    # Former solid reservation between the bogies becomes the top plate.
    for q in k.prism:
        a,n,low,high = q
        if abs(high-8*M)>10 or n!=4:
            continue
        ring = k.ring[a:a+n]
        if np.linalg.norm(ring.mean(0)-p[::2])<80:
            q['low'] = 7.72*M
            break
    for i in [-1,1]:
        for j in [-1,1]:
            for t in range(8):
                d = 3.2-.15*(t+.5)
                k.wall(y(i*d-.34,0,j*d),y(i*d+.34,0,j*d),.36,t*M,(t+1)*M)
        for h,d in [(3.52,2.72),(8.32,2.05)]:
            k.deck(y(-d,h,i*d),y(d,h,i*d),.56,.64,11)
            k.deck(y(i*d,h,-d),y(i*d,h,d),.56,.64,11)
    k.deck(y(-2.35,8.32,0),y(2.35,8.32,0),4.7,.15,11)
    k.deck(y(-1.45,11,0),y(1.45,11,0),2.9,2.68,11)
    k.deck(y(-2,14.55,0),y(5.8,14.55,1.65),3.98,3.55,11)
    # External control porch, facing the foredeck.
    y.box(-2.3,10.76,-3.65,4,11,-1.53,iron)
    for x in (-2,3.7):
        m.bars((x,10.85,-3.49),(x*.56,8.14,-2),.15,'rust')
        m.box(x-.055,11,-3.56,x+.055,13.35,-3.45,iron)
    y.box(-2.28,13.28,-3.66,1.4,13.46,-1.28,sea)
    m.box(-2.16,11,-3.57,-2.02,13.28,-3.44,iron)
    m.box(-2.14,11.97,-3.54,1.2,12.02,-3.49,iron)
    m.box(-2.14,11,-3.54,1.2,11.81,-3.49,sea)
    m.box(-1,11.81,-3.54,-.94,13.35,-3.49,iron)
    m.box(-1.82,11.84,-3.51,-1.38,11.86,-3.13,'poster')
    y.ladder(2.86,-3.76,.04,11,-1)
    k.switch(y(-.38,12.13,-3.2),y(-.38,11,-2.63),link='dq_runner',stays=True,
             name='dq_brake',flags=KEPT|SOUND)
    y.finish()
    # Running block on a pair of standing wires. A long pause at every hook-up.
    ship,apron,roof = y(-16,9.02,-5.8),y(-4.6,.55,-5.8),y(11,10.95,-5.8)
    raise_by = 5.4*M*Y
    clear = y(-7,10.94,-5.8)
    route = [(apron,0),(apron,5),(clear,11),(ship,17),(ship,23),(clear,29),(apron,35),(apron,40),(roof,52),(roof,58),(apron,70)]
    k.lift([(*(a+raise_by),t) for a,t in route],length=.21,width=.36,rail=0,
           dwell=0,loop=True,name='dq_sheave',use=[])
    m = frame()
    m.box(-.36,-.15,-.21,.36,0,.21,red)
    for j in (-.17,.17):
        with m.at(0,.07,j,tilt=90):
            m.lathe([(.17,-.05),(.17,.05)],10,'steel')
    k.join(m,apron+raise_by,True)
    m = frame()
    tip = y(-21.52,29,-4.57)
    for j in [-1,1]:
        a = j*.17*Z*M
        m.line([(q-p+a)/M for q in (tip,ship+raise_by,clear+raise_by,apron+raise_by,roof+raise_by,y(13,17.7,-5.8))],.047,'steel')
        m.line([(clear+raise_by+a-p)/M,(-6,16.3,-1.38)],.14,iron)
        m.line([(apron+raise_by+a-p)/M,(-3.6,6,-3.23)],.11,iron)
        m.line([(-3.6,6,-3.23),(-2.3,6,-2.3)],.13,iron)
    k.join(m,p)
    k.swing(apron+raise_by,apron,angle=22,kind=2,travel='dq_sheave',name='dq_hook',flags=SOUND,use=[])
    m = frame()
    for j in [-1,1]:
        m.tube([(0,-.12,.12*j),(0,-4.55,.1*j)],.031,'steel')
    m.box(-.21,-4.74,-.16,.21,-4.21,.16,red)
    m.tube([(0,-4.7,0),(-.22,-4.99,0),(-.22,-5.32,0),(.24,-5.32,0),(.36,-5.09,0)],.081,'steel',8)
    m.box(-.38,-5.51,-.2,.4,-5.4,.2,'rust')
    k.join(m,apron+raise_by,True)
    # The brake uncouples the second block for high deliveries and lowers its catwalk.
    lo,hi = y(5.65,11.3,-4.2),y(11.66,11.3,-4.2)
    k.lift([(*(lo+4*M*Y),0),(*(hi+4*M*Y),4.1)],name='dq_runner',
           length=.24,width=.28,dwell=2.8,rail=0,flags=CALLED|KEPT,link='dq_high',use=[])
    m = frame()
    m.box(-.28,-.23,-.24,.28,0,.24,red)
    k.join(m,lo+4*M*Y,True)
    m = frame()
    m.line([(4,14.33,-.9),(5.65,15.3,-4.2),(13,15.3,-4.2),(13,15.3,-5.18)],.17,iron)
    m.bars((5.65,15.3,-4.2),(3.65,10.94,-3.45),.12,'rust')
    k.join(m,p)
    k.swing(lo+4*M*Y,lo,angle=19,kind=2,travel='dq_runner',name='dq_high_hook',flags=SOUND)
    k.way(y(4,11,-2.84),y(12,10.6,-2.84),half=.72,name='dq_high')
    y = Yard(k,p)
    m = y.m
    y.box(12,-.1,-9,18.6,10.6,-.6,'brick_stock',9)
    for x in (11.88,18.6):
        for z in (-8.9,-4.83,-.9):
            m.box(x,0,z,x+.14,10.52,z+.22,'limestone')
        for h in (4.6,7.8):
            m.box(x,h,-9,x+.14,h+.17,-.6,wash)
            for z in (-8.4,-4.42):
                m.box(x+.025,h+.28,z,x+.12,h+1.86,z+3.1,iron)
                for f in range(4):
                    m.box(x+.01,h+.37,z+.07+.76*f,x+.13,h+1.72,z+.73+.76*f,'glass')
    for i in range(2):
        m.box(12.3+3*i,0,-9.07,15.1+3*i,3.55,-9,'corrugated')
    y.box(11.75,10.38,-9.2,18.85,10.61,-.4,'felt')
    for z in (-6.32,-5.28):
        y.box(12.9,10.6,z,13.1,17.85,z+.18,iron)
        m.bars((13,17.64,z),(16,10.6,z),.14,'rust')
    m.box(12.8,17.54,-6.42,13.2,17.83,-5,iron)
    m.box(12.2,8.6,-9.12,18.4,10.2,-9.01,iron)
    with m.at(15.3,9,-9.14,turn=180):
        m.letters('BOND  4',0,0,0,.78,wash,wide=5.54,deep=.025,lift=.008)
    y.ladder(17.93,-.27,0,10.61)
    # Fork mast and the soft catch below the load.
    low,high = y(10.64,.25,-7.72),y(10.64,10.62,-7.72)
    k.lift([(*low,0),(*high,7)],width=1,length=.78,dwell=3,rail=0,name='dq_forks',style='goods')
    y.finish()
    rack(k,y(8.67,.84,-4.3),'dq_slings',4)
    rack(k,y(2.6,.84,-6.2),'dq_cordage',4.4)
    k.chute([y(13.64,10.64,-9.1),y(13.64,9.65,-11.3),y(12.3,5.74,-17.4),y(11,1,-22.8)],
            .62,speed=10,end=3.3,flags=WET,name='dq_parcels')
    k.soft(y(9,.01,-28.5),y(13,.69,-23),stuff=2,name='dq_sacks')
    k.gap('dq_sling','No Loose Change','잔돈은 단단히',[apron,ship],radius=1.55,seconds=20)
    k.gap('dq_bond','Held in Bond','보세 창고에 얽매여',[y(3.57,11,-2.84),y(8,10.8,-2.84),y(12.5,10.6,-2.84)],radius=1.4,seconds=7)
    k.gap('dq_post','Second Class','보통 우편',[y(13.64,10.64,-9.1),y(12.3,5.74,-17.4),y(11,.69,-25.5)],radius=2,seconds=7)


def lighter(y,x,z,wide=15,deep=5.4,top=-4.05):
    m = y.m
    a,b = wide/2,deep/2
    y.box(x-a,-6.5,z-b,x+a,top-.16,z+b,tar)
    y.box(x-a,top-.16,z-b,x+a,top,z+b,'boards',10)
    with m.at(x,top,z):
        for j in (-1,1):
            m.box(-a,-1.42,b*j-.03,a,-1.17,b*j+.03,red)
            m.box(-a,-.08,b*j-.06,a,.08,b*j+.06,iron)
            for i in (-a+.63,a-.63):
                m.lathe([(.15,0),(.13,.31),(.21,.34),(.21,.38)],8,'rust',(i,0,(b-.43)*j))
                with m.at(i,-.45,b*j,tilt=90):
                    m.lathe([(.26,-.09),(.4,-.09),(.43,.08),(.26,.09),(.26,-.09)],10,'rubber',cap=False)


def coal(k):
    # An opening in the river rail gives access to the old trestle.
    y = Yard(k,uv(317.25,230.68))
    m = y.m
    y.box(-.99,-.21,-6.8,.99,.13,.82,'planks',10)
    y.box(.99,-.21,-6.8,30,.13,-2,'planks',10)
    for x in range(0,31,5):
        for z in (-6.34,-2.44):
            y.box(x-.22,-7.7,z-.22,x+.22,.06,z+.22,'wood',10)
            m.box(x-.24,-3.62,z-.24,x+.24,-3.36,z+.24,'rust')
            if x:
                m.bars((x,-4.4,z),(x-5,-.28,z),.24,oak)
                m.bars((x,-.28,z),(x-5,-4.4,z),.23,oak)
        m.box(x-.27,-.63,-6.9,x+.27,-.2,-1.9,oak)
    for z in (-2.4,-6.4):
        m.box(-.46,-.54,z-.17,30.37,-.19,z+.17,'wood')
    # A belt on timber bents with a parallel return walk.
    foot,head = y(1.2,.34,-5.51),y(24,7.25,-5.51)
    k.belt([foot,head],.78,3.65,style='valley',name='dq_screen',flags=SOUND)
    for j in range(1,7):
        x = 1.2+j*3.8
        h = .34+6.91*j/6
        for z in (-6.23,-4.8):
            y.box(x-.106,.13,z-.106,x+.106,h-.08,z+.106,oak,10)
            if j>1:
                m.bars((x-3.8,.33,z),(x,h-.4,z),.135,'wood')
            m.bars((x,h-.39,z),(x-.6,h-.31,z),.12,iron)
        m.box(x-.13,h-.24,-6.45,x+.13,h-.08,-4.58,'rust')
    for z in (-6.38,-4.65):
        m.bars((1.2,.21,z),(24,7.12,z),.14,iron,.22)
    y.box(24,6.94,-7.6,29,7.25,-2,'boards',10)
    for x in (24.4,28.6):
        for z in (-7,-2.5):
            y.box(x-.17,.13,z-.17,x+.17,7,z+.17,oak,10)
            m.bars((x,4.46,z),(x,6.88,-4.7),.17,'wood')
    y.ladder(28.2,-1.85,.07,7.25)
    # Coal bin beside the loading mouth, with a dark lip under the sheet roof.
    for i in [-1,1]:
        m.bars((26.3+i*.93,7.25,-3.73),(26.3+i*1.52,9.1,-3.73),2.27,'rust',.14,caps=True)
        m.box(24.8,7.3,-3.8+i*1.04,27.8,9.1,-3.7+i*1.04,sea)
        m.box(24.68,9.02,-3.85+i*1.04,28,9.2,-3.64+i*1.04,iron)
    y.box(24.85,7.25,-4.71,27.75,9.06,-2.83,('plating',rgb(40,42,43)))
    for z in (-3.04,-3.93):
        y.beam((1,.32,z),(24,.32,z),.13,'rust')
    for x in np.arange(1.4,23.9,.76):
        m.box(x,.13,-4.36,x+.18,.22,-2.64,'wood')
    y.beam((.45,1.24,-6.73),(24,1.24,-6.73),.21)
    for x in range(1,25,3):
        y.box(x-.08,.1,-6.8,x+.08,1.17,-6.64,oak,10)
    lighter(y,26,-20)
    # Two fenders, a ladder and a narrow plank to step off the lighter.
    y.box(19,-4.3,-17.45,20.35,-4.05,-6.1,'planks',10)
    for x in (19.25,20.1):
        m.bars((x,-4.26,-15),(x,-5.85,-6.34),.17,'wood')
    y.ladder(19.65,-6.97,-4.05,.13,-1)
    m.tube([(32.84,-3.7,-17.73),(31,-3.21,-11),(30,.19,-6.4)],.068,oak)
    k.grip(y(32.84,-3.7,-17.73),y(31,-3.21,-11))
    k.grip(y(31,-3.21,-11),y(30,.19,-6.4))
    for x in (24.2,28.25):
        y.box(x-.14,-7.5,-12.22,x+.14,2.18,-11.94,oak,10)
        m.bars((x,-.58,-12),(26.25,2.25,-12),.18,'wood')
    m.box(24,2,-12.26,28.51,2.24,-11.91,iron)
    y.finish()
    k.chute([y(26.24,7.26,-7.47),y(26.24,2.37,-12),y(26.24,-1.9,-17.79)],
            .8,speed=10.5,end=4,stand=False,flags=WET,style='valley',name='dq_spout')
    m = frame()
    for x in (-.79,.79):
        for a,b in [((x,0,0),(x,-4.89,-4.53)),((x,-4.89,-4.53),(x,-9.16,-10.32))]:
            m.bars(np.array(a)+Y*.18,np.array(b)+Y*.18,.072,'rust',.61,caps=True)
            m.bars(np.array(a)+Y*.45,np.array(b)+Y*.45,.08,iron)
    k.join(m,y(26.24,7.26,-7.47))
    k.soft(y(22,-4.05,-22.22),y(30.45,-3.17,-18.1),depth=.35,stuff=3,name='dq_sand',use=[])
    m = frame()
    sand = ('gravel',rgb(210,181,133))
    for i in range(12):
        x,z = 4.22*np.cos(i*math.pi/6),2.05*np.sin(i*math.pi/6)
        u,v = 4.22*np.cos((i+1)*math.pi/6),2.05*np.sin((i+1)*math.pi/6)
        m.quads([[(x,-.88,z),(u,-.88,v),(u*.7,-.1,v*.69),(x*.7,-.1,z*.69)],
                 [(x*.7,-.1,z*.69),(u*.7,-.1,v*.69),(u*.25,.072,v*.29),(x*.25,.072,z*.29)],
                 [(x*.25,.072,z*.29),(u*.25,.072,v*.29),(0,.17,0),(0,.17,0)]],sand,two=True)
    k.join(m,y(26.22,-3.17,-20.16))
    for i,x in enumerate([5,13,21]):
        # The crushable crust calls a single roll. It gets out of the way
        # just as the wheels start and rearms once the tub has settled.
        a,b = y(x-.55,1.21,-3.48),y(x+.55,1.21,-3.48)
        tag = 'dq_tub'+str(i)
        k.breaks(rect(a+.042*M*Y,2.67,1.43),creak=.12,reset=3.25,
                 name='dq_crust'+str(i),link=tag,use=[])
        k.lift([(*a,0),(*a,.13),(*b,1.02),(*b,1.31),(*a,2.92),(*a,86400)],
               length=1.35,width=.73,yaw=90,dwell=0,rail=0,loop=True,
               name=tag,flags=CALLED|SKIRT|SOUND,use=[])
        m = frame()
        m.box(-1.35,-.67,-.73,1.35,-.08,.73,'rust')
        m.box(-1.22,-.19,-.62,1.22,0,.62,('plating',rgb(40,42,43)))
        for u in np.linspace(-1,1,6):
            for j in [-1,1]:
                with m.at(u,-.063,.23*j,turn=u*54,roll=j*16):
                    m.box(-.19,-.1,-.18,.19,.126,.18,tar)
        for z in (-.44,.44):
            for u in (-.9,.9):
                with m.at(u,-.68,z,tilt=90):
                    m.lathe([(.215,-.07),(.215,.07)],8,tar)
            m.box(-1.35,-.55,z*1.63-.04,1.35,-.47,z*1.63+.04,iron)
        k.join(m,a,True,'tub')
    k.gap('dq_grit','A Bit of Grit','모래 한 줌',[foot,head,y(26.24,2.37,-12),y(26.24,-3.17,-20)],radius=2.25,seconds=16)

