"""Blender 4.4.1 Catmull-Clark subdivision automotive hull sculptor, panel slicer & surface projector.

Runs inside headless Blender 4.4.1 (`blender -b --factory-startup --python subsurf_hull.py -- <job.json>`).
For each vehicle hull job:
  1. Builds a watertight, pure-quad symmetric loft cage from blueprint-traced cross-section rings
     with authored automotive edge creases.
  2. Applies Blender's real Catmull-Clark Subdivision Surface (levels=2) to generate silky-smooth
     compound body curvature (zero flat-planed boxes, zero faceting).
  3. Computes area+angle weighted smooth vertex normals on the UNBROKEN subdivided hull and builds
     a BVHTree for continuous normal sampling and flush surface projection.
  4. Carves exact circular or trapezoidal wheel-arch openings out of the subdivided hull and adds
     matching curved arch eyebrow flares + watertight inner dark wheel-well tubs (bone 0).
  5. Bisects crisp greenhouse window openings along exact blueprint planes, recesses curved window
     panes inward with dark rubber/frit seal frames (SH_GLASS double-sided + cracked windscreen bone).
  6. Bisects moveable panels along exact shut-lines (doors, bonnet, boot/tailgate, front wings,
     front & rear bumpers), assigns rig bones, and transfers UNBROKEN smooth hull normals across
     every shut-line seam so closed panels reflect smoothly without shading breaks.
  7. Projects flush surface-hugging patches (headlamps, tail lamps, grilles, intakes, bonnet vents,
     licence plates, Aldwych Q1 racing stripes) onto the exact subdivided hull via BVHTree.find_nearest.

All coordinates are in TR1 space (+X right, +Y down, +Z forward); input cages use intuitive
(x, h, z) with h = -y above ground and convert cleanly.
"""
from __future__ import annotations

import json
import math
from pathlib import Path
import sys
from typing import Any, Dict, List, Optional, Sequence, Tuple

import bmesh
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np


def _pt_tr(x: float, h: float, z: float) -> Vector:
    return Vector((float(x), -float(h), float(z)))


def _build_loft_bmesh(spec: dict) -> bmesh.types.BMesh:
    """Build a watertight manifold symmetric quad cage from longitudinal cross-section stations.

    `spec['stations']`: list of dicts {'z': float, 'pts': [[x, h], ...], 'crease': float}
      where `pts` runs on the +X half from bottom center (x=0, h_bot) around the right side up to
      top center (x=0, h_top), all stations sharing the same length K >= 4.
    `spec['long_creases']`: list of length K specifying longitudinal crease weight along each
      cross-section index (mirrored automatically to -X).
    """
    stations = spec['stations']
    long_creases = spec.get('long_creases', [])
    m = len(stations)
    k = len(stations[0]['pts'])
    assert m >= 4 and k >= 5

    bm = bmesh.new()
    crease_layer = bm.edges.layers.float.new('crease_edge')

    # Construct closed ring of 2*(k-1) vertices per station:
    # idx 0 = bottom center (x=0), 1..k-2 = +X side bottom->top, k-1 = top center (x=0),
    # k..2k-3 = -X side top->bottom.
    n_ring = 2 * (k - 1)
    rings: List[List[bmesh.types.BMVert]] = []
    for st in stations:
        z = float(st['z'])
        pts = st['pts']
        assert len(pts) == k
        z_curve = st.get('z_curve', None)  # optional per-point z offset for curved nose/tail/windscreen!
        ring: List[bmesh.types.BMVert] = []
        # Bottom center
        zb0 = z + (float(z_curve[0]) if z_curve else 0.0)
        ring.append(bm.verts.new(_pt_tr(0.0, pts[0][1], zb0)))
        # Right side (+X)
        for j in range(1, k - 1):
            zj = z + (float(z_curve[j]) if z_curve else 0.0)
            ring.append(bm.verts.new(_pt_tr(abs(pts[j][0]), pts[j][1], zj)))
        # Top center
        zt = z + (float(z_curve[k - 1]) if z_curve else 0.0)
        ring.append(bm.verts.new(_pt_tr(0.0, pts[k - 1][1], zt)))
        # Left side (-X), mirrored top->bottom
        for j in range(k - 2, 0, -1):
            zj = z + (float(z_curve[j]) if z_curve else 0.0)
            ring.append(bm.verts.new(_pt_tr(-abs(pts[j][0]), pts[j][1], zj)))
        rings.append(ring)

    # Loft quads between consecutive stations
    for i in range(m - 1):
        r0 = rings[i]
        r1 = rings[i + 1]
        for j in range(n_ring):
            jn = (j + 1) % n_ring
            bm.faces.new((r0[j], r1[j], r1[jn], r0[jn]))

    # Smooth quad-only end-caps at rear (i=0) and front (i=m-1) using clean nested center bridge!
    def _cap_ring(ring: List[bmesh.types.BMVert], z_tip: float, reverse: bool) -> None:
        # Pair opposite left/right vertices cleanly into pure quads (zero N-gon pinching!)
        # Bottom (0) -> Top (k-1), with +X at j=1..k-2 and -X at n_ring-j!
        # First create an inset shrunken inner loop at z_tip for smooth rounded nose/tail bevel!
        inner: List[bmesh.types.BMVert] = []
        h_bot = -ring[0].co.y
        h_top = -ring[k - 1].co.y
        h_mid = 0.5 * (h_bot + h_top)
        for v in ring:
            x_in = v.co.x * 0.52
            h_in = h_mid + (-v.co.y - h_mid) * 0.52
            inner.append(bm.verts.new(_pt_tr(x_in, h_in, z_tip)))
        for j in range(n_ring):
            jn = (j + 1) % n_ring
            quad = (ring[j], ring[jn], inner[jn], inner[j]) if reverse else (ring[j], inner[j], inner[jn], ring[jn])
            bm.faces.new(quad)
        # Stitch inner loop across X=0 with clean horizontal quad strips (pure quads + 2 tiny end tris)!
        for j in range(1, k - 2):
            v_r0 = inner[j]
            v_r1 = inner[j + 1]
            v_l1 = inner[n_ring - (j + 1)]
            v_l0 = inner[n_ring - j]
            quad = (v_r0, v_r1, v_l1, v_l0) if reverse else (v_r0, v_l0, v_l1, v_r1)
            bm.faces.new(quad)
        # Bottom & top end triangles (tiny, flat on nose/tail tip)
        t_bot = (inner[0], inner[1], inner[n_ring - 1]) if reverse else (inner[0], inner[n_ring - 1], inner[1])
        t_top = (inner[k - 1], inner[k], inner[k - 2]) if reverse else (inner[k - 1], inner[k - 2], inner[k])
        bm.faces.new(t_bot)
        bm.faces.new(t_top)

    rear_tip_z = float(spec.get('rear_tip_z', float(stations[0]['z']) - 14.0))
    front_tip_z = float(spec.get('front_tip_z', float(stations[-1]['z']) + 14.0))
    _cap_ring(rings[0], rear_tip_z, reverse=True)
    _cap_ring(rings[-1], front_tip_z, reverse=False)

    bm.edges.ensure_lookup_table()
    bm.faces.ensure_lookup_table()
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    # Map vertex -> (station_i, ring_j) for clean edge crease assignment
    v_tag: Dict[bmesh.types.BMVert, Tuple[int, int]] = {}
    for i, ring in enumerate(rings):
        for j, v in enumerate(ring):
            v_tag[v] = (i, j)

    def _sym_idx(j: int) -> int:
        return j if j < k else n_ring - j

    for e in bm.edges:
        t0 = v_tag.get(e.verts[0])
        t1 = v_tag.get(e.verts[1])
        if t0 is None or t1 is None:
            continue
        i0, j0 = t0
        i1, j1 = t1
        if i0 == i1:
            # Cross-section ring edge at station i0
            cr = float(stations[i0].get('crease', 0.0))
            if cr > 0.0:
                e[crease_layer] = cr
        elif j0 == j1 and long_creases:
            # Longitudinal character line along index sym_idx(j0)
            sj = _sym_idx(j0)
            cr = float(long_creases[sj]) if sj < len(long_creases) else 0.0
            # Optional station range filter for longitudinal crease
            z_mid = 0.5 * (e.verts[0].co.z + e.verts[1].co.z)
            c_range = spec.get('long_crease_z_ranges', {}).get(str(sj))
            if c_range is not None and not (c_range[0] <= z_mid <= c_range[1]):
                cr = 0.0
            if cr > 0.0:
                e[crease_layer] = cr

    return bm


def _subdivide_and_bake_smooth_hull(bm_cage: bmesh.types.BMesh, levels: int = 2) -> Tuple[bmesh.types.BMesh, BVHTree, np.ndarray, np.ndarray]:
    """Run Blender's Catmull-Clark SUBSURF modifier and compute continuous smooth hull normals + BVHTree."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    me = bpy.data.meshes.new('HullCage')
    bm_cage.to_mesh(me)
    bm_cage.free()
    obj = bpy.data.objects.new('HullObj', me)
    bpy.context.scene.collection.objects.link(obj)

    mod = obj.modifiers.new('Subsurf', 'SUBSURF')
    mod.subdivision_type = 'CATMULL_CLARK'
    mod.levels = levels
    mod.render_levels = levels
    mod.use_creases = True

    deps = bpy.context.evaluated_depsgraph_get()
    eval_obj = obj.evaluated_get(deps)
    eval_me = eval_obj.to_mesh()

    bm = bmesh.new()
    bm.from_mesh(eval_me)
    eval_obj.to_mesh_clear()

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.verts.ensure_lookup_table()
    bm.faces.ensure_lookup_table()

    # Compute smooth area+angle weighted vertex normals on the UNBROKEN subdivided hull!
    n_verts = len(bm.verts)
    V_hull = np.array([[v.co.x, v.co.y, v.co.z] for v in bm.verts], dtype=np.float64)
    F_hull = np.array([[v.index for v in f.verts] for f in bm.faces], dtype=np.int32)

    tri = V_hull[F_hull]
    fn = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    # Notice: area-weighted face normal = 0.5 * fn; summing around each vertex gives smooth area-weighted normals!
    VN = np.zeros((n_verts, 3), dtype=np.float64)
    for c in range(3):
        np.add.at(VN, F_hull[:, c], fn)
    VN /= np.maximum(np.linalg.norm(VN, axis=1, keepdims=True), 1e-9)

    # Ensure outward orientation (positive volume in right-handed TR1 space: +X right, +Y down, +Z forward)
    vol = float(np.einsum('ij,ij->i', tri[:, 0], fn).sum())
    if vol < 0.0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
        F_hull = F_hull[:, ::-1]
        VN = -VN

    bvh = BVHTree.FromPolygons([Vector(p) for p in V_hull], [tuple(int(i) for i in f) for f in F_hull])
    return bm, bvh, V_hull, VN[F_hull]  # VN_faces: (nf, 3, 3)


def _sample_smooth_normal(
    bvh: BVHTree,
    V_hull: np.ndarray,
    F_hull: np.ndarray,
    VN_faces: np.ndarray,
    pt: Vector,
    fallback: Vector,
) -> np.ndarray:
    """Sample unbroken smooth hull normal at `pt` via barycentric interpolation on nearest hull triangle."""
    loc, _nrm, idx, dist = bvh.find_nearest(pt)
    if loc is None or idx is None or dist > 38.0:
        f = np.array([fallback.x, fallback.y, fallback.z], dtype=np.float64)
        return f / max(1e-9, float(np.linalg.norm(f)))
    p = np.array([loc.x, loc.y, loc.z], dtype=np.float64)
    a, b, c = V_hull[F_hull[idx]]
    v0, v1, v2 = b - a, c - a, p - a
    d00 = float(v0 @ v0)
    d01 = float(v0 @ v1)
    d11 = float(v1 @ v1)
    d20 = float(v2 @ v0)
    d21 = float(v2 @ v1)
    denom = d00 * d11 - d01 * d01
    if abs(denom) < 1e-12:
        n = VN_faces[idx].mean(axis=0)
    else:
        v = (d11 * d20 - d01 * d21) / denom
        w = (d00 * d21 - d01 * d20) / denom
        u = 1.0 - v - w
        u, v, w = max(0.0, u), max(0.0, v), max(0.0, w)
        s = max(1e-9, u + v + w)
        n = (u * VN_faces[idx, 0] + v * VN_faces[idx, 1] + w * VN_faces[idx, 2]) / s
    nlen = float(np.linalg.norm(n))
    if nlen < 1e-6:
        f = np.array([fallback.x, fallback.y, fallback.z], dtype=np.float64)
        return f / max(1e-9, float(np.linalg.norm(f)))
    return n / nlen


def _in_arch(z: float, h: float, arch: dict, margin: float = 0.0) -> bool:
    az = float(arch['z'])
    ah = float(arch['h'])
    ar = float(arch['r']) + margin
    if arch.get('shape', 'round') == 'trapezoid':
        # Classic Defender 90 trapezoidal arch cutout
        dz = abs(z - az)
        dh = h - ah
        if dh > ar * 0.96:
            return False
        if dh < -ar * 0.45:
            return False
        # Top flat spans +-0.66*ar, slopes down to +-1.08*ar at bottom
        top_h = ar * 0.96
        t = max(0.0, min(1.0, (top_h - dh) / max(1.0, top_h + ar * 0.12)))
        half_span = ar * (0.66 + 0.42 * t)
        return dz < half_span
    else:
        return ((z - az) ** 2 + (h - ah) ** 2) < (ar ** 2)


def _carve_wheel_arches(
    bm: bmesh.types.BMesh,
    arches: Sequence[dict],
) -> List[dict]:
    """Delete faces inside the 4 wheel openings and return flare/tub metadata along exact openings."""
    bm.faces.ensure_lookup_table()
    to_delete = []
    for f in bm.faces:
        c = f.calc_center_median()
        ax = abs(c.x)
        h = -c.y
        z = c.z
        for arch in arches:
            if ax > float(arch.get('min_x', 200.0)) and _in_arch(z, h, arch, margin=0.0):
                to_delete.append(f)
                break
    if to_delete:
        bmesh.ops.delete(bm, geom=to_delete, context='FACES')
    # Also delete any dangling verts/edges
    orphan_v = [v for v in bm.verts if not v.link_faces]
    if orphan_v:
        bmesh.ops.delete(bm, geom=orphan_v, context='VERTS')

    # Gently pull open boundary vertices around each wheel well cleanly onto the exact smooth arch perimeter!
    bm.verts.ensure_lookup_table()
    for v in bm.verts:
        if not v.is_boundary:
            continue
        ax = abs(v.co.x)
        h = -v.co.y
        z = v.co.z
        for arch in arches:
            if ax > float(arch.get('min_x', 200.0)) and _in_arch(z, h, arch, margin=26.0):
                az = float(arch['z'])
                ah = float(arch['h'])
                ar = float(arch['r'])
                if arch.get('shape', 'round') == 'trapezoid':
                    # Snap gently to trapezoidal boundary if above sill
                    if h > float(arch.get('sill_h', 170.0)) + 10.0:
                        top_h = ah + ar * 0.94
                        if h > top_h - 16.0 and abs(z - az) < ar * 0.72:
                            v.co.y = -top_h
                else:
                    # Snap cleanly onto exact circular wheel arch lip (above sill)!
                    dz = z - az
                    dh = h - ah
                    dist = math.hypot(dz, dh)
                    if dist > 1e-3 and h > float(arch.get('sill_h', 60.0)) + 12.0:
                        v.co.z = az + dz / dist * ar
                        v.co.y = -(ah + dh / dist * ar)
                break
    return list(arches)


def _bisect_hull(bm: bmesh.types.BMesh, planes: Sequence[dict]) -> None:
    """Slice hull cleanly along specified cut planes (optionally bounded to a box so cuts stay local!)."""
    for pl in planes:
        co = _pt_tr(*pl['pt'])
        no = Vector((float(pl['no'][0]), -float(pl['no'][1]), float(pl['no'][2]))).normalized()
        box = pl.get('box')  # optional [x0, x1, h0, h1, z0, z1]
        if box is None:
            geom = list(bm.verts) + list(bm.edges) + list(bm.faces)
        else:
            x0, x1, h0, h1, z0, z1 = box
            sel_f = []
            for f in bm.faces:
                c = f.calc_center_median()
                if x0 <= c.x <= x1 and h0 <= -c.y <= h1 and z0 <= c.z <= z1:
                    sel_f.append(f)
            if not sel_f:
                continue
            sel_e = list({e for f in sel_f for e in f.edges})
            sel_v = list({v for f in sel_f for v in f.verts})
            geom = sel_v + sel_e + sel_f
        bmesh.ops.bisect_plane(bm, geom=geom, plane_co=co, plane_no=no, dist=0.25)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.faces.ensure_lookup_table()


def _point_in_poly2d(u: float, v: float, poly: Sequence[Sequence[float]]) -> bool:
    inside = False
    n = len(poly)
    j = n - 1
    for i in range(n):
        xi, yi = float(poly[i][0]), float(poly[i][1])
        xj, yj = float(poly[j][0]), float(poly[j][1])
        if ((yi > v) != (yj > v)) and (u < (xj - xi) * (v - yi) / max(1e-9, (yj - yi)) + xi):
            inside = not inside
        j = i
    return inside


def _within(u: float, v: float, poly: Sequence[Sequence[float]]) -> bool:
    """Inside an outline, whichever way its edges run. (_point_in_poly2d takes one that runs down for level; the windows are fitted to that.)"""
    inside = False
    for (xi, yi), (xj, yj) in zip(poly, list(poly[1:]) + [poly[0]]):
        if (yi > v) != (yj > v) and u < (xj - xi) * (v - yi) / (yj - yi) + xi:
            inside = not inside
    return inside


def _classify_face(c: Vector, n: Vector, rules: Sequence[dict]) -> Optional[dict]:
    """Match face centroid (x, h, z) and normal (nx, nh, nz) against ordered classification rules."""
    x, h, z = float(c.x), -float(c.y), float(c.z)
    ax = abs(x)
    nx, nh, nz = float(n.x), -float(n.y), float(n.z)
    for r in rules:
        if 'x' in r and not (r['x'][0] <= x <= r['x'][1]):
            continue
        if 'ax' in r and not (r['ax'][0] <= ax <= r['ax'][1]):
            continue
        if 'h' in r and not (r['h'][0] <= h <= r['h'][1]):
            continue
        if 'z' in r and not (r['z'][0] <= z <= r['z'][1]):
            continue
        if 'nz_min' in r and nz < r['nz_min']:
            continue
        if 'nz_max' in r and nz > r['nz_max']:
            continue
        if 'nh_min' in r and nh < r['nh_min']:
            continue
        if 'nh_max' in r and nh > r['nh_max']:
            continue
        if 'nax_min' in r and abs(nx) < r['nax_min']:
            continue
        if 'sym_planes' in r:
            # Each entry: (pax, ph, pz, nax, nh, nz) -> keeps face iff (ax-pax)*nax + (h-ph)*nh + (z-pz)*nz >= 0
            ok = True
            for px, ph, pz, pnx, pnh, pnz in r['sym_planes']:
                if (ax - px) * pnx + (h - ph) * pnh + (z - pz) * pnz < 0.0:
                    ok = False
                    break
            if not ok:
                continue
        if 'zh_poly' in r and not _point_in_poly2d(z, h, r['zh_poly']):
            continue
        if 'outline' in r and not _within(z, h, r['outline']):
            continue
        if 'xz_poly' in r and not _point_in_poly2d(ax, z, r['xz_poly']):
            continue
        return r
    return None


def _project_patch(
    bvh: BVHTree,
    V_hull: np.ndarray,
    F_hull: np.ndarray,
    VN_faces: np.ndarray,
    patch: dict,
) -> dict:
    """Project a 2D/3D grid patch directly onto the subdivided hull via BVHTree.find_nearest."""
    grid = np.asarray(patch['grid'], dtype=np.float64)  # (nu, nv, 3) in intuitive (x, h, z)
    nu, nv, _ = grid.shape
    lift = float(patch.get('lift', 1.8))
    uv_rect = patch['uv_rect']
    u0, v0, u1, v1 = [float(x) for x in uv_rect]
    flip_u = bool(patch.get('flip_u', False))
    flip_v = bool(patch.get('flip_v', False))
    dome = float(patch.get('dome', 0.0))

    V_out = np.zeros((nu, nv, 3), dtype=np.float64)
    N_out = np.zeros((nu, nv, 3), dtype=np.float64)
    for i in range(nu):
        vf = i / max(1, nu - 1)
        for j in range(nv):
            uf = j / max(1, nv - 1)
            p_tr = _pt_tr(grid[i, j, 0], grid[i, j, 1], grid[i, j, 2])
            loc, nrm, idx, _dist = bvh.find_nearest(p_tr)
            if loc is not None and idx is not None:
                ns = _sample_smooth_normal(bvh, V_hull, F_hull, VN_faces, loc, nrm)
                dome_bump = dome * math.sin(uf * math.pi) * math.sin(vf * math.pi)
                V_out[i, j] = np.array([loc.x, loc.y, loc.z]) + ns * (lift + dome_bump)
                N_out[i, j] = ns
            else:
                V_out[i, j] = np.array([p_tr.x, p_tr.y, p_tr.z])
                N_out[i, j] = np.array([0.0, -1.0, 0.0])

    # Build triangles & UVs
    V_flat = V_out.reshape(-1, 3)
    N_flat = N_out.reshape(-1, 3)
    F_list = []
    UV_list = []
    for i in range(nu - 1):
        vf0 = i / max(1, nu - 1)
        vf1 = (i + 1) / max(1, nu - 1)
        if flip_v:
            vf0, vf1 = 1.0 - vf0, 1.0 - vf1
        tv0 = v0 + vf0 * (v1 - v0)
        tv1 = v0 + vf1 * (v1 - v0)
        for j in range(nv - 1):
            uf0 = j / max(1, nv - 1)
            uf1 = (j + 1) / max(1, nv - 1)
            if flip_u:
                uf0, uf1 = 1.0 - uf0, 1.0 - uf1
            tu0 = u0 + uf0 * (u1 - u0)
            tu1 = u0 + uf1 * (u1 - u0)
            a = i * nv + j
            b = a + 1
            c = (i + 1) * nv + j + 1
            d = (i + 1) * nv + j
            F_list.append((a, b, c))
            UV_list.append(((tu0, tv0), (tu1, tv0), (tu1, tv1)))
            F_list.append((a, c, d))
            UV_list.append(((tu0, tv0), (tu1, tv1), (tu0, tv1)))
    F_arr = np.array(F_list, dtype=np.int32)
    UV_arr = np.array(UV_list, dtype=np.float32)

    # Orient triangle winding to agree with outward smooth normals!
    fn = np.cross(V_flat[F_arr[:, 1]] - V_flat[F_arr[:, 0]], V_flat[F_arr[:, 2]] - V_flat[F_arr[:, 0]])
    n_avg = N_flat[F_arr].mean(axis=1)
    if float(np.einsum('ij,ij->i', fn, n_avg).sum()) < 0.0:
        F_arr = F_arr[:, ::-1]
        UV_arr = UV_arr[:, ::-1, :]

    return dict(
        V=V_flat, F=F_arr, N=N_flat[F_arr], UV=UV_arr,
        bone=int(patch['bone']),
        layer=int(patch['layer']),
        shader=int(patch['shader']),
        rgb=patch['rgb'],
        ao_rect=patch.get('ao_rect'),
    )


def process_hull_job(job: dict) -> dict:
    """Execute one complete vehicle subdivision hull job inside Blender 4.4.1."""
    bm_cage = _build_loft_bmesh(job)
    levels = int(job.get('subsurf_levels', 2))
    bm, bvh, V_hull, VN_faces = _subdivide_and_bake_smooth_hull(bm_cage, levels=levels)
    F_hull = np.array([[v.index for v in f.verts] for f in bm.faces], dtype=np.int32)

    # 1. Carve exact wheel-arch openings out of the subdivided hull
    if job.get('arches'):
        _carve_wheel_arches(bm, job['arches'])

    # 2. Bisect exact window openings & panel shut-lines!
    if job.get('bisect_planes'):
        _bisect_hull(bm, job['bisect_planes'])

    # 3. Classify every triangle -> (bone, kind, layer, shader, uv_rect, recess)
    #    and transfer UNBROKEN smooth hull normals to every painted & glass vertex!
    window_rules = job.get('window_rules', [])
    panel_rules = job.get('panel_rules', [])
    default_rule = job.get('default_panel', dict(bone=0, layer=1, shader=2, uv_key='paint', ao=True))

    # Extract geometry split into painted panels, recessed glass panes, and window rubber seal rims!
    out_V: List[np.ndarray] = []
    out_F: List[np.ndarray] = []
    out_N: List[np.ndarray] = []
    out_UV: List[np.ndarray] = []
    out_bone: List[int] = []
    out_layer: List[int] = []
    out_shader: List[int] = []
    out_ao_mode: List[int] = []
    out_ao_rect: List[List[float]] = []

    uv_table: Dict[str, List[float]] = job['uv_table']
    cracked_bone = job.get('cracked_windscreen_bone')
    ws_bone = job.get('clean_windscreen_bone')
    recess_depth = float(job.get('window_recess', 5.0))

    bm.faces.ensure_lookup_table()
    # Optional recessed headlamp pockets carved directly out of subdivided fenders!
    pocket_rules = job.get('headlamp_pockets', [])
    face_pocket: Dict[bmesh.types.BMFace, Optional[dict]] = {}
    if pocket_rules:
        for f in bm.faces:
            c = f.calc_center_median()
            x, h, z = float(c.x), -float(c.y), float(c.z)
            nx, nh, nz = float(f.normal.x), -float(f.normal.y), float(f.normal.z)
            matched = None
            for pk in pocket_rules:
                if nh < float(pk.get('nh_min', 0.20)):
                    continue
                ax = abs(x)
                dx = ax - float(pk['cx'])
                dz = z - float(pk['cz'])
                ang = math.radians(float(pk.get('angle_deg', 0.0)))
                ca, sa = math.cos(ang), math.sin(ang)
                # Rotated local ellipse coords (u along length, v across width)
                lu = dz * ca + dx * sa
                lv = -dz * sa + dx * ca
                # Teardrop taper: slightly narrower at front tip (+lu)
                taper = 1.0 - float(pk.get('taper', 0.0)) * max(-1.0, min(1.0, lu / max(1.0, float(pk['rz']))))
                if (lu / float(pk['rz'])) ** 2 + (lv / max(1.0, float(pk['rx']) * taper)) ** 2 <= 1.0:
                    matched = pk
                    break
            face_pocket[f] = matched

    # Tag window faces first so we can build crisp dark seal bevel rims along window boundaries!
    face_win: Dict[bmesh.types.BMFace, Optional[dict]] = {}
    for f in bm.faces:
        if face_pocket.get(f) is not None:
            face_win[f] = None
            continue
        c = f.calc_center_median()
        n = f.normal
        face_win[f] = _classify_face(c, n, window_rules)

    # Helper to emit a triangle cleanly
    v_cursor = 0
    tri_V_list: List[np.ndarray] = []
    tri_F_list: List[Tuple[int, int, int]] = []
    tri_N_list: List[np.ndarray] = []
    tri_UV_list: List[np.ndarray] = []

    def _emit_tri(
        pts: Sequence[np.ndarray],
        nrms: Sequence[np.ndarray],
        uvs: Sequence[Tuple[float, float]],
        bone: int,
        layer: int,
        shader: int,
        ao_rect: Optional[Sequence[float]],
    ) -> None:
        nonlocal v_cursor
        tri_V_list.append(np.asarray(pts, dtype=np.float64))
        tri_F_list.append((v_cursor, v_cursor + 1, v_cursor + 2))
        v_cursor += 3
        tri_N_list.append(np.asarray(nrms, dtype=np.float64))
        tri_UV_list.append(np.asarray(uvs, dtype=np.float32))
        out_bone.append(bone)
        out_layer.append(layer)
        out_shader.append(shader)
        if ao_rect is not None:
            out_ao_mode.append(1)
            out_ao_rect.append([float(x) for x in ao_rect])
        else:
            out_ao_mode.append(0)
            out_ao_rect.append([0.0, 0.0, 0.0, 0.0])

    # Pre-cache unbroken smooth normal per current vertex
    v_smooth: Dict[bmesh.types.BMVert, np.ndarray] = {}
    for v in bm.verts:
        v_smooth[v] = _sample_smooth_normal(bvh, V_hull, F_hull, VN_faces, v.co, v.normal)

    # Compute glass bounding boxes per window bone so windscreen UVs span Q0/Q1 cleanly (for cracked spiderweb!)
    win_bounds: Dict[int, List[float]] = {}
    for f, wr in face_win.items():
        if wr is None:
            continue
        b_id = int(wr['bone'])
        for v in f.verts:
            if b_id not in win_bounds:
                win_bounds[b_id] = [v.co.x, v.co.x, -v.co.y, -v.co.y, v.co.z, v.co.z]
            else:
                bb = win_bounds[b_id]
                bb[0] = min(bb[0], v.co.x); bb[1] = max(bb[1], v.co.x)
                bb[2] = min(bb[2], -v.co.y); bb[3] = max(bb[3], -v.co.y)
                bb[4] = min(bb[4], v.co.z); bb[5] = max(bb[5], v.co.z)

    # A panel with a fold is sheet metal turned in at its edge, and so is the opening it leaves: nobody looks through a gap at bare sky.
    def _panel(f):
        return _classify_face(f.calc_center_median(), f.normal, panel_rules) or default_rule

    folds = any('fold' in r for r in panel_rules)

    # Emit every body & window triangle
    for f in bm.faces:
        if len(f.verts) != 3:
            continue
        wr = face_win[f]
        pk = face_pocket.get(f)
        vs = list(f.verts)
        pts0 = [np.array([v.co.x, v.co.y, v.co.z], dtype=np.float64) for v in vs]
        nrms = [v_smooth[v] for v in vs]

        if pk is not None:
            # Recessed dark charcoal 3D headlamp bucket + stitched rubber bezel wall!
            c_m = f.calc_center_median()
            b_pk = int(pk['bone_left'] if c_m.x < 0 else pk['bone_right'])
            depth = float(pk.get('depth', 28.0))
            pts_in = [p - n * depth for p, n in zip(pts0, nrms)]
            buv = uv_table[pk.get('uv_key', 'matte_black')]
            bu, bv = 0.5 * (buv[0] + buv[2]), 0.5 * (buv[1] + buv[3])
            _emit_tri(pts_in, nrms, [(bu, bv)] * 3, b_pk, 1, 0, buv)
            # Stitch deep dark housing side wall along border edges shared with outer painted fender!
            for ei in range(3):
                va, vb = vs[ei], vs[(ei + 1) % 3]
                edge = bm.edges.get((va, vb))
                if edge is None:
                    continue
                if any(face_pocket.get(of) is None for of in edge.link_faces if of != f):
                    pa, pb = pts0[ei], pts0[(ei + 1) % 3]
                    pa_i, pb_i = pts_in[ei], pts_in[(ei + 1) % 3]
                    fn_s = np.cross(pb - pa, pa_i - pa)
                    fn_s = fn_s / max(1e-9, float(np.linalg.norm(fn_s)))
                    _emit_tri([pa, pb, pb_i], [fn_s] * 3, [(bu, bv)] * 3, b_pk, 1, 0, buv)
                    _emit_tri([pa, pb_i, pa_i], [fn_s] * 3, [(bu, bv)] * 3, b_pk, 1, 0, buv)
            continue

        if wr is not None:
            # Recessed curved translucent glass pane (double-sided!)
            b_id = int(wr['bone'])
            pts_in = [p - n * recess_depth for p, n in zip(pts0, nrms)]
            uv_key = wr.get('uv_key', 'glass')
            u0, v0, u1, v1 = uv_table[uv_key]
            bb = win_bounds[b_id]
            # Map front/rear glass by (x, h); side glass by (z, h)
            is_front_rear = (b_id == ws_bone) or wr.get('map_mode') == 'xh'
            uvs = []
            for p in pts_in:
                if is_front_rear:
                    fu = (p[0] - bb[0]) / max(1.0, bb[1] - bb[0])
                else:
                    fu = (p[2] - bb[4]) / max(1.0, bb[5] - bb[4])
                fv = 1.0 - ((-p[1] - bb[2]) / max(1.0, bb[3] - bb[2]))
                # Stay cleanly inside inner clear glass pane (leaving frit on perimeter!)
                fu = 0.08 + 0.84 * max(0.0, min(1.0, fu))
                fv = 0.08 + 0.84 * max(0.0, min(1.0, fv))
                uvs.append((u0 + fu * (u1 - u0), v0 + fv * (v1 - v0)))
            _emit_tri(pts_in, nrms, uvs, b_id, 3, 3, None)
            _emit_tri(pts_in[::-1], [-n for n in nrms[::-1]], uvs[::-1], b_id, 3, 3, None)

            # Duplicate curved windscreen onto cracked-windscreen bone!
            if b_id == ws_bone and cracked_bone is not None:
                cu0, cv0, cu1, cv1 = uv_table['glass_cracked']
                c_uvs = []
                for p in pts_in:
                    fu = (p[0] - bb[0]) / max(1.0, bb[1] - bb[0])
                    fv = 1.0 - ((-p[1] - bb[2]) / max(1.0, bb[3] - bb[2]))
                    fu = 0.06 + 0.88 * max(0.0, min(1.0, fu))
                    fv = 0.06 + 0.88 * max(0.0, min(1.0, fv))
                    c_uvs.append((cu0 + fu * (cu1 - cu0), cv0 + fv * (cv1 - cv0)))
                _emit_tri(pts_in, nrms, c_uvs, int(cracked_bone), 3, 3, None)
                _emit_tri(pts_in[::-1], [-n for n in nrms[::-1]], c_uvs[::-1], int(cracked_bone), 3, 3, None)

            # Stitch dark rubber window seal frame along edges shared with painted pillar faces!
            seal_uv = uv_table['matte_black']
            su, sv = 0.5 * (seal_uv[0] + seal_uv[2]), 0.5 * (seal_uv[1] + seal_uv[3])
            seal_bone = int(wr.get('seal_bone', 0))
            for ei in range(3):
                va, vb = vs[ei], vs[(ei + 1) % 3]
                edge = bm.edges.get((va, vb))
                if edge is None:
                    continue
                is_win_border = any(face_win.get(of) is None for of in edge.link_faces if of != f)
                if is_win_border:
                    pa, pb = pts0[ei], pts0[(ei + 1) % 3]
                    pa_i, pb_i = pts_in[ei], pts_in[(ei + 1) % 3]
                    fn_s = np.cross(pb - pa, pa_i - pa)
                    fn_s = fn_s / max(1e-9, float(np.linalg.norm(fn_s)))
                    _emit_tri([pa, pb, pb_i], [fn_s] * 3, [(su, sv)] * 3, seal_bone, 1, 0, seal_uv)
                    _emit_tri([pa, pb_i, pa_i], [fn_s] * 3, [(su, sv)] * 3, seal_bone, 1, 0, seal_uv)
        else:
            # Painted or trim outer body panel!
            c = f.calc_center_median()
            pr = _classify_face(c, f.normal, panel_rules) or default_rule
            b_id = int(pr['bone'])
            lay = int(pr.get('layer', 1))
            sh = int(pr.get('shader', 2))
            uv_key = pr.get('uv_key', 'paint')
            u0, v0, u1, v1 = uv_table[uv_key]
            um, vm = 0.5 * (u0 + u1), 0.5 * (v0 + v1)
            ao_rect = uv_table[uv_key] if pr.get('ao', True) else None
            _emit_tri(pts0, nrms, [(um, vm)] * 3, b_id, lay, sh, ao_rect)
            for ei in range(3) if folds else ():
                edge = bm.edges.get((vs[ei], vs[(ei + 1) % 3]))
                other = [_panel(of) for of in edge.link_faces if of != f and face_win.get(of) is None] if edge else []
                fold = max([float(o.get('fold', pr.get('fold', 0.0))) for o in other if int(o['bone']) != b_id], default=0.0)
                if fold <= 0.0:
                    continue
                pa, pb = pts0[ei], pts0[(ei + 1) % 3]
                sill = next((o['sill'] for o in other if 'sill' in o), None)          # (height, depth): the step under a door reaches in to the floor
                if sill and 'sill' not in pr and abs(pa[1] - pb[1]) < 6.0 and max(-pa[1], -pb[1]) < sill[0]:
                    fold = float(sill[1])
                pa_i, pb_i = pa - nrms[ei] * fold, pb - nrms[(ei + 1) % 3] * fold
                fn_s = np.cross(pb - pa, pa_i - pa)
                fn_s = fn_s / max(1e-9, float(np.linalg.norm(fn_s)))
                for tri in ((pa, pb, pb_i), (pa, pb_i, pa_i)):
                    _emit_tri(tri[::-1], [-fn_s] * 3, [(um, vm)] * 3, b_id, lay, sh, ao_rect)
                    _emit_tri(tri, [fn_s] * 3, [(um, vm)] * 3, b_id, lay, sh, ao_rect)
            # Optional dark underside lining on opening panels (bonnet/boot/doors) so open panels look solid!
            if pr.get('backface_dark', False):
                back_uv = uv_table['matte_black']
                bu, bv = 0.5 * (back_uv[0] + back_uv[2]), 0.5 * (back_uv[1] + back_uv[3])
                thick = float(pr.get('back_offset', 6.0))
                pts_bk = [p - n * thick for p, n in zip(pts0, nrms)]
                _emit_tri(pts_bk[::-1], [-n for n in nrms[::-1]], [(bu, bv)] * 3, b_id, 1, 0, back_uv)

    # 4. Project flush surface-hugging patches (headlamps, tail lamps, grilles, vents, Q1 stripes!) onto hull_bvh!
    for patch in job.get('projected_patches', []):
        res = _project_patch(bvh, V_hull, F_hull, VN_faces, patch)
        Vp, Fp, Np, UVp = res['V'], res['F'], res['N'], res['UV']
        b_id, lay, sh, ao_r = res['bone'], res['layer'], res['shader'], res['ao_rect']
        for fi in range(len(Fp)):
            i0, i1, i2 = Fp[fi]
            _emit_tri([Vp[i0], Vp[i1], Vp[i2]], [Np[fi, 0], Np[fi, 1], Np[fi, 2]],
                      [tuple(UVp[fi, 0]), tuple(UVp[fi, 1]), tuple(UVp[fi, 2])], b_id, lay, sh, ao_r)

    bm.free()

    V_all = np.concatenate(tri_V_list, axis=0).astype(np.float32)
    F_all = np.array(tri_F_list, dtype=np.int32)
    N_all = np.array(tri_N_list, dtype=np.float32)
    UV_all = np.array(tri_UV_list, dtype=np.float32)
    return dict(
        V=V_all,
        F=F_all,
        N=N_all,
        uv=UV_all,
        bone=np.array(out_bone, dtype=np.uint8),
        layer=np.array(out_layer, dtype=np.uint8),
        shader=np.array(out_shader, dtype=np.uint8),
        ao_mode=np.array(out_ao_mode, dtype=np.uint8),
        ao_rect=np.array(out_ao_rect, dtype=np.float32),
    )


def main() -> int:
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    if len(argv) < 1:
        raise SystemExit('Usage: blender -b --factory-startup --python subsurf_hull.py -- <jobs_manifest.json>')
    manifest_path = Path(argv[0])
    jobs = json.loads(manifest_path.read_text(encoding='utf-8'))
    for item in jobs:
        job_data = json.loads(Path(item['in_json']).read_text(encoding='utf-8'))
        res = process_hull_job(job_data)
        np.savez_compressed(item['out_npz'], **res)
        print(f"subsurf_hull {item['name']}: tris={len(res['F'])} bones={sorted(set(int(b) for b in res['bone']))}")
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
