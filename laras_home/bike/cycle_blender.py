"""Blender 4.4 authoring and export for the Westborough touring bicycle.

Use build_scene() in a fresh scene, then export_model(path). The hierarchy has
one pivot per moving part. Blender axes are X right, Y forward and Z up.
"""
from pathlib import Path
import sys

import bpy
from mathutils import Vector
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cycle_model
from geom import Mesh

PIVOTS = [(0,0,0), (0,143,348), (0,223,146), (0,-223,146),
          (0,-26,131), (58,42,131), (-58,-94,131)]
PARTS = ['Frame', 'Steering', 'Front wheel', 'Rear wheel', 'Crank', 'Right pedal', 'Left pedal']
COLOURS = dict(paint=(.085,.056,.32), chrome=(.73,.76,.79), alu=(.49,.54,.57), rubber=(.018,.021,.025),
               leather=(.18,.058,.016), amber=(.96,.28,.035), cast=(.03,.043,.052), steel=(.24,.27,.3),
               enamel=(.87,.8,.63), spring=(.21,.22,.25))
SCALE = 1/420


def material(name):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.diffuse_color = (*COLOURS[name], 1.)
    m.metallic = .87 if name in ('chrome','alu','steel','spring') else .24 if name=='paint' else 0
    m.roughness = .21 if m.metallic > 0 else .54
    return m


def build_scene():
    scene = bpy.context.scene
    if bpy.data.collections.get('Westborough cycles'):
        raise RuntimeError('Use a fresh Blender scene')
    scene.unit_settings.system = 'METRIC'
    group = bpy.data.collections.new('Westborough cycles')
    scene.collection.children.link(group)
    pivots = []
    for i,(pivot, parent) in enumerate(zip(PIVOTS, (-1,0,1,0,0,4,4))):
        obj = bpy.data.objects.new(PARTS[i], None)
        group.objects.link(obj)
        obj.empty_display_size = .045
        obj['joint'] = i
        if parent >= 0:
            obj.parent = pivots[parent]
        obj.location = (Vector(pivot)-Vector(PIVOTS[max(0,parent)]))*SCALE
        pivots.append(obj)

    def attach(obj, bone):
        group.objects.link(obj)
        obj.parent = pivots[bone]
        obj['cycle_bone'] = bone

    base = cycle_model.build()
    for i in range(7):
        select = base.bone == i
        ids, triangles = np.unique(base.F[select].reshape(-1),return_inverse=True)
        points = base.V[ids][:,[0,2,1]] * [1,1,-1]
        mesh = bpy.data.meshes.new(PARTS[i]+' assembly')
        mesh.from_pydata(((points-PIVOTS[i])*SCALE).tolist(), [], triangles.reshape(-1,3).tolist())
        mats, sub = np.unique(base.mat[select], return_inverse=True)
        for m in mats:
            mesh.materials.append(material(str(m)))
        mesh.polygons.foreach_set('material_index',sub.astype(np.int32))
        mesh.update()
        mesh.set_sharp_from_angle(angle=.77)
        mesh.shade_smooth()
        attach(bpy.data.objects.new(mesh.name,mesh),i)

    # A detachable leather tool roll with a folded map tucked under a pair of straps.
    # Keep the bag narrow so the rider's trailing leg clears it while mounting.
    def block(name, xyz, size, colour, width, n=3):
        m = bpy.data.meshes.new(name)
        m.from_pydata([(x*size[0]*SCALE/2,y*size[1]*SCALE/2,z*size[2]*SCALE/2)
                       for z in (-1,1) for y in (-1,1) for x in (-1,1)], [],
                      [(0,2,3,1),(4,5,7,6),(0,1,5,4),(2,6,7,3),(0,4,6,2),(1,3,7,5)])
        m.materials.append(material(colour))
        o = bpy.data.objects.new(name,m)
        attach(o,0)
        o.location = Vector(xyz)*SCALE
        mod = o.modifiers.new('Rolled edge', 'BEVEL')
        mod.width, mod.segments = width*SCALE, n
        mod.harden_normals = True
        return o

    block('Saddlebag', (0,-233,343), (87,89,47),'leather',12,5)
    block('Folded flap',(0,-235,359),(91,88,22),'leather',9,4)
    block('Ordnance map',(3,-231,371),(75,65,3.2),'enamel',1,2).rotation_euler.z=.11
    for x in (-25,25):
        block('Leather strap',(x,-234,347),(8,96,58),'cast',3,2)
        block('Buckle',(x,-282,350),(12,4,12),'chrome',1.6)
        block('Strap tongue',(x,-284,349),(7,2,7),'leather',.6)
        for y in (-196,-272):
            block('Stud',(x,y,376),(3,3,2),'amber',.7)
    # Handmade enamel badge, brass border and three narrow brass frame bands.
    block('Head badge surround',(0,157,319),(11,5,20),'amber',2.2)
    block('Head badge',(0,160,319),(8,3,15),'paint',1.)
    for y in (-61,-54,111):
        bpy.ops.mesh.primitive_torus_add(major_radius=6.25*SCALE, minor_radius=1.15*SCALE,
                                        major_segments=16, minor_segments=6)
        o = bpy.context.object
        for coll in list(o.users_collection):
            coll.objects.unlink(o)
        o.name = 'Fine frame band'
        attach(o,0)
        o.location = Vector((0,y,333))*SCALE
        o.rotation_euler.x = np.pi/2
        o.data.materials.append(material('amber'))
    bpy.context.view_layer.update()
    return group


def export_model(path):
    graph = bpy.context.evaluated_depsgraph_get()
    model = Mesh()
    for source in bpy.data.collections['Westborough cycles'].objects:
        if source.type != 'MESH':
            continue
        obj = source.evaluated_get(graph)
        mesh = obj.to_mesh()
        mesh.calc_loop_triangles()
        vertices = np.array([tuple(obj.matrix_world @ v.co) for v in mesh.vertices])[:,[0,2,1]] * [1,-1,1] / SCALE
        for i, material in enumerate(mesh.materials):
            faces = np.array([tuple(t.vertices) for t in mesh.loop_triangles if t.material_index == i])
            if not len(faces):
                continue
            used, ids = np.unique(faces.reshape(-1), return_inverse=True)
            model.add((vertices[used],ids.reshape(-1,3)),int(source['cycle_bone']),material.name)
        obj.to_mesh_clear()
    model.done()
    model.N = model.corner_normals()
    np.savez_compressed(path, **{k:getattr(model,k) for k in ('V','F','N','uv','mat','bone')})
    print('Roadster triangles', len(model.F), 'nodes', np.bincount(model.bone))


if __name__ == '__main__':
    if '--' not in sys.argv:
        raise SystemExit('Pass -- followed by a new output folder')
    dst = Path(sys.argv[sys.argv.index('--')+1]).resolve()
    dst.mkdir(parents=True,exist_ok=False)
    if any(o.name not in {'Camera','Cube','Light'} for o in bpy.data.objects) or not bpy.app.background:
        raise RuntimeError('Use a fresh background session with --factory-startup')
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build_scene()
    export_model(dst/'cycle.npz')
    bpy.ops.wm.save_as_mainfile(filepath=str(dst/'Westborough.blend'))
