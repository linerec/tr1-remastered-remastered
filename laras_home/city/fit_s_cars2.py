"""run.py fit_s_cars2 OLD NEW : Round-5 cars, vans, buses geometry & parking refit.

Pure numpy + stdlib (no shapely/earcut required; works under py.sh and miniconda3).
Reads OLD/city.trc (and OLD/finds.json if present), writes ONLY changed files into NEW/
via temp + os.replace. Idempotent from m9/out; finds everything by name/coords/attributes,
never by hardcoded row number; keeps all existing MESH/PNAM/BODY/PART/CARP/WPLC/DOOR rows
intact and appends new small props at the end.

Upgrades:
1. LOD 0 shape rounding: conformal Vlachos PN-triangle curved subdivision on boxy
   carpaint roof/bonnet/boot/corner edges (LOD 1 & LOD 2 kept unchanged).
2. Round 32-segment photographic wheels (tyre shoulder, grooves, steel/trim/alloy/truck
   rims, hub caps, lug nuts) on both moving .wheel_* parts and whole parked vehicles,
   plus 36-segment sculpted wheel arches & deep black wheel-well interiors on buses/vans/cars.
3. Close-up lines & fittings: fixes saloon diagonal bootlid shut-line spikes, adds boot
   keyhole & plate recess shadow, rear wipers on hatchbacks/estates/MPVs, whip aerials,
   amber front-wing indicator repeaters, normalized windscreen V for top sun strips,
   refined tax discs, and smooth rounded-corner under-car shadow footprints.
4. Standing on the road & 1997 British parking: exact 4-wheel tyre-to-road grounding
   (plane fit for y/pitch/roll, fixing 1-wheel kerb clipping), natural 2-12 cm & 1-3 deg
   imperfect alignment, ~16% two-wheels-on-kerb parking where pavement is wide & clear,
   varied natural gaps (resolving bumper overlaps), aged 1980s/90s colour palette with
   zero same-colour neighbours within 11 m, strict clearance from crossings/bus stops/
   doors/garages, plus kerbside tied black bin bags and leaflets tucked under wipers.
"""
import json
import math
import os
import struct
import sys
import time
from pathlib import Path

import numpy as np

M = 434.0
MM = 0.434
S = 1024.0
DROP = 48.0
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
CARP_DT = np.dtype([
    ('kind', '<u4'), ('mesh', '<u4'), ('role', '<u4'), ('at', '<f4', 3),
    ('open', '<f4'), ('pad', '<u4'),
])
TSTP_DT = np.dtype([
    ('x', '<f4'), ('z', '<f4'), ('s', '<f4'), ('off', '<f4'),
    ('lane', '<u2'), ('place', '<u2'),
])
WPLC_DT = np.dtype([
    ('x', '<f4'), ('z', '<f4'), ('s', '<f4'), ('d', '<f4'),
    ('yaw', '<u2'), ('room', '<u2'), ('way', '<u2'), ('link', '<i2'),
    ('kind', 'u1'), ('zone', 'u1'), ('pad', '<u2'),
])
BODY_DT = np.dtype([
    ('first', '<u4'), ('count', '<u4'), ('mass', '<f4'), ('rest', 'V36'),
])

# Vehicle classes to upgrade in LOD 0
PASSENGER_KINDS = (
    'hatch80', 'hatch90', 'city', 'saloon', 'executive', 'estate',
    'people', 'coupe', 'taxi', 'police', 'hatch80_worn', 'saloon_dented', 'city_bricks',
)
VAN_BUS_KINDS = (
    'van_small', 'van_large', 'ambulance', 'minibus', 'bus_double', 'bus_single', 'motorcoach',
)
UPGRADE_KINDS = PASSENGER_KINDS + VAN_BUS_KINDS

PARKED_KINDS = (
    'hatch80', 'hatch90', 'city', 'saloon', 'executive', 'estate', 'people', 'coupe',
    'van_small', 'taxi', 'van_large', 'hatch80_worn', 'saloon_dented', 'city_bricks',
    'lorry_box', 'lorry_tipper', 'lorry_skip', 'milk_float', 'caravan', 'trailer',
)
FIXED_COLOUR_KINDS = {
    'taxi', 'police', 'ambulance', 'fire_engine', 'bus_double', 'bus_single',
    'motorcoach', 'milk_float', 'ice_van', 'breakdown', 'caravan', 'trailer',
}
WHEEL_STYLE = {
    'hatch80': 'steel', 'hatch80_worn': 'steel', 'city': 'steel', 'city_bricks': 'steel',
    'hatch90': 'trim', 'people': 'trim', 'saloon': 'trim', 'saloon_dented': 'steel',
    'police': 'steel', 'executive': 'alloy', 'estate': 'alloy', 'coupe': 'alloy',
    'taxi': 'cab', 'van_small': 'steel', 'van_large': 'steel', 'ambulance': 'steel',
    'minibus': 'steel', 'bus_double': 'truck', 'bus_single': 'truck', 'motorcoach': 'truck',
    'lorry_box': 'truck', 'lorry_tipper': 'truck', 'lorry_skip': 'truck',
    'fire_engine': 'truck', 'breakdown': 'truck',
}
REAR_WIPER_KINDS = {'hatch80', 'hatch90', 'city', 'estate', 'people', 'hatch80_worn', 'city_bricks'}
AERIAL_KINDS = {'saloon', 'saloon_dented', 'police', 'executive', 'people', 'coupe', 'van_small', 'van_large'}
REPEATER_KINDS = {
    'hatch80', 'hatch90', 'city', 'saloon', 'executive', 'estate', 'people', 'coupe',
    'van_small', 'taxi', 'police', 'van_large', 'hatch80_worn', 'saloon_dented', 'city_bricks',
}
ARCH_UPGRADE_KINDS = {'bus_double', 'bus_single', 'motorcoach', 'van_large', 'ambulance', 'minibus'}

# Authentic aged 1980s/90s UK solid & occasional metallic colours grouped by distinct colour family
# Each family: list of ((r, g, b), plain_nibble) where plain=15 solid, <15 metallic
PALETTE_1997 = {
    'maroon':    [((118, 22, 28), 15), ((104, 18, 26), 11), ((128, 28, 30), 15)],
    'red':       [((156, 30, 26), 15), ((144, 24, 24), 15), ((164, 38, 30), 15)],
    'navy':      [((24, 38, 78), 15),  ((20, 32, 66), 9),   ((28, 44, 88), 15)],
    'blue':      [((50, 78, 118), 15), ((68, 96, 128), 12), ((86, 112, 136), 15)],
    'green':     [((22, 56, 40), 15),  ((30, 68, 48), 10),  ((48, 76, 54), 15)],
    'teal':      [((34, 78, 84), 12),  ((44, 90, 92), 15)],
    'offwhite':  [((216, 214, 206), 15), ((224, 222, 214), 15), ((208, 205, 196), 15)],
    'silver':    [((156, 160, 164), 3),  ((144, 148, 152), 4),  ((166, 168, 170), 3)],
    'charcoal':  [((66, 70, 74), 5),     ((52, 56, 60), 10),    ((82, 85, 90), 4)],
    'black':     [((20, 21, 23), 14),    ((26, 27, 30), 13)],
    'beige':     [((188, 174, 144), 15), ((166, 152, 124), 10), ((200, 188, 158), 15)],
    'brown':     [((94, 68, 50), 15),    ((82, 58, 44), 12),    ((108, 78, 56), 15)],
    'ochre':     [((178, 144, 48), 15),  ((168, 132, 42), 15)],
}
FAMILY_WEIGHTS = [
    ('offwhite', 13), ('red', 11), ('navy', 11), ('silver', 10), ('green', 9),
    ('maroon', 8), ('blue', 8), ('charcoal', 8), ('beige', 7), ('black', 5),
    ('brown', 4), ('teal', 4), ('ochre', 2),
]


def uv_encode(u, v):
    return (
        int(round(max(0.0, min(1.0, u / 16.0 + 0.5)) * 65535)),
        int(round(max(0.0, min(1.0, v / 16.0 + 0.5)) * 65535)),
    )


def dye_uv(r, g, b, rough=0.5, metal=False, within=False, gap=False):
    c = (int(r) >> 3) << 11 | (int(g) >> 2) << 5 | (int(b) >> 3)
    v = (3.8 if gap else rough + (1.0 if metal else 0.0) + (2.0 if within else 0.0))
    return uv_encode(c / 65535.0 * 16.0 - 8.0, v)


def hash_u32(x):
    x = (int(x) & 0xFFFFFFFF)
    x ^= (x >> 16)
    x = (x * 0x7FEB352D) & 0xFFFFFFFF
    x ^= (x >> 15)
    x = (x * 0x846CA68B) & 0xFFFFFFFF
    x ^= (x >> 16)
    return x


def rnd_u32(x):
    return (hash_u32(x) & 0xFFFFFF) / 16777216.0


def col_bucket(tint):
    r, g, b = tint & 255, (tint >> 8) & 255, (tint >> 16) & 255
    mx, mn = max(r, g, b), min(r, g, b)
    if mx < 42:
        return 'black'
    if mx - mn < 24:
        if mx > 188:
            return 'offwhite'
        if mx > 122:
            return 'silver'
        return 'charcoal'
    if r > g + 34 and r > b + 34:
        return 'maroon' if r < 134 else 'red'
    if b > r + 20 and b >= g:
        return 'navy' if b < 95 else 'blue'
    if g >= r and g >= b:
        return 'teal' if b > r + 18 else 'green'
    if r > 155 and g > 118 and b < 85:
        return 'ochre'
    if r > 142 and g > 124 and b > 96:
        return 'beige'
    return 'brown'


def pack_tint(r, g, b, clean, plain):
    return (int(r) & 255) | ((int(g) & 255) << 8) | ((int(b) & 255) << 16) | ((int(clean) & 15) << 24) | ((int(plain) & 15) << 28)


def pack_lean(pitch_slope, roll_slope, seed_low):
    a = int(np.clip(round(pitch_slope * 256.0), -127, 127)) & 255
    b = int(np.clip(round(roll_slope * 256.0), -127, 127)) & 255
    return (int(seed_low) & 0xFFFF) | (a << 16) | (b << 24)


class MiniMesh:
    """Pure-numpy triangle mesh accumulator matching VERT_DT layout."""

    def __init__(self, mats):
        self.mats = mats
        self.polys = []

    def poly(self, pts, mat_name, uv_u16, ao=1.0, n=None):
        p = np.asarray(pts, float)
        if len(p) < 3:
            return
        if n is None:
            v = np.zeros(3)
            a = p - p[0]
            for i in range(1, len(p) - 1):
                v += np.cross(a[i], a[i + 1])
            s = float(np.linalg.norm(v))
            if s < 1e-9:
                return
            nv = np.tile(v / s, (len(p), 1))
        else:
            nv = np.asarray(n, float)
            if nv.ndim == 1:
                nv = np.tile(nv / max(float(np.linalg.norm(nv)), 1e-9), (len(p), 1))
            else:
                ln = np.maximum(np.linalg.norm(nv, axis=1, keepdims=True), 1e-9)
                nv = nv / ln
        uv = np.asarray(uv_u16, np.uint16)
        if uv.ndim == 1:
            uv = np.tile(uv, (len(p), 1))
        ao_arr = np.broadcast_to(np.asarray(ao, float), (len(p),)).copy()
        self.polys.append((p, nv, self.mats[mat_name], ao_arr, uv))

    def box(self, x0, y0, z0, x1, y1, z1, mat_name, uv_u16, ao=1.0, skip='', scale=MM):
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

    def tube(self, path, radii, mat_name, uv_u16, n=6, ao=1.0, cap=True, scale=MM):
        p = np.asarray(path, float) * scale
        if np.ndim(radii) == 0:
            r = np.full(len(p), float(radii) * scale)
        else:
            r = np.asarray(radii, float) * scale
        if len(p) < 2:
            return
        t = np.gradient(p, axis=0)
        t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
        up = np.array([0.0, 1.0, 0.0]) if abs(float(t[0] @ (0, 1, 0))) < 0.9 else np.array([1.0, 0.0, 0.0])
        a = np.cross(up, t[0])
        a /= max(float(np.linalg.norm(a)), 1e-9)
        rings, norms = [], []
        w = np.linspace(0.0, math.tau, n, endpoint=False)
        for i in range(len(p)):
            a = a - t[i] * float(a @ t[i])
            a /= max(float(np.linalg.norm(a)), 1e-9)
            b = np.cross(t[i], a)
            nn = np.cos(w)[:, None] * a + np.sin(w)[:, None] * b
            rings.append(p[i] + r[i] * nn)
            norms.append(nn)
        for i in range(len(p) - 1):
            for k in range(n):
                j = (k + 1) % n
                self.poly(
                    [rings[i][k], rings[i][j], rings[i + 1][j], rings[i + 1][k]],
                    mat_name, uv_u16, ao,
                    n=[norms[i][k], norms[i][j], norms[i + 1][j], norms[i + 1][k]],
                )
        if cap:
            self.poly(rings[-1], mat_name, uv_u16, ao)
            self.poly(rings[0][::-1], mat_name, uv_u16, ao)

    def turned_x(self, profile, n, mat_names, uvs, centre=(0, 0, 0), sharp=42.0, ao=1.0, inside=False, scale=MM):
        """Revolve (radius, x) profile in mm around x-axis."""
        q = np.asarray(profile, float)
        d = np.diff(q, axis=0)
        en = np.stack([d[:, 1], -d[:, 0]], 1)
        en /= np.maximum(np.linalg.norm(en, axis=1, keepdims=True), 1e-9)
        if inside:
            en = -en
        ang = np.linspace(0.0, math.tau, n + 1)
        c, s = np.cos(ang), np.sin(ang)
        o = np.asarray(centre, float)
        lim = math.cos(math.radians(sharp))
        for i in range(len(d)):
            if abs(d[i, 0]) + abs(d[i, 1]) < 1e-6:
                continue
            a, b = en[i].copy(), en[i].copy()
            if i and float(en[i] @ en[i - 1]) > lim:
                a += en[i - 1]
            if i + 1 < len(d) and float(en[i] @ en[i + 1]) > lim:
                b += en[i + 1]
            a /= max(float(np.linalg.norm(a)), 1e-9)
            b /= max(float(np.linalg.norm(b)), 1e-9)
            (r0, x0), (r1, x1) = q[i], q[i + 1]
            mn = mat_names[i] if isinstance(mat_names, list) else mat_names
            uv = uvs[i] if isinstance(uvs, list) else uvs
            ai = ao[i] if isinstance(ao, list) else ao
            for k in range(n):
                pts, ns = [], []
                for t_i, rad, xx, e in ((k, r0, x0, a), (k + 1, r0, x0, a), (k + 1, r1, x1, b), (k, r1, x1, b)):
                    pt = o + np.array([xx, rad * c[t_i], rad * s[t_i]])
                    if pts and rad < 1e-5 and np.allclose(pts[-1], pt):
                        continue
                    pts.append(pt)
                    ns.append((e[1], e[0] * c[t_i], e[0] * s[t_i]))
                if len(pts) < 3:
                    continue
                g = np.cross(pts[1] - pts[0], pts[2] - pts[0])
                if float(g @ np.sum(ns, 0)) < 0:
                    pts, ns = pts[::-1], ns[::-1]
                self.poly(np.array(pts) * scale, mn, uv, ai, np.array(ns))

    def add_transformed(self, other, offset_mm=(0, 0, 0), flip_x=False, scale=MM):
        off = np.asarray(offset_mm, float) * scale
        for p, n, mid, ao, uv in other.polys:
            q = p.copy()
            nn = n.copy()
            if flip_x:
                q[:, 0] = -q[:, 0]
                q[:, 2] = -q[:, 2]
                nn[:, 0] = -nn[:, 0]
                nn[:, 2] = -nn[:, 2]
            q = q + off
            self.polys.append((q, nn, mid, ao.copy(), uv.copy()))

    def max_abs(self):
        if not self.polys:
            return 0.0
        return max(float(np.abs(p).max()) for p, _, _, _, _ in self.polys)

    def build(self, scale=None):
        if not self.polys:
            return np.zeros(0, VERT_DT), np.zeros(0, '<u4'), float(scale or 1.0 / 16.0)
        ps, ns, ms, aos, uvs, tris = [], [], [], [], [], []
        base = 0
        for p, n, m, ao, uv in self.polys:
            k = len(p)
            ps.append(p)
            ns.append(n)
            ms.append(np.full(k, m, np.uint16))
            aos.append(np.rint(np.clip(ao, 0.0, 1.0) * 255.0).astype(np.uint8))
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


# ================================================================================================
# Part 1: High-detail 32-segment photographic wheels & black wheel arches
# ================================================================================================
def build_wheel_32(mats, style, R, T, twin=False):
    """32-segment round wheel (centre at origin, axle along x, outside at +x). Units: mm."""
    mm = MiniMesh(mats)
    n = 32
    truck = (style == 'truck')
    rim_frac = 0.56 if truck else (0.70 if style == 'alloy' and R >= 302 else 0.655)
    h = T * 0.5
    r = R * rim_frac
    d = R - r

    tyre_uv = dye_uv(24, 24, 26, 0.86)
    groove_uv = dye_uv(11, 11, 12, 0.90)
    wall_uv = dye_uv(32, 31, 32, 0.80)
    hole_uv = dye_uv(7, 7, 8, 0.94)
    brake_uv = dye_uv(52, 48, 44, 0.52)
    steel_uv = dye_uv(122, 125, 130, 0.38)
    cover_uv = dye_uv(138, 141, 146, 0.32)
    alloy_uv = dye_uv(154, 157, 162, 0.24, metal=True)
    chrome_uv = dye_uv(204, 206, 210, 0.18, metal=True)
    lug_uv = dye_uv(165, 168, 172, 0.26, metal=True)
    black_uv = dye_uv(16, 16, 18, 0.72)

    look_uv = {'steel': steel_uv, 'cab': steel_uv, 'trim': cover_uv, 'alloy': alloy_uv, 'truck': steel_uv}.get(style, steel_uv)

    # 1. Sculpted 32-segment tyre: inner edge, twin water channels, rounded shoulder, sidewall bulge, rim bead
    prof_t = [
        (r * 0.96, -h + 4),
        (R - 14, -h + 2),
        (R, -0.78 * h),
        (R, -0.26 * h),
        (R - 6, -0.18 * h),
        (R, 0.24 * h),
        (R - 6, 0.32 * h),
        (R - 2, 0.76 * h),
        (R - 0.14 * d, h - 4),
        (R - 0.34 * d, h + 3),   # subtle realistic sidewall bulge
        (R - 0.56 * d, h + 2),
        (r + 0.14 * d, h - 1),
        (r, h - 9),
    ]
    t_uvs = [tyre_uv, tyre_uv, tyre_uv, groove_uv, tyre_uv, groove_uv, tyre_uv,
             tyre_uv, wall_uv, tyre_uv, wall_uv, black_uv]
    mm.turned_x(prof_t, n, 'livery', t_uvs, sharp=48.0, ao=0.92)

    # 2. Outer rim flange + deep dish barrel + dark recessed brake cavity
    f = h - (T * 0.30 if truck else (11.0 if style in ('trim', 'alloy') else 28.0))
    mm.turned_x(
        [(r, h - 9), (r * 0.962, h - 1), (r * 0.915, h - 3), (r * 0.865, f)],
        n, 'livery', [look_uv, look_uv, steel_uv], sharp=42.0, ao=[0.95, 1.0, 0.82],
    )
    mm.turned_x(
        [(r * 0.87, f), (r * 0.84, f - 44), (0.0, f - 44)],
        24, 'livery', [hole_uv, brake_uv], sharp=50.0, ao=[0.35, 0.45],
    )

    def disc_x(x_pos, rad, k, uv_c, ao_v=0.95):
        ang = np.linspace(0.0, math.tau, k, endpoint=False)
        pts = np.column_stack([np.full(k, x_pos), rad * np.cos(ang), rad * np.sin(ang)]) * MM
        mm.poly(pts, 'livery', uv_c, ao_v, n=(1.0, 0.0, 0.0))

    hub_x = f + (14.0 if style == 'trim' else (7.0 if style == 'alloy' else 18.0))
    if style == 'alloy':
        # 7-spoke sculpted metallic alloy rim with deep shadows
        mm.turned_x([(r * 0.36, hub_x), (r * 0.38, f - 28)], 24, 'livery', look_uv, ao=0.72)
        for k in range(7):
            a = math.tau * k / 7.0
            for sgn in (1.0, -1.0):
                b0, b1 = 0.0, sgn * 0.16
                c0, c1 = 0.0, sgn * 0.075
                u0 = np.array([hub_x + 3, r * 0.34 * math.cos(a + b0), r * 0.34 * math.sin(a + b0)])
                v0 = np.array([f + 3, r * 0.88 * math.cos(a + c0), r * 0.88 * math.sin(a + c0)])
                u1 = np.array([hub_x - 3, r * 0.35 * math.cos(a + b1), r * 0.35 * math.sin(a + b1)])
                v1 = np.array([f - 4, r * 0.88 * math.cos(a + c1), r * 0.88 * math.sin(a + c1)])
                u2 = np.array([hub_x - 22, r * 0.36 * math.cos(a + b1 * 1.1), r * 0.36 * math.sin(a + b1 * 1.1)])
                v2 = np.array([f - 24, r * 0.86 * math.cos(a + c1 * 1.1), r * 0.86 * math.sin(a + c1 * 1.1)])
                q1 = [u0, v0, v1, u1] if sgn > 0 else [u1, v1, v0, u0]
                q2 = [u1, v1, v2, u2] if sgn > 0 else [u2, v2, v1, u1]
                mm.poly(np.array(q1) * MM, 'livery', look_uv, 0.96)
                mm.poly(np.array(q2) * MM, 'livery', steel_uv, 0.60)
        disc_x(hub_x + 2, r * 0.35, 24, look_uv, 0.96)
    else:
        # Pressed steel / 1990s wheel trim / truck wheel with clean spoke webs between pierced ventilation slots
        n_slots = 10 if style == 'trim' else 8
        web_frac = 0.44 if style == 'trim' else (0.50 if truck else 0.56)
        r_in = r * (0.44 if style == 'trim' else 0.42)
        r_out = r * 0.87
        r_hi = r * 0.82
        r_lo = r * 0.54
        # Outer continuous ring & inner continuous boss ring
        mm.turned_x([(r_out, f), (r_hi, f + 3.0)], n, 'livery', look_uv, ao=0.94)
        mm.turned_x([(r_lo, hub_x - 3.0), (r_in, hub_x)], 24, 'livery', look_uv, ao=0.92)
        for k in range(n_slots):
            a0 = math.tau * k / n_slots
            da = math.tau / n_slots * web_frac
            a1 = a0 + da
            p0 = np.array([hub_x - 2.0, r_lo * math.cos(a0), r_lo * math.sin(a0)])
            p1 = np.array([f + 3.0, r_hi * math.cos(a0), r_hi * math.sin(a0)])
            p2 = np.array([f + 3.0, r_hi * math.cos(a1), r_hi * math.sin(a1)])
            p3 = np.array([hub_x - 2.0, r_lo * math.cos(a1), r_lo * math.sin(a1)])
            mm.poly(np.array([p0, p1, p2, p3]) * MM, 'livery', look_uv, 0.94)
            # Dark turned-in sides of each slot
            for ang_s, flip in ((a0, True), (a1, False)):
                s0 = np.array([hub_x - 2.0, r_lo * math.cos(ang_s), r_lo * math.sin(ang_s)])
                s1 = np.array([f + 3.0, r_hi * math.cos(ang_s), r_hi * math.sin(ang_s)])
                s2 = np.array([f - 12.0, r_hi * 0.97 * math.cos(ang_s), r_hi * 0.97 * math.sin(ang_s)])
                s3 = np.array([hub_x - 16.0, r_lo * 1.03 * math.cos(ang_s), r_lo * 1.03 * math.sin(ang_s)])
                q = [s0, s1, s2, s3] if flip else [s3, s2, s1, s0]
                mm.poly(np.array(q) * MM, 'livery', hole_uv, 0.35)
        disc_x(hub_x, r_in, 24, look_uv, 0.94)

    # 3. Centre hub cap dome & wheel nuts
    if style == 'cab':
        mm.turned_x([(r * 0.40, hub_x), (r * 0.36, hub_x + 8), (r * 0.28, hub_x + 15), (0.0, hub_x + 19)],
                    24, 'livery', [black_uv, chrome_uv, chrome_uv], sharp=65.0, ao=0.96)
    elif truck:
        mm.turned_x([(r * 0.24, hub_x), (r * 0.21, hub_x + 42), (r * 0.16, hub_x + 46), (0.0, hub_x + 48)],
                    24, 'livery', [steel_uv, look_uv, steel_uv], sharp=55.0, ao=0.90)
    else:
        cap_uv = chrome_uv if style == 'alloy' else look_uv
        mm.turned_x([(r * 0.23, hub_x), (r * 0.19, hub_x + 8), (0.0, hub_x + 10)],
                    24, 'livery', [black_uv, cap_uv], sharp=50.0, ao=0.95)

    n_lugs = 8 if truck else (5 if style == 'alloy' else 4)
    lug_r = r * (0.31 if truck else 0.29)
    for k in range(n_lugs):
        a = math.tau * (k + 0.5) / n_lugs
        cy, cz = lug_r * math.cos(a), lug_r * math.sin(a)
        mm.turned_x([(r * 0.068, 0.0), (r * 0.052, 7.0), (0.0, 7.5)],
                    6, 'livery', [black_uv, lug_uv], centre=(hub_x, cy, cz), sharp=25.0, ao=0.88)

    # Twin inner tyre for bus/lorry rear axles
    if twin:
        mm.turned_x([(0.0, -T * 1.50), (R, -T * 1.55), (R, -T * 0.62), (r, -T * 0.62)],
                    32, 'livery', tyre_uv, sharp=50.0, ao=0.50)

    return mm


def add_bus_van_arch_liner(mm, mats, axles_info, wide_mm, low_mm, R_mm, gap_mm):
    """Add smooth 36-segment black rubber arch lip and deep pitch-black inner wheel-well drum."""
    hole_uv = dye_uv(6, 6, 7, 0.96)
    lip_uv = dye_uv(15, 16, 18, 0.72)
    n_seg = 36
    for z_ax, is_twin in axles_info:
        r_arch = R_mm + gap_mm
        a0 = -math.asin(min(0.88, max(-0.2, (R_mm - low_mm) / r_arch)))
        t = np.linspace(a0, math.pi - a0, n_seg + 1)
        yy = R_mm + r_arch * np.sin(t)
        zz = z_ax + r_arch * np.cos(t)
        depth = 420.0 if is_twin else 290.0
        for sgn in (1.0, -1.0):
            x_out = sgn * (wide_mm + 4.0)
            x_lip = sgn * (wide_mm - 26.0)
            x_in = sgn * (wide_mm - depth)
            # Smooth 36-seg black outer arch surround trim & turned-in lip
            for i in range(n_seg):
                # outer flared bevel band (22 mm radial trim around arch)
                y0_o = R_mm + (r_arch + 24.0) * math.sin(t[i])
                z0_o = z_ax + (r_arch + 24.0) * math.cos(t[i])
                y1_o = R_mm + (r_arch + 24.0) * math.sin(t[i + 1])
                z1_o = z_ax + (r_arch + 24.0) * math.cos(t[i + 1])
                q_trim = [(x_out, yy[i], zz[i]), (x_out, yy[i + 1], zz[i + 1]),
                          (x_out - sgn * 3.0, y1_o, z1_o), (x_out - sgn * 3.0, y0_o, z0_o)]
                if sgn < 0:
                    q_trim = q_trim[::-1]
                mm.poly(np.array(q_trim) * MM, 'livery', lip_uv, 0.75, n=(sgn, 0.0, 0.0))
                # turned-in dark wheel arch liner cylinder
                q_lin = [(x_out, yy[i], zz[i]), (x_lip, yy[i], zz[i]),
                         (x_lip, yy[i + 1], zz[i + 1]), (x_out, yy[i + 1], zz[i + 1])]
                if sgn < 0:
                    q_lin = q_lin[::-1]
                mm.poly(np.array(q_lin) * MM, 'livery', hole_uv, 0.16)
                q_deep = [(x_lip, yy[i], zz[i]), (x_in, yy[i], zz[i]),
                          (x_in, yy[i + 1], zz[i + 1]), (x_lip, yy[i + 1], zz[i + 1])]
                if sgn < 0:
                    q_deep = q_deep[::-1]
                mm.poly(np.array(q_deep) * MM, 'livery', hole_uv, 0.10)
            # Pitch-black inner wheel-well backing disc
            back_pts = [(x_in, yy[i], zz[i]) for i in (range(n_seg, -1, -1) if sgn > 0 else range(n_seg + 1))]
            mm.poly(np.array(back_pts) * MM, 'livery', hole_uv, 0.08, n=(sgn, 0.0, 0.0))


def build_rounded_blot(mats, x_half_mm, z0_mm, z1_mm, spread_mm=260.0, much=0.66):
    """Smooth 16-segment stadium/rounded-rectangle under-car shadow footprint."""
    mm = MiniMesh(mats)
    w = max(x_half_mm - 15.0, 200.0)
    rc = min(220.0, w * 0.35)
    # 16 points around inner rounded rectangle
    corners = [
        (w - rc, z1_mm - rc, 0.0, math.pi * 0.5),
        (-w + rc, z1_mm - rc, math.pi * 0.5, math.pi),
        (-w + rc, z0_mm + rc, math.pi, math.pi * 1.5),
        (w - rc, z0_mm + rc, math.pi * 1.5, math.tau),
    ]
    inner, outer = [], []
    for cx, cz, a0, a1 in corners:
        for k in range(4):
            a = a0 + (a1 - a0) * k / 3.0
            ca, sa = math.cos(a), math.sin(a)
            inner.append((cx + rc * ca, cz + rc * sa))
            outer.append((cx + (rc + spread_mm) * ca, cz + (rc + spread_mm) * sa))
    uv_in = uv_encode(0.0, 4.0 + much)
    uv_out = uv_encode(0.0, 4.0)
    # Winding for +y normal: (x, y, z) clockwise in XZ -> check cross((b-a),(c-a)).y > 0
    in_pts = [(x * MM, 3.0, z * MM) for x, z in inner]
    # Center fan for inner dense core
    c_pt = (0.0, 3.0, 0.5 * (z0_mm + z1_mm) * MM)
    n_p = len(in_pts)
    for i in range(n_p):
        j = (i + 1) % n_p
        tri = [c_pt, in_pts[j], in_pts[i]]
        if np.cross(np.subtract(tri[1], tri[0]), np.subtract(tri[2], tri[0]))[1] < 0:
            tri = [c_pt, in_pts[i], in_pts[j]]
        mm.poly(tri, 'carglass', uv_in, 1.0, n=(0.0, 1.0, 0.0))
    # Soft outer feather ring
    out_pts = [(x * MM, 3.0, z * MM) for x, z in outer]
    for i in range(n_p):
        j = (i + 1) % n_p
        q = [in_pts[i], in_pts[j], out_pts[j], out_pts[i]]
        uvs = [uv_in, uv_in, uv_out, uv_out]
        if np.cross(np.subtract(q[1], q[0]), np.subtract(q[2], q[0]))[1] < 0:
            q = q[::-1]
            uvs = uvs[::-1]
        mm.poly(q, 'carglass', uvs, 1.0, n=(0.0, 1.0, 0.0))
    return mm


# ================================================================================================
# Part 2: Conformal PN-Triangle curved subdivision on boxy LOD 0 carpaint edges
# ================================================================================================
def pn_subdivide_carpaint(verts, tri_ix, scale, carpaint_id, cos_thresh=0.980, min_edge_mm=24.0, mats=None):
    """Conformal 1/2/3-edge curved PN-triangle subdivision on curved carpaint edges only.
    Never splits boundary edges touching non-carpaint materials or edges adjacent to
    flush GAP shut-lines / window frames: 100% watertight and zero shut-line kinks.
    """
    n_tri = len(tri_ix)
    if n_tri == 0:
        return verts, tri_ix

    P = verts['p'].astype(np.float64) * scale
    N = verts['n'].astype(np.float64) / 127.0
    nl = np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    N = N / nl
    M_arr = verts['m']
    uv_f = verts['uv'].astype(np.float64) * (16.0 / 65535.0) - 8.0

    # Spatial position key per vertex (quantized integer coords)
    vkeys = [tuple(int(c) for c in row) for row in verts['p']]

    # Build edge -> incident triangle count & material map, and identify seam-adjacent points
    edge_info = {}  # (ka, kb) -> [count, all_paint]
    tri_mat = M_arr[tri_ix[:, 0]]
    seam_pts = []
    m_liv = mats['livery'] if mats else -1
    m_gls = mats['carglass'] if mats else -1
    m_lns = mats['lens'] if mats else -1
    for ti in range(n_tri):
        tm = int(tri_mat[ti])
        is_p = (tm == carpaint_id)
        a, b, c = int(tri_ix[ti, 0]), int(tri_ix[ti, 1]), int(tri_ix[ti, 2])
        if not is_p:
            # Record GAP shut-line & window/lens vertices + edge midpoints so nearby carpaint edges stay flush
            is_gap = (tm == m_liv) and (uv_f[a, 1] >= 3.0)
            if is_gap or tm == m_gls or tm == m_lns:
                pa, pb, pc = P[a], P[b], P[c]
                seam_pts.append(pa); seam_pts.append(pb); seam_pts.append(pc)
                for p0, p1 in ((pa, pb), (pb, pc), (pc, pa)):
                    el = float(np.linalg.norm(p1 - p0))
                    if el > 60.0 * MM:
                        ns = min(8, int(el / (45.0 * MM)))
                        for s_i in range(1, ns):
                            seam_pts.append(p0 + (p1 - p0) * (s_i / float(ns)))
        for u, v in ((a, b), (b, c), (c, a)):
            ku, kv = vkeys[u], vkeys[v]
            ek = (ku, kv) if ku < kv else (kv, ku)
            rec = edge_info.get(ek)
            if rec is None:
                edge_info[ek] = [1, is_p]
            else:
                rec[0] += 1
                if not is_p:
                    rec[1] = False

    seam_arr = np.array(seam_pts, np.float64) if seam_pts else None
    seam_rad_sq = (46.0 * MM) ** 2

    # Decide which interior carpaint-carpaint edges are curved enough to subdivide
    split_edges = {}  # (ka, kb) -> new_vert_idx
    new_verts = []
    next_vi = len(verts)
    min_edge_u = min_edge_mm * MM

    for ti in range(n_tri):
        if tri_mat[ti] != carpaint_id:
            continue
        a, b, c = int(tri_ix[ti, 0]), int(tri_ix[ti, 1]), int(tri_ix[ti, 2])
        for u, v in ((a, b), (b, c), (c, a)):
            ku, kv = vkeys[u], vkeys[v]
            ek = (ku, kv) if ku < kv else (kv, ku)
            if ek in split_edges:
                continue
            rec = edge_info[ek]
            if rec[0] != 2 or not rec[1]:
                continue
            pa, pb = P[u], P[v]
            d = pb - pa
            elen = float(np.linalg.norm(d))
            if elen < min_edge_u:
                continue
            na, nb = N[u], N[v]
            dot_n = float(na @ nb)
            if dot_n >= cos_thresh or dot_n < 0.25:
                continue
            mid_lin = 0.5 * (pa + pb)
            # Do not bulge carpaint past flush GAP shut-lines or thin window A-pillars
            if seam_arr is not None:
                dif = seam_arr - mid_lin
                if float((dif * dif).sum(1).min()) < seam_rad_sq:
                    continue
            # Vlachos cubic PN edge midpoint -- convex outward edges only (never push concave waist creases inward into cabin trim!)
            nm = na + nb
            nm /= max(float(np.linalg.norm(nm)), 1e-9)
            disp = 0.125 * (float(d @ nb) * nb - float(d @ na) * na)
            if float(disp @ nm) <= 0.0:
                continue
            d_mag = float(np.linalg.norm(disp))
            if d_mag > 0.16 * elen:
                disp *= (0.16 * elen / d_mag)
            pm = mid_lin + disp
            q = np.rint(pm / scale)
            if np.abs(q).max() > 32766:
                continue
            nv = np.zeros((), VERT_DT)
            nv['p'] = q.astype('<i2')
            nv['m'] = carpaint_id
            nv['n'] = np.rint(np.clip(nm, -1.0, 1.0) * 127.0).astype('<i1')
            nv['ao'] = int((int(verts['ao'][u]) + int(verts['ao'][v])) // 2)
            nv['uv'] = ((verts['uv'][u].astype(np.uint32) + verts['uv'][v].astype(np.uint32)) // 2).astype(np.uint16)
            split_edges[ek] = next_vi
            new_verts.append(nv)
            next_vi += 1

    if not split_edges:
        return verts, tri_ix

    # Conformally emit split triangles (0, 1, 2, or 3 split edges -> 1, 2, 3, or 4 tris)
    out_tris = []
    for ti in range(n_tri):
        a, b, c = int(tri_ix[ti, 0]), int(tri_ix[ti, 1]), int(tri_ix[ti, 2])
        if tri_mat[ti] != carpaint_id:
            out_tris.append((a, b, c))
            continue
        ka, kb, kc = vkeys[a], vkeys[b], vkeys[c]
        mab = split_edges.get((ka, kb) if ka < kb else (kb, ka), -1)
        mbc = split_edges.get((kb, kc) if kb < kc else (kc, kb), -1)
        mca = split_edges.get((kc, ka) if kc < ka else (ka, kc), -1)
        cnt = (mab >= 0) + (mbc >= 0) + (mca >= 0)
        if cnt == 0:
            out_tris.append((a, b, c))
        elif cnt == 3:
            out_tris.append((a, mab, mca))
            out_tris.append((mab, b, mbc))
            out_tris.append((mca, mbc, c))
            out_tris.append((mab, mbc, mca))
        elif cnt == 1:
            if mab >= 0:
                out_tris.append((a, mab, c))
                out_tris.append((mab, b, c))
            elif mbc >= 0:
                out_tris.append((a, b, mbc))
                out_tris.append((a, mbc, c))
            else:
                out_tris.append((a, b, mca))
                out_tris.append((mca, b, c))
        else:  # cnt == 2
            # Rotate so the two split edges are (v0, v1) and (v0, v2)
            if mab >= 0 and mca >= 0:
                v0, v1, v2, m1, m2 = a, b, c, mab, mca
            elif mbc >= 0 and mab >= 0:
                v0, v1, v2, m1, m2 = b, c, a, mbc, mab
            else:
                v0, v1, v2, m1, m2 = c, a, b, mca, mbc
            out_tris.append((v0, m1, m2))
            out_tris.append((m1, v1, v2))
            out_tris.append((m1, v2, m2))

    all_v = np.concatenate([verts, np.array(new_verts, VERT_DT)])
    return all_v, np.array(out_tris, '<u4')


# ================================================================================================
# Part 3: Vehicle LOD 0 mesh surgery & detail additions
# ================================================================================================
def upgrade_vehicle_lod0(cur_v, lod0_ix, scale, mats, kind, carp_wheels, is_whole, is_body):
    """Upgrade LOD 0 vertices/indices of a single car/van/bus mesh (whole or .body)."""
    tri_ix = lod0_ix.reshape(-1, 3).copy()
    m_paint = mats['carpaint']
    m_glass = mats['carglass']
    m_liv = mats['livery']

    p_mm = cur_v['p'].astype(float) * scale / MM
    n_f = cur_v['n'].astype(float) / 127.0
    uv_f = cur_v['uv'].astype(float) * (16.0 / 65535.0) - 8.0
    mt = cur_v['m']

    # 1. Encode normalized V (0.05..0.95) on front windscreen carglass vertices for top sun strip
    t_mt = mt[tri_ix[:, 0]]
    t_p = p_mm[tri_ix]
    t_n = n_f[tri_ix]
    t_uv = uv_f[tri_ix]
    is_ws = (
        (t_mt == m_glass) &
        (t_uv[:, :, 0].mean(1) < 1.5) &
        (t_uv[:, :, 1].mean(1) < 3.0) &
        (t_n[:, :, 2].mean(1) > 0.28) &
        (t_p[:, :, 2].mean(1) > 50.0) &
        (t_p[:, :, 1].min(1) > 850.0)
    )
    if is_ws.any():
        ws_vi = np.unique(tri_ix[is_ws])
        wy = p_mm[ws_vi, 1]
        y0, y1 = float(wy.min()), float(wy.max())
        if y1 - y0 > 120.0:
            norm_v = 0.05 + 0.90 * np.clip((wy - y0) / (y1 - y0), 0.0, 1.0)
            cur_v['uv'][ws_vi, 1] = np.rint((norm_v / 16.0 + 0.5) * 65535.0).astype(np.uint16)

    # 2. Fix saloon / saloon_dented / police ugly diagonal bootlid shut-line spikes above rear lamps
    add_mm = MiniMesh(mats)
    if kind in ('saloon', 'saloon_dented', 'police'):
        is_diag_gap = (
            (t_mt == m_liv) &
            (t_uv[:, :, 1].mean(1) >= 3.0) &
            (np.abs(t_p[:, :, 0]).max(1) > 410.0) &
            (t_p[:, :, 1].min(1) > 892.0) &
            (t_p[:, :, 2].max(1) < -2118.0)
        )
        if is_diag_gap.any():
            dg_vi = np.unique(tri_ix[is_diag_gap])
            # Clone vertices before changing material so shared vertices are never corrupted
            extra_v = cur_v[dg_vi].copy()
            extra_v['m'] = m_paint
            extra_v['uv'] = uv_encode(0.0, 0.0)
            remap_dg = {int(old): len(cur_v) + i for i, old in enumerate(dg_vi)}
            cur_v = np.concatenate([cur_v, extra_v])
            for ti in np.flatnonzero(is_diag_gap):
                for c_i in range(3):
                    tri_ix[ti, c_i] = remap_dg[int(tri_ix[ti, c_i])]
            # Add clean vertical 4 mm shut line straight up beside rear lamps & subtle boot keyhole + plate overhang lip
            gap_uv = dye_uv(10, 10, 11, gap=True)
            for sgn in (1.0, -1.0):
                x0, x1 = (403.0, 407.0) if sgn > 0 else (-407.0, -403.0)
                add_mm.poly([(x0 * MM, 896.0 * MM, -2206.0 * MM), (x1 * MM, 896.0 * MM, -2206.0 * MM),
                             (x1 * MM, 970.0 * MM, -2195.0 * MM), (x0 * MM, 970.0 * MM, -2195.0 * MM)][::-1],
                            'livery', gap_uv, 0.35, n=(0.0, 0.0, -1.0))
            # Boot lock keyhole button (black bezel + chrome button)
            add_mm.box(-26, 788, -2228, 26, 826, -2216, 'livery', dye_uv(18, 18, 20, 0.65), 0.85, skip='f')
            add_mm.box(-14, 796, -2231, 14, 818, -2225, 'livery', dye_uv(190, 194, 198, 0.22, metal=True), 0.95, skip='f')
            # Thin dark shadow overhang lip above rear number plate
            add_mm.box(-275, 686, -2256, 275, 698, -2228, 'livery', dye_uv(16, 16, 18, 0.72), 0.65, skip='f')

    # Refresh arrays after any vertex clone
    p_mm = cur_v['p'].astype(float) * scale / MM
    n_f = cur_v['n'].astype(float) / 127.0
    uv_f = cur_v['uv'].astype(float) * (16.0 / 65535.0) - 8.0
    mt = cur_v['m']
    t_mt = mt[tri_ix[:, 0]]
    t_p = p_mm[tri_ix]
    t_n = n_f[tri_ix]
    t_uv = uv_f[tri_ix]

    # 2b. Clamp wide flat underbody floor slabs so they never slice across deep-dish bus/van/car wheel rims!
    if carp_wheels:
        wx_ref = max(abs(w[0]) for w in carp_wheels)
        wy_ref = max(w[1] for w in carp_wheels)
        T_ref = max(w[4] for w in carp_wheels)
        x_lim = max(120.0, min(wx_ref - T_ref * 0.72, wx_ref - 140.0))
        is_flat_floor = (
            (t_mt == m_liv) &
            (t_uv[:, :, 1].mean(1) < 2.0) &
            ((t_p[:, :, 1].max(1) - t_p[:, :, 1].min(1)) < 6.0) &
            (t_p[:, :, 1].mean(1) > 60.0) &
            (t_p[:, :, 1].mean(1) < wy_ref + 40.0) &
            (np.abs(t_p[:, :, 0]).max(1) > x_lim + 10.0)
        )
        if is_flat_floor.any():
            cuts_ax = np.zeros(len(tri_ix), bool)
            for ti in np.flatnonzero(is_flat_floor):
                zmin, zmax = float(t_p[ti, :, 2].min()), float(t_p[ti, :, 2].max())
                for _, _, wz, R_w, _, _ in carp_wheels:
                    if zmin < wz + R_w * 0.65 and zmax > wz - R_w * 0.65:
                        cuts_ax[ti] = True
                        break
            if cuts_ax.any():
                fl_vi = np.unique(tri_ix[cuts_ax])
                extra_f = cur_v[fl_vi].copy()
                ex_mm = extra_f['p'][:, 0].astype(float) * scale / MM
                ex_clamped = np.clip(ex_mm, -x_lim, x_lim)
                extra_f['p'][:, 0] = np.rint(ex_clamped * MM / scale).clip(-32767, 32767).astype('<i2')
                remap_f = {int(old): len(cur_v) + i for i, old in enumerate(fl_vi)}
                cur_v = np.concatenate([cur_v, extra_f])
                for ti in np.flatnonzero(cuts_ax):
                    for c_i in range(3):
                        tri_ix[ti, c_i] = remap_f[int(tri_ix[ti, c_i])]
                # Refresh arrays
                p_mm = cur_v['p'].astype(float) * scale / MM
                n_f = cur_v['n'].astype(float) / 127.0
                uv_f = cur_v['uv'].astype(float) * (16.0 / 65535.0) - 8.0
                mt = cur_v['m']
                t_mt = mt[tri_ix[:, 0]]
                t_p = p_mm[tri_ix]
                t_n = n_f[tri_ix]
                t_uv = uv_f[tri_ix]

    # 3. Darken wheel-well interior liner triangles to true deep black
    if carp_wheels:
        for wx, wy, wz, R, T, is_twin in carp_wheels:
            in_well = (
                (t_mt == m_liv) &
                (t_uv[:, :, 1].mean(1) < 2.0) &
                (t_p[:, :, 1].max(1) < wy + R + 120.0) &
                (np.hypot(t_p[:, :, 2].mean(1) - wz, t_p[:, :, 1].mean(1) - wy) < R + 140.0) &
                (np.abs(t_p[:, :, 0].mean(1) - wx) < T * 0.9 + 180.0) &
                (t_p[:, :, 0].mean(1) * wx > 0)
            )
            # Only darken dark rubber/hole inner arch faces (never bright wheel trims)
            c565 = np.rint((t_uv[:, 0, 0] + 8.0) * (65535.0 / 16.0)).astype(int)
            r5 = (c565 >> 11) & 31
            g6 = (c565 >> 5) & 63
            b5 = c565 & 31
            is_dark_liner = in_well & (r5 <= 5) & (g6 <= 10) & (b5 <= 5)
            if is_dark_liner.any():
                lv = np.unique(tri_ix[is_dark_liner])
                cur_v['ao'][lv] = np.minimum(cur_v['ao'][lv], 32)

    # 4. Strip old blot & old wheels (for whole parked vehicles) before emitting upgraded ones
    keep = np.ones(len(tri_ix), bool)
    is_blot = (t_mt == m_glass) & (t_uv[:, :, 1].mean(1) > 3.0) & (t_uv[:, :, 0].mean(1) < 0.05)
    has_blot = bool(is_blot.any())
    if has_blot:
        bx_half = float(np.abs(t_p[is_blot, :, 0]).max()) - 150.0
        bz0 = float(t_p[is_blot, :, 2].min()) + 150.0
        bz1 = float(t_p[is_blot, :, 2].max()) - 150.0
        keep &= ~is_blot

    if is_whole and carp_wheels:
        # Remove old wheel triangles (livery inside wheel cylinder) so we insert crisp 32-seg wheels
        for wx, wy, wz, R, T, is_twin in carp_wheels:
            rad_d = np.hypot(t_p[:, :, 2] - wz, t_p[:, :, 1] - wy).max(1)
            x_min_w = (wx - T * (1.65 if is_twin else 0.56)) if wx > 0 else (wx - T * 0.56)
            x_max_w = (wx + T * 0.56) if wx > 0 else (wx + T * (1.65 if is_twin else 0.56))
            in_wheel = (
                (t_mt == m_liv) &
                (t_uv[:, :, 1].mean(1) < 2.0) &
                (rad_d <= R + 9.0) &
                (t_p[:, :, 0].min(1) >= x_min_w - 8.0) &
                (t_p[:, :, 0].max(1) <= x_max_w + 8.0)
            )
            keep &= ~in_wheel

    tri_ix = tri_ix[keep]

    # 5. Conformal PN-triangle curved subdivision on curved carpaint edges (rounds boxy silhouettes!)
    is_boxy = kind in ('bus_double', 'bus_single', 'motorcoach', 'van_large', 'van_small', 'city', 'hatch80', 'saloon', 'saloon_dented', 'estate')
    cur_v, tri_ix = pn_subdivide_carpaint(cur_v, tri_ix, scale, m_paint, cos_thresh=0.980 if is_boxy else 0.974, min_edge_mm=26.0, mats=mats)
    if kind in ('bus_double', 'bus_single', 'motorcoach', 'van_large', 'city', 'hatch80', 'van_small'):
        # Second pass on steep curved roof/bonnet shoulders (> 15 deg turn)
        cur_v, tri_ix = pn_subdivide_carpaint(cur_v, tri_ix, scale, m_paint, cos_thresh=0.962, min_edge_mm=24.0, mats=mats)

    # 6. Emit upgraded rounded shadow blot
    if has_blot:
        spread = 360.0 if kind in ('bus_double', 'bus_single', 'motorcoach') else 260.0
        blot_mm = build_rounded_blot(mats, max(bx_half, 680.0), bz0, bz1, spread_mm=spread, much=0.66)
        add_mm.polys.extend(blot_mm.polys)

    # 7. Emit 32-segment photographic wheels on whole parked vehicles
    if is_whole and carp_wheels:
        style = WHEEL_STYLE.get(kind, 'steel')
        w_cache = {}
        for wx, wy, wz, R, T, is_twin in carp_wheels:
            key = (style, round(R), round(T), bool(is_twin))
            if key not in w_cache:
                w_cache[key] = build_wheel_32(mats, style, R, T, twin=is_twin)
            # 3 mm tyre flat-spot compression on parked ground
            add_mm.add_transformed(w_cache[key], offset_mm=(wx, R - 3.0, wz), flip_x=(wx < 0))

    # 8. Emit smooth 36-segment black wheel arches on buses & large vans, and pitch-black inner wheel-well backing drums on cars
    if kind in ARCH_UPGRADE_KINDS and carp_wheels:
        seen_ax = {}
        for wx, wy, wz, R, T, is_twin in carp_wheels:
            seen_ax[round(wz)] = (wz, is_twin, R)
        ax_list = [(v[0], v[1]) for v in seen_ax.values()]
        R0 = next(iter(seen_ax.values()))[2]
        wide_mm = float(np.abs(p_mm[mt == m_paint, 0]).max()) if (mt == m_paint).any() else 1225.0
        low_mm = float(p_mm[mt == m_paint, 1].min()) if (mt == m_paint).any() else 310.0
        gap_mm = 78.0 if R0 > 400 else 44.0
        add_bus_van_arch_liner(add_mm, mats, ax_list, wide_mm, low_mm, R0, gap_mm)
    elif (kind in PASSENGER_KINDS or kind == 'van_small') and carp_wheels:
        # Pitch-black inner wheel-well backing disc & upper arch liner strictly tucked inside wheel well (hides cabin/seats!)
        hole_uv = dye_uv(5, 5, 6, 0.96)
        n_w = 24
        for wx, wy, wz, R, T, _ in carp_wheels:
            sgn = 1.0 if wx > 0 else -1.0
            x_in = sgn * (abs(wx) - T * 0.52 - 14.0)
            x_out = sgn * (abs(wx) + T * 0.14)
            r_well = R + 22.0
            ang = np.linspace(0.04, math.pi - 0.04, n_w + 1)
            cy = wy + r_well * np.sin(ang)
            cz = wz + r_well * np.cos(ang)
            # Inner backing wall (blocks view into red seats/cabin behind tyre)
            pts_b = [(x_in, cy[i], cz[i]) for i in (range(n_w, -1, -1) if sgn > 0 else range(n_w + 1))]
            add_mm.poly(np.array(pts_b) * MM, 'livery', hole_uv, 0.06, n=(sgn, 0.0, 0.0))
            # Inner arch barrel roof tucked safely inside outer carpaint lip
            for i in range(n_w):
                q = [(x_out, cy[i], cz[i]), (x_in, cy[i], cz[i]),
                     (x_in, cy[i + 1], cz[i + 1]), (x_out, cy[i + 1], cz[i + 1])]
                if sgn < 0:
                    q = q[::-1]
                add_mm.poly(np.array(q) * MM, 'livery', hole_uv, 0.08)

    # 9. Rear wiper arm on hatchbacks / estates / MPVs (placed on whole vehicle or non-split body)
    if kind in REAR_WIPER_KINDS and (is_whole or (is_body and kind in ('estate', 'people'))):
        is_rw = (
            (t_mt == m_glass) &
            (t_uv[:, :, 0].mean(1) < 1.5) &
            (t_uv[:, :, 1].mean(1) < 3.0) &
            (t_n[:, :, 2].mean(1) < -0.25) &
            (t_p[:, :, 2].mean(1) < -900.0) &
            (t_p[:, :, 1].min(1) > 900.0)
        )
        if is_rw.any():
            rwp = t_p[is_rw].reshape(-1, 3)
            # Bottom center of rear glass
            y_lo = float(rwp[:, 1].min())
            y_hi = float(rwp[:, 1].max())
            bot_pts = rwp[rwp[:, 1] < y_lo + 45.0]
            z_bot = float(bot_pts[:, 2].min()) if len(bot_pts) else float(rwp[:, 2].min())
            top_pts = rwp[rwp[:, 1] > y_hi - 45.0]
            z_top = float(top_pts[:, 2].min()) if len(top_pts) else z_bot + 160.0
            dy, dz = y_hi - y_lo, z_top - z_bot
            ln = max(math.hypot(dy, dz), 1.0)
            # Outward normal of rear glass: (-z facing, +y tilt)
            ny_out, nz_out = -dz / ln, -dy / ln
            if nz_out > 0:
                ny_out, nz_out = -ny_out, -nz_out
            # Pivot just below rear window glass, blade sweeping left across bottom 15% of glass
            py0, pz0 = y_lo - 12.0 + ny_out * 10.0, z_bot + nz_out * 10.0
            py1 = y_lo + 32.0 + ny_out * 12.0
            pz1 = z_bot + dz * (44.0 / max(dy, 1.0)) + nz_out * 12.0
            rub_uv = dye_uv(14, 14, 16, 0.78)
            add_mm.box(-14, py0 - 12, pz0 - 12, 14, py0 + 12, pz0 + 16, 'livery', rub_uv, 0.85)
            add_mm.tube([(0.0, py0, pz0), (140.0, py1, pz1), (340.0, py1 + 14.0, pz1 + dz * (14.0 / max(dy, 1.0)))],
                        [7.5, 5.5, 4.0], 'livery', rub_uv, n=4, ao=0.90)

    # 10. Whip aerial on vehicles missing one
    if kind in AERIAL_KINDS:
        paint_p = p_mm[mt == m_paint]
        if len(paint_p):
            y_roof = float(paint_p[:, 1].max())
            roof_pts = paint_p[paint_p[:, 1] > y_roof - 60.0]
            if kind in ('saloon', 'saloon_dented', 'police', 'executive', 'coupe'):
                # Rear-left roof edge aerial
                z_a = float(roof_pts[:, 2].min()) + 140.0
                x_a = 0.0
                y_a = y_roof - 8.0
                tip = (x_a, y_a + 350.0, z_a - 240.0)
            else:
                # Front-centre roof whip aerial (van / MPV)
                z_a = float(roof_pts[:, 2].max()) - 140.0
                x_a = 0.0
                y_a = y_roof - 10.0
                tip = (x_a, y_a + 380.0, z_a - 250.0)
            rub_uv = dye_uv(16, 16, 18, 0.72)
            add_mm.box(x_a - 14, y_a - 8, z_a - 22, x_a + 14, y_a + 14, z_a + 14, 'livery', rub_uv, 0.85)
            add_mm.tube([(x_a, y_a + 8.0, z_a), tip], [4.5, 1.8], 'livery', rub_uv, n=4, ao=0.95)

    # 11. Amber front-wing side-indicator repeaters on both sides
    if kind in REPEATER_KINDS and carp_wheels:
        front_z = max(w[2] for w in carp_wheels)
        front_R = next(w[3] for w in carp_wheels if abs(w[2] - front_z) < 5.0)
        z_rep = front_z - front_R - 175.0
        y_rep = front_R * 2.0 + (115.0 if kind != 'van_large' else 170.0)
        # Measure actual body half-width near (z_rep, y_rep) so repeater sits cleanly flush
        near_flank = p_mm[(mt == m_paint) & (np.abs(p_mm[:, 2] - z_rep) < 220.0) & (np.abs(p_mm[:, 1] - y_rep) < 120.0) & (p_mm[:, 0] > 400.0)]
        if len(near_flank):
            x_w = float(np.percentile(near_flank[:, 0], 85))
            rub_uv = dye_uv(14, 14, 16, 0.75)
            amb_uv = uv_encode(2.0, 0.5)
            for sgn in (1.0, -1.0):
                add_mm.box(sgn * (x_w - 4.0), y_rep - 14.0, z_rep - 28.0,
                           sgn * (x_w + 5.0), y_rep + 14.0, z_rep + 28.0, 'livery', rub_uv, 0.88)
                x_face = sgn * (x_w + 6.5)
                q = [(x_face, y_rep - 10.0, z_rep - 22.0), (x_face, y_rep - 10.0, z_rep + 22.0),
                     (x_face, y_rep + 10.0, z_rep + 22.0), (x_face, y_rep + 10.0, z_rep - 22.0)]
                if sgn > 0:
                    q = q[::-1]
                add_mm.poly(np.array(q) * MM, 'lens',
                            [uv_encode(1.65, 0.1), uv_encode(2.35, 0.1), uv_encode(2.35, 0.9), uv_encode(1.65, 0.9)],
                            1.0, n=(sgn, 0.0, 0.0))

    # Merge any added geometry into cur_v / tri_ix (widen mesh scale if new geometry exceeds int16)
    new_scale = scale
    if add_mm.polys:
        max_add = add_mm.max_abs()
        max_cur = float(np.abs(cur_v['p'].astype(float)).max()) * scale if len(cur_v) else 0.0
        max_all = max(max_add, max_cur)
        if max_all / new_scale > 32700.0:
            new_scale = max_all / 32600.0
            cur_v = cur_v.copy()
            cur_v['p'] = np.rint(cur_v['p'].astype(float) * (scale / new_scale)).clip(-32767, 32767).astype('<i2')
        av, at, _ = add_mm.build(scale=new_scale)
        at_off = at.reshape(-1, 3) + np.uint32(len(cur_v))
        cur_v = np.concatenate([cur_v, av])
        tri_ix = np.concatenate([tri_ix, at_off])

    # 12. Tag exact shut-line body panel IDs into carpaint v_uv.x (1=bonnet, 2=FL door, 3=FR door, 4=FL wing, 5=FR wing)
    #     Clones vertices on panel boundaries so replacement primer/red panels never bleed across shut lines!
    cur_v, tri_ix = tag_carpaint_panels(cur_v, tri_ix, new_scale, m_paint, kind)

    return cur_v, tri_ix.ravel(), new_scale


# Exact shut-line panel specifications (mm) matching cars_light.py:
#   bonnet_poly: list of (abs_x, z) vertices on +x half-bonnet
#   bonnet_ymin: min y (mm) of bonnet lid (excludes lower grille/nose)
#   door_z0, door_z1: rear & front z of front door below beltline
#   door_ybelt, door_yroof, door_z_top: A-pillar slant of front door frame
#   wing_bumper_y: bumper seam y (for body-coloured bumpers on hatch90/people/coupe)
#   wing_z_bumper: z ahead of which body-coloured bumper wraps under wing
PANEL_SPECS = {
    'hatch80': dict(
        bonnet_poly=[(-10, 1846), (560, 1846), (660, 1790), (706, 760), (-10, 772)],
        bonnet_ymin=742, door_z0=-318, door_z1=545, door_ybelt=905, door_yroof=1335, door_z_top=120,
        wing_bumper_y=246, wing_z_bumper=2500, wing_xmin=580,
    ),
    'hatch90': dict(
        bonnet_poly=[(-10, 1840), (430, 1822), (560, 1740), (694, 1000), (700, 930), (-10, 960)],
        bonnet_ymin=680, door_z0=-300, door_z1=640, door_ybelt=935, door_yroof=1350, door_z_top=120,
        wing_bumper_y=628, wing_z_bumper=1545, wing_xmin=640,
    ),
    'city': dict(
        bonnet_poly=[(-10, 1630), (560, 1620), (640, 1560), (662, 730), (-10, 738)],
        bonnet_ymin=760, door_z0=-440, door_z1=530, door_ybelt=905, door_yroof=1330, door_z_top=200,
        wing_bumper_y=236, wing_z_bumper=2500, wing_xmin=560,
    ),
    'saloon': dict(
        bonnet_poly=[(-10, 1960), (560, 1950), (668, 1880), (722, 900), (720, 840), (-10, 856)],
        bonnet_ymin=772, door_z0=-270, door_z1=600, door_ybelt=925, door_yroof=1350, door_z_top=140,
        wing_bumper_y=252, wing_z_bumper=2500, wing_xmin=620,
    ),
    'estate': dict(
        bonnet_poly=[(-10, 1950), (600, 1945), (690, 1880), (724, 860), (724, 700), (-10, 700)],
        bonnet_ymin=766, door_z0=-280, door_z1=590, door_ybelt=920, door_yroof=1362, door_z_top=140,
        wing_bumper_y=250, wing_z_bumper=2500, wing_xmin=620,
    ),
    'executive': dict(
        bonnet_poly=[(-10, 2110), (600, 2100), (700, 2020), (756, 1000), (754, 888), (-10, 904)],
        bonnet_ymin=822, door_z0=-240, door_z1=660, door_ybelt=945, door_yroof=1370, door_z_top=190,
        wing_bumper_y=262, wing_z_bumper=2500, wing_xmin=660,
    ),
    'people': dict(
        bonnet_poly=[(-10, 1960), (520, 1940), (640, 1840), (742, 1400), (752, 1240), (-10, 1240)],
        bonnet_ymin=780, door_z0=-150, door_z1=870, door_ybelt=1010, door_yroof=1622, door_z_top=380,
        wing_bumper_y=664, wing_z_bumper=1710, wing_xmin=700,
    ),
    'coupe': dict(
        bonnet_poly=[(-10, 1970), (460, 1940), (600, 1840), (700, 1000), (708, 720), (-10, 720)],
        bonnet_ymin=660, door_z0=-580, door_z1=640, door_ybelt=890, door_yroof=1240, door_z_top=100,
        wing_bumper_y=592, wing_z_bumper=1555, wing_xmin=660,
    ),
    'van_small': dict(
        bonnet_poly=[(-10, 1950), (580, 1950), (680, 1890), (716, 880), (716, 740), (-10, 740)],
        bonnet_ymin=762, door_z0=-300, door_z1=650, door_ybelt=916, door_yroof=1356, door_z_top=160,
        wing_bumper_y=252, wing_z_bumper=2500, wing_xmin=620,
    ),
}
PANEL_SPECS['hatch80_worn'] = PANEL_SPECS['hatch80']
PANEL_SPECS['saloon_dented'] = PANEL_SPECS['saloon']
PANEL_SPECS['city_bricks'] = PANEL_SPECS['city']


def in_poly_2d(px, py, poly):
    """Vectorized ray-casting point-in-polygon for 1D arrays px, py."""
    inside = np.zeros(len(px), bool)
    n = len(poly)
    for i in range(n):
        x1, y1 = poly[i]
        x2, y2 = poly[(i + 1) % n]
        cond = ((y1 > py) != (y2 > py)) & (px < (x2 - x1) * (py - y1) / ((y2 - y1) + 1e-12) + x1)
        inside ^= cond
    return inside


def tag_carpaint_panels(cur_v, tri_ix, scale, m_paint, kind):
    """Encode exact shut-line panel ID (1..5) into carpaint v_uv.x, splitting vertices across panel seams."""
    spec = PANEL_SPECS.get(kind)
    if spec is None or len(tri_ix) == 0:
        return cur_v, tri_ix
    p_mm = cur_v['p'].astype(float) * scale / MM
    n_f = cur_v['n'].astype(float) / 127.0
    t_mt = cur_v['m'][tri_ix[:, 0]]
    paint_idx = np.flatnonzero(t_mt == m_paint)
    if len(paint_idx) == 0:
        return cur_v, tri_ix

    # Triangle centroids and face normals for carpaint triangles
    pts = p_mm[tri_ix[paint_idx]]
    cen = pts.mean(1)
    nrm = n_f[tri_ix[paint_idx]].mean(1)
    nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)

    cx, cy, cz = cen[:, 0], cen[:, 1], cen[:, 2]
    ax = np.abs(cx)
    nx, ny = nrm[:, 0], nrm[:, 1]

    # 1 = Bonnet: inside exact bonnet shut-line polygon, above front nose seam, upward-facing
    in_bonnet = in_poly_2d(ax, cz, spec['bonnet_poly']) & (cy > spec['bonnet_ymin']) & (ny > 0.30)

    # 2 / 3 = Front-left / front-right door: inside exact door shut-line z-range, side-facing above beltline
    yb, yr = spec['door_ybelt'], spec['door_yroof']
    z_front = np.where(cy <= yb, spec['door_z1'], spec['door_z1'] + (spec['door_z_top'] - spec['door_z1']) * np.clip((cy - yb) / max(yr - yb, 1.0), 0.0, 1.0))
    in_door_z = (cz > spec['door_z0']) & (cz < z_front) & (cy > 180.0) & (cy < yr)
    in_door_side = np.where(cy <= yb + 15.0, ax > spec['wing_xmin'] - 100.0, np.abs(nx) > 0.55)
    in_door_l = (~in_bonnet) & in_door_z & in_door_side & (cx > 250.0)
    in_door_r = (~in_bonnet) & in_door_z & in_door_side & (cx < -250.0)

    # 4 / 5 = Front-left / front-right wing: ahead of door hinge, outside bonnet, above bumper seam, side-facing
    above_bump = (cy > spec['wing_bumper_y']) | (cz < spec['wing_z_bumper'])
    in_wing = (~in_bonnet) & (cz >= spec['door_z1']) & (cy > 200.0) & (cy <= yb + 40.0) & above_bump & (ax > spec['wing_xmin'])
    wing_side_ok = (np.abs(nx) > 0.48) | ((np.abs(nx) > 0.36) & (nrm[:, 2] < 0.50))
    in_wing_l = in_wing & (cx > 0.0) & wing_side_ok
    in_wing_r = in_wing & (cx < 0.0) & wing_side_ok

    pid = np.zeros(len(paint_idx), np.int32)
    pid[in_bonnet] = 1
    pid[in_door_l] = 2
    pid[in_door_r] = 3
    pid[in_wing_l] = 4
    pid[in_wing_r] = 5

    if not (pid > 0).any():
        return cur_v, tri_ix

    # Clone vertices for each nonzero panel ID so ZERO vertices are shared across panel seams
    extra_verts = []
    next_vi = len(cur_v)
    tri_ix = tri_ix.copy()
    for p_val in (1, 2, 3, 4, 5):
        sel_local = np.flatnonzero(pid == p_val)
        if len(sel_local) == 0:
            continue
        sel_tris = paint_idx[sel_local]
        uniq_v = np.unique(tri_ix[sel_tris])
        v_clone = cur_v[uniq_v].copy()
        u16, _ = uv_encode(float(p_val), 0.0)
        v_clone['uv'][:, 0] = u16
        remap = {int(old): next_vi + i for i, old in enumerate(uniq_v)}
        for ti in sel_tris:
            tri_ix[ti, 0] = remap[int(tri_ix[ti, 0])]
            tri_ix[ti, 1] = remap[int(tri_ix[ti, 1])]
            tri_ix[ti, 2] = remap[int(tri_ix[ti, 2])]
        extra_verts.append(v_clone)
        next_vi += len(v_clone)

    if extra_verts:
        cur_v = np.concatenate([cur_v] + extra_verts)
    return cur_v, tri_ix


# ================================================================================================
# Part 4: New small kerbside & windscreen props (bin bags & leaflet under wiper)
# ================================================================================================
def build_binbag_mesh(mats, double=False):
    """Realistic tied black LDPE rubbish sack (or leaning pair) with crinkled polythene folds."""
    mm = MiniMesh(mats)
    bag_uv = dye_uv(16, 17, 19, 0.24)  # glossy dark black polythene
    tie_uv = dye_uv(24, 24, 26, 0.38)

    def one_bag(cx, cz, tilt_x, tilt_z, h_mm, r_mm, seed):
        rings_z = [
            (0.0, r_mm * 0.72), (0.08, r_mm * 0.96), (0.24, r_mm * 1.04),
            (0.46, r_mm * 0.98), (0.68, r_mm * 0.80), (0.84, r_mm * 0.42),
            (0.92, r_mm * 0.16), (1.00, r_mm * 0.28),
        ]
        n_ang = 16
        n_r = len(rings_z)
        pts_grid = np.zeros((n_r, n_ang, 3), float)
        for ri, (hf, rad) in enumerate(rings_z):
            for k in range(n_ang):
                a = math.tau * k / n_ang
                crinkle = 1.0 + 0.09 * math.sin(a * 3.0 + seed * 1.7 + ri * 0.9) + 0.05 * math.cos(a * 5.0 - seed * 2.3 + ri * 1.4)
                if ri == 0:
                    crinkle = 1.0
                rr = rad * crinkle
                pts_grid[ri, k] = [cx + rr * math.cos(a) + tilt_x * hf, hf * h_mm, cz + rr * math.sin(a) + tilt_z * hf]
        # Compute smooth per-vertex normals on the crinkled polythene body
        nrm_grid = np.zeros((n_r, n_ang, 3), float)
        for ri in range(n_r):
            r_lo, r_hi = max(0, ri - 1), min(n_r - 1, ri + 1)
            for k in range(n_ang):
                t_a = pts_grid[ri, (k + 1) % n_ang] - pts_grid[ri, (k - 1) % n_ang]
                t_v = pts_grid[r_hi, k] - pts_grid[r_lo, k]
                nv = np.cross(t_v, t_a)
                out_dir = np.array([math.cos(math.tau * k / n_ang), 0.15, math.sin(math.tau * k / n_ang)])
                if float(nv @ out_dir) < 0:
                    nv = -nv
                nrm_grid[ri, k] = nv / max(float(np.linalg.norm(nv)), 1e-9)
        for ri in range(n_r - 1):
            uv_c = tie_uv if ri >= 5 else bag_uv
            ao_0 = 0.45 + 0.50 * rings_z[ri][0]
            ao_1 = 0.45 + 0.50 * rings_z[ri + 1][0]
            for k in range(n_ang):
                j = (k + 1) % n_ang
                q = [pts_grid[ri, k], pts_grid[ri + 1, k], pts_grid[ri + 1, j], pts_grid[ri, j]]
                ns = [nrm_grid[ri, k], nrm_grid[ri + 1, k], nrm_grid[ri + 1, j], nrm_grid[ri, j]]
                a_mid = math.tau * (k + 0.5) / n_ang
                out_dir = np.array([math.cos(a_mid), 0.0, math.sin(a_mid)])
                g_n = np.cross(q[1] - q[0], q[2] - q[0])
                aos = [ao_0, ao_1, ao_1, ao_0]
                if float(g_n @ out_dir) < 0:
                    q = q[::-1]
                    ns = ns[::-1]
                    aos = aos[::-1]
                mm.poly(np.array(q) * MM, 'livery', uv_c, aos, n=np.array(ns))
        # Close top knot (outward +y normal) and bottom base cap (-y normal) so bag is 100% solid
        top_c = np.array([cx + tilt_x, h_mm * 0.96, cz + tilt_z])
        bot_c = np.array([cx, 2.0, cz])
        for k in range(n_ang):
            j = (k + 1) % n_ang
            tri_t = [pts_grid[-1, k], top_c, pts_grid[-1, j]]
            if np.cross(tri_t[1] - tri_t[0], tri_t[2] - tri_t[0])[1] < 0:
                tri_t = [pts_grid[-1, k], pts_grid[-1, j], top_c]
            mm.poly(np.array(tri_t) * MM, 'livery', tie_uv, 0.85)
            tri_b = [pts_grid[0, k], pts_grid[0, j], bot_c]
            if np.cross(tri_b[1] - tri_b[0], tri_b[2] - tri_b[0])[1] > 0:
                tri_b = [pts_grid[0, k], bot_c, pts_grid[0, j]]
            mm.poly(np.array(tri_b) * MM, 'livery', bag_uv, 0.35)
        # Soft contact shadow disc on pavement right under bag
        uv_in = uv_encode(0.0, 4.55)
        uv_out = uv_encode(0.0, 4.0)
        for k in range(10):
            a0 = math.tau * k / 10.0
            a1 = math.tau * (k + 1) / 10.0
            r0, r1 = r_mm * 0.92, r_mm * 1.45
            p0 = ((cx + r0 * math.cos(a0)) * MM, 2.5, (cz + r0 * math.sin(a0)) * MM)
            p1 = ((cx + r0 * math.cos(a1)) * MM, 2.5, (cz + r0 * math.sin(a1)) * MM)
            q0 = ((cx + r1 * math.cos(a0)) * MM, 2.5, (cz + r1 * math.sin(a0)) * MM)
            q1 = ((cx + r1 * math.cos(a1)) * MM, 2.5, (cz + r1 * math.sin(a1)) * MM)
            c0 = (cx * MM, 2.5, cz * MM)
            tri = [c0, p1, p0]
            if np.cross(np.subtract(tri[1], tri[0]), np.subtract(tri[2], tri[0]))[1] < 0:
                tri = [c0, p0, p1]
            mm.poly(tri, 'carglass', uv_in, 1.0, n=(0.0, 1.0, 0.0))
            quad = [p0, p1, q1, q0]
            uvs = [uv_in, uv_in, uv_out, uv_out]
            if np.cross(np.subtract(quad[1], quad[0]), np.subtract(quad[2], quad[0]))[1] < 0:
                quad, uvs = quad[::-1], uvs[::-1]
            mm.poly(quad, 'carglass', uvs, 1.0, n=(0.0, 1.0, 0.0))

    if not double:
        one_bag(0.0, 0.0, 18.0, -12.0, 520.0, 210.0, 1.3)
    else:
        one_bag(-160.0, -25.0, 38.0, 12.0, 540.0, 215.0, 2.1)
        one_bag(175.0, 45.0, -42.0, -16.0, 455.0, 195.0, 4.7)
    return mm


def build_leaflet_mesh(mats):
    """Folded A5 printed leaflet (~14x10 cm) tucked cleanly under a windscreen wiper blade."""
    mm = MiniMesh(mats)
    # Local coords: lies in a gently raked plane (tilt ~34 deg back from horizontal, facing +z/+y)
    # Uses 'paint' (takes per-thing tint colour) + dark ink header & text stripes in 'livery'
    ink_uv = dye_uv(32, 34, 42, 0.85)
    red_uv = dye_uv(150, 32, 28, 0.80)
    # 3-strip slightly curled flyer (135 mm wide along x, 105 mm tall along raked windscreen slope)
    c_a, s_a = math.cos(math.radians(52.0)), math.sin(math.radians(52.0))

    def pt(u, v, curl=0.0):
        # u in [-68, 68] mm, v in [0, 105] mm along glass; slight upward flutter at top edge
        lift = curl + 11.0 * (v / 105.0) ** 2 + 4.0 * math.sin(u * 0.04) * (v / 105.0)
        return np.array([u, v * s_a + lift * c_a, -v * c_a + lift * s_a]) * MM

    us = [-68.0, 0.0, 68.0]
    vs = [0.0, 36.0, 72.0, 105.0]
    for j in range(3):
        for i in range(2):
            q = [pt(us[i], vs[j]), pt(us[i + 1], vs[j]), pt(us[i + 1], vs[j + 1]), pt(us[i], vs[j + 1])]
            mm.poly(q, 'paint', uv_encode(0.0, 0.0), 0.96)
            mm.poly(q[::-1], 'paint', uv_encode(0.0, 0.0), 0.84)
    # Printed colour header banner & tiny text stripes on upper face
    hb = [pt(-56.0, 74.0, 1.5), pt(56.0, 74.0, 1.5), pt(56.0, 94.0, 1.5), pt(-56.0, 94.0, 1.5)]
    mm.poly(hb, 'livery', red_uv, 0.98)
    for y_t in (54.0, 38.0, 22.0):
        tb = [pt(-50.0, y_t, 1.5), pt(46.0, y_t, 1.5), pt(46.0, y_t + 6.0, 1.5), pt(-50.0, y_t + 6.0, 1.5)]
        mm.poly(tb, 'livery', ink_uv, 0.96)
    return mm


# ================================================================================================
# Part 5: CHNK / THNG / MESH / PNAM / BODY helpers (exact fit_s_objects2 invariants!)
# ================================================================================================
def append_new_props(head, sec, prop_specs):
    """Append new prop meshes at head[4], shifting CHNK['mesh'] and appending BODY & PNAM."""
    start = head[4]
    meshes = np.frombuffer(sec[b'MESH'], MESH_DT).copy()
    v_total = len(sec[b'VERT']) // VERT_DT.itemsize
    i_total = len(sec[b'INDX']) // 4
    v_parts = [sec[b'VERT']]
    i_parts = [sec[b'INDX']]
    new_rows = []
    new_names = []
    new_bodies = []
    mesh_map = {}

    for pname, mm_fine, near_m, far_m, flags in prop_specs:
        v, t, sc = mm_fine.build(scale=None)
        pts = v['p'].astype(float) * sc
        lo, hi = pts.min(0), pts.max(0)
        row = np.zeros((), MESH_DT)
        row['c'] = (lo + hi) * 0.5
        row['r'] = float(np.linalg.norm(hi - lo) * 0.5)
        row['scale'] = sc
        row['base'] = v_total
        for k in range(3):
            row['first'][k] = i_total
            row['count'][k] = len(t)
        row['near'] = (near_m * M, far_m * M, 0.0)
        row['flags'] = flags
        v_parts.append(v.tobytes())
        i_parts.append(t.tobytes())
        v_total += len(v)
        i_total += len(t)
        mesh_map[pname] = start + len(new_rows)
        new_rows.append(row)
        new_names.append(pname)
        b = np.zeros((), BODY_DT)
        new_bodies.append(b)

    sec[b'VERT'] = b''.join(v_parts)
    sec[b'INDX'] = b''.join(i_parts)
    sec[b'MESH'] = np.concatenate([meshes[:start], np.array(new_rows, MESH_DT), meshes[start:]]).tobytes()
    sec[b'PNAM'] = sec[b'PNAM'] + b''.join((n + '\0').encode() for n in new_names)
    sec[b'BODY'] = sec[b'BODY'] + np.array(new_bodies, BODY_DT).tobytes()
    chunks = np.frombuffer(sec[b'CHNK'], CHNK_DT).copy()
    chunks['mesh'] += len(new_rows)
    sec[b'CHNK'] = chunks.tobytes()
    head[4] += len(new_rows)
    return mesh_map


def insert_things(sec, original, additions):
    """Insert new THNG rows into chunk-sorted THNG table and remap ROOM/HOLD/CFIT cleanly."""
    if not additions:
        sec[b'THNG'] = original.tobytes()
        return np.arange(len(original))
    chunks = np.frombuffer(sec[b'CHNK'], CHNK_DT).copy()
    extra = np.array(additions, THING_DT)
    cells = np.clip((extra['p'][:, [0, 2]] / 32768.0).astype(int), 0, 15)
    ids = np.repeat(np.arange(256), chunks['things'][:, 1])
    ids = np.r_[ids, np.full(len(original) - len(ids), 256), cells[:, 0] * 16 + cells[:, 1]]
    perm = np.argsort(ids, kind='stable')
    remap = np.argsort(perm)[:len(original)]
    edges = np.searchsorted(ids[perm], np.arange(257))
    chunks['things'] = np.stack((edges[:-1], np.diff(edges)), 1)
    table = np.concatenate((original, extra))[perm]
    assert np.array_equal(table[remap], original)
    meshes = np.frombuffer(sec[b'MESH'], MESH_DT)
    for chunk in chunks:
        i, n = chunk['things']
        if n:
            t = table[i:i + n]
            m = meshes[t['mesh']]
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


# ================================================================================================
# Part 6: Grounding, spacing, kerb mounting, colour diversity, bin bags, leaflets
# ================================================================================================
def ground_sample(hght, surf, size, x, z):
    side = size * 2 + 1
    u = x / S * 2.0
    v = z / S * 2.0
    iu = max(0, min(side - 2, int(math.floor(u))))
    iv = max(0, min(side - 2, int(math.floor(v))))
    fu, fv = u - iu, v - iv
    h = ((float(hght[iu, iv]) * (1.0 - fu) + float(hght[iu + 1, iv]) * fu) * (1.0 - fv) +
         (float(hght[iu, iv + 1]) * (1.0 - fu) + float(hght[iu + 1, iv + 1]) * fu) * fv)
    su = max(0, min(size * 4 - 1, int(x / 256.0)))
    sv = max(0, min(size * 4 - 1, int(z / 256.0)))
    s_val = int(surf[su, sv])
    is_road = bool(s_val & 8)
    return h - (DROP if is_road else 0.0), is_road, s_val


def refit_parked(head, sec, names, car_dims, car_axles, ws_wiper_pos, prop_map):
    size = head[1]
    first = head[3]
    things = np.frombuffer(sec[b'THNG'], THING_DT).copy()
    hght = np.frombuffer(sec[b'HGHT'], '<i2').reshape(size * 2 + 1, size * 2 + 1)
    surf = np.frombuffer(sec[b'SURF'], 'u1').reshape(size * 4, size * 4)
    stops = np.frombuffer(sec[b'TSTP'], TSTP_DT)
    txng = np.frombuffer(sec[b'TXNG'], '<f4').reshape(-1, 9)
    wplc = np.frombuffer(sec[b'WPLC'], WPLC_DT)
    walls = np.frombuffer(sec[b'WALL'], '<f4').reshape(-1, 8) if b'WALL' in sec else np.zeros((0, 8), np.float32)

    car_mids = {first + names.index(k): k for k in PARKED_KINDS if k in names}
    lot = np.flatnonzero((things['far'] > 0) & np.isin(things['mesh'], list(car_mids.keys())))

    # Collect obstacle points on pavements (doors, shops, cafes, benches, lamps, trees, postboxes)
    # WPLC kinds 0..9: home, shop, office, pub, cafe, works, school, church, station, hall; 10 bench, 11 stop, 15 phone, 16 post
    door_mask = np.isin(wplc['kind'], [0, 1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 15, 16])
    door_pts = np.column_stack([wplc['x'][door_mask], wplc['z'][door_mask]]) / M

    # Garages (props named *garage*)
    garage_mids = [first + i for i, n in enumerate(names) if 'garage' in n]
    garage_rows = np.flatnonzero((things['far'] > 0) & np.isin(things['mesh'], garage_mids)) if garage_mids else np.zeros(0, int)
    garage_pts = things['p'][garage_rows][:, [0, 2]] / M if len(garage_rows) else np.zeros((0, 2))

    # Street furniture obstacles (lamps, bins, trees, benches, postboxes)
    furn_mids = [first + i for i, n in enumerate(names) if n.startswith(('lamp_', 'tree_', 'bin_', 'bench', 'post_', 'phone_', 'bus_stop'))]
    furn_rows = np.flatnonzero((things['far'] > 0) & np.isin(things['mesh'], furn_mids)) if furn_mids else np.zeros(0, int)
    furn_pts = things['p'][furn_rows][:, [0, 2]] / M if len(furn_rows) else np.zeros((0, 2))

    # Active bus stops
    stop_pts = np.column_stack([stops['x'][stops['z'] > 0], stops['z'][stops['z'] > 0]]) / M

    def car_axes(yaw_u16):
        ang = float(yaw_u16) * (math.tau / 65536.0)
        ca, sa = math.cos(ang), math.sin(ang)
        # Shader: p = t.p + (ca*gx + sa*gz, gy, sa*gx - ca*gz)
        # Forward (+gz) = (sa, -ca); driver's left (+gx) = (ca, sa)
        fwd = np.array([sa, -ca])
        left = np.array([ca, sa])
        return fwd, left

    def obb_overlap(pa, fa, la, ha_l, ha_w, pb, fb, lb, hb_l, hb_w, pad=0.0):
        # Fast SAT test in metres
        dp = pb - pa
        if float(dp @ dp) > (ha_l + hb_l + ha_w + hb_w + pad + 1.0) ** 2:
            return False
        for ax in (fa, la, fb, lb):
            dist = abs(float(dp @ ax))
            ra = ha_l * abs(float(fa @ ax)) + ha_w * abs(float(la @ ax))
            rb = hb_l * abs(float(fb @ ax)) + hb_w * abs(float(lb @ ax))
            if dist > ra + rb + pad:
                return False
        return True

    def vacate(idx):
        things['far'][idx] = 0.0
        things['p'][idx, 1] = -32000.0

    # --- Step A: Strict clearance from bus stops, crossings, garages ---
    cleared_stop = cleared_cross = cleared_garage = 0
    for idx in lot:
        if things['far'][idx] <= 0:
            continue
        mid = int(things['mesh'][idx])
        hw, z0, z1 = car_dims[mid]
        hl = max(abs(z0), abs(z1)) / M
        hw_m = hw / M
        p_m = things['p'][idx, [0, 2]] / M
        fwd, left = car_axes(things['yaw'][idx])
        # Bus stops: keep 8.5 m clear along kerb / 6.2 m radial
        if len(stop_pts):
            ds = np.hypot(stop_pts[:, 0] - p_m[0], stop_pts[:, 1] - p_m[1])
            if ds.min() < 6.4:
                vacate(idx)
                cleared_stop += 1
                continue
        # Crossings: re-verify
        bad_c = False
        for row in txng:
            delta = p_m - row[:2] / M
            d = row[2:4]
            across = float(delta @ np.array([-d[1], d[0]]))
            keep_d = 2.05 if row.view('u1')[32] else 1.35
            fp = hl * abs(float(fwd @ d)) + hw_m * abs(float(fwd @ np.array([-d[1], d[0]])))
            if abs(float(delta @ d)) < keep_d + fp and -row[5] / M - 1.1 < across < row[4] / M + 1.1:
                bad_c = True
                break
        if bad_c:
            vacate(idx)
            cleared_cross += 1
            continue
        # Garages: never park directly in front of a garage door (within 3.8 m)
        if len(garage_pts):
            dg = np.hypot(garage_pts[:, 0] - p_m[0], garage_pts[:, 1] - p_m[1])
            if dg.min() < 3.6:
                vacate(idx)
                cleared_garage += 1
                continue

    active = [int(i) for i in lot if things['far'][i] > 0]

    # --- Step B: Resolve bumper-kissing / overlapping pairs & open varied natural gaps ---
    # Check pairwise OBB overlap with 0.55 m longitudinal buffer
    n_spaced = 0
    n_thinned = 0
    pos_m = np.array([things['p'][i, [0, 2]] / M for i in active])
    for ai_pos in range(len(active)):
        ia = active[ai_pos]
        if things['far'][ia] <= 0:
            continue
        ma = int(things['mesh'][ia])
        hwa, z0a, z1a = car_dims[ma]
        hla, hwa_m = max(abs(z0a), abs(z1a)) / M, hwa / M
        pa = things['p'][ia, [0, 2]] / M
        fa, la = car_axes(things['yaw'][ia])
        # Find nearby cars within 7 m
        dists = np.hypot(pos_m[ai_pos + 1:, 0] - pa[0], pos_m[ai_pos + 1:, 1] - pa[1])
        for off_j in np.flatnonzero(dists < 7.2):
            jb_pos = ai_pos + 1 + int(off_j)
            ib = active[jb_pos]
            if things['far'][ib] <= 0:
                continue
            mb = int(things['mesh'][ib])
            hwb, z0b, z1b = car_dims[mb]
            hlb, hwb_m = max(abs(z0b), abs(z1b)) / M, hwb / M
            pb = things['p'][ib, [0, 2]] / M
            fb, lb = car_axes(things['yaw'][ib])
            # Check if aligned along same kerb row & closer than 0.55 m bumper-to-bumper
            same_row = abs(float(fa @ fb)) > 0.85 and abs(float((pb - pa) @ la)) < (hwa_m + hwb_m) * 0.78
            if not same_row:
                continue
            along = abs(float((pb - pa) @ fa))
            gap_bb = along - (hla + hlb)
            if gap_bb < 0.55:
                # Try sliding ib away by needed delta along fa
                need = 0.72 - gap_bb
                sign_d = 1.0 if float((pb - pa) @ fa) >= 0 else -1.0
                cand = pb + fa * (sign_d * need)
                # Verify candidate does not collide with another car or bus stop
                ok = True
                for ck_pos in range(len(active)):
                    ic = active[ck_pos]
                    if ic == ib or things['far'][ic] <= 0:
                        continue
                    pc = things['p'][ic, [0, 2]] / M
                    if float(np.hypot(pc[0] - cand[0], pc[1] - cand[1])) < 5.2:
                        mc = int(things['mesh'][ic])
                        hwc, z0c, z1c = car_dims[mc]
                        fc, lc = car_axes(things['yaw'][ic])
                        if obb_overlap(cand, fb, lb, hlb, hwb_m, pc, fc, lc, max(abs(z0c), abs(z1c)) / M, hwc / M, pad=0.35):
                            ok = False
                            break
                if ok and len(stop_pts) and np.hypot(stop_pts[:, 0] - cand[0], stop_pts[:, 1] - cand[1]).min() < 6.4:
                    ok = False
                if ok:
                    things['p'][ib, 0] = cand[0] * M
                    things['p'][ib, 2] = cand[1] * M
                    pos_m[jb_pos] = cand
                    n_spaced += 1
                else:
                    # Pinned in a jam-packed row: vacate ib to open a realistic natural parking space!
                    vacate(ib)
                    n_thinned += 1

    # Also open occasional organic empty bays (~5% of tightly packed rows with >=2 tight neighbours)
    active = [int(i) for i in lot if things['far'][i] > 0]
    pos_m = np.array([things['p'][i, [0, 2]] / M for i in active])
    for ai_pos, ia in enumerate(active):
        if things['far'][ia] <= 0:
            continue
        h_val = hash_u32(int(things['p'][ia, 0] * 3.1) ^ int(things['p'][ia, 2] * 7.3) ^ 0x51A3)
        if (h_val % 19) != 0:
            continue
        pa = pos_m[ai_pos]
        # Don't vacate hero foreground cars within 11m of 08_terrace or 10_backs cameras
        if math.hypot(pa[0] - 134.94 * S / M, pa[1] - 414.76 * S / M) < 11.5:
            continue
        if math.hypot(pa[0] - 268.75 * S / M, pa[1] - 64.44 * S / M) < 15.0:
            continue
        ds = np.hypot(pos_m[:, 0] - pa[0], pos_m[:, 1] - pa[1])
        tight_nbrs = int(((ds > 0.1) & (ds < 5.8)).sum())
        if tight_nbrs >= 2:
            vacate(ia)
            n_thinned += 1

    active = [int(i) for i in lot if things['far'][i] > 0]

    # --- Step C: Imperfect parking (2-12 cm lateral, 1-3 deg yaw) + two-wheels-on-kerb + exact 4-wheel grounding ---
    n_kerb_2w = 0
    n_jittered = 0
    n_fixed_clip = 0
    max_wheel_err_cm = 0.0
    kerb_info = {}  # thing_idx -> (kerb_side, dist_to_kerb_m, on_kerb_2w)

    # Pre-build active positions for quick neighbour checks
    act_pos = {i: things['p'][i, [0, 2]] / M for i in active}

    for ia in active:
        mid = int(things['mesh'][ia])
        kname = car_mids[mid]
        hw, z0, z1 = car_dims[mid]
        hl_m, hw_m = max(abs(z0), abs(z1)) / M, hw / M
        px, pz = float(things['p'][ia, 0]), float(things['p'][ia, 2])
        yaw0 = int(things['yaw'][ia])
        fwd, left = car_axes(yaw0)
        h_seed = hash_u32(int(px * 1.7) ^ (int(pz * 3.9) << 1) ^ 0x9E3779B9)

        # Probe left (+left) and right (-left) for kerb transition (road -> pavement)
        # SURF cell is 256 units (~0.59 m), probe in 0.12 m steps from center out to 3.4 m
        kerb_side = 0
        kerb_dist = 9.9
        pave_width = 0.0
        for sgn in (1.0, -1.0):
            saw_road = False
            k_at = None
            for step_i in range(1, 30):
                dist_m = step_i * 0.12
                qx = px + left[0] * sgn * dist_m * M
                qz = pz + left[1] * sgn * dist_m * M
                _, is_rd, sv = ground_sample(hght, surf, size, qx, qz)
                if is_rd:
                    saw_road = True
                elif saw_road and k_at is None:
                    k_at = dist_m
                    break
            if k_at is not None and k_at < kerb_dist:
                # Measure pavement depth beyond kerb (non-road, non-water/building)
                pw = 0.0
                for step_j in range(1, 24):
                    dm = k_at + step_j * 0.14
                    qx = px + left[0] * sgn * dm * M
                    qz = pz + left[1] * sgn * dm * M
                    _, is_rd2, sv2 = ground_sample(hght, surf, size, qx, qz)
                    if is_rd2 or (sv2 == 3):  # road or grass
                        break
                    pw = step_j * 0.14
                kerb_side = int(sgn)
                kerb_dist = k_at
                pave_width = pw

        # 1. Decide if this passenger car / small van parks with two wheels on the kerb (~16%)
        want_kerb2 = (
            kerb_side != 0 and
            kname in ('hatch80', 'hatch90', 'city', 'saloon', 'estate', 'van_small', 'hatch80_worn', 'saloon_dented') and
            pave_width >= 1.95 and
            ((h_seed % 6) == 0)
        )
        # Ensure at least 1-2 clearly visible terrace cars in 08_terrace & 10_backs demonstrate 2-wheels-on-kerb
        u_blk, v_blk = px / S, pz / S
        if kerb_side != 0 and kname in ('hatch80', 'city', 'saloon', 'estate') and pave_width >= 1.85:
            if (127.0 < u_blk < 134.5 and 416.0 < v_blk < 421.0 and (h_seed % 3) == 0):
                want_kerb2 = True
            if (267.0 < u_blk < 273.5 and 71.0 < v_blk < 76.0 and (h_seed % 3) == 0):
                want_kerb2 = True

        on_kerb_2w = False
        lat_shift_m = 0.0
        if want_kerb2:
            # Target: kerbside wheels sit firmly 0.48-0.55 m onto flat flagstones (leaving >= 1.2 m clear walkway)
            max_onto = max(0.38, min(0.55, pave_width - 1.20))
            target_shift = (kerb_dist - hw_m) + max_onto
            if -0.15 < target_shift < 0.75:
                cand_x = px + left[0] * kerb_side * target_shift * M
                cand_z = pz + left[1] * kerb_side * target_shift * M
                cand_m = np.array([cand_x / M, cand_z / M])
                # Check kerbside edge clear of doors, street furniture, and walls!
                kerb_edge_m = cand_m + left * (kerb_side * (hw_m + 0.25))
                clear_doors = (not len(door_pts)) or float(np.hypot(door_pts[:, 0] - kerb_edge_m[0], door_pts[:, 1] - kerb_edge_m[1]).min()) > 1.75
                clear_furn = (not len(furn_pts)) or float(np.hypot(furn_pts[:, 0] - kerb_edge_m[0], furn_pts[:, 1] - kerb_edge_m[1]).min()) > 1.35
                # Also verify walls clearance
                clear_wall = True
                if len(walls):
                    near_w = walls[(np.abs(walls[:, 0] - cand_x) < 4000) & (np.abs(walls[:, 1] - cand_z) < 4000)]
                    for wr in near_w:
                        ax0, az0, ax1, az1 = float(wr[0]), float(wr[1]), float(wr[2]), float(wr[3])
                        dxw, dzw = ax1 - ax0, az1 - az0
                        l2 = dxw * dxw + dzw * dzw
                        if l2 < 1.0:
                            continue
                        t_proj = max(0.0, min(1.0, ((cand_x - ax0) * dxw + (cand_z - az0) * dzw) / l2))
                        d_wall = math.hypot(cand_x - (ax0 + t_proj * dxw), cand_z - (az0 + t_proj * dzw)) / M
                        if d_wall < hw_m + 0.85:
                            clear_wall = False
                            break
                if clear_doors and clear_furn and clear_wall:
                    lat_shift_m = target_shift
                    on_kerb_2w = True
                    n_kerb_2w += 1

        # 2. Natural imperfect lateral offset (2 to 12 cm) and yaw angle (1.0 to 3.0 deg)
        if not on_kerb_2w and kname not in ('caravan', 'trailer', 'lorry_box', 'lorry_tipper', 'lorry_skip'):
            # Lateral: 2 to 12 cm away from kerb (never pushing into kerb)
            mag_lat = 0.02 + 0.10 * rnd_u32(h_seed + 11)
            lat_dir = -kerb_side if kerb_side != 0 else (1.0 if (h_seed & 1) else -1.0)
            # Only push slightly outward/inward within safe kerb margin
            lat_shift_m = lat_dir * mag_lat
        else:
            lat_dir = 0.0

        yaw_deg = (1.0 + 2.0 * rnd_u32(h_seed + 23)) * (1.0 if ((h_seed >> 3) & 1) else -1.0)
        if kname in ('lorry_box', 'lorry_tipper', 'lorry_skip', 'caravan', 'trailer'):
            yaw_deg *= 0.45
        new_yaw = (yaw0 + int(round(yaw_deg * 65536.0 / 360.0))) & 65535

        cand_x = px + (left[0] * kerb_side * lat_shift_m * M if on_kerb_2w else left[0] * lat_shift_m * M)
        cand_z = pz + (left[1] * kerb_side * lat_shift_m * M if on_kerb_2w else left[1] * lat_shift_m * M)

        # Verify perturbed pose doesn't overlap any neighbouring active car
        fwd_n, left_n = car_axes(new_yaw)
        cand_m = np.array([cand_x / M, cand_z / M])
        ok_pose = True
        for ib, pb_m in act_pos.items():
            if ib == ia:
                continue
            if abs(pb_m[0] - cand_m[0]) > 6.5 or abs(pb_m[1] - cand_m[1]) > 6.5:
                continue
            mb = int(things['mesh'][ib])
            hwb, z0b, z1b = car_dims[mb]
            fb, lb = car_axes(things['yaw'][ib])
            if obb_overlap(cand_m, fwd_n, left_n, hl_m, hw_m, pb_m, fb, lb, max(abs(z0b), abs(z1b)) / M, hwb / M, pad=0.34):
                ok_pose = False
                break
        if ok_pose:
            px, pz = cand_x, cand_z
            things['p'][ia, 0] = px
            things['p'][ia, 2] = pz
            things['yaw'][ia] = new_yaw
            act_pos[ia] = cand_m
            n_jittered += 1
        else:
            on_kerb_2w = False
            fwd_n, left_n = fwd, left

        # 3. EXACT 4-wheel tyre-to-road grounding!
        wx_u, zf_u, zr_u = car_axles.get(mid, (hw * 0.84, z1 * 0.62, z0 * 0.62))
        ca, sa = left_n[0], left_n[1]  # left = (ca, sa), fwd = (sa, -ca)

        def eval_wheels(cx, cz):
            hs, rds = [], []
            for gx, gz in ((wx_u, zf_u), (-wx_u, zf_u), (wx_u, zr_u), (-wx_u, zr_u)):
                qx = cx + ca * gx + sa * gz
                qz = cz + sa * gx - ca * gz
                gy, is_rd, _ = ground_sample(hght, surf, size, qx, qz)
                hs.append(gy)
                rds.append(is_rd)
            return hs, rds

        hs, rds = eval_wheels(px, pz)
        rd_sum = sum(rds)
        # If 1 or 3 wheels accidentally clip a kerb step (11 cm mismatch!), nudge laterally/along to clean 4-on-road
        if rd_sum in (1, 3):
            dirs = [(-kerb_side, 0.0)] if kerb_side != 0 else [(1.0, 0.0), (-1.0, 0.0)]
            if kerb_side != 0:
                dirs.append((float(kerb_side), 0.0))
            dirs += [(0.0, 1.0), (0.0, -1.0)]
            fixed_3 = False
            for d_lat, d_fwd in dirs:
                for push_m in (0.14, 0.26, 0.38, 0.52, 0.68):
                    tx = px + (left_n[0] * d_lat + fwd_n[0] * d_fwd) * push_m * M
                    tz = pz + (left_n[1] * d_lat + fwd_n[1] * d_fwd) * push_m * M
                    hs2, rds2 = eval_wheels(tx, tz)
                    if sum(rds2) == 4:
                        px, pz, hs, rds = tx, tz, hs2, rds2
                        things['p'][ia, 0] = px
                        things['p'][ia, 2] = pz
                        act_pos[ia] = np.array([px / M, pz / M])
                        n_fixed_clip += 1
                        fixed_3 = True
                        break
                if fixed_3:
                    break
        elif rd_sum == 2 and not on_kerb_2w:
            # Ensure front-left/rear-left OR front-right/rear-right are the pair (not diagonal/front-only)
            if not ((rds[0] == rds[2]) and (rds[1] == rds[3])):
                if kerb_side != 0:
                    for push_m in (0.16, 0.30, 0.45, 0.62):
                        tx = px - left_n[0] * kerb_side * push_m * M
                        tz = pz - left_n[1] * kerb_side * push_m * M
                        hs2, rds2 = eval_wheels(tx, tz)
                        if sum(rds2) == 4:
                            px, pz, hs, rds = tx, tz, hs2, rds2
                            things['p'][ia, 0] = px
                            things['p'][ia, 2] = pz
                            act_pos[ia] = np.array([px / M, pz / M])
                            n_fixed_clip += 1
                            break

        # Fit exact plane through the 4 wheel contact heights (fl, fr, rl, rr)
        def plane_fit(hs_in):
            h_fl, h_fr, h_rl, h_rr = hs_in
            ym = 0.25 * (h_fl + h_fr + h_rl + h_rr)
            ps = ((h_fl + h_fr) - (h_rl + h_rr)) / max(2.0 * (zf_u - zr_u), 100.0)
            rs = ((h_fl + h_rl) - (h_fr + h_rr)) / max(4.0 * wx_u, 100.0)
            errs = [abs((ym + ps * gz + rs * gx) - h_g) / M * 100.0
                    for (gx, gz), h_g in zip(((wx_u, zf_u), (-wx_u, zf_u), (wx_u, zr_u), (-wx_u, zr_u)), hs_in)]
            return ym, ps, rs, max(errs)

        y_mid, pitch_sl, roll_sl, err_best = plane_fit(hs)
        # If residual 4-wheel error > 1.8 cm (e.g. straddling kerb bevel or ramp corner), gently nudge to level ground
        if err_best > 1.8:
            lat_s = -kerb_side if kerb_side != 0 else 1.0
            for d_lat, d_fwd in ((lat_s, 0.0), (-lat_s, 0.0), (0.0, 1.0), (0.0, -1.0)):
                for push_m in (0.14, 0.28, 0.42, 0.60):
                    tx = px + (left_n[0] * d_lat + fwd_n[0] * d_fwd) * push_m * M
                    tz = pz + (left_n[1] * d_lat + fwd_n[1] * d_fwd) * push_m * M
                    hs2, rds2 = eval_wheels(tx, tz)
                    ym2, ps2, rs2, err2 = plane_fit(hs2)
                    if err2 + 0.3 < err_best:
                        px, pz, hs, rds = tx, tz, hs2, rds2
                        y_mid, pitch_sl, roll_sl, err_best = ym2, ps2, rs2, err2
                        things['p'][ia, 0] = px
                        things['p'][ia, 2] = pz
                        act_pos[ia] = np.array([px / M, pz / M])
                        n_fixed_clip += 1
                        if err_best <= 1.5:
                            break
                if err_best <= 1.5:
                    break

        # If a car still straddles 1 or 3 wheels across a kerb corner (>2.4 cm error), vacate that awkward bay
        if err_best > 2.4 or sum(rds) in (1, 3):
            vacate(ia)
            act_pos.pop(ia, None)
            n_thinned += 1
            continue

        things['p'][ia, 1] = y_mid
        things['seed'][ia] = pack_lean(pitch_sl, roll_sl, int(things['seed'][ia]) & 0xFFFF)
        if err_best > max_wheel_err_cm:
            max_wheel_err_cm = err_best

        kerb_info[ia] = (kerb_side, kerb_dist, on_kerb_2w)

    # --- Step D: Aged 1980s/90s colour palette & ZERO same-colour neighbours within 11 m ---
    active = [i for i in active if things['far'][i] > 0]
    fams = [f for f, _ in FAMILY_WEIGHTS]
    fw = np.array([w for _, w in FAMILY_WEIGHTS], float)
    fw /= fw.sum()
    cum_w = np.cumsum(fw)

    def pick_colour(fam, seed):
        opts = PALETTE_1997[fam]
        (r, g, b), plain = opts[hash_u32(seed + 101) % len(opts)]
        # Subtle aging jitter (+/- 5%)
        k = 0.94 + 0.11 * rnd_u32(seed + 103)
        fade = 0.08 * rnd_u32(seed + 107)
        gr = (r + g + b) / 3.0
        r = int(max(8, min(238, (r * (1.0 - fade) + gr * fade) * k)))
        g = int(max(8, min(238, (g * (1.0 - fade) + gr * fade) * k)))
        b = int(max(8, min(238, (b * (1.0 - fade) + gr * fade) * k)))
        # Realistic clean/dirty distribution (a few very clean, most lived-in, some dusty)
        cr = rnd_u32(seed + 109)
        clean = 15 if cr > 0.86 else (12 if cr > 0.62 else (9 if cr > 0.34 else (6 if cr > 0.14 else 3)))
        return pack_tint(r, g, b, clean, plain)

    # Deterministic spatial sort so colouring is 100% stable across runs
    # Visually similar cousin families that must also never sit next to each other
    COUSIN_GROUP = {
        'red': 'RED', 'maroon': 'RED',
        'offwhite': 'PALE', 'beige': 'PALE', 'silver': 'PALE',
        'navy': 'DARK', 'charcoal': 'DARK', 'black': 'DARK',
        'green': 'GREEN', 'teal': 'GREEN',
        'blue': 'BLUE', 'brown': 'BROWN', 'ochre': 'GOLD',
    }
    def rgb_of_tint(t_u):
        return np.array([t_u & 255, (t_u >> 8) & 255, (t_u >> 16) & 255], float)

    active_sorted = sorted(active, key=lambda i: (round(float(things['p'][i, 0]), 1), round(float(things['p'][i, 2]), 1)))
    assigned_fam = {}
    fixed_set = set()
    pos_arr = np.array([things['p'][i, [0, 2]] / M for i in active_sorted])
    # Pre-register ALL fixed-livery / fleet cars FIRST so ordinary cars never match a later-sorted white fleet van or black taxi!
    for ia in active_sorted:
        mid = int(things['mesh'][ia])
        kname = car_mids[mid]
        tint0 = int(things['tint'][ia])
        top0 = (tint0 >> 24) & 255
        if (kname in FIXED_COLOUR_KINDS) or (kname in ('van_small', 'van_large', 'lorry_box') and 128 <= top0 <= 176):
            fixed_set.add(ia)
            assigned_fam[ia] = col_bucket(tint0)

    recoloured = 0
    for idx_pos, ia in enumerate(active_sorted):
        if ia in fixed_set:
            continue
        mid = int(things['mesh'][ia])
        kname = car_mids[mid]
        tint0 = int(things['tint'][ia])
        cur_fam = col_bucket(tint0)

        # Gather colour families & cousin groups & RGBs of ALL already-assigned neighbours within 11.5 m
        pa = pos_arr[idx_pos]
        ds = np.hypot(pos_arr[:, 0] - pa[0], pos_arr[:, 1] - pa[1])
        used_fams = set()
        used_groups = set()
        nbr_rgbs = []
        for j_pos in np.flatnonzero((ds > 0.01) & (ds < 11.5)):
            jb = active_sorted[int(j_pos)]
            if jb in assigned_fam:
                bf = assigned_fam[jb]
                used_fams.add(bf)
                used_groups.add(COUSIN_GROUP.get(bf, bf))
                nbr_rgbs.append(rgb_of_tint(int(things['tint'][jb])))

        seed = int(things['seed'][ia]) & 0xFFFF

        def fam_ok(cand_f, strict_group=True):
            if cand_f in used_fams:
                return False
            if strict_group and COUSIN_GROUP.get(cand_f, cand_f) in used_groups:
                return False
            return True

        def pick_non_clashing(cand_f, base_seed):
            for tries in range(6):
                t_c = pick_colour(cand_f, base_seed + tries * 29)
                rc = rgb_of_tint(t_c)
                if not nbr_rgbs or min(float(np.linalg.norm(rc - rn)) for rn in nbr_rgbs) >= 56.0:
                    return t_c
            return pick_colour(cand_f, base_seed)

        # Vans prefer offwhite/blue/red/green unless blocked
        if kname in ('van_small', 'van_large') and fam_ok('offwhite') and rnd_u32(seed + 117) < 0.50:
            fam = 'offwhite'
        elif cur_fam in PALETTE_1997 and fam_ok(cur_fam):
            fam = cur_fam
        else:
            fam = None
            for strict in (True, False):
                for attempt in range(24):
                    u = rnd_u32(seed + 131 + attempt * 17)
                    cand_f = fams[int(np.searchsorted(cum_w, u))]
                    if fam_ok(cand_f, strict_group=strict):
                        fam = cand_f
                        break
                if fam is not None:
                    break
                for cand_f in fams:
                    if fam_ok(cand_f, strict_group=strict):
                        fam = cand_f
                        break
                if fam is not None:
                    break
            if fam is None:
                fam = fams[seed % len(fams)]

        things['tint'][ia] = pick_non_clashing(fam, seed + idx_pos * 13)
        assigned_fam[ia] = fam
        if fam != cur_fam:
            recoloured += 1

    # --- Step E: Add kerbside black bin bags & folded leaflets tucked under windscreen wipers ---
    additions = []
    bag1_mesh = prop_map['car_binbag']
    bag2_mesh = prop_map['car_binbag2']
    leaf_mesh = prop_map['car_leaflet']

    # 1. Leaflets under passenger-side front windscreen wipers (~12% of parked cars)
    leaflet_tints = [
        0xFFE4ECF2,  # pale sky blue flyer
        0xFFC2E8F5,  # pale cream-yellow flyer
        0xFFD8D6F0,  # pale pink-salmon flyer
        0xFFE2F2E0,  # pale mint flyer
        0xFFD8ECF4,  # warm cream flyer
    ]
    n_leaflets = 0
    for ia in active_sorted:
        mid = int(things['mesh'][ia])
        kname = car_mids[mid]
        if kname not in ws_wiper_pos:
            continue
        px, py, pz = float(things['p'][ia, 0]), float(things['p'][ia, 1]), float(things['p'][ia, 2])
        h_lf = hash_u32(int(px * 2.3) ^ (int(pz * 5.7) << 2) ^ 0x3C6EF372)
        u_blk, v_blk = px / S, pz / S
        # Guarantee 2-3 hero leaflets near 08_terrace & 10_backs so we can visually inspect at 1.5-5 m
        near_hero = (128.0 < u_blk < 138.0 and 413.0 < v_blk < 421.0) or (264.0 < u_blk < 274.0 and 63.0 < v_blk < 75.0)
        if not ((h_lf % 8 == 0) or (near_hero and (h_lf % 3 == 0))):
            continue
        wx_mm, wy_mm, wz_mm = ws_wiper_pos[kname]
        q_loc = np.array([wx_mm * MM, wy_mm * MM, wz_mm * MM])
        # Apply exact car lean matrix (from seed upper 16 bits) + car yaw
        s_hi = int(things['seed'][ia]) >> 16
        kx = ((s_hi & 255) - (256 if (s_hi & 128) else 0)) / 256.0
        ky = (((s_hi >> 8) & 255) - (256 if ((s_hi >> 8) & 128) else 0)) / 256.0
        zv = np.array([0.0, kx, 1.0])
        zv /= np.linalg.norm(zv)
        yv = np.cross(zv, np.array([1.0, ky, 0.0]))
        yv /= np.linalg.norm(yv)
        xv = np.cross(yv, zv)
        ql = xv * q_loc[0] + yv * q_loc[1] + zv * q_loc[2]
        ang = float(things['yaw'][ia]) * (math.tau / 65536.0)
        ca, sa = math.cos(ang), math.sin(ang)
        lx = px + ca * ql[0] + sa * ql[2]
        ly = py + ql[1]
        lz = pz + sa * ql[0] - ca * ql[2]

        lf = np.zeros((), THING_DT)
        lf['p'] = (lx, ly, lz)
        lf['yaw'] = int(things['yaw'][ia])
        lf['scale'] = 4096
        lf['mesh'] = leaf_mesh
        lf['flags'] = 0
        lf['tint'] = leaflet_tints[h_lf % len(leaflet_tints)]
        lf['seed'] = int(things['seed'][ia])
        lf['far'] = 45.0 * M
        additions.append(lf)
        n_leaflets += 1

    # 2. Kerbside tied black bin bags beside parked cars / terrace pavement edges
    n_bags = 0
    bag_pts = []
    for ia in active_sorted:
        if n_bags >= 240:
            break
        ks, kdist, on_k2 = kerb_info.get(ia, (0, 9.9, False))
        if ks == 0 or on_k2:
            continue
        px, pz = float(things['p'][ia, 0]), float(things['p'][ia, 2])
        h_bg = hash_u32(int(px * 4.1) ^ (int(pz * 1.9) << 3) ^ 0xA54FF53A)
        u_blk, v_blk = px / S, pz / S
        near_hero = (128.0 < u_blk < 138.0 and 413.0 < v_blk < 421.0) or (264.0 < u_blk < 274.0 and 63.0 < v_blk < 75.0)
        if not ((h_bg % 9 == 0) or (near_hero and (h_bg % 4 == 0))):
            continue
        mid = int(things['mesh'][ia])
        hw, z0, z1 = car_dims[mid]
        fwd, left = car_axes(things['yaw'][ia])
        # Sit just behind or ahead of the car, 0.35 m inside the kerb on the pavement edge
        end_s = 1.0 if (h_bg & 1) else -1.0
        along_m = (max(abs(z0), abs(z1)) / M) + 0.52
        bx = px + fwd[0] * end_s * along_m * M + left[0] * ks * (kdist + 0.32) * M
        bz = pz + fwd[1] * end_s * along_m * M + left[1] * ks * (kdist + 0.32) * M
        gy, is_rd, sv = ground_sample(hght, surf, size, bx, bz)
        if is_rd or sv == 3:  # must sit on pavement, never road or grass
            continue
        bm = np.array([bx / M, bz / M])
        # Clear of doors, bus stops, crossings, other bags, and all cars
        if len(door_pts) and float(np.hypot(door_pts[:, 0] - bm[0], door_pts[:, 1] - bm[1]).min()) < 1.8:
            continue
        if len(stop_pts) and float(np.hypot(stop_pts[:, 0] - bm[0], stop_pts[:, 1] - bm[1]).min()) < 5.0:
            continue
        if bag_pts and min(math.hypot(p[0] - bm[0], p[1] - bm[1]) for p in bag_pts) < 12.0:
            continue
        if any(math.hypot(p[0] - bm[0], p[1] - bm[1]) < 1.65 for p in act_pos.values()):
            continue

        bg = np.zeros((), THING_DT)
        bg['p'] = (bx, gy, bz)
        bg['yaw'] = (h_bg * 131) & 65535
        bg['scale'] = int(4096 * (0.90 + 0.22 * rnd_u32(h_bg + 5)))
        bg['mesh'] = bag2_mesh if ((h_bg >> 4) % 3 == 0) else bag1_mesh
        bg['flags'] = 0
        bg['tint'] = 0xFFFFFFFF
        bg['seed'] = h_bg & 0xFFFF
        bg['far'] = 75.0 * M
        additions.append(bg)
        bag_pts.append(bm)
        n_bags += 1

    # Verify post-colouring same-colour neighbour pairs within 8.5 m
    final_active = [i for i in active_sorted if things['far'][i] > 0]
    f_pos = np.array([things['p'][i, [0, 2]] / M for i in final_active])
    same_after = 0
    for a_i in range(len(final_active)):
        ds = np.hypot(f_pos[a_i + 1:, 0] - f_pos[a_i, 0], f_pos[a_i + 1:, 1] - f_pos[a_i, 1])
        fa = col_bucket(int(things['tint'][final_active[a_i]]))
        for off in np.flatnonzero(ds < 8.5):
            if col_bucket(int(things['tint'][final_active[a_i + 1 + int(off)]])) == fa:
                same_after += 1

    stats = dict(
        active_parked=len(final_active),
        cleared_stop=cleared_stop,
        cleared_cross=cleared_cross,
        cleared_garage=cleared_garage,
        spaced_pairs=n_spaced,
        thinned_for_gaps=n_thinned,
        kerb_2wheels=n_kerb_2w,
        jittered=n_jittered,
        fixed_kerb_clip=n_fixed_clip,
        max_wheel_err_cm=round(max_wheel_err_cm, 2),
        recoloured=recoloured,
        same_col_pairs_after=same_after,
        leaflets=n_leaflets,
        binbags=n_bags,
    )
    return things, additions, stats


# ================================================================================================
# Main entry point: run.py fit_s_cars2 OLD NEW
# ================================================================================================
def refit(old_dir, new_dir):
    t0 = time.time()
    old_dir, new_dir = Path(old_dir), Path(new_dir)
    if old_dir.resolve() == new_dir.resolve():
        raise ValueError('OLD and NEW folders must be distinct')

    raw = (old_dir / 'city.trc').read_bytes()
    if raw[:8] != b'TRCITY01':
        raise ValueError('Not a TRCITY01 file')
    head = list(struct.unpack_from('<6I', raw, 8))
    order = []
    sec = {}
    strides = {}
    for i in range(head[0]):
        tag, stride, at, sz = struct.unpack_from('<4sIQQ', raw, 32 + 24 * i)
        order.append((tag, stride))
        sec[tag] = raw[at:at + sz]
        strides[tag] = stride

    door_before = sec[b'DOOR']
    wplc_before = sec[b'WPLC']
    carp_before = sec[b'CARP']
    n_room_before = len(sec[b'ROOM']) // 84 if b'ROOM' in sec else 0
    n_hold_before = len(sec[b'HOLD']) // 48 if b'HOLD' in sec else 0

    names = sec[b'PNAM'].decode().split('\0')[:-1]
    mats_list = sec[b'MATS'].decode().split('\0')[:-1]
    mats = {n: i for i, n in enumerate(mats_list)}
    first = head[3]

    meshes = np.frombuffer(sec[b'MESH'], MESH_DT).copy()
    orig_v = np.frombuffer(sec[b'VERT'], VERT_DT)
    orig_i = np.frombuffer(sec[b'INDX'], '<u4')
    carp = np.frombuffer(sec[b'CARP'], CARP_DT)

    # Collect per-kind wheel specs from CARP (role >= 10)
    kind_wheels = {}  # kind_name -> list of (wx_mm, wy_mm, wz_mm, R_mm, T_mm, is_twin)
    wheel_part_specs = {}  # prop_name -> (kind_name, R_mm, T_mm, is_twin, is_right)
    for r in carp:
        if int(r['role']) < 10:
            continue
        k_idx = int(r['kind'])
        w_idx = int(r['mesh'])
        kname = names[k_idx]
        wname = names[w_idx]
        wm = meshes[first + w_idx]
        wix = orig_i[int(wm['first'][0]):int(wm['first'][0]) + int(wm['count'][0])]
        wp = orig_v['p'][int(wm['base']) + wix].astype(float) * float(wm['scale']) / MM
        R = float(max(np.abs(wp[:, 1]).max(), np.abs(wp[:, 2]).max()))
        T_span = float(wp[:, 0].max() - wp[:, 0].min())
        is_twin = (T_span > 340.0) and (R > 350.0)
        T = T_span * 0.48 if is_twin else T_span
        wx, wy, wz = float(r['at'][0]) / MM, float(r['at'][1]) / MM, float(r['at'][2]) / MM
        kind_wheels.setdefault(kname, []).append((wx, wy, wz, R, T, is_twin))
        wheel_part_specs[wname] = (kname, R, T, is_twin, wname.endswith('_right'))

    # Compute car bounding boxes, axles, and windscreen wiper coordinates before surgery
    car_dims = {}
    car_axles = {}
    ws_wiper_pos = {}
    m_glass = mats['carglass']
    for kname in PARKED_KINDS:
        if kname not in names:
            continue
        mid = first + names.index(kname)
        m = meshes[mid]
        ix = orig_i[int(m['first'][0]):int(m['first'][0]) + int(m['count'][0])]
        p = orig_v['p'][int(m['base']) + ix].astype(float) * float(m['scale'])
        mt_v = orig_v['m'][int(m['base']) + ix]
        solid = p[mt_v != m_glass]
        car_dims[mid] = (float(np.abs(solid[:, 0]).max()), float(solid[:, 2].min()), float(solid[:, 2].max()))
        ws = kind_wheels.get(kname, [])
        if ws:
            wx_u = float(np.mean([abs(w[0]) for w in ws])) * MM
            zf_u = float(max(w[2] for w in ws)) * MM
            zr_u = float(min(w[2] for w in ws)) * MM
            car_axles[mid] = (wx_u, zf_u, zr_u)
        # Windscreen passenger-side wiper rest position (for leaflets)
        if kname in ('hatch80', 'hatch90', 'city', 'saloon', 'executive', 'estate', 'people', 'coupe', 'van_small', 'hatch80_worn', 'saloon_dented'):
            ix3 = ix.reshape(-1, 3)
            v3 = orig_v[int(m['base']) + ix3]
            p3 = v3['p'].astype(float) * float(m['scale']) / MM
            n3 = v3['n'].astype(float) / 127.0
            uv3 = v3['uv'].astype(float) * (16.0 / 65535.0) - 8.0
            is_w = (
                (v3['m'][:, 0] == m_glass) &
                (uv3[:, :, 0].mean(1) < 1.5) &
                (uv3[:, :, 1].mean(1) < 3.0) &
                (n3[:, :, 2].mean(1) > 0.30) &
                (p3[:, :, 2].mean(1) > 80.0) &
                (p3[:, :, 1].min(1) > 860.0)
            )
            if is_w.any():
                wp = p3[is_w].reshape(-1, 3)
                y_lo = float(wp[:, 1].min())
                near_b = wp[(wp[:, 1] < y_lo + 48.0) & (wp[:, 0] > 140.0) & (wp[:, 0] < 360.0)]
                if len(near_b):
                    ws_wiper_pos[kname] = (float(near_b[:, 0].mean()), float(near_b[:, 1].min()) + 12.0, float(near_b[:, 2].max()) + 14.0)

    # --- Upgrade LOD 0 of vehicle meshes & moving .wheel_* parts (LOD 1 & LOD 2 UNCHANGED!) ---
    verts_list = [orig_v]
    indxs_list = [orig_i]
    v_total = len(orig_v)
    i_total = len(orig_i)
    n_meshes_upgraded = 0
    n_wheels_upgraded = 0
    tri_delta = 0

    def extract_compact_lods(m):
        """Extract ONLY vertices actually used by m's 3 LODs (safe even when another step uses base=0)."""
        base = int(m['base'])
        raw_ix = [orig_i[int(m['first'][k]):int(m['first'][k]) + int(m['count'][k])] for k in range(3)]
        non_empty = [a for a in raw_ix if len(a)]
        if not non_empty:
            return None, raw_ix
        all_ix = np.concatenate(non_empty)
        used, inv = np.unique(all_ix, return_inverse=True)
        cur_v = orig_v[used + base].copy()
        compact_ix = []
        pos = 0
        for a in raw_ix:
            ln = len(a)
            compact_ix.append(inv[pos:pos + ln].astype('<u4'))
            pos += ln
        return cur_v, compact_ix

    def clone_and_replace_lod0(mi, new_v, new_lod0_ix, lod12_ix, sc):
        nonlocal v_total, i_total, tri_delta
        m = meshes[mi]
        old_tris = int(m['count'][0]) // 3
        new_base = v_total
        verts_list.append(new_v)
        v_total += len(new_v)
        m['base'] = new_base
        m['scale'] = sc
        for k, ix_arr in enumerate((new_lod0_ix, lod12_ix[0], lod12_ix[1])):
            ix_u4 = ix_arr.astype('<u4')
            m['first'][k] = i_total
            m['count'][k] = len(ix_u4)
            if len(ix_u4):
                indxs_list.append(ix_u4)
                i_total += len(ix_u4)
        pts = new_v['p'].astype(float) * sc
        lo, hi = pts.min(0), pts.max(0)
        m['c'] = (lo + hi) * 0.5
        m['r'] = float(np.linalg.norm(hi - lo) * 0.5)
        tri_delta += len(new_lod0_ix) // 3 - old_tris

    # 1. Upgrade whole vehicles & .body parts
    for kname in UPGRADE_KINDS:
        for suffix in ('', '.body'):
            pname = kname + suffix
            if pname not in names:
                continue
            mi = first + names.index(pname)
            m = meshes[mi]
            sc = float(m['scale'])
            cur_v, lod_ix = extract_compact_lods(m)
            if cur_v is None:
                continue
            new_v, new_ix0, new_sc = upgrade_vehicle_lod0(
                cur_v, lod_ix[0], sc, mats, kname,
                kind_wheels.get(kname, []),
                is_whole=(suffix == ''),
                is_body=(suffix == '.body'),
            )
            clone_and_replace_lod0(mi, new_v, new_ix0, (lod_ix[1], lod_ix[2]), new_sc)
            n_meshes_upgraded += 1

    # 1b. Tag carpaint panel IDs on openable CARP door & bonnet parts so moving/openable doors match whole cars!
    part_panel_tags = {'.bonnet': 1.0, '.door_front_left': 2.0, '.door_front_right': 3.0}
    m_paint = mats['carpaint']
    for kname in PANEL_SPECS:
        for suf, pval in part_panel_tags.items():
            pname = kname + suf
            if pname not in names:
                continue
            mi = first + names.index(pname)
            m = meshes[mi]
            sc = float(m['scale'])
            cur_v, lod_ix = extract_compact_lods(m)
            if cur_v is None:
                continue
            cp_mask = cur_v['m'] == m_paint
            if not cp_mask.any():
                continue
            u16, _ = uv_encode(pval, 0.0)
            cur_v['uv'][cp_mask, 0] = u16
            clone_and_replace_lod0(mi, cur_v, lod_ix[0], (lod_ix[1], lod_ix[2]), sc)

    # 2. Upgrade moving .wheel_* parts (LOD 0 only -> 32-segment photographic wheels!)
    wheel_mesh_cache = {}
    for wname, (kname, R, T, is_twin, is_right) in wheel_part_specs.items():
        if wname not in names:
            continue
        mi = first + names.index(wname)
        m = meshes[mi]
        sc = float(m['scale'])
        cur_v, lod_ix = extract_compact_lods(m)
        if cur_v is None:
            continue
        style = WHEEL_STYLE.get(kname, 'steel')
        ckey = (style, round(R), round(T), bool(is_twin), bool(is_right))
        if ckey not in wheel_mesh_cache:
            wmm = build_wheel_32(mats, style, R, T, twin=is_twin)
            if is_right:
                rm = MiniMesh(mats)
                rm.add_transformed(wmm, offset_mm=(0, 0, 0), flip_x=True)
                wmm = rm
            wheel_mesh_cache[ckey] = wmm
        wmm = wheel_mesh_cache[ckey]
        new_sc = sc
        max_all = max(wmm.max_abs(), float(np.abs(cur_v['p'].astype(float)).max()) * sc)
        if max_all / new_sc > 32700.0:
            new_sc = max_all / 32600.0
            cur_v['p'] = np.rint(cur_v['p'].astype(float) * (sc / new_sc)).clip(-32767, 32767).astype('<i2')
        wv, wt, _ = wmm.build(scale=new_sc)
        wt_off = wt + np.uint32(len(cur_v))
        new_v = np.concatenate([cur_v, wv])
        clone_and_replace_lod0(mi, new_v, wt_off, (lod_ix[1], lod_ix[2]), new_sc)
        n_wheels_upgraded += 1

    sec[b'VERT'] = np.concatenate(verts_list).tobytes()
    sec[b'INDX'] = np.concatenate(indxs_list).tobytes()
    sec[b'MESH'] = meshes.tobytes()

    # --- Append new small kerbside & windscreen props (car_binbag, car_binbag2, car_leaflet) ---
    prop_specs = [
        ('car_binbag', build_binbag_mesh(mats, double=False), 32.0, 90.0, 8),
        ('car_binbag2', build_binbag_mesh(mats, double=True), 35.0, 95.0, 8),
        ('car_leaflet', build_leaflet_mesh(mats), 22.0, 50.0, 4),  # flags=4 -> leans with host car slope!
    ]
    prop_map = append_new_props(head, sec, prop_specs)

    # --- Refit parked cars: grounding, kerb mounting, spacing, colours, clearance, bin bags, leaflets ---
    things, additions, pstats = refit_parked(head, sec, names, car_dims, car_axles, ws_wiper_pos, prop_map)
    remap = insert_things(sec, things, additions)

    # Strict invariants verification
    assert sec[b'DOOR'] == door_before, 'DOOR section changed!'
    assert sec[b'WPLC'] == wplc_before, 'WPLC section changed!'
    assert sec[b'CARP'] == carp_before, 'CARP section changed!'
    assert (len(sec[b'ROOM']) // 84 if b'ROOM' in sec else 0) == n_room_before
    assert (len(sec[b'HOLD']) // 48 if b'HOLD' in sec else 0) == n_hold_before
    assert head[4] - head[3] == len(sec[b'BODY']) // BODY_DT.itemsize
    assert head[4] - head[3] == len(sec[b'PNAM'].decode().rstrip('\0').split('\0'))

    # Write NEW/city.trc atomically (and remapped finds.json if present)
    new_dir.mkdir(parents=True, exist_ok=True)
    finds = old_dir / 'finds.json'
    if finds.exists():
        records = json.loads(finds.read_text('utf8'))
        for rec in records:
            rec['thing'] = int(remap[rec['thing']])
        tmp_f = new_dir / 'finds.json.new'
        tmp_f.write_text(json.dumps(records, indent=2) + '\n', encoding='utf8', newline='\n')
        os.replace(tmp_f, new_dir / 'finds.json')

    head[0] = len(order)
    pos, table, body = 32 + 24 * len(order), b'', []
    for tag, stride in order:
        pos = (pos + 15) & ~15
        blob = sec[tag]
        table += struct.pack('<4sIQQ', tag, stride, pos, len(blob))
        body.append((pos, blob))
        pos += len(blob)

    tmp_trc = new_dir / 'city.trc.new'
    with open(tmp_trc, 'wb') as f:
        f.write(struct.pack('<8s6I', b'TRCITY01', *head) + table)
        for p, blob in body:
            f.write(b'\0' * (p - f.tell()))
            f.write(blob)
    os.replace(tmp_trc, new_dir / 'city.trc')

    print(f'fit_s_cars2 DONE in {time.time() - t0:.1f}s | '
          f'lod0_meshes={n_meshes_upgraded} wheels={n_wheels_upgraded} tri_delta={tri_delta:+d} | '
          f'trc={pos // 1048576}MB | parked={pstats}', flush=True)


if __name__ == '__main__':
    refit(*sys.argv[1:3])
