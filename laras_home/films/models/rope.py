"""The rope of `modern.film`: a chain of bones; its clips are worked out by weight and wind, in the set's own metres."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import pictures as pic                                      # noqa: E402

N, SEG, R = 80, .70, .016
SIDE = 256


def build(M):
    names = [f'r{i}' for i in range(N)]; M.bones(names, [-1]*N, np.array([[0, -i*SEG, 0, 0, 0, 0, 1.] for i in range(N)])); m = M.material('hemp', rough=.9, colour=pic.timber(69, (132, 104, 66), None)['colour'][::4, ::4])
    k, sub = 7, 3; V, W, I, U = [], [], [], []
    for i in range(N*sub-sub+1):
        q = i/sub; a = int(min(q, N-1)); t = q-a
        for j in range(k): b = 2*np.pi*j/k; V.append((R*np.cos(b), -q*SEG, R*np.sin(b))); I.append((a, min(a+1, N-1))); W.append((1-t, t)); U.append((j/k*2, q*SEG*4))
    n = N*sub-sub; F = [f for i in range(n) for j in range(k) for f in ((i*k+j, i*k+(j+1) % k, (i+1)*k+(j+1) % k), (i*k+j, (i+1)*k+(j+1) % k, (i+1)*k+j))]
    M.mesh(np.array(V), np.array(F)[:, ::-1], m, uv=np.array(U), bones=(np.array(I), np.array(W))); at = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'moves', 'rope.npz')
    if os.path.exists(at):
        z = np.load(at)
        for c in z.files: M.clip(c, z[c], 30.)
