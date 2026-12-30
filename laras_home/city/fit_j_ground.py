"""run.py fit_j_ground OLD NEW. Ground that ends in teeth or in squares.
Sand lies higher on one side of a groyne than on the other. The lattice it is drawn and walked on is coarser than the boards,
so the high side came through them in a row of points: now it runs down to the boards from one side and up from the other.
The tea hill's turf had a flat light on every square of it, and snow lay by squares: its faces share their normals."""
from pathlib import Path
import sys

import numpy as np

import addcar
import beach_plan as plan
from fit_b_sand import GROYNES, I0, K, NI, NJ
from mesh import MAT, VERTEX
from pack import MESH, THING

M = 434.
WIDE = 1.2                                                  # metres to either side of the boards


def smooth(t):
    t = np.clip(t, 0, 1)
    return t*t*(3-2*t)


def eased():
    """Metres to add at every corner of the lattice: bed() of fit_b_sand with a slope where it has a step."""
    u, v = np.meshgrid((np.arange(NI)+I0)/4, np.arange(NJ)/8, indexing='ij')
    out = np.zeros((NI, NJ))
    wall = np.array([plan.wall(k/8) for k in range(NJ)])
    for a, b, c, s, length in GROYNES:
        dx, dz = (u-a)/K, (v-b)/K
        t, l = (dx*c+dz*s)/length, dz*c-dx*s
        f = np.clip(np.minimum(t/.12, (1-t)/.24), 0, 1)
        if b == 76.:
            f = f*smooth((np.hypot(u-337.42, v-74.65)/K-1.44)/1.02)
        high, low = .65*np.exp(-(np.minimum(l, 0)/3.35)**2), -.45*np.exp(-(np.maximum(l, 0)/2.46)**2)
        w = smooth((l+WIDE)/(2*WIDE))
        d = f*(high*(1-w)+low*w-np.where(l < 0, high, low))
        r = np.hypot((t-.727)*length/4.4, (l-2.23+.13*np.sin((u-wall)/K))/1.14)
        out += d*(1-smooth((1.69-r)*2.1)*smooth((l-.32)/.48))*(abs(v-b) <= 8)
    return out


def at(y, x, z):
    """Height at any place, by the triangle that is drawn there."""
    u, v = x/256-I0, z/128
    i, j = np.clip(u.astype(int), 0, NI-2), np.clip(v.astype(int), 0, NJ-2)
    f, g = u-i, v-j
    return np.where(f > g, (1-f)*y[i, j]+(f-g)*y[i+1, j]+g*y[i+1, j+1], (1-g)*y[i, j]+(g-f)*y[i, j+1]+f*y[i+1, j+1])


def sand(head, sec, names):
    old = np.frombuffer(sec[b'SAND'], '<i2').reshape(NI, NJ).astype(float)
    new = old+2*np.rint(eased()*M/2)*(old > -4200)
    move = new-old
    sec[b'SAND'] = new.astype('<i2').tobytes()
    kinds, things = np.frombuffer(sec[b'MESH'], MESH).copy(), np.frombuffer(sec[b'THNG'], THING).copy()
    verts, index = np.frombuffer(sec[b'VERT'], VERTEX).copy(), np.frombuffer(sec[b'INDX'], '<u4')
    dx, dz = np.gradient(new, 256., 128.)
    lattice = other = 0
    for name in ('mud.0.1', 'mud.0.0', 'beach.0.0', 'beach.0.-1', 'beach.0.-2'):
        k = head[3]+names.index(name)
        row, = np.flatnonzero(things['mesh'] == k)
        m = kinds[k]
        ids = np.unique(index[int(m['first'][0]):int(m['first'][0])+int(m['count'][0])]).astype(int)+int(m['base'])
        p = verts['p'][ids]*float(m['scale'])*[1, 1, -1]+things['p'][row]
        i, j = np.rint(p[:, 0]/256-I0).astype(int), np.rint(p[:, 2]/128).astype(int)
        i, j = np.clip(i, 0, NI-1), np.clip(j, 0, NJ-1)
        corner = (abs(p[:, 0]-(i+I0)*256) < 1.5) & (abs(p[:, 2]-j*128) < 1.5) & (abs(p[:, 1]-old[i, j]) < 2.5)
        pool = ~corner & (abs(p[:, 1]+2464) < 1.5)
        up = np.where(corner, move[i, j], np.where(pool, 0, at(move, p[:, 0], p[:, 2])))
        near = abs(up) > .5
        verts['p'][ids[near], 1] += np.rint(up[near]/float(m['scale'])).astype('<i2')
        c = corner & (near | (abs(at(abs(move), p[:, 0], p[:, 2])) > 0))
        n = np.stack([-dx[i[c], j[c]], np.ones(c.sum()), dz[i[c], j[c]]], 1)
        verts['n'][ids[c]] = np.rint(n*(127/np.linalg.norm(n, axis=1))[:, None])
        lattice += int((near & corner).sum()); other += int((near & ~corner & ~pool).sum())
    x, z = things['p'][:, 0], things['p'][:, 2]
    here = (x > 328*1024) & (x < 375*1024) & (z > 0) & (z < 127*1024) & (things['scale'] > 0)
    count = {}
    for i in np.flatnonzero(here):
        d = float(at(move, x[i:i+1], z[i:i+1])[0])
        name = names[things['mesh'][i]-head[3]] if things['mesh'][i] >= head[3] else ''
        if abs(d) < 6 or name.startswith(('shore_', 'mud.', 'beach.')) or abs(things['p'][i, 1]-float(at(old, x[i:i+1], z[i:i+1])[0])) > .3*M:
            continue
        things['p'][i, 1] += d
        count[name] = count.get(name, 0)+1
    sec[b'THNG'], sec[b'VERT'] = things.tobytes(), verts.tobytes()
    print('corners', lattice, 'shells and pebbles', other, 'from', move.min()/M, 'to', move.max()/M, 'm; things set again', count)
    return move


def turf(head, sec, names, name):
    kinds, verts = np.frombuffer(sec[b'MESH'], MESH), np.frombuffer(sec[b'VERT'], VERTEX).copy()
    index = np.frombuffer(sec[b'INDX'], '<u4')
    m = kinds[head[3]+names.index(name)]
    a, n = int(m['first'][0]), int(m['count'][0])
    t = index[a:a+n].reshape(-1, 3).astype(int)+int(m['base'])
    t = t[np.isin(verts['m'][t[:, 0]], [MAT['grass'], MAT['soil']])]
    p = verts['p'][t].astype(float)
    face = np.cross(p[:, 1]-p[:, 0], p[:, 2]-p[:, 0])
    ids = np.unique(t)
    was = verts['n'][ids].astype(float)
    if (face*verts['n'][t[:, 0]]).sum() < 0:                # which way round this mesh is wound
        face = -face
    _, spot = np.unique(verts['p'][ids], axis=0, return_inverse=True)
    spot = spot.ravel()
    corner = spot[np.searchsorted(ids, t)]
    full = np.zeros((spot.max()+1, 3))
    unit = face/np.maximum(1e-9, np.linalg.norm(face, axis=1))[:, None]
    up = unit[:, 1] >= 0                                    # two-sided turf: the lower skin has its own light
    for side, sign in ((up, 1), (~up, -1)):
        full[:] = 0
        for c in range(3):
            np.add.at(full, corner[side, c], face[side])
        mine = np.sign(was[:, 1]+1e-6) == sign
        g = full[spot[mine]]
        l = np.linalg.norm(g, axis=1)
        ok = l > 1e-6
        verts['n'][ids[mine][ok]] = np.rint(g[ok]/l[ok, None]*127)
    now = verts['n'][ids].astype(float)
    turn = np.degrees(np.arccos(np.clip((now*was).sum(1)/np.linalg.norm(now, axis=1)/np.linalg.norm(was, axis=1), -1, 1)))
    print(name, len(ids), 'corners, turned by', np.percentile(turn, [50, 90, 100]).round(1))
    assert np.percentile(turn, 90) < 60
    sec[b'VERT'] = verts.tobytes()


def main(old, new):
    head, order, sec = addcar.load(Path(old)/'city.trc')
    names = [x.decode() for x in sec[b'PNAM'].split(b'\0')]
    sand(head, sec, names)
    turf(head, sec, names, next(n for n in names if n.endswith('sea_bank')))
    out = Path(new)/'city.trc'
    out.parent.mkdir(parents=True, exist_ok=True)
    if out.exists():
        out.unlink()
    addcar.save(str(out), head, order, sec)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
