"""What Victory Video, Pennington's and Tolliver's Toys sound like (places_trade.py, src/city_rooms_trade.cpp). Everything is computed.
The times in vv_chip and vv_reel are those of the pictures in src/city_rooms_trade_film.cpp: whoever moves a cut there moves it here."""
import math

import numpy as np

from sound_kit import TAU, bp, bubbles, dust, ease, hp, in_room, lp, room, sound, struck
from sound_rooms import ring
from sound_rooms_a import bass, clap, hat, hz, kick, pluck, snare, strings
from sound_short import SR, burst, late, thud, t_


class Score:
    """A length of sound with things laid into it at seconds."""

    def __init__(self, r, seconds):
        self.r, self.n = r, int(seconds*SR)
        self.x = np.zeros(self.n)

    def add(self, y, at, gain=1.):
        i = int(max(0, at)*SR)
        m = min(len(y), self.n-i)
        if m > 0:
            self.x[i:i+m] += y[:m]*gain
        return self

    def tune(self, text, play, at, beat, gain=1., gate=.92):
        """'G4:1 -:.5 B4:.5': names and beats, one after the other."""
        t = at
        for q in text.split():
            n, b = q.rsplit(':', 1)
            if n != '-':
                for m in n.split('+'):
                    self.add(play(hz(m), float(b)*beat*gate), t, gain)
            t += float(b)*beat
        return t


def reed(f, sec):
    """An accordion: two rows of reeds a little apart, and a bellows."""
    n = int((sec+.07)*SR)
    t = t_(n)
    x = np.zeros(n)
    for d, g in ((1., 1.), (1.0062, .7), (.5, .35)):
        for k in range(1, 16):
            if f*d*k > 9000:
                break
            x += g*np.sin(TAU*f*d*k*t+k*1.7*d)/k**.95*(1+.9*math.exp(-((f*k-900)/500)**2))
    return x*.16*np.minimum(1, t/.030)*np.clip((sec+.05-t)/.05, 0, 1)*(1-.12*np.cos(TAU*.9*t))


def whistled(f, sec):
    """Somebody whistles, and means it."""
    n = int((sec+.10)*SR)
    t = t_(n)
    ph = np.cumsum(f*(1-.05*np.exp(-t/.04))*(1+.008*np.sin(TAU*5.6*t)*ease(np.clip((t-.25)/.3, 0, 1))))/SR
    return (np.sin(TAU*ph)+.06*np.sin(TAU*2*ph))*ease(np.clip(t/.05, 0, 1))*np.clip((sec+.09-t)/.09, 0, 1)


def twang(f, sec):
    """One low string, much echo of a spring."""
    x = pluck(f, sec, 1.9, 1.6, .08)
    t = t_(len(x))
    return np.tanh(x*1.6)*(1-.45*(.5+.5*np.sin(TAU*6.2*t)))


def celeste(f, sec):
    n = int(2.2*SR)
    return ring(np.random.default_rng(int(f)), n, (f, f*2.0, f*4.02, f*6.9), .75, (1., .28, .12, .05), up=.002)


def bar(f, sec):
    """A wooden bar and its tube."""
    n = int(.8*SR)
    t = t_(n)
    return (np.sin(TAU*f*t)*np.exp(-t/.22)+.3*np.sin(TAU*f*3.9*t)*np.exp(-t/.04))*np.minimum(1, t/.002)


def horn(f, sec):
    """Brass that has been to the rehearsal, once."""
    n = int((sec+.06)*SR)
    t = t_(n)
    up = ease(np.clip(t/.05, 0, 1))
    x = np.zeros(n)
    for k in range(1, 18):
        if f*k > 7000:
            break
        x += np.sin(TAU*f*k*(1+.003*np.sin(TAU*5*t))*t+.3*k)/k**(1.7-.9*up)
    return np.tanh(x*.8)*np.minimum(1, t/.018)*np.clip((sec+.05-t)/.05, 0, 1)*.6


def gull(r, sec=.75, f=1500):
    n = int(sec*SR)
    t = t_(n)
    q = t/sec
    ff = f*(1+.35*np.sin(np.pi*np.clip(q*1.3, 0, 1))-.35*q)
    ph = np.cumsum(ff)/SR
    x = sum(np.sin(TAU*k*ph)/k**.8 for k in range(1, 5))*(1+.5*np.sin(TAU*46*t))
    return bp(x, SR, 700, 6000)*ease(np.clip(t/.06, 0, 1))*ease(np.clip((sec-t)/.2, 0, 1))


def sea(r, n, slow=.13):
    t = t_(n)
    return lp(hp(r.standard_normal(n), SR, 160), SR, 1500)*(.35+.65*np.clip(.5+.5*np.sin(TAU*slow*t+1), 0, 1)**2)+hp(r.standard_normal(n), SR, 2500)*.10*np.clip(np.sin(TAU*slow*t+.6), 0, 1)**3


def boom(r, deep=46, sec=1.6):
    n = int(sec*SR)
    return thud(r, n, deep, .38, 1.2)+burst(r, n, 60, 260, .20)*.5


@sound('vv_chip', 1, level=-12, near=2, reach=26, bend=0.)
def vv_chip(r, i):
    """The Last Chip: a waltz for a squeeze box, a duel, a minute of eternity, a plop."""
    s = Score(r, 62.0)
    n = s.n
    t = t_(n)
    # the projector it was filmed off
    click = lp(hp(dust(r, n, SR, 24*8, .5, 1.5), SR, 900), SR, 5200)*.05+lp(r.standard_normal(n), SR, 700)*.010
    s.x += click*np.clip((61-t)/1., 0, 1)
    shore = sea(r, n)*.10
    for a, b in ((6.6, 13.), (23.6, 27.6), (33.0, 47.4)):
        s.x += shore*np.clip((t-a)/.3, 0, 1)*np.clip((b-t)/.3, 0, 1)
    for k in range(3):
        m = int(.09*SR)
        s.add(np.sin(TAU*1000*t_(m))*.18*np.minimum(1, (m-np.arange(m))/200), .02+k*1.067)
    # the waltz
    beat = .432
    lead = 'D5:1 B4:1 G4:1 A4:2 B4:1 G4:3 E4:1 G4:1 B4:1 A4:2 F#4:1 D4:3 G4:1 A4:1 B4:.5'
    s.tune(lead, reed, 3.6, beat, .9)
    for k, (lo, hi) in enumerate((('G2', 'B3+D4'), ('D3', 'A3+C4'), ('G2', 'B3+D4'), ('E2', 'G3+B3'), ('D3', 'A3+C4'), ('D2', 'F#3+A3'), ('G2', 'B3+D4'))):
        a = 3.6+k*3*beat
        s.add(bass(hz(lo), beat*.9), a, .42)
        for q in (1, 2):
            s.tune(f'{hi}:.5', reed, a+q*beat, beat, .28)
    s.add(gull(r), 10.3, .16).add(gull(r, .5, 1650), 11.3, .10)
    # one, and one, and one
    for k, q in enumerate(('B3', 'A3', 'F#3')):
        s.add(pluck(hz(q), .3, .7, .5), 13.75+k*.8, .7).add(burst(r, int(.12*SR), 1200, 5000, .02), 13.70+k*.8, .10)
    s.add(pluck(hz('D3'), .9, .6, .9), 15.95, .9)
    # the duel
    for k, q in enumerate(('A2', 'A2', 'E2', 'A2', 'A2', 'E2')):
        s.add(boom(r, 58, .9), 16.4+k*1.1, .42)
        for j, m in enumerate((0, 7, 12, 7)):
            s.add(twang(hz(q)*2**(m/12), .30), 16.4+k*1.1+j*.275, .22)
    s.tune('A5:1.6 E5:.8 F5:2.2 -:.4 D5:.8 E5:3', whistled, 16.75, .62, .30)
    s.add(ring(r, int(2.4*SR), (392, 784*1.19, 392*2.76, 392*5.4), 1.2, (1., .6, .5, .2)), 22.75, .30)
    # both at once
    m = int(1.1*SR)
    s.add(bp(r.standard_normal(m), SR, 400, 2600)*np.linspace(0, 1, m)**2*.30, 23.62)
    for k in range(12):
        s.add(strings(hz('A3')*2**(k/12), .07), 23.65+k*.085, .35)
    s.add(clap(r), 24.68, .8).add(boom(r, 70, .6), 24.68, .6).add(gull(r, .6, 1700), 24.8, .22).add(gull(r, .6, 1500), 25.7, .12)
    for k in range(14):
        s.add(celeste(hz('C5')*2**((k*2+(k > 6))/12), .2), 24.9+k*.17, .10)
    # all the time in the world
    for k, c in enumerate((('C3', 'G3', 'E4', 'B4'), ('F3', 'C4', 'A4', 'E5'))):
        for q in c:
            s.add(strings(hz(q), 2.7), 27.5+k*2.45, .20)
    for k, q in enumerate(('E6', 'B5', 'G5', 'C6', 'A5', 'E5', 'F5', 'B5')):
        s.add(celeste(hz(q), .5), 28.2+k*.55, .17)
    m = int(.72*SR)
    s.add(np.sin(TAU*np.cumsum(np.linspace(1500, 330, m))/SR)*np.minimum(1, (m-np.arange(m))/300)*.30, 32.62)
    s.add(bubbles(r, int(.5*SR), SR, 90, 260, 900, .2, 1.6), 33.30, .8).add(thud(r, int(.4*SR), 150, .05, 1.2), 33.30, .5)
    s.tune('D3:1.1 G#2:2.6', horn, 35.7, .55, .34)
    # the waltz again, for two
    beat = .52
    s.tune('D5:1 B4:1 G4:1 A4:2 B4:1 G4:3 C5:1 B4:1 A4:1 G4:2 A4:1 B4:3', reed, 38.1, beat, .85)
    s.tune('G4:3 F#4:3 E4:3 E4:3 D4:3 D4:3', strings, 38.1, beat, .20)
    for k, (lo, hi) in enumerate((('G2', 'B3+D4'), ('D3', 'A3+C4'), ('E2', 'G3+B3'), ('C3', 'E3+G3'), ('D3', 'F#3+C4'), ('G2', 'B3+D4'))):
        a = 38.1+k*3*beat
        s.add(bass(hz(lo), beat*.9), a, .40)
        for q in (1, 2):
            s.tune(f'{hi}:.5', reed, a+q*beat, beat, .24)
    # down there
    dull = Score(r, 7.2)
    for k, q in enumerate('G3 D4 B3 D4 G3 D4 C4 D4 E3 B3 G3 B3 D3 A3 F#3 A3'.split()):
        dull.add(bar(hz(q), .3), .1+k*.29, .8)
    dull.add(bubbles(r, int(7*SR), SR, 9, 300, 1400), 0, .5)
    deep = lp(r.standard_normal(dull.n), SR, 220)*.12
    s.add(lp(dull.x+deep, SR, 1300), 47.4, 1.)
    for k in range(4):
        s.add(bp(dust(r, int(.16*SR), SR, 1800, 1., 1.5), SR, 700, 3800)*np.exp(-t_(int(.16*SR))/.05), 50.5+k*.36, .9)
    s.add(celeste(hz('E6'), .4), 52.42, .22).add(celeste(hz('B5'), .4), 52.60, .22)
    s.add(bubbles(r, int(.6*SR), SR, 26, 500, 1500, .2, 1.4), 53.0, .7)
    # and that was that
    s.tune('G4:1 A4:1 B4:1 D5:2 C5:1 B4+D5+G5:6', reed, 54.7, .50, .7)
    s.tune('G2:3 D3:3 G2:6', bass, 54.7, .50, .36)
    x = lp(hp(s.x, SR, 70), SR, 7600)                       # out of the loudspeaker of a television
    return np.tanh(in_room(x/np.percentile(np.abs(x), 99.8)*.8, room(r, SR, .35), 1., .08)[:n]*1.2), SR


@sound('vv_reel', 1, level=-19, near=2, reach=16, bend=0.)
def vv_reel(r, i):
    """Three films that are coming, whether one wants them or not."""
    s = Score(r, 48.0)
    n = s.n
    t = t_(n)
    lim, nun, ser = 0., 18., 33.5
    drone = sum(np.sin(TAU*f*t*(1+.002*np.sin(TAU*.2*t+p)))*a for f, a, p in ((55, 1., 0), (82.5, .5, 1), (58.3, .5, 2), (110, .3, 3)))
    s.x += drone*.16*np.clip(t/1.5, 0, 1)*np.clip((17.9-t)/.4, 0, 1)
    s.x += sea(r, n)*.07*((t > 3.6) & (t < 14.6))
    for a in (.02, 2., 6.6, 8.2, 11.4, 12.1, 14.6, 17.0):
        s.add(boom(r, 44 if a != 14.6 else 38, 1.8), lim+a, .8)
    for a in (5.2, 9.0, 13.6):                             # one of them has moved
        m = int(.5*SR)
        s.add(bp(dust(r, m, SR, 220, 1., 2.)*np.hanning(m), SR, 500, 2600), lim+a, .8)
    s.tune('A5:2 G#5:1 A5:3', whistled, 9.2, .5, .12)
    s.tune('D4+F4+G#4:3', strings, 14.7, .75, .30)
    # nuns: a band that is late for something
    beat = .235
    for k in range(int(5.2/beat)):
        s.add(bass(hz(('F2', 'C3')[k % 2] if k % 16 < 8 else ('Bb2', 'F2')[k % 2]), .16), nun+k*beat, .45)
        if k % 2:
            s.tune(('A3+C4' if k % 16 < 8 else 'Bb3+D4')+':.5', horn, nun+k*beat, beat, .20)
        s.add(hat(r), nun+k*beat, .20)
    s.tune('F4:1 A4:1 C5:1 A4:1 F5:2 C5:2 D5:1 Bb4:1 D5:1 F5:1 C5:3 -:1 F4:1 A4:1 C5:1 A4:1 F5:2', horn, nun+.1, beat, .34)
    s.add(clap(r), nun+5.2, .4).add(boom(r, 50), nun+5.2, .8)
    m = int(5*SR)
    q = t_(m)
    s.add(lp(r.standard_normal(m), SR, 420)*np.clip(np.sin(TAU*11*q), 0, 1)**3*np.minimum(1, q/.5), nun+6.6, .8)
    s.tune('F4+A4+C5:4 Bb4+D5+F5:4 C5+E5+G5:4 F4+A4+C5+F5:7', strings, nun+6.7, .27, .22)
    s.add(boom(r, 50), nun+11.6, .8).tune('F4+C5+F5:4', horn, nun+11.6, .4, .30)
    s.add(boom(r, 44), nun+14.0, .6)
    # the Sergeant
    beat = .29
    k = 0
    while ser+k*beat < 47.6:
        a = ser+k*beat
        s.add(snare(r), a, .30 if k % 4 else .5)
        if k % 4 == 3:
            for j in (.33, .66):
                s.add(snare(r), a+j*beat, .22)
        if k % 2 == 0:
            s.add(kick(r), a, .4)
        k += 1
    s.tune('G3:1 G3:.5 G3:.5 C4:2 G3:1 C4:1 E4:3 -:1', horn, ser+1.75, beat, .32)
    s.add(ring(r, int(1.6*SR), (1180, 2890, 4700, 7100), .6, (1., .6, .4, .2)), ser+2.5, .30)
    m = int(1.5*SR)
    s.add(hp(r.standard_normal(m), SR, 2400)*np.linspace(1, 0, m)**1.5, ser+2.7, .16)
    s.add(boom(r, 50), ser+5.0, .9)
    s.tune('C4+E4:1 C4+E4:.5 C4+E4:.5 G4+C5:2 E4+G4:1 G4+C5:1 C5+E5:4', horn, ser+6.45, beat, .26)
    s.add(boom(r, 42, 2.2), ser+9.0, 1.).tune('C4+G4+C5+E5:6', horn, ser+9.0, .5, .24)
    s.add(boom(r, 50), ser+12.4, .7)
    x = lp(hp(s.x, SR, 130), SR, 6200)
    x = x/np.percentile(np.abs(x), 99.7)*.8
    return np.tanh(x*1.3)*np.minimum(1, t/.02)*np.clip((48-t)/.05, 0, 1), SR


@sound('vv_whirr', 2, level=-14, near=1, reach=16, bend=.03)
def vv_whirr(r, i):
    """A cassette is wound back in a small red car: the motor climbs as the reel grows, and stops as if at a wall."""
    n = int(3.5*SR)
    t = t_(n)
    k = np.clip(t/3.15, 0, 1)
    f = (150+170*k**1.6)*ease(np.clip(t/.25, 0, 1))+1
    ph = np.cumsum(f)/SR
    x = (np.sin(TAU*ph)+.5*np.sin(TAU*2*ph)+.35*np.sin(TAU*7*ph)+.2*np.sin(TAU*15*ph))*.3
    x += bp(r.standard_normal(n), SR, 900, 5200)*(.16+.12*np.sin(TAU*ph*.25)**2)
    x *= np.minimum(1, t/.08)*(t < 3.16)
    x = late(x, thud(r, int(.2*SR), 170, .02)+struck(r, int(.2*SR), SR, (900, 1700, 2600), (.5, .5, .3), (.02, .015, .01), .0004, .1), 3.16)
    return x[:n], SR


@sound('vv_slot', 3, level=-13, near=1, reach=16, bend=.04)
def vv_slot(r, i):
    """The machine takes a tape: a push, a motor, the lift comes down, the door shuts."""
    n = int(1.15*SR)
    t = t_(n)
    x = burst(r, n, 500, 3600, .012)*.6
    m = (t > .14) & (t < .72)
    x += (np.sin(TAU*118*t)+.6*np.sin(TAU*354*t)+.3*np.sin(TAU*943*t))*.10*m+bp(r.standard_normal(n), SR, 700, 3000)*.10*m
    x = late(x, thud(r, int(.25*SR), 120, .03)+struck(r, int(.25*SR), SR, (430, 980, 1900, 3100), (.6, .7, .5, .3), (.03, .02, .012, .008), .0005, .1), .70+.02*i)
    return late(x, burst(r, int(.2*SR), 1200, 5200, .005)*.6, .92)[:n], SR


@sound('vv_box', 4, level=-14, near=1, reach=14, bend=.05)
def vv_box(r, i):
    """A plastic case, opened or put back between two others."""
    n = int(.42*SR)
    x = burst(r, n, 700, 4200, .010)*.8+struck(r, n, SR, (340, 760, 1500, 2700, 4100), (.6, .8, .6, .4, .3), (.03, .022, .014, .009, .006), .0004, .15)
    return late(x, struck(r, int(.25*SR), SR, (520, 1250, 2300), (.7, .6, .4), (.02, .014, .008), .0004, .15)*.7+burst(r, int(.25*SR), 1500, 6000, .004)*.4, .10+.05*r.random())[:n], SR


# ==================================================================================================== Pennington & Son
@sound('pn_crust', 4, level=-15, near=1, reach=12, bend=.05)
def pn_crust(r, i):
    """A crust that has been told to wait."""
    n = int(.42*SR)
    t = t_(n)
    x = bp(dust(r, n, SR, 5200*np.exp(-((t-.05)/.045)**2)+1500*np.exp(-((t-.20)/.07)**2), 1., 1.6), SR, 900, 7000)*2.2
    return x+thud(r, n, 210, .015)*.25, SR


@sound('pn_peck', 4, level=-24, near=1, reach=8, bend=.06)
def pn_peck(r, i):
    n = int(.09*SR)
    return struck(r, n, SR, (1900, 3300, 5200), (.7, .6, .4), (.008, .006, .004), .0003, .15)+burst(r, n, 2500, 8000, .002)*.5, SR


@sound('pn_chirp', 4, level=-17, near=1, reach=18, bend=.04)
def pn_chirp(r, i):
    """A sparrow says what it says."""
    x = np.zeros(int(.75*SR))
    at = .01
    for k in range(2 if i < 2 else 3):
        m = int(r.uniform(.07, .10)*SR)
        q = np.linspace(0, 1, m)
        f = r.uniform(3300, 3900)*(1+.32*np.sin(np.pi*np.clip(q*1.5, 0, 1))-.30*q)
        ph = np.cumsum(f)/SR
        x = late(x, (np.sin(TAU*ph)+.30*np.sin(TAU*2*ph)+.12*np.sin(TAU*3*ph))*np.sin(np.pi*q)**.7*(1+.4*np.sin(TAU*95*q*m/SR)), at)[:len(x)]
        at += r.uniform(.15, .24)
    return x, SR


@sound('pn_iron', 3, level=-11, near=2, reach=26, bend=.03)
def pn_iron(r, i):
    """Three stone of cast iron on a hinge from 1911."""
    n = int(1.3*SR)
    t = t_(n)
    f = 300+120*np.sin(TAU*1.1*t+i)+50*np.sin(TAU*3.7*t)
    x = bp(np.sign(np.sin(TAU*np.cumsum(f)/SR))*(1+.4*r.standard_normal(n)), SR, 380, 2600)*np.exp(-((t-.38)/.20)**2)*.12
    return late(x, struck(r, int(.9*SR), SR, (118, 262, 415, 690, 1130, 1900), (1., .9, .7, .5, .35, .2), (.22, .16, .12, .08, .05, .03), .0012, .05)+thud(r, int(.9*SR), 70, .06), .66)[:n], SR


@sound('pn_scrape', 3, level=-15, near=2, reach=18, bend=.04)
def pn_scrape(r, i):
    """Ash wood over hot brick, in, and out again heavier."""
    n = int(2.3*SR)
    t = t_(n)
    g = np.exp(-((t-.35)/.22)**2)+1.2*np.exp(-((t-1.45)/.42)**2)
    return bp(r.standard_normal(n), SR, 380, 2300)*g*.6+bp(dust(r, n, SR, 300*g, 1., 2.), SR, 700, 4000)*.8, SR


@sound('pn_hum', 1, level=-27, near=3, reach=22, bend=0., loop=True)
def pn_hum(r, i):
    """The girl at the table: she knows the tune and not the words. Sixteen bars of nobody's song, on a circle."""
    from sound_rooms_a import tune, voice
    beat = .50
    notes = tune('D4:1.5 E4:.5 F#4:1 A4:1 B4:1.5 A4:.5 F#4:2 G4:1.5 F#4:.5 E4:1 D4:1 E4:3 -:1 D4:1.5 E4:.5 F#4:1 A4:1 B4:1 D5:1 A4:2 G4:1 F#4:1 E4:1 C#4:1 D4:3 -:5 '
                 'F#4:1 G4:1 A4:2 F#4:1 E4:1 D4:2 E4:1 F#4:1 G4:1 E4:1 F#4:3 -:9')
    n = int(sum(b for _, _, b in notes)*beat*SR)
    y = voice(r, notes, beat, .84, .05, 'mumwmu')[:n]
    x = np.zeros(n)
    x[:len(y)] = y
    y = in_room(lp(x, SR, 2100), room(r, SR, .9, 2600), .55, .5, loop=True)
    return y, SR


# ==================================================================================================== Tolliver's Toys
def _rails(r, seconds, v):
    """Small wheels over joints: v metres a second, a joint every nine inches; on a circle."""
    n = int(seconds*SR)
    t = t_(n)
    x = np.zeros(n)
    joint = .228
    beats = int(round(seconds*v/joint))
    for k in range(beats):
        at = k*seconds/beats
        for lag, g in ((0, 1.), (.044/v, .8), (.285/v, .5), (.33/v, .45), (.555/v, .35)):
            y = struck(r, int(.07*SR), SR, (820, 1750, 2900, 4300), (.7, .8, .5, .3), (.010, .007, .005, .003), .0004, .1)*g*r.uniform(.7, 1.1)
            i = int(((at+lag) % seconds)*SR)
            m = min(len(y), n-i)
            x[i:i+m] += y[:m]
            if m < len(y):
                x[:len(y)-m] += y[m:]
    f = np.fft.rfft(r.standard_normal(n))
    q = np.fft.rfftfreq(n, 1/SR)
    roll = np.fft.irfft(f*np.exp(-.5*(np.log2(np.maximum(q, 1)/(900+700*v))/.8)**2), n)
    roll /= np.abs(roll).max()
    turns = max(1, round(seconds*v/(TAU*.019)/2))             # her rods: a tick a turn
    rod = np.clip(np.sin(TAU*turns/seconds*t), 0, 1)**8
    hum = np.sin(TAU*round(seconds*(150+190*v))/seconds*t)+.4*np.sin(TAU*round(seconds*(450+570*v))/seconds*t)
    return x+roll*(.16+.10*rod)+hum*.030


@sound('tt_run0', 1, level=-25, near=1.5, reach=15, bend=0., loop=True)
def tt_run0(r, i):
    """Harold's line at a walk."""
    return _rails(r, 6.0, .38), SR


@sound('tt_run1', 1, level=-22, near=1.5, reach=18, bend=0., loop=True)
def tt_run1(r, i):
    """The same with somebody else at the regulator."""
    return _rails(r, 6.0, .84), SR


@sound('tt_whistle', 2, level=-15, near=2, reach=26, bend=.0, fine=True)
def tt_whistle(r, i):
    """Two reeds in a tin tube: number 7."""
    n = int((1.1 if i == 0 else .6)*SR)
    t = t_(n)
    env = ease(np.clip(t/.03, 0, 1))*ease(np.clip((n/SR-t)/.10, 0, 1))
    x = sum(a*np.sin(TAU*f*(1+.004*np.sin(TAU*6*t)-.02*np.exp(-t/.03))*t+p) for f, a, p in ((1318, 1., 0), (1568, .9, 1), (2637, .2, 2), (3140, .16, .5)))
    return in_room(x*env+bp(r.standard_normal(n), SR, 2000, 6000)*env*.14, room(r, SR, .30), 1., .14), SR


@sound('tt_lever', 2, level=-14, near=1, reach=14, bend=.04)
def tt_lever(r, i):
    n = int(.4*SR)
    return late(burst(r, n, 400, 3000, .01)*.7, thud(r, int(.3*SR), 140, .025)+struck(r, int(.3*SR), SR, (520, 1240, 2300), (.7, .6, .4), (.04, .03, .02), .0006, .1), .11)[:n], SR


@sound('tt_bell', 2, level=-17, near=2, reach=20, bend=.01, fine=True)
def tt_bell(r, i):
    """The Halt has a bell the size of a thimble."""
    n = int(1.5*SR)
    x = ring(r, n, (2093, 2093*2.41, 2093*4.3), .45, (1., .4, .15))
    return late(x, ring(r, int(1.2*SR), (2093, 2093*2.41, 2093*4.3), .40, (1., .4, .15))*.7, .22)[:n], SR


@sound('tt_creak', 3, level=-14, near=1, reach=16, bend=.05)
def tt_creak(r, i):
    """Ash bows on a pine floor, four times over and back."""
    n = int(3.6*SR)
    t = t_(n)
    x = np.zeros(n)
    for k in range(4):
        a = .10+.85*k
        m = int(.42*SR)
        q = t_(m)
        f = (210+40*(k % 2))*(1+.5*np.sin(np.pi*q/.42))
        y = bp(np.sign(np.sin(TAU*np.cumsum(f*(1+.10*r.standard_normal(m)))/SR)), SR, 300, 1900)*np.sin(np.pi*q/.42)**2*.7**k
        x = late(x, y*.35, a)[:n]
        x = late(x, thud(r, int(.2*SR), 88, .04)*.6*.7**k, a+.36)[:n]
    return x*np.clip((3.6-t)/.2, 0, 1), SR


@sound('tt_wind', 2, level=-18, near=1, reach=12, bend=.04)
def tt_wind(r, i):
    """Seven turns of a key."""
    x = np.zeros(int(1.0*SR))
    for k in range(7):
        for j in range(4):
            x = late(x, struck(r, int(.04*SR), SR, (2400, 3900, 5600), (.6, .7, .4), (.004, .003, .002), .0002, .1)*(.6+.4*r.random()), .02+k*.13+j*.022)[:len(x)]
    return x, SR


@sound('tt_tick', 4, level=-22, near=1, reach=8, bend=.05)
def tt_tick(r, i):
    n = int(.08*SR)
    return struck(r, n, SR, (1500, 2900, 4700), (.7, .6, .4), (.008, .005, .003), .0003, .12)+burst(r, n, 900, 4000, .003)*.5, SR


@sound('tt_box', 2, level=-16, near=1, reach=12, bend=.04)
def tt_box(r, i):
    """The lid off, twelve boats out of a cloth."""
    n = int(1.2*SR)
    x = bp(r.standard_normal(n), SR, 700, 3600)*np.exp(-((t_(n)-.16)/.09)**2)*.5
    for k in range(9):
        x = late(x, struck(r, int(.09*SR), SR, (980, 2050, 3500), (.6, .7, .5), (.012, .008, .005), .0004, .2)*r.uniform(.4, 1.), .38+.08*k+.03*r.random())[:n]
    return x, SR


@sound('tt_cast', 3, level=-17, near=1, reach=12, bend=.05)
def tt_cast(r, i):
    """Tin over varnish, going out."""
    n = int(1.3*SR)
    t = t_(n)
    return bp(r.standard_normal(n), SR, 1100, 4200)*ease(np.clip(t/.1, 0, 1))*np.clip((1.3-t)/.7, 0, 1)*.4+late(np.zeros(n), struck(r, int(.1*SR), SR, (1200, 2500, 4100), (.7, .6, .4), (.014, .009, .006), .0004, .1), .02)[:n], SR


@sound('tt_topspin', 1, level=-16, near=1, reach=16, bend=0., fine=True)
def tt_topspin(r, i):
    """A humming top: a chord that lives as long as it stands, and then a small dance on its side."""
    n = int(8.2*SR)
    t = t_(n)
    v = np.clip(1-t/8.4, 0, 1)**.35
    up = ease(np.clip(t/.5, 0, 1))
    x = sum(a*np.sin(TAU*np.cumsum(f*v)/SR+p) for f, a, p in ((392, 1., 0), (493.9, .8, 1), (587.3, .8, 2), (784, .25, 3)))*up*np.clip((7.0-t)/2.2, 0, 1)*(1+.14*np.sin(TAU*7*t*v))
    for k in range(9):
        x = late(x, struck(r, int(.12*SR), SR, (760, 1660, 2900, 4300), (.7, .8, .5, .3), (.03, .02, .012, .008), .0005, .1)*(1.6-.12*k), 6.9+.125*k-.004*k*k)[:n]
    return x, SR
