"""What the rooms sound like (rooms.py, src/city_rooms.cpp): latches and bells of doors, tills, glasses, kettles, talk behind a wall,
a fire, machines that take money. Everything is computed, as in sound_short.py."""
import math

import numpy as np

from sound_kit import TAU, bp, bubbles, dust, ease, hp, in_room, lp, people, room, sound, struck
from sound_short import SR, burst, late, thud, t_


def ring(r, n, f, tau, amps=None, up=.0006, sr=SR):
    """Partials of a small bell, a glass, a cup."""
    t = t_(n, sr)
    x = np.zeros(n)
    for i, q in enumerate(f):
        x += (amps[i] if amps else .8**i)*np.sin(TAU*q*t+r.random()*6)*np.exp(-t/(tau/(1+.55*i)))
    return x*np.minimum(1, t/up)


@sound('room_latch', 4, level=-13, near=2, reach=22, bend=.05)
def room_latch(r, i):
    n = int(.32*SR)
    x = burst(r, n, 1400, 5200, .004)*1.2+struck(r, n, SR, (620, 1180, 2100, 3300), (.6, .8, .6, .4), (.012, .010, .007, .005), .0003, .1)
    x = late(x, burst(r, n//2, 900, 4200, .006)*.9, .07+.03*r.random())
    # hinges want oil
    t = t_(int(.5*SR))
    f = 420+160*np.sin(TAU*1.3*t+r.random()*6)+60*r.random()
    s = np.sign(np.sin(TAU*np.cumsum(f)/SR))*np.exp(-((t-.25)/.14)**2)
    return late(x, bp(s*r.uniform(.05, .14), SR, 500, 3000), .10), SR


@sound('room_door', 4, level=-10, near=2, reach=30, bend=.05)
def room_door(r, i):
    n = int(.6*SR)
    x = thud(r, n, r.uniform(62, 78), .05)*1.1+burst(r, n, 120, 900, .03)*.9
    x = late(x, burst(r, n//2, 1500, 5200, .004)*.8, .012)
    return in_room(late(x, struck(r, n//2, SR, (700, 1300, 2300), (.6, .7, .4), (.012, .01, .006), .0003, .1)*.5, .03), room(r, SR, .35), 1., .18), SR


@sound('shop_bell', 3, level=-15, near=2, reach=26, bend=.02)
def shop_bell(r, i):
    """On its spring over the door."""
    n = int(1.7*SR)
    x = np.zeros(n)
    f0 = 2350*(1+.02*i)
    at, gap = 0., .085
    for k in range(7):
        x = late(x, ring(r, int(.9*SR), (f0, f0*2.41, f0*4.1), .34, (1., .5, .2))*(.78**k), at)[:n]
        at += gap
        gap *= 1.1+.1*r.random()
    return x, SR


@sound('till', 4, level=-13, near=2, reach=22, bend=.03)
def till(r, i):
    """Four keys, a printer, a drawer with a bell."""
    x = np.zeros(int(1.9*SR))
    at = 0.
    for k in range(r.integers(3, 6)):
        t = t_(int(.07*SR))
        x = late(x, np.sign(np.sin(TAU*2080*t))*.10*np.minimum(1, (.07-t)/.004)+burst(r, len(t), 900, 5200, .003)*.4, at)
        at += r.uniform(.11, .22)
    n = int(.34*SR)
    x = late(x, bp(np.sign(np.sin(TAU*46*t_(n)))*r.standard_normal(n), SR, 700, 4200)*.22, at+.05)
    at += .45
    x = late(x, burst(r, int(.3*SR), 160, 1400, .03)*1.1+thud(r, int(.3*SR), 88, .03)*.8, at)
    x = late(x, ring(r, int(.7*SR), (2790, 5600, 8100), .22, (1., .4, .2))*.35, at)
    for k in range(6):
        x = late(x, ring(r, int(.12*SR), (r.uniform(4200, 7600), r.uniform(7800, 11000)), .03)*.25, at+.05+.05*k*r.random())
    return x, SR


@sound('glasses', 5, level=-16, near=2, reach=20, bend=.05)
def glasses(r, i):
    x = np.zeros(int(.9*SR))
    for k in range(r.integers(1, 4)):
        f = r.uniform(1500, 2600)
        x = late(x, ring(r, int(.5*SR), (f, f*2.32, f*4.2, f*6.4), .12, (1., .8, .5, .3))+burst(r, int(.5*SR), 3000, 9000, .002)*.5, .02+.26*k*r.random(), r.uniform(.4, 1.))
    return x, SR


@sound('pull_pint', 3, level=-17, near=2, reach=16, bend=.03)
def pull_pint(r, i):
    """Three pulls of a beer engine, and the glass filling."""
    n = int(4.6*SR)
    x = np.zeros(n)
    for k in range(3):
        m = int(1.25*SR)
        t = np.linspace(0, 1, m)
        flow = bubbles(r, m, SR, 420, 500+260*k, 2100+500*k, .07, .5)[:m]*np.sin(np.pi*t)**.6+bp(r.standard_normal(m), SR, 900, 3800)*.10*np.sin(np.pi*t)
        x = late(x, flow, .10+k*1.4)[:n]
        x = late(x, thud(r, int(.2*SR), 120, .02)*.35+burst(r, int(.2*SR), 500, 2500, .006)*.3, .04+k*1.4)[:n]
    return x, SR


@sound('cups', 5, level=-16, near=2, reach=18, bend=.05)
def cups(r, i):
    x = np.zeros(int(.8*SR))
    for k in range(r.integers(1, 4)):
        f = r.uniform(1050, 1900)
        x = late(x, ring(r, int(.35*SR), (f, f*1.58, f*2.7, f*4.4), .05, (1., .9, .6, .4))+burst(r, int(.35*SR), 2200, 7000, .002)*.6, .24*k*r.random(), r.uniform(.4, 1.))
    return x, SR


@sound('plates', 4, level=-14, near=2, reach=20, bend=.05)
def plates(r, i):
    x = np.zeros(int(1.1*SR))
    for k in range(r.integers(3, 6)):
        f = r.uniform(620, 1250)
        x = late(x, ring(r, int(.4*SR), (f, f*1.72, f*2.9, f*4.7), .07, (1., .8, .7, .4))+burst(r, int(.4*SR), 1500, 6000, .003)*.8, .11*k+.05*r.random(), r.uniform(.4, 1.))
    return x, SR


@sound('kettle', 2, level=-14, near=2, reach=24, bend=.02)
def kettle(r, i):
    """The steam pipe of a cafe's urn finding its milk."""
    n = int(3.4*SR)
    t = t_(n)
    env = ease(np.clip(t/.15, 0, 1))*ease(np.clip((3.4-t)/.3, 0, 1))
    hiss = hp(r.standard_normal(n), SR, 2600)*.35+bp(r.standard_normal(n), SR, 900, 2600)*.5
    screech = np.sin(TAU*np.cumsum(1500+500*ease(np.clip(t/2.6, 0, 1))+90*np.sin(TAU*13*t))/SR)*.10*ease(np.clip((t-.3)/.6, 0, 1))
    return (hiss*(1-.35*ease(np.clip(t/2.5, 0, 1)))+screech+bubbles(r, n, SR, 260, 300, 1200, .05, .5)[:n])*env, SR


@sound('paper_bag', 4, level=-17, near=2, reach=14, bend=.05)
def paper_bag(r, i):
    n = int(.9*SR)
    t = t_(n)
    g = np.interp(t, np.linspace(0, .9, 12), r.random(12)**2*np.r_[.3, np.ones(9), .5, 0])
    return hp(dust(r, n, SR, 2600*g+60, 1., 2.2), SR, 1700)*2+bp(r.standard_normal(n), SR, 1500, 7000)*g*.12, SR


@sound('bell_last', 2, level=-4, near=2, reach=60, bend=.01)
def bell_last(r, i):
    """Last orders: a hand on the rope, a landlord's voice is left to the subtitle."""
    n = int(4.2*SR)
    x = np.zeros(n)
    for k in range(6 if i == 0 else 4):
        f = 1180
        x = late(x, ring(r, int(2.4*SR), (f, f*2.0, f*2.76, f*4.07, f*5.4), 1.0, (1., .7, .55, .3, .18))+burst(r, int(2.4*SR), 2500, 8000, .003)*.3, .02+k*.31, r.uniform(.8, 1.))[:n]
    return x, SR


@sound('coin_in', 4, level=-13, near=1, reach=18, bend=.04)
def coin_in(r, i):
    x = np.zeros(int(1.0*SR))
    at = 0.
    for k in range(6):
        f = r.uniform(3600, 5200)
        x = late(x, ring(r, int(.12*SR), (f, f*1.52, f*2.3), .02+.012*k, (1., .7, .4))+burst(r, int(.12*SR), 1200, 5000, .002)*.6, at, .5+.1*k)
        at += r.uniform(.05, .11)
    return late(x, thud(r, int(.2*SR), 160, .02)*.8+burst(r, int(.2*SR), 700, 3600, .008), at), SR


@sound('fruit_spin', 2, level=-13, near=1, reach=26, bend=.0)
def fruit_spin(r, i):
    """Stepper motors and a tune of eight notes that belongs to nobody."""
    n = int(2.7*SR)
    t = t_(n)
    x = bp(np.sign(np.sin(TAU*np.cumsum(np.full(n, 128.))/SR)), SR, 200, 2400)*.16
    notes = [0, 4, 7, 12, 11, 7, 9, 14, 12, 7, 4, 2, 0]
    for k, m in enumerate(notes):
        f, d = 523.25*2**(m/12), int(.17*SR)
        q = t_(d)
        x = late(x, np.sign(np.sin(TAU*f*q))*np.exp(-q/.09)*.15, .04+k*.18)[:n]
    return lp(x, SR, 5200)*np.minimum(1, (2.7-t)/.05), SR


@sound('fruit_stop', 3, level=-12, near=1, reach=18, bend=.04)
def fruit_stop(r, i):
    n = int(.22*SR)
    return thud(r, n, 130, .02)*1.1+burst(r, n, 500, 3000, .007)+struck(r, n, SR, (900, 1700, 2900), (.5, .6, .4), (.012, .01, .006), .0003, .1)*.6, SR


@sound('fruit_pay', 2, level=-8, near=1, reach=32, bend=.0)
def fruit_pay(r, i):
    """Coins into a steel tray, a fanfare with no shame."""
    n = int(3.4*SR)
    x = np.zeros(n)
    for k in range(30):
        f = r.uniform(3300, 6200)
        x = late(x, ring(r, int(.2*SR), (f, f*1.47, f*2.2), .045, (1., .7, .5))+burst(r, int(.2*SR), 900, 4200, .004)*.9, .5+k*.085+.02*r.random(), r.uniform(.5, 1.))[:n]
    for k, m in enumerate((0, 4, 7, 12, 7, 12, 16)):
        q = t_(int(.2*SR))
        x = late(x, np.sign(np.sin(TAU*659.3*2**(m/12)*q))*np.exp(-q/.12)*.22, k*.11)[:n]
    return x, SR


@sound('dart', 4, level=-14, near=2, reach=18, bend=.05)
def dart(r, i):
    n = int(.25*SR)
    return thud(r, n, r.uniform(150, 190), .014)*1.2+burst(r, n, 350, 1900, .008)*.9, SR


@sound('room_chair', 3, level=-15, near=2, reach=14, bend=.05)
def room_chair(r, i):
    n = int(.7*SR)
    t = t_(n)
    x = bp(dust(r, n, SR, 900*np.exp(-((t-.2)/.12)**2)+5, 1., 2.), SR, 250, 1600)*2
    return late(x, thud(r, int(.2*SR), 95, .025), .40), SR


# ---------------------------------------------------------------------------------------------------- for ever
@sound('room_talk', 1, level=-19, near=3, reach=30, bend=0., loop=True)
def room_talk(r, i):
    """A dozen people in a low room: nobody can be understood."""
    x = people(r, SR, 24., 12, .30)
    for k in range(9):
        f = r.uniform(1500, 2600)
        q = ring(r, int(.4*SR), (f, f*2.3, f*4.2), .1, (1., .7, .4))*np.abs(x).max()*.10
        at = int(r.random()*(len(x)-len(q)))
        x[at:at+len(q)] += q
    return in_room(x, room(r, SR, .45), 1., .35, loop=True), SR


@sound('room_hum', 1, level=-34, near=2, reach=14, bend=0., loop=True)
def room_hum(r, i):
    """A cooler under the counter and a tube that sings."""
    n = int(8*SR)
    t = t_(n)
    x = sum(a*np.sin(TAU*f*t+p) for f, a, p in ((50, 1., 0), (100, .8, 1), (150, .25, 2), (200, .3, .5), (300, .12, 2), (400, .10, 1), (3150, .012, 0)))
    f = np.fft.rfft(r.standard_normal(n))
    f[int(8*900):] = 0
    f[:int(8*90)] = 0
    return x+np.fft.irfft(f, n)*.6, SR


@sound('room_fire', 1, level=-22, near=2, reach=14, bend=0., loop=True)
def room_fire(r, i):
    """Coals: a breath, and now and then a crack."""
    n = int(14*SR)
    f = np.fft.rfft(r.standard_normal(n))
    q = np.fft.rfftfreq(n, 1/SR)
    x = np.fft.irfft(f/np.maximum(q, 40)**.9*(q < 1400), n)
    x = x/np.abs(x).max()*.5
    for k in range(60):
        b = burst(r, int(.05*SR), r.uniform(700, 1600), r.uniform(2600, 7000), r.uniform(.001, .006))*r.random()**3*1.4
        at = int(r.random()*(n-len(b)))
        x[at:at+len(b)] += b
    return x, SR


assert math
