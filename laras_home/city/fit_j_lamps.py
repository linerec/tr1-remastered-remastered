"""run.py fit_j_lamps OLD NEW. A glow in the air belongs to a lamp.
Light that has no glass within a pace of it keeps lighting the ground but draws no glow: its reach ends in .5 (halo_vs in
city_bounce_shaders.h). The real fittings round it, the mast heads and pier standards, get the glow. The work lights
of the evening round get a lamp to come out of."""
from pathlib import Path
import sys

import numpy as np
from scipy.spatial import cKDTree

import addcar
from fit_j_eye_evening import PLACES, crowded
from mesh import MAT, VERTEX, Mesh
from pack import CHNK, MESH, THING

M, S = 434, 1024
AWAY = .9*M


def glasses(head, sec):
    """The middle of every lit pane of every standing thing."""
    kinds, verts = np.frombuffer(sec[b'MESH'], MESH), np.frombuffer(sec[b'VERT'], VERTEX)
    index, things = np.frombuffer(sec[b'INDX'], '<u4'), np.frombuffer(sec[b'THNG'], THING)
    things = things[things['far'] > 0]
    out = []
    for m in np.unique(things['mesh']):
        k = kinds[m]
        a, n = int(k['first'][0]), int(k['count'][0])
        v = verts[np.unique(index[a:a+n])+int(k['base'])]
        v = v[v['m'] == MAT['lamp']]
        if not len(v):
            continue
        p = v['p'].astype(float)*float(k['scale'])
        _, back = np.unique(np.round(p/300).astype(int), axis=0, return_inverse=True)
        t = things[things['mesh'] == m]
        a, s = t['yaw']*np.pi/32768, t['scale']/4096
        for j in range(back.max()+1):
            x, y, z = p[back.ravel() == j].mean(0)
            out.append(np.stack([t['p'][:, 0]+s*(np.cos(a)*x+np.sin(a)*z), t['p'][:, 1]+s*y,
                                 t['p'][:, 2]+s*(np.sin(a)*x-np.cos(a)*z)], 1))
    return np.concatenate(out)


def work_lamp():
    """A tin work light on a scaffold clamp: its glass looks forward and down. The middle of the glass is the origin."""
    m = Mesh()
    lip, back = [(-70, 34, 34), (70, 34, 34), (70, -34, -34), (-70, -34, -34)], [(-44, 84, -20), (44, 84, -20), (44, 30, -74), (-44, 30, -74)]
    m.poly(lip, 'lamp', n=(0, -.7071, .7071))
    m.poly(back[::-1], 'metal', n=(0, .7071, -.7071))
    for i in range(4):
        j = (i+1) % 4
        m.poly([lip[j], lip[i], back[i], back[j]], 'metal')
    m.tube([(0, 57, -47), (0, 92, -82), (0, 104, -118)], [11, 11, 11], 'metal', 6)
    m.box(-22, 78, -156, 22, 130, -112, 'steel')
    return m


def stand(head, order, sec, places):
    """One lamp of its own for each work light, as a row of the nearest empty street square."""
    names = sec[b'PNAM'].split(b'\0')
    if b'work_lamp_97' in names or not places:
        return 0
    v, t, scale = work_lamp().finish()
    used, back = np.unique(t, return_inverse=True)
    v, t = v[used], back.ravel().astype('<u4')
    p = v['p'].astype(float)*scale
    m = np.zeros(1, MESH)
    m['c'], m['r'] = (p.max(0)+p.min(0))/2, np.linalg.norm(np.ptp(p, axis=0))/2
    m['scale'], m['base'], m['first'], m['count'] = scale, len(sec[b'VERT'])//VERTEX.itemsize, len(sec[b'INDX'])//4, len(t)
    m['near'] = 24000, 90*M, 0
    cut = head[4]
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    chunks['mesh'] += 1
    head[4] += 1
    sec[b'MESH'] = sec[b'MESH'][:cut*MESH.itemsize]+m.tobytes()+sec[b'MESH'][cut*MESH.itemsize:]
    sec[b'VERT'] += v.tobytes()
    sec[b'INDX'] += t.tobytes()
    sec[b'PNAM'] += b'work_lamp_97\0'
    size = len(sec[b'BODY'])//(cut-head[3])
    sec[b'BODY'] += bytes(size)
    spans = np.frombuffer(sec[b'GDS3'], '<u4').reshape(-1, 2).copy()
    free = np.flatnonzero(spans[:, 1] == 0)
    rows, squares = [], {}
    for at, to in places:
        row = np.zeros((), THING)
        d = np.array(to)-at
        row['p'], row['scale'], row['tint'], row['far'], row['mesh'] = at, 4096, 0xffffffff, 90*M, cut
        # x' = cos x + sin z, z' = sin x - cos z: the front, +z, goes to (sin, -cos).
        row['yaw'] = int(round(np.arctan2(d[0], -d[2])*32768/np.pi)) & 0xffff
        k = free[np.linalg.norm(chunks['c'][free][:, ::2]-at[::2], axis=1).argmin()]
        squares.setdefault(k, []).append(row)
    n = len(sec[b'THNG'])//THING.itemsize
    for k, mine in squares.items():
        spans[k] = n+len(rows), len(mine)
        rows += mine
        for row in mine:
            chunks['r'][k] = max(chunks['r'][k], np.linalg.norm(row['p']-chunks['c'][k])+200)
            chunks['high'][k] = max(chunks['high'][k], row['p'][1]+200)
            chunks['low'][k] = min(chunks['low'][k], row['p'][1]-200)
    sec[b'THNG'] += np.array(rows, THING).tobytes()
    sec[b'GDS3'], sec[b'CHNK'] = spans.tobytes(), chunks.tobytes()
    return len(rows)


def main(src, dst):
    if src.resolve() == dst.resolve():
        raise ValueError('Use a separate output directory')
    head, order, sec = addcar.load(src/'city.trc')
    rows = np.frombuffer(sec[b'LAMP'], '<f4').reshape(-1, 8).copy()
    first, count = np.frombuffer(sec[b'SHIP'], '<u4')[3:5]
    places = []
    for name, *_, reach, rgb, power, sample in PLACES:
        floor = np.array([sample[0]*S, sample[2]*M, sample[1]*S])
        k = np.flatnonzero(np.isclose(rows[:, 3:], [reach*M, *rgb, power], atol=.01).all(1) &
                           (np.linalg.norm(rows[:, :3]-floor, axis=1) < 9*M))
        if len(k) == 1:
            places.append((rows[k[0], :3].astype(float), floor))
        else:
            print('No work lamp at', name)
    added = stand(head, order, sec, places)
    panes = glasses(head, sec)
    tree = cKDTree(panes)
    mine = np.arange(len(rows))
    town = (rows[:, 7] > 0) & ~((mine >= first) & (mine < first+count))
    rows[:, 3] = np.round(rows[:, 3])
    far = tree.query(rows[:, :3])[0]
    bare = np.flatnonzero(town & (far > AWAY))
    have = [r[:3] for r in rows[town & (far <= AWAY)]]
    glow = []
    for k in bare:
        flood = rows[k, 7] >= 5
        near = tree.query_ball_point(rows[k, :3], (30 if flood else 6)*M)
        near.sort(key=lambda i: np.linalg.norm(panes[i]-rows[k, :3]))
        mast = None
        for i in near:
            p = panes[i]
            if flood and (p[1] < rows[k, 1]-4*M or (mast is not None and np.linalg.norm(p-mast) > 3*M)):
                continue
            if len(have) and np.linalg.norm(np.array(have)-p, axis=1).min() < (3.2 if flood else 1.2)*M:
                continue
            row = np.array([*p, M, *rows[k, 4:7], min(2.2, rows[k, 7]) if flood else min(.8, rows[k, 7])], '<f4')
            all_ = np.concatenate([rows, *[g[None] for g in glow], row[None]])
            if crowded(all_, len(all_)-1, row[:3]):
                continue
            have.append(p)
            glow.append(row)
            mast = p if mast is None else mast
            if flood or sum(np.linalg.norm(g[:3]-rows[k, :3]) < 6*M for g in glow) >= 4:
                break
    rows[bare, 3] = np.floor(rows[bare, 3])+.5
    result = np.concatenate([rows, np.array(glow, '<f4').reshape(-1, 8)])
    sec[b'LAMP'] = result.astype('<f4').tobytes()
    print('work lamps', added, '; lights without a lamp', len(bare), 'draw no glow ; fittings that got one', len(glow), '; LAMP', len(rows), '->', len(result))
    for a in glow[::12]:
        print('  glow at %.2f %.2f h %.1f' % (a[0]/S, a[2]/S, a[1]/M))
    dst.mkdir(exist_ok=True, parents=True)
    addcar.save(str(dst/'city.trc'), head, order, sec)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
