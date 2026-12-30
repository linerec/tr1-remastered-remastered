"""Open ground, door approaches and routes in the fitted town. All distances in city units."""
import numpy as np
import shapely as g
from scipy.spatial import cKDTree

import facade
import traffic
from pack import FACADE, MESH, CHNK, VERTEX
from kit import M


class Sites:
    def __init__(self, head, sec, things):
        self.side = head[1]//head[2]
        self.size = head[2]*1024
        self.middle = head[5]
        self.surf = np.frombuffer(sec[b'SURF'], 'u1').reshape(head[1]*4, -1)
        self.height = np.frombuffer(sec[b'HGHT'], '<i2').reshape(head[1]*2+1, -1)
        self.objects = cKDTree(things['p'][:, ::2])
        self.mesh = np.frombuffer(sec[b'MESH'], MESH)
        self.chunk = np.frombuffer(sec[b'CHNK'], CHNK)
        self.vert = np.frombuffer(sec[b'VERT'], VERTEX)
        self.index = np.frombuffer(sec[b'INDX'], '<u4')
        self.cache = {}
        grid = np.frombuffer(sec[b'GRID'], '<u2')
        keep = []
        self.walls = []
        for f in np.frombuffer(sec[b'FACD'], FACADE):
            x, y, z = f['o']
            if not (1024 < x < 511*1024 and 1024 < z < 511*1024):
                continue
            base = np.array([x, z], float)
            if abs(self.ground(base)-y) > 400:
                continue
            along = f['along'].astype(float)
            out = np.array([along[1], -along[0]])
            width, high = f['cell']
            labels = [facade.NAMES[i] if i < len(facade.NAMES) else '' for i in grid[f['grid']:][:f['cols']]]
            for i, label in enumerate(labels):
                if 'door' in label or label in ('service', 'garage', 'arcade', 'bay'):
                    q = base+along*width*(i+.5)
                    depth = (1.2 if label=='bay' else 11.5 if label in ('grand_door', 'lobby_door') else 6.7)*M
                    keep.append(g.Polygon([q+along*a*width+out*b for a, b in
                                           ((-.5,-30), (.5,-30), (.5,depth), (-.5,depth))]))
            if len(labels)*width > 5*M and high > 2.7*M:
                self.walls.append((base, y, along, out, width, high, labels))
        for row in np.frombuffer(sec[b'TXNG'], traffic.CROSSING):
            q = np.array([row['x'], row['z']])
            side = np.array([row['dz'], -row['dx']])
            width = max(abs(row['left']), abs(row['right']))+M
            keep.append(g.LineString([q-side*width, q+side*width]).buffer(1.65*M))
        self.doors = g.STRtree(keep)
        p = np.frombuffer(sec[b'WPNT'], traffic.STEP)
        xy = np.stack([p['x'], p['z']], 1)*8.
        ways = np.frombuffer(sec[b'WWAY'], traffic.WAY)
        self.walks = g.STRtree([g.LineString(xy[r['first']:][:r['count']]) for r in ways if r['count']>1])

    def ground(self, p):
        i, j = (p//512).astype(int)
        u, v = p/512-[i, j]
        h = self.height
        return (1-u)*((1-v)*h[i, j]+v*h[i, j+1])+u*((1-v)*h[i+1, j]+v*h[i+1, j+1])

    def clear(self, p, r, surface, walk):
        x, z = ((p-r)//256).astype(int)
        u, v = ((p+r)//256).astype(int)
        return (min(x, z)>0 and max(u, v)<2048 and np.all(self.surf[x:u+1, z:v+1]==surface)
                and not len(self.doors.query(g.Point(p), predicate='dwithin', distance=r))
                and not len(self.walks.query(g.Point(p), predicate='dwithin', distance=walk+r)))

    def floor(self, p, grass):
        """Use the actual triangle, including the later overlay of park paths."""
        x, z = (p//self.size).astype(int)
        key = x*self.side+z
        if key not in self.cache:
            chunk = self.chunk[key]
            m = self.mesh[chunk['mesh']]
            t = self.index[m['first'][0]:][:m['count'][0]].reshape(-1, 3)+m['base']
            mat = self.vert['m'][t[:, 0]]
            keep = np.isin(mat, [15, 17, 29, 30, 31, 32, 33, 34, 35, 36, 43, 52])
            origin = [(x+.5)*self.size, self.middle, (z+.5)*self.size]
            q = self.vert['p'][t[keep]].astype(float)*2+origin
            self.cache[key] = q, mat[keep], q[:, :, ::2].min(1), q[:, :, ::2].max(1)
        q, mat, lo, hi = self.cache[key]
        pick = (lo[:, 0] <= p[0]) & (hi[:, 0] >= p[0]) & (lo[:, 1] <= p[1]) & (hi[:, 1] >= p[1])
        best, kind = -1e9, 0
        for (a, b, c), k in zip(q[pick], mat[pick]):
            d, e = b-a, c-a
            det = d[0]*e[2]-d[2]*e[0]
            if abs(det)<1:
                continue
            u, v = p-a[::2]
            s, t = (u*e[2]-v*e[0])/det, (v*d[0]-u*d[2])/det
            y = a[1]+s*d[1]+t*e[1]
            if min(s, t, 1-s-t)>=-1.e-5 and best<y and abs(y-self.ground(p))<120:
                best, kind = y, k
        if kind in ((35,) if grass else (15, 17, 31, 32, 33, 52)):
            return best
        return None
