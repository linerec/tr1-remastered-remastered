"""Finish sight lines across the estate, the market, the river and the coast.

Run once on the assembled Westborough build. Keep the simulation grid, floor
commands, actor indices and picture order intact. Sight portals are visual only.
"""
import math
from pathlib import Path
import struct

import numpy as np

import riverside as rv
import trg
import trlev
import town_edges
from country import Country
from street_finish import Streets
from westborough import Borough, S, Y, layout

PACK = struct.Struct('<i4f6i')


def sight_lines(rooms):
    # Keep these separate from portal_both, which would create walkable doors.
    def pair(i, j, axis, at, lo, hi, bot=3):
        for a, b, side in ((i, j, axis[0]), (j, i, axis[1])):
            r = rooms[a]
            if any(p['room'] == b for p in r.portals):
                raise ValueError(f'unexpected or duplicate sight line {a} -> {b}')
            Country.portal(r, b, side, at*S, lo*S, hi*S, -12*S, bot*S)
            points = r.portals[-1]['verts']
            assert np.abs(points).max() < 32768

    # Above the east wall the original house could see the gate, but neither meadow.
    for i, j, a, b in ((43, 78, 23, 31), (33, 79, 49, 55), (34, 79, 55, 67)):
        pair(i, j, 'EW', 71, a, b)
    # The far side of the ha-ha is a continuous lawn between the old and new rooms.
    for i, j, a, b in ((37, 120, 27, 34), (37, 121, 34, 35), (36, 121, 35, 49),
                       (35, 121, 49, 56), (35, 122, 56, 63), (34, 122, 63, 71)):
        pair(i, j, 'NS', 67, a, b)
    pair(119, 37, 'EW', 27, 67, 80)
    for i, j, a, b in ((79, 122, 71, 76), (82, 122, 76, 78), (82, 123, 78, 100)):
        pair(i, j, 'NS', 76, a, b)
    # Extend the view over the two low hedges. The passage remains seven cells wide.
    for a, b, lo, hi in ((104, 119, 1, 27), (119, 104, 1, 27),
                         (119, 120, 2, 34), (120, 119, 2, 34)):
        r = rooms[a]
        door, = [k for k in r.portals if k['room'] == b]
        door['verts'] = [((lo if x+r.x == 20*S else hi)*S-r.x, y, z) for x,y,z in door['verts']]


def lawn(b, x0, x1, z0, z1, height, material='field'):
    # Use a shared lattice at room seams viewed from either side of the wall.
    step = 1 if height is north else 2
    for x in range(x0, x1, step):
        for z in range(z0, z1, 2):
            u, v = min(x+step, x1), min(z+2, z1)
            q = [(i*S, Y-round(height(i,j)*256), j*S) for i,j in ((x,v),(u,v),(u,z),(x,z))]
            b.face_hd(q, rv.normal(q), material)


def meadow(x, z):
    # Raise the land under the existing trees outside the old south wall.
    d = max(0, 23-z)
    return 3.4 + 1.5*math.sin(.22*x+.32*z) + .030*d*d + .10*d*math.sin(.3*x)


def north(x, z):
    # A shallow ridge hides the old room boundary. Ends match the level street.
    return max(0, min(1, (x-27)*.35, (70-x)*.22, (80-z)*.28)) * (
        4.9 + 1.35*math.cos(.23*x+.36*z) + 1.1*math.sin(.37*x))


def wall(b, z, x0, x1, sign):
    # Back of the existing parapet. Its town-facing side had no polygons.
    for x in range(x0, x1, 2):
        u = min(x1,x+2)
        b.side(0, sign, z, x, u, -.25, 13.5, 'brick2')
        b.side(0, sign, z, x, u, 13.5, 14, 'cap')


def backs(b, z, side):
    # The old market only built facades facing a walkable sector.
    for x, end, floors in ((1,5,3), (5,9,2 if side>0 else 3), (9,14,3), (14,20,3 if side>0 else 4)):
        for u in range(x,end,2):
            v = min(end,u+2)
            for k in range(floors):
                b.side(0,side,z,u,v,5*k,5*k+4.55,'sash' if k else 'brick')
                b.side(0,side,z,u,v,5*k+4.55,5*k+5,'cap')
        for u in (x+.11,end-.11):
            b.box(u,z+.04*side,.083,.083,0,5*floors,'iron')
    for x in range(1,20,2):
        b.box(x+.5,z+side*.62,.98,.46,-.3,1.7,'hedge')


def avenue(b):
    # Stone dressings and wrought iron between the original four brick gate piers.
    for x in (20.5,26.5):
        for z in (69.5,77.5):
            for width, low, high, mat in ((1.055,0,.7,'base'),(1.09,.7,.9,'cap'),
                                           (1.025,14,14.3,'cap'),(1.085,18.4,19.1,'cap'),
                                           (1.17,19.1,19.55,'base'),(.88,19.55,20,'cap'),
                                           (.44,20,20.38,'iron'),(.32,20.38,21.44,'bulb'),
                                           (.48,21.44,21.64,'iron'),(.23,21.64,21.9,'gold')):
                b.box(x,z,width,width,low,high,mat)
    for x in (19.91,27.09):
        for start,end in ((67,69),(70,77),(78,80)):
            for h in (2.5,4.18):
                b.box(x,(start+end)/2,.044,end-start,h,h+.12,'iron')
            for j in range((end-start)*5):
                z = start+.1+j*.2
                b.box(x,z,.027,.027,2.2,4.55,'iron')
                b.box(x,z,.044,.044,4.55,4.71,'gold')


def promenade(b, z):
    # Refine the existing green shelter and the seats between the two supports.
    x=170.3
    for d in (-1.3,1.3):
        for w,lo,hi,m in ((.24,0,.42,'base'),(.205,.42,.55,'gold'),(.205,4,4.15,'gold'),
                          (.25,4.15,4.5,'iron')):
            b.box(x,z+d,w,w,lo,hi,m)
        for j in range(4):
            w=.08+j*.074
            b.box(x,z+d,w+.18,w,3.55+j*.21,3.76+j*.21,'green')
    for y,width,length,m in ((4.47,1.43,3.23,'iron'),(4.8,1.47,3.24,'gold'),
                             (4.9,1.34,3.14,'iron'),(5.,1.1,3.,'green'),(5.1,.65,2.91,'green')):
        b.box(x,z,width,length,y,y+.107,m)
    for side in (-1,1):
        b.box(x+side*.55,z,.08,3.08,4.08,4.52,'green')
        b.box(x+side*.55,z,.087,3.09,4.05,4.12,'gold')
        for j in range(-7,8):
            b.box(x+side*.55,z+.19*j,.1,.034,4.12,4.48,'iron')
    for dz in (-.82,0,.82):
        b.box(170.45,z+dz,.53,.09,0,.57,'iron')
        b.box(170.72,z+dz,.13,.08,.55,1.72,'iron')
    b.box(170.45,z,.51,2.23,.54,.66,'bark')
    for j in range(4):
        b.box(170.68,z,.08,2.23,.72+.24*j,.905+.24*j,'bark')


def lantern(b, x, z, base):
    # Fit mouldings to the existing post, staying within its footprint.
    for width,lo,hi,mat in ((.29,0,.18,'base'),(.28,.47,.58,'iron'),(.22,.58,.68,'gold'),
                            (.15,.68,.98,'iron'),(.14,4.85,5.02,'gold'),(.27,5.02,5.23,'iron'),
                            (.38,5.2,5.26,'iron'),(.35,5.96,6.02,'iron'),(.27,6.24,6.4,'iron'),
                            (.115,6.4,6.62,'gold')):
        b.box(x,z,width,width,base+lo,base+hi,mat)
    for dx in (-.165,.165):
        for dz in (-.165,.165):
            b.box(x+dx,z+dz,.037,.037,base+5.23,base+6,'iron')


def bridge(b, lo, hi):
    # The road meets a deck on land, but under it the retaining face must go
    # all the way down to the river bed even in the two-room King's Bridge.
    for z, sign in ((rv.RZ0,1),(rv.RZ1,-1)):
        for x in range(lo,hi):
            b.side(0,sign,z,x,x+1,rv.BED,rv.DECK,'brick2')
            b.side(0,sign,z+sign*.018,x,x+1,-10,-9.1,'base')
            b.side(0,sign,z+sign*.018,x,x+1,-3.2,rv.DECK,'cap')
        for x in (lo+.16,hi-.16):
            b.box(x,z+sign*.15,.32,.36,rv.BED,rv.DECK,'base')
    for x,sign in ((lo,-1),(hi,1)):
        if x == 56:  # interior seam of King's Bridge
            continue
        for k in range(rv.RZ0,rv.RZ1):
            if k%8==4:
                lantern(b,x+sign*.15,k+.5,1.8)
    for x in (lo+.06,hi-.06):
        for z in range(rv.RZ0,rv.RZ1,2):
            b.box(x,z+1,.18,2,-2.3,-1.9,'cap')
            b.box(x,z+1,.17,2,-1.9,-.38,'brick2')
            b.box(x,z+1,.22,2,-.38,-.14,'base')


def finish(level, hd, tree_path):
    rooms = level.rooms
    if len(rooms)!=186 or len(hd['rooms'])!=187 or (rooms[119].x,rooms[119].z)!=(19*S,66*S):
        raise ValueError('expected the assembled Westborough level')
    tree = rv.Tree(tree_path)
    layers = {n:i+1 for i,n in enumerate(hd['ids'])}
    paint = Streets.existing(layers)
    areas, heights, *_ = layout()
    grid = np.zeros((260,300),float)
    for p,h in heights.items():
        grid[p] = h
    scene = {}

    def surface(i):
        if i not in scene:
            b = Borough(rooms[i])
            b.layers, b.finish, b.hd_mode = layers, paint, True
            scene[i] = b
        return scene[i]

    def trees(b, sites, height):
        # No new classic statics or collision. Plant below the interpolated lawn.
        for x,z in sites:
            y = Y - round((height(x,z)-.9)*256)
            scale = 1.10 + .35 * math.sin(.76*x+.31*z)
            b.extra.extend(tree.place(b.r.x,b.r.z,x*S,y,z*S,scale,x+z*.3))

    sight_lines(rooms)
    backs(surface(104),67,1)
    backs(surface(102),23,-1)
    avenue(surface(119))
    for i,x,u in ((40,27,39),(41,39,50),(42,50,57),(43,57,71)):
        b = surface(i)
        wall(b,23,x,u,-1)
        lawn(b,x,u,-7,23,meadow)
        trees(b,[(j,12+3*math.sin(j*.47)) for j in range(x+1,u,4)],meadow)
    b = surface(102)
    lawn(b,1,27,-7,23,meadow)
    trees(b,[(5,14),(10,11),(16,13),(23,8)],meadow)

    # Keep the side views resident when the camera looks back down the lane.
    b = surface(119)
    def verge(x,z):
        return .7+min(6,(20-x)*.65)*(.8+.2*math.cos(z))

    lawn(b,1,20,67,80,verge)
    trees(b,[(6,71),(9,76),(13,69),(16,73),(17,78)],verge)
    lawn(b,27,50,67,80,north)
    wall(b,67,27,50,1)
    for i,x,u in ((120,27,34),(121,34,56),(122,56,70)):
        b = surface(i)
        lawn(b,x,u,67,80,north)
        wall(b,67,x,u,1)
        trees(b,[(j,73+1.9*math.sin(j*.51)) for j in range(x+2,u,4)],north)
    for i,x,u in ((37,27,35),(36,35,49),(35,49,63),(34,63,70)):
        lawn(surface(i),x,u,67,80,north)
    # The old western hill started one square behind the shops at its full
    # height. Continue the slope past the side of the street, down to the lane.
    def hill(x,z):
        return rv.ground_h(x,82)*min(1.,max(0.,(z-58)/24))
    lawn(surface(120),-19,12,68,82,hill)
    lawn(surface(120),-19,1,58,68,hill)
    for i,lo,hi in ((102,23,37),(103,37,53),(104,53,67)):
        b = surface(i)
        lawn(b,-18,1,lo,hi,lambda x,z: min(14, (1-x)*.8))
        for z in range(lo,hi,2):
            b.side(-1,0,1,z,z+2,0,10 if i==103 else 15,'brick2')
    lawn(surface(119),-11,1,58,80,hill)
    trees(surface(119),[(-6,68),(-4,74),(-2,66)],hill)
    trees(surface(120),[(-12,78),(-8,75),(-4,79),(1,73),(6,78)],hill)
    for i,(x,z,u,v) in areas.items():
        if x<=170<u and z>=152:
            b=surface(i)
            for k in range(z,v):
                if k%24==20:
                    promenade(b,k+.5)
                if k%6==2:
                    lantern(b,170.7,k+.5,0)
        if z <= rv.RZ0 < v:
            for left,right,_ in rv.BRIDGES:
                if max(left,x)<min(right,u):
                    bridge(surface(i),max(left,x),min(right,u))
    town_edges.join(level, hd, surface, grid)
    return append(hd, scene, grid, replace_hill=True)


def append(hd, scene, grid, *, replace_hill=False):
    blob=hd['blob']
    ni,nv=struct.unpack_from('<II',blob)
    index=np.frombuffer(blob,'<u4',ni,8)
    original=trg.read_vertices(blob)
    cursor,base=ni,nv
    indices,vertices=[],[]
    for i,b in sorted(scene.items()):
        room=hd['rooms'][i]
        records=list(PACK.iter_unpack(room['r44']))
        additions={}
        faces=b.shade(b.hd_faces,grid)[0]
        quads=np.arange(len(faces)).reshape(-1,4)[:,[0,1,2,0,2,3]].ravel()
        for typ,params,v,ix in [(0,(0.,)*4,faces,quads)]+b.extra:
            if not len(v):
                continue
            packed,remap=np.unique(trg.packed_vertices(v),return_inverse=True)
            vertices.append(packed)
            additions.setdefault((typ,*params),[]).append(remap.ravel()[ix]+base)
            base+=len(packed)
        for key,blocks in additions.items():
            row=next((k for k,r in enumerate(records) if r[:5]==key),None)
            if row is None:
                row=len(records)
                records.append((*key,0,0,0,0,0,0))
            rec=records[row]
            if rec[8] or rec[10]:
                raise ValueError('cannot extend a blended record')
            old=index[rec[5]:rec[5]+rec[6]]
            if replace_hill and i==120 and key[0]==0:
                # Replace the steep first two rows of the western field.
                q=old.reshape(-1,3)
                p=original['p'][q,:3].astype(int)+[b.r.x,0,b.r.z]
                layer=original['n'][q[:,0],3]
                cut=(p[:,:,0].max(1)<=12*S)&(p[:,:,2].max(1)<=82*S)
                cut&=np.isin(layer,[b.layers[n] for n in (3041,3032)])
                old=q[~cut].ravel()
            new=np.concatenate([old,*blocks]).astype('<u4')
            assert len(new)%3==0 and new.max()<base
            end=cursor+len(new)
            records[row]=(*key,cursor,len(new),end,0,end,0)
            indices.append(new)
            cursor=end
        room['n44']=len(records)
        room['r44']=b''.join(PACK.pack(*r) for r in records)
    hd['blob']=(struct.pack('<II',cursor,base)+index.tobytes()+np.concatenate(indices).tobytes()+
                blob[8+4*ni:]+np.concatenate(vertices).tobytes())
    assert len(hd['blob'])==8+4*cursor+20*base
    return len(scene),base-nv


def assemble(src, out, tree):
    src,out=Path(src),Path(out)
    level=trlev.read_level(src/'GYM.PHD')
    hd=trg.read_trg(src/'GYM.TRG',False)
    count,n=finish(level,hd,tree)
    out.mkdir(parents=True,exist_ok=True)
    (out/'GYM.PHD').write_bytes(trlev.write_tr1(level))
    (out/'GYM.TRG').write_bytes(trg.write_trg(hd))
    print(f'Exterior detail in {count} rooms, {n} new vertices')
