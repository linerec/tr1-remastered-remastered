"""Three small original traffic models and ambient routes for the optional Home expansion."""
import math,sys,struct,subprocess,tempfile
from pathlib import Path
import numpy as np
from objimport import AnimSet,read_pdp,write_pdp,nearest_index
import motorbike as mb
from people import WALK_ANIMS
import classic,pack

S=1024
FLEET={137:('WBCAB',.88),138:('WBBUS',.965),139:('WBSALOON',.84)}
ATLAS=1490
GLYPHS={'A':'0e11111f111111','B':'1e11111e11111e','C':'0f10101010100f',
        'E':'1f10101e10101f','G':'0e11101711110e','H':'1111111f111111','I':'0e04040404040e',
        'K':'11121418141211','M':'111b1515111111','O':'0e11111111110e','R':'1e11111e141211',
        'S':'0f10100e01011e','T':'1f040404040404','U':'1111111111110e','W':'11111115151b11',
        'X':'11110a040a1111','1':'040c040404040e',' ':'00000000000000'}
SIGNS=[(0,245,3,5,'WESTBOROUGH'),(250,429,0,5,'11 MARKET'),(434,511,7,0,'TAXI')]
COLORS=[(22,25,31),(194,24,32),(25,77,64),(37,59,76),(106,145,162),(237,219,170),
        (209,216,214),(247,162,21),(243,48,39),(255,241,198),(39,38,36),(82,96,104),
        (94,19,29),(12,34,29),(47,52,61),(229,183,90)]
def palette(out):
    # Encode a 4 x 4 material lookup as a DDS using the same tool as build_home.
    with tempfile.TemporaryDirectory() as temp:
        tga=Path(temp)/'1490.tga'
        buf=bytearray(struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,512,512,24,32))
        for i in range(4):
            buf+=b''.join(bytes(reversed(c))*128 for c in COLORS[4*i:4*i+4])*128
        # Lettering occupies the strip above the paint samples. All game UVs are bytes.
        for a,b,bg,fg,text in SIGNS:
            for y in range(44):
                for x in range(a,b+1):
                    i=(x-a)*(len(text)*6+2)//(b+1-a)-1
                    j=y*11//44-2
                    ink=0<=i<len(text)*6 and i%6<5 and 0<=j<7 and (bytes.fromhex(GLYPHS[text[i//6]])[j] & (16>>(i%6)))
                    at=18+3*(512*y+x)
                    buf[at:at+3]=bytes(reversed(COLORS[fg if ink else bg]))
        tga.write_bytes(buf)
        exe=Path.home()/'tools/texconv/texconv.exe'
        subprocess.run([str(exe),'-nologo','-y','-f','BC7_UNORM','-m','6','-o',str(out),str(tga)],check=True,stdout=subprocess.PIPE)
    assert (out/'1490.DDS').is_file()

def model(oid, cabin=None):
    bus=oid==138
    cab=oid==137
    w,l=(477,1360) if bus else (373,916) if cab else (360,867)
    paint=1 if bus else 0 if cab else 2
    accent=12 if bus else 14 if cab else 13
    parts=[]
    def add(col,p):
        parts.append((np.rint(p[0]).astype(int),np.array(p[1]),col))
    def box(col,x,y,z,dx,dy,dz):
        V=np.array([[x+i*dx,-y+j*dy,z+k*dz] for k in (-1,1) for j in (-1,1) for i in (-1,1)])
        quads=np.array([(0,2,3,1),(4,5,7,6),(0,4,6,2),(1,3,7,5),(0,1,5,4),(2,6,7,3)])
        add(col,(V,quads[:,[0,1,2,0,2,3]].reshape(-1,3)))
    # y arguments are heights; model space has +Z forward.
    box(10,0,148,0,w-52,49,l-46)
    if cabin is None:
        box(paint,0,291,0,w,151,l)
        box(accent,0,173,0,w+4,25,l+3)
    else:
        cabin(box,w,l,paint,accent)
    for sign in (-1,1):
        box(6,0,183,sign*(l+9),w-6,21,16)
        for side in (-1,1):
            box(9 if sign>0 else 8,side*(w-75),301,sign*(l+5),43,33,12)
            box(7,side*(w-75),354,sign*(l+4),32,10,8)
        box(15 if sign<0 else 5,0,133,sign*(l+12),92,19,8)
    box(11,0,300,l+5,120,74,8)
    for x in (-88,-44,0,44,88):box(6,x,300,l+15,5,70,3)
    for z in (-l*.64,l*.64):
        for side in (-1,1):
            tyre,discs=classic.wheel(z,156 if bus else 136,50,91 if bus else 76)
            for p,col in ((tyre,10),(discs[0],11),(discs[1],6)):
                add(col,(np.asarray(p[0])+[side*(w-19),0,0],p[1]))
    if cabin is not None:
        return parts
    if bus:
        # Enclosed double-decker, cream waist band, front route board and paired decks.
        box(paint,0,1024,0,w-8,601,l-6)
        for y in (668,1334):
            box(3,0,y,0,w-2,172,l-1)
            for x in (-w+2,w-2):
                for k in range(6):
                    box(4,x,y+18,-1080+432*k,5,128,191)
                for k in (0,3,6):
                    box(paint,x,y,-1296+432*k,8,176,13)
            for sign in [-1,1]:
                box(1,0,y,sign*l,14,175,7)
                for side in (-1,1):
                    box(4,side*220,y+20,sign*l,185,133,4)
        box(5,0,907,0,w+2,29,l+1)
        box(5,0,1605,0,w-3,22,l-6)
        box(1,0,1644,0,w-19,23,l-22)
        box(0,0,1018,l,316,68,16)
        for x in (-222,-150):
            box(9,x,1018,l+17,12,44,2)
        for y in (1005,1034):
            box(5,80,y,l+17,122,6,2)
        for x in (-w,w):
            box(5,x,1021,0,4,56,717)
            box(12,x,1021,0,8,23,610)
    else:
        roof=758 if cab else 626
        back,front=(-695,432) if cab else (-550,424)
        add(3,classic.loft([(0,434,back-82,w-12,36),(0,(roof+400)/2,back+55,w-35,(roof-400)/2),
                            (0,(roof+400)/2,front-64,w-35,(roof-400)/2),(0,432,front+155,w-16,29)],8))
        box(paint,0,roof-14,(back+front)/2,w-48,19,(front-back)/2-38)
        for side in (-1,1):
            x=side*(w-40)
            for a,b in [(back+90,-123),(-47,front-78)]:
                box(4,x,(roof+445)/2,(a+b)/2,5,(roof-490)/2,(b-a)/2)
            box(paint,x,(roof+430)/2,-81,9,(roof-430)/2,19)
            box(6,side*w,421,-60,6,8,637)
            box(accent,side*(w+6),498,335,37,24,30)
            for z in (-423,98):box(6,side*w,372,z,5,8,42)
        if cab:
            box(0,0,roof+32,210,111,33,47)
            box(7,0,roof+34,213,103,29,50)
            box(6,0,450,665,8,5,212)
        else:
            box(5,0,roof+11,-57,w-58,13,410)
    return parts

def meshes(oid,path,pal,sign,cabin=None):
    vertices,normals,triangles,colors=[],[],[],[]
    base=0
    for W,F,c in model(oid,cabin):
        f=np.cross(W[F[:,1]]-W[F[:,0]],W[F[:,2]]-W[F[:,0]]).astype(float)
        keep=np.linalg.norm(f,axis=1)>0
        F,f=F[keep],f[keep]
        n=np.zeros_like(W,dtype=float)
        for j in range(3):np.add.at(n,F[:,j],f)
        n/=np.maximum(np.linalg.norm(n,axis=1,keepdims=True),1e-6)
        vertices.append(W)
        normals.append(n)
        triangles.append(F+base)
        colors.extend([c]*len(F))
        base+=len(W)
    V,F,N,C=map(np.concatenate,[vertices,triangles,normals,[np.array(colors)]])
    faces,paint=V[F],C
    if cabin is not None:
        from coachwork import body
        faces,paint=body(oid)
    uv=np.column_stack([(paint%4+.5)/4,(paint//4+.5)/4])
    # Flat shading and one rigid bone. Counter-clockwise triangles go to the TRM packer.
    tris=[faces]
    tt=[uv[:,None,:].repeat(3,axis=1)]
    def plate(c,axis,w,h,id):
        u,v=SIGNS[id][:2]
        c=np.array(c)
        a=np.array(axis)*w
        b=np.array([0,h,0])
        q=np.array([c-a-b,c+a-b,c+a+b,c-a+b])
        uv=np.array([[u+4,3],[v-4,3],[v-4,40],[u+4,40]])/512
        order=np.array([[0,2,1],[0,3,2]])
        tris.append(q[order])
        tt.append(uv[order])
    if oid==138:
        for side in (-1,1):
            plate((side*489,-1021,0),(0,0,side),620,54,0)
            plate((0,-1018,side*1381),(-side,0,0),294,62,1)
    if oid==137:
        plate((0,-792,266),(-1,0,0),100,28,2)
    bones=[np.zeros(sum(map(len,tris)),dtype=np.uint8)]
    if cabin is not None:
        for joint,panel in enumerate(cabin.panels,1):
            for points,faces,c in panel:
                # The cream and navy remastered bus keeps the original
                # cabin pivots, Classic door geometry and animation indices.
                if oid==138 and c==1:
                    c=3
                tris.append(points[faces])
                tt.append(np.tile([[(c%4+.5)/4,(c//4+.5)/4]],(len(faces),3,1)))
                bones.append(np.full(len(faces),joint,dtype=np.uint8))
    Q=np.concatenate(tris)
    normal=np.cross(Q[:,1]-Q[:,0],Q[:,2]-Q[:,0]).astype(float)
    normal/=np.linalg.norm(normal,axis=1,keepdims=True)
    Dct=dict(V=Q.reshape(-1,3),F=np.arange(len(Q)*3).reshape(-1,3),
             N=normal[:,None,:].repeat(3,axis=1),bone=np.concatenate(bones),
             mat=np.full(len(Q),'matte'),uv=np.concatenate(tt))
    pack.write(path,Dct,np.ones((len(Q),3)),(ATLAS,))
    # The bike exporter emits additional empty reflective passes. Keep only the matte pass.
    buf=path.read_bytes()
    groups=struct.unpack_from('<I',buf,4)[0]
    for k in range(1,groups):
        assert not any(struct.unpack_from('<6I',buf,28+k*44)[1::2])
    path.write_bytes(buf[:4]+struct.pack('<I',1)+buf[8:52]+buf[8+44*groups:])
    return classic_mesh(V,F,N,C,pal,sign,oid),np.column_stack((Q.min((0,1)),Q.max((0,1)))).ravel().tolist()

def classic_mesh(V,F,N,C,pal,sign,oid):
    idx=nearest_index(pal,np.array(COLORS))
    cen=(V.min(0)+V.max(0))//2
    rad=math.ceil(np.linalg.norm(V-cen,axis=1).max())
    print('vehicle',oid,'vertices',len(V),'triangles',len(F))
    assert len(V)<1024 and len(F)<2048
    classic_faces=F if sign>0 else F[:,::-1]
    out=struct.pack('<6h',*cen,rad,0,len(V))+V.astype('<i2').tobytes()
    out+=struct.pack('<h',len(V))+np.rint(N*16384).astype('<i2').tobytes()
    out+=struct.pack('<4h',0,0,0,len(F))+np.column_stack([classic_faces,idx[C]]).astype('<u2').tobytes()
    return out

def vehicles(L,src,out):
    M=(src/'GYM.MAP').read_bytes()
    P=read_pdp(src/'GYM.PDP')
    pal=np.minimum(255,np.frombuffer(L.palette,'u1').reshape(256,3).astype(int)*4)
    palette(out/'TEX')
    sign=mb.winding(L)
    md=bytearray(L.meshdata[1])
    ptr=list(struct.unpack('<%dI'%L.meshptrs[0],L.meshptrs[1]))
    for oid,(name,_) in FLEET.items():
        mesh,bounds=meshes(oid,out/'ITEM'/(name+'.TRM'),pal,sign)
        md+=b'\0'*(-len(md)%4)
        ptr.append(len(md))
        md+=mesh
        frame=struct.pack('<10hI',*bounds,0,0,0,1,0)
        for dest in (L,P):
            anim=AnimSet(dest)
            assert all(m[0]!=oid for m in anim.movs)
            anim.frames+=b'\0'*(-len(anim.frames)%4)
            at,an=len(anim.frames),len(anim.anims)
            anim.frames+=frame*2
            anim.anims.append([at,1,0,1,0,0,0,0,an,0,0,0,0,0])
            anim.movs.append([oid,1,len(ptr)-1,len(anim.trees),at,an])
            anim.movs.sort(key=lambda row:row[0])
            anim.store(dest)
        M=M.rstrip(b'\r\n')+f'\r\nKEY_HOLE{oid-136}={name}\r\n'.encode('ascii')
    L.meshdata=len(md)//2,bytes(md)
    L.meshptrs=len(ptr),struct.pack('<%dI'%len(ptr),*ptr)
    (out/'DATA'/'GYM.MAP').write_bytes(M)
    (out/'DATA'/'GYM.PDP').write_bytes(write_pdp(P))

def loop(x,z,r,s):
    # A left-hand circuit with rounded corners; the opposing lane is in the neighbouring block.
    a,b,c,d=x+1.0625,z+1.0625,r-1.0625,s-1.0625
    path=[]
    for i,(cx,cz) in enumerate([(c-1.9,b+1.9),(c-1.9,d-1.9),(a+1.9,d-1.9),(a+1.9,b+1.9)]):
        path.append([(a+c)/2,c,a+(c-a)/2,a][i:i+1]+[[b,(b+d)/2,d,(b+d)/2][i]])
        for k in range(6):
            t=(i-1+k/5)*math.pi/2
            path.append([cx+1.9*math.cos(t),cz+1.9*math.sin(t)])
    return [(round(u*32)/32,round(v*32)/32) for u,v in path]

def populate(L,A,H,out):
    ids={p:ri for ri,(a,b,c,d) in A.items() for p in ((i,j) for i in range(a,c) for j in range(b,d))}
    actors=[]
    lines=['; Ambient street traffic for Westborough. Level zero only.','[quest]','level = 0']
    def add(oid,path,looping,speed,wait,rad,name):
        i=len(actors)
        x,z=path[0]
        angle=round(math.degrees(math.atan2(path[1][0]-x,path[1][1]-z)))
        yaw=round(angle*65536/360)
        ri=ids[int(x),int(z)]
        L.items.append([oid,ri,round(x*S),2560,round(z*S),(yaw+32768)%65536-32768,-1,0])
        if oid in FLEET:walk,idle=0,0
        else:
            _,walk,_,idle,speed=WALK_ANIMS[oid]
        key=f'wb_{name}_{i:03d}'
        lines.extend(['',f'[npc {key}]',f'object = {oid}',f'name = {name}',
                      f'near = {x} {z}',f'angle = {angle}','look = 0','reach = 0',f'solid = {rad}',
                      f'idle = {idle}',f'walk = {walk}',f'walk_speed = {speed}',
                      'route_mode = '+('loop' if looping else 'back')])
        for j,(a,b) in enumerate(path):
            lines.append(f'route = {a} {b} {wait if j==0 or not looping else 0}')
        actors.append(dict(id=key,oid=oid,item=len(L.items)-1,room=ri,path=path,loop=looping,radius=rad,speed=speed))
    # Each circuit has its own lanes. The vehicle speeds on one circuit match.
    routes=[]
    # no circuits in the river row; north of it they stop at the esplanade (x 166)
    for j,widths in enumerate([(1,1,2),(2,2),(),(2,2,2,1),(1,2,2,2),(2,1,2,1,1),(1,1,2,1,2)]):
        x=12
        z=80+24*j
        for n in widths:
            routes.append(loop(x,z,x+22*n,z+24))
            x+=22*n
    for i,p in enumerate(routes):
        for j in range(2):
            r=j*14+(7 if i%3==1 else 0)
            oid=(138,137,139,137,139,138)[(2*i+j)%6]
            add(oid,p[r:]+p[:r],True,(92,114,101,124)[i%4],0,FLEET[oid][1],FLEET[oid][0][2:].lower())
    # Place many more walkers near the gate, squares and shops than on the outer streets; on the river walks
    # and the promenade too. Always 109 of them (src/street_traffic.h).
    import riverside as rv
    walkers=[]
    extra=[]
    for i,(x,z,r,s) in A.items():
        if i==119:continue
        clock=(x+11,z+12) in rv.CLOCKS
        if x>=188:
            continue
        if z==128:
            if x==166:
                walkers+=[(i,0,[(166.6,128.75),(170.4,128.75)],False),(i,1,[(170.4,151.25),(166.6,151.25)],False)]
            else:
                walkers+=[(i,0,[(x+3,128.75),(x+19,128.75)],False),(i,1,[(x+19,151.25),(x+3,151.25)],False)]
                extra+=[(i,2,[(x+17,129.4),(x+5,129.4)],False),(i,3,[(x+5,150.6),(x+17,150.6)],False)]
            continue
        if x==166:
            walkers+=[(i,0,[(168.6,z+2),(168.6,z+22)],False),(i,1,[(170.3,z+22),(170.3,z+2)],False)]
            extra+=[(i,2,[(169.45,z+6),(169.45,z+18)],False)]
            continue
        if clock:
            paths=[[(4,7),(4,18)],[(18,5),(18,18)],[(6,3.5),(16,3.5)],[(16,20.5),(6,20.5)],
                   [(5,6),(17,6)],[(17,18),(5,18)]]
        else:
            paths=[[(9.5,3.75),(9.5,20.25)],[(13.5,20.25),(13.5,3.75)]]
            if i>=136 and i%2==0: paths=paths[:1]
            if i in (120,121,124,126):
                paths+=[[(3.5,14.5),(8.25,14.5)],[(18.25,9.5),(14.5,9.5)]]
        for j,local in enumerate(paths):
            walkers.append((i,j,[(x+u,z+v) for u,v in local],clock))
    walkers+=extra[:109-len(walkers)]
    assert len(walkers)==109,len(walkers)
    for i,j,path,clock in walkers:
        if (i+j)%3==1:path.reverse()
        # Start walkers at different positions rather than at every corner simultaneously.
        a,b=path
        if (i+j)%2 and not clock:
            path[0]=(a[0]+(b[0]-a[0])*.25,a[1]+(b[1]-a[1])*.25)
        oid=(7,25,148)[(i+j)%3]
        add(oid,path,False,0,1+(i+j)%4,.245,'pedestrian')
    assert len(L.items)<=240,len(L.items)
    (out/'trr_quests'/'westborough.quest').write_text('\n'.join(lines)+'\n',encoding='ascii')
    return actors

def check_routes(L,actors):
    count=0
    for actor in actors:
        steps=actor['path']
        r=round(actor['radius']*S)
        oid=actor['oid']
        ri=actor['room']
        assert L.items[actor['item']][:2]==[oid,ri]
        def check(i,x,z):
            room=L.rooms[i]
            a=x//S-room.x//S
            b=z//S-room.z//S
            assert 0<=a<room.nx and 0<=b<room.nz,(actor['id'],i,x/S,z/S)
            s=room.sectors[a*room.nz+b]
            if s[0] and L.floordata[s[0]]&31==1:
                to=L.floordata[s[0]+1]
                assert any(p['room']==to for p in room.portals)
                return check(to,x,z)
            assert s[3]==10 and s[5]<=6,(actor['id'],i,x/S,z/S,s)
            return i
        for a,b in zip(steps,steps[1:]+steps[:1] if actor['loop'] else steps[1:]):
            m=math.ceil(16*math.dist(a,b))
            for t in range(m+1):
                x=round(S*(a[0]+t*(b[0]-a[0])/m))
                z=round(S*(a[1]+t*(b[1]-a[1])/m))
                ri=check(ri,x,z)
                for dx,dz in [(r,0),(-r,0),(0,r),(0,-r),(r,r),(-r,r),(r,-r),(-r,-r)]:
                    check(ri,x+dx,z+dz)
                count+=1
    return count
