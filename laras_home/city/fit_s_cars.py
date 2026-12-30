"""run.py fit_s_cars OLD NEW. Fit road clearances, vehicle fittings, parking and signwriting."""
from pathlib import Path
import sys

import numpy as np

import os
import struct
from mesh import Mesh, MAT, VERTEX

# Map just the fields used here (pack.py and fit_climb.py). Avoid importing
# the town generators and building several copies of VERT and INDX in RAM.
THING = np.dtype('3f4,u2,u2,u2,u2,u4,u4,f4')
THING.names = 'p yaw scale mesh flags tint seed far'.split()
MESH = np.dtype('3f4,f4,f4,u4,3u4,3u4,3f4,u4')
MESH.names = 'c r scale base first count near flags'.split()
SOLID = np.dtype([('p', '<f4', (8, 2)), ('low', '<f4'), ('high', '<f4'), ('n', '<u4'), ('layer', '<u4')])
CHNK = np.dtype([('sphere', '<f4', 4), ('mesh', '<u4'), ('rest', 'V28')])


def dye(r, g, b, rough=.5):
    code = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
    return 'livery', (code/65535*16-8, rough)


class Fit:
    def __init__(self, path):
        with path.open('rb') as f:
            magic, *self.head = struct.unpack('<8s6I', f.read(32))
            assert magic == b'TRCITY01'
            self.order = [struct.unpack('<4sIQQ', f.read(24)) for _ in range(self.head[0])]
        self.sec = {tag: np.memmap(path, mode='r', offset=at, shape=(size,), dtype='u1') if size else b''
                    for tag, stride, at, size in self.order}
        self.patches = []
        self.mesh = np.frombuffer(self.sec[b'MESH'], MESH)
        self.vertex = np.frombuffer(self.sec[b'VERT'], VERTEX)
        self.index = np.frombuffer(self.sec[b'INDX'], '<u4')

    def triangles(self, mesh):
        m = self.mesh[mesh]
        a, n = int(m['first'][0]), int(m['count'][0])
        v = self.vertex[self.index[a:a+n].reshape(-1, 3)+m['base']]
        return v['p'].astype(float)*m['scale'], v['n'][:, 0, 1], v['m'][:, 0]

    def write(self, path):
        new = path.with_suffix('.trc.new')
        with new.open('wb') as f:
            f.write(struct.pack('<8s6I', b'TRCITY01', *self.head))
            f.seek(24*len(self.order), 1)
            table = []
            for tag, stride, _, _ in self.order:
                f.write(bytes(-f.tell() % 16))
                parts = self.sec[tag]
                if not isinstance(parts, list):
                    parts = [parts]
                table.append(struct.pack('<4sIQQ', tag, stride, f.tell(), sum(map(len, parts))))
                for part in parts:
                    f.write(part)
            offsets = {tag: at for tag, stride, at, size in struct.iter_unpack('<4sIQQ', b''.join(table))}
            for tag, offset, data in self.patches:
                f.seek(offsets[tag]+offset)
                f.write(data)
            f.seek(32)
            f.writelines(table)
        os.replace(new, path)


def overhead(fit, names, things):
    # fit_climb matched 'duct' in 'viaduct'. It swept every cap down to the
    # lowest point of the entire chunk. tracks.place already supplies the
    # deck, piers and filled arches. Keep the top lip and all STEP faces.
    solid = np.frombuffer(fit.sec[b'CLMB'], SOLID).copy()
    caps = np.flatnonzero((solid['layer'] == 4) & (solid['high']-solid['low'] > 800))
    by_point = {}
    for i in caps:
        by_point.setdefault(tuple(solid[i]['p'][0]), []).append(i)
    matched = set()
    for t in things:
        if not names[int(t['mesh'])-fit.head[3]].startswith('viaduct.'):
            continue
        p, ny, mat = fit.triangles(t['mesh'])
        angle = int(t['yaw'])*np.pi/32768
        x, y, z = (p*(int(t['scale'])/4096)).T
        a, b = np.cos(angle), np.sin(angle)
        q = np.stack((x*a+z*b, y, x*b-z*a), axis=0).T+t['p']
        floor = q[:, :, 1].min()
        points = q[ny >= 60].reshape(-1, 3).astype('<f4')
        keys = set(zip(points[:, 0], points[:, 2]))
        for key in keys:
            for i in by_point.get(key, ()):
                a = solid[i]
                if abs(a['low']-floor) < 1 and all(tuple(x) in keys for x in a['p'][:a['n']]):
                    matched.add(i)
    # Only over a real traffic lane. Sample even the long straight links,
    # testing a strip the width of a lorry against the convex cap.
    points = np.frombuffer(fit.sec[b'TPNT'], '<f4').reshape(-1, 3)[:, :2]
    ends = np.frombuffer(fit.sec[b'TLAN'], '<u4').reshape(-1, 16)[:, 0]
    delta = np.diff(points, axis=0)
    count = np.ceil(np.linalg.norm(delta, axis=1)/300).astype(int)
    count[ends[ends > 0]-1] = 0
    seg = np.repeat(np.arange(len(count)), count)
    u = (np.arange(len(seg)) - np.repeat(count.cumsum()-count, count))/count[seg]
    x, z = (points[seg]+u[:, None]*delta[seg]).T.copy()
    height = np.frombuffer(fit.sec[b'HGHT'], '<i2').reshape((fit.head[1]*2+1,)*2)
    changed = 0
    for i in sorted(matched):
        a = solid[i]
        poly = a['p'][:a['n']]
        l, b = poly.min(0)-700
        r, t = poly.max(0)+700
        near = np.flatnonzero((x > l) & (x < r) & (z > b) & (z < t))
        if not len(near):
            continue
        px, pz = x[near], z[near]
        inside = np.ones(len(near), bool)
        for (ax, az), (bx, bz) in zip(poly, np.roll(poly, -1, axis=0)):
            inside &= (bx-ax)*(pz-az)-(bz-az)*(px-ax) >= -700*np.hypot(bx-ax, bz-az)
        if not inside.any():
            continue
        floor = height[(px[inside]/512).astype(int), (pz[inside]/512).astype(int)].max()
        if a['high'] < floor+1700 or a['low'] > floor+1600:
            continue
        changed += 1
        # A 35 cm cap. Never remove the foot of a pier or a real building.
        a['low'] = a['high']-152
    print('Overhead caps raised', changed, 'of', len(matched))
    fit.sec[b'CLMB'] = solid.tobytes()
    return changed


def junctions(fit):
    # The end of a bridge can run across the mouth of a side street.
    # Find a transverse lane through the last part of a stone parapet.
    # Shorten the same strip in WALL, the climbing hull, STEP and the
    # chunk. Leave all vertices shared, including the joins below.
    walls = np.frombuffer(fit.sec[b'WALL'], '<f4').reshape(-1, 8).copy()
    ids = np.flatnonzero((walls[:, 5] == -500) & (walls[:, 6] == 420) & (abs(walls[:, 4]-143.36) < .1))
    p = np.frombuffer(fit.sec[b'TPNT'], '<f4').reshape(-1, 3)
    surf = np.frombuffer(fit.sec[b'SURF'], 'u1').reshape((fit.head[1]*4,)*2)
    solids = np.frombuffer(fit.sec[b'CLMB'], SOLID).copy()
    faces = np.frombuffer(fit.sec[b'STEP'], np.dtype([('p','<f4',(3,3)), ('layer','<u4')]))
    chunks = np.frombuffer(fit.sec[b'CHNK'], CHNK)
    size = fit.head[2]*1024
    changes = 0
    for start, end in ((0, 2), (2, 0)):
        joins = {tuple(walls[i, start:start+2]) for i in ids}
        for i in ids:
            tip = walls[i, end:end+2].astype(float)
            if tuple(tip) in joins:
                continue
            axis = tip-walls[i, start:start+2]
            axis /= np.linalg.norm(axis)
            cross = np.array([-axis[1], axis[0]])
            near = p[(abs(p[:, 0]-tip[0]) < 3200) & (abs(p[:, 1]-tip[1]) < 3200)]
            side = (near[:, :2]-tip) @ cross
            along = (near[:, :2]-tip) @ axis
            transverse = abs(np.sin(near[:, 2])*axis[0]+np.cos(near[:, 2])*axis[1]) < .65
            through = np.any(transverse & (abs(side) < 520) & (along > -2100) & (along < 0))
            cut = 0
            while cut < 4000:
                x, z = (tip-axis*cut)/256
                if not surf[int(x), int(z)] & 8:
                    break
                cut += 64
            # Also clear the kerb and zebra stripes when the wall stops
            # just short of the lane. Ignore one-cell surface uncertainty.
            if not 0 < cut < 4000 or (not through and cut < 384):
                continue
            cut += 80
            def shorten(q):
                delta = q-tip
                along = delta @ axis
                use = (abs(delta @ cross) < 148) & (along <= 4) & (along > -6600)
                q[use] -= axis*(cut*(1+along[use, None]/6600))
                return use

            for off in (0, 2):
                pair = walls[ids, off:off+2]
                shorten(pair)
                walls[ids, off:off+2] = pair
            caps = (solids['low'] == -500) & (solids['high'] == 420)
            q = solids['p'][caps]
            shorten(q.reshape(-1, 2))
            solids['p'][caps] = q
            idx = np.flatnonzero((faces['p'][:, 0, 1] == 420) & (faces['p'][:, 1, 1] == 420) & (faces['p'][:, 2, 1] == 420))
            q = faces[idx]
            xz = q['p'][:, :, ::2].copy().reshape(-1, 2)
            changed = shorten(xz).reshape(-1, 3).any(1)
            q['p'][:, :, ::2] = xz.reshape(-1, 3, 2)
            for k in np.flatnonzero(changed):
                fit.patches.append((b'STEP', int(idx[k])*40, q[k].tobytes()))
            n = 0
            for k, chunk in enumerate(chunks):
                origin = (np.array(divmod(k, fit.head[1]//fit.head[2]))+.5)*size
                if max(abs(tip-origin)) > size/2+9000:
                    continue
                m = fit.mesh[chunk['mesh']]
                a, count = int(m['first'][0]), int(m['count'][0])
                vi = np.unique(fit.index[a:a+count])+m['base']
                v = fit.vertex[vi]
                y = v['p'][:, 1]*m['scale']+fit.head[5]
                ii = np.flatnonzero((v['m'] == MAT['limestone']) & ((y == 420) | (y == -500)))
                xz = v['p'][ii, ::2]*m['scale']+origin
                changed_v = shorten(xz)
                v['p'][ii, ::2] = np.rint((xz-origin)/m['scale'])
                for row in ii[changed_v]:
                    fit.patches.append((b'VERT', int(vi[row])*16, v[row].tobytes()))
                    n += 1
            print('Parapet', tip/1024, 'trim', cut, 'vertices', n, 'steps', changed.sum())
            assert n > 0
            changes += 1
    if changes:
        fit.sec[b'WALL'] = walls.tobytes()
        fit.sec[b'CLMB'] = solids.tobytes()
    return changes


def disc(fit, mesh):
    # Model +x is passenger side. Project a little printed roundel onto
    # the lower nearside of the actual pane, even on raked or curved glass.
    p, _, m = fit.triangles(mesh)
    a = p[m == MAT['carglass']]
    normal = np.cross(a[:, 1]-a[:, 0], a[:, 2]-a[:, 0])
    a = a[(normal[:, 2] > 100) & (a[:, :, 1].min(1) > 380) & (a[:, :, 2].mean(1) > 0)]
    if not len(a):
        return
    x0, y0, z0 = a.min((0, 1))
    x1, y1, z1 = a.max((0, 1))
    x = .72*x1
    if x < 80 or y1-y0 < 72:
        return
    for y in (y0+39, y0+55, y0+70, y0+87):
        for tri in a:
            u, v = np.linalg.solve((tri[1:, :2]-tri[0, :2]).T, [x, y]-tri[0, :2])
            if min(u, v, 1-u-v) < -1.e-4:
                continue
            centre = tri[0]+(tri[1]-tri[0])*u+(tri[2]-tri[0])*v
            n = np.cross(tri[1]-tri[0], tri[2]-tri[0])
            n /= np.linalg.norm(n)
            side = np.cross([0., 1., 0.], n)
            side /= np.linalg.norm(side)
            up = np.cross(n, side)
            out = Mesh()
            def face(poly, depth, colour):
                mat, uv = dye(*colour)
                out.poly(centre+poly[:, :1]*side+poly[:, 1:]*up+n*depth, mat, uv=[uv]*len(poly))
            t = np.arange(14)*(2*np.pi/14)
            circle = np.column_stack((np.cos(t), np.sin(t)))
            face(circle*19, 1.7, (30, 32, 31))
            face(circle*16, 2.1, (233, 223, 184))
            face(circle*13, 2.5, (135, 183, 158))
            face(np.array([[-12,-3],[12,-3],[12,4],[-12,4]]), 2.9, (244, 232, 190))
            face(np.array([[-8,-1],[8,-1],[8,1],[-8,1]]), 3.3, (48, 47, 50))
            return out


def block(mesh, low, high, colour):
    mat, uv = dye(*colour)
    faces = Mesh().box(*low, *high, mat)
    for p, n, m, ao, _ in faces.f:
        mesh.poly(p, m, ao, [uv]*len(p), n)


def crates(fit, index, out):
    p, _, material = fit.triangles(index)
    low, high = p.min(1), p.max(1)
    dx, dy, dz = (high-low).T
    rear = ((material == MAT['livery']) & (high[:, 2] < -980) & (dz < 1) &
            (abs(dx-132) < 2) & (abs(dy-124) < 2))
    for x, y, z in np.unique(low[rear], axis=0):
        for l, b, r, t, tint in [(39, 85, 93, 99, (33, 34, 37)), (4, 112, 128, 117, (108, 109, 103)),
                                  (12, 9, 17, 108, (44, 42, 40)), (115, 9, 120, 108, (44, 42, 40))]:
            mat, uv = dye(*tint)
            out.poly([(x+l,y+b,z-1), (x+l,y+t,z-1), (x+r,y+t,z-1), (x+r,y+b,z-1)], mat, uv=[uv]*4)


def shutters(fit, names, appended):
    # The moving box lorry has a nine-slat roller shutter in cars_heavy.
    # Reuse its actual cab, lights, number, wheels and paint. Only the back
    # changes as each slat disappears up into the box.
    if 'lorry_box.body' not in names or 'unload_1' in names:
        return []
    index = names.index('lorry_box.body')+fit.head[3]
    p, _, material = fit.triangles(index)
    low, high = p.min(1), p.max(1)
    leaf = ((material == MAT['livery']) & (low[:, 1] >= 419) & (high[:, 1] < 1396) &
            (high[:, 2] < -1453) & (np.abs(p[:, :, 0]).max(1) < 506))
    if leaf.sum() != 28:
        print('Shutter already changed, retaining it')
        return []
    sec = fit.sec
    original = np.frombuffer(sec[b'MESH'], MESH)[index]
    first = int(fit.mesh[index]['first'][0])
    parts = sec[b'INDX']
    rear = fit.index[first:first+leaf.size*3].reshape(-1, 3)
    kept = rear[~leaf].ravel().tobytes()+appended.get(index, b'')
    box = Mesh()
    block(box, (-505,419,-1452), (505,435,-650), (75,64,55))
    block(box, (-505,435,-780), (505,1395,-770), (40,37,34))
    for sign in (-1,1):
        block(box, (sign*496-9,425,-1450), (sign*496+9,1395,-745), (83,81,78))
    for x, z, width, height, number in [(-457,-1365,340,239,2), (-106,-1230,300,295,2), (216,-1404,226,208,1)]:
        for j in range(number):
            y = 435+j*height
            block(box, (x,y,z), (x+width,y+height-2,z+292), (151-j*18,112-j*10,74))
            block(box, (x+width/2-15,y,z-2), (x+width/2+15,y+height-1,z+293), (193,165,115))
            block(box, (x+32,y+63,z-3), (x+88,y+102,z), (218,214,198))
    rows = []
    for step in range(1, 9):
        mesh = Mesh()
        mesh.f.extend(box.f)
        y = 419+step*105
        block(mesh, (-505,y,-1454), (505,1395,-1434), (211,211,205))
        for edge in range(y+105, 1394, 105):
            block(mesh, (-460,edge,-1456), (460,edge+4,-1454), (120,122,124))
        block(mesh, (-39,y+36,-1461), (39,y+58,-1454), (28,27,30))
        m = original.copy()
        v, t, _ = mesh.finish(m['scale'])
        base = sum(map(len, sec[b'VERT']))//16-int(m['base'])
        m['first'], m['count'] = sum(map(len, parts))//4, len(kept)//4+len(t)
        sec[b'VERT'].append(v.tobytes())
        parts.extend((kept, (t+np.uint32(base)).tobytes()))
        rows.append((f'unload_{step}', m))
    return rows


def windscreens(fit, names):
    meshes = fit.mesh.copy()
    vertices, indices = [fit.sec[b'VERT']], [fit.sec[b'INDX']]
    nv, ni = len(vertices[0])//16, len(indices[0])//4
    done, appended = [], {}
    for k, name in enumerate(names):
        if name.removesuffix('.body') not in KINDS:
            continue
        index = k+fit.head[3]
        m = meshes[index]
        extra = disc(fit, index)
        if extra is None:
            print('No glass', name)
            continue
        if name.removesuffix('.body') == 'milk_float':
            crates(fit, index, extra)
        v, t, _ = extra.finish(m['scale'])
        start, count = int(m['first'][0]), int(m['count'][0])
        old = fit.index[start:start+count]
        # The same last triangles mean that the job has already been done.
        if count >= len(t) and np.array_equal(fit.vertex[m['base']+old[-len(t):]], v[t]):
            continue
        m['first'][0], m['count'][0] = ni, count+len(t)
        vertices.append(v.tobytes())
        appended[index] = (t+np.uint32(nv-int(m['base']))).tobytes()
        indices.extend((old.tobytes(), appended[index]))
        nv += len(v)
        ni += count+len(t)
        done.append(name)
    fit.sec[b'MESH'] = meshes.tobytes()
    fit.sec[b'VERT'], fit.sec[b'INDX'] = vertices, indices
    print('Discs', len(done), done)
    return len(done), appended


KINDS = set('hatch80 hatch90 city saloon executive estate people coupe van_small taxi police van_large ambulance milk_float lorry_box lorry_tipper lorry_skip fire_engine minibus ice_van breakdown hatch80_worn saloon_dented'.split())


def fittings(fit, names, appended):
    head, sec = fit.head, fit.sec
    # One short ribbon over the shoulder for each occupied front seat.
    if 'car_belt_right' in names:
        return 0
    meshes = np.frombuffer(sec[b'MESH'], MESH)
    both = np.zeros(2, MESH)
    for j, sign in enumerate((-1, 1)):
        mesh = Mesh()
        mat, uv = dye(31, 32, 35, .9)
        # From the pillar behind the seat to the buckle beside the hip.
        path = [(126, 460, -65), (81, 443, 31), (44, 400, 84), (-44, 274, 79), (-94, 199, 16)]
        def ends(a):
            x, y, z = a
            return [[sign*(x+i*8), y-i*5, z] for i in (-1, 1)]
        for a, b in zip(path, path[1:]):
            q = ends(a)+ends(b)[::-1]
            for face in (q, q[::-1]):
                mesh.poly(face, mat, .85, [uv]*4)
        m = both[j]
        v, t, scale = mesh.finish(1/16)
        m['scale'], m['base'] = scale, sum(map(len, sec[b'VERT']))//16
        m['c'], m['r'] = (0, 325, 0), 230
        m['first'], m['count'] = sum(map(len, sec[b'INDX']))//4, len(t)
        m['near'] = (12500, 20000, 0)
        sec[b'VERT'].append(v.tobytes())
        sec[b'INDX'].append(t.tobytes())
    rows = [('car_belt_right', both[0]), ('car_belt_left', both[1])]
    rows.extend(shutters(fit, names, appended))
    last = head[4]
    print('Fittings', len(rows))
    sec[b'MESH'] = np.concatenate((meshes[:last], np.array([m for _, m in rows], MESH), meshes[last:])).tobytes()
    sec[b'PNAM'] = bytes(sec[b'PNAM']) + b''.join(n.encode()+b'\0' for n, _ in rows)
    sec[b'BODY'] = bytes(sec[b'BODY']) + bytes(len(rows)*48)
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    assert len(chunks) == (head[1]//head[2])**2
    chunks['mesh'] += len(rows)
    sec[b'CHNK'] = chunks.tobytes()
    head[4] += len(rows)
    return len(rows)


def refit(src, dst):
    fit = Fit(src/'city.trc')
    import cars_signs
    sec = fit.sec
    names = bytes(sec[b'PNAM']).decode().strip('\0').split('\0')
    things = np.frombuffer(sec[b'THNG'], THING).copy()
    lot = cars_signs.clear_kerbs(fit, things, names, KINDS)
    overhead(fit, names, things)
    junctions(fit)
    _, appended = windscreens(fit, names)
    fittings(fit, names, appended)
    cars_signs.fit_stock(fit, things, names, lot, MESH)
    dst.mkdir(parents=True, exist_ok=True)
    fit.write(dst/'city.trc')


if __name__ == '__main__':
    refit(*map(Path, sys.argv[1:]))
