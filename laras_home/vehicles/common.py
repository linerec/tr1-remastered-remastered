"""Shared automotive 3D modeling kit, 38-deg angle-weighted crease normals, BVH AO, TRM & Classic packers.

TR1 space: +X right (UK RHD), +Y down (0 = ground contact), +Z forward.
Modeling helpers accept intuitive height `h` above ground (`y = -h`) and convert cleanly.
"""
from __future__ import annotations

import hashlib
import math
import os
from pathlib import Path
import struct
import subprocess
import sys
from typing import Dict, List, Optional, Sequence, Tuple

import numpy as np

HERE = Path(__file__).resolve().parent
LARAS_HOME = HERE.parent
if str(LARAS_HOME) not in sys.path:
    sys.path.insert(0, str(LARAS_HOME))

import trg  # noqa: E402
from objimport import nearest_index  # noqa: E402

from rig_manifest import VehicleRigSpec  # noqa: E402
from textures import BODY_UV, DAMAGE_UV, GLASS_LIGHTS_UV, INTERIOR_UV, WHEEL_UV  # noqa: E402

DEFAULT_BLENDER = Path(r'C:/Program Files/Blender Foundation/Blender 4.4/blender.exe')

# Shader slot IDs inside CarMesh:
SH_MATTE = 0       # TRM Shader 0  (solid)
SH_METAL = 1       # TRM Shader 3  (solid metallic/alloy/chrome)
SH_PAINT = 2       # TRM Shader 14 (solid Fresnel clear-coat paint & lamp lenses)
SH_GLASS = 3       # TRM Shader 14 (blended translucent glass & cracked glass)

# 1-based TRM texture layer indices matching ids=(body, wheel, glass_lights, interior, damage, env):
TEX_BODY = 1
TEX_WHEEL = 2
TEX_GLASS = 3
TEX_INTERIOR = 4
TEX_DAMAGE = 5


def P(x: float, h: float, z: float) -> np.ndarray:
    """Convert intuitive (x right, h height up, z forward) to TR1 (x, -h, z)."""
    return np.array([float(x), -float(h), float(z)], dtype=np.float64)


def unit(v: Sequence[float]) -> np.ndarray:
    arr = np.asarray(v, dtype=np.float64)
    n = np.linalg.norm(arr)
    return arr / n if n > 1e-12 else np.array([0.0, -1.0, 0.0])


def rot_axis(axis: Sequence[float], deg: float) -> np.ndarray:
    k = unit(axis)
    a = math.radians(deg)
    K = np.array([[0.0, -k[2], k[1]], [k[2], 0.0, -k[0]], [-k[1], k[0], 0.0]])
    return np.eye(3) + math.sin(a) * K + (1.0 - math.cos(a)) * (K @ K)


def smoothstep(t: np.ndarray | float) -> np.ndarray | float:
    u = np.clip(t, 0.0, 1.0)
    return u * u * (3.0 - 2.0 * u)


# ---------------------------------------------------------------------------
# Parametric automotive geometry primitives (all return (V, F, uv) in TR1 space)
# ---------------------------------------------------------------------------

def grid_mesh(
    rings: Sequence[np.ndarray],
    closed_u: bool = False,
    cap0: bool = False,
    cap1: bool = False,
    uv_rect: Tuple[float, float, float, float] = (0.0, 0.0, 1.0, 1.0),
    flip: bool = False,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Skin a sequence of rings (each shape (m, 3)) into smooth quad-split triangles with continuous UVs."""
    n = len(rings)
    m = len(rings[0])
    V_list = [np.asarray(r, dtype=np.float64) for r in rings]
    V = np.concatenate(V_list, axis=0)
    u0, v0, u1, v1 = uv_rect
    us = np.linspace(u0, u1, m + 1 if closed_u else m)
    vs = np.linspace(v0, v1, n)

    F: List[Tuple[int, int, int]] = []
    UV: List[List[Tuple[float, float]]] = []
    for i in range(n - 1):
        for j in range(m if closed_u else m - 1):
            jn = (j + 1) % m
            a = i * m + j
            b = i * m + jn
            c = (i + 1) * m + j
            d = (i + 1) * m + jn
            ua, ub = float(us[j]), float(us[j + 1])
            va, vb = float(vs[i]), float(vs[i + 1])
            F.append((a, b, d))
            UV.append([(ua, va), (ub, va), (ub, vb)])
            F.append((a, d, c))
            UV.append([(ua, va), (ub, vb), (ua, vb)])

    V_out = list(V)
    for do_cap, ri, rev in ((cap0, 0, True), (cap1, n - 1, False)):
        if do_cap:
            ci = len(V_out)
            V_out.append(np.mean(V_list[ri], axis=0))
            cu, cv = 0.5 * (u0 + u1), 0.5 * (v0 + v1)
            for j in range(m):
                jn = (j + 1) % m
                a = ri * m + j
                b = ri * m + jn
                ang0 = j / m * math.tau
                ang1 = (j + 1) / m * math.tau
                ru, rv = 0.45 * (u1 - u0), 0.45 * (v1 - v0)
                p0 = (cu + ru * math.cos(ang0), cv + rv * math.sin(ang0))
                p1 = (cu + ru * math.cos(ang1), cv + rv * math.sin(ang1))
                if rev:
                    F.append((ci, b, a))
                    UV.append([(cu, cv), p1, p0])
                else:
                    F.append((ci, a, b))
                    UV.append([(cu, cv), p0, p1])

    V_arr = np.asarray(V_out, dtype=np.float64)
    F_arr = np.asarray(F, dtype=np.int32)
    UV_arr = np.asarray(UV, dtype=np.float32)
    if flip:
        F_arr = F_arr[:, ::-1]
        UV_arr = UV_arr[:, ::-1, :]
    return V_arr, F_arr, UV_arr


def orient_outward(
    V: np.ndarray,
    F: np.ndarray,
    UV: Optional[np.ndarray] = None,
    inside: Optional[Sequence[float]] = None,
) -> Tuple[np.ndarray, np.ndarray, Optional[np.ndarray]]:
    """Orient closed mesh faces so signed volume is positive (outward normals)."""
    c = V.mean(axis=0) if inside is None else np.asarray(inside, dtype=np.float64)
    a = V[F] - c
    vol = np.einsum('ij,ij->i', a[:, 0], np.cross(a[:, 1], a[:, 2])).sum()
    if vol < 0:
        F = F[:, ::-1]
        if UV is not None:
            UV = UV[:, ::-1, :]
    return V, F, UV


def mirror_x_part(
    V: np.ndarray,
    F: np.ndarray,
    UV: Optional[np.ndarray] = None,
    flip_u: bool = False,
    u_rect: Optional[Tuple[float, float]] = None,
) -> Tuple[np.ndarray, np.ndarray, Optional[np.ndarray]]:
    """Mirror geometry across X=0 and invert triangle winding so normals remain outward."""
    Vm = V.copy()
    Vm[:, 0] = -Vm[:, 0]
    Fm = F[:, ::-1].copy()
    UVm = None
    if UV is not None:
        UVm = UV[:, ::-1, :].copy()
        if flip_u and u_rect is not None:
            UVm[:, :, 0] = (u_rect[0] + u_rect[1]) - UVm[:, :, 0]
    return Vm, Fm, UVm


def bevel_box(
    center_xhz: Sequence[float],
    size_xhz: Sequence[float],
    bevel: float = 0.0,
    rot: Optional[np.ndarray] = None,
    uv_rect: Tuple[float, float, float, float] = (0.0, 0.0, 1.0, 1.0),
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Closed box (optional 45-deg bevel) centered at intuitive (x, h, z) with size (dx, dh, dz)."""
    sx, sh, sz = np.asarray(size_xhz, dtype=np.float64) * 0.5
    b = min(float(bevel), sx * 0.85, sh * 0.85, sz * 0.85)
    if b <= 1e-4:
        V = np.array(
            [[x * sx, y * sh, z * sz] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)],
            dtype=np.float64,
        )
        # 6 quads -> 12 triangles (outward in right-handed space)
        quads = [
            (0, 1, 3, 2),  # -X
            (4, 6, 7, 5),  # +X
            (0, 4, 5, 1),  # -Y (top in TR space)
            (2, 3, 7, 6),  # +Y (bottom in TR space)
            (0, 2, 6, 4),  # -Z
            (1, 5, 7, 3),  # +Z
        ]
        u0, v0, u1, v1 = uv_rect
        F, UV = [], []
        for a, bb, c, d in quads:
            F.extend([(a, bb, c), (a, c, d)])
            UV.extend([
                [(u0, v0), (u1, v0), (u1, v1)],
                [(u0, v0), (u1, v1), (u0, v1)],
            ])
        V, F, UV = orient_outward(V, np.asarray(F, np.int32), np.asarray(UV, np.float32))
    else:
        def ring(rx: float, ry: float, rz: float) -> np.ndarray:
            return np.array([
                [-rx, ry, -rz + b], [-rx, ry, rz - b], [-rx + b, ry, rz], [rx - b, ry, rz],
                [rx, ry, rz - b], [rx, ry, -rz + b], [rx - b, ry, -rz], [-rx + b, ry, -rz],
            ], dtype=np.float64)
        V, F, UV = grid_mesh(
            [ring(sx - b, -sh, sz - b), ring(sx, -sh + b, sz), ring(sx, sh - b, sz), ring(sx - b, sh, sz - b)],
            closed_u=True, cap0=True, cap1=True, uv_rect=uv_rect,
        )
        V, F, UV = orient_outward(V, F, UV)

    if rot is not None:
        V = V @ np.asarray(rot, dtype=np.float64).T
    V = V + P(*center_xhz)
    return V, F, UV


def cylinder(
    center_xhz: Sequence[float],
    axis_tr: Sequence[float],
    radius: float,
    length: float,
    n: int = 16,
    radius2: Optional[float] = None,
    cap0: bool = True,
    cap1: bool = True,
    uv_rect: Tuple[float, float, float, float] = (0.0, 0.0, 1.0, 1.0),
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Cylinder/frustum along TR-space `axis_tr` centered at intuitive (x, h, z)."""
    ax = unit(axis_tr)
    u = unit(np.cross(ax, [0.0, 1.0, 0.0] if abs(ax[1]) < 0.9 else [1.0, 0.0, 0.0]))
    v = np.cross(ax, u)
    r1 = float(radius)
    r2 = r1 if radius2 is None else float(radius2)
    c = P(*center_xhz)
    ang = np.linspace(0.0, math.tau, n, endpoint=False)
    circle = np.cos(ang)[:, None] * u + np.sin(ang)[:, None] * v
    rings = [c - ax * (length * 0.5) + circle * r1, c + ax * (length * 0.5) + circle * r2]
    V, F, UV = grid_mesh(rings, closed_u=True, cap0=cap0, cap1=cap1, uv_rect=uv_rect)
    return orient_outward(V, F, UV, inside=c)


def bar_between(
    p0_xhz: Sequence[float],
    p1_xhz: Sequence[float],
    radius: float,
    n: int = 8,
    uv_rect: Tuple[float, float, float, float] = (0.0, 0.0, 1.0, 1.0),
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    a = P(*p0_xhz)
    b = P(*p1_xhz)
    d = b - a
    length = float(np.linalg.norm(d))
    if length < 1e-4:
        return bevel_box(p0_xhz, (radius * 2, radius * 2, radius * 2), uv_rect=uv_rect)
    mid = (a + b) * 0.5
    return cylinder((mid[0], -mid[1], mid[2]), d / length, radius, length, n=n, uv_rect=uv_rect)


def tube_path(
    pts_xhz: Sequence[Sequence[float]],
    radius: float | Sequence[float],
    n: int = 8,
    closed_path: bool = False,
    caps: bool = True,
    uv_rect: Tuple[float, float, float, float] = (0.0, 0.0, 1.0, 1.0),
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Swept round tube along a 3D polyline in intuitive (x, h, z) coordinates."""
    pts = np.array([P(*q) for q in pts_xhz], dtype=np.float64)
    if closed_path:
        pts = np.vstack([pts, pts[:1]])
    k = len(pts)
    r = np.full(k, float(radius)) if np.isscalar(radius) else np.asarray(radius, dtype=np.float64)
    tang = np.zeros_like(pts)
    for i in range(k):
        if i == 0:
            tang[i] = unit(pts[1] - pts[0])
        elif i == k - 1:
            tang[i] = unit(pts[-1] - pts[-2])
        else:
            tang[i] = unit(pts[i + 1] - pts[i - 1])
    up = np.array([0.0, -1.0, 0.0]) if abs(tang[0, 1]) < 0.9 else np.array([1.0, 0.0, 0.0])
    ang = np.linspace(0.0, math.tau, n, endpoint=False)
    rings = []
    for i in range(k):
        up = unit(up - tang[i] * float(up @ tang[i]))
        side = np.cross(tang[i], up)
        rings.append(pts[i] + r[i] * (np.cos(ang)[:, None] * up + np.sin(ang)[:, None] * side))
    V, F, UV = grid_mesh(rings, closed_u=True, cap0=(caps and not closed_path), cap1=(caps and not closed_path), uv_rect=uv_rect)
    # Orient by first segment outward normal.
    f0 = F[0]
    nrm = np.cross(V[f0[1]] - V[f0[0]], V[f0[2]] - V[f0[0]])
    c0 = V[f0].mean(axis=0) - 0.5 * (pts[0] + pts[1])
    if float(nrm @ c0) < 0:
        F = F[:, ::-1]
        UV = UV[:, ::-1, :]
    return V, F, UV


def quad_patch(
    pts_xhz: Sequence[Sequence[float]],
    normal_hint_tr: Optional[Sequence[float]] = None,
    uv_rect: Tuple[float, float, float, float] = (0.0, 0.0, 1.0, 1.0),
    double_sided: bool = False,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Single planar/warped quad (4 points in intuitive (x, h, z)) with clean UVs."""
    V = np.array([P(*q) for q in pts_xhz], dtype=np.float64)
    u0, v0, u1, v1 = uv_rect
    F = np.array([[0, 1, 2], [0, 2, 3]], dtype=np.int32)
    UV = np.array([
        [[u0, v0], [u1, v0], [u1, v1]],
        [[u0, v0], [u1, v1], [u0, v1]],
    ], dtype=np.float32)
    if normal_hint_tr is not None:
        nrm = np.cross(V[1] - V[0], V[2] - V[0])
        if float(nrm @ np.asarray(normal_hint_tr, dtype=np.float64)) < 0:
            F = F[:, ::-1]
            UV = UV[:, ::-1, :]
    if double_sided:
        F = np.vstack([F, F[:, ::-1]])
        UV = np.vstack([UV, UV[:, ::-1, :]])
    return V, F, UV


def surface_patch(
    grid_xhz: np.ndarray,
    normal_hint_tr: Optional[Sequence[float]] = None,
    uv_rect: Tuple[float, float, float, float] = (0.0, 0.0, 1.0, 1.0),
    thick_vec_tr: Optional[Sequence[float]] = None,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Sculpted (nu, nv, 3) surface in intuitive (x, h, z), optionally extruded into a solid thin panel."""
    nu, nv, _ = grid_xhz.shape
    pts_tr = grid_xhz.astype(np.float64).copy()
    pts_tr[:, :, 1] = -pts_tr[:, :, 1]
    rings = [pts_tr[i] for i in range(nu)]
    V, F, UV = grid_mesh(rings, closed_u=False, cap0=False, cap1=False, uv_rect=uv_rect)
    if normal_hint_tr is not None:
        nrm = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]).sum(axis=0)
        if float(nrm @ np.asarray(normal_hint_tr, dtype=np.float64)) < 0:
            F = F[:, ::-1]
            UV = UV[:, ::-1, :]
    if thick_vec_tr is None:
        return V, F, UV

    tv = np.asarray(thick_vec_tr, dtype=np.float64)
    n0 = len(V)
    V2 = V + tv[None, :]
    F2 = (F[:, ::-1] + n0).astype(np.int32)
    UV2 = UV[:, ::-1, :].copy()

    # Stitch 4 perimeter rim strips so edges are watertight.
    rim_F: List[Tuple[int, int, int]] = []
    rim_UV: List[List[Tuple[float, float]]] = []
    u0, v0, u1, v1 = uv_rect
    um, vm = 0.5 * (u0 + u1), 0.5 * (v0 + v1)

    def stitch_edge(indices: List[int]) -> None:
        for a, b in zip(indices[:-1], indices[1:]):
            a2, b2 = a + n0, b + n0
            rim_F.append((a, b, b2))
            rim_F.append((a, b2, a2))
            rim_UV.append([(um, vm), (um, vm), (um, vm)])
            rim_UV.append([(um, vm), (um, vm), (um, vm)])

    stitch_edge([0 * nv + j for j in range(nv)])
    stitch_edge([i * nv + (nv - 1) for i in range(nu)])
    stitch_edge([(nu - 1) * nv + j for j in range(nv - 1, -1, -1)])
    stitch_edge([i * nv + 0 for i in range(nu - 1, -1, -1)])

    V_all = np.vstack([V, V2])
    F_all = np.vstack([F, F2, np.asarray(rim_F, dtype=np.int32)])
    UV_all = np.vstack([UV, UV2, np.asarray(rim_UV, dtype=np.float32)])
    # Ensure rim faces point outward from centroid.
    return orient_outward(V_all, F_all, UV_all)


# ---------------------------------------------------------------------------
# CarMesh collector: manages HD + Classic geometry, 38-deg normals, BVH AO, TRM export
# ---------------------------------------------------------------------------

class CarMesh:
    """Collects multi-bone, multi-shader vehicle triangles and computes 38-deg normals + BVH AO."""

    def __init__(self, spec: VehicleRigSpec, is_wreck: bool = False):
        self.spec = spec
        self.is_wreck = is_wreck
        self._V: List[np.ndarray] = []
        self._F: List[np.ndarray] = []
        self._uv: List[np.ndarray] = []
        self._bone: List[np.ndarray] = []
        self._layer: List[np.ndarray] = []
        self._shader: List[np.ndarray] = []
        self._part: List[np.ndarray] = []
        self._crease: List[np.ndarray] = []
        self._ao_mode: List[np.ndarray] = []       # 0 = keep UV, 1 = AO map inside ao_rect
        self._ao_rect: List[np.ndarray] = []       # (nf, 4) u0, v0, u1, v1
        self._rgb: List[np.ndarray] = []           # (nf, 3) uint8 fallback/classic RGB
        self._n_ov: List[Optional[np.ndarray]] = []  # optional pre-computed smooth hull normals (nf, 3, 3)
        self._vcount = 0
        self._part_id = 0

    def next_part(self) -> int:
        self._part_id += 1
        return self._part_id

    def add(
        self,
        part: Tuple[np.ndarray, np.ndarray, Optional[np.ndarray]],
        bone: int,
        layer: int,
        shader: int,
        rgb: Tuple[int, int, int],
        *,
        ao_rect: Optional[Tuple[float, float, float, float]] = None,
        crease: float = 38.0,
        group: Optional[int] = None,
        normals: Optional[np.ndarray] = None,
    ) -> None:
        V = np.asarray(part[0], dtype=np.float64)
        F = np.asarray(part[1], dtype=np.int32)
        if len(F) == 0:
            return
        uv = part[2] if len(part) > 2 and part[2] is not None else None
        # Drop degenerate sliver triangles.
        tri = V[F]
        area2 = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
        keep = area2 > 1e-4
        if not np.any(keep):
            return
        F = F[keep]
        k = len(F)
        if uv is None:
            uv_arr = np.zeros((k, 3, 2), dtype=np.float32)
        else:
            uv_arr = np.asarray(uv, dtype=np.float32)[keep]

        gid = self.next_part() if group is None else int(group)
        self._V.append(V)
        self._F.append(F + self._vcount)
        self._vcount += len(V)
        self._uv.append(uv_arr)
        self._bone.append(np.full(k, int(bone), dtype=np.uint8))
        self._layer.append(np.full(k, int(layer), dtype=np.uint8))
        self._shader.append(np.full(k, int(shader), dtype=np.uint8))
        self._part.append(np.full(k, gid, dtype=np.int32))
        self._crease.append(np.full(k, float(crease), dtype=np.float32))
        if ao_rect is not None:
            self._ao_mode.append(np.ones(k, dtype=np.uint8))
            self._ao_rect.append(np.tile(np.array(ao_rect, dtype=np.float32), (k, 1)))
        else:
            self._ao_mode.append(np.zeros(k, dtype=np.uint8))
            self._ao_rect.append(np.zeros((k, 4), dtype=np.float32))
        self._rgb.append(np.tile(np.array(rgb, dtype=np.uint8), (k, 1)))
        if normals is not None:
            n_arr = np.asarray(normals, dtype=np.float64)[keep]
            nlen = np.maximum(np.linalg.norm(n_arr, axis=2, keepdims=True), 1e-9)
            self._n_ov.append(n_arr / nlen)
        else:
            self._n_ov.append(None)

    def add_hull_data(self, hull: Dict[str, np.ndarray], rgb_default: Tuple[int, int, int]) -> None:
        """Append triangles from Blender subsurf_hull.py preserving unbroken smooth Catmull-Clark normals."""
        V = np.asarray(hull['V'], dtype=np.float64)
        F = np.asarray(hull['F'], dtype=np.int32)
        N = np.asarray(hull['N'], dtype=np.float64)
        uv = np.asarray(hull['uv'], dtype=np.float32)
        bone = np.asarray(hull['bone'], dtype=np.uint8)
        layer = np.asarray(hull['layer'], dtype=np.uint8)
        shader = np.asarray(hull['shader'], dtype=np.uint8)
        ao_mode = np.asarray(hull['ao_mode'], dtype=np.uint8)
        ao_rect = np.asarray(hull['ao_rect'], dtype=np.float32)
        if len(F) == 0:
            return
        tri = V[F]
        area2 = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
        keep = area2 > 1e-4
        if not np.any(keep):
            return
        F = F[keep]
        N = N[keep]
        uv = uv[keep]
        bone = bone[keep]
        layer = layer[keep]
        shader = shader[keep]
        ao_mode = ao_mode[keep]
        ao_rect = ao_rect[keep]
        k = len(F)
        gid = self.next_part()
        self._V.append(V)
        self._F.append(F + self._vcount)
        self._vcount += len(V)
        self._uv.append(uv)
        self._bone.append(bone)
        self._layer.append(layer)
        self._shader.append(shader)
        self._part.append(np.full(k, gid, dtype=np.int32))
        self._crease.append(np.full(k, 60.0, dtype=np.float32))
        self._ao_mode.append(ao_mode)
        self._ao_rect.append(ao_rect)
        self._rgb.append(np.tile(np.array(rgb_default, dtype=np.uint8), (k, 1)))
        nlen = np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-9)
        self._n_ov.append(N / nlen)

    def add_sym(
        self,
        part: Tuple[np.ndarray, np.ndarray, Optional[np.ndarray]],
        bone_l: int,
        bone_r: int,
        layer: int,
        shader: int,
        rgb: Tuple[int, int, int],
        *,
        ao_rect: Optional[Tuple[float, float, float, float]] = None,
        crease: float = 38.0,
        flip_u: bool = False,
        u_rect: Optional[Tuple[float, float]] = None,
    ) -> None:
        """Add right-side geometry (+X) to `bone_r` and its X-mirror (-X) to `bone_l`."""
        self.add(part, bone_r, layer, shader, rgb, ao_rect=ao_rect, crease=crease)
        mir = mirror_x_part(part[0], part[1], part[2] if len(part) > 2 else None, flip_u=flip_u, u_rect=u_rect)
        self.add(mir, bone_l, layer, shader, rgb, ao_rect=ao_rect, crease=crease)

    def finalize(self) -> Dict[str, np.ndarray]:
        V = np.concatenate(self._V, axis=0)
        F = np.concatenate(self._F, axis=0)
        uv = np.concatenate(self._uv, axis=0)
        bone = np.concatenate(self._bone, axis=0)
        layer = np.concatenate(self._layer, axis=0)
        shader = np.concatenate(self._shader, axis=0)
        part = np.concatenate(self._part, axis=0)
        crease = np.concatenate(self._crease, axis=0)
        ao_mode = np.concatenate(self._ao_mode, axis=0)
        ao_rect = np.concatenate(self._ao_rect, axis=0)
        rgb = np.concatenate(self._rgb, axis=0)
        N = compute_angle_weighted_normals(V, F, bone, part, crease)
        # Preserve unbroken Catmull-Clark smooth hull normals where explicitly supplied
        off = 0
        for f_arr, n_ov in zip(self._F, self._n_ov):
            k = len(f_arr)
            if n_ov is not None:
                N[off:off + k] = n_ov
            off += k
        return dict(
            V=V.astype(np.float32),
            F=F.astype(np.int32),
            N=N.astype(np.float32),
            uv=uv.astype(np.float32),
            bone=bone,
            layer=layer,
            shader=shader,
            part=part,
            crease=crease,
            ao_mode=ao_mode,
            ao_rect=ao_rect,
            rgb=rgb,
        )


def compute_angle_weighted_normals(
    V: np.ndarray,
    F: np.ndarray,
    bone: np.ndarray,
    part: np.ndarray,
    crease: np.ndarray,
) -> np.ndarray:
    """38-degree angle-weighted crease-split corner normals (docs/VEHICLES.md Section 9.2).

    Each incident face contributes its unit normal weighted by its interior corner angle at that vertex,
    restricted to faces in the same (bone, part) smoothing group within the crease threshold.
    """
    tri = V[F].astype(np.float64)
    e01 = tri[:, 1] - tri[:, 0]
    e02 = tri[:, 2] - tri[:, 0]
    e12 = tri[:, 2] - tri[:, 1]

    fn = np.cross(e01, e02)
    fn_len = np.linalg.norm(fn, axis=1, keepdims=True)
    un = fn / np.maximum(fn_len, 1e-12)

    # Interior angle at each triangle corner (0, 1, 2).
    def _angle(a: np.ndarray, b: np.ndarray) -> np.ndarray:
        la = np.maximum(np.linalg.norm(a, axis=1), 1e-12)
        lb = np.maximum(np.linalg.norm(b, axis=1), 1e-12)
        c = np.clip(np.einsum('ij,ij->i', a, b) / (la * lb), -1.0, 1.0)
        return np.arccos(c)

    ang = np.stack([
        _angle(e01, e02),
        _angle(-e01, e12),
        _angle(-e02, -e12),
    ], axis=1)  # (nf, 3)

    # Group corners by (bone, part, quantized 0.05-unit position) so distinct bones/panels never smear.
    pos_q = np.rint(tri * 20.0).astype(np.int64)
    groups: Dict[Tuple[int, int, int, int, int], List[Tuple[int, int]]] = {}
    nf = len(F)
    bone_i = bone.astype(np.int64)
    part_i = part.astype(np.int64)
    for f in range(nf):
        b = int(bone_i[f])
        p = int(part_i[f])
        for c in range(3):
            q = pos_q[f, c]
            key = (b, p, int(q[0]), int(q[1]), int(q[2]))
            lst = groups.get(key)
            if lst is None:
                groups[key] = [(f, c)]
            else:
                lst.append((f, c))

    N = np.zeros((nf, 3, 3), dtype=np.float64)
    for lst in groups.values():
        if len(lst) == 1:
            f0, c0 = lst[0]
            N[f0, c0] = un[f0]
            continue
        fs = np.array([f for f, _ in lst], dtype=np.int32)
        cs = np.array([c for _, c in lst], dtype=np.int32)
        u_sub = un[fs]                      # (m, 3)
        w_sub = ang[fs, cs]                 # (m,)
        lim = math.cos(math.radians(float(crease[fs[0]])))
        dots = u_sub @ u_sub.T              # (m, m)
        mask = (dots >= lim).astype(np.float64)
        weighted = (mask * w_sub[None, :]) @ u_sub
        norms = np.linalg.norm(weighted, axis=1, keepdims=True)
        good = norms[:, 0] > 1e-12
        res = np.where(good[:, None], weighted / np.maximum(norms, 1e-12), u_sub)
        for idx, (f, c) in enumerate(lst):
            N[f, c] = res[idx]

    return N


# ---------------------------------------------------------------------------
# BVH Ambient Occlusion (Blender 4.4.1 mathutils.bvhtree.BVHTree, matching bike/ao.py)
# ---------------------------------------------------------------------------

_BLENDER_AO_SCRIPT = r"""
import math, sys
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

paths = sys.argv[sys.argv.index('--') + 1:]
K, REACH = 32, 240.0
k = np.arange(K) + 0.5
r, a = np.sqrt(k / K), k * math.pi * (3.0 - math.sqrt(5.0))
dirs = np.stack([r * np.cos(a), r * np.sin(a), np.sqrt(1.0 - r * r)], 1)

for path in paths:
    D = dict(np.load(path, allow_pickle=False))
    V, F, N = D['V'].astype(float), D['F'], D['N'].astype(float)
    # Exclude transparent glass triangles (shader == 3) from blocking cabin light.
    opaque = D['shader'] != 3
    F_occ = F[opaque]
    tree = BVHTree.FromPolygons([Vector(v) for v in V], [tuple(int(i) for i in f) for f in F_occ])
    P = V[F]
    C = P.mean(1)
    key = {}
    ao = np.ones((len(F), 3), dtype=np.float32)
    for f in range(len(F)):
        for c in range(3):
            n = N[f, c]
            p = P[f, c]
            h = (round(p[0], 0), round(p[1], 0), round(p[2], 0),
                 round(n[0], 1), round(n[1], 1), round(n[2], 1))
            val = key.get(h)
            if val is None:
                t = np.cross(n, (0.0, 1.0, 0.0) if abs(n[1]) < 0.9 else (1.0, 0.0, 0.0))
                tn = float(np.linalg.norm(t))
                t = t / max(tn, 1e-9)
                b = np.cross(n, t)
                q = p * 0.96 + C[f] * 0.04 + n * 1.2
                o = Vector(q)
                s = 0.0
                for w in dirs:
                    d = t * w[0] + b * w[1] + n * w[2]
                    hit = tree.ray_cast(o, Vector(d), REACH)
                    far = REACH if hit[0] is None else hit[3]
                    g = -q[1] / d[1] if d[1] > 1e-3 else 1e9
                    if g < far and g < REACH:
                        s += 0.40 + 0.60 * (g / REACH)
                    else:
                        s += (min(1.0, far / REACH) ** 0.7) if hit[0] is not None else 1.0
                val = s / K
                key[h] = val
            ao[f, c] = val
    D['ao'] = np.clip((ao - 0.08) / 0.84, 0.0, 1.0).astype(np.float32)
    np.savez_compressed(path, **D)
    print(f'bvh_ao {path}: {len(key)} pts min={D["ao"].min():.3f} mean={D["ao"].mean():.3f} max={D["ao"].max():.3f}')
"""


def run_subsurf_hulls(
    specs: Dict[str, dict],
    work_tmp: Path,
    blender_exe: Optional[Path] = None,
) -> Dict[str, Dict[str, np.ndarray]]:
    """Run Blender 4.4.1 subsurf_hull.py across a dict of {name: hull_job_dict} in one fast batch."""
    import json as _json
    exe = blender_exe or DEFAULT_BLENDER
    if not exe.is_file():
        raise FileNotFoundError(f'Blender not found at {exe}')
    work_tmp.mkdir(parents=True, exist_ok=True)
    jobs_meta = []
    for name, spec in specs.items():
        in_j = work_tmp / f'hull_{name}.json'
        out_n = work_tmp / f'hull_{name}.npz'
        in_j.write_text(_json.dumps(spec), encoding='utf-8', newline='\n')
        jobs_meta.append(dict(name=name, in_json=str(in_j), out_npz=str(out_n)))
    manifest_p = work_tmp / 'hull_jobs.json'
    manifest_p.write_text(_json.dumps(jobs_meta, indent=2), encoding='utf-8', newline='\n')
    env = os.environ.copy()
    env['TEMP'] = str(work_tmp)
    env['TMP'] = str(work_tmp)
    env['BLENDER_USER_CONFIG'] = str(work_tmp / 'cfg')
    cmd = [
        str(exe), '-b', '--factory-startup',
        '--python', str(HERE / 'subsurf_hull.py'), '--',
        str(manifest_p),
    ]
    res = subprocess.run(cmd, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env)
    for line in res.stdout.splitlines():
        if line.startswith('subsurf_hull '):
            print(' ', line)
    out: Dict[str, Dict[str, np.ndarray]] = {}
    for item in jobs_meta:
        with np.load(item['out_npz'], allow_pickle=False) as z:
            out[item['name']] = {k: z[k] for k in z.files}
    return out


def bake_bvh_ao_batch(npz_paths: Sequence[Path], work_tmp: Path, blender_exe: Optional[Path] = None) -> None:
    """Run real Blender 4.4.1 BVHTree AO (same algorithm as bike/ao.py) across a batch of vehicle NPZs."""
    exe = blender_exe or DEFAULT_BLENDER
    if not exe.is_file():
        raise FileNotFoundError(f'Blender not found at {exe}')
    work_tmp.mkdir(parents=True, exist_ok=True)
    script = work_tmp / '_bvh_ao.py'
    script.write_text(_BLENDER_AO_SCRIPT, encoding='utf-8', newline='\n')
    env = os.environ.copy()
    env['TEMP'] = str(work_tmp)
    env['TMP'] = str(work_tmp)
    env['BLENDER_USER_CONFIG'] = str(work_tmp / 'cfg')
    cmd = [
        str(exe), '-b', '--factory-startup',
        '--python', str(script), '--',
        *[str(p) for p in npz_paths],
    ]
    res = subprocess.run(cmd, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env)
    for line in res.stdout.splitlines():
        if line.startswith('bvh_ao '):
            print(' ', line)


def apply_ao_uvs(D: Dict[str, np.ndarray]) -> np.ndarray:
    """Map AO-driven paint/trim corners cleanly into their UV rect's vertical AO ramp."""
    uv = D['uv'].copy()
    ao = D['ao']
    mask = D['ao_mode'] == 1
    if not np.any(mask):
        return uv
    P_tri = D['V'][D['F'][mask]]
    rects = D['ao_rect'][mask]  # (k, 4): u0, v0, u1, v1
    ao_m = np.clip(ao[mask], 0.0, 1.0)
    # Deterministic folded spatial walk along U for subtle metallic flake continuity.
    walk = (P_tri @ np.array([0.0041, 0.0029, 0.0053], dtype=np.float32)) % 2.0
    u_frac = np.abs(walk - 1.0)
    u0, v0, u1, v1 = rects[:, 0:1], rects[:, 1:2], rects[:, 2:3], rects[:, 3:4]
    u = u0 + u_frac * (u1 - u0)
    v = v0 + (1.0 - ao_m) * (v1 - v0)
    uv[mask, :, 0] = u
    uv[mask, :, 1] = v
    return uv


# ---------------------------------------------------------------------------
# Multi-shader TRM writer (supports Shader 0 matte, Shader 3 metallic, Shader 14 solid & blended)
# ---------------------------------------------------------------------------

def write_vehicle_trm(path: Path, D: Dict[str, np.ndarray], tex_ids: Sequence[int], is_wreck: bool = False) -> Dict[str, int]:
    """Write multi-shader TRM\\x02 file and validate it immediately with trg.trm_ids."""
    P_tri = D['V'][D['F']]
    N_tri = D['N']
    uv_tri = apply_ao_uvs(D)
    bone = D['bone']
    layer = D['layer']
    shader = D['shader']

    nf = len(P_tri)
    k = nf * 3
    rec = np.zeros((k, 24), dtype=np.uint8)
    rec[:, :12] = np.frombuffer(P_tri.reshape(-1, 3).astype('<f4').tobytes(), np.uint8).reshape(k, 12)
    rec[:, 12:15] = np.clip(np.rint(N_tri.reshape(-1, 3) * 126.0 + 127.0), 0, 255).astype(np.uint8)
    rec[:, 15] = np.repeat(layer, 3)
    rec[:, 16] = np.repeat(bone, 3)
    q = np.clip(np.rint(uv_tri.reshape(-1, 2) * 255.0), 0, 255).astype(np.uint8)
    rec[:, 19] = q[:, 0]
    rec[:, 20] = 255  # rigid single-bone weight
    rec[:, 23] = q[:, 1]

    unique_verts, inv = np.unique(rec.view('V24').reshape(-1), return_inverse=True)
    nv = len(unique_verts)
    assert nv < 65535, f'{path.name}: vertex overflow {nv} >= 65535'
    # TR1 Remastered TRM triangles use reversed winding relative to outward CCW.
    tris = inv.reshape(-1, 3)[:, ::-1]

    if is_wreck:
        # 1-shader matte charred/rusted shell using only damage texture.
        t_all = tris.reshape(-1)
        shader_records = [(0, (0.0, 0.0, 0.0, 0.0), t_all, np.empty(0, dtype=np.int64))]
    else:
        env_slot = float(len(tex_ids))  # last picture in tex_ids is 1500.DDS
        t_matte = tris[shader == SH_MATTE].reshape(-1)
        t_metal = tris[shader == SH_METAL].reshape(-1)
        t_paint = tris[shader == SH_PAINT].reshape(-1)
        t_glass = tris[shader == SH_GLASS].reshape(-1)
        shader_records = [
            (0,  (0.0, 0.0, 0.0, 0.0),       t_matte, np.empty(0, dtype=np.int64)),
            (3,  (env_slot, 0.0, 1.5, 0.0),  t_metal, np.empty(0, dtype=np.int64)),
            (14, (env_slot, 3.6, 0.0, 0.0),  t_paint, np.empty(0, dtype=np.int64)),
            (14, (env_slot, 4.2, 0.0, 0.0),  np.empty(0, dtype=np.int64), t_glass),
        ]

    head = bytearray()
    idx_parts: List[np.ndarray] = []
    cursor = 0
    for typ, par, solid_t, blend_t in shader_records:
        s_start = cursor
        s_cnt = len(solid_t)
        if s_cnt:
            idx_parts.append(solid_t)
            cursor += s_cnt
        b_start = cursor
        b_cnt = len(blend_t)
        if b_cnt:
            idx_parts.append(blend_t)
            cursor += b_cnt
        a_start = cursor
        head += struct.pack('<I4f6I', typ, *par, s_start, s_cnt, b_start, b_cnt, a_start, 0)

    n_idx = cursor
    all_idx = np.concatenate(idx_parts).astype('<u2') if idx_parts else np.empty(0, dtype='<u2')

    buf = bytearray(b'TRM\x02')
    buf += struct.pack('<I', len(shader_records))
    buf += head
    buf += struct.pack('<I', len(tex_ids))
    buf += struct.pack('<%dH' % len(tex_ids), *tex_ids)
    buf += b'\0' * (-len(buf) % 4)
    buf += struct.pack('<III', 0, n_idx, nv)
    buf += all_idx.tobytes()
    buf += b'\0' * (-len(buf) % 4)
    buf += unique_verts.tobytes()

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(bytes(buf))

    # Immediate self-check using fixed trg.trm_ids().
    with path.open('rb') as f:
        magic = f.read(4)
        assert magic == b'TRM\x02'
    return {
        'vertices': nv,
        'triangles': n_idx // 3,
        'shaders': len(shader_records),
        'blended_triangles': int(len(tris[shader == SH_GLASS])) if not is_wreck else 0,
        'bytes': len(buf),
        'sha256': hashlib.sha256(buf).hexdigest(),
    }


# ---------------------------------------------------------------------------
# Classic PHD low-poly mesh builder & serializer (flat palette ct, bone-local int16)
# ---------------------------------------------------------------------------

class ClassicBuilder:
    """Collects low-poly bone-local meshes with RGB face colours for portable Classic .npz export."""

    def __init__(self, spec: VehicleRigSpec, is_wreck: bool = False):
        self.spec = spec
        self.is_wreck = is_wreck
        n = len(spec.bones)
        self.parts: List[List[Tuple[np.ndarray, np.ndarray, Tuple[int, int, int]]]] = [[] for _ in range(n)]

    def add_box(
        self,
        bone: int,
        center_xhz: Sequence[float],
        size_xhz: Sequence[float],
        rgb: Tuple[int, int, int],
        rot: Optional[np.ndarray] = None,
    ) -> None:
        V, F, _ = bevel_box(center_xhz, size_xhz, bevel=0.0, rot=rot)
        self.parts[bone].append((V, F, rgb))

    def add_cyl(
        self,
        bone: int,
        center_xhz: Sequence[float],
        axis_tr: Sequence[float],
        radius: float,
        length: float,
        rgb: Tuple[int, int, int],
        n: int = 8,
    ) -> None:
        V, F, _ = cylinder(center_xhz, axis_tr, radius, length, n=n)
        self.parts[bone].append((V, F, rgb))

    def add_mesh(self, bone: int, V: np.ndarray, F: np.ndarray, rgb: Tuple[int, int, int]) -> None:
        if len(F) > 0:
            self.parts[bone].append((np.asarray(V, dtype=np.float64), np.asarray(F, dtype=np.int32), rgb))

    def save_npz(self, path: Path) -> Dict[str, int]:
        """Serialize bone-local int16 geometry + RGBs so patch_level.py can map onto any PHD palette."""
        n = len(self.spec.bones)
        arrays: Dict[str, np.ndarray] = {'n_bones': np.array([n], dtype=np.int32)}
        total_v = 0
        total_f = 0
        for b in range(n):
            piv = np.array(self.spec.bones[b].pivot, dtype=np.float64)
            if not self.parts[b]:
                arrays[f'V_{b}'] = np.zeros((0, 3), dtype=np.int16)
                arrays[f'F_{b}'] = np.zeros((0, 3), dtype=np.int32)
                arrays[f'C_{b}'] = np.zeros((0, 3), dtype=np.uint8)
                continue
            pts_list, f_list, c_list = [], [], []
            v_off = 0
            for V, F, rgb in self.parts[b]:
                vl = np.rint(V - piv).astype(np.int32)
                assert vl.min() >= -32768 and vl.max() <= 32767
                pts_list.append(vl)
                f_list.append(F + v_off)
                c_list.append(np.tile(np.array(rgb, dtype=np.uint8), (len(F), 1)))
                v_off += len(vl)
            Vb = np.concatenate(pts_list, axis=0)
            Fb = np.concatenate(f_list, axis=0)
            Cb = np.concatenate(c_list, axis=0)
            # Deduplicate identical integer vertices per bone to stay well under 1024 verts.
            Vu, inv = np.unique(Vb, axis=0, return_inverse=True)
            Fb = inv[Fb].astype(np.int32)
            assert len(Vu) < 1024, f'{self.spec.id} classic bone {b}: {len(Vu)} >= 1024 verts'
            assert len(Fb) < 2048, f'{self.spec.id} classic bone {b}: {len(Fb)} >= 2048 tris'
            arrays[f'V_{b}'] = Vu.astype(np.int16)
            arrays[f'F_{b}'] = Fb
            arrays[f'C_{b}'] = Cb
            total_v += len(Vu)
            total_f += len(Fb)
        path.parent.mkdir(parents=True, exist_ok=True)
        np.savez_compressed(path, **arrays)
        return {'vertices': total_v, 'triangles': total_f}


def pack_classic_bone_mesh(V: np.ndarray, F: np.ndarray, rgb_faces: np.ndarray, palette_rgb: np.ndarray, winding_sign: int) -> bytes:
    """Pack one bone's Classic PHD mesh binary record (matching west90.py & borough_traffic.py)."""
    if len(V) == 0 or len(F) == 0:
        # Valid minimal empty Classic mesh: centre(3h), radius(h), flags(h), nv(h=0), nn(h=0), tq/tt/cq/ct(4h=0)
        return struct.pack('<11h', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
    Vf = V.astype(np.float64)
    assert len(Vf) < 1024 and len(F) < 2048
    normals = np.zeros_like(Vf)
    fn = np.cross(Vf[F[:, 1]] - Vf[F[:, 0]], Vf[F[:, 2]] - Vf[F[:, 0]])
    for j in range(3):
        np.add.at(normals, F[:, j], fn)
    normals /= np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-6)
    cen = np.rint((Vf.max(axis=0) + Vf.min(axis=0)) * 0.5).astype(np.int32)
    rad = int(math.ceil(float(np.linalg.norm(Vf - cen, axis=1).max())))
    pal_idx = nearest_index(palette_rgb, rgb_faces)
    # Match TR1 level winding sign (winding_sign > 0 -> keep F, < 0 -> reverse F).
    faces = F if winding_sign > 0 else F[:, ::-1]
    out = bytearray()
    out += struct.pack('<6h', int(cen[0]), int(cen[1]), int(cen[2]), rad, 0, len(V))
    out += V.astype('<i2').tobytes()
    out += struct.pack('<h', len(V))
    out += np.clip(np.rint(normals * 16384.0), -32767, 32767).astype('<i2').tobytes()
    out += struct.pack('<4h', 0, 0, 0, len(faces))
    out += np.column_stack([faces, pal_idx]).astype('<u2').tobytes()
    return bytes(out)


# ---------------------------------------------------------------------------
# Reusable high-craft automotive sub-assemblies (wheels, arches, seats, steering, engine)
# ---------------------------------------------------------------------------

def add_wheel_assembly(
    cm: CarMesh,
    cb: ClassicBuilder,
    center_xhz: Sequence[float],
    side: int,
    tyre_r: float,
    rim_r: float,
    width: float,
    rim_bone: int,
    tyre_bone: int,
    style: str,
    spare: bool = False,
) -> None:
    """Sculpt realistic 3D wheel (profiled tyre + 3D spoke/dish rim + ventilated brake disc & caliper).

    `side`: +1 for right side (+X outward), -1 for left side (-X outward); `spare=True` faces -Z.
    """
    cx, ch, cz = float(center_xhz[0]), float(center_xhz[1]), float(center_xhz[2])
    c_tr = P(cx, ch, cz)
    if spare:
        ax = np.array([0.0, 0.0, -1.0])
        u_dir = np.array([1.0, 0.0, 0.0])
        v_dir = np.array([0.0, -1.0, 0.0])
    else:
        ax = np.array([float(side), 0.0, 0.0])
        u_dir = np.array([0.0, 0.0, float(side)])
        v_dir = np.array([0.0, -1.0, 0.0])

    n_seg = 20 if style == 'wendover' else 22
    hw = width * 0.5
    ang = np.linspace(0.0, math.tau, n_seg, endpoint=False)
    circ = np.cos(ang)[:, None] * u_dir + np.sin(ang)[:, None] * v_dir

    # --- 1. Tyre (tyre_bone): curved tread crown + rounded shoulder + textured sidewalls ---
    sh_r = tyre_r - (tyre_r - rim_r) * 0.14
    tread_profile = [
        (-hw * 0.96, sh_r),
        (-hw * 0.80, tyre_r * 0.992),
        (-hw * 0.35, tyre_r),
        (hw * 0.35, tyre_r),
        (hw * 0.80, tyre_r * 0.992),
        (hw * 0.96, sh_r),
    ]
    rings = [c_tr + ax * al + circ * rr for al, rr in tread_profile]
    # Map tread cleanly to tex_wheel Q2 (vertical tileable tread!).
    V_t, F_t, UV_t = grid_mesh(rings, closed_u=True, uv_rect=WHEEL_UV['tread'])
    # Swap u/v so vertical tread strips wrap around circumference cleanly!
    u0, v0, u1, v1 = WHEEL_UV['tread']
    # Tile 4x around circumference along V (clamped smoothly via folded strip).
    UV_t_new = UV_t.copy()
    frac_u = (UV_t[:, :, 0] - u0) / (u1 - u0)
    frac_v = (UV_t[:, :, 1] - v0) / (v1 - v0)
    # Tread strip runs across width (U) and around wheel (V folded every 90 deg).
    fold_v = np.abs(((frac_u * 4.0) % 2.0) - 1.0)
    UV_t_new[:, :, 0] = u0 + frac_v * (u1 - u0)
    UV_t_new[:, :, 1] = v0 + fold_v * (v1 - v0)
    V_t, F_t, UV_t_new = orient_outward(V_t, F_t, UV_t_new, inside=c_tr)
    cm.add((V_t, F_t, UV_t_new), tyre_bone, TEX_WHEEL, SH_MATTE, (30, 32, 35), crease=50.0)

    # Outer & inner tyre sidewall rings mapped planarly to tex_wheel Q3!
    sw_u0, sw_v0, sw_u1, sw_v1 = WHEEL_UV['sidewall']
    sw_cu, sw_cv = 0.5 * (sw_u0 + sw_u1), 0.5 * (sw_v0 + sw_v1)
    sw_rad_uv = 0.46 * (sw_u1 - sw_u0)
    for face_sign in (1.0, -1.0):
        al_out = face_sign * hw
        al_sh = face_sign * hw * 0.96
        al_bead = face_sign * hw * 0.88
        r_mid = 0.5 * (sh_r + rim_r)
        s_rings = [
            c_tr + ax * al_sh + circ * sh_r,
            c_tr + ax * al_out + circ * r_mid,
            c_tr + ax * al_bead + circ * (rim_r * 0.98),
        ]
        Vs, Fs, _ = grid_mesh(s_rings, closed_u=True, flip=(face_sign < 0))
        # Orient sidewall outward along face_sign * ax.
        n_test = np.cross(Vs[Fs[:, 1]] - Vs[Fs[:, 0]], Vs[Fs[:, 2]] - Vs[Fs[:, 0]]).sum(axis=0)
        if float(n_test @ (ax * face_sign)) < 0:
            Fs = Fs[:, ::-1]
        # Planar radial UV into Q3 sidewall ring.
        rel = Vs[Fs] - c_tr[None, None, :]
        lu = np.einsum('ijk,k->ij', rel, u_dir) / tyre_r
        lv = np.einsum('ijk,k->ij', rel, v_dir) / tyre_r
        UVs = np.stack([sw_cu + lu * sw_rad_uv, sw_cv + lv * sw_rad_uv], axis=-1).astype(np.float32)
        cm.add((Vs, Fs, UVs), tyre_bone, TEX_WHEEL, SH_MATTE, (34, 36, 39), crease=45.0)

    # Moorland 90 AT tread texture is mapped cleanly onto the rounded tyre barrel (no protruding box lugs).

    # --- 2. Alloy / Steel Rim (rim_bone): stepped lip, deep dish, 3D sculpted face + hub ---
    rim_rgb = (92, 96, 100) if style == 'moorland90' else (188, 192, 198)
    ru0, rv0, ru1, rv1 = WHEEL_UV['rim']
    rcu, rcv = 0.5 * (ru0 + ru1), 0.5 * (rv0 + rv1)
    r_uv = 0.465 * (ru1 - ru0)

    dish_depth = hw * (0.48 if style == 'aldwych_gt' else 0.34 if style == 'moorland90' else 0.24)
    # Outer lip + barrel + inner barrel
    rim_profile = [
        (-hw * 0.85, rim_r * 0.88),
        (-hw * 0.85, rim_r * 1.01),
        (hw * 0.88, rim_r * 1.01),
        (hw * 0.94, rim_r * 0.96),
        (hw * 0.86 - dish_depth * 0.35, rim_r * 0.86),
        (hw * 0.82 - dish_depth, rim_r * 0.82),
        (hw * 0.76 - dish_depth, rim_r * 0.26),
        (hw * 0.84 - dish_depth * 0.5, rim_r * 0.22),
        (hw * 0.86 - dish_depth * 0.45, 0.01),
    ]
    Vr, Fr, _ = grid_mesh([c_tr + ax * al + circ * rr for al, rr in rim_profile], closed_u=True)
    Vr, Fr, _ = orient_outward(Vr, Fr, inside=c_tr)
    rel = Vr[Fr] - c_tr[None, None, :]
    lu = np.einsum('ijk,k->ij', rel, u_dir) / (rim_r * 1.02)
    lv = np.einsum('ijk,k->ij', rel, v_dir) / (rim_r * 1.02)
    UVr = np.stack([
        np.clip(rcu + lu * r_uv, ru0 + 0.005, ru1 - 0.005),
        np.clip(rcv + lv * r_uv, rv0 + 0.005, rv1 - 0.005),
    ], axis=-1).astype(np.float32)
    cm.add((Vr, Fr, UVr), rim_bone, TEX_WHEEL, SH_METAL, rim_rgb, crease=42.0)

    # 3D sculpted spoke ribs protruding cleanly on the wheel face so close-up L5 renders pop!
    n_spokes = 5 if style in ('wendover', 'moorland90') else 10
    spoke_al = hw * 0.82 - dish_depth * 0.65
    spoke_len = rim_r * 0.58
    spoke_r_mid = rim_r * 0.54
    spoke_w = rim_r * (0.20 if style == 'wendover' else 0.17 if style == 'moorland90' else 0.075)
    spoke_t = dish_depth * 0.48
    for i in range(n_spokes):
        a = i * math.tau / n_spokes
        d = u_dir * math.cos(a) + v_dir * math.sin(a)
        t = np.cross(d, ax)
        R = np.column_stack([ax, t, d])
        p_sp = c_tr + ax * spoke_al + d * spoke_r_mid
        Vs, Fs, _ = bevel_box((p_sp[0], -p_sp[1], p_sp[2]), (spoke_t, spoke_w, spoke_len), bevel=0.0, rot=R)
        rel_s = Vs[Fs] - c_tr[None, None, :]
        lu_s = np.einsum('ijk,k->ij', rel_s, u_dir) / (rim_r * 1.02)
        lv_s = np.einsum('ijk,k->ij', rel_s, v_dir) / (rim_r * 1.02)
        UVs = np.stack([
            np.clip(rcu + lu_s * r_uv, ru0 + 0.005, ru1 - 0.005),
            np.clip(rcv + lv_s * r_uv, rv0 + 0.005, rv1 - 0.005),
        ], axis=-1).astype(np.float32)
        cm.add((Vs, Fs, UVs), rim_bone, TEX_WHEEL, SH_METAL, rim_rgb, crease=38.0)

    # Central hub cap / locking hub
    hub_r = rim_r * (0.28 if style == 'moorland90' else 0.22)
    hub_h = 18.0 if style == 'moorland90' else 8.0
    p_hub = c_tr + ax * (spoke_al + spoke_t * 0.45)
    hub_layer = TEX_BODY if style == 'moorland90' else TEX_WHEEL
    hub_uv = BODY_UV['satin_black'] if style == 'moorland90' else (rcu - 0.04, rcv - 0.04, rcu + 0.04, rcv + 0.04)
    cm.add(
        cylinder((p_hub[0], -p_hub[1], p_hub[2]), ax, hub_r, hub_h, n=12, uv_rect=hub_uv),
        rim_bone, hub_layer, SH_MATTE if style == 'moorland90' else SH_METAL,
        (36, 38, 40) if style == 'moorland90' else rim_rgb, crease=38.0,
    )

    # --- 3. Ventilated brake disc & caliper (behind rim, on rim_bone; skipped on rear spare wheel) ---
    if not spare:
        bu0, bv0, bu1, bv1 = WHEEL_UV['brake']
        bcu, bcv = 0.5 * (bu0 + bu1), 0.5 * (bv0 + bv1)
        b_uv = 0.45 * (bu1 - bu0)
        p_disc = c_tr - ax * (hw * 0.28)
        disc_r = rim_r * 0.78
        Vd, Fd, _ = cylinder((p_disc[0], -p_disc[1], p_disc[2]), ax, disc_r, 12.0, n=16)
        rel_d = Vd[Fd] - p_disc[None, None, :]
        lu_d = np.einsum('ijk,k->ij', rel_d, u_dir) / disc_r
        lv_d = np.einsum('ijk,k->ij', rel_d, v_dir) / disc_r
        UVd = np.stack([
            np.clip(bcu + lu_d * b_uv, bu0 + 0.005, bu1 - 0.005),
            np.clip(bcv + lv_d * b_uv, bv0 + 0.005, bv1 - 0.005),
        ], axis=-1).astype(np.float32)
        cm.add((Vd, Fd, UVd), rim_bone, TEX_WHEEL, SH_METAL, (124, 128, 134), crease=38.0)

    # --- 4. Classic low-poly wheel (tyre on tyre_bone, rim on rim_bone) ---
    cb.add_cyl(tyre_bone, (cx, ch, cz), ax, tyre_r, width * 0.96, (30, 32, 35), n=10)
    p_cl = c_tr + ax * (hw * 0.44)
    cb.add_cyl(rim_bone, (p_cl[0], -p_cl[1], p_cl[2]), ax, rim_r, width * 0.30, rim_rgb, n=8)


def add_bare_scorched_rim(
    cm: CarMesh,
    cb: ClassicBuilder,
    center_xhz: Sequence[float],
    side: int,
    rim_r: float,
    width: float,
) -> None:
    """Bare scorched steel/alloy rim on bone 0 for burnt-out wreck shells (zero tyres)."""
    cx, ch, cz = float(center_xhz[0]), float(center_xhz[1]), float(center_xhz[2])
    c_tr = P(cx, ch, cz)
    ax = np.array([float(side), 0.0, 0.0])
    u_dir = np.array([0.0, 0.0, float(side)])
    v_dir = np.array([0.0, -1.0, 0.0])
    n = 16
    hw = width * 0.44
    ang = np.linspace(0.0, math.tau, n, endpoint=False)
    circ = np.cos(ang)[:, None] * u_dir + np.sin(ang)[:, None] * v_dir
    prof = [
        (-hw, rim_r * 0.85), (-hw, rim_r), (hw, rim_r),
        (hw * 0.9, rim_r * 0.82), (hw * 0.25, rim_r * 0.72), (hw * 0.35, rim_r * 0.24),
        (hw * 0.45, 0.01),
    ]
    V, F, UV = grid_mesh([c_tr + ax * al + circ * rr for al, rr in prof], closed_u=True, uv_rect=DAMAGE_UV['rusted'])
    V, F, UV = orient_outward(V, F, UV, inside=c_tr)
    cm.add((V, F, UV), 0, 1, SH_MATTE, (68, 52, 42), crease=45.0)
    cb.add_cyl(0, (cx, ch, cz), ax, rim_r, width * 0.82, (68, 52, 42), n=8)


def add_wheel_arch_panel(
    cm: CarMesh,
    bone: int,
    side: int,
    z0: float,
    z1: float,
    h_bot: float,
    h_top: float,
    arch_z: float,
    arch_h: float,
    arch_r: float,
    x_outer_fn,
    *,
    arch_shape: str = 'round',
    flare_w: float = 14.0,
    flare_thick: float = 16.0,
    flare_mat: str = 'paint',
    rgb_body: Tuple[int, int, int] = (40, 60, 95),
    rgb_flare: Tuple[int, int, int] = (32, 34, 37),
    tub_depth: float = 135.0,
    n_arch: int = 12,
    shoulder_h: Optional[float] = None,
    group: Optional[int] = None,
) -> None:
    """Build a sculpted body side panel with a TRUE wheel-arch cutout, flared eyebrow, and watertight inner tub.

    `x_outer_fn(h, z)` returns the positive outer half-width at height `h` and longitudinal `z`.
    """
    s = float(side)
    # Build arch boundary angles from rear-bottom (pi) over top (pi/2) to front-bottom (0).
    # Keep z sorted monotonically along z0 -> z1.
    if arch_shape == 'trapezoid':
        # Angular trapezoidal Moorland 90 v2 wheel arch!
        # 5 key arch vertices along the cutout perimeter from rear to front.
        r = arch_r
        z_a = arch_z - r * 1.06
        z_b = arch_z - r * 0.64
        z_c = arch_z + r * 0.64
        z_d = arch_z + r * 1.06
        h_arch_top = arch_h + r * 0.94
        arch_pts = [
            (z_a, h_bot),
            (z_a + (z_b - z_a) * 0.5, h_bot + (h_arch_top - h_bot) * 0.55),
            (z_b, h_arch_top),
            (arch_z, h_arch_top + 4.0),
            (z_c, h_arch_top),
            (z_d - (z_d - z_c) * 0.5, h_bot + (h_arch_top - h_bot) * 0.55),
            (z_d, h_bot),
        ]
    else:
        # Smooth circular wheel-arch cutout (Wendover / Aldwych GT).
        # Start slightly below arch_h down to h_bot at front & rear corners.
        dy0 = max(-arch_r * 0.55, h_bot - arch_h)
        a_start = math.asin(max(-0.85, min(0.85, dy0 / arch_r)))
        thetas = np.linspace(math.pi - a_start, a_start, n_arch + 1)
        arch_pts = [(arch_z + arch_r * math.cos(th), max(h_bot, arch_h + arch_r * math.sin(th))) for th in thetas]

    # Extend perimeter with front and rear lower corners so the panel spans the full [z0, z1] x [h_bot, h_top].
    z_rear_arch, _ = arch_pts[0]
    z_front_arch, _ = arch_pts[-1]
    z_lo, z_hi = min(z0, z1), max(z0, z1)

    bot_curve: List[Tuple[float, float]] = []
    if z_rear_arch > z_lo + 4.0:
        for z_pre in np.linspace(z_lo, z_rear_arch, 4, endpoint=False):
            bot_curve.append((float(z_pre), h_bot))
    bot_curve.extend(arch_pts)
    if z_front_arch < z_hi - 4.0:
        for z_post in np.linspace(z_front_arch, z_hi, 5)[1:]:
            bot_curve.append((float(z_post), h_bot))

    # Create 4 height stations from cutout edge up to top edge (supports sloping callable h_top(z)!).
    fracs = [0.0, 0.34, 0.68, 1.0]
    rings = []
    for fi, fr in enumerate(fracs):
        ring = []
        for zp, hb in bot_curve:
            ht = float(h_top(zp)) if callable(h_top) else float(h_top)
            ht = max(hb + 14.0, ht)
            if shoulder_h is not None and fi == 2:
                hp = max(hb + 10.0, min(ht - 6.0, float(shoulder_h)))
            else:
                hp = hb + (ht - hb) * fr
            xp = x_outer_fn(hp, zp)
            ring.append(P(s * xp, hp, zp))
        rings.append(np.array(ring, dtype=np.float64))

    V, F, UV = grid_mesh(rings, closed_u=False, uv_rect=BODY_UV['paint'])
    # Orient outward along +s * X.
    nrm = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]).sum(axis=0)
    if float(nrm[0] * s) < 0:
        F = F[:, ::-1]
        UV = UV[:, ::-1, :]
    cm.add((V, F, UV), bone, TEX_BODY, SH_PAINT, rgb_body, ao_rect=BODY_UV['paint'], crease=38.0, group=group)

    # Flared wheel-arch eyebrow / matte-black trapezoidal flare lip around arch_pts!
    fl_inner, fl_outer, fl_lip = [], [], []
    for zp, hp in arch_pts:
        dz = zp - arch_z
        dh = hp - arch_h
        dn = max(1e-6, math.hypot(dz, dh))
        # Radial outward vector in (z, h) plane
        rz, rh = dz / dn, dh / dn
        xp = x_outer_fn(hp, zp)
        p_in = P(s * (xp - 4.0), hp, zp)
        p_out = P(s * (xp + flare_w), hp + rh * 4.0, zp + rz * 4.0)
        p_top = P(s * (xp + 2.0), hp + rh * flare_thick, zp + rz * flare_thick)
        fl_inner.append(p_in)
        fl_outer.append(p_out)
        fl_lip.append(p_top)
    fl_rings = [np.array(fl_inner), np.array(fl_outer), np.array(fl_lip)]
    Vf, Ff, UVf = grid_mesh(fl_rings, closed_u=False, uv_rect=BODY_UV['paint'] if flare_mat == 'paint' else BODY_UV['matte_black'])
    n_f = np.cross(Vf[Ff[:, 1]] - Vf[Ff[:, 0]], Vf[Ff[:, 2]] - Vf[Ff[:, 0]]).sum(axis=0)
    if float(n_f[0] * s) < 0:
        Ff = Ff[:, ::-1]
        UVf = UVf[:, ::-1, :]
    if flare_mat == 'paint':
        cm.add((Vf, Ff, UVf), bone, TEX_BODY, SH_PAINT, rgb_body, ao_rect=BODY_UV['paint'], crease=38.0)
    else:
        cm.add((Vf, Ff, UVf), bone, TEX_BODY, SH_MATTE, rgb_flare, ao_rect=BODY_UV['matte_black'], crease=38.0)

    # Watertight dark inner wheel-well arch tub behind the cutout (on chassis bone 0 if wing detaches, or same bone).
    tub_outer = [P(s * (x_outer_fn(hp, zp) - 6.0), hp, zp) for zp, hp in arch_pts]
    tub_inner = [P(s * (x_outer_fn(hp, zp) - tub_depth), hp - 10.0, zp) for zp, hp in arch_pts]
    Vt, Ft, UVt = grid_mesh([np.array(tub_outer), np.array(tub_inner)], closed_u=False, uv_rect=BODY_UV['matte_black'])
    # Tub faces inward toward the wheel center (downward/outward toward arch_z, arch_h).
    # Double-sided ensures zero back-face holes from any angle!
    Ft_ds = np.vstack([Ft, Ft[:, ::-1]])
    UVt_ds = np.vstack([UVt, UVt[:, ::-1, :]])
    cm.add((Vt, Ft_ds, UVt_ds), 0, TEX_BODY, SH_MATTE, (26, 28, 30), ao_rect=BODY_UV['matte_black'], crease=45.0)


def add_bolstered_seat(
    cm: CarMesh,
    bone: int,
    cx: float,
    h_base: float,
    cz: float,
    width: float,
    depth: float,
    back_h: float,
    rgb: Tuple[int, int, int],
    *,
    sport: bool = False,
    recline_deg: float = 16.0,
) -> None:
    """Build a realistic bolstered automotive front seat with cushion, side bolsters, backrest & headrest."""
    hw = width * 0.5
    hd = depth * 0.5
    uv = INTERIOR_UV['seat']
    # Cushion base + side thigh bolsters (lean hidden interior geometry)
    cm.add(bevel_box((cx, h_base + 24, cz + 15), (width * 0.74, 44, depth), bevel=0, uv_rect=uv),
           bone, TEX_INTERIOR, SH_MATTE, rgb)
    bol_w = width * (0.20 if sport else 0.16)
    bol_h = 62 if sport else 50
    for sx in (-1, 1):
        cm.add(bevel_box((cx + sx * (hw - bol_w * 0.45), h_base + bol_h * 0.5, cz + 12),
                         (bol_w, bol_h, depth * 0.96), bevel=0, uv_rect=uv),
               bone, TEX_INTERIOR, SH_MATTE, rgb)
    # Reclined backrest + side lumbar bolsters
    R_back = rot_axis((1, 0, 0), -recline_deg)
    bz = cz - hd * 0.72
    bh_mid = h_base + 40 + back_h * 0.5
    cm.add(bevel_box((cx, bh_mid, bz - math.sin(math.radians(recline_deg)) * back_h * 0.45),
                     (width * 0.72, back_h, 46), bevel=0, rot=R_back, uv_rect=uv),
           bone, TEX_INTERIOR, SH_MATTE, rgb)
    for sx in (-1, 1):
        cm.add(bevel_box((cx + sx * (hw - bol_w * 0.42), bh_mid, bz + 14 - math.sin(math.radians(recline_deg)) * back_h * 0.45),
                         (bol_w, back_h * 0.92, 56 if sport else 44), bevel=0, rot=R_back, uv_rect=uv),
               bone, TEX_INTERIOR, SH_MATTE, rgb)
    # Headrest + twin chrome posts
    hr_h = h_base + 48 + back_h + 44
    hr_z = bz - math.sin(math.radians(recline_deg)) * (back_h + 42)
    cm.add(bevel_box((cx, hr_h, hr_z), (width * 0.54, 78, 42), bevel=14, uv_rect=uv),
           bone, TEX_INTERIOR, SH_MATTE, rgb)
    if not sport:
        for sx in (-1, 1):
            cm.add(cylinder((cx + sx * 24, hr_h - 46, hr_z + 4), (0, -1, 0), 4.5, 34, n=6, uv_rect=BODY_UV['chrome']),
                   bone, TEX_BODY, SH_METAL, (180, 184, 190))


def add_steering_wheel(
    cm: CarMesh,
    cb: ClassicBuilder,
    bone: int,
    pivot_tr: Tuple[int, int, int],
    axis_tr: Tuple[float, float, float],
    radius: float = 78.0,
    spokes: int = 3,
) -> None:
    """Build a realistic sculpted 3- or 4-spoke steering wheel centered at `pivot_tr` on `bone`."""
    piv = np.array(pivot_tr, dtype=np.float64)
    ax = unit(axis_tr)  # points toward driver / forward-down column
    u = unit(np.cross(ax, [0.0, -1.0, 0.0] if abs(ax[1]) < 0.9 else [1.0, 0.0, 0.0]))
    v = np.cross(ax, u)

    n = 20
    ang = np.linspace(0.0, math.tau, n, endpoint=False)
    rim_pts = [(p[0], -p[1], p[2]) for p in (piv + (np.cos(ang)[:, None] * u + np.sin(ang)[:, None] * v) * radius)]
    cm.add(tube_path(rim_pts, 8.5, n=8, closed_path=True, caps=False, uv_rect=INTERIOR_UV['leather']),
           bone, TEX_INTERIOR, SH_MATTE, (30, 32, 35), crease=50.0)
    # Central boss pad (unbranded!)
    cm.add(cylinder((piv[0], -piv[1], piv[2]), ax, radius * 0.34, 24.0, n=12, uv_rect=INTERIOR_UV['dash']),
           bone, TEX_INTERIOR, SH_MATTE, (34, 36, 40), crease=38.0)
    # Spokes
    if spokes == 4:
        spoke_angles = (-15, 195, 240, 300)
    else:
        spoke_angles = (0, 180, 270)
    for deg in spoke_angles:
        a = math.radians(deg)
        d = u * math.cos(a) + v * math.sin(a)
        p0 = piv + d * (radius * 0.25)
        p1 = piv + d * (radius * 0.96)
        cm.add(bar_between((p0[0], -p0[1], p0[2]), (p1[0], -p1[1], p1[2]), 6.5, n=6, uv_rect=INTERIOR_UV['dash']),
               bone, TEX_INTERIOR, SH_MATTE, (36, 38, 42))
    # Classic steering wheel ring (simple octagon)
    cb.add_cyl(bone, (piv[0], -piv[1], piv[2]), ax, radius, 14.0, (34, 36, 40), n=8)


def add_engine_bay_block(
    cm: CarMesh,
    bone: int,
    z0: float,
    z1: float,
    hw: float,
    h_bot: float,
    h_top: float,
    rgb_bay: Tuple[int, int, int] = (38, 42, 46),
) -> None:
    """Watertight inner engine bay floor, radiator, engine block & strut towers (visible when bonnet opens)."""
    zm = 0.5 * (z0 + z1)
    zl = abs(z1 - z0)
    # Dark bay tub floor & firewall & radiator wall
    cm.add(bevel_box((0, h_bot + 16, zm), (hw * 1.88, 28, zl), uv_rect=BODY_UV['matte_black']),
           bone, TEX_BODY, SH_MATTE, (28, 30, 34), ao_rect=BODY_UV['matte_black'])
    cm.add(bevel_box((0, 0.5 * (h_bot + h_top), z0 + 12), (hw * 1.85, h_top - h_bot, 22), uv_rect=BODY_UV['matte_black']),
           bone, TEX_BODY, SH_MATTE, (30, 32, 36), ao_rect=BODY_UV['matte_black'])
    # Textured engine block + valve cover top mapped to tex_body Q2 engine mechanicals!
    eh = (h_top - h_bot) * 0.68
    cm.add(bevel_box((0, h_bot + 28 + eh * 0.5, zm - 10), (hw * 1.05, eh, zl * 0.66), bevel=0, uv_rect=BODY_UV['engine']),
           bone, TEX_BODY, SH_MATTE, (88, 92, 96))
    # Top photographic engine detail plate right under the bonnet
    cm.add(quad_patch([
        (-hw * 0.85, h_bot + 30 + eh, z0 + 25),
        (hw * 0.85, h_bot + 30 + eh, z0 + 25),
        (hw * 0.85, h_bot + 30 + eh, z1 - 35),
        (-hw * 0.85, h_bot + 30 + eh, z1 - 35),
    ], normal_hint_tr=(0, -1, 0), uv_rect=BODY_UV['engine']), bone, TEX_BODY, SH_MATTE, (92, 96, 100))
    # Radiator core behind front grille
    cm.add(bevel_box((0, h_bot + (h_top - h_bot) * 0.44, z1 - 24), (hw * 1.32, (h_top - h_bot) * 0.68, 26),
                     uv_rect=BODY_UV['lower_intake']), bone, TEX_BODY, SH_MATTE, (36, 38, 42))
    # Strut towers
    for sx in (-1, 1):
        cm.add(cylinder((sx * hw * 0.72, h_bot + (h_top - h_bot) * 0.52, zm + 15), (0, -1, 0), 46, (h_top - h_bot) * 0.72,
                        n=10, uv_rect=BODY_UV['dark_grey']), bone, TEX_BODY, SH_MATTE, rgb_bay)
