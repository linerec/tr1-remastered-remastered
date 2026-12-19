"""Verified Tomb Raider I (Remastered) + TRR Proxy DLL engine limits and validator.

Every limit below is grounded in vintegrate/src/ (wide_tex.h, trg_size.h, game_tr1.h,
vehicle_pool.h, street_traffic.h, pose_bank.h) and vintegrate/laras_home/ (build_home.py,
extras.py, itemcheck.py, validate.py).
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import struct
from typing import Any

from .readers import (
    TRG_ENGINE_IDS,
    TRG_MAX_IDS,
    AnimSet,
    Level,
    parse_floordata,
    read_trm,
)

# ---------------------------------------------------------------------------
# Hard engine & TRR DLL limits
# ---------------------------------------------------------------------------

MAX_ROOMS = 254                    # 0..253 (255 = NO_ROOM in sector below/above uint8)
MAX_ROOM_VERTS = 4096              # classic room vertex buffer cap
MAX_OBJTEX = 4096                  # tomb1_orig 0x180090eb0 skips past 4096 without seeking!
MAX_TILES8 = 120                   # engine cap 128 minus engine-added pages
MAX_STATIC_SLOTS = 50              # static_objects[50] (IDs 0..49)
MAX_OBJECT_SLOTS = 191             # TR1 OBJECT_COUNT (0..190)
MAX_ITEMS_ORIGINAL = 256           # original TR1 placed-item limit (0..255; vehicle_pool.h kItemBudgetLimit=255)
MAX_ITEMS_TR1R_ARRAY = 300         # verified in crash_0107.dmp: tomb1_orig allocates items[300] (0..299) in 32 MiB pool
MAX_ITEMS_TR1R = 300               # hard runtime array cap in stock tomb1_orig.dll (0..299; fair.cpp shadow array is 1024)
MAX_ITEM_JOINT_MATRICES = 33       # ITEM struct (0xE50): prev[33] (+0x1F0..+0x81F) + curr[33] (+0x820..+0xE4F), stride 0x30
MAX_FLOORDATA = 65535              # uint16 sector floor-data index
MAX_ANIMS = 32767                  # int16 anim index
MAX_STATECHANGES = 65535           # uint16 statechange index
MAX_DISPATCHES = 32767             # int16 dispatch index
MAX_COMMANDS = 65535               # uint16 command index
MAX_SKIN_BONES = 32                # RVA_SKIN_MATRICES float[32][12] (game_tr1.h)
MAX_MOT_BONES = 27                 # GYM.MOT / pose_bank.h clip joint cap
MAX_TRG_STOCK_BYTES = 64 * 1024 * 1024        # 64 MiB without TRR DLL
MAX_TRG_TRR_BYTES = (1 << 31) - 1             # 2 GiB - 1 with TRR DLL (trg_size.h)
MAX_HD_LAYERS_STOCK = 255                     # byte n[3] without wide_tex
MAX_HD_LAYERS_TRR = TRG_MAX_IDS               # 2047 with TRR wide_tex.h

# TRG record types confirmed natively used by TR1 Remastered across all stock TR1 levels.
TR1_SUPPORTED_TRG_RTYPES = frozenset({0, 1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 13, 14, 15, 17})

# Free HD texture ID range in 1\TEX\ (6400..6999 is completely unoccupied in stock + Westborough).
FREE_HD_TEX_BASE = 6400

# TR1 object ID -> canonical engine slot name (used in .MAP files: "<SLOT>=<TRM>")
TR1_SLOT_NAMES: dict[int, str] = {
    7: 'WOLF', 8: 'BEAR', 9: 'BAT', 10: 'CROCODILE', 11: 'ALLIGATOR',
    12: 'LION', 13: 'LIONESS', 14: 'PUMA', 15: 'APE', 16: 'RAT', 17: 'VOLE',
    18: 'DINOSAUR', 19: 'RAPTOR', 20: 'WARRIOR1', 21: 'WARRIOR2', 22: 'WARRIOR3',
    23: 'CENTAUR', 24: 'MUMMY', 25: 'DINO_WARRIOR', 26: 'FISH',
    27: 'LARSON', 28: 'PIERRE', 29: 'SKATEBOARD',
    30: 'MERCENARY1', 31: 'MERCENARY2', 32: 'MERCENARY3',
    33: 'NATLA', 34: 'EVIL_NATLA',
    35: 'FALLING_BLOCK', 36: 'PENDULUM', 37: 'TEETH_TRAP', 38: 'ROLLING_BALL',
    39: 'DARTS', 40: 'DART_EMITTER', 41: 'DRAW_BRIDGE', 42: 'TEETH_TRAP2',
    43: 'DAMOCLES_SWORD', 44: 'THORS_HANDLE', 45: 'THORS_HEAD',
    46: 'LIGHTNING_EMITTER', 47: 'MOVING_BAR',
    52: 'MOVING_BLOCK', 53: 'FALLING_CEILING1', 54: 'FALLING_CEILING2',
    55: 'SWITCH_TYPE1', 56: 'SWITCH_TYPE2',
    57: 'DOOR_TYPE1', 58: 'DOOR_TYPE2', 59: 'DOOR_TYPE3', 60: 'DOOR_TYPE4',
    61: 'DOOR_TYPE5', 62: 'DOOR_TYPE6', 63: 'DOOR_TYPE7', 64: 'DOOR_TYPE8',
    65: 'TRAPDOOR', 66: 'TRAPDOOR2', 67: 'TRAPDOOR3',
    68: 'BRIDGE_FLAT', 69: 'BRIDGE_TILT1', 70: 'BRIDGE_TILT2',
    73: 'PHOTO_OPTION', 74: 'COG_1', 75: 'COG_2', 76: 'COG_3',
    77: 'PLAYER_1', 78: 'PLAYER_2', 79: 'PLAYER_3', 80: 'PLAYER_4',
    83: 'SAVEGAME_ITEM',
    98: 'GAMMA_OPTION', 107: 'EXPLOSIVE_OPTION',
    114: 'PUZZLE_OPTION1', 115: 'PUZZLE_OPTION2', 116: 'PUZZLE_OPTION3', 117: 'PUZZLE_OPTION4',
    118: 'PUZZLE_HOLE1', 119: 'PUZZLE_HOLE2', 120: 'PUZZLE_HOLE3', 121: 'PUZZLE_HOLE4',
    122: 'PUZZLE_DONE1', 123: 'PUZZLE_DONE2', 124: 'PUZZLE_DONE3', 125: 'PUZZLE_DONE4',
    127: 'LEADBAR_OPTION',
    133: 'KEY_OPTION1', 134: 'KEY_OPTION2', 135: 'KEY_OPTION3', 136: 'KEY_OPTION4',
    137: 'KEY_HOLE1', 138: 'KEY_HOLE2', 139: 'KEY_HOLE3', 140: 'KEY_HOLE4',
    145: 'SCION_ITEM3', 146: 'SCION_ITEM4', 147: 'SCION_HOLDER',
    148: 'PICKUP_OPTION1', 149: 'PICKUP_OPTION2', 150: 'SCION_OPTION',
    161: 'STATUE', 162: 'PORTACABIN', 163: 'PODS', 181: 'BIG_POD',
    182: 'BOAT', 184: 'TEMP5', 185: 'TEMP6', 186: 'TEMP7', 187: 'TEMP8', 188: 'TEMP9',
}

# Explicitly blacklisted TR1 moveable slots for external NPC/object imports into modded GYM.
# Verified directly against tomb1_orig.dll OBJECT_INFO (RVA 0x420DA0, stride 0x900) in crash_0107.dmp!
UNSAFE_MOVEABLE_SLOTS: dict[int, str] = {
    0: 'LARA (player actor)',
    1: 'LARA_PISTOLS (player weapon swap)',
    2: 'LARA_SHOTGUN (player weapon swap)',
    3: 'LARA_MAGNUMS (player weapon swap)',
    4: 'LARA_UZIS (player weapon swap)',
    5: 'LARA_EXTRA (player special anims)',
    6: 'EVIL_LARA (custom init/draw/control mirroring Lara)',
    17: 'VOLE (Remastered distorts mesh)',
    21: 'WARRIOR2 (TR1 overwrites with WARRIOR1 at level load)',
    22: 'WARRIOR3 (TR1 overwrites with WARRIOR1 at level load)',
    30: (
        'MERCENARY1 / Skater: InitialiseSkater (t1+0x371d0) spawns UZI_ITEM (87) & mutates yaw, '
        'and DrawSkater (t1+0x37b30) concatenates objects[30].nmeshes + objects[29].nmeshes into '
        'ITEM joint matrices (33 max), smashing items[i+1] when n30 + n29 > 33 (t1+0x20A19 crash!)'
    ),
    35: 'FALLING_BLOCK (custom floor/ceiling handlers)',
    37: 'TEETH_TRAP (conditional loaded setup + trap collision)',
    38: 'ROLLING_BALL (custom initialise t1+0x44250)',
    39: 'DARTS (projectile control)',
    40: 'DART_EMITTER (custom draw t1+0x46fe0)',
    41: 'DRAW_BRIDGE (conditional loaded floor/ceiling setup)',
    43: 'DAMOCLES_SWORD (custom initialise t1+0x46350)',
    44: 'THORS_HANDLE (custom initialise t1+0x2f5e0 & DrawUnclippedItem t1+0x55010)',
    45: 'THORS_HEAD (DrawUnclippedItem t1+0x55010)',
    46: 'LIGHTNING_EMITTER (custom initialise t1+0x2db20 & draw t1+0x2d930)',
    48: 'MOVABLE_BLOCK1 (initialise t1+0x30ba0 mutates sector floor heights)',
    49: 'MOVABLE_BLOCK2 (initialise t1+0x30ba0 mutates sector floor heights)',
    50: 'MOVABLE_BLOCK3 (initialise t1+0x30ba0 mutates sector floor heights)',
    51: 'MOVABLE_BLOCK4 (initialise t1+0x30ba0 mutates sector floor heights)',
    52: 'MOVING_BLOCK (initialise t1+0x31ab0 mutates sector floor heights)',
    57: 'DOOR_TYPE1 (initialise t1+0x33540 writes wall sectors)',
    58: 'DOOR_TYPE2 (initialise t1+0x33540 writes wall sectors)',
    59: 'DOOR_TYPE3 (initialise t1+0x33540 writes wall sectors)',
    60: 'DOOR_TYPE4 (initialise t1+0x33540 writes wall sectors)',
    61: 'DOOR_TYPE5 (initialise t1+0x33540 writes wall sectors)',
    62: 'DOOR_TYPE6 (initialise t1+0x33540 writes wall sectors)',
    63: 'DOOR_TYPE7 (initialise t1+0x33540 writes wall sectors)',
    64: 'DOOR_TYPE8 (initialise t1+0x33540 writes wall sectors)',
    65: 'TRAPDOOR (floor/ceiling overrides)',
    66: 'TRAPDOOR2 (floor/ceiling overrides)',
    68: 'BRIDGE_FLAT (initialise t1+0x33ed0 & floor/ceiling overrides)',
    69: 'BRIDGE_TILT1 (floor/ceiling overrides)',
    70: 'BRIDGE_TILT2 (floor/ceiling overrides)',
    77: 'PLAYER_1 (InitialiseCutsceneActor t1+0x6390)',
    78: 'PLAYER_2 (InitialiseCutsceneActor t1+0x65d0 & custom draw t1+0x6d090)',
    79: 'PLAYER_3 (InitialiseCutsceneActor t1+0x65d0 & custom draw t1+0x6d090)',
    80: 'PLAYER_4 (InitialiseCutsceneActor t1+0x65d0 & custom draw t1+0x6d090)',
    83: 'SAVEGAME_ITEM (custom initialise t1+0x3af70 & draw t1+0x3b030)',
    128: 'MIDAS_TOUCH (custom draw t1+0x22110 & lethal collision t1+0x398b0)',
    161: 'STATUE (SetupAllObjects enables InitialiseCentaurStatue when loaded)',
    162: 'PORTACABIN (DrawUnclippedItem t1+0x55010)',
    163: 'PODS (SetupAllObjects enables InitialisePod when loaded)',
    181: 'BIG_POD (SetupAllObjects enables InitialisePod when loaded)',
    190: 'ALPHABET (sprite font)',
}
for _spr_oid in (*range(84, 95), *range(110, 114), 126, *range(129, 133), *range(141, 145)):
    UNSAFE_MOVEABLE_SLOTS[_spr_oid] = 'Pickup sprite slot (DrawSpriteItem t1+0xfa80, not 3D DrawAnimatingItem)'

# Verified safe unused TR1 slots for importing external moveables/NPCs into modded GYM.
# Every slot below was verified from tomb1_orig.dll OBJECT_INFO in crash_0107.dmp to have:
#   initialise == NULL, floor == NULL, ceiling == NULL, draw_routine == DrawAnimatingItem (t1+0xfd50),
#   intelligent == 0, and a canonical TR1 .MAP slot name.
SAFE_FREE_MOVEABLE_SLOTS: tuple[int, ...] = (
    120, 121, 119,       # PUZZLE_HOLE3, PUZZLE_HOLE4, PUZZLE_HOLE2 (Tier 1: init=NULL, ctrl=NULL, draw=0xfd50, verified in *.MAP & dump)
    47,                  # MOVING_BAR (same ctrl=0x340c0 as proven COG_1..3, init=NULL, draw=0xfd50, verified in *.MAP)
    56,                  # SWITCH_TYPE2 (underwater switch: init=NULL, draw=0xfd50, inactive on land, verified in *.MAP)
    36, 53,              # PENDULUM, FALLING_CEILING1 (init=NULL, draw=0xfd50, inactive when untriggered, verified in *.MAP)
    145, 146, 147,       # SCION_ITEM3/4, SCION_HOLDER (init=NULL, draw=0xfd50, inactive when untriggered)
    42, 54,              # TEETH_TRAP2, FALLING_CEILING2 (init=NULL, draw=0xfd50, inactive when untriggered)
)


@dataclass
class LimitReport:
    ok: bool
    errors: list[str]
    warnings: list[str]
    metrics: dict[str, Any]

    def summary_text(self) -> str:
        m = self.metrics
        lines = [
            f"Validation: {'PASS' if self.ok else 'FAIL'} ({len(self.errors)} errors, {len(self.warnings)} warnings)",
            f"  rooms:       {m['rooms']} / {MAX_ROOMS}",
            f"  max_rverts:  {m['max_room_verts']} / {MAX_ROOM_VERTS}",
            f"  objtex:      {m['objtex']} / {MAX_OBJTEX}",
            f"  tiles8:      {m['tiles8']} / {MAX_TILES8}",
            f"  statics:     {m['static_slots']} / {MAX_STATIC_SLOTS} (placed: {m['placed_statics']})",
            f"  moveables:   {m['moveables']} / {MAX_OBJECT_SLOTS}",
            f"  items:       {m['items']} (TR1 orig {MAX_ITEMS_ORIGINAL}, TR1R {MAX_ITEMS_TR1R})",
            f"  floordata:   {m['floordata']} / {MAX_FLOORDATA}",
            f"  anims(P/H):  {m['anims_phd']} / {m['anims_pdp']} (cap {MAX_ANIMS})",
            f"  hd_layers:   {m['hd_layers_total']} / {MAX_HD_LAYERS_TRR} (TRG={m['trg_ids']} + 4 eng + TRM={m['trm_extra_ids']})",
            f"  trg_bytes:   {m['trg_bytes'] / (1 << 20):.1f} MiB / 2048 MiB (stock 64 MiB)",
        ]
        for e in self.errors:
            lines.append(f"  [ERROR] {e}")
        for w in self.warnings:
            lines.append(f"  [WARN]  {w}")
        return '\n'.join(lines)


def collect_trm_tex_ids(*item_dirs: Path) -> set[int]:
    """Union of DDS texture IDs referenced by .TRM models (later dirs override earlier by filename)."""
    models: dict[str, Path] = {}
    for folder in item_dirs:
        if folder and folder.is_dir():
            for f in folder.glob('*.TRM'):
                models[f.name.upper()] = f
    out: set[int] = set()
    for p in models.values():
        try:
            m = read_trm(p)
            if not m.is_dummy:
                out.update(m.tex_ids)
        except Exception:
            continue
    return out


def validate_target(
    L: Level,
    P: dict[str, tuple[int, bytes]],
    T: dict[str, Any],
    tex_layers: list[int],
    item_dirs: tuple[Path, ...] = (),
    trg_byte_size: int | None = None,
    strict_256_items: bool = False,
) -> LimitReport:
    """Validate all classic + Remastered + TRR engine invariants and limits."""
    errors: list[str] = []
    warnings: list[str] = []

    nr = len(L.rooms)
    nb = len(L.boxes)
    no = len(L.objtex)
    max_rv = max((len(r.verts) for r in L.rooms), default=0)
    sids = {s[0] for s in L.staticmeshes}
    nmesh = L.meshptrs[0]
    phd_a = AnimSet(L)
    pdp_a = AnimSet(P)

    if nr > MAX_ROOMS:
        errors.append(f'rooms {nr} > {MAX_ROOMS}')
    if len(T['rooms']) != nr + 1:
        errors.append(f"TRG rooms {len(T['rooms'])} != PHD rooms + 1 ({nr + 1})")
    if max_rv > MAX_ROOM_VERTS:
        big = [(i, len(r.verts)) for i, r in enumerate(L.rooms) if len(r.verts) > MAX_ROOM_VERTS]
        errors.append(f'classic room vertices > {MAX_ROOM_VERTS}: {big[:5]}')
    if no > MAX_OBJTEX:
        errors.append(f'objtex {no} > {MAX_OBJTEX}')
    if len(tex_layers) != no:
        errors.append(f'GYM.TEX layer count {len(tex_layers)} != objtex {no}')
    if len(L.tiles8) > MAX_TILES8:
        errors.append(f'tiles8 {len(L.tiles8)} > {MAX_TILES8}')
    if len(L.staticmeshes) > MAX_STATIC_SLOTS or any(s[0] >= MAX_STATIC_SLOTS for s in L.staticmeshes):
        errors.append(f'static mesh slots exceed {MAX_STATIC_SLOTS}')
    if len(L.floordata) > MAX_FLOORDATA:
        errors.append(f'floordata {len(L.floordata)} > {MAX_FLOORDATA}')
    if len(L.items) > MAX_ITEMS_TR1R:
        errors.append(f'items {len(L.items)} > {MAX_ITEMS_TR1R}')
    elif len(L.items) > MAX_ITEMS_ORIGINAL:
        msg = f'items {len(L.items)} > original TR1 conservative cap {MAX_ITEMS_ORIGINAL} (within TR1R {MAX_ITEMS_TR1R})'
        if strict_256_items:
            errors.append(msg)
        else:
            warnings.append(msg)

    # Check static meshes & rooms integrity
    for s in L.staticmeshes:
        if s[1] >= nmesh:
            errors.append(f'static {s[0]} references invalid mesh ptr {s[1]} >= {nmesh}')
    for ri, r in enumerate(L.rooms):
        nv = len(r.verts)
        for q in r.quads:
            if max(q[:4]) >= nv or (q[4] & 0x7FFF) >= no:
                errors.append(f'room {ri} invalid quad {q}')
                break
        for t in r.tris:
            if max(t[:3]) >= nv or (t[3] & 0x7FFF) >= no:
                errors.append(f'room {ri} invalid tri {t}')
                break
        for st in r.statics:
            if st[-1] not in sids:
                errors.append(f'room {ri} references missing static ID {st[-1]}')
                break
        if len(r.sectors) != r.nx * r.nz:
            errors.append(f'room {ri} sector count mismatch')
        for sec in r.sectors:
            if sec[0]:
                try:
                    for w, dd in parse_floordata(L.floordata, sec[0], L.ver):
                        if (w & 0x1F) == 1 and dd and dd[0] >= nr:
                            errors.append(f'room {ri} fd portal target {dd[0]} >= {nr}')
                            break
                except Exception as exc:
                    errors.append(f'room {ri} fd parse error: {exc}')
                    break

    # Check animation tables (both PHD and PDP)
    for label, aset in (('PHD', phd_a), ('PDP', pdp_a)):
        if len(aset.anims) > MAX_ANIMS:
            errors.append(f'{label} anims {len(aset.anims)} > {MAX_ANIMS}')
        if len(aset.sc) > MAX_STATECHANGES:
            errors.append(f'{label} statechanges {len(aset.sc)} > {MAX_STATECHANGES}')
        if len(aset.disp) > MAX_DISPATCHES:
            errors.append(f'{label} dispatches {len(aset.disp)} > {MAX_DISPATCHES}')
        if len(aset.cmds) > MAX_COMMANDS:
            errors.append(f'{label} commands {len(aset.cmds)} > {MAX_COMMANDS}')
        for m in aset.movs:
            if m[1] > MAX_SKIN_BONES:
                errors.append(f'{label} moveable {m[0]} has {m[1]} bones > {MAX_SKIN_BONES}')
        for ai, a in enumerate(aset.anims):
            if not (0 <= a[0] < len(aset.frames)) or a[1] <= 0:
                errors.append(f'{label} anim {ai} invalid frame offset/rate: {a[:3]}')
                break
            if not (0 <= a[8] < len(aset.anims)):
                errors.append(f'{label} anim {ai} invalid next_anim {a[8]}')
                break

    # Check placed items reference loaded moveables or sprites
    loaded_movs = {m[0] for m in phd_a.movs}
    loaded_sprs = {struct.unpack_from('<i', L.spriteseq[1], i * 8)[0] for i in range(L.spriteseq[0])}
    for ii, it in enumerate(L.items):
        if it[0] not in loaded_movs and it[0] not in loaded_sprs:
            errors.append(f'item {ii} uses unloaded object {it[0]}')
        if not (0 <= it[1] < nr):
            errors.append(f'item {ii} in invalid room {it[1]}')

    # Check HD texture budget & TRG size
    trm_pics = collect_trm_tex_ids(*item_dirs) if item_dirs else set()
    trg_id_set = set(T['ids'])
    trm_extra = len(trm_pics - trg_id_set)
    hd_total = len(T['ids']) + TRG_ENGINE_IDS + trm_extra
    if hd_total > MAX_HD_LAYERS_TRR:
        errors.append(f'HD texture layers {hd_total} > {MAX_HD_LAYERS_TRR}')
    elif hd_total > MAX_HD_LAYERS_STOCK:
        warnings.append(f'HD texture layers {hd_total} > stock 255 (requires TRR wide_tex)')

    tbytes = trg_byte_size if trg_byte_size is not None else len(T['blob']) + len(T['amb']) + 1024
    if tbytes >= MAX_TRG_TRR_BYTES:
        errors.append(f'TRG size {tbytes} >= 2 GiB - 1')
    elif tbytes > MAX_TRG_STOCK_BYTES:
        warnings.append(f'TRG size {tbytes / (1 << 20):.1f} MiB > stock 64 MiB (requires TRR trg_size)')

    metrics = {
        'rooms': nr,
        'max_room_verts': max_rv,
        'objtex': no,
        'tiles8': len(L.tiles8),
        'static_slots': len(L.staticmeshes),
        'placed_statics': sum(len(r.statics) for r in L.rooms),
        'moveables': len(phd_a.movs),
        'items': len(L.items),
        'boxes': nb,
        'floordata': len(L.floordata),
        'anims_phd': len(phd_a.anims),
        'anims_pdp': len(pdp_a.anims),
        'trg_ids': len(T['ids']),
        'trm_extra_ids': trm_extra,
        'hd_layers_total': hd_total,
        'trg_bytes': tbytes,
    }
    return LimitReport(ok=len(errors) == 0, errors=errors, warnings=warnings, metrics=metrics)
