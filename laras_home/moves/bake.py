"""Choose one SOMA take per action, retarget it, close cycles and write LMV1.
Usage: bake.py TAKES OUT --viewer view_moves.exe [--fixture BOARD | --retakes TAKES2]
"""
import argparse
import ast
import json
from pathlib import Path
import struct
import subprocess
import sys
import zlib

import numpy as np
from numpy.linalg import norm
from scipy.spatial.transform import Rotation, Slerp
from scipy.ndimage import gaussian_filter1d
from jobs import TIPS, write

HOME = Path(__file__).resolve().parents[1]
NAMES = json.loads((HOME/'motions/soma77.json').read_text())
ROLES = ('Hips LeftLeg LeftShin LeftFoot RightLeg RightShin RightFoot Chest RightArm RightForeArm '
         'RightHand LeftArm LeftForeArm LeftHand Head').split()
UP = [-1, 0, 1, 2, 0, 4, 5, 0, 7, 8, 9, 7, 11, 12, 7]
C = np.diag([-1., -1., 1.])
SCALE = 434.
ENDS = [13, 10, 3, 6]


def tree():
    # The offline TR1 fixture. Gameplay reads the level's tree.
    code = (HOME/'vehicles/build_vehicles.py').read_text(encoding='utf8')
    node = next(a for a in ast.parse(code).body if isinstance(a, ast.AnnAssign) and a.target.id == 'LARA_TREE')
    return np.vstack((np.zeros(3), np.array(ast.literal_eval(node.value)).reshape(-1, 4)[:, 1:]))


def fixture(board, take, folder, cid, meta, variant):
    # Deliberately synthetic: interpolate the constraint carriers on the seed take.
    # The extra candidates have a progressively delayed clock and registration error.
    sys.path.insert(0, str(board))
    import common
    r = common.load_soma77_ref()
    items = json.loads((folder/(cid+'.json')).read_text())
    frames = {}
    for row in items[1:]:
        for f, a, p in zip(row['frame_indices'], row['local_joints_rot'], row['root_positions']):
            frames[f] = (common.axis_angle_to_mat(a), p)
    times = sorted(frames)
    n = round(meta['seconds']*30)
    t = np.clip(np.arange(n)-variant, times[0], times[-1])
    rot, roots = map(np.array, zip(*(frames[i] for i in times)))
    if len(times) == 1:
        local = np.repeat(rot, n, axis=0)
    else:
        local = np.stack([Slerp(times, Rotation.from_matrix(q))(t).as_matrix() for q in rot.swapaxes(0, 1)], axis=1)
    # Each end-effector row says nothing about the unconstrained limbs.
    # Interpolate only a limb's own keys over a missed support.
    for row in items[1:]:
        idx = NAMES.index(row['type'].title().replace('-', ''))
        ff = row['frame_indices']
        for k in (idx, r['parents'][idx], r['parents'][r['parents'][idx]]):
            values = np.array([frames[i][0][k] for i in ff])
            local[:, k] = (Slerp(ff, Rotation.from_matrix(values))(np.clip(t, ff[0], ff[-1])).as_matrix()
                           if len(ff) > 1 else values[0])
    root = np.stack([np.interp(t, times, a) for a in roots.T], axis=1)
    root[:, 2] += variant * .025
    p, g = map(np.array, zip(*(common.soma77_fk(l, x, r) for l, x in zip(local, root))))
    take.parent.mkdir(parents=True, exist_ok=True)
    np.savez(take, posed_joints=p.astype('f'), global_rot_mats=g.astype('f'))


def normalize(q):
    return q/np.maximum(norm(q, axis=-1, keepdims=True), 1e-10)


def angle(a, b):
    return np.degrees(2*np.arccos(np.clip(abs((a*b).sum(-1)), 0, 1)))


def retarget(p, g, bones):
    # motion.py's C G C A in actor axes. Preserve the absolute turn of a hanging
    # or inverted take. Its first frame is not a standing reference.
    w = C @ g[:, [NAMES.index(j) for j in ROLES]] @ C
    for k, name in enumerate(ROLES):
        if name.endswith(('Arm', 'Hand')):
            w[:, k] = w[:, k] @ Rotation.from_euler('z', 90 if name.startswith('Left') else -90, degrees=True).as_matrix()
    at = np.empty_like(w[..., 0])
    at[:, 0] = (p[:, 0] @ C)*SCALE
    for k in range(1, 15):
        at[:, k] = at[:, UP[k]] + w[:, UP[k]] @ bones[k]
    tips = at[:, ENDS].copy()
    tips[:, :2] += w[:, ENDS[:2]][..., 1]*33.8  # board grip in hand space
    tips[:, 2:] += w[:, ENDS[2:]] @ np.array([0., 8., 32.])  # ball of the boot
    q = Rotation.from_matrix(w.reshape(-1, 3, 3)).as_quat().reshape(len(w), 15, 4)
    q[1:] *= np.cumprod(np.where((q[:-1]*q[1:]).sum(-1, keepdims=True) < 0, -1, 1), axis=0)
    return q, at, tips


def close(q):
    # Meet in the middle across the wrap. Include the duplicate endpoint so
    # phase one is exactly phase zero even for a caller-controlled step.
    n = min(8, len(q)//3)
    sign = np.where((q[0]*q[-1]).sum(-1, keepdims=True) < 0, -1., 1.)
    mid = normalize(q[0]+sign*q[-1])
    tangent = ((q[1]-q[0])+sign*(q[-1]-q[-2]))*.5
    for end, s in ((q, 1.), (q[::-1], sign)):
        for i in range(n):
            u = i/n
            t = u*u*(3-2*u)
            target = normalize(mid + tangent*(i if end is q else -i))
            end[i] = normalize(end[i]*t+s*target*(1-t))
    return q


def analyse(path, m, bones):
    with np.load(path, allow_pickle=False) as z:
        p, g = (z[key].astype(float) for key in ('posed_joints', 'global_rot_mats'))
    count = len(p)
    if (not 8 <= count <= 600 or p.shape != (count, 77, 3) or g.shape != (count, 77, 3, 3)
            or not np.isfinite(p).all() or not np.isfinite(g).all() or abs(p).max() > 50
            or np.max(abs(g.swapaxes(-1, -2) @ g - np.eye(3))) > .02 or np.min(np.linalg.det(g)) < .98):
        raise ValueError('bad 30 Hz SOMA77 take')
    q, at, tips = retarget(p, g, bones)
    target = p[:, [NAMES.index(j) for j in TIPS]]
    velocity = norm(np.gradient(target, axis=0), axis=2)*30
    # Feet and hands can be still in the air. Require agreement with the
    # surface, or proximity in time and space to a constrained grip.
    support = np.zeros((count, 4), bool)
    error, timing = [], []
    for i, f, x, y, z, _ in m['marks']:
        f = min(f, count-1)
        misses = norm(target[:, i]-[x, y, z], axis=1)
        window = abs(np.arange(count)-f)
        best = int((misses+window*.006).argmin())
        timing.append(window[best])
        error.append(misses[f]*SCALE)
        support[:, i] |= (misses < .09) & (window < 15)
    wall = m['wall']*SCALE
    through = contact = 0.
    if wall:
        valid = np.ones(count, bool)
        if m['name'] in ('Mantle', 'OverEave', 'TurnIn', 'TurnOut'):
            valid[count//3:] = False  # finite edge, no infinite wall beyond it
        ends = np.arange(2, 4) if m['rope'] else np.arange(2 if 'Ledge' in m['name'] else 4)
        gap = wall-tips[:, :, 2]
        support[:, ends] |= (abs(gap[:, ends]) < 28) & valid[:, None]
        through = max(0., at[valid, :, 2].max()-wall, -gap[valid].min())
        held = support & valid[:, None]
        if m['rope']:
            held[:, :2] = False
        if m['name'] in ('Mantle', 'OverEave'):
            held[:, 2:] = False
        contact = abs(gap[held]).mean() if held.any() else wall
    # On a moving line, grip speed is relative to the line. The hips
    # supply the common translation, hand-over-hand climbs stay in world space.
    if m['name'] in ('SlideLine', 'RopeSwing', 'WallRunL', 'WallRunR', 'WallPush'):
        relative = target[:, :2]-p[:, :1]
        velocity[:, :2] = norm(np.gradient(relative, axis=0), axis=2)*30
        for i in (0, 1):
            support[:, i] |= norm(relative[:, i]-np.median(relative[:, i], axis=0), axis=1) < .09
    slow = (velocity < .24) & support
    slow &= np.vstack([slow[:1], slow[:-1]]) | np.vstack([slow[1:], slow[-1:]])
    mask = (slow @ np.array([1, 2, 4, 8])).astype('u1')
    speed = angle(q[1:], q[:-1])
    symmetry = abs(velocity[:, ::2].mean(0)-velocity[:, 1::2].mean(0)).mean()
    metrics = dict(mark=np.mean(error), surface=contact, penetration=through, symmetry=symmetry,
                   jitter=abs(np.diff(speed, axis=0)).mean(), peak=speed.max(),
                   seam=angle(q[0], q[-1]).mean() if m['loop'] else 0.,
                   time=abs(count-round(m['seconds']*30))+np.mean(timing))
    score = (metrics['mark'] + contact + 4*through + 8*symmetry + 6*metrics['jitter']
             + max(0, metrics['peak']-20)*2 + 2*metrics['seam'] + 3*metrics['time'])
    # Reject a smooth walk in place of a roll, or a stationary gun on
    # firing. Measure the action before filtering, in the source skeleton.
    hips = p[:, 0]
    rel = target[:, :2]-hips[:, None, :]
    reach = np.ptp(rel, axis=0).max()
    rise = np.ptp(hips[:, 1])
    heading = np.unwrap(np.arctan2(g[:, 0, 0, 2], g[:, 0, 2, 2]))
    turn = np.degrees(heading[-1]-heading[0])
    head = (p[:, NAMES.index('Head'), 1]-hips[:, 1]).min()
    action = m['name']
    penalty = 0.
    if action == 'Land':
        penalty = 1000*max(0., head+.25)
    if action == 'FireHook':
        penalty = 450*max(0., .13-reach)
    if action in ('FlyUp', 'FlyDown', 'Catch'):
        penalty = 180*(max(0., .43-rise)+max(0., .85-reach))
    if action == 'WallRest':
        penalty = 350*max(0., .27-reach)
    if action in ('TurnIn', 'TurnOut'):
        desired = m['dir'][0]*(90 if action == 'TurnOut' else -90)
        penalty = abs(turn-desired)*2
    score += penalty
    metrics.update(heading=turn, vertical=rise, action=penalty)
    q = normalize(gaussian_filter1d(q, .75, axis=0, mode='nearest'))
    if m['loop']:
        q = close(q)
        mask[-1] = mask[0]
    # wxyz, absolute joint orientations. Root travel is for inspection only.
    frames = np.zeros(count, dtype=[('q', '<i2', (15, 4)), ('root', '<i2', 3), ('mask', 'u1'), ('pad', 'u1')])
    frames['q'] = np.rint(q[:, :, [3, 0, 1, 2]]*32767)
    frames['root'] = np.rint(at[:, 0])
    frames['mask'] = mask
    metrics.update(score=score, closed=angle(q[0], q[-1]).max() if m['loop'] else 0.)
    return {k: round(float(v), 5) for k, v in metrics.items()}, frames


def bake(a):
    a.out.mkdir(exist_ok=True, parents=True)
    bones = tree()
    selected, report = {}, {}
    for file in sorted(a.takes.glob('*/motion.json')):
        primary = json.loads(file.read_text(encoding='utf8'))
        replacements = {}
        if a.retakes:
            alternate = a.retakes/file.parent.name/file.name
            replacements = json.loads(alternate.read_text(encoding='utf8'))
            extra = replacements['moves'].keys()-primary['moves'].keys()
            if extra:
                raise ValueError(f'unknown replacements in {alternate}: {extra}')
        for name in primary['moves']:
            retry = name in replacements.get('moves', {})
            job = replacements if retry else primary
            folder = alternate.parent if retry else file.parent
            m = job['moves'][name]
            results, best = {}, None
            for key, spec in job['clips'].items():
                if spec['constraints'] != name+'.json':
                    continue
                if a.fixture:
                    if not key.endswith('_s0') and name != 'up':
                        continue
                    path = a.out/'mock'/folder.name/(key+'_0.npz')
                    fixture(a.fixture, path, folder, name, m, int(key[-1]))
                else:
                    path = folder/'raw'/(key+'_0.npz')
                try:
                    row, frames = analyse(path, m, bones)
                except (OSError, KeyError, ValueError) as exc:
                    results[key] = dict(rejected=str(exc))
                    continue
                results[key] = row
                if best is None or row['score'] < best[0]:
                    best = row['score'], key, frames
            if not best:
                raise ValueError(f'no valid takes for {name}: {results}')
            _, key, frames = best
            report[name] = dict(winner=key, seed=job['clips'][key]['seed'], results=results)
            if retry:
                report[name]['source'] = 'retakes'
            head = struct.pack('<BbbBHH24s', m['move'], *m['dir'], m['loop']+2*m['rope'],
                               len(frames), round(m['wall']*SCALE), name.encode())
            selected[name] = head, frames
    blocks = []
    for name, (head, frames) in selected.items():
        # For suspended actions no generated gait goes into the bank. Only
        # breathing and gaze from the measured wall rest accompany the solver.
        # Both batches of brace and kick_off lost support. Retain their
        # durations and flags for the controller, discard the limb tracks.
        if name in ('pump', 'cross', 'release', 'run_left', 'run_right', 'brace', 'kick_off'):
            ref = selected['read'][1]
            t = np.linspace(0, len(ref)-1, len(frames))
            frames['q'] = ref['q'][np.rint(t).astype(int)]
            frames['mask'] = 0
            frames['root'] = 0
            report[name]['driver'] = 'pendulum'
            report[name]['unused_candidate'] = report[name].pop('winner')
            report[name]['breath'] = report['read']['winner']
        blocks.append(head+frames.tobytes())
    body = b''.join(blocks)
    if not blocks or len(body)+12 >= 3000000:
        raise ValueError('empty or oversized bank')
    name = 'fixture.bin' if a.fixture else 'lara_moves.bin'
    path = a.out/name
    source = a.out/'before_limits.lmv'
    source.write_bytes(struct.pack('<4sII', b'LMV1', len(blocks), zlib.adler32(body))+body)
    write(a.out/'scores.json', report)
    print(name, len(blocks), 'clips', len(body)+12, 'bytes')
    subprocess.run([a.viewer, source, a.out, 'fixture' if a.fixture else 'takes', '--bake', path], check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('takes', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--viewer', type=Path, required=True)
    source = parser.add_mutually_exclusive_group()
    source.add_argument('--fixture', type=Path)
    source.add_argument('--retakes', type=Path)
    bake(parser.parse_args())
