"""Knees and elbows bend one way only. The last thing done to every row of the townspeople's motions, whatever made it:
a take, two clips laid together, a hand brought to its place, flesh kept out of the ground.

    run.py limbs OLD NEW           people.trp again with every limb mended; nothing else in it changes

The hinge of a knee or an elbow is not written here: it is where the joint bends in the people that were captured. A limb
that bends the wrong way is turned over about the line from hip to ankle (shoulder to wrist): foot and hand stay where
they are and turned as they are, the joint between them comes out on the side it has in a body. What leaves the
hinge's plane comes back into it. A wrist goes as far as a wrist goes.
"""
import struct
import sys

import numpy as np

PARENT = [-1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 9, 10, 9, 12, 3, 14, 15, 16, 17, 18, 17, 20, 0, 22, 23, 24, 0, 26, 27, 28]
LIMBS = ((22, 23, 24), (26, 27, 28), (7, 8, 9), (15, 16, 17))                  # upper, lower, end: legs, then arms
KNEE, ELBOW, WRIST = 3., 7., 80.                                               # degrees out of the plane: captured people never pass 2.0 and 5.4; of a wrist
FRONT, FOOT = 95., 48.                                                         # a hanging arm's elbow from straight behind; the toes from the way the knee points
STIFF = 2.                                                                      # a straight limb is never quite straight

unit = lambda v: v/np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
dot = lambda a, b: (a*b).sum(-1, keepdims=True)
into = lambda m, v: np.einsum('nji,nj->ni', m, v)                               # a way of the room, as the bone sees it
out = lambda m, v: np.einsum('nij,nj->ni', m, v)


def matrix(q):
    q = unit(np.asarray(q, float))
    x, y, z, w = np.moveaxis(q, -1, 0)
    return np.stack([1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w), 2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w),
                     2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)], -1).reshape(q.shape[:-1]+(3, 3))


def quat(m):
    from scipy.spatial.transform import Rotation as R
    return R.from_matrix(m.reshape(-1, 3, 3)).as_quat().reshape(m.shape[:-2]+(4,))


def pose(q, off):
    m = matrix(q[:, :30])
    g, p = np.zeros_like(m), np.zeros((len(q), 30, 3))
    g[:, 0] = m[:, 0]
    for i in range(1, 30):
        a = PARENT[i]
        g[:, i] = g[:, a]@m[:, i]
        p[:, i] = p[:, a]+g[:, a]@off[i]
    return g, p


def about(axis, a):
    from scipy.spatial.transform import Rotation as R
    return R.from_rotvec(axis*a[:, None]).as_matrix()


def arc(u, v):
    """The shortest turn from one way to another."""
    from scipy.spatial.transform import Rotation as R
    u, v = unit(u), unit(v)
    return R.from_quat(np.concatenate([np.cross(u, v), 1+dot(u, v)+1e-9], 1)).as_matrix()


def hinges(q, off):
    """For each limb the axis its joint bends about, as the upper bone sees it, bending being the turn about +axis."""
    g, p = pose(q, off)
    found = []
    for a, b, c in LIMBS:
        u, v = unit(p[:, b]-p[:, a]), unit(p[:, c]-p[:, b])
        k = np.cross(u, v)
        s = np.linalg.norm(k, axis=1)
        k = into(g[:, a], k)[(s > .5) & (dot(u, v)[:, 0] > -.8)]
        h = unit(k.mean(0))
        for _ in range(5):                                  # the few that are wrong have no say
            h = unit(k[unit(k)@h > .7].mean(0))
        found.append(h)
    return found


def bent(g, p, limb, hinge):
    """Degrees: the bend about the hinge (less than none: the wrong way), and what leaves its plane."""
    a, b, c = limb
    H = out(g[:, a], np.broadcast_to(hinge, (len(g), 3)))
    u, v = unit(p[:, b]-p[:, a]), unit(p[:, c]-p[:, b])
    H = unit(H-u*dot(H, u))
    side = np.degrees(np.arcsin(np.clip(dot(v, H)[:, 0], -1, 1)))
    f = v-H*dot(v, H)
    return np.degrees(np.arctan2(dot(np.cross(u, f), H)[:, 0], dot(u, f)[:, 0])), side, H, u


def faults(q, off, hinge):
    """How many degrees each row's limbs are out of what a body does: rows x 4 (legs, arms)."""
    g, p = pose(q, off)
    res = []
    for k, limb in enumerate(LIMBS):
        f, s, _, _ = bent(g, p, limb, hinge[k])
        f = np.where(f < -150, f+360, f)                    # folded up altogether
        # A straight limb has no plane: there a few degrees sideways are nothing.
        res.append(np.maximum(np.maximum(0, -f-1), np.maximum(0, np.abs(s)-(KNEE if k < 2 else ELBOW)-.5)))
    return np.stack(res, 1)


def mend(q, off, hinge, clip=None):
    """Rows x 30 (or 32) x 4 turns against the parent, one figure's; returns them mended. clip: a number for each row, the same
    within a clip. Rows that are right stay as they are, to the bit."""
    q = np.array(q, float)
    clip = np.zeros(len(q), int) if clip is None else np.asarray(clip)
    bad = faults(q, off, hinge)
    for k, limb in enumerate(LIMBS):
        r = np.flatnonzero(bad[:, k] > 0)
        if not len(r):
            continue
        a, b, c = limb
        g, p = pose(q[r], off)
        f, s, H, u = bent(g, p, limb, hinge[k])
        f = np.where(f < -150, f+360, f)
        most = KNEE if k < 2 else ELBOW
        F, S = np.radians(np.maximum(np.abs(f), STIFF)), np.radians(np.clip(s, -most, most))
        want = p[:, c]-p[:, a]
        l1, l2 = np.linalg.norm(off[b]), np.linalg.norm(off[c])
        # The bend that puts the end as far from the hip as it was.
        d = np.linalg.norm(want, axis=1)
        F = np.where(np.abs(s) > most, np.arccos(np.clip((d*d-l1*l1-l2*l2)/(2*l1*l2)/np.maximum(np.cos(S), .5), -1, 1)), F)
        F = np.maximum(F, np.radians(STIFF))
        v = (u*np.cos(F)[:, None]+np.cross(H, u)*np.sin(F)[:, None])*np.cos(S)[:, None]+H*np.sin(S)[:, None]
        old = unit(p[:, c]-p[:, b])
        lower = arc(old, v)@g[:, b]
        turn = arc(u*l1+v*l2, want)
        G, L = turn@g[:, a], turn@lower
        up = g[:, PARENT[a]]
        q[r, a] = quat(np.swapaxes(up, 1, 2)@G)
        q[r, b] = quat(np.swapaxes(G, 1, 2)@L)
        q[r, c] = quat(np.swapaxes(L, 1, 2)@g[:, c])
    return wrists(turned_limbs(q, off, clip), off)


def body_front(p):
    """The chest's own up and front."""
    left, up = unit(p[:, 7]-p[:, 15]), unit(p[:, 4]-p[:, 1])
    front = unit(np.cross(left, up))
    return np.cross(front, left), front


def elbow_way(p, limb):
    """Of an arm that hangs: the degrees its elbow is turned from straight behind, about the line from shoulder to wrist; how
    sure that is (0..1: it hangs, and it is bent); the line."""
    a, b, c = limb
    up, front = body_front(p)
    x = unit(p[:, c]-p[:, a])
    m = p[:, b]-p[:, a]
    m = m-x*dot(m, x)
    far = np.linalg.norm(m, axis=1)
    back = unit(-front-x*dot(-front, x))
    ang = np.degrees(np.arctan2(dot(np.cross(back, m), x)[:, 0], dot(back, m)[:, 0]))
    hang = np.clip((-dot(x, up)[:, 0]-.62)/.2, 0, 1)*np.clip((dot(x, front)[:, 0]*-1+.55)/.2, 0, 1)
    return ang, hang*np.clip((far-.012)/.02, 0, 1), x


def foot_way(p, limb):
    """The degrees the toes are turned about the shin from where the knee points, how sure that is, the shin."""
    a, b, c = limb
    t, x, toe = unit(p[:, b]-p[:, a]), unit(p[:, c]-p[:, b]), unit(p[:, c+1]-p[:, c])
    ahead = t-x*dot(t, x)                                   # bent, the thigh comes from behind the shin's front
    f = toe-x*dot(toe, x)
    ang = np.degrees(np.arctan2(dot(np.cross(ahead, f), x)[:, 0], dot(ahead, f)[:, 0]))
    return ang, np.clip((np.linalg.norm(ahead, axis=1)-.26)/.17, 0, 1)*np.clip((np.linalg.norm(f, axis=1)-.35)/.2, 0, 1), x


def one_way(ang, most, clip):
    """How far each row is past the limit. While it stays past it, it goes back to the same side, though it may cross what is
    straight ahead, where left and right meet."""
    over = np.abs(ang) > most
    run = np.cumsum(np.r_[True, (over[1:] != over[:-1]) | (clip[1:] != clip[:-1])])-1
    side = np.sign(np.bincount(run, np.sign(ang)*(180.5-np.abs(ang)))+1e-9)[run]
    return np.where(over, np.where(np.sign(ang) == side, ang, ang+360*side)-most*side, 0)


def turned_limbs(q, off, clip):
    """An elbow that looks ahead beside the body, a foot wrung against its knee: back to where a body stops."""
    for limb in LIMBS[2:]:
        g, p = pose(q, off)
        ang, sure, x = elbow_way(p, limb)
        much = one_way(ang, FRONT, clip)*sure
        r = np.flatnonzero(np.abs(much) > .5)
        if len(r):
            a, b, c = limb
            T = about(x[r], np.radians(-much[r]))
            G, L_ = T@g[r, a], T@g[r, b]
            q[r, a] = quat(np.swapaxes(g[r, PARENT[a]], 1, 2)@G)
            q[r, c] = quat(np.swapaxes(L_, 1, 2)@g[r, c])
    for limb in LIMBS[:2]:
        g, p = pose(q, off)
        ang, sure, x = foot_way(p, limb)
        much = np.sign(ang)*np.maximum(0, np.abs(ang)-FOOT)*sure
        r = np.flatnonzero(np.abs(much) > .5)
        if len(r):
            b, c = limb[1:]
            q[r, c] = quat(np.swapaxes(g[r, b], 1, 2)@about(x[r], np.radians(-much[r]))@g[r, c])
    return q


def wrists(q, off):
    from scipy.spatial.transform import Rotation as R
    for low, hand, tip in ((8, 9, 10), (16, 17, 18)):
        g, p = pose(q, off)
        u, v = unit(p[:, hand]-p[:, low]), unit(p[:, tip]-p[:, hand])
        a = np.degrees(np.arccos(np.clip(dot(u, v)[:, 0], -1, 1)))
        r = np.flatnonzero(a > WRIST+1)
        if len(r):
            axis = unit(np.cross(v[r], u[r]))
            G = about(axis, np.radians(a[r]-WRIST))@g[r, hand]
            q[r, hand] = quat(np.swapaxes(g[r, low], 1, 2)@G)
    return q


def same_side(q, first, rows):
    """Neighbours of a clip on the same side of the sphere, as the card goes from one to the next."""
    for i in range(first+1, first+rows):
        s = np.sign((q[i, :30]*q[i-1, :30]).sum(-1, keepdims=True))
        q[i, :30] *= np.where(s == 0, 1, s)


def refit(old, new, say=print):
    raw = bytearray(open(old, 'rb').read())
    assert raw[:8] == b'TRPEOP01', old
    n, = struct.unpack_from('<I', raw, 8)
    at = {}
    for i in range(n):
        tag, stride, pos, size = struct.unpack_from('<4sIQQ', raw, 16+24*i)
        at[tag.decode()] = pos, size
    see = lambda t, d: np.frombuffer(raw, d, at[t][1]//np.dtype(d).itemsize, at[t][0])
    off = see('BONE', '<f4').reshape(-1, 42, 4, 4)[0, :30, 0, :3].astype(float)
    rows = see('MOVE', '<i2').reshape(-1, 32, 4)
    clips = see('CLIP', '<u4').reshape(-1, 8)
    whose = np.full(len(rows), -1)
    for i, c in enumerate(clips):
        whose[c[0]:c[0]+c[1]] = i
    man = np.zeros(len(rows), bool)                         # dogs have other bones; rows outside the clips are parts of a pose
    for c in clips:
        man[c[0]:c[0]+c[1]] = True
    dogs = [c for c in clips if beast(rows[c[0]:c[0]+c[1]])]
    for c in dogs:
        man[c[0]:c[0]+c[1]] = False
    q = rows/32767.
    k = np.flatnonzero(man)
    hinge = hinges(q[k][::7], off)
    was = faults(q[k], off, hinge)
    done = mend(q[k], off, hinge, whose[k])
    now = faults(done, off, hinge)
    touched = k[np.abs(done-q[k]).max((1, 2)) > 1e-7]
    full = q.copy()
    full[k] = done
    for c in clips:
        if man[c[0]] and np.isin(np.arange(c[0], c[0]+c[1]), touched).any():
            same_side(full, c[0], c[1])
    res = rows.copy()
    change = np.zeros(len(rows), bool)
    for c in clips:
        if man[c[0]] and np.isin(np.arange(c[0], c[0]+c[1]), touched).any():
            change[c[0]:c[0]+c[1]] = True
    res[change, :30] = np.rint(np.clip(full[change, :30], -1, 1)*32767).astype('<i2')
    raw[at['MOVE'][0]:at['MOVE'][0]+at['MOVE'][1]] = res.astype('<i2').tobytes()
    open(new, 'wb').write(raw)
    name = ('left knee', 'right knee', 'left elbow', 'right elbow')
    say(f'{len(clips)} clips ({len(dogs)} of dogs), {len(k)} rows; {len(touched)} rows mended in {sum(np.isin(np.arange(c[0], c[0]+c[1]), touched).any() for c in clips)} clips')
    for i in range(4):
        say(f'  {name[i]:12s} rows out by more than 3 degrees: {int((was[:, i] > 3).sum()):5d} -> {int((now[:, i] > 3).sum())}, the worst {was[:, i].max():.0f} -> {now[:, i].max():.1f}')
    return was, now


def beast(rows):
    """A dog's clip leaves the spine alone (people_motion.py dog_clips); nobody else's does."""
    return bool((np.abs(rows[:, 1:4, :3]) < 3).all())


if __name__ == '__main__':
    refit(*sys.argv[1:3])
