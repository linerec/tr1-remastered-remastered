"""Joinery for the west side. Landmarks use local metres with z towards the front."""
from collections import Counter
import math

import numpy as np

import bodies
import holds as h
import toykit as tk
from kit import Kit, M, rgb, _coded
from mesh import MAT

X,Y,Z = np.eye(3)
green = ('gloss',rgb(43,84,77))
cream = ('gloss',rgb(213,204,173))
red = ('gloss',rgb(154,57,39))
blue = ('gloss',rgb(56,96,128))
concrete = ('stucco',rgb(165,163,151))
boards = [('boards',rgb(*c)) for c in ((129,111,91),(121,106,92),(145,125,101),
                                       (133,117,104),(130,113,92),(164,146,119),(138,118,96))]
zinc = ('metal',rgb(99,110,111))
ochre = ('gloss',rgb(202,145,42))


def unit(a):
    return a/np.linalg.norm(a)


def horizontal(a):
    return unit(a*[1,0,1])


class Site:
    def __init__(self, k, key, u, v, angle=0):
        self.k = k
        if key:
            ix = np.flatnonzero((k.things['mesh']==k.head[3]+k.names.index(key)) & (k.things['far']>0))
            p = k.things['p'][ix]
            t = k.things[ix[np.argmin(np.hypot(p[:,0]-u*1024,p[:,2]-v*1024))]]
            self.p = t['p'].astype(float)
            angle = int(t['yaw'])*360/65536
        else:
            self.p = np.array([u*1024,k.ground(u*1024,v*1024),v*1024])
        self.angle = angle
        a = math.radians(angle)
        self.x = X*math.cos(a)+Z*math.sin(a)
        self.z = X*math.sin(a)-Z*math.cos(a)
        self.art = Kit()

    def __call__(self,x,y,z):
        return self.p+(x*self.x+y*Y+z*self.z)*M

    def level(self,x,z):
        u,_,v = self(x,0,z)
        return (self.k.ground(u,v)-self.p[1])/M

    def show(self, name, role=3):
        # Stationary fittings share their machine's visibility and never move with its platform.
        self.k.attach(name,self.p,self.art,role,self.angle)
        self.art = Kit()

    def block(self,x,y,z,u,t,v,mat='steel',matter='steel'):
        self.art.box(x,y,z,u,t,v,mat)
        self.k.wall(self(x,t,(z+v)/2),self(u,t,(z+v)/2),(v-z)/2,t-y,matter)

    def walk(self,x,u,y,z,width,mat='metal',depth=.19):
        if mat=='boards':
            n = max(4,round(width/.25))
            for i in range(n):
                v = z+width*((i+.5)/n-.5)
                self.art.bars([x,y-.0375,v],[u,y-.0375,v],width/n-.009,boards[i%7],.075,caps=True)
            self.k.wall(self(x,y,z),self(u,y,z),width/2,.075,'wood')
        else:
            self.block(x,y-depth,z-width/2,u,y,z+width/2,mat)
        for sign in (-1,1):
            v = z+sign*(width/2-.05)
            self.art.box(x,y-depth-.09,v-.046,u,y+.036,v+.046,green)
        self.k.hold(self(x,y,z),self(u,y,z),h.BEAM,width=width)

    def ladder(self,x,z,lo,top,normal=(0,1),paint=green):
        a = np.array([x,lo,z])
        b = np.array([x,top,z])
        n = self.x*normal[0]+self.z*normal[1]
        d = (X*normal[1]-Z*normal[0])*.31
        for j in (-1,1):
            self.art.bars(a+d*j,b+d*j,.055,paint,caps=True)
        r = np.linspace(a+.19*Y,b,max(2,round((top-lo)/.33)))
        self.art.bars(r-d,r+d,.033,'steel')
        for q in np.linspace(a+.2*Y,b,max(2,math.ceil((top-lo)/2.5))):
            for j in (-1,1):
                self.art.bars(q+d*j,q+d*j-.23*np.array([normal[0],0,normal[1]]),.048,'rust')
        self.k.hold(self(*a),self(*b),h.LADDER,n)

    def vent(self,name,x,z,y,rise,size=1.82,style=''):
        p = self(x,y+.016,z)
        d = (X+Z)*M*size/2
        self.k.wind(p-d,p+d+Y*rise*M,height=rise,lift=23,pulse=3.6,name=name,style=style)

    def hoist(self,name,x,z,y,top,side=1.08,rail=.82):
        self.k.lift([(*self(x,y,z),0),(*self(x,top,z),max(1.8,(top-y)/3.6))],
                    length=side,width=side,yaw=-self.angle,rail=rail,dwell=1.65,style='truck',name=name)
        for j in (-1,1):
            a = x+j*(side+.17)
            self.block(a-.07,y-.18,z-.1,a+.07,top+2.64,z+.1,green)
            self.art.box(a-.10,y-.15,z-.14,a+.10,y+.32,z+.14,'rust')
        self.block(x-side-.31,top+2.52,z-.16,x+side+.31,top+2.74,z+.16,green)
        self.art.box(x-.28,top+2.74,z-.24,x+.28,top+3.12,z+.24,red)

    def tea(self,x,y,z):
        m = self.art
        with m.at(x,y,z):
            m.box(-.48,0,-.22,.48,.36,.22,'boards')
            m.box(-.52,.36,-.26,.52,.43,.26,'wood')
            for a in (-.43,.43):
                m.box(a-.02,0,-.24,a+.02,.36,.24,green)
            m.lathe([(.074,.43),(.074,.69),(.063,.73),(.063,.8)],10,red,(.28,0,0))
            m.lathe([(.066,.72),(.066,.8)],10,'alu',(.28,0,0))
            for a in (-.24,-.06):
                m.lathe([(.045,.43),(.054,.525),(.047,.525),(.046,.50)],10,cream,(a,0,.04))
                m.lathe([(.045,.501),(.045,.503)],10,'wood',(a,0,.04))
                m.line([(a+.05,.51,.04),(a+.08,.51,.04),(a+.08,.46,.04),(a+.04,.46,.04)],.011,cream)
        self.k.wall(self(x-.52,y+.43,z),self(x+.52,y+.43,z),.26,.43,'wood')


class Estate(tk.Toys):
    def __init__(self,old):
        super().__init__(old,checks='off')
        self.grips = []
        self.loops = {}
        self.fixed = []
        self.copies = {}

    def _mesh(self,name,pos,art,role):
        super()._mesh(name,pos,art,role)
        v = self.models[-1][1]
        for mat,colour in [('boards',boards[1][1]),('metal',zinc[1]),('steel',rgb(105,112,108)),
                           ('corrugated',rgb(104,108,103)),('felt',rgb(78,82,79)),
                           ('concrete',rgb(143,139,127)),('wood',rgb(121,94,70))]:
            mask = (v['m']==MAT[mat]) & (v['uv'][:,1]!=0)
            v['uv'][mask] = np.rint((np.array(_coded(colour))/16+.5)*65535)

    def wall(self,a,b,half,depth,matter='steel'):
        assert half>0 and depth>0
        self.collision.append((a[[0,2]],b[[0,2]],half*M,a[1]-depth*M,a[1],bodies.MATTER[matter]))

    def hold(self,a,b,kind,n=None,width=0):
        normal = (0.,0.) if n is None else n[[0,2]]
        parts = np.linspace(a,b,math.ceil(np.linalg.norm(b-a)/4060)+1)
        for i,(p,q) in enumerate(zip(parts,parts[1:])):
            top = kind not in (h.LADDER,h.PIPE) or i==len(parts)-2
            self.grips.append((p,q,normal,kind,h.SOUND | (h.TOP if top else 0),width*M,h.NONE,0))

    def attach(self,key,p,art,role=3,angle=0,repeat=False):
        row = list(self.add[-1])
        j = len(self.things)+len(self.props)
        if row[6]==0:
            row[5] = j
        assert row[5]+row[6]==j
        if repeat and key in self.copies:
            r = self.copies[key].copy()
            r['p'] = p
            self.props.append(r)
        else:
            self._mesh('estate_'+key,p,art,role)
            if repeat:
                self.copies[key] = self.props[-1]
        self.props[-1]['yaw'] = round(angle/360*65536)%65536
        row[6] += 1
        self.add[-1] = tuple(row)

    def cable(self,key,a,b,pulley=False):
        if a[1]<b[1]:
            a,b = b,a
        m = Kit()
        m.R[2,2] = -1
        d = (b-a)/M
        m.bars(np.zeros(3),d,.032,'steel',caps=True)
        if pulley:
            m.bars(-.31*Y,d-.31*Y,.018,'steel')
            for i,c in enumerate((cream,blue,cream,red)):
                u = d*(.37+.04*i)-.31*Y
                v = u+horizontal(d)*.57
                m.quads([[u,v,v-.74*Y,u-.74*Y]],('fabric',c[1]),two=True)
                for at in (u,v):
                    m.bars(at-.05*Y,at+.05*Y,.023,'wood')
        self.attach(key,a,m)
        self.hold(a,b,h.LINE)

    def pack(self):
        # A fitting without moving parts is drawn with the nearest piece of working plant.
        if self.fixed:
            p = np.frombuffer(b''.join(self.points),'<f4').reshape(-1,4)[:,:3]
            base = len(self.sec.get(b'TPTS',b''))//16
            xy = np.array([p[row[3]-base] for row in self.add])[:,[0,2]]
            owned = [[] for _ in self.add]
            for key,pos,art,angle in self.fixed:
                ix = np.argmin(np.linalg.norm(xy-pos[[0,2]],axis=1))
                owned[ix].append((key,pos,art,angle))
            rows,props = self.add,self.props
            self.add,self.props = [],[]
            for r,extra in zip(rows,owned):
                j = r[5]-len(self.things)
                a = list(r)
                if r[6]:
                    # Only new furniture and contact-only rows are used here.
                    a[5] = len(self.things)+len(self.props)
                    self.props.extend(props[j:j+r[6]])
                self.add.append(tuple(a))
                for key,pos,art,angle in extra:
                    self.attach(key,pos,art,angle=angle)
        s = self.sec
        old = np.frombuffer(s[b'HOLD'],h.HOLD)
        a = np.concatenate((old,np.array(self.grips,h.HOLD)))
        c = ((a['a']+a['b'])[:,[0,2]]/8192).astype(int)
        ids = c[:,0]+128*c[:,1]
        s[b'HOLD'] = a[np.argsort(ids,kind='stable')].tobytes()
        s[b'HCEL'] = np.searchsorted(np.sort(ids),np.arange(129*129)).astype('<u4').tobytes()
        triangles = sum(len(t)//3 for _,v,t,scale in self.models)
        print('estate',len(self.props),'things',triangles,'triangles',len(self.collision),'walls',len(self.grips),'grips')
        print(Counter('chute spring lift swing tilt spin belt soft wind break switch way'.split()[r[1]] for r in self.add))
        if len(self.props)>900 or triangles>60000:
            raise ValueError('quarter budget')
        self.finish()
