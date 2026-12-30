"""run.py fit_x_west OLD NEW. The branch railway, riverside and the last houses on the A37."""
from collections import defaultdict
from math import atan2, ceil, cos, pi, sin, tau
from pathlib import Path
import random
import sys

import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
import shapely as g

import addcar
import bodies
import cars
import facade
import fit_m_country as country
import houses
import holds
import pack
import west_bank as W
from fit_climb import SOLID, FACE
from fit_q_squares import routes
from mesh import VERTEX, MAT, Mesh
from pack import MESH, CHNK, THING, tint565
from web.trc import PLAT

M = 434
B = 1024/M
FLIP = np.array([1,1,-1])


def home(edge):
    """The north strip of shire.plan.solve, including the A37's western bank."""
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
    from shire import plan
    u,v = np.meshgrid(np.arange(-112,162,.5),np.arange(447,488.1,.5),indexing='ij')
    h = plan.shape(u,v)
    x = u[:,0]
    diff = edge[((x+180)*2).astype(int)]-h[:,-1]
    d,i = cKDTree(np.stack([x,x*0+488],1)).query(np.stack([u,v],2),24)
    w = 1/(d*d+.02)**1.6
    h += (w*diff[i]).sum(2)/w.sum(2)*(1-plan.ease(d[:,:,0]/24))
    # Heights along the last straight, sampled every block south from
    # Kingsway in shire.plan.solve. The road lies one kerb below the rim.
    profile = [3024,3024,3021,3007,2983,2950,2910,2861,2806,2746,2681,2611,
               2539,2464,2388,2311,2235,2160,2087,2018,1953,1893,1839,1792,1754]
    road = plan.curve('a37',.05)
    d,i = cKDTree(road).query(np.stack([u,v],2))
    y = np.interp(488-road[i,1],np.arange(len(profile)),profile)
    off = d-plan.road_half(i,.05)
    for soft in (7,3,1):
        reach = np.clip(abs(h-y)/330,soft,3*soft)
        h += (y-h)*(1-plan.ease((off-plan.VERGE)/reach))*(v<488)
    h += plan.KERB*plan.ease((v-479)/8.5)*plan.ease((off+.02)/.4)*(1-plan.ease((off-3)/6))*(v<488)
    return h/M


def orient(a):
    return np.array([[cos(a),sin(a)],[sin(a),-cos(a)]])


class Cottage:
    """Use the same roof builder and the actual two levels of the town's window and door modules."""
    def __init__(self,town,style,w,d,seed):
        self.town = town
        self.parts = [[],[]]
        self.doors = []
        self.roof = pack.Solid(0,0)
        self.roof.centre[:] = 0
        ring = np.array(W.P.rect(0,0,w,d))/B
        b = houses.Builder(self,lambda x,z:-1.9*M)
        self.house = b.plan(houses.House(ring,'syyy',style,2,0,seed))
        b.build()
        v,i = self.roof.arrays()
        v['p'] *= FLIP*2
        v['n'] *= FLIP
        self.top = v[i.reshape(-1,3)]
        self.eaves = self.house.top/M

    def solid(self,*p):
        return self.roof

    turn = staticmethod(pack.City.turn)

    def thing(self,name,x,y,z,yaw,scale):
        j = self.town.ids[name]
        for level in range(2):
            v = self.town.tri(j,level)
            p = v['p']*(self.town.mesh[j]['scale']*scale)
            p[:,:,::2] = p[:,:,::2]@orient(yaw*pi/180)
            v['p'] = np.rint((p+[x,y,z])*FLIP)
            v['n'][:,:,::2] = np.rint(v['n'][:,:,::2]@orient(yaw*pi/180)*[1,-1])
            self.parts[level].append(v)

    def facade(self,o,along,y,cw,ch,cols,rows,grid,look):
        a,b = along
        rot = np.array([[a,0,-b],[0,1,0],[b,0,a]])
        start = [o[0]*1024,y,-o[1]*1024]
        front = len(self.parts[0])%6
        for k,j in enumerate(grid):
            x = k%cols*cw
            height = k//cols*ch
            if j==houses.PLAIN:
                mat,tint = look['wall']
                p = [np.asarray(o)*1024+np.asarray(along)*(x+t) for t in (0,cw)]
                self.roof.wall(*p[0],*p[1],y+height,y+height+ch,(b,-a),(mat,tint))
                continue
            w,h = facade.MODULES[facade.NAMES[j]][:2]
            if facade.NAMES[j]=='house_door':
                self.doors.append(o[0]*B+a*(x+cw/2)/M)
            sc = np.array([cw/w,ch/h,1])
            for level in range(2):
                v = self.town.tri(j,level)
                q = v['p']*self.town.mesh[j]['scale']*sc
                v['p'] = np.rint((q+[x+cw*.5,height,0])@rot+start)
                n = v['n']/sc@rot
                v['n'] = np.rint(n/np.maximum(.001,np.linalg.norm(n,axis=2,keepdims=True))*127)
                m = v['m']
                for i,(mat,col) in enumerate([look['wall'],look['trim'],('gloss',look['paint']),('wood',look['frame'])]):
                    slot = m==i
                    v['uv'][slot] = tint565(col),0
                    m[slot] = MAT[mat]
                glass = m==MAT['glass']
                if glass.any():
                    uv = np.clip(q[glass][:,:2]/[cw,ch]+[.5,0],.005,.995)+[k%6,front]
                    v['uv'][glass] = np.rint((.5+uv/16)*65535)
                self.parts[level].append(v)

    def levels(self):
        for parts in self.parts:
            yield np.concatenate([self.top,*parts])


class Town:
    def __init__(self,h,s):
        self.h,self.s = h,s
        self.rng = random.Random(21057)
        self.mesh = np.frombuffer(s[b'MESH'],MESH)
        self.names = s[b'PNAM'].decode().rstrip('\0').split('\0')
        self.ids = {n:h[3]+j for j,n in enumerate(self.names)}
        self.index = np.frombuffer(s[b'INDX'],'<u4')
        self.vertex = np.frombuffer(s[b'VERT'],VERTEX)
        self.vs,self.ix = [s[b'VERT']],[s[b'INDX']]
        self.nv,self.ni = len(self.vertex),len(self.index)
        self.new,self.things,self.walls,self.plats,self.lights,self.solids,self.steps = [],[],[],[],[],[],[]
        self.kit = {}
        self.paths = []
        self.grips = []
        self.draw = defaultdict(Mesh)
        self.H = np.frombuffer(s[b'HGHT'],'<i2').reshape((2*h[1]+1,)*2)[:1025,:1025]
        self.surf = np.frombuffer(s[b'SURF'],'u1').reshape((4*h[1],)*2)[:2048,:2048]
        self.south = home(self.H[:,0])
        v,t,_ = country.surface(self.H/M,self.surf&7,country.Ground(country.R.load()),np.zeros((4096,4096),'u1'))
        self.land = country.F.Model(v,t)
        self.bank = W.Bank(self.land)

    def tri(self,j,level):
        m = self.mesh[j]
        a = m['first'][level]
        return self.vertex[m['base']+self.index[a:a+m['count'][level]].reshape(-1,3)]

    def model(self,lods,reach,scale=1):
        m = np.zeros((),MESH)
        m['scale'],m['near'] = scale,(71*M,reach*M,0)
        for k,tri in enumerate(lods):
            raw,inv = np.unique(tri.view('V16'),return_inverse=True)
            p = raw.view(VERTEX)['p'].astype(float)*scale
            assert np.isfinite(p).all() and abs(p/scale).max()<32767
            if not k:
                m['base'] = self.nv
                m['c'] = (p.max(0)+p.min(0))*.5
                m['r'] = np.linalg.norm(p-m['c'],axis=1).max()+1
            m['first'][k:],m['count'][k:] = self.ni,tri.size
            self.vs.append(raw.tobytes())
            self.ix.append((inv.ravel()+self.nv-int(m['base'])).astype('<u4').tobytes())
            self.nv += len(raw)
            self.ni += tri.size
        self.new.append(m)
        return self.h[4]+len(self.new)-1

    def put(self,name,x,y,z,a=0,scale=1,reach=380,tint=0xffffffff,seed=None):
        r = np.zeros((),THING)
        r['p'],r['mesh'] = np.array([x,y,z])*M,self.ids[name] if isinstance(name,str) else name
        r['yaw'],r['scale'] = round(a*65536/tau)&65535,round(scale*4096)
        r['far'],r['tint'],r['seed'] = reach*M,tint,seed if seed is not None else self.rng.getrandbits(24)
        self.things.append(r)

    def y(self,x,z):
        if x<0:
            return self.land.floor(x,z)
        if z<0:
            return nd.map_coordinates(self.south,[[2*(x/B-68)],[2*(z/B+41)]],order=1,mode='nearest')[0]
        p = np.array([x,z])/B
        k = tuple((p*4).astype(int).clip(0,2047))
        return (nd.map_coordinates(self.H,p[:,None]*2,order=1,mode='nearest')[0]-(48 if self.surf[k]&8 else 0))/M

    def house(self,x,z,w,d,a,style,variant,depth=0):
        key = (w,d,style,variant)
        if key not in self.kit:
            cottage = Cottage(self,style,w,d,734+variant*173+round(w*4))
            self.kit[key] = self.model(cottage.levels(),2050),cottage
        j,c = self.kit[key]
        foot = np.array(W.P.rect(x,z,w,d,a))
        base = max(self.y(*p) for p in foot)
        self.put(j,x,base,z,a,reach=2050)
        along,back = W.axes(a)
        front = np.array([x,z])-back*d/2
        for offset in c.doors:
            door = front+along*offset
            if x<0:
                path = W.P.rect(*(door-back*depth/2),1.12,depth+.2,a)
                self.paths.append(g.Polygon(path))
            else:
                # On the downs the gardens fall away from the houses.
                for k in range(8):
                    p = door-back*(.18+.35*k)
                    top = base-.165*k
                    level = self.y(*p)
                    if top<=level+.025:
                        break
                    self.box(*p,1.65,.36,a,level-.13,top,'yorkstone')
                    u,v = p-along*.67,p+along*.67
                    self.plats.append(((u[0]*M,top*M,u[1]*M),(v[0]*M,top*M,v[1]*M),
                                       .175*M,(top-level+.13)*M,1,(0,0,0)))
        if x>0:
            top = base+c.eaves
            self.solid(foot,base-1.8,top)
            for u,v in zip(foot,np.roll(foot,-1,axis=0)):
                self.wall(u,v,.14,base-1.8,top,9)
                self.ledge(u,v,top,.32)
            roof = c.top['p'].astype(float)
            roof[:,:,::2] = roof[:,:,::2]@orient(a)
            roof += np.array([x,base,z])*M
            for t in roof[c.top['n'][:,:,1].mean(1)>58]:
                self.steps.append((t,3))
        return c

    def solid(self,p,lo,hi):
        row = np.zeros((),SOLID)
        row['p'][:len(p)] = np.array(p)*M
        row['low'],row['high'],row['n'],row['layer'] = lo*M,hi*M,len(p),3
        self.solids.append(row)

    def wall(self,u,v,r,lo,hi,material):
        self.walls.append((np.array(u)*M,np.array(v)*M,r*M,lo*M,hi*M,material | (512 if np.array_equal(u,v) else 0)))

    def ledge(self,u,v,y,out):
        d = np.subtract(v,u)
        normal = d[::-1]*[1,-1]/np.linalg.norm(d)
        q = np.linspace(u,v,ceil(np.linalg.norm(d)/3.5)+1)+normal*out
        for a,b in zip(q,q[1:]):
            if min(a[0],b[0])<.24 or min(a[1],b[1])<-3*B:
                continue
            self.grips.append(((a[0]*M,y*M,a[1]*M),(b[0]*M,y*M,b[1]*M),normal,holds.LEDGE,
                               holds.TOP|holds.SOUND,3*M,holds.NONE,0))

    def box(self,x,z,w,d,a,lo,hi,mat,col=0xffffff):
        # The local front of a prop faces south at yaw zero.
        centre = np.array([x,z])
        origin = np.rint(centre/48)*48
        m = self.draw[tuple(origin)]
        start = len(m.f)
        m.box(-w/2,lo,-d/2,w/2,hi,d/2,mat)
        rotation = orient(a)*[1,-1]
        for p,n,_,_,uv in m.f[start:]:
            p[:,::2] = p[:,::2]@rotation+(centre-origin)*[1,-1]
            p *= M
            n[:,::2] = n[:,::2]@rotation
            uv[:] = (tint565(col)/65535-.5)*16,-8

    def fence(self,u,v,height,mat='hedge',width=.8,col=0xffffff,solid=True):
        u,v = np.asarray(u),np.asarray(v)
        a = atan2(*(v-u)[::-1])
        pts = np.linspace(u,v,ceil(np.linalg.norm(v-u)/3.6)+1)
        for p,q in zip(pts,pts[1:]):
            x,z = (p+q)/2
            w = np.linalg.norm(p-q)
            lo,hi = sorted([self.y(*p),self.y(*q)])
            self.box(x,z,w+.024,width,a,lo-.21,hi+height,mat,col)
            if mat=='brick_dark':
                self.box(x,z,w+.026,width+.055,a,hi+height,hi+height+.09,'sandstone')
            if solid:
                self.wall(p,q,width*.5,lo-.21,hi+height,15 if mat=='hedge' else 9)
                if mat!='hedge':
                    top = hi+height+.09
                    self.ledge(p,q,top,width/2)
                    self.solid(W.P.rect(x,z,w,width,a),lo-.21,top)
                    self.plats.append(((p[0]*M,top*M,p[1]*M),(q[0]*M,top*M,q[1]*M),
                                       width*M/2,.14*M,1,(0,0,0)))

    def tree(self,x,z,height,willow=False):
        name = 'greens_willow_tree' if willow else self.rng.choice(['tree_a','tree_b','tree_c','tree_f','greens_lime_tree'])
        tall = dict(tree_a=8.7,tree_b=10.3,tree_c=12.95,tree_f=7.1,greens_lime_tree=11.8,greens_willow_tree=6.7)
        self.put(name,x,self.y(x,z)-.055,z,self.rng.random()*tau,min(1.43,height/tall[name]),690)

    def allotments(self,site,nx,nz):
        a = site[4]
        for i in range(nx):
            for j in range(nz):
                u,v = (i-(nx-1)/2)*7.35,(j-(nz-1)/2)*12.8
                x,z = W.position(site,u-1.7,v+3.8)
                y = self.y(x,z)
                self.put(self.rng.choice(['plot_shed','yard97_greenhouse_0','yard97_shed_0']),
                         x,y,z,a+self.rng.uniform(-.09,.09),reach=405)
                for k in range(4):
                    x,z = W.position(site,u-2.25+1.45*k,v-1.7)
                    for end in (-1,1):
                        p,q = np.array([x,z])+W.axes(a)[1]*end*1.6
                        y = self.y(p,q)
                        self.box(p,q,1.15,3.1,a,y-.38,y+.06,'soil')
                        if self.rng.random()<.7:
                            self.box(p,q,.53,2.8,a,y+.05,y+self.rng.uniform(.19,.52),'hedge',0x94bd98)
                for u0,v0 in [(u+1.1,v+4.6),(u+2.7,v+3.6)]:
                    x,z = W.position(site,u0,v0)
                    y = self.y(x,z)
                    self.box(x,z,.84,.84,a,y-.1,y+.75,'planks')
                    if x>0:
                        self.wall((x,z),(x,z),.42,y-.1,y+.75,10)
        p = W.P.rect(*site)
        for u,v in zip(p,p[1:]+p[:1]):
            self.fence(u,v,1.1,'brick_dark',.29,solid=site[0]>0)

    def gardens(self):
        b = self.bank
        rng = self.rng
        clear = g.STRtree(b.walk+b.beds+[b.track.buffer(3)]+[g.Polygon(h.corners()) for h in b.houses])
        fronts = []
        timber = random.Random(5271)
        for h,(p,a,n,off) in zip(b.houses,b.plots):
            if not W.near(h):
                continue
            angle = h.angle+(pi if h.side<0 else 0)
            style = 'terrace' if h.style=='row' else h.style
            c = self.house(h.x,h.z,h.w,h.d,angle,style,rng.randrange(5),off-h.d/2)
            # Leave a wicket opposite each of the actual doors. Short returns
            # separate the neighbours on the wider plots.
            axis = a*h.side
            edge = p+n*(off-h.d/2)
            outer = p+n*max(5.8,off-h.d/2-timber.uniform(3.7,6.2))
            if np.linalg.norm(edge-outer)>1.4:
                dx = h.w/2-.25
                ends = [-dx]+[q+s for q in sorted(c.doors) for s in (-.89,.89)]+[dx]
                for l,r in zip(ends[::2],ends[1::2]):
                    if r-l>1:
                        fronts.append((outer+axis*l,outer+axis*r))
                fronts.append((outer-axis*dx,edge-axis*dx-n*.65))
            q = p+n*(off+h.d/2+4.2)+a*h.w*.26
            if q[0]<-2 and not len(clear.query(g.Point(q),predicate='dwithin',distance=2.4)):
                self.put(rng.choice(['plot_shed','yard97_shed_0','yard97_greenhouse_0']),q[0],self.y(*q)-.07,q[1],angle)
        paths = g.union_all(self.paths)
        for u,v in fronts:
            line = g.LineString([u,v])
            if not len(clear.query(line,predicate='dwithin',distance=.38)) and paths.distance(line)>.24:
                self.fence(u,v,timber.uniform(.68,1.26),width=.47,solid=False)
        gaps = paths.buffer(.34)
        for u,v,h in b.hedges:
            if (u[0]+v[0])*.5>=-150:
                for piece in g.get_parts(g.LineString([u,v]).difference(gaps)):
                    if piece.length>.8:
                        self.fence(piece.coords[0],piece.coords[-1],h,solid=False)
        self.paths = paths.difference(b.pavement).difference(g.union_all(b.beds+[b.track.buffer(2.4)]))
        for x,z,height,_ in b.trees:
            if x>=-152:
                self.tree(x,z,height,555<z<710)
        for x,z,a in b.lamps:
            if x>=-150:
                y = self.y(x,z)
                self.put('lamp_tall',x,y,z,a,.83,750)
                self.lights.append(((x+sin(a)*1.5)*M,(y+7.25)*M,(z-cos(a)*1.5)*M,14*M,1.,.61,.24,.84))
        for x,z,a in b.cars:
            if x>=-150 and x<-4:
                y = self.y(x,z)
                t = a+rng.choice([pi/2,-pi/2])
                slopes = [(self.y(*(np.array([x,z])+v))-self.y(*(np.array([x,z])-v)))/2 for v in orient(t)[::-1]]
                name = rng.choice(['hatch80','saloon','estate','van_small','hatch90'])
                self.put(name,x,y+.08,z,t,reach=420,tint=rng.choice([0xff753f29,0xffc8bfba,0xff353585,0xff394332]),
                         seed=rng.getrandbits(16)|(cars.lean(slopes)<<16))
        self.allotments(W.PLOTS,8,2)
        # Oaks and limes overhang both sides of the railway fence and the walls.
        for z in range(48,1109,6):
            if 576<z<678 or timber.random()<.25:
                continue
            x = timber.uniform(-12,-1.6)
            p = g.Point(x,z)
            if len(clear.query(p,predicate='dwithin',distance=2.6)) or paths.distance(p)<1.2:
                continue
            self.tree(x,z,timber.uniform(7.2,14))

    def gate(self,x,z,w,kind):
        """Timber crossing gates with red targets, site hoarding, or paired estate gates."""
        y = self.y(x,z)
        steel,red,cream = 0x514b3e,0x2537c9,0xe5ecef
        crossing = kind==0
        height = (2.05,2.75,2.42)[kind]
        def bar(d,b,wide,high,mat='steel',col=steel,thick=.13,dx=0):
            self.box(x+dx,z+d,wide,thick,pi/2,y+b,y+b+high,mat,col)
        bar(0,-.24,w,.45,'concrete',0xaea494,.96,-.2)
        for side in [-1,1]:
            end = side*w/2
            bar(end,-.25,.44,height+.55,'brick_dark' if kind==2 else 'steel',cream,.52)
            bar(end,height+.30,.57,.15,'sandstone',cream,.58)
            for off in [.1,w/2-.32]:
                bar(side*off,.05,.15,height,'wood' if crossing else 'metal',cream if crossing else steel)
            for b in [.15,height-.2]:
                bar(end/2,b,w/2-.25,.16,'wood' if crossing else 'steel',cream if crossing else steel,.18)
            if kind==1:
                bar(end/2,.22,w/2-.2,height-.48,'corrugated',0x817351)
            else:
                for d in np.arange(.37,w/2-.35,.36 if crossing else .205):
                    bar(side*d,.26,.065,height-.35+(.26 if kind==2 else 0),'metal',cream if crossing else steel,.07)
            if crossing:
                for j in range(9):
                    bar(end/2+(j-4)*.83,1.03,.83,.22,'paintline',red if j%2 else cream,.18,.06)
                for k in range(-6,7):
                    bar(end/2+.068*k,.71+.42-(.44**2-(.068*k)**2)**.5,.071,
                        2*(.44**2-(.068*k)**2)**.5,'paintline',red,.04,.175)
                bar(end,2.33,.33,.32,'lamp',red,.33)
            elif kind==1:
                for j in range(5):
                    bar(end/2+(j-2)*.39,1.23,.4,.34,'paintline',red if j%2==0 else cream,.12,.125)
        bar(0,1.12,.83,.08,'steel',0xb7b3ab,.14,.12)
        bar(.02,.90,.19,.25,'metal',0x4995c9,.14,.19)
        self.wall((x,z-w/2),(x,z+w/2),.18,y-.08,y+height,11)
        self.solid(W.P.rect(x,z,.3,w),y-.08,y+height)
        self.ledge((x,z-w/2),(x,z+w/2),y+height,.15)
        self.plats.append(((x*M,(y+height)*M,(z-w/2)*M),(x*M,(y+height)*M,(z+w/2)*M),.09*M,.15*M,1,(0,0,0)))

    def boundary(self):
        # Kinks at the ends of the walking routes leave the pavement clear.
        gates = [(.55,213.4,12,2),(.29,353,16,0),(.8,507,16,0),(.45,732.2,14,1),
                 (.29,797.5,13,2),(.34,848,13,2),(.31,961,13,1),(.30,1058,14,2)]
        runs = [[(9,0),(12,15),(18,33),(17,54),(10,69),(14,96),(12,122),(26,137),(18,156),(11,166),(6,192),(1,202)],
                [(1,224),(6,230),(13,243),(9,265),(16,282),(9,297),(6,323),(3,337)],
                [(6,372),(7,403),(4,425),(6,459),(4,479),(2,491)],
                [(5,524),(11,551),(7,567),(14,574),(6,583),(2,591),(1.8,602)],
                [(1.8,640),(4,653),(6,673),(8,701),(4,716)],
                [(1.2,746),(7,761),(4,773),(2,784)],
                [(.4,814),(5,823),(3,837)],
                [(1,859),(7,872),(4,900),(7,921),(3,942),(.31,947)],
                [(.4,970),(3,975),(6,995),(3,1014),(6,1032),(.35,1043)],
                [(3,1072),(7,1088),(4,1107),(6,1112)]]
        last = None
        for i,row in enumerate(runs):
            if i not in (3,9):
                x,z,w,k = gates[i-(i>3)]
                self.gate(x,z,w,k)
                row.append((x,z-w/2))
            if last is not None:
                row.insert(0,last)
            last = (x,z+w/2) if i not in (3,9) else None
            for j,(u,v) in enumerate(zip(row,row[1:])):
                hedge = i in (0,1,6,8,9) and j%4!=3 and min(u[0],v[0])>1.2
                rail = i==2
                mat = 'hedge' if hedge else 'metal' if rail else 'brick_dark'
                h = (2.3+.45*sin(j*1.61)) if hedge else 2.8 if rail else (1.65 if i in (3,4) else 2.48)
                if rail:
                    self.fence(u,v,1.1,'brick_dark',.44)
                    a = atan2(*(np.subtract(v,u)[::-1]))
                    for p in np.linspace(u,v,ceil(np.linalg.norm(np.subtract(v,u))/.21)):
                        y = self.y(*p)
                        self.box(*p,.055,.055,a,y+1,y+h,'steel',0x594f41)
                    self.wall(u,v,.12,self.y(*u),self.y(*v)+h,11)
                else:
                    self.fence(u,v,h,mat,1.42 if hedge else .43)
                if hedge:
                    self.fence(np.subtract(u,[1,0]),np.subtract(v,[1,0]),h+.42,'hedge',1.07,0xb1b99b)
        # Tidal sluice with an iron screen above each timber leaf.
        for j in range(9):
            z = 601.4+4.95*j
            x = 1.8+2.7*sin(pi*j/8)
            r = .69 if j%2==0 else .36
            self.box(x,z,2*r,2*r,.1,-7,1.23,'brick_dark')
            self.box(x,z,2*r+.17,2*r+.17,.1,1.23,1.46,'sandstone')
            self.box(x,z,2*r+.1,2*r+.1,.1,-3.6,-3.29,'granite')
            self.wall((x,z),(x,z),r+.08,-7,1.46,9)
            if j:
                mid = (np.array(prev)+[x,z])/2
                angle = atan2(z-prev[1],x-prev[0])
                self.box(*mid,5.1,.35,angle,-6.4,-.6,'planks',0x928680)
                for b in (-5.75,-3.54,-1.83,-.74,.52):
                    self.box(*mid,5.12,.47,angle,b,b+.22,'rust')
                for k in range(1,13):
                    p = np.array(prev)+(np.array([x,z])-prev)*k/13
                    self.box(*p,.055,.055,angle,-6,.54,'steel')
                self.wall(prev,(x,z),.24,-6.4,.74,11)
                self.ledge(prev,(x,z),.74,.24)
                self.plats.append((np.array([prev[0],.74,prev[1]])*M,np.array([x,.74,z])*M,
                                   .235*M,.22*M,1,(0,0,0)))
            prev = (x,z)

    def planting(self):
        # The six original greens on the rim. Keep walks, playing surfaces,
        # house plots, car lanes and quest furniture clear.
        im = (self.surf&7)!=3
        marks = []
        for k,q,i in routes(self.s):
            if q[:,0].min()<130 or q[:,1].min()<100:
                marks.append(g.LineString(q).buffer(1.45 if k==b'WPNT' else 3.2))
        th = np.frombuffer(self.s[b'THNG'],THING)
        for r in th[(th['far']>0)&((th['p'][:,0]<135*M)|(th['p'][:,2]<95*M))]:
            x,y,z = r['p']/M
            if y<-10 or x<0 or z<0 or z>1130 or x>800:
                continue
            rad = self.mesh[r['mesh']]['r']*float(r['scale'])/4096/M
            if .25<rad<13:
                marks.append(g.Point(x,z).buffer(min(4,rad)))
        ring = np.frombuffer(self.s[b'RING'],'<f4').reshape(-1,2)/M
        from web.trc import PRISM
        for row in np.frombuffer(self.s[b'PRSM'],PRISM):
            q = ring[row['first']:][:row['count']]
            if len(q)>2 and (q[:,0].min()<130 or q[:,1].min()<95):
                marks.append(g.Polygon(q))
        safe = g.STRtree(marks)
        dist = nd.distance_transform_edt(~im)*B/4
        seen = []
        for path in [[(8,107),(32,105),(70,126),(117,121)],[(2,166),(27,167),(45,147)],
                     [(7,230),(28,246),(33,279),(5,302)],[(2,578),(30,572),(66,558),(103,541)],
                     [(1,663),(38,670),(88,658)],[(4,754),(12,762)],[(4,826),(8,833)],
                     [(6,865),(13,902),(8,938)],[(2,977),(7,1004),(4,1034)],[(5,1078),(9,1102)],
                     [(173,5),(191,39),(180,68)],[(286,4),(282,24)],[(375,6),(411,22),(445,13)],
                     [(521,4),(503,33),(531,66)],[(562,2),(595,37),(574,83)],[(665,2),(681,33)],[(708,5),(713,51)]]:
            for pt in W.curve(path,3):
                for _ in range(3):
                    x,z = pt+[self.rng.uniform(-10,10),self.rng.uniform(-9,9)]
                    if x<1 or z<1 or dist[int(x*4/B),int(z*4/B)]<1.55:
                        continue
                    if len(safe.query(g.Point(x,z),predicate='dwithin',distance=1.6)):
                        continue
                    if any((x-u)**2+(z-v)**2<20 for u,v in seen):
                        continue
                    seen.append((x,z))
                    self.tree(x,z,self.rng.uniform(7,13),550<z<695)
        print('trees inside',len(seen))
        # The cottages face the A37. Gardens run back into the plots.
        for i in range(4):
            self.house(458.5+i*.38,-6.1-9.3*i,8.6,7.2,pi*.515,'cottage',i)
        self.allotments((415,-16,60,28,-.035),8,2)
        for path in [[(534,8),(527,-7),(538,-28),(567,-40)],[(605,7),(593,-17),(574,-39)],
                     [(272,3),(293,-21),(323,-32)],[(187,7),(181,-8),(153,-28)],
                     [(388,6),(382,-6),(379,-17),(383,-36)],[(650,3),(638,-12),(610,-30)],
                     [(452,4),(451,-22),(450,-40)]]:
            for p,q in zip(path,path[1:]):
                self.fence(p,q,1.48)
            for p in W.curve(path,7):
                if p[1]<-2:
                    self.tree(p[0]-2,p[1],self.rng.uniform(6.2,11.6))

    def ground(self):
        # The first bends have the town's own asphalt, kerbs and grass.
        # Stagger the join behind the hedges.
        b = self.bank
        z = np.arange(1,1119,7)
        border = g.Polygon([(0,1),*zip(-19-8*np.sin(z/21)-5*np.cos(z/13),z),(0,z[-1])])
        grass = border.difference(b.pavement).difference(g.box(-40,590,0,661))
        band = g.box(-54,150,0,1115)
        shapes = [b.road.intersection(band),b.pavement.difference(b.road).intersection(band),
                  grass.difference(self.paths),self.paths]
        for tri,mat in zip(W.cut(self.land,shapes,.087),['asphalt_old','paving','grass','yorkstone']):
            centre = np.rint(tri.mean(1)[:,::2]/48)*48
            for x,z in np.unique(centre,axis=0):
                p = tri[(centre==[x,z]).all(1)]
                if mat!='grass':
                    p[:,:,1] += (.062 if mat=='paving' else 0)
                p = np.rint((p-[x,0,z])*FLIP*M)
                n = np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0])
                ok = abs(n[:,1])>0
                p,n = p[ok],n[ok]
                if not len(p):
                    continue
                down = n[:,1]<0
                p[down] = p[down,::-1]
                n[down] *= -1
                v = np.zeros(p.shape[:2],VERTEX)
                v['p'],v['m'],v['ao'],v['uv'][:,:,0] = p,MAT[mat],255,65535
                v['n'] = np.rint(n*127/np.linalg.norm(n,axis=1)[:,None])[:,None]
                self.put(self.model([v],1800),x,0,z,reach=1800)

    def write(self):
        s,h = self.s,self.h
        for (x,z),m in self.draw.items():
            v,i,_ = m.finish(1.)
            self.put(self.model([v[i.reshape(-1,3)]],870),x,0,z,reach=870)
        chunks = np.frombuffer(s[b'CHNK'],CHNK).copy()
        spans = np.frombuffer(s[b'GDS3'],'<u4').reshape(-1,2).copy()
        free = np.flatnonzero(spans[:,1]==0)
        rows = defaultdict(list)
        for r in self.things:
            j = r['mesh']
            m = self.mesh[j] if j<h[4] else self.new[j-h[4]]
            size = float(r['scale'])/4096
            p = m['c']*size
            p[::2] = p[::2]@orient(r['yaw']*(tau/65536))
            p += r['p']
            k = free[np.linalg.norm(chunks['c'][free][:,::2]-p[::2],axis=1).argmin()]
            rows[k].append(r)
            c = chunks[k]
            c['pad'] = max(c['pad'],ceil(np.linalg.norm(p-c['c'])+m['r']*size-c['r']))
        ordered = []
        for k,group in rows.items():
            spans[k] = len(s[b'THNG'])//32+len(ordered),len(group)
            ordered.extend(group)
        s[b'THNG'] += np.array(ordered,THING).tobytes()
        s[b'PNAM'] += b''.join(('west_%03d'%i).encode()+bytes(1) for i in range(len(self.new)))
        s[b'BODY'] += bytes(len(self.new)*bodies.BODY.itemsize)
        s[b'MESH'] = np.concatenate([self.mesh[:h[4]],np.array(self.new,MESH),self.mesh[h[4]:]]).tobytes()
        chunks['mesh'] += len(self.new)
        h[4] += len(self.new)
        s[b'VERT'],s[b'INDX'] = b''.join(self.vs),b''.join(self.ix)
        s[b'CHNK'],s[b'GDS3'] = chunks.tobytes(),spans.tobytes()
        decks = int(np.frombuffer(s[b'SHIP'],'<u4')[0])
        cut = len(s[b'PLAT'])-decks*PLAT.itemsize
        s[b'PLAT'] = s[b'PLAT'][:cut]+np.array(self.plats,PLAT).tobytes()+s[b'PLAT'][cut:]
        s[b'WALL'] += np.array(self.walls,bodies.WALL).tobytes()
        s[b'LAMP'] += np.array(self.lights,'<f4').tobytes()
        s[b'CLMB'] += np.array(self.solids,SOLID).tobytes()
        s[b'STEP'] += np.array(self.steps,FACE).tobytes()
        # Supplementary grips have their own directory. Main HOLD indices stay put.
        grips = np.concatenate([np.frombuffer(s[b'WGRP'],holds.HOLD),np.array(self.grips,holds.HOLD)])
        x,z = np.maximum(0,((grips['a']+grips['b'])[:,::2]/8192).astype(int)).T
        cell = z*256+x
        order = np.argsort(cell,kind='stable')
        s[b'WGRP'] = grips[order].tobytes()
        s[b'WGCL'] = np.searchsorted(cell[order],np.arange(256*256+1)).astype('<u4').tobytes()
        print('west models',len(self.new),'things',len(ordered),'spans',len(rows),'vertices',self.nv-len(self.vertex),
              'plates',len(self.plats),'walls',len(self.walls),'lights',len(self.lights),'solids',len(self.solids),'steps',len(self.steps))


def fit(old,new):
    h,o,s = addcar.load(str(old/'city.trc'))
    assert old.resolve()!=new.resolve() and b'west_000\0' not in s[b'PNAM']
    town = Town(h,s)
    town.gardens()
    town.boundary()
    town.planting()
    town.ground()
    town.write()
    new.mkdir(parents=True,exist_ok=True)
    addcar.save(str(new/'city.trc'),h,o,s)


if __name__=='__main__':
    fit(*map(Path,sys.argv[1:]))
