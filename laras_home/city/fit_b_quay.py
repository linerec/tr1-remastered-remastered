"""run.py fit_b_quay OLD NEW. Kingsmere harbourside. Uses the same packer conventions as fit_b_shore.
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

import kit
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


S, M, B = 1024., 434., 434./1024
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
    """The west margin of the poster grid carries pages 140 to 188.
    The low seven rows are independent of the printed atlas and prom.
    """
    from fit_s_shops2 import _bc7_mode6_level
    art = Path('build/street/job_b_mats/art')
    with (old/'street.tex').open('rb') as f:
        h = list(struct.unpack('<8I',f.read(32)))
        assert h[:2]==[0x54525453,1024] and h[3:5]==[2,11]
        base = h[2]
        levels = [[] for _ in range(11)]
        for key in ('pile_fouled','rock_armour','wall_tide','hut_boards_blue','pool_floor'):
            path = art/(key+'.png')
            if not path.exists():
                continue
            layer = base+len(levels[0])
            assert 140<=layer<189
            PAGES[key] = ((layer-140)%7,(layer-140)//7)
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
        uv = (np.clip(uv,.004,.996)+[x,y])*[1/7,-1]+[-8,0]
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
        self.b,self.name,self.matter = beach,'bq_'+name,matter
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


class Beach:
    def __init__(self,old):
        self.head,self.order,self.s = ft.load(old/'city.trc')
        self.names = self.s[b'PNAM'].decode().split('\0')[:-1]
        self.t = self.read('THNG',THING).copy()
        self.tags = np.asarray(self.names)[self.t['mesh']-self.head[3]]
        assert not any(n.startswith('bq_slip') for n in self.names)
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
            if m.name.startswith('bq_move_'):
                obj['far'] = obj['scale'] = 0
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
        self.s[b'LAMP'] = bytes(self.s[b'LAMP'])+np.array(self.lamps,'f').tobytes()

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



    def remesh(self,name,edit):
        # Preserve per-corner paint, material and existing photo UVs.
        mi = self.head[3]+self.names.index(name)
        row = self.mesh[mi]
        for lod in (0,1):
            start,count = int(row['first'][lod]),int(row['count'][lod])
            ids = self.ix[start:start+count]
            used,back = np.unique(ids,return_inverse=True)
            v = self.vtx[used+int(row['base'])].copy()
            tri = back.reshape(-1,3)
            xyz = v['p'].astype(float)*(row['scale']/M)
            take = edit(xyz,v,tri,lod)
            used,back = np.unique(tri[take].ravel(),return_inverse=True)
            v = v[used]
            v['p'] = np.rint(xyz[used]*M/row['scale'])
            row['first'][lod],row['count'][lod] = self.nt,back.size
            self.append(v,back+self.nv)
        row['base'] = 0
        for key in ('first','count'):
            row[key][2] = row[key][1]

    def light(self,m,p,dist=6,colour=(1.,.64,.32),power=1.6):
        self.lamps.append([*m.point(*p),dist*M,*colour,power])


GATE = (345.1949,124.6502)
PIER = (337.4,87.5)
FISH = (340.6,150.)
TEAL = ('metal',rgb(52,76,70))
NIGHT = ('paint',rgb(28,43,54))
BULB = ('lamp',rgb(255,206,131))
ORANGE = ('plastic',rgb(237,96,30))
TWINE = ('cloth',rgb(76,113,83))
ZINC = ('metal',rgb(142,153,151))
CREAM = ('paint',rgb(232,225,198))
PLANK = ('planks',rgb(149,128,105))
UV = [(0,1),(1,1),(1,0),(0,0)]
DEG = pi/180


def wall(m,a,b,r,lo,hi,material='steel'):
    # The engine discards thin high WALL strips as trim over deep water.
    # Use exact fittings there so the rungs and deck rails still stop feet.
    if r<.125:
        m.solid(min(a[0],b[0])-r,lo,min(a[1],b[1])-r,max(a[0],b[0])+r,hi,max(a[1],b[1])+r,True)
        return
    m.b.walls.append((m.point(a[0],0,a[1])[::2],m.point(b[0],0,b[1])[::2],r*M,
                      m.o[1]+lo*M,m.o[1]+hi*M,bodies.MATTER[material]))


def local(p,origin,deg):
    c,s = cos(deg*DEG),sin(deg*DEG)
    return (p-np.array(origin)*S)@np.array([[c,s],[s,-c]])/M


def adjust(b):
    b.lamps = []
    u,v = b.t['p'][:,::2].T/S
    n = b.tags
    dead = (n=='lifeboat')&(abs(u-365)<2)&(abs(v-121)<2)
    dead |= (n=='lifeboat_house.0.1') | (np.isin(n,['net_loft_'+x for x in 'abc'])&(abs(u-344)<3)&(abs(v-131)<6))
    dead |= (n=='railing')&(v>122.3)&(v<153.6)&(u>344)&(u<351)
    dead |= (n=='greens_shelter_sea')&(abs(v-119.42)<.2)&(abs(u-342.4)<.3)
    dead |= (n=='bin_street')&(abs(v-121.04)<.2)&(abs(u-342.73)<.2)
    dead |= (n=='greens_sea_telescope')&(abs(v-116.1)<.2)&(abs(u-343.45)<.2)
    dead |= (n=='nod_slippers')&(abs(v-121.28)<.2)
    dead &= b.t['far']>0
    b.slots = list(np.flatnonzero(dead))
    print('retiring',len(b.slots),n[dead],flush=True)
    b.t['flags'][dead] = 0
    b.t['scale'][dead] = b.t['far'][dead] = 0
    b.t['mesh'][dead] = b.head[3]+b.names.index('greens_sea_steps')
    skip = b.read('CFIT','u4')
    b.s[b'CFIT'] = skip[~np.isin(skip,b.slots)].tobytes()
    p = b.p
    x,z = p['a'][:,::2].T/S
    slip = (abs(x-GATE[0])<.01)&(abs(z-GATE[1])<.01)&(abs(p['half']/M-2.9)<.01)
    assert slip.sum()==1
    p['a'][slip,1] = p['b'][slip,1] = -31000
    p['half'][slip] = 1
    # Old deck collision extended far below the cross girders.
    deck = (abs(x-337.4)<.01)&(abs(z-87.5)<.01)&(abs(p['half']/M-5.5)<.01)
    assert deck.sum()==1
    p['thick'][deck] = .74*M
    # Cut both the granite cap and retaining wall at the launch mouth.
    for idx in np.flatnonzero((abs(x-345.264)<.01)&(abs(z-122.196)<.01)):
        r = p[idx]
        a,d = r['a'].copy(),r['b']-r['a']
        for u,v in ((0,.307),(.868,1)):
            b.plats.append((a+d*u,a+d*v,r['half'],r['thick'],r['surface'],(0,0,0)))
        r['a'][1]=r['b'][1]=-.56*M
    for r in b.w:
        if abs(r['a'][0]/S-345.171)<.01 and abs(r['a'][1]/S-122.231)<.01:
            a,d = r['a'].copy(),r['b']-r['a']
            for u,v in ((0,.30),(.87,1)):
                b.walls.append((a+d*u,a+d*v,r['half'],r['low'],r['high'],bodies.MATTER['stone']))
            r['high']=-.56*M
    # front4's slip at v99 has a stone foundation. Its narrow safety
    # rails end at the sand rather than carrying the load of the ramp.
    # The lofts' seven old prisms and boat/door leaves are not walls.
    pr = b.read('PRSM',[('start','u4'),('n','u4'),('low','f'),('high','f')]).copy()
    ring = b.read('RING','2f').copy()
    ids = np.flatnonzero((pr['n']>=3)&(pr['low']<2.31*M)&(pr['high']>0))
    count = [0]*5
    for j in ids:
        r = pr[j]
        q = ring[r['start']:r['start']+r['n']]
        u,v = q.mean(0)/S
        if u<336 or v>184 or v<69: continue
        h,y = round(float(r['high']/M),2),round(float(r['low']/M),2)
        if 343<u<346 and 126.8<v<136.3 and h==9 and y<0:
            r['low'],r['high'] = -31600,-31595
            count[0]+=1
        if 340<u<346 and 122<v<127 and (h,y) in [(4.5,.15),(2.22,.1),(4.,2.2),(2.36,.16)]:
            r['low'],r['high'] = -31600,-31595
            count[1]+=1
        if abs(u-406.774)<.1 and abs(v-181.508)<.1 and h==26:
            q[:] = q.mean(0)+(q-q.mean(0))*.67
            r['high'] = 20.8*M
            count[4]+=1
        if not (69<v<93 and y>=1.09): continue
        x,z = local(q.mean(0),PIER,-4)
        dx = dz = 0.
        if h==5.1 and abs(x-14-13*round((x-14)/13))<.04:
            dz = -np.sign(z)*.62
            count[2]+=1
        if min(abs(x-a) for a in (44,66,152,170))<1.61 and 2<abs(z)<5 and h in (1.26,3.68,2.12):
            dz = -np.sign(z)*.66
            dx = 3.36 if abs(x-66)<1.61 else -3.36 if abs(x-170)<1.61 else 0
            count[3]+=1
        if abs(x-236)<.1 and h==2.23 and np.ptp(q[:,1])>35*M:
            r['low'],r['high'] = -31600,-31595
        q += np.array([dx,dz])@np.array([[cos(-4*DEG),sin(-4*DEG)],[sin(-4*DEG),-cos(-4*DEG)]])*M
    print('lofts/boat/lamp/kiosk/light',count)
    b.s[b'PRSM'],b.s[b'RING'] = pr.tobytes(),ring.tobytes()
    def house(p,v,t,lod):
        x,y,z = p[t].mean(1).T
        # Station shell, joinery and cupola stay. Remove the old cradle
        # including its captive second hull. Leave roof trusses alone.
        return ~(((abs(x)<5.76)&(y>.106)&(y<4.56)&(z>.13)&(z<1.22))|
                 ((abs(x)<2.52)&(y>.101)&(y<6.4)&(z<-.05)&(z>-17.2))|(z>.98))
    b.remesh('lifeboat_house.0.0',house)
    for name in b.names:
        if name.startswith('mole.'):
            def mole(p,v,t,lod):
                return ~((v['m'][t[:,0]]==MAT['granite'])&(p[t][:,:,1].mean(1)<-.1))
            b.remesh(name,mole)
    deck_furniture(b)


def deck_furniture(b):
    # Generate the same decorated joinery, using the already packed market
    # photographs. Locate a shop between standards, keep a strip of deck
    # behind its back wall and leave a real opening in the head railing.
    import pier_furniture as pf
    import pavilion
    import market_paint
    mats = bytes(b.s[b'MATS']).decode().split(chr(0))
    market_paint.set_extra_mats({name:mats.index(name) for name in market_paint.EXTRA_SHEETS})
    old = pf.standard,pf.kiosk,pf.railings,pf.planks,pf.festoon

    def standard(k,x,z):
        old[0](k,x,z-np.sign(z)*.62)

    def festoon(k,x,z,v):
        old[4](k,x,z-np.sign(z)*.62,v-np.sign(v)*.62)

    def kiosk(k,i):
        x,_,z = k.o
        dx = 3.36 if x==66 else -3.36 if x==170 else 0.
        with k.at(dx if z<0 else -dx,0,.66):
            old[1](k,i)
            with k.at(0,0,-1.05,180):
                k.box(-1.19,.57,.0,1.19,2.29,.052,PLANK)
                k.box(-1.1,.66,.05,1.1,2.2,.082,(GREEN,NIGHT,BLUE,RED)[i])
                k.letters(('MINT ROCK','READINGS','TACKLE','DOUGHNUTS')[i],0,1.73,.1,.272,CREAM,wide=1.87,deep=.024)
                k.letters(('MADE HERE','PALMISTRY','LIVE BAIT','HOT SUGAR')[i],0,1.21,.1,.18,WHITE,deep=.024)
                for a in (-.95,.95):
                    k.box(a-.039,.78,.08,a+.039,1.53,.134,CREAM)
                for h in (.87,1.057,1.51):
                    k.box(-.84,h,.081,.84,h+.032,.112,BRASS)
    def rails(k,outline):
        old[2](k,outline[:8]+[(236,10.82)])
        old[2](k,[(236,9.18)]+outline[8:])
    cells = {tuple(map(int,n.split('.')[1:])) for n in b.names if n.startswith('pier.')}
    pair = []
    try:
        pf.standard,pf.kiosk,pf.railings,pf.planks,pf.festoon = standard,kiosk,rails,lambda k,side:None,festoon
        for fine in (True,False):
            k = pavilion.Joiner(fine)
            k.sweep(pf.seaside.edge(),[(.05,-.84),(.05,-.12),(.18,-.08),(.18,.04),(0,.05)],('gloss',rgb(237,234,219)))
            pf.furniture(k)
            pair.append(kit.split(k.finish_piece(),60.,cells))
    finally:
        pf.standard,pf.kiosk,pf.railings,pf.planks,pf.festoon = old
    for key in sorted(cells):
        mi = b.head[3]+b.names.index('pier.%d.%d'%key)
        row = b.mesh[mi]
        scale = max(.0625,max(abs(parts[key][1].data[0]).max() for parts in pair)/32000)
        row['scale'],row['base'] = scale,b.nv
        for j,parts in enumerate(pair):
            v,t = parts[key][1].finish(scale)[:2]
            row['first'][j],row['count'][j] = b.nt,t.size
            b.append(v,t+(b.nv-int(row['base'])))
        for field in ('first','count'):
            row[field][2] = row[field][1]


def lantern(k,x,y,z):
    k.lathe([(.125,0),(.14,-.06),(.12,-.11),(.16,-.13)],9,IRON,(x,y,z))
    k.lathe([(.085,-.12),(.085,-.315),(.047,-.36),(.001,-.37)],8,BULB,(x,y,z))
    if k.fine:
        for i in range(6):
            a = i*pi/3
            k.tube([(x+.115*cos(a),y-h,z+.115*sin(a)) for h in (.13,.35)]+[(x,y-.4,z)],.009,IRON,4)
        k.tube([(x+.119*cos(a),y-.31,z+.119*sin(a)) for a in np.arange(10)*pi/5],.013,IRON,4,closed=True)


def slipway(b):
    m = Model(b,'slip',GATE,angle=-9*DEG,near=68,far=320,matter='steel')
    drop = .1853
    def h(d):
        return -max(0,d)*drop
    for k in m.pair:
        for side in (-1,1):
            for x,X in ((-16,0),(0,40.)):
                for y,w,d,paint in ((-.13,.15,.05,IRON),(-.08,.054,.16,RUST),(.1,.14,.046,ZINC)):
                    k.bars([(x,h(x)+y,side*1.42)],[(X,h(X)+y,side*1.42)],w,paint,d,caps=True)
            # Catwalks and steel stringers, outside the running faces.
            for z,w in ((2.49,.18),(.91,.26)):
                k.bars([(0,-.53,z*side)],[(40,h(40)-.53,z*side)],w,TEAL,.48,caps=True)
            k.bars([(0,-.065,2.12*side)],[(40,h(40)-.065,2.12*side)],1.06,TAR,.11,caps=True)
            pts = [(x,h(x),2.61*side) for x in np.arange(4.05,27.,2.)]
            k.rail(pts,1.04,ZINC,2.1,2,.026,.041)
            for x in np.arange(2.,40.,3.1):
                z = side*2.12
                k.lathe([(.224,-13.),(.224,h(x)-.72)],8 if k.fine else 5,TEAL,(x,0,z))
                k.box(x-.33,h(x)-.95,z-.4,x+.33,h(x)-.65,z+.4,RUST)
                if x<36.5:
                    k.bars([(x,-8.6,z),(x,h(x)-.96,z)],[(x+3.1,h(x+3.1)-.96,z),(x+3.1,-8.6,z)],.14,IRON)
            if k.fine:
                with k.at(0,0,side*2.12,roll=-10.497):
                    k.boxes([(x,-.021,-.528,x+.176,.017,.528) for x in np.arange(.0,40.5,.184)],PLANK,'d')
                    k.boxes([(x,.017,-.508,x+.023,.028,.508) for x in np.arange(.081,40.5,.368)],TAR)
        for x in np.arange(.26,40.,.61):
            k.box(x-.147,h(x)-.4,-2.64,x+.147,h(x)-.137,2.64,TAR)
        for x in np.linspace(.42,31.55,18):
            y = h(x)
            with k.at(x,y+.055,0,tilt=90):
                k.lathe([(.064,-.6),(.064,-.49),(.17,-.46),(.138,-.15),(.138,.15),(.17,.46),(.064,.49),(.064,.6)],12 if k.fine else 6,IRON)
            for s in (-1,1):
                k.box(x-.14,y-.19,s*.54-.04,x+.14,y+.12,s*.54+.04,RUST)
                if k.fine:
                    for z in (1.24,1.61):
                        k.lathe([(.039,0),(.039,.038)],6,ZINC,(x,y-.136,s*z))
        # Drum at rear, fairlead, 24 mm wire, top service lights.
        k.box(-16.9,.1,-1.32,-15.1,.68,1.32,TEAL)
        with k.at(-16,.96,0,tilt=90):
            k.lathe([(.54,-1),(.54,-.91),(.39,-.91),(.39,.91),(.54,.91),(.54,1)],16,ZINC)
        k.tube([(-15.8,.57,0),(-9.47,.46,0)],.012,ZINC)
        for x in (-3,-11):
            k.box(x-.1,5.,-4.6,x+.1,5.23,4.6,PLANK)
            for z in (-2.1,2.1):
                lantern(k,x,5,z)
        for side in (-1,1):
            # Salt-blue weatherboards on the two jambs.
            for y in (.72,2.92):
                with k.at(0,0,0,turn=90):
                    l = -4.68 if side<0 else 2.93
                    picture(k,[(l,y,.025),(l+1.75,y,.025),(l+1.75,y+2.19,.025),(l,y+2.19,.025)],
                            'hut_boards_blue',BLUE,UV)
            k.box(-.04,.19,side*2.85-.06,.18,4.57,side*2.85+.06,CREAM)
        with k.at(.175,0,0,turn=90):
            k.box(-1.4,7.06,-.2,1.4,7.59,.015,NIGHT)
            k.letters('1934',0,7.14,.028,.34,CREAM,deep=.032)
    for z in (-1.64,1.64):
        for k in m.pair:
            k.box(-16.96,.098,z-.09,.14,.126,z+.09,PLANK)
    for x in (-3,-11):
        b.light(m,(x,4.45,0),8,power=2.8)
    m.solid(-16.9,.1,-1.32,-15.1,1.49,1.32)
    m.floor((0,.06,0),(40,h(40)+.06,0),2.64,.48,2)
    for s in (-1,1):
        for x in np.arange(2.,40.,3.1):
            wall(m,(x-.05,s*2.12),(x+.05,s*2.12),.19,-13,h(x)-.46)
        for x in np.arange(4.05,27.,2.):
            if x<25:
                wall(m,(x,s*2.61),(x+2,s*2.61),.035,h(x+2),h(x+2)+1.04)
        m.floor((4.05,h(4.05)+1.04,s*2.61),(26.05,h(26.05)+1.04,s*2.61),.038,.064,2)
        m.grip((4.05,h(4.05)+1.04,s*2.61),(26.05,h(26.05)+1.04,s*2.61),(0,s),BEAM,TOP|WET,.08*M)
        m.grip((0,.02,s*2.65),(39,h(39),s*2.65),(0,s),LEDGE,TOP|WET)
    # A folding door projects nearly three metres over the water. Give
    # pedestrians a supported return round each leaf, onto the catwalk.
    # The deck meets the slope precisely at the centre of the crossing.
    for side in (-1,1):
        z = 3.54*side
        def cheek(d):
            return .044-.314*max(0,d-1.41)
        for k in m.pair:
            for u,v in ((.02,1.41),(1.41,4.62)):
                k.bars([(u,cheek(u)-.096,z)],[(v,cheek(v)-.096,z)],1.84,PLANK,.16,caps=True)
                if k.fine:
                    for x in np.arange(u+.02,v,.217):
                        k.box(x-.008,cheek(x)-.04,z-.91,x+.008,cheek(x)-.008,z+.91,TAR)
            k.rail([(x,cheek(x),4.42*side) for x in (1.48,3.,4.58)]+[(4.58,cheek(4.58),2.67*side)],1.03,ZINC,1.98,2)
            for x in (1.79,4.14):
                k.lathe([(.165,-11.),(.165,cheek(x)-.31)],8,TAR,(x,0,4.08*side))
                k.box(x-.142,cheek(x)-.422,z-1.,x+.142,cheek(x)-.145,z+1.,IRON)
                k.bars([(x,cheek(x)-1.93,4.08*side)],[(x,cheek(x)-.31,2.72*side)],.128,TEAL)
        for u,v in ((.02,1.41),(1.41,4.62)):
            m.floor((u,cheek(u),z),(v,cheek(v),z),.924,.192,2)
        for x in (1.79,4.14):
            wall(m,(x-.02,4.08*side),(x+.02,4.08*side),.154,-11.,cheek(x)-.26,'wood')
        for u,v in ((1.48,3.),(3.,4.58)):
            wall(m,(u,4.42*side),(v,4.42*side),.035,cheek(v),cheek(u)+1.03)
        wall(m,(4.58,4.42*side),(4.58,2.67*side),.035,cheek(4.58),cheek(4.58)+1.03)
    wire = Model(b,'move_wire',GATE)
    for k in wire.pair:
        k.tube([(0,0,0),(1,0,0)],.012,ZINC,5)
    # Local display models are drawn only when the launch package is absent.
    cart = Model(b,'move_cart',GATE)
    leaf = Model(b,'move_leaf',GATE)
    for k in cart.pair:
        for s in (-1,1):
            z = s*1.42
            k.box(-3.7,-1.18,z-.108,3.7,-.93,z+.108,TEAL)
            for x in (-3,0,3):
                k.bars([(x,-1,z)],[(x,-.26,z*.84)],.18,TAR)
                with k.at(x,-1.14,z,tilt=90):
                    k.lathe([(.2,-.085),(.2,.085)],12,ZINC)
        for x in (-3,0,3):
            k.box(x-.14,-1.03,-1.55,x+.14,-.726,1.55,TAR)
    for k in leaf.pair:
        k.box(0,.12,-.068,2.76,4.47,.06,('boards',rgb(151,42,32)))
        for z in (-.079,.079):
            for y in (.32,2.19,4.21):
                k.box(0,y,z-.04,2.76,y+.15,z+.04,RED)
                k.box(0,y+.01,z-.07,.89,y+.12,z+.07,IRON)
            for x in (.04,1.3,2.59):
                k.box(x,.14,z-.04,x+.12,4.46,z+.04,RED)
            k.bars([(.16,.49,z),(2.6,2.31,z)],[(2.6,2.17,z),(.16,4.19,z)],.104,RED)


def crate(k,x,y,z,colour,catch=False):
    with k.at(x,y,z):
        k.box(-.364,.0,-.241,.364,.048,.241,colour,ao=.58)
        for s in (-1,1):
            k.box(-.36,.04,s*.221-.019,.36,.24,s*.221+.019,colour)
            k.box(s*.336-.021,.043,-.23,s*.336+.021,.24,.23,colour)
            if k.fine:
                k.box(-.377,.211,s*.225-.026,.377,.252,s*.225+.026,colour)
                k.box(s*.346-.025,.211,-.22,s*.346+.025,.252,.22,colour)
                for u in (-.306,-.164,.164,.306):
                    k.box(u-.014,.03,s*.229-.02,u+.014,.219,s*.229+.02,colour)
        if catch and not k.fine:
            k.box(-.314,.05,-.2,.314,.194,.2,WHITE)
        if catch and k.fine:
            k.box(-.314,.05,-.2,.314,.177,.2,WHITE)
            for i in range(3):
                with k.at(.024*(1-i),.198,.116*(i-1),turn=i*9-8):
                    k.tube([(-.28,0,0),(-.19,.01,0),(.095,0,0),(.22,.01,0),(.292,0,0)],
                           [.009,.047,.055,.014,.034],ZINC,7)
                    k.tube([(-.24,.031,0),(-.092,.062,0),(.16,.031,0)],.012,TEAL,4)
                    k.box(-.219,.038,-.018,-.201,.055,.006,NIGHT)


def coil(k,x,y,z,r=.31,mat=CORD):
    for j in range(2 if k.fine else 1):
        a = np.linspace(0,pi*8,54 if k.fine else 22)
        k.tube([(x+(r-.038*i/6.28)*cos(i),y+.022+.034*j,z+(r-.038*i/6.28)*sin(i)) for i in a],.019,mat,5)


def pot(k,x,y,z):
    with k.at(x,y,z):
        k.lathe([(.36,.0),(.377,.08),(.33,.354),(.208,.456),(.135,.443),(.098,.288)],12,('cloth',rgb(39,65,47)),cap=False)
        if not k.fine: return
        for h,r in ((.034,.379),(.318,.35),(.454,.211),(.451,.135)):
            k.tube([(r*cos(a),h,r*sin(a)) for a in np.arange(12)*pi/6],.016,TAR if h<.4 else CORD,4,closed=True)
        # Two counter-wound sets of fine rope strands. A dark interior
        # keeps the net readable at distance.
        for a in np.arange(12)*pi/6:
            for sign in (1,-1):
                k.tube([(r*cos(a+sign*da),h,r*sin(a+sign*da)) for da,r,h in ((0,.387,.04),(.36,.375,.196),(.71,.353,.33),(1.06,.218,.452))],.007,TWINE,3)
            k.tube([(r*cos(a+da),h,r*sin(a+da)) for da,r,h in ((0,.382,.04),(.24,.343,.33),(.41,.21,.457))],.009,TEAL,4)
        k.lathe([(.128,.42),(.128,.435)],8,NIGHT)


def lofts(b):
    m = Model(b,'lofts',(344.2,131.5),angle=81*DEG,near=57,far=325)
    for i,(x,z,w,h,col) in enumerate(((-8.18,1.14,2.04,7.6,TEAL),(-3.31,1.49,2.17,8.6,BLUE),
                                      (2.14,.92,2.04,7.93,TAR),(7.96,1.35,2.38,8.26,GREEN))):
        for k in m.pair:
            with k.at(x,0,z):
                tar = ('boards',rgb(47+3*i,46+2*i,43+4*i))
                k.box(-w,-.16,-4.6,w,.39,.05,'brick_dark','d')
                k.box(-w,.38,-4.56,w,h,0,tar,'du')
                with k.at(0,0,0,90):
                    k.gable(0,4.56,-w,w,h,w*.72,'slate' if i!=2 else 'tiles',.19,tar)
                for y,ww,ht in ((.038,1.04,2.35),(h-2.06,.72,1.72)):
                    for s in (-1,1):
                        X = s*ww/2
                        k.box(X-ww/2+.012,y,.052,X+ww/2-.012,y+ht,.127,col if y<1. else TAR)
                        if k.fine:
                            for f in (.14,.8):
                                k.box(X-ww/2+.024,y+f*ht,.125,X+ww/2-.024,y+f*ht+.095,.154,col)
                                k.box(s*.74*ww-.33,y+f*ht,.152,s*.74*ww+.33,y+f*ht+.064,.186,IRON)
                            for f in range(1,6):
                                xx = X+(f/6-.5)*ww
                                k.box(xx-.006,y,.126,xx+.006,y+ht,.132,NIGHT)
                        k.box(s*(ww+.074)-.07,y,.04,s*(ww+.074)+.07,y+ht,.194,TAR)
                    k.box(-ww-.16,y+ht,.01,ww+.16,y+ht+.14,.23,TAR)
                k.box(-.111,h+.04,-.19,.111,h+.26,1.65,PLANK)
                k.bars([(0,h-.32,.1)],[(0,h+.095,.96)],.122,TAR)
                with k.at(0,h-.065,1.44,roll=90):
                    k.lathe([(.165,-.07),(.165,.07)],10,IRON)
                k.tube([(0,h+.107,1.58),(0,2.84+.42*i,1.58)],.016,CORD,5)
                k.tube([(0,h-.14,1.32),(-1.4,1.16,.261)],.014,CORD,5)
                k.box(-.39,2.73,.03,.39,3.56,.12,NIGHT)
                k.letters(str(i+1),0,2.81,.129,.594,CREAM,deep=.02)
                if k.fine:
                    for a in (-1,1):
                        k.box(a*w-.062,.03,-.07,a*w+.062,h,.109,TAR)
                        k.bars([(a*(w+.17),h-.08,.19)],[(0,h+w*.72,.19)],.12,TAR)
                    for j in range(i+1):
                        k.box(-w+.16,3.87+j*.29,.006,-.51+.17*j,4.1+j*.29,.028,('wood',rgb(81,73,63)))
                    k.tube([(0,2.89+i*.42,1.58),(.07,2.72+i*.42,1.58),(-.06,2.68+i*.42,1.58),(-.126,2.75+i*.42,1.58)],.025,IRON)
                    for j in range(3):
                        k.box(.82+j*.29,3.69,.018,1.074+j*.29,4.38,.09,('port',rgb(105,116,110)))
                    k.box(.755,3.63,.0,1.71,3.71,.136,TAR)
        m.solid(x-w,0,z-4.56,x+w,h,z+.14,True)
        m.grip((x-1.12,2.534,z+.22),(x+1.12,2.534,z+.22),(0,1),LEDGE,HANDS)
        m.floor((x,h+.25,z),(x,h+.25,z+1.6),.11,.216,2)
        m.grip((x,h+.25,z),(x,h+.25,z+1.6),kind=BEAM,room=.22*M)
        m.grip((x,2.84+.42*i,z+1.58),(x,h-.1,z+1.58),kind=ROPE,flags=HANDS)
        for s in (-1,1):
            m.grip((x+s*w,h,z-4.56),(x+s*w,h,z),(s,0))
    # Enamel shades throw pools of light onto the lines and bench at dawn.
    for x in (-6.17,3.84,9.06):
        for k in m.pair:
            k.tube([(x,3.21,-.04),(x,3.21,1.87),(x,3.06,1.87)],.034,IRON,6)
            k.lathe([(.067,3.096),(.129,2.969),(.273,2.915),(.274,2.877)],12,GREEN,(x,0,1.87))
            lantern(k,x,2.99,1.87)
        b.light(m,(x,2.49,1.87),5.72,power=1.64)
    # Wooden horses hold up a loose, corked net, clear of the doorways.
    for x,z,width in ((-6.05,2.43,2.26),(4.98,1.98,2.61)):
        for k in m.pair:
            for X in (x-width/2,x+width/2):
                k.bars([(X,.02,z-.44),(X,.02,z+.44)],[(X,1.74,z+.03),(X,1.74,z-.03)],.084,TAR)
            k.tube([(x-width/2-.13,1.64,z),(x+width/2+.13,1.64,z)],.056,PLANK)
            if k.fine:
                for i in range(29):
                    t=i/28
                    a=x+width*(t-.5)
                    k.tube([(a+.067*sin(j+t*4),1.66-j*(.156+.012*sin(t*7)),z+.09*sin(12*t)+j*.017) for j in range(10)],.006,TWINE,4)
                    if i%4==0:
                        k.lathe([(.043,0),(.066,.046),(.06,.119),(.037,.14)],6,ORANGE if i%3 else CREAM,(a,1.56,z+.088))
                for j in range(15):
                    k.tube([(x+width*(t-.5),1.644-j*.087-.145*sin(pi*t),z+.095*sin(12*t)+j*.01) for t in np.linspace(0,1,18)],.0065,TWINE,4)
            k.sheet([[(x+width*(t-.5),1.636-j*.29-.13*sin(pi*t),z+.09*sin(12*t)+j*.032) for j in range(6)] for t in np.linspace(0,1,13)],'net',two=True,
                    uv=[[(t,.01+j*.194) for j in range(6)] for t in np.linspace(.01,.99,13)])
        m.solid(x-width/2,0,z-.27,x+width/2,1.64,z+.26)
        m.grip((x-width/2,1.69,z),(x+width/2,1.69,z),kind=BEAM,room=.1*M)
    for j,(x,z,n) in enumerate(((-10,1.89,3),(-9.24,1.89,2),(-7.03,3.43,2),(-6.26,3.45,1),
                                  (-1.7,2.1,3),(-.92,2.1,3),(-.14,2.1,2),(3.41,1.69,2),(9.51,2.,3),(10.27,2.,2))):
        for k in m.pair:
            for r in range(n):
                pot(k,x+.024*sin(r+j),.421*r,z)
        m.solid(x-.34,.0,z-.34,x+.34,.421*n,z+.34)
    for j,(x,z) in enumerate(((-9.92,2.62),(-7.42,1.79),(-2.,3.07),(-.34,2.93),(1.14,1.5),(3.1,2.47),(7.19,1.93),(9.28,2.77))):
        for k in m.pair:
            for r in range(j%3+1):
                crate(k,x,.246*r,z,(BLUE,CREAM,ORANGE)[(r+j)%3])
            if j%2==0:
                coil(k,x+.12,.02,z+.67,.26,CORD if j%4 else ORANGE)
        m.solid(x-.36,0,z-.232,x+.36,.245*(j%3+1),z+.232)
    for k in m.pair:
        for x in (-9.6,-1.39,3.53,9.76):
            for j in range(3):
                k.lathe([(.042,.06),(.119,.123),(.13,.29),(.07,.38),(.029,.43)],8,(ORANGE,YELLOW,WHITE)[j],(x,j*.369+.59,1.59))
            k.tube([(x,.29,1.59),(x,2.1,1.59),(x,2.36,1.21)],.015,CORD)
        # Two old hands on the sun side.
        for x in (5.92,6.83,7.74):
            k.box(x-.06,0,3.11,x+.06,.414,3.58,IRON)
            k.box(x-.042,0,3.084,x+.042,.92,3.167,IRON)
        for j in range(4):
            k.box(5.71,.398,3.102+j*.14,7.94,.459,3.229+j*.14,PLANK)
        for j in range(3):
            k.box(5.71,.57+.13*j,3.14,7.94,.687+.13*j,3.19,PLANK)
    m.solid(5.71,.0,3.11,7.94,.46,3.65)
    m.solid(5.71,.46,3.095,7.94,.94,3.19)


def stamp(k,part,x,y,z,angle=0):
    with k.at(x,y,z,angle):
        p,n,m,ao,uv,t = part
        k.parts.append((p@k.R/M+k.o,n@k.R,m,ao,uv,t))


def piling(fine,variant):
    k = Kit(fine)
    # All y values relative to the deck at +1.1. Tide datum -6.999.
    n = 9 if fine else 5
    k.lathe([(.24,-14.),(.24,-7.60)],n,('metal',rgb(47,60,52)),cap=False)
    k.lathe([(.186,-5.34),(.174,-1.03),(.265,-.72),(.307,-.66)],n,TEAL,cap=False)
    rng = np.random.default_rng(316+variant)
    vv = np.arange(n+1)*2*pi/n
    if fine:
        bands = [(-7.72,.24),(-6.93,.308),(-6.49,.293),(-6.09,.264),(-5.63,.216),(-5.283,.192)]
        rings = []
        for j,(h,r) in enumerate(bands):
            row = []
            for a in vv[:-1]:
                R = r+rng.uniform(-.012,.023)
                row.append((R*cos(a),h+rng.uniform(-.076,.076),R*sin(a)))
            rings.append(row+[row[0]])
        for j in range(5):
            lo,hi = rings[j:j+2]
            v,w = (1-j*.2,.8-j*.2)
            for i in range(n):
                u,t = i/n,(i+1)/n
                picture(k,[lo[i],hi[i],hi[i+1],lo[i+1]],'pile_fouled',WEED,[(u,v),(u,w),(t,w),(t,v)])
        # Break the silhouette with mussel lips and hanging ribbons of weed.
        for i in range(12):
            a = i*2.4+variant
            r = rng.uniform(.339,.43)
            h = rng.uniform(-7.39,-6.73)
            y = rng.uniform(-6.6,-6.36)
            def pt(t,d,b):
                return (d*cos(a+t),b,d*sin(a+t))
            k.poly([pt(-.14,.254,y),pt(-.02,.338,y+.084),pt(.182,.268,y-.025),pt(.032,.293,y-.087)],
                   ('metal',rgb(53,53+i,63+i)))
            k.poly([pt(-.2,.26,y-.06),pt(.034,.32,y-.08),pt(-.065,r,h)],
                   ('weed',rgb(98,101+i*3,42)))
        for y in (-1.18,-4.31,-5.37):
            k.lathe([(.202,y-.078),(.209,y+.072)],n,IRON,cap=False)
            for a in np.arange(4)*pi/2:
                with k.at(0,y,0,a/DEG):
                    k.box(-.035,-.035,.19,.035,.035,.238,RUST,'b')
                    k.poly([(-.037,-.042,.212),(.031,-.042,.212),(-.006,-rng.uniform(.18,.39),.196)],RUST)
    else:
        k.lathe([(.24,-7.71),(.285,-6.97),(.213,-6.23),(.19,-5.29)],n,WEED,cap=False)
    return k.arrays()


def pier(b):
    pile = {(fine,i):piling(fine,i) for i in range(3) for fine in (True,False)}
    total = 0
    # 35 narrow, five promenade, ten pavilion bents. Keep an unbraced
    # path between the central and first southern file of columns.
    for j,x in enumerate(6.+np.arange(50)*4.65):
        if j%10==0:
            start = x
            m = Model(b,'iron%d'%j,PIER,1.1,-4*DEG,43,410,'steel')
            m.o = m.point(start,0,0)
        X = x-start
        n,w = (17,21) if x>=188 else (11,13) if 108<=x<=128 else (5,5.5)
        total += n
        zs = np.linspace(.76-w,w-.76,n)
        for k in m.pair:
            for i,z in enumerate(zs):
                stamp(k,pile[k.fine,(j+i)%3],X,0,z,120*((j+i)%3))
            k.box(X-.134,-.72,-w,X+.134,-.113,w,TEAL)
            if k.fine:
                k.box(X-.21,-.733,-w,X+.21,-.666,w,IRON)
            lo = 0 if j==0 else round((x-2.325)*4)
            hi = 944 if j==49 else round((x+2.325)*4)
            def wide(u):
                return np.interp(u,[0,103,108,128,133,182,188,236],[5.5,5.5,13,13,5.5,5.5,21,21])-.018
            boards = []
            stride = 1 if k.fine else 4
            for plank in range(lo,hi,stride):
                edge = min(hi,plank+stride)*.25
                a = plank*.25
                W = wide((a+edge)*.5)
                boards.append((a-start,-.056,-W,edge-start-(.012 if k.fine else 0),0,W))
            k.boxes(boards,'planks','fb' if k.fine else 'flrb')
            # Carry the planking. No continuous false ceiling below it.
            zmax = 4.71 if x<188 else 20.24
            for z in np.linspace(-zmax,zmax,5 if zmax<6 else 17):
                k.box(X-2.35,-.416,z-.09,X+2.35,-.054,z+.09,TAR,'ud')
            if j%2==0:
                p,q = [],[]
                for i,(a,c) in enumerate(zip(zs[:-1],zs[1:])):
                    if abs(a)<.12 or (i>0 and i<n-2 and j%4==0): continue
                    p.extend([(X+.18,-5.38,a),(X-.18,-1.15,a)])
                    q.extend([(X+.18,-1.15,c),(X-.18,-5.38,c)])
                k.bars(p,q,.092,TEAL,.1)
                if k.fine:
                    for z in (-4.74,4.74):
                        k.bars([(X,-2.5,z),(X+2.09,-.51,z)],[(X+2.09,-.51,z),(X+4.65,-2.5,z)],.11,TEAL)
            if x<188:
                # The maintenance walk has a handrail and a toe strip.
                k.box(X-2.33,-3.15,.65,X+2.33,-3.04,1.68,PLANK)
                k.box(X-2.33,-3.14,1.634,X+2.33,-2.93,1.71,TEAL)
                k.rail([(X-2.326,-3.04,1.67),(X+2.326,-3.04,1.67)],.93,IRON,2.42,2)
                k.bars([(X,-3.18,.0),(X,-3.18,1.74)],[(X,-3.18,2.38),(X,-4.31,2.38)],.124,RUST)
                if j in (2,8,21):
                    k.tube([(X,-.65,1.14),(X,-.704,1.14)],.067,IRON)
                    lantern(k,X,-.693,1.14)
        for z in zs:
            wall(m,(X-.035,z),(X+.035,z),.177,-14,-.65)
        if j%2==0:
            for i,(a,c) in enumerate(zip(zs[:-1],zs[1:])):
                if abs(a)<.12 or (i>0 and i<n-2 and j%4==0): continue
                # The two diagonals bolt onto opposite cheeks of a pile.
                # A narrow inclined PLAT supports a foot along the entire iron.
                for A,C,off in ((a,c,.18),(c,a,-.18)):
                    startPt,endPt = (X+off,-5.28,A),(X+off,-1.05,C)
                    m.floor(startPt,endPt,.053,.19,2|2048)
                    m.grip(startPt,endPt,kind=BEAM,flags=TOP|SOUND|WET,room=.106*M)
        if x<188:
            m.floor((X-2.33,-3.04,1.16),(X+2.33,-3.04,1.16),.515,.113,2)
            wall(m,(X-2.33,1.67),(X+2.33,1.67),.03,-3.04,-2.11)
            m.grip((X-2.33,-3.04,.65),(X+2.33,-3.04,.65),(0,-1),flags=TOP|WET)
            if j in (2,8,21):
                b.light(m,(X,-1.15,1.12),4.6,power=1.13)
            if j in (5,13,25,38):
                for k in m.pair:
                    ladder(k,X+1.12,.36,-7.42,-3.04)
                m.ladder(X+1.12,.36,-7.42,-3.04,(0,-1))
    print('iron piles',total,flush=True)
    assert total==400
    m = Model(b,'landing',PIER,1.1,-4*DEG,55,330,'steel')
    m.o = m.point(236,0,10)
    for k in m.pair:
        for x in (1.04,4.42):
            for z in (-1.79,1.79):
                k.lathe([(.216,-14),(.216,-5.6),(.191,-5.42)],8,TAR,(x,0,z))
                k.box(x-.21,-5.97,-2,x+.21,-5.64,2,TAR)
        k.box(.39,-5.66,-2.01,4.92,-5.52,2.01,TEAL)
        k.boxes([(.39+i*.18,-5.52,-2.,.563+i*.18,-5.42,2.) for i in range(25)],PLANK)
        for z in (-1,1):
            k.rail([(.6,-5.42,1.91*z),(3.51,-5.42,1.91*z)],.95,ZINC)
            k.box(.29,-5.48,.56*z,.432,.97,.56*z+.07,TEAL)
        with k.at(.43,0,0,90):
            ladder(k,0,0,-5.42,.13)
    for s in (-1,1):
        wall(m,(0,.83*s),(0,11*s if s>0 else -31),.048,0,1.13)
        for x in (1.04,4.42):
            wall(m,(x-.03,1.79*s),(x+.03,1.79*s),.193,-14,-5.42)
        wall(m,(.6,1.91*s),(3.51,1.91*s),.036,-5.42,-4.47)
    m.floor((.39,-5.42,0),(4.91,-5.42,0),2,.25,2)
    m.ladder(.43,0,-5.42,0,(1,0))
    m.grip((4.91,-5.42,-2),(4.91,-5.42,2),(1,0),flags=TOP|WET)


def ladder(k,x,z,y,H):
    for s in (-1,1):
        k.tube([(x+s*.278,y,z),(x+s*.278,H+.21,z),(x+s*.278,H+.28,z-.126),(x+s*.278,H+.04,z-.31)],.041,ZINC)
    k.bars([(x-.27,h,z) for h in np.arange(y+.16,H,.298)],[(x+.27,h,z) for h in np.arange(y+.16,H,.298)],.04,IRON)


def mole(b):
    p = b.p
    x,z = p['a'][:,::2].T/S
    use = (x>350)&(x<406)&(z>151)&(z<181)&(abs(p['half']/M-4.1)<.01)&(p['a'][:,1]==0)
    rows = p[use]
    rows = rows[np.argsort(rows['a'][:,0])]
    assert len(rows)>14
    rng = np.random.default_rng(178)
    for i,r in enumerate(rows):
        a,c = r['a'][::2].astype(float)/S,r['b'][::2].astype(float)/S
        angle = atan2(*(c-a)[::-1])
        L = np.linalg.norm(c-a)/B
        if i%5==0:
            m = Model(b,'armour%d'%i,a,near=66,far=395,matter='stone')
        # The same tangent and height describe the footing, armour and holds.
        q = Model(b,'segment%d'%i,a,angle=angle)
        b.models.pop()
        for k,f in zip(m.pair,q.pair):
            f.box(-.26,-13.,4.,L+.26,-6.48,8.7,'rustic')
            f.box(-.23,-7.,4.4,L+.23,-5.11,7.18,'rustic')
            f.box(-.18,-5.37,4.18,L+.18,-4.16,5.7,WEED)
            for j in range(3):
                d,D = j*L/3,(j+1)*L/3
                picture(f,[(d,-6.72,-4.97),(D,-6.72,-4.97),(D,-3.3,-4.58),(d,-3.3,-4.58)],'wall_tide',WEED,UV,two=True)
        wall(q,(0,2.02),(L,2.02),.62,0,1.7,'stone')
        wall(q,(0,3.77),(L,3.77),.45,-7.,2.99,'stone')
        q.floor((0,1.7,2.37),(L,1.7,2.37),.94,1.71)
        q.floor((0,3.,3.77),(L,3.,3.77),.456,1.37)
        q.grip((0,1.7,1.4),(L,1.7,1.4),(0,-1),flags=TOP|WET)
        q.grip((0,3.,4.26),(L,3.,4.26),(0,1),flags=TOP|WET)
        wall(q,(0,6.56),(L,6.56),2.01,-13,-6.48,'stone')
        for j in range(4):
            for t in np.arange(0,L,1.52):
                x = t+rng.uniform(.0,.44)+.48*(j%2)
                z = 5.12+j*1.18+rng.uniform(-.21,.21)
                y = -3.46-j*.836+rng.uniform(-.49,.45)
                w,d = rng.uniform(.89,1.39),rng.uniform(.79,1.17)
                points = np.array([[w*cos(a)*rng.uniform(.84,1.16),d*sin(a)*rng.uniform(.77,1.21)] for a in np.arange(7)*2*pi/7+rng.uniform(0,.74)])
                for k in q.pair:
                    if not k.fine:
                        k.box(x-w,y-1.97,z-d,x+w,y,z+d,'granite')
                        continue
                    lower = [(x+u,y-2.05,z+v) for u,v in points]
                    tilt = rng.uniform(-.27,.27)
                    size,offset = rng.uniform(.54,.87),rng.uniform(-.177,.179)
                    shoulder = [(x+u,y-rng.uniform(.34,.84)+v*tilt,z+v) for u,v in points]
                    top = [(x+u*size+offset,y+tilt*u-v*.157,z+v*size) for u,v in points]
                    shade = rng.integers(137,198)
                    k.poly(top[::-1],('granite',rgb(shade,shade-5,shade-9)))
                    for l in range(7):
                        a = rng.uniform(.05,.69)
                        h = rng.uniform(.02,.26)+j*.114
                        for r0,r1,v0,v1 in ((lower,shoulder,h+.42,h+.16),(shoulder,top,h+.16,h)):
                            picture(k,[r0[l-1],r1[l-1],r1[l],r0[l]],'rock_armour',WEED,
                                    [(a,v0),(a,v1),(a+.215,v1),(a+.215,v0)],ao=.88)
                wall(q,(x-.29*w,z),(x+.29*w,z),d*.69,y-2.05,y,'stone')
                q.floor((x-w*.62,y,z),(x+w*.62,y,z),d*.67,.95)
                if j<3:
                    q.grip((x-w*.54,y,z+d*.72),(x+w*.54,y,z+d*.72),(0,1),flags=TOP|WET)
        for k,f in zip(m.pair,q.pair):
            dx,_,dz = (q.o-m.o)/M
            stamp(k,f.arrays(),dx,0,-dz,angle/DEG)
    # Close the root against the existing quay, including the seaward toe.
    m = Model(b,'root',(350.4,151.5),far=340,matter='stone')
    for k in m.pair:
        k.box(-3.3,-12.,-4.32,.42,-.031,4.18,'rustic')
        k.box(-3.3,-.22,-4.36,.4,.018,4.26,'setts')
        k.box(-1.19,-11.,1.394,.29,1.695,4.19,'rustic')
        k.box(-1.24,1.652,1.372,.27,1.708,3.46,'granite')
        k.box(-1.19,.0,3.43,.18,2.96,4.11,'rustic')
        k.box(-1.28,2.86,3.31,.25,3.,4.25,'granite')
        for j in range(10):
            x = j*.294-2.79
            k.box(x,0,-.03,x+.299,.17*(j+1),1.395,'granite')
            if k.fine:
                m.floor((x,.17*(j+1),.68),(x+.3,.17*(j+1),.68),.714,.31)
    m.floor((-.01,1.7,.68),(.15,1.7,.68),.715,1.7)
    m.floor((-1.24,1.708,2.41),(.27,1.708,2.41),1.04,1.72)
    wall(m,(-1.19,2.39),(.21,2.39),1.,-8.,1.7,'stone')
    wall(m,(-1.19,3.77),(.21,3.77),.44,.0,3.,'stone')
    m.floor((-3.3,.018,0),(.45,.018,0),4.24,12.)
    m = Model(b,'gallery',(406.774,181.508),near=65,far=410,matter='steel')
    for k in m.pair:
        k.lathe([(2.33,20.48),(3.12,20.72),(3.12,20.85),(2.5,20.85)],24,ZINC,cap=False)
        for a in np.arange(12)*pi/6:
            k.bars([(1.82*cos(a),19.29,1.82*sin(a))],[(3.*cos(a),20.73,3.*sin(a))],.095,IRON)
        with k.at(0,0,0,90):
            ladder(k,0,3.23,.51,20.86)
            for h in np.arange(2,20,2):
                k.box(-.33,h,1.76,.33,h+.095,3.24,IRON)
    m.ladder(3.23,0,.51,20.86,(1,0))
    # Keep the outer gallery accessible without an invisible full-width
    # cylinder inside its narrowing lantern.
    def cut_rail(p,v,t,lod):
        x,y,z = p[t].mean(1).T
        return ~((x>2.31)&(y>20.86)&(y<22.04)&(abs(z)<.78))
    b.remesh('lighthouse.0.0',cut_rail)
    wall(m,(-.05,0),(.05,0),1.45,20.86,23.9,'steel')
    for a in np.arange(16)*pi/8:
        p,q = [(3.08*cos(t),20.86,3.08*sin(t)) for t in (a,a+pi/8)]
        m.grip(p,q,(cos(a+pi/16),sin(a+pi/16)),flags=TOP|SOUND)
    m.floor((-2.49,20.86,0),(2.49,20.86,0),1.76,.34)
    m.floor((0,20.86,-2.49),(0,20.86,2.49),1.76,.34)
    m.floor((2.4,20.86,0),(3.22,20.86,0),.53,.24)




def market(b):
    # Keep the permanent tables. Move the catch (including the auction hall's
    # old trays) onto the same clock as the porters outside.
    m = Model(b,'move_auction',FISH,angle=81*DEG,near=37,far=125)
    def strip(p,v,t,lod):
        x,y,z = p[t].mean(1).T
        product = (abs(z)>2.3)&(abs(z)<4.)&(abs(x)<26.5)&(y>1.045)&(y<1.67)
        return ~product
    b.remesh('fish_market.0.0',strip)
    for k in m.pair:
        for i,x in enumerate((-21,-15,-9,-3,3)):
            for j in range(6):
                u = x+(j%3-1)*.764
                z = 10.81+.528*(j//3)
                with k.at(u,0,z,turn=2.5*sin(i*31+j)):
                    for h in range(2 if j==i else 1):
                        crate(k,0,.25*h,0,(BLUE,WHITE,BLUE,ORANGE,CREAM)[(j+i*2+h)%5],True)
            lantern(k,x,3.36,8.81)
        if k.fine:
            for x in range(-24,25,6):
                if x!=0:
                    for z in (3.15,-3.15):
                        for j in (-1,0,1):
                            crate(k,x+j*1.046,1.048,z,CREAM,True)
        # Hanging spring balance, dial with brass bezel, needle and pan.
        with k.at(-18,0,10.61):
            for a in np.arange(3)*2*pi/3:
                k.tube([(.464*cos(a),.0,.464*sin(a)),(0,2.13,0)],.037,IRON)
            k.tube([(0,2.13,0),(0,.98,0)],.019,ZINC)
            with k.at(0,1.65,0,tilt=90):
                k.lathe([(.236,-.061),(.236,.061)],16,BRASS)
                k.lathe([(.204,.064),(.204,.078)],16,CREAM)
            for a in np.linspace(-2.4,2.4,19):
                k.tube([(r*sin(a),1.65+r*cos(a),.083) for r in (.156,.194)],.009,NIGHT,4)
            k.tube([(0,1.65,.093),(.1,1.767,.093)],.012,RED)
            k.lathe([(.28,.713),(.361,.787),(.361,.824),(.298,.768)],12,ZINC)
            for a in np.arange(3)*2*pi/3:
                k.tube([(.345*cos(a),.8,.345*sin(a)),(0,1.06,0)],.009,ZINC)
        # Washed-down hose, kinked loosely beside the drain.
        k.tube([(-23.06,.78,9.64),(-23.08,.06,9.97),(-23.6,.035,10.61),(-23.54,.035,11.96),
                (-22.85,.035,12.24),(-22.46,.035,11.94),(-22.39,.035,11.46),(-22.57,.035,10.84)],.031,GREEN)
        k.tube([(-22.57,.035,10.84),(-22.52,.035,10.64)],.043,BRASS)
        for x in (-21,-9,3):
            with k.at(x,0,9.78):
                k.box(-1.99,3.41,-.07,1.99,4.12,.07,TEAL)
                k.letters({-21:'LANDINGS',-9:'AUCTION',3:'SHELLFISH'}[x],0,3.57,.09,.354,CREAM,deep=.024)
    m = Model(b,'move_gull',FISH,near=22,far=72)
    for k in m.pair:
        k.tube([(-.262,.194,0),(-.14,.21,0),(.056,.213,0),(.133,.244,0),(.16,.32,0)], [.014,.074,.099,.061,.052],WHITE,7)
        k.lathe([(.042,.29),(.067,.333),(.052,.385),(0,.401)],8,WHITE,(.166,0,0))
        k.tube([(.218,.341,0),(.288,.327,0),(.293,.317,0)],[.016,.011,.006],YELLOW,6)
        for s in (-1,1):
            k.tube([(.011,0,s*.044),(-.023,.074,s*.044),(.004,.166,s*.044)],.011,BRASS,5)
            k.tube([(-.29,.226,.022*s),(-.13,.246,.063*s),(.049,.247,.069*s)],[.01,.049,.031],('paint',rgb(127,139,155)),6)
            k.box(.183,.349,s*.059-.008,.196,.362,s*.059+.008,NIGHT)


def quay(b):
    # The measured wall in m12c turns a little at each ashlar return.
    r = b.w
    x,v = r['a'].T/S
    rows = r[(abs(r['low']+4360)<1)&(x>339)&(x<351)&(v>=94)&(v<151)&(r['half']>.24*M)]
    rows = rows[np.argsort(rows['a'][:,1])]
    for i,t in enumerate(rows):
        a,d = t['a']/S,(t['b']-t['a'])/M
        l = np.linalg.norm(d)
        m = Model(b,'wall%d'%i,a,angle=atan2(d[1],d[0]),near=42,far=185,matter='stone')
        if not i%5:
            parent=m
        else:
            b.models.pop()
        off = .64 if a[1]<122 else .558
        for k in m.pair:
            for j in range(3):
                u,U = l*j/3,l*(j+1)/3
                picture(k,[(u,-6.96,off+.13),(U,-6.96,off+.13),(U,-3.49,off),(u,-3.49,off)],
                        'wall_tide',WEED,UV,two=True)
            if a[1]<126 and a[1]>118: continue
            for u in (1.43,6.23):
                z = off+.13
                k.box(u-.152,-8.31,z-.27,u+.152,-.13,z+.18,TAR)
                for y in (-.46,-2.09,-3.82,-5.61):
                    k.box(u-.18,y-.064,z-.21,u+.18,y+.064,z+.2,IRON)
                    if k.fine:
                        with k.at(u,y,z+.202,tilt=90):
                            k.lathe([(.047,0),(.047,.036)],6,RUST)
                if k.fine: wall(m,(u-.04,z),(u+.04,z),.13,-8.31,-.13,'wood')
            if a[1]>=126.:
                # A clear 3.7 m opening for wow's landing derrick.
                u = 6.67 if a[1]<142 or a[1]>145 else 8.32
                if abs(a[1]-130)<.8: u = 1.74
                k.lathe([(.3,.026),(.3,.105),(.192,.14),(.173,.452),(.31,.537),(.314,.626),(.22,.68),(0,.68)],10,IRON,(u,0,-.371))
                k.lathe([(.32,.541),(.32,.58)],10,YELLOW,(u,0,-.371))
                if k.fine:
                    wall(m,(u-.04,-.371),(u+.04,-.371),.194,0,.68)
                    coil(k,u-.79,.043,-.58,.32)
                if abs(a[1]-138)<.8 or abs(a[1]-126)<.8:
                    ladder(k,3.72,off+.38,-6.98,.08)
                    if k.fine: m.ladder(3.72,off+.38,-6.98,.06,(0,1))
                for j in range(3):
                    X = u-.81+.44*j
                    if j==2: k.box(X+.392,-.397,off-.18,X+.488,-.245,off+.32,RUST)
                    line(k,(X,-.32,off+.27),(X+.44,-.32,off+.27),.65,.021,IRON)
                    k.box(X-.048,-.397,off-.18,X+.048,-.245,off+.32,RUST)
        if parent!=m:
            offset = m.o-parent.o
            offset[::2] = offset[::2]@parent.axes.T
            axis = m.axes@parent.axes.T
            for k,f in zip(parent.pair,m.pair):
                stamp(k,f.arrays(),*(offset/M),atan2(axis[1,0],axis[0,0])/DEG)
    print('quay wall panels',len(rows))


def pools(b):
    # Feet of the first exposed piles. Read the actual sand grid if the
    # merged town has it. m12c itself uses two sloped PLAT strips per bay.
    m = Model(b,'pools',PIER,angle=-4*DEG,near=32,far=94,matter='stone')
    p = b.p
    p = p[(p['a'][:,0]>330*S)&(p['a'][:,2]>79*S)&(p['a'][:,2]<93*S)&(p['a'][:,1]<-3*M)]
    grid = b.read('SAND','i2').reshape(193,1025) if b'SAND' in b.s else None
    def height(x,z):
        uv = m.point(x,0,z)[::2]
        if grid is not None:
            a,c = uv/S*[4,8]-[328*4,0]
            i,j = int(a),int(c)
            f,g = a-i,c-j
            r,t = grid[i:i+2,j:j+2]
            return float((1-f)*r[0]+(f-g)*t[0]+g*t[1] if f>g else (1-g)*r[0]+(g-f)*r[1]+f*t[1])/M
        a,d = p['a'][:,::2],p['b'][:,::2]-p['a'][:,::2]
        f = ((uv-a)*d).sum(1)/(d*d).sum(1)
        near = np.linalg.norm(uv-a-f[:,None]*d,axis=1)
        yes = (near<p['half'])&(f>=0)&(f<=1)
        return float((p['a'][:,1]+f*(p['b']-p['a'])[:,1])[yes].max(initial=-6.1*M)/M)
    for i,(x,z) in enumerate(((10.65,-2.37),(15.3,0),(19.95,4.74),(19.95,-4.74))):
        h = height(x,z)+.052
        print('pool',m.point(x,0,z)[::2]/S,round(h,3))
        for k in m.pair:
            rim = []
            for a in np.arange(22)*pi/11:
                r = .94+.12*sin(5*a+2*i)+.074*cos(9*a)
                X,Z = x+1.28*r*cos(a),z+.81*r*sin(a)
                y = min(height(X,Z)-.04,h-.065)
                rim.append((X,h,Z))
                if k.fine:
                    with k.at(X,y,Z,-a/DEG,scale=(.82,1,1.34)):
                        k.lathe([(.193,-.16),(.207,h-y-.034),(.172,h-y+.046+.036*cos(7*a)),(.072,h-y+.073+.047*cos(7*a))],
                                6,('granite',rgb(117,118+int(22*cos(a*6)),96)))
            k.poly(rim[::-1],'water')
            if k.fine:
                picture(k,[(x-.74,h-.032,z+.58),(x+.74,h-.032,z+.58),(x+.74,h-.032,z-.58),(x-.74,h-.032,z-.58)],'pool_floor',WEED,UV)
        m.floor((x-.91,h-.034,z),(x+.91,h-.034,z),.641,.33)

def main(old,new):
    assert old.resolve()!=new.resolve()
    new.mkdir(exist_ok=True,parents=True)
    with tempfile.TemporaryDirectory(dir=new) as td:
        out = Path(td)
        b = Beach(old)
        adjust(b)
        sheets(old,out)
        for fn in (slipway,lofts,pier,mole,market,quay,pools):
            print(fn.__name__,flush=True)
            fn(b)
        assert len(b.slots)>=len(b.models)
        b.save(out)
        for name in ('city.trc','street.tex'):
            os.replace(out/name,new/name)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:3]))
