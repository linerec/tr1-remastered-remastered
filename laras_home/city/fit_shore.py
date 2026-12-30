"""run.py fit_shore OLD_FOLDER NEW_FOLDER. Low water in metres, x east, z north.
One texel per SURF sample. Write only 32 by 32 tiles that are not deep or inland.
The triangles at low water, rather than the centres of piers or boats, mark obstacles.
"""
import math
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd

import addcar
from pack import MESH, THING, VERTEX

M = 434.
N = 2048
DX = 256/M


def grid(a, lo, hi):
    return np.rint(np.clip((a-lo)*(255/(hi-lo)), 0, 255)).astype('u1')


def triangles(vert, ix, row):
    a, n = row['first'][0], row['count'][0]
    return vert[ix[a:a+n].reshape(-1, 3)+row['base']]


def world(t, local, scale):
    p = local.astype('f8')*scale*t['scale']/4096
    a = t['yaw']*(math.tau/65536)
    c, s = math.cos(a), math.sin(a)
    x, z = p[..., 0].copy(), p[..., 2].copy()
    p[..., 0], p[..., 2] = x*c+z*s, x*s-z*c
    p += t['p']
    p[..., 1] = (p[..., 1]+2560)/M
    p[..., ::2] = p[..., ::2]/256-.5
    return p


def beach(bed, mud, tri, sand):
    # Interpolate the same triangles the near view draws. At a fold take the upper sheet.
    for a, b, c in tri:
        i, j = np.maximum(0, np.ceil(np.minimum(np.minimum(a, b), c)[::2]).astype(int))
        u, v = np.minimum(N, np.floor(np.maximum(np.maximum(a, b), c)[::2]).astype(int)+1)
        b, c = b-a, c-a
        det = b[0]*c[2]-c[0]*b[2]
        if abs(det) < 1.e-6 or i >= u or j >= v:
            continue
        z, x = np.ogrid[j:v, i:u]
        f = ((x-a[0])*c[2]-(z-a[2])*c[0])/det
        g = ((z-a[2])*b[0]-(x-a[0])*b[2])/det
        y = a[1]+f*b[1]+g*c[1]
        keep = (f >= 0) & (g >= 0) & (f+g <= 1) & (y > bed[j:v, i:u])
        bed[j:v, i:u][keep] = y[keep]
        mud[j:v, i:u][keep] = sand


def contacts(draw, tri):
    y = tri[:, :, 1]
    tri = tri[(y.min(1) <= .06) & (y.max(1) > .06)]
    if not len(tri):
        return 0
    other = np.roll(tri, 1, axis=1)
    a, b = (t[((tri[:, :, 1] > .06) != (other[:, :, 1] > .06))] for t in (tri, other))
    cut = a+(b-a)*((.06-a[:, 1:2])/(b[:, 1:2]-a[:, 1:2]))
    for line in np.rint(cut[:, ::2]).astype(int).reshape(-1, 4):
        draw.line(tuple(line.tolist()), fill=1)
    return len(tri)


def street_places(sec, h):
    """The same placed outlets and splash points as houses(), fronts() and ground()."""
    import rooms
    from pack import FACADE

    def mix(x):
        x = int(x) & 0xffffffff
        x = ((x ^ (x >> 16))*0x7feb352d) & 0xffffffff
        x = ((x ^ (x >> 15))*0x846ca68b) & 0xffffffff
        return x ^ (x >> 16)

    surface = np.frombuffer(sec[b'SURF'], 'u1').reshape(N, N)
    cells = np.frombuffer(sec[b'GRID'], '<u2')
    inside = np.zeros(len(cells), bool)
    for house in np.frombuffer(sec[b'ROOM'], rooms.ROW):
        for suffix in ('', '2'):
            j, n = int(house['cell'+suffix]), int(house['cells'+suffix])
            inside[j:j+n] = True
    outlets, pools = 0, 1
    print('Splash 307 385 permanent')
    for w in np.frombuffer(sec[b'FACD'], FACADE):
        for k in range(int(w['rows'])*int(w['cols'])):
            i = int(w['grid'])+k
            if i >= len(cells):
                continue
            m = int(cells[i])
            seed = int(w['seed']) ^ ((k*2654435) & 0xffffffff)
            if m == 51:
                if mix(seed) % 5:
                    continue
                x, z = .04*w['cell'][0], 126
            elif m in (39, 42, 13, 4, 43, 47, 26, 44) and not inside[i]:
                slot = mix(seed+709) % 16
                if not 1 <= slot < 4:
                    continue
                x = (.86 if m in (39, 42) else .5)*w['cell'][0]+(-560 if slot & 1 else 560)
                z = 790
            else:
                continue
            x += k % int(w['cols'])*w['cell'][0]
            c, s = w['along']
            u, v = (w['o'][0]+c*x+s*z)/1024, (w['o'][2]+s*x-c*z)/1024
            if m == 51:
                print('Gutter', i, round(u, 3), round(v, 3), round((w['o'][1]+(1+k//int(w['cols']))*w['cell'][1])/M, 3))
                outlets += 1
            elif 0 <= u < 512 and 0 <= v < 512:
                f = int(surface[int(4*u), int(4*v)])
                if not f & 16 and f & 7 != 6:
                    print('Splash', round(u, 3), round(v, 3), i)
                    pools += 1
    print('Wet weather outlets', outlets, 'play pools including permanent', pools)
    channels(sec, h)


def channels(sec, h):
    from pack import CHNK
    mat = sec[b'MATS'].split(b'\0')
    mesh = np.frombuffer(sec[b'MESH'], MESH)
    vert, ix = np.frombuffer(sec[b'VERT'], VERTEX), np.frombuffer(sec[b'INDX'], '<u4')
    for i, row in enumerate(np.frombuffer(sec[b'CHNK'], CHNK)):
        part = mesh[row['mesh']]
        j, n = part['first'][0], part['count'][0]
        face = ix[j:j+n].reshape(-1, 3)+part['base']
        a = vert[face[:, 0]]
        for m, title in [(b'glass', 'Street film'), (b'water', 'Channel')]:
            water = (a['m'] == mat.index(m)) & (a['n'][:, 1] > 121)
            for g in islands(vert['p'], face[water]):
                u, v = divmod(i, h[1]//h[2])
                p = (np.array([u, v])+.5)*h[2]+vert['p'][g][:, ::2].mean(0)/512
                print(title, *np.round(p, 3), len(g))
    names = sec[b'PNAM'].split(b'\0')
    for t in np.frombuffer(sec[b'THNG'], THING):
        k = int(t['mesh'])-h[3]
        if 0 <= k < len(names) and (b'spout' in names[k] or b'gutter' in names[k]):
            print(names[k].decode(), *np.round(t['p'][::2]/1024, 3))


def coast(src, dst):
    h, order, sec = addcar.load(src/'city.trc')
    names = [n.decode() for n in sec[b'PNAM'].split(b'\0')[:-1]]
    mat = sec[b'MATS'].split(b'\0')
    mesh, things = np.frombuffer(sec[b'MESH'], MESH), np.frombuffer(sec[b'THNG'], THING)
    vert, ix = np.frombuffer(sec[b'VERT'], VERTEX), np.frombuffer(sec[b'INDX'], '<u4')
    ground = np.frombuffer(sec[b'SURF'], 'u1').reshape(N, N).T
    wet = ((ground & 7) == 6) | ((ground & 32) != 0)
    bed = np.full(wet.shape, -10., 'f4')
    mud = np.zeros_like(wet)
    image = Image.new('L', wet.shape)
    draw = ImageDraw.Draw(image)
    # Work per model. Ignore furniture carried by the optional liner.
    uses = {}
    for t in things:
        if t['scale']:
            uses.setdefault(int(t['mesh']), []).append(t)
    count = 0
    for k, rows in uses.items():
        if not h[3] <= k < h[4]:
            continue
        name, row = names[k-h[3]], mesh[k]
        face = triangles(vert, ix, row)
        water = face['m'][:, 0] == mat.index(b'water')
        shore = name.split('.')[0] in ('beach', 'mud')
        if len(face) == 0:
            continue
        low, high = np.min(face['p'][:, :, 1])*row['scale'], np.max(face['p'][:, :, 1])*row['scale']
        for t in rows:
            x, y, z = t['p']
            here = f'{name} {x/1024:.3f} {z/1024:.3f}'
            if water.any():
                print('Basin', here, int(water.sum()))
            level = (-2560+.06*M-y)*4096/t['scale']
            if not shore and (not low <= level <= high or t['flags'] & 0x2000):
                continue
            tri = world(t, face['p'], row['scale'])
            if shore:
                beach(bed, mud, tri, name.startswith('mud'))
                print('Foreshore', here, len(tri))
            else:
                n = contacts(draw, tri)
                if n:
                    count += 1
                    print('Contact', here, n)
    print('Objects at water', count)
    # The city has no water polygon over the open sea. Keep every wet run, including bridges.
    for j in range(N):
        ends = np.flatnonzero(np.diff(np.r_[False, wet[j], False])).reshape(-1, 2)
        if len(ends):
            print('SURF', (j+.5)/4, ' '.join(f'{a/4:g}-{b/4:g}' for a, b in ends))
    bank = bed > -9
    sea = wet & (bed < 0)
    distance = (nd.distance_transform_edt(sea)-nd.distance_transform_edt(~sea)-np.where(sea, .5, -.5))*DX
    depth = np.where(sea, 3.92, -2.).astype('f4')
    depth[bank] = -bed[bank]
    for a, b, c, d, y, _, dry, _ in struct.iter_unpack('<6f2I', sec.get(b'DEEP', b'')):
        if not dry:
            depth[int(b/256):int(d/256), int(a/256):int(c/256)] = (-2560-y)/M
    # The toe of each sheet runs out below the mesh. Continue its fall into green water.
    reach, near = nd.distance_transform_edt(~bank, return_indices=True)
    shore = np.clip(1.-reach*DX/13., 0, 1)
    depth = np.where(sea & ~bank, np.minimum(depth, np.maximum(0., -bed[tuple(near)])+.29*reach*DX), depth)
    # Positive for shingle, negative for sand. At engineered banks use small reflected waves only.
    kind = np.where(mud[tuple(near)], -shore, shore)
    wall = nd.distance_transform_edt(~np.asarray(image, bool))*DX
    field = np.stack([grid(distance, -16, 16), grid(depth, -2, 6), grid(kind, -1, 1), grid(wall, 0, 4)], 2)
    tiles = field.reshape(64, 32, 64, 32, 4).transpose(0, 2, 1, 3, 4)
    with (dst/'shore.bin').open('wb') as out:
        out.write(b'SHORE001')
        for j, line in enumerate(tiles):
            for i, tile in enumerate(line):
                solid = (tile == tile[0, 0]).all()
                out.write(tile[0, 0].tobytes() if solid else bytes(4)+tile.tobytes())
    print('Field', (dst/'shore.bin').stat().st_size, 'bytes, wet', int(wet.sum()), 'bank', int(bank.sum()))
    for u, v in [(341.4, 76.8), (343, 76), (345, 76), (340, 110), (350, 45), (368, 84)]:
        print('Bed', u, v, 'depth', round(float(depth[int(v*4), int(u*4)]), 2))
    for v in (78, 84, 110, 118, 124, 140, 198):
        print('Waterline', v, np.flatnonzero(np.diff(sea[4*v]))/4)
    street_places(sec, h)
    return sec[b'ROOM']


def sections(data):
    for i in range(struct.unpack_from('<I', data, 8)[0]):
        yield struct.unpack_from('<4sIQQII', data, 32+i*32)


def read(data, types):
    from places_under import unpack
    assert data[:8] == b'TRROOMS2'
    return {n: np.frombuffer(unpack(data, pos, size, stride, how, blocks), types[n]).copy()
            for n, stride, pos, size, how, blocks in sections(data) if n in types}


def replace(data, path, tables):
    # Preserve all the light, pictures, room and model numbers byte for byte.
    from rooms import squeeze
    with path.open('wb') as out:
        rows = list(sections(data))
        out.write(data[:32+32*len(rows)])
        offsets = []
        for name, stride, pos, size, how, blocks in rows:
            if name in tables:
                raw = tables[name].tobytes()
                assert len(raw) == size
                how, body, blocks = squeeze(name, stride, raw)
            else:
                length = 4*blocks+sum(struct.unpack_from(f'<{blocks}I', data, pos))
                body = data[pos:pos+length]
            out.write(bytes(-out.tell() % 16))
            offsets.append(struct.pack('<4sIQQII', name, stride, out.tell(), size, how, blocks))
            out.write(body)
        out.seek(32)
        out.write(b''.join(offsets))


def islands(p, face):
    # Join chart seams where the light atlas has duplicated a corner.
    groups = {}
    for tri in face:
        key = [tuple(p[j]) for j in tri]
        group = set(key)
        for k in key:
            group.update(groups.get(k, ()))
        for k in group:
            groups[k] = group
    bins = {}
    for j in np.unique(face):
        bins.setdefault(id(groups[tuple(p[j])]), []).append(j)
    return list(bins.values())


def interiors(src, dst, houses):
    import rooms
    main = (src/'rooms.trr').read_bytes()
    t = read(main, {b'PLAN': rooms.PLAN, b'DRAW': rooms.DRAW, b'MODL': rooms.MODEL, b'COPY': rooms.COPY,
                    b'WORK': rooms.WORK, b'USES': rooms.USE})
    plan, models = t[b'PLAN'], t[b'MODL']
    names = models['name']
    origins = {h['name']: h['o']/[1024, M, 1024] for h in np.frombuffer(houses, rooms.ROW)}
    data = (src/'deep.trr').read_bytes()
    geo = read(data, {b'VERT': rooms.VERTEX, b'INDX': '<u4'})
    v, ix = geo[b'VERT'], geo[b'INDX']
    ink = v['c'][:, :3]
    pieces = 0
    for row in models:
        name = row['name'].decode()
        if not int(row['near']) & 2 or not row['count']:
            continue
        a, n, base = (int(row[k]) for k in ('first', 'count', 'base'))
        corners = ix[a:a+n]
        ids = np.unique(corners)+base
        if name == 'tr_drop':
            # Two double-sided quads in the old allocation. The first follows the
            # drop, the other expands at the floor. No luminous cone remains.
            assert len(ids) >= 8 and n >= 24
            v[ids] = np.zeros((), rooms.VERTEX)
            q = np.arange(base, base+8)
            v['m'][q] = [240]*4+[241]*4
            v['n'][q, 2] = 127
            v['uv'][q] = [(-1, -1), (-1, 1), (1, 1), (1, -1)]*2
            v['lm'][q] = 65535
            corners[:] = 0
            sides = np.array([0, 1, 2, 0, 2, 3, 2, 1, 0, 3, 2, 0])
            corners[:24] = np.r_[sides, sides+4]
            print('Drop', name, n//3, 'old faces replaced')
        if name == 'kd_drips':
            v['m'][ids] = 244
            for g in islands(v['p'], corners.reshape(-1, 3)+base):
                p = v['p'][g][:, ::2].astype(float)
                v['uv'][g] = (p-p.mean(0))/np.maximum(1., np.ptp(p, 0)*.5)
            print('Footprints', name, n//6)
        if name == 'kc_pool':
            v['m'][ids] = 243
            v['uv'][ids] = (v['p'][ids][:, ::2]-[0, 485])/[1290, 460]
    for i, room in enumerate(plan):
        name = room['name'].decode()
        print('Room', name, *np.round(origins[room['name']], 3))
        for c in t[b'COPY'][t[b'COPY']['room'] == i]:
            what = names[c['model']].decode()
            if what in ('urn', 'tank', 'np_dish', 'np_cooler', 'kt_tank', 'ck_bucket', 'bucket_b', 'kd_drips') or any(
                    q in what for q in ('basin', 'sink', 'shower', 'water', '_pool', 'bath', 'spout')):
                print(' Fixture', what, *np.round(c['p'], 3))
        for w in t[b'WORK'][t[b'WORK']['room'] == i]:
            if w['kind'] == 3:
                print(' Level', w['name'].decode(), *w['lo'], *w['hi'])
        a, n = room['uses']
        for u in t[b'USES'][a:a+n]:
            if any(q in u['name'] for q in (b'leak', b'water', b'flow', b'jet', b'tap_', b'fall', b'bath', b'spray')):
                print(' Source', u['name'].decode(), *u['p'])
        if not name.startswith(('kt_', 'kc_')):
            continue
        for row in t[b'DRAW'][t[b'DRAW']['room'] == i]:
            if not row['pad'][0]:
                continue
            j, n = row['first'], row['count']
            face = ix[j:j+n].reshape(-1, 3)+row['base']
            if not len(face):
                continue
            q = face[:, 0]
            m = v['m'][q]
            for code, desc in ((0x1000, 'Fall'), (0x3000, 'Wet floor')):
                use = (m & 0x3000) == code
                if use.any():
                    print(' ', desc, int(use.sum()), 'triangles')
            # Standalone puddles. kt_2 and the shutter's falling drops leave
            # their wet edge directly in the floor shader, also between sleepers.
            film = ((ink[q] == [131, 151, 148]).all(1) & ((m & 0x600) == 0x600)) | ((m == 243) & name.startswith('kc_'))
            for g in islands(v['p'], face[film]):
                p = v['p'][g][:, ::2].astype(float)
                centre = (p.min(0)+p.max(0))*.5
                v['m'][g] = 243
                v['uv'][g] = (p-centre)/np.maximum(1., np.ptp(p, 0)*.5)
                if len(g) > 6:
                    print(' Film', *(centre*.001))
                    pieces += 1
            wet = (ink[q] == [54, 79, 77]).all(1) & ((m & 0x3400) == 0x3400)
            if name in ('kt_2', 'kt_4'):
                for g in islands(v['p'], face[wet]):
                    p = v['p'][g][:, ::2].astype(float)
                    print(' Pool', *(p.mean(0)*.001))
                    if name == 'kt_2':
                        v['m'][g] = 242
                    elif p[:, 1].mean() > -7000:
                        v['m'][g] = 245
                    else:
                        v['m'][g] = 243
                        v['uv'][g] = (p-p.mean(0))/[1510, 1140]
            if name.startswith('kc_'):
                run = ((ink[q] == [40, 67, 61]).all(1) | (ink[q] == [43, 104, 77]).all(1)) & (v['n'][q, 1] > 120)
                if run.any():
                    print(' Runnel', int(run.sum()))
                    v['m'][face[run]] = 245
    print('Closed line films', pieces)
    replace(data, dst/'deep.trr', geo)


def main(old, new):
    src, dst = Path(old), Path(new)
    if src.resolve() == dst.resolve():
        raise ValueError('use a fresh output directory')
    dst.mkdir(parents=True, exist_ok=True)
    houses = coast(src, dst)
    interiors(src, dst, houses)


if __name__ == '__main__':
    main(*sys.argv[1:])
