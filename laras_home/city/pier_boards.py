"""Look for bare backs at both distances. run.py pier_boards OLD NEW runs the same sweep on its own.
Work in city units. An eye sample is a witness, not a proof that every other view is hidden.
"""
import math
from collections import defaultdict, Counter
from pathlib import Path
import sys
import numpy as np
from mesh import MAT, VERTEX
from pack import FACADE, S
import facade
from kit import M

PLAT = np.dtype([('a','<f4',3),('b','<f4',3),('half','<f4'),('thick','<f4'),('surface','<u4'),('pad','<u4',3)])
BOARD = ('board','notice','signpost','fascia','chalk','hoard','headline','plaque','finger','street_plate','bill_','poster')
FLAGS = ('banner','flag','pennant')
PRINT = (MAT['sign'],MAT['poster'])


def poses(town,i,name):
    if i<town.first:
        fac = np.frombuffer(town.s[b'FACD'],FACADE)
        grid = np.frombuffer(town.s[b'GRID'],'<u2')
        cells = np.frombuffer(town.s[b'CELL'],'<u4')
        dims = np.frombuffer(town.s[b'MODS'],'<f4').reshape(-1,2)[i]
        for j in np.flatnonzero(grid==i):
            f = fac[cells[j]]
            c,s = f['along']
            row,col = divmod(int(j)-int(f['grid']),int(f['cols']))
            origin = f['o']+np.array([(col+.5)*f['cell'][0]*c,row*f['cell'][1],(col+.5)*f['cell'][0]*s])
            yield origin,c,s,np.r_[f['cell']/dims,1.]
    elif i<town.h[4]:
        for t in town.things[town.things['mesh']==i]:
            a = int(t['yaw'])*math.tau/65536
            yield t['p'],math.cos(a),math.sin(a),float(t['scale'])/4096
    else:
        j = i-town.h[4]
        yield np.array([(j//16+.5)*32*S,town.h[5],(j%16+.5)*32*S]),1,0,np.array([1,1,-1])


class Walk:
    def __init__(self,town):
        self.h = np.frombuffer(town.s[b'HGHT'],'<i2').reshape(1025,1025)
        self.near = defaultdict(list)
        def put(q,lo,hi,kind):
            x,z = np.floor(q.min(0)/4096).astype(int)
            u,v = np.floor(q.max(0)/4096).astype(int)
            for i in range(x,u+1):
                for j in range(z,v+1):
                    self.near[i,j].append((q.tolist(),float(lo),float(hi),kind))
        for p in town.prism:
            if p['count']>=3 and p['high']>p['low']:
                put(town.ring[p['first']:p['first']+p['count']],p['low'],p['high'],'roof')
        for p in np.frombuffer(town.s[b'PLAT'],PLAT):
            a,b = p['a'][[0,2]],p['b'][[0,2]]
            edge = b-a
            n = np.array([edge[1],-edge[0]])*p['half']/max(1,np.linalg.norm(edge))
            y = (p['a'][1]+p['b'][1])*.5
            put(np.array([a+n,b+n,b-n,a-n]),y-p['thick'],y,'deck')

    def seen(self,pos,n):
        x,y,z = pos
        for d,side in ((1.2,0),(3.,.42),(3.,-.42),(7.,0),(12.,.3)):
            u,v = x-M*d*(n[0]+side*n[2]),z-M*d*(n[2]-side*n[0])
            if not (0<u<512*S and 0<v<512*S):
                continue
            levels = [(float(self.h[round(u/512),round(v/512)]),'street')]
            solid = []
            for q,lo,hi,kind in self.near[int(u//4096),int(v//4096)]:
                inside = False
                a,b = q[-1]
                for c,e in q:
                    if (b>v)!=(e>v) and u<a+(v-b)*(c-a)/(e-b):
                        inside = not inside
                    a,b = c,e
                if inside:
                    solid.append((lo,hi))
                    levels.append((hi,kind))
            for floor,kind in reversed(levels):
                if floor<-2200 or abs(floor+705-y)>d*930+1800:
                    continue
                if not any(lo<floor+760 and hi>floor+50 for lo,hi in solid):
                    return kind
        return None


def pieces(t,ids):
    # Orientations are in the vertex. Mesh coordinates are reflected at draw time.
    links = defaultdict(list)
    for i in ids:
        for x in t[i]:
            links[x].append(i)
    left = set(ids)
    while left:
        group = [left.pop()]
        for i in group:
            for j in t[i]:
                for other in links[j]:
                    if other in left:
                        left.remove(other)
                        group.append(other)
        yield group


def backed(p,n,tri,norm):
    # Ray from the print into the case. Only the faces which an observer behind
    # it can see count. The other side may be another print at exactly zero.
    mask = (norm@n < -.58)
    a,b,c = tri[mask].transpose(1,0,2)
    u,v = b-a,c-a
    g = np.cross(u,v)
    d = g@n
    ok = abs(d)>1e-5
    dist = ((p-a)*g).sum(1)/np.where(ok,d,1)
    ok &= (dist>=-2)&(dist<=230)
    if not ok.any():
        return False
    q = (p-a[ok])-dist[ok,None]*n
    h = g[ok]
    x = (np.cross(q,v[ok])*h).sum(1)
    y = (np.cross(u[ok],q)*h).sum(1)
    return bool(np.any((x>=-.1)&(y>=-.1)&(x+y<=(h*h).sum(1)*1.00001)))


def shell(v,t,n,depth,scale,cloth,room):
    # A back with opposite winding, then four corners per boundary edge.
    ids,back = np.unique(t.ravel(),return_inverse=True)
    tri = back.reshape(-1,3)
    boundary = {}
    for a,b,c in tri:
        for i,j in ((a,b),(b,c),(c,a)):
            if (j,i) in boundary:
                del boundary[j,i]
            else:
                boundary[i,j] = 1
    if not boundary:
        return None
    a = v[ids].copy()
    p = a['p'].astype(float)
    q = np.rint(p-n*depth/scale)
    if np.max(abs(q))>32767:
        return None
    a['p'] = q
    a['n'] = -a['n']
    a['m'] = MAT['cloth' if cloth else 'boards']
    if room:
        a['uv'] = 0
        a['lm'] = 65535
        a['c'] = (168,145,111,255)
    else:
        a['uv'] = (0x944c,0)
    i,j = np.array(list(boundary)).T
    side = np.stack([a[i],a[i],a[j],a[j]],1)
    side['p'][:,0] = p[i]
    side['p'][:,3] = p[j]
    g = np.cross(q[i]-p[i],p[j]-p[i])
    g /= np.maximum(1e-9,np.linalg.norm(g,axis=1,keepdims=True))
    side['n'] = np.rint(g[:,None,:]*127)
    side['m'] = MAT['cloth' if cloth else 'steel']
    wall = np.arange(len(i))[:,None]*4+np.array([0,1,2,0,2,3])+len(a)
    return np.concatenate([a,side.ravel()]),np.r_[tri[:,::-1].ravel(),wall.ravel()]


class Scan:
    def __init__(self,town):
        self.town = town
        self.walk = Walk(town)
        self.rows = defaultdict(Counter)
        self.by_name = Counter()
        self.open = Counter()

    def mend(self,name,lod,v,tri,scale,where,room=False):
        if not len(tri):
            return
        faces = v[tri[:,0]]
        mat = faces['m']
        cloth = any(s in name for s in FLAGS)
        clock = 'clock' in name
        named = any(s in name for s in BOARD)
        mask = np.isin(mat,PRINT)
        if room:
            mask |= (mat&256)!=0
        if named or cloth or clock:
            mask |= np.isin(mat,[0,1,2,3,MAT['boards'],MAT['metal'],MAT['gloss'],MAT['lamp'],MAT['cloth'],MAT['fabric'],MAT['plating'],MAT['wood']])
        elif not room and (name=='chunk' or ('.' in name and not name.startswith(('high_','titanic_','nod_','grip_')))):
            # 'cloth' is also used for rope, sacks and unfinished wood. Only
            # consider broad hanging panels on buildings outside the named set.
            mask |= (mat==MAT['cloth'])
        mask &= abs(faces['n'][:,1])<60
        if not mask.any():
            return
        p = v['p'].astype(float)*scale
        normals = faces['n'].astype(float)/127
        points = p[tri]
        vs,ts,base = [v],[tri.ravel()],len(v)
        for group in pieces(tri,np.flatnonzero(mask)):
            t = tri[group]
            xyz = points[group]
            size = np.ptp(xyz.reshape(-1,3),0)
            if size[1]<55 or np.hypot(size[0],size[2])<76:
                continue
            n = normals[group].mean(0)
            if np.linalg.norm(n)<.88:
                continue
            n /= np.linalg.norm(n)
            if np.ptp(xyz@n)>max(3.,.04*max(size)):
                continue
            m = mat[group[0]]
            kind = ('clock' if clock else 'banner' if cloth or m==MAT['cloth'] else
                    'hoarding' if 'billboard' in name or 'hoard' in name else
                    'fascia' if name.startswith('cell:') else 'poster' if m==MAT['poster'] or room else 'sign')
            if kind=='banner' and not cloth and (max(size)<410 or size[1]<180):
                continue
            # Narrow flanks of a cable, rim or bracket aren't sign faces.
            g = np.cross(xyz[:,1]-xyz[:,0],xyz[:,2]-xyz[:,0])
            if np.linalg.norm(g,axis=1).sum()<max(size)*70:
                continue
            r = self.rows[kind,lod]
            r['faces'] += 1
            r['placed'] += len(where)
            centre = xyz[0].mean(0)
            if backed(centre,n,points,normals):
                continue
            if not where:
                r['unplaced'] += 1
                continue
            self.open[name] += 1
            witness = Counter()
            for pos,c,s,fit in where:
                axes = np.array([(c,0,s),(0,1,0),(s,0,-c)])
                view = self.walk.seen(pos+(centre*fit)@axes,(n/fit)@axes)
                if view:
                    witness[view] += 1
            # Also close exposed sheets for which the sparse eye samples miss
            # a landing. A distant view or a new climbing route can expose them.
            depth = {'clock':49,'banner':3,'hoarding':85,'fascia':54,'poster':16,'sign':28}[kind]
            made = shell(v,t,n,depth,scale,kind=='banner',room)
            if made is None:
                r['skipped'] += 1
                continue
            a,b = made
            r.update(witness)
            self.by_name[name] += len(where)
            r['fixed'] += 1
            r['copies'] += len(where)
            vs.append(a)
            ts.append(b+base)
            base += len(a)
        if len(vs)>1:
            return np.concatenate(vs),np.concatenate(ts).astype('<u4')

    def city(self):
        town = self.town
        v = np.frombuffer(town.s[b'VERT'],VERTEX)
        t = np.frombuffer(town.s[b'INDX'],'<u4')
        for i,row in enumerate(town.mesh):
            if i in town.new:
                continue
            name = ('cell:'+facade.NAMES[i] if i<town.first else town.names[i-town.first] if i<town.h[4] else 'chunk')
            if name.startswith(('pier.','pavilion','arcade_','nod_booth')):
                continue
            changed,pair,where = False,[],None
            for lod,(a,count) in enumerate(zip(row['first'],row['count'])):
                if lod and (a,count)==(row['first'][lod-1],row['count'][lod-1]):
                    continue
                if not count:
                    pair.append((np.zeros(0,VERTEX),np.zeros(0,'<u4')))
                    continue
                used,back = np.unique(t[a:a+count],return_inverse=True)
                part = v[row['base']+used]
                if where is None:
                    where = list(poses(town,i,name))
                x = self.mend(name,lod,part,back.reshape(-1,3),float(row['scale']),where)
                changed |= x is not None
                pair.append(x or (part,back.ravel().astype('<u4')))
            if changed:
                town.new[i] = pair

    def report(self):
        print('kind lod / candidate faces, placements, open models fixed, copies fixed, street, roof, deck, skipped, unplaced')
        for (kind,lod),row in sorted(self.rows.items()):
            print(kind,lod,*(row[k] for k in ('faces','placed','fixed','copies','street','roof','deck','skipped','unplaced')))
        print('open surfaces by mesh:',dict(sorted(self.open.items())))
        print('mended placements by mesh:',dict(sorted(self.by_name.items())),flush=True)


if __name__=='__main__':
    from fit_pier import fit
    fit(*map(Path,sys.argv[1:]))
