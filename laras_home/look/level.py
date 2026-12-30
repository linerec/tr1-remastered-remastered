"""One level of the installed game as one file for the look-round page (serve.py): rooms as the TRG holds them, the
things in them with their waiting motion, the sectors to walk on. Reads only; what it writes stays on this computer.

    python level.py GAME_FOLDER GAME LEVEL OUT      (GYM as game 1's level is Lara's Home)

OUT: u32 length of the JSON, the JSON, then its arrays; "parts" gives each [offset from the end of the JSON, bytes]."""
import json
import re
import struct
import sys
import time
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent)]
from assetlib.importer import _select_idle_anim_rel  # noqa: E402
from assetlib.objnames import OBJECT_TABLES  # noqa: E402
from assetlib.readers import AnimSet, parse_floordata, read_map, read_pdp_raw, read_trg, read_trm  # noqa: E402
from npcanim import decode_frame, matrices  # noqa: E402
from objimport import tr2_frame_to_tr1  # noqa: E402
from trlev import read_level  # noqa: E402

LAYER_PARAMS = {3: (1,), 10: (1,), 11: (1,), 12: (1,), 14: (1,), 17: (1,), 19: (1,), 13: (1, 2, 3), 20: (1, 2)}
WIDE = 100               # Kingsmere's own two flat rooms: the town has a page of its own
BONES = 33
ENGINE_IDS = (0, 0x2323, 0x238A, 8999)
MODEL = np.dtype([('p', '<f4', 3), ('uv', '<f4', 2), ('n', 'i1', 4), ('j', 'u1', 4), ('w', 'u1', 4), ('l', '<f4')])


def files(game, g, name):
    d = Path(game) / str(g) / 'DATA' / name
    return d.with_suffix('.PHD' if g == 1 else '.TR2'), d.with_suffix('.TRG'), d.with_suffix('.PDP'), d.with_suffix('.MAP')


def sectors(L, ver):
    """Per sector: floor, ceiling (clicks), room below, above, the four corners' drops; and the room its wall leads to."""
    small, doors, at = [], [], []
    cache = {}
    n = 0
    for r in L.rooms:
        if r.nx > WIDE:
            at.append(-1)
            continue
        at.append(n)
        n += len(r.sectors)
        for fd, _, below, floor, above, ceil in r.sectors:
            if fd not in cache:
                door, c = -1, [0] * 8
                for w, data in parse_floordata(L.fd, fd, ver):
                    f = w & 31
                    if f == 1:
                        door = data[0]
                    elif f in (2, 3):
                        sx, sz = struct.unpack('<bb', struct.pack('<H', data[0]))
                        k = 0 if f == 2 else 4
                        for i, (x, z) in enumerate(((0, 0), (0, 1), (1, 0), (1, 1))):
                            if f == 3:
                                x = 1 - x      # a ceiling rises where a floor would sink, the other way along x
                            c[k + i] = (-sx * x if sx < 0 else sx * (1 - x)) + (-sz * z if sz < 0 else sz * (1 - z))
                    elif 7 <= f <= 18 and data:
                        d = data[0]
                        v = [(d >> 4) & 15, (d >> 8) & 15, d & 15, d >> 12]          # x0z0 x0z1 x1z0 x1z1
                        k = 0 if f in (7, 8, 11, 12, 13, 14) else 4
                        c[k:k + 4] = [max(v) - q for q in v] if k == 0 else v
                cache[fd] = door, [min(255, max(0, q)) for q in c]
            door, c = cache[fd]
            small.append(struct.pack('<bbBB8B', floor, ceil, below, above, *c))
            doors.append(door)
    return at, b''.join(small), np.array(doors, '<i2').tobytes()


def posed(items, quest):
    """The motion the people of a quest file wait in: item's index -> animation. A parishioner sits, he does not stand."""
    out = {}
    for block in re.split(r'^\[', quest.read_text(encoding='utf-8'), flags=re.M)[1:] if quest.is_file() else ():
        if not block.startswith('npc '):
            continue
        v = dict(re.findall(r'^(object|near|idle)\s*=\s*([-\d. ]*\d)', block, re.M))
        if 'object' in v and 'idle' in v:
            here = [float(q) * 1024 for q in v['near'].split()[:2]] if 'near' in v else None
            all_ = [n for n, it in enumerate(items) if it[0] == int(v['object'])]
            if here:
                all_ = [n for n in all_ if abs(items[n][2] - here[0]) + abs(items[n][4] - here[1]) < 400]
            if len(all_) == 1 or here:
                out.update((n, int(v['idle'])) for n in all_)
    return out


def models(L, S, game, g, mp, ids, ver, want):
    """The things: one model per kind, skinned; its waiting motion as rows of 3x4 matrices."""
    table, item = {**OBJECT_TABLES[g], **({k: (f'TEMP{k - 179}',) * 3 + ('human_npc',) for k in range(184, 189)} if g == 1 else {})}, Path(game) / str(g) / 'ITEM'
    slot = {i: n + 1 for n, i in reversed(list(enumerate(ids)))}
    V, I, rows, kinds, miss = [], [], [], {}, []
    still = np.zeros((BONES, 3, 4), np.float32)
    still[:, 0, 0] = still[:, 1, 1] = still[:, 2, 2] = 1
    nv = ni = nrow = 0
    for k in sorted({it[0] for it in L.items}):
        name = table.get(k, ('?',))[0]
        file = item / (mp.get(name, name) + '.TRM')
        mov = S.moveable_by_id(k)
        if k == 0 or not file.is_file():
            if k:
                miss.append(f'{k}:{name}')
            continue
        try:
            T = read_trm(file)
        except (ValueError, struct.error) as e:
            miss.append(f'{name}:{e}')
            continue
        if T.is_dummy:
            continue
        for i in T.tex_ids:
            if i not in slot:
                ids.append(i)
                slot[i] = len(ids)
        local = np.array([0] + [slot[i] for i in T.tex_ids], np.float32)
        v = np.zeros(len(T.positions), MODEL)
        v['p'], v['uv'] = T.positions, T.uvs
        v['n'][:, :3] = np.clip(np.round(T.normals * 127), -127, 127)
        v['j'][:, :3], v['w'][:, :3] = T.joints, T.weights
        v['l'] = local[np.minimum(T.layers, len(local) - 1)]
        subs = []
        for s in T.shaders:
            p, a = [round(float(q), 5) for q in s['params']], s['idx_ranges']
            for q in LAYER_PARAMS.get(s['type'], ()):
                n = int(p[q - 1] + .5)
                if 0 < n < len(local):
                    p[q - 1] = float(local[n])
            subs.append([s['type'], *p, ni + a[0], a[1], a[3], a[5]])
        # the pose: the waiting motion's frames, else as the model lies; one more for whoever waits another way
        poses, first = {}, None
        for rel in [None] + sorted({want[n] for n, it in enumerate(L.items) if it[0] == k and n in want}):
            frames, rate = [], 1
            if mov and mov[5] != 0xFFFF and mov[1] <= BONES:
                try:
                    a = S.anims[mov[5] + (_select_idle_anim_rel(S, mov) if rel is None else rel)]
                    rate = max(1, a[1])
                    step = 20 + 4 * mov[1] if ver == 1 else 2 * a[2]
                    rest = [p for p, _ in matrices(S, mov, (0, 0, 0), np.zeros((mov[1], 3)))]       # the model lies whole, every joint unturned
                    for f in range(min(400, max(1, (a[7] - a[6]) // rate + 1))):
                        b = S.frames if ver == 1 else tr2_frame_to_tr1(S.frames, a[0] + f * step, mov[1])
                        M = still.copy()
                        for j, (p, R) in enumerate(matrices(S, mov, *decode_frame(b, a[0] + f * step if ver == 1 else 0, mov[1]))):
                            M[j, :, :3], M[j, :, 3] = R, p - R @ rest[j]
                        frames.append(M)
                except (AssertionError, struct.error, IndexError) as e:
                    miss.append(f'{name} pose:{e}')
            frames = frames or [still]
            first = frames[0] if first is None else first
            poses['' if rel is None else rel] = [nrow, len(frames), rate]
            rows += frames
            nrow += len(frames)
        lie = np.einsum('nij,nj->ni', first[np.minimum(T.joints[:, 0], BONES - 1)], np.c_[T.positions, np.ones(len(T.positions), np.float32)])
        kinds[k] = dict(name=name, file=file.stem, subs=subs, poses=poses, box=[round(float(q)) for q in (*lie.min(0), *lie.max(0))])
        V.append(v)
        I.append(T.indices.astype(np.uint32) + nv)
        nv, ni = nv + len(v), ni + len(T.indices)
    none = np.zeros((1, BONES, 3, 4), np.float32)
    return (kinds, np.concatenate(V).tobytes() if V else b'', np.concatenate(I).tobytes() if I else b'',
            (np.array(rows) if rows else none).astype('<f4').tobytes(), miss)


def build(game, g, name, out, say=print):
    t = time.time()
    g = int(g)
    phd, trg, pdp, mpf = files(game, g, name)
    L, T = read_level(str(phd)), read_trg(trg)
    ver = g
    L.fd = L.floordata if isinstance(L.floordata, (list, tuple)) else list(np.frombuffer(L.floordata[1] if isinstance(L.floordata, tuple) else L.floordata, '<u2'))
    S = AnimSet(read_pdp_raw(pdp)) if pdp.is_file() else AnimSet(L)
    blob, ni, nv = T['blob'], T['nidx'], T['nvert']
    I = np.frombuffer(blob, '<u4', ni, 8)
    P = np.frombuffer(blob, np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('r', 'V8')]), nv, 8 + 4 * ni)
    p3 = P['p'][:, :3]
    subs, turn = [], [0, 0]
    for r, room in enumerate(T['rooms']):
        for k in range(max(0, room['n44'])):
            a = struct.unpack_from('<iffffiiiiii', room['r44'], k * 44)
            n = a[6] + a[8] + a[10]
            if not n:
                continue
            q = p3[I[a[5]:a[5] + n]]
            subs.append([r, a[0], *(round(v, 5) for v in a[1:5]), a[5], a[6], a[8], a[10], *q.min(0).tolist(), *q.max(0).tolist()])
            if a[0] == 0 and a[6] >= 300 and len(subs) < 60:
                f = q[:300].reshape(-1, 3, 3).astype(float)
                m = P['n'][I[a[5]:a[5] + 300:3]][:, :3].astype(float) - 127
                s = (np.cross(f[:, 1] - f[:, 0], f[:, 2] - f[:, 0]) * m).sum(1)
                turn[0] += int((s > 0).sum())
                turn[1] += int((s < 0).sum())
    ids = list(T['ids']) + [i for i in ENGINE_IDS]
    want = posed(L.items, HERE.parent / 'quests' / 'home.quest') if (g, name) == (1, 'GYM') else {}
    kinds, mv, mi, rows, miss = models(L, S, game, g, read_map(mpf), ids, ver, want)
    at, small, doors = sectors(L, ver)
    cubes = np.frombuffer(T['amb'], np.uint8).reshape(-1, 6, 4)[:, :, :3]
    first = np.cumsum([0] + [len(r.sectors) for r in L.rooms])
    items, shine = [], {}

    def walls(r):
        """A room built without such light: what its own floor and walls show, all round."""
        if r not in shine:
            q = [I[u[6]:u[6] + u[7]] for u in subs if u[0] == r and u[7]]
            v = P['r'][np.concatenate(q)].copy().view(np.uint8).reshape(-1, 8) / 255. if q else np.full((1, 8), .4)
            shine[r] = np.round(255 * ((v[:, :3] ** 2.2 + v[:, 4:7] ** 2.2).mean(0)) ** (1 / 2.2)).tolist()
        return shine[r]

    for n, it in enumerate(L.items):
        k, r, x, y, z, a = it[:6]
        R = L.rooms[r]
        if k not in kinds and k != 0 or k and len(L.rooms) > 1 and not R.portals:      # (a room without a way in is where the game keeps things)
            continue
        c = min(max((x - R.x) >> 10, 0), R.nx - 1) * R.nz + min(max((z - R.z) >> 10, 0), R.nz - 1)
        # A sector closed by a pew or a bench holds no light: the nearest one of the room that does.
        room = cubes[first[r]:first[r + 1]]
        if len(room) and not room[c].any():
            lit = np.flatnonzero(room.any((1, 2)))
            if len(lit):
                c = lit[np.argmin((lit // R.nz - c // R.nz) ** 2 + (lit % R.nz - c % R.nz) ** 2)]
        cube = room[c].reshape(-1).tolist() if len(room) and room[c].any() else walls(it[1]) * 6
        items.append([n, k, r, x, y, z, round(a * 360 / 65536, 1), cube, want.get(n, '')])
    light = cubes.copy()                                              # what the game lights her with, a sector each; a room without any: as its things have it
    for r in range(len(L.rooms)):
        if first[r + 1] > first[r] and not light[first[r]:first[r + 1]].any():
            light[first[r]:first[r + 1]] = np.array(walls(r)).clip(0, 255).astype(np.uint8)
    other = sorted({r.alt for r in L.rooms if r.alt >= 0})
    rooms = [[r.x, r.z, r.nx, r.nz, r.yt, r.yb, r.flags, r.alt, at[i],
              [[q['room'], *q['normal'], *(c for v in q['verts'] for c in v)] for q in r.portals]] for i, r in enumerate(L.rooms)]
    glob = struct.unpack('<6f', struct.pack('<6i', *T['glob']))
    head = dict(game=g, level=name, rooms=rooms, other=other, subs=subs, sky=len(T['rooms']) - 1, tex=ids, kinds=kinds, items=items,
                sun=[round(v, 4) for v in glob], turn=1 if turn[0] > turn[1] else -1, bones=BONES, counts=[ni, nv])
    parts = dict(index=blob[8:8 + 4 * ni], vertex=blob[8 + 4 * ni:], small=small, doors=doors, mvertex=mv, mindex=mi, rows=rows, amb=light.tobytes())
    o = 0
    head['parts'] = {}
    for k, b in parts.items():
        head['parts'][k] = [o, len(b)]
        o += len(b) + -len(b) % 16
    j = json.dumps(head, ensure_ascii=False, separators=(',', ':')).encode()
    j += b' ' * ((-4 - len(j)) % 16)
    out = Path(out)
    out.parent.mkdir(parents=True, exist_ok=True)
    tmp = out.with_suffix('.new')
    with tmp.open('wb') as f:
        f.write(struct.pack('<I', len(j)) + j)
        for b in parts.values():
            f.write(b)
            f.write(b'\0' * (-len(b) % 16))
    tmp.replace(out)
    say(f'{name}: {len(rooms)} rooms, {len(subs)} pieces, {ni // 3} triangles, {len(ids)} pictures, {len(items)} things of {len(kinds)} kinds, '
        f'winding {turn}, {len(j) >> 10} KB head, {o >> 20} MB, {time.time() - t:.1f} s; without a model: {", ".join(miss) or "none"}')


if __name__ == '__main__':
    build(*sys.argv[1:5])
