"""Skeleton and classic mesh helpers for the home's people and their offline preview."""
import math
import struct

import numpy as np

from meshview import parse_mesh

# Explicit joint maps: these objects use three different mesh-tree layouts.
SKELETONS = {
    7: (((1, 2, 3), (4, 5, 6)), 7, 14, ((8, 9, 10), (11, 12, 13))),
    20: (((1, 2, 3), (4, 5, 6)), 7, 14, ((8, 9, 10), (11, 12, 13))),
    25: (((14, 15, 16), (17, 18, 19)), 2, 9, ((3, 4, 5), (6, 7, 8))),
    76: (((13, 14, 15), (16, 17, 18)), 1, 2, ((3, 4, 5), (8, 9, 10))),
    148: (((1, 2, 3), (4, 5, 6)), 7, 14, ((8, 9, 10), (11, 12, 13))),
}
SEAT_BASES = {7: 32, 20: 7, 25: 24, 76: 1, 148: 32}
SEAT_HEIGHTS = {7: 227, 20: 239, 25: 242, 76: 238, 148: 227}


def rotation(angles):
    x, y, z = np.radians(angles)
    cx, sx, cy, sy, cz, sz = math.cos(x), math.sin(x), math.cos(y), math.sin(y), math.cos(z), math.sin(z)
    return (np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]) @
            np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]]) @
            np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]))


def decode_frame(data, offset, count):
    head = struct.unpack_from('<10h', data, offset)
    assert head[9] == count, (head[9], count, offset)
    words = struct.unpack_from('<%dI' % count, data, offset + 20)
    angles = np.array([[(w >> 20) & 1023, (w >> 10) & 1023, w & 1023] for w in words], float)
    angles[angles >= 512] -= 1024
    return np.array(head[6:9], float), angles * 360 / 1024


def frame_at(S, mov, rel=0, key=0):
    a = S.anims[mov[5] + rel]
    return decode_frame(S.frames, a[0] + key * (20 + 4 * mov[1]), mov[1])


def matrices(S, mov, offset, angles):
    pos, rot, stack, out = np.array(offset, float), np.eye(3), [], []
    for k in range(mov[1]):
        if k:
            flags, x, y, z = S.trees[mov[3] + (k - 1) * 4:mov[3] + k * 4]
            if flags & 1:
                pos, rot = stack.pop()
            if flags & 2:
                stack.append((pos.copy(), rot.copy()))
            pos = pos + rot @ [x, y, z]
        rot = rot @ rotation(angles[k])
        out.append((pos.copy(), rot.copy()))
    return out


def meshes(L, mov):
    ptr = struct.unpack('<%dI' % L.meshptrs[0], L.meshptrs[1])
    return [parse_mesh(L.meshdata[1], ptr[mov[2] + k]) for k in range(mov[1])]


def posed(L, S, mov, offset, angles):
    return [(V @ R.T + p, faces) for (V, faces), (p, R) in
            zip(meshes(L, mov), matrices(S, mov, offset, angles))]


def seated_pose(L, S, mov, variant=0, phase=0):
    """Bend the existing hip/knee chains, preserving the model's bone lengths."""
    oid = mov[0]
    off, ang = frame_at(S, mov)
    ang[:] = 0
    legs, chest, head, arms = SKELETONS[oid]
    for hip, knee, ankle in legs:
        _, x, y, z = S.trees[mov[3] + (knee - 1) * 4:mov[3] + knee * 4]
        bend = math.degrees(math.atan2(y, z))
        ang[hip, 0], ang[knee, 0] = bend, -bend
    # Rest the forearms and hands over the thighs and lap.
    for side, (upper, elbow, hand) in zip((-1, 1), arms):
        ang[upper] = (10, 0, side * 12)
        ang[elbow] = (45, -side * 15, 0)
        if oid == 76:
            # The monk's shorter upper arms need a higher elbow bend over the robe.
            ang[upper, 0], ang[elbow, 0] = 20, 65
    if oid == 25:
        # The front skirt has its own chain; drape it over the seated thighs.
        ang[11, 0], ang[12, 0], ang[13, 0] = 78, -12, -66
    ang[chest, 0] = -(0, 3, 7)[variant] + .7 * math.sin(phase)
    ang[head, 0] += -(0, 5, 19)[variant] + 1.4 * math.sin(phase)
    ang[head, 1] += (0, -4, 3)[variant] + 1.2 * math.sin(phase + .7)
    off[:] = (0, 0, 0)
    if oid == 25:
        off[2] = 16  # Its long boot cuffs must clear the front edge of the seat.
    mm = posed(L, S, mov, off, ang)
    # Slightly unequal leg lengths need a small thigh correction to plant both soles.
    bottom = max(mm[leg[2]][0][:, 1].max() for leg in legs)
    for hip, knee, ankle in legs:
        delta = bottom - mm[ankle][0][:, 1].max()
        _, x, y, z = S.trees[mov[3] + (knee - 1) * 4:mov[3] + knee * 4]
        correction = math.degrees(math.asin(delta / math.hypot(y, z)))
        ang[hip, 0] -= correction
        ang[knee, 0] += correction
    mm = posed(L, S, mov, off, ang)
    # Set the shoe soles on the floor, not the bounding box of the whole body.
    foot_ids = [leg[2] for leg in legs]
    off[1] = -max(mm[k][0][:, 1].max() for k in foot_ids)
    return off, ang


def standing_pose(L, S, mov, phase=0):
    """Retarget MONK1's torso to the unarmed monk, with straight legs and folded arms."""
    donor = next(m for m in S.movs if m[0] == 187)
    _, native = frame_at(S, donor)
    off, ang = np.zeros(3), np.zeros((mov[1], 3))
    # MONK1 has a crouched fighting stance. Relax its spine tilt and straighten the legs.
    ang[1] = native[7] * .2
    ang[1, 0] += .6 * math.sin(phase)
    ang[2, 0] = -3 + .8 * math.sin(phase)
    ang[3], ang[8] = (12, 0, -10), (12, 0, 10)
    ang[4], ang[9] = (80, 35, 0), (80, -35, 0)
    mm = posed(L, S, mov, off, ang)
    off[1] = -max(mm[k][0][:, 1].max() for k in (15, 18))
    return off, ang


def encode_frame(L, S, mov, offset, angles):
    q = np.rint(angles * 1024 / 360).astype(int) & 1023
    angles = np.where(q >= 512, q - 1024, q) * 360 / 1024
    offset = np.rint(offset).astype(int)
    V = np.concatenate([v for v, _ in posed(L, S, mov, offset, angles)])
    lo, hi = np.floor(V.min(0)).astype(int) - 2, np.ceil(V.max(0)).astype(int) + 2
    bounds = [lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]]
    assert min(bounds) >= -32768 and max(bounds) <= 32767
    words = [(int(x) << 20) | (int(y) << 10) | int(z) for x, y, z in q]
    return struct.pack('<10h%dI' % mov[1], *bounds, *offset, mov[1], *words)


def insert_seated(L, S, oid):
    """Insert after this object's native animations, rebasing every affected reference."""
    mov = next(m for m in S.movs if m[0] == oid)
    native = S.anim_count(mov)
    assert native == SEAT_BASES[oid], (oid, native)
    at = mov[5] + native
    added = []
    for variant in range(3):
        duration = 120 + variant * 12
        for phase in (0, math.pi):
            start = len(S.frames)
            for tick in range(0, duration + 1, 4):
                off, ang = seated_pose(L, S, mov, variant, phase + 2 * math.pi * tick / duration)
                S.frames.extend(encode_frame(L, S, mov, off, ang))
            added.append([start, 4, 0, 1, 0, 0, 0, duration - 1, at + len(added), 0, 0, 0, 0, 0])
    if oid == 76:
        start = len(S.frames)
        for tick in range(0, 121, 4):
            off, ang = standing_pose(L, S, mov, math.tau * tick / 120)
            S.frames.extend(encode_frame(L, S, mov, off, ang))
        added.append([start, 4, 0, 1, 0, 0, 0, 119, at + len(added), 0, 0, 0, 0, 0])
    for a in S.anims:
        if a[8] >= at:
            a[8] += len(added)
    for d in S.disp:
        if d[2] >= at:
            d[2] += len(added)
    for m in S.movs:
        if at <= m[5] < 0xFFFF:
            m[5] += len(added)
    S.anims[at:at] = added
    return list(range(native, native + len(added)))


def add_seated(E):
    from objimport import AnimSet
    result = []
    for source in (E.A, E.P):
        S = AnimSet(source)
        result.append({oid: insert_seated(E.A, S, oid) for oid in SEAT_BASES})
        assert len(S.anims) < 32768
        assert len(S.sc) < 65536 and len(S.disp) < 32768 and len(S.cmds) < 65536
        S.store(source)
    assert result[0] == result[1], ('classic/HD relative animation mismatch', result)
    E.say('people: seated animations (relative, classic and HD)', result[0])
    return result[0]
