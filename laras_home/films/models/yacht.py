"""The owner's motor yacht of end.film: 24 metres, white, built with the town's kit (city/boats.py). PRIOR ENGAGEMENT on her stern, no port.

z ahead, y 0 the waterline. Clips: afloat (she lies and rolls a little), under_way (bow up, faster), sinks (stern first and without a word).
`burnt=True` (models/yacht_burnt.py) is what comes into Kingsmere: brown on the side that saw the fire, no windscreen, no raft.
"""
import math

import numpy as np

import boats
from boats import ANTIFOUL, BLACK, GREY, ORANGE, WHITE, Hull, house, portholes, ring_buoy, shell, strake
from kit import rgb
from modelkit import qaxis, qmul
from setkit import smooth, tiling
from art4 import FOLDER, art
import townkit

SIDE = 1024
LINES = Hull(24., 6.0, 1.35, (1.95, 1.9, 3.05), .88, .22, .46, 1.85, 2.7, .17, .05)
W, TEAK, TRIM = ('gloss', WHITE), 'teak', ('gloss', rgb(34, 40, 50))
DECK = 1.62                                                      # over the water, at the sides


def motor_yacht(k, burnt=False):
    h = LINES
    hull = ('plating', WHITE)
    shell(k, h, [(('gloss', ANTIFOUL), .10), (('gloss', rgb(30, 44, 66)), .34), (hull, None)], 0, TEAK, W, rail=W, n=40 if k.fine else 12, thick=.09, deck_y=DECK)
    strake(k, h, .34, ('gloss', rgb(150, 154, 158)), .05, None, .06)
    # Long lights in the side, three and three, as every such boat has them.
    for s in (1, -1):
        for x in (-4.6, -2.9, -1.2, 1.2, 2.9, 4.6):
            t = h.t(x)
            p, q = h.at(t-.022, 1.12), h.at(t+.022, 1.12)
            u = (q-p)/np.linalg.norm(q-p)
            c = (p+q)/2
            a = np.linspace(0, 2*math.pi, 17)[:-1]
            pts = np.array([c+u*.46*np.sign(math.cos(b))*abs(math.cos(b))**.55+np.array([0, .15*np.sign(math.sin(b))*abs(math.sin(b))**.75, .035]) for b in a])*(1, 1, s)
            k.poly(pts[::s], 'glass', uv=[(-7., 0.)]*len(pts))
        for j in range(2):                                       # the two gills of the engine room
            q = [h.at(h.t(x), 1.42+.12*j)*(1, 1, s)+(0, 0, s*.02) for x in (-9.2, -7.8, -6.4)]
            k.line(q, .05, TRIM, .03)
    y = DECK
    # saloon with a front that leans far back; wheelhouse glass in one with it
    house(k, -7.6, 5.4, 4.5, 3.3, y, y+2.05, W, 0, .72, .32, 3.4, W, .22, 0, taper=.26)
    def pane(pts, lit=True):
        for s in (1, -1):
            p = [(x, y_, z*s) for x, y_, z in pts]
            r = k.room()
            k.poly(p if s > 0 else p[::-1], 'glass', uv=[(-7., 0.)]*len(p))
    side = lambda x, up: np.interp(x, (-7.6, 5.4), (4.5/2, 3.3/2))-.26*up/2.05+.03          # the wall's distance from the middle
    P = lambda x, up: (x, y+up, float(side(x, up)))
    pane([P(-3.4, .74), P(.4, .74), P(.4, 1.72), P(-2.5, 1.72)])
    pane([P(.62, .74), P(3.3, .74), P(1.9, 1.72), P(.62, 1.72)])
    for j in range(4):                                           # louvres behind them
        k.line([P(-6.9+.1*j, .82+.22*j), P(-4.2+.16*j, .82+.22*j)], .06, TRIM, .03)
        k.line([(q[0], q[1], -q[2]) for q in (P(-6.9+.1*j, .82+.22*j), P(-4.2+.16*j, .82+.22*j))], .06, TRIM, .03)
    if not burnt:                                                # the windscreen: three panes in the leaning front
        f = lambda s, up: np.array([5.4-3.4*up/2.05+.03, y+up+.02, s*(3.3/2-.26*up/2.05-.10)])
        for a, b in ((-1, -.36), (-.32, .32), (.36, 1)):
            k.poly([f(a, .66), f(b, .66), f(b, 1.78), f(a, 1.78)][::-1], 'glass', uv=[(-7., 0.)]*4)
    else:
        f = lambda s, up: np.array([5.4-3.4*up/2.05+.03, y+up+.02, s*(3.3/2-.26*up/2.05-.10)])
        k.poly([f(-1, .66), f(1, .66), f(1, 1.78), f(-1, 1.78)][::-1], ('gloss', rgb(12, 12, 13)))
    # the flying bridge: a parapet that runs up aft into the arch
    z0 = y+2.12
    for s in (1, -1):
        g = np.array([[(-6.8, z0, s*2.0), (-3.4, z0, s*2.05), (.4, z0, s*1.8), (2.0, z0, s*1.1)], [(-7.2, z0+.75, s*1.95), (-3.6, z0+.62, s*2.0), (.1, z0+.58, s*1.72), (1.5, z0+.50, s*1.0)]])
        k.sheet(g, W, flip=s < 0, two=True)
    k.poly([(2.0, z0, -1.1), (2.0, z0, 1.1), (1.5, z0+.5, 1.0), (1.5, z0+.5, -1.0)], W)
    k.line([(1.5, z0+.5, 1.0), (.1, z0+.6, 1.72), (-3.6, z0+.64, 2.0)], .10, TRIM, .10)
    k.line([(1.5, z0+.5, -1.0), (.1, z0+.6, -1.72), (-3.6, z0+.64, -2.0)], .10, TRIM, .10)
    k.box(.2, z0, -.75, .9, z0+.85, .75, W, 'd', bevel=.08)      # the wheel's stand, two seats
    k.lathe([(.23, -.03), (.26, 0), (.23, .03)], 14, 'chrome', (.12, z0+.98, 0), cap=False)
    k.box(-1.3, z0, -.75, -.7, z0+.55, .75, ('cloth', rgb(232, 226, 208)), 'd', bevel=.06)
    k.box(-1.42, z0+.4, -.75, -1.28, z0+1.05, .75, ('cloth', rgb(232, 226, 208)), 'd', bevel=.05)
    for s in (1, -1):                                            # the arch, raked aft
        k.tube([(-5.6, z0, s*1.95), (-6.5, z0+1.15, s*1.7), (-7.1, z0+1.75, s*1.0)], [.17, .14, .11], W, 8)
    k.tube([(-7.1, z0+1.75, -1.0), (-7.15, z0+1.82, 0), (-7.1, z0+1.75, 1.0)], .11, W, 8)
    k.lathe([(.26, 0), (.30, .12), (.22, .26), (0, .30)], 14, W, (-7.1, z0+1.9, 0))
    k.tube([(-7.2, z0+2.1, .5), (-7.6, z0+4.4, .5)], [.03, .012], W, 5)
    if not burnt:                                                # the orange raft where everybody remembers it
        with k.at(-5.2, z0+.42, 0, 90):
            a = np.linspace(0, 2*math.pi, 21)
            k.tube(np.stack([1.0*np.cos(a), 0*a, .62*np.sin(a)], 1), .19, ('gloss', ORANGE), 8, closed=True)
            k.box(-.85, -.12, -.45, .85, -.02, .45, ('cloth', rgb(170, 70, 30)))
    # after deck, stern platform, ladder, rail
    k.box(-12.9, .28, -2.2, -11.75, .38, 2.2, TEAK)
    k.boxes([(-12.0, .4+.28*i, -.5, -11.9, .45+.28*i, .5) for i in range(5)], 'chrome')
    for s in (1, -1):
        k.rail([h.at(t, h.sheer(t))*(1, 1, s)-(0, 0, s*.10) for t in np.linspace(.36, .985, 12 if k.fine else 6)], .78, 'chrome', 1.35, 2, .014, .018)
        k.rail([h.at(t, h.sheer(t))*(1, 1, s)-(0, 0, s*.10) for t in (.02, .12, .22)], .72, 'chrome', 1.35, 2, .014, .018)
        k.boxes([(9.0, DECK+.55, s*.9-.1, 9.5, DECK+.62, s*.9+.1)], 'chrome')
    e = h.at(0., 1.95)
    k.rail([(e[0]+.05, 1.95, -e[2]+.15), (e[0]+.05, 1.95, -.7)], .72, 'chrome', 1.2, 2, .014, .018)
    k.rail([(e[0]+.05, 1.95, e[2]-.15), (e[0]+.05, 1.95, .7)], .72, 'chrome', 1.2, 2, .014, .018)
    k.box(-10.9, DECK, -1.6, -10.1, DECK+.46, 1.6, ('cloth', rgb(228, 222, 206)), 'd', bevel=.06)
    ring_buoy(k, -7.72, y+1.1, 1.35, -90, .30)
    x = h.at(0., 1.2)[0]
    with k.at(x-.03, 1.02, 0, -90):
        k.letters('PRIOR ENGAGEMENT', 0, .18, 0, .30, ('gloss', rgb(26, 34, 52)), deep=.012)


def scorch():
    """White paint after a great heat: brown to black from one end, blisters. The ordered picture if it is there."""
    if (FOLDER/'yacht_scorched.png').exists():
        return art('yacht_scorched', SIDE)
    x = np.arange(SIDE)[None]/SIDE
    n = tiling(SIDE, 3, 2.2, 1, 60)
    much = np.clip(1.05-1.5*x+.28*n, 0, 1)[..., None]
    a, b, c = np.array([.86, .85, .80]), np.array([.45, .29, .15]), np.array([.06, .05, .045])
    return np.clip(np.where(much < .5, a+(b-a)*much*2, b+(c-b)*(much*2-1))*(1+.05*tiling(SIDE, 4, 1., 20, 400)[..., None]), 0, 1).astype(np.float32)


def swing(t, roll, pitch, heave, seed=0.):
    """A hull in a small sea: turn about z (ahead), x (across), and up and down; frames x 7."""
    w = lambda a, s: np.sin(a*t+s+seed)
    q = qmul(qaxis(np.broadcast_to([0, 0, 1.], (len(t), 3)), np.radians(roll*(.7*w(1.05, 0)+.3*w(1.75, 2)))), qaxis(np.broadcast_to([1., 0, 0], (len(t), 3)), np.radians(pitch*(.7*w(.84, 1)+.3*w(1.89, 4)))))
    return np.concatenate([np.stack([0*t, heave*(.7*w(.84, .5)+.3*w(1.47, 3)), 0*t], 1), q], 1)


def build(M, burnt=False):
    n0 = len(M.parts)
    townkit.into_model(M, 'yacht_burnt' if burnt else 'yacht', motor_yacht, burnt=burnt)
    if burnt:                                                    # the hull's white wears the burnt picture, laid from bow to stern
        M.material('scorched', colour=scorch(), rough=.62)
        k = M.names.index('scorched')
        for i, p in enumerate(M.parts[n0:], n0):
            if M.names[int(p['mat'])].startswith('plating'):
                p['mat'] = k
                v = M.v[i]
                v['uv'] = np.stack([.5+v['p'][:, 2]/25., .98-v['p'][:, 1]/3.4], 1)
    M.spot('bow', at=(0, .4, 11.2)); M.spot('stern', at=(0, .2, -12.4)); M.spot('helm', at=(0, DECK+2.12, -.35)); M.spot('rail', at=(2.4, DECK+.9, 1.5))
    M.spot('steps', at=(.9, DECK, -11.2))
    fps = 15
    T = 2*math.pi/.21                                            # every wave above goes round a whole number of times in it: 29.9 s
    t = np.arange(int(round(T*fps)))/fps
    M.clip('afloat', swing(t, 2.2, .7, .10)[:, None], fps, loop=True)
    r = swing(t*2.2, 1.6, .9, .13)
    r[:, 3:] = qmul(qaxis(np.broadcast_to([1., 0, 0], (len(t), 3)), np.radians(np.full(len(t), -4.6))), r[:, 3:])
    r[:, 1] += .32
    M.clip('under_way', r[:, None], fps, loop=True)
    t = np.arange(int(9*fps)+1)/fps
    r = swing(t, 1.6, .5, .06)
    r[:, 1] -= 5.6*smooth(t, 1.2, 8.6)**1.25
    r[:, 3:] = qmul(qaxis(np.broadcast_to([1., 0, 0], (len(t), 3)), np.radians(-17*smooth(t, .3, 5.2)+9*smooth(t, 5.6, 8.8))), r[:, 3:])
    M.clip('sinks', r[:, None], fps)
