"""Read the railway alignment from its own running surfaces, including the widened fan."""
import math
import numpy as np
import kit
from kit import rgb
from mesh import MAT
from pier_boards import PLAT
from builds_kit import M, INK, IRON, GOLD, MILK, RED, JADE

BRICK = 'brick_red',rgb(173,156,146)


def spans(town):
    # Distinguish the plate girders by the steel at the edge, not by length.
    steel = []
    for i,name in enumerate(town.names):
        if not name.startswith('viaduct.'):
            continue
        a,b = map(int,name.split('.')[1:])
        p,n,m,*_ = town.read(town.first+i,0)
        steel.append(p[m==MAT['plating']]/M+[a*56,0,b*56])
    steel = np.concatenate(steel)
    floors = np.frombuffer(town.s[b'FLOR'],PLAT)
    for row in floors[(abs(floors['thick']-1.1*M)<.5)&(floors['surface']==2)]:
        a,b = (row[t].astype(float)*[1,1,-1]/M for t in ('a','b'))
        d = (b-a)[[0,2]]
        length = np.linalg.norm(d)
        axis = d/length
        side = np.array([-axis[1],axis[0]])
        w = row['half']/M
        q = steel-(a+b)/2
        near = (abs(q[:,1])<1.98)&(abs(q[:,[0,2]]@axis)<length*.32)
        sidewall = abs(abs(q[near][:,[0,2]]@side)-w)<.38
        bow = ((abs(q[:,1])>4)&(abs(q[:,[0,2]]@axis)<length*.3)&(abs(q[:,[0,2]]@side)<w+1.6)&(q[:,1]>0)).any()
        kind = 'bow' if bow else 'girder' if sidewall.sum()>55 else 'arch'
        yield a,b,length,w,axis,side,kind


def barrel(k,l,w,y0,y1,g):
    # Each strip goes all the way to the springing line. The old single polygon
    # folds over itself when a low road rises towards the crown.
    crown = min(y0,y1)-1.25
    r = l*.5-.8
    h = min(4.4,r,max(crown-g-1.9,1.2))
    t = np.linspace(0,math.pi,15 if k.fine else 7)
    xs = l/2-r*np.cos(t)
    ys = crown-h+h*np.sin(t)
    top = y0+(y1-y0)*xs/l-.16
    for s in [-1,1]:
        z = s*(w-.025)
        q = [[(a,b,z),(c,d,z),(c,f,z),(a,e,z)] for a,b,c,d,e,f in zip(xs,ys,xs[1:],ys[1:],top,top[1:])]
        k.quads(q,BRICK,two=True,ao=.75)
    vault = [[(a,b-.024,-w),(c,d-.024,-w),(c,d-.024,w),(a,b-.024,w)] for a,b,c,d in zip(xs,ys,xs[1:],ys[1:])]
    k.quads(vault,('brick_dark',rgb(148,136,129)),two=True,ao=.62)
    if k.fine:
        for x in (0,l):
            k.box(x-.81,crown-h-.44,-w+.05,x+.81,min(y0,y1)-.22,w-.05,BRICK)
        for a,b,y,c in zip(xs, xs[1:],ys,ys[1:]):
            k.body(a,min(y,c),-w,b,min(y0,y1)-.29,w,'floor')


def viaduct(k,rows):
    for i,(a,b,l,w,axis,side,kind) in enumerate(rows):
        if kind == 'bow':
            continue
        turn = -math.degrees(math.atan2(axis[1],axis[0]))
        y0,y1 = a[1]+.3,b[1]+.3
        with k.at(a[0],0,a[2],turn):
            g = min(k.ground(0,0),k.ground(l,0))
            if kind=='arch':
                barrel(k,l,w,y0,y1,g)
            else:
                k.box(-.62,y0-1.72,-w+.04,.62,y0-.24,w-.04,BRICK)
                if k.fine:
                    # Keep the measuring plate separate from the lettering along the fascia.
                    clearance = math.floor(10*(min(y0,y1)-1.67-max(k.ground(t,0) for t in (l*.2,l*.5,l*.8))))/10
                    for s in (-1,1):
                        with k.at(l*.5,0,s*(w+.37),turn=0 if s>0 else 180):
                            k.name(f'{clearance:.1f} M',0,min(y0,y1)-1.45,0,2.13,.61,GOLD,INK)
                            k.name('BR '+str(101+i),0,min(y0,y1)+.58,0,1.56,.43,INK,MILK)
            # Tie the bearing course to the pier right through to the opposite fascia.
            k.box(-.79,max(g+1.8,y0-5.7)-.08,-w+.056,.79,y0-.38,w-.056,BRICK)
            # Fill the meeting wedge on the outer edge of a bend.
            for s in (-1,1):
                k.box(-.74,y0-1.61,s*w-.14,.74,y0+1.02,s*w+.14,BRICK)
                if k.fine and i%3==1:
                    for j in range(6):
                        x = .32*(j-2)
                        tip = (x,y0+1.8+.34*math.sin(j),s*(w+.28))
                        k.line([(0,y0+1.13,s*w),tip],.068,JADE)
                        k.tube([tip,(x*1.23,tip[1]+.24,tip[2]+.1*s)],.056,('gloss',rgb(135,90,145)),4)
            if k.fine:
                for s in (-1,1):
                    k.body(0,y0-.3,s*w-.12,l,y1+1.15,s*w+.12,'wall')


def fit(town):
    rows = list(spans(town))
    print('Railway', {kind:sum(r[-1]==kind for r in rows) for kind in ('arch','girder','bow')})
    def trim(p,n,m,ao,uv,t,offset,lod):
        # Move the painted bridge names past the stiffeners, leave shop lettering alone.
        q = p/M+offset
        for a,b,l,w,axis,side,kind in rows:
            if kind!='girder':
                continue
            d = q-(a+b)/2
            u = d[:,[0,2]]@axis
            v = d[:,[0,2]]@side
            hit = (m==MAT['gloss']) & (abs(u)<l*.49)&(abs(abs(v)-w)<.23)&(abs(d[:,1]-.26)<.8)
            p[hit] += np.sign(v[hit])[:,None]*np.array([side[0],0,side[1]])*(.17*M)
        pane = np.isin(m,[MAT['shop'],MAT['glass']])
        m[pane] = MAT['gloss']
        uv[pane] = kit._coded(rgb(66,78,77))
        return t
    town.build('viaduct',lambda k:viaduct(k,rows),56,trim)
    def goods(p,n,m,ao,uv,t,offset,lod):
        pane = np.isin(m,[MAT['glass'],MAT['shop']])
        m[pane] = MAT['gloss']
        uv[pane] = kit._coded(rgb(69,87,84))
        x,y,z = (p[t].mean(1)/M).T
        return t[~((m[t[:,0]]==MAT['gloss'])&(y>5.04)&(abs(z)>6.48)&(abs(x)<5.9))]
    def boards(k):
        for turn in (0,180):
            with k.at(turn=turn):
                k.name('KINGSMERE GOODS',0,5.01,6.84,11.4,.99,JADE)
    for name in ('goods_shed_.0.0','goods_shed'):
        if name in town.names and (town.things['mesh']==town.first+town.names.index(name)).any():
            town.build(name,boards,keep=goods)
