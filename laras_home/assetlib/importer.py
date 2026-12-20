"""GYM asset & building-kit importer: converts TR1/TR2/TR3 assets for Lara's Home (TR1 + TRR DLL).

Handles:
- Moveables & NPCs: classic mesh + palette/objtex conversion (auto-flat guard under 4096 objtex cap),
  TR2/TR3->TR1 frame conversion & animation remapping (PHD + PDP), TRM texture ID remapping
  (multi-shader safe), DDS copy/dedup, GYM.MAP binding, original idle animation selection.
- Static meshes (trees, plants, rocks, furniture, street props): classic static slot allocation
  + room.statics placement + HD TRG geometry extraction, rotation, texture remapping & merge.
- Building & terrain kits: classic room quads/tris + HD TRG geometry placement (from .npz or
  live source_recipe extraction from the player's own game install!).
- Companion sync: updates GYM.DRV (PHY2 pdp_size, CAB2 phd_size) and GYM.MOT (MOT1 pdp_size).
- Enforces and reports all verified TR1 + TRR engine limits via assetlib.limits.
"""
from __future__ import annotations

import hashlib
import json
import math
from pathlib import Path
import shutil
import struct
from typing import Any

import numpy as np
from PIL import Image

from .ground import (
    DEFAULT_MAX_ADDED_TRIS_PER_ROOM,
    DEFAULT_MAX_GROUND_CLEARANCE,
    GroundSampler,
    compute_hd_base_footprint,
    trg_room_triangle_counts,
)
from .kits import extract_kit_from_room, load_kit_npz
from .limits import (
    FREE_HD_TEX_BASE,
    MAX_HD_LAYERS_TRR,
    MAX_OBJTEX,
    MAX_ROOM_VERTS,
    MAX_SKIN_BONES,
    MAX_STATIC_SLOTS,
    MAX_TILES8,
    SAFE_FREE_MOVEABLE_SLOTS,
    TR1_SLOT_NAMES,
    TR1_SUPPORTED_TRG_RTYPES,
    UNSAFE_MOVEABLE_SLOTS,
    LimitReport,
    validate_target,
)
from .validator import BuildValidationError, validate_gym_build
from .mesh_ops import extract_static_hd, tr2_frame_to_tr1
from .readers import (
    TR1,
    TRG_ENGINE_IDS,
    TRG_LAYER_PARAMS,
    TRG_REC44,
    TRG_VDT,
    AnimSet,
    Level,
    pack_trg_vertices,
    parse_classic_mesh,
    parse_drv_phy2,
    patch_drv_phy2_slots,
    patch_drv_sizes,
    patch_mot_pdp_size,
    read_level,
    read_map,
    read_pdp_raw,
    read_tex,
    read_trg,
    read_trg_vertices,
    read_trm,
    remap_trm_textures,
    write_level,
    write_map,
    write_pdp_raw,
    write_tex,
    write_trg,
)

DEFAULT_CATALOG = Path(__file__).resolve().parent.parent / 'catalog' / 'catalog.json'


# ---------------------------------------------------------------------------
# Palette / texture / classic mesh conversion helpers
# ---------------------------------------------------------------------------

def _nearest_pal_indices(pal: np.ndarray, cols: np.ndarray) -> np.ndarray:
    """Map (N, 3) RGB uint8 colors to nearest TR1 palette index in 1..255 (0 = transparent)."""
    p = pal[1:].astype(np.int32)
    out = np.empty(len(cols), dtype=np.uint8)
    for s in range(0, len(cols), 4096):
        c = cols[s:s + 4096].astype(np.int32)
        d = ((c[:, None, :] - p[None, :, :]) ** 2).sum(2)
        out[s:s + 4096] = d.argmin(1) + 1
    return out


class _TilePacker:
    """Shelf packer for classic 256x256 8-bit texture pages."""

    def __init__(self, L: Level):
        self.L = L
        self.tiles: list[int] = []
        self.x = 256
        self.y = 256
        self.row = 0

    def place(self, w: int, h: int) -> tuple[int, int, int]:
        if self.x + w > 256:
            self.x = 0
            self.y += self.row
            self.row = 0
        if self.y + h > 256:
            if len(self.L.tiles8) >= MAX_TILES8:
                raise RuntimeError(f'Exceeded TR1 classic tile page limit ({MAX_TILES8})')
            self.tiles.append(len(self.L.tiles8))
            self.L.tiles8.append(bytes(65536))
            self.x = 0
            self.y = 0
            self.row = 0
        at = (self.tiles[-1], self.x, self.y)
        self.x += w
        self.row = max(self.row, h)
        return at

    def blit(self, tile_idx: int, x: int, y: int, pix: np.ndarray) -> None:
        buf = bytearray(self.L.tiles8[tile_idx])
        h, w = pix.shape
        for r in range(h):
            buf[(y + r) * 256 + x:(y + r) * 256 + x + w] = pix[r].tobytes()
        self.L.tiles8[tile_idx] = bytes(buf)


def _select_idle_anim_rel(aset: AnimSet, mov: list[int]) -> int:
    """Pick the best original idle/standing animation (relative index) from a moveable's own animations.

    Never creates synthetic keyframes; strictly picks among native animations:
    prefers a zero-speed looping animation (next_anim == self) with >= 1 keyframe, else 0.
    """
    n_an = aset.anim_count(mov)
    if n_an <= 1:
        return 0
    a0 = mov[5]
    best_rel = 0
    best_score = -1.0
    for rel in range(n_an):
        a = aset.anims[a0 + rel]
        speed = abs(a[4])
        accel = abs(a[5])
        dur = max(0, a[7] - a[6])
        self_loop = (a[8] == a0 + rel)
        true_cycle = self_loop and (dur > 0) and (a[9] < a[7])
        # Stationary looping animations are classic TR idle animations
        score = 0.0
        if speed == 0 and accel == 0:
            score += 10.0
        elif speed < 32768:
            score += 3.0
        if true_cycle:
            score += 10.0
        elif self_loop:
            score += 6.0
        if 8 <= dur <= 180:
            score += 4.0
        elif dur > 0:
            score += 1.5
        if a[0] + 12 <= len(aset.frames):
            bb_ymax = struct.unpack_from('<h', aset.frames, a[0] + 6)[0]
            if -64 <= bb_ymax <= 64:
                score += 2.0  # grounded standing pose
        if rel == 0:
            score += 0.5  # slight tie-breaker toward first native animation
        if score > best_score:
            best_score = score
            best_rel = rel
    return best_rel


def _append_anim_object(
    dst: AnimSet, src: AnimSet, oid: int, mesh_start: int, new_oid: int, is_tr23: bool
) -> list[int]:
    """Append moveable `oid` from `src` into `dst` as `new_oid`, preserving ALL existing indices/offsets."""
    m = src.moveable_by_id(oid)
    if m is None:
        raise ValueError(f'Moveable {oid} not found in source AnimSet')
    if dst.moveable_by_id(new_oid) is not None:
        raise ValueError(f'Moveable slot {new_oid} already occupied in target')
    if m[1] > MAX_SKIN_BONES:
        raise ValueError(f'Moveable {oid} has {m[1]} bones > TR1 SKIN_MAX_BONES ({MAX_SKIN_BONES})')

    n_an = src.anim_count(m)
    a0 = m[5]
    da = len(dst.anims) - a0
    f0 = m[4]
    later = [t[4] for t in src.movs if t[4] > f0]
    f1 = min(later) if later else len(src.frames)

    while len(dst.frames) % 4:
        dst.frames.extend(b'\x00\x00')
    base_f = len(dst.frames)

    if is_tr23:
        if n_an > 0:
            sizes: dict[int, int] = {}
            for a in src.anims[a0:a0 + n_an]:
                fsz = a[2]
                if fsz <= 0:
                    raise ValueError(f'Invalid TR2/TR3 frame size {fsz} for oid {oid}')
                sizes[a[0]] = fsz
            starts = sorted(sizes)
            new_at: dict[int, int] = {}
            for o_s, o_e in zip(starts, starts[1:] + [f1]):
                new_at[o_s] = len(dst.frames)
                stride = sizes[o_s] * 2
                k = o_s
                if o_e <= o_s:
                    # Single-frame or shared frame outside [f0, f1]
                    if k + stride <= len(src.frames):
                        dst.frames.extend(tr2_frame_to_tr1(src.frames, k, m[1]))
                else:
                    while k + stride <= o_e:
                        dst.frames.extend(tr2_frame_to_tr1(src.frames, k, m[1]))
                        k += stride
            frame_at = lambda off: new_at.get(off, base_f)
            if f0 not in new_at and f0 + 18 <= len(src.frames):
                new_at[f0] = len(dst.frames)
                dst.frames.extend(tr2_frame_to_tr1(src.frames, f0, m[1]))
        else:
            new_f0 = len(dst.frames)
            if f0 + 18 <= len(src.frames):
                dst.frames.extend(tr2_frame_to_tr1(src.frames, f0, m[1]))
            frame_at = lambda _off: new_f0
    else:
        frame_at = lambda off: (off + base_f - f0) if (f0 <= off < f1) else base_f
        dst.frames.extend(src.frames[f0:f1])

    nt = max(0, m[1] - 1) * 4
    tree_at = len(dst.trees)
    dst.trees.extend(src.trees[m[3]:m[3] + nt])

    for a in src.anims[a0:a0 + n_an]:
        na = list(a)
        na[0] = frame_at(na[0])
        if is_tr23:
            na[2] = 0  # TR1 anims always store frame_size == 0
        # Remap next_anim (keep within this object's animation block)
        if a0 <= na[8] < a0 + n_an:
            na[8] = na[8] + da
        else:
            na[8] = a0 + da
            na[9] = na[6]
        if na[10]:
            sc_at = len(dst.sc)
            for s in src.sc[na[11]:na[11] + na[10]]:
                d_at = len(dst.disp)
                for d in src.disp[s[2]:s[2] + s[1]]:
                    nxt = d[2] + da if (a0 <= d[2] < a0 + n_an) else (a0 + da)
                    dst.disp.append([d[0], d[1], nxt, d[3]])
                dst.sc.append([s[0], s[1], d_at])
            na[11] = sc_at
        if na[12]:
            c_at = len(dst.cmds)
            i = na[13]
            kept = 0
            for _ in range(na[12]):
                if i >= len(src.cmds):
                    break
                c = src.cmds[i]
                i += 1
                nops = {1: 3, 2: 2, 5: 2, 6: 2}.get(c, 0)
                if not (is_tr23 and c in (5, 6)):
                    dst.cmds.extend([c] + src.cmds[i:i + nops])
                    kept += 1
                i += nops
            na[12] = kept
            na[13] = c_at if kept else 0
        dst.anims.append(na)

    new_mov = [new_oid, m[1], mesh_start, tree_at, frame_at(f0), (a0 + da) if n_an else 0xFFFF]
    dst.movs.append(new_mov)
    dst.movs.sort(key=lambda t: t[0])
    return new_mov


def _remap_trg_params(rec: list[Any], mapping: np.ndarray) -> None:
    for k in TRG_LAYER_PARAMS.get(rec[0], ()):
        layer = int(rec[k] + 0.5)
        if 0 < layer < len(mapping):
            rec[k] = float(mapping[layer])


# ---------------------------------------------------------------------------
# Catalog loading helper
# ---------------------------------------------------------------------------

def load_catalog(catalog_path: str | Path | None = None) -> dict[str, Any]:
    p = Path(catalog_path) if catalog_path is not None else DEFAULT_CATALOG
    return json.loads(p.read_text(encoding='utf-8'))


# ---------------------------------------------------------------------------
# Main GYMTarget Importer
# ---------------------------------------------------------------------------

class GYMTarget:
    """Editable copy of Lara's Home (GYM) that accepts catalog assets and building/terrain kits.

    Never modifies `gym_dir` or `gamedata_root`; writes complete staged files only on `save(out_dir)`.
    """

    def __init__(
        self,
        gym_dir: str | Path,
        gamedata_root: str | Path,
        catalog_path: str | Path | None = None,
        tex_dir_1: str | Path | None = None,
        item_dir_1: str | Path | None = None,
    ):
        g_in = Path(gym_dir)
        if (g_in / 'DATA' / 'GYM.PHD').is_file():
            self.stage_src: Path | None = g_in
            self.gym_dir = g_in / 'DATA'
        else:
            self.stage_src = g_in.parent if (g_in.parent / 'ITEM').is_dir() or (g_in.parent / 'TEX').is_dir() else None
            self.gym_dir = g_in
        self.gamedata = Path(gamedata_root)
        self.tex_dir_1 = Path(tex_dir_1) if tex_dir_1 else (self.gamedata / '1' / 'TEX')
        self.item_dir_1 = Path(item_dir_1) if item_dir_1 else (self.gamedata / '1' / 'ITEM')
        self.catalog_path = Path(catalog_path) if catalog_path else (DEFAULT_CATALOG if DEFAULT_CATALOG.is_file() else None)
        self.catalog_dir = self.catalog_path.parent if self.catalog_path else Path('.')
        self.catalog = load_catalog(self.catalog_path) if (self.catalog_path and self.catalog_path.is_file()) else {'assets': []}
        self.by_id: dict[str, dict[str, Any]] = {a['id']: a for a in self.catalog['assets']}
        self.by_hash: dict[str, dict[str, Any]] = {a['hash']: a for a in self.catalog['assets']}

        # Load target GYM files
        self.L = read_level(self.gym_dir / 'GYM.PHD')
        self.P = read_pdp_raw(self.gym_dir / 'GYM.PDP')
        self.T = read_trg(self.gym_dir / 'GYM.TRG')
        self.tex_ids, self.tex_layers = read_tex(self.gym_dir / 'GYM.TEX')
        self.map_dict = read_map(self.gym_dir / 'GYM.MAP')

        # Editable classic mesh & animation buffers
        self.phd_anim = AnimSet(self.L)
        self.pdp_anim = AnimSet(self.P)
        self.md = bytearray(self.L.meshdata[1])
        self.mptr = list(struct.unpack(f'<{self.L.meshptrs[0]}I', self.L.meshptrs[1]))
        self.pal = self.L.palette_rgb()
        self.packer = _TilePacker(self.L)
        self._classic_ot_cache: dict[tuple[str, int], int] = {}
        self._flat_col_cache: dict[tuple[str, int], int] = {}

        # Existing GYM classic objtex mean colors (for zero-objtex-cost kit fallback)
        self._gym_ot_colors: np.ndarray | None = None

        # Editable TRG buffers
        blob = self.T['blob']
        ni, nv = struct.unpack_from('<II', blob, 0)
        self._orig_trg_ids_count = len(self.T['ids'])
        self._base_n44_by_room: list[int] = [max(0, int(r['n44'])) for r in self.T['rooms']]
        self._base_tris_by_room: list[int] = trg_room_triangle_counts(self.T)
        self.ground = GroundSampler(self.L, self.T)
        self.trg_ids: list[int] = list(self.T['ids'])
        self._trg_idx_base = np.frombuffer(blob, '<u4', ni, 8).copy()
        self._trg_v_base = read_trg_vertices(blob)
        self._trg_room_additions: dict[int, list[dict[str, Any]]] = {}

        # HD texture allocator & dedup by SHA1 (include both base TR1 TEX and src stage TEX)
        self._taken_tex: set[int] = set(self.trg_ids) | set(self.tex_ids)
        src_tex_dirs = [self.tex_dir_1]
        if self.stage_src and (self.stage_src / 'TEX').is_dir():
            src_tex_dirs.append(self.stage_src / 'TEX')
        for td in src_tex_dirs:
            if td.is_dir():
                for f in td.iterdir():
                    stem = f.stem.split('_')[0]
                    if stem.isdigit():
                        self._taken_tex.add(int(stem))
        self._next_hd_id = FREE_HD_TEX_BASE
        self._dds_hash_to_id: dict[str, int] = {}
        for tid in self.trg_ids + self.tex_ids:
            p = None
            if self.stage_src and (self.stage_src / 'TEX' / f'{tid}.DDS').is_file():
                p = self.stage_src / 'TEX' / f'{tid}.DDS'
            elif (self.tex_dir_1 / f'{tid}.DDS').is_file():
                p = self.tex_dir_1 / f'{tid}.DDS'
            if p is not None:
                self._dds_hash_to_id.setdefault(hashlib.sha1(p.read_bytes()).hexdigest(), tid)
        self._game_dds_map: dict[tuple[int, int], int] = {}
        self._staged_dds: dict[int, Path] = {}
        self._staged_trms: dict[str, bytes] = {}
        self._dds_alpha_cache: dict[tuple[int, int], tuple[tuple[int, int], bool, np.ndarray | None]] = {}

        # Source level & extracted geometry caches (read-only)
        self._src_levels: dict[tuple[int, str], Level] = {}
        self._src_pdps: dict[tuple[int, str], dict[str, tuple[int, bytes]]] = {}
        self._src_trgs: dict[tuple[int, str], tuple[dict[str, Any], tuple[np.ndarray, np.ndarray]]] = {}
        self._static_hd_cache: dict[tuple[int, str, int], dict[str, Any] | None] = {}
        self._kit_geom_cache: dict[tuple[Any, ...], dict[str, Any] | None] = {}

        # Asset reuse & PHY2 pedestrian reassignment tracking
        self._imported_moveables: dict[str, tuple[int, int]] = {}  # hash -> (tr1_slot, idle_rel)
        self._imported_statics: dict[str, int] = {}                # hash -> tr1_static_id
        self._phy2_reassignments: dict[int, int] = {}              # item_idx -> new_oid
        self._extra_quest_files: dict[str, str] = {}               # filename -> text
        self._placements: list[dict[str, Any]] = []
        self._quest_npcs: list[dict[str, Any]] = []
        self._quest_filename: str = 'scenery_npcs.quest'
        self._quest_title: str = 'Scenery NPCs'
        self.log: list[str] = []

    # ------------------------------------------------------------------
    # Source loaders (supports both gamedata/<g>/ and <GAME>/<g>/DATA/)
    # ------------------------------------------------------------------

    def _game_data_dir(self, game: int) -> Path:
        gdir = self.gamedata / str(game)
        if (gdir / 'DATA').is_dir():
            return gdir / 'DATA'
        return gdir

    def _game_tex_dir(self, game: int) -> Path:
        return self.gamedata / str(game) / 'TEX'

    def _game_item_dir(self, game: int) -> Path:
        return self.gamedata / str(game) / 'ITEM'

    def _src_level(self, game: int, stem: str) -> Level:
        key = (game, stem.upper())
        if key not in self._src_levels:
            ext = '.PHD' if game == 1 else '.TR2'
            self._src_levels[key] = read_level(self._game_data_dir(game) / f'{stem.upper()}{ext}')
        return self._src_levels[key]

    def _src_pdp(self, game: int, stem: str) -> dict[str, tuple[int, bytes]]:
        key = (game, stem.upper())
        if key not in self._src_pdps:
            p = self._game_data_dir(game) / f'{stem.upper()}.PDP'
            self._src_pdps[key] = read_pdp_raw(p)
        return self._src_pdps[key]

    def _src_trg(self, game: int, stem: str) -> tuple[dict[str, Any], tuple[np.ndarray, np.ndarray]]:
        key = (game, stem.upper())
        if key not in self._src_trgs:
            T = read_trg(self._game_data_dir(game) / f'{stem.upper()}.TRG')
            blob = T['blob']
            ni = struct.unpack_from('<I', blob, 0)[0]
            cache = (np.frombuffer(blob, '<u4', ni, 8), read_trg_vertices(blob))
            self._src_trgs[key] = (T, cache)
        return self._src_trgs[key]

    # ------------------------------------------------------------------
    # Lookup & allocation helpers
    # ------------------------------------------------------------------

    def resolve_asset(self, asset_id_or_hash: str) -> dict[str, Any]:
        if asset_id_or_hash in self.by_id:
            return self.by_id[asset_id_or_hash]
        if asset_id_or_hash in self.by_hash:
            return self.by_hash[asset_id_or_hash]
        raise KeyError(f'Unknown catalog asset: {asset_id_or_hash}')

    def _alloc_hd_tex(self, game: int, src_dds_id: int) -> int:
        key = (game, int(src_dds_id))
        if key in self._game_dds_map:
            return self._game_dds_map[key]
        src_path = self._game_tex_dir(game) / f'{src_dds_id}.DDS'
        if not src_path.is_file():
            # Fallback to existing GYM texture 0 if missing
            return self.trg_ids[0]
        if game == 1 and (self.tex_dir_1 / f'{src_dds_id}.DDS').is_file():
            self._game_dds_map[key] = int(src_dds_id)
            return int(src_dds_id)
        h = hashlib.sha1(src_path.read_bytes()).hexdigest()
        if h in self._dds_hash_to_id:
            nid = self._dds_hash_to_id[h]
            self._game_dds_map[key] = nid
            return nid
        while self._next_hd_id in self._taken_tex:
            # Rebuilding over an installed scenery pack should not shift every layer ID.
            # Still stage the picture: the output must work on a clean installation.
            existing = self.tex_dir_1 / f'{self._next_hd_id}.DDS'
            if (existing.is_file() and self._next_hd_id not in self._staged_dds
                    and not (self.stage_src and (self.stage_src / 'TEX' / existing.name).exists())
                    and existing.read_bytes() == src_path.read_bytes()):
                break
            self._next_hd_id += 1
        nid = self._next_hd_id
        self._taken_tex.add(nid)
        self._dds_hash_to_id[h] = nid
        self._game_dds_map[key] = nid
        self._staged_dds[nid] = src_path
        return nid

    def _trg_layer_for_dds(self, dds_id: int) -> int:
        """Return 1-based layer index into self.trg_ids, appending dds_id if needed."""
        try:
            return self.trg_ids.index(dds_id) + 1
        except ValueError:
            if len(self.trg_ids) + TRG_ENGINE_IDS >= MAX_HD_LAYERS_TRR:
                raise RuntimeError(f'Exceeded TRR wide_tex HD layer cap ({MAX_HD_LAYERS_TRR})')
            self.trg_ids.append(dds_id)
            return len(self.trg_ids)

    def _alloc_free_static_slot(self) -> int:
        used = {s[0] for s in self.L.staticmeshes}
        for cand in range(MAX_STATIC_SLOTS):
            if cand not in used:
                return cand
        raise RuntimeError(f'No free TR1 static mesh slots (0..{MAX_STATIC_SLOTS - 1} all occupied)')

    def _alloc_free_moveable_slot(self, preferred: int | None = None) -> int:
        used = {m[0] for m in self.phd_anim.movs} | {m[0] for m in self.pdp_anim.movs}
        if preferred is not None:
            if preferred in UNSAFE_MOVEABLE_SLOTS:
                raise ValueError(
                    f'Refusing unsafe TR1 moveable slot {preferred}: {UNSAFE_MOVEABLE_SLOTS[preferred]}'
                )
            if preferred in used:
                raise RuntimeError(f'Requested TR1 moveable slot {preferred} is already occupied')
            return preferred
        for cand in SAFE_FREE_MOVEABLE_SLOTS:
            if cand not in used and cand not in UNSAFE_MOVEABLE_SLOTS:
                return cand
        raise RuntimeError('No safe free TR1 moveable slots remaining')

    def find_room(self, x: float, y: float, z: float) -> int:
        """Locate the best walkable room containing world point (x, y, z)."""
        xi, zi = int(round(x)), int(round(z))
        cands = []
        for ri, rm in enumerate(self.L.rooms):
            ix = xi // 1024 - rm.x // 1024
            iz = zi // 1024 - rm.z // 1024
            if not (0 <= ix < rm.nx and 0 <= iz < rm.nz):
                continue
            sec = rm.sectors[ix * rm.nz + iz]
            if sec[3] == -127 or sec[5] == -127:
                continue
            fy, cy = sec[3] * 256, sec[5] * 256
            if cy - 256 <= y <= fy + 512:
                cands.append((abs(fy - y), ri))
        if not cands:
            raise ValueError(f'No walkable GYM room found at ({x:.0f}, {y:.0f}, {z:.0f})')
        return min(cands)[1]

    # ------------------------------------------------------------------
    # Classic mesh conversion (textured or flat-palette under 4096 objtex)
    # ------------------------------------------------------------------

    def _src_ot_flat_col(self, S: Level, ot_idx: int) -> int:
        key = (S.path, ot_idx & 0x7FFF)
        if key not in self._flat_col_cache:
            _attr, tile_w, uv = S.objtex[ot_idx & 0x7FFF]
            xs = [c[1] for c in uv]
            ys = [c[3] for c in uv]
            if uv[3] == (0, 0, 0, 0):
                xs, ys = xs[:3], ys[:3]
            tile = S.tile_rgba(tile_w & 0x7FFF)
            patch = tile[min(ys):max(ys) + 1, min(xs):max(xs) + 1]
            opaque = patch[patch[:, :, 3] > 0][:, :3]
            mean = opaque.mean(0) if len(opaque) else np.array([128.0, 128.0, 128.0])
            self._flat_col_cache[key] = int(_nearest_pal_indices(self.pal, mean[None, :].astype(np.uint8))[0])
        return self._flat_col_cache[key]

    def _import_src_ot(self, S: Level, ot_idx: int) -> int:
        key = (S.path, ot_idx & 0x7FFF)
        if key in self._classic_ot_cache:
            return self._classic_ot_cache[key]
        if len(self.L.objtex) >= MAX_OBJTEX:
            raise RuntimeError(f'TR1 objtex limit ({MAX_OBJTEX}) reached')
        attr, tile_w, uv = S.objtex[ot_idx & 0x7FFF]
        xs = [c[1] for c in uv]
        ys = [c[3] for c in uv]
        if uv[3] == (0, 0, 0, 0):
            xs, ys = xs[:3], ys[:3]
        x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
        rgba = S.tile_rgba(tile_w & 0x7FFF)[y0:y1 + 1, x0:x1 + 1]
        h, w = rgba.shape[:2]
        flat_rgb = rgba[:, :, :3].reshape(-1, 3)
        alpha = rgba[:, :, 3].reshape(-1)
        idx_px = _nearest_pal_indices(self.pal, flat_rgb)
        idx_px[alpha == 0] = 0
        pix = idx_px.reshape(h, w)
        nt, nx, ny = self.packer.place(w, h)
        self.packer.blit(nt, nx, ny, pix)
        nuv = []
        for k, c in enumerate(uv):
            if k == 3 and uv[3] == (0, 0, 0, 0):
                nuv.append(c)
            else:
                nuv.append((c[0], c[1] - x0 + nx, c[2], c[3] - y0 + ny))
        self.L.objtex.append([attr, nt, nuv])
        self.tex_layers.append(0xFFFF)
        new_i = len(self.L.objtex) - 1
        self._classic_ot_cache[key] = new_i
        return new_i

    def _import_classic_mesh(
        self, S: Level, off: int, flat: bool, shift_xyz: tuple[int, int, int] = (0, 0, 0)
    ) -> int:
        mdS = S.meshdata[1]
        cm = parse_classic_mesh(mdS, off)
        parts = cm['parts']
        spal = S.palette16_rgb() if S.ver != TR1 else S.palette_rgb()

        def remap_col(c_word: int) -> int:
            ci = (c_word >> 8) & 0xFF if (S.ver != TR1 and (c_word >> 8) != 0) else (c_word & 0xFF)
            return int(_nearest_pal_indices(self.pal, spal[ci:ci + 1])[0])

        if flat:
            faces: dict[str, list[bytearray]] = {}
            for key, (o_p, n, size) in parts.items():
                faces[key] = [bytearray(mdS[o_p + k * size:o_p + (k + 1) * size]) for k in range(n)]
            for key in ('cr', 'ct'):
                for f in faces[key]:
                    c = struct.unpack_from('<H', f, len(f) - 2)[0]
                    struct.pack_into('<H', f, len(f) - 2, remap_col(c))
            for src_k, dst_k in (('tr', 'cr'), ('tt', 'ct')):
                for f in faces[src_k]:
                    ot_i = struct.unpack_from('<H', f, len(f) - 2)[0]
                    struct.pack_into('<H', f, len(f) - 2, self._src_ot_flat_col(S, ot_i))
                    faces[dst_k].append(f)
                faces[src_k] = []
            m = bytearray(mdS[off:parts['tr'][0] - 2])
            for key in ('tr', 'tt', 'cr', 'ct'):
                m += struct.pack('<h', len(faces[key])) + b''.join(faces[key])
        else:
            m = bytearray(mdS[off:cm['end']])
            for key in ('tr', 'tt'):
                o_p, n, size = parts[key]
                for k in range(n):
                    p = o_p - off + k * size + size - 2
                    ot_i = struct.unpack_from('<H', m, p)[0]
                    struct.pack_into('<H', m, p, self._import_src_ot(S, ot_i))
            for key in ('cr', 'ct'):
                o_p, n, size = parts[key]
                for k in range(n):
                    p = o_p - off + k * size + size - 2
                    c = struct.unpack_from('<H', m, p)[0]
                    struct.pack_into('<H', m, p, remap_col(c))

        # Apply optional pivot re-centering to classic mesh center + vertices
        sx_sh, sy_sh, sz_sh = shift_xyz
        if sx_sh or sy_sh or sz_sh:
            cx, cy, cz = struct.unpack_from('<hhh', m, 0)
            struct.pack_into('<hhh', m, 0,
                             int(np.clip(cx + sx_sh, -32767, 32767)),
                             int(np.clip(cy + sy_sh, -32767, 32767)),
                             int(np.clip(cz + sz_sh, -32767, 32767)))
            nv = struct.unpack_from('<h', m, 10)[0]
            for vi in range(nv):
                vo = 12 + vi * 6
                vx, vy, vz = struct.unpack_from('<hhh', m, vo)
                struct.pack_into('<hhh', m, vo,
                                 int(np.clip(vx + sx_sh, -32767, 32767)),
                                 int(np.clip(vy + sy_sh, -32767, 32767)),
                                 int(np.clip(vz + sz_sh, -32767, 32767)))

        while len(self.md) % 4:
            self.md.extend(b'\x00\x00')
        self.mptr.append(len(self.md))
        self.md.extend(m)
        return len(self.mptr) - 1

    def _nearest_gym_ot(self, rgb: np.ndarray) -> int:
        """Find nearest existing GYM classic objtex by mean color (0 new objtex cost for kits!)."""
        if self._gym_ot_colors is None:
            tiles = [np.frombuffer(t, np.uint8).reshape(256, 256) for t in self.L.tiles8]
            cols = np.zeros((len(self.L.objtex), 3), dtype=np.float32)
            for i, (_attr, tile_w, uv) in enumerate(self.L.objtex):
                ti = tile_w & 0x7FFF
                if ti >= len(tiles):
                    continue
                xs = [c[1] for c in uv[:3]]
                ys = [c[3] for c in uv[:3]]
                patch = tiles[ti][min(ys):max(ys) + 1, min(xs):max(xs) + 1]
                op = patch[patch != 0]
                if len(op):
                    cols[i] = self.pal[op].mean(0)
            self._gym_ot_colors = cols
        d = ((self._gym_ot_colors - rgb.astype(np.float32)[None, :]) ** 2).sum(1)
        return int(d.argmin())

    # ------------------------------------------------------------------
    # TRG geometry placement helper (shared by static HD & building kits)
    # ------------------------------------------------------------------

    def _dds_alpha_info(self, game: int, src_dds_id: int) -> tuple[tuple[int, int], bool, np.ndarray | None]:
        """Return ((w, h), is_true_cutout, alpha_64x64) for a source DDS texture.

        Distinguishes real alpha-cutout textures (foliage, fronds, grates: >=12% opaque & >=8% transparent)
        from TR3 opaque facade gloss/mask textures (uniformly low alpha with almost no opaque pixels).
        """
        key = (game, int(src_dds_id))
        if key in self._dds_alpha_cache:
            return self._dds_alpha_cache[key]
        p = self._game_tex_dir(game) / f'{src_dds_id}.DDS'
        if not p.is_file():
            res = ((512, 512), False, None)
            self._dds_alpha_cache[key] = res
            return res
        try:
            with Image.open(p) as im:
                sz = im.size
                rgba = im.convert('RGBA')
                a = np.asarray(rgba.split()[3], dtype=np.uint8)
                pct_opaque = float((a >= 200).mean())
                pct_trans = float((a < 32).mean())
                is_cutout = (pct_opaque >= 0.12) and (pct_trans >= 0.08)
                a_small = np.asarray(rgba.split()[3].resize((64, 64), Image.NEAREST), dtype=np.uint8) if is_cutout else None
                res = (sz, is_cutout, a_small)
        except Exception:
            res = ((512, 512), False, None)
        self._dds_alpha_cache[key] = res
        return res

    def _relight_outdoor_verts(self, v: np.ndarray, room_idx: int, relight: bool | str, brightness: float) -> None:
        """Lift abnormally dark night/cave vertex lighting to match sunny outdoor Westborough rooms."""
        rm = self.L.rooms[room_idx]
        is_outdoor = bool(rm.flags & 0x100) and rm.ambient < 6000
        do_relight = is_outdoor if relight == 'auto' else bool(relight)
        if do_relight and len(v) > 0:
            c = v['c'][:, :3].astype(np.float32)
            l = v['l'][:, :3].astype(np.float32)
            c_lum = float(c.mean())
            l_lum = float(l.mean())
            if c_lum < 58.0:
                target_c = 82.0
                gain = min(2.5, 0.55 * target_c / max(c_lum, 8.0))
                floor = max(0.0, target_c - c_lum * gain)
                tint = np.array([1.02, 1.00, 0.90], dtype=np.float32)
                c = np.clip((c * gain + floor) * tint[None, :], 0.0, 240.0)
            if l_lum < 50.0:
                target_l = 76.0
                gain = min(2.5, 0.55 * target_l / max(l_lum, 8.0))
                floor = max(0.0, target_l - l_lum * gain)
                tint = np.array([1.00, 0.99, 0.95], dtype=np.float32)
                l = np.clip((l * gain + floor) * tint[None, :], 0.0, 240.0)
            v['c'][:, :3] = np.rint(c).astype(np.uint8)
            v['l'][:, :3] = np.rint(l).astype(np.uint8)
        if brightness != 1.0:
            v['c'][:, :3] = np.clip(v['c'][:, :3].astype(np.float32) * brightness, 0, 255).astype(np.uint8)
            v['l'][:, :3] = np.clip(v['l'][:, :3].astype(np.float32) * brightness, 0, 255).astype(np.uint8)

    def _append_trg_parts(
        self,
        room_idx: int,
        game: int,
        parts: list[dict[str, Any]],
        x: float,
        y: float,
        z: float,
        yaw_deg: float = 0.0,
        scale: float = 1.0,
        brightness: float = 1.0,
        relight: bool | str = 'auto',
        double_sided: bool = False,
    ) -> tuple[int, np.ndarray]:
        """Transform local TRG parts to target room space, sanitize shaders/cutout/lighting, and queue merge.

        Returns `(added_tris, world_pts_Nx3)` so callers can record exact world base_y & footprint.
        """
        rm = self.L.rooms[room_idx]
        ang = math.radians(yaw_deg)
        ca, sa = math.cos(ang), math.sin(ang)
        ox, oz = x - rm.x, z - rm.z
        added_tris = 0
        world_pts_list: list[np.ndarray] = []
        bucket = self._trg_room_additions.setdefault(room_idx, [])

        for part in parts:
            V_in = part['verts']
            I_in = part['indices']
            local_dds = part['dds_ids']
            if len(I_in) < 3 or len(V_in) == 0:
                continue
            v = V_in.copy()
            p = v['p'][:, :3].astype(np.float64) * scale
            px = p[:, 0] * ca + p[:, 2] * sa + ox
            pz = -p[:, 0] * sa + p[:, 2] * ca + oz
            py = p[:, 1] + y
            if np.abs(px).max() >= 32767 or np.abs(pz).max() >= 32767 or np.abs(py).max() >= 32767:
                raise ValueError(f'TRG vertex out of int16 range in room {room_idx}')
            v['p'][:, 0] = np.rint(px).astype(np.int16)
            v['p'][:, 1] = np.rint(py).astype(np.int16)
            v['p'][:, 2] = np.rint(pz).astype(np.int16)
            wpts = np.stack([
                v['p'][:, 0].astype(np.float32) + rm.x,
                v['p'][:, 1].astype(np.float32),
                v['p'][:, 2].astype(np.float32) + rm.z,
            ], axis=1)
            world_pts_list.append(wpts)

            n = v['n'][:, :3].astype(np.float64) - 127.0
            nx = n[:, 0] * ca + n[:, 2] * sa
            nz = -n[:, 0] * sa + n[:, 2] * ca
            v['n'][:, 0] = np.clip(np.rint(nx + 127.0), 0, 254).astype(np.uint16)
            v['n'][:, 2] = np.clip(np.rint(nz + 127.0), 0, 254).astype(np.uint16)

            self._relight_outdoor_verts(v, room_idx, relight=relight, brightness=brightness)

            # Verify every referenced TRG DDS is 512x512 (TR1R silently draws non-512x512 TRG layers black!)
            # and build 1-based local_dds -> GYM TRG 1-based layer mapping.
            lay_map = np.zeros(len(local_dds) + 1, dtype=np.uint16)
            cutout_local_layers: dict[int, np.ndarray] = {}
            for idx_1, src_did in enumerate(local_dds, start=1):
                sz, is_cut, a_small = self._dds_alpha_info(game, src_did)
                if sz != (512, 512):
                    self.log.append(f'WARN: TR{game} TEX/{src_did}.DDS size={sz} != (512,512); falling back to safe layer')
                    gym_did = self.trg_ids[0]
                else:
                    gym_did = self._alloc_hd_tex(game, src_did)
                    if is_cut and a_small is not None:
                        cutout_local_layers[idx_1] = a_small
                lay_map[idx_1] = self._trg_layer_for_dds(gym_did)

            old_lay = v['n'][:, 3].copy()
            valid_lay = old_lay < len(lay_map)
            v['n'][:, 3] = np.where(valid_lay, lay_map[np.minimum(old_lay, len(lay_map) - 1)], 0)

            # Sanitize TRG record type & layer-valued shader params for TR1 Remastered compatibility
            rtype = int(part['rtype'])
            pass_idx = int(part.get('pass', 0))
            params = list(float(val) for val in part['params'])
            param_dds = part.get('param_dds') or {}

            if rtype in (7, 8):
                # Native wind-swaying alpha-cutout foliage (always alpha-tested in pass 0 on TR1R)
                pass_idx = 0
            elif rtype == 6:
                pass_idx = 0
            elif rtype == 3:
                if 0 in param_dds:
                    sz_p, _, _ = self._dds_alpha_info(game, param_dds[0])
                    if sz_p == (512, 512):
                        params[0] = float(self._trg_layer_for_dds(self._alloc_hd_tex(game, param_dds[0])))
                    else:
                        rtype, params = 0, [0.0, 0.0, 0.0, 0.0]
                else:
                    rtype, params = 0, [0.0, 0.0, 0.0, 0.0]
            elif rtype in (1, 2) and pass_idx == 2:
                pass  # native alpha/additive blend glass/glow/water
            elif rtype != 0:
                # Downgrade TR2/TR3-only (16, 20, 21) or unmapped multi-layer shaders safely to rtype=0
                rtype = 0
                params = [0.0, 0.0, 0.0, 0.0]
                if pass_idx not in (0, 1, 2):
                    pass_idx = 0

            def _emit_part(v_cur: np.ndarray, idx_cur: np.ndarray, rt_cur: int, ps_cur: int, pr_cur: tuple[float, ...], subset=None) -> int:
                nonlocal bucket
                trace = None
                if getattr(self, 'record_sources', False):
                    lighting = (bool(rm.flags & 0x100) and rm.ambient < 6000) if relight == 'auto' else bool(relight)
                    trace = (game, part['origin'], part.get('shift', (0, 0, 0)),
                             (ox, y, oz, ca, sa, scale, brightness), lighting, v_cur is not v, subset)
                bucket.append({
                    'rtype': rt_cur,
                    'pass': ps_cur,
                    'params': pr_cur,
                    'trace': trace,
                    'verts': v_cur,
                    'indices': idx_cur,
                })
                cnt = len(idx_cur) // 3
                if double_sided and rt_cur in (0, 6, 7, 8) and ps_cur in (0, 1) and len(idx_cur) >= 3:
                    v_back = v_cur.copy()
                    v_back['n'][:, :3] = (254 - np.minimum(v_back['n'][:, :3], 254)).astype(np.uint16)
                    t_back = idx_cur[:(len(idx_cur) // 3) * 3].reshape(-1, 3)[:, [0, 2, 1]].ravel().astype(np.uint32)
                    bucket.append({
                        'rtype': rt_cur,
                        'pass': ps_cur,
                        'params': pr_cur,
                        'trace': trace, 'reverse': True,
                        'verts': v_back,
                        'indices': t_back,
                    })
                    cnt += len(t_back) // 3
                return cnt

            idx_arr = I_in.astype(np.uint32)
            # If rtype==0, pass==0 contains triangles sampling true alpha-cutout regions (leaves/fronds/grates),
            # split those cutout triangles to static alpha-tested rtype=7 (0.5, 0, 0, 0) so they never draw black!
            if rtype == 0 and pass_idx == 0 and cutout_local_layers:
                tris = idx_arr[:(len(idx_arr) // 3) * 3].reshape(-1, 3)
                tri_lay = old_lay[tris[:, 0]]
                is_cut_tri = np.zeros(len(tris), dtype=bool)
                u_v = v['l'][:, 3].astype(np.float32) / 255.0
                v_v = v['c'][:, 3].astype(np.float32) / 255.0
                for loc_l, a_small in cutout_local_layers.items():
                    m = (tri_lay == loc_l)
                    if not np.any(m):
                        continue
                    sub_t = tris[m]
                    tu = u_v[sub_t]
                    tv = v_v[sub_t]
                    iu = np.clip((tu * 63.0).astype(np.int32), 0, 63)
                    iv = np.clip((tv * 63.0).astype(np.int32), 0, 63)
                    cu = np.clip((tu.mean(1) * 63.0).astype(np.int32), 0, 63)
                    cv = np.clip((tv.mean(1) * 63.0).astype(np.int32), 0, 63)
                    a_min = np.minimum(a_small[iv, iu].min(1), a_small[cv, cu])
                    sub_cut = a_min < 96
                    if np.any(sub_cut):
                        m_idx = np.where(m)[0]
                        is_cut_tri[m_idx[sub_cut]] = True
                if np.any(is_cut_tri):
                    op_tris = tris[~is_cut_tri]
                    cu_tris = tris[is_cut_tri]
                    if len(op_tris):
                        added_tris += _emit_part(v, op_tris.ravel().astype(np.uint32), 0, 0, (0.0, 0.0, 0.0, 0.0), ~is_cut_tri)
                    if len(cu_tris):
                        v_cut = v.copy()
                        v_cut['p'][:, 3] = 0
                        added_tris += _emit_part(v_cut, cu_tris.ravel().astype(np.uint32), 7, 0, (0.5, 0.0, 0.0, 0.0), is_cut_tri)
                    continue

            added_tris += _emit_part(v, idx_arr, rtype, pass_idx, tuple(params))

        world_pts = np.concatenate(world_pts_list, axis=0) if world_pts_list else np.zeros((0, 3), dtype=np.float32)
        return added_tris, world_pts

    def _shift_parts_local(
        self,
        parts: list[dict[str, Any]],
        shift_x: int,
        shift_y: int,
        shift_z: int,
    ) -> list[dict[str, Any]]:
        if not (shift_x or shift_y or shift_z):
            return parts
        shifted = []
        for p in parts:
            v = p['verts'].copy()
            v['p'][:, 0] = np.clip(v['p'][:, 0].astype(np.int32) + shift_x, -32767, 32767).astype(np.int16)
            v['p'][:, 1] = np.clip(v['p'][:, 1].astype(np.int32) + shift_y, -32767, 32767).astype(np.int16)
            v['p'][:, 2] = np.clip(v['p'][:, 2].astype(np.int32) + shift_z, -32767, 32767).astype(np.int16)
            shifted.append(dict(p, verts=v, shift=(shift_x, shift_y, shift_z)))
        return shifted

    @staticmethod
    def _parts_hd_bottom_y(parts: list[dict[str, Any]]) -> int:
        ys = [int(p['verts']['p'][:, 1].max()) for p in parts if len(p['verts']) > 0 and len(p['indices']) >= 3]
        return max(ys) if ys else 0

    @staticmethod
    def _preview_world_pts(
        parts: list[dict[str, Any]],
        x: float,
        y: float,
        z: float,
        yaw_deg: float,
        scale: float,
    ) -> np.ndarray:
        ang = math.radians(yaw_deg)
        ca, sa = math.cos(ang), math.sin(ang)
        chunks = []
        for p in parts:
            if len(p['verts']) == 0 or len(p['indices']) < 3:
                continue
            pts = p['verts']['p'][:, :3].astype(np.float64) * scale
            wx = pts[:, 0] * ca + pts[:, 2] * sa + x
            wz = -pts[:, 0] * sa + pts[:, 2] * ca + z
            wy = pts[:, 1] + y
            chunks.append(np.stack([wx, wy, wz], axis=1).astype(np.float32))
        return np.concatenate(chunks, axis=0) if chunks else np.zeros((0, 3), dtype=np.float32)

    # ------------------------------------------------------------------
    # Public placement APIs
    # ------------------------------------------------------------------

    def place(
        self,
        asset_id: str,
        x: float,
        y: float,
        z: float,
        yaw: float = 0.0,
        room: int | None = None,
        *,
        scale: float = 1.0,
        flat: bool | str = 'auto',
        slot: int | None = None,
        idle_anim: int | None = None,
        npc_id: str | None = None,
        npc_name: str | None = None,
        solid: bool | None = None,
        hd_only: bool = False,
        replace_item: int | None = None,
        brightness: float = 1.0,
        relight: bool | str = 'auto',
        center_pivot: bool = True,
        align_hd_bottom: bool = True,
        snap_to_ground: bool = False,
        double_sided: bool = False,
        is_support: bool = False,
        on_support: bool = False,
        y_offset: float = 0.0,
    ) -> dict[str, Any]:
        """Place a catalog asset (moveable/NPC, static mesh, or kit) into GYM.

        When `hd_only=True` on a static or kit, merges HD geometry directly into the room TRG
        consuming ZERO classic static slots, ZERO objtex, ZERO tiles8, and ZERO room vertices.
        """
        a = self.resolve_asset(asset_id)
        atype = a['asset_type']
        if atype == 'kit':
            return self.place_kit(
                asset_id, x, y, z, yaw=yaw, room=room, scale=scale,
                classic_mesh=(not hd_only), brightness=brightness, relight=relight,
                align_hd_bottom=align_hd_bottom, snap_to_ground=snap_to_ground,
                double_sided=double_sided, is_support=is_support, on_support=on_support,
            )
        if room is None:
            room = self.find_room(x, y, z)
        if not (0 <= room < len(self.L.rooms)):
            raise ValueError(f'Room {room} out of range (0..{len(self.L.rooms) - 1})')

        if atype == 'moveable':
            return self._place_moveable(
                a, x, y, z, yaw, room, flat=flat, slot=slot,
                idle_anim=idle_anim, npc_id=npc_id, npc_name=npc_name,
                replace_item=replace_item, snap_to_ground=snap_to_ground,
                on_support=on_support,
            )
        if atype == 'static':
            return self._place_static(
                a, x, y, z, yaw, room, scale=scale, flat=flat, slot=slot,
                solid=solid, hd_only=hd_only, brightness=brightness,
                relight=relight, center_pivot=center_pivot,
                align_hd_bottom=align_hd_bottom, snap_to_ground=snap_to_ground,
                double_sided=double_sided, is_support=is_support, on_support=on_support,
            )
        raise ValueError(f"Asset type '{atype}' ({asset_id}) cannot be directly placed as 3D geometry")

    def _place_moveable(
        self,
        a: dict[str, Any],
        x: float,
        y: float,
        z: float,
        yaw: float,
        room: int,
        *,
        flat: bool | str,
        slot: int | None,
        idle_anim: int | None,
        npc_id: str | None,
        npc_name: str | None,
        replace_item: int | None,
        snap_to_ground: bool = False,
        on_support: bool = False,
    ) -> dict[str, Any]:
        h = a['hash']
        game = int(a['game'])
        stem = a['source_level']
        src_oid = int(a['object_id'])

        if snap_to_ground:
            gy = self.ground.ground_y_at(room, x, z, y_hint=y, hd_only=False, allow_supports=on_support)
            if gy is not None:
                y = gy

        # Validate target room sector before modifying level data
        xi, yi, zi = int(round(x)), int(round(y)), int(round(z))
        rm = self.L.rooms[room]
        ix = (xi - rm.x) >> 10
        iz = (zi - rm.z) >> 10
        if not (0 <= ix < rm.nx and 0 <= iz < rm.nz):
            raise ValueError(
                f'Moveable {a["id"]} at ({xi},{yi},{zi}) gives sector ({ix},{iz}) '
                f'outside room {room} grid {rm.nx}x{rm.nz} (origin ({rm.x},{rm.z}))'
            )
        sec = rm.sectors[ix * rm.nz + iz]
        if sec[3] == -127 or sec[5] == -127:
            raise ValueError(
                f'Moveable {a["id"]} at ({xi},{yi},{zi}) in room {room} sector ({ix},{iz}) '
                f'sits on a solid wall sector (floor={sec[3]}, ceil={sec[5]})'
            )

        if h in self._imported_moveables and slot is None:
            tr1_slot, default_idle = self._imported_moveables[h]
        else:
            S = self._src_level(game, stem)
            SP = self._src_pdp(game, stem)
            SA = AnimSet(S)
            SPA = AnimSet(SP)
            mov = SA.moveable_by_id(src_oid)
            if mov is None:
                raise ValueError(f'Source moveable {src_oid} missing in TR{game} {stem}')
            # Prefer native TR1 slot if game == 1 and unoccupied; else allocate safe free slot
            pref = slot
            if pref is None and game == 1 and src_oid in SAFE_FREE_MOVEABLE_SLOTS:
                used = {m[0] for m in self.phd_anim.movs}
                if src_oid not in used:
                    pref = src_oid
            tr1_slot = self._alloc_free_moveable_slot(pref)

            use_flat = (len(self.L.objtex) > MAX_OBJTEX - 280) if flat == 'auto' else bool(flat)
            mptrs = struct.unpack(f'<{S.meshptrs[0]}I', S.meshptrs[1])
            first_mesh = None
            for k in range(mov[1]):
                mi = self._import_classic_mesh(S, mptrs[mov[2] + k], flat=use_flat)
                if first_mesh is None:
                    first_mesh = mi
            assert first_mesh is not None

            is_tr23 = (game != 1)
            _append_anim_object(self.phd_anim, SA, src_oid, first_mesh, tr1_slot, is_tr23)
            _append_anim_object(self.pdp_anim, SPA, src_oid, first_mesh, tr1_slot, is_tr23)

            # HD .TRM + texture ID remapping + GYM.MAP line
            trm_name = a.get('trm_name')
            if trm_name:
                trm_src = self._game_item_dir(game) / f'{trm_name}.TRM'
                if trm_src.is_file():
                    tm = read_trm(trm_src)
                    tex_map = {tid: self._alloc_hd_tex(game, tid) for tid in tm.tex_ids}
                    remapped_bytes = remap_trm_textures(tm.raw_bytes, tex_map)
                    dst_trm_name = f'ACAT_TR{game}_{trm_name}'.upper()
                    # Avoid collision with existing TR1 ITEM/*.TRM names by prefixing ACAT_
                    if game == 1 and (self.item_dir_1 / f'{trm_name}.TRM').is_file():
                        dst_trm_name = trm_name.upper()
                    else:
                        self._staged_trms[f'{dst_trm_name}.TRM'] = remapped_bytes
                    slot_key = TR1_SLOT_NAMES.get(tr1_slot)
                    if slot_key:
                        self.map_dict[slot_key] = dst_trm_name

            new_pdp_mov = self.pdp_anim.moveable_by_id(tr1_slot)
            default_idle = _select_idle_anim_rel(self.pdp_anim, new_pdp_mov) if new_pdp_mov else 0
            self._imported_moveables[h] = (tr1_slot, default_idle)
            self.log.append(
                f"import moveable {a['id']} -> TR1 slot {tr1_slot} ({TR1_SLOT_NAMES.get(tr1_slot, '?')}), "
                f"bones={mov[1]}, anims={SA.anim_count(mov)}, idle_rel={default_idle}, flat={use_flat}"
            )

        # Signed 16-bit TR yaw angle (0 = +Z, 0x4000 = +X, -0x8000 = -Z)
        a_u16 = int(round(yaw / 360.0 * 65536.0)) & 0xFFFF
        a_i16 = a_u16 - 65536 if a_u16 >= 32768 else a_u16
        item_rec = [tr1_slot, room, int(round(x)), int(round(y)), int(round(z)), a_i16, -1, 0]
        if replace_item is not None:
            self.L.items[replace_item] = item_rec
            item_idx = replace_item
        else:
            self.L.items.append(item_rec)
            item_idx = len(self.L.items) - 1

        chosen_idle = default_idle if idle_anim is None else int(idle_anim)
        if npc_id:
            self._quest_npcs.append({
                'id': npc_id,
                'name': npc_name or a['name_en'],
                'object': tr1_slot,
                'near': (round(x / 1024.0, 2), round(z / 1024.0, 2)),
                'angle': round(yaw % 360.0, 1),
                'idle': chosen_idle,
                'item_index': item_idx,
            })

        rec = {
            'asset_id': a['id'],
            'asset_type': 'moveable',
            'hd_only': False,
            'tr1_slot': tr1_slot,
            'item_index': item_idx,
            'room': room,
            'pos': [int(round(x)), int(round(y)), int(round(z))],
            'base_y': float(int(round(y))),
            'base_footprint': [round(x, 1), round(z, 1), round(x - 128.0, 1), round(x + 128.0, 1), round(z - 128.0, 1), round(z + 128.0, 1)],
            'yaw_deg': yaw,
            'idle_anim_rel': chosen_idle,
        }
        if on_support:
            rec['on_support'] = True
        self._placements.append(rec)
        return rec

    def _place_static(
        self,
        a: dict[str, Any],
        x: float,
        y: float,
        z: float,
        yaw: float,
        room: int,
        *,
        scale: float,
        flat: bool | str,
        slot: int | None,
        solid: bool | None,
        hd_only: bool = False,
        brightness: float = 1.0,
        relight: bool | str = 'auto',
        center_pivot: bool = True,
        align_hd_bottom: bool = True,
        snap_to_ground: bool = False,
        double_sided: bool = False,
        is_support: bool = False,
        on_support: bool = False,
        y_offset: float = 0.0,
    ) -> dict[str, Any]:
        h = a['hash']
        game = int(a['game'])
        stem = a['source_level']
        src_sid = int(a['object_id'])
        S = self._src_level(game, stem)
        sm_map = {s[0]: s for s in S.staticmeshes}
        if src_sid not in sm_map:
            raise ValueError(f'Static {src_sid} missing in TR{game} {stem}')
        sm_orig = sm_map[src_sid]

        # Extract HD geometry first so pivot centering & exact HD bottom alignment are known BEFORE placement
        ck = (game, stem.upper(), src_sid)
        if ck not in self._static_hd_cache:
            T_src, cache_src = self._src_trg(game, stem)
            self._static_hd_cache[ck] = extract_static_hd(S, T_src, src_sid, trg_cache=cache_src)
        hd_data = self._static_hd_cache[ck]

        # Auto-recenter statics authored far from their local origin (e.g. TR3 SHORE/CRASH palm trees at x=+8020)
        shift_x = shift_y = shift_z = 0
        if center_pivot:
            cx_vis = 0.5 * (sm_orig[2] + sm_orig[3])
            cz_vis = 0.5 * (sm_orig[6] + sm_orig[7])
            if abs(cx_vis) > 256.0:
                shift_x = -int(round(cx_vis))
            if abs(cz_vis) > 256.0:
                shift_z = -int(round(cz_vis))
            bot_vis = max(sm_orig[4], sm_orig[5])
            if abs(bot_vis) > 64.0:
                shift_y = -int(round(bot_vis))

        parts: list[dict[str, Any]] = []
        hd_shift_y = shift_y
        if hd_data and hd_data['parts']:
            if align_hd_bottom:
                hd_shift_y = -self._parts_hd_bottom_y(hd_data['parts'])
            parts = self._shift_parts_local(hd_data['parts'], shift_x, hd_shift_y, shift_z)

        if snap_to_ground:
            if parts:
                wpts_tmp = self._preview_world_pts(parts, x, 0.0, z, yaw, scale)
                _by, cx_fp, cz_fp, x0_fp, x1_fp, z0_fp, z1_fp = compute_hd_base_footprint(wpts_tmp)
                y, _fp = self.ground.snap_y(
                    room, cx_fp, cz_fp, x0_fp, x1_fp, z0_fp, z1_fp,
                    y_hint=y, hd_only=hd_only, allow_supports=on_support,
                )
            else:
                gy = self.ground.ground_y_at(room, x, z, y_hint=y, hd_only=hd_only, allow_supports=on_support)
                if gy is not None:
                    y = gy

        tr1_sid: int | None = None
        if not hd_only:
            if h in self._imported_statics and slot is None:
                tr1_sid = self._imported_statics[h]
            else:
                sm = list(sm_orig)
                tr1_sid = slot if slot is not None else self._alloc_free_static_slot()
                use_flat = (len(self.L.objtex) > MAX_OBJTEX - 280) if flat == 'auto' else bool(flat)
                mptrs = struct.unpack(f'<{S.meshptrs[0]}I', S.meshptrs[1])
                mi = self._import_classic_mesh(S, mptrs[sm[1]], flat=use_flat, shift_xyz=(shift_x, hd_shift_y, shift_z))
                sm[0] = tr1_sid
                sm[1] = mi
                # Shift visibility & collision boxes by the same pivot correction
                for base_k in (2, 8):
                    if any(sm[base_k:base_k + 6]):
                        sm[base_k + 0] = int(np.clip(round((sm[base_k + 0] + shift_x) * scale), -32767, 32767))
                        sm[base_k + 1] = int(np.clip(round((sm[base_k + 1] + shift_x) * scale), -32767, 32767))
                        sm[base_k + 2] = int(np.clip(round((sm[base_k + 2] + hd_shift_y) * scale), -32767, 32767))
                        sm[base_k + 3] = int(np.clip(round((sm[base_k + 3] + hd_shift_y) * scale), -32767, 32767))
                        sm[base_k + 4] = int(np.clip(round((sm[base_k + 4] + shift_z) * scale), -32767, 32767))
                        sm[base_k + 5] = int(np.clip(round((sm[base_k + 5] + shift_z) * scale), -32767, 32767))
                if solid is False:
                    sm[8:14] = [0, 0, 0, 0, 0, 0]
                elif solid is True and not any(sm[8:14]):
                    vx0, vx1, vy0, vy1, vz0, vz1 = sm[2:8]
                    hx = max(96, min(320, abs(vx1 - vx0) // 4))
                    hz = max(96, min(320, abs(vz1 - vz0) // 4))
                    cx_c = (vx0 + vx1) // 2
                    cz_c = (vz0 + vz1) // 2
                    sm[8:14] = [cx_c - hx, cx_c + hx, vy0, vy1, cz_c - hz, cz_c + hz]
                self.L.staticmeshes.append(tuple(sm))
                self._imported_statics[h] = tr1_sid
                self.log.append(
                    f"import static {a['id']} -> TR1 static slot {tr1_sid}, flat={use_flat}, solid={any(sm[8:14])}"
                    + (f', recentered=({shift_x},{hd_shift_y},{shift_z})' if (shift_x or hd_shift_y or shift_z) else '')
                )

            rot_u16 = int(round(yaw / 360.0 * 65536.0)) & 0xFFFF
            self.L.rooms[room].statics.append((int(round(x)), int(round(y)), int(round(z)), rot_u16, 4096, tr1_sid))

        hd_tris = 0
        wpts = np.zeros((0, 3), dtype=np.float32)
        if parts:
            hd_tris, wpts = self._append_trg_parts(
                room, game, parts, x, y, z, yaw_deg=yaw, scale=scale,
                brightness=brightness, relight=relight, double_sided=double_sided,
            )

        if len(wpts) > 0:
            base_y, cx_fp, cz_fp, x0_fp, x1_fp, z0_fp, z1_fp = compute_hd_base_footprint(wpts)
            world_bbox = [
                round(float(wpts[:, 0].min()), 1), round(float(wpts[:, 0].max()), 1),
                round(float(wpts[:, 1].min()), 1), round(float(wpts[:, 1].max()), 1),
                round(float(wpts[:, 2].min()), 1), round(float(wpts[:, 2].max()), 1),
            ]
        else:
            base_y = float(int(round(y)))
            cx_fp, cz_fp = x, z
            x0_fp, x1_fp, z0_fp, z1_fp = x - 128.0, x + 128.0, z - 128.0, z + 128.0
            world_bbox = [x0_fp, x1_fp, base_y - 256.0, base_y, z0_fp, z1_fp]

        rec = {
            'asset_id': a['id'],
            'asset_type': 'static',
            'tr1_static_slot': tr1_sid,
            'hd_only': hd_only,
            'room': room,
            'pos': [int(round(x)), int(round(y)), int(round(z))],
            'base_y': round(base_y, 1),
            'base_footprint': [round(cx_fp, 1), round(cz_fp, 1), round(x0_fp, 1), round(x1_fp, 1), round(z0_fp, 1), round(z1_fp, 1)],
            'world_bbox': world_bbox,
            'yaw_deg': yaw,
            'scale': scale,
            'hd_tris': hd_tris,
            'pivot_shift': [shift_x, hd_shift_y, shift_z],
        }
        if is_support:
            rec['is_support'] = True
            rec['support_top_y'] = world_bbox[2]
            rec['support_xz'] = [world_bbox[0], world_bbox[1], world_bbox[4], world_bbox[5]]
            self.ground.add_support_surface(room, world_bbox[0], world_bbox[1], world_bbox[4], world_bbox[5], world_bbox[2])
        if on_support:
            rec['on_support'] = True
        self._placements.append(rec)
        return rec

    def place_kit(
        self,
        kit_id: str,
        x: float,
        y: float,
        z: float,
        yaw: float = 0.0,
        room: int | None = None,
        *,
        scale: float = 1.0,
        classic_mesh: bool = True,
        hd_mesh: bool = True,
        brightness: float = 1.0,
        relight: bool | str = 'auto',
        from_recipe_only: bool = False,
        center_hd: bool = False,
        align_hd_bottom: bool = True,
        snap_to_ground: bool = False,
        double_sided: bool = False,
        is_support: bool = False,
        on_support: bool = False,
        y_offset: float = 0.0,
    ) -> dict[str, Any]:
        """Place a building or terrain kit (classic room faces + HD TRG geometry) into GYM.

        If `from_recipe_only=True` (or the private .npz file is absent, as on a player's PC),
        re-extracts the exact kit live from `source_recipe` using the installed game files!
        """
        a = self.resolve_asset(kit_id)
        if a['asset_type'] != 'kit':
            raise ValueError(f'{kit_id} is not a kit (type={a["asset_type"]})')
        if room is None:
            room = self.find_room(x, y, z)
        rm = self.L.rooms[room]
        game = int(a['game'])
        recipe = a['source_recipe']

        crop = tuple(recipe['crop_sectors']) if recipe.get('crop_sectors') else None
        yclip = tuple(recipe['y_clip']) if recipe.get('y_clip') else None
        kcache = (game, recipe['level'].upper(), int(recipe['room_index']), crop, yclip)
        npz_rel = a.get('kit_npz')
        npz_path = (self.catalog_dir / npz_rel) if npz_rel else None

        if kcache in self._kit_geom_cache:
            geom = self._kit_geom_cache[kcache]
            S = self._src_level(game, recipe['level']) if classic_mesh else None
        elif not from_recipe_only and npz_path is not None and npz_path.is_file():
            geom = load_kit_npz(npz_path)
            self._kit_geom_cache[kcache] = geom
            S = self._src_level(game, recipe['level']) if classic_mesh else None
        else:
            S = self._src_level(game, recipe['level'])
            T_src, cache_src = self._src_trg(game, recipe['level'])
            geom = extract_kit_from_room(S, T_src, int(recipe['room_index']), crop, yclip, trg_cache=cache_src)
            self._kit_geom_cache[kcache] = geom
        if geom is None:
            raise RuntimeError(f'Failed to extract kit {kit_id} from recipe {recipe}')

        hd_parts = geom['hd_parts']
        y_shift_local = -self._parts_hd_bottom_y(hd_parts) if (align_hd_bottom and hd_parts) else 0
        # Existing recipes keep their authored origin. Library kits rotate
        # around the preview centre (a cropped room may start many blocks away).
        dx = dz = 0
        if center_hd and hd_parts:
            if classic_mesh:
                raise ValueError('A centred HD kit cannot have an unshifted classic mesh')
            points = np.concatenate([p['verts']['p'][:, :3][p['indices']] for p in hd_parts]).astype(np.int32)
            dx, dz = (int(v) for v in -((points.min(axis=0) + points.max(axis=0)) // 2)[[0, 2]])
        if dx or dz or y_shift_local:
            hd_parts = self._shift_parts_local(hd_parts, dx, y_shift_local, dz)

        if snap_to_ground and hd_parts:
            wpts_tmp = self._preview_world_pts(hd_parts, x, 0.0, z, yaw, scale)
            _by, cx_fp, cz_fp, x0_fp, x1_fp, z0_fp, z1_fp = compute_hd_base_footprint(wpts_tmp)
            y, _fp = self.ground.snap_y(
                room, cx_fp, cz_fp, x0_fp, x1_fp, z0_fp, z1_fp,
                y_hint=y, hd_only=(not classic_mesh), allow_supports=on_support,
            )
        if y_offset:
            y += float(y_offset)

        ang = math.radians(yaw)
        ca, sa = math.cos(ang), math.sin(ang)
        ox, oz = x - rm.x, z - rm.z

        classic_added = 0
        if classic_mesh and len(geom['classic_verts']) > 0:
            cv = geom['classic_verts']
            if len(rm.verts) + len(cv) <= MAX_ROOM_VERTS:
                ot_lut: dict[int, int] = {}
                assert S is not None
                for ot_i in set(geom['classic_quads'][:, 4].tolist()) | set(geom['classic_tris'][:, 3].tolist()):
                    _attr, tile_w, uv = S.objtex[ot_i & 0x7FFF]
                    xs = [c[1] for c in uv[:3]]
                    ys = [c[3] for c in uv[:3]]
                    patch = S.tile_rgba(tile_w & 0x7FFF)[min(ys):max(ys) + 1, min(xs):max(xs) + 1]
                    op = patch[patch[:, :, 3] > 0][:, :3]
                    mean = op.mean(0) if len(op) else np.array([140.0, 140.0, 140.0])
                    ot_lut[ot_i] = self._nearest_gym_ot(mean)

                vbase = len(rm.verts)
                for row in cv:
                    vx = float(row[0]) * scale
                    vy = float(row[1] + y_shift_local) * scale
                    vz = float(row[2]) * scale
                    rx = int(round(vx * ca + vz * sa + ox))
                    rz = int(round(-vx * sa + vz * ca + oz))
                    ry = int(round(vy + y))
                    rm.verts.append((
                        int(np.clip(rx, -32767, 32767)),
                        int(np.clip(ry, -32767, 32767)),
                        int(np.clip(rz, -32767, 32767)),
                        int(row[3]),
                    ))
                    rm.vattr.append(0)
                    rm.vlight2.append(int(row[3]))
                for q in geom['classic_quads']:
                    rm.quads.append((vbase + int(q[0]), vbase + int(q[1]), vbase + int(q[2]), vbase + int(q[3]), ot_lut[int(q[4])]))
                    classic_added += 2
                for t in geom['classic_tris']:
                    rm.tris.append((vbase + int(t[0]), vbase + int(t[1]), vbase + int(t[2]), ot_lut[int(t[3])]))
                    classic_added += 1
            else:
                self.log.append(
                    f'kit {kit_id}: skipped classic room append (room {room} has {len(rm.verts)} verts + {len(cv)} > {MAX_ROOM_VERTS}); HD placed'
                )

        hd_added = 0
        wpts = np.zeros((0, 3), dtype=np.float32)
        if hd_mesh and hd_parts:
            hd_added, wpts = self._append_trg_parts(
                room, game, hd_parts, x, y, z, yaw_deg=yaw, scale=scale,
                brightness=brightness, relight=relight, double_sided=double_sided,
            )

        if len(wpts) > 0:
            base_y, cx_fp, cz_fp, x0_fp, x1_fp, z0_fp, z1_fp = compute_hd_base_footprint(wpts)
            world_bbox = [
                round(float(wpts[:, 0].min()), 1), round(float(wpts[:, 0].max()), 1),
                round(float(wpts[:, 1].min()), 1), round(float(wpts[:, 1].max()), 1),
                round(float(wpts[:, 2].min()), 1), round(float(wpts[:, 2].max()), 1),
            ]
        else:
            base_y = float(int(round(y)))
            cx_fp, cz_fp = x, z
            x0_fp, x1_fp, z0_fp, z1_fp = x - 512.0, x + 512.0, z - 512.0, z + 512.0
            world_bbox = [x0_fp, x1_fp, base_y - 1024.0, base_y, z0_fp, z1_fp]

        rec = {
            'asset_id': kit_id,
            'asset_type': 'kit',
            'hd_only': not classic_mesh,
            'room': room,
            'pos': [int(round(x)), int(round(y)), int(round(z))],
            'base_y': round(base_y, 1),
            'base_footprint': [round(cx_fp, 1), round(cz_fp, 1), round(x0_fp, 1), round(x1_fp, 1), round(z0_fp, 1), round(z1_fp, 1)],
            'world_bbox': world_bbox,
            'yaw_deg': yaw,
            'scale': scale,
            'classic_tris': classic_added,
            'hd_tris': hd_added,
            'y_shift_local': y_shift_local,
        }
        if is_support:
            rec['is_support'] = True
            rec['support_top_y'] = world_bbox[2]
            rec['support_xz'] = [world_bbox[0], world_bbox[1], world_bbox[4], world_bbox[5]]
            self.ground.add_support_surface(room, world_bbox[0], world_bbox[1], world_bbox[4], world_bbox[5], world_bbox[2])
        if on_support:
            rec['on_support'] = True
        self._placements.append(rec)
        self.log.append(f'place_kit {kit_id} in room {room} at ({x/1024:.2f}, {y}, {z/1024:.2f}): classic={classic_added} tris, hd={hd_added} tris')
        return rec

    # ------------------------------------------------------------------
    # Pedestrian diversification (reuses existing items + PHY2 rigs)
    # ------------------------------------------------------------------

    def reassign_pedestrian(self, item_idx: int, new_oid: int, idle_rel: int = 0) -> None:
        """Reassign an existing PHY2 pedestrian item to another loaded human rig OID.

        Updates L.items[item_idx][0], records the PHY2 slot update for GYM.DRV, and updates
        the pedestrian's private scratch animation (1228+i) in GYM.PDP so nmeshes matches exactly.
        Zero new items are added; items count stays constant (255/255).
        """
        if not (0 <= item_idx < len(self.L.items)):
            raise ValueError(f'Item index {item_idx} out of range')
        drv_src = self.gym_dir / 'GYM.DRV'
        if not drv_src.is_file():
            raise RuntimeError('GYM.DRV required for PHY2 pedestrian reassignment')
        if not hasattr(self, '_phy2_cache'):
            self._phy2_cache = parse_drv_phy2(drv_src.read_bytes())
        info = self._phy2_cache
        if info is None:
            raise RuntimeError('GYM.DRV missing valid PHY2 table')
        if new_oid not in info['rigs']:
            raise ValueError(f'OID {new_oid} is not one of the {info["rig_count"]} PHY2 rigs')
        slot_rec = next((s for s in info['slots'] if s[0] == item_idx), None)
        if slot_rec is None:
            raise ValueError(f'Item {item_idx} is not a PHY2 physical NPC slot')

        _it, _old_oid, scratch_anim = slot_rec
        mov = self.pdp_anim.moveable_by_id(new_oid)
        if mov is None or mov[1] != info['rigs'][new_oid]:
            raise ValueError(f'PDP moveable {new_oid} missing or nmeshes mismatch')
        a0 = mov[5]
        cnt = self.pdp_anim.anim_count(mov)
        if a0 == 0xFFFF or not (0 <= idle_rel < cnt):
            idle_rel = 0
        src_foff = self.pdp_anim.anims[a0 + idle_rel][0]
        nmesh = mov[1]
        frame_bytes = 20 + 4 * nmesh
        raw_frame = bytes(self.pdp_anim.frames[src_foff:src_foff + frame_bytes])
        if len(raw_frame) != frame_bytes or struct.unpack_from('<H', raw_frame, 18)[0] != nmesh:
            raise RuntimeError(f'Source idle frame for oid={new_oid} rel={idle_rel} has invalid nmesh header')

        # Append 2 identical copies of the new rig's idle pose to GYM.PDP frames (never shifting existing offsets!)
        while len(self.pdp_anim.frames) % 4:
            self.pdp_anim.frames.extend(b'\x00\x00')
        new_foff = len(self.pdp_anim.frames)
        self.pdp_anim.frames.extend(raw_frame)
        self.pdp_anim.frames.extend(raw_frame)
        self.pdp_anim.anims[scratch_anim][0] = new_foff

        self.L.items[item_idx][0] = new_oid
        self._phy2_reassignments[item_idx] = new_oid

    def add_quest_file(self, filename: str, content: str) -> None:
        self._extra_quest_files[filename] = content

    # ------------------------------------------------------------------
    # Finalize TRG, PHD, PDP, MAP, TEX, DRV, MOT and write staged output
    # ------------------------------------------------------------------

    def _build_trg_dict(self) -> dict[str, Any]:
        old_nids = self._orig_trg_ids_count
        new_nids = len(self.trg_ids)
        v_base = self._trg_v_base.copy()
        rooms_out = [dict(r) for r in self.T['rooms']]

        # Shift engine-appended layers (past old_nids) up to new_nids
        if new_nids != old_nids:
            mapping = np.arange(old_nids + TRG_ENGINE_IDS + 1, dtype=np.int32)
            mapping[old_nids + 1:] += new_nids - old_nids
            hi = v_base['n'][:, 3] > old_nids
            if np.any(hi):
                v_base['n'][hi, 3] = mapping[v_base['n'][hi, 3]]
            for r in rooms_out:
                data = bytearray(r['r44'])
                for i, rec in enumerate(TRG_REC44.iter_unpack(r['r44'])):
                    if rec[0] in TRG_LAYER_PARAMS:
                        vals = list(rec)
                        _remap_trg_params(vals, mapping)
                        if vals != list(rec):
                            TRG_REC44.pack_into(data, i * 44, *vals)
                r['r44'] = bytes(data)

        # Merge queued per-room HD additions
        idx_chunks = [self._trg_idx_base]
        v_chunks = [pack_trg_vertices(v_base)]
        cursor = len(self._trg_idx_base)
        v_cursor = len(v_base)

        for ri, parts in sorted(self._trg_room_additions.items()):
            rm_trg = rooms_out[ri]
            records = list(TRG_REC44.iter_unpack(rm_trg['r44']))
            # Group additions by (rtype, params) and split by pass (0=opaque, 1=cutout, 2=blend)
            grouped: dict[tuple[Any, ...], list[list[np.ndarray]]] = {}
            for p in parts:
                packed = pack_trg_vertices(p['verts'])
                uniq, inv = np.unique(packed, return_inverse=True)
                v_chunks.append(uniq)
                re_idx = (inv.ravel()[p['indices']].astype(np.uint64) + v_cursor).astype('<u4')
                v_cursor += len(uniq)
                key = (p['rtype'], *p['params'])
                slot_lists = grouped.setdefault(key, [[], [], []])
                slot_lists[p['pass']].append(re_idx)

            for key, pass_lists in grouped.items():
                p0 = np.concatenate(pass_lists[0]) if pass_lists[0] else np.zeros(0, dtype='<u4')
                p1 = np.concatenate(pass_lists[1]) if pass_lists[1] else np.zeros(0, dtype='<u4')
                p2 = np.concatenate(pass_lists[2]) if pass_lists[2] else np.zeros(0, dtype='<u4')
                # Append as a clean dedicated record so we never corrupt existing blended/cutout records
                s = cursor
                c1, c2, c3 = len(p0), len(p1), len(p2)
                if c1:
                    idx_chunks.append(p0)
                if c2:
                    idx_chunks.append(p1)
                if c3:
                    idx_chunks.append(p2)
                cursor += c1 + c2 + c3
                records.append((*key, s, c1, s + c1, c2, s + c1 + c2, c3))

            rm_trg['n44'] = len(records)
            rm_trg['r44'] = b''.join(TRG_REC44.pack(*r) for r in records)

        all_idx = np.concatenate(idx_chunks).astype('<u4')
        all_v = np.concatenate(v_chunks)
        blob = struct.pack('<II', len(all_idx), len(all_v)) + all_idx.tobytes() + all_v.tobytes()

        T_out = dict(self.T)
        T_out['ids'] = list(self.trg_ids)
        T_out['rooms'] = rooms_out
        T_out['blob'] = blob
        T_out['nidx'] = len(all_idx)
        T_out['nvert'] = len(all_v)
        return T_out

    def save(
        self,
        out_dir: str | Path,
        strict_256_items: bool = False,
        *,
        max_ground_clearance: float | None = DEFAULT_MAX_GROUND_CLEARANCE,
        max_added_tris_per_room: int | None = DEFAULT_MAX_ADDED_TRIS_PER_ROOM,
        max_trg_bytes: int | None = None,
        max_hd_layers: int | None = None,
    ) -> LimitReport:
        """Write complete staged GYM build to `out_dir` (DATA/, ITEM/, TEX/, optional trr_quests/)."""
        out = Path(out_dir)
        data_dir = out / 'DATA'
        item_dir = out / 'ITEM'
        tex_dir = out / 'TEX'
        data_dir.mkdir(parents=True, exist_ok=True)
        item_dir.mkdir(parents=True, exist_ok=True)
        tex_dir.mkdir(parents=True, exist_ok=True)

        # Finalize PHD + PDP
        self.L.meshdata = (len(self.md) // 2, bytes(self.md))
        self.L.meshptrs = (len(self.mptr), struct.pack(f'<{len(self.mptr)}I', *self.mptr))
        self.phd_anim.store(self.L)
        self.pdp_anim.store(self.P)

        phd_bytes = write_level(self.L)
        pdp_bytes = write_pdp_raw(self.P)
        T_out = self._build_trg_dict()
        trg_bytes = write_trg(T_out)
        tex_bytes = write_tex(self.tex_ids, self.tex_layers)
        map_bytes = write_map(self.map_dict)

        (data_dir / 'GYM.PHD').write_bytes(phd_bytes)
        (data_dir / 'GYM.PDP').write_bytes(pdp_bytes)
        (data_dir / 'GYM.TRG').write_bytes(trg_bytes)
        (data_dir / 'GYM.TEX').write_bytes(tex_bytes)
        (data_dir / 'GYM.MAP').write_bytes(map_bytes)

        # Sync companion GYM.DRV (PHY2 slots + sizes) and GYM.MOT sizes if present in gym_dir
        drv_src = self.gym_dir / 'GYM.DRV'
        if drv_src.is_file():
            drv_raw = drv_src.read_bytes()
            if self._phy2_reassignments:
                drv_raw = patch_drv_phy2_slots(drv_raw, self._phy2_reassignments)
            drv_patched = patch_drv_sizes(drv_raw, new_pdp_size=len(pdp_bytes), new_phd_size=len(phd_bytes))
            (data_dir / 'GYM.DRV').write_bytes(drv_patched)
        mot_src = self.gym_dir / 'GYM.MOT'
        if mot_src.is_file():
            mot_patched = patch_mot_pdp_size(mot_src.read_bytes(), len(pdp_bytes))
            (data_dir / 'GYM.MOT').write_bytes(mot_patched)
        for extra_ext in ('GYM.CLB', 'GYM.BIK', 'GYM.GRP', 'GYM.SET', 'GYM.SRF', 'GYM.motions.json'):
            ep = self.gym_dir / extra_ext
            if ep.is_file():
                shutil.copyfile(ep, data_dir / extra_ext)

        # Preserve existing staged ITEM/, TEX/, VFX/ files from source stage (e.g. vstage vehicles)
        if self.stage_src is not None:
            for sub in ('ITEM', 'TEX', 'VFX'):
                s_sub = self.stage_src / sub
                if s_sub.is_dir():
                    d_sub = out / sub
                    d_sub.mkdir(parents=True, exist_ok=True)
                    for fp in s_sub.iterdir():
                        if fp.is_file():
                            dst_f = d_sub / fp.name
                            if not dst_f.exists():
                                shutil.copyfile(fp, dst_f)

        # Write newly staged .TRM and .DDS files
        for fname, raw in self._staged_trms.items():
            (item_dir / fname).write_bytes(raw)
        for tid, src_p in self._staged_dds.items():
            shutil.copyfile(src_p, tex_dir / f'{tid}.DDS')
            for suf in ('_1024', '_2048'):
                hi = src_p.with_name(src_p.stem + suf + src_p.suffix)
                if hi.is_file():
                    shutil.copyfile(hi, tex_dir / f'{tid}{suf}.DDS')

        # Optional quest files so quest.cpp drives new NPCs' original idle loops & diversified pedestrians
        if self._quest_npcs or self._extra_quest_files:
            qdir = out / 'trr_quests'
            qdir.mkdir(parents=True, exist_ok=True)
            if self._quest_npcs:
                qlines = [
                    '; Auto-generated by laras_home/scenery.py: native idle loops for placed NPCs (zero synthetic keyframes)',
                    '[quest]',
                    'level = 0',
                    f'title = {self._quest_title}',
                    '',
                ]
                for npc in self._quest_npcs:
                    qlines.extend([
                        f"[npc {npc['id']}]",
                        f"object = {npc['object']}",
                        f"near = {npc['near'][0]} {npc['near'][1]}",
                        f"angle = {npc['angle']}",
                        f"name = {npc['name']}",
                        f"idle = {npc['idle']}",
                        'look = 4',
                        'solid = 0.30',
                        '',
                    ])
                (qdir / self._quest_filename).write_text('\r\n'.join(qlines), encoding='utf-8')
            for qname, qtxt in self._extra_quest_files.items():
                (qdir / qname).write_text(qtxt, encoding='utf-8')

        # Write pre-validation manifest so validator.py can verify every placement's ground clearance & room tri budget
        total_tris_by_room = trg_room_triangle_counts(T_out)
        added_tris_by_room = [
            total_tris_by_room[i] - (self._base_tris_by_room[i] if i < len(self._base_tris_by_room) else 0)
            for i in range(len(total_tris_by_room))
        ]
        manifest = {
            'placements': self._placements,
            'quest_npcs': self._quest_npcs,
            'phy2_reassignments': {str(k): v for k, v in sorted(self._phy2_reassignments.items())},
            'staged_trms': sorted(self._staged_trms.keys()),
            'staged_dds': sorted(self._staged_dds.keys()),
            'base_n44_by_room': self._base_n44_by_room,
            'base_tris_by_room': self._base_tris_by_room,
            'added_tris_by_room': added_tris_by_room,
            'total_tris_by_room': total_tris_by_room,
        }
        (out / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')

        # Read-back & full post-build engine validation (fails loudly on any violation!)
        imported_slots = {slot for slot, _idle in self._imported_moveables.values()}
        report = validate_gym_build(
            out,
            extra_item_dirs=(self.item_dir_1,) if self.item_dir_1.is_dir() else (),
            extra_tex_dirs=(self.tex_dir_1,) if self.tex_dir_1.is_dir() else (),
            strict_256_items=strict_256_items,
            fail_on_error=False,
            imported_moveable_slots=imported_slots,
            max_ground_clearance=max_ground_clearance,
            max_added_tris_per_room=max_added_tris_per_room,
            max_trg_bytes=max_trg_bytes,
            max_hd_layers=max_hd_layers,
        )
        manifest['metrics'] = report.metrics
        manifest['ok'] = report.ok
        manifest['errors'] = report.errors
        manifest['warnings'] = report.warnings
        (out / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
        if not report.ok:
            raise BuildValidationError(report)
        return report


# ---------------------------------------------------------------------------
# Functional convenience wrappers (matches TASK.md API signature)
# ---------------------------------------------------------------------------

def place(target: GYMTarget, asset_id: str, x: float, y: float, z: float, yaw: float = 0.0, room: int | None = None, **kwargs: Any) -> dict[str, Any]:
    return target.place(asset_id, x, y, z, yaw=yaw, room=room, **kwargs)


def place_kit(target: GYMTarget, kit_id: str, x: float, y: float, z: float, yaw: float = 0.0, room: int | None = None, **kwargs: Any) -> dict[str, Any]:
    return target.place_kit(kit_id, x, y, z, yaw=yaw, room=room, **kwargs)
