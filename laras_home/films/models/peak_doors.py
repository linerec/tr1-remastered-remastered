"""The two leaves of the great doors and the eye of the wolf on the lintel, in the place of the set `peak`.

Bones: `east`, `west` (hinges at the jambs' feet, leaning with them), `eye`. Clips:
`open` 7.6 s: the grit goes, a jerk, then 88 degrees inwards (the film's shots 7 and 8 are one movement); `shut` 2.95 s: back, faster at the end; `eye` .5 s: the disc sinks.
"""
import importlib.util
import os

import numpy as np

_s = importlib.util.spec_from_file_location('film_peak_set', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'sets', 'peak.py'))
peak = importlib.util.module_from_spec(_s)
_s.loader.exec_module(peak)


def ease(t):
    t = np.clip(t, 0, 1)
    return t*t*(3-2*t)


def opening(t):
    """how far open, 0..1, t seconds after they begin"""
    t = np.asarray(t, float)
    jerk = .012*ease(t/.22)+.010*ease((t-.75)/.2)
    way = ease(np.clip((t-.9)/6.3, 0, 1))**.92
    return np.clip(jerk*(1-way)+way, 0, 1)


def shutting(t):
    """1 .. 0: heavy to begin with, then it falls into its frame"""
    u = np.clip(np.asarray(t, float)/2.85, 0, 1)
    return np.clip(1-(.35*u+.65*u**2.6), 0, 1)


def axis(side):
    a = np.array([-side*peak.LEAN, peak.DOOR_H, 0.])
    return a/np.linalg.norm(a)


def turned(side, open_):
    from modelkit import qaxis
    a = -np.radians(88.*np.asarray(open_, float))*side
    # peak.swing turns by the right-hand formula in the set's left-handed axes; the quaternion does the same
    return qaxis(np.broadcast_to(axis(side), a.shape+(3,)), a)


def boss():
    """the disc with the ring: x to the viewer's left (east), lying on the lintel's front"""
    r = np.array([0, .035, .075, .085, .105, .115, .150, .172, .176, .176])
    z = np.array([.030, .030, .030, .012, .012, .036, .036, .030, .018, -.14])
    n = 48
    a = np.arange(n)*2*np.pi/n
    V = np.concatenate([np.stack([q*np.cos(a), q*np.sin(a), 0*a+w], 1) for q, w in zip(r, z)])
    k = np.arange(len(r)*n).reshape(len(r), n)
    b = np.roll(k, -1, 1)
    F = np.concatenate([np.stack([k[:-1], k[1:], b[1:]], -1).reshape(-1, 3), np.stack([k[:-1], b[1:], b[:-1]], -1).reshape(-1, 3)])
    return V, peak.toward(V, F, (0, 0, 1))


def build(M):
    c, h = peak.dressed_picture()
    M.material('stone', colour=c, high=h, rough=.82, relief=.05, metres=3.2)
    for side, n in ((1, 'east'), (-1, 'west')):
        M.bone(n, 'root', (side*peak.DOOR_W, 0, -.54))
        V, F = peak.leaf(side, 0.)
        ao = peak.SHADE[len(V)]
        uv = np.stack([-V[:, 0]/3.2, -V[:, 1]/3.2], 1)
        w = np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
        w /= np.maximum(np.linalg.norm(w, axis=1), 1e-12)[:, None]
        rim = (np.abs(w[:, 2]) < .35) & (np.ptp(V[F][:, :, 2], axis=1) > .2)      # the narrow sides, from front to back: the picture from their own side
        M.mesh(V, F[~rim], 'stone', uv=uv, bone=n, ao=ao, smooth_=40)
        E = V[F[rim]].reshape(-1, 3)
        side_ = np.repeat(np.abs(w[rim, 0]) > np.abs(w[rim, 1]), 3)
        M.mesh(E, np.arange(len(E)).reshape(-1, 3), 'stone', uv=np.stack([np.where(side_, E[:, 2], E[:, 0]), np.where(side_, -E[:, 1], E[:, 2])], 1)/3.2, bone=n, smooth_=20)
    M.bone('eye', 'root', (peak.EYE[0], peak.EYE[1], peak.LINTEL_Z))
    V, F = boss()
    V = V+np.array([peak.EYE[0], peak.EYE[1], peak.LINTEL_Z])
    M.mesh(V, F, 'stone', uv=np.stack([-V[:, 0]/3.2, -V[:, 1]/3.2], 1), bone='eye', smooth_=40)
    rest = np.array(M.rest, float)
    names = M.bone_names

    def rows(t, f, sink=0.):
        q = np.tile(rest, (len(t), 1, 1))
        for side, n in ((1, 'east'), (-1, 'west')):
            q[:, names.index(n), 3:] = turned(side, f(t))
        q[:, names.index('eye'), 2] = rest[names.index('eye'), 2]-sink
        return q
    M.clip('open', rows(np.arange(0, 7.601, 1/30), opening, .085), 30.)
    M.clip('shut', rows(np.arange(0, 2.951, 1/30), shutting, 0.), 30.)
    t = np.arange(0, .501, 1/30)
    M.clip('eye', rows(t, lambda t: 0*t, .085*ease(t/.32)), 30.)
    M.clip('opened', rows(np.zeros(2), lambda t: 0*t+1, .085), 30.)
    M.clip('closed', rows(np.zeros(2), lambda t: 0*t), 30.)
