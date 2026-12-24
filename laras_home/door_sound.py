"""The two double doors of the house (src/house_doors.h) as one hears them:  python -B door_sound.py OUT

Oak, panelled, a hand thick: the study's leaves are 1.1 m by 3.2, the front door's 2.2 m by 4. Every blow rings the leaf's own
notes (a plate of that size and stuff), the hinges speak at the pace at which the leaf turns, the iron rattles after, and hall
or stair answers. Nothing recorded. Stereo, 44100 Hz. Writes OUT/study_open.wav, study_shut, study_push, front_open, front_shut,
front_push and doors.sound.

open, shut: as doors::swing moves them, 1.5 and 1.7 seconds. push: with both hands, walking on (doors::pushed, from the moment
her palms touch).
"""
from pathlib import Path
import math
import sys
import wave

import numpy as np
from numba import njit
from scipy.signal import butter, fftconvolve, sosfilt

SR, TAU = 44100, 2*math.pi
LEAF = {'study': (1.09, 3.20, .10), 'front': (2.19, 3.95, .11)}
# The place it speaks into: width, depth, height, the door, the ear, seconds of it at 500 Hz, how bright.
ROOM = {'study': ((6.2, 11., 6.4), (3.1, 10.6, 1.4), (3.4, 6.2, 1.7), 1.25, 2600), 'front': ((17., 14., 9.), (8.5, 13.7, 1.6), (8.9, 8.4, 1.7), 1.85, 2300)}
PUSHED = {'study': (0, .090, .173, .249, .319, .383, .466, .589, .741, .869, .935, .967, .984, .992, .996, .998, 1.),
          'front': (0, .045, .087, .128, .169, .210, .263, .341, .436, .531, .627, .722, .815, .880, .922, .950, .967, .979, .986, .991, .996, 1.)}
OPENS = (0, .013, .049, .104, .175, .259, .352, .450, .550, .648, .741, .825, .896, .951, .987, 1.)
SHUTS = (1, .993, .972, .938, .894, .840, .779, .711, .638, .561, .483, .404, .326, .250, .178, .112, .052, 0)


def band(x, a, b, o=1):
    return sosfilt(butter(o, (a, b), 'band', fs=SR, output='sos'), x)


def low(x, f, o=1):
    return sosfilt(butter(o, f, 'low', fs=SR, output='sos'), x)


@njit(cache=True)
def ring(force, f, a, tau, sr):
    """What moves when `force` works on a thing with these notes: two-pole resonators, one for each."""
    y = np.zeros(len(force))
    for j in range(len(f)):
        r = math.exp(-1/(tau[j]*sr))
        c, d = 2*r*math.cos(2*math.pi*f[j]/sr), -r*r
        g = a[j]*(1-r)
        u = v = 0.
        for i in range(len(force)):
            w = force[i]*g+c*u+d*v
            v = u
            u = w
            y[i] += w
    return y


def notes(r, size, loss=.055, stiff=5.2e9, top=5200.):
    """Of an oak leaf: a plate with its mouldings, and its thin panels between them."""
    a, b, h = size
    k = math.pi/2*math.sqrt(stiff*h*h/(12*690*.91))
    f = np.array([k*((m/a)**2+(n/b)**2) for m in range(1, 26) for n in range(1, 44)])
    thin = math.pi/2*math.sqrt(stiff*.026**2/(12*690*.91))
    p = np.array([thin*((m/(a*.36))**2+(n/(b*.2))**2)*q for q in (1., 1.07, .93) for m in range(1, 9) for n in range(1, 9)])
    f = np.r_[f, p]
    w = np.r_[np.ones(len(f)-len(p)), np.full(len(p), .55)]
    ok = (f > 28) & (f < top)
    f, w = f[ok]*r.uniform(.985, 1.015, ok.sum()), w[ok]*r.uniform(.25, 1., ok.sum())*r.choice((-1, 1), ok.sum())
    keep = np.argsort(f)[:420]
    f, w = f[keep], w[keep]
    # The deep ones move the leaf, the higher ones the air: what one hears grows with the note.
    return f, w*(np.minimum(f, 1500)/220)**1.15/(1+(f/3200)**2), 1/(math.pi*f*loss)


def iron(r, lo, hi, many, ringing):
    f = np.sort(r.uniform(lo, hi, many))
    return f, r.uniform(.3, 1, many)*r.choice((-1, 1), many), ringing*(lo/f)**.6*r.uniform(.6, 1.3, many)


def tap(n, at, seconds, strong, r=None, rough=0.):
    """A blow that lasts so long: half a sine; rough: the grain in it."""
    x = np.zeros(n)
    m = max(3, int(seconds*SR))
    i = int(at*SR)
    y = np.sin(math.pi*np.arange(m)/m)**1.5*strong
    if rough:
        y *= 1+rough*r.standard_normal(m)
    e = min(n, i+m)
    x[i:e] = y[:e-i]
    return x


def hinge(r, n, share, tone, dry):
    """Iron on iron under the weight of the leaf: it sticks and slips, so many times to the degree; the leaf is its sounding board."""
    t = np.arange(n)/SR
    pace = np.abs(np.gradient(np.interp(t, np.arange(len(share))/10, share, share[0], share[-1])))*SR
    pace = low(pace, 7)
    much = np.clip(pace/.55, 0, 1.3)
    slow = low(r.standard_normal(n), 3.5, 2)
    slow /= slow.std()+1e-9
    rate = tone*(.35+.65*much)*(1+.13*slow)
    ph = np.cumsum(rate)/SR
    slip = np.diff(np.floor(ph), prepend=0) > 0
    x = np.zeros(n)
    i = np.flatnonzero(slip)
    x[i] = r.lognormal(0, .45, len(i))
    bite = low(r.standard_normal(n), 2.2, 2)
    bite = np.clip(.55+.9*bite/(bite.std()+1e-9), 0, 1.8)   # some of the way it runs quietly
    return x*much**1.2*bite*dry


def air(r, n, share, size):
    """The leaf pushes the air of a whole room before it."""
    t = np.arange(n)/SR
    pace = low(np.abs(np.gradient(np.interp(t, np.arange(len(share))/10, share, share[0], share[-1])))*SR, 6)
    return (low(r.standard_normal(n), 240, 2)*1.+band(r.standard_normal(n), 300, 1400)*.10)*np.clip(pace, 0, 2)**1.6*size


def answer(r, which):
    """The first walls one by one, then all of it at once; two ears, a head apart."""
    (W, D, H), src, ear, rt, bright = ROOM[which]
    n = int(rt*1.3*SR)
    out = np.zeros((2, n))
    for nx in range(-3, 4):
        for ny in range(-3, 4):
            for nz in range(-2, 3):
                o = abs(nx)+abs(ny)+abs(nz)
                if o > 4:
                    continue
                p = [nx*W+(src[0] if nx % 2 == 0 else W-src[0]), ny*D+(src[1] if ny % 2 == 0 else D-src[1]), nz*H+(src[2] if nz % 2 == 0 else H-src[2])]
                for c, s in ((0, -.1), (1, .1)):
                    d = math.dist(p, (ear[0]+s, ear[1], ear[2]))
                    i = int(d/343*SR)
                    if i < n-4:
                        to = (p[0]-ear[0])/d*(1 if c else -1)
                        g = .80**o/max(d, 1)*(.72+.28*to)*(-1 if o and r.random() < .12 else 1)
                        w = min(.24, .04*o)
                        out[c, i-1:i+2] += g*np.array((w, 1-2*w, w))
    t = np.arange(n)/SR
    start = (W*D*H)**(1/3)/343*1.3
    for a, b in ((45, 130), (130, 350), (350, 900), (900, 2200), (2200, 5000), (5000, 11000)):
        m = math.sqrt(a*b)
        q = rt*(1.12 if m < 200 else 1.)/(1+(m/bright)**1.3)
        for c in (0, 1):
            out[c] += sosfilt(butter(2, (a, b), 'band', fs=SR, output='sos'), r.standard_normal(n))*np.exp(-6.9*t/q)*np.clip((t-start*.4)/start, 0, 1)*.0042/(1+(m/bright)**.8)
    first = np.argmax(np.abs(out).max(0) > 1e-4)
    return out[:, max(0, first-8):]


def made(which, how):
    r = np.random.default_rng(1874+31*len(which)+7*len(how))
    size = LEAF[which]
    big = which == 'front'
    n = int((2.6 if how == 'open' else 2.9 if how == 'shut' else 3.6)*SR)
    share = {'open': OPENS, 'shut': SHUTS, 'push': PUSHED[which]}[how]
    total = np.zeros(n)
    for leaf in (0, 1):                                     # each has its own notes, its own hinge, and is a little late or early
        q = np.random.default_rng(int(r.integers(1 << 30)))
        wood, work = notes(q, tuple(s*(1+.012*leaf) for s in size)), np.zeros(n)
        lag = .035*leaf
        later = np.r_[np.zeros(int(lag*SR)), np.ones(1)]
        work += hinge(q, n, share, (74 if big else 118)*(1+.11*leaf), {'open': .11, 'push': .14, 'shut': .20}[how])
        lock = iron(q, 620 if big else 850, 5200, 16, .028)
        rattle = np.zeros(n)
        if how in ('open', 'push'):
            if how == 'push':                               # her palms, one and the other
                work += tap(n, .004+.03*leaf, .012, .10, q, .3)
            if leaf == 0:                                   # the bolt leaves its plate; the hand has turned the ring before it
                rattle += tap(n, .03, .0006, .5)+tap(n, .075, .0004, .8)+tap(n, .092, .0005, .35)
                work += tap(n, .078, .003, .22, q, .2)
            work += tap(n, .10+lag, .006, .16, q, .4)+tap(n, .101+lag, .0012, .12, q, .5)       # the leaf comes off its rebate
            end = len(share)/10-(.35 if how == 'push' else .12)
            work += tap(n, end+lag*2, .007, .26 if big else .19, q, .15)+tap(n, end+lag*2, .0016, .10, q, .5)                                    # it lies against the wall
            rattle += tap(n, end+lag*2+.012, .0007, .10)+tap(n, end+lag*2+.071, .0006, .06)
        else:
            hit = 1.615+(.075 if leaf else 0)
            work += tap(n, hit, .0042, 1.5 if big else 1.1, q, .25)+tap(n, hit+.0006, .0011, .8 if big else .7, q, .5)+tap(n, hit+.031, .005, .22, q, .3)       # into the rebate, and once more
            rattle += tap(n, hit+.004, .0008, .7)+tap(n, hit+.046, .0007, .28)+tap(n, hit+.118, .0006, .12)
            if leaf:
                rattle += tap(n, hit+.088, .0005, 1.0)+tap(n, hit+.097, .0005, .5)                          # the latch falls in
        x = ring(work, *wood, SR)*2.2+ring(rattle, *lock, SR)*1.5
        if how == 'shut':                                   # the frame and the wall take the rest of it
            t = np.maximum(0, np.arange(n)/SR-1.615-.075*leaf)
            x += (np.sin(TAU*(41 if big else 58)*t)*np.exp(-t/.11)*.05+np.sin(TAU*(67 if big else 83)*t+.5)*np.exp(-t/.07)*.035)*(t > 0)
        total += np.convolve(x, later)[:n] if lag else x
    total += air(r, n, share, .10 if big else .055)
    echo = answer(r, which)
    total = sosfilt(butter(2, 34, 'high', fs=SR, output='sos'), total)
    y = np.stack([fftconvolve(total, echo[c]) for c in (0, 1)])
    end = np.arange(y.shape[1])[::-1]/SR
    y = y*np.clip(end/.4, 0, 1)
    quiet = np.abs(y).max(0) > np.abs(y).max()*10**(-62/20)
    y = y[:, :min(y.shape[1], np.flatnonzero(quiet)[-1]+2000)]
    y[:, -2000:] *= np.linspace(1, 0, 2000)
    return y/np.abs(y).max()*.86


def write(path, y):
    with wave.open(str(path), 'wb') as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((y.T*32767).astype('<i2').tobytes())


VOLUME = {('study', 'open'): 40, ('study', 'shut'): 62, ('study', 'push'): 46, ('front', 'open'): 46, ('front', 'shut'): 74, ('front', 'push'): 52}


def main(out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    text = '; The doors of the house (laras_home/door_sound.py).\n'
    for (which, how), v in VOLUME.items():
        write(out/f'{which}_{how}.wav', made(which, how))
        text += f'[sound {which}_{how}]\nfile = {which}_{how}.wav\nbus = sfx\nvolume = {v}\n\n'
    (out/'doors.sound').write_text(text, 'utf8', newline='\n')


if __name__ == '__main__':
    main(sys.argv[1])
