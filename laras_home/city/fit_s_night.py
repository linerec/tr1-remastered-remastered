"""run.py fit_s_night OLD_FOLDER NEW_FOLDER. Night-role data refit for Kingsmere.

Looks up every prop and lamp by kind and place (never by row numbers), keeps all
existing LAMP indices in place so SHIP / room / film references stay valid, and
appends new lamps at the end. Safe to run repeatedly (idempotent).
"""
import math
import os
from pathlib import Path
import struct
import sys

import numpy as np

MESH = np.dtype([
    ('c', '<3f4'), ('r', '<f4'), ('scale', '<f4'), ('base', '<u4'),
    ('first', '<3u4'), ('count', '<3u4'), ('edge', '<3f4'), ('flags', '<u4'),
])
VERTEX = np.dtype([('p', '<3i2'), ('mat', '<u2'), ('n', '4i1'), ('uv', '<2u2')])
THING = np.dtype([
    ('p', '<3f4'), ('yaw', '<u2'), ('scale', '<u2'),
    ('mesh', '<u4'), ('tint', '<u4'), ('seed', '<u4'), ('far', '<f4'),
])
LAMP = np.dtype([
    ('x', '<f4'), ('y', '<f4'), ('z', '<f4'), ('reach', '<f4'),
    ('r', '<f4'), ('g', '<f4'), ('b', '<f4'), ('power', '<f4'),
])


def load_trc(path):
    raw = open(path, 'rb').read()
    if raw[:8] != b'TRCITY01':
        raise SystemExit('not a city')
    head = list(struct.unpack_from('<6I', raw, 8))
    order, sec = [], {}
    for i in range(head[0]):
        tag, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32 + 24 * i)
        order.append((tag, stride))
        sec[tag] = raw[at:at + size]
    return head, order, sec


def save_trc(path, head, order, sec):
    head[0] = len(order)
    pos, table, body = 32 + 24 * len(order), b'', []
    for tag, stride in order:
        pos = (pos + 15) & ~15
        table += struct.pack('<4sIQQ', tag, stride, pos, len(sec[tag]))
        body.append((pos, sec[tag]))
        pos += len(sec[tag])
    new = path + '.new'
    with open(new, 'wb') as f:
        f.write(struct.pack('<8s6I', b'TRCITY01', *head) + table)
        for p, data in body:
            f.write(b'\0' * (p - f.tell()))
            f.write(data)
    os.replace(new, path)


def ground_fn(sec, size):
    h = np.frombuffer(sec[b'HGHT'], '<i2').reshape(size * 2 + 1, size * 2 + 1)
    road = np.frombuffer(sec[b'SURF'], '<u1').reshape(size * 4, size * 4)

    def at(x, z):
        i = max(0, min(size * 2 - 1, int(x // 512)))
        j = max(0, min(size * 2 - 1, int(z // 512)))
        u = max(0.0, min(1.0, x / 512.0 - i))
        v = max(0.0, min(1.0, z / 512.0 - j))
        y = ((1.0 - u) * h[i, j] + u * h[i + 1, j]) * (1.0 - v) + (
            (1.0 - u) * h[i, j + 1] + u * h[i + 1, j + 1]
        ) * v
        si = max(0, min(size * 4 - 1, int(x // 256)))
        sj = max(0, min(size * 4 - 1, int(z // 256)))
        return float(y - (48.0 if (road[si, sj] & 8) else 0.0))

    return at, road


def head_offsets(mesh, verts, index, prop_idx, first_prop):
    """Find local lantern head centre(s) from material 44 (emissive) vertices of a lamp prop."""
    m = mesh[first_prop + prop_idx]
    idx = index[int(m['first'][0]):int(m['first'][0]) + int(m['count'][0])]
    vs = verts[int(m['base']) + idx]
    em = vs[vs['mat'] == 44]
    pts = em['p'].astype(float) * float(m['scale'])
    if len(pts) == 0:
        return []
    if pts[:, 2].min() < -300.0 and pts[:, 2].max() > 300.0:
        neg = pts[pts[:, 2] < 0.0]
        pos = pts[pts[:, 2] > 0.0]
        return [
            (float(neg[:, 0].mean()), float(neg[:, 1].mean()), float(neg[:, 2].mean())),
            (float(pos[:, 0].mean()), float(pos[:, 1].mean()), float(pos[:, 2].mean())),
        ]
    return [(float(pts[:, 0].mean()), float(pts[:, 1].mean()), float(pts[:, 2].mean()))]


def world_of(t, local_xyz):
    a = int(t['yaw']) * math.tau / 65536.0
    s = float(t['scale']) / 4096.0
    gx, gy, gz = local_xyz[0] * s, local_xyz[1] * s, local_xyz[2] * s
    ca, sa = math.cos(a), math.sin(a)
    return (
        float(t['p'][0]) + ca * gx + sa * gz,
        float(t['p'][1]) + gy,
        float(t['p'][2]) + sa * gx - ca * gz,
    )


def has_lamp_near(lamps_list, x, y, z, tol_xz=320.0, tol_y=450.0):
    for l in lamps_list:
        if math.hypot(float(l['x']) - x, float(l['z']) - z) < tol_xz and abs(float(l['y']) - y) < tol_y:
            return True
    return False


def refit(old, new):
    old, new = Path(old), Path(new)
    if old.resolve() == new.resolve():
        raise ValueError('two distinct folders required')
    head, order, sec = load_trc(old / 'city.trc')
    new.mkdir(exist_ok=True, parents=True)

    size = head[1]
    first_prop = head[3]
    names = sec[b'PNAM'].decode().split('\0')[:-1]
    mesh = np.frombuffer(sec[b'MESH'], MESH)
    verts = np.frombuffer(sec[b'VERT'], VERTEX).copy()
    index = np.frombuffer(sec[b'INDX'], '<u4')
    thng = np.frombuffer(sec[b'THNG'], THING)
    lamps = np.frombuffer(sec[b'LAMP'], LAMP).copy()
    ground, surf = ground_fn(sec, size)

    ship_lo, ship_hi = -1, -1
    if b'SHIP' in sec:
        ship = struct.unpack_from('<10I', sec[b'SHIP'], 0)
        ship_lo, ship_hi = int(ship[3]), int(ship[3] + ship[4])

    def is_ship(i):
        return ship_lo <= i < ship_hi

    # 1. Align all lamp_tall and lamp_double LAMP coordinates to physical lantern heads
    #    and append the missing second head for every lamp_double.
    fixed_tall = 0
    fixed_double = 0
    added_double = 0
    appended = []

    tall_idx = names.index('lamp_tall') if 'lamp_tall' in names else -1
    dbl_idx = names.index('lamp_double') if 'lamp_double' in names else -1
    tall_off = head_offsets(mesh, verts, index, tall_idx, first_prop) if tall_idx >= 0 else []
    dbl_off = head_offsets(mesh, verts, index, dbl_idx, first_prop) if dbl_idx >= 0 else []

    # Build quick lookup of existing non-ship positive lamps
    used_lamp = np.zeros(len(lamps), dtype=bool)
    for t in thng:
        mi = (int(t['mesh']) & 0xFFFF) - first_prop
        if mi != tall_idx and mi != dbl_idx:
            continue
        px, py, pz = float(t['p'][0]), float(t['p'][1]), float(t['p'][2])
        # Find nearest existing positive sodium lamp within 2000u of pole
        best_i, best_d = -1, 2100.0
        for i in range(len(lamps)):
            if used_lamp[i] or is_ship(i) or lamps[i]['power'] <= 0.0:
                continue
            d = math.hypot(float(lamps[i]['x']) - px, float(lamps[i]['z']) - pz)
            if d < best_d and abs(float(lamps[i]['y']) - (py + 3900.0)) < 900.0:
                best_d, best_i = d, i
        if best_i < 0:
            continue
        if mi == tall_idx and tall_off:
            hx, hy, hz = world_of(t, tall_off[0])
            if math.hypot(float(lamps[best_i]['x']) - hx, float(lamps[best_i]['z']) - hz) > 5.0 or abs(float(lamps[best_i]['y']) - hy) > 5.0:
                lamps[best_i]['x'], lamps[best_i]['y'], lamps[best_i]['z'] = hx, hy, hz
                fixed_tall += 1
            used_lamp[best_i] = True
        elif mi == dbl_idx and len(dbl_off) == 2:
            h0 = world_of(t, dbl_off[0])
            h1 = world_of(t, dbl_off[1])
            # Match existing lamp to closer head, and ensure second head exists
            d0 = math.hypot(float(lamps[best_i]['x']) - h0[0], float(lamps[best_i]['z']) - h0[2])
            d1 = math.hypot(float(lamps[best_i]['x']) - h1[0], float(lamps[best_i]['z']) - h1[2])
            first_h, second_h = (h0, h1) if d0 <= d1 else (h1, h0)
            if math.hypot(float(lamps[best_i]['x']) - first_h[0], float(lamps[best_i]['z']) - first_h[2]) > 5.0 or abs(float(lamps[best_i]['y']) - first_h[1]) > 5.0:
                lamps[best_i]['x'], lamps[best_i]['y'], lamps[best_i]['z'] = first_h
                # Split power slightly so two heads sum cleanly without blowing out Ringway
                lamps[best_i]['power'] = min(float(lamps[best_i]['power']), 1.35)
                fixed_double += 1
            used_lamp[best_i] = True
            # Check if second head already exists (idempotency)
            if not has_lamp_near(lamps, *second_h, tol_xz=350.0, tol_y=450.0) and not has_lamp_near(appended, *second_h, tol_xz=350.0, tol_y=450.0):
                row = lamps[best_i].copy()
                row['x'], row['y'], row['z'] = second_h
                row['power'] = min(float(lamps[best_i]['power']), 1.35)
                appended.append(row)
                added_double += 1

    # 2. Fix underground lamps, in-wall floodlights, and landmark overexposure by place
    fixed_underground = 0
    fixed_inwall = 0
    tuned_landmarks = 0

    for i in range(len(lamps)):
        if is_ship(i):
            continue
        x, y, z = float(lamps[i]['x']), float(lamps[i]['y']), float(lamps[i]['z'])
        u, v = x / 1024.0, z / 1024.0
        gy = ground(x, z)
        pwr = float(lamps[i]['power'])
        si = max(0, min(size * 4 - 1, int(x // 256)))
        sj = max(0, min(size * 4 - 1, int(z // 256)))

        # Underground non-ship lamps (e.g. Minster flood at y=1925 < g=2155; seafront lamp at y=-954)
        if y < gy - 50.0:
            lamps[i]['y'] = gy + (380.0 if pwr < 0.0 else 1450.0)
            y = float(lamps[i]['y'])
            fixed_underground += 1

        # Minster floodlight inside neighbouring building footprint (SURF & 16): nudge toward Minster centre (170, 276)
        if pwr < 0.0 and 145.0 <= u <= 198.0 and 258.0 <= v <= 296.0:
            if surf[si, sj] & 16:
                cx, cz = 170.0 * 1024.0, 276.0 * 1024.0
                dx, dz = cx - x, cz - z
                dl = max(1.0, math.hypot(dx, dz))
                for step in range(1, 16):
                    nx, nz = x + dx / dl * (step * 300.0), z + dz / dl * (step * 300.0)
                    nsi = max(0, min(size * 4 - 1, int(nx // 256)))
                    nsj = max(0, min(size * 4 - 1, int(nz // 256)))
                    if not (surf[nsi, nsj] & 16):
                        lamps[i]['x'], lamps[i]['z'] = nx, nz
                        lamps[i]['y'] = max(y, ground(nx, nz) + 380.0)
                        fixed_inwall += 1
                        break
            # Warm sculpted Minster uplighting (visitor #68)
            lamps[i]['power'] = max(pwr, -0.34)
            tuned_landmarks += 1

        # Grand Hotel floodlights (330..346, 100..126): move out from directly under canopy & warm up (visitor #70)
        elif pwr < 0.0 and 330.0 <= u <= 346.0 and 100.0 <= v <= 126.0:
            lamps[i]['y'] = max(y, 2650.0)   # above canopy cornice, illuminating upper facade cleanly
            lamps[i]['r'], lamps[i]['g'], lamps[i]['b'] = 1.0, 0.84, 0.58
            lamps[i]['power'] = max(pwr, -0.28)
            tuned_landmarks += 1

        # City Hall floodlights (255..295, 255..285): warmer architectural limestone wash
        elif pwr < 0.0 and 255.0 <= u <= 295.0 and 255.0 <= v <= 285.0:
            lamps[i]['r'], lamps[i]['g'], lamps[i]['b'] = 1.0, 0.88, 0.68
            lamps[i]['power'] = max(pwr, -0.24)
            tuned_landmarks += 1

        # Pier Pavilion floodlights & bright pier deck lamps (400..445, 65..100) (visitor #71)
        elif 400.0 <= u <= 445.0 and 65.0 <= v <= 100.0:
            if pwr < 0.0:
                lamps[i]['r'], lamps[i]['g'], lamps[i]['b'] = 0.78, 0.96, 0.84
                lamps[i]['power'] = max(pwr, -0.20)
                tuned_landmarks += 1
            elif pwr > 0.85:
                lamps[i]['r'], lamps[i]['g'], lamps[i]['b'] = 1.0, 0.78, 0.44
                lamps[i]['power'] = 0.52
                lamps[i]['reach'] = min(float(lamps[i]['reach']), 8200.0)
                tuned_landmarks += 1

    # 3. Add harbour-mouth quay lamps, breakwater lamps, port/starboard nav beacons,
    #    Station forecourt signboard uplight, and Police Station inscription wash (visitor #72, #73, #104, words #28)
    extras = [
        # Kingsmere Central Station forecourt signboard & entrance uplights
        (258.4 * 1024.0, ground(258.4 * 1024.0, 399.8 * 1024.0) + 1250.0, 399.8 * 1024.0, 5200.0, 1.0, 0.88, 0.66, 1.05),
        (262.0 * 1024.0, ground(262.0 * 1024.0, 400.5 * 1024.0) + 1350.0, 400.5 * 1024.0, 5500.0, 1.0, 0.88, 0.66, 1.05),
        # Kingsmere City Police carved inscription & recruiting notice wash light (words #28)
        (256.8 * 1024.0, ground(256.8 * 1024.0, 312.8 * 1024.0) + 2350.0, 312.8 * 1024.0, 5200.0, 1.0, 0.90, 0.74, 1.15),
        # Old Dock harbour-mouth quay heritage lamps every ~15-20m (visitor #104: 306..333, 236..244)
        (306.0 * 1024.0, max(ground(306.0 * 1024.0, 236.5 * 1024.0), 0.0) + 1750.0, 236.5 * 1024.0, 9500.0, 1.0, 0.72, 0.36, 1.25),
        (313.5 * 1024.0, max(ground(313.5 * 1024.0, 238.5 * 1024.0), 0.0) + 1750.0, 238.5 * 1024.0, 9500.0, 1.0, 0.72, 0.36, 1.25),
        (320.5 * 1024.0, max(ground(320.5 * 1024.0, 240.5 * 1024.0), 0.0) + 1750.0, 240.5 * 1024.0, 9500.0, 1.0, 0.72, 0.36, 1.25),
        (327.0 * 1024.0, max(ground(327.0 * 1024.0, 242.5 * 1024.0), 0.0) + 1750.0, 242.5 * 1024.0, 9500.0, 1.0, 0.72, 0.36, 1.25),
        (333.5 * 1024.0, max(ground(333.5 * 1024.0, 241.5 * 1024.0), 0.0) + 1750.0, 241.5 * 1024.0, 9500.0, 0.12, 1.0, 0.42, 1.35),
        # Breakwater curved stone mole warm lamps (PLAT 123..138, y=0)
        (358.1 * 1024.0, 1750.0, 151.3 * 1024.0, 9500.0, 1.0, 0.72, 0.36, 1.25),
        (371.0 * 1024.0, 1750.0, 153.5 * 1024.0, 9500.0, 1.0, 0.72, 0.36, 1.25),
        (383.1 * 1024.0, 1750.0, 158.7 * 1024.0, 9500.0, 1.0, 0.72, 0.36, 1.25),
        (394.4 * 1024.0, 1750.0, 167.0 * 1024.0, 9500.0, 1.0, 0.72, 0.36, 1.25),
        (402.5 * 1024.0, 1750.0, 176.2 * 1024.0, 9500.0, 1.0, 0.72, 0.36, 1.25),
        # Breakwater roundhead port-hand red navigation beacon (PLAT 140, y=0)
        (408.8 * 1024.0, 1950.0, 181.5 * 1024.0, 11000.0, 1.0, 0.14, 0.08, 1.45),
    ]
    added_extras = 0
    for ex, ey, ez, reach, r, g, b, pwr in extras:
        if not has_lamp_near(lamps, ex, ey, ez, tol_xz=400.0, tol_y=500.0) and not has_lamp_near(appended, ex, ey, ez, tol_xz=400.0, tol_y=500.0):
            row = np.zeros(1, dtype=LAMP)[0]
            row['x'], row['y'], row['z'], row['reach'] = ex, ey, ez, reach
            row['r'], row['g'], row['b'], row['power'] = r, g, b, pwr
            appended.append(row)
            added_extras += 1

    # 4. Phone box transom (m=44): set uv.x=5 (lens==5 gentle warm frosted glow, not blinding 2.2 white)
    fixed_phone = 0
    u5 = int(round((5.0 + 8.0) * 65535.0 / 16.0))
    for pidx, pname in enumerate(names):
        if pname != 'phone_box' and not pname.startswith('high_phone.'):
            continue
        pm = mesh[first_prop + pidx]
        for lod in range(3):
            if int(pm['count'][lod]) == 0:
                continue
            p_idx = index[int(pm['first'][lod]):int(pm['first'][lod]) + int(pm['count'][lod])]
            for vi in np.unique(p_idx):
                v_abs = int(pm['base']) + int(vi)
                if verts[v_abs]['mat'] == 44 and verts[v_abs]['uv'][0] != u5:
                    verts[v_abs]['uv'][0] = u5
                    fixed_phone += 1

    if appended:
        lamps = np.concatenate((lamps, np.array(appended, dtype=LAMP)))

    sec[b'LAMP'] = lamps.tobytes()
    sec[b'VERT'] = verts.tobytes()
    save_trc(str(new / 'city.trc'), head, order, sec)

    finds = old / 'finds.json'
    if finds.exists():
        (new / 'finds.json').write_bytes(finds.read_bytes())

    print(
        f'fit_s_night: fixed_tall={fixed_tall} fixed_double={fixed_double} added_double={added_double} '
        f'fixed_underground={fixed_underground} fixed_inwall={fixed_inwall} '
        f'tuned_landmarks={tuned_landmarks} added_extras={added_extras} fixed_phone_verts={fixed_phone} '
        f'total_lamps={len(lamps)}'
    )


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit('usage: run.py fit_s_night OLD_FOLDER NEW_FOLDER')
    refit(sys.argv[1], sys.argv[2])
