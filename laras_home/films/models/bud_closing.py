"""FILMS' bud (models/bud.py) on the day it was shut: its five leaves lie open in the pit round her, rise, and close; the two hoops go round
them. Clips: inlaid, close (4.4 s), closed, sink (with the hall: models/tomb.py)."""
import numpy as np

from modelkit import qaxis, qmul
from setkit import load, smooth

SIDE = 1024
bud = load('bud', 'models')


def build(M):
    bud.build(M)
    M.clips, M.rows = [], []
    names, fps = M.bone_names, 24
    rest = np.array(M.rest, float)

    def rows(t, lean, hoop, y=0.):
        o = np.tile(rest, (len(t), 1, 1))
        for k in range(bud.PETALS):
            a = (k+.5)*2*np.pi/bud.PETALS
            i = names.index(f'petal{k}')
            q = lean(t, k)
            o[:, i, 3:] = qmul(o[:, i, 3:], qaxis(np.array([np.cos(a), 0, -np.sin(a)]), np.radians(q)))
            o[:, i, 1] += -.52*smooth(q, 8, 80)+y                   # hinged a little under the floor
        for q in range(2):
            i = names.index(f'hoop{q}')
            o[:, i, 1] += hoop(t, q)+y
        o[:, names.index('core'), 1] += y
        return o
    wide = [88, 86, 89, 87, 88]
    none = lambda t, q: -6.+0*t
    M.clip('inlaid', rows(np.zeros(1), lambda t, k: wide[k]+0*t, none), fps)
    t = np.arange(int(4.4*fps)+1)/fps
    shut = lambda t, k: wide[k]*(1-smooth(t, .10*((k*2) % 5), 2.9+.12*((k*2) % 5)))**1.1
    M.clip('close', rows(t, shut, lambda t, q: -(3.4 if q else 2.2)*(1-smooth(t, 2.6+.25*q, 4.1+.1*q))-.0), fps)
    M.clip('closed', rows(np.zeros(1), lambda t, k: 0*t, lambda t, q: 0*t), fps)
    t = np.arange(int(9.5*fps)+1)/fps
    M.clip('sink', rows(t, lambda t, k: 0*t, lambda t, q: 0*t, (-8.6*smooth(t, .5, 5.4))), fps)
