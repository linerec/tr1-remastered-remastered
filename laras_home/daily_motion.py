"""Kimodo -> small rig-independent tracks -> local CAB2 per-resident poses.

import JOB1 JOB2 reads selected NPZ takes from two generate.py batches. bake SRC OUT
updates a local GYM.MOT without rebuilding geometry or editing GYM.PDP.
"""
import json
from pathlib import Path
import struct
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import motion
from npcanim import rotation
import posebank

SOURCE = HERE/'motions/daily.json'
TAKES = dict(bench=3, browse=5, tidy=3, clock=3, watch=1, greet=2, listen=2,
             point=2, chat=2, laugh=1, arms=2, calm=0, door=2, dust=4)


SECOND = dict(stroll=1, rise=4, sitlook=4, seaside=0)
HANDS = json.loads((HERE/'world/hands.json').read_text('utf8'))
FREE = {rig: arm for arm,key in ((0,'fixed'),(7,'free7'),(10,'free10')) for rig in HANDS[key]}


def collect(job, choices):
    names = motion.load('soma77')
    prompts = json.loads((job/'motion.json').read_text('utf8'))['clips']
    clips = {}
    for name, take in choices.items():
        seconds, prompt = prompts[name]
        with np.load(job/'raw'/f'{name}_{take}.npz') as z:
            p = z['posed_joints'][::2].astype(float)
            g = z['global_rot_mats'][::2].astype(float)
        if name == 'stroll':
            # Double support to the next double support on the same foot.
            p,g = p[19:38],g[19:38]
        # Remove the initial heading, retaining the actor's turns within a take.
        axes = motion.yaw_part(motion.C @ g[0, 0] @ motion.C).T @ motion.C
        p = p @ axes.T
        chain = [[names.index(s+t) for t in ('Arm','ForeArm','Hand')] for s in ('Left','Right')]
        chain.sort(key=lambda c: p[0,c[0],0])
        keys = []
        for f in range(len(p)):
            vals = [p[f,0]-p[0,0]]
            for joint in ('Chest','Head'):
                j = names.index(joint)
                vals.append(motion.to_quat(axes @ g[f,j] @ g[0,j].T @ axes.T))
            for arm in chain:
                vals.extend(np.diff(p[f,arm], axis=0))
            if name == 'stroll':
                vals.extend(p[f,names.index(s+'Foot')]-p[f,0] for s in ('Left','Right'))
            keys.append(np.concatenate(vals).round(5).tolist())
        clips[name] = dict(prompt=prompt, seconds=seconds, seed=100+list(prompts).index(name),
                           take=take, fps=15, keys=keys)
    return clips


def extract(first, second):
    clips = {**collect(first,TAKES), **collect(second,SECOND)}
    data = json.dumps(clips, separators=(',', ':'), allow_nan=False)
    SOURCE.write_text(data.replace('],[', '],\n[').replace(']]},', ']]},\n')+'\n',
                      encoding='utf8', newline='')


def sitting(sk, joint, depth):
    # The town.py bench is 246 high. Keep the soles down and move the
    # pelvis back over the board as the knees bend.
    p = sk.p
    for base in (1, 4):
        i,j,k = joint[base:base+3]
        side = np.sign(p[i,0]-p[0,0])
        ankle = p[k].copy()
        ankle[2] = (1-depth)*ankle[2] + 16*depth
        sk.solve((i,j,k), ankle, [side*.11, 0, 1.])
        sk.set(k, sk.r[k])


def stride(sk, joint, key):
    # The take contains feet relative to the pelvis, measured in metres.
    # Solve to each rig's ankle height and shin length. Keep the soles flat
    # during stance, with a short toe-off in the airborne phase.
    legs = sorted((joint[1:4],joint[4:7]), key=lambda a: sk.p[a[0],0])
    targets = []
    drop = 0.
    for a, (i,j,k) in enumerate(legs):
        x,y,z = key[23+3*a:26+3*a]
        length = np.linalg.norm(sk.p[j]-sk.p[i])+np.linalg.norm(sk.p[k]-sk.p[j])
        foot = sk.p[k].copy()
        lift = max(0., .899-y)
        foot[0] = .48*foot[0]+.52*x*length
        foot[1] -= lift*length
        foot[2] = sk.p[i,2] + z*length*.91
        dist = np.linalg.norm((foot-sk.pos(i))[[0,2]])
        height = np.sqrt(max(1.,(length-3)**2-dist**2))
        drop = max(drop,foot[1]-sk.pos(i)[1]-height)
        targets.append((foot, lift))
    sk.offset[1] += drop
    for (i,j,k),(foot,lift) in zip(legs,targets):
        sk.solve((i,j,k),foot,[(-1 if sk.p[i,0]<0 else 1)*.13,0,1.])
        sk.set(k,rotation((min(22.,lift*160),0,0)) @ sk.r[k])


def seated_track(source):
    # Join three independent performances at their fully seated holds.
    sit, look, rise = (np.asarray(source[n]['keys']) for n in ('bench','sitlook','rise'))
    sit = sit[:39].copy()
    rise = rise[9:].copy()
    sit[:,1] = np.clip(sit[:,1]/sit[-1,1],0,1)
    look[:,1] = 1
    rise[:,1] = np.clip(1-rise[:,1]/rise[-1,1],0,1)
    for prev,cur in ((sit,look),(look,rise)):
        for k in range(7):
            w = posebank.smooth((k+1)/8)
            cur[k] = prev[-1]*(1-w)+cur[k]*w
    return np.concatenate([sit,look,rise])


def retarget(sk, joint, rig, name, keys):
    p = sk.p
    head = joint[13]
    torso = sk.parents[joint[7]]
    while torso > 0 and torso != sk.parents[joint[10]]:
        torso = sk.parents[torso]
    # A fixed mesh in one wrist stays on its authored arm. The generated
    # dominant gesture can be mirrored onto the free side.
    chain = FREE.get(rig,-1)
    prop = chain > 0
    occupied = chain == 0
    arms = sorted((joint[7:10], joint[10:13]), key=lambda a: p[a[0],0])
    tracks = keys[:,11:23].reshape(-1,2,2,3)
    dominant = int(np.argmax(np.sum(np.var(tracks, axis=0), axis=(1,2))))
    free = int(prop and arms[1][0] == joint[chain])
    reflected = prop and dominant != free
    if reflected:
        tracks = tracks[:,::-1] * [-1,1,1]
    seat = name == 'bench'
    span = max(.05, keys[:,1].max())
    for f, key in enumerate(keys):
        t = f/(len(keys)-1)
        depth = posebank.smooth(key[1]/span) if seat else 0.
        offset = np.array(sk.root, float)
        if seat:
            offset += (np.array([0,-320,-247])-offset)*depth
        sk.begin(offset)
        if name == 'stroll':
            stride(sk,joint,key)
        chest, gaze = (motion.from_quat(key[k:k+4]) for k in (3,7))
        if reflected:
            mirror = np.diag([-1,1,1])
            chest, gaze = mirror @ chest @ mirror, mirror @ gaze @ mirror
        if torso > 0 and not occupied:
            sk.set(torso, motion.blend(np.eye(3), chest, .78) @ sk.r[torso])
        if seat:
            sitting(sk, joint, depth)
        sk.set(head, gaze @ sk.r[head])
        for a, (i,j,k) in enumerate(arms):
            if occupied or (prop and a != free):
                continue
            side = a*2-1
            upper, lower = tracks[f,a]
            # Elbow directions avoid imposing SOMA's rest rotations on the
            # different shoulder, twist and helper bones in the game.
            sk.set(i, motion.turn_to(p[j]-p[i],upper) @ sk.r[i])
            sk.set(j, motion.turn_to(p[k]-p[j],lower) @ sk.r[j])
            hand = sk.pos(k)
            w = posebank.smooth(min(t,1-t)/.26)
            if name in ('tidy','browse') and (name == 'tidy' or a == (free if prop else dominant)):
                # Lift first, then reach above the 495 high counter rim.
                reach = posebank.smooth((min(t,1-t)-.13)/.16)
                wrist = [side*93+np.clip((upper+lower)[0]*290,-76,76),
                         -635-18*np.sin(t*13+side), 88+reach*(151+25*np.sin(t*15+side))]
                sk.solve((i,j,k), hand*(1-w)+np.array(wrist)*w,[side*.44,1.,-.2])
            elif name == 'door' and a == dominant:
                wrist = [side*78,-686+upper[1]*110, np.clip((upper+lower)[2]*370,114,166)]
                sk.solve((i,j,k), hand*(1-w)+np.array(wrist)*w,[side*.34,1.,-.3])
            elif seat and depth:
                wrist = [side*84,-386,-83]
                sk.solve((i,j,k), hand*(1-depth)+np.array(wrist)*depth,[side*.7,1.,-.4])
        yield sk.pack()


def add(bank, data, joint_map):
    source = json.loads(SOURCE.read_text('utf8'))
    import errand_motion
    errand_motion.add(bank,data,joint_map)
    import stance
    idle = posebank.idle_map()
    for rig, joint in sorted(joint_map.items()):
        sk = posebank.Skeleton(data, rig, idle[rig])
        for name, clip in source.items():
            if name in ('rise','sitlook'):
                continue
            if name == 'bench' and rig not in (20,7,25,148):
                continue
            if name in ('tidy','browse') and rig not in (7,25,186):
                continue
            if name == 'door' and rig != 148:
                continue
            keys = seated_track(source) if name == 'bench' else np.asarray(clip['keys'])
            frames = list(retarget(sk,joint,rig,name,keys))
            if rig in stance.FIGURES:                       # these stand in a pose of our own
                which,far = stance.FIGURES[rig]
                frames = stance.restand(sk,joint,frames,stance.STANCES[which],far,name == 'stroll')
            bank.add(rig,'daily.'+name,frames,loop=name == 'stroll')


def bake(src, out):
    from objimport import AnimSet, read_pdp
    import west_traffic
    path = src/'GYM.PDP'
    raw = (src/'GYM.MOT').read_bytes()
    magic, size, count = struct.unpack_from('<4sII', raw)
    if magic != b'MOT1' or path.stat().st_size != size:
        raise ValueError('Wrong source bank')
    bank = posebank.Bank()
    at = 12
    for _ in range(count):
        key,rig,n,ticks,marker,loop = struct.unpack_from('<48sHHHhI',raw,at)
        name = key.rstrip(b'\0').decode('ascii')
        at += 60
        step = 20+4*n
        if not name.startswith('daily.'):
            bank.add(rig,name,(raw[a:a+step] for a in range(at,at+ticks*step,step)),
                     loop=loop,contact=marker)
        at += ticks*step
    if at != len(raw):
        raise ValueError('Unexpected motion bank length')
    add(bank, AnimSet(read_pdp(path)), west_traffic.maps)
    out.mkdir(exist_ok=True,parents=True)
    bank.write(out/'GYM.MOT',size)
    print(len(bank.clips),'clips,',sum(len(c[3]) for c in bank.clips.values()),'frames')


if __name__ == '__main__':
    if len(sys.argv) == 4 and sys.argv[1] == 'import':
        extract(Path(sys.argv[2]),Path(sys.argv[3]))
    elif len(sys.argv) == 4 and sys.argv[1] == 'bake':
        bake(Path(sys.argv[2]),Path(sys.argv[3]))
    else:
        raise SystemExit(__doc__)
