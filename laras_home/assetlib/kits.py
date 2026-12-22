"""Building and terrain kit extractor: cuts TR1-3 room geometry (classic + HD TRG) into reusable pieces.

Every kit is defined by a deterministic recipe (game, level, room_index, crop_sectors, y_clip)
so it can be:
- pre-extracted into catalog/kits/<id>.npz with classic + HD thumbnails for private browsing, AND
- reproduced directly on a player's PC from their own installed TR I-III Remastered files.
"""
from __future__ import annotations

import hashlib
import math
from pathlib import Path
import struct
from typing import Any

import numpy as np

from .objnames import KIND_LABELS_KO, level_names
from .readers import (
    TR1,
    TRG_LAYER_PARAMS,
    TRG_REC44,
    TRG_VDT,
    Level,
    parse_floordata,
    read_trg_vertices,
)

KIT_CAT_LABELS: dict[str, tuple[str, str, str]] = {
    # cat -> (EN label, KO label, catalog kind)
    'house_front': ('House Front / Facade', '건물 정면 / 파사드', 'building_piece'),
    'rooftop': ('Rooftop Block', '옥상 / 지붕 블록', 'building_piece'),
    'temple_wall': ('Temple Wall / Ruins', '신전 벽 / 유적', 'building_piece'),
    'street_corner': ('Street Corner / Alley', '거리 모퉁이 / 골목', 'building_piece'),
    'courtyard': ('Courtyard / Plaza', '안뜰 / 광장', 'building_piece'),
    'tower': ('Tower / Battlement', '탑 / 성벽', 'building_piece'),
    'bridge_arch': ('Archway / Bridge', '아치 / 다리', 'building_piece'),
    'interior_hall': ('Hall / Interior Wing', '홀 / 실내 구역', 'building_piece'),
    'cliff': ('Cliff / Canyon Rock', '절벽 / 협곡 암벽', 'terrain_kit'),
    'garden': ('Garden / Foliage Terrace', '정원 / 수풀 테라스', 'terrain_kit'),
    'shore': ('Shore / Dock / Waterfront', '해안 / 부두 / 수변', 'terrain_kit'),
    'cave': ('Cave / Grotto Arch', '동굴 / 암굴', 'terrain_kit'),
}


def _classify_room_kit(
    game: int, stem: str, ri: int, L: Level, T: dict[str, Any],
    nx: int, nz: int, height_u: float, is_outdoor: bool, is_water: bool,
    has_foliage: bool, has_slopes: bool, has_portals_side: set[str],
    crop_kind: str = 'room',
) -> tuple[str, str]:
    """Classify a room or sub-room cutout into a descriptive kit_category and suffix."""
    _, _, theme = level_names(game, stem)
    if crop_kind in ('facade_n', 'facade_s', 'facade_e', 'facade_w'):
        if theme in ('venice', 'london', 'manor'):
            return 'house_front', crop_kind
        if theme in ('greece', 'egypt', 'peru', 'india', 'china', 'tibet', 'atlantis'):
            return 'temple_wall', crop_kind
        if theme in ('nevada', 'pacific', 'antarctica'):
            return 'cliff' if has_slopes else 'house_front', crop_kind
        return 'house_front', crop_kind
    if crop_kind == 'corner':
        return ('street_corner' if theme in ('venice', 'london', 'manor') else 'temple_wall'), 'corner'

    # Whole-room heuristics by theme + geometry features
    if is_water:
        return 'shore', 'water'
    if theme == 'london':
        if stem in ('ROOFS', 'OFFICE') and is_outdoor:
            return 'rooftop', 'roof'
        if stem == 'STPAUL':
            return 'temple_wall', 'cathedral'
        return 'street_corner' if len(has_portals_side) >= 2 else 'house_front', 'urban'
    if theme == 'venice':
        if is_outdoor and len(has_portals_side) >= 2:
            return 'street_corner', 'canal'
        return 'house_front' if is_outdoor else 'interior_hall', 'venice'
    if theme == 'manor':
        if has_foliage or (is_outdoor and height_u < 4096):
            return 'garden', 'garden'
        return 'courtyard' if is_outdoor else 'interior_hall', 'manor'
    if theme == 'china':
        if stem == 'WALL' and is_outdoor:
            return 'tower' if height_u >= 2560 else 'cliff', 'wall'
        return 'temple_wall' if not has_foliage else 'garden', 'china'
    if theme in ('greece', 'egypt', 'atlantis'):
        if is_outdoor and nx >= 4 and nz >= 4:
            return 'courtyard', 'plaza'
        return 'temple_wall', 'temple'
    if theme == 'peru':
        if has_slopes or not is_outdoor:
            return 'cave' if not is_outdoor else 'cliff', 'peru'
        return 'temple_wall', 'ruins'
    if theme == 'india':
        if has_foliage:
            return 'garden', 'jungle'
        return 'temple_wall' if stem == 'TEMPLE' else 'cliff', 'india'
    if theme == 'pacific':
        if stem == 'SHORE':
            return 'shore' if is_outdoor else 'garden', 'coast'
        if has_foliage:
            return 'garden', 'tropical'
        return 'cliff', 'canyon'
    if theme == 'tibet':
        if stem == 'MONASTRY':
            return 'courtyard' if is_outdoor else 'temple_wall', 'monastery'
        return 'cliff', 'snow'
    if theme == 'nevada':
        return 'cliff' if (stem == 'NEVADA' and has_slopes) else 'house_front', 'nevada'
    if theme in ('rig', 'ship'):
        return 'shore' if is_outdoor else 'interior_hall', 'industrial'
    if theme == 'antarctica':
        return 'cliff' if has_slopes else 'house_front', 'arctic'
    return 'courtyard' if is_outdoor else 'interior_hall', 'room'


def extract_kit_from_room(
    L: Level,
    T: dict[str, Any],
    room_idx: int,
    crop_sectors: tuple[int, int, int, int] | None = None,
    y_clip: tuple[int, int] | None = None,
    trg_cache: tuple[np.ndarray, np.ndarray] | None = None,
) -> dict[str, Any] | None:
    """Extract classic + HD TRG geometry, portals, and floor hints for a room or sub-room crop.

    crop_sectors = (ix0, ix1, iz0, iz1) in room-local sector indices [ix0..ix1), [iz0..iz1).
    Output coordinates are shifted so:
      x in [0, width], z in [0, depth], and floor base (median/max y) is aligned near y = 0 (y <= 0 extends up).
    """
    if room_idx < 0 or room_idx >= len(L.rooms) or room_idx >= len(T['rooms']):
        return None
    rm = L.rooms[room_idx]
    tr = T['rooms'][room_idx]
    if tr['n44'] <= 0 or (len(rm.quads) == 0 and len(rm.tris) == 0):
        return None

    ix0, ix1, iz0, iz1 = crop_sectors if crop_sectors is not None else (0, rm.nx, 0, rm.nz)
    ix0 = max(0, min(rm.nx - 1, ix0))
    ix1 = max(ix0 + 1, min(rm.nx, ix1))
    iz0 = max(0, min(rm.nz - 1, iz0))
    iz1 = max(iz0 + 1, min(rm.nz, iz1))

    # Room-local spatial bounds of the crop
    x_lo, x_hi = ix0 * 1024.0, ix1 * 1024.0
    z_lo, z_hi = iz0 * 1024.0, iz1 * 1024.0
    y_min_clip = float(y_clip[0]) if y_clip is not None else -32768.0
    y_max_clip = float(y_clip[1]) if y_clip is not None else 32767.0

    # ---- 1. Floor hints from sector grid ----
    nx_c, nz_c = ix1 - ix0, iz1 - iz0
    floor_grid: list[list[int | None]] = []
    ceil_grid: list[list[int | None]] = []
    walkable = 0
    walls = 0
    has_slopes = False
    has_climb = False
    floor_ys: list[int] = []
    for ix in range(ix0, ix1):
        frow: list[int | None] = []
        crow: list[int | None] = []
        for iz in range(iz0, iz1):
            sec = rm.sectors[ix * rm.nz + iz]
            fl, cl = sec[3], sec[5]
            if fl == -127 or cl == -127:
                walls += 1
                frow.append(None)
                crow.append(None)
            else:
                walkable += 1
                fy, cy = int(fl * 256), int(cl * 256)
                frow.append(fy)
                crow.append(cy)
                floor_ys.append(fy)
            if sec[0]:
                for w, _d in parse_floordata(L.floordata, sec[0], L.ver):
                    ft = w & 0x1F
                    if ft in (2, 3, 7, 8, 9, 10):
                        has_slopes = True
                    elif ft == 6:
                        has_climb = True
        floor_grid.append(frow)
        ceil_grid.append(crow)

    # Determine base Y (align bottom floor to y = 0 so placing at (x, y_ground, z) sits cleanly on ground!)
    if floor_ys:
        base_y = int(max(floor_ys))
    else:
        base_y = int(rm.yb)

    # Normalize floor_grid / ceil_grid relative to base_y (in clicks / TR units)
    floor_rel = [[(v - base_y) if v is not None else None for v in row] for row in floor_grid]
    ceil_rel = [[(v - base_y) if v is not None else None for v in row] for row in ceil_grid]

    # ---- 2. Classic room geometry inside crop ----
    rv_arr = np.array([[v[0], v[1], v[2], v[3]] for v in rm.verts], dtype=np.int32) if rm.verts else np.zeros((0, 4), np.int32)
    classic_quads = []
    classic_tris = []
    classic_ot_used: set[int] = set()
    classic_tiles_used: set[int] = set()
    used_v_set: set[int] = set()
    eps = 64.0

    def in_crop_pts(pts: np.ndarray) -> bool:
        c = pts.mean(0)
        return (
            (x_lo - eps <= c[0] <= x_hi + eps)
            and (z_lo - eps <= c[2] <= z_hi + eps)
            and (y_min_clip - eps <= c[1] <= y_max_clip + eps)
            and (pts[:, 0].min() >= x_lo - 512) and (pts[:, 0].max() <= x_hi + 512)
            and (pts[:, 2].min() >= z_lo - 512) and (pts[:, 2].max() <= z_hi + 512)
        )

    if len(rv_arr):
        for q in rm.quads:
            if max(q[:4]) >= len(rv_arr):
                continue
            pts = rv_arr[list(q[:4]), :3].astype(np.float32)
            if in_crop_pts(pts):
                ot_i = q[4] & 0x7FFF
                if ot_i < len(L.objtex):
                    classic_quads.append(q)
                    classic_ot_used.add(ot_i)
                    classic_tiles_used.add(L.objtex[ot_i][1] & 0x7FFF)
                    used_v_set.update(q[:4])
        for t in rm.tris:
            if max(t[:3]) >= len(rv_arr):
                continue
            pts = rv_arr[list(t[:3]), :3].astype(np.float32)
            if in_crop_pts(pts):
                ot_i = t[3] & 0x7FFF
                if ot_i < len(L.objtex):
                    classic_tris.append(t)
                    classic_ot_used.add(ot_i)
                    classic_tiles_used.add(L.objtex[ot_i][1] & 0x7FFF)
                    used_v_set.update(t[:3])

    if not classic_quads and not classic_tris:
        return None

    # Compact classic vertices shifted to local (x - x_lo, y - base_y, z - z_lo)
    v_order = sorted(used_v_set)
    v_remap = {old_i: new_i for new_i, old_i in enumerate(v_order)}
    c_verts = np.zeros((len(v_order), 4), dtype=np.int16)
    for new_i, old_i in enumerate(v_order):
        vx, vy, vz, vl = rv_arr[old_i]
        c_verts[new_i, 0] = int(np.clip(vx - int(x_lo), -32767, 32767))
        c_verts[new_i, 1] = int(np.clip(vy - base_y, -32767, 32767))
        c_verts[new_i, 2] = int(np.clip(vz - int(z_lo), -32767, 32767))
        c_verts[new_i, 3] = int(np.clip(vl, -32767, 32767))

    c_quads = np.array(
        [[v_remap[q[0]], v_remap[q[1]], v_remap[q[2]], v_remap[q[3]], q[4] & 0x7FFF] for q in classic_quads],
        dtype=np.uint16,
    ) if classic_quads else np.zeros((0, 5), dtype=np.uint16)
    c_tris = np.array(
        [[v_remap[t[0]], v_remap[t[1]], v_remap[t[2]], t[3] & 0x7FFF] for t in classic_tris],
        dtype=np.uint16,
    ) if classic_tris else np.zeros((0, 4), dtype=np.uint16)

    # ---- 3. HD TRG geometry inside crop ----
    if trg_cache is not None:
        idx_all, V_all = trg_cache
    else:
        blob = T['blob']
        ni = struct.unpack_from('<I', blob, 0)[0]
        idx_all = np.frombuffer(blob, '<u4', ni, 8)
        V_all = read_trg_vertices(blob)

    trg_ids = T['ids']
    hd_parts: list[dict[str, Any]] = []
    hd_dds_set: set[int] = set()
    hd_tris_total = 0
    has_foliage = False
    all_hd_pts = []

    for k in range(tr['n44']):
        rec = list(TRG_REC44.unpack_from(tr['r44'], k * 44))
        rtype = rec[0]
        if rtype == 2:
            continue  # drop indoor volumetric light-beam / sunbeam quads that float outdoors
        params = tuple(float(x) for x in rec[1:5])
        s, c1, c2, c3 = rec[5], rec[6], rec[8], rec[10]
        for pass_idx, (ps, pc) in enumerate(((s, c1), (s + c1, c2), (s + c1 + c2, c3))):
            if pc < 3:
                continue
            t_idx = idx_all[ps:ps + pc].reshape(-1, 3)
            P = V_all['p'][t_idx, :3].astype(np.float32)
            cen = P.mean(1)
            keep = (
                (cen[:, 0] >= x_lo - 48.0) & (cen[:, 0] <= x_hi + 48.0)
                & (cen[:, 2] >= z_lo - 48.0) & (cen[:, 2] <= z_hi + 48.0)
                & (cen[:, 1] >= y_min_clip - 48.0) & (cen[:, 1] <= y_max_clip + 48.0)
                & (P[:, :, 0].min(1) >= x_lo - 384.0) & (P[:, :, 0].max(1) <= x_hi + 384.0)
                & (P[:, :, 2].min(1) >= z_lo - 384.0) & (P[:, :, 2].max(1) <= z_hi + 384.0)
            )
            if not np.any(keep):
                continue
            if rtype in (7, 8):
                has_foliage = True
            t_keep = t_idx[keep]
            uniq, inv = np.unique(t_keep.ravel(), return_inverse=True)
            v_loc = V_all[uniq].copy()
            v_loc['p'][:, 0] = np.clip(v_loc['p'][:, 0].astype(np.int32) - int(x_lo), -32767, 32767).astype(np.int16)
            v_loc['p'][:, 1] = np.clip(v_loc['p'][:, 1].astype(np.int32) - base_y, -32767, 32767).astype(np.int16)
            v_loc['p'][:, 2] = np.clip(v_loc['p'][:, 2].astype(np.int32) - int(z_lo), -32767, 32767).astype(np.int16)

            lays = v_loc['n'][:, 3]
            local_dds: list[int] = []
            remap_lay = np.zeros(int(lays.max()) + 1 if len(lays) else 1, dtype=np.uint16)
            for l_val in np.unique(lays):
                lvi = int(l_val)
                if 1 <= lvi <= len(trg_ids):
                    did = int(trg_ids[lvi - 1])
                    hd_dds_set.add(did)
                    local_dds.append(did)
                    remap_lay[lvi] = len(local_dds)
            v_loc['n'][:, 3] = remap_lay[lays]
            i_loc = inv.astype(np.uint32)
            hd_tris_total += len(i_loc) // 3
            all_hd_pts.append(v_loc['p'][:, :3].astype(np.float32))
            param_dds: dict[int, int] = {}
            for pk in TRG_LAYER_PARAMS.get(rtype, ()):
                lay_p = int(params[pk - 1] + 0.5)
                if 1 <= lay_p <= len(trg_ids):
                    param_dds[pk - 1] = int(trg_ids[lay_p - 1])
            hd_parts.append({
                'origin': (Path(L.path).stem.upper(), ps + np.flatnonzero(keep) * 3, (int(x_lo), base_y, int(z_lo), 1, 0)),
                'rtype': rtype,
                'pass': pass_idx,
                'params': params,
                'param_dds': param_dds,
                'verts': v_loc,
                'indices': i_loc,
                'dds_ids': local_dds,
            })

    if hd_tris_total == 0:
        return None

    # ---- 4. Portals / openings inside crop ----
    portals_out = []
    portal_sides: set[str] = set()
    for p in rm.portals:
        pv = np.array(p['verts'], dtype=np.float32)
        pc = pv.mean(0)
        if not (x_lo - 128 <= pc[0] <= x_hi + 128 and z_lo - 128 <= pc[2] <= z_hi + 128):
            continue
        nx_p, ny_p, nz_p = p['normal']
        if abs(ny_p) >= max(abs(nx_p), abs(nz_p)):
            side = 'DOWN' if ny_p > 0 else 'UP'
        elif abs(nx_p) >= abs(nz_p):
            side = 'E' if nx_p > 0 else 'W'
        else:
            side = 'N' if nz_p > 0 else 'S'
        portal_sides.add(side)
        loc_v = pv - np.array([x_lo, base_y, z_lo], dtype=np.float32)
        lo_p, hi_p = loc_v.min(0), loc_v.max(0)
        w_blk = round(float(max(hi_p[0] - lo_p[0], hi_p[2] - lo_p[2])) / 1024.0, 2)
        h_blk = round(float(hi_p[1] - lo_p[1]) / 1024.0, 2)
        portals_out.append({
            'side': side,
            'to_room': int(p['room']),
            'local_bbox': [
                round(float(lo_p[0]), 1), round(float(hi_p[0]), 1),
                round(float(lo_p[1]), 1), round(float(hi_p[1]), 1),
                round(float(lo_p[2]), 1), round(float(hi_p[2]), 1),
            ],
            'width_blocks': w_blk,
            'height_blocks': h_blk,
        })

    pts_cat = np.concatenate(all_hd_pts, axis=0)
    lo = pts_cat.min(0)
    hi = pts_cat.max(0)
    bbox = [
        round(float(lo[0]), 1), round(float(hi[0]), 1),
        round(float(lo[1]), 1), round(float(hi[1]), 1),
        round(float(lo[2]), 1), round(float(hi[2]), 1),
    ]
    size_blocks = [
        round(abs(bbox[1] - bbox[0]) / 1024.0, 2),
        round(abs(bbox[3] - bbox[2]) / 1024.0, 2),
        round(abs(bbox[5] - bbox[4]) / 1024.0, 2),
    ]
    is_water = bool(rm.flags & 1)
    is_outdoor = bool(rm.flags & 0x08) or (L.ver == TR1 and bool(rm.flags & 0x100))

    # Content hash
    h = hashlib.sha1()
    h.update(f'kit:{L.ver}:{Path(L.path).stem.upper()}:{room_idx}:{ix0}:{ix1}:{iz0}:{iz1}'.encode())
    h.update(c_verts.tobytes())
    h.update(struct.pack('<III', len(c_quads), len(c_tris), hd_tris_total))
    kit_hash = h.hexdigest()[:16]

    return {
        'hash': kit_hash,
        'room_index': room_idx,
        'crop_sectors': [ix0, ix1, iz0, iz1],
        'y_clip': [int(y_clip[0]), int(y_clip[1])] if y_clip is not None else None,
        'base_y': base_y,
        'bbox': bbox,
        'size_blocks': size_blocks,
        'classic_verts': c_verts,
        'classic_quads': c_quads,
        'classic_tris': c_tris,
        'classic_tiles': sorted(classic_tiles_used),
        'classic_ot_used': sorted(classic_ot_used),
        'classic_tri_count': int(len(c_quads) * 2 + len(c_tris)),
        'hd_parts': hd_parts,
        'hd_textures': sorted(hd_dds_set),
        'hd_tri_count': hd_tris_total,
        'portals': portals_out,
        'portal_sides': portal_sides,
        'has_foliage': has_foliage,
        'floor_hints': {
            'nx': nx_c,
            'nz': nz_c,
            'walkable_cells': walkable,
            'wall_cells': walls,
            'floor_grid': floor_rel,
            'ceil_grid': ceil_rel,
            'has_slopes': has_slopes,
            'has_climb': has_climb,
            'is_water': is_water,
            'is_outdoor': is_outdoor,
        },
    }


def save_kit_npz(path: Path, kit: dict[str, Any]) -> None:
    """Save classic + HD kit geometry to a compact compressed .npz file."""
    payload: dict[str, Any] = {
        'classic_verts': kit['classic_verts'],
        'classic_quads': kit['classic_quads'],
        'classic_tris': kit['classic_tris'],
        'n_hd_parts': np.array([len(kit['hd_parts'])], dtype=np.int32),
    }
    for i, part in enumerate(kit['hd_parts']):
        payload[f'hd_{i}_rtype'] = np.array([part['rtype'], part['pass']], dtype=np.int32)
        payload[f'hd_{i}_params'] = np.array(part['params'], dtype=np.float32)
        payload[f'hd_{i}_verts'] = part['verts']
        payload[f'hd_{i}_indices'] = part['indices']
        payload[f'hd_{i}_dds'] = np.array(part['dds_ids'], dtype=np.uint16)
    path.parent.mkdir(parents=True, exist_ok=True)
    np.savez_compressed(path, **payload)


def load_kit_npz(path: Path) -> dict[str, Any]:
    """Load classic + HD kit geometry from a saved .npz file."""
    z = np.load(path, allow_pickle=False)
    n_hd = int(z['n_hd_parts'][0])
    hd_parts = []
    for i in range(n_hd):
        rp = z[f'hd_{i}_rtype']
        hd_parts.append({
            'rtype': int(rp[0]),
            'pass': int(rp[1]),
            'params': tuple(float(x) for x in z[f'hd_{i}_params']),
            'verts': z[f'hd_{i}_verts'],
            'indices': z[f'hd_{i}_indices'],
            'dds_ids': [int(x) for x in z[f'hd_{i}_dds']],
        })
    return {
        'classic_verts': z['classic_verts'],
        'classic_quads': z['classic_quads'],
        'classic_tris': z['classic_tris'],
        'hd_parts': hd_parts,
    }


def kit_classic_to_render_tris(L: Level, kit: dict[str, Any]) -> dict[str, Any]:
    """Convert extracted classic kit geometry into render-ready triangle dict for renderer.py."""
    cv = kit['classic_verts'][:, :3].astype(np.float32)
    pos_l, nrm_l, uv_l, tile_l, col_l = [], [], [], [], []
    n_ot = len(L.objtex)

    def add_poly(vids: list[int], ot_i: int) -> None:
        if ot_i >= n_ot:
            return
        _attr, tile_w, uv4 = L.objtex[ot_i]
        t_idx = tile_w & 0x7FFF
        uvs = [(float(c[1]), float(c[3])) for c in uv4[:len(vids)]]
        tris = ((0, 1, 2), (0, 2, 3)) if len(vids) == 4 else ((0, 1, 2),)
        for tri in tris:
            p0, p1, p2 = cv[vids[tri[0]]], cv[vids[tri[1]]], cv[vids[tri[2]]]
            fn = np.cross(p1 - p0, p2 - p0)
            fl = float(np.linalg.norm(fn))
            fn = (fn / fl) if fl > 1e-5 else np.array([0.0, -1.0, 0.0], np.float32)
            pos_l.append((p0, p1, p2))
            nrm_l.append((fn, fn, fn))
            uv_l.append((uvs[tri[0]], uvs[tri[1]], uvs[tri[2]]))
            tile_l.append(t_idx)
            col_l.append((255, 255, 255))

    for q in kit['classic_quads']:
        add_poly([int(q[0]), int(q[1]), int(q[2]), int(q[3])], int(q[4]))
    for t in kit['classic_tris']:
        add_poly([int(t[0]), int(t[1]), int(t[2])], int(t[3]))

    if not pos_l:
        return {
            'pos': np.zeros((0, 3, 3), np.float32),
            'nrm': np.zeros((0, 3, 3), np.float32),
            'uv': np.zeros((0, 3, 2), np.float32),
            'tile': np.zeros((0,), np.int32),
            'col': np.zeros((0, 3), np.uint8),
            'ot_indices': set(),
            'tile_indices': set(),
        }
    return {
        'pos': np.asarray(pos_l, dtype=np.float32),
        'nrm': np.asarray(nrm_l, dtype=np.float32),
        'uv': np.asarray(uv_l, dtype=np.float32),
        'tile': np.asarray(tile_l, dtype=np.int32),
        'col': np.asarray(col_l, dtype=np.uint8),
        'ot_indices': set(),
        'tile_indices': set(int(x) for x in tile_l),
    }


def select_level_kit_specs(L: Level, T: dict[str, Any], max_kits: int = 6) -> list[dict[str, Any]]:
    """Automatically discover the best architectural & terrain kit pieces in a level.

    Picks:
    1. Compact-to-medium well-featured whole rooms (2..10 blocks footprint, rich HD geometry,
       architectural walls/courtyards/gardens/cliffs/rooftops).
    2. Facade & corner slices cut from larger iconic outdoor rooms (2..5 blocks deep strips along
       walled perimeters, so house fronts, temple walls, battlements, and street corners can be
       placed cleanly as standalone scenery!).
    """
    candidates: list[tuple[float, dict[str, Any]]] = []
    n_rooms = min(len(L.rooms), len(T['rooms']))
    blob = T['blob']
    ni = struct.unpack_from('<I', blob, 0)[0]
    idx_all = np.frombuffer(blob, '<u4', ni, 8)
    V_all = read_trg_vertices(blob)
    trg_cache = (idx_all, V_all)

    for ri in range(n_rooms):
        rm = L.rooms[ri]
        tr = T['rooms'][ri]
        if tr['n44'] <= 0 or rm.nx < 3 or rm.nz < 3:
            continue
        # Count HD tris in room quickly
        hd_tris = 0
        has_fol = False
        for k in range(tr['n44']):
            rec = TRG_REC44.unpack_from(tr['r44'], k * 44)
            hd_tris += (rec[6] + rec[8] + rec[10]) // 3
            if rec[0] in (7, 8):
                has_fol = True
        if hd_tris < 120:
            continue
        is_water = bool(rm.flags & 1)
        is_outdoor = bool(rm.flags & 0x08) or (L.ver == TR1 and bool(rm.flags & 0x100))
        height_u = abs(rm.yb - rm.yt)

        # Candidate A: compact whole room (3..9 blocks wide & deep, not bloated)
        if 3 <= rm.nx <= 10 and 3 <= rm.nz <= 10 and hd_tris <= 18000 and height_u <= 7168:
            # Score: outdoor/foliage/varied geometry get a boost; prefer human-scale buildings/courtyards
            score = math.log1p(min(hd_tris, 8000))
            if is_outdoor:
                score += 2.2
            if has_fol:
                score += 1.4
            if is_water:
                score -= 1.2
            if 4 <= rm.nx <= 8 and 4 <= rm.nz <= 8:
                score += 1.0
            candidates.append((score, {
                'room_index': ri,
                'crop_sectors': (0, rm.nx, 0, rm.nz),
                'crop_kind': 'room',
            }))

        # Candidate B: facade slice (strip of width 4..6, depth 2..3) along a solid perimeter of a large outdoor room
        if (rm.nx >= 6 or rm.nz >= 6) and (is_outdoor or hd_tris >= 800):
            mid_x = max(0, rm.nx // 2 - 2)
            mid_z = max(0, rm.nz // 2 - 2)
            slice_specs = [
                ('facade_n', (mid_x, min(rm.nx, mid_x + 5), max(0, rm.nz - 3), rm.nz)),
                ('facade_w', (0, min(rm.nx, 3), mid_z, min(rm.nz, mid_z + 5))),
                ('corner', (0, min(rm.nx, 4), 0, min(rm.nz, 4))),
            ]
            for ckind, box in slice_specs:
                sx0, sx1, sz0, sz1 = box
                if (sx1 - sx0) < 2 or (sz1 - sz0) < 2:
                    continue
                # Check that the slice actually has geometry & mix of wall/open sectors
                n_walk = 0
                n_wall = 0
                for ix in range(sx0, sx1):
                    for iz in range(sz0, sz1):
                        s = rm.sectors[ix * rm.nz + iz]
                        if s[3] == -127:
                            n_wall += 1
                        else:
                            n_walk += 1
                if n_walk == 0:
                    continue
                score = math.log1p(min(hd_tris, 10000)) * 0.85 + (1.8 if is_outdoor else 0.4) + (1.2 if n_wall > 0 else 0.0)
                if has_fol:
                    score += 0.8
                candidates.append((score, {
                    'room_index': ri,
                    'crop_sectors': box,
                    'crop_kind': ckind,
                }))

    candidates.sort(key=lambda x: x[0], reverse=True)
    selected = []
    seen_rooms: set[int] = set()
    seen_cats: dict[str, int] = {}
    for _, spec in candidates:
        ri = spec['room_index']
        if ri in seen_rooms:
            continue
        kit = extract_kit_from_room(L, T, ri, spec['crop_sectors'], trg_cache=trg_cache)
        if kit is None or kit['hd_tri_count'] < 80 or kit['classic_tri_count'] < 8:
            continue
        # Reject super thin flat floors with no vertical structure (height < 0.7 blocks)
        if kit['size_blocks'][1] < 0.7:
            continue
        # Reject oversized monolithic slabs (> 10 blocks footprint)
        if kit['size_blocks'][0] > 11.5 or kit['size_blocks'][2] > 11.5:
            continue
        stem = Path(L.path).stem.upper()
        cat, _suf = _classify_room_kit(
            L.ver, stem, ri, L, T,
            kit['floor_hints']['nx'], kit['floor_hints']['nz'],
            kit['size_blocks'][1] * 1024.0,
            kit['floor_hints']['is_outdoor'], kit['floor_hints']['is_water'],
            kit['has_foliage'], kit['floor_hints']['has_slopes'],
            kit['portal_sides'], spec['crop_kind'],
        )
        # Encourage category variety per level (at most 2 of the exact same category per level)
        if seen_cats.get(cat, 0) >= 2 and len(candidates) > max_kits * 2:
            continue
        seen_rooms.add(ri)
        seen_cats[cat] = seen_cats.get(cat, 0) + 1
        kit['kit_category'] = cat
        kit['crop_kind'] = spec['crop_kind']
        selected.append(kit)
        if len(selected) >= max_kits:
            break
    return selected
