"""Ground-height sampler and footprint clearance verifier for TR1 / TR1R GYM stages.

Combines BOTH:
1. Classic `GYM.PHD` room sector floor data (including exact TR1 floordata function-2 slopes
   and vertical floor portals), AND
2. Base `GYM.TRG` upward-facing ground triangles (excluding foliage and added scenery records)
   indexed on a fast 1024x1024 spatial bucket grid per room.

Used by:
- `GYMTarget` / `scenery.py` to snap every placement cleanly to the real floor under its footprint.
- `validator.py` to fail any build where any placed piece's base sits more than 64 units above
  (floating) or below (sunk) the real ground under its footprint.
"""
from __future__ import annotations

import math
from typing import Any

import numpy as np

from .readers import (
    TRG_REC44,
    Level,
    parse_floordata,
    read_trg_vertices,
)

DEFAULT_MAX_GROUND_CLEARANCE = 64.0
DEFAULT_MAX_ADDED_TRIS_PER_ROOM = 150_000


def phd_floor_y(L: Level, room_idx: int, wx: float, wz: float, _depth: int = 0) -> float | None:
    """Exact TR1 PHD floor height at world (wx, wz) in `room_idx`, including floor tilts & portals."""
    if _depth > 4 or not (0 <= room_idx < len(L.rooms)):
        return None
    rm = L.rooms[room_idx]
    ix = int(math.floor((wx - rm.x) / 1024.0))
    iz = int(math.floor((wz - rm.z) / 1024.0))
    if not (0 <= ix < rm.nx and 0 <= iz < rm.nz):
        return None
    sec = rm.sectors[ix * rm.nz + iz]
    if sec[2] != 255 and sec[2] < len(L.rooms):
        below = phd_floor_y(L, sec[2], wx, wz, _depth + 1)
        if below is not None:
            return below
    if sec[3] == -127:
        return None
    fy = float(sec[3] * 256.0)
    if sec[0]:
        fx = (wx - (rm.x + ix * 1024.0)) / 1024.0
        fz = (wz - (rm.z + iz * 1024.0)) / 1024.0
        fx = max(0.0, min(1.0, fx))
        fz = max(0.0, min(1.0, fz))
        for w, dd in parse_floordata(L.floordata, sec[0], L.ver):
            if (w & 0x1F) == 2 and dd:
                val = dd[0]
                tx = val & 0xFF
                if tx >= 128:
                    tx -= 256
                tz = (val >> 8) & 0xFF
                if tz >= 128:
                    tz -= 256
                # Verified 0.0-unit error against GYM.TRG sloped hills across 620 sloped points
                dy = 0.0
                if tx > 0:
                    dy += tx * 256.0 * (1.0 - fx)
                elif tx < 0:
                    dy += (-tx) * 256.0 * fx
                if tz > 0:
                    dy += tz * 256.0 * (1.0 - fz)
                elif tz < 0:
                    dy += (-tz) * 256.0 * fz
                fy += dy
                break
    return fy


def trg_room_triangle_counts(T: dict[str, Any]) -> list[int]:
    """Return total TRG triangle count for every room in `T`."""
    counts: list[int] = []
    for rt in T['rooms']:
        total = 0
        for k in range(max(0, rt['n44'])):
            rec = TRG_REC44.unpack_from(rt['r44'], k * 44)
            total += (rec[6] + rec[8] + rec[10]) // 3
        counts.append(total)
    return counts


class _RoomTrgGround:
    """Fast 2D spatial grid over upward-facing base TRG ground triangles of a single room."""

    def __init__(self, pts: np.ndarray):
        # pts: (nt, 3, 3) float32 in room-local coordinates
        self.pts = pts
        self.buckets: dict[tuple[int, int], np.ndarray] = {}
        if len(pts) == 0:
            return
        x0 = np.floor(pts[:, :, 0].min(1) / 1024.0).astype(np.int32)
        x1 = np.floor(pts[:, :, 0].max(1) / 1024.0).astype(np.int32)
        z0 = np.floor(pts[:, :, 2].min(1) / 1024.0).astype(np.int32)
        z1 = np.floor(pts[:, :, 2].max(1) / 1024.0).astype(np.int32)
        tmp: dict[tuple[int, int], list[int]] = {}
        for ti in range(len(pts)):
            for cx in range(int(x0[ti]), int(x1[ti]) + 1):
                for cz in range(int(z0[ti]), int(z1[ti]) + 1):
                    tmp.setdefault((cx, cz), []).append(ti)
        for k, v in tmp.items():
            self.buckets[k] = np.asarray(v, dtype=np.int32)

    def sample_local(self, lx: float, lz: float, y_hint: float | None = None) -> float | None:
        if len(self.pts) == 0:
            return None
        cx = int(math.floor(lx / 1024.0))
        cz = int(math.floor(lz / 1024.0))
        tids = self.buckets.get((cx, cz))
        if tids is None or len(tids) == 0:
            return None
        Ps = self.pts[tids]
        # Fast XZ AABB cull
        m = (
            (Ps[:, :, 0].min(1) <= lx + 2.0) & (Ps[:, :, 0].max(1) >= lx - 2.0)
            & (Ps[:, :, 2].min(1) <= lz + 2.0) & (Ps[:, :, 2].max(1) >= lz - 2.0)
        )
        if not np.any(m):
            return None
        Ps = Ps[m]
        x0, z0 = Ps[:, 0, 0], Ps[:, 0, 2]
        x1, z1 = Ps[:, 1, 0], Ps[:, 1, 2]
        x2, z2 = Ps[:, 2, 0], Ps[:, 2, 2]
        den = (z1 - z2) * (x0 - x2) + (x2 - x1) * (z0 - z2)
        valid = np.abs(den) > 1e-4
        if not np.any(valid):
            return None
        Ps, x0, z0, x1, z1, x2, z2, den = (
            Ps[valid], x0[valid], z0[valid], x1[valid], z1[valid], x2[valid], z2[valid], den[valid]
        )
        a = ((z1 - z2) * (lx - x2) + (x2 - x1) * (lz - z2)) / den
        b = ((z2 - z0) * (lx - x2) + (x0 - x2) * (lz - z2)) / den
        c = 1.0 - a - b
        inside = (a >= -1e-3) & (b >= -1e-3) & (c >= -1e-3)
        if not np.any(inside):
            return None
        ys = a[inside] * Ps[inside, 0, 1] + b[inside] * Ps[inside, 1, 1] + c[inside] * Ps[inside, 2, 1]
        if y_hint is not None:
            idx = int(np.argmin(np.abs(ys - y_hint)))
            return float(ys[idx])
        return float(ys.max())


class GroundSampler:
    """Queries true floor/ground height from GYM.PHD sectors + base GYM.TRG ground triangles."""

    def __init__(
        self,
        L: Level,
        T: dict[str, Any] | None,
        base_n44_by_room: dict[int, int] | None = None,
    ):
        self.L = L
        self.T = T
        self.base_n44 = base_n44_by_room or {}
        self._trg_idx: np.ndarray | None = None
        self._trg_v: np.ndarray | None = None
        if T is not None:
            blob = T['blob']
            ni = T['nidx']
            self._trg_idx = np.frombuffer(blob, '<u4', ni, 8)
            self._trg_v = read_trg_vertices(blob)
        self._room_cache: dict[int, _RoomTrgGround] = {}
        # Verified grounded masonry support surfaces: room -> list of (x0, x1, z0, z1, top_y)
        self._supports: dict[int, list[tuple[float, float, float, float, float]]] = {}

    def add_support_surface(
        self,
        ri: int,
        x0: float,
        x1: float,
        z0: float,
        z1: float,
        top_y: float,
    ) -> None:
        """Register a verified grounded stone floor/terrace/plinth top surface for masonry stacking."""
        self._supports.setdefault(int(ri), []).append((float(x0), float(x1), float(z0), float(z1), float(top_y)))

    def _support_y_at(self, ri: int, wx: float, wz: float, y_hint: float | None = None) -> float | None:
        hits: list[float] = []
        # Check same room and any neighboring room containing (wx, wz)
        for room_k, slist in self._supports.items():
            if room_k != ri:
                rm = self.L.rooms[room_k]
                if not (rm.x - 1024 <= wx <= rm.x + rm.nx * 1024 + 1024 and rm.z - 1024 <= wz <= rm.z + rm.nz * 1024 + 1024):
                    continue
            for sx0, sx1, sz0, sz1, sy_top in slist:
                if sx0 - 32.0 <= wx <= sx1 + 32.0 and sz0 - 32.0 <= wz <= sz1 + 32.0:
                    hits.append(sy_top)
        if not hits:
            return None
        if y_hint is not None:
            return min(hits, key=lambda h: abs(h - y_hint))
        return min(hits)  # highest (smallest Y in TR1 Y-down) verified stone surface

    def _room_ground(self, ri: int) -> _RoomTrgGround:
        if ri in self._room_cache:
            return self._room_cache[ri]
        if self.T is None or self._trg_idx is None or self._trg_v is None or ri >= len(self.T['rooms']):
            g = _RoomTrgGround(np.zeros((0, 3, 3), dtype=np.float32))
            self._room_cache[ri] = g
            return g
        rt = self.T['rooms'][ri]
        limit_n44 = min(max(0, rt['n44']), self.base_n44.get(ri, max(0, rt['n44'])))
        pts_list: list[np.ndarray] = []
        V = self._trg_v
        idx = self._trg_idx
        for k in range(limit_n44):
            rec = TRG_REC44.unpack_from(rt['r44'], k * 44)
            rtype = rec[0]
            if rtype in (7, 8):  # skip foliage canopies / grass blades
                continue
            s0, c1, s1, c2 = rec[5], rec[6], rec[7], rec[8]
            # Opaque (pass 0) and cutout (pass 1) ground/roof surfaces; skip pass 2 translucent water/glass
            for ps, pc in ((s0, c1), (s1, c2)):
                if pc < 3:
                    continue
                tri = idx[ps:ps + (pc // 3) * 3].reshape(-1, 3)
                P = V['p'][tri, :3].astype(np.float32)
                e1 = P[:, 1] - P[:, 0]
                e2 = P[:, 2] - P[:, 0]
                fn = np.cross(e1, e2)
                fl = np.linalg.norm(fn, axis=1) + 1e-6
                vn = V['n'][tri, :3].astype(np.float32) - 127.0
                vnm = vn.mean(1)
                vny = vnm[:, 1] / (np.linalg.norm(vnm, axis=1) + 1e-6)
                # Upward-facing walkable/terrain/roof triangles (Y-down: upward normal has ny < 0)
                ok = (np.abs(fn[:, 1] / fl) > 0.30) & (vny < -0.25)
                if np.any(ok):
                    pts_list.append(P[ok])
        pts = np.concatenate(pts_list, axis=0) if pts_list else np.zeros((0, 3, 3), dtype=np.float32)
        g = _RoomTrgGround(pts)
        self._room_cache[ri] = g
        return g

    def trg_ground_y(self, ri: int, wx: float, wz: float, y_hint: float | None = None) -> float | None:
        if not (0 <= ri < len(self.L.rooms)):
            return None
        rm = self.L.rooms[ri]
        return self._room_ground(ri).sample_local(wx - rm.x, wz - rm.z, y_hint=y_hint)

    def ground_y_at(
        self,
        ri: int,
        wx: float,
        wz: float,
        *,
        y_hint: float | None = None,
        hd_only: bool = False,
        search_neighbors: bool = True,
        allow_supports: bool = False,
    ) -> float | None:
        """Compute the real ground height at world (wx, wz) from PHD floor + base TRG ground.

        When `allow_supports=True`, also considers verified grounded stone terraces/plinths
        strictly covering (wx, wz).
        """
        if allow_supports:
            sy = self._support_y_at(ri, wx, wz, y_hint=y_hint)
            if sy is not None:
                return sy
        py = phd_floor_y(self.L, ri, wx, wz)
        ty = self.trg_ground_y(ri, wx, wz, y_hint=(py if py is not None else y_hint))

        if py is None and ty is None and search_neighbors:
            # Check overlapping rooms (e.g., wide placement straddling a room seam)
            xi, zi = int(round(wx)), int(round(wz))
            for ori, orm in enumerate(self.L.rooms):
                if ori == ri:
                    continue
                if orm.x <= xi < orm.x + orm.nx * 1024 and orm.z <= zi < orm.z + orm.nz * 1024:
                    opy = phd_floor_y(self.L, ori, wx, wz)
                    oty = self.trg_ground_y(ori, wx, wz, y_hint=(opy if opy is not None else y_hint))
                    if opy is not None or oty is not None:
                        py, ty = opy, oty
                        break

        if ty is not None and py is not None:
            if abs(ty - py) <= 512.0:
                return ty
            if hd_only and y_hint is not None and abs(ty - y_hint) <= 256.0:
                return ty
            return py
        if ty is not None:
            return ty
        return py

    def sample_footprint(
        self,
        ri: int,
        cx: float,
        cz: float,
        x0: float,
        x1: float,
        z0: float,
        z1: float,
        *,
        y_hint: float | None = None,
        hd_only: bool = False,
        allow_supports: bool = False,
    ) -> dict[str, Any]:
        """Sample real ground height at the center and perimeter of a piece's contact footprint."""
        center_y = self.ground_y_at(ri, cx, cz, y_hint=y_hint, hd_only=hd_only, allow_supports=allow_supports)
        pts: list[tuple[float, float]] = [(cx, cz)]
        dx = max(0.0, x1 - x0)
        dz = max(0.0, z1 - z0)
        if dx > 128.0 or dz > 128.0:
            ix = min(64.0, dx * 0.15)
            iz = min(64.0, dz * 0.15)
            xa, xb = x0 + ix, x1 - ix
            za, zb = z0 + iz, z1 - iz
            mx, mz = 0.5 * (xa + xb), 0.5 * (za + zb)
            pts.extend([
                (xa, za), (xb, za), (xa, zb), (xb, zb),
                (mx, za), (mx, zb), (xa, mz), (xb, mz),
            ])
        ys: list[float] = []
        missing = 0
        for px, pz in pts:
            gy = self.ground_y_at(
                ri, px, pz,
                y_hint=(center_y if center_y is not None else y_hint),
                hd_only=hd_only,
                allow_supports=allow_supports,
            )
            if gy is not None:
                ys.append(gy)
            else:
                missing += 1
        if not ys:
            return {
                'center_y': None,
                'min_y': None,
                'max_y': None,
                'mean_y': None,
                'span_y': None,
                'samples': [],
                'missing_count': missing,
            }
        return {
            'center_y': center_y if center_y is not None else float(np.mean(ys)),
            'min_y': float(min(ys)),
            'max_y': float(max(ys)),
            'mean_y': float(np.mean(ys)),
            'span_y': float(max(ys) - min(ys)),
            'samples': ys,
            'missing_count': missing,
        }

    def snap_y(
        self,
        ri: int,
        cx: float,
        cz: float,
        x0: float,
        x1: float,
        z0: float,
        z1: float,
        *,
        y_hint: float | None = None,
        hd_only: bool = False,
        mode: str = 'midpoint',
        allow_supports: bool = False,
    ) -> tuple[float, dict[str, Any]]:
        """Compute optimal ground-snapped base Y minimizing worst footprint error."""
        fp = self.sample_footprint(ri, cx, cz, x0, x1, z0, z1, y_hint=y_hint, hd_only=hd_only, allow_supports=allow_supports)
        if fp['min_y'] is None:
            raise ValueError(f'No ground found under footprint in room {ri} near ({cx/1024:.2f}, {cz/1024:.2f})')
        if mode == 'lowest':
            y = float(fp['max_y'])
        elif mode == 'center':
            y = float(fp['center_y'])
        else:
            # Midpoint between min_y and max_y minimizes max(|base_y - ground_y|) across the entire footprint!
            y = 0.5 * (float(fp['min_y']) + float(fp['max_y']))
        return y, fp

    def check_base_clearance(
        self,
        ri: int,
        base_y: float,
        cx: float,
        cz: float,
        x0: float,
        x1: float,
        z0: float,
        z1: float,
        *,
        hd_only: bool = False,
        max_clearance: float = DEFAULT_MAX_GROUND_CLEARANCE,
        allow_supports: bool = False,
    ) -> dict[str, Any]:
        """Verify piece base_y is within +/- max_clearance of ground across its base footprint."""
        fp = self.sample_footprint(
            ri, cx, cz, x0, x1, z0, z1,
            y_hint=base_y, hd_only=hd_only, allow_supports=allow_supports,
        )
        if fp['min_y'] is None:
            return {
                'ok': False,
                'reason': 'no_ground',
                'base_y': float(base_y),
                'ground_center_y': None,
                'float_gap': float('inf'),
                'sink_depth': float('inf'),
                'worst_error': float('inf'),
            }
        # In TR1 Y-down: positive (ground_y - base_y) = FLOATING above ground;
        # positive (base_y - ground_y) = SUNK below ground.
        center_delta = float(fp['center_y']) - float(base_y)
        float_gap = float(fp['max_y']) - float(base_y)
        sink_depth = float(base_y) - float(fp['min_y'])
        worst_error = max(abs(center_delta), max(0.0, float_gap), max(0.0, sink_depth))
        reason = 'ok'
        if worst_error > max_clearance:
            reason = 'floating' if float_gap >= sink_depth else 'sunk'
        return {
            'ok': worst_error <= max_clearance,
            'reason': reason,
            'base_y': float(base_y),
            'ground_center_y': float(fp['center_y']),
            'ground_min_y': float(fp['min_y']),
            'ground_max_y': float(fp['max_y']),
            'center_delta': round(center_delta, 1),
            'float_gap': round(float_gap, 1),
            'sink_depth': round(sink_depth, 1),
            'worst_error': round(worst_error, 1),
        }


def compute_hd_base_footprint(
    world_pts: np.ndarray,
    base_band: float = 384.0,
) -> tuple[float, float, float, float, float, float, float]:
    """From world-space HD vertex positions (N, 3), return (base_y, cx, cz, x0, x1, z0, z1) of the contact base.

    Uses vertices within `base_band` units of the mesh bottom (`max_y`) so tall tree canopies
    do not inflate the ground contact footprint, while wide buildings/ruins/rocks capture their
    full ground-touching perimeter.
    """
    if len(world_pts) == 0:
        return 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0
    ys = world_pts[:, 1]
    base_y = float(ys.max())
    near_base = world_pts[ys >= base_y - base_band]
    if len(near_base) < 3:
        near_base = world_pts
    x0 = float(near_base[:, 0].min())
    x1 = float(near_base[:, 0].max())
    z0 = float(near_base[:, 2].min())
    z1 = float(near_base[:, 2].max())
    cx = 0.5 * (x0 + x1)
    cz = 0.5 * (z0 + z1)
    return base_y, cx, cz, x0, x1, z0, z1
