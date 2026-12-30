"""charges.py SRC_OUT DST_OUT -- fit railway signal boxes to a finished split set."""
import os
from pathlib import Path
import shutil
import struct
import sys

import numpy as np
import room_paint
import rooms
from places_under import unpack, add_mips
from stage_rules import HEADER, unpack_tables, check, Index
from textures import encode
import signal_boxes as boxes


class File:
    """Keep all untouched compressed blocks, including the light, byte for byte."""
    def __init__(self, path):
        data = path.read_bytes()
        self.head = bytearray(data[:32])
        self.tables, self.packed = unpack_tables(data)

    def raw(self, tag):
        stride, size, how, blocks, data = self.packed[tag]
        return unpack(data, 0, size, stride, how, blocks)

    def set(self, tag, data):
        stride = self.packed[tag][0]
        how, body, blocks = rooms.squeeze(tag, stride, data)
        self.packed[tag] = stride, len(data), how, blocks, body

    def write(self, path):
        header = self.head.copy()
        path.unlink(missing_ok=True)   # no write through hard links
        with path.open('wb') as f:
            f.write(header+bytes(32*len(self.packed)))
            for tag,(stride,size,how,blocks,body) in self.packed.items():
                f.write(bytes(-f.tell()%16))
                header.extend(HEADER.pack(tag,stride,f.tell(),size,how,blocks))
                f.write(body)
            f.seek(0)
            f.write(header)


def stock(main, deep):
    old = np.frombuffer(main.raw(b'MODL'),rooms.MODEL)
    names = {s.decode():i for i,s in enumerate(old['name'])}
    models = {n:k for n,k in boxes.models().items() if n not in names}
    if not models:
        return old, names
    layers, art = room_paint.sheet({t['pic'][1] for k in models.values() for t in k.tag if t['pic']})
    start, = struct.unpack_from('<I',deep.head,16)
    check(start+len(layers)<=255,'too many sheets')
    if layers:
        conv = os.environ.get('TEXCONV') or Path.home()/'tools/texconv/texconv.exe'
        enc = encode([p.convert('RGBA') for p in layers],conv,True)
        more = b''.join(pic[m] for m in range(8) for pic in enc)
        deep.set(b'SHEE',add_mips(deep.raw(b'SHEE'),more,start,len(layers),1024,8,16))
        struct.pack_into('<I',deep.head,16,start+len(layers))
    out = dict(VERT=[],INDX=[],nv=deep.packed[b'VERT'][1]//24,ni=deep.packed[b'INDX'][1]//4,
               sheets={n:(start+i,*uv) for n,(i,*uv) in art.items()})
    rows = list(old)
    for name,k in models.items():
        row = boxes.pack_model(out,name,k)
        row['near'] = 2
        names[name] = len(rows)
        rows.append(row)
    for key in ('VERT','INDX'):
        tag = key.encode()
        deep.set(tag,deep.raw(tag)+np.concatenate(out[key]).tobytes())
    count,_,_,version = struct.unpack('<4I',main.raw(b'DEEP'))
    main.set(b'DEEP',struct.pack('<4I',count,out['nv'],out['ni'],version))
    models = np.array(rows,rooms.MODEL)
    main.set(b'MODL',models.tobytes())
    return models,names


def slice_of(row, field):
    a,n = map(int,row[field])
    return slice(a,a+n)


def install(main, models, names):
    plans = np.frombuffer(main.tables[b'PLAN'],rooms.PLAN).copy()
    uses = np.frombuffer(main.tables[b'USES'],rooms.USE)
    copies = np.frombuffer(main.raw(b'COPY'),rooms.COPY)
    new_uses, new_copies = [], []
    for i,row in enumerate(plans):
        room = row['name'].decode()
        left, right = len(new_uses),len(new_copies)
        for u in uses[slice_of(row,'uses')]:
            if not u['name'].startswith((b'sp_charge_',b'sp_pistols')):
                new_uses.append(u)
        for c in copies[slice_of(row,'copies')]:
            if models[c['model']]['name'] not in (b'kt_fogbox',b'kt_backplate'):
                new_copies.append(c)
        if room.startswith('kc_') and room[3:] in boxes.SITES:
            k = boxes.RoomKit(None)
            boxes.fit(k,room[3:])
            new_uses.extend(np.array((n.encode(),p,r),rooms.USE) for n,p,r in k.uses)
            for n,R,p,tint,seed in sorted(k.copies,key=lambda c:c[0]):
                new_copies.append(np.array((p,1.,rooms.quaternion(R),tint,seed,names[n],i),rooms.COPY))
        row['uses'] = left,len(new_uses)-left
        row['copies'] = right,len(new_copies)-right
    main.set(b'USES',np.array(new_uses,rooms.USE).tobytes())
    main.set(b'COPY',np.array(new_copies,rooms.COPY).tobytes())
    main.set(b'PLAN',plans.tobytes())


def verify(dst):
    main,deep = File(dst/'rooms.trr'),File(dst/'deep.trr')
    Index(main.tables)
    models = np.frombuffer(main.raw(b'MODL'),rooms.MODEL)
    copies = np.frombuffer(main.raw(b'COPY'),rooms.COPY)
    uses = np.frombuffer(main.tables[b'USES'],rooms.USE)
    plans = np.frombuffer(main.tables[b'PLAN'],rooms.PLAN)
    verts = np.frombuffer(deep.raw(b'VERT'),rooms.VERTEX)
    inds = np.frombuffer(deep.raw(b'INDX'),'<u4')
    _,nv,ni,_ = struct.unpack('<4I',main.raw(b'DEEP'))
    check((nv,ni)==(len(verts),len(inds)),'split size')
    layers, = struct.unpack_from('<I',deep.head,16)
    check(len(deep.raw(b'SHEE'))==layers*sum((1024>>i)**2 for i in range(8)),'mip size')
    total = 0
    for n in boxes.MODELS:
        rows = models[models['name']==n.encode()]
        check(len(rows)>0,n)
        m = rows[0]
        check(m['near']&2 and m['count'] and (n!='kt_fogbox' or m['nclear']),n)
        for a,b,c in [('first','count','base'),('clear','nclear','pad')]:
            if not m[b]:
                continue
            ix = inds[m[a]:m[a]+m[b]]
            check(len(ix)==m[b] and int(ix.max())+int(m[c])<nv,n)
            material = verts[ix+m[c]]['m']
            check(np.all((material[(material&768)==256]&255)<layers),n)
            total += len(ix)//3
    found = set()
    for i,row in enumerate(plans):
        site = row['name'].decode()[3:]
        if site not in boxes.SITES or not row['name'].startswith(b'kc_'):
            continue
        u = uses[slice_of(row,'uses')]
        c = copies[slice_of(row,'copies')]
        check(np.all(c['room']==i),site)
        fronts = c[models[c['model']]['name']==b'kt_fogbox']
        check(len(fronts)==len(boxes.SITES[site]),site)
        for num,x,y,z,turn in boxes.SITES[site]:
            name = ('sp_charge_'+str(num)).encode()
            pair = u[u['name']==name]
            check(len(pair)==2 and pair[0]['reach']>0>pair[1]['reach'] and num not in found, name)
            check(np.linalg.norm(fronts['p']-[x,y+1.31,z],axis=1).min()<.001,name)
            check(np.linalg.norm(pair[0]['p']-fronts['p'],axis=1).min()<.061,name)
            found.add(num)
    check(len(found)==sum(map(len,boxes.SITES.values())),'missing boxes')
    check(sum(uses['name']==b'sp_pistols')==2,'pistol belt')
    print(f'Read back {len(found)} cases, {len(boxes.SITES)} rooms, belt, {len(boxes.MODELS)} models, {total} triangles, {layers} sheets')


def refit(src,dst):
    src,dst = Path(src),Path(dst)
    check(src.resolve()!=dst.resolve(),'use a separate output folder')
    dst.mkdir(parents=True,exist_ok=True)
    main,deep = File(src/'rooms.trr'),File(src/'deep.trr')
    install(main,*stock(main,deep))
    deep.write(dst/'deep.trr')
    main.write(dst/'rooms.trr')
    (dst/'city.trc').unlink(missing_ok=True)
    shutil.copyfile(src/'city.trc',dst/'city.trc')
    del main,deep
    verify(dst)


if __name__=='__main__':
    if len(sys.argv)!=3:
        sys.exit(__doc__)
    refit(*sys.argv[1:])
