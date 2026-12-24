"""What people wear on their heads and the things they carry.

A Solid's corners carry a zone: which of the wearer's three colours, or one that never changes (ZONES).
"""
import math

import numpy as np

import people_cloth as C
from people_cloth import ease

ZONES = dict(a=0, b=1, c=2, black=3, chrome=4, paper=5, skin=6, brown=7, glass=8, red=9, cream=10, grey=11, dog=12)
# Bones beyond the skeleton: a hand's things that hang straight, the neutral head, the neutral chest, the ground.
HANGL, HANGR, HEAD, CHEST, ROOT = 30, 31, 32, 33, 34
SKIRT = {('Left', 'front'): 36, ('Right', 'front'): 37, ('Left', 'back'): 38, ('Right', 'back'): 39}      # hanging cloth: pushed by the legs, never through them
HOLDL, HOLDR = 40, 41                                       # what a hand holds and turns with it: upright as people97.py says
SLOTS = 42
MID = np.array([0, 1.64, -.004])


class Solid:
    def __init__(self):
        self.q = []

    def add(self, v, t, zone, bone=None, uv=None, n=None, ao=1.):
        v, t = np.asarray(v, float), np.asarray(t, int)
        n = C.normals(v, t) if n is None else np.asarray(n, float)
        self.q.append([v, n, np.zeros((len(v), 2)) if uv is None else np.asarray(uv, float), t, np.full(len(v), ZONES[zone]), bone, np.broadcast_to(ao, (len(v),)).astype(float)])
        return self

    def grid(self, rows, zone, bone=None, out=None, close=False):
        """out: a point the faces look away from."""
        q = np.asarray(rows, float)
        a, b = q.shape[:2]
        i = np.arange(a*b).reshape(a, b)
        t = np.concatenate([np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:]], -1).reshape(-1, 3), np.stack([i[:-1, :-1], i[1:, 1:], i[:-1, 1:]], -1).reshape(-1, 3)])
        v = q.reshape(-1, 3)
        k = v[t]
        t = t[np.linalg.norm(np.cross(k[:, 1]-k[:, 0], k[:, 2]-k[:, 0]), axis=1) > 1e-10]
        n = C.normals(v, t)
        c = v.mean(0) if out is None else np.asarray(out, float)
        if (n*(v-c)).sum() < 0:
            t, n = t[:, ::-1], -n
        if close:                                           # the first and last row are the same line
            m = n.reshape(a, b, 3)
            m[0] = m[-1] = m[0]+m[-1]
            n = m.reshape(-1, 3)
            n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
        u = np.stack(np.meshgrid(np.linspace(0, 1, a), np.linspace(0, 1, b), indexing='ij'), -1).reshape(-1, 2)
        return self.add(v, t, zone, bone, u, n)

    def tube(self, path, r, zone, bone=None, sides=6, ends=True):
        p = np.asarray(path, float)
        r = np.broadcast_to(np.asarray(r, float), (len(p),))
        d = np.gradient(p, axis=0)
        d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
        up = np.array([0, 0, 1.]) if abs(d[:, 2]).max() < .9 else np.array([1., 0, 0])
        rows = []
        for a in np.linspace(0, 2*np.pi, sides+1):
            e = np.cross(d, up)
            e /= np.maximum(np.linalg.norm(e, axis=1, keepdims=True), 1e-9)
            f = np.cross(d, e)
            rows.append(p+(e*math.cos(a)+f*math.sin(a))*r[:, None])
        q = np.stack(rows, 0)
        axis = p
        if ends:
            q = np.concatenate([np.repeat(p[None, :1], sides+1, 0), q, np.repeat(p[None, -1:], sides+1, 0)], 1)
            axis = np.concatenate([p[:1], p, p[-1:]])
        self.grid(q, zone, bone, close=True)
        e = self.q[-1]
        if (e[1]*(q-axis[None]).reshape(-1, 3)).sum() < 0:
            e[1], e[3] = -e[1], e[3][:, ::-1]
        return self

    def strap(self, path, wide, zone, bone=None, about=(0, 0, 0)):
        """Webbing along a path through these points, flat against what is round the upright line through about."""
        p = np.asarray(path, float)
        t = np.linspace(0, len(p)-1, (len(p)-1)*5+1)
        i = np.clip(t.astype(int), 0, len(p)-2)
        f = (t-i)[:, None]
        q = np.concatenate([2*p[:1]-p[1:2], p, 2*p[-1:]-p[-2:-1]])
        a, b, c, d = q[i], q[i+1], q[i+2], q[i+3]
        x = .5*(2*b+(c-a)*f+(2*a-5*b+4*c-d)*f*f+(3*b-a-3*c+d)*f**3)
        along = np.gradient(x, axis=0)
        along /= np.linalg.norm(along, axis=1, keepdims=True)
        out = x-np.asarray(about, float)
        out[:, 1] *= .25
        out -= along*(out*along).sum(1, keepdims=True)
        out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-6)
        side = np.cross(along, out)*wide/2
        k = np.arange(len(x))*3
        t = np.concatenate([np.stack([k[:-1]+a, k[1:]+a, k[1:]+a+1], 1) for a in (0, 1)]+[np.stack([k[:-1]+a, k[1:]+a+1, k[:-1]+a+1], 1) for a in (0, 1)])
        v, n = np.stack([x-side, x+out*.002, x+side], 1).reshape(-1, 3), np.stack([out-side/wide*.8, out, out+side/wide*.8], 1).reshape(-1, 3)
        n /= np.linalg.norm(n, axis=1, keepdims=True)
        q = v[t]
        back = (np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0])*n[t].sum(1)).sum(1) < 0
        t[back] = t[back][:, ::-1]
        return self.add(v, t, zone, bone, None, n)

    def pillow(self, lo, hi, zone, bone=None, taper=1., square=7.):
        """A box with worn edges: leather, not wood."""
        lo, hi = np.asarray(lo, float), np.asarray(hi, float)
        c, h = (lo+hi)/2, (hi-lo)/2
        a, rows = np.linspace(0, 2*np.pi, 25), []
        e = (np.abs(np.cos(a))**square+np.abs(np.sin(a))**square)**(-1/square)
        for t in (-1, -.97, -.88, -.6, 0, .6, .88, .97, 1):
            k = max(0, 1-abs(t)**square)**(1/square)*(1+(taper-1)*(t+1)/2)
            rows.append(np.stack([np.cos(a)*e*k, np.full(25, float(t)), np.sin(a)*e*k], 1)*h+c)
        return self.grid(np.stack(rows, 1), zone, bone, close=True)

    def box(self, lo, hi, zone, bone=None, taper=1.):
        lo, hi = np.asarray(lo, float), np.asarray(hi, float)
        c, h = (lo+hi)/2, (hi-lo)/2
        for ax in range(3):
            for s in (-1, 1):
                i, j = (ax+1) % 3, (ax+2) % 3
                q = []
                for u, w in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                    p = np.zeros(3)
                    p[ax], p[i], p[j] = s, u, w
                    k = taper if p[1] > 0 else 1.
                    q.append(c+p*h*np.array([k, 1, k]))
                if s < 0:
                    q = q[::-1]
                self.add(q, [(0, 1, 2), (0, 2, 3)], zone, bone, [(0, 0), (1, 0), (1, 1), (0, 1)])
        return self

    def done(self, bone=None, counts=None):
        """Three meshes: v n uv w ao t zone."""
        at = np.cumsum([0]+[len(e[0]) for e in self.q])
        v, n, uv, z, ao = (np.concatenate([e[i] for e in self.q]) for i in (0, 1, 2, 4, 6))
        t = np.concatenate([e[3]+a for e, a in zip(self.q, at)])
        w = np.zeros((len(v), SLOTS))
        for e, a in zip(self.q, at):
            b = e[5] if e[5] is not None else bone
            if np.ndim(b) == 2:
                w[a:a+len(e[0])] = b
            else:
                w[a:a+len(e[0]), b] = 1
        out = []
        for c in counts or (len(t), max(len(t)//4, 60), max(len(t)//16, 16)):
            q = C.fewer(v, t, n*.15, 1., c) if c < len(t) else t
            if len(q) > c*1.4:
                q = C.fewer(v, t, n*.02, 1., c, options=32)
            out.append(take(v, n, uv, w, ao, q, z))
        return out


def take(v, n, uv, w, ao, t, z):
    m = np.unique(t)
    back = np.zeros(len(v), int)
    back[m] = np.arange(len(m))
    return [v[m], n[m], uv[m], w[m], ao[m], C.order(back[t], len(m)), z[m]]


# ------------------------------------------------------------------------------------------------- shoes


# ------------------------------------------------------------------------------------------------- hats and such
def rays(line, w, cols, tilt=.12):
    a = np.linspace(-np.pi, np.pi, cols)
    crown = np.array([0, 1, -math.tan(tilt)])
    crown /= np.linalg.norm(crown)
    ex = np.array([1., 0, 0])
    ez = np.cross(ex, crown)
    on = np.array([line(x) for x in a])*w
    return crown*np.cos(on)[:, None]+(ex*np.sin(a)[:, None]+ez*np.cos(a)[:, None])*np.sin(on)[:, None]


def shell(K, off, line, rows=8, cols=25, tilt=.12):
    """A cap of the skull: from the crown to line(a), off(a, s) away from it."""
    A = np.linspace(-np.pi, np.pi, cols)
    return np.stack([K.out(rays(line, s, cols, tilt), np.array([off(x, s) for x in A])) for s in np.linspace(0, 1, rows)], 1)


def level(front, back):
    return lambda a: float(np.interp(abs(a), [0, np.pi/2, np.pi], [front, (front+back)/2, back]))


def hats(K):
    o = {}
    # Flat cap.
    s = Solid().grid(shell(K, lambda a, s: .006+math.sin(min(1, s**1.6*1.02)*math.pi)*(.009+.026*max(0, math.cos(a))**2), level(1.24, 1.52)), 'a', out=MID, close=True)
    peak = [[[x*.072, 1.702, .088-.040*x*x], [x*.070, 1.700-.006*x*x, .118-.055*x*x], [x*.066, 1.690-.008*x*x, .136-.062*x*x], [x*.068, 1.692, .088-.04*x*x]] for x in np.linspace(-1, 1, 7)]
    s.grid(peak, 'a', out=(0, 1.62, .09))
    o['flatcap'] = s.done(HEAD, (380, 110, 26))
    # Woolly hat with a turn-up; with a bobble for children.
    low = level(1.10, 1.80)

    def woolly():
        band = np.stack([K.out(rays(low, w, 25), np.full(25, .013)) for w in np.linspace(.78, 1.02, 3)], 1)
        return Solid().grid(shell(K, lambda a, s: .008+.012*(1-s), low), 'a', out=MID, close=True).grid(band, 'b', out=MID, close=True)
    o['woolly'] = woolly().done(HEAD, (400, 120, 28))
    a, b = np.linspace(0, 2*np.pi, 11), np.linspace(0, np.pi, 7)
    ball = np.stack([np.stack([np.cos(a)*math.sin(x)*.034, np.full(11, math.cos(x)*.034), np.sin(a)*math.sin(x)*.034], 1) for x in b], 1)+np.array([0, 1.80, -.015])
    o['bobble'] = woolly().grid(ball, 'b', close=True).done(HEAD, (520, 150, 30))
    # What a constable wears on his beat, and the round one his colleagues of the other sex had.
    round_ = lambda q, a=np.linspace(0, 2*np.pi, 29): np.stack([np.stack([np.cos(a)*x, np.full(29, y)-lean*np.sin(a)*z, np.sin(a)*z-.006], 1) for x, z, y in q], 1)
    lean = .10
    s = Solid().grid(round_([(.099, .119, 1.708), (.119, .146, 1.700), (.121, .149, 1.703), (.102, .123, 1.716), (.101, .121, 1.745), (.099, .117, 1.800), (.090, .106, 1.852), (.068, .080, 1.893), (.036, .042, 1.915), (0, 0, 1.920)]), 'a', out=MID, close=True)
    s.grid(round_([(.103, .124, 1.716), (.1045, .1255, 1.718), (.1040, .1245, 1.738), (.102, .1225, 1.740)]), 'b', out=MID, close=True)
    s.grid(round_([(.014, .014, 1.915), (.013, .013, 1.924), (0, 0, 1.928)]), 'chrome', out=(0, 1.9, 0), close=True)
    star = np.linspace(0, 2*np.pi, 17)
    r = np.where(np.arange(17) % 2, .017, .027)
    s.add(np.concatenate([[[0, 1.792, .1165]], np.stack([np.sin(star)*r, 1.792+np.cos(star)*r, .1125-(np.cos(star)*r)*.10-np.abs(np.sin(star)*r)*.2], 1)]), [(0, 1+i, 2+i) for i in range(16)], 'chrome')
    o['custodian'] = s.done(HEAD, (620, 170, 36))
    s = Solid().grid(round_([(.093, .113, 1.700), (.122, .146, 1.694), (.127, .151, 1.699), (.097, .117, 1.708), (.096, .115, 1.752), (.090, .107, 1.790), (.066, .078, 1.818), (.030, .036, 1.829), (0, 0, 1.831)]), 'a', out=MID, close=True)
    s.grid(round_([(.098, .118, 1.708), (.0995, .1195, 1.710), (.0985, .1180, 1.742), (.0965, .116, 1.744)]), 'b', out=MID, close=True)
    s.add(np.concatenate([[[0, 1.765, .1130]], np.stack([np.sin(star)*r*.7, 1.765+np.cos(star)*r*.7, .1105-(np.cos(star)*r)*.12], 1)]), [(0, 1+i, 2+i) for i in range(16)], 'chrome')
    o['bowler'] = s.done(HEAD, (560, 150, 32))
    # A headscarf tied under the chin.
    line = lambda a: float(np.interp(abs(a), [0, .8, 1.5, 2.2, np.pi], [.92, 1.25, 1.85, 2.05, 2.12]))
    s = Solid().grid(shell(K, lambda a, s: .012-.003*s+.0035*s*math.sin(9*abs(a)+1), line, rows=9, cols=41, tilt=.0), 'a', out=MID, close=True)
    for sx in (1, -1):
        p = np.array([[sx*.078, 1.655, .036], [sx*.070, 1.600, .046], [sx*.046, 1.552, .064], [0, 1.528, .076]])
        s.grid(np.stack([p+[sx*.006, .0, .016], p+[sx*.012, -.004, -.004], p+[sx*.004, -.010, -.030]], 0), 'a', out=(0, 1.62, 0))
    s.tube([[0, 1.530, .078], [.010, 1.505, .088], [.022, 1.470, .090]], [.010, .013, .004], 'a')
    s.tube([[0, 1.530, .078], [-.010, 1.508, .090], [-.018, 1.478, .094]], [.010, .012, .004], 'a')
    o['headscarf'] = s.done(HEAD, (560, 150, 32))
    # Spectacles.
    for name, w, h in (('glasses', .023, .017), ('bigglasses', .028, .024), ('shades', .026, .018)):
        s = Solid()
        for sx in (1, -1):
            b = np.linspace(0, 2*np.pi, 13)
            c = np.array([sx*.0335, 1.645, .0885])
            x = np.stack([c[0]+np.cos(b)*w, c[1]+np.sin(b)*h, c[2]-.18*(np.abs(c[0]+np.cos(b)*w)-.02)], 1)
            s.tube(x, .0016, 'a', sides=3, ends=False)
            if name == 'shades':
                s.add(np.concatenate([[x[:-1].mean(0)], x[:-1]]), [(0, 1+i, 1+(i+1) % 12) for i in range(12)], 'glass')
            s.tube([[sx*(.0335+w), 1.650, .077], [sx*.078, 1.652, .040], [sx*.081, 1.650, -.018]], .0018, 'a', sides=3)
        s.tube([[-.012, 1.650, .096], [0, 1.653, .100], [.012, 1.650, .096]], .0018, 'a', sides=3)
        o[name] = s.done(HEAD, (180, 60, 20))
    return o


# ------------------------------------------------------------------------------------------------- things to carry
def bag(w, h, d, handles, seed, bone, soft=.012, slump=.25, square=False):
    r = np.random.default_rng(seed)
    a = np.linspace(0, 2*np.pi, 21)
    p = 5. if square else 2.8
    ca, sa = np.cos(a), np.sin(a)
    e = (np.abs(ca)**p+np.abs(sa)**p)**(-1/p)
    rows = []
    for s in np.linspace(0, 1, 9):
        wob = np.zeros(21) if square else r.normal(0, soft, 21)*math.sin(min(1, s*1.3+.1)*math.pi)
        wob[-1] = wob[0]
        deep = d/2*(.45+.75*math.sin(min(1, s*.8+.15)*math.pi/1.6))
        rows.append(np.stack([ca*e*(deep+wob), np.full(21, -.16-h*s)+wob*.5, sa*e*(w/2*(1-.30*slump*(1-s))+wob)], 1))
    rows.append(np.stack([ca*0, np.full(21, -.16-h*.995), sa*0], 1))
    out = .045 if bone == HANGL else -.045                  # it swings outside the coat
    o = Solid().grid(np.stack(rows, 1)+[out, 0, 0], 'a', bone, close=True)
    y = np.linspace(-1, 1, 7)
    for x in (d*.18, -d*.18):
        o.tube(np.stack([x*np.abs(y)**.5+out*np.abs(y)**1.5, -.17+.17*(1-np.abs(y)**2.2), y*w*.27], 1), handles, 'a', bone, sides=3)
    return o


def carried():
    """Origin: the grip in the hand; they hang down -y, front along +z."""
    o = {}
    r = np.random.default_rng(4)
    o['carrier'] = bag(.34, .36, .15, .004, 1, HANGR).done(HANGR, (420, 110, 24))
    o['carrier_l'] = bag(.30, .32, .17, .004, 7, HANGL).done(HANGL, (420, 110, 24))
    o['tote'] = bag(.36, .32, .16, .009, 3, HANGR, square=True).done(HANGR, (420, 110, 24))
    s = Solid().pillow((-.055, -.42, -.21), (.055, -.09, .21), 'a', HANGR).tube([[0, -.09, -.06], [0, -.012, -.055], [0, -.010, .055], [0, -.09, .06]], .010, 'black', HANGR, 5)
    s.box((-.058, -.13, -.14), (.058, -.10, -.11), 'chrome', HANGR).box((-.058, -.13, .11), (.058, -.10, .14), 'chrome', HANGR)
    o['briefcase'] = s.done(HANGR, (420, 120, 24))
    # On the shoulder: measured on the neutral figure's chest.
    s = Solid().pillow((.175, .93, -.12), (.245, 1.10, .13), 'a', CHEST, taper=.85, square=4.).pillow((.171, 1.02, -.123), (.251, 1.106, .133), 'a', CHEST, taper=.88, square=4.)
    s.strap([[.21, 1.10, .11], [.16, 1.28, .115], [.095, 1.425, .055], [.075, 1.475, -.02], [.10, 1.44, -.10], [.17, 1.28, -.135], [.21, 1.10, -.10]], .016, 'b', CHEST)
    o['handbag'] = s.done(CHEST, (760, 180, 30))
    s = Solid().pillow((-.255, .80, -.16), (-.175, 1.06, .16), 'a', CHEST, square=5.).pillow((-.262, .89, -.164), (-.169, 1.066, .164), 'a', CHEST, square=5.)
    s.strap([[-.21, 1.05, .14], [-.10, 1.20, .150], [.03, 1.36, .115], [.085, 1.465, .02], [.075, 1.475, -.05], [.0, 1.38, -.155], [-.12, 1.20, -.165], [-.21, 1.05, -.14]], .036, 'b', CHEST)
    o['satchel'] = s.done(CHEST, (760, 180, 30))
    a, rows = np.linspace(0, 2*np.pi, 17), []
    for y, w, d in ((1.02, .0, .0), (1.02, .135, .065), (1.10, .150, .085), (1.28, .150, .080), (1.40, .125, .060), (1.445, .07, .03), (1.45, .0, .0)):
        e = (np.abs(np.cos(a))**3.5+np.abs(np.sin(a))**3.5)**(-1/3.5)
        rows.append(np.stack([np.cos(a)*e*w, np.full(17, y), -.225+np.sin(a)*e*d], 1))
    s = Solid().grid(np.stack(rows, 1), 'a', CHEST, close=True).pillow((-.105, 1.05, -.345), (.105, 1.23, -.27), 'b', CHEST, taper=.92, square=4.)
    for x in (1, -1):
        s.strap([[x*.085, 1.40, -.17], [x*.092, 1.47, -.09], [x*.097, 1.465, .0], [x*.105, 1.38, .085], [x*.125, 1.24, .100], [x*.160, 1.13, .02], [x*.165, 1.08, -.07], [x*.12, 1.07, -.16]], .042, 'b', CHEST)
    o['rucksack'] = s.done(CHEST, (900, 220, 36))
    o['umbrella'] = umbrella()
    o['receiver'] = Solid().tube([[0, -.075, -.012], [0, -.06, -.002], [0, 0, .010], [0, .06, -.002], [0, .075, -.012]], [.026, .022, .013, .022, .026], 'black', HANGR, 7).done(HANGR, (90, 50, 12))
    s = Solid().grid([[[math.cos(b)*x, y, math.sin(b)*x] for x, y in ((.012, -.13), (.050, .02), (.056, .05), (.050, .045))] for b in np.linspace(0, 2*np.pi, 9)], 'paper', HANGL, close=True)
    for i in range(16):
        c = np.array([r.uniform(-.036, .036), .045+r.uniform(0, .02), r.uniform(-.036, .036)])
        d = np.array([r.uniform(-1, 1), r.uniform(.1, .9), r.uniform(-1, 1)])
        d *= .035/np.linalg.norm(d)
        s.tube([c-d, c+d], .006, 'cream', HANGL, 4, ends=False)
    o['chips'] = s.done(HANGL, (240, 70, 16))
    o['cigarette'] = Solid().tube([[0, .01, .03], [0, .025, .085]], .004, 'paper', HANGR, 4).tube([[0, .024, .080], [0, .026, .088]], .0045, 'red', HANGR, 4).done(HANGR, (40, 20, 6))
    s = Solid().tube([[0, .66, -.38], [0, 0, 0], [0, -.16, .10]], .015, 'brown', HANGR, 6).tube([[-.05, .67, -.385], [.05, .67, -.385]], .014, 'brown', HANGR, 5)
    s.grid([[[x*.11, -.16-y*.20*(1-.12*x*x), .10+y*.12-.02*x*x] for y in (0, .5, 1.)] for x in (-1, -.5, 0, .5, 1)], 'chrome', HANGR)
    o['shovel'] = s.done(HANGR, (140, 60, 16))
    # Held: up is up while the hand rests; the grip is the origin.
    a = np.linspace(0, 2*np.pi, 21)
    turned = lambda *q: np.stack([np.stack([np.cos(a)*r, np.full(21, float(y)), np.sin(a)*r], 1) for r, y in q], 1)
    s = Solid().grid(turned((0, -.074), (.033, -.074), (.034, -.066)), 'c', HOLDR, close=True).grid(turned((.034, -.066), (.037, -.01), (.0425, .035), (.0425, .052)), 'a', HOLDR, close=True)
    s.grid(turned((.0425, .052), (.0425, .066), (.041, .070), (.030, .068), (0, .067)), 'b', HOLDR, close=True).grid(turned((.0430, .052), (.0438, .078), (.0425, .079), (.0415, .070)), 'c', HOLDR, close=True)
    o['pint'] = s.done(HOLDR, (420, 120, 28))
    s = Solid().grid(turned((0, -.050), (.034, -.050), (.038, -.044), (.040, .045), (.0385, .047), (.037, .034)), 'cream', HOLDR, close=True).grid(turned((.0375, .034), (0, .034)), 'brown', HOLDR, close=True)
    s.tube([[.038, .030, 0], [.060, .026, 0], [.066, .0, 0], [.058, -.026, 0], [.038, -.030, 0]], .0055, 'cream', HOLDR, 5, ends=False)
    o['mug'] = s.done(HOLDR, (420, 120, 28))
    s = Solid().box((-.215, .004, -.03), (.005, .009, .275), 'cream', HOLDL).box((-.212, .009, -.025), (.002, .012, .270), 'paper', HOLDL)
    s.box((-.13, .011, .255), (-.08, .017, .279), 'chrome', HOLDL)
    for e in s.q:
        e[2] = np.zeros_like(e[2])                          # nothing printed on it
    o['papers'] = s.done(HOLDL, (60, 40, 14))
    s = Solid().pillow((-.02, -.037, -.032), (.115, .042, .006), 'black', HOLDR, square=5.)
    b = np.linspace(0, 2*np.pi, 15)
    s.grid(np.stack([np.stack([.050+np.cos(b)*r, .002+np.sin(b)*r, np.full(15, z)], 1) for r, z in ((.026, .004), (.025, .030), (.021, .031), (.0, .024))], 1), 'black', HOLDR, close=True)
    s.box((.030, .040, -.024), (.070, .052, -.002), 'grey', HOLDR)
    o['camera'] = s.done(HOLDR, (300, 90, 20))
    o['pram'] = pram()
    o['lead'] = lead()
    return o


def umbrella():
    R, n = .52, 8
    s = Solid().tube([[0, -.10, .02], [0, -.13, .0], [0, -.10, -.02], [0, 0, 0]], .012, 'brown', HANGR, 5).tube([[0, 0, 0], [0, .80, 0]], .006, 'chrome', HANGR, 5)
    rows, b = [], np.linspace(0, 2*np.pi, n*4+1)
    for q in np.linspace(0, 1, 6):
        dip = 1-.055*np.abs(np.sin(b*n/2))**.6*q                # the cloth is taut between the ribs
        w = R*math.sin(q*1.12)/math.sin(1.12)*dip
        rows.append(np.stack([np.cos(b)*w, .80+.21*(math.cos(q*1.12)-1)/(1-math.cos(1.12))+.012*q*np.abs(np.sin(b*n/2)), np.sin(b)*w], 1))
    s.grid(np.stack(rows, 1), 'a', HANGR, close=True, out=(0, .2, 0)).tube([[0, .80, 0], [0, .85, 0]], [.005, .002], 'chrome', HANGR, 4)
    for i in range(n):
        d = np.array([math.cos(math.tau*i/n), 0, math.sin(math.tau*i/n)])
        s.tube([[0, .61, 0], d*R*.52+[0, .735, 0]], .0022, 'chrome', HANGR, 3, ends=False)
    return s.done(HANGR, (640, 180, 40))


def pram():
    """Stands on the ground in front; the handle ends at (0, .98, .42)."""
    s = Solid()
    a = np.linspace(0, np.pi, 9)
    # The tub: a boat of cloth, and a hood of ribs over its near end.
    tub = [np.stack([np.cos(a)*w, .80-np.sin(a)*(.80-y), np.full(9, z)], 1) for z, w, y in ((.52, .02, .62), (.54, .17, .60), (.70, .20, .52), (.95, .20, .52), (1.12, .16, .60), (1.15, .02, .63))]
    s.grid(tub, 'a', ROOT, out=(0, .80, .84))
    s.grid([np.stack([np.cos(a)*(.195-.01*q), np.full(9, .788), np.full(9, .56+.56*q)], 1) for q in (0, .5, 1.)], 'cream', ROOT, out=(0, .2, .84))
    s.grid([np.stack([np.cos(a)*.205, .80+np.sin(a)*.27*math.sin(t), .74-np.sin(a)**.8*.25*math.cos(t)], 1) for t in np.linspace(.08, 1.62, 7)], 'b', ROOT, out=(0, .78, .76))
    for x in (1, -1):
        s.tube([[x*.21, .98, .42], [x*.21, .90, .47], [x*.20, .62, .62], [x*.19, .30, .98]], .010, 'chrome', ROOT, 5)
        s.tube([[x*.19, .60, .98], [x*.19, .28, .60]], .009, 'chrome', ROOT, 5)
        for z in (.60, 1.0):
            b = np.linspace(0, 2*np.pi, 15)
            c = np.array([x*.215, .135, z])
            s.tube(np.stack([np.full(15, c[0]), c[1]+np.cos(b)*.125, c[2]+np.sin(b)*.125], 1), .012, 'black', ROOT, 4, ends=False)
            for q in range(6):
                s.tube([c, c+np.array([0, math.cos(q*math.pi/3), math.sin(q*math.pi/3)])*.12], .003, 'chrome', ROOT, 3, ends=False)
    s.tube([[-.21, .98, .42], [.21, .98, .42]], .014, 'black', ROOT, 6)
    for z in (.60, 1.0):
        s.tube([[-.21, .135, z], [.21, .135, z]], .008, 'chrome', ROOT, 4)
    return s.box((-.16, .24, .62), (.16, .34, .98), 'c', ROOT).done(ROOT, (1200, 320, 60))


COLLAR = np.array([-.42, .44, .92])                         # where the dog's neck is, seen from its keeper's feet


def lead():
    p = np.linspace(0, 1, 9)
    s = Solid().tube(np.stack([0*p, -.10*np.sin(p*np.pi), 0*p], 1)+COLLAR*p[:, None], .0045, 'a', HANGR, 3, ends=False)
    e = s.q[0]
    q = np.tile(p, 4)
    w = np.zeros((len(q), SLOTS))
    w[:, HANGR], w[:, ROOT] = 1-q, q
    e[5] = w
    # Its hand end is measured from the grip, its far end from the feet: corners are where both give the same.
    e[0] = e[0]
    return s.done(HANGR, (48, 24, 8))
