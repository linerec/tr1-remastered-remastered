"""Everything that goes on: the beds of the quarters, what hums, runs, falls and rolls. All on circles, so nothing has a seam.

Beds are played in pieces from anywhere in them, two at a time (src/city_mix.cpp), so no loop comes back as itself. What
stands out of a bed would still be recognised: such things belong into sound_short.py and get their moments from the game.
"""
import math

import numpy as np

import sound_short as one
from sound_kit import (TAU, away, bp, bubbles, cycles, db, drift, dust, ease, engine, fall, high, hump, in_room, low, lp, modes, people, put, room, shape, sound,
                       struck, sweep, talk)

SR = 32000


def white(r, seconds, sr=SR):
    return r.standard_normal(int(seconds*sr))


def unit(x):
    return x/(x.std()+1e-12)


def rows(r, x, make, many, a=.2, b=1., sr=SR):
    """So many of something, anywhere on the circle, at any loudness between."""
    for _ in range(many):
        put(x, make(), r.integers(len(x)), a*(b/a)**r.random())
    return x


# ------------------------------------------------------------------------------------------------- beds
@sound('bed_wash', rate=22050, level=-15, loop=True)
def bed_wash(r, i):
    """The town going about its business a quarter of a mile off: every car is a swelling and nothing more."""
    n = int(30*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: f**-.55*low(f, 420, 1)*high(f, 45, 2)))*.55*(1+.16*drift(r, n, SR, .15))
    t = np.arange(n)/SR
    for _ in range(26):
        long = r.uniform(2., 5.5)
        m = int(long*3*SR)
        u = (np.arange(m)/SR-long*1.5)/long
        f = r.uniform(230, 620)
        s = shape(r.standard_normal(m), SR, lambda q, f=f: hump(q, f, .85)+.6*hump(q, f*.25, .6))
        put(x, unit(s)*np.exp(-u*u*2.6), r.integers(n), .18*2.4**r.random())
    for _ in range(5):                                      # a lorry changes gear, a motorcycle
        rpm = r.uniform(900, 1700)
        e = engine(r, 16000, rpm, 3.2, 6, .0, (60, 130, 240), .05, 380)
        e = np.repeat(e, 2)[:int(3*SR)]
        m = len(e)
        put(x, unit(lp(e, SR, 420))*np.sin(math.pi*np.arange(m)/m)**2, r.integers(n), r.uniform(.12, .3))
    del t
    return shape(x, SR, lambda f: low(f, 900, 1)), SR


@sound('bed_market', level=-10, loop=True)
def bed_market(r, i):
    """Noon under the awnings: forty people at once, paper bags, boxes, somebody counting change."""
    x = unit(people(r, SR, 28, 46, .4, .18, .06))
    n = len(x)
    x = in_room(x, room(r, SR, .7, 4200, .02), .85, .4, True)
    rows(r, x, lambda: away(one.hit_bags(r, 0)[0], SR, 14)*.9, 26, .06, .4)
    rows(r, x, lambda: away(one.hit_wood(r, r.integers(3))[0], SR, 22)*.8, 11, .05, .35)
    rows(r, x, lambda: struck(r, 6000, SR, r.uniform(3300, 6800, 3), (1, .7, .5), .03, .0001)*.6, 40, .02, .16)
    rows(r, x, lambda: away(one.step_stone(r, 0)[0], SR, 8)*.6, 130, .03, .25)
    return x+unit(shape(r.standard_normal(n), SR, lambda f: f**-.5*low(f, 700, 1)*high(f, 60)))*.12, SR


@sound('bed_shops', level=-12, loop=True)
def bed_shops(r, i):
    """A shopping street: feet, prams, half sentences, a door that lets some warmth out."""
    n = int(28*SR)
    x = unit(people(r, SR, 28, 17, .4, .05, .08))*.75
    x = in_room(x, room(r, SR, 1., 4000, .025), .8, .4, True)
    for _ in range(26):                                     # walkers, each with his own pace and shoes
        gap = r.uniform(.44, .60)
        make = one.step_cobble if r.random() < .35 else one.step_stone
        m = r.integers(8, 20)
        at = r.integers(n)
        g = .10*4**r.random()
        s = [away(make(r, 0)[0], SR, 12) for _ in range(3)]
        for k in range(m):
            put(x, s[k % 3], at+int((k*gap+r.normal(0, .012))*SR), g*r.uniform(.7, 1.1)*(.35+.65*math.sin(math.pi*(k+.5)/m)))
    rows(r, x, lambda: away(one.door(r, 0)[0], SR, 24)*.8, 5, .06, .25)
    rows(r, x, lambda: away(one.hit_bags(r, 0)[0], SR, 12), 10, .05, .2)
    return x+unit(shape(r.standard_normal(n), SR, lambda f: f**-.5*low(f, 650, 1)*high(f, 55)))*.22, SR


@sound('bed_homes', rate=22050, level=-23, loop=True)
def bed_homes(r, i):
    """Streets of front doors when nothing happens: air, a fridge behind a wall, the town a long way off."""
    x = white(r, 24)
    n = len(x)
    x = unit(shape(x, SR, lambda f: f**-.75*low(f, 1500, 1)*high(f, 60, 2)))*(1+.15*drift(r, n, SR, .3))
    y = unit(people(r, SR, 24, 5, .2, .1, .3))
    return x+shape(y, SR, lambda f: low(f, 900, 2))*.18, SR


@sound('bed_lanes', rate=22050, level=-27, loop=True)
def bed_lanes(r, i):
    """Between old walls: what is left of everything after three corners, and it all arrives as tone."""
    x = white(r, 24)
    n = len(x)
    f0 = (118, 196, 287, 402)
    x = unit(shape(x, SR, lambda f: (f**-.6*low(f, 700, 1)*high(f, 60, 2))*(1+sum(1.6*hump(f, p, .10) for p in f0))))*(1+.12*drift(r, n, SR, .25))
    y = unit(people(r, SR, 24, 7, .3, .1, .1))
    y = in_room(y, room(r, SR, 1.5, 1300, .05), .1, 1., True)
    return x+unit(y)*.20, SR


@sound('bed_wharf', rate=22050, level=-16, loop=True)
def bed_wharf(r, i):
    """Water in a corner made of granite; rope; hollow hulls."""
    n = int(28*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 420, 1.2)+.4*hump(f, 140, .8)))*(.6+.25*np.clip(drift(r, n, SR, .7), -1.6, 3))*.35
    b = bubbles(r, n, SR, 26*np.clip(1+drift(r, n, SR, .5), 0, 3), 230, 1500, .08)
    x[:len(b)-n] += b[n:]
    x += b[:n]*.55
    rows(r, x, lambda: one.slap(r, 0)[0], 30, .10, .6)
    rows(r, x, lambda: away(one.rope(r, 0)[0], SR, 16), 7, .06, .25)
    rows(r, x, lambda: away(one.hit_box(r, 0)[0], SR, 90)*.6, 3, .05, .12)
    return in_room(x, room(r, SR, 1.2, 1800, .05), .8, .35, True), SR


@sound('bed_works', rate=22050, level=-13, loop=True)
def bed_works(r, i):
    """A machine shop through its north lights: a hundred and forty horse power on belts, extraction, a press now and then."""
    n = int(28*SR)
    t = np.arange(n)/SR
    x = unit(shape(r.standard_normal(n), SR, lambda f: f**-.5*low(f, 1400, 1)*high(f, 50)+.35*hump(f, 315, .12)+.2*hump(f, 630, .10)+.25*hump(f, 2400, 1.)))
    for f, a in ((50, .5), (100, .45), (147, .30), (294, .16), (441, .10)):
        k = round(f*n/SR)
        x += a*np.sin(TAU*k*np.arange(n)/n+.8*np.sin(TAU*round(.4*n/SR)*np.arange(n)/n))
    for k in range(int(28/1.75)):                           # the press
        put(x, away(one.hit_box(r, 0)[0], SR, 40), int(k*1.75*SR), .7)
    rows(r, x, lambda: away(one.clank(r, r.integers(6))[0], SR, 40), 9, .08, .4)
    del t
    return in_room(x, room(r, SR, 1.5, 1500, .03), .6, .5, True), SR


@sound('bed_leaves', level=-15, loop=True)
def bed_leaves(r, i):
    """Planes and limes in a breeze: thousands of small dry edges."""
    n = int(26*SR)
    g = np.clip(1+.55*drift(r, n, SR, .35)+.25*drift(r, n, SR, 1.6), .12, 3)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 3300, 1.05)+.25*hump(f, 900, .9)))
    fine = shape(dust(r, n, SR, 2600*g, 1, 3), SR, lambda f: hump(f, 4600, .8))
    return x*g**1.4*.8+unit(fine)*.8, SR


@sound('bed_sea', level=-10, loop=True)
def bed_sea(r, i):
    """Surf by the mile, from a few hundred yards."""
    n = int(30*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: f**-.55*low(f, 900, 1)*high(f, 50, 2)))*.5
    for _ in range(15):
        long = r.uniform(3, 6)
        m = int(long*2.4*SR)
        t = np.arange(m)/SR
        e = ease(t/(long*.45))*np.exp(-np.maximum(t-long*.45, 0)/(long*.38))
        s = sweep(r.standard_normal(m), SR, 220+1500*e*r.uniform(.5, 1), .7, 0)
        h = lp(r.standard_normal(m), SR, 6500, 1)-lp(r.standard_normal(m), SR, 6500, 1)*0
        put(x, unit(s)*e+.10*h*ease((t-long*.5)/long)*np.exp(-np.maximum(t-long, 0)/(long*.3)), r.integers(n), .35*2.2**r.random())
    return x, SR


@sound('bed_river', rate=22050, level=-20, loop=True)
def bed_river(r, i):
    """The Mere goes round the piers of its bridges."""
    n = int(24*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 560, 1.1)+.35*hump(f, 1900, .9)))*(1+.18*drift(r, n, SR, .9))*.45
    b = bubbles(r, n, SR, 90*np.clip(1+.6*drift(r, n, SR, .6), .1, 3), 330, 2100, .07)
    b[:len(b)-n] += b[n:]
    return x+b[:n]*.7, SR


@sound('bed_port', rate=22050, level=-13, loop=True)
def bed_port(r, i):
    """Boxes, reefers and ships on their own current: the harbour never stops, it only turns its back."""
    n = int(28*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: f**-.7*low(f, 1500, 1)*high(f, 40)+.02*hump(f, 240, .15)))
    for f, a in ((25, .4), (50, .75), (75, .3), (100, .5), (150, .28), (200, .2), (301, .10)):
        k = round(f*n/SR)
        x += a*np.sin(TAU*k*np.arange(n)/n+r.uniform(0, TAU))*(1+.2*drift(r, n, SR, .3))
    rows(r, x, lambda: away(one.clank(r, r.integers(6))[0], SR, 130), 12, .06, .3)
    rows(r, x, lambda: away(one.goods(r, 0)[0], SR, 180), 4, .10, .3)
    return in_room(x, room(r, SR, 2., 1200, .1), .7, .45, True), SR


@sound('bed_station', rate=22050, level=-12, loop=True)
def bed_station(r, i):
    """Under iron and glass: everything twice."""
    x = unit(people(r, SR, 26, 26, .3, .12, .05))
    n = len(x)
    for _ in range(10):                                     # cases on wheels are still rare: heels and heavy bags
        put(x, away(one.heels(r, r.integers(4))[0], SR, 18), r.integers(n), .3)
    e = engine(r, 16000, 640, 26, 6, .35, (48, 96, 170), .04, 420)
    e = np.interp(np.arange(n)/n*len(e), np.arange(len(e)), e)
    x += unit(shape(e, SR, lambda f: low(f, 500, 1)))*.45
    return in_room(x, room(r, SR, 2.8, 3200, .03), .5, .8, True), SR


@sound('bed_crowd', level=-6, loop=True)
def bed_crowd(r, i):
    """Twenty past eleven on a Friday: a whole street of people who have stopped listening to themselves."""
    x = unit(people(r, SR, 28, 40, .5, .55, 0))
    n = len(x)
    rows(r, x, lambda: one.laugh(r, 0)[0]*4, 9, .15, .5)
    for _ in range(12):
        put(x, away(one.heels(r, r.integers(4))[0], SR, 16), r.integers(n), .35)
    rows(r, x, lambda: one.hit_glass(r, 0)[0], 8, .05, .25)
    return in_room(x, room(r, SR, 1.3, 3600, .04), .75, .5, True), SR


@sound('bed_kids', level=-6, near=20, reach=360, loop=True, rate=22050)
def bed_kids(r, i):
    """A hundred and twenty children let out at half past ten: it is one sound, and it carries."""
    n = int(22*SR)
    x = np.zeros(n)
    for _ in range(70):
        f = r.uniform(300, 480)
        v = r.choice(list('aeiEA'), 4)
        plan = [(v[0], r.uniform(.12, .3), f), (v[1], r.uniform(.15, .6), f*r.uniform(1.1, 1.7)), (v[2], r.uniform(.1, .3), f*r.uniform(.9, 1.3))][:r.integers(1, 4)]
        s = talk(r, SR, sum(q[1] for q in plan)+.05, f, r.uniform(.66, .75), .75, sung=plan)
        put(x, away(s/(np.abs(s).max()+1e-9), SR, r.uniform(15, 70)), r.integers(n), .3*3.3**r.random())
    x = unit(x)+unit(people(r, SR, 22, 24, .3, .5, 1.))*.8
    rows(r, x, lambda: one.ball(r, 0)[0], 9, .3, 1.2)
    return in_room(x, room(r, SR, 1., 3600, .06), .75, .45, True), SR


# ------------------------------------------------------------------------------------------------- what stands somewhere and hums
@sound('hum_mains', level=-14, near=2, reach=55, loop=True, tone=True, rate=22050)
def hum_mains(r, i):
    """A substation: the grid's fifty hertz, heard at a hundred."""
    sr = 22050
    n = sr*4
    t = np.arange(n)/sr
    x = sum(a*np.sin(TAU*f*t+p)*(1+.10*np.sin(TAU*q*t)) for f, a, p, q in
            ((100, 1, 0, .25), (200, .55, 1, .5), (300, .42, 2, .25), (400, .20, 3, .75), (500, .16, 1, .5), (600, .11, 2, .25), (800, .05, 0, .5), (1000, .03, 1, .25)))
    return x+unit(shape(r.standard_normal(n), sr, lambda f: hump(f, 1800, 1.4)))*.03, sr, 200


@sound('fan_chip', level=-5, near=3, reach=60, loop=True, rate=22050)
def fan_chip(r, i):
    """The extractor over the fryer: a bearing that wants oil, hot fat, a scoop."""
    n = int(14*SR)
    k = lambda f: round(f*n/SR)
    u = TAU*np.arange(n)/n
    x = unit(shape(r.standard_normal(n), SR, lambda f: f**-.35*low(f, 2200, 1)*high(f, 90)+.8*hump(f, 285, .10)))
    x += .55*np.sin(u*k(142)+.5*np.sin(u*k(23.7)))+.3*np.sin(u*k(285))+.10*np.sin(u*k(23.7)*37)*(1+np.sin(u*k(23.7)))
    fat = unit(shape(dust(r, n, SR, 1900*np.clip(1+.8*drift(r, n, SR, .3), .2, 3), 1, 2), SR, lambda f: hump(f, 5200, .8)))
    x += fat*.28
    return x, SR


@sound('pub_in', level=-2, near=3, reach=48, loop=True, rate=22050)
def pub_in(r, i):
    """Through the frosted glass: a full bar, the jukebox's bottom end, a fruit machine that nearly paid."""
    x = unit(people(r, SR, 30, 24, .5, .32, 0))
    n = len(x)
    rows(r, x, lambda: one.hit_glass(r, 0)[0], 30, .05, .35)
    rows(r, x, lambda: one.laugh(r, 0)[0]*3, 6, .12, .45)
    beat = 30/64                                            # 128 to the minute, sixty-four beats
    for b in range(64):
        f = 41.2*2**((0, 0, 7, 5, 3, 3, 10, 7)[b//8 % 8]/12)*(1 if b % 4 < 3 else 1.5)
        m = int(.34*SR)
        t = np.arange(m)/SR
        put(x, (np.sin(TAU*f*2*t)+.5*np.sin(TAU*f*4*t))*np.exp(-t/.16)*np.minimum(1, t/.006), int(b*beat*SR), .8)
        if b % 2 == 0:
            put(x, np.sin(TAU*np.cumsum(95*np.exp(-t/.05)+48)/SR)*np.exp(-t/.09), int(b*beat*SR), 1.)
    x = in_room(x, room(r, SR, .5, 2400, .006), .7, .6, True)
    blip = np.zeros(SR)
    for k, s in enumerate((0, 4, 7, 12, 7, 12, 16)):
        m = int(.075*SR)
        put(blip, np.sign(np.sin(TAU*880*2**(s/12)*np.arange(m)/SR))*fall(m, SR, .05), int(k*.085*SR), .16)
    rows(r, x, lambda: blip, 3, .3, .8)
    return shape(x, SR, lambda f: low(f, 2600, 1)*(.5+.5*low(f, 260, 1))), SR


@sound('arcade', level=-6, near=4, reach=75, loop=True, rate=22050)
def arcade(r, i):
    """Silver Strand: forty machines each with a tune of four notes, pushers, and a chute of coppers."""
    n = int(26*SR)
    x = np.zeros(n)
    for k in range(34):
        f = 440*2**(r.integers(0, 25)/12)
        steps = r.choice((0, 2, 4, 5, 7, 9, 12, 16), r.integers(4, 9))
        gap = r.uniform(.07, .16)
        s = np.zeros(int((len(steps)*gap+.2)*SR))
        for j, q in enumerate(steps):
            m = int(gap*.85*SR)
            p = f*2**(q/12)*np.arange(m)/SR
            put(s, (np.sign(np.sin(TAU*p))*.5+np.sin(TAU*p))*fall(m, SR, .12), int(j*gap*SR))
        for _ in range(r.integers(1, 5)):
            put(x, away(s, SR, r.uniform(4, 40)), r.integers(n), .10*4**r.random())
    for _ in range(6):                                      # somebody wins
        a = r.integers(n)
        for q in range(r.integers(12, 40)):
            put(x, struck(r, 4000, SR, r.uniform(2300, 5200, 3), (1, .7, .4), .03, .0001), a+int(q*r.uniform(.03, .05)*SR), .25)
    x += unit(people(r, SR, 26, 14, .4, .3, .4))*.35
    return in_room(x, room(r, SR, .7, 3500, .01), .8, .5, True), SR


@sound('tv_in', level=-13, near=3, reach=26, loop=True, rate=22050)
def tv_in(r, i):
    """A living room with the curtains drawn: talk, a studio that laughs when it is told to, and nobody's tune."""
    sr = 22050
    n = int(26*sr)
    x = np.zeros(n)
    for k in range(4):
        v = talk(r, sr, 5.2, (112, 196, 128, 214)[k], (1, .87, 1.02, .86)[k], .2)
        put(x, unit(v), int((k*6.3+.4)*sr), 1.)
    c = unit(people(r, sr, 3., 30, 0, .5))*np.sin(math.pi*np.arange(3*sr)/(3*sr))**1.2
    put(x, c, int(12*sr), .8)
    put(x, c[::-1].copy(), int(21*sr), .5)
    return shape(in_room(x, room(r, sr, .4, 2000, .004), .7, .6, True), sr, lambda f: low(f, 520, 2)+.12*low(f, 2400, 1)), sr


@sound('organ', level=-4, near=15, reach=190, loop=True, rate=16000)
def organ(r, i):
    """Practice, or evensong, through three feet of limestone. A chorale of ours, four parts, sixteen bars."""
    sr = 22050
    beat = .82
    # soprano, alto, tenor, bass in semitones over C: written for this and nothing else
    parts = [(76, 67, 60, 48), (74, 67, 59, 43), (72, 64, 57, 45), (71, 64, 55, 52), (72, 65, 57, 53), (74, 65, 57, 50), (71, 62, 55, 43), (71, 62, 55, 43),
             (72, 64, 55, 48), (76, 67, 60, 57), (77, 69, 60, 53), (76, 67, 60, 55), (74, 66, 57, 50), (74, 67, 59, 55), (74, 65, 59, 43), (72, 64, 55, 48),
             (79, 67, 60, 52), (77, 69, 60, 53), (76, 69, 60, 45), (74, 69, 57, 50), (72, 63, 57, 54), (71, 62, 55, 55), (72, 60, 56, 53), (71, 59, 55, 43),
             (76, 67, 60, 48), (74, 67, 58, 48), (72, 65, 57, 53), (72, 65, 56, 53), (72, 64, 55, 55), (71, 62, 55, 43), (72, 64, 55, 48), (72, 64, 55, 48)]
    n = int(len(parts)*beat*1.5*sr)
    x = np.zeros(n)
    long = beat*1.5
    for v in range(4):
        k = 0
        while k < len(parts):                               # tied where the note stays
            m = k+1
            while m < len(parts) and parts[m][v] == parts[k][v] and m-k < 3:
                m += 1
            f = 440*2**((parts[k][v]-69)/12)
            d = int(((m-k)*long-.03)*sr)
            t = np.arange(d)/sr
            e = np.minimum(1, t/.07)*np.minimum(1, (d/sr-t)/.05)
            s = sum(a*np.sin(TAU*f*h*t*(1+q)+h) for h, a, q in ((1, 1, 0), (2, .7, .0004), (4, .42, -.0003), (6, .10, 0), (8, .14, .0005), (.5, .5 if v == 3 else 0, 0)))
            put(x, s*e, int(k*long*sr), .5 if v else .62)
            k = m
    x = in_room(unit(x), room(r, sr, 4.6, 2200, .05), .35, 1., True)
    return shape(x, sr, lambda f: low(f, 620, 1)*high(f, 55)), sr


@sound('plant', level=-3, near=20, reach=430, loop=True, rate=22050)
def plant(r, i):
    """Weir Lane on load: turbines at three thousand, draught fans, a safety valve that never quite seats."""
    sr = 22050
    n = int(20*sr)
    u = TAU*np.arange(n)/n
    x = unit(shape(r.standard_normal(n), sr, lambda f: f**-.45*low(f, 1100, 1)*high(f, 40)+.6*hump(f, 190, .2)))
    for f, a in ((50, 1.), (100, .7), (200, .25), (300, .15), (1450, .035), (2900, .02)):
        x += a*np.sin(u*round(f*n/sr)+r.uniform(0, 6))*(1+.08*drift(r, n, sr, .3))
    x += unit(shape(r.standard_normal(n), sr, lambda f: hump(f, 4800, .7)))*.10*np.clip(1+.6*drift(r, n, sr, .3), 0, 3)
    return x, sr


@sound('generator', level=-3, near=3, reach=110, loop=True, tone=True)
def generator(r, i):
    """Two horse power behind the burger van."""
    x = engine(r, SR, 3000, 3.2, 1, .55, (110, 240, 520, 900), .10, 2200)
    n = len(x)
    return x+.25*np.sin(TAU*round(100*n/SR)*np.arange(n)/n), SR, cycles(3000, 3.2)


@sound('ship_hum', level=-4, near=12, reach=330, loop=True, tone=True, rate=16000)
def ship_hum(r, i):
    """An auxiliary under a funnel, and a fan in the engine-room skylight."""
    sr = 16000
    x = engine(r, sr, 750, 6.4, 6, .5, (37, 75, 150, 300), .05, 520)
    n = len(x)
    return x+unit(shape(r.standard_normal(n), sr, lambda f: hump(f, 420, .9)+hump(f, 236, .05)*.8))*.45, sr, cycles(750, 6.4)


@sound('flag', level=-7, near=3, reach=90, loop=True)
def flag(r, i):
    """Four yards of bunting and its halyard."""
    n = int(12*SR)
    x = np.zeros(n)
    t = 0.
    while t < 12:
        g = r.uniform(.3, 1)
        m = int(r.uniform(.05, .14)*SR)
        s = one.burst(r, m, 80, r.uniform(700, 2600), .03, .008)*1.6
        put(x, s, t*SR, g)
        if r.random() < .25:
            put(x, one.burst(r, 900, 900, 7000, .004, .0004), t*SR+m*.3, g*.6)
        t += r.uniform(.07, .16) if r.random() < .8 else r.uniform(.2, .6)
    return x+unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 500, 1)))*.02, SR


@sound('winch', level=-4, near=6, reach=210, loop=True, rate=22050)
def winch(r, i):
    """A cargo winch or a crane slewing."""
    n = int(9*SR)
    u = TAU*np.arange(n)/n
    k = lambda f: round(f*n/SR)
    w = 1+.06*np.sin(u*3)
    x = sum(a*np.sin(u*k(f)+2*np.sin(u*3)*f/200) for f, a in ((188, 1), (376, .6), (564, .45), (940, .25), (1504, .15)))*w
    for q in range(9*11):
        put(x, struck(r, 1800, SR, r.uniform(600, 3600, 5), np.ones(5), .008, .0004), q/11*SR+r.normal(0, 60), r.uniform(.2, .6))
    return x+unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 900, 1.2)))*.5, SR


@sound('mower', level=1, near=5, reach=360, loop=True, tone=True)
def mower(r, i):
    """Sunday, and it has stopped raining."""
    x = engine(r, SR, 2900, 3.0, 1, .30, (95, 230, 460), .12, 1700)
    n = len(x)
    return x+unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 1900, .8)))*.45*(1+.3*np.sin(TAU*round(48.3*n/SR)*np.arange(n)/n)), SR, cycles(2900, 3.)


@sound('milk_float', level=-8, near=4, reach=130, loop=True, rate=22050)
def milk_float(r, i):
    """Half past five: an electric whine at fifteen miles an hour, and forty dozen bottles that know every cobble."""
    n = int(10*SR)
    u = TAU*np.arange(n)/n
    k = lambda f: round(f*n/SR)
    x = .5*np.sin(u*k(412)+3*np.sin(u*2))+.25*np.sin(u*k(824)+6*np.sin(u*2))+.12*np.sin(u*k(1236)+9*np.sin(u*2))
    x += unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 500, 1.1)))*.4
    g = np.clip(1+drift(r, n, SR, 2.), 0, 3)
    for a in np.flatnonzero(r.random(n) < 34*g/SR):
        f = r.uniform(2100, 4200)
        put(x, struck(r, 3000, SR, (f*.45, f, f*1.8, f*2.6), (.4, 1, .6, .3), .02, .00015), a, .1*7**r.random())
    return x, SR


@sound('train_run', level=5, near=9, reach=620, loop=True, rate=22050)
def train_run(r, i):
    """Four coaches and a power car on brick arches: joints in fours, flanges, and the arches answer."""
    n = int(12*SR)
    x = unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 95, .7)*1.3+hump(f, 480, 1.)*.8+hump(f, 2300, .6)*.18))*(1+.15*drift(r, n, SR, .8))*.55
    gap = 12/9
    for j in range(9):
        for w, at in enumerate((0, .115, .52, .635)):
            m = int(.3*SR)
            s = one.thud(r, m, 66, .05)*1.2+struck(r, m, SR, (240, 610, 1180, 2100), (1, .9, .6, .4), .018, .0006)
            put(x, s, (j*gap+at)*SR+r.normal(0, 50), r.uniform(.6, 1.)*1.5)
    q = sweep(r.standard_normal(n), SR, np.full(n, 2700.), 18, 1)
    x += unit(q)*np.clip(drift(r, n, SR, .5)-.9, 0, 2)*.5
    e = engine(r, 16000, 1500, 12, 6, .3, (62, 125, 250), .04, 700)
    x += unit(np.interp(np.arange(n)/n*len(e), np.arange(len(e)), e))*.4
    return in_room(x, room(r, SR, 1.4, 900, .03), .75, .5, True), SR


@sound('train_idle', level=3, near=8, reach=320, loop=True, tone=True, rate=22050)
def train_idle(r, i):
    """A diesel unit at its platform, all four engines nearly together."""
    sr = 22050
    a = engine(r, sr, 640, 7.5, 6, .55, (32, 64, 130, 260), .05, 650)
    b = np.roll(engine(r, sr, 640, 7.5, 6, .4, (32, 66, 140), .06, 500), 900)
    m = min(len(a), len(b))
    return a[:m]+.7*b[:m], sr, cycles(640, 7.5)


@sound('bell_burglar', level=2, near=4, reach=520, loop=True, tone=True, rate=22050)
def bell_burglar(r, i):
    """In a white box over a shop. It has rung since ten past two and will ring until the key holder comes."""
    sr = 22050
    n = int(3*sr)
    x = np.zeros(n)
    f = 1180*np.array((1, 1.58, 2.42, 3.4, 4.6))
    k = 3*17
    for q in range(k):
        put(x, struck(np.random.default_rng(q % 2), int(.5*sr), sr, f, (1, .9, .7, .45, .25), (.22, .16, .1, .06, .04), .0002, .001), q*n/k, 1)
    return x, sr


# ------------------------------------------------------------------------------------------------- rain on things, and where it goes
def drops(r, n, rate, f, tau, wide, spread=.8, sr=SR):
    """Drops on a skin: each finds a few of its modes."""
    k = 700
    out = np.zeros(n)
    kinds = [struck(r, k*3, sr, np.array(f)*r.uniform(.85, 1.2), np.ones(len(f)), tau, wide, .1) for _ in range(14)]
    for a in np.flatnonzero(r.random(n) < rate/sr):
        put(out, kinds[r.integers(14)], a, (1-spread)+spread*r.random()**3)
    return out


@sound('rain_car', level=-3, near=2, reach=26, loop=True)
def rain_car(r, i):
    """On a car's roof: hollow, with ticks."""
    n = int(10*SR)
    x = drops(r, n, 330, (185, 410, 760, 1350, 2600), (.020, .015, .010, .006, .003), .0003)
    return x/x.std()+unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 1500, 1.4)))*.35, SR


@sound('rain_canvas', level=-2, near=2, reach=26, loop=True)
def rain_canvas(r, i):
    """On an awning: a drum with a wet skin, and a string of drops off its edge."""
    n = int(10*SR)
    x = drops(r, n, 420, (130, 260, 520, 980), (.022, .015, .010, .005), .0007)
    x = x/x.std()+unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 900, 1.2)))*.45
    y = drops(r, n, 14, (900, 2100, 3700), (.006, .004, .003), .0002, .5)
    return x+y/y.std()*.35, SR


@sound('rain_glass', level=-5, near=2, reach=24, loop=True)
def rain_glass(r, i):
    """On a shelter's roof, on skylights."""
    n = int(10*SR)
    x = drops(r, n, 420, (900, 1800, 3400, 6200), (.012, .008, .005, .003), .00015)
    return x/x.std()+unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 3200, 1.2)))*.4, SR


@sound('rain_box', level=-1, near=3, reach=60, loop=True)
def rain_box(r, i):
    """On containers, sheds, corrugated iron."""
    n = int(10*SR)
    x = drops(r, n, 520, (240, 560, 1150, 2250, 4300), (.028, .02, .014, .009, .005), .0002)
    return x/x.std()+unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 1900, 1.5)))*.5, SR


@sound('rain_leaf', level=-7, near=3, reach=40, loop=True)
def rain_leaf(r, i):
    n = int(12*SR)
    x = drops(r, n, 700, (520, 1300, 2700), (.004, .003, .002), .0006)
    return x/x.std()+unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 2600, 1.1)))*.7*(1+.2*drift(r, n, SR, .8)), SR


@sound('gutter', level=-5, near=2, reach=26, loop=True)
def gutter(r, i):
    """A downpipe empties itself over a grating."""
    n = int(12*SR)
    g = np.clip(1+.35*drift(r, n, SR, 1.4), .3, 2.5)
    b = bubbles(r, n, SR, 420*g, 420, 3000, .08)
    b[:len(b)-n] += b[n:]
    x = b[:n]/b.std()+unit(shape(r.standard_normal(n), SR, lambda f: hump(f, 2400, 1.2)))*.5*g
    return x+unit(shape(x, SR, lambda f: hump(f, 310, .10)+hump(f, 720, .08)))*.55, SR


@sound('drip', 6, level=-9, near=2, reach=30, bend=.12)
def drip(r, i):
    n = int(.4*SR)
    f = r.uniform(900, 1900)
    t = np.arange(n)/SR
    x = np.sin(TAU*f*(t+t*t*1.6))*np.exp(-t/.022)*np.minimum(1, t/.001)
    x += one.burst(r, n, 2000, 9000, .002, .0001)*.3
    return in_room(x, room(r, SR, .5, 3000, .01), 1, .3), SR


# ------------------------------------------------------------------------------------------------- things that are dragged and things that roll
def ground_in(r, seconds, f, tau, bumps, much, a, b):
    """One thing over another: a hail of small knocks into its modes, and the grit under it."""
    n = int(seconds*SR)
    x = dust(r, n, SR, bumps*np.clip(1+.5*drift(r, n, SR, 9), .1, 3), 1, 2)
    k = struck(r, 9000, SR, f, (np.min(f)/np.asarray(f, float))**.3, tau, .0005, .01)
    y = np.fft.irfft(np.fft.rfft(x)*np.fft.rfft(np.pad(k, (0, n-len(k)))), n)
    return unit(y)*much+unit(shape(r.standard_normal(n), SR, lambda q: (q > a*.5)*high(q, a, 2)*low(q, b, 2)))*(1+.4*drift(r, n, SR, 14))*(1-much*.6)


@sound('scrape_steel', level=-5, near=2, reach=90, loop=True)
def scrape_steel(r, i):
    return ground_in(r, 7, np.sort(r.uniform(420, 5200, 22)), .03, 900, .9, 1200, 7000), SR


@sound('scrape_wood', level=-9, near=2, reach=50, loop=True, rate=22050)
def scrape_wood(r, i):
    return ground_in(r, 7, np.sort(r.uniform(180, 1900, 12)), .010, 420, .8, 400, 3200), SR


@sound('scrape_plastic', level=-9, near=2, reach=50, loop=True)
def scrape_plastic(r, i):
    return ground_in(r, 7, np.sort(r.uniform(150, 1500, 10)), .012, 500, .6, 600, 4200), SR


@sound('scrape_stone', level=-7, near=2, reach=60, loop=True)
def scrape_stone(r, i):
    return ground_in(r, 7, np.sort(r.uniform(300, 2400, 12)), .006, 700, .5, 300, 5000), SR


@sound('roll_steel', level=-6, near=2, reach=90, loop=True, rate=22050)
def roll_steel(r, i):
    """A barrel, a dustbin on its side, a lamp post on its way to the kerb."""
    n = int(7*SR)
    x = ground_in(r, 7, np.sort(r.uniform(140, 2600, 20)), .06, 160, 1., 300, 2500)
    return x*(1+.35*np.sin(TAU*14*np.arange(n)/n)), SR


@sound('roll_plastic', level=-9, near=2, reach=60, loop=True, rate=16000)
def roll_plastic(r, i):
    """Two small solid wheels under a bin."""
    return ground_in(r, 7, np.sort(r.uniform(90, 900, 10)), .018, 260, .95, 200, 1800), SR


# ------------------------------------------------------------------------------------------------- the road
@sound('tyre_dry', level=-9, near=3, reach=130, loop=True)
def tyre_dry(r, i):
    n = int(8*SR)
    x = shape(r.standard_normal(n), SR, lambda f: hump(f, 930, .75)+.5*hump(f, 260, .8)+.12*hump(f, 3500, .8))
    return unit(x)*(1+.08*drift(r, n, SR, 6)), SR


@sound('tyre_wet', level=-7, near=3, reach=170, loop=True)
def tyre_wet(r, i):
    """The hiss that tells anybody in bed what the morning is like."""
    n = int(8*SR)
    x = shape(r.standard_normal(n), SR, lambda f: .6*hump(f, 850, .8)+hump(f, 3000, 1.)+.35*hump(f, 260, .8))
    y = shape(dust(r, n, SR, 2500, 1, 3), SR, lambda f: hump(f, 4200, .7))
    return unit(x)*(1+.10*drift(r, n, SR, 8))+unit(y)*.35, SR


@sound('tyre_cobble', level=-7, near=3, reach=150, loop=True)
def tyre_cobble(r, i):
    n = int(8*SR)
    x = shape(r.standard_normal(n), SR, lambda f: hump(f, 420, .9)+.5*hump(f, 120, .6)+.2*hump(f, 1600, .8))
    k = np.zeros(n)
    t = 0.
    while t < n:
        put(k, one.thud(r, 1800, r.uniform(80, 130), .012)+struck(r, 1800, SR, (330, 700, 1300), (1, .6, .3), .006, .001)*.7, t, r.uniform(.3, 1))
        t += SR/r.normal(52, 7)
    return unit(x)*.7+unit(k), SR


@sound('eng_petrol', level=-13, near=3, reach=90, loop=True, tone=True)
def eng_petrol(r, i):
    """1300 cubic centimetres at 1800; the game stretches it from idling to fourth gear."""
    return engine(r, SR, 1800, 2.6, 4, .10, (70, 150, 290, 620), .05, 950), SR, cycles(1800, 2.6)


@sound('eng_diesel', level=-10, near=3, reach=120, loop=True, tone=True)
def eng_diesel(r, i):
    """The van and the cab: it hammers."""
    return engine(r, SR, 1100, 3.0, 4, .95, (55, 110, 230, 520), .08, 900), SR, cycles(1100, 3.)


@sound('eng_bus', level=-7, near=4, reach=190, loop=True, tone=True)
def eng_bus(r, i):
    return engine(r, SR, 800, 3.6, 6, .7, (40, 80, 165, 330), .06, 620, whine=.10), SR, cycles(800, 3.6)


@sound('eng_bike', level=-4, near=3, reach=260, loop=True, tone=True)
def eng_bike(r, i):
    return engine(r, SR, 2600, 2.2, 2, .15, (85, 170, 340, 800), .06, 2200), SR, cycles(2600, 2.2)


# ------------------------------------------------------------------------------------------------- wind that has something to play on
@sound('wires', level=-13, near=6, reach=200, loop=True, rate=16000)
def wires(r, i):
    """Rigging, aerials, the big wheel's cables: they sing when it blows."""
    n = int(14*SR)
    x = np.zeros(n)
    for f in (410, 562, 733, 1010, 1330):
        g = np.clip(.6+drift(r, n, SR, .35), 0, 3)
        x += unit(sweep(r.standard_normal(n), SR, f*(1+.05*drift(r, n, SR, .4)), 26, 1))*g*(600/f)**.5
    return x, SR
