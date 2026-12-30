"""run.py fit_s_feet OLD NEW [BOOK_CITY]. Pass the original town for relocated diary places."""
from math import cos, sin, pi, hypot
from pathlib import Path
import json
import addcar
from bodies import BODY
from pack import MESH, VERTEX
import numpy as np
from struct import iter_unpack, pack, pack_into, unpack, unpack_from
import sys


def passages(f):
    if f.read(8) != b'TRCITY01':
        raise ValueError('Not a city')
    count, _, _, first, _, _ = unpack('<6I', f.read(24))
    sections = {tag: (at, size) for tag, stride, at, size in iter_unpack('<4sIQQ', f.read(24*count))}

    def rows(tag, fmt):
        at, size = sections[tag]
        f.seek(at)
        return iter_unpack(fmt, f.read(size))

    # The roof fitter matched 'duct' in 'viaduct'. Match only the actual
    # corners of these meshes in CLMB. They can move or change order.
    at, size = sections[b'PNAM']
    f.seek(at)
    names = f.read(size).decode().strip('\0').split('\0')
    railway = {first+i for i, name in enumerate(names) if name.startswith('viaduct.')}
    meshes = list(rows(b'MESH', '<5f11I'))
    points = set()
    for x, y, z, yaw, scale, mesh, flags, far in rows(b'THNG', '<fff4H8xf'):
        if mesh not in railway or far <= 0:
            continue
        m = meshes[mesh]
        a, b = cos(yaw*pi/32768), sin(yaw*pi/32768)
        unit = m[4]*scale/4096
        f.seek(sections[b'INDX'][0]+4*m[6])
        last = max(k for k, in iter_unpack('<I', f.read(4*m[9])))
        f.seek(sections[b'VERT'][0]+16*m[5])
        for u, _, v in iter_unpack('<hhh10x', f.read(16*(last+1))):
            points.add(pack('<ff', x+unit*(u*a+v*b), z+unit*(u*b-v*a)))

    # Short pier caps keep their foot. A long horizontal cap above a
    # walkway needs a soffit, not a wall down to the lowest pier in the mesh.
    at, size = sections[b'CLMB']
    f.seek(at)
    raw = f.read(size)
    for k, row in enumerate(iter_unpack('<18fII', raw)):
        low, high, n, layer = row[16:]
        if layer != 4 or high-low < 4*434:
            continue
        p = list(zip(row[:2*n:2], row[1:2*n:2]))
        if not all(pack('<ff', *q) in points for q in p):
            continue
        if max(hypot(x-u, z-v) for x, z in p for u, v in p) > 6*434:
            yield 80*k+64, high-434


def canteen(fine):
    """A dockside tea counter on the existing delivery van chassis."""
    from cars_work import (van_front, box, BIG, dye, rect, HOLE, paint, cube,
                           WHITEWASH, GREY, ALU, upright, RED, AMBER)
    c = van_front(0 if fine else 1, -2590)
    m = c.one
    green = dye(25, 82, 64, .4)
    for face in (c.side, c.front, c.rear):
        face(box(-BIG, 0, BIG, 755), green, .5)
    c.window(rect(-1900, 1300, -420, 2020, 40), 'side', 18, HOLE, side=1)
    c.window(rect(80, 1400, 720, 1960, 40, 1), 'rear', 16)
    cube(m, WHITEWASH, 880, 1225, -1960, 1180, 1262, -360)
    cube(m, green, 900, 2060, -1990, 1330, 2110, -330)
    cube(m, GREY, -880, 560, -2500, 880, 570, 60)
    cube(m, ALU, -860, 560, -2400, -300, 1240, -300)
    cube(m, ALU, 380, 560, -1900, 840, 1210, -420)
    upright(m, [(155, 0), (155, 450), (120, 490), (0, 500)], 12, ALU, (-570, 1240, -970))
    for z in (-1660, -1520, -1380):
        upright(m, [(40, 0), (45, 105), (36, 105), (36, 80)], 10, WHITEWASH, (1050, 1262, z))
    paint(c, 'DOCK TEAS', -1150, 875, 225, green, side=-1, wide=2250)
    paint(c, 'HOT TEA', -1150, 905, 190, green, side=1, wide=1560)
    paint(c, 'TEA', 0, 1080, 195, green, 'rear', wide=1000)
    c.lamp(c.on_rear(box(840, 860, 940, 1100)), RED)
    c.lamp(c.on_rear(box(840, 790, 940, 856)), AMBER)
    c.bumper(False, 480, [(-20, 330), (60, 336), (70, 480), (-10, 500)], -1500-376)
    c.lip()
    c.shadow()
    c.number(False, 640, 1)
    return c.finish()


def van_mesh(head, sec, chassis):
    first, last = head[3:5]
    made, scale = addcar.lods(canteen)
    meshes = np.frombuffer(sec[b'MESH'], MESH)
    row = meshes[chassis:chassis+1].copy()
    nv = len(sec[b'VERT'])//VERTEX.itemsize
    row['base'], row['scale'] = nv, scale
    points = []
    for i, (v, ix) in enumerate(made):
        row['first'][0, i], row['count'][0, i] = len(sec[b'INDX'])//4, len(ix)
        sec[b'VERT'] += v.tobytes()
        sec[b'INDX'] += (ix+(nv-int(row['base'][0]))).astype('<u4').tobytes()
        nv += len(v)
        points.append(v['p'].astype(float)*scale)
    p = np.concatenate(points)
    row['c'], row['r'] = (p.min(0)+p.max(0))/2, np.linalg.norm(np.ptp(p, axis=0))/2
    for field in ('first', 'count'):
        row[field][0, 2] = row[field][0, 1]
    sec[b'MESH'] = np.concatenate([meshes[:last], row, meshes[last:]]).tobytes()
    sec[b'PNAM'] += b'dock_teas\0'
    bodies = np.frombuffer(sec[b'BODY'], BODY)
    sec[b'BODY'] += bodies[chassis-first].tobytes()
    head[4] += 1
    return last


def clear_junctions(sec):
    """A paved square can contain a walled, octagonal kiosk. Its doorway
    is for a caller, never a shortcut through the middle of the kiosk."""
    ring = list(iter_unpack('<ff', sec[b'RING']))
    roofs, walls = [], {}
    for start, n, low, high in iter_unpack('<IIff', sec[b'PRSM']):
        if n == 4 and high-low > 2*434:
            walls.setdefault(high, []).append(ring[start:start+4])
        elif n == 8:
            roof = ring[start:start+n]
            x = sum(a for a, b in roof)/8
            z = sum(b for a, b in roof)/8
            radii = [hypot(a-x, b-z) for a, b in roof]
            if 1.8*434 < min(radii) and max(radii) < 4*434 and max(radii)-min(radii) < .1*434:
                roofs.append((x, z, max(radii), low))
    points = bytearray(sec[b'WPNT'])
    nodes = bytearray(sec[b'WNOD'])
    ways = list(iter_unpack('<HHIfHhBBH', sec[b'WWAY']))
    shared = {}
    for a, b, first, length, count, cross, kind, flags, pad in ways:
        shared.setdefault(a, set()).add(first)
        shared.setdefault(b, set()).add(first+count-1)
    moved = 0
    for x, z, radius, top in roofs:
        sides = [wall for wall in walls.get(top, []) if all(abs(hypot(u-x,v-z)-radius) < .4*434 for u,v in wall)]
        if len(sides) < 6:
            continue
        for i, (u, v, first, count, pad) in enumerate(iter_unpack('<ffIHH', bytes(nodes))):
            if count < 3 or hypot(u-x, v-z) > radius:
                continue
            # Rebuild the last few metres of every arm in the same
            # coordinate frame. Net::bind measures arc distance anew and
            # scales back to the stored length, so all stops keep their s.
            for a,b,first,length,n,cross,kind,flags,pad in ways:
                if a != i and b != i:
                    continue
                for k in range(first, first+n):
                    xx, zz, left, right = unpack_from('<4H', points, k*8)
                    dx, dz = xx*8-x, zz*8-z
                    d = hypot(dx,dz)
                    if d < 1 or d > radius+2.5*434:
                        continue
                    span = min(left, right, max(.38*434, d-radius-.46*434))
                    scale = max(1, (radius+.99*434)/d)
                    pack_into('<4H', points, k*8, round((x+scale*dx)/8), round((z+scale*dz)/8),
                              int(span), int(span))
            k = min(shared[i])
            xx, zz = unpack_from('<HH', points, k*8)
            pack_into('<ff', nodes, 16*i, xx*8, zz*8)
            for k in shared[i]:
                pack_into('<HH', points, k*8, xx, zz)
            moved += 1
    if moved:
        sec[b'WPNT'], sec[b'WNOD'] = points, nodes
    print('pavement junctions inside kiosks', moved)


def fit(head, sec, src, dst):
    clear_junctions(sec)
    first = head[3]
    names = sec[b'PNAM'].decode().strip(chr(0)).split(chr(0))
    things = sec[b'THNG']
    models = {}
    for row in iter_unpack('<fff4HIIf', things):
        if first <= row[5] < first+len(names):
            name = names[row[5]-first]
            if name in ('gallopers', 'wheel_frame', 'container_ship', 'ice_van'):
                models.setdefault(name, []).append(row)

    if b'LFHT' in sec:
        original = sec[b'LFHT']
        extra = bytearray()

        steps = bytearray()

        def deck(row, stair=False):
            raw = pack('<8f4I', *row)
            if stair and raw not in sec[b'PLAT'] and raw not in steps:
                steps.extend(raw)
            if raw not in original and raw not in extra:
                extra.extend(raw)

        for x, y, z, yaw, scale, *_ in models.get('wheel_frame', []):
            m = 434*scale/4096
            # Match the flat boarding platform, never the wheel's steelwork.
            for p in iter_unpack('<8f4I', sec[b'PLAT']):
                if (hypot((p[0]+p[3])/2-x, (p[2]+p[5])/2-z) < .1*m and
                        abs(p[1]-y-1.1*m) < .05*m and abs(p[6]-5.6*m) < .05*m):
                    deck(p)
                    # As built in seaside_rides.wheel_frame and kit.steps.
                    a, b = cos(yaw*pi/32768), sin(yaw*pi/32768)
                    for i in range(7):
                        d = (7.55-.3*i)*m
                        u, v, h = x+b*d, z-a*d, y+1.1*m*(i+1)/7
                        deck((u-1.6*m*a, h, v-1.6*m*b, u+1.6*m*a, h, v+1.6*m*b,
                              .151*m, .22*m, 1, 0, 0, 0), stair=True)
                    break
        # Concentric treads. A zero-length centre line denotes a disc.
        for x, y, z, yaw, scale, *_ in models.get('gallopers', []):
            m = 434*scale/4096
            for radius, height in ((6.88, .48), (7.22, .24)):
                h = y+height*m
                deck((x, h, z, x, h, z, radius*m, .12*m, 1, 0, 0, 0))
        if steps:
            # A sailing liner occupies the tail of PLAT. The physics
            # loader drops exactly that many rows when she sails.
            tail = unpack_from('<I', sec[b'SHIP'])[0] if b'SHIP' in sec else 0
            insert = len(sec[b'PLAT'])-48*tail
            sec[b'PLAT'] = sec[b'PLAT'][:insert]+steps+sec[b'PLAT'][insert:]
        if extra:
            sec[b'LFHT'] = extra+original
        print('boarding deck and treads', len(extra)//48)

    # A refreshment van at the dock shift meeting point beside the ship.
    # Park parallel to the nearest quay between its footway and the siding.
    ships = models.get('container_ship')
    vans = models.get('ice_van')
    if not ships or not vans or 'dock_teas' in names:
        return
    places = list(iter_unpack('<ffffHHHhBBH', sec[b'WPLC']))
    docks = [p for p in places if p[-1]//64 == 0xa000//64+30]
    berths = [p for p in places if p[8] == 13 and p[9] in (8, 9)]
    if not docks or not berths:
        return
    sx, _, sz = ships[0][:3]
    dock = min(docks, key=lambda p: hypot(p[0]-sx, p[1]-sz))
    x, z = dock[:2]
    if hypot(x-sx, z-sz) > 35*434:
        return
    edge = min(berths, key=lambda p: hypot(p[0]-x, p[1]-z))
    angle = edge[4]*pi/32768
    x -= 2.36*434*sin(angle)
    z -= 2.36*434*cos(angle)
    if any(hypot(v[0]-x, v[2]-z) < 3*434 for v in vans):
        return
    # The same stable chunk ordering and thing references as fit_loose.
    chunks = [list(p) for p in iter_unpack('<4f5I2fI', sec[b'CHNK'])]
    model = van_mesh(head, sec, vans[0][5])
    for row in chunks:
        row[4] += 1
    cell = int(x/32768)*16+int(z/32768)
    chunk = chunks[cell]
    at = chunk[5]+chunk[6]
    chunk[6] += 1
    for row in chunks[cell+1:]:
        row[5] += 1
    van = pack('<3f4HIIf', x, 0, z, (edge[4]+16384)%65536, 4096, model, 0, 0xffddede0, 7925, 204800)
    sec[b'THNG'] = things[:32*at]+van+things[32*at:]
    sec[b'CHNK'] = b''.join(pack('<4f5I2fI', *r) for r in chunks)
    for tag, stride, col, bit in ((b'ROOM', 84, 80, 0), (b'HOLD', 48, 40, 1 << 31)):
        if tag not in sec:
            continue
        table = bytearray(sec[tag])
        for i in range(col, len(table), stride):
            ref, = unpack_from('<I', table, i)
            if bit+at <= ref < bit+len(things)//32:
                table[i:i+4] = pack('<I', ref+1)
        sec[tag] = table
    if (src/'finds.json').exists():
        records = json.loads((src/'finds.json').read_text(encoding='utf-8'))
        for record in records:
            if record['thing'] >= at:
                record['thing'] += 1
        (dst/'finds.json').write_text(json.dumps(records, indent=2)+'\n', encoding='utf-8', newline='\n')
    print('dock canteen', x/1024, z/1024, 'quay', edge[:2])


def moved_places(book_city, places, src, dst):
    # A furniture pass can move seats and phone boxes without changing their
    # identities. Reissue the place mark only with the original directory
    # for comparison. Leave the runtime's foreign-city check intact.
    with (book_city/'city.trc').open('rb') as f:
        if f.read(8) != b'TRCITY01':
            raise ValueError('Not a city')
        count = unpack('<6I', f.read(24))[0]
        at, size = next((a, n) for t, _, a, n in iter_unpack('<4sIQQ', f.read(24*count)) if t == b'WPLC')
        f.seek(at)
        original = f.read(size)

    def booked(raw):
        rows = list(iter_unpack('<ffffHHHhBBH', raw))
        while rows and rows[-1][-1] & 0xf000 == 0xa000:
            rows.pop()
        return rows

    def mark(rows):
        # Same fields and integer conversion as folk.dat.mark.
        h = 2166136261
        for p in rows:
            for v in (int(p[0]), int(p[1]), p[8]):
                h = (h ^ (v & 0xffffffff))*16777619 & 0xffffffff
        return h

    before, after = booked(original), booked(places)
    if len(before) != len(after):
        raise ValueError('Different diary place counts')
    old_rows = set(before)
    # Cafe tables, benches, phone boxes, post boxes and news stands.
    movable = {4: 12, 10: 2, 15: 4, 16: 2, 17: 4}
    for a, b in zip(before, after):
        if a == b:
            continue
        # Preserve capacity, walk, room, kind, district and flags.
        if (a[5:] != b[5:] or b in old_rows or a[8] not in movable or
                not hypot(a[0]-b[0], a[1]-b[1]) <= movable[a[8]]*434):
            raise ValueError('Diary place changed identity or moved too far')
    data = (src/'citizens.dat').read_bytes()
    magic, version, old = unpack_from('<4sII', data)
    new = mark(after)
    if magic != b'KMC6' or version != 6 or old not in (mark(before), new):
        raise ValueError('Unrelated citizens.dat')
    if old != new:
        tmp = dst/'citizens.dat.tmp'
        tmp.write_bytes(data[:8]+pack('<I', new)+data[12:])
        tmp.replace(dst/'citizens.dat')
        print('relocated diary places', sum(a[:2] != b[:2] for a, b in zip(before, after)))


def main(src, dst, book_city=None):
    old, new = src/'city.trc', dst/'city.trc'
    if old.resolve() == new.resolve() or (new.exists() and old.samefile(new)):
        raise ValueError('Use a separate output folder')
    with old.open('rb') as f:
        edits = list(passages(f))
    print('viaduct caps cleared', len(edits))
    dst.mkdir(parents=True, exist_ok=True)
    head, order, sec = addcar.load(old)
    if book_city is not None:
        moved_places(book_city, sec[b'WPLC'], src, dst)
    caps = bytearray(sec[b'CLMB'])
    for at, low in edits:
        caps[at:at+4] = pack('<f', low)
    sec[b'CLMB'] = bytes(caps)
    fit(head, sec, src, dst)
    addcar.save(str(new), head, order, sec)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
