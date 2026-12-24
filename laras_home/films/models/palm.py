"""One palm of sets/island.py that bends in front of the lens, and in the end flies past it. Clips: wind, gale (both over and over), torn."""
import numpy as np

from art4 import art, grey
from modelkit import BOTH_SIDES, qaxis, qmul
from setkit import load, smooth

SIDE = 512
isle = load('island')
TALL = 9.2


def build(M):
    c = art('palm_bark', 512)
    M.material('trunk', colour=c, high=grey(c), rough=.95, relief=.03, metres=1.1)
    M.material('green', colour=(.185, .27, .085), rough=.55, flags=BOTH_SIDES)
    M.material('dry', colour=(.36, .34, .12), rough=.65, flags=BOTH_SIDES)
    (V, F), top, fronds = isle.palm_parts(61, TALL)
    M.bone('low', at=(0, .2, 0))
    M.bone('mid', 'low', (top[0]*.25, TALL*.5-.2, top[2]*.25))
    M.bone('head', 'mid', (top[0]*.75, TALL*.5, top[2]*.75))
    t = np.clip(V[:, 1]/TALL, 0, 1)
    w = np.stack([np.clip(1-abs(t-k)*2.2, 0, 1) for k in (.05, .5, 1.)], 1)
    a = np.arctan2(V[:, 2], V[:, 0])
    M.mesh(V, F, 'trunk', uv=np.stack([a/6.2831853, -V[:, 1]/1.1], 1), bones=(np.tile([1, 2, 3], (len(V), 1)), w))
    r = np.random.default_rng(3)
    far = []
    for k, (V, F, T) in enumerate(fronds):
        b = M.bone(f'f{k}', 'head', (0, 0, 0))
        old = k % 5 == 4
        M.mesh(V, F, 'dry' if old else 'green', bone=b, smooth_=0)
        d = V.mean(0)-top
        far.append(np.arctan2(d[2], d[0]))
    far = np.array(far)
    rest = np.array(M.rest, float)
    names = M.bone_names
    fps, T = 24, 6.

    def rows(t, lean, shake, whip):
        """lean: degrees the whole of it bends to +x; whip: how the fronds stream that way."""
        o = np.tile(rest, (len(t), 1, 1))
        W = 6.2831853/T
        gust = .6+.4*np.sin(W*t)*np.sin(W*2*t+1)
        for k, m in (('low', .25), ('mid', .35), ('head', .4)):
            o[:, names.index(k), 3:] = qaxis(np.broadcast_to([0, 0, 1.], (len(t), 3)), np.radians(-(lean*m*gust+shake*m*np.sin(W*(3+m*5)*t+m*9))))
        for k, a in enumerate(far):
            i = names.index(f'f{k}')
            turn = -np.sin(a)*whip*gust+shake*2.2*np.sin(W*(5+k % 4)*t+k)              # about the upright: they swing round to leeward
            dip = whip*.55*gust*(np.cos(a) < 0)+shake*1.8*np.sin(W*(7+k % 3)*t+k*2)
            axis = np.array([-np.sin(a), 0, np.cos(a)])
            o[:, i, 3:] = qmul(qaxis(np.broadcast_to([0, 1., 0], (len(t), 3)), np.radians(turn)), qaxis(np.broadcast_to(axis, (len(t), 3)), np.radians(dip)))
        return o
    t = np.arange(int(T*fps))/fps
    M.clip('wind', rows(t, 4, 1.6, 12), fps, loop=True)
    M.clip('gale', rows(t, 17, 4.2, 46), fps, loop=True)
    o = rows(t, 26, 6, 64)
    q = qmul(qaxis(np.broadcast_to([.35, .2, .9], (len(t), 3)), 6.2831853*t/T*3), qaxis(np.broadcast_to([1., 0, 0], (len(t), 3)), .6*np.sin(t)))
    o[:, 0, 3:] = q
    M.clip('torn', o, fps, loop=True)
