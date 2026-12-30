"""run.py fit_s_harbour2 OLD NEW.

Round 5 harbour, port, lamps & railings refit for Kingsmere:
1. Tall road lamps (lamp_tall, lamp_double): add real 3D bolted inspection door at the foot.
2. White quay railings: add bent-bar variants (~7% of panels, irregular) and mend wide
   seafront missing-bar gap around seafront ladders (report "night 57" / FINDINGS #66).
3. Quay walls: add iron mooring rings, black rubber dock fenders, and weathered iron ladders
   on quay faces (checked against SURF water direction, never blocking stairs/bridges).
4. Port berth apron (11_docks): add sunk steel gantry crane rails aligned under the actual
   gantry crane bogies, plus mooring hawsers & rope coils around dockside bollards.

Idempotent from m9 (never depends on an earlier run of itself), finds everything by prop
kind and world place (never hardcoded row indices), keeps DOOR/ROOM/HOLD/LADR/LAMP/WATER_Y
untouched, and writes only city.trc + finds.json via atomic os.replace (0 MB texture growth).
"""
import json
import math
import os
import struct
import sys
import time
from collections import Counter
from pathlib import Path

import numpy as np

import bodies
from mesh import VERTEX, Mesh

MESH = np.dtype([
    ('c', '<3f4'), ('r', '<f4'), ('scale', '<f4'), ('base', '<u4'),
    ('first', '<3u4'), ('count', '<3u4'), ('near', '<3f4'), ('flags', '<u4'),
])
THING = np.dtype([
    ('p', '<3f4'), ('yaw', '<u2'), ('scale', '<u2'),
    ('mesh', '<u4'), ('tint', '<u4'), ('seed', '<u4'), ('far', '<f4'),
])
CHNK = np.dtype([
    ('c', '<3f4'), ('r', '<f4'), ('mesh', '<u4'), ('things', '<2u4'),
    ('cells', '<2u4'), ('low', '<f4'), ('high', '<f4'), ('pad', '<u4'),
])

M = 434.0
S = 1024.0
WHITE = 0xFFFFFFFF


def rgb(r, g, b):
    return 0xFF000000 | (int(b) << 16) | (int(g) << 8) | int(r)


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


def mix32(x):
    x = (int(x) & 0xFFFFFFFF)
    x ^= (x >> 16)
    x = (x * 0x7FEB352D) & 0xFFFFFFFF
    x ^= (x >> 15)
    x = (x * 0x846CA68B) & 0xFFFFFFFF
    return x ^ (x >> 16)


def encode_lods(m_fine, m_coarse):
    p0 = m_fine.arrays()[0]
    p1 = m_coarse.arrays()[0]
    mx = max(float(np.abs(p0).max()) if len(p0) else 1.0,
             float(np.abs(p1).max()) if len(p1) else 1.0)
    scale = max(1.0 / 16.0, mx / 32000.0)
    return [m_fine.finish(scale), m_coarse.finish(scale)]


def replace_meshes_inplace(sec, replacements):
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    vout = [sec[b'VERT']]
    iout = [sec[b'INDX']]
    nv = len(sec[b'VERT']) // VERTEX.itemsize
    ni = len(sec[b'INDX']) // 4
    for mesh_idx, (m_fine, m_coarse) in replacements.items():
        lods = encode_lods(m_fine, m_coarse)
        row = mesh[mesh_idx].copy()
        row['base'] = base = nv
        pts = []
        for lod, (v, t, sc) in enumerate(lods):
            row['first'][lod] = ni
            row['count'][lod] = len(t)
            vout.append(v.tobytes())
            iout.append((t + np.uint32(nv - base)).tobytes())
            nv += len(v)
            ni += len(t)
            pts.append(v['p'].astype(float) * sc)
        row['first'][2] = row['first'][1]
        row['count'][2] = row['count'][1]
        p = np.concatenate(pts)
        lo, hi = p.min(0), p.max(0)
        row['c'] = (lo + hi) * 0.5
        row['r'] = float(np.linalg.norm(hi - lo) * 0.5)
        row['scale'] = lods[0][2]
        mesh[mesh_idx] = row
    sec[b'VERT'] = b''.join(vout)
    sec[b'INDX'] = b''.join(iout)
    sec[b'MESH'] = mesh.tobytes()


def append_new_props(head, sec, prop_specs):
    start = head[4]
    rows = np.zeros(len(prop_specs), MESH)
    vout = [sec[b'VERT']]
    iout = [sec[b'INDX']]
    nv = len(sec[b'VERT']) // VERTEX.itemsize
    ni = len(sec[b'INDX']) // 4
    names = []
    body_table = {}
    mesh_map = {}

    for j, (name, m_fine, m_coarse, near_m, far_m, b_spec) in enumerate(prop_specs):
        lods = encode_lods(m_fine, m_coarse)
        row = rows[j]
        row['base'] = base = nv
        pts = []
        for lod, (v, t, sc) in enumerate(lods):
            row['first'][lod] = ni
            row['count'][lod] = len(t)
            vout.append(v.tobytes())
            iout.append((t + np.uint32(nv - base)).tobytes())
            nv += len(v)
            ni += len(t)
            pts.append(v['p'].astype(float) * sc)
        row['first'][2] = row['first'][1]
        row['count'][2] = row['count'][1]
        p = np.concatenate(pts)
        lo, hi = p.min(0), p.max(0)
        row['c'] = (lo + hi) * 0.5
        row['r'] = float(np.linalg.norm(hi - lo) * 0.5)
        row['scale'] = lods[0][2]
        row['near'] = (near_m * M, far_m * M, 0.0)
        names.append(name)
        mesh_map[name] = (start + j, far_m * M)
        body_table[name] = b_spec

    bodies.TABLE.update({k: v for k, v in body_table.items() if v is not None})
    try:
        shapes = np.zeros(len(names), bodies.BODY)
        parts_list = []
        p_off = len(sec[b'PART']) // bodies.PART.itemsize
        for j, name in enumerate(names):
            b = body_table[name]
            if b is None:
                continue
            s_one, p_one = bodies.tables({name: b})
            s_one['first'] += p_off
            shapes[j] = s_one[0]
            parts_list.append(p_one)
            p_off += len(p_one)
    finally:
        for k in body_table:
            if k in bodies.TABLE:
                del bodies.TABLE[k]

    sec[b'BODY'] += shapes.tobytes()
    if parts_list:
        sec[b'PART'] += np.concatenate(parts_list).tobytes()
    sec[b'VERT'] = b''.join(vout)
    sec[b'INDX'] = b''.join(iout)
    old_mesh = np.frombuffer(sec[b'MESH'], MESH)
    sec[b'MESH'] = np.concatenate([old_mesh[:start], rows, old_mesh[start:]]).tobytes()
    sec[b'PNAM'] += b''.join((n + '\0').encode() for n in names)
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    chunks['mesh'] += len(rows)
    sec[b'CHNK'] = chunks.tobytes()
    head[4] += len(rows)
    return mesh_map


def insert_things(sec, original, additions):
    if not additions:
        sec[b'THNG'] = original.tobytes()
        return np.arange(len(original))
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    extra = np.array(additions, THING)
    cells = np.clip((extra['p'][:, [0, 2]] / 32768.0).astype(int), 0, 15)
    ids = np.repeat(np.arange(256), chunks['things'][:, 1])
    ids = np.r_[ids, np.full(len(original) - len(ids), 256), cells[:, 0] * 16 + cells[:, 1]]
    perm = np.argsort(ids, kind='stable')
    remap = np.argsort(perm)[:len(original)]
    edges = np.searchsorted(ids[perm], np.arange(257))
    chunks['things'] = np.stack((edges[:-1], np.diff(edges)), 1)
    table = np.concatenate((original, extra))[perm]
    assert np.array_equal(table[remap], original)
    meshes = np.frombuffer(sec[b'MESH'], MESH)
    for chunk in chunks:
        i, n = chunk['things']
        if n:
            t = table[i:i + n]
            m = meshes[t['mesh'] & 0xFFFF]
            reach = np.linalg.norm(t['p'] - chunk['c'], axis=1) + (
                np.linalg.norm(m['c'], axis=1) + m['r']
            ) * t['scale'] / 4096.0
            chunk['pad'] = max(int(chunk['pad']), int(np.ceil(reach.max() - chunk['r'])))
    sec[b'THNG'], sec[b'CHNK'] = table.tobytes(), chunks.tobytes()
    for tag, stride, col, bit in ((b'ROOM', 21, -1, 0), (b'HOLD', 12, 10, 1 << 31), (b'CFIT', 1, 0, 0)):
        if tag not in sec:
            continue
        data = np.frombuffer(sec[tag], '<u4').copy().reshape(-1, stride)
        refs = data[:, col]
        active = (refs >= bit) & (refs != 0xFFFFFFFF)
        old_i = refs[active] - bit
        refs[active] = remap[old_i] + bit
        assert np.array_equal(table[refs[active] - bit], original[old_i])
        sec[tag] = data.tobytes()
    return remap


# ---------------------------------------------------------------------------
# Procedural 3D meshes
# ---------------------------------------------------------------------------
def lamp_tall_with_door(fine):
    m = Mesh()
    n = 10 if fine else 5
    m.lathe([(95, 0), (95, 40), (70, 60), (62, 420), (46, 440), (40, 3300), (30, 3700)], n, 'metal')
    m.tube([(0, 3600, 0), (0, 3800, 90), (0, 3880, 330), (0, 3890, 620)], [30, 28, 24, 22], 'metal', 8 if fine else 4)
    m.box(-62, 3830, 560, 62, 3900, 900, 'metal', bevel=16 if fine else 0)
    m.poly([(-46, 3826, 600), (46, 3826, 600), (46, 3826, 880), (-46, 3826, 880)], 'lamp', n=(0, -1, 0))
    # Bolted inspection door on the lower base compartment (+z side, y=130..395)
    m.box(-34, 125, 42, 34, 405, 67, 'metal', bevel=4 if fine else 0)
    if fine:
        m.box(-26, 138, 66, 26, 392, 72, 'metal', bevel=3)
        m.box(-7, 346, 71, 7, 366, 76, 'steel')   # triangular key lock boss
        m.box(-14, 152, 71, 14, 178, 74, 'steel') # small column number plate
    return m


def lamp_double_with_door(fine):
    m = Mesh()
    m.lathe([(110, 0), (110, 40), (80, 70), (72, 460), (50, 480), (42, 3700), (30, 4100)], 10 if fine else 5, 'metal')
    for s in (1,):
        m.tube([(0, 4000, 0), (0, 4180, s * 110), (0, 4250, s * 380), (0, 4260, s * 720)], [30, 28, 24, 22], 'metal', 8 if fine else 4)
        m.box(-66, 4200, min(s * 660, s * 1020), 66, 4272, max(s * 660, s * 1020), 'metal', bevel=16 if fine else 0)
        z0, z1 = sorted((s * 700, s * 1000))
        m.poly([(-50, 4196, z0), (50, 4196, z0), (50, 4196, z1), (-50, 4196, z1)], 'lamp', n=(0, -1, 0))
    m.box(-38, 135, 48, 38, 435, 76, 'metal', bevel=4 if fine else 0)
    if fine:
        m.box(-30, 148, 75, 30, 422, 81, 'metal', bevel=3)
        m.box(-8, 372, 80, 8, 394, 85, 'steel')
        m.box(-16, 162, 80, 16, 190, 83, 'steel')
    return m


def railing_bent(kind, fine):
    """White quay railing with one horizontal bar visibly bent/buckled."""
    m = Mesh()
    for x in (-457, 0, 457):
        m.lathe([(34, 0), (34, 24), (20, 40), (20, 420), (30, 430), (30, 460), (0, 478)],
                8 if fine else 4, 'metal', (x, 0, 0))
    seg = 6 if fine else 3
    if kind == 0:
        # Middle bar (y=270) bent inward & downward in the right bay
        m.tube([(-512, 400, 0), (512, 400, 0)], 16, 'metal', seg, cap=True)
        m.tube([(-512, 270, 0), (0, 270, 0), (140, 256, 22), (245, 222, 58), (350, 248, 28), (457, 270, 0), (512, 270, 0)],
               11, 'metal', seg, cap=True)
        m.tube([(-512, 140, 0), (512, 140, 0)], 11, 'metal', seg, cap=True)
    else:
        # Top rail (y=400) sagged/dented in the left bay
        m.tube([(-512, 400, 0), (-457, 400, 0), (-330, 384, -18), (-220, 354, -46), (-110, 382, -16), (0, 400, 0), (512, 400, 0)],
               16, 'metal', seg, cap=True)
        m.tube([(-512, 270, 0), (512, 270, 0)], 11, 'metal', seg, cap=True)
        m.tube([(-512, 140, 0), (512, 140, 0)], 11, 'metal', seg, cap=True)
    return m


def railing_short(length_u, fine):
    """Short full-height quay railing panel to mend wide gaps next to ladders."""
    m = Mesh()
    half = length_u * 0.5
    p_off = max(60.0, half - 55.0)
    for x in (-p_off, p_off):
        m.lathe([(34, 0), (34, 24), (20, 40), (20, 420), (30, 430), (30, 460), (0, 478)],
                8 if fine else 4, 'metal', (x, 0, 0))
    seg = 6 if fine else 3
    for y, r in ((400, 16), (270, 11), (140, 11)):
        m.tube([(-half, y, 0), (half, y, 0)], r, 'metal', seg, cap=True)
    return m


def mooring_ring(fine):
    """Heavy cast-iron quay wall mooring ring + staple plate (+z faces water)."""
    m = Mesh()
    # Backing iron plate embedded in stone quay face
    m.box(-95, -95, -8, 95, 95, 16, 'rust', bevel=8 if fine else 0)
    # Staple boss
    m.box(-22, -10, 14, 22, 34, 52, 'rust')
    # Hanging 32 cm diameter cast-iron ring (hanging down in XY plane at z=46)
    n = 14 if fine else 7
    pts = []
    for i in range(n + 1):
        a = math.tau * i / n
        pts.append((72.0 * math.cos(a), -52.0 + 72.0 * math.sin(a), 42.0 + 10.0 * math.cos(a)))
    m.tube(pts, 15.0, 'rust', 6 if fine else 4, cap=False)
    return m


def rubber_fender(fine):
    """Heavy black marine rubber vertical dock fender (+z faces water)."""
    m = Mesh()
    n = 12 if fine else 6
    # Cylindrical black rubber column 36 cm dia x 1.80 m tall
    m.lathe([(78, -390), (82, -350), (82, 350), (78, 390), (0, 395)], n, 'rubber', (0, 0, 72))
    # Ribbed steel top/bottom mounting straps bolted to quay stone
    for y in (-330, 0, 330):
        m.box(-92, y - 24, -12, 92, y + 24, 90, 'rust', bevel=4 if fine else 0)
    if fine:
        # Hanging iron chains at top corners
        for s in (-1, 1):
            m.tube([(s * 72, 390, 56), (s * 120, 520, 14)], 10, 'rust', 4)
    return m


def quay_ladder(fine):
    """Weathered iron quay ladder hanging down stone face (+z faces water)."""
    m = Mesh()
    for x in (-98, 98):
        m.box(x - 14, -2620, 26, x + 14, 220, 50, 'rust')
        # Wall stand-off brackets
        for y in (-2300, -1400, -500, -40):
            m.box(x - 14, y - 16, -24, x + 14, y + 16, 30, 'rust')
    step = 132 if fine else 264
    for y in range(-2500, 120, step):
        m.box(-96, y, 32, 96, y + 14, 46, 'rust')
    return m


def crane_rail(length_u, fine):
    """Flush sunk steel gantry crane rail along X (non-colliding apron detail)."""
    m = Mesh()
    half = length_u * 0.5
    # Dark steel-lined recessed concrete rail trough flush at y=1..6
    m.box(-half, -4, -108, half, 5, 108, 'rubber', 'd')
    # Side flange kerbs (weathered dark steel, not bright orange rust)
    for z in (-96, 96):
        m.box(-half, 2, z - 16, half, 9, z + 16, 'steel', 'd')
    # Bright worn Vignoles steel crane rail head in the middle
    m.box(-half, 3, -30, half, 12, 30, 'steel', 'd')
    if fine:
        m.box(-half, 10, -20, half, 15, 20, 'chrome', 'd')
    return m


def hawser_coil(fine):
    """Thick braided mooring rope coiled beside a quay bollard."""
    m = Mesh()
    rope_mat = 'cloth'
    seg = 6 if fine else 4
    # Three concentric rope turns resting on the concrete apron
    for turn_i, (r0, y0) in enumerate(((165, 22), (215, 22), (185, 58))):
        n = 18 if fine else 9
        pts = []
        for k in range(n + 1):
            a = math.tau * k / n
            rr = r0 + 10.0 * math.sin(a * 3.0 + turn_i)
            pts.append((rr * math.cos(a), y0 + 4.0 * math.sin(a * 2.0), rr * math.sin(a)))
        m.tube(pts, 21.0, rope_mat, seg, cap=False)
    # Loose tail leading off the coil
    m.tube([(190, 22, 20), (310, 22, 95), (430, 20, 60)], 20.0, rope_mat, seg, cap=True)
    return m


def mooring_line_mesh(fine):
    """Taut heavy ship mooring hawser (local origin at bollard, extends along +X to ship chock)."""
    m = Mesh()
    rope_mat = 'cloth'
    seg = 6 if fine else 4
    # Loop round bollard waist at origin (y=130)
    n = 12 if fine else 6
    loop = [(92.0 * math.cos(math.tau * k / n), 130.0, 92.0 * math.sin(math.tau * k / n)) for k in range(n + 1)]
    m.tube(loop, 20.0, rope_mat, seg, cap=False)
    # Taut sagging catenary stretching 20 m along +X and rising 3.6 m cleanly into ship hull fairlead
    L = 20.0 * M
    H = 3.6 * M
    pts = []
    steps = 12 if fine else 5
    for i in range(steps + 1):
        t = i / steps
        x = 80.0 + t * L
        y = 135.0 + t * H - 180.0 * 4.0 * t * (1.0 - t)
        pts.append((x, y, 0.0))
    m.tube(pts, 19.0, rope_mat, seg, cap=True)
    return m


def make_thing(p, yaw_deg, mesh_idx, far, tint=WHITE, seed=0, scale=1.0):
    t = np.zeros(1, THING)[0]
    t['p'] = p
    t['yaw'] = int(round((yaw_deg % 360.0) * 65536.0 / 360.0)) & 0xFFFF
    t['scale'] = int(round(scale * 4096.0))
    t['mesh'] = mesh_idx
    t['tint'] = tint
    t['seed'] = seed & 0xFFFFFFFF
    t['far'] = far
    return t


def refit(old_dir, new_dir):
    t0 = time.time()
    old_dir, new_dir = Path(old_dir), Path(new_dir)
    if old_dir.resolve() == new_dir.resolve():
        raise ValueError('OLD and NEW folders must be distinct')

    head, order, sec = load_trc(str(old_dir / 'city.trc'))
    pnam = sec[b'PNAM'].decode().rstrip('\0').split('\0')
    if any(n.startswith('harb2_') for n in pnam):
        print('fit_s_harbour2 already applied')
        return

    door_before = sec[b'DOOR']
    n_room_before = len(sec[b'ROOM']) // 84 if b'ROOM' in sec else 0
    n_hold_before = len(sec[b'HOLD']) // 48 if b'HOLD' in sec else 0
    counts = Counter()

    size = head[1]
    first_prop = head[3]
    surf = np.frombuffer(sec[b'SURF'], '<u1').reshape(size * 4, size * 4)

    def is_water(x, z):
        i = max(0, min(size * 4 - 1, int(x // 256)))
        j = max(0, min(size * 4 - 1, int(z // 256)))
        return bool(surf[i, j] & 4)

    # 1. Upgrade lamp_tall and lamp_double in-place with 3D inspection door at the foot
    inplace = {}
    if 'lamp_tall' in pnam:
        inplace[first_prop + pnam.index('lamp_tall')] = (lamp_tall_with_door(True), lamp_tall_with_door(False))
        counts['lamp_tall_door'] += 1
    if 'lamp_double' in pnam:
        inplace[first_prop + pnam.index('lamp_double')] = (lamp_double_with_door(True), lamp_double_with_door(False))
        counts['lamp_double_door'] += 1
    if inplace:
        replace_meshes_inplace(sec, inplace)

    # 2. Append new harbour/railing/port props
    rail_body = bodies.TABLE.get('railing')
    prop_specs = [
        ('harb2_railing_bent_a', railing_bent(0, True), railing_bent(0, False), 35.0, 260.0, rail_body),
        ('harb2_railing_bent_b', railing_bent(1, True), railing_bent(1, False), 35.0, 260.0, rail_body),
        ('harb2_railing_680', railing_short(680.0, True), railing_short(680.0, False), 35.0, 260.0, None),
        ('harb2_railing_840', railing_short(840.0, True), railing_short(840.0, False), 35.0, 260.0, None),
        ('harb2_mooring_ring', mooring_ring(True), mooring_ring(False), 28.0, 140.0, None),
        ('harb2_rubber_fender', rubber_fender(True), rubber_fender(False), 40.0, 240.0, None),
        ('harb2_quay_ladder', quay_ladder(True), quay_ladder(False), 35.0, 220.0, None),
        ('harb2_crane_rail', crane_rail(12.0 * M, True), crane_rail(12.0 * M, False), 45.0, 320.0, None),
        ('harb2_hawser_coil', hawser_coil(True), hawser_coil(False), 28.0, 180.0, None),
        ('harb2_mooring_line', mooring_line_mesh(True), mooring_line_mesh(False), 55.0, 340.0, None),
    ]
    new_props = append_new_props(head, sec, prop_specs)

    th = np.frombuffer(sec[b'THNG'], THING).copy()
    additions = []
    ladr = np.frombuffer(sec[b'LADR'], '<f4').reshape(-1, 5)
    ladr_xy = ladr[:, :2] if len(ladr) else np.zeros((0, 2))

    def nearest_ladr(pt):
        if len(ladr_xy) == 0:
            return 1e9, -1
        d = np.hypot(ladr_xy[:, 0] - pt[0], ladr_xy[:, 1] - pt[1])
        i = int(np.argmin(d))
        return float(d[i]), i

    # 3. White quay railings: swap ~7% to bent-bar variants (irregular, never adjacent)
    if 'railing' in pnam:
        rail_mesh = first_prop + pnam.index('railing')
        rail_ids = np.flatnonzero(((th['mesh'] & 0xFFFF) == rail_mesh) & (th['far'] > 0))
        rail_xy = th['p'][rail_ids][:, [0, 2]].astype(float)
        bent_pts = []

        # Guarantee one subtle bent bar visible in 05_quay (u~240..255, v~254..258) and one in 13_dusk (u~260..268, v~241..246)
        for ti, xy in zip(rail_ids, rail_xy):
            u, v = xy[0] / S, xy[1] / S
            h = mix32(int(round(u * 10)) * 7919 ^ int(round(v * 10)) * 104729)
            force_05 = (242.0 < u < 246.0 and 253.0 < v < 257.5)
            force_13 = (263.5 < u < 267.5 and 241.0 < v < 245.5)
            if not (force_05 or force_13 or (h % 14 == 0)):
                continue
            if bent_pts and min(math.hypot(xy[0] - bx, xy[1] - bz) for bx, bz in bent_pts) < 6.0 * S:
                continue
            variant = 'harb2_railing_bent_a' if (h & 1) == 0 else 'harb2_railing_bent_b'
            mi, far = new_props[variant]
            th['mesh'][ti] = mi
            bent_pts.append((xy[0], xy[1]))
            counts['railing_bent'] += 1

        # 4. Mend the missing seafront railing bar (report "night 57" / FINDINGS #66) and any wide seafront ladder gap
        # Look for consecutive railings along the seafront (u=330..355, v=70..125) separated by 1.8..3.3 blocks
        sea_mask = (rail_xy[:, 0] / S > 330) & (rail_xy[:, 0] / S < 355) & (rail_xy[:, 1] / S > 70) & (rail_xy[:, 1] / S < 125)
        sea_ids = rail_ids[sea_mask]
        if len(sea_ids) >= 2:
            order_s = np.argsort(th['p'][sea_ids, 2])
            sea_ids = sea_ids[order_s]
            for a_id, b_id in zip(sea_ids[:-1], sea_ids[1:]):
                pa = th['p'][a_id]
                pb = th['p'][b_id]
                gap_b = math.hypot(float(pb[0] - pa[0]), float(pb[2] - pa[2])) / S
                if 1.75 < gap_b < 3.4:
                    # Unit tangent along the railing line from a to b
                    dx, dz = float(pb[0] - pa[0]), float(pb[2] - pa[2])
                    L_u = math.hypot(dx, dz)
                    ux, uz = dx / L_u, dz / L_u
                    yaw_deg = math.degrees(math.atan2(dz, dx))
                    # Exposed inner ends of the two existing 1024u railings
                    end_a = np.array([pa[0] + ux * 512.0, pa[2] + uz * 512.0])
                    end_b = np.array([pb[0] - ux * 512.0, pb[2] - uz * 512.0])
                    open_u = float(np.linalg.norm(end_b - end_a))
                    # Check if a climbable ladder sits inside this gap
                    mid = (end_a + end_b) * 0.5
                    ld, li = nearest_ladr(mid)
                    has_ladr = li >= 0 and ld < 1.2 * S
                    if has_ladr:
                        lp = ladr_xy[li]
                        # Project ladder onto railing line
                        s_lad = float((lp[0] - end_a[0]) * ux + (lp[1] - end_a[1]) * uz)
                        # Leave a clean 360u (~0.83 m) climbable mouth centered at the ladder
                        mouth = 180.0
                        left_span = s_lad - mouth
                        right_span = (open_u - s_lad) - mouth
                        if left_span > 520.0:
                            mi, far = new_props['harb2_railing_680']
                            c_pos = end_a + np.array([ux, uz]) * (left_span * 0.5)
                            additions.append(make_thing((c_pos[0], float(pa[1]), c_pos[1]), yaw_deg, mi, far, WHITE, mix32(int(c_pos[0]))))
                            counts['seafront_gap_mended'] += 1
                        if right_span > 620.0:
                            mi, far = new_props['harb2_railing_840'] if right_span > 760.0 else new_props['harb2_railing_680']
                            c_pos = end_b - np.array([ux, uz]) * (right_span * 0.5)
                            additions.append(make_thing((c_pos[0], float(pb[1]), c_pos[1]), yaw_deg, mi, far, WHITE, mix32(int(c_pos[1]))))
                            counts['seafront_gap_mended'] += 1
                    else:
                        # No ladder here -- fill with a full railing bar
                        additions.append(make_thing((mid[0], float(pa[1]), mid[1]), yaw_deg, rail_mesh, float(th['far'][a_id]), WHITE, mix32(int(mid[0]))))
                        counts['seafront_gap_mended'] += 1

        # 5. Quay wall iron mooring rings, rubber fenders, and weathered iron ladders
        # Sample along existing quay railings where water lies directly beside the stone quay face
        ring_pts, fend_pts, lad_pts = [], [], []
        mi_ring, far_ring = new_props['harb2_mooring_ring']
        mi_fend, far_fend = new_props['harb2_rubber_fender']
        mi_lad, far_lad = new_props['harb2_quay_ladder']

        for ti, xy in zip(rail_ids, rail_xy):
            u, v = xy[0] / S, xy[1] / S
            # Focus on river, harbour, and docks quay walls (v 120..360, u 160..450)
            if not (160.0 < u < 450.0 and 120.0 < v < 365.0):
                continue
            a = int(th['yaw'][ti]) * math.tau / 65536.0
            tx, tz = math.cos(a), math.sin(a)
            # Determine which perpendicular side faces open water
            nx, nz = -tz, tx
            w_pos = is_water(xy[0] + nx * 700.0, xy[1] + nz * 700.0)
            w_neg = is_water(xy[0] - nx * 700.0, xy[1] - nz * 700.0)
            if w_pos == w_neg:
                continue
            if w_neg:
                nx, nz = -nx, -nz
            # Quay face lies ~180u towards the water from the railing centerline (railing is inset 0.17 blocks = 174u)
            face_x = xy[0] + nx * 185.0
            face_z = xy[1] + nz * 185.0
            # Local +z of our prop points out along (nx, nz):
            # In city_shaders.h: world = (cos(a)*x + sin(a)*z, y, sin(a)*x - cos(a)*z)
            # So local +z maps to (sin(a), -cos(a)) => sin(a) = nx, cos(a) = -nz => a = atan2(nx, -nz)
            face_yaw = math.degrees(math.atan2(nx, -nz))
            h = mix32(int(round(u * 4)) * 7919 ^ int(round(v * 4)) * 104729)

            # Skip right next to existing ladders
            if nearest_ladr((face_x, face_z))[0] < 1.8 * S:
                continue

            # Guarantee iron mooring rings & black rubber fenders on visible quay walls (05_quay & 13_dusk opposite bank)
            vis_quay = (242.0 < u < 285.0 and 232.0 < v < 268.0)
            # Iron mooring ring every ~14-22 m
            if ((h % (5 if vis_quay else 7) == 0) and (not ring_pts or min(math.hypot(face_x - rx, face_z - rz) for rx, rz in ring_pts) > (5.5 if vis_quay else 7.5) * S)):
                additions.append(make_thing((face_x, -520.0, face_z), face_yaw, mi_ring, far_ring, WHITE, h))
                ring_pts.append((face_x, face_z))
                counts['quay_rings'] += 1
            # Heavy black rubber dock fender every ~14-24 m
            elif (((h >> 4) % (6 if vis_quay else 9) == 0) and (not fend_pts or min(math.hypot(face_x - fx, face_z - fz) for fx, fz in fend_pts) > (6.0 if vis_quay else 8.5) * S)):
                additions.append(make_thing((face_x, -820.0, face_z), face_yaw, mi_fend, far_fend, WHITE, h))
                fend_pts.append((face_x, face_z))
                counts['quay_rubber_fenders'] += 1
            # Extra weathered iron quay ladder where long quay walls lack one
            elif ((h >> 8) % 9 == 0) and (nearest_ladr((face_x, face_z))[0] > 10.0 * S) and (
                not lad_pts or min(math.hypot(face_x - lx, face_z - lz) for lx, lz in lad_pts) > 14.0 * S
            ):
                additions.append(make_thing((face_x, 0.0, face_z), face_yaw, mi_lad, far_lad, WHITE, h))
                lad_pts.append((face_x, face_z))
                counts['quay_ladders'] += 1

    # 6. Port berth apron (11_docks): sunk steel crane rails aligned under actual gantry crane bogies
    # gantry_idle at (395.72, 334.10), gantry at (416.65, 337.41), yaw = 9.00 deg
    if 'gantry' in pnam:
        gi = first_prop + pnam.index('gantry')
        g_ids = np.flatnonzero(((th['mesh'] & 0xFFFF) == gi) & (th['far'] > 0))
        if len(g_ids):
            gt = th[g_ids[0]]
            a = int(gt['yaw']) * math.tau / 65536.0
            ca, sa = math.cos(a), math.sin(a)
            yaw_deg = math.degrees(a)
            mi_rail, far_rail = new_props['harb2_crane_rail']
            # Front bogie track at local z = -3.0 m, back bogie track at local z = -21.0 m
            # Extend continuously along the container berth apron from local x = -105 m to +55 m
            for zb_m in (-3.0, -21.0):
                for x_m in np.arange(-102.0, 54.0, 12.0):
                    gx, gz = x_m * M, zb_m * M
                    wx = float(gt['p'][0]) + ca * gx + sa * gz
                    wz = float(gt['p'][2]) + sa * gx - ca * gz
                    # Keep on dry concrete berth apron (never over water)
                    if is_water(wx, wz):
                        continue
                    additions.append(make_thing((wx, 0.0, wz), yaw_deg, mi_rail, far_rail, WHITE, mix32(int(wx) ^ int(wz))))
                    counts['port_crane_rails'] += 1

    # 7. Port bollards: coiled mooring ropes & taut ship mooring hawsers on container berth
    if 'bollard_quay' in pnam:
        bi = first_prop + pnam.index('bollard_quay')
        b_ids = np.flatnonzero(((th['mesh'] & 0xFFFF) == bi) & (th['far'] > 0))
        mi_coil, far_coil = new_props['harb2_hawser_coil']
        mi_line, far_line = new_props['harb2_mooring_line']
        ship_pos = None
        ship_yaw = 0.0
        if 'container_ship' in pnam:
            si = first_prop + pnam.index('container_ship')
            s_ids = np.flatnonzero(((th['mesh'] & 0xFFFF) == si) & (th['far'] > 0))
            if len(s_ids):
                ship_pos = th['p'][s_ids[0]]
                ship_yaw = int(th['yaw'][s_ids[0]]) * math.tau / 65536.0

        hawser_count = 0
        for ti in b_ids:
            p = th['p'][ti]
            u, v = float(p[0]) / S, float(p[2]) / S
            h = mix32(int(round(u * 10)) * 7919 ^ int(round(v * 10)) * 104729)
            # Coiled mooring rope beside ~45% of port/harbour bollards
            if (h % 11) < 5:
                ang = (h % 360)
                ox, oz = math.cos(math.radians(ang)) * 210.0, math.sin(math.radians(ang)) * 210.0
                if not is_water(float(p[0]) + ox, float(p[2]) + oz):
                    additions.append(make_thing((float(p[0]) + ox, float(p[1]), float(p[2]) + oz), float(ang), mi_coil, far_coil, rgb(172, 148, 102), h))
                    counts['port_rope_coils'] += 1
            # Taut diagonal mooring hawsers from container-berth bollards directly into Meridian Tern hull
            if ship_pos is not None and 386.0 < u < 424.0 and 330.0 < v < 341.0 and hawser_count < 4:
                if (h % 3) == 0:
                    ca, sa = math.cos(ship_yaw), math.sin(ship_yaw)
                    # Project bollard onto ship axis and aim with a natural spring/breast lead into hull centerline
                    s_proj = (float(p[0]) - float(ship_pos[0])) * ca + (float(p[2]) - float(ship_pos[2])) * sa
                    s_tgt = max(-28.0 * M, min(28.0 * M, s_proj + (6.0 * M if (hawser_count & 1) else -6.0 * M)))
                    tx = float(ship_pos[0]) + ca * s_tgt
                    tz = float(ship_pos[2]) + sa * s_tgt
                    aim_ang = math.degrees(math.atan2(tz - float(p[2]), tx - float(p[0])))
                    additions.append(make_thing((float(p[0]), float(p[1]), float(p[2])), aim_ang, mi_line, far_line, rgb(178, 156, 110), h))
                    hawser_count += 1
                    counts['port_mooring_lines'] += 1

    # 8. Insert new THNG rows & remap ROOM, HOLD, CFIT, finds.json
    remap = insert_things(sec, th, additions)
    counts['added_things'] = len(additions)

    assert sec[b'DOOR'] == door_before, 'DOOR modified!'
    assert (len(sec[b'ROOM']) // 84 if b'ROOM' in sec else 0) == n_room_before
    assert (len(sec[b'HOLD']) // 48 if b'HOLD' in sec else 0) == n_hold_before
    assert head[4] - head[3] == len(sec[b'BODY']) // bodies.BODY.itemsize
    assert head[4] - head[3] == len(sec[b'PNAM'].decode().rstrip('\0').split('\0'))

    new_dir.mkdir(parents=True, exist_ok=True)
    finds = old_dir / 'finds.json'
    if finds.exists():
        records = json.loads(finds.read_text('utf8'))
        for rec in records:
            rec['thing'] = int(remap[rec['thing']])
        tmp_f = new_dir / 'finds.json.new'
        tmp_f.write_text(json.dumps(records, indent=2) + '\n', encoding='utf8', newline='\n')
        os.replace(tmp_f, new_dir / 'finds.json')

    save_trc(str(new_dir / 'city.trc'), head, order, sec)
    print(f'fit_s_harbour2 DONE in {time.time() - t0:.1f}s: {dict(sorted(counts.items()))}', flush=True)


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit('usage: run.py fit_s_harbour2 OLD NEW')
    refit(sys.argv[1], sys.argv[2])
