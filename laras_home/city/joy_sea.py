"""Joinery shared by the front and the park. Local drawings in metres."""
from math import cos, sin, radians, ceil
import numpy as np

import bodies
import holds
from kit import Kit, M, rgb
from toykit import Toys

X, Y, Z = np.eye(3)
K = M/1024
cream = ('gloss', rgb(232, 224, 199))
white = ('gloss', rgb(247, 242, 223))
red = ('gloss', rgb(159, 49, 41))
green = ('gloss', rgb(31, 90, 85))
blue = ('gloss', rgb(49, 109, 135))
gold = ('gloss', rgb(220, 160, 69))
sheet = ('fabric', rgb(194, 171, 139))
boards = [('boards',rgb(*c)) for c in ((129,111,91),(121,106,92),(145,125,101),
                                        (133,117,104),(130,113,92),(164,146,119),(138,118,96))]
zinc = ('alu',rgb(129,141,144))
oak = ('boards', rgb(165, 123, 84))
iron = ('metal', rgb(58, 66, 66))


def town(u, v, h):
    return np.array([u*1024, h*M, v*1024])


class Front(Toys):
    def __init__(self, old, order=None, sec=None):
        super().__init__(old, order, sec, checks='off')
        self.walls, self.grips = [], []
        self.labels = np.array(self.names)[self.things['mesh'].astype(int)-self.head[3]]

    def where(self, u, v, h=0):
        p = town(u, v, h)
        p[1] += self.ground(*p[::2])
        return p

    def near(self, kind, u, v, radius):
        q = self.things['p']
        return np.flatnonzero((self.labels == kind) & (self.things['far'] > 0) &
                              (np.hypot(q[:,0]-u*1024, q[:,2]-v*1024) < radius*M))

    def add_mesh(self, name, origin, kit, moving=False, far=170):
        self._mesh('sea_'+name, origin, kit, 0 if moving else 3)
        self.props[-1]['far'] = far*M
        if moving:
            # Use the kit's freshly appended prop as the first part of this toy.
            a = list(self.add[-1])
            assert a[6] == 0
            a[5:7] = [len(self.things)+len(self.props)-1, 1]
            self.add[-1] = tuple(a)

    def hold(self, a, b, kind, normal=(0,0), width=0, flags=holds.ROUTE):
        self.grips.append((a,b,normal,kind,flags,width*M,holds.NONE,0))

    def wall(self, a, b, width, depth, matter=10):
        assert abs(a[1]-b[1]) < .1 and np.linalg.norm(b-a) > 1
        self.walls.append((a[::2],b[::2],width*M/2,a[1]-depth*M,a[1],matter))

    def frames(self):
        # Only the spans in TOYS are drawn beyond the last town chunk.
        # Role 3 is fixed, including when the toy carries her somewhere else.
        base = len(self.things)
        pts = np.frombuffer(b''.join(self.points),'<f4').reshape(-1,4)[:,:3]
        first = len(self.sec.get(b'TPTS',b''))//16
        centres, groups = [], []
        for a in self.add:
            i,n,prop,count = a[3:7]
            centres.append(pts[i-first:i-first+n].mean(0))
            groups.append(self.props[prop-base:prop-base+count] if count else [])
        for part in self.props:
            if part['seed'] == 0x6a790003:
                i = np.argmin(np.linalg.norm(centres-part['p'],axis=1))
                groups[i].append(part)
        assert sum(map(len,groups)) == len(self.props)
        self.props = []
        for i,group in enumerate(groups):
            row = list(self.add[i])
            row[5:7] = [base+len(self.props) if group else -1,len(group)]
            self.add[i] = tuple(row)
            self.props.extend(group)

    def finish(self):
        if self.closed:
            return
        self.frames()
        s = self.sec
        s[b'WALL'] += np.array(self.walls,bodies.WALL).tobytes()
        # Cell order is part of the grip format. Keep old neighbours in their order.
        a = np.concatenate((np.frombuffer(s[b'HOLD'],holds.HOLD),np.array(self.grips,holds.HOLD)))
        x,z = ((a['a']+a['b'])[:,::2]/8192).astype(int).T
        cell = z*128+x
        ix = np.argsort(cell,kind='stable')
        s[b'HOLD'] = a[ix].tobytes()
        s[b'HCEL'] = np.searchsorted(cell[ix],np.arange(129*129)).astype('<u4').tobytes()
        super().finish()


class Yard:
    def __init__(self, k, origin, angle=0):
        self.k, self.origin = k, origin
        c,s = cos(radians(angle)),sin(radians(angle))
        self.axes = np.array([[c,0,s],[0,1,0],[s,0,-c]])
        self.m = Kit()
        self.m.R = self.axes*[1,1,-1]

    def p(self, x, y, z):
        return self.origin + np.array([x,y,z])@self.axes*M

    def ground(self, x, z):
        return (self.k.ground(*self.p(x,0,z)[::2])-self.origin[1])/M

    def save(self, name, moving=False, far=170):
        self.k.add_mesh(name, self.origin, self.m, moving, far)

    def slab(self, x0, z0, x1, z1, y, mat='boards', deep=.16, matter=10):
        if mat in ('boards','planks') and deep<.3:
            # The same weathered scaffold stock as the brewery, 9 mm open joints.
            along = x1-x0 >= z1-z0
            a,b,l,r = (x0,x1,z0,z1) if along else (z0,z1,x0,x1)
            n = max(1,round((r-l)/.24))
            cuts = np.linspace(a,b,ceil((b-a)/4.42)+1)
            for i in range(n):
                u,v = l+(r-l)*i/n+.0045,l+(r-l)*(i+1)/n-.0045
                for j,(c,d) in enumerate(zip(cuts,cuts[1:])):
                    f,g,h,k = (c,u,d-.007,v) if along else (u,c,v,d-.007)
                    self.m.box(f,y-deep,g,h,y,k,boards[(i+3*j)%len(boards)])
        else:
            mat = boards[2] if mat=='boards' else ('metal',rgb(111,123,126)) if mat=='metal' else mat
            self.m.box(x0,y-deep,z0,x1,y,z1,mat)
        mid = (z0+z1)/2
        self.k.wall(self.p(x0,y,mid),self.p(x1,y,mid),z1-z0,deep,matter)

    def post(self, x, z, lo, hi, w=.14, mat=cream):
        self.m.box(x-w/2,lo,z-w/2,x+w/2,hi,z+w/2,mat)
        self.k.wall(self.p(x-w/2,hi,z),self.p(x+w/2,hi,z),w,hi-lo)

    def ladder(self, x, z, lo, hi, sign=1):
        for i in (-1,1):
            self.m.bars([x+i*.28,lo,z],[x+i*.28,hi+.65,z],.053,green,caps=True)
            for h in np.linspace(lo+.14,hi-.18,2+int((hi-lo)/2)):
                self.m.bars([x+i*.28,h,z],[x+i*.28,h,z-sign*.19],.05,'steel')
        for h in np.arange(lo+.21,hi,.28):
            self.m.bars([x-.28,h,z],[x+.28,h,z],.042,'alu')
        self.k.hold(self.p(x,lo,z), self.p(x,hi,z),holds.LADDER,sign*self.axes[2,::2])

    def cable(self, a, b, mat='steel', bunting=False):
        a,b = np.array(a),np.array(b)
        self.m.bars(a,b,.033,mat,caps=True)
        if bunting:
            for i,p in enumerate(np.linspace(a,b,int(np.linalg.norm(b-a)/.48))[1:-1]):
                d = .16*(b-a)/np.linalg.norm(b-a)
                t = p-.32*Y+.1*Z
                self.m.quads([[p-d,p+d,t,t]],(cream,red,blue,gold)[i%4],two=True)
        self.k.hold(self.p(*a),self.p(*b),holds.LINE)

