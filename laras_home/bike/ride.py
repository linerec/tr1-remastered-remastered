"""Lara's riding poses: TR3's quad bike animations (VEHICLE_ANIM in 3\\DATA\\HOUSE.PDP, read from the player's own game
files at build time) re-fitted to the motorbike. The quad's rider sits upright, high and wide; here her hips go to the
saddle, she leans over the tank, her hands hold the clip-ons (turned with the fork) and her feet rest on the pegs. Every
frame keeps its own movement; only its places of contact are moved, by two-bone reaches for the arms and legs."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from npcanim import rotation  # noqa: E402
import model  # noqa: E402

# Lara's joints: 0 hips, 1-3 left leg, 4-6 right leg, 7 chest, 8-10 right arm, 11-13 left arm, 14 head
LEGS = {-1: (1, 2, 3), 1: (4, 5, 6)}
ARMS = {1: (8, 9, 10), -1: (11, 12, 13)}
HIPS = np.array([0.0, 40.0, -44.0])         # added to TR3's hips: lower and further back
PELVIS, CHEST, HEAD = -12.0, -27.0, -9.0    # degrees about x added to TR3's pose (minus: forward)
ANKLE = np.array([2.0, -57.0, -30.0])       # ankle from the peg's middle (x outward)
STAND = np.array([-178.0, -78.0, -62.0])    # left ankle with that foot on the ground, the bike standing still
WRIST = np.array([0.0, -13.0, -31.0])       # wrist from the grip's middle
KNEE = np.array([0.10, -0.62, 0.78])        # which way knees and elbows point (x outward)
ELBOW = np.array([0.86, 0.42, -0.28])
FORK = 13.0                                 # degrees the fork stands turned in a held turn


def angles_of(R):
    """rotation matrix -> x, y, z degrees (R = Ry Rx Rz, as npcanim.rotation)"""
    x = math.asin(max(-1.0, min(1.0, -R[1, 2])))
    if abs(R[1, 2]) < 0.99999:
        return np.degrees([x, math.atan2(R[0, 2], R[2, 2]), math.atan2(R[1, 0], R[1, 1])])
    return np.degrees([x, math.atan2(-R[2, 0], R[0, 0]), 0.0])


def about(axis, deg):
    k = np.asarray(axis, float) / np.linalg.norm(axis); a = math.radians(deg)
    K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + math.sin(a) * K + (1 - math.cos(a)) * K @ K


def swing(R, a, b):
    """turn the orientation R by the smallest rotation that takes direction a to b"""
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    v = np.cross(a, b); s = np.linalg.norm(v)
    return R if s < 1e-9 else about(v, math.degrees(math.atan2(s, a @ b))) @ R


def reach(S, T, la, lb, pole):
    """the middle joint of a two-bone limb from S to T, bending towards pole; T is drawn in when out of reach"""
    d = T - S; n = np.linalg.norm(d); m = (la + lb) * 0.995
    if n > m:
        T = S + d / n * m; d = T - S; n = m
    n = max(n, abs(la - lb) + 1.0)
    u = d / np.linalg.norm(d)
    x = (la * la - lb * lb + n * n) / (2 * n)
    p = pole - u * (pole @ u); p /= np.linalg.norm(p)
    return S + u * x + p * math.sqrt(max(la * la - x * x, 0.0)), T


STEER_AXIS = model.fork(1) - model.fork(0)


def on_fork(p, deg):
    """a point of the handlebars with the fork turned (positive: to the right)"""
    return model.STEER + about(STEER_AXIS, -deg) @ (p - model.STEER)


class Skeleton:
    def __init__(self, trees):
        """trees: 14 x (flags, x, y, z)"""
        self.t = [tuple(trees[k * 4:k * 4 + 4]) for k in range(14)]
        self.parent, stack = [None], []
        for k, (fl, *_o) in enumerate(self.t, 1):
            p = k - 1
            if fl & 1:
                p = stack.pop()
            if fl & 2:
                stack.append(p)
            self.parent.append(p)
        self.off = [np.zeros(3)] + [np.array(t[1:], float) for t in self.t]

    def world(self, off, ang):
        pos, rot = [np.array(off, float)], [rotation(ang[0])]
        for k in range(1, 15):
            p = self.parent[k]
            pos.append(pos[p] + rot[p] @ self.off[k]); rot.append(rot[p] @ rotation(ang[k]))
        return pos, rot

    def local(self, rot):
        return np.array([angles_of(rot[k] if k == 0 else rot[self.parent[k]].T @ rot[k]) for k in range(15)])


def fit(sk, off, ang, body=1.0, hands=1.0, feet=1.0, fork=0.0, down=0.0, grip=None):
    """one frame: offset and 15 x 3 angles (degrees) -> the same on the motorbike. body / hands / feet: how far each is
    moved to the bike (0 = as in TR3); hands and feet may be given per side: {-1: left, 1: right}; down: the left
    foot on the ground instead of its peg (0..1)"""
    hands, feet = [w if isinstance(w, dict) else {-1: w, 1: w} for w in (hands, feet)]
    grip = model.GRIP if grip is None else grip
    pos0, rot0 = sk.world(off, ang)
    off = np.array(off, float) + HIPS * body
    R = [None] * 15
    R[0] = about((1, 0, 0), PELVIS * body) @ rot0[0]
    R[7] = about((1, 0, 0), (PELVIS + CHEST) * body) @ rot0[7]
    R[14] = about((1, 0, 0), HEAD * body) @ rot0[14]
    pos = [None] * 15
    pos[0] = off
    for k in (1, 4, 7):
        pos[k] = pos[0] + R[0] @ sk.off[k]
    for k in (8, 11, 14):
        pos[k] = pos[7] + R[7] @ sk.off[k]

    def limb(chain, target, pole, w, end_rot):
        a, b, c = chain
        la, lb = np.linalg.norm(sk.off[b]), np.linalg.norm(sk.off[c])
        T = pos0[c] * (1 - w) + target * w
        p0 = pos0[b] - (pos0[a] + pos0[c]) / 2
        p0 = p0 / max(np.linalg.norm(p0), 1e-6)
        M, T = reach(pos[a], T, la, lb, p0 * (1 - w) + pole / np.linalg.norm(pole) * w)
        R[a] = swing(rot0[a], rot0[a] @ sk.off[b], M - pos[a])
        R[b] = swing(rot0[b], rot0[b] @ sk.off[c], T - M)
        R[c] = end_rot
        pos[b], pos[c] = M, T
    for s, ch in LEGS.items():
        x, h, z = model.PEG
        t = model.P(s * x, h, z) + ANKLE * (s, 1, 1)
        g = down if s < 0 else 0.0
        t = t * (1 - g) + STAND * g + np.array([-60.0, -18.0, 0]) * (4 * g * (1 - g))   # round the peg, not through it
        fl = about((1, 0, 0), -8 * feet[s]) @ rot0[ch[2]]
        if g:                                # flat on the ground, toes a little out
            fl = swing(fl, fl @ np.array([0, 0, 1.0]), fl @ np.array([0, 0, 1.0]) * (1 - g) + np.array([-0.22, 0.02, 1.0]) * g)
        limb(ch, t, KNEE * (s, 1, 1), feet[s], fl)
    for s, ch in ARMS.items():
        g = on_fork(grip * (s, 1, 1), fork)
        t = g + WRIST
        limb(ch, t, ELBOW * (s, 1, 1), hands[s], rot0[ch[2]])
        # the hand: palm over the grip, fingers forward and down
        d = np.array([-0.10 * s, 0.42, 0.90])
        R[ch[2]] = swing(rot0[ch[2]], rot0[ch[2]] @ np.array([0, 1.0, 0]),
                         (rot0[ch[2]] @ np.array([0, 1.0, 0])) * (1 - hands[s]) + d / np.linalg.norm(d) * hands[s])
    return off, sk.local(R)


def ease(t, a, b):
    """0 before a, 1 after b, smooth between"""
    u = min(max((t - a) / (b - a), 0.0), 1.0)
    return u * u * (3 - 2 * u)


def plan(anim, t, n):
    """how frame t (of n) of TR3's vehicle animation anim goes onto the bike: the keywords of fit()"""
    w = dict(body=1.0, hands=1.0, feet=1.0, fork=0.0, down=0.0)
    if anim in (9, 23, 10, 24):              # getting on (9 from the right, 23 from the left) and off (10, 24)
        near = 1 if anim in (9, 10) else -1
        if anim in (9, 23):
            w = dict(body=ease(t, 14, 46), hands={near: ease(t, 12, 26), -near: ease(t, 30, 46)},
                     feet={near: ease(t, 8, 18), -near: ease(t, 40, 54)})
        else:
            w = dict(body=1 - ease(t, 2, 28), hands={-near: 1 - ease(t, 12, 26), near: 1 - ease(t, 30, 46)},
                     feet={-near: 1 - ease(t, 4, 14), near: 1 - ease(t, 34, 50)})
        w.update(fork=0.0, down=1.0)
    elif anim == 16:                         # coming to a stop: the left foot goes down
        w['down'] = ease(t, 2, n - 3)
    elif anim in (17, 18):                   # standing: revving, waiting
        w['down'] = 1.0
    elif anim in (19, 28):                   # thrown off
        k = 1 - ease(t, 0, 5 if anim == 28 else 12)
        w = dict(body=k, hands=k, feet=k, fork=0.0)
    elif anim in (3, 4, 5, 20, 21, 22):      # turning: in, held, out
        side = -1 if anim < 6 else 1
        k = {0: ease(t, 0, n - 1), 1: 1.0, 2: 1 - ease(t, 0, n - 1)}[(anim - 3) if anim < 6 else (anim - 20)]
        w['fork'] = side * FORK * k
    return w


# the hips' own movement in TR3's frames that the bike's lower bars do not allow: (sideways, up) shares kept
CALM = {3: (0.3, 1), 4: (0.3, 1), 5: (0.3, 1), 20: (0.3, 1), 21: (0.3, 1), 22: (0.3, 1),
        6: (1, 0.5), 7: (1, 0.5), 8: (1, 0.5), 25: (1, 0.5), 26: (1, 0.5), 27: (1, 0.5)}


def refit(sk, anim, t, n, off, ang, idle):
    """TR3's frame t (of n) of anim -> the motorbike's; idle: the offset of TR3's sitting pose"""
    off = np.array(off, float)
    if anim in CALM:
        kx, ky = CALM[anim]
        off = idle + (off - idle) * (kx, ky, 1)
    return fit(sk, off, ang, **plan(anim, t, n))
