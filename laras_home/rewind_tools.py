"""Blender, background factory scene. Export the seven hand-local REWIND props to GYM.RWT.
Axes are the right wrist's bind axes. Origin is the centre of the curled fingers.
Use a separate background Blender process with a new scene. Output goes to cwd.
"""
import bpy
import math
from math import pi
import random
import struct
from pathlib import Path

def build():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    geom = [[] for _ in range(7)]
    def part(item, name, paint, radius=0):
        obj=bpy.context.object
        obj.name=name
        mat=bpy.data.materials.new(name)
        mat.diffuse_color=(*paint[:3],1.)
        mat.roughness=paint[3]
        obj.data.materials.append(mat)
        if radius:
            bevel=obj.modifiers.new('Wear','BEVEL')
            bevel.width=radius
            bevel.segments=3
        geom[item].append((obj,paint))
        return obj
    def box(item, name, pos, dim, paint, radius, angle=0):
        bpy.ops.mesh.primitive_cube_add(location=pos, size=1)
        obj=bpy.context.object
        obj.dimensions=dim
        bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
        obj.rotation_euler[1]=angle
        return part(item,name,paint,radius)
    def cyl(item,name,pos,r,h,paint,axis=0,edges=48):
        bpy.ops.mesh.primitive_cylinder_add(vertices=edges,radius=r,depth=h,location=pos,rotation=(0,axis,0))
        return part(item,name,paint,min(.55,r*.14,h*.22))
    steel=(.38,.455,.49,.37)
    pewter=(.177,.219,.23,.45)
    rust=(.205,.088,.037,.73)
    zinc=(.61,.66,.65,.27)
    tar=(.049,.044,.037,.69)
    # Pressed galvanised lid, rolled outer edge, paired rivets, bent strap grip.
    cyl(0,'Backplate',(36,0,0),95,4,steel,pi/2,64)
    for x,r,b,col in [(34,95,4,pewter),(32,95,2,zinc),(39,85,2.4,steel),(38,58,2,pewter),
                      (39,55,1.2,zinc),(39,29,2,steel),(34,80,1.5,pewter)]:
        bpy.ops.mesh.primitive_torus_add(major_radius=r,minor_radius=b,major_segments=56,
            minor_segments=7,location=(x,0,0),rotation=(0,pi/2,0))
        part(0,'Spun bead',col)
    for sign in (-1,1):
        box(0,'Strap return',(16,0,sign*31),(36,13,4),pewter,1.8)
        box(0,'Foot',(32,0,sign*37),(3,13,15),steel,1)
        for y in (-3.5,3.5):
            cyl(0,'Rivet',(39,y,sign*40),2,2,zinc,pi/2,10)
    cyl(0,'Grip',(0,0,0),6,65,pewter,0,14)
    # Broken fence rail. Asymmetric end grain and separate splinters.
    oak=(.41,.208,.075,.77)
    box(1,'Rail',(0,0,104),(16,27,305),oak,2)
    rng=random.Random(97)
    for i in range(7):
        z=rng.uniform(5,24)
        box(1,'Sawn fibre',(0,i*3.7-11,253+z*.5),(14,3.9,z+6),
            (.32+i*.024,.148+i*.013,.051+i*.007,.77),.6)
    for side in (-1,1):
        for i in range(20):
            z=rng.uniform(46,227)
            box(1,'Grain',(8*side,rng.uniform(-10,10),z),(.19,rng.uniform(.18,1.1),rng.uniform(8,54)),
                rng.choice([(.57,.294,.117,.82),(.256,.116,.037,.76)]),.06)
        for z in (198,226):
            cyl(1,'Old nail',(8*side,4*side,z),2.8,2,pewter,pi/2,9)
    for z in range(-34,36,8):
        box(1,'Tape',(0,0,z),(17,28,8.15),tar if z%3 else pewter,1.2)
    # Terracotta with three real perforations, weathered edges and a mortar lip.
    clay=(.438,.119,.069,.85)
    obj=box(2,'London common',(0,6,18),(27,40,86),clay,2)
    for z in (-7,18,43):
        bpy.ops.mesh.primitive_cylinder_add(vertices=14,radius=7.3,depth=36,location=(0,6,z),rotation=(0,pi/2,0))
        cutter=bpy.context.object
        cut=obj.modifiers.new('Core','BOOLEAN')
        cut.object=cutter
        cut.operation='DIFFERENCE'
        cutter.hide_render=True
        cutter.hide_set(True)
    box(2,'Mortar',(0,26,29),(21,1.6,55),(.45,.38,.29,.92),.75)
    for side in (-1,1):
        for i in range(28):
            box(2,'Fired speck',(side*13.5,rng.choice([-9,20])+rng.uniform(-2,2),rng.uniform(-20,56)),
                (.21,rng.uniform(.4,1.2),rng.uniform(.5,2.6)),rust,.07)
    # A varnished English willow bat. The shoulders taper into a bound handle.
    willow=(.74,.515,.266,.57)
    wine=(.33,.018,.012,.52)
    gold=(.71,.45,.14,.31)
    enamel=(.032,.169,.132,.44)
    def handle(item, end, paint):
        cyl(item,'Shaft',(0,0,(end-42)/2),7.2,end+42,paint,0,14)
        cyl(item,'Heel',(0,0,-42),9,6,tar,0,14)
        for z in range(-36,48,7):
            cyl(item,'Bound grip',(0,0,z),8.3,7.2,tar if z%3 else pewter,0,12)
        cyl(item,'Ferrule',(0,0,48),8.6,6,gold,0,14)
    handle(3,108,willow)
    box(3,'Willow blade',(0,0,210),(18,46,238),willow,5)
    box(3,'Spine',(-9,0,214),(7,14,195),oak,3)
    for side in (-1,1):
        for i in range(10):
            box(3,'Grain',(9*side,3.8*i-17,233),(.22,.4,148+rng.random()*21),
                (.61,.398,.19,.79),.05)
        box(3,'Club colour',(9.5*side,0,131),(1.6,38,42),wine,1)
        for z in (114,147,157,315):
            box(3,'Pinstripe',(9.7*side,0,z),(1,39,3),gold if z!=315 else wine,.4)
        cyl(3,'County crest',(10.5*side,0,131),9,1.3,gold,pi/2,6)
        cyl(3,'Inlay',(11.3*side,0,131),5,1.4,enamel,pi/2,6)
    # The Last Bell. A pub bell on the end of a bar, with a brass clapper.
    handle(4,222,oak)
    for z,r,h,paint in [(189,12,25,pewter),(211,24,30,gold),(228,31,10,gold),
                        (236,37,9,gold),(243,44,7,gold),(248,49,5,pewter),(251,50,4,gold),
                        (254,44,2,tar),(258,11,11,gold)]:
        cyl(4,'Bell',(0,0,z),r,h,paint,0,28)
    # Builder's maul and a strapped, weighted shield.
    handle(5,242,oak)
    box(5,'Hammer head',(0,0,216),(48,96,48),clay,4)
    for sign in (-1,1):
        box(5,'Steel face',(0,sign*48,216),(51,7,50),pewter,2)
        box(5,'Strap',(0,sign*20,216),(50,7,50),tar,1)
        for y in (-20,20):
            cyl(5,'Bolt',(sign*26,y,216),4,4,steel,pi/2,8)
    for x,r,depth,paint in [(34,82,6,pewter),(38,77,4,enamel),(41,32,5,gold),(46,23,9,pewter),
                            (51,16,6,gold),(54,12,5,steel)]:
        cyl(6,'Guard',(x,0,0),r,depth,paint,pi/2,36)
    for i in range(12):
        a=i*pi/6
        cyl(6,'Anchor',(41,68*math.sin(a),68*math.cos(a)),4,4,gold,pi/2,8)
    for side in (-1,1):
        box(6,'Return',(16,0,side*30),(34,11,6),pewter,2)
    cyl(6,'Grip',(0,0,0),6,65,tar,0,14)
    graph=bpy.context.evaluated_depsgraph_get()
    packs=[]
    for objects in geom:
        data=bytearray()
        for obj,paint in objects:
            inst=obj.evaluated_get(graph)
            mesh=inst.to_mesh()
            mesh.calc_loop_triangles()
            for tri in mesh.loop_triangles:
                normal=inst.matrix_world.to_3x3()@tri.normal
                for i in tri.vertices:
                    p=inst.matrix_world@mesh.vertices[i].co
                    data+=struct.pack('<10f',*p,*normal,*paint)
            inst.to_mesh_clear()
        packs.append(data)
    counts=[len(x)//40 for x in packs]
    assert all(0<n<=48000 and n%3==0 for n in counts),counts
    Path('GYM.RWT').write_bytes(struct.pack('<4s7I',b'RWT2',*counts)+b''.join(packs))
    print('REWIND vertices',counts)
if __name__=='__main__':
    build()
