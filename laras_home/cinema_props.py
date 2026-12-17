"""Original Home set pieces. Run from Blender MCP in a clean, separate background scene."""
import bpy, bmesh, math, struct
from math import sin, cos, pi
from mathutils import Vector, Matrix
from pathlib import Path

IVORY=(.82,.72,.53,.36)
BONE=(.66,.555,.39,.33)
JET=(.062,.049,.036,.26)
INK=(.021,.017,.012,.55)
BLACK=(.035,.029,.022,.31)
GOLD=(.69,.433,.165,.21)
PAPER=(.91,.828,.66,.82)
OAK=(.29,.131,.052,.36)
WINE=(.323,.064,.042,.44)
SEAM=(.128,.026,.018,.51)

def model(destination):
    dest=Path(destination)
    dest.mkdir(exist_ok=True,parents=True)
    scene=bpy.context.scene
    assert bpy.app.background and not bpy.data.filepath, 'Run this in a fresh background process'
    old=bpy.data.collections.get('Location props')
    if old:
        for ob in list(old.all_objects):
            bpy.data.objects.remove(ob,do_unlink=True)
        bpy.data.collections.remove(old)
    collection=bpy.data.collections.new('Location props')
    scene.collection.children.link(collection)
    palette={}
    groups={}
    def start(name):
        nonlocal prop
        prop=name
        groups[name]=[]
    prop=''
    def mesh(name,v,f,colour,smooth=True):
        m=bpy.data.meshes.new(name)
        m.from_pydata(v,[],f)
        m.update()
        if smooth:
            for face in m.polygons:
                face.use_smooth=True
        ob=bpy.data.objects.new(name,m)
        collection.objects.link(ob)
        if colour not in palette:
            mat=bpy.data.materials.new(name+' finish')
            mat.diffuse_color=(*colour[:3],1)
            mat.roughness=colour[3]
            palette[colour]=mat
        m.materials.append(palette[colour])
        groups[prop].append((ob,colour))
        return ob
    def loft(name,rings,col,cap=True):
        k=len(rings[0])
        faces=[]
        for j in range(len(rings)-1):
            for i in range(k):
                p=j*k+i
                q=j*k+(i+1)%k
                faces.append((p,q,q+k,p+k))
        if cap:
            faces.extend([tuple(reversed(range(k))),tuple(range((len(rings)-1)*k,len(rings)*k))])
        return mesh(name,[v for r in rings for v in r],faces,col)
    def rect(name,loc,size,rad,col,bevel=None,tilt=0):
        x,y,z=loc
        a,b,h=(i*.5 for i in size)
        r=min(rad,a*.985,b*.985)
        e=min(.94*r,.9*h,bevel if bevel is not None else r)
        R=Matrix.Rotation(tilt,3,'X')
        rings=[]
        for side in (-1,1):
            for t in ([pi/2,pi/4,0] if side<0 else [0,pi/4,pi/2]):
                span=r-e*(1-cos(t))
                rim=[]
                for j,(u,v) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
                    for seg in range(5):
                        angle=(j+seg*.25)*pi/2
                        p=R@Vector((u*(a-r)+span*cos(angle),v*(b-r)+span*sin(angle),side*(h-e+e*sin(t))))
                        rim.append((x+p.x,y+p.y,z+p.z))
                rings.append(rim)
        return loft(name,rings,col)
    def lathe(name,loc,profile,col,n=24,axis=(0,0,1)):
        q=Vector((0,0,1)).rotation_difference(Vector(axis).normalized())
        return loft(name,[[Vector(loc)+q@Vector((r*cos(2*pi*i/n),r*sin(2*pi*i/n),z)) for i in range(n)]
                         for z,r in profile],col)
    def tube(name,pts,r,col,n=8):
        path=list(map(Vector,pts))
        z=Vector((0,0,1))
        rings=[]
        for j,p in enumerate(path):
            axis=(path[min(j+1,len(path)-1)]-path[max(0,j-1)]).normalized()
            if abs(z.dot(axis))>.99:z=Vector((1,0,0))
            x=axis.cross(z).normalized()
            z=x.cross(axis).normalized()
            rings.append([p+(x*cos(2*pi*i/n)-z*sin(2*pi*i/n))*r for i in range(n)])
        return loft(name,rings,col)
    def label(text,loc,h,col,angle=0):
        curve=bpy.data.curves.new(text,'FONT')
        curve.body=text
        curve.size=h
        curve.align_x='CENTER'
        curve.align_y='CENTER'
        curve.resolution_u=3
        obj=bpy.data.objects.new(text,curve)
        collection.objects.link(obj)
        bpy.context.view_layer.update()
        m=bpy.data.meshes.new_from_object(obj.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        R=Matrix.Rotation(angle,3,'X')
        mesh(text,[Vector(loc)+R@v.co for v in m.vertices],[tuple(f.vertices) for f in m.polygons],col,False)
        bpy.data.objects.remove(obj,do_unlink=True)
        bpy.data.meshes.remove(m)
    start('Exchange')
    rect('Black rubber foot',(0,0,2),(93,90,4),10,JET,1)
    rect('Lower shell',(0,0,8),(100,97,12),13,BONE,3)
    rect('Case seam',(0,0,14),(99,96,1.2),12,BLACK)
    rect('Upper shell',(0,0,19.6),(100,97,10.7),13,IVORY,3.6)
    rect('Cradle',(0,30,27),(96,33,18),10,IVORY,4)
    tilt=.112
    rect('Dial surround',(0,-14,25),(73,63,9),7,BONE,2,tilt)
    rect('Dial bezel',(0,-14,29.2),(64,56,2),5,JET,.9,tilt)
    for j in range(4):
        y=-31+11.5*j
        for i in range(3):
            x=(i-1)*14
            z=31.1+(y+14)*tilt
            rect('Key '+str(i+3*j),(x,y,z),(12,9.6,4.5),1.95,IVORY if j else GOLD,1,tilt)
            label(('*0#','789','456','123')[j][i],(x,y,z+2.37),7.6,JET,tilt)
    for side in (-1,1):
        for j in range(5):
            rect('Earpiece vents',(side*42,-28+j*5,24.95),(2.4,3.3,.7),.9,JET)
        for y in (13,35):
            rect('Switch hook',(side*23,y,37.9),(6,8,14),2.7,IVORY)
        rect('Plunger',(side*23,24,37.4),(8,11,5),3,BLACK)
    rect('Index frame',(0,-43,27.25),(53,7.1,1.6),1.7,GOLD)
    rect('Index card',(0,-43,28.11),(50,5.7,.51),1,PAPER)
    label('CROFT    01483   555 018',(0,-43,28.55),3.56,BLACK)
    lathe('Message lens',(37,3,25),[(0,2.5),(1.5,2.4),(2.2,1.3)],(.59,.06,.024,.17))
    for j in range(7):
        rect('Ringer slot',(-21+7*j,48,9),(4.8,1.3,3),1,JET)
    start('Receiver')
    # Sculpt a narrow arched handle with flared ends and separate, ribbed caps.
    rings=[]
    for i in range(41):
        u=i/20-1
        r=6.3+6.3*abs(u)**3
        k=7.55+6.5*abs(u)**3
        rings.append([(u*44,k*cos(a),11.5-6*u*u+r*sin(a)) for a in [pi*j/10 for j in range(20)]])
    loft('Arched grip',rings,IVORY)
    for side in (-1,1):
        axis=(side*.21,0,1)
        p=(side*43,0,0)
        lathe('Flared cup',p,[(-7,12),(-6,15),(0,15.6),(6,15.4),(10,14),(14,10),(16,5),(16.3,1)],IVORY,32,axis)
        lathe('Thread seam',p,[(-7.5,15),(-6.9,15.2),(-6.5,15)],JET,32,axis)
        lathe('Cap',p,[(-12,12),(-11.6,15),(-10,16),(-7.5,16),(-7,15)],BONE,32,axis)
        for h in (-10.3,-9.2,-8.1):
            lathe('Fine rib',p,[(h,16),(h+.52,16.18)],IVORY,32,axis)
        for j in range(13):
            rad=8 if j else 0
            a=j*pi/6
            lathe('Perforation',(side*43-2.5*side+rad*cos(a),rad*sin(a),-12.05-side*1.69*cos(a) if j else -12.05),
                  [(-.35,1),(.1,1)],JET,8,axis)
    start('Flex')
    # Unit-length coil. The live path is deformed along the flex in the vertex shader.
    tube('Coiled cord',[(3.6*cos(t),3.6*sin(t),i*.36) for i in range(321) for t in (i*2*pi/10,)],1.28,(.225,.151,.082,.59),6)
    start('Fountain pen')
    lathe('Lacquer barrel',(0,0,0),[(11,1.5),(13,2.5),(39,3.2),(63,3.15),(67,1.85),(68,.3)],JET,16)
    for z in (13,43,46,63):lathe('Gold band',(0,0,z),[(0,3.19),(1,3.21)],GOLD,16)
    lathe('Nib',(0,0,0),[(0,.1),(8,2.3),(12,1.65)],GOLD,12)
    tube('Clip',[(0,3,61),(0,4.4,60),(0,4.1,48)],.7,GOLD)
    start('Correspondence')
    rect('Envelope',(0,0,0),(109,67,1.3),1.15,PAPER)
    for s in (-1,1):
        tube('Fold',[(s*53,32,.82),(s*3,-8,.82),(0,-9,.82)],.38,(.53,.43,.29,.75))
    rect('Seal',(0,-8,1.3),(12.5,13,1.8),6.2,WINE)
    label('C',(0,-8,2.41),8,GOLD)
    start('Lamp')
    lathe('Foot',(0,0,0),[(0,60),(4,63),(10,59),(13,46),(23,39),(27,24),(35,19),(39,12),(42,9),(175,7)],GOLD,40)
    for h in (15,38,150,159):lathe('Reeded brass',(0,0,h),[(0,13),(3,14),(6,11)],GOLD)
    tube('Harp',[(-82,0,203),(-81,0,189),(-68,0,166),(-26,0,151),(0,0,150),(26,0,151),(68,0,166),(81,0,189),(82,0,203)],4.1,GOLD)
    rect('Emerald glass',(0,0,217),(164,82,59),32,(.026,.256,.138,.16),27)
    rect('Brass trim',(0,0,198),(161,79,6),21,GOLD)
    rect('Milk glass',(0,0,194),(151,68,10),19,(.986,.86,.51,.39))
    for h in range(13):
        lathe('Pull chain',(52,-18,125+h*5),[(0,1),(1,2.3),(3,2.3),(4,1)],GOLD,8)
    start('Chesterfield')
    rect('Frame',(0,0,115),(926,345,124),32,SEAM)
    for side in (-1,1):
        for depth in (-123,123):
            lathe('Turned bun foot',(side*399,depth,0),[(0,23),(7,25),(15,20),(37,32),(52,33),(61,24),(67,25)],OAK)
        rect('Leather cushion',(side*207,0,186),(408,345,80),48,WINE,33)
        for h in (168,205):
            rect('Piping',(side*207,0,h),(410,347,5),40,SEAM)
        rect('Arm',(side*439,0,207),(111,347,270),41,WINE)
        lathe('Rolled arm',(side*441,0,356),[(-203,37),(-202,53),(-193,68),(-181,72),(145,72),(171,64),(187,42)],WINE,32,(0,1,0))
        lathe('End panel',(side*441,-202,356),[(-3,43),(0,51),(4,52)],SEAM,28,(0,-1,0))
        for i in range(15):
            a=2*pi*i/15
            lathe('Upholstery nail',(side*441+43*cos(a),-207,356+43*sin(a)),[(0,4),(2,4.5),(4,2.2)],GOLD,8,(0,-1,0))
    rect('Back',(0,200,330),(958,112,365),37,SEAM)
    lathe('Back roll',(0,202,502),[(-480,31),(-461,54),(-429,61),(429,61),(461,54),(480,31)],WINE,32,(1,0,0))
    v=[];f=[]
    for j in range(25):
        for i in range(81):
            x,z=i*10-400,222+j*11
            a=pi*(x/100+(z-222)/95)
            b=pi*(x/100-(z-222)/95)
            tuft=abs(sin(a)*sin(b))**.55
            v.append((x,131-31*tuft,z))
            k=len(v)-1
            if i and j:f.append((k-82,k-81,k,k-1))
    mesh('Diamond quilting',v,f,WINE)
    for j in range(1,6):
        for i in range(7):
            lathe('Leather button',(i*100-337+(50 if j%2 else 0),124,222+47.5*j),
                  [(-4,8),(1,9),(4,7)],SEAM,10,(0,-1,0))
    start('Blotter')
    rect('Leather writing pad',(0,0,0),(279,184,4),8,(.05,.147,.117,.56))
    rect('Double rule',(0,0,2),(270,176,1),7,GOLD)
    rect('Inlaid leather',(0,0,2.6),(267,173,1),7,(.053,.163,.126,.53))
    for s in (-1,1):
        rect('Binding',(128*s,0,5),(25,182,6),4,OAK)
    # Desk origin is the top of the writing surface.
    start('Carlton desk')
    edge=(.169,.075,.029,.37)
    walnut=(.23,.089,.035,.44)
    rect('Writing table',(0,0,-17),(700,349,34),17,walnut,6)
    rect('Lip',(0,0,-21),(704,352,10),16,edge,4)
    rect('Crossband',(0,0,-14),(702,351,2),16,GOLD,.55)
    rect('Burr walnut top',(0,0,-.24),(681,330,3),15,OAK)
    for w,h in ((328,148),(324,144)):
        for side in (-1,1):
            tube('Inlay',[(side*w,-h,1.3),(side*w,h,1.3)],.67,GOLD)
            tube('Inlay',[(-w,side*h,1.3),(w,side*h,1.3)],.67,GOLD)
    rect('Carcase',(0,0,-78),(643,302,101),14,edge,4)
    for x in (-292,292):
        for y in (-123,123):
            stem=(x,y,-412)
            lathe('Turned foot',stem,[(0,14),(6,19),(9,17),(18,11),(28,16),(36,13),
                                     (178,22),(185,26),(194,25),(200,20),(219,27),
                                     (232,30),(244,27),(252,24),(258,29),(273,24),(310,23)],walnut,28)
            for h,w in ((8,19),(187,27),(258,30)):
                lathe('Ferrule',stem,[(h-1,w-1),(h,w),(h+4,w),(h+5,w-1)],GOLD,20)
    for x in (-155,155):
        rect('Drawer front',(x,-152,-79),(300,13,77),6,OAK,2)
        rect('Panel moulding',(x,-160,-79),(279,5,57),2,walnut)
        rect('Panel',(x,-163,-79),(267,3,49),1.2,OAK)
        for j in (-1,1):
            lathe('Pull rose',(x+j*22,-165,-79),[(0,11),(3,12),(6,7),(13,6)],GOLD,18,(0,-1,0))
        tube('Swan neck handle',[(x+22*cos(a),-177-7*sin(a),-79-14*sin(a)) for a in [i*pi/18 for i in range(19)]],2.7,GOLD,10)
    start('Portable computer')
    graphite=(.054,.047,.042,.43)
    keycap=(.115,.101,.093,.54)
    rect('Chassis',(0,0,0),(238,188,26),10,graphite,4)
    rect('Bottom seam',(0,0,-3),(239,189,1.8),9,INK)
    rect('Palm rest',(0,-60,13),(227,56,3),5,graphite)
    rect('Touch pad',(0,-60,14),(63,37,2),3,INK)
    rect('Touch pad surface',(0,-58,15),(60,30,2),3,keycap)
    for x in (-14,14):rect('Mouse button',(x,-79,15),(26,6,3),1.5,JET)
    rect('Keyboard recess',(0,15,13),(212,97,2),4,INK)
    for row in range(6):
        for col in range(14):
            space=row==0 and 4<=col<=9
            if space and col!=4:continue
            x=0 if space else (col-6.5)*14.7
            y=-23+row*15
            rect('Scissor key',(x,y,16),(85 if space else 13.7,13.9,5),1.8,keycap if row else JET)
            if not space:
                rect('Legend',(x-2.5,y+2,18.67),(3,.9,.5),.35,BONE)
    for x in (-85,85):
        lathe('Hinge',(x,82,16),[(-23,12),(-21,14),(21,14),(23,12)],BLACK,24,(1,0,0))
    rect('LCD lid',(0,84,104),(243,23,177),10,graphite,4)
    rect('Screen surround',(0,73,101),(213,5,148),2,INK)
    label('C O M P A S S',(0,71.5,182),6.5,BONE,pi/2)
    for x in (-104,104):
        rect('Buffer',(x,72,181),(8,3,5),1.4,BLACK)
        for k in range(7):
            rect('Air vent',(x*1.14,-46+k*9,4),(1.5,5,8),.5,INK)
    for i in range(3):
        rect('Indicator',(-91+i*8,-77,15),(5,3,2),1,(.06,.83,.34,.26) if i==0 else JET)
    # A family telephone in the style of a British 300-series desk set.
    # Separate the moulding, rotating finger wheel and fixed stop. Dimension
    # the handset from the actor's ear to mouth rather than the lens.
    start('Manor exchange')
    bak=(.026,.022,.021,.22)
    rim=(.047,.037,.031,.29)
    steel=(.48,.418,.33,.19)
    card=(.73,.635,.454,.63)
    rect('Rubber sole',(0,0,2),(96,108,4),14,INK)
    rect('Plinth',(0,0,7),(101,112,11),16,bak,4)
    rect('Rebate',(0,0,12),(97,108,3),15,rim)
    rings=[]
    for w,d,c,z,h in [(48,53,0,12,0),(48.7,53.8,0,14,0),(47,53,0,18,0),
                         (45,51,0,27,7),(43,49,0,41,17),(42,48,0,43,18),
                         (40,46,0,44,17),(38,44,0,44.2,16)]:
        ring=[]
        for j,(u,v) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            for seg in range(8):
                a=(j+seg/7)*pi/2
                x=u*(w-10)+10*cos(a)
                y=v*(d-10)+10*sin(a)
                ring.append((x,c+y,z+h*y/d))
        rings.append(ring)
    loft('Moulded Bakelite body',rings,bak)
    rect('Directory drawer',(0,-54,12),(67,4,11),1.8,rim)
    rect('Thumb pull',(0,-57,11),(17,5,5),2,steel)
    rect('Raised bridge',(0,32,57),(59,29,17),9,bak)
    for side in (-1,1):
        for y in (18,45):
            lathe('Fork',(side*23,y,51),[(0,8),(6,8),(14,6.6),(28,5),(30,4),(31,2)],bak,20)
        lathe('Switch',(side*22,31,62),[(0,5),(7,5),(9,4)],steel,20)
        for j in range(5):rect('Bell grille',(side*47.5,10+j*5,19),(1,2.3,8),.45,INK)
    tilt=.36
    R=Matrix.Rotation(tilt,3,'X')
    axis=R@Vector((0,0,1))
    def dial(x,y,z):
        return Vector((0,-13,39.6))+R@Vector((x,y,z))
    def circle(name,x,y,z,profile,col,n=64):
        lathe(name,dial(x,y,z),profile,col,n,axis)
    circle('Dial cup',0,0,0,[(-3,33),(0,34),(1.5,34),(3,32.4),(3.3,31.6)],rim,80)
    circle('Retainer',0,0,3.4,[(0,31.6),(.6,32.4),(1.35,31.6)],steel,80)
    circle('Number plate',0,0,4.8,[(0,31.4),(.7,31.4)],card,80)
    circle('Wheel',0,0,5.6,[(0,25.3),(1,26),(2.4,25.6),(2.9,24.9)],bak,80)
    for i,strike in enumerate('1234567890'):
        a=(.19+i*.51)
        x,y=19.4*cos(a),19.4*sin(a)
        circle('Bevel',x,y,8.54,[(0,5.29),(.41,4.86)],steel,20)
        circle('Finger hole',x,y,9,[(0,4.8),(.09,4.75)],INK,24)
        circle('Recess',x,y-.52,9.12,[(0,3.82),(.05,3.85)],card,24)
        label(strike,dial(28.47*cos(a),28.47*sin(a),5.58),5.1,INK,tilt)
    circle('Card holder',0,0,8.7,[(0,13.6),(.7,13.4),(1.41,12.4)],steel)
    circle('Sight glass seal',0,0,10.11,[(0,12.3),(.18,12.2)],INK)
    circle('Subscriber disc',0,0,10.34,[(0,11.36),(.1,11.36)],card)
    label('CROFT',dial(0,4,10.58),3.87,INK,tilt)
    label('MANOR',dial(0,0,10.58),3.37,INK,tilt)
    label('4721',dial(0,-4.51,10.58),4.32,INK,tilt)
    tube('Dial return stop',[dial(31,-13,3),dial(29,-12,10),dial(21,-9,11),dial(15,-6,11)],1.18,steel,12)
    start('Manor handset')
    rings=[]
    for j in range(61):
        u=j/30-1
        z=14.4-12.4*u*u
        width=7.7+6.5*u**4
        height=6.3+6.4*u**4
        rings.append([(45*u,width*cos(a),z+height*sin(a)) for a in [k*pi/12 for k in range(24)]])
    loft('Arched Bakelite handle',rings,bak)
    for s in (1,-1):
        vec=Vector((s*.26,0,1)).normalized()
        end=(s*44,0,0)
        lathe('Cap moulding',end,[(-7,15),(-4,17.9),(2,17),(7,16),(10,14),(14,8),(15,3),(15.3,.2)],bak,40,vec)
        lathe('Cap bezel',end,[(-12,15.5),(-11,18),(-9,18.5),(-6,18),(-5.3,16)],rim,40,vec)
        for z in (-10.6,-9.3,-7.9):
            lathe('Cap thread',end,[(z,18.24),(z+.42,18.46)],bak,40,vec)
        for j in range(19):
            radius=0 if j==0 else 5 if j<=6 else 10
            a=j*pi/(3 if j<=6 else 6)
            loc=Vector(end)-vec*12.2+Vector((vec.z,0,-vec.x))*(radius*cos(a))+Vector((0,radius*sin(a),0))
            lathe('Perforation',loc,[(-.13,1.25),(.41,1.24)],INK,10,vec)
    start('Braided flex')
    for s in (-1,1):
        tube('Cotton braid',[(s*.65*cos(i*.58),s*.65*sin(i*.58),i*.6) for i in range(193)],1.22,
             (.115,.071,.041,.75) if s<0 else (.043,.029,.022,.69),8)
    from inn_fittings import furnish
    start('Rust and Rain')
    furnish(mesh,rect,lathe,tube,label)
    bpy.context.view_layer.update()
    out=bytearray(struct.pack('<4sI',b'SET1',len(groups)))
    for idx,(name,obs) in enumerate(groups.items()):
        verts=bytearray()
        for ob,col in obs:
            m=ob.data
            m.calc_loop_triangles()
            normals=[tuple(x.vector) for x in m.corner_normals]
            for tri in m.loop_triangles:
                for vi,li in zip(tri.vertices,tri.loops):
                    verts.extend(struct.pack('<10f',*m.vertices[vi].co,*normals[li],*col))
            ob.location=(idx*1200,0,0)
        print(idx,name,len(verts)//120)
        out.extend(struct.pack('<I',len(verts)//40))
        out.extend(verts)
    (dest/'GYM.SET').write_bytes(out)
    print('Baked',len(out),'bytes')
    # A library of original geometry. Leave the interactive project untouched.
    studio=bpy.data.scenes.new('Rain props')
    studio.collection.children.link(collection)
    bpy.data.libraries.write(str(dest/'RainProps.blend'),{studio},fake_user=True,compress=True)
    bpy.data.scenes.remove(studio)
