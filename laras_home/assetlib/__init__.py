"""assetlib: Tomb Raider I-III Remastered readers, catalog, kits, and Lara's Home importer."""
from .importer import GYMTarget, load_catalog, place, place_kit
from .kits import extract_kit_from_room, load_kit_npz, save_kit_npz
from .limits import LimitReport, UNSAFE_MOVEABLE_SLOTS, validate_target
from .validator import BuildValidationError, validate_gym_build
from .mesh_ops import decode_frame, extract_static_hd, pose_moveable_classic, tr2_frame_to_tr1
from .readers import (
    TR1, TR2, TR3,
    AnimSet, Level, Room, TrmModel,
    parse_classic_mesh, parse_drv_phy2, parse_floordata, parse_sprites,
    pack_trg_vertices, patch_drv_phy2_slots, patch_drv_sizes, patch_mot_pdp_size,
    read_level, read_map, read_pdp_raw, read_tex, read_trg,
    read_trg_vertices, read_trm, remap_trm_textures, trg_room_records,
    write_level, write_map, write_pdp_raw, write_tex, write_trg,
)

__all__ = [
    'TR1', 'TR2', 'TR3',
    'AnimSet', 'GYMTarget', 'Level', 'LimitReport', 'Room', 'TrmModel',
    'decode_frame', 'extract_kit_from_room', 'extract_static_hd',
    'load_catalog', 'load_kit_npz', 'pack_trg_vertices', 'parse_classic_mesh',
    'parse_floordata', 'parse_sprites', 'patch_drv_sizes', 'patch_mot_pdp_size',
    'place', 'place_kit', 'pose_moveable_classic', 'read_level', 'read_map',
    'read_pdp_raw', 'read_tex', 'read_trg', 'read_trg_vertices', 'read_trm',
    'remap_trm_textures', 'save_kit_npz', 'tr2_frame_to_tr1', 'trg_room_records',
    'validate_gym_build', 'validate_target', 'BuildValidationError', 'UNSAFE_MOVEABLE_SLOTS',
    'write_level', 'write_map', 'write_pdp_raw', 'write_tex',
    'write_trg',
]
