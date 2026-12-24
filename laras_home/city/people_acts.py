"""What the people do and in what manner, out of the captured clips of the pack (ROCKETBOX-LICENSE.txt).

Every act has a set for a man and one for a woman: up to six pieces of clips, played one after another in an order of each
one's own, or once, or by the ground when somebody walks. A piece is a clip's name, with @from-to in seconds where only
part of it is meant, with ! only where one sees it from afar; without either it begins where the body leaves its neutral stand and ends where it is back in it.
The renderer blends one piece into the next, so none of them needs to close. With a * at its end
a piece shows its manner by itself, with a ~ who does it sways further than the actor did.

A manner has sets of its own for walking, standing, waiting, talking and listening. Everything else is done with the
manner's bearing: how far back, neck, head and shoulders are from the neutral ones in a clip that shows it (BEARING).
Nothing here is keyed by hand. Where two clips are put together (somebody seated who talks), it says so: PARTS.
"""
import re
from pathlib import Path

import numpy as np

import people_ground as E
import people_motion as M
import rocketbox as X

HEAD = Path(__file__).resolve().parents[2]/'src'/'city_people.h'
FADE = .5                                                   # city_people.cpp: seconds from one piece into the next
SPINE, NECK, SKULL, ARM_L, ARM_R = [1, 2, 3], [4], [5], list(range(6, 14)), list(range(14, 22))
UPPER = SPINE+NECK+SKULL+ARM_L+ARM_R


def names(kind):
    """The names of an enum of city_people.h, without what they begin with, in its order."""
    s = re.search(r'enum %s : uint8_t \{(.*?)\};' % kind, HEAD.read_text(), re.S).group(1)
    s = re.sub(r'//[^\n]*', '', s)
    return [n.strip()[len(kind):] for n in s.split(',') if n.strip().startswith(kind)]


ACTS, MANNERS, MIENS = names('Act'), names('Manner'), names('Mien')
OLD = ACTS.index('Flee')+1                                  # these have a clip of each look's own as well

# ------------------------------------------------------------------------------------------------- the sets
same = lambda *q: (list(q), list(q))
both = lambda *q: (['m_'+n for n in q], ['f_'+n for n in q])
TALK = dict(
    Angry=(['m_gestic_talk_angry_01!', 'm_gestic_talk_angry_02!'], ['f_gestic_talk_angry_01!', 'f_gestic_talk_angry_02!']),
    Nervous=(['m_gestic_talk_nervous_01!', 'f_gestic_talk_nervous_02!'], ['f_gestic_talk_nervous_01!', 'f_gestic_talk_nervous_02!']),
    Sad=(['m_gestic_talk_sad_01', 'm_gestic_talk_excited_02@35.8-39.6'], ['f_gestic_talk_neutral_02', 'f_gestic_talk_relaxed_02']),
    Excited=(['m_gestic_talk_excited_01!', 'm_gestic_talk_excited_02@1.5-34'], ['f_gestic_talk_excited_01!', 'f_gestic_talk_excited_02!']),
    Relaxed=(['m_gestic_talk_relaxed_02', 'm_gestic_talk_neutral_01'], ['f_gestic_talk_relaxed_01', 'f_gestic_talk_neutral_04']),
    Sure=(['m_gestic_talk_self_assured_02', 'm_gestic_talk_self_assured_01@2-32'], ['f_gestic_talk_self-assured_01', 'f_gestic_talk_self-assured_02']))
HEAR = dict(
    Angry=(['m_gestic_listen_angry_01!', 'stand_fold', 'm_idle_angry_01@9-19'], ['f_idle_angry_01@7-21', 'stand_fold', 'f_gestic_listen_self-assured_01!']),
    Nervous=(['m_gestic_listen_nervous_01'], ['f_gestic_listen_nervous_01']),
    Sad=(['m_gestic_listen_sad_01', 'm_idle_neutral_08@11-17.5*'], ['f_gestic_listen_sad_01', 'f_idle_neutral_07@35-39*']),
    Excited=(['f_gestic_listen_excited_01!', 'm_gestic_listen_excited_01'], ['f_gestic_listen_excited_01!']),
    Relaxed=(['m_gestic_listen_relaxed_01'], ['f_gestic_listen_relaxed_01']),
    Sure=(['m_idle_waiting_01@9-24', 'm_gestic_listen_neutral_02'], ['f_gestic_listen_self-assured_01']))
SETS = {f'Talk{k}': v for k, v in TALK.items()}
SETS.update({f'Hear{k}': v for k, v in HEAR.items()})
SETS.update(
    LooksAfterLeft=(['m_idle_look_around_02'], ['f_idle_look_around_01']), LooksAfterRight=(['m_idle_look_around_01'], ['f_idle_look_around_02']), HoldsBag=(['m_hold_bag_idle'], ['f_hold_bag_idle_01']),
    Yes=both('gestic_listen_accept_01', 'gestic_listen_accept_02', 'gestic_listen_accept_04'), No=both('gestic_listen_deny_01', 'gestic_listen_deny_02', 'gestic_listen_deny_05'),
    Shrug=(['m_gestic_shrug_02', 'f_gestic_shrug_02'], ['f_gestic_shrug_01', 'f_gestic_shrug_02']), Think=both('gestic_thoughtful_01', 'idle_scratch_head_01'), Calm=both('moderate_01'),
    LaughLow=both('gestic_laugh_low'), LaughLoud=both('gestic_laugh_loud', 'gestic_laugh_extreme'), Cheer=both('cheer_01', 'cheer_04', 'cheer_05'), Clap=both('claphands_02'), Wave=both('wave_01'),
    Cough=both('idle_cough_01', 'idle_cough_02'), Yawn=both('idle_yawn_01'), Stretch=both('idle_stretch_arms_01'), DustOff=both('idle_dust_01'),
    LookRound=both('idle_look_around_01', 'idle_look_around_02', 'idle_look_around_03'), Scratch=both('idle_scratch_head_01'), TouchFace=both('idle_touch_face_01', 'idle_touch_hair_01'), Pace=same('f_waiting_walk'),
    Papers=same('m_documents_check@1.5-12.5'), Note=same('m_documents_note@3-8.8'), HandOver=same('m_documents_check@11.5-15.6'), Photo=both('take_picture'),
    Drink=both('drink_drinking'), Glass=both('drink_idle'), Knock=both('knock_door'), ListenDoor=both('listen_door'), TryDoor=both('try_door_inwards'), Invite=both('invite_sit'),
    Counter=both('work_table'), Serve=(['m_documents_check@11.5-15.6', 'm_documents_take'], ['m_documents_check@11.5-15.6', 'f_documents_take']),
    Reach=both('documents_take', 'work_mid', 'idle_look_around_03', 'gestic_thoughtful_01'),
    Table=both('sit_table_idle_neutral_01', 'sit_table_idle_neutral_02', 'sit_table_idle_relaxed_01'), TableThink=both('sit_table_gestic_thoughtful', 'sit_table_idle_scratch_head'),
    TableNervous=(['m_sit_table_idle_nervous_01'], ['m_sit_table_idle_nervous_01']), TableYawn=both('sit_table_idle_yawn'),
    Chair=both('sit_chair_idle_neutral_01', 'sit_chair_idle_neutral_02', 'sit_chair_idle_relaxed_01'), ChairThink=both('sit_chair_gestic_thoughtful', 'sit_chair_idle_scratch_head'),
    ChairNervous=(['m_sit_chair_idle_nervous_01'], ['f_sit_chair_idle_finger nail', 'f_sit_chair_idle_waiting_02']), ChairYawn=both('sit_chair_idle_yawn'),
    SitDown=both('sit_down_chair_01'), StandUp=both('sit_stand_up_chair_01'), Dance=both('dancing_neutral', 'dancing_silly'),
    Wipe=both('work_table'), High=both('work_mid'), HandsOn=both('trolley_idle'), Stoop=both('documents_idle'), Keys=(['m_sit_table_idle_neutral_02@4-17'], ['m_sit_table_idle_neutral_02@4-17']),
    WriteDown=same('m_documents_note@4.1-7.4'), Pay=both('documents_take'), Nod=both('gestic_listen_accept_02'), ChairStill=both('sit_chair_idle_waiting_01'), Grief=(['m_gestic_laugh_extreme@5.3-7.0'], ['m_gestic_laugh_extreme@5.3-7.0']),
)
# How it is played. Once: and then the act after it goes on.
ONCE = dict(AsideLeft='Stand', AsideRight='Stand', JostledLeft='Stand', JostledRight='Stand', JostledBack='Stand', JostledFront='Stand', Staggered='Stand', LooksAfterLeft='Stand', LooksAfterRight='Stand', LetsThrough='Stand',
            Halt='Stand', Sign='Stand', Pay='Stand', ShakeHands='Stand', Hug='Stand', TipCap='Stand', Fright='Stand', Brolly='Stand', Coin='Stand',
            Yes='Stand', No='Stand', Shrug='Stand', Wave='Stand', Cough='Stand', Yawn='Stand', Stretch='Stand', DustOff='Stand', LookRound='Stand', Scratch='Stand', TouchFace='Stand', HandOver='Stand', Knock='Stand',
            HitBack='LieBack', HitFront='LieFront', HitWall='LieWall', HitSide='LieSide', Watch='Stand', StepBack='Stand', Sorry='Stand', Breath='Stand', Nod='Stand', KneelDown='Kneel', KneelUp='Stand', Cover='Stand', TurnsChild='Stand', Turned='Stand', DoubleTake='Stand', Nudge='Stand', ShyWave='Stand',
            ListenDoor='Stand', TryDoor='Stand', Invite='Stand', TableYawn='Table', ChairYawn='Chair', SitDown='Chair', StandUp='Stand', TableDown='Table', TableUp='Stand')
# Act, manner. What is not here is done as always, with the manner's bearing.
IN = {
    ('Talk', 'Brisk'): TALK['Sure'], ('Talk', 'Cross'): TALK['Angry'], ('Talk', 'Merry'): TALK['Excited'], ('Talk', 'Nervous'): TALK['Nervous'], ('Talk', 'Strolling'): TALK['Relaxed'], ('Talk', 'Low'): TALK['Sad'],
    ('Talk', 'Tired'): TALK['Relaxed'], ('Talk', 'Drunk'): same('m_drunk_gestic_01@2-34', 'm_drunk_gestic_02'),
    ('Listen', 'Brisk'): HEAR['Sure'], ('Listen', 'Cross'): HEAR['Angry'], ('Listen', 'Merry'): HEAR['Excited'], ('Listen', 'Nervous'): HEAR['Nervous'], ('Listen', 'Strolling'): HEAR['Relaxed'], ('Listen', 'Low'): HEAR['Sad'],
    ('Listen', 'Drunk'): (['m_idle_drunk_02@1.5-12~', 'm_idle_drunk_02@14-26~'], ['f_idle_drunk_01@1-13~', 'f_idle_drunk_01@13-29~']),
    ('Stand', 'Cross'): (['m_idle_angry_01!', 'stand_fold', 'm_idle_angry_02!'], ['f_idle_angry_01!', 'stand_fold', 'f_idle_angry_02!']), ('Stand', 'Nervous'): (['m_idle_nervous_01!', 'm_idle_nervous_03', 'm_idle_nervous_02!'], ['f_idle_nervous_01@2-26', 'f_idle_finger nail_01', 'f_idle_nervous_02!']),
    ('Stand', 'Low'): (['m_idle_neutral_08@11-17.5*', 'm_idle_neutral_01', 'm_idle_neutral_06@20.5-26*', 'm_idle_neutral_04@4-20'], ['f_idle_neutral_07@35-39.5*', 'f_idle_neutral_01', 'f_idle_waiting_02@12-16*', 'f_idle_neutral_04']), ('Stand', 'Tired'): (['m_idle_neutral_02', 'm_idle_yawn_01', 'm_idle_touch_face_02', 'm_idle_shake_leg_01'], ['f_idle_neutral_02', 'f_idle_yawn_01', 'f_idle_touch_face_01', 'f_idle_shake_leg_01']),
    ('Stand', 'Merry'): (['m_dancing_neutral!', 'm_gestic_laugh_loud!', 'm_claphands_01!'], ['f_dancing_neutral!', 'f_gestic_laugh_loud!', 'f_claphands_01!']),
    ('Stand', 'Drunk'): (['m_idle_drunk_01@13-25~', 'm_idle_drunk_02@1.5-12~', 'm_idle_drunk_02@14-26~'], ['f_idle_drunk_01@1-13~', 'f_idle_drunk_01@13-29~']), ('Stand', 'Brisk'): both('idle_waiting_01'),
    ('Wait', 'Cross'): (['m_idle_waiting_01!', 'stand_fold', 'm_idle_angry_01!'], ['f_idle_waiting_01!', 'stand_fold', 'f_idle_angry_01!']), ('Wait', 'Nervous'): (['m_idle_nervous_01', 'f_waiting_walk'], ['f_idle_nervous_01@2-26', 'f_waiting_walk']),
    ('Wait', 'Low'): (['m_idle_neutral_08@11-17.5*', 'm_idle_neutral_01', 'm_idle_neutral_06@20.5-26*', 'm_idle_neutral_04@4-20'], ['f_idle_neutral_07@35-39.5*', 'f_idle_neutral_01', 'f_idle_waiting_02@12-16*', 'f_idle_neutral_04']), ('Wait', 'Tired'): (['m_idle_neutral_02', 'm_idle_yawn_01', 'm_idle_touch_face_02', 'm_idle_shake_leg_01'], ['f_idle_neutral_02', 'f_idle_yawn_01', 'f_idle_touch_face_01', 'f_idle_shake_leg_01']),
    ('Wait', 'Drunk'): (['m_idle_drunk_01@13-25~', 'm_idle_drunk_02@1.5-12~'], ['f_idle_drunk_01@1-13~', 'f_idle_drunk_01@13-29~']), ('Wait', 'Merry'): (['m_headphones_idle@13-17', 'm_idle_shake_arms_01', 'm_idle_neutral_01'], ['f_idle_move_01', 'f_idle_neutral_01', 'f_dancing_neutral@2-7']),
    ('Sit', 'Nervous'): (['m_sit_chair_idle_nervous_01'], ['f_sit_chair_idle_finger nail', 'f_sit_chair_idle_waiting_02']), ('Laugh', 'Low'): both('gestic_laugh_low'), ('Laugh', 'Merry'): both('gestic_laugh_loud', 'gestic_laugh_extreme'),
    ('Laugh', 'Drunk'): both('gestic_laugh_extreme'),
}
WALKS = {
    'Brisk': (['m_walk_fast_01', 'm_walk_fast_02'], ['f_walk_fast_01', 'f_walk_fast_02']), 'Tired': (['m_walk_slow_01', 'm_walk_slow_02'], ['f_walk_slow_01', 'f_walk_slow_02']), 'Low': (['m_walk_slow_02'], ['f_walk_slow_02']),
    'Cross': (['m_walk_fast_01', 'm_walk_cool_02'], ['f_walk_self-assured', 'f_walk_fast_01']), 'Merry': (['m_walk_funny_01', 'm_walk_funny_02'], ['f_walk_funny_01', 'f_walk_funny_02']), 'Nervous': (['m_walk_funny_02', 'm_walk_fast_01'], ['f_walk_funny_02', 'f_walk_fast_01']),
    'Drunk': (['m_walk_drunk'], ['m_walk_drunk']), 'Limping': (['m_walk_bruised'], ['m_walk_bruised', 'f_walk_bruised']), 'Strolling': (['m_walk_stroll_01', 'm_walk_stroll_02'], ['f_walk_stroll_01', 'f_walk_stroll_02']),
    'Old': (['walk_behind', 'walk_old'], ['walk_old', 'walk_behind']),
}
# These sets show the manner as they are; with the others, what BEARING says is added.
SHOWS = {('Talk', 'Cross'), ('Talk', 'Merry'), ('Talk', 'Drunk'), ('Talk', 'Nervous'), ('Listen', 'Cross'), ('Listen', 'Merry'), ('Stand', 'Cross'),
         ('Wait', 'Cross'), ('Walk', 'Drunk'), ('Walk', 'Limping'), ('Walk', 'Strolling'), ('Walk', 'Old')}
# Whose bearing: joints, the clip that has it, how much of it.
BEARING = {
    'Brisk': [(SPINE, 'm_walk_fast_02', 1.)], 'Tired': [(SPINE, 'm_gestic_talk_excited_02@37-39', .45), (NECK+SKULL, 'm_idle_neutral_08@11-17', .45), ([6, 14], 'm_idle_drunk_01@14-17', 1.)],
    'Low': [(SPINE, 'm_gestic_talk_excited_02@37-39', .75), (NECK+SKULL, 'm_idle_neutral_08@11-17', .95), ([6, 14], 'm_idle_drunk_01@14-17', 1.)], 'Cross': [(SPINE, 'm_gestic_talk_angry_01@7-9', .7), (NECK+SKULL, 'm_gestic_talk_angry_01@7-9', .6)],
    'Merry': [(SPINE, 'f_idle_neutral_08@4-7', .8), (NECK+SKULL, 'f_idle_neutral_03@7-9', .5)], 'Nervous': [(SPINE, 'm_gestic_talk_nervous_01@3-9', 1.), (NECK+SKULL, 'm_gestic_talk_nervous_01@3-9', 1.), ([6, 14], 'f_gestic_talk_angry_02@16-20', 1.)],
    'Drunk': [(SPINE+NECK+SKULL, 'm_idle_drunk_01@14-17', 1.)], 'Limping': [(SPINE+NECK+SKULL, 'm_walk_bruised', 1.)], 'Old': [(SPINE, 'm_gestic_talk_excited_02@37-39', .8), (NECK+SKULL, 'm_idle_neutral_08@11-17', .3)],
}
# Somebody who stands and holds his upper body turned, and when. Knocked to the right, to the left, ahead and back: at its
# furthest, how much of it; + as he is, - seen in a mirror, both: the mean, so that ahead is straight ahead.
TURNED = 'm_idle_look_around_02', 1.6
KNOCKED = [('m_dancing_neutral@16.4-16.6', 1., '+'), ('m_dancing_neutral@16.4-16.6', 1., '-'), ('m_gestic_laugh_extreme@2.4-2.6', .4, '+-'),
           ('m_idle_drunk_01@16.2-16.4', 1., '+-')]
STILL = dict(m='m_idle_neutral_01', f='f_idle_neutral_01')  # against which a bearing is measured

# ------------------------------------------------------------------------------------------------- clips
_kept = {}


def film(name, sex, body, work):
    """A clip on this body: turns against the parent, hips from where it began to stand, 30 a second."""
    key = name, sex
    if key not in _kept:
        g, p = X.motion(name, work)
        q = M.smooth_signs(M.quat(body.turns(np.asarray(g, float))))
        h = np.asarray(p, float)[:, 0].copy()
        h[:, [0, 2]] -= h[0, [0, 2]]
        own = 'm' if sex == 'man' else 'f'
        if name[0] != own:                                  # somebody else's clip: on the same chair, or on these legs
            seat = re.match('._sit_(chair|table)', name)
            h[:, 1] += X.motion(f'{own}_sit_{seat[1]}_idle_neutral_01', work)[1][0, 0, 1]-h[0, 1] if seat else 0
            h = h if seat else h*M.leg_of(body)/M.leg_of(body.man)/(M.WOMAN if name[0] == 'f' else 1.)
        _kept[key] = q, h
    return _kept[key]


def apart(name):
    n, _, span = name.rstrip('*~').partition('@')
    return n, tuple(float(x) for x in span.split('-')) if span else None


def busy(body, q, h):
    """From when to when a body is out of the stand it begins and ends with."""
    _, p = body.pose(M.matrix(q), h)
    off = np.linalg.norm(p[:, [5, 9, 17, 3]]-p[:1, [5, 9, 17, 3]], axis=2).max(1)
    k = np.flatnonzero(off > .05)
    return (max(0, k[0]-6), min(len(q), k[-1]+7)) if len(k) else (0, len(q))


def shown(body, q, h, far=.16, least=1.7, gap=1.0, most=4):
    """The parts of a clip in which one sees it: where hands, head or back are well out of the neutral stand. The takes go
    back to that stand between two gestures, and there everybody looks the same."""
    _, p = body.pose(M.matrix(q), h)
    off = np.linalg.norm(p[:, [9, 17]]-p[:1, [9, 17]], axis=2).max(1)+1.5*np.linalg.norm(p[:, [5, 3]]-p[:1, [5, 3]], axis=2).max(1)
    e = np.flatnonzero(np.diff(np.r_[0, (off > far).astype(int), 0])).reshape(-1, 2)
    out = []
    for a, b in e:
        if out and a-out[-1][1] < gap*M.FPS:
            out[-1][1] = b
        else:
            out.append([a, b])
    out = [(max(0, a-5), min(len(q), b+6)) for a, b in out if b-a > least*M.FPS]
    return sorted(sorted(out, key=lambda e: -off[e[0]:e[1]].sum())[:most]) or [busy(body, q, h)]


def level(body, q, h, much=.5):
    """The head bent sideways half as far: together with a manner's bearing a sad or a tired take looks like a stiff neck."""
    from scipy.spatial.transform import Rotation as R
    g, _ = body.pose(M.matrix(q), h)
    side, ahead = body.rest[5].T@[1., 0, 0], body.rest[5].T@[0, 0, 1.]
    l, f = np.einsum('nij,j->ni', g[:, 5], side), np.einsum('nij,j->ni', g[:, 5], ahead)
    tilt = np.arcsin(np.clip(l[:, 1], -1, 1))               # bent far forward a turn about the nose levels the ears less
    roll = (np.sin(tilt)-np.sin(tilt*(1-much)))/np.maximum(np.abs(np.cross(f, l)[:, 1]), .35)
    half, full = (R.from_rotvec(-f*(roll*k)[:, None]).as_matrix() for k in (.5, 1.))
    if np.abs(np.einsum('nij,nj->ni', full, l)[:, 1]).sum() > np.abs(l[:, 1]).sum():
        half, full = (np.swapaxes(m, 1, 2) for m in (half, full))
    neck, head = half@g[:, 4], full@g[:, 5]
    q = q.copy()
    q[:, 4], q[:, 5] = M.quat(np.swapaxes(g[:, 3], 1, 2)@neck), M.quat(np.swapaxes(neck, 1, 2)@head)
    return M.smooth_signs(q), h


def swaying(body, q, h, much=1.7):
    """The same swaying, further: pelvis and back go so much further from where they are on the whole; the feet stay."""
    from scipy.spatial.transform import Rotation as R
    _, p = body.pose(M.matrix(q), h)
    feet = [p[:, 24].copy(), p[:, 28].copy()]
    q, h = q.copy(), h.copy()
    for j in (0, 1, 2):
        r = R.from_quat(q[:, j])
        mean = r.mean()
        q[:, j] = (mean*R.from_rotvec((mean.inv()*r).as_rotvec()*much)).as_quat()
    m = h.mean(0)
    h[:, [0, 2]] = (m+(h-m)*much)[:, [0, 2]]
    for leg, at in (([None, 22, 23, 24], feet[0]), ([None, 26, 27, 28], feet[1])):
        q, h = to_place(body, q, h, leg, at, np.ones(len(q)))
    return q, h


def piece(name, sex, body, work, whole=False):
    n, span = apart(name)
    q, h = film(n, sex, body, work)
    a, b = (int(span[0]*M.FPS), int(span[1]*M.FPS)) if span else (0, len(q)) if whole else busy(body, q, h)
    return q[a:b+1], h[a:b+1]


def take(name, n, sex, body, work, span=None):
    """Take n of a sentence of Kimodo's on this body, facing ahead when it begins, from where it stands."""
    soma = STAGE.setdefault('soma', None) or STAGE.update(soma=M.Rig(M.B.base())) or STAGE['soma']
    q, hips, _ = M.load(Path(work)/'motion'/'raw'/f'{name}_{n}.npz', soma)
    a, b = (int(span[0]*M.FPS), int(span[1]*M.FPS)) if span else (0, len(q))
    q, hips = q[a:b], hips[a:b]
    q, hips = M.turned(q, hips-hips[0]*[1, 0, 1], -M.heading(q)[0])
    g, _ = soma.pose(M.matrix(q), hips)
    q = M.smooth_signs(M.quat(body.turns(np.einsum('fnij,njk->fnik', g, M.biped(soma, body)))))
    k = M.leg_of(body)/M.leg_of(soma)
    return q, hips*k+[0, body.ankle-soma.j[24, 1]*k, 0]+body.j[0]-body.j[[22, 26]].mean(0)-(soma.j[0]-soma.j[[22, 26]].mean(0))*k


STAGE = {}
DUMMY = dict(man='Male_Adult_07', woman='Female_Adult_09')
# take, what is left out at the beginning; WALL: how far behind them it is.
FALLS = dict(HitBack=('hit_back', 1, 0), HitFront=('hit_front', 1, 0), HitWall=('wall_b', 1, 0), HitSide=('hit_side', 0, .42))
WALL = .35
STEPS = {'StepBack', 'AsideLeft', 'AsideRight', 'JostledLeft', 'JostledRight', 'JostledBack', 'JostledFront', 'Staggered'}
SCENES = dict(
    # Somebody who stands, by Kimodo from the sentences for standing and for a small step back. That he is pushed no word says: it was given
    # as the line of his hips (28 to 32 cm in half a second, .85 m when he is run into, .35 m in one when he makes room), and he found his feet.
    AsideLeft=[('aside_b', 4, (.45, 2.3))], AsideRight=[('aside_b', 4, (.45, 2.3), 'mirror')],
    JostledRight=[('jostle_side2', 0, (.42, 2.1)), ('jostle_side2', 2, (.42, 2.1))], JostledLeft=[('jostle_side2', 0, (.42, 2.1), 'mirror'), ('jostle_side2', 2, (.42, 2.1), 'mirror')],
    JostledBack=[('jostle_behind', 2, (.42, 2.1)), ('jostle_behind', 1, (.42, 2.1))], JostledFront=[('jostle_chest', 2, (.42, 2.2))], Staggered=[('run_into', 0, (.42, 2.6)), ('run_into', 4, (.42, 2.6))],
    TurnsChild=[('turn_child', 0, (.1, 3.9))], Turned=[('turned', 0, (.3, 3.3))],
    KneelDown=[('kneel_down', 0, (.2, 2.35))], Kneel=[('kneel_by', 0, (2., 9.)), ('kneel_shake', 0, (2.2, 7.6)), ('kneel_shake', 4, (2.4, 7.8)), ('kneel_by', 3, (1., 9.))], KneelUp=[('kneel_up', 0, (1.3, 3.7))],
    DoubleTake=[[('double_b', 2, (1.1, 2.4)), ('double_c', 3, (0., 2.9))]], Nudge=[('nudge', 1, (.8, 3.7))], AskName=[('ask_name', 3, (.9, 8.))], ShyWave=[('shy_wave', 4, (0., 2.9)), ('shy_wave', 3, (0., 3.3))], Pretend=[('pretend', 0, (0., 9.9))],
    StepBack=[('step_back', 3, (0., 2.1))], Sorry=[('sorry_a', 3, (0., 2.6)), ('sorry_b', 4, (0., 2.4))], Breath=[('breath', 4, (0., 2.2)), ('breath_b', 3, (0., 2.4))], Frozen=[('frozen', 0, (0., 8.)), ('frozen', 2, (0., 8.))],
    Watch=[('watch', 0, (.3, 2.8)), ('watch_b', 4, (.5, 2.8)), ('watch', 2, (.9, 3.1))],
    Tend=[('tend_a', 1, (1., 8.8)), ('tend_b', 0, (0., 8.8)), ('tend_a', 2, (1.8, 8.8))],
    Halt=[('halt', 0, (0., 3.)), ('halt', 1, (0., 3.1)), ('halt', 3, (0., 3.2))], MoveOn=[('move_on_a', 0, (.9, 4.6)), ('move_on_a', 1, (1.3, 4.6)), ('move_on_a', 3, (1.7, 4.7)), ('move_on_a', 4, (1.6, 4.9))],
    ShakeHands=[('shake', 2, (0., 3.3))], Hug=([('hug', 3, (.35, 4.5))], [('hug', 4, (.35, 4.5))]), TipCap=[('tip_cap', 0, (0., 2.8)), ('tip_cap', 4, (0., 2.9))],
    Fright=[('fright_a', 0, (0., 2.2)), ('fright_a', 1, (0., 2.9)), ('fright_a', 3, (0., 2.4)), ('fright_a', 4, (0., 2.8))],
    Sweep=[('sweep_a', 2, (1., 7.3)), ('sweep_b', 2, (.7, 5.9)), ('sweep_a', 0, (.9, 4.9)), ('sweep_b', 3, (.6, 4.9))], Brolly=[('brolly_up', 1, (.3, 3.))], Coin=[('coin', 1, (0., 3.)), ('coin', 3, (0., 2.9)), ('coin', 4, (0., 3.4))], Winded=[('breath', 4, (0., 2.2)), ('breath_b', 3, (0., 2.4))],
    Bonnet=[('bonnet_b', 4, (2.5, 9.8)), ('bonnet_b', 2, (2.7, 8.5)), ('bonnet_a', 1, (3.2, 9.8))],
    Windows=[('windows', 2, (0., 7.6)), ('windows', 1, (.9, 8.)), ('windows', 3, (0., 8.2)), ('windows', 4, (1., 7.4))], Busk=[('guitar_b', 3, (0., 9.9)), ('guitar_b', 0, (0., 9.9)), ('guitar_a', 4, (0., 9.9))],
    Snow=[('snow_a', 2, (0., 8.9)), ('snow_a', 3, (1.5, 8.6)), ('snow_a', 0, (1.4, 9.6))],
    Cover=[('cover', 3, (0., 4.3))], LetsThrough=[('through_t', 4, (0., 3.4)), ('through_t', 0, (0., 3.4))], Aghast=([('aghast_a', 1, (0., 4.2)), ('aghast_b', 2, (2.1, 4.7)), ('aghast_c', 3, (.9, 6.2))], [('aghast_a', 1, (0., 4.2)), ('aghast_b', 0, (1.6, 5.3)), ('aghast_b', 2, (2.1, 4.7))]),
)


def flesh(sex, body, work):
    if sex not in STAGE:
        STAGE[sex] = E.Flesh(X.avatar(DUMMY[sex], work), body)
    return STAGE[sex]


def fallen(act, sex, body, work):
    """A fall, and as Lie.. how it ends."""
    if (act, sex) not in STAGE:
        name, n, late = FALLS[act]
        STAGE[act, sex] = E.fall(flesh(sex, body, work), *take(name, n, sex, body, work), WALL if act == 'HitWall' else None, late)
    return STAGE[act, sex]


def faced(body, q, h):
    """The same without the turn on the spot: whoever moves them turns them (steps, shoulders and head stay)."""
    from scipy.spatial.transform import Rotation as R
    f = M.matrix(q[:, 0])@body.rest[0].T@[0, 0, 1.]
    a = np.unwrap(np.arctan2(f[:, 0], f[:, 2]))
    back = R.from_rotvec(np.stack([0*a, -a, 0*a], 1))
    q, h = q.copy(), h.copy()
    q[:, 0] = (back*R.from_quat(q[:, 0])).as_quat()
    return M.smooth_signs(q), back.apply(h-h.mean(0)*[1, 0, 1]), np.stack([0*a, 0*a, a[0]-a], 1)


def stepped(q, h):
    """The same without the way they go: that is for whoever moves them. What is left is the swaying of a step."""
    from scipy import ndimage
    way = ndimage.gaussian_filter1d(h, 4., axis=0, mode='nearest')*[1, 0, 1]
    way -= way[0]
    return q, h-way, np.stack([way[:, 2], -way[:, 0], 0*way[:, 0]], 1)


def mirrored(body, q, h):
    """All of it seen in a mirror: what the left side did the right one does."""
    g, _ = body.pose(M.matrix(q), h)
    other = [0, 1, 2, 3, 4, 5, *range(14, 22), *range(6, 14), 26, 27, 28, 29, 22, 23, 24, 25]
    g = np.array([-1, 1, 1.])[:, None]*g[:, other]*[1, 1, -1]
    return M.smooth_signs(M.quat(body.turns(g))), h*[-1, 1, 1]


def by_twos(act, sex, body, work):
    """A walk with an arm round somebody, or a hand on a child's back: the wrist is put where the other one is."""
    name, goal, elbow = TWOS[act]
    b = M.taken(name, Path(work)/'motion', M.Rig(M.B.base()), body)
    if act == 'BackAway':                                   # the way it goes is ahead by now, and the face behind
        from scipy.spatial.transform import Rotation as R
        b['q'][:, 0] = (R.from_rotvec([0, np.pi, 0])*R.from_quat(b['q'][:, 0])).as_quat()
        b['q'], b['hips'] = M.smooth_signs(b['q']), b['hips']*[-1, 1, -1]
    for arm, at, bent, hand in goal if isinstance(goal, list) else [(ARM_R, goal, elbow, STRAIGHT)] if goal else []:
        b['q'], b['hips'] = at_grip(body, b['q'], b['hips'], arm, at, bent, hand)
    return b


def at_grip(body, q, h, arm, at, elbow=None, hand=None):
    return to_place(body, q, h, arm, h*[0, 0, 0]+np.array(at)*[1, M.leg_of(body)/M.leg_of(body.man), 1], np.ones(len(q)), elbow, hand)


# How a hand is held: in one line with the forearm; or where its fingers go and what the palm looks at.
STRAIGHT, UNDER = 'straight', ((.35, .05, 1), (0, 1, 0))
BAR = ((0, -.35, 1), (0, -1, -.35))                         # over a handlebar, the palm down on it
# The poles of a stretcher: at the end of hanging arms, behind the one and before the other.
TRAY = (.24, 1.16, .30)                                     # the wrist under a tray
poles = lambda z: [(ARM_R, (-.27, .83, z), None, STRAIGHT), (ARM_L, (.27, .83, z), None, STRAIGHT)]


# The other one's far shoulder; between a child's shoulder blades.
TWOS = dict(Leads=('leads', (-.66, 1.31, -.10), (0, .1, -1)), Led=('led', None, None), WithChild=('with_child', (-.36, 1.02, -.04), None), ChildAlong=('walk_child', None, None), BackAway=('back_off', None, None),
            BearFore=('bear_aft', poles(-.10), None), BearAft=('bear_aft', poles(.07), None), Trolley=('trolley', [(ARM_R, (-.22, 1., .42), None, BAR), (ARM_L, (.22, 1., .42), None, BAR)], None), InCustody=('arm_led', None, None), ByTheArm=('tray_walk', [(ARM_R, (-.40, 1.14, .03), None, STRAIGHT)], None), Tray=('tray_walk', [(ARM_L, TRAY, None, UNDER)], None))


def joined(a, b, over=9):
    """One take after the other, the second coming in while the first goes out."""
    k = np.arange(1, over+1)/(over+1)
    k = k*k*(3-2*k)
    q = M.mix(a[0][-over:], b[0][:over], k[:, None, None])
    h = a[1][-over:]*(1-k[:, None])+b[1][:over]*k[:, None]
    return M.smooth_signs(np.concatenate([a[0][:-over], q, b[0][over:]])), np.concatenate([a[1][:-over], h, b[1][over:]])


def scene(act, sex, body, work):
    out = []
    knees = lambda q, h: body.pose(M.matrix(q), h)[1][:, [23, 27]].mean(1)
    takes = SCENES[act]
    for t in takes[sex != 'man'] if isinstance(takes, tuple) else takes:
        q, h = joined(*[take(*e[:2], sex, body, work, e[2]) for e in t]) if isinstance(t, list) else take(*t[:2], sex, body, work, t[2])
        if len(t) > 3 and t[3] == 'mirror':
            q, h = mirrored(body, q, h)
        went = None
        f = flesh(sex, body, work)
        h = E.on_ground(f, q, h)
        q, h = E.keep_out(f, q, h, (0, 1, 0), 0., 3)
        if act == 'Turned':
            q, h, went = faced(body, q, h)
        if act in STEPS:
            q, h, went = stepped(q, h)
        if act == 'ShakeHands':                             # .8 m apart, their hands meet half way
            much = np.clip((body.pose(M.matrix(q), h)[1][:, 17, 2]-h[:, 2]-.10)/.16, 0, 1)
            q, h = to_place(body, q, h, ARM_R, h*[1, 0, 1]+np.array([-.05, 1.02*M.leg_of(body)/M.leg_of(body.man), .30]), much*much*(3-2*much))
        if act == 'Snow':                                   # both hands stay on the shovel, but not turned back to front
            for arm in (ARM_L, ARM_R):
                q, h = to_place(body, q, h, arm, body.pose(M.matrix(q), h)[1][:, arm[3]], np.ones(len(q)), None, STRAIGHT)
        if act == 'Busk':                                   # the left hand is at the neck, the right one over the hole; there they move as they did
            up = [1, M.leg_of(body)/M.leg_of(body.man), 1]
            for arm, at in ((ARM_L, (.40, 1.20, .27)), (ARM_R, (-.07, 1.03, .22))):
                own = body.pose(M.matrix(q), h)[1][:, arm[3]]
                q, h = to_place(body, q, h, arm, np.array(at)*up+(own-own.mean(0))*(.35 if arm is ARM_L else .8), np.ones(len(q)))
        if act.startswith('Kneel') or act == 'Tend':                         # their knees stay where they went down
            k = knees(q, h)
            h = h-(k[-1 if act == 'KneelDown' else 0]-[0, 0, KNEES])*[1, 0, 1]
        out.append((q, h) if went is None else (q, h, went))
    return out


KNEES = .12


def done(act, sex, body, work):
    """The first piece of an act, turns and hips: for what is made to lie in its hands."""
    if act in TWOS:
        b = by_twos(act, sex, body, work)
        return b['q'], b['hips']
    if act in SETS:
        return piece(SETS[act][sex != 'man'][0], sex, body, work, act in ONCE)
    return (parts(act, sex, body, work) if act in BUILT else scene(act, sex, body, work))[0][:2]


# ------------------------------------------------------------------------------------------------- put together
SAYS = ['f_gestic_talk_nervous_02', 'f_gestic_talk_excited_01', 'f_gestic_talk_self-assured_01', 'f_moderate_01', 'm_gestic_talk_excited_02', 'm_moderate_01', 'f_gestic_talk_nervous_01', 'f_gestic_talk_excited_02',
        'm_gestic_talk_self_assured_02', 'm_gestic_talk_nervous_01', 'f_gestic_talk_neutral_03', 'm_gestic_talk_neutral_05', 'm_gestic_talk_excited_01', 'f_gestic_talk_angry_01']


def over(body, low, high, joints):
    """The joints of one film on the body of another; as long as the shorter. Back and neck stand in the room as they did,
    whatever the seat does under them; arms hang on the chest there is."""
    n = min(len(low[0]), len(high[0]))
    q, h = low[0][:n].copy(), low[1][:n]
    q[:, joints] = high[0][:n, joints]
    root = min(joints)
    if root in (1, 4):
        a, _ = body.pose(M.matrix(low[0][:n]), h)
        b, _ = body.pose(M.matrix(high[0][:n]), h)
        q[:, root] = M.quat(np.swapaxes(a[:, body.parent[root]], 1, 2)@b[:, root])
    return M.smooth_signs(q), h


WRIST = np.radians(80)                                     # bent and turned together, against the forearm


def to_place(body, q, h, arm, goal, much, elbow=None, palm=None):
    """An arm so that its wrist is at goal, as far as much says (0..1 a frame): the elbow stays on the side it is on, or goes
    towards elbow. As shoes are planted on the ground, a hand is put on the table."""
    from scipy.spatial.transform import Rotation as R
    up, low, hand = arm[1], arm[2], arm[3]
    g, p = body.pose(M.matrix(q), h)
    s, e, w = p[:, up], p[:, low], p[:, hand]
    t = w+(goal-w)*much[:, None]
    a, b = np.linalg.norm(e-s, axis=1), np.linalg.norm(w-e, axis=1)
    unit = lambda v: v/np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1e-9)
    d = np.clip(np.linalg.norm(t-s, axis=1), np.abs(a-b)+.01, (a+b)*.995)
    x = unit(t-s)
    back = lambda i: g[:, i]@body.rest[i].T@np.array([0, 0, -1.])           # there an elbow points, in the pack's own captures
    bend = e-s if elbow is None else np.broadcast_to(np.array(elbow, float), x.shape)
    if elbow is None:                                       # an arm nearly straight does not say where its elbow points
        far = np.linalg.norm(bend-(bend*x).sum(1, keepdims=True)*x, axis=1, keepdims=True)
        bend = bend+back(up)*np.clip(.05-far, 0, .05)*2
    side = unit(bend-(bend*x).sum(1, keepdims=True)*x)
    c = (a*a+d*d-b*b)/(2*a*d)
    e2 = s+x*(a*c)[:, None]+side*(a*np.sqrt(np.maximum(1-c*c, 0)))[:, None]
    w2 = s+x*d[:, None]

    def bring(u, v):                                        # the shortest turn from one way to another
        u, v = unit(u), unit(v)
        k = np.cross(u, v)
        return R.from_quat(np.concatenate([k, 1+(u*v).sum(1, keepdims=True)], 1)).as_matrix()
    one = bring(e-s, e2-s)
    two = bring(np.einsum('nij,nj->ni', one, w-e), w2-e2)@one
    # The elbow bends in its own plane: the bones turn about themselves with it, as far as the arm was moved.
    G = {up: one@g[:, up], low: two@g[:, low], hand: g[:, hand].copy()}
    for i, way in ((up, e2-s), (low, w2-e2)):
        hinge = M.framed(way, side)@M.framed(body.j[i+1]-body.j[i], np.array([0, 0, -1.])).T@body.rest[i]
        turn = R.from_matrix(hinge@np.swapaxes(G[i], 1, 2)).as_rotvec()
        G[i] = R.from_rotvec(turn*much[:, None]).as_matrix()@G[i]
    # The hand keeps its way in the room, as far as a wrist goes.
    straight = G[low]@body.rest[low].T@body.rest[hand]
    if palm is not None:
        want = straight
        if palm != STRAIGHT:
            finger, thumb = (body.j[arm[k]]-body.j[hand] for k in (4, 6))
            looks = np.cross(finger, thumb)*(1 if arm is ARM_L else -1)
            want = M.framed(*(np.array(v, float) for v in palm))@M.framed(finger, looks).T@body.rest[hand]
        turn = R.from_matrix(want@np.swapaxes(G[hand], 1, 2)).as_rotvec()
        G[hand] = R.from_rotvec(turn*much[:, None]).as_matrix()@G[hand]
    loose = R.from_matrix(G[hand]@np.swapaxes(straight, 1, 2)).as_rotvec()
    wide = np.linalg.norm(loose, axis=1, keepdims=True)
    give = np.maximum(wide-WRIST, 0)/np.maximum(wide, 1e-6)*much[:, None]
    G[hand] = R.from_rotvec(-loose*give).as_matrix()@G[hand]
    q = q.copy()
    q[:, up] = M.quat(np.swapaxes(g[:, body.parent[up]], 1, 2)@G[up])
    q[:, low] = M.quat(np.swapaxes(G[up], 1, 2)@G[low])
    q[:, hand] = M.quat(np.swapaxes(G[low], 1, 2)@G[hand])
    return M.smooth_signs(q), h


def on_table(body, q, h, at=(-.17, .815, .40), low=.80, high=1.0):
    """The right hand of who drinks or eats rests on the table between whiles; lifted, it goes as it was taken."""
    _, p = body.pose(M.matrix(q), h)
    much = 1-np.clip((p[:, 17, 1]-low)/(high-low), 0, 1)
    much = much*much*(3-2*much)
    return to_place(body, q, h, ARM_R, h+np.array(at)-[0, 1, 0]*h, much)


def seated_talk(sex, body, work, base, clear, before, want=4):
    """Of those who talk standing: legs and seat of one who sits, and of the talk what keeps both hands over the table (or
    the lap), for as long as it does."""
    lq, lh = film(base, sex, body, work)
    found = []
    for n in SAYS:
        q, _ = film(n, sex, body, work)
        r, s = over(body, (lq, lh) if len(q) <= len(lq) else (np.repeat(lq[:1], len(q), 0), np.repeat(lh[:1], len(q), 0)), (q, None), UPPER)
        _, p = body.pose(M.matrix(r), s)
        ok = (p[:, [9, 17], 1].min(1) > clear) & (p[:, [9, 17], 2].min(1)-p[:, 0, 2] > before)
        e = np.flatnonzero(np.diff(np.r_[0, ok.astype(int), 0])).reshape(-1, 2)
        for a, b in e:
            if b-a > 3.2*M.FPS:
                b = min(b, a+9*M.FPS)
                move = np.linalg.norm(np.diff(p[a:b, [9, 17]], axis=0), axis=2).mean()
                found.append((-(b-a)*min(move, .012), n, r[a:b], s[a:b]))
    found.sort(key=lambda f: f[0])
    out, used = [], {}
    for _, n, q, h in found:
        if used.get(n, 0) < 1:
            used[n] = 1
            out.append((q, h))
        if len(out) == want:
            break
    assert out, (sex, base)
    return out


def parts(act, sex, body, work):
    """The acts that are put together out of two clips. Seated: talk, listening with a nod, laughing, drinking, eating."""
    if act in FALLS:
        return [fallen(act, sex, body, work)]
    if act[:3] == 'Lie':
        q, h = fallen('Hit'+act[3:], sex, body, work)
        return [(np.repeat(q[-1:], 45, 0), np.repeat(h[-1:], 45, 0))]
    if act in SCENES:
        return scene(act, sex, body, work)
    s = 'm' if sex == 'man' else 'f'
    f = lambda n: film(n, sex, body, work)
    cut = lambda n, a, b: tuple(x[int(a*M.FPS):int(b*M.FPS)] for x in f(n))
    if act == 'TableTalk':
        return seated_talk(sex, body, work, s+'_sit_table_idle_neutral_01', .76, .10)
    if act == 'ChairTalk':
        return seated_talk(sex, body, work, s+'_sit_chair_idle_neutral_01', .64, .04)
    if act in ('TableHear', 'ChairHear'):
        base = f(f'{s}_sit_{act[:5].lower()}_idle_neutral_0{2 if act[0] == "T" else 1}')
        nod = [f(f'{s}_gestic_listen_{n}') for n in ('accept_05', 'neutral_01')]
        at, out = 45, []
        for q, h in nod:
            m = min(len(q), len(base[0])-at, 14*M.FPS)
            out.append(over(body, (base[0][at:at+m], base[1][at:at+m]), (q, h), NECK+SKULL))
        return out
    if act == 'ChairLaugh':
        q, h = f(s+'_gestic_laugh_loud')
        return [over(body, f(s+'_sit_chair_idle_neutral_01'), (q, h), SPINE+NECK+SKULL)]
    if act == 'TableDrink':
        q, h = f(s+'_drink_drinking')
        n = min(len(q), 22*M.FPS)
        base = f(s+'_sit_table_idle_neutral_01')
        return [on_table(body, *over(body, base, (q[:n], h[:n]), ARM_R+NECK+SKULL))]
    if act == 'TableEat':
        q, h = f(s+'_drink_drinking')                       # to the mouth and back, again and again
        up = body.pose(M.matrix(q), h)[1][:, 17, 1] > 1.15
        base, out = f(s+'_sit_table_idle_neutral_02'), []
        for a, b in np.flatnonzero(np.diff(np.r_[0, up.astype(int), 0])).reshape(-1, 2):
            if M.FPS*.4 < b-a:
                a, b = max(0, a-45), min(len(q), min(b, a+2*M.FPS)+45)
                out.append(on_table(body, *over(body, (base[0][30:], base[1][30:]), (q[a:b], None), ARM_R[:4]+SKULL)))
        return out[:4]
    if act == 'Pull':
        hold, high = f(s+'_drink_idle'), cut(s+'_work_mid', 1.5, 10)
        other = [0, 1, 2, 3, 4, 5, *range(14, 22), *range(6, 14), 26, 27, 28, 29, 22, 23, 24, 25]
        g, _ = body.pose(M.matrix(hold[0]), hold[1])        # seen in a mirror: what the right hand held the left one holds
        g = np.array([-1, 1, 1.])[:, None]*g[:, other]*[1, 1, -1]
        return [over(body, (M.quat(body.turns(g)), hold[1]*[-1, 1, 1]), high, ARM_R+SPINE+NECK+SKULL)]
    if act == 'HandsOn':                                    # the arms of one who has both hands on a table, standing at it
        q, h = over(body, f(s+'_idle_neutral_02'), f('m_sit_table_idle_neutral_02'), ARM_L+ARM_R)
        n = min(len(q), 14*M.FPS)
        q, h = q[:n], h[:n]
        _, p = body.pose(M.matrix(q), h)
        for arm in (ARM_L, ARM_R):
            w = p[:, arm[3]]
            goal = np.stack([w[:, 0]*.75, np.full(n, 1.03), np.clip(w[:, 2], .30, .46)], 1)
            q, h = to_place(body, q, h, arm, goal, np.ones(n))
        return [(q, h)]
    if act == 'Sign':                                       # bends to it, signs, and up again
        a, b = cut(s+'_documents_in', 1.1, 3.7), cut(s+'_documents_out', 0, 2.8)
        return [joined(a, (b[0], b[1]+(a[1][-1]-b[1][0])*[1, 0, 1]))]
    if act == 'TrayStand':
        return [at_grip(body, *cut(s+'_idle_neutral_02', 0, 14), ARM_L, TRAY, None, UNDER)]
    if act in ('HoldFore', 'HoldAft'):
        q, h = cut(s+'_idle_neutral_02', 0, 12)
        for arm, at, _, hand in poles(-.10 if act == 'HoldFore' else .07):
            q, h = at_grip(body, q, h, arm, at, None, hand)
        return [(q, h)]
    if act in ('TableDown', 'TableUp'):
        return None
    return None


# ------------------------------------------------------------------------------------------------- for the file
SET = np.dtype([('clip', '<u2', 6), ('n', 'u1'), ('how', 'u1'), ('rest', 'u1'), ('own', 'u1')])       # how: 0 each look's own, 1 on and on, 2 once, 3 walks


BUILT = {'TableTalk', 'ChairTalk', 'TableHear', 'ChairHear', 'ChairLaugh', 'TableDrink', 'TableEat', 'Pull', 'TableDown', 'TableUp', 'HoldFore', 'HoldAft', 'Sign', 'TrayStand'}      # by parts()
GOING = set()                                               # these walk


def leant(body, turns):
    """How back, neck, head and shoulders are turned in the room for one whose pelvis is straight, against how they are at rest:
    30 matrices, those of legs and arms are not. turns: frames x 30; the mean of them."""
    from scipy.spatial.transform import Rotation as R
    q = np.stack([R.from_quat(turns[:, j]).mean().as_matrix() for j in range(30)])
    g = [np.eye(3)@body.rest[0]]
    for j in range(1, 30):
        g.append(g[body.parent[j]]@q[j])
    return np.stack([a@b.T for a, b in zip(g, body.rest)])


def seen_in_mirror(e):
    s = np.diag([-1., 1, 1])
    e = np.stack([s@x@s for x in e])
    e[[ARM_L[0], ARM_R[0]]] = e[[ARM_R[0], ARM_L[0]]]
    return e


def against(body, e):
    """And back again: each against its parent."""
    g = np.stack([a@b for a, b in zip(e, body.rest)])
    return M.quat(np.stack([g[0]]+[g[body.parent[j]].T@g[j] for j in range(1, 30)])[None])[0]


class Sets:
    def __init__(self, reel):
        self.reel, self.work, self.bodies = reel, reel.work, reel.bodies
        self.table = np.zeros((len(ACTS), len(MANNERS), 2), SET)
        self.done = {}

    def put(self, key, q, h, sex, own=False, went=None):
        """One piece into the motion picture; the same one only once."""
        if key not in self.done:
            body = self.bodies[sex]
            q, h, fps = M.fewest(body, M.smooth_signs(q), h, False)
            if went is not None:
                t = np.linspace(0, len(went)-1, len(q))
                went = np.stack([np.interp(t, np.arange(len(went)), e) for e in went.T], 1)
            self.done[key] = self.reel.add(('piece',)+key, dict(q=q, hips=h, step=0., kind='O' if own else 'o', fps=fps, beats=1, name=key[0], went=went), body)
        return self.done[key]

    def pieces(self, act, names, sex, manner=None):
        body, once = self.bodies[sex], act in ONCE
        made = parts(act, sex, body, self.work)
        if made is not None:
            return [self.put((f'{act}{i}', sex), e[0], e[1], sex, went=e[2] if len(e) > 2 else None) for i, e in enumerate(made)]
        out = []
        fit = lambda n, q, h: swaying(body, q, h) if '~' in n else level(body, q, h) if manner in ('Low', 'Tired') or act in ('TalkSad', 'HearSad') else (q, h)
        for n in names[sex != 'man']:
            if n in M.CLIPS or n in M.MORE:                 # Kimodo's
                out.append(self.reel.clip(n, sex))
            elif n.endswith('!'):                           # only where one sees it
                q, h = film(n[:-1], sex, body, self.work)
                out += [self.put((n, sex, a), *fit(n, q[a:b+1], h[a:b+1]), sex) for a, b in shown(body, q, h)]
            else:
                q, h = piece(n, sex, body, self.work, once)
                out.append(self.put((n, sex, once, manner in ('Low', 'Tired') or act in ('TalkSad', 'HearSad')), *fit(n, q, h), sex, '*' in n))
        return out[:6]

    def fill(self):
        r = self.reel
        for k, sex in enumerate(('man', 'woman')):
            for i, act in enumerate(ACTS):
                if act in TWOS:
                    key = act, sex
                    r.add(key, by_twos(act, sex, self.bodies[sex], self.work), self.bodies[sex])
                    for j in range(len(MANNERS)):
                        self.set(i, j, k, [r.names[key]], 3, act, True)
                elif i >= OLD and act not in SETS and act not in SCENES and act not in FALLS and act[:3] != 'Lie' and act not in BUILT:
                    walks = act in GOING                    # no motion of its own yet: it is done by walking or by standing there
                    print('act without a motion:', act, sex, flush=True)
                    q = [r.walk(('m' if k == 0 else 'f')+'_walk_neutral_02', sex)] if walks else self.pieces('Reach', SETS['Reach'], sex)
                    for j in range(len(MANNERS)):
                        self.set(i, j, k, q, 3 if walks else 1, act)
                elif i >= OLD:
                    q = self.pieces(act, SETS['SitDown'] if act == 'TableDown' else SETS['StandUp'] if act == 'TableUp' else SETS.get(act), sex)
                    how = 2 if act in ONCE else 1
                    for j in range(len(MANNERS)):
                        self.set(i, j, k, q, how, act, act in FALLS or act in SCENES or act[:3] == 'Lie')
            for (act, manner), names_ in IN.items():
                self.set(ACTS.index(act), MANNERS.index(manner), k, self.pieces(act, names_, sex, manner), 1, act, (act, manner) in SHOWS)
            for manner, names_ in WALKS.items():
                q = [r.clip(n, sex) if n in M.MORE or n in M.CLIPS else r.walk(n, sex) for n in names_[k]]
                for act in ('Walk', 'Hurry') if manner in ('Tired', 'Low', 'Drunk', 'Limping', 'Old', 'Strolling') else ('Walk',):
                    self.set(ACTS.index(act), MANNERS.index(manner), k, q, 3, act, ('Walk', manner) in SHOWS)

    def set(self, act, manner, sex, clips, how, name, own=False):
        s = self.table[act, manner, sex]
        assert 0 < len(clips) <= 6 and max(clips) < 65535, name
        s['clip'][:len(clips)], s['n'], s['how'], s['rest'], s['own'] = clips, len(clips), how, ACTS.index(ONCE.get(name, 'Stand')), own

    def bents(self):
        """Six times a man and a woman: the shoulders turned with the left one ahead, with the right one; and what the upper
        body of one who is knocked to the right, to the left, ahead and back does more than one who stands."""
        from scipy.spatial.transform import Rotation as R
        rows = np.zeros((12, 32, 4))
        rows[:, :30, 3] = 1
        for k, sex in enumerate(('man', 'woman')):
            body = self.bodies[sex]
            still = leant(body, film(STILL[sex[0].replace('w', 'f')], sex, body, self.work)[0])
            name, at = TURNED
            e = leant(body, film(name, sex, body, self.work)[0][[int(at*M.FPS)]])
            e[SKULL] = still[SKULL]                         # the face stays on the way, the neck between the two
            e[NECK] = R.from_matrix(np.concatenate([e[3:4], e[SKULL]])).mean().as_matrix()
            sides = [e, seen_in_mirror(e)]
            sides.sort(key=lambda x: (x[3]@[0, 0, 1.])[0])
            for i, x in enumerate(sides):
                rows[i*2+k, :30] = against(body, x)
            for i, (name, much, seen) in enumerate(KNOCKED):
                b = leant(body, piece(name, sex, body, self.work)[0])
                for j in SPINE+NECK:                        # against one who stands, both as they are or both in the mirror
                    d = [R.from_quat(against(body, f(still))[j]).inv()*R.from_quat(against(body, f(b))[j])
                         for f, on in ((np.array, '+' in seen), (seen_in_mirror, '-' in seen)) if on]
                    rows[4+i*2+k, j] = R.from_rotvec(R.concatenate(d).mean().as_rotvec()*much).as_quat()
        return rows

    def bearings(self):
        """A row for each manner and sex: what turns the joints of the neutral stand into that bearing."""
        from scipy.spatial.transform import Rotation as R
        rows = np.zeros((len(MANNERS)*2, 32, 4))
        rows[:, :30, 3] = 1
        mean = lambda q: R.from_quat(q).mean()
        for i, m in enumerate(MANNERS):
            for k, sex in enumerate(('man', 'woman')):
                body = self.bodies[sex]
                for joints, name, much in BEARING.get(m, ()):
                    q, h = piece(name, sex, body, self.work)
                    still = film(STILL[name[0]], sex, body, self.work)[0]
                    if name.startswith(('m_walk', 'f_walk')):
                        still = film(name[0]+'_walk_neutral_02', sex, body, self.work)[0]
                    for j in joints:
                        d = (mean(still[:, j]).inv()*mean(q[:, j])).as_rotvec()*much
                        if j < 6 and m != 'Limping':        # forward and back; sideways is what that one did just then
                            d = body.rest[j].T@((body.rest[j]@d)*[1, 0, 0])
                        rows[i*2+k, j] = R.from_rotvec(d).as_quat()
        return rows
