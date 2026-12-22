"""The town and the countryside, recorded as changes to the first Home build. Developer side only.

home_compile.py rebuilds the level of version 3.0 from the player's own games. Later map work is stored on top of
that result, so a payload never holds a model of the games:

- a corrected vertex is stored as the difference to the one the first build makes,
- a triangle the map keeps is a position in the first build's index buffer,
- a tree is the ASSAULT tree again, with a place, a size, a turn and a tint,
- only geometry TRR made itself (streets, houses, walls, fields) is stored as such.

Vertices of the first build keep their numbers, also the few nothing draws any more, so the map tools can go on from
the built file and encode() can read it again. Own vertices, trees and triangles get their own order. rebuild() is the twin of src/home_town.h; encode() checks its
own output with it and home_update.py pins the hash of the file.
"""
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import home_tree  # noqa: E402
import trg  # noqa: E402

RECORD = struct.Struct('<iffffiiiiii')
BASE, OWN, TREE = 0, 1, 2
TRUNK, LEAVES = 60, 61
PARTS = ((705, 894), (2700, 3456))  # vertices, triangles
POSE = struct.Struct('<I9d')
MAGIC = 0x314E5754  # TWN1


def split(data):
    """Bytes of a TRG before the vertex pool's counts, the indices and the raw vertex rows."""
    table = trg.parse_trg(data)
    at = table['blob_at']
    ni, nv = struct.unpack_from('<II', data, at)
    index = np.frombuffer(data, '<u4', ni, at+8)
    rows = np.frombuffer(data, 'u1', nv*20, at+8+4*ni).reshape(-1, 20)
    if at+8+4*ni+20*nv != len(data):
        raise ValueError('unexpected bytes after the vertices')
    return table, index, rows


def prototype(game):
    """The tree's two parts as raw rows round its foot, and their triangles. As in home_tree.generate."""
    src = trg.read_trg(Path(game)/'2/DATA/ASSAULT.TRG', False)
    ni, nv = struct.unpack_from('<II', src['blob'])
    index = np.frombuffer(src['blob'], '<u4', ni, 8)
    rows = np.frombuffer(src['blob'], 'u1', nv*20, 8+4*ni).reshape(-1, 20)
    out = []
    for n, (ids, offsets) in enumerate(home_tree.prototype(Path(game))):
        v = rows[ids].copy()
        p = v[:, :6].copy().view('<i2').astype(np.int32)-(5632, 2304, 1536)
        v[:, 11] = TRUNK+n
        tri = np.searchsorted(ids, index[((offsets-src['blob_at']-8)//4)[:, None]+np.arange(3)])
        if (len(v), len(tri)) != PARTS[n]:
            raise ValueError('unexpected tree')
        out.append((v, p, tri.astype('<u4')))
    return out


def grow(part, pose):
    """One part at a pose (x, y, z, a, b, sy, r, g, b): a, b are size*cos and size*sin of the turn."""
    v, p, _ = part
    x, y, z, a, b, sy, *tint = pose
    out = v.copy()
    px, py, pz = p.T.astype(float)
    pos = np.stack([np.rint(px*a-pz*b+x), np.rint(py*sy+y), np.rint(px*b+pz*a+z)], 1)
    if np.abs(pos).max() > 32767:
        raise ValueError('tree outside its room')
    out[:, :6] = pos.astype('<i2').view('u1').reshape(-1, 6)
    s = np.sqrt(a*a+b*b)
    nx, nz = v[:, 8].astype(float)-127, v[:, 10].astype(float)-127
    out[:, 8] = np.clip(np.rint(nx*(a/s)-nz*(b/s)+127), 0, 254)
    out[:, 10] = np.clip(np.rint(nx*(b/s)+nz*(a/s)+127), 0, 254)
    if tint != [1., 1., 1.]:
        for k, t in enumerate(tint):
            for at in (12, 16):
                out[:, at+k] = np.clip(v[:, at+k].astype(float)*t, 0, 255).astype('u1')
    return out


def _settle(m, want, x):
    """Move a least-squares solution until every rounded coordinate comes out as in the map."""
    for _ in range(4000):
        r = m@x-want
        k = np.abs(r).argmax()
        if abs(r[k]) < .4999:
            break
        x = x-m[k]*((r[k]-np.sign(r[k])*.47)/(m[k]@m[k]))
    return x


def fit(part, rows):
    """The pose of a grown part. Any row it does not match exactly becomes a correction later."""
    v, p, _ = part
    q = rows[:, :6].copy().view('<i2').astype(float)
    px, py, pz = p.T.astype(float)
    one, zero = np.ones(len(p)), np.zeros(len(p))
    m = np.concatenate([np.stack([px, -pz, one, zero], 1), np.stack([pz, px, zero, one], 1)])
    want = np.concatenate([q[:, 0], q[:, 2]])
    a, b, x, z = _settle(m, want, np.linalg.lstsq(m, want, rcond=None)[0])
    m = np.stack([py, one], 1)
    sy, y = _settle(m, q[:, 1], np.linalg.lstsq(m, q[:, 1], rcond=None)[0])
    tint = []
    for k in range(3):
        old = np.concatenate([v[:, 12+k], v[:, 16+k]]).astype(float)
        new = np.concatenate([rows[:, 12+k], rows[:, 16+k]]).astype(float)
        use = (old > 0) & (new < 255)
        lo, hi = (new[use]/old[use]).max(), ((new[use]+1)/old[use]).min()
        tint.append(1. if (old == new).all() else (lo+hi)/2 if lo < hi else float(np.median((new[use]+.5)/old[use])))
    return (x, y, z, a, b, sy, *tint)


def records(table):
    """(room, number, fields) of every submesh in drawing order."""
    for i, room in enumerate(table['rooms']):
        for k, rec in enumerate(RECORD.iter_unpack(room['r44'])):
            yield i, k, rec


def ranges(rec):
    """Opaque, blended and third triangles. They usually follow each other, but need not."""
    return [(rec[j], rec[j+1]) for j in (5, 7, 9) if rec[j+1]]


def _runs(mask):
    edge = np.flatnonzero(np.diff(np.r_[0, mask.astype(np.int8), 0]))
    return edge.reshape(-1, 2)


def _key(tri):
    return np.ascontiguousarray(tri.astype('<u4')).view('V12').ravel()


def varints(values):
    """Little-endian base 128, for numbers below 2**35."""
    v = np.asarray(values, np.uint64)
    out = np.zeros((len(v), 5), 'u1')
    keep = np.zeros((len(v), 5), bool)
    for k in range(5):
        out[:, k] = (v & 127).astype('u1')
        keep[:, k] = True if k == 0 else v > 0
        v = v >> np.uint64(7)
    last = keep.sum(1)-1
    more = np.arange(5)[None] < last[:, None]
    return (out | (more.astype('u1') << 7))[keep].tobytes()


def delta(new, base, grain=4):
    """new as copies out of base and stored bytes: [(length, base offset or -1)], stored."""
    size = 4*grain
    nb, nn = np.frombuffer(base, 'u1'), np.frombuffer(new, 'u1')

    def windows(a):
        n = (len(a)-size)//grain+1
        if n <= 0:
            return np.zeros(0, np.uint64)
        w = np.zeros(n, np.uint64)
        words = np.frombuffer(a.tobytes()[:len(a)//grain*grain], f'<u{grain}').astype(np.uint64)
        with np.errstate(over='ignore'):
            for k in range(4):
                w = w*np.uint64(0x9E3779B97F4A7C15)+words[k:k+n]
        return w
    wb, wn = windows(nb), windows(nn)
    order = np.argsort(wb, kind='stable')
    found = np.searchsorted(wb[order], wn)
    ops, stored = [], []
    at, own, shift = 0, 0, 0
    lines = order[np.minimum(found, max(len(order)-1, 0))] if len(order) else np.zeros(len(wn), int)
    hit = (wb[lines] == wn) if len(order) else np.zeros(len(wn), bool)
    hits = np.flatnonzero(hit)

    def reach(i, j):
        n = 0
        while True:
            m = min(65536, len(nn)-i-n, len(nb)-j-n)
            if m <= 0:
                return n
            same = nn[i+n:i+n+m] == nb[j+n:j+n+m]
            if not same.all():
                return n+int(same.argmin())
            n += m
    while at < len(nn):
        # Go on beside the last copy before looking anywhere else.
        best = (0, 0)
        if 0 <= at+shift < len(nb):
            best = (reach(at, at+shift), at+shift)
        if best[0] < size and at % grain == 0 and at//grain < len(hit) and hit[at//grain]:
            j = int(lines[at//grain])*grain
            best = max(best, (reach(at, j), j))
        if best[0] >= size:
            if own:
                ops.append((own, -1))
                own = 0
            ops.append(best)
            shift = best[1]-at
            at += best[0]
            continue
        k = np.searchsorted(hits, at//grain+1)
        stop = min(int(hits[k])*grain if k < len(hits) else len(nn), at+grain-(at % grain))
        stop = max(stop, at+1)
        stored.append(new[at:stop])
        own += stop-at
        at = stop
    if own:
        ops.append((own, -1))
    return ops, b''.join(stored)


def pack_delta(new, base, grain=4):
    ops, stored = delta(new, base, grain)
    head = struct.pack('<4I', MAGIC+1, len(base), len(new), len(ops))
    return head+b''.join(struct.pack('<Ii', n, at) for n, at in ops)+stored


def apply_delta(data, base):
    magic, old, size, count = struct.unpack_from('<4I', data)
    if magic != MAGIC+1 or old != len(base):
        raise ValueError('another first build')
    out, at = [], 16+8*count
    for k in range(count):
        n, src = struct.unpack_from('<Ii', data, 16+8*k)
        if src < 0:
            out.append(data[at:at+n])
            at += n
        else:
            out.append(base[src:src+n])
    out = b''.join(out)
    if len(out) != size or at != len(data):
        raise ValueError('bad delta')
    return out


def _trees(rows, tri, layer, n0, protos, say):
    """Split a run of tree triangles into whole or cut trees: [(part, pose, first, count)]."""
    n = layer-TRUNK
    part = protos[n]
    size = PARTS[n][1]
    if len(tri) % size:
        return None
    out = []
    for k in range(0, len(tri), size):
        t = tri[k:k+size]
        have = np.zeros((len(part[0]), 20), 'u1')
        have[part[2].ravel()] = rows[t.ravel()]
        pose = fit(part, have)
        out.append([n, pose, have])
    return out


def encode(base_data, new_data, game, say=print):
    """-> (payload, the file the player's PC will build)."""
    old, old_index, old_rows = split(base_data)
    new, index, rows = split(new_data)
    n0 = len(old_rows)
    if len(rows) < n0:
        raise ValueError('the map lost vertices of the first build')
    protos = prototype(game)

    # Triangles of the first build by content.
    starts = np.concatenate([np.arange(n//3, dtype=np.int64)*3+s for _, _, r in records(old) for s, n in ranges(r)])
    keys = _key(old_index[starts[:, None]+np.arange(3)])
    order = np.argsort(keys, kind='stable')
    sorted_keys = keys[order]

    runs, own_tris, poses, wanted = [], [], [], []
    new_records = []
    cursor = 0
    pending = []
    for i, k, rec in records(new):
        n = rec[6]+rec[8]+rec[10]
        new_records.append((rec, cursor))
        cursor += n
        if not n:
            continue
        t = np.concatenate([index[s:s+m] for s, m in ranges(rec)]).reshape(-1, 3)
        added = (t >= n0).all(1)
        layer = rows[t[:, 0], 11]
        wide = rows[t[:, 0], 7] >= 128
        kind = np.where(added & ~wide & (layer == TRUNK), 3, np.where(added & ~wide & (layer == LEAVES), 4, 0))
        plain = kind == 0
        if plain.any():
            q = _key(t)
            at = np.minimum(np.searchsorted(sorted_keys, q), len(sorted_keys)-1)
            kind[plain & (sorted_keys[at] == q)] = 1
            source = starts[order[at]]
        edges = np.flatnonzero(np.diff(kind))+1
        spans = list(zip(np.r_[0, edges].tolist(), np.r_[edges, len(t)].tolist()))
        canopies = None
        for a, b in spans:
            what = int(kind[a])
            if what == 0:
                runs.append((OWN, 0, b-a))
                own_tris.append(t[a:b])
            elif what == 1:
                src = source[a:b]
                j = a
                while j < b:
                    s = int(src[j-a])
                    m = 1
                    while j+m < b and (old_index[s+3*m:s+3*m+3] == t[j+m]).all() and s+3*m+3 <= len(old_index):
                        step = min(4096, b-j-m)
                        block = old_index[s+3*m:s+3*(m+step)]
                        same = block == t[j+m:j+m+step].ravel()[:len(block)]
                        if same.all() and len(block) == 3*step:
                            m += step
                        else:
                            bad = int(same.argmin())//3 if not same.all() else len(block)//3
                            m += bad
                            break
                    runs.append((BASE, s, m))
                    j += m
            else:
                pending.append((len(runs), i, k, what-3, t[a:b]))
                runs.append(None)
    say(f'{len(runs)} runs, {sum(map(len, own_tris))} own triangles, {len(pending)} rows of trees')

    # Trees. A trunk cut at the ground follows the leaves of the same tree.
    by_room = {}
    for at, i, k, n, t in pending:
        by_room.setdefault(i, {}).setdefault(n, []).append((at, t))
    filled = {}
    for i, parts in by_room.items():
        crowns = []
        for at, t in parts.get(1, []):
            got = _trees(rows, t, LEAVES, n0, protos, say)
            if got is None:
                raise ValueError(f'room {i}: incomplete leaves')
            line = []
            for j, (n, pose, have) in enumerate(got):
                line.append((len(poses), 0, PARTS[1][1]))
                poses.append((n, pose))
                wanted.append(have)
                if pose[6:] == (1., 1., 1.) and abs(pose[5]-np.hypot(pose[3], pose[4])) < 1e-3:
                    crowns.append(pose)
            filled[at] = line
        for at, t in parts.get(0, []):
            got = _trees(rows, t, TRUNK, n0, protos, say)
            line = []
            if got is not None:
                for n, pose, have in got:
                    line.append((len(poses), 0, PARTS[0][1]))
                    poses.append((n, pose))
                    wanted.append(have)
            else:
                # Triangles are missing, but the order is kept. Walk along the trees.
                pattern = protos[0][2]
                here = 0
                pos = rows[:, :6]
                for pose in crowns:
                    full = grow(protos[0], pose)
                    corner = full[pattern][:, :, :6].reshape(-1, 18)
                    taken, have = [], full.copy()
                    for j in range(len(pattern)):
                        if here < len(t):
                            now = pos[t[here]].reshape(18)
                            d = np.abs(now.view('<i2').astype(int)-corner[j].copy().view('<i2').astype(int)).max()
                            if d <= 1:
                                have[pattern[j]] = rows[t[here]]
                                taken.append(j)
                                here += 1
                    if not taken:
                        continue
                    for a, b in _runs(np.isin(np.arange(len(pattern)), taken)):
                        line.append((len(poses), int(a), int(b-a)))
                    poses.append((0, pose))
                    wanted.append(have)
                if here != len(t):
                    raise ValueError(f'room {i}: {len(t)-here} trunk triangles do not follow a tree')
            filled[at] = line
    flat = []
    for at, run in enumerate(runs):
        if run is None:
            flat.extend((TREE, inst*4096+first, count) for inst, first, count in filled[at])
        else:
            flat.append(run)
    runs = flat

    # Own vertices in the order the triangles meet them: nearly every index is then a small step.
    own = np.concatenate(own_tris).ravel() if own_tris else np.zeros(0, '<u4')
    fresh = own >= n0
    ids, first = np.unique(own[fresh], return_index=True)
    rank = np.empty(len(ids), np.int64)
    rank[np.argsort(first)] = np.arange(len(ids))
    code = np.zeros(len(own), np.int64)
    number = rank[np.searchsorted(ids, own[fresh])]
    high = np.maximum.accumulate(np.r_[-1, number])[:-1]+1
    code[fresh] = (high-number)*2         # 0: the next new vertex
    code[~fresh] = own[~fresh].astype(np.int64)*2+1
    own_rows = rows[ids[np.argsort(first)]]

    grown = [grow(protos[n], pose) for n, pose in poses]
    pool = np.concatenate([old_rows, own_rows, *grown])
    truth = np.concatenate([rows[:n0], own_rows, *wanted])
    fix = np.flatnonzero((pool != truth).any(1))
    step = np.diff(np.r_[-1, fix])
    diff = truth[fix]-pool[fix]           # modulo 256
    trees_fixed = int((fix >= n0).sum())
    say(f'{len(own_rows)} own vertices, {len(poses)} tree parts ({trees_fixed} of their vertices corrected), '
        f'{len(fix)-trees_fixed} corrected vertices of the first build')

    # The file's head, with the submesh ranges of the new index buffer.
    table = dict(new)
    table['rooms'] = [dict(r) for r in new['rooms']]
    out = [bytearray() for _ in table['rooms']]
    for (i, k, _), (rec, at) in zip(records(new), new_records):
        out[i] += RECORD.pack(*rec[:5], at, rec[6], at+rec[6], rec[8], at+rec[6]+rec[8], rec[10])
    for room, block in zip(table['rooms'], out):
        room['r44'] = bytes(block)
    table['blob'] = struct.pack('<II', 0, 0)
    made = trg.write_trg(table)
    head = made[:len(made)-8]
    base_head = base_data[:old['blob_at']]

    kinds = np.array([r[0] for r in runs], 'u1')
    spots = np.array([r[1] for r in runs], np.int64)
    counts = np.array([r[2] for r in runs], np.int64)
    # Base runs mostly continue near the previous one.
    pos = spots.copy()
    b = kinds == BASE
    ends = spots[b]+3*counts[b]
    jump = spots[b]-np.r_[0, ends[:-1]]
    pos[b] = np.where(jump >= 0, jump*2, -jump*2-1)
    head_delta = pack_delta(head, base_head)
    own_index = varints(code)
    run_place, run_count = varints(pos), varints(counts)
    fix_step = varints(step)
    p = own_rows[:, :6].copy().view('<i2')
    planes = [np.diff(np.r_[np.zeros((1, 3), '<i2'), p], axis=0).astype('<i2').T.tobytes()]
    rest = own_rows[:, 6:]
    planes.append(rest.T.tobytes())
    body = [head_delta, kinds.tobytes(), run_place, run_count, own_index, b''.join(planes),
            b''.join(POSE.pack(n, *pose) for n, pose in poses), fix_step, diff.T.tobytes()]
    payload = struct.pack('<16I', MAGIC, len(old_index), n0, len(runs), cursor, len(own), len(own_rows), len(poses),
                          len(fix), *map(len, (head_delta, run_place, run_count, own_index, fix_step)),
                          old['blob_at'], 0)
    payload += b''.join(body)
    made = rebuild(payload, base_data, protos)
    compare(new_data, made)
    return payload, made


def compare(a, b):
    """Both files draw the same corners in the same order."""
    (ta, ia, ra), (tb, ib, rb) = split(a), split(b)
    if any(ta[k] != tb[k] for k in ('amb', 'nsec', 'glob', 'rec28', 'rec7', 'ids')) or \
            [{k: v for k, v in r.items() if k != 'r44'} for r in ta['rooms']] != \
            [{k: v for k, v in r.items() if k != 'r44'} for r in tb['rooms']]:
        raise ValueError('the head changed')
    for (i, k, x), (_, _, y) in zip(records(ta), records(tb)):
        if x[:5] != y[:5] or (x[6], x[8], x[10]) != (y[6], y[8], y[10]):
            raise ValueError(f'room {i} submesh {k} changed')
        for (s, n), (t, _) in zip(ranges(x), ranges(y)):
            if (ra[ia[s:s+n]] != rb[ib[t:t+n]]).any():
                raise ValueError(f'room {i} submesh {k} draws something else')


def _read_varints(data, count):
    b = np.frombuffer(data, 'u1')
    stop = np.flatnonzero(b < 128)
    if len(stop) != count:
        raise ValueError('bad numbers')
    start = np.r_[0, stop[:-1]+1]
    out = np.zeros(count, np.int64)
    for k in range(5):
        at = start+k
        ok = at <= stop
        out[ok] |= (b[at[ok]].astype(np.int64) & 127) << (7*k)
    return out


def rebuild(payload, base_data, protos):
    """What src/home_town.h does with the payload."""
    (magic, ni0, n0, nruns, ni, nown, nv, npose, nfix, lhead, lplace, lcount, lown, lstep, blob, spare) = \
        struct.unpack_from('<16I', payload)
    if magic != MAGIC or spare:
        raise ValueError('not a town')
    old, old_index, old_rows = split(base_data)
    if (len(old_index), len(old_rows), old['blob_at']) != (ni0, n0, blob):
        raise ValueError('another first build')
    at = 64

    def take(n):
        nonlocal at
        at += n
        return payload[at-n:at]
    head = apply_delta(take(lhead), base_data[:old['blob_at']])
    kinds = np.frombuffer(take(nruns), 'u1')
    spots = _read_varints(take(lplace), nruns)
    counts = _read_varints(take(lcount), nruns)
    code = _read_varints(take(lown), nown)
    p = np.frombuffer(take(6*nv), '<i2').reshape(3, nv)
    rest = np.frombuffer(take(14*nv), 'u1').reshape(14, nv)
    own_rows = np.concatenate([np.cumsum(p, axis=1, dtype=np.int64).astype('<i2').T.copy().view('u1').reshape(nv, 6),
                               rest.T], axis=1)
    poses = [POSE.unpack(take(POSE.size)) for _ in range(npose)]
    step = _read_varints(take(lstep), nfix)
    diff = np.frombuffer(take(20*nfix), 'u1').reshape(20, nfix).T
    if at != len(payload):
        raise ValueError('bad length')
    grown = [grow(protos[q[0]], q[1:]) for q in poses]
    where = np.cumsum(np.r_[n0+nv, [len(g) for g in grown]])
    pool = np.concatenate([old_rows, own_rows, *grown])
    fix = np.cumsum(step)-1
    pool[fix] += diff
    # Own indices: a step back from the newest vertex, or a vertex of the first build.
    fresh = (code & 1) == 0
    back = code[fresh] >> 1
    news = np.cumsum(back == 0)
    own = np.empty(nown, np.int64)
    own[fresh] = n0+np.where(back == 0, news-1, news-back)
    own[~fresh] = code[~fresh] >> 1
    out, used, last = [], 0, 0
    for kind, spot, count in zip(kinds.tolist(), spots.tolist(), counts.tolist()):
        if kind == OWN:
            out.append(own[used:used+3*count])
            used += 3*count
        elif kind == BASE:
            last += spot >> 1 if spot % 2 == 0 else -((spot+1) >> 1)
            out.append(old_index[last:last+3*count])
            last += 3*count
        else:
            inst, first = divmod(spot, 4096)
            tri = protos[poses[inst][0]][2][first:first+count]
            out.append(tri.ravel().astype(np.int64)+where[inst])
    index = np.concatenate(out)
    if len(index) != ni or used != nown:
        raise ValueError('bad triangles')
    if ni and index.max() >= len(pool):
        raise ValueError('bad vertex')
    return head+struct.pack('<II', ni, len(pool))+index.astype('<u4').tobytes()+pool.tobytes()
