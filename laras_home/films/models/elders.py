"""The people of `ancient.film`: a commander, an archer, three monks. Heads, hands and feet are avatars of Microsoft Rocketbox (MIT), the clothes are ours: robes, coats of lamellar, helmets, laid round
the body as it stands when it is bound, with the weights of the skin beneath. Metres; the pack's axes: x to his left, y up, z ahead; 30 joints (laras_home/city/rocketbox.py, BONES).

    f = elders.make('monk1', WORK) -> dict(parts=[(V, F, UV, tint, material, W30)], pictures={name: ...}, j=joints, r=rest turns)"""
import math
import os
import sys

import numpy as np

os.environ.setdefault('TRR_ROCKETBOX', 'build/rocketbox')      # the pack unpacked

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, '..'), os.path.join(HERE, '..', '..', 'city')]
import pictures as pic                                      # noqa: E402
from shapes import Bag, lin                                 # noqa: E402

B = {n: i for i, n in enumerate(['Pelvis', 'Spine', 'Spine1', 'Spine2', 'Neck', 'Head', 'L Clavicle', 'L UpperArm', 'L Forearm', 'L Hand', 'L Finger2', 'L Finger21', 'L Finger0', 'L Finger01',
                                 'R Clavicle', 'R UpperArm', 'R Forearm', 'R Hand', 'R Finger2', 'R Finger21', 'R Finger0', 'R Finger01', 'L Thigh', 'L Calf', 'L Foot', 'L Toe0', 'R Thigh', 'R Calf', 'R Foot', 'R Toe0'])}
# whose head, whose older skin over it (how much), shaven, what he wears
CAST = dict(general=('Police_Male_05', 'Business_Male_07', .55, False, 'lamellar'), elder=('Police_Male_05', 'Business_Male_07', 1., False, 'gown'), archer=('Male_Adult_10', None, 0, False, 'jack'),
            monk1=('Male_Adult_09', None, 0, True, 'robe'), monk2=('Business_Male_02', 'Business_Male_07', .75, True, 'robe'), monk3=('Business_Male_03', None, 0, True, 'robe'))
BODY = 'Male_Adult_10'                                      # hands and bare feet are his too, if he has any


class Cut:
    """the body as rings: radius by height and angle, out of the avatar's corners that hang on trunk and legs"""
    def __init__(self, a):
        w = a['w']; trunk = w[:, [B[n] for n in ('Pelvis', 'Spine', 'Spine1', 'Spine2', 'Neck', 'L Thigh', 'R Thigh', 'L Calf', 'R Calf', 'L Clavicle', 'R Clavicle')]].sum(1) > .55; self.v = a['v'][trunk & (a['part'] == 0)]; self.w = w[trunk & (a['part'] == 0)]
        self.axis = lambda y: np.array([0., np.interp(y, (0, .9, 1.4), (a['j'][B['Pelvis'], 2]-.01, a['j'][B['Pelvis'], 2], a['j'][B['Spine2'], 2]))])
    def ring(self, y, ang, band=.035, least=.06):
        c = self.axis(y); q = self.v[np.abs(self.v[:, 1]-y) < band]; d = q[:, [0, 2]]-c; t = np.arctan2(d[:, 0], d[:, 1]); r = np.hypot(*d.T); out = np.full(len(ang), least)
        for i, b in enumerate(ang):
            m = np.abs((t-b+math.pi) % (2*math.pi)-math.pi) < .16
            if m.any(): out[i] = max(least, np.percentile(r[m], 95))
        return out


def ease(x): x = np.clip(x, 0, 1); return x*x*(3-2*x)


def near_weights(P, v, w, k=6):
    from scipy.spatial import cKDTree
    d, i = cKDTree(v).query(P, k=k); g = 1/np.maximum(d, .004)**2; g /= g.sum(1, keepdims=True); return (w[i]*g[..., None]).sum(1)


def skirt_weights(P, j, top, y_hip):
    """cloth that hangs from the belt: with the pelvis above, further down shared between the legs by the side it hangs on, and it goes with the calves less than a trouser leg would"""
    W = np.zeros((len(P), 30)); t = ease((y_hip-P[:, 1])/.42)*.80; side = ease(P[:, 0]/.13*.5+.5); knee = ease((j[B['L Calf'], 1]+.06-P[:, 1])/.30)*.55
    W[:, B['Pelvis']] = 1-t
    for s, k in (('L', side), ('R', 1-side)): W[:, B[s+' Thigh']] += t*k*(1-knee); W[:, B[s+' Calf']] += t*k*knee
    return W


def folds(a, y, seed, n=11):
    r = np.random.default_rng(seed); o = 0.
    for k in range(4): o = o+np.sin(a*(n+k*3)+r.random()*6.28+y*r.uniform(-3, 3))*r.uniform(.4, 1.)/(1+k*.4)
    return o/2.


class Figure:
    """the clothes of one of them; every piece goes into parts with its weights"""
    def __init__(self, a, seed):
        j = a['j']; self.a, self.j, self.seed, self.c, self.parts = a, j, seed, Cut(a), []; self.n = 72; self.ang = np.linspace(0, 2*math.pi, self.n, endpoint=False)
        self.hip, self.waist, self.neck = j[B['L Thigh'], 1], j[B['Spine1'], 1]-.02, j[B['Neck'], 1]+.005; self.body = a['part'] == 0

    def add(self, G, W, m, tint, metres=.36, close=True, fn=None):
        bag = Bag(); bag.grid(m, G, close=close, metres=metres); V, F, U, C = bag.out()[m]; h, w = np.asarray(G).shape[:2]; W = W.reshape(h, w, 30); W = np.concatenate([W, W[:, :1]], 1) if close else W
        self.parts.append((V, F, U, np.broadcast_to(np.asarray(tint, float), (len(V), 3)).copy(), m, W.reshape(-1, 30)))

    def rigid(self, bag, bone):
        for m, (V, F, U, C) in bag.out().items(): W = np.zeros((len(V), 30)); W[:, B[bone]] = 1; self.parts.append((V, F, U, C, m, W))

    def weights(self, P):
        """as the skin beneath above the hips, as hanging cloth below"""
        W = near_weights(P, self.c.v, self.c.w); m = ease((self.hip+.05-P[:, 1])/.10)[:, None]; return W*(1-m)+skirt_weights(P, self.j, self.waist, self.hip+.05)*m

    def shell(self, m, tint, top, hem, off=.016, flare=.085, fold=1., rows=56, metres=.36, seed=0, collar=True):
        """trunk and skirt in one, rings from `top` to `hem`; -> its rings"""
        from scipy.ndimage import gaussian_filter
        ang, n, ys = self.ang, self.n, np.concatenate([np.linspace(top, self.waist, rows*2//5), np.linspace(self.waist-.02, hem, rows*3//5)]); out = []; base = self.c.ring(self.hip, ang).clip(.15)*1.02
        raw = np.array([self.c.ring(max(y, .5), ang) for y in ys]); soft = gaussian_filter(raw, (1.6, 3.2), mode=('nearest', 'wrap')); girth = np.maximum(soft, gaussian_filter(np.maximum(raw, soft), (1.2, 2.4), mode=('nearest', 'wrap')))
        for i, y in enumerate(ys):
            r = girth[i]; t = np.clip((self.waist-y)/(self.waist-hem), 0, 1); f = folds(ang, y, self.seed+seed)
            if y > self.waist: r = r+off+.004+.006*fold*folds(ang, y*.8, self.seed+seed, 3)*ease((y-self.waist)/.12)
            else: drop = (self.waist-y)/.86; r = np.maximum(r*(1-ease(drop*1.5)), base*ease(drop*3)+r*(1-ease(drop*3)))+off+flare*drop+(.006+.030*drop)*fold*f
            if collar and y > self.neck-.09: k = ease((y-(self.neck-.09))/.10); r = r*(1-k)+(.066+off-.016+.012*np.abs(np.sin(ang)))*k
            o = self.c.axis(max(y, .5)); out.append(np.stack([o[0]+r*np.sin(ang), np.full(n, y), o[1]+r*np.cos(ang)], 1))
        G = np.array(out); self.add(G, self.weights(G.reshape(-1, 3)), m, tint, metres); return ys, G

    def belt(self, ys, G, m, tint, high=.032, out=.017):
        k = int(np.argmin(np.abs(ys-self.waist))); o = self.c.axis(self.waist); d = G[k][:, [0, 2]]-o; L = np.linalg.norm(d, axis=1, keepdims=True); d = d/L
        e = np.array([np.stack([o[0]+d[:, 0]*(L[:, 0]+w_), np.full(self.n, self.waist+h), o[1]+d[:, 1]*(L[:, 0]+w_)], 1) for h, w_ in ((-high, .004), (-high*.75, out-.003), (0, out), (high*.75, out-.003), (high, .004))]); self.add(e, near_weights(e.reshape(-1, 3), self.c.v, self.c.w), m, tint, .5)

    def sleeve(self, s, m, tint, wide=(.088, .078, .088, .135), hang=.75, end=1.02, metres=.36):
        up, el, wr = [self.j[B[s+k]] for k in (' UpperArm', ' Forearm', ' Hand')]; x = (wr-up)/np.linalg.norm(wr-up); rows, ww = [], []; b = np.linspace(0, 2*math.pi, 28, endpoint=False); u = np.cross(x, (0, 0, 1.)); u /= np.linalg.norm(u); v = np.cross(u, x); down = u if u[1] < 0 else -u
        for t in np.linspace(-.30, end, 24):
            p = up+(el-up)*(t/.5) if t < .5 else el+(wr-el)*((t-.5)/.5); w = np.interp(t, (-.30, -.12, .12, .5, 1.02), (wide[0]*.55, wide[0]*.92, *wide[1:])); ring = p+w*(np.cos(b)[:, None]*v*.74+np.sin(b)[:, None]*u)+down*max(w-.055, 0)*hang+(folds(b, t*3, self.seed+3, 4)*.006*(1+t))[:, None]*u; rows.append(ring); k = ease((t-.40)/.2); q = np.zeros((28, 30)); q[:, B[s+' UpperArm']] = 1-k; q[:, B[s+' Forearm']] = k
            if t < .10: z = near_weights(ring, self.a['v'][self.body], self.a['w'][self.body]); g = ease((.10-t)/.26); q = q*(1-g)+z*g
            ww.append(q)
        G = np.array(rows); self.add(G, np.array(ww), m, tint, metres); q = np.zeros((7*28, 30)); q[:, B[s+' Forearm']] = 1; self.add(np.array([p.mean(0)+(p-p.mean(0))*(.84-.02*k) for k, p in enumerate(G[-7:][::-1])][::-1]), q, m, np.asarray(tint)*.45, metres); return G

    def shoe(self, s, m, tint, sock=None):
        """a plain cloth shoe, or a boot; what the pack has are shoes of today"""
        from sculpt import Clay
        an, to = self.j[B[s+' Foot']], self.j[B[s+' Toe0']]; f = to-an; f[1] = 0; f /= np.linalg.norm(f); c = Clay(); heel = np.array([an[0], .036, an[2]])-f*.045; tip = np.array([to[0], .030, to[2]])+f*.055; mid = (heel+tip)/2
        c.cone(heel, mid+(0, .012, 0), .040, .043, .03); c.cone(mid+(0, .010, 0), tip, .044, .030, .03); c.cone(heel+f*.02, an+(0, .02, 0), .042, .043, .04); V, F = c.mesh(.009); V[:, 1] = np.maximum(V[:, 1], .001); W = np.zeros((len(V), 30)); t = ease(((V-to)@f+.02)/.05); W[:, B[s+' Toe0']] = t; W[:, B[s+' Foot']] = 1-t
        self.parts.append((V, F[:, ::-1], V[:, [0, 2]]*3, np.tile(np.asarray(tint, float), (len(V), 1)), m, W)); kn = self.j[B[s+' Calf']]; b = np.linspace(0, 2*math.pi, 20, endpoint=False); G = []; ww = []
        for t in np.linspace(0, 1, 9): p = an+(kn-an)*t*.72+(0, .02, -.012*math.sin(t*3)); w = np.interp(t, (0, .25, 1), (.042, .044, .066)); G.append(np.stack([p[0]+w*np.sin(b), np.full(20, p[1]), p[2]+w*np.cos(b)], 1)); q = np.zeros((20, 30)); q[:, B[s+' Calf']] = ease(t*5); q[:, B[s+' Foot']] = 1-ease(t*5); ww.append(q)
        self.add(np.array(G), np.array(ww), sock[0] if sock else m, sock[1] if sock else tint, .5)


def robe(f, under, over):
    """a monk's: an under-robe to the ankles, wide sleeves, a belt, and the ochre cloth over the left shoulder and under the right arm"""
    ys, G = f.shell('robe_under', under, f.neck+.015, .10, off=.010, flare=.040, fold=1.8); f.belt(ys, G, 'robe_over', np.asarray(over)*.7)
    for s in ('L', 'R'): f.sleeve(s, 'robe_under', under, (.086, .072, .078, .092), 1.5); f.shoe(s, 'robe_under', (.12, .11, .10), ('robe_under', (.50, .47, .40)))
    from scipy.interpolate import RegularGridInterpolator as RGI
    R = np.linalg.norm(G[:, :, [0, 2]]-np.array([f.c.axis(max(y, .5)) for y in ys])[:, None], axis=2); g = RGI((ys[::-1], np.r_[f.ang, 2*math.pi]), np.concatenate([R, R[:, :1]], 1)[::-1], bounds_error=False, fill_value=None); m = 60; b = np.linspace(0, 2*math.pi, m, endpoint=False); Q = []
    ya = (f.neck-.055)*.5*(1+np.sin(b))+(f.waist+.17)*.5*(1-np.sin(b)); yb = f.j[B['L Calf'], 1]+.10-.05*np.cos(b)
    for t in np.linspace(0, 1, 26): y = ya*(1-t)+yb*t; r = g(np.stack([np.clip(y, ys.min(), ys.max()), b], 1))+.013+.004*t+.021*folds(b+t*1.2, y, f.seed+9, 5)*(.12+t); o = np.array([f.c.axis(max(v, .5)) for v in y]); Q.append(np.stack([o[:, 0]+r*np.sin(b), y, o[:, 1]+r*np.cos(b)], 1))
    Q = np.array(Q); f.add(Q, f.weights(Q.reshape(-1, 3)), 'robe_over', over)


def armour(f, red, plates, helmet=True, hem=.52, cloak=None):
    """a coat of cloth to the calf, over it a coat of lamellar to the knee, plates on the shoulders, wrist guards, boots, helmet with a neck guard and a plume"""
    ys, G = f.shell('robe_under', red, f.neck+.03, .30, off=.012, flare=.10); ys, G = f.shell('lamellar', plates, f.neck-.045, hem, off=.030, flare=.085, fold=.35, metres=.36, seed=5, collar=False); f.belt(ys, G, 'strap', (.10, .045, .03), .036, .018)
    for s in ('L', 'R'):
        q = 1 if s == 'L' else -1; f.sleeve(s, 'robe_under', red, (.080, .070, .066, .050), .25, .98); f.shoe(s, 'strap', (.035, .025, .02)); up, el, wr = [f.j[B[s+k]] for k in (' UpperArm', ' Forearm', ' Hand')]; x = (wr-up)/np.linalg.norm(wr-up); u = np.cross(x, (0, 0, 1.)); u /= np.linalg.norm(u); u = -u if u[1] < 0 else u; v = np.array([0, 0, 1.]); a = np.linspace(-1.75, 1.75, 17)
        P = np.array([[up+x*(-.055+.215*t)+(u*math.cos(b)+v*math.sin(b))*(.086+.020*t+.012*(t > .93))+(0, .018*(1-t), 0) for b in a] for t in np.linspace(0, 1, 10)]); W = np.zeros((170, 30)); g = np.repeat(ease(np.linspace(0, 1, 10)*2.2), 17); W[:, B[s+' UpperArm']] = .35+.65*g; W[:, B[s+' Clavicle']] = .65*(1-g); f.add(P, W, 'lamellar', plates, .36, close=False)
        b = np.linspace(0, 2*math.pi, 20, endpoint=False); P = np.array([el+(wr-el)*t+.0+(np.cos(b)[:, None]*u+np.sin(b)[:, None]*v)*w for t, w in ((.34, .050), (.36, .055), (.90, .043), (.93, .038))]); W = np.zeros((80, 30)); W[:, B[s+' Forearm']] = 1; f.add(P, W, 'strap', (.09, .04, .028), .4)
    H = Bag(); c = (f.a['face']['LEye']+f.a['face']['REye'])/2+np.array([0, .040, -.080]) if 'LEye' in f.a['face'] else f.j[B['Head']]+(0, .10, 0)
    if helmet:
        H.lathe('helmet', [(.112, -.012), (.114, .010), (.110, .030), (.104, .062), (.086, .100), (.055, .126), (.026, .138), (.020, .150), (.016, .185), (.022, .192), (.010, .205), (0, .245)], 32, at=c, metres=.5)
        for k in range(8): e = k*math.pi/4; H.tube('gold', [c+(r*math.sin(e), h, r*math.cos(e)) for r, h in ((.115, .010), (.111, .032), (.105, .063), (.087, .102), (.056, .128))], .0032, 5)
        H.tube('gold', [c+(.115*math.sin(e), -.004, .115*math.cos(e)) for e in np.linspace(0, 2*math.pi, 40, endpoint=False)], .0055, 6, close=True); H.grid('helmet', np.array([[c+((.112+.045*t)*math.sin(e), -.004-.012*t, (.112+.045*t)*math.cos(e)) for e in np.linspace(-.95, .95, 13)] for t in (0, .6, 1.)]), metres=.5)
        e = np.linspace(.98, 2*math.pi-.98, 26); H.grid('lamellar', np.array([[c+((.110+.050*t+.008*math.sin(3*q))*math.sin(q), -.008-.155*t, (.108+.050*t)*math.cos(q)-.004) for q in e] for t in np.linspace(0, 1, 7)]), tint=plates, metres=.36); H.tube('plume', [c+(0, .235, 0), c+(0, .275, -.012), c+(0, .285, -.055), c+(0, .245, -.105), c+(0, .175, -.130)], (.006, .024, .030, .024, .004), 9)
    else: H.lathe('strap', [(.090, .020), (.094, .036), (.082, .078), (.050, .108), (.0, .118)], 26, at=c, tint=(.05, .035, .03), metres=.4); H.tube('robe_under', [c+(.095*math.sin(e), .028, .095*math.cos(e)) for e in np.linspace(0, 2*math.pi, 32, endpoint=False)], .012, 7, close=True, tint=red); H.lathe('strap', [(.0, .10), (.028, .112), (.034, .135), (.022, .158), (0, .165)], 14, at=c, tint=(.02, .016, .014))
    f.rigid(H, 'Head')
    if cloak:
        n = 15; u = np.linspace(-1, 1, n); rows = []
        for t in np.linspace(0, 1, 22): y = f.neck-.03-t*(f.neck-.30); w = .19+.20*t; z = -.115-.10*math.sin(min(t*2.4, 1.5))-.06*t; rows.append(np.stack([u*w, np.full(n, y)-.03*u*u*(1-t), z+.10*u*u*(1-t*.6)+(.012+.03*t)*np.sin(u*7+t*3)], 1))
        P = np.array(rows); W = np.zeros((22*n, 30)); t = np.repeat(np.linspace(0, 1, 22), n); W[:, B['Spine2']] = 1-ease(t*1.4); W[:, B['Pelvis']] = ease(t*1.4); f.add(P, W, 'robe_under', cloak, .42, close=False)


def make(name, work):
    import rocketbox as X
    head, old, much, shaven, dress = CAST[name]; h, a = X.avatar(head, work), X.avatar(head, work); parts, pics = [], {}
    col = np.asarray(X.picture(head, 'head_color'), float)[..., :3]; v, n, uv, t = h['v'].copy(), h['n'], h['uv'], h['t']; on = h['part'][t[:, 0]] == 1
    if shaven:                                              # a plait or a tail is no part of a shaven head
        m_ = v[t].mean(1); hd = h['j'][B['Head']]; on &= ~((m_[:, 2] < hd[2]-.105) & (m_[:, 1] < hd[1]+.045))
    on = biggest(t, on, v)                                  # nor a cap of today of anybody's
    if shaven: col, v = shave(X, h, col, v, work)
    if old: col = aged(X, col, old, much, h, work)
    if dress == 'gown': on &= v[t][..., 1].min(1) > h['j'][B['Neck'], 1]+.030       # the opening of today's shirt ends in a point; the collar covers where this is cut
    if dress == 'gown': import withered; col, v = withered.old(h, col, v, lambda n_, p_, s_: (lambda g: np.kron(g, np.ones((max(1, n_//1024),)*2))[:n_, :n_] if n_ >= 1024 else g[::1024//n_, ::1024//n_])(pic.field(1024, p_, s_, low=6)))
    from PIL import Image
    n = col.shape[0]; sheet = Image.fromarray(pic.u8(col*255)); parts.append(None)
    def cut_out(mask, u, mat): F = t[mask]; k, F2 = np.unique(F, return_inverse=True); return v[k], F2.reshape(-1, 3), u[k], np.ones((len(k), 3)), mat, h['w'][k]
    parts[0] = cut_out(on, uv, f'{name}_head')
    # hands: cut out of the body's picture and laid into the head's empty corner, so that one picture does for the skin
    w = h['w']; skin = Image.fromarray(pic.u8(np.asarray(X.picture(head, 'body_color'), float)[..., :3]*255)); m = skin.size[0]
    for i, s in enumerate(('L ', 'R ')):
        hand = w[:, [B[s+q] for q in ('Hand', 'Finger2', 'Finger21', 'Finger0', 'Finger01')]].sum(1); fore = w[:, B[s+'Forearm']]; keep = (h['part'][t[:, 0]] == 0) & ((hand[t].min(1) > .30) if dress in ('robe', 'gown') else (hand[t].min(1) > .02) | (fore[t].min(1) > .45));      # under wide sleeves the hand alone: what the pack has above it is the cuff of a suit
        u = uv[np.unique(t[keep])]
        (x0, y0), (x1, y1) = np.maximum(u.min(0)-.004, 0), np.minimum(u.max(0)+.004, 1); X0, Y0, wide, high = .36+.32*i, .765, .30, .225; q = skin.crop((int(x0*m), int(y0*m), int(math.ceil(x1*m)), int(math.ceil(y1*m)))).resize((int(wide*n), int(high*n)), 3); sheet.paste(q, (int(X0*n), int(Y0*n)))
        parts.append(cut_out(keep, np.stack([X0+(uv[:, 0]-x0)/(x1-x0)*wide, Y0+(uv[:, 1]-y0)/(y1-y0)*high], 1), f'{name}_head'))
    pics[f'{name}_head'] = dict(colour=np.asarray(sheet), rough=.30 if dress == 'gown' else .55)
    f = Figure(h, 7*sorted(CAST).index(name)+3)
    if dress == 'robe': robe(f, *{'monk1': ((.40, .345, .245), (.42, .19, .055)), 'monk2': ((.30, .275, .22), (.34, .155, .05)), 'monk3': ((.44, .385, .28), (.46, .23, .075))}[name])
    elif dress == 'gown':                                   # what is left of him: the same man, old, in the white cloth one wears under armour
        f.shell('robe_under', (.36, .34, .30), f.neck+.050, f.neck-.030, off=.020, fold=.4, rows=12); ys, G = f.shell('robe_under', (.52, .49, .43), f.neck+.02, .22, flare=.07); f.belt(ys, G, 'robe_under', (.30, .27, .22))
        for s in ('L', 'R'): f.sleeve(s, 'robe_under', (.52, .49, .43), (.082, .074, .078, .095), .5); f.shoe(s, 'robe_under', (.10, .09, .08), ('robe_under', (.50, .47, .40)))
    elif dress == 'lamellar': armour(f, (.22, .030, .022), (.36, .33, .30), cloak=(.16, .020, .016))
    else: armour(f, (.13, .055, .035), (.24, .21, .18), helmet=False, hem=.62)
    parts += f.parts; 
    if dress in ('lamellar', 'jack'): pics['lamellar'] = lamellar()
    q = hemp()
    if q is not None: pics['robe_under'] = q; parts = [(*p[:4], 'robe_under', *p[5:]) if p[4] == 'robe_over' else p for p in parts]
    return dict(parts=parts, pictures=pics, j=h['j'], r=h['r'], a=h)


def hemp(n=512):
    """coarse cloth, almost white: the garment's tint colours it"""
    q = pic.art('robe_cloth')
    if q is None: return None
    from PIL import Image
    q = np.asarray(Image.fromarray(pic.u8(q)).resize((n, n), 3), float); c = q/q.mean((0, 1)); c = 1+(c-1)*1.15; return dict(colour=pic.u8(218*c), high=pic.raised(q, .5, 9.), rough=pic.u8(np.full((n, n), 236.)), relief=.0012)


def lamellar(n=1024):
    """rows of small plates laced with cord: 36 cm, eighteen plates by eight rows"""
    q = pic.art('lamellar')
    if q is not None: f = pic.raised(q, 1., 18.); return dict(colour=pic.u8(q*1.1), high=f, rough=pic.u8(255*(.62-.22*f)), relief=.004)
    y, x = np.mgrid[0:n, 0:n]/n; k, r = 18, 8; v = (y*r) % 1; row = np.floor(y*r).astype(int); u = (x*k+(row % 2)*.5) % 1; col = np.floor(x*k+(row % 2)*.5).astype(int) % k; l = np.random.default_rng(4).random((r, k))[row % r, col]; f = pic.field(n, 1.3, 451, low=10); edge = np.minimum(np.minimum(u, 1-u)*2.2, np.minimum(v*3., (1-v)*2.6)); h = np.clip(edge*3, 0, 1)*(.6+.4*(1-v))+.08*(u-.5)
    c = pic.ramp(np.clip(h*.75+l*.25, 0, 1), (0, (30, 24, 20)), (.5, (112, 104, 98)), (1, (164, 156, 148)))*(.66+.55*f[..., None]); c = pic.mix(c, (98, 66, 44), (pic.field(n, 1.7, 452, low=3)-.66)*2.4)
    cord = (np.abs(v-.20) < .055) & (np.abs(u-.5) < .33) | (np.abs(v-.62) < .16) & (np.abs(u-.5) < .06); c = pic.mix(c, (126, 26, 20), cord*(.7+.3*f)); h = np.where(cord, .95, h); return dict(colour=pic.u8(c), high=pic.blur(h, 1.2), rough=pic.u8(255*np.where(cord, .85, .42+.25*f)), relief=.006)


def biggest(t, on, v):
    """of the triangles in `on` those that hang together with the face; loose rest goes (eyes, teeth lie inside and stay)"""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    f = t[on]; _, same = np.unique(np.round(v*20000).astype(np.int64), axis=0, return_inverse=True); same = same.ravel(); e = same[f]; n = same.max()+1; _, lab = connected_components(coo_matrix((np.ones(len(e)*2), (np.r_[e[:, 0], e[:, 1]], np.r_[e[:, 1], e[:, 2]])), (n, n)), False); own = lab[e[:, 0]]; count = np.bincount(own); mid = v[f].mean(1); keep = np.zeros(len(count), bool); keep[count.argmax()] = True; main = mid[own == count.argmax()]; lo, hi = main.min(0), main.max(0)
    for k in np.flatnonzero(count): c = mid[own == k]; keep[k] |= (c.min(0) > lo-.004).all() and (c.max(0) < hi+.004).all() and c[:, 2].mean() > (lo[2]+hi[2])/2-.02
    out = on.copy(); out[on] = keep[own]; return out


def shave(X, h, col, v, work):
    """the hair painted as skin with a shadow of stubble, and the crown drawn in to a bare skull"""
    import people_face as PF
    from scipy import ndimage
    m = {k: h[k] for k in ('v', 'n', 'uv', 't')}; n = col.shape[0]; f = h['face']; eye = (f['LEye']+f['REye'])/2; on = h['part'] == 1; p = v[on]; q = h['uv'][on]
    # height over a hairline, laid over the picture by the corners
    y, z = v[:, 1]-eye[1], v[:, 2]-eye[2]; line = np.interp(z, (-.16, -.10, -.075, -.045, -.015, .02), (-.075, -.055, -.01, .012, .045, .062)); over = y-line; side = (np.abs(v[:, 0]) > .058) & (z < -.02)
    from PIL import Image, ImageDraw
    lum = col@np.array([.3, .59, .11]); T = h['t'][h['part'][h['t'][:, 0]] == 1]; M = np.zeros((n, n)); im = Image.new('F', (n, n), -1.); d = ImageDraw.Draw(im)
    for tri in T:
        o = float(over[tri].mean())
        d.polygon([tuple(x) for x in h['uv'][tri]*n], fill=o)
    Q = np.asarray(im); far = Q < -.9; ix = ndimage.distance_transform_edt(far, return_distances=False, return_indices=True); im = Image.fromarray(Q[tuple(ix)].astype(np.float32))      # over the pieces' edges the same goes on
    O = np.asarray(im); O = ndimage.gaussian_filter(O, 3); cheek = np.array([f['LCheek'], f['RCheek']]) if 'LCheek' in f else np.array([eye+(0, -.05, 0)]); from scipy.spatial import cKDTree
    brow = on & (np.abs(v[:, 0]) < .030) & (y > .034) & (y < .052) & (z > -.030); k = cKDTree(v[on]).query(cheek if brow.sum() < 3 else v[brow])[1]; uvc = (q[k]*n).astype(int); tone = np.median(np.concatenate([col[max(0, b-12):b+12, max(0, a-12):a+12].reshape(-1, 3) for a, b in uvc]), 0); dark = np.clip((tone@np.array([.3, .59, .11])-ndimage.gaussian_filter(lum, 2)-.10)/.14, 0, 1)
    S_ = Image.new('F', (n, n), 0.); d = ImageDraw.Draw(S_); [d.polygon([tuple(x) for x in h['uv'][tri]*n], fill=float(np.clip((-.030-v[tri, 2].mean()+eye[2]-.02)/.03, 0, 1))) for tri in T]; behind = ndimage.gaussian_filter(np.asarray(S_), 3); may = np.clip((O+.012+.070*behind)/.030, 0, 1); hair = may*np.maximum(dark, np.clip((O-.02)/.03, 0, 1)); hair = ndimage.gaussian_filter(np.clip(hair*1.3, 0, 1), 2.5); g = pic.field(1024, 1.0, 501, low=60); g = np.kron(g, np.ones((max(1, n//1024),)*2))[:n, :n] if n >= 1024 else g[::1024//n, ::1024//n]
    broad = pic.field(1024, 1.8, 502); broad = np.kron(broad, np.ones((max(1, n//1024),)*2))[:n, :n] if n >= 1024 else broad[::1024//n, ::1024//n]
    stub = tone*np.array([.84, .86, .90])*(.90+.16*g+.10*(broad-.5))[..., None]; col = col*(1-hair[..., None])+stub*hair[..., None]
    # the skull: an egg that fits brow, ears and nape; what stands off it is drawn in
    c = eye+np.array([0, .020, -.088]); r = np.array([.0800, .1075, .1030]); dd = (v-c)/r; L = np.linalg.norm(dd, axis=1); over = over+.075*np.clip((-z-.055)/.025, 0, 1)*np.clip((y+.062)/.012, 0, 1); inn = on & (over > -.006) & (L > 1.0); s = np.clip((over+.006)/.03, 0, 1)*inn; v = v.copy(); v += (c+dd/np.maximum(L, 1e-6)[:, None]*r-v)*s[:, None]
    return col, v


def aged(X, col, old, much, h, work):
    """the fine light and shade of an older man's skin laid over a young one's, both pictures of the pack being painted alike"""
    from scipy import ndimage
    o = np.asarray(X.picture(old, 'head_color'), float)[..., :3]; n = col.shape[0]
    if o.shape[0] != n: from PIL import Image; o = np.asarray(Image.fromarray((o*255).astype(np.uint8)).resize((n, n), 3), float)/255
    k = n/1024; lo = o@np.array([.3, .59, .11]); d = lo/np.maximum(ndimage.gaussian_filter(lo, 22*k), .05); d = np.clip(d, .6, 1.4); y, x = np.mgrid[0:n, 0:n]/n; face = np.clip(1.25-np.hypot((x-.5)/.235, (y-.33)/.235), 0, .30)/.30; g = 1+(d-1)*much*1.35*face; return np.clip(col*g[..., None]*(1-.06*much), 0, 1)


MATS = dict(robe_under=dict(colour=(1., 1., 1.), rough=.92), robe_over=dict(colour=(1., 1., 1.), rough=.9), strap=dict(colour=(1., 1., 1.), rough=.55), helmet=dict(colour=lin(120, 116, 112), rough=.34, metal=.85), gold=dict(colour=lin(214, 160, 66), rough=.3, metal=.92), plume=dict(colour=lin(160, 26, 20), rough=.85))


def model(M, name, work=None):
    """one of them as a model of modelkit: x turned over to the right, the clips out of D:/.../f2/clips/NAME.npz"""
    from pour import Pour, four, rows
    f = make(name, work or os.environ.get('TRR_PEOPLE_WORK', 'build/people')); names = [n.replace(' ', '_') for n in B]; import rocketbox as X; S = np.diag([-1., 1, 1]); parent = list(X.PARENT)+[-1, -1]; names += ['Grip_L', 'Grip_R']; j = np.concatenate([f['j'], f['j'][[B['L Finger2'], B['R Finger2']]]]); t = np.concatenate([S@f['r']@S, np.eye(3)[None], np.eye(3)[None]]); M.bones(names, parent, rows(t[None], (j*[-1, 1, 1])[None], parent)[0]); P = Pour(M, MATS, f['pictures'])
    for V, F, U, C, m, W in f['parts']: P.mesh(V*[-1, 1, 1], F[:, ::-1], U, C, m, bones=four(W), split=70.)
    for s, q in (('l', 'Grip_L'), ('r', 'Grip_R')): M.spot('hand_'+s, q, (0, 0, 0))
    M.spot('head', 'Head', (0, 0, 0)); M.spot('mouth', 'Head', (0, 0, 0)); at = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'moves', name+'.npz')
    if os.path.exists(at):
        z = np.load(at)
        for k in z.files:
            if not k.startswith('_') and not k.endswith('_loop'): M.clip(k, z[k], 30., k+'_loop' in z.files)
