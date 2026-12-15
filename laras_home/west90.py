"""Original Westborough 90 utility wagon. Units are .45 TR units/mm, Y down in the file.
Pivots are for a 2360 mm wheelbase and a right-hand driver's door.
Build as an overlay to the current unmodified Westborough files; never target the live game."""
from pathlib import Path
import sys,math,subprocess,tempfile,struct,json,hashlib
import numpy as np
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import motorbike, npcanim, trlev,trg
from objimport import AnimSet,read_pdp,write_pdp,nearest_index
import pack,ride
import borough_traffic as traffic
from interior import VDT
from country import SUN

ID,PICTURE=140,1491
PIV=np.array([(0,0,0),(-333,-174,531),(333,-174,531),(-333,-174,-531),(333,-174,-531),(364,-413,268)])
# Painted panels, ivory roof, powder coat, alloy, rubber, glass, lamp lenses and trim
SWATCH=[
(31,74,59),(49,101,78),(20,49,44),(222,216,186),(30,33,36),(130,146,146),(200,208,209),(23,25,29),
(46,50,54),(17,29,35),(100,130,143),(226,229,209),(251,173,63),(187,30,27),(117,77,48),(72,49,38),
(154,155,140),(89,95,93),(242,190,50),(111,34,31),(204,214,211),(72,91,99),(51,61,58),(15,21,21),
(58,75,58),(105,119,77),(109,82,50),(129,48,31),(84,37,25),(71,72,72),(170,163,123),(236,221,168)]
def unit(v):return v/np.linalg.norm(v)
def rot(axis,angle):
    x,y,z=unit(np.array(axis,dtype=float))
    N=np.array([[0,-z,y],[z,0,-x],[-y,x,0]])
    return np.eye(3)+N*math.sin(angle)+N@N*(1-math.cos(angle))
I=np.eye(3)
class Shapes:
    """+X is right, +height is up, +Z is the nose. Convert once on output."""
    def __init__(self,low=False):
        self.parts=[]
        self.low=low
    def add(self,b,m,V,F):
        V=np.array(V,float)*[1,-1,1]
        F=np.array(F,int)[:,::-1]
        self.parts.append((b,m,V,F))
    def box(self,b,m,c,size,R=I,bevel=0):
        x,y,z=np.array(size)/2
        h=min(bevel,x*.8,z*.8)
        poly=[(-x,-z),(-x,z),(x,z),(x,-z)] if not h or self.low else [
            (-x+h,-z),(-x,-z+h),(-x,z-h),(-x+h,z),(x-h,z),(x,z-h),(x,-z+h),(x-h,-z)]
        n=len(poly)
        V=np.array([(u,v,w) for v in (-y,y) for u,w in poly])@R.T+c
        F=[]
        for i in range(n):
            j=(i+1)%n
            F.extend([(i,j,j+n),(i,j+n,i+n)])
        for i in range(1,n-1):
            F.extend([(0,i+1,i),(n,n+i,n+i+1)])
        self.add(b,m,V,F)
    def cyl(self,b,m,c,a,r,d,n=16,r2=None):
        a=unit(np.asarray(a,float))
        u=unit(np.cross(a,[1,0,0] if abs(a[0])<.9 else [0,1,0]))
        v=np.cross(a,u)
        if self.low:n=min(n,7)
        Q=[u*math.cos(t)+v*math.sin(t) for t in np.arange(n)*math.tau/n]
        V=[c+a*k*d/2+p*(r if k<0 or r2 is None else r2) for k in (-1,1) for p in Q]
        F=[]
        for i in range(n):
            j=(i+1)%n
            F.extend([(i,j,j+n),(i,j+n,i+n)])
        for i in range(1,n-1):
            F.extend([(0,i+1,i),(n,n+i,n+i+1)])
        self.add(b,m,V,F)
    def bar(self,b,m,a,z,r,n=8):
        p,q=np.array(a,float),np.array(z,float)
        self.cyl(b,m,(p+q)/2,q-p,r,np.linalg.norm(q-p),n)
    def tyre(self,b,x,h,z,sign,spare=False):
        axis=np.array((0,0,-1) if spare else (sign,0,0))
        a=np.array((1,0,0) if spare else (0,0,1))
        y=np.array((0,1,0))
        c=np.array((x,h,z))
        def step(m,off,r,d,n=24):
            self.cyl(b,m,c+axis*off,axis,r,d,n)
        step(7,0,166,96,32)
        step(8,46,153,12,32)
        step(7,51,128,7,32)
        step(3,54,102,11)
        step(16,59,84,6)
        step(4,63,36,21)
        if self.low:return
        for k in range(32):
            t=k*math.tau/32
            direction=a*math.cos(t)+y*math.sin(t)
            tan=np.cross(direction,axis)
            R=np.stack([axis,tan,direction],1)
            self.box(b,8 if k%2 else 7,c+direction*166,(99,18,16),R)
        for k in range(5):
            t=k*math.tau/5
            d=a*math.cos(t)+y*math.sin(t)
            self.cyl(b,4,c+axis*64+d*69,axis,11,5,8)
            self.cyl(b,6,c+axis*69+d*44,axis,7,10,6)
        step(17,76,25,7,14)
    def car(self):
        box,cy,bar=self.box,self.cyl,self.bar
        # Lower ladder frame and axle housings. Leave open wheel arches.
        box(0,4,(0,175,0),(442,118,1470))
        for s in (-1,1):
            cy(0,8,(0,171,s*531),(1,0,0),39,660,10)
            box(0,4,(s*187,216,0),(53,70,1530))
        for k,(x,y,z) in enumerate(PIV[1:5],1):
            self.tyre(k,x,-y,z,int(np.sign(x)))
        box(0,0,(0,447,514),(735,173,487),bevel=18)
        box(0,0,(0,447,-491),(735,173,530),bevel=18)
        box(0,2,(0,239,0),(722,74,605))
        box(0,2,(0,255,-752),(736,139,79))
        box(0,0,(0,369,744),(744,233,63))
        box(0,1,(0,534,508),(472,74,483),bevel=19)
        box(0,2,(0,570,521),(375,9,395),bevel=11)
        box(0,1,(0,577,523),(362,11,380),bevel=14)
        box(0,4,(0,197,808),(805,72,79),bevel=16)
        box(0,4,(0,186,-794),(785,61,72),bevel=12)
        box(0,7,(0,406,781),(406,239,31))
        box(0,0,(0,537,783),(484,36,20))
        box(0,4,(0,259,830),(296,78,18))
        box(0,11,(0,258,843),(256,48,10))
        # Upright rear body. The side windows are open where the driver is visible.
        box(0,0,(0,438,-744),(733,224,51))
        box(0,9,(0,687,-749),(658,271,13))
        box(0,0,(0,563,-758),(700,32,28))
        box(0,2,(0,814,-747),(712,43,37))
        box(0,3,(0,851,-264),(764,55,1050),bevel=45)
        box(0,3,(0,886,-264),(711,42,995),bevel=48)
        box(0,5,(0,822,-265),(777,12,1058),bevel=42)
        box(0,2,(0,555,284),(708,73,71))
        box(0,4,(0,795,210),(698,52,45))
        box(0,4,(0,550,301),(672,13,27))
        box(0,4,(0,687,248),(14,251,17),rot((1,0,0),-.34))
        # Inside the cab: a right-hand steering column, dash, seats and gear lever.
        box(0,4,(0,472,239),(607,111,105),bevel=15)
        for s in (-1,1):
            box(0,15,(s*178,352,-15),(218,68,222),bevel=20)
            box(0,14,(s*178,471,-129),(212,262,52),rot((1,0,0),-.135),bevel=18)
            box(0,15,(s*178,649,-146),(125,94,51),bevel=14)
            # fixed rear quarter with sliding window and split seals
            box(0,0,(s*348,642,-461),(37,389,567),bevel=10)
            box(0,4,(s*369,693,-475),(10,215,427),bevel=4)
            box(0,9,(s*376,692,-475),(8,191,399))
            box(0,10,(s*382,777,-475),(4,14,391))
            box(0,4,(s*385,692,-467),(5,202,14))
            box(0,1,(s*359,677,-187),(35,294,39))
            box(0,0,(s*349,691,245),(36,290,35),rot((1,0,0),-.34))
            box(0,4,(s*374,204,-12),(53,36,660),bevel=10)
            box(0,1,(s*367,538,-472),(24,19,565))
            door=5 if s>0 else 0
            box(door,2,(s*359,384,42),(28,317,432))
            box(door,0,(s*376,380,42),(16,274,419),bevel=5)
            box(door,1,(s*377,537,42),(22,19,426))
            box(door,0,(s*359,676,-158),(24,279,22))
            box(door,4,(s*360,811,25),(26,21,381))
            box(door,4,(s*388,493,-100),(14,19,75))
            for f in (-1,1):
                box(door,5,(s*389,394+f*84,234),(13,35,34))
            box(0,4,(s*348,398,788),(159,243,13))
            cy(0,5,(s*295,422,803),(0,0,1),65,23,20)
            cy(0,11,(s*295,422,816),(0,0,1),52,11,20)
            cy(0,12,(s*347,314,808),(0,0,1),21,14,12)
            for k,col in enumerate((11,13,12)):
                cy(0,col,(s*328,309+k*61,-781),(0,0,1),23,28,12)
            for f in (-1,1):
                box(0,4,(s*354,373,f*531),(107,40,304),bevel=14)
                for a in (-1,1):
                    box(0,4,(s*351,293,f*531+a*188),(100,186,49),rot((1,0,0),-.51*a),bevel=13)
            box(0,0,(s*366,425,539),(30,91,396))
            box(0,4,(s*339,480,542),(82,14,209))
            bar(door,7,(s*359,578,237),(s*435,657,205),9)
            box(door,4,(s*437,663,205),(47,96,31),bevel=9)
            box(door,6,(s*437,663,188),(37,82,6))
        for y in range(323,517,28):box(0,17,(0,y,800),(376,9,12))
        self.tyre(0,47,492,-853,1,True)
        box(0,18,(-259,279,-801),(178,44,14))
        if self.low:return self
        bar(0,4,(175,465,245),(175,544,125),17,12)
        for i in range(24):
            t=i*math.tau/24;u=(i+1)*math.tau/24
            def grip(a):return (175+89*math.cos(a),544+80*math.sin(a),125+38*math.sin(a))
            bar(0,7,grip(t),grip(u),9,6)
            if i%8==0:bar(0,4,(175,544,125),grip(t),10)
        bar(0,7,(0,304,52),(0,462,31),9)
        cy(0,5,(0,470,31),(0,1,0),19,29)
        for x in (-137,164):
            bar(0,4,(x-92,561,312),(x,703,258),4)
            bar(0,4,(x-83,671,269),(x+92,734,246),5)
        for s in (-1,1):
            for z in range(-702,-185,68):
                cy(0,5,(s*370,517,z),(1,0,0),3.5,10,6)
            for z in range(466,633,20):
                box(0,8,(s*341,490,z),(71,6,7))
            for z in (-724,-624,-360,-244):
                box(0,6,(s*371,852,z),(9,38,24))
            box(0,4,(s*339,153,-735),(131,149,17))
            box(0,5,(s*260,172,845),(35,35,15))
            for z in (-500,394):
                box(0,4,(s*346,451,z),(5,8,100))
        for x in range(-142,160,24):box(0,8,(x,419,795),(4,200,3))
        box(0,0,(106,429,809),(84,38,8),bevel=4)
        box(0,6,(106,429,814),(58,7,4))
        return self


def materials(dest):
    # Material LUT. Inset high-contrast plates occupy the top rows.
    glyph=dict(traffic.GLYPHS)
    glyph.update({'9':'0e11110f01020c','0':'0e11131519110e','D':'1e11111111111e',
                  'F':'1f10101e101010','N':'11191915131311','V':'11111111110a04'})
    pixels=np.zeros((512,512,3),np.uint8)
    for i,rgb in enumerate(SWATCH):
        y,x=divmod(i,8)
        pixels[128*y:128*y+128,x*64:x*64+64]=rgb
    for x,y,w,h,label,fg,bg in [(0,0,234,43,'WB90 TRR',7,11),(244,0,234,43,'WB90 TRR',7,18),
                                  (0,85,508,36,'D E F E N D E R',11,0)]:
        pixels[y:y+h,x:x+w]=SWATCH[bg]
        for i,ch in enumerate(label):
            for j,row in enumerate(bytes.fromhex(glyph[ch])):
                for k in range(5):
                    if row&(16>>k):
                        a=x+int(((6*i+k)+1)*(w/(len(label)*6+1)))
                        b=x+int(((6*i+k)+2)*(w/(len(label)*6+1)))
                        pixels[y+5+j*3+2:y+5+j*3+5,a:b]=SWATCH[fg]
    with tempfile.TemporaryDirectory() as t:
        path=Path(t)/'1491.tga'
        path.write_bytes(struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,512,512,24,32)+pixels[:,:,::-1].tobytes())
        subprocess.run([str(Path.home()/'tools/texconv/texconv.exe'),'-nologo','-y','-f','BC7_UNORM','-m','6','-o',str(dest),str(path)],check=True)
    assert (dest/'1491.DDS').is_file()

def hdmodel(out,assets):
    high=Shapes().car()
    faces=[];bones=[];uv=[];mats=[]
    for b,m,V,F in high.parts:
        faces.append(V[F])
        bones.extend([b]*len(F));mats.extend([m]*len(F))
        uv.append(np.tile([[(m%8+.5)/8,(m//8+.5)/4]],(len(F),3,1)))
    for z,x,h,w,th,u,v,sz,dh,col in [(849,0,258,124,22,0,0,234,43,11),(-809,-259,279,83,20,244,0,234,43,18),
                                      (795,0,537,172,14,0,85,508,36,0)]:
        left=x+(w if z>0 else -w)
        right=2*x-left
        q=np.array([[left,-h-th,z],[right,-h-th,z],[right,-h+th,z],[left,-h+th,z]])
        a=np.array([(u+3,v+3),(u+sz-3,v+3),(u+sz-3,v+dh-3),(u+3,v+dh-3)])/512
        o=[[0,2,1],[0,3,2]]
        faces.append(q[o]);uv.append(a[o]);bones.extend([0,0]);mats.extend([col,col])
    Q=np.concatenate(faces)
    N=np.cross(Q[:,1]-Q[:,0],Q[:,2]-Q[:,0])
    assert np.linalg.norm(N,axis=1).min()>0
    N/=np.linalg.norm(N,axis=1,keepdims=True)
    D=dict(V=Q.reshape(-1,3),F=np.arange(len(Q)*3).reshape(-1,3),bone=np.array(bones),
           N=N[:,None,:].repeat(3,axis=1),uv=np.concatenate(uv),mat=np.full(len(Q),'solid'))
    path=out/'ITEM/WB90.TRM'
    pack.write(path,D,np.ones((len(Q),3)),(PICTURE,))
    buf=path.read_bytes()
    n=struct.unpack_from('<I',buf,4)[0]
    path.write_bytes(buf[:4]+struct.pack('<I',1)+buf[8:52]+buf[8+44*n:])
    materials(out/'TEX')
    # Stand-alone geometry for a local Blender inspection scene. No game art required.
    np.savez_compressed(assets/'WB90.npz',Q=Q.astype('f4'),bones=bones,material=mats,piv=PIV,swatches=SWATCH)
    print('HD faces',len(Q),'packed vertices',struct.unpack_from('<I',path.read_bytes(),68)[0])

def low_models(L):
    pal=np.minimum(255,np.frombuffer(L.palette,'u1').reshape(256,3).astype(int)*4)
    idx=nearest_index(pal,np.array(SWATCH))
    mesh=bytearray(L.meshdata[1])
    ptr=list(struct.unpack('<%dI'%L.meshptrs[0],L.meshptrs[1]))
    start=len(ptr)
    low=Shapes(True).car()
    for b in range(6):
        points=[];tri=[];colors=[]
        for bone,col,V,F in low.parts:
            if bone!=b:continue
            tri.append(F+len(points))
            points.extend(np.rint(V-PIV[b]).astype(int))
            colors.extend([idx[col]]*len(F))
        V,F=np.asarray(points),np.vstack(tri)
        assert len(V)<1024 and len(F)<2048
        normals=np.zeros_like(V,dtype=float)
        n=np.cross(V[F[:,1]]-V[F[:,0]],V[F[:,2]]-V[F[:,0]])
        for j in range(3):np.add.at(normals,F[:,j],n)
        normals/=np.maximum(1e-6,np.linalg.norm(normals,axis=1,keepdims=True))
        centre=(V.max(0)+V.min(0))//2
        mesh+=b'\0'*(-len(mesh)%4)
        ptr.append(len(mesh))
        mesh+=struct.pack('<6h',*centre,math.ceil(np.linalg.norm(V-centre,axis=1).max()),0,len(V))
        mesh+=V.astype('<i2').tobytes()+struct.pack('<h',len(V))+np.rint(normals*16384).astype('<i2').tobytes()
        mesh+=struct.pack('<4h',0,0,0,len(F))+np.column_stack([F[:,::-1],colors]).astype('<u2').tobytes()
    L.meshdata=len(mesh)//2,bytes(mesh)
    L.meshptrs=len(ptr),struct.pack('<%dI'%len(ptr),*ptr)
    return start

def driver(L,S):
    # Offset and wrist targets are in the same frame as the seats and steering wheel.
    m=S.movs[0]
    assert m[0]==0 and m[1]==15
    sk=ride.Skeleton(S.trees[m[3]:m[3]+56])
    idle,ang=npcanim.frame_at(S,m,11)
    rest,R=sk.world(idle,ang)
    def key(t,steer):
        # Blend the trajectory of the pelvis, not rigid transforms of a flat picture.
        def ease(a,b):
            p=max(0,min(1,(t-a)/(b-a)))
            return p*p*(3-2*p)
        sit=ease(.25,.78);lift=ease(.12,.44)-ease(.45,.72)
        off=(idle+[813,0,0])*(1-sit)+np.array([175.,-428.,-24.])*sit
        off[1]-=lift*55
        off[2]-=lift*32
        dirs=ang.copy()
        dirs[0]=ang[0]*(1-sit)
        dirs[7]=np.array([4.+20*lift,-5*steer,-12*lift])*ease(0,.26)
        dirs[14]=np.array([-4.,8*steer,0])*sit
        pos,rot=sk.world(off,dirs)
        def reach(chain,target,pole,w,final):
            a,b,c=chain
            bend,tip=ride.reach(pos[a],target*w+(1-w)*pos[c],np.linalg.norm(sk.off[b]),np.linalg.norm(sk.off[c]),np.array(pole,float))
            rot[a]=ride.swing(R[a],R[a]@sk.off[b],bend-pos[a])
            rot[b]=ride.swing(R[b],R[b]@sk.off[c],tip-bend)
            rot[c]=final
        for sign in (-1,1):
            limb=ride.LEGS[sign]
            leg=ease(.17,.59) if sign<0 else ease(.41,.85)
            reach(limb,np.array([175+sign*57,-294,195]),[sign*.1,-.7,.9],leg,ride.about((1,0,0),-11*leg)@R[limb[2]])
            limb=ride.ARMS[sign]
            theta=(math.pi if sign<0 else 0)-steer*.62
            target=np.array([175+85*math.cos(theta),-544-78*math.sin(theta),102+38*math.sin(theta)])
            reach(limb,target,[sign*.9,.95,-.45],ease(.40,.79),R[limb[2]])
        if t==0:return npcanim.encode_frame(L,S,m,idle+[813,0,0],ang)
        return npcanim.encode_frame(L,S,m,off,sk.local(rot))
    # The entry clip is sampled in reverse when leaving. The held driving pose has 17 steering samples.
    for seq in ([key(t/36,0) for t in range(37)],[key(1,(t-8)/8) for t in range(17)]):
        an=len(S.anims)
        assert an in (1214,1215)
        S.anims.append([len(S.frames),1,0,85,0,0,0,len(seq)-1,an,0,0,0,0,0])
        S.frames+=b''.join(seq)+seq[-1]

def vehicle(L,src,out,assets):
    P=read_pdp(src/'GYM.PDP')
    first=low_models(L)
    frame=struct.pack('<10h6I',-466,466,-912,0,-938,856,0,0,0,6,*([0]*6))
    for dest in (L,P):
        S=AnimSet(dest)
        assert all(m[0]!=ID for m in S.movs)
        S.frames+=b'\0'*(-len(S.frames)%4)
        an,at=len(S.anims),len(S.frames)
        S.movs.append([ID,6,first,len(S.trees),at,an])
        S.movs.sort(key=lambda m:m[0])
        for flags,pivot in zip((2,3,3,3,1),PIV[1:]):S.trees.extend([flags,*pivot.tolist()])
        S.anims.append([at,1,0,1,0,0,0,0,an,0,0,0,0,0])
        S.frames+=frame*2
        if dest is P:driver(L,S)
        S.store(dest)
    assert len(L.items)==239
    L.items.append([140,120,23328,2560,88576,0,-1,0])
    (out/'DATA/GYM.PDP').write_bytes(write_pdp(P))
    (out/'DATA/GYM.MAP').write_bytes((src/'GYM.MAP').read_bytes().rstrip(b'\r\n')+b'\r\nKEY_HOLE4=WB90\r\n')
    (out/'DATA/GYM.DRV').write_bytes(b'WEST90v1 140 239 1214\r\n')
    hdmodel(out,assets)


def verify(src,out):
    import itemcheck
    A=trlev.read_level(src/'GYM.PHD')
    L=trlev.read_level(out/'DATA/GYM.PHD')
    assert trlev.write_tr1(L)==(out/'DATA/GYM.PHD').read_bytes()
    assert len(A.rooms)==len(L.rooms)>=173 and A.floordata==L.floordata
    for a,b in zip(A.rooms,L.rooms):
        assert trlev.write_room_tr1(a)==trlev.write_room_tr1(b)
    assert A.items==L.items[:-1] and L.items[-1]==[140,120,23328,2560,88576,0,-1,0]
    assert L.meshptrs[0]==A.meshptrs[0]+6 and L.meshdata[1].startswith(A.meshdata[1])
    P=read_pdp(out/'DATA/GYM.PDP')
    assert write_pdp(P)==(out/'DATA/GYM.PDP').read_bytes()
    for label,data,prior in [('PHD',L,A),('PDP',P,read_pdp(src/'GYM.PDP'))]:
        S,old=AnimSet(data),AnimSet(prior)
        itemcheck.tables(L,S,label)
        assert S.frames.startswith(old.frames) and S.anims[:len(old.anims)]==old.anims
        assert [m for m in S.movs if m[0]!=ID]==old.movs
        m=next(m for m in S.movs if m[0]==ID)
        assert m[1]==6 and m[5]==len(old.anims) and m[2]==A.meshptrs[0]
        assert npcanim.frame_at(S,m)[1].shape==(6,3)
    assert m[5]==1213 and len(S.anims)==1216
    for an,count in [(1214,37),(1215,17)]:
        a=S.anims[an]
        assert a[3]==85 and a[6]==0 and a[7]+1==count
        for k in range(count):
            pos,rot=npcanim.frame_at(S,S.movs[0],an,k)
            assert rot.shape==(15,3)
    B,T=trg.read_trg(src/'GYM.TRG',False),trg.read_trg(out/'DATA/GYM.TRG',False)
    assert trg.write_trg(T)==(out/'DATA/GYM.TRG').read_bytes()
    assert (out/'DATA/GYM.TRG').stat().st_size < 2**31-1   # over 64 MiB needs TRR's trg_size_patch
    assert B["ids"]==T["ids"] and len(T["ids"])==250 and len(T["rooms"])==len(L.rooms)+1
    assert all(b==t for i,(b,t) in enumerate(zip(B['rooms'],T['rooms'])) if i!=120)
    def parse(X):
        b=X['blob']
        ni,nv=struct.unpack_from('<II',b)
        assert len(b)==8+4*ni+20*nv
        a,c=struct.unpack('<i4f6i',X['rooms'][120]['r44'])[5:7]
        ix=np.frombuffer(b,'<u4',ni,8)
        assert ix.max()<nv and a+c<=ni
        return np.frombuffer(b,VDT,nv,8+4*ni),ix,ix[a:a+c]
    before,oi,old=parse(B)
    v,ix,cur=parse(T)
    assert np.array_equal(before,v[:len(before)]) and np.array_equal(oi,ix[:len(oi)])
    assert np.array_equal(old,cur[:len(old)])
    added=cur[len(old):]
    assert added.min()>=len(before) and len(added)%6==0
    tris=v[added].reshape(-1,3)
    p=tris['p'][:,:,:3].astype(float)
    n=tris['n'][:,0,:3].astype(float)-127
    assert (np.sum(np.cross(p[:,2]-p[:,0],p[:,1]-p[:,0])*n,axis=1)>0).all()
    buf=(out/'ITEM/WB90.TRM').read_bytes()
    assert buf[:8]==b'TRM\x02\x01\0\0\0' and struct.unpack_from('<H',buf,56)[0]==PICTURE
    start,ni,nv=struct.unpack_from('<III',buf,60)
    assert start==0 and 72+ni*2+nv*24==len(buf)
    assert np.frombuffer(buf,'<u2',ni,72).max()<nv
    v=np.frombuffer(buf,'u1',nv*24,72+ni*2).reshape(nv,24)
    assert (v[:,15]==1).all() and (v[:,20]==255).all() and set(v[:,16])==set(range(6))
    return dict(unchanged_rooms=len(L.rooms),preserved_items=len(A.items),new_item=L.items[-1],
                car_triangles=ni//3,car_vertices=nv,car_parts=6,entry_frames=37,steering_poses=17,
                new_market_triangles=len(added)//3,room_images=len(T['ids']),
                trg_bytes=(out/'DATA/GYM.TRG').stat().st_size)

def build(root):
    from market_mews import market
    src=root/'Before/1/DATA'
    out=root/'Build/1'
    for path in [out/'DATA',out/'TEX',out/'ITEM',root/'Models',root/'Tests']:
        path.mkdir(parents=True,exist_ok=True)
    L=trlev.read_level(src/'GYM.PHD')
    vehicle(L,src,out,root/'Models')
    (out/'DATA/GYM.PHD').write_bytes(trlev.write_tr1(L))
    T=trg.read_trg(src/'GYM.TRG',False)
    market(T)
    (out/'DATA/GYM.TRG').write_bytes(trg.write_trg(T))
    report=verify(src,out)
    (root/'Tests/assets.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    print(report)
    with (root/'Tests/road.txt').open('w',encoding='ascii') as f:
        for i in [104,*range(119,173)]:
            r=L.rooms[i]
            for x in range(1,r.nx-1):
                for z in range(1,r.nz-1):
                    print(x+r.x//1024,z+r.z//1024,r.sectors[x*r.nz+z][3]*256,file=f)
        for item in L.items:
            if item[1]==104:print(item[2],item[4],99999,file=f)

if __name__=='__main__':
    build(Path(sys.argv[1]).resolve())
