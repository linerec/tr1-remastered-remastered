"""Lara's motorbike in front of the manor: the model of the Lara's Home loading screen, for her to ride.

TR1 has no vehicles. The TRR proxy DLL (src/bike.cpp in the mod repo) brings the riding; this module brings the data:

  * object 182 (TR1's unused BOAT slot): five flat-coloured meshes for the original graphics (bike/classic.py), one
    animation of one frame (the DLL turns the fork and the stand in it), and the HD model bike/MOTORBIKE.TRM, our own work
    (bike/model.py and the files round it).
  * Lara's riding animations appended to GYM's .PDP (the animations TR1 Remastered plays): TR3's quad bike rider, read from
    the player's own 3\\DATA\\HOUSE files and re-fitted to the motorbike (bike/ride.py). TR3's states 1..24 become 71..94.
  * GYM.BIK, a small text file next to the level with the numbers the DLL needs.
"""
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(1, os.path.join(HERE, 'bike'))
import classic  # noqa: E402
import model  # noqa: E402
import ride  # noqa: E402
import texture  # noqa: E402
from npcanim import decode_frame, encode_frame  # noqa: E402
from objimport import AnimSet, nearest_index, read_pdp, tr2_frame_to_tr1  # noqa: E402
from trlev import GAME  # noqa: E402

OBJ, MAP_LINE = 182, 'BOAT=MOTORBIKE'
RIDER = 11                               # VEHICLE_ANIM in 3\DATA\HOUSE: Lara's 15 meshes, the rider's animations
N_ANIMS = 29
STATE = 70                               # added to TR3's state numbers (1..24); the climb uses 59..64
# where it stands: before the house, left of the front door as she comes out, nose towards the drive
PARK = dict(room=60, x=61340, z=44950, angle=0x7200)


def mesh_tree():
    """(flags, x, y, z) of meshes 1..4: fork, front wheel on it, rear wheel, side stand"""
    p = {k: np.rint(v).astype(int) for k, v in model.PIVOTS.items()}
    rows = [(2, p[1]), (0, p[2] - p[1]), (3, p[3]), (1, p[4])]
    return [w for f, o in rows for w in (f, *o.tolist())]


def winding(A):
    """sign of cross(b - a, c - a) . outward in the level's own meshes (the wall lever, a closed box)"""
    from meshview import parse_mesh
    mov = next(m for m in AnimSet(A).movs if m[0] == 55)
    ptr = struct.unpack('<%dI' % A.meshptrs[0], A.meshptrs[1])
    V, faces = parse_mesh(A.meshdata[1], ptr[mov[2]])
    s = 0.0
    for _k, ids, _t in faces:
        a, b, c = V[ids[0]], V[ids[1]], V[ids[2]]
        s += np.cross(b - a, c - a) @ ((a + b + c) / 3 - V.mean(0))
    return 1 if s > 0 else -1


def add_object(E, say):
    A = E.A
    pal = np.clip(np.frombuffer(A.palette, np.uint8).reshape(256, 3).astype(np.int32) * 4, 0, 255)
    near = lambda rgb: int(nearest_index(pal, np.array(rgb)[None, :])[0])
    md = bytearray(A.meshdata[1])
    ptr = list(struct.unpack('<%dI' % A.meshptrs[0], A.meshptrs[1]))
    first = len(ptr)
    for m in classic.meshes(near, winding(A)):
        while len(md) % 4:
            md += b'\0\0'
        ptr.append(len(md)); md += m
        if len(md) % 2:
            md += b'\0'
    A.meshdata = (len(md) // 2, bytes(md))
    A.meshptrs = (len(ptr), struct.pack('<%dI' % len(ptr), *ptr))
    frame = struct.pack('<10h5I', -165, 165, -485, 0, -505, 470, 0, 0, 0, 5, *[0] * 5)
    for dst in (A, E.P):
        S = AnimSet(dst)
        assert not any(m[0] == OBJ for m in S.movs)
        while len(S.frames) % 4:
            S.frames += b'\0\0'
        at, an = len(S.frames), len(S.anims)
        S.frames += frame * 2
        S.anims.append([at, 1, 0, 1, 0, 0, 0, 0, an, 0, 0, 0, 0, 0])
        S.movs.append([OBJ, 5, first, len(S.trees), at, an])
        S.trees += mesh_tree()
        S.movs.sort(key=lambda m: m[0])
        S.store(dst)
    E.map_lines.append(MAP_LINE)
    say(f'motorbike: object {OBJ}, classic meshes at {first}')


def add_rider(E, say):
    """TR3's rider animations, fitted, into Lara's part of the PDP; returns the first one's number"""
    P = AnimSet(E.P)
    T = AnimSet(read_pdp(os.path.join(GAME, '3', 'DATA', 'HOUSE.PDP')))
    mt = next(m for m in T.movs if m[0] == RIDER)
    lara = next(m for m in P.movs if m[0] == 0)
    assert mt[1] == lara[1] == 15 and T.anim_count(mt) == N_ANIMS
    src, base = mt[5], len(P.anims)
    sk = ride.Skeleton(P.trees[lara[3]:lara[3] + 56])
    starts = sorted({a[0] for a in T.anims}) + [len(T.frames)]

    def frames(a):
        k, stride = a[0], a[2] * 2
        need = -(-(a[7] - a[6] + 1) // a[1]) + 1         # the last key is shown when the rate skips past the end
        end = starts[starts.index(k) + 1]
        out = []
        while k + stride <= end and len(out) < need:
            out.append(decode_frame(tr2_frame_to_tr1(T.frames, k, 15), 0, 15)); k += stride
        return out
    idle = frames(T.anims[src + 18])[0][0]
    forks = []
    for r in range(N_ANIMS):
        a = list(T.anims[src + r])
        keys, n = frames(a), a[7] - a[6] + 1
        while len(P.frames) % 4:
            P.frames += b'\0\0'
        at = len(P.frames)
        for k, (off, ang) in enumerate(keys):
            o, g = ride.refit(sk, r, min(k * a[1], n - 1), n, off, ang, idle)
            P.frames += encode_frame(E.A, P, lara, o, g)
        fk = [ride.plan(r, t, n)['fork'] for t in (0, n - 1)]
        if any(fk):
            forks.append((r, *fk))
        a[0], a[2], a[3] = at, 0, a[3] + STATE
        a[8] = base + a[8] - src if src <= a[8] < src + N_ANIMS else base + 18
        n_sc, sc_at = a[10], len(P.sc)
        for s in T.sc[a[11]:a[11] + a[10]]:
            d_at = len(P.disp)
            for d in T.disp[s[2]:s[2] + s[1]]:
                assert src <= d[2] < src + N_ANIMS, ('rider anim leaves the set', r, d)
                P.disp.append([d[0], d[1], d[2] - src + base, d[3]])
            P.sc.append([s[0] + STATE, s[1], d_at])
        a[11] = sc_at if n_sc else 0
        a[12] = a[13] = 0                                # no commands: the sounds are the DLL's
        P.anims.append(a)
    P.store(E.P)
    say(f'motorbike: {N_ANIMS} riding animations for Lara in the PDP at {base}..{base + N_ANIMS - 1}')
    return base, forks


def add(E, out, say=print):
    add_object(E, say)
    base, forks = add_rider(E, say)
    room = PARK['room']                                    # the forecourt (other rooms lie below it)
    assert inside(E.A.rooms[room], PARK) and E.sector(room, PARK['x'], PARK['z'])[3] != -127
    y = E.sector(room, PARK['x'], PARK['z'])[3] * 256
    item = E.item(OBJ, room, PARK['x'], y, PARK['z'], PARK['angle'])
    lines = ['# trr_home: the motorbike (read by the TRR proxy, src/bike.cpp)', f'object {OBJ}', f'item {item}',
             f'anim_base {base} {N_ANIMS}', f'state_base {STATE}']
    for k in range(1, 5):
        lines.append('pivot %d %.1f %.1f %.1f' % (k, *model.PIVOTS[k]))
    lines.append('steer_axis %.5f %.5f %.5f' % tuple(ride.STEER_AXIS / np.linalg.norm(ride.STEER_AXIS)))
    lines.append(f'wheels {model.RF:.0f} {model.RR:.0f}')
    lines += ['fork %d %.1f %.1f' % f for f in forks]      # animation: the fork's angle at its first and last frame
    open(os.path.join(out, 'GYM.BIK'), 'wb').write(('\r\n'.join(lines) + '\r\n').encode('ascii'))
    say(f'motorbike: item {item} in room {room} at {PARK["x"]} {y} {PARK["z"]}')
    return item


def inside(r, p):
    nx = len(r.sectors) // r.nz
    return r.x + 1024 <= p['x'] < r.x + (nx - 1) * 1024 and r.z + 1024 <= p['z'] < r.z + (r.nz - 1) * 1024


def write_trm(out, add_tex, say=print):
    """the HD model with its two pictures' real ids"""
    b = bytearray(open(os.path.join(HERE, 'bike', 'MOTORBIKE.TRM'), 'rb').read())
    n = struct.unpack_from('<I', b, 4)[0]
    at = 8 + n * 44
    assert struct.unpack_from('<IHH', b, at) == (2, 9998, 9999)
    pics = [os.path.join(HERE, 'bike', p) for p in ('bike_atlas.png', 'bike_env.png')]
    if not all(os.path.exists(p) for p in pics):           # (pictures are not in the repository: drawn again)
        texture.atlas().save(pics[0])
        texture.reflection().save(pics[1])
    ids = [add_tex(p) for p in pics]
    struct.pack_into('<2H', b, at + 4, *ids)
    open(os.path.join(out, 'ITEM', 'MOTORBIKE.TRM'), 'wb').write(b)
    say('motorbike: HD model, pictures', ids)
