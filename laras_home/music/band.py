"""Players and instruments, reckoned sample by sample: brass, plucked strings, whistling, piano, electric piano, bars, pipes, reeds, a drum kit,
amplifiers, tape, a room with two microphones in it, and the time a band keeps. Nothing recorded. Used by orchestra.py and film_score.py."""
import math, os, sys, time
from pathlib import Path
import numpy as np
from numba import njit
from scipy.signal import butter, fftconvolve, lfilter, resample_poly, sosfilt

sys.path.insert(0, str(Path(__file__).resolve().parent.parent/'city'))
import sound_kit as K                                       # noqa: E402  how loud something is to an ear
SR = 44100
TAU = 2*math.pi


def flt(x, kind, f, o=2, axis=-1):
    f = tuple(min(q, SR*.49) for q in f) if isinstance(f, tuple) else min(f, SR*.49)
    return sosfilt(butter(o, f, kind, fs=SR, output='sos'), x, axis=axis)


def lp(x, f, o=2): return flt(x, 'low', f, o)
def hp(x, f, o=2): return flt(x, 'high', f, o)
def bp(x, a, b, o=2): return flt(x, 'band', (a, b), o)
def db(x): return 10**(x/20)
def ease(x): x = np.clip(x, 0, 1); return x*x*(3-2*x)
def unit(x): return x/(np.sqrt(np.mean(x*x))+1e-12)


def wander(r, n, slow, much):
    """Smooth noise that moves at about `slow` Hz, its spread `much`."""
    m = max(4, int(n/SR*slow*4)+6)
    k = np.convolve(r.standard_normal(m+8), np.hanning(7)/np.sqrt((np.hanning(7)**2).sum()), 'same')[4:-4]
    return np.interp(np.linspace(0, m-1.001, n), np.arange(m), k)*much


@njit(cache=True, fastmath=True)
def additive(f0, A, hop, ratio, ph, sr):
    """f0: Hz for each sample; A[k, j]: how loud partial k is at control step j."""
    n = len(f0)
    y = np.zeros(n)
    for k in range(A.shape[0]):
        p = ph[k]
        w = ratio[k]*6.283185307179586/sr
        for i in range(n):
            j = i//hop
            q = (i-j*hop)/hop
            a = A[k, j]*(1-q)+A[k, j+1]*q
            p += f0[i]*w
            y[i] += a*math.sin(p)
    return y


@njit(cache=True, fastmath=True)
def dying(f, a, tau, ph, n, sr):
    y = np.zeros(n)
    for j in range(len(f)):
        if f[j] >= sr*.47: continue
        w = 6.283185307179586*f[j]/sr; d = math.exp(-1/(tau[j]*sr))
        c, s = d*math.cos(w), d*math.sin(w); u, v = a[j]*math.cos(ph[j]), a[j]*math.sin(ph[j])
        for i in range(min(n, int(tau[j]*sr*8))):
            y[i] += v
            u, v = u*c-v*s, u*s+v*c
    return y


@njit(cache=True, fastmath=True)
def string(exc, period, bright, keep, n, stop, soft):
    """A plucked string: a delay with a filter in its loop. bright 0..1, keep: gain a round; from `stop` on a finger lies on it."""
    size = int(period)+4
    d = np.zeros(size); y = np.zeros(n); at = 0; z = 0.; ap_x = 0.; ap_y = 0.
    extra = (1-bright)/2 if bright < 1 else 0.
    want = period-extra-.0
    whole = int(want-.3); frac = want-whole
    c = (1-frac)/(1+frac)
    for i in range(n):
        x = exc[i] if i < len(exc) else 0.
        r = at-whole
        if r < 0: r += size
        s = d[r]
        g = keep if i < stop else keep*soft
        w = g*((1+bright)/2*s+(1-bright)/2*z); z = s
        o = c*w+ap_x-c*ap_y; ap_x = w; ap_y = o
        v = x+o
        d[at] = v; y[i] = v
        at += 1
        if at == size: at = 0
    return y


# ------------------------------------------------------------------------------------------------------------- brass
BRASS = {   # cutoff of the bore at mp, Hz; how it grows with loudness; bell radiation from; attack s; vibrato cents; noise
    'cornet': (1050, 2.6, 520, .026, 15, .020), 'trumpet': (1350, 3.2, 620, .020, 8, .018), 'horn': (520, 2.1, 260, .040, 8, .016),
    'euphonium': (430, 1.9, 190, .040, 16, .015), 'trombone': (640, 3.4, 210, .030, 4, .016), 'tuba': (260, 1.7, 80, .055, 0, .020), 'flugel': (620, 1.8, 330, .038, 13, .022)}


def brass(kind, notes, n, r):
    """One player and his whole part: notes (start s, length s, midi, loud 0..1, slurred). He breathes, slurs, is a little off."""
    fc, grow, rad, att, vib, air = BRASS[kind]
    out = np.zeros(n+SR)
    me = r.normal(0, 4)                                          # cents: his instrument against the others'
    rate = r.uniform(5., 5.9)
    for q, (at, ln, m, loud, slur) in enumerate(notes):
        if at*SR >= n: break
        nxt = notes[q+1] if q+1 < len(notes) else None
        tied = nxt is not None and nxt[4]
        rel = .035 if tied else .075+.02*r.random()
        N = int((ln+rel+.02)*SR); t = np.arange(N)/SR
        f = 440*2**((m-69)/12)
        c = me+r.normal(0, 5)+wander(r, N, 2.5, 2.5)+wander(r, N, 14, 1.2)          # where he puts it
        c += (-24 if not slur else -8)*np.exp(-t/.022)*r.uniform(.5, 1.4)
        if ln > .38 and vib: c += vib*r.uniform(.7, 1.2)*ease((t-.18)/.35)*np.sin(TAU*rate*t+r.uniform(0, 6)+wander(r, N, 1.5, .5))
        f0 = f*2**(c/1200)
        hop = 128; M = N//hop+2; tt = np.arange(M)*hop/SR
        a_ = att*(1 if not slur else .5)*r.uniform(.8, 1.3)
        L = loud*(1-np.exp(-tt/a_))*(1+.22*np.exp(-((tt-3*a_)/(2.5*a_))**2)*(not slur))
        L *= 1+.10*np.sin(math.pi*np.clip(tt/max(ln, .05), 0, 1))*(ln > .5)+np.interp(tt, t, wander(r, N, 9, .03))
        if ln > .38 and vib: L *= 1+.05*ease((tt-.18)/.35)*np.sin(TAU*rate*tt+1)
        L *= np.where(tt > ln, np.exp(-(tt-ln)/(rel*.38)), 1)
        K = int(min(56, 15000/f)); k = np.arange(1, K+1); fk = k*f
        corner = fc*(.45+grow*L**1.35)[None, :]
        A = 1/(1+(fk[:, None]/corner)**(3.1-.7*np.clip(L, 0, 1))[None, :])*L[None, :]
        A *= (fk/rad/np.sqrt(1+(fk/rad)**2))[:, None]*db(r.normal(0, 1.4, K))[:, None]
        late = 1-np.exp(-tt[None, :]/(.004+.0012*k[:, None]))                       # the upper ones speak later
        A *= late if not slur else 1
        y = additive(f0, A, hop, k.astype(float), r.uniform(0, 6.28, K), SR)
        w = bp(r.standard_normal(N), 900, 6000, 1)*np.interp(t, tt, L)*air*(1+.8*np.sin(np.cumsum(f0)*TAU/SR))
        if not slur: w += bp(r.standard_normal(N), 500, 3500, 1)*np.exp(-t/.010)*air*2.2*loud
        y = (y+w)*np.minimum(1, t/.002)*ease((N/SR-t)/.012)
        i = int(at*SR); e = min(len(out), i+N); out[i:e] += y[:e-i]
        if not slur and (q == 0 or at-(notes[q-1][0]+notes[q-1][1]) > .12) and at > .35:          # a breath before he goes on
            b = int(.22*SR); br = bp(r.standard_normal(b), 700, 5200, 1)*np.sin(math.pi*np.arange(b)/b)**2*.010; out[i-b-900:i-900] += br
    return out[:n]


# ------------------------------------------------------------------------------------------------------------- strings that are plucked
def body(r, kind):
    """What the box adds to the strings: its few deep notes strongly, a crowd of higher ones a little, and the strings themselves go by it."""
    lo = {'steel': (98, 196, 232, 370, 440, 550), 'nylon': (92, 178, 220, 330, 415, 520), 'double': (58, 98, 142, 190, 260, 340), 'banjo': (290, 420, 610, 820)}[kind]
    f = np.r_[lo, np.sort(r.uniform(600, 6500, 60))].astype(float); g = np.r_[np.array([2.2, 2.0, 1.6, 1.1, .9, .8])[:len(lo)], r.uniform(.3, .95, 60)]*r.choice((-1, 1), len(f))
    tau = np.where(f < 600, 2.6/f, 5.5/f**.95); x = dying(f, g/(tau*SR/2), tau, np.zeros(len(f)), int(.18*SR), SR); x[0] += 1
    return x


def pluck(r, m, ln, loud, kind='steel', pick=None, ring=1.):
    f = 440*2**((m-69)/12)*2**(r.normal(0, 2.2)/1200)
    N = int(min(ln+.45, 6*ring)*SR); P = SR/f
    tone = {'steel': (.93, .9985, 9000), 'nylon': (.72, .9972, 3600), 'electric': (.93, .9989, 7000), 'bass': (.80, .9985, 1800), 'double': (.45, .9935, 1100), 'banjo': (.9, .994, 9000)}[kind]
    b, keep, top = tone
    T = {'steel': 3.4, 'nylon': 2.2, 'electric': 5., 'bass': 4.5, 'double': 1.1, 'banjo': .9}[kind]*ring*(110/f)**.45
    keep = 10**(-3*P/SR/max(T, .1))
    n = int(P)+1
    e = r.standard_normal(n); e = lp(np.r_[e, e, e], top*(.35+.75*loud), 1)[n:2*n]; e -= e.mean()
    tri = np.interp(np.arange(n), [0, n*.18, n], [0, 1, 0]); tri -= tri.mean(); e = .45*e/abs(e).max()+.75*tri/abs(tri).max()
    p = pick or r.uniform(.10, .2); d = max(1, int(p*n)); e = np.r_[e, np.zeros(d)]-np.r_[np.zeros(d), e]
    e = lp(np.r_[e, np.zeros(40)], top*(.4+.8*loud), 1)
    y = string(e, P, b, keep, N, int(ln*SR), .93)
    y += .6*string(e, P*2**(r.uniform(.4, 1.6)/1200), b, keep**1.6, N, int(ln*SR), .93)
    return y*loud*np.minimum(1, (N-np.arange(N))/900.)


# ------------------------------------------------------------------------------------------------------------- struck
def piano(r, m, ln, loud, pub=0.):
    """An upright: two or three strings a note, stiff, a felt hammer, a board. pub: how long the tuner has not been."""
    f = 440*2**((m-69)/12)*2**((.045*(m-69)+.0009*(m-69)*abs(m-69)+pub*r.normal(0, 3))/1200)
    B = 3.2e-4*2**((m-60)/9) if m > 48 else 2.2e-4*2**((48-m)/18)
    K = int(min(60, 12000/f)); k = np.arange(1, K+1); fk = k*f*np.sqrt(1+B*k*k)
    hard = 700+3600*loud**1.1
    a = np.abs(np.sin(k*math.pi/7.6))*np.exp(-(fk/hard)**.9)*(fk/90/np.sqrt(1+(fk/90)**2))*db(r.normal(0, 1.8, K))/k**.35
    tau = 1/(.32+2.2e-3*fk+.6e-7*fk**2)*(1.3 if m < 60 else .95)
    N = int((min(ln, 4)+.5)*SR); y = np.zeros(N)
    many = 1 if m < 40 else 2 if m < 52 else 3
    for s in range(many):
        off = (0 if s == 0 else r.normal(0, .5+4*pub))
        y += dying(fk*2**(off/1200), a/many, tau*(.55 if s else 1.)*r.uniform(.9, 1.1), r.uniform(-.3, .3, K), N, SR)
        y += .22*dying(fk*2**((off+.4)/1200), a/many, tau*3.0, r.uniform(-.3, .3, K), N, SR)
    kn = dying(np.sort(r.uniform(70, 1700, 24)), .5*(200/np.sort(r.uniform(70, 1700, 24)))**.4, np.full(24, .016), r.uniform(0, 6, 24), N, SR)
    t = np.arange(N)/SR
    y = (y+kn*.05*(1+loud)*(k.size and a.max()))*np.where(t < ln, 1, np.exp(-(t-ln)/.055))
    return y*loud**.8


def tines(r, m, ln, loud):
    f = 440*2**((m-69)/12)*2**(r.normal(0, 1.5)/1200); N = int((min(ln, 5)+.4)*SR); t = np.arange(N)/SR
    x = np.sin(TAU*f*t)*np.exp(-t/(2.6*(220/f)**.5))+.10*np.sin(TAU*f*6.27*t)*np.exp(-t/.05)*loud+.05*np.sin(TAU*f*17.5*t)*np.exp(-t/.012)*loud
    d = .55+.9*loud; y = 1/(1+(x*d-.42)**2); y = np.diff(y, prepend=y[0])*SR/f/6       # the pickup beside the tine
    y += .03*loud*lp(r.standard_normal(N), 900)*np.exp(-t/.006)
    return y*loud**.6*np.where(t < ln, 1, np.exp(-(t-ln)/.06))*np.minimum(1, t/.0012)


def bars(r, m, ln, loud, motor=4.6, soft=1.):
    f = 440*2**((m-69)/12); N = int(3.2*SR); t = np.arange(N)/SR
    y = dying(np.array([1., 3.98, 9.9, 17.3])*f, np.array([1, .22*loud, .10*loud, .04*loud])*soft, np.array([2.2, .5, .12, .04])*(330/f)**.5, np.zeros(4), N, SR)
    y += .05*bp(r.standard_normal(N), 600, 3000, 1)*np.exp(-t/.004)
    return y*(1+.28*np.sin(TAU*motor*t+r.uniform(0, 6)))*loud*np.where(t < ln+.6, 1, np.exp(-(t-ln-.6)/.12))


# ------------------------------------------------------------------------------------------------------------- wind and reeds
PIPES = {'flute': (1, .10, .16, .03, .05, .01), 'principal': (1, .62, .36, .22, .13, .08, .05, .03), 'string': (.7, .9, .8, .62, .5, .38, .3, .22, .16, .1), 'reed': (1, .9, .95, .75, .7, .55, .45, .36, .28, .22, .16, .12),
         'accordion': (1, .72, .55, .5, .38, .33, .27, .22, .18, .15, .12, .1, .08, .06, .05), 'tibia': (1, .05, .20, .02, .03)}


def pipe(r, m, ln, loud, kind, detune=0., trem=None, chiff=.12, bend=0.):
    f = 440*2**((m-69)/12)*2**((detune+r.normal(0, 1.2))/1200); N = int((ln+.16)*SR); t = np.arange(N)/SR
    a = np.array(PIPES[kind]); k = np.arange(1, len(a)+1); ok = k*f < 14000; a, k = a[ok], k[ok]
    hop = 128; M = N//hop+2; tt = np.arange(M)*hop/SR
    up = .035 if f < 300 else .018
    if kind == 'accordion': up = .03
    e = (1-np.exp(-tt[None, :]/(up*(1+.12*k[:, None]))))*np.where(tt < ln, 1, np.exp(-(tt-ln)/.028))[None, :]
    A = a[:, None]*db(r.normal(0, 1.5, len(k)))[:, None]*e*(1+.012*r.standard_normal((len(k), M)))
    f0 = f*2**((wander(r, N, 5, .8)-9*np.exp(-t/.02)+bend)/1200)
    if trem is not None: i0, w = trem; g = w[i0:i0+N]; g = np.pad(g, (0, N-len(g))); f0 = f0*2**(7*g/1200)
    y = additive(f0, A, hop, k.astype(float), r.uniform(0, 6.28, len(k)), SR)
    if trem is not None: y *= 1+.18*g
    y += chiff*bp(r.standard_normal(N), min(9000, f*1.8), min(15000, f*5), 1)*(np.exp(-t/.018)*1.2+.10)*np.minimum(1, t/.004)*np.where(t < ln, 1, np.exp(-(t-ln)/.02))
    return y*loud


def whistle(notes, n, r):
    """Somebody whistles: nearly a pure note, breath beside it, he slides into the high ones. notes as for brass()."""
    f, a = np.zeros(n+SR), np.zeros(n+SR)
    for at, ln, m, loud, slur in notes:
        i, e = int(at*SR), int((at+ln)*SR)
        if i >= n: break
        e = min(e, len(a)); hz = 440*2**((m-69)/12); f[i:e+2000] = hz; k = e-i; t = np.arange(k)/SR
        a[i:e] = np.maximum(a[i:e], loud*ease(t/(.02 if slur else .05))*ease((ln-t)/.05)*(1+.18*np.sin(math.pi*np.clip(t/ln, 0, 1))))
    if not f.any(): return np.zeros(n)
    g = np.where(f > 0, np.arange(len(f)), 0); np.maximum.accumulate(g, out=g); f = f[g]; f[f == 0] = f[f > 0][0]
    c = 1-math.exp(-1/(.022*SR)); f = np.exp(lfilter([c], [1, c-1], np.log(f), zi=[(1-c)*math.log(f[0])])[0])
    t = np.arange(len(f))/SR; held = lfilter([1/(.25*SR)], [1, 1/(.25*SR)-1], (a > .05).astype(float))
    f = f*2**((16*np.sin(TAU*5.6*t+wander(r, len(t), 1, .5))*held**2+wander(r, len(t), 3, 5))/1200)
    ph = np.cumsum(f)*TAU/SR; a = lp(a, 30, 1); y = a*(np.sin(ph)+.035*np.sin(2*ph)+.012*np.sin(3*ph))
    w = r.standard_normal(len(f)); return (y+a*(bp(w, 1200, 5200, 1)*.055+bp(w, 5200, 12000, 1)*.03))[:n]


def melodica(notes, n, r):
    """A keyboard one blows into: one steel tongue a note, breath for loudness, a wobble at the end of long ones."""
    out = np.zeros(n+2*SR)
    for at, ln, m, loud, slur in notes:
        i = int(at*SR)
        if i >= n: break
        N = int((ln+.12)*SR); t = np.arange(N)/SR; f = 440*2**((m-69)/12)*2**(r.normal(0, 4)/1200); hop = 128; M = N//hop+2; tt = np.arange(M)*hop/SR; k = np.arange(1, 25); k = k[k*f < 11000]
        L = loud*(1-np.exp(-tt/.035))*np.where(tt < ln, 1, np.exp(-(tt-ln)/.03))*(1+.10*np.sin(math.pi*np.clip(tt/ln, 0, 1)))*(1+.16*ease((tt-.35)/.4)*np.sin(TAU*5.2*tt))
        A = (1/k**1.05*(1+.9*np.exp(-.5*((k*f-1500)/500)**2))/(1+(k*f/4200)**3))[:, None]*np.maximum(L, 1e-6)[None, :]**(1+.06*k[:, None]); A[1::2] *= .75
        f0 = f*2**((-18*np.exp(-t/.03)*(not slur)+6*ease((t-.35)/.4)*np.sin(TAU*5.2*t+.5)+wander(r, N, 4, 1.5))/1200)
        y = additive(f0, A, hop, k.astype(float), r.uniform(0, 6.28, len(k)), SR)+bp(r.standard_normal(N), 900, 5000, 1)*np.interp(t, tt, L)*.02; e = min(len(out), i+N); out[i:e] += y[:e-i]
    return out[:n]


def mute(x):
    """A harmon mute: little of the horn is left but a thin loud voice."""
    return .22*bp(x, 260, 900, 1)+1.5*bp(x, 1400, 2300, 2)+.8*bp(x, 2900, 5200, 1)


def echo(x, seconds, back=.45, top=2600, many=7):
    """Tape round and round: each time duller."""
    y = np.zeros(len(x)); q = x; d = int(seconds*SR)
    for k in range(many):
        q = np.r_[np.zeros(d), hp(lp(q, top, 1), 180, 1)[:-d]]*(1 if k == 0 else back); y += q
    return y


# ------------------------------------------------------------------------------------------------------------- the kit
class Kit:
    def __init__(s, r, kind='rock'):
        s.r = r; s.kind = kind
        s.cym = {k: (np.sort(r.uniform(a, b, m)), r.uniform(.4, 1, m)*np.exp(-r.uniform(0, 1.3, m))) for k, a, b, m in (('hat', 2600, 15500, 190), ('ride', 480, 14000, 240), ('crash', 320, 15000, 300))}
        s.wire = r.uniform(1500, 7500, 40)

    def kick(s, v):
        r = s.r; n = int(.55*SR); t = np.arange(n)/SR; f = 54 if s.kind == 'rock' else 62
        y = np.sin(TAU*np.cumsum(f*(1+.55*np.exp(-t/.022)+.03*v*np.exp(-t/.1)))/SR)*np.exp(-t/(.10 if s.kind == 'rock' else .16))
        y += dying(np.array([97., 151, 212, 290, 410]), np.array([.35, .22, .14, .1, .07])*r.uniform(.7, 1.2, 5), np.array([.05, .04, .03, .025, .02]), r.uniform(0, 6, 5), n, SR)
        y += .30*v*bp(r.standard_normal(n), 1800, 5200, 1)*np.exp(-t/.0045)+.14*lp(r.standard_normal(n), 500)*np.exp(-t/.02)
        return y*v

    def snare(s, v, brush=False):
        r = s.r; n = int(.6*SR); t = np.arange(n)/SR; f = r.normal(1, .004)*np.array([184., 293, 331, 401, 482, 545, 640, 777])
        sh = dying(f, np.array([1, .5, .6, .3, .3, .2, .2, .15])*r.uniform(.6, 1.3, 8), np.array([.07, .05, .06, .04, .03, .03, .025, .02])*(1+.3*v), r.uniform(0, 6, 8), n, SR)
        w = r.standard_normal(n); w = bp(w, 1700, 11000, 1)+.5*bp(w, 700, 2500, 1)
        env = np.exp(-t/(.055+.05*v))*(1-np.exp(-t/.0015))+.18*np.exp(-t/.17)
        env *= 1+.35*np.sin(TAU*184*t)*np.exp(-t/.06)
        if brush: env = (1-np.exp(-t/.02))*np.exp(-t/.09)*.8; sh *= .25
        return (.55*sh*v+.42*w*env*(.35+.65*v)+.35*hp(r.standard_normal(n), 2500, 1)*np.exp(-t/.0022)*v*(not brush))*v**.5

    def metal(s, which, v, tau, n):
        f, a = s.cym[which]; r = s.r
        g = a*(f/4000)**(.15+.6*v-.35)*r.uniform(.5, 1.5, len(f)); q = np.minimum(1., (3500/f)**.6)*tau*r.uniform(.6, 1.4, len(f))
        y = dying(f*r.normal(1, .0006), g, q, r.uniform(0, 6.28, len(f)), n, SR)/np.sqrt((a*a).sum())
        t = np.arange(n)/SR
        return y+.55*hp(r.standard_normal(n), 5000, 1)*np.exp(-t/(tau*.28))*v

    def hat(s, v, opened=False): return hp(s.metal('hat', v, .26 if opened else .032+.02*s.r.random(), int((.9 if opened else .28)*SR)), 700, 1)*v*.5
    def ride(s, v):
        n = int(2.2*SR); return (s.metal('ride', v, .75, n)*.42+dying(np.array([3150., 4710, 5230, 6890])*s.r.normal(1, .002), np.array([.5, .3, .25, .2]), np.array([.12, .08, .06, .05]), s.r.uniform(0, 6, 4), n, SR)*.35)*v*.55
    def crash(s, v): return s.metal('crash', v, 1.5, int(3.5*SR))*v*(1-np.exp(-np.arange(int(3.5*SR))/SR/.004))*.6
    def rim(s, v): return dying(np.array([420., 1210, 1720, 2510, 3300]), np.array([.5, .9, 1, .6, .3])*s.r.uniform(.8, 1.2, 5), np.array([.03, .02, .018, .012, .008]), s.r.uniform(0, 6, 5), int(.2*SR), SR)*v
    def shaker(s, v):
        n = int(.13*SR); t = np.arange(n)/SR; g = (s.r.random(n) < .05)*s.r.standard_normal(n)*4; return bp(g+.3*s.r.standard_normal(n), 4200, 12500, 1)*np.sin(math.pi*np.clip(t/.11, 0, 1))**2*v
    def sleigh(s, v):
        n = int(.5*SR); y = np.zeros(n)
        for _ in range(26):
            at = int(min(.3, s.r.exponential(.045))*SR); f = s.r.uniform(3300, 9800); q = dying(np.array([f, f*1.52, f*2.3]), np.array([1, .5, .2])*s.r.uniform(.2, 1), np.array([.10, .05, .03]), np.zeros(3), n-at, SR); y[at:] += q
        return y*v*.16


# ------------------------------------------------------------------------------------------------------------- amplifiers, tape, the room
def amp(x, drive, cab=(85, 4300), tone=0.):
    x = hp(x, 70, 1); p = np.percentile(abs(x), 99.5)+1e-9; x = x/p*drive
    u = resample_poly(x, 4, 1); u = np.tanh(u+.18)-math.tanh(.18); u = np.tanh(1.3*u-.10)+math.tanh(.10); x = resample_poly(u, 1, 4)
    y = hp(lp(x, cab[1], 3), cab[0], 2); return y+.55*bp(x, 1700, 3400, 1)*(1+tone)-.2*bp(x, 350, 600, 1)


def squeeze(x, over=-18., ratio=3., up=.012, down=.18):
    e = np.abs(x).max(0) if x.ndim > 1 else abs(x)
    e = np.sqrt(lfilter([1/(.02*SR)], [1, -(1-1/(.02*SR))], e*e)+1e-12)
    g = np.minimum(0, (over-20*np.log10(e+1e-9))*(1-1/ratio))
    a = 1/(down*SR); g = lfilter([a], [1, -(1-a)], g)
    return x*10**(g/20)


def seat(r, x, y, size=(9., 7., 3.4), mic=(4.5, 1.6, 1.7), wall=.62, wide=.04, order=3):
    """Two microphones and one player: the straight way and the walls', stereo."""
    L = np.zeros((2, int(.12*SR))); W, D, H = size; z = 1.3
    for nx in range(-order, order+1):
        for ny in range(-order, order+1):
            for nz in range(-1, 2):
                o = abs(nx)+abs(ny)+abs(nz)
                if o > order: continue
                px = nx*W+(x if nx % 2 == 0 else W-x); py = ny*D+(y if ny % 2 == 0 else D-y); pz = nz*H+(z if nz % 2 == 0 else H-z)
                for c, s in ((0, -1), (1, 1)):
                    d = math.dist((px, py, pz), (mic[0]+s*wide, mic[1], mic[2])); a = math.atan2(px-mic[0], max(.1, abs(py-mic[1])))
                    g = wall**o/max(d, .5)*(.55+.45*math.cos(a-s*.9)); i = int(d/343*SR*(1+r.normal(0, .001)*o))
                    if i+3 < L.shape[1]: h = np.array([.25, .5, .25]) if o else np.array([0, 1, 0]); L[c, i:i+3] += g*h*(-1 if o % 2 and r.random() < .15 else 1)
    k = np.argmax(np.abs(L).max(0)); return L[:, max(0, k-60):]


def tail(r, rt, bright, seconds=None, pre=.018):
    n = int((seconds or rt*1.25)*SR); t = np.arange(n)/SR; out = np.zeros((2, n))
    for a, b in ((60, 200), (200, 500), (500, 1200), (1200, 3000), (3000, 7000), (7000, 14000)):
        c = math.sqrt(a*b); q = rt*(1.05 if c < 500 else 1.)/(1+(c/bright)**1.2)
        for s in (0, 1): out[s] += bp(r.standard_normal(n), a, b, 2)*np.exp(-6.9*t/q)*(1-np.exp(-t/.012))*(1/(1+(c/bright)**.7))
    out = np.pad(out, ((0, 0), (int(pre*SR), 0))); return out/np.sqrt((out**2).sum()/2)


class Mix:
    def __init__(s, seconds, r, rt=.6, bright=5000, wet=.18, size=(9., 7., 3.4)):
        s.n = int(round(seconds*SR)); s.dry = np.zeros((2, s.n)); s.send = np.zeros((2, s.n)); s.r = r; s.t = tail(r, rt, bright); s.wet = wet; s.size = size

    def add(s, x, gain, at=(4.5, 4.), wet=1., near=0.):
        """at: where he sits (m), near: how much of a microphone of his own."""
        x = x[:s.n]*gain; h = seat(s.r, at[0], at[1], s.size, (s.size[0]/2, 1.4, 1.7)); h = h/np.sqrt((h**2).sum()/2)
        y = np.stack([fftconvolve(x, h[c])[:s.n] for c in (0, 1)])
        if near: p = np.clip((at[0]/s.size[0]-.5)*1.6, -.8, .8); y = y*(1-near*.6)+near*np.stack([x*math.cos((p+1)*math.pi/4), x*math.sin((p+1)*math.pi/4)])*1.2
        s.dry[:, :y.shape[1]] += y; s.send[:, :y.shape[1]] += y*wet

    def done(s, tape=.35, air=0., level=-16., squash=True):
        y = s.dry+s.wet*np.stack([fftconvolve(s.send[c], s.t[c])[:s.n] for c in (0, 1)])*3
        y = hp(y, 32); y /= np.sqrt((y**2).mean())+1e-9; y *= db(-19)
        if squash: y = squeeze(y, -22, 2.4)
        y /= np.sqrt((y**2).mean()); y *= db(-15)
        d = 1+1.6*tape; y = np.tanh(y*d)/d*1.05; y = lp(y, 15500-3500*tape, 1); y = y+.10*air*hp(y, 6000, 1)
        y += s.r.standard_normal(y.shape)*db(-72)
        return y


# ------------------------------------------------------------------------------------------------------------- the players' time and strength
class Time:
    """The band's own clock: it leans, it breathes at the ends of phrases, and each player is a little beside it."""
    def __init__(s, r, seconds, loose=1., rit=1.5):
        n = int(seconds*20)+60; v = np.convolve(r.standard_normal(n+80), np.hanning(81)/np.hanning(81).sum(), 'same')[40:-40]; v = v/v.std()*.008*loose
        t = np.arange(n)/20; v = v+np.where(t > seconds-3.5, .16*rit*np.clip((t-seconds+3.5)/3.5, 0, 1)**2, 0); s.x = t; s.y = np.r_[0, np.cumsum((1+v)/20)][:-1]; s.r = r
    def __call__(s, t): return float(np.interp(t, s.x, s.y))

    def player(s, late=0., loose=8.):
        q = [0.]
        def at(t): q[0] = .55*q[0]+s.r.normal(0, loose*.8); return max(0., s(t)+(late+q[0])/1000)
        return at


def arch(t, bar, per=4): p = (t/bar) % per/per; return .82+.26*math.sin(math.pi*min(1, p*1.1))


def write(path, y):
    from scipy.io import wavfile
    y = y.T; p = np.abs(y).max(); y = y*(min(1, .95/p)); wavfile.write(path, SR, (y*32767).astype('<i2'))
