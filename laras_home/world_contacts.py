"""Bake optional HD scenery contacts from *this* installation.
Run python -I world_contacts.py <game/1> <output/GYM.WCL> [--report contacts.csv].
Uses the installed HD vertices as authority. Old editor manifests are hints only.
The bake is independent of the engine's native statics and dynamic Kingsmere bodies.
"""
from pathlib import Path
import argparse
import csv
import struct
import sys
from collections import Counter
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import trg
from shire.layout import plots

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("game", type=Path)
parser.add_argument("out", type=Path)
parser.add_argument("--report", type=Path)
args = parser.parse_args()
g = args.game
e = g / "trr_editor"
def manifest(filename):
    for line in (e / filename).read_text(encoding="utf8").splitlines():
        if line.strip() and not line.startswith("#"):
            yield line.split()


scen = list(manifest("scenery.tsv"))
lib = {a[1].split("@")[0]: a[0].split("/")[-1] for a in manifest("library.tsv")}
raw = (g / "DATA/GYM.PHD").read_bytes()
pos = 0


def read(fmt):
    global pos
    fmt = "<" + fmt
    values = struct.unpack_from(fmt, raw, pos)
    pos += struct.calcsize(fmt)
    return values if len(values) > 1 else values[0]


def group(step, fmt="I"):
    global pos
    count = read(fmt)
    pos += step * count


# PHD sector addresses and the native mesh flags. Retain only indices
# into the original sector array to avoid rebuilding the level in memory.
if read("I") != 32:
    raise ValueError("Expected a TR1 PHD")
group(65536)
pos += 4
rooms, stat, defs = [], [], {}
for i in range(read("H")):
    x, z, bot, top = read("4i")
    group(2)             # room geometry
    group(32, "H")       # portals
    nz, nx = read("HH")
    floor = pos
    pos += nz * nx * 8 + 2
    group(18, "H")       # lights
    for j in range(read("H")):
        xx, yy, zz, angle, col, idx = read("iiiHHH")
        stat.append((i, j, xx, yy, zz, angle, idx))
    alt, flags = read("hH")
    rooms.append((x, z, bot, top, nz, nx, floor, alt, flags))
for sz in (2, 2, 4, 32, 6, 8, 2, 4, 2, 18):
    group(sz)
for i in range(read("I")):
    idx, mesh, *bb = read("IH12hH")
    defs[idx] = (bb[:6], bb[6:12], bb[12])


def floorat(room, x, z):
    xx, zz, _, _, nz, nx, ofs, *_ = rooms[room]
    ix, iz = (int(x)-xx)//1024, (int(z)-zz)//1024
    if ix < 0 or ix >= nx or iz < 0 or iz >= nz:
        return -32768
    return struct.unpack_from("b", raw, ofs+(ix*nz+iz)*8+5)[0] * 256


T = trg.read_trg(g / "DATA/GYM.TRG", False)
blob = T["blob"]
ni, nv = struct.unpack_from("<II", blob)
ind = np.frombuffer(blob, "<u4", ni, 8)
verts = np.frombuffer(blob, trg._DISK, nv, 8+ni*4)
lv = verts["n"][:, 3].astype("i4")
mark = verts["p"][:, 3].astype("i4")
lv |= np.where(mark < 0, (-1-mark) >> 12, 0) << 8
tex = np.array([-1]+T["ids"]+[-1]*4)[lv]


def faces(r):
    meta = np.frombuffer(T["rooms"][r]["r44"], dtype="<i4").reshape(-1, 11)
    spans = [ind[t[5]:t[9]+t[10]] for t in meta if t[10]+t[9] > t[5]]
    return np.concatenate(spans) if spans else np.empty(0, dtype=int)


def pack(p):
    """Lossless 48-bit key for a vertex in room-local coordinates."""
    k = p.astype(np.int64)+32768
    return (k[:, 0] << 32)+(k[:, 1] << 16)+k[:, 2]


def ground(r, x, z):
    rx, rz, _, _, nz, nx, ofs, *_ = rooms[r]
    ix, iz = (x-rx)//1024, (z-rz)//1024
    h = np.frombuffer(raw, "i1", nx*nz*8, ofs)[5::8].astype("i4")*256
    return h[np.clip(ix, 0, nx-1)*nz+np.clip(iz, 0, nz-1)]


def wall(r):
    ix = faces(r).reshape(-1, 3)
    pt = verts["p"][ix, :3].astype("i4")
    room = rooms[r]
    pt += np.array([room[0], 0, room[1]], dtype="i4")
    high = np.ptp(pt[:, :, 1], axis=1) >= 125
    ix, p = ix[high], pt[high]
    y0, y1 = p[:, :, 1].min(axis=1), p[:, :, 1].max(axis=1)
    x, _, z = p.mean(axis=1).astype(int).T
    h = ground(r, x, z)
    normal = np.cross(p[:, 1]-p[:, 0], p[:, 2]-p[:, 0]).astype(float)
    select = ((y0 < h-150) & (y1 > h-560) & (y1 < h+800) & (h > -30000) &
              (abs(normal[:, 1]) < np.hypot(normal[:, 0], normal[:, 2])*.42))
    return p[select], tex[ix[select, 0]], h[select]


# Each record is a vertical capsule wall. A tree has identical endpoints.
# Order and radius are deterministic even when the principal axis changes sign.
if len(rooms) != 254 or len(T['rooms']) != len(rooms)+1:
    raise ValueError("This layout needs the 254-room Home with Kingsmere")
records = {}
reasons = Counter()
report = []
def add(r,a,b,top,bottom,radius,source):
    a,b=sorted(tuple(int(round(v)) for v in q) for q in (a,b))
    shape=(*a,*b,int(top),int(bottom),int(round(radius)),r)
    if shape not in records:
        records[shape]=source

def profile(r,p,kind,idx,anchor):
    top=int(p[:,1].min())
    bottom=int(p[:,1].max())
    height=bottom-top
    x,y,z=anchor
    # Some library classes describe the donor slot, not the rendered object.
    asset=scen[idx][0]
    if asset in {'tr1:static:LEVEL6:29','tr1:static:LEVEL3A:22','tr3:static:JUNGLE:2',
                 'tr3:static:JUNGLE:11','tr3:static:TEMPLE:0'}:
        return 'soft'
    if asset=='tr1:static:LEVEL5:2':
        kind='column'
    if asset=='tr1:static:LEVEL3A:20':
        kind='plant_tree'
    if asset.startswith('tr2:static:BOAT:') or asset=='tr2:static:SKIDOO:23':
        kind='post'
    if height<175:
        return 'low'
    if kind=='plant_tree' and height<950:
        return 'soft'
    if rooms[r][-1]&1:
        return 'water'
    if floorat(r,x,z) < -30000:
        return 'sector wall'
    origin=np.array([x,z])
    if r==86 and asset=='tr1:static:LEVEL5:2':  # JOY ground
        # Square plinths on round shafts. Fitting one capsule along the diagonal closed the grass beside them.
        ring=p[(p[:,1]>=bottom-1700) & (p[:,1]<=bottom-760)][:,[0,2]]
        radius=np.max(np.linalg.norm(ring-origin,axis=1))
        add(r,origin,origin,top,bottom,radius,f'column {idx}')
        foot=p[(p[:,1]>=bottom-300) & (np.max(abs(p[:,[0,2]]-origin),axis=1)>radius+20)]
        x0,z0=foot[:,[0,2]].min(0)+24
        x1,z1=foot[:,[0,2]].max(0)-24
        corners=[(x0,z0),(x1,z0),(x1,z1),(x0,z1)]
        for a,b in zip(corners,corners[1:]+corners[:1]):
            add(r,a,b,foot[:,1].min(),bottom,24,f'plinth {idx}')
        return 'column'
    # Slice the load-bearing part, excluding the crown and hanging lamps.
    if kind=='plant_tree':
        low=np.unique(p[p[:,1]>=bottom-min(490,height*.26)][:,[0,2]],axis=0)
        centre=np.median(low,axis=0)
        spread=np.linalg.norm(low-centre,axis=1)
        if np.percentile(spread,50)>280:
            centre=origin
        radius=np.clip(np.median(spread)*.85,45,138)
        if asset=='tr1:static:LEVEL3A:20':
            centre=origin
            radius=72
        if asset=='tr2:static:HOUSE:7':
            centre=origin
            radius=78
        add(r,centre,centre,max(top,bottom-1800),bottom,radius,f'trunk {idx}')
        return 'trunk'
    low=np.unique(p[(p[:,1]>=bottom-760) & (p[:,1]<=bottom)][:,[0,2]],axis=0)
    if len(low)<3:
        low=np.unique(p[:,[0,2]],axis=0)
    if len(low)<3:
        return 'flat'
    basis=np.linalg.eigh(np.cov(low.T))[1]
    lo,hi=np.percentile(low@basis,[2,98],axis=0)
    if hi[0]-lo[0]>hi[1]-lo[1]:
        basis,lo,hi=basis[:,::-1],lo[::-1],hi[::-1]
    centre=basis@((lo+hi)/2)
    radius=np.clip((hi[0]-lo[0])*.44,20,570)
    along=basis[:,1]*max(0,(hi[1]-lo[1])*.49-radius)
    if np.linalg.norm(along)>1800:
        return 'compound'
    add(r,centre-along,centre+along,top,bottom,radius,f'{kind} {idx}')
    return kind

def facade(r,p,idx):
    # Compound kits are rooms, never give them one big bounding box.
    count=len(records)
    pieces={}
    for tri in p.reshape(-1,3,3):
        top,bottom=map(int,(tri[:,1].min(),tri[:,1].max()))
        if bottom-top<60:
            continue
        a,b,c=tri[:,[0,2]].astype(float)
        if np.linalg.norm(c-a)>np.linalg.norm(b-a):
            b,c=c,b
        if np.linalg.norm(c-b)>np.linalg.norm(b-a):
            a,c=c,a
        v,w=b-a,c-a
        length=np.linalg.norm(v)
        if not 25<=length<=3950 or abs(v[0]*w[1]-v[1]*w[0])>length*10:
            continue
        x,z=(a+b)*.5
        h=floorat(r,x,z)
        if h>-30000 and top<h-80 and h-1150<bottom<h+600:
            key=tuple(sorted((tuple(a),tuple(b))))
            pieces.setdefault(key,[]).append((top,bottom))
    # These kits are made out of small courses. Follow only connected faces
    # rising from the floor. Gaps, arches and panels over doors stay open.
    walls={}
    for (a,b),segments in pieces.items():
        h=floorat(r,(a[0]+b[0])/2,(a[1]+b[1])/2)
        bottom=max(s[1] for s in segments)
        if bottom<h-260:
            continue
        top=bottom
        for lo,hi in sorted(segments,key=lambda q:-q[1]):
            if hi<top-12:
                break
            top=min(top,lo)
        if top>h-300 or bottom-top<140:
            continue
        if a[0]==b[0] or a[1]==b[1]:
            axis=int(a[0]==b[0])
            walls.setdefault((axis,a[1-axis],top,bottom),[]).append((a[axis],b[axis]))
        else:
            add(r,a,b,top,bottom,12,f'facade {idx}')
    for (axis,where,top,bottom),spans in walls.items():
        merged=[]
        for start,end in sorted(spans):
            if merged and start<=merged[-1][1]+2 and end-merged[-1][0]<=3900:
                merged[-1][1]=max(end,merged[-1][1])
            else:
                merged.append([start,end])
        for start,end in merged:
            a,b=(where,start),(where,end)
            if not axis:
                a,b=a[::-1],b[::-1]
            add(r,a,b,top,bottom,12,f'facade {idx}')
    # JOY home: the four sides of a solid square pier used to enclose a
    # player-sized hollow. Keep the corners and fill only its inscribed circle.
    if scen[idx][0]=='tr1:kit:LEVEL6:r2_room':
        sides=[s for s,source in records.items() if source==f'facade {idx}']
        if len(sides)==4 and len({s[4:6] for s in sides})==1:
            corners=Counter(p for s in sides for p in (s[:2],s[2:4]))
            (x0,z0),(x1,z1)=np.min(list(corners),0),np.max(list(corners),0)
            if (len(corners)==4 and all(corners[x,z]==2 for x in (x0,x1) for z in (z0,z1))
                    and abs((x1-x0)-(z1-z0))<=2 and 0<x1-x0<=1200):
                centre=((x0+x1)/2,(z0+z1)/2)
                add(r,centre,centre,*sides[0][4:6],min(x1-x0,z1-z0)//2,f'core {idx}')
    return 'facade' if len(records)>count else 'sector or overhead'

def embedded(r,a,xyz,kind,i,anchor):
    # Non-editable temple dressing did not have triangle previews. Verify
    # its six bounds against actual room geometry before using its profile.
    if a[13]=='0':
        return 'native'
    if ':kit:' in a[0]:
        return 'architecture'
    bounds=np.array(a[5:11],float).reshape(3,2)
    lo,hi=bounds.T
    inside=xyz[((xyz>=lo-2)&(xyz<=hi+2)).all(axis=1)]
    if not len(inside) or np.any(inside.max(axis=0)<hi-4) or np.any(inside.min(axis=0)>lo+4):
        return 'unverified'
    if floorat(r,*anchor[::2])-hi[1]>680:
        return 'overhead'
    return profile(r,inside,kind,i,anchor)

mesh=(e/'scenery.mesh').read_bytes()
for r,room in enumerate(rooms):
    relevant=[(i,a) for i,a in enumerate(scen) if int(a[1])==r]
    if not relevant:
        continue
    local_xyz=verts['p'][faces(r),:3]
    coords=np.unique(pack(local_xyz))
    xyz=local_xyz.astype(int)+[room[0],0,room[1]]
    for i,a in relevant:
        off,num=map(int,a[-2:])
        anchor=list(map(int,a[2:5]))
        kind=lib.get(a[0], "kit")
        if not num:
            reason=embedded(r,a,xyz,kind,i,anchor)
        else:
            p=np.frombuffer(mesh,dtype='<i2',count=num*3,offset=off).reshape(-1,3).astype(int)+anchor
            local=p-[room[0],0,room[1]]
            v=np.unique(pack(local))
            ids=np.searchsorted(coords,v)
            hits=(ids<len(coords))
            hits[hits]=coords[ids[hits]]==v[hits]
            if hits.mean()<.96 or np.any(abs(local)>32767):
                reason='stale'
            elif ':kit:' in a[0]:
                reason=facade(r,p,i)
            else:
                reason=profile(r,p,kind,i,anchor)
        reasons[reason]+=1
        report.append((i,a[0],r,*anchor,reason))

# Country scenery is part of the room, without separate object names.
# Follow vertical hard surfaces at standing height, ignoring ground triangles,
# shrubs, signs overhead, water, soft shoulders and native tree proxies.
# Project both triangles of a quad onto the same edge.
def edges(r,materials,area):
    p,t,h=wall(r)
    for tri,mat,floor in zip(p,t,h):
        if mat not in materials:
            continue
        lo,hi=int(min(tri[:,1])),int(max(tri[:,1]))
        if lo>floor-182 or hi<floor-360:
            continue
        xz=tri[:,[0,2]].astype(float)
        ds=np.sum((xz-np.roll(xz,-1,axis=0))**2,axis=1)
        j=int(np.argmax(ds))
        a,b,c=xz[j],xz[(j+1)%3],xz[(j+2)%3]
        length=np.sqrt(ds[j])
        if not 12<=length<=3800:
            continue
        v,w=b-a,c-a
        if abs(v[0]*w[1]-v[1]*w[0])>length*24:
            continue
        # Do not enclose the edges of walkable terraces or road foundations.
        if mat in (1210,3034,6102,1203) and hi-lo<310:
            continue
        add(r,a,b,lo,hi,10,f'{area} {mat}')

for r in sorted(plots()):
    if not rooms[r][-1]&1:
        edges(r,{25,592,1200,1210,3034,6102,1203,1190,1157},'country')

def fnv(data,h=2166136261):
    for v in data:
        h=((h^v)*16777619)&0xffffffff
    return h

def stamp(name):
    with (g/'DATA'/name).open('rb') as f:
        n=f.seek(0,2)
        h=fnv(struct.pack('<I',n))
        for i in range(33):
            f.seek((n-4096)*i//32)
            h=fnv(f.read(4096),h)
        return h

payload=b''.join(struct.pack('<8i',*a) for a in sorted(records))
header=struct.pack('<4s4I',b'WCL1',stamp('GYM.PHD'),stamp('GYM.TRG'),len(records),fnv(payload))
args.out.write_bytes(header+payload)
if args.report:
    with args.report.open('w',encoding='utf8',newline='') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['id','asset','room','x','y','z','result'])
        out.writerows(report)
    with args.report.with_suffix('.native.csv').open('w',encoding='utf8',newline='') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['room','item','x','y','z','yaw','mesh','solid','floor','bounds'])
        for row in stat:
            _,bounds,flags=defs[row[-1]]
            out.writerow([*row,not flags & 1,floorat(row[0],row[2],row[4]),' '.join(map(str,bounds))])
    with args.report.with_suffix('.strips.csv').open('w',encoding='utf8',newline='') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['ax','az','bx','bz','top','bottom','radius','room','source'])
        out.writerows([*s,records[s]] for s in sorted(records))
print(len(rooms),'rooms',len(stat),'statics',sum(not defs[s[-1]][2]&1 for s in stat),'solid')
print(len(scen),'placements',dict(reasons))
print(len(records),'strips in',len(set(s[-1] for s in records)),'rooms',Counter(v.split()[0] for v in records.values()))
