"""run.py fit_x_north OLD NEW. The streets between Kingsmere and Beacon Hill.

Positions on the survey are blocks. Work in metres from the town's SW corner
except at the boundary with houses (blocks, city units up) and the file.
"""
from pathlib import Path
from collections import defaultdict, Counter
import math
import sys

import numpy as np
import shapely as g
from scipy.interpolate import CubicSpline
from scipy.ndimage import map_coordinates, gaussian_filter1d
from scipy.spatial import cKDTree

import addcar
import beacon_line as L
import beacon_land as land
import beacon_works as W
import bodies
import houses
import holds_routes as grip
import pack
from fit_climb import SOLID, FACE
from fit_m_land import packed, CENTRE, FLIP
from fit_m_tower import HOLD, PLAT
from kit import strokes
from mesh import MAT

M, B = L.M, L.B
O = np.array(L.SUMMIT)*B
FOOT = L.FOOT_Z+O[1]
E = np.array([1., 0.])
N = np.array([0., 1.])
STONE, IRON, WHITE = W.STONE, W.IRON, W.WHITE
INK = 'gloss', 0x342e1e
GREEN = 'gloss', 0x374b1d

# surveyed connections on Foot Bank, then control points, in blocks
LANES = [
    ('ROOK LANE', 'cottage', [(36,524.3),(36,533),(29,546),(23,561),(27,575),(43,583),(60,592),(63,609)]),
    ('MILK FOLD', 'semi', [(90.15,524.3),(87,531),(77,538),(64,540),(56,547),(53,556)]),
    ('LIME BANK', 'terrace', [(120,524.3),(120,533),(124,543),(138,553),(153,556),(161,562)]),
    ('BECK END', 'cottage', [(204.2,524.3),(203,530),(198,535),(192,535)]),
    ('QUARRY ROW', 'terrace', [(258.65,524.3),(262,530),(270,533),(272,540),(268,548)]),
    ('ASH GARDENS', 'semi', [(332.3,524.3),(336,530),(344,536),(347,546),(343,557),(334,564)]),
    ('SALT ROAD', 'semi', [(383,524.3),(383,535),(389,549),(399,560),(400,574),(390,585),(384,596),(388,605)]),
    ('FOX CROFT', 'cottage', [(418.5,524.3),(416,530),(411,536),(411,545)]),
    ('GULL RISE', 'cottage', [(475.5,524.3),(474,534),(466,541),(461,550),(464,562)]),
    ('KILN CLOSE', 'semi', [(124,543),(119,551),(117,562),(124,569),(138,570)]),
    ('MARTIN WAY', 'terrace', [(399,560),(408,562),(421,561),(429,566),(432,576),(426,583)]),
    ('WEAVERS ROW', 'terrace', [(27,575),(20,577),(14,582),(13,591)])]


def left(d):
    return np.array([-d[1], d[0]])


def xyz(p, y):
    return W.xyz(p[..., 0], y, p[..., 1])


def box(a, b, c, d):
    return g.box(a*B, b*B, c*B, d*B)


def ring(p, d, w, depth):
    x, z = d*w/2, left(d)*depth/2
    return np.array([p-x-z, p+x-z, p+x+z, p-x+z])


def station(p):
    s = np.r_[0., np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    curve = CubicSpline(s, p, bc_type='natural')
    q = curve(np.linspace(0, s[-1], math.ceil(s[-1]*2)+1))
    return q, np.r_[0., np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]


def raster(poly, spacing, low, shape):
    a, b, c, d = np.array(poly.bounds)/spacing-np.tile(low, 2)
    x = np.arange(max(0, int(a)), min(shape[0], int(c)+1))
    z = np.arange(max(0, int(b)), min(shape[1], int(d)+1))
    i, j = np.nonzero(g.contains_xy(poly, (x[:, None]+low[0])*spacing, (z+low[1])*spacing))
    return x[i], z[j]


class Bank(W.Works):
    def __init__(self, s):
        super().__init__(None)
        self.old = np.frombuffer(s[b'HGHT'], '<i2').reshape(2049,2049)
        self.grid = np.frombuffer(s[b'HILL'], '<f4', offset=32).reshape(2049,1025).copy()
        self.face_map = np.frombuffer(s[b'SURF'], 'u1').reshape(4096,4096).copy()
        self.mask = np.zeros((961,257), 'u1')
        self.oaks = []
        self.street_props, self.plats, self.paths, self.plots, self.trees = [], [], [], [], []
        self.front = Fronts(self)
        self.rng = np.random.default_rng(197903)
        self.road = g.LineString(L._road[int(L.START):,:2]+O)
        self.paths_up = g.MultiLineString([p+O for p in L.PATHS.values()])
        self.beck = g.MultiLineString([np.column_stack((x,z))+O for x,z,*_ in land.becks()])
        self.wires = g.MultiLineString([np.array([L.place(*q), a])*B for q,a in
                                         [(L.CABLE,(293.5,401)), (L.ZIP,L.ZIP_FOOT)]])
        self.protect = g.union_all([self.road.buffer(6.1),self.beck.buffer(4.5),
                                     self.paths_up.buffer(3),self.wires.buffer(12)])
        g.prepare(self.protect)
        self.foot = g.transform(W.foot(), lambda p:p+O)
        self.reserved = [box(162,512,191,533),box(281,512,311,522),box(388,512,410,522),
                         box(349,512,375,521),box(222,512,250,522),box(425,512,446,521)]
        self.lanes = []
        self.used = []
        self.foundations = []
        self.max_grade = 0.
        self.walkers = cKDTree(np.frombuffer(s[b'WPNT'],'<u2').reshape(-1,4)[:,:2]*8./M)
        self.fittings = cKDTree(np.frombuffer(s[b'THNG'],pack.THING)['p'][:,::2]/M)

    def height(self, p):
        q = np.asarray(p)
        uv = (q.reshape(-1,2)/(B/2)).T
        y = map_coordinates(self.grid, uv-[[0],[1024]], order=1, mode='nearest', output=float)
        i = uv[1]<1024
        if i.any():
            y[i] = map_coordinates(self.old, uv[:,i], order=1, mode='nearest', output=float)
        return (y/M).reshape(q.shape[:-1])

    def cover(self, poly, kind):
        self.face_map[raster(poly, B/4, (.5,.5), self.face_map.shape)] = kind

    def clear(self, poly, code=1):
        ix = raster(poly, B/2, (0,1024), self.mask.shape)
        self.mask[ix] = np.maximum(self.mask[ix], code)

    def prop(self, name, p, d=E, scale=1., tint=0xffffffff, far=240, y=None, lean=0):
        if y is None:
            y = self.height(p)
        self.street_props.append((name, xyz(p,y), math.atan2(d[1],d[0]), scale, tint, far, lean))

    def brick(self, p, d, w, depth, low, high, mat, hard=True):
        self.block(*xyz(p,low), w, high-low, depth, mat, hard, math.atan2(d[1],d[0]))

    def post(self, p, y, top, r=.05, mat=IRON):
        a, b = xyz(p,y), xyz(p,top)
        self.pole(a,b,r,mat,6)
        self.wall(a,b,r,y,top,267)

    def platform(self, p, d, w, depth, y, thick):
        self.plats.append((xyz(p-d*w/2,y)*M, xyz(p+d*w/2,y)*M, depth*M/2, thick*M, 1, (0,0,0)))

    def railings(self, a, b, tall, width, mat, cope=None):
        # Short sections sit on their own footings, even on a steep bank.
        d = b-a
        run = np.linalg.norm(d)
        if run<.1:
            return
        d /= run
        p = np.linspace(a,b,math.ceil(run/1.85)+1)
        h = self.height(p)
        for x,z,y,v in zip(p,p[1:],h,h[1:]):
            top = (y+v)*.5+tall
            w = np.linalg.norm(z-x)
            self.brick((x+z)/2,d,w,width,min(y,v)-.32,top,mat,False)
            if cope:
                self.brick((x+z)/2,d,w,width+.06,top,top+.065,cope,False)
                top += .065
            self.wall(xyz(x,top),xyz(z,top),width*.5,min(y,v)-.32,top,
                      15 if mat[0].startswith('hedge') else 10 if mat[0]=='planks' else 8)
            self.platform((x+z)/2,d,w,width,top,tall)

    def pave(self, poly, mat, rise, kind, kerb=False):
        # Cut on both axes so even the centre of a bend follows the surveyed heights.
        if poly.is_empty:
            return
        self.cover(poly,kind)
        step = 1.55
        lo, hi = np.array(poly.bounds).reshape(2,2)
        x,z = [np.arange(a-step,b+step,step) for a,b in zip(lo,hi)]
        tiles = g.box(x[:,None],z,x[:,None]+step,z+step).ravel()
        g.prepare(poly)
        pieces = g.intersection(tiles[g.intersects(poly,tiles)],poly)
        tri = g.constrained_delaunay_triangles(pieces)
        p = g.get_coordinates(tri).reshape(-1,4,2)[:,:3]
        self.face(xyz(p,self.height(p)+rise),mat,1)
        if kerb:
            for loop in g.get_parts(g.boundary(poly)):
                a = g.get_coordinates(g.segmentize(loop,1.4))
                q = xyz(a,self.height(a)+rise)
                self.face(W.strip(q,q-.29*W.Y), 'kerb')
                self.face(W.strip(q-.29*W.Y,q), 'kerb')

    def roads(self):
        deck, samples, levels = [], [], []
        for name,style,ctrl in LANES:
            p, s = station(np.array(ctrl)*B)
            # Ease the grade on the fall behind the old embankment. A branch
            # takes its level from the parent street at the fork.
            y = gaussian_filter1d(self.height(p), 19)
            if ctrl[0][1]<525:
                start = self.height(p[0])
            else:
                k = np.linalg.norm(np.concatenate(samples)-p[0],axis=1).argmin()
                start = np.concatenate(levels)[k]
            y += (start-y[0])*L.smooth(1-s/27)
            for i in range(1,len(y)):
                limit = .157*(s[i]-s[i-1])
                y[i] = np.clip(y[i],y[i-1]-limit,y[i-1]+limit)
            self.max_grade = max(self.max_grade,max(abs(np.diff(y)/np.diff(s))))
            samples.append(p)
            levels.append(y)
            self.lanes.append((name,style,p,s))
            deck += [g.LineString(p).buffer(2.75),g.Point(p[-1]).buffer(5.55)]
        self.deck = g.union_all(deck).buffer(2.2).buffer(-2.2).simplify(.055)
        self.walk = self.deck.buffer(1.65)
        # Make the bank meet each pavement, with room for a verge.
        q = np.indices(self.mask.shape).transpose(1,2,0)*B/2+[0,512*B]
        dist,ix = cKDTree(np.concatenate(samples)).query(q)
        near = (dist<20)&(q[:,:,1]>FOOT+3.5)
        p, d = q[near], dist[near]
        old = self.height(p)
        hard = g.union_all([self.road.buffer(5.5),self.beck.buffer(3.6),self.paths_up.buffer(1.55)])
        margin = g.distance(g.points(p),hard)
        f = L.smooth((19-d)/12)*L.smooth((p[:,1]-FOOT-3.5)/2.2)*L.smooth(margin/3.)
        grid = self.grid[:961,:257]
        grid[near] = (old+(np.concatenate(levels)[ix[near]]-old)*f)*M
        self.mask[(dist<12)|near] = 1
        self.mask[dist<5.1] = 3
        self.reach = 1100
        self.pave(self.deck.difference(self.foot), W.TAR, .065, 8)
        self.pave(self.walk.difference(self.deck.union(self.foot)), 'paving', .186, 1, True)
        self.occupied = self.foot.union(self.walk)
        self.free = g.union_all([self.occupied.buffer(.45),self.protect,*self.reserved])
        g.prepare(self.free)
        print('streets',len(LANES),'metres',round(sum(a[-1] for *_,a in self.lanes)),
              'grade',round(self.max_grade,3))


    def lots(self):
        # Short runs rather than a street-length block. The open end of
        # every back garden has a passage to its own pavement.
        roads = list(self.lanes)
        for a,b in [(40,85),(95,115),(125,161),(185,200),(208,247),(265,324),(338,378),(389,413),(422,469)]:
            p,s = station(np.array([[a*B,FOOT],[b*B,FOOT]]))
            roads.append(('FOOT BANK','terrace' if a in (40,125,265,338) else 'semi',p,s))
        for name, style, p, s in roads:
            for side in (-1,1):
                at = self.rng.uniform(6,10) if name=='FOOT BANK' else self.rng.uniform(14,21)
                while at<s[-1]-4:
                    kind = style
                    if at>s[-1]*.71 and self.rng.random()<.56:
                        kind = 'cottage'
                    width = self.rng.uniform(9.4,12.4) if kind=='semi' else self.rng.uniform(6.1,8.1)
                    count = self.rng.integers(2,4) if kind=='terrace' else 1
                    w = width*count
                    deep = self.rng.uniform(6.3,8.3)
                    back = self.rng.uniform(4.9,10.6)
                    front = self.rng.uniform(6.6,8.4) if kind=='terrace' else self.rng.uniform(7.6,10.2)
                    if name=='FOOT BANK' and side==-1:
                        back = min(back,25.3-deep-front)
                    i = min(len(p)-1,np.searchsorted(s,at))
                    d = p[min(i+5,len(p)-1)]-p[max(i-5,0)]
                    d = side*d/np.linalg.norm(d)
                    n = left(d)
                    c = p[i]+n*front
                    length = deep+back
                    lot = g.Polygon(ring(c+n*(length-1.65)/2,d,w+3.35,length+1.65))
                    if (not g.intersects(self.free,lot) and lot.bounds[1]>513.1*B and
                            lot.bounds[0]>7*B and lot.bounds[2]<480*B and
                            all(not lot.intersects(a) for a in self.used)):
                        corners = ring(c+n*deep/2,d,w,deep)
                        h = self.height(corners)
                        if np.ptp(h)<4.2 and abs(h[0]-h[1])/w<.235:
                            self.used.append(lot)
                            self.plots.append((name,kind,c,d,width,deep,back,front,int(count)))
                            at += w+self.rng.uniform(3.7,6.4)
                            continue
                    at += self.rng.uniform(2.2,4.4)
        print('plots',Counter(a[0] for a in self.plots))
        assert self.plots
        self.benches_for_houses()
        for lot in self.used:
            self.clear(lot.buffer(3))
        self.reach = 1200
        self.builder = houses.Builder(self.front, lambda u,v:self.height(np.array([u,v])*B)*M)
        for plot in self.plots:
            self.built(*plot)

    def benches_for_houses(self):
        # Grade the access and the house together. Keep each front pitched
        # along its street. Share cut and fill where neighbouring banks meet.
        grid = self.grid[:961,:257]
        target = np.zeros_like(grid,dtype=float)
        weight = np.zeros_like(target)
        from scipy.ndimage import distance_transform_edt
        free = np.ones_like(grid,dtype=bool)
        free[raster(self.occupied.union(self.protect),B/2,(0,1024),grid.shape)] = False
        margin = distance_transform_edt(free)*B/2
        for name,kind,c,d,width,deep,back,front,count in self.plots:
            n = left(d)
            half = width*count/2
            setback = front-4.25
            toe = c-n*setback
            low = self.height(toe)
            grade = np.clip((self.height(toe+2*d)-self.height(toe-2*d))/4,-.105,.105)
            rise = np.clip((self.height(c+n*deep)-low)/(deep+setback),-.16,.16)
            sample = ring(c+n*((deep+back-setback)/2),d,width*count+16,deep+back+setback+12)
            ix = raster(g.Polygon(sample),B/2,(0,1024),grid.shape)
            p = np.stack(ix,1)*(B/2)+[0,512*B]
            x,z = (p-c)@d,(p-c)@n
            r = np.maximum(abs(x)-half-1.75,np.maximum(z-deep-back,-z-setback))
            factor = L.smooth(1-r/5)
            w = factor*(1+np.maximum(-r,0))
            target[ix] += (low+x*grade+(z+setback)*rise)*w
            weight[ix] += w
        i,j = np.nonzero(weight)
        p = np.column_stack((i,j))*(B/2)+[0,512*B]
        move = L.smooth(margin[i,j]/2.35)*np.minimum(weight[i,j],1)
        move *= L.smooth((p[:,1]-512*B)/3)
        grid[i,j] += (target[i,j]/weight[i,j]*M-grid[i,j])*move
        self.mask[i,j] = np.maximum(self.mask[i,j],1)

    def built(self,name,kind,c,d,width,deep,back,front,count):
        n = left(d)
        w = width*count
        levels = 1 if kind=='cottage' and self.rng.random()<.38 else 2
        seed = int(self.rng.integers(1,1<<27))

        for i in range(count):
            centre = c+(i-(count-1)/2)*width*d
            p = ring(centre+n*deep/2,d,width,deep)
            # Steps follow the actual house_door cells chosen by the town.
            edge = self.height(p[:2])
            base = max(edge)+.23
            low = self.height(p).min()-.5
            marks = 's'+('p' if i<count-1 else 'y')+'y'+('p' if i else 'y')
            h = self.builder.plan(houses.House((p/B).tolist(),marks,kind,levels,base*M,seed+i))
            self.reach = 1300
            start = len(self.front.grids)
            self.builder.raise_(h)
            self.solids.append((p,low,(h.top-80)/M))
            self.foundations.append((p,low))
            # Stone at the foot where the ground falls away.
            for j in range(4):
                a,b = p[j],p[(j+1)%4]
                normal = -left((b-a)/np.linalg.norm(b-a))
                if marks[j]=='p':
                    continue
                self.face(W.strip(xyz(np.array([a,b])+normal*.018,low),
                                  xyz(np.array([a,b])+normal*.018,base)), W.DRY,
                          toward=xyz(normal,0))
                y = (h.top-70)/M
                if j in (0,2):
                    over = .17*B
                    out = np.array([a,b])+normal*over
                    y -= over*dict(cottage=.95,terrace=.74,semi=.6)[kind]
                    for segment in np.array_split(np.linspace(0,1,2*math.ceil(width/8)+1)[:-1],math.ceil(width/8)):
                        a0 = out[0]+(out[1]-out[0])*segment[0]
                        b0 = a0+(out[1]-out[0])/math.ceil(width/8)
                        self.grip(xyz(a0,y),xyz(b0,y),normal,grip.LEDGE,grip.TOP)
            self.reach = 140
            for f,grid in zip(self.front.fronts[start:],self.front.grids[start:]):
                if np.dot(f['along'],d)<.999:
                    continue
                for col in np.flatnonzero(grid==houses.INDEX['house_door']):
                    door = f['o'][::2]/M+d*(col+.5)*float(f['cell'][0])/M
                    self.stoop(door,d,base,front)
            pipe = p[0]+d*.21-n*.13
            y = self.height(pipe)
            top = h.crown/M
            self.pole(xyz(pipe,y-.07),xyz(pipe,top),.065,IRON,6)
            self.grip(xyz(pipe,y+.14),xyz(pipe,top),-n,grip.PIPE,grip.SOUND|grip.TOP)
        self.garden(c,d,w,deep,back,front)

    def stoop(self,p,d,base,front):
        out = -left(d)
        height = base-self.height(p+out*.84)
        count = max(1,min(int((front-4.6)/.31),math.ceil(height/.165)))
        for i in range(count):
            length = .86 if not i else .31
            dist = .43 if not i else .86+(i-.5)*.31
            a = p+dist*out
            y = base-i*.17
            if y<=self.height(a)+.025:
                break
            self.brick(a,d,1.38,length,min(y-.25,self.height(a)-.23),y,
                       ('yorkstone',0xd7dce0))
            self.platform(a,d,1.38,length,y,.12)

    def garden(self,c,d,w,deep,back,front):
        n = left(d)
        # Two open passages. The shed and line stay on the far side.
        r = c+n*(deep+back-.45)
        a,b = r-d*(w/2+1.15),r+d*(w/2+1.15)
        mat = self.rng.choice(['hedge','planks','hedge_privet'])
        fence = mat, int(self.rng.choice([0xbacfca,0xcdd5df,0xe3eed5])) if mat!='planks' else 0x7799b1
        self.reach = 400
        self.railings(a,b,self.rng.uniform(.91,1.46),.44 if mat!='planks' else .11,fence)
        self.railings(a,a-n*(back+deep*.52),1.08,.13,('planks',0x8c9da9))
        if self.rng.random()<.71:
            self.shed(a+d*2.06-n*1.78,d)
        if w>8 or self.rng.random()<.4:
            self.washing(r+d*(w/2-.12)-n*2.3,-d,min(w-3.7,4.7))
        if self.rng.random()<.65:
            self.prop('bin_street',c-d*(w/2+.68)-n*.32,d,scale=.88,far=95)
        if self.rng.random()<.78:
            self.tree(b-d*.75-n*.85,.62)
        if front>7.8:
            self.railings(c-d*(w/2+1.17)+n*.38,c-d*(w/2+1.17)-n*1.56,
                          .68,.34,W.DRY,STONE)
        x = c+d*(w/2+.82)
        self.paths.append(np.array([c+n*(deep+1.18),x+n*(deep+1.18),x-n*(front-3.65)]))

    def tree(self,p,size):
        self.prop(self.rng.choice(['tree_a','tree_b','tree_c']),p,
                  np.array([math.cos(p[0]),math.sin(p[0])]),size,far=880,y=self.height(p)-.13)
        self.trees.append(p)

    def shed(self,p,d):
        n = left(d)
        h = self.height(ring(p,d,2.4,1.84))
        y = h.max()+1.78
        self.brick(p,d,2.4,1.84,h.min()-.18,y,('planks',0x7593ac))
        self.brick(p,d,2.62,2.07,y,y+.13,('felt',0x838b71))
        self.brick(p-d*.48-n*.933,d,.78,.055,y-1.78,y-.08,('planks',0x696946),False)
        self.brick(p+d*.55-n*.936,d,.75,.05,y-.91,y-.32,W.GLASS,False)
        self.brick(p+d*.55-n*.97,d,.04,.04,y-.91,y-.32,W.OAK,False)
        self.grip(xyz(p-d*1.28-n,y+.13),xyz(p+d*1.28-n,y+.13),-n)

    def washing(self,p,d,length):
        q = p+d*length
        y = self.height(np.array([p,q]))+1.98
        for a,v in zip([p,q],y):
            self.post(a,v-2.25,v+.12,.036)
        a,b = xyz(p,y[0]),xyz(q,y[1])
        self.pole(a,b,.011,W.WHITE,4)
        self.grip(*((a,b) if y[0]>=y[1] else (b,a)),(0,0),grip.LINE,0)
        for i in np.arange(.32,length-.24,.68):
            m = p+d*i
            k = y[0]+(y[1]-y[0])*i/length
            self.brick(m,d,.57,.024,k-self.rng.uniform(.56,1.06),k,
                       ('fabric',int(self.rng.choice([0xffffff,0x9a877b,0x7374cb,0xb5806a]))),False)


    def sign(self,p,d,words,wide=2.1,bottom=.79,high=.36,mat=INK):
        # Letter strokes are real geometry. With east to the right, read from the south.
        y = self.height(p)+bottom
        for side in (-1,1):
            q = p+d*wide*.386*side
            self.post(q,self.height(q)-.2,y+.12,.05)
        self.brick(p,d,wide,.12,y,y+high,mat)
        n = left(d)
        self.reach = 110
        for k,line in enumerate(words):
            size = min(.192,high/len(words)*.60)
            paths,w = strokes(line,size)
            if w>wide-.17:
                size *= (wide-.17)/w
                paths,_ = strokes(line,size)
            a = np.concatenate([q[:-1] for q in paths])
            b = np.concatenate([q[1:] for q in paths])
            v = (b-a)*(.089*size)/np.linalg.norm(b-a,axis=1)[:,None]
            side = np.column_stack((-v[:,1],v[:,0]))
            q = np.stack([a-v-side,b+v-side,b+v+side,a-v+side],1)
            base = y+high*(1-(k+.5)/len(words))-size/2
            self.face(xyz(p-n*.071+d*q[:,:,:1],base+q[:,:,1]),WHITE,toward=xyz(-n,0))

    def street_life(self):
        import cars
        for name,style,p,s in self.lanes:
            signed = False
            for j,at in enumerate(np.arange(11,s[-1]-5,12.5)):
                i = np.searchsorted(s,at)
                d = p[i+1]-p[i-1]
                d /= np.linalg.norm(d)
                n = left(d)*(-1 if j%2 else 1)
                q = p[i]+n*3.22
                if self.deck.distance(g.Point(q))<.3 or self.protect.intersects(g.Point(q)):
                    continue
                self.reach = 310
                if not signed:
                    self.sign(q+n*1.57,d,[name],2.42)
                    signed = True
                if j%3==0:
                    W.lamp(self,*xyz(q,self.height(q)+.18))
                elif j%3==1 and at+12<s[-1]:
                    v = p[i]+n*1.49
                    t = left(d)
                    dy = self.height(np.array([v+d*1.42,v-d*1.42,v+t*.81,v-t*.81]))
                    lean = cars.lean(((dy[0]-dy[1])/2.84,(dy[2]-dy[3])/1.62))
                    tint = int(self.rng.choice([0xff453398,0xff72321a,0xff404239,0xffbdc2cf,0xff4d6941]))
                    self.prop(self.rng.choice(['hatch80','hatch90','saloon']),v,t,
                              tint=tint,y=self.height(v)+.075,far=330,lean=lean)

    def gate(self):
        # Centre on the surveyed road, between the cross street and the first bend.
        p = np.array([L.ROAD_FOOT[0]*B,FOOT+7.7])
        # A stone apron, flush with the counter, cut into the bank.
        centre = p-E*15.5+N*1.7
        apron = g.Polygon(ring(centre-N*1.78,E,8.3,7))
        i,j = raster(apron.buffer(4),B/2,(0,1024),self.mask.shape)
        pts = np.column_stack((i,j))*(B/2)+[0,512*B]
        blend = L.smooth(1-g.distance(g.points(pts),apron)/4)*L.smooth((pts[:,1]-FOOT-3.5)/2)
        self.grid[i,j] += (self.height(centre-N*5)*M-self.grid[i,j])*blend
        self.reach = 750
        self.pave(apron.difference(self.foot),'yorkstone',.083,1)
        for side in (-1,1):
            q = p+E*side*4.12
            y = self.height(q)
            for w,a,b,m in [(1.39,-.48,.32,STONE),(1.08,.32,2.83,W.DRY),
                            (1.25,2.83,3.02,W.LIME),(1.43,3.02,3.16,STONE),
                            (.88,3.16,3.42,W.DRY),(.67,3.42,3.6,W.LIME)]:
                self.brick(q,E,w,w,y+a,y+b,m)
            self.grip(xyz(q-E*.69-N*.71,y+3.16),xyz(q+E*.69-N*.71,y+3.16),-N)
            self.railings(q+E*.67*side,q+E*side*4.98+N*1.45,1.03,.54,W.DRY,W.LIME)
            # Folded back to the town, clear of both carriageways.
            d = np.array([.49*side,-.87172])
            a = q-N*.65-E*.48*side
            self.post(a,y-.32,y+2.18,.073)
            self.lights.append((*xyz(q,y+3.85),8.,1.,.78,.36,.84))
            self.brick(q,E,.39,.39,y+3.6,y+4.08,W.AMBER,False)
            self.brick(q,E,.55,.55,y+4.08,y+4.18,IRON,False)
            self.wall(xyz(a,y),xyz(a+d*3.44,y),.065,y+.19,y+1.92,11)
            for h in (.28,1.39,1.64):
                self.brick(a+d*1.72,d,3.44,.088,y+h,y+h+.068,IRON,False)
            for i in range(17):
                b = a+d*i*.214
                top = y+1.82+.29*(i/16-.5)**2
                self.pole(xyz(b,y+.21),xyz(b,top),.025,IRON,5)
                self.pole(xyz(b,top),xyz(b,top+.105),.047,('gilt',0x719fcc),5)
        self.sign(p-E*8.45-N*1.9,E,['WELCOME TO','BEACON HILL','COUNTRY PARK'],3.54,.7,1.27,GREEN)
        # A shallow bus bay fans out of the eastbound kerb.
        q = p+E*21.5-N*4.2
        bay = g.Polygon([q-E*14-N*.12,q+E*14-N*.12,q+E*7+N*3.06,q-E*8+N*3.06])
        pad = bay.buffer(2.14).difference(bay.union(self.foot))
        self.pave(bay.difference(self.foot),W.TAR,.065,8)
        self.pave(pad,'paving',.18,1,True)
        self.occupied = self.occupied.union(bay).union(pad)
        for off,name in [(5.8,'bus_stop'),(-4.8,'bench_stone'),(.45,'bin_street')]:
            v = q+E*off+N*4
            self.prop(name,v,y=self.height(v)+.18)
        self.sign(q+N*6.1,E,['HILL GATE','TOWN CENTRE'],2.48,1.22,.69,GREEN)
        v = q+E*2.6+N*4
        y = self.height(v)+.18
        self.brick(v,E,.6,.59,y,y+.91,W.DRY)
        self.brick(v,E,.82,.72,y+.91,y+1.,STONE)
        self.brick(v,E,.55,.44,y+1,y+1.02,('chrome',0x9e876b),False)
        self.post(v+N*.264,y+.94,y+1.29,.05,'chrome')
        self.pole(xyz(v+N*.26,y+1.29),xyz(v,y+1.24),.039,'chrome')
        self.prop('phone_box',p-E*10.7-N*2.95,tint=0xff3633c5)
        self.hut(centre)
        for side in (-1,1):
            self.railings(p+E*side*5.55+N*2,p+E*side*6.7+N*7.2,1.08,.68,('hedge',0xd1dbbc))
        self.clear(box(164,526.4,192,537).difference(self.protect),2)
        self.clear(apron.union(bay).union(pad),3)
        for x,z in [(-10,5),(-18,8),(-22,-1),(-7,10),(10,4),(17,5),(29,4),(37,2),(-26,6)]:
            self.tree(p+E*x+N*z,self.rng.uniform(.81,1.17))
        # A ragged margin of bent grass along the bank.
        self.reach = 110
        a = p+self.rng.uniform([-28,2],[33,17],(1440,2))
        a = a[~g.contains_xy(self.occupied.buffer(1).union(self.protect).union(
            g.Point(p-E*15.5+N*1.7).buffer(4.7)),*a.T)]
        for i in range(4):
            q = a[i::4]
            base = xyz(q,self.height(q)-.064)
            tip = base+self.rng.uniform([-.17,.2,-.12],[.17,.51,.12],base.shape)
            r = self.rng.normal(0,.081,base.shape)*[1,0,1]
            for j in (-1,0,1):
                blade = np.stack((base-r*.39,base+r*.39,tip+j*r*1.9),1)
                self.face(blade,('grass',[0xd1f2ee,0xb7d1cb,0xcfefff,0xe4ede0][i]),up=True)

    def hut(self,p):
        h = self.height(ring(p,E,5.2,3.6))
        y = h.max()+.08
        self.reach = 550
        self.brick(p,E,5.2,3.6,h.min()-.35,y,W.DRY)
        self.brick(p,E,5.1,3.5,y,y+2.5,('planks',0x678879))
        self.brick(p-N*1.77,E,3.87,.1,y+.95,y+2.26,INK,False)
        self.brick(p-N*1.96,E,4.23,.48,y+.92,y+1.03,W.OAK)
        self.platform(p-N*1.96,E,4.23,.48,y+1.03,.11)
        for side in (-1,1):
            a = p+N*side*2.17
            self.face([xyz(a-E*2.94,y+2.43),xyz(a+E*2.94,y+2.43),
                       xyz(p+E*2.94,y+3.41),xyz(p-E*2.94,y+3.41)],'slate',2)
            b = p+E*side*2.55
            self.face([xyz(b-N*1.8,y+2.47),xyz(b+N*1.8,y+2.47),xyz(b,y+3.41)],
                      W.OAK,toward=xyz(E*side,0))
        for i in range(-4,5):
            q = p+E*i*.58-N*2.21
            self.brick(q,E,.58,1.18,y+2.21,y+2.37,WHITE if i%2 else W.RED)
            self.brick(q-N*.57,E,.58,.05,y+2.04,y+2.21,WHITE if i%2 else W.RED,False)
        self.sign(p-N*2.76,E,['TEA  AND  ICES'],3.03,2.44,.43,GREEN)
        self.prop('bench',p+E*4.3)
        self.brick(p-N*2.1,E,4.4,.58,y-.04,y+.12,W.LIME)
        # Earn its keep. Two flasks, paper cups and the day's chalk board.
        for dx in (-1.55,-1.29,.76,1.01,1.26):
            a = p+dx*E-1.96*N
            self.pole(xyz(a,y+1.04),xyz(a,y+(1.45 if dx<0 else 1.2)),
                      .102 if dx<0 else .057,W.RED if dx<0 else WHITE,8)
        self.sign(p+E*2.97-N*2.44,E,['HOT TEA','35 P','ICED BUN','40 P'],1.05,.26,1.16)


    def groves(self):
        from hill_trees import FORMS
        # Bring the woodland into town through gaps in the masonry. Avoid
        # loading gates, existing walking lines, and the lawns used for play.
        old_wall = [g.LineString([(x*B,512*B),(y*B,512*B)]) for x,y in
                    zip([2]+[b for a,b in OPEN],[a for a,b in OPEN]+[480])]
        keep = g.union_all([self.free_field.buffer(2.45),*self.used,
                            g.MultiLineString(old_wall).buffer(1.2),
                            box(167,514,185,524),box(282,509,310,522),
                            box(229,511,239,520),box(388,510,407,521)])
        g.prepare(keep)
        rng = np.random.default_rng(810)
        existing = cKDTree(self.trees)
        centres = [(13,518,8),(26,510,5),(55,513,6),(84,514,5),(98,511,5),
                   (134,513,5),(155,511,6),(187,512,4),(219,515,6),(243,513,7),
                   (274,512,6),(318,511,6),(345,514,7),(365,513,8),(378,510,4),
                   (412,512,4),(434,512,7),(459,514,7)]
        for u,v,r in centres:
            p = rng.normal([u,v],[r,r*.72],(round(r*r*2),2))*B
            inside = ((p[:,0]>7*B)&(p[:,0]<478*B)&(p[:,1]>508.9*B)&(p[:,1]<521*B))
            free = (existing.query(p)[0]>3.6)&(self.walkers.query(p)[0]>2.1)&(self.fittings.query(p)[0]>2.35)
            for a in p[inside & free & ~g.contains_xy(keep,*p.T)]:
                if any(math.dist(a,b)<4.12 for b in self.trees[len(existing.data):]):
                    continue
                if a[1]<512*B and self.face_map[tuple((a*4/B).astype(int))]!=3:
                    continue
                tall = rng.uniform(9,15.6)
                form = int(rng.integers(4))
                yaw = rng.uniform(0,math.tau)
                y = float(self.height(a))
                self.oaks.append((*xyz(a,y)*M,tall*M,math.cos(yaw),math.sin(yaw),form,rng.random()))
                self.wall(xyz(a,y),xyz(a,y),tall*FORMS[0,form]['thick']*.95,y-.6,y+.8*tall,522)
                self.trees.append(a)
        print('grove trees',len(self.oaks))

    def greens(self):
        self.reach = 620
        # Allotments on the backland below Lime Bank. Keep the old fruit trees.
        d = np.array([.993,.118])
        for i in range(5):
            for j in range(3):
                p = B*np.array([138+3.62*i,483+j*4.85+i*.36])
                for off in (-2,0,2):
                    q = p+d*off
                    self.pave(g.Polygon(ring(q,d,1.56,7.8)),('soil',0x98a3ae),.072,2)
                    for r in range(2):
                        a = q+d*(r-.5)*.72
                        if self.rng.random()<.18:
                            continue
                        h = self.rng.uniform(.12,.39)
                        for v in np.arange(-3.3,3.5,.86):
                            b = a+left(d)*v
                            y = self.height(b)
                            self.brick(b,d,.47,.59,y+.04,y+h,('hedge',0x9fce96 if i%2 else 0x79b5bf),False)
                if i%2==0 and j==2:
                    self.shed(p+left(d)*5.3,d)
        self.sign(np.array([145,480])*B,d,['LIME BANK PLOTS'])
        self.railings(np.array([136,480])*B,np.array([135,496])*B,.9,.22,('planks',0x93a5bc))
        # The sawmill recreation ground. Two swings on the same steel bar.
        p = np.array([234,515.3])*B
        self.pave(g.Point(p).buffer(5.4),('gravel',0x96acbc),.057,2)
        top = self.height(p)+2.91
        for side in (-1,1):
            q = p+side*E*2.62
            for end in (-1,1):
                a = q+N*end*1.12
                foot = xyz(a,self.height(a)-.21)
                head = xyz(q,top)
                self.pole(foot,head,.067,W.RED,7)
                for k in range(6):
                    x,y = foot+(head-foot)*k/6,foot+(head-foot)*(k+1)/6
                    self.wall(x,y,.067,x[1],y[1],11)
            b = p+E*side*1.03
            for j in (-1,1):
                a = b+E*j*.405
                self.pole(xyz(a,top),xyz(a,top-2.34),.018,IRON,5)
            self.brick(b,E,.94,.39,top-2.43,top-2.34,INK)
            self.platform(b,E,.94,.39,top-2.34,.09)
        a,b = xyz(p-E*2.84,top),xyz(p+E*2.84,top)
        self.pole(a,b,.09,W.RED)
        self.grip(a,b,(0,0),grip.BAR,grip.SOUND)
        self.prop('bench',p+N*6)
        self.prop('bench',p+E*9,-N)
        self.sign(p-E*8-N*3,E,['SAWMILL REC'])
        # A junior pitch, whitewashed lines, open goals and a centre circle.
        p = np.array([296,515.45])*B
        d = np.array([.9998,-.020])
        n = left(d)
        for side in (-1,1):
            a = p+d*side*28
            self.pave(g.Polygon(ring(a,d,.125,24)),WHITE,.055,3)
            self.pave(g.Polygon(ring(p+n*side*12,d,56,.125)),WHITE,.055,3)
            y = self.height(a)
            for k in (-1,1):
                q = a+n*k*2.38
                self.post(q,self.height(q)-.2,y+2.17,.067,WHITE)
            x,z = xyz(a-n*2.38,y+2.12),xyz(a+n*2.38,y+2.12)
            self.pole(x,z,.068,WHITE)
            self.grip(x,z,(0,0),grip.BAR,grip.SOUND)
        self.pave(g.Polygon(ring(p,d,.125,24)),WHITE,.054,3)
        self.pave(g.Point(p).buffer(4.5).boundary.buffer(.064),WHITE,.056,3)
        self.sign(p+E*30+N*8,-E,['BECK SCHOOL','PLAYING FIELD'],2.49,.84,.66)
        self.chapel()
        # Winding field boundaries disappear behind the meadow, with gaps for gates.
        for points in [[(351,510),(358,511),(365,516),(372,517),(374,521)],
                       [(427,509),(430,515),(439,519),(444,518)],
                       [(90,546),(75,553),(71,567),(65,576)],
                       [(83,558),(80,570),(86,580),(99,585)]]:
            for a,b in zip(points,points[1:]):
                x,z = np.array([a,b])*B
                l = g.LineString([x,z])
                if not self.free_field.intersects(l):
                    self.railings(x,z,1.17,.6,('hedge',0x95b57f))

    def chapel(self):
        p = np.array([395.1,515.55])*B
        d = np.array([.989,.148])
        n = left(d)
        self.reach = 1050
        corners = ring(p,d,13.7,7.3)
        y = self.height(corners).max()+.16
        self.brick(p,d,13.7,7.3,self.height(corners).min()-.4,y+5.4,W.DRY)
        for side in (-1,1):
            a = p+side*n*3.98
            self.face([xyz(a-d*7.14,y+5.13),xyz(a+d*7.14,y+5.13),
                       xyz(p+d*7.14,y+8.07),xyz(p-d*7.14,y+8.07)],'slate',2)
            q = p+d*6.85*side
            self.face([xyz(q-n*3.65,y+5.37),xyz(q+n*3.65,y+5.37),xyz(q,y+8.07)],
                      W.DRY,toward=xyz(side*d,0))
            for i in range(5):
                b = p+d*(i-2)*2.53+n*side*3.65
                self.brick(b,d,1.18,.22,y+1.32,y+4.52,W.LIME,False)
                self.brick(b+n*side*.115,d,.92,.08,y+1.55,y+4.38,('stained',0xdfb4bc),False)
                self.brick(b+n*side*.16,d,.072,.06,y+1.48,y+4.42,STONE,False)
                self.brick(b+n*side*.16,d,1,.06,y+3.69,y+3.77,STONE,False)
                self.brick(b-d*1.2,d,.45,.91,y-.58,y+4.75,STONE)
        q = p-d*8.17
        self.brick(q,d,3.89,4.26,self.height(q)-.6,y+10.8,W.DRY)
        self.brick(q,d,4.38,4.74,y+10.8,y+11.21,W.LIME)
        self.brick(q-d*1.95,d,.18,1.65,y,y+2.89,W.OAK,False)
        self.brick(q-d*2.48,d,1.1,2.14,y-.52,y+.05,STONE)
        for i in range(4):
            b = ring(q,d,4.5,4.88)
            self.face([xyz(b[i],y+11.21),xyz(b[(i+1)%4],y+11.21),xyz(q,y+16.3)],'slate',2)
            e = [d,n,-d,-n][i]
            for k in (-1,1):
                self.brick(q+e*(1.98 if i%2==0 else 2.16)+left(e)*k*.47,
                           e,.11,.57,y+7.88,y+10.1,INK,False)
        self.post(q,y+16.2,y+17.64,.052)
        self.brick(q,d,1.01,.09,y+17.14,y+17.24,IRON,False)
        self.sign(p-N*7,E,['BANK CHAPEL'],2.45)
        for j in range(4):
            for i in range(6):
                if (i,j) in [(2,1),(4,2),(5,0)]:
                    continue
                a = p+d*(10+i*2.27)+n*(j-2)*3.21
                h = self.height(a)
                stone = W.LIME if i%3 else STONE
                self.brick(a,d,.86,.23,h-.27,h+self.rng.uniform(.64,1.27),stone)
                self.brick(a-n*.85,d,.88,1.76,h-.21,h+.11,stone)
                self.brick(a-n*.85,d,.65,1.42,h+.11,h+.14,'soil',False)
        self.railings(p+N*8-E*7,p+N*10+E*23,.85,.39,W.DRY,STONE)

    def wood(self):
        self.free_field = g.union_all([*self.used,self.occupied.buffer(1),self.protect])
        g.prepare(self.free_field)
        self.greens()
        # Old yards open into strips of woodland. The existing walk network
        # and the delivery aprons of the surviving works remain in service.
        for a,b,c,e in [(6.14,471,7.37,505),(15,478,28,491),(41,510,84,511),
                        (99,509,113,511),(134,509,164,511),(185,510,197,511),
                        (234.8,500,238.6,506),(265,510,279,511),(339,509,349,511),
                        (368,500,374,506),(390,503,392,506),(431,504,436,506)]:
            for j in range(int((c-a)*(e-b)*.13)+1):
                q = self.rng.uniform([a,b],[c,e])*B
                if self.walkers.query(q)[0]>1.95 and self.fittings.query(q)[0]>2.8:
                    self.tree(q,self.rng.uniform(.69,1.03))
        # Hazel and oak enter between the ribbons, and a loose avenue hides
        # the old embankment in the gaps between house fronts.
        keep = g.union_all([self.free_field,*self.reserved])
        g.prepare(keep)
        spots = []
        for x,z,w,h in [(17,529,14,11),(48,555,14,16),(84,575,14,18),(107,534,9,6),
                        (150,536,9,7),(162,579,19,15),(212,544,12,12),(237,532,9,6),
                        (299,539,13,7),(327,554,7,16),(362,536,15,7),(374,580,8,17),
                        (415,545,12,9),(444,532,10,7),(455,576,5,9),(467,518,7,5)]:
            spots.extend(self.rng.normal((x,z),(w*.6,h*.69),(round(w*h*.61),2))*B)
        spots.extend(self.rng.uniform([10,513],[476,537],(710,2))*B)
        a = np.array(spots)
        free = ~g.contains_xy(keep.buffer(2.5),*a.T)
        candidates = a[free & (a[:,0]>8*B)&(a[:,0]<479*B)&(a[:,1]>513*B)&(a[:,1]<615*B)]
        # A minimum spacing without an orchard grid.
        pts = []
        neighbours = cKDTree(candidates).query_ball_tree(cKDTree(candidates),4.35)
        taken = set()
        for i,q in enumerate(candidates):
            if i not in taken:
                pts.append(q)
                taken.update(neighbours[i])
        for q in pts:
            self.tree(q,self.rng.uniform(.69,1.29))
            self.clear(g.Point(q).buffer(3.68))




class Fronts(pack.City):
    """Town modules, including the builder's matching pitched roofs and pots."""
    def __init__(self, bank):
        super().__init__()
        self.bank = bank

    def solid(self, u, v):
        return self

    _m = staticmethod(pack.Solid._m)

    def face(self, points, n, mat, tint, ao):
        p = np.asarray(points)/M
        tri = p[[[0,i,i+1] for i in range(1,len(p)-1)]]
        self.bank.face(tri,(mat,tint),2 if n[1]>0 else 0,toward=np.asarray(n))

    def thing(self, name, x, y, z, yaw=0., scale=1., *unused):
        a = math.radians(yaw)
        self.bank.prop(name,np.array([x,z])/M,np.array([math.cos(a),math.sin(a)]),
                       scale=scale,far=330,y=y/M)


# Gates cut through the old wall. Each opening begins and ends on a whole
# course of masonry. The old kerb below it stays where the survey put it.
OPEN = [(8,25),(49,57),(70,79),(100,108),(130,139),(149,158),(164,172),
        (181,193),(212,218),(224,244),(266,275),(282,310),(315,322),
        (340,348),(354,375),(388,409),(427,445),(459,466)]


def gap(u):
    return np.logical_or.reduce([(u>=a)&(u<b) for a,b in OPEN])


def old_edge(s,t):
    chunks = np.frombuffer(s[b'CHNK'],pack.CHNK)
    meshes = np.frombuffer(s[b'MESH'],pack.MESH).copy()
    verts = np.frombuffer(s[b'VERT'],pack.VERTEX).copy()
    indices = np.frombuffer(s[b'INDX'],'<u4').copy()
    turf = g.union_all([box(234,499.1,239,506.8),box(265,504.9,284,506.7),
                        box(338,480,352,483),box(368,498,375,506),
                        box(389,502,393,506),box(432,503,439,506.6)])
    count = green = 0
    for c in chunks.reshape(32,32)[:15,15]:
        m = meshes[c['mesh']]
        a,n = m['first'][0],m['count'][0]
        assert np.all(m['count']==n),m
        ix = indices[a:a+n].reshape(-1,3)
        v = verts[m['base']+ix]
        q = (v['p'][:,:,::2]*float(m['scale'])+c['c'][::2])/1024.
        u,z = q.mean(1).T
        material = v['m'][:,0]
        wall = (q[:,:,1].min(1)>511.95)&(q[:,:,1].max(1)<512.22)&gap(u)
        wall &= np.isin(material,[MAT[k] for k in ('limestone','rustic','sandstone','brick_dark','granite')])
        # Grass takes the place of the old works hardstanding. Keep delivery
        # aprons, through paths, and the bases of existing buildings.
        low = (v['p'][:,:,1]*float(m['scale'])+26000)/M
        change = (np.ptp(low,axis=1)<1.1)&(low.max(1)<1.)&g.contains_xy(turf,u*B,z*B)
        change &= np.isin(material,[MAT[k] for k in ('concrete','asphalt_old','gravel','asphalt')])
        for p in q[change]:
            if g.Polygon(p).area>1.e-6:
                t.cover(g.Polygon(p*B),3)
        verts['m'][np.unique(ix[change])+m['base']] = MAT['grass']
        # A fitted chunk may reference both its original vertices and
        # later additions at the end of VERT. The space at base is not
        # large enough to weld them in place: the next street starts
        # there. Compact only the owned index span and retain the exact
        # vertex references, including any distant additions.
        keep = ix[~wall].ravel()
        ix.ravel()[:keep.size] = keep
        m['first'],m['count'] = int(a),keep.size
        count += wall.sum()
        green += change.sum()
    print('wall faces removed',count,'yard faces to grass',green)
    s[b'MESH'],s[b'INDX'],s[b'VERT'] = meshes.tobytes(),indices.tobytes(),verts.tobytes()


def cleared(mask, p):
    i,j = np.rint((p/B-[0,512])*2).astype(int).T
    inside = (i>=0)&(j>=0)&(i<mask.shape[0])&(j<mask.shape[1])
    inside[inside] = mask[i[inside],j[inside]]!=0
    return inside


def planting(raw,cover,trees):
    """The hill painter reads the same clearings as the collision pass."""
    mask = np.frombuffer(raw,'u1').reshape(961,257)
    patch = cover[:961,:257]
    patch[mask==2] = land.BENT
    patch[mask==3] = land.BED
    return trees[~cleared(mask,trees[:,1:3]+O)]


def contacts(s,t):
    wall = np.frombuffer(s[b'WALL'],bodies.WALL).copy()
    a,b = wall['a'],wall['b']
    take = (abs(a[:,1]-512*1024-78)<1)&(abs(a[:,1]-b[:,1])<1)&(wall['matter']==8)&gap(a[:,0]/1024)
    trees = (wall['matter']==522)&cleared(t.mask,a.astype(float)/M)
    print('open courses',take.sum(),'trunks replaced',trees.sum())
    # Reuse the old masonry and trunk slots. No slot moves, in particular
    # the continuous range of WALL belonging to the liner.
    add = np.array(t.walls,'<f4')
    add[:,:7] *= M
    add.view('<u4')[:,7] = add[:,7].astype('<u4')
    add = add.view(bodies.WALL).ravel()
    reuse = take|trees
    wall[reuse] = add[:reuse.sum()]
    s[b'WALL'] = wall.tobytes()+add[reuse.sum():].tobytes()
    solid = np.zeros(len(t.solids),SOLID)
    for row,(p,lo,hi) in zip(solid,t.solids):
        row['p'][:len(p)] = p*M
        row['low'],row['high'],row['n'],row['layer'] = lo*M,hi*M,len(p),3
    s[b'CLMB'] += solid.tobytes()
    faces = np.empty(sum(len(p) for p,k in t.steps),FACE)
    faces['p'] = np.rint(np.concatenate([p for p,k in t.steps])*M)
    faces['layer'] = np.repeat([k for p,k in t.steps],[len(p) for p,k in t.steps])
    s[b'STEP'] += faces.tobytes()
    cut = len(s[b'PLAT'])-48*int(np.frombuffer(s[b'SHIP'],'<u4')[0])
    s[b'PLAT'] = s[b'PLAT'][:cut]+np.array(t.plats,PLAT).tobytes()+s[b'PLAT'][cut:]
    assert len(s[b'PLAT'])//48<60000
    lamps = np.array(t.lights,'<f4')
    lamps[:,:4] *= M
    s[b'LAMP'] += lamps.tobytes()
    rows = np.array([(a*M,b*M,n,k,f,w*M,grip.NONE,0) for a,b,n,k,f,w in t.holds],HOLD)
    old = np.frombuffer(s[b'HOLD'],HOLD)
    cells = np.frombuffer(s[b'HCEL'],'<u4').copy()
    x,z = ((rows['a']+rows['b'])[:,::2]/8192).astype(int).T
    key = x+256*z
    order = np.argsort(key,kind='stable')
    dest = cells[key[order]+1]+np.arange(len(order))
    together = np.empty(len(old)+len(order),HOLD)
    mask = np.ones(len(together),bool)
    mask[dest] = False
    together[mask],together[dest] = old,rows[order]
    cells += np.searchsorted(key[order],np.arange(len(cells))).astype('<u4')
    s[b'HCEL'],s[b'HOLD'] = cells.tobytes(),together.tobytes()
    print('WALL CLMB PLAT STEP LAMP HOLD',len(add)-reuse.sum(),len(solid),len(t.plats),len(faces),len(lamps),len(rows))


def facades(s,t,ch):
    f = np.array(t.front.fronts,pack.FACADE)
    mid = f['o'][:,::2]+f['along']*(f['cell'][:,0]*f['cols']/2)[:,None]
    x,z = (mid/32768).astype(int).T
    f['chunk'] = x*32+z
    sort = np.argsort(f['chunk'],kind='stable')
    f = f[sort]
    grids = [t.front.grids[i] for i in sort]
    sizes = np.array(list(map(len,grids)))
    first = len(s[b'GRID'])//2
    f['grid'] = first+np.cumsum(sizes)-sizes
    ids = np.repeat(np.arange(len(f)),sizes)
    keys = f['chunk'][ids]
    for k in np.unique(keys):
        lo,hi = np.searchsorted(keys,[k,k+1])
        assert not ch['cells'][k,1]
        ch['cells'][k] = first+lo,hi-lo
        for q in f[f['chunk']==k]:
            pos = q['o'].copy()
            c = ch[k]
            c['low'] = min(c['low'],pos[1])
            pos[1] += q['rows']*q['cell'][1]
            c['high'] = max(c['high'],pos[1])
            c['r'] = max(c['r'], np.linalg.norm(pos-c['c'])+q['cols']*q['cell'][0])
    s[b'CELL'] += (ids+len(s[b'FACD'])//64).astype('<u4').tobytes()
    s[b'GRID'] += np.concatenate(grids).tobytes()
    s[b'FACD'] += f.tobytes()
    print('facades',len(f),'cells',len(ids))


def models(head,s,t):
    ch = np.frombuffer(s[b'CHNK'],pack.CHNK).copy()
    spans = np.frombuffer(s[b'GDS3'],'<u4').reshape(-1,2).copy()
    for x in range(15):
        for z in range(16,20):
            patch = t.grid[x*64:x*64+65,(z-16)*64:(z-16)*64+65]
            c = ch[x*32+z]
            c['low'],c['high'] = min(c['low'],patch.min()),max(c['high'],patch.max())
    facades(s,t,ch)
    name = {n.decode():head[3]+i for i,n in enumerate(s[b'PNAM'].split(bytes(1))[:-1])}
    old = np.frombuffer(s[b'MESH'],pack.MESH)
    models, rows = [], []
    vs, ix = [s[b'VERT']],[s[b'INDX']]
    nv, ni = len(vs[0])//16,len(ix[0])//4
    # Use free ranges in the new hill chunks for the added town goods.
    # Keep each item as close as possible to its own cell.
    groups = defaultdict(list)
    free = np.flatnonzero((spans[:,1]==0)&(np.arange(len(ch))%32>=16))
    def put(pos,mesh,m,yaw=0.,scale=1.,tint=0xffffffff,reach=800,lean=0):
        turn = round(yaw*32768/math.pi)%65536
        row = np.zeros((),pack.THING)
        row['p'],row['mesh'],row['yaw'],row['scale'] = pos,mesh,turn,round(scale*4096)
        row['seed'],row['tint'],row['far'] = ((len(rows)+13)&65535)|(lean<<16),tint,reach*M
        rows.append(row)
        k = int(pos[0]//32768)*32+int(pos[2]//32768)
        if spans[k,1] or k%32<16:
            if k%32<16 or ch['things'][k,1]:
                k = free[np.linalg.norm(ch['c'][free][:,::2]-pos[::2],axis=1).argmin()]
        groups[k].append(row)
        c = ch[k]
        centre = pos+m['c']*scale*FLIP
        r = m['r']*scale
        c['r'] = max(c['r'],np.linalg.norm(centre-c['c'])+r+2*M)
        c['low'],c['high'] = min(c['low'],centre[1]-r),max(c['high'],centre[1]+r)
    for n,p,yaw,scale,tint,far,lean in t.street_props:
        put(p*M,name[n],old[name[n]],yaw,scale,tint,far,lean)
    for origin,reach,v,index in packed(t):
        used,back = np.unique(index,return_inverse=True)
        v = v[used]
        m = np.zeros((),pack.MESH)
        p = v['p'].astype(float)
        m['c'],m['r'] = (p.max(0)+p.min(0))/2,np.linalg.norm(np.ptp(p,axis=0))/2
        m['scale'],m['base'],m['first'],m['count'],m['near'] = 1,nv,ni,len(index),(70*M,reach*M,0)
        put(origin-CENTRE,head[4]+len(models),m,reach=reach)
        models.append(m)
        vs.append(v.tobytes())
        ix.append(back.ravel().astype('<u4').tobytes())
        nv,ni = nv+len(v),ni+len(index)
    at = len(s[b'THNG'])//32
    rows = []
    for k,group in groups.items():
        target = spans if not spans[k,1] else ch['things']
        assert not target[k,1]
        target[k] = at+len(rows),len(group)
        rows.extend(group)
    cut = head[4]*pack.MESH.itemsize
    s[b'MESH'] = s[b'MESH'][:cut]+np.array(models,pack.MESH).tobytes()+s[b'MESH'][cut:]
    s[b'PNAM'] += b''.join(('north_%04d'%i).encode()+bytes(1) for i in range(len(models)))
    s[b'BODY'] += bytes(len(models)*bodies.BODY.itemsize)
    s[b'THNG'] += np.array(rows,pack.THING).tobytes()
    head[4] += len(models)
    ch['mesh'] += len(models)
    s[b'CHNK'],s[b'GDS3'] = ch.tobytes(),spans.tobytes()
    s[b'VERT'],s[b'INDX'] = b''.join(vs),b''.join(ix)
    print('meshes',len(models),'things',len(rows),'spans',len(groups),'triangles',sum(len(q) for q in ix[1:])//12)


def check(t):
    a,b = g.STRtree(t.used).query(t.used,predicate='intersects')
    assert (a==b).all()
    assert all(not t.protect.intersects(q) for q in t.used)
    assert all((t.height(p)>=y).all() for p,y in t.foundations)
    print('houses',len(t.foundations),'corners',len(t.foundations)*4,'plot overlaps',int((a!=b).sum()))
    print('deepest plot m',round(max(q.bounds[3] for q in t.used)-512*B,2))
    trees = g.points(t.trees)
    print('nearest new trunks to streets, road, trails, beck and cables m',
          [round(float(g.distance(trees,q).min()),2) for q in
           (t.occupied,t.road,t.paths_up,t.beck,t.wires)])
    print('new trees',len(trees),'closes',len(t.lanes),'walks',len(t.paths))


def fit(old,new):
    assert old.resolve()!=new.resolve()
    head,order,s = addcar.load(str(old/'city.trc'))
    assert head[1:3]==[1024,32] and b'NTH1' not in s and b'beacon_land_' in s[b'PNAM']
    MAT.update({n.decode():i for i,n in enumerate(s[b'MATS'].split(bytes(1))) if n})
    t = Bank(s)
    t.roads()
    t.lots()
    t.street_life()
    t.gate()
    t.wood()
    t.groves()
    check(t)
    old_edge(s,t)
    contacts(s,t)
    models(head,s,t)
    s[b'HILL'] = s[b'HILL'][:32]+t.grid.tobytes()
    s[b'SURF'] = t.face_map.tobytes()
    order.append((b'NTH1',1))
    s[b'NTH1'] = t.mask.tobytes()
    order.append((b'NTH2',32))
    s[b'NTH2'] = np.array(t.oaks,'<f4').tobytes()
    new.mkdir(exist_ok=True,parents=True)
    addcar.save(str(new/'city.trc'),head,order,s)


if __name__=='__main__':
    fit(*map(Path,sys.argv[1:]))
