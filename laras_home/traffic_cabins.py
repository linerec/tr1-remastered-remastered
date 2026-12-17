"""Fit working front doors and a pool of drivers to a completed Westborough cycle build."""
from pathlib import Path
import struct
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE/'bike')]
import trlev
import motorbike
from objimport import AnimSet, read_pdp, write_pdp
import west_traffic
import borough_traffic as traffic


class Cabin:
    def __init__(self, oid):
        self.bus = oid == 138
        self.taxi = oid == 137
        self.panels = []
        self.pivots = []

    def __call__(self, box, w, length, paint, trim):
        roof = 872 if self.bus else 778 if self.taxi else 696
        seat = 945 if self.bus else 108 if self.taxi else 102
        front, rear = seat+265, seat-227
        box(paint,0,156,0,w,42,length)
        box(trim,0,163,0,w+4,16,length+2)
        for a,b in [(-length,rear),(front,length)]:
            box(paint,0,306,(a+b)/2,w,119,(b-a)/2)
        # Window openings, sills, dashboard, bench and right-hand steering column.
        box(10,0,199,seat,w-28,12,260)
        box(11,0,408,front-12,w-25,22,42)
        box(0,0,265,seat-10,w-64,47,110)
        box(14,0,408,seat-147,w-68,159,28)
        box(10,173,445,front-122,11,11,87)
        for i in range(10):
            a=i*np.pi/5
            box(0,173+80*np.cos(a),451+80*np.sin(a),front-196,22,22,9)
        for side in (-1,1):
            for z in (front+6,rear-12):
                box(paint,side*(w-27),(roof+400)/2,z,18,(roof-400)/2,15)
            box(trim,side*(w-35),roof-26,seat,14,17,273)
        if self.bus:
            box(paint,0,1024,-4,w-8,172,length-6)
            box(paint,0,647,(rear-length)/2,w-8,225,(rear+length)/2)
            box(paint,0,1418,0,w-8,213,length-6)
            for y in (668,1334):
                for side in (-1,1):
                    for k in range(5 if y==668 else 6):
                        box(4,side*(w-4),y+18,-1080+432*k,7,128,190)
                    for sign in (-1,1):
                        if y==668 and sign==1:
                            continue
                        box(4,side*220,y+20,sign*length,185,133,4)
            for x in (-w,w):
                box(12,x,1021,0,8,23,610)
            box(5,0,907,0,w+2,29,length+1)
            box(5,0,1605,0,w-3,22,length-6)
            box(1,0,1644,0,w-19,23,length-22)
            box(0,0,1018,length,316,68,16)
        else:
            tail = -688 if self.taxi else -553
            box(trim,0,(roof+413)/2,(rear+tail)/2,w-27,(roof-413)/2,(rear-tail)/2)
            for side in (-1,1):
                box(4,side*(w-25),(roof+437)/2,(rear+tail)/2,6,(roof-504)/2,(rear-tail)/2-36)
                box(6,side*w,391,-421,5,7,39)
            box(4,0,(roof+437)/2,tail,w-66,(roof-500)/2,6)
            box(paint,0,roof-18,(front+tail)/2,w-20,19,(front-tail)/2+25)
            box(6,0,431,front,w-15,5,8)
            if self.taxi:
                box(0,0,roof+12,210,111,33,47)
                box(7,0,roof+14,213,103,29,50)
            else:
                box(5,0,roof-4,-57,w-58,13,410)
        for side in (1,-1):
            panel=[]
            def part(c,h,z,dx,dy,dz,offset=0):
                v=np.array([[side*(w-11+offset)+i*dx,-h+j*dy,z+k*dz]
                            for k in (-1,1) for j in (-1,1) for i in (-1,1)])
                q=np.array([(0,2,3,1),(4,5,7,6),(0,4,6,2),(1,3,7,5),(0,1,5,4),(2,6,7,3)])
                panel.append((v,q[:,[0,1,2,0,2,3]].reshape(-1,3),c))
            mid=(front+rear)//2
            part(paint,316,mid,16,119,244)
            part(14,330,mid,5,96,229,-19)
            part(6,424,mid,18,6,245)
            part(trim,226,mid,17,13,245)
            part(6,386,rear+93,6,9,41,20)
            part(11,364,mid,9,9,62,-27)
            for end in (front-9,rear+9):
                part(paint,(roof+420)//2,end,10,(roof-420)//2,10)
            part(paint,roof-36,mid,10,12,242)
            part(trim,485,front-45,38,23,28,20)
            part(6,485,front-70,31,17,6,27)
            self.panels.append(panel)
            self.pivots.append((side*(w-11),-403,front))

    def classic(self, pal, sign):
        for pivot,panel in zip(self.pivots,self.panels):
            vertices,faces,colors=[],[],[]
            for v,f,c in panel:
                faces.extend(f+len(vertices))
                vertices.extend(v-pivot)
                colors.extend([c]*len(f))
            v,f=np.array(vertices),np.array(faces)
            n=v/np.maximum(np.linalg.norm(v,axis=1,keepdims=True),1)
            yield traffic.classic_mesh(v,f,n,np.array(colors),pal,sign,'door')


def build(src, out):
    (out/'ITEM').mkdir(parents=True,exist_ok=True)
    level=trlev.read_level(src/'GYM.PHD')
    pdp=read_pdp(src/'GYM.PDP')
    drv=bytearray((src/'GYM.DRV').read_bytes())
    mot=bytearray((src/'GYM.MOT').read_bytes())
    size=(src/'GYM.PDP').stat().st_size
    header=drv.index(b'PHY2')
    if (len(level.items)!=241 or len(AnimSet(pdp).anims)!=1410 or
            not drv.endswith(struct.pack('<4sHH',b'SPR1',1396,11)) or
            struct.unpack_from('<I',drv,header+4)[0]!=size or
            mot[:8]!=struct.pack('<4sI',b'MOT1',size)):
        raise ValueError('Expected the Westborough cycle build before adding traffic cabins')
    ptr=list(struct.unpack('<%dI'%level.meshptrs[0],level.meshptrs[1]))
    data=bytearray(level.meshdata[1])
    pal=np.minimum(255,np.frombuffer(level.palette,'u1').reshape(256,3).astype(int)*4)
    sign=motorbike.winding(level)
    for oid,(name,_) in traffic.FLEET.items():
        cabin=Cabin(oid)
        mesh,bounds=traffic.meshes(oid,out/'ITEM'/(name+'.TRM'),pal,sign,cabin)
        first=len(ptr)
        for raw in (mesh,*cabin.classic(pal,sign)):
            data+=b'\0'*(-len(data)%4)
            ptr.append(len(data))
            data+=raw
        bounds[:2]=[-1100,1100]
        frame=struct.pack('<10h3I',*bounds,0,0,0,3,0,0,0)
        for target in (level,pdp):
            s=AnimSet(target)
            m=next(m for m in s.movs if m[0]==oid)
            assert m[1]==1 and s.anims[m[5]][7]==0
            west_traffic.aligned(s)
            m[1:5]=[3,first,len(s.trees),len(s.frames)]
            s.anims[m[5]][0]=len(s.frames)
            s.frames+=frame*2
            for flags,pivot in zip((2,1),cabin.pivots):
                s.trees.extend([flags,*pivot])
            s.store(target)
    level.meshdata=len(data)//2,bytes(data)
    level.meshptrs=len(ptr),struct.pack('<%dI'%len(ptr),*ptr)
    # Unoccupied actors start invisible. Their level item numbers never overlap the bicycle.
    s=AnimSet(pdp)
    roster=bytearray()
    for oid in (7,148,7,148,7,148,7,148):
        m=next(m for m in s.movs if m[0]==oid)
        idle=west_traffic.frame(m[5],0,m[1],s)
        slot=west_traffic.append(s,[idle],0)
        roster+=struct.pack('<4H',len(level.items),oid,slot,m[5])
        level.items.append([oid,120,23552,2560,88576,0,-1,0x100])
    # Keep one private three-joint pose per active vehicle type. The normal
    # patrol animations are shared by every vehicle of the same model.
    for oid in sorted(traffic.FLEET):
        m=next(m for m in s.movs if m[0]==oid)
        slot=west_traffic.append(s,[west_traffic.frame(m[5],0,3,s)],1)
        assert slot==1418+oid-137
    # Dedicated ranges keep hit timing and bounds separate from the stock moves.
    import spar
    mov=next(m for m in s.movs if m[0]==0)
    assert mov[5]==0 and mov[1]==15
    for k,(base,frames) in enumerate(spar.variations(level,s,mov)):
        a=west_traffic.append(s,frames,s.anims[base][3])
        assert a==1421+k
        s.anims[a][8:10]=[103,s.anims[103][6]]
    s.store(pdp)
    phd=trlev.write_tr1(level)
    binary=write_pdp(pdp)
    struct.pack_into('<I',drv,header+4,len(binary))
    # Retain the person's original motions and add any newly authored attacks.
    import posebank
    bank=posebank.Bank()
    posebank.fighters(bank,s,west_traffic.maps)
    at=12
    _,_,count=struct.unpack_from('<4sII',mot)
    for _ in range(count):
        key,rig,n,ticks,marker,loop=struct.unpack_from('<48sHHHhI',mot,at)
        at+=60
        size=20+4*n
        frames=[bytes(mot[a:a+size]) for a in range(at,at+ticks*size,size)]
        bank.clips[rig,key.rstrip(b'\0').decode('ascii')]=(n,marker,loop,frames)
        at+=ticks*size
    if at!=len(mot):
        raise ValueError('Unexpected motion bank size')
    import daily_motion
    daily_motion.add(bank,s,west_traffic.maps)
    bank.write(out/'GYM.MOT',len(binary))
    drv+=struct.pack('<4sI',b'CAB2',len(phd))+roster
    for name,b in [('PHD',phd),('PDP',binary),('DRV',drv)]:
        (out/('GYM.'+name)).write_bytes(b)
    assert trlev.read_level(out/'GYM.PHD').items==level.items
    assert write_pdp(read_pdp(out/'GYM.PDP'))==binary
    print('Traffic cabins, 3 models, 8 driver slots,',len(level.items),'items')


if __name__=='__main__':
    build(Path(sys.argv[1]),Path(sys.argv[2]))
