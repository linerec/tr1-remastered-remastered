"""The church congregation and quiet walks around the home. No new object slots."""
import math

import church
import town

S = 1024
# id, object, row x, z, idle relative to the object's first animation.
# Repeated models occupy diagonally opposite box pews, never neighbouring pews.
SEATED = [
    ('parish_couple_a', 7, 117.22, 81.28, 32),
    ('parish_couple_b', 20, 117.22, 81.72, 10),
    ('parish_reader', 25, 118.22, 81.55, 26),
    ('parish_farmer', 148, 120.22, 81.30, 32),
    ('parish_elder', 76, 121.22, 81.62, 5),
    ('parish_neighbour', 148, 117.22, 83.55, 33),
    ('parish_walker', 76, 118.22, 83.55, 4),
    ('parish_friend', 20, 120.22, 83.28, 9),
    ('parish_prayer', 25, 120.22, 83.73, 29),
    ('parish_regular', 7, 121.22, 83.30, 37),
]
# Native start, constant-speed loop, stop, final idle, root units per tick.
WALK_ANIMS = {7: (5, 0, 2, 6, 22), 25: (16, 17, 19, 0, 25), 148: (5, 0, 2, 6, 22)}
# id, object, initial floor, waypoints (x, z, wait, facing). Backtracking avoids a diagonal homeward leg.
WALKERS = [
    ('villager', 7, 2560, [(24.0, 44.6, 4, 90), (24.0, 49.0, 6, 270)]),
    ('market_walker', 148, 2560, [(19.4, 38.5, 3, 270), (19.4, 42.0, 5, 270)]),
    ('lane_walker', 25, 2560, [(23.0, 26.5, 5, 90), (23.0, 31.5, 3, 270)]),
    ('gardener', 148, 2560, [(74.5, 38.5, 6, 270), (81.5, 38.5, 5, 90)]),
    ('sexton', 25, -2304, [(114.5, 78.5, 6, 0), (119.5, 78.5, 4, 0)]),
    ('coast_walker', 7, -1665, [(134.5, 83.6, 5, 90), (139.5, 83.6, 8, 90)]),
]
VICAR = ('vicar', 76, 123.62, 81.50, 7)


def floor_at(L, x, z, y, rooms=None, tolerance=300):
    """The saved sectors and TR1 floor tilts; choose the walkable floor nearest y."""
    from build_home import fd_parse
    x, z = int(x), int(z)
    candidates = []
    for ri in range(len(L.rooms)) if rooms is None else rooms:
        r = L.rooms[ri]
        ix, iz = x // S - r.x // S, z // S - r.z // S
        if not (0 <= ix < r.nx and 0 <= iz < r.nz) or r.flags & 1:
            continue
        sec = r.sectors[ix * r.nz + iz]
        if sec[3] == -127 or sec[5] == -127 or sec[2] != 255:
            continue
        h = sec[3] * 256
        portal = False
        for w, data in fd_parse(L.floordata, sec[0]):
            if w & 31 == 1:
                portal = True
            if w & 31 == 2:
                tx, tz = data[0] & 255, data[0] >> 8
                tx, tz = tx if tx < 128 else tx - 256, tz if tz < 128 else tz - 256
                fx, fz = x & 1023, z & 1023
                h += -(fx * tx >> 2) if tx < 0 else (1023 - fx) * tx >> 2
                h += -(fz * tz >> 2) if tz < 0 else (1023 - fz) * tz >> 2
        if portal or h - sec[5] * 256 < 850:
            continue
        candidates.append((abs(h - y), ri, h))
    assert candidates, ('no walkable floor', x / S, z / S, y)
    _, ri, h = min(candidates)
    assert abs(h - y) <= tolerance, ('floor step', x / S, z / S, y, h, ri)
    return ri, h


def furniture():
    """Conservative footprints, including the town's HD-only furniture."""
    out = []
    def box(name, x, z, hx, hz):
        out.append((name, x - hx, z - hz, x + hx, z + hz))
    for x, z in town.LAMPS:
        box('lamp', x, z, .18, .18)
    for x, z, _ in town.STALLS:
        box('stall', x, z, .65, .56)
    for x, z, angle in town.BENCHES:
        hx, hz = ((.20, .56) if angle in (90, 270) else (.56, .20))
        box('bench', x, z, hx, hz)
    box('monument', town.MONUMENT[0] + .5, town.MONUMENT[1] + .5, .56, .56)
    box('phone', *town.PHONE, .31, .31)
    box('postbox', *town.POSTBOX, .20, .20)
    for name, _, x, z, _ in town.TOWNSFOLK:
        box(name, x, z, .32, .32)
    return out


def check_routes(L, say=print):
    results = []
    static = {s[0]: s for s in L.staticmeshes}
    for name, oid, initial_y, route in WALKERS:
        for _, standing_oid, sx, sz, _ in town.TOWNSFOLK:
            if standing_oid != oid:
                continue
            for a, b in zip(route, route[1:]):
                dx, dz = b[0] - a[0], b[1] - a[1]
                t = max(0, min(1, ((sx-a[0])*dx+(sz-a[1])*dz)/(dx*dx+dz*dz)))
                distance = math.hypot(a[0]+t*dx-sx, a[1]+t*dz-sz)
                assert distance >= 12, (name, 'matching townsperson', standing_oid, distance)
        y, cells, count, stepmax = initial_y, set(), 0, 0
        last_room, heights = None, []
        # Check the reverse traversal too, including every endpoint's turning clearance.
        points = route + route[-2::-1]
        for a, b in zip(points, points[1:]):
            n = math.ceil(math.hypot(b[0] - a[0], b[1] - a[1]) * S / 64)
            for k in range(n + 1):
                t = k / max(n, 1)
                x, z = (a[0] + (b[0] - a[0]) * t) * S, (a[1] + (b[1] - a[1]) * t) * S
                ri, h = floor_at(L, x, z, y)
                if last_room is not None and last_room != ri:
                    assert any(p['room'] == ri for p in L.rooms[last_room].portals), (name, 'missing portal', last_room, ri)
                last_room = ri
                stepmax = max(stepmax, abs(h - y)); y = h
                heights.append(h)
                cells.add((ri, int(x) // S, int(z) // S)); count += 1
                # A .30-block radius, sampled around the full body, stays on the same floor.
                for angle in range(0, 360, 45):
                    dx, dz = .30 * S * math.cos(math.radians(angle)), .30 * S * math.sin(math.radians(angle))
                    _, edge = floor_at(L, x + dx, z + dz, h)
                    assert abs(edge - h) <= 160, (name, 'edge of route', x / S, z / S)
                for what, x0, z0, x1, z1 in furniture():
                    assert not (x0 - .30 < x / S < x1 + .30 and z0 - .30 < z / S < z1 + .30), (name, what)
                for st in L.rooms[ri].statics:
                    sm = static[st[-1]]
                    # Transform into the static's collision box, including Lara-sized clearance.
                    if not any(sm[8:14]):
                        continue
                    ang = st[3] * math.tau / 65536
                    dx, dz = x - st[0], z - st[2]
                    xx, zz = math.cos(ang) * dx - math.sin(ang) * dz, math.sin(ang) * dx + math.cos(ang) * dz
                    xmin, xmax, ymin, ymax, zmin, zmax = sm[8:14]
                    assert not (xmin - 307 < xx < xmax + 307 and zmin - 307 < zz < zmax + 307 and
                                st[1] + ymin < h and st[1] + ymax > h - 850), (name, 'static', st)
        result = dict(id=name, samples=count, sectors=len(cells), rooms=sorted({c[0] for c in cells}),
                      max_step=stepmax, floor_range=(min(heights), max(heights)))
        results.append(result)
        say('people: route', result)
    return results


def place(E, B):
    nave = B.rooms['NV'].index
    for name, oid, x, z, idle in SEATED:
        i = E.item(oid, nave, x * S, church.F0, z * S, 0x4000)
        E.say(f'people: {name} item {i}, object {oid}, room {nave}, ({x}, {z}), idle {idle}')
    name, oid, x, z, idle = VICAR
    E.item(oid, nave, x * S, church.F0, z * S, -0x4000)
    for name, oid, y, route in WALKERS:
        x, z = route[0][:2]
        ri, h = floor_at(E.A, x * S, z * S, y)
        E.item(oid, ri, x * S, h, z * S, 0)
    return check_routes(E.A, E.say)
