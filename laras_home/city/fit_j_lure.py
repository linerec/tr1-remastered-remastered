"""run.py fit_j_lure OLD NEW. Parts carried by the town's moving sights."""
import math
import struct
import sys
import numpy as np
from toykit import Toys, Kit, M, rgb, TOY

row = struct.Struct('<16sI4f')
X, Y, Z = np.eye(3)
red = 'gloss', rgb(208, 37, 28)
white = 'gloss', rgb(248, 240, 212)
blue = 'gloss', rgb(36, 79, 115)
ink = 'gloss', rgb(30, 42, 45)
iron = 'steel', rgb(87, 101, 99)
wood = 'wood', rgb(174, 114, 58)
brass = 'gloss', rgb(235, 164, 53)


class Town(Toys):
    def __init__(self, old):
        super().__init__(old, checks='off')
        self.parts = {}
        self.toys = {t[0].rstrip(b'\0').decode(): t for t in TOY.iter_unpack(self.sec[b'TOYS'])}

    def toy(self, name):
        t = self.toys[name]
        return np.frombuffer(self.sec[b'TPTS'], '<f4').reshape(-1, 4)[t[3]:t[3]+t[4], :3].astype(float)

    def site(self, name, u, v):
        sel = self.things[self.things['mesh'] == self.names.index(name)+self.head[3]]
        a = min(sel, key=lambda r: np.linalg.norm(r['p'][::2]/1024-[u,v]))
        assert np.linalg.norm(a['p'][::2]/1024-[u,v]) < 1
        yaw = float(a['yaw'])*math.pi/32768
        c, s = math.cos(yaw), math.sin(yaw)
        def place(x, y, z):
            return a['p']+M*np.array([x*c+z*s, y, x*s-z*c])
        return place, -yaw

    def part(self, name, model, p=(0,0,0), yaw=0):
        assert name not in self.parts and len(name) < 16
        self._mesh('lure_'+name, p, model, 0)
        mesh = int(self.props.pop()['mesh'])-self.head[3]
        self.parts[name] = row.pack(name.encode(), mesh, *p, yaw)

    def road(self, u, v):
        return np.array([u*1024, self.ground(u*1024,v*1024), v*1024])


def linen(m, length, width):
    # Two blue selvedges and a red darn survive even when folded over the skip.
    for a,b,c in [(-1,-.91,white),(-.91,-.86,blue),(-.86,.86,white),(.86,.91,blue),(.91,1,white)]:
        m.sheet([[(x*width*.5+.08*t*t, -t*length, .085*math.sin(9*x+3*t)+.26*t*t)
                  for t in np.linspace(0,1,8)] for x in np.linspace(a,b,9 if c==white and b-a>1 else 2)], c, two=True)
    m.box(.11,-length*.79,.13,.29,-length*.76,.18,red)


def close(k):
    f,yaw = k.site('minster.0.0',172,276)
    k.toy('old_stone_lift')
    m = Kit()
    for x in (-1.55,1.55):
        m.bars((x,-.15,-2),(x,12,-2),.11,iron,caps=True)
        m.bars((x,12,-2),(x,12,0),.12,iron,caps=True)
        m.bars((x,9,-2),(x,12,-.1),.085,iron)
    m.bars((-1.75,12,0),(1.75,12,0),.15,'wood',caps=True)
    for y in (0,4,8):
        m.bars((-1.55,y,-2),(1.55,y+4,-2),.069,iron)
    k.part('sheers',m,f(-21,26.7,16),yaw)
    m = Kit()
    linen(m,9.6,3.55)
    m.bars((-1.96,0,0),(1.96,0,0),.079,'wood',caps=True)
    for x in (-1.55,1.55):
        m.bars((x,0,0),(0,1.1,0),.036,'wood')
    k.part('sheet',m)
    m = Kit()
    linen(m,.88,2.2)
    m.box(-1.1,-.05,-1.55,1.1,.01,.1,white)
    for x in (-.97,.97):
        m.box(x-.03,.012,-1.55,x+.03,.018,.1,blue)
    k.part('skip',m,k.toy('old_sheets').mean(0)+M*np.array([0,.71,-1.46]))
    m = Kit()
    m.box(-.006,-5,-.006,.006,5,.006,ink)
    k.part('line',m)


def quay(k):
    k.toy('dq_hook')
    m = Kit()
    m.box(-1.52,-.8,-.7,1.52,.68,.7,wood)
    for x in (-1.38,-.81,.81,1.38):
        m.box(x-.063,-.89,-.76,x+.063,.72,.76,'wood')
    for z in (-.78,.78):
        for y in (-.71,.59):
            m.box(-1.53,y-.065,z-.035,1.53,y+.065,z+.035,iron)
        m.bars((-1.44,-.68,z),(1.44,.63,z),.115,'wood')
        m.box(-.36,-.09,z-.07,.36,.29,z+.07,white)
    m.box(-1.61,.68,-.82,1.61,.83,.82,red)
    for x in (-1.17,1.17):
        m.box(x-.039,-.93,-.84,x+.039,.86,.84,ink)
        for z in (-.8,.8):
            m.bars((x,.84,z),(0,1.94,0),.049,ink)
    k.part('crate',m,k.toy('dq_sheave')[0])
    m = Kit()
    m.box(-.086,-.07,-1.63,.086,.06,.16,iron)
    m.bars((0,.19,0),(0,-.07,-1.54),.056,ink)
    k.part('arm',m)


def post(k):
    f,yaw = k.site('station.0.0',260,420)
    k.toy('st_nightmail')
    m = Kit()
    m.box(-16.4,-.18,-.32,16.4,0,.32,iron)
    for s in (-1,1):
        m.box(-16.4,-.23,s*.31-.026,16.4,.02,s*.31+.026,ink)
        with m.at(15*s,0,0):
            m.box(-.12,-2.77,-.13,.12,-.19,.13,iron)
            m.bars((0,-2.19,0),(-s*2.2,-.18,0),.106,iron)
            m.box(-1.39,-1.84,-.63,1.39,-.22,.68,('gloss',rgb(126,34,30)))
            m.box(-1.44,-.34,-.73,1.44,-.21,.73,ink)
    k.part('rail',m,f(0,7.2,32),yaw)
    k.belt([f(-16,7.2,32),f(16,7.2,32)],half=.32,speed=3.6,name='lure_post',use=[])
    m = Kit()
    m.lathe([(.26,-1.57),(.43,-1.39),(.46,-.88),(.38,-.61),(.115,-.45),(.2,-.37)],10,red)
    m.lathe([(.16,-.49),(.14,-.45)],9,white)
    m.box(-.03,-.48,-.03,.03,-.18,.03,ink)
    m.lathe([(.434,-1.386),(.45,-1.29)],10,white)
    m.box(-.21,-.33,-.18,.21,-.2,.18,iron)
    for z in (-.46,.46):
        m.box(-.14,-1.16,z-.01,.14,-.97,z+.01,white)
    k.part('bag',m)
    m = Kit()
    m.lathe([(.08,-.46),(.21,-.31),(.24,.13),(.16,.29),(.045,.4),(.08,.45)],10,red)
    m.lathe([(.082,.36),(.059,.39)],9,white)
    m.box(-.091,-.16,.202,.092,.05,.237,white)
    k.part('sack',m)


def wash(k):
    f,yaw = k.site('larch_a.0.0',24.9,58.3)
    k.toy('larch_wash')
    m = Kit()
    m.box(-.91,-1.37,-.04,.91,.03,.04,ink)
    for x in (-.96,.96):
        m.box(x-.047,-1.43,0,x+.047,.09,.11,white)
        with m.at(x,0,.09,turn=30 if x<0 else -30):
            m.box(-.04,-1.38,0,.04,.02,.89,white)
            m.box(-.045,-.06,0,.045,.016,.94,white)
            m.box(-.045,-1.42,0,.045,-1.35,.94,white)
            m.box(-.03,-1.35,0,.03,-.06,.86,('gloss',rgb(82,112,126)))
    m.bars((0,0,-.1),(0,0,2.8),.08,iron,caps=True)
    m.bars((0,.22,-.1),(0,0,2.71),.035,ink)
    k.part('window',m,f(4.35,5.2+15*2.75+2.4,6.28),yaw)
    m = Kit()
    m.lathe([(.5,0),(.66,.45),(.625,.47),(.48,.075)],16,wood)
    for y in (.09,.24,.39,.46):
        r = .51+y*.35
        m.lathe([(r,y-.018),(r,y+.018)],16,brass)
    for x in (-.61,.61):
        m.bars((x,.4,0),(0,1.32,0),.038,ink)
    p = f(4.35,0,9.08)
    p[1] = k.ground(p[0],p[2])
    k.part('basket',m,p,yaw)
    m = Kit()
    m.lathe([(.44,.29),(.51,.48),(.33,.69),(.1,.8)],11,white)
    m.box(-.23,.42,.47,.26,.54,.72,blue)
    m.box(-.23,.14,.68,.26,.54,.73,blue)
    k.part('load',m)


def chair(k):
    for name,h in [('bus_single',3.04),('bus_double',4.4)]:
        assert name in k.names
        m = Kit()
        # The rear roof bay. A folded striped canvas back, tied down twice.
        with m.at(0,h,-3.1):
            for x in (-1,1):
                m.box(x-.03,-.12,-.83,x+.03,.14,.83,iron)
            for z in (-.67,.67):
                m.box(-1.05,.05,z-.04,1.05,.12,z+.04,iron)
            for z in (-.4,.4):
                m.bars((-.91,.14,z),(.92,.55,z),.072,'wood',caps=True)
                m.bars((-.91,.42,z),(.92,.14,z),.067,'wood',caps=True)
            for x,y in [(-.85,.16),(.87,.54)]:
                m.box(x-.05,y-.04,-.47,x+.05,y+.04,.47,'wood')
            for j in range(9):
                z = -.36+j*.08
                m.quads([[(-.85,.18,z),(.87,.56,z),(.87,.56,z+.08),(-.85,.18,z+.08)]],
                        red if j%2==0 else white,two=True)
            for x in (-.57,.57):
                y = .39+x*.22
                m.bars((x,.08,-.71),(x,y+.04,-.38),.038,blue)
                m.bars((x,y+.04,-.38),(x,y+.04,.38),.038,blue)
                m.bars((x,y+.04,.38),(x,.08,.71),.038,blue)
        k.part(name,m,yaw=k.names.index(name))

def sky(k):
    k.toy('sea_scout_net')
    m = Kit()
    for s in (-1,1):
        m.quads([[(0,2,0),(s*2.14,.42,.46),(0,-2.7,0),(0,.4,-.18)]],red if s>0 else white,two=True)
        m.bars((0,2,0),(s*2.14,.42,.46),.036,'wood')
        m.bars((s*2.14,.42,.46),(0,-2.7,0),.036,'wood')
        m.quads([[(s*2.14,.42,.46),(s*1.76,.16,.36),(0,-2.7,0),(s*.34,-1.81,.06)]],blue,two=True)
    m.bars((0,2,0),(0,-2.7,0),.047,'wood')
    k.part('kite',m,k.road(325,391))
    m = Kit()
    for i in range(6):
        m.quads([[(-.22,-i,0),(.22,-i,0),(.18,-i-1,.02),(-.18,-i-1,.02)]],red if i%2 else white,two=True)
    k.part('tail',m)

    m = Kit()
    m.lathe([(.36,-1.1),(.36,.15),(.46,.18),(.46,.29)],10,iron)
    m.box(-.33,.24,-.33,.33,.27,.33,ink)
    k.part('vent',m,k.toy('old_hops')[-1]+M*np.array([.31,5.1,0]))
    m = Kit()
    m.box(-.45,0,-.83,.45,.076,.04,iron)
    k.part('gate',m)


    # A racing loft already stands on the warehouse. Separate the flights
    # into small groups so the silhouettes survive the renderer's size cut.
    for i in range(4):
        m = Kit()
        for j in range(7):
            with m.at(1.25*(j-3),.64*math.sin(j*1.72+i),2.3*math.cos(j*2.31+i),turn=(j-3)*3):
                col = ink if (i+j)%5 else white
                m.box(-.073,-.058,-.22,.073,.065,.22,col)
                m.box(-.059,.005,.16,.059,.115,.28,ink)
                for s in (-1,1):
                    y = .27*math.sin(i*1.5+j*2.6)
                    m.quads([[(0,0,.16),(.32*s,y*.48,.13),(.49*s,y,-.13),(.04*s,0,-.12)]],col,two=True)
        k.part('flight'+str(i),m,k.toy('dq_pigeon')[-1]+Y*.24*M)

    for j,(name,u,v,h,t) in enumerate([('fair',93,392,78,29),('beach',237,57,67,24)]):
        p = k.road(u,v)+.19*M*Y
        k.lift([(*p,0),(*(p+h*M*Y),t)],length=1.12,width=1.12,dwell=7,rail=.79,
               name='lure_'+name,use=[])
        m = Kit()
        # Padded lip with a low gate for boarding on either side.
        m.box(-1.12,-.22,-1.12,1.12,0,1.12,wood)
        for turn in (0,90,180,270):
            with m.at(turn=turn):
                for x in (-1,1):
                    m.box(min(.52*x,1.12*x),0,1,max(.52*x,1.12*x),.76,1.12,wood)
                    m.bars((x,.74,1.06),(.83*x,2.92,.85),.074,iron)
                    m.bars((x,.74,1.06),(x*1.74,5.2,1.74),.05,ink)
                for s in (-1,1):
                    m.box(min(.52*s,1.13*s),.74,.97,max(.52*s,1.13*s),.82,1.13,ink)
                m.box(-1.13,.24,1,1.13,.31,1.12,wood)
        m.box(-.96,2.81,-.96,.96,2.96,.96,iron)
        for x in (-.36,.36):
            m.lathe([(.28,2.93),(.31,3.44)],9,iron,(x,0,0))
        k.part(name,m,p)
        m = Kit()
        sizes = [(2.39,5),(4.2,8),(7.64,12.3),(9.1,16.5),(8.92,19.6),(7.84,22.2),(5.1,24.35),(1.27,25.35),(.02,25.39)]
        for i in range(20):
            a = math.pi*i/10
            for band,(lo,hi) in enumerate(((0,2),(2,3),(3,4),(4,8))):
                col = ((blue,white,brass,blue) if j else (red,white,red,brass))[band]
                if i%2==1 and band!=1:
                    col = (white if j else brass) if band!=3 else (red if not j else blue)
                m.sheet([[(r*math.cos(b),y,r*math.sin(b)) for r,y in sizes[lo:hi+1]]
                         for b in (a,a+math.pi*.05,a+math.pi*.1)],col,two=True)
        k.part(name+'_silk',m)
    m = Kit()
    m.lathe([(.28,0),(.23,.65),(.04,1.61)],8,brass)
    k.part('flame',m)
    m = Kit()
    m.bars((0,-.94,0),(0,2,0),.048,iron)
    m.bars((0,-.68,0),(-.98,-.68,.52),.055,iron)
    for i in range(8):
        m.quads([[(0,2-i*.93,0),(1.22,2-i*.93,.18),(1.22,1.07-i*.93,.18),(0,1.07-i*.93,0)]],
                white if i%2 else red,two=True)
    k.part('rag',m,k.toy('fill_wash')[0])
    m = Kit()
    m.bars((0,-3,0),(0,11,0),.11,iron)
    m.bars((0,-1,0),(1.06,1,0),.07,iron)
    m.bars((1.06,1,0),(0,1,0),.07,iron)
    k.part('mast',m,k.toy('park_cage0')[-1]+np.array([-2,0,0])*M)
    m = Kit()
    for i in range(6):
        m.lathe([(.24+.08*i,i-6),(.32+.08*i,i-5)],9,white if i%2 else red,cap=False)
    k.part('sock',m)


def banner(k):
    k.toy('sea_brake')
    m = Kit()
    with m.at(tilt=90):
        m.lathe([(.16,-5.2),(.48,-1),(.77,1),(.69,3.2),(.38,3.85)],10,red)
        m.lathe([(.44,3.7),(.12,4.21)],9,ink)
    m.box(-.53,.31,-1,.53,1.23,1.35,('gloss',rgb(66,99,132)),bevel=.15)
    m.box(-6.6,1.17,-.88,6.6,1.39,1.39,white,bevel=.09)
    m.box(-2.13,.06,-5.25,2.13,.2,-4.28,white)
    m.box(-.08,0,-5.3,.08,1.88,-4.53,red)
    for s in (-1,1):
        m.box(5.72*s-.44,1.14,-.89,5.72*s+.44,1.43,1.4,red)
        m.bars((s*.42,-.41,.7),(s*4.1,1.23,.55),.091,ink)
        m.bars((s*.21,-.31,1),(s*1.12,-1.31,1),.14,iron)
        with m.at(s*1.12,-1.31,1,roll=90):
            m.lathe([(.36,-.14),(.36,.14)],9,ink)
    k.part('plane',m)
    m = Kit()
    m.box(-10,-2.35,-.036,10,2.35,.036,white)
    for s in (-1,1):
        with m.at(turn=0 if s==1 else 180):
            m.letters('PIER',0,-1.28,.06,2.56,red,deep=.058,wide=14)
            for x in (-9.6,-8.51,8.51,9.6):
                m.box(x-.33,-2.36,.041,x+.33,2.36,.074,blue)
    k.part('banner',m)


def fit(old, new):
    k = Town(old)
    if b'LURE' in k.sec:
        raise ValueError('use an unfitted city')
    for make in (close, quay, post, wash, chair, sky, banner):
        make(k)
    k.order.append((b'LURE',row.size))
    k.sec[b'LURE'] = b''.join(k.parts.values())
    print('parts',len(k.parts),'triangles',sum(t.size//3 for _,_,t,_ in k.models))
    k.save(new)


if __name__ == '__main__':
    fit(*sys.argv[1:])
