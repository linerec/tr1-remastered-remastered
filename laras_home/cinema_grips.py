"""Bake local hand variants in Blender. The player's meshes stay on their machine."""
from pathlib import Path
import struct
import bpy
from mathutils import Vector


def read_hand(src):
    data = src.read_bytes()
    if (len(data) != 61920 or data[:4] != b'TRM\x02' or
            struct.unpack_from('<I', data, 52)[0] != 1 or
            struct.unpack_from('<III', data, 60) != (0,8436,1874)):
        raise ValueError('Expected the matched bare hand mesh')
    faces = list(struct.iter_unpack('<3H', data[72:72+8436*2]))
    vertices = [Vector(struct.unpack_from('<3f', data, k)) for k in range(len(data)-1874*24,len(data),24)]
    if any((v.x<0)!=(i<937) for i,v in enumerate(vertices)):
        raise ValueError('Unexpected wrist layout')
    return faces, vertices


# Hand bind coordinates. The clip faces the projected positive X direction.
PINCH = Vector((-50,51,6))
SHAFT = Vector((.28,-.73,.59)).normalized()
CLIP = (Vector((1,0,0))-SHAFT*SHAFT.x).normalized()


def smooth(t):
    t=min(1.,max(0.,t))
    return t*t*(3.-2.*t)


def finger_pads(faces,rest):
    # In this bare-hand mesh each pad is split at its UV seam. Follow both
    # connected islands and leave the wrist and the other fingers in place.
    left=[f for f in faces if max(f)<937]
    links=[set() for _ in range(937)]
    for face in left:
        for i in face:
            links[i].update(face)
    def pads(*seeds):
        found=set()
        todo=list(seeds)
        while todo:
            i=todo.pop()
            if i not in found:
                found.add(i)
                todo.extend(links[i]-found)
        return found
    thumb,index,middle=pads(94,514),pads(86,565),pads(78,497)
    if (len(left),len(thumb),len(index),len(middle))!=(1406,73,112,122):
        raise ValueError('Expected paired islands of the original bare hand')
    u=Vector((-SHAFT.y,SHAFT.x,0)).normalized()
    v=SHAFT.cross(u)
    # Place the pads against three sides of the shaft. Work on welded vertices
    # while fitting so neither side of a UV seam can move independently.
    import numpy as np
    surface,remap=np.unique(np.array(rest[:937]),axis=0,return_inverse=True)
    remap=remap.ravel()
    tri=remap[np.array(left)]
    frame=np.array([u,v,SHAFT]).T
    origin=np.array(PINCH)
    base=(surface-origin)@frame
    target=base.copy()
    y=surface[:,1]
    def ramp(lo,hi):
        t=np.clip((y-lo)/(hi-lo),0,1)
        return (t*t*(3.-2.*t))[:,None]
    def vertices(group):
        return np.unique(remap[list(group)])
    lower=ramp(29,62)
    target+=lower*[1.,-4.1,3.2]
    # Shape the little and ring fingers towards the palm.
    target+=ramp(55,72)*[-2.,-6.8,6.5]
    for group,goal in [
        (index,base+ramp(35,61)*[.25,-.15,3.2]+ramp(58,76)*[-5.3,-8.3,5.1]),
        (middle,base+ramp(36,63)*[1.,-2.4,3.8]+ramp(55,75)*[-2.2,-5.1,7.5]),
        (thumb,base+ramp(26,46)*[3.6,3.,-3.3]+ramp(41,55)*[2.15,-10.5,-9.9])]:
        ids=vertices(group)
        target[ids]=goal[ids]
    # Local rotations keep the nail plates and knuckles from flattening
    # while the pads conform to the pen.
    i,j=np.vstack([tri[:,[0,1]],tri[:,[1,2]],tri[:,[2,0]]]).T
    ii,jj=np.unique(np.vstack([np.array([i,j]).T,np.array([j,i]).T]),axis=0).T
    edges=base[ii]-base[jj]
    count=np.bincount(ii,minlength=len(base))[:,None]
    fixed=(y<26)
    strength=1.25-.85*ramp(48,59)
    strength[vertices(thumb)]=.34
    strength[fixed]=500.
    pos=target.copy()
    clip=np.array(CLIP)@frame
    start=np.flatnonzero(np.r_[True,ii[1:]!=ii[:-1]])
    used=ii[start]
    for step in range(64):
        diff=pos[ii]-pos[jj]
        cov=np.add.reduceat(diff[:,:,None]*edges[:,None,:],start,axis=0)
        r,_,rt=np.linalg.svd(cov)
        rot=np.zeros((len(pos),3,3))
        r[:,:,2]*=np.sign(np.linalg.det(r@rt))[:,None]
        rot[used]=r@rt
        rotated=np.einsum('ijk,ik->ij',(rot[ii]+rot[jj])*.5,edges)
        for _ in range(3):
            s=np.add.reduceat(pos[jj]+rotated,start,axis=0)
            pos[used]=(s+(strength*target)[used])/(count+strength)[used]
        # Face constraints cover the barrel, gold bands and spring clip.
        near=tri[np.min(np.linalg.norm(pos[tri,:2],axis=2),axis=1)<6.5]
        for _ in range(2 if step<63 else 20):
            n=pos[near,:2].mean(axis=1)
            n/=np.maximum(np.linalg.norm(n,axis=1)[:,None],1.e-8)
            support=np.maximum(3.42,4.4*(n@clip[:2])+.91)
            for k in range(3):
                ids=near[:,k]
                depth=support-(pos[ids,:2]*n).sum(axis=1)
                mask=depth>0
                pos[ids[mask],:2]+=n[mask]*depth[mask,None]
    pos[fixed]=base[fixed]
    points=[Vector(p) for p in (pos@frame.T+origin)[remap]]
    for i in range(937):
        points[i]=rest[i].lerp(points[i],smooth((rest[i].y-13)/18))
    validate_fit(points,left)
    return points


def validate_fit(points,faces):
    # A separating plane for every face against the swept pen, including
    # the barrel bands (radius 3.21) and the clip (4.4 plus a .7 wire).
    # The test covers all axial slide positions, including nib contact.
    from mathutils.bvhtree import BVHTree
    tree=BVHTree.FromPolygons(points,faces,all_triangles=True)
    for i,j in tree.overlap(tree):
        if i<j and all((points[a]-points[b]).length>.001 for a in faces[i] for b in faces[j]):
            raise ValueError(f'Hand faces overlap at {i} and {j}')
    margin=1000.
    projected=[(p-PINCH)-SHAFT*(p-PINCH).dot(SHAFT) for p in points]
    for face in faces:
        tri=[projected[i] for i in face]
        candidates=list(tri)
        for a,b in zip(tri,tri[1:]+tri[:1]):
            edge=b-a
            if edge.length_squared>1.e-9:
                candidates.append(a-edge*(edge.dot(a)/edge.length_squared))
        def gap(n):
            support=max(3.21,4.4*n.dot(CLIP)+.70)
            return min(t.dot(n) for t in tri)-support
        d=max(gap(q.normalized()) for q in candidates)
        if d<.1:
            raise ValueError(f'Pen intersects or grazes hand triangle {face} ({d:.3f})')
        margin=min(margin,d)
    print('Hand triangles',len(faces),'minimum separating margin',round(margin,3))


def bake_grips(items, output):
    """Transfer the relaxed fist to the rest topology and close around each prop."""
    assert bpy.app.background and not bpy.data.filepath
    faces, rest = read_hand(Path(items)/'HAND_BARE_REST.TRM')
    _, curled = read_hand(Path(items)/'HAND_BARE_RUN.TRM')
    writing=finger_pads(faces,rest)
    result = bytearray(struct.pack('<4sII', b'GRP2',len(rest),2))
    library = bpy.data.scenes.new('Hand fittings')
    for side, name, radius in [(0,'Fountain pen',3.1),(1,'Receiver',7.1)]:
        # Both halves keep their original indices for the in-game skin weights,
        # lighting and UVs. Never substitute vertices from the other hand.
        obj = bpy.data.objects.new(name,bpy.data.meshes.new(name))
        library.collection.objects.link(obj)
        obj.data.from_pydata(rest,[],faces)
        obj.shape_key_add(name='Rest')
        key = obj.shape_key_add(name=name)
        for i,base in enumerate(rest):
            if i//937!=side or base.y<13:
                continue
            if side==0:
                key.data[i].co=writing[i]
                continue
            q=curled[i].copy()
            inner=64-q.x
            q.x-=.19*inner
            q.y+=min(4.,inner*.25)
            key.data[i].co=base.lerp(q,smooth((base.y-13)/18.))
        key.value = 1.
        offsets = [a.co-v for a,v in zip(key.data,rest)]
        if max(d.length for d in offsets)>50 or sum(d.length>1 for d in offsets)<300:
            raise ValueError('Unexpected grip topology')
        for i,d in enumerate(offsets):
            result.extend(struct.pack('<4f',*d,radius if i//937==side else 0.))
        print(name,sum(d.length>.001 for d in offsets),'modified vertices')
    result.extend(struct.pack('<6f',*PINCH,*SHAFT))
    out=Path(output)
    out.mkdir(exist_ok=True,parents=True)
    (out/'GYM.GRP').write_bytes(result)
    bpy.data.libraries.write(str(out/'Fittings.blend'),{library},fake_user=True,compress=True)
    bpy.data.scenes.remove(library)


def build_study(items,output,props,depth=35.):
    """Load the actual prop and left hand together, in the wrist's local frame."""
    from mathutils import Matrix
    from mathutils.bvhtree import BVHTree
    out=Path(output)
    raw=(out/'GYM.GRP').read_bytes()
    if len(raw)!=60004 or raw[:4]!=b'GRP2':
        raise ValueError('Expected fitted hands')
    faces,rest=read_hand(Path(items)/'HAND_BARE_REST.TRM')
    faces=[f for f in faces if max(f)<937]
    rest=rest[:937]
    pen_data=Path(props).read_bytes()
    if pen_data[:8] not in (struct.pack('<4sI',b'SET1',13),struct.pack('<4sI',b'SET1',14)):
        raise ValueError('Expected the matching prop pack')
    offset=8
    for j in range(4):
        count,=struct.unpack_from('<I',pen_data,offset)
        offset+=4
        if j<3:
            offset+=count*40
    rows=list(struct.iter_unpack('<10f',pen_data[offset:offset+count*40]))
    studio=bpy.data.scenes.new('Writing study')
    def add(name,points,polygons):
        m=bpy.data.meshes.new(name)
        m.from_pydata(points,[],polygons)
        ob=bpy.data.objects.new(name,m)
        studio.collection.objects.link(ob)
        return ob
    hand=add('Left hand',rest,faces)
    hand['fitting']='writing'
    hand.shape_key_add(name='Rest')
    key=hand.shape_key_add(name='Writing')
    for i,p in enumerate(rest):
        key.data[i].co=p+Vector(struct.unpack_from('<3f',raw,12+i*16))
    key.value=1.
    hand.active_shape_key_index=1
    hand.show_only_shape_key=True
    links=[set() for _ in rest]
    for f in faces:
        for i in f:
            links[i].update(f)
    for name,a,b in [('Thumb',94,514),('Index',86,565),('Middle',78,497)]:
        found=set()
        todo=[a,b]
        while todo:
            j=todo.pop()
            if j not in found:
                found.add(j)
                todo.extend(links[j]-found)
        hand.vertex_groups.new(name=name).add(sorted(found),1,'REPLACE')
    metal=[r[:3] for r in rows]
    tris=[(i,i+1,i+2) for i in range(0,count,3)]
    pen=add('Fountain pen',metal,tris)
    pen['fitting']='pen'
    x=CLIP.cross(SHAFT)
    pen.matrix_world=Matrix((x,CLIP,SHAFT)).transposed().to_4x4()
    pen.location=PINCH-depth*SHAFT
    pen.lock_location=pen.lock_rotation=pen.lock_scale=(True,True,True)
    pen.hide_select=True
    def mat(ob,label,rgb,metallic):
        m=bpy.data.materials.new(label)
        m.diffuse_color=(*rgb,1)
        m.metallic=metallic
        m.roughness=.4
        ob.data.materials.append(m)
    mat(hand,'Clay',(.76,.46,.32),0)
    mat(pen,'Lacquer',(.016,.02,.025),.15)
    mat(pen,'Brass',(.81,.49,.15),.75)
    for f in pen.data.polygons:
        f.material_index=int(rows[3*f.index][6]>.2)
    studio.view_layers[0].update()
    current=[v.co for v in key.data]
    validate_fit(current,faces)
    a=BVHTree.FromPolygons(current,faces,all_triangles=True)
    b=BVHTree.FromPolygons([pen.matrix_world@v.co for v in pen.data.vertices],tris,all_triangles=True)
    if a.overlap(b):
        raise ValueError('The actual prop intersects the posed hand')
    print('Checked',len(tris),'pen triangles in Blender')
    return studio,hand,pen


def write_study(hand,items,output):
    """Transfer an edited Writing shape key back to the pen variant only."""
    out=Path(output)/'GYM.GRP'
    data=bytearray(out.read_bytes())
    if len(data)!=60004 or data[:4]!=b'GRP2' or data[-24:]!=struct.pack('<6f',*PINCH,*SHAFT):
        raise ValueError('Rebuild this study with its matching grip file')
    faces,rest=read_hand(Path(items)/'HAND_BARE_REST.TRM')
    faces=[f for f in faces if max(f)<937]
    key=hand.data.shape_keys.key_blocks['Writing']
    if (len(key.data)!=937 or [tuple(p.vertices) for p in hand.data.polygons]!=faces or
            any((p.co-base).length>.001 for p,base in zip(hand.data.vertices,rest))):
        raise ValueError('Edit only the Writing shape, keeping the original topology')
    pts=[p.co.copy() for p in key.data]
    seams={}
    for i,p in enumerate(pts):
        delta=p-rest[i]
        ref=seams.setdefault(tuple(rest[i]),p)
        if ((p-ref).length>.001 or delta.length>50 or
                (rest[i].y<=26 and delta.length>.001)):
            raise ValueError('Open seam, excessive edit or moved wrist')
        struct.pack_into('<3f',data,12+i*16,*delta)
    validate_fit(pts,faces)
    out.write_bytes(data)
