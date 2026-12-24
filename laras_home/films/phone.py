"""The telephone in Lara's study, and the clock over the fire:  python -B phone.py OUT

Reckoned, because the bell has a pitch that music answers: its higher gong is the A at 1760 Hz (BELL), the lower one the F sharp under it.
Rung as a British exchange rings, twice four tenths of a second. Adds its lines to OUT/sounds.txt.
"""
from pathlib import Path
import sys

import numpy as np
from scipy.signal import butter, fftconvolve, sosfilt

from foley import SR, even, save

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'city'))
from sound_kit import dust, struck  # noqa: E402

BELL, LOW = 1760., 1480.
VOL = {'phone_ring': (-7, ''), 'phone_far': (-19, ''), 'phone_lift': (-15, ''), 'phone_rest': (-13, ''), 'phone_line': (-38, 'loop shot'), 'clock_study': (-22, 'loop')}


def f(x, kind, hz, o=1): return sosfilt(butter(o, hz, kind, fs=SR, output='sos'), x, axis=0)


def late(x, y, at, gain=1.):
    i = int(at*SR)
    m = max(0, min(len(y), len(x)-i))
    x[i:i+m] += y[:m]*gain


def gong(r, hz, seconds=2.4):
    n = int(seconds*SR)
    t = np.arange(n)/SR
    y = sum(a*np.sin(2*np.pi*hz*k*t+r.uniform(0, 6))*np.exp(-t/tau) for k, a, tau in ((1, 1., .40), (1.0021, .35, .36), (2.71, .42, .17), (4.93, .22, .08), (7.4, .10, .04)))
    return y*np.minimum(1, t/.0004)*np.minimum(1, (seconds-t)/.4)+f(r.standard_normal(n), 'band', (2500, 9000))*np.exp(-t/.0012)*.5


def case(r, n):
    """What the clapper does to a Bakelite box."""
    return struck(r, n, SR, (410, 930, 1720, 2600), (.5, .4, .25, .12), (.016, .011, .008, .005), .0006, .03)


def ring(r):
    n = int(3.*SR)
    x, a, b, box = np.zeros(n), gong(r, BELL), gong(r, LOW), case(r, int(.1*SR))
    for start in (0., .6):
        for k in range(16):                                  # twenty strokes a second on either, turn and turn about
            at = start+k*.025+r.uniform(0, .0012)
            late(x, a if k % 2 else b, at, .30*r.uniform(.85, 1.1))
            late(x, box, at, .10)
    return x


def room(r, seconds, bright, mono=False):
    n = int(seconds*SR)
    y = f(r.standard_normal((n, 2)), 'low', bright)*np.exp(-6.9*np.arange(n)/n)[:, None]
    return y/np.sqrt((y**2).sum()/2)


def placed(r, x, wet, seconds, bright, dry=1.):
    h = room(r, seconds, bright)
    return dry*np.stack([x, x], 1)+wet*np.stack([fftconvolve(x, h[:, c])[:len(x)] for c in (0, 1)], 1)


def click(r, *hz, soft=.0008): return struck(r, int(.2*SR), SR, hz, [.5/(1+k*.4) for k in range(len(hz))], [.022/(1+k*.5) for k in range(len(hz))], soft, .05)


def main(out):
    out = Path(out)
    r = np.random.default_rng(1760)
    made = {}
    x = ring(r)
    x *= np.minimum(1, (3-np.arange(len(x))/SR)/.5)
    made['phone_ring'] = placed(r, x, .22, .55, 5200)
    far = np.r_[x, np.zeros(SR)]
    made['phone_far'] = placed(r, f(f(far, 'low', 1500), 'low', 3200), .9, 1.5, 2600, .35)
    n = int(1.3*SR)
    x = np.zeros(n)                                          # off its cradle: two knocks, the hook comes up and just touches the bell, the cord
    late(x, click(r, 520, 1240, 2300, 3700), .0, .8)
    late(x, click(r, 700, 1650, 3100), .055, .5)
    late(x, gong(r, BELL, 1.1), .075, .045)
    late(x, gong(r, LOW, 1.1), .083, .03)
    late(x, f(dust(r, int(.5*SR), SR, 260, .3, 2.), 'band', (1400, 6000))*np.hanning(int(.5*SR)), .12, .5)
    made['phone_lift'] = placed(r, x, .16, .5, 4200)
    n = int(1.5*SR)
    x = np.zeros(n)                                          # and back: one end, the other end, and the bell says a word to that
    late(x, click(r, 460, 1100, 2100, 3300, soft=.0012), .0, .7)
    late(x, click(r, 390, 930, 1900, 3000), .085, 1.)
    late(x, gong(r, BELL, 1.3), .10, .085)
    late(x, gong(r, LOW, 1.3), .105, .06)
    made['phone_rest'] = placed(r, x, .16, .5, 4200)
    n = 9*SR
    t = np.arange(n)/SR
    hiss = np.fft.irfft(np.fft.rfft(f(r.standard_normal(2*n), 'band', (320, 3000), 2)[n:]), n)
    k = SR
    over = f(r.standard_normal(k*2), 'band', (320, 3000), 2)[k:]
    hiss[:k] = hiss[:k]*np.sqrt(np.linspace(0, 1, k))+hiss[-k:]*np.sqrt(np.linspace(1, 0, k)) if len(over) else hiss[:k]
    hiss = hiss[:-k]
    t = t[:len(hiss)]
    hum = sum(a*np.sin(2*np.pi*50*q*t) for q, a in ((3, .5), (7, .3), (9, .2), (13, .1)))
    specks = f(dust(r, len(hiss), SR, 5, 6., 3.), 'band', (600, 3000))
    y = hiss/hiss.std()+hum*.5+specks*1.4
    made['phone_line'] = np.stack([y, y], 1)
    beat, beats = .8, 16                                     # slow and dry: a brass wheel, a wooden case, no hall
    n = int(beat*beats*SR)
    x = np.zeros(n+SR)
    for q in range(beats):
        at, tock = q*beat+.02+(.012 if q % 2 else 0), q % 2
        hz = (1080, 2170, 3450, 5200) if tock else (1310, 2580, 4100, 6100)
        late(x, struck(r, int(.12*SR), SR, hz, (.5, .4, .3, .16), (.010, .007, .005, .003), .00025, .01), at, r.uniform(.9, 1.05))
        late(x, struck(r, int(.2*SR), SR, (168, 305, 540), (.6, .4, .2), (.035, .022, .014), .002, .02), at+.0008, .55)
        late(x, struck(r, int(.05*SR), SR, (2900, 4700), (.3, .2), (.004, .003), .0003, .05), at+.055, .22)     # the pallet lets go
    x[:SR] += x[n:]
    y = placed(r, np.tile(x[:n], 2), .10, .35, 3600)[n:]
    made['clock_study'] = y
    old = [l for l in (out/'sounds.txt').read_text('utf8').splitlines() if l.split() and l.split()[0] not in made] if (out/'sounds.txt').exists() else []
    for name, y in made.items():
        y = even(y)
        room_ = min(1., .97/np.abs(y).max())
        save(out/(name+'.wav'), y*room_)
        db, how = VOL[name]
        old.append(f'{name} {how} vol {10**(db/20)/room_:.3f}'.replace('  ', ' '))
        print(f'{name:12s} {len(y)/SR:5.2f} s  peak {np.abs(y).max():.2f}')
    (out/'sounds.txt').write_text('\n'.join(old)+'\n', 'utf8', newline='\n')


if __name__ == '__main__':
    main(sys.argv[1])
