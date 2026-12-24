"""How the townspeople of Home stand while they talk, point or laugh: pelvis, back and weight out of our own takes (motions/stance.json).

Five figures stood there in the resting pose their own level gave them, and only chest, arms and head acted on it. restand() keeps what
acts, the feet, and what is held; pelvis, back, knees and elbows are solved anew. It works on finished frames, so a bank can be put right
without its level being built again:

python -B -I laras_home/stance.py SRC OUT [stood]      SRC with GYM.PDP and GYM.MOT; crowd.*, getting on the bicycle and leaping out of a car
are taken anew from motions/. stood: the people of that bank stand already as they should, only Lara's are taken anew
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

STANCES = json.loads((HERE/'motions/stance.json').read_text('utf8'))
# figure: which of the stances, and how much of the way there it goes from where it rests: figure 28 crouches there, turned aside, and
# must not leap up when somebody speaks to it
FIGURES = {16: (1, 1.), 27: (2, 1.), 28: (0, .45), 31: (3, 1.), 32: (4, 1.)}
SWIVEL = 14.                                                # degrees an elbow goes round while its hand stays


def unit(v):
    return v/max(1e-9, np.linalg.norm(v))


def read(frame):
    n = struct.unpack_from('<h', frame, 18)[0]
    a = np.frombuffer(frame, '<u4', n, 20)
    xyz = np.stack([(a >> s) & 1023 for s in (20, 10, 0)], axis=1)*360./1024.
    return np.array(struct.unpack_from('<3h', frame, 12), float), [rotation(x) for x in xyz]


def limb(sk, chain, target, side):
    """Two pieces from where the first hangs to target, bent towards side; each keeps its twist against the one before."""
    i, j, k = chain
    was = [sk.world[n].copy() for n in chain]
    root, elbow, end = (sk.pos(n) for n in chain)
    a, b = np.linalg.norm(elbow-root), np.linalg.norm(end-elbow)
    axis = unit(target-root)
    d = min(max(np.linalg.norm(target-root), abs(a-b)+.1), (a+b)*.9995)
    along = (a*a-b*b+d*d)/(2*d)
    mid = root+axis*along+unit(side-axis*(side@axis))*np.sqrt(max(0., a*a-along*along))
    tip = root+axis*d
    sk.set(i, motion.turn_to(elbow-root, mid-root) @ was[0])
    sk.set(j, motion.turn_to(end-elbow, tip-mid) @ was[1])
    return np.linalg.norm(tip-target)


def about(axis, degrees):
    a, (x, y, z) = np.radians(degrees), unit(axis)
    k = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3)+np.sin(a)*k+(1-np.cos(a))*(k @ k)


def restand(sk, joint, frames, stance, far=1., walks=False):
    """sk: the figure's Skeleton in the pose its frames were made on. Frames in, frames out."""
    own = {k: motion.from_quat(np.array(stance[k])) for k in ('pelvis', 'chest', 'head')}
    head, torso = joint[13], sk.parents[joint[7]]
    while torso > 0 and torso != sk.parents[joint[10]]:
        torso = sk.parents[torso]
    legs = sorted((joint[1:4], joint[4:7]), key=lambda a: sk.p[a[0], 0])            # her left one first
    arms = (joint[7:10], joint[10:13])
    poses = [read(f) for f in frames]
    still = [all(np.array_equal(poses[0][1][n], p[1][n]) for p in poses) for n in range(len(sk.p))]
    for offset, turns in poses:
        sk.begin(offset)
        sk.locals = [t.copy() for t in turns]
        for n in range(len(turns)):
            sk.world[n] = sk.world[sk.parents[n]] @ sk.locals[n] if n else sk.locals[n]
        old = sk.world.copy()
        at = np.array([sk.pos(n) for n in range(len(turns))])
        # the feet face somewhere: the stance is turned with them
        face = unit(sum(old[leg[2]] @ [0, 0, 1.] for leg in legs)*[1, 0, 1])
        way = np.array([[face[2], 0, face[0]], [0, 1, 0], [-face[0], 0, face[2]]])
        low = [at[leg[2]] for leg in legs]
        long = [np.linalg.norm(at[b]-at[a])+np.linalg.norm(at[c]-at[b]) for a, b, c in legs]
        if walks:
            pelvis = own['pelvis']
        else:
            pelvis = way @ own['pelvis']
            w = stance['weight']
            place = low[0]*(1-w)+low[1]*w+way @ [0, 0, stance['ahead']*long[0]]
            # As high as the longer way to a foot lets it: one knee nearly straight, the other one looser.
            tops = []
            for leg, foot, length in zip(legs, low, long):
                hip = place+pelvis @ (sk.r[0].T @ (sk.p[leg[0]]-sk.p[0]))
                flat = (hip-foot)[[0, 2]]
                tops.append(foot[1]-np.sqrt(max(1., (length*.985)**2-flat @ flat))-(hip-place)[1])
            sk.offset = offset*(1-far)+np.array([place[0], max(tops), place[2]])*far
        sk.set(0, pelvis)
        for a, leg in enumerate(legs):
            toe = unit(old[leg[2]] @ [0, 0, 1.]*[1, 0, 1])
            bend = toe+way @ [(-1 if a == 0 else 1)*.12, 0, 0]
            if walks:                                       # there the knees are where the step has them
                line = unit(at[leg[2]]-at[leg[0]])
                bend = at[leg[1]]-at[leg[0]]
                bend = unit(bend-line*(bend @ line))+.15*toe
            limb(sk, leg, low[a], bend)
            sk.set(leg[2], old[leg[2]])
        before = sk.pos(torso)
        # What the back does in this take, on a back of our own.
        does = old[torso] @ sk.r[torso].T
        aside = sk.r[torso] @ [0, 0, 1.]
        aside = np.degrees(np.arctan2(aside[0], aside[2])-(0. if walks else np.arctan2(face[0], face[2])))
        aside = about([0, 1., 0], ((aside+180) % 360-180)*(1-far))
        sk.set(torso, does @ aside @ (own['chest'] if walks else way @ own['chest']))
        carry = sk.world[torso] @ old[torso].T
        for side, arm in zip((-1 if sk.p[arms[0][0], 0] < sk.p[arms[1][0], 0] else 1, 0), arms):
            side = side or (1 if sk.p[arms[1][0], 0] > sk.p[arms[0][0], 0] else -1)
            i, j, k = arm
            if all(still[n] for n in arm):                  # holds something: goes with the chest, with an elbow of its own
                hand = sk.pos(torso)+carry @ (at[k]-at[torso])
                line = unit(hand-sk.pos(i))
                bend = about(line, side*SWIVEL) @ (carry @ (at[j]-at[i]))
                turn = carry @ old[k]
            else:                                           # acts: every piece looks where it looked
                sk.set(i, old[i])
                sk.set(j, old[j])
                sk.set(k, old[k])
                continue
            limb(sk, arm, hand, bend)
            sk.set(k, turn)
        sk.set(head, old[head] @ sk.r[head].T @ (own['head'] if walks else way @ own['head']))
        yield sk.pack()


def figure(data, rig):
    import west_traffic
    sk = posebank.Skeleton(data, rig, posebank.idle_map()[rig])
    return sk, west_traffic.maps[rig]


def bake(src, out, stood=False):
    from cinema_motion import CROWD, walking
    from cycle import mounts
    from vehicles.bail_clips import leaps
    from objimport import AnimSet, read_pdp
    raw = (src/'GYM.MOT').read_bytes()
    magic, size, count = struct.unpack_from('<4sII', raw)
    if magic != b'MOT1' or (src/'GYM.PDP').stat().st_size != size:
        raise ValueError('Wrong source bank')
    data = AnimSet(read_pdp(src/'GYM.PDP'))
    crowd = json.loads(CROWD.read_text('utf8'))['clips']
    getting = mounts() | leaps()
    bank, at, done = posebank.Bank(), 12, 0
    for _ in range(count):
        key, rig, n, ticks, marker, loop = struct.unpack_from('<48sHHHhI', raw, at)
        name = key.rstrip(b'\0').decode('ascii')
        at += 60
        step = 20+4*n
        frames = [raw[a:a+step] for a in range(at, at+ticks*step, step)]
        at += ticks*step
        if name.startswith('crowd.') or name in getting:
            continue
        if name.startswith('daily.') and rig in FIGURES and not stood:
            which, far = FIGURES[rig]
            frames = list(restand(*figure(data, rig), frames, STANCES[which], far, name == 'daily.stroll'))
            done += 1
        bank.add(rig, name, frames, loop=loop, contact=marker)
    if at != len(raw):
        raise ValueError('Unexpected motion bank length')
    for name, clip in crowd.items():
        bank.add(0, 'crowd.'+name, [walking(k) for k in clip['keys']], loop=clip['loop'])
    for name, frames in getting.items():
        bank.add(0, name, frames)
    out.mkdir(exist_ok=True, parents=True)
    bank.write(out/'GYM.MOT', size)
    print(len(bank.clips), 'clips,', done, 'of the townspeople stand anew')


if __name__ == '__main__':
    if len(sys.argv) not in (3, 4) or sys.argv[3:] not in ([], ['stood']):
        raise SystemExit(__doc__)
    bake(Path(sys.argv[1]), Path(sys.argv[2]), len(sys.argv) == 4)
