"""TRR Home: Westborough. Source is the original 2.8 Home build; never write to the game."""
from pathlib import Path
import sys, json, math, struct, itertools, random, hashlib, argparse
from collections import deque, Counter
import numpy as np
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import gray_city as g
from gray_city import rect,S,Y,SKY,W,D,AVENUE,FIRST,MARKET,CARD,sector,portal_both
import trlev,trg,people
import riverside as rv
import green
import shore
from interior import VDT
from country import SUN

def layout():
    A,H,F,P=g.layout()
    parks=set()
    clocks=set(rv.CLOCKS)
    greens=rv.GREENS
    for j in range(7):
        for i in range(4 if j<2 else 9):
            if i<4 and j<4:
                continue
            x,z=g.X0+W*i,g.Z0+D*j
            A[AVENUE+len(A)]=x,z,x+W,z+D
            for p in rect(*A[max(A)]):
                assert p not in H
                H[p],F[p]=0,1
            if j==2 or i>=7:
                continue    # the river row and the seafront (riverside.py)
            def mass(u,v,w,d,h,t=1):
                for p in rect(u,v,u+w,v+d):
                    assert h>H[p] and h<=88
                    H[p],F[p]=h,t
            if (x+11,z+12) in clocks:
                for k in range(3):
                    mass(x+6+k,z+7+k,10-2*k,10-2*k,k+1)
                continue
            if (i,j) in greens:
                for u,v in [(3,3),(14,3),(3,15),(14,15)]:
                    parks.update(rect(x+u,z+v,x+u+6,z+v+6))
                    # tree pits: a kerbed bed under each tree (the trunk is a static with collision)
                    for a,b in [(1,1),(4,4)]:
                        mass(x+u+a,z+v+b,1,1,1)
                    mass(x+u+1,z+v+4,2,1,2)
                continue
            # Repeated rows of houses and mews, mixed with office buildings and corner shops.
            for k,(u,v) in enumerate([(3,3),(14,3),(3,15),(14,15)]):
                u+=x
                v+=z
                pattern=(3*i+5*j+7*k+i*j)%11
                if pattern in (0,1,2,3):
                    h=(15,20,15,10)[pattern]
                    mass(u,v,6,2,h)
                    mass(u,v+4,6,2,15)
                    P.extend([[u,v,6,2,h,'row'],[u,v+4,6,2,15,'row']])
                elif pattern in (4,5,6):
                    h=(25,35,50)[pattern-4]
                    mass(u,v,6,6,10)
                    mass(u+1,v+1,4,4,h)
                    mass(u+2,v+2,2,2,h+3)
                    P.append([u,v,6,6,h,'office'])
                elif pattern in (7,8):
                    mass(u,v,3,6,15)
                    mass(u+4,v,2,6,10)
                    P.extend([[u,v,3,6,15,'row'],[u+4,v,2,6,10,'row']])
                else:
                    mass(u,v,6,5,20 if pattern==9 else 15)
                    mass(u,v+1,6,3,22 if pattern==9 else 17)
                    P.append([u,v,6,5,20 if pattern==9 else 15,'hall'])
    for x,z in clocks:
        for p in rect(x-2,z-2,x+2,z+2):
            H[p]=3
        for p in rect(x-1,z-1,x+1,z+1):
            H[p]=48
    # Keep a full pavement between east-facing shopfronts and the bus lane.
    for x,z in H:
        if z>=80 and (x-12)%22==19:
            H[x,z]=0
    for parcel in P:
        parcel[2]=min(parcel[2],19-(parcel[0]-12)%22)
    world=rv.reshape(H,P,parks)
    return A,H,F,P,parks,clocks,world

def add_rooms(L,A,H,W):
    g.rooms(L,A,rv.Lazy(H))
    rv.fix_sectors(L,A,H,W)
    index={(x,z):i for i,(x,z,_,_) in A.items()}
    fds={}
    for i,(x,z,r,s) in A.items():
        if i==AVENUE:
            continue
        for axis,to in enumerate([(r,z),(x,s)]):
            k=index.get(to)
            if k is None or max(k,i)<136:
                continue
            portal_both(L,i,k,axis,r if axis==0 else s,z if axis==0 else x,s if axis==0 else r,SKY,fds)
    # the scenery rooms north of the town, each joined to the blocks it borders
    north=rv.north_rooms(len(L.rooms))
    for ri,box in north.items():
        rv.scenery_room(L,box)
    for ri,(a,_,b,_) in north.items():
        for i,(x,z,r,s) in A.items():
            if s==rv.NZ0 and max(a,x)<min(b,r):
                portal_both(L,i,ri,1,s,max(a,x),min(b,r),SKY,fds)
    for ri,k in zip(north,list(north)[1:]):
        portal_both(L,ri,k,0,north[ri][2],rv.NZ0,rv.NZ1,SKY,fds)
    # the Church Green, up to the churchyard
    greens=green.add_rooms(L,len(L.rooms),fds)
    # the bay, between the green and the river's mouth
    bays=shore.add_rooms(L,len(L.rooms),fds,greens,A)
    rv.deepen(L,FIRST)
    sea=[ri for ri,(x,z,u,v) in A.items() if x>=166]+[ri for ri,box in north.items() if box[2]>166]
    shore.deepen(L,sea+list(bays))
    return north,greens,bays

# DDS identities are from the existing Home, including its London shop and window atlases.
# Each entry holds DDS id, atlas quadrant (-1 for the full picture), tint and classic texture.
M={
 'asphalt':(592,-1,(.71,.73,.79),1004),
 'road':(1200,-1,(.43,.47,.51),1004),'walk':(1201,-1,(.94,.9,.83),1011),
 'court':(3037,-1,(1.02,1,.92),1011),'roof':(1203,-1,(.74,.79,.88),1016),
 'brick':(1202,-1,(1.16,.94,.82),1135),'brick2':(1202,-1,(.8,.74,.69),1135),
 'base':(3034,-1,(1.07,1.01,.92),1011),'white':(1200,-2,(1.45,1.43,1.34),1569),
 'yellow':(1200,-2,(1.46,1.06,.22),1569),'iron':(592,-1,(.22,.27,.26),1016),
 'grass':(3041,-1,(.79,.97,.64),1008),'hedge':(3032,-1,(.67,.87,.57),1065),
 'tree':(3032,-1,(.49,.72,.42),1065),'bark':(1202,-1,(.42,.33,.28),1135),
 'scarlet':(1200,-2,(1.41,.10,.08),1135),'wine':(1200,-2,(.60,.08,.09),1135),
 'gold':(1200,-2,(1.37,.97,.36),1011),'green':(1200,-2,(.09,.42,.32),1065),
 'bulb':(1200,-2,(1.5,1.3,.72),1569),'glass':(1157,-1,(.46,.63,.72),1016),
 'deep':(1188,-1,(.40,.52,.54),1016),'sea':(1188,-1,(.36,.56,.66),1016),'sand':(1188,-1,(1.02,.97,.88),1011),
 'stone':(1190,-1,(1.75,1.7,1.6),1011),'cap':(1201,-1,(.92,.91,.88),1011),'field':(3041,-1,(.86,1.0,.62),1008),
 'bank':(3041,-1,(.62,.66,.45),1008),
 'crag':(1189,-1,(1.45,1.4,1.3),1011),'wetrock':(1189,-1,(.8,.82,.84),1011),
 'bed1':(1188,-1,(.78,.8,.74),1011),'bed2':(1188,-1,(.48,.6,.64),1016),
}
for n,name in enumerate('sash pale lit shop ital bay pillars pediment door clock mansard col'.split()):
    M[name]=(1204+n//4,n%4,(1.03,1,.98),1135)
M.update({'portrait':(158,-1,(1.2,1.2,1.2),1135), 'etching':(161,-1,(1.25,1.25,1.25),1135),
          'oak':(25,-1,(.59,.52,.47),1135), 'turf':(592,-1,(.91,1.33,.52),1008)})
UV={}
for name,(tid,cell,tint,ot) in M.items():
    u,v,k=(1+128*(cell%2),1+128*(cell//2),125) if cell>=0 else (0,0,255)
    UV[name]=[(u,v),(u+k,v),(u+k,v+k),(u,v+k)] if cell!=-2 else [(106,142)]*4

# Picture 592 has soot-dark borders. Only the central grain tiles as tarmac.
UV['asphalt']=UV['turf']=[(42,42),(213,42),(213,213),(42,213)]

class Borough(g.Surface):
    def __init__(self,rm):
        super().__init__(rm)
        self.extra=[]   # (type, params, VDT, local indices): the trees
        self.blend=[]   # (points, texture id, params, uv, colour): water layers
        self.hd_faces=[]    # faces only the HD renderer draws (the scenery beyond the district)
        self.classic_faces=[]   # faces only the classic renderer draws (the coast, a quad a cell)

    finish=None
    hd_mode=False   # while set, faces are HD only

    def face(self,q,n,mat):
        (self.hd_faces if self.hd_mode else self.faces).append((q,n,mat))

    def face_hd(self,q,n,mat,shade=None):
        # shade: an optional colour factor a corner (4 x 3), times the material's tint
        self.hd_faces.append((q,n,mat) if shade is None else (q,n,mat,shade))

    def face_classic(self,q,n,mat):
        self.classic_faces.append((q,n,mat))

    def flat(self,x,z,r,s,h,mat,lift=0):
        a,b,c,d=[round(i*S) for i in (x,z,r,s)]
        y=Y-round(256*h)-lift
        self.face(((a,y,d),(c,y,d),(c,y,b),(a,y,b)),(0,-1,0),mat)

    def side(self,dx,dz,a,b,c,h,k,mat):
        u,v,w=round(a*S),round(b*S),round(c*S)
        y,t=Y-round(h*256),Y-round(k*256)
        if dx:
            q=((u,t,v),(u,t,w),(u,y,w),(u,y,v))
        else:
            q=((v,t,u),(w,t,u),(w,y,u),(v,y,u))
        if dx<0 or dz>0:
            q=q[1],q[0],q[3],q[2]
        self.face(q,(dx,0,dz),mat)

    def box(self,x,z,w,d,h,k,mat,top=None):
        x0,x1=x-w/2,x+w/2
        z0,z1=z-d/2,z+d/2
        for s in (-1,1):
            self.side(s,0,x+s*w/2,z0,z1,h,k,mat)
            self.side(0,s,z+s*d/2,x0,x1,h,k,mat)
        self.flat(x0,z0,x1,z1,k,top or mat)

    def surface(self,x,z,h):
        if (x,z) in self.parks:
            return ('grass' if h==0 else 'base' if h==2 else 'hedge')
        if h:
            return 'base' if h<7 else 'roof'
        if z<80:
            return 'road' if 21<=x<26 else 'walk'
        if self.clock and self.x+3<=x<self.x+19 and self.z+3<=z<self.z+21:
            return 'court'
        i,j=(x-12)%W,(z-80)%D
        return 'road' if min(i,21-i,j,23-j)<=1 or 10<=i<=12 or 10<=j<=13 else 'walk'

    def ground(self,box,H):
        # One quad can cover several adjacent sectors with the same surface.
        cells={p:(H[p],self.surface(*p,H[p])) for p in rect(*box) if p in H}
        for x,z in rect(*box):
            if (x,z) not in cells:
                continue
            key=cells[x,z]
            n=3 if key[1] in ('court','grass','road') else 2
            a=x+1
            while a<x+n and cells.get((a,z))==key:
                a+=1
            b=z+1
            while b<z+n and all(cells.get((i,b))==key for i in range(x,a)):
                b+=1
            for p in rect(x,z,a,b):
                del cells[p]
            self.flat(x,z,a,b,*key)
        for x,z in rect(*box):
            if (x,z) not in H:
                continue
            h=H[x,z]
            for dx,dz in CARD:
                q=x+dx,z+dz
                if q not in H:
                    if z==67 and dz==-1: continue
                    if h>0:self.edge(x,z,dx,dz,0,h,'wall')
                    self.X.edge(x,z,0,dx,dz,q)
                elif H[q]<h:
                    mat='tree' if (x,z) in self.parks else 'clock' if self.clock and h==48 else 'pier' if self.ri==AVENUE else 'wall'
                    self.edge(x,z,dx,dz,H[q],h,mat)
        self.facades()

    def facades(self):
        for (dx,dz,plane,base,h,mat,border),keys in self.walls.items():
            for _,run in itertools.groupby(enumerate(sorted(keys)),lambda e:e[1]-e[0]):
                r=[v for j,v in run]
                a,b=r[0],r[-1]+1
                def strip(lo,hi,m,limit=4):
                    parts=math.ceil((b-a)/limit)
                    for k in range(parts):
                        self.side(dx,dz,plane,a+k*(b-a)/parts,a+(k+1)*(b-a)/parts,lo,hi,m)
                if border:
                    strip(base,h-1,'brick2')
                    strip(h-1,h,'base')
                    continue
                if mat=='tree' or h-base<=6:
                    strip(base,h,'base')
                    continue
                if mat=='clock':
                    strip(base,10,'pillars')
                    strip(10,12,'base')
                    for y in (12,20,28):strip(y,y+8,'col')
                    strip(36,37,'gold')
                    strip(37,45,'clock')
                    strip(45,48,'pediment')
                    continue
                if mat=='pier':
                    strip(base,h-2,'brick')
                    strip(h-2,h,'base')
                    continue
                # A shop base and rows of sash windows. Vary by block, never by individual triangle.
                n=math.ceil((b-a)/2)
                start=(plane-(self.x if dx else self.z))+(a-(self.z if dx else self.x))
                style=(start+(h//5)+int(dz>0))%4
                for k in range(n):
                    u=a+k*(b-a)/n
                    v=a+(k+1)*(b-a)/n
                    def panel(lo,hi,m):
                        self.side(dx,dz,plane,u,v,lo,hi,m)
                    if base==0:
                        shop=style<2 or self.ri==FIRST
                        panel(0,5,'shop' if shop else 'door' if k==0 else 'bay')
                        if shop:
                            band=('green','wine','iron','green')[(style+k+self.ri%2)%4]
                            panel(5,5.8,band)
                            # Canvas awnings with alternating valances; keep the walking space clear.
                            if (start+k+self.ri)%3 or self.ri==120:
                                def pt(t,out,h):
                                    a=plane+out*(dx+dz)
                                    return (round((a if dx else t)*S),Y-round(h*256),round((t if dx else a)*S))
                                aw=(pt(u,0,5.04),pt(v,0,5.04),pt(v,.44,4.48),pt(u,.44,4.48))
                                if dx<0 or dz>0:aw=aw[1],aw[0],aw[3],aw[2]
                                self.face(aw,(dx*.30,-.954,dz*.30),band)
                                self.face(aw[::-1],(-dx*.30,.954,-dz*.30),band)
                                at=plane+.44*(dx+dz)
                                self.side(dx,dz,at,u,v,4.18,4.48,band)
                                self.side(dx,dz,at,u,v,4.12,4.18,'gold')
                        else:
                            panel(5,5.8,'base')
                        low=5.8
                    else:
                        low=base
                    high=h-.65
                    for l in range(max(1,round((high-low)/5.6))):
                        cnt=max(1,round((high-low)/5.6))
                        m=('sash','pale','ital','bay')[(style+(self.ri%3))%4]
                        if h>=45: m='pillars' if k%2 else 'bay'
                        elif l==cnt-1 and style==2 and h>16:m='mansard'
                        elif k==n-1 and n>1 and style==1:m='brick'
                        panel(low+l*(high-low)/cnt,low+(l+1)*(high-low)/cnt,m)
                strip(h-.65,h,'base')

    def furniture(self,box,H):
        x,z,r,s=box
        if self.clock:
            a,b=self.clock
            self.box(a,b,2.3,2.3,47.9,48.6,'gold')
            for j in range(5):
                self.box(a,b,1.94-j*.36,1.94-j*.36,48.6+j*1.7,50.3+j*1.7,'roof')
            self.box(a,b,.09,.09,57,60,'gold')
        if self.ri==AVENUE:
            for u in (20.4,26.6):
                for v in (69.5,77.5):
                    self.X.lamp(u,v,0)
            for k in range(68,80,2):
                self.flat(23.45,k,23.55,k+1,0,'white',7)
            return
        self.X.trees([(u+.5,v+.5,1) for u,v in rect(*box) if (u,v) in self.parks and H.get((u,v))==1])
        # Painted road centre lines and zebra crossings at the larger junctions.
        for flip in (False,True):
            a,b,w,d=(x,z,W,D) if not flip else (z,x,D,W)
            def line(u,v,uu,vv,mat='white'):
                if flip:u,v,uu,vv=v,u,vv,uu
                if all(H.get((int(p),int(q)))==0 for p in (u,uu-1e-6) for q in (v,vv-1e-6)):
                    self.flat(u,v,uu,vv,0,mat,7)
            for mid in (a,a+w//2):
                if self.clock and mid!=a:continue
                if mid==a and ((x-1,z) if not flip else (x,z-1)) not in H:continue
                if mid!=a and not flip:mid+=.5
                for t in (b+3,b+5,b+7,b+d//2+3,b+d//2+5,b+d//2+7):
                    line(mid+.01,t,mid+.085,t+.9)
            if not self.clock:
                for off in [b+2.5,b+d-3.15]:
                    for j in range(7 if flip else 5):
                        p=a+w/2-(1.7 if flip else .65)+j*.53
                        line(p,off,p+.23,off+.65)
                for q in (a+w/2-(1.94 if flip else .94),a+w/2+1.87):
                    line(q,b+3.6,q+.055,b+8.8,'yellow')
                    line(q,b+d/2+3.4,q+.055,b+d-3.5,'yellow')
        # Lamp posts, red glazed kiosks and chimney pots. Keep clear of all traffic paths.
        for u,v in [(2.6,5.2),(19.4,18.8)]:
            a,b=x+u,z+v
            if H.get((int(a),int(b)))!=0:
                continue
            self.box(a,b,.17,.17,0,1.6,'iron')
            self.box(a,b,.076,.076,1.6,6.6,'iron')
            self.box(a,b,.32,.32,6.6,7.35,'bulb')
            self.box(a,b,.41,.41,7.35,7.6,'iron')
            self.box(a,b,.19,.19,7.6,7.84,'iron')
        a,b=(x+4.5,z+5.5) if self.clock else (x+8.55,z+9.48)
        if (self.ri%3==0 or self.clock) and H.get((int(a),int(b)))==0:
            self.box(a,b,.54,.54,0,4.3,'scarlet')
            self.box(a,b,.55,.55,.68,3.65,'glass')
            for j in range(4):
                self.box(a,b,.566,.566,1.15+j*.76,1.22+j*.76,'scarlet')
            for i in (-1,1):
                for j in (-1,1):
                    self.box(a+i*.255,b+j*.255,.06,.06,.58,3.8,'scarlet')
            self.box(a,b,.58,.58,3.78,4.14,'bulb')
            self.box(a,b,.63,.63,4.16,4.4,'scarlet')
        for u,v in [(3,3),(14,15),(3,15),(14,3)]:
            h=H.get((x+u,z+v),0)
            if 9<=h<=25:
                a,b=x+u+.52,z+v+.55
                self.box(a,b,.58,.35,h,h+2.9,'brick')
                self.box(a,b,.64,.42,h+2.9,h+3.35,'base')

    def mesh(self,ri,box,H,F):
        self.ri=ri
        self.x,self.z=box[:2]
        self.X=rv.Extras(self,self.world,H,box,self.tree)
        coast=[c for c,o in self.shore_owner.items() if o==ri]
        if ri in self.bays:
            shore.draw(self,coast)
            return
        if ri in self.scenery_rooms:
            self.X.scenery([c for c,o in self.owner.items() if o==ri])
            shore.draw(self,coast)
            return
        if ri in self.greens:
            green.draw(self,self.X,self.greens[ri],box)
            return
        c=self.x+11,self.z+12
        self.clock=c if c in self.clocks else None
        self.ground(box,H)
        if self.finish:
            self.finish.trim(self,box,H)
        self.furniture(box,H)
        self.X.finish()
        self.X.river()
        self.X.promenade()
        self.X.scenery([c for c,o in self.owner.items() if o==ri])
        x0,z0,x1,z1=box
        shore.draw(self,coast,{c for c in coast if x0<=c[0]<x1 and z0<=c[1]<z1 and c not in H})
        shore.furniture(self,box)

    def shade(self,faces,grid):
        """HD vertices (4 a face) of faces, sunlit with the town's roofs' shadows; and the classic brightness"""
        r=self.r
        if not faces:
            return np.zeros(0,VDT),np.zeros((0,3)),np.zeros(0),[]
        Q=np.array([f[0] for f in faces],np.int32)
        N=np.array([f[1] for f in faces])
        mats=[f[2] for f in faces]
        assert np.all((np.cross(Q[:,2]-Q[:,0],Q[:,1]-Q[:,0])*N).sum(1)>0)
        p=Q.reshape(-1,3)
        pos=p-[r.x,0,r.z]
        assert abs(pos).max()<32767
        norm=N.repeat(4,axis=0)
        tint=np.array([M[m][2] for m in mats]).repeat(4,axis=0)
        tint=tint*np.concatenate([np.broadcast_to(f[3] if len(f)>3 else 1.,(4,3)) for f in faces])
        swatches=np.array([UV[m] for m in mats]).reshape(-1,2)
        sun=np.maximum(0,norm@SUN/.71)
        delta=Q.mean(1).repeat(4,axis=0)-p
        sample=p/S+norm*.045+delta*.045/S
        for k in np.arange(.12,22,.62):
            x,y,z=(sample+SUN*k).T
            sun[grid[x.astype(int),z.astype(int)]>(2.5-y)*4+.05]=0
        bottom=(pos[:,1]>=2250)&(norm[:,1]==0)
        amb=np.where(bottom,.79,1.)
        v=np.zeros(len(p),VDT)
        v['p'][:,:3]=pos
        v['n'][:,:3]=norm*127+127
        v['n'][:,3]=np.repeat([self.layers[M[m][0]] for m in mats],4)
        brightness=np.clip(6600-tint.mean(1)*(2380*amb+1470*sun),900,7500)
        v['l'][:,3],v['c'][:,3]=swatches.T
        if self.finish:
            self.finish.paint(v,Q,mats,tint,M)
        v['l'][:,:3]=np.minimum(255,tint*np.outer(sun,[167,148,128])).round()
        v['c'][:,:3]=np.minimum(255,tint*np.outer(amb,[119,123,132])).round()
        return v,pos,brightness,mats

    def bake(self,grid,layer):
        """the classic room (faces) and its HD twin; HD-only faces (the scenery) go to self.hd_only"""
        r=self.r
        self.hd_only=self.shade(self.hd_faces,grid)[0]
        v,pos,brightness,mats=self.shade(self.faces+self.classic_faces,grid)
        rv.CLASSIC_ONLY[self.ri]=len(self.classic_faces)
        if not len(v):
            r.verts,r.quads,r.vattr,r.vlight2=[],[],[],[]
            return v
        idx=[]
        for coord,lit in zip(pos.tolist(),brightness.astype(int).tolist()):
            key=(*coord,lit//300*300)
            if key not in self.cache:
                self.cache[key]=len(r.verts)
                r.verts.append(key)
            idx.append(self.cache[key])
        r.quads=[(*idx[i*4:i*4+4],M[m][3]) for i,m in enumerate(mats)]
        assert len(r.verts)<3900,(self.ri,len(r.verts))
        r.vattr=[0]*len(r.verts)
        r.vlight2=[v[3] for v in r.verts]
        # the HD twin pairs with every classic quad, in order: a classic quad with no HD face behind it is drawn as
        # it is (the classic sea showed through the harbour), so the classic-only ones get collapsed HD faces
        nf=4*len(self.faces)
        if nf<len(v):
            v['p'][nf:,:3]=v['p'][nf,:3]
        return v

def build_scene(src,streets=None):
    for n,d in g.BASE.items():
        assert g.sha((src/n).read_bytes())==d
    L=trlev.read_level(src/'GYM.PHD')
    T=trg.read_trg(src/'GYM.TRG',False)
    Borough.finish=None
    if streets:
        from street_finish import Streets
        Borough.finish=Streets(streets,T)
        trg.check_home_budget(T['ids'],src)
    A,H,F,P,Borough.parks,Borough.clocks,W=layout()
    for i,(x,z,u,v) in A.items():
        for j,r in enumerate(L.rooms):
            if j==104:continue
            assert x>=r.x//S+r.nx-1 or z>=r.z//S+r.nz-1 or u<=r.x//S+1 or v<=r.z//S+1,(i,j)
    north,greens,bays=add_rooms(L,A,H,W)
    Borough.layers={n:i+1 for i,n in enumerate(T['ids'])}
    Borough.world=W
    Borough.tree=rv.Tree(src/'tree_proto.npz')
    Borough.scenery_rooms=set(north)
    Borough.greens={ri:k for k,ri in enumerate(sorted(greens))}
    Borough.bays=set(bays)
    Borough.shore_owner=shore.owner(A,north,bays)
    Borough.owner={c:o for c,o in {**rv.scenery_owner(A),**rv.north_owner(north)}.items() if not shore.covers(*c)}
    tri=rv.hd(T,L,{**A,**north,**greens,**bays},H,Borough)
    size=len(trg.write_trg(T))
    print("Buildings",len(P),"rooms",len(L.rooms),"sectors",T['nsec'],"tris",tri,"vertices",max(len(r.verts) for r in L.rooms[AVENUE:]))
    print("TRG",size,"MiB %.1f"%(size/2**20))
    return L,T,A,H,P,W,{**north,**greens,**bays}


def verify(out,actors,W,north):
    import borough_traffic as traffic
    import itemcheck
    from objimport import AnimSet,read_pdp
    data=out/'DATA'
    L=trlev.read_level(data/'GYM.PHD')
    A,H,F,P,parks,clocks,W=layout()
    checks=rv.verify(data,A,H,W,north)
    checks.update(green.check(L))
    checks['area']=len(H)-91
    checks['ratio']=checks['area']/(88*96)
    checks['buildings']=len(P)
    checks['parks']=len(parks)//144
    checks['clocks']=len(clocks)
    checks['trg_bytes']=(data/'GYM.TRG').stat().st_size
    checks['route_samples']=traffic.check_routes(L,actors)
    checks['actors']=dict(Counter(a['oid'] for a in actors))
    checks['pedestrians']=sum(not a['loop'] for a in actors)
    checks['vehicles']=sum(a['loop'] for a in actors)
    for t,source in [('phd',L),('pdp',read_pdp(data/'GYM.PDP'))]:
        anim=AnimSet(source)
        itemcheck.tables(L,anim,t)
        for a in actors:
            mov=next(m for m in anim.movs if m[0]==a['oid'])
            if a['oid'] in traffic.FLEET:
                assert anim.anim_count(mov)==1
            else:
                assert anim.anim_count(mov)>max(traffic.WALK_ANIMS[a['oid']][:4])
    npcs=itemcheck.town_npcs()
    others=itemcheck.sections(out/'trr_quests'/'westborough.quest','npc')
    assert len(others)==len(actors) and not npcs.keys()&others.keys()
    itemcheck.binding(L,{**npcs,**others})
    for oid,(name,rad) in traffic.FLEET.items():
        buf=(out/'ITEM'/(name+'.TRM')).read_bytes()
        assert buf[:4]==b'TRM\x02' and struct.unpack_from('<I',buf,4)[0]==1
        assert struct.unpack_from('<IH',buf,52)==(1,traffic.ATLAS)
        n,ni,nv=struct.unpack_from('<III',buf,60)
        assert n==0 and ni%3==0 and ni>0 and ((72+ni*2+3)//4)*4+24*nv==len(buf)
        idx=np.frombuffer(buf,'<u2',ni,72)
        assert idx.max()<nv
        vertices=np.frombuffer(buf,'u1',nv*24,len(buf)-24*nv).reshape(nv,24)
        assert (vertices[:,15]==1).all() and (vertices[:,20]==255).all() and (vertices[:,16]==0).all()
        assert f'KEY_HOLE{oid-136}={name}' in (data/'GYM.MAP').read_text('ascii')
    return checks

def build(out,streets=None):
    import borough_traffic as traffic
    import shutil
    if not __debug__:raise RuntimeError('Use Python without -O')
    src=HERE/'build'
    if out.resolve()==src.resolve() or (out/'tomb1.dll').exists():
        raise RuntimeError('Build to a separate directory first')
    L,T,A,H,P,W,north=build_scene(src,streets)
    for n in ('ITEM','TEX','trr_quests','DATA'):(out/n).mkdir(parents=True,exist_ok=True)
    if Borough.finish:
        Borough.finish.copy(out)
    traffic.vehicles(L,src,out)
    actors=traffic.populate(L,A,H,out)
    for f in ('home.quest','home.ko.quest'):
        shutil.copyfile(HERE/'quests'/f,out/'trr_quests'/f)
    shutil.copyfile(src/'GYM.TEX',out/'DATA'/'GYM.TEX')
    (out/'DATA'/'GYM.PHD').write_bytes(trlev.write_tr1(L))
    (out/'DATA'/'GYM.TRG').write_bytes(trg.write_trg(T))
    checks=verify(out,actors,W,north)
    for n,o in [('routes',actors),('checks',checks)]:
        (out.parent/(n+'.json')).write_text(json.dumps(o,indent=2),encoding='utf-8')
    print(checks)

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('out',type=Path,help='staging root with DATA, TEX, ITEM and trr_quests')
    parser.add_argument('--streets',type=Path)
    args=parser.parse_args()
    build(args.out,args.streets)
