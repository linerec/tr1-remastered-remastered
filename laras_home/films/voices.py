"""Where a voice of a film comes out:  python -B voices.py HOW IN.wav OUT.wav [ROUND.wav]

HOW: lift (a small loudspeaker over a door), shaft (the same from a hundred metres down), megaphone (far over the water, two house fronts
answer), marine (a ship's radio), telephone (a line, held to the ear), headset (foley.radio, with ROUND through the same microphone),
qualopec, tihocan (through a face of bronze, in a hall of stone: a large old one, a smaller quick one; _off: some way off in it). One ear in, one ear out, 44100 Hz.
A line is as long as its file, and the next one waits for it: so no room rings on longer than its shot has time for.
"""
import sys
import wave

import numpy as np
from scipy.signal import butter, fftconvolve, sosfilt

from foley import SR, env, heard, load, radio


def band(x, lo, hi, o=2): return sosfilt(butter(o, (lo, hi), 'band', fs=SR, output='sos'), x)
def low(x, hz, o=1): return sosfilt(butter(o, hz, fs=SR, output='sos'), x)
def press(x, much): return np.tanh(x/(np.abs(x).max()+1e-9)*much)
def tail(x, seconds): return np.r_[x, np.zeros(int(seconds*SR))]


def peak(x, hz, wide, gain): return x+gain*sosfilt(butter(1, (hz/wide, hz*wide), 'band', fs=SR, output='sos'), x)


def echoes(x, *at):
    y = x.copy()
    for t, g, hz in at:
        i = int(t*SR)
        y[i:] += low(x, hz)[:len(x)-i]*g
    return y


def hall(r, x, seconds, bright, wet, pre=.02):
    n = int(seconds*SR)
    h = low(r.standard_normal(n), bright)*np.exp(-6.9*np.arange(n)/n)
    h = np.r_[np.zeros(int(pre*SR)), h/np.sqrt((h**2).sum())]
    return x+wet*fftconvolve(x, h)[:len(x)]


def rung(x, hz, seconds):
    """What a hollow thing adds of its own: every mode is struck by the voice and dies in its own time."""
    y = np.zeros(len(x))
    for f, t, g in zip(hz, seconds, (1., .8, .65, .5, .4, .3)):
        n = int(t*6*SR)
        q = np.arange(n)/SR
        h = np.sin(2*np.pi*f*q)*np.exp(-q/t)
        y += g*fftconvolve(x, h/np.sqrt((h**2).sum()))[:len(x)]
    return y


def lift(r, x):
    x = tail(x, .28)
    y = press(peak(peak(band(x, 420, 5200), 1250, 1.25, 1.1), 2700, 1.2, .8), 1.5)
    return hall(r, y, .5, 4200, .16), -15


def shaft(r, x):
    x = tail(x, 2.4)
    y = press(peak(band(x, 380, 3200), 1250, 1.25, 1.2), 1.5)
    y = echoes(y, (.061, .20, 1500), (.128, .15, 1300), (.31, .26, 1100), (.62, .20, 900), (.93, .13, 700), (1.24, .08, 600))
    return low(hall(r, y, 2.8, 1300, .32, .05), 2100), -25


def megaphone(r, x):
    x = tail(x, .65)
    y = press(peak(band(x, 560, 3400), 1500, 1.3, 1.6), 2.8)
    y = low(y, 3000)
    return hall(r, echoes(y, (.33, .16, 1700), (.57, .10, 1300)), .6, 1600, .08), -18


def marine(r, x):
    y = press(band(np.r_[np.zeros(int(.11*SR)), x, np.zeros(int(.07*SR))], 340, 2800, 3), 3.4)*.7
    n = len(y)
    y = y+band(r.standard_normal(n), 500, 3000)*.045
    y[:350] += r.standard_normal(350)*np.exp(-np.arange(350)/50)*.5
    m = int(.21*SR)                                          # the other lets go of his key: the set hears nothing, and says so
    crash = band(r.standard_normal(m), 500, 4200)*.55*np.minimum(1, np.arange(m)[::-1]/300)
    return np.r_[y, crash, np.zeros(1500)], -13


def telephone(r, x):
    y = press(peak(band(tail(x, .08), 310, 3350, 3), 2100, 1.35, .5), 1.9)
    return y+band(r.standard_normal(len(y)), 320, 3200)*.006, -14


def headset(r, x, round_=None):
    y = radio(np.stack([x, x], 1))[:, 0]
    if round_ is not None:
        z = radio(np.resize(np.stack([round_, round_], 1), (len(y), 2)))[:len(y), 0]
        y = y+z*.16*np.minimum(1, np.minimum(np.arange(len(y)), np.arange(len(y))[::-1])/(.03*SR))
    return y, -13


def bronze(r, x, size, wet, much, off=False):
    x = tail(x, .16)
    hz = np.array((205., 412., 742., 1190., 1830., 2710.))/size
    y = peak(low(x, 5200), 330/size, 1.4, .5)
    y = y*.8/np.abs(y).max()
    z = rung(y, hz, np.array((.060, .046, .034, .024, .016, .010))*size)
    y = y+much*z*np.sqrt((y**2).mean()/(z**2).mean())
    i = int(.0013*size*SR)                                   # the hollow between mouth and face
    y[i:] += .35*y[:-i]
    if off:                                                  # ten paces away, not looking at us
        return hall(r, low(y, 2600), 1.2, 2300, .30, .045), -17
    return hall(r, y, .9, 2600, wet, .03), -13


def qualopec(r, x): return bronze(r, x, 1.22, .10, .50)
def tihocan(r, x): return bronze(r, x, .92, .08, .42)
def qualopec_off(r, x): return bronze(r, x, 1.22, .10, .50, True)
def tihocan_off(r, x): return bronze(r, x, .92, .08, .42, True)


HOW = {f.__name__: f for f in (lift, shaft, megaphone, marine, telephone, headset, qualopec, tihocan, qualopec_off, tihocan_off)}


def main(how, path, out, round_=None):
    x = load(path).mean(1)
    r = np.random.default_rng(sum(map(ord, how+path.replace('\\', '/').split('/')[-1])))
    y, level = HOW[how](r, x, load(round_).mean(1)) if round_ else HOW[how](r, x)
    e = 20*np.log10(env(heard(np.r_[y, np.zeros(SR//8)][:, None]), .125).max())
    y = y*10**((level-e)/20)
    y = y*min(1, .9/np.abs(y).max())
    n = min(len(y)//4, int(.16*SR) if how[:4] in ('qual', 'tiho', 'lift') else int(.5*SR) if how in ('shaft', 'megaphone') else 900)
    y[-n:] *= np.linspace(1, 0, n)
    with wave.open(out, 'wb') as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(SR)
        w.writeframes((y*32767).astype('<i2').tobytes())
    print(f'{how:10s} {out.replace(chr(92), "/").split("/")[-1]:34s} {len(x)/SR:5.2f} s -> {len(y)/SR:5.2f} s, peak {np.abs(y).max():.2f}')


if __name__ == '__main__':
    main(*sys.argv[1:])
