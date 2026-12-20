"""Mesh geometry, skeleton posing, TR2/TR3->TR1 frame conversion, hashing, and TRG static extraction."""
from __future__ import annotations

import hashlib
import math
from pathlib import Path
import struct
from typing import Any

import numpy as np

from .readers import (
    TR1,
    TRG_LAYER_PARAMS,
    TRG_REC44,
    TRG_VDT,
    AnimSet,
    Level,
    parse_classic_mesh,
    read_trg_vertices,
)


# ---------------------------------------------------------------------------
# Skeleton & animation frame decoding (TR1, TR2, TR3)
# ---------------------------------------------------------------------------

def rotation_matrix(angles_deg: np.ndarray | tuple[float, float, float]) -> np.ndarray:
    """TR1-3 YXZ Euler rotation matrix (angles in degrees)."""
    x, y, z = math.radians(float(angles_deg[0])), math.radians(float(angles_deg[1])), math.radians(float(angles_deg[2]))
    cx, sx = math.cos(x), math.sin(x)
    cy, sy = math.cos(y), math.sin(y)
    cz, sz = math.cos(z), math.sin(z)
    ry = np.array([[cy, 0.0, sy], [0.0, 1.0, 0.0], [-sy, 0.0, cy]], dtype=np.float32)
    rx = np.array([[1.0, 0.0, 0.0], [0.0, cx, -sx], [0.0, sx, cx]], dtype=np.float32)
    rz = np.array([[cz, -sz, 0.0], [sz, cz, 0.0], [0.0, 0.0, 1.0]], dtype=np.float32)
    return ry @ rx @ rz


def decode_frame(frames: bytes | bytearray, offset: int, nmesh: int, ver: int) -> tuple[np.ndarray, np.ndarray]:
    """Decode one animation keyframe at byte `offset` -> (root_offset[3], angles_deg[nmesh, 3])."""
    if offset < 0 or offset + 18 > len(frames) or nmesh <= 0:
        return np.zeros(3, np.float32), np.zeros((max(nmesh, 0), 3), np.float32)
    if ver == TR1:
        if offset + 20 + 4 * nmesh > len(frames):
            return np.zeros(3, np.float32), np.zeros((nmesh, 3), np.float32)
        head = struct.unpack_from('<10h', frames, offset)
        root = np.array(head[6:9], dtype=np.float32)
        words = struct.unpack_from(f'<{nmesh}I', frames, offset + 20)
        angles = np.zeros((nmesh, 3), dtype=np.float32)
        for k, w in enumerate(words):
            ax = (w >> 20) & 1023
            ay = (w >> 10) & 1023
            az = w & 1023
            angles[k, 0] = (ax - 1024 if ax >= 512 else ax) * (360.0 / 1024.0)
            angles[k, 1] = (ay - 1024 if ay >= 512 else ay) * (360.0 / 1024.0)
            angles[k, 2] = (az - 1024 if az >= 512 else az) * (360.0 / 1024.0)
        return root, angles
    # TR2 / TR3 packed frame (no nmesh short; single-axis words have bits 14..15 != 0)
    head = struct.unpack_from('<9h', frames, offset)
    root = np.array(head[6:9], dtype=np.float32)
    p = offset + 18
    angles = np.zeros((nmesh, 3), dtype=np.float32)
    for k in range(nmesh):
        if p + 2 > len(frames):
            break
        a = struct.unpack_from('<H', frames, p)[0]
        p += 2
        t = a & 0xC000
        if t == 0:
            if p + 2 > len(frames):
                break
            lo = struct.unpack_from('<H', frames, p)[0]
            p += 2
            w = (a << 16) | lo
            ax = (w >> 20) & 1023
            ay = (w >> 10) & 1023
            az = w & 1023
        else:
            ang = a & 1023
            ax = ang if t == 0x4000 else 0
            ay = ang if t == 0x8000 else 0
            az = ang if t == 0xC000 else 0
        angles[k, 0] = (ax - 1024 if ax >= 512 else ax) * (360.0 / 1024.0)
        angles[k, 1] = (ay - 1024 if ay >= 512 else ay) * (360.0 / 1024.0)
        angles[k, 2] = (az - 1024 if az >= 512 else az) * (360.0 / 1024.0)
    return root, angles


def tr2_frame_to_tr1(fr: bytes | bytearray, k: int, nmesh: int) -> bytes:
    """Convert one TR2/TR3 animation frame at byte offset `k` into TR1 frame bytes."""
    head = struct.unpack_from('<9h', fr, k)
    p = k + 18
    rots: list[int] = []
    for _ in range(nmesh):
        if p + 2 > len(fr):
            rots.extend([0, 0])
            continue
        a = struct.unpack_from('<H', fr, p)[0]
        p += 2
        t = a & 0xC000
        if t == 0:
            hi = a
            lo = struct.unpack_from('<H', fr, p)[0] if p + 2 <= len(fr) else 0
            p += 2
        else:
            ang = a & 0x3FF
            x = ang if t == 0x4000 else 0
            y = ang if t == 0x8000 else 0
            z = ang if t == 0xC000 else 0
            hi = (x << 4) | (y >> 6)
            lo = ((y & 0x3F) << 10) | z
        rots.extend([lo, hi])
    return struct.pack(f'<9hh{len(rots)}H', *head, nmesh, *rots)


def skeleton_matrices(
    aset: AnimSet, mov: list[int], offset: np.ndarray, angles: np.ndarray
) -> list[tuple[np.ndarray, np.ndarray]]:
    """Compute world-space (pos[3], R[3,3]) for each mesh of moveable `mov`."""
    nmesh = mov[1]
    tree_base = mov[3]
    pos = np.asarray(offset, dtype=np.float32).copy()
    rot = np.eye(3, dtype=np.float32)
    stack: list[tuple[np.ndarray, np.ndarray]] = []
    out: list[tuple[np.ndarray, np.ndarray]] = []
    for k in range(nmesh):
        if k > 0:
            idx = tree_base + (k - 1) * 4
            if idx + 4 <= len(aset.trees):
                flags, dx, dy, dz = aset.trees[idx:idx + 4]
            else:
                flags, dx, dy, dz = 0, 0, 0, 0
            if (flags & 1) and stack:
                pos, rot = stack.pop()
            if flags & 2:
                stack.append((pos.copy(), rot.copy()))
            pos = pos + rot @ np.array([dx, dy, dz], dtype=np.float32)
        if k < len(angles):
            rot = rot @ rotation_matrix(angles[k])
        out.append((pos.copy(), rot.copy()))
    return out


# ---------------------------------------------------------------------------
# Classic mesh triangulation (textured + flat coloured)
# ---------------------------------------------------------------------------

def triangulate_classic_mesh(
    L: Level,
    cm: dict[str, Any],
    transform: tuple[np.ndarray, np.ndarray] | None = None,
) -> dict[str, Any]:
    """Convert one parsed classic mesh into render-ready triangle arrays.

    Returns dict with:
      pos: (ntri, 3, 3) float32
      nrm: (ntri, 3, 3) float32
      uv:  (ntri, 3, 2) float32 in pixel coords [0..255]
      tile: (ntri,) int32 (-1 for flat-coloured faces)
      col: (ntri, 3) uint8 RGB (used when tile == -1)
      ot_indices: set[int] of object texture indices used
      tile_indices: set[int] of classic tile pages used
    """
    V = cm['verts']
    if len(V) == 0 or not cm['faces']:
        return {
            'pos': np.zeros((0, 3, 3), np.float32),
            'nrm': np.zeros((0, 3, 3), np.float32),
            'uv': np.zeros((0, 3, 2), np.float32),
            'tile': np.zeros((0,), np.int32),
            'col': np.zeros((0, 3), np.uint8),
            'ot_indices': set(),
            'tile_indices': set(),
        }
    if transform is not None:
        t_pos, t_rot = transform
        Vt = V @ t_rot.T + t_pos
        Nt = cm['normals'] @ t_rot.T if cm['normals'] is not None else None
    else:
        Vt = V
        Nt = cm['normals']

    pal = L.palette16_rgb() if L.ver != TR1 else L.palette_rgb()
    pos_l = []
    nrm_l = []
    uv_l = []
    tile_l = []
    col_l = []
    ot_used: set[int] = set()
    tiles_used: set[int] = set()
    n_ot = len(L.objtex)
    nv = len(Vt)

    for kind, v_ids, attr_val in cm['faces']:
        if any(vi >= nv for vi in v_ids):
            continue
        is_tex = kind[0] == 't'
        tris = ((0, 1, 2), (0, 2, 3)) if len(v_ids) == 4 else ((0, 1, 2),)
        if is_tex:
            ot_i = attr_val & 0x7FFF
            if ot_i >= n_ot:
                continue
            ot_used.add(ot_i)
            _attr, tile_w, uv4 = L.objtex[ot_i]
            t_idx = tile_w & 0x7FFF
            tiles_used.add(t_idx)
            uvs_face = [(float(c[1]), float(c[3])) for c in uv4[:len(v_ids)]]
            flat_rgb = (255, 255, 255)
        else:
            t_idx = -1
            uvs_face = [(0.0, 0.0)] * len(v_ids)
            c_idx = (attr_val >> 8) & 0xFF if (L.ver != TR1 and (attr_val >> 8) != 0) else (attr_val & 0xFF)
            c_rgb = pal[c_idx]
            flat_rgb = (int(c_rgb[0]), int(c_rgb[1]), int(c_rgb[2]))

        for tri in tris:
            p0, p1, p2 = Vt[v_ids[tri[0]]], Vt[v_ids[tri[1]]], Vt[v_ids[tri[2]]]
            fn = np.cross(p1 - p0, p2 - p0)
            fl = float(np.linalg.norm(fn))
            fn = (fn / fl) if fl > 1e-5 else np.array([0.0, -1.0, 0.0], np.float32)
            pos_l.append((p0, p1, p2))
            if Nt is not None and max(v_ids[tri[0]], v_ids[tri[1]], v_ids[tri[2]]) < len(Nt):
                nrm_l.append((Nt[v_ids[tri[0]]], Nt[v_ids[tri[1]]], Nt[v_ids[tri[2]]]))
            else:
                nrm_l.append((fn, fn, fn))
            uv_l.append((uvs_face[tri[0]], uvs_face[tri[1]], uvs_face[tri[2]]))
            tile_l.append(t_idx)
            col_l.append(flat_rgb)

    if not pos_l:
        return {
            'pos': np.zeros((0, 3, 3), np.float32),
            'nrm': np.zeros((0, 3, 3), np.float32),
            'uv': np.zeros((0, 3, 2), np.float32),
            'tile': np.zeros((0,), np.int32),
            'col': np.zeros((0, 3), np.uint8),
            'ot_indices': ot_used,
            'tile_indices': tiles_used,
        }
    return {
        'pos': np.asarray(pos_l, dtype=np.float32),
        'nrm': np.asarray(nrm_l, dtype=np.float32),
        'uv': np.asarray(uv_l, dtype=np.float32),
        'tile': np.asarray(tile_l, dtype=np.int32),
        'col': np.asarray(col_l, dtype=np.uint8),
        'ot_indices': ot_used,
        'tile_indices': tiles_used,
    }


def merge_tri_dicts(parts: list[dict[str, Any]]) -> dict[str, Any]:
    non_empty = [p for p in parts if len(p['pos']) > 0]
    ot = set()
    tiles = set()
    for p in parts:
        ot.update(p['ot_indices'])
        tiles.update(p['tile_indices'])
    if not non_empty:
        return {
            'pos': np.zeros((0, 3, 3), np.float32),
            'nrm': np.zeros((0, 3, 3), np.float32),
            'uv': np.zeros((0, 3, 2), np.float32),
            'tile': np.zeros((0,), np.int32),
            'col': np.zeros((0, 3), np.uint8),
            'ot_indices': ot,
            'tile_indices': tiles,
        }
    return {
        'pos': np.concatenate([p['pos'] for p in non_empty], axis=0),
        'nrm': np.concatenate([p['nrm'] for p in non_empty], axis=0),
        'uv': np.concatenate([p['uv'] for p in non_empty], axis=0),
        'tile': np.concatenate([p['tile'] for p in non_empty], axis=0),
        'col': np.concatenate([p['col'] for p in non_empty], axis=0),
        'ot_indices': ot,
        'tile_indices': tiles,
    }


def pose_moveable_classic(
    L: Level, aset: AnimSet, mov: list[int], mptrs: tuple[int, ...]
) -> tuple[dict[str, Any], list[dict[str, Any]]]:
    """Pose a moveable using frame 0 of its first animation (or rest pose) and triangulate."""
    nmesh = mov[1]
    mstart = mov[2]
    f_off = mov[4]
    if mov[5] != 0xFFFF and mov[5] < len(aset.anims):
        f_off = aset.anims[mov[5]][0]
    root, angles = decode_frame(aset.frames, f_off, nmesh, L.ver)
    mats = skeleton_matrices(aset, mov, root, angles)
    md = L.meshdata[1]
    parts = []
    raw_meshes = []
    for k in range(nmesh):
        idx = mstart + k
        if idx >= len(mptrs):
            continue
        cm = parse_classic_mesh(md, mptrs[idx])
        raw_meshes.append(cm)
        parts.append(triangulate_classic_mesh(L, cm, mats[k]))
    return merge_tri_dicts(parts), raw_meshes


# ---------------------------------------------------------------------------
# Content hashes (stable, palette/tile-index independent for deduplication)
# ---------------------------------------------------------------------------

def hash_moveable(
    game: int, oid: int, trm_name: str | None, aset: AnimSet, mov: list[int], raw_meshes: list[dict[str, Any]]
) -> str:
    h = hashlib.sha1()
    h.update(f'mov:{game}:{oid}:{(trm_name or "").upper()}:{mov[1]}:{aset.anim_count(mov)}'.encode())
    tree = aset.mesh_tree_nodes(mov)
    for node in tree:
        h.update(struct.pack('<4i', *node))
    for cm in raw_meshes:
        h.update(struct.pack('<hhhiI', *cm['center'], cm['radius'], len(cm['verts'])))
        if len(cm['verts']):
            h.update(np.rint(cm['verts']).astype('<i2').tobytes())
        h.update(struct.pack('<I', len(cm['faces'])))
        for kind, v_ids, _ in cm['faces']:
            h.update(kind.encode())
            h.update(struct.pack(f'<{len(v_ids)}H', *v_ids))
    return h.hexdigest()[:16]


def hash_static(
    game: int, static_id: int, cm: dict[str, Any], sm_rec: tuple[int, ...], hd_tex_ids: list[int]
) -> str:
    h = hashlib.sha1()
    h.update(f'static:{game}:{static_id}'.encode())
    h.update(struct.pack('<6h6hH', *sm_rec[2:]))
    h.update(struct.pack('<hhhiI', *cm['center'], cm['radius'], len(cm['verts'])))
    if len(cm['verts']):
        h.update(np.rint(cm['verts']).astype('<i2').tobytes())
    h.update(struct.pack('<I', len(cm['faces'])))
    for kind, v_ids, _ in cm['faces']:
        h.update(kind.encode())
        h.update(struct.pack(f'<{len(v_ids)}H', *v_ids))
    if hd_tex_ids:
        h.update(b'hd:' + ','.join(str(x) for x in sorted(set(hd_tex_ids))).encode())
    return h.hexdigest()[:16]


def hash_sprite(game: int, oid: int, pixels_rgba: np.ndarray) -> str:
    h = hashlib.sha1()
    h.update(f'sprite:{game}:{oid}:{pixels_rgba.shape}'.encode())
    h.update(pixels_rgba.tobytes())
    return h.hexdigest()[:16]


# ---------------------------------------------------------------------------
# HD Static Mesh Extraction from .TRG
# ---------------------------------------------------------------------------

def _room_trg_cache(T: dict[str, Any]) -> tuple[np.ndarray, np.ndarray]:
    blob = T['blob']
    ni = struct.unpack_from('<I', blob, 0)[0]
    idx = np.frombuffer(blob, '<u4', ni, 8)
    verts = read_trg_vertices(blob)
    return idx, verts


def extract_static_hd(
    L: Level,
    T: dict[str, Any],
    static_id: int,
    trg_cache: tuple[np.ndarray, np.ndarray] | None = None,
    max_placements: int = 8,
) -> dict[str, Any] | None:
    """Extract clean local-space HD geometry for `static_id` from a level's `.TRG`.

    Strategy:
    - Look up the classic static mesh's visibility bounding box `vis = (xmin, xmax, ymin, ymax, zmin, zmax)`.
    - Inspect up to `max_placements` instances of `static_id` across rooms in `L`.
    - For each instance at `(sx, sy, sz)` with rotation `rot` in room `ri`:
      transform TRG triangles in that room into the static's unrotated local space `(lx, ly, lz)`,
      select triangles whose centroids AND majority of vertices lie within the padded visibility bbox,
      and reject large axis-aligned room floor/wall quads (spanning >= 760 units flat on an axis plane
      near the outer boundary of the bbox).
    - Pick the placement with the best signal (moderate-to-rich triangle count without wall bloat).
    Returns dict:
      parts: list of (rec_type: int, params: tuple[float,4], V_local: TRG_VDT, I_local: u32, dds_ids: list[int])
      dds_ids: sorted unique DDS texture IDs used
      bbox: [xmin, xmax, ymin, ymax, zmin, zmax]
      ntris: int
      source_room: int
    """
    sm_map = {s[0]: s for s in L.staticmeshes}
    if static_id not in sm_map:
        return None
    sm = sm_map[static_id]
    vx0, vx1, vy0, vy1, vz0, vz1 = sm[2:8]
    if vx0 > vx1:
        vx0, vx1 = vx1, vx0
    if vy0 > vy1:
        vy0, vy1 = vy1, vy0
    if vz0 > vz1:
        vz0, vz1 = vz1, vz0

    # Collect placements across rooms
    placements: list[tuple[int, int, int, int, int]] = []
    for ri, rm in enumerate(L.rooms):
        if ri >= len(T['rooms']):
            continue
        for st in rm.statics:
            sid = st[-1]
            if sid == static_id:
                placements.append((ri, st[0], st[1], st[2], st[3]))
    if not placements:
        return None

    idx_all, V_all = trg_cache if trg_cache is not None else _room_trg_cache(T)
    trg_ids = T['ids']
    pad_xz = max(48.0, 0.14 * max(vx1 - vx0, vz1 - vz0, 256.0))
    pad_y = max(48.0, 0.12 * max(vy1 - vy0, 256.0))
    bx0, bx1 = vx0 - pad_xz, vx1 + pad_xz
    by0, by1 = vy0 - pad_y, vy1 + pad_y
    bz0, bz1 = vz0 - pad_xz, vz1 + pad_xz

    # Prefer placements well inside the room (away from room borders where walls live)
    def border_score(pl: tuple[int, int, int, int, int]) -> float:
        ri, sx, sy, sz, _ = pl
        rm = L.rooms[ri]
        dx = min(sx - rm.x, rm.x + rm.nx * 1024 - sx)
        dz = min(sz - rm.z, rm.z + rm.nz * 1024 - sz)
        return min(dx, dz)

    placements.sort(key=border_score, reverse=True)
    candidates: list[tuple[float, dict[str, Any]]] = []

    for ri, sx, sy, sz, rot_u16 in placements[:max_placements]:
        rm = L.rooms[ri]
        tr = T['rooms'][ri]
        if tr['n44'] <= 0:
            continue
        ang = rot_u16 * (2.0 * math.pi / 65536.0)
        ca, sa = math.cos(ang), math.sin(ang)
        ox, oz = float(sx - rm.x), float(sz - rm.z)
        oy = float(sy)
        # Collect sector floor/ceiling Y heights around the placement to reject room floor/ceiling quads
        sec_ys: set[int] = set()
        six = int((sx - rm.x) // 1024)
        siz = int((sz - rm.z) // 1024)
        for dix in (-1, 0, 1):
            for diz in (-1, 0, 1):
                ix, iz = six + dix, siz + diz
                if 0 <= ix < rm.nx and 0 <= iz < rm.nz:
                    sec = rm.sectors[ix * rm.nz + iz]
                    if sec[3] != -127:
                        sec_ys.add(sec[3] * 256)
                    if sec[5] != -127:
                        sec_ys.add(sec[5] * 256)
        sec_y_arr = np.array(sorted(sec_ys), dtype=np.float32) if sec_ys else np.zeros(0, dtype=np.float32)
        max_r = math.hypot(max(abs(bx0), abs(bx1)), max(abs(bz0), abs(bz1))) + 192.0

        parts_out = []
        used_dds: set[int] = set()
        total_tris = 0
        all_pts = []

        for k in range(tr['n44']):
            rec = list(TRG_REC44.unpack_from(tr['r44'], k * 44))
            rtype = rec[0]
            params = tuple(float(x) for x in rec[1:5])
            s, c1, c2, c3 = rec[5], rec[6], rec[8], rec[10]
            for pass_idx, (ps, pc) in enumerate(((s, c1), (s + c1, c2), (s + c1 + c2, c3))):
                if pc < 3:
                    continue
                t_idx = idx_all[ps:ps + pc].reshape(-1, 3)
                P = V_all['p'][t_idx, :3].astype(np.float32)  # (nt, 3, 3)
                dx = P[:, :, 0] - ox
                dy = P[:, :, 1] - oy
                dz = P[:, :, 2] - oz
                coarse = (
                    (dx.max(1) >= -max_r) & (dx.min(1) <= max_r)
                    & (dz.max(1) >= -max_r) & (dz.min(1) <= max_r)
                    & (dy.max(1) >= by0 - 128.0) & (dy.min(1) <= by1 + 128.0)
                )
                if not np.any(coarse):
                    continue
                t_sub = t_idx[coarse]
                P_sub = P[coarse]
                dx, dy, dz = dx[coarse], dy[coarse], dz[coarse]
                lx = dx * ca - dz * sa
                lz = dx * sa + dz * ca
                ly = dy
                cx = lx.mean(1)
                cy = ly.mean(1)
                cz = lz.mean(1)

                if rtype in (7, 8):
                    # Foliage / tree canopy:
                    # - For tall trees/palms (height >= 900), allow canopy overhang ONLY above the
                    #   ground-grass band (cy <= vy1 - 384). Ground-level foliage (cy > vy1 - 384)
                    #   must stay tightly within the classic trunk/base footprint and NEVER scoop up
                    #   surrounding room lawn grass (fixes TR2 HOUSE:7 dark spiky grass carpet bug!).
                    # - For low bushes/plants (height < 900), stay tightly within the padded bbox.
                    static_h = float(vy1 - vy0)
                    is_lawn_grass_rec = (
                        static_h >= 1000.0
                        and abs(params[1] - 4.0) < 0.25
                        and abs(params[2] - 8.0) < 0.5
                        and abs(params[3] - 0.5) < 0.25
                    )
                    if is_lawn_grass_rec:
                        continue
                    if static_h >= 900.0:
                        canopy = (
                            (cy <= vy1 - 384.0)
                            & (cy >= by0 - 256.0)
                            & (cx >= bx0 - 256.0) & (cx <= bx1 + 256.0)
                            & (cz >= bz0 - 256.0) & (cz <= bz1 + 256.0)
                        )
                        base_band = (
                            (cy > vy1 - 384.0) & (cy <= vy1 + 48.0)
                            & (cx >= vx0 - 48.0) & (cx <= vx1 + 48.0)
                            & (cz >= vz0 - 48.0) & (cz <= vz1 + 48.0)
                            & (lx.min(1) >= vx0 - 96.0) & (lx.max(1) <= vx1 + 96.0)
                            & (lz.min(1) >= vz0 - 96.0) & (lz.max(1) <= vz1 + 96.0)
                        )
                        keep = canopy | base_band
                    else:
                        keep = (
                            (cx >= bx0) & (cx <= bx1)
                            & (cz >= bz0) & (cz <= bz1)
                            & (cy >= by0 - 64.0) & (cy <= by1 + 48.0)
                            & (lx.min(1) >= bx0 - 96.0) & (lx.max(1) <= bx1 + 96.0)
                            & (lz.min(1) >= bz0 - 96.0) & (lz.max(1) <= bz1 + 96.0)
                        )
                    # Reject flat ground-grass carpets accidentally spanning wide under a tall tree
                    if static_h >= 1000.0 and np.any(keep):
                        ky = ly[keep]
                        kx = lx[keep]
                        kz = lz[keep]
                        if (
                            ky.min() > vy1 - 480.0
                            and ky.max() > vy1 - 96.0
                            and (kx.max() - kx.min() > max(vx1 - vx0, 1024.0) * 1.15
                                 or kz.max() - kz.min() > max(vz1 - vz0, 1024.0) * 1.15)
                        ):
                            continue
                else:
                    in_cen = (cx >= bx0) & (cx <= bx1) & (cy >= by0) & (cy <= by1) & (cz >= bz0) & (cz <= bz1)
                    if not np.any(in_cen):
                        continue
                    in_v = (
                        (lx.min(1) >= bx0 - 48) & (lx.max(1) <= bx1 + 48)
                        & (lz.min(1) >= bz0 - 48) & (lz.max(1) <= bz1 + 48)
                        & (ly.min(1) >= by0 - 48) & (ly.max(1) <= by1 + 48)
                    )
                    # Reject flat room floor/ceiling quads aligned with room sector heights
                    wy_span = P_sub[:, :, 1].max(1) - P_sub[:, :, 1].min(1)
                    wx_span = P_sub[:, :, 0].max(1) - P_sub[:, :, 0].min(1)
                    wz_span = P_sub[:, :, 2].max(1) - P_sub[:, :, 2].min(1)
                    on_sec_y = np.zeros(len(P_sub), dtype=bool)
                    if len(sec_y_arr):
                        wy_mean = P_sub[:, :, 1].mean(1)
                        on_sec_y = (wy_span < 10.0) & (np.abs(wy_mean[:, None] - sec_y_arr[None, :]).min(1) < 14.0)
                    # Reject vertical room wall quads sitting right on 1024-unit sector grid lines
                    wx_mod = np.abs(((P_sub[:, :, 0].mean(1) + rm.x + 512.0) % 1024.0) - 512.0)
                    wz_mod = np.abs(((P_sub[:, :, 2].mean(1) + rm.z + 512.0) % 1024.0) - 512.0)
                    on_grid_wall = (
                        ((wx_span < 14.0) & (wx_mod > 490.0) & (wy_span > 220.0))
                        | ((wz_span < 14.0) & (wz_mod > 490.0) & (wy_span > 220.0))
                    )
                    big_slab = ((wx_span > 640.0) & (wy_span < 12.0)) | ((wz_span > 640.0) & (wy_span < 12.0))
                    keep = in_cen & in_v & (~on_sec_y) & (~on_grid_wall) & (~big_slab)
                    # COMPOUND backs its lorry against a tiled wall. Its 48 small
                    # faces evade the large-slab filter and extend past both sides.
                    if static_id == 20 and L.ver == 3 and Path(L.path).stem.upper() == 'COMPOUND':
                        wall = (np.abs(lz + 1536) < .6).all(axis=1)
                        keep &= ~(wall & (np.abs(np.ptp(ly, axis=1)-512) < .6) & (np.ptp(lx, axis=1) > 330))
                if not np.any(keep):
                    continue

                t_keep = t_sub[keep]
                uniq, inv = np.unique(t_keep.ravel(), return_inverse=True)
                v_loc = V_all[uniq].copy()
                # Transform positions & normals into local static space
                vp = v_loc['p'][:, :3].astype(np.float32)
                vdx = vp[:, 0] - ox
                vdy = vp[:, 1] - oy
                vdz = vp[:, 2] - oz
                vlx = vdx * ca - vdz * sa
                vlz = vdx * sa + vdz * ca
                v_loc['p'][:, 0] = np.clip(np.rint(vlx), -32767, 32767).astype(np.int16)
                v_loc['p'][:, 1] = np.clip(np.rint(vdy), -32767, 32767).astype(np.int16)
                v_loc['p'][:, 2] = np.clip(np.rint(vlz), -32767, 32767).astype(np.int16)
                vn = v_loc['n'][:, :3].astype(np.float32) - 127.0
                vnx = vn[:, 0] * ca - vn[:, 2] * sa
                vnz = vn[:, 0] * sa + vn[:, 2] * ca
                v_loc['n'][:, 0] = np.clip(np.rint(vnx + 127.0), 0, 254).astype(np.uint16)
                v_loc['n'][:, 2] = np.clip(np.rint(vnz + 127.0), 0, 254).astype(np.uint16)

                # Record real DDS IDs referenced by these vertices (1-based layer -> trg_ids[layer - 1])
                lays = v_loc['n'][:, 3]
                local_dds = []
                remap_lay = np.zeros(int(lays.max()) + 1 if len(lays) else 1, dtype=np.uint16)
                for l_val in np.unique(lays):
                    lv_i = int(l_val)
                    if 1 <= lv_i <= len(trg_ids):
                        did = int(trg_ids[lv_i - 1])
                        used_dds.add(did)
                        local_dds.append(did)
                        remap_lay[lv_i] = len(local_dds)  # 1-based local index into local_dds
                v_loc['n'][:, 3] = remap_lay[lays]
                i_loc = inv.astype(np.uint32)
                nt_here = len(i_loc) // 3
                total_tris += nt_here
                all_pts.append(v_loc['p'][:, :3].astype(np.float32))
                param_dds: dict[int, int] = {}
                for pk in TRG_LAYER_PARAMS.get(rtype, ()):
                    lay_p = int(params[pk - 1] + 0.5)
                    if 1 <= lay_p <= len(trg_ids):
                        param_dds[pk - 1] = int(trg_ids[lay_p - 1])
                parts_out.append({
                    'origin': (Path(L.path).stem.upper(), ps + np.flatnonzero(coarse)[keep] * 3, (ox, oy, oz, ca, sa)),
                    'rtype': rtype,
                    'pass': pass_idx,
                    'params': params,
                    'param_dds': param_dds,
                    'verts': v_loc,
                    'indices': i_loc,
                    'dds_ids': local_dds,
                })

        if total_tris > 0 and all_pts:
            pts_cat = np.concatenate(all_pts, axis=0)
            lo = pts_cat.min(0)
            hi = pts_cat.max(0)
            # Score: prefer tight match to classic bbox, penalize huge wall spillover
            classic_vol = max(1.0, (vx1 - vx0 + 64) * (vy1 - vy0 + 64) * (vz1 - vz0 + 64))
            hd_vol = max(1.0, float((hi[0] - lo[0] + 64) * (hi[1] - lo[1] + 64) * (hi[2] - lo[2] + 64)))
            vol_ratio = min(hd_vol / classic_vol, classic_vol / hd_vol)
            score = vol_ratio * math.log1p(min(total_tris, 8000)) + 0.0005 * border_score((ri, sx, sy, sz, rot_u16))
            candidates.append((score, {
                'parts': parts_out,
                'dds_ids': sorted(used_dds),
                'bbox': [float(lo[0]), float(hi[0]), float(lo[1]), float(hi[1]), float(lo[2]), float(hi[2])],
                'ntris': total_tris,
                'source_room': ri,
            }))

    if not candidates:
        return None
    candidates.sort(key=lambda x: x[0], reverse=True)
    return candidates[0][1]
