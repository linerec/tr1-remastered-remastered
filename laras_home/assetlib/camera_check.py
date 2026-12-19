"""Exact TRR `cam orbit` camera math, ray-cast line-of-sight verifier, and perspective previewer.

Matches `vintegrate/src/testctl.h::compute_orbit_eye` and `vintegrate/src/camera.cpp` (tan_v=0.629)
so every SceneryCheck.ps1 shot can be ray-checked against room sectors + TRG geometry (including
hedges, foliage, and trees) and rendered offline from the exact in-game camera before testing.
"""
from __future__ import annotations

import math
from pathlib import Path
from typing import Any

import numpy as np
from PIL import Image, ImageDraw

from .ground import phd_floor_y
from .limits import TR1_SLOT_NAMES
from .readers import (
    Level,
    read_level,
    read_map,
    read_trg,
    read_trg_vertices,
    read_trm,
    trg_room_records,
)
from .renderer import load_dds_rgba

TR1R_TAN_V = 0.629  # vintegrate/src/camera.cpp default vertical half-FOV tangent


def compute_orbit_eye(
    tx: float,
    ty: float,
    tz: float,
    target_yaw_deg: float,
    yaw_deg: float,
    pitch_deg: float,
    dist: float,
) -> tuple[float, float, float]:
    """Exact port of vintegrate/src/testctl.h::compute_orbit_eye (TR1 Y-down world coords)."""
    a = math.radians(yaw_deg)
    p = max(-85.0, min(85.0, pitch_deg))
    pr = math.radians(p)
    horiz = dist * math.cos(pr)
    lx = horiz * math.sin(a)
    ly = -dist * math.sin(pr)
    lz = -horiz * math.cos(a)
    tr = math.radians(target_yaw_deg)
    cs = math.cos(tr)
    sn = math.sin(tr)
    ex = tx + cs * lx + sn * lz
    ey = ty + ly
    ez = tz - sn * lx + cs * lz
    return ex, ey, ez


def orbit_camera_for_lara(
    lara_x: float,
    lara_y: float,
    lara_z: float,
    lara_yaw_deg: float,
    orbit_yaw: float,
    orbit_pitch: float,
    orbit_dist: float,
) -> tuple[np.ndarray, np.ndarray]:
    """Return `(eye_xyz, target_xyz)` for `tp lara_x lara_y lara_z room lara_yaw; cam orbit ...`."""
    tx, ty, tz = float(lara_x), float(lara_y) - 385.0, float(lara_z)
    ex, ey, ez = compute_orbit_eye(tx, ty, tz, lara_yaw_deg, orbit_yaw, orbit_pitch, orbit_dist)
    return np.array([ex, ey, ez], dtype=np.float64), np.array([tx, ty, tz], dtype=np.float64)


def _moller_trumbore_hits(
    orig: np.ndarray,
    direction: np.ndarray,
    v0: np.ndarray,
    v1: np.ndarray,
    v2: np.ndarray,
    t_min: float,
    t_max: float,
) -> np.ndarray:
    """Vectorized Möller-Trumbore ray-triangle test; returns hit `t` values in (t_min, t_max)."""
    if len(v0) == 0:
        return np.zeros(0, dtype=np.float64)
    e1 = v1 - v0
    e2 = v2 - v0
    h = np.cross(direction[None, :], e2)
    a = np.einsum('ij,ij->i', e1, h)
    valid = np.abs(a) > 1e-6
    if not np.any(valid):
        return np.zeros(0, dtype=np.float64)
    e1, e2, h, a, v0s = e1[valid], e2[valid], h[valid], a[valid], v0[valid]
    f = 1.0 / a
    s = orig[None, :] - v0s
    u = f * np.einsum('ij,ij->i', s, h)
    m = (u >= -1e-4) & (u <= 1.0 + 1e-4)
    if not np.any(m):
        return np.zeros(0, dtype=np.float64)
    e1, e2, f, s, u = e1[m], e2[m], f[m], s[m], u[m]
    q = np.cross(s, e1)
    v = f * np.einsum('ij,j->i', q, direction)
    m2 = (v >= -1e-4) & (u + v <= 1.0 + 1e-4)
    if not np.any(m2):
        return np.zeros(0, dtype=np.float64)
    t = f[m2] * np.einsum('ij,ij->i', e2[m2], q[m2])
    return t[(t > t_min) & (t < t_max)]


class StageCameraVerifier:
    """Ray-casts and perspective-renders exact `cam orbit` shots against a built GYM stage."""

    def __init__(self, stage_dir: str | Path, game_root: str | Path):
        self.stage_dir = Path(stage_dir)
        self.game_root = Path(game_root)
        self.L = read_level(self.stage_dir / 'DATA' / 'GYM.PHD')
        self.T = read_trg(self.stage_dir / 'DATA' / 'GYM.TRG')
        self.M = read_map(self.stage_dir / 'DATA' / 'GYM.MAP')
        self.V = read_trg_vertices(self.T['blob'])
        self.trg_ids = self.T['ids']
        self._room_tris: dict[int, dict[str, Any]] = {}
        self._dds_slots: dict[int, int] = {}
        self._textures: list[np.ndarray | None] = []

    def _slot_for(self, did: int) -> int:
        if did not in self._dds_slots:
            self._dds_slots[did] = len(self._textures)
            p = self.stage_dir / 'TEX' / f'{did}.DDS'
            if not p.is_file():
                p = self.game_root / '1' / 'TEX' / f'{did}.DDS'
            self._textures.append(load_dds_rgba(str(p), max_dim=256) if p.is_file() else None)
        return self._dds_slots[did]

    def _get_room_geom(self, ri: int) -> dict[str, Any]:
        if ri in self._room_tris:
            return self._room_tris[ri]
        rm = self.L.rooms[ri]
        pos_l, nrm_l, uv_l, tidx_l, cut_l, tint_l, fol_l = [], [], [], [], [], [], []
        for rec, i0, i1, i2 in trg_room_records(self.T, ri):
            is_fol = rec[0] in (7, 8)
            for pass_i, iarr in enumerate((i0, i1, i2)):
                if len(iarr) < 3:
                    continue
                tri = iarr[:(len(iarr) // 3) * 3].reshape(-1, 3)
                Pw = self.V['p'][tri, :3].astype(np.float32)
                Pw[:, :, 0] += rm.x
                Pw[:, :, 2] += rm.z
                N = (self.V['n'][tri, :3].astype(np.float32) - 127.0) / 127.0
                UV = np.stack([
                    self.V['l'][tri, 3].astype(np.float32) / 255.0,
                    self.V['c'][tri, 3].astype(np.float32) / 255.0,
                ], axis=-1)
                vt = np.clip(
                    (self.V['l'][tri, :3].astype(np.float32) + self.V['c'][tri, :3].astype(np.float32)) / 155.0,
                    0.22, 1.35,
                )
                lay = self.V['n'][tri[:, 0], 3]
                slots = np.full(len(tri), -1, dtype=np.int32)
                for lv in np.unique(lay):
                    lvi = int(lv)
                    if 1 <= lvi <= len(self.trg_ids):
                        slots[lay == lv] = self._slot_for(self.trg_ids[lvi - 1])
                pos_l.append(Pw)
                nrm_l.append(N)
                uv_l.append(UV)
                tidx_l.append(slots)
                cut_l.append(np.full(len(tri), (pass_i == 1) or is_fol, dtype=bool))
                tint_l.append(vt)
                fol_l.append(np.full(len(tri), is_fol, dtype=bool))
        if not pos_l:
            g = {
                'pos': np.zeros((0, 3, 3), np.float32),
                'nrm': np.zeros((0, 3, 3), np.float32),
                'uv': np.zeros((0, 3, 2), np.float32),
                'tidx': np.zeros(0, np.int32),
                'cut': np.zeros(0, bool),
                'tint': np.zeros((0, 3, 3), np.float32),
                'fol': np.zeros(0, bool),
                'bb_min': np.zeros((0, 3), np.float32),
                'bb_max': np.zeros((0, 3), np.float32),
            }
        else:
            pos = np.concatenate(pos_l, axis=0)
            g = {
                'pos': pos,
                'nrm': np.concatenate(nrm_l, axis=0),
                'uv': np.concatenate(uv_l, axis=0),
                'tidx': np.concatenate(tidx_l, axis=0),
                'cut': np.concatenate(cut_l, axis=0),
                'tint': np.concatenate(tint_l, axis=0),
                'fol': np.concatenate(fol_l, axis=0),
                'bb_min': pos.min(1),
                'bb_max': pos.max(1),
            }
        self._room_tris[ri] = g
        return g

    def _rooms_in_box(self, x0: float, x1: float, z0: float, z1: float) -> list[int]:
        out = []
        for ri, rm in enumerate(self.L.rooms):
            if rm.x - 1024 <= x1 and rm.x + rm.nx * 1024 + 1024 >= x0 and rm.z - 1024 <= z1 and rm.z + rm.nz * 1024 + 1024 >= z0:
                out.append(ri)
        return out

    def check_ray_clear(
        self,
        p0: np.ndarray,
        p1: np.ndarray,
        *,
        t_min: float = 0.01,
        t_max: float = 0.94,
        ignore_foliage: bool = False,
    ) -> dict[str, Any]:
        """Cast segment p0 -> p1 against all TRG triangles along its path."""
        d = p1 - p0
        length = float(np.linalg.norm(d))
        if length < 1e-3:
            return {'clear': True, 'hits': 0, 'nearest_dist': float('inf')}
        dir_u = d / length
        lo = np.minimum(p0, p1) - 128.0
        hi = np.maximum(p0, p1) + 128.0
        rooms = self._rooms_in_box(float(lo[0]), float(hi[0]), float(lo[2]), float(hi[2]))
        nearest = float('inf')
        hits = 0
        for ri in rooms:
            g = self._get_room_geom(ri)
            if len(g['pos']) == 0:
                continue
            m = (
                (g['bb_max'][:, 0] >= lo[0]) & (g['bb_min'][:, 0] <= hi[0])
                & (g['bb_max'][:, 1] >= lo[1]) & (g['bb_min'][:, 1] <= hi[1])
                & (g['bb_max'][:, 2] >= lo[2]) & (g['bb_min'][:, 2] <= hi[2])
            )
            if ignore_foliage:
                m &= (~g['fol'])
            if not np.any(m):
                continue
            Ps = g['pos'][m].astype(np.float64)
            ts = _moller_trumbore_hits(p0, dir_u, Ps[:, 0], Ps[:, 1], Ps[:, 2], length * t_min, length * t_max)
            if len(ts):
                hits += len(ts)
                mn = float(ts.min())
                if mn < nearest:
                    nearest = mn
        return {'clear': hits == 0, 'hits': hits, 'nearest_dist': round(nearest, 1) if math.isfinite(nearest) else None}

    def check_shot(
        self,
        lara_x: float,
        lara_y: float,
        lara_z: float,
        room: int,
        lara_yaw: float,
        orbit_yaw: float,
        orbit_pitch: float,
        orbit_dist: float,
        *,
        focus_points: list[tuple[float, float, float]] | None = None,
    ) -> dict[str, Any]:
        """Verify camera eye clearance, camera->Lara cone LOS, and optional landmark LOS."""
        eye, tgt = orbit_camera_for_lara(lara_x, lara_y, lara_z, lara_yaw, orbit_yaw, orbit_pitch, orbit_dist)

        # 1. Eye clearance: check not below ground and no triangle within 180 units of eye
        eye_ground = phd_floor_y(self.L, room, float(eye[0]), float(eye[2]))
        if eye_ground is None:
            for ri in self._rooms_in_box(float(eye[0]) - 512, float(eye[0]) + 512, float(eye[2]) - 512, float(eye[2]) + 512):
                g_alt = phd_floor_y(self.L, ri, float(eye[0]), float(eye[2]))
                if g_alt is not None:
                    eye_ground = g_alt
                    break
        above_floor = (eye_ground - float(eye[1])) if eye_ground is not None else None
        # Require >= 220u above ground so camera never sits inside procedural 3D grass blades
        eye_below_ground = (above_floor is not None) and (above_floor < 220.0)

        # Check triangles within 200u cube of eye (catches camera sitting inside hedge/grass/tree!)
        near_eye_tris = 0
        for ri in self._rooms_in_box(float(eye[0]) - 240, float(eye[0]) + 240, float(eye[2]) - 240, float(eye[2]) + 240):
            g = self._get_room_geom(ri)
            if len(g['pos']) == 0:
                continue
            m = (
                (g['bb_max'][:, 0] >= eye[0] - 200) & (g['bb_min'][:, 0] <= eye[0] + 200)
                & (g['bb_max'][:, 1] >= eye[1] - 200) & (g['bb_min'][:, 1] <= eye[1] + 200)
                & (g['bb_max'][:, 2] >= eye[2] - 200) & (g['bb_min'][:, 2] <= eye[2] + 200)
            )
            near_eye_tris += int(m.sum())

        # 2. Eye -> Lara center + 4 offset rays (catches hedges/trees/grass in front of camera)
        fwd = tgt - eye
        fwd = fwd / max(float(np.linalg.norm(fwd)), 1e-6)
        right = np.cross(fwd, np.array([0.0, -1.0, 0.0]))
        rn = float(np.linalg.norm(right))
        right = right / rn if rn > 1e-6 else np.array([1.0, 0.0, 0.0])
        up = np.cross(right, fwd)

        center_los = self.check_ray_clear(eye, tgt, t_min=0.01, t_max=0.92)
        cone_hits = center_los['hits']
        nearest_block = center_los['nearest_dist']
        for dr, du in ((110.0, 0.0), (-110.0, 0.0), (0.0, 90.0), (0.0, -90.0)):
            r = self.check_ray_clear(eye + right * dr + up * du, tgt, t_min=0.01, t_max=0.92)
            cone_hits += r['hits']
            if r['nearest_dist'] is not None and (nearest_block is None or r['nearest_dist'] < nearest_block):
                nearest_block = r['nearest_dist']

        # 2b. Near-field frustum rays (catches overhanging grass slopes/hedges/walls clipping the lens)
        frustum_len = min(max(orbit_dist * 0.85, 900.0), 1400.0)
        frustum_hits = 0
        for rx, uy in ((-0.35, 0.22), (0.0, 0.24), (0.35, 0.22), (-0.35, 0.0), (0.35, 0.0)):
            ray_dir = fwd + right * rx + up * uy
            ray_dir = ray_dir / max(float(np.linalg.norm(ray_dir)), 1e-6)
            fr = self.check_ray_clear(eye, eye + ray_dir * frustum_len, t_min=0.01, t_max=1.0)
            frustum_hits += fr['hits']
            if fr['nearest_dist'] is not None and (nearest_block is None or fr['nearest_dist'] < nearest_block):
                nearest_block = fr['nearest_dist']

        # 3. Optional landmark visibility checks
        focus_results = []
        if focus_points:
            for fx, fy, fz in focus_points:
                fp = np.array([fx, fy, fz], dtype=np.float64)
                fr = self.check_ray_clear(eye, fp, t_min=0.01, t_max=0.94)
                focus_results.append(fr)

        ok = (not eye_below_ground) and (near_eye_tris == 0) and (cone_hits == 0) and (frustum_hits == 0)
        return {
            'ok': ok,
            'eye': [round(float(v), 1) for v in eye],
            'target': [round(float(v), 1) for v in tgt],
            'above_floor': round(float(above_floor), 1) if above_floor is not None else None,
            'near_eye_tris': near_eye_tris,
            'cone_hits': cone_hits,
            'frustum_hits': frustum_hits,
            'nearest_block': nearest_block,
            'focus_results': focus_results,
        }

    def render_perspective(
        self,
        lara_x: float,
        lara_y: float,
        lara_z: float,
        lara_yaw: float,
        orbit_yaw: float,
        orbit_pitch: float,
        orbit_dist: float,
        *,
        width: int = 480,
        height: int = 270,
        max_dist: float = 115000.0,
        label: str = '',
    ) -> Image.Image:
        """Render a true 16:9 perspective software preview from the EXACT `cam orbit` camera."""
        eye, tgt = orbit_camera_for_lara(lara_x, lara_y, lara_z, lara_yaw, orbit_yaw, orbit_pitch, orbit_dist)
        fwd = tgt - eye
        fwd = fwd / max(float(np.linalg.norm(fwd)), 1e-6)
        right = np.cross(fwd, np.array([0.0, -1.0, 0.0]))
        rn = float(np.linalg.norm(right))
        right = right / rn if rn > 1e-6 else np.array([1.0, 0.0, 0.0])
        up = np.cross(right, fwd)

        tan_v = TR1R_TAN_V
        tan_h = tan_v * (width / float(height))
        # Gather rooms within forward frustum / bounding sphere
        rooms = self._rooms_in_box(
            float(eye[0]) - max_dist, float(eye[0]) + max_dist,
            float(eye[2]) - max_dist, float(eye[2]) + max_dist,
        )

        # Sky gradient background
        bg = np.zeros((height, width, 3), dtype=np.uint8)
        for y_row in range(height):
            t_s = y_row / max(height - 1, 1)
            bg[y_row, :, 0] = int(135 + 75 * t_s)
            bg[y_row, :, 1] = int(170 + 35 * t_s)
            bg[y_row, :, 2] = int(215 - 35 * t_s)
        zbuf = np.full((height, width), np.inf, dtype=np.float32)

        pos_l, uv_l, tidx_l, cut_l, tint_l = [], [], [], [], []
        for ri in rooms:
            rm = self.L.rooms[ri]
            # Coarse room frustum cull
            rc = np.array([rm.x + rm.nx * 512.0, 0.5 * (rm.yt + rm.yb), rm.z + rm.nz * 512.0])
            rr = math.hypot(rm.nx * 512.0, rm.nz * 512.0) + 0.5 * abs(rm.yb - rm.yt) + 2048.0
            rel_c = rc - eye
            zc_r = float(np.dot(rel_c, fwd))
            if zc_r + rr < 64.0 or zc_r - rr > max_dist:
                continue
            xc_r = float(np.dot(rel_c, right))
            if abs(xc_r) - rr > max(zc_r + rr, 1024.0) * tan_h:
                continue
            g = self._get_room_geom(ri)
            if len(g['pos']) == 0:
                continue
            pos_l.append(g['pos'])
            uv_l.append(g['uv'])
            tidx_l.append(g['tidx'])
            cut_l.append(g['cut'])
            tint_l.append(g['tint'])

        if pos_l:
            P = np.concatenate(pos_l, axis=0)
            UV = np.concatenate(uv_l, axis=0)
            TIDX = np.concatenate(tidx_l, axis=0)
            CUT = np.concatenate(cut_l, axis=0)
            TINT = np.concatenate(tint_l, axis=0)

            D = P - eye[None, None, :].astype(np.float32)
            zc = D[:, :, 0] * fwd[0] + D[:, :, 1] * fwd[1] + D[:, :, 2] * fwd[2]
            in_front = (zc.min(1) > 48.0) & (zc.max(1) < max_dist)
            if np.any(in_front):
                D, zc, UV, TIDX, CUT, TINT = D[in_front], zc[in_front], UV[in_front], TIDX[in_front], CUT[in_front], TINT[in_front]
                xc = D[:, :, 0] * right[0] + D[:, :, 1] * right[1] + D[:, :, 2] * right[2]
                yc = D[:, :, 0] * up[0] + D[:, :, 1] * up[1] + D[:, :, 2] * up[2]
                sx = (0.5 + 0.5 * (xc / (zc * tan_h))) * width
                sy = (0.5 - 0.5 * (yc / (zc * tan_v))) * height

                on_scr = (
                    (sx.max(1) >= 0) & (sx.min(1) < width)
                    & (sy.max(1) >= 0) & (sy.min(1) < height)
                )
                sx, sy, zc, UV, TIDX, CUT, TINT = sx[on_scr], sy[on_scr], zc[on_scr], UV[on_scr], TIDX[on_scr], CUT[on_scr], TINT[on_scr]

                # Sort nearest-first for fast early-Z rejection (skip tiny sub-pixel distant tris for speed)
                x0 = np.clip(np.floor(sx.min(1)).astype(np.int32), 0, width - 1)
                x1 = np.clip(np.ceil(sx.max(1)).astype(np.int32), 0, width - 1)
                y0 = np.clip(np.floor(sy.min(1)).astype(np.int32), 0, height - 1)
                y1 = np.clip(np.ceil(sy.max(1)).astype(np.int32), 0, height - 1)
                zmean = zc.mean(1)
                # Keep all close/medium tris and visible-sized distant landmark tris (never truncate far skyline!)
                area_px = (x1 - x0 + 1) * (y1 - y0 + 1)
                keep = (zmean < 28000.0) | (area_px >= 2)
                if np.any(keep):
                    sx, sy, zc, UV, TIDX, CUT, TINT = sx[keep], sy[keep], zc[keep], UV[keep], TIDX[keep], CUT[keep], TINT[keep]
                    x0, x1, y0, y1, zmean = x0[keep], x1[keep], y0[keep], y1[keep], zmean[keep]
                    order = np.argsort(zmean)
                    for ti in order:
                        ax, ay = sx[ti, 0], sy[ti, 0]
                        bx, by = sx[ti, 1], sy[ti, 1]
                        cx, cy = sx[ti, 2], sy[ti, 2]
                        den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
                        if abs(den) < 1e-4:
                            continue
                        lx0, lx1, ly0, ly1 = int(x0[ti]), int(x1[ti]), int(y0[ti]), int(y1[ti])
                        if lx1 - lx0 > width or ly1 - ly0 > height:
                            continue
                        xs = np.arange(lx0, lx1 + 1, dtype=np.float32) + 0.5
                        ys = np.arange(ly0, ly1 + 1, dtype=np.float32) + 0.5
                        gx, gy = np.meshgrid(xs, ys)
                        w0 = ((by - cy) * (gx - cx) + (cx - bx) * (gy - cy)) / den
                        w1 = ((cy - ay) * (gx - cx) + (ax - cx) * (gy - cy)) / den
                        w2 = 1.0 - w0 - w1
                        ins = (w0 >= -1e-3) & (w1 >= -1e-3) & (w2 >= -1e-3)
                        if not np.any(ins):
                            continue
                        zz = w0 * zc[ti, 0] + w1 * zc[ti, 1] + w2 * zc[ti, 2]
                        zb_sub = zbuf[ly0:ly1 + 1, lx0:lx1 + 1]
                        vis = ins & (zz < zb_sub)
                        if not np.any(vis):
                            continue
                        slot = int(TIDX[ti])
                        tex = self._textures[slot] if 0 <= slot < len(self._textures) else None
                        vy, vx = np.where(vis)
                        w0v, w1v, w2v = w0[vy, vx], w1[vy, vx], w2[vy, vx]
                        if tex is not None:
                            th, tw = tex.shape[:2]
                            u = (w0v * UV[ti, 0, 0] + w1v * UV[ti, 1, 0] + w2v * UV[ti, 2, 0]) % 1.0
                            v = (w0v * UV[ti, 0, 1] + w1v * UV[ti, 1, 1] + w2v * UV[ti, 2, 1]) % 1.0
                            iu = np.clip((u * (tw - 1)).astype(np.int32), 0, tw - 1)
                            iv = np.clip((v * (th - 1)).astype(np.int32), 0, th - 1)
                            sample = tex[iv, iu]
                            if CUT[ti]:
                                op = sample[:, 3] >= 96
                                if not np.any(op):
                                    continue
                                vy, vx, sample = vy[op], vx[op], sample[op]
                                w0v, w1v, w2v = w0v[op], w1v[op], w2v[op]
                            rgb = sample[:, :3].astype(np.float32)
                        else:
                            rgb = np.full((len(vy), 3), 160.0, dtype=np.float32)
                        tint = w0v[:, None] * TINT[ti, 0] + w1v[:, None] * TINT[ti, 1] + w2v[:, None] * TINT[ti, 2]
                        # Gentle distance atmospheric haze so distant landmarks silhouette clearly
                        zv = zz[vy, vx]
                        fog = np.clip((zv - 35000.0) / 85000.0, 0.0, 0.45)[:, None]
                        col = np.clip(rgb * tint * (1.0 - fog) + np.array([185.0, 195.0, 210.0]) * fog, 0, 255).astype(np.uint8)
                        zb_sub[vy, vx] = zv
                        bg[ly0 + vy, lx0 + vx] = col

        im = Image.fromarray(bg, mode='RGB')
        # Draw tiny marker at Lara's projected position so framing is obvious
        dl = np.array([lara_x, lara_y - 385.0, lara_z]) - eye
        zl = float(np.dot(dl, fwd))
        if zl > 64.0:
            sxl = (0.5 + 0.5 * (float(np.dot(dl, right)) / (zl * tan_h))) * width
            syl = (0.5 - 0.5 * (float(np.dot(dl, up)) / (zl * tan_v))) * height
            dr = ImageDraw.Draw(im)
            if 0 <= sxl < width and 0 <= syl < height:
                dr.ellipse([sxl - 4, syl - 4, sxl + 4, syl + 4], outline=(255, 240, 80), width=2)
        if label:
            dr = ImageDraw.Draw(im)
            dr.rectangle([4, 4, min(width - 4, 4 + len(label) * 7 + 12), 22], fill=(15, 18, 24))
            dr.text((8, 7), label, fill=(245, 235, 160))
        return im
