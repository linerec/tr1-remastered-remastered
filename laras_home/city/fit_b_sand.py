"""run.py fit_b_sand OLD NEW. City y up. Only beach_plan needed to query heights."""
import math
from functools import lru_cache
import beach_plan as plan

M = 434.
K = M/1024
LOW = -2560.
GROYNES = []
for i in range(len(plan.GROYNE_V)):
    (a,b), (u,v), length, _, _ = plan.groyne(i)
    GROYNES.append((a,b,(u-a)/(K*length),(v-b)/(K*length),length))


def clamp(t):
    return min(1., max(0., t))


def smooth(t):
    t = clamp(t)
    return t*t*(3-2*t)


def strand(v):
    """Metres off the wall, the line left by a spring high tide."""
    bend = 4.6*math.exp(-((v-25.65)/2.25)**2)+2.35*math.exp(-((v-43.36)/2.)**2)
    return 14.2+1.21*math.sin(.49*v)+.54*math.cos(1.24*v)+.24*math.sin(2.55*v)+bend


TOES = ((337.74,25.65,-4.788),(338.15,43.34,-4.704),(339.18,57.31,-4.558),
        (331.07,16.,-4.321),(337.42,74.65,-4.122))


def bed(u, v, banks=True):
    sin, cos, exp = math.sin, math.cos, math.exp
    x = (u-plan.wall(v))/K
    d = x-strand(v)
    # A convex berm with the lower face spread out as a very shallow apron.
    h = .48-.015*d+.98*smooth(-d/15)+.055*exp(-(d/.93)**2)
    h += (.29+.19*sin(v*.8))*exp(-((x-1.3-.53*cos(v))/2.4)**2)
    h += (.065*sin(.85*v+.47*x)+.052*cos(.43*v-.88*x)+.032*sin(2.2*v+1.2*x))*smooth(-d/6)
    h += .027*sin(.28*x+.64*v)+.015*cos(.46*x-.83*v)
    h -= .042*smooth((x-22)/12)+.013*max(0.,x-41)**1.55
    # The northern beach narrows into the slipway and the deep-water quay.
    h -= smooth((v-94)/25)*max(0.,x-5)*.083
    h -= 5*smooth((v-117)/10)+4*smooth((5-v)/5)
    for q in (9.5,17.,29.8,35.,45.8,52.75,61.,72.,80.,92.):
        if abs(v-q)>3:
            continue
        t = (v-q)/K+.047*x+.67*sin(.34*x+q)+.29*sin(.81*x-q)
        h -= .111*exp(-(t/(.48+.011*max(0.,x)))**2)*smooth((x-10)/9)
    # Shallow scour with a retaining lip. Never a water polygon outside the bowl.
    a,b = plan.WRECK
    dx,dz = (u-a)/K,(v-b)/K
    r = math.hypot((dx-.18*dz+.36*sin(.81*dz))/3.45,dz/(7.68 if dz>0 else 9.))
    if r < 1.6:
        h += (.31+.015*sin(dz)-h)*smooth((1.6-r)*2)
        h -= .37*smooth((1.12-r)*2.2)
    # Blend into the buried last riser on front4. Its promenade runs
    # downhill: no two flights have the same number of risers.
    for tx,tz,ty in TOES:
        if abs(v-tz)<3:
            d = math.hypot(u-tx,v-tz)/K
            h += (ty-LOW/M-h)*smooth((6.-d)/4.25)
    if banks:
        for a,b,c,s,length in GROYNES:
            if abs(v-b)>8: continue
            dx,dz = (u-a)/K,(v-b)/K
            t,l = (dx*c+dz*s)/length,dz*c-dx*s
            f = plan.bank(t)
            if b==76.: f *= smooth((math.hypot(u-337.42,v-74.65)/K-1.44)/1.02)
            if f<=0.: continue
            h += f*(.65*exp(-(l/3.35)**2) if l<0. else -.45*exp(-(l/2.46)**2))
            r = math.hypot((t-.727)*length/4.4,(l-2.23+.13*sin(x)) / 1.14)
            if r<1.69:
                h += (.309-h)*smooth((1.69-r)*2.1)*smooth((l-.32)/.48)
                h -= .362*smooth((1.07-r)*2.12)
    return max(-1700/M,h-3*smooth((x-55)/14))


@lru_cache(maxsize=8192)
def vertex(i,j,banks):
    return 2*round((LOW+M*bed(i/4,j/8,banks))/2)


def sand_y(u,v,banks=True):
    """The actual diagonal of the drawn quarter by eighth block cells."""
    i,j = math.floor(4*u),math.floor(8*v)
    f,g = 4*u-i,8*v-j
    a,d = vertex(i,j,banks),vertex(i+1,j+1,banks)
    if f>g:
        return (1-f)*a+(f-g)*vertex(i+1,j,banks)+g*d
    return (1-g)*a+(g-f)*vertex(i,j+1,banks)+f*d


def base_y(u,v):
    return sand_y(u,v,False)


import os
from pathlib import Path
import shutil
import struct
import sys
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd
import addcar
from pack import MESH, THING, VERTEX
from landmarks import FLOR

ART = Path('build/street/job_b_mats/art')
SHEETS = 'sand_dry sand_trodden sand_damp sand_wet sand_ripple shingle wrack pool_floor'.split()


def pictures(src,dst):
    from fit_s_shops2 import _bc7_mode6_level
    levels = [[] for i in range(11)]
    with (src/'street.tex').open('rb') as f:
        h = list(struct.unpack('<8I',f.read(32)))
        assert h[:2]==[0x54525453,1024] and h[3:5]==[2,11]
        base = h[2]
        h[2] += len(SHEETS)
        assert h[2]<=192
        for name in SHEETS:
            im = Image.open(ART/(name+'.png')).convert('RGB').resize((1024,1024),Image.Resampling.LANCZOS)
            q = (np.asarray(im,np.float32)/255.)**2.2
            # The alpha carries shallow relief. Remove the long slopes already in the photograph.
            lum = q.mean(2)
            height = nd.gaussian_filter(lum,2,mode='wrap')-nd.gaussian_filter(lum,13,mode='wrap')
            q = np.dstack((q,np.clip(.5+height*1.8,0,1)))
            for m in range(11):
                data = q.copy()
                data[:,:,:3] **= 1/2.2
                levels[m].append(_bc7_mode6_level(np.rint(data*255).astype('u1')))
                if len(q)>1:
                    n = len(q)//2
                    q = q.reshape(n,2,n,2,4).mean((1,3))
            print(name, q.ravel().round(3),flush=True)
        tmp = dst/'street.tex.new'
        with tmp.open('wb') as out:
            out.write(struct.pack('<8I',*h))
            for m,extra in enumerate(levels):
                size = max(1,256>>m)**2*16
                for _ in range(base):
                    out.write(f.read(size))
                for page in extra:
                    assert len(page)==size
                    out.write(page)
            shutil.copyfileobj(f,out)
        os.replace(tmp,dst/'street.tex')
    print('Street sheets',base,'to',h[2]-1)
    return base


# Vertices in city units, the same order as city_sand.h. End rows meet the deep bed.
I0 = 328*4
NI,NJ = 193,1025


def terrain():
    y = np.full((NI,NJ),-4260,'<i2')
    for j in range(NJ):
        v = j/8
        for i in range(max(0,math.floor(plan.wall(v)*4)-6-I0), NI):
            y[i,j] = vertex(I0+i,j,True)
    return y


def imprint(src,dst,y,head,sec,things,names):
    """Patch this bay alone, retaining the rest of the shore, including combe and rivers."""
    from fit_shore import grid, contacts, world
    atlas = np.empty((2048,2048,4),'u1')
    with (src/'shore.bin').open('rb') as f:
        assert f.read(8)==b'SHORE001'
        for j in range(0,2048,32):
            for i in range(0,2048,32):
                p = f.read(4)
                atlas[j:j+32,i:i+32] = (np.frombuffer(p,'u1') if any(p) else
                                         np.frombuffer(f.read(4096),'u1').reshape(32,32,4))
    img = Image.new('L',(2048,2048))
    draw = ImageDraw.Draw(img)
    mesh = np.frombuffer(sec[b'MESH'],MESH)
    vert,ix = np.frombuffer(sec[b'VERT'],VERTEX),np.frombuffer(sec[b'INDX'],'<u4')
    x,_,z = things['p'].T/1024
    for t in things[(x>322)&(x<440)&(z<149)&(things['scale']>0)]:
        k = int(t['mesh'])
        if not head[3]<=k<head[4] or names[k-head[3]].split('.')[0] in ('mud','beach'): continue
        m = mesh[k]
        if t['p'][1]-m['r']*t['scale']/4096>-2360: continue
        a,n = m['first'][0],m['count'][0]
        if not n: continue
        tri = world(t,vert['p'][ix[a:a+n].reshape(-1,3)+m['base']],m['scale'])
        contacts(draw,tri)
    # The centre is on a row of vertices. Suppress isolated pools in the
    # signed offshore distance so no trains of breakers originate there.
    bed = (y[:-1,1::2].T.astype(float)+y[1:,1::2].T)*.5
    depth = (LOW-bed)/M
    wet = np.frombuffer(sec[b'SURF'],'u1').reshape(2048,2048).T[:512,I0:I0+192]&7
    bank = np.array([plan.wall((j+.5)/4) for j in range(512)])[:,None]
    x = ((np.arange(I0,I0+192)+.5)/4-bank)/K
    sea = np.logical_and.accumulate((depth>0)[:,::-1],axis=1)[:,::-1]
    delta = (nd.distance_transform_edt(sea)-nd.distance_transform_edt(~sea)-np.where(sea,.5,-.5))*256/M
    wall = nd.distance_transform_edt(~np.asarray(img,bool)[:544,I0-16:I0+208])[:512,16:-16]*256/M
    field = atlas[:512,I0:I0+192]
    # Wash loses energy up the slope and at the ends of the bay.
    reach = np.clip((128-np.arange(512)[:,None]/4)/8,0,1)*np.clip((2.8-depth)/1.6,0,1)
    patch = np.stack([grid(delta,-16,16),grid(depth,-2,6),grid(-reach,-1,1),grid(wall,0,4)],2)
    keep = (wet==6)&(x>-.4)&(x<84)
    field[keep] = patch[keep]
    tmp = dst/'shore.bin.new'
    with tmp.open('wb') as f:
        f.write(b'SHORE001')
        for row in atlas.reshape(64,32,64,32,4).transpose(0,2,1,3,4):
            for tile in row:
                c = tile[0,0]
                f.write(c.tobytes() if c.any() and (tile==c).all() else bytes(4)+tile.tobytes())
    os.replace(tmp,dst/'shore.bin')
    print('Shore samples',keep.sum())


def uv(a):
    return np.rint(np.clip(np.asarray(a)/16+.5,0,1)*65535).astype('<u2')


def sheet(y,lo,hi,base):
    # A common lattice, shared normals across mesh boundaries.
    dx,dz = np.gradient(y.astype(float),256.,128.)
    i,j = np.mgrid[0:NI-1,lo*8:hi*8]
    land = np.array([plan.wall(k/8) for k in range(NJ)])
    q = (i+I0)/4-land[j]
    keep = (q>-.95)&(q<31.5)&(y[i,j]>-4260)
    i,j = i[keep],j[keep]
    idx = i*NJ+j
    face = idx[:,None]+np.array([0,NJ,NJ+1,0,NJ+1,1])
    used,t = np.unique(face.ravel(),return_inverse=True)
    a,b = np.divmod(used,NJ)
    v = np.zeros(len(a),VERTEX)
    pos = np.stack([(a+I0)*256,y[a,b],b*128],1)
    n = np.stack([-dx[a,b],np.ones(len(a)),dz[a,b]],1)
    v['n'] = np.rint(n*(127/np.linalg.norm(n,axis=1))[:,None])
    v['ao'] = 255
    v['m'] = 62
    dist = ((a+I0)/4-land[b])/K-np.array([strand(k/8) for k in range(NJ)])[b]
    v['uv'][:,0] = uv(dist/10)
    v['uv'][:,1] = uv(5+base*.01)
    return pos,v,t.reshape(-1),dist


def old_floor(sec):
    p = np.frombuffer(sec[b'PLAT'],FLOR).copy()
    x,y,z = p['a'].T
    take = (x>324*1024)&(x<380*1024)&(z<134*1024)&(y<-1400)&(abs(p['thick']-9*M)<1)&np.isin(p['surface'],[2,3])
    # Keep indices stable for SHIP and saved positions. Park above-bed strips below the sea floor.
    for key in ('a','b'):
        p[key][take,1] = -4800
    p['thick'][take] = 1
    p['half'][take] = 1
    sec[b'PLAT'] = p.tobytes()
    print('Old PLAT strips retired',take.sum())



def distant(pos,t,lo,hi):
    """Contract each row in order; preserve every boundary corner shared with a near mesh."""
    i = np.rint(pos[:,0]/256).astype(int)-I0
    j = np.rint(pos[:,2]/128).astype(int)
    ids = np.full((NI,NJ),-1,int)
    ids[i,j] = np.arange(len(i))
    rows = np.arange(NJ)
    keep = rows%4==0
    for x,z,c,s,length in GROYNES:
        keep |= abs(rows/8-z)<1.65
    r = np.maximum.accumulate(rows*keep)[j]
    u = np.where((r==lo*8)|(r==hi*8),i,i-i%2)
    # The landward edge runs behind the wall, the eastern one below the bed.
    imin = (ids>=0).argmax(0)
    imax = NI-1-(ids[::-1]>=0).argmax(0)
    snap = ids[np.clip(u,imin[r],imax[r]),r]
    assert snap.min()>=0
    face = snap[t].reshape(-1,3)
    a,b,c = face.T
    return face[(a!=b)&(b!=c)&(c!=a)].ravel()


def pools(pos,v,t,base):
    # A still horizontal sheet intersects the bowl, carrying the local depth
    # in UV.x. Only cells touching water need the second surface.
    a,b = pos[:,0]/1024,pos[:,2]/1024
    dx,dz = (a-plan.WRECK[0])/K,(b-plan.WRECK[1])/K
    bowl = np.hypot((dx-.18*dz+.36*np.sin(.81*dz))/3.45,dz/np.where(dz>0,7.68,9.))<1.02
    offwall = (a-np.array([plan.wall(j/8) for j in range(NJ)])[(b*8).astype(int)])/K
    for x,z,c,s,length in GROYNES:
        dx,dz = (a-x)/K,(b-z)/K
        along,off = dx*c+dz*s,dz*c-dx*s
        bowl |= np.hypot((along-.727*length)/4.4,(off-2.23+.13*np.sin(offwall))/1.14)<1.01
    face = t.reshape(-1,3)
    found = face[((pos[:,1]<-2464)&bowl)[face].any(1)]
    used,index = np.unique(found.ravel(),return_inverse=True)
    q,d = pos[used].copy(),v[used].copy()
    d['uv'][:,0] = uv((-2464-q[:,1])/M)
    d['uv'][:,1] = uv(3+base*.01)
    d['n'] = (0,127,0)
    q[:,1] = -2464
    return np.vstack((pos,q)),np.r_[v,d],np.r_[t,index.ravel()+len(v)]


def main(old,new):
    src,dst = Path(old),Path(new)
    assert src.resolve()!=dst.resolve()
    dst.mkdir(parents=True,exist_ok=True)
    base = pictures(src,dst)
    y = terrain()
    head,order,sec = addcar.load(src/'city.trc')
    names = sec[b'PNAM'].decode().split(chr(0))
    things = np.frombuffer(sec[b'THNG'],THING).copy()
    mesh = np.frombuffer(sec[b'MESH'],MESH).copy()
    old_floor(sec)
    # Keep the original setting depths of the shore statue and the chess
    # rocks. The loose ball starts at contact. Shore relocates the piano.
    for label,offset in (('nod_shore_chess',-.05),('nod_ball_print',.002),('nod_shore_statue',.10)):
        if label not in names: continue
        for i in np.flatnonzero(things['mesh']==head[3]+names.index(label)):
            u,_,v = things['p'][i]/1024.
            if 0<v<118 and 0<u-plan.wall(v)<18 and things['scale'][i]:
                things['p'][i,1] = sand_y(u,v)+offset*M
    if b'SAND' not in sec: order.append((b'SAND',2))
    sec[b'SAND'] = y.tobytes()
    imprint(src,dst,y,head,sec,things,names)
    # Reuse the original long-range foreshore placements. Keep their chunk
    # ownership, centres in the same neighbourhood, no new prop/mesh IDs.
    parts = {'mud.0.1':(0,32),'mud.0.0':(32,55),'beach.0.0':(55,81),
             'beach.0.-1':(81,110),'beach.0.-2':(110,128)}
    things['scale'][things['mesh']==head[3]+names.index('mud.1.1')] = 0
    vs,ts = [sec[b'VERT']],[sec[b'INDX']]
    nv,nt = len(vs[0])//VERTEX.itemsize,len(ts[0])//4
    for name,(lo,hi) in parts.items():
        k = head[3]+names.index(name)
        single, = np.flatnonzero(things['mesh']==k)
        row,m = things[single],mesh[k]
        pos,v,t,_ = sheet(y,lo,hi,base)
        far = distant(pos,t,lo,hi)
        ground_count = len(t)
        pos,v,t = pools(pos,v,t,base)
        far = np.r_[far,t[ground_count:]]
        pos,v,t = details(pos,v,t,lo,hi,base)
        row['p'] = np.rint(row['p']/2)*2
        assert row['yaw']==0 and row['scale']==4096
        p = (pos-row['p'])*[1,1,-1]
        assert abs(p).max()<65534
        v['p'] = np.rint(p/2)
        m['c'] = (p.min(0)+p.max(0))*.5
        m['r'] = np.linalg.norm(p-m['c'],axis=1).max()+4
        m['base'],m['scale'] = nv,2
        m['first'] = nt,nt+len(t),0
        m['count'] = len(t),len(far),0
        m['near'][0] = m['r']+24*M
        print(name,len(v),'vertices, triangles near/far',len(t)//3,len(far)//3)
        vs.append(v.tobytes())
        ts.append(np.r_[t,far].astype('<u4').tobytes())
        nv += len(v)
        nt += len(t)+len(far)
    sec[b'MESH'],sec[b'THNG'] = mesh.tobytes(),things.tobytes()
    sec[b'VERT'],sec[b'INDX'] = b''.join(vs),b''.join(ts)
    addcar.save(str(dst/'city.trc'),head,order,sec)


def details(pos,v,t,lo,hi,base):
    import random
    from collections import Counter
    rng = random.Random(27200+lo)
    r,choose = rng.uniform,rng.choice
    counts = Counter()
    xyz,ink,tri,finish = [],[],[],[]
    types = ['shell','razor','flint','coal','spar','weed','jelly','sandal']

    # Small relief uses the same grid as the walker. Dark edges sink into
    # the slope, instead of every stick balanced on a single centre point.
    def place(u,z,ang):
        c,s = math.cos(ang),math.sin(ang)
        def point(x,w,h):
            a,b = u+K*(x*c-w*s),z+K*(w*c+x*s)
            return (a*1024,sand_y(a,b)+h*M,b*1024)
        return point

    def add(points,colour,faces):
        start = len(xyz)
        xyz.extend(points)
        ink.extend([colour]*len(points))
        tri.extend((a+start,b+start,c+start) for a,b,c in faces)

    def shell(pt,x,w,h,col,n,fluted=False):
        points = [pt(.07*x,0,h)]
        for j in range(n):
            a = j*math.tau/n
            size = r(.85,1.15)
            points.append(pt(x*math.cos(a)*size,w*math.sin(a)*size,-.005))
        if fluted:
            points += [pt(x*math.cos(j*math.tau/n)*.78,w*math.sin(j*math.tau/n)*.78,
                          h*(.43 if j%2 else .81)) for j in range(n)]
        faces = []
        for j in range(n):
            a,b = 1+j,1+(j+1)%n
            if fluted:
                faces.extend(((0,n+a,n+b),(n+a,a,b),(n+a,b,n+b)))
            else: faces.append((0,a,b))
        add(points,col,faces)

    def strip(pt,spine,col):
        # Cross sections with an off-centre crown, for folded wrack and split spars.
        points,faces = [],[]
        for x,z,w,h in spine:
            j = len(points)
            points.extend((pt(x,z-w,-.004),pt(x,z-w*.22,h),pt(x,z+w,-.004)))
            if j:
                for k in (j,j+1):
                    faces.extend(((k-3,k,k+1),(k-3,k+1,k-2)))
        add(points,col,faces)

    def item(u,z,kind):
        if not lo<=z<hi: return
        counts[kind] += 1
        before = len(xyz)
        pt = place(u,z,r(-3.14,3.14))
        if kind=='shell':
            s = r(.016,.049)
            shell(pt,s,.82*s,s*.46,choose((0xf7e6bf,0xffeee0,0xba9181,0x383951,0xffcdba)),10,True)
        if kind=='razor':
            a = r(.045,.093)
            strip(pt,[(-a,0,.007,.008),(0,.006,.017,.017),(a,0,.011,.009)],choose((0xe1c6a7,0xffebd5,0xcda986)))
        if kind in ('flint','coal'):
            a = r(.018,.068)
            col = 0x242328 if kind=='coal' else choose((0xa88e77,0x988c7e,0xe0d6c9,0x685957,0x525055,0xaca9a0))
            shell(pt,a,a*r(.52,1.),a*r(.28,.73),col,7)
        if kind=='spar':
            a = r(.22,.77)
            bend = r(-.17,.17)
            strip(pt,[(-a,0,.019,.021),(-a*.49,bend*.28,.062,.096),(.18*a,bend*.37,.047,.079),
                      (.69*a,bend*.79,.037,.06),(a,bend,.013,.035)],choose((0xb39c81,0x9d866a,0xbab29c)))
            strip(pt,[(0,bend*.36,.027,.055),(.14,.13,.021,.041),(.22,.19,.009,.018)],0xa99e89)
        if kind=='weed':
            for _ in range(rng.randrange(3,8)):
                pt = place(u,z,r(-3.14,3.14))
                length = r(.13,.54)
                bend = r(-.16,.16)
                strip(pt,[(length*j/5,bend*j/5+.032*math.sin(j*1.81),r(.012,.04),r(.009,.048))
                          for j in range(6)],choose((0x4e4821,0x434622,0x655025,0x362816)))
                if r(0,1)<.52:
                    shell(place(u+r(-.045,.045),z+r(-.045,.045),0.),.026,.018,.041,0x72642c,6)
        if kind=='jelly':
            shell(pt,.146,.134,.046,0xbab7b5,18,True)
            for i in range(4):
                a = i*math.pi/2
                shell(place(u+.016*math.cos(a),z+.016*math.sin(a),a),.031,.023,.052,0xb196ab,9)
        if kind=='sandal':
            strip(pt,[(-.13,0,.035,.012),(-.085,0,.052,.028),(-.015,.004,.046,.024),
                      (.082,0,.063,.032),(.134,-.006,.047,.023),(.146,-.012,.023,.009)],0x285568)
            for sign in (-1,1):
                points=[]
                for j in range(5):
                    x,z1 = -.032+.027*j,sign*(.051-.011*j)
                    h = .017+.063*math.sin(.69*j)
                    points.extend([pt(x,z1-.009,h),pt(x,z1+.009,h)])
                add(points,0xe98a4a,[(j,j+2,j+1) if k==0 else (j+2,j+3,j+1)
                                      for j in range(0,8,2) for k in range(2)])

        finish.extend([38300+types.index(kind)]*(len(xyz)-before))

    for _ in range(int((hi-lo)*3.8)):
        z = r(lo,hi)
        if not 5<z<110 or r(0,1)<.16+.14*math.sin(z*.87): continue
        u = plan.wall(z)+K*(strand(z)+rng.gauss(0,.34))
        for _ in range(rng.randrange(3,10)):
            du,dv = rng.gauss(0,.095),rng.gauss(0,.154)
            item(u+du,z+dv,choose(('flint','coal','flint','shell','shell','razor')))
        if r(0,1)<.34: item(u,z,'weed')
        if r(0,1)<.076: item(u,z,'spar')
        if r(0,1)<.71: item(u+K*r(-6.,12.),z,choose(('shell','flint','razor')))
    for u,z,k in ((338.82,43.53,'sandal'),(344.3,34.9,'jelly'),(350.7,62.2,'jelly'),
                  (345.2,18.25,'jelly'),(337.5,34.95,'spar')):
        item(u,z,k)
    print('strand',lo,dict(counts))
    if not tri: return pos,v,t
    pts,idx = np.asarray(xyz),np.asarray(tri)
    # Compute shared normals after quantization in the reflected local frame.
    local = np.rint(pts/2)*[1,1,-1]
    a,b,c = local[idx].transpose(1,0,2)
    g = np.cross(b-a,c-a)
    ok = np.linalg.norm(g,axis=1)>0
    normals = np.zeros_like(local)
    for col in idx.T:
        np.add.at(normals,col,g)
    n = np.linalg.norm(normals,axis=1)
    d = np.zeros(len(pts),VERTEX)
    d['m'] = 62
    above = np.array([(h-sand_y(x/1024,z/1024))/M for x,h,z in xyz])
    d['ao'] = np.clip(146+4400*above,126,255)
    d['n'] = np.rint(127*normals/np.maximum(n[:,None],1))
    rgb = np.asarray(ink)
    d['uv'][:,0] = ((rgb>>8)&0xf800)|((rgb>>5)&0x7e0)|((rgb>>3)&31)
    d['uv'][:,1] = finish
    used,index = np.unique(idx[ok].ravel(),return_inverse=True)
    return np.vstack((pos,pts[used])),np.r_[v,d[used]],np.r_[t,index.ravel()+len(v)]


if __name__=='__main__':
    main(*sys.argv[1:])
