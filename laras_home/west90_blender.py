"""Run with factory-startup and --background. Load only Westborough's own mesh."""
import bpy,sys,math
import numpy as np
from pathlib import Path
from mathutils import Vector
root=Path(sys.argv[-1]).resolve()
D=np.load(root/'Models/WB90.npz')
bpy.ops.wm.read_factory_settings(use_empty=True)
S=bpy.context.scene
def rgb(c):
    return tuple((max(float(v)/255+.055,0)/1.055)**2.4 for v in c)+(1.,)
mats=[]
for n,c in enumerate(D['swatches']):
    m=bpy.data.materials.new('WB paint %02d'%n)
    m.diffuse_color=rgb(c);m.use_nodes=True
    bs=m.node_tree.nodes.get('Principled BSDF')
    bs.inputs['Base Color'].default_value=rgb(c)
    bs.inputs['Roughness'].default_value=.22 if n in (0,1,5,6,9,10) else .49
    bs.inputs['Metallic'].default_value=.72 if n in (5,6,16,17) else .18 if n in (0,1,2) else 0
    mats.append(m)
def convert(q):
    return np.stack([q[...,0],q[...,2],-q[...,1]],axis=-1)/450.
for k,label in enumerate(['Chassis','FL','FR','RL','RR','Driver door']):
    take=D['bones']==k
    pivot=convert(D['piv'][k])
    q=convert(D['Q'][take])-pivot
    verts,indices=np.unique(q.reshape(-1,3),axis=0,return_inverse=True)
    mesh=bpy.data.meshes.new(label)
    mesh.from_pydata(verts.tolist(),[],indices.reshape(-1,3).tolist());mesh.update()
    ob=bpy.data.objects.new(label,mesh)
    S.collection.objects.link(ob)
    ob.location=pivot
    for m in mats:mesh.materials.append(m)
    mesh.polygons.foreach_set('material_index',np.array(D['material'][take],dtype=np.int32))
    ob['TR_mesh_number']=k
    if k:ob.parent=body
    else:body=ob
    mod=ob.modifiers.new('Studio edge highlights','BEVEL')
    mod.width=.0035;mod.segments=2;mod.limit_method='ANGLE'
bpy.ops.mesh.primitive_plane_add(size=200,location=(0,0,-.004))
floor=bpy.context.object
m=bpy.data.materials.new('Studio');m.diffuse_color=(.245,.263,.256,1)
floor.data.materials.append(m)
S.world=bpy.data.worlds.new("Overcast")
S.world.use_nodes=True
S.world.node_tree.nodes['Background'].inputs['Color'].default_value=(.38,.43,.51,1)
def aim(o,at=(0,0,.89)):
    o.rotation_euler=(Vector(at)-o.location).to_track_quat('-Z','Y').to_euler()
for i,(loc,energy,radius) in enumerate([((3,5,6),650,5),((-4,1,6),620,4),((0,-3,5),720,3)]):
    bpy.ops.object.light_add(type='AREA',location=loc)
    l=bpy.context.object
    l.data.energy=energy;l.data.shape='DISK';l.data.size=radius
    aim(l)
bpy.ops.object.camera_add(location=(6.2,7.2,3.8))
S.camera=bpy.context.object
aim(S.camera)
S.camera.data.lens=56
S.render.resolution_x,S.render.resolution_y=1344,820
S.render.resolution_percentage=100
S.render.engine='CYCLES'
S.cycles.samples=10;S.cycles.use_denoising=True
S.cycles.max_bounces=4
S.render.filepath=str(root/'Preview/Studio.png')
S.render.image_settings.file_format='PNG'
S.unit_settings.system='METRIC'
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Models/Westborough-90.blend'))
bpy.ops.render.render(write_still=True)
