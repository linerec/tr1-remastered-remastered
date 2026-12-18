"""Post-layby / post-route_manor vehicle level patcher for Westborough (GYM.PHD/PDP/DRV/MOT/MAP).

Replaces slots 137 (WBCAB), 139 (WBSALOON), 140 (WB90), inserts slot 119 (ALDWYCHGT) and
compatible padded-rig burnt shells 58..60 (WBSALOON_WRECK, WB90_WRECK, ALDWYCHGT_WRECK),
bakes the 8 rig-0 vehicle/bail MOT1 clips into GYM.MOT, adds Classic 2-box proxies for the
11 static A37 saloons in rooms 173, 174, 186, 187 (touching zero road rooms or GYM.TRG),
updates GYM.MAP, copies ITEM/*.TRM, TEX/*.DDS and VFX/*, and updates PHY2/CAB2 + appends
the versioned VEH2 trailer to GYM.DRV.

Never modifies L.items (255-item cinema cap stays intact) and never shifts existing anim indices.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import sys
from typing import Dict, List, Optional, Sequence, Tuple

import numpy as np

HERE = Path(__file__).resolve().parent
if str(HERE.parent) not in sys.path:
    sys.path.insert(0, str(HERE.parent))
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import bail_clips
import common
import itemcheck
import motorbike
import rig_manifest
import trg
import trlev
from objimport import AnimSet, read_pdp, write_pdp

VEH2_MAGIC = b'VEH2'
VEH2_VERSION = 2
VEH2_HEADER = struct.Struct('<4sHHIII')
VEH2_ENTRY = struct.Struct('<8H3I')  # 28 bytes

# Verified against tomb1_orig.dll TR1 object name table
TR1_MAP_NAMES: Dict[int, str] = {
    58: 'DOOR_TYPE2',
    59: 'DOOR_TYPE3',
    60: 'DOOR_TYPE4',
    61: 'DOOR_TYPE5',
    62: 'DOOR_TYPE6',
    63: 'DOOR_TYPE7',
    118: 'PUZZLE_HOLE1',
    119: 'PUZZLE_HOLE2',
    120: 'PUZZLE_HOLE3',
    121: 'PUZZLE_HOLE4',
    137: 'MOVING_BLOCK',
    139: 'MOVING_BLOCK3',
    140: 'MOVING_BLOCK4',
}

# The 11 static A37 saloons placed by layby_road.py:192-197 (room 174 slot j=2 is the open Coachworks bay)
A37_STATIC_SALOONS: Tuple[Tuple[int, float, float, int], ...] = (
    (173, 31.0, 271.5, -1),
    (173, 31.0, 273.5, +1),
    (173, 31.0, 275.5, -1),
    (174, 60.0, 271.5, -1),
    (174, 60.0, 273.5, +1),
    (186, 31.0, 301.5, -1),
    (186, 31.0, 303.5, +1),
    (186, 31.0, 305.5, -1),
    (187, 60.0, 301.5, -1),
    (187, 60.0, 303.5, +1),
    (187, 60.0, 305.5, -1),
)

# Existing solid opaque objtex swatches in GYM.PHD (no new objtex entries created!)
A37_BODY_OTS = (1569, 1011, 1013)
A37_ROOF_OT = 1016


def _sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _resolve_layout(root: Path) -> Tuple[Path, Path, Path, Path]:
    """Return (data_dir, item_dir, tex_dir, vfx_dir) supporting both <root>/DATA and flat <root>."""
    if (root / 'DATA' / 'GYM.PHD').is_file():
        return root / 'DATA', root / 'ITEM', root / 'TEX', root / 'VFX'
    if (root / 'GYM.PHD').is_file():
        return root, root / 'ITEM', root / 'TEX', root / 'VFX'
    raise FileNotFoundError(f'No GYM.PHD found in {root} or {root / "DATA"}')


def remap_trm_tex_ids(raw: bytes, old_base: int, new_base: int) -> bytes:
    """Shift vehicle DDS IDs [old_base..old_base+15] inside a multi-shader TRM header."""
    if old_base == new_base:
        return raw
    if len(raw) < 12 or raw[:4] != b'TRM\x02':
        raise ValueError('Not a TRM\\x02 file')
    n_sh = struct.unpack_from('<I', raw, 4)[0]
    off = 8 + 44 * n_sh
    n_tex = struct.unpack_from('<I', raw, off)[0]
    buf = bytearray(raw)
    for i in range(n_tex):
        p = off + 4 + 2 * i
        tid = struct.unpack_from('<H', buf, p)[0]
        if old_base <= tid <= old_base + 15:
            struct.pack_into('<H', buf, p, tid - old_base + new_base)
    return bytes(buf)


def _detect_winding(level) -> int:
    try:
        if level.rooms and level.rooms[0].quads:
            return int(motorbike.winding(level))
    except Exception:
        pass
    return -1


def _align4(buf: bytearray) -> None:
    rem = len(buf) % 4
    if rem:
        buf.extend(b'\x00' * (4 - rem))


def _zero_frame(spec: rig_manifest.VehicleRigSpec) -> bytes:
    """Build one neutral-pose TR1 animation frame (20 + 4 * n_bones bytes) with spec bounds."""
    n = len(spec.bones)
    bx0 = -int(spec.half_width)
    bx1 = int(spec.half_width)
    by0 = -int(spec.height)
    by1 = 0
    bz0 = -int(spec.rear)
    bz1 = int(spec.front)
    return struct.pack(f'<10h{n}I', bx0, bx1, by0, by1, bz0, bz1, 0, 0, 0, n, *([0] * n))


def _append_dup_anim(anim_set: AnimSet, frame_bytes: bytes, state: int = 1) -> Tuple[int, int]:
    """Append a dedicated 2-frame duplicate animation without shifting any existing anim index."""
    _align4(anim_set.frames)
    frame_off = len(anim_set.frames)
    anim_idx = len(anim_set.anims)
    anim_set.anims.append([frame_off, 1, 0, state, 0, 0, 0, 0, anim_idx, 0, 0, 0, 0, 0])
    anim_set.frames.extend(frame_bytes)
    anim_set.frames.extend(frame_bytes)
    return anim_idx, frame_off


def _upsert_mov(anim_set: AnimSet, oid: int, n_bones: int, first_mesh: int, tree_off: int, frame_off: int, anim_idx: int) -> None:
    row = [oid, n_bones, first_mesh, tree_off, frame_off, anim_idx]
    for i, m in enumerate(anim_set.movs):
        if m[0] == oid:
            anim_set.movs[i] = row
            break
    else:
        anim_set.movs.append(row)
        anim_set.movs.sort(key=lambda m: m[0])


def _append_classic_meshes(level, classic_npz: Path, n_bones: int, winding: int) -> int:
    """Quantize and append n_bones Classic PHD bone meshes onto level.meshdata / level.meshptrs."""
    pal = np.minimum(255, np.frombuffer(level.palette, dtype=np.uint8).reshape(256, 3).astype(np.int32) * 4)
    raw = bytearray(level.meshdata[1])
    ptrs = list(struct.unpack(f'<{level.meshptrs[0]}I', level.meshptrs[1]))
    first = len(ptrs)

    with np.load(classic_npz, allow_pickle=False) as z:
        for b in range(n_bones):
            V = np.asarray(z[f'V_{b}'], dtype=np.int32)
            F = np.asarray(z[f'F_{b}'], dtype=np.int32)
            C = np.asarray(z[f'C_{b}'], dtype=np.uint8)
            blob = common.pack_classic_bone_mesh(V, F, C, pal, winding)
            _align4(raw)
            ptrs.append(len(raw))
            raw.extend(blob)

    level.meshdata = (len(raw) // 2, bytes(raw))
    level.meshptrs = (len(ptrs), struct.pack(f'<{len(ptrs)}I', *ptrs))
    return first


def _add_room_box(room, x0: int, x1: int, y_top: int, y_bot: int, z0: int, z1: int, ot: int, shade: int) -> None:
    """Append a 5-face outward-facing Classic box (top + 4 sides) in TR1 room-local coordinates."""
    # Room vertex coords are relative to (room.x, 0, room.z). TR front faces use (p2-p0) x (p1-p0).
    lx0, lx1 = x0 - room.x, x1 - room.x
    lz0, lz1 = z0 - room.z, z1 - room.z
    base = len(room.verts)
    corners = [
        (lx0, y_top, lz0, shade),  # 0: top -x -z
        (lx1, y_top, lz0, shade),  # 1: top +x -z
        (lx1, y_top, lz1, shade),  # 2: top +x +z
        (lx0, y_top, lz1, shade),  # 3: top -x +z
        (lx0, y_bot, lz0, min(8191, shade + 600)),  # 4: bot -x -z
        (lx1, y_bot, lz0, min(8191, shade + 600)),  # 5: bot +x -z
        (lx1, y_bot, lz1, min(8191, shade + 600)),  # 6: bot +x +z
        (lx0, y_bot, lz1, min(8191, shade + 600)),  # 7: bot -x +z
    ]
    room.verts.extend(corners)
    # Winding verified against gray_city.py: floor/top (0,-1,0) uses (-x,+z),(+x,+z),(+x,-z),(-x,-z)
    b = base
    room.quads.extend([
        (b + 3, b + 2, b + 1, b + 0, ot),  # Top (-Y)
        (b + 1, b + 2, b + 6, b + 5, ot),  # +X side
        (b + 3, b + 0, b + 4, b + 7, ot),  # -X side
        (b + 2, b + 3, b + 7, b + 6, ot),  # +Z side
        (b + 0, b + 1, b + 5, b + 4, ot),  # -Z side
    ])


def add_static_a37_proxies(level) -> int:
    """Add Classic 2-box car proxies for the 11 static A37 saloons in rooms 173, 174, 186, 187.

    Uses only existing solid L.objtex indices; touches zero road rooms, zero sectors, zero GYM.TRG.
    Idempotent: skips any bay that already contains elevated Classic vertices above Y=2400.
    """
    if len(level.rooms) <= 187:
        return 0
    n_ot = level.objtex[0] if isinstance(level.objtex, tuple) else len(level.objtex)
    added = 0
    for idx, (rm_idx, gx, gz, side) in enumerate(A37_STATIC_SALOONS):
        rm = level.rooms[rm_idx]
        cx = int(round(gx * 1024.0))
        cz = int(round(gz * 1024.0))
        # Idempotency check: skip if vertices already occupy the car cabin box (Y 1920..2260)
        already = any(
            abs((v[0] + rm.x) - cx) < 600 and abs((v[2] + rm.z) - cz) < 350 and 1900 <= v[1] <= 2300
            for v in rm.verts
        )
        if already:
            continue
        body_ot = A37_BODY_OTS[idx % len(A37_BODY_OTS)]
        roof_ot = A37_ROOF_OT
        if body_ot >= n_ot:
            body_ot = 0
        if roof_ot >= n_ot:
            roof_ot = 0
        shade = max(1024, min(6144, int(rm.ambient)))
        # Car length lies along world X (+-880), width along world Z (+-395), floor at Y=2552
        _add_room_box(rm, cx - 880, cx + 880, 2190, 2546, cz - 395, cz + 395, body_ot, shade)
        # Greenhouse slightly shifted rearward (opposite facing direction -side)
        shift_x = int(side * 90)
        _add_room_box(rm, cx - 460 + shift_x, cx + 460 + shift_x, 1920, 2190, cz - 340, cz + 340, roof_ot, shade + 400)
        added += 1
    return added


def _update_gym_map(map_path: Path, entries: Sequence[Tuple[int, str]], new_slots_only: Sequence[int]) -> None:
    """Idempotently add or update TR1 slot -> model mappings in GYM.MAP."""
    lines: List[str] = []
    if map_path.is_file():
        lines = [ln for ln in map_path.read_text(encoding='ascii').splitlines() if ln.strip()]

    existing: Dict[str, int] = {}
    for i, ln in enumerate(lines):
        if '=' in ln:
            k = ln.split('=', 1)[0].strip()
            existing[k] = i

    for oid, model_name in entries:
        if oid not in new_slots_only:
            continue
        slot_name = TR1_MAP_NAMES.get(oid)
        if not slot_name:
            raise ValueError(f'No known TR1 GYM.MAP slot name for object slot {oid}')
        entry_line = f'{slot_name}={model_name}'
        if slot_name in existing:
            lines[existing[slot_name]] = entry_line
        else:
            existing[slot_name] = len(lines)
            lines.append(entry_line)

    map_path.write_text('\n'.join(lines) + '\n', encoding='ascii', newline='\n')


def _strip_veh2(drv: bytearray) -> bytearray:
    idx = drv.find(VEH2_MAGIC)
    if idx >= 0:
        del drv[idx:]
    return drv


def parse_veh2(drv: bytes) -> Tuple[dict, List[dict]]:
    """Decode the VEH2 trailer from GYM.DRV bytes."""
    idx = drv.find(VEH2_MAGIC)
    if idx < 0:
        raise ValueError('No VEH2 trailer found in GYM.DRV')
    magic, version, count, phd_bytes, pdp_bytes, flags = VEH2_HEADER.unpack_from(drv, idx)
    assert magic == VEH2_MAGIC and version == VEH2_VERSION
    pos = idx + VEH2_HEADER.size
    expected_end = pos + count * VEH2_ENTRY.size
    assert expected_end == len(drv), f'VEH2 length mismatch: expected {expected_end}, got {len(drv)}'
    entries: List[dict] = []
    for _ in range(count):
        vals = VEH2_ENTRY.unpack_from(drv, pos)
        pos += VEH2_ENTRY.size
        entries.append(dict(
            object_id=vals[0],
            nmeshes=vals[1],
            wreck_object=vals[2],
            entry_flags=vals[3],
            phd_anim=vals[4],
            pdp_anim=vals[5],
            scratch_anim=vals[6],
            frame_bytes=vals[7],
            phd_frame_off=vals[8],
            pdp_frame_off=vals[9],
            body_bone_mask=vals[10],
        ))
    header = dict(version=version, count=count, phd_bytes=phd_bytes, pdp_bytes=pdp_bytes, flags=flags, offset=idx)
    return header, entries


def _update_drv(
    drv_path: Path,
    phd_bytes: int,
    pdp_bytes: int,
    veh2_rows: Sequence[dict],
) -> bytes:
    """Update PHY2 pdp_size & CAB2 phd_size, strip any prior VEH2, and append fresh VEH2 trailer."""
    drv = bytearray(drv_path.read_bytes()) if drv_path.is_file() else bytearray()
    _strip_veh2(drv)

    phy_idx = drv.find(b'PHY2')
    if phy_idx >= 0:
        struct.pack_into('<I', drv, phy_idx + 4, int(pdp_bytes))
    cab_idx = drv.find(b'CAB2')
    if cab_idx >= 0:
        struct.pack_into('<I', drv, cab_idx + 4, int(phd_bytes))

    sorted_rows = sorted(veh2_rows, key=lambda r: r['object_id'])
    drv.extend(VEH2_HEADER.pack(VEH2_MAGIC, VEH2_VERSION, len(sorted_rows), int(phd_bytes), int(pdp_bytes), 0))
    for r in sorted_rows:
        drv.extend(VEH2_ENTRY.pack(
            r['object_id'],
            r['nmeshes'],
            r['wreck_object'],
            r['entry_flags'],
            r['phd_anim'],
            r['pdp_anim'],
            r['scratch_anim'],
            r['frame_bytes'],
            r['phd_frame_off'],
            r['pdp_frame_off'],
            r['body_bone_mask'],
        ))

    data = bytes(drv)
    drv_path.write_bytes(data)
    return data


def _parse_slot_overrides(raw: Optional[str]) -> Dict[str, int]:
    out: Dict[str, int] = {}
    if not raw:
        return out
    for part in raw.split(','):
        part = part.strip()
        if not part:
            continue
        k, v = part.split('=', 1)
        out[k.strip()] = int(v.strip())
    return out


def patch_level(
    target_dir: Path,
    bundle_dir: Path,
    *,
    out_dir: Optional[Path] = None,
    slot_overrides: Optional[Dict[str, int]] = None,
    tex_base: int = 1500,
    add_a37_proxies: bool = True,
) -> dict:
    """Patch a staged Westborough/route_manor level with the built vehicle bundle."""
    target_dir = Path(target_dir).resolve()
    bundle_dir = Path(bundle_dir).resolve()
    dest_dir = Path(out_dir).resolve() if out_dir is not None else target_dir

    # Safety guard: never write into the installed game directory
    game_root = Path(trlev.GAME).resolve()
    if game_root == dest_dir or game_root in dest_dir.parents:
        raise ValueError(f'Refusing to patch inside game directory: {dest_dir}')

    if out_dir is not None and dest_dir != target_dir:
        dest_dir.mkdir(parents=True, exist_ok=True)
        for item in target_dir.iterdir():
            dst = dest_dir / item.name
            if item.is_dir():
                if dst.exists():
                    shutil.rmtree(dst)
                shutil.copytree(item, dst)
            else:
                shutil.copy2(item, dst)

    data_dir, item_dir, tex_dir, vfx_dir = _resolve_layout(dest_dir)
    item_dir.mkdir(parents=True, exist_ok=True)
    tex_dir.mkdir(parents=True, exist_ok=True)
    vfx_dir.mkdir(parents=True, exist_ok=True)

    manifest = json.loads((bundle_dir / 'manifest.json').read_text(encoding='utf-8'))
    assert manifest['schema_version'] == 1, f'Unexpected manifest version {manifest.get("schema_version")}'

    # Verify bundle hashes before patching anything
    for rec in manifest['models']:
        trm_p = bundle_dir / rec['trm_rel']
        cls_p = bundle_dir / rec['classic_rel']
        assert _sha256_file(trm_p) == rec['trm_sha256'], f'SHA-256 mismatch: {trm_p}'
        assert _sha256_file(cls_p) == rec['classic_sha256'], f'SHA-256 mismatch: {cls_p}'
    for rec in manifest['textures']:
        dds_p = bundle_dir / rec['dds_rel']
        assert _sha256_file(dds_p) == rec['dds_sha256'], f'SHA-256 mismatch: {dds_p}'

    overrides = dict(slot_overrides or {})
    spec_by_key = {s.id: s for s in rig_manifest.ALL_SPECS}

    # Resolve final object slots (for both intact and wreck entries)
    slot_map: Dict[str, int] = {}
    for rec in manifest['models']:
        key = rec['key']
        slot_map[key] = overrides.get(key, int(rec['object_id']))

    phd_path = data_dir / 'GYM.PHD'
    pdp_path = data_dir / 'GYM.PDP'
    drv_path = data_dir / 'GYM.DRV'
    mot_path = data_dir / 'GYM.MOT'
    map_path = data_dir / 'GYM.MAP'

    level = trlev.read_level(str(phd_path))
    pdp = read_pdp(pdp_path)
    orig_item_count = len(level.items)
    winding = _detect_winding(level)

    S_phd = AnimSet(level)
    S_pdp = AnimSet(pdp)
    orig_phd_anims = len(S_phd.anims)
    orig_pdp_anims = len(S_pdp.anims)

    veh2_rows: List[dict] = []
    map_entries: List[Tuple[int, str]] = []
    new_slot_ids: List[int] = []

    for rec in manifest['models']:
        key = rec['key']
        is_wreck = bool(rec['is_wreck'])
        base_key = rec['base_key']
        spec = spec_by_key[base_key]
        oid = slot_map[key]
        n_bones = int(rec['bone_count'])
        assert n_bones == len(spec.bones)

        # Append Classic bone meshes to GYM.PHD
        first_mesh = _append_classic_meshes(level, bundle_dir / rec['classic_rel'], n_bones, winding)

        # Append depth-first meshtree words + neutral 2-frame base idle anims (keeping prior anims unshifted!)
        tree_words = rig_manifest.build_meshtree_words(spec.bones)
        frame_bytes = _zero_frame(spec)

        phd_tree_off = len(S_phd.trees)
        S_phd.trees.extend(tree_words)
        phd_anim, phd_frame_off = _append_dup_anim(S_phd, frame_bytes, state=1)
        _upsert_mov(S_phd, oid, n_bones, first_mesh, phd_tree_off, phd_frame_off, phd_anim)

        pdp_tree_off = len(S_pdp.trees)
        S_pdp.trees.extend(tree_words)
        pdp_anim, pdp_frame_off = _append_dup_anim(S_pdp, frame_bytes, state=1)
        _upsert_mov(S_pdp, oid, n_bones, first_mesh, pdp_tree_off, pdp_frame_off, pdp_anim)

        if is_wreck:
            scratch_anim = 0xFFFF
            wreck_oid = 0xFFFF
            body_mask = 0x00000001
            entry_flags = 1
        else:
            scratch_anim, _ = _append_dup_anim(S_pdp, frame_bytes, state=1)
            wreck_key = rec['wreck_key']
            wreck_oid = slot_map[wreck_key]
            body_mask = rig_manifest.body_bone_mask(spec)
            entry_flags = 2 if any(b.kind in ('roof_extra', 'roof_rack') and not b.empty_in_trm for b in spec.bones) else 0

        veh2_rows.append(dict(
            object_id=oid,
            nmeshes=n_bones,
            wreck_object=wreck_oid,
            entry_flags=entry_flags,
            phd_anim=phd_anim,
            pdp_anim=pdp_anim,
            scratch_anim=scratch_anim,
            frame_bytes=len(frame_bytes),
            phd_frame_off=phd_frame_off,
            pdp_frame_off=pdp_frame_off,
            body_bone_mask=body_mask,
        ))
        map_entries.append((oid, rec['model_name']))
        if oid not in (137, 139, 140):
            new_slot_ids.append(oid)

        # Copy TRM (remapping DDS IDs if --tex-base != 1500)
        trm_raw = (bundle_dir / rec['trm_rel']).read_bytes()
        trm_out = remap_trm_tex_ids(trm_raw, 1500, tex_base)
        (item_dir / f'{rec["model_name"]}.TRM').write_bytes(trm_out)

    S_phd.store(level)
    S_pdp.store(pdp)

    # Classic 2-box proxies for the 11 static A37 saloons (rooms 173, 174, 186, 187 only)
    a37_added = add_static_a37_proxies(level) if add_a37_proxies else 0

    assert len(level.items) == orig_item_count, f'Item count mutated: {len(level.items)} != {orig_item_count}'

    phd_bytes = trlev.write_tr1(level)
    pdp_bytes = write_pdp(pdp)
    phd_path.write_bytes(phd_bytes)
    pdp_path.write_bytes(pdp_bytes)

    # Copy vehicle DDS textures (shifting 1500..1515 -> tex_base..tex_base+15) & VFX sheets
    copied_tex = 0
    copied_vfx = 0
    for rec in manifest['textures']:
        src_dds = bundle_dir / rec['dds_rel']
        if rec['is_vfx']:
            shutil.copy2(src_dds, vfx_dir / src_dds.name)
            src_png = bundle_dir / rec['png_rel']
            if src_png.is_file():
                shutil.copy2(src_png, vfx_dir / src_png.name)
            copied_vfx += 1
        else:
            old_id = int(rec['tex_id'])
            new_id = old_id - 1500 + tex_base
            shutil.copy2(src_dds, tex_dir / f'{new_id}.DDS')
            copied_tex += 1

    # Update GYM.MAP (new slots only, idempotently)
    _update_gym_map(map_path, map_entries, new_slot_ids)

    # Bake & upsert the 8 rig-0 MOT1 clips with final GYM.PDP byte length
    S_pdp_final = AnimSet(read_pdp(pdp_path))
    mot_in = mot_path if mot_path.is_file() else None
    mot_bytes, mot_clips = bail_clips.patch_mot(mot_in, S_pdp_final, len(pdp_bytes), out_path=mot_path)

    # Update PHY2 / CAB2 & append VEH2 trailer to GYM.DRV
    drv_bytes = _update_drv(drv_path, len(phd_bytes), len(pdp_bytes), veh2_rows)

    summary = dict(
        dest=str(dest_dir),
        phd_bytes=len(phd_bytes),
        pdp_bytes=len(pdp_bytes),
        drv_bytes=len(drv_bytes),
        mot_bytes=len(mot_bytes),
        mot_clips=mot_clips,
        items=len(level.items),
        rooms=len(level.rooms),
        phd_anims_before=orig_phd_anims,
        phd_anims_after=len(S_phd.anims),
        pdp_anims_before=orig_pdp_anims,
        pdp_anims_after=len(S_pdp.anims),
        a37_proxies_added=a37_added,
        copied_tex=copied_tex,
        copied_vfx=copied_vfx,
        tex_base=tex_base,
        veh2_entries=len(veh2_rows),
    )

    verify_patched_level(
        dest_dir,
        bundle_dir,
        slot_overrides=overrides,
        tex_base=tex_base,
        expect_items=orig_item_count,
    )
    return summary


def verify_patched_level(
    out_dir: Path,
    bundle_dir: Path,
    *,
    slot_overrides: Optional[Dict[str, int]] = None,
    tex_base: int = 1500,
    expect_items: Optional[int] = None,
) -> dict:
    """Strict offline round-trip verification of a patched level directory."""
    out_dir = Path(out_dir).resolve()
    bundle_dir = Path(bundle_dir).resolve()
    data_dir, item_dir, tex_dir, vfx_dir = _resolve_layout(out_dir)

    phd_bytes = (data_dir / 'GYM.PHD').read_bytes()
    pdp_bytes = (data_dir / 'GYM.PDP').read_bytes()
    drv_bytes = (data_dir / 'GYM.DRV').read_bytes()
    mot_bytes = (data_dir / 'GYM.MOT').read_bytes()

    # 1. Exact binary round-trip of GYM.PHD and GYM.PDP + itemcheck.tables
    L = trlev.read_level(str(data_dir / 'GYM.PHD'))
    assert trlev.write_tr1(L) == phd_bytes, 'GYM.PHD round-trip mismatch'
    P = read_pdp(data_dir / 'GYM.PDP')
    assert write_pdp(P) == pdp_bytes, 'GYM.PDP round-trip mismatch'
    if expect_items is not None:
        assert len(L.items) == expect_items, f'Item count {len(L.items)} != {expect_items}'

    S_phd = AnimSet(L)
    S_pdp = AnimSet(P)
    itemcheck.tables(L, S_phd, 'Patched PHD')
    itemcheck.tables(L, S_pdp, 'Patched PDP')

    # 2. Verify PHY2, CAB2 and VEH2 trailer lengths & every VEH2 slot's frame sizes and duplicate frames
    phy_idx = drv_bytes.find(b'PHY2')
    if phy_idx >= 0:
        assert struct.unpack_from('<I', drv_bytes, phy_idx + 4)[0] == len(pdp_bytes), 'PHY2 pdp_size mismatch'
    cab_idx = drv_bytes.find(b'CAB2')
    if cab_idx >= 0:
        assert struct.unpack_from('<I', drv_bytes, cab_idx + 4)[0] == len(phd_bytes), 'CAB2 phd_size mismatch'

    hdr, entries = parse_veh2(drv_bytes)
    assert hdr['phd_bytes'] == len(phd_bytes) and hdr['pdp_bytes'] == len(pdp_bytes)
    assert hdr['count'] == 7

    for e in entries:
        oid = e['object_id']
        n = e['nmeshes']
        fbytes = e['frame_bytes']
        assert fbytes == 20 + 4 * n

        m_phd = next(m for m in S_phd.movs if m[0] == oid)
        m_pdp = next(m for m in S_pdp.movs if m[0] == oid)
        assert m_phd[1] == n and m_pdp[1] == n
        assert m_phd[5] == e['phd_anim'] and m_pdp[5] == e['pdp_anim']

        # Verify duplicate 2-frame neutral buffers in both PHD & PDP
        for label, S, anim_idx, foff in (
            ('PHD', S_phd, e['phd_anim'], e['phd_frame_off']),
            ('PDP', S_pdp, e['pdp_anim'], e['pdp_frame_off']),
        ):
            a = S.anims[anim_idx]
            assert a[0] == foff
            f0 = S.frames[foff:foff + fbytes]
            f1 = S.frames[foff + fbytes:foff + 2 * fbytes]
            assert len(f0) == fbytes and f0 == f1, f'{label} oid {oid} duplicate frame check failed'
            assert struct.unpack_from('<h', f0, 18)[0] == n

        if not (e['entry_flags'] & 1):
            sa = S_pdp.anims[e['scratch_anim']]
            sf0 = S_pdp.frames[sa[0]:sa[0] + fbytes]
            sf1 = S_pdp.frames[sa[0] + fbytes:sa[0] + 2 * fbytes]
            assert len(sf0) == fbytes and sf0 == sf1
            assert struct.unpack_from('<h', sf0, 18)[0] == n

    # 3. Verify GYM.MOT pdp_size & all 8 rig-0 clips
    mot_found = bail_clips.verify_mot(mot_bytes, len(pdp_bytes))

    # 4. Verify copied TRMs & DDS files using fixed multi-shader trg.trm_ids()!
    manifest = json.loads((bundle_dir / 'manifest.json').read_text(encoding='utf-8'))
    for rec in manifest['models']:
        trm_path = item_dir / f'{rec["model_name"]}.TRM'
        assert trm_path.is_file(), f'Missing {trm_path}'
        ids = trg.trm_ids(trm_path)
        assert ids, f'Empty texture IDs in {trm_path}'
        for tid in ids:
            assert (tex_dir / f'{tid}.DDS').is_file(), f'TRM {trm_path.name} references missing {tid}.DDS'

    for name in ('fx_flame', 'fx_smoke', 'fx_scorch'):
        assert (vfx_dir / f'{name}.DDS').is_file()
        assert (vfx_dir / f'{name}.png').is_file()

    # 5. Verify GYM.MAP contains all new slots
    map_txt = (data_dir / 'GYM.MAP').read_text(encoding='ascii')
    overrides = dict(slot_overrides or {})
    for rec in manifest['models']:
        oid = overrides.get(rec['key'], int(rec['object_id']))
        if oid not in (137, 139, 140):
            slot_name = TR1_MAP_NAMES[oid]
            assert f'{slot_name}={rec["model_name"]}' in map_txt, f'Missing {slot_name}={rec["model_name"]} in GYM.MAP'

    return dict(
        phd_bytes=len(phd_bytes),
        pdp_bytes=len(pdp_bytes),
        veh2_count=len(entries),
        mot_clips=len(mot_found),
    )


def main(argv: Optional[Sequence[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('target', type=Path, help='Target level directory (contains GYM.PHD or DATA/GYM.PHD)')
    ap.add_argument('--bundle', type=Path, required=True, help='Vehicle bundle directory from build_vehicles.py')
    ap.add_argument('--out', type=Path, default=None, help='Optional output directory (stages copy instead of in-place)')
    ap.add_argument('--slots', type=str, default='', help='Optional comma-separated key=slot overrides')
    ap.add_argument('--tex-base', type=int, default=1500, help='Base DDS ID for vehicle textures (default: 1500)')
    ap.add_argument('--skip-a37-proxies', action='store_true', help='Skip adding Classic box proxies for static A37 saloons')
    args = ap.parse_args(argv)

    res = patch_level(
        args.target,
        args.bundle,
        out_dir=args.out,
        slot_overrides=_parse_slot_overrides(args.slots),
        tex_base=args.tex_base,
        add_a37_proxies=not args.skip_a37_proxies,
    )
    print('patch_level PASS:', json.dumps(res, sort_keys=True))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
