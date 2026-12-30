"""Station acts. run.py deep_acts OLD NEW. Set TRR_DEEP_TAKES to the folder of
name_take.npz files if they are not beside OLD in job_deep_poses/raw/raw.
Only the new rows are fitted. The old sets, clip numbers and look choices stay put.
"""
import os
import struct
import sys
from pathlib import Path

import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.spatial.transform import Rotation

import limbs as L
import people97 as P
import people_acts as A
import people_motion as M

# Sentence, act, take, first and past the last frame of the model's 30 fps track.
CUTS = [
    ('bouquet', 'Flowers', 7, 0, 180),
    ('speech', 'Rehearse', 2, 18, 194),
    ('letter', 'Letter', 10, 0, 224),
    ('comic', 'Comic', 4, 4, 232),
    ('lunch', 'LunchBox', 6, 2, 206),
    ('strap', 'Strap', 10, 4, 200),
    ('whistle', 'Whistle', 0, 0, 120),
    ('drowse', 'Drowse', 4, 0, 270),
    ('window', 'TouchGlass', 8, 0, 150),
    ('clip', 'FeedTicket', 1, 0, 120),
    ('case', 'Suitcase', 10, 2, 206),
    ('glove', 'HangGlove', 2, 0, 120),
    ('bulb', 'LightBulb', 3, 47, 176),
    ('count', 'CountHeads', 4, 0, 180),
    ('keys', 'SortKeys', 3, 0, 170),
    ('shutter', 'Shutter', 2, 0, 150),
    ('score', 'Scarf', 8, 40, 146),
    ('gather', 'GatherPapers', 6, 0, 150),
    ('hat', 'DropChange', 0, 0, 120),
    ('harm', 'Hum', 9, 0, 210),
    ('ticket', 'Ticket', 11, 34, 208),
    ('ring', 'TurnRing', 5, 0, 210),
    ('tie', 'Necktie', 9, 0, 150),
    ('steam', 'WarmCup', 6, 53, 209),
    ('crossword', 'Crossword', 8, 32, 268),
    ('wool', 'Knit', 7, 0, 262),
    ('parcel', 'Parcel', 0, 45, 211),
    ('cricket', 'Cricket', 3, 46, 210),
    ('veil', 'TuckHair', 11, 0, 120),
    ('postcard', 'Postcard', 1, 35, 212),
    ('glasses', 'Spectacles', 10, 26, 178),
    ('camera', 'Camera', 11, 0, 210),
    ('parcelstring', 'TieParcel', 6, 39, 192),
    ('call', 'Receiver', 5, 38, 236),
    ('map', 'StreetMap', 4, 49, 217),
    ('fan', 'Fan', 9, 36, 200),
    ('cold', 'WarmHands', 9, 0, 180),
    ('listen', 'Headphones', 4, 50, 226),
    ('zip', 'ZipBag', 5, 0, 150),
    ('boots', 'InspectBoot', 5, 0, 210),
    ('sleeve', 'BrushSleeve', 4, 0, 150),
    ('cradle', 'ViolinCase', 11, 38, 238),
    ('bread', 'Bread', 5, 0, 238),
    ('salute', 'LiftCap', 4, 0, 120),
    ('bucket', 'WringCloth', 7, 0, 210),
    ('lean', 'LeanWall', 10, 0, 270),
    ('slump', 'Slump', 8, 10, 270),
    ('sleeve_watch', 'Wristwatch', 5, 0, 180),
    ('tiptoe', 'Tiptoe', 0, 0, 180),
    ('floor', 'SitFloor', 7, 4, 270),
    ('beg', 'Beg', 4, 2, 268),
    ('guitar', 'Guitar', 7, 0, 262),
    ('fiddle', 'Fiddle', 4, 34, 270),
    ('accordion', 'Accordion', 9, 47, 253),
    ('crying', 'Weep', 6, 46, 206),
]
ONCE = set('whistle window clip glove shutter gather hat tie veil cold zip sleeve salute sleeve_watch tiptoe'.split())
CHAIR = set('comic drowse crossword wool boots slump crying'.split())
FLOOR = {'floor', 'beg'}
FPS = 20


def sections(path):
    raw = path.read_bytes()
    assert raw[:8] == b'TRPEOP01'
    out = {}
    for i in range(struct.unpack_from('<I', raw, 8)[0]):
        tag, stride, pos, size = struct.unpack_from('<4sIQQ', raw, 16+i*24)
        assert pos+size <= len(raw) and not size % stride
        out[tag] = np.frombuffer(raw, 'V%d' % stride, size//stride, pos)
    return out


def body_of(bones, man):
    # BONE holds the inverse bind transforms.
    rest = bones[:30, 1:, :3].transpose(0, 2, 1).astype(float)
    j = -L.out(rest, bones[:30, 1:, 3])
    body = M.Body(dict(j=j, r=rest), man)
    body.off = bones[:30, 0, :3].astype(float)
    body.like = float(bones[35, 0, 0])
    body.grip = bones[30:32, 0, :3].astype(float)
    return body


def read_bank(data):
    bones = data[b'BONE'].view('<f4').reshape(-1, 42, 4, 4)
    man = body_of(bones[0], None)
    bodies = [man, body_of(bones[1], man)]
    rows = data[b'MOVE'].view('<i2').reshape(-1, 32, 4)
    clips = data[b'CLIP'].view(P.CLIP)
    use = np.zeros(len(rows), bool)
    for c in clips:
        a = int(c['row'])
        b = a+int(c['rows'])
        if not L.beast(rows[a:b]):
            use[a:b] = True
    hinge = L.hinges(rows[np.flatnonzero(use)[::7]]/32767., man.off)
    # Neutral stand for the ends of a gesture. Seat datum from the existing ActSit clips.
    for sex, body in enumerate(bodies):
        who = (data[b'LOOK'].view(P.LOOK)['kind'] & 255) == sex
        choices = data[b'ACTS'].view('u1').reshape(-1, 32)[who]
        def old(act):
            for c in clips[np.unique(choices[:, A.ACTS.index(act)])]:
                yield rows[c['row']:c['row']+c['rows']]/32767.
        body.still = next(old('Stand'))[0]
        body.seat = np.median([q[:, 30, 1].mean() for q in old('Sit')])*2*body.like
    return bodies, hinge


def source(folder, soma, cut):
    name, _, take, a, b = cut
    q, h, touch = M.load(folder/f'{name}_{take}.npz', soma)
    q, h = q[a:b], h[a:b]
    q, h = M.turned(q, h-np.median(h, 0)*[1, 0, 1], -np.angle(np.exp(1j*M.heading(q)).mean()))
    if name not in ONCE:
        # Dissolve the tail into the approach to the cut. Keep the moving join away
        # from the engine's seam by putting the quietest part at the beginning.
        over = min(32, len(q)//4)
        q, h, _ = M.close(q, h, touch[a:b], over, len(q)-over, over)
        q, h = M.even(q, h, max(5*FPS, round(len(q)*FPS/M.FPS)))
        mode = 'wrap'
    else:
        mode = 'nearest'
    q = M.smooth_signs(q)
    if mode == 'wrap':
        assert ((q[0]*q[-1]).sum(-1) > 0).all(), name
    smooth = lambda x: gaussian_filter1d(x, 1.35, axis=0, mode=mode)
    q, h = L.unit(smooth(q)), smooth(h)
    # As in people_motion.bearing, lower the chin for close work. The neck
    # and skull remain separate local turns for the renderer's wandering gaze.
    chin = dict(letter=-9, ticket=-21, crossword=-29, comic=-16, wool=-22, map=-15,
                postcard=-22, cricket=-13, lunch=-9, steam=-9, call=0,
                clip=-10, strap=1, case=0, camera=1, bucket=-13, speech=1)
    if name in chin:
        q = M.bearing(soma, q, h, chin[name])
    return q, h


def fit_hands(name, body, q, h):
    # Local grip in each hand as used by the shopping and umbrella clips.
    g, p = body.pose(M.matrix(q), h)
    left, right = [p[:, j]+g[:, j]@body.grip[k] for k, j in enumerate((9, 17))]
    centre = (left+right)*.5
    def put(q, side, goal, much):
        arm = (A.ARM_L, A.ARM_R)[side]
        w = p[:, arm[3]]+goal-(right if side else left)
        return A.to_place(body, q, h, arm, w, np.broadcast_to(much, len(q)))[0]
    if name == 'floor':
        for side, palm in enumerate((left, right)):
            goal = palm.copy()
            goal[:, 1] = .025
            q = put(q, side, goal, 1.)
        return q
    if name == 'listen':
        for side in (0, 1):
            ear = p[:, 5]+g[:, 5]@body.rest[5].T@np.array([.114*(1-2*side), .035, 0])
            q = put(q, side, ear, .83)
        return q
    if name == 'comic':
        return put(q, 0, left+[0, -.05, .14], .92)
    if name == 'tie':
        for side in (0, 1):
            q = put(q, side, p[:, 4]+[.035*(1-2*side), -.084, .12], .65)
        return q
    if name == 'strap':
        return put(q, 1, right.mean(0), 1.)
    if name == 'case':
        # The case hangs beside the right knee, its handle just at arm's length.
        return put(q, 1, p[:, 15]+[-.134, -.62, .04]+.24*(right-right.mean(0)), 1.)
    if name == 'parcel':
        return put(q, 0, left.mean(0)+[0, 0, .14], .84)
    if name == 'call':
        return put(q, 1, p[:, 5]+[-.115, -.04, .055], .85)
    if name == 'whistle':
        return put(q, 1, p[:, 5]+[0, -.043, .139], .91)
    # Two grips on one object. Keep the common travel of the hands, close the
    # distance between them to suit the thing, leave the fingers to the take.
    width = dict(bouquet=.105, keys=.085, steam=.11, lunch=.145, ticket=.09, letter=.205,
                 cradle=.21, camera=.15, wool=.16, crossword=.18, bulb=.11, score=.99,
                 parcelstring=.16, glasses=.135, accordion=.41, postcard=.11, bucket=.18)
    if name in width:
        if name in ('cradle', 'steam', 'crossword', 'wool', 'parcelstring', 'bucket', 'accordion'):
            centre[:, 2] = np.maximum(centre[:, 2], .31)
        if name == 'crossword':
            centre[:, 1] -= .24
        if name == 'bulb':
            centre = centre.mean(0)+[0, .19, 0]+.23*(centre-centre.mean(0))
        if name == 'camera':
            centre[:, 2] = np.maximum(centre[:, 2], p[:, 5, 2]+.17)
        if name == 'steam':
            centre[:, 1] -= .12
        if name == 'accordion':
            centre[:, 1] -= .18
        if name == 'score':
            centre[:, 1] = np.maximum(centre[:, 1], p[:, 5, 1]+.25)
        for side in (0, 1):
            goal = centre+np.array([(.5-side)*width[name], 0, 0])
            q = put(q, side, goal, .52 if name in ('wool', 'accordion', 'bucket') else .84)
    return q


def hinge_fit(body, hinge, q, h, goals):
    # Solve a two-link chain in the direction of the take's own hinge. Preserve
    # the end rotation. This also keeps knees facing forward near full extension.
    g, p = body.pose(M.matrix(q), h)
    for i, (a, b, c) in enumerate(L.LIMBS):
        target, end = goals.get(c, (p[:, c], g[:, c]))
        v = p[:, c]-p[:, b]
        axis = g[:, a]@hinge[i]
        line = target-p[:, a]
        direction = L.unit(line)
        axis = L.unit(axis-direction*L.dot(direction, axis))
        pole = np.cross(direction, axis)
        one, two = np.linalg.norm(body.off[b]), np.linalg.norm(body.off[c])
        most = np.radians(149 if i >= 2 else 151)
        d = np.clip(np.linalg.norm(line, axis=1, keepdims=True),
                    np.sqrt(one*one+two*two+2*one*two*np.cos(most)), (one+two)*.9996)
        x = (one*one+d*d-two*two)/(2*d)
        thigh = x*direction+pole*np.sqrt(np.maximum(0, one*one-x*x))
        shin = d*direction-thigh
        top = M.framed(thigh, axis)@M.framed(body.off[b], hinge[i]).T
        lower = L.arc(v, shin)@g[:, b]
        if i < 2 and c in goals:
            # A shin is not free to twist about its length.
            lower = M.framed(shin, axis)@M.framed(body.off[c], body.rest[b].T@body.rest[a]@hinge[i]).T
        q[:, a] = M.quat(g[:, body.parent[a]].transpose(0, 2, 1)@top)
        q[:, b] = M.quat(top.transpose(0, 2, 1)@lower)
        q[:, c] = M.quat(lower.transpose(0, 2, 1)@end)
    return q


def planted(name, body, q, h):
    g, p = body.pose(M.matrix(q), h)
    goals = {}
    down = np.zeros(len(h))
    for a, b, c, toe in M.LEGS:
        # Keep the yaw of the shoe. The model's heel rises only on tiptoe.
        turn = g[:, c]@body.rest[c].T
        yaw = np.median(np.arctan2(turn[:, 0, 2], turn[:, 2, 2]))
        level = Rotation.from_euler('y', yaw).as_matrix()@body.rest[c]
        orient = np.broadcast_to(level, turn.shape)
        spot = np.median(p[:, c], 0)
        spot[1] = body.j[c, 1]
        goal = np.broadcast_to(spot, h.shape).copy()
        if name == 'beg':
            # Crossed shins: rest the outside of each shoe on the ground.
            orient = g[:, c].copy()
            goal[:, 1] = .039-(orient@body.off[toe])[:, 1]
        if name == 'tiptoe':
            pitch = np.clip(np.arcsin(-turn[:, 1, 2]), 0, .7)
            orient = Rotation.from_euler('y', yaw).as_matrix()@Rotation.from_euler('x', pitch[:, None]).as_matrix()@body.rest[c]
            goal += (level-orient)@body.off[toe]
        delta = p[:, a]-goal
        reach = np.sqrt(np.maximum(.001, (M.leg_of(body)*.997)**2-delta[:, 0]**2-delta[:, 2]**2))
        if name not in FLOOR:
            down = np.maximum(down, delta[:, 1]-reach)
        goals[c] = goal, orient
    h[:, 1] -= down
    return goals


def piece(name, body, soma, hinge, source_q, source_h):
    loop = name not in ONCE
    g, _ = soma.pose(M.matrix(source_q), source_h)
    q = M.smooth_signs(M.quat(body.turns(g@M.biped(soma, body))))
    k = M.leg_of(body)/M.leg_of(soma)
    h = source_h*k+[0, body.ankle-soma.j[24, 1]*k, 0]
    h += body.j[0]-body.j[[22, 26]].mean(0)-(soma.j[0]-soma.j[[22, 26]].mean(0))*k
    if name in CHAIR or name in FLOOR:
        y = body.seat if name in CHAIR else body.seat-.45
        h[:, 1] = y+.28*(h[:, 1]-np.mean(h[:, 1]))
    if name == 'fiddle':
        q, h = A.mirrored(body, q, h)                       # bow on the right
    q = fit_hands(name, body, q, h)
    if not loop:
        # Blend the captured stand separately above the waist. Give the arms
        # time to come away from the face before the final engine crossfade.
        before = body.still
        t = np.arange(len(q))
        for joints, width in ((A.UPPER, 23), ([0]+list(range(22, 30)), 18)):
            f = M.smoothstep(np.minimum(t, len(q)-1-t)/width)
            q[:, joints] = M.mix(before[None, joints], q[:, joints], f[:, None, None])
        h = h*f[:, None]+before[30, :3]*2*body.like*(1-f[:, None])
    goals = planted(name, body, q, h)
    q = hinge_fit(body, hinge, q, h, goals)
    # Margin for the short-arc blend and SNORM rounding. limbs.wrists
    # deliberately allows one degree of tolerance on older captures.
    g, p = body.pose(M.matrix(q), h)
    for hand in (9, 17):
        u = L.unit(p[:, hand]-p[:, hand-1])
        v = L.unit(p[:, hand+1]-p[:, hand])
        angle = np.arccos(np.clip(L.dot(u, v)[:, 0], -1, 1))
        turn = L.about(L.unit(np.cross(v, u)), np.maximum(0, angle-np.radians(L.WRIST-3)))
        q[:, hand] = M.quat(g[:, hand-1].transpose(0, 2, 1)@turn@g[:, hand])
    q = L.mend(q, body.off, hinge)
    q = M.smooth_signs(q)
    assert np.min((q[1:]*q[:-1]).sum(-1)) > np.cos(np.radians(15)), name
    if loop:
        # The first half second also goes at the far end: the two paths of
        # play()'s fade are identical, down to the last quantised bit.
        _, p = body.pose(M.matrix(q), h)
        speed = np.linalg.norm(np.roll(p, -1, 0)-p, axis=-1).max(1)
        acc = np.linalg.norm(np.roll(p, -1, 0)+np.roll(p, 1, 0)-2*p, axis=-1).max(1)
        seam = np.argmin(gaussian_filter1d(speed, 2, mode='wrap')+4*acc)
        n = int(FPS*A.FADE)+1
        ix = (np.arange(len(q)+n)+seam) % len(q)
        q, h = q[ix], h[ix]
    assert np.isfinite(q).all() and np.max(abs(h)) < 2
    return dict(q=q, hips=h, kind='o', step=0., beats=1, fps=FPS if loop else M.FPS)


def refit(old, new):
    path = old/'people.trp'
    folder = Path(os.environ.get('TRR_DEEP_TAKES', old.parent/'job_deep_poses/raw/raw'))
    data = sections(path)
    info = data[b'INFO'].view('<u4').copy()
    start, manners = map(int, info[3:5])
    assert A.ACTS[start:] == [cut[1] for cut in CUTS] and len(A.MANNERS) == manners
    assert len(A.ACTS) < 256 and len(data[b'SETS']) == start*manners*2
    bodies, hinge = read_bank(data)
    reel = M.Reel(folder, dict(zip(('man', 'woman'), bodies)))
    sets = np.zeros((len(CUTS), manners, 2), A.SET)
    first = len(data[b'CLIP'])
    assert first+2*len(CUTS) < 65536
    for i, cut in enumerate(CUTS):
        name = cut[0]
        q, h = source(folder, reel.soma, cut)
        for sex, body in enumerate(bodies):
            b = piece(name, body, reel.soma, hinge, q, h)
            clip = first+reel.add((name, sex), b, body)
            s = sets[i, :, sex]
            s['clip'][:, 0] = clip
            s['n'], s['how'], s['rest'] = 1, 2 if name in ONCE else 1, A.ACTS.index('Stand')
    rows, clips = reel.done(P.CLIP)
    clips['row'] += len(data[b'MOVE'])//32
    assert int(clips[-1]['row'])+len(reel.rows[-1])+2091 <= 131072
    # ACTS is fixed at 32 bytes per look: through Flee, then four arm overlays.
    info[3] = len(A.ACTS)
    changes = {b'INFO': info}
    for tag, extra in ((b'MOVE', rows), (b'CLIP', clips), (b'SETS', sets)):
        changes[tag] = np.concatenate([data[tag], extra.reshape(-1).view(data[tag].dtype)])
    new.mkdir(parents=True, exist_ok=True)
    out = new/'people.trp'
    assert path.resolve() != out.resolve()
    P.write(out, [(tag, changes.get(tag, a)) for tag, a in data.items()])
    again = sections(out)
    for tag, old_rows in data.items():
        was = info if tag == b'INFO' else old_rows
        assert again[tag][:len(was)].tobytes() == was.tobytes(), tag
    size = out.stat().st_size-path.stat().st_size
    assert 0 < size < 9000000
    print(f'{len(CUTS)} acts, {len(clips)} clips, {len(rows)} rows, +{size} bytes. Old prefixes verified.')


if __name__ == '__main__':
    refit(*map(Path, sys.argv[1:3]))
