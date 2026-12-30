"""Fixed ironwork, decking and grips shared by the Close and the yards."""
import math
from collections import defaultdict
import numpy as np
import holds
from toykit import Kit, M, rgb, CHNK

X, Y, Z = np.eye(3)
ink = 'gloss', rgb(41, 74, 69)
ox = 'gloss', rgb(136, 54, 36)
cloth = 'fabric', rgb(206, 185, 146)
cord = 'wood', rgb(146, 111, 76)
boards = [('boards',rgb(*c)) for c in ((129,111,91),(121,106,92),(145,125,101),
                                        (133,117,104),(130,113,92),(164,146,119),(138,118,96))]


class Site:
    """Local metres along the front, up and out, as in the original buildings."""
    def __init__(self, works, name, pos, angle=0):
        self.work = works
        self.k = works.k
        self.name, self.o = name, np.array(pos, float)
        self.angle = angle
        c, s = math.cos(math.radians(angle)), math.sin(math.radians(angle))
        self.axes = np.array([[c,0,s], [0,1,0], [s,0,-c]])
        self.m = Kit()
        self.m.R = self.axes.copy()
        self.m.R[:,2] *= -1
        works.sites.append(self)

    def __call__(self, *p):
        return self.o+np.asarray(p).reshape(-1)@self.axes*M

    def ground(self, x, z):
        u, _, v = self(x,0,z)
        return (self.k.ground(u,v)-self.o[1])/M

    def hold(self, kind, a, b, n=Z*0, width=0, flags=0):
        self.work.grip(kind,self(a),self(b),(n@self.axes)[[0,2]],width,flags)

    def wall(self, a, b, half, low, high):
        self.work.walls.append((self(a)[[0,2]],self(b)[[0,2]],half*M,
                                self.o[1]+low*M,self.o[1]+high*M,1))

    def deck(self, a, b, half, thick=.09):
        a,b = self(a),self(b)
        side = np.cross(Y,b-a)
        side *= half*M/np.linalg.norm(side)
        self.work.faces.extend([(a-side,b-side,b+side,4),(a-side,b+side,a+side,4)])
        if abs(a[1]-b[1])<1 and thick>0:
            self.work.walls.append((a[[0,2]],b[[0,2]],half*M,a[1]-thick*M,a[1],1))

    def planks(self, a, b, half, thick=.075, count=5):
        a,b = np.asarray(a),np.asarray(b)
        self.deck(a,b,half,thick)
        d = np.cross(Y,b-a)
        d /= np.linalg.norm(d)
        for j in range(count):
            off = d*half*((2*j+1)/count-1)-Y*thick/2
            self.m.bars(a+off,b+off,2*half/count-.009,boards[j%len(boards)],thick,caps=True)

    def ladder(self, x, bottom, top, z):
        for i in (-1,1):
            self.m.bars((x+i*.27,bottom,z),(x+i*.27,top+.42,z),.057,'steel',caps=True)
        r = np.array([[x,y,z] for y in np.arange(bottom+.19,top+.08,.29)])
        self.m.bars(r-.27*X,r+.27*X,.035,'alu')
        self.hold(holds.LADDER,(x,bottom,z),(x,top,z),Z,flags=holds.TOP|holds.SOUND)


class Works:
    def __init__(self, k):
        self.k = k
        self.sites, self.grips, self.walls, self.faces = [], [], [], []
        self.names = np.asarray(k.names)[k.things['mesh']-k.head[3]]

    def building(self, kind, u, v):
        t = self.k.things
        ids = np.flatnonzero((self.names==kind+'.0.0') & (t['far']>0))
        d = np.linalg.norm(t['p'][ids][:,[0,2]]/1024-(u,v),axis=1)
        if not len(d) or d.min()>6:
            raise ValueError('missing '+kind)
        r = t[ids[d.argmin()]]
        return Site(self,kind,r['p'],int(r['yaw'])*180/32768)

    def grip(self, kind, a, b, normal=(0,0), width=0, flags=0):
        n = math.ceil(np.linalg.norm(b-a)/4095)
        for j in range(n):
            self.grips.append((a+(b-a)*j/n,a+(b-a)*(j+1)/n,normal,kind,flags,
                               width*M,holds.NONE,0))

    def finish(self):
        k = self.k
        s = k.sec
        s[b'WALL'] += np.array(self.walls,holds.bodies.WALL).tobytes()
        s[b'STEP'] += np.array(self.faces,'3f4,3f4,3f4,u4').tobytes()
        h = np.concatenate((np.frombuffer(s[b'HOLD'],holds.HOLD),np.array(self.grips,holds.HOLD)))
        cell = ((h['a']+h['b'])[:,[0,2]]/8192).astype(int)
        ids = cell[:,1]*128+cell[:,0]
        s[b'HOLD'] = h[np.argsort(ids,kind='stable')].tobytes()
        s[b'HCEL'] = np.searchsorted(np.sort(ids),np.arange(129*129)).astype('<u4').tobytes()
        # Fixed equipment goes through the ordinary scenery pass. Leave the
        # moving rows to toys.draw and keep every existing goods span intact.
        chunks = np.frombuffer(s[b'CHNK'],CHNK).copy()
        spans = np.frombuffer(s[b'GDS3'],'<u4').reshape(-1,2).copy()
        free = np.flatnonzero(spans[:,1]==0)
        groups = defaultdict(list)
        for site in self.sites:
            if not site.m.parts:
                continue
            d = np.linalg.norm(chunks['c'][free][:,[0,2]]-site.o[[0,2]],axis=1)
            groups[free[d.argmin()]].append(site)
        for i,sites in groups.items():
            spans[i] = len(k.things)+len(k.props),len(sites)
            for site in sites:
                k._mesh('old_'+site.name,site.o,site.m,1)
                pts = site.m.arrays()[0]*[1,1,-1]+site.o
                chunks['r'][i] = max(chunks['r'][i],np.linalg.norm(pts-chunks['c'][i],axis=1).max()+80)
                chunks['high'][i] = max(chunks['high'][i],pts[:,1].max())
        s[b'GDS3'],s[b'CHNK'] = spans.tobytes(),chunks.tobytes()
        tris = sum(t.size//3 for _,_,t,_ in k.models)
        print('new triangles',tris,'props',len(k.props),'grips',len(self.grips),
              'walls',len(self.walls),'faces',len(self.faces),'toys',len(k.add))
        if tris>60000 or len(k.props)>900:
            raise ValueError('quarter budget')

