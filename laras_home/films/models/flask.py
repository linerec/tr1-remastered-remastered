"""The bollard on Ocean Quay that serves as Winston's table, with two saucers. 0 0 0 on the quay under its middle; its top .75 high. Flask and cups are
models of their own (tea_flask, tea_cup): they go through hands."""
import numpy as np

from setkit import tube

SIDE = 256


def round_(M, profile, mat, at=(0, 0, 0), n=28, bone='root'):
    p = np.asarray(profile, float)
    a = np.arange(n)*2*np.pi/n
    V = np.stack([p[:, None, 0]*np.sin(a), np.broadcast_to(p[:, None, 1], (len(p), n)), p[:, None, 0]*np.cos(a)], -1).reshape(-1, 3)+np.asarray(at, float)
    i, j = np.meshgrid(np.arange(len(p)-1), np.arange(n), indexing='ij')
    b, c, d, e = i*n+j, i*n+(j+1) % n, (i+1)*n+(j+1) % n, (i+1)*n+j
    F = np.concatenate([np.stack([b, c, d], -1).reshape(-1, 3), np.stack([b, d, e], -1).reshape(-1, 3)])
    # outwards is to the left of the way the profile goes
    M.mesh(V, F, mat, bone=bone, smooth_=48)


def build(M):
    M.material('iron', colour=(.045, .05, .055), rough=.55, metal=.5)
    M.material('tartan', colour=(.24, .035, .030), rough=.45)
    M.material('steel', colour=(.62, .62, .60), rough=.22, metal=.95)
    M.material('china', colour=(.80, .78, .72), rough=.18)
    M.material('tea', colour=(.16, .065, .018), rough=.08)
    round_(M, [(.30, 0), (.30, .05), (.20, .10), (.17, .16), (.165, .52), (.23, .60), (.245, .66), (.235, .72), (.20, .745), (0, .75)], 'iron')
    for x, z in ((.075, .055), (.060, -.085)):
        round_(M, [(0, .004), (.062, .010), (.066, .016), (.050, .013), (.026, .010), (0, .010)], 'china', (x, .75, z))
