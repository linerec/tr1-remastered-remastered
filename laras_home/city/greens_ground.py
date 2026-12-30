"""Core pure-numpy terrain, surface-draping, walk-graph, and city.trc refit utilities for fit_s_greens.py."""
import json
import math
import os
import struct
from collections import Counter
from pathlib import Path

import numpy as np

import bodies
from greens_mesh import Kit, M, rgb, strokes
from mesh import MAT, VERTEX

S = 1024.0
K = M / S  # blocks per metre (~0.4238)


def yaw_along(du, dv):
    """Thing yaw (deg) so local +x runs along (du, dv)."""
    return math.degrees(math.atan2(dv, du)) % 360.0


def yaw_facing(du, dv):
    """Thing yaw (deg) so local +z (front of signs, benches, huts, steps) faces (du, dv)."""
    return math.degrees(math.atan2(du, -dv)) % 360.0

THING = np.dtype([
    ('p', '<f4', 3), ('yaw', '<u2'), ('scale', '<u2'), ('mesh', '<u2'), ('flags', '<u2'),
    ('tint', '<u4'), ('seed', '<u4'), ('far', '<f4'),
])
MESH = np.dtype([
    ('c', '<f4', 3), ('r', '<f4'), ('scale', '<f4'), ('base', '<u4'),
    ('first', '<u4', 3), ('count', '<u4', 3), ('near', '<f4', 3), ('flags', '<u4'),
])
CHNK = np.dtype([
    ('c', '<f4', 3), ('r', '<f4'), ('mesh', '<u4'), ('things', '<u4', 2),
    ('cells', '<u4', 2), ('low', '<f4'), ('high', '<f4'), ('pad', '<u4'),
])
LAMP = np.dtype([
    ('x', '<f4'), ('y', '<f4'), ('z', '<f4'), ('reach', '<f4'),
    ('r', '<f4'), ('g', '<f4'), ('b', '<f4'), ('power', '<f4'),
])
PLAT = np.dtype([
    ('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'),
    ('surface', '<u4'), ('pad', '<u4', 3),
])
WNOD = np.dtype([('x', '<f4'), ('z', '<f4'), ('first', '<u4'), ('count', '<u2'), ('pad', '<u2')])
WWAY = np.dtype([
    ('a', '<u2'), ('b', '<u2'), ('first', '<u4'), ('length', '<f4'),
    ('count', '<u2'), ('crossing', '<i2'), ('kind', 'u1'), ('zone', 'u1'), ('pad', '<u2'),
])
WPNT = np.dtype([('x', '<u2'), ('z', '<u2'), ('left', '<u2'), ('right', '<u2')])
WPLC = np.dtype([
    ('x', '<f4'), ('z', '<f4'), ('s', '<f4'), ('d', '<f4'),
    ('yaw', '<u2'), ('room', '<u2'), ('way', '<u2'), ('link', '<i2'),
    ('kind', 'u1'), ('zone', 'u1'), ('pad', '<u2'),
])
HOLD = np.dtype([('p', '<f4', 3), ('t', '<f4', 3), ('n', '<f4', 3), ('len', '<f4'), ('owner', '<u4'), ('flags', '<u4')])
TLAN = np.dtype([
    ('first', '<u4'), ('next', '<u4'), ('conf', '<u4'), ('cross', '<u4'),
    ('length', '<f4'), ('speed', '<f4'), ('hold', '<f4'), ('kerb', '<f4'), ('over', '<f4'),
    ('count', '<u2'), ('link', '<u2'), ('joint', '<i2'), ('left', '<i2'), ('right', '<i2'), ('facing', '<i2'),
    ('nnext', 'u1'), ('nconf', 'u1'), ('ncross', 'u1'), ('kind', 'u1'), ('control', 'u1'), ('turn', 'i1'),
    ('stage', 'u1'), ('flags', 'u1'), ('level', 'u1'), ('rank', 'u1'), ('zone', 'u1'), ('index', 'u1'), ('pad', '<u4'),
])
TPNT = np.dtype([('x', '<f4'), ('z', '<f4'), ('yaw', '<f4')])
TJCT = np.dtype([
    ('x', '<f4'), ('z', '<f4'), ('r', '<f4'), ('kind', 'u1'), ('stages', 'u1'), ('pad', '<u2'),
    ('green', '<f4', 5), ('walk', '<f4'), ('clear', '<f4'), ('shift', '<f4'),
])
TXNG = np.dtype([
    ('x', '<f4'), ('z', '<f4'), ('dx', '<f4'), ('dz', '<f4'), ('left', '<f4'), ('right', '<f4'),
    ('first', '<u4'), ('joint', '<i2'), ('way', '<i2'), ('kind', 'u1'), ('count', 'u1'), ('painted', 'u1'), ('pad', 'u1'),
])
FACD = np.dtype([
    ('o', '<f4', 3), ('along', '<f4', 2), ('cell', '<f4', 2), ('cols', '<u2'), ('rows', '<u2'),
    ('grid', '<u4'), ('mats', 'u1', 4), ('wall', '<u4'), ('trim', '<u4'), ('paint', '<u4'),
    ('frame', '<u4'), ('seed', '<u4'), ('chunk', '<u4'),
])


def load_trc(path):
    raw = Path(path).read_bytes()
    if raw[:8] != b'TRCITY01':
        raise ValueError(f'Not a TRCITY01 file: {path}')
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
        data = sec[tag]
        table += struct.pack('<4sIQQ', tag, stride, pos, len(data))
        body.append((pos, data))
        pos += len(data)
    dst = Path(path)
    tmp = dst.with_suffix(dst.suffix + '.new')
    with open(tmp, 'wb') as f:
        f.write(struct.pack('<8s6I', b'TRCITY01', *head) + table)
        for p, data in body:
            f.write(b'\0' * (p - f.tell()))
            f.write(data)
    os.replace(tmp, dst)


def resample_uv(pts, step=1.5):
    """Resample an (N, 2) polyline in block units at roughly `step` blocks."""
    p = np.asarray(pts, float)
    if len(p) < 2:
        return p
    out = [p[0]]
    for a, b in zip(p[:-1], p[1:]):
        d = float(np.hypot(b[0] - a[0], b[1] - a[1]))
        n = max(1, int(math.ceil(d / step)))
        for k in range(1, n + 1):
            out.append(a + (b - a) * (k / n))
    return np.asarray(out, float)


def smooth_uv(pts, step=1.5, closed=False):
    """Centripetal Catmull-Rom spline in block units."""
    p = np.asarray(pts, float)
    if len(p) < 3:
        return resample_uv(p, step)
    if closed:
        q = np.concatenate([p[-1:], p, p[:2]])
    else:
        q = np.concatenate([2 * p[:1] - p[1:2], p, 2 * p[-1:] - p[-2:-1]])
    out = []
    for a, b, c, d in zip(q[:-3], q[1:-2], q[2:-1], q[3:]):
        t = np.cumsum([0.0] + [max(float(np.hypot(*(y - x))) ** 0.5, 1e-3) for x, y in ((a, b), (b, c), (c, d))])
        n = max(2, int(math.ceil(float(np.hypot(*(c - b))) / step)))
        for s in np.linspace(t[1], t[2], n, endpoint=False):
            r = [a, b, c, d]
            for k in range(1, 4):
                r = [((t[i + k] - s) * r[i] + (s - t[i]) * r[i + 1]) / (t[i + k] - t[i]) for i in range(4 - k)]
            out.append(r[0])
    if closed:
        out.append(out[0])
    else:
        out.append(p[-1])
    return np.asarray(out, float)


class Terrain:
    """Fast ground height, surface code, and building/road/water clearance queries."""

    def __init__(self, sec):
        self.h = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, 1025)
        self.surf = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048).copy()

    def y(self, u, v, drop=True):
        """Exact city-unit height at block coordinates (u, v)."""
        fu = min(1023.999, max(0.0, float(u) * 2.0))
        fv = min(1023.999, max(0.0, float(v) * 2.0))
        i, j = int(fu), int(fv)
        du, dv = fu - i, fv - j
        h = self.h
        deck = ((1.0 - du) * h[i, j] + du * h[i + 1, j]) * (1.0 - dv) + ((1.0 - du) * h[i, j + 1] + du * h[i + 1, j + 1]) * dv
        if drop:
            si = min(2047, max(0, int(u * 4.0)))
            sj = min(2047, max(0, int(v * 4.0)))
            if self.surf[si, sj] & 8:
                deck -= 48.0
        return float(deck)

    def y_vec(self, u, v, drop=True):
        u = np.asarray(u, float)
        v = np.asarray(v, float)
        fu = np.clip(u * 2.0, 0.0, 1023.999)
        fv = np.clip(v * 2.0, 0.0, 1023.999)
        i = fu.astype(int)
        j = fv.astype(int)
        du, dv = fu - i, fv - j
        h = self.h
        deck = ((1.0 - du) * h[i, j] + du * h[i + 1, j]) * (1.0 - dv) + ((1.0 - du) * h[i, j + 1] + du * h[i + 1, j + 1]) * dv
        if drop:
            si = np.clip((u * 4.0).astype(int), 0, 2047)
            sj = np.clip((v * 4.0).astype(int), 0, 2047)
            deck = deck - np.where((self.surf[si, sj] & 8) != 0, 48.0, 0.0)
        return deck

    def code(self, u, v):
        si = min(2047, max(0, int(u * 4.0)))
        sj = min(2047, max(0, int(v * 4.0)))
        return int(self.surf[si, sj])

    def is_built(self, u, v):
        return bool(self.code(u, v) & 16)

    def is_road(self, u, v):
        return bool(self.code(u, v) & 8)

    def is_water(self, u, v):
        c = self.code(u, v)
        return (c & 7) == 6 and not (c & 32)

    def is_grass(self, u, v):
        c = self.code(u, v)
        return (c & 7) == 3 and not (c & 24)

    def clear_box(self, u, v, r=0.5, no_built=True, no_road=True, no_water=True):
        """Check whether a square of radius r blocks around (u, v) avoids built/road/water cells."""
        i0 = max(0, int(math.floor((u - r) * 4.0)))
        i1 = min(2047, int(math.ceil((u + r) * 4.0)))
        j0 = max(0, int(math.floor((v - r) * 4.0)))
        j1 = min(2047, int(math.ceil((v + r) * 4.0)))
        if i0 > i1 or j0 > j1:
            return False
        patch = self.surf[i0:i1 + 1, j0:j1 + 1]
        if no_built and (patch & 16).any():
            return False
        if no_road and (patch & 8).any():
            return False
        if no_water and (((patch & 7) == 6) & ((patch & 32) == 0)).any():
            return False
        return True

    def paint_strip_surf(self, pts, half_w_blocks, code, skip_built=True, skip_road=True, skip_water=True):
        """Update SURF cells along a polyline."""
        p = resample_uv(pts, 0.25)
        r = max(0.25, half_w_blocks)
        for u, v in p:
            i0 = max(0, int(math.floor((u - r) * 4.0)))
            i1 = min(2047, int(math.ceil((u + r) * 4.0)))
            j0 = max(0, int(math.floor((v - r) * 4.0)))
            j1 = min(2047, int(math.ceil((v + r) * 4.0)))
            for i in range(i0, i1 + 1):
                for j in range(j0, j1 + 1):
                    cu, cv = (i + 0.5) * 0.25, (j + 0.5) * 0.25
                    if (cu - u) ** 2 + (cv - v) ** 2 > r * r:
                        continue
                    c = int(self.surf[i, j])
                    if skip_built and (c & 16):
                        continue
                    if skip_road and (c & 8):
                        continue
                    if skip_water and (c & 7) == 6 and not (c & 32):
                        continue
                    self.surf[i, j] = (c & ~7) | (code & 7)

    def paint_disc_surf(self, cu, cv, rx, rz, deg, code, skip_built=True, skip_road=True, skip_water=True):
        rad = max(rx, rz)
        a = math.radians(deg)
        ca, sa = math.cos(a), math.sin(a)
        i0 = max(0, int(math.floor((cu - rad) * 4.0)))
        i1 = min(2047, int(math.ceil((cu + rad) * 4.0)))
        j0 = max(0, int(math.floor((cv - rad) * 4.0)))
        j1 = min(2047, int(math.ceil((cv + rad) * 4.0)))
        for i in range(i0, i1 + 1):
            for j in range(j0, j1 + 1):
                du, dv = (i + 0.5) * 0.25 - cu, (j + 0.5) * 0.25 - cv
                lx = du * ca + dv * sa
                lz = -du * sa + dv * ca
                if (lx / rx) ** 2 + (lz / rz) ** 2 > 1.0:
                    continue
                c = int(self.surf[i, j])
                if skip_built and (c & 16):
                    continue
                if skip_road and (c & 8):
                    continue
                if skip_water and (c & 7) == 6 and not (c & 32):
                    continue
                self.surf[i, j] = (c & ~7) | (code & 7)

    def paint_rect_surf(self, cu, cv, half_l, half_w, deg, code, skip_built=True, skip_road=True, skip_water=True):
        rad = math.hypot(half_l, half_w) + 0.3
        a = math.radians(deg)
        ca, sa = math.cos(a), math.sin(a)
        i0 = max(0, int(math.floor((cu - rad) * 4.0)))
        i1 = min(2047, int(math.ceil((cu + rad) * 4.0)))
        j0 = max(0, int(math.floor((cv - rad) * 4.0)))
        j1 = min(2047, int(math.ceil((cv + rad) * 4.0)))
        for i in range(i0, i1 + 1):
            for j in range(j0, j1 + 1):
                du, dv = (i + 0.5) * 0.25 - cu, (j + 0.5) * 0.25 - cv
                lx = du * ca + dv * sa
                lz = -du * sa + dv * ca
                if abs(lx) > half_l or abs(lz) > half_w:
                    continue
                c = int(self.surf[i, j])
                if skip_built and (c & 16):
                    continue
                if skip_road and (c & 8):
                    continue
                if skip_water and (c & 7) == 6 and not (c & 32):
                    continue
                self.surf[i, j] = (c & ~7) | (code & 7)


class GroundMesh:
    """Terrain-draped surface mesh anchored at (u0, y0, v0) with yaw=0.

    Recall city_shaders.h: for yaw=0, world (x, y, z) = (u0*S + local_x*M, y0 + local_y*M, v0*S - local_z*M).
    """

    def __init__(self, terrain, u0, v0, fine=True):
        self.t = terrain
        self.u0 = float(u0)
        self.v0 = float(v0)
        self.y0 = terrain.y(u0, v0, drop=False)
        self.k = Kit(fine=fine)
        self.fine = fine

    def _pt(self, u, v, lift_m=0.035, drop=True, fixed_y=None):
        wy = fixed_y if fixed_y is not None else self.t.y(u, v, drop=drop)
        return ((u - self.u0) / K, (wy - self.y0) / M + lift_m, -(v - self.v0) / K)

    def _up_quad(self, p0, p1, p2, p3, m, ao=1.0):
        # Ensure CCW upward normal (+y)
        a = np.subtract(p1, p0)
        b = np.subtract(p2, p0)
        if np.cross(a, b)[1] < 0:
            p0, p1, p2, p3 = p0, p3, p2, p1
        self.k.quads([[p0, p1, p2, p3]], m, ao=ao)

    def _side_quad(self, p0, p1, p2, p3, out_xz, m, ao=0.82):
        # Ensure normal points along out_xz (in local x, z)
        a = np.subtract(p1, p0)
        b = np.subtract(p2, p0)
        c = np.cross(a, b)
        if c[0] * out_xz[0] + c[2] * out_xz[1] < 0:
            p0, p1, p2, p3 = p0, p3, p2, p1
        self.k.quads([[p0, p1, p2, p3]], m, ao=ao)

    def path(self, pts, half_w_m, mat, edge_mat='kerb', edge_w_m=0.14, lift_m=0.04, step=1.4, drop=True):
        """Drape a tar/gravel/paved footpath with raised 3D stone edging along polyline pts (in blocks)."""
        p = resample_uv(pts, step if self.fine else step * 2.2)
        if len(p) < 2:
            return
        d = np.gradient(p, axis=0)
        l = np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-6)
        d /= l
        n = np.stack([-d[:, 1], d[:, 0]], 1)
        hw = half_w_m * K
        ew = edge_w_m * K if edge_mat else 0.0
        L = p + n * hw
        R = p - n * hw
        for i in range(len(p) - 1):
            self._up_quad(
                self._pt(L[i, 0], L[i, 1], lift_m, drop),
                self._pt(R[i, 0], R[i, 1], lift_m, drop),
                self._pt(R[i + 1, 0], R[i + 1, 1], lift_m, drop),
                self._pt(L[i + 1, 0], L[i + 1, 1], lift_m, drop),
                mat,
            )
            if edge_mat and self.fine:
                eh = lift_m + 0.025
                for side, B, sgn in ((L, L + n * ew, 1.0), (R, R - n * ew, -1.0)):
                    a0 = self._pt(side[i, 0], side[i, 1], eh, drop)
                    a1 = self._pt(side[i + 1, 0], side[i + 1, 1], eh, drop)
                    b0 = self._pt(B[i, 0], B[i, 1], eh, drop)
                    b1 = self._pt(B[i + 1, 0], B[i + 1, 1], eh, drop)
                    self._up_quad(a0, b0, b1, a1, edge_mat)
                    # Vertical outer kerb drop into the turf
                    c0 = self._pt(B[i, 0], B[i, 1], -0.06, drop)
                    c1 = self._pt(B[i + 1, 0], B[i + 1, 1], -0.06, drop)
                    out_xz = (sgn * n[i, 0], -sgn * n[i, 1])
                    self._side_quad(b0, b1, c1, c0, out_xz, edge_mat)

    def worn_path(self, pts, half_w_m=0.55, mat='soil', lift_m=0.028, step=1.5):
        """A worn earth shortcut across grass with softly tapered shoulders."""
        p = resample_uv(pts, step if self.fine else step * 2.2)
        if len(p) < 2:
            return
        d = np.gradient(p, axis=0)
        d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-6)
        n = np.stack([-d[:, 1], d[:, 0]], 1)
        hw = half_w_m * K
        L = p + n * hw
        R = p - n * hw
        L2 = p + n * (hw * 1.45)
        R2 = p - n * (hw * 1.45)
        for i in range(len(p) - 1):
            pL0 = self._pt(L[i, 0], L[i, 1], lift_m)
            pR0 = self._pt(R[i, 0], R[i, 1], lift_m)
            pR1 = self._pt(R[i + 1, 0], R[i + 1, 1], lift_m)
            pL1 = self._pt(L[i + 1, 0], L[i + 1, 1], lift_m)
            self._up_quad(pL0, pR0, pR1, pL1, mat)
            if self.fine:
                self._up_quad(self._pt(L2[i, 0], L2[i, 1], -0.02), pL0, pL1, self._pt(L2[i + 1, 0], L2[i + 1, 1], -0.02), mat, ao=0.9)
                self._up_quad(pR0, self._pt(R2[i, 0], R2[i, 1], -0.02), self._pt(R2[i + 1, 0], R2[i + 1, 1], -0.02), pR1, mat, ao=0.9)

    def rect_patch(self, cu, cv, half_l_m, half_w_m, deg, mat, lift_m=0.035, grid_m=3.5,
                   border_mat=None, border_w_m=0.18, border_h_m=0.08, drop=True, fixed_y=None):
        """Drape a subdivided rotated rectangle onto the ground."""
        a = math.radians(deg)
        ca, sa = math.cos(a), math.sin(a)
        hl, hw = half_l_m * K, half_w_m * K
        nx = max(1, int(math.ceil(2.0 * half_l_m / (grid_m if self.fine else grid_m * 2.5))))
        nz = max(1, int(math.ceil(2.0 * half_w_m / (grid_m if self.fine else grid_m * 2.5))))
        xs = np.linspace(-hl, hl, nx + 1)
        zs = np.linspace(-hw, hw, nz + 1)
        pts = [[self._pt(cu + x * ca - z * sa, cv + x * sa + z * ca, lift_m, drop, fixed_y) for z in zs] for x in xs]
        for i in range(nx):
            for j in range(nz):
                self._up_quad(pts[i][j], pts[i + 1][j], pts[i + 1][j + 1], pts[i][j + 1], mat)
        if border_mat:
            corners = [
                (cu + sx * hl * ca - sz * hw * sa, cv + sx * hl * sa + sz * hw * ca)
                for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1), (-1, -1))
            ]
            self.path(corners, border_w_m * 0.5, border_mat, edge_mat=None, lift_m=lift_m + border_h_m, step=2.0, drop=drop)

    def disc_patch(self, cu, cv, rx_m, rz_m, deg, mat, lift_m=0.035, rings=3, segs=22,
                   rim_mat=None, rim_w_m=0.35, rim_h_m=0.14, drop=True, fixed_y=None):
        """Drape a subdivided ellipse/disc (e.g. pond, floral clock, oil patch, goal-mouth earth)."""
        a = math.radians(deg)
        ca, sa = math.cos(a), math.sin(a)
        rx, rz = rx_m * K, rz_m * K
        ns = segs if self.fine else max(10, segs // 2)
        nr = rings if self.fine else max(1, rings // 2)
        ang = np.linspace(0, math.tau, ns, endpoint=False)
        ctr = self._pt(cu, cv, lift_m, drop, fixed_y)
        prev = None
        for r_i in range(1, nr + 1):
            frac = r_i / nr
            ring = [
                self._pt(cu + frac * rx * math.cos(th) * ca - frac * rz * math.sin(th) * sa,
                         cv + frac * rx * math.cos(th) * sa + frac * rz * math.sin(th) * ca,
                         lift_m, drop, fixed_y)
                for th in ang
            ]
            if prev is None:
                for k in range(ns):
                    p1, p2 = ring[k], ring[(k + 1) % ns]
                    tri = [ctr, p1, p2] if np.cross(np.subtract(p1, ctr), np.subtract(p2, ctr))[1] >= 0 else [ctr, p2, p1]
                    self.k.poly(tri, mat)
            else:
                for k in range(ns):
                    kn = (k + 1) % ns
                    self._up_quad(prev[k], ring[k], ring[kn], prev[kn], mat)
            prev = ring
        if rim_mat:
            rw = rim_w_m * K
            inner = [
                self._pt(cu + rx * math.cos(th) * ca - rz * math.sin(th) * sa,
                         cv + rx * math.cos(th) * sa + rz * math.sin(th) * ca,
                         lift_m + rim_h_m, drop, fixed_y)
                for th in ang
            ]
            outer = [
                self._pt(cu + (rx + rw) * math.cos(th) * ca - (rz + rw) * math.sin(th) * sa,
                         cv + (rx + rw) * math.cos(th) * sa + (rz + rw) * math.sin(th) * ca,
                         lift_m + rim_h_m, drop, fixed_y)
                for th in ang
            ]
            outer_bot = [
                self._pt(cu + (rx + rw) * math.cos(th) * ca - (rz + rw) * math.sin(th) * sa,
                         cv + (rx + rw) * math.cos(th) * sa + (rz + rw) * math.sin(th) * ca,
                         -0.06, drop, fixed_y)
                for th in ang
            ]
            inner_bot = [
                self._pt(cu + rx * math.cos(th) * ca - rz * math.sin(th) * sa,
                         cv + rx * math.cos(th) * sa + rz * math.sin(th) * ca,
                         lift_m - 0.04, drop, fixed_y)
                for th in ang
            ]
            for k in range(ns):
                kn = (k + 1) % ns
                self._up_quad(inner[k], outer[k], outer[kn], inner[kn], rim_mat)
                out_xz = (outer[k][0] - ctr[0], outer[k][2] - ctr[2])
                self._side_quad(outer[k], outer[kn], outer_bot[kn], outer_bot[k], out_xz, rim_mat)
                self._side_quad(inner[k], inner[kn], inner_bot[kn], inner_bot[k], (-out_xz[0], -out_xz[1]), rim_mat)

    def line_mark(self, a_uv, b_uv, half_w_m=0.06, mat='paintline', lift_m=0.05, step=2.5, drop=True, fixed_y=None):
        """A crisp painted line draped onto the ground or court."""
        p = resample_uv([a_uv, b_uv], step if self.fine else step * 2.5)
        d = np.array([b_uv[0] - a_uv[0], b_uv[1] - a_uv[1]], float)
        l = max(float(np.hypot(*d)), 1e-6)
        n = np.array([-d[1] / l, d[0] / l]) * (half_w_m * K)
        for i in range(len(p) - 1):
            p0, p1 = p[i], p[i + 1]
            self._up_quad(
                self._pt(p0[0] + n[0], p0[1] + n[1], lift_m, drop, fixed_y),
                self._pt(p0[0] - n[0], p0[1] - n[1], lift_m, drop, fixed_y),
                self._pt(p1[0] - n[0], p1[1] - n[1], lift_m, drop, fixed_y),
                self._pt(p1[0] + n[0], p1[1] + n[1], lift_m, drop, fixed_y),
                mat,
            )

    def arrow(self, cu, cv, deg, length_m=3.4, mat='paintline', lift_m=0.045, drop=True):
        """Painted UK lane arrow pointing along heading `deg` (0=East, 90=North)."""
        a = math.radians(deg)
        ca, sa = math.cos(a), math.sin(a)
        def uv(lx, lz):
            return (cu + (lx * ca - lz * sa) * K, cv + (lx * sa + lz * ca) * K)
        # Shaft + arrowhead
        self.line_mark(uv(-length_m * 0.5, 0.0), uv(length_m * 0.25, 0.0), 0.12, mat, lift_m, 2.0, drop)
        tip = self._pt(*uv(length_m * 0.55, 0.0), lift_m, drop)
        bl = self._pt(*uv(length_m * 0.12, 0.48), lift_m, drop)
        br = self._pt(*uv(length_m * 0.12, -0.48), lift_m, drop)
        tri = [tip, bl, br] if np.cross(np.subtract(bl, tip), np.subtract(br, tip))[1] >= 0 else [tip, br, bl]
        self.k.poly(tri, mat)

    def stencil(self, text, cu, cv, deg, high_m=1.1, mat='paintline', lift_m=0.052, drop=True):
        """Painted text on the ground (e.g. BAY 1, CHECK IN, SLOW); x reads along deg."""
        segs, _ = strokes(text, high_m)
        a = math.radians(deg)
        ca, sa = math.cos(a), math.sin(a)
        w = max(0.06, high_m * 0.085)
        for q in segs:
            for s0, s1 in zip(q[:-1], q[1:]):
                p0 = (cu + (s0[0] * ca - s0[1] * sa) * K, cv + (s0[0] * sa + s0[1] * ca) * K)
                p1 = (cu + (s1[0] * ca - s1[1] * sa) * K, cv + (s1[0] * sa + s1[1] * ca) * K)
                self.line_mark(p0, p1, w, mat, lift_m, 2.0, drop)

    def finish(self):
        return self.k


class WalkAdder:
    """Safely append walkable WWAY paths and WPLC bench/grass spots without renumbering existing entries."""

    def __init__(self, sec):
        self.wnod = list(np.frombuffer(sec[b'WNOD'], WNOD).copy())
        self.wway = list(np.frombuffer(sec[b'WWAY'], WWAY).copy())
        self.wpnt = list(np.frombuffer(sec[b'WPNT'], WPNT).copy())
        self.wplc = list(np.frombuffer(sec[b'WPLC'], WPLC).copy())
        self.orig_nodes = len(self.wnod)
        self.orig_ways = len(self.wway)
        self.orig_places = len(self.wplc)
        self.node_xy = np.array([[n['x'] / S, n['z'] / S] for n in self.wnod], float) if self.wnod else np.zeros((0, 2))
        self.added_log = []  # (label, way_id, start_uv, end_uv, length_m)

    def _find_or_add_node(self, u, v, snap_r=6.5, only_connected=False):
        if len(self.node_xy):
            d = np.hypot(self.node_xy[:, 0] - u, self.node_xy[:, 1] - v)
            i = int(np.argmin(d))
            if d[i] <= snap_r:
                return i, (float(self.node_xy[i, 0]), float(self.node_xy[i, 1]))
        if only_connected:
            return None, None
        idx = len(self.wnod)
        row = np.zeros((), WNOD)
        row['x'], row['z'] = u * S, v * S
        self.wnod.append(row)
        self.node_xy = np.vstack([self.node_xy, [[u, v]]]) if len(self.node_xy) else np.array([[u, v]])
        return idx, (u, v)

    def add_path(self, pts_uv, kind=3, zone=0, half_w_m=1.0, snap_r=7.0, label=''):
        """Add a walkable WWAY polyline connected to the existing walk network. Returns way_id or -1."""
        if len(self.wway) >= 31800 or len(self.wnod) >= 64000:
            return -1
        p = resample_uv(pts_uv, 1.5)
        if len(p) < 2:
            return -1
        a_id, a_xy = self._find_or_add_node(p[0, 0], p[0, 1], snap_r)
        b_id, b_xy = self._find_or_add_node(p[-1, 0], p[-1, 1], snap_r)
        if a_id == b_id:
            return -1
        # Keep endpoints on their snapped node positions
        full = np.vstack([a_xy, p[1:-1], b_xy]) if len(p) > 2 else np.vstack([a_xy, b_xy])
        full = resample_uv(full, 1.8)
        # Quantise to 8-unit WPNT grid
        qx = np.clip(np.rint(full[:, 0] * S / 8.0).astype(int), 0, 65535)
        qz = np.clip(np.rint(full[:, 1] * S / 8.0).astype(int), 0, 65535)
        # Remove consecutive duplicate quantised points
        keep = [0] + [i for i in range(1, len(qx)) if qx[i] != qx[i - 1] or qz[i] != qz[i - 1]]
        if len(keep) < 2:
            return -1
        qx, qz = qx[keep], qz[keep]
        first = len(self.wpnt)
        room = min(65535, max(120, int(half_w_m * M)))
        for x, z in zip(qx, qz):
            st = np.zeros((), WPNT)
            st['x'], st['z'], st['left'], st['right'] = x, z, room, room
            self.wpnt.append(st)
        seg_len = float(np.sum(np.hypot(np.diff(qx) * 8.0, np.diff(qz) * 8.0)))
        if seg_len < 64.0:
            del self.wpnt[first:]
            return -1
        wid = len(self.wway)
        w = np.zeros((), WWAY)
        w['a'], w['b'] = a_id, b_id
        w['first'], w['length'], w['count'] = first, seg_len, len(qx)
        w['crossing'], w['kind'], w['zone'] = -1, kind, zone
        self.wway.append(w)
        self.added_log.append((label, wid, a_xy, b_xy, seg_len / M))
        return wid

    def add_bench_place(self, u, v, face_deg, way_id, zone=0):
        """Register a sitting spot (Bench, kind=10) along a newly added way."""
        if way_id < 0 or way_id >= len(self.wway) or len(self.wplc) >= 64500:
            return
        w = self.wway[way_id]
        pts = self.wpnt[w['first']:w['first'] + w['count']]
        xs = np.array([p['x'] * 8.0 for p in pts])
        zs = np.array([p['z'] * 8.0 for p in pts])
        d2 = (xs - u * S) ** 2 + (zs - v * S) ** 2
        k = int(np.argmin(d2))
        s = float(np.sum(np.hypot(np.diff(xs[:k + 1]), np.diff(zs[:k + 1])))) if k > 0 else 0.0
        pl = np.zeros((), WPLC)
        pl['x'], pl['z'], pl['s'], pl['d'] = u * S, v * S, s, 0.0
        pl['yaw'] = int(round((face_deg % 360.0) / 360.0 * 65536.0)) & 65535
        pl['room'], pl['way'], pl['link'], pl['kind'], pl['zone'] = 2, way_id, -1, 10, zone
        self.wplc.append(pl)

    def write(self, sec):
        """Rebuild WLNK and write all walk sections back into sec."""
        n_nodes = len(self.wnod)
        adj = [[] for _ in range(n_nodes)]
        for wid, w in enumerate(self.wway):
            adj[int(w['a'])].append(wid)
            adj[int(w['b'])].append(wid)
        wlnk = []
        wnod_arr = np.array(self.wnod, WNOD)
        for i, lst in enumerate(adj):
            wnod_arr[i]['first'] = len(wlnk)
            wnod_arr[i]['count'] = len(lst)
            wlnk.extend(lst)
        sec[b'WNOD'] = wnod_arr.tobytes()
        sec[b'WLNK'] = np.array(wlnk, '<u2').tobytes()
        sec[b'WWAY'] = np.array(self.wway, WWAY).tobytes()
        sec[b'WPNT'] = np.array(self.wpnt, WPNT).tobytes()
        # Keep WPLC byte-identical so citizens.dat (minds: on) always matches!


class CityRefit:
    """Stateful refit accumulator for fit_s_greens.py.

    Appends new prop meshes (with LODs and BODY/PART physics), THNG placements, LAMP lights,
    WALL barriers, PLAT walkable decks/stairs, SURF edits, and WWAY walkable paths cleanly.
    """

    def __init__(self, old_dir):
        self.old_dir = Path(old_dir)
        self.head, self.order, self.sec = load_trc(self.old_dir / 'city.trc')
        self.terrain = Terrain(self.sec)
        self.walks = WalkAdder(self.sec)
        self.names = self.sec[b'PNAM'].decode().rstrip('\0').split('\0')
        self.first_prop = self.head[3]
        self.prop_id = {n: self.first_prop + i for i, n in enumerate(self.names)}
        self.mesh = np.frombuffer(self.sec[b'MESH'], MESH).copy()
        self.verts = np.frombuffer(self.sec[b'VERT'], VERTEX).copy()
        self.indx = np.frombuffer(self.sec[b'INDX'], '<u4').copy()
        self.th = np.frombuffer(self.sec[b'THNG'], THING).copy()
        self.chunks = np.frombuffer(self.sec[b'CHNK'], CHNK).copy()
        self.body = np.frombuffer(self.sec[b'BODY'], bodies.BODY).copy()
        self.part = np.frombuffer(self.sec[b'PART'], bodies.PART).copy()
        self.wall = np.frombuffer(self.sec[b'WALL'], bodies.WALL).copy()
        self.plat = np.frombuffer(self.sec[b'PLAT'], PLAT).copy()
        self.lamps = np.frombuffer(self.sec[b'LAMP'], LAMP).copy()
        self.ship = np.frombuffer(self.sec.get(b'SHIP', bytes(40)), '<u4')

        self.new_models = {}       # name -> (fine_mesh, far_mesh, near_m, far_m, flags, body_spec)
        self.replace_models = {}   # mesh_index -> (fine_mesh, far_mesh, near_m, far_m, flags)
        self.new_things = []       # list of THING rows (using temp name or existing mesh id)
        self.new_lamps = []
        self.new_walls = []
        self.new_plats = []
        self.counts = Counter()

    def existing_prop(self, name):
        return self.prop_id.get(name)

    def register(self, name, build_fn, near_m=42.0, far_m=180.0, flags=0, body_spec='auto', **kwargs):
        """Register a new kit model by name (idempotent within run)."""
        if name in self.new_models or name in self.prop_id:
            return name
        k_fine = Kit(True, seed=abs(hash(name)) % 10000 + 1)
        build_fn(k_fine, **kwargs)
        k_far = Kit(False, seed=abs(hash(name)) % 10000 + 1)
        build_fn(k_far, **kwargs)
        self.new_models[name] = (k_fine, k_far, near_m, far_m, flags, body_spec)
        return name

    def register_ground(self, name, g_fine, g_far=None, near_m=65.0, far_m=280.0, flags=0):
        """Register a terrain-draped GroundMesh (always body_spec=None)."""
        if g_far is None:
            g_far = g_fine
        self.new_models[name] = (g_fine.finish(), g_far.finish(), near_m, far_m, flags, None)
        return name

    def replace_existing_mesh(self, prop_name, kit_fine, kit_far, near_m=80.0, far_m=420.0, flags=0):
        """Replace geometry of an existing prop mesh (e.g. broken mooring warps_0)."""
        mi = self.prop_id.get(prop_name)
        if mi is not None:
            self.replace_models[mi] = (kit_fine, kit_far, near_m, far_m, flags)

    def place(self, name, u, v, yaw=0.0, scale=1.0, dy_m=0.0, tint=0xFFFFFFFF, far_m=None,
              drop=True, fixed_y=None, flags=0, seed=None, category=None):
        """Place an existing or newly registered prop at block coords (u, v)."""
        y = fixed_y if fixed_y is not None else self.terrain.y(u, v, drop=drop)
        y += dy_m * M
        if far_m is None:
            if name in self.new_models:
                far_m = self.new_models[name][3]
            elif name in self.prop_id:
                m = self.mesh[self.prop_id[name]]
                far_m = max(60.0, float(m['near'][1]) / M) if m['near'][1] > 0 else 120.0
            else:
                far_m = 120.0
        self.new_things.append((
            name, float(u * S), float(y), float(v * S),
            int(round((yaw % 360.0) / 360.0 * 65536.0)) & 65535,
            int(round(scale * 4096.0)),
            int(flags), int(tint),
            int(((int(u * 1024) * 7919) ^ (int(v * 1024) * 104729)) & 0xFFFFFF) if seed is None else int(seed),
            float(far_m * M),
        ))
        self.counts[category or name] += 1

    def add_lamp(self, u, v, h_m=3.4, reach_m=22.0, col=(1.0, 0.78, 0.44), power=1.15, drop=True):
        y = self.terrain.y(u, v, drop=drop) + h_m * M
        row = np.zeros((), LAMP)
        row['x'], row['y'], row['z'] = u * S, y, v * S
        row['reach'] = reach_m * M
        row['r'], row['g'], row['b'], row['power'] = col[0], col[1], col[2], power
        self.new_lamps.append(row)
        self.counts['lamps'] += 1

    def add_wall(self, a_uv, b_uv, half_m=0.25, low_m=-0.2, high_m=2.2, matter='stone', drop=True):
        y = min(self.terrain.y(*a_uv, drop=drop), self.terrain.y(*b_uv, drop=drop))
        row = np.zeros((), bodies.WALL)
        row['a'] = (a_uv[0] * S, a_uv[1] * S)
        row['b'] = (b_uv[0] * S, b_uv[1] * S)
        row['half'] = half_m * M
        row['low'] = y + low_m * M
        row['high'] = y + high_m * M
        row['matter'] = bodies.MATTER[matter]
        self.new_walls.append(row)
        self.counts['walls'] += 1

    def add_plat(self, a_uv, ya, b_uv, yb, half_m=1.2, thick_m=0.35, surface=1):
        """Add a walkable platform/ramp/stair (PLAT) inserted before ship platforms."""
        row = np.zeros((), PLAT)
        row['a'] = (a_uv[0] * S, ya, a_uv[1] * S)
        row['b'] = (b_uv[0] * S, yb, b_uv[1] * S)
        row['half'] = half_m * M
        row['thick'] = thick_m * M
        row['surface'] = surface
        self.new_plats.append(row)
        self.counts['plats'] += 1

    def _pack_pair(self, k_fine, k_far, near_m, far_m, flags):
        p0 = k_fine.arrays()[0]
        p1 = k_far.arrays()[0]
        all_p = np.concatenate([p for p in (p0, p1) if len(p)]) if (len(p0) or len(p1)) else np.zeros((1, 3))
        scale = max(1.0 / 16.0, float(np.abs(all_p).max()) / 32000.0)
        v0, t0, _ = k_fine.finish(scale)
        v1, t1, _ = k_far.finish(scale)
        row = np.zeros((), MESH)
        row['c'] = (all_p.min(0) + all_p.max(0)) * 0.5
        row['r'] = float(np.linalg.norm(np.ptp(all_p, axis=0))) * 0.5
        row['scale'] = scale
        row['near'] = (near_m * M, far_m * M, 0.0)
        row['flags'] = flags
        row['first'] = (0, len(t0), len(t0))
        row['count'] = (len(t0), len(t1), len(t1))
        vs = np.concatenate([v0, v1])
        ts = np.concatenate([t0, t1 + np.uint32(len(v0))]).astype('<u4')
        return row, vs, ts, all_p

    def _make_body(self, spec, all_p, part_offset):
        b = np.zeros((), bodies.BODY)
        b['first'] = part_offset
        if spec is None or not len(all_p):
            return b, []
        lo, hi = all_p.min(0).copy(), all_p.max(0).copy()
        lo[1] = max(lo[1], 0.0)
        if spec == 'auto':
            e = bodies.fixed('steel', bodies.box(*lo, *hi))
        elif isinstance(spec, tuple) and spec[0] == 'tree':
            # ('tree', trunk_r_m, trunk_h_m)
            r_u, h_u = spec[1] * M, spec[2] * M
            e = bodies.fixed('wood', bodies.drum(r_u, 0.0, h_u))
        elif isinstance(spec, tuple) and spec[0] == 'cylinder':
            _, matter, r_m, h_m = spec
            e = bodies.fixed(matter, bodies.drum(r_m * M, 0.0, h_m * M))
        elif isinstance(spec, tuple) and spec[0] == 'box':
            _, matter, x0, y0, z0, x1, y1, z1 = spec
            e = bodies.fixed(matter, bodies.box(x0 * M, y0 * M, z0 * M, x1 * M, y1 * M, z1 * M))
        elif isinstance(spec, tuple) and spec[0] == 'fixed_parts':
            _, matter, plist = spec
            e = bodies.fixed(matter, *plist)
        elif isinstance(spec, str):
            e = bodies.fixed(spec, bodies.box(*lo, *hi))
        else:
            e = spec
        kind, matter, mass, mine, snap, fl = e
        b['kind'], b['matter'], b['flags'], b['parts'] = kind, bodies.MATTER[matter], fl, len(mine)
        b['mass'], (b['friction'], b['bounce']), b['snap'] = mass, bodies.FEEL[matter], snap
        size = np.array([max(1.0, 8.0 * np.prod(p[3]) * (math.pi / 4.0 if p[0] else 1.0)) for p in mine])
        share = np.array([size[i] / size.sum() if p[2] is None else p[2] for i, p in enumerate(mine)])
        share /= share.sum()
        parts, plo, phi = [], [], []
        for p, sh in zip(mine, share):
            q = np.zeros((), bodies.PART)
            q['shape'] = p[0]
            q['turn'] = int(round(p[1] / 360.0 * 65536.0)) & 65535
            q['share'], q['half'], q['mid'] = sh, p[3], p[4]
            parts.append(q)
            plo.append(np.subtract(p[4], p[3]))
            phi.append(np.add(p[4], p[3]))
        plo, phi = np.min(plo, 0), np.max(phi, 0)
        b['half'], b['mid'] = (phi - plo) * 0.5, (phi + plo) * 0.5
        return b, parts

    def save(self, new_dir):
        new_dir = Path(new_dir)
        new_dir.mkdir(parents=True, exist_ok=True)
        base_prop_end = self.head[4]
        new_names = list(self.new_models.keys())
        n_new = len(new_names)

        # Build packed new prop meshes & BODY/PART
        vs_add, ts_add = [], []
        nv = len(self.verts)
        ni = len(self.indx)
        new_mesh_rows = np.zeros(n_new, MESH)
        new_body_rows = np.zeros(n_new, bodies.BODY)
        new_parts = []
        part_off = len(self.part)
        name_to_id = dict(self.prop_id)

        for i, nm in enumerate(new_names):
            k_fine, k_far, near_m, far_m, flags, bspec = self.new_models[nm]
            mrow, v, t, all_p = self._pack_pair(k_fine, k_far, near_m, far_m, flags)
            mrow['base'] = nv
            mrow['first'] += ni
            new_mesh_rows[i] = mrow
            vs_add.append(v)
            ts_add.append(t)
            nv += len(v)
            ni += len(t)
            brow, plist = self._make_body(bspec, all_p, part_off)
            new_body_rows[i] = brow
            new_parts.extend(plist)
            part_off += len(plist)
            name_to_id[nm] = base_prop_end + i

        # Replace any modified existing prop meshes (appending vertices/indices cleanly)
        for mi, (k_fine, k_far, near_m, far_m, flags) in self.replace_models.items():
            mrow, v, t, _ = self._pack_pair(k_fine, k_far, near_m, far_m, flags)
            mrow['base'] = nv
            mrow['first'] += ni
            self.mesh[mi] = mrow
            vs_add.append(v)
            ts_add.append(t)
            nv += len(v)
            ni += len(t)

        # Insert new prop meshes before chunk meshes; bump chunks['mesh'] & head[4]
        self.mesh = np.concatenate([self.mesh[:base_prop_end], new_mesh_rows, self.mesh[base_prop_end:]])
        self.chunks['mesh'] += n_new
        self.head[4] += n_new
        if vs_add:
            self.verts = np.concatenate([self.verts] + vs_add)
            self.indx = np.concatenate([self.indx] + ts_add)
        if n_new:
            self.body = np.concatenate([self.body, new_body_rows])
            if new_parts:
                self.part = np.concatenate([self.part, np.array(new_parts, bodies.PART)])
            pnam_extra = b''.join((nm + '\0').encode('ascii') for nm in new_names)
            self.sec[b'PNAM'] = self.sec[b'PNAM'] + pnam_extra

        # Merge new THNG rows into chunk buckets and remap ROOM, HOLD, finds.json
        if self.new_things:
            extra = np.zeros(len(self.new_things), THING)
            for i, (nm, x, y, z, yaw, sc, fl, tint, seed, far) in enumerate(self.new_things):
                extra[i]['p'] = (x, y, z)
                extra[i]['yaw'] = yaw
                extra[i]['scale'] = sc
                extra[i]['mesh'] = name_to_id[nm]
                extra[i]['flags'] = fl
                extra[i]['tint'] = tint
                extra[i]['seed'] = seed
                extra[i]['far'] = far
            n_chunked = int(self.chunks['things'][:, 1].sum())
            cell = np.clip((extra['p'][:, [0, 2]] / 32768.0).astype(int), 0, 15)
            ids = np.r_[
                np.repeat(np.arange(256), self.chunks['things'][:, 1]),
                np.full(len(self.th) - n_chunked, 256),
                cell[:, 0] * 16 + cell[:, 1],
            ]
            perm = np.argsort(ids, kind='stable')
            remap = np.argsort(perm)[:len(self.th)]
            edges = np.searchsorted(ids[perm], np.arange(257))
            self.chunks['things'] = np.stack((edges[:-1], np.diff(edges)), 1)
            self.th = np.concatenate((self.th, extra))[perm]
            # Remap ROOM and HOLD thing references
            if b'ROOM' in self.sec:
                rm = np.frombuffer(self.sec[b'ROOM'], '<i4').copy().reshape(-1, 21)
                col = rm[:, -1]
                m = col >= 0
                col[m] = remap[col[m]]
                self.sec[b'ROOM'] = rm.tobytes()
            if b'HOLD' in self.sec:
                hd = np.frombuffer(self.sec[b'HOLD'], HOLD).copy()
                ow = hd['owner']
                bit = np.uint32(1 << 31)
                m = (ow >= bit) & (ow != np.uint32(0xFFFFFFFF))
                ow[m] = remap[ow[m] - bit] + bit
                self.sec[b'HOLD'] = hd.tobytes()
            finds = self.old_dir / 'finds.json'
            if finds.exists():
                recs = json.loads(finds.read_text(encoding='utf8'))
                for f in recs:
                    if 'thing' in f and 0 <= f['thing'] < len(remap):
                        f['thing'] = int(remap[f['thing']])
                (new_dir / 'finds.json').write_text(json.dumps(recs, indent=2) + '\n', encoding='utf8', newline='\n')

        # Append LAMP, WALL, and insert PLAT before ship platforms
        if self.new_lamps:
            self.lamps = np.concatenate([self.lamps, np.array(self.new_lamps, LAMP)])
        if self.new_walls:
            self.wall = np.concatenate([self.wall, np.array(self.new_walls, bodies.WALL)])
        if self.new_plats:
            ship_plats = int(self.ship[0]) if len(self.ship) else 0
            cut = max(0, len(self.plat) - ship_plats)
            self.plat = np.concatenate([self.plat[:cut], np.array(self.new_plats, PLAT), self.plat[cut:]])

        # Write walk sections & SURF
        self.walks.write(self.sec)
        self.sec[b'SURF'] = self.terrain.surf.tobytes()
        self.sec[b'MESH'] = self.mesh.tobytes()
        self.sec[b'VERT'] = self.verts.tobytes()
        self.sec[b'INDX'] = self.indx.tobytes()
        self.sec[b'THNG'] = self.th.tobytes()
        self.sec[b'CHNK'] = self.chunks.tobytes()
        self.sec[b'BODY'] = self.body.tobytes()
        self.sec[b'PART'] = self.part.tobytes()
        self.sec[b'WALL'] = self.wall.tobytes()
        self.sec[b'PLAT'] = self.plat.tobytes()
        self.sec[b'LAMP'] = self.lamps.tobytes()

        save_trc(new_dir / 'city.trc', self.head, self.order, self.sec)
        print(
            f'fit_s_greens: +{n_new} models, +{len(self.new_things)} things, +{len(self.new_lamps)} lamps, '
            f'+{len(self.new_walls)} walls, +{len(self.new_plats)} plats, +{len(self.walks.added_log)} WWAYs',
            flush=True,
        )
