"""run.py fit_s_paint OLD NEW [workshops]. After geometry. Includes fit_s_art.
Project marks onto the triangles people walk on, not the coarser collision map.
Set PAINT_AUDIT to a folder to keep the positions used for stroll.
"""
from collections import Counter, defaultdict
import math
import os
from pathlib import Path
import random
import sys

import numpy as np
import shapely
from scipy.spatial import cKDTree

import addcar
import art
import fit_s_art
from pack import CHNK, FACADE, MESH, THING, VERTEX, tint565
from traffic import LANE, PLACE

M = 434.
UP = np.array([0., 1., 0.])
ROAD = ('asphalt', 'asphalt_old', 'setts')
PAVE = ('paving', 'yorkstone', 'cobbles', 'granite', 'setts')
PARK = ('hatch', 'saloon', 'executive', 'city', 'estate', 'people', 'coupe', 'van_', 'taxi', 'milk_float')


def left(a):
    return np.array([-a[1], a[0]])


def turn(a):
    return np.array([math.cos(a), math.sin(a)])


def tint(f, ids):
    # The same seed on the skirting, each storey and the return. Keep the alpha byte.
    old = f['wall'].copy()
    code = f['seed'].astype(np.uint64)
    code = ((code ^ (code >> 16))*2654435761) & 0xffffffff
    code ^= code >> 13
    rgb = np.array([(old >> i) & 255 for i in (0, 8, 16)]).T.astype(float)
    before = len(np.unique(old))
    brick = f['mats'][:, 0] == ids['brick_red']
    plaster = f['mats'][:, 0] == ids['stucco']
    for select, options in ((brick, ['brick_red', 'brick_red', 'brick_brown', 'brick_orange']),
                            (plaster, ['stucco', 'stucco', 'pebbledash', 'render_grey'])):
        f['mats'][select, 0] = np.array([ids[k] for k in options])[code[select] % len(options)]
    warm = ((code >> 8) % 21).astype(float)-10
    fade = ((code >> 18) % 25).astype(float)-12
    use = brick | plaster | np.isin(f['mats'][:, 0], [ids[k] for k in ('brick_stock', 'brick_dark', 'limestone', 'sandstone')])
    rgb[use] += (fade[:, None]+warm[:, None]*[.6, -.12, -.76])[use]
    col = np.clip(rgb, 0, 255).astype(np.uint32)
    f['wall'] = (old & 0xff000000) | col[:, 0] | col[:, 1] << 8 | col[:, 2] << 16
    print('facade tints', before, '->', len(np.unique(f['wall'])), 'changed', np.sum(old != f['wall']))
    print('variant panels', {k:int(np.sum(f['mats'][:, 0] == ids[k])) for k in ('brick_brown','brick_orange','pebbledash','render_grey')})


class Prints:
    def __init__(self, head, sec):
        self.r = random.Random(199702)
        self.sec = sec
        self.ids = {n:i for i,n in enumerate(sec[b'MATS'].decode().split('\0'))}
        self.f = np.frombuffer(sec[b'FACD'], FACADE).copy()
        self.mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
        self.chunks = np.frombuffer(sec[b'CHNK'], CHNK)
        self.index = np.frombuffer(sec[b'INDX'], '<u4')
        self.vert = np.frombuffer(sec[b'VERT'], VERTEX)
        self.middle = np.array([[(i+.5)*head[2]*1024, head[5], (k+.5)*head[2]*1024]
                                for i in range(head[1]//head[2]) for k in range(head[1]//head[2])])
        self.chunk = cKDTree(self.middle[:, [0,2]])
        self.taps = {}
        self.new = defaultdict(list)
        self.used = defaultdict(list)
        self.here = []
        self.jointed = 0
        self.q = Counter()
        self.props = defaultdict(list)
        names = sec[b'PNAM'].decode().split('\0')
        for t in np.frombuffer(sec[b'THNG'], THING):
            k = int(t['mesh'])-head[3]
            if 0 <= k < len(names) and t['far'] > 0:
                self.props[names[k]].append(t)
        for name, page, xy, side, size in art.prints():
            self.taps[name] = self.ids[page], (xy+8.5)/1024, (side-17)/1024, np.array(size)*M
        self.survey()

    def survey(self):
        ground, kerb, paint, obstacles = [], [], [], []
        beds = []
        floors = [self.ids[k] for k in ROAD+PAVE]
        for c, mid in zip(self.chunks, self.middle):
            m = self.mesh[c['mesh']]
            tr = self.index[m['first'][0]:][:m['count'][0]].reshape(-1, 3)+m['base']
            v = self.vert[tr[:,2]]
            mat = v['m']
            y = v['n'][:,1]
            def pts(sel):
                return self.vert[tr[sel]]['p'].astype(float)*m['scale']+mid
            beds.append(pts(np.isin(mat, floors+[self.ids[k] for k in ('grass','gravel','mud','soil')]) & (y > 110)))
            sel = np.isin(mat,floors) & (y > 121)
            # The raised sett channel overlaps the road triangles.
            sel &= (mat != self.ids['setts']) | (v['ao'] > 205)
            ground.append((pts(sel), mat[sel]))
            self.jointed += np.sum((mat == self.ids['kerb']) & (v['uv'][:,1] != 0))
            sel = (mat == self.ids['kerb']) & (y == 0)
            kerb.append((pts(sel), v['n'][sel][:,[0,2]]/127.))
            paint.append(pts(mat == self.ids['paintline'])[:,:,[0,2]])
            # A later fronts step may already have placed relief on a blind end.
            obstacles.append(pts((abs(y.astype(int)) < 14) & (mat != self.ids['kerb'])).mean(axis=1))
        self.beds = np.concatenate(beds)
        self.base = shapely.STRtree(shapely.polygons(self.beds[:,:,[0,2]]))
        self.obstacles = cKDTree(np.concatenate(obstacles))
        self.p = np.concatenate([p for p,_ in ground])
        self.mat = np.concatenate([m for _,m in ground])
        self.area = shapely.polygons(self.p[:,:,[0,2]])
        self.tree = shapely.STRtree(self.area)
        # A worn wheel lane is a second skin a few millimetres over the road.
        # The marks lie on the skin, and only one of the two is counted.
        top = self.p.mean(1)
        over, under = self.tree.query(shapely.points(top[:,[0,2]]), predicate='intersects')
        sel = (over != under) & (self.mat[over] == self.mat[under]) & (self.mat[over] == self.ids['asphalt'])
        over, under = over[sel], under[sel]
        a, b, c = self.p[under,0], self.p[under,1], self.p[under,2]
        n = np.cross(b-a, c-a)
        gap = top[over,1]-(a[:,1]-((top[over]-a)[:,[0,2]]*n[:,[0,2]]).sum(1)/np.where(abs(n[:,1]) < 1e-6, 1, n[:,1]))
        self.skin = np.zeros(len(self.area), bool)
        self.skin[over[(gap > .4) & (gap < 6)]] = True
        print('faces of worn lanes', int(self.skin.sum()))
        self.lines = shapely.STRtree(shapely.polygons(np.concatenate(paint)))
        kerbs = {}
        for p,n in kerb:
            for t,d in zip(p,n):
                ends = np.unique(t[:,[0,2]],axis=0)
                if len(ends) != 2:
                    continue
                a,b = ends
                if np.linalg.norm(a-b) > .4*M:
                    kerbs[tuple(a)+tuple(b)] = ((a+b)*.5, d)
        # fit_s_ground gives kerbs joints and supplies its own ironwork.
        self.iron = self.jointed > 500
        print('retain earlier ironwork:',self.iron)
        self.kerbs = list(kerbs.values())
        self.r.shuffle(self.kerbs)
        print('street faces', len(self.area), 'kerb edges', len(self.kerbs), flush=True)

    def put(self, name, points, normal, ab):
        # One UV convention for the cut pass, solid fallback and marks on walls.
        mat, origin, span, size = self.taps[name]
        k = self.chunk.query(points.mean(0)[[0,2]])[1]
        p = np.rint((points-self.middle[k])/2)
        if np.abs(p).max() > 32767:
            raise ValueError('mark outside chunk')
        v = np.zeros(len(p), VERTEX)
        v['p'], v['n'], v['ao'], v['m'] = p, np.rint(normal*127), 255, mat
        uv = origin+np.clip(ab+.5,0,1)*span
        uv[:,1] = 1.-uv[:,1]
        v['uv'] = np.rint((uv/16+.5)*65535)
        # Re-rounding clipped corners can collapse a very small triangle.
        tri = np.array([(0,i,i+1) for i in range(1,len(p)-1)],int)
        cross = np.cross(p[tri[:,1]]-p[0],p[tri[:,2]]-p[0])@normal
        tri[cross>0] = tri[cross>0,::-1]
        if (abs(cross)>.5).any():
            self.new[k].append((v,tri[abs(cross)>.5]))

    def floor(self, name, pos, way, kinds, spacing=0.):
        size = self.taps[name][3]
        key = tuple(np.floor(pos/(4*M)).astype(int))
        radius = max(spacing*M, size.max()*.53)
        for a in range(key[0]-1,key[0]+2):
            for b in range(key[1]-1,key[1]+2):
                if any(np.linalg.norm(pos-p) < radius+r for p,r in self.used[a,b]):
                    return False
        axes = np.stack([way, -left(way)])
        quad = shapely.Polygon(pos+((np.array([[0,0],[1,0],[1,1],[0,1]])-.5)*size)@axes)
        if len(self.lines.query(quad,predicate='intersects')):
            return False
        cuts, total = [], 0.
        faces = self.tree.query(quad)
        skin = 3 if self.skin[faces].any() else 0
        for i in faces:
            if self.skin[i] or self.mat[i] not in [self.ids[n] for n in kinds]:
                continue
            piece = self.area[i].intersection(quad)
            if piece.area < 2 or piece.geom_type != 'Polygon':
                continue
            p = self.p[i]
            normal = np.cross(p[1]-p[0], p[2]-p[0])
            normal *= np.sign(normal[1])/max(np.linalg.norm(normal),1e-8)
            if normal[1] < .985:
                continue
            xz = np.array(piece.exterior.coords)[:-1]
            y = p[0,1]-(xz-p[0,[0,2]])@normal[[0,2]]/normal[1]
            lift = skin+(4 if name in ('gully','leaves_few') else 2)
            points = np.column_stack((xz[:,0],y+lift,xz[:,1]))
            cuts.append((points,normal,(xz-pos)@axes.T/size))
            total += piece.area
        if not .997 < total/quad.area < 1.003:
            return False
        if np.ptp(np.concatenate([v[:,1] for v,_,_ in cuts])) > .155*size.max()+4:
            return False
        for args in cuts:
            self.put(name,*args)
        self.used[key].append((pos, radius))
        self.q[name] += 1
        self.here.append((name,*pos/1024,*way))
        return True

    def roads(self):
        pts = np.frombuffer(self.sec[b'TPNT'],'<f4').reshape(-1,3)
        r = self.r
        links = set()
        for l in np.frombuffer(self.sec[b'TLAN'], LANE):
            if l['kind'] or l['index'] or l['length'] < 7*M:
                continue
            p = pts[l['first']:][:l['count'],:2].astype(float)
            arc = np.r_[0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
            def at(s):
                return np.array([np.interp(s,arc,x) for x in p.T])
            if not self.iron and l['link'] not in links:
                links.add(l['link'])
                for s in np.arange(4*M,arc[-1]-2*M,29*M):
                    e = at(s+60)-at(s-60)
                    e /= max(np.linalg.norm(e),.01)
                    self.floor(r.choice(['manhole_round','manhole_square']),at(s)-left(e)*.48*M,e,ROAD)
            for s in np.arange(r.uniform(3,8)*M,arc[-1]-1.5*M,14*M):
                e = at(s+60)-at(s-60)
                e /= max(np.linalg.norm(e),.01)
                name = r.choice(['crack_web','crack_2','crack_1','patch_square','patch_trench','skid'])
                side = left(e)
                if self.iron and name.startswith('patch_'):
                    continue
                if name == 'patch_trench':
                    side = (e-left(e))*.70710678
                self.floor(name,at(s)+left(e)*r.uniform(-.35,.35)*M,side,ROAD[:2])
        for key,things in self.props.items():
            if key.startswith(PARK) and '.' not in key:
                for t in things:
                    if r.random() < .42:
                        e = turn(t['yaw']*math.tau/65536)
                        self.floor(r.choice(['oil_1','oil_2']), t['p'][[0,2]]-left(e)*1.62*M,e,ROAD)
        trees = [t['p'][[0,2]] for key,ts in self.props.items() if key.startswith('tree_') for t in ts]
        near = cKDTree(trees) if trees else None
        drains = defaultdict(list)
        for pos,n in self.kerbs:
            e = left(n)
            key = np.floor(pos/(17*M)).astype(int)
            # Follow the actual kerb. A short side road gets its own drain.
            if not self.iron and not any(np.linalg.norm(pos-p) < 17*M and d@n > .45 for i in range(-1,2) for j in range(-1,2)
                       for p,d in drains[key[0]+i,key[1]+j]):
                if self.floor('gully',pos+n*.315*M,e,ROAD):
                    drains[tuple(key)].append((pos,n))
            if r.random() < .05:
                # its picture runs from corner to corner: a half turn less brings it into the joint behind the kerb
                self.floor(r.choice(['weeds_joint','moss_edge','weeds_joint']),pos-n*.17*M,(e+n)*.70710678,PAVE)
            if near and near.query(pos)[0]<6*M and r.random()<.70:
                self.floor('leaves_drift',pos-n*.85*M,(e+n)*.70710678,PAVE)
                self.floor('leaves_few',pos+n*.19*M,e,ROAD)

    def paving(self):
        r = self.r
        for w in np.frombuffer(self.sec[b'WPLC'],PLACE):
            pos = np.array([w['x'],w['z']])
            if w['kind'] in (3,4,8,10,11,12):
                for _ in range(3 if w['kind'] == 11 else 1):
                    e = turn(r.uniform(0,math.tau))
                    name = r.choice(['gum','gum','gum','litter_1','litter_2','pigeon_mess'])
                    self.floor(name,pos+e*r.uniform(.24,1.35)*M,e,PAVE)
            if w['kind'] in (6,7,9):
                self.floor('confetti' if w['kind']==7 else 'chalk_hopscotch',pos,turn(0),PAVE)
        paths = np.frombuffer(self.sec[b'WPNT'],'<u2').reshape(-1,4)
        # Long runs receive buried services, not every individual slab.
        for x,z in paths[::26,:2].astype(float)*8:
            e = turn(0)
            name = r.choice(['telecom_cover','stoptap','crack_2','crack_1','crack_1',
                             'salt_line','paint_spill','gum','utility_marks','pigeon_mess','telecom_cover'])
            pos = np.array([x,z])
            if name in ('crack_1','crack_2'):
                pos = np.rint(pos/(.6*M))*(.6*M)
                e = turn(math.pi/4)
            if name == 'salt_line' and z > 260*1024:
                continue
            if name in ('utility_marks','paint_spill') and r.random() < .82:
                continue
            self.floor(name,pos,e,PAVE)
        # The school gate itself is often too narrow. Search the adjoining paths.
        paths = paths[:,:2].astype(float)*8
        nearby = cKDTree(paths)
        for w in np.frombuffer(self.sec[b'WPLC'], PLACE):
            if w['kind'] not in (6, 9) or self.q['chalk_hopscotch'] >= 8:
                continue
            _, candidates = nearby.query([w['x'], w['z']], k=60, distance_upper_bound=15*M)
            for i in candidates:
                if i < len(paths) and self.floor('chalk_hopscotch', paths[i], turn(0), PAVE[:-1]):
                    break

    def walls(self):
        grid = np.frombuffer(self.sec[b'GRID'],'<u2')
        path = cKDTree(np.frombuffer(self.sec[b'WPNT'],'<u2').reshape(-1,4)[:,:2].astype(float)*8)
        r = self.r
        dressed = np.any(self.f['frame'] >> 16 == 0xface)
        signs = [] if dressed else [k for k in self.taps if k.startswith('ghost_')]
        done = set()
        order = np.arange(len(self.f))
        r.shuffle(order)
        for f in self.f[order]:
            w,h = f['cell']*[f['cols'],f['rows']]/M
            if w < 2. or h < 2.6 or f['mats'][0] not in [self.ids[n] for n in
                    ('brick_red','brick_stock','brick_dark','stucco','limestone','render_grey','pebbledash','brick_brown','brick_orange')]:
                continue
            cells = grid[f['grid']:][:int(f['cols'])*int(f['rows'])]
            if np.any(cells != 65535):
                continue
            a,b = f['along']
            e,n = np.array([a,0.,b]), np.array([b,0.,-a])
            o = f['o'].astype(float)
            mid = o+e*w*.5*M
            if path.query((mid+n*2*M)[[0,2]])[0] > 7*M:
                continue
            owner = int(f['seed'])
            if int(f['frame']) >> 16 == 0xface:
                continue
            large = w >= 6.5 and h >= 5.
            plaster = f['mats'][0] in (self.ids['stucco'], self.ids['render_grey'], self.ids['pebbledash'])
            if large and path.query((mid+n*6*M)[[0,2]])[0] < 3*M and owner not in done and signs and plaster:
                name = signs[-1]
            elif r.random() < .47:
                ivy = [] if dressed else ['ivy_1','ivy_2','ivy_bare']
                name = r.choice(ivy+['render_patch','window_bricked_1','window_bricked_2',
                                 'soot_top','rust_stain','damp_foot','damp_foot'])
            else:
                name = r.choice(['flyposts','graffiti_small','rust_stain','render_patch','damp_foot'])
            sx,sy = self.taps[name][-1]/M
            if w < sx+.32 or h < sy+.08:
                continue
            for _ in range(9):
                x = r.uniform(sx/2+.14,w-sx/2-.14)
                y = min(h-sy-.06,1.16)
                if name.startswith('ghost_'):
                    y = r.uniform(min(h-sy-.45,2.6),h-sy-.45)
                if name.startswith('ivy') or name == 'damp_foot':
                    y = .02
                    # Facade origins can be a whole plinth above grade. Find the actual
                    # pavement just outside the wall and let the stem enter it.
                    foot = (o+e*x*M+n*50)[[0,2]]
                    hits = self.base.query(shapely.Point(foot), predicate='intersects')
                    if not len(hits):
                        continue
                    t = self.beds[hits[0]]
                    normal = np.cross(t[1]-t[0], t[2]-t[0])
                    if abs(normal[1]) < .1:
                        continue
                    grade = t[0,1]-(foot-t[0,[0,2]])@normal[[0,2]]/normal[1]
                    y = (grade-o[1])/M-.045
                    if y < -.8 or y+sy > h:
                        continue
                if name in ('soot_top','rust_stain'):
                    y = h-sy-.05
                p = o+M*(e*x+UP*(y+.5*sy))
                # Reject relief in this rectangle, including already dressed ends.
                foot_ = name.startswith('ivy') or name == 'damp_foot'
                room = .45 if name.startswith('window') else 0.
                near = self.obstacles.query_ball_point(p,(math.hypot(sx,sy)*.56+room)*M)
                if near:
                    d = self.obstacles.data[near]-p
                    hit = (abs(d@e)<(sx*.51+room)*M)&(abs(d[:,1])<sy*M*.51)&(abs(d@n)<.28*M)
                    if foot_:
                        hit &= d[:,1] > -(sy*.5-.62)*M                   # a plinth is no hindrance: it grows over it
                    if np.any(hit):
                        continue
                break
            else:
                continue
            ab = np.array([[-.5,-.5],[.5,-.5],[.5,.5],[-.5,.5]])
            self.put(name,p+n*(34 if foot_ else 2)+M*ab@np.stack([e*sx,-UP*sy]),n,ab)
            if name.startswith('ghost_'):
                done.add(owner)
                signs.pop()
            self.q[name] += 1
            self.here.append((name,p[0]/1024,p[2]/1024,*n[[0,2]]))

    def finish(self):
        sec = self.sec
        v, ix = [sec[b'VERT']], [sec[b'INDX']]
        nv, ni = len(self.vert), len(self.index)
        # A gable triangle is baked into the chunk while its storeys are FACD.
        # Match the plane, original finish and horizontal span before repainting it.
        old = np.frombuffer(sec[b'FACD'], FACADE)
        along = old['along'].astype(float)
        span = old['cols']*old['cell'][:,0]
        centre = old['o'].astype(float)
        centre[:,[0,2]] += along*span[:,None]*.5
        centre[:,1] += old['rows']*old['cell'][:,1]
        ends = cKDTree(centre)
        gables = 0
        for k in range(len(self.chunks)):
            group = self.new[k]
            m = self.mesh[self.chunks[k]['mesh']]
            start,n = m['first'][0],m['count'][0]
            ids = self.index[start:][:n].reshape(-1,3)
            tip = self.vert[m['base']+ids[:,2]]
            keep = (tip['n'][:,1] == 0) & np.isin(tip['m'], [self.ids['stucco'],self.ids['brick_red']])
            candidates = ids[keep]
            faces = self.vert[candidates+m['base']]
            pos = faces['p']*float(m['scale'])+self.middle[k]
            remap = {}
            for tri,face,p in zip(candidates,faces,pos):
                if np.ptp(p[:,1]) < 80 or np.linalg.norm(np.ptp(p[:,[0,2]],axis=0)) < M:
                    continue
                mid = p.mean(0)
                for i in ends.query_ball_point(mid, 7*M):
                    if old[i]['mats'][0] != face[-1]['m'] or tint565(int(old[i]['wall'])) != face[-1]['uv'][0]:
                        continue
                    delta = p[:,[0,2]]-centre[i,[0,2]]
                    if (abs(delta@left(along[i])).max() > 12 or abs(delta@along[i]).max() > span[i]/2+48 or
                            abs(p[:,1].min()-centre[i,1]) > 240):
                        continue
                    for index,vertex in zip(tri,face):
                        if index in remap:
                            continue
                        vertex['m'] = self.f[i]['mats'][0]
                        vertex['uv'][0] = tint565(int(self.f[i]['wall']))
                        remap[index] = nv-int(m['base'])
                        v.append(vertex.tobytes())
                        nv += 1
                    gables += 1
                    break
            if not group and not remap:
                continue
            t = []
            for row,ids in group:
                t.append(ids.ravel().astype('<u4')+np.uint32(nv-m['base']))
                v.append(row.tobytes())
                nv += len(row)
            # Chunks normally share one set of indices for all distances.
            spans = {}
            for lod in range(3):
                start, n = m['first'][lod], m['count'][lod]
                if (start,n) not in spans:
                    original = self.index[start:][:n]
                    if remap:
                        original = original.copy()
                        for at in np.flatnonzero(np.isin(original,list(remap))):
                            original[at] = remap[original[at]]
                    tri = np.concatenate([original]+t)
                    spans[start,n] = ni,len(tri)
                    ni += len(tri)
                    ix.append(tri.tobytes())
                m['first'][lod],m['count'][lod] = spans[start,n]
        sec[b'VERT'],sec[b'INDX'] = b''.join(v),b''.join(ix)
        sec[b'MESH'],sec[b'FACD'] = self.mesh.tobytes(),self.f.tobytes()
        print('gable faces matched',gables)
        print('marks 0 ->',sum(self.q.values()),'new vertices',nv-len(self.vert),'chunks',sum(bool(a) for a in self.new.values()))
        print(dict(sorted(self.q.items())))
        print('absent:',sorted(set(self.taps)-self.q.keys()))
        if os.getenv('PAINT_AUDIT'):
            path = Path(os.environ['PAINT_AUDIT'])/'marks.tsv'
            path.write_text(''.join('%s\t%.5f\t%.5f\t%.5f\t%.5f\n'%row for row in self.here),'utf8')


def main(old,new,pictures='build/street'):
    old,new = Path(old),Path(new)
    head,order,sec = addcar.load(str(old/'city.trc'))
    if 'street_marks_0' not in sec[b'MATS'].decode().split('\0'):
        del sec
        fit_s_art.main(old,new,pictures,True)
        head,order,sec = addcar.load(str(new/'city.trc'))
    new.mkdir(parents=True, exist_ok=True)
    job = Prints(head,sec)
    if np.any(job.vert['m'] == job.ids['street_marks_0']):
        raise ValueError('street marks already fitted')
    tint(job.f,job.ids)
    job.roads()
    job.paving()
    job.walls()
    job.finish()
    addcar.save(str(new/'city.trc'), head, order, sec)


if __name__ == '__main__':
    main(*sys.argv[1:])
