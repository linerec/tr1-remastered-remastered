"""Record crop selections and placement transforms, never imported mesh bytes."""
import struct
from collections import defaultdict
from pathlib import Path
import numpy as np
from assetlib.readers import pack_trg_vertices, read_trg


def compile_scene(game, source, ni, nv, additions, reference):
    out = bytearray()
    idx = []
    verts = []
    tables = {}
    def put(fmt, *values):
        out.extend(struct.pack('<'+fmt, *values))

    def runs(seq):
        ends = np.flatnonzero(np.diff(seq) != 3) + 1
        starts = np.r_[0, ends]
        put('I', len(starts))
        out.extend(np.column_stack([seq[starts], np.diff(np.r_[starts, len(seq)])]).astype('<u4').tobytes())

    v0 = nv
    put('II', nv, sum(map(len, additions.values())))
    for _, parts in sorted(additions.items()):
        groups = defaultdict(lambda: [[], [], []])
        for p in parts:
            packed = pack_trg_vertices(p['verts'])
            uniq, inv = np.unique(packed, return_inverse=True)
            verts.append(uniq)
            ids = (inv.ravel()[p['indices']] + nv).astype('<u4')
            groups[p['rtype'], *p['params']][p['pass']].append((len(verts)-1, ids))
            nv += len(uniq)
            trace = p.get('trace')
            if trace is None:
                # Only procedural street dressing has no imported triangle source.
                if 'trace' in p:
                    raise ValueError('missing placement provenance')
                put('III', 0, len(uniq), len(ids))
                out.extend(uniq.tobytes())
                out.extend(ids.tobytes())
                continue
            g, (stem, tri, pivot), shift, place, lighting, cut, subset = trace
            name = f'{g}/DATA/{stem}.TRG'
            if name not in tables:
                path = game/name
                t = read_trg(path)
                blob = t['blob']
                at = path.stat().st_size-len(blob)
                n, m = struct.unpack_from('<II', blob)
                indices = np.frombuffer(blob, '<u4', n, 8).copy()
                layers = np.frombuffer(blob, 'u1', m*20, 8+n*4).reshape(-1,20)[:,11].copy()
                tables[name] = source(name), at, indices, layers
            sid, at, indices, layers = tables[name]
            vi = np.unique(indices[tri[:,None]+np.arange(3)])
            old = layers[vi]
            new = p['verts']['n'][:,3]
            remap = np.zeros(256,dtype='<u2')
            remap[old] = new
            if not np.array_equal(remap[old], new):
                raise ValueError('ambiguous layer')
            flags = int(lighting) + 2*int(cut) + 4*int(p.get('reverse',False))
            put('III5d3i7d', sid+1, at, flags, *pivot, *shift, *place)
            used = np.unique(old)
            put('I',len(used))
            for layer in used:
                put('BH',layer,remap[layer])
            runs(tri)
            if subset is None:
                put('I',0)
            else:
                runs(np.flatnonzero(subset)*3)
        for group in groups.values():
            for slot in group:
                idx.extend(slot)
    out.extend(np.asarray([i for i,_ in idx], '<u4').tobytes())
    blob = read_trg(reference)['blob']
    a,b = struct.unpack_from('<II', blob)
    if nv != b or len(idx) != len(verts):
        raise ValueError(f'wrong scene size {nv} != {b}')
    for pos, buf in [(8+ni*4, np.concatenate([v for _,v in idx])), (8+a*4+20*v0,np.concatenate(verts))]:
        if blob[pos:pos+buf.nbytes] != buf.tobytes():
            wrong = np.flatnonzero(buf.view('u1') != np.frombuffer(blob, 'u1', buf.nbytes, pos))
            raise ValueError(f'scene differs at {pos}+{wrong[:8]}, {len(wrong)} changed')
    start = reference.stat().st_size-len(blob)
    return bytes(out), ((start+8+ni*4, (a-ni)*4), (start+8+a*4+20*v0, (b-v0)*20))


def record(compiler):
    import scenery
    import tempfile
    def collect(t):
        compiler.street_shadows = t.street_shadows
        return compile_scene(compiler.game, compiler.source, len(t._trg_idx_base), len(t._trg_v_base),
                             t._trg_room_additions, compiler.target/'DATA/GYM.TRG')
    with tempfile.TemporaryDirectory() as tmp:
        return scenery.build(compiler.stage, Path(tmp), compiler.game, compiler.layout, collector=collect)
