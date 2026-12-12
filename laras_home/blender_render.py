"""Blender (background) render of an exported level OBJ.
blender --background --factory-startup --python blender_render.py -- <obj> <out.png> top <res>
blender ... -- <obj> <out.png> persp <res> <camx> <camy> <camz> <tx> <ty> <tz> [lens]
Coordinates in sectors (Blender x = TR x/1024, y = TR z/1024, z = -TR y/1024)."""
import bpy, sys, math
from mathutils import Vector

argv = sys.argv[sys.argv.index('--') + 1:]
import os
GAIN = float(os.environ.get('GAIN', '1'))
obj, out, mode, res = argv[0], argv[1], argv[2], int(argv[3])
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.wm.obj_import(filepath=obj, forward_axis='Y', up_axis='Z')
objs = [o for o in bpy.context.scene.objects if o.type == 'MESH']
ONLY = os.environ.get('ONLY')            # comma list of room numbers to keep
if ONLY:
    keep = {f'room{k}' for k in ONLY.split(',')}
    for o in list(objs):
        if o.name.split('.')[0] not in keep:
            bpy.data.objects.remove(o, do_unlink=True)
    objs = [o for o in bpy.context.scene.objects if o.type == 'MESH']
for m in bpy.data.materials:
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes.get('Principled BSDF')
    tex = None
    for n in nt.nodes:
        if n.type == 'TEX_IMAGE':
            tex = n
    out_n = nt.nodes.get('Material Output')
    emit = nt.nodes.new('ShaderNodeEmission')
    vc = nt.nodes.new('ShaderNodeVertexColor')
    mul = nt.nodes.new('ShaderNodeMixRGB'); mul.blend_type = 'MULTIPLY'; mul.inputs[0].default_value = 1.0
    if tex:
        tex.interpolation = 'Closest' if False else 'Linear'
        if tex.image:
            tex.image.alpha_mode = 'CHANNEL_PACKED'      # colour is not premultiplied by TRR's alpha
        nt.links.new(tex.outputs['Color'], mul.inputs[1])
    nt.links.new(vc.outputs['Color'], mul.inputs[2])
    nt.links.new(mul.outputs['Color'], emit.inputs['Color'])
    emit.inputs['Strength'].default_value = GAIN
    mix = nt.nodes.new('ShaderNodeMixShader')
    transp = nt.nodes.new('ShaderNodeBsdfTransparent')
    mix.inputs[0].default_value = 1.0   # TRR alpha is not opacity on opaque surfaces
    if m.name.startswith('A') and tex:   # alpha-tested records (foliage): alpha is opacity
        gt = nt.nodes.new('ShaderNodeMath'); gt.operation = 'GREATER_THAN'; gt.inputs[1].default_value = 0.5
        nt.links.new(tex.outputs['Alpha'], gt.inputs[0]); nt.links.new(gt.outputs[0], mix.inputs[0])
        m.use_backface_culling = False
    nt.links.new(transp.outputs[0], mix.inputs[1])
    nt.links.new(emit.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out_n.inputs['Surface'])
    m.blend_method = 'HASHED' if hasattr(m, 'blend_method') else None
    if not m.name.startswith('A'):
        m.use_backface_culling = True

mn = Vector((1e9, 1e9, 1e9)); mx = Vector((-1e9, -1e9, -1e9))
for o in objs:
    for v in o.bound_box:
        w = o.matrix_world @ Vector(v)
        mn = Vector(map(min, mn, w)); mx = Vector(map(max, mx, w))
sc = bpy.context.scene
cam_d = bpy.data.cameras.new('cam')
cam = bpy.data.objects.new('cam', cam_d)
sc.collection.objects.link(cam)
sc.camera = cam
cam_d.clip_end = 2000
if mode == 'top':
    cam_d.type = 'ORTHO'
    size = max(mx.x - mn.x, mx.y - mn.y)
    cam_d.ortho_scale = size
    cam.location = ((mn.x + mx.x) / 2, (mn.y + mx.y) / 2, mx.z + 50)
    cam.rotation_euler = (0, 0, 0)
    w = mx.x - mn.x; h = mx.y - mn.y
    sc.render.resolution_x = int(res * w / size)
    sc.render.resolution_y = int(res * h / size)
    print('TOPVIEW', mn.x, mn.y, mx.x, mx.y, size)
else:
    cx, cy, cz, tx, ty, tz = map(float, argv[4:10])
    cam_d.lens = float(argv[10]) if len(argv) > 10 else 18
    cam.location = (cx, cy, cz)
    d = Vector((tx, ty, tz)) - Vector((cx, cy, cz))
    cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    sc.render.resolution_x = res
    sc.render.resolution_y = int(res * 9 / 16)
sc.render.engine = 'BLENDER_EEVEE_NEXT'
sc.world = bpy.data.worlds.new('w')
sc.world.use_nodes = True
sc.world.node_tree.nodes['Background'].inputs[0].default_value = (0.35, 0.5, 0.75, 1)
sc.view_settings.view_transform = 'Standard'
sc.render.filepath = out
bpy.ops.render.render(write_still=True)
