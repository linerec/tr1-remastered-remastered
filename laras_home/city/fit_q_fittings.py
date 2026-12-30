"""run.py fit_q_fittings OLD NEW. After fronts, paths, grips and fit_q_walls."""
from collections import defaultdict
from pathlib import Path
import sys

import numpy as np
import shapely as g

import addcar
import facade
from fit_climb import FACE, STREET, FITTING, SOLID
from fit_j_solid import Fit, M
from fit_q_walls import axes
from holds import HOLD, PIPE
from kit import Kit, rgb
from mesh import Mesh, TRIM
from pack import FACADE, CHNK

IRON = 'gloss', rgb(55, 65, 63)
ZINC = 'steel', rgb(135, 139, 127)


def service_box(fine):
    k = Kit(fine)
    # Folded zinc lid, return lip and bottom entry. The mains turns into
    # the wall below the box instead of running across the next window.
    k.box(-.115, -.14, -.002, .115, .14, .071, IRON, bevel=.006)
    k.box(-.12, -.13, .071, .12, .144, .087, ZINC, bevel=.005)
    k.tube([(0,-.14,.036),(0,-.31,.036),(0,-.34,.02),(0,-.34,-.005)], .013, IRON)
    k.box(-.028,-.268,-.003,.028,-.251,.052,ZINC)
    if fine:
        for x in [-.09,.09]:
            for y in [-.10,.11]:
                k.tube([(x,y,.087),(x,y,.093)], .007, IRON)
        k.lathe([(.021,-.17),(.021,-.14)],8,ZINC,(0,0,.036))
        k.box(-.059,.032,.087,.059,.067,.092,IRON)
        for x in [-.039,-.013,.013,.039]:
            k.box(x-.006,.041,.092,x+.006,.059,.095,'chrome')
    return k


def drain(h, lod):
    k = Kit(lod==0)
    n = (16,10,6)[lod]
    # The shoe and hopper are eccentric so their backs clear the wall.
    k.lathe([(.063,.13),(.063,h-.25)], n, IRON, cap=False)
    k.tube([(0,.13,0),(0,.075,.021),(0,.024,.091)],.063,IRON,n,cap=False)
    k.lathe([(.063,h-.25),(.093,h-.13),(.093,h-.04),(.1,h-.036),(.1,h)],n,IRON)
    if lod<2:
        for y in np.arange(.32,h-.34,2.1):
            k.lathe([(.064,y-.035),(.075,y-.029),(.075,y+.029),(.064,y+.035)],n,IRON,cap=False)
            k.box(-.095,y-.03,-.114,.095,y+.03,-.094,IRON)
            k.box(-.021,y-.024,-.094,.021,y+.024,-.072,ZINC)
            if lod==0:
                for x in (-.078,.078):
                    k.tube([(x,y,-.094),(x,y,-.078)],.011,ZINC)
    return k


class Fittings(Fit):
    def __init__(self,head,sec):
        super().__init__(head,sec)
        self.th = self.th.copy()
        self.mesh = self.mesh.copy()
        self.kind = np.array(self.names)[self.th['mesh']-head[3]]
        self.vs, self.indices = [self.v], [self.ix]
        self.nv,self.ni = len(self.v),len(self.ix)
        self.front = self.read(b'FACD',FACADE)
        self.grid = self.read(b'GRID','<u2')
        self.chunks = self.read(b'CHNK',CHNK)
        a = self.front['o'][:,::2].astype(float)
        b = a+self.front['along']*(self.front['cols']*self.front['cell'][:,0])[:,None]
        self.walls = g.STRtree(g.linestrings(np.stack((a,b),axis=1)))

    def amend(self,mid,build):
        model = self.mesh[mid]
        for lod in range(3):
            first,count = int(model['first'][lod]),int(model['count'][lod])
            if not count:
                continue
            tri = self.ix[first:first+count].reshape(-1,3)
            keep,part = build(lod,tri)
            if part is None:
                continue
            v,ix,_ = part.finish(float(model['scale']))
            if not len(ix):
                continue
            # Local index zero stays at base. The new stock lives at the
            # end, just like replacement pieces in the masonry chunks.
            used,back = np.unique(ix,return_inverse=True)
            ix = np.r_[tri[keep].ravel(), back.ravel()+self.nv-int(model['base'])].astype('<u4')
            self.vs.append(v[used])
            self.indices.append(ix)
            model['first'][lod],model['count'][lod] = self.ni,len(ix)
            self.nv += len(used)
            self.ni += len(ix)

    def ladder(self,mid,wood,height):
        model = self.mesh[mid]
        def shoes(lod,tri):
            v = self.v[model['base']+tri]
            p = v['p']*model['scale']/M
            mat = v['m'][:,0]
            old = (mat==self.mats.index('rust')) & (abs(p[:,:,0]).max(1)<.56)
            # A refitted ladder has narrower irons and a different pitch.
            # Keep all of its rungs and replace just the wall returns.
            refit = (mat==self.mats.index('metal')) & (p[:,:,2].min(1)<-.31)
            refit &= (abs(p[:,:,0]).max(1)<.28)
            if refit.any():
                # Include the hidden end against the stile.
                old |= (mat==self.mats.index('metal')) & (abs(p[:,:,0]).max(1)<.27) & (np.ptp(p[:,:,1],axis=1)<.08) & (p[:,:,2].max(1)<.001)
            if not old.any():
                return None,None
            old |= (mat==self.mats.index('steel')) & (p[:,:,2].max(1)>.05) & (abs(p[:,:,0]).max(1)<.56)
            if wood:
                old |= mat==self.mats.index('cloth')
            k = Kit()
            w = .24 if refit.any() else .49 if wood else .34
            levels = np.arange(.19,height,1.64) if refit.any() else np.arange(.30,height-.04,1.65)
            for x in [-w,w]:
                for y in levels:
                    k.box(x-.065,y-.06,-.35,x+.065,y+.06,-.32,IRON)
                    k.box(x-.022,y-.027,-.32,x+.022,y+.027,-.036 if refit.any() else -.040,IRON)
                    for side in [-.045,.045]:
                        k.tube([(x+side,y,-.32),(x+side,y,-.306)],.009,ZINC)
            return ~old,k
        self.amend(mid,shoes)

    def arch(self):
        # Give the door a single dressed stone ring. The old arch stepped
        # ten units in and out between bricks, exposing the shared ends.
        mid = facade.NAMES.index('house_door')
        model = self.mesh[mid]
        def ring(lod,tri):
            v = self.v[model['base']+tri]
            p = v['p']*model['scale']
            depth = p[:,:,2].max(1)
            take = (v['m'][:,0]==TRIM) & (p[:,:,1].min(1)>1132)
            take &= ((abs(depth-14)<.2)|(abs(depth-24)<.2))
            if not take.any():
                return None,None
            part = Mesh()
            a = facade._arc(486,1282,148,10 if lod==0 else 4)
            cy = 1282-(243**2+148**2)/296
            normals = a-[0,cy]
            normals /= np.linalg.norm(normals,axis=1,keepdims=True)
            b = a+normals*84
            # Front, intrados and outer return. Cut the joints shallow.
            for j in range(len(a)-1):
                u,w = a[j:j+2]
                r,s = b[j:j+2]
                for face in [[(*u,18),(*w,18),(*s,18),(*r,18)],
                             [(*r,18),(*s,18),(*s,0),(*r,0)],
                             [(*w,18),(*u,18),(*u,0),(*w,0)]]:
                    part.poly(face,'sandstone',.96 if j%2 else .88)
            for j in [0,-1]:
                u,r = a[j],b[j]
                part.poly([(*u,18),(*u,0),(*r,0),(*r,18)][::1 if j else -1],'sandstone')
            return ~take,part
        self.amend(mid,ring)

    def stock(self):
        self.arch()
        for i,name in enumerate(self.names):
            mid = self.head[3]+i
            if name=='print2_wall_box':
                self.amend(mid,lambda lod,tri:(False,service_box(lod==0)))
            if name.startswith('grip_drain_'):
                h = int(name.split('_')[-1])/M
                self.amend(mid,lambda lod,tri:(False,drain(h,lod)))
            if name.startswith(('grip_rungs_', 'grip_trellis_', 'grip_escape_', 'grip_stage_')):
                self.ladder(mid,'trellis' in name,int(name.split('_')[-1])/M)

    def backing(self,p,n,limit):
        along = np.array([-n[1],n[0]])
        found = []
        for i in self.walls.query(g.Point(p[::2]),predicate='dwithin',distance=limit):
            f = self.front[i]
            if f['along']@along < .999 or not -1 < p[1]-f['o'][1] < f['rows']*f['cell'][1]+1:
                continue
            delta = p[::2]-f['o'][::2]
            x = delta@along
            if not 0 < x < f['cols']*f['cell'][0]:
                continue
            d = delta@n
            if abs(d)>limit:
                continue
            column = min(int(x/f['cell'][0]),int(f['cols'])-1)
            j = int(f['grid'])+column
            mod = int(self.grid[j])
            if mod==65535:
                continue
            found.append((abs(d),d,i,facade.NAMES[mod],x/f['cell'][0]-column-.5))
        return min(found) if found else None

    def column(self,p,n,scale):
        # Test adjacent strips of plain masonry before moving a grip.
        # Never move it across an index cell or into an exposed bay.
        forward = np.array([-n[1],n[0]])
        fallback = n*(.108*M*scale-96)
        for offset in [0]+[s*i for i in range(18,253,18) for s in (-1,1)]:
            q = p.copy()
            q[::2] += offset*forward
            face = self.backing(q+[0,M,0],n,145)
            if not face or not 67<face[1]<135:
                continue
            _,depth,row,mod,x = face
            delta = n*(.108*M*scale-depth)+offset*forward
            if np.any((p[::2]+delta)//4096!=p[::2]//4096):
                continue
            if not offset:
                fallback = delta
            if mod not in ('house_blank','mill_blank') and not .34<abs(x)<.47:
                continue
            if mod=='bay' and abs(x)<.433:
                continue
            if offset:
                self.count['beside reveal'] += 1
            return delta
        # Keep starts on the indexed side within a single packing step.
        self.count['no clear strip'] += 1
        a = p[::2]//4096*4096
        return np.clip(p[::2]+fallback,a+.125,a+4095.875)-p[::2]

    def place(self):
        hold = self.read(b'HOLD',HOLD).copy()
        pipes = defaultdict(list)
        for j in np.flatnonzero(hold['kind']==PIPE):
            pipes[tuple(np.rint(hold[j]['a'][::2]).astype(int))].append(j)
        live = self.th['far']>0
        occupied = [g.Point(t['p'][::2]) for i,t in enumerate(self.th)
                    if live[i] and self.kind[i].startswith(('grip_','roof2_dp_'))]
        near = g.STRtree(occupied)
        mounted,moved = set(),set()
        for i in np.flatnonzero(live):
            tag = self.kind[i]
            pipe = tag.startswith('grip_drain_')
            box = tag=='print2_wall_box'
            if not (pipe or box or tag.startswith('roof2_dp_')):
                continue
            t = self.th[i]
            p = t['p'].astype(float)
            n = axes(t['yaw'])[1]
            size = int(t['scale'])/4096
            wall = self.backing(p if box else p+[0,M,0],n,190)
            if box:
                if i in self.moving:
                    continue
                retire = not wall
                if wall:
                    _,d,row,mod,x = wall
                    retire = row in mounted or not .35<abs(x)<.46 or mod not in (
                        'house_door','house_ground','house_ground_arch','house_blank','sash_1','sash_2')
                    retire |= len(near.query(g.Point(p[::2]),predicate='dwithin',distance=.74*M))>0
                if retire:
                    t['far'] = 0
                    self.count['redundant box'] += 1
                    continue
                mounted.add(row)
                delta = -d*n
            elif pipe:
                # The drain maker places its centre 96 units off the masonry.
                # A reveal or a missing facade at a corner is not a wall plane.
                delta = self.column(p,n,size)
                ids = pipes.get(tuple(np.rint(p[::2]).astype(int)),[])
                for j in ids:
                    if j in moved:
                        continue
                    h = hold[j]
                    if np.linalg.norm(h['a'][::2]-p[::2])>1 or h['n']@n<.99:
                        continue
                    q = (h['a'][::2]+h['b'][::2])*.5
                    # HOLD and HCEL must keep stable indices for saved grips.
                    # The grip stays the tube's own middle line: the hand closes round it there.
                    grip = delta
                    if np.any(q//4096!=(q+grip)//4096):
                        self.count['cell edge'] += 1
                        a = q//4096*4096
                        grip = np.clip(q+grip,a+.125,a+4095.875)-q
                    for field in ('a','b'):
                        h[field][::2] += grip
                    moved.add(j)
            elif wall and abs(wall[1])<40:
                delta = n*(.015*M-wall[1])
            else:
                self.count['unmatched downpipe'] += 1
                continue
            t['p'][::2] += delta
            at = t['p'][::2].astype(float)
            # The tube itself is no solid: it stands out less than her shoulder keeps off the wall, and it was in the way of her own hands.
            if box:
                self.block(at+np.array([[-.12,0],[.12,0],[.12,.087],[-.12,.087]])@axes(t['yaw'])*M*size,
                           p[1]-.14*M*size,p[1]+.144*M*size,FITTING)
            self.count['box' if box else 'drain' if pipe else 'downpipe'] += 1
        self.count['matched HOLD'] = len(moved)
        self.sec[b'HOLD'] = hold.tobytes()

    def bays(self):
        stone = Mesh()
        # Cast corbels with a stepped bearing, a sloping knee and a heel.
        for s in [-1,1]:
            x = s*277
            stone.extrude([(-5,-143),(27,-143),(30,-115),(97,-53),(173,-39),
                           (180,-22),(204,-18),(204,2),(-5,2)],x-22,x+22,'sandstone')
        pieces = defaultdict(Mesh)
        side = self.head[1]//self.head[2]
        width = self.head[2]*1024
        for j in np.flatnonzero(self.grid==facade.NAMES.index('bay')):
            f = self.front[self.read(b'CELL','<u4')[j]]
            r,c = divmod(j-int(f['grid']),int(f['cols']))
            d = f['along'].astype(float)
            n = np.array([d[1],-d[0]])
            p = f['o'].astype(float)
            p[::2] += (c+.5)*f['cell'][0]*d
            p[1] += r*f['cell'][1]
            if p[1]-self.ground(p[None,::2])[0]<1.9*M:
                continue
            below = self.backing(p-[0,60,0],n,30)
            if below and below[3]=='bay':
                lower = self.front[below[2]]
                if abs(below[4])*lower['cell'][0]+277*f['cell'][0]/1536 < .25*lower['cell'][0]:
                    continue
            k = int(f['chunk'])
            q = p-[(k//side+.5)*width,self.head[5],(k%side+.5)*width]
            pieces[k].add(stone,q,180-np.degrees(np.arctan2(d[1],d[0])),
                          scale=(f['cell'][0]/1536.,1,1),mirror=True)
            self.count['supported bays'] += 1
        for k,part in pieces.items():
            self.amend(self.chunks[k]['mesh'],lambda lod,tri:(True,part))

    def paving(self):
        for i in np.flatnonzero(self.th['far']>0):
            if not self.kind[i].startswith(('greens_ground_','greens_door_paths_','greens_estate_ground_','greens_suburb_worn_')):
                continue
            t = self.th[i]
            tri,ny,mat = self.triangles(t['mesh'])
            use = (ny>95) & ~np.isin(mat,self.exclude+[self.mats.index('soil')])
            p = tri[use]*int(t['scale'])/4096.
            p[:,:,::2] = p[:,:,::2]@axes(t['yaw'])
            p += t['p']
            # Local z points out. Restore winding after the reflection.
            p = p[:,::-1]
            self.support(p,STREET)
            self.count['path faces'] += len(p)

    def run(self):
        self.place()
        print(dict(self.count),flush=True)
        self.stock()
        self.bays()
        self.paving()
        print(dict(self.count),flush=True)
        if self.faces:
            self.sec[b'STEP'] += np.concatenate(self.faces).astype(FACE).tobytes()
        self.sec[b'CLMB'] += np.asarray(self.solids,SOLID).tobytes()
        self.sec[b'THNG'] = self.th.tobytes()
        self.sec[b'MESH'] = self.mesh.tobytes()
        self.sec[b'VERT'] = np.concatenate(self.vs).tobytes()
        self.sec[b'INDX'] = np.concatenate(self.indices).tobytes()


def main(src,dst):
    if src.resolve()==dst.resolve():
        raise ValueError('use a separate output')
    head,order,sec = addcar.load(src/'city.trc')
    Fittings(head,sec).run()
    dst.mkdir(parents=True,exist_ok=True)
    addcar.save(str(dst/'city.trc'),head,order,sec)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
