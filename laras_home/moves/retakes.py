"""Second pass. Derive end-effector constraints from surfaces, in SOMA metres."""
import argparse
import json
from pathlib import Path
import sys

import numpy as np
import jobs

WORDS = {
    'read': 'holds completely still on a steep climbing wall. Four points stay planted while she slowly looks up and breathes.',
    'recover': 'hangs from a straight left arm on a rock face, both feet secure. She drops the right hand to her hip, shakes it loose and replaces it.',
    'brake': 'is already in midair reaching forward. She drops, grabs a high stone rim with both hands at once, stretches under the load and hangs.',
    'mantle': 'hangs by both hands, pulls her chest to the stone rim, pushes down on it with both palms and climbs onto the platform, one knee leading.',
    'eave': 'hangs under an overhanging roof, swings out to seize its outer lip with both hands, pulls her chest up to it, hooks a knee and climbs onto the roof.',
    'brace': 'is suspended by a taut rope held overhead. She leans back with both feet planted high and apart on the wall, knees bent. She holds this position.',
    'kick_off': 'hangs from a rope with both hands together overhead. Both legs push hard against the wall at once. She swings away without releasing the rope.',
    'drop': 'starts high in midair, knees tucked and arms spread wide. She falls forward and down, extends both feet and touches down softly.',
}
for side, turn in [('left', 'right'), ('right', 'left')]:
    WORDS['around_'+side] = (f'climbs sideways to her {side} around a projecting stone corner. She reaches onto the next face, '
                             f'turns a quarter turn to her {turn} and clings to the new wall with hands and feet.')
    WORDS['inside_'+side] = (f'bridges across an inside climbing corner to her {side}, one boot on each wall. '
                             f'She turns a quarter turn to her {side} and settles on the adjoining face.')


def plan(r, name, meta):
    last = round(meta['seconds']*30)-1
    track, contacts, marks = [], [[] for _ in range(4)], []
    w, h, a, p, toe, sh = r.width, r.height, r.arm, r.palm, r.toe, r.shoulder
    d = meta['wall']

    def add(t, root, goals, yaw=0.):
        # Goals are offsets from the hip in world axes. Solve in the
        # original heading, then carry the constraint onto the next face.
        f, xyz = round(t*last), np.array(root, float)
        mat = jobs.common.rot_y_kimodo(yaw)
        local = r.solve(xyz, {i: xyz+mat.T@v for i, v in goals.items()})
        local[0] = mat@local[0]
        actual = jobs.common.soma77_fk(local, xyz, r.ref)[0]
        aa = jobs.common.mat_to_axis_angle(local).round(7).tolist()
        track.append((f, xyz[[0, 2]].round(6).tolist(), jobs.constraints._heading_vec(yaw)))
        for i, v in goals.items():
            hit = actual[r.ix[jobs.TIPS[i]]]
            contacts[i].append((f, xyz.round(6).tolist(), aa))
            marks.append([i, f, *hit.round(6), round(np.linalg.norm(hit-xyz-v), 6)])

    stance = {i: np.array([(-1)**i*w/2, sh+2*p if i < 2 else -a, d-(p/2 if i < 2 else toe)])
              for i in range(4)}
    if name.startswith(('around_', 'inside_')):
        sign = -meta['dir'][0]   # SOMA +X left
        outside = name.startswith('around_')
        angle = (-sign if outside else sign)*np.pi/2
        # Keep the pelvis one wall distance off the convex edge or
        # at the intersection of the two inset planes for a concave turn.
        add(0, [0, h, 0], stance)
        edge = np.array([sign*(w/2 if outside else d+w/2), h, d])
        centre = edge+np.array([sign*d, 0, -d])/np.sqrt(2) if outside else np.array([sign*w/2, h, 0])
        split = {}
        for i, v in stance.items():
            lead = (-1)**i == sign
            pad = p/2 if i < 2 else toe
            if outside:
                x, z = (pad, p/2) if lead else (-p/2, -pad)
            else:
                x, z = (-pad, -d-w/2) if lead else (-d-w/2, -pad)
            split[i] = edge+[sign*x, v[1], z]-centre
        add(.5, centre, split, angle/2)
        end = edge+[sign*d, 0, w/2] if outside else centre+[0, 0, -w/2]
        add(1, end, {i: jobs.common.rot_y_kimodo(angle)@v for i, v in stance.items()}, angle)
    elif name in ('read', 'recover'):
        stance[0][1] += p
        stance[1][1] -= p
        for t in np.linspace(0, 1, 7):
            goals = stance.copy()
            if name == 'recover' and .25 < t < .75:
                goals[1] = [-w/2-p, 0, p*(1 if t == .5 else 0)]
            add(t, [0, h, 0], goals)
    elif name in ('mantle', 'eave', 'brake'):
        high = sh+a-toe
        lip = h+high
        def hold(t, root, z):
            add(t, root, {i: np.array([(-1)**i*w/2, lip, z])-root for i in range(2)})
        if name == 'brake':
            add(0, [0, h+a, -w], {i: [(-1)**i*w/2, sh+p, a-p] for i in range(2)})
            for t, lift in ((.36, 2*p), (.55, 0), (.8, p), (1, 0)):
                hold(t, [0, h+lift, 0], d-p/2)
        else:
            if name == 'eave':
                hold(0, [0, h, 0], p)
                hold(.24, [0, h+p, -p], d-p/2)
            else:
                hold(0, [0, h, 0], d-p/2)
            hold(.4, [0, lip-sh, 0], d-p/2)
            hold(.6, [0, lip-p, d-toe], d-p/2)
            add(1, [0, lip+h, d+toe], {i: r.stand[r.ix[jobs.TIPS[i]]] for i in (2, 3)})
    elif name in ('brace', 'kick_off'):
        for t in np.linspace(0, 1, 6):
            away = max(0., (t-.2)/.8) if name == 'kick_off' else 0.
            goals = {i: [(-1)**i*p/2, sh+a-p*(2+i), toe] for i in range(2)}
            if not away:
                goals.update({i: [(-1)**i*w/2, -p, d-toe-p] for i in (2, 3)})
            add(t, [0, h+p*away**2, p-h*away], goals)
    elif name == 'drop':
        add(0, [0, h+r.leg, -a], {i: [(-1)**i*(w/2+a-p), sh+p, p] for i in (0, 1)})
        add(.55, [0, h+a, -w], {i: [(-1)**i*w/2, -a, toe] for i in (2, 3)})
        add(1, [0, h, 0], {i: r.stand[r.ix[jobs.TIPS[i]]] for i in (2, 3)})
    frames, pts, headings = zip(*track)
    items = [dict(type='root2d', frame_indices=frames, smooth_root_2d=pts, global_root_heading=headings)]
    for i, group in enumerate(contacts):
        if group:
            frames, roots, aa = zip(*group)
            items.append(dict(type=jobs.KINDS[i], frame_indices=frames, root_positions=roots, local_joints_rot=aa))
    meta['marks'] = marks
    return items


def make(board, src, out):
    sys.path.insert(0, str(board))
    import common, constraints
    jobs.common, jobs.constraints = common, constraints
    r = jobs.Marks(board)
    done = 0
    for file in sorted(src.glob('*/motion.json')):
        old = json.loads(file.read_text(encoding='utf8'))
        folder = out/file.parent.name
        folder.mkdir(parents=True, exist_ok=True)
        batch = dict(clips={}, moves={})
        for name, meta in old['moves'].items():
            if name not in WORDS:
                continue
            jobs.write(folder/(name+'.json'), plan(r, name, meta))
            batch['moves'][name] = meta
            print(name, 'max IK miss (m)', max(x[-1] for x in meta['marks']))
            for i in range(4):
                spec = old['clips'][name+'_s0'].copy()
                spec.update(prompt='An athletic woman '+WORDS[name], seed=219000+4*done+i)
                batch['clips'][f'{name}_s{i}'] = spec
            done += 1
        jobs.write(folder/'motion.json', batch)
    assert done == len(WORDS) <= 12
    (out/'RUN.sh').write_bytes((src/'RUN.sh').read_bytes())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('board', 'src', 'out'):
        parser.add_argument(key, type=Path)
    a = parser.parse_args()
    make(a.board, a.src, a.out)
