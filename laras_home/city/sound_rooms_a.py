"""What the Crossed Keys, Nell's Cafe and the Golden Fry sound like (places_a.py, src/city_rooms_a.cpp). Everything is computed,
the records of the jukebox as well: five short numbers of our own, played by nobody."""
import math

import numpy as np

from sound_kit import TAU, VOWEL, bp, bubbles, dust, ease, hp, in_room, lp, room, sound, struck, tract
from sound_rooms import ring
from sound_short import SR, burst, late, thud, t_

STEP = dict(C=0, D=2, E=4, F=5, G=7, A=9, B=11)


def hz(name):
    """A4, F#3, Bb2: its frequency."""
    k = STEP[name[0]]+(1 if '#' in name else -1 if 'b' in name[1:] else 0)
    return 440*2**((k+12*(int(name[-1])-4)-9)/12)


def tune(text):
    """'A4:1 -:.5 C#5:.5' -> [(at, name or None, beats)]"""
    out, at = [], 0.
    for q in text.split():
        n, b = q.rsplit(':', 1)
        out.append((at, None if n == '-' else n, float(b)))
        at += float(b)
    return out


class Band:
    """A mix of so many beats; every instrument is a function of (frequency, seconds)."""

    def __init__(self, r, beats, bpm, tail=1.2):
        self.r, self.beat = r, 60/bpm
        self.n = int((beats*self.beat+tail)*SR)
        self.x = np.zeros(self.n)

    def add(self, y, at, gain=1.):
        i = int(max(0, at)*self.beat*SR)
        m = min(len(y), self.n-i)
        if m > 0:
            self.x[i:i+m] += y[:m]*gain

    def line(self, notes, play, gain=1., at=0., gate=.92):
        for t, n, b in notes:
            if n:
                self.add(play(hz(n), b*self.beat*gate), at+t, gain)

    def chord(self, names, play, at, beats, gain=1., spread=.0):
        for i, n in enumerate(names):
            self.add(play(hz(n), beats*self.beat), at+i*spread, gain/len(names)**.6)


# ---------------------------------------------------------------------------------------------------- who plays
def pluck(f, sec, bright=1., tau=1.1, at=.21):
    """A string plucked at a part of its length, the high partials gone first."""
    n = int(min(sec+.25, 2.6)*SR)
    t = t_(n)
    x = np.zeros(n)
    for k in range(1, 15):
        if f*k > SR*.45:
            break
        x += abs(math.sin(math.pi*k*at))/k**(1.25-.25*bright)*np.sin(TAU*f*k*(1+.00012*k*k)*t+k)*np.exp(-t*(1/tau+.55*k+f*k/2600))
    return x*np.minimum(1, t/.0015)*np.where(t > sec, np.exp(-(t-sec)/.05), 1)


def bass(f, sec):
    n = int((sec+.06)*SR)
    t = t_(n)
    x = sum(a*np.sin(TAU*f*k*t) for k, a in ((1, 1.), (2, .55), (3, .22), (4, .10)))*np.exp(-t/.9)
    return np.tanh(x*1.3)*np.minimum(1, t/.006)*np.clip((sec+.05-t)/.05, 0, 1)


def organ(f, sec, bars=((.5, .5), (1, 1.), (1.5, .35), (2, .7), (3, .35), (4, .3)), turn=6.4):
    n = int((sec+.05)*SR)
    t = t_(n)
    v = 1+.0045*np.sin(TAU*turn*t)
    ph = np.cumsum(f*v)/SR
    x = sum(a*np.sin(TAU*k*ph) for k, a in bars if f*k < SR*.45)
    return x*(1+.16*np.sin(TAU*turn*t+1))*np.minimum(1, t/.008)*np.clip((sec+.04-t)/.04, 0, 1)


def sax(f, sec, r=np.random.default_rng(1)):
    """A reed with a lip that is never still."""
    n = int((sec+.08)*SR)
    t = t_(n)
    vib = 1+.010*np.sin(TAU*5.4*t)*ease(np.clip((t-.12)/.25, 0, 1))-.03*np.exp(-t/.035)
    ph = np.cumsum(f*vib)/SR
    x = np.zeros(n)
    for k in range(1, 22):
        if f*k > 9000:
            break
        x += np.sin(TAU*k*ph)/k**.75*(1+1.3*math.exp(-((f*k-620)/260)**2)+1.1*math.exp(-((f*k-1350)/420)**2)+.7*math.exp(-((f*k-2700)/600)**2))
    x = x+bp(r.standard_normal(n), SR, 900, 5000)*.35
    return np.tanh(x*.55)*np.minimum(1, t/.022)*np.clip((sec+.07-t)/.07, 0, 1)*(1-.25*np.clip(t/max(sec, .1), 0, 1))


def strings(f, sec):
    n = int((sec+.22)*SR)
    t = t_(n)
    x = np.zeros(n)
    for d, p in ((1.0035, .2), (.9968, 1.9), (1.0009, 4.)):
        ph = np.cumsum(f*d*(1+.004*np.sin(TAU*5.6*t+p)))/SR
        for k in range(1, 14):
            if f*k > 8000:
                break
            x += np.sin(TAU*k*ph+p*k)/k**1.25
    return x*.4*ease(np.clip(t/.07, 0, 1))*np.clip((sec+.2-t)/.2, 0, 1)


def piano(f, sec):
    """An electric one: a tine and its bell."""
    n = int(min(sec+.3, 2.4)*SR)
    t = t_(n)
    x = np.sin(TAU*f*t+1.1*np.exp(-t/.25)*np.sin(TAU*f*t))+.22*np.sin(TAU*f*13.9*t)*np.exp(-t/.05)*(f*13.9 < 14000)
    return x*np.exp(-t/.8)*np.minimum(1, t/.003)*np.where(t > sec, np.exp(-(t-sec)/.08), 1)


def voice(r, notes, beat, size=1., loud=.3, words='oaeOiA', late_=.0):
    """Somebody who can sing, and no words. notes: tune()."""
    n = int((sum(b for _, _, b in notes)*beat+.4)*SR)
    f0, amp, F = np.full(n, 0.), np.zeros(n), np.zeros((n, 4))
    k, last = 0, VOWEL['@']
    for t, name, b in notes:
        i, m = int(t*beat*SR), int(b*beat*SR)
        v = VOWEL[words[k % len(words)]] if name else last
        F[i:i+m] = v
        if name:
            f0[i:i+m] = hz(name)
            j = np.arange(m)/SR
            amp[i:i+m] = np.minimum(1, j/.05)*(1-.45*np.exp(-j/.04))*np.clip((m/SR-j)/.05, .25 if b*beat < .8 else .0, 1)*(1-.2*np.clip(j/1.5, 0, 1))
            k += 1
        last = v
    held = np.where(f0 > 0, np.arange(n), 0)
    np.maximum.accumulate(held, out=held)
    f0 = f0[held]
    f0[f0 == 0] = f0[f0 > 0][0]
    F[(F.sum(1) == 0)] = last

    def slow(x, tau):
        c = math.exp(-1/(tau*SR))
        from scipy.signal import lfilter
        return lfilter([1-c], [1, -c], x, axis=0, zi=np.atleast_1d(c*x[0]) if x.ndim == 1 else (c*x[0])[None])[0]
    since = np.arange(n)-np.maximum.accumulate(np.where(np.diff(f0, prepend=0) != 0, np.arange(n), 0))
    f0 = np.exp(slow(np.log(f0), .016))*(1+.011*np.sin(TAU*5.5*t_(n)+.7*np.sin(TAU*.6*t_(n)))*ease((since/SR-.16)/.3))
    F, amp = slow(F, .030)/size, slow(amp, .012)
    q = (np.cumsum(f0)/SR) % 1
    a, b = .46-.12*loud, .17-.07*loud
    flow = np.where(q < a, .5-.5*np.cos(math.pi*q/a), np.where(q < a+b, np.cos(math.pi/2*(q-a)/b), 0.))
    src = np.diff(flow, prepend=0.)*SR/f0*.16+r.standard_normal(n)*flow*.010
    y = tract(lp(src, SR, 5200, 1)*amp, np.zeros(n), F, np.array((70., 90., 130., 220.)), float(SR), np.full(n, 4000.))
    y = hp(np.fft.irfft(np.fft.rfft(y)*(1+(np.minimum(np.fft.rfftfreq(n, 1/SR), 6500)/1500)**2.0), n), SR, 100)
    return y/np.percentile(np.abs(y), 99.5)


def kick(r):
    n = int(.24*SR)
    t = t_(n)
    return np.sin(TAU*np.cumsum(48+95*np.exp(-t/.022))/SR)*np.exp(-t/.085)+burst(r, n, 1200, 5000, .003)*.12


def snare(r):
    n = int(.24*SR)
    return thud(r, n, 185, .045)*.6+burst(r, n, 1100, 8500, .055)*.9


def hat(r, open_=False):
    n = int((.26 if open_ else .06)*SR)
    return burst(r, n, 6500, 14500, .09 if open_ else .017)


def clap(r):
    x = np.zeros(int(.25*SR))
    for a in (0, .011, .021, .030):
        x = late(x, burst(r, int(.2*SR), 900, 3800, .010 if a < .03 else .06), a)[:len(x)]
    return x


def record(r, x, wet=.10, fade=0.):
    """Out of a cabinet with a twelve-inch speaker, off a disc that has been played four thousand times."""
    n = len(x)
    x = x/np.sqrt((x*x).mean())*.16
    x = np.tanh(in_room(x, room(r, SR, .55, 4200), 1., wet)[:n]*1.4)
    x = lp(hp(x, SR, 75), SR, 6800)
    x += (lp(dust(r, n, SR, 9, .20, 3.), SR, 5200)+r.standard_normal(n)*.0010)
    if fade:
        x *= np.clip((n/SR-t_(n))/fade, 0, 1)**1.3
    return np.r_[r.standard_normal(int(.35*SR))*.004+lp(dust(r, int(.35*SR), SR, 40, .10, 2.), SR, 4000), x]


@sound('juke_bus', 1, level=-13, near=3, reach=34, bend=0.)
def juke_bus(r, i):
    """Last Bus to the Harbour, the Ring Road Four: four boys, three chords, a borrowed organ."""
    b = Band(r, 88, 134)
    ch = {'A': ('A3', 'C#4', 'E4', 'A4'), 'F': ('F#3', 'A3', 'C#4', 'F#4'), 'D': ('D3', 'A3', 'D4', 'F#4'), 'E': ('E3', 'B3', 'E4', 'G#4'), 'G': ('G3', 'B3', 'D4', 'G4')}
    root = dict(A='A2', F='F#2', D='D2', E='E2', G='G2')
    bars = 'AA'+'AAFFDDEE'+'DAEAGDAE'+'GDAA'
    for k, c in enumerate(bars):
        at = k*4
        for s, g in ((0, .9), (.5, .35), (1, .8), (1.5, .45), (2.5, .7), (3, .8), (3.5, .45)):         # jangling
            b.chord(ch[c], lambda f, d: pluck(f, d, 1.6, .7, .13), at+s, .42, .55*g, .012)
        f0 = root[c]
        fifth = {'A2': 'E3', 'F#2': 'C#3', 'D2': 'A2', 'E2': 'B2', 'G2': 'D3'}[f0]
        b.line(tune(f'{f0}:1 {f0}:.5 {fifth}:.5 {f0}:1 {fifth}:.5 {f0}:.5'), bass, .50, at)
        for s in (0, 2, 2.5):
            b.add(kick(r), at+s, .9)
        for s in (1, 3):
            b.add(snare(r), at+s, .75)
        for s in np.arange(0, 4, .5):
            b.add(hat(r), at+s, .28 if s % 1 else .4)
        if k in (1, 9, 17):
            for s in (3, 3.25, 3.5, 3.75):
                b.add(snare(r), at+s, .5+.1*s-1.2+1)
    riff = 'A4:.5 C#5:.5 E5:1 D5:.5 C#5:.5 B4:1 '
    verse = ('E5:1 E5:.5 D5:.5 C#5:1 A4:1 B4:.5 C#5:1.5 -:2 ' 'C#5:1 C#5:.5 B4:.5 A4:1 F#4:1 A4:.5 A4:1.5 -:2 ' 'F#5:1 F#5:.5 E5:.5 D5:1 A4:1 D5:.5 E5:1.5 F#5:2 ' 'E5:3 -:1 B4:1 C#5:1 D5:1 E5:1 ')
    chorus = ('F#5:1.5 E5:.5 D5:1 F#5:1 E5:2 C#5:2 B4:1 B4:.5 C#5:.5 D5:1 B4:1 C#5:3 -:1 ' 'D5:1 D5:.5 E5:.5 D5:1 B4:1 F#5:1.5 E5:.5 D5:2 E5:1 E5:.5 D5:.5 C#5:1 A4:1 B4:3 -:1 ')
    b.line(tune(riff+riff), lambda f, d: pluck(f, d, 1.2, .9), .9, 0)
    low = [(t, n and n[:-1]+str(int(n[-1])-1), d) for t, n, d in tune(verse+chorus)]
    b.add(voice(r, low, b.beat, 1.0, .45, 'oaeOiAae'), 8, .85)
    for t, n, d in tune(chorus):                            # two of the others, a third below
        if n:
            b.add(organ(hz(n)*2**(-4/12 if n[0] in 'FCB' else -3/12), d*b.beat*.9), 40+t, .16)
            b.add(organ(hz(n), d*b.beat*.9), 40+t, .14)
    b.line(tune(riff+riff+riff), lambda f, d: pluck(f, d, 1.2, .9), .9, 72)
    b.chord(ch['A']+('A2', 'E5'), lambda f, d: pluck(f, d, 1.4, 1.6), 84, 4, 1.6, .02)
    return record(r, b.x, .10), SR


@sound('juke_scarf', 1, level=-13, near=3, reach=34, bend=0.)
def juke_scarf(r, i):
    """You Left Your Scarf, Pearl Popple: twelve eighths to the bar and a great deal of regret."""
    b = Band(r, 44, 65)
    ch = {'F': ('F3', 'A3', 'C4', 'F4'), 'd': ('D3', 'A3', 'D4', 'F4'), 'B': ('Bb2', 'F3', 'Bb3', 'D4'), 'C': ('C3', 'G3', 'Bb3', 'E4'), 'g': ('G3', 'Bb3', 'D4', 'G4')}
    root = dict(F='F2', d='D2', B='Bb1', C='C2', g='G2')
    bars = 'FdBCFdgCBFF'
    for k, c in enumerate(bars):
        at = k*4
        for s in range(12):
            if k < 10:
                b.chord(ch[c], piano, at+s/3, .30, .62 if s % 3 == 0 else .40, .0)
        b.line(tune(f'{root[c]}:1.67 {root[c]}:.33 {root[c]}:1.67 {root[c]}:.33' if k < 10 else f'{root[c]}:4'), bass, .42, at)
        for s in range(12):
            if k < 10:
                b.add(hat(r), at+s/3, .20 if s % 3 else .30)
        if 0 < k < 10:
            b.add(kick(r), at, .7)
            b.add(kick(r), at+2, .7)
            for s in (1, 3):
                b.add(snare(r), at+s, .40)
        b.chord(ch[c][1:], strings, at, 3.95, .16 if k < 4 else .24)
    b.chord(('F3', 'A3', 'C4', 'E4', 'G4'), piano, 40, 4, 1.4, .04)
    lay = ('A4:1.33 C5:.67 A4:.67 G4:.33 F4:1 ' 'F4:.67 G4:.33 A4:2 -:1 ' 'D5:1.33 C5:.67 Bb4:.67 A4:.33 G4:1 ' 'G4:.67 A4:.33 Bb4:1 A4:1 G4:1 '
           'A4:1.33 C5:.67 F5:.67 E5:.33 D5:1 ' 'D5:.67 C5:.33 A4:2 -:1 ' 'Bb4:1.33 D5:.67 G5:.67 F5:.33 D5:1 ' 'C5:2.67 E5:1.33 ' 'F5:1.33 D5:.67 Bb4:1 D5:1 ' 'C5:2 A4:1 G4:1 ' 'F4:4 ')
    b.add(voice(r, tune(lay), b.beat, .86, .15, 'uOaueAOaiO'), 0, .95)
    for t, n in ((7, 'C5'), (7.33, 'D5'), (7.67, 'F5'), (15, 'E5'), (15.33, 'D5'), (15.67, 'C5'), (23, 'F5'), (23.33, 'G5'), (23.67, 'A5')):
        b.add(sax(hz(n)/2, .33*b.beat), t, .30)
    return record(r, b.x, .16), SR


@sound('juke_lido', 1, level=-13, near=3, reach=34, bend=0.)
def juke_lido(r, i):
    """Twist at the Lido, Vic Pargeter and the Longboats: twelve bars, twice, and out."""
    b = Band(r, 100, 172)
    walk = {'E': 'E2:1 G#2:1 B2:1 C#3:1 ', 'e': 'E3:1 D3:1 B2:1 G#2:1 ', 'A': 'A2:1 C#3:1 E3:1 F#3:1 ', 'a': 'G3:1 F#3:1 E3:1 C#3:1 ', 'B': 'B2:1 D#3:1 F#3:1 G#3:1 '}
    ch = {'e': ('E3', 'G#3', 'D4', 'E4'), 'a': ('A3', 'C#4', 'G4'), 'b': ('B3', 'D#4', 'A4')}
    form = 'EeEeAaEeBAEB'*2
    for k, c in enumerate(form):
        at = k*4
        b.line(tune(walk[c]), bass, .58, at, .85)
        for s in (.5, 1.5, 2.5, 3.5):
            b.chord(ch[c.lower()], lambda f, d: pluck(f, d, 1.8, .35, .11), at+s, .22, .75, .006)
        for s in (0, 2):
            b.add(kick(r), at+s, .85)
        for s, g in ((1, .8), (2.5, .35), (3, .8)):
            b.add(snare(r), at+s, g)
        for s in range(4):
            b.add(hat(r), at+s, .30)
            b.add(hat(r), at+s+.62, .20)
    b.chord(('E2', 'B2', 'E3', 'G#3', 'D4', 'F#4'), lambda f, d: pluck(f, d, 1.4, 1.5), 96, 4, 2.2, .01)
    b.add(kick(r), 96, 1.)
    b.add(hat(r, True), 96, .7)
    head = ('-:.5 B3:.5 E4:.5 G4:.5 G#4:1 E4:1 ' '-:.5 G#4:.5 B4:.5 G#4:.5 E4:2 ' '-:.5 B3:.5 E4:.5 G4:.5 G#4:1 B4:1 ' 'D5:1.5 B4:.5 G#4:1 E4:1 '
            '-:.5 E4:.5 A4:.5 C5:.5 C#5:1 A4:1 ' '-:.5 C#5:.5 E5:.5 C#5:.5 A4:2 ' '-:.5 B3:.5 E4:.5 G4:.5 G#4:1 E4:1 ' 'G#4:.5 B4:.5 D5:1 E5:2 '
            'F#5:1 D#5:.5 B4:.5 F#4:1 B4:1 ' 'E5:1 C#5:.5 A4:.5 E4:1 A4:1 ' 'G#4:1 E4:.5 G#4:.5 B4:.5 E5:1.5 ' 'D#5:1 B4:1 A4:1 F#4:1 ')
    solo = ('E5:3 D5:1 ' 'E5:.5 G5:.5 E5:.5 D5:.5 B4:2 ' 'E5:.5 E5:.5 E5:.5 G5:.5 E5:1 B4:1 ' 'D5:.33 E5:.33 D5:.34 B4:1 G#4:1 E4:1 '
            'A5:3 G5:1 ' 'E5:.5 G5:.5 E5:.5 C#5:.5 A4:2 ' 'G#5:1 E5:1 B4:1 G#4:1 ' 'B4:.5 D5:.5 E5:1 G5:.5 E5:1.5 ' 'F#5:2 B4:2 ' 'E5:2 A4:2 ' 'G#4:.5 B4:.5 E5:.5 G#5:.5 B5:2 ' 'B4:1 B4:1 B4:2 ')
    b.line(tune(head), lambda f, d: sax(f/1., d, r), .62, 0, .85)
    b.line(tune(solo), lambda f, d: sax(f, d, r), .66, 48, .9)
    for k in (11, 23):
        for s in (0, .5, 1, 1.5, 2, 2.5, 3, 3.5):
            b.add(clap(r), k*4+s, .45)
    return record(r, b.x, .12), SR


@sound('juke_round', 1, level=-13, near=3, reach=34, bend=0.)
def juke_round(r, i):
    """Disco Roundabout, Third Exit: it goes round, and round, and off to the left."""
    b = Band(r, 72, 120)
    root, ch = dict(d='D2', g='G2', B='Bb1', C='C2', A='A1'), {'d': ('D4', 'F4', 'A4', 'C5'), 'g': ('D4', 'G4', 'Bb4'), 'B': ('D4', 'F4', 'Bb4'), 'C': ('E4', 'G4', 'C5'), 'A': ('C#4', 'E4', 'G4', 'A4')}
    bars = 'dd'+'ddggBCdA'+'gCFBgAdd'.replace('F', 'd')
    for k, c in enumerate(bars):
        at = k*4
        f0 = root[c]
        up = f0[:-1]+str(int(f0[-1])+1)
        b.line(tune(' '.join(f'{n}:.5' for n in (f0, up)*4)), bass, .55, at, .8)
        for s in range(4):
            b.add(kick(r), at+s, 1.)
            b.add(hat(r, True), at+s+.5, .42)
            b.add(hat(r), at+s+.25, .16)
            b.add(hat(r), at+s+.75, .16)
        for s in (1, 3):
            b.add(clap(r), at+s, .55)
            b.add(snare(r), at+s, .35)
        for s, g in ((0, .8), (.75, .5), (1.25, .7), (1.75, .5), (2.5, .8), (3.25, .6), (3.75, .4)):
            b.chord(ch[c], lambda f, d: pluck(f, d, 2., .16, .10), at+s, .12, .9*g, .004)
        if k >= 2:
            b.chord(ch[c][:3], strings, at, 3.9, .12)
    tune1 = ('A5:1.5 G5:.5 F5:.5 E5:.5 D5:1 ' 'F5:.5 E5:.5 D5:.5 C5:.5 D5:2 ' 'Bb5:1.5 A5:.5 G5:.5 F5:.5 G5:1 ' 'D5:1 G5:1 Bb5:1 A5:1 ' 'F5:1.5 D5:.5 F5:.5 G5:.5 A5:1 ' 'G5:1.5 E5:.5 G5:.5 A5:.5 Bb5:1 '
             'A5:3 F5:.5 D5:.5 ' 'E5:1 C#5:1 E5:1 A5:1 ')
    tune2 = ('Bb5:1 Bb5:.5 A5:.5 G5:1 D5:1 ' 'C6:1 C6:.5 Bb5:.5 G5:1 E5:1 ' 'A5:1 A5:.5 G5:.5 F5:1 D5:1 ' 'F5:.5 G5:.5 A5:.5 Bb5:.5 D6:2 ' 'Bb5:1 A5:1 G5:1 F5:1 ' 'E5:1 A5:1 C#6:1 E6:1 ' 'D6:4 ' '-:4 ')
    b.line(tune(tune1+tune2), strings, .50, 8, .95)
    for k in (9, 17):                                       # up it goes
        m = int(4*b.beat*SR)
        t = t_(m)
        b.add(np.sin(TAU*np.cumsum(300*2**(t/t[-1]*2.5))/SR)*ease(t/t[-1])*.5+hp(r.standard_normal(m), SR, 4000)*ease(t/t[-1])*.2, k*4, .35)
    return record(r, b.x, .10, 3.), SR


def clarinet(r, notes, beat, loud=.6):
    """One breath to a phrase: odd partials, a little air, each note reached from the one before it. notes: tune()."""
    from scipy.signal import lfilter
    n = int((sum(b for _, _, b in notes)*beat+.5)*SR)
    f0, amp, k = np.zeros(n), np.zeros(n), -1
    since = np.zeros(n)
    for at, name, b in notes:
        i, m = int(at*beat*SR), int(b*beat*SR)
        if not name:
            continue
        f0[i:i+m] = hz(name)
        j = np.arange(m)/SR
        tied = k == i                                       # the note before ran into this one
        amp[i:i+m] = (1 if tied else ease(np.clip(j/.055, 0, 1)))*(.80+.20*ease(np.clip(j/.35, 0, 1)))*np.clip((m/SR-j)/.05, .72, 1)
        since[i:i+m] = j
        k = i+m
    held = np.where(f0 > 0, np.arange(n), 0)
    np.maximum.accumulate(held, out=held)
    f0 = f0[held]
    f0[f0 == 0] = f0[f0 > 0][0]

    def slow(x, tau):
        c = math.exp(-1/(tau*SR))
        return lfilter([1-c], [1, -c], x, zi=[c*x[0]])[0]
    amp = slow(amp, .018)
    f0 = np.exp(slow(np.log(f0), .028))*(1+.0065*np.sin(TAU*4.9*t_(n)+.5*np.sin(TAU*.7*t_(n)))*ease(np.clip((since-.30)/.5, 0, 1)))
    ph = np.cumsum(f0)/SR
    x = np.zeros(n)
    for q, g in ((1, 1.), (2, .05), (3, .52), (4, .07), (5, .30), (6, .05), (7, .19), (9, .12), (11, .07), (13, .04)):
        low = np.clip((f0-240)/420, 0, 1)                   # hollow below, rounder above
        x += np.sin(TAU*q*ph+.3*q)*g*(1-.45*low*(q > 1))*(f0*q < 9000)*amp**(1+.16*q*(1-loud))
    air = bp(r.standard_normal(n), SR, 900, 5200)*.030*(.5+.5*np.minimum(1, since/.05))
    return (x*.55+air*amp)*amp**.3


@sound('juke_clarinet', 1, level=-13, near=3, reach=34, bend=0.)
def juke_clarinet(r, i):
    """Ten Past Eleven, Dora Vane, clarinet: for a man in a telephone box, who cannot ask for it himself."""
    b = Band(r, 56, 78, 2.2)
    ch = {'g': ('G3', 'Bb3', 'D4', 'F4'), 'C': ('E3', 'Bb3', 'D4', 'G4'), 'F': ('A3', 'C4', 'E4', 'G4'), 'B': ('D3', 'F3', 'A3', 'D4'), 'e': ('G3', 'Bb3', 'D4', 'E4'),
          'A': ('G3', 'C#4', 'E4', 'Bb4'), 'd': ('F3', 'A3', 'C4', 'E4'), 'D': ('F#3', 'C4', 'Eb4', 'A4'), 'h': ('G3', 'Bb3', 'D4', 'E4')}
    walk = dict(g='G2 Bb2 D3 D2', C='C2 E2 G2 B2', F='F2 A2 C3 F2', B='Bb1 D2 F2 F#2', e='E2 G2 Bb2 E2', A='A1 C#2 E2 A2', d='D2 F2 A2 Ab2', D='D2 F#2 A2 F#2', h='G2 D2 G1 G1')
    bars = 'gCFBeAdDgCFDgh'
    for k, c in enumerate(bars):
        at = k*4
        last = k == len(bars)-1
        for j, q in enumerate(walk[c].split()):
            if not last or j == 0:
                b.add(bass(hz(q), (3.6 if last else .92)*b.beat), at+j, .46)
        for s, g in ((0, .34), (1.66, .42), (3, .20)) if not last else ((0, .5),):
            b.chord(ch[c], piano, at+s, 3.4 if last else .9 if s else 1.4, g, .012)
        if not last:
            for s in (0, 1, 1.66, 2, 3, 3.66):                                 # brushes
                b.add(hp(burst(r, int(.20*SR), 1800, 7200, .055), SR, 900), at+s, .16 if s % 1 else .24)
            b.add(kick(r), at, .22)
        if k >= 8:
            b.chord(ch[c][1:], strings, at, 3.95 if not last else 4.6, .11)
    lay = ('D4:1.66 F4:.34 A4:1.5 G4:.5 ' 'E4:1 G4:.66 Bb4:.34 A4:1.5 -:.5 ' 'G4:.66 A4:.34 C5:1.66 A4:.34 E4:1 ' 'F4:2.5 -:.5 D4:.5 E4:.5 '
           'G4:1.66 E4:.34 Bb3:1 D4:1 ' 'C#4:1.5 E4:.5 G4:1 Bb4:1 ' 'A4:2 F4:.66 D4:.34 A3:1 ' 'C4:1.5 Eb4:.5 F#4:.66 A4:.34 C5:1 '
           'Bb4:1.66 A4:.34 G4:1 D5:1 ' 'E5:1.5 D5:.5 Bb4:1 G4:1 ' 'A4:.66 C5:.34 E5:2 C5:1 ' 'D5:1 C5:.66 A4:.34 F#4:1 Eb4:1 ' 'D4:1 G4:1 Bb4:1.5 A4:.5 ' 'G4:4 ')
    b.add(clarinet(r, tune(lay), b.beat), 0, .82)
    return record(r, b.x, .17, 1.2), SR


@sound('juke_mech', 2, level=-14, near=2, reach=18, bend=.02)
def juke_mech(r, i):
    """An arm goes along a hundred and twenty records, finds one, lays it down."""
    n = int(2.5*SR)
    t = t_(n)
    env = ease(np.clip(t/.1, 0, 1))*ease(np.clip((1.45-t)/.1, 0, 1))
    x = bp(np.sign(np.sin(TAU*np.cumsum(58+6*np.sin(TAU*.7*t))/SR))+.6*r.standard_normal(n), SR, 180, 1600)*.35*env
    for at, f, g in ((.0, 420, .9), (1.46, 300, 1.1), (1.72, 520, .8), (2.05, 260, .9)):
        x = late(x, struck(r, int(.25*SR), SR, (f, f*2.1, f*3.7, f*6.2), (.8, .7, .5, .3), (.02, .014, .010, .006), .0006, .06)*g+thud(r, int(.25*SR), 95, .03)*g*.8, at)[:n]
    k = t > 2.1
    return x+(lp(dust(r, n, SR, 60, .35, 2.), SR, 4200)+r.standard_normal(n)*.004)*k, SR


# ---------------------------------------------------------------------------------------------------- pool
@sound('pool_click', 5, level=-15, near=2, reach=24, bend=.03)
def pool_click(r, i):
    n = int(.07*SR)
    return struck(r, n, SR, (2650, 4300, 6900, 9800), (1., .8, .6, .4), (.0035, .003, .002, .0015), .00012, .03)+burst(r, n, 1800, 8000, .0012, .0002)*.5, SR


@sound('pool_strike', 3, level=-16, near=2, reach=18, bend=.04)
def pool_strike(r, i):
    n = int(.12*SR)
    return burst(r, n, 700, 3600, .004, .0004)*1.1+struck(r, n, SR, (880, 1720, 2900), (.8, .5, .3), (.010, .006, .004), .0005, .06)+thud(r, n, 210, .012)*.5, SR


@sound('pool_cushion', 4, level=-19, near=2, reach=16, bend=.06)
def pool_cushion(r, i):
    n = int(.16*SR)
    return thud(r, n, r.uniform(105, 135), .028)*1.2+burst(r, n, 200, 1100, .010)*.5, SR


def rumble(r, sec, slow=1.):
    """A ball in its wooden channel under the slate."""
    n = int(sec*SR)
    t = t_(n)
    f = r.uniform(26, 34)*slow
    knock = np.clip(np.sin(TAU*f*t+1.5*np.sin(TAU*1.7*t)), 0, 1)**6
    return bp(r.standard_normal(n), SR, 140, 900)*(.35+knock)*ease(np.clip(t/.08, 0, 1))*np.clip((sec-t)/(sec*.4), 0, 1)


@sound('pool_pot', 4, level=-13, near=2, reach=22, bend=.04)
def pool_pot(r, i):
    """Leather, wood, and the long way home."""
    n = int(.3*SR)
    x = thud(r, n, 120, .035)*1.2+burst(r, n, 300, 1800, .010)*.8+struck(r, n, SR, (520, 1150, 2300), (.6, .5, .3), (.018, .010, .006), .0008, .08)*.6
    x = late(x, rumble(r, 1.25+.3*r.random())*.55, .10)
    end = .10+1.2
    return late(x, struck(r, int(.08*SR), SR, (2400, 4100, 6600), (.5, .4, .3), (.004, .003, .002), .0002, .04)*.6+thud(r, int(.08*SR), 170, .015)*.5, end), SR


@sound('pool_rack', 2, level=-11, near=2, reach=26, bend=.02)
def pool_rack(r, i):
    """The slide goes in, the slide comes out, sixteen balls come down together."""
    n = int(2.9*SR)
    x = np.zeros(n)
    for at in (.02, .34):
        x = late(x, struck(r, int(.2*SR), SR, (740, 1500, 2600, 4400), (.9, .8, .5, .4), (.012, .010, .007, .005), .0004, .08)+burst(r, int(.2*SR), 500, 3500, .012)*.7, at)[:n]
    x = late(x, rumble(r, 2.1, .8)*1.1, .46)[:n]
    at = .55
    while at < 2.6:
        x = late(x, struck(r, int(.06*SR), SR, (2500, 4200, 6800), (.7, .6, .4), (.004, .003, .002), .0002, .06)*r.uniform(.25, .9)+thud(r, int(.06*SR), r.uniform(150, 220), .012)*.5, at)[:n]
        at += r.exponential(.10)+.015
    return x, SR



# ---------------------------------------------------------------------------------------------------- Nell's
@sound('tea_pour', 2, level=-16, near=2, reach=16, bend=.03)
def tea_pour(r, i):
    """From a tap into a thick mug: the note climbs as it fills."""
    n = int(3.3*SR)
    t = t_(n)
    env = ease(np.clip(t/.12, 0, 1))*ease(np.clip((3.1-t)/.12, 0, 1))
    x = np.zeros(n)
    for k in range(6):
        a, b = int(n*k/6), int(n*(k+1)/6)
        y = bubbles(r, b-a, SR, 340, 420+130*k, 1500+420*k, .06, .6)
        x[a:min(n, a+len(y))] += y[:min(n, a+len(y))-a]
    x += bp(r.standard_normal(n), SR, 1200, 5200)*.05
    x = x*env
    x = late(x, burst(r, int(.1*SR), 900, 4200, .006)*.6+thud(r, int(.1*SR), 210, .012)*.4, .0)[:n]
    return late(x, burst(r, int(.1*SR), 900, 4200, .006)*.7+thud(r, int(.1*SR), 190, .012)*.4, 3.12), SR


@sound('tea_sip', 3, level=-20, near=1, reach=8, bend=.04)
def tea_sip(r, i):
    n = int(.95*SR)
    t = t_(n)
    slurp = bp(r.standard_normal(n), SR, 900+200*i, 3400)*ease(np.clip(t/.10, 0, 1))*ease(np.clip((.42-t)/.08, 0, 1))*(.6+.4*np.sin(TAU*31*t))
    x = slurp*.5+bubbles(r, n, SR, 160*(t < .4), 700, 1900, .08, .5)[:n]
    return late(x, thud(r, int(.18*SR), 150, .03, 1.4)*.5, .56), SR


@sound('mug_down', 4, level=-17, near=2, reach=14, bend=.05)
def mug_down(r, i):
    n = int(.22*SR)
    return struck(r, n, SR, (780, 1640, 2700, 4100), (1., .7, .5, .3), (.018, .012, .008, .005), .0006, .06)+thud(r, n, 160, .018)*.7+burst(r, n, 700, 3000, .004)*.4, SR


@sound('nells_radio', 1, level=-24, near=2, reach=14, bend=0.)
def nells_radio(r, i):
    """Kingsmere 97.1 on a shelf over the griddle: a jingle, a man who is awake for a living, half a tune, the weather. Nobody can say what he said."""
    from sound_kit import talk
    n = int(46*SR)
    x = np.zeros(n)

    def jingle(at):
        nonlocal x
        for k, m in enumerate(('G4', 'C5', 'E5', 'G5', 'E5', 'G5', 'C6')):
            for h in (0, 4, 7):
                x = late(x, strings(hz(m)*2**((h-12)/12), .22)*.13, at+k*.15)[:n]
                x = late(x, pluck(hz(m)*2**(h/12), .3, 1.5, .4)*.10, at+k*.15)[:n]
        x = late(x, voice(r, tune('G4:.5 E4:.5 G4:.5 C5:1.5'), .30, .9, .5, 'iIaE')*.5, at+1.15)[:n]
    jingle(.2)
    a = talk(r, SR, 13., 118, 1.0, .35, 6.2, lively=1.9)
    x = late(x, a/np.abs(a).max()*.8, 3.0)[:n]
    b = Band(r, 32, 112, .3)                                # half a tune, for him to talk over
    for k, c in enumerate(('C4 E4 G4', 'A3 C4 E4', 'F3 A3 C4', 'G3 B3 D4')*2):
        for s in (0, 1, 2, 3):
            b.chord(c.split(), lambda f, q: pluck(f, q, 1.4, .5), k*4+s, .8, .7, .01)
            b.add(snare(r) if s % 2 else kick(r), k*4+s, .35)
        b.add(bass(hz(c.split()[0])/2, 1.6), k*4, .4)
    b.line(tune('E5:1 G5:1 E5:.5 D5:.5 C5:1 A4:1.5 C5:.5 E5:2 F5:1 E5:.5 D5:.5 C5:1 A4:1 G4:1 B4:1 D5:2 E5:1 G5:1 A5:.5 G5:.5 E5:1 C5:1.5 A4:.5 C5:2 F5:1 E5:1 D5:1 F5:1 G5:4'), lambda f, q: sax(f/1., q, r), .40)
    x = late(x, b.x*.9, 16.2)[:n]
    a = talk(r, SR, 7.5, 122, 1.0, .3, 6.4, lively=1.8)
    x = late(x, a/np.abs(a).max()*.75, 31.6)[:n]
    a = talk(r, SR, 4.6, 205, .86, .2, 5.6, lively=1.4)
    x = late(x, a/np.abs(a).max()*.7, 39.6)[:n]
    jingle(44.0-.6)
    x = np.tanh(lp(hp(x, SR, 380), SR, 3300)*1.8)
    return x+bp(r.standard_normal(n), SR, 1500, 4200)*.010, SR



# ---------------------------------------------------------------------------------------------------- the Golden Fry
@sound('fry_sizzle', 1, level=-25, near=2, reach=14, bend=0., loop=True)
def fry_sizzle(r, i):
    """Three pans at a hundred and eighty degrees."""
    n = int(12*SR)
    f = np.fft.rfft(r.standard_normal(n))
    q = np.fft.rfftfreq(n, 1/SR)
    x = np.fft.irfft(f*np.exp(-.5*(np.log2(np.maximum(q, 20)/3600)/1.05)**2), n)
    x /= np.sqrt((x*x).mean())
    slow = np.fft.irfft(np.fft.rfft(r.standard_normal(n))*(q < 1.2)*(q > 0), n)
    x = x*(1+.28*slow/slow.std())
    for k in range(420):                                    # single drops
        b = burst(r, int(.02*SR), 2200, 9000, r.uniform(.0008, .003), .0002)*r.random()**3*9
        at = int(r.random()*(n-len(b)))
        x[at:at+len(b)] += b
    f = np.fft.rfft(r.standard_normal(n))
    low = np.fft.irfft(f*np.exp(-.5*(np.log2(np.maximum(q, 20)/170)/.6)**2), n)
    return x+low/low.std()*.7, SR


@sound('chips_scoop', 2, level=-13, near=2, reach=18, bend=.04)
def chips_scoop(r, i):
    """A shovel into a steel chute, and out again, and over."""
    n = int(2.3*SR)
    x = struck(r, n, SR, (820, 1720, 2850, 4300), (.7, .6, .4, .3), (.05, .035, .022, .014), .0008, .08)*.5
    t = t_(n)
    rub = bp(r.standard_normal(n), SR, 1300, 5200)*(np.exp(-((t-.22)/.13)**2)+.7*np.exp(-((t-.62)/.10)**2))
    fall_ = lp(dust(r, n, SR, 900*np.exp(-((t-1.72)/.11)**2)+220*np.exp(-((t-.45)/.25)**2), 1., 1.6), SR, 2600)*2.2
    x = x+rub*.7+fall_
    return late(x, struck(r, int(.3*SR), SR, (900, 1850, 3100), (.6, .5, .3), (.05, .03, .02), .0006, .08)*.6, 1.90)[:n], SR


@sound('salt_shake', 2, level=-17, near=2, reach=14, bend=.04)
def salt_shake(r, i):
    n = int(1.4*SR)
    x = np.zeros(n)
    for k in range(7):
        m = int(.16*SR)
        x = late(x, hp(dust(r, m, SR, 5200*np.sin(np.pi*np.arange(m)/m)**2, 1., 1.6), SR, 3200)*2+struck(r, m, SR, (2300, 4100), (.12, .1), (.01, .008), .0004), .28+k*.135)[:n]
    return x, SR


@sound('vinegar_shake', 2, level=-17, near=2, reach=14, bend=.04)
def vinegar_shake(r, i):
    """Drops, and what they do on something hot."""
    n = int(1.6*SR)
    x = np.zeros(n)
    for k in range(6):
        m = int(.17*SR)
        x = late(x, bubbles(r, m, SR, 190, 500, 1700, .08, .7)[:m]+bp(r.standard_normal(m), SR, 900, 3600)*np.exp(-t_(m)/.03)*.30, .28+k*.16)[:n]
    t = t_(n)
    return x+hp(r.standard_normal(n), SR, 3800)*.10*ease(np.clip((t-.4)/.4, 0, 1))*np.clip((1.6-t)/.6, 0, 1), SR


@sound('chip_crunch', 4, level=-20, near=1, reach=8, bend=.05)
def chip_crunch(r, i):
    n = int(.62*SR)
    x = np.zeros(n)
    for k in range(3):
        m = int(.12*SR)
        t = t_(m)
        x = late(x, bp(dust(r, m, SR, 2600*np.exp(-t/.03), 1., 1.7), SR, 600, 4200-900*k)*2+lp(r.standard_normal(m), SR, 420)*np.exp(-t/.05)*.35, .02+k*.19, (1., .6, .45)[k])[:n]
    return x, SR


assert bubbles and ring
