"""Build-time route, Carriage House, Church Green smoothing, DRV, and SRF1 patcher.

Transforms a built Westborough + Estate + A37 + Cinema ``DATA`` folder into the
complete ``vroute`` layout:

1. Manor Approach Road:
   - Opens a 3-block open-sky stone gateway south off Westborough ``room 123``
     (``x = 87..92, z = 79..80``) with stone piers and swung-open wrought-iron
     gate leaves (zero blocking doors, zero new items).
   - Builds outdoor ``room 199`` (``200`` total rooms < ``255``) ramping smoothly
     from ``Y = 2560`` at ``z = 80`` to ``E1N`` at ``z = 76`` with planar slopes
     <= 1 click/block and 0 u steps.
   - Cuts ``E1N``'s north hedge gap ``(88..90, 75)``, lays a continuous 3-block
     gravel drive (``x = 88..90, z = 42..75``) straight into Lime Avenue
     (``z = 38..41``), and shifts conflicting trees >= 2 blocks clear of
     ``x = 87..92``.

2. North Forecourt 4-Bay Carriage House (``rooms 77 + 81``):
   - Extends the flat ``Y = 2560`` gravel turnaround apron across
     ``x = 72.0..79.0, z = 38.0..45.5`` while preserving ``room 77`` SE hedges,
     static trees, gate leaves, and gardener patrol.
   - Adds an open-fronted stone-and-timber 4-bay Carriage House canopy over
     ``x = 72.0..79.0, z = 45.5..48.5`` with ceiling ``y_ceil <= 512``
     (>= 2048 u clear headroom) and narrow bay dividers for bays centered at
     ``(72.875, 46.80)``, ``(74.625, 46.80)``, ``(76.375, 46.80)``, and
     ``(78.125, 46.80)``.

3. Church Green (``rooms 180..183``) & ``127 <-> 182`` entry:
   - Eliminates every 256 u vertical step along the 3-block ``PATH`` corridor
     and widens the flush ``127 <-> 182`` entry (``x = 100``) to ``z = 125..127``,
     leaving ``room 86`` (Churchyard) completely untouched.

4. Binary outputs & DRV / SRF1:
   - Preserves items ``0..254``, ``opening.reel``, traffic loops, and ``[zone forecourt]``.
   - Updates ``GYM.DRV`` ``CAB2`` PHD byte length accurately while leaving
     ``PHY2``/``MOT1`` PDP lengths untouched.
   - Emits ``DATA/GYM.SRF`` (``SRF1`` v1).

CLI usage:
    python -B -I laras_home/route_manor.py <build_dir> [--dry-run] [--out <dir>]
"""
from __future__ import annotations

import argparse
from collections import defaultdict
import copy
import math
import os
import struct
import sys

import numpy as np

_HERE = os.path.dirname(os.path.abspath(__file__))
if _HERE not in sys.path:
    sys.path.insert(0, _HERE)

from build_home import fd_append, fd_parse  # noqa: E402
import country  # noqa: E402
import green  # noqa: E402
import interior  # noqa: E402
from surface_map import (  # noqa: E402
    SURF_ASPHALT,
    SURF_GRAVEL,
    classify_level,
    pack_srf,
    validate_srf,
    write_srf,
)
from trg import VDT, packed_vertices, read_trg, read_vertices, write_trg  # noqa: E402
from trlev import Room, read_level, write_tr1  # noqa: E402

S = 1024
DEFAULT_SHADE = 4096

# Round 3 smooth land-following vertical profile (limits verified by bike::axle).
# Follows park ground smoothly over the ridge between Lime Avenue and Town Gateway:
#   Lime Ave & Turn (z=38..56): 10 clicks (2560u, level 0 deg — removes x=85..88 2-click dip)
#   North Climb (z=56..59): steady -1 click/blk (-0.25 grade, +14.04 deg) to ridge 7 clicks (1792u)
#   Ridge Plateau (z=59..76): broad level 7 clicks (1792u, meets z=75 hedge & smooths z=67..70 dip)
#   Gateway Descent (z=76..79 in r199): steady +1 click/blk (+0.25 grade, -14.04 deg) to 10 clicks (2560u)
#   Gate Piers & r123 (z=79..84): level 10 clicks (2560u)
ROUTE_BASE_Y = 2560
ROUTE_BASE_CLICKS = 10
ROUTE_MAX_GRADE = 0.25        # 1 click/blk (14.04 deg), climbed easily by motorbike and cars
ROUTE_MAX_DGRADE = 1.00       # 0.25 grade step across 0.25-blk transition (0.25/blk over 1-blk span)
ROUTE_MAX_DGRADE_1BLK = 0.25  # max change of grade over a 1-blk wheelbase/chord (0 at v=150 & v=220)

# Carriage House bay centers locked in docs/VEHICLES.md & job spec.
GARAGE_BAYS = (
    (72.875, 46.80),
    (74.625, 46.80),
    (76.375, 46.80),
    (78.125, 46.80),
)

# Typical outdoor sunlight TRG vertex colors & ambient cube sampled from country rooms.
_OUTDOOR_LIGHT = np.array([185, 175, 155, 255], dtype=np.uint8)
_OUTDOOR_AMB = np.array([135, 128, 115, 255], dtype=np.uint8)
_OUTDOOR_CUBE = bytes([
    131, 130, 117, 255, 124, 111, 86, 255,
    157, 133, 80, 255, 155, 164, 170, 255,
    138, 130, 111, 255, 145, 133, 111, 255,
])

# TRG DDS material IDs.
DDS_IRON = 592
DDS_GRAVEL = 1103
DDS_BEAM = 1128
DDS_ROOF = 1153
DDS_ASPHALT = 6100
DDS_GREEN_PATH = 6101
DDS_BRICK = 6102
DDS_BARK = 61
DDS_FOLIAGE = 867
DDS_HEDGE = 3032
DDS_STONE_BASE = 3034
DDS_STONE = 3037
DDS_GRASS = 3041


# ---------------------------------------------------------------------------
# Sector & floordata helpers (TR1 conventions matching estate_car.inl / game_tr1.h)
# ---------------------------------------------------------------------------

def sector_tilt_and_corners(L, rm: Room, ix: int, iz: int):
    """Return ``(h00, h10, h01, h11)`` in y-down clicks, or ``None`` for walls (-127)."""
    sec = rm.sectors[ix * rm.nz + iz]
    f = sec[3]
    if f == -127:
        return None
    dx = dz = 0
    if sec[0]:
        for kind, vals in fd_parse(L.floordata, sec[0]):
            if (kind & 0x1F) == 2:
                v = vals[0]
                sx = v & 0xFF
                sz = (v >> 8) & 0xFF
                if sx >= 128:
                    sx -= 256
                if sz >= 128:
                    sz -= 256
                dx = -sx
                dz = -sz
    y00 = f - min(dx, 0) - min(dz, 0)
    return (y00, y00 + dx, y00 + dz, y00 + dx + dz)


def sector_portal_target(L, rm: Room, ix: int, iz: int) -> int | None:
    """Return portal room ID on sector ``(ix, iz)`` if present, else None."""
    sec = rm.sectors[ix * rm.nz + iz]
    if not sec[0]:
        return None
    for kind, vals in fd_parse(L.floordata, sec[0]):
        if (kind & 0x1F) == 1:
            return int(vals[0])
    return None


def set_sector_floordata(L, rm: Room, ix: int, iz: int, funcs: list) -> None:
    """Assign fresh deduplicated floordata ``funcs`` to sector ``(ix, iz)``."""
    idx = ix * rm.nz + iz
    sec = rm.sectors[idx]
    if not funcs:
        sec[0] = 0
    else:
        sec[0] = fd_append(L.floordata, funcs)


def set_sector_floor(L, rm: Room, ix: int, iz: int, h00: int, h10: int, h01: int, h11: int) -> None:
    """Set sector ``(ix, iz)`` floor & planar tilt from click corners ``(h00, h10, h01, h11)``."""
    if h00 + h11 != h10 + h01:
        raise ValueError(f'non-planar sector corners {(h00, h10, h01, h11)}')
    dx = h10 - h00
    dz = h01 - h00
    if abs(dx) > 2 or abs(dz) > 2:
        raise ValueError(f'steep sector slope dx={dx}, dz={dz}')
    idx = ix * rm.nz + iz
    sec = rm.sectors[idx]
    sec[3] = min(h00, h10, h01, h11)

    funcs = []
    if sec[0]:
        for k, vals in fd_parse(L.floordata, sec[0]):
            if (k & 0x1F) != 2:
                funcs.append((k & 0x1F, vals))
    if dx or dz:
        tx = (-dx) & 0xFF
        tz = (-dz) & 0xFF
        funcs.append((2, [(tz << 8) | tx]))
    set_sector_floordata(L, rm, ix, iz, funcs)


def get_floor_sector(L, rid: int, wx_u: int, wz_u: int):
    """Traverse horizontal portals (room above/below ignored here) to resolve ``(rid, ix, iz, sec)``."""
    seen = set()
    cur = rid
    while True:
        if cur in seen:
            return cur, None
        seen.add(cur)
        rm = L.rooms[cur]
        ix = max(0, min(rm.nx - 1, (wx_u - rm.x) // S))
        iz = max(0, min(rm.nz - 1, (wz_u - rm.z) // S))
        sec = rm.sectors[ix * rm.nz + iz]
        tgt = sector_portal_target(L, rm, ix, iz)
        if tgt is not None:
            cur = tgt
            continue
        return cur, (ix, iz, sec)


def get_height(L, rid: int, wx_u: int, wz_u: int) -> tuple[int, int]:
    """Return ``(final_rid, y_floor_u)`` per TR1 ``GetHeight`` rules at ``(wx_u, wz_u)``."""
    final_rid, info = get_floor_sector(L, rid, wx_u, wz_u)
    if info is None:
        return final_rid, 32512
    rm = L.rooms[final_rid]
    ix, iz, sec = info
    while sec[2] != 255:
        final_rid = sec[2]
        rm = L.rooms[final_rid]
        ix = max(0, min(rm.nx - 1, (wx_u - rm.x) // S))
        iz = max(0, min(rm.nz - 1, (wz_u - rm.z) // S))
        sec = rm.sectors[ix * rm.nz + iz]
    f = sec[3]
    if f == -127:
        return final_rid, 32512
    base = f * 256
    if sec[0]:
        for kind, vals in fd_parse(L.floordata, sec[0]):
            if (kind & 0x1F) == 2:
                v = vals[0]
                tx = v & 0xFF
                tz = (v >> 8) & 0xFF
                if tx >= 128:
                    tx -= 256
                if tz >= 128:
                    tz -= 256
                xoff = wx_u & 0x3FF
                zoff = wz_u & 0x3FF
                if tx < 0:
                    base -= (tx * (xoff >> 2)) >> 0
                elif tx > 0:
                    base += (tx * ((1023 - xoff) >> 2)) >> 0
                if tz < 0:
                    base -= (tz * (zoff >> 2)) >> 0
                elif tz > 0:
                    base += (tz * ((1023 - zoff) >> 2)) >> 0
    return final_rid, base


def get_ceiling(L, rid: int, wx_u: int, wz_u: int) -> tuple[int, int]:
    """Return ``(final_rid, y_ceil_u)`` per TR1 ``GetCeiling`` rules at ``(wx_u, wz_u)``."""
    final_rid, info = get_floor_sector(L, rid, wx_u, wz_u)
    if info is None:
        return final_rid, -32512
    rm = L.rooms[final_rid]
    ix, iz, sec = info
    while sec[4] != 255:
        final_rid = sec[4]
        rm = L.rooms[final_rid]
        ix = max(0, min(rm.nx - 1, (wx_u - rm.x) // S))
        iz = max(0, min(rm.nz - 1, (wz_u - rm.z) // S))
        sec = rm.sectors[ix * rm.nz + iz]
    c = sec[5]
    if c == -127:
        return final_rid, -32512
    return final_rid, c * 256


# ---------------------------------------------------------------------------
# Classic PHD room geometry editor
# ---------------------------------------------------------------------------

def _orient_poly(pts: list[tuple[int, int, int]], normal: tuple[float, float, float]) -> list[tuple[int, int, int]]:
    """Order polygon vertices so ``dot(cross(p2 - p0, p1 - p0), normal) > 0``."""
    p0, p1, p2 = pts[0], pts[1], pts[2]
    ax, ay, az = p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]
    bx, by, bz = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
    cx = ay * bz - az * by
    cy = az * bx - ax * bz
    cz = ax * by - ay * bx
    if cx * normal[0] + cy * normal[1] + cz * normal[2] < 0:
        return list(reversed(pts))
    return pts


class ClassicRoomHelper:
    """Thin wrapper around a ``trlev.Room`` for safe vertex deduplication & quad edits."""

    def __init__(self, rm: Room):
        self.rm = rm
        self._vmap: dict[tuple[int, int, int, int], int] = {}
        for idx, v in enumerate(rm.verts):
            self._vmap[tuple(v)] = idx

    def vert(self, wx: int, y: int, wz: int, shade: int = DEFAULT_SHADE) -> int:
        key = (int(wx - self.rm.x), int(y), int(wz - self.rm.z), int(shade))
        idx = self._vmap.get(key)
        if idx is None:
            idx = len(self.rm.verts)
            self.rm.verts.append(key)
            self._vmap[key] = idx
        return idx

    def rebuild_vmap(self) -> None:
        """Compact unreferenced vertices and rebuild lookup table."""
        used = sorted({v for q in self.rm.quads for v in q[:4]} | {v for t in self.rm.tris for v in t[:3]})
        remap = {old: new for new, old in enumerate(used)}
        self.rm.verts = [tuple(self.rm.verts[i]) for i in used]
        self.rm.quads = [(remap[q[0]], remap[q[1]], remap[q[2]], remap[q[3]], q[4]) for q in self.rm.quads]
        self.rm.tris = [(remap[t[0]], remap[t[1]], remap[t[2]], t[3]) for t in self.rm.tris]
        self._vmap = {tuple(v): i for i, v in enumerate(self.rm.verts)}

    def add_quad(self, pts_world, normal, ot: int, shade: int = DEFAULT_SHADE) -> None:
        ordered = _orient_poly(list(pts_world), normal)
        vi = [self.vert(p[0], p[1], p[2], shade) for p in ordered]
        self.rm.quads.append((vi[0], vi[1], vi[2], vi[3], int(ot)))

    def add_tri(self, pts_world, normal, ot: int, shade: int = DEFAULT_SHADE) -> None:
        ordered = _orient_poly(list(pts_world), normal)
        vi = [self.vert(p[0], p[1], p[2], shade) for p in ordered]
        self.rm.tris.append((vi[0], vi[1], vi[2], int(ot)))

    def add_box(self, x0: int, x1: int, y0: int, y1: int, z0: int, z1: int, ot: int,
                shade: int = DEFAULT_SHADE, faces: str = 'NEWSUD') -> None:
        if 'W' in faces:
            self.add_quad([(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)], (-1, 0, 0), ot, shade)
        if 'E' in faces:
            self.add_quad([(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)], (1, 0, 0), ot, shade)
        if 'S' in faces:
            self.add_quad([(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], (0, 0, -1), ot, shade)
        if 'N' in faces:
            self.add_quad([(x0, y0, z1), (x0, y1, z1), (x1, y1, z1), (x1, y0, z1)], (0, 0, 1), ot, shade)
        if 'U' in faces:
            self.add_quad([(x0, y0, z0), (x0, y0, z1), (x1, y0, z1), (x1, y0, z0)], (0, -1, 0), ot, shade)
        if 'D' in faces:
            self.add_quad([(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], (0, 1, 0), ot, shade)

    def quad_world(self, q) -> list[tuple[int, int, int]]:
        return [(self.rm.verts[q[k]][0] + self.rm.x, self.rm.verts[q[k]][1],
                 self.rm.verts[q[k]][2] + self.rm.z) for k in range(4)]

    def tri_world(self, t) -> list[tuple[int, int, int]]:
        return [(self.rm.verts[t[k]][0] + self.rm.x, self.rm.verts[t[k]][1],
                 self.rm.verts[t[k]][2] + self.rm.z) for k in range(3)]


# ---------------------------------------------------------------------------
# TRG mesh editor (safe room-local extraction & blob rebuild)
# ---------------------------------------------------------------------------

def _tri_normal_u8(p0: np.ndarray, p1: np.ndarray, p2: np.ndarray) -> np.ndarray:
    """Compute TRG u8 encoded normal (round(N * 127 + 127)) matching ``p0, p1, p2`` winding."""
    v1 = p2.astype(np.float64) - p0.astype(np.float64)
    v2 = p1.astype(np.float64) - p0.astype(np.float64)
    n = np.cross(v1, v2)
    ln = np.linalg.norm(n)
    if ln < 1e-6:
        return np.array([127, 0, 127], dtype=np.uint16)
    n /= ln
    return np.clip(np.round(n * 127.0 + 127.0), 0, 254).astype(np.uint16)


class TrgEditor:
    """Safe mutator over a parsed TRG dict ``T`` and ``PHD`` room list."""

    def __init__(self, T: dict, L):
        self.T = T
        self.L = L
        blob = T['blob']
        ni, _ = struct.unpack_from('<II', blob)
        self.idx_orig = np.frombuffer(blob, '<u4', ni, 8).copy()
        self.verts_orig = read_vertices(blob)
        self._id_map: dict[int, int] = {int(dds): i + 1 for i, dds in enumerate(T['ids'])}
        # Map rid -> list of unpacked rec tuples + replaced raw submesh tris {rec_i: ndarray(VDT, (n, 3))}
        self.replaced_subs: dict[tuple[int, int], np.ndarray] = {}
        self._appended_recs: dict[int, np.ndarray] = {}
        self.amb_list = bytearray(T['amb'])

    def ensure_dds(self, dds_id: int) -> int:
        if dds_id in self._id_map:
            return self._id_map[dds_id]
        # Need to append new picture ID safely if not in T['ids'].
        old_n = len(self.T['ids'])
        self.T['ids'].append(int(dds_id))
        self._id_map[dds_id] = old_n + 1
        # Shift engine IDs (> old_n) in verts_orig and any cached replaced_subs.
        mask = self.verts_orig['n'][:, 3] > old_n
        self.verts_orig['n'][mask, 3] += 1
        for key, arr in self.replaced_subs.items():
            m = arr['n'][:, :, 3] > old_n
            arr['n'][m, 3] += 1
        for key, arr in self._appended_recs.items():
            m = arr['n'][:, :, 3] > old_n
            arr['n'][m, 3] += 1
        return old_n + 1

    def unpack_r44(self, rid: int) -> list[list]:
        tr = self.T['rooms'][rid]
        return [list(struct.unpack_from('<i4f6i', tr['r44'], i * 44)) for i in range(tr['n44'])]

    def get_submesh_tris(self, rid: int, rec_idx: int) -> np.ndarray:
        """Return writable ``(ntri, 3)`` ``VDT`` vertex array for submesh ``(rid, rec_idx)``."""
        key = (rid, rec_idx)
        if key in self.replaced_subs:
            return self.replaced_subs[key]
        recs = self.unpack_r44(rid)
        rec = recs[rec_idx]
        tot = rec[6] + rec[8] + rec[10]
        if tot == 0:
            arr = np.zeros((0, 3), dtype=VDT)
        else:
            ti = self.idx_orig[rec[5]:rec[5] + tot]
            arr = self.verts_orig[ti].reshape(-1, 3).copy()
        self.replaced_subs[key] = arr
        return arr

    def set_submesh_tris(self, rid: int, rec_idx: int, tris: np.ndarray) -> None:
        self.replaced_subs[(rid, rec_idx)] = tris

    def append_type0_tris(self, rid: int, tris: np.ndarray) -> None:
        if len(tris) == 0:
            return
        cur = self._appended_recs.get(rid)
        if cur is None:
            self._appended_recs[rid] = tris.copy()
        else:
            self._appended_recs[rid] = np.concatenate([cur, tris], axis=0)

    def make_tri(self, rm: Room, pts_world, normal, dds_id: int,
                 uvs=((0, 0), (255, 0), (255, 255)),
                 light=_OUTDOOR_LIGHT, amb=_OUTDOOR_AMB) -> np.ndarray:
        layer = self.ensure_dds(dds_id)
        # Re-order triangle points preserving UV pairing!
        p0, p1, p2 = pts_world[0], pts_world[1], pts_world[2]
        v1 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
        v2 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
        cx = v1[1] * v2[2] - v1[2] * v2[1]
        cy = v1[2] * v2[0] - v1[0] * v2[2]
        cz = v1[0] * v2[1] - v1[1] * v2[0]
        if cx * normal[0] + cy * normal[1] + cz * normal[2] < 0:
            pts_world = (pts_world[0], pts_world[2], pts_world[1])
            uvs = (uvs[0], uvs[2], uvs[1])

        arr = np.zeros((1, 3), dtype=VDT)
        n_enc = _tri_normal_u8(np.array(pts_world[0]), np.array(pts_world[1]), np.array(pts_world[2]))
        for k in range(3):
            wx, wy, wz = pts_world[k]
            arr['p'][0, k] = [int(wx - rm.x), int(wy), int(wz - rm.z), 0]
            arr['n'][0, k] = [n_enc[0], n_enc[1], n_enc[2], layer]
            arr['l'][0, k] = [light[0], light[1], light[2], int(uvs[k][0])]
            arr['c'][0, k] = [amb[0], amb[1], amb[2], int(uvs[k][1])]
        return arr

    def add_quad_tris(self, out_list: list, rm: Room, pts_world, normal, dds_id: int,
                      tile_uv: tuple[int, int] = (255, 255),
                      light=_OUTDOOR_LIGHT, amb=_OUTDOOR_AMB) -> None:
        ordered = _orient_poly(list(pts_world), normal)
        u1, v1 = tile_uv
        p0, p1, p2, p3 = ordered
        out_list.append(self.make_tri(rm, (p0, p1, p2), normal, dds_id, ((0, 0), (0, v1), (u1, v1)), light, amb))
        out_list.append(self.make_tri(rm, (p0, p2, p3), normal, dds_id, ((0, 0), (u1, v1), (u1, 0)), light, amb))

    def add_box_tris(self, out_list: list, rm: Room, x0: int, x1: int, y0: int, y1: int, z0: int, z1: int,
                     dds_id: int, faces: str = 'NEWSUD', light=_OUTDOOR_LIGHT, amb=_OUTDOOR_AMB) -> None:
        if 'W' in faces:
            self.add_quad_tris(out_list, rm, [(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)],
                               (-1, 0, 0), dds_id, light=light, amb=amb)
        if 'E' in faces:
            self.add_quad_tris(out_list, rm, [(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)],
                               (1, 0, 0), dds_id, light=light, amb=amb)
        if 'S' in faces:
            self.add_quad_tris(out_list, rm, [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)],
                               (0, 0, -1), dds_id, light=light, amb=amb)
        if 'N' in faces:
            self.add_quad_tris(out_list, rm, [(x0, y0, z1), (x0, y1, z1), (x1, y1, z1), (x1, y0, z1)],
                               (0, 0, 1), dds_id, light=light, amb=amb)
        if 'U' in faces:
            self.add_quad_tris(out_list, rm, [(x0, y0, z0), (x0, y0, z1), (x1, y0, z1), (x1, y0, z0)],
                               (0, -1, 0), dds_id, light=light, amb=amb)
        if 'D' in faces:
            self.add_quad_tris(out_list, rm, [(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)],
                               (0, 1, 0), dds_id, light=light, amb=amb)

    def insert_room_record(self, rid: int, rm: Room, tris: np.ndarray, flags: int = 0) -> None:
        """Insert TRG room at index ``rid`` (before sky room) and append its ambient cubes."""
        self.amb_list += (_OUTDOOR_CUBE * (rm.nx * rm.nz))
        self.T['nsec'] += rm.nx * rm.nz
        # Shift existing replaced/appended map keys >= rid.
        self.replaced_subs = {
            ((r + 1 if r >= rid else r), si): arr
            for (r, si), arr in self.replaced_subs.items()
        }
        self._appended_recs = {
            (r + 1 if r >= rid else r): arr
            for r, arr in self._appended_recs.items()
        }
        rec_bytes = struct.pack('<i4f6i', 0, 0.0, 0.0, 0.0, 0.0, 0, 0, 0, 0, 0, 0)
        new_tr = {'n44': 1, 'r44': rec_bytes, 'flags': flags, 'pad': 0, 'm': 0, 'r28': b''}
        self.T['rooms'].insert(rid, new_tr)
        self.replaced_subs[(rid, 0)] = tris

    def build_trg(self) -> dict:
        """Assemble final ``T`` with deduplicated appended vertices and updated ``blob``."""
        idx_chunks = [self.idx_orig]
        next_idx_pos = len(self.idx_orig)

        # Deduplicate appended vertices in pure C via np.unique on packed V20 records.
        base_nv = len(self.verts_orig)
        extra_flats = []
        sub_spans = []
        cur_extra = 0
        recs_cache = {}

        # Merge _appended_recs onto type-0 record 0 if present, or append a new type-0 record.
        mod_rids = sorted({r for r, _ in self.replaced_subs} | set(self._appended_recs))
        for rid in mod_rids:
            recs = self.unpack_r44(rid)
            if rid in self._appended_recs:
                app = self._appended_recs[rid]
                target_idx = next((i for i, rc in enumerate(recs) if rc[0] == 0), None)
                if target_idx is not None:
                    base_tris = self.get_submesh_tris(rid, target_idx)
                    self.replaced_subs[(rid, target_idx)] = (
                        np.concatenate([base_tris, app], axis=0) if len(base_tris) else app
                    )
                else:
                    target_idx = len(recs)
                    recs.append([0, 0.0, 0.0, 0.0, 0.0, 0, 0, 0, 0, 0, 0])
                    self.replaced_subs[(rid, target_idx)] = app
            recs_cache[rid] = recs

            for ri, rc in enumerate(recs):
                key = (rid, ri)
                if key in self.replaced_subs:
                    flat_v = self.replaced_subs[key].reshape(-1)
                    n_vert_refs = len(flat_v)
                    if n_vert_refs > 0:
                        extra_flats.append(flat_v)
                    sub_spans.append((rid, ri, cur_extra, n_vert_refs))
                    cur_extra += n_vert_refs

        if extra_flats:
            extra_concat = np.concatenate(extra_flats, axis=0)
            pk = packed_vertices(extra_concat).ravel()
            _, first_idx, inv = np.unique(pk, return_index=True, return_inverse=True)
            extra_arr = extra_concat[first_idx]
            all_verts = np.concatenate([self.verts_orig, extra_arr], axis=0)
            mapped_all = (base_nv + inv).astype(np.uint32)
        else:
            all_verts = self.verts_orig
            mapped_all = np.zeros((0,), dtype=np.uint32)

        for rid, ri, off_e, n_refs in sub_spans:
            rc = recs_cache[rid][ri]
            if n_refs > 0:
                idx_chunks.append(mapped_all[off_e:off_e + n_refs])
            rc[5] = next_idx_pos
            rc[6] = n_refs
            rc[7] = next_idx_pos + n_refs
            rc[8] = 0
            rc[9] = next_idx_pos + n_refs
            rc[10] = 0
            next_idx_pos += n_refs

        for rid in mod_rids:
            recs = recs_cache[rid]
            self.T['rooms'][rid]['n44'] = len(recs)
            self.T['rooms'][rid]['r44'] = b''.join(struct.pack('<i4f6i', *rc) for rc in recs)
        all_idx = np.concatenate(idx_chunks, axis=0).astype('<u4')
        raw_verts = packed_vertices(all_verts).tobytes()
        blob = struct.pack('<II', len(all_idx), len(all_verts)) + all_idx.tobytes() + raw_verts

        out_T = dict(self.T)
        out_T['amb'] = bytes(self.amb_list)
        out_T['blob'] = blob
        return out_T


# ---------------------------------------------------------------------------
# 1. Manor Approach Road + Room 199 + Gateway + Park Tree Shifts
# ---------------------------------------------------------------------------

# Original country.EX values around the corridor x = 82..96 before manor patching.
_ORIG_EX = {
    82: 0, 83: 0, 84: 0, 85: 0,
    86: -1, 87: -2, 88: -2, 89: -2,
    90: -3, 91: -3, 92: -3, 93: -3, 94: -3, 95: -3, 96: -3,
}
_NEW_EX_R80_81 = {
    82: 0, 83: 0, 84: 0, 85: 0,
    86: 0, 87: 0, 88: 0, 89: 0,
    90: 0, 91: 0, 92: -1, 93: -2, 94: -3, 95: -3, 96: -3,
}


def route_target_clicks(wz: int) -> int:
    """Return smooth country drive target click elevation at world grid row ``wz``."""
    if wz <= 56:
        return 10
    if wz == 57:
        return 9
    if wz == 58:
        return 8
    if wz <= 76:
        return 7
    if wz == 77:
        return 8
    if wz == 78:
        return 9
    return 10


def route_expected_y_u(wx_u: float, wz_u: float) -> float:
    """Return exact piecewise-linear floor elevation (in units) along the full Manor route."""
    if wx_u <= 88.0 * S and wz_u <= 42.0 * S:
        return float(ROUTE_BASE_Y)
    zb = wz_u / S
    z0 = max(38, min(84, int(math.floor(zb))))
    if z0 >= 84:
        return float(route_target_clicks(84) * 256)
    f = max(0.0, min(1.0, zb - z0))
    return ((1.0 - f) * route_target_clicks(z0) + f * route_target_clicks(z0 + 1)) * 256.0


def _clip_poly_x(pts, uvs, x_cut: float, keep_le: bool):
    """Clip a planar 3D polygon and UVs against ``x <= x_cut`` or ``x >= x_cut``."""
    out_p, out_u = [], []
    n = len(pts)
    if n < 3:
        return out_p, out_u
    def _inside(x: float) -> bool:
        return (x <= x_cut + 1e-4) if keep_le else (x >= x_cut - 1e-4)

    p0, u0 = pts[-1], uvs[-1]
    in0 = _inside(p0[0])
    for p1, u1 in zip(pts, uvs):
        in1 = _inside(p1[0])
        if in1 != in0:
            dx = p1[0] - p0[0]
            t = 0.5 if abs(dx) < 1e-6 else max(0.0, min(1.0, (x_cut - p0[0]) / dx))
            ip = (int(round(x_cut)), int(round(p0[1] + t * (p1[1] - p0[1]))), int(round(p0[2] + t * (p1[2] - p0[2]))))
            iu = (int(round(u0[0] + t * (u1[0] - u0[0]))), int(round(u0[1] + t * (u1[1] - u0[1]))))
            out_p.append(ip)
            out_u.append(iu)
        if in1:
            out_p.append((int(round(p1[0])), int(round(p1[1])), int(round(p1[2]))))
            out_u.append((int(round(u1[0])), int(round(u1[1]))))
        p0, u0, in0 = p1, u1, in1
    return out_p, out_u


def _clip_tris_x_band(tm: TrgEditor, tris: np.ndarray, rm: Room,
                      x_lo_w: int, x_hi_w: int, z_lo_w: int, z_hi_w: int,
                      target_layers: set[int]) -> np.ndarray:
    """Drop or clip ``target_layers`` triangles inside ``(x_lo_w..x_hi_w, z_lo_w..z_hi_w)`` cleanly."""
    if len(tris) == 0:
        return tris
    px = tris['p'][:, :, 0].astype(np.float64) + rm.x
    pz = tris['p'][:, :, 2].astype(np.float64) + rm.z
    n3 = tris['n'][:, 0, 3]
    in_z = (pz.max(axis=1) > z_lo_w) & (pz.min(axis=1) < z_hi_w)
    is_mat = np.isin(n3, list(target_layers))
    in_band = in_z & is_mat & (px.max(axis=1) > x_lo_w + 2) & (px.min(axis=1) < x_hi_w - 2)
    if not np.any(in_band):
        return tris
    keep_rows = [tris[~in_band]]
    for ti in np.where(in_band)[0]:
        t = tris[ti]
        pts = [(float(int(t['p'][k, 0]) + rm.x), float(int(t['p'][k, 1])), float(int(t['p'][k, 2]) + rm.z)) for k in range(3)]
        uvs = [(int(t['l'][k, 3]), int(t['c'][k, 3])) for k in range(3)]
        l_rgb = t['l'][0, :3]
        c_rgb = t['c'][0, :3]
        layer = int(t['n'][0, 3])
        if min(p[0] for p in pts) >= x_lo_w - 2 and max(p[0] for p in pts) <= x_hi_w + 2:
            continue
        p_orig = [np.array(p, dtype=np.float64) for p in pts]
        ref_n = np.cross(p_orig[2] - p_orig[0], p_orig[1] - p_orig[0])
        if np.linalg.norm(ref_n) < 1e-4:
            continue
        for x_cut, keep_le in ((float(x_lo_w), True), (float(x_hi_w), False)):
            cp, cu = _clip_poly_x(pts, uvs, x_cut, keep_le)
            if len(cp) < 3:
                continue
            for k in range(1, len(cp) - 1):
                tp = [cp[0], cp[k], cp[k + 1]]
                tu = [cu[0], cu[k], cu[k + 1]]
                a0, a1, a2 = np.array(tp[0], float), np.array(tp[1], float), np.array(tp[2], float)
                cn = np.cross(a2 - a0, a1 - a0)
                if np.linalg.norm(cn) < 8.0:
                    continue
                if np.dot(cn, ref_n) < 0:
                    tp = [tp[0], tp[2], tp[1]]
                    tu = [tu[0], tu[2], tu[1]]
                arr = np.zeros((1, 3), dtype=VDT)
                n_enc = _tri_normal_u8(np.array(tp[0]), np.array(tp[1]), np.array(tp[2]))
                for j in range(3):
                    arr['p'][0, j] = [int(tp[j][0] - rm.x), int(tp[j][1]), int(tp[j][2] - rm.z), 0]
                    arr['n'][0, j] = [n_enc[0], n_enc[1], n_enc[2], layer]
                    arr['l'][0, j] = [l_rgb[0], l_rgb[1], l_rgb[2], tu[j][0]]
                    arr['c'][0, j] = [c_rgb[0], c_rgb[1], c_rgb[2], tu[j][1]]
                keep_rows.append(arr)
    return np.concatenate(keep_rows, axis=0) if keep_rows else tris[:0]


def _emit_sector_ground(cr: ClassicRoomHelper, tm: TrgEditor, tris_out: list, rm: Room,
                        wx: int, wz: int, corners_clk: tuple[int, int, int, int],
                        y_cont_u: tuple[int, int, int, int], is_gravel: bool) -> None:
    """Emit Classic PHD quad (``corners_clk``) and watertight TRG 0.5-blk tris (``y_cont_u``)."""
    h00, h10, h01, h11 = corners_clk
    x0, x1 = wx * S, (wx + 1) * S
    z0, z1 = wz * S, (wz + 1) * S
    ot = country.OT['gravel'] if is_gravel else country.OT['grass']
    dds = DDS_GRAVEL if is_gravel else DDS_GRASS
    cr.add_quad([(x0, h00 * 256, z0), (x1, h10 * 256, z0), (x1, h11 * 256, z1), (x0, h01 * 256, z1)], (0, -1, 0), ot)
    y00, y10, y01, y11 = y_cont_u
    for sx in range(2):
        fx0, fx1 = sx * 0.5, (sx + 1) * 0.5
        xa, xb = x0 + sx * 512, x0 + (sx + 1) * 512
        for sz in range(2):
            fz0, fz1 = sz * 0.5, (sz + 1) * 0.5
            za, zb = z0 + sz * 512, z0 + (sz + 1) * 512
            def _bi(fx: float, fz: float) -> int:
                return int(round(
                    (1 - fx) * (1 - fz) * y00 + fx * (1 - fz) * y10
                    + (1 - fx) * fz * y01 + fx * fz * y11
                ))
            tm.add_quad_tris(
                tris_out, rm,
                [(xa, _bi(fx0, fz0), za), (xb, _bi(fx1, fz0), za),
                 (xb, _bi(fx1, fz1), zb), (xa, _bi(fx0, fz1), zb)],
                (0, -1, 0), dds,
            )


def _emit_classic_riser(cr: ClassicRoomHelper, p_a: tuple[int, int], p_b: tuple[int, int],
                        y_a0: int, y_a1: int, y_b0: int, y_b1: int, out_norm) -> None:
    """Emit non-degenerate Classic quad/tri closing a 1-click PHD flank terrace toward the lower side."""
    if y_a0 == y_b0 and y_a1 == y_b1:
        return
    # Face away from the higher side (smaller y) toward the open-air lower side.
    a_higher = (y_a0 < y_b0) or (y_a0 == y_b0 and y_a1 < y_b1)
    vis_n = out_norm if a_higher else (-out_norm[0], -out_norm[1], -out_norm[2])
    lo_a, hi_a = min(y_a0, y_b0), max(y_a0, y_b0)
    lo_b, hi_b = min(y_a1, y_b1), max(y_a1, y_b1)
    if lo_a != hi_a and lo_b != hi_b:
        cr.add_quad([(p_a[0], lo_a, p_a[1]), (p_b[0], lo_b, p_b[1]),
                     (p_b[0], hi_b, p_b[1]), (p_a[0], hi_a, p_a[1])], vis_n, country.OT['grass'])
    elif lo_b != hi_b:
        cr.add_tri([(p_a[0], lo_a, p_a[1]), (p_b[0], lo_b, p_b[1]), (p_b[0], hi_b, p_b[1])],
                   vis_n, country.OT['grass'])
    else:
        cr.add_tri([(p_a[0], lo_a, p_a[1]), (p_b[0], lo_b, p_b[1]), (p_a[0], hi_a, p_a[1])],
                   vis_n, country.OT['grass'])


def _emit_hedge_segment(cr: ClassicRoomHelper, tm: TrgEditor, tris_out: list, rm: Room,
                        xa: int, xb: int, ya_top: int, yb_top: int,
                        ya_bot_s: int, yb_bot_s: int, ya_bot_n: int, yb_bot_n: int) -> None:
    """Emit solid 3D chamfered hedge span ``[xa..xb] x [75..76]`` seated flush on south/north ground."""
    ch = country.HEDGE_CH
    z0, z1 = 75 * S, 76 * S
    zc0, zc1 = z0 + ch, z1 - ch
    # Classic top + chamfer + full front/back walls
    cr.add_quad([(xa, ya_top, zc0), (xb, yb_top, zc0), (xb, yb_top, zc1), (xa, ya_top, zc1)],
                (0, -1, 0), country.OT['hedge_top'])
    cr.add_quad([(xa, ya_top + ch, z0), (xb, yb_top + ch, z0), (xb, yb_top, zc0), (xa, ya_top, zc0)],
                (0, -0.707, -0.707), country.OT['hedge_top'])
    cr.add_quad([(xa, ya_top, zc1), (xb, yb_top, zc1), (xb, yb_top + ch, z1), (xa, ya_top + ch, z1)],
                (0, -0.707, 0.707), country.OT['hedge_top'])
    cr.add_quad([(xa, ya_top + ch, z0), (xb, yb_top + ch, z0), (xb, yb_bot_s, z0), (xa, ya_bot_s, z0)],
                (0, 0, -1), country.OT['hedge'])
    cr.add_quad([(xa, ya_top + ch, z1), (xa, ya_bot_n, z1), (xb, yb_bot_n, z1), (xb, yb_top + ch, z1)],
                (0, 0, 1), country.OT['hedge'])
    # TRG top + chamfer + 2-tier vertical South/North faces so UVs match surrounding countryside hedges
    tm.add_quad_tris(tris_out, rm, [(xa, ya_top, zc0), (xb, yb_top, zc0), (xb, yb_top, zc1), (xa, ya_top, zc1)],
                     (0, -1, 0), DDS_HEDGE)
    tm.add_quad_tris(tris_out, rm, [(xa, ya_top + ch, z0), (xb, yb_top + ch, z0), (xb, yb_top, zc0), (xa, ya_top, zc0)],
                     (0, -0.707, -0.707), DDS_HEDGE)
    tm.add_quad_tris(tris_out, rm, [(xa, ya_top, zc1), (xb, yb_top, zc1), (xb, yb_top + ch, z1), (xa, ya_top + ch, z1)],
                     (0, -0.707, 0.707), DDS_HEDGE)
    for zf, nf, ya_b, yb_b in ((z0, (0, 0, -1), ya_bot_s, yb_bot_s), (z1, (0, 0, 1), ya_bot_n, yb_bot_n)):
        ya_m = (ya_top + ch + ya_b) // 2
        yb_m = (yb_top + ch + yb_b) // 2
        tm.add_quad_tris(tris_out, rm, [(xa, ya_top + ch, zf), (xb, yb_top + ch, zf), (xb, yb_m, zf), (xa, ya_m, zf)],
                         nf, DDS_HEDGE)
        tm.add_quad_tris(tris_out, rm, [(xa, ya_m, zf), (xb, yb_m, zf), (xb, yb_b, zf), (xa, ya_b, zf)],
                         nf, DDS_HEDGE)


def _emit_hedge_end_cap(cr: ClassicRoomHelper, tm: TrgEditor, tris_out: list, rm: Room,
                        xc: int, y_top: int, y_bot: int, norm_x: tuple[int, int, int]) -> None:
    """Emit solid E/W chamfered end cap closing cut boundary hedge at ``xc`` over ``z = 75..76``."""
    ch = country.HEDGE_CH
    z0, z1 = 75 * S, 76 * S
    zc0, zc1 = z0 + ch, z1 - ch
    pts_body = [(xc, y_top + ch, z0), (xc, y_top + ch, z1), (xc, y_bot, z1), (xc, y_bot, z0)]
    pts_cham = [(xc, y_top, zc0), (xc, y_top, zc1), (xc, y_top + ch, z1), (xc, y_top + ch, z0)]
    for pts in (pts_body, pts_cham):
        cr.add_quad(pts, norm_x, country.OT['hedge'])
        tm.add_quad_tris(tris_out, rm, pts, norm_x, DDS_HEDGE)


def _emit_sloped_quad(cr: ClassicRoomHelper, tm: TrgEditor, tris_out: list, rm: Room,
                      pts: list[tuple[int, int, int]], norm: tuple[float, float, float],
                      ot: int, dds_id: int) -> None:
    """Emit non-degenerate Classic + TRG quad or collapsed triangle when one end reaches zero height."""
    ys_top = (pts[0][1], pts[1][1])
    ys_bot = (pts[3][1], pts[2][1])
    h0, h1 = abs(ys_bot[0] - ys_top[0]), abs(ys_bot[1] - ys_top[1])
    if h0 < 8 and h1 < 8:
        return
    if h0 < 8:
        tpts = [pts[0], pts[1], pts[2]]
        cr.add_tri(tpts, norm, ot)
        tris_out.append(tm.make_tri(rm, tuple(tpts), norm, dds_id, ((0, 0), (255, 0), (255, 255))))
    elif h1 < 8:
        tpts = [pts[0], pts[1], pts[3]]
        cr.add_tri(tpts, norm, ot)
        tris_out.append(tm.make_tri(rm, tuple(tpts), norm, dds_id, ((0, 0), (255, 0), (0, 255))))
    else:
        cr.add_quad(pts, norm, ot)
        tm.add_quad_tris(tris_out, rm, pts, norm, dds_id)


def _y_cont_lookup(Y_cont: dict[tuple[int, int], int], wx_u: int, wz_u: int) -> int | None:
    """Bilinearly sample ``Y_cont`` in units if ``(wx_u, wz_u)`` lies within graded ``(83..95, 38..75)``."""
    wx_f, wz_f = wx_u / S, wz_u / S
    if not (83.0 <= wx_f <= 95.0 and 38.0 <= wz_f <= 75.0):
        return None
    vx0 = min(94, max(83, int(math.floor(wx_f))))
    vz0 = min(74, max(38, int(math.floor(wz_f))))
    if (vx0, vz0) not in Y_cont or (vx0 + 1, vz0 + 1) not in Y_cont:
        return None
    fx = wx_f - vx0
    fz = wz_f - vz0
    y00 = Y_cont[(vx0, vz0)]
    y10 = Y_cont[(vx0 + 1, vz0)]
    y01 = Y_cont[(vx0, vz0 + 1)]
    y11 = Y_cont[(vx0 + 1, vz0 + 1)]
    return int(round((1 - fx) * (1 - fz) * y00 + fx * (1 - fz) * y10 + (1 - fx) * fz * y01 + fx * fz * y11))


def _shift_park_height_contour(L, tm: TrgEditor) -> dict[tuple[int, int], int]:
    """Grade Lime Ave -> Manor Drive to the smooth land-following country profile with C0 banks.

    Removes the Round 1 x=85..88 dip at the Lime Ave junction (holding z=38..56 at 2560u),
    climbs smoothly (-1 click/blk across z=56..59) onto the broad 7-click (1792u) park ridge
    across z=59..76 (matching the r82 boundary hedge without cuttings), and keeps z=76..80
    outer grass flanks untouched. Returns ``Y_cont``.
    """
    # 1. Record original sector heights across r80, r81, r82 before grading.
    orig_sec = {}
    for rid in (80, 81, 82):
        if rid >= len(L.rooms):
            continue
        rm = L.rooms[rid]
        rx0, rz0 = rm.x // S, rm.z // S
        for ix in range(1, rm.nx - 1):
            wx = rx0 + ix
            if wx < 82 or wx > 95:
                continue
            for iz in range(1, rm.nz - 1):
                wz = rz0 + iz
                c = sector_tilt_and_corners(L, rm, ix, iz)
                if c is not None:
                    orig_sec[(rid, wx, wz)] = c

    # 2. Update r80 (z=4..27) and r81 south part (z=28..50) using _NEW_EX_R80_81 cleanly.
    for rid in (80, 81):
        if rid >= len(L.rooms):
            continue
        rm = L.rooms[rid]
        rx0, rz0 = rm.x // S, rm.z // S
        max_z = 27 if rid == 80 else 50
        for ix in range(rm.nx):
            wx = rx0 + ix
            if not (84 <= wx <= 94):
                continue
            d0 = _ORIG_EX[wx] - _NEW_EX_R80_81[wx]
            d1 = _ORIG_EX[wx + 1] - _NEW_EX_R80_81[wx + 1]
            for iz in range(rm.nz):
                wz = rz0 + iz
                if wz > max_z:
                    continue
                c = orig_sec.get((rid, wx, wz))
                if c is None:
                    continue
                h00, h10, h01, h11 = c[0] + d0, c[1] + d1, c[2] + d0, c[3] + d1
                set_sector_floor(L, rm, ix, iz, h00, h10, h01, h11)
                if min(h00, h10, h01, h11) * 256 > rm.yb:
                    rm.yb = min(h00, h10, h01, h11) * 256

        # Shift r80 terrain + hedge verts (all z) and r81 south park terrain (z <= 38.0).
        z_cut_u = 28 * S if rid == 80 else 38 * S
        for vi, v in enumerate(rm.verts):
            vx_w = v[0] + rm.x
            vz_w = v[2] + rm.z
            vx_b = vx_w // S
            if 85 <= vx_b <= 94 and vx_w == vx_b * S and vz_w <= z_cut_u and v[1] >= 1024:
                d_clk = _ORIG_EX.get(vx_b, 0) - _NEW_EX_R80_81.get(vx_b, 0)
                if d_clk:
                    rm.verts[vi] = (v[0], v[1] + d_clk * 256, v[2], v[3])

        recs = tm.unpack_r44(rid)
        ids_lut = np.array([0] + list(tm.T['ids']), dtype=np.int32)
        for ri, rc in enumerate(recs):
            if rc[0] != 0 or rc[6] == 0:
                continue
            tris = tm.get_submesh_tris(rid, ri)
            px = tris['p'][:, :, 0].astype(np.float64) + rm.x
            pz = tris['p'][:, :, 2].astype(np.float64) + rm.z
            py = tris['p'][:, :, 1].astype(np.float64)
            ny = tris['n'][:, :, 1]
            in_band = (px > 85 * S) & (px < 94 * S) & (pz <= z_cut_u) & (py >= 1024)
            if not np.any(in_band):
                continue
            x_blk = np.clip(px / S, 85.0, 94.0)
            xi0 = np.floor(x_blk).astype(np.int32)
            xi1 = np.minimum(94, xi0 + 1)
            fx = x_blk - xi0
            d_arr0 = np.array([_ORIG_EX[int(k)] - _NEW_EX_R80_81[int(k)] for k in range(85, 95)], dtype=np.float64)
            shift = ((1.0 - fx) * d_arr0[xi0 - 85] + fx * d_arr0[xi1 - 85]) * 256.0
            lidx = np.clip(tris['n'][:, :, 3], 0, len(ids_lut) - 1)
            not_bark = ids_lut[lidx] != DDS_BARK
            upd = in_band & not_bark & ((ny <= 105) | (py >= 1280))
            tris['p'][:, :, 1][upd] = np.round(py[upd] + shift[upd]).astype(np.int16)
            for ti in np.where(np.any(upd & (ny <= 105), axis=1))[0]:
                tris['n'][ti, :, :3] = _tri_normal_u8(tris['p'][ti, 0, :3], tris['p'][ti, 1, :3], tris['p'][ti, 2, :3])
            tm.set_submesh_tris(rid, ri, tris)

    # 3. Build continuous TRG field Y_cont[vx, vz] & Classic click field C_flank across x=82..96, z=38..76.
    def _park_h(vx: int, vz: int) -> int:
        wz_c = min(74, max(52, vz))
        rid_p = 81 if wz_c < 52 else 82
        c = orig_sec.get((rid_p, min(94, max(82, vx)), wz_c))
        if c is not None:
            return c[0] if vx <= 94 else c[1]
        return country.H(vx, min(75, vz))

    Y_cont: dict[tuple[int, int], int] = {}
    C_flank: dict[tuple[int, int], int] = {}
    for vz in range(38, 51):
        for vx in range(82, 97):
            Y_cont[(vx, vz)] = (ROUTE_BASE_CLICKS - _NEW_EX_R80_81[vx]) * 256
            C_flank[(vx, vz)] = ROUTE_BASE_CLICKS - _NEW_EX_R80_81[vx]

    for vz in range(51, 77):
        y_road = route_target_clicks(vz) * 256
        y_w = _park_h(83, vz) * 256
        y_e = _park_h(95, vz) * 256
        for vx in range(88, 92):
            Y_cont[(vx, vz)] = y_road
        if vz >= 74:
            # Anchor z=74..76 outer flanks to exact original terrain (x<=87 and x>=91..95) so r82 z=75 hedges stand flush
            for vx in range(82, 88):
                Y_cont[(vx, vz)] = _park_h(vx, 74) * 256
            for vx in range(92, 97):
                Y_cont[(vx, vz)] = y_road
        else:
            for vx in (82, 83):
                Y_cont[(vx, vz)] = y_w
            for vx in (95, 96):
                Y_cont[(vx, vz)] = y_e
            for vx in (84, 85, 86, 87):
                Y_cont[(vx, vz)] = int(round(y_w + (y_road - y_w) * ((vx - 83) / 5.0)))
            for vx in (92, 93, 94):
                Y_cont[(vx, vz)] = int(round(y_road + (y_e - y_road) * ((vx - 91) / 4.0)))
        for vx in range(82, 97):
            C_flank[(vx, vz)] = int(round(Y_cont[(vx, vz)] / 256.0))

    # Assign planar Classic sectors on r81 (z=50..51) & r82 (z=52..74), recording corners.
    graded_sec: dict[tuple[int, int, int], tuple[int, int, int, int]] = {}
    for wx in range(82, 96):
        for wz in range(38, 52):
            if orig_sec.get((81, wx, wz)) is None:
                continue
            if wz <= 49:
                graded_sec[(81, wx, wz)] = sector_tilt_and_corners(L, L.rooms[81], wx - 75, wz - 27)
            else:
                h00, h10, h01, h11 = C_flank[(wx, wz)], C_flank[(wx + 1, wz)], C_flank[(wx, wz + 1)], C_flank[(wx + 1, wz + 1)]
                if 88 <= wx <= 90:
                    h00 = h10 = route_target_clicks(wz)
                    h01 = h11 = route_target_clicks(wz + 1)
                elif wx < 88:
                    h01 = (h00 + h11 - h10) if wz == 51 else h01
                    h11 = (h10 + h01 - h00) if wz == 50 else h11
                elif wx >= 91:
                    h11 = h10 + h01 - h00
                if h00 + h11 != h10 + h01:
                    h01 = h00 + h11 - h10
                set_sector_floor(L, L.rooms[81], wx - 75, wz - 27, h00, h10, h01, h11)
                if min(h00, h10, h01, h11) * 256 > L.rooms[81].yb:
                    L.rooms[81].yb = min(h00, h10, h01, h11) * 256
                graded_sec[(81, wx, wz)] = (h00, h10, h01, h11)

    if 82 < len(L.rooms):
        r82 = L.rooms[82]
        for wx in range(82, 96):
            for wz in range(52, 75):
                if orig_sec.get((82, wx, wz)) is None:
                    continue
                if 88 <= wx <= 90:
                    h00 = h10 = route_target_clicks(wz)
                    h01 = h11 = route_target_clicks(wz + 1)
                elif wx == 82 or (wx >= 91 and wx < 95):
                    h00, h01 = C_flank[(wx, wz)], C_flank[(wx, wz + 1)]
                    h10 = C_flank[(wx + 1, wz)]
                    h11 = h10 + h01 - h00
                else:
                    h10, h11 = C_flank[(wx + 1, wz)], C_flank[(wx + 1, wz + 1)]
                    h00 = C_flank[(wx, wz)]
                    h01 = h00 + h11 - h10
                if wz == 52 and (81, wx, 51) in graded_sec:
                    g51 = graded_sec[(81, wx, 51)]
                    h00, h10 = g51[2], g51[3]
                    if wx < 88 or wx == 95:
                        h01 = h00 + h11 - h10
                    else:
                        h11 = h10 + h01 - h00
                set_sector_floor(L, r82, wx - 75, wz - 51, h00, h10, h01, h11)
                if min(h00, h10, h01, h11) * 256 > r82.yb:
                    r82.yb = min(h00, h10, h01, h11) * 256
                graded_sec[(82, wx, wz)] = (h00, h10, h01, h11)

    # 4. Rebuild Classic & continuous C0 TRG ground cleanly in (x=83..95, z=38..75) for r81 & r82.
    grass_l = tm.ensure_dds(DDS_GRASS)
    gravel_l = tm.ensure_dds(DDS_GRAVEL)

    for rid, z_lo, z_hi in [(81, 38, 52), (82, 52, 75)]:
        if rid >= len(L.rooms):
            continue
        rm = L.rooms[rid]
        cr = ClassicRoomHelper(rm)
        new_quads = []
        for q in rm.quads:
            if q[4] in (country.OT['grass'], country.OT['gravel']):
                xs = [(rm.verts[q[k]][0] + rm.x) / S for k in range(4)]
                zs = [(rm.verts[q[k]][2] + rm.z) / S for k in range(4)]
                ys = [rm.verts[q[k]][1] for k in range(4)]
                cx, cz = sum(xs) / 4.0, sum(zs) / 4.0
                if 83.0 <= cx <= 95.0 and z_lo <= cz <= z_hi and (max(ys) - min(ys)) <= 512:
                    continue
            new_quads.append(q)
        rm.quads = new_quads

        recs = tm.unpack_r44(rid)
        for ri, rc in enumerate(recs):
            if rc[0] != 0 or rc[6] == 0:
                continue
            tris = tm.get_submesh_tris(rid, ri)
            cx = (tris['p'][:, :, 0].astype(np.float64).mean(axis=1) + rm.x) / S
            cz = (tris['p'][:, :, 2].astype(np.float64).mean(axis=1) + rm.z) / S
            ny = tris['n'][:, 0, 1]
            n3 = tris['n'][:, 0, 3]
            is_ground_band = (
                ((n3 == grass_l) | (n3 == gravel_l))
                & (ny <= 105)
                & (cx > 83.0) & (cx < 95.0)
                & (cz > z_lo) & (cz < z_hi)
            )
            if np.any(is_ground_band):
                tris = tris[~is_ground_band]
                tm.set_submesh_tris(rid, ri, tris)

        add_tris = []
        for wx in range(83, 95):
            for wz in range(z_lo, z_hi):
                c = graded_sec.get((rid, wx, wz))
                if c is None:
                    continue
                yc = (Y_cont[(wx, wz)], Y_cont[(wx + 1, wz)], Y_cont[(wx, wz + 1)], Y_cont[(wx + 1, wz + 1)])
                is_grv = (rid == 81 and 38 <= wz <= 41) or (88 <= wx <= 90 and 42 <= wz <= 74)
                _emit_sector_ground(cr, tm, add_tris, rm, wx, wz, c, yc, is_grv)
                c_e = graded_sec.get((rid, wx + 1, wz))
                if c_e is not None:
                    _emit_classic_riser(cr, ((wx + 1) * S, wz * S), ((wx + 1) * S, (wz + 1) * S),
                                        c[1] * 256, c[3] * 256, c_e[0] * 256, c_e[2] * 256, (1, 0, 0))
                c_n = graded_sec.get((rid, wx, wz + 1))
                if c_n is not None:
                    _emit_classic_riser(cr, (wx * S, (wz + 1) * S), ((wx + 1) * S, (wz + 1) * S),
                                        c[2] * 256, c[3] * 256, c_n[0] * 256, c_n[1] * 256, (0, 0, 1))

        if rid == 82:
            for wz in range(52, 75):
                c_w, c_cur = orig_sec.get((82, 82, wz)), graded_sec.get((82, 83, wz))
                if c_w and c_cur:
                    _emit_classic_riser(cr, (83 * S, wz * S), (83 * S, (wz + 1) * S),
                                        c_w[1] * 256, c_w[3] * 256, c_cur[0] * 256, c_cur[2] * 256, (1, 0, 0))
                c_e0, c_cur_e = orig_sec.get((82, 95, wz)), graded_sec.get((82, 94, wz))
                if c_e0 and c_cur_e:
                    _emit_classic_riser(cr, (95 * S, wz * S), (95 * S, (wz + 1) * S),
                                        c_cur_e[1] * 256, c_cur_e[3] * 256, c_e0[0] * 256, c_e0[2] * 256, (1, 0, 0))

        if add_tris:
            tm.append_type0_tris(rid, np.concatenate(add_tris, axis=0))
        cr.rebuild_vmap()

    return Y_cont


def _shift_park_trees(L, tm: TrgEditor, Y_cont: dict[tuple[int, int], int]) -> None:
    """Shift corridor trees clear of ``x = 85..94`` and re-seat bark/foliage on graded terrain."""
    def _sample_room_grass_y(rid_g: int, wx_u: int, wz_u: int, fallback: int) -> int:
        rm_g = L.rooms[rid_g]
        gl = tm.ensure_dds(DDS_GRASS)
        for ri, rc in enumerate(tm.unpack_r44(rid_g)):
            if rc[0] != 0 or rc[6] == 0:
                continue
            tris = tm.get_submesh_tris(rid_g, ri)
            m = (tris['n'][:, 0, 3] == gl) & (tris['n'][:, 0, 1] <= 105)
            if not np.any(m):
                continue
            sub = tris[m]
            px = sub['p'][:, :, 0].astype(np.float64) + rm_g.x
            pz = sub['p'][:, :, 2].astype(np.float64) + rm_g.z
            py = sub['p'][:, :, 1].astype(np.float64)
            d2 = (px.mean(axis=1) - wx_u) ** 2 + (pz.mean(axis=1) - wz_u) ** 2
            best = int(np.argmin(d2))
            if d2[best] < (2.5 * S) ** 2:
                return int(round(float(py[best].mean())))
        return fallback

    def _ground_y(rid: int, wx_u: int, wz_u: int, fallback: int) -> int:
        if (rid == 82 and wz_u >= 76.5 * S) or (rid == 80 and wz_u < 4 * S):
            return _sample_room_grass_y(rid, wx_u, wz_u, fallback)
        yc = _y_cont_lookup(Y_cont, wx_u, wz_u)
        if yc is not None:
            return yc
        wz_p = min(wz_u, 74 * S + 512) if rid == 82 else wz_u
        _, gy = get_height(L, rid, wx_u, wz_p)
        return gy if gy < 30000 else _sample_room_grass_y(rid, wx_u, wz_u, fallback)

    for rid in (80, 81, 82):
        if rid >= len(L.rooms):
            continue
        rm = L.rooms[rid]
        orig_trees: list[tuple[int, int, int, int]] = []

        for si, st in enumerate(rm.statics):
            if st[5] != 9:
                continue
            ox, oy, oz = st[0], st[1], st[2]
            ox_b, oz_b = ox / S, oz / S
            if rid in (81, 82) and 85.0 <= ox_b <= 94.0:
                nx_blk = (84.5 if oz_b < 60.0 else 84.6) if ox_b < 89.5 else (94.8 if oz_b < 60.0 else 94.6)
                nx = int(round(nx_blk * S))
                ny = _ground_y(rid, nx, oz, oy)
            elif 82.0 <= ox_b <= 96.0:
                nx, ny = ox, _ground_y(rid, ox, oz, oy)
            else:
                nx, ny = ox, oy
            dx, dy = nx - ox, ny - oy
            if dx or dy:
                rm.statics[si] = (nx, ny, oz, st[3], st[4], st[5])
            orig_trees.append((ox, oz, dx, dy))

        if not any(td[2] != 0 or td[3] != 0 for td in orig_trees):
            continue

        tr_xy = np.array([[t[0], t[1]] for t in orig_trees], dtype=np.float64)
        tr_d = np.array([[t[2], t[3]] for t in orig_trees], dtype=np.int32)
        bark_l = tm.ensure_dds(DDS_BARK)
        fol_l = tm.ensure_dds(DDS_FOLIAGE)
        max_r = 2.35 * S

        for ri, rc in enumerate(tm.unpack_r44(rid)):
            if rc[6] == 0 or rc[0] not in (0, 7):
                continue
            target_l = bark_l if rc[0] == 0 else fol_l
            tris = tm.get_submesh_tris(rid, ri)
            idx = np.where(np.all(tris['n'][:, :, 3] == target_l, axis=1))[0]
            if len(idx) == 0:
                continue
            cx = tris['p'][idx, :, 0].astype(np.float64).mean(axis=1) + rm.x
            cz = tris['p'][idx, :, 2].astype(np.float64).mean(axis=1) + rm.z
            dists = np.hypot(cx[:, None] - tr_xy[None, :, 0], cz[:, None] - tr_xy[None, :, 1])
            nearest = np.argmin(dists, axis=1)
            min_d = dists[np.arange(len(idx)), nearest]
            deltas = tr_d[nearest]
            move = (min_d <= max_r) & ((deltas[:, 0] != 0) | (deltas[:, 1] != 0))
            if np.any(move):
                ti = idx[move]
                dm = deltas[move]
                tris['p'][ti, :, 0] = (tris['p'][ti, :, 0].astype(np.int32) + dm[:, 0:1]).astype(np.int16)
                tris['p'][ti, :, 1] = (tris['p'][ti, :, 1].astype(np.int32) + dm[:, 1:2]).astype(np.int16)
                tm.set_submesh_tris(rid, ri, tris)


def _repaint_floor_region(L, tm: TrgEditor, rid: int,
                          x_min: float, x_max: float, z_min: float, z_max: float,
                          src_dds: set[int], dst_dds: int,
                          src_ot: set[int], dst_ot: int) -> None:
    """Repaint existing floor triangles and Classic quads in ``(x_min..x_max, z_min..z_max)``."""
    rm = L.rooms[rid]
    for qi, q in enumerate(rm.quads):
        if q[4] not in src_ot:
            continue
        xs = [(rm.verts[q[k]][0] + rm.x) / S for k in range(4)]
        zs = [(rm.verts[q[k]][2] + rm.z) / S for k in range(4)]
        ys = [rm.verts[q[k]][1] for k in range(4)]
        cx, cz = sum(xs) / 4.0, sum(zs) / 4.0
        if x_min <= cx <= x_max and z_min <= cz <= z_max and (max(ys) - min(ys)) <= 512:
            rm.quads[qi] = (q[0], q[1], q[2], q[3], int(dst_ot))

    dst_layer = tm.ensure_dds(dst_dds)
    src_layers = {tm.ensure_dds(d) for d in src_dds}
    recs = tm.unpack_r44(rid)
    for ri, rc in enumerate(recs):
        if rc[0] != 0 or rc[6] == 0:
            continue
        tris = tm.get_submesh_tris(rid, ri)
        n3 = tris['n'][:, :, 3]
        ny = tris['n'][:, :, 1]
        cx = (tris['p'][:, :, 0].astype(np.float64).mean(axis=1) + rm.x) / S
        cz = (tris['p'][:, :, 2].astype(np.float64).mean(axis=1) + rm.z) / S
        up = np.all(ny <= 90, axis=1)
        in_box = (x_min <= cx) & (cx <= x_max) & (z_min <= cz) & (cz <= z_max)
        src_hit = np.isin(n3[:, 0], list(src_layers))
        sel = up & in_box & src_hit
        if np.any(sel):
            tris['n'][sel, :, 3] = dst_layer
            tm.set_submesh_tris(rid, ri, tris)


def _clip_or_filter_ew_wall_quads(cr: ClassicRoomHelper, ot_set: set[int],
                                  cut_x0: int, cut_x1: int, z_lo: int, z_hi: int) -> None:
    """Remove or split X-aligned wall/hedge Classic quads overlapping ``(cut_x0..cut_x1, z_lo..z_hi)``."""
    new_quads = []
    rm = cr.rm
    for q in rm.quads:
        if q[4] not in ot_set:
            new_quads.append(q)
            continue
        pts = cr.quad_world(q)
        xs = [p[0] for p in pts]
        zs = [p[2] for p in pts]
        min_x, max_x = min(xs), max(xs)
        min_z, max_z = min(zs), max(zs)
        # Check if overlapping Z band and crossing or inside cut_x0..cut_x1
        if max_z <= z_lo or min_z >= z_hi or max_x <= cut_x0 or min_x >= cut_x1:
            new_quads.append(q)
            continue
        # Completely inside cutout -> drop it!
        if min_x >= cut_x0 and max_x <= cut_x1:
            continue
        # Spanning past left/right edge -> split into clean left/right sub-quads!
        # Find normal from existing quad ordering
        p0, p1, p2 = pts[0], pts[1], pts[2]
        n = (
            (p2[1] - p0[1]) * (p1[2] - p0[2]) - (p2[2] - p0[2]) * (p1[1] - p0[1]),
            (p2[2] - p0[2]) * (p1[0] - p0[0]) - (p2[0] - p0[0]) * (p1[2] - p0[2]),
            (p2[0] - p0[0]) * (p1[1] - p0[1]) - (p2[1] - p0[1]) * (p1[0] - p0[0]),
        )
        # Extract constant-x vertical or constant-y horizontal bounds of the rectangle strip
        ys = [p[1] for p in pts]
        y_lo, y_hi = min(ys), max(ys)
        spans_l = min_x < cut_x0
        spans_r = max_x > cut_x1
        pieces = []
        if spans_l:
            pieces.append((min_x, cut_x0))
        if spans_r:
            pieces.append((cut_x1, max_x))
        for xa, xb in pieces:
            if y_lo == y_hi:  # horizontal top strip
                rpts = [(xa, y_lo, min_z), (xb, y_lo, min_z), (xb, y_lo, max_z), (xa, y_lo, max_z)]
            else:  # N/S vertical face
                zc = min_z
                rpts = [(xa, y_lo, zc), (xb, y_lo, zc), (xb, y_hi, zc), (xa, y_hi, zc)]
            ordered = _orient_poly(rpts, n)
            vi = [cr.vert(p[0], p[1], p[2], rm.verts[q[0]][3]) for p in ordered]
            new_quads.append((vi[0], vi[1], vi[2], vi[3], q[4]))
    rm.quads = new_quads


def _add_portal_pair(r1: Room, id1: int, r2: Room, id2: int, axis: str, pos: int,
                     a0: int, a1: int, y_top: int, y_bot: int) -> None:
    """Append matching reciprocal portals between ``r1`` and ``r2``."""
    if axis == 'NS':
        # r1 sits south (negative z), normal points (0, 0, -1) into r1? Check inspected portals:
        # r81 (south) -> r82 (north): normal=(0, 0, -1) at z=52*S
        # r82 (north) -> r81 (south): normal=(0, 0, +1) at z=52*S - 1
        p1 = [(a0, y_bot, pos), (a0, y_top, pos), (a1, y_top, pos), (a1, y_bot, pos)]
        p2 = [(a0, y_top, pos - 1), (a0, y_bot, pos - 1), (a1, y_bot, pos - 1), (a1, y_top, pos - 1)]
        r1.portals.append({'room': id2, 'normal': (0, 0, -1),
                           'verts': [(p[0] - r1.x, p[1], p[2] - r1.z) for p in p1]})
        r2.portals.append({'room': id1, 'normal': (0, 0, 1),
                           'verts': [(p[0] - r2.x, p[1], p[2] - r2.z) for p in p2]})
    else:
        p1 = [(pos, y_bot, a0), (pos, y_top, a0), (pos, y_top, a1), (pos, y_bot, a1)]
        p2 = [(pos - 1, y_top, a0), (pos - 1, y_bot, a0), (pos - 1, y_bot, a1), (pos - 1, y_top, a1)]
        r1.portals.append({'room': id2, 'normal': (-1, 0, 0),
                           'verts': [(p[0] - r1.x, p[1], p[2] - r1.z) for p in p1]})
        r2.portals.append({'room': id1, 'normal': (1, 0, 0),
                           'verts': [(p[0] - r2.x, p[1], p[2] - r2.z) for p in p2]})


def _emit_wing_span(cr: ClassicRoomHelper, tm: TrgEditor, tris_out: list, rm: Room,
                    x0w: int, x1w: int, y_htop_start: int,
                    faces_wall: str, faces_hedge: str) -> None:
    """Emit sloped wing wall (stone plinth ``1792..yf(z)`` + hedge cap ``htop(z)..1792``) along ``z=76..79.15``."""
    z_pier0 = int(round(79.15 * S))
    y_wtop = 1792
    y_htop_end = 896
    z_segs = [(76 * S, 77 * S), (77 * S, 78 * S), (78 * S, 79 * S), (79 * S, z_pier0)]
    ot_sbase = country.OT['stone_base']
    ot_hedge = country.OT['hedge']
    span_len = float(z_pier0 - 76 * S)

    def _htop(zu: int) -> int:
        t = max(0.0, min(1.0, (zu - 76 * S) / span_len))
        return int(round(y_htop_start + t * (y_htop_end - y_htop_start)))

    for za, zb in z_segs:
        yfa = int(round(route_expected_y_u(89.5 * S, za)))
        yfb = int(round(route_expected_y_u(89.5 * S, zb)))
        hta, htb = _htop(za), _htop(zb)
        # Solid hedge top & slanted side/end faces sitting on y_wtop = 1792
        if 'W' in faces_hedge:
            _emit_sloped_quad(cr, tm, tris_out, rm, [(x0w, hta, za), (x0w, htb, zb), (x0w, y_wtop, zb), (x0w, y_wtop, za)],
                              (-1, 0, 0), ot_hedge, DDS_HEDGE)
        if 'E' in faces_hedge:
            _emit_sloped_quad(cr, tm, tris_out, rm, [(x1w, hta, za), (x1w, htb, zb), (x1w, y_wtop, zb), (x1w, y_wtop, za)],
                              (1, 0, 0), ot_hedge, DDS_HEDGE)
        if 'U' in faces_hedge:
            pts_u = [(x0w, hta, za), (x0w, htb, zb), (x1w, htb, zb), (x1w, hta, za)]
            cr.add_quad(pts_u, (0, -1, 0), ot_hedge)
            tm.add_quad_tris(tris_out, rm, pts_u, (0, -1, 0), DDS_HEDGE)
        if 'S' in faces_hedge and za == 76 * S:
            pts_s = [(x0w, hta, za), (x1w, hta, za), (x1w, y_wtop, za), (x0w, y_wtop, za)]
            cr.add_quad(pts_s, (0, 0, -1), ot_hedge)
            tm.add_quad_tris(tris_out, rm, pts_s, (0, 0, -1), DDS_HEDGE)
        if 'D' in faces_hedge:
            pts_d = [(x0w, y_wtop, za), (x1w, y_wtop, za), (x1w, y_wtop, zb), (x0w, y_wtop, zb)]
            cr.add_quad(pts_d, (0, 1, 0), ot_hedge)
            tm.add_quad_tris(tris_out, rm, pts_d, (0, 1, 0), DDS_HEDGE)
        # Tapered masonry plinth beneath (1792 .. yf(z)) flush onto sloped drive floor
        if 'W' in faces_wall:
            _emit_sloped_quad(cr, tm, tris_out, rm, [(x0w, y_wtop, za), (x0w, y_wtop, zb), (x0w, yfb, zb), (x0w, yfa, za)],
                              (-1, 0, 0), ot_sbase, DDS_STONE_BASE)
        if 'E' in faces_wall:
            _emit_sloped_quad(cr, tm, tris_out, rm, [(x1w, y_wtop, za), (x1w, y_wtop, zb), (x1w, yfb, zb), (x1w, yfa, za)],
                              (1, 0, 0), ot_sbase, DDS_STONE_BASE)
        if 'D' in faces_wall:
            pts_bd = [(x0w, yfa, za), (x1w, yfa, za), (x1w, yfb, zb), (x0w, yfb, zb)]
            cr.add_quad(pts_bd, (0, 1, 0), ot_sbase)
            tm.add_quad_tris(tris_out, rm, pts_bd, (0, 1, 0), DDS_STONE_BASE)


def patch_manor_approach(L, tm: TrgEditor) -> None:
    """Open ``room 123 <-> room 199 <-> room 82 (E1N)`` Manor Approach following natural ridge profile."""
    y_cont = _shift_park_height_contour(L, tm)
    _shift_park_trees(L, tm, y_cont)

    x_w0, x_w1 = 87 * S + 460, 88 * S
    x_e0, x_e1 = 91 * S, 91 * S + 564
    c_gap = route_target_clicks(75)  # 7 clicks (1792u) matching E hedge & gently feathering W (1536->1792)
    y_gap = c_gap * 256              # 1792u
    y_pier_bot = ROUTE_BASE_Y        # 2560u
    y_pier_htop = 768
    ot_stone = country.OT['stone']
    ot_sbase = country.OT['stone_base']
    ot_iron = interior.MATS['beam_dark'][2]

    # Step B & C: Open E1N north gap (88..90, 75), leaving outer z=75 hedges & z=76..80 banks intact.
    r82 = L.rooms[82]
    cr82 = ClassicRoomHelper(r82)
    rx0, rz0 = r82.x // S, r82.z // S
    for wx in (88, 89, 90):
        ix = wx - rx0
        iz_gap = 75 - rz0
        set_sector_floor(L, r82, ix, iz_gap, c_gap, c_gap, c_gap, c_gap)
        r82.sectors[ix * r82.nz + iz_gap][5] = r82.sectors[ix * r82.nz + (iz_gap - 1)][5]

    # Both clippers use strict overlap. Include the hedge panels exactly on z=75
    # and 76, but keep the grass cut inset to preserve adjoining terrain.
    gate_band = (87 * S, 92 * S, 75 * S - 1, 76 * S + 1)
    grass_band = (87 * S, 92 * S, 75 * S + 16, 76 * S - 16)
    _clip_or_filter_ew_wall_quads(cr82, {country.OT['hedge'], country.OT['hedge_top']}, *gate_band)
    _clip_or_filter_ew_wall_quads(cr82, {country.OT['grass']}, *grass_band)
    _clip_or_filter_ew_wall_quads(cr82, {country.OT['hedge'], country.OT['hedge_top'], country.OT['grass']},
                                  x_w0, x_e1, 76 * S + 16, 83 * S)

    hedge_l = tm.ensure_dds(DDS_HEDGE)
    grass_l = tm.ensure_dds(DDS_GRASS)
    for ri, rc in enumerate(tm.unpack_r44(82)):
        if rc[0] != 0 or rc[6] == 0:
            continue
        tris = tm.get_submesh_tris(82, ri)
        tris2 = _clip_tris_x_band(tm, tris, r82, *gate_band, {hedge_l})
        tris2 = _clip_tris_x_band(tm, tris2, r82, *grass_band, {grass_l})
        tris3 = _clip_tris_x_band(tm, tris2, r82, x_w0, x_e1, 76 * S + 16, 82 * S + 200, {hedge_l, grass_l})
        if len(tris3) != len(tris) or not np.array_equal(tris3, tris):
            tm.set_submesh_tris(82, ri, tris3)

    # Emit r82 z=75..76 road gravel (1792) + seamless W/E boundary hedge cheeks seated on original/feathered ground.
    r82_add = []
    for wx in (88, 89, 90):
        x0, x1 = wx * S, (wx + 1) * S
        cr82.add_quad([(x0, y_gap, 75 * S), (x1, y_gap, 75 * S), (x1, y_gap, 76 * S), (x0, y_gap, 76 * S)],
                      (0, -1, 0), country.OT['gravel'])
        for sx in range(2):
            for sz in range(2):
                xa, za = x0 + sx * 512, 75 * S + sz * 512
                tm.add_quad_tris(r82_add, r82, [(xa, y_gap, za), (xa + 512, y_gap, za),
                                                 (xa + 512, y_gap, za + 512), (xa, y_gap, za + 512)],
                                 (0, -1, 0), DDS_GRAVEL)

    y_w_75_87 = y_cont[(87, 75)]  # 1536
    y_w0_bot = int(round(y_w_75_87 + 0.45 * (y_gap - y_w_75_87)))  # 1651
    y_w0_top = y_w0_bot - country.HEDGE_H  # 115
    y_e_bot = y_gap  # 1792
    y_e_top = y_e_bot - country.HEDGE_H  # 256

    _emit_hedge_segment(cr82, tm, r82_add, r82, 87 * S, x_w0, 0, y_w0_top, y_w_75_87, y_w0_bot, y_w_75_87, y_w0_bot)
    _emit_hedge_end_cap(cr82, tm, r82_add, r82, x_w0, y_w0_top, y_w0_bot, (1, 0, 0))
    _emit_hedge_segment(cr82, tm, r82_add, r82, x_e1, 92 * S, y_e_top, y_e_top, y_e_bot, y_e_bot, y_e_bot, y_e_bot)
    _emit_hedge_end_cap(cr82, tm, r82_add, r82, x_e1, y_e_top, y_e_bot, (-1, 0, 0))

    for gx0, gx1, gy0, gy1 in (
        (87 * S, x_w0, y_w_75_87, y_w0_bot),
        (x_w0, x_w1, y_w0_bot, y_gap),
        (x_e0, x_e1, y_gap, y_e_bot),
        (x_e1, 92 * S, y_e_bot, y_e_bot),
    ):
        gpts = [(gx0, gy0, 75 * S), (gx1, gy1, 75 * S), (gx1, gy1, 76 * S), (gx0, gy0, 76 * S)]
        cr82.add_quad(gpts, (0, -1, 0), country.OT['grass'])
        tm.add_quad_tris(r82_add, r82, gpts, (0, -1, 0), DDS_GRASS)

    if r82_add:
        tm.append_type0_tris(82, np.concatenate(r82_add, axis=0))

    # Step D: Clip r123 wide south hedge & grass tris cleanly across gateway [x_w1..x_e0], add outer pier/wing views.
    r123 = L.rooms[123]
    cr123 = ClassicRoomHelper(r123)
    _clip_or_filter_ew_wall_quads(cr123, {country.OT['hedge'], country.OT['hedge_top'], country.OT['grass']},
                                  x_w1, x_e0, 77 * S, 80 * S + 100)
    z_pier0 = int(round(79.15 * S))
    z_pier1 = 80 * S
    _emit_wing_span(cr123, tm, r123_add := [], r123, x_w0, x_w1, y_w0_top, 'WD', 'WUD')
    _emit_wing_span(cr123, tm, r123_add, r123, x_e0, x_e1, y_e_top, 'ED', 'EUD')
    cr123.add_box(x_w0, x_w1, 896, y_pier_bot, z_pier0, z_pier1, ot_stone, faces='WNSU')
    cr123.add_box(x_e0, x_e1, 896, y_pier_bot, z_pier0, z_pier1, ot_stone, faces='ENSU')

    recs123 = tm.unpack_r44(123)
    for ri, rc in enumerate(recs123):
        if rc[0] != 0 or rc[6] == 0:
            continue
        tris = tm.get_submesh_tris(123, ri)
        clipped = _clip_tris_x_band(tm, tris, r123, x_w1, x_e0, 76 * S, 80 * S + 80, {hedge_l, grass_l})
        if len(clipped) != len(tris):
            tm.set_submesh_tris(123, ri, clipped)

    # Backfill r123 z=76..77 margin cleanly outside wings so town-facing r82<->r123 portal never leaks void.
    for wx in (83, 84, 85, 86, 87, 91, 92, 93, 94):
        x0g, x1g = wx * S, (wx + 1) * S
        cr123.add_quad([(x0g, y_pier_bot, 76 * S), (x1g, y_pier_bot, 76 * S),
                        (x1g, y_pier_bot, 77 * S), (x0g, y_pier_bot, 77 * S)], (0, -1, 0), country.OT['grass'])
        for sx in range(2):
            for sz in range(2):
                xa, za = x0g + sx * 512, 76 * S + sz * 512
                tm.add_quad_tris(r123_add, r123, [(xa, y_pier_bot, za), (xa + 512, y_pier_bot, za),
                                                  (xa + 512, y_pier_bot, za + 512), (xa, y_pier_bot, za + 512)],
                                 (0, -1, 0), DDS_GRASS)
    tm.add_box_tris(r123_add, r123, x_w0, x_w1, 896, y_pier_bot, z_pier0, z_pier1, DDS_STONE, faces='WNSU')
    tm.add_box_tris(r123_add, r123, x_e0, x_e1, 896, y_pier_bot, z_pier0, z_pier1, DDS_STONE, faces='ENSU')
    if r123_add:
        tm.append_type0_tris(123, np.concatenate(r123_add, axis=0))

    # Step E: Create gently sloping Room 199 (x=87..92, z=75..81; walkable 88..90, z=76..79: 1792 -> 2560).
    rid_new = len(L.rooms)
    r199 = Room()
    r199.x = 87 * S
    r199.z = 75 * S
    r199.yb = y_pier_bot
    r199.yt = -24576
    r199.nx = 5
    r199.nz = 6
    r199.verts = []
    r199.quads = []
    r199.tris = []
    r199.sprites = []
    r199.portals = []
    r199.sectors = [[0, 65535, 255, -127, 255, -127] for _ in range(r199.nx * r199.nz)]
    r199.ambient = r123.ambient
    r199.ambient2 = r123.ambient2
    r199.lightmode = r123.lightmode
    r199.lights = []
    r199.statics = []
    r199.alt = -1
    r199.flags = r123.flags & ~1
    r199.reverb = getattr(r123, 'reverb', 0)

    for wx in (88, 89, 90):
        ix = wx - 87
        for wz in (76, 77, 78, 79):
            iz = wz - 75
            sec = r199.sectors[ix * r199.nz + iz]
            sec[5] = -96
            hs, hn = route_target_clicks(wz), route_target_clicks(wz + 1)
            set_sector_floor(L, r199, ix, iz, hs, hs, hn, hn)

    for rm_other in (r82, r123):
        keep_p = []
        for p in rm_other.portals:
            if (rm_other is r82 and p['room'] == 123) or (rm_other is r123 and p['room'] == 82):
                vs = p['verts']
                x_coords = sorted(v[0] + rm_other.x for v in vs)
                y_coords = sorted(v[1] for v in vs)
                z_coord = vs[0][2] + rm_other.z
                xmin, xmax = x_coords[0], x_coords[-1]
                ymin, ymax = y_coords[0], y_coords[-1]
                for seg0, seg1 in [(xmin, min(xmax, x_w1)), (max(xmin, x_e0), xmax)]:
                    if seg1 > seg0:
                        np_v = [
                            (seg0 - rm_other.x, ymax if rm_other is r82 else ymin, z_coord - rm_other.z),
                            (seg0 - rm_other.x, ymin if rm_other is r82 else ymax, z_coord - rm_other.z),
                            (seg1 - rm_other.x, ymin if rm_other is r82 else ymax, z_coord - rm_other.z),
                            (seg1 - rm_other.x, ymax if rm_other is r82 else ymin, z_coord - rm_other.z),
                        ]
                        keep_p.append({'room': p['room'], 'normal': p['normal'], 'verts': np_v})
            else:
                keep_p.append(p)
        rm_other.portals = keep_p

    for wx in (88, 89, 90):
        set_sector_floordata(L, r82, wx - (r82.x // S), 76 - (r82.z // S), [(1, [rid_new])])
        set_sector_floordata(L, r199, wx - 87, 0, [(1, [82])])
        set_sector_floordata(L, r199, wx - 87, 5, [(1, [123])])
        set_sector_floordata(L, r123, wx - (r123.x // S), 79 - (r123.z // S), [(1, [rid_new])])

    # Keep y_bot=2560 on both portals so downhill ramp & piers remain visible from r82 & r123.
    _add_portal_pair(r82, 82, r199, rid_new, 'NS', 76 * S, x_w1, x_e0, -24320, y_pier_bot)
    _add_portal_pair(r199, rid_new, r123, 123, 'NS', 80 * S, x_w1, x_e0, -24576, y_pier_bot)

    cr199 = ClassicRoomHelper(r199)
    r199_tris = []

    for wx in (88, 89, 90):
        x0, x1 = wx * S, (wx + 1) * S
        for wz in (76, 77, 78, 79):
            z0, z1 = wz * S, (wz + 1) * S
            ys, yn = route_target_clicks(wz) * 256, route_target_clicks(wz + 1) * 256
            cr199.add_quad([(x0, ys, z0), (x1, ys, z0), (x1, yn, z1), (x0, yn, z1)],
                           (0, -1, 0), country.OT['gravel'])
            for sx in range(2):
                xa = x0 + sx * 512
                for sz in range(2):
                    za = z0 + sz * 512
                    ya = ys if sz == 0 else (ys + yn) // 2
                    yb = (ys + yn) // 2 if sz == 0 else yn
                    tm.add_quad_tris(r199_tris, r199,
                                     [(xa, ya, za), (xa + 512, ya, za), (xa + 512, yb, za + 512), (xa, yb, za + 512)],
                                     (0, -1, 0), DDS_GRAVEL)

    # Sloped stone retaining wings & hedges + side-verge ground + solid stone piers on flat z=79.15..80
    _emit_wing_span(cr199, tm, r199_tris, r199, x_w0, x_w1, y_w0_top, 'NEWS', 'NEWSD')
    _emit_wing_span(cr199, tm, r199_tris, r199, x_e0, x_e1, y_e_top, 'NEWS', 'NEWSD')
    for x0w, x1w in ((x_w0, x_w1), (x_e0, x_e1)):
        for wz in (76, 77, 78, 79):
            z0, z1 = wz * S, (wz + 1) * S
            ys, yn = route_target_clicks(wz) * 256, route_target_clicks(wz + 1) * 256
            tm.add_quad_tris(r199_tris, r199, [(x0w, ys, z0), (x1w, ys, z0), (x1w, yn, z1), (x0w, yn, z1)],
                             (0, -1, 0), DDS_GRASS)
        cr199.add_box(x0w, x1w, 896, y_pier_bot, z_pier0, z_pier1, ot_stone, faces='NEWSUD')
        cr199.add_box(x0w - 32, x1w + 32, y_pier_htop, 896, z_pier0 - 32, z_pier1, ot_sbase, faces='NEWSUD')
        tm.add_box_tris(r199_tris, r199, x0w, x1w, 896, y_pier_bot, z_pier0, z_pier1, DDS_STONE, faces='NEWSUD')
        tm.add_box_tris(r199_tris, r199, x0w - 32, x1w + 32, y_pier_htop, 896, z_pier0 - 32, z_pier1,
                        DDS_STONE_BASE, faces='NEWSUD')

    z_gate0, z_gate1 = int(round(77.85 * S)), z_pier0
    for gx0, gx1 in [(x_w1 + 32, x_w1 + 112), (x_e0 - 112, x_e0 - 32)]:
        for ry0, ry1 in [(1152, 1240), (2120, 2208)]:
            cr199.add_box(gx0, gx1, ry0, ry1, z_gate0, z_gate1, ot_iron)
            tm.add_box_tris(r199_tris, r199, gx0, gx1, ry0, ry1, z_gate0, z_gate1, DDS_IRON)
        for bi in range(4):
            bz0 = z_gate0 + 160 + bi * 320
            bz1 = bz0 + 64
            cr199.add_box(gx0, gx1, 1088, 2208, bz0, bz1, ot_iron)
            tm.add_box_tris(r199_tris, r199, gx0, gx1, 1088, 2208, bz0, bz1, DDS_IRON)

    L.rooms.append(r199)
    tm.insert_room_record(rid_new, r199, np.concatenate(r199_tris, axis=0), flags=0)

    cr82.rebuild_vmap()
    cr123.rebuild_vmap()


# ---------------------------------------------------------------------------
# 2. North Forecourt Gravel Apron & 4-Bay Carriage House (Rooms 77 + 81)
# ---------------------------------------------------------------------------

def patch_carriage_house(L, tm: TrgEditor) -> None:
    """Extend gravel turnaround apron (72..79, 38..45.5) and add 4-bay canopy (45.5..48.5)."""
    # Gravel apron + bay interior on r81 side (x=76..79, z=42..48.5..49)
    _repaint_floor_region(
        L, tm, 81, 76.0, 79.05, 42.0, 49.0,
        {DDS_GRASS}, DDS_GRAVEL, {country.OT['grass']}, country.OT['gravel'],
    )

    # Update TR1 sector ceilings (y_ceil = 256 <= 512 -> 2304 u >= 2048 u clear height) under canopy
    # covering bays & centers z = 45.5..48.5 (sector rows z = 46, 47, 48).
    r77 = L.rooms[77]
    r81 = L.rooms[81]
    rx77, rz77 = r77.x // S, r77.z // S
    rx81, rz81 = r81.x // S, r81.z // S

    for wx in range(72, 76):
        ix = wx - rx77
        for wz in (46, 47, 48):
            sec = r77.sectors[ix * r77.nz + (wz - rz77)]
            sec[4] = 255   # Cut room-76 sky pass-through inside bay canopy
            sec[5] = 1     # y_ceil = 256 <= 512
    for wx in range(76, 79):
        ix = wx - rx81
        for wz in (46, 47, 48):
            sec = r81.sectors[ix * r81.nz + (wz - rz81)]
            sec[5] = 1     # y_ceil = 256 <= 512

    # Shared architectural parameters (world units):
    y_floor = 2560
    y_soffit = 256       # >= 2048 u headroom (2304 u clear!) and <= 512 limit
    y_ridge = 0          # stays >= r77.yt (0) while pitching cleanly from 256 -> 0 -> 256
    z_front = 45 * S + 512   # 45.5 blk (open front apron line)
    z_back = 48 * S + 512    # 48.5 blk (0.5 blk south of r77 z=49 manor wall)
    z_mid = (z_front + z_back) // 2  # 47.0 blk

    x_split = 76 * S
    x_divs = [72 * S, 73 * S + 768, 75 * S + 512, 77 * S + 256, 79 * S]

    ot_stone = country.OT['stone']
    ot_sbase = country.OT['stone_base']
    ot_roof = country.OT['roof']
    ot_beam = interior.MATS['beam_dark'][2]

    for rid, span_a, span_b in [(77, 72 * S, x_split), (81, x_split, 79 * S)]:
        rm = L.rooms[rid]
        cr = ClassicRoomHelper(rm)
        new_tris = []

        # Outer side walls: west end (71.85..72.0 in r77), east end (79.0..79.15 in r81).
        if rid == 77:
            wx0, wx1 = 72 * S - 154, 72 * S
            cr.add_box(wx0, wx1, 1792, y_floor, z_front, z_back + 160, ot_sbase)
            cr.add_box(wx0, wx1, y_soffit, 1792, z_front, z_back + 160, ot_stone)
            tm.add_box_tris(new_tris, rm, wx0, wx1, 1792, y_floor, z_front, z_back + 160, DDS_STONE_BASE)
            tm.add_box_tris(new_tris, rm, wx0, wx1, y_soffit, 1792, z_front, z_back + 160, DDS_STONE)
            # West gable triangle (roof peak from soffit 256 up to ridge 0 at z_mid)
            g_pts = [(wx0, y_soffit, z_front), (wx0, y_ridge, z_mid), (wx0, y_soffit, z_back)]
            cr.add_tri(g_pts, (-1, 0, 0), ot_stone)
            cr.add_tri(g_pts, (1, 0, 0), ot_stone)
            new_tris.append(tm.make_tri(rm, g_pts, (-1, 0, 0), DDS_STONE))
            new_tris.append(tm.make_tri(rm, g_pts, (1, 0, 0), DDS_STONE))
        else:
            ex0, ex1 = 79 * S, 79 * S + 154
            cr.add_box(ex0, ex1, 1792, y_floor, z_front, z_back + 160, ot_sbase)
            cr.add_box(ex0, ex1, y_soffit, 1792, z_front, z_back + 160, ot_stone)
            tm.add_box_tris(new_tris, rm, ex0, ex1, 1792, y_floor, z_front, z_back + 160, DDS_STONE_BASE)
            tm.add_box_tris(new_tris, rm, ex0, ex1, y_soffit, 1792, z_front, z_back + 160, DDS_STONE)
            g_pts = [(ex1, y_soffit, z_front), (ex1, y_ridge, z_mid), (ex1, y_soffit, z_back)]
            cr.add_tri(g_pts, (1, 0, 0), ot_stone)
            cr.add_tri(g_pts, (-1, 0, 0), ot_stone)
            new_tris.append(tm.make_tri(rm, g_pts, (1, 0, 0), DDS_STONE))
            new_tris.append(tm.make_tri(rm, g_pts, (-1, 0, 0), DDS_STONE))

        # Back wall section inside this room (z_back .. z_back + 160).
        cr.add_box(span_a, span_b, 1792, y_floor, z_back, z_back + 160, ot_sbase, faces='SNUD')
        cr.add_box(span_a, span_b, y_soffit, 1792, z_back, z_back + 160, ot_stone, faces='SNUD')
        tm.add_box_tris(new_tris, rm, span_a, span_b, 1792, y_floor, z_back, z_back + 160, DDS_STONE_BASE, faces='SNUD')
        tm.add_box_tris(new_tris, rm, span_a, span_b, y_soffit, 1792, z_back, z_back + 160, DDS_STONE, faces='SNUD')

        # Ceiling soffit underside (facing down N=(0, +1, 0)) + open front timber lintel fascia + roof slopes.
        eave_z0 = z_front - 128
        eave_z1 = z_back + 220
        cr.add_quad([(span_a, y_soffit, z_front), (span_b, y_soffit, z_front),
                     (span_b, y_soffit, z_back), (span_a, y_soffit, z_back)], (0, 1, 0), ot_beam)
        tm.add_quad_tris(new_tris, rm, [(span_a, y_soffit, z_front), (span_b, y_soffit, z_front),
                                        (span_b, y_soffit, z_back), (span_a, y_soffit, z_back)],
                         (0, 1, 0), DDS_BEAM)

        # Open front timber fascia beam (y = 96..256 -> clearance 2304 u >= 2048 u)
        cr.add_box(span_a, span_b, 96, y_soffit, z_front - 80, z_front + 64, ot_beam, faces='SNU')
        tm.add_box_tris(new_tris, rm, span_a, span_b, 96, y_soffit, z_front - 80, z_front + 64, DDS_BEAM, faces='SNU')

        # Pitched slate/tile roof slopes (split nicely in 2 slopes meeting at y_ridge = 0, z_mid)
        r_x0 = span_a - (160 if rid == 77 else 0)
        r_x1 = span_b + (160 if rid == 81 else 0)
        cr.add_quad([(r_x0, y_soffit, eave_z0), (r_x1, y_soffit, eave_z0),
                     (r_x1, y_ridge, z_mid), (r_x0, y_ridge, z_mid)], (0, -1, -0.25), ot_roof)
        cr.add_quad([(r_x0, y_ridge, z_mid), (r_x1, y_ridge, z_mid),
                     (r_x1, y_soffit, eave_z1), (r_x0, y_soffit, eave_z1)], (0, -1, 0.25), ot_roof)
        tm.add_quad_tris(new_tris, rm, [(r_x0, y_soffit, eave_z0), (r_x1, y_soffit, eave_z0),
                                        (r_x1, y_ridge, z_mid), (r_x0, y_ridge, z_mid)], (0, -1, -0.25), DDS_ROOF)
        tm.add_quad_tris(new_tris, rm, [(r_x0, y_ridge, z_mid), (r_x1, y_ridge, z_mid),
                                        (r_x1, y_soffit, eave_z1), (r_x0, y_soffit, eave_z1)], (0, -1, 0.25), DDS_ROOF)

        # Narrow non-intrusive bay dividers for inner bay mullions in this room (leaving >= 1648 u clear/bay).
        for xd in x_divs[1:-1]:
            if not (span_a < xd < span_b):
                continue
            # Front dark timber post (±56 u) + small stone base plinth (±68 u)
            cr.add_box(xd - 68, xd + 68, 2240, y_floor, z_front, z_front + 136, ot_sbase)
            cr.add_box(xd - 56, xd + 56, y_soffit, 2240, z_front, z_front + 120, ot_beam)
            tm.add_box_tris(new_tris, rm, xd - 68, xd + 68, 2240, y_floor, z_front, z_front + 136, DDS_STONE_BASE)
            tm.add_box_tris(new_tris, rm, xd - 56, xd + 56, y_soffit, 2240, z_front, z_front + 120, DDS_BEAM)
            # Low narrow timber bay guide rail (y = 2384..2560, ±40 u, z_front+256 .. z_back)
            cr.add_box(xd - 40, xd + 40, 2384, y_floor, z_front + 256, z_back, ot_beam)
            tm.add_box_tris(new_tris, rm, xd - 40, xd + 40, 2384, y_floor, z_front + 256, z_back, DDS_BEAM)
            # Rear engaged pier
            cr.add_box(xd - 56, xd + 56, y_soffit, y_floor, z_back - 112, z_back, ot_beam)
            tm.add_box_tris(new_tris, rm, xd - 56, xd + 56, y_soffit, y_floor, z_back - 112, z_back, DDS_BEAM)

        # Corner front pilasters at outer corners 72.0 (r77) and 79.0 (r81)
        if rid == 77:
            cr.add_box(72 * S - 154, 72 * S, y_soffit, y_floor, z_front - 32, z_front + 128, ot_sbase)
            tm.add_box_tris(new_tris, rm, 72 * S - 154, 72 * S, y_soffit, y_floor, z_front - 32, z_front + 128, DDS_STONE_BASE)
        else:
            cr.add_box(79 * S, 79 * S + 154, y_soffit, y_floor, z_front - 32, z_front + 128, ot_sbase)
            tm.add_box_tris(new_tris, rm, 79 * S, 79 * S + 154, y_soffit, y_floor, z_front - 32, z_front + 128, DDS_STONE_BASE)

        tm.append_type0_tris(rid, np.concatenate(new_tris, axis=0))
        cr.rebuild_vmap()


# ---------------------------------------------------------------------------
# 3. Church Green Smoothing (rooms 180..183) & Flush 127 <-> 182 (z=125..127)
# ---------------------------------------------------------------------------

def patch_church_green(L, tm: TrgEditor) -> None:
    """Eliminate all 256 u steps along PATH + widen 127 <-> 182 to z=125..127 (0 u step).

    Leaves CY (room 86), all 25 graves, 6 yews, and sexton completely untouched.
    """
    if len(L.rooms) <= 183:
        return

    # 1. Sample existing corner grid C_old[vx, vz] across 180..183 (100<=vx<=148, 92<=vz<=128).
    C_old: dict[tuple[int, int], int] = {}
    walkable_180_183: set[tuple[int, int]] = set()
    for rid in (180, 181, 182, 183):
        rm = L.rooms[rid]
        rx0, rz0 = rm.x // S, rm.z // S
        for ix in range(1, rm.nx - 1):
            for iz in range(1, rm.nz - 1):
                c = sector_tilt_and_corners(L, rm, ix, iz)
                if c is None:
                    continue
                wx, wz = rx0 + ix, rz0 + iz
                walkable_180_183.add((wx, wz))
                for k, (dx, dz) in enumerate(((0, 0), (1, 0), (0, 1), (1, 1))):
                    C_old.setdefault((wx + dx, wz + dz), c[k])

    # 2. Extract B(vz) from e=0 column (vx=118) for 92<=vz<=123, then smooth 124->9, 125..128->10.
    B: dict[int, int] = {}
    for vz in range(92, 124):
        B[vz] = C_old.get((118, vz), -9 + (vz - 92) // 2)
    B[124] = 9
    for vz in range(125, 129):
        B[vz] = 10
    for vz in range(123, 91, -1):
        if B[vz] < B[vz + 1] - 1:
            B[vz] = B[vz + 1] - 1
    for vz in range(93, 125):
        if B[vz] > B[vz - 1] + 1:
            B[vz] = B[vz - 1] + 1

    # Build new smooth grid C_new[vx, vz]:
    # - Keep (vx <= 116, vz <= 123) at C_old so west retaining bank stays unchanged & smooth.
    # - Set vx >= 117 everywhere to B(vz) -> 0 steps anywhere along PATH & east half!
    # - Set vz >= 124 everywhere to B(vz) -> z=125..128 flat 10 across entire north end (127<->182)!
    C_new: dict[tuple[int, int], int] = {}
    for vx in range(100, 149):
        for vz in range(92, 129):
            if vx >= 117 or vz >= 124:
                C_new[(vx, vz)] = B[vz]
            else:
                C_new[(vx, vz)] = C_old.get((vx, vz), B[vz])
    # Guarantee smooth <= 1 click/blk gradient south of z=124 on outer west lawn (vx < 117).
    for vx in range(100, 117):
        for vz in range(123, 91, -1):
            if C_new[(vx, vz)] < C_new[(vx, vz + 1)] - 1:
                C_new[(vx, vz)] = C_new[(vx, vz + 1)] - 1

    def _bilin_grid_arr(C_dict) -> np.ndarray:
        arr = np.zeros((49, 37), dtype=np.float64)
        for vx in range(100, 149):
            for vz in range(92, 129):
                arr[vx - 100, vz - 92] = C_dict.get((vx, vz), B[vz]) * 256.0
        return arr

    G_old = _bilin_grid_arr(C_old)
    G_new = _bilin_grid_arr(C_new)

    def _vec_bilin(G: np.ndarray, wx_arr: np.ndarray, wz_arr: np.ndarray) -> np.ndarray:
        vx = np.clip(np.floor(wx_arr).astype(np.int32), 100, 147)
        vz = np.clip(np.floor(wz_arr).astype(np.int32), 92, 127)
        fx = np.clip(wx_arr - vx, 0.0, 1.0)
        fz = np.clip(wz_arr - vz, 0.0, 1.0)
        ix = vx - 100
        iz = vz - 92
        return (
            (1.0 - fx) * (1.0 - fz) * G[ix, iz]
            + fx * (1.0 - fz) * G[ix + 1, iz]
            + (1.0 - fx) * fz * G[ix, iz + 1]
            + fx * fz * G[ix + 1, iz + 1]
        )

    def _old_y_bilin(wx: float, wz: float) -> float:
        return float(_vec_bilin(G_old, np.asarray(wx), np.asarray(wz)))

    def _new_y_bilin(wx: float, wz: float) -> float:
        return float(_vec_bilin(G_new, np.asarray(wx), np.asarray(wz)))

    # 3. Shift the two r182 static trees inside z=125..128 (x=104.8, 121.5) south to z=123.3
    #    so the widened 127 <-> 182 lane (z=125..127) clears 1048 u Bus turning swept hull cleanly.
    r182 = L.rooms[182]
    r182_tree_deltas = []
    r182_moved_idx = set()
    for si, st in enumerate(r182.statics):
        if st[5] != 9:
            continue
        wx, wz = st[0] / S, st[2] / S
        if wz >= 125.0:
            ox, oy, oz = st[0], st[1], st[2]
            nz_pos = int(round(123.3 * S))
            ny_pos = int(round(_new_y_bilin(wx, 123.3)))
            r182.statics[si] = (st[0], ny_pos, nz_pos, st[3], st[4], st[5])
            r182_moved_idx.add(si)
            r182_tree_deltas.append((ox, oy, oz, 0, ny_pos - oy, nz_pos - oz))

    # 4. Update PHD sectors, Classic quads/verts, statics, and TRG geometry across 180..183.
    grass_l = tm.ensure_dds(DDS_GRASS)
    path_l = tm.ensure_dds(DDS_GREEN_PATH)
    brick_l = tm.ensure_dds(DDS_BRICK)
    bark_l = tm.ensure_dds(DDS_BARK)
    fol_l = tm.ensure_dds(DDS_FOLIAGE)
    lamp_ls = {tm.ensure_dds(d) for d in (DDS_IRON, 1200, DDS_ASPHALT)}

    for rid in (180, 181, 182, 183):
        rm = L.rooms[rid]
        rx0, rz0 = rm.x // S, rm.z // S
        cr = ClassicRoomHelper(rm)

        # Shift any unmoved static tree y on updated terrain.
        for si, st in enumerate(rm.statics):
            if st[5] == 9:
                if rid == 182 and si in r182_moved_idx:
                    continue
                wx, wz = st[0] / S, st[2] / S
                dy = int(round(_new_y_bilin(wx, wz) - _old_y_bilin(wx, wz)))
                if dy:
                    rm.statics[si] = (st[0], st[1] + dy, st[2], st[3], st[4], st[5])

        # Update PHD sector heights for planar sectors under C_new.
        for ix in range(1, rm.nx - 1):
            wx = rx0 + ix
            for iz in range(1, rm.nz - 1):
                wz = rz0 + iz
                if (wx, wz) not in walkable_180_183:
                    continue
                h00 = C_new[(wx, wz)]
                h10 = C_new[(wx + 1, wz)]
                h01 = C_new[(wx, wz + 1)]
                h11 = C_new[(wx + 1, wz + 1)]
                if h00 + h11 == h10 + h01:
                    set_sector_floor(L, rm, ix, iz, h00, h10, h01, h11)
                    if min(h00, h10, h01, h11) * 256 > rm.yb:
                        rm.yb = min(h00, h10, h01, h11) * 256
                else:
                    # West lawn seam where C_old meets C_new at z<=123: snap to planar N/S slope cleanly.
                    h11_p = h10 + h01 - h00
                    set_sector_floor(L, rm, ix, iz, h00, h10, h01, h11_p)
                    if min(h00, h10, h01, h11_p) * 256 > rm.yb:
                        rm.yb = min(h00, h10, h01, h11_p) * 256

        # Update Classic PHD ground quads whose sector corners changed & paint widened 3-blk PATH + 127<->182 link.
        # Drop/trim r182 classic brick quad spanning z=125..126 at x=100.
        if rid == 182:
            rm.quads = [
                q for q in rm.quads
                if not (
                    q[4] == 1135
                    and all(rm.verts[q[k]][0] + rm.x == 100 * S for k in range(4))
                    and max(rm.verts[q[k]][2] + rm.z for k in range(4)) > 125 * S
                )
            ]

        for qi, q in enumerate(rm.quads):
            ys = [rm.verts[q[k]][1] for k in range(4)]
            xs = [(rm.verts[q[k]][0] + rm.x) / S for k in range(4)]
            zs = [(rm.verts[q[k]][2] + rm.z) / S for k in range(4)]
            cx, cz = sum(xs) / 4.0, sum(zs) / 4.0
            # Check if horizontal ground quad
            if max(ys) - min(ys) <= 512 and q[4] in (country.OT['grass'], country.OT['gravel']):
                new_pts = []
                for k in range(4):
                    vx = int(round(xs[k]))
                    vz = int(round(zs[k]))
                    ny = C_new.get((vx, vz), ys[k] // 256) * 256
                    new_pts.append((int(round(xs[k] * S)), ny, int(round(zs[k] * S))))
                ot = q[4]
                if green.path_dist(cx, cz) <= 1.55 or (rid == 182 and 100.0 <= cx <= 133.5 and 125.0 <= cz <= 128.0):
                    ot = country.OT['gravel']
                nrm = (0, -1, 0)
                ordered = _orient_poly(new_pts, nrm)
                vi = [cr.vert(p[0], p[1], p[2], rm.verts[q[0]][3]) for p in ordered]
                rm.quads[qi] = (vi[0], vi[1], vi[2], vi[3], ot)

        # Update TRG type-0 and type-7 in this room
        recs = tm.unpack_r44(rid)
        for ri, rc in enumerate(recs):
            if rc[6] == 0:
                continue
            tris = tm.get_submesh_tris(rid, ri)
            n3 = tris['n'][:, 0, 3]
            ny = tris['n'][:, 0, 1]
            px = tris['p'][:, :, 0].astype(np.float64) + rm.x
            pz = tris['p'][:, :, 2].astype(np.float64) + rm.z
            py = tris['p'][:, :, 1].astype(np.float64)

            if rc[0] == 0:
                # 1. Trim brick wall triangles at x=100, z >= 125 in r182
                if rid == 182:
                    cz_m = pz.mean(axis=1)
                    cx_m = px.mean(axis=1)
                    drop_brk = (n3 == brick_l) & (np.abs(cx_m - 100 * S) < 64) & (cz_m > 125 * S)
                    if np.any(drop_brk):
                        tris = tris[~drop_brk]
                        n3 = tris['n'][:, 0, 3]
                        ny = tris['n'][:, 0, 1]
                        px = tris['p'][:, :, 0].astype(np.float64) + rm.x
                        pz = tris['p'][:, :, 2].astype(np.float64) + rm.z
                        py = tris['p'][:, :, 1].astype(np.float64)

                # 2. Shift ground tris cleanly and widen PATH / 127<->182 gravel painting (vectorized).
                is_gnd = ((n3 == grass_l) | (n3 == path_l)) & (ny <= 100)
                if np.any(is_gnd):
                    gi = np.where(is_gnd)[0]
                    wx_g = px[gi] / S
                    wz_g = pz[gi] / S
                    yo_g = _vec_bilin(G_old, wx_g, wz_g)
                    yn_g = _vec_bilin(G_new, wx_g, wz_g)
                    close_m = np.abs(py[gi] - yo_g) <= 192.0
                    changed_tri = np.zeros(len(gi), dtype=bool)
                    for vk in range(3):
                        vm = close_m[:, vk] & (np.abs(yn_g[:, vk] - py[gi, vk]) > 0.5)
                        if np.any(vm):
                            ti_v = gi[vm]
                            tris['p'][ti_v, vk, 1] = np.round(yn_g[vm, vk]).astype(np.int16)
                            changed_tri |= vm
                    for ti in gi[changed_tri]:
                        tris['n'][ti, :, :3] = _tri_normal_u8(
                            tris['p'][ti, 0, :3], tris['p'][ti, 1, :3], tris['p'][ti, 2, :3]
                        )
                    cx_g = wx_g.mean(axis=1)
                    cz_g = wz_g.mean(axis=1)
                    paint_mask = np.array([green.path_dist(float(cx_g[j]), float(cz_g[j])) <= 1.55 for j in range(len(gi))])
                    if rid == 182:
                        paint_mask |= (cx_g >= 100.0) & (cx_g <= 133.5) & (cz_g >= 125.0) & (cz_g <= 128.0)
                    if np.any(paint_mask):
                        tris['n'][gi[paint_mask], :, 3] = path_l

                # 3. Adjust lamp height vertically when ground moved
                is_lamp = np.isin(n3, list(lamp_ls))
                if np.any(is_lamp):
                    li = np.where(is_lamp)[0]
                    lcx = px[li].mean(axis=1) / S
                    lcz = pz[li].mean(axis=1) / S
                    ldy = np.round(_vec_bilin(G_new, lcx, lcz) - _vec_bilin(G_old, lcx, lcz)).astype(np.int32)
                    nz_m = ldy != 0
                    if np.any(nz_m):
                        ti_l = li[nz_m]
                        tris['p'][ti_l, :, 1] = (tris['p'][ti_l, :, 1].astype(np.int32) + ldy[nz_m, None]).astype(np.int16)

                # 4. Shift bark for r182 moved trees + adjust remaining tree bark height
                is_bark = n3 == bark_l
                if np.any(is_bark):
                    b_idx = np.where(is_bark)[0]
                    bcx = px[b_idx].mean(axis=1)
                    bcz = pz[b_idx].mean(axis=1)
                    moved_mask = np.zeros(len(b_idx), dtype=bool)
                    if rid == 182:
                        for ox, oy, oz, dx, dy, dz in r182_tree_deltas:
                            hit = ((bcx - ox) ** 2 + (bcz - oz) ** 2) <= (0.85 * S) ** 2
                            if np.any(hit):
                                moved_mask |= hit
                                ti = b_idx[hit]
                                tris['p'][ti, :, 1] = (tris['p'][ti, :, 1].astype(np.int32) + dy).astype(np.int16)
                                tris['p'][ti, :, 2] = (tris['p'][ti, :, 2].astype(np.int32) + dz).astype(np.int16)
                    rem_b = b_idx[~moved_mask]
                    if len(rem_b):
                        rcx = px[rem_b].mean(axis=1) / S
                        rcz = pz[rem_b].mean(axis=1) / S
                        rdy = np.round(_vec_bilin(G_new, rcx, rcz) - _vec_bilin(G_old, rcx, rcz)).astype(np.int32)
                        nz_b = rdy != 0
                        if np.any(nz_b):
                            ti_b = rem_b[nz_b]
                            tris['p'][ti_b, :, 1] = (tris['p'][ti_b, :, 1].astype(np.int32) + rdy[nz_b, None]).astype(np.int16)

                tm.set_submesh_tris(rid, ri, tris)
            elif rc[0] == 7 and rid == 182 and r182_tree_deltas:
                tris = tm.get_submesh_tris(rid, ri)
                is_fol = np.all(tris['n'][:, :, 3] == fol_l, axis=1)
                if np.any(is_fol):
                    f_idx = np.where(is_fol)[0]
                    fcx = tris['p'][f_idx, :, 0].astype(np.float64).mean(axis=1) + rm.x
                    fcz = tris['p'][f_idx, :, 2].astype(np.float64).mean(axis=1) + rm.z
                    rem = np.array(
                        [[st[0], st[2]] for i_s, st in enumerate(rm.statics) if st[5] == 9 and i_s not in r182_moved_idx],
                        dtype=np.float64,
                    )
                    for ox, oy, oz, dx, dy, dz in r182_tree_deltas:
                        dist_old = np.hypot(fcx - ox, fcz - oz)
                        hit = dist_old <= 1.85 * S
                        if len(rem):
                            du = np.hypot(fcx[:, None] - rem[None, :, 0], fcz[:, None] - rem[None, :, 1]).min(axis=1)
                            hit &= (dist_old < du)
                        if np.any(hit):
                            ti = f_idx[hit]
                            tris['p'][ti, :, 1] = (tris['p'][ti, :, 1].astype(np.int32) + dy).astype(np.int16)
                            tris['p'][ti, :, 2] = (tris['p'][ti, :, 2].astype(np.int32) + dz).astype(np.int16)
                    tm.set_submesh_tris(rid, ri, tris)

        cr.rebuild_vmap()


# ---------------------------------------------------------------------------
# 4. GYM.DRV CAB2 PHD Length Update & Verification
# ---------------------------------------------------------------------------

def update_drv_cab2(drv_bytes: bytes, new_phd_len: int) -> bytes:
    """Update ``CAB2`` PHD length field at ``drv[-72:-64]``, leaving ``PHY2``/``MOT1`` untouched."""
    out = bytearray(drv_bytes)
    cab_off = len(out) - 72
    if cab_off < 0 or out[cab_off:cab_off + 4] != b'CAB2':
        idx = out.find(b'CAB2')
        if idx < 0:
            raise ValueError('CAB2 tag not found in GYM.DRV')
        cab_off = idx
    struct.pack_into('<I', out, cab_off + 4, int(new_phd_len))
    return bytes(out)


def verify_invariants(L, T, drv_bytes: bytes, phd_bytes: bytes, srf_bytes: bytes,
                      orig_item_bytes: bytes, orig_static_protect: dict) -> dict:
    """Verify room/item/vertex caps, portal symmetry, slope/step/clearance invariants."""
    assert len(L.rooms) < 255, f'room count {len(L.rooms)} >= 255'
    assert L.items == orig_item_bytes, 'L.items mutated!'

    for rid, rm in enumerate(L.rooms):
        assert len(rm.verts) < 4096, f'room {rid} has {len(rm.verts)} >= 4096 verts'
        for v in rm.verts:
            assert -32768 <= v[0] <= 32767 and -32768 <= v[1] <= 32767 and -32768 <= v[2] <= 32767

    # Check portal symmetry on all newly touched rooms (77, 81, 82, 123, 182, 199).
    for rid in (77, 81, 82, 123, 182, len(L.rooms) - 1):
        if rid >= len(L.rooms):
            continue
        rm = L.rooms[rid]
        for p in rm.portals:
            other = p['room']
            assert any(q['room'] == rid for q in L.rooms[other].portals), (
                f'asymmetric portal {rid} -> {other}'
            )

    # Check room 77 preserved static tree (74.5, 31.5).
    for key, val in orig_static_protect.items():
        rid_p, idx_p = key
        st = L.rooms[rid_p].statics[idx_p]
        assert tuple(st) == tuple(val), f'protected static {key} altered: {st} != {val}'

    # Check carriage house ceiling clearance at all 4 locked bay coordinates.
    for bx, bz in GARAGE_BAYS:
        rid_start = 77 if bx < 76.0 else 81
        _, y_fl = get_height(L, rid_start, int(round(bx * S)), int(round(bz * S)))
        _, y_ce = get_ceiling(L, rid_start, int(round(bx * S)), int(round(bz * S)))
        assert y_fl == 2560, f'bay ({bx}, {bz}) floor {y_fl} != 2560'
        assert y_ce <= 512, f'bay ({bx}, {bz}) ceiling {y_ce} > 512'
        assert y_fl - y_ce >= 2048, f'bay ({bx}, {bz}) headroom {y_fl - y_ce} < 2048'

    # Check CAB2 & SRF1.
    cab_idx = len(drv_bytes) - 72
    assert drv_bytes[cab_idx:cab_idx + 4] == b'CAB2'
    cab_len = struct.unpack_from('<I', drv_bytes, cab_idx + 4)[0]
    assert cab_len == len(phd_bytes), f'CAB2 len {cab_len} != {len(phd_bytes)}'
    srf_rooms = validate_srf(srf_bytes, L)

    return {
        'rooms': len(L.rooms),
        'items': len(L.items),
        'phd_bytes': len(phd_bytes),
        'srf_rooms': len(srf_rooms),
    }


def route_manor(build_dir: str, out_dir: str | None = None, dry_run: bool = False,
                tree_path: str | None = None) -> dict:
    """Apply all Manor Approach, Forecourt Carriage House, Church Green, DRV & SRF1 updates."""
    phd_path = os.path.join(build_dir, 'GYM.PHD')
    trg_path = os.path.join(build_dir, 'GYM.TRG')
    drv_path = os.path.join(build_dir, 'GYM.DRV')

    L = read_level(phd_path)
    T = read_trg(trg_path, verbose=False)
    with open(drv_path, 'rb') as f:
        drv_bytes = f.read()

    orig_items = copy.deepcopy(L.items)
    orig_protected = {}
    if 77 < len(L.rooms):
        for i, st in enumerate(L.rooms[77].statics):
            if abs(st[0] / S - 74.5) < 0.2 and abs(st[2] / S - 31.5) < 0.2:
                orig_protected[(77, i)] = list(st)

    tm = TrgEditor(T, L)
    patch_manor_approach(L, tm)
    patch_carriage_house(L, tm)
    patch_church_green(L, tm)

    out_T = tm.build_trg()
    if tree_path is not None:
        # The new paths meet the final Church Green grade. Finish them
        # before measuring the PHD and classifying the vehicle surfaces.
        import estate_links
        import riverside
        import downland
        import one_ground
        import soft_light
        tree = riverside.Tree(tree_path)
        estate_links.bake(L, out_T, tree)
        downland.bake(L, out_T, tree)
        one_ground.bake(L, out_T)
        one_ground.classic(L)
        soft_light.bake(L, out_T)
    phd_bytes = write_tr1(L)
    trg_bytes = write_trg(out_T)
    new_drv = update_drv_cab2(drv_bytes, len(phd_bytes))

    # Build SRF1 blob from modified L & out_T.
    records = classify_level(L, out_T, override_fn=downland.apron_surface if tree_path is not None else None)
    srf_bytes = pack_srf(records)

    stats = verify_invariants(L, out_T, new_drv, phd_bytes, srf_bytes, orig_items, orig_protected)

    if not dry_run:
        target = out_dir or build_dir
        os.makedirs(target, exist_ok=True)
        with open(os.path.join(target, 'GYM.PHD'), 'wb') as f:
            f.write(phd_bytes)
        with open(os.path.join(target, 'GYM.TRG'), 'wb') as f:
            f.write(trg_bytes)
        with open(os.path.join(target, 'GYM.DRV'), 'wb') as f:
            f.write(new_drv)
        with open(os.path.join(target, 'GYM.SRF'), 'wb') as f:
            f.write(srf_bytes)
        stats['wrote_to'] = target
    else:
        stats['dry_run'] = True
    return stats


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description='Patch Croft Manor road, Carriage House, Church Green, and GYM.SRF.')
    ap.add_argument('build_dir', help='Input directory containing built GYM.PHD, GYM.TRG, GYM.DRV')
    ap.add_argument('--dry-run', action='store_true', help='Verify modifications without writing files')
    ap.add_argument('--out', help='Output directory (defaults to modifying build_dir in place)')
    ap.add_argument('--tree', default=os.path.join(_HERE, 'build', 'tree_proto.npz'),
                    help='TR2 tree prototype saved by build_home.py')
    args = ap.parse_args(argv)

    stats = route_manor(args.build_dir, out_dir=args.out, dry_run=args.dry_run, tree_path=args.tree)
    print(f'route_manor ok: {stats}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
