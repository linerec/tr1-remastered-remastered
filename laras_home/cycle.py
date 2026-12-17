"""Add a touring bicycle and a named motion bank to a Westborough sparring build."""
import argparse
import math
from pathlib import Path
import struct
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE/'bike')]
import motorbike
import trlev
from objimport import AnimSet, read_pdp, write_pdp
from npcanim import rotation
from posebank import Bank, Skeleton, smooth
import west_traffic
import cycle_classic
import pack

OBJ = 118  # PUZZLE_HOLE1, unused in Home
PIVOTS = np.array([(0,0,0), (0,-348,143), (0,-146,223), (0,-146,-223),
                   (0,-131,-26), (58,-131,42), (-58,-131,-94)])
# Push frame, push fork, front wheel, pop to frame, rear wheel, crank and pedal pair.
TREE = [(2,0),(0,1),(3,0),(1,0),(2,4),(1,4)]


def rider(bank, data):
    sk = Skeleton(data, 0, 103)
    pedals = 40

    def key(angle, crouch=0., lift=0., mount=1., side=1):
        # A planted foot, a trailing leg swinging over the saddle, then two feet on the pedals.
        u = smooth(mount)
        mid = math.sin(math.pi*u)
        pelvis = [-3, -444-22*lift+14*crouch+2*math.sin(angle*2), -81-14*crouch+19*lift]
        root = sk.root*(1-u) + np.array(pelvis)*u + [side*30*mid,-68*mid,0]
        sk.begin(root)
        sk.set(0,rotation((-10*u, -side*19*mid, -3*u*math.sin(angle))))
        sk.set(7,rotation((-(40+21*crouch+8*lift)*u-8*mid, -9*side*mid, -side*5*mid)))
        sk.set(14,rotation(((-4-6*crouch)*u,-side*9*mid,0)))
        for i,s in ((4,1),(1,-1)):
            foot = np.array([s*58., -131-s*68*math.sin(angle)-51, -26+s*68*math.cos(angle)-38])
            foot[1] += 3*crouch
            if u < 1:
                a = smooth((mount-.12)/.83) if s != side else smooth((mount-.49)/.51)
                foot = (1-a)*sk.p[i+2]+a*foot
                if s != side:
                    sweep = math.sin(a*math.pi)
                    foot += [side*31*sweep, -425*sweep, -228*sweep]
                else:
                    foot += [s*86*math.sin(a*math.pi), -54*math.sin(a*math.pi),0]
            sk.solve((i,i+1,i+2),foot,[s*.19,0,1.])
            sk.set(i+2,rotation((u*(-6+6*s*math.cos(angle)),0,0)))
        for i,s in ((8,1),(11,-1)):
            a = smooth(mount/.57)
            grip = np.array([s*106, -440, 105])
            target = sk.p[i+2]*(1-a)+a*grip
            sk.solve((i,i+1,i+2),target,[s*.68, .72, -.9])
            sk.set(i+2,rotation((70*a, -s*8*a,0)))
        return sk.pack((-430,430,-960,48,-490,390))

    # The three reactions finish in the standing pose. If the player moves, the DLL
    # stops sampling these on the very next tick so locomotion is never locked.
    for name, ticks in [('jab', 13), ('cross', 18), ('hook', 17)]:
        frames=[]
        low = name == 'cross'
        for t in range(ticks):
            w = smooth((t+1)/3)*(1-smooth((t-3)/(ticks-4)))
            v = smooth((t+1)/2)*(1-smooth((t-2)/(ticks-3)))
            turn = (36 if name=='hook' else -12)*w
            sk.begin(sk.root+[turn*.48, (52 if low else 18)*w, -27*w])
            sk.set(0,rotation((-6*w, turn*.23, -turn*.12)) @ sk.r[0])
            for i,side in [(1,-1),(4,1)]:
                sk.solve((i,i+1,i+2),sk.p[i+2],[side*.33,0,1.])
                sk.set(i+2,sk.r[i+2])
            sk.set(7,rotation(((-31 if low else 17)*w,turn,-turn*.25)) @ sk.r[7])
            sk.set(14,rotation(((-41 if low else 28)*v,turn*1.65,-turn*.4)) @ sk.r[14])
            for i,side in [(8,1),(11,-1)]:
                target = sk.p[i+2]*(1-w)+np.array([side*53,-477 if low else -538,154])*w
                sk.solve((i,i+1,i+2),target,[side*.74,1,-.6])
            frames.append(sk.pack((-130,130,-858,16,-124,140)))
        bank.add(0,'recoil.'+name,frames)
    for side,label in [(-1,'left'),(1,'right')]:
        keys = [key(0,mount=t/28,side=side) for t in range(29)]
        bank.add(0,'cycle.mount.'+label,keys)
        bank.add(0,'cycle.dismount.'+label,reversed(keys))
    for name,crouch,lift in [('pedal',0,0),('compress',1,0),('air',0,1)]:
        bank.add(0,'cycle.'+name,(key(math.tau*t/pedals,crouch,lift) for t in range(pedals)),loop=True)


def add_object(level, pdp):
    # Share the original modeller's classic mesh encoder, using distinct geometry.
    pal = np.frombuffer(level.palette,np.uint8).reshape(256,3).astype(float)*4
    def nearest(rgb):
        return int(np.argmin(np.sum((pal-np.array(rgb))**2,axis=1)))
    parts = [(bone,part,rgb) for bone,rgb,part in cycle_classic.parts()]
    meshes = motorbike.classic.meshes(nearest,motorbike.winding(level),parts,PIVOTS)
    raw = bytearray(level.meshdata[1])
    ptr = list(struct.unpack('<%dI'%level.meshptrs[0],level.meshptrs[1]))
    first = len(ptr)
    for m in meshes:
        raw.extend(b'\0'*(-len(raw)%4))
        ptr.append(len(raw))
        raw.extend(m)
    level.meshdata = (len(raw)//2, bytes(raw))
    level.meshptrs = (len(ptr), struct.pack('<%dI'%len(ptr),*ptr))
    for dst in (level,pdp):
        s = AnimSet(dst)
        if any(m[0]==OBJ for m in s.movs):
            raise ValueError('Cycle object slot is in use')
        f = struct.pack('<10h7I',-137,137,-464,0,-385,378,0,0,0,7,*([0]*7))
        anim = west_traffic.append(s,[f],1)
        s.movs.append([OBJ,7,first,len(s.trees),s.anims[anim][0],anim])
        s.movs.sort(key=lambda m:m[0])
        for i,(flags,parent) in enumerate(TREE,1):
            s.trees.extend([flags,*(PIVOTS[i]-PIVOTS[parent]).tolist()])
        if dst is pdp:
            assert anim == 1407
            rider = west_traffic.append(s,[west_traffic.frame(103,0,15,s)],85)
            s.anims[rider][8:10] = [103,s.anims[103][6]]
            impact = west_traffic.append(s,[west_traffic.frame(103,0,15,s)],s.anims[103][3])
            s.anims[impact][8:10] = [103,s.anims[103][6]]
            assert impact==1409
        s.store(dst)
    level.items.append([OBJ,120,29184,2560,88320,0,-1,0])


def build(src, out, model):
    out.mkdir(parents=True,exist_ok=True)
    (out/'ITEM').mkdir(exist_ok=True)
    level = trlev.read_level(src/'GYM.PHD')
    pdp = read_pdp(src/'GYM.PDP')
    drv = bytearray((src/'GYM.DRV').read_bytes())
    header = drv.index(b'PHY2')
    if (len(level.items)!=240 or len(AnimSet(pdp).anims)!=1407 or
            not drv.endswith(struct.pack('<4sHH',b'SPR1',1396,11)) or
            struct.unpack_from('<I',drv,header+4)[0]!=(src/'GYM.PDP').stat().st_size):
        raise ValueError('Expected the matching 240-item Westborough sparring build')
    add_object(level,pdp)
    mapping = (src/'GYM.MAP').read_text('ascii').rstrip()+'\nPUZZLE_HOLE1=WBCYCLE\n'
    (out/'GYM.MAP').write_text(mapping,encoding='ascii',newline='')
    (out/'GYM.PHD').write_bytes(trlev.write_tr1(level))
    data = write_pdp(pdp)
    (out/'GYM.PDP').write_bytes(data)
    struct.pack_into('<I',drv,header+4,len(data))
    (out/'GYM.DRV').write_bytes(drv)
    s = AnimSet(read_pdp(out/'GYM.PDP'))
    old = AnimSet(read_pdp(src/'GYM.PDP'))
    assert s.anims[:1407] == old.anims and s.frames.startswith(old.frames)
    assert trlev.read_level(out/'GYM.PHD').items[:-1]==level.items[:-1]
    bank = Bank()
    rider(bank,s)
    from posebank import fighters
    fighters(bank,s,west_traffic.maps)
    bank.write(out/'GYM.MOT',len(data))
    atlas = src/'ITEM/MOTORBIKE.TRM'
    if not atlas.is_file():
        atlas = src.parent/'ITEM/MOTORBIKE.TRM'
    raw = atlas.read_bytes()
    n = struct.unpack_from('<I',raw,4)[0]
    count,tex,env = struct.unpack_from('<IHH',raw,8+n*44)
    assert count==2
    with np.load(model,allow_pickle=False) as z:
        d = dict(z)
    assert set(d['bone'])==set(range(7)) and np.isfinite(d['N']).all()
    ao = np.clip(.84-.00034*d['V'][d['F'],1],.82,1)
    print('Cycle vertices and faces',pack.write(out/'ITEM/WBCYCLE.TRM',d,ao,(tex,env)))
    print(len(bank.clips),'motion clips. Item 240 in the alley in room 120.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ('src','out','model'):
        parser.add_argument(arg,type=Path)
    args=parser.parse_args()
    if args.src.resolve()==args.out.resolve() or Path(trlev.GAME).resolve() in (args.out.resolve(),*args.out.resolve().parents):
        parser.error('Use a separate staging directory outside the game')
    build(args.src,args.out,args.model)
