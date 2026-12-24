"""On board the SECOND WIND, for before_mines.film: the foredeck at sea, the hold under its hatch, the inside of a crate, and the shaft under water.

0 0 0: the middle of the hatch at the deck's height, z to the bow (8.2). The film brings the sea: `air sea -2.6 ...` (and `sea none` for the places below). Three more places stand by themselves, one over the other: the hold's
floor of sacks at y -40, the crate at y 40, the shaft at y -120. The island is no part of this: the film brings it when it is there.
"""
import math

import numpy as np

import ships
import townkit
from carpentry import Work
from painted import painted
from setkit import fbm, tiling

SIDE = 1024
SEA = -2.6


def canvas(n, seed=61):
    """Old mail sacks: a coarse weave, creases, stains."""
    y, x = np.mgrid[0:n, 0:n]
    weave = .5+.25*np.sin(x*math.tau/8)*np.sign(np.sin(y*math.tau/16))+.25*np.sin(y*math.tau/8)*np.sign(np.sin(x*math.tau/16))
    a, b = tiling(n, seed, 2.6, 1, 14), tiling(n, seed+1, 1.4, 3, 200)
    c = np.array([176, 166, 142], np.float32)/255*(.86+.16*weave[..., None])*(1+.10*a[..., None]+.05*b[..., None])
    return dict(colour=np.clip(c, 0, 1), high=np.clip(.5+.30*(weave-.5)+.16*a, 0, 1), rough=np.full((n, n), .95, np.float32), relief=.004)


def sack(seed):
    """A mail sack that lies: full, flat below, gathered at one end and tied, its mouth fanned out, the cloth in folds towards the string."""
    n, m = 46, 60
    t, a = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, math.tau, m, endpoint=False), indexing='ij')
    e = lambda x: np.clip(x, 0, 1)**2*(3-2*np.clip(x, 0, 1))
    full = np.minimum(1-(1-np.clip(t/.13, 0, 1))**2.4, 1)
    neck = 1-.86*e((t-.66)/.20)+.36*e((t-.885)/.10)
    k = full*neck*(1+.10*fbm(np.cos(a)*1.3+seed*3.1, np.sin(a)*1.3+t*3.2, 3, 90+seed))
    pull = np.exp(-((t-.80)/.13)**2)+.7*e((t-.88)/.08)
    k = k*(1+pull*(.13*np.sin(a*9+seed+2.2*np.sin(a*2+seed))+.06*np.sin(a*17+seed*2)))+.012*np.sin(t*34+3*np.cos(a*2+seed))*np.exp(-((t-.45)/.3)**2)*full
    c, q = np.cos(a), np.sin(a)
    z, y = .37*k*np.sign(c)*np.abs(c)**.82, .21*k*np.sign(q)*np.abs(q)**.86
    y = np.where(y < -.10, -.10-.18*(-.10-y), y)+.10+.035*np.sin(t*3.1+seed)
    x = -.60+1.22*t+.03*np.sin(t*5+seed)
    w = Work()
    w.grid(np.stack([x, y, z], -1), 'canvas', close=True)
    i = int(.865*(n-1))
    ring = np.stack([x[i], y[i], z[i]], -1)
    mid = ring.mean(0)
    w.tube(np.concatenate([mid+(ring-mid)*1.10, (mid+(ring-mid)*1.10)[:1]]), .013, 'canvas', (.50, .36, .20), sides=6, cap=False)
    return w


def hold(S, y):
    """Under the hatch: sacks to lie on, the ship's side with its ribs and a round window, stowed things, the ladder's foot."""
    w = Work()
    side = (.62, .64, .60)
    for i in range(9):                                       # the side bends in below; seen from inside
        a, b = -4.+i, -3.+i
        for (h0, x0), (h1, x1) in (((-.5, .1), (.4, .34)), ((.4, .34), (1.3, .46)), ((1.3, .46), (2.6, .5))):
            w.quad((a, h0, 2.6-.5+x0), (b, h0, 2.6-.5+x0), (b, h1, 2.6-.5+x1), (a, h1, 2.6-.5+x1), 'plating', side)
        w.bar((a, -.4, 2.14), (a, .4, 2.38), .07, .16, 'metal', (.46, .50, .48))
        w.bar((a, .4, 2.38), (a, 2.6, 2.54), .07, .16, 'metal', (.46, .50, .48))
    for h in (.98, 2.35):
        w.box((-4, h, 2.22), (5, h+.07, 2.46), 'metal', (.44, .48, .46))
    w.box((-4, 2.55, -3.2), (5, 2.62, 2.7), 'plating', side, skip='u')
    w.quad((5, -.5, 2.6), (5, -.5, -3.2), (5, 2.6, -3.2), (5, 2.6, 2.6), 'plating', side)
    w.quad((-4, -.5, -3.2), (-4, -.5, 2.6), (-4, 2.6, 2.6), (-4, 2.6, -3.2), 'plating', side)
    w.quad((5, -.5, -3.2), (-4, -.5, -3.2), (-4, 2.6, -3.2), (5, 2.6, -3.2), 'plating', side)
    w.box((-4, -.7, -3.2), (5, -.02, 2.7), 'canvas', skip='d')
    w.into_set(S, 'hold', at=(0, y, 0), smooth_=0)
    p = Work()                                               # the window: a brass ring, bolts, the glass that shines with the day
    p.lathe([(.27, 0), (.27, .04), (.25, .07), (.20, .07), (.17, .05), (.17, .0)], 'chrome', sides=36, pitch=90)
    for i in range(8):
        a = i*math.tau/8
        p.lathe([(.016, 0), (.016, .02), (0, .024)], 'chrome', sides=8, at=(.222*math.cos(a), .222*math.sin(a), -.068), pitch=90)
    a = np.linspace(0, math.tau, 33)[:-1]
    ring = np.stack([.172*np.cos(a), .172*np.sin(a), 0*a-.02], 1)
    p.add(np.concatenate([[(0, 0, -.02)], ring]), [(0, 1+i, 1+(i+1) % 32) for i in range(32)], 'dayglass')
    p.into_set(S, 'window', at=(.32, y+1.12, 2.31), smooth_=40)
    r = np.random.default_rng(5)
    for k in range(5):
        sack(k).into_set(S, f'sack{k}', put=False, smooth_=75)
    for i in range(46):                                      # a floor of sacks, higher against the side
        x, z = r.uniform(-3.4, 4.2), r.uniform(-2.6, 1.9)
        up = .10*r.random()+.22*max(0, z-.9)
        if math.hypot((x-.0)/1.3, (z-.2)/.7) < 1:
            up = .02
        S.put(f'sack{r.integers(5)}', x, y-.03+up, z, r.uniform(0, 360), r.uniform(.8, 1.15), tint=('#ffffff', '#e8dfca', '#d6d2c4')[r.integers(3)])
    q = Work()                                               # life jackets on a hook, a coil, a crate or two
    for i, x in enumerate((-1.45, -1.28, -1.10)):
        q.box((-.17, -.55, -.07), (.17, 0, .07), 'gloss', (.80, .25, .04), at=(x, 1.85, 2.20), yaw=8*i, bevel=.05)
    a = np.linspace(0, math.tau*3, 73)
    q.tube(np.stack([2.35+.30*np.cos(a), .30+.055*a/math.tau, 1.2+.27*np.sin(a)], 1), .030, 'gloss', (.60, .50, .30), sides=7)
    q.into_set(S, 'stowed', at=(0, y, 0), smooth_=50)
    S.lamp(.32, y+1.12, 1.9, 4.5, (.75, .92, 1.), -1.2, name='port')
    S.inside(-4, y-1, -3.3, 5, y+2.7, 2.8, .02)


def crate(S, y):
    """Inside the crate: boards, one of them a finger's breadth away from the next, straw."""
    w = Work()
    r = np.random.default_rng(6)
    for i in range(7):
        a = -.60+i*.172
        gap = .035 if i == 4 else .006
        for m, q in (((a, 0), (.62, .66)), ):
            w.box((a, 0, .66), (a+.166-gap, 1.02, .69), 'planks', (.9, .9, .85))
            w.box((a, 0, -.69), (a+.166, 1.02, -.66), 'planks', (.85, .85, .8))
            w.box((-.63, 0, a*1.06), (-.60, 1.02, a*1.06+.168), 'planks', (.88, .88, .82))
            w.box((.60, 0, a*1.06), (.63, 1.02, a*1.06+.168), 'planks', (.88, .88, .82))
    w.box((-.63, 1.02, -.69), (.63, 1.05, .69), 'planks', (.8, .8, .75))
    w.box((-.63, -.03, -.69), (.63, 0, .69), 'planks', (.8, .8, .75))
    for _ in range(340):
        x, z, a = r.uniform(-.58, .58), r.uniform(-.64, .64), r.uniform(0, math.tau)
        l = r.uniform(.05, .16)
        w.bar((x, .01+.05*r.random(), z), (x+l*math.cos(a), .02+.09*r.random(), z+l*math.sin(a)), .004, .002, 'gloss', (.62, .50, .26))
    w.into_set(S, 'crate_inside', at=(0, y, 0), smooth_=0)
    S.inside(-.7, y-.1, -.75, .7, y+1.1, .75, .02)


def shaft(S, y):
    """The island's foot under water: a hole in the rock, bars across it bent aside, light far in."""
    w = Work()
    m, k = 26, 44
    t, a = np.meshgrid(np.linspace(0, 1, m), np.linspace(0, math.tau, k, endpoint=False), indexing='ij')
    z = -9+t*40
    R = 1.75+6.5*np.clip((-1.0-z)/8, 0, 1)**1.4
    n = fbm(np.cos(a)*2.2+z*.35, np.sin(a)*2.2+z*.21+5, 5, 71)
    R = R*(1+.30*n)
    P = np.stack([R*np.cos(a), 1.6+R*np.sin(a)*.95, z], -1)
    w.grid(P, 'wetrock', close=True)
    for x in (-1.2, -.72, 1.15):
        w.tube([(x, -.6, 1.2), (x+.02, 3.8, 1.25)], .035, 'rust', (.8, .7, .6), sides=8)
    for x, d in ((-.24, -.42), (.24, .45), (.70, .30)):       # the ones somebody has bent
        s = np.linspace(0, 1, 9)
        w.tube(np.stack([x+d*np.sin(s*math.pi)*1.1, -.6+4.4*s, 1.2+.25*np.sin(s*math.pi)], 1), .035, 'rust', (.8, .7, .6), sides=8)
    for h in (.35, 2.9):
        w.box((-1.7, h, 1.17), (1.7, h+.07, 1.27), 'rust', (.7, .6, .5))
    w.into_set(S, 'shaft', at=(0, y, 0), smooth_=70)
    S.inside(-9, y-8, -9.5, 9, y+9, 32, .06)


def build(S):
    n = SIDE
    a, b = tiling(n, 31, 2.0, 1, 160), tiling(n, 32, 1.2, 10, 500)
    S.material('wetrock', colour=np.clip(np.array([70, 74, 72], np.float32)/255*(1+.22*a[..., None]+.10*b[..., None]), 0, 1), high=np.clip(.5+.16*a+.06*b, 0, 1), rough=.45, relief=.10, metres=3., deep=True)
    S.material('black', colour=(.002, .002, .002), rough=1.)
    S.material('canvas', metres=.9, **painted('mail_sack', lambda: canvas(n), .006, .95))
    S.material('dayglass', colour=np.broadcast_to(np.array([.72, .90, 1.], np.float32), (n, n, 3)), rough=.2, emit=1.6, lamp='port')
    townkit.into_set(S, 'ship', ships.foredeck, at=(0, SEA, -ships.HATCH), yaw=-90)
    d = Work()                                               # what one sees through the open hatch
    d.box((-.95, .004, -1.), (.95, .02, 1.), 'black')
    d.into_set(S, 'below')
    hold(S, -40.)
    crate(S, 40.)
    shaft(S, -120.)
    S.stand_on(-30, -30, 30., np.zeros((3, 3)))
    S.mark('hatch', 0, 0, 0, 0)
    S.mark('hold', 0, -39.75, .2, 90)
    S.sky(hour=11.5, cloud=.45, wind=.3)
