"""Connect a riverside inn and a two-way country circuit to the CAB2 town."""
from pathlib import Path
import sys
import struct
import shutil
import wave
import zlib

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import gray_city as g
import riverside as rv
import trlev
import trg
import westborough as town

S = 1024
PACK = '<i4f6i'


# Inn construction drawings are in their own coordinate system. Locate
# the entire plot together, including its four actors and the bar.
DX, DZ = -28, -483
INN = 198
TOWN = (132, 146)
ROAD = [(173, 174)] + [(186+2*i,187+2*i) for i in range(6)]


def clear_boundary(level, table, ix, vert, index):
    """Remove the former hedge and only the part of the backdrop now occupied."""
    room = level.rooms[index]
    def remove(p):
        x, y, z = p[...,0], p[...,1], p[...,2]
        if index in TOWN:
            return (x.max(1) <= 12*S) & (z.min(1) < 182*S)
        lo, hi = (17,30) if index==164 else (42,50)
        return ((x.min(1) < hi*S) & (x.max(1) > lo*S) & (z.min(1) >= 248*S)
                & (z.max(1) < 249*S) & (y.min(1) >= 1940) & (y.min(1) < g.Y))
    offset = np.array([room.x, 0, room.z])
    coords = np.asarray(room.verts, int)[np.asarray(room.quads)[:,:4],:3]
    omit = remove(coords+offset)
    assert omit.any(), index
    room.quads = [q for q, skip in zip(room.quads,omit) if not skip]
    rec = table['rooms'][index]
    head = list(struct.unpack_from(PACK,rec['r44']))
    first, count = head[5:7]
    assert head[0] == head[8] == head[10] == 0
    old = ix[first:first+count].reshape(-1,3)
    keep = old[~remove(vert['p'][old,:3].astype(int)+offset)].ravel()
    assert keep.size < count
    ix[first:first+keep.size] = keep
    ix[first+keep.size:first+count] = 0
    head[6:11] = [keep.size, first+keep.size, 0, first+keep.size, 0]
    rec['r44'] = struct.pack(PACK,*head)+rec['r44'][44:]


def forecourt(b, heights):
    import layby_inn
    import streetscape as st
    local = {}
    layby_inn.build(b,local)
    for faces in (b.faces,b.hd_faces,b.classic_faces):
        for j,(q,*rest) in enumerate(faces):
            faces[j] = (tuple((x+DX*S,y,z+DZ*S) for x,y,z in q),*rest)
    heights.update({(x+DX,z+DZ):h for (x,z),h in local.items()})
    st.riverside(b,heights)


def pieces(b, grid):
    """Classic twin first, then the original tree bark and wind-weighted foliage."""
    surface = np.concatenate((b.bake(grid,1),b.hd_only))
    tri = np.arange(len(surface)).reshape(-1,4)[:,[0,1,2,0,2,3]].ravel()
    batches = {}
    for kind,params,v,indices in [(0,(0.,)*4,surface,tri),*b.extra]:
        batches.setdefault((kind,*params),[]).append((v,indices))
    for key,batch in batches.items():
        starts = np.cumsum([0]+[len(v) for v,_ in batch])
        raw = trg.packed_vertices(np.concatenate([v for v,_ in batch]))
        unique, inverse = np.unique(raw,return_inverse=True)
        ix = np.concatenate([i.astype(np.int64)+start for start,(_,i) in zip(starts,batch)])
        yield key, unique, inverse.ravel()[ix]


def make_mesh(level, table):
    import layby_road
    import architecture
    import manor_joinery
    import streetscape as st
    from street_finish import Streets
    assert len(table['rooms']) == len(level.rooms)+1
    if len(level.rooms)!=186 or level.rooms[173].z!=247*S:
        raise ValueError('A37 requires a Westborough build without the A37')
    original = table['blob']
    ni,nv = struct.unpack_from('<II',original)
    ix = np.frombuffer(original,'<u4',ni,8).copy()
    vert = trg.read_vertices(original)
    assert len(original)==8+4*ni+nv*trg._DISK.itemsize
    st.replace_fittings(level,table,ix,vert)
    for ri in (*TOWN,164,165):
        clear_boundary(level,table,ix,vert,ri)
    layers = {tid:i+1 for i,tid in enumerate(table['ids'])}
    paint = Streets.existing(layers)
    tree = rv.Tree(HERE/'build/tree_proto.npz')
    sample_at = 24*sum(r.nx*r.nz for r in level.rooms[:g.MARKET])
    sample = table['amb'][sample_at:sample_at+24]
    sky = table['rooms'].pop()
    new_indices, new_vertices, fds = [], [], {}
    # Negative X coordinates use the tail of the grid, clear of the easternmost lot.
    grid = np.zeros((300,490))
    scene = {}
    architecture.refit(level,table,ix,vert,layers,paint,scene,grid)
    manor_joinery.refit(level,table,ix,vert,layers,paint,scene)
    if 6322 in layers:
        original=original[:8+4*ni]+trg.packed_vertices(vert).tobytes()
    del vert
    areas = {}
    for row,pair in enumerate(ROAD):
        z = 248+30*row
        for column,ri in enumerate(pair):
            x = 12+column*30
            areas[ri] = (x,z,x+30,z+30)
            if row:
                assert len(level.rooms)==ri
                rv.scenery_room(level,areas[ri])
                g.portal_both(level,ROAD[row-1][column],ri,1,z,x,x+30,g.SKY,fds)
        if row:
            g.portal_both(level,*pair,0,42,z,z+30,g.SKY,fds)
    areas[INN] = (-18,152,12,182)
    rv.scenery_room(level,areas[INN])
    g.portal_both(level,INN,132,0,12,152,176,g.SKY,fds)
    g.portal_both(level,INN,146,0,12,176,182,g.SKY,fds)
    surfaces, heights = {}, {}
    for ri,box in areas.items():
        r = level.rooms[ri]
        b = town.Borough(r)
        b.ri,b.layers,b.tree,b.finish = ri,layers,tree,paint
        heights.update(dict.fromkeys(g.rect(*box),0))
        if ri==INN:
            forecourt(b,heights)
        else:
            layby_road.build(b,box,heights)
        for x,z in g.rect(*box):
            h = heights[x,z]
            assert isinstance(h,int) and -90<h<=100, (x,z,h)
            grid[x,z] = h
            ceiling = g.SKY//256
            if ri==INN:
                u,v = x-DX,z-DZ
                if (18<=u<33 and 651<=v<663 or 22<=u<25 and v==650) and h<10:
                    ceiling = 0 if v==650 else -3
            else:
                ceiling = layby_road.ceiling(x,z,h,ceiling)
            g.sector(r,x,z)[:] = [0,65535,255,10-h,255,ceiling]
        surfaces[ri] = b
    for ri,b in surfaces.items():
        records = []
        for key,unique,indices in pieces(b,grid):
            new_indices.append((indices+nv).astype('<u4').tobytes())
            new_vertices.append(unique.tobytes())
            nv += len(unique)
            end = ni+len(indices)
            records.append(struct.pack(PACK,*key,ni,end-ni,end,0,end,0))
            ni = end
        data = dict(n44=len(records),r44=b''.join(records),flags=0,pad=0,m=0,r28=b'')
        if ri in ROAD[0]:
            assert not table['rooms'][ri]['m']
            table['rooms'][ri] = data
        else:
            assert ri==len(table['rooms'])
            table['rooms'].append(data)
            n = b.r.nx*b.r.nz
            table['amb'] += sample*n
            table['nsec'] += n
    table['rooms'].append(sky)
    table['blob'] = b''.join([struct.pack('<II',ni,nv),ix.tobytes(),*new_indices,
                              original[8+ix.nbytes:],*new_vertices])
    assert len(table['blob'])==8+4*ni+20*nv
    assert table['nsec']==sum(r.nx*r.nz for r in level.rooms)
    st.town_detail(level,table,tree,paint,layers,grid,scene)
    verify(level)
    return INN


def verify(level):
    """Check real floor links, including both city exits and the public bar."""
    def path(ri,x,z):
        cell = g.sector(level.rooms[ri],x,z)
        if cell[0] and level.floordata[cell[0]]==0x8001:
            ri = level.floordata[cell[0]+1]
            cell = g.sector(level.rooms[ri],x,z)
        assert cell[3]==10 and cell[5]<=0, (ri,x,z,cell)
        return ri
    for z in (163,164):
        ri = 132
        for x in range(23,-6,-1):
            ri = path(ri,x,z)
        assert ri==INN
        for x in range(-5,24):
            ri = path(ri,x,z)
        assert ri==132
    for z in range(164,176):
        path(INN,-5,z)
    for x in range(-5,3):
        path(INN,x,175)
    for x,ri in ((21,164),(25,164),(45,165)):
        for z in range(246,261):
            ri = path(ri,x,z)
        for z in range(260,245,-1):
            ri = path(ri,x,z)
    layby_road_check(level,path)


def layby_road_check(level,path):
    import layby_road
    ri = 173
    for x,z in layby_road.drive():
        ri = path(ri,x,z)
    assert ri==173
    for pair in ROAD:
        for ri in pair:
            assert all(s[5]==rv.TREE_STATIC for s in level.rooms[ri].statics)


def counter_motion(data):
    """Counter attendant. Turn to the shelf, draw a hand across the bar and tap the bell."""
    import posebank as pb
    import west_traffic
    sk = pb.Skeleton(data, 7, 6)
    frames = []
    for f in range(104):
        def pulse(a,b,c,d):
            return pb.smooth((f-a)/(b-a)) * (1-pb.smooth((f-c)/(d-c)))
        reach = pulse(3,23,62,87)
        slide = pulse(19,43,57,76)
        nod = pulse(41,49,52,65)
        glance = pulse(0,11,17,31)
        sk.begin(sk.root)
        sk.set(7, pb.rotation((-13*slide, -15*glance+7*slide, -3*reach)) @ sk.r[7])
        sk.set(14, pb.rotation((12*reach+7*nod, -23*glance, 0)) @ sk.r[14])
        for chain, side in (((8,9,10),-1),((11,12,13),1)):
            hand = sk.pos(chain[2])
            goal = np.array((135-115*slide, -556+12*nod, 102+154*slide)) if side>0 else np.array((-155,-549,92))
            if reach:
                sk.solve(chain,hand+(goal-hand)*reach, np.array([.6*side,1.,-.4]))
        frames.append(sk.pack())
    return west_traffic.append(data,frames,0)


def staff(level, room, src, dst, drv):
    import west_traffic as wt
    oldsize = (src/'GYM.PDP').stat().st_size
    pdp = wt.read_pdp(src/'GYM.PDP')
    data = wt.AnimSet(pdp)
    mot = bytearray((src/'GYM.MOT').read_bytes())
    phy = drv.index(b'PHY2')
    if (len(level.items) != 249 or len(data.anims) != 1426 or
            struct.unpack_from('<I',drv,phy+4)[0] != oldsize or
            mot[:8] != struct.pack('<4sI',b'MOT1',oldsize)):
        raise ValueError('The inn requires a matching Westborough CAB2 build')
    clip = counter_motion(data)
    assert clip == 1426 and data.anims[clip][7] == 103
    assert next(m[5] for m in data.movs if m[0]==7) == 277
    import inn_acting
    extra = inn_acting.perform(data, mot)
    for obj,x,z,yaw in [(7,29.5,660.23,-32768),(148,31.5,658.55,0),(7,21.5,655.45,-16384),
                        (27,28.65,658.83,21300)]:
        level.items.append([obj,room,round((x+DX)*S),g.Y,round((z+DZ)*S),yaw,-1,0])
    data.store(pdp)
    packed = wt.write_pdp(pdp)
    struct.pack_into('<I',drv,phy+4,len(packed))
    struct.pack_into('<I',mot,4,len(packed))
    (dst/'GYM.PDP').write_bytes(packed)
    (dst/'GYM.MOT').write_bytes(mot)
    # MOT offsets are unchanged. Keep the index available to the motion tests.
    if (src/'GYM.motions.json').is_file():
        import json
        index = json.loads((src/'GYM.motions.json').read_text('utf8'))
        index.update(extra)
        (dst/'GYM.motions.json').write_text(json.dumps(index,indent=2)+'\n',encoding='utf8',newline='')


def voices(source, destination):
    """Any independently recorded dialogue, numbered in script order."""
    ids = ('hill05','hill06','hill00','hill01','hill02','hill03','hill04')
    optional = ('hill_bill','hill_question','hill_shelf','hill_contact','hill_aside','hill_help')
    optional += tuple(f'hire_{role}{i}' for role in ('c','g') for i in range(1,5))
    ids += tuple(name for name in optional if (source/(name+'.wav')).is_file())
    files = [source/(name+'.wav') for name in ids]
    scores = {name: source/(name+'_music.wav') for name in ids if (source/(name+'_music.wav')).is_file()}
    room = source/'hill_pub.wav'
    extras = list(scores.values()) + ([room] if room.is_file() else [])
    frames = {}
    for path in files + extras:
        with wave.open(str(path),'rb') as f:
            frames[path.stem] = f.getnframes()
            if (f.getsampwidth()!=2 or f.getnchannels() not in (1,2) or f.getframerate()!=44100
                    or not 4410 <= f.getnframes() <= 44100*60):
                raise ValueError(f'{path.name} needs mono/stereo PCM16 at 44.1 kHz (0.1 to 60 seconds)')
    for path in files:
        lip = path.with_suffix('.wav.lip')
        if not lip.is_file():
            continue
        size = lip.stat().st_size
        if size < 20 or size > 8+4096*12 or (size-8)%12:
            raise ValueError(f'Invalid phoneme table in {lip.name}')
        table = lip.read_bytes()
        if table[:8] != struct.pack('<4sI', b'LIP1', zlib.crc32(path.read_bytes())):
            raise ValueError(f'Regenerate {lip.name} from the final WAV')
        last = 0
        for start, end, phone in struct.iter_unpack('<II4s', table[8:]):
            if not last <= start < end <= frames[path.stem]*1000//44100 or not phone[0] or phone[-1]:
                raise ValueError(f'Invalid phone at {start} ms in {lip.name}')
            last = end
        extras.append(lip)
    for name, score in scores.items():
        if frames[score.stem] != frames[name]:
            raise ValueError(f'{score.name} must have the same frame count as {name}.wav')
    destination.mkdir(exist_ok=True, parents=True)
    defs = ['[level]','level = 0']
    for path in files:
        defs.extend(['','[sound '+path.stem+']','file = '+path.name,'bus = sfx','volume = 78'])
        if path.stem in scores:
            score = scores[path.stem]
            defs.extend(['','[sound '+score.stem+']','file = '+score.name,
                         'follow = '+path.stem,'bus = music','volume = 78'])
    if room.is_file():
        defs.extend(['','[space hill_bar]','rooms = 198','reverb = room 1',
                     '','[bed hill_pub]','file = '+room.name,'where = hill_bar',
                     'fade = 950','bus = sfx','volume = 78'])
    for path in files + extras:
        if path.resolve() != (destination/path.name).resolve():
            shutil.copyfile(path,destination/path.name)
    with (destination/'hill.sound').open('w',encoding='utf8',newline='') as f:
        f.write('\n'.join(defs)+'\n')


NIGHT_IDS = (6313,6314,6315,6316,6317,6319,6320,6321,6322)


def night_layers(table,src,dst,folder):
    from street_finish import checked
    if set(NIGHT_IDS).intersection(table['ids']):
        raise ValueError('Home night picture IDs already occupied')
    files=[checked(folder/f'{tid}.DDS') for tid in NIGHT_IDS]
    if not all(tid-210 in table['ids'] for tid in NIGHT_IDS[:-1]):
        raise ValueError('Night windows require the corresponding daytime street pictures')
    trg.append_pictures(table,NIGHT_IDS)
    trg.check_home_budget(table['ids'],src)
    (dst/'TEX').mkdir(exist_ok=True)
    for path in files:
        shutil.copyfile(path,dst/'TEX'/path.name)


def build(src, dst, night=None):
    level = trlev.read_level(src/'GYM.PHD')
    table = trg.read_trg(src/'GYM.TRG',False)
    drv = bytearray((src/'GYM.DRV').read_bytes())
    if drv[-72:-68] != b'CAB2' or struct.unpack_from('<I',drv,len(drv)-68)[0] != (src/'GYM.PHD').stat().st_size:
        raise ValueError('Expected matching CAB2 and PHD')
    dst.mkdir(exist_ok=True, parents=True)
    if night:
        night_layers(table,src,dst,night)
    room = make_mesh(level,table)
    staff(level,room,src,dst,drv)
    phd = trlev.write_tr1(level)
    struct.pack_into('<I',drv,len(drv)-68,len(phd))
    (dst/'GYM.PHD').write_bytes(phd)
    (dst/'GYM.DRV').write_bytes(drv)
    (dst/'GYM.TRG').write_bytes(trg.write_trg(table))
    again = trlev.read_level(dst/'GYM.PHD')
    verify(again)
    assert again.items == level.items and len(again.rooms) == 199
    print('A37: two town connections, circuit passable, Rust & Rain Inn reachable in room',room)


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('src',type=Path)
    parser.add_argument('dst',type=Path)
    parser.add_argument('--voices',type=Path)
    parser.add_argument('--night',type=Path,help='Night window DDS directory')
    args = parser.parse_args()
    if args.dst.exists():
        parser.error('Choose an unused output directory')
    build(args.src,args.dst,args.night)
    if args.voices:
        voices(args.voices,args.dst/'trr_sounds')
