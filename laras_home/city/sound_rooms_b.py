"""Five records of the listening post in Mere Records (src/city_rooms_b.cpp), played and pressed here, and the small noises of the three shops.

Everything is computed: strings are delay lines, brass and voices are partials and throats, drums are struck noise. The tunes are our own."""
import math

import numpy as np
from scipy.signal import lfilter

from sound_kit import TAU, bp, dust, ease, hp, in_room, lp, room, sound, sweep, tract
from sound_short import burst, late, thud

SR = 32000


def hz(m):
    """MIDI number to frequency."""
    return 440*2**((m-69)/12)


class Tape:
    """A bar of silence to put sounds on, in beats."""

    def __init__(self, beats, bpm, tail=1.5):
        self.beat = 60/bpm
        self.x = np.zeros(int((beats*self.beat+tail)*SR))

    def at(self, beat, y, gain=1.):
        i = int(beat*self.beat*SR)
        if i >= len(self.x):
            return
        n = min(len(y), len(self.x)-i)
        self.x[i:i+n] += y[:n]*gain


def env(n, up, down, hold=1.):
    t = np.arange(n)/SR
    return np.minimum(1, t/up)*np.minimum(1, (n/SR-t)/down).clip(0)*hold


def pluck(r, m, seconds, bright=.5, damp=.996, pick=.13):
    """A string: noise round a loop. It keeps its pitch with an all-pass for the fraction."""
    f = hz(m)
    n = int(seconds*SR)
    long = SR/f-.5
    k = int(long)
    c = (1-(long-k))/(1+(long-k))
    e = np.zeros(n)
    q = lp(r.standard_normal(k), SR, 600+9000*bright, 1)
    p = max(1, int(k*pick))
    e[:k] += q
    e[p:p+k] -= q*.9
    # loop: y = e + g * average * allpass
    g = damp
    b = np.zeros(k+3)
    b[0] = 1
    b[1] = c
    a = np.zeros(k+3)
    a[0], a[1] = 1, c
    a[k] -= g*.5*c
    a[k+1] -= g*.5*(1+c)
    a[k+2] -= g*.5
    y = lfilter(b, a, e)
    return y*np.minimum(1, (n-np.arange(n))/(.02*SR))


def kick(r, f=52, tau=.13, click=.5):
    n = int(.42*SR)
    t = np.arange(n)/SR
    return np.sin(TAU*np.cumsum(f*(1+2.6*np.exp(-t/.018)))/SR)*np.exp(-t/tau)+burst(r, n, 1200, 5000, .004, sr=SR)*click


def snare(r, f=188, tau=.09, wire=1.):
    n = int(.34*SR)
    t = np.arange(n)/SR
    body = (np.sin(TAU*f*t+.8*np.exp(-t/.01))+.6*np.sin(TAU*f*1.62*t))*np.exp(-t/.05)
    return body*.6+hp(r.standard_normal(n), SR, 1600)*np.exp(-t/tau)*.55*wire+burst(r, n, 900, 6000, .006, sr=SR)*.7


def hat(r, tau=.03, f=7000):
    n = int(min(1.6, tau*7)*SR)+64
    t = np.arange(n)/SR
    m = sum(np.sign(np.sin(TAU*q*t+q)) for q in (3120, 4210, 5370, 6730, 7920, 9310))
    return hp(m*.10+r.standard_normal(n)*.5, SR, f)*np.exp(-t/tau)


def saws(m, seconds, detune=.006, voices=3, r=None):
    n = int(seconds*SR)
    t = np.arange(n)/SR
    x = np.zeros(n)
    for v in range(voices):
        f = hz(m)*(1+detune*(v-(voices-1)/2))
        x += 2*((f*t+(r.random() if r is not None else .37*v)) % 1)-1
    return x/voices


def echo(x, seconds, back=.45, low=2600, high=300, turns=6, wet=.6):
    """A tape echo: each turn duller than the last."""
    d = int(seconds*SR)
    out, y = np.zeros(len(x)+d*turns), x
    out[:len(x)] = x
    for i in range(1, turns+1):
        y = bp(y, SR, high, low, 1)*back**(1 if i > 1 else 0)
        out[d*i:d*i+len(y)] += y*wet
    return out[:len(x)+d*2]


def crackle(r, n, much=1., rate=9):
    """A record that has been to parties."""
    x = hp(dust(r, n, SR, np.full(n, float(rate)), 1., 3.), SR, 900)*.5*much
    return x+lp(r.standard_normal(n), SR, 5200, 1)*.010*much


# ---------------------------------------------------------------------------------------------------- side one
@sound('rec_sluice', 1, level=-7, near=1, reach=4, bend=0, rate=24000)
def rec_sluice(r, i):
    """Undertow: a break in splinters over a bass like a lock emptying. 164 beats a minute, sixteen bars."""
    bpm, bars = 164, 18
    T = Tape(bars*4, bpm, 2.2)
    beat = T.beat
    # pads: F minor ninth, D flat, from a radio two rooms away
    for bar in range(0, bars, 2):
        chord = ((41, 56, 60, 63, 67), (37, 53, 60, 63, 65), (44, 56, 60, 63, 65), (39, 55, 58, 62, 65))[bar//2 % 4]
        n = 8*beat+.6
        x = sum(saws(m, n, .009, 4, r) for m in chord[1:])
        t = np.arange(len(x))/SR
        x = sweep(x, SR, 500+900*(.5+.5*np.sin(TAU*t/(8*beat)-1.2))+(500 if bar < 4 else 900), 1.2, 0)
        T.at(bar*4, x*env(len(x), .5, .6), .10)
    # drops of water in a pipe
    drip = Tape(bars*4, bpm, 2.2)
    seq = (79, None, 72, None, None, 75, None, 84, None, 72, None, 79, None, None, 77, None)
    for bar in range(bars):
        for q, m in enumerate(seq):
            if m and (bar % 4 != 3 or q < 9):
                n = int(.26*SR)
                t = np.arange(n)/SR
                f = hz(m)*(1+.10*np.exp(-t/.010))
                drip.at(bar*4+q/4, np.sin(TAU*np.cumsum(f)/SR+1.6*np.exp(-t/.05)*np.sin(TAU*hz(m)*2.76*t))*np.exp(-t/.07), .11)
    y = echo(drip.x, beat*.75, .5, 3600, 500)
    T.x += y[:len(T.x)]
    # the bass
    line = [(0, 29, 3.2), (3.5, 32, .5), (4, 27, 3.), (7.25, 24, .75), (8, 29, 2.5), (10.5, 29, .5), (11, 36, 1.), (12, 25, 3.), (15, 27, 1.)]
    for bar in range(4, 16, 4):
        for b, m, l in line:
            n = int(l*beat*SR)
            t = np.arange(n)/SR
            f = hz(m+12)*(1+.5*np.exp(-t/.02))
            wob = .75+.25*np.sin(TAU*t/(beat*(.5 if b in (4, 12) else 1))-1.5)
            x = np.tanh(1.5*np.sin(TAU*np.cumsum(f)/SR)*wob)
            T.at(bar*4+b, x*env(n, .006, .03), .46)
    # the break: one bar of a drummer, cut up
    K, S, G, H = kick(r, 58, .09, 1.), snare(r, 206, .07), snare(r, 230, .03, .7), hat(r, .022)
    R = hat(r, .16, 5200)
    beats = ['K.H.S.HgH.KKS.Hg', 'K.H.S.HgH.K.HgS.', 'K.HKSgHgHKK.S.Hg', 'K.H.SgHSKgHSSSSS']
    d = Tape(bars*4, bpm, 2.2)
    for bar in range(2, 16):
        p = beats[(bar*3+bar//4) % 4 if bar % 8 != 7 else 3]
        for q, c in enumerate(p):
            b = bar*4+q/4+(.018 if q % 2 else 0)
            loud = 1. if bar >= 4 else .45
            if c == 'K':
                d.at(b, K, .8*loud)
            elif c == 'S':
                d.at(b, S if bar % 8 != 7 or q < 11 else snare(r, 190+q*14, .05), .74*loud)
            elif c == 'g':
                d.at(b, G, .30*loud)
            if c in 'HKS':
                d.at(b, H, .26*loud*(1.3 if q % 4 == 2 else 1))
            if q % 4 == 0 and bar >= 4:
                d.at(b, R, .10)
        if bar in (4, 12):
            d.at(bar*4, hat(r, .5, 3500), .34)
    x = d.x
    x[:int(16*beat*SR)] = bp(x, SR, 700, 4200)[:int(16*beat*SR)]
    T.x += np.tanh(x*1.7)*.42
    return in_room(np.tanh(T.x*1.25), room(r, SR, .5), 1., .05)[:len(T.x)], SR


@sound('rec_halyards', 1, level=-8, near=1, reach=4, bend=0, rate=24000)
def rec_halyards(r, i):
    """Sunday League: four boys, two guitars, one idea, and it is a good one. 128 beats a minute, fourteen bars."""
    bpm, bars = 128, 14
    T, L = Tape(bars*4, bpm, 2.6), Tape(bars*4, bpm, 2.6)
    beat = T.beat
    shapes = {'G': (43, 50, 55, 59, 62, 67), 'D': (50, 57, 62, 66, 69), 'Em': (40, 47, 52, 55, 59, 64), 'C': (48, 52, 55, 60, 64), 'Am': (45, 52, 57, 60, 64), 'D7': (50, 57, 60, 66, 69)}
    order = ['G', 'D', 'Em', 'C', 'G', 'D', 'C', 'C', 'Am', 'C', 'G', 'D', 'Am', 'D7']
    for bar, c in enumerate(order[:bars]):
        for q in range(8):                                    # the strumming hand
            if q in (1,) and bar % 2:
                continue
            up = q % 2
            notes = shapes[c][::-1][:4] if up else shapes[c]
            for j, m in enumerate(notes):
                y = pluck(r, m+r.uniform(-.03, .03), .95*beat+.12, .55 if not up else .7, .9945)
                T.at(bar*4+q/2+j*.016+r.uniform(-.006, .006), y, (.20 if q in (0, 3, 4) else .13)*(.8 if up else 1))
        root = {'G': 31, 'D': 38, 'Em': 28, 'C': 36, 'Am': 33, 'D7': 38}[c]
        for q, m in enumerate((0, 0, 0, 7, 0, 0, 12 if bar % 2 else 0, 7)):
            L.at(bar*4+q/2, lp(pluck(r, root+m, .5*beat+.05, .3, .997, .3), SR, 900), .62)
    g = T.x
    g = np.tanh(g*5.2)*.30+g*.25                              # the amplifier, and a clean one beside it
    g = lp(hp(g, SR, 110), SR, 4800)
    # the other guitar has a tune
    tune = [(16, 74, 1.), (17, 71, .5), (17.5, 74, .5), (18, 76, 1.5), (19.5, 74, .5), (20, 69, 1.5), (21.5, 66, .5), (22, 69, 2), (24, 71, 1), (25, 74, .5), (25.5, 76, .5), (26, 79, 1.5), (27.5, 78, .5), (28, 76, 3),
            (32, 72, 1), (33, 76, .5), (33.5, 74, .5), (34, 72, 1.5), (36, 79, 1), (37, 76, 1), (38, 74, 2), (40, 74, 1), (41, 71, 1), (42, 74, 1), (43, 79, 1), (44, 78, 3), (48, 81, 1), (49, 79, 1), (50, 76, 2), (52, 78, 1), (53, 81, 1), (54, 78, 2)]
    a = Tape(bars*4, bpm, 2.6)
    for b, m, l in tune:
        y = pluck(r, m, l*beat+.12, .8, .9985, .08)
        a.at(b, y, .5)
        a.at(b+.01, pluck(r, m-12, l*beat+.12, .8, .9985, .08), .18)
    lead = np.tanh(hp(a.x, SR, 300)*7)*.20
    lead = echo(lp(lead, SR, 3800), beat*.75, .35, 2600, 500, 3, .35)[:len(g)]
    d = Tape(bars*4, bpm, 2.6)
    K, S, H, O = kick(r, 60, .11, .8), snare(r, 178, .11), hat(r, .028), hat(r, .15, 6000)
    crash = hat(r, .7, 3600)
    for bar in range(bars):
        for q in range(8):
            d.at(bar*4+q/2+r.uniform(-.005, .005), O if bar >= 8 else H, (.20 if q % 2 == 0 else .13))
        for b in ((0, 1.5, 2, 2.5) if bar % 2 else (0, 1.5, 2.5)):
            d.at(bar*4+b, K, .62)
        for b in (1, 3):
            d.at(bar*4+b+r.uniform(-.004, .008), S, .62)
        if bar in (0, 4, 8, 12):
            d.at(bar*4, crash, .30)
        if bar in (3, 7, 11):                                 # he likes a fill
            for q in range(4):
                d.at(bar*4+3+q/4, snare(r, 170-16*q, .08), .42+.08*q)
    end = bars*4
    d.at(end, K, .7)
    d.at(end, crash, .4)
    last = Tape(bars*4, bpm, 2.6)
    for j, m in enumerate(shapes['G']):
        last.at(end+j*.03, pluck(r, m, 2.4, .6, .9985), .3)
    x = g*.62+lead[:len(g)]*.85+L.x*.42+d.x*.60+np.tanh(last.x*3)*.22
    return in_room(np.tanh(x*1.35), room(r, SR, .6), 1., .10)[:len(x)], SR


def horn(m, seconds, r, loud=1., dark=1., scoop=.03, many=2, vib=.004):
    """Lips and a tube: the louder, the more partials; every player a little out."""
    n = int(seconds*SR)
    t = np.arange(n)/SR
    e = ease(t/.055)*(1-.18*ease(t/.4))*ease((seconds-t)/.09)
    out = np.zeros(n)
    for v in range(many):
        f = hz(m)*(1+r.normal(0, .0016))*(1-scoop*np.exp(-t/.022))*(1+vib*ease((t-.25)/.4)*np.sin(TAU*(5.1+.3*v)*t+r.random()*6))
        ph = TAU*np.cumsum(f)/SR+r.random()*6
        b = (2.1+5.2*e*loud)/dark*min(1.6, (330/hz(m))**.45)
        for k in range(1, 18):
            if hz(m)*k > 9000:
                break
            out += np.sin(k*ph)*np.exp(-k/b)*(1 if k > 1 else .8)
    out += bp(r.standard_normal(n), SR, 400, 2500)*.03*np.exp(-t/.03)
    return out*e*loud/many


@sound('rec_straker', 1, level=-8, near=1, reach=4, bend=0, rate=24000)
def rec_straker(r, i):
    """Launch Day: a hymn for ships, in B flat, by eleven platers and a bank clerk. 80 beats a minute, eight bars and a pause."""
    bpm = 80
    T = Tape(33, bpm, 3.2)
    b_ = T.beat
    # each chord: beat, length, tuba, euphonium, tenor horns, second cornet; and the tune above
    chords = [(0, 2, 34, 53, 58, 62), (2, 2, 39, 55, 58, 63), (4, 2, 41, 53, 57, 63), (6, 2, 34, 53, 58, 62), (8, 2, 43, 50, 58, 62), (10, 1, 39, 55, 58, 63), (11, 1, 40, 55, 58, 64), (12, 3, 41, 53, 57, 60), (15, 1, 41, 51, 57, 63),
              (16, 2, 34, 50, 58, 65), (18, 2, 38, 53, 57, 65), (20, 2, 39, 55, 58, 67), (22, 1, 43, 50, 58, 67), (23, 1, 36, 52, 58, 67), (24, 2, 41, 53, 58, 65), (26, 1, 41, 53, 57, 63), (27, 1, 41, 51, 57, 60), (28, 4.6, 34, 53, 58, 62)]
    tune = [(0, 1.5, 70), (1.5, .5, 72), (2, 1, 74), (3, 1, 75), (4, 1.5, 77), (5.5, .5, 75), (6, 2, 74), (8, 1, 74), (9, 1, 79), (10, 1.5, 77), (11.5, .5, 76), (12, 3, 77), (15, 1, 72),
            (16, 1.5, 77), (17.5, .5, 79), (18, 1, 81), (19, 1, 77), (20, 1.5, 82), (21.5, .5, 81), (22, 1, 79), (23, 1, 76), (24, 1.5, 77), (25.5, .5, 74), (26, 1, 72), (27, 1, 72), (28, 4.6, 70)]
    for b, l, *n in chords:
        swell = .62+.38*(b/28) if b < 28 else .9
        for m, g, dark, many in zip(n, (.62, .42, .34, .34), (1.25, 1.15, 1.2, 1.), (2, 2, 3, 2)):
            T.at(b+r.uniform(0, .02), horn(m, l*b_*.985, r, swell, dark, .02, many), g)
    for b, l, m in tune:
        swell = .7+.3*(b/28) if b < 28 else 1.
        T.at(b+r.uniform(0, .015), horn(m, l*b_*.97, r, swell, .95, .03, 3, .005), .50)
        if b >= 16:                                           # the soprano wakes up
            T.at(b+.01, horn(m+(12 if m < 74 else 5 if m == 77 else 3 if m in (79, 82) else 4), l*b_*.95, r, swell*.7, .9, .03, 1, .006), .14)
    for b in np.arange(0, 33, 2):                             # a drum on the quay
        T.at(b, thud(r, int(.5*SR), 62, .11, sr=SR), .50 if b % 4 == 0 else .32)
    for b in (12, 16, 28):
        T.at(b, hat(r, .5, 3000), .10 if b != 28 else .2)
    for q in range(10):                                       # and a roll towards the end
        T.at(27+q*.1, snare(r, 180, .05), .03+.016*q)
    x = in_room(T.x, room(r, SR, 1.9), .8, .55)[:len(T.x)]
    n = len(x)
    # a gull at the back, who was at every rehearsal
    t = np.arange(int(.5*SR))/SR
    g = np.sin(TAU*np.cumsum(1500-900*(t-.18)**2*8+60*np.sin(TAU*16*t))/SR)*np.exp(-((t-.2)/.12)**2)
    for b in (13.6, 14.4):
        k = int(b*b_*SR)
        x[k:k+len(g)] += g*np.abs(x).max()*.03
    return x+crackle(r, n, np.abs(x).max()*.35, 5), SR


VOWELS = {'u': (320, 860, 2240, 3250), 'o': (470, 830, 2400, 3300), 'a': (680, 1100, 2450, 3400), 'm': (260, 1000, 2200, 3100)}


def croon(r, notes, beat, n):
    """A man who sings without a word because he has forgotten them. notes: (beat, length, pitch, vowel)."""
    t = np.arange(n)/SR
    f, e = np.full(n, hz(notes[0][2])), np.zeros(n)
    F = np.zeros((n, 4))+np.array(VOWELS['u'])
    for k, (b, l, m, v) in enumerate(notes):
        i, j = int(b*beat*SR), min(n, int((b+l)*beat*SR))
        u = t[i:j]-t[i]
        tied = k and abs(notes[k-1][0]+notes[k-1][1]-b) < .02
        g = hz(notes[k-1][2]) if tied else hz(m-1.6)
        glide = ease(u/(.13 if tied else .16))
        f[i:j] = g*(hz(m)/g)**glide
        lasts = l*beat
        f[i:j] *= 1+.013*ease((u-.32)/.5)*np.sin(TAU*5.3*u+.4)
        e[i:j] = (1 if tied else ease(u/.10))*(1-.25*ease((u-.5)/2.))*ease((lasts-u)/(.05 if k+1 < len(notes) and abs(notes[k+1][0]-b-l) < .02 else .22))
        F[i:j] = np.array(VOWELS[v])
    F = lp(F.T, SR, 7, 1).T
    f[:] = np.exp(lp(np.log(f)-math.log(200), SR, 22, 1))*200
    ph = (np.cumsum(f)/SR) % 1
    src = np.where(ph < .62, np.sin(math.pi*ph/.62)**2, 0)    # folds that close softly
    src = np.diff(src, prepend=0)*14+r.standard_normal(n)*.012*(ph < .6)
    e = lp(e, SR, 30, 1)
    y = tract(src*e, np.zeros(n), F, np.array([70., 90., 130., 190.]), SR, np.full(n, 3000.))
    return y/np.abs(y).max()


@sound('rec_vale', 1, level=-9, near=1, reach=4, bend=0, rate=16000)
def rec_vale(r, i):
    """Moon over the Mere: strings, a double bass, brushes, a voice in a dinner jacket. 66 beats a minute, eight bars."""
    bpm = 66
    T = Tape(32, bpm, 3.)
    beat = T.beat
    prog = [(39, (58, 62, 67, 70)), (36, (58, 63, 67, 70)), (41, (56, 60, 63, 67)), (34, (56, 62, 65, 67)), (43, (58, 62, 65, 69)), (36, (58, 61, 64, 70)), (41, (56, 60, 63, 68)), (39, (58, 62, 65, 67))]
    for bar, (b, notes) in enumerate(prog):
        l = 4*beat+.5
        for m in notes:                                       # strings, always a little late
            for up, g in ((0, 1.), (12, .55)):
                x = saws(m+up, l, .007, 5, r)
                n = len(x)
                t = np.arange(n)/SR
                x = x*(1+.0*t)
                T.at(bar*4+.05, lp(hp(x, SR, 180), SR, 2300, 2)*env(n, .42, .55), .085*g)
        for q, m in ((0, b), (2, b+7 if bar % 2 == 0 else b-5), (3.67, b+4 if bar % 3 else b+2)):
            y = lp(pluck(r, m, 1.6 if q < 3 else .5, .18, .9975, .35), SR, 1200)
            T.at(bar*4+q, y, .62 if q < 3 else .3)
        for q in range(4):                                    # brushes
            n = int(.62*beat*SR)
            t = np.arange(n)/SR
            T.at(bar*4+q, bp(r.standard_normal(n), SR, 2200, 7500)*np.sin(math.pi*np.minimum(1, t/(n/SR)))**1.5, .020)
            if q % 2:
                T.at(bar*4+q, burst(r, int(.12*SR), 1500, 6500, .03, sr=SR), .11)
            T.at(bar*4+q+.67, hat(r, .02, 7000), .035)
        for q, j in enumerate((0, 1, 2, 3, 2, 1)):            # a celeste in the gaps
            if bar in (3, 7) or (bar == 1 and q > 2):
                m = notes[j]+24
                n = int(1.1*SR)
                t = np.arange(n)/SR
                T.at(bar*4+2+q/3, (np.sin(TAU*hz(m)*t)+.35*np.sin(TAU*hz(m)*3.0*t)*np.exp(-t/.1))*np.exp(-t/.35), .055)
    tune = [(.0, 1.67, 67, 'u'), (1.67, .33, 65, 'u'), (2., 1.6, 62, 'o'), (4., 1., 63, 'u'), (5., .67, 65, 'o'), (5.67, .33, 67, 'o'), (6., 1.8, 70, 'a'), (8., 1.67, 68, 'o'), (9.67, .33, 67, 'u'), (10., 1.7, 65, 'o'),
            (12., 1., 67, 'u'), (13., 1., 65, 'u'), (14., 1.8, 62, 'm'), (16., 1.67, 69, 'a'), (17.67, .33, 70, 'a'), (18., 1.5, 74, 'a'), (19.67, .33, 72, 'o'), (20., 1.3, 70, 'o'), (21.33, .67, 68, 'o'), (22., 1.8, 64, 'u'),
            (24., 1., 65, 'u'), (25., 1., 68, 'o'), (26., 1., 67, 'o'), (27., .9, 62, 'u'), (28., 3.7, 63, 'o')]
    v = croon(r, [(b, l, m-12, w) for b, l, m, w in tune], beat, len(T.x))
    x = T.x+in_room(v, room(r, SR, 1.3), .40, .18)[:len(T.x)]
    x = bp(x, SR, 110, 5200, 2)                               # 1958
    t = np.arange(len(x))/SR
    slow = t+.0011*np.sin(TAU*.55*t)                          # the hole is not quite in the middle
    x = np.interp(slow, t, x)
    return np.tanh(x/np.abs(x).max()*1.6)+crackle(r, len(x), 1.1, 13), SR


@sound('rec_barnaby', 1, level=-7, near=1, reach=4, bend=0, rate=22050)
def rec_barnaby(r, i):
    """Estate Dub: a bass that lives upstairs, and a tape machine that will not let go. 74 beats a minute, eight bars."""
    bpm = 74
    T, skank, tune = Tape(32, bpm, 3.), Tape(32, bpm, 3.), Tape(32, bpm, 3.)
    beat = T.beat
    line = [[(0, 33, .7), (.75, 33, .25), (1.5, 36, .5), (2, 40, .75), (2.75, 38, .5), (3.25, 36, .5)], [(0, 33, 1.), (1.5, 31, .5), (2, 28, 1.), (3.25, 31, .5)],
            [(0, 38, .7), (.75, 38, .25), (1.5, 41, .5), (2, 45, .75), (2.75, 43, .5), (3.25, 41, .5)], [(0, 40, 1.), (1.5, 38, .5), (2, 40, .5), (2.5, 35, .5), (3.25, 31, .5)]]
    chords = [(57, 60, 64), (57, 60, 64), (57, 62, 65), (56, 59, 64)]
    for bar in range(8):
        for b, m, l in line[bar % 4]:
            n = int(l*beat*SR)
            t = np.arange(n)/SR
            x = np.sin(TAU*hz(m)*t)+.33*np.sin(TAU*2*hz(m)*t+.3)+.10*np.sin(TAU*3*hz(m)*t)
            T.at(bar*4+b, np.tanh(1.4*x)*env(n, .008, .05), .60)
        for q in (1, 3):                                      # off the beat, always
            if bar in (5,) and q == 3:
                continue
            for j, m in enumerate(chords[bar % 4]):
                skank.at(bar*4+q+j*.004, bp(pluck(r, m, .16, .9, .985)+pluck(r, m+12, .16, .9, .98)*.7, SR, 500, 4200), .55)
        for q in range(8):                                    # the organ under it
            if q % 2:
                for m in chords[bar % 4]:
                    n = int(.2*beat*SR)
                    t = np.arange(n)/SR
                    T.at(bar*4+q/2, (np.sin(TAU*hz(m)*t)+.5*np.sin(TAU*hz(m+12)*t))*env(n, .006, .02), .045)
    out = echo(skank.x, beat*.75, .62, 2200, 420, 8, .55)[:len(T.x)]
    for b, l, m in [(8, .5, 76), (8.5, .5, 74), (9, 1.5, 72), (11, .5, 69), (11.5, 1.8, 72), (16, .5, 76), (16.5, .5, 77), (17, 1.5, 76), (19, .5, 72), (19.5, 1.5, 74), (24, .5, 81), (24.5, .5, 79), (25, 2.5, 76)]:
        n = int(l*beat*SR)                                    # a mouth organ with keys
        t = np.arange(n)/SR
        f = hz(m)*(1+.006*np.sin(TAU*5.6*t))
        ph = np.cumsum(f)/SR % 1
        tune.at(b, bp(np.where(ph < .34, 1., -.5), SR, 400, 3600)*env(n, .03, .05)*(1+.15*np.sin(TAU*5.6*t)), .15)
    out += echo(tune.x, beat*.75, .55, 2400, 500, 6, .5)[:len(T.x)]
    d, rim = Tape(32, bpm, 3.), Tape(32, bpm, 3.)
    K, H = kick(r, 54, .16, .5), hat(r, .03)
    n = int(.12*SR)
    t = np.arange(n)/SR
    R = (np.sin(TAU*1720*t)*np.exp(-t/.012)+np.sin(TAU*820*t)*np.exp(-t/.02))+burst(r, n, 1500, 6000, .004, sr=SR)
    for bar in range(8):
        d.at(bar*4+2, K, .95)                                 # one drop
        rim.at(bar*4+2, R, .50)
        for q in range(8):
            d.at(bar*4+q/2+(.06 if q % 2 else 0), H if q != 7 else hat(r, .10, 6000), .17 if q % 2 else .10)
        if bar in (3, 7):
            for q in range(5):
                rim.at(bar*4+3+q/6, snare(r, 230-q*24, .06), .34)
    d.at(0, snare(r, 210, .10), .6)
    d.at(.5, snare(r, 170, .10), .6)
    x = T.x+out+d.x+echo(rim.x, beat*.5, .6, 2600, 500, 6, .42)[:len(T.x)]
    # a siren that means nothing by it
    n = int(1.6*SR)
    t = np.arange(n)/SR
    s = np.sin(TAU*np.cumsum(700+380*np.sign(np.sin(TAU*3.4*t))*np.exp(-t*.3))/SR)*env(n, .02, .4)*.10
    s = echo(np.pad(s, (0, int(2*SR))), beat*.75, .6, 1900, 500, 6, .6)
    k = int(20*beat*SR)
    m = min(len(s), len(x)-k)
    x[k:k+m] += s[:m]
    return np.tanh(in_room(x, room(r, SR, .8), 1., .06)[:len(x)]*1.1)+crackle(r, len(x), .7, 7), SR


# ---------------------------------------------------------------------------------------------------- small noises
@sound('needle', 3, level=-15, near=1, reach=8, bend=.03)
def needle(r, i):
    """Set down in the run-in: a bump, a crackle, breath held."""
    n = int(1.1*SR)
    x = crackle(r, n, 1.6, 26)*np.minimum(1, (n-np.arange(n))/(.3*SR))
    return late(late(x, thud(r, int(.2*SR), 90, .03, sr=SR)*.5, .05, 1., SR), burst(r, int(.05*SR), 900, 5000, .005, sr=SR)*.8, .05, 1., SR), SR


@sound('page_turn', 5, level=-17, near=1, reach=8, bend=.06)
def page_turn(r, i):
    """A leaf of old paper."""
    n = int(r.uniform(.42, .60)*SR)
    t = np.arange(n)/SR
    e = np.exp(-((t-.16)/.07)**2)+.7*np.exp(-((t-.32)/.05)**2)
    x = bp(r.standard_normal(n), SR, 900+500*r.random(), 6500)*e*.5+hp(dust(r, n, SR, 1500*e+5, 1., 2.4), SR, 1500)
    return late(x, bp(r.standard_normal(int(.08*SR)), SR, 300, 1800)*np.exp(-np.arange(int(.08*SR))/SR/.015)*.5, n/SR-.12, 1., SR), SR


@sound('paper_big', 4, level=-14, near=1, reach=12, bend=.05)
def paper_big(r, i):
    """A newspaper that has to be told twice."""
    n = int(r.uniform(.8, 1.1)*SR)
    t = np.arange(n)/SR
    g = np.interp(t, np.linspace(0, n/SR, 9), np.r_[0, r.random(7)*.8+.2, 0])
    x = bp(r.standard_normal(n), SR, 500, 5200)*g*.42+hp(dust(r, n, SR, 1900*g+5, 1., 2.0), SR, 900)*1.4
    for k in range(3):
        x = late(x, burst(r, int(.09*SR), 350, 2600, .014, sr=SR)*.9, r.uniform(.1, n/SR-.2), 1., SR)[:n]
    return x, SR


@sound('cat_purr', 1, level=-24, near=1, reach=5, bend=0, loop=True)
def cat_purr(r, i):
    """Marlowe on his radiator: twenty-six beats a second, out and in."""
    breath = 2.4
    n = int(4*breath*SR)
    t = np.arange(n)/SR
    ph = (t/breath) % 1
    out = ph < .54
    f = np.where(out, 25., 28.)
    f = np.round(f*breath/2)*2/breath                         # so that the end meets the beginning
    u = np.cumsum(f)/SR % 1
    e = np.where(out, np.sin(math.pi*ph/.54), .7*np.sin(math.pi*(ph-.54)/.46))**.6
    k = np.exp(-u*7)*e
    q = np.fft.rfft(r.standard_normal(n))
    w = np.fft.rfftfreq(n, 1/SR)
    noise = np.fft.irfft(q*(w > 60)*(w < 900)/np.maximum(w, 60)**.5, n)
    return noise/noise.std()*k+.4*np.sin(TAU*np.round(52*breath)/breath*t)*k, SR
