"""The town's calls and its murmur out of real people's mouths, beside the reckoned ones of sound_short.py and sound_long.py.

TOWN_VOICES (environment): a folder with trader_*.wav, shout_*.wav, child_*.wav (a call each, dry and close) and murmur_*.wav (one person who
talks for a quarter of a minute). Without it nothing here exists, and an old bank keeps what it has. What is made here has the name of what it
takes the place of, and `_r`: citymix::Bank::find gives it when somebody asks for the plain name, unless trr.ini says [sound] real_people=0.

A crowd says nothing one could understand: every voice is cut where it breathes, its pieces are dealt out anew, and many lie over one another.
"""
from functools import lru_cache
from pathlib import Path
import os

import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly

import sound_kit as kit
import sound_long
import sound_rooms
import sound_rooms_w2
import sound_short
from sound_kit import SOUNDS, away, hp, in_room, put, room

FOLDER = os.environ.get('TOWN_VOICES', '')
CALLS = {'trader': ('trader', .9, 2400, .7, .45, 35), 'shout': ('shout', 1.3, 1800, .5, .7, 60), 'child_call': ('child', .9, 2600, .6, .5, 45)}
# Crowds that talk. Those that shout, laugh or are children stay reckoned: nobody has shouted for us.
CROWDS = ('bed_market', 'bed_shops', 'bed_homes', 'bed_lanes', 'bed_station', 'pub_in', 'room_talk', 'amb_newsroom', 'amb_ward', 'amb_station', 'amb_concourse', 'amb_foyer', 'amb_bank')


def files(kind): return sorted(Path(FOLDER).glob(kind+'_*.wav')) if FOLDER else []


@lru_cache(None)
def voice(path, sr):
    rate, x = wavfile.read(path)
    x = x.astype(float)/32768
    x = x.mean(1) if x.ndim > 1 else x
    g = np.gcd(rate, sr)
    x = resample_poly(x, sr//g, rate//g)
    return x/(np.sqrt(np.mean(x[np.abs(x) > np.abs(x).max()*.05]**2))+1e-9)


@lru_cache(None)
def pieces(path, sr):
    """Cut where it breathes: a hundredth of a second quieter than a twentieth of the rest, for a tenth at least; none longer than 2.2 s."""
    x = voice(path, sr)
    n = sr//100
    e = np.sqrt((x[:len(x)//n*n].reshape(-1, n)**2).mean(1))
    quiet = e < .12*np.percentile(e, 90)
    cuts, run = [0], 0
    for k, q in enumerate(quiet):
        run = run+1 if q else 0
        if run == 8 or k*n-cuts[-1] > 2.2*sr and e[k] < .5*np.median(e):
            cuts.append(k*n)
    cuts.append(len(x))
    return [x[a:b] for a, b in zip(cuts, cuts[1:]) if b-a > .18*sr]


def pitch_of(x, sr, hop):
    """Hz every hop samples, 0 where nothing is voiced."""
    n = int(.045*sr)
    lo, hi = int(sr/480), int(sr/75)
    out = np.zeros(max(1, (len(x)-n)//hop))
    top = np.sqrt(np.mean(x**2))
    y = kit.lp(x, sr, 900)
    for k in range(len(out)):
        q = y[k*hop:k*hop+n]
        if np.sqrt(np.mean(q**2)) < .12*top:
            continue
        q = q-q.mean()
        a = np.fft.irfft(np.abs(np.fft.rfft(q*np.hanning(n), 4*n))**2)[:hi+2]
        a = a/a[0]/np.maximum(1-np.arange(hi+2)/n, .2)
        m = lo+int(np.argmax(a[lo:hi]))
        if a[m] > .45:
            half = m//2                                      # not an octave too low
            m = half if half > lo and a[half-1:half+2].max() > .88*a[m] else m
            out[k] = sr/m
    v = out.copy()
    for k in range(2, len(v)-2):                             # what jumps for a moment is an error
        w = out[k-2:k+3]
        v[k] = np.median(w[w > 0]) if (w > 0).sum() > 2 else 0
    return v


def called(x, sr, up=4., long=1.35, sway=.5):
    """A sentence said becomes one that is called: every wave of the throat is taken out and set down again, closer together (up: semitones) and
    more often (long: how much a vowel is held), and the voice gets the edge it has when somebody wants to be heard across a street."""
    hop = sr//100
    f = pitch_of(x, sr, hop)
    at = lambda i: f[min(len(f)-1, max(0, int(i/hop)-2))]
    marks, i = [], 0
    while i < len(x):                                        # one mark a wave, at its highest
        p = at(i)
        if p <= 0:
            marks.append((i, 0.))
            i += hop
            continue
        t = int(sr/p)
        a = max(0, i-t//5) if marks and marks[-1][1] > 0 else i
        b = min(len(x), i+t//5+1) if marks and marks[-1][1] > 0 else min(len(x), i+t)
        i = a+int(np.argmax(x[a:b]))
        marks.append((i, t))
        i += t
    pos = np.array([m[0] for m in marks])
    voiced = np.array([m[1] > 0 for m in marks])
    runs = np.split(np.arange(len(marks)), np.flatnonzero(np.diff(voiced.astype(int)))+1)
    out, o = np.zeros(int(len(x)*2.2)+sr), hop*2
    base = np.median(f[f > 0]) if (f > 0).any() else 150.
    for g in runs:
        a, b = pos[g[0]], min(len(x), pos[g[-1]]+int(marks[g[-1]][1] or hop))
        if not voiced[g[0]]:
            m = b-a
            if m > 8:
                w = np.minimum(1, np.minimum(np.arange(m), np.arange(m)[::-1])/min(60, m/2))
                out[int(o):int(o)+m] += x[a:b]*w
            o += m
            continue
        span = (b-a)*(long if b-a > .09*sr else 1.1)
        start = o
        while o < start+span:
            u = (o-start)/span
            k = g[min(len(g)-1, int(np.searchsorted(pos[g], a+u*(b-a))))]
            t = marks[k][1]
            hz = sr/t
            hz = base*(hz/base)**(1+sway)*2**(up/12)*(1+.012*np.sin(2*np.pi*5.2*(o-start)/sr)*min(1, u*3))        # more tune than in speech, and it trembles a little
            lo, hi = max(0, pos[k]-t), min(len(x), pos[k]+t)
            w = np.hanning(2*t+1)[t-(pos[k]-lo):t+(hi-pos[k])]
            j = int(o)-(pos[k]-lo)
            if j >= 0:
                out[j:j+len(w)] += x[lo:hi]*w
            o += sr/hz
        o = start+span
    y = out[:int(o)+hop]
    y = kit.hp(y, sr, 230, 1)
    y = y+1.1*hp(y, sr, 1100, 1)                             # the throat shuts harder: more of what lies above a thousand
    return np.tanh(1.6*y/np.percentile(np.abs(y), 99.5))


def crowd(r, sr, seconds, many, near=.35, shout=0., young=0.):
    """kit.people, with people."""
    names = files('murmur')
    n = int(seconds*sr)
    out = np.zeros(n)
    fade = int(.012*sr)
    many = round(many*1.5)+3                                # they pause more than the reckoned ones, and nobody is to be followed
    for k in range(many):
        parts = pieces(names[int(r.integers(len(names)))], sr)
        order, x, have, long = list(r.permutation(len(parts))), [], 0, seconds*r.uniform(.35, .8)*sr
        while have < long:
            if not order:
                order = list(r.permutation(len(parts)))
            y = parts[order.pop()].copy()
            y[:fade] *= np.linspace(0, 1, fade)
            y[-fade:] *= np.linspace(1, 0, fade)
            x += [y, np.zeros(int(sr*(r.exponential(.25) if r.random() < .8 else r.uniform(.8, 2.5))))]
            have += len(x[-1])+len(x[-2])
        x = np.concatenate(x)
        x = np.interp(np.arange(0, len(x)-1, r.uniform(.94, 1.07)), np.arange(len(x)), x)              # no two of them quite the same throat
        d = r.random()
        x = x+(.35+1.6*shout)*hp(x, sr, 1300, 1)            # whoever talks over a noise gets an edge
        g = .25+.5*d**3 if near > 0 else 1.
        put(out, away(x, sr, 7+34*(1-d)**1.5), r.integers(n), g)
    return out


def with_people(make):
    """The same bed, but wherever it asks for a crowd it gets this one."""
    def f(r, i):
        homes = (sound_long, sound_rooms, sound_rooms_w2)
        old = [m.people for m in homes]
        try:
            for m in homes:
                m.people = crowd
            return make(r, i)
        finally:
            for m, q in zip(homes, old):
                m.people = q
    return f


def call(kind, rt, bright, dry, wet, metres):
    def f(r, i):
        sr = 22050
        x = voice(files(kind)[i], sr)
        x = x/np.abs(x).max()
        return away(in_room(np.r_[x, np.zeros(sr//2)], room(r, sr, rt, bright, .03), dry, wet), sr, metres), sr
    return f


if FOLDER:
    for name, (kind, *how) in CALLS.items():
        if files(kind):
            SOUNDS[name+'_r'] = dict(SOUNDS[name], make=call(kind, *how), n=len(files(kind)))
    if len(files('murmur')) > 5:
        for name in CROWDS:
            if name in SOUNDS:
                SOUNDS[name+'_r'] = dict(SOUNDS[name], make=with_people(SOUNDS[name]['make']))
assert kit and sound_short
