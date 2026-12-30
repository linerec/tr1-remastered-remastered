"""Read the same 30 local turns and hip translation as city_people_shaders.h."""
from pathlib import Path
import re
import struct
import numpy as np

UP = [-1,0,1,2,3,4,3,6,7,8,9,10,9,12,3,14,15,16,17,18,17,20,0,22,23,24,0,26,27,28]
NAMES = ['Stand','Walk','Halt','Staggered','MoveOn','Stoop','KneelDown','KneelUp','SitDown','FeedTicket']


def rotation(q):
    x,y,z,w = np.moveaxis(q / np.linalg.norm(q,axis=-1,keepdims=True), -1, 0)
    return np.stack((1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),
                     2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),
                     2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)),axis=-1).reshape(*x.shape,3,3)


def moves(path):
    raw = Path(path).read_bytes()
    magic, n = struct.unpack_from('<8sI',raw)
    assert magic == b'TRPEOP01'
    d = {}
    for i in range(n):
        tag, _, p, size = struct.unpack_from('<4sIQQ', raw,16+i*24)
        d[tag] = memoryview(raw)[p:p+size]
    def rows(tag,dtype, *shape):
        return np.frombuffer(d[tag],dtype).reshape(-1,*shape)
    off = rows(b'BONE','<f4',42,4,4)[0]
    info = rows(b'INFO','<u4')
    acts = rows(b'SETS','<u2',info[4],2,8)
    head = (Path(__file__).resolve().parents[2]/'src/city_people.h').read_text()
    words = re.sub('//.*','',head.split('enum Act :')[1].split('kActs')[0])
    names = re.findall(r'\bAct(\w+)', words)
    assert len(names) == info[3]
    out = []
    for name in NAMES:
        k = names.index(name)
        a = acts[k,0,0]
        c = a[0] if a[6] else rows(b'ACTS','u1',32)[0,k]
        start,count,fps,_,_,flags = struct.unpack_from('<IIfffI',d[b'CLIP'],int(c)*32)
        q = rows(b'MOVE','<i2',32,4)[start:start+count].astype(float)/32767
        pose = np.broadcast_to(np.eye(4),(count,30,4,4)).copy()
        pose[:,:,:3,:3] = rotation(q[:,:30])
        pose[:,0,:3,3] = q[:,30,:3]*2*off[35,0,0]
        for j in range(1,30):
            pose[:,j,:3,3] = off[j,0,:3]
            pose[:,j] = pose[:,UP[j]] @ pose[:,j]
        out.append((pose,fps))
    return out



# Reference pivots of the hunchback in the tailor's space (1 unit = 1.9 m).
def giant(motion,reference):
    stand=reference[0]
    rot=motion[:,:,:3,:3] @ stand[:,:3,:3].transpose(0,2,1)
    pivot=stand[:,:3,3].copy()
    pivot[3]=[0,1.36,.11]
    pivot[5]=[0,1.54,.566]
    for sign,i in [(1,7),(-1,15)]:
        pivot[i]=[sign*.563,1.414,.142]
        pivot[i+1]=[sign*.673,1.04,.174]
        pivot[i+2]=[sign*.674,.649 if sign>0 else .58,.254]
    out=np.broadcast_to(np.eye(4),motion.shape).copy()
    out[:,:,:3,:3]=rot
    at=np.zeros_like(motion[:,:,:3,3])
    at[:,0]=motion[:,0,:3,3]
    for j in range(1,30):
        k=UP[j]
        if j in (7,15,5):
            k=3
        at[:,j]=at[:,k]+rot[:,k]@(pivot[j]-pivot[k])
    out[:,:,:3,3]=at-np.einsum('fjik,jk->fji',rot,pivot)
    return out


def selected(people, file):
    old=moves(people)
    inv=np.linalg.inv(old[0][0][0])
    data=np.load(file)
    assert list(data['parent'])==UP
    def take(key,lo=0,hi=None,wrap=False):
        q=data[key+'_q'][lo:hi].astype(float)
        h=data[key+'_h'][lo:hi].astype(float)
        h[:,[0,2]]-=np.median(h[:,[0,2]],0)
        if key=='clip':
            # Keep the seated shoulders under the forearm gesture. At this
            # reach a chair-height grip would pass through the platform.
            for j in (7,15):
                rest=data['sit_q'][127,j]
                q[:,j]=q[:,j]*.47+.53*rest*np.where((q[:,j]@rest)[:,None]<0,-1,1)
            q[:,:4]=data['sit_q'][127,:4]
            q[:,22:]=data['sit_q'][127,22:]
            h[:]=data['sit_h'][127]*[0,1,0]
        if wrap:
            a=np.linspace(0,1,8,endpoint=False)[:,None]
            t=q[:8]*np.where((q[-8:]*q[:8]).sum(-1,keepdims=True)<0,-1,1)
            q[:8]=q[-8:]*(1-a[:,:,None])+t*a[:,:,None]
            h[:8]=h[-8:]*(1-a)+h[:8]*a
            q,h=q[:-8],h[:-8]
        pose=np.broadcast_to(np.eye(4),(len(q),30,4,4)).copy()
        pose[:,:,:3,:3]=rotation(q)
        pose[:,0,:3,3]=h
        for j in range(1,30):
            pose[:,j,:3,3]=data['off'][j]
            pose[:,j]=pose[:,UP[j]]@pose[:,j]
        assert np.isfinite(pose).all()
        return pose
    loom=take('loom',wrap=True)
    def suit(p,seconds):
        return p@inv,len(p)/seconds
    def mass(p,seconds):
        return giant(p,loom),len(p)/seconds
    def gait(key,a,b,scale):
        # Distance in metres drives both cycles.
        return (b-a-8)*scale/30*float(data[key+'_v'])
    down=take('kneel')
    low=int(np.argmin(down[:,[23,27],1,3].min(1)))
    print('kneel split',low)
    return [
        suit(take('swaying',wrap=True),7.73),
        suit(take('creep',12,156,True),gait('creep',12,156,1)),
        suit(take('reach',48,94),1.47),
        (old[3][0]@inv,old[3][1]),
        mass(take('sweep',7,50),1.43),
        mass(take('punch',56,99),1.433),
        mass(down[:low+1],1.95),
        mass(down[low:],2.39),
        mass(take('sit',9,128),3.),
        mass(take('clip',140,180),2.93),
        mass(loom,len(loom)/30),
        mass(take('stride',26,106,True),gait('stride',26,106,1.9)),
        mass(take('back',32,75),1.433),
        mass(take('stab',17,60),1.433),
        mass(take('turn'),2.23),
        mass(down[:24],.79),
        suit(take('rise',34,91),.59),
        suit(take('fall',4,56),.61)]
