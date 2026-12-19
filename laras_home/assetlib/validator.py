"""Strict post-build GYM validator: parses built files back from disk and fails loudly.

Checks every TR1 + Remastered + TRR invariant before any build is handed over:
1. GYM.PHD (version 0x20, 22-byte item records) + GYM.PDP read-back:
   - Every placed item: room < room_count, (x, z) inside room's sector grid, floor sector exists,
     walkable floor check (outside stock Room 97 museum plinths), loaded moveable/sprite model
     in PHD & PDP (matching nmeshes <= 32), unsafe/overflow slot guard (e.g. slot 30 Skater
     n30+n29 > 33 joint-matrix smash), valid anim_index, all anims / statechanges / dispatches /
     commands in range, all frame buffers in range with valid nmesh headers, mesh tree in range.
   - Every static mesh & moveable mesh & room mesh reference: meshptrs, meshdata parse,
     objtex < len(objtex) <= 4096, tiles8 <= 120, room verts <= 4096, portals, room statics,
     sectors, boxes, overlaps, floordata.
2. Companion headers:
   - GYM.DRV: PHY2 pdp_size, CAB2 phd_size, and optional VEH2 phd_size/pdp_size match exact bytes.
   - GYM.MOT: MOT1 pdp_size matches exact GYM.PDP byte size.
   - GYM.TEX: layer count == len(objtex).
   - GYM.TRG: room count == len(rooms) + 1, record index ranges & vertex indices in bounds,
     size < 2 GiB - 1, HD texture layer budget <= 2047 (wide_tex).
   - Optional GYM.MAP / staged ITEM/*.TRM / TEX/*.DDS cross-checks (joint index & texture existence).
"""
from __future__ import annotations

import argparse
import json
import math
from pathlib import Path
import struct
import sys
from typing import Any

import numpy as np
from PIL import Image

from .ground import (
    DEFAULT_MAX_ADDED_TRIS_PER_ROOM,
    DEFAULT_MAX_GROUND_CLEARANCE,
    GroundSampler,
    trg_room_triangle_counts,
)
from .limits import (
    MAX_ANIMS,
    MAX_COMMANDS,
    MAX_DISPATCHES,
    MAX_FLOORDATA,
    MAX_HD_LAYERS_STOCK,
    MAX_HD_LAYERS_TRR,
    MAX_ITEM_JOINT_MATRICES,
    MAX_ITEMS_ORIGINAL,
    MAX_ITEMS_TR1R,
    MAX_OBJTEX,
    MAX_ROOM_VERTS,
    MAX_ROOMS,
    MAX_SKIN_BONES,
    MAX_STATECHANGES,
    MAX_STATIC_SLOTS,
    MAX_TILES8,
    MAX_TRG_STOCK_BYTES,
    MAX_TRG_TRR_BYTES,
    TR1_SLOT_NAMES,
    TR1_SUPPORTED_TRG_RTYPES,
    LimitReport,
    collect_trm_tex_ids,
)
from .readers import (
    TR1,
    TRG_ENGINE_IDS,
    TRG_REC44,
    AnimSet,
    parse_classic_mesh,
    parse_drv_phy2,
    parse_floordata,
    read_level,
    read_map,
    read_pdp_raw,
    read_tex,
    read_trg,
    read_trm,
)

# Stock Westborough Room 97 museum display cases sit on decorative pedestal wall sectors (-127).
MUSEUM_PLINTH_ROOM = 97
MUSEUM_PLINTH_OIDS = frozenset({
    99, 100, 101, 102, 104, 105, 106, 108, 109,
    114, 115, 116, 117, 127, 134, 135, 136, 150,
})


class BuildValidationError(RuntimeError):
    """Raised loudly when a built GYM stage fails post-build read-back validation."""

    def __init__(self, report: LimitReport):
        self.report = report
        super().__init__(report.summary_text())


def _resolve_layout(target_dir: Path) -> tuple[Path, Path | None, Path | None]:
    """Accept either a DATA dir (contains GYM.PHD) or a stage root (contains DATA/GYM.PHD)."""
    if (target_dir / 'GYM.PHD').is_file():
        parent = target_dir.parent
        item_d = (parent / 'ITEM') if (parent / 'ITEM').is_dir() else None
        tex_d = (parent / 'TEX') if (parent / 'TEX').is_dir() else None
        return target_dir, item_d, tex_d
    if (target_dir / 'DATA' / 'GYM.PHD').is_file():
        item_d = (target_dir / 'ITEM') if (target_dir / 'ITEM').is_dir() else None
        tex_d = (target_dir / 'TEX') if (target_dir / 'TEX').is_dir() else None
        return target_dir / 'DATA', item_d, tex_d
    raise FileNotFoundError(f'GYM.PHD not found in {target_dir} or {target_dir / "DATA"}')


def _check_animset(
    label: str,
    aset: AnimSet,
    placed_oids: set[int],
    errors: list[str],
    strict_all_nmesh_oids: set[int] | None = None,
) -> None:
    if len(aset.anims) > MAX_ANIMS:
        errors.append(f'{label}: anims {len(aset.anims)} > {MAX_ANIMS}')
    if len(aset.sc) > MAX_STATECHANGES:
        errors.append(f'{label}: statechanges {len(aset.sc)} > {MAX_STATECHANGES}')
    if len(aset.disp) > MAX_DISPATCHES:
        errors.append(f'{label}: dispatches {len(aset.disp)} > {MAX_DISPATCHES}')
    if len(aset.cmds) > MAX_COMMANDS:
        errors.append(f'{label}: commands {len(aset.cmds)} > {MAX_COMMANDS}')

    n_an = len(aset.anims)
    n_sc = len(aset.sc)
    n_dp = len(aset.disp)
    n_cm = len(aset.cmds)
    n_fr = len(aset.frames)
    n_tr = len(aset.trees)

    # Validate statechanges & dispatches tables globally
    for si, s in enumerate(aset.sc):
        if s[1] + s[2] > n_dp:
            errors.append(f'{label}: statechange[{si}] dispatch range {s[2]}+{s[1]} > {n_dp}')
            break
    for di, d in enumerate(aset.disp):
        if not (0 <= d[2] < n_an):
            errors.append(f'{label}: dispatch[{di}] target anim {d[2]} outside 0..{n_an - 1}')
            break

    # Validate every moveable's skeleton, anim_index, anim block, and frame data range
    for mov in aset.movs:
        oid, nmesh, _mesh0, tree0, frame0, a0 = mov
        if nmesh <= 0 or nmesh > MAX_SKIN_BONES:
            errors.append(f'{label}: moveable {oid} invalid nmeshes={nmesh} (must be 1..{MAX_SKIN_BONES})')
            continue
        need_tree = max(0, nmesh - 1) * 4
        if tree0 < 0 or tree0 + need_tree > n_tr:
            errors.append(f'{label}: moveable {oid} meshtree {tree0}+{need_tree} > {n_tr}')
        if frame0 < 0 or frame0 + 20 > n_fr:
            errors.append(f'{label}: moveable {oid} frame_offset {frame0} out of range (len={n_fr})')
        if a0 == 0xFFFF:
            if oid in placed_oids:
                errors.append(f'{label}: placed moveable {oid} has no animations (anim_index=0xFFFF)')
            continue
        if not (0 <= a0 < n_an):
            errors.append(f'{label}: moveable {oid} anim_index={a0} out of range 0..{n_an - 1}')
            continue

        cnt = min(aset.anim_count(mov), n_an - a0)
        if cnt <= 0:
            errors.append(f'{label}: moveable {oid} has zero anim_count at a0={a0}')
            continue

        strict_oid = bool(strict_all_nmesh_oids and oid in strict_all_nmesh_oids)
        for rel in range(cnt):
            ai = a0 + rel
            a = aset.anims[ai]
            foff, rate, _fsz, _st, _spd, _acc, fs, fe, nxta, nxtf, nsc_a, sc0, ncmd_a, cmd0 = a
            if rate <= 0:
                errors.append(f'{label}: oid {oid} anim[{ai}] (rel {rel}) has invalid rate={rate}')
                break
            if not (0 <= fs <= fe < 32768):
                errors.append(f'{label}: oid {oid} anim[{ai}] (rel {rel}) invalid frame range {fs}..{fe}')
                break
            if not (0 <= nxta < n_an):
                errors.append(f'{label}: oid {oid} anim[{ai}] (rel {rel}) next_anim={nxta} out of range 0..{n_an - 1}')
                break
            if not (0 <= nxtf < 32768):
                errors.append(f'{label}: oid {oid} anim[{ai}] (rel {rel}) next_frame={nxtf} out of range')
                break
            if nsc_a and (sc0 + nsc_a > n_sc):
                errors.append(f'{label}: oid {oid} anim[{ai}] statechanges {sc0}+{nsc_a} > {n_sc}')
                break
            if ncmd_a and (cmd0 >= n_cm):
                errors.append(f'{label}: oid {oid} anim[{ai}] commands offset {cmd0} >= {n_cm}')
                break
            if foff < 0 or foff + 20 > n_fr:
                errors.append(f'{label}: oid {oid} anim[{ai}] frame_offset={foff} out of range (len={n_fr})')
                break

            nm_hdr = struct.unpack_from('<H', aset.frames, foff + 18)[0]
            if nm_hdr <= 0 or nm_hdr > MAX_SKIN_BONES:
                errors.append(
                    f'{label}: oid {oid} anim[{ai}] (rel {rel}) frame0 nmesh={nm_hdr} out of 1..{MAX_SKIN_BONES}'
                )
                break
            # Initial animation (rel=0, loaded by InitialiseItem) and all newly imported anims must match mov.nmeshes
            if (rel == 0 or strict_oid) and nm_hdr != nmesh:
                errors.append(
                    f'{label}: oid {oid} anim[{ai}] (rel {rel}) frame0 nmesh={nm_hdr} != moveable nmeshes={nmesh}'
                )
                break

            stride = 20 + 4 * nm_hdr
            nkeys_ceil = max(1, math.ceil((fe - fs) / rate) + 1)
            if foff + nkeys_ceil * stride > n_fr:
                errors.append(
                    f'{label}: oid {oid} anim[{ai}] (rel {rel}) frame data {foff}+{nkeys_ceil}*{stride} > {n_fr}'
                )
                break
            if rel == 0 or strict_oid:
                nkeys_floor = max(1, (fe - fs) // rate + 1)
                for k in range(nkeys_floor):
                    knm = struct.unpack_from('<H', aset.frames, foff + k * stride + 18)[0]
                    if knm != nmesh:
                        errors.append(
                            f'{label}: oid {oid} anim[{ai}] (rel {rel}) key {k} nmesh={knm} != {nmesh}'
                        )
                        break


def validate_gym_build(
    target_dir: str | Path,
    *,
    extra_item_dirs: tuple[Path, ...] = (),
    extra_tex_dirs: tuple[Path, ...] = (),
    strict_256_items: bool = False,
    fail_on_error: bool = True,
    imported_moveable_slots: set[int] | None = None,
    max_ground_clearance: float | None = DEFAULT_MAX_GROUND_CLEARANCE,
    max_added_tris_per_room: int | None = DEFAULT_MAX_ADDED_TRIS_PER_ROOM,
    max_trg_bytes: int | None = None,
    max_hd_layers: int | None = None,
) -> LimitReport:
    """Parse built GYM files back from disk and verify every engine invariant.

    Raises BuildValidationError when `fail_on_error=True` and any error is found.
    """
    tdir = Path(target_dir)
    data_dir, stage_item_dir, stage_tex_dir = _resolve_layout(tdir)
    errors: list[str] = []
    warnings: list[str] = []

    phd_path = data_dir / 'GYM.PHD'
    pdp_path = data_dir / 'GYM.PDP'
    trg_path = data_dir / 'GYM.TRG'
    tex_path = data_dir / 'GYM.TEX'
    map_path = data_dir / 'GYM.MAP'
    drv_path = data_dir / 'GYM.DRV'
    mot_path = data_dir / 'GYM.MOT'

    phd_size = phd_path.stat().st_size
    L = read_level(phd_path)
    if L.ver != TR1:
        errors.append(f'GYM.PHD version {L.ver:#x} != TR1 ({TR1:#x}); item records would not be 22 bytes')

    P = read_pdp_raw(pdp_path) if pdp_path.is_file() else None
    pdp_size = pdp_path.stat().st_size if pdp_path.is_file() else None
    T = read_trg(trg_path) if trg_path.is_file() else None
    trg_size = trg_path.stat().st_size if trg_path.is_file() else 0
    tex_ids, tex_layers = read_tex(tex_path) if tex_path.is_file() else ([], [])
    map_dict = read_map(map_path) if map_path.is_file() else {}

    phd_a = AnimSet(L)
    pdp_a = AnimSet(P) if P is not None else None
    phd_mov_by_id = {m[0]: m for m in phd_a.movs}
    pdp_mov_by_id = {m[0]: m for m in pdp_a.movs} if pdp_a is not None else {}
    loaded_sprs = {struct.unpack_from('<i', L.spriteseq[1], i * 8)[0] for i in range(L.spriteseq[0])}

    nr = len(L.rooms)
    nb = len(L.boxes)
    no = len(L.objtex)
    nt8 = len(L.tiles8)
    max_rv = max((len(r.verts) for r in L.rooms), default=0)
    sids = {s[0] for s in L.staticmeshes}
    nmesh_ptrs = L.meshptrs[0]
    mptrs = struct.unpack(f'<{nmesh_ptrs}I', L.meshptrs[1]) if nmesh_ptrs else ()
    md = L.meshdata[1]

    # ---- 1. Global classic limits ----
    if nr > MAX_ROOMS:
        errors.append(f'rooms {nr} > {MAX_ROOMS}')
    if max_rv > MAX_ROOM_VERTS:
        big = [(i, len(r.verts)) for i, r in enumerate(L.rooms) if len(r.verts) > MAX_ROOM_VERTS]
        errors.append(f'classic room vertices > {MAX_ROOM_VERTS}: {big[:5]}')
    if no > MAX_OBJTEX:
        errors.append(f'objtex {no} > {MAX_OBJTEX}')
    if nt8 > MAX_TILES8:
        errors.append(f'tiles8 {nt8} > {MAX_TILES8}')
    if len(L.staticmeshes) > MAX_STATIC_SLOTS or any(not (0 <= s[0] < MAX_STATIC_SLOTS) for s in L.staticmeshes):
        errors.append(f'static mesh slots exceed 0..{MAX_STATIC_SLOTS - 1}')
    if len(L.floordata) > MAX_FLOORDATA:
        errors.append(f'floordata {len(L.floordata)} > {MAX_FLOORDATA}')
    if len(L.items) > MAX_ITEMS_TR1R:
        errors.append(f'items {len(L.items)} > tomb1_orig items[] array cap {MAX_ITEMS_TR1R}')
    elif len(L.items) > MAX_ITEMS_ORIGINAL:
        msg = f'items {len(L.items)} > TR1 placed-item cap {MAX_ITEMS_ORIGINAL} (runtime array max {MAX_ITEMS_TR1R})'
        if strict_256_items:
            errors.append(msg)
        else:
            warnings.append(msg)

    # Check every objtex tile index is valid
    for oi, ot in enumerate(L.objtex):
        ti = ot[1] & 0x7FFF
        if ti >= nt8:
            errors.append(f'objtex[{oi}] references tile {ti} >= tiles8 ({nt8})')
            break

    # ---- 2. Every placed item check (room, sector grid, floor sector, model, anims, unsafe slot) ----
    placed_mov_oids: set[int] = set()
    museum_plinth_count = 0
    for ii, it in enumerate(L.items):
        oid, rm_i, x, y, z, _ang, _inten, _fl = it
        # Room index
        if not (0 <= rm_i < nr):
            errors.append(f'item[{ii}] (oid={oid}): room {rm_i} out of range 0..{nr - 1}')
        else:
            rm = L.rooms[rm_i]
            # Exact TR1 InitialiseItem sector math: (x - room.x) >> 10, (z - room.z) >> 10
            ix = (x - rm.x) >> 10
            iz = (z - rm.z) >> 10
            if not (0 <= ix < rm.nx and 0 <= iz < rm.nz):
                errors.append(
                    f'item[{ii}] (oid={oid}) in room {rm_i}: pos ({x},{y},{z}) gives sector ({ix},{iz}) '
                    f'outside grid {rm.nx}x{rm.nz} (room origin ({rm.x},{rm.z}))'
                )
            else:
                sec_idx = ix * rm.nz + iz
                if not (0 <= sec_idx < len(rm.sectors)):
                    errors.append(f'item[{ii}] (oid={oid}) in room {rm_i}: sector idx {sec_idx} >= {len(rm.sectors)}')
                else:
                    sec = rm.sectors[sec_idx]
                    if sec[3] == -127 or sec[5] == -127:
                        if rm_i == MUSEUM_PLINTH_ROOM and oid in MUSEUM_PLINTH_OIDS:
                            museum_plinth_count += 1
                        else:
                            errors.append(
                                f'item[{ii}] (oid={oid}) in room {rm_i} at ({x},{y},{z}): '
                                f'sector ({ix},{iz}) is a wall (floor={sec[3]}, ceil={sec[5]})'
                            )

        # Loaded model check
        in_mov = oid in phd_mov_by_id
        in_spr = oid in loaded_sprs
        if not in_mov and not in_spr:
            errors.append(f'item[{ii}]: object {oid} has no loaded moveable or sprite model in GYM.PHD')
            continue

        if in_mov:
            placed_mov_oids.add(oid)
            pm = phd_mov_by_id[oid]
            if pdp_a is not None:
                if oid not in pdp_mov_by_id:
                    errors.append(f'item[{ii}]: moveable {oid} loaded in GYM.PHD but missing from GYM.PDP')
                elif pdp_mov_by_id[oid][1] != pm[1]:
                    errors.append(
                        f'item[{ii}]: moveable {oid} nmeshes mismatch PHD={pm[1]} vs PDP={pdp_mov_by_id[oid][1]}'
                    )
            # Direct crash-class slot guards (prevent repeat of tomb1_orig+0x20A19)
            if oid == 30:
                n29 = phd_mov_by_id[29][1] if 29 in phd_mov_by_id else 0
                if pm[1] + n29 > MAX_ITEM_JOINT_MATRICES:
                    errors.append(
                        f'item[{ii}]: slot 30 (MERCENARY1/Skater) with nmeshes={pm[1]} + slot 29 (SKATEBOARD) '
                        f'nmeshes={n29} = {pm[1] + n29} > {MAX_ITEM_JOINT_MATRICES} overflows ITEM[{ii + 1}]!'
                    )
                else:
                    errors.append(
                        f'item[{ii}]: slot 30 (MERCENARY1/Skater) spawns UZI_ITEM (87) & draws slot 29 on init'
                    )
            if oid in (21, 22):
                errors.append(f'item[{ii}]: slot {oid} (WARRIOR2/3) is overwritten by WARRIOR1 at load')

    # ---- 3. Animation & frame range checks (PHD & PDP) ----
    _check_animset('PHD', phd_a, placed_mov_oids, errors, strict_all_nmesh_oids=imported_moveable_slots)
    if pdp_a is not None:
        _check_animset('PDP', pdp_a, placed_mov_oids, errors, strict_all_nmesh_oids=imported_moveable_slots)

    # ---- 4. Classic mesh references: staticmeshes, moveables, rooms, portals, sectors, boxes ----
    def _check_classic_mesh_idx(who: str, mi: int) -> None:
        if not (0 <= mi < nmesh_ptrs):
            errors.append(f'{who}: mesh index {mi} out of range 0..{nmesh_ptrs - 1}')
            return
        off = mptrs[mi]
        if off >= len(md):
            errors.append(f'{who}: mesh pointer {mi} -> offset {off} >= meshdata len {len(md)}')
            return
        try:
            cm = parse_classic_mesh(md, off)
        except Exception as exc:
            errors.append(f'{who}: failed to parse classic mesh at {off}: {exc}')
            return
        if cm['end'] > len(md):
            errors.append(f'{who}: classic mesh at {off} overruns meshdata ({cm["end"]} > {len(md)})')
            return
        for fk in ('tr', 'tt'):
            o_p, n_f, sz = cm['parts'][fk]
            for k in range(n_f):
                ot = struct.unpack_from('<H', md, o_p + k * sz + sz - 2)[0] & 0x7FFF
                if ot >= no:
                    errors.append(f'{who}: textured face uses objtex {ot} >= {no}')
                    return

    for s in L.staticmeshes:
        _check_classic_mesh_idx(f'static[{s[0]}]', s[1])

    for mov in phd_a.movs:
        oid, nmesh, m0 = mov[0], mov[1], mov[2]
        if m0 + nmesh > nmesh_ptrs:
            errors.append(f'moveable[{oid}]: mesh range {m0}+{nmesh} > meshptrs ({nmesh_ptrs})')
            continue
        for k in range(nmesh):
            _check_classic_mesh_idx(f'moveable[{oid}].mesh[{k}]', m0 + k)

    for ri, r in enumerate(L.rooms):
        nv = len(r.verts)
        for q in r.quads:
            if max(q[:4]) >= nv or (q[4] & 0x7FFF) >= no:
                errors.append(f'room[{ri}]: invalid quad {q} (nv={nv}, objtex={no})')
                break
        for t in r.tris:
            if max(t[:3]) >= nv or (t[3] & 0x7FFF) >= no:
                errors.append(f'room[{ri}]: invalid tri {t} (nv={nv}, objtex={no})')
                break
        for p in r.portals:
            if not (0 <= p['room'] < nr):
                errors.append(f'room[{ri}]: portal target room {p["room"]} >= {nr}')
                break
        for st in r.statics:
            if st[-1] not in sids:
                errors.append(f'room[{ri}]: static placement references undefined static ID {st[-1]}')
                break
        if len(r.sectors) != r.nx * r.nz:
            errors.append(f'room[{ri}]: sector count {len(r.sectors)} != {r.nx}*{r.nz}')
        else:
            for si, sec in enumerate(r.sectors):
                if sec[1] != 0xFFFF and (sec[1] & 0x7FFF) >= nb:
                    errors.append(f'room[{ri}].sector[{si}]: box {sec[1]} >= {nb}')
                    break
                for adj in (sec[2], sec[4]):
                    if adj != 255 and adj >= nr:
                        errors.append(f'room[{ri}].sector[{si}]: vertical portal room {adj} >= {nr}')
                        break
                if sec[0]:
                    try:
                        for w, dd in parse_floordata(L.floordata, sec[0], L.ver):
                            if (w & 0x1F) == 1 and dd and dd[0] >= nr:
                                errors.append(f'room[{ri}].sector[{si}]: floordata portal room {dd[0]} >= {nr}')
                                break
                    except Exception as exc:
                        errors.append(f'room[{ri}].sector[{si}]: floordata parse error: {exc}')
                        break

    # Check boxes & overlaps
    n_ov = len(L.overlaps)
    for bi, box in enumerate(L.boxes):
        ov = box[5]
        if ov == 0xFFFF:
            continue
        idx = ov & 0x3FFF
        while True:
            if idx >= n_ov:
                errors.append(f'box[{bi}]: overlap index {idx} >= {n_ov}')
                break
            v = L.overlaps[idx]
            idx += 1
            if (v & 0x7FFF) >= nb:
                errors.append(f'box[{bi}]: overlap target box {v & 0x7FFF} >= {nb}')
                break
            if v & 0x8000:
                break

    # ---- 5. Companion GYM.TEX & GYM.TRG ----
    if tex_path.is_file() and len(tex_layers) != no:
        errors.append(f'GYM.TEX layer count {len(tex_layers)} != GYM.PHD objtex {no}')

    trg_ids: list[int] = []
    if T is not None:
        trg_ids = T['ids']
        if len(T['rooms']) != nr + 1:
            errors.append(f"GYM.TRG rooms {len(T['rooms'])} != GYM.PHD rooms + 1 ({nr + 1})")
        if trg_size >= MAX_TRG_TRR_BYTES:
            errors.append(f'GYM.TRG size {trg_size} >= 2 GiB - 1')
        elif trg_size > MAX_TRG_STOCK_BYTES:
            warnings.append(f'GYM.TRG size {trg_size / (1 << 20):.1f} MiB > stock 64 MiB (requires TRR trg_size)')
        ni, nv_trg = T['nidx'], T['nvert']
        idx_arr = np.frombuffer(T['blob'], '<u4', ni, 8)
        if ni > 0 and int(idx_arr.max()) >= nv_trg:
            errors.append(f'GYM.TRG vertex index {int(idx_arr.max())} >= nvert ({nv_trg})')
        for ri_t, r_t in enumerate(T['rooms']):
            for k in range(max(0, r_t['n44'])):
                rec = TRG_REC44.unpack_from(r_t['r44'], k * 44)
                if rec[0] not in TR1_SUPPORTED_TRG_RTYPES:
                    errors.append(f'GYM.TRG room[{ri_t}] rec[{k}] unsupported TR1 rtype={rec[0]}')
                    break
                s0, c1, s1, c2, s2, c3 = rec[5], rec[6], rec[7], rec[8], rec[9], rec[10]
                for ss, cc in ((s0, c1), (s1, c2), (s2, c3)):
                    if cc > 0 and (ss + cc > ni):
                        errors.append(f'GYM.TRG room[{ri_t}] rec[{k}] index slice {ss}+{cc} > {ni}')
                        break

    # ---- 6. Companion GYM.DRV & GYM.MOT size headers + deep PHY2/CAB2 verification ----
    drv_checked = False
    mot_checked = False
    if drv_path.is_file():
        drv_checked = True
        drv_raw = drv_path.read_bytes()
        p_phy = drv_raw.find(b'PHY2')
        if p_phy < 0 or p_phy + 8 > len(drv_raw):
            errors.append('GYM.DRV missing PHY2 header')
        elif pdp_size is not None:
            phy_pdp = struct.unpack_from('<I', drv_raw, p_phy + 4)[0]
            if phy_pdp != pdp_size:
                errors.append(f'GYM.DRV PHY2 pdp_size={phy_pdp} != GYM.PDP actual size {pdp_size}')
        phy_info = parse_drv_phy2(drv_raw)
        if phy_info is not None:
            rigs = phy_info['rigs']
            for item_idx, slot_oid, scratch_anim in phy_info['slots']:
                if item_idx >= len(L.items):
                    errors.append(f'GYM.DRV PHY2 slot item[{item_idx}] >= len(L.items) ({len(L.items)})')
                    break
                if L.items[item_idx][0] != slot_oid:
                    errors.append(
                        f'GYM.DRV PHY2 slot item[{item_idx}] oid={slot_oid} != GYM.PHD item oid={L.items[item_idx][0]}'
                    )
                    break
                if slot_oid not in rigs:
                    errors.append(f'GYM.DRV PHY2 slot item[{item_idx}] oid={slot_oid} not in PHY2 rigs')
                    break
                want_n = rigs[slot_oid]
                if pdp_a is not None:
                    if not (0 <= scratch_anim < len(pdp_a.anims)):
                        errors.append(f'GYM.DRV PHY2 slot item[{item_idx}] scratch anim {scratch_anim} out of range')
                        break
                    foff = pdp_a.anims[scratch_anim][0]
                    stride = 20 + 4 * want_n
                    if foff + 2 * stride > len(pdp_a.frames):
                        errors.append(f'GYM.DRV PHY2 slot item[{item_idx}] scratch anim {scratch_anim} truncated')
                        break
                    nm0 = struct.unpack_from('<H', pdp_a.frames, foff + 18)[0]
                    nm1 = struct.unpack_from('<H', pdp_a.frames, foff + stride + 18)[0]
                    if nm0 != want_n or nm1 != want_n:
                        errors.append(
                            f'GYM.DRV PHY2 slot item[{item_idx}] (oid={slot_oid}) scratch anim {scratch_anim} '
                            f'nmesh=({nm0},{nm1}) != rig bones {want_n}'
                        )
                        break
        p_cab = drv_raw.find(b'CAB2')
        if p_cab < 0 or p_cab + 8 > len(drv_raw):
            errors.append('GYM.DRV missing CAB2 header')
        else:
            cab_phd = struct.unpack_from('<I', drv_raw, p_cab + 4)[0]
            if cab_phd != phd_size:
                errors.append(f'GYM.DRV CAB2 phd_size={cab_phd} != GYM.PHD actual size {phd_size}')
            if p_cab + 8 + 8 * 8 <= len(drv_raw):
                for dk in range(8):
                    d_item, d_oid, _d_an, _d_idle = struct.unpack_from('<4H', drv_raw, p_cab + 8 + dk * 8)
                    if d_item < len(L.items) and L.items[d_item][0] != d_oid:
                        errors.append(f'GYM.DRV CAB2 driver[{dk}] item[{d_item}] oid={d_oid} != PHD {L.items[d_item][0]}')
                        break
        p_veh = drv_raw.find(b'VEH2')
        if p_veh >= 0:
            if p_veh + 16 > len(drv_raw):
                errors.append('GYM.DRV truncated VEH2 trailer')
            else:
                veh_phd, veh_pdp = struct.unpack_from('<II', drv_raw, p_veh + 8)
                if veh_phd != phd_size:
                    errors.append(f'GYM.DRV VEH2 phd_size={veh_phd} != GYM.PHD actual size {phd_size}')
                if pdp_size is not None and veh_pdp != pdp_size:
                    errors.append(f'GYM.DRV VEH2 pdp_size={veh_pdp} != GYM.PDP actual size {pdp_size}')

    if mot_path.is_file():
        mot_checked = True
        mot_raw = mot_path.read_bytes()
        if len(mot_raw) < 12 or mot_raw[:4] != b'MOT1':
            errors.append(f'GYM.MOT invalid magic {mot_raw[:4]!r} (expected MOT1)')
        elif pdp_size is not None:
            mot_pdp = struct.unpack_from('<I', mot_raw, 4)[0]
            if mot_pdp != pdp_size:
                errors.append(f'GYM.MOT MOT1 pdp_size={mot_pdp} != GYM.PDP actual size {pdp_size}')

    # ---- 7. HD texture layers & TRM / MAP / DDS cross-checks ----
    item_dirs = tuple(d for d in (*extra_item_dirs, stage_item_dir) if d is not None and d.is_dir())
    tex_dirs = tuple(d for d in (*extra_tex_dirs, stage_tex_dir) if d is not None and d.is_dir())
    trm_pics = collect_trm_tex_ids(*item_dirs) if item_dirs else set()
    trg_id_set = set(trg_ids)
    trm_extra = len(trm_pics - trg_id_set)
    hd_total = len(trg_ids) + (TRG_ENGINE_IDS if T is not None else 0) + trm_extra
    if hd_total > MAX_HD_LAYERS_TRR:
        errors.append(f'HD texture layers {hd_total} > {MAX_HD_LAYERS_TRR}')
    elif max_hd_layers is not None and hd_total > max_hd_layers:
        errors.append(f'HD texture layers {hd_total} > scenery budget {max_hd_layers}')
    elif hd_total > MAX_HD_LAYERS_STOCK:
        warnings.append(f'HD texture layers {hd_total} > stock 255 (requires TRR wide_tex)')

    if max_trg_bytes is not None and trg_size > max_trg_bytes:
        errors.append(
            f'GYM.TRG size {trg_size / (1 << 20):.2f} MiB > scenery budget {max_trg_bytes / (1 << 20):.0f} MiB'
        )

    # Verify any staged .TRM files parse cleanly, have valid DDS textures (when base tex_dirs given), and match slot bone count
    has_base_items = any(d.is_dir() for d in extra_item_dirs)
    has_base_tex = any(d.is_dir() for d in extra_tex_dirs)
    name_to_oid = {v: k for k, v in TR1_SLOT_NAMES.items()}
    if stage_item_dir and stage_item_dir.is_dir():
        for tf in sorted(stage_item_dir.glob('*.TRM')):
            try:
                tm = read_trm(tf)
            except Exception as exc:
                errors.append(f'staged TRM {tf.name} failed to parse: {exc}')
                continue
            if has_base_tex and not tm.is_dummy:
                for did in tm.tex_ids:
                    if not any((td / f'{did}.DDS').is_file() for td in tex_dirs):
                        errors.append(f'staged TRM {tf.name} references missing DDS {did}.DDS')
            # Check max joint against mapped slot(s)
            if not tm.is_dummy and len(tm.joints):
                mj = int(tm.joints.max())
                for skey, sval in map_dict.items():
                    if sval.upper() == tf.stem.upper() and skey in name_to_oid:
                        soid = name_to_oid[skey]
                        if soid in phd_mov_by_id and mj >= phd_mov_by_id[soid][1]:
                            errors.append(
                                f'staged TRM {tf.name} max_joint={mj} >= slot {soid} ({skey}) nmeshes={phd_mov_by_id[soid][1]}'
                            )
    if map_dict and has_base_items:
        for skey, sval in map_dict.items():
            if skey in name_to_oid and name_to_oid[skey] in phd_mov_by_id:
                fname = f'{sval}.TRM'
                if not any((d / fname).is_file() for d in item_dirs):
                    errors.append(f'GYM.MAP {skey}={sval}: {fname} not found in {[str(d) for d in item_dirs]}')
    if has_base_tex and trg_ids:
        missing_dds = [did for did in trg_ids if not any((td / f'{did}.DDS').is_file() for td in tex_dirs)]
        if missing_dds:
            errors.append(f'GYM.TRG references missing DDS files: {missing_dds[:10]}')
    if stage_tex_dir and stage_tex_dir.is_dir() and trg_ids:
        trg_id_set_check = set(trg_ids)
        for tf in sorted(stage_tex_dir.glob('*.DDS')):
            if tf.stem.isdigit() and int(tf.stem) in trg_id_set_check:
                try:
                    with Image.open(tf) as im:
                        if im.size != (512, 512):
                            errors.append(f'staged TRG texture {tf.name} has size {im.size} != (512, 512)')
                except Exception as exc:
                    errors.append(f'staged TRG texture {tf.name} unreadable: {exc}')

    # ---- 8. Manifest ground-snap check (<= 64 units) & per-room added-triangle budget ----
    stage_root = data_dir.parent
    manifest_path = stage_root / 'manifest.json'
    ground_checked = 0
    ground_violations = 0
    ground_max_error = 0.0
    per_room_triangles: dict[int, dict[str, int]] = {}
    max_added_tris = 0
    max_added_tris_room = -1

    if manifest_path.is_file():
        try:
            manifest = json.loads(manifest_path.read_text(encoding='utf-8'))
        except Exception as exc:
            errors.append(f'manifest.json unreadable: {exc}')
            manifest = None

        if isinstance(manifest, dict):
            # 8a. Per-room added-triangle budget verified directly against on-disk GYM.TRG
            base_tris_list = manifest.get('base_tris_by_room')
            if T is not None and isinstance(base_tris_list, list):
                actual_tris = trg_room_triangle_counts(T)
                for ri_t, tot_t in enumerate(actual_tris):
                    base_t = int(base_tris_list[ri_t]) if ri_t < len(base_tris_list) else 0
                    add_t = tot_t - base_t
                    if add_t > 0:
                        per_room_triangles[ri_t] = {'base': base_t, 'added': add_t, 'total': tot_t}
                        if add_t > max_added_tris:
                            max_added_tris = add_t
                            max_added_tris_room = ri_t
                        if max_added_tris_per_room is not None and add_t > max_added_tris_per_room:
                            errors.append(
                                f'room[{ri_t}]: added TRG triangles {add_t:,} > per-room budget {max_added_tris_per_room:,} '
                                f'(base={base_t:,}, total={tot_t:,})'
                            )

            # 8b. Ground clearance check (<= 64 units above or below ground under footprint)
            placements = manifest.get('placements') or []
            if placements and max_ground_clearance is not None:
                raw_n44 = manifest.get('base_n44_by_room')
                base_n44_map = (
                    {i: int(v) for i, v in enumerate(raw_n44)}
                    if isinstance(raw_n44, list)
                    else {int(k): int(v) for k, v in raw_n44.items()} if isinstance(raw_n44, dict) else {}
                )
                gsampler = GroundSampler(L, T, base_n44_by_room=base_n44_map)
                reported_ground_errs = 0
                # Multi-pass check:
                #   pass 0: base ground-resting pieces (incl. stone terraces/floors/plinths on earth)
                #   pass 1: masonry pieces on verified level-0 supports (e.g. plinths/columns on a stone terrace)
                #   pass 2: pieces on verified level-1 supports (e.g. statues on plinths on a stone terrace)
                def _sup_pass(pl_d: dict[str, Any]) -> int:
                    if not pl_d.get('on_support', False):
                        return 0
                    return 1 if pl_d.get('is_support', False) else 2

                for check_pass in (0, 1, 2):
                    for pi, pl in enumerate(placements):
                        if _sup_pass(pl) != check_pass:
                            continue
                        ri_p = int(pl['room'])
                        pos_p = pl['pos']
                        base_y = float(pl.get('base_y', pos_p[1]))
                        fp = pl.get('base_footprint')
                        if fp and len(fp) == 6:
                            cx_p, cz_p, x0_p, x1_p, z0_p, z1_p = [float(v) for v in fp]
                        else:
                            cx_p, cz_p = float(pos_p[0]), float(pos_p[2])
                            x0_p, x1_p = cx_p - 128.0, cx_p + 128.0
                            z0_p, z1_p = cz_p - 128.0, cz_p + 128.0
                        res_g = gsampler.check_base_clearance(
                            ri_p, base_y, cx_p, cz_p, x0_p, x1_p, z0_p, z1_p,
                            hd_only=bool(pl.get('hd_only', False)),
                            max_clearance=float(max_ground_clearance),
                            allow_supports=(check_pass > 0),
                        )
                        ground_checked += 1
                        w_err = float(res_g['worst_error'])
                        if math.isfinite(w_err) and w_err > ground_max_error:
                            ground_max_error = w_err
                        if res_g['ok']:
                            if pl.get('is_support') and pl.get('support_xz') and pl.get('support_top_y') is not None:
                                sx0, sx1, sz0, sz1 = [float(v) for v in pl['support_xz']]
                                gsampler.add_support_surface(ri_p, sx0, sx1, sz0, sz1, float(pl['support_top_y']))
                        else:
                            ground_violations += 1
                            if reported_ground_errs < 40:
                                errors.append(
                                    f"ground[{pi}] {pl['asset_id']} in R{ri_p} at ({cx_p/1024:.2f},{cz_p/1024:.2f}): "
                                    f"{res_g['reason']} (base_y={base_y:.0f}, ground={res_g.get('ground_center_y')}, "
                                    f"float={res_g['float_gap']}, sink={res_g['sink_depth']}, limit={max_ground_clearance:.0f})"
                                )
                                reported_ground_errs += 1
                if ground_violations > reported_ground_errs:
                    errors.append(
                        f'ground: {ground_violations - reported_ground_errs} additional floating/sunk placements omitted'
                    )

    metrics = {
        'rooms': nr,
        'max_room_verts': max_rv,
        'objtex': no,
        'tiles8': nt8,
        'static_slots': len(L.staticmeshes),
        'placed_statics': sum(len(r.statics) for r in L.rooms),
        'moveables': len(phd_a.movs),
        'items': len(L.items),
        'museum_plinth_items': museum_plinth_count,
        'boxes': nb,
        'floordata': len(L.floordata),
        'anims_phd': len(phd_a.anims),
        'anims_pdp': len(pdp_a.anims) if pdp_a is not None else 0,
        'trg_ids': len(trg_ids),
        'trm_extra_ids': trm_extra,
        'hd_layers_total': hd_total,
        'trg_bytes': trg_size,
        'drv_checked': drv_checked,
        'mot_checked': mot_checked,
        'ground_checked': ground_checked,
        'ground_violations': ground_violations,
        'ground_max_error': round(ground_max_error, 1),
        'max_added_tris': max_added_tris,
        'max_added_tris_room': max_added_tris_room,
        'per_room_triangles': per_room_triangles,
    }
    report = LimitReport(ok=len(errors) == 0, errors=errors, warnings=warnings, metrics=metrics)
    if fail_on_error and not report.ok:
        raise BuildValidationError(report)
    return report


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description='Strict post-build GYM validator (PHD/PDP/TRG/TEX/MAP/DRV/MOT).')
    ap.add_argument('target', help='Path to built stage dir or DATA dir containing GYM.PHD')
    ap.add_argument('--gamedata', default=None, help='Optional gamedata root (checks ITEM/ and TEX/ references)')
    ap.add_argument('--strict-256', action='store_true', help='Fail if len(L.items) > 256')
    ap.add_argument('--max-ground-clearance', type=float, default=DEFAULT_MAX_GROUND_CLEARANCE, help='Max ground error in TR units (default 64)')
    ap.add_argument('--max-room-added-tris', type=int, default=DEFAULT_MAX_ADDED_TRIS_PER_ROOM, help='Max added TRG tris per room (default 150000)')
    ap.add_argument('--max-trg-mib', type=float, default=None, help='Optional TRG size cap in MiB (e.g. 600)')
    ap.add_argument('--max-hd-layers', type=int, default=None, help='Optional HD layers cap (e.g. 1600)')
    args = ap.parse_args(argv)

    extra_items: tuple[Path, ...] = ()
    extra_tex: tuple[Path, ...] = ()
    if args.gamedata:
        gd = Path(args.gamedata)
        if (gd / '1' / 'ITEM').is_dir():
            extra_items = (gd / '1' / 'ITEM',)
        if (gd / '1' / 'TEX').is_dir():
            extra_tex = (gd / '1' / 'TEX',)

    report = validate_gym_build(
        args.target,
        extra_item_dirs=extra_items,
        extra_tex_dirs=extra_tex,
        strict_256_items=args.strict_256,
        fail_on_error=False,
        max_ground_clearance=args.max_ground_clearance,
        max_added_tris_per_room=args.max_room_added_tris,
        max_trg_bytes=int(args.max_trg_mib * (1 << 20)) if args.max_trg_mib else None,
        max_hd_layers=args.max_hd_layers,
    )
    print(f'Target: {Path(args.target).resolve()}')
    print(report.summary_text())
    print(f"  checked:     DRV={report.metrics['drv_checked']}, MOT={report.metrics['mot_checked']}, "
          f"museum_plinth_items={report.metrics['museum_plinth_items']}, "
          f"ground_checked={report.metrics['ground_checked']} (max_err={report.metrics['ground_max_error']}), "
          f"max_added_tris={report.metrics['max_added_tris']:,} (R{report.metrics['max_added_tris_room']})")
    return 0 if report.ok else 1


if __name__ == '__main__':
    raise SystemExit(main())
