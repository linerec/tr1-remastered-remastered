"""Named, per-skeleton motion clips. Only baked locally from the player's own level."""
import json
from pathlib import Path
import re
import struct

import numpy as np
import motion
import npcanim
from npcanim import rotation


class Bank:
    def __init__(self):
        self.clips = {}

    def add(self, rig, name, frames, *, loop=False, contact=-1):
        if not re.fullmatch(r'[a-z][a-z0-9_.]{0,46}', name) or (rig, name) in self.clips:
            raise ValueError(f'Bad or duplicate animation {rig}/{name}')
        frames = list(frames)
        if not 1 <= len(frames) <= 4096 or not -1 <= contact < len(frames):
            raise ValueError('Invalid length or contact')
        joints = struct.unpack_from('<h', frames[0], 18)[0]
        assert 1 <= joints <= 27
        for b in frames:
            assert len(b) == 20 + joints*4 and struct.unpack_from('<h', b, 18)[0] == joints
        self.clips[rig, name] = (joints, contact, loop, frames)

    def write(self, path, size):
        index = {}
        assert 0 < len(self.clips) <= 16384
        with path.open('wb') as f:
            f.write(struct.pack('<4sII', b'MOT1', size, len(self.clips)))
            for (rig, name), (n, marker, loop, frames) in sorted(self.clips.items()):
                f.write(struct.pack('<48sHHHhI', name.encode(), rig, n, len(frames), marker, loop))
                index.setdefault(name, []).append(dict(rig=rig, joints=n, ticks=len(frames), loop=loop,
                                                       contact=marker, offset=f.tell()))
                f.writelines(frames)
        path.with_suffix('.motions.json').write_text(json.dumps(index, indent=2)+'\n', encoding='utf8', newline='')


def smooth(t):
    u = max(0., min(1., t))
    return u*u*(3-2*u)


class Skeleton:
    """Solve in model space, keeping twist and helper bones from the model's own rest pose."""
    def __init__(self, data, rig, idle):
        self.mov = m = next(m for m in data.movs if m[0] == rig)
        self.root, angles = npcanim.frame_at(data, m, idle)
        self.p, self.r = map(np.array, zip(*npcanim.matrices(data, m, self.root, angles)))
        self.parents = motion.parents(data, m)
        self.rest = np.array([rotation(a) for a in angles])

    def begin(self, offset):
        self.offset = np.array(offset, float)
        self.world = self.r.copy()
        self.locals = self.rest.copy()

    def pos(self, i):
        if i == 0:
            return self.offset
        j = self.parents[i]
        return self.pos(j) + self.world[j] @ (self.r[j].T @ (self.p[i] - self.p[j]))

    def set(self, i, world):
        self.world[i] = world
        self.locals[i] = self.world[self.parents[i]].T @ world if i else world
        for k in range(i+1, len(self.world)):
            self.world[k] = self.world[self.parents[k]] @ self.locals[k]

    def solve(self, chain, target, pole):
        i, j, k = chain
        root = self.pos(i)
        ab = self.p[j]-self.p[i]
        bc = self.p[k]-self.p[j]
        a, b = np.linalg.norm(ab), np.linalg.norm(bc)
        line = np.array(target, float)-root
        d = np.linalg.norm(line)
        axis = line / max(d, .001)
        d = min(max(d, abs(a-b)+.1), a+b-.1)
        along = (a*a-b*b+d*d)/(2*d)
        side = pole-axis*(axis@pole)
        mid = axis*along + side/max(.001, np.linalg.norm(side))*np.sqrt(max(0.,a*a-along*along))
        for node, before, after in ((i, ab, mid), (j, bc, axis*d-mid)):
            self.set(node, motion.turn_to(before, after) @ self.r[node])
        return np.linalg.norm(self.pos(k)-target)

    def pack(self, bounds=(-400,400,-1150,90,-480,510)):
        angles = np.array([motion.angles_of(m) for m in self.locals])
        assert np.isfinite(angles).all()
        x, y, z = (np.rint(angles*1024/360).astype(int) & 1023).T
        return struct.pack('<10h', *bounds, *np.rint(self.offset).astype(int), len(angles)) + (
            (x << 20) | (y << 10) | z).astype('<u4').tobytes()


def idle_map():
    from itemcheck import town_npcs
    idle = {}
    for fields in town_npcs().values():
        if 'object' in fields and 'idle' in fields:
            idle.setdefault(int(fields['object'][0]), int(fields['idle'][0]))
    idle[76] = 7  # standing monk
    return idle


def fighters(bank, data, joint_map):
    """Reusable guard, forward shuffle and three counters for every Home rig."""
    import math
    idle = idle_map()
    for rig, joint in sorted(joint_map.items()):
        sk = Skeleton(data, rig, idle[rig])
        p = sk.p
        head = joint[13]
        scale = min(1.24, max(.86, -p[head, 1]/735.))
        torso = sk.parents[joint[7]]
        while torso > 0 and torso != sk.parents[joint[10]]:
            torso = sk.parents[torso]

        def key(breathe=0., step=0., hand=0, pull=0., hit=0., hook=False, low=False, lift=False, sweep=False):
            twist = hand * (24*pull - (46 if hook else 32)*hit)
            offset = sk.root + scale*np.array([8*breathe-16*hand*hit, 38+4*breathe+11*pull+15*low*hit,
                                               10+44*hit-12*pull])
            if lift:
                offset[1] += scale*(53*pull-19*hit)
                offset[2] += scale*30*hit
            if sweep:
                offset[0] -= 40*hand*scale*pull
                twist += hand*(21*pull-23*hit)
            sk.begin(offset)
            sk.set(0, rotation((-3, -6+twist*.38, 0)) @ sk.r[0])
            if torso > 0:
                sk.set(torso, rotation((-8-9*hit-10*hit*low, -14+twist, -5*hand*hit)) @ sk.r[torso])
            sk.set(head, rotation((-6, twist*.16, 0)) @ sk.r[head])
            for start in (1, 4):
                i,j,k = joint[start:start+3]
                side = 1 if p[i,0] > sk.root[0] else -1
                goal = [side*110*scale, p[k,1]-max(0.,side*step)*45, (side*68+side*step*81)*scale]
                sk.solve((i,j,k), goal, [side*.26, 0, 1.])
                sk.set(k, rotation((0,side*11,0)))
            for start in (7,10):
                i,j,k = joint[start:start+3]
                side = 1 if p[i,0] > sk.root[0] else -1
                reach = np.linalg.norm(p[j]-p[i])+np.linalg.norm(p[k]-p[j])
                shoulder = sk.pos(i)
                goal = shoulder + reach*np.array([-.055*side, -.105 + .04*breathe, .54])
                if side == hand:
                    goal += reach*np.array([side*(.33 if hook else .11),.18,-.18])*pull
                    aim = [(-51 if hook else 18)*side, -514 if low else -678, 291 if hook else 317]
                    if lift:
                        goal += reach*np.array([0,.53,-.13])*pull
                        aim = [12*side,-725,257]
                    if sweep:
                        goal += reach*np.array([side*.38,-.11,0])*pull
                        aim = [-88*side,-602,282]
                    goal = (1-hit)*goal + hit*np.array(aim)
                sk.solve((i,j,k), goal, [side*(.55+1.1*hook*hit), 1., -.23])
            return sk.pack()

        bank.add(rig, 'spar.guard', (key(math.sin(math.tau*t/36)) for t in range(36)), loop=True)
        bank.add(rig, 'spar.advance', (key(.4*math.cos(math.tau*t/9), math.sin(math.tau*t/18))
                                        for t in range(18)), loop=True)
        for name, hand, contact, total in [('jab',-1,8,17),('cross',1,10,21),('hook',-1,12,24),
                                           ('uppercut',1,11,23),('swing',1,14,28)]:
            keys = []
            for tick in range(total):
                extension = smooth((tick-contact+5)/5)
                pull = smooth(tick/(contact-5)) - extension
                hit = extension * (1-smooth((tick-contact-1)/(total-contact-2)))
                keys.append(key(hand=hand,pull=pull,hit=hit,hook=name in ('hook','swing'),low=name=='cross',
                                lift=name=='uppercut',sweep=name=='swing'))
            assert keys[0] == keys[-1]
            bank.add(rig, 'spar.'+name, keys, contact=contact)
