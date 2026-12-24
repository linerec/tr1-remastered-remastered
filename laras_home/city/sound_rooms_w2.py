"""The second wave's houses (police, casualty, post office, station, newsroom, hotel, cinema) and what police, ambulance, bus and cars say.
The rooms play these by name. Everything is computed, see sound_kit.py."""
import math

import numpy as np

from sound_kit import (TAU, bp, bubbles, damp, drift, dust, ease, engine, high, hp, hump, in_room, lp, people, put, room, shape, sound, struck, sweep, talk)
from sound_long import rows, unit
from sound_short import SR, bell, burst, late, t_, thud


def tone(n, f, sr=SR, amps=(1.,)):
    t = t_(n, sr)
    return sum(a*np.sin(TAU*f*k*t) for k, a in enumerate(amps, 1))


def ping(n, f, tau, sr=SR, amps=(1., .35, .12), stretch=1.):
    """One clean note that dies: a chime of metal bars (stretch 2.76) or of a loudspeaker (1)."""
    t = t_(n, sr)
    return sum(a*np.sin(TAU*f*(1 if k == 0 else (k+1)*stretch if stretch == 1 else stretch**k)*t)*np.exp(-t/tau*(1+.9*k)) for k, a in enumerate(amps))*np.minimum(1, t/.002)*ease((n/sr-t)/.25)


def steel(r, n, f0, k=1., ring=1., wide=.0006):
    """A heavy plate or a door of it: many modes from f0 up."""
    f = f0*np.array((1., 1.59, 2.14, 2.65, 3.16, 3.9, 4.8, 6.1, 7.7, 9.6, 12.3, 15.5))*r.uniform(.97, 1.03, 12)
    return struck(r, n, SR, f, (300/f)**.18, damp(f, 7/ring, .0032/ring), wide, .01)*k


def hall(r, rt, bright=2600.):
    return room(r, SR, rt, bright, .018)


def crowd_far(r, seconds, many, rt, bright, loud=0.):
    """Voices in a big room, none of them near: the room says more of it than they do."""
    x = unit(people(r, SR, seconds, many, .2, loud, .08))
    return in_room(x, hall(r, rt, bright), .25, 1., True)


# ------------------------------------------------------------------------------------------------- rooms as such
@sound('amb_ward', level=-29, near=3, reach=30, bend=0, loop=True, rate=22050)
def amb_ward(r, i):
    """Casualty at any hour: tubes, a ventilator behind a grille, castors two corridors off, a telephone nobody is nearest to."""
    n = int(26*SR)
    t = np.arange(n)/SR
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 260, 1.2)+.25*hump(f, 1700, 1.)))*(1+.05*drift(r, n, SR, .3))
    x += sum(a*np.sin(TAU*round(f*26)/26*t+k) for k, (f, a) in enumerate(((100, .5), (200, .30), (300, .22), (400, .12), (500, .08), (700, .05))))*.55
    far = np.zeros(n)
    for at, d in ((3.5, 5.), (16.5, 4.)):                   # a trolley goes by out there
        m = int(d*SR)
        q = unit(shape(r.standard_normal(m), SR, lambda f: hump(f, 420, .9)))+unit(shape(dust(r, m, SR, 26, 1, 2), SR, lambda f: hump(f, 1300, .8)))*.5
        put(far, q*np.sin(math.pi*np.arange(m)/m)**2, at*SR, .55)
    for k in range(3):
        m = int(.42*SR)
        put(far, warble(m, 1050, 1320, 17)*.5, (11.+k*1.9)*SR, .5)
    return x+in_room(far, hall(r, 1.1, 1500), .15, .8, True), SR


@sound('gr_bell', 2, level=-9, near=2, reach=40, bend=.003, fine=True)
def gr_bell(r, i):
    """The Grand's bell on its marble: one clear note, polished every morning."""
    n = int(3.4*SR)
    x = struck(r, n, SR, (2093, 2097.5, 4310, 6890, 9820), (.7, .5, .30, .16, .07), (.95, .88, .40, .19, .09), .00016, .0)
    return in_room(late(thud(r, n, 310, .006)*.05, x, .009)[:n], hall(r, 1.3, 3800), 1., .10), SR


@sound('room_arcade', level=-19, near=3, reach=34, bend=0, loop=True, rate=22050)
def room_arcade(r, i):
    """Nobody plays, and the machines go on talking: each its own tune, far enough off to be one murmur, and somebody's coppers."""
    import sound_rooms_c as c
    n = int(29*SR)
    out = np.zeros(n)
    far = lambda x, lo, hi: bp(np.asarray(x), SR, lo, hi)       # noqa: E731  out of a cabinet, past two others
    for name, at, g, lo, hi in (('tune_patrol', 0., .50, 260, 2600), ('tune_kelp', 15.2, .42, 220, 1900), ('cab_start', 7.1, .30, 300, 2800), ('cab_over', 13.4, .26, 300, 2200), ('cab_life', 22.8, .24, 400, 2800),
                                ('cab_boom', 4.6, .30, 80, 900), ('cab_boom', 18.3, .26, 80, 800), ('cab_power', 25.7, .22, 400, 3000)):
        x, sr = getattr(c, name)(r, 0)
        from scipy.signal import resample_poly
        x = resample_poly(np.asarray(x, float), SR//500, sr//500) if sr != SR else np.asarray(x, float)
        put(out, unit(far(x, lo, hi))*g, at*SR)
    for at in (3.2, 9.7, 11.9, 20.4, 26.1):                                   # the pushers: a shelf slides, a few fall
        for k in range(r.integers(2, 7)):
            put(out, ping(int(.22*SR), r.uniform(3100, 6800), .035)*r.uniform(.1, .3), (at+.09*k+.06*r.random())*SR)
        put(out, bp(r.standard_normal(int(.8*SR)), SR, 200, 900)*np.hanning(int(.8*SR))*.10, (at-.7)*SR)
    t = np.arange(n)/SR
    hum = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 210, 1.1)+.2*hump(f, 1500, .8)))*.16+.10*np.sin(TAU*50*t)+.07*np.sin(TAU*100*t+1)+.012*np.sin(TAU*8000*t)
    return in_room(out, hall(r, .55, 2600), .45, .7, True)+hum, SR


@sound('amb_station', level=-26, near=3, reach=34, bend=0, loop=True, rate=22050)
def amb_station(r, i):
    """The police station's front hall: lino, a clock of the Office of Works, a radiator that has opinions."""
    n = int(24*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 190, 1.2)+.12*hump(f, 1200, 1.)))*.8
    far = np.zeros(n)
    for k in range(24):
        put(far, struck(r, 1500, SR, (1450, 2300, 3700), (1, .7, .4), (.006, .005, .003), .0002, .03), (k+.5)*SR, .55 if k % 2 else .45)
    for at in (2.2, 2.9, 7.7, 15.1, 15.3, 19.6):             # the pipes
        put(far, struck(r, 9000, SR, (610, 980, 1540, 2300), (1, .7, .4, .2), (.09, .06, .03, .02), .0004, .08), at*SR, r.uniform(.3, .9))
    put(far, unit(bubbles(r, int(2.4*SR), SR, 60, 240, 700, .2)), 12*SR, .10)
    put(far, unit(talk(r, SR, 4., 118, 1.02, .1)), 8.6*SR, .10)           # somebody, behind two doors
    return x+in_room(far, hall(r, 1.3, 2200), .35, .9, True), SR


@sound('amb_concourse', level=-20, near=4, reach=60, bend=0, loop=True, rate=22050)
def amb_concourse(r, i):
    """A booking hall under a roof: soles, cases, forty conversations about the same train."""
    n = int(28*SR)
    x = crowd_far(r, 28, 26, 2.3, 2100)[:n]
    far = np.zeros(n)

    def heel():
        return struck(r, 1600, SR, (240, 420, 700, 1200, 1900), (1, .8, .6, .4, .25), (.010, .008, .006, .004, .003), .0003, .1)
    for _ in range(9):                                      # nine people cross it
        at, gap, a = r.uniform(0, 26), r.uniform(.44, .62), r.uniform(.15, .6)
        for k in range(int(r.integers(6, 15))):
            put(far, heel(), (at+k*gap)*SR, a*r.uniform(.8, 1.1))
    put(far, unit(shape(dust(r, int(3*SR), SR, 40, 1, 2), SR, lambda f: hump(f, 700, .8)))*.4, 9*SR)
    return unit(x)+in_room(far, hall(r, 2.3, 2400), .3, 1.2, True)*.9, SR


@sound('amb_newsroom', level=-21, near=3, reach=32, bend=0, loop=True, rate=22050)
def amb_newsroom(r, i):
    """The Courier at four in the afternoon: keyboards, two telephones, somebody spelling a name."""
    n = int(26*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 300, 1.2)+.2*hump(f, 2500, .8)))*.5
    near_ = np.zeros(n)
    for _ in range(26):
        at, k = r.uniform(0, 26), int(r.integers(6, 40))
        a = r.uniform(.06, .5)
        for _ in range(k):
            put(near_, struck(r, 900, SR, (900, 1700, 2900, 4700), (.7, 1, .8, .5), (.005, .004, .003, .002), .0002, .15), at*SR, a*r.uniform(.5, 1))
            at += r.uniform(.07, .22)
    for at, f in ((4., 950), (6., 950), (17.5, 1180)):
        put(near_, warble(int(.8*SR), f, f*1.25, 15), at*SR, .16)
    p = unit(people(r, SR, 26, 9, .3, .05))
    return x+in_room(near_, hall(r, .6, 3000), .8, .5, True)+p[:n]*.75, SR


@sound('amb_foyer', level=-25, near=3, reach=34, bend=0, loop=True, rate=22050)
def amb_foyer(r, i):
    """Carpet, palms and money: one hears a cup being put down on the far side."""
    n = int(26*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 210, 1.2)))*.55
    p = crowd_far(r, 26, 9, 1.0, 1700)[:n]
    q = np.zeros(n)
    for _ in range(9):
        f = r.uniform(1900, 3300)
        put(q, struck(r, 9000, SR, (f, f*2.3, f*3.9), (1, .5, .25), (.05, .03, .015), .0002, .04), r.integers(n), .2*4**r.random())
    return x+unit(p)*.8+in_room(q, hall(r, 1.0, 3000), .4, .6, True)*.5, SR


@sound('amb_bank', level=-25, near=3, reach=30, bend=0, loop=True, rate=22050)
def amb_bank(r, i):
    """A public counter: people lower their voices before money, and one tube has been going to be changed since March."""
    n = int(26*SR)
    t = np.arange(n)/SR
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 240, 1.2)+.12*hump(f, 1500, 1.)))*.6
    x += sum(a*np.sin(TAU*100*k*t+k) for k, a in ((1, .30), (2, .34), (3, .22), (5, .14), (7, .08)))*(1+.25*np.sign(np.sin(TAU*round(.7*26)/26*t))*(np.sin(TAU*2/26*t) > .3))*.45
    return x+unit(crowd_far(r, 26, 8, 1.4, 1900)[:n])*.75, SR


@sound('amb_bakery', level=-23, near=3, reach=26, bend=0, loop=True, rate=22050)
def amb_bakery(r, i):
    """Behind the shop: the oven's burner, the mixer going round, trays."""
    n = int(24*SR)
    t = np.arange(n)/SR
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 130, 1.3)+.15*hump(f, 900, 1.)))*(1+.08*drift(r, n, SR, 2.))
    turn = .5+.5*np.sin(TAU*1.25*t)
    x += unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 520, .7)))*.35*turn**2+.25*np.sin(TAU*50*t)+.16*np.sin(TAU*100*t)
    q = np.zeros(n)
    for at in (3.1, 3.6, 11.4, 18.2, 18.5, 18.9):
        put(q, steel(r, 16000, 340, .5, .35, .0004), at*SR, r.uniform(.2, .6))
    return x+in_room(q, hall(r, .5, 3000), .7, .4, True), SR


@sound('amb_radio', level=-31, near=2, reach=18, bend=0, loop=True, rate=22050)
def amb_radio(r, i):
    """A studio: carpet on the walls. A ventilator that knows how to behave, a tape going round, somebody's chair, once a cartridge."""
    n = int(24*SR)
    t = np.arange(n)/SR
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 170, 1.1)+.10*hump(f, 1400, 1.)))*.7
    x += unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 3400, .6)))*.06*(1+.5*np.sin(TAU*round(3.1*24)/24*t))
    for at in (5.2, 16.9):                                  # in, and home
        put(x, struck(r, 5000, SR, (430, 860, 1500, 2600), (1, .8, .5, .3), (.018, .012, .008, .005), .0004, .06), at*SR, 1.1)
        put(x, thud(r, 4000, 118, .02), (at+.16)*SR, 1.3)
    for at in (9.4, 21.):                                   # a fader, all the way down
        put(x, bp(r.standard_normal(int(.5*SR)), SR, 1800, 6000)*np.sin(math.pi*np.arange(int(.5*SR))/(.5*SR)), at*SR, .12)
    return x, SR


@sound('amb_toys', level=-22, near=3, reach=26, bend=0, loop=True, rate=32000)
def amb_toys(r, i):
    """A railway under the ceiling, once round in sixteen seconds; clockwork; and a musical box that somebody has let run down."""
    n = int(32*SR)
    t = np.arange(n)/SR
    tin = lambda f: hump(f, 1500, .7)+.5*hump(f, 3800, .6)+.3*hump(f, 520, .6)
    train = unit(shape(r.standard_normal(n), SR, tin))*.35+unit(np.sign(np.sin(TAU*92*t))*.5+np.sin(TAU*184*t))*.16
    q = np.zeros(n)
    for k in range(int(32/.32)):                            # rail joints, two axles to each
        for d in (0, .055):
            put(q, struck(r, 1500, SR, (1150, 2100, 3700), (1, .8, .5), (.010, .007, .004), .0002, .05), (k*.32+d)*SR, r.uniform(.5, .8))
    near_ = .45+.55*np.cos(TAU*t/16)                        # it goes away and comes back
    x = (train+q*.9)*(.25+.75*near_**2)
    for k in range(int(9/.115)):                            # wound up by a child, and put down
        put(x, struck(r, 700, SR, (2600, 4300), (1, .6), (.003, .002), .0002, .08), (18+k*(.115+.0009*k))*SR, .30*(1-k/90))
    at = 4.
    notes = (0, 4, 7, 12, 11, 7, 4, 2, 5, 9, 7, 4, 0)
    for k, s_ in enumerate(notes):                          # slower and slower; the last ones have to be waited for
        f = 1046.5*2**(s_/12)
        put(x, struck(r, int(1.1*SR), SR, (f, f*2.76, f*5.4), (1, .25, .08), (.35, .12, .05), .0003, .002), at*SR, .30)
        at += .26*1.13**k
    return x, SR


@sound('amb_video', level=-24, near=3, reach=26, bend=0, loop=True, rate=32000)
def amb_video(r, i):
    """Four sets on one tape with the sound down: something is chased, somebody says something, nobody looks. One tape winds back."""
    n = int(30*SR)
    t = np.arange(n)/SR
    tv = np.zeros(n)
    for at, d, p in ((1., 3.2, 125), (5.6, 2.4, 205), (12., 3.6, 112), (19.4, 2.2, 190), (24., 3., 130)):
        put(tv, unit(talk(r, SR, d, p, 1. if p < 150 else .86, .35, 5.5)), at*SR, .8)
    for at, d in ((8.6, 3.), (16., 3.2), (27.2, 2.6)):      # cars, or the sea, or both
        m = int(d*SR)
        put(tv, unit(sweep(r.standard_normal(m), SR, 300+900*np.sin(math.pi*np.arange(m)/m), .9, 0))*np.sin(math.pi*np.arange(m)/m)**2, at*SR, .7)
    small = lambda f: high(f, 260, 2)*(1/np.sqrt(1+(f/3800)**6))
    tv = shape(tv, SR, small)
    x = unit(tv+.6*np.roll(tv, int(.011*SR))+.5*np.roll(tv, int(.019*SR)))*.55       # four of them, not quite in one place
    x += .10*np.sin(TAU*100*t)+.13*np.sin(TAU*200*t+1)+.09*np.sin(TAU*300*t+2)
    x += unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 260, 1.2)))*.30
    m = int(9*SR)                                           # rewind: up, along, and clack
    q = np.arange(m)/SR
    f = 210+520*ease(q/2.5)
    w = (np.sin(TAU*np.cumsum(f)/SR)+.5*np.sin(TAU*np.cumsum(f*2.02)/SR))*.4+unit(shape(r.standard_normal(m), SR, lambda g: hump(g, 1900, .7)))*.5
    put(x, w*ease(q/.6)*ease((9-q)/.15), 15*SR, .24)
    put(x, struck(r, 6000, SR, (380, 760, 1420, 2500), (1, .8, .5, .3), (.02, .014, .009, .005), .0005, .06), 24.05*SR, .7)
    return x, SR


def warble(n, a, b, rate, sr=SR):
    """The electronic bell of a desk telephone: two notes, turn and turn about."""
    t = t_(n, sr)
    f = np.where((t*rate) % 1 < .5, a, b)
    p = TAU*np.cumsum(f)/sr
    x = np.sin(p)+.33*np.sin(3*p)+.12*np.sin(5*p)
    return x*np.minimum(1, t/.01)*np.minimum(1, (n/sr-t)/.02)


# ------------------------------------------------------------------------------------------------- desks
@sound('phone_desk', 2, level=-9, near=2, reach=40, bend=0, rate=22050)
def phone_desk(r, i):
    """Burr-burr, as the exchange orders it: .4 on, .2 off, .4 on."""
    x = np.zeros(int(1.1*SR))
    a, b = ((1000, 1250), (820, 1090))[i]
    for at in (.0, .6):
        x = late(x, warble(int(.4*SR), a, b, 16.7), at+.005)
    x = shape(x, SR, lambda f: hump(f, 1900, 1.3))
    return in_room(x, room(r, SR, .35), 1, .25), SR


def key_down(r, n=2600, ring=1.):
    return struck(r, n, SR, (520, 980, 1750, 2900, 4600), (.8, 1, .9, .7, .5), (.016, .013, .009, .006, .004), .0002, .12)*ring+thud(r, n, 145, .012)*.5+burst(r, n, 1800, 8000, .003)*.6


@sound('typewriter', 5, level=-9, near=2, reach=34, bend=.03)
def typewriter(r, i):
    """Two fingers, a form in triplicate, and at the end of the line a bell and the carriage."""
    x, t = np.zeros(100), .01
    for k in range(int(r.integers(5, 14))):
        x = late(x, key_down(r), t, r.uniform(.7, 1.1))
        t += r.uniform(.09, .24)*(2.5 if r.random() < .12 else 1)
    if i % 2:
        x = late(x, ping(int(.9*SR), 2650, .24, stretch=2.71), t, .6)
        t += .35
        n = int(.42*SR)
        x = late(x, bp(dust(r, n, SR, 160, 1, 1.5), SR, 700, 6000)*1.4+burst(r, n, 300, 1800, .2, .02)*.3, t)
        x = late(x, thud(r, 5000, 88, .03)*1.4+key_down(r, 5000)*1.1, t+.42)
    return in_room(x, room(r, SR, .4), 1, .2), SR


@sound('printer_dot', 2, level=-10, near=2, reach=34, bend=.01)
def printer_dot(r, i):
    """Nine needles and a roll of paper with holes down its sides."""
    x, t = np.zeros(100), .01
    for k in range(5+2*i):
        d = r.uniform(.28, .62)
        n = int(d*SR)
        q = t_(n)
        s = np.sign(np.sin(TAU*r.uniform(880, 960)*q))*(.6+.4*(lp(r.standard_normal(n), SR, 40)*9 > 0))
        x = late(x, bp(s, SR, 700, 7000)*np.minimum(1, q/.004)*np.minimum(1, (d-q)/.004), t)
        x = late(x, burst(r, 2400, 500, 4200, .018)*.9+thud(r, 2400, 120, .012)*.4, t+d+.03)
        t += d+r.uniform(.07, .10)
    return x, SR


@sound('stamp', 4, level=-9, near=2, reach=26, bend=.05)
def stamp(r, i):
    """Pad, paper. The second one means it."""
    x = thud(r, 5000, 120, .014)*.5+burst(r, 5000, 250, 1800, .010)*.5
    return late(x, thud(r, 9000, 82, .030)*1.5+struck(r, 9000, SR, (190, 330, 560, 900), (1, .8, .6, .4), (.03, .022, .014, .009), .0009, .1)*.9+burst(r, 9000, 900, 4200, .004)*.4, r.uniform(.24, .34)), SR


@sound('pen_scratch', 3, level=-20, near=1, reach=8, bend=.06)
def pen_scratch(r, i):
    """The public's pen, on its chain."""
    n = int(r.uniform(.8, 1.5)*SR)
    t = t_(n)
    s = np.abs(np.sin(TAU*r.uniform(2.6, 3.4)*t+np.sin(TAU*.9*t)))**.6*(lp(r.standard_normal(n), SR, 5)*30 > -.5)
    return bp(r.standard_normal(n), SR, 2200, 7500, 1)*lp(s, SR, 40)+bp(dust(r, n, SR, 300, 1, 2), SR, 1500, 6000)*.5, SR


# ------------------------------------------------------------------------------------------------- police
@sound('cell_door', 2, level=-1, near=2, reach=60, bend=.03, rate=22050)
def cell_door(r, i):
    """Two hundredweight of it, shut by somebody who does this all day."""
    n = int(1.6*SR)
    x = steel(r, n, 92, 1.1, 1.3, .0012)+thud(r, n, 46, .09)*1.6+burst(r, n, 120, 1400, .02)*.8
    x = late(x, steel(r, int(.7*SR), 430, .5, .5, .0003), .07)[:n]
    return in_room(x, room(r, SR, 1.5, 1900), 1, .8), SR


@sound('cell_open', 2, level=-6, near=2, reach=40, bend=.03, rate=22050)
def cell_open(r, i):
    """Key, bolt, hinge."""
    x = late(keys(r, .5)*.6, struck(r, 3000, SR, (620, 1300, 2300, 3800), (.8, 1, .7, .4), (.02, .015, .01, .006), .0003, .1), .42)
    x = late(x, steel(r, int(.5*SR), 260, .9, .5, .0005)+thud(r, int(.5*SR), 74, .03), .86)
    d = 1.1
    n = int(d*SR)
    t = t_(n)
    f = 170+95*np.sin(math.pi*t/d)+7*np.sin(TAU*6*t)
    s = np.diff(np.floor(np.cumsum(f)/SR), prepend=0)*r.uniform(.6, 1.2, n)
    q = np.convolve(s, struck(r, 1800, SR, (390, 720, 1180, 1900), (.8, 1, .7, .4), (.012, .012, .008, .005), .0004, .15))[:n]*np.sin(math.pi*t/d)**.8
    return in_room(late(x, q*.35, 1.15), room(r, SR, 1.3, 1900), 1, .6), SR


@sound('cell_hatch', 2, level=-6, near=2, reach=34, bend=.04, rate=22050)
def cell_hatch(r, i):
    x = steel(r, int(.6*SR), 330, .9, .6, .0004)+burst(r, int(.6*SR), 400, 3000, .008)
    x = late(x, steel(r, int(.4*SR), 350, .35, .5, .0004), .09)
    return in_room(x, room(r, SR, 1.2, 2000), 1, .5), SR


def keys(r, d=.7):
    n = int(d*SR)
    x = np.zeros(n)
    for _ in range(int(26*d)):
        f = r.uniform(2100, 5600)
        x = late(x, struck(r, 2600, SR, (f, f*1.47, f*2.09), (1, .7, .4), (.030, .02, .012), .0001, .05), r.uniform(0, d*.8), .15*6**r.random())[:n]
    return x


@sound('keys_ring', 4, level=-14, near=1, reach=18, bend=.06)
def keys_ring(r, i):
    return keys(r, r.uniform(.4, .9)), SR


@sound('radio_police', 6, level=-11, near=1, reach=26, bend=.02, rate=16000)
def radio_police(r, i):
    """A set on a lapel: a click, a voice of which one gets the tune, a click. It is always about somebody else."""
    d = r.uniform(1.0, 2.4)
    v = unit(talk(r, SR, d, r.choice((105, 122, 190)), 1. if i % 3 else .86, .3, 6.))
    n = len(v)
    q = np.tanh(bp(v, SR, 420, 2700, 3)*2.4)*.75+bp(r.standard_normal(n), SR, 600, 2900)*.10
    hiss = bp(r.standard_normal(int(.16*SR)), SR, 500, 3200)
    x = late(burst(r, 900, 800, 3000, .004)*1.2, q, .05)
    x = late(x, hiss*ease(np.arange(len(hiss))[::-1]/SR/.03)*.7, .05+d)
    if i % 2:
        x = late(x, tone(int(.09*SR), 1750)*.35, .05+d+.17)
    return x, SR


@sound('handcuffs', 2, level=-11, near=1, reach=18, bend=.04)
def handcuffs(r, i):
    """Two ratchets. Nobody has ever needed to be told what it is."""
    x, t = np.zeros(100), .01
    for side in range(2):
        for k in range(int(r.integers(6, 10))):
            f = 2350+420*side
            x = late(x, struck(r, 1500, SR, (f, f*1.6, f*2.4), (1, .8, .5), (.007, .005, .003), .0001, .05), t, .5+.05*k)
            t += .021+.0016*k
        t += .42
    return late(x, keys(r, .3)*.3, .1), SR


@sound('tape_pull', 2, level=-15, near=1, reach=16, bend=.05)
def tape_pull(r, i):
    """Blue and white, off the roll, and then it flutters."""
    n = int(1.5*SR)
    t = t_(n)
    x = bp(dust(r, n, SR, 2600*ease(t/.1)*ease((1.0-t)/.15)+20, 1, 1.5), SR, 1200, 7500)
    f = bp(r.standard_normal(n), SR, 700, 4200)*np.maximum(0, np.sin(TAU*13*t))**3*ease((t-.95)/.1)*ease((1.5-t)/.3)
    return x+f*.8, SR


@sound('siren_ambulance', 1, level=6, near=10, reach=900, bend=0, rate=22050)
def siren_ambulance(r, i):
    """Quicker than the police's and higher: up and down four times a second, then the slow one, then again."""
    n = int(9*SR)
    t = t_(n)
    fast = 1050+430*np.sin(TAU*3.6*t-math.pi/2)
    k = (t/4.5) % 1*4.5
    slow = 620+880*np.where(k < .55, ease(k/.55), ease((4.5-k)/3.95)**1.5)
    f = np.where((t/4.5).astype(int) % 2 == 0, slow, fast)
    f = lp(np.r_[np.full(900, f[0]), f], SR, 45, 1)[900:]
    p = TAU*np.cumsum(f)/SR
    x = np.sin(p)+.45*np.sin(2*p+.4)+.42*np.sin(3*p)+.2*np.sin(4*p)+.16*np.sin(5*p)
    return bp(np.tanh(x*1.2), SR, 500, 5200, 1), SR


# ------------------------------------------------------------------------------------------------- the Infirmary
@sound('trolley_run', level=-12, near=2, reach=30, bend=0, loop=True, rate=22050)
def trolley_run(r, i):
    """Four castors on lino; one of them has made up its mind to go another way."""
    n = int(12*SR)
    t = np.arange(n)/SR
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 230, 1.)+.25*hump(f, 1100, .9)))*.8
    shimmy = np.maximum(0, np.sin(TAU*round(7.3*12)/12*t))**4*(.5+.5*np.sin(TAU*2/12*t))
    x += unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 900, .6)))*shimmy*.8
    f = np.array((1250, 1980, 3150, 4700))
    q = np.zeros(n)
    rows(r, q, lambda: struck(r, 2400, SR, f, (1, .8, .6, .3), (.02, .016, .01, .007), .0002, .06), 46, .08, .5)
    return x+q, SR


@sound('monitor_beep', 1, level=-17, near=2, reach=24, bend=0, rate=22050, fine=True)
def monitor_beep(r, i):
    """One beat of somebody's heart, as the machine sees it."""
    n = int(.11*SR)
    t = t_(n)
    return (np.sin(TAU*940*t)+.12*np.sin(TAU*1880*t))*np.minimum(1, t/.006)*np.minimum(1, (.11-t)/.012), SR


@sound('curtain', 3, level=-13, near=1, reach=20, bend=.05)
def curtain(r, i):
    """Eleven rings on a rail."""
    n = int(1.05*SR)
    t = t_(n)
    x = bp(r.standard_normal(n), SR, 1400, 7000, 1)*ease(t/.1)*ease((.95-t)/.2)*.25
    for k in range(11):
        x = late(x, struck(r, 1700, SR, (2100, 3400, 5200), (1, .8, .5), (.010, .008, .005), .0001, .12), .06+.075*k+r.uniform(-.015, .015), r.uniform(.4, 1))[:n]
    return x+bp(r.standard_normal(n), SR, 120, 600, 1)*np.exp(-((t-.5)/.25)**2)*.3, SR


@sound('cs_bong', 1, level=-13, near=3, reach=40, bend=0, rate=22050, fine=True)
def cs_bong(r, i):
    """Number forty-one. Soft, and falling, so that nobody hopes."""
    x = ping(int(1.6*SR), 659.3, .42, amps=(1., .22, .10, .03))
    return in_room(late(x, ping(int(1.8*SR), 523.3, .55, amps=(1., .22, .10, .03)), .42), room(r, SR, .9, 2400), 1, .22), SR


@sound('lift_ping', 1, level=-13, near=2, reach=34, bend=0, rate=22050, fine=True)
def lift_ping(r, i):
    return in_room(ping(int(1.5*SR), 1318.5, .38, stretch=2.76), room(r, SR, .8, 3000), 1, .2), SR


# ------------------------------------------------------------------------------------------------- the post office and the station
@sound('pr_slot', 3, level=-12, near=1, reach=18, bend=.06)
def pr_slot(r, i):
    """A card falls through brass into wood."""
    n = int(.6*SR)
    x = struck(r, n, SR, (1650, 2700, 4100), (.8, .6, .3), (.012, .009, .006), .0002, .1)*.6+bp(r.standard_normal(n), SR, 1200, 5000)*np.exp(-((t_(n)-.09)/.03)**2)*.25
    return late(x, struck(r, 6000, SR, (170, 290, 450, 760), (1, .9, .6, .3), (.03, .024, .016, .009), .0012, .08)*.8, .19), SR


@sound('pr_scale', 2, level=-14, near=1, reach=16, bend=.04)
def pr_scale(r, i):
    """The pan goes down and the needle thinks about it."""
    n = int(1.2*SR)
    t = t_(n)
    x = steel(r, n, 520, .6, .5, .0006)+thud(r, n, 96, .03)*.6
    s = np.sin(TAU*np.cumsum(330+60*np.exp(-t/.4)*np.sin(TAU*5.2*t))/SR)*np.exp(-t/.35)*np.abs(np.sin(TAU*2.6*t))
    return x+bp(s, SR, 250, 2400)*.25, SR


@sound('pr_chime', 1, level=-12, near=3, reach=44, bend=0, rate=22050, fine=True)
def pr_chime(r, i):
    """Cashier number three, please. The voice was too dear."""
    x = ping(int(1.4*SR), 880., .34)
    return in_room(late(x, ping(int(1.6*SR), 698.5, .45), .34), room(r, SR, 1.2, 2600), 1, .25), SR


@sound('pr_flap', 3, level=-9, near=3, reach=50, bend=.03)
def pr_flap(r, i):
    """One row of the board makes up its mind."""
    n = int(1.3*SR)
    x = np.zeros(n)
    for c in range(11):
        t, end = r.uniform(0, .1), r.uniform(.5, 1.15)
        f = r.uniform(.94, 1.06)
        while t < end:
            x = late(x, struck(r, 1000, SR, np.array((780, 1420, 2350, 3900))*f, (1, .9, .7, .4), (.005, .004, .003, .002), .0002, .06), t, r.uniform(.3, .6))[:n]
            t += .062
    return in_room(x, hall(r, 1.8, 2600), 1, .4), SR


@sound('pr_ticket', 3, level=-9, near=1, reach=26, bend=.04)
def pr_ticket(r, i):
    """Edmondson's press, 1850: ker, chunk."""
    n = int(.6*SR)
    x = struck(r, n, SR, (410, 760, 1300, 2300), (.8, 1, .7, .4), (.02, .015, .01, .006), .0004, .06)+thud(r, n, 105, .02)*.6
    return late(x, struck(r, 9000, SR, (260, 510, 880, 1500, 2700), (1, 1, .8, .5, .3), (.04, .03, .02, .012, .007), .0005, .06)*1.4+thud(r, 9000, 78, .035)*1.3, .13), SR


@sound('pr_flash', 1, level=-11, near=1, reach=22, bend=0)
def pr_flash(r, i):
    """It winds itself up, and just when one has blinked: pop."""
    n = int(2.3*SR)
    t = t_(n)
    f = 2300+9200*ease(t/1.7)
    x = np.sin(TAU*np.cumsum(f)/SR)*(f < 15000)*.12*ease(t/.3)*(t < 1.9)
    return late(x, burst(r, 6000, 600, 9000, .006, .0003)*1.3+thud(r, 6000, 130, .012), 1.9)[:int(2.5*SR)], SR


@sound('pr_strip', 1, level=-15, near=1, reach=14, bend=.03)
def pr_strip(r, i):
    n = int(1.4*SR)
    t = t_(n)
    x = bp(np.sign(np.sin(TAU*58*t)), SR, 200, 1800)*.18*(t < .95)*ease(t/.05)
    return x+late(np.zeros(n), bp(r.standard_normal(9000), SR, 900, 5000)*np.exp(-t_(9000)/.05)*.5+struck(r, 9000, SR, (640, 1200, 2100), (1, .7, .4), (.02, .012, .008), .0004, .1), 1.0)[:n], SR


@sound('pr_weigh', 1, level=-11, near=1, reach=22, bend=0)
def pr_weigh(r, i):
    """A penny, wheels, and a card with your fate on it."""
    x = np.zeros(int(2.6*SR))
    for k, at in enumerate((0, .11, .19, .24)):
        x = late(x, struck(r, 5000, SR, (2900, 4700, 6900), (1, .7, .4), (.05, .03, .02), .0001, .06), at, .8*.7**k)[:len(x)]
    t = .5
    while t < 1.9:
        x = late(x, struck(r, 1600, SR, (680, 1250, 2200), (1, .8, .5), (.010, .008, .005), .0003, .06), t, .5)[:len(x)]
        t += .052+.05*ease((t-1.3)/.6)
    x = late(x, steel(r, 9000, 480, .5, .3), 2.0)
    return late(x, struck(r, 5000, SR, (420, 800, 1500), (1, .7, .4), (.02, .014, .008), .0006, .1), 2.3), SR


@sound('pr_locker', 2, level=-8, near=1, reach=30, bend=.03)
def pr_locker(r, i):
    """Key, coin, sheet steel."""
    x = keys(r, .35)*.6
    x = late(x, struck(r, 4000, SR, (720, 1500, 2600), (1, .8, .5), (.018, .012, .007), .0003, .06), .4, .8)
    n = int(.9*SR)
    x = late(x, steel(r, n, 185, .9, .8, .0008)+burst(r, n, 200, 1600, .02)*.5, .85 if i else .75)
    return in_room(x, hall(r, 1.4, 2300), 1, .3), SR


@sound('pr_dong', 1, level=-11, near=4, reach=90, bend=0, rate=22050, fine=True)
def pr_dong(r, i):
    """Three notes, and everybody looks up at nothing."""
    x = np.zeros(100)
    for k, f in enumerate((523.3, 659.3, 784.)):
        x = late(x, ping(int(1.8*SR), f, .5, amps=(1., .25, .12, .04)), .02+.42*k)
    return in_room(bp(x, SR, 250, 5000, 1), hall(r, 2.2, 2200), 1, .5), SR


@sound('pr_urn', 2, level=-13, near=1, reach=22, bend=.03)
def pr_urn(r, i):
    """Steam first, then the tap, into thick china."""
    n = int(2.6*SR)
    t = t_(n)
    x = bp(r.standard_normal(n), SR, 1800, 9000, 1)*ease(t/.05)*ease((.8-t)/.25)*.5
    w = ease((t-.75)/.08)*ease((2.35-t)/.1)
    f = 480+700*ease((t-.8)/1.5)
    x += sweep(r.standard_normal(n), SR, f, 3.2, 1)*w*.55+bubbles(r, n, SR, 220*w, 380, 1700, .12)[:n]*.8
    return late(x, struck(r, 3000, SR, (900, 1700, 2900), (1, .6, .3), (.02, .012, .008), .0003, .06)*.5, 2.36), SR


@sound('pr_dome', 2, level=-14, near=1, reach=18, bend=.03)
def pr_dome(r, i):
    """Glass off, a pause for thought, glass on."""
    f = np.array((1150, 2060, 3310, 4900))

    def ring(k):
        return struck(np.random.default_rng(5+i), int(.8*SR), SR, f*(1+.03*i), (1, .7, .45, .2), (.16, .11, .07, .05), .0004, .01)*k*ease((.8-t_(int(.8*SR)))/.3)
    return late(ring(.5), ring(1.)+thud(r, int(.8*SR), 160, .02)*.4, 1.1), SR


# ------------------------------------------------------------------------------------------------- cinema, hotel, bank
@sound('projector', level=-14, near=2, reach=20, bend=0, loop=True, rate=22050)
def projector(r, i):
    """Twenty-four times a second a claw takes hold of a perforation."""
    n = int(8*SR)
    t = np.arange(n)/SR
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 420, 1.1)))*.35+.25*np.sin(TAU*50*t)+.2*np.sin(TAU*100*t)
    for k in range(8*24):
        put(x, struck(r, 1200, SR, (560, 1080, 1950, 3300), (1, .9, .6, .35), (.007, .006, .004, .003), .0002, .04), k*SR/24, r.uniform(.75, .95))
        put(x, burst(r, 700, 1500, 6000, .003)*.4, (k+.42)*SR/24, r.uniform(.5, .8))
    return x, SR


@sound('safe_door', 2, level=-4, near=2, reach=50, bend=.03, rate=22050)
def safe_door(r, i):
    """The wheel, the bolts, four inches of Birmingham."""
    x, t = np.zeros(100), .01
    for k in range(14):
        x = late(x, struck(r, 1200, SR, (1250, 2200, 3600), (1, .7, .4), (.007, .005, .003), .0002, .05), t, .3)
        t += .045
    n = int(1.6*SR)
    x = late(x, steel(r, n, 150, .6, .6, .001)+thud(r, n, 60, .05), t+.1)
    return in_room(late(x, steel(r, n, 64, .9, 1.2, .002)+thud(r, n, 38, .12)*1.8, t+.9), room(r, SR, .9, 1500), 1, .4), SR


# ------------------------------------------------------------------------------------------------- on the road
@sound('bell_bus', 2, level=-7, near=2, reach=40, bend=.01, rate=22050, fine=True)
def bell_bus(r, i):
    """Once to stop, twice to go on."""
    x = ping(int(1.*SR), 1865, .26, stretch=2.71)+burst(r, int(1.*SR), 1500, 6000, .003)*.4
    return (late(x, x*.95, .28) if i else x), SR


@sound('engine_crank', 3, level=-4, near=3, reach=90, bend=.03, rate=22050)
def engine_crank(r, i):
    """It turns, it turns more slowly, it coughs. It does not start."""
    d = (1.9, 2.6, 3.1)[i]
    n = int(d*SR)
    t = t_(n)
    slow = 1-.28*t/d
    p = np.cumsum(9.2*slow*(1+.10*np.sin(TAU*np.cumsum(9.2*slow)/SR)))/SR
    comp = .5+.5*np.cos(TAU*p)
    x = np.zeros(n)
    for k, a in ((1, .5), (2, .8), (3, .5), (5, .35), (8, .3), (11, .22)):
        x += a*np.sin(TAU*p*k*7+k)
    x = x*(.35+.65*comp)*.5+unit(bp(r.standard_normal(n), SR, 400, 2600))*comp*.35
    x *= ease(t/.03)*ease((d-t)/.05)
    if i:
        for at in (d*.55, d*.8):
            x = late(x, burst(r, 6000, 70, 900, .03, .004)*1.4+thud(r, 6000, 62, .04), at, r.uniform(.5, 1))[:n]
    return late(x, struck(r, 3000, SR, (900, 1700, 2900), (1, .8, .4), (.012, .008, .005), .0003, .1)*.6, d), SR


@sound('coins', 4, level=-14, near=1, reach=16, bend=.05)
def coins(r, i):
    """Eighty-five pence in what she had."""
    x = np.zeros(100)
    for k in range(int(r.integers(3, 7))):
        f = r.uniform(3300, 6800)
        x = late(x, struck(r, 5200, SR, (f, f*1.72, f*2.4), (1, .6, .3), (.06, .035, .02), .0001, .04), .01+k*r.uniform(.05, .11), r.uniform(.4, 1))
    return x, SR


@sound('horn_toot', 4, level=-5, near=5, reach=160, bend=.05, rate=22050)
def horn_toot(r, i):
    """After you."""
    d = (.10, .13, .09, .12)[i]
    n = int((d+.06)*SR)
    t = t_(n)
    f = (405, 435, 370, 460)[i]
    x = sum(np.sign(np.sin(TAU*q*t))*a for q, a in ((f, 1.), (f*1.25, .8)))
    x = bp(x, SR, 350, 3800, 1)*np.minimum(1, t/.008)*np.minimum(1, np.maximum(0, d-t)/.012)
    if i == 2:
        x = late(x, x, .2)
    return x, SR


@sound('car_creak', 5, level=-10, near=2, reach=30, bend=.07)
def car_creak(r, i):
    """Springs, and the seam of a roof, when somebody shifts her weight."""
    n = int(r.uniform(.35, .7)*SR)
    t = t_(n)
    d = n/SR
    f = r.uniform(240, 420)*(1+.35*np.sin(math.pi*t/d)*r.choice((-1, 1)))
    s = np.diff(np.floor(np.cumsum(f)/SR), prepend=0)*r.uniform(.5, 1.2, n)
    x = np.convolve(s, struck(r, 1300, SR, (640, 1150, 1900, 2900), (1, .8, .5, .3), (.008, .007, .005, .003), .0003, .15))[:n]*np.sin(math.pi*t/d)
    return x+thud(r, n, 92, .03)*.8, SR


@sound('car_dent', 4, level=1, near=2, reach=90, bend=.05)
def car_dent(r, i):
    """A panel gives for good: crunch first, boom after."""
    n = int(.8*SR)
    f = 105*np.array((1., 1.52, 2.08, 2.61, 3.35, 4.2, 5.4, 7.1, 9.3))*r.uniform(.94, 1.06, 9)
    x = struck(r, n, SR, f, (1.2, 1., .9, .8, .7, .6, .5, .4, .3), damp(f, 13, .013), .0008, .02)*1.2
    c = np.zeros(n)
    for _ in range(int(r.integers(5, 11))):                 # folds
        q = r.uniform(700, 2600)
        c = late(c, struck(r, 1500, SR, (q, q*1.6, q*2.3), (1, .7, .4), (.012, .008, .005), .0002, .1), r.uniform(0, .09), r.uniform(.3, .9))[:n]
    return x+c*.8+burst(r, n, 300, 5000, .02)*.7+thud(r, n, 55, .05)*.8, SR


@sound('crate_spill', 4, level=-6, near=3, reach=60, bend=.06)
def crate_spill(r, i):
    """Apples, mostly."""
    n = int(1.7*SR)
    x = struck(r, n, SR, (230, 410, 690, 1100, 1700), (1, .9, .7, .5, .3), (.035, .025, .018, .011, .007), .0006, .1)*1.2
    for _ in range(int(r.integers(12, 26))):
        t = r.uniform(.05, .5)
        gap, a, f = r.uniform(.12, .25), r.uniform(.3, .9), r.uniform(105, 170)
        while a > .05 and t < 1.6:
            x = late(x, thud(r, 2600, f, .012)+burst(r, 2600, 350, 2200, .006)*.4, t, a*.7)[:n]
            t += gap
            gap *= .62
            a *= .55
            if gap < .02:
                break
    return x, SR


@sound('awning', 3, level=-12, near=2, reach=34, bend=.05)
def awning(r, i):
    """Canvas coming down on its poles."""
    n = int(1.2*SR)
    t = t_(n)
    x = bp(r.standard_normal(n), SR, 180, 1800, 1)*(np.exp(-((t-.12)/.07)**2)+.6*np.exp(-((t-.5)/.16)**2))*(1+.6*lp(r.standard_normal(n), SR, 25)*8)*.6
    for at in (.05, .42, .78):
        x = late(x, struck(r, 8000, SR, (510, 1180, 2100, 3300), (1, .7, .5, .3), (.09, .06, .035, .02), .0004, .05), at*r.uniform(.8, 1.2), r.uniform(.2, .5))[:n]
    return x, SR


assert engine and high and hp and bell
