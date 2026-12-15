"""Append an original, untextured city to the TRR 2.8 beta Home, leaving build/ intact.
Run python -I gray_city.py OUTPUT_DIRECTORY. Also see TR1-Gray-City in the game directory.
World rectangles are half open, north is +Z, heights are in clicks above the market."""
import argparse
import hashlib
import json
import math
import random
import struct
import sys
from collections import defaultdict, deque
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import people
import trlev
import trg
from country import Country, SUN
from interior import VDT

BASE = {
    'GYM.PHD': '981d5a7b20c985b6ea63a56b5a057ab784dd03d9ace8496c9f012792432f1a31',
    'GYM.TRG': '969940a6104ed5b4788fb74c223c326c394cba8555d65ed09a52edba660abfc5',
}
S, Y, SKY = 1024, 2560, -24576
X0, Z0, W, D = 12, 80, 22, 24
X1, Z1 = X0+4*W, Z0+4*D
MARKET, AVENUE, FIRST = 104, 119, 120
OT = 1569  # existing opaque, solid 8x8 swatch, no new classic object texture
CARD = ((1,0), (-1,0), (0,1), (0,-1))
PACK = '<i4f6i'
def sha(data):
    return hashlib.sha256(data).hexdigest()

def rect(x0,z0,x1,z1):
    for x in range(x0,x1):
        for z in range(z0,z1):
            yield x,z

def section(i,j):
    return FIRST + i + j*4

def layout():
    """Every piece of walkable geometry, including the steps, has an actual sector floor."""
    rng = random.Random(1042067)
    areas = {AVENUE: (20,67,27,Z0)}
    heights, paint, parcels = {}, {}, []
    def mass(x,z,w,d,h,tone):
        for p in rect(x,z,x+w,z+d):
            assert p in heights and heights[p] < h <= 96, (p,h)
            heights[p], paint[p] = h,tone

    def tower(x,z,w,d,h,style):
        tone = rng.choice((.73,.82,.94,1.05,1.12))
        parcels.append([x,z,w,d,h,style])
        if style == 'spire':
            mass(x,z,w,d,14,tone*.84)
            mass(x+1,z+1,w-2,d-2,h-18,tone)
            mass(x+2,z+2,w-4,d-4,h-5,tone*1.1)
            mass(x+w//2,z+d//2,1,1,h,.68)
        elif style == 'terrace':
            # A six-step ledge course up to a broad flat roof.
            for k in range(w):
                mass(x+k,z,1,d,min(h,2*(k+1)),tone*(.9+.03*k))
        elif style == 'slab':
            mass(x,z,w,d,h,tone)
            if w>=3 and d>=3 and rng.random()<.74:
                mass(x+1,z+1,w-2,d-2,h+2,.69)
        else:
            mass(x,z,w,d,8,tone*.86)
            mass(x+1,z+1,w-2,d-2,h,tone)
            if h>=24:
                mass(x+1,z+1,2,2,h+4,.73)

    for i in range(4):
        for j in range(4):
            x,z=X0+i*W,Z0+j*D
            areas[section(i,j)] = x,z,x+W,z+D
    for a in areas.values():
        for p in rect(*a):
            heights[p],paint[p] = 0,1
    # Two pairs of low piers framing a five-sector-wide entry, with open sky.
    for x in [20,26]:
        for z in [69,77]:
            mass(x,z,1,1,19,.96)
    for j in range(4):
        for i in range(4):
            x,z,_,_=areas[section(i,j)]
            if (i,j)==(1,1):
                # Forum: stepped plinth, offset pair of blades, four low benches.
                for k in range(3):
                    mass(x+6+k,z+7+k,10-2*k,10-2*k,k+1,1.04-.09*k)
                mass(x+9,z+10,2,3,30,.60)
                mass(x+11,z+11,2,3,42,1.18)
                for dz in (4,19):
                    for dx in (5,13):
                        mass(x+dx,z+dz,4,1,2,.83)
                continue
            for a in range(2):
                for b in range(2):
                    u,v=x+3+11*a,z+3+12*b
                    plot = (i,j,a,b)
                    if plot in [(1,2,1,0),(2,2,0,0)]:
                        tower(u,v,6,6,88,'spire')
                    elif plot in [(0,0,0,0),(0,3,0,1),(3,1,1,1),(2,0,0,1)]:
                        tower(u,v,6,6,10,'terrace')
                    elif plot in [(0,1,1,0),(2,2,1,1),(3,3,0,0)]:
                        # Terraced pocket squares, four short posts around the steps.
                        mass(u+1,v+1,4,4,1,1.14)
                        mass(u+2,v+2,2,2,2,.83)
                        for ox in (0,5):
                            for oz in (0,5):
                                mass(u+ox,v+oz,1,1,5,.77)
                    else:
                        h0 = 12+int(max(0,1-math.hypot(u-54,v-124)/49)*37)
                        h = rng.randrange(h0,h0+16)
                        if (i,j)==(3,0):
                            tower(u,v,6,6,rng.choice((11,13,15)),'slab')
                        elif rng.random()<.36:
                            tower(u,v,6,6,h,'podium' if h<46 else 'spire')
                        elif rng.random()<.64:
                            tower(u,v,6,3,h,'slab')
                            tower(u+rng.randrange(2),v+4,5,2,max(10,h-rng.randrange(-4,14)),'slab')
                        else:
                            tower(u,v,2,6,h-2,'slab')
                            tower(u+3,v+rng.randrange(2),3,5,h+rng.randrange(-4,8),'slab')
    return dict(sorted(areas.items())), heights, paint, parcels

def portal_both(L, left, right, axis, at, lo, hi, top, fds):
    for src,dst,side,offset in [(left,right,'E' if axis==0 else 'N',0),
                                (right,left,'W' if axis==0 else 'S',-1)]:
        r = L.rooms[src]
        if dst not in fds:
            fds[dst] = len(L.floordata)
            L.floordata.extend([0x8001,dst])
        for t in range(lo,hi):
            x,z=(at+offset,t) if axis==0 else (t,at+offset)
            sec=sector(r,x,z)
            assert sec == [0,65535,255,-127,255,-127], (src,x,z,sec)
            sec[0]=fds[dst]
        Country.portal(r,dst,side,at*S,lo*S,hi*S,top,Y)

def sector(r,x,z):
    ix,iz=x-r.x//S,z-r.z//S
    assert 0<=ix<r.nx and 0<=iz<r.nz
    return r.sectors[ix*r.nz+iz]

def rooms(L,areas,H):
    r=L.rooms[MARKET]
    assert len(L.rooms)==AVENUE and r.z==52*S and r.x==0
    # Only the closing wall of the market street. Keep its paving, side walls and NPCs.
    def keep(face):
        return not all(r.verts[i][2]==15*S and 20*S<=r.verts[i][0]<=27*S for i in face[:4])
    before=len(r.quads)
    r.quads=[q for q in r.quads if keep(q)]
    assert before-len(r.quads)==49
    for ri,(x,z,x1,z1) in areas.items():
        assert ri==len(L.rooms)
        r=trlev.Room()
        r.x,r.z,r.nx,r.nz=(x-1)*S,(z-1)*S,x1-x+2,z1-z+2
        r.yt,r.yb,r.flags,r.ambient,r.alt=SKY,Y,0x100,4400,-1
        for k in 'verts quads tris sprites portals statics lights sectors vattr vlight2'.split():
            setattr(r,k,[])
        for u,v in rect(x-1,z-1,x1+1,z1+1):
            if x<=u<x1 and z<=v<z1:
                r.sectors.append([0,65535,255,10-H[u,v],255,SKY//256])
            else:
                r.sectors.append([0,65535,255,-127,255,-127])
        L.rooms.append(r)
    fds={}
    portal_both(L,MARKET,AVENUE,1,67,20,27,-7168,fds)
    portal_both(L,AVENUE,FIRST,1,Z0,20,27,SKY,fds)
    for j in range(4):
        for i in range(4):
            ri=section(i,j)
            x,z,x1,z1=areas[ri]
            if i<3:
                portal_both(L,ri,ri+1,0,x1,z,z1,SKY,fds)
            if j<3:
                portal_both(L,ri,ri+4,1,z1,x,x1,SKY,fds)


def street(x,z):
    if z<Z0:
        return .46 if 21<=x<26 else .96
    i,j=(x-X0)%W,(z-Z0)%D
    if 37<=x<53 and 107<=z<125:
        return .80 if (x+z)%2 else .84
    # Set the two avenues apart from the narrower side streets.
    if 53<=x<59 or 125<=z<131:
        return .38
    if min(i,W-1-i, j,D-1-j, abs(i-10.5)+.5,abs(j-11.5)+.5)<=1:
        return .47
    if i in (9,12) or j in (10,13):
        return .50
    return .92

class Surface:
    """One set of faces drives both renderers. Vertices are shared only at equal shading."""
    def __init__(self,rm):
        self.r=rm
        self.faces=[]
        self.cache={}
        self.walls=defaultdict(list)

    def quad(self,q,n,t):
        # TR front faces use (p2-p0) x (p1-p0), unlike the usual GL order.
        self.faces.append((q,n,t))

    def floor(self,x,z,x1,z1,h,t,offset=0):
        y=Y-h*256-offset
        a,b,c,d=[round(f*S) for f in [x,z,x1,z1]]
        self.quad(((a,y,d),(c,y,d),(c,y,b),(a,y,b)),(0,-1,0),t)

    def edge(self,x,z,dx,dz,h0,h1,t,outer=False):
        # dx,dz point from the higher mass toward the street.
        a,k=(x+int(dx>0),z) if dx else (z+int(dz>0),x)
        self.walls[dx,dz,a,h0,h1,t,outer].append(k)

    def emit_walls(self):
        for (dx,dz,plane,base,h,t,outer),keys in self.walls.items():
            keys.sort()
            strips=[]
            a=b=keys[0]
            for k in keys[1:]:
                if k>b+1 or k-a>=4:
                    strips.append((a,b+1))
                    a=k
                b=k
            strips.append((a,b+1))
            # Base, recessed band, facade and pale crown are coplanar material changes.
            cuts=[(base,t)]
            if h-base>=7:
                cuts=[(base,.61*t),(base+1,.85*t),(base+3,.53*t),(base+3.5,t)]
                if h-base>=17 and not outer:
                    for k in range(base+10,h-3,10):
                        cuts.extend([(k,.69*t),(k+.62,t)])
                cuts.extend([(h-1.3,.67*t),(h-.8,1.16*t)])
            cuts.append((h,t))
            # Pre-split tall faces for the game's per-vertex distance fog.
            for (lo,tone),(hi,_) in zip(cuts,cuts[1:]):
                while lo<hi:
                    top=min(lo+12,hi)
                    yt,yb=Y-round(top*256),Y-round(lo*256)
                    for a,b in strips:
                        if dx:
                            q=((plane*S,yt,a*S),(plane*S,yt,b*S),(plane*S,yb,b*S),(plane*S,yb,a*S))
                        else:
                            q=((a*S,yt,plane*S),(b*S,yt,plane*S),(b*S,yb,plane*S),(a*S,yb,plane*S))
                        if dx<0 or dz>0:
                            q=(q[1],q[0],q[3],q[2])
                        self.quad(q,(dx,0,dz),tone)
                    lo=top

    def markings(self,ri,box):
        # Opaque, slightly raised paint. Stop the stripes before the crossroads.
        x,z,x1,z1=box
        def mark(u,v,s,t,light=1.36):
            if x<=u<s<=x1 and z<=v<t<=z1:
                self.floor(u,v,s,t,0,light,6)
        if ri==AVENUE:
            for k in range(z+1,z1,2):
                mark(23.45,k,23.55,k+1)
            for u in [21.1,25.84]:
                for k in range(z,z1,3):
                    mark(u,k,u+.06,min(k+3,z1))
            return
        forum=ri==section(1,1)
        # Border roads are owned one half at a time by each adjacent room.
        for flip in (False,True):
            u,v,w,d=(x,z,W,D) if not flip else (z,x,D,W)
            def stripe(a,b,c,e,t=1.36):
                if flip:
                    mark(b,a,e,c,t)
                else:
                    mark(a,b,c,e,t)
            for k in [u,u+w//2,u+w]:
                major=k==(128 if flip else 56)
                if k==u+w//2 and forum:
                    continue
                if k in ([Z0,Z1] if flip else [X0,X1]):
                    continue
                if major:
                    mid=k+.08 if k==u else k-.16
                    for pos in [v+3,v+d//2+3]:
                        stripe(mid,pos,mid+.08,pos+d//2-6)
                        # Zebra crossings on the broad avenues.
                        for r in range(5):
                            m=k+(.25+r*.52)*(1 if k==u else -1)
                            stripe(m-.12,pos-.73,m+.12,pos-.08)
                elif k==u or k==u+w//2:
                    for pos in (v+3,v+5,v+7,v+d//2+3,v+d//2+5,v+d//2+7):
                        stripe(k+.015,pos,k+.095,pos+1)
            # A single white stop line at the head of each central carriageway.
            if not forum:
                m=u+w//2
                stripe(m-1.9,v+3.15,m-.16,v+3.27)
                stripe(m+.16,v+d-3.27,m+1.9,v+d-3.15)
        if forum:
            for k in range(4):
                a,b=38+3.5*k,109+3.5*k
                for i in (108,123):
                    mark(a,i,a+3.5,i+.18)
                for i in (37,52):
                    mark(i,b,i+.18,b+3.5)

    def mesh(self,ri,box,H,paint):
        for x,z in rect(*box):
            h=H[x,z]
            t=paint[x,z] if h else street(x,z)
            self.floor(x,z,x+1,z+1,h,t)
            for dx,dz in CARD:
                adj=x+dx,z+dz
                if adj not in H:
                    if z==67 and dz==-1:
                        continue   # market exit
                    # retaining walls close the entire rim including the sides of the approach
                    self.edge(x+dx,z+dz,-dx,-dz,h,27 if ri==AVENUE else 15,.86,True)
                elif H[adj]<h:
                    self.edge(x,z,dx,dz,H[adj],h,t)
        self.emit_walls()
        self.markings(ri,box)

    def bake(self,grid,layer):
        Q=np.array([p for p,n,t in self.faces],dtype=np.int32)
        normals=np.array([n for p,n,t in self.faces])
        winding=np.cross(Q[:,2]-Q[:,0],Q[:,1]-Q[:,0])
        assert np.all((winding*normals).sum(1)>0)
        N=normals.repeat(4,axis=0)
        tint=np.array([t for p,n,t in self.faces]).repeat(4)
        P=Q.reshape(-1,3)
        # Ray march the actual roof heights for baked per-vertex sun and soft contact shade.
        world=P/S
        sample=world+N*.055+(Q.mean(1).repeat(4,axis=0)/S-world)*.025
        sun=np.maximum(0,N@SUN/.71)
        for step in np.arange(.09,23,.43):
            px,py,pz=(sample+SUN*step).T
            sun[grid[px.astype(int),pz.astype(int)]>(2.5-py)*4+.06]=0
        ao=np.zeros(len(P))
        for dx,dz in CARD:
            a,b,c=sample.T
            ao+=(grid[(a+dx*.18).astype(int),(c+dz*.18).astype(int)]>(2.5-b)*4+.12)
        ambient=(1-.067*ao)*(1-.115*(1+N[:,1])*np.clip((P[:,1]+400)/2850,0,1))
        daylight=tint*(.68*ambient+.41*sun)
        # Both renderers have a constant-colour swatch; the shades come from vertex light.
        r=self.r
        local=P-[r.x,0,r.z]
        assert abs(local).max()<32767
        lights=np.clip(7950-daylight*6350,400,7900).astype(int)
        indices=[]
        for (x,y,z),lum in zip(local.tolist(),lights.tolist()):
            key=(x,y,z,lum//100*100)
            if key not in self.cache:
                self.cache[key]=len(r.verts)
                r.verts.append(key)
            indices.append(self.cache[key])
        r.quads=[tuple(indices[k:k+4])+(OT,) for k in range(0,len(indices),4)]
        assert len(r.verts)<3900 and len(r.quads)<32767, (len(r.verts),len(r.quads))
        r.vattr=[0]*len(r.verts)
        r.vlight2=[v[3] for v in r.verts]
        v=np.zeros(len(P),VDT)
        v['p'][:,:3]=local
        v['n'][:,:3]=N*127+127
        v['n'][:,3]=layer
        v['l'][:,:3]=np.minimum(255,np.outer(sun*tint,[142,144,144])).round()
        v['c'][:,:3]=np.minimum(255,np.outer(ambient*tint,[122,126,129])).round()
        v['l'][:,3],v['c'][:,3]=106,142
        return v


def hd(T,L,areas,H,paint,factory=Surface):
    b=T['blob']
    ni,nv=struct.unpack_from('<II',b)
    ix=np.frombuffer(b,'<u4',ni,8).copy()
    vertices=np.frombuffer(b,VDT,nv,8+4*ni)
    assert len(b)==8+4*ni+nv*20 and len(T['rooms'])==AVENUE+1
    # Replace exactly the old NEND triangles, keeping all other ranges (including sky) stable.
    rec=T['rooms'][MARKET]
    head=struct.unpack(PACK,rec['r44'])
    a,c=head[5:7]
    old=ix[a:a+c].reshape(-1,3)
    points=vertices['p'][old][:,:,:3]
    cap=(points[:,:,0].min(1)>=20*S)&(points[:,:,2].min(1)>=(15*S-112))
    assert cap.sum()==1266 and head[8]==head[10]==0
    keep=old[~cap].ravel()
    end=a+len(keep)
    ix[a:end]=keep
    ix[end:a+c]=0
    rec['r44']=struct.pack(PACK,*head[:5],a,len(keep),end,0,end,0)
    layer=T['ids'].index(1200)+1  # one opaque neutral texel of the market paving
    sample_start=24*sum(r.nx*r.nz for r in L.rooms[:MARKET])
    sample=T['amb'][sample_start:sample_start+24]
    assert len(sample)==24
    sky=T['rooms'].pop()
    grid=np.zeros((max(x for x,z in H)+33,max(z for x,z in H)+33),float)
    for key,h in H.items():
        grid[key]=h
    blocks=[]
    add=0
    for i,box in areas.items():
        r=L.rooms[i]
        s=factory(r)
        s.mesh(i,box,H,paint)
        blocks.append(s.bake(grid,layer))
        start=ni+add
        count=6*len(s.faces)
        add+=count
        finish=start+count
        record=struct.pack(PACK,0,0,0,0,0,start,count,finish,0,finish,0)
        assert i==len(T['rooms'])
        T['rooms'].append(dict(n44=1,r44=record,flags=0,pad=0,m=0,r28=b''))
        T['amb']+=sample*(r.nx*r.nz)
        T['nsec']+=r.nx*r.nz
    T['rooms'].append(sky)
    raw=np.concatenate(blocks).view('V20')
    unique,remap=np.unique(raw,return_inverse=True)
    newix=(remap.reshape(-1,4)[:,[0,1,2,0,2,3]].ravel()+nv).astype('<u4')
    assert len(newix)==add
    T['blob']=b''.join([struct.pack('<II',ni+add,nv+len(unique)),ix.tobytes(),
                         newix.tobytes(),vertices.tobytes(),unique.tobytes()])
    return add//3

def verify(out,A,H,*,district=False):
    """Read *serialized* data. Check all doors in both directions, all flat roads and both meshes."""
    L=trlev.read_level(out/'GYM.PHD')
    T=trg.read_trg(out/'GYM.TRG',False)
    R=L.rooms
    assert trlev.write_tr1(L)==(out/'GYM.PHD').read_bytes()
    assert trg.write_trg(T)==(out/'GYM.TRG').read_bytes()
    assert len(R)<255 and len(T['rooms'])==len(R)+1 and len(L.floordata)<65536
    assert len(T['amb'])==T['nsec']*24==sum(r.nx*r.nz for r in R)*24
    assert len(T['ids'])<=250 and (out/'GYM.TRG').stat().st_size<63*1024**2
    assert (84<len(L.items)<256 if district else len(L.items)==84) and len(L.objtex)==3772 and max(len(r.verts) for r in R)<=4096
    assert sum(r['m'] for r in T['rooms'])==T['cnt1c']
    people.check_routes(L,say=lambda *args:None)
    b=T['blob']
    ni,nv=struct.unpack_from('<II',b)
    ix=np.frombuffer(b,'<u4',ni,8)
    v=np.frombuffer(b,VDT,nv,8+4*ni)
    assert ix.max()<nv
    links=0
    for ri,box in A.items():
        r=R[ri]
        record=struct.unpack(PACK,T['rooms'][ri]['r44'])
        a,c=record[5:7]
        assert len(r.quads)*6==c
        m=v[ix[a:a+c]].reshape(-1,6)
        qp=m['p'][:,[0,1,2,5],:3].astype('i4')
        assert (qp==np.array(r.verts)[np.array(r.quads)[:,:4],:3]).all()
        if district:
            assert m['n'][:,:,3].min()>0 and m['n'][:,:,3].max()<=len(T['ids'])
        else:
            assert np.all(m['n'][:,:,3]==T['ids'].index(1200)+1)
        # All tile tops must be present, in the actual location of their collision floor.
        tops={}
        for q in qp[m['n'][:,0,1]==0]:
            x,y,z=q[0]
            u,_,z2=q[2]
            if y%256 or x%S or z%S or u%S or z2%S:continue
            for p in rect((x+r.x)//S,(z2+r.z)//S,(u+r.x)//S,(z+r.z)//S):
                tops[p]=y
        for p in rect(*box):
            assert tops[p]==sector(r,*p)[3]*256==Y-256*H[p]
        for po in r.portals:
            to=po['room']
            assert any(k['room']==ri for k in R[to].portals)
            links+=int(ri>to)
    def step(i,x,z):
        r=R[i]
        u,w=x-r.x//S,z-r.z//S
        if not (0<=u<r.nx and 0<=w<r.nz):
            return None
        s=sector(r,x,z)
        if s[0] and (L.floordata[s[0]]&31)==1:
            j=L.floordata[s[0]+1]
            if j not in (24,101,103,104) and j<AVENUE:
                return None
            assert any(k['room']==j for k in r.portals)
            i,s=j,sector(R[j],x,z)
        return (i,x,z) if s[3]==10 and s[5]<=6 else None
    # Flat street path test, beginning inside the estate. Dynamic occupants not modelled.
    start=(24,28,44)
    q=deque([start])
    seen={start}
    portals=set()
    while q:
        i,x,z=q.popleft()
        for dx,dz in CARD:
            dest=step(i,x+dx,z+dz)
            if not dest or dest[0] not in (24,101,103,104) and dest[0]<AVENUE:
                continue
            if dest[0]!=i:
                assert step(dest[0],x,z)==(i,x,z)
                portals.add((i,dest[0]))
            if dest not in seen:
                q.append(dest)
                seen.add(dest)
    assert links==(92 if district else 26),links
    for i in A:
        for k in R[i].portals:
            assert (i,k['room']) in portals and (k['room'],i) in portals
    reachable={(x,z) for i,x,z in seen if i>=AVENUE}
    assert reachable=={p for p in H if H[p]==0}, set(H)-reachable
    return {'reachable':len(reachable),'new_portal_pairs':links,'rooms':len(R),'sectors':T['nsec'],
            'max_new_vertices':max(len(r.verts) for r in R[AVENUE:]),'items':len(L.items)}

def build(out,src):
    if not __debug__:
        raise RuntimeError('Use Python without -O to keep geometry checks enabled.')
    out=out.resolve()
    if out==src.resolve():
        raise ValueError('Keep the input separate from the city')
    for name,digest in BASE.items():
        if sha((src/name).read_bytes())!=digest:
            raise ValueError(f'Expected the unmodified TRR 2.8 beta Home as input: {name}')
    L=trlev.read_level(src/'GYM.PHD')
    T=trg.read_trg(src/'GYM.TRG',False)
    A,H,F,P=layout()
    rooms(L,A,H)
    triangles=hd(T,L,A,H,F)
    payload={'GYM.PHD':trlev.write_tr1(L),'GYM.TRG':trg.write_trg(T)}
    if len(payload['GYM.TRG'])>=63*1024**2:
        raise ValueError('Over TRG budget')
    out.mkdir(parents=True,exist_ok=True)
    for name,data in payload.items():
        (out/name).write_bytes(data)
    # Local validation uses the same TEX table as Home. No TEX changes are installed.
    (out/'GYM.TEX').write_bytes((src/'GYM.TEX').read_bytes())
    report=verify(out,A,H)
    report.update(buildings=len(P),hd_triangles_added=triangles,
                  bytes={n:len(b) for n,b in payload.items()},before=BASE,
                  after={n:sha(b) for n,b in payload.items()})
    (out/'checks.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    print(json.dumps(report,indent=2))
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out',type=Path)
    parser.add_argument('--source',type=Path,default=HERE/'build')
    opts=parser.parse_args()
    build(opts.out,opts.source)
