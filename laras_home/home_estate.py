"""Resolve the estate and roads to original level selections and TRR geometry."""
import json
import struct
from pathlib import Path

import numpy as np

import trg
import home_tree
import home_wall
import home_doors


def load(p):
    t = trg.read_trg(p, False)
    n, v = struct.unpack_from('<II', t['blob'])
    return (t['blob_at']+8, np.frombuffer(t['blob'], '<u4', n, 8),
            np.frombuffer(t['blob'], 'V20', v, 8+4*n))


def keys(a):
    # Hash only accelerates the join. Always compare all fields afterwards.
    u = a.view('u1').reshape(-1,20).copy()
    u[:,11] = 0
    return u.view('<u4').astype(np.uint64) @ np.array(
        [13183433891,2771279917,75471721943,45493321397,198143729],np.uint64)


def match(src, dst):
    k = keys(src)
    order = np.argsort(k, kind='stable')
    j = order[np.searchsorted(k[order],keys(dst)).clip(max=len(order)-1)]
    a = src[j].view('u1').reshape(-1,20)
    a[:,11] = dst.view('u1').reshape(-1,20)[:,11]
    good = a.view('V20').ravel()==dst
    return good, j[good]


def assemble(c):
    _, idx, vertices = load(c.target/'DATA/GYM.TRG')
    idx = idx[:17260875]
    vertices = vertices[:5160608]
    placements = json.loads(Path(__file__).with_name('home_planting.json').read_text())
    trees, tree_i = home_tree.generate(c.game, placements)
    inputs = [load(c.stock/'GYM.TRG'), load(c.game/'2/DATA/ASSAULT.TRG'), load(c.game/'2/DATA/WALL.TRG')]
    origin = np.zeros(len(vertices), '<u4')
    loc = np.zeros(len(vertices), '<u4')
    def link(vi, src, code, off=0):
        good, rows = match(src, vertices[vi])
        target = vi[good]
        origin[target] = code
        loc[target] = rows+off
    layers = vertices.view('u1').reshape(-1,20)[:,11]
    link(np.flatnonzero(np.isin(layers,[60,61])), trees, 4)
    for code, (_, _, src) in enumerate(inputs[:2],1):
        link(np.flatnonzero(origin[:1910141]==0),src,code)
    wall, wi = home_wall.generate(c.game)
    link(np.arange(1845000,1910141), wall, 3)
    moved = np.zeros((len(vertices),2),'<i2')
    out = vertices.view('<i2').reshape(-1,10)
    for n, stop in [(1,331093),(2,738800)]:
        vi = np.flatnonzero(origin[:stop]==0)
        base = inputs[n-1][2].view('<i2').reshape(-1,10)
        known = np.flatnonzero(origin==n)
        nearest = np.searchsorted(known,vi)
        near = known[nearest.clip(max=len(known)-1)]
        for d in [0,1,-1,2,-2,3,-3,4,-4,5,-5,6,-6,7,-7,8,-8]:
            rows = (loc[near]+vi-near+d).clip(0,len(base)-1)
            test = base[rows].copy()
            delta = out[vi,::2][:,:2].astype('i4')-test[:,::2][:,:2]
            test[:,[0,2]] = out[vi][:,[0,2]]
            test.view('u1')[:,11] = layers[vi]
            ok = (test==out[vi]).all(1) & (origin[vi]==0) & (abs(delta)<512).all(1)
            loc[vi[ok]] = rows[ok]
            origin[vi[ok]] = n
            moved[vi[ok]] = delta[ok]
    hole = np.flatnonzero(origin[:738880]==0)
    for k in hole:
        for u in (k-1,k+1):
            src = int(loc[u])+k-u
            if not 0 <= src < len(inputs[0][2]):
                continue
            row0 = inputs[0][2][src:src+1].copy().view('<i2').reshape(-1,10)[0]
            delta = out[k,[0,2]].astype(int)-row0[[0,2]]
            row0[[0,2]] = out[k,[0,2]]
            if np.array_equal(row0,out[k]):
                origin[k],loc[k],moved[k] = 1,src,delta
                break
    inputs[2] = (0, wi, wall)
    inputs.append((0,tree_i,trees))
    doors = home_doors.generate(c.game,c.stock)
    inputs.append((0,None,doors))
    mask = np.r_[738880:738929,739321:740209,740462:740662]
    link(mask,doors,5)
    return origin,loc,idx,vertices,inputs,moved

def face_hash(rows):
    return rows @ np.array([23458233457891,834235127,1],np.uint64)


def native_faces(origin, loc, idx, inputs):
    """Find donor draw calls. Match all three corners, including shared seams.
    Subsets split by cuts or repeated local placements get a fresh remap.
    """
    target = idx.reshape(-1,3)
    types = origin[target]
    parts = []
    for bank, (_, source, vertices) in enumerate(inputs[:4],1):
        where = np.flatnonzero((types == bank).all(1))
        query = loc[target[where]]
        faces = source.reshape(-1,3)
        if bank == 4:
            # Trees have the same topology, even in a hedge without a trunk.
            faces = faces[:4350]
            query %= 3405
            k = faces
        else:
            canonical = np.arange(len(vertices),dtype='<u4')
            u = vertices.copy().view('u1').reshape(-1,20)
            u[:,11] = 0
            _, first, inv = np.unique(u.view('V20'),return_index=True,return_inverse=True)
            canonical[:] = first[inv.ravel()]
            k,query = canonical[faces],canonical[query]
        keys0 = face_hash(k)
        order = np.argsort(keys0,kind='stable')
        offsets = order[np.searchsorted(keys0[order],face_hash(query)).clip(max=len(order)-1)]
        ok = (k[offsets] == query).all(1)
        where,offsets = where[ok],offsets[ok]
        cuts = np.r_[0, np.flatnonzero((np.diff(where)!=1)|(np.diff(offsets)!=1))+1, len(where)]
        reverse = np.full(len(vertices),0xffffffff,'<u4')
        vi = np.flatnonzero(origin == bank)
        reverse[loc[vi]] = vi
        for a,b in zip(cuts,cuts[1:]):
            if a==b:
                continue
            start = int(offsets[a])
            dst = target[where[a]:where[a]+b-a].ravel()
            if bank == 4:
                tree = np.bincount(loc[dst]//3405).argmax()
                start += int(tree)*4350
            def add(dstpos, srcpos, count):
                rows = source[srcpos:srcpos+count]
                out = idx[dstpos:dstpos+count]
                mask = reverse[rows]!=out
                extra = np.empty((0,2),'<u4')
                if mask.any():
                    unique, first, inv = np.unique(rows,return_index=True,return_inverse=True)
                    if not np.array_equal(out[first[inv.ravel()]],out):
                        split = (count//6)*3
                        if not split:
                            return
                        add(dstpos,srcpos,split)
                        add(dstpos+split,srcpos+split,count-split)
                        return
                    pick = first[mask[first]]
                    extra = np.stack((rows[pick],out[pick]),axis=1)
                parts.append((int(dstpos), int(count), bank, int(srcpos), extra))
            add(where[a]*3,start*3,(b-a)*3)
    return sorted(parts)


def encode(c):
    origin,loc,idx,vertices,inputs,moved = assemble(c)
    if (np.any(origin[:738880]==0) or np.count_nonzero(origin[738880:740662])!=1137
            or np.count_nonzero(origin==3)!=63663 or np.count_nonzero(origin==4)!=2378205
            or np.count_nonzero(origin==0)!=1978723):
        raise ValueError('unresolved source geometry')
    result = bytearray()
    def put(fmt, *args):
        result.extend(struct.pack('<'+fmt,*args))

    put('4s4I', b'EST1',inputs[0][0],inputs[1][0],len(vertices),len(idx))
    result.extend(origin.astype('u1').tobytes())
    for bank in range(1,6):
        vi = np.flatnonzero(origin==bank)
        result.extend(loc[vi].tobytes())
        if bank!=4:
            result.extend(vertices[vi].view('u1').reshape(-1,20)[:,11].tobytes())
    result.extend(vertices[origin==0].tobytes())
    vi = np.flatnonzero(moved.any(1))
    put('I',len(vi))
    for i in vi:
        put('Ihh',i,*moved[i])
    cursor = 0
    missing = []
    selected = native_faces(origin,loc,idx,inputs)
    def art(end):
        nonlocal cursor
        if cursor<end:
            raw = idx[cursor:end]
            faces = raw.reshape(-1,3)
            # Clipped openings and TRR-built triangles, plus zero-area faces
            # deliberately collapsed by the manor edits to hide old fittings.
            unique = (np.diff(np.sort(faces,axis=1),axis=1)!=0).all(1)
            unknown = (origin[faces]!=0).all(1)&(origin[faces]!=5).all(1)&unique
            if unknown.any():
                missing.extend((np.flatnonzero(unknown)*3+cursor).tolist())
            put('BI',0,len(raw))
            result.extend(raw.tobytes())
            cursor=end
    for pos,count,bank,start,extra in selected:
        art(pos)
        put('BIII',bank,count,start,len(extra))
        result.extend(extra.tobytes())
        cursor+=count
    art(len(idx))
    print('estate',len(result),'bytes',len(selected),'draws',len(missing),'missing',missing[:12])
    if missing:
        raise ValueError('unclassified indexed geometry')
    return bytes(result)

def recipe(c):
    import home_road
    import home_dressing
    places = json.loads(Path(__file__).with_name('home_planting.json').read_text())
    refs = [c.payload(encode(c)), c.source('1/DATA/GYM.TRG'), c.source('2/DATA/ASSAULT.TRG'),
            c.source('2/DATA/WALL.TRG'), c.payload(home_tree.recipe(c.game, places)),
            c.payload(home_wall.recipe(c.game)), c.payload(home_doors.recipe(c.game,c.stock)),
            c.payload(home_road.recipe(c)), c.payload(home_dressing.recipe(c))]
    return 'estate 0 '+' '.join(map(str,refs)), 'estate 1'
