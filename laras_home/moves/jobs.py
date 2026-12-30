"""Write gen.py jobs. Only end effectors are constrained, never whole poses.
The anchor rotations come from an upright Kimodo take and the board IK solver.
"""
import argparse
import json
from pathlib import Path
import sys

import numpy as np
from numpy.linalg import norm

MOVES = """None WallIdle WallMove WallLunge WallSlip WallRest TurnOut TurnIn Mantle OverEave LeapOff Catch
LedgeIdle LedgeMove AimHook FireHook RopeHang RopeClimb RopeDown RopeSwing RopeLeap WallRunL WallRunR
WallStand WallPush SlideLine FlyUp FlyDown Land""".split()
TIPS = ['LeftHand', 'RightHand', 'LeftFoot', 'RightFoot']
KINDS = ['left-hand', 'right-hand', 'left-foot', 'right-foot']
SIDES = ['left', 'right']
LOOPS = set('WallIdle WallMove WallRest LedgeIdle LedgeMove AimHook RopeHang RopeClimb RopeDown RopeSwing WallRunL WallRunR WallStand SlideLine'.split())


def programme():
    yield 'WallIdle', 'read', 2.4, 'holds still on a vertical brick wall, looking up for the next grip'
    for dx, dy, name in [(0, 1, 'up'), (1, 1, 'up_right'), (1, 0, 'right'), (1, -1, 'down_right'),
                         (0, -1, 'down'), (-1, -1, 'down_left'), (-1, 0, 'left'), (-1, 1, 'up_left')]:
        yield 'WallMove', name, 1.6, ('climbs ' + name.replace('_', ' and to the ') +
            ' on a vertical wall, alternating one hand and the opposite foot, then the other pair'), dx, dy
    for d, side in zip((-1, 1), SIDES):
        yield 'WallLunge', 'spring_'+side, 1.4, f'coils low on a wall, drives upward off both toes and snatches a high grip with her {side} hand', d, 1
        yield 'TurnOut', 'around_'+side, 1.8, f'traverses {side} around the outside corner of a stone wall, looking around before moving her hips', d, 0
        yield 'TurnIn', 'inside_'+side, 1.8, f'climbs {side} across an inside corner, bridging between the two walls with her boots', d, 0
        yield 'LedgeMove', 'traverse_'+side, 1.6, f'hangs from a narrow horizontal ledge and shimmies {side}, leading then matching hands, legs dangling', d, 0
    yield 'WallSlip', 'skid', 1.3, 'loses one foothold on a steep wall, slides a short way and arrests the slide with both hands'
    yield 'WallRest', 'recover', 3., 'rests against the wall on both toes and one straight arm, shakes out her right hand and gets her breath'
    yield 'Mantle', 'mantle', 2.2, 'pulls herself over a low parapet, presses down on her palms and steps up to stand in balance'
    yield 'OverEave', 'eave', 2.5, 'reaches out from under an overhang, catches its lip, swings her knees up and pulls herself onto the roof'
    yield 'LeapOff', 'reverse', 1.6, 'springs backwards away from a wall, turning in the air to face away as she reaches out'
    yield 'Catch', 'brake', 1.2, 'drops onto a high ledge grip with both hands, absorbs the load in her shoulders as her legs swing through'
    yield 'LedgeIdle', 'hang', 2., 'hangs by both hands from a narrow stone ledge, steadying her dangling legs'
    yield 'AimHook', 'sight', 2., 'stands braced and sights along a heavy brass line thrower carried in both hands at shoulder level'
    yield 'FireHook', 'kick', 1.1, 'fires a heavy two handed line thrower, takes a sharp kick at the shoulder then settles her aim'
    yield 'RopeHang', 'cross', 2., 'hangs on a vertical rope with hands stacked overhead, crossing her ankles around the rope'
    yield 'RopeClimb', 'haul', 1.8, 'climbs a vertical rope hand over hand, tucking her knees and pinching it between her boots'
    yield 'RopeDown', 'lower', 1.8, 'lowers herself hand over hand on a vertical rope, braking between her boots'
    yield 'RopeSwing', 'pump', 2.4, 'swings forward and back on a hanging rope, sweeping long legs up ahead then folding her knees behind'
    yield 'RopeLeap', 'release', 1.5, 'releases an overhead rope at the top of a forward swing and reaches forward into open space'
    for d, side in zip((-1, 1), SIDES):
        yield 'WallRun'+side[0].upper(), 'run_'+side, 1.2, f'runs sideways to her {side} along a vertical wall suspended from a rope, alternating boot contacts', d, 0
    yield 'WallStand', 'brace', 1.8, 'leans back hanging from a rope with both boots braced against a wall and knees bent'
    yield 'WallPush', 'kick_off', 1.2, 'bends both knees against a wall, pushes off hard with both feet and swings away on a rope'
    yield 'SlideLine', 'glide', 2., 'slides swiftly down a zip line gripping a bar overhead with both hands, knees tucked'
    yield 'FlyUp', 'rise', 1.1, 'flies upwards from a running leap, reaching high with one hand and bringing the opposite knee up'
    yield 'FlyDown', 'drop', 1.1, 'descends through the air from a leap with arms lifted for balance and both feet coming underneath'
    yield 'Land', 'roll', 2., 'lands from a long forward swing, folds into a diagonal shoulder roll and comes up on her feet'


def write(path, data):
    path.write_text(json.dumps(data, indent=2, allow_nan=False)+'\n', encoding='utf8', newline='')


class Marks:
    def __init__(self, board):
        self.ref = r = common.load_soma77_ref()
        self.ix = ix = r['ix']
        self.seed = next(iter(sorted((board/'jobs/stage1_seeds/raw').glob('*stand*0.npz'))))
        with np.load(self.seed) as take:
            joints = take['posed_joints']
            # Most upright instant, both feet level.
            self.frame = int(np.argmin(norm((joints[:, ix['Head']]-joints[:, 0])[:, [0, 2]], axis=1)
                          + abs(joints[:, ix['LeftFoot'], 1]-joints[:, ix['RightFoot'], 1])))
            self.rot = constraints._align_pose_to_heading(joints[self.frame], take['local_rot_mats'][self.frame], ix, 0.)[1]
        n = lambda j: r['neutral'][ix['Left'+j]]
        self.stand = common.soma77_fk(self.rot, np.zeros(3), r)[0]
        self.height = -min(self.stand[ix[s+'ToeEnd'], 1] for s in ('Left', 'Right'))
        self.width = n('Arm')[0]-r['neutral'][ix['RightArm'], 0]
        self.arm = norm(n('ForeArm')-n('Arm'))+norm(n('Hand')-n('ForeArm'))
        self.leg = norm(n('Shin')-n('Leg'))+norm(n('Foot')-n('Shin'))
        self.toe = n('ToeEnd')[2]-n('Foot')[2]
        self.palm = norm(n('HandMiddle2')-n('Hand'))
        self.wall = self.width
        self.shoulder = n('Arm')[1]
        self.step = min(self.arm-self.palm, self.width+self.palm)

    def solve(self, root, targets):
        local = self.rot.copy()
        for i, goal in targets.items():
            side = 'Right' if i % 2 else 'Left'
            limb = ('Leg', 'Shin', 'Foot') if i >= 2 else ('Arm', 'ForeArm', 'Hand')
            chain = tuple(side+x for x in limb)
            pole = np.array([(-1)**i, -1 if i < 2 else 1, -1 if i < 2 else 0])
            if norm(goal-root-self.stand[self.ix[TIPS[i]]]) > 1e-6:
                local = common.solve_soma77_2bone_ee(local, root, self.ref, chain, goal, pole, i >= 2)
        return local

    def plan(self, move, seconds, dx, dy):
        ledge = move in ('LedgeIdle', 'LedgeMove', 'Catch', 'Mantle', 'OverEave')
        rope = move.startswith('Rope') or move in ('WallRunL', 'WallRunR', 'WallStand', 'WallPush')
        line = move == 'SlideLine'
        floor = move in ('AimHook', 'FireHook', 'Land', 'FlyUp', 'FlyDown')
        face = not (rope or line or floor)
        run = move in ('WallRunL', 'WallRunR')
        gait = move in ('WallMove', 'LedgeMove', 'RopeClimb', 'RopeDown') or run
        travel = np.array([-dx, dy, 0.], float) if gait else np.zeros(3)
        if move in ('RopeClimb', 'RopeDown'):
            travel[1] = 1 if move == 'RopeClimb' else -1
        travel *= self.step/max(norm(travel), 1.) * (2 if run else 1)
        base = np.array([0., self.height+max(0., -travel[1]), 0.])
        brace = run or move in ('WallStand', 'WallPush')
        depth = self.leg-self.palm if brace else self.wall
        if move == 'WallSlip':
            travel[1] = -self.palm
        if move == 'WallLunge':
            travel[1] = self.arm
        if move in ('TurnIn', 'TurnOut'):
            travel[0] = -dx*self.width
        if move in ('Mantle', 'OverEave'):
            travel[1:] = [self.height+self.shoulder+self.arm/2, depth+self.toe]
        if move in ('LeapOff', 'WallPush'):
            travel[2] = -self.height
        if move in ('RopeLeap', 'Land', 'SlideLine'):
            travel[2] = self.height
        if move == 'RopeSwing':
            travel[2] = self.arm
        last = round(30*seconds)-1
        rows, marks = [], []
        for t in np.linspace(0, 1, 5 if gait or move == 'RopeSwing' else 3):
            f = round(t*last)
            root = base + travel*(np.sin(2*np.pi*t) if move == 'RopeSwing' else t)
            if move in ('LeapOff', 'TurnIn', 'TurnOut') and t > 0:
                continue  # let the model turn
            if move in ('Land', 'FlyDown') and t < 1 or move == 'FlyUp' and t > 0:
                continue
            if move in ('Mantle', 'OverEave', 'WallLunge', 'WallPush', 'RopeLeap') and t == .5:
                continue
            if move == 'Catch' and t == 0:
                continue
            rows.append((f, root))
            goals = {}
            for i in range(4):
                side = (-1)**i
                hand = i < 2
                # Stance spans straddle each half-step, diagonal limbs share a support.
                pair = (i % 2) ^ int(not hand) ^ int(dx > 0)
                step = (np.floor(t+(.75 if pair else .25)) + (-.25 if pair else .25))
                delta = travel*(step-t) if gait else 0.
                if gait and not (run and hand) and abs(step-t) > .4:
                    continue
                if hand and move in ('AimHook', 'FireHook'):
                    if move == 'FireHook' and t == .5:
                        continue
                    # Rear and front supports along the line of sight.
                    goal = [side*self.palm/2, self.shoulder-i*self.palm/2, self.arm-(1+2*i)*self.palm]
                elif not hand and move == 'RopeHang':
                    goal = [-side*self.palm/2, -self.leg+self.palm, self.toe+side*self.palm/2]
                elif floor or (t == 1 and move in ('Mantle', 'OverEave')):
                    if hand:
                        continue
                    goal = self.stand[self.ix[TIPS[i]]]
                elif move == 'WallPush' and t > 0 and not hand or move == 'RopeLeap' and t > 0:
                    continue
                elif hand and (rope or line):
                    x = self.width/2 if line else self.palm/2
                    y = self.shoulder+self.arm-self.palm*(1 if line else ((3 if gait and not run else 2)-side/2))
                    goal = [side*x, y, self.toe] + np.asarray(delta if move in ('RopeClimb', 'RopeDown') else np.zeros(3))
                elif hand:
                    if move == 'WallRest' and i == 1 and t == .5:
                        continue
                    if move == 'WallLunge' and t == 1 and i != int(dx > 0):
                        continue
                    high = self.shoulder + (self.arm-self.toe if ledge else self.palm*2)
                    goal = np.array([side*self.width/2, high, depth-self.palm/2+(self.palm if move == 'OverEave' else 0)])+delta
                else:
                    if ledge or rope and not brace or line or move == 'WallLunge' and t > 0:
                        continue
                    goal = np.array([side*self.width/2, -self.arm if not brace else -self.palm, depth-self.toe])+delta
                goals[i] = root + goal
            local = self.solve(root, goals)
            actual, _ = common.soma77_fk(local, root, self.ref)
            aa = common.mat_to_axis_angle(local).round(7).tolist()
            for i, goal in goals.items():
                hit = actual[self.ix[TIPS[i]]]
                marks.append((i, f, root, aa, hit, norm(hit-goal)))
        items = [dict(type='root2d', frame_indices=[f for f, _ in rows],
                      smooth_root_2d=[p[[0, 2]].round(6).tolist() for _, p in rows],
                      global_root_heading=[constraints._heading_vec(0.) for _ in rows])]
        for i, name in enumerate(KINDS):
            contacts = [m for m in marks if m[0] == i]
            if contacts:
                items.append(dict(type=name, frame_indices=[m[1] for m in contacts],
                                  root_positions=[m[2].round(6).tolist() for m in contacts],
                                  local_joints_rot=[m[3] for m in contacts]))
        meta = dict(wall=float(depth) if face or brace else 0., rope=rope or line,
                    marks=[[i, f, *p.round(6), round(err, 6)] for i, f, _, _, p, err in marks])
        return items, meta


def make(board, out):
    m = Marks(board)
    write(out/'measure.json', dict(source=m.seed.relative_to(board).as_posix(), frame=m.frame,
          metres={k: v for k, v in vars(m).items() if isinstance(v, float)}))
    batches = {}
    for k, (move, name, seconds, action, *direction) in enumerate(programme()):
        dx, dy = direction or (0, 0)
        folder = out/('wall' if MOVES.index(move) < 14 else 'rope' if 16 <= MOVES.index(move) <= 25 else 'flight')
        folder.mkdir(exist_ok=True)
        items, meta = m.plan(move, seconds, dx, dy)
        path = name+'.json'
        write(folder/path, items)
        prompt = 'An athletic woman '+action+'. Strong, quick and economical, shoulders upright.'
        req = batches.setdefault(folder, dict(clips={}, moves={}))
        req['moves'][name] = dict(move=MOVES.index(move), name=move, dir=[dx, dy], loop=move in LOOPS,
                                  seconds=seconds, **meta)
        for n in range(6):
            req['clips'][f'{name}_s{n}'] = dict(prompt=prompt, seconds=seconds, constraints=path,
                 seed=191100+6*k+n, num_samples=1, post_processing=move in ('AimHook', 'FireHook', 'Land'))
    for folder, req in batches.items():
        write(folder/'motion.json', req)
        print(folder.name, len(req['moves']), 'clips', len(req['clips']), 'seeds')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('board', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    sys.path.insert(0, str(args.board))
    import common, constraints
    args.out.mkdir(exist_ok=True, parents=True)
    make(args.board, args.out)
