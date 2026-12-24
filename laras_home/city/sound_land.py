"""The country between Lara's gate and Kingsmere (src/city_sound_land.inl): larks, rooks, sheep, hedge, barley, brook, bell and
tractor, and what her soles make of plough, straw, sand and the roof of a car. Everything is computed, see sound_kit.py."""
import math

import numpy as np

from sound_kit import (TAU, VOWEL, away, bp, bubbles, cycles, damp, drift, dust, ease, engine, high, hp, hump, in_room, low, lp, put, room, shape, sound, struck,
                       sweep, tract)
from sound_long import rows, unit
from sound_short import SR, bell, burst, cry, foot, late, t_, thud


# ------------------------------------------------------------------------------------------------- birds that sing
def syllable(r, sr):
    """One figure of a lark: a function that returns it, a little different every time."""
    kind = r.integers(5)
    f = r.uniform(2300, 5600)
    d = r.uniform(.035, .11)
    if kind == 0:                                           # a whistle that falls or rises
        g = f*r.choice((.62, .78, 1.3, 1.5))
        way = ((0, f, 0), (.008, f, .9), (d*.6, g, 1), (d, g, 0))
    elif kind == 1:                                         # a chirp both ways
        g = f*r.uniform(1.25, 1.6)
        way = ((0, f, 0), (d*.4, g, 1), (d*.8, f*.9, .8), (d, f*.8, 0))
    elif kind == 2:                                         # a tick
        d = r.uniform(.014, .024)
        way = ((0, f*1.3, 0), (d*.3, f*1.15, 1), (d, f*.8, 0))
    elif kind == 3:                                         # a buzz
        return lambda: cry(r, sr, ((0, f*.9, 0), (.01, f*.95, .8), (d*.8, f, .9), (d, f, 0)), (4200, 1.4), (1, .12), .9, r.uniform(85, 170), .02), d
    else:                                                   # a trill in one breath
        return lambda: cry(r, sr, ((0, f, 0), (.01, f, .8), (d, f*1.02, .8), (d+.01, f, 0)), (4200, 1.4), (1, .08), 0, 40, .005, vib=r.uniform(.05, .12)), d+.01
    return lambda: cry(r, sr, way, (4200, 1.5), (1, .08), 0, 40, .004), d


@sound('lark', 2, level=-12, near=30, reach=460, bend=.03, rate=22050, loop=True)
def lark(r, i):
    """Without a breath, for as long as it stays up there: each figure some times over, then the next."""
    sr = 22050
    n = int(38*sr)
    x = np.zeros(n)
    t = 0.
    while t < 37.9:
        make, d = syllable(r, sr)
        gap = r.uniform(.012, .05)
        for _ in range(int(r.choice((2, 3, 4, 5, 7, 10), p=(.2, .25, .22, .15, .12, .06)))):
            s = make()
            put(x, s/(np.abs(s).max()+1e-9), t*sr, r.uniform(.5, 1.))
            t += d+gap
        t += r.uniform(0, .05)
    return unit(shape(x, sr, lambda f: high(f, 1500, 1)*low(f, 7000, 1))), sr


@sound('yellowhammer', 3, level=-9, near=5, reach=150, bend=.05, rate=44100)
def yellowhammer(r, i):
    """A little bit of bread and no cheese. The last word is the one that carries."""
    sr = 44100
    x, t = np.zeros(100), .01
    f = r.uniform(5300, 5900)
    k = int(r.integers(6, 10))
    for j in range(k):
        s = cry(r, sr, ((0, f*1.12, 0), (.012, f*1.16, .9), (.030, f*.86, .8), (.05, f*.90, .5), (.06, f*.86, 0)), (5600, 1.), (1, .05), 0, 40, .004)
        x = late(x, s, t, .35+.65*j/k, sr)
        t += .098
    if i != 1:
        x = late(x, cry(r, sr, ((0, f*1.2, 0), (.02, f*1.2, .8), (.11, f*1.19, .6), (.13, f*1.18, 0)), (5600, 1.), (1, .04), 0, 40, .003), t, .8, sr)
        t += .15
    return late(x, cry(r, sr, ((0, f*.84, 0), (.03, f*.85, 1), (.45, f*.83, .8), (.62, f*.82, 0)), (5600, 1.), (1, .05), .12, 160, .004), t+.03, 1.1, sr), sr


@sound('chaffinch', 4, level=-6, near=5, reach=200, bend=.05, rate=44100)
def chaffinch(r, i):
    """Runs up like a bowler, down the scale, and lets go."""
    sr = 44100
    x, t = np.zeros(100), .01
    b = r.uniform(.94, 1.06)
    for f, d, gap, k in ((5200, .055, .045, 4), (4300, .05, .038, 5), (3500, .045, .03, 4)):
        for j in range(k):
            x = late(x, cry(r, sr, ((0, f*b*1.25, 0), (.01, f*b*1.3, .8), (d*.7, f*b*.8, 1), (d, f*b*.75, 0)), (4000, 1.2), (1, .08), 0, 40, .004), t, r.uniform(.7, 1), sr)
            t += d+gap
    x = late(x, cry(r, sr, ((0, 3000*b, 0), (.015, 5400*b, 1), (.06, 2700*b, .9), (.09, 4700*b, 1), (.15, 2900*b, .8), (.17, 2800*b, 0)), (3800, 1.2), (1, .1), 0, 40, .01), t+.01, 1.2, sr)
    return x, sr


@sound('cuckoo', 3, level=-4, near=10, reach=520, bend=.03, rate=16000)
def cuckoo(r, i):
    """In April he opens his bill; in June the third is a fourth, and he stammers."""
    sr = 16000
    f, down = (690, 1.20) if i < 2 else (665, 1.32)
    x, t = np.zeros(100), .02
    for k in range((7, 11, 6)[i]):
        for p, d, a in ((f, .13, 1.), (f/down, .21, .85)) if not (i == 2 and k % 3 == 1) else ((f, .10, .8), (f, .13, 1.), (f/down, .2, .85)):
            x = late(x, cry(r, sr, ((0, p*.96, 0), (.03, p*1.01, a), (d*.7, p, a), (d, p*.96, 0)), (700, .8), (1, .06, .02), 0, 20, .03), t, 1, sr)
            t += d+.085
        t += r.uniform(.68, .80)
    return in_room(x, room(r, sr, 1.1, 1500, .03), 1, .35), sr


@sound('swallow', 5, level=-13, near=4, reach=70, bend=.07, rate=44100)
def swallow(r, i):
    """On the ridge of the barn: gossip, and a rattle at the end of it."""
    sr = 44100
    x, t = np.zeros(100), .01
    for k in range(int(r.integers(9, 18))):
        f, d = r.uniform(3000, 6400), r.uniform(.03, .08)
        x = late(x, cry(r, sr, ((0, f, 0), (d*.3, f*r.uniform(.8, 1.35), 1), (d, f*r.uniform(.7, 1.2), 0)), (4500, 1.), (1, .2), r.choice((0, 0, .5)), 150, .02), t, r.uniform(.4, 1), sr)
        t += d+r.uniform(.01, .06)
    if i % 2 == 0:
        x = late(x, cry(r, sr, ((0, 2900, 0), (.05, 3000, .7), (.4, 3100, .9), (.45, 3500, 0)), (3200, .8), (1, .5, .3), .95, 34, .2), t, .8, sr)
    return x, sr


# ------------------------------------------------------------------------------------------------- birds that do not
def wear(n, left=.35):
    """No throat holds a note as an organ does: it opens, gives, and runs out."""
    j = np.arange(n)/n
    return ease(j/.12)*(1-(1-left)*j**1.4)*ease((1-j)/.25)


CAW = (1, .95, 1, .9, .95, .8, .75, .6, .5, .4, .3, .2)


@sound('rook', 9, level=-5, near=8, reach=420, bend=.07, rate=22050)
def rook(r, i):
    """Flatter and hoarser than a crow, and never alone with his opinion."""
    x, t = np.zeros(100), .02
    f = r.uniform(235, 300)
    for k in range(int(r.integers(1, 4))):
        d = r.uniform(.30, .48)
        s = cry(r, SR, ((0, f*.9, 0), (.03, f*1.02, 1), (d*.75, f*.99, .9), (d, f*.86, 0)), (1150, .8), CAW, .62, r.uniform(42, 60), .85)
        x = late(x, np.tanh(s*1.5)*wear(len(s)), t, r.uniform(.75, 1))
        t += d+r.uniform(.22, .6)
    return x, SR


@sound('jackdaw', 6, level=-6, near=6, reach=260, bend=.08, rate=22050)
def jackdaw(r, i):
    """Says its name, from the belfry."""
    x, t = np.zeros(100), .01
    for k in range(int(r.integers(1, 5))):
        f, d = r.uniform(620, 760), r.uniform(.08, .13)
        s = cry(r, SR, ((0, f*.8, 0), (.010, f*1.45, 1), (d*.45, f*1.25, .8), (d, f*.8, 0)), (1700, .8), (1, 1, .8, .6, .45, .3, .2), .25, 95, .35)
        x = late(x, np.tanh(s*1.6), t, r.uniform(.6, 1))
        t += d+r.uniform(.14, .5)
    return x, SR


@sound('rookery', level=-9, near=25, reach=420, rate=22050, loop=True)
def rookery(r, i):
    """A parliament of sixty, all speaking to the same motion."""
    n = int(24*SR)
    x = np.zeros(n)

    def one():
        f, d = r.uniform(225, 320), r.uniform(.22, .5)
        s = cry(r, SR, ((0, f*.9, 0), (.03, f*1.03, 1), (d*.75, f, .9), (d, f*.86, 0)), (r.uniform(1000, 1350), .8), CAW, .6, r.uniform(42, 66), .8)
        return away(np.tanh(s*1.5)*wear(len(s)), SR, r.uniform(15, 70))
    birds = [one() for _ in range(40)]
    rows(r, x, lambda: birds[int(r.integers(40))], 420, .05, 1.)

    def jack():
        f = r.uniform(620, 760)
        return away(np.tanh(1.6*cry(r, SR, ((0, f*.8, 0), (.01, f*1.45, 1), (.05, f*1.25, .8), (.1, f*.8, 0)), (1700, .8), (1, 1, .8, .6, .4), .25, 95, .35)), SR, 40)
    rows(r, x, jack, 22, .1, .5)
    return unit(x), SR


@sound('pheasant', 3, level=0, near=6, reach=360, bend=.05, rate=22050)
def pheasant(r, i):
    """Two words like a gate, and then he shakes himself."""
    b = r.uniform(.93, 1.07)
    x = np.zeros(int(1.5*SR))
    for at, f, d, a in ((.02, 760*b, .20, 1.), (.27, 690*b, .15, .85)):
        s = cry(r, SR, ((0, f*.8, 0), (.015, f*1.2, 1), (d*.6, f, .9), (d, f*.7, 0)), (1500, .9), (1, 1, .9, .8, .6, .5, .3, .2), .45, 70, .45)
        x = late(x, np.tanh(s*2), at, a)[:len(x)]
    for k in range(13):                                     # the wings, a tenth of a second behind it
        x = late(x, burst(r, 1500, 90, 700, .012, .004)*1.3+thud(r, 1500, 74, .014)*.5, .50+k*.043, math.sin(math.pi*(k+1)/14))[:len(x)]
    return x, SR


@sound('cockerel', 4, level=-1, near=6, reach=360, bend=.05, rate=22050)
def cockerel(r, i):
    b = (1., .9, 1.06, .95)[i]*r.uniform(.98, 1.02)
    way = ((0, 420*b, 0), (.03, 560*b, .8), (.18, 580*b, .7), (.21, 520*b, .15), (.25, 700*b, .8), (.38, 720*b, .7), (.41, 640*b, .2), (.46, 880*b, 1.), (.85, 940*b, 1.), (.95, 820*b, .7),
           (1.10, 740*b, .85), (1.75, 640*b, .6), (2.05, 470*b, 0))
    return np.tanh(1.5*cry(r, SR, way, (1500, 1.), (1, .95, .9, .75, .6, .4, .25, .15), .14, 34, .10)), SR


@sound('hens', 5, level=-15, near=3, reach=60, bend=.08, rate=22050)
def hens(r, i):
    """Yard talk. Now and then one has something to announce."""
    x, t = np.zeros(100), .01
    for k in range(int(r.integers(4, 11))):
        f, d = r.uniform(330, 470), r.uniform(.05, .10)
        x = late(x, cry(r, SR, ((0, f, 0), (.01, f*1.2, 1), (d, f*.8, 0)), (900, .9), (1, .9, .8, .5, .3), .3, 60, .25), t, r.uniform(.3, 1))
        t += d+r.uniform(.06, .5)
    if i == 4:
        x = late(x, cry(r, SR, ((0, 420, 0), (.05, 520, .7), (.35, 760, 1), (.5, 560, 0)), (1200, .9), (1, 1, .9, .6, .4, .2), .2, 45, .2), t, 1.5)
    return x, SR


# ------------------------------------------------------------------------------------------------- beasts
def throat(r, way, mouth, size=1., loud=.5, breath=.02):
    """One breath of a beast. way: (seconds, hertz, loudness), mouth: (seconds, vowel); both are gone along without a stop."""
    t0, f0, a0 = np.array(way, float).T
    n = int(t0[-1]*SR)
    t = t_(n)
    f = lp(np.r_[np.full(800, f0[0]), np.interp(t, t0, f0)], SR, 25, 1)[800:]*(1+.012*drift(r, n, SR, 8.))
    a = lp(np.interp(t, t0, a0), SR, 40, 1)
    F = np.stack([np.interp(t, [q[0] for q in mouth], [VOWEL[q[1]][k] for q in mouth]) for k in range(4)], -1)/size
    k = np.cumsum(f/SR) % 1
    o, b = .46-.12*loud, .17-.07*loud
    flow = np.where(k < o, .5-.5*np.cos(math.pi*k/o), np.where(k < o+b, np.cos(math.pi/2*(k-o)/b), 0.))
    src = lp(np.diff(flow, prepend=0.)*SR/f0.mean()*.16+r.standard_normal(n)*flow*breath, SR, 4600+4200*loud, 1)
    y = tract(src*a, np.zeros(n), F, np.array((80., 100., 150., 240.)), float(SR), np.full(n, 4000.))
    return hp(np.fft.irfft(np.fft.rfft(y)*(1+(np.minimum(np.fft.rfftfreq(n, 1/SR), 6500)/1500)**2.), n), SR, 60)


def bleat(r, f, d, size, shake, mouth='E'):
    """A throat that opens on a hum, and the shiver that makes it a sheep."""
    x = throat(r, ((0, f*.92, 0), (.05, f*.95, .5), (.14, f*1.05, 1), (d*.6, f*1.02, .9), (d, f*.84, .35), (d+.06, f*.8, 0)), ((0, 'm'), (.06, 'm'), (.16, mouth), (d, mouth)), size, .6, .05)
    t = t_(len(x))
    ph = TAU*np.cumsum(shake*(1-.15*t/d)*(1+.05*drift(r, len(x), SR, 3.)))/SR
    return x*(1-.62*(.5+.5*np.sin(ph))*ease((t-.10)/.10))


@sound('sheep', 9, level=-2, near=5, reach=300, bend=.05, rate=22050)
def sheep(r, i):
    """Nine ewes with something to say, none of them anything new."""
    x = bleat(r, r.uniform(150, 215), r.uniform(.65, 1.35), r.uniform(.98, 1.12), r.uniform(7.5, 9.5), 'EEEe@EAEe'[i])
    if i % 4 == 3:
        x = late(x, bleat(r, r.uniform(160, 200), .6, 1.05, 8.5), len(x)/SR+.35, .8)
    return x, SR


@sound('lamb', 5, level=-3, near=5, reach=260, bend=.06, rate=22050)
def lamb(r, i):
    return bleat(r, r.uniform(330, 430), r.uniform(.45, .8), .70, r.uniform(9.5, 12), 'eEeEe'[i]), SR


@sound('cow', 5, level=0, near=8, reach=420, bend=.05, rate=16000)
def cow(r, i):
    f, d = r.uniform(88, 118), r.uniform(1.3, 2.3)
    high_ = r.uniform(1.25, 1.55)
    x = throat(r, ((0, f*.88, 0), (.15, f*.9, .45), (.35*d, f, .6), (.55*d, f*high_, 1), (.8*d, f*high_*.96, .85), (d, f*.9, .3), (d+.12, f*.84, 0)),
               ((0, 'm'), (.25*d, 'm'), (.45*d, 'u'), (.62*d, 'O'), (d, 'u')), 1.55, .5, .04)
    t = t_(len(x))
    return x*(1+.22*np.sin(TAU*27*t)*ease((t-.45*d)/.2)), SR


@sound('fox', 4, level=1, near=8, reach=460, bend=.05, rate=22050)
def fox(r, i):
    """Three hoarse barks across the valley, a pause for the answer, three more."""
    x, t = np.zeros(100), .02
    f = r.uniform(430, 520)
    for k in range(3 if i % 2 else 4):
        d = r.uniform(.11, .15)
        s = cry(r, SR, ((0, f*.8, 0), (.02, f*1.7, 1), (d*.5, f*1.5, .9), (d, f*.8, 0)), (1100, .9), (1, 1, .8, .6, .5, .3, .2), .4, 60, .8)
        x = late(x, np.tanh(s*2)*wear(len(s), .2), t, 1-.1*k)
        t += d+r.uniform(.22, .30)
    return x, SR


@sound('vixen', 2, level=3, near=8, reach=620, bend=.05, rate=22050)
def vixen(r, i):
    """January nights. The police are rung up about it every year."""
    d = (1.05, .8)[i]
    x = cry(r, SR, ((0, 560, 0), (.06, 880, 1), (d*.4, 1010, 1), (d*.8, 830, .8), (d, 600, 0)), (1700, .9), (1, 1, 1, .8, .7, .5, .4, .25), .55, r.uniform(68, 82), .9)
    return np.tanh(x*2.2)*wear(len(x), .3), SR


@sound('hoppers', level=-19, loop=True)
def hoppers(r, i):
    """Grasshoppers in the hay: each winds its watch for two seconds, louder and louder, and waits."""
    n = int(22*SR)
    x = np.zeros(n)

    def one():
        d, rate = r.uniform(1.0, 2.6), r.uniform(15, 24)
        m = int(d*SR)
        t = t_(m)
        k = (t*rate) % 1
        f = r.uniform(6500, 9500)
        return shape(r.standard_normal(m), SR, lambda q: hump(q, f, .30))*np.maximum(0, np.sin(math.pi*k))**1.6*ease(t/d)*ease((d-t)/.06)
    rows(r, x, one, 70, .06, 1.)
    return unit(x), SR


@sound('crickets', level=-16, loop=True)
def crickets(r, i):
    """After sunset in August, from the bank: a hundred small gates, all well oiled."""
    n = int(24*SR)
    x = np.zeros(n)
    for _ in range(26):
        f, a, gap, k = r.uniform(4350, 5150), .06*(1/.06)**r.random(), r.uniform(.28, .62), int(r.integers(3, 5))
        t, end = r.uniform(0, 24), r.uniform(4, 14)
        m = int(.021*SR)
        s = np.sin(TAU*f*t_(m))*np.sin(math.pi*np.arange(m)/m)
        chirp = np.zeros(int(k*.034*SR))
        for j in range(k):
            chirp[int(j*.034*SR):int(j*.034*SR)+m] += s*(.6+.4*j/k)
        u = 0.
        while u < end:
            put(x, chirp, (t+u)*SR, a*r.uniform(.8, 1.))
            u += gap*r.uniform(.96, 1.05)
    return unit(x), SR


@sound('bees', level=-19, near=2, reach=16, rate=22050, loop=True)
def bees(r, i):
    """May blossom, and everybody on piece rates."""
    n = int(16*SR)
    x = np.zeros(n)

    def one():
        d, f = r.uniform(.8, 2.6), r.uniform(195, 260)
        m = int(d*SR)
        t = t_(m)
        u = (t-d*r.uniform(.3, .7))/(d*.25)
        p = TAU*np.cumsum(f*(1-.05*np.tanh(u))*(1+.01*np.sin(TAU*3.1*t)))/SR
        return sum(a*np.sin(k*p+k) for k, a in enumerate((1, .7, .5, .35, .22, .12), 1))*np.exp(-u*u)*(1+.2*lp(r.standard_normal(m), SR, 30)*8)
    rows(r, x, one, 34, .1, 1.)
    return unit(x), SR


# ------------------------------------------------------------------------------------------------- wind has something to say
@sound('bed_barley', level=-14, loop=True)
def bed_barley(r, i):
    """Two hundred ears to the square yard, each with its beard: dry, high, and it comes in waves."""
    n = int(26*SR)
    g = np.clip(1+.4*drift(r, n, SR, .28)+.16*drift(r, n, SR, 1.1), .35, 2.4)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 5600, .95)+.18*hump(f, 1500, .8)))
    fine = unit(shape(dust(r, n, SR, 5200*g, 1, 3.5), SR, lambda f: hump(f, 7000, .7)))
    return x*g**1.5*.75+fine*.75, SR


@sound('bed_twigs', level=-20, loop=True)
def bed_twigs(r, i):
    """Thorn and ash without a leaf: the wind goes through them and whistles a little between its teeth."""
    n = int(26*SR)
    g = np.clip(1+.36*drift(r, n, SR, .3)+.16*drift(r, n, SR, 1.3), .42, 2.2)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 900, 1.2)+.3*hump(f, 2600, .8)))*g**1.6*.8
    for _ in range(9):                                      # each branch a note, and the note goes with the gust
        f = r.uniform(420, 1700)*g**.35
        y = sweep(np.r_[r.standard_normal(n)], SR, f, 16., 1)
        x += unit(y)*g**2.2*.13
    tick = unit(shape(dust(r, n, SR, 9*g**2, 1, 2), SR, lambda f: hump(f, 1900, .9)))
    return x+tick*.12, SR


@sound('surf_far', level=-9, near=40, reach=1500, rate=16000, loop=True)
def surf_far(r, i):
    """The sea from the next parish: no wave has a name any more, only the shingle breathes."""
    n = int(34*SR)
    g = np.clip(1+.30*drift(r, n, SR, .11)+.14*drift(r, n, SR, .4), .4, 2)
    x = unit(shape(r.standard_normal(n), SR, lambda f: f**-.5*low(f, 700, 1)*high(f, 55, 2)))*g
    y = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 1100, 1.)))*np.clip(1+.6*drift(r, n, SR, .13), .1, 3)**1.5
    return x+.28*y, SR


@sound('brook', level=-9, near=3, reach=75, loop=True)
def brook(r, i):
    """The Wend over its stones: little of it is noise, nearly all of it is bubbles."""
    n = int(22*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 700, 1.)+.4*hump(f, 2400, .9)))*(1+.15*drift(r, n, SR, 1.2))*.28
    for rate, a, b, amp in ((240, 420, 1500, 1.), (420, 1000, 4200, .55), (22, 170, 420, 1.5)):
        q = bubbles(r, n, SR, rate*np.clip(1+.6*drift(r, n, SR, .8), .1, 3), a, b, .09)
        q[:len(q)-n] += q[n:]
        x = x+unit(q[:n])*amp*.5
    return x, SR


@sound('weir', level=-5, near=4, reach=150, loop=True)
def weir(r, i):
    """Where the brook drops: the same water, all at once."""
    n = int(18*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 480, 1.4)+.45*hump(f, 2200, 1.2)))*(1+.12*drift(r, n, SR, 2.))
    b = bubbles(r, n, SR, 420, 260, 1900, .06)
    b[:len(b)-n] += b[n:]
    return x*.8+unit(b[:n])*.4, SR


@sound('mill_wheel', level=-4, near=5, reach=130, loop=True)
def mill_wheel(r, i):
    """Twelve floats to the turn, twelve seconds to it, and one bearing that has asked for grease since the war."""
    sec = 24
    n = int(sec*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 600, 1.3)+.3*hump(f, 2600, 1.)))*.30
    for k in range(sec):
        m = int(.9*SR)
        t = t_(m)
        s = unit(bp(r.standard_normal(m), SR, 260, 3400, 1))*ease(t/.07)*np.exp(-np.maximum(t-.07, 0)/.21)
        put(x, s, (k+r.uniform(-.04, .04))*SR, r.uniform(.7, 1.1))
        put(x, thud(r, int(.4*SR), r.uniform(60, 76), .06), (k+.03)*SR, 1.3)
    for k in range(2):                                      # wood on iron, once a turn
        m = int(1.3*SR)
        t = t_(m)
        f = 210+75*np.sin(math.pi*t/1.3)+18*np.sin(TAU*2.7*t)
        s = np.sign(np.sin(TAU*np.cumsum(f)/SR))*np.sin(math.pi*t/1.3)**2
        put(x, unit(bp(s, SR, 380, 2400))*np.sin(math.pi*t/1.3)**2, (k*12+3.3)*SR, .5)
    return x, SR


# ------------------------------------------------------------------------------------------------- the farm at work
@sound('tractor', level=3, near=8, reach=620, loop=True, tone=True, rate=22050)
def tractor(r, i):
    """Three cylinders at two thirds of what they can do, and the plough holds on to all of them."""
    return engine(r, 22050, 1700, 5, 3, .55, (52, 118, 240), .07, 760, .12, 1.), 22050, cycles(1700, 5)


@sound('plane', level=0, near=60, reach=2600, loop=True, tone=True, rate=16000)
def plane(r, i):
    """Four cylinders and a propeller, going to look at the sea and back."""
    x = engine(r, 16000, 2350, 5, 4, 0, (82, 160, 330), .04, 620, .10, 1.)
    n = len(x)
    return x*(1+.10*np.sin(TAU*3*np.arange(n)/n)), 16000, cycles(2350, 5)


@sound('milker', level=-10, near=4, reach=110, loop=True, rate=22050)
def milker(r, i):
    """Six in the morning and five in the afternoon: the pump, and the pulsators keeping time for it."""
    n = int(16*SR)
    t = np.arange(n)/SR
    x = sum(a*np.sin(TAU*round(f*16)/16*t+k) for k, (f, a) in enumerate(((24.2, 1.), (48.4, .9), (100, .55), (145.2, .5), (200, .35), (290, .25))))*.35
    x += unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 380, 1.1)))*.25
    for k in range(32):
        m = int(.2*SR)
        s = burst(r, m, 700, 4200, .022, .003)+burst(r, m, 250, 900, .04, .004)*.8
        put(x, s, k*.5*SR, .9 if k % 2 else .6)
    return x, SR


@sound('scarer', 3, level=6, near=60, reach=1500, bend=.05, rate=16000)
def scarer(r, i):
    """A gas gun in the barley. The rooks have stopped counting; walkers have not."""
    sr = 16000
    n = int(3.6*sr)
    x = burst(r, n, 45, 900, .030, .001, sr)*1.6+burst(r, n, 300, 3000, .010, .0005, sr)*.6+thud(r, n, 54, .09, sr=sr)
    e = np.zeros(n)
    for at, g in ((.62, .20), (.95, .15), (1.5, .10), (2.1, .05)):          # the downs give it back
        e = late(e, lp(burst(r, int(1.2*sr), 60, 600, .16, .06, sr), sr, 700, 1), at*r.uniform(.85, 1.15), g, sr)[:n]
    x = x+e
    if i == 1:
        x = late(x, x[:int(2.6*sr)], .8, .9, sr)
    return away(x, sr, 60), sr


@sound('bell_church', 1, level=3, near=25, reach=1500, bend=0, rate=16000, fine=True)
def bell_church(r, i):
    """St Aldhelm's tenor: eleven hundredweight, cast in 1764, and a shade quicker than the minster."""
    x = bell(r, 392., 3.4, 7.5, 16000, .0006, .22)
    return in_room(x, room(r, 16000, .8, 2400, .015), 1, .12), 16000


@sound('creak', 4, level=-14, near=3, reach=50, bend=.08)
def creak(r, i):
    """A barn door that nobody has shut."""
    d = r.uniform(.6, 1.4)
    n = int(d*SR)
    t = t_(n)
    f = r.uniform(120, 260)*(1+.5*np.sin(math.pi*t/d)*r.choice((-1, 1)))+9*np.sin(TAU*5*t)
    s = np.diff(np.floor(np.cumsum(np.maximum(f, 20))/SR), prepend=0)*r.uniform(.6, 1.2, n)
    x = struck(r, 1600, SR, (310, 540, 860, 1350, 2100), (.7, 1, .8, .6, .3), (.010, .012, .008, .006, .004), .0004, .2)
    y = np.convolve(s, x)[:n]*np.sin(math.pi*t/d)**.7
    return late(y, thud(r, int(.4*SR), 82, .05)+burst(r, int(.4*SR), 150, 1100, .03)*.8, d-.02, .6 if i % 2 else 0.), SR


# ------------------------------------------------------------------------------------------------- what is underfoot out there
@sound('step_mud', 6, level=-10, near=2, reach=24, bend=.08)
def step_mud(r, i):
    """Plough land: it takes the foot in, and lets it go with regret."""
    n = int(.55*SR)
    t = t_(n)
    x = thud(r, n, r.uniform(58, 70), .034)*1.0+bp(r.standard_normal(n), SR, 180, 1300, 1)*np.exp(-((t-.05)/.035)**2)*.7
    at = r.uniform(.20, .27)
    q = bubbles(r, n, SR, 260*np.exp(-((t-at)/.03)**2), 260, 1100, .5)[:n]
    s = sweep(r.standard_normal(n), SR, np.interp(t, (at-.05, at, at+.08), (500, 900, 2300)), 4., 1)*np.exp(-((t-at)/.028)**2)
    return x+q*.42+s*.30+bp(dust(r, n, SR, 900*np.exp(-t/.05), 1., 3), SR, 900, 4000)*.8, SR


@sound('step_straw', 7, level=-10, near=2, reach=28, bend=.08)
def step_straw(r, i):
    """Barley, stubble, long grass: stalks part, some of them do not."""
    n = int(.6*SR)
    t = t_(n)
    env = np.exp(-((t-.05)/.05)**2)+.7*np.exp(-((t-r.uniform(.2, .28))/.09)**2)
    x = bp(r.standard_normal(n), SR, 1800, 9500, 1)*env*.5*(1+3*np.abs(lp(r.standard_normal(n), SR, 70))*7)
    snap = np.zeros(n)
    for _ in range(int(r.integers(3, 8))):
        snap = late(snap, struck(r, 700, SR, (1500, 2600, 4100, 5800), (.6, 1, .8, .5), (.0022, .0018, .0012, .001), .0001, .25), r.uniform(.01, .2), r.uniform(.3, 1.))[:n]
    return x+snap*1.1+thud(r, n, 66, .024)*.55, SR


@sound('step_sand', 6, level=-9, near=2, reach=20, bend=.07)
def step_sand(r, i):
    """The dry kind: a sigh and a small squeak."""
    n = int(.5*SR)
    t = t_(n)
    env = ease(t/.04)*np.exp(-np.maximum(t-.07, 0)/.075)
    x = bp(r.standard_normal(n), SR, 900, 7000, 1)*env*.7+bp(dust(r, n, SR, 6000*env, 1, 4), SR, 1500, 9000)*.9
    return x+thud(r, n, 60, .03)*.7+np.sin(TAU*np.cumsum(470+60*np.sin(TAU*9*t))/SR)*np.exp(-((t-.08)/.025)**2)*.05, SR


@sound('step_litter', 7, level=-10, near=2, reach=30, bend=.08)
def step_litter(r, i):
    """Last year's beech leaves, and under every seventh step a twig."""
    n = int(.6*SR)
    t = t_(n)
    env = np.exp(-((t-.04)/.045)**2)+.8*np.exp(-((t-r.uniform(.17, .25))/.07)**2)
    x = bp(dust(r, n, SR, 3600*env, 1., 2.2), SR, 1100, 8000)*1.5+bp(r.standard_normal(n), SR, 1500, 6500, 1)*env*.22+thud(r, n, 64, .024)*.7
    if i in (2, 5):
        x = late(x, struck(r, 1600, SR, (640, 1150, 1900, 3100), (.9, 1, .8, .5), (.007, .005, .003, .002), .0001, .2)*2.2, r.uniform(.05, .12))[:n]
    return x, SR


def panel(r, n, f0, k, live=1.):
    """A pressed sheet over a gap: it dents and comes back, low and short; its edges are welded and give little ring."""
    f = f0*np.array((1., 1.52, 2.08, 2.61, 3.35, 4.2, 5.4, 7.1, 9.3, 12.4))*r.uniform(.96, 1.04, 10)
    x = struck(r, n, SR, f, (1.1, 1., .95, .9, .8, .65, .5, .38, .26, .16), damp(f, 15/live, .018/live), .0006, .01)*k
    t = t_(n)
    pop = np.sin(TAU*np.cumsum(f0*.8*(1+.9*np.exp(-t/.018)))/SR)*np.exp(-t/.05)*np.minimum(1, t/.002)
    return x+pop*.8*k


@sound('step_car', 7, level=-3, near=2, reach=60, bend=.07)
def step_car(r, i):
    """A roof or a bonnet under a boot: the sheet gives, oil-cans back, and the heel rings in it."""
    f0 = r.uniform(96, 128)

    def hit(n, k):
        return panel(r, n, f0, k)+struck(r, n, SR, (430, 760, 1240, 2050, 3300, 4700), (.7, 1., .9, .7, .45, .25), (.09, .075, .055, .032, .018, .010), .0002, .05)*1.15*k+burst(r, n, 1400, 6000, .004)*.35*k
    x = foot(r, lambda n: hit(n, 1.), lambda n: hit(n, .55), long=.6)
    if i % 3 == 1:                                          # and up it comes again when the weight has gone
        x = late(x, panel(r, int(.3*SR), f0*1.35, .35), r.uniform(.22, .3))[:len(x)]
    return x, SR


@sound('land_car', 4, level=6, near=2, reach=160, bend=.05)
def land_car(r, i):
    """From a height. The owner will hear of it."""
    n = int(1.1*SR)
    f0 = r.uniform(70, 88)
    x = panel(r, n, f0, 1.6, 1.5)+burst(r, n, 300, 4200, .018)*.9+thud(r, n, 52, .07)*.9
    x = late(x, panel(r, int(.5*SR), f0*1.45, .7), .07)[:n]
    for f, a, tau in ((3.1, .25, .22), (5.7, .16, .16)):    # springs and glass
        t = t_(n)
        x += a*np.sin(TAU*f*t)*0+bp(dust(r, n, SR, 420*np.exp(-t/tau), 1., 2.5), SR, 900, 4800)*.5
    return x, SR


@sound('step_deck', 6, level=-6, near=2, reach=50, bend=.06)
def step_deck(r, i):
    """Planks with nothing under them but air and water: a pier, a boat, a footbridge."""
    f = np.array((88, 142, 215, 330, 470, 690, 1010, 1500))*r.uniform(.92, 1.08)

    def hit(n, k):
        x = struck(r, n, SR, f, (.8, .9, 1., 1., .95, .85, .65, .45), damp(f, 14, .040), .0005, .04)*k+burst(r, n, 500, 2600, .006)*.45*k
        return x+burst(r, n, 60, 260, .05)*.22*k
    x = foot(r, lambda n: hit(n, 1.), lambda n: hit(n, .6), long=.6)
    if i % 3 == 0:
        x = late(x, struck(r, 2600, SR, (380, 610, 930), (.5, .6, .4), (.02, .014, .01), .0004, .1)*.5, r.uniform(.2, .3))[:len(x)]
    return x, SR


@sound('step_carpet', 6, level=-21, near=2, reach=14, bend=.08)
def step_carpet(r, i):
    """Croft House: a runner on oak. One hears the oak."""
    n = int(.4*SR)
    x = thud(r, n, r.uniform(66, 80), .028)*1.0+bp(r.standard_normal(n), SR, 220, 1500, 1)*np.exp(-((t_(n)-.03)/.022)**2)*.8
    return late(x, thud(r, n//2, r.uniform(70, 84), .02)*.4, r.uniform(.09, .12))[:n], SR


@sound('step_wade', 5, level=-4, near=2, reach=50, bend=.08)
def step_wade(r, i):
    """Up to the shin in the Wend: in, and the water shuts behind it."""
    n = int(.9*SR)
    t = t_(n)
    x = bp(r.standard_normal(n), SR, 250, 3800, 1)*(ease(t/.02)*np.exp(-np.maximum(t-.02, 0)/.09)+.5*np.exp(-((t-.34)/.10)**2))*.6
    q = bubbles(r, n, SR, 900*np.exp(-((t-.2)/.12)**2), 280, 1900, .12)[:n]
    drops = bubbles(r, n, SR, 160*ease((t-.3)/.1)*np.exp(-np.maximum(t-.4, 0)/.2), 900, 4200, .05)[:n]
    return x+q*1.3+drops*.8+thud(r, n, 70, .04)*.5, SR

