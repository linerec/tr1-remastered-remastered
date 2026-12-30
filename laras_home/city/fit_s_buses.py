"""Data refit step for role `buses` (Kingsmere 1997).
Usage: python -I -X utf8 fit_s_buses.py OLDDIR NEWDIR

Pure numpy + PIL + stdlib (no shapely/earcut/texconv required).
Reads OLDDIR/city.trc and OLDDIR/city.tex, writes NEWDIR/city.trc and NEWDIR/city.tex.
Looks up every mesh, thing, lane, stop, bench, and lamp by name/coords/attributes (never hardcoded row indices)
and keeps WPLC byte-for-byte untouched so citizens.dat validates cleanly.
"""
import math
import os
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

M = 434.0
MM = 0.434
S = 1024.0
CHUNK = 32

THING_DT = np.dtype([
    ('p', '<f4', 3), ('yaw', '<u2'), ('scale', '<u2'), ('mesh', '<u2'),
    ('flags', '<u2'), ('tint', '<u4'), ('seed', '<u4'), ('far', '<f4'),
])
MESH_DT = np.dtype([
    ('c', '<f4', 3), ('r', '<f4'), ('scale', '<f4'), ('base', '<u4'),
    ('first', '<u4', 3), ('count', '<u4', 3), ('near', '<f4', 3), ('flags', '<u4'),
])
VERT_DT = np.dtype([
    ('p', '<i2', 3), ('m', '<u2'), ('n', '<i1', 3), ('ao', 'u1'), ('uv', '<u2', 2),
])
CHNK_DT = np.dtype([
    ('c', '<f4', 3), ('r', '<f4'), ('mesh', '<u4'), ('things', '<u4', 2),
    ('cells', '<u4', 2), ('low', '<f4'), ('high', '<f4'), ('pad', '<u4'),
])
TLAN_DT = np.dtype([
    ('first', '<u4'), ('next', '<u4'), ('conf', '<u4'), ('cross', '<u4'),
    ('length', '<f4'), ('speed', '<f4'), ('hold', '<f4'), ('kerb', '<f4'), ('over', '<f4'),
    ('count', '<u2'), ('link', '<u2'), ('joint', '<i2'), ('left', '<i2'), ('right', '<i2'), ('facing', '<i2'),
    ('nnext', 'u1'), ('nconf', 'u1'), ('ncross', 'u1'), ('kind', 'u1'), ('control', 'u1'), ('turn', 'i1'),
    ('stage', 'u1'), ('flags', 'u1'), ('level', 'u1'), ('rank', 'u1'), ('zone', 'u1'), ('index', 'u1'), ('pad', '<u4'),
])
TPNT_DT = np.dtype([('x', '<f4'), ('z', '<f4'), ('yaw', '<f4')])
TSTP_DT = np.dtype([('x', '<f4'), ('z', '<f4'), ('s', '<f4'), ('off', '<f4'), ('lane', '<u2'), ('place', '<u2')])
TBAY_DT = np.dtype([('s', '<f4'), ('off', '<f4'), ('length', '<f4'), ('lane', '<u2'), ('kind', 'u1'), ('zone', 'u1')])
WPLC_DT = np.dtype([
    ('x', '<f4'), ('z', '<f4'), ('s', '<f4'), ('d', '<f4'),
    ('yaw', '<u2'), ('room', '<u2'), ('way', '<u2'), ('link', '<i2'),
    ('kind', 'u1'), ('zone', 'u1'), ('pad', '<u2'),
])

# Minimal 4x6 stroke font matching kit.py for crisp exterior bus fleet & operator lettering
FONT_STROKES = {
    'A': '00 26 40|12 32', 'B': '00 06 36 45 44 33 03|33 42 41 30 00', 'C': '45 36 16 05 01 10 30 41',
    'D': '00 06 26 44 42 20 00', 'E': '40 00 06 46|03 33', 'F': '00 06 46|03 33',
    'G': '45 36 16 05 01 10 30 41 43 23', 'H': '00 06|40 46|03 43', 'I': '20 26',
    'J': '01 10 20 31 36', 'K': '00 06|46 02|13 40', 'L': '06 00 40', 'M': '00 06 22 46 40',
    'N': '00 06 40 46', 'O': '10 01 05 16 36 45 41 30 10', 'P': '00 06 36 45 44 33 03',
    'Q': '10 01 05 16 36 45 41 30 10|22 40', 'R': '00 06 36 45 44 33 03|23 40',
    'S': '45 36 16 05 04 13 33 42 41 30 10 01', 'T': '20 26|06 46', 'U': '06 01 10 30 41 46',
    'V': '06 20 46', 'W': '06 10 24 30 46', 'X': '00 46|06 40', 'Y': '06 23 46|23 20',
    'Z': '06 46 00 40', '0': '10 01 05 16 36 45 41 30 10', '1': '14 26 20',
    '2': '05 16 36 45 44 00 40', '3': '06 46 23 33 42 41 30 10 01', '4': '30 36 02 42',
    '5': '46 06 03 33 42 41 30 10 01', '6': '36 16 05 01 10 30 41 42 33 03', '7': '06 46 10',
    '8': '13 04 05 16 36 45 44 33 13 02 01 10 30 41 42 33', '9': '10 30 41 45 36 16 05 04 13 43',
    '&': '40 05 16 26 35 02 01 10 20 42', '.': '20 21', '-': '13 33', ' ': '',
}


def rgb_u32(r, g, b):
    return int(r) | (int(g) << 8) | (int(b) << 16) | (255 << 24)


def uv_encode(u, v):
    return (
        int(round(max(0.0, min(1.0, u / 16.0 + 0.5)) * 65535)),
        int(round(max(0.0, min(1.0, v / 16.0 + 0.5)) * 65535)),
    )


def dye_uv(r, g, b, rough=0.5, metal=False, within=False):
    c = (int(r) >> 3) << 11 | (int(g) >> 2) << 5 | (int(b) >> 3)
    return uv_encode(c / 65535.0 * 16.0 - 8.0, rough + (1.0 if metal else 0.0) + (2.0 if within else 0.0))


def kit_uv(r, g, b):
    c = (int(r) >> 3) << 11 | (int(g) >> 2) << 5 | (int(b) >> 3)
    return (c, 0)


class MiniMesh:
    """Lightweight pure-numpy mesh accumulator matching mesh.py winding & vertex format."""
    def __init__(self, mats):
        self.mats = mats
        self.polys = []  # (pts Nx3 city units, n Nx3, mat_id, ao, uv Nx2 u16)

    def poly(self, pts, mat_name, uv_u16, ao=1.0, n=None):
        p = np.asarray(pts, float)
        if len(p) < 3:
            return
        if n is None:
            v = np.zeros(3)
            a = p - p[0]
            for i in range(1, len(p) - 1):
                v += np.cross(a[i], a[i + 1])
            s = np.linalg.norm(v)
            if s < 1e-9:
                return
            nv = np.tile(v / s, (len(p), 1))
        else:
            nv = np.asarray(n, float)
            if nv.ndim == 1:
                nv = np.tile(nv / max(np.linalg.norm(nv), 1e-9), (len(p), 1))
        uv = np.asarray(uv_u16, np.uint16)
        if uv.ndim == 1:
            uv = np.tile(uv, (len(p), 1))
        self.polys.append((p, nv, self.mats[mat_name], float(ao), uv))

    def box(self, x0, y0, z0, x1, y1, z1, mat_name, uv_u16, ao=1.0, skip='', scale=1.0):
        x0, x1 = min(x0, x1) * scale, max(x0, x1) * scale
        y0, y1 = min(y0, y1) * scale, max(y0, y1) * scale
        z0, z1 = min(z0, z1) * scale, max(z0, z1) * scale
        faces = {
            'f': [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)],
            'b': [(x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)],
            'l': [(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)],
            'r': [(x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)],
            'u': [(x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0)],
            'd': [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)],
        }
        for k, q in faces.items():
            if k not in skip:
                self.poly(q, mat_name, uv_u16, ao)

    def tube(self, path, r, mat_name, uv_u16, n=6, ao=1.0, cap=False, scale=1.0):
        p = np.asarray(path, float) * scale
        r = float(r) * scale
        if len(p) < 2:
            return
        t = np.gradient(p, axis=0)
        t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
        up = np.array([0.0, 1.0, 0.0]) if abs(t[0] @ (0, 1, 0)) < 0.9 else np.array([1.0, 0.0, 0.0])
        a = np.cross(up, t[0])
        a /= max(np.linalg.norm(a), 1e-9)
        rings, norms = [], []
        w = np.linspace(0.0, 2.0 * math.pi, n, endpoint=False)
        for i in range(len(p)):
            a = a - t[i] * (a @ t[i])
            a /= max(np.linalg.norm(a), 1e-9)
            b = np.cross(t[i], a)
            nn = np.cos(w)[:, None] * a + np.sin(w)[:, None] * b
            rings.append(p[i] + r * nn)
            norms.append(nn)
        for i in range(len(p) - 1):
            for k in range(n):
                j = (k + 1) % n
                self.poly([rings[i][k], rings[i][j], rings[i + 1][j], rings[i + 1][k]],
                          mat_name, uv_u16, ao, n=[norms[i][k], norms[i][j], norms[i + 1][j], norms[i + 1][k]])
        if cap:
            self.poly(rings[-1], mat_name, uv_u16, ao)
            self.poly(rings[0][::-1], mat_name, uv_u16, ao)

    def text_side(self, text, z_mid, y0, high, x_abs, side, mat_name, uv_u16, wide=None):
        """Stroke lettering in mm on a bus flank at x = side * x_abs."""
        k = high / 6.0
        lines, x = [], 0.0
        for ch in text.upper():
            w = {'I': 1.6, '.': 1.6, '1': 3.0, ' ': 2.4, 'M': 5.0, 'W': 5.4}.get(ch, 4.0)
            sc = w / 4.0 if w > 2.5 else 1.0
            off = 0.0 if w > 2.5 else 2.0 - w / 2.0
            for part in FONT_STROKES.get(ch, '').split('|'):
                q = [((int(pt[0]) - off) * sc * k + x, int(pt[1]) * k) for pt in part.split()]
                if len(q) > 1:
                    lines.append(np.array(q, float))
            x += (w + 1.1) * k
        total = max(x - 1.1 * k, 1.0)
        scale_x = min(1.0, wide / total) if wide else 1.0
        hw = high * scale_x * 0.17 * 0.5
        way = -side  # left-to-right reading when facing flank from outside
        for seg in lines:
            pts2 = np.column_stack([(seg[:, 0] - total * 0.5) * scale_x, seg[:, 1] * scale_x])
            for p0, p1 in zip(pts2[:-1], pts2[1:]):
                d = p1 - p0
                ln = max(np.linalg.norm(d), 1e-6)
                d = d / ln * hw
                nm = np.array([-d[1], d[0]])
                e = np.array([p0 - d * 0.9 - nm, p1 + d * 0.9 - nm, p1 + d * 0.9 + nm, p0 - d * 0.9 + nm])
                q = np.column_stack([np.full(4, side * x_abs), y0 + e[:, 1], z_mid + way * e[:, 0]]) * MM
                if np.cross(q[1] - q[0], q[2] - q[0])[0] * side < 0:
                    q = q[::-1]
                self.poly(q, mat_name, uv_u16, 1.0)

    def build(self, scale=None):
        if not self.polys:
            return np.zeros(0, VERT_DT), np.zeros(0, '<u4'), float(scale or 1.0)
        ps, ns, ms, aos, uvs, tris = [], [], [], [], [], []
        base = 0
        for p, n, m, ao, uv in self.polys:
            k = len(p)
            ps.append(p)
            ns.append(n)
            ms.append(np.full(k, m, np.uint16))
            aos.append(np.full(k, int(round(max(0.0, min(1.0, ao)) * 255)), np.uint8))
            uvs.append(uv)
            tris.append(np.array([(base, base + i, base + i + 1) for i in range(1, k - 1)], '<u4'))
            base += k
        P = np.concatenate(ps)
        if scale is None:
            scale = max(float(np.abs(P).max()) / 30000.0, 1.0 / 16.0)
        q = np.rint(P / scale)
        if np.abs(q).max() > 32767:
            raise ValueError(f'MiniMesh overflow: max {np.abs(q).max()} at scale {scale}')
        v = np.zeros(len(P), VERT_DT)
        v['p'] = q.astype('<i2')
        v['m'] = np.concatenate(ms)
        v['n'] = np.rint(np.clip(np.concatenate(ns), -1.0, 1.0) * 127.0).astype('<i1')
        v['ao'] = np.concatenate(aos)
        v['uv'] = np.concatenate(uvs)
        return v, np.concatenate(tris).ravel(), float(scale)


def add_steering_wheel(mm, x, y, z, r=235.0, tilt=46.0):
    """Raised, clearly visible British RHD bus/coach steering wheel with horn boss & twin spokes (in mm)."""
    a = math.radians(tilt)
    c, s = math.cos(a), math.sin(a)
    rim_uv = dye_uv(16, 16, 18, 0.72)
    boss_uv = dye_uv(180, 184, 190, 0.32, metal=True)
    col_uv = dye_uv(38, 40, 44, 0.85, within=True)
    ring = [(x + r * math.cos(t), y + r * math.sin(t) * s, z + r * math.sin(t) * c)
            for t in np.linspace(0.0, 2.0 * math.pi, 17)]
    mm.tube(ring, 19.0, 'livery', rim_uv, n=6, ao=1.0, cap=False, scale=MM)
    # Crossbar & lower centre spoke
    mm.tube([(x - r * 0.92, y, z), (x + r * 0.92, y, z)], 15.0, 'livery', col_uv, n=5, ao=0.95, cap=True, scale=MM)
    mm.tube([(x, y, z), (x, y - r * 0.88 * s, z - r * 0.88 * c)], 14.0, 'livery', col_uv, n=5, ao=0.95, cap=True, scale=MM)
    # Silver horn boss in centre so wheel reads immediately through windscreen
    mm.box(x - 42, y - 34, z - 22, x + 42, y + 34, z + 26, 'livery', boss_uv, ao=1.0, scale=MM)
    # Steering column down to cab dash floor
    mm.tube([(x, y - 10, z + 20), (x, y - 240, z + 170), (x, y - 620, z + 210)], 28.0, 'livery', col_uv, n=6, ao=0.85, cap=True, scale=MM)


def append_to_mesh(meshes, verts_list, indxs_list, v_total, i_total, mesh_idx, add_lod0, add_lod1=None):
    """Clone existing mesh vertices to the tail of VERT, append extra geometry for LOD0 (and optionally LOD1), and re-point MESH[mesh_idx]."""
    m = meshes[mesh_idx]
    sc = float(m['scale'])
    base = int(m['base'])
    # Existing slices from original verts/indxs (stored at index 0 of lists)
    orig_v, orig_i = verts_list[0], indxs_list[0]
    lod_ix = [orig_i[int(m['first'][k]):int(m['first'][k]) + int(m['count'][k])] for k in range(3)]
    max_ix = max((int(a.max()) for a in lod_ix if len(a)), default=-1)
    cur_v = orig_v[base:base + max_ix + 1].copy()
    n_cur = len(cur_v)

    v0, t0, _ = add_lod0.build(scale=sc)
    t0_off = t0 + np.uint32(n_cur)
    if add_lod1 is not None:
        v1, t1, _ = add_lod1.build(scale=sc)
        t1_off = t1 + np.uint32(n_cur + len(v0))
        new_v = np.concatenate([cur_v, v0, v1])
    else:
        t1_off = np.zeros(0, '<u4')
        new_v = np.concatenate([cur_v, v0])

    new_base = v_total
    verts_list.append(new_v)
    v_total += len(new_v)

    new_lods = [
        np.concatenate([lod_ix[0], t0_off]) if len(t0_off) else lod_ix[0].copy(),
        np.concatenate([lod_ix[1], t1_off]) if len(t1_off) else lod_ix[1].copy(),
        lod_ix[2].copy(),
    ]
    for k in range(3):
        m['first'][k] = i_total
        m['count'][k] = len(new_lods[k])
        indxs_list.append(new_lods[k])
        i_total += len(new_lods[k])
    m['base'] = new_base
    pts = new_v['p'].astype(float) * sc
    lo, hi = pts.min(0), pts.max(0)
    m['c'] = (lo + hi) * 0.5
    m['r'] = float(np.linalg.norm(hi - lo) * 0.5)
    return v_total, i_total


def replace_mesh(meshes, verts_list, indxs_list, v_total, i_total, mesh_idx, mm):
    """Replace mesh completely with new geometry (used for warps_0 and warps_10)."""
    v, t, sc = mm.build(scale=None)
    m = meshes[mesh_idx]
    m['base'] = v_total
    m['scale'] = sc
    for k in range(3):
        m['first'][k] = i_total
        m['count'][k] = len(t)
    verts_list.append(v)
    indxs_list.append(t)
    v_total += len(v)
    i_total += len(t)
    pts = v['p'].astype(float) * sc
    lo, hi = pts.min(0), pts.max(0)
    m['c'] = (lo + hi) * 0.5
    m['r'] = float(np.linalg.norm(hi - lo) * 0.5)
    return v_total, i_total


def fix_rear_window_wnotch(meshes, verts, indxs, first_prop, names, mats):
    """Remove the V/W centre notch on bus_double, bus_single, motorcoach (+ .body) rear windows."""
    # (prop_name, z_rear_cut_mm, x_mid_mm, [(y_lo, y_hi, y_inner, y_outer)])
    specs = {
        'bus_double': (-4520.0, 58.0, [
            (1470.0, 1560.0, 1500.0, 1476.0),
            (1970.0, 2078.0, 2050.0, 2074.0),
            (2770.0, 2860.0, 2800.0, 2776.0),
            (3450.0, 3550.0, 3520.0, 3544.0),
        ]),
        'bus_single': (-5020.0, 58.0, [
            (1420.0, 1510.0, 1450.0, 1424.0),
            (2220.0, 2330.0, 2300.0, 2326.0),
        ]),
        'motorcoach': (-4960.0, 65.0, [
            (1690.0, 1790.0, 1720.0, 1696.0),
            (2480.0, 2590.0, 2560.0, 2584.0),
        ]),
    }
    m_paint = mats['carpaint']
    m_glass = mats['carglass']
    total_fixed = 0
    for base_name, (z_cut, x_lim, bands) in specs.items():
        for pname in (base_name, base_name + '.body'):
            if pname not in names:
                continue
            mi = first_prop + names.index(pname)
            m = meshes[mi]
            sc = float(m['scale'])
            base = int(m['base'])
            # Collect all unique vertex indices across all 3 LODs
            all_ix = np.unique(np.concatenate([
                indxs[int(m['first'][k]):int(m['first'][k]) + int(m['count'][k])]
                for k in range(3) if m['count'][k] > 0
            ]))
            vs_idx = base + all_ix
            pts_mm = verts['p'][vs_idx].astype(float) * sc / MM
            mt = verts['m'][vs_idx]
            rear_mid = (pts_mm[:, 2] < z_cut) & (np.abs(pts_mm[:, 0]) < x_lim)
            for y_lo, y_hi, y_in, y_out in bands:
                sel = rear_mid & (pts_mm[:, 1] >= y_lo) & (pts_mm[:, 1] <= y_hi)
                idxs = np.flatnonzero(sel)
                for j in idxs:
                    vi = vs_idx[j]
                    cur_y = pts_mm[j, 1]
                    is_glass = (mt[j] == m_glass)
                    is_paint = (mt[j] == m_paint)
                    # Determine whether this vertex sits on the outer sill or inner seal/glass
                    if is_glass:
                        target_y = y_in
                    elif is_paint or abs(cur_y - y_out) < abs(cur_y - y_in):
                        target_y = y_out
                    else:
                        target_y = y_in
                    if abs(cur_y - target_y) > 0.5:
                        verts['p'][vi, 1] = int(round(target_y * MM / sc))
                        total_fixed += 1
    return total_fixed


def build_bus_double_extras(mats):
    """Steering wheel, bright ceiling fluorescent strips, advert frames & Kingsmere Transport branding."""
    lod0 = MiniMesh(mats)
    lod1 = MiniMesh(mats)
    tube_uv = dye_uv(248, 246, 234, 0.25, within=True)
    frame_uv = dye_uv(28, 30, 34, 0.45)
    cream_uv = dye_uv(234, 224, 188, 0.22)
    gold_uv = dye_uv(224, 182, 72, 0.28)

    # 1. Clearly visible raised angled steering wheel in RHD cab
    add_steering_wheel(lod0, -620.0, 1475.0, 4240.0, r=235.0, tilt=46.0)
    # 2. Bright ceiling fluorescent light tubes on both lower and upper decks (glows warmly when CabinLamp active)
    for mm in (lod0, lod1):
        for s in (-1, 1):
            # Lower deck ceiling tubes
            mm.box(s * 540 - 48, 2362, -3600, s * 540 + 48, 2386, 1700, 'livery', tube_uv, ao=1.0, skip='u', scale=MM)
            # Upper deck ceiling tubes
            mm.box(s * 680 - 52, 4212, -4100, s * 680 + 52, 4238, 4150, 'livery', tube_uv, ao=1.0, skip='u', scale=MM)
        # Front cab / stairwell warm dome strip
        mm.box(-420, 2362, 2600, 420, 2386, 3300, 'livery', tube_uv, ao=1.0, skip='u', scale=MM)

        # 3. Raised dark metal advert bezels around all 6 bus-side poster panels
        for s in (-1, 1):
            x0, x1 = (1242.0, 1255.0) if s > 0 else (-1255.0, -1242.0)
            for i in range(3):
                a = 1900.0 - i * 1450.0
                z0, z1 = a - 1200.0, a
                # top & bottom rails, left & right stiles
                mm.box(x0, 2682, z0 - 22, x1, 2710, z1 + 22, 'livery', frame_uv, ao=0.9, scale=MM)
                mm.box(x0, 2150, z0 - 22, x1, 2178, z1 + 22, 'livery', frame_uv, ao=0.9, scale=MM)
                mm.box(x0, 2150, z0 - 22, x1, 2710, z0 + 6, 'livery', frame_uv, ao=0.9, scale=MM)
                mm.box(x0, 2150, z1 - 6, x1, 2710, z1 + 22, 'livery', frame_uv, ao=0.9, scale=MM)
            # 4. Crisp 1997 Kingsmere Transport operator lettering along lower flank + fleet ID
            mm.text_side('KINGSMERE TRANSPORT', -450.0, 820.0, 175.0, 1254.0, s, 'livery', cream_uv, wide=2650.0)
            mm.text_side('412', 3120.0, 840.0, 130.0, 1254.0, s, 'livery', gold_uv, wide=360.0)
    return lod0, lod1


def build_bus_single_extras(mats):
    """Rear blind, opaque underfloor & bulkhead, full ceiling + fluorescent strips, cab partition, steering wheel, side adverts & livery."""
    lod0 = MiniMesh(mats)
    lod1 = MiniMesh(mats)
    tube_uv = dye_uv(248, 246, 234, 0.25, within=True)
    ceil_uv = dye_uv(168, 164, 152, 0.90, within=True)
    floor_uv = dye_uv(52, 54, 60, 0.92, within=True)
    bulk_uv = dye_uv(44, 46, 52, 0.90, within=True)
    dark_uv = dye_uv(14, 14, 16, 0.85)
    frame_uv = dye_uv(28, 30, 34, 0.45)
    cream_uv = dye_uv(234, 224, 188, 0.22)
    gold_uv = dye_uv(224, 182, 72, 0.28)
    grey_uv = dye_uv(84, 86, 90, 0.55, within=True)

    # 1. Raised angled steering wheel + cab side partition + ticket machine
    add_steering_wheel(lod0, -620.0, 1445.0, 4330.0, r=235.0, tilt=46.0)
    lod0.box(-160, 640, 3530, -100, 1480, 4300, 'livery', bulk_uv, ao=0.8, scale=MM)
    lod0.box(-110, 1180, 4240, 180, 1500, 4460, 'livery', grey_uv, ao=0.9, scale=MM)

    for mm in (lod0, lod1):
        # 2. Rear destination blind (BLIND code=8 -> uv.y = 8-4+v = 4..5, matching bus_double!)
        mm.box(-560, 2400, -5098, 560, 2670, -5045, 'livery', dark_uv, ao=0.9, scale=MM)
        q_blind = np.array([
            (510.0, 2430.0, -5102.0), (-510.0, 2430.0, -5102.0),
            (-510.0, 2640.0, -5102.0), (510.0, 2640.0, -5102.0),
        ]) * MM
        uv_blind = [uv_encode(u, 4.0 + v) for u, v in ((0.0, 0.01), (1.0, 0.01), (1.0, 0.99), (0.0, 0.99))]
        mm.poly(q_blind, 'plate', uv_blind, ao=1.0, n=(0.0, 0.0, -1.0))

        # 3. Opaque underfloor (kept strictly clear of front/rear wheel wells at z=+2550/-2750) & solid rear engine bulkhead
        mm.box(-780, 460, -5020, 780, 645, 4780, 'livery', floor_uv, ao=0.65, scale=MM)
        for za, zb in ((-5020, -3500), (-2000, 1800), (3300, 4780)):
            mm.box(-1205, 610, za, 1205, 645, zb, 'livery', floor_uv, ao=0.65, scale=MM)
        mm.box(-1205, 640, -5025, 1205, 1455, -4350, 'livery', bulk_uv, ao=0.70, scale=MM)
        # Stepwell inner opaque side riser at entrance (z=3480..4560, clear of front wheel arch)
        mm.box(1060, 420, 3480, 1205, 645, 4560, 'livery', bulk_uv, ao=0.70, scale=MM)

        # 4. Full interior ceiling panel (tucked safely inside rounded roof shell) + twin glowing ceiling fluorescent tubes
        mm.box(-1030, 2820, -4680, 1030, 2852, 4350, 'livery', ceil_uv, ao=0.80, skip='u', scale=MM)
        for s in (-1, 1):
            mm.box(s * 560 - 48, 2792, -4400, s * 560 + 48, 2822, 3850, 'livery', tube_uv, ao=1.0, skip='u', scale=MM)

        # 5. Side landscape advert panels (2 per side between windows & skirt, exact 2.31:1 aspect matching shader!) + frames + livery
        for s in (-1, 1):
            x0, x1 = (1245.0, 1258.0) if s > 0 else (-1258.0, -1245.0)
            for idx, a in enumerate((1550.0, -1450.0)):
                z0, z1 = a - 1160.0, a
                q = [(s * 1256.0, 650.0, z1), (s * 1256.0, 650.0, z0),
                     (s * 1256.0, 1150.0, z0), (s * 1256.0, 1150.0, z1)]
                if s < 0:
                    q = [q[1], q[0], q[3], q[2]]
                uv_p = [uv_encode(float(idx + u), float(v)) for u, v in ((0, 0), (1, 0), (1, 1), (0, 1))]
                mm.poly(np.array(q) * MM, 'poster', uv_p, ao=1.0, n=(float(s), 0.0, 0.0))
                # Dark advert frame bezel
                mm.box(x0, 1142, z0 - 20, x1, 1168, z1 + 20, 'livery', frame_uv, ao=0.9, scale=MM)
                mm.box(x0, 632, z0 - 20, x1, 658, z1 + 20, 'livery', frame_uv, ao=0.9, scale=MM)
                mm.box(x0, 632, z0 - 20, x1, 1168, z0 + 6, 'livery', frame_uv, ao=0.9, scale=MM)
                mm.box(x0, 632, z1 - 6, x1, 1168, z1 + 20, 'livery', frame_uv, ao=0.9, scale=MM)
            # Operator name on flat cantrail above windows & fleet number (clear of roof tumblehome)
            mm.text_side('KINGSMERE TRANSPORT', -500.0, 2465.0, 148.0, 1244.0, s, 'livery', cream_uv, wide=2550.0)
            mm.text_side('108', 3020.0, 2472.0, 124.0, 1244.0, s, 'livery', gold_uv, wide=340.0)
    return lod0, lod1


def build_motorcoach_extras(mats):
    """Interior ceiling fluorescent light strips + visible raised angled steering wheel for Kingsmere Coachways."""
    lod0 = MiniMesh(mats)
    lod1 = MiniMesh(mats)
    tube_uv = dye_uv(248, 244, 228, 0.25, within=True)
    add_steering_wheel(lod0, -620.0, 1445.0, 4320.0, r=240.0, tilt=46.0)
    for mm in (lod0, lod1):
        for s in (-1, 1):
            mm.box(s * 620 - 48, 3085, -4600, s * 620 + 48, 3112, 3600, 'livery', tube_uv, ao=1.0, skip='u', scale=MM)
    return lod0, lod1


def build_warps_container(mats, quay_y_m):
    """Rebuild warps_0 cleanly from Meridian Tern's ACTUAL tapered hull fairleads down to north quay bollards."""
    mm = MiniMesh(mats)
    rope_uv = kit_uv(196, 180, 142)
    # After moving container_ship 5.2m seaward (+z_local), the north quay edge sits at z_local = -19.2m!
    # Hull beam = 25.4m (half = 12.7m), tapers toward bow (x > +45m) and stern (x < -55m).
    # Anchor points A on actual steel bulwark/fairleads, B on quay bollards at y = quay_y_m + 0.45m.
    ropes = [
        ((56.0, 10.8, -8.4),  (68.0, quay_y_m + 0.45, -19.3)),   # bow headline
        ((42.0, 10.6, -11.8), (28.0, quay_y_m + 0.45, -19.2)),   # fore spring
        ((-42.0, 10.6, -11.8), (-28.0, quay_y_m + 0.45, -19.2)), # aft spring
        ((-60.0, 10.8, -9.6), (-72.0, quay_y_m + 0.45, -19.3)),  # stern line
    ]
    for a, b in ropes:
        a, b = np.array(a, float), np.array(b, float)
        t = np.linspace(0.0, 1.0, 10)[:, None]
        sag = 0.42
        p = a + (b - a) * t - np.array([0.0, sag, 0.0]) * 4.0 * t * (1.0 - t)
        mm.tube(p, 0.065, 'cloth', rope_uv, n=6, ao=0.95, cap=True, scale=M)
    return mm


def build_warps_ferry(mats, quay_y_m):
    """Rebuild warps_10 with taut mooring lines + raised covered passenger boarding gangway for Eventide."""
    mm = MiniMesh(mats)
    rope_uv = kit_uv(188, 174, 140)
    steel_uv = kit_uv(52, 62, 74)
    roof_uv = kit_uv(214, 218, 222)
    yellow_uv = kit_uv(224, 178, 36)
    white_uv = kit_uv(228, 228, 224)
    glass_uv = uv_encode(-7.0, 0.0)

    # 1. Four clean heavy mooring hawsers from Eventide hull chocks to north quay bollards (after 3.0m seaward shift)
    # Ferry beam = 17m (half = 8.5m); north quay edge sits at z_local ~ -12.0m, bollards at -12.8m
    ropes = [
        ((36.0, 6.4, -6.9),  (44.0, quay_y_m + 0.45, -12.8)),
        ((24.0, 6.4, -8.3),  (16.0, quay_y_m + 0.45, -12.8)),
        ((-26.0, 6.4, -8.3), (-18.0, quay_y_m + 0.45, -12.8)),
        ((-38.0, 6.4, -7.4), (-45.0, quay_y_m + 0.45, -12.8)),
    ]
    for a, b in ropes:
        a, b = np.array(a, float), np.array(b, float)
        t = np.linspace(0.0, 1.0, 10)[:, None]
        p = a + (b - a) * t - np.array([0.0, 0.28, 0.0]) * 4.0 * t * (1.0 - t)
        mm.tube(p, 0.055, 'cloth', rope_uv, n=6, ao=0.95, cap=True, scale=M)

    # 2. Raised covered steel-and-glass passenger boarding gangway mid-aft (x in [-16.2, -11.4], right in view from terminal!)
    # Bridges OVER the quay railing (z=-12.0m) from quay tower (z in [-17.2, -13.4]) cleanly to Eventide upper deck (z=-8.1m).
    q0 = quay_y_m
    gy0 = q0 + 2.85   # bridge floor level (~8.8m above waterline -> meets Eventide promenade deck!)
    gy1 = gy0 + 2.55  # bridge roof
    # Terminal stair tower legs & enclosure on quay
    for xx in (-15.8, -11.8):
        for zz in (-17.0, -13.5):
            mm.box(xx - 0.22, q0, zz - 0.22, xx + 0.22, gy1 + 0.2, zz + 0.22, 'metal', steel_uv, ao=0.85, scale=M)
    mm.box(-15.8, q0, -17.0, -11.8, gy0, -13.5, 'concrete', kit_uv(168, 164, 158), ao=0.85, scale=M)
    mm.box(-15.9, gy0, -17.2, -11.7, gy1 + 0.25, -13.3, 'metal', white_uv, ao=0.92, scale=M)
    # Elevated enclosed skybridge spanning z = -13.5m across quay & open water to ship promenade z = -8.0m
    mm.box(-15.2, gy0 - 0.28, -13.5, -12.4, gy0 + 0.05, -8.0, 'metal', steel_uv, ao=0.88, scale=M)
    mm.box(-15.3, gy1, -13.6, -12.3, gy1 + 0.22, -7.9, 'metal', roof_uv, ao=0.95, scale=M)
    # Lower side panels & continuous glazed viewing ribbon along both sides of gangway
    for xx in (-15.2, -12.5):
        mm.box(xx, gy0 + 0.05, -13.4, xx + 0.10, gy0 + 1.05, -8.0, 'metal', steel_uv, ao=0.90, scale=M)
        mm.box(xx + 0.02, gy0 + 1.05, -13.3, xx + 0.08, gy1 - 0.08, -8.1, 'glass', glass_uv, ao=1.0, scale=M)
        for zz in (-12.3, -11.0, -9.6):
            mm.box(xx - 0.02, gy0 + 1.0, zz - 0.05, xx + 0.12, gy1, zz + 0.05, 'metal', steel_uv, ao=0.9, scale=M)
    # Yellow safety dockside boarding apron rail at ship interface
    mm.box(-15.2, gy0 - 0.30, -8.15, -12.4, gy0 + 0.12, -7.85, 'gloss', yellow_uv, ao=0.95, scale=M)
    return mm


def ground_at(hght, size, x, z):
    side = size * 2 + 1
    u = x / S * 2.0
    v = z / S * 2.0
    iu = max(0, min(side - 2, int(math.floor(u))))
    iv = max(0, min(side - 2, int(math.floor(v))))
    fu, fv = u - iu, v - iv
    h00 = float(hght[iu, iv])
    h10 = float(hght[iu + 1, iv])
    h01 = float(hght[iu, iv + 1])
    h11 = float(hght[iu + 1, iv + 1])
    return (h00 * (1 - fu) + h10 * fu) * (1 - fv) + (h01 * (1 - fu) + h11 * fu) * fv


def refit_trc(old_trc, new_trc):
    raw = Path(old_trc).read_bytes()
    if raw[:8] != b'TRCITY01':
        raise ValueError('Not a TRCITY01 file')
    n_sec, size, chunk, first_prop, first_chunk, middle = struct.unpack_from('<6I', raw, 8)
    order = []
    sec = {}
    strides = {}
    for i in range(n_sec):
        tag, stride, at, sz = struct.unpack_from('<4sIQQ', raw, 32 + 24 * i)
        order.append(tag)
        sec[tag] = raw[at:at + sz]
        strides[tag] = stride

    names = sec[b'PNAM'].decode().split('\0')[:-1]
    mats_list = sec[b'MATS'].decode().split('\0')[:-1]
    mats = {n: i for i, n in enumerate(mats_list)}

    verts = np.frombuffer(sec[b'VERT'], VERT_DT).copy()
    indxs = np.frombuffer(sec[b'INDX'], '<u4').copy()
    meshes = np.frombuffer(sec[b'MESH'], MESH_DT).copy()
    things = np.frombuffer(sec[b'THNG'], THING_DT).copy()
    chunks = np.frombuffer(sec[b'CHNK'], CHNK_DT).copy()
    hght = np.frombuffer(sec[b'HGHT'], '<i2').reshape(size * 2 + 1, size * 2 + 1)
    lanes = np.frombuffer(sec[b'TLAN'], TLAN_DT)
    tpnts = np.frombuffer(sec[b'TPNT'], TPNT_DT)
    stops = np.frombuffer(sec[b'TSTP'], TSTP_DT)
    bays = np.frombuffer(sec[b'TBAY'], TBAY_DT).copy()
    wplcs = np.frombuffer(sec[b'WPLC'], WPLC_DT)

    # 1. Rear window W-notch fix on bus_double, bus_single, motorcoach (+ .body)
    n_wnotch = fix_rear_window_wnotch(meshes, verts, indxs, first_prop, names, mats)

    # 2. Append vehicle extras (steering wheels, fluorescent ceiling tubes, rear blind, underfloor, frames, livery)
    verts_list = [verts]
    indxs_list = [indxs]
    v_total = len(verts)
    i_total = len(indxs)

    bd_l0, bd_l1 = build_bus_double_extras(mats)
    bs_l0, bs_l1 = build_bus_single_extras(mats)
    mc_l0, mc_l1 = build_motorcoach_extras(mats)
    for base_name, (l0, l1) in (('bus_double', (bd_l0, bd_l1)),
                                ('bus_single', (bs_l0, bs_l1)),
                                ('motorcoach', (mc_l0, mc_l1))):
        for pname in (base_name, base_name + '.body'):
            if pname in names:
                mi = first_prop + names.index(pname)
                v_total, i_total = append_to_mesh(meshes, verts_list, indxs_list, v_total, i_total, mi, l0, l1)

    # 3. Harbour & ships: move container_ship & ferry clear of quay/railing, rebuild warps_0 & warps_10 cleanly
    prop_idx = {n: first_prop + i for i, n in enumerate(names)}
    moved_ships = 0
    for ship_name, warp_name, shift_m in (('container_ship', 'warps_0', 5.2), ('ferry', 'warps_10', 3.0)):
        if ship_name not in prop_idx:
            continue
        si_rows = np.flatnonzero(things['mesh'] == prop_idx[ship_name])
        if len(si_rows) == 0:
            continue
        row = int(si_rows[0])
        ang = int(things['yaw'][row]) * 2.0 * math.pi / 65536.0
        # Seaward (+z_local = (+sin(ang), -cos(ang)))
        dx = math.sin(ang) * shift_m * M
        dz = -math.cos(ang) * shift_m * M
        things['p'][row, 0] += dx
        things['p'][row, 2] += dz
        moved_ships += 1
        # Move associated warp prop by exact same delta and rebuild its mesh
        if warp_name in prop_idx:
            wi_rows = np.flatnonzero(things['mesh'] == prop_idx[warp_name])
            for wrow in wi_rows:
                things['p'][wrow, 0] += dx
                things['p'][wrow, 2] += dz
                water_y = float(things['p'][wrow, 1])
                quay_y_m = -water_y / M
                if ship_name == 'container_ship':
                    wmm = build_warps_container(mats, quay_y_m)
                else:
                    wmm = build_warps_ferry(mats, quay_y_m)
                v_total, i_total = replace_mesh(meshes, verts_list, indxs_list, v_total, i_total, prop_idx[warp_name], wmm)

    # 4. Nudge coaster 1.2m seaward away from quay wall & separate barge_hopper 2.0m from dredger
    if 'coaster' in prop_idx:
        for row in np.flatnonzero(things['mesh'] == prop_idx['coaster']):
            ang = int(things['yaw'][row]) * 2.0 * math.pi / 65536.0
            # Check which side of coaster is water (south = -v, i.e. +z_local)
            things['p'][row, 0] += math.sin(ang) * 1.2 * M
            things['p'][row, 2] += -math.cos(ang) * 1.2 * M
    if 'barge_hopper' in prop_idx and 'dredger' in prop_idx:
        dr_rows = np.flatnonzero(things['mesh'] == prop_idx['dredger'])
        bh_rows = np.flatnonzero(things['mesh'] == prop_idx['barge_hopper'])
        if len(dr_rows) and len(bh_rows):
            dx = float(things['p'][bh_rows[0], 0] - things['p'][dr_rows[0], 0])
            dz = float(things['p'][bh_rows[0], 2] - things['p'][dr_rows[0], 2])
            d = max(math.hypot(dx, dz), 1.0)
            things['p'][bh_rows[0], 0] += dx / d * 2.2 * M
            things['p'][bh_rows[0], 2] += dz / d * 2.2 * M

    # 5. Ground all straddle carriers onto the concrete container yard surface
    n_straddle = 0
    if 'straddle' in prop_idx:
        for row in np.flatnonzero(things['mesh'] == prop_idx['straddle']):
            gx = float(things['p'][row, 0])
            gz = float(things['p'][row, 2])
            things['p'][row, 1] = ground_at(hght, size, gx, gz) - 7.0
            n_straddle += 1

    # 6. Diversify Old Dock marina boats (replace uniform cloned yacht_sloops with varied craft, tints, scales & yaw jitter)
    n_olddock = 0
    if 'yacht_sloop' in prop_idx:
        alt_pool = [prop_idx[k] for k in ('yacht_cruiser', 'yacht_ketch', 'boat_tender', 'fish_crabber', 'boat_row') if k in prop_idx]
        tints = [
            rgb_u32(236, 234, 224), rgb_u32(28, 52, 92), rgb_u32(138, 36, 36),
            rgb_u32(34, 86, 62), rgb_u32(198, 134, 48), rgb_u32(42, 108, 118),
            rgb_u32(224, 214, 186), rgb_u32(58, 72, 96),
        ]
        sloop_mesh = prop_idx['yacht_sloop']
        od_rows = []
        for row in range(len(things)):
            if things['mesh'][row] != sloop_mesh:
                continue
            u, v = float(things['p'][row, 0]) / S, float(things['p'][row, 2]) / S
            if 316.0 <= u <= 360.0 and 236.0 <= v <= 268.0:
                od_rows.append(row)
        # Sort deterministically by position so output is stable across runs
        od_rows.sort(key=lambda r: (round(float(things['p'][r, 0]), 1), round(float(things['p'][r, 2]), 1)))
        for idx, row in enumerate(od_rows):
            if alt_pool and idx % 2 == 1:
                new_m = alt_pool[(idx // 2) % len(alt_pool)]
                things['mesh'][row] = new_m
            things['tint'][row] = tints[idx % len(tints)]
            # Subtle natural scale & mooring-line yaw jitter (+/- 3 deg)
            sc_mul = 0.92 + 0.04 * ((idx * 3) % 5)
            things['scale'][row] = int(round(4096 * sc_mul))
            jitter = int(((idx * 7) % 11 - 5) * 110)  # ~ +/- 3 deg
            things['yaw'][row] = (int(things['yaw'][row]) + jitter) & 65535
            n_olddock += 1

    # 7. Resolve lamp posts within 1.25m of town bus-stop poles (slide lamp 2.4m along kerb, never touch WPLC!)
    lamp_meshes = {first_prop + i for i, n in enumerate(names) if n.startswith('lamp_')}
    n_lamps = 0
    for st in stops:
        sx, sz = float(st['x']), float(st['z'])
        if sz < 0:
            continue
        pl = int(st['place'])
        if pl >= len(wplcs):
            continue
        pyaw = int(wplcs[pl]['yaw']) * 2.0 * math.pi / 65536.0
        # Along-kerb tangent (perpendicular to road-facing yaw)
        ux, uz = math.cos(pyaw), -math.sin(pyaw)
        for row in range(len(things)):
            if int(things['mesh'][row]) not in lamp_meshes:
                continue
            d = math.hypot(float(things['p'][row, 0]) - sx, float(things['p'][row, 2]) - sz) / M
            if d < 1.25:
                nx = float(things['p'][row, 0]) + ux * 2.4 * M
                nz = float(things['p'][row, 2]) + uz * 2.4 * M
                things['p'][row, 0] = nx
                things['p'][row, 2] = nz
                things['p'][row, 1] = ground_at(hght, size, nx, nz)
                n_lamps += 1

    # 8. Turn backwards benches near bus stops to face the road (matching stop WPLC.yaw)
    bench_meshes = {first_prop + i for i, n in enumerate(names) if 'bench' in n}
    n_benches = 0
    for row in range(len(things)):
        if int(things['mesh'][row]) not in bench_meshes:
            continue
        bx, bz = float(things['p'][row, 0]), float(things['p'][row, 2])
        for st in stops:
            if float(st['z']) < 0 or int(st['place']) >= len(wplcs):
                continue
            d = math.hypot(bx - float(st['x']), bz - float(st['z'])) / M
            if d < 12.0:
                pyaw = int(wplcs[st['place']]['yaw']) * 360.0 / 65536.0
                byaw = int(things['yaw'][row]) * 360.0 / 65536.0
                diff = (byaw - pyaw + 180.0) % 360.0 - 180.0
                if abs(diff) > 110.0:
                    things['yaw'][row] = (int(things['yaw'][row]) + 32768) & 65535
                    n_benches += 1
                break

    # 9. Add town taxi ranks (TBAY kind=2 Stand) at Station Square, Market Square, and Seafront
    existing_stand_lanes = {int(b['lane']) for b in bays if b['kind'] == 2}
    stop_lanes = {int(st['lane']) for st in stops}
    rank_targets = [
        ('Station Sq', 248.0, 272.0, 368.0, 395.0),
        ('Market Sq',  220.0, 255.0, 270.0, 310.0),
        ('Seafront',   290.0, 326.0, 84.0,  112.0),
    ]
    new_bays = []
    for label, u0, u1, v0, v1 in rank_targets:
        best_lane, best_score = -1, -1e9
        for li, l in enumerate(lanes):
            if l['kind'] != 0 or l['left'] >= 0 or (l['flags'] & 64):
                continue
            if li in existing_stand_lanes or float(l['length']) < 38.0 * M:
                continue
            pts = tpnts[l['first']:l['first'] + l['count']]
            mx = float(pts[len(pts) // 2]['x']) / S
            mz = float(pts[len(pts) // 2]['z']) / S
            if not (u0 <= mx <= u1 and v0 <= mz <= v1):
                continue
            # Prefer kerbside lanes without bus stops and with wide kerb margin
            has_stop = 1 if li in stop_lanes else 0
            has_bay = 1 if any(b['lane'] == li for b in bays) else 0
            score = float(l['kerb']) / M * 2.0 - has_stop * 5.0 - has_bay * 3.0 + min(float(l['length']) / M, 90.0) * 0.05
            if score > best_score:
                best_score = score
                best_lane = li
        if best_lane >= 0:
            l = lanes[best_lane]
            # Place 3 sequential taxi bays along mid-lane, clear of ends and any bus stop on the same lane
            off = min(max(float(l['kerb']) - 1.05 * M, 0.35 * M), 1.65 * M)
            base_s = max(14.0 * M, float(l['length']) * 0.38)
            if base_s + 21.0 * M > float(l['length']) - 8.0 * M:
                base_s = max(10.0 * M, float(l['length']) - 28.0 * M)
            for k in range(3):
                b = np.zeros((), TBAY_DT)
                b['s'] = base_s + k * 7.0 * M
                b['off'] = off
                b['length'] = 5.4 * M
                b['lane'] = best_lane
                b['kind'] = 2  # Stand (taxi rank)
                b['zone'] = l['zone']
                new_bays.append(b)
    if new_bays:
        bays = np.concatenate([bays, np.array(new_bays, TBAY_DT)])

    # 10. Re-sort THNG by chunk & refresh CHNK things ranges + pad (matches pack.py:258-295)
    n_chunks = size // chunk
    cu = np.clip((things['p'][:, 0] / S / chunk).astype(int), 0, n_chunks - 1)
    cv = np.clip((things['p'][:, 2] / S / chunk).astype(int), 0, n_chunks - 1)
    tc = cu * n_chunks + cv
    sort_idx = np.argsort(tc, kind='stable')
    things = things[sort_idx]
    tc = tc[sort_idx]

    turn = things['yaw'].astype(float) * (math.tau / 65536.0)
    sc_th = things['scale'].astype(float) / 4096.0
    mc = meshes['c'][things['mesh']] * sc_th[:, None]
    at_ = things['p'] + np.stack([
        np.cos(turn) * mc[:, 0] + np.sin(turn) * mc[:, 2],
        mc[:, 1],
        np.sin(turn) * mc[:, 0] - np.cos(turn) * mc[:, 2],
    ], 1)
    out_ = meshes['r'][things['mesh']] * sc_th
    for k in range(n_chunks * n_chunks):
        a, b = np.searchsorted(tc, [k, k + 1])
        chunks['things'][k] = (a, b - a)
        if b > a:
            c_pos = chunks['c'][k]
            c_rad = float(chunks['r'][k])
            pad = float((np.linalg.norm(at_[a:b] - c_pos, axis=1) + out_[a:b]).max() - c_rad)
            chunks['pad'][k] = max(0, int(math.ceil(pad)))
        else:
            chunks['pad'][k] = 0

    # Assemble final VERT & INDX arrays
    final_verts = np.concatenate(verts_list)
    final_indxs = np.concatenate(indxs_list)

    # Replace modified sections (WPLC is untouched byte-for-byte!)
    sec[b'VERT'] = final_verts.tobytes()
    sec[b'INDX'] = final_indxs.tobytes()
    sec[b'MESH'] = meshes.tobytes()
    sec[b'THNG'] = things.tobytes()
    sec[b'CHNK'] = chunks.tobytes()
    sec[b'TBAY'] = bays.tobytes()

    head_bytes = struct.pack('<8s6I', b'TRCITY01', len(order), size, chunk, first_prop, first_chunk, middle)
    table, body = b'', []
    pos = len(head_bytes) + 24 * len(order)
    for tag in order:
        blob = sec[tag]
        pos = (pos + 15) & ~15
        table += struct.pack('<4sIQQ', tag, strides[tag], pos, len(blob))
        body.append((pos, blob))
        pos += len(blob)

    Path(new_trc).parent.mkdir(parents=True, exist_ok=True)
    with open(new_trc, 'wb') as f:
        f.write(head_bytes + table)
        for p, blob in body:
            f.write(b'\0' * (p - f.tell()))
            f.write(blob)

    print(f"fit_s_buses city.trc: wnotch={n_wnotch} ships={moved_ships} straddle={n_straddle} "
          f"olddock={n_olddock} lamps={n_lamps} benches={n_benches} taxi_bays=+{len(new_bays)} "
          f"verts={len(final_verts)} size={pos // 1048576}MB")


# ================================================================================================
# Part 2: Pure-NumPy BC7 Mode 6 encoder + Bespoke 1997 Kingsmere Posters & Landscape Bus Adverts
# ================================================================================================
def load_font(size, bold=True, serif=False):
    base = Path('C:/Windows/Fonts')
    if serif:
        cands = ['georgiab.ttf', 'timesbd.ttf', 'palab.ttf', 'cambriab.ttf', 'georgia.ttf']
    elif bold:
        cands = ['arialbd.ttf', 'trebucbd.ttf', 'impact.ttf', 'GILB____.TTF', 'ROCKB.TTF']
    else:
        cands = ['arial.ttf', 'trebuc.ttf', 'calibri.ttf', 'georgia.ttf']
    for name in cands:
        p = base / name
        if p.exists():
            return ImageFont.truetype(str(p), size)
    return ImageFont.load_default()


def fit_text(draw, text, max_w, max_h, start_sz, bold=True, serif=False, multiline=False):
    sz = start_sz
    while sz > 10:
        f = load_font(sz, bold=bold, serif=serif)
        bb = draw.multiline_textbbox((0, 0), text, font=f, align='center', spacing=2) if multiline else draw.textbbox((0, 0), text, font=f)
        if (bb[2] - bb[0]) <= max_w and (bb[3] - bb[1]) <= max_h:
            return f, bb
        sz -= 2
    f = load_font(10, bold=bold, serif=serif)
    bb = draw.multiline_textbbox((0, 0), text, font=f, align='center', spacing=2) if multiline else draw.textbbox((0, 0), text, font=f)
    return f, bb


def draw_portrait_poster(idx, title, sub, bg, fg, acc, art_kind):
    """Crisp 256x384 illustrated 1997 Kingsmere portrait poster (cells 0..15)."""
    w, h = 256, 384
    im = Image.new('RGB', (w, h), bg)
    d = ImageDraw.Draw(im)
    # Border trim
    d.rectangle([8, 8, w - 9, h - 9], outline=acc, width=3)
    # Illustrated centerpiece in middle band y=126..326
    cy = 226
    if art_kind == 'sax':
        # Jazz brass trumpet/sax silhouette & sound rings
        for r in (78, 56, 36):
            d.ellipse([w // 2 - r, cy - r, w // 2 + r, cy + r], outline=acc, width=3)
        d.polygon([(92, 168), (118, 168), (124, 272), (168, 250), (178, 266), (118, 298), (94, 286)], fill=acc)
        d.ellipse([152, 232, 194, 274], fill=fg)
    elif art_kind == 'ferry':
        # Night Star Ferry over dark sea waves + moon + stars
        d.rectangle([12, 258, w - 12, 330], fill=(16, 40, 74))
        for k in range(4):
            y = 268 + k * 15
            d.line([(16, y), (w - 16, y)], fill=(70, 128, 178), width=3)
        d.ellipse([186, 134, 224, 172], fill=(246, 228, 152))
        d.polygon([(36, 258), (220, 258), (206, 232), (48, 232)], fill=(22, 36, 62))
        d.rectangle([58, 198, 192, 232], fill=(242, 240, 232))
        for wx in range(66, 184, 16):
            d.rectangle([wx, 206, wx + 10, 220], fill=(248, 212, 102))
        d.rectangle([114, 170, 136, 198], fill=acc)
    elif art_kind == 'tent':
        # Circus striped big top
        d.polygon([(24, 296), (128, 152), (232, 296)], fill=fg)
        for k in (-3, -1, 1, 3):
            d.polygon([(128, 152), (128 + k * 24, 296), (128 + (k + 1) * 24, 296)], fill=acc)
        d.rectangle([24, 296, 232, 326], fill=acc)
        d.polygon([(108, 326), (128, 272), (148, 326)], fill=(22, 18, 24))
    elif art_kind == 'cola':
        # Orbit fizzy bottle & rings
        d.ellipse([48, 150, 208, 310], outline=acc, width=6)
        d.rounded_rectangle([104, 180, 152, 306], radius=16, fill=fg)
        d.rectangle([116, 152, 140, 184], fill=fg)
        d.rectangle([104, 222, 152, 260], fill=acc)
    elif art_kind == 'runner':
        # Mere Marathon ribbon & rising sun
        d.ellipse([64, 164, 192, 292], fill=acc)
        d.rectangle([14, 254, w - 14, 328], fill=bg)
        for k in range(3):
            d.line([(20, 268 + k * 18), (w - 20, 268 + k * 18)], fill=fg, width=5)
        d.ellipse([114, 182, 140, 208], fill=bg)
        d.line([(126, 208), (118, 244), (92, 272)], fill=bg, width=8)
        d.line([(118, 244), (154, 266)], fill=bg, width=8)
        d.line([(124, 218), (158, 206)], fill=bg, width=7)
    elif art_kind == 'organ':
        # Minster organ pipes in cathedral arch
        d.pieslice([42, 140, 214, 312], 180, 360, fill=(38, 28, 24))
        heights = [110, 134, 156, 174, 156, 134, 110]
        for k, ph in enumerate(heights):
            px = 58 + k * 21
            d.rectangle([px, 316 - ph, px + 14, 316], fill=acc, outline=fg, width=1)
    elif art_kind == 'tram':
        # Vintage Kingsmere tram front elevation
        d.rounded_rectangle([62, 156, 194, 304], radius=14, fill=acc, outline=fg, width=3)
        d.rectangle([74, 172, 182, 228], fill=(32, 48, 66))
        d.line([(128, 172), (128, 228)], fill=acc, width=4)
        d.ellipse([112, 254, 144, 286], fill=(252, 242, 180))
        d.line([(128, 134), (128, 156)], fill=fg, width=4)
        d.line([(36, 312), (220, 312)], fill=fg, width=4)
    elif art_kind == 'rail':
        # Halcyon rail coastal bridge & express train
        d.rectangle([16, 242, w - 16, 268], fill=acc)
        for ax in range(36, 220, 44):
            d.pieslice([ax, 260, ax + 36, 326], 180, 360, fill=bg)
        d.rounded_rectangle([30, 210, 226, 242], radius=8, fill=fg)
        for wx in range(42, 210, 24):
            d.rectangle([wx, 218, wx + 16, 232], fill=(242, 216, 120))
    elif art_kind == 'football':
        # Kingsmere Rovers club crest & stripes
        d.polygon([(56, 154), (200, 154), (200, 246), (128, 314), (56, 246)], fill=fg, outline=acc, width=4)
        for sx in (84, 120, 156):
            d.rectangle([sx, 158, sx + 18, 252], fill=acc)
        d.ellipse([100, 206, 156, 262], fill=(246, 244, 236), outline=(24, 24, 28), width=3)
    elif art_kind == 'bistro':
        # Blue Door Bistro arched door & candle plate
        d.rectangle([72, 160, 184, 316], fill=(28, 62, 114), outline=acc, width=4)
        d.ellipse([90, 198, 166, 274], fill=fg)
        d.ellipse([102, 210, 154, 262], outline=acc, width=3)
    elif art_kind == 'cat':
        # Admiral the missing cat silhouette
        d.ellipse([78, 178, 178, 272], fill=fg)
        d.polygon([(82, 196), (92, 146), (118, 182)], fill=fg)
        d.polygon([(174, 196), (164, 146), (138, 182)], fill=fg)
        d.ellipse([102, 210, 118, 226], fill=acc)
        d.ellipse([138, 210, 154, 226], fill=acc)
        d.polygon([(122, 234), (134, 234), (128, 244)], fill=acc)
    elif art_kind == 'lamp':
        # Fenwicke's Brighter Homes table lamp
        d.polygon([(62, 238), (92, 160), (164, 160), (194, 238)], fill=acc, outline=fg, width=3)
        d.rectangle([118, 238, 138, 296], fill=fg)
        d.rounded_rectangle([84, 294, 172, 314], radius=6, fill=fg)
    elif art_kind == 'wave':
        # Tide Warning breaking wave & quay bollard
        for k in range(4):
            y = 224 + k * 24
            pts = [(14, y)] + [(x, y - 14 * math.sin(x * 0.045 + k)) for x in range(14, w - 10, 12)] + [(w - 14, 326), (14, 326)]
            col = acc if k % 2 == 0 else fg
            d.polygon(pts, fill=col)
    elif art_kind == 'whale':
        # Museum of Kingsmere whale silhouette
        d.ellipse([36, 192, 206, 276], fill=acc)
        d.polygon([(188, 232), (232, 184), (224, 232), (236, 274)], fill=acc)
        d.ellipse([66, 218, 78, 230], fill=bg)
    elif art_kind == 'vinyl':
        # Electro Nite Warehouse 9 spinning vinyl
        d.ellipse([48, 152, 208, 312], fill=(22, 22, 26), outline=acc, width=4)
        for r in (66, 52, 38):
            d.ellipse([128 - r, 232 - r, 128 + r, 232 + r], outline=(58, 58, 66), width=1)
        d.ellipse([104, 208, 152, 256], fill=acc)
        d.ellipse([122, 226, 134, 238], fill=bg)
    else:
        # Tandem Cycles bicycle wheels & diamond frame
        d.ellipse([32, 228, 108, 304], outline=acc, width=6)
        d.ellipse([148, 228, 224, 304], outline=acc, width=6)
        d.line([(70, 266), (118, 200), (174, 200), (186, 266), (122, 266), (70, 266)], fill=fg, width=5)
        d.line([(118, 200), (122, 266)], fill=fg, width=5)

    # Top title banner
    f_big, bb = fit_text(d, title, w - 32, 104, 48, bold=True, serif=(idx % 2 == 0), multiline=True)
    tx = (w - (bb[2] - bb[0])) / 2 - bb[0]
    ty = 20 - bb[1]
    d.multiline_text((tx + 2, ty + 2), title, font=f_big, fill=(10, 10, 12), align='center', spacing=2)
    d.multiline_text((tx, ty), title, font=f_big, fill=fg, align='center', spacing=2)

    # Bottom caption strip
    d.rectangle([10, h - 52, w - 10, h - 10], fill=(max(0, bg[0] // 3), max(0, bg[1] // 3), max(0, bg[2] // 3)))
    f_sub, bbs = fit_text(d, sub, w - 28, 30, 19, bold=True, serif=False)
    d.text(((w - (bbs[2] - bbs[0])) / 2 - bbs[0], h - 38 - bbs[1] / 2), sub, font=f_sub, fill=(246, 242, 228))
    return im


def draw_landscape_bus_advert(idx, brand, headline, tag, bg, accent, ink, icon):
    """Author a crisp 1997 British bus-side advert natively at 592x256 (exact 2.31:1 ratio matching 1200x520mm bus panel!),
    then resize to 256x384 cell so the bus quad stretches it back to razor-sharp 1:1 aspect ratio."""
    W, H = 592, 256
    im = Image.new('RGB', (W, H), bg)
    d = ImageDraw.Draw(im)

    # Clean period graphic layout: left/right illustrated panel + bold typographic block
    left_art = (idx % 2 == 0)
    # Subtle tonal band & pinstripe border
    d.rectangle([0, 0, W - 1, H - 1], outline=accent, width=6)
    d.rectangle([10, 10, W - 11, H - 11], outline=ink, width=2)

    ax0, ax1 = (16, 214) if left_art else (W - 214, W - 16)
    tx0, tx1 = (232, W - 22) if left_art else (24, W - 230)
    # Illustrated badge panel background
    panel_bg = (max(0, bg[0] - 20), max(0, bg[1] - 20), max(0, bg[2] - 20))
    d.rounded_rectangle([ax0, 18, ax1, H - 18], radius=14, fill=panel_bg, outline=accent, width=3)
    cx, cy = (ax0 + ax1) // 2, H // 2

    if icon == 'ferry':
        d.rectangle([ax0 + 8, cy + 28, ax1 - 8, H - 24], fill=(18, 52, 92))
        d.polygon([(ax0 + 20, cy + 32), (ax1 - 20, cy + 32), (ax1 - 30, cy + 6), (ax0 + 28, cy + 6)], fill=(20, 32, 58))
        d.rectangle([ax0 + 36, cy - 26, ax1 - 36, cy + 6], fill=(244, 242, 234))
        for wx in range(ax0 + 44, ax1 - 44, 18):
            d.rectangle([wx, cy - 18, wx + 11, cy - 6], fill=(250, 214, 96))
        d.rectangle([cx - 14, cy - 52, cx + 14, cy - 26], fill=accent)
        d.ellipse([ax1 - 48, 30, ax1 - 20, 58], fill=(248, 232, 152))
    elif icon == 'football':
        d.polygon([(cx - 56, 40), (cx + 56, 40), (cx + 56, 148), (cx, 218), (cx - 56, 148)], fill=ink, outline=accent, width=4)
        for sx in (cx - 32, cx - 8, cx + 16):
            d.rectangle([sx, 44, sx + 14, 150], fill=accent)
        d.ellipse([cx - 24, 106, cx + 24, 154], fill=(248, 246, 238), outline=(24, 24, 28), width=3)
    elif icon == 'loaf':
        # Pennington Bakers crusty bloomer & wheat sheaf
        d.rounded_rectangle([cx - 66, cy - 14, cx + 66, cy + 50], radius=28, fill=(214, 146, 62), outline=(128, 72, 24), width=4)
        for sx in (cx - 36, cx - 8, cx + 20):
            d.line([(sx, cy - 8), (sx + 16, cy + 28)], fill=(244, 210, 142), width=5)
        d.line([(cx - 46, cy - 56), (cx + 46, cy - 56)], fill=accent, width=4)
        d.ellipse([cx - 12, cy - 72, cx + 12, cy - 40], fill=accent)
    elif icon == 'milk':
        # Fernley Dairy glass pint bottles
        for dx, cap in ((-34, (190, 38, 34)), (0, (36, 98, 174)), (34, (44, 134, 72))):
            d.rounded_rectangle([cx + dx - 14, cy - 14, cx + dx + 14, cy + 68], radius=8, fill=(246, 246, 240), outline=(140, 154, 168), width=2)
            d.rectangle([cx + dx - 8, cy - 46, cx + dx + 8, cy - 12], fill=(246, 246, 240))
            d.rectangle([cx + dx - 9, cy - 54, cx + dx + 9, cy - 44], fill=cap)
    elif icon == 'cinema':
        # Sovereign Cinema film reel & marquee star
        d.ellipse([cx - 62, cy - 62, cx + 62, cy + 62], fill=(28, 28, 34), outline=accent, width=5)
        for a in range(0, 360, 60):
            rx = cx + int(34 * math.cos(math.radians(a)))
            ry = cy + int(34 * math.sin(math.radians(a)))
            d.ellipse([rx - 14, ry - 14, rx + 14, ry + 14], fill=panel_bg)
        d.ellipse([cx - 14, cy - 14, cx + 14, cy + 14], fill=accent)
    elif icon == 'record':
        # Mere Records LP & sleeve
        d.rectangle([cx - 66, cy - 56, cx + 22, cy + 56], fill=accent, outline=ink, width=3)
        d.ellipse([cx - 14, cy - 56, cx + 76, cy + 56], fill=(20, 20, 24), outline=(72, 72, 80), width=2)
        d.ellipse([cx + 16, cy - 22, cx + 46, cy + 22], fill=ink)
    elif icon == 'bank':
        # Kingsmere Savings Bank classical portico
        d.polygon([(cx - 68, cy - 26), (cx, cy - 72), (cx + 68, cy - 26)], fill=accent)
        d.rectangle([cx - 66, cy - 26, cx + 66, cy - 14], fill=ink)
        for px in (cx - 48, cx - 18, cx + 12, cx + 42):
            d.rectangle([px, cy - 14, px + 12, cy + 50], fill=ink)
        d.rectangle([cx - 68, cy + 50, cx + 68, cy + 64], fill=accent)
    elif icon == 'travel':
        # Fairweather Travel sun & compass rose
        d.ellipse([cx - 56, cy - 56, cx + 56, cy + 56], outline=accent, width=4)
        d.polygon([(cx, cy - 68), (cx + 14, cy), (cx, cy + 68), (cx - 14, cy)], fill=accent)
        d.polygon([(cx - 68, cy), (cx, cy - 14), (cx + 68, cy), (cx, cy + 14)], fill=ink)
        d.ellipse([cx - 12, cy - 12, cx + 12, cy + 12], fill=bg)
    elif icon == 'museum':
        # Museum of Kingsmere whale & ammonite shell
        d.ellipse([cx - 68, cy - 30, cx + 46, cy + 40], fill=accent)
        d.polygon([(cx + 34, cy + 6), (cx + 72, cy - 32), (cx + 66, cy + 6), (cx + 74, cy + 44)], fill=accent)
        d.ellipse([cx - 46, cy - 8, cx - 34, cy + 4], fill=panel_bg)
    elif icon == 'store':
        # Fenwicke's Dept Store grand awning & shopping bag
        d.rectangle([cx - 50, cy - 26, cx + 50, cy + 66], fill=accent, outline=ink, width=3)
        d.arc([cx - 24, cy - 62, cx + 24, cy - 4], 180, 360, fill=ink, width=5)
        d.text((cx - 14, cy - 4), 'F', font=load_font(56, bold=True, serif=True), fill=bg)
    elif icon == 'bike':
        # Tandem Cycles road bike
        d.ellipse([cx - 72, cy - 4, cx - 12, cy + 56], outline=accent, width=6)
        d.ellipse([cx + 12, cy - 4, cx + 72, cy + 56], outline=accent, width=6)
        d.line([(cx - 42, cy + 26), (cx - 8, cy - 32), (cx + 34, cy - 32), (cx + 42, cy + 26), (cx - 4, cy + 26), (cx - 42, cy + 26)], fill=ink, width=5)
        d.line([(cx - 8, cy - 32), (cx - 4, cy + 26)], fill=ink, width=5)
    elif icon == 'bistro':
        # Blue Door Bistro cloche & wine glass
        d.pieslice([cx - 64, cy - 34, cx + 64, cy + 70], 180, 360, fill=accent, outline=ink, width=3)
        d.ellipse([cx - 10, cy - 48, cx + 10, cy - 28], fill=ink)
        d.rectangle([cx - 72, cy + 16, cx + 72, cy + 28], fill=ink)
    elif icon == 'radio':
        # Portside Radio 98.4 FM broadcast mast & waves
        d.polygon([(cx - 22, cy + 68), (cx, cy - 52), (cx + 22, cy + 68)], outline=ink, width=4)
        for r in (28, 48, 68):
            d.arc([cx - r, cy - 52 - r, cx + r, cy - 52 + r], 315, 45, fill=accent, width=4)
            d.arc([cx - r, cy - 52 - r, cx + r, cy - 52 + r], 135, 225, fill=accent, width=4)
    elif icon == 'bus':
        # Kingsmere Transport double-decker rover ticket
        d.rounded_rectangle([cx - 66, cy - 54, cx + 66, cy + 48], radius=12, fill=accent, outline=ink, width=3)
        d.rectangle([cx - 56, cy - 42, cx + 56, cy - 10], fill=(32, 48, 66))
        d.rectangle([cx - 56, cy + 4, cx + 56, cy + 32], fill=(32, 48, 66))
        d.rectangle([cx - 64, cy - 6, cx + 64, cy + 4], fill=ink)
        d.ellipse([cx - 48, cy + 34, cx - 22, cy + 60], fill=(24, 24, 26))
        d.ellipse([cx + 22, cy + 34, cx + 48, cy + 60], fill=(24, 24, 26))
    elif icon == 'tea':
        # Minster Tea Rooms steaming teacup
        d.pieslice([cx - 52, cy - 20, cx + 44, cy + 66], 0, 180, fill=ink)
        d.rectangle([cx - 52, cy - 20, cx + 44, cy + 26], fill=ink)
        d.arc([cx + 28, cy - 10, cx + 64, cy + 34], 270, 90, fill=ink, width=7)
        d.rectangle([cx - 64, cy + 56, cx + 58, cy + 68], fill=accent)
        for sx in (cx - 22, cx, cx + 22):
            d.line([(sx, cy - 30), (sx + 6, cy - 56)], fill=accent, width=4)
    else:
        # Harcourt & Sons tailor scissors / crest
        d.ellipse([cx - 52, cy - 52, cx + 52, cy + 52], outline=accent, width=5)
        d.line([(cx - 44, cy - 36), (cx + 44, cy + 36)], fill=ink, width=6)
        d.line([(cx + 44, cy - 36), (cx - 44, cy + 36)], fill=ink, width=6)
        d.ellipse([cx - 16, cy - 16, cx + 16, cy + 16], fill=accent)

    # Typography block in [tx0 .. tx1]
    tw = tx1 - tx0
    # Brand strapline bar at top
    d.rounded_rectangle([tx0, 22, tx1, 64], radius=6, fill=accent)
    f_br, bb_br = fit_text(d, brand, tw - 16, 30, 24, bold=True, serif=False)
    br_col = (20, 20, 24) if sum(accent) > 420 else (248, 246, 238)
    d.text((tx0 + (tw - (bb_br[2] - bb_br[0])) / 2 - bb_br[0], 43 - (bb_br[3] - bb_br[1]) / 2 - bb_br[1]), brand, font=f_br, fill=br_col)

    # Main bold headline
    f_hd, bb_hd = fit_text(d, headline, tw - 8, 108, 52, bold=True, serif=(idx % 3 == 0), multiline=True)
    hx = tx0 + (tw - (bb_hd[2] - bb_hd[0])) / 2 - bb_hd[0]
    hy = 128 - (bb_hd[3] - bb_hd[1]) / 2 - bb_hd[1]
    d.multiline_text((hx + 2, hy + 2), headline, font=f_hd, fill=(10, 10, 14), align='center', spacing=4)
    d.multiline_text((hx, hy), headline, font=f_hd, fill=ink, align='center', spacing=4)

    # Bottom footer tag
    d.line([(tx0 + 8, 196), (tx1 - 8, 196)], fill=accent, width=2)
    f_tg, bb_tg = fit_text(d, tag, tw - 12, 34, 22, bold=False, serif=False)
    d.text((tx0 + (tw - (bb_tg[2] - bb_tg[0])) / 2 - bb_tg[0], 218 - (bb_tg[3] - bb_tg[1]) / 2 - bb_tg[1]), tag, font=f_tg, fill=ink)

    # Subtle paper grain
    arr = np.asarray(im, np.float32)
    rng = np.random.default_rng(100 + idx)
    grain = rng.uniform(-5.0, 5.0, (H // 2, W // 2, 1)).astype(np.float32)
    grain = np.repeat(np.repeat(grain, 2, axis=0), 2, axis=1)
    arr = np.clip(arr + grain, 0, 255).astype(np.uint8)
    # Resize 592x256 -> 256x384 cell (compensates exactly for 2.31:1 bus advert quad!)
    return Image.fromarray(arr).resize((256, 384), Image.Resampling.LANCZOS)


def build_posters_atlas():
    """2048x1536 atlas: cells 0..15 crisp portrait posters (words|29 fixed), cells 16..31 landscape bus-side adverts."""
    atlas = Image.new('RGB', (2048, 1536), (48, 44, 40))

    portrait_specs = [
        ('KINGSMERE\nJAZZ',      'Assembly Rooms  Fridays',         (20, 32, 62),   (246, 238, 214), (236, 174, 58),  'sax'),
        ('SAIL\nTONIGHT',        'Night Star Ferries from the Docks',(18, 34, 68),  (248, 244, 232), (232, 168, 52),  'ferry'),
        ('CIRCUS\nZARELLI',      "Queen's Park  All Week",          (138, 30, 32),  (250, 242, 216), (238, 192, 66),  'tent'),
        ('ORBIT\nCOLA',          'The cola with a pull',            (164, 34, 38),  (248, 244, 234), (242, 200, 64),  'cola'),
        ('MERE\nMARATHON',       'Sunday 8 am  Seafront',           (24, 78, 76),   (246, 244, 234), (240, 146, 68),  'runner'),
        ('MINSTER\nORGAN',       'Recitals at One',                 (64, 28, 38),   (248, 236, 210), (228, 178, 72),  'organ'),
        ('THE LAST\nTRAM',       'A film by I. Vance',              (28, 36, 48),   (244, 236, 216), (218, 154, 52),  'tram'),
        ('HALCYON',              'Holidays by Rail',                (26, 74, 98),   (248, 244, 234), (238, 184, 62),  'rail'),
        ('KINGSMERE\nROVERS',    'v Port Athletic  Sat 3pm',        (20, 44, 86),   (246, 246, 242), (216, 44, 40),   'football'),
        ('DINE OUT',             'Blue Door Bistro  High St',       (236, 228, 208),(26, 52, 98),    (198, 62, 42),   'bistro'),
        ('LOST:\nONE CAT',       'Answers to Admiral',              (238, 224, 182),(34, 30, 28),    (184, 54, 36),   'cat'),
        ('BRIGHTER\nHOMES',      "Fenwicke's Summer Sale",          (30, 82, 64),   (248, 242, 224), (236, 186, 68),  'lamp'),
        ('TIDE\nWARNING',        'Mind the Quay Steps',             (24, 48, 78),   (244, 242, 232), (230, 166, 46),  'wave'),
        ('GIANTS OF\nTHE DEEP',  'Museum of Kingsmere',             (18, 54, 74),   (244, 242, 234), (112, 194, 198), 'whale'),
        ('ELECTRO\nNITE',        'Warehouse 9  Dock Rd',            (52, 24, 68),   (248, 236, 246), (236, 98, 146),  'vinyl'),
        ('PEDAL\nKINGSMERE',     'Tandem Cycles  Mercer Rd',        (234, 188, 66), (26, 28, 34),    (174, 42, 34),   'bike'),
    ]
    for i, spec in enumerate(portrait_specs):
        cell = draw_portrait_poster(i, *spec)
        atlas.paste(cell, ((i % 8) * 256, (i // 8) * 384))

    bus_specs = [
        ('NIGHT STAR FERRIES',   'SAIL TONIGHT',          'Daily sailings from Kingsmere Docks', (18, 36, 72),   (236, 178, 56), (248, 246, 238), 'ferry'),
        ('KINGSMERE ROVERS FC',  'MATCHDAY AT THE PARK',  'Saturday 3pm  Kids go half price',    (22, 48, 92),   (214, 46, 42),  (248, 248, 244), 'football'),
        ('PENNINGTON BAKERS',    'FRESH EVERY DAWN',      'Crusty loaves & cakes  Cheap St',     (236, 224, 194),(156, 72, 30),  (48, 32, 22),    'loaf'),
        ('FERNLEY DAIRY',        'TO YOUR DOORSTEP',      'Cold pintas since 1954  Order now',   (24, 78, 128),  (242, 206, 72), (248, 248, 244), 'milk'),
        ('SOVEREIGN CINEMA',     'NOW SHOWING',           'Evening shows 6.30 & 8.45  High St',  (92, 22, 28),   (236, 186, 68), (250, 244, 230), 'cinema'),
        ('MERE RECORDS',         'VINYL  TAPES  CD',      'New releases every Monday  Square',   (28, 28, 34),   (230, 82, 46),  (246, 242, 230), 'record'),
        ('KINGSMERE SAVINGS',    'LOCAL & DEPENDABLE',    'Open Saturday mornings  Market Sq',   (22, 66, 54),   (224, 182, 72), (246, 244, 234), 'bank'),
        ('FAIRWEATHER TRAVEL',   'COAST & CONTINENT',     'Coach & ferry breaks  Station Pde',   (24, 86, 108),  (242, 168, 54), (248, 246, 238), 'travel'),
        ('MUSEUM OF KINGSMERE',  'GIANTS OF THE DEEP',    'Open Tue-Sun  Free admission',        (20, 52, 72),   (112, 198, 196),(244, 244, 236), 'museum'),
        ("FENWICKE'S STORE",     'AUTUMN HOME SALE',      'Three floors of quality  High St',    (128, 36, 40),  (238, 212, 144),(250, 246, 236), 'store'),
        ('TANDEM CYCLES',        'RIDE THE SEAFRONT',     'Sales  repairs & hire  Mercer Rd',    (234, 188, 62), (176, 42, 34),  (26, 28, 34),    'bike'),
        ('BLUE DOOR BISTRO',     'SUPPER BY THE QUAY',    'Two courses £9.95  Book ahead',       (236, 230, 214),(28, 62, 114),  (32, 34, 42),    'bistro'),
        ('PORTSIDE RADIO 98.4',  'KINGSMERE LIVE',        'Local news  weather & travel on 98.4',(54, 26, 74),   (240, 148, 56), (248, 242, 236), 'radio'),
        ('KINGSMERE TRANSPORT',  'DAY ROVER TICKET',      'Unlimited town buses  Routes 4 11 27 36',(26, 76, 50),(234, 198, 86), (248, 246, 236), 'bus'),
        ('MINSTER TEA ROOMS',    'CREAM TEAS DAILY',      'Beside the Minster Green since 1961', (240, 232, 216),(132, 56, 62),  (42, 34, 34),    'tea'),
        ('HARCOURT & SONS',      'BESPKE TAILORING',      'Quality menswear  Market Parade',     (34, 42, 56),   (216, 176, 86), (244, 240, 228), 'tailor'),
    ]
    # Fix typo in last entry cleanly
    bus_specs[-1] = ('HARCOURT & SONS', 'BESPOKE TAILORING', 'Quality menswear  Market Parade', (34, 42, 56), (216, 176, 86), (244, 240, 228), 'tailor')
    for i, spec in enumerate(bus_specs):
        cell = draw_landscape_bus_advert(i, *spec)
        ci = 16 + i
        atlas.paste(cell, ((ci % 8) * 256, (ci // 8) * 384))
    return atlas


def encode_bc7_mode6(img_rgb):
    """Fast vectorized pure-NumPy BC7 Mode 6 encoder (GL_COMPRESSED_SRGB_ALPHA_BPTC_UNORM, opaque alpha=255)."""
    arr = np.asarray(img_rgb.convert('RGB'), dtype=np.float32)
    h, w, _ = arr.shape
    # Pad to multiple of 4 if needed
    ph = ((h + 3) // 4) * 4
    pw = ((w + 3) // 4) * 4
    if ph != h or pw != w:
        pad = np.zeros((ph, pw, 3), dtype=np.float32)
        pad[:h, :w] = arr
        pad[h:, :w] = arr[-1:, :]
        pad[:, w:] = pad[:, w - 1:w]
        arr = pad
    bx, by = pw // 4, ph // 4
    # Reshape to (N_blocks, 16, 3)
    B = arr.reshape(by, 4, bx, 4, 3).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 3)
    N = B.shape[0]

    # Principal color axis via 4-step vectorized power iteration on 3x3 block covariance
    mu = B.mean(axis=1, keepdims=True)
    D = B - mu  # (N, 16, 3)
    cov = np.einsum('nki,nkj->nij', D, D)  # (N, 3, 3)
    v = np.broadcast_to(np.array([0.577, 0.577, 0.577], dtype=np.float32), (N, 3)).copy()
    # Initialize from max-energy diagonal direction if variance is small
    diag = np.diagonal(cov, axis1=1, axis2=2)
    for _ in range(4):
        nv = np.einsum('nij,nj->ni', cov, v)
        nrm = np.linalg.norm(nv, axis=1, keepdims=True)
        v = np.where(nrm > 1e-5, nv / np.maximum(nrm, 1e-5), v)

    proj = np.einsum('nki,ni->nk', D, v)  # (N, 16)
    i_lo = np.argmin(proj, axis=1)
    i_hi = np.argmax(proj, axis=1)
    ar = np.arange(N)
    e0 = B[ar, i_lo]  # (N, 3)
    e1 = B[ar, i_hi]  # (N, 3)

    # Quantize endpoints to 7-bit + P-bit (8-bit with shared LSB per endpoint)
    p0 = ((np.rint(e0).astype(np.int32) & 1).sum(axis=1) >= 2).astype(np.uint64)
    p1 = ((np.rint(e1).astype(np.int32) & 1).sum(axis=1) >= 2).astype(np.uint64)
    q0 = np.clip(np.rint((e0 - p0[:, None]) * 0.5), 0, 127).astype(np.uint64)
    q1 = np.clip(np.rint((e1 - p1[:, None]) * 0.5), 0, 127).astype(np.uint64)

    # Reconstruct exact 8-bit decoded endpoints for optimal 4-bit index selection
    c0 = (q0 << 1) | p0[:, None]  # (N, 3) in 0..255
    c1 = (q1 << 1) | p1[:, None]
    diff = (c1.astype(np.float32) - c0.astype(np.float32))
    denom = (diff * diff).sum(axis=1, keepdims=True)
    # Continuous parameter t in [0, 1] -> nearest of BC7 4-bit weights W/64
    W = np.array([0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64], dtype=np.float32) / 64.0
    t_num = np.einsum('nki,ni->nk', B - c0[:, None, :].astype(np.float32), diff)
    t = np.where(denom > 1e-3, np.clip(t_num / np.maximum(denom, 1e-3), 0.0, 1.0), 0.0)
    idx = np.argmin(np.abs(t[:, :, None] - W[None, None, :]), axis=2).astype(np.uint64)

    # Anchor rule: idx[:, 0] MUST be in 0..7 (MSB=0). Swap endpoints & flip indices where idx[:, 0] >= 8.
    flip = idx[:, 0] >= 8
    q0_f = np.where(flip[:, None], q1, q0)
    q1_f = np.where(flip[:, None], q0, q1)
    p0_f = np.where(flip, p1, p0)
    p1_f = np.where(flip, p0, p1)
    idx_f = np.where(flip[:, None], 15 - idx, idx)

    # Pack 128-bit BC7 Mode 6 block: lo (bits 0..63), hi (bits 64..127)
    A = np.uint64(127)  # opaque alpha = (127<<1)|p = 254..255
    lo = (np.uint64(1 << 6)
          | (q0_f[:, 0] << np.uint64(7))  | (q1_f[:, 0] << np.uint64(14))
          | (q0_f[:, 1] << np.uint64(21)) | (q1_f[:, 1] << np.uint64(28))
          | (q0_f[:, 2] << np.uint64(35)) | (q1_f[:, 2] << np.uint64(42))
          | (A << np.uint64(49))          | (A << np.uint64(56))
          | (p0_f << np.uint64(63)))
    hi = p1_f | (idx_f[:, 0] << np.uint64(1))
    for k in range(1, 16):
        hi |= (idx_f[:, k] << np.uint64(4 * k))

    out = np.empty((N, 2), dtype='<u8')
    out[:, 0] = lo
    out[:, 1] = hi
    return out.tobytes()


def refit_tex(old_tex, new_tex):
    raw = Path(old_tex).read_bytes()
    magic, n_sz, n_pic, mips, sw, sh, pw, ph = struct.unpack_from('<8I', raw, 0)
    if magic != 0x58455454:
        raise ValueError('Not a TR texture archive')
    if (pw, ph) != (2048, 1536):
        raise ValueError(f'Unexpected poster size {pw}x{ph}')

    # Exact mip count matching textures.py:376
    pmips = 1
    while (pw >> pmips) >= 4 and (ph >> pmips) >= 4:
        pmips += 1
    post_bytes = sum(max(1, ((pw >> k) + 3) // 4) * max(1, ((ph >> k) + 3) // 4) * 16 for k in range(pmips))

    # Sanity check against full file layout
    arr_bytes = 2 * sum(max(1, ((n_sz >> m) + 3) // 4) ** 2 * 16 * n_pic for m in range(mips))
    smips = 1
    while (sw >> smips) >= 4 and (sh >> smips) >= 4:
        smips += 1
    sign_bytes = sum(max(1, ((sw >> k) + 3) // 4) * max(1, ((sh >> k) + 3) // 4) * 16 for k in range(smips))
    expected_len = 32 + arr_bytes + sign_bytes + post_bytes
    if expected_len != len(raw):
        raise ValueError(f'city.tex layout mismatch: expected {expected_len}, actual {len(raw)}')

    atlas = build_posters_atlas()
    mip_chunks = []
    cur = atlas
    for k in range(pmips):
        w, h = pw >> k, ph >> k
        if cur.size != (w, h):
            cur = atlas.resize((w, h), Image.Resampling.LANCZOS)
        mip_chunks.append(encode_bc7_mode6(cur))
    new_post = b''.join(mip_chunks)
    if len(new_post) != post_bytes:
        raise ValueError(f'BC7 size mismatch: {len(new_post)} != {post_bytes}')

    Path(new_tex).parent.mkdir(parents=True, exist_ok=True)
    with open(new_tex, 'wb') as f:
        f.write(raw[:-post_bytes])
        f.write(new_post)
    print(f"fit_s_buses city.tex: replaced tPosters ({pw}x{ph}, {pmips} mips, {post_bytes // 1024}KB BC7 Mode 6), total={len(raw) // 1048576}MB")


def main():
    if len(sys.argv) != 3:
        print('Usage: fit_s_buses.py OLDDIR NEWDIR', file=sys.stderr)
        sys.exit(2)
    old_dir, new_dir = Path(sys.argv[1]), Path(sys.argv[2])
    new_dir.mkdir(parents=True, exist_ok=True)
    refit_trc(old_dir / 'city.trc', new_dir / 'city.trc')
    refit_tex(old_dir / 'city.tex', new_dir / 'city.tex')


if __name__ == '__main__':
    main()
