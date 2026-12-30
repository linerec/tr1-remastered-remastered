"""Small two-weight skins. Distances in room metres, front +z."""
from math import cos, sin, pi
import struct
import numpy as np

WOOL, LEATHER, METAL, VOID, DROP, SEAM, WATER, FUR, SCALE, MARK = range(10)
NAVY = (39,45,60,WOOL)
EDGE = (77,82,92,WOOL)
INK = (24,22,26,LEATHER)
GOLD = (218,159,76,METAL)
DARK = (5,6,10,VOID)
WET = (169,192,211,DROP)
TAU = 2*pi


def unit(x):
    return x / max(np.linalg.norm(x),1e-8)


class Mesh:
    def __init__(self):
        self.v, self.i = [], []
        self.n = []

    def pt(self, p, mat, bone, uv=(0,0)):
        b,c,t = bone if isinstance(bone,tuple) else (bone,bone,0)
        self.v.append((*p,*uv,*mat,b,c,round(t*255),0))
        self.n.append(np.zeros(3))
        return len(self.v)-1

    def tri(self,a,b,c):
        self.i.extend((a,b,c))
        p,q,r = (np.asarray(self.v[i][:3]) for i in (a,b,c))
        u,v,w = q-p
        x,y,z = r-p
        n = np.array((v*z-w*y,w*x-u*z,u*y-v*x))
        for i in (a,b,c):
            self.n[i] += n

    def join(self, a,b, loop=True):
        for j in range(0 if loop else 1,len(a)):
            self.tri(a[j-1],a[j],b[j])
            self.tri(a[j-1],b[j],b[j-1])

    def patch(self, rows, mat, bone):
        old = None
        for j,row in enumerate(rows):
            now = [self.pt(p,mat,bone,(i/(len(row)-1),j/(len(rows)-1))) for i,p in enumerate(row)]
            if old:
                self.join(old,now,False)
            old = now

    def rings(self, rings, mat, bone, sides=12):
        old = None
        for j,(x,y,z,r,s) in enumerate(rings):
            row = []
            for i in range(sides):
                a = TAU*i/sides
                p = (x+r*sin(a),y,z+s*cos(a))
                row.append(self.pt(p,mat,bone(p) if callable(bone) else bone,(p[0]*1.8+p[2],p[1])))
            if old:
                self.join(old,row)
            old = row

    def oval(self, p, size, mat, bone, sides=10, steps=6):
        x,y,z = p
        a,b,c = size
        self.rings([(x,y-b*cos(t),z,a*max(.01,sin(t)),c*max(.01,sin(t)))
                    for t in np.linspace(0,pi,steps+1)],mat,bone,sides)

    def tube(self, path, radius, mat, bone, sides=6):
        pts = np.asarray(path,float)
        old = None
        for j,p in enumerate(pts):
            way = unit(pts[min(j+1,len(pts)-1)]-pts[max(j-1,0)])
            if old is None:
                axis = np.eye(3)[np.argmin(abs(way))]
            across = unit(np.cross(way,axis))
            axis = np.cross(across,way)
            r = radius[j] if isinstance(radius,list) else radius
            row = [self.pt(p+r*(axis*cos(t)+across*sin(t)),mat,bone(p) if callable(bone) else bone,(t/TAU,j*.3))
                   for t in np.arange(sides)*(TAU/sides)]
            if old:
                self.join(old,row)
            old = row

    def bytes(self,base):
        raw = bytearray()
        for q,n in zip(self.v,self.n):
            normal = np.rint(unit(n)*127).astype(int)
            raw += struct.pack('<3f4b2f8B',*q[:3],*normal,0,*q[3:])
        return raw,(np.asarray(self.i,'<u4')+base).tobytes()


def paint(side):
    # The same wool nap and running water determine both thread colour and relief.
    from PIL import Image
    rng = np.random.default_rng(1947)
    def noise(w,h):
        a = rng.standard_normal((h,w),dtype=np.float32)
        return np.asarray(Image.fromarray(a).resize((side,side),Image.Resampling.BICUBIC))
    y,x = np.indices((side,side))
    twill = .35*np.sin((x+y)*1.57)+.15*np.sin((x-y)*2.36)
    nap = noise(side,side)*.6+noise(113,180)*.31+twill
    wet = np.maximum(0,noise(95,41)+noise(21,18)*.46-.83)
    h = nap+.32*wet+.22*noise(27,31)
    dx,dy = (np.roll(h,1,k)-np.roll(h,-1,k) for k in (1,0))
    return np.clip(np.stack((128+dx*10,128+dy*10,127+21*h,134+wet*65+nap*16),-1),0,255).astype('u1')
