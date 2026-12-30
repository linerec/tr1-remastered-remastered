"""run.py fit_s_front4 OLD NEW. Kingsmere, the return from the foreshore.

All plan calculations in metres, except named u,v (city blocks). Chainage
follows the outside of the original WALL strips. The visible work and its
collision, sockets, openings and climbing lines use that same survey.
"""
from pathlib import Path
from math import atan2, ceil, cos, degrees, hypot, pi, sin
import os
import sys
from collections import Counter
import numpy as np
import addcar
import bodies
import fit_shore
from holds import HOLD, NONE, LEDGE, LADDER, TOP, HANDS, WET
from kit import Kit, rgb, strokes
from mesh import MAT
from pack import THING, CHNK, MESH, VERTEX, Solid
from greens_seafront import _seawall_u

S, M = 1024., 434.
B = M/S
P = np.dtype([('a', '<3f4'), ('b', '<3f4'), ('half','<f4'), ('thick','<f4'),
              ('surface','<u4'), ('pad','<3u4')])
WHITE = ('paint', rgb(224, 218, 199))
IRON = ('steel', rgb(78, 91, 87))
RUST = ('rust', rgb(156, 105, 77))
SOOT = ('metal', rgb(45, 42, 35))
SALT = ('granite', rgb(202, 198, 182))
STONE = ('rustic', rgb(217, 209, 193))
WEED = ('weed', rgb(74, 88, 52))


def need(test, why):
    if not test:
        raise ValueError('Kingsmere seafront: '+why)


def one(mask, what):
    ids = np.flatnonzero(mask)
    need(len(ids) == 1, f'{what}: expected one, got {len(ids)}')
    return ids[0]


def unit(d):
    return d/np.linalg.norm(d)


def across(d):
    return np.array([d[1], -d[0]])


def xyz(q, y):
    return (q[0]*M, y*M, q[1]*M)


def platform(q, y, r, h, half, thick=10., surface=1):
    return xyz(q, y), xyz(r, h), half*M, thick*M, surface, (0, 0, 0)


def plane(k, points, direction, mat, ao=1.):
    a = np.asarray(points)
    if np.cross(a[1]-a[0], a[2]-a[0]) @ direction < 0:
        points = points[::-1]
        if np.ndim(ao):
            ao = ao[::-1]
    k.poly(points, mat, ao)


class Front:
    def __init__(self, src):
        self.head, self.order, s = addcar.load(src/'city.trc')
        self.sec = s
        for tag in 'VERT INDX MATS MESH CHNK THNG PNAM BODY PLAT WALL HOLD HCEL LADR HGHT SURF STEP SHIP LAMP'.split():
            need(tag.encode() in s, 'missing '+tag)
        self.mats = s[b'MATS'].decode().split('\0')
        for key in 'concrete rustic granite paint metal rust weed lamp steel wood planks limestone kerb paving'.split():
            need(self.mats.index(key)==MAT[key], 'material mismatch '+key)
        self.ch = np.frombuffer(s[b'CHNK'], CHNK).copy()
        self.m = np.frombuffer(s[b'MESH'], MESH).copy()
        self.t = np.frombuffer(s[b'THNG'], THING).copy()
        self.names = s[b'PNAM'].decode().split('\0')[:-1]
        need(not any(n.startswith('front4_') for n in self.names), 'already fitted, start from OLD')
        need(len(self.names)==self.head[4]-self.head[3]==len(s[b'BODY'])//48, 'prop table')
        self.name = np.asarray(self.names)[self.t['mesh'].astype(int)-self.head[3]]
        self.vtx = np.frombuffer(s[b'VERT'], VERTEX)
        self.ix = np.frombuffer(s[b'INDX'], '<u4')
        self.h = np.frombuffer(s[b'HGHT'], '<i2').reshape(1025,1025)
        self.surf = np.frombuffer(s[b'SURF'], 'u1').reshape(2048,2048).copy()
        self.w = np.frombuffer(s[b'WALL'], bodies.WALL).copy()
        self.p = np.frombuffer(s[b'PLAT'], P).copy()
        self.lad = np.frombuffer(s[b'LADR'], '<f4').reshape(-1,5).copy()
        self.hold = np.frombuffer(s[b'HOLD'], HOLD).copy()
        self.lamp = np.frombuffer(s[b'LAMP'], '<f4').reshape(-1,8).copy()
        self.plats, self.walls, self.grips, self.gaps = [], [], [], []
        self.models, self.edits = [], {}
        self.stats = Counter()
        self.rng = np.random.default_rng(1931)
        self.align()
        u, v = self.t['p'][:,::2].T/S
        self.u, self.v = u.copy(), v.copy()
        self.off = (u-self.shore(v))/B
        self.near = (v>=0)&(v<142)&(abs(self.off)<7)
        rail = ((self.name=='railing') | np.char.startswith(self.name,'harb2_railing'))
        self.slots = list(np.flatnonzero(rail & self.near & (abs(self.off)<.85) & (v<122.25)))
        need(len(self.slots)>105,'white promenade railings')
        self.stats['rail sections replaced'] = len(self.slots)
        # Retain THNG indices (including invisible rail breaks). An empty
        # BODY matters even when far is zero: the solver still reads it.
        self.stair = [one((self.name=='greens_sea_steps') & (abs(v-z)<.08) & self.near, f'steps {z}') for z in (26,44,58)]
        self.t['mesh'][self.slots] = self.t['mesh'][self.stair[0]]
        self.t['far'][self.slots] = 0.
        self.t['scale'][self.slots] = 0
        for n in ('lifeboat_house.0.0','pier.0.0','nod_stilt_house','nod_drowned_halt'):
            one(self.name==n,n)

    def align(self):
        w = self.w
        u,v = w['a'].T/S
        ids = np.flatnonzero((v>=0)&(v<143)&(abs(u-np.interp(v,np.arange(0,145),[_seawall_u(i) for i in range(145)]))<1.1)
                             &(abs(w['half']-.17*S)<.5)&(abs(w['low']+4360)<1)&(abs(w['high']-26)<1))
        self.wid = ids[np.argsort(v[ids])]
        a,b = w['a'][self.wid].astype(float)/M,w['b'][self.wid].astype(float)/M
        n = np.array([across(unit(q-p)) for p,q in zip(a,b)])
        a += .17*n/B
        b += .17*n/B
        need(len(a)>32 and a[0,1]*B<.4 and b[-1,1]*B>141 and np.max(np.linalg.norm(a[1:]-b[:-1],axis=1))<.008,
             'broken quay wall survey')
        start = a[0]-unit(b[0]-a[0])*a[0,1]/unit(b[0]-a[0])[1]
        self.line = np.vstack((start, a, b[-1]))
        self.s = np.r_[0.,np.cumsum(np.linalg.norm(np.diff(self.line,axis=0),axis=1))]
        self.end = self.s[np.argmin(abs(self.line[:,1]*B-122.23))]
        need(abs(self.at(self.end)[1]*B-122.23)<.1, 'lifeboat abutment')

    def shore(self, v):
        return np.interp(v,self.line[:,1]*B,self.line[:,0]*B)

    def chain(self, v):
        return np.interp(v,self.line[:,1]*B,self.s)

    def at(self, s):
        return np.array([np.interp(s,self.s,q) for q in self.line.T])

    def along(self, s):
        return unit(self.at(s+.02)-self.at(s-.02))

    def land(self, q):
        uv = np.clip(np.asarray(q)*B*2,0,1023.999)
        i,j = uv.astype(int)
        x,z = uv-[i,j]
        return np.array([1-x,x])@self.h[i:i+2,j:j+2]@[1-z,z]/M

    def cap(self,s):
        return self.land(self.at(s))+.060

    def gap(self,s,half):
        self.gaps.append((s-half,s+half))

    def model(self,label,q,d,slot=None):
        if slot is None:
            slot = min(self.slots,key=lambda i:abs(self.v[i]-q[1]*B))
            self.slots.remove(slot)
        pair = Kit(True),Kit(False)
        self.models.append(('front4_'+label,slot,q,d,pair))
        return pair

    def strip(self,a,b,half,lo,hi,matter=8):
        self.walls.append((a*M,b*M,half*M,lo*M,hi*M,matter))

    def select_plat(self,q,half,label,y=None):
        mask = (np.linalg.norm(self.p['a'][:,::2]/M-q,axis=1)<.1)&(abs(self.p['half']/M-half)<.01)
        if y is not None:
            mask &= abs(self.p['a'][:,1]/M-y)<.03
        return one(mask,label)

    def route(self,name,pts):
        print('route',name,*('%.6f'%x for q in pts for x in q*B))

    def indices(self,m,lod):
        a,n = int(m['first'][lod]),int(m['count'][lod])
        return self.ix[a:a+n].reshape(-1,3)+m['base']

    def deform(self,i,edit,local=False):
        t = self.t[i]
        placed = self.t['mesh']==t['mesh']
        need(np.all(self.near[placed]) if local else placed.sum()==1,'shared '+self.name[i])
        m = self.m[t['mesh']]
        ids = np.unique(np.concatenate([self.indices(m,l).ravel() for l in range(3)]))
        v = self.vtx[ids].copy()
        p = v['p'].astype(float)*m['scale']/M
        a = float(t['yaw'])*pi/32768
        axes = np.array([[cos(a),sin(a)],[sin(a),-cos(a)]])
        q = p[:,::2]@axes+t['p'][::2]/M
        edit(p,q,v)
        m['scale'] = max(m['scale'],np.max(abs(p))*M/32500.)
        pos = np.rint(p*M/m['scale'])
        need(np.abs(pos).max()<32768,'deformation exceeds model')
        v['p'] = pos
        self.edits[int(t['mesh'])] = (ids,v)
        m['r'] = max(m['r'],np.linalg.norm(p*M-m['c'],axis=1).max()+2)

    def foreshore(self):
        # The mud and shingle meshes BOTH peter out into the water at
        # North Steps. So do their decks, leaving a 10 m hole in PLAT.
        # Bridge those two fans with a pair of overlapping beach strips.
        p = self.p
        mud = (p['surface']==3)&(abs(p['thick']/M-9)<.01)
        sand = (p['surface']==2)&(abs(p['thick']/M-9)<.01)
        near = (abs(p['a'][:,0]/S-self.shore(p['a'][:,2]/S))<1.5)
        for mask,v in ((mud,55.37),(sand,63.30)):
            need(np.any(mask & near & (abs(p['a'][:,2]/S-v)<.1)), 'strand fan at '+str(v))
        for v,top,fall in [(58.05,-4.165,.033),(60.95,-4.055,.055)]:
            s = self.chain(v)
            q,n = self.at(s),across(self.along(s))
            self.plats.append(platform(q-n*1.2,top+1.2*fall,q+n*30,top-30*fall,4.65,9,3))
        # Continue the old fans over the missing extremities at either end.
        for v,y in [(1.6,-6.22),(4.4,-5.47),(123.,-5.37)]:
            s = self.chain(v)
            q,n = self.at(s),across(self.along(s))
            self.plats.append(platform(q-n,y,q+n*17,y-.94,4.0,9,3))
        rows = np.concatenate([p[(mud|sand)&(p['a'][:,0]>320*S)&(p['a'][:,2]<130*S)],np.array(self.plats,P)])
        self.bank = rows
        def beach(p,q,v):
            y = self.bottom(q)
            dist = (q[:,0]*B-self.shore(q[:,1]*B))/B
            # Retain offshore roughness, bury the margin slightly in
            # the masonry. The overlap is hidden beneath the other fan.
            weight = np.clip((24-dist)/6,0.,1.)*(y>-9)
            if kind=='mud':
                weight *= np.clip((61.4-q[:,1]*B)/1.8,0,1)
            else:
                weight *= np.clip((q[:,1]*B-56.3)/2.,0,1)
            weight *= np.clip((q[:,1]*B-1.)/5,0,1)*np.clip((124.6-q[:,1]*B)/4,0,1)
            p[:,1] += (y-p[:,1])*weight
        for kind in ('mud','beach'):
            ids = np.where(np.char.startswith(self.name,kind+'.') & (abs(self.u-340)<.5))[0]
            required = {kind+'.0.0',kind+('.0.1' if kind=='mud' else '.0.-1')}
            need(required.issubset(self.name[ids]),kind+' sheets')
            print('sheets',self.name[ids])
            for i in ids:
                self.deform(i,beach)
        self.stats['beach infill decks'] = len(self.plats)

    def bottom(self,q):
        q = np.asarray(q)
        best = np.full(q.shape[:-1],-10.)
        for a,b,w,*_ in self.bank:
            d = (b[::2]-a[::2]).astype(float)/M
            r = q-a[::2]/M
            t = r@d/(d@d)
            hit = (t>=0)&(t<=1)&(abs(r@across(d))<=w/M*np.linalg.norm(d))
            best = np.where(hit,np.maximum(best,(a[1]+t*(b[1]-a[1]))/M),best)
        return best

    def clean(self):
        # Only coastal masonry, rust ladders, the old concrete edge strip,
        # timber fenders, rail end blocks and the two boat stairs. Retain
        # every unrelated triangle, even inside the same chunk.
        for i,c in enumerate(self.ch):
            solid = Solid(*divmod(i,16))
            if not (320*S<solid.centre[0]<352*S and solid.centre[2]<160*S):
                continue
            m = self.m[c['mesh']]
            ids = self.indices(m,0)
            f = self.vtx[ids]
            p = (f['p']*float(m['scale'])+solid.centre)/[S,M,S]
            x,y,v = p.mean(1).T
            z = (x-self.shore(v))/B
            a = f['m'][:,0]
            clip = (v>.1)&(v<self.at(self.end)[1]*B)&(z>-1.07)&(z<.65)
            old = clip & np.isin(a,[MAT[n] for n in ('granite','rustic','weed','wood','rust','metal','concrete')])
            boat = (((v>7.6)&(v<13.55))|((v>69.6)&(v<75.7)))&(z>-.58)&(z<3.15)
            old |= boat & np.isin(a,[MAT[n] for n in ('granite','rustic','weed','steel')])
            for key in np.unique(a[old]):
                self.stats['removed '+self.mats[key]] += int(np.sum(old&(a==key)))
            if old.any():
                need(np.all(m['count']==ids.size), 'unexpected chunk LOD')
                self.edits[int(c['mesh'])] = (None,ids[~old].ravel())
        for key in ['granite','rustic','weed','wood','rust','metal','concrete','steel']:
            need(self.stats['removed '+key]>0,'missing '+key+' at wall')
        for v in (8,70):
            w = self.w
            near = (abs(w['a'][:,1]/S-(v+1.1))<1.75)&(abs(w['half']-30.72)<.1)&(abs(w['a'][:,0]/S-self.shore(w['a'][:,1]/S)-1.08)<.1)
            need(near.sum()==4,'boat rail walls '+str(v))
            w['b'][near] = w['a'][near]   # retired, no change of SHIP addresses
        # These STEP triangles are left over from the low coping.
        t = np.frombuffer(self.sec[b'STEP'],'<f4').reshape(-1,10)
        a = t[:,:9].reshape(-1,3,3)
        keep = np.flatnonzero((t[:,9].view('<u4')==2)&np.all(abs(a[:,:,1]-26)<1,axis=1)&(a[:,0,2]<122.5*S))
        u,v = a[keep,:,::2].mean(1).T/S
        ids = keep[(abs(u-self.shore(v))<.42)&(v>0)&(v<122.22)]
        if len(ids):
            t = t.copy()
            for i in ids:
                a = t[i,:9].reshape(3,3)
                a[:,1] = [self.cap(self.chain(q[2]/S))*M for q in a]
            self.sec[b'STEP'] = t.tobytes()
        self.stats['raised STEP'] = len(ids)

    def masonry(self):
        # Replace pixel-wide gaps caused by SURF's stair-stepped shoreline
        # with a continuous strip following the dressed granite nose.
        for j in range(4*142):
            v = (j+.5)/4
            u = self.shore(v)
            for i in range(int(u*4)-1,int(u*4)+2):
                if (i+1)/4 > u+.085 and self.surf[i,j]==1:
                    self.surf[i,j] = 6
        # Draw into short local frames. Matching section ends are on the
        # bisector of the bend. One closed section down to below the bed.
        for index,(a,b,wi) in enumerate(zip(self.s[1:],self.s[2:],self.wid)):
            if a>=self.chain(141.5):
                break
            if index==0:
                a=0.
            q,r = self.at(a),self.at(b)
            d = unit(r-q)
            n = across(d)
            ha,hb = self.cap(a),self.cap(b)
            wall = self.w[wi]
            built = a<self.end
            if built:
                wall['a'],wall['b'] = (q-n*.22)*M,(r-n*.22)*M
                wall['half'] = .31*M
                wall['high'] = (min(ha,hb)-.035)*M
            # Five cm of overlap on bends. Narrow rectangles never
            # extend seaward of the drip by more than a few cm.
            self.plats.append(platform(q-n*.17-d*.04,ha,r-n*.17+d*.04,hb,.42 if built else .28,10.))
            if not built:
                continue
            h = (ha,hb)
            pair = self.model('wall_%02d'%index,q,d)
            for k in pair:
                # Horizontal displacement from the coast and height.
                # Proper return on the soffit of the projecting cope.
                def section(i):
                    top = h[i]
                    lip = [(-.48,top),(.19,top),(.243,top-.026),(.267,top-.067),(.267,top-.138),
                           (.238,top-.181),(.083,top-.181),(.083,top-.238),(.12,top-.255)]
                    return (lip if k.fine else [(-.48,top),(.26,top),(.26,top-.20),(.12,top-.24)])+[
                        (.14,top-.59),(.38,-3.51),(.41,-4.45),(.53,-10.15),(-.54,-10.15),(-.54,top-.28)]
                def pos(i,t):
                    s = (a,b)[i]
                    tangent = unit(self.at(s+.40)-self.at(s-.40))
                    w = self.at(s)+t[0]*across(tangent)-q
                    return [w@d,t[1],w@n]
                aa,bb = [[pos(i,t) for t in section(i)] for i in range(2)]
                mats = ([SALT,SALT,SALT,SALT,SALT,SOOT,SOOT,STONE] if k.fine else [SALT,SALT,SOOT])+[
                        STONE,STONE,('weed',rgb(142,133,112)),WEED,STONE,STONE,SALT]
                light = ([1.,1.,.98,.88,.74,.63,.58,.62] if k.fine else [1.,.86,.62])+[.73,1.,.81,.62,.4,.66,.87]
                for l,(mat,ao) in enumerate(zip(mats,light)):
                    i = (l+1)%len(aa)
                    # x cross -y points inwards, so traverse down first.
                    k.poly([aa[l],aa[i],bb[i],bb[l]],mat,
                           [ao,ao,ao,ao] if l!=len(aa)-6 else [.59,.96,.96,.59])
                if a==0:
                    plane(k,aa,[-1,0,0],STONE)
                if b==self.end:
                    plane(k,bb,[1,0,0],STONE)
                if not k.fine:
                    continue
                # Mason's beds, broken into differently sized granite lengths.
                for x in np.arange(1.16,b-a-.14,self.rng.uniform(1.25,1.94)):
                    y = ha+(hb-ha)*x/(b-a)
                    k.box(x-.007,y-.17,-.45,x+.007,y+.003,.255,SOOT,'ldrb')
                if b-a<4.:
                    continue
                for x in (self.rng.uniform(.7,2.4),b-a-self.rng.uniform(1.4,3.6)):
                    y = -2.93+self.rng.uniform(-.18,.25)
                    z = .38-.24*(y+3.51)/(self.cap(a+x)+2.92)
                    k.box(x-.13,y-.106,z-.07,x+.13,y+.106,z+.032,SALT,'b',ao=.75)
                    k.rect(x-.084,y-.059,x+.084,y+.059,z+.038,SOOT,.37)
                    k.rect(x-.071,y-.47,x+.083,y-.08,z+.048,WEED,.65)
                if index%3!=1:
                    x = self.rng.uniform(2.4,b-a-1.2)
                    # Leave space for hands beside the rusty uprights.
                    for sv in (4.94,23.39,45.42,77.04,95.51,120.66):
                        if abs(a+x-self.chain(sv))<.82:
                            x += 1.38 if x<(b-a)/2 else -1.38
                    y = self.cap(a+x)-1.57
                    z = .14+.24*.98/(self.cap(a+x)+2.92)
                    k.box(x-.097,y-.106,z-.095,x+.097,y+.093,z+.106,RUST)
                    k.tube([(x+.154*cos(t),y-.163+.154*sin(t),z+.157) for t in np.arange(10)*pi/5],.023,IRON,4,closed=True,cap=False)
                    k.box(x-.04,y-.045,z+.085,x+.04,y+.047,z+.19,IRON)
                if index%4==2:
                    x = 1.45
                    for y,w in ((-1.15,1.66),(-.87,1.16),(-.59,.63)):
                        z = .14+.24*(self.cap(a+x)-.59-y)/(self.cap(a+x)+2.92)
                        k.box(x-w*.5,y-.145,z-.11,x+w*.5,y+.116,z+.044,('concrete',rgb(169,161,143)),'b')
            self.stats['wall m'] += b-a

    def rails(self):
        start = .08
        cuts = sorted(self.gaps)+[(self.end,self.end)]
        for i,(end,b) in enumerate(cuts):
            need(end>start,'overlapping access openings '+str((start,end)))
            length = end-start
            # A single iron run between openings. Thin posts and round
            # rails at close range, silhouettes when across the bay.
            q = self.at(start)
            d = unit(self.at(end)-q)
            n = across(d)
            stations = np.linspace(start,end,max(2,round(length/1.93)+1))
            pts = np.array([self.at(x)-across(self.along(x))*.14 for x in stations])
            h = np.array([self.cap(x) for x in stations])
            p = np.stack([(pts-q)@d,h,(pts-q)@n],1)
            pair = self.model('rail_%02d'%i,q,d)
            k,far = pair
            for y,r in ((1.005,.032),(.645,.022),(.297,.021)):
                k.tube(p+[0,y,0],r,WHITE,4 if y<1 else 5,cap=False)
            for j,(x,y,z) in enumerate(p):
                k.tube([(x,y+t,z) for t in (-.008,.084,.99,1.047,1.105,1.133)],
                       [.099,.048,.048,.083,.064,.003],WHITE,5,cap=False)
                if j%4==1 or j in (0,len(p)-1):
                    k.box(x-.091,y-.018,z-.091,x+.091,y+.017,z+.091,RUST,'d')
                if j and j!=len(p)-1 and j%2:
                    continue
                far.box(x-.055,y,z-.055,x+.055,y+1.1,z+.055,WHITE,'ud')
            for j in range(0,len(p)-1,4):
                a,c = p[j],p[min(j+4,len(p)-1)]
                far.bars([a+[0,1,0],a+[0,.51,0]],[c+[0,1,0],c+[0,.51,0]],.055,WHITE)
            for a,c,low,high in zip(pts,pts[1:],h,h[1:]):
                self.strip(a,c,.039,min(low,high),max(low,high)+1.03,11)
            self.stats['white posts'] += len(p)
            start=b
        # Keep heavy battered timber clear of doors, ladders and trolleys.
        for i,s in enumerate(np.arange(4.,self.end-1.,9.15)):
            s += self.rng.uniform(-1.3,1.3)
            if any(a-.56<s<b+.56 for a,b in self.gaps+self.cover):
                continue
            d = self.along(s)
            q = self.at(s)
            y = min(self.cap(s)-.6,self.rng.uniform(-.8,.38))
            for k in self.model('pile_%02d'%i,q,d):
                k.box(-.18,-6.8,.11,.18,y,.6,('wood',rgb(125,106,88)),'db',ao=.8)
                if k.fine:
                    k.box(-.193,y-.31,.15,.193,y-.19,.616,IRON,'b')
                    k.box(-.187,-6.52,.10,.187,-3.58,.62,WEED,'db',ao=.63)
            self.strip(q+d*.18+across(d)*.39,q-d*.18+across(d)*.39,.205,-6.8,y,10)
            self.stats['timber piles'] += 1
            if y>self.cap(s)-2.12:
                self.cover.append((s-.27,s+.27))

    def flight(self, v, slot=None, slip=False):
        # Local x across a flight, z down it. The fishing stairs and
        # bathing-machine slip turn through 90 degrees on a square apron.
        parallel = slot is None
        s = self.chain(v)
        top = self.cap(s)
        q = self.at(s)
        width = 1.45 if not parallel else (1.48 if slip else 1.06)
        side = 1.50 if parallel else width
        along = self.along(s)
        if parallel:
            along = unit(self.at(s+(43 if slip else 15))-q)
        n = across(along)
        out = width+.48
        centre = q+n*out+along*side if parallel else q+n*.83
        d = along if parallel else n
        self.gap(s,side)
        pair = self.model(('slip' if slip else 'flight')+str(v),q,along,slot)
        if slip:
            length = 40.6
            y = float(self.bottom(centre+d*length))
            need(-5.<y<-3.6,'slip toe on dry sand')
            route = [(0.,top),(length,y-.08)]
            count=0
        else:
            # Solve at the actual toe, including the last buried half rise.
            going = .30
            landing = 1.48
            count = round((top+4.5)/.16)
            for _ in range(6):
                length = count*going+landing
                y = float(self.bottom(centre+d*length))
                need(-5.48<y<-3.56,f'no beach under {v}: {y}')
                rise = (top-y+.082)/count
                if .151<rise<.169:
                    break
                count = round((top-y+.082)/.16)
            need(.15<=rise<=.17,'stair rise')
            mid = count//2
            route = [(0.,top),(mid*going,top-mid*rise),(mid*going+landing,top-mid*rise),(length,top-count*rise)]
            print('steps',v,'risers',count,'rise',round(rise,4),'going',going,'drop',round(count*rise,3),'sand',round(y,3))
            self.stats['risers'] += count
        if parallel:
            self.cover.append((s-side,s+length+side+.4))
            start = q-.12*n
            end = q+n*(out+width)
            apron = platform(start,top,end,top,side)
        else:
            start = q-.06*n
            apron = platform(start,top,centre+.012*n,top,width)
        # Reuse old decks in their existing slots. A few mm of overlap
        # at each butt joint prevents floating-point cracks.
        decks = []
        for (z0,y0),(z1,y1) in zip(route,route[1:]):
            decks.append(platform(centre+d*(z0-.011),y0,centre+d*(z1+.011),y1,width,10))
        if not slip:
            if parallel:
                i = one((abs(self.p['a'][:,2]/S-v)<.3)&(self.p['thick']>9e5)&(abs(self.p['half']-.675*S)<1)&
                        (abs(self.p['a'][:,0]/S-q[0]*B)<.8),'boat plat '+str(v))
            else:
                i = self.select_plat(self.t['p'][slot,::2]/M,1.45,'stair plat '+str(v),.04)
            original=[]
            for l in range(3):
                original.append(i)
                if l<2:
                    i = self.select_plat(self.p['b'][i,::2]/M,self.p['half'][i]/M,'next landing '+str(v))
            self.p[original] = np.array(decks,P)
        else:
            self.plats.extend(decks)
        self.plats.append(apron)
        low = min(-6.15,y-.72)
        for k in pair:
            if parallel:
                k.box(-side,low,-.06,side,top-.025,out+width,STONE,'dru')
                k.poly([(-side,top-.025,-.06),(-side,top-.025,out+width),
                        (side,top-.025,out+width),(side,top-.025,-.06)],'concrete')
                rail = [[-side,top+1.,-.12],[-side,top+1.,out+width],[side,top+1.,out+width]]
                k.line(rail,.063,IRON)
                for x,h,z in rail[1:]:
                    k.box(x-.038,top-.02,z-.04,x+.038,h,z+.04,IRON)
                if k.fine:
                    k.line(np.array(rail)-[0,.47,0],.039,IRON)
            else:
                # Meet the crossfall just under the bullnose, then
                # flatten out at the first riser. No intersecting tops.
                ends = []
                for x in (-width,width):
                    y0 = np.interp(s+x,self.s,[self.cap(r) for r in self.s])-.006
                    back,front = (x,y0,.156),(x,top-.016,.83)
                    plane(k,[(x,low,.025),(x,low,.83),front,back,(x,y0,.025)],(x,0,0),STONE)
                    ends.append((back,front))
                k.poly([*ends[0],*ends[1][::-1]],'concrete')
            with k.at(side if parallel else 0.,0,out if parallel else .83,90 if parallel else 0.):
                def slab(a,b,ya,yb,m):
                    k.poly([(-width,ya,a),(-width,yb,b),(width,yb,b),(width,ya,a)],m)
                    for sign in (-1,1):
                        x=sign*width
                        plane(k,[(x,low,a),(x,low,b),(x,yb,b),(x,ya,a)],(sign,0,0),STONE,[.54,.54,.92,.92])
                if slip or not k.fine:
                    for (a,ya),(b,yb) in zip(route,route[1:]):
                        slab(a,b,ya,yb,SALT if slip else 'concrete')
                    if slip and k.fine:
                        for a in np.arange(.12,length-.1,.43):
                            h = top+(y-.08-top)*a/length
                            k.box(-width+.10,h-.022,a,width-.10,h+.014,a+.045,'kerb','dlr')
                else:
                    for i in range(count):
                        z = i*going+(landing if i>=mid else 0.)
                        h = top-(i+1)*rise
                        # A recessed riser under a rounded, pale leading edge.
                        slab(z,z+going-.034,h,h,('concrete',rgb(224,219,206)) if i%11==2 else 'concrete')
                        e=z+going
                        k.poly([(-width,h,e-.034),(-width,h-.009,e),(width,h-.009,e),(width,h,e-.034)],SALT)
                        lip = (.025 if parallel else .016) if i==0 else (0. if i==mid else .009)
                        k.rect(-width,h,width,h+rise-lip,z,'concrete',.74)
                        for sign in (-1,1):
                            x=sign*width
                            plane(k,[(x,low,e-.034),(x,low,e),(x,h-.009,e),(x,h,e-.034)],(sign,0,0),STONE)
                    slab(route[1][0],route[2][0],route[1][1],route[2][1],'concrete')
                k.rect(-width,low,width,route[-1][1],length,STONE)
                for sign in (-1,1):
                    x = sign*(width-.073)
                    start = (x,top+.97,-.025)
                    if not parallel:
                        at = s+sign*width
                        socket = self.at(at)-.14*across(self.along(at))-q
                        start = (socket@along,self.cap(at)+1.005,socket@n-.83)
                    path = [start]+[(x,h+.97,z) for z,h in route]
                    for (a,ya),(b,yb) in zip(route,route[1:]):
                        if k.fine:
                            for z in np.linspace(a,b,ceil((b-a)/1.86)+1)[:-1]:
                                h = ya+(yb-ya)*(z-a)/(b-a)
                                k.bars([(x,h-.19,z)],[(x,h+.98,z)],.052,IRON)
                    if k.fine:
                        path.append((x,route[-1][1]+.01,length))
                        k.tube(path,.036,IRON,5)
                        k.line([(x,h+.52,z) for z,h in route],.035,IRON)
                    else:
                        k.line(path,.072,IRON)
        # Rails have collision only where visible. Tighten sloping
        # sections so the upper end never makes an invisible tall panel.
        for sign in (-1,1):
            x = sign*(width-.073)
            foot = centre+across(-d)*x
            for (a,ya),(b,yb) in zip(route,route[1:]):
                t = np.linspace(a,b,ceil((b-a)/.85)+1)
                for r0,r1 in zip(t,t[1:]):
                    self.strip(foot+d*r0,foot+d*r1,.042,low,ya+(yb-ya)*(r0-a)/(b-a)+.98,11)
            if not parallel:
                self.strip(foot-.90*d,foot,.04,low,top+1,11)
        if parallel:
            self.strip(q-along*side,q-along*side+n*(out+width),.05,low,top+1,11)
            self.strip(q-along*side+n*(out+width),q+along*side+n*(out+width),.05,low,top+1,11)
        sign = pair[0]
        if not parallel or slip:
            with sign.at(-side-.61,top,-.21,180):
                sign.box(-.042,-.05,-.047,.042,1.42,.047,IRON)
                sign.box(-.409,1.13,-.061,.409,1.42,.061,WHITE)
                sign.box(-.392,1.15,.059,.392,1.4,.068,('paint',rgb(24,57,72)),'b')
                for path in strokes('SLIPWAY' if slip else 'BEACH',.103)[0]:
                    for a,b in zip(path,path[1:]):
                        if np.linalg.norm(b-a)<.001:
                            continue
                        w = across(unit(b-a))*.0075
                        sign.poly([(x,h+1.22,.075) for x,h in (a+w,b+w,b-w,a-w)],WHITE)
        pts = [centre+d*(length+1.45),centre]
        if parallel:
            pts += [q+n*out]
        pts += [q-.08*n,q-n*(3.35 if not parallel else 2.55)]
        self.route('slip' if slip else 'steps'+str(v),pts)

    def bridges(self):
        # Grade the existing lookout gangway. Keep the house level and
        # leave the sunk ends of the piles below the sand.
        t = one(self.name=='nod_stilt_house','lookout hut')
        i = one((abs(self.p['half']/M-.75)<.01)&(abs(self.p['a'][:,2]/S-30.45)<.12)&
                (abs(self.p['b'][:,0]/S-331.26)<.12),'lookout gangway')
        p = self.p[i]
        a,b = (p[key][::2].astype(float)/M for key in ['a','b'])
        d = unit(b-a)
        limit = self.chain(b[1]*B)
        end = self.at(limit)
        h = self.cap(limit)
        distance = (end-b)@d
        slope = (h-.32)/(14.6+distance)
        def jetty(p,q,v):
            z = p[:,2]
            active = z>4.005
            z[z>18.58] += distance+.05
            p[active,1] += np.maximum(0.,z[active]-4.)*slope
            low = active & (p[:,1]-np.maximum(0.,z-4.)*slope < -1.)
            p[low,1] = np.minimum(-6.2,p[low,1])
            # Correct the face normal for the shear.
            n = v['n'][active].astype(float)
            n[:,2] -= n[:,1]*slope
            v['n'][active] = np.rint(n/np.linalg.norm(n,axis=1)[:,None]*127)
        self.deform(t,jetty)
        # Original PLAT began at 3.90 m and the centred deck only
        # reached 3.80. The timber actually runs from -3.4 to +4.0.
        deck = one((abs(self.p['half']/M-3.8)<.01)&(abs(self.p['a'][:,0]/S-339.27)<.06)&
                   (abs(self.p['a'][:,2]/S-32.16)<.06),'lookout deck')
        for key in ('a','b'):
            self.p[deck][key][::2] += d*.30*M
        self.p[deck]['half'] = 3.70*M
        self.p[i] = platform(a,.32,b+d*(distance+.05),h,.75,.62)
        # On m11d the two lookout decks sit in the tail suppressed
        # by cityphys::liner(false) and city::ship(false,...). Mirror
        # only those collision records ahead of the cut. Matching top
        # planes select the same floor when the liner is present.
        cut = len(self.p)-int(np.frombuffer(self.sec[b'SHIP'],'<u4')[0])
        need(cut>=0,'SHIP deck count')
        for row in (deck,i):
            if row>=cut:
                self.plats.append(tuple(self.p[row]))
                self.stats['permanent lookout decks'] += 1
        self.gap(limit,.81)
        self.route('lookout',[a-d*.45,b+d*(distance+1.5)])
        print('jetty',round(h,4),round(slope,4))
        # Deck of the pleasure pier is up seven risers from the paving.
        i = one(self.name=='pier.0.0','pier entrance')
        q = self.t['p'][i,::2].astype(float)/M
        j = self.select_plat(q,5.5,'pier deck',1.10)
        d = unit(self.p['b'][j,::2]/M-q)
        h = float(self.p['a'][j,1]/M)
        self.gap(self.chain((q+3.6*d)[1]*B),5.52)
        self.p['thick'][j] = 1.45*M
        self.plats.append(platform(q-2.29*d,.01,q-.19*d,h,5.45,1.5))
        self.plats.append(platform(q-.21*d,h,q+.03*d,h,5.45,1.5))
        # Net::height takes its first match from LFHT. Pedestrians
        # approaching from the side need the same entrance as Lara.
        need(b'LFHT' in self.sec,'pedestrian decks')
        ped = np.frombuffer(self.sec[b'LFHT'],P)
        one((np.linalg.norm(ped['a']-self.p['a'][j],axis=1)<1.)&
            (abs(ped['half']/M-5.5)<.01),'pier walking surface')
        self.sec[b'LFHT'] += np.array(self.plats[-2:],P).tobytes()
        for k in self.model('pier',q,across(-d)):
            for l in range(7):
                k.box(-5.45,-.08,-2.29+l*.3,5.45,h*(l+1)/7,-1.99+l*.3,SALT,'df')
            k.box(-5.45,-.08,-.19,5.45,h,.015,STONE,'dfb')
        self.route('pier',[q-d*3,q+d*6])
        i = one(self.name=='lifeboat_house.0.0','lifeboat station')
        q = self.t['p'][i,::2]/M
        j = self.select_plat(q,2.9,'lifeboat slip',.10)
        need(self.p['b'][j,1]/M<-5,'short lifeboat slip')

    def ladders(self):
        # Keep the original rusty ladders, moving the one in the middle
        # of the second stair clear of its northern cheek.
        ladders = self.lad
        x,v = ladders[:,:2].T/S
        ids = np.where((abs(x-self.shore(v))<.18)&(v>0)&(v<118))[0]
        need(len(ids)==5,'original LADR count')
        for i in ids:
            sv = float(v[i])
            s = self.chain(45.42 if abs(sv-44.45)<.1 else sv)
            self.gap(s,.65)
            q = self.at(s)
            d = self.along(s)
            n = across(d)
            h = self.cap(s)
            low = max(-6.18,float(self.bottom(q+.62*n))-.24)
            at = q+n*.535
            ladders[i] = (*at*M,atan2(n[1],n[0]),low*M,h*M)
            for k in self.model('ladder%d'%round(sv),q,d):
                for side in (-.27,.27):
                    k.box(side-.032,low,.49,side+.032,h+.81,.57,RUST)
                    if k.fine:
                        for y in np.arange(h-.16,low,-1.39):
                            k.box(side-.029,y-.04,.02,side+.029,y+.04,.5,IRON,'fb')
                if k.fine:
                    for y in np.arange(h-.19,low,-.277):
                        k.box(-.243,y-.019,.501,.243,y+.019,.559,RUST,'lr')
            self.grips.append((xyz(at,low),xyz(at,h),n,LADDER,TOP|WET,65535.,NONE,0))
        for sv in (120.66,134.43):
            i = one((self.name=='harb2_quay_ladder')&(abs(self.v-sv)<.05),'harbour ladder')
            s = self.chain(sv)
            n = across(self.along(s))
            at = self.at(s)+n*(.48 if sv<122 else .22)
            self.t['p'][i,::2] = at*M
            self.grips.append((xyz(at,-5.9),xyz(at,.06),n,LADDER,TOP|WET,65535.,NONE,0))
            if s<self.end:
                self.gap(s,.62)
            else:
                # Existing harbour rail pitch is one block.
                ii = one((self.name=='railing')&(abs(self.v-sv)<.12)&self.near,'harbour rail')
                self.t['mesh'][ii] = self.names.index('greens_sea_steps')+self.head[3]
                self.t['far'][ii] = self.t['scale'][ii] = 0
        # Raise existing coping HOLD records without renumbering any
        # other record, including the city's wheel climbs and pier bars.
        h = self.hold
        u,v = h['a'][:,::2].T/S
        old = (h['kind']==LEDGE)&(h['owner']==NONE)&(abs(u-self.shore(v))<.46)&(v>=0)&(v<122)&(abs(h['a'][:,1]-26)<1.)
        need(old.sum()>=8,'existing coping HOLD')
        for i in np.where(old)[0]:
            for key in ('a','b'):
                row = h[key][i]
                s = self.chain(row[2]/S)
                row[:] = xyz(self.at(s)+across(self.along(s))*(.245 if h['n'][i,0]>0 else -.45),self.cap(s))
        self.stats['raised HOLD'] = int(old.sum())

    def coping(self):
        # Do not offer a hang with her legs inside a flight, a pile,
        # the bridge deck or the launch ramp. Leave the old HOLDs intact.
        cuts = sorted(self.gaps+self.cover)
        for a,b in zip(self.s,self.s[1:]):
            if a>=self.end:
                break
            n = across(unit(self.at(b)-self.at(a)))
            start = a
            for end,next_start in cuts+[(b,b)]:
                length = min(b,end-.26 if end<b else b)-start
                if length>.14:
                    div = np.linspace(start,start+length,ceil(length/6.)+1)
                    for l,r in zip(div,div[1:]):
                        p,q = [xyz(self.at(s)+n*.26,self.cap(s)) for s in (l,r)]
                        self.grips.append((p,q,n,LEDGE,HANDS|WET,65535.,NONE,0))
                if end>=b:
                    break
                start = max(start,next_start+.26)
        need(len(self.grips)>36,'exposed coping')

    def furniture(self):
        tag = self.name
        # The front step cantilevers down a crossfall of up to 26.5 cm.
        # Extend only the bottom vertices, keeping paint, door and tread.
        def sill(p,q,v):
            low = abs(p[:,1])<.002
            need(low.any(),'no foot to '+tag[i])
            p[low,1] -= drop
        for name,drop,expected in [('beach_hut',.31,49),('greens_shelter_sea',.076,4)]:
            ids = np.where((tag==name)&self.near)[0]
            need(len(ids)>=expected and len(np.unique(self.t['mesh'][ids]))==1,name+' foundations')
            i = ids[0]
            self.deform(i,sill,local=True)
            self.stats[name+' foundations'] = len(ids)
        names = ['greens_park_lamp','greens_sea_telescope','bench','bin_street','greens_shelter_sea']
        for n in names:
            ids = np.where((tag==n)&self.near&(self.v<122)&(self.off<-.14))[0]
            need(len(ids)>0,n)
            for i in ids:
                t = self.t[i]
                q = t['p'][::2].astype(float)/M
                old = q.copy()
                v = self.v[i]
                if n=='greens_park_lamp':
                    if abs(v-62.9)<.1:
                        continue  # inland flower bed
                    for z in (26,44,58):
                        if abs(v-z-1.5)<.18:
                            s = self.chain(z)+2.08
                            q = self.at(s)-across(self.along(s))*.69
                    a = one(np.linalg.norm(self.lamp[:,[0,2]]/M-old,axis=1)<.06,'lamp light '+str(v))
                y = self.land(q)
                if n!='greens_shelter_sea':
                    # A level socket on the sloping flags. Footprint from
                    # this mesh's feet, not from its cornice or seat.
                    m = self.m[t['mesh']]
                    idx = np.unique(self.indices(m,0))
                    p = self.vtx['p'][idx].astype(float)*m['scale']*t['scale']/(M*4096.)
                    x,z = abs(p[p[:,1]<p[:,1].min()+.01,::2]).max(axis=0)+.046
                    theta = float(t['yaw'])*pi/32768
                    d = np.array([cos(theta),sin(theta)])
                    heights = [self.land(q+dx*d+dz*across(d)) for dx in (-x,x) for dz in (-z,z)]
                    if max(heights)-min(heights)>.004:
                        y = max(heights)+.012
                        number = self.stats['sockets']
                        for k in self.model('socket_%02d'%number,q,d):
                            k.box(-x,min(heights)-.028,-z,x,y+.002,z,SALT,'d')
                        self.stats['sockets'] += 1
                if n=='greens_park_lamp':
                    self.lamp[a,:3] = xyz(q,y+3.4)
                t['p'] = xyz(q,y)
                self.stats[n] += 1
        for n,count in zip(names,(11,5,5,6,4)):
            need(self.stats[n]>=count,'missing promenade '+n)
        # WPNT left/right are clearances, not path coordinates. People,
        # dogs and cyclists retain their routes and the pier crossing.
        import traffic
        p = np.frombuffer(self.sec[b'WPNT'],traffic.STEP).copy()
        u,v = p['x']/128.,p['z']/128.
        coast = (self.shore(v)-u)/B
        sel = (coast>0)&(coast<8)&(v<122)&((v<84.8)|(v>90.1))
        need(sel.sum()>100,'promenade route')
        for key in ('left','right'):
            new = np.minimum(p[key][sel],np.maximum(.16,coast[sel]-1.14)*M)
            self.stats['path margins'] += int(np.sum(new<p[key][sel]))
            p[key][sel] = new
        self.sec[b'WPNT'] = p.tobytes()

    def water(self,src,dest):
        # Update only the tiles over this frontage. The shader reads
        # SHORE001, not PLAT. Rasterise the actual modified near meshes
        # as in fit_shore, retaining boats, depth offshore and other banks.
        from scipy.ndimage import distance_transform_edt
        data = (src/'shore.bin').read_bytes()
        need(data[:8]==b'SHORE001','shore header')
        tiles = np.empty((64,64,32,32,4),'u1')
        off=8
        for row in tiles:
            for t in row:
                code = data[off:off+4]
                off+=4
                if code==bytes(4):
                    t[:] = np.frombuffer(data,'u1',4096,off).reshape(t.shape)
                    off+=4096
                else:
                    t[:] = np.frombuffer(code,'u1')
        need(off==len(data),'shore length')
        field = tiles.transpose(0,2,1,3,4).reshape(2048,2048,4)
        bed = np.full((2048,2048),-10.,'f')
        mud = np.zeros(bed.shape,bool)
        for mi,(ids,v) in self.edits.items():
            if ids is None:
                continue
            name = self.names[mi-self.head[3]]
            if name.split('.')[0] not in ('beach','mud'):
                continue
            t = self.t[one(self.t['mesh']==mi,name)]
            row = self.m[mi]
            tri = v['p'][np.searchsorted(ids,self.indices(row,0))]
            fit_shore.beach(bed,mud,fit_shore.world(t,tri,row['scale']),name.startswith('mud'))
        window = np.s_[0:580,1250:1510]
        depth = bed[window]
        sea = ((self.surf.T[window]&7)==6)&(depth<0)
        image = field[window]
        distance = (distance_transform_edt(sea)-distance_transform_edt(~sea)-np.where(sea,.5,-.5))*fit_shore.DX
        v,u = np.ogrid[:580,1250:1510]
        near = (abs((u+.5)/4-self.shore((v+.5)/4))<9)&(v<562)
        image[:,:,0][near] = fit_shore.grid(distance,-16,16)[near]
        sel = (depth>-9)&near
        image[:,:,1][sel] = fit_shore.grid(-depth,-2,6)[sel]
        image[:,:,2][sel] = np.where(mud[window][sel],0,255)
        temp = dest/'shore.front4.new'
        with temp.open('xb') as f:
            f.write(data[:8])
            for row in field.reshape(64,32,64,32,4).transpose(0,2,1,3,4):
                for t in row:
                    f.write(t[0,0].tobytes() if t[0,0].any() and (t==t[0,0]).all() else bytes(4)+t.tobytes())
        os.replace(temp,dest/'shore.bin')

    def save(self,src,dest):
        s = self.sec
        # New grips use city_climb's second indexed HOLD run. Existing
        # HOLD/HCEL indices stay stable. Merge the lead's wall additions.
        add = np.array(self.grips,HOLD)
        if b'WGRP' in s:
            need(b'WGCL' in s,'orphaned wall grips')
            add = np.concatenate([np.frombuffer(s[b'WGRP'],HOLD),add])
        else:
            self.order.extend([(b'WGRP',48),(b'WGCL',4)])
        cells = np.clip(((add['a']+add['b'])[:,::2]/8192).astype(int),0,127)@[1,128]
        perm = np.argsort(cells,kind='stable')
        s[b'WGRP'] = add[perm].tobytes()
        s[b'WGCL'] = np.searchsorted(cells[perm],np.arange(16385)).astype('<u4').tobytes()
        self.stats['added grips'] = len(self.grips)
        self.stats['added WALL'] = len(self.walls)
        self.stats['added PLAT'] = len(self.plats)
        s[b'WALL'] = self.w.tobytes()+np.array(self.walls,bodies.WALL).tobytes()
        end = len(self.p)-int(np.frombuffer(s[b'SHIP'],'<u4')[0])
        s[b'PLAT'] = self.p[:end].tobytes()+np.array(self.plats,P).tobytes()+self.p[end:].tobytes()
        for tag,a in [('LADR',self.lad),('LAMP',self.lamp),('HOLD',self.hold),('SURF',self.surf)]:
            s[tag.encode()] = a.tobytes()
        stats = Counter()
        for name,slot,q,d,pair in self.models:
            for l,k in enumerate(pair):
                stats[(name.split('_')[1].rstrip('0123456789'),l)] += k.triangles()
        total = [sum(n for (k,i),n in stats.items() if i==l) for l in (0,1)]
        print('triangles before credit for retired work',total,dict(stats))
        print('changes',dict(self.stats))
        need(total[0]<=25000 and total[1]<=4000,'triangle budget')
        self.water(src,dest)
        # Copy only referenced corners of the changed objects. No global
        # rebasing, no dependence on an immediately preceding mesh span.
        vs,ts = [s[b'VERT']],[s[b'INDX']]
        nv,nt = len(self.vtx),len(self.ix)
        for mi,(ids,v) in self.edits.items():
            m = self.m[mi]
            if ids is None:
                used,indices = np.unique(v,return_inverse=True)
                vertices = self.vtx[used]
                m['first'],m['count'] = nt,len(v)
                ts.append(indices.astype('<u4').tobytes())
                nt += len(v)
            else:
                vertices = v
                first = []
                for j in range(3):
                    indices = np.searchsorted(ids,self.indices(m,j)).astype('<u4')
                    first.append(nt)
                    ts.append(indices.tobytes())
                    nt += indices.size
                m['first'] = first
            m['base'] = nv
            nv += len(vertices)
            vs.append(vertices.tobytes())
        s[b'VERT'],s[b'INDX'] = b''.join(vs),b''.join(ts)
        vs.clear()
        ts.clear()
        s[b'MESH'] = self.m.tobytes()
        import kit
        from fit_s_big2 import append_new_props
        defs = [(n,kit.Ready(a.arrays()),kit.Ready(b.arrays()),82.,650.,None) for n,_,_,_,(a,b) in self.models]
        registry = append_new_props(self.head,s,defs)
        ch = np.frombuffer(s[b'CHNK'],CHNK).copy()
        mesh = np.frombuffer(s[b'MESH'],MESH)
        for name,i,q,d,_ in self.models:
            idx,reach = registry[name]
            t = self.t[i]
            t['mesh'],t['far'],t['scale'],t['flags'],t['tint'] = idx,reach,4096,0,0xffffffff
            t['yaw'] = round(atan2(d[1],d[0])*32768/pi)%65536
            t['p'] = xyz(q,0.)
            a,n = ch['things'].astype(int).T
            c = ch[one((i>=a)&(i<a+n),'prop chunk '+name)]
            r = mesh['r'][idx]+np.linalg.norm(mesh['c'][idx])
            c['r'] = max(c['r'],np.linalg.norm(t['p']-c['c'])+r)
            c['low'],c['high'] = min(c['low'],-r),max(c['high'],r)
        s[b'CHNK'] = ch.tobytes()
        s[b'THNG'] = self.t.tobytes()
        need(not (dest/'city.trc.new').exists(),'occupied temp file')
        addcar.save(str(dest/'city.trc'),self.head,self.order,s)

    def run(self,src,dest):
        self.cover = []
        self.foreshore()
        self.clean()
        self.masonry()
        for v,i in zip((26,44,58),self.stair):
            self.flight(v,i)
        self.flight(8)
        self.flight(70)
        self.flight(99,slip=True)
        self.bridges()
        self.ladders()
        self.furniture()
        self.rails()
        self.coping()
        self.save(src,dest)


if __name__=='__main__':
    src,dest = map(Path,sys.argv[1:])
    need(src.resolve()!=dest.resolve(),'fresh destination required')
    dest.mkdir(parents=True,exist_ok=True)
    Front(src).run(src,dest)
