"""run.py fit_j_winter OLD NEW. The keeper's lawn and the snow round town."""
from math import sin, cos, pi
import sys

import numpy as np

from toykit import Toys, Kit, rgb, M, TOY, BELT, CHUTE

FAIR, SNOW, SLED, ICE = 2048, 4096, 8192, 16384
red = ('gloss', rgb(163, 46, 39))
pine = ('gloss', rgb(30, 79, 70))
cream = ('gloss', rgb(247, 230, 184))
ink = ('rubber', rgb(42, 46, 54))
frost = ('gloss', rgb(180, 208, 222))
white = ('paintline', rgb(241, 246, 247))
cloth = ('fabric', rgb(32, 95, 82))
Y = np.array([0., 1., 0.])


def model():
    m = Kit()
    m.R[2, 2] = -1
    return m


def attach(k, pos, mesh, role=0):
    # Toy props never enter a static square. Keep their rows together.
    row = list(k.add[-1])
    if not row[6]:
        row[5] = len(k.things)+len(k.props)
    row[6] += 1
    k._mesh('wi_'+row[0]+'_'+str(role), pos, mesh, role)
    k.add[-1] = tuple(row)


def strip(k, name, pts, half, depth, flags=FAIR, rail=False):
    v = [.035, 6, 3, 1, 1] if rail else [0]*5
    k._make(CHUTE if rail else BELT, pts, v+[0, 0, 0, depth], half=half,
            flags=flags, use=[], name='wi_'+name)


def rink(k):
    o = np.array([308.85*1024, 231., 403.77*1024])
    def p(x, y, z):
        return o+M*np.array([x, y, z])
    m = model()
    strip(k, 'lawn', [p(-6.8,0,0),p(6.8,0,0)], 4.7, .32, FAIR|ICE)
    m.box(-6.8,-.32,-4.7,6.8,0,4.7,frost)
    # Pairs of blade marks catch the light. The ice is on timber baulks.
    for i in range(11):
        a = np.linspace(i*.65,i*.65+2.4,24)
        for r in (0,.065):
            path = np.column_stack([(4+i*.164+r)*np.cos(a),a*0+.008,(2+i*.157+r)*np.sin(a)])
            m.line(path,.018,white if i%3 else ('gloss',rgb(145,181,199)),.005)
    for z in (-4.68,4.68):
        m.box(-6.8,-.35,z-.03,6.8,-.105,z+.03,'boards')
    for x in (-6.78,6.78):
        m.box(x-.03,-.35,-4.7,x+.03,-.105,4.7,'boards')
    attach(k,o,m)
    boards = [((-6.8,-4.7),(-6.8,-1.05)),((-6.8,1.05),(-6.8,4.7)),
              ((-6.8,4.7),(-5.1,4.7)),((-.9,4.7),(6.8,4.7)),
              ((6.8,4.7),(6.8,-.75)),((6.8,-3.05),(6.8,-4.7)),
              ((6.8,-4.7),(-6.8,-4.7))]
    for j,((x,z),(u,v)) in enumerate(boards):
        a,b = p(x,.93,z),p(u,.93,v)
        strip(k,'board'+str(j),[a,b],.106,1.25,rail=True)
        m = model()
        d = np.hypot(x-u,z-v)
        with m.at(turn=np.degrees(np.arctan2(z-v,u-x))):
            m.box(0,-1.25,-.081,d,-.08,.081,cream)
            m.box(0,-.94,-.089,d,-.77,.089,pine)
            m.box(0,-.12,-.106,d,0,.106,red,bevel=.018)
            for xx in np.linspace(.07,d-.07,int(d/1.4)+2):
                m.box(xx-.026,-1.22,-.094,xx+.026,-.12,.094,'alu')
                for yy in (-.2,-.71):
                    m.box(xx-.014,yy,-.099,xx+.014,yy+.028,.099,'steel')
        attach(k,a,m)
    # The gate opens on to a spill of refrozen meltwater round the tree towards the tennis court.
    lane = [(6.8,-1.9),(9,-1.9),(11,-1.65),(12.6,-.64),(13.6,1),(14,3.3),
            (14,5.4),(14.42,7.8),(15.5,9.6),(16.6,10.6)]
    pts = [p(x,0,z) for x,z in lane]
    for j,a in enumerate(pts):
        a[1] = max(k.ground(a[0],a[2])+16,231-11*j)
    strip(k,'gutter',pts,.92,.30,FAIR|ICE)
    m = model()
    for a,b in zip(pts,pts[1:]):
        u,v = (a-o)/M,(b-o)/M
        m.bars(u-.14*Y,v-.14*Y,1.85,frost,.28,caps=True)
        m.lathe([(.925,-.26),(.925,0)],24,frost,u)
        for side in (-1,1):
            n = np.cross(Y,v-u)
            n *= side*.92/np.linalg.norm(n)
            m.bars(u+n-.13*Y,v+n-.13*Y,.09,'steel',.29,caps=True)
    attach(k,o,m)
    # Kiosk, with a low flat roof and a packing case at its west end.
    strip(k,'hire',[p(-5.1,2.45,5.77),p(-.9,2.45,5.77)],1.07,.18)
    m = model()
    m.box(-5.1,2.27,4.7,-.9,2.45,6.84,'felt')
    m.box(-5.1,-.32,4.7,-.9,.95,4.93,'boards')
    m.box(-5.1,.95,6.69,-.9,2.27,6.84,'wood')
    for x in (-5.1,-1.04):
        m.box(x,.95,4.7,x+.14,2.27,6.7,red)
    m.box(-5.12,.91,4.56,-.88,1,5.09,pine)
    m.box(-5.14,1.89,4.6,-.86,2.34,4.74,red)
    with m.at(-3,1.99,4.59,turn=180,scale=(-1,1,1)):
        m.letters('HOT CHESTNUTS',0,0,0,.245,cream,deep=.018,wide=3.9)
    for j in range(17):
        x = -5.04+j*.24
        m.box(x,.11,4.665,x+.21,.85,4.70,pine if j%2 else cream)
    m.box(-4.02,.27,4.62,-1.98,.7,4.66,red)
    with m.at(-3,.36,4.61,turn=180,scale=(-1,1,1)):
        m.letters('BOOT HIRE',0,0,0,.21,cream,deep=.014,wide=1.9)
    for j in range(6):
        x = -2.47+j*.229
        m.box(x,1.04,4.71,x+.15,1.16,5.01,ink)
        m.box(x,1.16,4.87,x+.15,1.36,5.01,ink)
        m.box(x+.055,1,4.69,x+.092,1.045,5.015,'chrome')
        for y in [1.16,1.21,1.26]:
            m.box(x+.022,y,4.854,x+.128,y+.017,4.89,cream)
    m.lathe([(.26,1),(.36,1.16),(.36,1.25)],16,'copper',(-4.24,0,4.9))
    for i in range(25):
        r = .057*np.sqrt(i)
        m.lathe([(.046,1.24),(.055,1.27),(.022,1.32)],6,'wood',(-4.24+r*cos(2.4*i),0,4.9+r*sin(2.4*i)))
    m.line([(x,1.86-.39*f*(1-f),4.54) for f in np.linspace(0,1,16) for x in [-5.1+4.2*f]],.018,ink)
    attach(k,o,m)
    for j,(x,u,z,v,h) in enumerate([(-5.1,-.9,4.7,4.93,.95),(-5.1,-.9,6.69,6.84,2.27),
                                     (-5.1,-4.96,4.7,6.7,2.27),(-1.04,-.9,4.7,6.7,2.27)]):
        strip(k,'hut'+str(j),[p(x,h,(z+v)/2),p(u,h,(z+v)/2)],(v-z)/2,h+.32)
    strip(k,'case',[p(-6.37,.84,5.55),p(-5.1,.84,5.55)],.65,1.16)
    m = model()
    m.box(-6.37,-.32,4.9,-5.1,.84,6.2,'boards')
    for x in (-6.2,-5.32):
        m.box(x,-.32,4.88,x+.074,.853,6.22,'steel')
    attach(k,o,m)
    strip(k,'plant',[p(4.3,1.5,5.74),p(6.7,1.5,5.74)],.92,1.82)
    m = model()
    m.box(4.3,-.34,4.82,6.7,1.5,6.66,cloth)
    for x in (4.43,5.45,6.55):
        m.box(x,-.34,4.8,x+.054,1.518,6.68,'wood')
    for j in range(9):
        m.box(6.7,.15+j*.116,5.15,6.75,.21+j*.116,6.4,'steel')
    for x in (4.75,5.06):
        m.tube([(x,.71,4.82),(x,.71,4.61),(x,.04,4.51)],.065,ink)
    attach(k,o,m)
    strip(k,'tower',[p(1,5.39,5.71),p(2.22,5.39,5.71)],.62,5.72)
    m = model()
    with m.at(1.61,-.32,5.71):
        m.box(-.61,0,-.62,.61,.62,.62,pine)
        m.mast(1.12,.52,5,7,.06,'alu',cross=True)
        m.box(-.89,4.68,-.52,.89,5.71,.27,ink)
        for i in range(6):
            x,y = (i%3-1)*.56,4.94+.49*(i//3)
            m.box(x-.218,y-.18,-.569,x+.218,y+.18,-.51,'lamp')
    attach(k,o,m)


def runner(tray):
    m = model()
    if tray:
        m.box(-.32,.02,-.39,.32,.055,.39,'alu',bevel=.014)
        for i in (-1,1):
            m.box(.31*i-.014,.025,-.39,.31*i+.014,.095,.39,'chrome')
            m.box(-.32,.025,.38*i-.015,.32,.095,.38*i+.015,'chrome')
        m.box(-.27,.055,-.32,.27,.06,.32,red)
    else:
        for i in (-1,1):
            m.line([(.23*i,.022,-.6),(.23*i,.022,.4),(.23*i,.07,.56),(.23*i,.17,.63)],.04,'steel',.044)
            for z in (-.39,.33):
                m.box(.23*i-.03,.04,z-.032,.23*i+.03,.18,z+.032,'wood')
                m.box(-.28,.13,z-.034,.28,.17,z+.034,red)
        for x in np.linspace(-.24,.24,6):
            m.box(x-.042,.17,-.54,x+.042,.205,.49,'oak',bevel=.009)
        m.tube([(-.23,.17,.63),(0,.08,.94),(.23,.17,.63)],.016,red)
    return m


def hills(k):
    table = list(TOY.iter_unpack(k.sec[b'TOYS']))
    points = np.frombuffer(k.sec[b'TPTS'],'<f4').reshape(-1,4)
    def track(word):
        i,n = table[k.rows[word]][3:5]
        return points[i:i+n,:3].astype(float)
    def ground(path):
        return np.array([(x*1024,k.ground(x*1024,z*1024),z*1024) for x,z in path])
    def lay(name,path,half,ramp,tray=False):
        spans = np.r_[0,np.cumsum(np.linalg.norm(np.diff(path,axis=0),axis=1))]/M
        n = int(np.ceil(spans[-1]/.63))
        d = np.linspace(0,spans[-1],n+1)
        pts = np.stack([np.interp(d,spans,col) for col in np.asarray(path).T],1)
        mound = np.maximum(0,1-abs((d-ramp)/1.74))
        pts[:,1] += M*(.079+.32*mound**1.3)
        # A packed centre with a broken lip on both sides of the plough.
        k.chute(pts,half,friction=.012,speed=10,end=0,side=False,name='wi_'+name,
                flags=SNOW|SLED,use=[])
        o = pts[0]
        m = model()
        rows = []
        grooves = [[],[]]
        for i,(q,tangent) in enumerate(zip((pts-o)/M,np.gradient(pts,axis=0))):
            right = np.cross(Y,tangent)
            right /= np.linalg.norm(right)
            for j,side in enumerate((-1,1)):
                grooves[j].append(q+right*(side*.22+.071*sin(.64*d[i]))+Y*.009)
            row = []
            for w,h in [(-1.17,-.2),(-1,.056),(-.87,0),(.87,0),(1,.056),(1.17,-.2)]:
                lift = h-(.34*mound[i] if abs(w)>1 else 0)
                if abs(w)>=1:
                    w *= 1+.044*sin(1.82*i+3*w)
                    if h>0:
                        lift += .033*sin(2.1*i+w)+.037
                row.append(q+right*half*w+Y*lift)
            rows.append(row)
        for a,b in zip(rows,rows[1:]):
            for j in range(5):
                m.quads([[a[j],b[j],b[j+1],a[j+1]]],white if j!=2 else frost,two=True)
        for groove in grooves:
            m.line(groove,.032,('gloss',rgb(146,179,200)),.006)
        attach(k,o,m)
        attach(k,o,runner(tray),3)
        print(name,'%.2f m, fall %.2f m'%(spans[-1],(pts[0,1]-pts[-1,1])/M))
    lay('castle',ground([(169,311.12),(166,310.55),(161.5,311.05),(158.6,311.27),(156,311.63),(154.3,311.35)]),1.18,19)
    park = track('sea_tea_tray')
    lay('tray',np.vstack([park,ground([(329.8,393.55),(330.75,393.94),(331.14,395.12),
                                        (331.24,397.05),(330.72,399.18),(329.26,400.23),(328.15,400.53)])]),.69,6,True)
    lay('green',ground([(169,269.12),(168.68,266),(169.63,263.8),(171.9,261.86),
                        (173.5,261.32),(176,261.38),(179.7,261.29)]),1.03,12,True)
    ash = track('weir_ash')
    ash[0] += .54*(ash[1]-ash[0])
    lay('ash',ash,.55,23)
    slip = next(t for t in k.things if int(t['mesh'])==k.names.index('bq_slip')+k.head[3])
    a = int(slip['yaw'])*pi/32768
    along = np.array([cos(a),0,sin(a)])
    across = np.array([sin(a),0,-cos(a)])
    lay('slip',[slip['p']+M*(along*d+across*2.04+Y*(.06-.1853*max(0,d)))
                for d in (-9,0,24)],.45,15,True)


def snow(k):
    import holds
    import shapely as g
    # The ridge caps already know the run of every pitch. Keep only centres,
    # axes and half lengths. Negative length means the underside of an arch.
    where = []
    for t in k.things:
        if t['far'] <= 0:
            continue
        name = k.names[int(t['mesh'])-k.head[3]]
        o = t['p'].astype(float)
        a = int(t['yaw'])*pi/32768
        scale = int(t['scale'])/4096
        axis = np.array([cos(a),0,sin(a)])
        if name.startswith(('roof_ridge_', 'roof2_ridge_slate_')):
            length = .5*float(name.split('_')[-1])*M*scale
            where.append((*o,axis[0],axis[2],length))
        if name=='greens_rose_arch':
            for dx in (-.83,0,.83):
                p = o+M*scale*(dx*axis+Y*(1.9+.72*np.sqrt(1-(dx/1.2)**2)))
                where.append((*p,axis[0],axis[2],-1))
        if name=='fountain':
            # The stone drum in BODY carries her at 420, including the bowl.
            p = o+Y*424*scale
            k.lift([(*p,0),(*p,1)],radius=2040*scale/M,rail=0,flags=SNOW|ICE,
                   use=[],name='wi_basin'+str(len(k.add)))
            m = model()
            for r,h in ((2040,0),(1080,780),(526,1470)):
                m.lathe([(r/M*scale,(h-96)/M*scale),(r/M*scale,h/M*scale)],40,frost)
            for i in range(27):
                a = 2*pi*i/27
                m.lathe([(.009,.9+.43*sin(i*2.8)),(.058,1.8)],6,white,(2.54*cos(a),0,2.54*sin(a)))
            attach(k,p,m)
    k.order.append((b'WINR',24))
    k.sec[b'WINR'] = np.asarray(where,'<f4').tobytes()
    print('ridge and arch points',len(where))
    town = holds.Town(k.head,k.sec)
    road = k.surf&8!=0
    # Long straight kerbs only, one heap in a 24 m square. Leave openings
    # and junctions clear. The thin edge at the pavement is an easy step.
    used = set()
    copies = {}
    for axis in (0,1):
        r = road if axis==0 else road.T
        rows = np.argwhere(r[:-1,:]!=r[1:,:])
        for i,j in rows[::7]:
            if min(i,j,2047-i,2047-j)<8 or (i//40,j//40)[::1-2*axis] in used:
                continue
            sign = 1 if r[i,j] else -1
            edge = i+1
            if not r[edge-1 if sign==1 else edge,j-4:j+5].all():
                continue
            if r[edge if sign==1 else edge-4:edge+4 if sign==1 else edge,j-4:j+5].any():
                continue
            x,z = np.array([edge+.83*sign,j+.5])[::1-2*axis]*256
            y = k.ground(x,z)
            dx,dz = ((174,545) if axis==0 else (545,174))
            if abs(k.ground(x-dx,z-dz)-k.ground(x+dx,z+dz))>50:
                continue
            if len(town.obstacles(g.box(x-dx,z-dz,x+dx,z+dz),y+8,y+880,240)):
                continue
            used.add((i//40,j//40)[::1-2*axis])
            k.soft((x-dx,y-30,z-dz),(x+dx,y+102,z+dz),depth=.18,stuff=4,flags=SNOW,
                   use=[],name='wi_drift'+str(len(used)))
            pos = (x,y,z)
            if axis not in copies:
                m = model()
                with m.at(scale=(dx/M,1,dz/M)):
                    m.lathe([(1.08,-.082),(1.02,.12),(.83,.21),(.57,.235)],10,white)
                attach(k,pos,m)
                copies[axis] = k.props[-1]
            else:
                row = list(k.add[-1])
                row[5:7] = len(k.things)+len(k.props),1
                k.add[-1] = tuple(row)
                t = copies[axis].copy()
                t['p'] = pos
                k.props.append(t)
            if len(used)>=280*(axis+1):
                break
    print('drifts',len(used))


def main(old,new):
    k = Toys(old,checks='off')
    rink(k)
    hills(k)
    snow(k)
    print(len(k.add),'toys',len(k.props),'things',sum(len(t)//3 for _,_,t,_ in k.models),'triangles')
    k.save(new)


if __name__=='__main__':
    main(*sys.argv[1:])
