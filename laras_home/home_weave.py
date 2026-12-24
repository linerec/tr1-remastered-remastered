"""The level with the country, told as what it takes from the first Home build. Developer side only.

home_town.py appends to the first build and keeps its vertices in their places. The country's builder packs a level anew,
so here every vertex and every triangle is told on its own:

- a vertex of the first build, or of a tree grown from the player's ASSAULT tree, is a number, and a difference where the
  map changed its light or its place,
- a triangle between such vertices is a place in the first build's index buffer, or in the tree's,
- only what TRR modelled itself is stored as such.

The result is the tested file, byte for byte. rebuild() is the twin of src/home_weave.h.
"""
import struct
import sys
from pathlib import Path

import numpy as np
from numba import njit

sys.path.insert(0, str(Path(__file__).resolve().parent))
import home_town as town  # noqa: E402

MAGIC = 0x31564557  # WEV1
FIRST, OWN = 0, 1


def zigzag(v):
    v = np.asarray(v, np.int64)
    return np.where(v >= 0, v*2, -v*2-1)


def unzig(v):
    return np.where(v & 1, -((v+1) >> 1), v >> 1)


def town_poses(payload):
    """The trees of a home_town payload and the number of vertices before the first of them."""
    h = struct.unpack_from('<16I', payload)
    if h[0] != town.MAGIC:
        raise ValueError('not a town')
    n0, nv, npose, nfix = h[2], h[6], h[7], h[8]
    end = len(payload)-20*nfix-h[13]
    at = end-npose*town.POSE.size
    return n0+nv, [town.POSE.unpack_from(payload, at+k*town.POSE.size) for k in range(npose)]


def runs(values):
    """[(start, count)] of equal neighbours."""
    cut = np.flatnonzero(np.r_[True, values[1:] != values[:-1]]) if len(values) else np.zeros(0, int)
    return cut, np.diff(np.r_[cut, len(values)])


@njit(cache=False)
def follow(source, corner, ref, tri):
    """The same triangle can stand in the first build more than once: stay beside the one before."""
    last = len(corner)//3
    for i in range(1, len(source)):
        j = source[i-1]+1
        if source[i] < 0 or j == 0 or j >= last or source[i] == j:
            continue
        if corner[3*j] == ref[tri[i, 0]] and corner[3*j+1] == ref[tri[i, 1]] and corner[3*j+2] == ref[tri[i, 2]]:
            source[i] = j


@njit(cache=False)
def join(first, last, ref, size):
    """Pieces that share no vertex, joined for as long as no number of the first build comes twice."""
    seen = np.full(size, -1, np.int64)
    keep = np.zeros(len(first), np.bool_)
    part = 0
    keep[0] = True
    for k in range(len(first)):
        clash = False
        for v in range(first[k], last[k]):
            if ref[v] >= 0 and seen[ref[v]] == part:
                clash = True
                break
        if clash:
            part += 1
            keep[k] = True
        for v in range(first[k], last[k]):
            if ref[v] >= 0:
                seen[ref[v]] = part
    return keep


def spans(index, count, ref, size):
    """The index buffer's parts that share no vertex: [(first index, end, first vertex, end)]."""
    tri = index.reshape(-1, 3)
    low, high = tri.min(1).astype(np.int64), tri.max(1).astype(np.int64)
    top = np.maximum.accumulate(high)
    floor = np.minimum.accumulate(low[::-1])[::-1]
    cut = np.r_[0, np.flatnonzero(floor[1:] > top[:-1])+1]
    end = np.r_[cut[1:], len(tri)]
    v0 = np.r_[0, top[end[:-1]-1]+1]
    v1 = np.r_[v0[1:], count]
    keep = np.flatnonzero(join(v0, v1, ref, size))
    cut, v0 = cut[keep], v0[keep]
    end, v1 = np.r_[cut[1:], len(tri)], np.r_[v0[1:], count]
    return list(zip((3*cut).tolist(), (3*end).tolist(), v0.tolist(), v1.tolist()))


class Source:
    """The first build and the trees as one pool of vertices and one of triangles."""

    def __init__(self, base, poses, protos):
        self.head, self.index, self.rows = base
        self.n0, self.poses = len(self.rows), poses
        sizes = [town.PARTS[p[0]] for p in poses]
        self.foot = self.n0+np.cumsum(np.r_[0, [v for v, _ in sizes]]).astype(np.int64)
        self.first = len(self.index)+3*np.cumsum(np.r_[0, [t for _, t in sizes]]).astype(np.int64)
        grown = [town.grow(protos[p[0]], p[1:]) for p in poses]
        self.pool = np.concatenate([self.rows, *grown]) if grown else self.rows
        self.corner = np.concatenate([self.index, *((protos[p[0]][2].ravel().astype(np.int64)+f).astype('<u4')
                                                    for p, f in zip(poses, self.foot))])


def encode(base_data, new_data, number, via_rows, via_town, game, say=print):
    """number: trace.npz of home_trace.py. via_rows: vertices in the level it counts. -> payload"""
    base, (new, index, rows) = town.split(base_data), town.split(new_data)
    n0 = len(base[2])
    trees_at, poses = town_poses(via_town)
    sizes = np.array([town.PARTS[p[0]][0] for p in poses], np.int64)
    feet = trees_at+np.cumsum(np.r_[0, sizes])
    if len(number) != len(rows) or number.max() >= via_rows:
        raise ValueError('the trace belongs to another level')
    # Only trees that still stand.
    k = np.searchsorted(feet, number, side='right')-1
    tree = (number >= trees_at) & (number < feet[-1])
    alive = np.unique(k[tree])
    protos = town.prototype(game)
    src = Source(base, [poses[i] for i in alive], protos)
    ref = np.full(len(rows), -1, np.int64)
    first = (number >= 0) & (number < n0)
    ref[first] = number[first]
    slot = np.searchsorted(alive, k[tree])
    ref[tree] = src.foot[slot]+number[tree]-feet[k[tree]]
    known = ref >= 0
    say(f'{int(first.sum())} vertices of the first build, {int(tree.sum())} of {len(alive)} tree parts, {int((~known).sum())} own')

    # Vertices: runs of numbers and of own ones; the numbers as steps.
    cut, count = runs(known.astype(np.int8))
    numbers = ref[known]
    step = zigzag(np.diff(np.r_[0, numbers])-np.r_[0, np.ones(max(len(numbers)-1, 0), np.int64)])
    truth, have = rows, np.zeros_like(rows)
    have[known] = src.pool[numbers]
    fix = np.flatnonzero(known & (have != truth).any(1))
    diff = truth[fix]-have[fix]
    own = rows[~known]
    say(f'{len(cut)} runs of vertices, {len(fix)} corrected')

    # Triangles, in parts that share no vertex: within a part a number stands for one vertex.
    tri = index.reshape(-1, 3)
    parts = spans(index, len(rows), ref, len(src.pool))
    keys = town._key(src.corner.reshape(-1, 3))
    order = np.argsort(keys, kind='stable')
    keys = keys[order]
    source = np.full(len(tri), -1, np.int64)
    for a, b, v0, v1 in parts:
        t = tri[a//3:b//3]
        r = ref[v0:v1]
        u = r[r >= 0]
        u, times = np.unique(u, return_counts=True)
        dup = np.flatnonzero(np.isin(r, u[times > 1]))   # the same vertex twice in a part: say its triangles by row
        m = ref[t]
        ok = (m >= 0).all(1)
        if len(dup):
            ok &= ~np.isin(t, dup+v0).any(1)
        if not ok.any():
            continue
        q = town._key(m[ok])
        lo = np.searchsorted(keys, q)
        hit = keys[np.minimum(lo, len(keys)-1)] == q
        where = np.flatnonzero(ok)[hit]
        source[a//3+where] = order[lo[hit]]
    follow(source, src.corner.astype(np.int64), ref, tri.astype(np.int64))
    told = source >= 0
    jump = np.r_[True, (told[1:] != told[:-1]) | told[1:] & (source[1:] != source[:-1]+1)]
    marks = np.flatnonzero(np.r_[False, np.isin(3*np.arange(1, len(tri)), [p[0] for p in parts])])
    jump[marks] = True                                # a run ends with its part
    t0 = np.flatnonzero(jump)
    tn = np.diff(np.r_[t0, len(tri)])
    kind = np.where(told[t0], FIRST, OWN).astype('u1')
    spot = source[t0]
    begin = spot[kind == FIRST]
    ends = begin+tn[kind == FIRST]
    place = zigzag(begin-np.r_[0, ends[:-1]])
    # Own corners as steps back from the newest vertex of their part.
    left = tri[~told].astype(np.int64)
    start = np.zeros(len(tri), np.int64)
    for a, b, v0, v1 in parts:
        start[a//3:b//3] = v0
    flat, low = left.ravel(), np.repeat(start[~told], 3)
    part = np.r_[True, low[1:] != low[:-1]] if len(low) else np.zeros(0, bool)
    group = np.cumsum(part)-1
    lift = flat+group*len(rows)                        # running highest of each part
    high = np.maximum.accumulate(np.r_[-1, lift])[:-1]
    high = np.where(part, low+group*len(rows)-1, np.maximum(high, low+group*len(rows)-1))
    code = zigzag(high+1-lift)
    alone = int((ref[left] >= 0).all(1).sum()) if len(left) else 0
    say(f'{len(tri)} triangles: {int(told.sum())} by place in {int((kind == FIRST).sum())} runs, {len(left)} own, {alone} of those between known vertices')

    head = new_data[:new['blob_at']]
    head_delta = town.pack_delta(head, base_data[:base[0]['blob_at']])
    p = own[:, :6].copy().view('<i2')
    planes = np.diff(np.r_[np.zeros((1, 3), '<i2'), p], axis=0).astype('<i2').T.tobytes()+own[:, 6:].T.tobytes()
    body = [head_delta, town.varints(count), town.varints(step), planes, town.varints(np.diff(np.r_[-1, fix])), diff.T.tobytes(),
            town.varints([len(parts)]), town.varints(np.array([[b-a, v1-v0] for a, b, v0, v1 in parts]).ravel()),
            kind.tobytes(), town.varints(tn), town.varints(place), town.varints(code),
            b''.join(town.POSE.pack(*p) for p in src.poses)]
    payload = struct.pack('<24I', MAGIC, len(base[1]), n0, base[0]['blob_at'], len(index), len(rows), int(known[0]), len(cut), len(own), len(fix),
                          len(parts), len(t0), len(src.poses), *map(len, (body[0], body[1], body[2], body[4], body[7], body[9], body[10], body[11])), 0, 0, 0)
    body.pop(6)
    payload += b''.join(body)
    if rebuild(payload, base_data, protos) != new_data:
        raise ValueError('the level does not come back')
    return payload


def rebuild(payload, base_data, protos):
    """What src/home_weave.h does with the payload."""
    (magic, ni0, n0, blob, ni, nv, starts, nruns, nown, nfix, nparts, ntruns, npose,
     lhead, lcount, lstep, lfix, lparts, ltn, lplace, lcode, *spare) = struct.unpack_from('<24I', payload)
    base = town.split(base_data)
    if magic != MAGIC or any(spare) or (len(base[1]), len(base[2]), base[0]['blob_at']) != (ni0, n0, blob):
        raise ValueError('another first build')
    at = 96

    def take(n):
        nonlocal at
        at += n
        return payload[at-n:at]

    def numbers(size, count=None):
        data = take(size)
        return town._read_varints(data, int((np.frombuffer(data, 'u1') < 128).sum()) if count is None else count)
    head = town.apply_delta(take(lhead), base_data[:blob])
    count = numbers(lcount, nruns)
    step = numbers(lstep)
    p = np.frombuffer(take(6*nown), '<i2').reshape(3, nown)
    rest = np.frombuffer(take(14*nown), 'u1').reshape(14, nown)
    fix = np.cumsum(numbers(lfix, nfix))-1
    diff = np.frombuffer(take(20*nfix), 'u1').reshape(20, nfix).T
    parts = numbers(lparts, 2*nparts).reshape(-1, 2)
    kind = np.frombuffer(take(ntruns), 'u1')
    tn = numbers(ltn, ntruns)
    place = unzig(numbers(lplace))
    code = unzig(numbers(lcode))
    src = Source(base, [town.POSE.unpack(take(town.POSE.size)) for _ in range(npose)], protos)
    if at != len(payload):
        raise ValueError('bad length')
    known = np.repeat((np.arange(nruns)+(0 if starts else 1)) % 2 == 0, count)
    ref = np.full(nv, -1, np.int64)
    ref[known] = np.cumsum(unzig(step)+np.r_[0, np.ones(max(len(step)-1, 0), np.int64)])
    rows = np.empty((nv, 20), 'u1')
    rows[known] = src.pool[ref[known]]
    rows[~known] = np.concatenate([np.cumsum(p, axis=1, dtype=np.int64).astype('<i2').T.copy().view('u1').reshape(nown, 6), rest.T], axis=1)
    rows[fix] += diff
    begin = np.zeros(ntruns, np.int64)
    f = kind == FIRST
    # each place counts from the end of the run before
    begin[f] = np.cumsum(place+np.r_[0, tn[f][:-1]])
    out = np.empty(ni, '<u4')
    where = np.full(len(src.pool), -1, np.int64)
    i = v = r = used = 0
    for size, rowsize in parts.tolist():
        mine = np.arange(v, v+rowsize)
        k = ref[mine]
        where[k[k >= 0]] = mine[k >= 0]
        end, high = i+size, v-1
        while i < end:
            n = int(tn[r])
            if kind[r] == FIRST:
                a = 3*int(begin[r])
                out[i:i+3*n] = where[src.corner[a:a+3*n]]
            else:
                c = code[used:used+3*n]
                used += 3*n
                got = np.empty(3*n, np.int64)
                # high+1-x = c, high = highest so far
                for j, d in enumerate(c.tolist()):
                    x = high+1-d
                    got[j] = x
                    high = max(high, x)
                out[i:i+3*n] = got
            i += 3*n
            r += 1
        v += rowsize
    return head+struct.pack('<II', ni, nv)+out.tobytes()+rows.tobytes()
