"""The hall of the judgement itself, all that moves of it: the round floor of six-sided plates with a pit in its middle, eight columns, the
roof with its three signs, the ring that comes out of the floor, the cage it draws up, the ice. (The case that shuts round her in the end is
FILMS' bud: models/bud_closing.py.) 0 0 0 is where she stands; the sets' axes.
Clips: open; ring (light first, then the ring to a man's height, 3 s); close (11 s: ring and cage, ice from 4.8 s); sink (7 s: the whole
hall goes down until the roof is the floor)."""
import numpy as np

from art4 import art, grey
from modelkit import BOTH_SIDES, GLOW, SOFT, qaxis
from setkit import load, smooth, tiling

SIDE = 1024
R, PIT, ROOF = 10.55, 3.9, 8.6                                      # of the floor; of the pit for the bud's leaves; the roof's upper side
court = load('court')


def build(M):
    b = court.cast_bronze()
    n = SIDE
    v = (np.arange(n)/n)[:, None]
    M.material('bronze', colour=b['colour'], high=b['high'], rough=b['rough'], metal=.7, relief=.012, metres=2.4)
    # the plates of the floor: gold gone green
    c = art('bronze_plate')
    h = grey(c)
    g = smooth(tiling(n, 211, 2.6, 1, 30), -.9, 1.2)[..., None]
    old = (np.array([.40, .33, .10], np.float32)*(1-g)+np.array([.25, .32, .17], np.float32)*g)*(.55+.8*h[..., None])
    M.material('plate', colour=np.clip(old, 0, 1), high=h, rough=np.clip(.60-.25*h, .2, .9), metal=.55, relief=.010, metres=1.6)
    d = art('roof_three_signs', n, 'L', (.183, .183, .817, .817) if False else None)
    M.material('signs', colour=np.clip(np.array([.13, .10, .065], np.float32)*(.5+.5*h[..., None])+np.array([.85, .50, .16], np.float32)*(smooth(d, .55, .9)*.75)[..., None], 0, 1), high=d, rough=np.clip(.6-.25*d, .2, .9), metal=.75, relief=.16, metres=21.)
    # the columns: rows of hammered signs between bands
    r = np.random.default_rng(14)
    m = np.zeros((n, n), np.float32)
    for k in range(9):                                               # nine panels up the shaft, a sign of strokes in every other quarter
        y0 = int((k+.18)*n/9)
        for q in range(4):
            x0 = int((q+.5)*n/4)
            for _ in range(5):
                a, w = r.integers(-52, 52), r.integers(7, 13)
                top, high = r.integers(0, 40), r.integers(18, 46)
                if r.random() < .5:
                    m[y0+top:y0+top+high, max(x0+a, 0):x0+a+w] = 1
                else:
                    m[y0+top:y0+top+w, max(x0+a, 0):x0+a+high] = 1
    from scipy import ndimage
    m = ndimage.gaussian_filter(m, 1.5)
    band = np.exp(-(((v*9) % 1-.02)/.035)**2)+np.exp(-(((v*9) % 1-.98)/.035)**2)
    hh = np.clip(.5+.25*h-.34*m+.45*band, 0, 1)
    M.material('column', colour=np.clip(b['colour']*(1.15-.55*m[..., None])*(1+.5*band[..., None]), 0, 1), high=hh, rough=np.clip(.55-.2*h, .2, .9), metal=.7, relief=.05, metres=4.6)
    M.material('dark', colour=(.018, .015, .013), rough=.8)
    M.material('lamps', colour=(1., .95, .82), emit=9., flags=GLOW | BOTH_SIDES)
    M.material('glow', colour=(1., .80, .45), emit=2.2, flags=GLOW | BOTH_SIDES)
    i_ = art('ice_wall')
    hi = grey(i_)
    M.material('ice', colour=np.clip(i_*1.05, 0, 1), high=hi, rough=np.clip(.35-.2*hi, .06, .6), relief=.05, metres=2., emit=.12)
    M.material('ice_thin', colour=np.clip(i_*1.1, 0, 1), alpha=np.clip(.18+.62*hi, 0, 1), rough=.12, emit=.35, flags=SOFT | BOTH_SIDES)

    for name in ('stage', 'ring', 'cage', 'thin', 'ice', 'light'):
        M.bone(name)
    # ---- the floor: hexagons with a joint, a rim round the pit, a rim outside
    s = 1.02
    w = s*3**.5
    a6 = np.radians(np.arange(6)*60+30)
    V, F, uv = [], [], []
    for i in range(-14, 15):
        for j in range(-14, 15):
            cx, cz = (i+(j % 2)*.5)*w, j*s*1.5
            p = np.stack([cx+(s-.045)*np.cos(a6), cz+(s-.045)*np.sin(a6)], 1)
            d_ = np.hypot(p[:, 0], p[:, 1])
            if d_.min() > R-.2 or d_.max() < PIT+.25:
                continue
            f = np.clip(d_, PIT+.24, R-.30)/np.maximum(d_, 1e-6)
            p = p*f[:, None]
            c0 = p.mean(0)
            inner = c0+(p-c0)*.955
            k = len(V)
            y = r.uniform(-.006, .004)
            V += [(q[0], y, q[1]) for q in inner]+[(q[0], y-.03, q[1]) for q in p]
            F += [(k, k+t, k+t+1) for t in range(1, 5)]
            for t in range(6):
                u = (t+1) % 6
                F += [(k+t, k+6+t, k+6+u), (k+t, k+6+u, k+u)]
            uv += [(q[0]/1.6, -q[1]/1.6) for q in np.concatenate([inner, p])]
    V, F, uv = np.array(V), np.array(F), np.array(uv)
    M.mesh(V, court.up(V, F), 'plate', uv=uv, bone='stage', smooth_=0)

    def flat(r0, r1, y, mat, bone='stage', rows=1, size=2.4):
        V, F = court.annulus(r0, r1, y, rows=rows)
        M.mesh(V, F, mat, uv=np.stack([V[:, 0]/size, -V[:, 2]/size], 1), bone=bone)

    def wall(r_, y0, y1, mat, bone='stage', inside=False, size=2.4, n_=96, rep=None):
        V, F = court.pipe(r_, y0, y1, inside, n_)
        t = np.arctan2(V[:, 0], V[:, 2])
        t[n_], t[-1] = 2*np.pi, 2*np.pi
        t = np.where(t < -1e-6, t+2*np.pi, t)
        M.mesh(V, F, mat, uv=np.stack([t/(2*np.pi)*(rep or round(2*np.pi*r_/size)), -V[:, 1]/size], 1), bone=bone)
    flat(PIT, R, -.028, 'dark')
    for r0, r1, y in ((PIT, PIT+.22, .03), (R-.28, R, .03)):
        flat(r0, r1, y, 'bronze')
        wall(r0, y-.06, y, 'bronze', inside=True)
        wall(r1, y-.06, y, 'bronze')
    wall(PIT, -1.15, .0, 'bronze', inside=True)
    flat(.0, PIT, -1.14, 'dark')
    wall(.50, -1.14, -.02, 'bronze', n_=40)
    flat(0., .50, -.02, 'plate', size=1.6)
    wall(R, -9., 0., 'bronze')
    # ---- columns and roof
    for k in range(8):
        a = np.radians(22.5+45*k)
        c0 = np.array([9.0*np.sin(a), 0, 9.0*np.cos(a)])
        prof = [(.98, 0), (.98, .16), (.86, .22), (.74, .34), (.70, .5), (.665, 7.3), (.74, 7.42), (.90, 7.58), (.98, 7.66), (.98, 7.95)]
        t = np.linspace(0, 2*np.pi, 33)
        P = np.array([[c0+(q*np.sin(u), y, q*np.cos(u)) for u in t] for q, y in prof])
        m_, n_ = P.shape[:2]
        i, j = np.meshgrid(np.arange(m_-1), np.arange(n_-1), indexing='ij')
        p, q_, s_, t_ = i*n_+j, i*n_+j+1, (i+1)*n_+j+1, (i+1)*n_+j
        F = np.concatenate([np.stack([p, q_, s_], -1).reshape(-1, 3), np.stack([p, s_, t_], -1).reshape(-1, 3)])
        V = P.reshape(-1, 3)
        f = -np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
        bad = (f*(V[F].mean(1)-c0)*[1, 0, 1]).sum(1) < 0
        F[bad] = F[bad][:, ::-1]
        M.mesh(V, F, 'column', uv=np.stack([np.broadcast_to(t/(2*np.pi), (m_, n_)), np.broadcast_to(np.array([-y/8. for _, y in prof])[:, None], (m_, n_))], -1).reshape(-1, 2), bone='stage')
    V, F = court.annulus(0, R, ROOF, rows=3)
    M.mesh(V, F, 'signs', uv=np.stack([.5+V[:, 0]/R*.425*1.0, .5-V[:, 2]/R*.425], 1), bone='stage')
    wall(R, 7.95, ROOF, 'bronze')
    V, F = court.annulus(0, R, 7.95)
    M.mesh(V, F[:, ::-1], 'bronze', uv=np.stack([V[:, 0]/2.4, V[:, 2]/2.4], 1), bone='stage')
    # ---- the ring (its lamps are dashes), the cage under it, both from below the pit's floor
    q = 1.92
    for r0, y0, y1, ins in ((q+.16, 0, .34, False), (q-.10, 0, .34, True)):
        wall(r0, y0, y1, 'bronze', 'ring', ins, n_=60)
    for y in (0, .34):
        V, F = court.annulus(q-.10, q+.16, y, 60)
        M.mesh(V, F if y else F[:, ::-1], 'bronze', uv=V[:, [0, 2]]/2.4, bone='ring')
    for k in range(18):
        a = np.linspace(k*20+4, k*20+14, 5)*np.pi/180
        V = np.concatenate([np.stack([(q+.166)*np.sin(a), np.full(5, y), (q+.166)*np.cos(a)], 1) for y in (.12, .22)])
        F = np.concatenate([[(i, i+1, i+6), (i, i+6, i+5)] for i in range(4)])
        M.mesh(V, F, 'lamps', bone='ring')
    V, F, seg = [], [], []
    cols, high = 14, 4.2                                             # a mesh of long hexagons, wire 3 cm
    da, dh = 2*np.pi/cols, .62
    for k in range(cols):
        for m_ in range(int(high/dh)):
            a, y = (k+(m_ % 2)*.5)*da, -m_*dh
            pts = [(a-da*.5, y-dh*.33), (a, y), (a+da*.5, y-dh*.33), (a+da*.5, y-dh)]
            for (a0, y0), (a1, y1) in zip(pts[:-1], pts[1:]):
                seg.append(((q*np.sin(a0), y0, q*np.cos(a0)), (q*np.sin(a1), y1, q*np.cos(a1))))
    for p0, p1 in np.array(seg):
        e = p1-p0
        out = np.array([p0[0]+p1[0], 0, p0[2]+p1[2]])
        out /= np.linalg.norm(out)
        side = np.cross(e, out)
        side *= .016/np.linalg.norm(side)
        k = len(V)
        V += [p0-side, p0+side, p1+side, p1-side]
        F += [(k, k+1, k+2), (k, k+2, k+3), (k, k+2, k+1), (k, k+3, k+2)]
    M.mesh(np.array(V), np.array(F), 'column', bone='cage', smooth_=0, uv=np.array(V)[:, :2]/4)
    # ---- ice: first a veil with needles, then the thing itself
    for name, mat, r0, r1 in (('thin', 'ice_thin', 1.06, 1.00), ('ice', 'ice', .98, .94)):
        t = np.linspace(0, 2*np.pi, 49)
        y = np.linspace(0, 3.3, 12)
        rag = .10*np.sin(t*7)+.07*np.sin(t*13+1)
        P = np.stack([(r0+(r1-r0)*y[:, None]/3.3)*(1+.02*np.sin(t*5+y[:, None]*2))*np.sin(t), y[:, None]*(1+.05*rag), (r0+(r1-r0)*y[:, None]/3.3)*(1+.02*np.sin(t*5+y[:, None]*2))*np.cos(t)], -1)
        i, j = np.meshgrid(np.arange(11), np.arange(48), indexing='ij')
        p, q_, s_, t_ = i*49+j, i*49+j+1, (i+1)*49+j+1, (i+1)*49+j
        F = np.concatenate([np.stack([p, q_, s_], -1).reshape(-1, 3), np.stack([p, s_, t_], -1).reshape(-1, 3)])
        V = P.reshape(-1, 3)
        f = -np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
        bad = (f*V[F].mean(1)*[1, 0, 1]).sum(1) < 0
        F[bad] = F[bad][:, ::-1]
        M.mesh(V, F, mat, uv=np.stack([np.broadcast_to(t/(2*np.pi)*3, (12, 49)), np.broadcast_to(-y[:, None]/2., (12, 49))], -1).reshape(-1, 2), bone=name)
    V, F = court.annulus(.56, .74, 0, 48)
    M.mesh(V, F, 'glow', bone='light')

    names, fps = M.bone_names, 24
    rest = np.array(M.rest, float)
    B = {k: names.index(k) for k in names}
    away = -9.

    def rows(t, **y):
        o = np.tile(rest, (len(t), 1, 1))
        for k in ('ring', 'cage', 'thin', 'ice', 'light'):
            o[:, B[k], 1] = away
        for k, v in y.items():
            o[:, B[k], 1] = v
        return o
    one = np.zeros(1)
    M.clip('open', rows(one), fps)
    t = np.arange(int(3*fps)+1)/fps
    rise = lambda t, a=0.: -.75+4.95*smooth(t, a+.25, a+2.35)
    M.clip('ring', rows(t, ring=rise(t), cage=np.minimum(rise(t), 9), light=-.04+0*t), fps)
    t = np.arange(int(11*fps)+1)/fps
    for name, on in (('close', 0.), ('close_on', 1.2)):             # `close_on`: the ring stands where `ring` has it after 1.2 s (prison 21 to 22)
        M.clip(name, rows(t, ring=rise(t+on), cage=rise(t+on), light=np.where(t < 7, -.04, away), thin=-4.7+4.65*smooth(t, 4.0, 7.0), ice=-4.8+4.7*smooth(t, 5.0, 8.2)), fps)
    t = np.arange(int(9.5*fps)+1)/fps
    o = rows(t)
    down = -ROOF*smooth(t, .5, 5.4)
    o[:, B['stage'], 1] = down
    M.clip('sink', o, fps)
    M.spot('floor', at=(0, 0, 0))
