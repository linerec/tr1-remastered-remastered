"""Gestures from NVIDIA Kimodo for the home's people and for Lara.

  motions/<id>.json    one gesture: the turns of 15 joints of Kimodo's SOMA skeleton, 15 times a second (motions/NOTICE.md)
  motion.py import     makes one from a take (.npz) that motions/generate.py wrote
  motion.py sheet      pictures of the built gestures (classic meshes)
  add(E)               build_home.py: the gestures, as animations after the native ones of an object

The skeletons differ (77 joints against 15 stiff pieces), so a piece takes the turn of its joint, not its place:
  W = C G C' A        G: the joint's turn in the world (none in Kimodo's T pose); C: Kimodo's axes (y up, x to the
                      person's left) to the game's (y down, x to the right); A: the T pose's arm, out to the side, to the
                      game's, which hangs down at rest
The chest and the head keep the way the model itself holds them and take only the change since the clip's start. A
gesture of the arms (legs = 0) keeps the model's own standing legs, so the feet cannot slide; a jump (legs = 1) takes the
legs too and stands or leaves the ground as the clip's feet do. Both ends fade into the pose the model stands in.
A hand at the face is the exception to "the turn, not the place": Lara's arms are short and her head sits low, so the same
turns put the hand into her head. Near the head the hand goes where it was on Kimodo's head, and out of the face (at_head).
"""
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from npcanim import encode_frame, frame_at, matrices, meshes, posed, rotation

JOINTS = ['Hips', 'Chest', 'Head'] + [s + j for s in ('Left', 'Right') for j in
                                      ('Leg', 'Shin', 'Foot', 'Arm', 'ForeArm', 'Hand')]
RATE = 2                     # ticks (1/30 s) a key
FADE = (6, 10)               # ticks of the fade in and out
# object: (the idle it stands in, its gestures in the order of their numbers, after the object's own animations)
PEOPLE = {7: (6, ('wave', 'chat', 'cheer', 'present'))}
LARA = (103, ('shrug', 'think', 'facepalm', 'wave'))
LARA_NATIVE = 162            # her animations in GYM.PDP; hers come after them, so their numbers do not move
C = np.diag([-1., -1., 1.])


def load(name):
    return json.load(open(os.path.join(HERE, 'motions', name + '.json'), encoding='utf-8'))


def from_quat(q):
    x, y, z, w = np.asarray(q, float) / np.linalg.norm(q)
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def to_quat(R):
    w = math.sqrt(max(0, 1 + R[0, 0] + R[1, 1] + R[2, 2])) / 2
    x = math.copysign(math.sqrt(max(0, 1 + R[0, 0] - R[1, 1] - R[2, 2])) / 2, R[2, 1] - R[1, 2])
    y = math.copysign(math.sqrt(max(0, 1 - R[0, 0] + R[1, 1] - R[2, 2])) / 2, R[0, 2] - R[2, 0])
    z = math.copysign(math.sqrt(max(0, 1 - R[0, 0] - R[1, 1] + R[2, 2])) / 2, R[1, 0] - R[0, 1])
    return np.array([x, y, z, w])


def blend(A, B, t):
    """the turn t of the way from A to B"""
    a, b = to_quat(A), to_quat(B)
    d = float(a @ b)
    if d < 0:
        b, d = -b, -d
    if d > .9995:
        return from_quat(a + (b - a) * t)
    th = math.acos(min(1, d))
    return from_quat((a * math.sin((1 - t) * th) + b * math.sin(t * th)) / math.sin(th))


def angles_of(R):
    """a turn as the game's frames keep it: y, then x, then z (npcanim.rotation), degrees"""
    x = math.asin(max(-1, min(1, -R[1, 2])))
    return np.degrees([x, math.atan2(R[0, 2], R[2, 2]), math.atan2(R[1, 0], R[1, 1])])


def yaw_part(R):
    return rotation((0, math.degrees(math.atan2(R[0, 2], R[2, 2])), 0))


def pieces(S, mov):
    """mesh number -> joint for a 15-piece human (hips, two legs, chest, two arms, head), the sides by their place"""
    assert mov[1] == 15, (mov[0], 'has', mov[1], 'pieces, not 15')
    x = lambda k: S.trees[mov[3] + (k - 1) * 4 + 1]
    out = {0: 'Hips', 7: 'Chest', 14: 'Head'}
    for first, chain in ((1, ('Leg', 'Shin', 'Foot')), (4, ('Leg', 'Shin', 'Foot')),
                         (8, ('Arm', 'ForeArm', 'Hand')), (11, ('Arm', 'ForeArm', 'Hand'))):
        for k, j in enumerate(chain):
            out[first + k] = ('Left' if x(first) < 0 else 'Right') + j      # the game's x: to the person's right
    return out


def parents(S, mov):
    stack, out, last = [], [-1], 0
    for k in range(1, mov[1]):
        flags = S.trees[mov[3] + (k - 1) * 4]
        if flags & 1:
            last = stack.pop()
        if flags & 2:
            stack.append(last)
        out.append(last)
        last = k
    return out


def sole(L, S, mov, off, ang, feet):
    mm = posed(L, S, mov, off, ang)
    return max(mm[k][0][:, 1].max() for k in feet)


def turn_to(a, b):
    """the shortest turn that points a the way of b"""
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    v, c = np.cross(a, b), float(a @ b)
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K / (1 + c) if c > -.999 else np.diag([-1., -1., 1.])


def place(S, mov, up, off, W):
    """the pivots of the pieces for their turns in the world"""
    at = [np.array(off, float)]
    for k in range(1, mov[1]):
        at.append(at[up[k]] + W[up[k]] @ S.trees[mov[3] + (k - 1) * 4 + 1:mov[3] + k * 4])
    return at


HEAD = np.array([.08, .175, .10])       # Kimodo's head: half its width, from its joint to the crown and to the brow (m)


def at_head(S, mov, up, off, W, arm, near, w, head, hand):
    """Moves the hand of arm (its three pieces) to near, where the fingers are by Kimodo's head (m, the head's own axes),
    as far as they are at the head, then forward until the hand is out of the face. The hand keeps its turn."""
    far = np.linalg.norm(near - [0, .07, .02])
    t = min(1, max(0, (.36 - far) / .16)) * w
    if t <= 0:
        return
    H = mov[1] - 1
    half, crown, brow = np.abs(head[:, 0]).max(), -head[:, 1].min(), head[:, 2].max()
    at = place(S, mov, up, off, W)
    grip = W[H].T @ W[arm[2]] @ hand.mean(0)
    goal = W[H].T @ (at[arm[2]] - at[H]) * (1 - t) + t * ((C @ near) / HEAD * [half, crown, brow] - grip)
    V = goal + hand @ W[arm[2]].T @ W[H]
    inside = 1 - (V[:, 0] / half) ** 2 - ((V[:, 1] + crown * .4) / (crown * .8)) ** 2
    deep = brow * np.sqrt(np.clip(inside, 0, 1)) + 2 - V[:, 2]
    goal[2] += t * max(0, deep[(inside > 0) & (V[:, 2] > -brow)].max(initial=0))
    goal = at[H] + W[H] @ goal
    S0, E0, W1 = at[arm[0]], at[arm[1]], at[arm[2]]
    a, b = np.linalg.norm(E0 - S0), np.linalg.norm(W1 - E0)
    line = goal - S0
    d = min(np.linalg.norm(line), (a + b) * .999)
    line /= np.linalg.norm(line)
    out = (E0 - S0) - line * ((E0 - S0) @ line)             # the elbow stays on its side
    out /= np.linalg.norm(out)
    along = (a * a - b * b + d * d) / (2 * d)
    elbow = S0 + line * along + out * math.sqrt(max(0, a * a - along * along))
    W[arm[0]] = turn_to(E0 - S0, elbow - S0) @ W[arm[0]]
    W[arm[1]] = turn_to(W1 - E0, S0 + line * d - elbow) @ W[arm[1]]


def retarget(L, S, mov, clip, idle):
    """the frames (offset, angles) of a clip for one object; L has its classic meshes"""
    joint, up = pieces(S, mov), parents(S, mov)
    feet = [k for k, j in joint.items() if j.endswith('Foot')]
    off0, ang0 = idle
    W0 = [R for _, R in matrices(S, mov, off0, ang0)]
    floor = sole(L, S, mov, off0, ang0, feet)
    n, legs = len(clip['foot']), clip['legs']
    G = {j: [C @ from_quat(q) @ C for q in clip['turns'][j]] for j in JOINTS}
    # metres of the clip to units: by the height of the hips above the floor, standing
    scale = (floor - off0[1]) / clip['stand']
    face = yaw_part(G['Hips'][0])
    shapes = [V for V, _ in meshes(L, mov)]
    arms = {side: [k for k in range(15) if joint[k] in (side + 'Arm', side + 'ForeArm', side + 'Hand')]
            for side in ('Left', 'Right')}
    out = []
    for f in range(n):
        tick = f * RATE
        w = min(1, tick / FADE[0], (n - 1 - f) * RATE / FADE[1])
        w = w * w * (3 - 2 * w)
        # the way the hips face: of the whole clip for a jump; of this moment for the arms, since the hips stay put
        level = yaw_part(G['Hips'][0 if legs else f]).T
        W = []
        for k in range(mov[1]):
            j = joint[k]
            if j.endswith(('Arm', 'Hand')):
                # out to the side in Kimodo's T pose, down in the game's: a quarter turn about the line of sight
                R = level @ G[j][f] @ rotation((0, 0, 90 if j.startswith('Left') else -90))
            elif legs or j in ('Chest', 'Head'):
                R = level @ G[j][f] @ G[j][0].T @ face @ W0[k]
            else:
                R = None
            W.append(W0[k] if R is None else blend(W0[k], R, w))
        for side, arm in arms.items():
            at_head(S, mov, up, off0, W, arm, np.array(clip['near'][side][f]), w, shapes[14], shapes[arm[2]])
        local = [W[k] if up[k] < 0 else W[up[k]].T @ W[k] for k in range(mov[1])]
        ang = np.array([angles_of(R) for R in local])
        off = off0.copy()
        if legs:
            off[0] += w * -(clip['root'][f][0] - clip['root'][0][0]) * scale
            off[2] += w * (clip['root'][f][1] - clip['root'][0][1]) * scale
            lift = clip['foot'][f] * scale * w                  # how far the lower foot is off the ground
            off[1] += floor - lift - sole(L, S, mov, off, ang, feet)
        out.append((off, ang))
    return out


def insert(L, S, oid, names, idle, native=None, ranges=False):
    """Adds the gestures after the object's animations and moves every reference behind them. Returns name -> number,
    counted from the object's first animation. ranges: a state change of the idle works during the gesture too (Lara's
    keys), and its frame numbers are its own."""
    mov = next(m for m in S.movs if m[0] == oid)
    count = S.anim_count(mov)
    assert native is None or count == native, (oid, count, native)
    at, first = mov[5] + count, mov[5] + idle
    stand = frame_at(S, mov, idle)
    free = max(a[7] for a in S.anims[mov[5]:at]) + 1 if ranges else 0
    made, added = {}, []
    for name in names:
        clip = load(name)
        frames = retarget(L, S, mov, clip, stand)
        start = len(S.frames)
        assert start % 4 == 0
        for off, ang in frames:
            S.frames.extend(encode_frame(L, S, mov, off, ang))
        last = free + (len(frames) - 1) * RATE
        n_sc, sc_at = 0, 0
        if ranges:
            src = S.anims[first]
            n_sc, sc_at = src[10], len(S.sc)
            for goal, n, d in [list(S.sc[src[11] + k]) for k in range(src[10])]:
                S.sc.append([goal, 1, len(S.disp)])
                to = S.disp[d]
                S.disp.append([free, last, to[2], to[3]])
        a = S.anims[first]
        added.append([start, RATE, 0, a[3], 0, 0, free, last, first, a[6], n_sc, sc_at, 0, 0])
        made[name] = count + len(added) - 1
        free = last + 1 if ranges else 0
    n = len(added)
    for a in S.anims:
        if a[8] >= at:
            a[8] += n
    for d in S.disp:
        if d[2] >= at:
            d[2] += n
    for m in S.movs:
        if at <= m[5] < 0xFFFF:
            m[5] += n
    for a in added:
        if a[8] >= at:
            a[8] += n
    S.anims[at:at] = added
    assert len(S.anims) < 32768 and len(S.sc) < 65536 and len(S.disp) < 32768
    return made


def add(E):
    """the people's gestures into the classic and the remastered animations, Lara's into the remastered ones only (the
    remastered game plays her from the .PDP, whatever the graphics)"""
    from objimport import AnimSet
    both = []
    for source in (E.A, E.P):
        S = AnimSet(source)
        both.append({oid: insert(E.A, S, oid, names, idle) for oid, (idle, names) in PEOPLE.items()})
        if source is E.P:
            lara = insert(E.A, S, 0, LARA[1], LARA[0], LARA_NATIVE, ranges=True)
        S.store(source)
    assert both[0] == both[1], ('classic/HD relative animation mismatch', both)
    E.say('motion: gestures', both[0], 'Lara', lara)
    return both[0], lara


# ---------------------------------------------------------------------------------------------------- tools

def import_take(path, name, legs, start, end, prompt, note, out=None):
    z = np.load(path)
    names = json.load(open(os.path.join(HERE, 'motions', 'soma77.json')))
    assert names.index('Hips') == 0 and z['posed_joints'].shape[1] == len(names)
    ix = {j: k for k, j in enumerate(names)}
    step = 30 // 15
    f = np.arange(int(start * 30), (int(end * 30) if end else len(z['posed_joints'])), step)
    J, G = z['posed_joints'].astype(float), z['global_rot_mats'].astype(float)
    feet = J[:, [ix[s + e] for s in ('Left', 'Right') for e in ('ToeBase', 'Foot')], 1]
    rest = feet[f[0]]
    low = np.clip((feet - rest).min(1), 0, None)
    clip = {'id': name, 'prompt': prompt, 'made': note, 'fps': 15, 'legs': legs,
            'stand': round(float(J[f[0], ix['Hips'], 1] - min(J[f[0], ix[s + 'ToeEnd'], 1] for s in ('Left', 'Right'))), 4),
            'root': [[round(float(v), 4) for v in J[k, ix['Hips']][[0, 2]]] for k in f],
            'foot': [round(float(v), 4) for v in low[f]],
            'near': {s: [[round(float(v), 4) for v in G[k, ix['Head']].T @ (J[k, ix[s + 'HandMiddle2']] - J[k, ix['Head']])]
                         for k in f] for s in ('Left', 'Right')},
            'turns': {j: [[round(float(v), 4) for v in to_quat(G[k, ix[j]])] for k in f] for j in JOINTS}}
    if out is None:
        out = os.path.join(HERE, 'motions', name + '.json')
    text = json.dumps(clip, ensure_ascii=False, separators=(',', ':')).replace('],"', '],\n"').replace(',"', ',\n"', 8)
    with open(out, 'w', encoding='utf-8', newline='') as stream:
        stream.write(text + '\n')
    print(name, len(f), 'keys', os.path.getsize(out), 'bytes; stands at', clip['stand'], 'm, feet up to', max(clip['foot']), 'm')
    return clip


def sheet(out):
    """Every built gesture, eight moments each, from the front and from the side."""
    from PIL import Image, ImageDraw
    from npcpreview import Preview
    from objimport import AnimSet, read_pdp
    from trlev import read_level
    L = read_level(os.path.join(HERE, 'build', 'GYM.PHD'))
    P = Preview(L)
    P.S = AnimSet(read_pdp(os.path.join(HERE, 'build', 'GYM.PDP')))
    for oid, names in [(0, LARA[1])] + [(o, v[1]) for o, v in PEOPLE.items()]:
        m = next(m for m in P.S.movs if m[0] == oid)
        base = P.S.anim_count(m) - len(names) if oid else LARA_NATIVE
        W, H, N = 200, 250, 8
        im = Image.new('RGB', (W * N, 2 * H * len(names)), '#e7e9e5')
        d = ImageDraw.Draw(im)
        for r, name in enumerate(names):
            a = P.S.anims[m[5] + base + r]
            keys = (a[7] - a[6]) // a[1]
            for c in range(N):
                key = round(c * keys / (N - 1))
                floor = [(np.array([[-420., 0, -420], [420, 0, -420], [420, 0, 420], [-420, 0, 420]]), (190, 186, 172)),
                         (np.array([[-1., -1100, 0], [1, -1100, 0], [1, -1099, 0], [-1, -1099, 0]]), (231, 233, 229))]
                for v, yaw in enumerate((0, 90)):
                    pic = P.render(P.model(oid, base + r, key=key) + floor, yaw, 8, size=(W, H), span=(700, 1150))
                    im.paste(pic, (c * W, (2 * r + v) * H))
            d.text((6, 2 * r * H + 4), f'object {oid} animation {base + r}: {name}, {(a[7] - a[6]) / 30:.1f} s', fill='#263b43')
        im.save(os.path.join(out, f'gestures_{oid}.png'))


if __name__ == '__main__':
    import argparse
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='what', required=True)
    i = sub.add_parser('import')
    i.add_argument('npz'); i.add_argument('name'); i.add_argument('--legs', type=int, default=0)
    i.add_argument('--start', type=float, default=0); i.add_argument('--end', type=float, default=0)
    i.add_argument('--prompt', default=''); i.add_argument('--note', default='')
    s = sub.add_parser('sheet'); s.add_argument('out')
    o = ap.parse_args()
    if o.what == 'import':
        import_take(o.npz, o.name, o.legs, o.start, o.end, o.prompt, o.note)
    else:
        sheet(o.out)
