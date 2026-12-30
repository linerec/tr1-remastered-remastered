"""Repairs in the split file. Leave the two sets apart, including their different light and tile numbers."""
import struct

import numpy as np

import deep_split
import rooms
from room_finish import fittings
from room_sweep import cast, surface, tree, uv_stretch
from fit_rooms import put, span, table


def made(k):
    pieces = k.pieces()
    if not pieces:
        return np.empty(0, rooms.VERTEX), np.empty((0, 3), 'u4')
    out = dict(VERT=[], INDX=[], nv=0, ni=0)
    vs = [rooms.corners(t, p, m, ao, uv, None, {}, {}) for t, p, m, ao, uv, tri in pieces]
    at = np.cumsum([0]+list(map(len, vs)))
    rooms.store(out, vs, [q[-1]+j for j, q in zip(at, pieces)], None, 0, -1)
    return out['VERT'][0], out['INDX'][0].reshape(-1, 3)


def rehang(v, tri, name):
    """Use the long intact direction of the weave and measure the return in metres.
    Split only the damaged triangles. A shared vertex may also be on a perfectly good face."""
    tile = np.flatnonzero((v['m'][tri[:, 0]] & 0x300) == 0x200)
    if not len(tile):
        return v, tri, 0
    q = v[tri[tile]]
    bad = tile[uv_stretch(q['p'].astype('f4')*.001, q)]
    if not len(bad):
        return v, tri, 0
    q = v[tri[bad]].copy()
    for face in q:
        p, uv = face['p'].astype(float)*.001, face['uv'].astype(float)
        axis = np.ptp(p, axis=0).argmax()
        j = np.ptp(uv, axis=0).argmax()
        a, b = p[:, axis], uv[:, j]
        if np.ptp(a) < .001:
            continue
        scale = max(.12, min(10., np.ptp(b)/np.ptp(a)))
        # At the crown of the arch the planar projection changes axis halfway
        # over a quad. Continue the whitewash at the size used in places_arch.
        if name == 'arch_pianos':
            scale, j = 1./1.9, 1
            b = a
        across = p.copy()
        across[:, axis] = 0.
        m, n = across.min(0), across.max(0)
        r = np.argmax(n-m)
        length = np.linalg.norm(n-m)
        if length < .0001:
            continue
        # Same anchor on both triangles of the strip. No seam along its diagonal.
        sign = 1 if b[a.argmax()] >= b[a.argmin()] else -1
        face['uv'][:, j] = sign*a*scale
        face['uv'][:, 1-j] = (p[:, r]-m[r])*length/(n[r]-m[r])*scale
    # A mitred end can be nearly parallel to the main axis. Use a basis in its plane.
    for i in np.flatnonzero(uv_stretch(q['p'].astype('f4')*.001, q)):
        face = q[i]
        p = face['p'].astype(float)*.001
        along, across = p[1:]-p[0]
        if across@across > along@along:
            along, across = across, along
        along /= np.linalg.norm(along)
        across -= along*(across@along)
        across /= np.linalg.norm(across)
        face['uv'] = (p-p[0])@np.stack([along, across], axis=1)
    tri = tri.copy()
    tri[bad] = np.arange(len(v), len(v)+q.size).reshape(-1, 3)
    return np.concatenate([v, q.ravel()]), tri, len(bad)


def light_faces(v, tri, p, side, data):
    """Borrow the room probes only where the entire sampled face is without either light."""
    lm = v['lm']
    at = np.flatnonzero((lm[tri].max((1, 2)) < 65535) & ((v['m'][tri[:, 0]] & 0xc000) == 0))
    points = v['p'][tri[at]].astype('f4')*.001
    a, b, c = points.transpose(1, 0, 2)
    at = at[np.linalg.norm(np.cross(b-a, c-a), axis=1) > .016]
    if not len(at):
        return 0
    coords = np.array([[1/3]*3, [.8, .1, .1], [.1, .8, .1], [.1, .1, .8]])
    x, y = np.clip((coords@lm[tri[at]]*side/65534).astype(int), 0, side-1).transpose(2, 0, 1)
    val = np.zeros_like(x, float)
    for j in range(2):
        pos = (int(p['light'])*2+j)*side*side
        pic = deep_split.seen(data['LGHT'][1][pos:pos+side*side])
        val += pic[y, x].mean(2)
    dark = at[val.max(1) < .002]
    if not len(dark):
        return 0
    # Never mix the 65535 sentinel and an atlas coordinate in one triangle.
    mark = np.zeros(len(v), bool)
    mark[tri[dark]] = True
    while True:
        group = mark[tri]
        cut = group.any(1) & ~group.all(1)
        if not cut.any():
            break
        mark[tri[cut]] = True
    ids = np.flatnonzero(mark[tri].all(1))
    # Leave large connected charts with a pool of real light intact.
    shared = np.zeros(len(v), bool)
    shared[tri[at[val.max(1) >= .002]]] = True
    if shared[tri[ids]].any():
        root = rooms.room_bake._islands(tri.astype('i8'), len(v))
        mark &= ~np.isin(root, np.unique(root[shared]))
    lm[mark] = 65535
    return int(mark[tri].all(1).sum())


def backing(v, tri, eyes, delta):
    """Thin free edges seen from inside. Keep closed solids, glazing, decals and paired faces as they were."""
    if not len(eyes) or not len(tri):
        return v, tri, 0
    points = v['p'][tri]
    # An open edge is one used just once, even across a change of material.
    _, point = np.unique(v['p'].copy().view('V6'), return_inverse=True)
    ix = point.ravel()[tri].astype('i8')
    hi = np.roll(ix, 1, 1)
    edge = np.minimum(ix, hi)*len(v)+np.maximum(ix, hi)
    _, which, count = np.unique(edge.ravel(), return_inverse=True, return_counts=True)
    single = (count[which.reshape(-1, 3)] == 1).any(1)
    t = points.astype('f4')*.001
    area = np.linalg.norm(np.cross(t[:, 1]-t[:, 0], t[:, 2]-t[:, 0]), axis=1)
    test = single & (area > .006) & ((v['m'][tri[:, 0]] & 0x100) == 0)
    if not test.any():
        return v, tri, 0
    order, bvh = tree(t)
    dirs = np.array([(np.sin(a), tilt, np.cos(a)) for tilt in (-.62, 0, .72) for a in np.arange(8)*np.pi/4]+[(0, 1, 0), (0, -1, 0)], 'f4')
    hits = cast((eyes-delta).astype('f4'), dirs, order, *bvh)
    seen = -hits[hits < 0]-1
    mask = test & (np.bincount(seen, minlength=len(tri)) > 0)
    if not mask.any():
        return v, tri, 0
    unique, rev = np.unique(tri[mask, ::-1], return_inverse=True)
    other = v[unique].copy()
    other['n'] = -other['n']
    other['lm'] = 65535
    return np.r_[v, other], np.vstack([tri, rev.reshape(-1, 3)+len(v)]).astype('<u4'), int(mask.sum())


def public(town, head, sec, lower, deep):
    plan = table(sec, 'PLAN', rooms.PLAN)
    draw = table(sec, 'DRAW', rooms.DRAW)
    model = table(sec, 'MODL', rooms.MODEL)
    copies = table(sec, 'COPY', rooms.COPY)
    house = {r['name']: r for r in town.get(b'ROOM', rooms.ROW)}
    nav = np.frombuffer(sec['NAVG'][1], 'u1')
    totals = np.zeros(5, int)
    changes = []
    for below, (h, data) in enumerate(((head, sec), (lower, deep))):
        v = np.frombuffer(data['VERT'][1], rooms.VERTEX)
        ix = np.frombuffer(data['INDX'][1], '<u4')
        # Save the original spans first. Several names may be aliases of one drawing.
        refs = {}
        def ref(r, first='first', count='count', base='base'):
            if r[count]:
                key = (int(r[first]), int(r[count]), int(r[base]))
                refs.setdefault(key, []).append((r, first, count, base))
        for r in draw:
            if r['pad'][0] == below:
                ref(r)
        for r in model:
            if (int(r['near']) >> 1) == below:
                ref(r)
                ref(r, 'clear', 'nclear', 'pad')
        def original(r):
            first, count, base = int(r['first']), int(r['count']), int(r['base'])
            t = ix[first:first+count].reshape(-1, 3)
            return (first, count, base), v[base:base+int(t.max())+1], t
        def corners(obj):
            return original(model[obj['model']])[1]['p']*.001
        patch = {}
        if not below:
            for r in model:
                if r['near'] & 2 or not r['count']:
                    continue
                if r['name'] in (b'gr_flowers', b'gr_chandelier', b'ck_lemon'):
                    k = rooms.RoomKit(None)
                    rooms.room_things.THINGS[r['name'].decode()][0](k)
                    key, _, _ = original(r)
                    patch[key] = made(k)
                elif r['name'] == b'pn_mixer':
                    key, mesh, tri = original(r)
                    mesh = mesh.copy()
                    y = mesh['p'][:, 1]
                    y[y < 160] = np.rint((y[y < 160]-int(y.min()))*(160./(160-int(y.min()))))
                    patch[key] = mesh, tri
        for i, p in enumerate(plan):
            name = p['name'].decode()
            if name.startswith(('kc_', 'kt_')) or p['pad'] != below:
                continue
            rows = copies[span(*p['copies'])]
            names = model['name'][rows['model']]
            direct = np.flatnonzero((draw['room'] == i) & (draw['what'] == 1))
            shell = np.flatnonzero(names == (name+'_shell').encode())
            if len(direct):
                r = draw[direct[0]]
                delta = np.zeros(3, 'f4')
            elif len(shell):
                q = rows[shell[0]]
                r = model[q['model']]
                delta = q['p']
            else:
                raise ValueError('Missing room shell '+name)
            key, mesh, tri = original(r)
            mesh = mesh.copy()
            saved = rows['p'].copy()
            k = fittings(name, p, house[p['name']], rows, names, corners)
            added, local = made(k)
            if name == 'sovereign':
                pos = mesh['p'][tri].astype('i4')
                lo, hi = pos.min(1), pos.max(1)
                stairs = (lo[:, 0] >= 8350) & (hi[:, 0] <= 10400) & (lo[:, 2] >= -11000) & (hi[:, 2] <= -9380)
                stairs &= (((hi[:, 1] <= 960) & (mesh['m'][tri[:, 0]] == 1035)) |
                           ((hi[:, 2] <= -10940) & (mesh['c'][tri[:, 0], 0] == 26) & (hi[:, 1] <= 3500)))
                assert stairs.sum() == 58, ('circle stair', stairs.sum())
                tri = tri[~stairs]
            mesh, tri, uv = rehang(mesh, tri, name)
            dark = light_faces(mesh, tri, p, h[0], data)
            back = 0
            if name != 'grand_hotel':
                eyes, hung = surface(house[p['name']], p, nav, town)
                keep = (np.abs(eyes[:, 0]) < p['w']/2-.15) & (eyes[:, 2] < -.48) & (eyes[:, 2] > -p['d']-.19)
                mesh, tri, back = backing(mesh, tri, eyes[keep], delta)
            shifts = int((rows['p'] != saved).any(1).sum())
            counts = [len(local), shifts, uv, dark, back]
            if sum(counts) or name == 'sovereign':
                if len(added):
                    assert not delta.any()
                    tri = np.vstack([tri, local+len(mesh)])
                    mesh = np.concatenate([mesh, added])
                used, inv = np.unique(tri, return_inverse=True)
                patch[key] = mesh[used], inv.reshape(-1, 3).astype('<u4')
                totals += counts
                changes.append((name, *counts))
        vertices, indices = [], []
        nv = ni = 0
        for key, items in sorted(refs.items()):
            first, count, base = key
            if key in patch:
                mesh, tri = patch[key]
            else:
                tri = ix[first:first+count]
                mesh = v[base:base+int(tri.max())+1]
            for r, a, b, c in items:
                r[a], r[b], r[c] = ni, tri.size, nv
            vertices.append(mesh)
            indices.append(tri.ravel())
            nv += len(mesh)
            ni += tri.size
        put(data, 'VERT', np.concatenate(vertices))
        put(data, 'INDX', np.concatenate(indices).astype('<u4'))
        if below:
            sec['DEEP'] = 4, struct.pack('<4I', lower[3], nv, ni, 1)
    for key, value in [('COPY', copies), ('DRAW', draw), ('MODL', model)]:
        put(sec, key, value)
    print('room, added triangles, moved things, uv, borrowed light, reverse')
    for row in changes:
        print(*row, sep=',')
    print('total', *totals, flush=True)
