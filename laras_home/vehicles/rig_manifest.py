"""Single versioned source of truth for first-wave vehicle skeletons, pivots, masks and hitboxes.

TR1 coordinate system: +X right (UK RHD), +Y down (0 = tyre ground contact), +Z forward.
All depth-first bone orders, pivots, open angles and part specs match docs/VEHICLES.md Section 8.3
and src/vehicle_def.cpp (VehicleDef::body_bone_mask).
"""
from __future__ import annotations

from dataclasses import dataclass, field
import math
from typing import Dict, List, Optional, Sequence, Tuple

import numpy as np

MANIFEST_VERSION = 1
ENV_DDS_ID = 1500


@dataclass(frozen=True)
class BoneSpec:
    index: int
    name: str
    parent: int
    pivot: Tuple[int, int, int]
    kind: str
    zone: str = 'front'
    hp: float = 0.0
    part_slot: str = ''
    open_axis: Optional[Tuple[float, float, float]] = None
    open_deg: float = 0.0
    tip_point: Optional[Tuple[float, float, float]] = None
    hitbox: Optional[Tuple[Tuple[float, float, float], Tuple[float, float, float]]] = None
    is_light: bool = False
    empty_in_trm: bool = False


@dataclass(frozen=True)
class LiverySpec:
    id: str
    name: str
    paint: Tuple[int, int, int]
    roof_paint: Optional[Tuple[int, int, int]] = None
    rim_paint: Optional[Tuple[int, int, int]] = None
    show_extra: bool = False


@dataclass(frozen=True)
class VehicleRigSpec:
    id: str
    display_name: str
    trm_name: str
    slot: int
    map_slot_name: str
    wreck_id: str
    wreck_trm_name: str
    wreck_slot: int
    wreck_map_slot_name: str
    length: int
    front: int
    rear: int
    width: int
    half_width: int
    height: int
    wheelbase: int
    axle: int
    track: int
    half_track: int
    tyre_radius: int
    rim_radius: int
    tex_ids: Dict[str, int]
    hero_paint: Tuple[int, int, int]
    hero_roof_paint: Tuple[int, int, int]
    tri_budget: Tuple[int, int]
    classic_tri_max: int
    wreck_tri_budget: Tuple[int, int]
    wreck_classic_tri_max: int
    bones: Tuple[BoneSpec, ...]
    expected_flags: Tuple[int, ...]
    liveries: Tuple[LiverySpec, ...]
    steering_axis: Tuple[float, float, float]
    engine_pos: Tuple[int, int, int]
    fuel_pos: Tuple[int, int, int]
    seat_pos: Tuple[int, int, int]
    entry_x: int
    entry_z: int
    is_taxi_variant: bool = False


def tr1_rotation(angles_deg: Sequence[float]) -> np.ndarray:
    """TR1 rotation matrix R = Ry(y) @ Rx(x) @ Rz(z), matching npcanim.rotation.

    Positive RotX moves +Z toward -Y (upward). Positive RotY moves +Z toward +X (right)
    and -Z toward -X (left).
    """
    rx, ry, rz = (math.radians(a) for a in angles_deg)
    cx, sx = math.cos(rx), math.sin(rx)
    cy, sy = math.cos(ry), math.sin(ry)
    cz, sz = math.cos(rz), math.sin(rz)
    Ry = np.array([[cy, 0.0, sy], [0.0, 1.0, 0.0], [-sy, 0.0, cy]])
    Rx = np.array([[1.0, 0.0, 0.0], [0.0, cx, -sx], [0.0, sx, cx]])
    Rz = np.array([[cz, -sz, 0.0], [sz, cz, 0.0], [0.0, 0.0, 1.0]])
    return Ry @ Rx @ Rz


def derive_meshtree_flags(parents: Sequence[int]) -> List[int]:
    """Derive TR1 linear meshtree stack flags (1=pop, 2=push, 3=pop+push, 0=continue).

    Requires strict depth-first preorder: every subtree is contiguous and parents[0] == -1.
    """
    n = len(parents)
    if n < 1 or parents[0] != -1:
        raise ValueError('parents[0] must be -1')
    children: List[List[int]] = [[] for _ in range(n)]
    for i in range(1, n):
        p = parents[i]
        if not (0 <= p < i):
            raise ValueError(f'bone {i} has invalid parent {p}')
        children[p].append(i)

    # Verify strict depth-first preorder by traversing children in index order.
    order: List[int] = []

    def dfs(u: int) -> None:
        order.append(u)
        for v in children[u]:
            dfs(v)

    dfs(0)
    if order != list(range(n)):
        raise ValueError(f'non-depth-first bone order: expected {order}, got {list(range(n))}')

    flags: List[int] = []
    # Track remaining unvisited siblings for each ancestor currently pushed onto the TR1 stack.
    stack_parents: List[int] = []
    cur = 0
    for k in range(1, n):
        p = parents[k]
        # Does p have any later child after k?
        siblings = children[p]
        has_more_siblings = siblings[-1] > k
        fl = 0
        if p != cur:
            if not stack_parents or stack_parents[-1] != p:
                raise ValueError(f'stack mismatch at bone {k}: need parent {p}, stack={stack_parents}')
            stack_parents.pop()
            fl |= 1
        if has_more_siblings:
            stack_parents.append(p)
            fl |= 2
        flags.append(fl)
        cur = k
    if stack_parents:
        raise ValueError(f'unbalanced TR1 meshtree stack at end: {stack_parents}')
    return flags


def build_meshtree_words(bones: Sequence[BoneSpec]) -> List[int]:
    """Emit flat int32 TR1 meshtree words: 4 ints (flags, dx, dy, dz) for bones 1..N-1."""
    parents = [b.parent for b in bones]
    flags = derive_meshtree_flags(parents)
    words: List[int] = []
    for k in range(1, len(bones)):
        b = bones[k]
        p = bones[b.parent]
        dx = int(round(b.pivot[0] - p.pivot[0]))
        dy = int(round(b.pivot[1] - p.pivot[1]))
        dz = int(round(b.pivot[2] - p.pivot[2]))
        words.extend([flags[k - 1], dx, dy, dz])
    return words


def replay_tr1_meshtree(
    tree_words: Sequence[int],
    n_bones: int,
    angles: Optional[Sequence[Sequence[float]]] = None,
    root_offset: Sequence[float] = (0.0, 0.0, 0.0),
) -> Tuple[List[int], List[np.ndarray], List[np.ndarray]]:
    """Replay TR1's exact bone-stack traversal (matching npcanim.matrices & game_tr1.h).

    Returns (parents, world_positions, world_rotations).
    """
    if len(tree_words) != 4 * (n_bones - 1):
        raise ValueError(f'expected {4 * (n_bones - 1)} tree words, got {len(tree_words)}')
    if angles is None:
        angles = [(0.0, 0.0, 0.0)] * n_bones

    parents = [-1]
    pos = np.array(root_offset, dtype=float)
    rot = tr1_rotation(angles[0])
    positions = [pos.copy()]
    rotations = [rot.copy()]
    stack: List[Tuple[int, np.ndarray, np.ndarray]] = []
    cur_parent = 0

    for k in range(1, n_bones):
        fl, dx, dy, dz = tree_words[(k - 1) * 4:k * 4]
        if fl & 1:
            if not stack:
                raise ValueError(f'TR1 meshtree stack underflow at bone {k}')
            cur_parent, pos, rot = stack.pop()
        if fl & 2:
            stack.append((cur_parent, pos.copy(), rot.copy()))
        parents.append(cur_parent)
        pos = pos + rot @ np.array([dx, dy, dz], dtype=float)
        rot = rot @ tr1_rotation(angles[k])
        positions.append(pos.copy())
        rotations.append(rot.copy())
        cur_parent = k

    if stack:
        raise ValueError(f'TR1 meshtree stack not empty after replay ({len(stack)} entries left)')
    return parents, positions, rotations


def body_bone_mask(spec: VehicleRigSpec) -> int:
    """Compute exact uint32 body_bone_mask matching src/vehicle_def.cpp:910-945."""
    mask = 1  # bit 0 chassis
    add_kinds = {'door', 'bonnet', 'boot', 'bumper', 'wing', 'roof_extra', 'spare_wheel', 'roof_rack'}
    remove_kinds = {'steering', 'rim', 'tyre', 'door_glass', 'glass_front', 'glass_front_cracked', 'glass_rear', 'light'}
    for b in spec.bones:
        if b.kind in add_kinds and not b.empty_in_trm:
            mask |= (1 << b.index)
    for b in spec.bones:
        if b.kind in remove_kinds or b.is_light:
            if b.index > 0:
                mask &= ~(1 << b.index)
    mask |= 1
    return mask & 0xFFFFFFFF


def part_hitboxes(spec: VehicleRigSpec) -> Dict[str, Dict[str, object]]:
    """Export gunfire / collision hitboxes keyed by bone name."""
    out: Dict[str, Dict[str, object]] = {}
    for b in spec.bones:
        if b.hitbox is not None and not b.empty_in_trm:
            lo, hi = b.hitbox
            out[b.name] = {
                'bone': b.index,
                'parent': b.parent,
                'kind': b.kind,
                'zone': b.zone,
                'part_slot': b.part_slot,
                'hp': b.hp,
                'min': [round(float(v), 1) for v in lo],
                'max': [round(float(v), 1) for v in hi],
                'pivot': list(b.pivot),
            }
    return out


# ---------------------------------------------------------------------------
# 1. Wendover 2000 & Westborough Hackney Taxi (32 depth-first bones)
# ---------------------------------------------------------------------------

def _wendover_bones(taxi: bool) -> Tuple[BoneSpec, ...]:
    return (
        BoneSpec(0, 'chassis', -1, (0, 0, 0), 'chassis', 'front', 180, 'Engine',
                 hitbox=((-360, -570, -900), (360, -70, 885))),
        BoneSpec(1, 'steering', 0, (160, -355, 195), 'steering', 'front', 120, 'Steering'),
        BoneSpec(2, 'rim_fl', 0, (-298, -134, 560), 'rim', 'fl', 130, 'SuspFL',
                 hitbox=((-345, -226, 466), (-250, -42, 654))),
        BoneSpec(3, 'tyre_fl', 2, (-298, -134, 560), 'tyre', 'fl', 50, 'TyreFL',
                 hitbox=((-350, -268, 426), (-245, 0, 694))),
        BoneSpec(4, 'rim_fr', 0, (298, -134, 560), 'rim', 'fr', 130, 'SuspFR',
                 hitbox=((250, -226, 466), (345, -42, 654))),
        BoneSpec(5, 'tyre_fr', 4, (298, -134, 560), 'tyre', 'fr', 50, 'TyreFR',
                 hitbox=((245, -268, 426), (350, 0, 694))),
        BoneSpec(6, 'rim_rl', 0, (-298, -134, -560), 'rim', 'rl', 130, 'SuspRL',
                 hitbox=((-345, -226, -654), (-250, -42, -466))),
        BoneSpec(7, 'tyre_rl', 6, (-298, -134, -560), 'tyre', 'rl', 50, 'TyreRL',
                 hitbox=((-350, -268, -694), (-245, 0, -426))),
        BoneSpec(8, 'rim_rr', 0, (298, -134, -560), 'rim', 'rr', 130, 'SuspRR',
                 hitbox=((250, -226, -654), (345, -42, -466))),
        BoneSpec(9, 'tyre_rr', 8, (298, -134, -560), 'tyre', 'rr', 50, 'TyreRR',
                 hitbox=((245, -268, -694), (350, 0, -426))),
        BoneSpec(10, 'door_fl', 0, (-326, -280, 345), 'door', 'fl', 110, 'DoorFL',
                 open_axis=(0, 1, 0), open_deg=65.0, tip_point=(-326, -280, -90),
                 hitbox=((-342, -555, -95), (-290, -75, 345))),
        BoneSpec(11, 'glass_door_fl', 10, (-296, -455, 90), 'door_glass', 'fl', 35, 'GlassDoorFL',
                 hitbox=((-320, -545, -75), (-245, -365, 290))),
        BoneSpec(12, 'door_fr', 0, (326, -280, 345), 'door', 'fr', 110, 'DoorFR',
                 open_axis=(0, 1, 0), open_deg=-65.0, tip_point=(326, -280, -90),
                 hitbox=((290, -555, -95), (342, -75, 345))),
        BoneSpec(13, 'glass_door_fr', 12, (296, -455, 90), 'door_glass', 'fr', 35, 'GlassDoorFR',
                 hitbox=((245, -545, -75), (320, -365, 290))),
        BoneSpec(14, 'door_rl', 0, (-326, -280, -90), 'door', 'rl', 105, 'DoorRL',
                 open_axis=(0, 1, 0), open_deg=62.0, tip_point=(-326, -280, -402),
                 hitbox=((-342, -555, -412), (-290, -75, -90))),
        BoneSpec(15, 'glass_door_rl', 14, (-296, -455, -245), 'door_glass', 'rl', 35, 'GlassDoorRL',
                 hitbox=((-320, -545, -395), (-245, -365, -105))),
        BoneSpec(16, 'door_rr', 0, (326, -280, -90), 'door', 'rr', 105, 'DoorRR',
                 open_axis=(0, 1, 0), open_deg=-62.0, tip_point=(326, -280, -402),
                 hitbox=((290, -555, -412), (342, -75, -90))),
        BoneSpec(17, 'glass_door_rr', 16, (296, -455, -245), 'door_glass', 'rr', 35, 'GlassDoorRR',
                 hitbox=((245, -545, -395), (320, -365, -105))),
        BoneSpec(18, 'bonnet', 0, (0, -392, 365), 'bonnet', 'front', 110, 'Bonnet',
                 open_axis=(1, 0, 0), open_deg=48.0, tip_point=(0, -315, 865),
                 hitbox=((-305, -405, 365), (305, -305, 875))),
        BoneSpec(19, 'boot', 0, (0, -408, -625), 'boot', 'rear', 110, 'Boot',
                 open_axis=(1, 0, 0), open_deg=-58.0, tip_point=(0, -370, -905),
                 hitbox=((-305, -415, -910), (305, -240, -620))),
        BoneSpec(20, 'bumper_f', 0, (0, -165, 845), 'bumper', 'front', 120, 'BumperF',
                 hitbox=((-355, -245, 745), (355, -75, 905))),
        BoneSpec(21, 'bumper_r', 0, (0, -175, -860), 'bumper', 'rear', 120, 'BumperR',
                 hitbox=((-355, -260, -920), (355, -85, -755))),
        BoneSpec(22, 'wing_fl', 0, (-342, -280, 610), 'wing', 'fl', 100, 'WingFL',
                 hitbox=((-355, -395, 345), (-265, -85, 860))),
        BoneSpec(23, 'wing_fr', 0, (342, -280, 610), 'wing', 'fr', 100, 'WingFR',
                 hitbox=((265, -395, 345), (355, -85, 860))),
        BoneSpec(24, 'glass_front', 0, (0, -478, 225), 'glass_front', 'front', 60, 'GlassFront',
                 hitbox=((-300, -555, 75), (300, -390, 365))),
        BoneSpec(25, 'glass_front_cracked', 0, (0, -478, 225), 'glass_front_cracked', 'front', 60, 'GlassFront'),
        BoneSpec(26, 'glass_rear', 0, (0, -482, -460), 'glass_rear', 'rear', 45, 'GlassRear',
                 hitbox=((-295, -555, -620), (295, -400, -310))),
        BoneSpec(27, 'light_fl', 0, (-255, -282, 875), 'light', 'fl', 40, 'LightFL', is_light=True,
                 hitbox=((-340, -325, 815), (-145, -245, 895))),
        BoneSpec(28, 'light_fr', 0, (255, -282, 875), 'light', 'fr', 40, 'LightFR', is_light=True,
                 hitbox=((145, -325, 815), (340, -245, 895))),
        BoneSpec(29, 'light_rl', 0, (-262, -312, -895), 'light', 'rl', 40, 'LightRL', is_light=True,
                 hitbox=((-345, -365, -915), (-140, -265, -825))),
        BoneSpec(30, 'light_rr', 0, (262, -312, -895), 'light', 'rr', 40, 'LightRR', is_light=True,
                 hitbox=((140, -365, -915), (345, -265, -825))),
        BoneSpec(31, 'roof_extra', 0, (0, -585, 45), 'roof_extra', 'roof', 50, 'RoofExtra',
                 is_light=taxi, empty_in_trm=not taxi,
                 hitbox=((-120, -630, -10), (120, -555, 100)) if taxi else None),
    )


WENDOVER_FLAGS = (
    2, 3, 0, 3, 0, 3, 0, 3, 0,
    3, 0, 3, 0, 3, 0, 3, 0,
    3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 1,
)

WENDOVER_TEX = {
    'env': 1500, 'body': 1501, 'wheel': 1502, 'glass_lights': 1503, 'interior': 1504, 'damage': 1505,
}

WENDOVER_SALOON = VehicleRigSpec(
    id='wendover',
    display_name='Wendover 2000',
    trm_name='WBSALOON',
    slot=139,
    map_slot_name='KEY_HOLE3',
    wreck_id='wendover_wreck',
    wreck_trm_name='WBSALOON_WRECK',
    wreck_slot=58,
    wreck_map_slot_name='DOOR_TYPE2',
    length=1820, front=900, rear=920, width=716, half_width=358, height=562,
    wheelbase=1120, axle=560, track=596, half_track=298, tyre_radius=134, rim_radius=92,
    tex_ids=WENDOVER_TEX,
    hero_paint=(38, 52, 78),
    hero_roof_paint=(222, 212, 178),  # Q1 baked cream so WBCAB looks right with rock=0; WBSALOON roof uses Q0
    tri_budget=(10000, 22000),
    classic_tri_max=1600,
    wreck_tri_budget=(4000, 6500),
    wreck_classic_tri_max=800,
    bones=_wendover_bones(taxi=False),
    expected_flags=WENDOVER_FLAGS,
    liveries=(
        LiverySpec('navy', 'Midnight Navy', (34, 52, 84)),
        LiverySpec('moss', 'Moss Green', (42, 74, 52)),
        LiverySpec('claret', 'Claret Burgundy', (108, 32, 42)),
        LiverySpec('pewter', 'Pewter Silver', (164, 170, 176)),
        LiverySpec('cream', 'Old English Cream', (214, 206, 184)),
        LiverySpec('hackney', 'Hackney Black & Cream', (26, 28, 32), (222, 212, 178), (38, 40, 44), True),
    ),
    steering_axis=(0.0, -0.45, 0.89),
    engine_pos=(0, -270, 630),
    fuel_pos=(0, -220, -660),
    seat_pos=(168, -250, 85),
    entry_x=788,
    entry_z=102,
    is_taxi_variant=False,
)

WENDOVER_TAXI = VehicleRigSpec(
    id='wendover_taxi',
    display_name='Westborough Hackney Cab',
    trm_name='WBCAB',
    slot=137,
    map_slot_name='KEY_HOLE1',
    wreck_id='wendover_wreck',
    wreck_trm_name='WBSALOON_WRECK',
    wreck_slot=58,
    wreck_map_slot_name='DOOR_TYPE2',
    length=1820, front=900, rear=920, width=716, half_width=358, height=562,
    wheelbase=1120, axle=560, track=596, half_track=298, tyre_radius=134, rim_radius=92,
    tex_ids=WENDOVER_TEX,
    hero_paint=(26, 28, 32),
    hero_roof_paint=(222, 212, 178),
    tri_budget=(10000, 22000),
    classic_tri_max=1600,
    wreck_tri_budget=(4000, 6500),
    wreck_classic_tri_max=800,
    bones=_wendover_bones(taxi=True),
    expected_flags=WENDOVER_FLAGS,
    liveries=(
        LiverySpec('hackney', 'Hackney Black & Cream', (26, 28, 32), (222, 212, 178), (38, 40, 44), True),
    ),
    steering_axis=(0.0, -0.45, 0.89),
    engine_pos=(0, -270, 630),
    fuel_pos=(0, -220, -660),
    seat_pos=(168, -250, 85),
    entry_x=798,
    entry_z=108,
    is_taxi_variant=True,
)


# ---------------------------------------------------------------------------
# 2. Moorland 90 v2 (29 depth-first bones: spare_wheel=17 child of boot=15, roof_rack=28 child of 0)
# ---------------------------------------------------------------------------

MOORLAND_BONES = (
    BoneSpec(0, 'chassis', -1, (0, 0, 0), 'chassis', 'front', 280, 'Engine',
             hitbox=((-410, -895, -755), (410, -165, 805))),
    BoneSpec(1, 'steering', 0, (180, -565, 165), 'steering', 'front', 200, 'Steering'),
    BoneSpec(2, 'rim_fl', 0, (-338, -182, 530), 'rim', 'fl', 240, 'SuspFL',
             hitbox=((-415, -296, 416), (-260, -68, 644))),
    BoneSpec(3, 'tyre_fl', 2, (-338, -182, 530), 'tyre', 'fl', 85, 'TyreFL',
             hitbox=((-425, -364, 348), (-248, 0, 712))),
    BoneSpec(4, 'rim_fr', 0, (338, -182, 530), 'rim', 'fr', 240, 'SuspFR',
             hitbox=((260, -296, 416), (415, -68, 644))),
    BoneSpec(5, 'tyre_fr', 4, (338, -182, 530), 'tyre', 'fr', 85, 'TyreFR',
             hitbox=((248, -364, 348), (425, 0, 712))),
    BoneSpec(6, 'rim_rl', 0, (-338, -182, -530), 'rim', 'rl', 240, 'SuspRL',
             hitbox=((-415, -296, -644), (-260, -68, -416))),
    BoneSpec(7, 'tyre_rl', 6, (-338, -182, -530), 'tyre', 'rl', 85, 'TyreRL',
             hitbox=((-425, -364, -712), (-248, 0, -348))),
    BoneSpec(8, 'rim_rr', 0, (338, -182, -530), 'rim', 'rr', 240, 'SuspRR',
             hitbox=((260, -296, -644), (415, -68, -416))),
    BoneSpec(9, 'tyre_rr', 8, (338, -182, -530), 'tyre', 'rr', 85, 'TyreRR',
             hitbox=((248, -364, -712), (425, 0, -348))),
    BoneSpec(10, 'door_fl', 0, (-376, -455, 290), 'door', 'fl', 160, 'DoorFL',
             open_axis=(0, 1, 0), open_deg=70.0, tip_point=(-376, -455, -130),
             hitbox=((-405, -860, -140), (-340, -170, 295))),
    BoneSpec(11, 'glass_door_fl', 10, (-364, -710, 75), 'door_glass', 'fl', 45, 'GlassDoorFL',
             hitbox=((-382, -845, -120), (-335, -565, 255))),
    BoneSpec(12, 'door_fr', 0, (376, -455, 290), 'door', 'fr', 160, 'DoorFR',
             open_axis=(0, 1, 0), open_deg=-70.0, tip_point=(376, -455, -130),
             hitbox=((340, -860, -140), (405, -170, 295))),
    BoneSpec(13, 'glass_door_fr', 12, (364, -710, 75), 'door_glass', 'fr', 45, 'GlassDoorFR',
             hitbox=((335, -845, -120), (382, -565, 255))),
    BoneSpec(14, 'bonnet', 0, (0, -575, 315), 'bonnet', 'front', 160, 'Bonnet',
             open_axis=(1, 0, 0), open_deg=50.0, tip_point=(0, -530, 775),
             hitbox=((-255, -605, 315), (255, -510, 785))),
    BoneSpec(15, 'boot', 0, (-225, -490, -745), 'boot', 'rear', 170, 'Boot',
             open_axis=(0, 1, 0), open_deg=85.0, tip_point=(225, -490, -745),
             hitbox=((-230, -845, -765), (230, -230, -715))),
    BoneSpec(16, 'glass_rear', 15, (0, -725, -746), 'glass_rear', 'rear', 55, 'GlassRear',
             hitbox=((-195, -825, -760), (195, -595, -725))),
    BoneSpec(17, 'spare_wheel', 15, (0, -490, -830), 'spare_wheel', 'rear', 95, 'RoofExtra',
             hitbox=((-180, -670, -910), (180, -310, -750))),
    BoneSpec(18, 'bumper_f', 0, (0, -275, 805), 'bumper', 'front', 220, 'BumperF',
             hitbox=((-415, -415, 755), (415, -180, 855))),
    BoneSpec(19, 'bumper_r', 0, (0, -250, -755), 'bumper', 'rear', 200, 'BumperR',
             hitbox=((-405, -295, -795), (405, -175, -710))),
    BoneSpec(20, 'wing_fl', 0, (-380, -430, 540), 'wing', 'fl', 150, 'WingFL',
             hitbox=((-415, -575, 290), (-235, -210, 795))),
    BoneSpec(21, 'wing_fr', 0, (380, -430, 540), 'wing', 'fr', 150, 'WingFR',
             hitbox=((235, -575, 290), (415, -210, 795))),
    BoneSpec(22, 'glass_front', 0, (0, -730, 215), 'glass_front', 'front', 80, 'GlassFront',
             hitbox=((-330, -855, 115), (330, -575, 315))),
    BoneSpec(23, 'glass_front_cracked', 0, (0, -730, 215), 'glass_front_cracked', 'front', 80, 'GlassFront'),
    BoneSpec(24, 'light_fl', 0, (-278, -455, 795), 'light', 'fl', 60, 'LightFL', is_light=True,
             hitbox=((-365, -515, 775), (-185, -395, 815))),
    BoneSpec(25, 'light_fr', 0, (278, -455, 795), 'light', 'fr', 60, 'LightFR', is_light=True,
             hitbox=((185, -515, 775), (365, -395, 815))),
    BoneSpec(26, 'light_rl', 0, (-320, -405, -750), 'light', 'rl', 60, 'LightRL', is_light=True,
             hitbox=((-370, -505, -770), (-260, -295, -730))),
    BoneSpec(27, 'light_rr', 0, (320, -405, -750), 'light', 'rr', 60, 'LightRR', is_light=True,
             hitbox=((260, -505, -770), (370, -295, -730))),
    BoneSpec(28, 'roof_rack', 0, (0, -920, -320), 'roof_rack', 'roof', 90, 'RoofExtra',
             hitbox=((-340, -955, -740), (340, -865, 115))),
)

MOORLAND_FLAGS = (
    2, 3, 0, 3, 0, 3, 0, 3, 0,
    3, 0, 3, 0,
    3, 3, 2, 1,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1,
)

MOORLAND_TEX = {
    'env': 1500, 'body': 1506, 'wheel': 1507, 'glass_lights': 1508, 'interior': 1509, 'damage': 1510,
}

MOORLAND90 = VehicleRigSpec(
    id='moorland90',
    display_name='Moorland 90',
    trm_name='WB90',
    slot=140,
    map_slot_name='KEY_HOLE4',
    wreck_id='moorland90_wreck',
    wreck_trm_name='WB90_WRECK',
    wreck_slot=59,
    wreck_map_slot_name='DOOR_TYPE3',
    length=1760, front=850, rear=910, width=864, half_width=432, height=950,
    wheelbase=1060, axle=530, track=676, half_track=338, tyre_radius=182, rim_radius=116,
    tex_ids=MOORLAND_TEX,
    hero_paint=(68, 96, 66),       # Round 2 Heritage Estate Green (matches L1 concept painted RGB)
    hero_roof_paint=(68, 96, 66),  # Round 2 solid Estate Green flat roof (Coastguard Navy tints pale stone-grey)
    tri_budget=(16000, 26000),
    classic_tri_max=2200,
    wreck_tri_budget=(4000, 6500),
    wreck_classic_tri_max=800,
    bones=MOORLAND_BONES,
    expected_flags=MOORLAND_FLAGS,
    liveries=(
        LiverySpec('estate_green', 'Heritage Estate Green', (68, 96, 66), (68, 96, 66), None, True),
        LiverySpec('limestone', 'Limestone Sand', (196, 184, 152), (196, 184, 152), None, True),
        LiverySpec('slate', 'Moor Slate Grey', (78, 86, 94), (58, 64, 70), None, True),
        LiverySpec('coastguard_navy', 'Coastguard Navy', (36, 60, 92), (218, 218, 212), None, True),
    ),
    steering_axis=(0.0, -0.58, 0.81),
    engine_pos=(0, -360, 560),
    fuel_pos=(0, -260, -620),
    seat_pos=(185, -375, 18),
    entry_x=813,
    entry_z=0,
)


# ---------------------------------------------------------------------------
# 3. Aldwych GT & Aldwych Special (28 depth-first bones: glass_rear=16 child of boot=15)
# ---------------------------------------------------------------------------

ALDWYCH_BONES = (
    BoneSpec(0, 'chassis', -1, (0, 0, 0), 'chassis', 'front', 160, 'Engine',
             hitbox=((-424, -550, -890), (424, -52, 890))),
    BoneSpec(1, 'steering', 0, (172, -335, 110), 'steering', 'front', 105, 'Steering'),
    BoneSpec(2, 'rim_fl', 0, (-355, -148, 530), 'rim', 'fl', 110, 'SuspFL',
             hitbox=((-422, -254, 424), (-285, -42, 636))),
    BoneSpec(3, 'tyre_fl', 2, (-355, -148, 530), 'tyre', 'fl', 45, 'TyreFL',
             hitbox=((-428, -296, 382), (-275, 0, 678))),
    BoneSpec(4, 'rim_fr', 0, (355, -148, 530), 'rim', 'fr', 110, 'SuspFR',
             hitbox=((285, -254, 424), (422, -42, 636))),
    BoneSpec(5, 'tyre_fr', 4, (355, -148, 530), 'tyre', 'fr', 45, 'TyreFR',
             hitbox=((275, -296, 382), (428, 0, 678))),
    BoneSpec(6, 'rim_rl', 0, (-355, -148, -530), 'rim', 'rl', 110, 'SuspRL',
             hitbox=((-428, -254, -636), (-275, -42, -424))),
    BoneSpec(7, 'tyre_rl', 6, (-355, -148, -530), 'tyre', 'rl', 45, 'TyreRL',
             hitbox=((-436, -296, -678), (-265, 0, -382))),
    BoneSpec(8, 'rim_rr', 0, (355, -148, -530), 'rim', 'rr', 110, 'SuspRR',
             hitbox=((275, -254, -636), (428, -42, -424))),
    BoneSpec(9, 'tyre_rr', 8, (355, -148, -530), 'tyre', 'rr', 45, 'TyreRR',
             hitbox=((265, -296, -678), (436, 0, -382))),
    BoneSpec(10, 'door_fl', 0, (-408, -280, 265), 'door', 'fl', 90, 'DoorFL',
             open_axis=(0, 1, 0), open_deg=62.0, tip_point=(-408, -280, -245),
             hitbox=((-425, -395, -255), (-350, -58, 268))),
    BoneSpec(11, 'glass_door_fl', 10, (-355, -455, -25), 'door_glass', 'fl', 35, 'GlassDoorFL',
             hitbox=((-395, -535, -240), (-265, -355, 225))),
    BoneSpec(12, 'door_fr', 0, (408, -280, 265), 'door', 'fr', 90, 'DoorFR',
             open_axis=(0, 1, 0), open_deg=-62.0, tip_point=(408, -280, -245),
             hitbox=((350, -395, -255), (425, -58, 268))),
    BoneSpec(13, 'glass_door_fr', 12, (355, -455, -25), 'door_glass', 'fr', 35, 'GlassDoorFR',
             hitbox=((265, -535, -240), (395, -355, 225))),
    BoneSpec(14, 'bonnet', 0, (0, -378, 295), 'bonnet', 'front', 90, 'Bonnet',
             open_axis=(1, 0, 0), open_deg=45.0, tip_point=(0, -240, 845),
             hitbox=((-315, -388, 295), (315, -225, 860))),
    BoneSpec(15, 'boot', 0, (0, -525, -320), 'boot', 'rear', 90, 'Boot',
             open_axis=(1, 0, 0), open_deg=-60.0, tip_point=(0, -390, -845),
             hitbox=((-325, -535, -855), (325, -370, -320))),
    BoneSpec(16, 'glass_rear', 15, (0, -458, -560), 'glass_rear', 'rear', 50, 'GlassRear',
             hitbox=((-270, -525, -775), (270, -385, -330))),
    BoneSpec(17, 'bumper_f', 0, (0, -155, 835), 'bumper', 'front', 95, 'BumperF',
             hitbox=((-425, -250, 710), (425, -52, 895))),
    BoneSpec(18, 'bumper_r', 0, (0, -175, -845), 'bumper', 'rear', 95, 'BumperR',
             hitbox=((-426, -275, -895), (426, -60, -720))),
    BoneSpec(19, 'wing_fl', 0, (-408, -260, 545), 'wing', 'fl', 85, 'WingFL',
             hitbox=((-426, -380, 265), (-290, -60, 855))),
    BoneSpec(20, 'wing_fr', 0, (408, -260, 545), 'wing', 'fr', 85, 'WingFR',
             hitbox=((290, -380, 265), (426, -60, 855))),
    BoneSpec(21, 'glass_front', 0, (0, -460, 140), 'glass_front', 'front', 55, 'GlassFront',
             hitbox=((-335, -540, -65), (335, -365, 295))),
    BoneSpec(22, 'glass_front_cracked', 0, (0, -460, 140), 'glass_front_cracked', 'front', 55, 'GlassFront'),
    BoneSpec(23, 'light_fl', 0, (-300, -280, 760), 'light', 'fl', 35, 'LightFL', is_light=True,
             hitbox=((-395, -340, 645), (-200, -215, 860))),
    BoneSpec(24, 'light_fr', 0, (300, -280, 760), 'light', 'fr', 35, 'LightFR', is_light=True,
             hitbox=((200, -340, 645), (395, -215, 860))),
    BoneSpec(25, 'light_rl', 0, (-280, -320, -878), 'light', 'rl', 35, 'LightRL', is_light=True,
             hitbox=((-380, -368, -895), (-165, -275, -840))),
    BoneSpec(26, 'light_rr', 0, (280, -320, -878), 'light', 'rr', 35, 'LightRR', is_light=True,
             hitbox=((165, -368, -895), (380, -275, -840))),
    BoneSpec(27, 'roof_extra', 0, (0, -490, -825), 'roof_extra', 'roof', 45, 'RoofExtra',
             hitbox=((-395, -545, -900), (395, -395, -755))),
)

ALDWYCH_FLAGS = (
    2, 3, 0, 3, 0, 3, 0, 3, 0,
    3, 0, 3, 0,
    3, 3, 0,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1,
)

ALDWYCH_TEX = {
    'env': 1500, 'body': 1511, 'wheel': 1512, 'glass_lights': 1513, 'interior': 1514, 'damage': 1515,
}

ALDWYCH_GT = VehicleRigSpec(
    id='aldwych_gt',
    display_name='Aldwych GT',
    trm_name='ALDWYCHGT',
    slot=119,
    map_slot_name='PUZZLE_HOLE2',
    wreck_id='aldwych_gt_wreck',
    wreck_trm_name='ALDWYCHGT_WRECK',
    wreck_slot=60,
    wreck_map_slot_name='DOOR_TYPE4',
    length=1790, front=895, rear=895, width=856, half_width=428, height=548,
    wheelbase=1060, axle=530, track=710, half_track=355, tyre_radius=148, rim_radius=106,
    tex_ids=ALDWYCH_TEX,
    hero_paint=(30, 44, 80),
    hero_roof_paint=(30, 44, 80),  # Q1 baked hero blue (invisible stripes on GT; gold on Special via uVehRoofTint)
    tri_budget=(18000, 28000),
    classic_tri_max=2200,
    wreck_tri_budget=(4000, 6500),
    wreck_classic_tri_max=800,
    bones=ALDWYCH_BONES,
    expected_flags=ALDWYCH_FLAGS,
    liveries=(
        LiverySpec('midnight', 'Metallic Midnight Blue', (28, 48, 92), (28, 48, 92), None, False),
        LiverySpec('signal_red', 'Signal Red', (178, 28, 32), (178, 28, 32), None, False),
        LiverySpec('champagne', 'Champagne Silver', (192, 186, 172), (192, 186, 172), None, False),
        LiverySpec('night_meet_gold', 'Night Meet Green & Gold', (18, 76, 46), (212, 174, 68), (206, 168, 72), True),
    ),
    steering_axis=(0.0, -0.34, 0.94),
    engine_pos=(0, -220, 580),
    fuel_pos=(0, -210, -610),
    seat_pos=(175, -205, 15),
    entry_x=805,
    entry_z=30,
)


ALL_SPECS: Tuple[VehicleRigSpec, ...] = (WENDOVER_SALOON, WENDOVER_TAXI, MOORLAND90, ALDWYCH_GT)
UNIQUE_WRECK_SPECS: Tuple[VehicleRigSpec, ...] = (WENDOVER_SALOON, MOORLAND90, ALDWYCH_GT)
SPEC_BY_ID: Dict[str, VehicleRigSpec] = {s.id: s for s in ALL_SPECS}


def verify_spec(spec: VehicleRigSpec) -> None:
    """Assert depth-first stack flags, TR1 replay, swept opening tips, and body_bone_mask."""
    n = len(spec.bones)
    assert 1 <= n <= 32, (spec.id, n)
    for idx, b in enumerate(spec.bones):
        assert b.index == idx, (spec.id, idx, b)

    # 1. Derive stack flags and match exact specification.
    parents = [b.parent for b in spec.bones]
    flags = tuple(derive_meshtree_flags(parents))
    assert flags == spec.expected_flags, (spec.id, flags, spec.expected_flags)

    # 2. Replay TR1 meshtree at bind pose and verify exact pivots.
    words = build_meshtree_words(spec.bones)
    r_parents, r_pos, _ = replay_tr1_meshtree(words, n)
    assert r_parents == parents, (spec.id, r_parents, parents)
    for b, p in zip(spec.bones, r_pos):
        err = float(np.linalg.norm(p - np.array(b.pivot, float)))
        assert err < 1e-6, (spec.id, b.name, p, b.pivot)

    # 3. Rotation sign & swept-tip assertions for every hinged door, bonnet, boot/tailgate.
    for b in spec.bones:
        if b.open_axis is None or b.tip_point is None:
            continue
        angles = [(0.0, 0.0, 0.0)] * n
        angles[b.index] = (
            b.open_axis[0] * b.open_deg,
            b.open_axis[1] * b.open_deg,
            b.open_axis[2] * b.open_deg,
        )
        _, pos_open, rot_open = replay_tr1_meshtree(words, n, angles)
        local_tip = np.array(b.tip_point, float) - np.array(b.pivot, float)
        tip_open = pos_open[b.index] + rot_open[b.index] @ local_tip
        tip_closed = np.array(b.tip_point, float)
        delta = tip_open - tip_closed

        if b.kind == 'bonnet':
            # Positive RotX must raise front tip (-Y) cleanly.
            assert b.open_deg > 0, (spec.id, b.name, b.open_deg)
            assert delta[1] < -100.0, (spec.id, b.name, 'bonnet tip did not rise', delta)
        elif b.kind == 'boot' and abs(b.open_axis[0]) > 0.5:
            # Negative RotX must raise rear tip (-Y) cleanly.
            assert b.open_deg < 0, (spec.id, b.name, b.open_deg)
            assert delta[1] < -100.0, (spec.id, b.name, 'boot tip did not rise', delta)
        elif b.kind == 'boot' and abs(b.open_axis[1]) > 0.5:
            # Side-hinged left-pillar tailgate swings outward rearward (-Z).
            assert delta[2] < -200.0, (spec.id, b.name, 'tailgate did not swing rearward', delta)
            # Every child of boot (glass_rear=16, spare_wheel=17 on Moorland 90) must move with it!
            for ch in spec.bones:
                if ch.parent == b.index:
                    ch_delta = pos_open[ch.index] - np.array(ch.pivot, float)
                    assert ch_delta[2] < -140.0 and float(np.linalg.norm(ch_delta)) > 180.0, (
                        spec.id, ch.name, 'tailgate child did not swing', ch_delta
                    )
        elif b.kind == 'door':
            # Left doors swing outward (-X), right doors swing outward (+X).
            if b.pivot[0] < 0:
                assert delta[0] < -150.0, (spec.id, b.name, 'left door did not swing left', delta)
            else:
                assert delta[0] > 150.0, (spec.id, b.name, 'right door did not swing right', delta)
            # Child door glass must swing outward together with door.
            for ch in spec.bones:
                if ch.parent == b.index:
                    ch_delta = pos_open[ch.index] - np.array(ch.pivot, float)
                    if b.pivot[0] < 0:
                        assert ch_delta[0] < -80.0, (spec.id, ch.name, ch_delta)
                    else:
                        assert ch_delta[0] > 80.0, (spec.id, ch.name, ch_delta)

    # Extra Moorland 90 check: roof_rack (28) stays stationary when tailgate (15) swings!
    if spec.id == 'moorland90':
        angles = [(0.0, 0.0, 0.0)] * n
        angles[15] = (0.0, 85.0, 0.0)
        _, pos_open, _ = replay_tr1_meshtree(words, n, angles)
        rack_err = float(np.linalg.norm(pos_open[28] - np.array(spec.bones[28].pivot, float)))
        assert rack_err < 1e-6, ('roof_rack moved with tailgate!', rack_err)

    # Extra Aldwych GT check: glass_rear (16) rises with lifting hatch (15)!
    if spec.id == 'aldwych_gt':
        angles = [(0.0, 0.0, 0.0)] * n
        angles[15] = (-60.0, 0.0, 0.0)
        _, pos_open, _ = replay_tr1_meshtree(words, n, angles)
        gl_delta = pos_open[16] - np.array(spec.bones[16].pivot, float)
        assert gl_delta[1] < -150.0, ('aldwych glass_rear did not lift with hatch!', gl_delta)

    # 4. Verify body_bone_mask invariants.
    mask = body_bone_mask(spec)
    assert mask & 1, (spec.id, 'chassis missing from body_bone_mask')
    for b in spec.bones:
        in_mask = bool(mask & (1 << b.index))
        if b.kind in ('steering', 'rim', 'tyre', 'door_glass', 'glass_front', 'glass_front_cracked', 'glass_rear', 'light') or b.is_light:
            assert not in_mask, (spec.id, b.name, 'non-body bone in body_bone_mask')
        elif b.kind in ('chassis', 'door', 'bonnet', 'boot', 'bumper', 'wing', 'spare_wheel', 'roof_rack'):
            assert in_mask, (spec.id, b.name, 'body bone missing from body_bone_mask')

    # 5. Verify hitboxes are well-formed.
    for name, hb in part_hitboxes(spec).items():
        lo, hi = hb['min'], hb['max']
        for axis in range(3):
            assert lo[axis] < hi[axis], (spec.id, name, lo, hi)


def verify_all() -> None:
    for spec in ALL_SPECS:
        verify_spec(spec)
    # Cross-check WBSALOON has bone 31 empty and WBCAB has bone 31 populated.
    assert WENDOVER_SALOON.bones[31].empty_in_trm is True
    assert WENDOVER_TAXI.bones[31].empty_in_trm is False
    # Check unique slots and DDS IDs.
    slots = [s.slot for s in ALL_SPECS] + [s.wreck_slot for s in UNIQUE_WRECK_SPECS]
    assert len(slots) == len(set(slots)), ('duplicate object slots', slots)
    assert all(0 <= s <= 189 for s in slots)
    all_dds = {ENV_DDS_ID}
    for s in UNIQUE_WRECK_SPECS:
        all_dds.update(s.tex_ids.values())
    assert all_dds == set(range(1500, 1516)), sorted(all_dds)


if __name__ == '__main__':
    verify_all()
    for spec in ALL_SPECS:
        print(
            f'{spec.id:14s} slot={spec.slot:3d} wreck={spec.wreck_slot:2d} '
            f'bones={len(spec.bones):2d} mask=0x{body_bone_mask(spec):08X} '
            f'hitboxes={len(part_hitboxes(spec)):2d}'
        )
    print('rig_manifest PASS')
