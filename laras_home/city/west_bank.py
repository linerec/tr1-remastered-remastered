"""Kingsmere's west bank. One survey, in metres, for the town and the far country."""
from math import atan2, ceil, cos, sin
import random

import numpy as np
from PIL import Image, ImageDraw
from scipy.interpolate import CubicSpline
import shapely as g

import country_plan as C
import country_places as P
import fit_far as F

PATHS = [
    ('semi', [(0, 353), (-21, 353), (-78, 342), (-148, 353), (-228, 392), (-292, 391), (-361, 353), (-419, 342), (-530, 379), (-622, 412)]),
    ('row', [(0, 507), (-25, 507), (-79, 521), (-150, 520), (-222, 495), (-292, 484), (-390, 505), (-462, 482), (-507, 464)]),
    ('cottage', [(0, 732), (-22, 732), (-69, 740), (-107, 759), (-147, 778)]),
    ('row', [(0, 799), (-19, 799), (-81, 793), (-131, 804), (-179, 825), (-224, 868), (-261, 913), (-359, 972), (-421, 1027), (-510, 1042), (-545, 1031)]),
    ('semi', [(0, 845), (-27, 845), (-72, 858), (-131, 854), (-179, 825)]),
    ('semi', [(0, 962), (-24, 962), (-87, 940), (-116, 944), (-181, 989), (-220, 1044), (-281, 1060), (-335, 1038), (-359, 972)]),
    ('cottage', [(0, 1058), (-19, 1058), (-84, 1069), (-129, 1105), (-209, 1117), (-272, 1148)]),
    ('semi', [(-78, 342), (-93, 302), (-54, 262), (-83, 236), (-156, 250), (-179, 288), (-148, 353)]),
    ('cottage', [(-292, 391), (-274, 323), (-312, 272), (-348, 224)]),
    ('semi', [(-47, 512), (-38, 458), (-67, 415), (-123, 422), (-139, 462), (-150, 520)]),
    ('row', [(-222, 495), (-202, 437), (-228, 392)]),
    ('row', [(-292, 484), (-277, 436), (-292, 391)]),
    ('semi', [(-224, 868), (-159, 914), (-116, 944)]),
    ('semi', [(-87, 940), (-78, 995), (-125, 1024), (-181, 989)]),
    ('cottage', [(-78, 995), (-45, 1015), (-23, 1004)]),
    ('semi', [(-421, 1027), (-399, 1093), (-347, 1125), (-299, 1114), (-281, 1060)]),
    ('cottage', [(-84, 1069), (-43, 1115), (-67, 1160)])]

# Entrances cut through the rows of houses, not just painted over their gardens.
DRIVES = [[(-340,495),(-334,513),(-345,532)], [(-392,994),(-382,976),(-381,954)],
          [(-278,924),(-275,945),(-266,961)], [(-315,267),(-273,259),(-240,279)],
          [(-349,359),(-338,377),(-344,399)], [(-62,417),(-65,403),(-69,393)]]

# Widths at the seven mouths in SURF, in quarter blocks. Later lanes are narrower.
MOUTHS = [(588,609), (848,872), (1231,1251), (1350,1359), (1430,1434), (1626,1636), (1790,1798)]
RAIL = [(-615,320), (-448,377), (-363,459), (-247,523), (-140,548), (-54,542),
        (-23,520), (-16,477), (-18,421), (-20,361), (-40,313)]
# Each enclosure has its own bearing. The sidings lie north of the works.
WORKS = (-374,413,82,39,.12)
VANS = (-352,552,94,58,-.24)
FARM = (-221,286,53,50,.44)
CHURCH = (-264,982,71,62,-.19)
CLUB = (-390,930,100,59,.10)
PLOTS = (-83,384,62,29,.16)
SITES = [WORKS,VANS,FARM,CHURCH,CLUB,PLOTS]
GREEN = (68,90,46)
TAR = (84,82,80)
KERB = (156,150,139)


def curve(path, step=7):
    d = np.r_[0,np.cumsum(np.linalg.norm(np.diff(path,axis=0),axis=1))]
    return CubicSpline(d,path,bc_type='natural')(np.linspace(0,d[-1],ceil(d[-1]/step)+1))


def axes(a):
    return np.array([[cos(a),sin(a)],[-sin(a),cos(a)]])


def strip(p, half):
    direction = np.gradient(p,axis=0)
    offset = direction[:,::-1]*[-1,1]/np.linalg.norm(direction,axis=1)[:,None]*np.broadcast_to(half,(len(p),))[:,None]
    return g.Polygon(np.vstack([p+offset,(p-offset)[::-1]])).buffer(0)


def shape(p):
    # Keep the banks of the tidal reach above the painter's water threshold.
    # A sharp step in the relief net otherwise floods the rows at the landing.
    x,y,z = p.T
    k = (x<0)&(x>-630)&(z>190)&(z<1190)
    a,b = x[k],z[k]
    edge = abs(b-C.R.river(a))-C.R.channel(a)
    fade = F.ease(0,33,-a)*F.ease(630,465,-a)*F.ease(3,32,edge+4*np.sin(a/38))
    y[k] += fade*np.maximum(0, .92+.36*np.sin(b/57+a/73)-y[k])
    # A shallow cutting under the line, rising to grade at both crossings.
    track = curve(RAIL,1.2)
    from scipy.spatial import cKDTree
    d = cKDTree(track).query(np.column_stack([a,b]))[0]
    y[k] -= .34*F.ease(9,2,d)*F.ease(377,422,b)*F.ease(484,440,b)


def foot(site):
    return g.Polygon(P.rect(*site))


def position(site,u,v):
    return site[:2]+np.array([u,v])@axes(site[4])


class Bank:
    def __init__(self,m):
        self.m = m
        self.ways, self.tar, self.walk = [], [], []
        self.line = curve(RAIL,4)
        self.track = g.LineString(self.line)
        for j,(style,points) in enumerate(PATHS):
            p = curve(points)
            w = (7.2,7.6,5.2,6.2,5.1,6.4,5.5)[j] if j<7 else 4.8
            d = np.r_[0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
            half = w/2-.84*F.ease(120,510,d)
            path = np.ones(len(p))*(1.7 if j<7 else 1.1)*(1-.84*F.ease(210,440,d))
            if j<7:
                lo,hi = MOUTHS[j]
                p[:,1] += ((lo+hi)*F.M/8-p[0,1])*(1-F.ease(0,19,d))
                p[1,1] = p[0,1]
                half += ((hi-lo)*F.M/8-half)*(1-F.ease(0,37,d))
                path += (7.6-path)*(1-F.ease(0,25,d))
            self.ways.append(g.LineString(p))
            self.tar.append(strip(p,half))
            self.walk.append(strip(p,half+path))
        self.drives = []
        for path in DRIVES:
            tip = g.Point(path[0])
            lane = min(self.ways,key=tip.distance)
            p = curve([lane.interpolate(lane.project(tip)).coords[0],*path[1:]],4)
            self.drives.append(p)
            self.tar.append(strip(p,1.75))
            self.walk.append(strip(p,2.06))
        self.pavement = g.union_all(self.walk)
        self.road = g.union_all(self.tar)
        self.beds = [foot(q) for q in SITES]
        self.houses, self.plots, self.trees, self.lamps, self.cars, self.hedges = [],[],[],[],[],[]
        self.lots()

    def lots(self):
        rng = random.Random(37851)
        reserved = g.STRtree(self.beds+[self.pavement,self.track.buffer(4.2)])
        houses = []
        for j,line in enumerate(self.ways):
            style = PATHS[j][0]
            for side in (-1,1):
                d = rng.uniform(5,12)
                while d<line.length-2:
                    w,depth = dict(row=(10.5,8.6),semi=(13,9),cottage=(8.6,7.2))[style]
                    point = line.interpolate(d)
                    p = np.array(point.coords[0])
                    t = np.subtract(line.interpolate(d+2).coords[0],line.interpolate(d-2).coords[0])
                    angle = atan2(t[1],t[0])
                    along,normal = axes(angle)
                    normal *= side
                    spacing = rng.uniform(.6,2.3) if style=='row' else rng.uniform(2.8,6.2)
                    d += w+spacing
                    if p[0]<-542 or rng.random()<.05+.62*F.ease(330,580,-p[0]):
                        continue
                    off = depth/2+dict(row=6.7,semi=11.7,cottage=8.8)[style]+rng.uniform(-.45,.7)
                    x,z = p+normal*off
                    q = foot((x,z,w,depth,angle))
                    if q.bounds[2]>-3 or len(reserved.query(q,predicate='dwithin',distance=.6)):
                        continue
                    if any(q.distance(old)<.95 for old in houses[-18:]) or any(
                            abs(x-h.x)<18 and abs(z-h.z)<18 and q.distance(old)<.95
                            for h,old in zip(self.houses[:-18],houses[:-18])):
                        continue
                    ys = P.heights(self.m,P.rect(x,z,w,depth,angle))
                    if ys.min()<-.37 or np.ptp(ys)>1.65:
                        continue
                    houses.append(q)
                    wall = rng.choice([P.RED,F.BRICK,P.CREAM,P.SAND] if style!='row' else [P.RED,F.BRICK])
                    roof = rng.choice([P.SLATE,P.LEAD,(117,66,49)])
                    h = P.House('West',style,j,x,z,w,depth,angle,side,5.9,3.1,wall,roof,ys.min()-.55,ys.max()+5.9)
                    self.houses.append(h)
                    self.plots.append((p,along,normal,off))
        clear = g.STRtree(houses+self.beds+[self.pavement,self.track.buffer(2.7)])
        self.yards = []
        trees = []
        for h,(p,a,n,off) in zip(self.houses,self.plots):
            end = off+h.d/2+rng.uniform(5,14)
            start = off-h.d/2
            back = p+n*end
            self.yards.append(g.Polygon([p+a*u+n*v for u,v in
                                         [(-h.w/2,4),(h.w/2,4),(h.w/2,end),(-h.w/2,end)]]))
            for u,v in [(back-a*h.w/2,back+a*h.w/2),(back-a*h.w/2,p-a*h.w/2+n*(off+h.d/2+1)),
                        (p-a*h.w/2+n*5.6,p+a*(h.w/2-2.8)+n*5.6)]:
                if not len(clear.query(g.LineString([u,v]),predicate='dwithin',distance=.27)):
                    self.hedges.append((u,v,rng.uniform(1,1.85)))
            for _ in range(rng.randint(2,4)):
                trees.append(back+a*rng.uniform(-h.w/2,h.w/2)+n*rng.uniform(-3,5))
            if start>6.6:
                trees.append(p+n*6.4-a*3.6)
            if rng.random()<.44:
                q = p+n*2.06
                if self.track.distance(g.Point(q))>5:
                    self.cars.append((*q,h.angle))
        for j,line in enumerate(self.ways):
            d = 8
            while d<line.length:
                p = line.interpolate(d)
                q = line.interpolate(d-1)
                a = atan2(p.y-q.y,p.x-q.x)
                side = rng.choice([-1,1])
                u = p.coords[0]+axes(a)[1]*side*(4.45 if j<7 else 3.05)
                if self.track.distance(g.Point(u))>3 and self.road.distance(g.Point(u))>.15:
                    self.lamps.append((*u,a+(np.pi if side<0 else 0)))
                d += rng.uniform(23,37)*(1+F.ease(160,450,-p.x))
        for path in [[(-15,82),(-71,68),(-165,104),(-237,172),(-354,205)],
                     [(-2,139),(-95,173),(-170,150),(-258,180)], [(-1,247),(-70,210),(-196,229)],
                     [(-1,569),(-90,572),(-159,587),(-260,611)], [(-1,682),(-62,706),(-109,736)],
                     [(-4,1144),(-81,1170),(-237,1200),(-353,1271)], [(-37,1192),(-82,1280),(-171,1350),(-301,1363)],
                     [(-9,688),(-57,705),(-126,748),(-198,799),(-267,846),(-350,885),(-444,896),(-518,927)],
                     [(-3,563),(-98,571),(-180,578),(-279,594),(-375,634),(-454,665),(-528,681)],
                     [(-76,1134),(-103,1210),(-96,1295),(-44,1386),(-76,1472)]]:
            for a in curve(path,5):
                for _ in range(rng.randint(1,3)):
                    trees.append(a+[rng.uniform(-7,7),rng.uniform(-7,7)])
        pts = []
        for q,y in zip(trees,P.heights(self.m,trees)):
            if q[0]>-1 or y<-.32 or len(clear.query(g.Point(q),predicate='dwithin',distance=2.3)):
                continue
            if any(np.sum((p-q)**2)<12 for p in pts[-14:]):
                continue
            pts.append(q)
            self.trees.append((*q,rng.uniform(6,14),0))
        print('west houses',len(self.houses),'near',sum(near(h) for h in self.houses),
              'trees',len(self.trees),'hedges',len(self.hedges),'lights',len(self.lamps))


def near(h):
    return h.x > -173-14*sin(h.z/44)


def cut(m, shapes, lift):
    """Clip new surfaces to the triangles actually under them. No floating chords."""
    p = m.p
    x,z = p.mean(1)[:,::2].T
    p = p[(x>-660)&(x<0)&(z>0)&(z<1210)]
    faces = g.polygons(p[:,:,::2])
    tree = g.STRtree(faces)
    for sheet in shapes:
        ids = tree.query(sheet,predicate='intersects')
        pieces,idx = g.get_parts(g.intersection(faces[ids],sheet),return_index=True)
        good = g.area(pieces)>.00001
        parts,owner = g.get_parts(g.constrained_delaunay_triangles(pieces[good]),return_index=True)
        q = g.get_coordinates(parts).reshape(-1,4,2)[:,:3]
        a,b,c = p[ids[idx[good][owner]]].transpose(1,0,2)
        n = np.cross(b-a,c-a)
        y = a[:,None,1]+lift-((q-a[:,None,::2])*n[:,None,::2]).sum(2)/n[:,1:2]
        yield np.stack([q[:,:,0],y,q[:,:,1]],axis=2)


def paint(bank, plan):
    # Erase the lanes superseded by the two estates. Keep the field divisions
    # beyond the back fences. Country textures run x first.
    x,z = np.ogrid[:C.SIDE,:C.SIDE]
    x,z = C.X0+(x+.5)*C.CELL,C.Z0+(z+.5)*C.CELL
    land = (x>=-620)&(x<1)&(z>=195)&(z<1184)
    plan['pale'][land] = 0
    for mask,key,value in [(land&(x>-42),'dark',0),(land&(x>-42),'wood',0),
                           (land&(x>-42),'kind',64),(land&(x>-42),'shade',118)]:
        plan[key][mask] = value
    def at(q):
        return [tuple(p) for p in np.floor((np.array(q)-[C.X0,C.Z0])/C.CELL).astype(int)]
    layer = Image.new('L',(C.SIDE,C.SIDE))
    pen = ImageDraw.Draw(layer)
    for p in bank.yards+bank.beds:
        pen.polygon(at(p.exterior.coords),1)
    for q in bank.ways:
        pen.line(at(q.coords),2,4)
    pen.line(at(bank.line),2,2)
    for q in bank.ways:
        pen.line(at(q.coords),3,2)
    for path in bank.drives:
        pen.line(at(path),3,1)
    mask = np.array(layer).T
    for k,v in [('wood',0),('dark',0),('kind',64),('shade',107)]:
        plan[k][mask>0] = v
    for j,v in enumerate([0,13,100,222]):
        if j:
            plan['pale'][mask==j] = v
    old = plan['trees']
    keep = np.ones(len(old),bool)
    near_town = np.flatnonzero((old[:,0]>-650)&(old[:,0]<1)&(old[:,1]>150)&(old[:,1]<1220))
    tree = g.STRtree(bank.walk+bank.yards+bank.beds+[bank.track])
    keep[near_town[tree.query(g.points(old[near_town,:2]),predicate='dwithin',distance=4)[0]]] = False
    plan['trees'] = np.vstack([old[keep], [p for p in bank.trees if p[0]<-152]])


def grounds(m):
    def box(site,u,v,w,d,h,col,roof=0,dy=0):
        x,z = position(site,u,v)
        y = m.floor(x,z)+dy
        m.block(x,y-(.35 if not dy else 0),z,w,h+(.35 if not dy else 0),d,col,roof,site[4])
    # Pressed steel sheets, the fitter's shop, a brick boiler stack and loading dock.
    for j in range(3):
        box(WORKS,-8,-10+j*9,43,8.9,6+j*.23,(119,105,88),2)
    box(WORKS,27,-9,17,10,5,P.RED,2.8)
    x,z = position(WORKS,-34,8)
    P.stack(m,x,z,26)
    for j in range(8):
        box(WORKS,19+5*(j%4),3+j//4*7,3.6,6,2.4,[P.LEAD,P.CLAY,P.SAND][j%3])
    for u,v,w,d,h in [(0,-15,24,9,4),(-16,2,9,26,5),(17,8,10,16,5.6),(0,15,14,6,2.6)]:
        box(FARM,u,v,w,d,h,P.CREAM if u==17 else P.ASH,2.8)
    for i in range(4):
        x,z = position(FARM,9+i*3,-6)
        y = m.floor(x,z)
        m.tower(x,z,[(y,1.32),(y+4.6,1.32)],(169,153,94),8)
    rng = random.Random(113)
    for j in range(4):
        for i in range(10):
            if rng.random()<.19:
                continue
            u,v = i*8.7-39+rng.uniform(-.45,.45),j*14-21
            box(VANS,u,v,3.7,10,2.6,rng.choice([P.CHALK,P.CREAM,P.WHITE]))
            box(VANS,u,v,3.82,10.2,.18,P.CHALK,dy=2.57)
            box(VANS,u,v-2,1.1,1.8,.12,P.LEAD,dy=2.75)
            for s in (-1,1):
                box(VANS,u+s*1.85,v,.06,7,.82,P.GLASS,dy=1.29)
    for i in range(-8,9):
        for j in range(-6,7):
            if abs(i)<2 or not j or rng.random()<.23:
                continue
            box(CHURCH,i*3.9,j*4.5,.85,.23,rng.uniform(.6,1.4),rng.choice([P.CHALK,P.ASH,P.DARK]))
    box(CHURCH,0,18,10,16,6.2,P.ASH,4)
    box(CHURCH,0,7,5,5,10.4,P.SAND,3)
    for s in (-1,1):
        for i in range(5):
            x,z = position(CHURCH,s*6,-26+6*i)
            y = m.floor(x,z)
            m.tower(x,z,[(y,1.6),(y+2,1.9),(y+7,.2)],(44,64,37),6)
    # The reserve ground, worn goalmouths and two small covered benches.
    for j in range(12):
        box(CLUB,0,-22+j*4,88,4,.035,(79+6*(j%2),121+5*(j%2),66))
    def chalk(u,v,w,d):
        box(CLUB,u,v,w,d,.025,(228,224,202),dy=.045)
    chalk(0,0,.18,48)
    for s in (-1,1):
        chalk(0,s*24,88,.18)
        chalk(44*s,0,.18,48)
        chalk(29*s,0,.18,32)
        box(CLUB,15*s,27,8,2.4,2.3,P.RED,1)
        for k in (-1,1):
            chalk(36.5*s,16*k,15,.18)
            box(CLUB,44*s,k*3.65,.16,.16,2.48,P.WHITE)
        box(CLUB,44*s,0,.16,7.4,.16,P.WHITE,dy=2.44)
    for i in range(24):
        a = i*np.pi/12
        x,z = position(CLUB,8*cos(a),8*sin(a))
        m.block(x,m.floor(x,z)+.041,z,.18,.025,2.14,P.WHITE,angle=a+CLUB[4])


def build(s):
    m,levels = s.m,s.levels
    bank = Bank(m)
    paint(bank,s.plan)
    roads = [bank.road,bank.pavement.difference(bank.road),bank.track.buffer(2.1),
             g.union_all([foot(site) for site in (WORKS,VANS,FARM)]).difference(bank.pavement)]
    for tri,col in zip(cut(m,roads,.055),[TAR,KERB,(89,76,62),(138,129,110)]):
        corners,t = np.unique(np.round(tri.reshape(-1,3),4),axis=0,return_inverse=True)
        first = len(m.v)
        for q in corners:
            m.vertex(q,col)
        m.t.extend(t.reshape(-1,3)+first)
    grounds(m)
    for site in (VANS,FARM,CHURCH,CLUB):
        ring = P.rect(*site)
        for a,b in zip(ring,ring[1:]+ring[:1]):
            for edge in g.get_parts(g.LineString([a,b]).difference(bank.pavement.buffer(.5))):
                if edge.length<1:
                    continue
                pts = g.get_coordinates(g.segmentize(edge,6))
                for l,r in zip(pts,pts[1:]):
                    x,z = (l+r)*.5
                    m.block(x,m.floor(x,z)-.35,z,np.linalg.norm(r-l)+.1,1.73,.8,GREEN,angle=atan2(*(r-l)[::-1]))
    for a,b in zip(bank.line,bank.line[1:]):
        n = (b-a)[::-1]*[-1,1]/np.linalg.norm(b-a)
        for k in (-.73,.73):
            m.face([(x,m.floor(x,z)+.16,z) for x,z in (a+n*(k-.09),a+n*(k+.09),b+n*(k+.09),b+n*(k-.09))],P.LEAD)
    for h in bank.houses:
        if near(h):
            continue
        for mesh in (levels.near,levels.far):
            mesh.mark(h.x,h.z)
        h.draw(levels.near,True)
        P.body(levels.far,h.corners(),h.bottom,h.eaves,h.wall,h.rise,h.roof)
        # Low return to the kitchen and the door into the yard.
        x,z = position((h.x,h.z,h.w,h.d,h.angle),-h.w*.26,h.side*(h.d/2+1))
        levels.near.block(x,h.bottom,z,3.4,3.65,2.4,h.wall,1,h.angle)
        levels.near.block(x,h.bottom+3.5,z,3.6,.25,2.6,P.LEAD,angle=h.angle)
    for u,v,h in bank.hedges:
        x,z = (u+v)*.5
        if x<-150:
            a = atan2(*(v-u)[::-1])
            m.block(x,min(m.floor(*u),m.floor(*v))-.4,z,np.linalg.norm(v-u),h+.5,.78,GREEN,angle=a)
    for x,z,a in bank.lamps:
        y = m.floor(x,z)
        if x<-150:
            m.block(x,y-.23,z,.16,6.7,.16,P.DARK)
            m.dot(x,y+6.5,z,F.GOLD,size=2)
    for x,z,a in bank.cars:
        if x<-150:
            y = m.floor(x,z)
            m.block(x,y,z,3.95,.93,1.74,[P.RED,P.LEAD,P.CREAM][int(-x)%3],angle=a)
            m.block(x,y+.92,z,2.45,.55,1.61,P.DARK,angle=a)

