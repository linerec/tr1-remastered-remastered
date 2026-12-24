"""What holds her in prison.film: two posts of bronze in the pit, on each a block that is shut round her forearm, and slack cables between.
Clips: shut; open (the blocks part and slide away, the posts go down into the floor, 3 s)."""
import numpy as np

import flying
from art4 import art
from modelkit import qaxis
from setkit import load, smooth, tube

SIDE = 1024
SHOULDER, ARM = 1.50, .64                                           # how high her arms are held (Natla in heels, scale .88); from her middle to the middle of the block
court = load('court')


def block(x0, x1, y0, y1, z0, z1, bevel=.02):
    """A box out of six slabs' outer sides."""
    P = lambda x, y, z: (x, y, z)
    faces = [[P(x0, y0, z0), P(x1, y0, z0), P(x1, y1, z0), P(x0, y1, z0)], [P(x1, y0, z1), P(x0, y0, z1), P(x0, y1, z1), P(x1, y1, z1)], [P(x0, y0, z1), P(x0, y0, z0), P(x0, y1, z0), P(x0, y1, z1)],
             [P(x1, y0, z0), P(x1, y0, z1), P(x1, y1, z1), P(x1, y1, z0)], [P(x0, y1, z0), P(x1, y1, z0), P(x1, y1, z1), P(x0, y1, z1)], [P(x0, y0, z1), P(x1, y0, z1), P(x1, y0, z0), P(x0, y0, z0)]]
    c = np.array([(x0+x1)/2, (y0+y1)/2, (z0+z1)/2])
    V, F, U = [], [], []
    for q in faces:
        q = np.array(q, float)
        v, f, u, n = flying.slab(*q, .05, bevel)
        if n@(q.mean(0)-c) < 0:
            v, f, u, n = flying.slab(q[1], q[0], q[3], q[2], .05, bevel)
        F.append(f+sum(map(len, V)))
        V.append(v)
        U.append(u)
    return np.concatenate(V), np.concatenate(F), np.concatenate(U)


def build(M):
    b = court.cast_bronze()
    M.material('bronze', colour=np.clip(b['colour']*np.array([1.25, .95, .75], np.float32), 0, 1), high=b['high'], rough=b['rough'], metal=.75, relief=.003, metres=1.2)
    M.material('rack', colour=(.17, .105, .055), rough=.4, metal=.85)
    M.material('cable', colour=(.34, .19, .075), rough=.45, metal=.6)
    for s, name in ((-1, 'l'), (1, 'r')):
        M.bone('post_'+name)
        for k in ('up', 'low'):
            M.bone(f'{k}_{name}', 'post_'+name)
        x = s*1.36
        V, F, U = block(x-.09, x+.09, -1.1, 2.75, -.11, .11)
        M.mesh(V, F, 'bronze', uv=U/1.2, bone='post_'+name, smooth_=0)
        for k in range(26):                                          # the rack the block runs on
            y = .12+k*.10
            V, F, U = block(x-s*.09-.02, x-s*.09+.02, y, y+.055, -.05, .05, .006)
            M.mesh(V, F, 'rack', uv=U, bone='post_'+name, smooth_=0)
        a, e = sorted((s*(ARM-.20), s*(1.36-.07)))
        for k, (y0, y1) in dict(up=(SHOULDER+.005, SHOULDER+.17), low=(SHOULDER-.17, SHOULDER-.005)).items():
            V, F, U = block(a, e, y0, y1, -.16, .16, .03)
            M.mesh(V, F, 'bronze', uv=U/1.2, bone=f'{k}_{name}', smooth_=0)
            V, F, U = block(min(s*(ARM-.24), s*(ARM-.12)), max(s*(ARM-.24), s*(ARM-.12)), y0+(.0 if k == 'up' else .03), y1-(.03 if k == 'up' else .0), -.115, .115, .02)      # the cuff that shuts on her
            M.mesh(V, F, 'rack', uv=U, bone=f'{k}_{name}', smooth_=0)
        for i in range(4):                                           # cables that hang from the block and go into the floor beside her
            t = np.linspace(0, 1, 26)
            p0, p1 = np.array([s*(ARM+.08+.12*i), SHOULDER-.16, -.08+.05*i]), np.array([s*(.30+.05*i), -.9, -.30-.05*i])
            P = p0+(p1-p0)*t[:, None]
            P[:, 0] += s*(.30+.05*i)*np.sin(np.pi*t)*.55
            P[:, 1] -= (.55+.12*i)*4*t*(1-t)*.8
            V, F = tube(P, .011, 6)
            M.mesh(V, F, 'cable', bone='post_'+name)
    names, fps = M.bone_names, 24
    rest = np.array(M.rest, float)
    M.clip('shut', rest[None], fps)
    t = np.arange(int(3*fps)+1)/fps
    o = np.tile(rest, (len(t), 1, 1))
    for s, name in ((-1, 'l'), (1, 'r')):
        part = smooth(t, .15, .75)
        o[:, names.index('up_'+name), 1] += .16*part
        o[:, names.index('low_'+name), 1] -= .16*part
        o[:, names.index('post_'+name), 0] += s*.22*smooth(t, .7, 1.3)
        o[:, names.index('post_'+name), 1] -= 4.0*smooth(t, 1.2, 2.9)
    M.clip('open', o, fps)
