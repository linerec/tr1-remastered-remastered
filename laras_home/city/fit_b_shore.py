"""run.py fit_b_shore OLD NEW. Kingsmere, below the coping.
Local axes in metres, x along a timber, y up, z to its right.
"""
from math import atan2, sin, cos, pi, hypot, ceil
from pathlib import Path
import os
import shutil
import struct
import sys
import tempfile
import numpy as np
from PIL import Image

import beach_plan as plan
import bodies
import fit_s_things as ft
from fit_s_things import MESH, THING, VERTEX
# Avoid importing pack (which builds vehicle models) for geometry checks.
CHNK = np.dtype([('c','3f4'),('r','f4'),('mesh','u4'),('things','2u4'),('cells','2u4'),
                 ('low','f4'),('high','f4'),('pad','u4')])
SOLID = np.dtype([('p','f4',(8,2)),('low','f4'),('high','f4'),('n','u4'),('layer','u4')])
FACE = np.dtype([('p','f4',(3,3)),('layer','u4')])
HOLD = np.dtype([('a','3f4'),('b','3f4'),('n','2f4'),('kind','u2'),('flags','u2'),
                 ('room','f4'),('owner','u4'),('pad','u4')])
LEDGE, LADDER, BEAM, ROPE = 0,2,6,7
TOP, HANDS, WET, SOUND, FITTING, NONE, PROP = 1,2,8,16,4,0xffffffff,1<<31
from kit import Kit, Ready, rgb
from mesh import MAT


S, M, B = 1024., 434., plan.K
PLAT = np.dtype([('a','3f4'),('b','3f4'),('half','f4'),('thick','f4'),('surface','u4'),('pad','3u4')])
OAK = ('wood',rgb(171,159,135))
TAR = ('wood',rgb(79,67,53))
IRON = ('steel',rgb(64,59,53))
RUST = ('rust',rgb(168,105,71))
WEED = ('weed',rgb(81,84,46))
PEARL = ('granite',rgb(200,185,156))
WHITE = ('paint',rgb(241,235,212))
RED = ('paint',rgb(202,52,36))
YELLOW = ('paint',rgb(255,193,37))
GREEN = ('paint',rgb(35,102,85))
BLUE = ('paint',rgb(41,82,106))
CORD = ('wood',rgb(189,157,101))
BRASS = ('metal',rgb(206,156,74))
STEEL = ('steel',rgb(165,172,168))
LIFE = ('plastic',rgb(240,78,22))
PAGES = {}


def sheets(old,new):
    """The ordinary poster grid addresses street pages 60 to 157.
    Use the six allocated layers. No material slot or shader needed.
    """
    from fit_s_shops2 import _bc7_mode6_level
    art = Path('build/street/job_b_mats/art')
    with (old/'street.tex').open('rb') as f:
        h = list(struct.unpack('<8I',f.read(32)))
        assert h[:2]==[0x54525453,1024] and h[3:5]==[2,11]
        base = h[2]
        levels = [[] for _ in range(11)]
        for key in ('groyne_plank','groyne_wet','hut_boards_white','hull_blue','hull_cream','wall_tide'):
            path = art/(key+'.png')
            if not path.exists():
                continue
            layer = base+len(levels[0])
            assert 60<=layer<=157
            PAGES[key] = ((layer-60)%14-7,(layer-60)//14)
            with Image.open(path) as im:
                q = np.asarray(im.convert('RGB').resize((1024,1024),Image.Resampling.LANCZOS),'f')/255
            q = np.where(q<=.04045,q/12.92,((q+.055)/1.055)**2.4)
            for pages in levels:
                c = np.where(q<=.0031308,q*12.92,1.055*q**(1/2.4)-.055)
                pixels = np.full((len(q),len(q),4),255,'u1')
                pixels[:,:,:3] = np.rint(255*c)
                pages.append(_bc7_mode6_level(pixels))
                if len(q)>1:
                    k = len(q)//2
                    q = q.reshape(k,2,k,2,3).mean((1,3))
        h[2] += len(levels[0])
        with (new/'street.tex').open('xb') as out:
            out.write(struct.pack('<8I',*h))
            for i,pages in enumerate(levels):
                size = max(1,256>>i)**2*16
                for _ in range(base):
                    out.write(f.read(size))
                for page in pages:
                    assert len(page)==size
                    out.write(page)
            shutil.copyfileobj(f,out)
    print('street pages',base,list(PAGES),flush=True)


def picture(k,pts,key,fallback,uv,ao=1.,two=False):
    if key in PAGES:
        x,y = PAGES[key]
        uv = np.clip(uv,.002,.998)*[1,-1]+[x,-y]
        k.quads([pts],'poster',uv=uv,ao=ao,two=two)
    else:
        k.quads([pts],fallback,ao=ao,two=two)


def ring(k,x,y,z,r,w,m,n=16):
    k.tube([(x+r*cos(a),y+r*sin(a),z) for a in np.arange(n)*(2*pi/n)],w,m,6,closed=True)


def line(k,a,b,sag,r,m=CORD,n=8):
    p = np.linspace(a,b,n+1)
    p[:,1] -= sag*4*np.linspace(0,1,n+1)*np.linspace(1,0,n+1)
    k.tube(p,r,m,5,cap=False)


class Model:
    """Geometry and the solver share the very same quantised frame."""
    def __init__(self,beach,name,uv,y=0.,angle=0.,near=52.,far=230.,matter='wood'):
        self.b,self.name,self.matter = beach,'shore_'+name,matter
        self.yaw = round(angle*32768/pi)%65536
        a = self.yaw*pi/32768
        self.axes = np.array([[cos(a),sin(a)],[sin(a),-cos(a)]])
        self.o = np.array([uv[0]*S,y*M,uv[1]*S])
        self.pair = (Kit(True),Kit(False))
        self.near,self.far = near,far
        self.parts = []
        beach.models.append(self)

    def point(self,x,y,z):
        dx,dz = np.array([x,z])@self.axes
        return self.o+np.array([dx,y,dz])*M

    def level(self,x,z):
        return self.b.sand(self.point(x,0,z)[::2]/S)-self.o[1]/M

    def floor(self,a,b,half,thick=.15,surface=1):
        self.b.plats.append((self.point(*a),self.point(*b),half*M,thick*M,surface,(0,0,0)))

    def grip(self,a,b,n=(0.,0.),kind=LEDGE,flags=TOP,room=65535.):
        p,q = self.point(*a),self.point(*b)
        normal = np.array(n)@self.axes
        if kind==LEDGE and (q-p)[::2]@[-normal[1],normal[0]]<0:
            p,q = q,p
        cut = max(1,ceil(np.linalg.norm(q-p)/(3.9*S))) if kind in (LEDGE,BEAM) else 1
        pts = np.linspace(p,q,cut+1)
        for u,v in zip(pts,pts[1:]):
            self.b.grips.append((u,v,normal,kind,flags,room,NONE,0))

    def solid(self,x,y,z,X,Y,Z,climb=False):
        assert x<X and y<Y and z<Z
        if not climb:
            self.parts.append(bodies.box(*(np.array([x,y,z,X,Y,Z])*M)))
        else:
            hull = np.zeros((),SOLID)
            hull['low'],hull['high'] = self.o[1]+np.array([y,Y])*M
            hull['p'][:4] = np.array([[x,z],[x,Z],[X,Z],[X,z]])@self.axes*M+self.o[::2]
            hull['n'],hull['layer'] = 4,FITTING
            self.b.solids.append(hull)

    def ladder(self,x,z,low,high,n):
        self.grip((x,low,z),(x,high,z),n,LADDER,TOP|WET)
        p = self.point(x,low,z)
        d = np.array(n)@self.axes
        self.b.ladders.append((p[0],p[2],atan2(d[1],d[0]),p[1],self.o[1]+high*M))


def fouling(k,x,y,z,rng,sign=1,scale=1):
    """A skirt of split weed blades, shells and white limpet cones."""
    if not k.fine:
        return
    for _ in range(6):
        a = x+scale*rng.uniform(-.13,.13)
        b = y+scale*rng.uniform(-.11,.16)
        w = rng.uniform(.012,.038)
        length = rng.uniform(.15,.52)
        bend = rng.uniform(-.1,.1)
        blade = [(a-w,b,z),(a+w,b,z),(a+bend+w*.6,b-length*.55,z+sign*.045),
                 (a+bend*.8,b-length,z+sign*.071)]
        k.quads([blade],('weed',rgb(*rng.choice([(95,94,46),(70,76,33),(111,107,50)]).tolist())),two=True)
    for _ in range(4):
        a,b = x+scale*rng.uniform(-.12,.12),y+scale*rng.uniform(-.17,.18)
        w = rng.uniform(.014,.038)
        q = [(a-w,b,z),(a,b+w,z),(a+w,b,z),(a,b-w,z)]
        for p,r in zip(q,q[1:]+q[:1]):
            k.poly([r,p,(a,b,z+sign*w*.9)][::sign],PEARL,ao=rng.uniform(.69,1.))


def crossing(i):
    # Keep both approaches clear of the angled boat flights and the
    # masonry shoulders of the drain. Sit midway between piles.
    return {0:4.5,4:6.3,6:4.5}.get(i,2.7)


def groynes(b):
    for i in range(7):
        (u,v),(U,V),length,_,_ = plan.groyne(i)
        a = atan2(V-v,U-u)
        m = Model(b,'groyne%d'%i,(u,v),angle=a,near=65,far=350)
        rng = np.random.default_rng(801+i)
        # The two fishing stairs project along the toe of the wall.
        start = 3.6 if i==0 else .45
        count = round(length/1.8)
        xs = np.r_[start,np.arange(3 if i==0 else 1,count+1)*1.8]
        h = np.array([b.base(u+B*x*cos(a),v+B*x*sin(a))/M+1.25 for x in xs])
        for j,(x,X,y,Y) in enumerate(zip(xs,xs[1:],h,h[1:])):
            wet = X>length-12
            m.floor((x,y,0),(X,Y,0),.13,2.35)
            m.grip((x,y,0),(X,Y,0),kind=BEAM,flags=TOP|(WET if wet else 0),room=.25*M)
            for s in (-1,1):
                m.grip((x,y,s*.125),(X,Y,s*.125),(0,s),flags=TOP|WET)
            # The far model uses the same silhouette, with no bolt geometry.
            for k in m.pair:
                d = rng.uniform(.115,.125) if k.fine else .125
                k.quads([[(x,y,d),(X,Y,d),(X,Y,-d),(x,y,-d)]],OAK,ao=.98)
                cuts = [0,.29,.57,.85,1.13,1.41,1.69,2.45] if k.fine else [0,.85,2.45]
                for r,t in zip(cuts,cuts[1:]):
                    wetwood = wet and r>=.57
                    for s in (-1,1):
                        z = s*(d+(.007*(int(t*10)%2) if k.fine else 0))
                        pts = [(x,y-t,z),(X,Y-t,z),(X,Y-r,z),(x,y-r,z)]
                        if k.fine:
                            top = .015+((j*3+int(r*3))%4)*.13
                            bot = top+(t-r)*.50
                            if not wetwood:
                                top,bot = .02+r*.45,min(.994,.02+t*.45)
                            picture(k,pts[::s],'groyne_wet' if wetwood else 'groyne_plank',
                                    WEED if wetwood else OAK,[(0,bot),(.90,bot),(.90,top),(0,top)][::s],
                                    [.72,.74,.94,.94][::s])
                            k.quads([[(x,y-r-.009,z+s*.004),(X,Y-r-.009,z+s*.004),
                                      (X,Y-r+.009,z+s*.004),(x,y-r+.009,z+s*.004)][::s]],TAR,ao=.54)
                        else:
                            k.quads([pts[::s]],WEED if wetwood else OAK,ao=.8)
                if j==0 or j==len(xs)-2:
                    for xp,yp in ((x,y),(X,Y)):
                        k.box(xp-.014,yp-2.41,-.125,xp+.014,yp,.125,TAR,'udfb')
        for j,(x,y) in enumerate(zip(xs,h)):
            end = j==len(xs)-1
            wet = x>=length-12
            top = y+(1.93 if end else rng.uniform(.025,.17))
            m.solid(x-.14,y-2.48,-.405,x+.14,top,-.125)
            for k in m.pair:
                if not k.fine and not end and j%2:
                    continue
                k.box(x-.14,y-2.48,-.405,x+.14,top,-.125,OAK,'d',ao=.84)
                if wet:
                    k.box(x-.144,y-2.43,-.41,x+.144,y-.56,-.121,WEED,'d',ao=.72)
                if k.fine:
                    k.box(x-.063,y-.66,-.424,x+.063,y-.08,-.405,IRON,'f')
                    for dy in (.19,.52):
                        k.tube([(x,y-dy,-.45),(x,y-dy,.16)],.031,RUST,6)
                    if wet:
                        fouling(k,x,y-.73,.16,rng)
                        fouling(k,x,y-.68,-.416,rng,-1)
                if end:
                    colour = RED if i%2==0 else GREEN
                    for l in range(4):
                        height = top-1.55+.38*l
                        k.box(x-.15,height,-.415,x+.15,height+.38,-.115,colour if l%2 else WHITE,'ud')
                    with k.at(x,top+.27,-.265,roll=45):
                        k.box(-.29,-.29,-.05,.29,.29,.05,WHITE)
                        k.box(-.239,-.239,-.062,.239,.239,.062,colour,'udlr')
            if end:
                m.grip((x-.14,top,-.405),(x+.14,top,-.405),(0,-1),flags=HANDS|WET)
        # A pair of short independent timber stair flights over the barrier.
        x = crossing(i)
        top = np.interp(x,xs,h)
        crossfall = (np.interp(x+.62,xs,h)-np.interp(x-.62,xs,h))/1.24
        for s in (-1,1):
            z = .43 if s<0 else .13
            n = max(2,round((top-m.level(x,s*1.9))/.18))
            y = min(m.level(x+offset,s*(z+.30*n)) for offset in (-.58,0,.58))
            # Run the stringers two risers into the bank at the windward toe.
            # The last tread still works if the mobile sand recedes.
            extra = 3 if s>0 else 1
            for j in range(n+extra):
                lo = z+.30*j
                hi = lo+.302
                level = top+(y-top)*(j+1)/(n+1)
                # Pick up the beam's slope at the landing and progressively
                # level the treads toward the foot. No high corner at the join.
                grade = crossfall*max(0.,1-(j+1)/(n+1))
                length2 = .62*hypot(1.,grade)
                for k in m.pair:
                    with k.at(x,level,0,roll=atan2(grade,1)*180/pi):
                        k.box(-length2,-.215,min(s*lo,s*hi),length2,0,max(s*lo,s*hi),OAK,'d',ao=.9)
                m.floor((x-.62,level-.62*grade,s*(lo+.15)),(x+.62,level+.62*grade,s*(lo+.15)),.151,.77)
            for off in (-.51,.51):
                for k in m.pair:
                    k.bars([(x+off,top-.21+off*crossfall,s*z)],[(x+off,level-.18,s*(z+.3*(n+extra)))],.14,TAR,.24)
            if s<0:
                for k in m.pair:
                    with k.at(x,top,0,roll=atan2(crossfall,1)*180/pi):
                        k.box(-.63,-.22,-.44,.63,0,-.12,OAK)
                m.floor((x-.62,top-.62*crossfall,-.28),(x+.62,top+.62*crossfall,-.28),.16,.39)


class Beach:
    def __init__(self,old):
        self.head,self.order,self.s = ft.load(old/'city.trc')
        self.names = self.s[b'PNAM'].decode().split('\0')[:-1]
        self.t = self.read('THNG',THING).copy()
        self.tags = np.asarray(self.names)[self.t['mesh']-self.head[3]]
        assert not any(n.startswith('shore_groyne') for n in self.names)
        self.p = self.read('PLAT',PLAT).copy()
        self.w = self.read('WALL',bodies.WALL).copy()
        self.mesh = self.read('MESH',MESH).copy()
        self.ch = self.read('CHNK',CHNK).copy()
        self.vtx = self.read('VERT',VERTEX)
        self.ix = self.read('INDX','u4')
        self.plats,self.grips,self.solids,self.ladders,self.walls = [],[],[],[],[]
        self.tail,self.models,self.slots = {b'VERT':[],b'INDX':[]},[],[]
        self.nv,self.nt = len(self.vtx),len(self.ix)
        self.actions = []
        self.front = 'front4_flight26' in self.names
        assert len(self.names)==self.head[4]-self.head[3]==len(self.s[b'BODY'])//48
        # Resolve the exact sand contract in a merged tree and in the worker tree.
        try:
            import fit_b_sand as sand
        except ImportError:
            import importlib.util
            path = Path('build/street/job_b_sand/sand_height.py')
            spec = importlib.util.spec_from_file_location('sand_height',path)
            sand = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(sand)
        self.base = sand.base_y
        self.sand = lambda uv:sand.sand_y(*uv)/M

        w = self.w
        ids = (abs(w['low']+4360)<1)&(w['a'][:,1]<139*S)&(w['a'][:,0]>328*S)&(w['a'][:,0]<350*S)
        ids &= abs(w['half']-(.31*M if self.front else .17*S))<1.
        v = w['a'][:,1]/S
        ids &= abs(w['a'][:,0]/S-np.interp(v,*np.array(plan._WALL).T))<1.
        j = np.flatnonzero(ids)
        j = j[np.argsort(v[j])]
        assert len(j)>18
        a,d = w['a'][j].astype(float)/S,(w['b'][j]-w['a'][j]).astype(float)
        d /= np.linalg.norm(d,axis=1)[:,None]
        self.edge = a+d[:,::-1]*[1,-1]*(.22*B if self.front else .17)
        self.terrain = self.read('HGHT','i2').reshape(1025,1025)

    def face(self,v):
        u = np.interp([v-.05,v,v+.05],self.edge[:,1],self.edge[:,0])
        d = np.array([u[2]-u[0],.1])
        return np.array([u[1],v]),d/np.linalg.norm(d)

    def cap(self,v):
        if not self.front:
            return .06
        p = self.face(v)[0]*2
        i,j = p.astype(int)
        x,z = p-[i,j]
        return np.array([1-x,x])@self.terrain[i:i+2,j:j+2]@[1-z,z]/M+.06

    def read(self,key,dtype):
        return np.frombuffer(self.s[key.encode()],dtype)

    def append(self,v,t):
        self.tail[b'VERT'].append(v.tobytes())
        self.tail[b'INDX'].append(t.astype('<u4').tobytes())
        self.nv += len(v)
        self.nt += t.size

    def replace(self,mi,lods):
        # No assumption about the previous step's base. Keep only live corners.
        row = self.mesh[mi]
        used = np.unique(np.concatenate([t.ravel() for t in lods]))
        v = self.vtx[used+row['base']]
        row['base'] = self.nv
        indices = []
        for j,t in enumerate(lods):
            row['first'][j],row['count'][j] = self.nt+sum(a.size for a in indices),t.size
            indices.append(np.searchsorted(used,t.ravel()))
        self.append(v,np.concatenate(indices))

    def action(self,m,kind,position):
        self.actions.append(struct.pack('<5fI',*m.point(*position),*m.axes[0],kind))

    def write_props(self):
        # Retired props supply placement slots so that all external THNG
        # references (finds, rooms, owner bits) retain their original indices.
        rows,parts,labels,hit = [],[],[],[]
        n = len(self.s[b'PART'])//32
        for group in self.groups():
            m = group[0]
            slot = min(self.slots,key=lambda i:np.linalg.norm(self.t[i]['p']-m.o))
            self.slots.remove(slot)
            obj = self.t[slot]
            labels.append(m.name)
            ready = []
            for lod in range(2):
                k = Kit(lod==0)
                for piece in group:
                    a = piece.axes@m.axes.T
                    o = piece.o-m.o
                    o[::2] = o[::2]@m.axes.T
                    with k.at(*(o/M),turn=atan2(a[1,0],a[0,0])*180/pi):
                        p,norm,mat,ao,uv,tri = piece.pair[lod].arrays()
                        k.parts.append((p@k.R/M+k.o,norm@k.R,mat,ao,uv,tri))
                ready.append(Ready(k.arrays()))
            scale = max(.0625,max(np.abs(r.arrays()[0]).max() for r in ready)/32000)
            lods = [r.finish(scale)[:2] for r in ready]
            row = np.zeros((),MESH)
            row['base'],row['scale'] = self.nv,scale
            points = []
            for j,(v,t) in enumerate(lods):
                row['first'][j],row['count'][j] = self.nt,t.size
                points.append(v['p'].astype(float)*scale)
                self.append(v,t+(self.nv-int(row['base'])))
            for key in ('first','count'):
                row[key][2] = row[key][1]
            p = np.vstack(points)
            row['c'] = (p.min(0)+p.max(0))/2
            row['r'] = np.linalg.norm(p-row['c'],axis=1).max()+2
            far = max(a.far for a in group)
            row['near'] = max(a.near for a in group)*M,far*M,0
            obj['mesh'],obj['p'],obj['yaw'] = self.head[4]+len(rows),m.o,m.yaw
            obj['scale'],obj['far'],obj['flags'],obj['tint'] = 4096,far*M,0,0xffffffff
            rows.append(row)
            start,count = self.ch['things'].T
            c = self.ch[np.flatnonzero((slot>=start)&(slot<start+count))[0]]
            radius = np.linalg.norm(row['c'])+row['r']
            c['r'] = max(c['r'],np.linalg.norm(m.o-c['c'])+radius)
            c['low'],c['high'] = min(c['low'],m.o[1]-radius),max(c['high'],m.o[1]+radius)
            boxes = []
            for piece in group:
                a = piece.axes@m.axes.T
                angle = atan2(a[1,0],a[0,0])*180/pi
                for shape,turn,share,half,mid in piece.parts:
                    q = piece.point(*(np.asarray(mid)/M))-m.o
                    q[::2] = q[::2]@m.axes.T
                    boxes.append((shape,angle+turn,share,half,q))
            assert len(boxes)<256
            if boxes:
                bodies.TABLE[m.name] = bodies.fixed(m.matter,*boxes)
                try:
                    body,p = bodies.tables({m.name:None})
                finally:
                    del bodies.TABLE[m.name]
                body['first'] += n
                hit.append(body.tobytes())
                parts.append(p.tobytes())
                n += len(p)
            else:
                hit.append(bytes(48))
            print(m.name,'near/far',row['count'][:2]//3,'parts',len(boxes))
        self.s[b'BODY'] = bytes(self.s[b'BODY'])+b''.join(hit)
        self.s[b'PART'] = bytes(self.s[b'PART'])+b''.join(parts)
        self.s[b'PNAM'] += b''.join(k.encode()+b'\0' for k in labels)
        self.ch['mesh'] += len(rows)
        at = self.head[4]
        self.s[b'MESH'] = np.concatenate([self.mesh[:at],np.array(rows,MESH),self.mesh[at:]]).tobytes()
        self.head[4] += len(rows)
        self.s[b'CHNK'] = self.ch.tobytes()
        self.s[b'THNG'] = self.t.tobytes()

    def groups(self):
        groups = [[m] for m in self.models]
        while len(groups)>len(self.slots):
            _,i,j = min((np.linalg.norm(a[0].o-b[0].o)+700*(len(a)+len(b)),i,j)
                        for i,a in enumerate(groups) for j,b in enumerate(groups)
                        if i<j and sum(len(m.parts) for m in a+b)<180)
            groups[i].extend(groups.pop(j))
        return groups

    def save(self,new):
        self.write_props()
        self.s[b'SBAY'] = b''.join(self.actions)
        self.order.append((b'SBAY',24))
        end = len(self.p)-int(self.read('SHIP','<u4')[0])
        self.s[b'PLAT'] = self.p[:end].tobytes()+np.array(self.plats,PLAT).tobytes()+self.p[end:].tobytes()
        self.s[b'WALL'] = self.w.tobytes()+np.array(self.walls,bodies.WALL).tobytes()
        self.s[b'LADR'] = bytes(self.s[b'LADR'])+np.asarray(self.ladders,'f').tobytes()
        self.s[b'CLMB'] = bytes(self.s[b'CLMB'])+np.asarray(self.solids,SOLID).tobytes()
        grips = np.array(self.grips,HOLD)
        if b'WGRP' in self.s:
            grips = np.concatenate([self.read('WGRP',HOLD),grips])
        else:
            self.order.extend([(b'WGRP',48),(b'WGCL',4)])
        cells = np.clip(((grips['a']+grips['b'])[:,::2]/8192).astype(int),0,127)@[1,128]
        order = np.argsort(cells,kind='stable')
        self.s[b'WGRP'] = grips[order].tobytes()
        self.s[b'WGCL'] = np.searchsorted(cells[order],np.arange(16385)).astype('<u4').tobytes()
        print('new PLAT CLMB LADR WGRP',len(self.plats),len(self.solids),len(self.ladders),len(self.grips))
        assert len(self.s[b'PLAT'])//48<60000
        self.head[0] = len(self.order)
        ft.save(new/'city.trc',self.head,self.order,self.s,{k:b''.join(v) for k,v in self.tail.items()})


def futtock(k,j,s,x,skew,y,z,tip):
    # A sawn oak frame. Carry one continuous grain up the curved knee
    # to a weather-broken end instead of tiling plank courses over it.
    stations = (0.,.17,.37,.61,1.) if k.fine else (0.,.37,1.)
    row = (j*5+s)%8
    v = .019+row*.114
    old = None
    for n,t in enumerate(stations):
        a = x+skew*t
        h = -.129+(y+.129)*t
        l = .72*z+(tip-.72*z)*(1-(1-t)**3.4)
        w = (.109-.023*t)*(.98+.09*cos(3*j))
        r = (.128-.031*t)*s
        u = .073+.82*t
        edge = t==1.
        ring_ = [(a-w,h-(.083 if edge else 0),l-r),(a+w,h,l-r),
                 (a+w,h-(.036 if edge else 0),l+r),(a-w,h+(.026 if edge else 0),l+r)]
        if n:
            for side in range(4):
                b = (side+1)%4
                points = [old[side],old[b],ring_[b],ring_[side]][::-s]
                if k.fine:
                    tex = 'groyne_wet' if h<.42 else 'groyne_plank'
                    picture(k,points,tex,OAK,[(last,v),(last,v+.084),(u,v+.084),(u,v)][::-s],
                            ao=.89+.09*sin(j*5))
                else:
                    k.quads([points],OAK)
        if edge:
            k.quads([ring_[::-s]],OAK,two=True)
        old,last = ring_,u


def wreck(b):
    # The surviving frames emerge from a single sprung keel in the sand
    # worker's basin. Pool level -2464. A clean, bleached landward face
    # under the rust stains. Cockles and bladderwrack on the heel only.
    m = Model(b,'ribs',plan.WRECK,-2464/M,atan2(1,.18),near=62,far=285)
    rng = np.random.default_rng(1873)
    ash = ('wood',rgb(215,207,185))
    for k in m.pair:
        k.box(-6.68,-.65,-.19,6.72,.036,.19,TAR,'d')
        k.box(-6.42,.03,-.145,6.62,.109,.145,WEED)
        for s in (-1,1):
            k.bars([(s*6.35,-.35,0)],[(s*7.1,1.35 if s>0 else .84,.05)],.26,ash,.26,caps=True)
    m.floor((-6.6,.105,0),(6.6,.105,0),.18,.74)
    m.grip((-6.52,.109,0),(6.52,.109,0),kind=BEAM,flags=TOP|WET,room=.29*M)
    for s in (-1,1):
        m.solid(min(6.36*s,7*s),-.45,-.15,max(6.36*s,7*s),1.3 if s>0 else .77,.17)
        last = None
        for j in range(18):
            x = -6.12+j*.719+rng.uniform(-.052,.052)
            width = 1.76*(1-(x/6.86)**2)**.7
            y = rng.uniform(.25,1.65)*(.81+.29*sin(j*.64+s))
            if (j+s*2)%6==2:
                y *= .18
            z = s*width
            tip = z+s*.23*y
            skew = x*.026+rng.uniform(-.12,.12)
            heel = (x,-.13,z*.78)
            head = (x+skew,y,tip)
            for k in m.pair:
                k.bars([(x,-.29,0)],[heel],.19,WEED,.19,caps=True)
                futtock(k,j,s,x,skew,y,z,tip)
                if k.fine:
                    k.tube([(x+skew*.63,y*.63-.048,tip*.979-s*.146),
                            (x+skew*.63,y*.63-.048,tip*.979+s*.15)],.033,IRON,7)
                    for l in range(3):
                        u = x+skew+.057*(l-1)
                        k.bars([(u,y-.07,tip)],[(u+.012,y+.021*(1+(j+l)%4),tip+s*.016)],.048,ash,.15,caps=True)
                    if y>.35:
                        t = .42/(y+.129)
                        flank = .72*z+(tip-.72*z)*(1-(1-t)**3.4)
                        fouling(k,x+skew*t,.29,flank+s*.088,rng,s,.53)
                if last and j not in (4,5,10,14):
                    k.bars([last],[(x,.08,z)],.17,WEED,.17,caps=True)
            last = (x,.08,z)
            m.solid(x+skew*.55-.11,-.23,tip-.12,x+skew*.55+.11,y,tip+.12)
            if y>.55:
                m.grip((head[0]-.11,y,tip+s*.1),(head[0]+.11,y,tip+s*.1),(0,s),flags=HANDS|WET)


def barge(b):
    # One coherent heel. All deck surfaces are inclined across the beam,
    # and PLAT uses the transformed ends of the same strips.
    y = b.sand(plan.BARGE)-.50
    m = Model(b,'barge',plan.BARGE,y,.16,near=85,far=340,matter='steel')
    angle = -10*pi/180
    steel = ('rust',rgb(153,98,76))
    dark = ('rust',rgb(88,64,52))
    salt = ('plating',rgb(139,137,122))
    rng = np.random.default_rng(1953)
    def pt(x,h,z):
        return x,h*cos(angle)-z*sin(angle),h*sin(angle)+z*cos(angle)
    h = 3.16
    sections = [(-7,1.18),(-5.6,2.07),(-4.,2.2),(3.8,2.2),(5.58,1.94),(6.93,.62)]
    for k in m.pair:
        with k.at(tilt=-10):
            for s in (-1,1):
                for i,((x,w),(X,W)) in enumerate(zip(sections,sections[1:])):
                    for l,r,mat in ((-.35,.94,WEED),(.94,1.82,dark),(1.82,h,steel)):
                        p,q = w-(h-l)*.14,W-(h-l)*.14
                        u,v = w-(h-r)*.14,W-(h-r)*.14
                        k.quads([[(x,l,s*p),(X,l,s*q),(X,r,s*v),(x,r,s*u)][::s]],mat,two=True)
                    k.bars([(x,h,s*w)],[(X,h,s*W)],.19,steel,.19,caps=True)
                    k.bars([(x,h-.34,s*(w-.039))],[(X,h-.34,s*(W-.039))],.055,salt,.21)
                    if k.fine:
                        for t in np.arange(0.,1.,1/ceil((X-x)/1.06)):
                            a,r = x+(X-x)*t,w+(W-w)*t
                            k.bars([(a,.17,s*(r-.39))],[(a,h,s*r)],.099,dark,.066)
                            for l in (1.21,1.95,2.4,2.74):
                                z = s*(r-(h-l)*.14)
                                k.tube([(a,l,z),(a,l,z+s*.079)],.033,IRON,6)
                            fouling(k,a,.94,s*(r-.22),rng,s)
                x,w = sections[0 if s<0 else -1]
                k.box(x-.09,-.32,-w,x+.09,h,w,steel)
                k.bars([(x,h,-w)],[(x,h,w)],.16,dark,.13)
            # Thick hatch coaming, lid folded back against the aft deck.
            for z in (-1.16,1.16):
                k.box(-2.15,h-.19,z-.075,2.15,h+.15,z+.075,dark)
            for x in (-2.12,2.12):
                k.box(x-.075,h-.19,-1.13,x+.075,h+.15,1.13,dark)
            k.box(-4.16,h+.075,-1.14,-2.14,h+.18,1.14,salt)
            k.box(-4.,.44,-1.96,4.,.911,1.96,('plating',rgb(117,90,69)),ao=.59)
            if k.fine:
                for j in range(11):
                    x = -3.7+j*.71
                    k.box(x-.02,.911,-1.91,x+.02,.922,1.91,IRON,'d')
                    for z in (-1.79,1.79):
                        k.bars([(x,.91,z)],[(x,h-.13,z*1.18)],.097,dark,.092,caps=True)
            for x0,x1,z0,z1 in [(-4,-2.09,-2.18,2.18),(2.09,3.8,-2.18,2.18),
                                 (-2.09,2.09,1.16,2.18),(-2.09,2.09,-2.18,-1.16)]:
                k.box(x0,h-.129,z0,x1,h,z1,steel)
            for a,c in ((0,1),(1,2),(3,4),(4,5)):
                x,w = sections[a]
                X,W = sections[c]
                k.quads([[(x,h,w),(X,h,W),(X,h,-W),(x,h,-w)]],steel,two=True)
            if k.fine:
                for j in range(8):
                    k.tube([(-2.012,.9+j*.31,-.31),(-2.012,.9+j*.31,.31)],.026,RUST,7)
                for z in (-.32,.32):
                    k.tube([(-2.01,.73,z),(-2.01,h+.16,z)],.04,IRON)
                for x in (-5.25,4.96):
                    for z in (-1.24,1.24):
                        k.lathe([(.16,0),(.13,.38),(.225,.39),(.225,.46)],9,IRON,(x,h,z))
                k.box(3.09,.86,-.54,3.54,1.07,.54,TAR)
                # Brass tide log in the forward shadows.
                k.tube([(3.26,1.18,-.32),(3.26,1.18,.32)],.108,BRASS,12)
                for z in (-.285,.285):
                    k.tube([(3.26,1.18,z-.028),(3.26,1.18,z+.028)],.128,IRON,10)
                k.bars([(5.25,h,.1)],[(5.92,h+2.03,.32)],.15,RUST,.16,caps=True)
                line(k,(5.9,h+1.94,.32),(3.1,h,1.82),.51,.021,IRON)
    for x0,x1,z0,z1 in [(-4,-2.09,-2.2,2.2),(2.09,3.8,-2.2,2.2),
                         (-2.09,2.09,1.16,2.2),(-2.09,2.09,-2.2,-1.16)]:
        x = (x0+x1)/2
        m.floor(pt(x,h,z0),pt(x,h,z1),(x1-x0)/2,.14)
    m.floor(pt(0,.911,-1.94),pt(0,.911,1.94),4,.47)
    # A boarding ladder hooked over the lower rubbing strake. It hangs
    # plumb despite the heel. The inside ladder goes down through the hatch.
    deck = pt(0,h,-2.2)[1]
    for k in m.pair:
        for x in (-.68,-.02):
            k.tube([(x,.61,-2.87),(x,deck+.39,-2.87),(x,deck+.48,-2.78),
                    (x,deck+.48,-2.49),(x,deck+.38,-2.4),(x,deck,-2.4)],.036,IRON,7)
        for rise in np.arange(.73,deck,.28):
            k.tube([(-.69,rise,-2.87),(-.01,rise,-2.87)],.032,RUST,7)
        k.box(-.74,deck-.031,-2.83,.04,deck+.19,-2.27,steel)
    m.floor((-.74,deck+.19,-2.55),(.04,deck+.19,-2.55),.28,.23)
    m.ladder(-.35,-2.90,.39,deck+.19,(0,-1))
    for x in (-3.96,3.75):
        m.solid(x-.064,.14,-2.27,x+.064,h-.06,1.96)
        for k in m.pair:
            with k.at(tilt=-10):
                k.box(x-.064,.14,-2.03,x+.064,h-.08,2.03,dark,ao=.49)
    for (x,w),(X,W) in zip(sections,sections[1:]):
        for s in (-1,1):
            p,q = pt(x,h+.09,s*w),pt(X,h+.09,s*W)
            m.grip(p,q,(0,s),flags=TOP|WET|SOUND)
            if s<0 and x==-4.:
                m.grip(p,pt(-.74,h+.09,-2.2),kind=BEAM,flags=TOP|WET,room=.19*M)
                m.grip(pt(.04,h+.09,-2.2),q,kind=BEAM,flags=TOP|WET,room=.19*M)
            else:
                m.grip(p,q,kind=BEAM,flags=TOP|WET,room=.19*M)
        cut = np.linspace(x,X,1+ceil((X-x)/.65))
        for a,c in zip(cut,cut[1:]):
            r = w+(W-w)*((a+c)*.5-x)/(X-x)
            for s in (-1,1):
                _,y,z = pt(0,h,s*r)
                m.solid(a,0,z-.106,c,y+.09,z+.106)
            if x>=3.8 or X<=-4.:
                m.floor(pt((a+c)/2,h,-r),pt((a+c)/2,h,r),(c-a)/2,h+.1)
    m.floor(pt(-3.15,h+.18,-1.14),pt(-3.15,h+.18,1.14),1.01,.24)
    # The heel means the horizontal offset at the room-side rung is
    # not the z offset on the lid. Evaluate its plane in world vertical.
    step = (h+.18+.39*sin(angle))/cos(angle)+.079
    for k in m.pair:
        k.box(-2.89,step-.15,-.764,-2.054,step,-.016,dark)
        if k.fine:
            for x in np.arange(-2.83,-2.07,.091):
                k.box(x-.025,step,-.735,x+.025,step+.007,-.043,IRON,'d')
    m.floor((-2.89,step,-.39),(-2.054,step,-.39),.374,.155)
    m.ladder(-1.99,-.39,.91,step,(1,0))
    for z in (-1.16,1.16):
        m.floor(pt(-2.15,h+.15,z),pt(2.15,h+.15,z),.075,.25)
        m.grip(pt(-2.07,h+.15,z),pt(2.07,h+.15,z),(0,-np.sign(z)),flags=TOP|SOUND)
    b.action(m,2,pt(3.26,1.18,0))


def flag(k,x,y,z,h,small=False):
    k.tube([(x,y,z),(x,y+h,z)],.038,WHITE,7 if k.fine else 4)
    a = .82 if small else 1.14
    for i,c in enumerate((RED,YELLOW)):
        def point(t,j):
            return [x-.29*a*t,y+h-.055-a*(j*.31+.095*t+.031*sin(t*8)),z+a*t]
        n = 7 if k.fine else 2
        k.quads([[point(t/n,i),point((t+1)/n,i),point((t+1)/n,i+1),point(t/n,i+1)]
                 for t in range(n)],c,two=True)
    if k.fine:
        k.tube([(x+.054,y+.14,z),(x+.054,y+h,z)],.007,CORD,4)
        k.tube([(x,y+h,z),(x,y+h+.08,z)],.057,BRASS,7)


def lifering(k):
    k.box(-.46,-.46,-.072,.46,.46,.0,WHITE,'b')
    if not k.fine:
        ring(k,0,0,.06,.31,.068,LIFE,9)
        return
    for j in range(8):
        a = (j//2)*pi/2 + (0 if j%2==0 else .29)
        b = (j//2)*pi/2 + (.29 if j%2==0 else pi/2)
        k.tube([(.31*cos(t),.31*sin(t),.083) for t in np.linspace(a,b,3 if j%2==0 else 8)],
               .072,WHITE if j%2==0 else LIFE,7,cap=False)
    ring(k,0,0,.07,.407,.012,CORD,24)
    k.box(-.38,-.51,-.06,.38,-.39,.015,BLUE)
    k.letters('KINGSMERE',0,-.485,.018,.067,WHITE,deep=.003,backs=False)


def hut(b):
    m = Model(b,'watch',plan.HUT,b.sand(plan.HUT),pi/2,near=72,far=350)
    deck = 3.62
    for x in (-2.11,0,2.11):
        for z in (-1.77,1.77):
            m.solid(x-.133,-.75,z-.133,x+.133,deck,z+.133)
    m.floor((-2.75,deck,0),(2.75,deck,0),2.42,.22)
    m.floor((-1.95,deck+3.19,0),(1.95,deck+3.19,0),.31,.14)
    m.solid(-1.65,deck,-1.32,1.65,deck+2.51,1.32,True)
    for s in (-1,1):
        # The braces span the bays between piles, leaving an open centre.
        m.solid(2.11*s-.061,.79,-1.7,2.11*s+.061,deck-.47,1.7)
        for a in (-1.,1.):
            p,q = sorted((.065*a,2.09*a))
            m.solid(p,.82,1.77*s-.05,q,deck-.42,1.77*s+.05)
    for s in (-1,1):
        m.grip((-2.75,deck,s*2.42),(2.75,deck,s*2.42),(0,s),flags=HANDS)
        m.grip((-1.9,deck+2.58,s*1.56),(1.9,deck+2.58,s*1.56),(0,s))
        m.floor((0,deck+3.2,0),(0,deck+2.58,s*1.56),1.92,.13)
        m.grip((s*2.75,deck,-2.42),(s*2.75,deck,2.42),(s,0),flags=HANDS)
    m.ladder(-.92,-2.51,.02,deck,(0,-1))
    m.grip((2.12,.22,1.99),(2.12,deck,1.99),(0,1),ROPE,TOP|WET)
    rail = [(-1.44,-2.38),(-2.7,-2.38),(-2.7,2.38),(2.7,2.38),(2.7,-2.38),(-.4,-2.38)]
    for (x,z),(X,Z) in zip(rail,rail[1:]):
        m.solid(min(x,X)-.036,deck,min(z,Z)-.036,max(x,X)+.036,deck+1.05,max(z,Z)+.036)
    for k in m.pair:
        rng = np.random.default_rng(873)
        for x in (-2.11,0,2.11):
            for z in (-1.77,1.77):
                k.box(x-.133,-.9,z-.133,x+.133,deck-.15,z+.133,TAR,'du')
                if k.fine:
                    k.box(x-.136,-.6,z-.136,x+.136,.52,z+.136,WEED,'du',ao=.74)
                    fouling(k,x,.43,z+.145,rng)
                    k.box(x-.15,deck-.68,z-.15,x+.15,deck-.59,z+.15,IRON)
            k.box(x-.114,deck-.43,-2.4,x+.114,deck-.15,2.4,TAR,'u')
        for s in (-1,1):
            z = 1.77*s
            k.bars([(-2.11,.84,z),(2.11,.84,z)],[(-.04,deck-.46,z),(.04,deck-.46,z)],.12,TAR,.105)
            k.bars([(2.11*s,.7,-1.77),(2.11*s,.7,1.77)],[(2.11*s,deck-.44,1.77),(2.11*s,deck-.44,-1.77)],.105,TAR,.11)
            k.box(-2.72,deck-.29,z-.09,2.72,deck-.16,z+.09,TAR)
        k.box(-2.75,deck-.16,-2.42,2.75,deck,2.42,OAK)
        k.rail([(x,deck,z) for x,z in rail],1.05,WHITE,post=1.39,bars=2,r=.027,post_r=.041)
        if k.fine:
            for z in np.arange(-2.36,2.42,.17):
                k.box(-2.75,deck,z-.006,2.75,deck+.009,z+.006,TAR,'dlrfb')
            with k.at(1.53,deck+.61,2.48):
                lifering(k)
            with k.at(-2.14,1.49,-1.96,turn=180):
                lifering(k)
            for j in range(4):
                ring(k,0,1.36,-1.98,.18+j*.031,.015,LIFE)
            k.tube([(0,1.49,-1.78),(0,1.65,-1.98),(0,1.6,-2.05)],.027,IRON,6)
            # Rescue board hangs under the joists clear of the ladder.
            with k.at(1.06,2.64,-1.945):
                rim = [(-1.3,-.12),(-1.13,-.23),(.82,-.265),(1.15,-.16),(1.33,0),(1.15,.16),(.82,.265),(-1.13,.23),(-1.3,.12)]
                k.poly([(u,v,-.07) for u,v in rim[::-1]],YELLOW)
                k.poly([(u,v,.07) for u,v in rim],YELLOW)
                k.line([(u,v,0) for u,v in rim],.028,YELLOW,.145,up=(0,0,1),closed=True)
                for u in (-.76,.67):
                    k.box(u-.044,-.25,-.087,u+.044,.72,.076,RED)
                with k.at(turn=180):
                    k.letters('RESCUE',.035,-.081,.071,.186,RED,deep=.004,backs=False)
                    for u in (.93,1.037):
                        k.box(u,-.194,.069,u+.042,.2,.079,RED)
                    for u in (-.54,.52):
                        k.tube([(u,-.091,.076),(u,-.072,.145),(u,.072,.145),(u,.091,.076)],.014,IRON,6)
            k.tube([(2.12,.22,1.99),(2.12,deck,1.99)],.027,CORD)
        for x in (-1.34,-.50):
            k.box(x-.046,-.42,-2.57,x+.046,deck+.84,-2.45,OAK)
            if k.fine:
                k.box(x-.06,deck-.32,-2.59,x+.06,deck-.19,-2.3,IRON)
        for y in np.arange(deck-.17,0,-.275 if k.fine else -.55):
            k.box(-1.32,y-.024,-2.555,-.52,y+.024,-2.465,OAK)
        with k.at(y=deck):
            k.box(-1.65,0,-1.32,1.65,2.49,1.32,WHITE,'du',ao=.76)
            for t,w,d in [(0,1.65,1.32),(180,1.65,1.32),(90,1.32,1.65),(-90,1.32,1.65)]:
                with k.at(turn=t):
                    for side in (-1,1):
                        x0,x1 = min(0,w*side),max(0,w*side)
                        picture(k,[(x0,0,d+.007),(x1,0,d+.007),(x1,2.5,d+.007),(x0,2.5,d+.007)],
                                'hut_boards_white',WHITE,[(0,1),(w/2.2,1),(w/2.2,0),(0,0)])
                        k.box(side*w-.05,0,d-.024,side*w+.05,2.49,d+.064,WHITE)
                    for x in ([-1.03,1.03] if t==180 else [-w*.44,w*.44]):
                        width = .82 if t==180 else .69*w
                        k.box(x-width/2,.95,d+.012,x+width/2,2.08,d+.046,BLUE,'b')
                        k.rect(x-width/2+.055,1.01,x+width/2-.055,2.025,d+.049,'glass')
                        if k.fine:
                            for dx in (-width/2,0,width/2):
                                k.box(x+dx-.026,.955,d+.049,x+dx+.026,2.09,d+.096,WHITE)
                            for y in (.95,1.68,2.08):
                                k.box(x-width/2-.05,y-.03,d+.046,x+width/2+.05,y+.03,d+.116,WHITE)
                    if t==180:
                        k.box(-.43,0,d+.018,.43,2.13,d+.092,GREEN)
                        k.rect(-.31,1.12,.31,1.96,d+.098,'glass')
                        k.box(.28,.86,d+.099,.35,.91,d+.18,BRASS)
                    if not t:
                        k.box(-1.41,.43,d+.014,1.41,.855,d+.083,RED)
                        if k.fine:
                            k.letters('LIFEGUARD',0,.53,d+.087,.236,WHITE,deep=.006,backs=False)
            k.gable(-1.65,1.65,-1.32,1.32,2.49,.66,'slate',over=.25,wall=WHITE,thick=.12)
            for s in (-1,1):
                k.box(-1.92,2.23,s*1.55-.062,1.92,2.384,s*1.55+.062,WHITE)
                for t in (-1.,1.):
                    xx = 1.89*t
                    k.bars([(xx,2.307,1.59*s)],[(xx,3.114,0)],.098,WHITE,.15,caps=True)
                k.quads([[(-1.9,3.036,0),(1.9,3.036,0),(1.9,2.248,1.57*s),(-1.9,2.248,1.57*s)]],WHITE,two=True)
            k.tube([(-1.951,3.144,0),(1.951,3.144,0)],.053,IRON,8)
            flag(k,2.49,0,1.99,4.38)


def boats(b):
    # The aftermost section is a broad transom. The stem rises as the strakes
    # come together. Each lap really stands proud of the strake below it.
    for i,(uv,angle,length,w,c) in enumerate(zip(plan.BOATS,(-.13,.08,.18,-.04,-.21),
            (4.18,4.63,3.78,4.24,4.48),(.77,.86,.74,.82,.85),(BLUE,WHITE,GREEN,RED,WHITE))):
        m = Model(b,'clinker%d'%i,uv,b.sand(uv),angle,near=42,far=185)
        L = length/2
        h = (.64,.70,.57,.69,.66)[i]
        grade = (m.level(1.13,0)-m.level(-1.13,0))/2.26
        bed = max(m.level(x,0)-x*grade for x in (-1.18,0,1.18))+.105
        def point(t,s,f,lap=0):
            width = w*max(0.,(1-t*t)*(.99-.34*t)+.22*(1-t))
            width *= (.24+.76*f**.62)
            x = L*t*(.9+.1*f)
            return x,bed+grade*x+h*f+(.17+.07*t)*t*t,s*(width+lap)
        for k in m.pair:
            steps = 12 if k.fine else 6
            ts = np.linspace(-1,1,steps+1)
            strakes = 6 if k.fine else 2
            for s in (-1,1):
                for j in range(strakes):
                    f,g = j/strakes,(j+1)/strakes
                    for a,d in zip(ts,ts[1:]):
                        pts = [point(a,s,f,.016),point(d,s,f,.016),point(d,s,g),point(a,s,g)]
                        if k.fine and i in (0,1,4):
                            key = 'hull_blue' if i==0 else 'hull_cream'
                            u = a%1
                            v = .78-f*.55
                            picture(k,pts[::s],key,c,[(u,v),(u+d-a,v),(u+d-a,v-.09),(u,v-.09)][::s],two=True)
                        else:
                            k.quads([pts[::s]],c if j else TAR,two=True,ao=.82+.16*g)
                        if k.fine and j:
                            k.quads([[point(a,s,f),point(d,s,f),pts[1],pts[0]]],TAR,two=True)
                path = [point(t,s,1) for t in ts]
                k.line(path,.073,OAK,.061)
                k.line([point(t,s,.88,.017) for t in ts],.037,(WHITE,BLUE,WHITE,WHITE,GREEN)[i],.046)
                if k.fine:
                    for t in ts[2:-1:2]:
                        k.line([point(t,s,f,-.026) for f in [0,.32,.7,1]],.046,TAR,.033)
            for a,d in zip(ts,ts[1:]):
                k.quads([[point(a,1,0),point(d,1,0),point(d,-1,0),point(a,-1,0)]],TAR,two=True)
            k.quads([[point(-1,1,0),point(-1,-1,0),point(-1,-1,1),point(-1,1,1)]],c,two=True)
            k.bars([point(1,1,0)],[np.array(point(1,1,1))+[.03,.105,0]],.072,TAR,.081,caps=True)
            for t in ((-.72,-.19,.4) if i%2 else (-.59,.23)):
                x,y,z = point(t,1,.73)
                with k.at(x,y,0,roll=atan2(grade,1)*180/pi):
                    k.box(-.115,0,-z,.115,.047,z,OAK)
            for x in (-1.18,1.18):
                level = bed+grade*x
                k.box(x-.115,level-.39,-.96,x+.115,level+.06,.96,TAR,'d')
            # Two spruce oars resting on the thwarts, painter tied to a low post.
            post = -L-.74
            y = m.level(post,.15)
            k.box(post-.08,y-.35,.07,post+.08,y+.53,.23,TAR)
            if k.fine:
                for s in (-1,1):
                    with k.at(-.26,bed+h*.73+.086,s*.19,turn=6*s+i-2,roll=atan2(grade,1)*180/pi):
                        k.tube([(-1.13,0,0),(.66,0,0)],.031,('wood',rgb(203,152,86)),6)
                        k.box(.59,-.018,-.077,1.18,.018,.077,OAK)
                        k.box(1.05,-.019,-.078,1.13,.019,.078,c)
                        k.tube([(-.45,0,0),(-.26,0,0)],.036,TAR)
                line(k,point(-1,1,.84),(post,y+.34,.15),.15,.019)
                k.tube([(post+.126*cos(t),y+.28+t*.004,.15+.126*sin(t)) for t in np.linspace(0,5*pi,34)],.016,CORD,4)
        m.solid(-L*.86,bed-.13,-.57*w,L*.76,bed+h*.76,.57*w)
        m.solid(post-.08,y-.18,.07,post+.08,y+.53,.23)
        for s in (-1,1):
            for a,d in zip(ts,ts[1:]):
                p,q = point(a,s,1),point(d,s,1)
                m.grip(p,q,(0,s),flags=TOP)
                m.floor(p,q,.05,.09)
        m.floor(point(-.85,0,.75),point(.76,0,.75),.54*w,.52)
        print('boat',i,'bed',round(bed,3),'slope',round(grade,3))


def haul(b):
    uv = plan.WINCH
    m = Model(b,'haul',uv,b.sand(uv),near=53,far=185,matter='steel')
    end = (plan.HAULWAY[1][0]-uv[0])/B
    for k in m.pair:
        k.box(-.63,-.56,-.74,.69,.124,.74,('granite',rgb(164,150,131)),'d')
        for s in (-1,1):
            with k.at(z=s*.44):
                k.box(-.45,.121,-.103,.46,.21,.103,IRON)
                k.bars([(-.37,.19,0),(.37,.19,0)],[(0,.83,0),(0,.83,0)],.104,GREEN,.131)
                k.tube([(0,.83,-.041),(0,.83,.041)],.34,IRON,14)
            for j in range(8):
                x = .62+(end-.62)*j/8
                X = .62+(end-.62)*(j+1)/8
                z = s*.71
                k.bars([(x,m.level(x,z)+.023,z)],[(X,m.level(X,z)+.023,z)],.19,TAR,.132,caps=True)
        k.tube([(0,.83,-.61),(0,.83,.61)],.092,RUST,9)
        k.tube([(0,.83,-.38),(0,.83,.38)],.242,CORD,14)
        if k.fine:
            k.tube([(.24*cos(a),.83+.24*sin(a),-.36+.72*a/(42*pi)) for a in np.linspace(0,42*pi,210)],.019,TAR,4,cap=False)
            for j in range(12):
                a = j*pi/6
                with k.at(0,.83,.498,roll=30*j):
                    k.box(.314,-.024,-.057,.37,.024,.011,RUST)
            y = m.level(1.59,0)+.12
            line(k,(.09,1.06,0),(1.59,y,0),.16,.018,IRON)
            ring(k,1.59,y-.049,0,.067,.016,RUST,10)
            k.box(1.49,y-.26,-.08,1.69,y-.101,.08,IRON,'d')
        for x in np.arange(.85,end,1.46):
            p,q = [(x,m.level(x,z)-.036,z) for z in (-1.03,1.03)]
            k.bars([p],[q],.17,TAR,.135,caps=True)
            if k.fine:
                for z in (-.71,.71):
                    y = m.level(x,z)
                    k.tube([(x,y,z),(x,y+.104,z)],.026,RUST,6)
    m.solid(-.49,-.28,-.56,.49,1.16,.56,True)
    m.floor((-.63,.124,0),(.69,.124,0),.74,.52)
    m.grip((0,1.16,-.42),(0,1.16,.42),(1,0),flags=TOP|SOUND)
    for s in (-1,1):
        for j in range(8):
            x = .62+(end-.62)*j/8
            X = .62+(end-.62)*(j+1)/8
            z = s*.71
            m.floor((x,m.level(x,z)+.09,z),(X,m.level(X,z)+.09,z),.095,.135)
    b.action(m,1,(0,.83,.61))


def taps(b):
    for i,uv in enumerate(plan.TAPS):
        # The final stair has a longer run than the old one. Set the wash
        # stand just outside the southern cheek, one clear duckboard away.
        if b.front:
            name = 'front4_flight'+str((26,44,58)[i])
            t = b.t[np.flatnonzero((b.tags==name)&(b.t['scale']!=0))[0]]
            a = t['yaw']*pi/32768
            along = np.array([cos(a),sin(a)])
            d = np.array([along[1],-along[0]])
            x = (b.p['b'][:,::2]-t['p'][::2])/M
            ids = (abs(x@along)<.1)&(abs(b.p['half']/M-1.45)<.02)&(x@d>5)&(x@d<20)
            toe = np.max(x[ids]@d)
            uv = t['p'][::2]/S+(d*(toe-.45)-along*2.24)*B
        m = Model(b,'tap%d'%i,uv,b.sand(uv),pi/2,near=24,far=105,matter='stone')
        print('tap',i,*np.round(uv,4))
        for k in m.pair:
            k.box(-.594,-.34,-.19,.594,.055,1.22,'concrete','d')
            k.box(-.18,.036,-.134,.18,1.02,.15,PEARL,'d',bevel=.038)
            k.box(-.538,.056,.161,.538,.061,1.173,IRON,'dlrfb')
            if k.fine:
                for j in range(11):
                    z = .176+j*.09
                    k.box(-.524,.061,z,.524,.092,z+.071,OAK,'d')
                k.box(-.154,.42,.148,.154,.626,.164,BLUE)
                for caption,y,h in [('FOOT WASH',.553,.030),('NO DRINKING',.475,.024)]:
                    k.letters(caption,0,y,.166,h,WHITE,deep=.002,backs=False)
                k.tube([(0,.82,.14),(0,.82,.37),(0,.78,.432),(0,.723,.432)],.028,'chrome',10)
                k.tube([(0,.826,.286),(0,.917,.286)],.037,BRASS,9)
                k.tube([(0,.904,.286),(0,.933,.286)],.052,BLUE,9)
            else:
                k.box(-.034,.76,.149,.034,.842,.455,STEEL)
        m.solid(-.18,-.19,-.135,.18,1.02,.15)
        m.floor((0,.09,.146),(0,.09,1.221),.585,.28)
        m.grip((-.16,1.02,.15),(.16,1.02,.15),(0,1))
        b.action(m,0,(0,.72,.432))


def swim(b):
    for i,uv in enumerate(plan.FLAGS):
        m = Model(b,'flag%d'%i,uv,b.sand(uv),near=33,far=240)
        for k in m.pair:
            k.box(-.064,-.37,-.064,.064,.61,.064,OAK)
            flag(k,0,.42,0,2.34,True)
        m.solid(-.057,-.3,-.057,.057,2.76,.057)
        m.grip((0,.38,0),(0,2.75,0),kind=ROPE,flags=WET|HANDS)
    sea = -2560/M+.065
    m = Model(b,'float',plan.RAFT,sea,near=50,far=310)
    for k in m.pair:
        for z in (-1.32,1.32):
            k.tube([(-1.96,-.061,z),(1.96,-.061,z)],.376,BLUE,10)
            k.box(-2,.24,z-.12,2,.43,z+.12,TAR)
        k.box(-2.03,.43,-1.8,2.03,.56,1.8,OAK)
        for z in (-1.78,1.78):
            k.box(-2.06,.35,z-.06,2.06,.57,z+.06,WHITE)
        for z in (-.41,.41):
            k.tube([(-1.63,.55,z),(-1.63,1.27,z),(-1.76,1.38,z),(-2.06,1.38,z),(-2.16,1.26,z),(-2.16,-1.98,z)],.036,STEEL)
        for y in np.arange(-1.84,.56,.29):
            k.box(-2.234,y-.017,-.41,-2.113,y+.017,.41,OAK)
        if k.fine:
            for x in np.arange(-1.95,2,.17):
                k.box(x-.005,.56,-1.78,x+.005,.568,1.78,TAR,'d')
            line(k,(1.51,.31,1.36),(.26,-5.5,2.54),.79,.024,IRON)
        k.box(-.68,.559,-.39,.27,.756,.39,BLUE)
        k.box(.04,.559,-.31,1.79,.86,.31,BLUE)
        k.box(-.29,.855,-.28,3.34,.95,.28,WHITE)
        k.box(2.95,.95,-.28,3.32,.958,.28,RED)
    m.floor((-2.04,.56,0),(2.04,.56,0),1.81,.63)
    m.floor((-.68,.756,0),(-.29,.756,0),.39,.2)
    m.floor((-.29,.95,0),(3.34,.95,0),.28,.225)
    m.ladder(-2.16,0,-1.86,.56,(-1,0))
    m.grip((3.34,.95,-.28),(3.34,.95,.28),(1,0))
    for s in (-1,1):
        m.grip((-2,.56,1.81*s),(2,.56,1.81*s),(0,s),flags=TOP|WET)
        m.grip((2*s,.56,-1.81),(2*s,.56,1.81),(s,0),flags=TOP|WET)
    for i,uv in enumerate(plan.BUOYS):
        bell = i==2
        m = Model(b,'buoy%d'%i,uv,sea,near=35,far=260,matter='steel')
        r = .59 if bell else .255
        for k in m.pair:
            k.lathe([(r*.52,-r*.69),(r,0),(r*.8,r*.66),(r*.38,r*.91)],10 if k.fine else 7,RED)
            k.lathe([(r*1.01,0),(r*.94,r*.22)],10 if k.fine else 7,WHITE,cap=False)
            if bell:
                for side in (-1,1):
                    k.bars([(0,.37,side*.32)],[(0,1.56,side*.11)],.061,IRON)
                k.lathe([(.21,.96),(.16,1.04),(.083,1.26),(.038,1.3)],10,BRASS)
                k.tube([(0,1.26,0),(0,1.51,0)],.026,BRASS)
                k.box(-.16,1.51,-.16,.16,1.68,.16,WHITE)
        m.solid(-r*.73,-r*.66,-r*.73,r*.73,r*.87,r*.73)
        if bell:
            b.action(m,4,(0,1.06,0))
            m.grip((0,.51,-.32),(0,.51,.32),(1,0),flags=TOP|WET|SOUND)


def drain(b):
    # Recess the door into the sea face of the old abutment. The barrel
    # ends at the blind throat against the original retaining wall.
    from kit import rect,arch
    uv,d = b.face(plan.DRAIN[1])
    m = Model(b,'outfall',uv,b.sand(uv)+.08,atan2(d[1],d[0]),near=47,far=210,matter='brick')
    lip = 4.27
    y = max([m.level(0,z) for z in np.arange(.62,lip,.22)])+.028
    rise = max(.05,(y-min(m.level(x,lip+1.67) for x in (-.94,0,.94)))/6)
    inside = arch(0,-.11,2.31,2.37,.76,14)
    for k in m.pair:
        with k.at(y=y):
            k.plate(rect(0,-.83,3.54,3.64),[inside],.05,lip,'rustic',edge=True,reveal='brick_dark',open_=True)
            k.box(-1.81,2.745,.0,1.81,2.91,lip+.1,PEARL)
            k.box(-1.13,-.4,.55,1.13,2.33,.76,'brick_dark',ao=.38)
            k.box(-1.19,-.61,.48,1.19,0,lip+.08,'cobbles','d',ao=.7)
            for s in (-1,1):
                with k.at(1.77*s,0,.14):
                    k.box(-.4,-.65,0,.4,2.1,3.71,'rustic','d',ao=.78)
                    k.box(-.45,2.10,0,.45,2.24,3.76,PEARL)
                    k.box(-.42,-.62,0,.42,.56,3.74,WEED,'d',ao=.67)
            # Iron leaf seized back on the right jamb. At the latch the
            # player's line through the left half is a clear 1.55 metres.
            with k.at(1.088,.03,lip-.13,turn=-71):
                k.box(-1.67,0,-.046,0,1.69,.046,IRON)
                if k.fine:
                    for u in np.arange(-1.6,0,.19):
                        k.box(u,0,-.07,u+.04,1.66,.07,RUST)
                    for v in (.21,1.41):
                        k.box(-1.71,v,-.085,.07,v+.081,.085,RUST)
                    ring(k,-1.41,.91,.13,.114,.021,RUST)
            if k.fine:
                for j in range(14):
                    a,c = pi*j/14+.008,pi*(j+1)/14-.008
                    pts = [(r*cos(t),1.5+h*sin(t),lip+.047) for t,r,h in
                           [(a,1.155,.76),(a,1.46,1.061),(c,1.46,1.061),(c,1.155,.76)]]
                    k.poly(pts,('brick_red',rgb(166,125,99)),ao=.78+.14*sin(j*27))
                for s in (-1,1):
                    for j in range(8):
                        k.box(min(s*1.15,s*1.46),.19*j,lip,max(s*1.15,s*1.46),.19*j+.18,lip+.05,'brick_dark')
                    k.tube([(s*1.32,1.31,lip+.1),(s*1.32,.29,lip+.1)],.037,RUST)
                    for j in range(6):
                        fouling(k,s*(1.31+j*.09),.54,lip+.064,k.r)
                for x in np.arange(-.87,.99,.23):
                    k.box(x,.27,.76,x+.041,1.78,.79,IRON,ao=.33)
                k.box(-1.14,.14,.78,-.53,.33,1.11,'brick_red')
                k.box(-1.11,.33,.83,-.56,.54,1.08,IRON)
                k.box(-1.12,.54,.84,-.77,.601,1.105,BRASS)
                k.box(-.23,.002,.78,.21,.013,lip+.14,'water','dlrbf')
            # First few metres of the sill go gently down to sand.
            for i in range(5):
                z = lip+.07+i*.32
                k.box(-1.14,-max(.94,7*rise),z,1.14,-(i+1)*rise,z+.322,PEARL,'d')
    for s in (-1,1):
        m.solid(min(1.14*s,2.17*s),y-.6,.27,max(1.14*s,2.17*s),y+2.14,lip-.31,True)
        m.floor((s*1.99,y+2.24,.17),(s*1.99,y+2.24,3.91),.224,.15)
        m.grip((s*1.91,y+2.24,3.91),(s*2.21,y+2.24,3.91),(0,1))
    for x,z in ((.67,2.79),(.84,3.30),(1.,3.85)):
        m.solid(x-.15,y,z-.31,x+.15,y+1.72,z+.31)
    m.solid(-1.13,y,.54,1.13,y+2.32,.76)
    m.floor((0,y,.54),(0,y,lip+.09),1.15,.62)
    m.floor((0,y+2.91,.05),(0,y+2.91,lip+.12),1.79,.596)
    for i in range(5):
        z = lip+.07+i*.32
        m.floor((0,y-rise*(i+1),z),(0,y-rise*(i+1),z+.32),1.14,.7)
    m.grip((-1.75,y+2.91,lip+.11),(1.75,y+2.91,lip+.11),(0,1))
    b.action(m,3,(-.65,y+.545,1.034))


def wall(b):
    # Tidal salts, wet bottom courses and battered piers over the measured
    # outer face. Retain the front worker's granite coping and stair returns.
    for lo in range(1,81,10):
        uv,d = b.face(lo)
        m = Model(b,'stone%d'%lo,uv,angle=atan2(d[1],d[0]),near=43,far=285,matter='stone')
        def node(v):
            p,dir_ = b.face(v)
            level = b.sand(p+np.array([dir_[1],-dir_[0]])*B*.62)
            q = (p-uv)@m.axes.T/B
            return q,np.array([dir_[1],-dir_[0]])@m.axes.T,level
        div = np.linspace(lo,lo+10,8)
        for a,c in zip(div,div[1:]):
            for k in m.pair:
                def vertex(t,h):
                    q,n,y = node(t)
                    z = (.49-.052*(h-y)) if b.front else .145
                    x,z = q+n*z
                    return x,h,z
                y1,y2 = node(a)[2],node(c)[2]
                for u,v in ((-.42,.27),(.27,1.18),(1.18,2.62)):
                    pts = [vertex(a,y1+u),vertex(c,y2+u),vertex(c,y2+v),vertex(a,y1+v)]
                    picture(k,pts,'wall_tide',WEED if u<1 else PEARL,
                            [(0,.89-u/3.5),(.964,.89-u/3.5),(.964,.89-v/3.5),(0,.89-v/3.5)],ao=.89)
        for v in np.arange(3.45,84,9*B):
            if not lo<=v<lo+10 or min(abs(v-x) for x in (8,10,12,21,26,32.5,39,44,50.5,52.75,58,64,70,72,74,76))<1.1:
                continue
            (x,z),_,y = node(v)
            z += .32 if b.front else .083
            top = b.cap(v)-.22
            for k in m.pair:
                k.box(x-.29,y-.61,z-.31,x+.29,top,z+.28,'rustic','db')
                k.box(x-.34,top-.21,z-.34,x+.34,top+.031,z+.34,PEARL,'b')
                k.box(x-.31,y-.61,z-.28,x+.31,y+1.09,z+.306,WEED,'db',ao=.74)
                if k.fine:
                    for h in np.arange(y+1.03,top-.25,.385):
                        k.box(x-.298,h,z+.279,x+.298,h+.018,z+.292,TAR,'ubd',ao=.55)
            m.solid(x-.29,y-.46,z-.24,x+.29,top,z+.29)
            m.grip((x-.3,top,z+.33),(x+.3,top,z+.33),(0,1),flags=HANDS)
    for i,(_,v) in enumerate(plan.LIFE_RINGS[:-1]):
        uv,d = b.face(v)
        # The v73 ring belongs on the seaward cheek of the boat stair.
        z = 2.84 if v==73 else .62
        m = Model(b,'ring%d'%i,uv,angle=atan2(d[1],d[0]),near=31,far=150,matter='steel')
        y = m.level(0,z)
        top = b.cap(v)
        for k in m.pair:
            with k.at(0,y+1.33,z):
                lifering(k)
                k.box(-.07,-.47,-.54,.07,.44,-.062,TAR)
            if v!=73:
                x = .93
                k.box(x-.11,top-.67,-.1,x+.11,top-.34,.34,RUST)
                with k.at(x,top-.58,.421):
                    ring(k,0,0,0,.144,.027,IRON,10)
                k.tube([(x,top-.68,.48),(x+.016,top-1.1,.63),(x,y+.36,.71)],.032,CORD)
                if k.fine:
                    for h in np.arange(y+.53,top-1.11,.53):
                        k.tube([(x,h,.69),(x,h+.079,.69)],.053,CORD)
        m.solid(-.45,y+.87,z-.069,.45,y+1.79,z+.09)
        if v!=73:
            m.grip((.93,y+.36,.71),(.93,top-.71,.48),(0,1),ROPE,TOP|WET)
        m.grip((-.38,y+1.79,z),(.38,y+1.79,z),(0,1),flags=HANDS|SOUND)


def rail_patch(b,v,half):
    uv,d = b.face(v)
    m = Model(b,'return%d'%round(v),uv,b.cap(v),atan2(d[1],d[0]),near=34,far=185,matter='steel')
    for k in m.pair:
        for h in (.15,.55,1.03):
            k.box(-half,h,-.088,half,h+.046,-.039,WHITE)
        for x in np.linspace(-half,half,11 if k.fine else 4):
            k.box(x-.016,0,-.082,x+.016,1.046,-.046,WHITE)
    m.solid(-half,0,-.09,half,1.07,-.03)


def retire(b):
    # Physical deck, light, static prism and all grip layers of the two
    # composite landmarks. Do not change a single THNG or PRSM address.
    u,v = b.t['p'][:,::2].T/S
    coastal = (u>329)&(u<359)&(v>2)&(v<82)
    removed = coastal & np.isin(b.tags,['wreck_ribs','wreck_barge','ride_beached','boat_row',
                                         'nod_drowned_halt','nod_stilt_house'])
    assert removed.sum()>=9
    if b.front:
        piles = np.char.startswith(b.tags,'front4_pile_') & coastal
        for q in b.t['p'][piles][:,::2]:
            w = b.w
            mask = (abs(w['half']-.205*M)<1)&(np.linalg.norm((w['a']+w['b'])/2-q,axis=1)<M)
            w['low'][mask],w['high'][mask] = -32000,-31995
        removed |= piles
        removed |= coastal & np.char.startswith(b.tags,'front4_ladder') & (v>21)
        for z,r in ((23.39,.69),(45.42,.69),(77.04,.69),(31.01,.92)):
            rail_patch(b,z,r)
    else:
        # On the provisional base the old rusty wall ladders and fenders
        # are baked directly into the static street chunk.
        for ix in (160,161,162):
            mi = b.ch[ix]['mesh']
            row = b.mesh[mi]
            centre = np.array([336*S,26000.,(ix%16+.5)*32768])
            lods = []
            for a,n in zip(row['first'],row['count']):
                ind = b.ix[a:a+n].reshape(-1,3)
                verts = b.vtx[ind+row['base']]
                p = (verts['p'].mean(axis=1)*row['scale']+centre)/[S,M,S]
                x,y,z = p.T
                near = (abs(x-np.interp(z,b.edge[:,1],b.edge[:,0]))<.52)&(z>1)&(z<82)
                ladders = (abs(z-23.39)<.32)|(abs(z-44.45)<.32)|(abs(z-77.04)<.32)
                mat = verts['m'][:,0]
                cut = near & (((mat==MAT['rust'])&ladders)|(mat==MAT['wood']))
                lods.append(ind[~cut])
            if lods[0].size<row['count'][0]:
                b.replace(mi,lods)
    lad = b.read('LADR','f').reshape(-1,5)
    a,z = lad[:,:2].T/S
    cut = (z>20)&(z<80)&(abs(a-np.interp(z,*np.array(plan._WALL).T))<1)
    b.s[b'LADR'] = lad[~cut].tobytes()
    print('retire ladders',lad[cut,:2]/S)
    for key in ('HOLD','WGRP'):
        if key.encode() not in b.s:
            continue
        h = b.read(key,HOLD).copy()
        x,z = h['a'][:,::2].T/S
        bad = np.isin(h['owner'],np.flatnonzero(removed)+PROP)
        bad |= (h['kind']==LADDER)&(z>20)&(z<80)&(abs(x-np.interp(z,*np.array(plan._WALL).T))<1.)
        bad |= (x>332)&(x<341)&(z>28.2)&(z<32.36)&(h['a'][:,1]>0)
        if key=='HOLD':
            # Preserve ordinal references to the original grip table.
            for field in ('a','b'):
                h[field][bad,1] = -32000
            h['owner'][bad] = NONE
        else:
            h = h[~bad]
        print('retire',key,bad.sum())
        b.s[key.encode()] = h.tobytes()
    lamp = b.read('LAMP','f').reshape(-1,8).copy()
    for name,x,y,z in (('nod_stilt_house',0,2.6,2.6),('nod_drowned_halt',-3.3,2.7,-.9)):
        obj = b.t[np.flatnonzero(b.tags==name)[0]]
        a = obj['yaw']*pi/32768
        p = obj['p']+np.array([x*cos(a)+z*sin(a),y,x*sin(a)-z*cos(a)])*M
        ids = (np.linalg.norm(lamp[:,[0,2]]-p[::2],axis=1)<.25*M) & (abs(lamp[:,3]/M-(8 if name=='nod_stilt_house' else 9))<.1)
        print(name,'lamps',ids.sum())
        if name=='nod_stilt_house':
            lamp[ids,:3] = plan.HUT[0]*S,(b.sand(plan.HUT)+5.38)*M,plan.HUT[1]*S
        else:
            lamp[ids,3:] = 0
    b.s[b'LAMP'] = lamp.tobytes()
    p = b.p
    x,z = p['a'][:,::2].T/S
    gone = np.zeros(len(x),bool)
    for X,Z,r in ((339.27,32.16,3.8),(337.46,30.45,.75),(352.83,50.50,1.2)):
        gone |= (abs(x-X)<.32)&(abs(z-Z)<.32)&(abs(p['half']/M-r)<.15)
    # Some front4 bases mirror both lookout rows before the liner cut.
    assert 3<=gone.sum()<=5, p[gone]
    print("retired platforms",gone.sum())
    # Reuse physically empty rows below the sea bed. A zero-length PLAT
    # would cause division by zero in floor_at.
    p['a'][gone,1] = p['b'][gone,1] = -30000
    p['half'][gone] = 1
    prism = b.read('PRSM',[('first','u4'),('n','u4'),('low','f4'),('high','f4')]).copy()
    ring_ = b.read('RING','f').reshape(-1,2)
    ids = np.flatnonzero((prism['n']==4)&(abs(prism['high']-3*M)<3))
    for j in ids:
        a,n = int(prism['first'][j]),int(prism['n'][j])
        q = ring_[a:a+n].mean(0)/S
        if np.linalg.norm(q-[339.11,30.3])<2:
            print('retire cabin prism',q)
            prism['low'][j],prism['high'][j] = -32000,-31995
    b.s[b'PRSM'] = prism.tobytes()
    for key,dt in [('CLMB',SOLID),('STEP',FACE)]:
        rows = b.read(key,dt)
        xy = rows['p'][:,0] if key=='CLMB' else rows['p'].mean(1)[:,::2]
        x,z = xy.T/S
        bad = ((x>331.55)&(x<341)&(z>28)&(z<32.55))|((x>349)&(x<358)&(z>48)&(z<52.5))
        bad |= ((x>348)&(x<356)&(z>38)&(z<50))|((x>342)&(x<348)&(z>17)&(z<27))
        bad |= (x>336.05)&(x<344.5)&(z>63)&(z<73.35)
        if key=='STEP':
            bad &= rows['p'][:,:,1].mean(1)<-M
        if bad.any():
            print('retire',key,bad.sum())
            b.s[key.encode()] = rows[~bad].tobytes()
    # Keep the piano and its light out of the winch cable.
    for name,uv in [('nod_beach_piano',(340.5,78.4))]:
        for i in np.flatnonzero(b.tags==name):
            b.t['p'][i] = (uv[0]*S,(b.sand(uv)+.03)*M,uv[1]*S)
    b.slots = list(np.flatnonzero(removed))
    skip = b.read('CFIT','u4')
    b.s[b'CFIT'] = skip[~np.isin(skip,b.slots)].tobytes()
    print('retired slots',len(b.slots),b.tags[removed])
    b.t['mesh'][removed] = b.head[4]  # replaced below or assigned the empty body
    b.t['far'][removed] = b.t['scale'][removed] = 0


def main(old,new):
    if old.resolve()==new.resolve():
        raise ValueError('different output directory required')
    new.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=new) as temp:
        out = Path(temp)
        b = Beach(old)
        print('base',old,'front4',b.front,flush=True)
        retire(b)
        sheets(old,out)
        for build in (groynes,wreck,barge,hut,boats,haul,taps,swim,wall,drain):
            build(b)
        b.save(out)
        for name in ('street.tex','city.trc'):
            os.replace(out/name,new/name)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:3]))

