"""run.py fit_s_walls3 OLD NEW. Kingsmere party walls, repairs and climbing.

Read the live facade grids and the triangles of the last pass. Never depend on
a previous audit, row numbers, or the contents of NEW. Distances in city units.
"""
import csv
import math
import mmap
import os
from pathlib import Path
from random import Random
import struct
import sys
from collections import Counter, defaultdict

import numpy as np
from numba import njit
from scipy.spatial import cKDTree

import facade
import fit_s_gables2 as g
from fit_s_gables2 import M, S, rgb, tint565, mix32, WHITE, WallBuilder


def read(path):
    with path.open('rb') as f:
        data = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    assert data[:8] == b'TRCITY01'
    head = list(struct.unpack_from('<6I', data, 8))
    order, sec = [], {}
    for i in range(head[0]):
        tag, stride, at, size = struct.unpack_from('<4sIQQ', data, 32 + 24*i)
        order.append((tag, stride))
        sec[tag] = memoryview(data)[at:at+size]
    # Only these two small tables are strings.
    for key in (b'PNAM', b'MATS'):
        sec[key] = bytes(sec[key])
    return head, order, sec


@njit
def sight(start, finish, bins, offsets, boxes, heights, polys, ends):
    """Segment against extruded footprints, including taller houses behind low roofs."""
    x, y, z = start
    dx, dy, dz = finish - start
    steps = int(max(abs(dx), abs(dz))/4000)+1
    last = -1
    for k in range(steps+1):
        bx = int((x+dx*k/steps)//8192)
        bz = int((z+dz*k/steps)//8192)
        for i in range(max(0, bx-1), min(64, bx+2)):
            for j in range(max(0, bz-1), min(64, bz+2)):
                cell = i*64+j
                if last >= 0 and abs(i-last//64) <= 1 and abs(j-last%64) <= 1:
                    continue
                for l in range(offsets[cell], offsets[cell+1]):
                    p = bins[l]
                    lo, hi = heights[p]
                    if hi < min(y,y+dy) or lo > max(y,y+dy):
                        continue
                    x0,z0,x1,z1 = boxes[p]
                    if x0 > max(x,x+dx) or z0 > max(z,z+dz) or x1 < min(x,x+dx) or z1 < min(z,z+dz):
                        continue
                    b = ends[p+1]-1
                    for a in range(ends[p], ends[p+1]):
                        ex, ez = polys[b,0]-polys[a,0], polys[b,1]-polys[a,1]
                        b = a
                        det = dx*ez - dz*ex
                        if abs(det) < 1e-7:
                            continue
                        qx, qz = polys[a,0]-x, polys[a,1]-z
                        t = (qx*ez-qz*ex)/det
                        if 0 < t < .9999 and lo <= y+dy*t <= hi and 0 <= (qx*dz-qz*dx)/det <= 1:
                            return False
        last = bx*64+bz
    return True



@njit
def unmasked(tris, target, eye):
    # Sight within the building's own mesh (backing plates, fly tower,
    # landings of the flats). Collisions alone omit the upper storeys.
    ray = eye-target
    for tri in tris:
        if (max(tri[0,1],tri[1,1],tri[2,1]) < min(target[1],eye[1]) or
                min(tri[0,1],tri[1,1],tri[2,1]) > max(target[1],eye[1])):
            continue
        ex,ey,ez = tri[1,0]-tri[0,0],tri[1,1]-tri[0,1],tri[1,2]-tri[0,2]
        fx,fy,fz = tri[2,0]-tri[0,0],tri[2,1]-tri[0,1],tri[2,2]-tri[0,2]
        px,py,pz = ray[1]*fz-ray[2]*fy,ray[2]*fx-ray[0]*fz,ray[0]*fy-ray[1]*fx
        det = ex*px+ey*py+ez*pz
        if abs(det) < 1.e-6:
            continue
        ax,ay,az = target[0]-tri[0,0],target[1]-tri[0,1],target[2]-tri[0,2]
        u = (ax*px+ay*py+az*pz)/det
        if not 0 <= u <= 1:
            continue
        qx,qy,qz = ay*ez-az*ey,az*ex-ax*ez,ax*ey-ay*ex
        v = (ray[0]*qx+ray[1]*qy+ray[2]*qz)/det
        if 0<=v<=1-u and .00004<(fx*qx+fy*qy+fz*qz)/det<.999:
            return False
    return True


@njit
def observe(targets, eyes, tris, bins, offsets, boxes, heights, polys, ends):
    seen = np.full(len(targets), -1)
    for k in range(len(targets)):
        for j in range(len(eyes)):
            if sight(targets[k], eyes[j], bins, offsets, boxes, heights, polys, ends) and unmasked(tris,targets[k],eyes[j]):
                seen[k] = j
                break
    return seen


class Streets:
    def __init__(self, world):
        self.world = world
        cells = [world.pr_grid.get(divmod(c,64), []) for c in range(4096)]
        self.args = (np.array([i for cell in cells for i in cell], int),
                     np.cumsum([0]+list(map(len,cells))), world.pr_bb,
                     np.column_stack((world.pr_lo,world.pr_hi)), np.vstack(world.pr_polys),
                     np.cumsum([0]+list(map(len,world.pr_polys))))
        self.eye = np.column_stack((world.view_pts[:,0], world.view_eye, world.view_pts[:,1]))

    def scan(self, wall):
        world = self.world
        ids = np.asarray(world.vp_tree.query_ball_point(wall.mid, 135*M+wall.w/2), int)
        delta = world.view_pts[ids]-wall.mid
        dist = np.linalg.norm(delta,axis=1)
        front = delta@wall.n
        good = np.flatnonzero((front > .075*dist+35) & (dist > 250))
        if not len(good):
            return False
        score = (front[good]/dist[good]) / (1+((dist[good]-wall.w)/max(wall.w,wall.h))**2)
        ids = ids[good[np.argsort(-score)]]
        targets = []
        for f in (.5,.24,.76,.055,.945):
            p = wall.a + wall.d*f*wall.w + wall.n*12
            for fraction in (.48,.16,.81,.965):
                y = wall.y + wall.h*fraction
                if y > wall.ground and not world.point_inside_prism(p,y-2,y+2):
                    targets.append([p[0],y,p[1]])
        if not targets:
            return False
        tris = getattr(wall,'occluders',np.empty((0,3,3)))
        if len(tris):
            ids = ids[::max(1,len(ids)//80)]
        obs = observe(np.asarray(targets), self.eye[ids], tris, *self.args)
        mask = obs >= 0
        if not mask.any():
            return False
        wall.samples = np.array(targets)[mask]
        wall.view = world.view_pts[ids[obs[mask].min()]]
        wall.visible = int(mask.sum())
        return True


class Wall:
    def __init__(self, origin, along, width, height, material, tint, source, seed):
        self.o = np.array(origin,float)
        self.a, self.y = self.o[[0,2]], self.o[1]
        self.d = np.array(along,float)
        self.n = self.d[::-1]*[1,-1]
        self.w, self.h = float(width), float(height)
        self.mid = self.a + self.d*self.w*.5
        self.mat, self.tint, self.source = material, int(tint), source
        self.seed = mix32(int(seed) ^ round(self.mid[0]*11 + self.mid[1]*3))
        self.ids, self.gables, self.detail, self.occupied = [], [], [], []
        self.pipes, self.sills, self.exclusions = [], [], []
        self.owner, self.front, self.style = 0xffffffff, material, ''
        self.area = width*height/M**2
        self.near = []
        self.story = []
        self.observed = False

    def note(self, name):
        if name not in self.story:
            self.story.append(name)

    def here(self, u, v, r=.25):
        return math.hypot(*(self.mid/S - [u,v])) < r

    def local(self, p):
        delta = p[..., [0,2]]-self.a
        return delta@self.d, p[...,1]-self.y, delta@self.n

    def point(self,x,y,z):
        a,b = self.a+self.d*x+self.n*z
        return (a,self.y+y,b)


class Town:
    def __init__(self, old):
        self.head,self.order,s = read(old/'city.trc')
        self.s = s
        self.names = s[b'MATS'].decode().split('\0')
        self.mat = {name:k for k,name in enumerate(self.names)}
        self.f = f = np.frombuffer(s[b'FACD'],g.FACADE).copy()
        self.grid = np.frombuffer(s[b'GRID'],'<u2')
        self.m = np.frombuffer(s[b'MESH'],g.MESH).copy()
        self.v = np.frombuffer(s[b'VERT'],g.VERTEX)
        self.ix = np.frombuffer(s[b'INDX'],'<u4')
        self.ch = np.frombuffer(s[b'CHNK'],g.CHNK).copy()
        self.world = g.WorldQuery(self.head,s,f,self.grid,self.mat)
        self.streets = Streets(self.world)
        self.bank, self.grips = defaultdict(list), []
        self.edits = {}
        self.marked = {}
        self.lights = {2:set(),3:set()}
        self.walls = []
        self.a = f['o'][:,[0,2]].astype(float)
        self.d = f['along'].astype(float)
        self.w,self.h = f['cell'].astype(float).T*[f['cols'],f['rows']]
        self.y = f['o'][:,1].astype(float)
        self.mid = self.a+self.d*self.w[:,None]*.5
        self.plain = self.grid[f['grid']] == g.PLAIN
        self.tree = cKDTree(self.mid)
        self.by_seed = defaultdict(list)
        for i,seed in enumerate(f['seed']):
            self.by_seed[int(seed)].append(i)
        pr = np.frombuffer(s[b'PRSM'],g.PRISM)
        self.pr_id = np.flatnonzero((pr['high']-pr['low']>450)&(pr['count']>=3))

    def cells(self, i):
        f = self.f[i]
        return self.grid[int(f['grid']):][:int(f['cols'])*int(f['rows'])]

    def house(self, wall, i):
        # Follow the original house seed to the adjoining windowed return.
        candidates = [j for j in self.by_seed[int(self.f[i]['seed'])] if not self.plain[j]
                      and np.linalg.norm(self.mid[j]-wall.mid) < 42*M]
        if candidates:
            j = max(candidates,key=lambda j:self.w[j]*self.h[j])
            wall.front = self.names[self.f[j]['mats'][0]]
            modules = {facade.NAMES[k] for j in candidates for k in self.cells(j) if k!=g.PLAIN}
            wall.style = next((name for name in ('timber','mill','panel','stone','sash','house')
                               if any(m.startswith(name) for m in modules)), 'other')
        world = self.world
        for depth in (20,180,400):
            p = wall.mid - wall.n*depth
            owners = []
            for k in world.pr_grid.get(tuple((p//8192).astype(int)),()):
                q = world.pr_polys[k]-p
                r = np.roll(q,1,axis=0)
                if np.count_nonzero(((q[:,1]>0)!=(r[:,1]>0)) &
                        (q[:,0]-q[:,1]*(r[:,0]-q[:,0])/(r[:,1]-q[:,1]+1e-16)>0))%2:
                    owners.append(k)
            if owners:
                k = min(owners,key=lambda k:abs(world.pr_hi[k]-wall.y-wall.h))
                wall.owner = int(self.pr_id[k])
                break

    def facades(self):
        taken = set()
        for i in np.argsort(-self.h):
            if i in taken or self.h[i] < 400 or self.w[i]*self.h[i] < 17*M*M:
                continue
            mods = {facade.NAMES[k] for k in self.cells(i) if k != g.PLAIN}
            if mods - {'timber_blank','house_blank','house_pipe','stone_blank','mill_blank','panel_blank'}:
                continue
            group = [i]
            lo, hi = self.y[i], self.y[i]+self.h[i]
            if not mods:
                for j in self.tree.query_ball_point(self.mid[i],28):
                    if j==i or j in taken or not self.plain[j] or abs(self.w[j]-self.w[i])>30 or self.d[i]@self.d[j]<.9999:
                        continue
                    if min(abs(self.y[j]-hi),abs(self.y[j]+self.h[j]-lo))<35:
                        group.append(j)
                        lo,hi = min(lo,self.y[j]),max(hi,self.y[j]+self.h[j])
            taken.update(group)
            f = self.f[i]
            o = f['o'].astype(float)
            o[1] = lo
            wall = Wall(o,self.d[i],self.w[i],hi-lo,self.names[f['mats'][0]],f['wall'],
                        'FACD' if not mods else '+'.join(sorted(mods)), f['seed'])
            wall.ids = group
            wall.main = i
            self.house(wall,i)
            self.walls.append(wall)

    def centre(self,ci):
        return np.array([(ci//16+.5)*32768,self.head[5],(ci%16+.5)*32768])

    def tris(self,index,lod=0):
        m = self.m[index]
        a,n = int(m['first'][lod]),int(m['count'][lod])
        return self.ix[a:a+n].reshape(-1,3)+int(m['base'])

    def chunks(self):
        """Match peaks, lower skirtings, ironwork, openings and prior art in wall coordinates."""
        tree = cKDTree([r.mid for r in self.walls])
        materials = [self.mat[k] for k in MASONRY]
        for ci,ch in enumerate(self.ch):
            ix = self.tris(ch['mesh'])
            centre = self.centre(ci)
            v = self.v[ix[:,0]]
            tags = v['uv'][:,1]
            decals = np.isin(v['m'],[self.mat['street_marks_'+str(k)] for k in range(2,5)]+[self.mat['gables_marks']])
            take = (tags==1) | decals | ((v['n'][:,1]==0) & np.isin(v['m'], materials))
            ix = ix[take]
            if not len(ix):
                continue
            v,decals = v[take],decals[take]
            p = self.v['p'][ix].astype(float)*self.m[ch['mesh']]['scale']+centre
            t = cKDTree(p.mean(1)[:,[0,2]])
            for j in tree.query_ball_point(centre[[0,2]],45000):
                r = self.walls[j]
                ids = np.asarray(t.query_ball_point(r.mid,r.w*.5+250),int)
                if not len(ids):
                    continue
                x,y,z = r.local(p[ids])
                ok = ((x.min(1)>-90)&(x.max(1)<r.w+90)&(z.min(1)>-40)&(z.max(1)<210)&(y.max(1)>-230))
                for k in np.flatnonzero(ok):
                    l = ids[k]
                    m = self.names[v['m'][l]]
                    x0,x1 = min(x[k]),max(x[k])
                    y0,y1 = min(y[k]),max(y[k])
                    depth = max(z[k])
                    if decals[l] and 0 < depth < 40 and y0<r.h and y1>0 and (v['n'][l,[0,2]]@r.n>110):
                        uv = (self.v['uv'][ix[l]].astype(float)/65535-.5)*16
                        u,b = uv.mean(0)*1024
                        b = 1024-b
                        if m == 'street_marks_2':
                            name = 'scar' if min(u,b)>512 else 'mural'
                        elif m == 'street_marks_3':
                            name = ('sealed' if u<682 else 'bath') if b<512 else ('stair' if u<290 else 'bills' if b>768 else 'mend')
                        elif m == 'street_marks_4':
                            name = 'soot' if b<340 else 'damp' if b<680 else 'chalk'
                        else:
                            name = [['ties']*4,['airbrick','airbrick','flue','tap'],['cable','dish','alarm','bills'],['bath','stair','alarm','dish']][int(b//256)][int(u//256)]
                        if name in ('stair','bath'):
                            self.lights[2 if m=='street_marks_3' else 3].update(ix[l])
                        r.note(name)
                        r.occupied.append((x0,y0,x1,y1,name))
                    elif v['uv'][l,1]==1:
                        if y1 < 390 and 15 < depth < 28 and x1-x0>220:
                            r.note('plinth')
                        if m=='metal' and 43<depth<88 and y1-y0>700 and x1-x0<60 and y0<r.h:
                            r.pipes.append(((x0+x1)*.5,y0,y1,depth))
                            r.note('stack' if depth>64 else 'downpipe')
                        if m=='sandstone' and 22<depth<60 and x1-x0>230 and y0>450 and y1-y0<110:
                            r.sills.append((x0,x1,y1,depth))
                        if m in MASONRY and depth>78 and y1-y0>920 and x1-x0>300 and y0<r.h:
                            r.note('breast')
                            r.occupied.append((x0,y0,x1,y1,'breast'))
                            if m==r.mat:
                                r.detail.extend(ix[l])
                        if m=='lamp' and y0>400:
                            r.note('lamp')
                    elif (m in MASONRY and abs(z[k]).max()<34 and y0>=r.h-190 and y1>r.h+25
                          and y0<r.h+700 and x1-x0>300 and v['n'][l,[0,2]]@r.n>110):
                        r.gables.extend(ix[l])
                        r.area += abs((x[k,1]-x[k,0])*(y[k,2]-y[k,0])-(x[k,2]-x[k,0])*(y[k,1]-y[k,0]))/(2*M*M)
        for r in self.walls:
            f = self.f[r.main]
            if int(f['frame'])>>16 == 0xface:
                r.note('sign' if int(f['frame'])&63 else 'ivy')
            if int(f['paint'])>>28==11 and (int(f['paint'])>>8)&255 and not set(r.story)&{'dish','alarm','vent','airbrick','flue','cable'}:
                r.note('bracket')
            if int(f['trim'])>>28==10 and (int(f['trim'])>>22)&3==2:
                r.note('breast')

    def landmarks(self):
        """Coplanar connected masonry faces outside the regular street grids."""
        import shapely as sh
        world = self.world
        kinds = [self.mat[k] for k in MASONRY]
        cache = {}
        for j in np.flatnonzero((world.th_hi-world.th_lo>2*M)&(world.th_r>2*M)):
            t = world.th[j]
            mi = int(t['mesh'])
            # Exclude the piers of bridges, moving port cranes, the submerged
            # wreck and balcony fins. These are not buildings' flank walls.
            if world.th_names[j].startswith(('viaduct.','gantry','nod_drowned','ocean_skirt')):
                continue
            if mi not in cache:
                ids = self.tris(mi)
                pts = self.v['p'][ids].astype(float)*self.m[mi]['scale']
                v = self.v[ids[:,0]]
                normals = v['n'].astype(float)
                keep = (normals[:,1]==0)&np.isin(v['m'],kinds)
                found = cache[mi] = []
                if not keep.any():
                    continue
                area = np.linalg.norm(np.cross(pts[:,1]-pts[:,0],pts[:,2]-pts[:,0]),axis=1)*.5/M**2
                groups = defaultdict(list)
                for l in np.flatnonzero(keep&(area>.01)):
                    x,z = normals[l,[0,2]]
                    groups[x,z,round((pts[l,0]@normals[l])/127/6)].append(l)
                for (x,z,_),ls in groups.items():
                    if sum(area[ls])<30:
                        continue
                    normal = np.array([x,0,z])/math.hypot(x,z)
                    tangent = np.array([z,0,-x])/math.hypot(x,z)
                    a,b = pts[ls]@tangent,pts[ls,:,1]
                    polygons = sh.polygons(np.stack((a,b),axis=2))
                    depth = float(pts[ls[0],0]@normal)
                    for poly in sh.get_parts(sh.union_all(polygons,grid_size=2)):
                        if poly.area<30*M*M:
                            continue
                        x0,y0,x1,y1 = poly.bounds
                        # A pierced wall, glazing over a backing plate, lettering or a shutter.
                        if poly.area < .91*(x1-x0)*(y1-y0):
                            continue
                        centre = pts.mean(1)
                        u = centre@tangent
                        dep = centre@normal-depth
                        inside = (u>x0+45)&(u<x1-45)&(centre[:,1]>y0+60)&(centre[:,1]<y1-35)&(dep>-250)&(dep<310)
                        if np.any(inside & np.isin(v['m'],[self.mat[k] for k in ('glass','shop','sign','poster')])):
                            continue
                        members = np.asarray(ls)[inside[ls]]
                        if not len(members):
                            continue
                        large = members[area[members].argmax()]
                        mat = self.names[v['m'][large]]
                        packed = int(v['uv'][large,0])
                        tint = rgb((packed>>11)*255//31,(packed>>5&63)*255//63,(packed&31)*255//31) if v['uv'][large,1]==0 else None
                        pt = tangent*x0 + [0,y0,0] + normal*depth
                        found.append((pt,tangent,x1-x0,y1-y0,mat,tint,poly.area,ids[members],normal))
            ang = int(t['yaw'])*math.pi/32768
            c,s = math.cos(ang),math.sin(ang)
            R = np.array([[c,0,s],[0,1,0],[s,0,-c]])
            scale = float(t['scale'])/4096
            if not cache[mi]:
                continue
            tris = self.v['p'][self.tris(mi)].astype(float)*self.m[mi]['scale']@R*scale+t['p']
            for pt,tangent,w,h,mat,tint,area,indices,normal in cache[mi]:
                if area*scale**2 <= 35*M*M or (w<2*M and world.th_names[j].startswith('larch_')):
                    continue
                # The solid boxes making the station stairs, cornices,
                # crossing piers and neon cinema fin are not wall planes.
                name = world.th_names[j]
                if h*scale<1.85*M or (name.startswith('station.') and mat=='granite'):
                    continue
                if name.startswith('minster.') and w*scale<2.3*M:
                    continue
                if name.startswith('cinema.') and mat=='faience' and h*scale>24*M:
                    continue
                # The garage court's six relief doors stand just ahead of
                # the stock brick backing, with a strip of exposed lintel.
                if world.th_names[j]=='greens_garage_row' and normal[2]>.9:
                    continue
                col = int(t['tint']) if tint is None else tint
                r = Wall(pt@R*scale+t['p'],(tangent@R)[[0,2]],w*scale,h*scale,mat,col,world.th_names[j],t['seed'])
                r.area = area*scale**2/M**2
                r.mesh,r.indices,r.normal,r.prop = mi,indices,normal,j
                r.style = 'landmark'
                r.occluders = tris
                self.walls.append(r)

    def survey(self):
        self.facades()
        self.chunks()
        self.landmarks()
        print('Candidate planes',len(self.walls),flush=True)
        seen = []
        for wall in self.walls:
            wall.ground = float(self.world.at(wall.mid+wall.n*46)[0])
            if wall.area<=35 or not self.streets.scan(wall):
                continue
            if wall.source in ('mill_blank','house_pipe'):
                wall.note('pipe bays')
            wall.observed = True
            wall.before = list(wall.story)
            wall.blank = not set(wall.story)&{'stair','bath','sign','bills','mural'}
            seen.append(wall)
        self.seen = sorted(seen,key=lambda w:tuple(w.mid))
        print('Street visible',len(seen),'blank',sum(r.blank for r in seen),flush=True)
        print('Landmarks',Counter(r.source.split('.')[0] for r in seen if not r.ids))
        print('Kinds',Counter(r.style for r in seen))
        print('Existing',Counter(k for r in seen for k in r.story))


MASONRY = set('brick_red brick_dark brick_stock brick_orange brick_brown brick_blue stucco render_grey pebbledash limestone sandstone granite rustic faience concrete corrugated panel'.split())



RENDER = {'stucco','pebbledash','render_grey'}
STONE = {'limestone','granite','sandstone','rustic'}
RED = ['brick_red','brick_brown','brick_orange']
STOCK = ['brick_stock','brick_dark','brick_brown']
LIME = {
    'chalk': ('stucco',(248,251,252)),
    'shell': ('stucco',(239,230,219)),
    'rose': ('stucco',(249,192,179)),
    'fog': ('render_grey',(226,230,233)),
    'pebble': ('pebbledash',(231,228,213)),
    'sage': ('render_grey',(199,221,209)),
    'ochre': ('stucco',(219,191,146)),
}


def colour(c):
    return tuple((int(c)>>shift)&255 for shift in (0,8,16))


def ochre(material,tint):
    # Warm sandy render, as distinct from neutral cream, blush and cool grey.
    red,green,blue = colour(tint)
    return material in RENDER and red-blue>=26 and green-blue>=13 and red-green<=green-blue+10


def finishes(t):
    # Count joint centres in the actual m11d tiles. The 1024px stock image
    # has 34-35px bed spacing, the brown stretchers 85-86px horizontal pitch.
    # Set the same repeat on fronts and flanks, in metres including mortar.
    table = np.frombuffer(t.s[b'MTAB'],'<f4').reshape(-1,8).copy()
    for key,n,h in [('brick_red',13,32),('brick_stock',11,30),('brick_brown',12,40),
                    ('brick_dark',6,16),('brick_orange',8,24),('brick_blue',8,24)]:
        table[t.mat[key],1:3] = 1/(n*.225*M),-n*.225/(h*.075)
    t.s[b'MTAB'] = table.tobytes()
    accepted = []
    repeated = {}
    for r in t.seen:
        r.finish,r.col = r.mat,r.tint
        r.ochre = ochre(r.mat,r.tint)
        r.near = [q for q in t.seen if q is not r and math.hypot(*(q.mid-r.mid))<=60*M]
    for r in sorted(t.seen,key=lambda w:(not w.here(185.81,299.83),-w.visible,-w.area)):
        rng = Random(r.seed)
        if not r.ids:
            key = (r.mesh,int(r.indices.min()))
            if key in repeated:
                r.col = repeated[key]
                continue
            # Keep the firing of the main plane. Do not wash over trim or piers.
            base = colour(r.tint)
            if r.ochre:
                base = LIME['shell'][1]
            for amount in [0]+[12]*48+[22]*128:
                new = rgb(*(max(1,min(255,k+rng.randint(-amount,amount))) for k in base))
                code = tint565(new)
                col = rgb((code>>11)*255//31,(code>>5&63)*255//63,(code&31)*255//31)
                if ochre(r.mat,col) or any((w.finish,tint565(w.col))==(r.mat,code) for w in r.near):
                    continue
                r.col = col
                break
            repeated[key] = r.col
            continue
        if t.world.lock.intersection(r.ids):
            continue
        f = r.front
        used = {q.wash for q in r.near if hasattr(q,'wash')}
        options = []
        if r.source=='mill_blank':
            options = [r.mat]
        elif r.source=='timber_blank':
            options = ['shell']
        elif r.here(185.81,299.83):
            options = ['brick_red']
        elif r.here(225.12,301.85):
            options = ['brick_brown']
        elif r.here(221.67,324.04):
            options = ['chalk']
        elif r.here(261.24,70.30):
            options = ['brick_stock']
        elif r.here(189.63,351.33):
            options = ['rose']
        elif r.here(225.80,348.27):
            options = ['rustic']
        elif r.here(221.42,345.97):
            options = ['sage']
        elif r.style == 'timber':
            options = ['brick_red','brick_brown','brick_stock']
        elif f in STONE:
            options = ['rustic']
        elif f.startswith('brick_'):
            options = [f, rng.choice(RED if f in RED else STOCK)]
        elif f in ('corrugated','panel','concrete') or r.style == 'panel':
            options = [f if f in ('panel','corrugated') else 'concrete']
        else:
            options = list(LIME)
            rng.shuffle(options)
            if 'ochre' in used or not r.ochre or len(accepted)>=sum(w.blank for w in t.seen)//6:
                options.remove('ochre')
            options.append('brick_stock')
        key = next((k for k in options if k not in used),options[0])
        r.wash = key
        if key=='ochre':
            accepted.append(r)
        if key in LIME:
            r.finish,base = LIME[key]
        else:
            r.finish = key
            base = rng.choice([(252,246,237),(238,237,231),(250,249,247),(246,239,227),(240,231,221)])
        if r.here(185.81,299.83):
            base = (232,218,209)
        if r.here(261.24,70.30):
            base = (201,211,223)
        if r.here(225.80,348.27):
            base = (255,244,227)
        # Guard against a repeat even after conversion to chunk RGB565.
        while True:
            r.col = rgb(*(min(255,max(1,c+rng.randrange(-8,9))) for c in base))
            if key!='ochre' and ochre(r.finish,r.col):
                continue
            if not any((q.finish,tint565(q.col))==(r.finish,tint565(r.col)) for q in r.near):
                break
        for i in r.ids:
            t.f['mats'][i,0] = t.mat[r.finish]
            t.f['wall'][i] = r.col
        for gv in r.gables+r.detail:
            t.edits[gv] = (r.finish,r.col)

    # The return on the right of 03 is a door and an arched sash. Keep the
    # entire bay and the room addresses intact. Carry the wash round its corner.
    for i in t.tree.query_ball_point(np.array([219.20,305.49])*S,180):
        if t.names[t.f['mats'][i,0]]=='stucco' and t.d[i,1]>.9:
            t.f['wall'][i] = rgb(219,227,226)



TRACES = ['lime repair','tar seam','flue shadow','leaking gutter','joist pockets','old paint',
          'settlement crack','tide mark','rust tears','salt crust','lean-to scar','lost arch','toothed patch']


def histories(t):
    """Reserve sets, not just random seeds. Existing stories take priority."""
    used = set()
    repeated = {}
    for r in sorted(t.seen,key=lambda r:(r.source!='greens_garage_row',bool(r.ids),-len(r.story),r.seed)):
        r.mask = 0
        prev = frozenset(r.story)
        rng = Random(r.seed)
        if not r.ids:
            # Repeated instances share a mesh. They must also share its mask.
            key = (r.mesh,int(r.indices.min()))
            if r.source=='greens_garage_row':
                r.mask = (1<<3)|(1<<7)
                for k in (3,7):
                    r.note(TRACES[k])
                used.add(frozenset(r.story))
                continue
            if key in repeated:
                r.mask = repeated[key]
                r.story.extend(v for j,v in enumerate(TRACES) if r.mask & (1<<j))
                continue
        if r.ids and int(t.f['frame'][r.main])>>16==0xface:
            # One half of the frame code is unused: ivy occupies bits 6..13,
            # old advertisements occupy 0..5. Keep the other drawing intact.
            if len(prev)<2 or prev in used:
                choices = list(range(1,64))
                rng.shuffle(choices)
                choices.sort(key=lambda q:bin(q).count('1'))
                for code in choices:
                    ks = [k for i,k in enumerate((0,3,6,7,8,9)) if code&(1<<i)]
                    new = prev.union(TRACES[k] for k in ks)
                    if new in used or len(new)>5:
                        continue
                    f = t.f[r.main]
                    shift = 0 if 'ivy' in prev else 8
                    f['frame'] = (int(f['frame'])&~(63<<shift)) | (code<<shift) | 32768
                    for k in ks:
                        r.note(TRACES[k])
                    break
            used.add(frozenset(r.story))
            continue
        # A decal already telling the story keeps the field around it.
        rich = bool(prev & {'breast','sealed','bills','bath','stair','scar','mural','infill','casement','flashing'})
        if len(prev)<2 or prev in used:
            options = list(range(13 if r.ids else 8))
            if not r.finish.startswith('brick'):
                options = [i for i in options if i!=12]
            if rich:
                options = [0,6,7,8,9]
            if r.source=='mill_blank':
                options = [0,3,5,6,7,8,9,10]
            # Try physically sparse combinations first. The marks are
            # independent and attached to the same per-wall coordinate frame.
            from itertools import combinations
            for n in range(max(1,2-len(prev)),6-len(prev)):
                choices = list(combinations(options,n))
                rng.shuffle(choices)
                for group in choices:
                    if len(set(group)&{1,2,4,10,11})>1 and r.ids:
                        continue
                    if prev.union(TRACES[k] for k in group) not in used:
                        r.mask = sum(1<<k for k in group)
                        break
                if r.mask:
                    break
        if r.ids and r.mask:
            f = t.f[r.main]
            f['frame'] = 0xfac02000 | (int(bool(r.gables) or (int(f['frame'])==0xfac04000))<<14) | r.mask
        if not r.ids:
            repeated[key] = r.mask
        for k,name in enumerate(TRACES):
            if r.mask & (1<<k):
                r.note(name)
        used.add(frozenset(r.story))
    print('Distinct sets',len(used))


def mark_landmark(t,r):
    """On the plane and its piers, both LODs. Do not recolour the inside.
    Store 8 history bits and 2x2 normalized position bits next to the 565 paint.
    Large faces interpolate these continuously. Metric bricks use local metres.
    """
    th = t.world.th[r.prop]
    theta = int(th['yaw'])*math.pi/32768
    c,s = math.cos(theta),math.sin(theta)
    frame = np.array([[c,0,s],[0,1,0],[s,0,-c]])
    scale = t.m[r.mesh]['scale']*int(th['scale'])/4096
    for lod in range(3):
        ids = t.tris(r.mesh,lod)
        v = t.v[ids[:,0]]
        ids = ids[(v['n']@r.normal>124)&(v['m']==t.mat[r.mat])]
        if not len(ids):
            continue
        xyz = t.v['p'][ids].astype(float)*scale@frame+th['p']
        x,y,z = r.local(xyz.mean(1))
        select = (x>-24)&(x<r.w+24)&(y>-24)&(y<r.h+24)&(z>-30)&(z<105)
        # The signed byte normal can miss the end of a very long face
        # by several centimetres. At full resolution include the actual
        # connected faces used for the survey, not just their refit plane.
        if lod==0:
            select |= np.isin(ids[:,0],r.indices[:,0])
        x,y,z = r.local(xyz[select])
        u = np.rint(np.clip(x/r.w,0,1)*3).astype(int)
        v = np.rint(np.clip(y/r.h,0,1)*3).astype(int)
        code = (0xd000|r.mask)+(u<<8)+(v<<10)
        corners = ids[select].ravel()
        # At a bevel, a triangle can borrow a vertex from the next face.
        # That vertex carries its neighbour's normal and that wall owns it.
        own = (t.v['n'][corners]@r.normal>124)&(t.v['m'][corners]==t.mat[r.mat])
        corners = corners[own]
        t.marked.update(zip(corners,code.ravel()[own]))
        for i in corners:
            # A surface with no per-face paint uses the kit's default UV
            # sentinel instead of RGB565. Pack its tint before tagging it.
            if t.v['uv'][i,1]!=0 or int(t.v['uv'][i,0])==tint565(r.tint):
                t.edits[i] = (r.mat,r.col)
    # Shared lock-ups are the only stock surfaces with this reserved mask.
    # The vertex program varies the firing per court after unpacking the kit.
    if r.source=='greens_garage_row':
        assert r.mask==136 and r.mat=='brick_stock'
        red,green,blue = colour(r.col)
        shift = int(th['p'][2]/1024)%4
        r.col = rgb(min(255,red+shift*4),green,max(0,blue-shift*3))



class Repairs:
    def __init__(self,t,r):
        self.t,self.r = t,r
        self.b = WallBuilder(t.bank,r.o,r.d,t.mat)
        self.rng = Random(mix32(r.seed))
        self.stone = rgb(*self.rng.choice([(191,183,168),(218,210,198),(193,185,171),(207,202,193)]))
        self.iron = rgb(*self.rng.choice([(64,60,55),(57,57,56),(65,72,69),(51,48,45)]))
        self.base = float(t.world.at(r.mid+r.n*48)[0]-r.y)
        self.boxes = t.world.obstacles_on_wall(r.a,r.d,r.n,r.w,r.y,r.h)+list(r.occupied)
        for x,y0,y1,z in r.pipes:
            self.boxes.append((x-65,y0,x+65,y1,'stack'))
        self.f = t.f[r.main] if r.ids else None

    def clear(self,x,y,w,h,depth=75,reach=400):
        r = self.r
        rect = x-w/2,y-h/2,x+w/2,y+h/2
        if rect[0]<30 or rect[2]>r.w-30 or rect[1]<0 or rect[3]>r.h-20:
            return False
        if not self.t.world.rect_clear(self.boxes,r.a,r.d,r.n,r.y,*rect,depth,reach):
            return False
        self.boxes.append((*rect,'repair'))
        return True

    def positions(self):
        r = self.r
        # Prefer the portion of a party wall that actually cleared a street ray.
        xx,yy,_ = r.local(r.samples)
        order = list(zip(xx,yy))
        self.rng.shuffle(order)
        for x,y in order:
            yield x,y

    def pipe(self,at=None):
        r = self.r
        if r.pipes or abs(self.base)>340:
            return False
        xs = [self.rng.uniform(155,380),r.w-self.rng.uniform(155,380)]
        self.rng.shuffle(xs)
        for x in ([at] if at is not None else xs+[r.w*.31,r.w*.78]):
            bottom = float(self.t.world.at(r.a+r.d*x+r.n*45)[0]-r.y)
            lo,hi = max(20,bottom+40),r.h-45
            if hi-lo<1000 or not self.clear(x,(lo+hi)/2,155,hi-lo,110,420):
                continue
            g.add_downpipe(self.b,x,bottom,r.h,self.rng)
            r.pipes.append((x,bottom+70,r.h-95,60))
            if self.f is not None:
                self.f['paint'] = g.merge_paint(self.f['paint'],pipe_u_frac=x/r.w)
            r.note('hopper')
            return True
        return False

    def vent(self):
        r,b = self.r,self.b
        tall = self.rng.random()<.35
        for x,y in self.positions():
            cy = min(r.h-200,max(420,y if tall else 400+self.rng.uniform(0,550)))
            if not self.clear(x,cy,292,210):
                continue
            b.block(x-115,cy-70,x+115,cy+70,14,'metal',self.iron)
            for i in range(-2,3):
                h = cy+i*24
                b.quad([(x-104,h-7,30),(x+104,h-7,30),(x+104,h+8,14),(x-104,h+8,14)],
                       'metal',rgb(128,125,116),.88,normal_hint=(0,1,1))
            r.note('louvre')
            return True
        return False

    def ties(self,level=None):
        r,b = self.r,self.b
        count = min(5,max(2,int(r.w/self.rng.uniform(1160,1690))))
        y = level or min(r.h-220, self.rng.choice([1320,1530,2560,2850,3980]))
        if y>r.h-160:
            return False
        a = self.rng.uniform(.105,.25)*r.w
        d = (r.w*.88-a)/(count-1)
        bent = self.rng.random()<.33
        pts = [x for x in a+d*np.arange(count) if self.clear(x,y,245,245)]
        if not pts:
            return False
        for x in pts:
            if bent:
                b.block(x-19,y-96,x+19,y+96,11,'metal',self.iron)
                for k in (-1,1):
                    b.block(x-58,y+70*k-12,x+58,y+70*k+12,13,'metal',self.iron)
            else:
                for k in (-1,1):
                    b.pipe([(x-62,y-79*k),(x+62,y+79*k)],r=13,z=10,tint=self.iron)
            b.block(x-22,y-22,x+22,y+22,21,'metal',self.iron)
            b.block(x-11,y-11,x+11,y+11,32,'metal',rgb(110,89,71))
        r.note(('bar' if bent else 'cross')+' ties')
        return True

    def opening(self,live=False,at=None):
        """Blocked light or a small fitted casement. Glass sits behind both leaves."""
        r,b = self.r,self.b
        half = self.rng.choice((146,163,180)) if live else self.rng.choice((190,220,246))
        height = self.rng.choice((456,520,584)) if live else self.rng.choice((552,618,680))
        tries = [at] if at else [(x,min(r.h-height-205,self.rng.choice([1130,1630,2420,2920]))) for x,_ in self.positions()]
        for x,y in tries:
            if y<580 or not self.clear(x,y+height/2,half*2+178,height+240,85,600):
                continue
            a,c = x-half,x+half
            top = y+height
            if live:
                paint = self.rng.choice([rgb(213,208,185),rgb(79,102,92),rgb(121,122,115)])
                b.block(a-16,y,c+16,top,9,'metal',self.iron)
                b.quad([(a,y,15),(c,y,15),(c,top,15),(a,top,15)],'glass',
                       uv=[(2,2),(3,2),(3,3),(2,3)],normal_hint=(0,0,1))
                for u in [a,c]:
                    b.block(u-17,y,u+17,top,52,'wood',paint)
                for v in [y,top,y+height*.55]:
                    b.block(a+16,v-15,c-16,v+15,48,'wood',paint)
                b.block(x-5,y+12,x+5,top-12,32,'wood',paint)
                r.note('casement')
            else:
                fill = self.rng.choice([k for k in ['brick_brown','brick_red','brick_stock'] if k!=r.finish])
                b.block(a-9,y-4,c+9,top+5,7,'concrete',rgb(109,102,93))
                b.block(a,y,c,top,13,fill,rgb(227,222,212))
                r.note('infill')
            b.block(a-45,top,c+45,top+67,39,'sandstone',self.stone)
            b.block(a-51,y-49,c+51,y,78,'sandstone',self.stone)
            b.block(a-42,y-57,c+42,y-49,66,'sandstone',rgb(152,148,137))
            r.sills += [(a-51,c+51,y,78),(a-45,c+45,top+67,39)]
            if self.f is not None and int(self.f['trim'])>>28!=10:
                self.f['trim'] = g.pack_trim(x/r.w,(y-49)/r.h,half+45,1)
            return True
        return False

    def flashing(self):
        r,b = self.r,self.b
        if any('flashing' in w.story for w in r.near):
            return False
        w = min(r.w*.69,self.rng.uniform(4.2,8.5)*M)
        if w<1000:
            return False
        rise = w*self.rng.uniform(.17,.30)
        h = min(r.h-180-rise,self.rng.uniform(1100,2350))
        if h<890:
            return False
        for x in [r.w*.48,r.w*.64,r.w*.35]:
            if not self.clear(x,h+rise*.5-150,w+120,rise+480):
                continue
            for side in [-1,1]:
                a = x+side*w/2
                chunks = int(w/386)+1
                for k in range(chunks):
                    u,v = k/chunks,(k+1)/chunks
                    x0,x1 = a+(x-a)*u,a+(x-a)*v
                    y0,y1 = h+rise*u,h+rise*v
                    tint = self.rng.choice([rgb(133,134,132),rgb(114,112,107),rgb(128,127,119)])
                    # Weathered mortar in the chase, with only intermittent
                    # folded lead still wedged into the old bed joints.
                    patina = self.rng.uniform(.71,.83)
                    lead = self.rng.random()<.56
                    rem = self.rng.uniform(66,194) if k else 0
                    steps = max(1,int(math.ceil((y1-y0)/40)))
                    for i in range(steps):
                        l = x0+(x1-x0)*i/steps
                        u = x0+(x1-x0)*(i+1)/steps
                        low = y0+(y1-y0)*i/steps
                        up = y0+(y1-y0)*(i+1)/steps
                        high = math.ceil((up+r.y)/32.55)*32.55-r.y
                        b.quad([(l,low-20,7),(u,up-20,7),(u,high,7),(l,high,7)],
                               'concrete',rgb(109,101,91),patina,
                               normal_hint=(0,0,1))
                        if lead:
                            b.quad([(l,low-12,16),(u,up-12,16),(u,high,16),(l,high,16)],
                                   'metal',tint,.68,normal_hint=(0,0,1))
                            b.block(min(l,u),high-8,max(l,u),high,23,'metal',self.iron)
                    if k%2 and rem>87:
                        b.block(x0-28,h-71,x0+28,h+7,12,'brick_dark',rgb(155,144,132))
            r.note('flashing')
            return True
        return False

    def lamp(self):
        for x,y in self.positions():
            cy = min(y,1840)
            if cy>990 and self.clear(x,cy,215,212,215,760):
                g.add_lamp_bracket(self.b,x,cy,self.rng)
                self.r.note('lamp')
                return True
        return False



    def corner(self):
        """Alternating long and short stones. Join the actual return at its angle."""
        r,t,b = self.r,self.t,self.b
        edge = t.a+t.d*t.w[:,None]
        for side in [1,-1]:
            u = 0 if side==1 else r.w
            p = r.a+r.d*u
            cand = []
            for j in t.by_seed[int(self.f['seed'])]:
                if t.plain[j] or abs(t.d[j]@r.d)>.28 or t.h[j]<850:
                    continue
                delta = (edge[j] if side==1 else t.a[j])-p
                if np.linalg.norm(delta)<24 and t.d[j]@r.n*side>.90:
                    cand.append(j)
            if not cand:
                continue
            j = max(cand,key=lambda j:t.h[j])
            high = min(r.h-80,max(t.y[k]+t.h[k] for k in cand)-r.y)
            if high<1700 or any(abs(x-u)<265 for x,*rest in r.pipes):
                continue
            finish = t.names[t.f['mats'][j,1]]
            if finish not in STONE:
                finish = 'sandstone'
            tint = int(t.f['trim'][j])
            local = np.array([t.d[j]@r.d,t.d[j]@r.n])*(-side)
            normal = np.array([-local[1],local[0]])*(-side)
            for k in range(int((high-235)//130.2)):
                y = 235+k*130.2
                a = u+side*(201 if k%2 else 107)
                near = np.array([u-12*side,12])
                far = [u,0]+local*(107 if k%2 else 201)+normal*12
                for v,w in [(near,[a,12]),(near,far)]:
                    b.quad([(v[0],y,v[1]),(w[0],y,w[1]),(w[0],y+125,w[1]),(v[0],y+125,v[1])],
                           finish,tint,.94,normal_hint=(-side,0,1))
                b.quad([(near[0],y+125,12),(a,y+125,12),(a,y+125,-2),(u,y+125,-2)],
                       finish,tint,.91,normal_hint=(0,1,0))
            r.note('return quoins')
            return True
        return False

    def demolished(self):
        """The yard's lost neighbour. Model fragments, including the ends of
        former floor beams. Keep the old bracket on the exposed stone side.
        """
        b,r,rng = self.b,self.r,self.rng
        bracket = ((int(self.f['paint'])>>8)&255)/255.
        left,right = (.28,.973) if bracket<.5 else (.024,.70)
        l,u = r.w*left,r.w*right
        ridge = l+(u-l)*.57
        cx = l+(u-l)*.32
        y0 = max(185,self.base+120)
        y1 = y0+1310
        eaves = y1+1282
        peak = eaves+1530
        # Work in strips. Broken edges follow a long tear, with smaller
        # flakes of distemper remaining on the other side of the crack.
        def plaster(a,c,low,high,colour,dip,loss):
            y = low
            def limits(t):
                wave = math.sin(t*.005+dip)+.42*math.cos(t*.018)
                i = a+max(8,(.8+wave)*loss+rng.uniform(-.21,.4)*loss)
                j = c-max(3,(1.23-wave)*.38*loss+rng.uniform(-.22,.25)*loss)
                return i,j
            i,j = limits(low)
            while y<high:
                top = min(y+rng.uniform(39,100),high)
                k,m = limits(top)
                if min(j-i,m-k)>16:
                    b.quad([(i,y,9),(j,y,9),(m,top,9),(k,top,9)],'stucco',rgb(*colour),
                           .93,normal_hint=(0,0,1))
                    if k-a>130 and rng.random()<.48:
                        b.panel(a+61,y,a+min(k-a-22,114),top,8,'stucco',rgb(*colour),.88)
                i,j,y = k,m,top
        plaster(l,cx+220,y0,y1-55,(214,195,171),.9,185)
        plaster(cx-37,u,y0+12,y1-68,(199,188,164),5,272)
        plaster(l+47,cx+205,y1+71,eaves,(168,179,169),1,490)
        plaster(cx+101,u-1138,y1+75,eaves-11,(189,199,189),4,236)
        plaster(u-1125,u,y1+121,eaves-7,(185,152,141),5,245)
        for t in (y1,eaves+41):
            for x in np.arange(l+115,u-81,205):
                if abs(x-cx)<458 or rng.random()<.36:
                    continue
                h = t+rng.uniform(-11,11)
                b.block(x-26,h-35,x+26,h+33,14,'brick_dark',
                        rng.choice([rgb(126,114,105),rgb(170,161,152),rgb(102,96,93)]),ao=.85)
            for a,c in ((l+230,cx-480),(cx+520,u-1041),(u-978,u-166)):
                if rng.random()>.3:
                    b.block(a,t+55,c,t+80,21,'sandstone',rgb(184,169,147))
        # No complete triangular panel survives. Just the chase in the
        # masonry, the dark underside near the ridge, a few torn slates.
        for start in (l,u):
            def point(f):
                return start+(ridge-start)*f,eaves+106+(peak-eaves-106)*f
            for j in range(19):
                a,y = point(j/19)
                c,t = point((j+1)/19)
                d,e = rng.uniform(27,61),rng.uniform(19,76)
                b.quad([(a,y-d,14),(c,t-e,14),(c,t+42,14),(a,y+42,14)],
                       'concrete',rgb(127,119,107),rng.uniform(.71,.94),normal_hint=(0,0,1))
                if j>1 and rng.random()<.72:
                    torn = rng.uniform(56,min(426,y-eaves-35))
                    b.quad([(a,y-torn,9),(c,t-torn*.9,9),(c,t,9),(a,y,9)],
                           'render_grey',rgb(164,151,137),.86,normal_hint=(0,0,1))
                if rng.random()<.36:
                    b.quad([(a,y-14,23),(c,t-26,23),(c,t+40,23),(a,y+40,23)],
                           'metal',self.iron,.78,normal_hint=(0,0,1))
        r.note('lost roof and joists')
        r.note('two coats of distemper')
        # Two sealed fireplaces. The wider range downstairs reaches the yard.
        b.block(cx-447,min(self.base-60,0),cx+447,y0+14,126,'sandstone',rgb(142,128,109))
        for j,(foot,top) in enumerate([(y0,y1),(y1,eaves)]):
            w = 427-j*84
            a,c = cx-w,cx+w
            b.block(a,foot,c,top,107,'brick_brown',rgb(203,198,186))
            y = foot+37
            w = 256-72*j
            h = y+418-46*j
            b.block(cx-w,y,cx+w,h,122,'brick_dark',rgb(95,89,84))
            b.block(cx-w+31,y,cx+w-31,h-51,131,'brick_red' if j else 'brick_stock',rgb(181,162,153))
            for sign in (-1,1):
                x = cx+sign*(w+23)
                b.block(x-28,y,x+28,h+4,142,'sandstone',rgb(160,150,132))
            b.block(cx-w-74,h,cx+w+74,h+67,148,'limestone',self.stone)
            b.block(cx-w-92,h+67,cx+w+92,h+91,165,'sandstone',self.stone)
            r.sills.append((cx-w-92,cx+w+92,h+91,165))
        top = eaves+1430
        b.slope_shoulder(cx-344,cx+344,cx-175,cx+175,eaves,eaves+338,113,90,'sandstone',self.stone)
        b.block(cx-175,eaves+338,cx+175,top,87,'brick_brown',rgb(202,192,183))
        b.block(cx-195,top,cx+195,top+69,110,'concrete',self.stone)
        r.sills.append((cx-195,cx+195,top+69,110))
        r.note('stacked fireplaces')

    def stage(self):
        # Fly tower, the two service bays before the lower auditorium cuts in.
        # The vertical stock brick ribs are 18 cm proud. Run between them.
        r,b = self.r,self.b
        x = r.w*.242
        u = .53*M
        g.add_downpipe(b,u,0,r.h,self.rng)
        r.pipes.append((u,70,r.h-95,60))
        r.note('hopper')
        a,c = x-369,x+369
        top,base = 1970,589
        b.block(a-20,base-8,c+20,top+27,10,'brick_dark',rgb(141,128,117))
        b.block(a,base,c,top,16,'brick_red',rgb(244,226,208))
        b.block(a-75,base-82,c+75,base,89,'limestone',self.stone)
        b.block(a-85,top,c+85,top+132,58,'limestone',self.stone)
        for k in range(3):
            x0 = x+(k-1)*245
            b.block(x0-99,top-195,x0+99,top-67,25,'metal',self.iron)
            for h in range(5):
                y = top-182+23*h
                b.block(x0-89,y,x0+89,y+9,36,'metal',rgb(146,139,127),z0=22)
        r.sills += [(a-75,c+75,base,89),(a-85,c+85,top+132,58)]
        r.note('sealed scene dock')
        r.note('cast grilles')
        g.add_lamp_bracket(b,x,top+272,self.rng)
        r.note('lamp')

    def apply(self):
        r = self.r
        if not r.ids:
            if r.source.startswith('theatre.') and r.n[1]<-.9:
                self.stage()
            elif r.source=='greens_garage_row':
                # The backs of these lock-ups share the very same kit mesh.
                # Subsequent tenants fitted different hardware in each court.
                if r.mid[0]<38*S:
                    g.add_downpipe(self.b,304,0,r.h,self.rng)
                    r.pipes.append((304,70,r.h-95,60))
                    r.note('hopper')
                elif r.mid[0]<60*S:
                    g.add_lamp_bracket(self.b,r.w*.58,r.h-135,self.rng)
                    r.note('lamp')
                elif r.mid[1]<36*S:
                    x = r.w*.37
                    self.b.block(x-108,646,x+108,756,20,'metal',self.iron)
                    for y in range(655,754,21):
                        self.b.block(x-103,y,x+103,y+9,34,'metal',rgb(154,155,145),z0=18)
                    r.note('cast grille')
            return
        if r.source!='FACD':
            if 'pipe bays' not in r.story:
                r.note('timber frame')
            self.vent()
            return
        if r.here(225.8,348.27):
            self.demolished()
            return
        if r.here(221.42,345.97):
            self.pipe(325)
            self.vent()
            return
        if r.here(221.67,324.04):
            self.ties(1620)
            if not self.opening(True,(r.w*.36,1960)):
                self.opening(True,(r.w*.48,1940))
            return
        if r.here(185.81,299.83) or r.here(225.12,301.85) or r.here(261.24,70.30):
            return
        if set(r.before)&{'breast','ivy','scar','sign','sealed','stair','bath','mural','bills'}:
            return
        if r.finish=='rustic' and self.rng.random()<.55:
            self.corner()
        if not r.pipes and 'plinth' not in r.story and abs(self.base)<205 and r.visible>=12:
            if g.add_plinth(self.b,r.w,r.a,r.d,r.n,r.y,self.t.world.at,r.finish in RENDER,
                            r.finish,r.col,self.rng):
                r.note('plinth')
        options = [self.flashing,self.ties,self.vent,self.pipe,self.opening,lambda:self.opening(True),self.lamp]
        self.rng.shuffle(options)
        target = self.rng.choice([2,3,3,4]) if r.visible>=10 else 2
        for fn in options:
            if len(r.story)>=target:
                break
            if fn.__name__ in ('opening','<lambda>','flashing') and set(r.story)&{'infill','casement','flashing'}:
                continue
            if fn.__name__=='lamp' and 'bracket' in r.story:
                continue
            fn()


def report(t,job):
    def write(name,rows):
        dst = job/name
        tmp = dst.with_suffix('.tmp')
        with tmp.open('w',newline='',encoding='utf8') as fp:
            writer = csv.writer(fp,delimiter='\t',lineterminator='\n')
            writer.writerow('u v base_m normal_e normal_n width_m height_m area_m2 source front style before tint ochre neighbours60 ochre_neighbours60 after new_tint kept added samples eye_u eye_v'.split())
            for r in rows:
                q = [w for w in r.near if w.blank]
                writer.writerow([*(r.mid/S).round(4),round(r.y/M,2),*r.n.round(5),
                                 round(r.w/M,2),round(r.h/M,2),round(r.area,2),r.source,r.front,r.style,
                                 r.mat,'%02x%02x%02x'%colour(r.tint),int(r.ochre),len(q),sum(w.ochre for w in q),
                                 r.finish,'%02x%02x%02x'%colour(r.col),','.join(r.before),
                                 ','.join(k for k in r.story if k not in r.before),r.visible,*(r.view/S).round(4)])
        os.replace(tmp,dst)
    blank = [w for w in t.seen if w.blank]
    write('blank.tsv',blank)
    write('dressed.tsv',[r for r in t.seen if not r.blank])
    for label,group in [('all',blank),('sandy render',[r for r in blank if r.ochre]),
                        ('warm after',[r for r in blank if ochre(r.finish,r.col)])]:
        counts = [sum(w in r.near for w in group) for r in group]
        print(label,len(group),'with neighbour',sum(bool(n) for n in counts),'pairs',sum(counts)//2)
    print('Stories',Counter(k for r in t.seen for k in r.story if k not in r.before))
    print('Depth',Counter(len(r.story) for r in t.seen))


def main(old,new):
    assert old.resolve()!=new.resolve()
    t = Town(old)
    t.survey()
    finishes(t)
    for r in t.seen:
        Repairs(t,r).apply()
        grabs(t,r)
    histories(t)
    for r in t.seen:
        if not r.ids:
            mark_landmark(t,r)
    # Check the actual triangles too. A marked bounding box alone does
    # not guarantee the surface receives its own traces.
    kits = [r for r in t.seen if not r.ids]
    for r in kits:
        ids = np.unique(r.indices)
        ids = ids[(t.v['m'][ids]==t.mat[r.mat])&(t.v['n'][ids]@r.normal>124)]
        if not len(ids) or not all(t.marked.get(i,-1)&255==r.mask for i in ids):
            print('Check surface coverage',r.source,r.mid/S,r.mat,flush=True)
    print('Checked placed walls',len(kits))
    report(t,new.parent)
    save(t,new)


def grabs(t,r):
    """Pick up previously unregistered gables2 fittings as well as the new ones."""
    def grip(a,b,kind,flags):
        delta = np.array(b)-a
        length = np.linalg.norm(delta)
        if length<150:
            return
        count = int(math.ceil(length/4095))
        for i in range(count):
            p,q = a+delta*i/count, a+delta*(i+1)/count
            t.grips.append((p,q,r.n,kind,flags,0 if kind else 65535,r.owner,0))
    # Three facets per stack, one grip down the centre of the exposed face.
    placed = []
    for x,y0,y1,z in sorted(r.pipes,key=lambda p:-p[3]):
        if any(abs(x-q)<48 for q in placed):
            continue
        placed.append(x)
        a,b = r.point(x,y0,z), r.point(x,y1,z)
        grip(a,b,1,24)  # PIPE, WET | SOUND
    ledges = []
    for x0,x1,y,z in sorted(r.sills,key=lambda p:(-p[2],-p[3])):
        if x1-x0<205 or any(abs(y-yy)<85 and abs(x0-x)<40 for x,yy in ledges):
            continue
        ledges.append((x0,y))
        grip(r.point(x0,y,z),r.point(x1,y,z),0,2)  # LEDGE, HANDS


def save(t,dest):
    # Append only. Existing indices (including base-zero spans) stay valid.
    s = t.s
    add = np.array(t.grips,dtype=g.HOLD)
    ids = ((add['a']+add['b'])[:,[0,2]]/8192).astype(int)
    assert ((ids>=0)&(ids<128)).all()
    cells = ids[:,0]+128*ids[:,1]
    order = np.argsort(cells,kind='stable')
    for tag,rows in [(b'WGRP',add[order]),(b'WGCL',np.searchsorted(cells[order],np.arange(16385)).astype('<u4'))]:
        assert tag not in s
        t.order.append((tag,rows.dtype.itemsize))
        s[tag] = rows.tobytes()
    print('Climb additions',Counter(add['kind'].tolist()),flush=True)
    v = np.frombuffer(bytearray(s[b'VERT']),g.VERTEX)
    for i,(m,c) in t.edits.items():
        v['m'][i] = t.mat[m]
        v['uv'][i,0] = tint565(c)
    v['uv'][list(t.marked),1] = list(t.marked.values())
    for wrap,ids in t.lights.items():
        v['uv'][list(ids),0] += np.uint16(8192*wrap)
    vs,ix = [memoryview(v).cast('B')],[s[b'INDX']]
    nv,ni = len(v),len(t.ix)
    for ci,rows in t.bank.items():
        ch = t.ch[ci]
        m = t.m[ch['mesh']]
        assert m['scale']==2
        centre = t.centre(ci)
        extra,p = g.pack_bank_rows(rows,centre)
        vs.append(extra.tobytes())
        xyz = extra['p'].astype(float)*2+centre
        ch['r'] = max(ch['r'],np.linalg.norm(xyz-ch['c'],axis=1).max()+4)
        ch['low'] = min(ch['low'],xyz[:,1].min())
        ch['high'] = max(ch['high'],xyz[:,1].max())
        m['r'] = max(m['r'],np.linalg.norm(xyz-centre-m['c'],axis=1).max()+4)
        p += np.uint32(nv-int(m['base']))
        nv += len(extra)
        spans = {}
        for lod in range(3):
            key = a,n = int(m['first'][lod]),int(m['count'][lod])
            if key not in spans:
                ix.extend([s[b'INDX'][a*4:(a+n)*4],p.tobytes()])
                spans[key] = ni,n+len(p)
                ni += n+len(p)
            m['first'][lod],m['count'][lod] = spans[key]
    print('New triangles',sum(len(q) for q in t.bank.values())*2,'vertex edits',len(t.edits))
    for tag,arr in [(b'MESH',t.m),(b'CHNK',t.ch),(b'FACD',t.f)]:
        s[tag] = arr.tobytes()
    s[b'VERT'],s[b'INDX'] = b''.join(vs),b''.join(ix)
    dest.mkdir(exist_ok=True,parents=True)
    g.save_trc(dest/'city.trc',t.head,t.order,s)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:3]))
