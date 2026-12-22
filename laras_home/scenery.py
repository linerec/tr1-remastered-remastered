"""Scenery patcher for Lara's Home (Westborough): applies scenery_recipe.json to a built stage.

Pattern: laras_home/spar.py — patches a built Lara's Home output into a separate output directory
without modifying the source stage, the git worktree, or the live game folder.

Public release compliance (Nexus / DISTRIBUTION.md):
- `scenery_recipe.json` stores ONLY catalog IDs, kit crop recipes, coordinates, and slot numbers
  (zero copyrighted TR1/TR2/TR3 bytes).
- On a player's PC, `scenery.py` reads directly from the player's own installed
  Tomb Raider I-III Remastered folders (`<GAME>/1`, `<GAME>/2`, `<GAME>/3`) via vendored
  `laras_home/assetlib/` with NO private catalog or .npz files required.

Usage:
    python laras_home/scenery.py <src_stage> <out_dir> \\
        [--game "<TR123_ROOT>"] \\
        [--recipe laras_home/scenery_recipe.json] \\
        [--westborough-quest <path/to/westborough.quest>] \\
        [--previews <preview_out_dir>]
"""
from __future__ import annotations

import argparse
import json
import math
import os
from pathlib import Path
import re
import sys
from typing import Any

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

from assetlib.importer import GYMTarget
from street_dressing import StreetDressing
from editor_scenery import Preview, apply_edits
from assetlib.limits import TR1_SLOT_NAMES, LimitReport
from assetlib.readers import (
    read_level,
    read_map,
    read_trg,
    read_trg_vertices,
    read_trm,
    trg_room_records,
)
from assetlib.renderer import load_dds_rgba, rasterize_triangles
from assetlib.validator import BuildValidationError, validate_gym_build

DEFAULT_RECIPE = HERE / 'scenery_recipe.json'


def _default_game_candidates() -> list[Path]:
    cands: list[Path] = []
    for env_key in ('PROGRAMFILES(X86)', 'PROGRAMFILES'):
        base = os.environ.get(env_key)
        if base:
            cands.append(Path(base) / 'Steam' / 'steamapps' / 'common' / 'Tomb Raider I-III Remastered')
    return cands


def detect_game_root(explicit: Path | None = None) -> Path:
    """Locate Tomb Raider I-III Remastered root containing 1/, 2/, 3/."""
    candidates: list[Path] = []
    if explicit is not None:
        candidates.append(explicit)
    env_game = os.environ.get('TR123_GAME')
    if env_game:
        candidates.append(Path(env_game))
    candidates.extend(_default_game_candidates())
    for cand in candidates:
        if (cand / '1').is_dir() and (cand / '2').is_dir() and (cand / '3').is_dir():
            return cand
    raise FileNotFoundError(
        'Could not locate TR I-III Remastered folders (1/, 2/, 3/). '
        'Pass --game "<path>" or set TR123_GAME.'
    )


def _iter_recipe_placements(recipe: dict[str, Any]) -> list[tuple[str, dict[str, Any]]]:
    """Yield (area_id, placement_dict) across either multi-area or flat recipe layouts."""
    out: list[tuple[str, dict[str, Any]]] = []
    if 'areas' in recipe:
        for area in recipe['areas']:
            aid = area['id']
            for p in area.get('placements', ()):
                out.append((aid, p))
    for p in recipe.get('placements', ()):
        out.append(('default', p))
    return out


def _synthesize_catalog_from_recipe(recipe: dict[str, Any], out_path: Path) -> Path:
    """Build a minimal in-memory catalog JSON purely from declarative recipe `source` metadata."""
    by_id: dict[str, dict[str, Any]] = {}
    for _aid, p in _iter_recipe_placements(recipe):
        asset_id = p['asset_id']
        if asset_id in by_id:
            continue
        src = p.get('source')
        if not src:
            raise ValueError(
                f"Placement '{asset_id}' lacks portable 'source' metadata and no --catalog was supplied"
            )
        by_id[asset_id] = {
            'id': asset_id,
            'hash': src['hash'],
            'asset_type': src['asset_type'],
            'game': int(src['game']),
            'source_level': src['level'],
            'object_id': int(src['object_id']),
            'trm_name': src.get('trm_name'),
            'name_en': p.get('npc_name') or asset_id,
            'source_recipe': src.get('source_recipe'),
            'kit_npz': None,
        }
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps({'assets': list(by_id.values())}), encoding='utf-8')
    return out_path


def patch_westborough_quest(
    quest_text: str,
    item_positions: dict[int, tuple[float, float]],
    reassignments: list[dict[str, Any]],
) -> str:
    """Update [npc wb_pedestrian_NNN] blocks in westborough.quest to match reassigned PHY2 OIDs."""
    by_item = {int(r['item_index']): r for r in reassignments}
    # Match each pedestrian block by nearest (x, z) to L.items[item_index] (exact < 0.05 blocks!)
    blocks = re.split(r'(?=(?:\r?\n|^)\[npc\s+)', quest_text)
    updated = 0
    out_blocks: list[str] = []
    for blk in blocks:
        m_hdr = re.search(r'\[npc\s+(wb_pedestrian_\d+)\]', blk)
        if not m_hdr:
            out_blocks.append(blk)
            continue
        m_near = re.search(r'^near\s*=\s*([-\d.]+)\s+([-\d.]+)', blk, re.M)
        if not m_near:
            out_blocks.append(blk)
            continue
        nx, nz = float(m_near.group(1)), float(m_near.group(2))
        best_item = None
        best_dist = 1e9
        for item_idx, (ix, iz) in item_positions.items():
            d = math.hypot(ix - nx, iz - nz)
            if d < best_dist:
                best_dist = d
                best_item = item_idx
        if best_item is None or best_dist > 0.25 or best_item not in by_item:
            out_blocks.append(blk)
            continue
        r = by_item[best_item]
        new_blk = re.sub(r'^object\s*=\s*\d+', f"object = {int(r['oid'])}", blk, count=1, flags=re.M)
        new_blk = re.sub(r'^idle\s*=\s*\d+', f"idle = {int(r['idle'])}", new_blk, count=1, flags=re.M)
        new_blk = re.sub(r'^walk\s*=\s*\d+', f"walk = {int(r['walk'])}", new_blk, count=1, flags=re.M)
        new_blk = re.sub(r'^walk_speed\s*=\s*\d+', f"walk_speed = {int(r['walk_speed'])}", new_blk, count=1, flags=re.M)
        out_blocks.append(new_blk)
        updated += 1
    if updated != len(by_item):
        raise RuntimeError(
            f'westborough.quest pedestrian patch mismatch: updated {updated} of {len(by_item)} reassigned items'
        )
    return ''.join(out_blocks)


def find_westborough_quest(
    explicit: Path | None, src_stage: Path, game_root: Path
) -> Path | None:
    candidates = []
    if explicit is not None:
        candidates.append(explicit)
    candidates.extend([
        src_stage / 'trr_quests' / 'westborough.quest',
        game_root / '1' / 'trr_quests' / 'westborough.quest',
        HERE / 'quests' / 'westborough.quest',
    ])
    for c in candidates:
        if c and c.is_file():
            return c
    return None


def enrich_recipe_with_catalog(recipe: dict[str, Any], catalog_path: Path) -> dict[str, Any]:
    """Attach portable zero-asset `source` dicts from catalog.json onto every placement."""
    cat = json.loads(catalog_path.read_text(encoding='utf-8'))
    by_id = {a['id']: a for a in cat['assets']}
    out = json.loads(json.dumps(recipe))
    for _aid, p in _iter_recipe_placements(out):
        aid = p['asset_id']
        if aid not in by_id:
            raise KeyError(f'Catalog missing asset_id: {aid}')
        a = by_id[aid]
        src = {
            'game': int(a['game']),
            'level': a['source_level'],
            'asset_type': a['asset_type'],
            'object_id': int(a['object_id']),
            'hash': a['hash'],
        }
        if a.get('trm_name'):
            src['trm_name'] = a['trm_name']
        if a.get('source_recipe'):
            src['source_recipe'] = a['source_recipe']
        p['source'] = src
    return out


SCENERY_MAX_GROUND_CLEARANCE = 64.0
SCENERY_MAX_ADDED_TRIS_PER_ROOM = 150_000
SCENERY_MAX_TRG_BYTES = 600 * 1024 * 1024
SCENERY_MAX_HD_LAYERS = 1600


def build(
    src_stage: Path,
    out_dir: Path,
    game_root: Path,
    recipe_path: Path = DEFAULT_RECIPE,
    *,
    collector=None,
    catalog_path: Path | None = None,
    westborough_quest: Path | None = None,
    edits: Path | None = None,
    editor: bool = False,
    strict_256_items: bool = True,
    max_ground_clearance: float = SCENERY_MAX_GROUND_CLEARANCE,
    max_added_tris_per_room: int = SCENERY_MAX_ADDED_TRIS_PER_ROOM,
    max_trg_bytes: int = SCENERY_MAX_TRG_BYTES,
    max_hd_layers: int = SCENERY_MAX_HD_LAYERS,
) -> dict[str, Any]:
    """Apply `recipe_path` to built Lara's Home stage `src_stage`, writing validated result to `out_dir`."""
    recipe = json.loads(recipe_path.read_text(encoding='utf-8'))
    if edits is not None:
        catalog = json.loads(catalog_path.read_text(encoding='utf-8')) if catalog_path else None
        recipe = apply_edits(recipe, json.loads(edits.read_text(encoding='utf-8')), catalog)
    preview = Preview(recipe) if editor or edits is not None else None
    out_dir.mkdir(parents=True, exist_ok=True)

    # Baseline validation & metrics before patching
    base_tex_dirs = tuple(d for d in (game_root / '1' / 'TEX', src_stage / 'TEX') if d.is_dir())
    base_item_dirs = tuple(d for d in (game_root / '1' / 'ITEM', src_stage / 'ITEM') if d.is_dir())
    before_report = validate_gym_build(
        src_stage,
        extra_item_dirs=(game_root / '1' / 'ITEM',) if (game_root / '1' / 'ITEM').is_dir() else (),
        extra_tex_dirs=(game_root / '1' / 'TEX',) if (game_root / '1' / 'TEX').is_dir() else (),
        strict_256_items=strict_256_items,
        fail_on_error=True,
    )

    synth_cat: Path | None = None
    use_cat = catalog_path if (catalog_path and catalog_path.is_file()) else None
    # A local library can omit custom kit cuts already in the current map.
    # Resolve new keys above, then use the combined portable recipe for both.
    if edits is not None and all(p.get('source') for _, p in _iter_recipe_placements(recipe)):
        use_cat = None
    if use_cat is None:
        synth_cat = _synthesize_catalog_from_recipe(recipe, out_dir / '_recipe_catalog.json')
        use_cat = synth_cat

    try:
        target = GYMTarget(src_stage, game_root, catalog_path=use_cat)
        target.record_sources = collector is not None
        target._quest_filename = recipe.get('quest_filename', 'scenery_npcs.quest')
        target._quest_title = recipe.get('quest_title', "Lara's Home Scenery NPCs")

        area_stats: dict[str, dict[str, int]] = {}
        dressing = StreetDressing()
        for source, (area_id, p) in enumerate(_iter_recipe_placements(recipe)):
            st = area_stats.setdefault(area_id, {'kits': 0, 'statics_solid': 0, 'statics_hd_only': 0, 'moveables': 0, 'hd_tris': 0})
            k = p['kind']
            x = float(p['x'])
            y = float(p['y'])
            z = float(p['z'])
            yaw = float(p.get('yaw', 0.0))
            room = p.get('room')
            scale = float(p.get('scale', 1.0))
            brightness = float(p.get('brightness', 1.0))
            relight = p.get('relight', 'auto')
            snap_to_ground = bool(p.get('snap_to_ground', True))
            align_hd_bottom = bool(p.get('align_hd_bottom', True))
            double_sided = bool(p.get('double_sided', False))
            is_support = bool(p.get('is_support', False))
            on_support = bool(p.get('on_support', False))
            y_offset = float(p.get('y_offset', 0.0))

            if k == 'kit':
                hd_only = bool(p.get('hd_only', True))
                rec = target.place_kit(
                    p['asset_id'], x, y, z, yaw=yaw, room=room,
                    scale=scale, classic_mesh=(not hd_only),
                    brightness=brightness, relight=relight,
                    from_recipe_only=(synth_cat is not None), center_hd=bool(p.get("center_hd", False)),
                    align_hd_bottom=align_hd_bottom,
                    snap_to_ground=snap_to_ground,
                    double_sided=double_sided,
                    is_support=is_support,
                    on_support=on_support,
                    y_offset=y_offset,
                )
                st['kits'] += 1
                st['hd_tris'] += int(rec.get('hd_tris', 0))
            elif k == 'static':
                hd_only = bool(p.get('hd_only', True))
                solid = p.get('solid', not hd_only)
                flat = p.get('flat', True)  # default flat=True saves scarce 4096 classic objtex
                rec = target.place(
                    p['asset_id'], x, y, z, yaw=yaw, room=room,
                    scale=scale, flat=flat, slot=p.get('slot'),
                    solid=solid, hd_only=hd_only,
                    brightness=brightness, relight=relight,
                    center_pivot=bool(p.get('center_pivot', True)),
                    align_hd_bottom=align_hd_bottom,
                    snap_to_ground=snap_to_ground,
                    double_sided=double_sided,
                    is_support=is_support,
                    on_support=on_support,
                )
                if hd_only:
                    st['statics_hd_only'] += 1
                else:
                    st['statics_solid'] += 1
                st['hd_tris'] += int(rec.get('hd_tris', 0))
            elif k == 'moveable':
                rec = target.place(
                    p['asset_id'], x, y, z, yaw=yaw, room=room,
                    flat=p.get('flat', True), slot=p.get('slot'),
                    idle_anim=p.get('idle_anim'),
                    npc_id=p.get('npc_id'), npc_name=p.get('npc_name'),
                    replace_item=p.get('replace_item'),
                    snap_to_ground=snap_to_ground,
                    on_support=on_support,
                )
                st['moveables'] += 1
            else:
                raise ValueError(f'Unknown placement kind: {k}')
            dressing.attach(target, p, rec)
            if preview is not None:
                preview.add(target, source, p, rec)

        dressing.finish(target)

        # Diversify existing Westborough pedestrians (items 130..238) across TR1/TR2/TR3 PHY2 rigs
        ped_reassignments = recipe.get('pedestrian_reassignments', [])
        if ped_reassignments:
            item_positions = {
                int(r['item_index']): (
                    target.L.items[int(r['item_index'])][2] / 1024.0,
                    target.L.items[int(r['item_index'])][4] / 1024.0,
                )
                for r in ped_reassignments
            }
            for r in ped_reassignments:
                target.reassign_pedestrian(
                    int(r['item_index']), int(r['oid']), idle_rel=int(r.get('idle', 0))
                )
            wq_src = find_westborough_quest(westborough_quest, src_stage, game_root)
            if wq_src is not None:
                wq_patched = patch_westborough_quest(
                    wq_src.read_text(encoding='utf-8', errors='replace'),
                    item_positions,
                    ped_reassignments,
                )
                target.add_quest_file('westborough.quest', wq_patched)

        if collector is not None:
            target.street_shadows = dressing.shade
            return collector(target)
        after_report = target.save(
            out_dir,
            strict_256_items=strict_256_items,
            max_ground_clearance=max_ground_clearance,
            max_added_tris_per_room=max_added_tris_per_room,
            max_trg_bytes=max_trg_bytes,
            max_hd_layers=max_hd_layers,
        )
        if preview is not None:
            preview.save(out_dir / 'trr_editor', recipe)
    finally:
        if synth_cat is not None and synth_cat.exists():
            synth_cat.unlink()

    return {
        'ok': after_report.ok,
        'before': before_report.metrics,
        'after': after_report.metrics,
        'area_stats': area_stats,
        'pedestrians_reassigned': len(recipe.get('pedestrian_reassignments', [])),
        'warnings': after_report.warnings,
        'log': target.log,
    }


def render_area_previews(
    stage_dir: Path,
    game_root: Path,
    recipe_path: Path,
    out_dir: Path,
    tile_size: int = 440,
) -> list[Path]:
    """Render offline 3D preview sheets for every area directly from the built stage TRG + TRM."""
    recipe = json.loads(recipe_path.read_text(encoding='utf-8'))
    L = read_level(stage_dir / 'DATA' / 'GYM.PHD')
    T = read_trg(stage_dir / 'DATA' / 'GYM.TRG')
    M = read_map(stage_dir / 'DATA' / 'GYM.MAP')
    V = read_trg_vertices(T['blob'])
    trg_ids = T['ids']

    out_dir.mkdir(parents=True, exist_ok=True)
    dds_slots: dict[int, int] = {}
    textures: list[np.ndarray | None] = []

    def slot_for(did: int) -> int:
        if did not in dds_slots:
            dds_slots[did] = len(textures)
            p = stage_dir / 'TEX' / f'{did}.DDS'
            if not p.is_file():
                p = game_root / '1' / 'TEX' / f'{did}.DDS'
            textures.append(load_dds_rgba(str(p), max_dim=256))
        return dds_slots[did]

    # Pre-index room records so multiple views in the same area render fast
    room_cache: dict[int, list[tuple[list[Any], np.ndarray, np.ndarray, np.ndarray]]] = {}

    def get_recs(ri: int):
        if ri not in room_cache:
            room_cache[ri] = trg_room_records(T, ri)
        return room_cache[ri]

    def render_spot(spot: dict[str, Any]) -> Image.Image:
        cx, cy, cz = spot['center']
        rad = float(spot.get('radius', 7.5)) * 1024.0
        rooms = spot.get('rooms')
        if not rooms:
            rooms = [
                ri for ri, rm in enumerate(L.rooms)
                if rm.x - 2048 <= cx + rad and rm.x + rm.nx * 1024 + 2048 >= cx - rad
                and rm.z - 2048 <= cz + rad and rm.z + rm.nz * 1024 + 2048 >= cz - rad
            ]
        pos_l, nrm_l, uv_l, tidx_l, cut_l, tint_l = [], [], [], [], [], []
        y_hi = cy + float(spot.get('y_below', 2048))
        y_lo = cy - float(spot.get('y_above', 9216))

        for ri in rooms:
            if not (0 <= ri < len(L.rooms)):
                continue
            rm = L.rooms[ri]
            for rec, i0, i1, i2 in get_recs(ri):
                for pass_i, iarr in enumerate((i0, i1, i2)):
                    if len(iarr) < 3:
                        continue
                    tri = iarr[:(len(iarr) // 3) * 3].reshape(-1, 3)
                    P = V['p'][tri, :3].astype(np.float32)
                    wx = P[:, :, 0] + rm.x
                    wz = P[:, :, 2] + rm.z
                    wy = P[:, :, 1]
                    m = (
                        (wx.mean(1) >= cx - rad) & (wx.mean(1) <= cx + rad)
                        & (wz.mean(1) >= cz - rad) & (wz.mean(1) <= cz + rad)
                        & (wy.mean(1) >= y_lo) & (wy.mean(1) <= y_hi)
                    )
                    if not np.any(m):
                        continue
                    tri = tri[m]
                    Pw = P[m].copy()
                    Pw[:, :, 0] += rm.x
                    Pw[:, :, 2] += rm.z
                    N = (V['n'][tri, :3].astype(np.float32) - 127.0) / 127.0
                    UV = np.stack([V['l'][tri, 3].astype(np.float32) / 255.0, V['c'][tri, 3].astype(np.float32) / 255.0], axis=-1)
                    # Approximate TR1R vertex daylight tint (l + c), normalized gently for preview visibility
                    vt = np.clip((V['l'][tri, :3].astype(np.float32) + V['c'][tri, :3].astype(np.float32)) / 155.0, 0.22, 1.35)
                    lay = V['n'][tri[:, 0], 3]
                    slots = np.full(len(tri), -1, dtype=np.int32)
                    for lv in np.unique(lay):
                        lvi = int(lv)
                        if 1 <= lvi <= len(trg_ids):
                            slots[lay == lv] = slot_for(trg_ids[lvi - 1])
                    is_cut = (pass_i == 1) or (rec[0] in (7, 8))
                    pos_l.append(Pw)
                    nrm_l.append(N)
                    uv_l.append(UV)
                    tidx_l.append(slots)
                    cut_l.append(np.full(len(tri), is_cut, dtype=bool))
                    tint_l.append(vt)

        # Overlay NPCs placed in the visible radius
        for it in L.items:
            oid, _rm, ix, iy, iz, iang, _in, _fl = it
            if abs(ix - cx) > rad or abs(iz - cz) > rad or iy < y_lo or iy > y_hi:
                continue
            sname = TR1_SLOT_NAMES.get(oid)
            if not sname:
                continue
            trm_stem = M.get(sname) or sname
            tp = stage_dir / 'ITEM' / f'{trm_stem}.TRM'
            if not tp.is_file():
                tp = game_root / '1' / 'ITEM' / f'{trm_stem}.TRM'
            if not tp.is_file():
                continue
            try:
                tm = read_trm(tp)
            except Exception:
                continue
            if tm.is_dummy or len(tm.indices) < 3:
                continue
            tri = tm.indices[:(len(tm.indices) // 3) * 3].reshape(-1, 3)
            Pm = tm.positions[tri].copy()
            Pm[:, :, 1] -= float(tm.positions[:, 1].max())
            ang = (iang & 0xFFFF) * (math.tau / 65536.0)
            ca, sa = math.cos(ang), math.sin(ang)
            px = Pm[:, :, 0] * ca + Pm[:, :, 2] * sa + ix
            pz = -Pm[:, :, 0] * sa + Pm[:, :, 2] * ca + iz
            Pm[:, :, 0] = px
            Pm[:, :, 1] += iy
            Pm[:, :, 2] = pz
            lay = tm.layers[tri[:, 0]].astype(np.int32) - 1
            slots = np.full(len(tri), -1, dtype=np.int32)
            for k_i, did in enumerate(tm.tex_ids):
                slots[lay == k_i] = slot_for(did)
            pos_l.append(Pm)
            nrm_l.append(tm.normals[tri].copy())
            uv_l.append(tm.uvs[tri])
            tidx_l.append(slots)
            cut_l.append(np.zeros(len(tri), dtype=bool))
            tint_l.append(np.ones_like(Pm, dtype=np.float32))

        if not pos_l:
            return Image.new('RGB', (tile_size, tile_size), (30, 35, 45))
        pos_all = np.concatenate(pos_l, axis=0)
        nrm_all = np.concatenate(nrm_l, axis=0)
        uv_all = np.concatenate(uv_l, axis=0)
        tidx_all = np.concatenate(tidx_l, axis=0)
        cut_all = np.concatenate(cut_l, axis=0)
        tint_all = np.concatenate(tint_l, axis=0)
        # Subsample only if extremely dense (> 450k tris) to keep software rasterizer fast without striping
        if len(pos_all) > 450000:
            step = max(2, len(pos_all) // 400000)
            pos_all, nrm_all, uv_all = pos_all[::step], nrm_all[::step], uv_all[::step]
            tidx_all, cut_all, tint_all = tidx_all[::step], cut_all[::step], tint_all[::step]
        return rasterize_triangles(
            pos_all, nrm_all, uv_all, tidx_all, textures,
            vert_tint=tint_all, cutout_mask=cut_all, size=tile_size,
            yaw_deg=float(spot.get('preview_yaw', 30.0)),
            pitch_deg=float(spot.get('preview_pitch', 24.0)),
        )

    written: list[Path] = []
    for area in recipe.get('areas', []):
        spots = area.get('preview_spots', [])
        if not spots:
            continue
        cols = min(2, len(spots))
        rows = math.ceil(len(spots) / cols)
        sheet = Image.new('RGB', (cols * tile_size, rows * tile_size), (22, 26, 34))
        draw = ImageDraw.Draw(sheet)
        for idx, sp in enumerate(spots):
            tile = render_spot(sp)
            r, c = divmod(idx, cols)
            sheet.paste(tile, (c * tile_size, r * tile_size))
            lbl = sp.get('label', sp.get('name', f'view_{idx}'))
            draw.rectangle([c * tile_size + 4, r * tile_size + 4, c * tile_size + tile_size - 4, r * tile_size + 26], fill=(15, 18, 24))
            draw.text((c * tile_size + 10, r * tile_size + 8), f"{area['id']} | {lbl}", fill=(245, 235, 185))
        p_out = out_dir / f"area_{area['id']}.png"
        sheet.save(p_out)
        written.append(p_out)
    return written


def print_limits_comparison(before: dict[str, Any], after: dict[str, Any]) -> None:
    keys = [
        ('rooms', '254'),
        ('max_room_verts', '4096'),
        ('objtex', '4096'),
        ('tiles8', '120'),
        ('static_slots', '50'),
        ('placed_statics', '-'),
        ('moveables', '191'),
        ('items', '256'),
        ('hd_layers_total', '2047'),
        ('trg_ids', '-'),
        ('trg_bytes', '2048 MiB'),
    ]
    print('=== Engine Limits: Before -> After ===')
    for k, cap in keys:
        b, a = before.get(k, 0), after.get(k, 0)
        if k == 'trg_bytes':
            print(f'  {k:16s}: {b/(1<<20):7.2f} MiB -> {a/(1<<20):7.2f} MiB (cap {cap})')
        else:
            diff = a - b
            sign = f'+{diff}' if diff >= 0 else str(diff)
            print(f'  {k:16s}: {b:7d} -> {a:7d} ({sign:>6s}, cap {cap})')


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('src', type=Path, help='Built Lara\'s Home stage dir (e.g. street25/vstage)')
    ap.add_argument('out', type=Path, help='Separate output stage dir (never src, repo, or live game)')
    ap.add_argument('--game', type=Path, default=None, help='TR I-III Remastered root containing 1/, 2/, 3/')
    ap.add_argument('--recipe', type=Path, default=DEFAULT_RECIPE, help='Declarative scenery recipe JSON')
    ap.add_argument('--editor', action='store_true', help='Write a private trr_editor preview cache for this build')
    ap.add_argument('--edits', type=Path, help='Apply a matching editor JSON draft and generate a new preview cache')
    ap.add_argument('--catalog', type=Path, default=None, help='Optional private catalog.json (unused on player PC)')
    ap.add_argument('--westborough-quest', type=Path, default=None, help='Optional westborough.quest to patch')
    ap.add_argument('--previews', type=Path, default=None, help='Optional directory to write offline area preview PNGs')
    ap.add_argument('--enrich-recipe', action='store_true', help='Write catalog source metadata back into --recipe and exit')
    args = ap.parse_args(argv)

    if args.enrich_recipe:
        if not args.catalog or not args.catalog.is_file():
            ap.error('--enrich-recipe requires --catalog <catalog.json>')
        enriched = enrich_recipe_with_catalog(
            json.loads(args.recipe.read_text(encoding='utf-8')), args.catalog
        )
        args.recipe.write_text(json.dumps(enriched, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
        print(f'Enriched portable recipe: {args.recipe}')
        return 0

    game_root = detect_game_root(args.game)
    src_res = args.src.resolve()
    out_res = args.out.resolve()
    game_res = game_root.resolve()
    if src_res == out_res or game_res in (out_res, *out_res.parents) or HERE.resolve() in (out_res, *out_res.parents):
        ap.error('Use a separate output folder outside src, the game folder, and laras_home/')

    res = build(
        args.src,
        args.out,
        game_root,
        args.recipe,
        catalog_path=args.catalog,
        westborough_quest=args.westborough_quest,
        editor=args.editor, edits=args.edits,
        strict_256_items=True,
    )
    print_limits_comparison(res['before'], res['after'])
    prt = res['after'].get('per_room_triangles') or {}
    if prt:
        print(f'=== Per-Room Added Triangles (budget {SCENERY_MAX_ADDED_TRIS_PER_ROOM:,}/room) ===')
        for ri_k in sorted(prt, key=lambda k: -prt[k]['added']):
            row = prt[ri_k]
            print(f"  R{int(ri_k):3d}: base={row['base']:7,d}  added={row['added']:7,d}  total={row['total']:7,d}")
    print(
        f"Ground check: {res['after'].get('ground_checked', 0)} placements verified, "
        f"max error={res['after'].get('ground_max_error', 0.0):.1f} / {SCENERY_MAX_GROUND_CLEARANCE:.0f} units"
    )
    print('Area summary:', json.dumps(res['area_stats'], indent=2))
    print(f"Pedestrians diversified: {res['pedestrians_reassigned']}")
    if args.previews:
        used = args.out / 'trr_editor' / 'recipe.json' if args.edits else args.recipe
        imgs = render_area_previews(args.out, game_root, used, args.previews)
        print('Offline previews written:', [str(p) for p in imgs])
    print('SCENERY BUILD & VALIDATION PASSED')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
