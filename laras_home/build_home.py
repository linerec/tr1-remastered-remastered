"""Build TR1 Lara's Home (GYM) with the grounds of TR2's Lara's Home (ASSAULT) around it.

TR2's house was built from TR1's: rooms 7, 8, 9, 10, 13, 14 sit at the same place and size, moved by
(-12, +29) sectors. So TR2's outdoor rooms, moved back by (+12, -29) sectors, wrap TR1's house: the house windows
that showed TR1's small "view" rooms now look onto the real grounds, and a door is opened in the hall (room 11)
where TR2's courtyard door is.

Reads the user's own game files and writes build/GYM.PHD, GYM.TRG, GYM.TEX and build/TEX/<id>.DDS (TR2 HD textures
under free TR1 ids). Nothing in the game folder is touched here (install_home.py does that).
"""
import hashlib
from collections import Counter
import json
import os
import shutil
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, write_tr1, read_tex, write_tex, GAME  # noqa: E402
from trg import (LAYER_PARAMS, VDT, check_budget, check_home_budget, engine_map, packed_vertices,  # noqa: E402
                 read_trg, read_vertices, remap_params, write_trg)
import country  # noqa: E402
import whitelight  # noqa: E402
import extras  # noqa: E402
import npcanim  # noqa: E402
import motion  # noqa: E402
import motorbike  # noqa: E402
import people  # noqa: E402
import interior  # noqa: E402
import museum  # noqa: E402
import closet  # noqa: E402
import climb  # noqa: E402
import church  # noqa: E402
import coast  # noqa: E402
import skybake  # noqa: E402
import seasky  # noqa: E402
import coastsnd  # noqa: E402
import homesound  # noqa: E402
import coastland  # noqa: E402
import town  # noqa: E402
import wallport  # noqa: E402
import worksite  # noqa: E402
import frontdoor  # noqa: E402
import subprocess  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, 'build')
DX, DZ = 12 * 1024, -29 * 1024

# TR2 rooms that are outside the house (ground, air above it, maze, pond / pool water, the arch room 52)
EX = [0, 1, 2, 3, 4, 5, 6, 12, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 35, 36,
      37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91,
      92, 93, 97, 98]
# TR2 house rooms -> the TR1 room in the same place (for portals from outside)
HOUSE = {7: 7, 8: 8, 9: 9, 10: 10, 63: 11, 78: 12, 74: 12, 80: 12}
# TR1 house portals to the old view rooms -> the TR2 outdoor room now behind that window
TR1_RETARGET = {(7, 0): 27, (8, 2): 23, (8, 6): 23, (9, 16): 20, (10, 17): 50, (10, 18): 50,
                (12, 3): 45, (12, 4): 5, (12, 5): 5}
# the new door: TR1 room 11, like TR2 room 63's portal to the courtyard 50
DOOR_TR1, DOOR_EXT = 11, 50
# TR1's hall (room 11) had 15 packing crates on its floor for the vaulting lesson; TR2's and TR3's hall has none.
# Cells (world sector x, z), and the field they stand in (world x0, x1, z0, z1)
HALL_CRATES = [(48, 42), (51, 42), (47, 41), (49, 41), (52, 41), (48, 40), (50, 40), (52, 40), (49, 39), (51, 39),
               (49, 38), (52, 38), (48, 37), (50, 37), (51, 37)]
HALL_FIELD = (47 * 1024, 53 * 1024, 37 * 1024, 43 * 1024)
HALL_CRATE_OT = (213, 217)          # classic object textures of the crates' faces
HALL_CRATE_HD = 37                  # HD texture id of the crates
HALL_FLOOR_OT = 176                 # the classic checker
HALL_FLOOR_DONOR = (49, 40)         # an HD floor cell to copy (every cell maps the checker picture alike)
HALL_FLOOR_HD = (23, 18)            # HD texture ids of the floor: the checker, the blue carpet runner
HALL_CARPET = {(52, 40): ((53, 40), 170)}   # a crate stood on the runner's end: carpet (HD donor cell, classic ot)
HALL_RELIGHT = (46 * 1024, 53 * 1024, 37 * 1024, 43 * 1024)     # floor whose baked light held the crates' shadows
# sides the crates hid, of the two staircases, the pier between the gym doors: (axis, plane, a0, a1, y0, y1,
# facing sign, classic objtex, HD copies). An HD copy (s0, s1, c0, c1, dy, textures) takes the faces of the same
# wall (same plane, same facing) over s0..s1 along it, cut to y c0..c1, moves them along the wall to a0 and down
# by dy; textures: only those HD ids (None: any). The pier's plaster (14) only: its other plaster picture (29)
# holds a portrait, hidden behind the seascape where the copy would come from.
HALL_FILLS = [('z', 44032, 49152, 50176, 1536, 2560, -1, 210, [(50176, 51200, 1536, 2560, 0, None)]),
              ('z', 44032, 52224, 53248, 2048, 2560, -1, 214, [(50176, 51200, 2048, 2560, 0, None)]),
              ('z', 37888, 49152, 50176, 2048, 2560, 1, 165, [(50176, 51200, 2048, 2560, 0, None)]),
              ('z', 37888, 51200, 52224, 1792, 2560, 1, 214, [(50176, 51200, 1792, 2560, 0, None)]),
              ('z', 37888, 52224, 53248, 2048, 2560, 1, 214, [(50176, 51200, 2048, 2560, 0, None)]),
              ('x', 49152, 40960, 41984, 1792, 2560, 1, 165, [(39936, 40960, 2048, 2560, 0, (14,)),
                                                              (39936, 40960, 2048, 2304, -256, (14,))]),
              ('z', 41984, 48128, 49152, 1792, 2560, 1, 169, [(47104, 48128, 1792, 2560, 0, None)])]
FOG_RGB = (0.13, 0.155, 0.19)
FREE_STATIC_IDS = [5, 6, 7, 8, 9] + list(range(20, 30)) + list(range(36, 50))
TEXCONV = (os.environ.get('TEXCONV') or os.path.expanduser(r'~\tools\texconv\texconv.exe'))
HD_ID_BASE = 1100            # free range in 1\TEX (1016-1479 unused)

log = []


def say(*a):
    s = ' '.join(str(x) for x in a)
    print(s)
    log.append(s)


# ---------------------------------------------------------------- floor data
def fd_parse(fd, i):
    out = []
    if i == 0:
        return out
    while True:
        w = fd[i]; i += 1
        f = w & 0x1F
        data = []
        if f in (1, 2, 3):
            data = [fd[i]]; i += 1
        elif f == 4:
            data = [fd[i]]; i += 1
            while True:
                a = fd[i]; i += 1; data.append(a)
                if ((a >> 10) & 0xF) == 1:
                    b2 = fd[i]; i += 1; data.append(b2)
                    if b2 & 0x8000:
                        break
                elif a & 0x8000:
                    break
        out.append((w, data))
        if w & 0x8000:
            break
    return out


def drop_cd_track(L, track):
    """removes the CD-track action `track` (TR1 action 8) from every trigger in level L; a trigger left with no
    action goes. Returns how many actions went."""
    n = 0
    for r in L.rooms:
        for s in r.sectors:
            if not s[0]:
                continue
            out, changed = [], False
            for w, d in fd_parse(L.floordata, s[0]):
                if (w & 0x1F) == 4:
                    acts, i = [], 1
                    while i < len(d):
                        if ((d[i] >> 10) & 0xF) == 1:      # camera: a second word
                            acts.append([d[i] & 0x7FFF, d[i + 1] & 0x7FFF]); i += 2
                        else:
                            acts.append([d[i] & 0x7FFF]); i += 1
                    keep = [a for a in acts if not (((a[0] >> 10) & 0xF) == 8 and (a[0] & 0x3FF) == track)]
                    if len(keep) != len(acts):
                        changed = True
                        n += len(acts) - len(keep)
                        if not keep:
                            continue
                        keep[-1][-1] |= 0x8000
                        d = [d[0]] + [v for a in keep for v in a]
                out.append((w, d))
            if changed:
                s[0] = fd_append(L.floordata, out)
    return n


def drop_camera(L, cam):
    """removes the fixed-camera action `cam` (TR1 action 1) from every trigger in level L; a trigger left with no
    action goes while non-trigger floordata (such as ceiling tilts) stays. Returns how many actions went."""
    n = 0
    for r in L.rooms:
        for s in r.sectors:
            if not s[0]:
                continue
            out, changed = [], False
            for w, d in fd_parse(L.floordata, s[0]):
                if (w & 0x1F) == 4:
                    acts, i = [], 1
                    while i < len(d):
                        if ((d[i] >> 10) & 0xF) == 1:      # camera: a second word
                            acts.append([d[i] & 0x7FFF, d[i + 1] & 0x7FFF]); i += 2
                        else:
                            acts.append([d[i] & 0x7FFF]); i += 1
                    keep = [a for a in acts if not (((a[0] >> 10) & 0xF) == 1 and (a[0] & 0x3FF) == cam)]
                    if len(keep) != len(acts):
                        changed = True
                        n += len(acts) - len(keep)
                        if not keep:
                            continue
                        keep[-1][-1] |= 0x8000
                        d = [d[0]] + [v for a in keep for v in a]
                out.append((w, d))
            if changed:
                s[0] = fd_append(L.floordata, out)
    return n


def fd_append(fd, funcs):
    if not funcs:
        return 0
    at = len(fd)
    for k, (w, data) in enumerate(funcs):
        w &= 0x7FFF
        if k == len(funcs) - 1:
            w |= 0x8000
        fd.append(w)
        fd.extend(data)
    return at


# ---------------------------------------------------------------- palette
def nearest_index(pal, cols):
    """pal (256,3) uint8, cols (n,3) -> index 1..255 (0 is transparent in TR1)"""
    p = pal[1:].astype(np.int32)
    out = np.empty(len(cols), np.uint8)
    for s in range(0, len(cols), 4096):
        c = cols[s:s + 4096].astype(np.int32)
        d = ((c[:, None, :] - p[None, :, :]) ** 2).sum(2)
        out[s:s + 4096] = d.argmin(1) + 1
    return out


def tile16_to_8(tile16, pal):
    px = np.frombuffer(tile16, '<u2')
    a = px >> 15
    rgb = np.stack([((px >> 10) & 31) << 3, ((px >> 5) & 31) << 3, (px & 31) << 3], 1).astype(np.uint8)
    key = rgb[:, 0].astype(np.int32) << 16 | rgb[:, 1].astype(np.int32) << 8 | rgb[:, 2]
    uk, inv = np.unique(key, return_inverse=True)
    ucol = np.stack([(uk >> 16) & 255, (uk >> 8) & 255, uk & 255], 1)
    idx = nearest_index(pal, ucol)[inv]
    idx[a == 0] = 0
    return idx.astype(np.uint8).tobytes()


# ---------------------------------------------------------------- meshes
def mesh_words(meshdata_raw, off):
    """Return (header dict, end offset) of a TR1/TR2 mesh at byte offset off."""
    b = meshdata_raw
    o = off
    o += 6 + 4                                       # centre, radius
    nv = struct.unpack_from('<h', b, o)[0]; o += 2 + nv * 6
    nn = struct.unpack_from('<h', b, o)[0]; o += 2 + (nn * 6 if nn > 0 else -nn * 2)
    parts = {}
    for key, size in (('tr', 10), ('tt', 8), ('cr', 10), ('ct', 8)):
        n = struct.unpack_from('<h', b, o)[0]
        parts[key] = (o + 2, n)
        o += 2 + n * size
    return parts, o


def gym_src(name):
    """The original GYM file: the backup made by install_home.py once the game holds our build."""
    b = os.path.join(HERE, 'backup', name)
    return b if os.path.exists(b) else os.path.join(GAME, '1', 'DATA', name)


def main():
    os.makedirs(os.path.join(OUT, 'TEX'), exist_ok=True)
    A = read_level(gym_src('GYM.PHD'))
    B = read_level(os.path.join(GAME, '2', 'DATA', 'ASSAULT.TR2'))
    TA = read_trg(gym_src('GYM.TRG'), False)
    TB = read_trg(os.path.join(GAME, '2', 'DATA', 'ASSAULT.TRG'), False)
    idsA, layA = read_tex(gym_src('GYM.TEX'))
    idsB, layB = read_tex(os.path.join(GAME, '2', 'DATA', 'ASSAULT.TEX'))
    nA = len(A.rooms)
    assert len(TA['rooms']) == nA + 1 and len(TB['rooms']) == len(B.rooms) + 1
    newidx = {e: nA + k for k, e in enumerate(EX)}

    def portal_target(r):
        if r in newidx:
            return newidx[r]
        return HOUSE.get(r)

    def vert_target(r):          # room below / above
        if r == 255:
            return 255
        return newidx.get(r, 255)

    # ---------------- object textures, tiles, static meshes
    used_ot = set()
    for e in EX:
        for q in B.rooms[e].quads:
            used_ot.add(q[4] & 0x7FFF)
        for t in B.rooms[e].tris:
            used_ot.add(t[3] & 0x7FFF)
    static_ids = sorted({s[-1] for e in EX for s in B.rooms[e].statics})
    assert len(static_ids) <= len(FREE_STATIC_IDS)
    sid_map = {s: FREE_STATIC_IDS[k] for k, s in enumerate(static_ids)}
    smB = {s[0]: s for s in B.staticmeshes}
    mdB = B.meshdata[1]
    mptrB = struct.unpack('<%dI' % B.meshptrs[0], B.meshptrs[1])
    for s in static_ids:
        parts, _ = mesh_words(mdB, mptrB[smB[s][1]])
        for key in ('tr', 'tt'):
            o, n = parts[key]
            size = 10 if key == 'tr' else 8
            for k in range(n):
                used_ot.add(struct.unpack_from('<H', mdB, o + k * size + size - 2)[0] & 0x7FFF)
    used_ot = sorted(used_ot)
    tiles = sorted({B.objtex[o][1] & 0x7FFF for o in used_ot})
    tile_map = {t: len(A.tiles8) + k for k, t in enumerate(tiles)}
    ot_map = {o: len(A.objtex) + k for k, o in enumerate(used_ot)}
    say('object textures', len(used_ot), 'tiles', tiles, 'statics', sid_map)

    pal1 = np.frombuffer(A.palette, np.uint8).reshape(256, 3).astype(np.int32) * 4
    pal1 = np.clip(pal1, 0, 255).astype(np.uint8)
    pal2 = np.clip(np.frombuffer(B.pal8, np.uint8).reshape(256, 3).astype(np.int32) * 4, 0, 255).astype(np.uint8)
    for t in tiles:
        A.tiles8.append(tile16_to_8(B.tiles16[t], pal1))
    for o in used_ot:
        attr, tile, uv = B.objtex[o]
        A.objtex.append([attr, tile_map[tile & 0x7FFF], uv])

    # HD texture ids: TR2 id -> TR1 id (same file already there -> same id)
    ours = set(json.load(open(os.path.join(HERE, 'backup', 'manifest.json')))['added_tex']) \
        if os.path.exists(os.path.join(HERE, 'backup', 'manifest.json')) else set()
    taken = {int(f.split('.')[0]) for f in os.listdir(os.path.join(GAME, '1', 'TEX')) if f not in ours
             if f.split('.')[0].isdigit()}
    hd_map = {}
    next_id = [HD_ID_BASE]
    gym_hash = {}                               # sha1 of the DDS -> GYM's id (TRG list first, then TEX list)
    for i in list(TA['ids']) + list(idsA):
        p = os.path.join(GAME, '1', 'TEX', f'{i}.DDS')
        if os.path.exists(p):
            gym_hash.setdefault(hashlib.sha1(open(p, 'rb').read()).hexdigest(), i)

    def map_hd(i2):
        if i2 in hd_map:
            return hd_map[i2]
        src = os.path.join(GAME, '2', 'TEX', f'{i2}.DDS')
        h = hashlib.sha1(open(src, 'rb').read()).hexdigest()
        if h in gym_hash:                       # the very same picture is already one of GYM's textures
            hd_map[i2] = gym_hash[h]
            return gym_hash[h]
        while next_id[0] in taken:
            next_id[0] += 1
        n = next_id[0]; taken.add(n)
        hd_map[i2] = n
        shutil.copyfile(src, os.path.join(OUT, 'TEX', f'{n}.DDS'))
        for suf in ('_1024', '_2048'):
            s2 = os.path.join(GAME, '2', 'TEX', f'{i2}{suf}.DDS')
            if os.path.exists(s2):
                shutil.copyfile(s2, os.path.join(OUT, 'TEX', f'{n}{suf}.DDS'))
        return n

    # TEX (fallback table, also read by the Rough Rock mod): object texture -> layer -> id
    tex_ids = list(idsA)
    tex_lay = list(layA)
    for o in used_ot:
        l2 = layB[o] if o < len(layB) else 0xFFFF
        if l2 == 0xFFFF or l2 >= len(idsB):
            tex_lay.append(0xFFFF)
            continue
        nid = map_hd(idsB[l2])
        if nid not in tex_ids:
            tex_ids.append(nid)
        tex_lay.append(tex_ids.index(nid))

    # static meshes: copy the mesh, recolour, retexture
    md = bytearray(A.meshdata[1])
    mptr = list(struct.unpack('<%dI' % A.meshptrs[0], A.meshptrs[1]))
    col_cache = {}

    def recolour(c):
        i8 = c & 0xFF
        if i8 not in col_cache:
            col_cache[i8] = int(nearest_index(pal1, pal2[i8:i8 + 1])[0])
        return col_cache[i8]

    for s in static_ids:
        off = mptrB[smB[s][1]]
        parts, end = mesh_words(mdB, off)
        m = bytearray(mdB[off:end])
        for key, size in (('tr', 10), ('tt', 8)):
            o, n = parts[key]
            for k in range(n):
                p = o - off + k * size + size - 2
                t = struct.unpack_from('<H', m, p)[0]
                struct.pack_into('<H', m, p, ot_map[t & 0x7FFF])
        for key, size in (('cr', 10), ('ct', 8)):
            o, n = parts[key]
            for k in range(n):
                p = o - off + k * size + size - 2
                struct.pack_into('<H', m, p, recolour(struct.unpack_from('<H', m, p)[0]))
        while len(md) % 4:
            md += b'\0\0'
        mptr.append(len(md))
        md += m
        sm = list(smB[s])
        sm[0] = sid_map[s]
        sm[1] = len(mptr) - 1
        A.staticmeshes.append(tuple(sm))
    A.meshdata = (len(md) // 2, bytes(md))
    A.meshptrs = (len(mptr), struct.pack('<%dI' % len(mptr), *mptr))

    # ---------------- boxes, overlaps, zones
    used_boxes = sorted({s[1] for e in EX for s in B.rooms[e].sectors if s[1] != 0xFFFF})
    box_map = {b: len(A.boxes) + k for k, b in enumerate(used_boxes)}
    zoff = [max(z) + 1 for z in A.zones]
    zsrc = [0, 1, 4, 5, 6, 9]                     # TR2 ground1, ground2, fly, (flipped) -> TR1's six arrays
    for b in used_boxes:
        zmin, zmax, xmin, xmax, floor, ov = B.boxes[b]
        lst = []
        i = ov & 0x3FFF
        while True:
            v = B.overlaps[i]; i += 1
            if (v & 0x7FFF) in box_map:
                lst.append(box_map[v & 0x7FFF])
            if v & 0x8000:
                break
        if not lst:
            lst = [box_map[b]]
        at = len(A.overlaps)
        for k, v in enumerate(lst):
            A.overlaps.append(v | (0x8000 if k == len(lst) - 1 else 0))
        A.boxes.append((zmin * 1024 + DZ, zmax * 1024 + DZ - 1, xmin * 1024 + DX, xmax * 1024 + DX - 1, floor,
                        at | (ov & 0xC000)))
        for k in range(6):
            A.zones[k].append(B.zones[zsrc[k]][b] + zoff[k])
    say('boxes', len(used_boxes), 'overlaps now', len(A.overlaps))

    # ---------------- TR1 house: point the windows at the grounds
    for (r1, old), r2 in TR1_RETARGET.items():
        rm = A.rooms[r1]
        n = 0
        for p in rm.portals:
            if p['room'] == old:
                p['room'] = newidx[r2]; n += 1
        m = 0
        for s in rm.sectors:
            funcs = fd_parse(A.floordata, s[0])
            if any((w & 0x1F) == 1 and d[0] == old for w, d in funcs):
                funcs = [(w, [newidx[r2]] if (w & 0x1F) == 1 and d[0] == old else d) for w, d in funcs]
                s[0] = fd_append(A.floordata, funcs); m += 1
        say(f'TR1 room {r1}: {n} portals, {m} sectors {old} -> TR2 {r2} (now {newidx[r2]})')

    # ---------------- the outdoor rooms
    seal = {}            # new room index -> list of sealed portals (room-relative)
    for e in EX:
        src = B.rooms[e]
        rm = type(src)()
        rm.x, rm.z, rm.yb, rm.yt = src.x + DX, src.z + DZ, src.yb, src.yt
        rm.verts = [tuple(v[:4]) for v in src.verts]
        rm.quads = [tuple(q[:4]) + (ot_map[q[4] & 0x7FFF],) for q in src.quads]
        rm.tris = [tuple(t[:3]) + (ot_map[t[3] & 0x7FFF],) for t in src.tris]
        rm.sprites = []
        rm.portals = []
        for p in src.portals:
            t = portal_target(p['room'])
            if t is None:
                seal.setdefault(newidx[e], []).append(p)
                continue
            rm.portals.append(dict(room=t, normal=p['normal'], verts=p['verts']))
        rm.nz, rm.nx = src.nz, src.nx
        rm.sectors = []
        nseal = 0
        for s in src.sectors:
            fd, box, below, floor, above, ceil = s
            funcs = []
            sealed = False
            for w, d in fd_parse(B.floordata, fd):
                f = w & 0x1F
                if f == 1:
                    t = portal_target(d[0])
                    if t is None:
                        sealed = True
                        continue
                    funcs.append((w, [t]))
                elif f in (2, 3, 5):
                    funcs.append((w, d))
            if sealed:
                rm.sectors.append([0, 0xFFFF, 255, -127, 255, -127]); nseal += 1
                continue
            rm.sectors.append([fd_append(A.floordata, funcs), box_map.get(box, 0xFFFF), vert_target(below), floor,
                               vert_target(above), ceil])
        rm.ambient = src.ambient
        rm.lights = [(l[0] + DX, l[1], l[2] + DZ, l[3], l[5]) for l in src.lights]
        rm.statics = [(s[0] + DX, s[1], s[2] + DZ, s[3], s[4], sid_map[s[6]]) for s in src.statics]
        rm.alt = -1
        rm.flags = (src.flags & 0x1) | (0x100 if src.flags & 0x28 else 0)
        A.rooms.append(rm)
        if nseal:
            say(f'TR2 room {e} -> {newidx[e]}: sealed {nseal} sectors (portals sealed: {[p["room"] for p in seal.get(newidx[e], [])]})')

    # ---------------- the door in the hall (frontdoor.py)
    r11 = A.rooms[DOOR_TR1]
    frontdoor.edit_phd(A, newidx[DOOR_EXT], fd_append, say)

    # ---------------- the hall without its crates (classic): faces, floor, the sides they hid, sectors
    hall = r11
    hx0, hx1, hz0, hz1 = HALL_FIELD

    def hall_w(v):
        return (hall.verts[v][0] + hall.x, hall.verts[v][1], hall.verts[v][2] + hall.z)

    def in_field(P):
        return all(hx0 - 8 <= p[0] <= hx1 + 8 and hz0 - 8 <= p[2] <= hz1 + 8 and 1400 <= p[1] <= 2568 for p in P)

    crate_faces = [f for f in hall.quads if (f[4] & 0x7FFF) in HALL_CRATE_OT] + \
                  [f for f in hall.tris if (f[3] & 0x7FFF) in HALL_CRATE_OT]
    stray = [f for f in crate_faces if not in_field([hall_w(v) for v in f[:-1]])]
    assert not stray, ('crate faces outside the hall field', stray)
    nq, nt = len(hall.quads), len(hall.tris)
    hall.quads = [f for f in hall.quads if (f[4] & 0x7FFF) not in HALL_CRATE_OT]
    hall.tris = [f for f in hall.tris if (f[3] & 0x7FFF) not in HALL_CRATE_OT]

    def hall_vert(x, y, z, light=None):
        rx, rz = x - hall.x, z - hall.z
        for i, v in enumerate(hall.verts):
            if (v[0], v[1], v[2]) == (rx, y, rz):
                return i
        if light is None:                                  # the nearest vertex's light
            light = min(hall.verts, key=lambda v: (v[0] - rx) ** 2 + (v[1] - y) ** 2 + (v[2] - rz) ** 2)[3]
        hall.verts.append((rx, y, rz, light))
        return len(hall.verts) - 1

    floor_light = Counter(hall.verts[v][3] for f in hall.quads if f[4] == HALL_FLOOR_OT for v in f[:4]).most_common(1)[0][0]
    for cx, cz in HALL_CRATES:
        x0, z0 = cx * 1024, cz * 1024                      # corner order of the hall's own floor quads
        vs = [hall_vert(x0 + 1024, 2560, z0, floor_light), hall_vert(x0, 2560, z0, floor_light),
              hall_vert(x0, 2560, z0 + 1024, floor_light), hall_vert(x0 + 1024, 2560, z0 + 1024, floor_light)]
        hall.quads.append(tuple(vs) + (HALL_CARPET.get((cx, cz), (None, HALL_FLOOR_OT))[1],))
    for axis, plane, a0, a1, y0, y1, sgn, ot, _src in HALL_FILLS:
        # clockwise as seen from the side the face looks at; the first vertex is the top left
        right_pos = (axis == 'z' and sgn < 0) or (axis == 'x' and sgn > 0)
        al = [a0, a1, a1, a0] if right_pos else [a1, a0, a0, a1]
        ys = [y0, y0, y1, y1]
        if axis == 'z':
            vs = [hall_vert(al[k], ys[k], plane) for k in range(4)]
        else:
            vs = [hall_vert(plane, ys[k], al[k]) for k in range(4)]
        hall.quads.append(tuple(vs) + (ot,))
    used_by = Counter(s[1] for s in hall.sectors)
    for cx, cz in HALL_CRATES:
        s = hall.sectors[(cx - hall.x // 1024) * hall.nz + (cz - hall.z // 1024)]
        assert s[3] < 10, ('not a crate cell', (cx, cz), s)
        assert not any((w & 0x1F) == 2 for w, _d in fd_parse(A.floordata, s[0])), ('sloped crate top', (cx, cz))
        s[3] = 10
        if s[1] != 0xFFFF and used_by[s[1]] == 1:         # the crate's own box: down to the floor
            b = list(A.boxes[s[1]]); b[4] = 2560; A.boxes[s[1]] = tuple(b)
    say(f'hall crates: classic faces {nq - len(hall.quads) + len(HALL_CRATES) + len(HALL_FILLS)} quads and '
        f'{nt - len(hall.tris)} triangles gone, {len(HALL_CRATES)} floor quads (light {floor_light}), '
        f'{len(HALL_FILLS)} side quads, sectors down to the floor')

    # ---------------- classic seal quads: closed oak shutters in the low openings, dark behind the panes
    def shutter(p):
        ys = [v[1] for v in p['verts']]
        return max(ys) - min(ys) < 1536

    for ri, plist in seal.items():
        rm = A.rooms[ri]
        for p in plist:
            n = np.array(p['normal'], float)
            v = [np.array(x, float) for x in p['verts']]
            order = [0, 1, 2, 3]
            c = np.cross(v[1] - v[0], v[2] - v[0])
            if np.dot(c, n) > 0:                       # visible side: cross points out of the room
                order = [0, 3, 2, 1]
            base = len(rm.verts)
            tex = frontdoor.OT_OAK if shutter(p) else (rm.quads[0][4] if rm.quads else 0)
            for k in order:
                rm.verts.append((int(v[k][0]), int(v[k][1]), int(v[k][2]), 5200 if shutter(p) else 8000))
            rm.quads.append((base, base + 1, base + 2, base + 3, tex))

    # ---------------- no engine water surfaces on the TR2 pools
    # The TR1 engine builds its own water surface grid for every water room ceiling portal with normal (0, +y, 0)
    # into a dry room (tomb1_orig FUN_1800577e0) and draws it in pass 2 (FUN_18006f4d0, shaders 0x38-0x3a).
    # On these outdoor pools that pass paints stale frames over the screen (the sky above the courtyard turned
    # into a smeared hall of mirrors; TRG flag 0x2000, which Lost Valley uses, only skips 0x38). The TR2 HD
    # meshes already draw the water, so the portal gets the normal (1, 8192, 0): the facing test is the same
    # (the y term dominates; a pool is at most a few sectors wide) and the generator, which wants x = z = 0, skips it.
    nfix = 0
    for ri in range(nA, len(A.rooms)):
        rm = A.rooms[ri]
        if not rm.flags & 1:
            continue
        for p in rm.portals:
            if tuple(p['normal']) == (0, 1, 0) and not A.rooms[p['room']].flags & 1:
                p['normal'] = (1, 8192, 0); nfix += 1
    say('water surface portals detuned', nfix)

    # ---------------- the countryside outside the front gate (country.py)
    C = country.Country(A, dict(r60=newidx[50], r76=newidx[97], r77=newidx[98]), fd_append, say)
    C.edit_phd()

    # ---------------- interiors: the museum behind the library, the church (interior.py, museum.py, church.py)
    IB = interior.Builder(A, fd_append, say)
    museum.build(IB)
    cy = C.index_of('CY')
    church.build(IB, cy)
    closet.build(IB)
    IB.place()
    IB.link()
    museum.library_side(IB)
    closet.library_side(IB)
    s = IB.existing_sector(cy, church.DOOR_X, 80)                 # the churchyard's side of the south door
    assert s[3] == -127, s
    s[:] = [IB.door_fd('NV'), 0xFFFF, 255, -127, 255, -127]
    IB.add_portal(cy, 'NV', 'N', 80 * 1024, church.DOOR_X * 1024, (church.DOOR_X + 1) * 1024, church.DOOR_TOP,
                  church.F0)
    for side, at, a0 in church.BELFRY:                             # looking into the belfry from outside
        IB.add_portal(cy, 'TW', {'S': 'N', 'N': 'S', 'W': 'E'}[side], at, a0, a0 + 1024, church.OPEN_TOP,
                      church.OPEN_BOT)
    IB.apply_decor()
    say('interiors: rooms', {k: r.index for k, r in IB.rooms.items()}, 'churchyard', cy)

    # ---------------- the town behind the estate, through a gate in the sunken garden's west wall (town.py)
    TW = town.Town(A, fd_append, say)
    TW.place()
    TW.link()
    TW.connect()

    # ---------------- TR2's Great Wall behind the mountain's gateway, through a tunnel (wallport.py)
    WP = wallport.Port(say)
    WP.classic(A, C, fd_parse, fd_append, tile16_to_8, pal1, tex_ids, tex_lay, map_hd)

    # ---------------- objects from other levels (switch, door, museum pieces), items, triggers: extras.py
    E = extras.Extras(HERE, A, fd_append, say)
    E.import_objects()
    npcanim.add_seated(E)
    motion.add(E)
    tex_lay.extend([0xFFFF] * E.new_objtex)
    # ---------------- TR3 climbing: Lara's climb anims into the PDP; the climbable nets -> GYM.CLB (climb.py)
    clb_base = climb.add_climb_anims(E.P, GAME, say)
    climb.frames_check(E.P, clb_base)
    climb.write_clb(os.path.join(OUT, 'GYM.CLB'), clb_base, climb.climb_cells(B, EX, (DX, DZ)) + WP.climb_cells(fd_parse), say)
    extras.place(E, IB, museum, church, say)
    extras.place_npcs(E, C, coastland.F, say)
    extras.place_quest_items(E, IB, closet, C, coastland.F, say)
    extras.place_townsfolk(E, TW, town, say)
    extras.place_foreman(E, WP, worksite, say)
    people.place(E, IB)
    motorbike.add(E, OUT, say)
    # The tutorial's last line (CD track 50, on the pool's rim) arms the engine's countdown to the level's end
    # (tomb1_orig 0xB0BC: 4 s after its one-shot flag, LevelComplete). The home's way out is the mountain passage.
    say('Home tutorial triggers removed:', sum(drop_cd_track(A, t) for t in range(26, 51)))
    # Stock TR1 fixed camera 0 above the main hall balcony fires while walking from Lara's room toward the front hall.
    say('Hall fixed camera triggers removed:', drop_camera(A, 0))

    # ---------------- remastered geometry (TRG)
    blobA, blobB = TA['blob'], TB['blob']
    niA, nvA = struct.unpack_from('<II', blobA, 0)
    niB, nvB = struct.unpack_from('<II', blobB, 0)
    idxA = np.frombuffer(blobA, '<u4', niA, 8)
    idxB = np.frombuffer(blobB, '<u4', niB, 8)
    VA = read_vertices(blobA)
    VB = read_vertices(blobB)
    nidsA, nidsB = len(TA['ids']), len(TB['ids'])

    def room_ranges(T, idx, ri):
        out = []
        tr = T['rooms'][ri]
        for k in range(tr['n44']):
            rec = list(struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44))
            s, c1, c2, c3 = rec[5], rec[6], rec[8], rec[10]
            out.append((rec, [idx[s:s + c1], idx[s + c1:s + c1 + c2], idx[s + c1 + c2:s + c1 + c2 + c3]]))
        return out

    # HD layers of the ported rooms. Layers are 1-based: layer k samples ids[k - 1], 0 samples nothing (the
    # original GYM uses 1..150 for its 150 ids). Room records of some types name layers in their float params
    # (type 3 = reflection map, 14, 17 = overlay...; the TRM loader remaps the same fields), so those count too.
    usedB = np.unique(np.concatenate([np.concatenate(parts) for e in EX for _, parts in room_ranges(TB, idxB, e)]))
    layersB = set(VB['n'][usedB, 3].tolist())
    for e in EX:
        for rec, _ in room_ranges(TB, idxB, e):
            for k in LAYER_PARAMS.get(rec[0], ()):
                layersB.add(int(rec[k] + 0.5))
    layersB = sorted(layersB - {0})
    assert max(layersB) <= nidsB, 'ported rooms use engine layers'
    lay_map = np.arange(nidsB + 1, dtype=np.int32)
    new_ids = list(TA['ids'])
    reused = 0
    for l in layersB:
        nid = map_hd(TB['ids'][l - 1])
        if nid in new_ids:                      # same picture as a texture already in the list: share its layer
            lay_map[l] = new_ids.index(nid) + 1; reused += 1
        else:
            new_ids.append(nid)
            lay_map[l] = len(new_ids)
    nadd = len(new_ids) - nidsA
    say('HD layers', nidsA, '+', nadd, '=', len(new_ids), f'({reused} TR2 textures share a GYM layer)')
    # The engine appends up to 4 ids of its own (sky, 0x2323, 0x238A, 8999)
    # after the list, which the sky room's vertices address.
    check_budget(new_ids)
    # ---------------- new HD textures (coast.py): DDS copied, PNG converted to BC7 with 6 mips like the game's
    def add_tex(src):
        while next_id[0] in taken:
            next_id[0] += 1
        n = next_id[0]; taken.add(n)
        dst = os.path.join(OUT, 'TEX', f'{n}.DDS')
        if src.lower().endswith('.dds'):
            shutil.copyfile(src, dst)
        else:
            tmp = os.path.join(OUT, 'tmp_tex'); os.makedirs(tmp, exist_ok=True)
            base = os.path.splitext(os.path.basename(src))[0]
            r = subprocess.run([TEXCONV, '-nologo', '-y', '-f', 'BC7_UNORM', '-m', '6', '-o', tmp, src],
                               capture_output=True, text=True)
            assert r.returncode == 0, r.stdout + r.stderr
            shutil.move(os.path.join(tmp, base + '.DDS'), dst)
        # the game's level texture array (rooms and HD models alike) takes 512 x 512 pictures with 6 mips only
        h, w, _, _, mips = struct.unpack_from('<IIIII', open(dst, 'rb').read(32), 12)
        assert (w, h) == (512, 512) and mips >= 6, ('texture not 512 x 512 x 6 mips', src, w, h, mips)
        return n
    # the sky: the dome keeps its geometry, its tiles get new pictures (skybake.py), same layers
    sky_png = coast.sky_tiles(skybake.Dome(gym_src('GYM.TRG')), os.path.join(OUT, 'sky'))
    for old, png in sky_png.items():
        new_ids[TA['ids'].index(old)] = add_tex(png)
    say('sky: tiles replaced', len(sky_png))
    CL = {}
    import sandtex
    coast.TEXSRC['sand'] = sandtex.make(coast.TEXSRC['sand'], os.path.join(OUT, 'sky'))   # no stripes
    for key, src in list(coast.TEXSRC.items()) + list(seasky.textures(os.path.join(OUT, 'sky')).items()):
        new_ids.append(add_tex(src)); CL[key] = len(new_ids)
    import mountain
    for key, tid in mountain.TEXIDS.items():            # TR1's own pictures (1\TEX): listed by id, shared if listed
        if tid in new_ids:
            CL[key] = new_ids.index(tid) + 1
        else:
            new_ids.append(tid); CL[key] = len(new_ids)
    new_ids.append(add_tex(mountain.make_snowfall(os.path.join(OUT, 'sky')))); CL['snowfall'] = len(new_ids)
    import greatwall
    for key, src in greatwall.TEXSRC.items():           # TR2's Great Wall pictures (2\TEX)
        new_ids.append(add_tex(src)); CL[key] = len(new_ids)
    # the closet's cloth (interior 'fabric'): TR1's crumpled-cloth picture 3045 again under an id of its own. Drawn
    # from the dressing room, GYM's own layer for 3045 showed a carved stone with lettering instead of the cloth.
    TEX_ALIAS = {3045: add_tex(os.path.join(GAME, '1', 'TEX', '3045.DDS'))}
    new_ids.append(TEX_ALIAS[3045])
    TL = {}                                             # the town's pictures (town.py): London's, Venice's clock
    for key, src in town.textures(os.path.join(OUT, 'sky')).items():
        new_ids.append(add_tex(src)); TL[key] = len(new_ids)
    say('town textures', TL)
    say('coast textures', CL)
    WP.layers(new_ids, map_hd, CL, greatwall.TEXSRC)
    new_ids.append(add_tex(worksite.make_atlas(os.path.join(OUT, 'sky')))); CL['worksite'] = len(new_ids)
    # HD models of objects brought from the other games (extras.IMPORTS_TR2): the TRM with its texture ids moved
    # into GYM's free range (a TRM names 1\TEX\<id>.DDS directly: u32 count at 0x34, then u16 ids)
    # A picture several models share (a mercenary's gear, a monk's robe) is copied once: the game appends
    # new picture IDs to the same list as the room layers.
    os.makedirs(os.path.join(OUT, 'ITEM'), exist_ok=True)
    trm_tex = {}
    for game, _lv, _oid, _slot, line in extras.IMPORTS_TR2:
        name = line.split('=')[1]
        src_name = extras.TRM_SRC.get(name, name)
        b = bytearray(open(os.path.join(GAME, game, 'ITEM', src_name + '.TRM'), 'rb').read())
        ntex = struct.unpack_from('<I', b, 0x34)[0]
        moved = []
        for k in range(ntex):
            tid = struct.unpack_from('<H', b, 0x38 + 2 * k)[0]
            if (game, tid) not in trm_tex:
                trm_tex[(game, tid)] = add_tex(os.path.join(GAME, game, 'TEX', f'{tid}.DDS'))
            nid = trm_tex[(game, tid)]
            struct.pack_into('<H', b, 0x38 + 2 * k, nid)
            moved.append((tid, nid))
        open(os.path.join(OUT, 'ITEM', name + '.TRM'), 'wb').write(b)
        say(f'HD model {name}.TRM from game {game}: textures {moved}')
    motorbike.write_trm(OUT, add_tex, say)
    coastland.LAYERS = CL
    check_home_budget(new_ids, OUT)
    # GYM vertices that use engine-appended layers (past the list) move up with the list
    home_map = engine_map(nidsA, len(new_ids))
    hi = VA['n'][:, 3] > nidsA
    say('GYM vertices on engine layers', int(hi.sum()))
    VA['n'][hi, 3] = home_map[VA['n'][hi, 3]]
    vmapB = np.full(nvB, -1, np.int64)
    vmapB[usedB] = nvA + np.arange(len(usedB))
    VBn = VB[usedB].copy()
    VBn['n'][:, 3] = lay_map[VBn['n'][:, 3]]
    extra = []                                           # vertices made by clipping the door

    # winding of the HD mesh: sign of cross(v1-v0, v2-v0) . stored normal
    t = idxA[:30000].reshape(-1, 3)
    P = VA['p'][t][:, :, :3].astype(float)
    Nn = VA['n'][t[:, 0], :3].astype(float) - 127
    hd_sign = np.sign(np.sum(np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]) * Nn))
    say('HD winding sign', hd_sign)

    def clip_rect(tri_idx, room, axis, plane, sgn, a0, a1, b0, b1, tag):
        """Remove a rectangle from a room's HD wall: triangles at / behind the plane axis = plane (sgn +1: the wall
        lies at >= plane) over a0..a1 along the wall and b0..b1 in y; their parts outside it are kept (clipped)."""
        if len(tri_idx) == 0:
            return tri_idx
        tri = tri_idx.reshape(-1, 3)
        allv = getv(np.arange(nvA + len(VBn) + len(extra)))
        p = allv['p'][tri][:, :, :3].astype(float)
        W = [p[:, :, 0] + room.x, p[:, :, 1], p[:, :, 2] + room.z]
        ai, bi = (0, 2) if axis == 'x' else (2, 0)
        along = 'z' if axis == 'x' else 'x'
        ys, al = W[1], W[bi]
        behind = np.all((W[ai] - plane) * sgn >= -24, 1)
        touch = behind & (al.max(1) > a0 + 1) & (al.min(1) < a1 - 1) & (ys.max(1) > b0 + 1) & (ys.min(1) < b1 - 1)
        keep = [tri[~touch]]
        regions = [[(along, '<=', a0)], [(along, '>=', a1)], [(along, '>=', a0), (along, '<=', a1), ('y', '<=', b0)],
                   [(along, '>=', a0), (along, '<=', a1), ('y', '>=', b1)]]
        made = 0
        for ti in np.where(touch)[0]:
            vs = [allv[i] for i in tri[ti]]
            for reg in regions:
                poly = [(v, float(int(v['p'][0]) + room.x), float(int(v['p'][1])), float(int(v['p'][2]) + room.z)) for v in vs]
                for axis, op, val in reg:
                    poly = clip_poly(poly, axis, op, val, room)
                    if len(poly) < 3:
                        break
                if len(poly) < 3:
                    continue
                ids = []
                for v, *_ in poly:
                    extra.append(v)
                    ids.append(nvA + len(VBn) + len(extra) - 1)
                for k in range(1, len(ids) - 1):
                    keep.append(np.array([[ids[0], ids[k], ids[k + 1]]], np.uint32)); made += 1
        say(f'{tag} HD: {int(touch.sum())} triangles cut, {made} pieces kept')
        return np.concatenate(keep).astype(np.uint32).reshape(-1)

    def drop_box(tri_idx, room, axis, plane, sgn, boxes, tag):
        """Drop the triangles standing proud of a wall (axis = plane, the room on the side -sgn) by 4..80 units that
        lie wholly inside one of the boxes (a0, a1 along the wall, y0, y1): pictures hung on it."""
        if len(tri_idx) == 0:
            return tri_idx
        tri = tri_idx.reshape(-1, 3)
        allv = getv(np.arange(nvA + len(VBn) + len(extra)))
        p = allv['p'][tri][:, :, :3].astype(float)
        W = [p[:, :, 0] + room.x, p[:, :, 1], p[:, :, 2] + room.z]
        ai, bi = (0, 2) if axis == 'x' else (2, 0)
        depth = (plane - W[ai]) * sgn                      # how far in front of the wall
        near = (depth.max(1) >= 4) & (depth.max(1) <= 80) & (depth.min(1) >= -4)
        hit = np.zeros(len(tri), bool)
        for a0, a1, y0, y1 in boxes:
            hit |= near & (W[bi].min(1) >= a0) & (W[bi].max(1) <= a1) & (W[1].min(1) >= y0) & (W[1].max(1) <= y1)
        if hit.any():
            say(f'{tag} HD: {int(hit.sum())} triangles dropped')
        return tri[~hit].reshape(-1).astype(np.uint32)

    def getv(ids):
        ids = np.asarray(ids, np.int64)
        out = np.zeros(len(ids), VDT)
        a = ids < nvA
        out[a] = VA[ids[a]]
        b = (ids >= nvA) & (ids < nvA + len(VBn))
        out[b] = VBn[ids[b] - nvA]
        c = ids >= nvA + len(VBn)
        if c.any():
            out[c] = np.array(extra, VDT)[ids[c] - nvA - len(VBn)]
        return out

    def add_verts(arr):
        base = nvA + len(VBn) + len(extra)
        extra.extend(list(arr))
        return base + np.arange(len(arr))

    layer_of = lambda i: new_ids.index(TEX_ALIAS.get(i, i)) + 1      # interiors

    def post7(items):            # the library: the museum doorway's architrave (interior decoration)
        v = IB.decor_hd(museum.LIB, layer_of)
        if len(v):
            ids = add_verts(v).astype(np.uint32)
            items.append(([0, 0.0, 0.0, 0.0, 0.0, 0, 0, 0, 0, 0, 0], [ids, np.zeros(0, np.uint32), np.zeros(0, np.uint32)]))
        return items

    # ---------------- the hall without its crates (HD): see HALL_CRATES and the classic part above
    lay_crate = TA['ids'].index(HALL_CRATE_HD) + 1
    lay_floor = [TA['ids'].index(i) + 1 for i in HALL_FLOOR_HD]
    hall_hd = Counter()

    def drop_crates(q, room):
        if len(q) == 0:
            return q
        tri = q.reshape(-1, 3)
        Vq = getv(tri.reshape(-1)).reshape(-1, 3)
        p = Vq['p'][:, :, :3].astype(float)
        x, y, z = p[:, :, 0] + room.x, p[:, :, 1], p[:, :, 2] + room.z
        hit = ((Vq['n'][:, 0, 3] == lay_crate) & (x.min(1) >= hx0 - 64) & (x.max(1) <= hx1 + 64) &
               (z.min(1) >= hz0 - 64) & (z.max(1) <= hz1 + 64) & (y.min(1) >= 1400) & (y.max(1) <= 2600))
        hall_hd['crate triangles dropped'] += int(hit.sum())
        return tri[~hit].reshape(-1).astype(np.uint32)

    def post11(items):
        """the floor under the crates, its light without their shadows, the sides they hid"""
        room = A.rooms[DOOR_TR1]
        rx0, rx1, rz0, rz1 = HALL_RELIGHT
        work = []
        for rec, outs in items:
            parts = []
            for part in outs:
                q = part.astype(np.int64).reshape(-1, 3)
                V3 = getv(q.reshape(-1)).reshape(-1, 3) if len(q) else np.zeros((0, 3), VDT)
                parts.append([q, V3])
            work.append([rec, parts])

        def world(V3):
            p = V3['p'][:, :, :3].astype(np.int64)
            return p[:, :, 0] + room.x, p[:, :, 1], p[:, :, 2] + room.z

        def cell_tris(lay, cell):                              # (item, part, vertex triples) of a floor cell
            for k, (_rec, parts) in enumerate(work):
                for j, (q, V3) in enumerate(parts):
                    if not len(q):
                        continue
                    x, y, z = world(V3)
                    m = ((y == 2560).all(1) & (V3['n'][:, 0, 3] == lay) & (x.mean(1) // 1024 == cell[0]) &
                         (z.mean(1) // 1024 == cell[1]))
                    if m.any():
                        return k, j, V3[m].copy()
            raise AssertionError(('no HD floor at', cell, lay))

        # 1) the floor where the crates stood: copies of a free cell (the checker, or the runner's next cell)
        sel = []                                               # [item, part, vertex triple, was there]
        for cx, cz in HALL_CRATES:
            donor, _ot = HALL_CARPET.get((cx, cz), (HALL_FLOOR_DONOR, None))
            k, j, D = cell_tris(lay_floor[1] if (cx, cz) in HALL_CARPET else lay_floor[0], donor)
            assert len(D) == 18, (donor, len(D))
            for t in D:
                t = t.copy()
                t['p'][:, 0] += (cx - donor[0]) * 1024
                t['p'][:, 2] += (cz - donor[1]) * 1024
                sel.append([k, j, t, False])
        # 2) every floor triangle of the region leaves its record, to come back relit
        for k, (_rec, parts) in enumerate(work):
            for j, (q, V3) in enumerate(parts):
                if not len(q):
                    continue
                x, y, z = world(V3)
                xm, zm = x.mean(1), z.mean(1)
                m = ((y == 2560).all(1) & np.isin(V3['n'][:, 0, 3], lay_floor) & (xm > rx0) & (xm < rx1) &
                     (zm > rz0) & (zm < rz1))
                for t in np.where(m)[0]:
                    sel.append([k, j, V3[t].copy(), True])
                parts[j] = [q[~m], V3[~m]]
        # 3) the baked light (vertex 'l' and 'c' rgb) over the region: a harmonic fill from its border, where the
        #    floor around keeps its own light. The crates' long shadows go; the light pools blend in smoothly.
        T3 = np.stack([s[2] for s in sel])
        was = np.array([s[3] for s in sel])
        x, _y, z = world(T3)
        key = (x << 20) + z
        uk, inv = np.unique(key.reshape(-1), return_inverse=True)
        inv = inv.reshape(-1, 3)
        ux, uz = uk >> 20, uk & ((1 << 20) - 1)
        col = np.concatenate([T3['l'][:, :, :3], T3['c'][:, :, :3]], 2).astype(float)
        sums = np.zeros((len(uk), 6)); cnt = np.zeros(len(uk))
        np.add.at(sums, inv[was].reshape(-1), col[was].reshape(-1, 6))
        np.add.at(cnt, inv[was].reshape(-1), 1)
        fixed = ((ux <= rx0) | (ux >= rx1) | (uz <= rz0) | (uz >= rz1)) & (cnt > 0)
        val = sums / np.maximum(cnt, 1)[:, None]
        val[cnt == 0] = val[fixed].mean(0)
        e = np.unique(np.sort(np.concatenate([inv[:, [0, 1]], inv[:, [1, 2]], inv[:, [2, 0]]]), 1), axis=0)
        a, b = np.concatenate([e[:, 0], e[:, 1]]), np.concatenate([e[:, 1], e[:, 0]])
        deg = np.bincount(a, minlength=len(uk)).astype(float)
        for _ in range(3000):
            acc = np.stack([np.bincount(a, weights=val[b, c], minlength=len(uk)) for c in range(6)], 1)
            val = np.where(fixed[:, None], val, acc / deg[:, None])
        rgb = np.clip(np.round(val), 0, 255).astype(np.uint8)
        added = {}
        for (k, j, t, _w), tri_k in zip(sel, inv):
            t = t.copy()
            t['l'][:, :3] = rgb[tri_k, :3]
            t['c'][:, :3] = rgb[tri_k, 3:]
            added.setdefault((k, j), []).append(add_verts(t))
        hall_hd['floor triangles relit'] = int(was.sum())
        hall_hd['floor triangles added'] = int((~was).sum())
        hall_hd['relit points'] = int((~fixed).sum())
        # 4) the sides the crates hid: copies of the same wall's face beside them, cut to height
        for axis, plane, a0, a1, y0, y1, sgn, _ot, copies in HALL_FILLS:
            ai, bi = (2, 0) if axis == 'z' else (0, 2)
            made = 0
            for s0, s1, c0, c1, dy, only in copies:
                lays = None if only is None else [TA['ids'].index(i) + 1 for i in only]
                for k, (rec, parts) in enumerate(work):
                    if rec[0] != 0:
                        continue
                    for j, (q, V3) in enumerate(parts):
                        if not len(q):
                            continue
                        W = np.stack(world(V3), 2)
                        nrm = V3['n'][:, 0, ai].astype(int) - 127
                        m = ((np.abs(W[:, :, ai] - plane) <= 2).all(1) & (nrm * sgn > 100) &
                             (W[:, :, bi] >= s0 - 2).all(1) & (W[:, :, bi] <= s1 + 2).all(1) &
                             (W[:, :, 1].max(1) > c0) & (W[:, :, 1].min(1) < c1))
                        if lays is not None:
                            m &= np.isin(V3['n'][:, 0, 3], lays)
                        for t in np.where(m)[0]:
                            poly = [(V3[t, i], float(W[t, i, 0]), float(W[t, i, 1]), float(W[t, i, 2])) for i in range(3)]
                            poly = clip_poly(poly, 'y', '>=', c0, room)
                            poly = clip_poly(poly, 'y', '<=', c1, room) if len(poly) >= 3 else poly
                            if len(poly) < 3:
                                continue
                            vs = []
                            for v, *_ in poly:
                                v = v.copy()
                                v['p'][bi] = int(v['p'][bi]) + (a0 - s0)
                                v['p'][1] = int(v['p'][1]) + dy
                                vs.append(v)
                            vs = np.array(vs, VDT)
                            for i in range(1, len(vs) - 1):
                                added.setdefault((k, j), []).append(add_verts(vs[[0, i, i + 1]]))
                                made += 1
            assert made, ('no HD face to copy for the hall side', axis, plane, a0, a1)
            hall_hd[f'side {axis}={plane} {a0}..{a1} triangles'] = made
        out = []
        for k, (rec, parts) in enumerate(work):
            outs = []
            for j, (q, _V3) in enumerate(parts):
                extra_q = added.get((k, j), [])
                allq = np.concatenate([q.reshape(-1)] + [np.asarray(e, np.int64) for e in extra_q])
                outs.append(allq.astype(np.uint32))
            out.append((rec, outs))
        say('hall crates HD:', dict(hall_hd))
        return out

    # ---------------- TR2's window glass where a TR1 window is: TR2's house had its windows where TR1's are, and
    # each ported facade kept its own pane in front of (or behind) TR1's window, frame and glass: two windows in one
    # opening, the TR2 pane showing through TR1's glass from inside. The see-through panes (type 14, drawn from both
    # sides) of a ported room that lie in the plane of a TR1 window portal, over its width, become solid window faces
    # like their neighbours' (type 3, drawn from outside only): from outside TR2's window, from inside TR1's. Without
    # them there is only a hole in the facade, for TR1's window has no outside. The pane may run past the portal's
    # height (the hall's: the portal is room 10's 256..1280, TR1's window and TR2's pane reach down into room 11's
    # height), so a sector more either way counts.
    panes = {}
    pane_home = {}                   # (TR2 room, number in panes) -> (the house's room, which way is out)
    for ri in range(nA):
        rm = A.rooms[ri]
        for p in rm.portals:
            if not nA <= p['room'] < nA + len(EX) or p['normal'][1] != 0:
                continue
            P = [(v[0] + rm.x, v[1], v[2] + rm.z) for v in p['verts']]
            ax = 0 if p['normal'][0] else 2
            al = 2 - ax
            panes.setdefault(p['room'], []).append((ax, P[0][ax], min(q[al] for q in P), max(q[al] for q in P),
                                                     min(q[1] for q in P), max(q[1] for q in P)))
            pane_home[p['room'], len(panes[p['room']]) - 1] = (ri, -1 if p['normal'][ax] > 0 else 1)
    pane_count = {}
    windows = set()                  # (TR2 room, portal) of the openings with a window in them (not the front door)

    def drop_panes(items, ri, nxt=None):
        rects = panes.get(ri)
        if rects:
            room = A.rooms[ri]
            out = []
            solid = []
            for rec, outs in items:
                if rec[0] in (3, 14):           # a type 3 pane is solid already: only counted
                    new = []
                    for part in outs:
                        q = part.astype(np.int64).reshape(-1, 3)
                        if len(q):
                            Vq = getv(q.reshape(-1)).reshape(-1, 3)
                            W = Vq['p'][:, :, :3].astype(float)
                            W[:, :, 0] += room.x; W[:, :, 2] += room.z
                            hit = np.zeros(len(q), bool)
                            for k, (ax, pl, a0, a1, y0, y1) in enumerate(rects):
                                al = 2 - ax
                                h1 = ((np.abs(W[:, :, ax] - pl) <= 8).all(1) & (W[:, :, al] >= a0 - 16).all(1) &
                                      (W[:, :, al] <= a1 + 16).all(1) & (W[:, :, 1].min(1) >= y0 - 1024) &
                                      (W[:, :, 1].max(1) <= y1 + 1024))
                                if h1.any():
                                    windows.add((ri, k))
                                hit |= h1
                            pane_count[ri] = pane_count.get(ri, 0) + int(hit.sum())
                            if rec[0] == 14:
                                solid.append(q[hit].reshape(-1).astype(np.uint32))
                                shine = rec[1]       # the reflection map's layer, the same for every window
                                q = q[~hit]
                        new.append(q.reshape(-1).astype(np.uint32))
                    outs = new
                if any(len(o) for o in outs):
                    out.append((rec, outs))
            if solid:
                rec3 = [3, shine, 0.0, 1.0, 0.0, 0, 0, 0, 0, 0, 0]
                none = np.zeros(0, np.uint32)
                out.append((rec3, [np.concatenate(solid), none, none]))
            items = out
        return nxt(items) if nxt else items

    # TR1's window frames and glass stand up to 110 units outside the facade (TR1 had nothing out there): from outside
    # their edges hung before TR2's windows as black bars and white rims. They move in behind the facade as they are,
    # and the reveals (which start 342 units inside) shorten to meet them.
    def windows_in(allidx, allv):
        moved = {}
        for out, k in sorted(windows):
            ax, pl, a0, a1, y0, y1 = panes[out][k]
            home, sign = pane_home[out, k]
            al = 2 - ax
            for ri in {home, DOOR_TR1} if home == frontdoor.HALL_HI else {home}:
                room = A.rooms[ri]
                org = (room.x, 0, room.z)
                R = new_rooms[ri]
                ids = [allidx[s[a]:s[a] + s[a + 1]] for s in struct.iter_unpack('<iffffiiiiii', R['r44'])
                       for a in (5, 7, 9)]
                ids = np.unique(np.concatenate(ids)).astype(np.int64)
                p = allv['p'][ids]
                d = (p[:, ax].astype(float) + org[ax] - pl) * sign
                w = p[:, al].astype(float) + org[al]
                m = (d > -342) & (d < 130) & (w > a0 - 330) & (w < a1 + 330) & (p[:, 1] > y0 - 1400) & (p[:, 1] < y1 + 1400)
                if not m.any() or d[m].max() <= -3:
                    continue
                back = d[m].max() + 3
                new = np.interp(d[m], (-342, -40, 130), (-342, -40 - back, 130 - back))
                q = allv['p'][ids[m]]
                q[:, ax] = np.round(new * sign + pl - org[ax]).astype(np.int16)
                allv['p'][ids[m]] = q
                moved[ri, int(a0)] = (int(m.sum()), int(back))
        # the black strips beside them that keep the light out (texture 2), wherever they are along those walls
        planes = {(panes[o][k][0], panes[o][k][1], pane_home[o, k][1]) for o, k in windows}
        black = layer_of(frontdoor.TID_BLACK)
        for ri in range(nA):
            room = A.rooms[ri]
            for ax, pl, sign in planes:
                org, size = (room.x, room.nx) if ax == 0 else (room.z, room.nz)
                if abs((org + 1024 if sign < 0 else org + (size - 1) * 1024) - pl) > 2:
                    continue
                ids = [allidx[s[a]:s[a] + s[a + 1]] for s in struct.iter_unpack('<iffffiiiiii', new_rooms[ri]['r44'])
                       for a in (5, 7, 9)]
                ids = np.unique(np.concatenate(ids)).astype(np.int64)
                d = (allv['p'][ids, ax].astype(float) + org - pl) * sign
                m = (allv['n'][ids, 3] == black) & (d > -3) & (d < 130)
                if m.any():
                    q = allv['p'][ids[m]]
                    q[:, ax] = int(round(-3 * sign + pl - org))
                    allv['p'][ids[m]] = q
                    moved[ri, 'black'] = int(m.sum())
        say('window frames moved in behind the facade (room, start: vertices, units)', moved)

    # TR1 Remastered bakes the view out of the windows into the house rooms' own meshes (rooms 7, 8, 11 and 12
    # reach up to 18 sectors past their walls; the view rooms have no HD mesh). Where that fake garden lies over a
    # ported TR2 room, the real grounds are there now: drop those triangles. Only rooms of the original level, only
    # their original vertices.
    tr2_fp = np.array([(r.x, r.x + r.nx * 1024, r.z, r.z + r.nz * 1024) for r in A.rooms[nA:]], float)
    # measured from the room's INNER wall box (the grid minus its 1-sector wall collar): every real interior detail
    # (frames, glass, recessed doors, the pool trim) stays within 162 of it, every baked garden piece starts >= 170
    # out. The old rule (outer grid + 512, i.e. 1536 past the wall) left baked gravel coplanar with the real
    # courtyard outside the front door and the back windows: z-fighting (B0007, found by the Antigravity agent).
    EXT_MARGIN = 165
    stripped = {}

    def strip_exterior(q, room, ri):
        if len(q) == 0:
            return q
        tri = q.reshape(-1, 3)
        p = VA['p'][tri][:, :, :3].astype(float).mean(1)
        cx = p[:, 0] + room.x; cz = p[:, 2] + room.z
        outside = ((cx < room.x + 1024 - EXT_MARGIN) | (cx > room.x + (room.nx - 1) * 1024 + EXT_MARGIN) |
                   (cz < room.z + 1024 - EXT_MARGIN) | (cz > room.z + (room.nz - 1) * 1024 + EXT_MARGIN))
        over = np.zeros(len(tri), bool)
        for x0, x1, z0, z1 in tr2_fp:
            over |= (cx >= x0) & (cx <= x1) & (cz >= z0) & (cz <= z1)
        drop = outside & over
        stripped[ri] = stripped.get(ri, 0) + int(drop.sum())
        return tri[~drop].reshape(-1)

    new_rooms = []
    idx_parts = []
    cursor = 0

    def emit_room(T, idx, ri, vmap=None, fix=None, dxz=None, lmap=None, post=None):
        nonlocal cursor
        tr = T['rooms'][ri]
        recs = b''
        items = []
        for rec, parts in room_ranges(T, idx, ri):
            if lmap is not None:
                remap_params(rec, lmap)
            elif T is TA:
                remap_params(rec, home_map)
            outs = []
            for part in parts:
                q = part if vmap is None else vmap[part].astype(np.uint32)
                if fix is not None:
                    q = fix(q)
                outs.append(q)
            items.append((rec, outs))
        if post is not None:
            items = post(items)
        for rec, outs in items:
            rec[5] = cursor
            rec[6] = len(outs[0]); rec[7] = cursor + rec[6]
            rec[8] = len(outs[1]); rec[9] = rec[7] + rec[8]
            rec[10] = len(outs[2])
            for q in outs:
                idx_parts.append(q.astype(np.uint32)); cursor += len(q)
            recs += struct.pack('<iffffiiiiii', *rec)
        r28 = bytearray(tr['r28'])
        if dxz:
            for k in range(tr['m']):
                x, y, z = struct.unpack_from('<fff', r28, k * 28)
                struct.pack_into('<fff', r28, k * 28, x + dxz[0], y, z + dxz[1])
        new_rooms.append(dict(n44=len(items), r44=recs, flags=tr['flags'], pad=tr['pad'], m=tr['m'], r28=bytes(r28)))

    FD = frontdoor.FrontDoorHD()
    for ri in range(nA):
        post = None
        if ri == frontdoor.HALL_HI:
            fix = lambda q, r=A.rooms[ri], i=ri: FD.fix_room10(strip_exterior(q, r, i), r, getv, layer_of)
        elif ri == DOOR_TR1:
            fix = lambda q, r=A.rooms[ri], i=ri: drop_crates(
                FD.fix_room11(strip_exterior(q, r, i), r, getv, add_verts, clip_poly, layer_of), r)
            post = post11
        elif ri == museum.LIB:
            def fix(q, r=A.rooms[ri], i=ri):
                q = clip_rect(strip_exterior(q, r, i), r, 'z', 47 * 1024, -1, 43 * 1024, 44 * 1024, museum.TOP_DOOR,
                              museum.F, 'museum door')
                q = drop_box(q, r, 'x', closet.X, 1, closet.PICTURES_HD, 'library pictures')
                return clip_rect(q, r, 'x', closet.X, 1, closet.Z0, closet.Z1, closet.TOP_DOOR, closet.F, 'closet door')
            post = post7
        else:
            fix = lambda q, r=A.rooms[ri], i=ri: strip_exterior(q, r, i)
        emit_room(TA, idxA, ri, fix=fix, post=post)
    say('fake exterior triangles dropped (room: count)', {k: v for k, v in stripped.items() if v})
    # ---------------- the gate and the forecourt (rooms 60, 77): see country.py
    blocks = []                  # vertex arrays of the countryside, after `extra` in the vertex buffer
    tree_proto = []              # (type, params, vertices relative to the trunk base, indices) of one TR2 tree
    foliage_params = []
    gate60 = []

    def post60(items):           # the gate moves to room 77 (swung open there); front door opens into the porch
        out = []
        for rec, outs in items:
            if rec[0] == 6:
                gate60.append(np.concatenate(outs))
            else:
                out.append((rec, outs))
        return FD.post_room60(out, A.rooms[C.r60], getv, add_verts, clip_poly, layer_of, say)

    def post77(items):
        r77, r60 = A.rooms[C.r77], A.rooms[C.r60]
        trunks = np.array([s[:3] for s in C.statics77 if s[5] == country.TREE_STATIC], float)
        keep_tree = trunks[:, 0] < country.CUT_X
        pi = int(np.argmin(np.hypot(trunks[:, 0] - 76288, trunks[:, 2] - 32256)))
        tp = trunks[pi]
        bark = new_ids.index(61) + 1
        out = []
        ncut = nclip = 0
        for rec, outs in items:
            if rec[0] == 6:
                new = []
                for src, room in [(np.concatenate(outs), r77)] + [(g, r60) for g in gate60]:
                    q = src.astype(np.int64).reshape(-1, 3)
                    for t in q:
                        vv = getv(t)
                        wz = vv['p'][:, 2].astype(float).mean() + room.z
                        left = wz < (country.GATE_Z0 + country.GATE_Z1) / 2
                        for j in range(3):
                            X, Z = country.swing_pt(float(vv['p'][j, 0]) + room.x, float(vv['p'][j, 2]) + room.z, left)
                            vv['p'][j, 0] = int(round(X)) - r77.x
                            vv['p'][j, 2] = int(round(Z)) - r77.z
                            nx2, nz2 = country.swing_n(float(vv['n'][j, 0]) - 127, float(vv['n'][j, 2]) - 127, left)
                            vv['n'][j, 0] = int(round(nx2 + 127)); vv['n'][j, 2] = int(round(nz2 + 127))
                        new.append(add_verts(vv))
                out.append((rec, [np.concatenate(new).astype(np.uint32), np.zeros(0, np.uint32),
                                  np.zeros(0, np.uint32)]))
                continue
            newouts = []
            for part in outs:
                q = part.astype(np.int64).reshape(-1, 3)
                if not len(q):
                    newouts.append(part); continue
                V = getv(q.reshape(-1)).reshape(-1, 3)
                cen = V['p'][:, :, :3].astype(float).mean(1)
                cx = cen[:, 0] + r77.x; cz = cen[:, 2] + r77.z
                tree = np.ones(len(q), bool) if rec[0] == 7 else (V['n'][:, 0, 3] == bark)
                owner = np.full(len(q), -1)
                if tree.any():
                    owner[tree] = np.hypot(cx[tree, None] - trunks[None, :, 0], cz[tree, None] - trunks[None, :, 2]).argmin(1)
                pm = owner == pi
                if pm.any():                                       # the prototype tree, relative to its trunk base
                    uniq, inv = np.unique(q[pm].reshape(-1), return_inverse=True)
                    Vp = getv(uniq)
                    for k, o in ((0, r77.x - tp[0]), (1, -tp[1]), (2, r77.z - tp[2])):
                        Vp['p'][:, k] = (Vp['p'][:, k].astype(np.int64) + int(o)).astype(np.int16)
                    tree_proto.append((rec[0], tuple(rec[1:5]), Vp, inv.reshape(-1).astype(np.uint32)))
                    if rec[0] == 7:
                        foliage_params.append(tuple(rec[1:5]))
                drop = tree & ~keep_tree[np.maximum(owner, 0)]
                ncut += int(drop.sum())
                keep = []
                for t in np.where(~drop)[0]:
                    wxs = V['p'][t, :, 0].astype(float) + r77.x
                    if tree[t] or wxs.max() <= country.CUT_X:
                        if tree[t] or wxs.min() < country.CUT_X - 1:
                            keep.append(q[t])
                        continue
                    if wxs.min() >= country.CUT_X:
                        continue
                    poly = [(V[t, j], float(wxs[j]), float(V['p'][t, j, 1]), float(V['p'][t, j, 2]) + r77.z)
                            for j in range(3)]
                    poly = clip_poly(poly, 'x', '<=', country.CUT_X, r77)
                    if len(poly) < 3:
                        continue
                    ids = add_verts([pp[0] for pp in poly]); nclip += 1
                    for k in range(1, len(ids) - 1):
                        keep.append(np.array([ids[0], ids[k], ids[k + 1]]))
                newouts.append(np.array(keep, np.int64).reshape(-1).astype(np.uint32))
            out.append((rec, newouts))
        say(f'country: room {C.r77} cut at x {country.CUT_X}: {ncut} tree triangles gone, {nclip} clipped; '
            f'tree prototype {sum(len(p[3]) for p in tree_proto) // 3} triangles')
        return out

    def town_trees(items, ri):
        """TR2's trees outside its estate wall (rooms 37-40) stood where the town is now: drop every tree whose
        trunk is west of the wall (a tree: its bark's connected pieces; leaves go with the nearest trunk)"""
        room = A.rooms[ri]
        bark, fol = new_ids.index(61) + 1, new_ids.index(867) + 1
        tris = []
        for rec, outs in items:
            for part in outs:
                q = part.astype(np.int64).reshape(-1, 3)
                tris.append(q)
        allq = np.concatenate(tris) if tris else np.zeros((0, 3), np.int64)
        if not len(allq):
            return items
        V = getv(allq.reshape(-1)).reshape(-1, 3)
        lay = V['n'][:, 0, 3]
        isb = lay == bark
        bq = allq[isb]
        if not len(bq):
            return items
        uniq, inv = np.unique(bq.reshape(-1), return_inverse=True)
        lab = np.arange(len(uniq))
        t = inv.reshape(-1, 3)
        while True:                                       # connected pieces of the bark (label propagation)
            m = lab[t].min(1)
            new = lab.copy()
            for j in range(3):
                np.minimum.at(new, t[:, j], m)
            new = new[new]
            if (new == lab).all():
                break
            lab = new
        tl = lab[t[:, 0]]
        cen = V['p'][isb][:, :, :3].astype(float).mean(1)
        trunks = np.array([cen[tl == k].mean(0) for k in np.unique(tl)])
        trunks[:, 0] += room.x; trunks[:, 2] += room.z
        west = trunks[:, 0] < town.WALL_X + 1024           # the town's side, and the wall's top
        out, gone, stray = [], 0, 0
        for rec, outs in items:
            newouts = []
            for part in outs:
                q = part.astype(np.int64).reshape(-1, 3)
                if not len(q):
                    newouts.append(part); continue
                Vq = getv(q.reshape(-1)).reshape(-1, 3)
                c = Vq['p'][:, :, :3].astype(float).mean(1)
                cx, cz = c[:, 0] + room.x, c[:, 2] + room.z
                tree = (rec[0] == 7) | (Vq['n'][:, 0, 3] == bark) | (Vq['n'][:, 0, 3] == fol)
                own = np.hypot(cx[:, None] - trunks[None, :, 0], cz[:, None] - trunks[None, :, 2]).argmin(1)
                drop = tree & west[own]
                stray += int((~tree & (Vq['p'][:, :, 0].astype(float).max(1) + room.x < town.WALL_X - 8)).sum())
                gone += int(drop.sum())
                newouts.append(q[~drop].reshape(-1).astype(np.uint32))
            out.append((rec, newouts))
        say(f'town: room {ri}: {int(west.sum())} of {len(trunks)} trees west of the wall dropped ({gone} triangles); '
            f'{stray} other triangles lie west of the wall')
        return out

    def town_gate(q, r=A.rooms[24]):
        """the gate through room 24's west wall: the wall cut away, and the ivy hanging in front of the opening"""
        # the plane 160 units out from the wall's face: its stones stand up to ~110 proud of it
        q = clip_rect(q, r, 'x', town.WALL_X + 1024 + 160, -1, town.GATE_Z0 * 1024, town.GATE_Z1 * 1024,
                      town.GATE_TOP, town.GY, 'back gate')
        if not len(q) or 1140 not in new_ids:
            return q
        tri = q.reshape(-1, 3)
        Vq = getv(tri.reshape(-1)).reshape(-1, 3)
        p = Vq['p'][:, :, :3].astype(float)
        x, y, z = p[:, :, 0] + r.x, p[:, :, 1], p[:, :, 2] + r.z
        face = town.WALL_X + 1024
        hit = ((Vq['n'][:, 0, 3] == new_ids.index(1140) + 1) & (x.min(1) >= face - 128) & (x.max(1) <= face + 512) &
               (z.mean(1) > town.GATE_Z0 * 1024) & (z.mean(1) < town.GATE_Z1 * 1024) &
               (y.mean(1) > town.GATE_TOP) & (y.mean(1) < town.GY))
        if hit.any():
            say(f'back gate HD: {int(hit.sum())} ivy triangles over the opening dropped')
        return tri[~hit].reshape(-1).astype(np.uint32)

    posts = {C.r60: post60, C.r77: post77}
    for ui, _a, _b in town.UPPER:
        posts[ui] = lambda items, ri=ui: town_trees(items, ri)
    for e in EX:
        emit_room(TB, idxB, e, vmap=vmapB, dxz=(DX, DZ), lmap=lay_map,
                  post=lambda items, ri=newidx[e], nxt=posts.get(newidx[e]): drop_panes(items, ri, nxt),
                  fix=town_gate if newidx[e] == 24 else None)
    say('window panes made solid where a TR1 window is (room: triangles)', pane_count)
    assert set(pane_count) == set(panes) and all(pane_count.values()), ('window without a TR2 pane', panes, pane_count)
    # seal quads in HD: on every sealed portal closed oak shutters, a leaf a block, in the light of the wall round
    # them; a dark quad in the two higher openings (they have TR2's panes before them)
    def shutters(ri, p):
        P = np.array(p['verts'], float)
        ax = int(np.argmax(np.abs(p['normal'])))
        al = 2 - ax
        ids = np.unique(np.concatenate(
            [idxB_all[s[5]:s[5] + s[6]] for s in struct.iter_unpack('<iffffiiiiii', new_rooms[ri]['r44'])]))
        W = getv(ids)
        q = W['p'][:, :3].astype(float)
        a0, a1 = P[:, al].min(), P[:, al].max()
        y0, y1 = P[:, 1].min(), P[:, 1].max()
        near = ((np.abs(q[:, ax] - P[0, ax]) <= 4) & (q[:, al] >= a0 - 700) & (q[:, al] <= a1 + 700) &
                (q[:, 1] >= y0 - 700) & (q[:, 1] <= y1 + 700))
        assert near.any(), ('no wall round a sealed opening', ri, p)
        light = W['l'][near][:, :3].mean(0), W['c'][near][:, :3].mean(0)
        quads = []
        for c0 in np.arange(a0, a1, 1024):
            quad = []
            for a, y, uv in ((c0, y0, (0, 0)), (c0 + 1024, y0, (255, 0)), (c0 + 1024, y1, (255, 255)), (c0, y1, (0, 255))):
                w = np.zeros(3); w[ax] = P[0, ax]; w[al] = a; w[1] = y
                quad.append((w, uv))
            quads.append(quad)
        return quads, light

    idxB_all = np.concatenate(idx_parts)
    nshut = 0
    for ri, plist in seal.items():
        recs = b''
        k = new_rooms[ri]
        for p in [p for p in plist if shutter(p)]:
            n = np.array(p['normal'], float)
            quads, (sun, sky) = shutters(ri, p)
            for quad in quads:
                tri = [(0, 1, 2), (0, 2, 3)]
                c = np.cross(quad[1][0] - quad[0][0], quad[2][0] - quad[0][0])
                if np.sign(np.dot(c, n)) != hd_sign:
                    tri = [(0, 2, 1), (0, 3, 2)]
                base = nvA + len(VBn) + len(extra)
                for w, uv in quad:
                    vv = np.zeros((), VDT)
                    vv['p'][:3] = w.astype(np.int16)
                    vv['n'][:3] = (n * 127 + 127).astype(np.uint8)
                    vv['n'][3] = layer_of(frontdoor.TID_DOOR_IN)
                    vv['l'][:3] = sun.astype(np.uint8); vv['l'][3] = uv[0]
                    vv['c'][:3] = sky.astype(np.uint8); vv['c'][3] = uv[1]
                    extra.append(vv)
                idx_parts.append(np.array([base + a for t3 in tri for a in t3], np.uint32))
                recs += struct.pack('<iffffiiiiii', 0, 0, 0, 0, 0, cursor, 6, cursor + 6, 0, cursor + 6, 0)
                cursor += 6; nshut += 1
                k['n44'] += 1
        for p in [p for p in plist if not shutter(p)]:
            v = [np.array(x, float) for x in p['verts']]
            n = np.array(p['normal'], float)
            tri = [(0, 1, 2), (0, 2, 3)]
            c = np.cross(v[1] - v[0], v[2] - v[0])
            if np.sign(np.dot(c, n)) != hd_sign:
                tri = [(0, 2, 1), (0, 3, 2)]
            base = nvA + len(VBn) + len(extra)
            for j in range(4):
                vv = np.zeros((), VDT)
                vv['p'][:3] = v[j].astype(np.int16)
                vv['n'][:3] = (n * 127 + 127).astype(np.uint8)
                vv['n'][3] = lay_map[layersB[0]]
                vv['l'][:3] = 6; vv['l'][3] = (j in (1, 2)) * 255
                vv['c'][:3] = 6; vv['c'][3] = (j in (2, 3)) * 255
                extra.append(vv)
            q = np.array([base + a for t3 in tri for a in t3], np.uint32)
            idx_parts.append(q)
            recs += struct.pack('<iffffiiiiii', 0, 0, 0, 0, 0, cursor, 6, cursor + 6, 0, cursor + 6, 0)
            cursor += 6
            k['n44'] += 1
        k['r44'] += recs
    say('shutters in the openings of rooms that are not there: leaves', nshut)
    # the countryside rooms; the tree is kept for the town (westborough.py plants it in its parks)
    np.savez(os.path.join(OUT, 'tree_proto.npz'), params=np.array(foliage_params[0], np.float32),
             **{f'{k}_{n}': a for n, (t, p, V, I) in enumerate(tree_proto)
                for k, a in (('type', np.array([t])), ('p', np.array(p, np.float32)), ('V', V), ('I', I))})
    hd = C.hd_rooms(lambda i: new_ids.index(i) + 1, tree_proto, foliage_params[0])
    ms = C.index_of('MS')
    hd[ms] = WP.cut_ms(hd[ms], A.rooms[ms])                # the mountain's sea-cliff skirt, where the tunnel goes
    nnew = 0
    for r in C.rooms:
        merged = {}
        for rtype, params, V, I in hd[r['index']]:
            merged.setdefault((rtype, tuple(params)), []).append((V, I))
        recs = b''
        for (rtype, params), lst in merged.items():
            q = []
            for V, I in lst:
                base = nvA + len(VBn) + len(extra) + sum(len(b) for b in blocks)
                blocks.append(V)
                q.append(I.astype(np.int64) + base)
            q = np.concatenate(q).astype(np.uint32)
            idx_parts.append(q)
            if rtype in coast.BLEND_TYPES:          # blended layers: the third index range
                recs += struct.pack('<iffffiiiiii', rtype, *params, cursor, 0, cursor, 0, cursor, len(q))
            else:
                recs += struct.pack('<iffffiiiiii', rtype, *params, cursor, len(q), cursor + len(q), 0, cursor + len(q), 0)
            cursor += len(q); nnew += len(q)
        new_rooms.append(dict(n44=len(merged), r44=recs, flags=0, pad=new_rooms[C.r77]['pad'], m=0, r28=b''))
    say('country HD: indices', nnew, 'vertices', sum(len(b) for b in blocks))
    # the interiors (museum, nave, tower): one opaque record each, their lights, zero ambient cubes
    ihd = IB.hd(layer_of)
    for r in IB.rooms.values():
        v, r28, m, _ = ihd[r.index]
        assert r.index == len(new_rooms), (r.key, r.index, len(new_rooms))
        base = nvA + len(VBn) + len(extra) + sum(len(b) for b in blocks)
        blocks.append(v)
        q = (np.arange(len(v)) + base).astype(np.uint32)
        idx_parts.append(q)
        recs = struct.pack('<iffffiiiiii', 0, 0, 0, 0, 0, cursor, len(q), cursor + len(q), 0, cursor + len(q), 0)
        cursor += len(q)
        new_rooms.append(dict(n44=1, r44=recs, flags=0, pad=new_rooms[museum.LIB]['pad'], m=m, r28=r28))
        say(f'interior HD {r.key}: room {r.index}, {len(v) // 3} triangles, {m} lights')
    # the town: one opaque record a room, lit by its vertices (the sun's light and the sky's), no lights
    thd = TW.hd_town(layer_of, TL)
    for r in TW.rooms.values():
        v = thd[r.index]
        assert r.index == len(new_rooms), (r.key, r.index, len(new_rooms))
        base = nvA + len(VBn) + len(extra) + sum(len(b) for b in blocks)
        blocks.append(v)
        q = (np.arange(len(v)) + base).astype(np.uint32)
        idx_parts.append(q)
        recs = struct.pack('<iffffiiiiii', 0, 0, 0, 0, 0, cursor, len(q), cursor + len(q), 0, cursor + len(q), 0)
        cursor += len(q)
        new_rooms.append(dict(n44=1, r44=recs, flags=0, pad=new_rooms[C.r77]['pad'], m=0, r28=b''))
    # TR2's Great Wall: the tunnel, then the WALL rooms (wallport.py), records with all three index ranges
    secB0 = np.cumsum([0] + [r.nz * r.nx for r in B.rooms])
    smp = whitelight.cube(TB['amb'][(secB0[98] + 3 * A.rooms[C.r77].nz + 10) * 24:(secB0[98] + 3 * A.rooms[C.r77].nz + 11) * 24])
    whd = WP.hd(CL, layer_of, smp, coastland.Tris)
    nwall = 0
    for ni, recs, r28, m, rflags, pad, _amb in whd:
        assert ni == len(new_rooms), (ni, len(new_rooms))
        rb = b''
        for head, V, parts in recs:
            base = nvA + len(VBn) + len(extra) + sum(len(b) for b in blocks)
            blocks.append(V)
            q = [pt.astype(np.int64) + base for pt in parts]
            rec = [head[0], *head[1:5], cursor, len(q[0]), cursor + len(q[0]), len(q[1]),
                   cursor + len(q[0]) + len(q[1]), len(q[2])]
            for pt in q:
                idx_parts.append(pt.astype(np.uint32)); cursor += len(pt); nwall += len(pt)
            rb += struct.pack('<iffffiiiiii', *rec)
        new_rooms.append(dict(n44=len(recs), r44=rb, flags=rflags, pad=new_rooms[C.r77]['pad'] if pad is None else pad,
                              m=m, r28=r28))
    say('Great Wall HD: rooms', len(whd), 'indices', nwall)

    def sky_post(items):                                   # the endless sea inside the dome (seasky.py)
        nv = 0
        for rtype, params, V in seasky.records(CL, coast.SUN_AZ, coast.SUN_EL):
            base = nvA + len(VBn) + len(extra) + sum(len(b) for b in blocks)
            blocks.append(V)
            q = (np.arange(len(V)) + base).astype(np.uint32)
            e = np.zeros(0, np.uint32)
            items.append(([rtype, *params, 0, 0, 0, 0, 0, 0], [e, e, q] if rtype in coast.BLEND_TYPES else [q, e, e]))
            nv += len(V)
        say('sky sea: records', len(items), 'vertices', nv)
        return items
    # the sky room stays last. Without its sea layers (B0003): TR1 does not draw a sky room's blended records
    # around the camera but in the world at the origin of the room drawn last (an opaque black stepped disc hung
    # over the town by the estate wall); no vanilla TR1 sky has any. The dome's painted sea and the coast rooms'
    # own moving sea stay. sky_post is kept for a future camera-centred draw.
    emit_room(TA, idxA, nA)

    allidx = np.concatenate(idx_parts).astype('<u4')
    allv = np.concatenate([VA, VBn] + ([np.array(extra, VDT)] if extra else []) + blocks)
    assert allidx.max() < len(allv)
    windows_in(allidx, allv)
    # (the garden's rooms and the outside of the house: the coast's, from 87, are coastland.py's)
    say('white daylight:', whitelight.turn(allidx, allv, [new_rooms[r]['r44'] for r in range(nA, 87) if A.rooms[r].flags & 0x100]), 'corners')
    # one record per distinct vertex that an index uses, in first-use order: the vertices are room-relative bytes,
    # so equal records mean the same thing in any room. Keeps the TRG small (the engine's limit: see below).
    nv0 = len(allv)
    used = np.unique(allidx)
    raw = packed_vertices(allv)
    _, first, inv = np.unique(raw[used], return_index=True, return_inverse=True)
    order = np.argsort(first, kind='stable')
    rank = np.empty_like(order); rank[order] = np.arange(len(order))
    remap = np.full(nv0, -1, np.int64); remap[used] = rank[inv.ravel()]
    allidx = remap[allidx].astype('<u4'); allv = raw[used[first[order]]]
    assert allidx.max() < len(allv)
    say(f'HD vertices merged: {nv0} -> {len(allv)}')
    blob = struct.pack('<II', len(allidx), len(allv)) + allidx.tobytes() + allv.tobytes()
    # per-sector ambient cubes, in room order
    secB = np.cumsum([0] + [r.nz * r.nx for r in B.rooms])
    # rooms 76 and 77 lost columns at their east end (sectors are x-major: the first columns stay)
    amb = TA['amb'] + b''.join(TB['amb'][secB[e] * 24:secB[e] * 24 + A.rooms[newidx[e]].nx * A.rooms[newidx[e]].nz * 24]
                               for e in EX)
    r77 = A.rooms[C.r77]
    sample = whitelight.cube(TB['amb'][(secB[98] + 3 * r77.nz + 10) * 24:(secB[98] + 3 * r77.nz + 11) * 24])
    amb += C.amb(sample)
    amb += b''.join(ihd[r.index][3] for r in IB.rooms.values())
    amb += b''.join(sample * (r.nx * r.nz) for r in TW.rooms.values())       # the town: the forecourt's sunny cube
    amb += b''.join(w[6] for w in whd)                                          # the tunnel, the Great Wall
    nsec = sum(r.nz * r.nx for r in A.rooms)
    assert len(amb) == nsec * 24
    T = dict(TA)
    T.update(nsec=nsec, amb=amb, rooms=new_rooms, ids=new_ids, blob=blob, cnt1c=sum(r['m'] for r in new_rooms))
    # distance haze: the first 40-byte global record's rgb is the colour distant things fade to (its range is
    # fixed in the engine). GYM's was a dark blue-grey (0.014, 0.020, 0.022), a black band over the parkland;
    # 0.1 shows as ~80/255 on screen. A light grey-blue reads as an English summer haze.
    r0 = bytearray(T['rec28'][:40])
    struct.pack_into('<3f', r0, 24, *coast.FOG_RGB)
    T['rec28'] = bytes(r0) + T['rec28'][40:]
    # the sun the engine lights moving things with (direction toward the light?, colour)
    T['glob'] = struct.unpack('<6i', struct.pack('<6f', *coast.SUN_DIR, *coast.SUN_RGB))
    say('fog', coast.FOG_RGB, 'sun', coast.SUN_DIR, coast.SUN_RGB)
    say(f'TRG: rooms {len(new_rooms)}, indices {len(allidx)}, vertices {len(allv)} ({len(extra)} new), '
        f'sectors {nsec}')

    # ---------------- write
    # the coast's sound: details + sources in the level, clips appended to a copy of the original MAIN.SFX
    coastsnd.apply(A, say)
    sfx_orig = os.path.join(HERE, 'backup', 'MAIN.SFX')
    if not os.path.exists(sfx_orig):
        sfx_orig = os.path.join(GAME, '1', 'SFX', 'MAIN.SFX')
    coastsnd.write_sfx(sfx_orig, os.path.join(OUT, 'MAIN.SFX'), say)
    homesound.write(os.path.join(OUT, 'SOUND'), say)
    big = [(i, len(rm.verts)) for i, rm in enumerate(A.rooms) if len(rm.verts) > 4096]
    assert not big, f'classic rooms over the engine limit of 4096 vertices: {big}'
    # TR1's loader reads at most 4096 object textures (tomb1_orig 0x180090eb0: past that it skips the read without
    # seeking, so the rest of the level is read from the wrong place) and 128 texture pages (0x180093640, less the
    # pages it may add itself)
    assert len(A.objtex) <= 4096, ('too many object textures', len(A.objtex))
    assert len(A.tiles8) <= 120, ('too many texture pages', len(A.tiles8))
    phd = write_tr1(A)
    open(os.path.join(OUT, 'GYM.PHD'), 'wb').write(phd)
    trg = write_trg(T)
    # The game alone refuses a TRG over 64 MiB and draws the classic rooms instead, which have no sky room: the black
    # sky and missing sea of 2026-12-10. TRR's proxy (src/trg_size.h) takes up to 2 GiB - 1; over 64 MiB needs it.
    assert len(trg) < (2 << 30) - 1, f'GYM.TRG {len(trg)} bytes: over the engine\'s 2 GiB'
    say(f'GYM.TRG {len(trg)} bytes ({len(trg) / (1 << 20):.1f} MiB{"; over 64 MiB: needs TRR" if len(trg) > 64 << 20 else ""})')
    open(os.path.join(OUT, 'GYM.TRG'), 'wb').write(trg)
    open(os.path.join(OUT, 'GYM.TEX'), 'wb').write(write_tex(tex_ids, tex_lay))
    E.write(OUT)
    assert len(tex_lay) == len(A.objtex)
    say(f'PHD: rooms {len(A.rooms)}, tiles {len(A.tiles8)}, objtex {len(A.objtex)}, floordata {len(A.floordata)}, '
        f'boxes {len(A.boxes)}, statics {len(A.staticmeshes)}, size {len(phd)}')
    say('HD textures copied:', len(os.listdir(os.path.join(OUT, 'TEX'))), 'map', hd_map)
    # sanity: read back
    R = read_level(os.path.join(OUT, 'GYM.PHD'))
    assert len(R.rooms) == len(A.rooms)
    read_trg(os.path.join(OUT, 'GYM.TRG'))
    open(os.path.join(OUT, 'build.log'), 'w').write('\n'.join(log))


def clip_poly(poly, axis, op, val, room):
    """Sutherland-Hodgman clip of [(vertex, wx, wy, wz)] keeping axis op val; interpolates the vertex record."""
    ai = {'x': 1, 'y': 2, 'z': 3}[axis]
    inside = (lambda q: q[ai] <= val) if op == '<=' else (lambda q: q[ai] >= val)
    out = []
    for k in range(len(poly)):
        a, b = poly[k], poly[(k + 1) % len(poly)]
        ia, ib = inside(a), inside(b)
        if ia:
            out.append(a)
        if ia != ib:
            t = (val - a[ai]) / (b[ai] - a[ai])
            out.append(lerp_v(a, b, t, room))
    return out


def lerp_v(a, b, t, room):
    va, vb = a[0], b[0]
    v = np.zeros((), VDT)
    for f in ('p', 'n', 'l', 'c'):
        v[f] = np.round(va[f].astype(float) * (1 - t) + vb[f].astype(float) * t).astype(v[f].dtype)
    v['n'][3] = va['n'][3]
    wx = a[1] + (b[1] - a[1]) * t; wy = a[2] + (b[2] - a[2]) * t; wz = a[3] + (b[3] - a[3]) * t
    v['p'][0] = int(round(wx - room.x)); v['p'][1] = int(round(wy)); v['p'][2] = int(round(wz - room.z))
    return (v, wx, wy, wz)


if __name__ == '__main__':
    main()
