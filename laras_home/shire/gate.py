"""The snow before the caves' gateway. Rock, doors, slabs and the parapet's stones are a set of the films, drawn at their true place
(laras_home/films/sets/home_gate.py); what Lara walks on, and what the wind has laid against all that, is the level's, because only
there she leaves prints. Metres of the set: x east, y up, z north, 0 0 0 the middle of the threshold = 161280, -19456, 34816."""
import numpy as np

import hill
import trg

M, OX, OY, OZ = 434., 161280., -19456., 34816.
S = 1024
STEP = 1/8                                                                     # of a block, so that the pictures' corners fall on corners
SNOW = (64, 76, 85)
EAST, WEST = 24.8, -14.6                                                         # where the set's wall ends: at the old rock, at the foot of the Great Wall's tower


def _step(a, b, x):
    t = np.clip((np.asarray(x, float)-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


def _wave(x, seed):
    """-1..1, slow and smooth along x"""
    r = np.random.default_rng(seed)
    out = 0.
    for k in range(5):
        out = out+np.sin(np.asarray(x, float)*(.55*1.7**k)+r.uniform(0, 6.3))*.62**k
    return out/2.2


def _field(x, z, seed):
    """-1..1, slow and smooth over the ground"""
    r = np.random.default_rng(seed)
    out = 0.
    for k in range(9):
        a, f = r.uniform(0, 6.3), .8*1.32**k
        out = out+np.sin((x*np.cos(a)+z*np.sin(a))*f+r.uniform(0, 6.3))*.80**k
    return out/3.4


def drift(x, z):
    """How high the snow lies over the floor: against the rock and highest beside the jambs, swept clean before the doors, against the
    parapet and the bank in the east. Nothing on the floor itself."""
    x, z = np.asarray(x, float), np.asarray(z, float)
    clear = 1-_step(3.55, 4.7, abs(x))                                               # the doors are 3.54 to each side
    side = np.where(x > 0, 1., .78)                                                 # the wind comes from the west: more of it lies in the east
    peaks = side*.92*np.exp(-(np.where(abs(x) > 4.9, abs(x)-4.9, (4.9-abs(x))*1.35)/1.75)**2)+.40+.20*_wave(x/2.3, 21)
    reach = .82+.22*_wave(x/1.9, 27)                                                 # here it runs out far, there it breaks off
    rock = np.exp(-(np.maximum(z, 0)/reach)**1.12)*np.maximum(peaks, .12)*(1-clear)
    edge = .60*np.exp(-((z-9.35)/.85)**2)*(1-_step(11.6, 13.2, x))*(.85+.3*_wave(x/3.1, 23))
    bank = .95*np.exp(-np.maximum(22.4-x, 0)/.9)*_step(-1., .5, 8.6-z)*(1+.25*_wave(z/1.9, 25))
    y = np.maximum(np.maximum(rock, edge), bank)+.25*np.minimum(np.minimum(rock, bank), .5)
    y = y*(1+.16*_field(x, z, 29))-.05                                               # it runs out on the floor
    return np.where(y > 0, y, np.maximum(y, -.05)*.4)                                # under the floor by a finger where there is none: the edge is a line of its own, not of the net


def shade(x, z):
    """(sun, sky) that is left beside a wall fourteen metres high in the south, on a grey day: no edge anywhere"""
    z = np.maximum(np.asarray(z, float), 0)
    return 1-.45*np.exp(-z/3.6), 1-.30*np.exp(-z/1.1)-.10*np.exp(-z/5.)


class Ground:
    """The old floor's corners, to take pictures and light from."""

    def __init__(self, land):
        q, heap = land.level.rooms[91], land.heap
        ids = np.array([0]+list(land.hd['ids'])+[0]*8)
        d = heap.raw.view(trg._DISK)
        from meshes import REC
        i = np.unique(np.concatenate([heap.ix[r[5]:r[5]+r[6]] for r in REC.iter_unpack(land.hd['rooms'][91]['r44']) if r[6] and not r[0]]))
        p = heap.pos[i].astype(float)+[q.x, 0, q.z]
        k = np.isin(ids[heap.layer[i]], SNOW) & (abs(p[:, 1]-OY) < 1) & (p[:, 0] > 148.9*S) & (p[:, 0] < 167.1*S) & (p[:, 2] > 33.9*S) & (p[:, 2] < 38.1*S)
        k &= (abs(p[:, 0]/256-np.rint(p[:, 0]/256)) < 1e-6) & (abs(p[:, 2]/256-np.rint(p[:, 2]/256)) < 1e-6) & (abs(d['n'][i, 1].astype(int)) < 6)
        self.i, self.p, self.layer = i[k], p[k], heap.layer[i[k]]
        self.l, self.c = d['l'][self.i].astype(float), d['c'][self.i].astype(float)
        self.cells = {}
        for x in range(149, 167):
            for z in range(34, 38):
                m = (self.p[:, 0] >= x*S) & (self.p[:, 0] <= (x+1)*S) & (self.p[:, 2] >= z*S) & (self.p[:, 2] <= (z+1)*S)
                best = None
                for lay in np.unique(self.layer[m]):                                     # a corner lies in four cells: the cell's picture is the one that fits all of it
                    n = m & (self.layer == lay)
                    a = np.c_[self.p[n][:, [0, 2]]/S-[x, z], np.ones(n.sum())]
                    for u0 in (0, .5, 1):
                        pass
                    if n.sum() < 9:
                        continue
                    f, res, rank, _ = np.linalg.lstsq(a, np.c_[self.l[n, 3], self.c[n, 3]]/255, rcond=None)
                    err = abs(a@f-np.c_[self.l[n, 3], self.c[n, 3]]/255).max()
                    if rank == 3 and (best is None or (n.sum(), -err) > best[0]):
                        best = ((n.sum(), -err), int(lay), f)
                self.cells[x, z] = best[1:] if best else None
        good = [v for v in self.cells.values() if v]
        assert len(good) > 40, len(good)
        spare = good[0]
        for k, v in self.cells.items():
            if v is None:
                self.cells[k] = next((self.cells[j] for j in ((k[0]-1, k[1]), (k[0], k[1]-1)) if self.cells.get(j)), spare)

    def light(self, x, z):
        """of the nearest corners, x z in level units"""
        from scipy.spatial import cKDTree
        d, j = cKDTree(self.p[:, [0, 2]]).query(np.c_[np.clip(x, 149*S, 167*S), np.clip(z, 34.5*S, 38*S)], k=4)
        w = 1/(d+40)
        w = (w/w.sum(1, keepdims=True))[..., None]
        return (self.l[j][..., :3]*w).sum(1), (self.c[j][..., :3]*w).sum(1)


def snow(land):
    """The drifts, and snow where the old parapet and the old banks stood."""
    g, room = Ground(land), land.mesh(91)
    sun = np.array([.533, -.71, -.466])
    up = lambda x, z: OY-M*drift((x-OX)/M, (z-OZ)/M)
    n = int(round(1/STEP))
    count = 0
    for cx in range(151, 168):
        for cz in range(33, 39):
            u = np.arange(n+1)/n
            X, Z = np.meshgrid(cx+u, cz+u, indexing='ij')
            x, z = X.ravel()*S, Z.ravel()*S
            mx, mz = (x-OX)/M, (z-OZ)/M
            high = drift(mx, mz)
            bare = cz == 38 and cx < 163 or cx >= 166 and cz >= 34                   # no floor of the level's under it
            if cz == 33:
                if cx in (156, 157, 158):
                    continue                                                       # the doorway
                high = np.where(mz < -.45, high-.4, high)
            quad = np.arange((n+1)**2).reshape(n+1, n+1)
            a, b, c, d = quad[:-1, :-1].ravel(), quad[1:, :-1].ravel(), quad[1:, 1:].ravel(), quad[:-1, 1:].ravel()
            f = np.stack([a, b, c, d], 1)
            if bare:
                high = np.maximum(high, 0)
            keep = np.ones(len(f), bool) if bare else high[f].max(1) > .002
            if cz == 33:
                keep &= mz[f].min(1) > -.62
            keep &= (mx[f].mean(1) > WEST-.5) & (mx[f].mean(1) < EAST+.4)
            if not keep.any():
                continue
            f = f[keep]
            y = OY-M*high
            e = 24.
            nrm = np.stack([-(up(x+e, z)-up(x-e, z))/(2*e), np.full(len(x), -1.), -(up(x, z+e)-up(x, z-e))/(2*e)], 1)      # y down: the surface's own side
            nrm[:, [0, 2]] *= -1
            nrm /= np.linalg.norm(nrm, axis=1, keepdims=True)
            lay, fit = g.cells[min(cx, 166), min(max(cz, 34), 37)]
            fx, fz = X.ravel()-cx, Z.ravel()-cz
            if cz == 33 or cz == 38:
                fz = 1-fz                                                          # the neighbour's picture, mirrored: no seam along the row
            uv = np.clip(np.c_[fx, fz, np.ones(len(fx))]@fit, 0, 1)
            l, c_ = g.light(x, z)
            s, k = shade(mx, mz)
            turn = np.clip(nrm@sun/.71, .35, 1.2)
            v = np.zeros(len(x), trg.VDT)
            v['p'][:, 0], v['p'][:, 1], v['p'][:, 2] = np.rint(x-room.r.x), np.rint(y), np.rint(z-room.r.z)
            v['n'][:, :3] = np.rint(nrm*127+127)
            v['n'][:, 3] = lay
            v['l'][:, :3], v['c'][:, :3] = np.clip(l*(s*turn)[:, None], 0, 255), np.clip(c_*(k*(.86+.14*-nrm[:, 1]))[:, None], 0, 255)
            v['l'][:, 3], v['c'][:, 3] = np.rint(uv*255).T
            w = f[:, [0, 2, 1, 0, 3, 2]]                                             # turned as the floor is: right-hand turn seen from above
            used, inv = np.unique(w, return_inverse=True)
            room.add((0, 0., 0., 0., 0.), v[used], inv.ravel())
            count += 2*len(f)
    # The floor itself lies in the wall's shade as well.
    d = land.heap.raw.view(trg._DISK)
    s, k = shade((g.p[:, 0]-OX)/M, (g.p[:, 2]-OZ)/M)
    d['l'][g.i, :3], d['c'][g.i, :3] = np.clip(g.l[:, :3]*s[:, None], 0, 255), np.clip(g.c[:, :3]*k[:, None], 0, 255)
    return count


def feet(land):
    """The two slabs' feet are solid."""
    q = land.level.rooms[91]
    for x in (153, 161):
        for z in (34, 35):
            q.sectors[(x-q.x//S)*q.nz+z-q.z//S][3] = -76-9                              # nine clicks: too high to pull oneself up


def build(land):
    n = snow(land)
    hill.build(land)
    feet(land)
    print('gate:', n, 'triangles of snow')
