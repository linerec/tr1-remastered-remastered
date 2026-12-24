"""What the Lucky Tide, the launderette and the barber's sound like: chips that squeal, coppers, drums, water, scissors. Computed, and the
tunes are our own."""
import math

import numpy as np

from sound_kit import TAU, bp, bubbles, dust, ease, hp, in_room, lp, room, sound, struck
from sound_rooms import ring
from sound_short import SR, burst, late, thud, t_

CR = 16000                                                    # what a cabinet's little loudspeaker still gives


def pulse(f, n, duty=.5, sr=CR):
    """A square wave whose pitch may be a line."""
    p = np.cumsum(np.broadcast_to(np.asarray(f, float), (n,)))/sr
    return np.where(p % 1. < duty, 1., -1.)


def tri(f, n, sr=CR):
    p = np.cumsum(np.broadcast_to(np.asarray(f, float), (n,)))/sr
    return 2*np.abs(2*(p % 1.)-1)-1


def hiss(r, n, every):
    """A shift register's noise: one step every so many samples."""
    return np.repeat(np.sign(r.standard_normal(n//every+1)), every)[:n]


def speaker(x):
    return lp(hp(x, CR, 120), CR, 5200)


def note(semi):
    return 220.*2**(semi/12)


def blips(notes, each, tail=.05, duty=.5, k=1.):
    n = int(each*CR)
    out = np.zeros(int((len(notes)*each+tail)*CR))
    for i, m in enumerate(notes):
        q = np.arange(int((each+tail)*CR))/CR
        x = pulse(note(m), len(q), duty)*np.exp(-q/(each*1.6))
        out[i*n:i*n+len(q)] += x[:len(out)-i*n]
    return speaker(out*k)


@sound('cab_start', 1, level=-12, near=1, reach=22, bend=0., rate=CR)
def cab_start(r, i):
    return blips([3, 10, 15, 19, 22, 27], .075, .25, .25), CR


@sound('cab_shot', 2, level=-20, near=1, reach=14, bend=.0, rate=CR)
def cab_shot(r, i):
    n = int(.09*CR)
    t = np.linspace(0, 1, n)
    return speaker(pulse(1500*np.exp(-t*2.4)+160+40*i, n, .25)*(1-t)**1.4), CR


@sound('cab_hit', 3, level=-15, near=1, reach=18, bend=.0, rate=CR)
def cab_hit(r, i):
    n = int(.16*CR)
    t = np.linspace(0, 1, n)
    return speaker(hiss(r, n, 3+i)*(1-t)**2+.5*pulse(300*np.exp(-t*3), n)*(1-t)**2), CR


@sound('cab_boom', 2, level=-10, near=1, reach=24, bend=.0, rate=CR)
def cab_boom(r, i):
    n = int(.62*CR)
    t = np.linspace(0, 1, n)
    x = np.concatenate([hiss(r, n//3, 4), hiss(r, n//3, 8), hiss(r, n-2*(n//3), 14)])
    return speaker(x*(1-t)**1.6+.8*tri(110*np.exp(-t*2.2), n)*(1-t)), CR


@sound('cab_power', 1, level=-12, near=1, reach=20, bend=.0, rate=CR)
def cab_power(r, i):
    return blips([10, 14, 17, 22, 26, 29, 34], .045, .12, .5), CR


@sound('cab_life', 1, level=-11, near=1, reach=22, bend=.0, rate=CR)
def cab_life(r, i):
    return blips([15, 19, 22, 19, 22, 27, 31, 27, 34], .07, .3, .25), CR


@sound('cab_lose', 1, level=-10, near=1, reach=24, bend=.0, rate=CR)
def cab_lose(r, i):
    n = int(.95*CR)
    t = np.linspace(0, 1, n)
    f = 700*np.exp(-t*2.3)*(1+.12*np.sign(np.sin(TAU*13*t)))
    return speaker(pulse(f, n, .5)*(1-t)+.5*hiss(r, n, 7)*(1-t)**3), CR


@sound('cab_over', 1, level=-11, near=1, reach=24, bend=.0, rate=CR)
def cab_over(r, i):
    return blips([22, 19, 15, 17, 14, 10, 7, 3], .15, .5, .25), CR


@sound('cab_letter', 2, level=-19, near=1, reach=12, bend=.0, rate=CR)
def cab_letter(r, i):
    return blips([24+5*i], .045, .02), CR


@sound('cab_pearl', 2, level=-19, near=1, reach=12, bend=.0, rate=CR)
def cab_pearl(r, i):
    n = int(.055*CR)
    t = np.linspace(0, 1, n)
    return speaker(tri((520+1100*t) if i == 0 else (1600-900*t), n)*np.sin(np.pi*t)), CR


@sound('cab_tide', 1, level=-13, near=1, reach=22, bend=.0, rate=CR)
def cab_tide(r, i):
    n = int(.9*CR)
    t = np.linspace(0, 1, n)
    return speaker(tri(260+190*np.sin(TAU*t*2.), n)*np.sin(np.pi*t)+.35*hiss(r, n, 5)*np.sin(np.pi*t)**2), CR


@sound('cab_skid', 2, level=-15, near=1, reach=18, bend=.0, rate=CR)
def cab_skid(r, i):
    n = int(.42*CR)
    t = np.linspace(0, 1, n)
    return speaker((.6*pulse(1250+140*np.sin(TAU*31*t)+60*i, n, .5)+.7*hiss(r, n, 2))*np.minimum(1, t*20)*(1-t)**.7), CR


def _engine(k):
    f = 46*1.42**k

    @sound(f'cab_engine{k}', 1, level=-19, near=1, reach=16, bend=.0, rate=CR)
    def make(r, i):
        n = int(round(3.*f/4)/f*4*CR)                         # whole turns: it meets its own beginning
        t = np.arange(n)/CR
        x = pulse(f, n, .5)+.8*pulse(f*1.5, n, .3)+.5*pulse(f*.5, n, .5)*(1+.3*np.sin(TAU*f*.25*t))
        return lp(hp(x, CR, 50), CR, 900+320*k), CR


for _k in range(6):
    _engine(_k)


def tune(lead, bass, drums, bpm, duty=.25, swing=0., echo=.18):
    """lead, bass: (semitone or None, steps of a sixteenth). drums: a string, one letter a step."""
    step = 60/bpm/4
    total = len(drums)
    n = int(total*step*CR)
    out = np.zeros(n+CR)
    r = np.random.default_rng(7)

    def at(k):
        return int((k+(swing if k % 2 else 0))*step*CR)
    for part, wave, gain in ((lead, 'lead', .50), (bass, 'bass', .62)):
        k = 0
        for m, long in part:
            if m is not None:
                a, d = at(k), int(long*step*CR)
                q = np.arange(d)/CR
                f = note(m)*(1+(.006*np.sin(TAU*5.6*q)*np.minimum(1, q*5) if wave == 'lead' else 0))
                x = pulse(f, d, duty) if wave == 'lead' else tri(f, d)
                x = x*np.minimum(1, q*400)*np.exp(-q/(.42 if wave == 'lead' else .5))*np.minimum(1, (d/CR-q)*90)
                out[a:a+d] += gain*x
                if wave == 'lead':
                    b = a+int(3*step*CR)
                    out[b:b+d] += gain*echo*x[:max(0, len(out)-b)]
            k += long
        assert k == total, (wave, k, total)
    for k, c in enumerate(drums):
        if c == '.':
            continue
        d = int({'k': .11, 's': .13, 'h': .035}[c]*CR)
        q = np.linspace(0, 1, d)
        x = tri(150*np.exp(-q*3)+45, d)*(1-q)**2 if c == 'k' else hiss(r, d, 3 if c == 's' else 1)*(1-q)**(2 if c == 's' else 3)*(.5 if c == 's' else .22)
        out[at(k):at(k)+d] += x*.8
    out[:len(out)-n] += out[n:]*1.                            # what rings on rings into the beginning
    return speaker(out[:n])


@sound('tune_patrol', 1, level=-17, near=1, reach=16, bend=.0, rate=CR)
def tune_patrol(r, i):
    """To sea, in D minor and in a hurry."""
    a = [(5, 3), (5, 1), (8, 2), (5, 2), (12, 3), (10, 1), (8, 2), (7, 2)]
    b = [(5, 3), (5, 1), (8, 2), (12, 2), (15, 4), (13, 2), (12, 2)]
    c = [(13, 3), (12, 1), (13, 2), (17, 2), (15, 3), (13, 1), (12, 2), (8, 2)]
    d = [(10, 2), (12, 2), (10, 2), (7, 2), (5, 6), (None, 2)]
    low = []
    for m in (-19, -19, -23, -24, -19, -19, -23, -19):
        low += [(m, 2), (m+12, 1), (m, 1), (m, 2), (m+7, 2), (m, 2), (m+12, 1), (m, 1), (m+7, 2), (m+12, 2)]
    return tune(a+b+c+d+a+b+c+d, low, ('k..hs..hk.khs..h'*7+'k..hs..hs.sss.ss'), 132), CR


@sound('tune_kelp', 1, level=-18, near=1, reach=16, bend=.0, rate=CR)
def tune_kelp(r, i):
    """Weed, bubbles, something with too many arms."""
    a = [(3, 2), (10, 2), (15, 2), (14, 2), (10, 2), (7, 2), (3, 2), (5, 2)]
    b = [(6, 2), (10, 2), (13, 2), (15, 2), (13, 4), (10, 2), (8, 2)]
    c = [(8, 2), (12, 2), (15, 2), (17, 2), (15, 2), (12, 2), (8, 2), (7, 2)]
    d = [(5, 2), (7, 2), (8, 2), (11, 2), (10, 6), (None, 2)]
    low = []
    for m in (-21, -18, -16, -14, -21, -18, -16, -14):
        low += [(m, 4), (None, 2), (m, 2), (m+7, 4), (m+3, 2), (m+7, 2)]
    return tune(a+b+c+d+a+b+c+d, low, 'k...h...k.h.h...'*7+'k...h...k.h.hhhh', 108, .5, .16, .35), CR


# ---------------------------------------------------------------------------------------------------- coppers
@sound('penny_slot', 3, level=-15, near=1, reach=14, bend=.04)
def penny_slot(r, i):
    """A copper goes in and finds its way down from peg to peg."""
    x = np.zeros(int(.9*SR))
    at = .0
    for k in range(6):
        f = r.uniform(2100, 3300)
        x = late(x, ring(r, int(.1*SR), (f, f*1.6, f*2.7), .012, (1., .7, .4))+burst(r, int(.1*SR), 900, 4200, .002)*.5, at, .9-.09*k)
        at += r.uniform(.05, .09)
    return x, SR


@sound('penny_land', 4, level=-19, near=1, reach=10, bend=.06)
def penny_land(r, i):
    f = r.uniform(1700, 2700)
    n = int(.2*SR)
    return ring(r, n, (f, f*1.52, f*2.4, f*3.6), .030, (1., .8, .5, .3))+burst(r, n, 700, 3600, .003)*.7, SR


@sound('penny_win', 4, level=-13, near=1, reach=18, bend=.05)
def penny_win(r, i):
    """Over the edge and into the steel tray."""
    n = int(.6*SR)
    x = thud(r, n, 210, .02)*.4+struck(r, n, SR, (640, 1130, 1870, 2900), (.6, .7, .5, .4), (.05, .04, .03, .02), .0004, .2)*.7
    for k in range(4):
        f = r.uniform(2300, 3700)
        x = late(x, ring(r, int(.12*SR), (f, f*1.5, f*2.5), .02, (1., .7, .4)), .02+.07*k+.03*r.random(), .7*.6**k)
    return x[:n], SR


# ---------------------------------------------------------------------------------------------------- the launderette
@sound('wash_door', 2, level=-13, near=1, reach=16, bend=.03)
def wash_door(r, i):
    n = int(.5*SR)
    return late(burst(r, n, 300, 2400, .010)*.6+thud(r, n, 105, .035), struck(r, n//2, SR, (820, 1500, 2600), (.6, .6, .4), (.02, .015, .01), .0003, .1)*.5, .05)[:n], SR


@sound('wash_fill', 1, level=-17, near=1, reach=14, bend=.0, rate=22050)
def wash_fill(r, i):
    """Water let into a drum, slowly deeper."""
    sr = 22050
    n = int(4.*sr)
    t = np.linspace(0, 1, n)
    env = ease(np.clip(t*14, 0, 1))*ease(np.clip((1-t)*9, 0, 1))
    return (bp(r.standard_normal(n), sr, 700, 3400)*.45+bubbles(r, n, sr, 240, 260, 1100, .05, .5)[:n]*.8)*env, sr


def drum(r, sec, sr, beat, water, whirr):
    """Something turns, cloth falls over in it, water follows."""
    n = int(sec*sr)
    t = np.arange(n)/sr
    x = sum(a*np.sin(TAU*f*t+p) for f, a, p in ((50, .5, 0), (100, .7, 1), (whirr, .35, 2), (whirr*2, .2, 3)))
    f = np.fft.rfft(r.standard_normal(n))
    q = np.fft.rfftfreq(n, 1/sr)
    slosh = np.fft.irfft(f*np.exp(-((np.log2(np.maximum(q, 1)/620))/.9)**2), n)
    slosh /= np.abs(slosh).max()
    k = int(round(sec/beat))
    sway = .35+.65*np.maximum(0, np.sin(TAU*k/sec*t))**2
    x = x*.5+slosh*sway*water*2.2
    for j in range(k):
        d = int(.16*sr)
        a = int((j+.3)*n/k)
        b = np.arange(d)/sr
        x[a:a+d] += (np.sin(TAU*64*b)*np.exp(-b/.05)*1.3+bp(r.standard_normal(d), sr, 200, 900)*np.exp(-b/.03)*.4)[:len(x)-a]*r.uniform(.7, 1.)
    return x


@sound('wash_turn', 1, level=-19, near=1, reach=14, bend=.0, rate=16000)
def wash_turn(r, i):
    return drum(r, 8., 16000, 1.0, .5, 148), 16000


@sound('wash_spin', 1, level=-14, near=1, reach=20, bend=.0, rate=16000)
def wash_spin(r, i):
    """It takes a run, it holds its breath, it lets go."""
    sr = 16000
    n = int(6.4*sr)
    t = np.arange(n)/sr
    u = np.where(t < 3, ease(np.clip(t/3, 0, 1)), 1-.75*ease(np.clip((t-4.4)/2., 0, 1)))
    f = 60+330*u
    p = TAU*np.cumsum(f)/sr
    x = np.sin(p)*.6+np.sin(2*p)*.4+np.sin(3.02*p)*.2+bp(r.standard_normal(n), sr, 300, 2600)*.35*u+np.sin(TAU*np.cumsum(f/6)/sr)*.5
    return x*np.minimum(1, t*3)*np.clip((6.4-t)/.7, 0, 1), sr


@sound('wash_done', 1, level=-13, near=1, reach=20, bend=.0, rate=22050)
def wash_done(r, i):
    x = np.zeros(int(1.6*22050))
    for k in range(3):
        d = int(.24*22050)
        q = np.arange(d)/22050
        x[int(k*.45*22050):int(k*.45*22050)+d] = np.sin(TAU*1975*q)*np.minimum(1, q*200)*np.minimum(1, (.24-q)*100)
    return x+0*r.random(), 22050


@sound('wash_find', 2, level=-17, near=1, reach=12, bend=.04)
def wash_find(r, i):
    """A hand goes round an empty drum."""
    n = int(1.1*SR)
    t = t_(n)
    x = bp(dust(r, n, SR, 1500*np.exp(-((t-.4)/.25)**2)+30, 1., 2.), SR, 500, 3600)*1.6
    return late(x, struck(r, n//2, SR, (420, 760, 1310), (.5, .6, .4), (.08, .06, .04), .0004, .2)*.5, .3+.1*i)[:n], SR


# ---------------------------------------------------------------------------------------------------- the barber's
@sound('barber_snip', 6, level=-18, near=1, reach=12, bend=.05)
def barber_snip(r, i):
    """Two blades, three or four times, some of them in the air."""
    x = np.zeros(int(.95*SR))
    at = 0.
    for k in range(3+i % 3):
        n = int(.09*SR)
        t = t_(n)
        slide = hp(r.standard_normal(n), SR, 4200)*np.minimum(1, t/.035)*np.exp(-np.maximum(0, t-.035)/.006)*.5
        f = r.uniform(4300, 5400)
        x = late(x, slide+late(np.zeros(n), ring(r, int(.05*SR), (f, f*1.43, f*2.1), .010, (1., .6, .4))*.5, .036)[:n], at, r.uniform(.7, 1.))
        at += r.uniform(.13, .22)
    return x, SR


@sound('barber_buzz', 1, level=-19, near=1, reach=14, bend=.0, rate=22050)
def barber_buzz(r, i):
    """Clippers: the mains at work."""
    sr = 22050
    n = int(2.6*sr)
    t = np.arange(n)/sr
    x = np.sign(np.sin(TAU*100*t))*.5+np.sin(TAU*100*t)+.4*np.sin(TAU*300*t+1)+hp(r.standard_normal(n), sr, 2600)*.18
    return bp(x, sr, 90, 5200)*np.minimum(1, t*30)*np.clip((2.6-t)/.08, 0, 1)*(1+.15*np.sin(TAU*1.7*t)), sr


@sound('barber_cape', 2, level=-16, near=1, reach=14, bend=.03)
def barber_cape(r, i):
    """A cloth shaken out once."""
    n = int(.8*SR)
    t = t_(n)
    env = np.exp(-((t-.16)/.07)**2)+.8*np.exp(-((t-.42)/.10)**2)
    return bp(r.standard_normal(n), SR, 250, 3200)*env+thud(r, n, 90, .03)*.3, SR


@sound('barber_chair', 1, level=-15, near=1, reach=16, bend=.0)
def barber_chair(r, i):
    """The lever: up, up, up, in oil."""
    x = np.zeros(int(2.*SR))
    for k in range(3):
        n = int(.45*SR)
        t = t_(n)
        x = late(x, bp(r.standard_normal(n), SR, 300, 1500)*np.sin(np.pi*np.clip(t/.32, 0, 1))*.35+thud(r, n, 82, .03)*.7+struck(r, n, SR, (540, 980, 1700), (.5, .5, .3), (.03, .02, .015), .0004, .2)*.35, .04+.6*k)
    return x, SR


@sound('barber_spray', 2, level=-20, near=1, reach=10, bend=.04)
def barber_spray(r, i):
    x = np.zeros(int(.7*SR))
    for k in range(2):
        n = int(.2*SR)
        t = t_(n)
        x = late(x, hp(r.standard_normal(n), SR, 3000)*np.exp(-((t-.06)/.035)**2), .02+.3*k)
    return x, SR


assert math and in_room and room
