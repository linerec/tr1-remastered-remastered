"""run.py fit_s_squares3 OLD NEW. Public ground and working yards, Kingsmere."""
import json
import math
import os
from pathlib import Path
import sys
import tempfile

import numpy as np
import shapely as sh

import bodies
import fit_s_things as ft
from mesh import MAT, VERTEX

M, S = 434., 1024.
# traffic.py on disk. Do not import the city generator just to read these fields.
LANE = np.dtype([('first','u4'),('link','u4'),('a','V16'),('hold','f4'),('kerb','f4'),
                 ('over','f4'),('n','u2'),('b','V10'),('links','u1'),('c','V2'),
                 ('kind','u1'),('control','u1'),('turn','i1'),('stage','u1'),('flags','u1'),('d','V8')])
BUS = np.dtype([('number','u4'),('first','2u4'),('count','2u2'),('rest','V60')])
TRACK = np.dtype([('name','S16'),('first','u4'),('count','u4'),('rest','V24')])
CHUNK = np.dtype([('c','3f4'),('r','f4'),('mesh','u4'),('things','2u4'),('rest','V16'),('pad','u4')])


def linework(rows, coords):
    ids = np.repeat(np.arange(len(rows)), rows['count'])
    offset = rows['first'].astype(int)-np.r_[0,np.cumsum(rows['count'])[:-1]].astype(int)
    return sh.linestrings(coords[offset[ids]+np.arange(len(ids))], indices=ids)


def swept(path, yaw, base, half, nose, tail, reverse=False):
    """Successive convex hulls of four corners, including axle cut-in and tail swing.
    The front wheels follow TPNT. The rear pair follow the previous rear position
    as in Traffic::place_car. TPNT supplies the actual yaw in a three-point turn.
    """
    d = np.linalg.norm(np.diff(path, axis=0), axis=1)
    arc = np.r_[0., d.cumsum()]
    along = np.linspace(0, arc[-1], 1+max(1, math.ceil(arc[-1]/(.30*M))))
    p = np.stack([np.interp(along, arc, col) for col in path.T], axis=1)
    a = np.interp(along, arc, np.unwrap(yaw))
    f = np.column_stack((np.sin(a), np.cos(a)))
    if not reverse:
        x, z = p[0]-f[0]*(base*M)
        for i in range(1, len(p)):
            dx, dz = p[i,0]-x, p[i,1]-z
            k = 1./max(math.hypot(dx, dz), .001)
            f[i] = dx*k, dz*k
            x, z = p[i,0]-dx*k*base*M, p[i,1]-dz*k*base*M
    side = f[:,::-1]*[-half*M,half*M]
    head, back = p+f*nose*M, p-f*((base+tail)*M)
    ring = np.stack([head+side, head-side, back-side, back+side], 1)
    # Group short consecutive pieces. Taking their hull is conservative on bends.
    start = np.arange(0,len(p)-1,6)
    points = ring[np.minimum(start[:,None]+np.arange(7), len(p)-1)].reshape(len(start),-1,2)
    return sh.convex_hull(sh.multipoints(points))


def vehicle_sizes(town):
    # city_cars.cpp::car_size derives the bumper from the bounding sphere,
    # not the nominal catalogue length. begin_life takes the biggest overhang
    # of the two bus variants at their mean wheelbase.
    cp = np.frombuffer(town.s[b'CARP'],[('kind','u4'),('mesh','u4'),('role','u4'),
                                        ('at','3f4'),('rest','V8')])
    mesh = np.frombuffer(town.s[b'MESH'],ft.MESH)
    def car(name):
        i = town.names.index(name)
        q = cp['at'][(cp['kind']==i)&(cp['role']>=10)]
        m = mesh[town.head[3]+i]
        if not len(q):
            # An unpowered trailer may have no CARP wheel records. Still
            # reserve its entire mesh behind the hitch.
            if name!='farm_trailer':
                raise ValueError('missing wheel records: '+name)
            b = town.bounds[town.head[3]+i]
            return np.array([0.,max(abs(b[0]),abs(b[3])),b[5],-b[2]])/M
        half = np.abs(q[:,0]).max()+40.
        a,b = q[:,2].max(),q[:,2].min()
        r = math.sqrt(max(float(m['r'])**2-half**2-300**2,1.))
        return np.array([a-b,half,m['c'][2]+r-a,r-m['c'][2]+b])/M
    bus = np.stack([car(n) for n in ('bus_single','bus_double')])
    big = bus.max(0)
    big[0] = bus[:,0].mean()
    coach = car('motorcoach')
    farm = car('tractor')
    farm[3] = 1.95-farm[0]*.5+car('farm_trailer')[[0,2,3]].sum()
    farm[1] = max(farm[1],1.27)
    lorry = np.stack([car(n) for n in ('fire_engine','lorry_tipper','lorry_box','lorry_skip')]).max(0)
    lorry[1] = max(lorry[1],1.44)
    # Include mirrors and allow another 10 cm for path sampling.
    for shape in (big,coach):
        shape[1] = max(shape[1],1.67)
    return [s+np.array([0.,.10,.10,.10]) for s in (lorry,big,coach,farm)]


def traffic_space(town):
    sec = town.s
    shapes = vehicle_sizes(town)
    lane = np.frombuffer(sec[b'TLAN'], LANE)
    p = np.frombuffer(sec[b'TPNT'],'<f4').reshape(-1,3).astype(float)
    route = np.frombuffer(sec[b'TRTE'],'<u2')
    runs = set()
    for b in np.frombuffer(sec[b'TBUS'], BUS):
        for i, n in zip(b['first'], b['count']):
            runs.update(route[i:i+n])
    lines, sweep, shoulder, stops = [], [], [], []
    for i, row in enumerate(lane):
        a = p[row['first']:][:row['n']]
        line = sh.LineString(a[:,:2])
        lines.append(line)
        # Outer edges of the legal lateral steering interval (cyclists.cpp and
        # Traffic::think). Also reserve 3.2 m per lane even in old narrow streets.
        if row['kind']==0:
            for sign, width in ((1,row['kerb']),(-1,row['over'])):
                shoulder.append(line.buffer(sign*max(width,1.6*M), single_sided=True))
            stops.extend((line.interpolate(0), line.interpolate(line.length)))
        elif row['control'] or row['hold']>0:
            stops.append(line.interpolate(max(0.,row['hold'])))
        # Include both shorter rigid vehicles and the full coach/bus envelope.
        for shape in shapes:
            sweep.append(swept(a[:,:2],a[:,2],*shape,reverse=row['kind']==3))
    # All live bays, including manoeuvring space, and the doors at bus stops.
    bays = np.frombuffer(sec[b'TBAY'], [('s','f4'),('off','f4'),('length','f4'),('lane','u2'),('etc','u2')])
    for b in bays:
        l = lines[b['lane']]
        a = l.interpolate(b['s'])
        shoulder.append(a.buffer(math.hypot(abs(b['off'])+1.25*M, b['length']*.55)))
    q = np.frombuffer(sec[b'TXNG'],'<f4').reshape(-1,9)[:,:6]
    normal = q[:,3:1:-1]*[-1.,1.]
    cross = sh.linestrings(np.stack([q[:,:2]+normal*q[:,4:5],q[:,:2]-normal*q[:,5:6]],1))
    poles = np.frombuffer(sec[b'TSTP'],'<f4').reshape(-1,5)[:,:2]
    # dwithin at placement adds a further 0.6 m outside this margin.
    danger = np.concatenate([np.array(shoulder), *sweep, sh.buffer(lines,1.70*M),
                             sh.buffer(sh.points(poles), 3*M)])
    return np.array(lines), danger, cross, np.array(stops), sorted(runs)


def scene(town):
    """Keep all coordinates in city units until reporting distances."""
    sec = town.s
    t = np.frombuffer(sec[b'THNG'],ft.THING)
    n = town.kind[t['mesh']-town.head[3]]
    xy = t['p'][:,::2].astype(float)
    b = town.bounds[t['mesh']]*(t['scale'][:,None]/4096.)
    u,v = ft.frame(t['yaw'])
    ground = ft.heights(sec,xy)
    low = t['p'][:,1]+b[:,1]-ground
    high = t['p'][:,1]+b[:,4]-ground
    keep = (t['far']>0)&(low<2.65*M)&(high>.09*M)&(b[:,4]-b[:,1]>.07*M)
    # Printed ground and deck skins are not solid props. PRSM and PLAT contain
    # the foundations, stair flights and built parts of the large landmarks.
    keep &= ~np.array([x.startswith(('greens_ground_', 'greens_estate_ground_', 'greens_suburb_worn',
                                    'greens_door_paths_', 'plinth_', 'tree_litter_', 'tree_pit_',
                                    'greens_rw_arrows_', 'greens_rbt_island_')) or
                       x in {'beach','mud','greens_dock_aprons','greens_port_apron','greens_hmouth_apron',
                             'greens_ferry_apron','greens_mole_deck','ocean_bed','ocean_skirt',
                             'viaduct','tunnel','big2_market_trim','big2_station_trim'} for x in n])
    foot = b[:,6:].copy()
    for k in ('tree_a','tree_b','tree_c','tree_d','tree_e','tree_f'):
        foot[n==k]=[-190,-190,190,190]
    prop = sh.polygons(ft.corners(xy[keep], u[keep], v[keep], foot[keep]))
    wall = np.frombuffer(sec[b'WALL'], bodies.WALL)
    edging = sh.buffer(sh.linestrings(np.stack([wall['a'],wall['b']],1)),wall['half'])
    plat = np.frombuffer(sec[b'PLAT'],'<f4').reshape(-1,12)
    h = ft.heights(sec,plat[:,[0,2]])
    a = plat[(np.minimum(plat[:,1],plat[:,4])<h+2.5*M)&(np.maximum(plat[:,1],plat[:,4])>h-120)]
    stair = sh.buffer(sh.linestrings(a[:,[0,2,3,5]].reshape(-1,2,2)),a[:,6],cap_style='flat')
    rail = []
    for r in np.frombuffer(sec[b'TRAK'],TRACK):
        q = np.frombuffer(sec[b'TRKP'],'<f4').reshape(-1,4)[r['first']:][:r['count']]
        rail.append(sh.LineString(q[:,::2]).buffer(3*M))
    walls = town.walls
    h = ft.heights(sec,sh.get_coordinates(sh.centroid(walls)))
    walls = walls[(town.pr['lo']<h+2.7*M)&(town.pr['hi']>h-48)]
    lines,danger,cross,stop,bus = traffic_space(town)
    w = np.frombuffer(sec[b'WWAY'],ft.WAY)
    q = np.frombuffer(sec[b'WPNT'],'<u2').reshape(-1,4).astype(float)
    walk = linework(w,q[:,:2]*8)
    dest = sh.points(np.column_stack([town.places['x'], town.places['z']]))
    turn = sh.line_interpolate_point(walk[town.places['way']],town.places['s'])
    approach = sh.linestrings(np.stack([sh.get_coordinates(dest),sh.get_coordinates(turn)],1))
    return dict(wall=walls,edge=edging,stair=stair,rail=np.array(rail),prop=prop,name=n[keep],door=town.door,
                walk=walk,approach=approach,place=dest,cross=np.r_[cross,walk[w['crossing']>=0]],
                stop=stop,lane=lines,traffic=danger,bus=lines[bus],
                joint=sh.points(np.frombuffer(sec[b'TJCT'],'<f4').reshape(-1,12)[:,:2]))

# Small workshops, in metres. Each includes its walkable caps in the same
# coordinate frame. Local +z is the outward face, through the signs.
from objects_kit import Shop, paint, iron, gold, chalk, black, zinc
from kit import disc, rgb


def box(*v):
    return bodies.box(*(x*M for x in v))


def cylinder(*v):
    return bodies.drum(*(x*M for x in v))


def island(fine):
    """Round-ended granite splitter on the factory approach. Keep the bollard
    close to the middle of the narrow kerb, clear of the bus tail."""
    k = Shop(fine,1,{})
    r,run = .50,.38
    half = run*.5
    n = 10 if fine else 5
    angle = np.linspace(-math.pi/2, math.pi/2, n+1)
    def rim(radius):
        q = [(radius*math.cos(a),half+radius*math.sin(a)) for a in angle+math.pi/2]
        return q+[(-x,-z) for x,z in q]
    def slab(w,y0,y1,m,ao):
        p = rim(w)
        k.poly([(x,y1,z) for x,z in p[::-1]],m,ao)
        for a,b in zip(p,p[1:]+p[:1]):
            k.poly([(a[0],y0,a[1]),(a[0],y1,a[1]),(b[0],y1,b[1]),(b[0],y0,b[1])],m,.82*ao)
    slab(r,-.065,.117,'granite',.76)
    slab(r-.014,.117,.143,'kerb',.93)
    slab(r-.16,.143,.149,'paving',.81)
    if fine:
        for (x,z),(a,b) in zip(rim(r-.014)[::2],rim(r-.16)[::2]):
            k.rod((x,.144,z),(a,.144,b),.009,iron,.005)
    parts = [box(-r,-.035,-half,r,.145,half)]
    parts += [cylinder(r,-.035,.145,0,z) for z in (-half,half)]
    worn = paint(206,199,169)
    face = paint(40,78,151,'lamp')
    lamp = paint(223,220,196,'lamp')
    z = .093
    with k.at(z=z):
        k.block(0,.14,0,.53,.084,.49,iron,.021)
        k.block(0,.211,0,.448,.9,.394,worn,.044)
        k.block(0,.248,0,.463,.19,.402,black,.014)
        k.block(0,1.092,0,.424,.047,.37,chalk,.02)
        k.block(0,.481,.199,.392,.558,.009,lamp,.004)
        k.ngon(disc(0,.823,.182,24 if fine else 12),.207,face)
        arrow = [(.068,.927),(.108,.888),(-.036,.747),(.014,.747),(.014,.702),
                 (-.113,.702),(-.113,.832),(-.068,.832),(-.068,.784)]
        k.poly([(x,y+.023,.211) for x,y in arrow[::-1]],lamp,n=(0,0,1))
        with k.at(turn=180):
            k.block(0,.51,.20,.36,.51,.01,paint(208,149,42,'lamp'),.005)
            k.block(0,.916,.208,.269,.059,.009,chalk)
        if fine:
            for x in (-.187,.187):
                for h in (.482,1.05):
                    k.ball(x,h,.204,.012,zinc)
            for _ in range(16):
                k.block(k.r.uniform(-.19,.19),k.r.uniform(.265,.415),.202,
                        k.r.uniform(.008,.052),.007,.004,paint(98,94,82))
    parts.append(box(-.224,.145,z-.20,.224,1.139,z+.20))
    return k,bodies.fixed('stone',*parts)


def tide_cross(fine):
    """The Exchange tide mark. Four broad steps and a worn inscription under
    the bronze ring. Each coping, step and shaft has a separate height."""
    k = Shop(fine,0,{})
    parts = []
    def course(w,lo,hi,m,c,ao=1.):
        k.block(0,lo,0,w,hi-lo,w,m,c,ao)
        parts.append(box(-w/2,lo,-w/2,w/2,hi,w/2))
    for j,w in enumerate((4.36,3.52,2.68,1.84)):
        y = .18*j
        course(w,y-.105 if j==0 else y,y+.18,'granite' if j<2 else 'sandstone',.025,.8+.045*j)
        if fine:
            for a in range(0,360,90):
                with k.at(turn=a):
                    for x in np.arange(-w*.5+.45,w*.5-.17,.77):
                        k.block(x,y+.168,w/2-.21,.009,.014,.38,paint(94,84,69))
                        k.block(x,y+.027,w/2,.008,.125,.003,paint(87,74,65))
    course(1.28,.72,.88,'granite',.045)
    course(1.07,.88,1.71,'sandstone',.034)
    course(1.3,1.71,1.895,'limestone',.036)
    bronze = paint(60,89,75)
    for a in range(0,360,90):
        with k.at(turn=a):
            k.block(0,1.01,.54,.78,.565,.046,bronze,.022)
            if fine:
                k.sign('K I N G S',0,1.363,.574,.103,gold)
                k.sign('1891',0,1.126,.574,.136,paint(183,153,92))
                for x in (-.345,.345):
                    for y in (1.076,1.52):
                        k.ball(x,y,.57,.014,gold)
    profile = [(.49,1.89),(.49,2.01),(.4,2.055),(.35,2.17),(.3,2.205),(.239,3.92),
               (.32,3.95),(.32,4.055),(.41,4.097),(.42,4.19),(.38,4.225)]
    k.lathe(profile,8,'sandstone',a0=math.pi/8)
    parts.extend((cylinder(.43,1.89,2.18),cylinder(.27,2.18,3.94),cylinder(.398,3.94,4.22)))
    k.block(0,4.2,0,.24,1.18,.24,'limestone',.027)
    k.block(0,4.815,0,1.02,.202,.207,'limestone',.023)
    parts.extend([box(-.12,4.22,-.12,.12,5.38,.12),box(-.51,4.81,-.103,.51,5.02,.103)])
    for angle in (0,180):
        with k.at(turn=angle):
            k.ngon(disc(0,4.916,.156,16),.125,bronze)
            k.ngon(disc(0,4.916,.067,12),.129,gold)
            if fine and not angle:
                k.tube([(.34*math.cos(a),4.92+.34*math.sin(a),0) for a in np.arange(20)*math.pi/10],
                       .036,bronze,6,closed=True)
                for x in (-.4,-.25,.25,.4):
                    k.block(x,.893,.536,.034,.07+k.r.random()*.20,.003,paint(121,106,87))
    return k,bodies.fixed('stone',*parts)


def launch(fine):
    """A clinker-built tender upside down on ash trestles. Keel strip, lapped
    strakes with a few old blue patches showing through, and a transom number."""
    k = Shop(fine,0,{})
    parts = []
    for x in (-1.04,1.035):
        k.block(x,.615,0,.144,.135,1.72,'wood',.012)
        k.block(x,.206,0,.09,.07,1.24,'wood',.007)
        for s in (-1,1):
            k.rod((x,-.036,s*.745),(x,.655,s*.485),.099,'wood')
            k.ball(x+.05,.65,s*.65,.023,iron)
        parts.append(box(x-.075,0,-.74,x+.075,.75,.74))
    w = [(-1.82,.44,.855,1.22),(-1.52,.586,.792,1.29),(-1.07,.68,.75,1.344),
         (-.28,.727,.736,1.376),(.61,.678,.74,1.36),(1.14,.515,.766,1.315),
         (1.64,.213,.856,1.26),(1.915,.023,.976,1.18)]
    def hull(s,a):
        return np.array([(x,lo+(hi-lo)*math.sin(a*math.pi/2),s*b*math.cos(a*math.pi/2)) for x,b,lo,hi in w])
    for s in (-1,1):
        for j in range(7):
            a,b = hull(s,j/7),hull(s,(j+1)/7)
            a[:,2] += s*.017
            k.sheet(np.stack([a,b]),paint(46+3*j,86+3*j,91+3*j),two=True,smooth=False)
            if fine:
                k.tube(a,.009,paint(34,57,62),5)
                for n in (1,3,5):
                    k.ball(*a[n],.011,paint(131,113,78))
        k.tube(hull(s,.04),.029,chalk,7)
        k.tube(hull(s,0),.039,'wood',6)
        if fine:
            for _ in range(14):
                j = int(k.r.integers(0,6))
                a,b = hull(s,j/7)[2:4]
                a[2] += s*.018
                b[2] += s*.018
                t = k.r.random()*.8
                k.rod(a+(b-a)*t,a+(b-a)*(t+k.r.random()*.2),.012,paint(163,142,109))
    k.tube(hull(1,1),.043,'wood',7)
    k.poly([hull(1,j/7)[0] for j in range(8)]+[hull(-1,j/7)[0] for j in range(6,-1,-1)],
           'wood',n=(-1,0,0))
    with k.at(x=-1.824,turn=-90):
        k.sign('KM 26',0,.927,0,.113,chalk)
    for a,b,wid,y in ((-1.8,-1.1,.45,1.26),(-1.1,1.04,.56,1.376),(1.04,1.54,.34,1.293),(1.54,1.87,.13,1.205)):
        parts.append(box(a,.76,-wid,b,y,wid))
    return k,bodies.fixed('wood',*parts)

def rescue(fine):
    """Public lifebelt on a salt-stained timber backboard with coiled line."""
    k = Shop(fine,0,{})
    red,cream = paint(185,57,28),paint(223,213,189)
    k.block(0,-.052,-.028,.128,1.965,.136,'wood',.01)
    k.block(0,.64,0,.86,1.208,.088,paint(45,61,61),.02)
    k.block(0,1.845,0,.93,.045,.169,'metal',.008)
    k.block(0,1.58,.047,.795,.215,.014,cream,.004)
    k.sign('LIFEBELT',0,1.629,.059,.116,red)
    k.block(0,.66,.07,.79,.085,.173,'wood',.014)
    k.block(0,.003,0,.178,.322,.18,iron,.017)
    k.block(0,.29,0,.196,.051,.20,zinc,.007)
    for j in range(8):
        a = j//2*math.pi/2+.23
        lo,hi = (a,a+1.24) if j%2==0 else (a+1.24,a+math.pi/2)
        rad = np.linspace(lo,hi,10 if fine else 4)
        k.tube([(.307*math.cos(t),1.163+.307*math.sin(t),.162) for t in rad],
               .075,red if j%2==0 else chalk,9 if fine else 5)
    if fine:
        for j in range(8):
            k.tube([(.134*math.cos(t+j*.06),1.087+.169*math.sin(t),.071+j*.009)
                    for t in np.arange(14)*math.pi/7],.009,cream,5,closed=True)
        for j in range(7):
            k.block(k.r.uniform(-.06,.06),.34, .069,.008,k.r.uniform(.01,.24),.004,iron)
        for x in (-.386,.386):
            k.ball(x,1.76,.064,.013,iron)
            k.ball(x,.712,.16,.012,iron)
    return k,bodies.fixed('wood',box(-.085,0,-.085,.085,.65,.085),box(-.43,.64,-.06,.43,1.89,.218))


def trough(fine):
    """A redundant horse trough replanted with geraniums. Leave the coping clear."""
    k = Shop(fine,0,{})
    for s in (-1,1):
        k.block(s*.68,-.084,0,.392,.37,.66,'granite',.027,.78)
        k.block(s*.68,.246,0,.457,.081,.705,'limestone',.019)
    k.block(0,.315,0,2.17,.394,.828,'sandstone',.046,.89)
    k.block(0,.681,0,2.24,.118,.898,'limestone',.024)
    k.block(0,.795,0,1.968,.014,.61,'soil',.003)
    k.block(0,.405,.414,.395,.201,.019,paint(59,84,79),.009)
    k.sign('1876',0,.45,.425,.092,paint(192,165,117))
    k.tube([(-.807,.548,.404),(-.807,.548,.465),(-.807,.504,.477)],.038,'copper',7)
    for j in range(27 if fine else 14):
        x,z = k.r.uniform(-.93,.93),k.r.uniform(-.278,.278)
        h = k.r.uniform(.859,.972)
        k.ball(x,h-.07,z,.157,paint(48+j%3*14,79+j%4*7,43),.12)
        for a in range(3 if fine else 1):
            x1,z1 = x+k.r.uniform(-.102,.102),z+k.r.uniform(-.097,.097)
            y = h+k.r.uniform(.02,.168)
            colour = [paint(168,43,40),paint(206,79,62),paint(224,211,177)][(j//5)%3]
            if fine:
                k.rod((x,.842,z),(x1,y,z1),.009,paint(52,80,37))
            k.ball(x1,y,z1,.061,colour,.044)
    return k,bodies.fixed('stone',box(-.88,0,-.336,-.46,.326,.336),box(.46,0,-.336,.88,.326,.336),
                          box(-1.104,.312,-.439,1.104,.816,.439))


def cabin(fine):
    """Cabmen's rest. Matchboarding, small frosted panes, a brass rail and a
    shallow lead roof with a broad flat cap accessible from the service chest."""
    k = Shop(fine,0,{})
    green = paint(32,69,58)
    light = paint(49,91,77)
    ivory = paint(219,209,163)
    k.block(0,-.114,0,3.48,.289,1.96,'granite',.015,.67)
    k.block(0,.13,0,3.31,2.245,1.8,green,.022)
    for angle,width,depth in ((0,3.33,.9),(180,3.33,.9),(90,1.81,1.66),(-90,1.81,1.66)):
        with k.at(turn=angle,z=0):
            k.block(0,.161,depth,width,.155,.103,light,.014)
            k.block(0,1.057,depth,width,.086,.119,light,.017)
            k.block(0,2.056,depth,width,.097,.121,light,.015)
            for s in (-1,1):
                k.block(s*(width*.5-.068),.206,depth,.123,2.16,.13,light,.011)
            if fine:
                for x in np.arange(-width/2+.166,width/2-.15,.105):
                    k.block(x,.326,depth+.006,.091,.725,.028,light if k.r.random()<.21 else green,.006)
            for x in ([-1.12,-.379,.379,1.12] if width>2 else [-.363,.363]):
                k.block(x,1.151,depth+.014,.685,.854,.041,ivory,.009)
                k.block(x,1.189,depth+.035,.607,.775,.016,paint(57,76,74,'glass'))
                if fine:
                    k.block(x,1.167,depth+.055,.032,.814,.025,ivory)
                    k.block(x,1.693,depth+.055,.669,.044,.025,ivory)
                    k.block(x,1.189,depth+.056,.61,.132,.011,paint(117,127,108))
            if angle==0:
                k.block(0,2.143,depth+.04,2.72,.279,.087,green,.011)
                k.letters('C A B M E N',0,2.198,depth+.089,.162,ivory,lift=.004,deep=.003)
            if angle==-90:
                k.block(0,.159,depth+.07,.884,1.897,.069,light,.014)
                k.block(0,1.09,depth+.111,.632,.826,.02,green,.012)
                k.block(0,.364,depth+.111,.65,.5,.015,green)
                k.ball(.33,1.02,depth+.134,.042,gold)
                k.sign('PRIVATE',0,1.449,depth+.133,.091,ivory)
            if fine and width>2:
                k.rod((-1.45,.939,depth+.145),(1.45,.939,depth+.145),.037,gold)
                for x in (-1.415,0,1.415):
                    k.rod((x,.94,depth),(x,.94,depth+.145),.035,gold)
                for j in range(13):
                    k.block(k.r.uniform(-1.53,1.53),.195,depth+.052,k.r.uniform(.011,.091),.016,.005,paint(95,88,70))
    k.block(0,2.384,0,3.69,.096,2.185,ivory,.021)
    k.block(0,2.464,0,3.76,.097,2.258,green,.027)
    k.block(0,2.554,0,3.61,.152,2.109,'slate',.043)
    k.block(0,2.683,0,3.28,.081,1.804,'metal',.025)
    if fine:
        for x in np.linspace(-1.447,1.447,7):
            k.block(x,2.754,0,.018,.026,1.742,'metal',.006)
    return k,bodies.fixed('wood',box(-1.74,0,-.98,1.74,.177,.98),box(-1.66,.17,-.91,1.66,2.385,.91),
                          box(-1.857,2.38,-1.117,1.857,2.765,1.117))


def winch(fine):
    """The old hand winch on two oak sleepers. Grease-black pinions on the
    crank side, deep rust in the drum flanges, rope fairlead on the other."""
    k = Shop(fine,0,{})
    teal = paint(42,79,81)
    tar = paint(50,45,40)
    hemp = paint(159,137,96,'cloth')
    parts = []
    for s in (-1,1):
        k.block(0,-.07,s*.405,2.27,.26,.235,'wood',.024,.78)
        parts.append(box(-1.135,0,s*.405-.12,1.135,.19,s*.405+.12))
        k.block(.718*s,.19,0,.308,.13,1.14,'rust',.021)
        k.block(.718*s,.294,0,.19,.701,.495,teal,.047)
        k.block(.718*s,.966,0,.238,.082,.393,iron,.018)
        parts.append(box(.718*s-.124,.19,-.26,.718*s+.124,1.04,.26))
        for v in (-1,1):
            k.rod((.718*s,.29,.455*v),(.718*s,.81,.11*v),.109,teal)
            if fine:
                for a in (-1,1):
                    k.drum(.718*s+a*.083,.308,v*.437,.031,.062,iron,n=6)
    with k.at(y=.804,roll=-90):
        k.lathe([(.114,-1.12),(.129,-1.064),(.127,1.024),(.109,1.063)],12,iron)
        k.drum(0,-.504,0,.313,1.008,hemp,n=20)
        for s in (-1,1):
            k.lathe([(.39,-.041),(.437,-.016),(.437,.018),(.414,.04)],20,'rust',(0,s*.537,0))
            k.drum(0,s*.537-.015,0,.44,.028,teal,n=24)
        if fine:
            a = np.linspace(0,math.tau*18,243)
            k.tube(np.column_stack([.317*np.cos(a),np.linspace(-.48,.48,len(a)),.317*np.sin(a)]),.026,hemp,5)
            for j in range(20):
                with k.at(y=.886,turn=j*18):
                    k.block(.322,-.04,0,.092,.085,.067,tar,.008)
        k.drum(0,.844,0,.33,.086,tar,n=20)
        k.drum(0,.926,0,.241,.007,'rust')
    k.rod((-.994,.804,0),(-.994,.437,.211),.046,iron)
    k.rod((-.994,.437,.211),(-1.241,.437,.211),.051,'wood')
    k.tube([(-.49,.823,.315),(-.41,.52,.48),(-.27,.38,.534),(.139,.215,.463)],.032,hemp,7)
    parts.extend((box(-.555,.475,-.334,.555,1.141,.334),box(.82,.445,-.33,.943,1.151,.33)))
    return k,bodies.fixed('steel',*parts)


def makers():
    return {'sq3_splitter':island,
            'sq3_cross':tide_cross,'sq3_tender':launch,'sq3_lifebelt':rescue,
            'sq3_flowers':trough,'sq3_cabmen':cabin,'sq3_winch':winch}

def places():
    # u, v in town blocks. The small search radius is in metres.
    # First reserve the large silhouettes, then fit the lower stepping stones.
    rows = []
    def group(label, items):
        for name,x,z,angle,radius,*kind in items:
            rows.append((label,name,x,z,angle,radius,kind[0] if kind else 'pave'))

    group('MarketHall',[
        ('sq3_flowers',234.72,297.45,20,1.7),
        ('yard97_park_seat_1',235.06,301.02,68,1.7,'green'),
        ('yard97_sign_1',233.77,298.22,37,1.4),
        ('yard97_rack_0',238.01,290.25,-14,1.7),
        ('high_bicycle.102',237.35,290.48,81,1.25)])
    group('Quay',[
        ('sq3_lifebelt',233.96,253.39,166,1.25),
        ('yard97_lobster_1',255.52,246.63,-19,1.75),
        ('yard97_nets_0',254.83,247.72,-19,1.8),
        ('yard97_fish_box_0',255.92,246.57,-22,1.65)])
    group('NorthRoad',[
        ('sq3_splitter',202.30,467.70,-43,1.10,'island'),
        ('yard97_grit_0',197.79,469.38,-28,1.25),
        ('yard97_memorial_seat_0',194.41,470.37,16,1.6,'green'),
        ('minibus',212.78,470.73,-88,2.85),
        ('yard97_skip_1',210.49,468.16,15,2.4),
        ('yard97_pallet_0',209.57,468.41,12,1.85),
        ('yard97_cable_drum_1',211.82,468.1,-26,1.6),
        ('yard97_hazard_post_1',208.83,467.96,22,1.8)])
    group('Backs',[
        ('sq3_flowers',265.02,68.88,8,1.35,'green'),
        ('yard97_settle_1',263.51,69.42,8,1.37,'green'),
        ('yard97_notice_0',263.74,71.66,12,1.35,'green'),
        ('yard97_grit_1',266.38,68.72,29,1.77,'green')])
    group('Gantry',[
        ('sq3_tender',377.27,352.15,-36,2.95),
        ('yard97_lobster_0',378.24,351.63,-46,1.3),
        ('yard97_cable_drum_0',379.09,350.86,7,1.7),
        ('yard97_fish_box_1',377.35,353.42,-32,1.6),
        ('executive',367.54,345.97,49,2.33),
        ('yard97_chain_1',370.23,347.56,-38,2.3),
        ('yard97_tyres_0',370.91,346.23,-28,2.4),
        ('big2_gas_cage',369.04,347.87,-19,2.5)])
    group('Exchange',[
        ('sq3_cross',278.05,351.45,-20,1.9),
        ('yard97_memorial_seat_1',264.06,334.07,26,3.3),
        ('sq3_flowers',261.42,337.42,18,4),
        ('yard97_cast_post_0',261.27,333.28,18,2.2),
        ('yard97_barrow_1',271.26,346.35,34,4.4),
        ('yard97_stone_seat_1',276.45,351.25,-64,2.15),
        ('yard97_board_0',271.84,345.33,29,1.52)])
    group('CheapStreet',[
        ('sq3_cabmen',149.52,281.56,-38,2.4),
        ('yard97_cabinet_0',150.63,280.53,-38,1.65),
        ('yard97_perch_0',150.19,279.86,-37,1.72),
        ('yard97_tub_0',148.21,282.16,17,2.44)])
    group('FishMarket',[
        ('sq3_tender',346.25,187.1,-9,2.1),
        ('yard97_lobster_0',345.32,187.61,16,2.36),
        ('yard97_fish_box_0',345.82,187.99,9,2.1),
        ('yard97_nets_1',347.31,187.48,-14,2.2)])
    group('OceanQuay',[
        ('yard97_tram_shelter_1',470.45,311.81,-66,5.5),
        ('yard97_tub_1',470.58,313.31,20,2.25),
        ('yard97_perch_1',470.65,310.62,-93,2.05),
        ('yard97_phone_0',468.33,309.75,-98,2.56),
        ('yard97_notice_0',468.51,311.65,-56,2.66)])
    group('Ferry',[
        ('yard97_tea_hut_0',430.70,294.88,142,2),
        ('yard97_board_1',429.98,295.72,152,1.39),
        ('yard97_park_seat_0',431.94,295.06,164,1.7),
        ('yard97_litter_0',432.48,295.41,144,1.7)])
    group('DockRoad',[
        ('high_tree.98',334.17,276.96,65,2.08),
        ('sq3_flowers',335.68,277.93,53,1.8),
        ('yard97_park_seat_1',334.32,275.95,13,1.82),
        ('yard97_hoop_bin_1',333.62,275.84,-9,1.34)])
    group('AnchorStreet',[
        ('van_large',311.27,447.55,-70,1.88),
        ('estate',310.76,448.98,-70,1.91),
        ('big2_skip',308.94,444.98,-33,2.1),
        ('yard97_oil_tank_0',310.38,445.35,-21,1.5),
        ('yard97_timber_1',307.5,445.88,-22,1.55),
        ('yard97_compressor_1',309.25,446.04,12,2.06)])
    group('Bankside',[
        ('sq3_lifebelt',155.51,224.67,166,4.1),
        ('yard97_chain_0',154.02,224.23,20,2.8),
        ('yard97_anchor_1',156.46,225.16,22,3.03)])
    group('StAgnes',[
        ('yard97_glazed_shelter_1',92.23,173.76,15,1.23,'green'),
        ('yard97_stone_seat_0',93.72,174.28,18,1.75,'green'),
        ('yard97_sign_0',89.62,171.89,-8,2.0)])
    group('Mole',[
        ('yard97_timber_0',476.,385.72,-90,2.62),
        ('yard97_cable_drum_1',476.26,384.18,-37,2.32),
        ('big2_pallet_stack',475.64,383.58,2,1.75),
        ('yard97_handcart_0',475.4,386.79,-127,1.82)])
    group('Mercer',[
        ('high_fountain.119',269.18,322.86,-54,1.67),
        ('yard97_tub_1',269.38,323.95,43,1.22),
        ('yard97_perch_0',270.24,321.73,-149,1.37),
        ('yard97_notice_1',268.33,320.91,-134,1.43)])
    group('Embankment',[
        ('yard97_anchor_0',356.84,269.71,14,1.58),
        ('yard97_notice_1',358.05,270.23,28,1.91),
        ('yard97_settle_1',355.55,270.06,-9,1.32),
        ('yard97_chain_1',356.23,270.63,23,1.89)])
    group('Container',[
        ('yard97_tea_hut_1',303.15,339.15,91,2.1),
        ('yard97_board_0',303.98,338.44,60,1.4),
        ('yard97_litter_1',302.16,339.87,91,1.2),
        ('yard97_perch_1',304.25,340.52,98,1.45)])
    group('Minster',[
        ('yard97_trough_0',189.64,264.22,17,2.28),
        ('yard97_stone_seat_1',188.46,264.14,-6,2.06),
        ('yard97_chain_post_1',190.8,264.46,-7,1.09)])
    group('OceanPier',[
        ('sq3_winch',472.81,295.01,-92,4.5),
        ('yard97_mooring_1',473.14,296.23,5,2.3),
        ('yard97_nets_1',472.41,294.23,-70,2.5)])
    group('FerryClock',[
        ('kiosk_clock',446.43,314.35,23,4.5),
        ('yard97_trough_1',445.58,314.18,23,3.4),
        ('yard97_settle_0',447.44,314.71,22,3.9)])
    group('Ballast',[
        ('yard97_sacks_0',391.8,364.53,27,2.05),
        ('yard97_timber_1',393.19,365.59,29,1.27),
        ('yard97_pallet_0',390.76,363.74,25,1.62)])
    group('FerryRoad',[
        ('sq3_winch',112.43,216.41,13,2.09),
        ('yard97_mooring_0',111.54,216.42,7,1.7),
        ('yard97_crates_1',113.44,216.97,18,1.87)])
    group('NorthWorks',[
        ('yard97_weighbridge_1',347.56,469.83,9,3.2),
        ('yard97_hazard_post_1',346.81,468.14,13,1.52),
        ('yard97_cone_1',348.47,470.35,6,1.33)])
    return rows

def add_models(town, makers, tail=None):
    """Append rows at the prop/chunk boundary. All old vertex buffers stream
    directly to disk. Indices of new LODs are local to their own mesh base."""
    sec, head = town.s, town.head
    rows = np.zeros(len(makers), ft.MESH)
    hit = np.zeros(len(makers), bodies.BODY)
    nv, ni, npart = len(sec[b'VERT'])//16, len(sec[b'INDX'])//4, len(sec[b'PART'])//32
    tail = tail or {b'VERT':b'',b'INDX':b''}
    nv += len(tail[b'VERT'])//16
    ni += len(tail[b'INDX'])//4
    vv, ii, pp, bounds = [tail[b'VERT']], [tail[b'INDX']], [], []
    for j,(name,make) in enumerate(makers.items()):
        assert name not in town.names and name not in bodies.TABLE
        m = rows[j]
        m['base'],m['scale'],m['near'] = nv,.125,[42*M,190*M,0]
        points = []
        for lod in range(2):
            if lod and name.startswith('sq3_mark_'):
                m['first'][1],m['count'][1] = m['first'][0],m['count'][0]
                continue
            kit,solid = make(lod==0)
            v,i,scale = kit.finish(m['scale'])
            assert len(i) and i.max()<len(v)
            m['first'][lod],m['count'][lod] = ni,len(i)
            vv.append(v.tobytes())
            ii.append((i+np.uint32(nv-int(m['base']))).tobytes())
            points.append(v['p'].astype(float)*scale)
            nv,ni = nv+len(v),ni+len(i)
            if not lod and solid is not None:
                bodies.TABLE[name] = solid
                try:
                    body,parts = bodies.tables({name:None})
                finally:
                    del bodies.TABLE[name]
                hit[j] = body[0]
                hit['first'][j] = npart
                npart += len(parts)
                pp.append(parts.tobytes())
        m['first'][2],m['count'][2] = m['first'][1],m['count'][1]
        p = np.concatenate(points)
        lo,hi = p.min(0),p.max(0)
        bounds.append(np.r_[lo,hi,lo[::2],hi[::2]])
        m['c'],m['r'] = (lo+hi)/2, np.linalg.norm(hi-lo)/2
        town.names.append(name)
    old = np.frombuffer(sec[b'MESH'],ft.MESH)
    sec[b'MESH'] = np.concatenate([old[:head[4]],rows,old[head[4]:]]).tobytes()
    chunks = np.frombuffer(sec[b'CHNK'],CHUNK).copy()
    chunks['mesh'] += len(rows)
    sec[b'CHNK'] = chunks.tobytes()
    town.bounds = np.vstack([town.bounds,bounds])
    head[4] += len(rows)
    sec[b'PNAM'] += b''.join(k.encode()+b'\0' for k in makers)
    sec[b'BODY'] = bytes(sec[b'BODY'])+hit.tobytes()
    sec[b'PART'] = bytes(sec[b'PART'])+b''.join(pp)
    return {b'VERT':b''.join(vv),b'INDX':b''.join(ii)}


def insert(town, extra):
    # Only the first sum(count) things live in chunks. The remainder are
    # special instances. Keep them together, and preserve order within each cell.
    s = town.s
    chunks = np.frombuffer(s[b'CHNK'],CHUNK).copy()
    old = np.frombuffer(s[b'THNG'],ft.THING)
    a = np.array(extra,ft.THING)
    ids = np.repeat(np.arange(len(chunks)),chunks['things'][:,1])
    ids = np.r_[ids,np.full(len(old)-len(ids),len(chunks)),(a['p'][:,::2]//32768).astype(int)@[16,1]]
    order = np.argsort(ids,kind='stable')
    back = np.argsort(order)[:len(old)]
    edges = np.searchsorted(ids[order],np.arange(len(chunks)+1))
    chunks['things'] = np.stack([edges[:-1],np.diff(edges)],1)
    table = np.concatenate([old,a])[order]
    assert table[back].tobytes()==old.tobytes()
    for t in a:
        i = (t['p'][::2]//32768).astype(int)@[16,1]
        c = chunks[i]
        m = np.frombuffer(s[b'MESH'],ft.MESH)[t['mesh']]
        reach = np.linalg.norm(t['p']-c['c'])+(np.linalg.norm(m['c'])+m['r'])*t['scale']/4096.
        c['pad'] = max(int(c['pad']),math.ceil(reach-c['r']))
    s[b'CHNK'],s[b'THNG'] = chunks.tobytes(),table.tobytes()
    for tag,stride,col,bit in [(b'HOLD',12,10,2**31),(b'ROOM',21,-1,0),(b'CFIT',1,0,0)]:
        q = np.frombuffer(s[tag],'<u4').copy().reshape(-1,stride)
        ref = q[:,col]
        active = (ref!=0xffffffff)&(ref>=bit)
        ix = ref[active]-bit
        ref[active] = back[ix]+bit
        assert table[ref[active]-bit].tobytes()==old[ix].tobytes()
        s[tag] = q.tobytes()
    return back


def narrow(sec, objects):
    """The walking graph and all destinations stay in place. Only trim the
    available shoulder on the side with new furniture. Trim both endpoints of
    each affected link so interpolation cannot cut a corner through the object."""
    wp = np.frombuffer(sec[b'WPNT'],'<u2').copy().reshape(-1,4)
    ways = np.frombuffer(sec[b'WWAY'],ft.WAY)
    lines, rows = ft.segments(ways,np.frombuffer(sec[b'WPNT'],ft.STEP),8.)
    ways = ways[ways['count']>1]
    count = ways['count'].astype(int)-1
    idx = np.arange(len(lines))+np.repeat(ways['first'].astype(int)-np.r_[0,count.cumsum()[:-1]],count)
    widths = np.maximum(wp[idx,2:],wp[idx+1,2:]).max(1)
    objects = np.asarray(objects)
    i,j = sh.STRtree(objects).query(lines,predicate='dwithin',distance=widths+.43*M)
    if len(i):
        x = sh.get_coordinates(sh.shortest_line(lines[i],objects[j])).reshape(-1,2,2)
        delta = x[:,1]-x[:,0]
        v = wp[idx[i]+1,:2].astype(float)-wp[idx[i],:2]
        side = np.where(v[:,0]*delta[:,1]-v[:,1]*delta[:,0]>0,2,3)
        gap = np.linalg.norm(delta,axis=1)
        assert gap.min()>.80*M
        width = np.floor(gap-.42*M).astype('u2')
        for off in (0,1):
            np.minimum.at(wp,(idx[i]+off,side),width)
    changed = np.count_nonzero(wp!=np.frombuffer(sec[b'WPNT'],'<u2').reshape(-1,4))
    print('Pavement shoulder samples narrowed:',changed)
    sec[b'WPNT'] = wp.tobytes()


def save(old,new,head,order,sec,tail,back):
    new.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=new) as staging:
        work = Path(staging)
        ft.save(work/'city.trc',head,order,sec,tail)
        if (old/'finds.json').exists():
            rec = json.loads((old/'finds.json').read_text('utf8'))
            for r in rec:
                r['thing'] = int(back[r['thing']])
            (work/'finds.json').write_text(json.dumps(rec,indent=2)+'\n','utf8',newline='\n')
            os.replace(work/'finds.json',new/'finds.json')
        os.replace(work/'city.trc',new/'city.trc')

CARS = dict(minibus=0xf9bbcbcc,van_large=0xf8afb3b9,estate=0xc6213381,executive=0xb9684730)


def footprint(points, angle, bounds):
    a = math.radians(angle)
    u = np.tile([math.cos(a),math.sin(a)],(len(points),1))
    v = u[:,::-1]*[1,-1]
    return sh.polygons(ft.corners(points,u,v,np.tile(bounds,(len(points),1))))


def paint_marks(town):
    s = town.s
    v = np.frombuffer(s[b'VERT'],VERTEX)
    ix = np.frombuffer(s[b'INDX'],'<u4')
    meshes = np.frombuffer(s[b'MESH'],ft.MESH)
    markings = []
    for c in np.frombuffer(s[b'CHNK'],CHUNK):
        m = meshes[c['mesh']]
        i = ix[m['first'][0]:][:m['count'][0]].reshape(-1,3)+m['base']
        a = v[i[:,0]]
        i = i[(a['m']==MAT['paintline'])&(a['n'][:,1]>82)]
        p = v['p'][i].astype(float)*m['scale']+[c['c'][0],town.head[5],c['c'][2]]
        valid = abs(p[:,:,1].mean(1)-ft.heights(s,p[:,:,::2].mean(1)))<104
        markings.append(sh.polygons(p[valid,:,::2]))
    return np.concatenate(markings)


def family(name):
    if name.startswith('yard97_'):
        return name[7:-2]
    return name.split('.')[0]


class Siting:
    # In metres beyond the whole oriented object, not just its origin.
    limits = dict(walk=1.08, approach=.96, place=1.26, prop=.31, traffic=.77,
                  wall=.41, door=1.12, edge=.25, stair=.53, rail=.65,
                  cross=2.40, stop=2.50, paint=.28)

    def __init__(self,d,surf,height,bounds):
        self.tree = {k:sh.STRtree(d[k]) for k in self.limits}
        self.families = np.array([family(k) for k in d['name']])
        self.surf,self.height,self.bounds = surf,height,bounds
        self.objects,self.names,self.rows = [],[],[]
        self.log = []

    def options(self,label,name,x,z,angle,radius,site):
        # A small, ordered search around the design point. No object is
        # compulsory if a future bake has filled the site.
        n = math.ceil(radius/.29)
        step = np.mgrid[-n:n+1,-n:n+1].reshape(2,-1).T*.29
        dd = np.linalg.norm(step,axis=1)
        order = np.argsort(dd,kind='stable')
        step = step[order[dd[order]<=radius]]
        p = np.array([x,z])*S+step*M
        lo = self.bounds[name]
        rect = lo[[0,2,3,5]]
        poly = footprint(p,angle,rect)
        gap = self.limits.copy()
        if site=='island':
            gap.update(stop=1.26,cross=1.95)
        if label=='Quay':
            gap.update(place=2.8,approach=1.9)
        f = family(name)
        # Distinct silhouettes along a sightline, including old street furniture.
        if not name.startswith('sq3_'):
            js = self.tree['prop'].query(poly[0],predicate='dwithin',distance=45*M)
            if f in self.families[js]:
                return None,'near existing '+f
        for a,other in zip(self.objects,self.names):
            if family(other)==f and a.distance(poly[0])<65*M:
                return None,'repeat'
        for key,dist in gap.items():
            hit = np.zeros(len(p),bool)
            i,j = self.tree[key].query(poly,predicate='dwithin',distance=dist*M)
            hit[i] = True
            if hit.all():
                return None,key
            p,poly = p[~hit],poly[~hit]
        if self.objects:
            i,j = sh.STRtree(self.objects).query(poly,predicate='dwithin',distance=.235*M)
            ok = np.ones(len(p),bool)
            ok[i] = False
            p,poly = p[ok],poly[ok]
            if not len(p):
                return None,'new neighbours'
        # Include corners and midpoints as well as the base. The grade must
        # support a level cap and match the material of the intended site.
        corners = sh.get_coordinates(poly).reshape(-1,5,2)[:,:4]
        test = np.concatenate([p[:,None],corners,(corners+np.roll(corners,1,axis=1))/2],1)
        q = np.clip((test/256).astype(int),0,2047)
        face = self.surf[q[:,:,0],q[:,:,1]]
        if site=='island':
            ok = np.all(np.isin(face,[8,9]),axis=1)
        elif site=='green':
            ok = np.all(np.isin(face,[1,3]),axis=1)&(face[:,0]==3)
        else:
            ok = np.all(np.isin(face,[0,1]),axis=1)
        h = ft.heights({b'HGHT':self.height},test.reshape(-1,2)).reshape(-1,9)
        depth = .18 if name in CARS else min(.19,max(.057,-lo[1]/M*2+.013))
        ok &= np.ptp(h,axis=1)<depth*M
        if not ok.any():
            return None,'surface'
        k = np.flatnonzero(ok)[0]
        site_poly = poly[k]
        distances = {key:site_poly.distance(t.geometries[t.nearest(site_poly)])/M
                     for key,t in self.tree.items() if len(t)}
        self.objects.append(site_poly)
        self.names.append(name)
        self.rows.append((label,name,*p[k],angle,site))
        self.log.append(distances)
        return p[k]/S,''

    def fit(self,specs):
        for label,name,x,z,yaw,radius,site in specs:
            p,reason = self.options(label,name,x,z,yaw,radius,site)
            if p is None:
                print('Skip',label,name,reason)
            else:
                gap = self.log[-1]
                print('Site',label,name,'%.5f %.5f'%(p[0],p[1]),
                      'traffic %.2f walk %.2f cross %.2f'%(gap['traffic'],gap['walk'],gap['cross']))


def bounds_for(town):
    b = town.bounds[town.head[3]:,:6].copy()
    body = np.frombuffer(town.s[b'BODY'],bodies.BODY)
    use = body['kind']>0
    b[use,:3] = np.minimum(b[use,:3],body['mid'][use]-body['half'][use])
    b[use,3:] = np.maximum(b[use,3:],body['mid'][use]+body['half'][use])
    return dict(zip(town.names,b))


def make_things(town,fit):
    rows = []
    body = np.frombuffer(town.s[b'BODY'],bodies.BODY)
    xy = np.array([[x,z] for _,_,x,z,_,_ in fit.rows])
    level,mat = ft.deck(town,xy)
    for i,(label,name,x,z,angle,site) in enumerate(fit.rows):
        idx = town.names.index(name)
        assert body[idx]['kind'] and body[idx]['parts'], name
        assert mat[i]>=0, (name,x/S,z/S)
        if site=='island':
            assert mat[i] in (MAT['asphalt'],MAT['setts'],MAT['asphalt_old']), (name,mat[i])
        t = np.zeros((),ft.THING)
        t['mesh'],t['p'] = idx+town.head[3],(x,level[i],z)
        t['scale'],t['yaw'] = 4096,round(angle/360*65536)&65535
        t['seed'] = (int(x)*7919 ^ int(z)*104729)&0xffff
        t['tint'],t['far'] = 0xffffffff,180*M
        if name in CARS:
            # Same paint/cleanliness byte and signed fore/left lean as parking.py.
            t['tint'] = CARS[name]
            a = math.radians(angle)
            u,v = np.array([math.cos(a),math.sin(a)]),np.array([math.sin(a),-math.cos(a)])
            dh = ft.heights(town.s,np.array([x,z])+np.array([v,-v,u,-u])*M)
            lean = np.clip(np.rint((dh[::2]-dh[1::2])*128/M),-127,127).astype(int)&255
            t['seed'] = int(t['seed'])|(int(lean[0])<<16)|(int(lean[1])<<24)
        rows.append(t)
    return rows



def road_marks(town,fit,rows):
    """Separate THNG skins for bay end marks and the painted nose. Adapt to
    the actual triangles under each short piece, including grade changes."""
    new, marks = {}, []
    # Buses cut across the apparent triangle on the setts when changing
    # lanes. Keep it flush. The two arcs meet at the north side of the fan.
    guide = np.zeros((),ft.THING)
    x,z = 238.555*S,294.33*S
    h,m = ft.deck(town,np.array([[x,z]]))
    extra = []
    if m[0]==MAT['setts']:
        guide['p'],guide['scale'],guide['yaw'] = (x,h[0],z),4096,0
        extra.append((('MarketHall','fan',x,z,0,'paint'),guide))
    for spec,row in list(zip(fit.rows,rows))+extra:
        label,name,x,z,angle,site = spec
        if name not in CARS and name not in ('sq3_splitter','fan'):
            continue
        a = math.radians(angle)
        frame = np.array([[math.cos(a),math.sin(a)],[math.sin(a),-math.cos(a)]])
        strips = []
        rng = np.random.default_rng(1997+int(x))
        def stripe(start,end,w):
            d = np.subtract(end,start)
            u = d/np.linalg.norm(d)
            v = u[::-1]*[-w/2,w/2]
            p = np.linspace(start,end,1+math.ceil(np.linalg.norm(d)/.38))
            for x0,x1 in zip(p,p[1:]):
                t = rng.uniform(.81,1.04)
                lo,hi = x0+u*rng.uniform(0,.017),x1-u*.003
                strips.append([lo+v,hi+v*t,hi-v,lo-v*t])
        if site=='paint':
            for sign in (-1,1):
                stripe((sign*2.28,1.75),(sign*.86,-1.47),.114)
                stripe((sign*.86,-1.47),(sign*.07,-3.93),.11)
                stripe((sign*2.28,1.75),(sign*.05,2.05),.105)
            for y,r in ((1.08,1.86),(.22,1.47),(-.64,1.11),(-1.51,.73),(-2.33,.45)):
                stripe((-r,y-.24*r),(r,y+.24*r),.217)
        elif site=='island':
            for sign in (-1,1):
                stripe((sign*.99,-.83),(sign*.99,.86),.11)
                stripe((sign*.99,.86),(sign*.06,3.65),.105)
                stripe((sign*.99,-.83),(sign*.04,-2.47),.10)
            for y,r in ((1.55,.70),(2.14,.51),(2.74,.297),(-1.65,.448)):
                stripe((-r,y-.23*r),(r,y+.23*r),.18)
        else:
            for sign in (-1,1):
                stripe((sign*1.385,-2.88),(sign*1.385,2.88),.085)
                for side in (-1,1):
                    stripe((sign*1.36,side*2.84),(sign*.84,side*2.84),.09)
        strips = np.asarray(strips)
        world = strips@frame*M+[x,z]
        y,m = ft.deck(town,world.reshape(-1,2))
        y = (y.reshape(-1,4)-row['p'][1]+6)/M
        k = Shop(True,0,{})
        for q,h,mat,xy in zip(strips,y,m.reshape(-1,4),world):
            if not np.isin(mat,[MAT['asphalt'],MAT['asphalt_old'],MAT['paving'],MAT['setts']]).all():
                continue
            patch = sh.Polygon(xy)
            if any(len(fit.tree[key].query(patch,predicate='dwithin',distance=distance*M))
                   for key,distance in [('paint',.08),('cross',1.6),('prop',.05)]):
                continue
            k.poly(np.column_stack([q[:,0],h,q[:,1]]),paint(174,174,167,'paintline'),rng.uniform(.77,.98))
        if not k.parts:
            continue
        t = row.copy()
        t['tint'],t['seed'],t['far'] = 0xffffffff,0,86*M
        t['mesh'] = town.head[4]+len(new)
        new['sq3_mark_'+label+'_'+name] = lambda fine,k=k:(k,None)
        marks.append(t)
    return new,marks


def main(old,new):
    if old.resolve()==new.resolve():
        raise ValueError('separate output directory required')
    head,order,sec = ft.load(old/'city.trc')
    town = ft.Map(head,sec)
    d = scene(town)
    d['paint'] = paint_marks(town)
    tail = add_models(town,makers())
    fit = Siting(d,np.frombuffer(sec[b'SURF'],'u1').reshape(2048,2048),sec[b'HGHT'],bounds_for(town))
    fit.fit(places())
    rows = make_things(town,fit)
    markings,more = road_marks(town,fit,rows)
    if markings:
        tail = add_models(town,markings,tail)
        rows.extend(more)
    narrow(sec,fit.objects)
    back = insert(town,rows)
    print('Added',len(rows),'things,',len(makers())+len(markings),'models. Smallest traffic margin %.3f m'%
          min(x['traffic'] for x in fit.log))
    save(old,new,head,order,sec,tail,back)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))

