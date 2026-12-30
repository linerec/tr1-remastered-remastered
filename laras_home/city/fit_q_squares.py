"""run.py fit_q_squares OLD NEW. Hard standings, the packet quay and Exchange Square.

Plan positions are in blocks. All work within a site is in metres, y up.
Paint, drains and stone bands replace terrain, including in the distance.
"""
from collections import defaultdict
from pathlib import Path
import math
import random
import sys

import numpy as np
from PIL import Image, ImageDraw
import shapely as sh
from scipy import ndimage as nd

import addcar
import bodies
import cars
import traffic as tr
from pack import CHNK, MESH, THING, VERTEX
from web.trc import PLAT, PRISM
from toykit import TOY, GAP
from q_paths import patch

M = 434
B = 1024/M
CELL = B/4
FLIP = np.array([1, 1, -1])
GROUND = 'asphalt asphalt_old setts paving granite concrete yorkstone cobbles'.split()


def quests():
    for path in sorted((Path(__file__).resolve().parents[1]/'quests').glob('*.quest')):
        if '.ko.' in path.name:
            continue
        for line in path.read_text(encoding='utf-8-sig').splitlines():
            key, _, value = line.partition(';')[0].partition('=')
            key = key.strip()
            if key not in ('area', 'near', 'at', 'cast', 'mark', 'put'):
                continue
            words = value.split()[int(key in ('cast', 'mark')):]
            try:
                x,z = map(float, words[:2])
                u,v = map(float, words[2:4]) if key == 'area' else (x,z)
            except ValueError:
                continue
            if z >= 488 and v >= 488:
                yield sh.box((min(x,u)+180)*B, (min(v,z)-488)*B,
                             (max(x,u)+180)*B, (max(z,v)-488)*B).buffer(2.2)


def routes(sec):
    for a,b,pt,line,unit in ((b'WPNT',b'WWAY',tr.STEP,tr.WAY,8),
                             (b'TPNT',b'TLAN',tr.POINT,tr.LANE,1)):
        p = np.frombuffer(sec[a],pt)
        xy = np.column_stack((p['x'],p['z'])).astype(float)*unit/M
        for r in np.frombuffer(sec[b],line):
            i,n = int(r['first']),int(r['count'])
            if n >= 2:
                yield a,xy[i:i+n],i


def keep_clear(sec, head, names, mesh):
    """A quarter-block plan for finding room. White spaces between
    shutter and kerb and all the moving machinery have first call."""
    h = np.frombuffer(sec[b'HGHT'],'<i2').reshape((2*head[1]+1,)*2)
    def height(p):
        return h[tuple(np.rint(p/512).astype(int).clip(0,len(h)-1).T)]
    surf = np.frombuffer(sec[b'SURF'],'u1').reshape((4*head[1],)*2)[:2048,:2048]
    ink = Image.fromarray((surf>1).astype('u1').T)
    pen = ImageDraw.Draw(ink)
    def mark(x,z,r):
        a,b,c = int(x/CELL),int(z/CELL),round(r/CELL)
        pen.ellipse((a-c,b-c,a+c,b+c),fill=1)
    def line(q,r):
        pen.line(tuple((q/CELL).ravel()),1,math.ceil(2*r/CELL)+1)
    for tag,q,i in routes(sec):
        if tag == b'TPNT':
            line(q,2.5)
    for key,dtype in ((b'WPLC',tr.PLACE),(b'TSTP',tr.STOP)):
        xy = np.frombuffer(sec[key],'<f4').reshape(-1,np.dtype(dtype).itemsize//4)
        for x,z in xy[:,:2]/M:
            mark(x,z,1.65 if key==b'WPLC' else 5.)
    for zone in quests():
        pen.polygon(tuple((sh.get_coordinates(zone)/CELL).ravel()),fill=1)
    points = np.frombuffer(sec[b'TPTS'],'<f4').reshape(-1,4)/M
    for row in TOY.iter_unpack(sec[b'TOYS']):
        name,kind,flags,i,n = row[:5]
        q = points[i:i+n]
        if not len(q) or np.min(q[:,1]-height(q[:,::2]*M)/M)>6:
            continue
        r = 3.5 if kind in (1,2,3,4,5,8) else 1.65
        if name.startswith(b'cable_'):
            # A moving car runs high above the square. Protect its low
            # stretches, not the whole projection of a kilometre of cable.
            for u,v in zip(q,q[1:]):
                if min(u[1],v[1])<max(height(u[::2]*M),height(v[::2]*M))/M+7:
                    line(np.array([u[::2],v[::2]]),r)
            continue
        xy = q[:,::2]
        if n>1:
            line(xy,r)
        for x,z in xy:
            mark(x,z,r)
    for name,text,n,flags,time,i in GAP.iter_unpack(sec[b'GAPS']):
        q = points[i:i+n]
        if len(q)>1 and np.min(q[:,1]-height(q[:,::2]*M)/M)<5:
            line(q[:,::2],2.)
    ring = np.frombuffer(sec[b'RING'],'<f4').reshape(-1,2)
    for r in np.frombuffer(sec[b'PRSM'],PRISM):
        q = ring[r['first']:][:r['count']]
        if len(q)>2 and r['low']-2.5*M<height(q.mean(0))<r['high']-50:
            pen.polygon(tuple((q/256).ravel()),fill=1)
    for tag,dtype in ((b'PLAT',PLAT),(b'WALL',bodies.WALL)):
        a = np.frombuffer(sec[tag],dtype)
        step = 1 if tag==b'WALL' else 2
        y = height(a['a'][:,::step])
        ok = ((a['low']<y+1100)&(a['high']>y+40) if step==1 else
              (a['a'][:,1]<y+1150)&(a['a'][:,1]>y+30))
        for r in a[ok]:
            line(np.array([r['a'][::step],r['b'][::step]])/M,r['half']/M+.22)
    t = np.frombuffer(sec[b'THNG'],THING)
    ok = (t['far']>0)&(t['scale']>0)&(abs(t['p'][:,1]-height(t['p'][:,::2]))<1550)
    body = np.frombuffer(sec[b'BODY'],bodies.BODY)
    for r in t[ok]:
        j = int(r['mesh'])
        if j<head[3] or j>=head[4]:
            continue
        k = j-head[3]
        name = names[k]
        x,y,z = r['p'].astype(float)/M
        sc = r['scale']/4096
        rad = mesh[j]['r']*sc/M
        if name.startswith(('obj2_shutter','obj2_yard_gate','bus_stop')):
            rad = 4.
        elif body[k]['kind']:
            rad = min(rad,(np.linalg.norm(body[k]['half'][::2])+np.linalg.norm(body[k]['mid'][::2]))*sc/M)
        elif rad>12 or rad<.26:
            continue
        mark(x,z,min(10,max(.2,rad)))
    return np.asarray(ink).T.copy()


def terrain(head,sec,lod=0):
    mats = sec[b'MATS'].decode().split('\0')
    ids = [mats.index(s) for s in GROUND]
    vertex = np.frombuffer(sec[b'VERT'],VERTEX)
    index = np.frombuffer(sec[b'INDX'],'<u4')
    mesh = np.frombuffer(sec[b'MESH'],MESH)
    chunks = np.frombuffer(sec[b'CHNK'],CHNK)
    side = head[1]//head[2]
    for x in range(16):
        for z in range(16):
            j = chunks[x*side+z]['mesh']
            m = mesh[j]
            a,n = m['first'][lod],m['count'][lod]
            tri = vertex[m['base']+index[a:a+n].reshape(-1,3)]
            origin = np.array([(x*2+1)*8192,head[5]//2,(z*2+1)*8192])
            take = (tri['n'][:,:,1].mean(1)>95)&np.isin(tri['m'][:,0],ids)
            yield j,origin,tri,take


class Ground:
    def __init__(self,p):
        self.p = p
        self.tree = sh.STRtree(sh.polygons(p[:,:,::2]))
        v = p[:,1:]-p[:,:1]
        self.slope = np.linalg.pinv(v[:,:,::2])@v[:,:,1:]
        self.slope = self.slope[:,:,0]


    def level(self,box):
        # A kerb's two courses sometimes project onto a yard. Do not
        # park or paint on such a double layer, even across chunk edges.
        ids = self.tree.query(box,predicate='intersects')
        if not len(ids):
            return False
        polygons = self.tree.geometries[ids]
        a,b = sh.STRtree(polygons).query(polygons,predicate='intersects')
        use = a<b
        if not use.any():
            return True
        conflict = sh.intersection(polygons[a[use]],polygons[b[use]])
        return not np.any(sh.intersects(conflict[sh.area(conflict)>1.e-9],box))

    def at(self,q):
        q = np.atleast_2d(q)
        i,j = self.tree.query(sh.points(q),predicate='intersects')
        h = np.full(len(q),-1e4)
        a = self.p[j,0]
        np.maximum.at(h,i,a[:,1]+np.sum((q[i]-a[:,::2])*self.slope[j],axis=1))
        return h


def tint(c):
    r,g,b = bytes.fromhex(c)
    return (r>>3)*2048+(g>>2)*32+(b>>3)


def basis(turn):
    a = turn*math.pi/2
    return np.rint([[math.cos(a),math.sin(a)],[math.sin(a),-math.cos(a)]])


class Yard:
    def __init__(self,head,sec,floor):
        self.head,self.sec,self.floor = head,sec,floor
        self.mesh = np.frombuffer(sec[b'MESH'],MESH)
        self.names = sec[b'PNAM'].decode().rstrip('\0').split('\0')
        self.mats = sec[b'MATS'].decode().rstrip('\0').split('\0')
        self.busy = keep_clear(sec,head,self.names,self.mesh)
        self.walks = sh.STRtree([sh.LineString(q) for tag,q,_ in routes(sec) if tag==b'WPNT'])
        self.placed,self.draw,self.paint,self.plats,self.walls,self.lights = [],[],[],[],[],[]
        self.random = random.Random(1997)
        self.plan = []
        self.reserved = []
        self.feet = []

    def room(self,uv,w,d,reach=8,turn=0):
        """Try integral cells in distance order, keeping a walking gap."""
        goal = np.array(uv)*B
        a,b = np.ceil((np.array([w,d])*.5+.22)/CELL).astype(int)
        x,z = (goal/CELL).astype(int)
        r = math.ceil(reach/CELL)+max(a,b)+2
        lo = np.maximum(0,np.array([x,z])-r)
        slab = self.busy[lo[0]:x+r,lo[1]:z+r]
        picks = []
        for k in (turn,turn^1):
            i,j = (a,b) if k%2==0 else (b,a)
            free = nd.maximum_filter(slab,(i*2+1,j*2+1),mode='constant',cval=1)==0
            q = (np.argwhere(free)+lo+.5)*CELL
            if not len(q):
                continue
            score = np.linalg.norm(q-goal,axis=1)
            for l in np.argsort(score):
                if score[l]<=reach:
                    picks.append((score[l]+(k!=turn)*2,q[l],k,i,j))
        for _,p,k,i,j in sorted(picks,key=lambda v:v[0]):
            corners = p+np.array([[0,0],[-1,-1],[1,-1],[1,1],[-1,1]])*[w/2,d/2]@basis(k)
            if len(self.walks.query(sh.Polygon(corners[1:]),predicate='dwithin',distance=1.25)):
                continue
            h = self.floor.at(corners)
            if min(h)<-100 or np.ptp(h)>.64 or abs(h.mean()-h[0])>.07:
                continue
            if self.kind in ('lanes','bays','van','lorry','weigh','trees','open','wall'):
                if not self.floor.level(sh.Polygon(corners[1:])):
                    continue
            self.origin,self.turn,self.axis = p,k,basis(k)
            x,z = (p/CELL).astype(int)
            self.busy[x-i:x+i+1,z-j:z+j+1] = 1
            self.reserved.append((p.copy(),w,d,k))
            self.plan.append((self.site,self.kind,*(p/B),k,w,d))
            return True
        return False

    def xy(self,x,z):
        return self.origin+np.array([x,z])@self.axis

    def y(self,x,z):
        return self.floor.at(self.xy(x,z))[0]


# The individual courts and entrances of the harbour share one continuous
# paving. Order is significant where several trades use the same frontage.
SITES = [
    ('Packet',424,302,'lanes'),
    ('Packet',435,293,'weigh'),
    ('Packet',437,300,'tea'),
    ('Packet',433,305,'rail'),
    ('Packet',440,295,'carts'),
    ('Packet',429,300,'mail'),
    ('Packet',440,307,'crates'),
    ('Packet',435,289,'mast'),
    ('Packet',446,308,'moor'),
    ('Packet',449,313,'moor'),
    ('Exchange',272,328.5,'trees'),
    ('Exchange',257,330,'trees'),
    ('Exchange',269,336,'drink'),
    ('Exchange',261,346,'flowers'),
    ('Exchange',261,334,'posters'),
    ('Exchange',270,332,'cycles'),
    ('Exchange',258,334,'seat'),
    ('Exchange',273,330,'cycles'),
    ('Exchange',257,338,'drink'),
    ('Exchange',261,349,'trees'),
    ('Freight',457.6,346.6,'lorry'),
    ('Freight',454,351,'fork'),
    ('Freight',451,361,'crates'),
    ('Freight',445,346,'bays'),
    ('Freight',473,358,'stores'),
    ('Freight',474,371,'wall'),
    ('Freight',448,388,'van'),
    ('Freight',472,390,'drums'),
    ('Freight',420,351,'rail'),
    ('Freight',452,375,'lorry'),
    ('Freight',461,385,'bays'),
    ('Freight',466,317,'mail'),
    ('Drum',406.9,364.9,'trees'),
    ('Drum',413,369,'cycles'),
    ('Drum',408,374,'seat'),
    ('Foundry',307.9,446.9,'van'),
    ('Foundry',313,449,'wall'),
    ('Foundry',320,448,'stores'),
    ('Foundry',326,447,'skip'),
    ('Foundry',324,432,'crates'),
    ('Joinery',319.1,501.6,'bays'),
    ('Joinery',309,502,'lorry'),
    ('Joinery',323,498,'stores'),
    ('Joinery',270,499,'van'),
    ('Joinery',266,481,'crates'),
    ('Joinery',306,466,'wall'),
    ('Gauge',423.4,438.4,'van'),
    ('Gauge',416,446,'drums'),
    ('Gauge',421,465,'lorry'),
    ('Gauge',419,460,'fork'),
    ('Gauge',430,463,'wall'),
    ('East',479.6,417.6,'lorry'),
    ('East',479,411,'stores'),
    ('East',476,433,'crates'),
    ('East',478,441,'skip'),
    ('Stores',365.9,408.1,'bays'),
    ('Stores',369,406,'drums'),
    ('Stores',391,410,'van'),
    ('Stores',402,415,'crates'),
    ('Stores',366,398,'wall'),
    ('Press',344.1,485.6,'lorry'),
    ('Press',350,485,'open'),
    ('Press',342,480,'fork'),
    ('Press',345,479,'drums'),
    ('Press',350,467,'bays'),
    ('Press',340,465,'wall'),
    ('Repair',450.9,501.6,'van'),
    ('Repair',443,502,'bays'),
    ('Repair',458,501,'stores'),
    ('Repair',461,495,'wall'),
    ('Tyres',407.4,499.6,'lorry'),
    ('Tyres',402,501,'open'),
    ('Tyres',398,495,'drums'),
    ('Tyres',396,502,'bays'),
    ('Tyres',407,493,'skip'),
    ('Tyres',393,487,'fork'),

    ('Railway',385,430,'crates'),
    ('Railway',396,431,'van'),
    ('Ocean',470,193,'mail'),
    ('Ocean',474,185,'carts'),
    ('Ocean',475,200,'mast'),
    ('Gas',325,353,'bays'),
    ('Gas',332,351,'stores'),
    ('Market',207,292,'pitch'),
    ('Wharf',278.6,250.6,'seat'),
    ('Hotel',340.9,118.4,'cycles'),
    ('Coach',248,501,'bays'),
    ('Coach',240,502,'stores'),
    ('Siding',336.6,318.9,'crates'),
    ('Tin',308,475,'van'),
    ('Hall',227.6,271.6,'seat'),
    ('Coke',30,302,'drums'),
    ('Turbine',13,272,'wall'),
    ('Central',250.6,403.6,'seat'),
    ('Depot',215,492,'stores'),
    ('Park',336.1,375.6,'cycles'),
    ('Parcels',246,434,'carts'),
    ('Front',286,6.6,'seat'),
    ('Brake',372.9,501.6,'van'),
    ('Brake',370,498,'wall'),
    ('Brewery',206,170,'drums'),
    ('Works',369,346.6,'wall'),
    ('Pier',326,5,'seat'),
    ('Turnstile',42,158,'seat'),
    ('Bridge',304,341,'seat'),
    ('Arch',246,367,'cycles'),
    ('Dock',288,313,'seat'),
    ('Ground',10,159,'seat'),
    ('Cab',248,385,'cycles'),

    ('Weir',323,317,'stores'),
    ('Cross',207,357,'seat'),
    ('Marine',288,125,'seat'),
    ('South67',245,466,'van'),
    ('South67',263,469,'wall'),
    ('South68',316,470,'stores'),
    ('South70',462,488,'drums'),
    ('South70',458,498,'crates'),
    ('South70',463,502,'crates'),
    ('South67',262,466,'drums'),
    ('South68',323,478,'drums'),
    ('South68',341,474,'skip'),
    ('Brake',375,498,'crates'),
    ('Packet',443,303,'mast'),
    ('Packet',432,299,'carts'),
    ('Freight',453,343,'drums'),
    ('Coach',251,501,'wall'),
    ('Repair',448,498,'crates'),
    ('Tyres',408,500,'stores'),
    ('Joinery',315,502,'skip'),
    ('East',479,421,'drums'),
    ('Drum',407,370,'flowers'),
]

SIZE = dict(lanes=(13,16),weigh=(5,11),tea=(8,6),rail=(5,5),carts=(5,3),
            mail=(4.5,2),mast=(1.6,1),moor=(3.5,1),trees=(2.24,3.1),drink=(1,1),
            flowers=(2.18,.74),posters=(1,1),cycles=(2.36,1.85),seat=(2.2,.75),
            lorry=(8,9),fork=(4.7,2),crates=(3.5,1.4),bays=(10,6),
            stores=(4.8,2),wall=(6,.48),van=(7,6),drums=(3,1.4),skip=(4,2),open=(5,3))


def plan(yard):
    for i,(site,x,z,kind) in enumerate(SITES):
        yard.site = site
        if kind=='pitch':
            # The market spring canopies need their full landing space.
            # Brass sockets in the setts say where the absent stalls go.
            yard.origin,yard.axis = np.array([x,z])*B,basis(0)
            for a in (-3,0,3):
                for b in (-2,2):
                    yard.spot(a,b,.19,'metal','75746b',8)
                    yard.spot(a,b,.13,'gilt','e2d288',8)
            continue
        for style in dict.fromkeys([kind,dict(lanes='weigh',trees='seat',lorry='van',
                bays='van',tea='van',open='stores').get(kind,''),
                'crates' if kind in ('bays','lorry','van','stores','open') else 'seat']):
            if not style:
                continue
            yard.kind = style
            turn = 0 if site in ('Packet','Exchange') else (i//3)%4
            if yard.room((x,z),*SIZE[style],reach=15 if site in ('Packet','Exchange','Wharf','Front','South67','South68','Market') else 10,turn=turn):
                yield style
                break
        else:
            print('no room',site,x,z,kind)


class Works(Yard):
    def face(self,q,mat,c):
        p = np.array(q,dtype=float)
        p[:,::2] = p[:,::2]@self.axis+self.origin
        self.draw.append((p,self.mats.index(mat),tint(c)))

    def slab(self,x,z,w,d,y,thick,surface=1):
        a,b = self.xy(x-w/2,z),self.xy(x+w/2,z)
        self.plats.append(((a[0]*M,y*M,a[1]*M),(b[0]*M,y*M,b[1]*M),d*M/2,
                           thick*M,surface,(0,0,0)))

    def post(self,x,z,r,lo,hi):
        q = self.xy(x,z)*M
        self.walls.append((q,q,r*M,lo*M,hi*M,11))

    def shape(self,q,lo,hi,mat,c='ffffff',top=True,bottom=False,cap=None):
        # Clockwise in the reflected frame of the prop. The rim and the
        # plinth beneath it share one edge, with no hidden contact faces.
        q = np.asarray(q)
        a = np.column_stack((q[:,0],np.broadcast_to(lo,len(q)),q[:,1]))
        b = a.copy()
        b[:,1] = hi
        for i in range(len(a)):
            self.face([a[i-1],a[i],b[i],b[i-1]],mat,c)
        if top:
            self.face(b,*(cap or (mat,c)))
        if bottom:
            self.face(a[::-1],mat,c)

    def box(self,x,z,w,d,lo,hi,mat='metal',c='ffffff',**kw):
        q = np.array([[-1,-1],[1,-1],[1,1],[-1,1]])*[w/2,d/2]+[x,z]
        if lo is None:
            lo = self.floor.at(q@self.axis+self.origin)-.003
        self.shape(q,lo,hi,mat,c,**kw)

    def round(self,x,z,r,lo,hi,mat,c='ffffff',n=10,**kw):
        a = np.arange(n)*math.tau/n
        q = np.column_stack((np.cos(a),np.sin(a)))*r+[x,z]
        if lo is None:
            lo = self.floor.at(q@self.axis+self.origin)-.003
        self.shape(q,lo,hi,mat,c,**kw)

    def stain(self,q,mat,col='ffffff'):
        a = np.rint((np.array(q)@self.axis+self.origin)*(M/2))
        self.paint.append((sh.Polygon(a),self.mats.index(mat),tint(col)))

    def stripe(self,x,z,w,d,mat='paintline',col='e1d7ac'):
        self.stain(np.array([[-1,-1],[1,-1],[1,1],[-1,1]])*[w/2,d/2]+[x,z],mat,col)

    def spot(self,x,z,r,mat,col='ffffff',n=10,aspect=1):
        a = np.arange(n)*math.tau/n
        self.stain(np.column_stack((np.cos(a),np.sin(a)))*[r,r*aspect]+[x,z],mat,col)

    def prop(self,name,x,z,y=None,turn=0,scale=1):
        k = self.names.index(name)
        m = self.mesh[self.head[3]+k]
        origin = self.xy(x,z)
        t = (self.turn+turn)%4
        seed = len(self.placed)+119
        colour = 0xffffffff
        if name in cars.MODELS:
            colour = cars.colour(self.random,name)
        if y is None:
            y = self.y(x,z)
        if m['flags']&4 and name!='bicycle':
            # Fit all four tyre patches to the drawn pavement. Their
            # suspension angles occupy the two high bytes in THNG.
            axis = basis(t)
            a,n = m['first'][0],m['count'][0]
            ix = np.frombuffer(self.sec[b'INDX'],'<u4')[a:a+n]+m['base']
            p = np.frombuffer(self.sec[b'VERT'],VERTEX)['p'][np.unique(ix)]*m['scale']/M
            low = p[p[:,1]<p[:,1].min()+.009]
            wheels = np.array([r[r[:,1].argmin()] for i in (-1,1) for j in (-1,1)
                               if len(r:=low[(low[:,0]*i>0)&(low[:,2]*j>0)])])
            assert len(wheels)==4,name
            q = wheels[:,::2]
            inv = np.linalg.pinv(np.c_[q,np.ones(4)])[:2]
            shifts = np.array([(u,v) for u in np.arange(-.33,.34,.11)
                               for v in np.arange(-.55,.56,.11)])
            shifts = shifts[np.argsort(np.linalg.norm(shifts,axis=1))]
            ground = self.floor.at(((q+shifts[:,None,:])@axis+origin).reshape(-1,2)).reshape(-1,4)
            angles = np.rint((ground-wheels[:,1])@inv.T*256)
            rises = ground-wheels[:,1]-angles@q.T/256
            error = np.ptp(rises,axis=1)
            i = np.argmin(np.maximum(0,error-.004)+np.linalg.norm(shifts,axis=1)*.0005)
            y = rises[i].mean()
            origin += shifts[i]@axis
            left,ahead = angles[i].astype(int)
            seed |= (int(ahead)&255)<<16 | (int(left)&255)<<24
            self.feet.append((name,*origin,error[i]/2))
        self.placed.append((self.head[3]+k,np.array([origin[0],y,origin[1]])*M,t,scale,colour,seed))
        return y

    def plinth(self,x,z,w,d,h=.08):
        q = np.array([[-1,-1],[1,-1],[1,1],[-1,1]])*[w/2,d/2]+[x,z]
        ground = self.floor.at(q@self.axis+self.origin)
        y = max(ground)+h
        self.box(x,z,w,d,None,y,'concrete','cac2af')
        self.slab(x,z,w,d,y,y-ground.min()+.01)
        return y

    def glyph(self,x,z,text,scale):
        # Narrow stencil left by the port painters. Overlapping strokes
        # are unioned on the packing grid before insertion.
        strokes = [(0,.5,.58,.108),(0,0,.58,.108),(0,-.5,.58,.108),
                   (-.24,.25,.1,.5),(.24,.25,.1,.5),(-.24,-.25,.1,.5),(.24,-.25,.1,.5)]
        font = {'1':[4,6],'2':[0,4,1,5,2],'3':[0,4,1,6,2],'4':[3,1,4,6],
                'L':[3,5,2],'O':[0,3,4,5,6,2],'A':[0,1,3,4,5,6],'D':[0,2,3,4,5,6],
                'S':[0,1,2,3,6],'P':[0,1,3,4,5],'B':[0,1,2,3,4,5,6]}
        for i,ch in enumerate(text):
            if ch=='D':
                a = x+(.79*(i-(len(text)-1)/2))*scale
                self.stripe(a-.24*scale,z,.10*scale,scale,'paintline','bdb48d')
                for sign in (-1,1):
                    self.stripe(a-.06*scale,z+sign*.5*scale,.46*scale,.108*scale,'paintline','bdb48d')
                    self.stripe(a+.19*scale,z+sign*.425*scale,.106*scale,.115*scale,'paintline','bdb48d')
                self.stripe(a+.24*scale,z,.10*scale,.76*scale,'paintline','bdb48d')
                continue
            for j in font[ch]:
                u,v,w,d = strokes[j]
                self.stripe(x+(u+.79*(i-(len(text)-1)/2))*scale,z-v*scale,w*scale,d*scale,
                            'paintline','bdb48d')

    def parking(self,kind):
        n = 3 if kind=='bays' else 2
        w,d = (3.75,8) if kind=='lorry' else (3.2,5.45)
        for i in range(n+1):
            self.stripe((i-n*.5)*w,0,.095,d)
        self.stripe(0,-d*.5,n*w,.12)
        self.glyph((n-1)*w/2,1.6,self.random.choice(('B4','B2','B3')) if kind=='bays' else 'LOAD',.58)
        self.spot((n-1)*w/2,-.58,.49,'asphalt','645d56',9,.6)
        self.spot((n-1)*w/2+.37,-.19,.14,'asphalt_old','6c6965',7)
        # A shallow, irregular wet patch in the tyre rut, worn to the
        # black coat beneath the top dressing.
        x = (n-1)*w/2+.82
        self.stain(np.array([[-.28,-.7],[.04,-1.08],[.23,-.84],[.21,-.34],
                            [.31,.27],[.14,.72],[-.08,.54],[-.19,.08]])+[x,-.48],
                   'asphalt','6e767b')
        self.stripe(.61,-.9,.96,1.64,'asphalt','aba79e')
        self.spot(.62,-.85,.35,'metal','827f79',12)
        for i in range(-2,3):
            self.stripe(.62+.095*i,-.85,.039,.39,'steel','44443e')
        car = self.random.choice(['hatch80','estate','saloon','hatch90'])
        if kind=='bays':
            self.prop(car,-w,0)
            self.prop(self.random.choice(['hatch90','saloon','hatch80']),0,0,turn=2)
        elif kind=='lorry':
            self.prop(self.random.choice(['lorry_box','lorry_tipper']),-w/2,0)
        else:
            self.prop('van_small',-w/2,0)
        self.box(w*.5,-d/2+.26,1.86,.18,None,self.y(w*.5,-d/2+.26)+.15,'kerb')
        self.slab(w*.5,-d/2+.26,1.86,.18,self.y(w*.5,-d/2+.26)+.15,.23)

    def freight(self,kind):
        if kind=='lanes':
            for j in range(5):
                self.stripe((j-2)*3.12,0,.12,15.9)
            for j in range(4):
                x = (j-1.5)*3.12
                self.glyph(x,5.5,str(j+1),1.4)
                self.stripe(x,4.45,2.27,.10)
                self.stripe(x,-7.7,2.92,.24)
                for side in (-1,1):
                    self.stripe(x+side*.88,-1,.19,8.7,'asphalt_old','928a84')
                for k in range(3):
                    self.spot(x+self.random.uniform(-.5,.5),-5.9+k*.31,.21+.08*k,
                              'asphalt','6c6561',8,.41)
            for x in (-2.2,3.76):
                for t in range(5):
                    self.stripe(x+.19*t,-3.5+.03*t,.076,.74-.085*t,'soot','605c55')
            self.prop('lorry_box',-4.68,-1.2)
            self.prop('van_large',1.56,.12)
        elif kind=='weigh':
            self.stripe(0,0,4.6,10.8,'concrete','a5a39d')
            self.stripe(0,0,3.36,8.9,'metal','92847a')
            for side in (-1,1):
                self.stripe(.72*side,0,.17,10.8,'rust')
                self.stripe(.72*side,0,.084,10.8,'chrome')
                self.stripe(1.92*side,0,.13,10.7)
            for j in range(-4,5):
                self.stripe(0,j,.99,.052,'steel','646468')
            self.glyph(0,4.88,'4',.6)
            y = self.y(2.11,4)
            self.box(2.11,4,.4,.42,None,y+1.26,'metal','74726b')
            self.box(2.11,4.23,.34,.04,y+.88,y+1.21,'glass','a0cfbf')
            self.slab(2.11,4,.4,.42,y+1.26,1.35)
        elif kind=='tea':
            self.prop('ice_van',-2.36,0)
            for z in (-1.56,1.56):
                y = self.plinth(1.5,z,1.56,2,.048)
                self.prop('cafe',1.5,z,y+.002)
                self.spot(1.5,z,1.17,'setts','d2c39d')
        elif kind=='moor':
            for x in (-1.3,1.3):
                y = self.y(x,0)
                self.prop('bollard_quay',x,0,y)
                for i in range(3):
                    self.spot(x-.23,.12*i-.12,.08,'limestone','e2dfd6',6,.46)
                for i in range(2):
                    self.spot(x+.2,.05+i*.135,.19,'rust','a49b85',7,.3)
        elif kind=='mast':
            y = self.prop('lamp_quay',0,0)
            for x in (-.6,.6):
                a,b = self.xy(x,0)
                self.lights.append((a*M,(y+4.2)*M,b*M,10*M,1.,.72,.38,.7))
        elif kind=='rail':
            for x in (-1,1):
                for z in (-1.7,-.55,.6,1.75):
                    self.stripe(x,z,1.27,.074,'paintline','cdbf87')
            for x in (-2,0,2):
                h = self.y(x,0)+.97
                for z in (-2,0,2):
                    self.round(x,z,.072,None,h-.05,'metal','b7a36a',8,top=False)
                self.box(x,0,.144,4.14,h-.05,h+.05,'steel','d2c197',bottom=True)
                a,b = self.xy(x,-2)*M,self.xy(x,2)*M
                self.walls.append((a,b,.072*M,(h-1.16)*M,(h+.05)*M,11))
                self.plats.append(((a[0],(h+.05)*M,a[1]),(b[0],(h+.05)*M,b[1]),.072*M,.10*M,1,(0,0,0)))
        elif kind=='carts':
            for j in (-1,1):
                self.stripe(j*2.465,0,.07,2.84,'paintline','c3b283')
                self.stripe(0,j*1.42,4.99,.07,'paintline','c3b283')
            for x in (-1.75,0,1.75):
                for z in (-.67,.67):
                    y = self.y(x,z)+.23
                    for a in (-.49,.49):
                        for b in (-.28,.28):
                            self.box(x+a,z+b,.13,.15,None,y,'rubber','564e48',top=False)
                    self.box(x,z,1.29,.84,y,y+.14,'metal','607e84',bottom=True,cap=('oak','e9cca6'))
                    self.slab(x,z,1.29,.84,y+.14,.38)
                    for b in (-.34,.34):
                        self.box(x-.59,z+b,.048,.048,y+.14,y+.82,'steel',top=False)
                    self.box(x-.59,z,.06,.76,y+.82,y+.88,'steel',bottom=True)
                    self.slab(x-.59,z,.06,.76,y+.88,.74)
        elif kind=='mail':
            y = self.plinth(0,0,4.22,1.78,.085)
            for x in (-1.35,0,1.35):
                self.prop('bags',x,0,y)
                self.stripe(x,.98,.48,.04)


    def bench(self,x,z):
        # A dock coping re-set on two short stone piers.
        y = self.y(x,z)
        h = y+.51
        for a in (-.71,.71):
            self.box(x+a,z,.23,.42,None,h-.15,'granite','a19886',top=False)
        self.box(x,z,2.06,.53,h-.15,h,'limestone','e1d5ba',bottom=True)
        self.slab(x,z,2.06,.53,h,.15)

    def square(self,kind):
        if kind in ('trees','seat'):
            self.bench(0,1.21 if kind=='trees' else 0)
            if kind=='trees':
                self.prop('tree_c',0,-.65,self.y(0,-.65)+.046,scale=.78)
                self.stripe(0,-.65,1.6,1.6,'metal','777066')
                for i in range(-4,5):
                    self.stripe(i*.154,-.65,.064,1.36,'steel','41403e')
                self.spot(0,-.65,.31,'soil','947360')
        elif kind=='cycles':
            for x in (-1.08,0,1.08):
                y = self.y(x,0)+.8
                for b in (-.46,.46):
                    self.round(x,b,.039,None,y,'chrome','d2c9bb',6,top=False)
                self.box(x,0,.08,1,y,y+.068,'chrome',bottom=True)
                self.slab(x,0,.08,1,y+.068,.84)
            y = self.plinth(.47,0,.72,1.8,.025)
            self.prop('bicycle',.47,0,y)
        elif kind=='flowers':
            y = self.y(0,0)+.342
            for x in (-.73,.73):
                for z in (-.264,.264):
                    self.wheel(x,z,.147,.094,'92794f')
                    self.box(x,z*.7,.071,.071,self.y(x,z)+.132,y,'metal','60696a',top=False)
            self.box(0,0,1.93,.72,y,y+.47,'planks','598778',bottom=True)
            self.slab(0,0,1.93,.72,y+.47,.78)
            for i,c in enumerate(('d46b52','f0bd53','d086ad','eee6bf','b94150')):
                x = (i-2)*.36
                self.round(x,0,.15,y+.47,y+.72,'rust','d5a589',7)
                self.round(x,0,.174,y+.72,y+.89,'leaves','89ab75',7,cap=('flowers',c))
        elif kind in ('posters','drink'):
            y = self.y(0,0)
            kiosk = kind=='posters'
            h = y+(2.2 if kiosk else .87)
            r = .415 if kiosk else .285
            self.round(0,0,r,None,y+.16,'granite','847d65')
            self.round(0,0,r*.86,y+.16,h-.08,'poster' if kiosk else 'metal',
                       'e5cdb6' if kiosk else '49746b',top=False)
            self.round(0,0,r,h-.08,h,'copper','94a88a',bottom=True)
            if not kiosk:
                self.round(0,0,r*.68,h,h+.026,'water','94cecf')
                self.round(0,.23,.039,h,h+.15,'gilt')
            self.post(0,0,r*.9,y-.04,h)
            self.slab(0,0,r*1.46,r*1.46,h,.08)

    def wheel(self,x,z,r,depth,colour):
        a = np.arange(12)*math.tau/12
        y = self.y(x,z)+r
        for side in (-1,1):
            q = np.column_stack([x+r*np.cos(a),y+r*np.sin(a),np.full(12,z+side*depth/2)])
            if side<0:
                prev = q
                self.face(q,'rubber','504943')
            else:
                self.face(q[::-1],'rubber','504943')
                for i in range(len(q)):
                    self.face([prev[i-1],q[i-1],q[i],prev[i]],'rubber','403e3c')
        side = 1 if z>0 else -1
        p = np.column_stack([x+r*.49*np.cos(a),y+r*.49*np.sin(a),
                             np.full(12,z+side*(depth/2+.024))])
        q = p-[0,0,side*.024]
        self.face(p[::-1] if side>0 else p,'steel',colour)
        for i in range(len(q)):
            f = [q[i-1],p[i-1],p[i],q[i]]
            self.face(f if side>0 else f[::-1],'metal',colour)

    def store(self,kind):
        if kind=='wall':
            h = self.y(0,0)+.79
            self.box(0,0,5.94,.37,None,h-.1,'brick_dark',top=False)
            self.box(0,0,6,.46,h-.1,h,'kerb','d6cdbf')
            self.slab(0,0,6,.45,h,1.05)
            for i in (-2.7,-1.1,.5,2.7):
                self.spot(i,.27,.24,'soil','706a52',7,.38)
                for j in range(3):
                    x = i+j*.058
                    self.box(x,.28,.036,.046,None,self.y(x,.28)+.075+.05*j,'weed','819253')
        elif kind=='crates':
            for i in range(3):
                x = (i-1)*1.135
                y = self.plinth(x,0,1.1,1.22,.06)
                h = y+.52*(1+i)
                self.box(x,0,1.064,1.17,y,h,'planks',('d1b189','af8867','d9c792')[i])
                self.slab(x,0,1.064,1.17,h,h-y)
                for j in (-.38,.38):
                    for side in (-.6,.6):
                        self.box(x+j,side,.052,.03,y,h-.02,'metal','86847d')
        elif kind=='skip':
            self.prop('skip',0,0,self.plinth(0,0,3.78,1.9,.025))
        elif kind in ('stores','drums'):
            y = self.plinth(0,0,4.6 if kind=='stores' else 2.94,1.3,.06)
            for i in range(3):
                self.prop('barrel',.8*i+(-2 if kind=='stores' else -.8),0,y)
            if kind=='stores':
                self.prop('pallet',.63,0,y)
                self.prop('greens_pallet_stack',1.91,0,y)
        elif kind=='open':
            # Roller shutter demonstration bay, rolled up to its lintel.
            y = self.y(0,0)
            for x in (-2.28,2.28):
                self.box(x,0,.32,2.9,None,y+2.9,'brick_red',top=False)
                self.slab(x,0,.32,2.9,y+2.9,3.2)
            self.box(0,0,4.88,2.9,y+2.9,y+3.15,'corrugated','abbac1',bottom=True)
            self.box(0,1.22,4.24,.32,y+2.52,y+2.9,'corrugated','759084',top=False,bottom=True)
            self.slab(0,0,4.88,2.9,y+3.15,.25)
            self.slab(0,1.22,4.24,.32,y+2.9,.38)
            self.stripe(0,0,4.2,2.8,'concrete','99968b')
            for x in (-1.85,1.85):
                self.stripe(x,0,.12,2.8)
        elif kind=='fork':
            y = self.y(.65,0)
            for x in (-.31,1.47):
                for z in (-.65,.65):
                    self.wheel(x,z,.304,.30,'d8c568')
            self.box(.62,0,2.35,1.0,y+.23,y+.82,'metal','e6a23e',bottom=True)
            for x in (-.31,1.47):
                for sign in (-1,1):
                    self.box(x,sign*.544,.78,.109,y+.76,y+.814,'metal','b78830',bottom=True)
            self.slab(.62,0,2.35,1.26,y+.82,.82)
            self.box(1.44,0,.69,1.16,y+.82,y+1.19,'metal','edbb48')
            self.slab(1.44,0,.69,1.16,y+1.19,.37)
            self.box(.62,0,.64,.66,y+.82,y+1,'rubber','4f5552')
            self.box(.89,0,.1,.64,y+1,y+1.46,'rubber','474947')
            for z in (-.43,.43):
                self.box(-.68,z,.18,.14,None,y+2.36,'metal','504e46')
                self.box(-1.54,z,1.54,.13,None,y+.12,'metal','666360')
                self.slab(-1.54,z,1.54,.13,y+.12,.17)
                self.box(1.57,z,.075,.075,y+1.19,y+2.05,'metal','c6903a',top=False)
            for z in (-.43,.43):
                self.box(-.413,z,.068,.068,y+.82,y+2.05,'metal','b07a35',top=False)
            self.box(.6,0,2.16,1.23,y+2.05,y+2.17,'metal','e9a039',bottom=True)
            self.round(1.28,.33,.104,y+2.17,y+2.27,'rubber',top=False)
            self.round(1.28,.33,.094,y+2.27,y+2.42,'lamp','ff952e')
            self.slab(.6,0,2.16,1.23,y+2.17,.12)
            self.slab(-.68,0,.18,1,y+2.36,2.46)


    def bands(self):
        # Curving bands of blue granite, sandstone and pale setts. The
        # brass strip continues across the paving on the line of the wall.
        self.origin,self.axis = np.array([266,341])*B,basis(0)
        for j in range(5):
            radius = 5.7+1.34*j
            for i in range(32):
                a = np.linspace(i,i+1,3)*math.tau/32
                ray = np.column_stack((np.sin(a),np.cos(a)))
                self.stain(np.vstack((ray*radius,ray[::-1]*(radius+1.32))),
                           'setts' if j%2==0 else 'granite',
                           ('c0b49e','a2abb2','c6bda7','b9af99')[(i+j)%4])
        for z in (6.6,6.83):
            self.stain([(-21,z-3),(21,z+3),(21,z+3.12),(-21,z-2.88)],'gilt','fff2ac')
        # An inner fan at the shoe ends against the crane apron.
        self.origin = np.array([264.42,333.92])*B
        for j in range(3):
            radius = 2.5+j*.72
            for i in range(12,24):
                a = np.linspace(i,i+1,3)*math.tau/24
                ray = np.column_stack((np.sin(a),np.cos(a)))
                self.stain(np.vstack((ray*radius,ray[::-1]*(radius+.71))),
                           'setts',('d5c9ab','9b9587')[(i+j)%2])
        # Road approaches to the southern workshops. Set the loading
        # marks in the yards, stopping short of both kerbs and gates.
        for x,z,turn in [(248.7,467,1),(326,479.4,1),(375,503,0),(461,505.75,1)]:
            self.origin,self.axis = np.array([x,z])*B,basis(turn)
            for i in (-1,1):
                self.stripe(i*1.57,0,.09,4.85,'paintline','cfc5a0')
                self.stripe(i*1.21,-2.38,.74,.09,'paintline','cfc5a0')
            self.glyph(0,-1.36,'LOAD',.69)
            self.spot(0,.35,.44,'asphalt','655f59',9,.57)
            self.spot(.42,.47,.21,'asphalt_old','807570',7)
        # The fish market and lock approaches double as a quest area.
        # Set the lifting covers flush so the full breadth stays usable.
        for u,v in ((348,179),(329,165)):
            self.origin = np.array([u,v])*B
            for i in range(4):
                self.stripe(i*2-3,0,1.92,1.14,'steel','98917d')
                for j in (-.63,0,.63):
                    self.stripe(i*2-3+j,0,.13,.85,'metal','605849')

    def build(self):
        for kind in plan(self):
            if kind in ('bays','lorry','van'):
                self.parking(kind)
            elif kind in ('seat','drink','flowers','trees','cycles','posters'):
                self.square(kind)
            elif kind in ('wall','crates','stores','drums','skip','open','fork'):
                self.store(kind)
            else:
                self.freight(kind)
        self.bands()

    def models(self):
        faces,mat,c = [],[],[]
        for q,m,r in self.draw:
            for j in range(1,len(q)-1):
                faces.append(q[[0,j,j+1]])
                mat.append(m)
                c.append(r)
        p = np.rint(np.array(faces)*M).astype(int)
        normal = np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0])
        assert np.min(np.linalg.norm(normal,axis=1))>0
        keys,group = np.unique(np.rint(p.mean(1)[:,::2]/(M*32)),axis=0,return_inverse=True)
        for i,(x,z) in enumerate(keys):
            pick = group.ravel()==i
            local = np.array([x,0,z])*32*M
            v = np.zeros((int(pick.sum()),3),VERTEX)
            delta = (p[pick]-local)*FLIP
            assert np.abs(delta).max()<32768
            v['p'] = delta
            n = normal[pick]
            v['n'] = np.rint(n*FLIP*127/np.linalg.norm(n,axis=1)[:,None])[:,None]
            v['m'] = np.asarray(mat)[pick,None]
            v['ao'] = 255
            v['uv'][:,:,0] = np.asarray(c)[pick,None]
            yield local,v[:,::-1].copy()

    def inlay(self):
        shapes = np.array([q for q,_,_ in self.paint])
        tree = sh.STRtree(shapes)
        for j,origin,tri,ok in terrain(self.head,self.sec):
            if not np.any(ok):
                continue
            ids = np.flatnonzero(ok)
            polygons = sh.polygons(tri['p'][ids,:,::2].astype(float)+origin[::2])
            k,s = tree.query(polygons,predicate='intersects')
            hits = defaultdict(list)
            for a,b in zip(k,s):
                hits[a].append(b)
            keep = np.ones(len(tri),bool)
            change = []
            for a,stamps in hits.items():
                base = polygons[a]
                if base.area<1:
                    continue
                old = tri[ids[a]]
                # Node the complete pattern once on the packing grid.
                # On an oblique boundary keep the last millimetres of the
                # original slab, never round a cut outside its triangle.
                stamps = np.array(sorted(stamps))
                edge = np.diff(sh.get_coordinates(base),axis=0)
                regular = np.all((edge[:,0]*edge[:,1]==0)|(abs(edge[:,0])==abs(edge[:,1])))
                clip = base if regular else base.buffer(-1.6,join_style='mitre')
                if clip.is_empty:
                    continue
                net = sh.intersection(sh.boundary(shapes[stamps]),clip)
                lines = sh.union_all([base.boundary,*net],grid_size=1)
                cells = sh.get_parts(sh.polygonize(sh.get_parts(lines)))
                if not len(cells) or sh.area(cells).sum()!=base.area:
                    continue
                chosen = np.full(len(cells),-1)
                u,r = tree.query(sh.point_on_surface(cells),predicate='within')
                np.maximum.at(chosen,u,r)
                if not np.any(chosen>=0):
                    continue
                pieces = [(q,*self.paint[b][1:]) if b>=0 else (q,old['m'][0],None)
                          for q,b in zip(cells,chosen)]
                rows = patch(old,origin,pieces)
                if rows:
                    p = np.concatenate(rows)['p'][:,:,::2].astype(float)
                    total = sh.area(sh.polygons(p)).sum()
                    assert total==base.area,(j,total,base.area)
                    keep[ids[a]] = False
                    change.extend(rows)
            if change:
                yield j,np.concatenate([tri[keep],*change])

    def write(self):
        s,h = self.sec,self.head
        # WPNT gives room for the centre of a wandering walker. Keep
        # every centre line and leave at least .82 m on either side.
        areas = [sh.Polygon(p+np.array([[-1,-1],[1,-1],[1,1],[-1,1]])*[w/2,d/2]@basis(t))
                 for p,w,d,t in self.reserved]
        index = sh.STRtree(areas)
        walk = np.frombuffer(s[b'WPNT'],tr.STEP).copy()
        for tag,q,i in routes(s):
            if tag!=b'WPNT' or not len(index.query(sh.LineString(q),predicate='dwithin',distance=10)):
                continue
            seg = sh.linestrings(np.stack([q[:-1],q[1:]],axis=1))
            dist = sh.distance(seg,index.geometries[index.nearest(seg)])
            assert dist.min()>=1.25
            limit = np.minimum(np.r_[dist[0],dist],np.r_[dist,dist[-1]])-.42
            for side in ('left','right'):
                a = walk[side][i:i+len(q)]
                a[:] = np.minimum(a,limit*M)
        s[b'WPNT'] = walk.tobytes()
        mesh = self.mesh.copy()
        chunks = np.frombuffer(s[b'CHNK'],CHNK).copy()
        spans = np.frombuffer(s[b'GDS3'],'<u4').reshape(-1,2).copy()
        free = np.flatnonzero(spans[:,1]==0)
        groups = defaultdict(list)
        vs,ix = [s[b'VERT']],[s[b'INDX']]
        nv,ni = len(vs[0])//16,len(ix[0])//4
        def encode(m,v):
            nonlocal nv,ni
            raw,back = np.unique(v.view('V16'),return_inverse=True)
            m['base'],m['first'],m['count'] = nv,ni,back.size
            nv += len(raw)
            ni += back.size
            vs.append(raw.tobytes())
            ix.append(back.astype('<u4').tobytes())
        added = 0
        for j,v in self.inlay():
            added += len(v)-int(mesh[j]['count'][0])//3
            encode(mesh[j],v)
        fresh = []
        for p,v in self.models():
            m = np.zeros((),MESH)
            points = v['p'].reshape(-1,3).astype(float)
            m['c'] = (points.max(0)+points.min(0))/2
            m['r'] = np.linalg.norm(np.ptp(points,axis=0))/2
            m['scale'],m['near'] = 1,(72*M,240*M,0)
            encode(m,v)
            self.placed.append((h[4]+len(fresh),p,0,1,0xffffffff,0x19700000+len(fresh)))
            fresh.append(m)
            added += len(v)
        for j,p,t,scale,c,seed in self.placed:
            m = mesh[j] if j<h[4] else fresh[j-h[4]]
            row = np.zeros((),THING)
            row['p'],row['mesh'],row['tint'],row['seed'] = p,j,c,seed
            row['yaw'],row['scale'],row['far'] = t*16384,round(scale*4096),240*M
            centre = p.copy()
            centre[::2] += m['c'][::2]@basis(t)*scale
            centre[1] += m['c'][1]*scale
            k = free[np.linalg.norm(chunks['c'][free][:,::2]-centre[::2],axis=1).argmin()]
            groups[k].append(row)
            a = chunks[k]
            a['r'] = max(a['r'],np.linalg.norm(a['c']-centre)+m['r']*scale)
            a['low'] = min(a['low'],centre[1]-m['r']*scale)
            a['high'] = max(a['high'],centre[1]+m['r']*scale)
        things = []
        for i,rows in groups.items():
            spans[i] = len(s[b'THNG'])//32+len(things),len(rows)
            things.extend(rows)
        s[b'THNG'] += np.array(things,THING).tobytes()
        s[b'PNAM'] += b''.join(('courts_%03d'%i).encode()+b'\0' for i in range(len(fresh)))
        s[b'BODY'] += bytes(bodies.BODY.itemsize*len(fresh))
        s[b'MESH'] = np.concatenate([mesh[:h[4]],np.array(fresh,MESH),mesh[h[4]:]]).tobytes()
        chunks['mesh'] += len(fresh)
        h[4] += len(fresh)
        s[b'VERT'],s[b'INDX'] = b''.join(vs),b''.join(ix)
        s[b'CHNK'],s[b'GDS3'] = chunks.tobytes(),spans.tobytes()
        decks = int(np.frombuffer(s[b'SHIP'],'<u4')[0])
        cut = len(s[b'PLAT'])-decks*PLAT.itemsize
        s[b'PLAT'] = s[b'PLAT'][:cut]+np.array(self.plats,PLAT).tobytes()+s[b'PLAT'][cut:]
        s[b'WALL'] += np.array(self.walls,bodies.WALL).tobytes()
        s[b'LAMP'] += np.array(self.lights,'<f4').tobytes()
        print('courts',len(self.plan),'things',len(things),'models',len(fresh),'triangles',added,
              'PLAT',len(self.plats),'WALL',len(self.walls),'worst tyre',max(r[-1] for r in self.feet))
        assert len(things)<=4000 and added<=60000 and len(s[b'PLAT'])//48<60000


def fit(old,new):
    assert old.resolve()!=new.resolve()
    h,o,s = addcar.load(str(old/'city.trc'))
    assert h[1:3]==[1024,32] and b'courts_' not in s[b'PNAM']
    p = np.concatenate([tri['p'][ok].astype(float)+origin for _,origin,tri,ok in terrain(h,s)])
    town = Works(h,s,Ground(p/217))
    town.build()
    town.write()
    new.mkdir(parents=True,exist_ok=True)
    addcar.save(str(new/'city.trc'),h,o,s)
    return town


if __name__=='__main__':
    fit(*map(Path,sys.argv[1:]))

