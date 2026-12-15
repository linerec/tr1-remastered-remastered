"""Extend the tested Drive build with per-person simulation frames and traffic seats."""
from pathlib import Path
import sys,struct,collections,json
sys.path.insert(0,str(Path(__file__).resolve().parent))
import trlev,npcanim,itemcheck
from objimport import AnimSet,read_pdp,write_pdp

# Pelvis, hips/knees/ankles, shoulders/elbows/wrists, neck. Intermediate and
# accessory meshes keep their original parent and pose on every skeleton.
maps={}
def rig(oids,*joints):
    for oid in oids:maps[oid]=(0,*joints)
rig([7,9,10,11,15,16,20,107,123,148],1,2,3,4,5,6,8,9,10,11,12,13,14)
rig([12,13,14],21,22,23,24,25,26,7,8,9,12,13,14,2)
rig([18,24,73,124,125],9,10,11,12,13,14,2,3,4,5,6,7,8)
rig([19],16,17,18,19,20,21,3,4,5,7,8,9,11)
rig([23,149,184],1,2,4,6,7,9,13,14,15,19,20,21,24)
rig([25],14,15,16,17,18,19,3,4,5,6,7,8,9)
rig([26,74,75],1,2,3,4,5,6,11,12,13,20,21,22,8)
rig([27,28],1,2,3,4,5,6,9,10,11,12,13,14,8)
rig([29,33],11,12,14,15,16,18,2,3,4,7,8,9,5)
rig([31],9,10,11,12,13,14,3,4,5,6,7,8,2)
rig([32],10,11,12,13,14,15,3,4,5,6,7,8,2)
rig([34],1,2,3,4,5,6,8,9,10,15,16,17,12)
rig([76],13,14,15,16,17,18,3,4,5,8,9,10,2)
rig([98,122,186],1,2,4,16,17,19,6,7,8,11,12,13,14)
rig([185],1,2,3,4,5,6,8,9,10,12,13,14,17)
rig([187,188],1,2,3,4,5,6,9,10,11,16,17,18,21)

def frame(seq,key,n,s):
    a=s.anims[seq]
    pos=a[0]+key*(20+n*4)
    raw=s.frames[pos:pos+20+n*4]
    assert struct.unpack_from('<h',raw,18)[0]==n
    return raw

def aligned(s):
    s.frames+=b'\0'*(-len(s.frames)%4)

def append(s,frames,state):
    aligned(s)
    an=len(s.anims)
    s.anims.append([len(s.frames),1,0,state,0,0,0,len(frames)-1,an,0,0,0,0,0])
    s.frames+=b''.join(frames)+frames[-1]
    return an

def drivers(s):
    # port/starboard entry, always seated on the right. The original 90 clips stay untouched.
    for obj,side,seat_z,delta_y in [(137,798,108,88),(138,890,945,-50),(139,788,102,167)]:
        for sign in (1,-1):
            for an in (1214,1215):
                clip=[]
                for k in range(s.anims[an][7]+1):
                    raw=frame(an,k,15,s)
                    u=min(1,max(0,(k/36-.25)/.53)) if an==1214 else 1
                    t=u*u*(3-2*u)
                    shift=[round((side*sign-813)*(1-t)),round(t*delta_y),seat_z]
                    v=list(struct.unpack_from('<9h',raw))
                    for j,d in enumerate(shift):
                        v[j*2]+=d;v[j*2+1]+=d;v[6+j]+=d
                    clip.append(struct.pack('<9h',*v)+raw[18:])
                append(s,clip,85)

def build(root):
    src=root/'Before/1/DATA'
    out=root/'Build/1/DATA'
    L=trlev.read_level(root.parent/'1/DATA/GYM.PHD')
    P=read_pdp(src/'GYM.PDP')
    S=AnimSet(P)
    assert len(S.anims)==1216 and len(L.items)==240 and L.items[239][0]==140
    humans=[21,*range(25,83),*range(130,239)]
    assert {L.items[i][0] for i in humans}==set(maps)
    assert all(L.items[i][0] in (137,138,139) for i in range(84,130))
    drivers(S)
    assert len(S.anims)==1228
    bins=[]
    for oid,nodes in sorted(maps.items()):
        m=next(m for m in S.movs if m[0]==oid)
        assert len(nodes)==len(set(nodes))==14 and max(nodes)<m[1]<=27
        data=struct.pack('<HH14B',oid,m[1],*nodes)
        parent=0;stack=[];parents=[-1]
        for j in range(1,m[1]):
            p=m[3]+4*(j-1)
            flags,x,y,z=S.trees[p:p+4]
            if flags&1:parent=stack.pop()
            if flags&2:stack.append(parent)
            parents.append(parent)
            data+=struct.pack('<4h',parent,x,y,z)
            parent=j
        for j in (1,4,7,10):
            for k in (j,j+1):
                idx=nodes[k+1]
                while idx>0 and idx!=nodes[k]:idx=parents[idx]
                assert idx==nodes[k],(oid,j,k,nodes,parents)
        bins.append(data)
    for i in humans:
        obj=L.items[i][0]
        m=next(m for m in S.movs if m[0]==obj)
        raw=frame(m[5],0,m[1],S)
        a=append(S,[raw],0)
        bins.append(struct.pack('<3H',i,obj,a))
    S.store(P)
    data=write_pdp(P)
    (out/'GYM.PDP').write_bytes(data)
    blob=b'WEST90v1 140 239 1214\r\n'+struct.pack('<4sIHH',b'PHY2',len(data),len(maps),len(humans))+b''.join(bins)
    (out/'GYM.DRV').write_bytes(blob)
    Q=read_pdp(out/'GYM.PDP')
    T=AnimSet(Q);old=AnimSet(read_pdp(src/'GYM.PDP'))
    assert write_pdp(Q)==data and T.movs==old.movs and T.frames.startswith(old.frames) and T.anims[:1216]==old.anims
    assert len(T.anims)==1396
    for k,i in enumerate(humans):
        m=next(m for m in T.movs if m[0]==L.items[i][0])
        for f in (0,1):frame(1228+k,f,m[1],T)
    for j in range(1216,1228):
        for f in range(T.anims[j][7]+2):frame(j,f,15,T)
    itemcheck.tables(L,T,'Traffic PDP')
    report=dict(humans=len(humans),rigs=len(maps),driver_clips=12,vehicles=collections.Counter(L.items[i][0] for i in [83,*range(84,130),239]),
                animations=len(T.anims),bytes=len(data))
    print(report)
    (root/'Tests/level.json').write_text(json.dumps(report,indent=2),encoding='ascii')
if __name__=='__main__':build(Path(sys.argv[1]).resolve())
