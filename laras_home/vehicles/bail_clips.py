"""Procedural rig-0 (Lara, 15-joint) MOT1 animation clips for vehicle bail-out, boarding and driving.

Bakes the 8 required MOT1 clips from the target level's own Lara skeleton (rig 0, idle 103):
  - bail.car.right      (62 frames, non-looping): out of the seat, over the shoulder and up on her feet; a take (motions/bail.json)
  - bail.car.left       (62 frames, non-looping): the same to the other side
  - bail.cycle          ( 8 frames, non-looping): quick lateral vault off bicycle
  - bail.roll           (69 frames, non-looping): knocked down by a car, over the shoulder and up again; a take as well
  - moorland.enter.left (36 frames, non-looping): left-door high-sill entry into Moorland 90 RHD cab
  - aldwych.enter.right (34 frames, non-looping): right-door low-roof entry into Aldwych GT bucket seat
  - aldwych.enter.left  (34 frames, non-looping): left-door low-roof entry into Aldwych GT bucket seat
  - aldwych.steer       (17 frames, non-looping): low-slung GT driving pose across steer = -1..+1
"""
from __future__ import annotations

import json
import math
from pathlib import Path
import struct
import sys
from typing import Dict, List, Sequence, Tuple

import numpy as np

HERE = Path(__file__).resolve().parent
if str(HERE.parent) not in sys.path:
    sys.path.insert(0, str(HERE.parent))
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import motion
from cinema_motion import walking
from npcanim import rotation
from posebank import Bank, Skeleton, smooth


LEAPS = HERE.parent/'motions/bail.json'

# Exact required clip table: (name, ticks, loop)
CLIP_SPECS: Tuple[Tuple[str, int, bool], ...] = (
    ('bail.car.right', 62, False),
    ('bail.car.left', 62, False),
    ('bail.cycle', 8, False),
    ('bail.roll', 69, False),
    ('moorland.enter.left', 36, False),
    ('aldwych.enter.right', 34, False),
    ('aldwych.enter.left', 34, False),
    ('aldwych.steer', 17, False),
)

# Lara's 15-joint chains: 0 pelvis, 1..3 left leg, 4..6 right leg, 7 chest, 8..10 right arm, 11..13 left arm, 14 head
LEFT_LEG = (1, 2, 3)
RIGHT_LEG = (4, 5, 6)
RIGHT_ARM = (8, 9, 10)
LEFT_ARM = (11, 12, 13)


def _ease(t: float, a: float, b: float) -> float:
    return smooth((t - a) / max(1e-6, b - a))


def _wheel_grip_target(
    center: np.ndarray,
    axis: Sequence[float],
    radius: float,
    side: int,
    steer_rad: float,
) -> np.ndarray:
    """Compute left (-1) or right (+1) hand grip point on a tilted steering wheel rim."""
    ax = np.asarray(axis, dtype=np.float64)
    ax = ax / max(1e-9, float(np.linalg.norm(ax)))
    right = np.cross(np.array([0.0, -1.0, 0.0]), ax)
    right = right / max(1e-9, float(np.linalg.norm(right)))
    up = np.cross(ax, right)
    up = up / max(1e-9, float(np.linalg.norm(up)))
    # 9-o'clock / 3-o'clock base angle shifted by steering rotation around wheel axis
    base_ang = (math.pi if side < 0 else 0.0) - steer_rad
    return center + radius * (math.cos(base_ang) * right + math.sin(base_ang) * up)


def _pack_bounds(sk: Skeleton, pad: int = 120) -> Tuple[int, int, int, int, int, int]:
    """Compute tight safe int16 bounds enclosing all posed joints."""
    pts = np.array([sk.pos(i) for i in range(len(sk.world))], dtype=np.float64)
    lo = np.floor(pts.min(axis=0)).astype(int) - pad
    hi = np.ceil(pts.max(axis=0)).astype(int) + pad
    lo = np.clip(lo, -32000, 32000)
    hi = np.clip(hi, -32000, 32000)
    return (int(lo[0]), int(hi[0]), int(lo[1]), int(hi[1]), int(lo[2]), int(hi[2]))


def _frame_aldwych_pose(
    sk: Skeleton,
    t: float,
    steer: float,
    entry_side: int,
    seated_only: bool = False,
) -> bytes:
    """Solve one frame of Aldwych GT entry (t in 0..1) or driving (seated_only=True, steer in -1..1)."""
    seat_pelvis = np.array([175.0, -270.0, -15.0], dtype=np.float64)
    wheel_center = np.array([175.0, -350.0, 175.0], dtype=np.float64)
    wheel_axis = (0.0, -0.34, 0.94)
    wheel_r = 72.0

    if seated_only:
        sit = 1.0
        duck = 0.0
        leg_w = {-1: 1.0, 1: 1.0}
        arm_w = {-1: 1.0, 1: 1.0}
        pelvis = seat_pelvis.copy()
        pelvis[0] += steer * 5.0
        yaw_turn = 0.0
        pitch_torso = -14.0
        roll_torso = steer * 4.5
        head_yaw = steer * 9.0
        head_pitch = -4.0
    else:
        s = float(entry_side)  # +1 right door, -1 left door
        stand_pelvis = sk.root + np.array([s * 805.0, 0.0, 30.0], dtype=np.float64)
        sit = _ease(t, 0.20, 0.80)
        duck = math.sin(math.pi * _ease(t, 0.08, 0.72))
        pelvis = stand_pelvis * (1.0 - sit) + seat_pelvis * sit
        # Low-roof crouch arc so head clears the 580-unit roofline cleanly
        pelvis[1] += duck * 75.0
        pelvis[2] -= duck * 28.0
        yaw_turn = -s * 52.0 * math.sin(math.pi * _ease(t, 0.05, 0.78))
        pitch_torso = -14.0 * sit - 26.0 * duck
        roll_torso = -s * 14.0 * duck
        head_yaw = -s * 22.0 * duck
        head_pitch = -4.0 * sit - 12.0 * duck
        # Near leg swings in first, far leg follows cleanly
        leg_w = {
            -entry_side: _ease(t, 0.14, 0.56),
            entry_side: _ease(t, 0.38, 0.84),
        }
        arm_w = {
            -entry_side: _ease(t, 0.42, 0.82),
            entry_side: _ease(t, 0.52, 0.90),
        }

    sk.begin(pelvis)
    pelvis_rot = rotation((-12.0 * sit, yaw_turn, 0.0)) @ sk.r[0]
    sk.set(0, pelvis_rot)
    sk.set(7, rotation((pitch_torso, yaw_turn * 0.65, roll_torso)) @ sk.r[7])
    sk.set(14, rotation((head_pitch, head_yaw, 0.0)) @ sk.r[14])

    # Legs -> stretched low-slung sports footwell pedals
    for side, chain in ((-1, LEFT_LEG), (1, RIGHT_LEG)):
        w = leg_w[side]
        stand_foot = sk.p[chain[2]] + np.array([entry_side * 805.0, 0.0, 30.0]) if not seated_only else sk.p[chain[2]]
        pedal = np.array([175.0 + side * 54.0, -180.0, 268.0], dtype=np.float64)
        lift_arc = math.sin(math.pi * w) * np.array([0.0, -68.0, -35.0]) if not seated_only else np.zeros(3)
        target = stand_foot * (1.0 - w) + pedal * w + lift_arc
        sk.solve(chain, target, np.array([side * 0.16, -0.78, 0.62]))
        sk.set(chain[2], rotation((-16.0 * w, yaw_turn * (1.0 - w), 0.0)) @ sk.r[chain[2]])

    # Arms -> Aldwych GT steering wheel rim grips
    steer_rad = steer * math.radians(42.0)
    for side, chain in ((-1, LEFT_ARM), (1, RIGHT_ARM)):
        w = arm_w[side]
        stand_hand = sk.pos(chain[0]) + (sk.p[chain[2]] - sk.p[chain[0]])
        grip = _wheel_grip_target(wheel_center, wheel_axis, wheel_r, side, steer_rad)
        target = stand_hand * (1.0 - w) + grip * w
        sk.solve(chain, target, np.array([side * 0.82, 0.85, -0.45]))
        sk.set(chain[2], rotation((18.0 * w, -side * 12.0 * w, 0.0)) @ sk.r[chain[2]])

    return sk.pack(_pack_bounds(sk))


def _build_moorland_enter_left(sk: Skeleton) -> List[bytes]:
    """36-frame left-door entry (entry_x = -813) stepping up into Moorland 90 RHD driver seat."""
    seat_pelvis = np.array([185.0, -455.0, -10.0], dtype=np.float64)
    wheel_center = np.array([185.0, -575.0, 125.0], dtype=np.float64)
    wheel_axis = (0.0, -0.50, 0.87)
    wheel_r = 84.0
    stand_pelvis = sk.root + np.array([-813.0, 0.0, 0.0], dtype=np.float64)

    frames: List[bytes] = []
    for k in range(36):
        t = k / 35.0
        sit = _ease(t, 0.22, 0.80)
        step_lift = _ease(t, 0.10, 0.44) - _ease(t, 0.46, 0.76)
        pelvis = stand_pelvis * (1.0 - sit) + seat_pelvis * sit
        # Step upward over high 4x4 sill
        pelvis[1] -= step_lift * 82.0
        pelvis[2] -= step_lift * 24.0
        yaw_turn = 46.0 * math.sin(math.pi * _ease(t, 0.06, 0.76))

        sk.begin(pelvis)
        sk.set(0, rotation((-4.0 * sit, yaw_turn * 0.8, 0.0)) @ sk.r[0])
        sk.set(7, rotation((4.0 * sit - 14.0 * step_lift, yaw_turn * 0.55, 10.0 * step_lift)) @ sk.r[7])
        sk.set(14, rotation((-5.0 * sit, yaw_turn * 0.30, 0.0)) @ sk.r[14])

        # Right leg climbs into cab first (leading leg from left door), left leg trails across tunnel
        for side, chain in ((1, RIGHT_LEG), (-1, LEFT_LEG)):
            w = _ease(t, 0.14, 0.58) if side > 0 else _ease(t, 0.40, 0.84)
            stand_foot = sk.p[chain[2]] + np.array([-813.0, 0.0, 0.0])
            pedal = np.array([185.0 + side * 56.0, -280.0, 198.0], dtype=np.float64)
            arc = math.sin(math.pi * w) * np.array([0.0, -110.0, -22.0])
            target = stand_foot * (1.0 - w) + pedal * w + arc
            sk.solve(chain, target, np.array([side * 0.14, -0.72, 0.86]))
            sk.set(chain[2], rotation((-10.0 * w, 0.0, 0.0)) @ sk.r[chain[2]])

        # Arms settle onto upright Land-Rover-style wheel rim
        for side, chain in ((1, RIGHT_ARM), (-1, LEFT_ARM)):
            w = _ease(t, 0.42, 0.80) if side > 0 else _ease(t, 0.50, 0.88)
            stand_hand = sk.pos(chain[0]) + (sk.p[chain[2]] - sk.p[chain[0]])
            grip = _wheel_grip_target(wheel_center, wheel_axis, wheel_r, side, 0.0)
            target = stand_hand * (1.0 - w) + grip * w
            sk.solve(chain, target, np.array([side * 0.88, 0.90, -0.45]))
            sk.set(chain[2], rotation((12.0 * w, 0.0, 0.0)) @ sk.r[chain[2]])

        frames.append(sk.pack(_pack_bounds(sk)))
    return frames


def _build_bail_cycle(sk: Skeleton) -> List[bytes]:
    """8-frame quick lateral vault off a moving bicycle."""
    start_pelvis = np.array([-3.0, -444.0, -81.0], dtype=np.float64)
    end_pelvis = np.array([365.0, -285.0, 130.0], dtype=np.float64)
    frames: List[bytes] = []
    for k in range(8):
        t = k / 7.0
        u = _ease(t, 0.0, 1.0)
        arc = math.sin(math.pi * u)
        pelvis = start_pelvis * (1.0 - u) + end_pelvis * u
        pelvis[1] -= arc * 88.0

        pitch = -10.0 * (1.0 - u) - 56.0 * u
        yaw = 34.0 * u
        roll = -44.0 * u
        sk.begin(pelvis)
        sk.set(0, rotation((pitch, yaw, roll)) @ sk.r[0])
        sk.set(7, rotation((-40.0 * (1.0 - u) - 72.0 * u, yaw * 1.1, roll * 1.1)) @ sk.r[7])
        sk.set(14, rotation((-16.0 * u, yaw * 0.5, -18.0 * u)) @ sk.r[14])

        # Left leg swings up & clear over saddle; right leg pushes off pedal
        for ls, chain in ((-1, LEFT_LEG), (1, RIGHT_LEG)):
            hip = sk.pos(chain[0])
            pedal = np.array([ls * 58.0, -182.0, -64.0], dtype=np.float64)
            clear_arc = np.array([120.0, -165.0, -65.0]) * arc if ls < 0 else np.array([40.0, -45.0, -30.0]) * arc
            tuck = hip + np.array([-85.0 + ls * 42.0, 150.0, -135.0], dtype=np.float64)
            target = pedal * (1.0 - u) + tuck * u + clear_arc
            sk.solve(chain, target, np.array([ls * 0.35 + 0.25, -0.35, 0.88]))
            sk.set(chain[2], rotation((-22.0 * u, yaw, 0.0)) @ sk.r[chain[2]])

        # Hands release bars and brace forward-right
        for a_s, chain in ((-1, LEFT_ARM), (1, RIGHT_ARM)):
            sh = sk.pos(chain[0])
            bar = np.array([a_s * 106.0, -440.0, 105.0], dtype=np.float64)
            brace = sh + np.array([85.0 + a_s * 48.0, 118.0, 150.0], dtype=np.float64)
            target = bar * (1.0 - u) + brace * u
            sk.solve(chain, target, np.array([a_s * 0.72, 0.60, -0.55]))
            sk.set(chain[2], rotation((45.0 * (1.0 - u) + 20.0 * u, yaw, 0.0)) @ sk.r[chain[2]])

        frames.append(sk.pack(_pack_bounds(sk)))
    return frames


def leaps() -> Dict[str, List[bytes]]:
    """Out of a moving car to either side, and knocked down by one: whole takes, solved where they were made."""
    keys = json.loads(LEAPS.read_text('utf8'))['keys']
    return {name: [walking(k, (-520, 520, -1150, 90, -560, 560)) for k in rows] for name, rows in keys.items()}


def build_clips(anim_set, idle_anim: int = 103) -> List[Tuple[str, List[bytes], bool, int]]:
    """Build all 8 required rig-0 MOT1 clips from an AnimSet containing Lara (rig 0)."""
    m0 = next(m for m in anim_set.movs if m[0] == 0)
    assert m0[1] == 15, f'Expected Lara rig 0 to have 15 joints, got {m0[1]}'
    # Allow fallback to anim 0 if a minimal synthetic fixture lacks anim 103
    use_idle = idle_anim if (m0[5] + idle_anim) < len(anim_set.anims) else 0
    sk = Skeleton(anim_set, 0, use_idle)

    takes = leaps()
    clips: List[Tuple[str, List[bytes], bool, int]] = [
        ('bail.car.right', takes['bail.car.right'], False, -1),
        ('bail.car.left', takes['bail.car.left'], False, -1),
        ('bail.cycle', _build_bail_cycle(sk), False, -1),
        ('bail.roll', takes['bail.roll'], False, -1),
        ('moorland.enter.left', _build_moorland_enter_left(sk), False, -1),
        ('aldwych.enter.right', [_frame_aldwych_pose(sk, k / 33.0, 0.0, +1) for k in range(34)], False, -1),
        ('aldwych.enter.left', [_frame_aldwych_pose(sk, k / 33.0, 0.0, -1) for k in range(34)], False, -1),
        ('aldwych.steer', [_frame_aldwych_pose(sk, 1.0, (k - 8) / 8.0, +1, seated_only=True) for k in range(17)], False, -1),
    ]

    expected = {name: (ticks, loop) for name, ticks, loop in CLIP_SPECS}
    for name, frames, loop, _contact in clips:
        exp_ticks, exp_loop = expected[name]
        assert len(frames) == exp_ticks, f'{name}: expected {exp_ticks} frames, got {len(frames)}'
        assert loop == exp_loop
        for raw in frames:
            assert len(raw) == 20 + 15 * 4 == 80
            assert struct.unpack_from('<h', raw, 18)[0] == 15
    return clips


def add_vehicle_clips(bank: Bank, anim_set, idle_anim: int = 103) -> List[str]:
    """Bake and insert all 8 vehicle clips into a posebank.Bank (idempotent replacement)."""
    added: List[str] = []
    for name, frames, loop, contact in build_clips(anim_set, idle_anim=idle_anim):
        bank.clips.pop((0, name), None)
        bank.add(0, name, frames, loop=loop, contact=contact)
        added.append(name)
    return added


def read_mot(raw: bytes) -> Tuple[int, Bank]:
    """Parse an existing MOT1 binary file into (pdp_size, posebank.Bank)."""
    if len(raw) < 12:
        raise ValueError(f'MOT1 file too short ({len(raw)} bytes)')
    magic, pdp_size, count = struct.unpack_from('<4sII', raw, 0)
    if magic != b'MOT1':
        raise ValueError(f'Bad MOT1 magic: {magic!r}')
    bank = Bank()
    pos = 12
    for _ in range(count):
        if pos + 60 > len(raw):
            raise ValueError(f'Truncated MOT1 clip header at {pos}')
        name_b, rig, joints, ticks, contact, loop = struct.unpack_from('<48sHHHhI', raw, pos)
        pos += 60
        fsize = 20 + 4 * joints
        end = pos + ticks * fsize
        if end > len(raw):
            raise ValueError(f'Truncated MOT1 clip frames at {pos}')
        name = name_b.split(b'\0', 1)[0].decode('ascii')
        frames = [raw[pos + i * fsize:pos + (i + 1) * fsize] for i in range(ticks)]
        bank.clips[(rig, name)] = (joints, contact, bool(loop), frames)
        pos = end
    if pos != len(raw):
        raise ValueError(f'Trailing bytes in MOT1: parsed {pos}, total {len(raw)}')
    return pdp_size, bank


def patch_mot(
    mot_in: Path | bytes | None,
    anim_set,
    new_pdp_size: int,
    out_path: Path | None = None,
    idle_anim: int = 103,
) -> Tuple[bytes, int]:
    """Preserve all existing MOT1 clips, upsert the 8 vehicle clips, and write MOT1 with new_pdp_size."""
    if mot_in is None:
        bank = Bank()
    elif isinstance(mot_in, (bytes, bytearray)):
        _, bank = read_mot(bytes(mot_in))
    else:
        _, bank = read_mot(Path(mot_in).read_bytes())

    add_vehicle_clips(bank, anim_set, idle_anim=idle_anim)

    out_buf = bytearray()
    index: Dict[str, list] = {}
    assert 0 < len(bank.clips) <= 16384
    out_buf.extend(struct.pack('<4sII', b'MOT1', int(new_pdp_size), len(bank.clips)))
    for (rig, name), (joints, contact, loop, frames) in sorted(bank.clips.items()):
        out_buf.extend(struct.pack('<48sHHHhI', name.encode('ascii'), rig, joints, len(frames), contact, int(bool(loop))))
        index.setdefault(name, []).append(dict(
            rig=rig, joints=joints, ticks=len(frames), loop=bool(loop), contact=contact, offset=len(out_buf),
        ))
        for raw_frame in frames:
            out_buf.extend(raw_frame)

    data = bytes(out_buf)
    if out_path is not None:
        out_path = Path(out_path)
        out_path.write_bytes(data)
        out_path.with_suffix('.motions.json').write_text(
            json.dumps(index, indent=2) + '\n', encoding='utf-8', newline='\n',
        )
    return data, len(bank.clips)


def verify_mot(raw: bytes, expected_pdp_size: int) -> Dict[str, int]:
    """Assert MOT1 header, exact pdp_size, and presence & frame counts of all 8 required vehicle clips."""
    pdp_size, bank = read_mot(raw)
    assert pdp_size == expected_pdp_size, f'MOT1 pdp_size {pdp_size} != {expected_pdp_size}'
    found: Dict[str, int] = {}
    for name, ticks, loop in CLIP_SPECS:
        key = (0, name)
        assert key in bank.clips, f'Missing MOT1 clip {name}'
        joints, _contact, c_loop, frames = bank.clips[key]
        assert joints == 15, f'{name}: joints {joints} != 15'
        assert len(frames) == ticks, f'{name}: ticks {len(frames)} != {ticks}'
        assert bool(c_loop) == loop, f'{name}: loop {c_loop} != {loop}'
        for fr in frames:
            assert len(fr) == 80 and struct.unpack_from('<h', fr, 18)[0] == 15
        found[name] = len(frames)
    return found


if __name__ == '__main__':
    if len(sys.argv) < 2:
        raise SystemExit('Usage: bail_clips.py <GYM.PDP> [GYM.MOT]')
    from objimport import AnimSet, read_pdp
    pdp_path = Path(sys.argv[1])
    pdp_bytes = pdp_path.read_bytes()
    S = AnimSet(read_pdp(pdp_path))
    mot_in = Path(sys.argv[2]) if len(sys.argv) > 2 else None
    blob, total = patch_mot(mot_in, S, len(pdp_bytes))
    found = verify_mot(blob, len(pdp_bytes))
    print(f'bail_clips PASS: {len(found)} vehicle clips verified (total MOT1 clips={total}, bytes={len(blob)})')
