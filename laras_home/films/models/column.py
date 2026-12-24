"""The light that stands on the hill: a white core without an edge (planes that cross in its axis, each fading outwards), three skins of blue threads that turn against one another. 460 metres, foot at 0 0 0.
Clips: up (over and over), rise (it shoots up in a third of a second), dies (it is drawn in from above)."""
import numpy as np

from modelkit import BOTH_SIDES, GLOW, SOFT, qaxis
from setkit import smooth, tiling

SIDE = 512
HIGH = 460.


def threads(seed, thin):
    n = SIDE
    a = tiling(n, seed, 2.0, 2, 90, (.16, 1.))
    b = tiling(n, seed+1, 1.7, 3, 160, (.10, 1.))
    line = np.exp(-(a/thin)**2)+.8*np.exp(-(b/(thin*.8))**2)
    veil = np.clip(.5+.35*tiling(n, seed+2, 2.6, 1, 14, (.3, 1.)), 0, 1)
    return np.clip(.26*veil+.80*line, 0, 1)


def build(M):
    x = (np.arange(SIDE)+.5)/SIDE*2-1
    run = np.clip(1+.10*tiling(SIDE, 9, 2.2, 1, 30, (1., .12)), .7, 1.3)                    # streaks along it
    a = (.62*np.exp(-(x/.30)**2)+.20*np.exp(-(x/.62)**2))*(1-smooth(abs(x), .80, .995))
    a = np.clip(a[None]*run, 0, 1)
    w = np.exp(-(x/.34)**2)[None, :, None]
    c = np.broadcast_to(np.array([.30, .62, 1.])*(1-w)+np.array([.93, .98, 1.])*w, (SIDE, SIDE, 3))
    M.material('core', colour=c, alpha=a, emit=7., flags=GLOW | BOTH_SIDES | SOFT)
    for k, (thin, light) in enumerate(((.30, 7.), (.22, 5.5), (.16, 4.5))):
        a = threads(40+k*7, thin)
        c = np.stack([.42+.5*a, .72+.28*a, np.ones_like(a)], -1)
        M.material(f'skin{k}', colour=c, alpha=a, emit=light, flags=GLOW | BOTH_SIDES | SOFT)
    parts = []
    for name, r0, r1, sides, turns, rep in (('core', 6.6, 5.6, 24, 0, 1), ('skin0', 8.4, 8.0, 32, .11, 2), ('skin1', 11.0, 11.4, 32, -.07, 3), ('skin2', 15.0, 18.5, 36, .045, 4)):
        b = M.bone('b_'+name)
        y = np.array([-20, 0, 40, 120, 260, HIGH])
        if name == 'core':
            for k in range(6):
                e = np.array([np.sin(np.pi*k/6), 0, np.cos(np.pi*k/6)])*9.5
                q = np.array([-e, e, e, -e])+[[0, -20, 0], [0, -20, 0], [0, HIGH, 0], [0, HIGH, 0]]
                M.mesh(q, [(0, 1, 2), (0, 2, 3)], name, uv=[(.002, 0), (.998, 0), (.998, -5), (.002, -5)], bone=b, smooth_=0)
            parts.append(turns)
            continue
        a = np.linspace(0, 2*np.pi, sides+1)
        r = np.interp(y, (0, HIGH), (r0, r1))+(5.5*np.exp(-np.maximum(y, 0)/14.) if name != 'core' else 0)
        V = np.stack([r[:, None]*np.sin(a), np.broadcast_to(y[:, None], (len(y), sides+1)), r[:, None]*np.cos(a)], -1).reshape(-1, 3)
        uv = np.stack([np.broadcast_to(a/6.2831853*rep, (len(y), sides+1)), np.broadcast_to(-y[:, None]/90., (len(y), sides+1))], -1).reshape(-1, 2)
        i, j = np.meshgrid(np.arange(len(y)-1), np.arange(sides), indexing='ij')
        p, q, s, t = i*(sides+1)+j, i*(sides+1)+j+1, (i+1)*(sides+1)+j+1, (i+1)*(sides+1)+j
        F = np.concatenate([np.stack([p, s, q], -1).reshape(-1, 3), np.stack([p, t, s], -1).reshape(-1, 3)])
        M.mesh(V, F, name, uv=uv, bone=b)
        parts.append(turns)
    rest = np.array(M.rest, float)
    fps = 24

    def rows(t, y):
        o = np.tile(rest, (len(t), 1, 1))
        for k, w in enumerate(parts):
            o[:, k+1, 3:] = qaxis(np.broadcast_to([0, 1., 0], (len(t), 3)), 6.2831853*w*t)
            o[:, k+1, 1] = y+(0 if not k else 1.6*np.sin(6.2831853*t*(.6+.23*k)+k))
        return o
    t = np.arange(int(20*fps))/fps
    M.clip('up', rows(t, 0*t), fps)
    M.clip('rise', rows(t, -(HIGH+25)*(1-smooth(t, 0, .38))), fps)
    t = np.arange(int(3*fps))/fps
    M.clip('dies', rows(t, -(HIGH+25)*smooth(t, .05, .55)**1.3), fps)
