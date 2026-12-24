"""Tools for making Kingsmere's sounds out of nothing: noise, rooms, struck things, throats, engines; and the bank they go into.

A sound is a function decorated with @sound (sounds.py collects them). It gets a random generator of its own and a variant's
number and returns samples in any scale: loudness is put right here, once, for all of them (TARGET). Loops are made on a
circle (every filter wraps round), so they have no seam to hide.

city.snd: 'TRCSND01', groups, clips, 0; GROUP rows, CLIP rows, data. src/city_mix.cpp reads it.
"""
import math
import struct
import zlib

import numpy as np
from numba import njit
from scipy.signal import butter, fftconvolve, lfilter, resample_poly, sosfilt

TAU = 2*math.pi
TARGET = -23.                               # dB: K-weighted level of the loudest eighth of a second, or of a whole loop
LOOP, TONE = 1, 2                           # goes on for ever; must be played round and round (engines, hums), not in pieces
GROUP = np.dtype([('name', 'S24'), ('first', '<u4'), ('count', '<u4'), ('level', '<f4'), ('near', '<f4'), ('reach', '<f4'), ('bend', '<f4'),
                  ('flags', '<u4'), ('pad', '<u4')])
CLIP = np.dtype([('rate', '<u4'), ('frames', '<u4'), ('coding', '<u4'), ('bytes', '<u4'), ('at', '<u8'), ('gain', '<f4'), ('cycles', '<u4')])
SOUNDS = {}


def sound(name, n=1, level=0., near=2., reach=60., bend=.03, rate=32000, loop=False, tone=False, fine=False):
    """n variants. level: dB over TARGET at near metres; reach: metres to silence; bend: how far the pitch may wander (part);
    fine: kept in sixteen bits (bells, whistles: anything in which four bits would hiss)."""
    def note(f):
        assert name not in SOUNDS and len(name) < 24
        SOUNDS[name] = dict(make=f, n=n, level=level, near=near, reach=reach, bend=bend, rate=rate, flags=LOOP*loop | TONE*tone, fine=fine or tone)
        return f
    return note


# ------------------------------------------------------------------------------------------------- filters
def db(x):
    return 10**(x/20)


def lp(x, sr, f, o=2):
    return sosfilt(butter(o, min(f, sr*.49), 'low', fs=sr, output='sos'), x)


def hp(x, sr, f, o=2):
    return sosfilt(butter(o, f, 'high', fs=sr, output='sos'), x)


def bp(x, sr, a, b, o=2):
    return sosfilt(butter(o, (a, min(b, sr*.49)), 'band', fs=sr, output='sos'), x)


def shape(x, sr, f):
    """A magnitude over frequency put on x as if it went round for ever."""
    n = len(x)
    return np.fft.irfft(np.fft.rfft(x)*f(np.maximum(np.fft.rfftfreq(n, 1/sr), 1e-3)), n)


def low(f, fc, o=2):
    return 1/np.sqrt(1+(f/fc)**(2*o))


def high(f, fc, o=2):
    return 1/np.sqrt(1+(fc/f)**(2*o))


def hump(f, fc, octaves):
    return np.exp(-.5*(np.log2(f/fc)/octaves)**2)


def wrap(x, n):
    """What runs over the end of a loop comes in again at its start."""
    m = -(-len(x)//n)*n
    return np.pad(x, (0, m-len(x))).reshape(-1, n).sum(0)


def put(out, x, at, gain=1.):
    """x into a loop at a sample, round the end if need be."""
    n = len(out)
    i = int(at) % n
    k = 0
    while k < len(x):
        m = min(n-i, len(x)-k)
        out[i:i+m] += x[k:k+m]*gain
        k += m
        i = 0


def drift(r, n, sr, slow, much=1.):
    """Smooth noise on a circle that wanders at about `slow` Hz; its spread is much."""
    x = shape(r.standard_normal(n), sr, lambda f: low(f, slow, 2)*(f > .5*sr/n))
    return x/(x.std()+1e-12)*much


def ease(x):
    x = np.clip(x, 0, 1)
    return x*x*(3-2*x)


def arc(n, up, down, sr):
    """1 with soft ends, in seconds."""
    t = np.arange(n)/sr
    return ease(t/up)*ease((n/sr-t)/down)


def fall(n, sr, tau):
    return np.exp(-np.arange(n)/sr/tau)


@njit(cache=True)
def sweep(x, sr, f, q, kind):
    """A filter whose corner moves: state variable, f per sample. kind 0 low, 1 band, 2 high."""
    a = b = 0.
    y = np.empty_like(x)
    k = 1/q
    for i in range(len(x)):
        g = math.tan(math.pi*min(f[i], sr*.45)/sr)
        h = 1/(1+g*(g+k))
        v = (x[i]-(g+k)*a-b)*h
        m = g*v+a
        a = g*v+m
        l = g*m+b
        b = g*m+l
        y[i] = l if kind == 0 else (m*k if kind == 1 else v)
    return y


@njit(cache=True)
def modes(f, a, tau, ph, n, sr):
    """Struck: a sum of dying sines."""
    y = np.zeros(n)
    for j in range(len(f)):
        if f[j] >= sr*.48:
            continue
        w = 2*math.pi*f[j]/sr
        d = math.exp(-1/(tau[j]*sr))
        c, s = d*math.cos(w), d*math.sin(w)
        u, v = a[j]*math.cos(ph[j]), a[j]*math.sin(ph[j])
        m = min(n, int(tau[j]*sr*9))
        for i in range(m):
            y[i] += v
            u, v = u*c-v*s, u*s+v*c
    return y


def press(f, wide):
    """How much of a mode a blow of so many seconds wakes: half a sine of force."""
    x = 2*f*wide
    return np.abs(np.cos(math.pi*f*wide)/np.where(np.abs(1-x*x) < 1e-3, 1e-3, 1-x*x))


def struck(r, n, sr, f, a, tau, wide, spread=.015):
    """Modes under one blow; wide: its length in seconds (short is hard)."""
    f = np.asarray(f, float)*(1+spread*r.uniform(-1, 1, len(f)))
    a = np.asarray(a, float)*r.uniform(.45, 1.3, len(f))*np.minimum(press(f, wide), 1.5)
    return modes(f, a, np.broadcast_to(np.asarray(tau, float), f.shape).copy()*r.uniform(.8, 1.2, len(f)), r.uniform(0, TAU, len(f))*.15, n, sr)


def damp(f, a, b):
    """Seconds a mode rings: 1/(a+b f), a the air's and the ground's part, b the stuff's own."""
    return 1/(a+b*np.asarray(f, float))


def dust(r, n, sr, rate, amp=1., curve=2.5):
    """Impulses at a rate that may change along n (per second), small ones far more often than big ones."""
    k = r.random(n) < np.broadcast_to(rate, (n,))/sr
    return np.where(k, r.choice((-1, 1), n)*amp*r.random(n)**curve, 0.)


def bubbles(r, n, sr, rate, f0=500., f1=2400., rise=.08, amp=1.):
    """Air under water: each rings at its size's pitch and slips upward as it rises."""
    out = np.zeros(n+int(.08*sr))
    for i in np.flatnonzero(r.random(n) < np.broadcast_to(rate, (n,))/sr):
        f = f0*(f1/f0)**r.random()
        tau = r.uniform(4., 11.)/f*2.4
        m = int(min(.08, tau*7)*sr)
        t = np.arange(m)/sr
        out[i:i+m] += np.sin(TAU*f*(t+rise*t*t/tau*.5))*np.exp(-t/tau)*np.minimum(1, t*f)*amp*r.random()**2*(600/f)**.4
    return out


# ------------------------------------------------------------------------------------------------- rooms and distance
def room(r, sr, rt, bright=3500., pre=.012, dense=1.):
    """The tail of a place: noise that dies, the high end first."""
    n = int(rt*1.1*sr)
    t = np.arange(n)/sr
    x = r.standard_normal(n)
    a, b = lp(x, sr, bright*.35), x-lp(x, sr, bright*.35)
    y = a*np.exp(-6.9*t/rt)+lp(b, sr, bright)*np.exp(-6.9*t/(rt*.55))
    y *= ease(t/(pre*3))
    y /= np.sqrt((y*y).sum())
    return np.r_[np.zeros(int(pre*sr)), y*dense]


def in_room(x, tail, dry=1., wet=.5, loop=False):
    y = fftconvolve(x, tail)*wet
    if loop:
        return x*dry+wrap(y, len(x))
    y[:len(x)] += x*dry
    return y


def away(x, sr, metres, loop=False):
    """What the air leaves of it, and the ground's share."""
    fc = 16000/(1+metres/42.)
    f = (lambda q: low(q, fc, 1)*low(q, fc*1.8, 1)*high(q, 45, 1))
    if loop:
        return shape(x, sr, f)
    n = len(x)+2048
    return np.fft.irfft(np.fft.rfft(np.pad(x, (0, 2048)))*f(np.maximum(np.fft.rfftfreq(n, 1/sr), 1e-3)), n)


# ------------------------------------------------------------------------------------------------- throats
# formants 1 to 4 of a grown man: how English vowels sit, roughly
VOWEL = {'a': (730, 1200, 2450, 3400), 'e': (540, 1820, 2480, 3450), 'i': (290, 2250, 2900, 3500), 'o': (510, 880, 2400, 3300), 'u': (330, 950, 2250, 3250),
         'A': (640, 1090, 2400, 3350), '@': (500, 1450, 2450, 3400), 'I': (400, 1950, 2550, 3450), 'O': (440, 760, 2380, 3250), 'E': (610, 1700, 2450, 3400),
         'l': (360, 1100, 2600, 3300), 'm': (260, 1050, 2200, 3100), 'r': (400, 1250, 1700, 3200), 'w': (300, 700, 2300, 3200)}
SOFT = 'lmrw'


@njit(cache=True)
def tract(src, hiss, F, B, sr, place):
    """Formants one after another for the voice; one hiss band beside them."""
    n, k = F.shape
    y = np.zeros(n)
    z1 = np.zeros(k)
    z2 = np.zeros(k)
    h1 = h2 = 0.
    for i in range(n):
        x = src[i]
        for j in range(k):
            r = math.exp(-math.pi*B[j]/sr)
            c = -r*r
            b = 2*r*math.cos(2*math.pi*F[i, j]/sr)
            a = 1-b-c
            v = a*x+b*z1[j]+c*z2[j]
            z2[j] = z1[j]
            z1[j] = v
            x = v
        f = place[i]
        r = math.exp(-math.pi*f*.55/sr)
        b = 2*r*math.cos(2*math.pi*f/sr)
        v = hiss[i]+b*h1-r*r*h2
        h2 = h1
        h1 = v
        y[i] = x+v*(1-r)*.6
    return y


def talk(r, sr, seconds, pitch=120., size=1., loud=0., pace=5., sung=None, lively=1.):
    """Somebody speaks, and no word of it is a word. size: length of the throat against a man's (women .85, children .72);
    loud: 0 chatting .. 1 shouting; sung: a list of (vowel, seconds, pitch) instead of chatter."""
    n = int(seconds*sr)
    F = np.zeros((n+1, 4))
    f0, amp, hiss, place = np.zeros(n), np.zeros(n), np.zeros(n), np.full(n, 4000.)
    marks, t = [], 0.
    plan = []
    if sung:
        plan = [(v, d, p) for v, d, p in sung]
    else:
        while t < seconds:
            breath = r.uniform(.8, 2.4)
            s, top = 0., r.uniform(1.05, 1.35)
            while s < breath:
                d = r.gamma(6, 1/6)/pace*(1.35 if s+.3 > breath else 1)
                stress = r.random() < .42
                p = pitch*(top-.28*s/breath+(.16*lively*r.random() if stress else -.05))
                plan.append((r.choice(list('aeioA@IEO@@Iu')), d*(1.15 if stress else .8), p, stress))
                s += d
            plan.append((None, r.gamma(2, .25), pitch, False))
            t += s+plan[-1][1]
    i = 0
    prev = VOWEL['@']
    last = pitch
    for q in plan:
        v, d, p = q[:3]
        m = min(int(d*sr), n-i)
        if m <= 8:
            break
        j = np.arange(m)/m
        if v is None:
            f0[i:i+m] = p
            F[i:i+m] = prev
            i += m
            continue
        aim = np.array(VOWEL[v])*r.uniform(.95, 1.05)
        kind = r.random() if not sung else .9
        stress = q[3] if len(q) > 3 else True
        body = np.minimum(1, j/.14)*np.minimum(1, (1-j)/.22)*(1. if stress else .55)
        via = np.array(prev)
        if kind < .26:                                      # s, sh, f
            k = max(2, int(m*r.uniform(.18, .34)))
            w = np.sin(math.pi*np.arange(k)/k)
            hiss[i:i+k] += w*r.uniform(.5, 1.)*(1.3 if stress else .8)
            place[i:i+k] = r.choice((5600., 6300., 3100., 4600.), p=(.35, .25, .25, .15))/size**.5
            body[:k] *= .05
        elif kind < .52:                                    # t, k, p: shut, then a puff
            k = max(3, int(m*.2))
            h = min(k//2+1, int(.012*sr))
            body[:k] *= 0.
            hiss[i+k-h:i+k] += np.linspace(1, .1, h)*r.uniform(.6, 1.4)
            place[i+k-h:i+k] = r.choice((1500., 2600., 4200.))
        elif kind < .72:                                    # l, m, r, w: hummed into
            via = np.array(VOWEL[r.choice(list(SOFT))])
            k = int(m*.25)
            body[:k] = np.maximum(body[:k], .4)
        g = ease(j/.38)[:, None]
        F[i:i+m] = via*(1-g)+aim*g
        f0[i:i+m] = last+(p-last)*ease(j/.5)
        if sung:
            f0[i:i+m] *= 1+.012*np.sin(TAU*5.3*np.arange(m)/sr)*ease(j/.4)
        amp[i:i+m] = body
        prev, last = tuple(aim), p
        marks.append((i, m))
        i += m
    if i < n:
        F[i:] = prev
        f0[i:] = last
    F = F[:n]/size
    f0 = f0*(1+.007*drift(r, n, sr, 9.))
    amp = lfilter([.006], [1, -.994], amp)
    ph = np.cumsum(f0/sr)
    k = ph % 1
    a, b = .46-.12*loud, .17-.07*loud                      # opens gently, shuts with a snap: the snap is what carries
    flow = np.where(k < a, .5-.5*np.cos(math.pi*k/a), np.where(k < a+b, np.cos(math.pi/2*(k-a)/b), 0.))
    src = np.diff(flow, prepend=0.)*sr/pitch*.16
    src = src+r.standard_normal(n)*flow*.012*(1-.4*loud)    # breath
    src = lp(src, sr, 4600+4200*loud, 1)
    y = tract(src*amp, r.standard_normal(n)*hiss*.17*(1+loud), F, np.array((70., 90., 130., 220.)), float(sr), place*1.)
    # Four formants leave the top too dark: a throat has more of them.
    y = np.fft.irfft(np.fft.rfft(y)*(1+(np.minimum(np.fft.rfftfreq(n, 1/sr), 6500)/1500)**2.2), n)
    return hp(y, sr, 90)


def people(r, sr, seconds, many, near=.35, shout=0., young=0.):
    """A crowd on a circle: many voices, most of them far off, each with its own habit of pausing."""
    n = int(seconds*sr)
    out = np.zeros(n)
    for _ in range(many):
        kid = r.random() < young
        lady = r.random() < .5
        pitch = r.uniform(230, 340) if kid else (r.uniform(165, 240) if lady else r.uniform(88, 145))
        size = r.uniform(.66, .78) if kid else (r.uniform(.82, .9) if lady else r.uniform(.96, 1.06))
        loud = min(1, max(0, r.normal(shout, .2)))
        x = talk(r, sr, seconds*r.uniform(.35, .8), pitch*(1+.7*loud), size, loud, r.uniform(4.3, 6.2), lively=1.6)
        x /= np.sqrt((x*x).mean())+1e-9
        d = r.random()
        g = .25+.75*d**3 if near > 0 else 1.
        put(out, away(x, sr, 5+34*(1-d)**1.5), r.integers(n), g)
    return out


# ------------------------------------------------------------------------------------------------- engines
def cycles(rpm, seconds):
    """How often engine()'s loop goes round. A tone tells the mixer, which may then jump from any turn to the same place in another."""
    return max(4, round(seconds*rpm/120))


def engine(r, sr, rpm, seconds, cylinders=4, knock=0., pipe=(75., 160., 310.), rough=.06, bright=900., whine=0., growl=1.):
    """Four strokes round and round, a whole number of them, so the loop is exact. knock: a diesel's hammering."""
    turn = 2*60/rpm                                         # one full cycle
    many = cycles(rpm, seconds)
    n = int(round(many*turn*sr))
    out, hard = np.zeros(n), np.zeros(n)
    each = r.normal(1, rough, cylinders)
    at = np.arange(many*cylinders)*n/(many*cylinders)
    for i, a in enumerate(at):
        c = i % cylinders
        g = each[c]*r.normal(1, rough*.7)
        a += r.normal(0, .0004)*sr*rough*10
        m = int(turn/cylinders*1.6*sr)
        t = np.arange(m)/sr
        w = turn/cylinders*.32
        put(out, g*(t/w)*np.exp(1-t/w)*(1+.35*r.standard_normal(m)*np.exp(-t/w)), a)
        if knock:
            k = int(.018*sr)
            f = np.array((820., 1350., 1900., 2700., 3600., 4700.))*r.uniform(.86, 1.16, 6)
            put(hard, struck(r, k, sr, f, (1, .9, .8, .7, .5, .35), .0014, .0002)*g*r.uniform(.7, 1.2), a)
    out -= out.mean()
    f = lambda q: (.35+sum(np.exp(-.5*((q-p)/(p*.22))**2) for p in pipe))*low(q, bright, 1)*high(q, 28, 2)
    y = shape(out, sr, f)*growl
    y /= np.sqrt((y*y).mean())
    if knock:
        h = shape(hard, sr, lambda q: high(q, 500, 2)*low(q, 5000, 1))
        y += h/np.sqrt((h*h).mean())*knock
    hiss = shape(r.standard_normal(n), sr, lambda q: hump(q, 700, 1.3)+.5*hump(q, 2200, .9))
    swell = 1+.5*np.cos(TAU*np.arange(n)*many*cylinders/n)
    y += hiss/hiss.std()*.22*swell
    if whine:
        t = np.arange(n)/n
        for k, a in ((17, 1.), (34, .4), (23, .5)):
            y += whine*a*np.sin(TAU*t*many*k+3*np.sin(TAU*t*many))
    return y


# ------------------------------------------------------------------------------------------------- loudness
def k_weight(x, sr):
    """The ear's own filter, near enough that of BS.1770: less of the bottom, some lift above two kilohertz."""
    n = len(x)
    f = np.fft.rfftfreq(n, 1/sr)
    g = high(np.maximum(f, 1e-3), 60, 1)*(1+.58*high(np.maximum(f, 1e-3), 1500, 1))
    return np.fft.irfft(np.fft.rfft(x)*g, n)


def loudness(x, sr, whole):
    """dB: a loop's level, or that of the loudest eighth of a second."""
    y = k_weight(np.r_[x, np.zeros(int(.13*sr))] if not whole else x, sr)**2
    if whole:
        return 10*math.log10(y.mean()+1e-20)
    m = int(.125*sr)
    c = np.cumsum(np.r_[0, y])
    return 10*math.log10((c[m:]-c[:-m]).max()/m+1e-20)


BANDS = 150, 500, 2000, 5000


def bands(x, sr):
    """Where the ear finds it: parts of a hundred below 150, 500, 2000, 5000 Hz and above."""
    y = np.abs(np.fft.rfft(k_weight(x, sr)))**2
    f = np.fft.rfftfreq(len(x), 1/sr)
    e = [y[(f >= a) & (f < b)].sum() for a, b in zip((0,)+BANDS, BANDS+(1e9,))]
    return [100*v/sum(e) for v in e]


def seam(x):
    """The jump from a loop's end to its start against the jumps inside it; about 1 is no seam."""
    d = np.abs(np.diff(x))
    return abs(x[0]-x[-1])/(np.sqrt((d*d).mean())+1e-12)


def make(name, only=None):
    """-> [(samples at TARGET, rate)] of a sound's variants"""
    s = SOUNDS[name]
    out = []
    for i in range(s['n']):
        if only is not None and i != only:
            continue
        r = np.random.default_rng((zlib.crc32(name.encode()), i))
        x, sr, *turns = s['make'](r, i)
        s['cycles'] = turns[0] if turns else 0
        x = np.asarray(x, float)
        whole = bool(s['flags'] & LOOP)
        if sr != s['rate']:
            g = math.gcd(sr, s['rate'])
            up, down = s['rate']//g, sr//g
            if whole:                                       # round the end, so that resampling leaves no seam
                n = len(x)//down*down
                x = np.fft.irfft(np.fft.rfft(x[:n])[:n//down*up//2+1], n//down*up)*up/down
            else:
                x = resample_poly(x, up, down)
            sr = s['rate']
        if not whole:
            x = x-lp(x, sr, 12, 1)
            level = np.sqrt((x*x).max())
            loud = np.flatnonzero(np.abs(x) > level*db(-66))
            x = x[max(0, loud[0]-8):loud[-1]+1]
            k = min(int(.004*sr), len(x)//8)                # no clicks at either end
            m = min(int(.03*sr), len(x)//4)
            x[:k//4] *= np.linspace(0, 1, k//4)
            x[-m:] *= np.linspace(1, 0, m)**2
        else:
            x = x-x.mean()
        x = x*db(TARGET-loudness(x, sr, whole))
        assert np.isfinite(x).all(), name
        out.append((x, sr))
    return out


# ------------------------------------------------------------------------------------------------- the bank
STEP = np.array([7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190,
                 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499,
                 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385,
                 24623, 27086, 29794, 32767], np.int64)
TURN = np.array([-1, -1, -1, -1, 2, 4, 6, 8], np.int64)


@njit(cache=True)
def ima(x, step, turn):
    """Four bits a sample, one state from beginning to end: the whole clip is unpacked at once."""
    out = np.zeros((len(x)+1)//2, np.uint8)
    p, k = 0, 0
    for i in range(len(x)):
        s = step[k]
        d = x[i]-p
        c = 0
        if d < 0:
            c, d = 8, -d
        e = s >> 3
        if d >= s:
            c |= 4
            d -= s
            e += s
        if d >= s >> 1:
            c |= 2
            d -= s >> 1
            e += s >> 1
        if d >= s >> 2:
            c |= 1
            e += s >> 2
        p = max(-32768, min(32767, p-e if c & 8 else p+e))
        k = max(0, min(88, k+turn[c & 7]))
        out[i >> 1] |= c << (4*(i & 1))
    return out


@njit(cache=True)
def unima(b, n, step, turn):
    x = np.zeros(n, np.int64)
    p, k = 0, 0
    for i in range(n):
        c = (b[i >> 1] >> (4*(i & 1))) & 15
        s = step[k]
        e = (s >> 3)+(s if c & 4 else 0)+(s >> 1 if c & 2 else 0)+(s >> 2 if c & 1 else 0)
        p = max(-32768, min(32767, p-e if c & 8 else p+e))
        k = max(0, min(88, k+turn[c & 7]))
        x[i] = p
    return x


def ready(path):
    """A bank that exists: name -> [(clip row, its bytes)]"""
    b = open(path, 'rb').read()
    ng, nc = struct.unpack_from('<2I', b, 8)
    g = np.frombuffer(b, GROUP, ng, 32)
    c = np.frombuffer(b, CLIP, nc, 32+ng*GROUP.itemsize)
    return {q['name'].decode(): [(w, b[int(w['at']):int(w['at'])+int(w['bytes'])]) for w in c[int(q['first']):int(q['first'])+int(q['count'])]] for q in g}


def pack(path, made, old=None):
    """made: name -> clips of make(); old: what ready() found, for the names that are not in made. Returns rows for a table."""
    groups, clips, data, rows = [], [], [], []
    first = 0
    for name in list(made)+[n for n in (old or {}) if n not in made and n in SOUNDS]:
        s = SOUNDS[name]
        if name not in made:                                # its levels may have changed, its samples have not
            g = np.zeros((), GROUP)
            g['name'], g['first'], g['count'], g['level'], g['near'], g['reach'], g['bend'], g['flags'] = \
                name.encode(), first, len(old[name]), db(s['level']), s['near'], s['reach'], s['bend'], s['flags']
            groups.append(g)
            for w, raw in old[name]:
                clips.append(w.copy())
                data.append(raw)
            first += len(old[name])
            continue
        list_ = made[name]
        g = np.zeros((), GROUP)
        g['name'], g['first'], g['count'], g['level'], g['near'], g['reach'], g['bend'], g['flags'] = \
            name.encode(), first, len(list_), db(s['level']), s['near'], s['reach'], s['bend'], s['flags']
        groups.append(g)
        for x, sr in list_:
            top = np.abs(x).max()
            q = np.rint(x*(31000/top)).astype(np.int64)
            c = np.zeros((), CLIP)
            fine = s['fine']
            raw = q.astype('<i2').tobytes() if fine else ima(q, STEP, TURN).tobytes()
            err = -98. if fine else 10*math.log10(((unima(np.frombuffer(raw, np.uint8), len(q), STEP, TURN)-q)**2).mean()/(q**2).mean())
            if err > -14 or err > -20 and len(q) < 2.5*sr:  # a heel, a leaf, a sheet of paper: over before four bits have found out how loud it is
                fine, raw, err = True, q.astype('<i2').tobytes(), -98.
            c['rate'], c['frames'], c['coding'], c['bytes'], c['gain'], c['cycles'] = sr, len(q), 0 if fine else 1, len(raw), top/31000*32768, s.get('cycles', 0)
            clips.append(c)
            data.append(raw)
            rows.append((name, len(q)/sr, sr, top, err, seam(x) if s['flags'] & LOOP else 0.))
        first += len(list_)
    pos = 32+len(groups)*GROUP.itemsize+len(clips)*CLIP.itemsize
    for c, raw in zip(clips, data):
        pos = (pos+15) & ~15
        c['at'] = pos
        pos += len(raw)
    with open(path, 'wb') as f:
        f.write(struct.pack('<8s6I', b'TRCSND01', len(groups), len(clips), 0, 0, 0, 0))
        f.write(np.array(groups, GROUP).tobytes()+np.array(clips, CLIP).tobytes())
        for c, raw in zip(clips, data):
            f.write(b'\0'*(int(c['at'])-f.tell())+raw)
    return rows, pos


def wav(path, x, sr):
    q = np.rint(np.clip(np.atleast_2d(np.asarray(x).T).T, -1, 1)*32767).astype('<i2')
    raw = q.tobytes()
    with open(path, 'wb') as f:
        f.write(struct.pack('<4sI4s4sIHHIIHH4sI', b'RIFF', 36+len(raw), b'WAVE', b'fmt ', 16, 1, q.shape[1], sr, sr*2*q.shape[1], 2*q.shape[1], 16, b'data', len(raw)))
        f.write(raw)
