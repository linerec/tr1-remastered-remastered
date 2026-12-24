"""A small orchestra for the films, out of band.py's workshop: sections of bowed strings, horns, low brass, timpani, harp, a big drum, a hall.

A note: (start s, length s, midi, loud at its start, loud at its end, how). how: long, trem (bows shiver), short (off the string), pizz."""
from band import *

BOX = {'violin': (285, 465, 550, 920, 1300, 2300, 3000), 'viola': (225, 380, 470, 780, 1150, 1900, 2700), 'cello': (102, 185, 240, 420, 640, 1050, 1900), 'bass': (62, 110, 160, 260, 420, 760, 1400)}
SEAT = {'violin': (.12, .46), 'viola': (.44, .62), 'cello': (.58, .80), 'bass': (.76, .94)}


def section(kind, notes, n, r, players=6, dark=1.):
    """One section, stereo: every player his own violin, his own finger, his own idea of when."""
    out = np.zeros((2, n+4*SR))
    for p in range(players):
        q = np.random.default_rng(int(r.integers(1 << 30)))
        box = np.array(BOX[kind])*q.uniform(.95, 1.05, 7); g = q.uniform(.5, 1.25, 7); off = q.normal(0, 5); a = SEAT[kind]; pan = (a[0]+(a[1]-a[0])*(p+.5)/players)*math.pi/2
        for at, ln, m, v0, v1, how in notes:
            i = max(0, int((at+(q.normal(.0, .012) if how in ('short', 'pizz') else abs(q.normal(.02, .025))))*SR))
            if i >= n: continue
            if how == 'pizz':
                y = pluck(q, m, min(ln, 1.2), .7*v0, 'double' if kind in ('cello', 'bass') else 'nylon', .2); y = y+.9*bp(y, box[1]*.8, box[3], 1)
            else:
                f = 440*2**((m-69)/12)*2**((off+q.normal(0, 3))/1200); rel = .05 if how == 'short' else .22; N = int((ln+rel*2)*SR); t = np.arange(N)/SR; hop = 256; M = N//hop+2; tt = np.arange(M)*hop/SR; K = int(min(40, 9500/f)); k = np.arange(1, K+1); fk = k*f
                vib = 0 if how == 'short' else q.uniform(8, 15)*ease((t-.25)/.6)*np.sin(TAU*q.uniform(5., 6.1)*t+q.uniform(0, 6))
                f0 = f*2**((vib+wander(q, N, 3, 3))/1200); x = np.clip(tt/max(ln, .01), 0, 1); L = v0+(v1-v0)*x
                up = .018 if how == 'short' else min(.28, .4*ln); e = ease(tt/up)*np.where(tt < ln, 1, np.exp(-(tt-ln)/(rel*.5)))
                if how == 'short': e = e*np.exp(-tt/.16)*1.6
                if how == 'trem': e = e*(.55+.45*np.abs(np.sin(math.pi*(q.uniform(11.5, 14)*tt+q.uniform(0, 1))+.25*np.interp(tt, t, wander(q, N, 6, 1.)))))
                res = .30+sum(gg*np.exp(-.5*(np.log2(fk/b)/.16)**2) for b, gg in zip(box, g)); corner = (900+5200*np.clip(L, 0, 1)**.8)*dark
                A = (res/k**.95)[:, None]*(L*e)[None, :]/np.sqrt(1+(fk[:, None]/corner[None, :])**4)*(1+.05*q.standard_normal((K, M)))
                y = additive(f0, A, hop, k.astype(float), q.uniform(0, 6.28, K), SR)
                rosin = bp(q.standard_normal(N), 1400, 7500, 1)*np.interp(t, tt, L*e)*(.05 if how == 'short' else .018); y = y+rosin+(bp(q.standard_normal(N), 500, 3500, 1)*np.exp(-t/.012)*v0*.12 if how == 'short' else 0)
            y = y/players**.6; s = min(out.shape[1], i+len(y)); out[0, i:s] += y[:s-i]*math.cos(pan); out[1, i:s] += y[:s-i]*math.sin(pan)
    return out[:, :n]


def timp(r, m, v):
    f = 440*2**((m-69)/12)*r.normal(1, .003); n = int(2.6*SR); t = np.arange(n)/SR
    y = dying(f*np.array([1., 1.504, 1.742, 2., 2.245, 2.494, 2.98]), np.array([.6, 1., .55, .5, .3, .22, .15])*r.uniform(.8, 1.2, 7), np.array([.55, 1.1, .7, .6, .5, .4, .3])*(110/f)**.3, r.uniform(0, 6, 7), n, SR)
    return (y+lp(r.standard_normal(n), 900, 1)*np.exp(-t/.012)*1.2*v+bp(r.standard_normal(n), 60, 260, 1)*np.exp(-t/.09)*.5)*v*np.minimum(1, t/.0015)


def drum(r, v, f=46.):
    """A drum as big as a table."""
    n = int(2.2*SR); t = np.arange(n)/SR; y = np.sin(TAU*np.cumsum(f*(1+.5*v*np.exp(-t/.035)))/SR)*np.exp(-t/.34)+.5*np.sin(TAU*np.cumsum(f*1.6*(1+.3*np.exp(-t/.03)))/SR)*np.exp(-t/.16)
    return (y+lp(r.standard_normal(n), 420, 1)*np.exp(-t/.03)*2.2+bp(r.standard_normal(n), 900, 3000, 1)*np.exp(-t/.006)*.5*v)*v


def harp(r, m, v, ln=3.): return pluck(r, m, ln, v, 'nylon', .32, 1.6)


class Hall:
    def __init__(s, seconds, r, rt=2.3, bright=3600, wet=.34):
        s.n = int(round(seconds*SR)); s.dry = np.zeros((2, s.n)); s.send = np.zeros((2, s.n)); s.r = r; s.t = tail(r, rt, bright, pre=.032); s.wet = wet; s.size = (24., 18., 12.); s.log = []

    def add(s, x, gain, wet=1., pan=None, name=''):
        x = np.asarray(x)
        if x.ndim == 1: a = (.5 if pan is None else pan)*math.pi/2; x = np.stack([x*math.cos(a), x*math.sin(a)])*1.2
        x = x[:, :s.n]*gain; h = seat(s.r, 12+((.5 if pan is None else pan)-.5)*10, 9, s.size, (12., 3., 3.), .55, .06, 2); h = h/np.sqrt((h**2).sum()/2)
        e = np.stack([fftconvolve(x[c], h[c])[:s.n] for c in (0, 1)]); y = .72*x+.5*e; s.dry[:, :x.shape[1]] += y; s.send[:, :x.shape[1]] += x*wet; s.log.append((name, K.loudness(y.mean(0), SR, True) if np.abs(y).max() > 1e-6 else -99))

    def done(s, level=-17., soft=True):
        y = s.dry+s.wet*np.stack([fftconvolve(s.send[c], s.t[c])[:s.n] for c in (0, 1)])*3; y = hp(y, 28)
        l = K.loudness(y.mean(0), SR, False); y = y*db(level-l); return np.tanh(y*1.1)/1.1 if soft else y


def line(steps, at0=0., slur=True):
    """(beats, midi, loud), one after the other, into the notes band.brass() plays."""
    out, t = [], at0
    for ln, m, v in steps:
        if m: out.append((t, ln*.99, m, v, slur and bool(out) and abs(out[-1][0]+out[-1][1]-t) < .05))
        t += ln
    return out
