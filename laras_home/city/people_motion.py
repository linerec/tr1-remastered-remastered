"""How the people of Kingsmere move: captured clips of Microsoft Rocketbox where there are any (rocketbox.py), and takes of
NVIDIA Kimodo (kimodo-soma-rp, see ../motions/NOTICE.md) for the rest; their sentences are below. Nobody typed a keyframe.

    run.py people_motion job FOLDER           the sentences and the straight lines walked, for kimodo_board's gen.py

A loop is cut where the pose and its speed come back to themselves; what is left of the difference is spread over the
clip. The hips keep their sway but lose the way they went, so walking at stride/length of the clip keeps the shoes still.
"""
import json
import math
import sys
from pathlib import Path

import numpy as np

FPS = 30
# name: (kind, seconds, metres a second, sentence). kind: w gait loop, l loop in one place, s once and hold the end.
CLIPS = {
    # ways of walking
    'walk_man': ('w', 9, 1.32, 'A man walks forward at a normal relaxed pace with arms swinging naturally at the sides.'),
    'walk_woman': ('w', 9, 1.25, 'A woman walks forward at a normal pace, light on her feet, arms swinging gently.'),
    'walk_brisk': ('w', 9, 1.65, 'A person walks forward briskly with long energetic steps, on the way to work.'),
    'walk_stroll': ('w', 10, .85, 'A person strolls forward slowly and casually, relaxed, enjoying the day.'),
    'walk_old': ('w', 10, .62, 'An old man walks forward slowly and stiffly with short steps, his arms swinging a little at his sides.'),
    'walk_child': ('w', 9, 1.25, 'A happy child walks forward with light bouncy steps, swinging the arms playfully.'),
    'walk_teen': ('w', 9, 1.15, 'A teenager walks forward with a lazy cool swagger, shoulders slouched and swaying.'),
    'walk_pockets': ('w', 9, 1.15, 'A person walks forward casually with both hands in the jacket pockets.'),
    'walk_rain': ('w', 9, 1.55, 'A person hurries forward through heavy rain, head down, shoulders hunched, arms held close to the body.'),
    'walk_heels': ('w', 9, 1.15, 'A woman walks forward confidently and elegantly in high heels, hips swaying.'),
    'walk_heavy': ('w', 9, 1.1, 'A heavy overweight man walks forward with a wide waddling gait.'),
    'walk_pram': ('w', 9, 1.0, 'A person walks forward pushing a baby pram, both hands holding the handle in front at waist height.'),
    'walk_dog': ('w', 9, 1.1, 'A person walks forward with the right hand held out in front at waist height, holding a dog on a lead.'),
    'walk_sack': ('w', 9, 1.0, 'A dock worker walks forward carrying a heavy sack on the right shoulder, holding it with the right hand.'),
    'skip': ('w', 8, 1.7, 'A child skips forward happily.'),
    'hurry': ('w', 8, 1.95, 'A person walks forward very fast in a great hurry, almost running, arms pumping.'),
    'jog': ('w', 8, 2.6, 'A person jogs forward at a steady pace.'),
    # Over so long a line the model stands still and glides: these two find their own way and pace.
    'run': ('w', 5, 0, 'A person runs forward fast in a straight line.'),
    'flee': ('w', 5, 0, 'A terrified person sprints forward in panic, running for their life.'),
    # standing about
    'stand_a': ('l', 10, 0, 'A person stands still in a relaxed pose, shifting the weight slightly and slowly looking around.'),
    'stand_b': ('l', 10, 0, 'A woman stands still with the weight on one leg, calmly looking around.'),
    'stand_fold': ('l', 10, 0, 'A person stands still with the arms folded across the chest, looking around.'),
    'stand_pockets': ('l', 10, 0, 'A person stands still and relaxed with both thumbs hooked into the front of the belt.'),
    'stand_hips': ('l', 9, 0, 'A person stands with the hands on the hips, looking around.'),
    'stand_child': ('l', 9, 0, 'A bored child stands in place, fidgeting and swinging the arms a little.'),
    'wait_a': ('l', 10, 0, 'A person stands waiting for a bus, looks down the road, then checks the wristwatch on the left arm.'),
    'wait_b': ('l', 10, 0, 'A person stands waiting impatiently, rocking on the heels and tapping one foot.'),
    'browse': ('l', 10, 0, 'A person stands and looks into a shop window, leaning forward slightly with the hands behind the back.'),
    'smoke': ('l', 10, 0, 'A person stands and smokes a cigarette with the right hand, bringing it to the mouth and lowering it again.'),
    'read_stand': ('l', 9, 0, 'A person stands still and reads a newspaper held open with both hands in front of the chest.'),
    'stand_pram': ('l', 9, 0, 'A person stands still with both hands on the handle of a pram in front at waist height.'),
    'hold': ('l', 8, 0, 'A person stands still and holds a candle upright in front of the chest with the right hand, the left arm hanging down.'),
    # company
    'talk_a': ('l', 10, 0, 'A person stands and talks to a friend, gesturing naturally with both hands.'),
    'talk_b': ('l', 10, 0, 'A person stands and chats calmly, moving one hand now and then while speaking.'),
    'talk_c': ('l', 10, 0, 'A person stands and tells a story with lively hand movements.'),
    'listen_a': ('l', 10, 0, 'A person stands listening to a friend, nodding the head now and then.'),
    'listen_b': ('l', 10, 0, 'A person stands with folded arms listening to someone, nodding slowly.'),
    'laugh': ('l', 9, 0, 'A person stands and laughs heartily at a joke, bending forward a little.'),
    # sitting, leaning
    'sit_a': ('l', 10, 0, 'A person sits on a bench with the hands resting on the thighs, looking around calmly.'),
    'sit_read': ('l', 10, 0, 'A person sits on a chair and reads a newspaper held open with both hands.'),
    'sit_talk': ('l', 10, 0, 'A person sits on a chair and talks to someone, gesturing with the hands.'),
    'lean_a': ('l', 10, 0, 'A person stands leaning back against a wall with the arms folded and the ankles crossed.'),
    'lean_b': ('l', 10, 0, 'A person leans back casually against a wall with the hands in the pockets.'),
    # at something
    'eat': ('l', 10, 0, 'A person stands and eats chips from a paper bag held in the left hand, taking them with the right hand.'),
    'phone': ('l', 10, 0, 'A person stands and talks on the telephone, holding the receiver to the right ear with the right hand.'),
    'look_up': ('l', 8, 0, 'A person stands with the head tilted back and looks up at the sky in wonder.'),
    'point': ('l', 6, 0, 'A person stands and points at something far ahead with the outstretched right arm.'),
    'work': ('l', 9, 0, 'A worker digs with a shovel, scooping and throwing earth to the side.'),
    # frightened
    'cower': ('l', 7, 0, 'A frightened person crouches down low, covering the head with both arms, trembling.'),
    'fall': ('s', 4, 0, 'A person is hit hard, falls backwards onto the ground and lies still on the back.'),
    'get_up': ('s', 5, 0, 'A person lying on the back on the ground slowly gets up and stands.'),
    # hit: grown-ups only
    'hit_back': ('s', 5, 0, 'A person is shot in the chest, staggers back a step, collapses backwards and lies still on the back on the ground.'),
    'hit_front': ('s', 5, 0, 'A person is shot, clutches the stomach, sinks to the knees, falls forward and lies still face down on the ground.'),
    'wall_b': ('s', 5, 0, 'A person leaning with the back against a wall slides down the wall and sits on the ground, legs stretched forward, arms falling to the sides, the head hanging down.'),
    'hit_side': ('s', 5, 0, 'A person is knocked down from the side by a car, is thrown to the ground, rolls over once and lies still.'),
    # beside them
    'kneel_down': ('s', 4, 0, 'A standing person hurries down onto both knees and leans forward over somebody lying on the ground, reaching out with both hands.'),
    'kneel_by': ('l', 10, 0, 'A person kneels on both knees on the ground, bent over an injured person lying there, both hands on his chest, worried.'),
    'kneel_shake': ('l', 8, 0, 'A person kneels on both knees beside somebody lying on the ground and gently shakes him by the shoulder with both hands.'),
    'kneel_up': ('s', 4, 0, 'A person kneeling on both knees on the ground slowly gets up and stands.'),
    'cover': ('s', 7, 0, 'A person holds a coat in both hands, bends down, spreads the coat carefully over somebody lying on the ground, then straightens up and steps back.'),
    'aghast_a': ('l', 9, 0, 'A shocked person stands still with the right hand held over the mouth, looking down at the ground in front.'),
    'aghast_b': ('l', 9, 0, 'A horrified woman stands with both hands pressed over her mouth, trembling slightly.'),
    'aghast_c': ('l', 9, 0, 'A shocked man stands still with one hand on the forehead, slowly shaking his head.'),
    'led': ('w', 10, .75, 'A grieving person walks forward slowly with the head bowed and the arms wrapped around the body, crying.'),
    'leads': ('w', 10, .75, 'A person walks forward slowly with the right arm stretched out to the side around the shoulders of a friend walking beside, looking at the friend.'),
    'turn_child': ('s', 5, 0, 'A person bends down, puts both hands on the shoulders of a small child standing in front, gently turns the child around and straightens up.'),
    'with_child': ('w', 9, 1.1, 'A person walks forward quickly, leaning a little to the right, with the right hand held low on the back of a small child walking beside.'),
    'turned': ('s', 4, 0, 'A child is slowly turned around on the spot, looks back over the shoulder once and lowers the head.'),
    # small signs
    'watch': ('s', 4, 0, 'A person standing raises the left forearm, glances down at the wristwatch, and lowers the arm again.'),
    'watch_b': ('s', 4, 0, 'A person waiting turns the left wrist and looks briefly at the watch, then looks up again.'),
    'sorry_a': ('s', 3, 0, 'A person raises the right hand to chest height with the palm open, nods briefly in apology and lowers the hand.'),
    'sorry_b': ('s', 3, 0, 'A polite person lifts one hand a little apologetically, bows the head slightly and lowers the hand.'),
    'step_back': ('s', 3, 0, 'A person standing takes one small step backwards and stands still.'),
    'step_back_b': ('s', 3, 0, 'A person takes half a step back, wary, and stays standing, the hands slightly raised.'),
    'breath': ('s', 4, 0, 'A person stands and takes a deep breath, the chest and shoulders rising, then breathes out slowly and the shoulders drop.'),
    'breath_b': ('s', 4, 0, 'A person closes the eyes, inhales deeply through the nose, and exhales with a sigh, letting the shoulders sink.'),
    'frozen': ('l', 9, 0, 'A shocked person stands frozen, motionless, staring straight ahead with the arms slightly away from the body.'),
    'frozen_b': ('l', 9, 0, 'A person stands stock still, shoulders tense, staring, hardly breathing.'),
    'back_off': ('w', 9, .5, 'A frightened person slowly walks backwards, keeping the eyes ahead, the hands slightly raised in front.'),
    # work, and by twos
    'tend_a': ('l', 9, 0, 'A paramedic kneels on both knees beside a patient lying on the ground and works on him with both hands, pressing and bandaging.'),
    'tend_b': ('l', 9, 0, 'A person kneels on the ground, leaning forward, both hands busy with something low in front, looking down at it.'),
    'bear_fore': ('w', 9, 1.0, 'A person walks forward at an even pace carrying a heavy stretcher behind the back, both arms hanging straight down at the sides, hands gripping the handles.'),
    'bear_aft': ('w', 9, 1.0, 'A person walks forward at an even pace carrying a heavy stretcher in front, both arms hanging down, hands gripping the handles at hip height.'),
    'halt': ('s', 4, 0, 'A policeman raises the right arm straight in front with the palm forward, signalling to stop, holds it and lowers it again.'),
    'move_on_a': ('l', 9, 0, 'A policeman stands and waves people on with a sweeping gesture of the right arm from side to side, again and again.'),
    'shake': ('s', 4, 0, 'A person steps forward and shakes hands with somebody standing in front, the right hand extended at waist height, pumping up and down, then lets go.'),
    'hug': ('s', 5, 0, 'A person opens both arms and hugs a friend standing right in front, holds the hug, pats the back, then lets go and steps back.'),
    'tip_cap': ('s', 3, 0, 'An old man lifts the right hand to the brim of the cap, tips it politely with a small nod and lowers the hand.'),
    'fright_a': ('s', 3, 0, 'A person standing calmly is startled by a sudden loud bang, flinches, jerks the shoulders up and raises both hands, then slowly relaxes.'),
    'brolly_up': ('s', 4, 0, 'A person holds a closed umbrella in front with both hands, pushes it open upwards and raises it over the head with the right hand.'),
    'sweep_a': ('l', 10, 0, 'A person sweeps the floor with a long broom, both hands on the broomstick, moving it from side to side with short strokes.'),
    'sweep_b': ('l', 10, 0, 'A street sweeper pushes a wide broom forward in front with both hands with steady strokes, standing in one place.'),
    'windows': ('l', 10, 0, 'A person stands in front of a window and wipes the glass with a cloth in the right hand in wide circles above head height and at chest height.'),
    'guitar_a': ('l', 10, 0, 'A street musician stands and plays an acoustic guitar, strumming with the right hand, the left hand on the neck of the guitar, swaying to the rhythm.'),
    'guitar_b': ('l', 10, 0, 'A person stands and plays the guitar, tapping one foot and nodding the head to the beat.'),
    'snow_a': ('l', 10, 0, 'A person shovels snow with a wide shovel, bends down, lifts the snow and throws it aside, again and again.'),
    'bonnet_a': ('l', 10, 0, 'A person bends forward over the open engine of a car with both hands on the edge, looking down into it and around.'),
    'bonnet_b': ('l', 10, 0, 'A mechanic leans over a car engine, reaching in with the right hand and turning something, the left hand resting on the edge.'),
    'trolley': ('w', 9, 1.15, 'A person walks forward pushing a hospital trolley in front with both hands on the handlebar at waist height, arms slightly bent.'),
    'arm_led': ('w', 8, .9, 'A person with both hands behind the back walks forward slowly with the head down.'),
    'through_t': ('s', 3.5, 0, 'A person standing shifts the weight back and shows the way with an open right hand, letting somebody go first.'),
    'tray_walk': ('w', 9, 1.1, 'A waiter walks forward carrying a tray on the raised left hand at shoulder height, the right arm hanging relaxed.'),
    'coin': ('s', 4, 0, 'A person bends down, drops a coin with the right hand into a hat lying on the ground in front, straightens up again.'),
    'winded_a': ('l', 8, 0, 'A policeman out of breath after running bends forward with both hands on the knees, panting heavily, and looks up.'),
    'winded_b': ('l', 8, 0, 'A tired runner stands with both hands on the hips, breathing heavily, chest heaving, then bends and rests the hands on the knees.'),
    'trolley': ('w', 9, 1.15, 'A person walks forward pushing a hospital trolley in front with both hands on the handlebar at waist height, arms slightly bent.'),
    'arm_led': ('w', 8, 0.9, 'A person with both hands behind the back walks forward slowly with the head down.'),
    'look_back': ('s', 4, 0, 'A person glances over the left shoulder, then turns the head back to the front.'),
    # beside somebody famous
    'double_b': ('s', 4, 0, 'A person stands and looks ahead, glances briefly to the left, looks ahead again, then quickly snaps the head back to the left, leans forward and stares in disbelief.'),
    'double_c': ('s', 4, 0, 'A surprised person looks to the left, turns away, then immediately turns back to the left with a start and stares.'),
    'nudge': ('s', 4, 0, 'A person stands beside a friend, nudges the friend with the left elbow and nods ahead at somebody.'),
    'ask_name': ('l', 9, 0, 'A shy excited person stands and holds out a small notebook with the left hand and a pen with the right hand in front of the chest, asking for an autograph.'),
    'shy_wave': ('s', 4, 0, 'A shy person raises the right hand to the chest and gives a small hesitant wave, then quickly lowers the hand and looks down.'),
    'pretend': ('l', 10, 0, 'A person stands in front of a shop window with the hands behind the back, looks at the window and now and then glances secretly over the right shoulder.'),
}
TAKES = 5


def job(folder, only=()):
    folder.mkdir(parents=True, exist_ok=True)
    clips = {}
    for i, (name, (kind, sec, speed, text)) in enumerate(CLIPS.items()):
        if only and name not in only:
            continue
        c = dict(prompt=text, duration=sec, num_samples=TAKES, seed=9700+i)
        if kind == 'w' and speed:                           # a straight line at an even pace
            n = sec*FPS
            line = [dict(type='root2d', frame_indices=list(range(n)), smooth_root_2d=[[0., speed*k/FPS] for k in range(n)])]
            (folder/f'{name}.line.json').write_text(json.dumps(line))
            c['constraints'] = f'{name}.line.json'
        clips[name] = c
    (folder/'motion.json').write_text(json.dumps(dict(clips=clips), indent=1))
    print(len(clips), 'clips')


# ------------------------------------------------------------------------------------------------- baking
import people_body as B
import rocketbox as X

SOURCE = {'Fingers': 'HandMiddle1', 'Tips': 'HandMiddle3', 'Thumb': 'HandThumb1', 'ThumbTip': 'HandThumb2'}


def sources(names):
    out = []
    for b in B.BONES[:30]:
        s = b[:4] if b.startswith('Left') else b[:5] if b.startswith('Right') else ''
        r = b[len(s):]
        out.append(names.index(s+SOURCE[r] if r in SOURCE else b))
    return out


class Rig:
    """The neutral figure's 30 joints: the skeleton the takes were made for."""

    def __init__(self, fig):
        self.src = sources(fig.names)
        self.j, self.rest = fig.j[self.src], fig.rest[self.src]
        self.parent = np.array(B.PARENT[:30])
        self.off = np.zeros((30, 3))
        for i in range(1, 30):
            p = self.parent[i]
            self.off[i] = self.rest[p].T@(self.j[i]-self.j[p])

    def turns(self, g):
        """Global turns (frames, 30) to turns against the parent."""
        out = g.copy()
        for i in range(1, 30):
            out[:, i] = np.swapaxes(g[:, self.parent[i]], 1, 2)@g[:, i]
        return out

    def pose(self, local, hips):
        n = len(local)
        g, p = np.zeros((n, 30, 3, 3)), np.zeros((n, 30, 3))
        g[:, 0], p[:, 0] = local[:, 0], hips
        for i in range(1, 30):
            a = self.parent[i]
            g[:, i] = g[:, a]@local[:, i]
            p[:, i] = p[:, a]+(g[:, a]@self.off[i])
        return g, p


def quat(m):
    from scipy.spatial.transform import Rotation as R
    return R.from_matrix(m.reshape(-1, 3, 3)).as_quat().reshape(m.shape[:-2]+(4,))


def matrix(q):
    from scipy.spatial.transform import Rotation as R
    return R.from_quat(q.reshape(-1, 4)).as_matrix().reshape(q.shape[:-1]+(3, 3))


def mix(a, b, w):
    s = np.sign((a*b).sum(-1, keepdims=True))
    q = a*(1-w)+b*np.where(s == 0, 1, s)*w
    return q/np.linalg.norm(q, axis=-1, keepdims=True)


def smoothstep(x):
    x = np.clip(x, 0, 1)
    return x*x*(3-2*x)


HEEL = np.array([0, -.066, -.045])
LEGS = ((22, 23, 24, 25), (26, 27, 28, 29))


def between(a, b):
    """The least turn that brings a over b."""
    a, b = a/np.linalg.norm(a), b/np.linalg.norm(b)
    v, c = np.cross(a, b), a@b
    k = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3)+k+k@k/(1+c)


def framed(way, side):
    """Axes from the way a bone goes and the side its joint points to."""
    y = way/np.maximum(np.linalg.norm(way, axis=-1, keepdims=True), 1e-9)
    z = side-(side*y).sum(-1, keepdims=True)*y
    z = z/np.maximum(np.linalg.norm(z, axis=-1, keepdims=True), 1e-9)
    return np.stack([np.cross(y, z), y, z], -1)


def knee_way(knee, line, front):
    """Where a knee points. knee: from the hip, line: the way from hip to ankle, front: where thigh and shin look. Bent, it is
    where the take has it; nearly straight, or given way to the back, that is noise, and it points ahead."""
    out = knee-line*(knee@line)
    ahead = front-line*(front@line)
    ahead /= np.linalg.norm(ahead)
    m = np.linalg.norm(out)
    if m < 1e-4:
        return ahead
    much = max(float(smoothstep((m-.015)/.03)*np.clip((out@ahead)/m*2+1.2, 0, 1)), float(smoothstep((m-.09)/.05)))
    out = out/m*much+ahead*(1-much)
    return out/np.linalg.norm(out)


def plant(rig, q, hips, touch, step, loop):
    """Moves the ankles so that a shoe on the ground stays where it is. step: metres the ground moves back each frame."""
    n = len(q)
    g, p = rig.pose(matrix(q), hips)
    run = np.arange(n)*step
    slip0 = slip1 = 0.
    low = [rig.j[24][1], rig.j[25][1]]
    for leg, (hip, knee, foot, ball) in enumerate(LEGS):
        heel = p[:, foot]+(g[:, foot]@rig.rest[foot].T@HEEL)
        B_, H_ = p[:, ball].copy(), heel.copy()
        B_[:, 2] += run
        H_[:, 2] += run
        on_t, on_h = touch[:, leg*3+1] | touch[:, leg*3+2], touch[:, leg*3]
        # The takes' own marks begin a little before a foot is really down.
        pace = lambda w: np.linalg.norm(np.diff(np.concatenate([w, w[:1]+[0, 0, n*step*loop]]), axis=0), axis=1)
        a, b = pace(B_), pace(H_)
        on_t = on_t & (np.maximum(a, np.roll(a, 1)) < .013)
        on_h = on_h & (np.maximum(b, np.roll(b, 1)) < .020)
        touch[:, leg*3], touch[:, leg*3+1], touch[:, leg*3+2] = on_h, on_t, False
        # Runs of contact, round the loop.
        c = np.full((n, 3), np.nan)
        idx = np.flatnonzero(on_t)
        if len(idx) and not on_t.all():
            spans = []
            for i in idx:
                if not on_t[i-1] if (loop or i) else True:
                    j = i
                    span = [i]
                    while on_t[(j+1) % n] and (loop or j+1 < n) and len(span) < n:
                        j += 1
                        span.append(j)
                    spans.append(span)
        elif on_t.all():
            spans = [list(range(n))]
        else:
            spans = []
        for span in spans:
            k = np.array(span)
            w = B_[k % n].copy()
            w[:, 2] += (k//n)*n*step
            mid = np.median(w, 0)
            mid[1] = low[1]
            c[k % n] = mid-w
            slip0 = max(slip0, np.ptp(w[:, [0, 2]], axis=0).max())
            # The heel lands first: it stays where it is once the sole is down.
            k0 = k[0]
            h0 = H_[k0 % n]+c[k0 % n]+[0, 0, (k0//n)*n*step]
            i = k0-1
            while i > k0-14 and (loop or i >= 0) and on_h[i % n] and not on_t[i % n]:
                c[i % n] = h0-(H_[i % n]+[0, 0, (i//n)*n*step])
                c[i % n, 1] = h0[1]-H_[i % n, 1]
                i -= 1
        if np.isnan(c).all():
            continue
        # In the air the correction goes over from one step to the next.
        have = np.flatnonzero(~np.isnan(c[:, 0]))
        for i in np.flatnonzero(np.isnan(c[:, 0])):
            a = have[have < i][-1] if (have < i).any() else (have[-1]-n if loop else have[0])
            b = have[have > i][0] if (have > i).any() else (have[0]+n if loop else have[-1])
            u = 0 if b == a else float(smoothstep((i-a)/(b-a)))
            c[i] = c[a % n]*(1-u)+c[b % n]*u
        if loop:
            k = np.array([.25, .5, .25])
            free = np.isnan(c[:, 0])
        for f in range(n):
            a, kn, an = p[f, hip], p[f, knee], p[f, foot]
            want = an+c[f]
            l1, l2 = np.linalg.norm(kn-a), np.linalg.norm(an-kn)
            d = want-a
            r = min(np.linalg.norm(d), (l1+l2)*.9995)
            d /= np.linalg.norm(d)
            along = (l1*l1-l2*l2+r*r)/(2*r)
            front = sum(g[f, i]@rig.rest[i].T@np.array([0, 0, 1.]) for i in (hip, knee))
            was = knee_way(kn-a, (an-a)/np.linalg.norm(an-a), front)
            out = was-d*(was@d)
            out /= np.linalg.norm(out)
            kn2 = a+d*along+out*np.sqrt(max(0, l1*l1-along*along))
            an2 = a+d*r
            keep = g[f, foot].copy()
            toe = q[f, ball]
            # Both bones by the one hinge between them, so that the shin never turns against the thigh.
            g[f, hip] = framed(kn2-a, out)@framed(kn-a, was).T@g[f, hip]
            g[f, knee] = framed(an2-kn2, out)@framed(an-kn, was).T@g[f, knee]
            g[f, foot] = keep
        g[:, ball] = g[:, foot]@matrix(q[:, ball])
    local = rig.turns(g)
    out = quat(local)
    for i in range(1, n):
        s = np.sign((out[i]*out[i-1]).sum(-1, keepdims=True))
        out[i] *= np.where(s == 0, 1, s)
    return out, slip0


def slide(rig, q, hips, touch, step, loop):
    """The most any planted ball of a foot wanders over the ground in one step, metres."""
    g, p = rig.pose(matrix(q), hips)
    n, worst = len(q), 0.
    for leg, (_, _, foot, ball) in enumerate(LEGS):
        on = touch[:, leg*3+1]
        w = p[:, ball][:, [0, 2]].copy()
        w[:, 1] += np.arange(n)*step
        for i in range(n-1):
            if on[i] and on[i+1]:
                j = i
                while j+1 < n and on[j+1]:
                    j += 1
                worst = max(worst, np.linalg.norm(w[i:j+1]-w[i], axis=1).max())
    return worst


def features(rig, q, hips):
    g, p = rig.pose(matrix(q), hips*[1, 1, 0])
    f = p[:, [0, 3, 5, 8, 9, 16, 17, 23, 24, 25, 27, 28, 29]].reshape(len(q), -1)
    return np.concatenate([f, np.gradient(f, axis=0)*4], 1)


def backbone(q, most=50.):
    """Kneeling and bent low, a take can wring one vertebra half round against the next and the one after it back again: the chest is
    where it belongs, but the belly is wrung out like a cloth. Then the way from pelvis to chest is shared out evenly among the three."""
    from scipy.spatial.transform import Rotation as R
    if 2*np.degrees(np.arccos(np.clip(np.abs(q[:, 1:4, 3]), 0, 1))).max() < most:
        return q
    whole = R.from_quat(q[:, 1])*R.from_quat(q[:, 2])*R.from_quat(q[:, 3])
    q = q.copy()
    q[:, 1:4] = R.from_rotvec(whole.as_rotvec()/3).as_quat()[:, None]
    return q


def load(path, rig):
    d = np.load(path)
    g = d['global_rot_mats'][:, rig.src].astype(float)
    return backbone(quat(rig.turns(g))), d['posed_joints'][:, 0].astype(float), d['foot_contacts'].astype(bool)


def turned(q, hips, a):
    from scipy.spatial.transform import Rotation as R
    r = R.from_euler('y', a)
    q = q.copy()
    q[:, 0] = (r*R.from_quat(q[:, 0])).as_quat()
    return q, r.apply(hips)


def heading(q):
    f = matrix(q[:, 0])@np.array([0, 0, 1.])
    return np.arctan2(f[:, 0], f[:, 2])


def cut_gait(rig, q, hips, touch, speed):
    """The best whole number of double steps: start, length, how badly the ends meet."""
    f = features(rig, q, hips)
    n, best = len(q), None
    for L in range(18, 84):
        for i in range(24, n-L-8, 1):
            e = np.linalg.norm(f[i]-f[i+L])/np.sqrt(L)
            if best is None or e < best[0]:
                best = (e, i, L)
    e, i, L = best
    return i, L, e*np.sqrt(L)


def cut_rest(rig, q, hips, least=130):
    f = features(rig, q, hips)
    n, best = len(q), None
    for i in range(22, n-least-4, 2):
        for j in range(i+least, n-3, 2):
            e = np.linalg.norm(f[i]-f[j])*(1+20/(j-i))
            if best is None or e < best[0]:
                best = (e, i, j-i)
    return best[1], best[2], best[0]


def close(q, hips, touch, i, L, over):
    """Frames i..i+L as a loop: the last ones go over into what came before the first."""
    Q, H = q[i:i+L].copy(), hips[i:i+L].copy()
    u = smoothstep((np.arange(over)+1)/(over+1))
    k = np.arange(L-over, L)
    Q[k] = mix(q[i+k], q[i+k-L], u[:, None, None])
    H[k] = hips[i+k]*(1-u[:, None])+hips[i+k-L]*u[:, None]
    return Q, H, touch[i:i+L].copy()


def bake_one(rig, name, folder, say=print, only=None):
    kind, sec, speed, _ = CLIPS[name]
    out = []
    for t in range(TAKES):
        p = folder/f'{name}_{t}.npz'
        if not p.exists() or (only is not None and t != only):
            continue
        q, hips, touch = load(p, rig)
        if kind == 'w':
            a = np.arctan2(hips[-20, 0]-hips[20, 0], hips[-20, 2]-hips[20, 2])
            q, hips = turned(q, hips, -a)
            i, L, e = cut_gait(rig, q, hips, touch, speed)
            step = (hips[i+L, 2]-hips[i, 2])/L
            hips = hips-np.stack([0*hips[:, 0]+hips[i:i+L, 0].mean(), 0*hips[:, 0], np.arange(len(q))*step], 1)
            hips[:, 2] -= hips[i:i+L, 2].mean()
            head = np.degrees(np.abs(heading(q)[i:i+L].mean()))
            Q, H, T = close(q, hips, touch, i, L, min(10, L//3, i))
        elif kind == 'l':
            i, L, e = cut_rest(rig, q, hips)
            a = np.arctan2(np.sin(heading(q)[i:i+L]).mean(), np.cos(heading(q)[i:i+L]).mean())
            q, hips = turned(q, hips, -a)
            hips = hips-np.append(hips[i:i+L, [0]].mean(0), 0)[[0, 1, 1]]*[1, 0, 0]
            hips[:, 2] -= hips[i:i+L, 2].mean()
            step, head = 0., 0.
            Q, H, T = close(q, hips, touch, i, L, min(20, i))
        else:
            e, i, L, step, head = 0., 0, len(q), 0., 0.
            a = heading(q)[-1 if name == 'get_up' else 0]
            q, hips = turned(q, hips-hips[0]*[1, 0, 1], -a)
            Q, H, T = q, hips, touch
        before = slide(rig, Q, H, T, step, kind != 's')
        P, _ = plant(rig, Q, H, T, step, kind != 's') if kind != 's' else (Q, 0)
        for f in range(1, len(P)):
            s = np.sign((P[f]*P[f-1]).sum(-1, keepdims=True))
            P[f] *= np.where(s == 0, 1, s)
        after = slide(rig, P, H, T, step, kind != 's')
        g, x = rig.pose(matrix(P), H)
        jerk = np.abs(np.diff(x, 3, axis=0)).max()*1000
        jerk0 = np.abs(np.diff(rig.pose(matrix(Q), H)[1], 3, axis=0)).max()*1000
        wrap = np.abs(rig.pose(matrix(P[[0, -1]]), H[[0, -1]])[1]-np.array([0]))
        seam = np.abs((x[0]-x[-1])).max()*1000
        beat = np.abs(np.diff(x, axis=0)).max()*1000
        out.append(dict(name=name, take=t, q=P, hips=H, touch=T, step=step, start=i, frames=L, ends=e, before=before, after=after, jerk=jerk, seam=seam, beat=beat, head=head))
        say(f'{name:15s} {t} frames {L:3d} from {i:3d}  ends {e:.3f}  slide {before*1000:5.1f} -> {after*1000:4.1f} mm  seam {seam:5.1f} of {beat:5.1f} mm  jerk {jerk0:5.1f} -> {jerk:5.1f}  speed {step*FPS:.2f}  turned {head:.0f}')
    return out


# Other takes of the same sentences, for other uses.
MORE = {'carry': ('stand_a', 4), 'sit_b': ('sit_a', 3), 'stand_old': ('stand_hips', 2), 'walk_behind': ('walk_pockets', 1), 'fall_side': ('fall', 3)}
# Takes chosen by eye over the score.
PICK = {'trolley': 2, 'arm_led': 1, 'hold': 0, 'stand_pockets': 0, 'run': 0, 'flee': 4, 'walk_old': 0, 'walk_sack': 4, 'walk_pockets': 4, 'stand_hips': 4, 'stand_fold': 4, 'stand_child': 4, 'wait_b': 0, 'browse': 1, 'smoke': 2, 'talk_a': 0, 'talk_b': 4, 'talk_c': 1, 'listen_a': 1, 'listen_b': 2, 'laugh': 0, 'sit_read': 3, 'sit_talk': 0,
        'lean_a': 4, 'lean_b': 1, 'eat': 2, 'phone': 3, 'look_up': 0, 'point': 2, 'work': 0, 'cower': 4, 'fall': 1, 'get_up': 4}


def score(b):
    return b['ends']*60+b['after']*400+b['jerk']*.05+max(0, b['jerk']-90)*.2+b['head']*.4+(0 if b['frames'] > 50 else 3)*(CLIPS[b['name']][0] == 'w')


def beats(rig, b):
    """How many double steps a loop holds, and the frame of the first long step of the left leg."""
    _, p = rig.pose(matrix(b['q']), b['hips'])
    s = p[:, 24, 2]-p[:, 28, 2]
    s = s-s.mean()
    k = np.fft.rfft(s)
    n = int(np.argmax(np.abs(k[1:6]))+1)
    phase = np.angle(k[n])                                  # the crest of the beat
    at = (-phase/(2*np.pi*n)*len(s)) % (len(s)/n)
    return n, int(round(at)) % len(s)


def bearing(rig, q, hips, chin, low=0, out=9):
    """The takes carry their chins high and their arms wide for people in clothes: both are brought nearer to what one sees
    in the street by one turn for the whole clip."""
    from scipy.spatial.transform import Rotation as R
    g, p = rig.pose(matrix(q), hips)
    q = q.copy()
    after = lambda i, r: q.__setitem__((slice(None), i), (R.from_quat(q[:, i])*r).as_quat())
    before = lambda i, r: q.__setitem__((slice(None), i), (r*R.from_quat(q[:, i])).as_quat())
    a = np.degrees(np.arcsin(np.clip(g[:, 5]@np.array([0, 0, 1.]), -1, 1)[:, 1])).mean()
    if a > chin:
        d = min(a-chin, 26)
        after(4, R.from_euler('x', .35*d, degrees=True))
        after(5, R.from_euler('x', .65*d, degrees=True))
    if low:
        for arm in (7, 15):                                 # what is read is held under the eyes, not before them
            before(arm, R.from_euler('x', low, degrees=True))
        return q
    for arm, elbow, hand, side in ((7, 8, 9, 1), (15, 16, 17, -1)):
        if p[:, hand, 1].mean() > hips[:, 1].mean()+.10:
            continue                                        # it is doing something
        e = np.einsum('nji,nj->ni', g[:, 3], p[:, elbow]-p[:, arm])
        wide = np.degrees(np.arctan2(e[:, 0]*side, -e[:, 1])).mean()
        if wide > out or out > 9:                           # what is carried keeps clear of a coat
            before(arm, R.from_euler('z', -side*(wide-out)*.8, degrees=True))
    for f in range(1, len(q)):
        s = np.sign((q[f]*q[f-1]).sum(-1, keepdims=True))
        q[f] *= np.where(s == 0, 1, s)
    return q


def smooth_signs(q):
    for f in range(1, len(q)):
        g = np.sign((q[f]*q[f-1]).sum(-1, keepdims=True))
        q[f] *= np.where(g == 0, 1, g)
    return q


# ------------------------------------------------------------------------------------------------- the four figures
FIGURES = {'man': 'Male_Adult_02', 'woman': 'Female_Adult_01', 'boy': 'Male_Child_01', 'girl': 'Female_Child_01'}


class Body(Rig):
    """The 30 joints of the pack's men, women, boys or girls: within each of the four they are all alike."""

    def __init__(self, a, man=None):
        self.j, self.rest = a['j'], a['r']
        self.parent = np.array(X.PARENT)
        self.off = np.zeros((30, 3))
        for i in range(1, 30):
            p = self.parent[i]
            self.off[i] = self.rest[p].T@(self.j[i]-self.j[p])
        leg = lambda r: np.linalg.norm(r.off[23])+np.linalg.norm(r.off[24])
        self.ankle = self.j[24, 1]
        # Hips are kept as a man's: this much of his leg is ours.
        self.like = leg(self)/leg(man) if man else 1.
        self.man = man or self

    def kept(self, hips):
        """Hips in the room to what the file holds; the renderer turns it round again."""
        return hips/self.like


def leg_of(r):
    return np.linalg.norm(r.off[23])+np.linalg.norm(r.off[24])


WOMAN = 1.0387                                             # legs of the pack's women against its men's
SOLE = np.array([0, -.092, -.062])                          # the heel, from the ankle


def biped(soma, body):
    """What to turn each joint of a take by, behind and before, to have it as a joint of the pack."""
    P = np.tile(np.eye(3), (30, 1, 1))
    axis = lambda j, a, b: (j[b]-j[a])/np.linalg.norm(j[b]-j[a])
    for a, b in ((7, 8), (8, 9), (15, 16), (16, 17), (10, 11), (18, 19), (12, 13), (20, 21)):
        P[a] = between(axis(body.j, a, b), axis(soma.j, a, b))
    P[11], P[19], P[13], P[21] = P[10], P[18], P[12], P[20]
    for hand, finger, thumb in ((9, 10, 12), (17, 18, 20)):
        def frame(j):
            x = axis(j, hand, finger)
            y = np.cross(x, j[thumb]-j[hand])
            y /= np.linalg.norm(y)
            return np.stack([x, y, np.cross(x, y)], 1)
        P[hand] = frame(soma.j)@frame(body.j).T
        for f in (finger, finger+1, thumb, thumb+1):
            P[f] = P[hand]
    return np.einsum('nij,njk,nkl->nil', np.swapaxes(soma.rest, 1, 2), P, body.rest)


# What the pack has captured: name: (file for men, file for women, kind). They loop as they are.
CAUGHT = {
    'walk_a': ('m_walk_neutral_01', 'f_walk_neutral_01', 'w'), 'walk_b': ('m_walk_neutral_02', 'f_walk_neutral_02', 'w'), 'walk_c': ('m_walk_neutral_03', 'f_walk_neutral_03', 'w'),
    'walk_d': ('m_walk_neutral', 'f_walk_self-assured', 'w'), 'stroll_a': ('m_walk_stroll_01', 'f_walk_stroll_01', 'w'), 'stroll_b': ('m_walk_stroll_01', 'f_walk_stroll_02', 'w'),
    'slow_a': ('m_walk_slow_01', 'f_walk_slow_01', 'w'), 'slow_b': ('m_walk_slow_02', 'f_walk_slow_02', 'w'), 'cool_a': ('m_walk_cool_01', 'f_walk_cool_01', 'w'), 'cool_b': ('m_walk_cool_02', 'f_walk_cool_02', 'w'),
    'fast_a': ('m_walk_fast_01', 'f_walk_fast_01', 'w'), 'fast_b': ('m_walk_fast_02', 'f_walk_fast_02', 'w'), 'run_a': ('m_run_neutral_01', 'f_run_neutral_01', 'w'), 'run_b': ('m_run_slow_01', 'f_run_slow_01', 'w'), 'run_c': ('m_run_fast_02', 'f_run_fast_01', 'w'),
    'idle_a': ('m_idle_neutral_01', 'f_idle_neutral_01', 'l'), 'idle_b': ('m_idle_neutral_03', 'f_idle_neutral_03', 'l'), 'idle_c': ('m_idle_neutral_05', 'f_idle_neutral_05', 'l'), 'idle_d': ('m_idle_neutral_07', 'f_idle_neutral_07', 'l'),
    'idle_e': ('m_idle_neutral_09', 'f_idle_neutral_09', 'l'), 'look_round': ('m_idle_look_around_01', 'f_idle_look_around_01', 'l'), 'wait_1': ('m_idle_waiting_01', 'f_idle_waiting_01', 'l'), 'wait_2': ('m_idle_waiting_02', 'f_idle_nervous_01', 'l'),
    'talk_1': ('m_gestic_talk_neutral_01', 'f_gestic_talk_neutral_01', 'l'), 'talk_2': ('m_gestic_talk_neutral_02', 'f_gestic_talk_neutral_02', 'l'), 'talk_3': ('m_gestic_talk_relaxed_01', 'f_gestic_talk_relaxed_01', 'l'),
    'talk_4': ('m_gestic_talk_excited_01', 'f_gestic_talk_excited_01', 'l'), 'talk_5': ('m_gestic_talk_relaxed_02', 'f_gestic_talk_self-assured_01', 'l'),
    'hear_1': ('m_gestic_listen_neutral_01', 'f_gestic_listen_neutral_01', 'l'), 'hear_2': ('m_gestic_listen_neutral_02', 'f_gestic_listen_neutral_02', 'l'), 'hear_3': ('m_gestic_listen_relaxed_01', 'f_gestic_listen_relaxed_01', 'l'),
    'hear_4': ('m_gestic_listen_accept_01', 'f_gestic_listen_accept_01', 'l'), 'laugh_1': ('m_gestic_laugh_loud', 'f_gestic_laugh_loud', 'l'), 'laugh_2': ('m_gestic_laugh_low', 'f_gestic_laugh_low', 'l'),
    'sit_1': ('m_sit_chair_idle_neutral_01', 'f_sit_chair_idle_neutral_01', 'l'), 'sit_2': ('m_sit_chair_idle_relaxed_01', 'f_sit_chair_idle_relaxed_01', 'l'), 'sit_3': ('m_sit_chair_idle_waiting_01', 'f_sit_chair_idle_waiting_01', 'l'),
    'ring': ('m_cell_phone_talk_01', 'f_cell_phone_talk_02', 'e'), 'ring_hear': ('m_cell_phone_listen_01', 'f_cell_phone_talk_01', 'e'), 'umbrella_up': ('m_umbrella_idle_01', 'f_umbrella_idle_01', 'm'), 'bag': ('m_hold_bag_idle', 'f_hold_bag_idle_01', 'l'),
    'crouch': ('m_crouch_idle', 'f_crouch_idle', 'l'), 'trolley': ('m_trolley_idle', 'f_trolley_idle', 'l'), 'busy': ('m_work_mid', 'f_work_mid', 'l'),
}
# kinds: w walks, l goes on in one place, m the same seen in a mirror, e only while the right hand is at the ear.


def even(q, hips, n):
    """A loop of so many rows out of one of len(q)."""
    N = len(q)
    if n == N:
        return q, hips
    at = np.arange(n)*N/n
    i = at.astype(int)
    f = (at-i)[:, None]
    return mix(q[i], q[(i+1) % N], f[..., None]), hips[i]*(1-f)+hips[(i+1) % N]*f


def fewest(body, q, hips, loop, near=.009):
    """As few rows a second as keep hands, head and feet within nine millimetres of where they were. Returns them and how many."""
    N = len(q)
    see = [5, 9, 11, 17, 19, 24, 28]
    _, p = body.pose(matrix(q), hips)
    for fps in (7.5, 10, 12, 15, 20):
        n = max(3, int(np.ceil((N-(not loop))/FPS*fps))+(not loop))
        if n >= N:
            break

        def sampled(a, b, m, n, t):                         # rows a of m at the times t of n
            i = np.minimum(t.astype(int), m-1 if loop else m-2)
            f = t-i
            k = (i+1) % m
            return mix(a[i], a[k], f[:, None, None]), b[i]*(1-f[:, None])+b[k]*f[:, None]
        r, s = sampled(q, hips, N, n, np.arange(n)*(N/n if loop else (N-1)/(n-1)))
        back = sampled(r, s, n, N, np.arange(N)*(n/N if loop else (n-1)/(N-1)))
        off = np.linalg.norm(body.pose(matrix(back[0]), back[1])[1][:, see]-p[:, see], axis=2)
        if np.quantile(off, .97) < near and off.max() < near*5:
            return r, s, n*FPS/N if loop else (n-1)*FPS/(N-1)
    return q, hips, float(FPS)


def stands(body, q, hips, step):
    """When heels and balls of the feet stand on the ground, by how low and how slow they are: as plant() wants it."""
    g, p = body.pose(matrix(q), hips)
    out = np.zeros((len(q), 6), bool)
    for leg, (_, _, foot, ball) in enumerate(LEGS):
        heel = p[:, foot]+(g[:, foot]@body.rest[foot].T@SOLE)
        for k, (w, high, fast) in enumerate(((heel, .022, .022), (p[:, ball], .016, .018))):
            v = np.diff(np.concatenate([w, w[:1]]), axis=0)+[0, 0, step]
            v = np.linalg.norm(v[:, [0, 2]], axis=1)
            out[:, leg*3+k] = (w[:, 1] < w[:, 1].min()+high) & (np.minimum(v, np.roll(v, 1)) < fast)
    return out


def caught(name, sex, body, work, how=None):
    """One captured loop: turns against the parent, hips over the ground that slides back, metres a frame. how: file, kind."""
    file, kind = how or (CAUGHT[name][0 if sex == 'man' else 1], CAUGHT[name][2])
    g, p = X.motion(file, work)
    g, p = g.astype(float)[:-1], p.astype(float)[:-1]
    if kind == 'm':
        other = [0, 1, 2, 3, 4, 5, *range(14, 22), *range(6, 14), 26, 27, 28, 29, 22, 23, 24, 25]
        g = np.array([-1, 1, 1.])[:, None]*g[:, other]*[1, 1, -1]
        p = p[:, other]*[-1, 1, 1]
        kind = 'l'
    if kind == 'e':
        up = np.linalg.norm(p[:, 17]-p[:, 5], axis=1) < .30
        edge = np.flatnonzero(np.diff(np.r_[False, up, False].astype(int)))
        a, b = max(edge.reshape(-1, 2), key=lambda e: e[1]-e[0])
        q, h = smooth_signs(quat(body.turns(g[a:b]))), p[a:b, 0].copy()
        i, L, _ = cut_rest(body, q, h, least=min(130, (b-a)*2//3))
        q, h, _ = close(q, h, np.zeros((len(q), 6), bool), i, L, min(20, i))
        h[:, [0, 2]] -= h[:, [0, 2]].mean(0)
        q, h, fps = fewest(body, smooth_signs(q), h, True)
        return dict(q=smooth_signs(q), hips=h, step=0., kind='l', fps=fps, beats=1, name=name)
    n = len(g)
    size = leg_of(body)/leg_of(body.man)/(WOMAN if file[0] == 'f' else 1.) if how else 1.      # somebody else's clip
    hips = p[:, 0]*size
    step = 0.
    if kind == 'w':
        whole = X.motion(file, work)[1]
        step = float(whole[-1, 0, 2]-whole[0, 0, 2])/n*size
        hips[:, 2] -= np.arange(n)*step
    hips[:, [0, 2]] -= hips[:, [0, 2]].mean(0)
    q = smooth_signs(quat(body.turns(g)))
    fps = FPS
    if kind == 'w' and step*FPS < 2.2:                      # the takes slide a centimetre or three where a shoe should stand
        global HEEL
        touch = stands(body, q, hips, step)
        old, HEEL = HEEL, SOLE
        q, _ = plant(body, q, hips, touch, step, True)
        HEEL = old
    if kind == 'l':
        q, hips, fps = fewest(body, q, hips, True)
    return dict(q=smooth_signs(q), hips=hips, step=step, kind=kind, fps=fps, beats=1, name=name)


def chosen(name, folder, soma):
    """The best take of a sentence, on the figure it was made for."""
    of, take = MORE.get(name, (name, PICK.get(name)))
    found = bake_one(soma, of, folder/'raw', say=lambda *a: None, only=take)
    if not found:
        return None
    b = min(found, key=score)
    kind = CLIPS[of][0]
    n = 1
    if kind == 'w':
        n, at = beats(soma, b)
        for k in ('q', 'hips', 'touch'):
            b[k] = np.roll(b[k], -at, axis=0)
        b['q'] = smooth_signs(b['q'])
    if kind != 's' and name not in ('look_up', 'cower', 'work', 'flee', 'back_off'):
        b['q'] = bearing(soma, b['q'], b['hips'], -3 if kind == 'w' else -12 if 'read' in name else 0, 24 if 'read' in name else 0, 18 if name == 'carry' else 9)
    b['beats'], b['kind'] = n, kind
    return b


def taken(name, folder, soma, body):
    """One take of Kimodo on a figure of the pack."""
    b = chosen(name, folder, soma)
    if b is None:
        return None
    n, kind = b['beats'], b['kind']
    g, _ = soma.pose(matrix(b['q']), b['hips'])
    q = smooth_signs(quat(body.turns(np.einsum('fnij,njk->fnik', g, biped(soma, body)))))
    leg = lambda r: np.linalg.norm(r.off[23])+np.linalg.norm(r.off[24])
    k = leg(body)/leg(soma)
    hips = b['hips'].copy()
    # The ankle of the pack stands higher in its shoe.
    hips = hips*k+[0, body.ankle-soma.j[24, 1]*k, 0]
    hips += body.j[0]-body.j[[22, 26]].mean(0)-(soma.j[0]-soma.j[[22, 26]].mean(0))*k
    step = b['step']*k
    if kind != 's':
        global HEEL
        old, HEEL = HEEL, SOLE
        q, _ = plant(body, q, hips, b['touch'].copy(), step, True)
        HEEL = old
    fps = FPS
    if kind == 'l':
        q, hips, fps = fewest(body, q, hips, True)
    elif kind == 's':
        q, hips, fps = fewest(body, q, hips, False)
    return dict(q=smooth_signs(q), hips=hips, step=step, kind=kind, fps=fps, beats=n, name=name)


class Reel:
    """The rows of the motion picture: 32 x (x y z w) of 16 bits: 30 turns, the hips' place by halves, the way gone by quarters."""

    def __init__(self, work, bodies, say=print):
        self.work, self.bodies, self.say = Path(work), bodies, say
        self.soma = Rig(B.base())
        self.rows, self.table, self.names, self.whole, self.n = [], [], {}, {}, 0

    def add(self, key, b, body):
        r = np.zeros((len(b['q']), 32, 4))
        r[:, :30] = b['q']
        r[:, 30, :3] = body.kept(b['hips'])/2
        if b.get('went') is not None:                       # how far whoever moves them has to: ahead, right, turn
            r[:, 31, :3] = b['went']/4
        self.table.append((self.n, len(r), b['fps'], max(b['step']*len(r)/b['beats'], .01) if b['kind'] == 'w' else 1., b['beats'], dict(w=3, l=1, s=0, o=4, O=12)[b['kind']], (0, 0)))
        self.rows.append(r)
        self.n += len(r)
        self.names[key] = len(self.table)-1
        self.whole[key] = b
        return self.names[key]

    def clip(self, name, sex):
        """Its number; made the first time somebody asks. sex: man, woman, boy or girl; a boy moves as a man does."""
        whose = sex if name in CAUGHT and sex in ('man', 'woman') else 'man' if sex in ('man', 'boy') else 'woman'
        key = name, whose
        if key in self.names:
            return self.names[key]
        body = self.bodies[whose]
        b = caught(name, whose, body, self.work) if name in CAUGHT else taken(name, self.work/'motion', self.soma, body)
        if b is None:
            raise KeyError(f'no takes of {name}')
        self.say(f"{name:12s} {whose:6s} {len(b['q']):4d} rows, {b['beats']} beats, {b['step']*FPS:.2f} m/s")
        return self.add(key, b, body)

    def walk(self, file, sex):
        """A walk of the pack that no look has as its own."""
        key = file, sex
        if key not in self.names:
            self.add(key, caught(file, sex, self.bodies[sex], self.work, (file, 'w')), self.bodies[sex])
        return self.names[key]

    def raw(self, rows):
        """Rows that are no clip; returns the first."""
        self.rows.append(rows)
        self.n += len(rows)
        return self.n-len(rows)

    def done(self, dtype):
        rows = np.rint(np.clip(np.concatenate(self.rows), -1, 1)*32767).astype('<i2')
        return rows, np.array(self.table, dtype)


def dog_clips(rig, b, calm, fig):
    """A dog's walk out of a person's: each paw does what a foot does, the four of them a quarter of a step apart."""
    from scipy.spatial.transform import Rotation as R
    g, _ = rig.pose(matrix(b['q']), b['hips'])
    N = int(round(len(g)/b['beats']))
    down = np.array([0, -1., 0])
    tilt = lambda i: np.arctan2((g[:, i]@down)[:, 2], -(g[:, i]@down)[:, 1])
    thigh, shin = tilt(22), tilt(23)
    pitch = lambda a: np.interp(np.arange(N)/N*len(a)/b['beats'], np.arange(len(a)), a)
    th, kn = pitch(thigh), pitch(thigh-shin)
    th, kn = th-th.mean(), np.maximum(0, kn-np.quantile(kn, .15))
    M = 26                                                  # a dog's step is quicker
    at = lambda a, ph: np.interp(((np.arange(M)/M+ph) % 1)*N, np.arange(N+1), np.append(a, a[0]))
    q = np.zeros((M, 30, 4))
    q[..., 3] = 1
    turn = lambda a: R.from_euler('x', np.asarray(a)[:, None]).as_quat().reshape(-1, 4)
    for (a, b_, c, d), ph, front in (((7, 8, 9, 10), 0., 1), ((15, 16, 17, 18), .5, 1), ((22, 23, 24, 25), .75, 0), ((26, 27, 28, 29), .25, 0)):
        t, k = at(th, ph), at(kn, ph)
        s = [-(.95*t), -.75*k, 1.10*k, .25*t] if front else [-(.90*t), .75*k, -.70*k, .55*k+.25*t]
        for j, v in zip((a, b_, c, d), s):
            q[:, j] = turn(v)
    bob = np.sin(np.arange(M)/M*4*np.pi)
    q[:, 4], q[:, 5] = turn(.03*bob), turn(-.05*bob)
    hips = np.tile(fig.at('Hips'), (M, 1))+np.stack([0*bob, .006*bob, 0*bob], 1)
    dog = Rig.__new__(Rig)
    dog.src = sources(fig.names)
    dog.j, dog.rest, dog.parent = fig.j[dog.src], fig.rest[dog.src], rig.parent
    dog.off = np.zeros((30, 3))
    for i in range(1, 30):
        dog.off[i] = dog.j[i]-dog.j[dog.parent[i]]
    _, p = dog.pose(matrix(q), hips)
    # The ground goes at the pace of the paw that is lowest.
    paw = p[:, [10, 18, 25, 29]]
    v = np.diff(np.concatenate([paw, paw[:1]]), axis=0)
    low = paw[..., 1] < np.sort(paw[..., 1], axis=0)[M//2]
    step = -np.median(v[..., 2][low])
    hips[:, 1] -= np.median(paw[..., 1][low])-.028
    gs, _ = rig.pose(matrix(calm['q']), calm['hips'])
    e = R.from_matrix(gs[:, 5]).as_euler('yxz')
    n = len(e)
    stand = np.zeros((n, 30, 4))
    stand[..., 3] = 1
    stand[:, 4] = R.from_euler('yx', np.stack([e[:, 0]*.5, e[:, 1]*.2], 1)).as_quat()
    stand[:, 5] = R.from_euler('yx', np.stack([e[:, 0]*.9, e[:, 1]*.5], 1)).as_quat()
    return dict(dog_walk=dict(q=q, hips=hips, step=step, beats=1, kind='w', fps=FPS), dog_stand=dict(q=stand, hips=np.tile(fig.at('Hips'), (n, 1)), step=0., beats=1, kind='l', fps=FPS))


if __name__ == '__main__':
    if sys.argv[1] == 'job':
        job(Path(sys.argv[2]), sys.argv[3:])
    if sys.argv[1] == 'try':
        rig = Rig(B.base())
        for n in sys.argv[3:]:
            bake_one(rig, n, Path(sys.argv[2])/'raw')
