"""Everything that happens once: feet, knocks, breakage, bells, horns, creatures, doors. See sound_kit.py; sounds.py builds the bank."""
import math

import numpy as np

from sound_kit import (TAU, arc, away, bp, bubbles, damp, db, dust, ease, engine, fall, hp, in_room, lp, modes, people, press, put, room, shape, sound, struck,
                       sweep, talk)

SR = 32000


def t_(n, sr=SR):
    return np.arange(n)/sr


def late(x, y, at, gain=1., sr=SR):
    """y on top of x from a time on; as long as it needs."""
    i = int(at*sr)
    out = np.zeros(max(len(x), i+len(y)))
    out[:len(x)] = x
    out[i:i+len(y)] += y*gain
    return out


def burst(r, n, a, b, tau, up=.0008, sr=SR):
    t = t_(n, sr)
    return bp(r.standard_normal(n), sr, a, b)*np.exp(-t/tau)*np.minimum(1, t/up)


# ------------------------------------------------------------------------------------------------- feet
def thud(r, n, f, tau, drop=.35, sr=SR):
    t = t_(n, sr)
    return np.sin(TAU*np.cumsum(f*(1+drop*np.exp(-t/.012)))/sr)*np.exp(-t/tau)*np.minimum(1, t/.0025)


def foot(r, heel, toe, gap=None, sr=SR, long=.42):
    """Two contacts: the heel, and the ball of the foot that rolls after it."""
    n = int(long*sr)
    gap = r.uniform(.075, .115) if gap is None else gap
    x = np.zeros(n)
    x = late(x, heel(n), 0, 1., sr)
    return late(x, toe(n)*r.uniform(.45, .7), gap, 1., sr)[:n]


def grit(r, n, rate, a, b, tau, amp=1.):
    return bp(dust(r, n, SR, rate*fall(n, SR, tau), amp, 3.), SR, a, b)*3


@sound('step_stone', 8, level=-10, near=2, reach=34, bend=.06)
def step_stone(r, i):
    def hit(n, k):
        x = thud(r, n, r.uniform(78, 98), .016)*.50*k
        x += struck(r, n, SR, (230, 400, 640, 960, 1420, 2150, 3100), (.35, .6, .8, .8, .62, .42, .22), (.012, .011, .010, .008, .006, .0042, .003), .00025, .08)*1.25
        return x+grit(r, n, 5200, 1700, 6000, .022)*r.uniform(.3, .7)+burst(r, n, 700, 3200, .006)*.20
    return foot(r, lambda n: hit(n, 1.), lambda n: hit(n, .4)+burst(r, n, 1500, 6000, .030, .012)*.05), SR


@sound('bare_stone', 8, level=-8, near=2, reach=30, bend=.07)
def bare_stone(r, i):
    """No shoes: heel without a click, then the ball comes down flat."""
    def slap(n, k):
        x = burst(r, n, 260, 1700, .009, .0012)*1.2+burst(r, n, 1500, 5200, .0045, .0006)*.55
        return (x+thud(r, n, r.uniform(95, 125), .013)*.3)*k+grit(r, n, 1500, 1800, 6500, .03)*.12
    return foot(r, lambda n: thud(r, n, r.uniform(82, 100), .014)*.42+burst(r, n, 200, 1300, .010, .002)*1.3, lambda n: slap(n, 2.6), r.uniform(.05, .085)), SR


@sound('step_cobble', 7, level=-9, near=2, reach=36, bend=.07)
def step_cobble(r, i):
    def hit(n, k):
        x = thud(r, n, r.uniform(85, 110), .014)*.6*k
        x += struck(r, n, SR, (320, 510, 760, 1150, 1650, 2400), (.5, .8, .8, .6, .4, .25), (.011, .011, .010, .008, .006, .004), .0003, .10)*1.1
        return x+grit(r, n, 3600, 1500, 6500, .018)*.6
    x = foot(r, lambda n: hit(n, 1.), lambda n: hit(n, .5), r.uniform(.06, .12))
    if r.random() < .5:                                     # the sole slips off a round stone
        x = late(x, burst(r, 3000, 1200, 5200, .028, .012), r.uniform(.12, .18), .10)
    return x, SR


@sound('step_gravel', 7, level=-8, near=2, reach=34, bend=.07)
def step_gravel(r, i):
    n = int(.5*SR)
    t = t_(n)
    env = np.exp(-((t-.045)/.035)**2)+.75*np.exp(-((t-r.uniform(.14, .17))/.045)**2)
    x = np.zeros(n)
    for at in np.flatnonzero(r.random(n) < env*620/SR):     # pebble on pebble
        m = min(n-at, 700)
        f = r.uniform(1500, 6500)
        x[at:at+m] += modes(np.array((f, f*r.uniform(1.3, 1.9))), np.array((1., .6)), np.array((.0022, .0014)), np.zeros(2), m, SR)*r.random()**2.2
    x += bp(r.standard_normal(n), SR, 500, 3200)*env*.10
    return x*.9+late(np.zeros(n), thud(r, 4000, 82, .02), .02, .45)[:n], SR


@sound('step_shingle', 6, level=-6, near=2, reach=40, bend=.06)
def step_shingle(r, i):
    """The beach: bigger stones, and the foot goes in."""
    n = int(.7*SR)
    t = t_(n)
    env = np.exp(-((t-.07)/.05)**2)+.8*np.exp(-((t-.22)/.075)**2)
    x = np.zeros(n)
    for at in np.flatnonzero(r.random(n) < env*420/SR):
        m = min(n-at, 1000)
        f = r.uniform(900, 3600)
        x[at:at+m] += modes(np.array((f, f*r.uniform(1.4, 2.2))), np.array((1., .5)), np.array((.0042, .002)), np.zeros(2), m, SR)*r.random()**2
    return x+bp(r.standard_normal(n), SR, 300, 2000)*env*.12+late(np.zeros(n), thud(r, 5000, 70, .03), .03, .5)[:n], SR


@sound('step_grass', 6, level=-15, near=2, reach=22, bend=.08)
def step_grass(r, i):
    n = int(.42*SR)
    t = t_(n)
    env = .7*np.exp(-((t-.03)/.022)**2)+np.exp(-((t-r.uniform(.12, .16))/.05)**2)
    x = bp(r.standard_normal(n), SR, 700, 5200, 1)*env*.4*(1+.6*np.abs(lp(r.standard_normal(n), SR, 90))*6)
    x += bp(dust(r, n, SR, env*900, 1., 3), SR, 1500, 8000)*1.4
    return x+late(np.zeros(n), thud(r, 4000, r.uniform(62, 75), .026), .008, 1.1)[:n], SR


@sound('step_snow', 6, level=-10, near=2, reach=26, bend=.06)
def step_snow(r, i):
    """Dry snow gives way in little shears: they come so fast that they creak."""
    n = int(.6*SR)
    t = t_(n)
    env = ease(t/.03)*ease((.36-t)/.22)
    rate = 190+130*ease(t/.3)
    p = np.cumsum(rate*(1+.35*lp(r.standard_normal(n), SR, 60)*8))/SR
    tick = np.diff(np.floor(p), prepend=0) > 0
    x = np.where(tick, r.uniform(.3, 1, n), 0.)
    x = bp(x, SR, 420, 2600, 1)*3+bp(r.standard_normal(n), SR, 600, 4200, 1)*.13*(1+2*np.abs(lp(r.standard_normal(n), SR, 200)*6))
    return x*env+late(np.zeros(n), thud(r, 4000, 64, .03), .0, .22)[:n], SR


@sound('step_wood', 6, level=-7, near=2, reach=40, bend=.06)
def step_wood(r, i):
    """A plank with nothing under it."""
    base = r.uniform(95, 130)

    def hit(n, k):
        x = struck(r, n, SR, base*np.array((1, 1.62, 2.3, 3.4, 4.9, 7.3, 11.)), (.55, .7, .85, .9, .75, .5, .28), (.040, .034, .028, .022, .016, .011, .007), .0003, .04)*1.2
        return x*k+grit(r, n, 2500, 1500, 6000, .015)*.6+burst(r, n, 700, 3600, .006)*.9*k
    x = foot(r, lambda n: hit(n, 1.), lambda n: hit(n, .55), long=.5)
    if i % 3 == 2:
        x = late(x, creak(r, .22, r.uniform(420, 620), 26), .08, .10)
    return x, SR


@sound('step_steel', 5, level=-7, near=2, reach=45, bend=.05)
def step_steel(r, i):
    """A grating or a chequered plate."""
    f = np.sort(r.uniform(160, 3800, 26))

    def hit(n, k):
        return struck(r, n, SR, f, (300/f)**.25, damp(f, 11, .0045), .0003, .004)*k+burst(r, n, 1200, 7000, .005)*.9
    return foot(r, lambda n: hit(n, 1.), lambda n: hit(n, .6), long=.55), SR


@sound('step_wet', 6, level=-15, near=2, reach=24, bend=.08)
def step_wet(r, i):
    """What a wet pavement adds to any step."""
    n = int(.36*SR)
    t = t_(n)
    env = np.exp(-((t-.018)/.014)**2)+.7*np.exp(-((t-.115)/.03)**2)
    x = bp(r.standard_normal(n), SR, 1800, 9000, 1)*env*.5*(1+.8*np.abs(lp(r.standard_normal(n), SR, 140))*7)
    return x+bubbles(r, n, SR, env*420, 900, 4200, .10)[:n]*.7, SR


@sound('step_puddle', 5, level=-6, near=2, reach=34, bend=.08)
def step_puddle(r, i):
    n = int(.6*SR)
    t = t_(n)
    env = np.exp(-((t-.03)/.022)**2)+.4*np.exp(-t/.13)
    x = bp(r.standard_normal(n), SR, 500, 7000, 1)*env*.5
    return x+bubbles(r, n, SR, (np.exp(-t/.12))*700, 380, 3200, .09)[:n]*1.1+late(np.zeros(n), thud(r, 4000, 90, .02), .0, .35)[:n], SR


@sound('scuff', 5, level=-15, near=2, reach=22, bend=.08)
def scuff(r, i):
    n = int(.34*SR)
    e = arc(n, .05, .16, SR)
    f = 1500+900*np.sin(math.pi*np.arange(n)/n)+300*lp(r.standard_normal(n), SR, 25)*10
    return sweep(r.standard_normal(n), SR, np.maximum(f, 300), 1.3, 1)*e*(1+.5*lp(r.standard_normal(n), SR, 70)*8)+grit(r, n, 1500, 2500, 9000, .2)*.4, SR


@sound('landing', 4, level=-3, near=2, reach=60, bend=.05)
def landing(r, i):
    """Both feet and the knees after them."""
    n = int(.6*SR)
    x = thud(r, n, 66, .045)*.8+late(np.zeros(n), thud(r, 8000, 72, .035), r.uniform(.012, .03), .6)[:n]
    x += burst(r, n, 250, 2600, .016)*1.6+grit(r, n, 6000, 1500, 6500, .035)*.9
    return x+late(np.zeros(n), burst(r, 8000, 400, 2500, .05, .03), .09, .14)[:n], SR


@sound('heels', 6, level=-7, near=3, reach=70, bend=.10)
def heels(r, i):
    """Six to nine steps of a passer-by, some way off; every other variant in heels."""
    sharp = i % 2 == 0
    k = r.integers(6, 10)
    gap = r.uniform(.46, .56)
    x = np.zeros(int((k*gap+.4)*SR))
    f = r.uniform(1500, 2100) if sharp else r.uniform(420, 560)
    for q in range(k):
        m = 2600
        s = struck(r, m, SR, (f*.5, f, f*1.55, f*2.3), (.5, 1, .6, .3), .006 if sharp else .010, .0004 if sharp else .0016, .03)+thud(r, m, 110, .012)*(.3 if sharp else .9)
        s += grit(r, m, 2500, 2000, 7000, .015)*.3
        x = late(x, s, q*gap+r.normal(.02, .008), .55+.45*math.sin(math.pi*(q+.5)/k))
    return x, SR


# ------------------------------------------------------------------------------------------------- struck things
def tumble(r, one, hits, first=.22, less=.62, long=2.):
    """The same thing comes down again and again, sooner and softer."""
    x = one(1.)
    t, gap, g = 0., first*r.uniform(.8, 1.2), 1.
    for _ in range(hits):
        t += gap
        gap *= r.uniform(less-.08, less+.08)
        g *= r.uniform(.45, .75)
        x = late(x, one(g), t, g)
    return x[:int(long*SR)]


@sound('hit_wood', 6, level=-8, near=2, reach=70, bend=.10)
def hit_wood(r, i):
    f = np.sort(r.uniform(150, 2600, 16))

    def one(g):
        n = int(.35*SR)
        return struck(r, n, SR, f, (260/f)**.35, damp(f, 22, .028), .0003+.0008*(1-g), .02)+burst(r, n, 900, 6000, .005)*1.4*g+thud(r, n, 95, .02)*.7
    return tumble(r, one, i % 3, long=1.2), SR


@sound('hit_steel', 6, level=-6, near=2, reach=110, bend=.09)
def hit_steel(r, i):
    """A bin, a barrel, a railing: hollow sheet."""
    f = np.sort(np.r_[r.uniform(170, 900, 9), r.uniform(900, 5200, 22)])

    def one(g):
        n = int(1.1*SR)
        return struck(r, n, SR, f, (400/f)**.30, damp(f, 5.5, .0034), .00015+.0005*(1-g), .003)+burst(r, n, 1800, 10000, .006)*1.6*g
    return tumble(r, one, i % 3, .26, long=1.9), SR


@sound('hit_post', 4, level=-3, near=3, reach=160, bend=.05)
def hit_post(r, i):
    """A lamp standard takes a car: the whole length of it hums."""
    n = int(2.6*SR)
    k = np.arange(3, 26)
    f = 7.3*(k+.5)**2*r.uniform(.95, 1.05)
    f = np.r_[f, r.uniform(700, 4600, 14)]
    x = struck(r, n, SR, f, (300/np.maximum(f, 90))**.35, damp(f, 1.6, .0012), .0004, .01)
    return x+burst(r, n, 500, 9000, .014)*3+thud(r, n, 58, .05)*1.3+late(np.zeros(n), struck(r, 20000, SR, (2300, 3150, 4800), (1, .7, .5), .12, .0002), .03, .7)[:n], SR


@sound('hit_box', 4, level=-2, near=4, reach=220, bend=.06)
def hit_box(r, i):
    """A container or a skip: plate steel with a room in it."""
    n = int(2.4*SR)
    f = np.sort(np.r_[r.uniform(34, 160, 8), r.uniform(160, 1500, 34), r.uniform(1500, 4000, 16)])
    x = struck(r, n, SR, f, (120/f)**.55, damp(f, 2.4, .0048), .0004, .004)
    return in_room(x+burst(r, n, 400, 7000, .012)*3.2, room(r, SR, .8, 2600, .006), 1, .35)[:n], SR


@sound('hit_plastic', 5, level=-10, near=2, reach=60, bend=.10)
def hit_plastic(r, i):
    """A wheelie bin: a drum that would rather not ring."""
    f = np.sort(np.r_[r.uniform(75, 260, 5), r.uniform(260, 2300, 14)])

    def one(g):
        n = int(.45*SR)
        return struck(r, n, SR, f, (150/f)**.6, damp(f, 16, .035), .0007, .02)+burst(r, n, 900, 5500, .008)*.8
    x = tumble(r, one, i % 3, long=1.3)
    if i % 2:
        x = late(x, one(.5), .16, .35)                      # its lid
    return x, SR


@sound('hit_stone', 5, level=-8, near=2, reach=70, bend=.08)
def hit_stone(r, i):
    n = int(.5*SR)
    f = np.sort(r.uniform(260, 3800, 14))
    x = struck(r, n, SR, f, (600/f)**.2, damp(f, 60, .03), .0005, .02)+thud(r, n, 74, .03)*1.3+burst(r, n, 900, 7000, .010)*.6
    return x+late(np.zeros(n), grit(r, 9000, 900, 1200, 7000, .1), .05, .9)[:n], SR


@sound('hit_glass', 4, level=-14, near=2, reach=50, bend=.10)
def hit_glass(r, i):
    """Bottles that touch."""
    def one(g):
        f = r.uniform(1900, 3100)
        n = int(.4*SR)
        return struck(r, n, SR, f*np.array((.44, 1, 1.83, 2.7, 3.6)), (.35, 1, .8, .5, .3), (.05, .07, .045, .03, .02), .00015, .01)
    x = one(1)
    for k in range(r.integers(1, 5)):
        x = late(x, one(1), r.uniform(.03, .4), r.uniform(.2, .8))
    return x, SR


@sound('hit_bags', 4, level=-17, near=2, reach=34, bend=.10)
def hit_bags(r, i):
    n = int(.7*SR)
    e = arc(n, .008, .5, SR)*fall(n, SR, .16)
    x = bp(dust(r, n, SR, 3400*e, 1, 3), SR, 1100, 9000, 1)*1.7+bp(r.standard_normal(n), SR, 250, 2500, 1)*e*.25
    return x+thud(r, n, 80, .04)*.7, SR


@sound('hit_leaves', 4, level=-16, near=2, reach=36, bend=.10)
def hit_leaves(r, i):
    n = int(.9*SR)
    e = arc(n, .03, .6, SR)
    x = bp(r.standard_normal(n), SR, 1500, 9000, 1)*e*(.3+np.abs(lp(r.standard_normal(n), SR, 30))*6)
    return x*.5+bp(dust(r, n, SR, 500*e, 1, 2.5), SR, 700, 6000)*2.2, SR


@sound('hit_cloth', 3, level=-20, near=2, reach=24, bend=.1)
def hit_cloth(r, i):
    n = int(.4*SR)
    return burst(r, n, 120, 1100, .035, .006)+thud(r, n, 70, .03)*.6, SR


@sound('hit_rubber', 3, level=-15, near=2, reach=40, bend=.1)
def hit_rubber(r, i):
    def one(g):
        n = int(.3*SR)
        return thud(r, n, r.uniform(105, 130), .04, .5)+struck(r, n, SR, (240, 390, 640, 1100), (.9, .8, .5, .4), .018, .0008)+burst(r, n, 300, 2500, .008, .001)*.5
    return tumble(r, one, 1+i, .3, .75, 1.4), SR


@sound('hit_earth', 3, level=-15, near=2, reach=36, bend=.1)
def hit_earth(r, i):
    n = int(.4*SR)
    return thud(r, n, 62, .05)*.8+burst(r, n, 200, 2200, .02, .003)*1.+grit(r, n, 900, 800, 5500, .08)*1.2, SR


@sound('hit_water', 4, level=-6, near=3, reach=90, bend=.08)
def hit_water(r, i):
    n = int(1.6*SR)
    t = t_(n)
    x = bp(r.standard_normal(n), SR, 250, 6000, 1)*(np.exp(-t/.07)+.35*np.exp(-((t-.32)/.16)**2))*.8
    return x+bubbles(r, n, SR, 900*np.exp(-t/.35), 170, 1900, .08)[:n]*1.5+thud(r, n, 64, .07)*1.1, SR


@sound('break_glass', 4, level=-2, near=3, reach=150, bend=.05)
def break_glass(r, i):
    n = int(1.9*SR)
    x = burst(r, n, 1200, 13000, .010)*1.5+struck(r, n, SR, r.uniform(700, 3200, 10), np.ones(10), .03, .0002)
    for _ in range(r.integers(110, 170)):                   # shards, and shards of shards
        f = r.uniform(2400, 9500)
        m = 2600
        s = struck(r, m, SR, (f, f*r.uniform(1.3, 1.8), f*r.uniform(2, 2.8)), (1, .7, .4), r.uniform(.004, .022), .0001)
        at = .02+r.exponential(.24)+.12*(r.random() < .5)
        x = late(x, s, at, r.random()**1.8*math.exp(-at/.6))
    return x[:n], SR


@sound('break_wood', 3, level=-5, near=3, reach=100, bend=.07)
def break_wood(r, i):
    x = hit_wood(r, 0)[0]*.8
    for _ in range(r.integers(9, 16)):
        x = late(x, burst(r, 1500, r.uniform(500, 1500), r.uniform(3500, 7000), r.uniform(.002, .008), .0002), r.exponential(.09), r.random())
    return late(x, hit_wood(r, 2)[0], .25, .5), SR


@sound('break_steel', 3, level=-1, near=3, reach=170, bend=.05)
def break_steel(r, i):
    """Bolts shear at the foot of a post, and it goes over."""
    x = burst(r, int(.2*SR), 700, 9000, .006)*1.5
    x = late(x, hit_post(r, i)[0], .01, .8)
    n = int(.5*SR)
    f = 900+500*np.sin(np.arange(n)/n*3)
    x = late(x, sweep(r.standard_normal(n), SR, f, 9, 1)*arc(n, .1, .3, SR), .15, .5)
    return x, SR


# ------------------------------------------------------------------------------------------------- bells
BRONZE = ((.5, .30, 1.), (1., .34, .62), (1.19, .52, .50), (1.503, .26, .34), (2., 1., .40), (2.51, .34, .24), (2.66, .30, .22), (3.01, 1.05, .25), (4.17, 1., .19),
          (5.43, .85, .14), (6.79, .66, .105), (8.21, .46, .075), (9.7, .28, .05), (11.4, .20, .035), (13.2, .14, .025))


def bell(r, f, tau, seconds, sr, hard=.0009, clap=.25, dull=0.):
    """f: the note one hears (the prime); tau: how long the hum lives. Every partial is two, a little apart: no casting is round."""
    n = int(seconds*sr)
    a, b, c = np.array(BRONZE).T
    a = a*r.uniform(.9985, 1.0015, len(a))
    split = np.array((.25, .4, .55, .9, .8, 1.3, 1.6, 1.4, 2.2, 3., 3.4, 4., 5., 6., 7.))*r.uniform(.5, 1.3, len(a))*(f/200)**.5
    fr = np.r_[a*f, a*f+split]
    am = np.r_[b*.6, b*.4]*np.minimum(press(np.r_[a*f, a*f], hard), 1.3)*np.exp(-dull*np.r_[a, a])
    ta = np.r_[c, c*.92]*tau
    x = modes(fr, am, ta, r.uniform(-.3, .3, len(fr)), n, sr)*(1-ease(np.arange(n)/sr/seconds*4-3))
    x += modes(fr[8:15], am[8:15]*2.2, ta[8:15]*.25, np.zeros(7), n, sr)
    return x+bp(r.standard_normal(n), sr, 700, 4200)*fall(n, sr, .010)*clap*2


@sound('bell_hour', 1, level=5, near=30, reach=2600, bend=0, rate=16000, fine=True)
def bell_hour(r, i):
    """Old Werrin, four tons, for the hours."""
    x = bell(r, 146.2, 7.5, 15.5, 16000)
    return in_room(x, room(r, 16000, 1.4, 1600, .02), 1, .16), 16000


@sound('bell_peal', 8, level=4, near=30, reach=2200, bend=0, rate=16000, fine=True)
def bell_peal(r, i):
    """Eight in a major scale, the treble first."""
    f = 185.*(2, 15/8, 5/3, 3/2, 4/3, 5/4, 9/8, 1)[i]
    x = bell(r, f, 4.2*(185/f)**.5, 6., 16000, .0007, .2)
    return in_room(x, room(r, 16000, 1.2, 1800, .02), 1, .18), 16000


@sound('bell_town', 1, level=5, near=25, reach=1500, bend=0, rate=16000, fine=True)
def bell_town(r, i):
    """City Hall's clock: a cup of steel, sour and quick to be done."""
    x = bell(r, 233., 2.6, 6.5, 16000, .0006, .35)
    return in_room(x, room(r, 16000, .9, 2200, .02), 1, .15), 16000


@sound('bell_buoy', 4, level=-3, near=15, reach=900, bend=.01, fine=True, rate=22050)
def bell_buoy(r, i):
    sr = 22050
    x = np.zeros(int(4.2*sr))
    g = np.random.default_rng(77)                           # the same bell, however it is hit
    for k in range(1+i % 3):
        x = late(x, bell(np.random.default_rng(77), 318, 1.5, 4., sr, .0005, .2), k*r.uniform(.4, .9)+.01, r.uniform(.4, 1), sr)
    del g
    return x[:int(4.6*sr)], sr


@sound('bell_pub', 2, level=6, near=3, reach=70, bend=.01, fine=True)
def bell_pub(r, i):
    """The landlord pulls the rope of a brass ship's bell: last orders, then time."""
    x = np.zeros(int(3.*SR))
    for k in range((3, 7)[i]):
        x = late(x, bell(np.random.default_rng(5), 742, .75, 2., SR, .0003, .15), k*(.34, .24)[i]+r.normal(.02, .012), r.uniform(.7, 1))
    return x, SR


@sound('bell_school', 1, level=2, near=15, reach=420, bend=0, fine=True)
def bell_school(r, i):
    """An electric gong, nineteen strokes a second."""
    n = int(4.2*SR)
    hit = np.zeros(n)
    for k in range(int(3.6*19)):
        hit[int((k/19+r.normal(0, .001))*SR)+40] = r.uniform(.7, 1)
    ring = struck(np.random.default_rng(3), int(.6*SR), SR, (610, 1540, 2010, 2890, 3720, 5200, 6900), (.5, 1, .9, .8, .6, .4, .2), (.5, .3, .25, .16, .1, .06, .04), .0002)
    return np.convolve(hit, ring)[:n] if n < 4000 else np.fft.irfft(np.fft.rfft(hit, 2*n)*np.fft.rfft(ring, 2*n), 2*n)[:n], SR


@sound('bell_cycle', 2, level=-3, near=3, reach=60, bend=.03, fine=True)
def bell_cycle(r, i):
    x = np.zeros(int(1.1*SR))
    for q in range(2):
        for k in range(9):
            x = late(x, struck(np.random.default_rng(9), 9000, SR, (2350, 3890, 5600, 7400), (1, .8, .5, .3), (.12, .08, .05, .03), .0001), q*.3+k*.028+r.normal(.003, .001), .5+.5*math.sin(k/9*3.1))
    return x, SR


# ------------------------------------------------------------------------------------------------- air through reeds and pipes
def reed(r, f, seconds, sr, bright=6., wobble=.002, up=.05, down=.12, glide=0.):
    """A buzzing column of air; bright: how many harmonics carry."""
    n = int(seconds*sr)
    t = np.arange(n)/sr
    fr = f*(1+wobble*lp(r.standard_normal(n), sr, 5, 1)*30)*(1-.06*np.exp(-t/.05))*(1+glide*t/seconds)
    p = TAU*np.cumsum(fr)/sr+r.uniform(0, TAU)
    x = np.zeros(n)
    for k in range(1, int(min(sr*.45/f, bright*7))+1):
        x += np.sin(k*p+k*k*.13)/k**.35*math.exp(-k/bright)
    e = ease(t/up)*ease((seconds-t)/down)
    x = np.tanh(x*.8)*e
    return x+bp(r.standard_normal(n), sr, 400, 5000, 1)*e*.05


@sound('horn_fog', 1, level=14, near=30, reach=4200, bend=0, rate=16000, fine=True)
def horn_fog(r, i):
    """The mole's diaphone: a long bray and the grunt at its end."""
    sr = 16000
    x = reed(r, 178, 2.7, sr, 5, .0015, .10, .05)
    x = late(x, reed(r, 92, .75, sr, 7, .003, .03, .3, -.12), 2.66, 1.25, sr)
    return in_room(np.r_[x, np.zeros(3*sr)], room(r, sr, 3.2, 700, .25), 1, .30), sr


@sound('horn_ship', 2, level=14, near=30, reach=4200, bend=.01, rate=16000, fine=True)
def horn_ship(r, i):
    """The ferry says she is leaving; the second: a coaster."""
    sr = 16000
    long = (4.6, 2.2)[i]
    x = sum(reed(r, f, long, sr, b, .001, .28, .5) for f, b in (((82.5, 6), (98.2, 6), (123.8, 5)), ((146, 6), (185, 5)))[i])
    return in_room(np.r_[x, np.zeros(int(3.6*sr))], room(r, sr, 3.8, 650, .3), 1, .32), sr


@sound('horn_tug', 2, level=8, near=20, reach=1600, bend=.02, rate=16000, fine=True)
def horn_tug(r, i):
    sr = 16000
    x = reed(r, 233, .55, sr, 7, .002, .04, .08)+.8*reed(r, 277, .55, sr, 7, .002, .04, .08)
    if i:
        x = late(x, x.copy(), .8, 1., sr)
    return in_room(np.r_[x, np.zeros(2*sr)], room(r, sr, 2.2, 900, .2), 1, .25), sr


@sound('horn_train', 2, level=8, near=20, reach=1300, bend=.01, rate=22050, fine=True)
def horn_train(r, i):
    """High, then low, as every driver has done since steam."""
    sr = 22050
    x = reed(r, 372, .42, sr, 9, .002, .02, .05)
    x = late(x, reed(r, 311, .62, sr, 9, .002, .02, .1), .44, 1.05, sr)
    if i:
        x = late(x, reed(r, 372, .3, sr, 9, .002, .02, .05), 1.3, .9, sr)
    return in_room(np.r_[x, np.zeros(int(1.6*sr))], room(r, sr, 1.8, 1500, .1), 1, .22), sr


@sound('horn_works', 1, level=10, near=25, reach=1900, bend=0, rate=16000, fine=True)
def horn_works(r, i):
    """Tarn's hooter: steam finds its note, holds it and lets it go."""
    sr = 16000
    n = int(5.2*sr)
    t = np.arange(n)/sr
    f = 236*(1-.45*np.exp(-t/.35))*(1-.35*ease((t-4.2)/1.))
    p = TAU*np.cumsum(f)/sr
    e = ease(t/.5)*ease((5.1-t)/1.)
    x = sum(np.sin(k*p)*a for k, a in ((1, 1), (2, .5), (3, .45), (4, .16), (5, .14)))*e+bp(r.standard_normal(n), sr, 700, 5000, 1)*e*.35
    return in_room(np.r_[x, np.zeros(2*sr)], room(r, sr, 2.6, 900, .2), 1, .25), sr


@sound('horn_car', 4, level=2, near=5, reach=260, bend=.04, rate=22050)
def horn_car(r, i):
    f = r.uniform(350, 430)
    long = (.22, .5, .35, .9)[i]
    x = reed(r, f, long, SR, 11, .001, .008, .02)+reed(r, f*r.choice((1.19, 1.25, 1.26)), long, SR, 11, .001, .008, .02)
    if i == 2:
        x = late(x, x.copy(), .48)
    return bp(x, SR, 300, 6500, 1), SR


@sound('whistle_guard', 2, level=3, near=6, reach=260, bend=.02, fine=True)
def whistle_guard(r, i):
    """A pea whistle: two notes that fight, and the pea among them."""
    n = int((.9, 1.5)[i]*SR)
    t = t_(n)
    f = 2850*(1-.05*np.exp(-t/.04))
    pea = .5+.5*np.sign(np.sin(TAU*np.cumsum(38+4*np.sin(t*9))/SR))
    pea = lp(pea, SR, 300)
    p = TAU*np.cumsum(f*(1+.012*pea))/SR
    e = ease(t/.02)*ease((n/SR-t)/.06)*(.45+.55*pea)
    return (np.sin(p)+.7*np.sin(p*1.074)+.25*np.sin(2*p)+.35*bp(r.standard_normal(n), SR, 2000, 6000))*e, SR


@sound('siren', 1, level=6, near=10, reach=900, bend=0, rate=22050)
def siren(r, i):
    """A panda car in a hurry: long wails, some quick ones between."""
    sr = 22050
    n = int(9*sr)
    t = np.arange(n)/sr
    f = np.where(t < 6.2, 620+760*(.5-.5*np.cos(TAU*(t/3.1)))**.8, 620+760*(1-((t-6.2)*3.2) % 1)**1.2)
    p = TAU*np.cumsum(lp(f-620, sr, 30)+620)/sr
    x = np.tanh(2.2*(np.sin(p)+.3*np.sin(2*p+.5)))
    return bp(x, sr, 500, 4500, 1)*arc(n, .3, 1.2, sr), sr


@sound('alarm_car', 2, level=1, near=5, reach=420, bend=.02, rate=22050)
def alarm_car(r, i):
    """Nobody looks up."""
    sr = 22050
    n = int((9, 8)[i]*sr)
    t = np.arange(n)/sr
    if i == 0:
        f = 1500+900*np.abs(((t*2.4) % 1)*2-1)
    else:
        f = np.where((t*1.7) % 1 < .5, 1720., 2210.)
    x = np.tanh(3*np.sin(TAU*np.cumsum(f)/sr))
    return bp(x, sr, 900, 5000, 1)*arc(n, .01, .02, sr), sr


@sound('bleeper', 1, level=-3, near=5, reach=260, bend=.02, rate=22050)
def bleeper(r, i):
    """This vehicle is reversing, and says no more than that."""
    sr = 22050
    n = int(7.2*sr)
    t = np.arange(n)/sr
    on = lp(((t*1.05) % 1 < .5).astype(float), sr, 200)
    return np.tanh(2*np.sin(TAU*1240*t))*on, sr


@sound('phone', 1, level=-4, near=4, reach=110, bend=.0, fine=True)
def phone(r, i):
    """A box with nobody in it. Two gongs and a clapper, 0.4 on, 0.2 off, 0.4 on, 2 off."""
    n = int(6.4*SR)
    x = np.zeros(n)
    for start in (0, .6, 3., 3.6):
        for k in range(int(.4*25)):
            f = (1090, 1310)[k % 2]
            x = late(x, struck(np.random.default_rng(k % 2), 14000, SR, f*np.array((1, 2.42, 3.9, 5.6)), (1, .8, .45, .25), (.35, .2, .1, .05), .0002, .0), start+k/25, .8)
    return in_room(x[:n], room(r, SR, .18, 3000, .003), 1, .5), SR


def keyed(text, sr, dot, f, r, hand=.08):
    code = dict(zip('ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789?/=', ('.- -... -.-. -.. . ..-. --. .... .. .--- -.- .-.. -- -. --- .--. --.- .-. ... - ..- ...- .-- -..- -.-- --.. '
                    '----- .---- ..--- ...-- ....- ..... -.... --... ---.. ----. ..--.. -..-. -...-').split()))
    on = []
    t = .1
    for w in text.split():
        for c in w:
            for s in code[c]:
                d = dot*(3 if s == '-' else 1)*r.normal(1, hand)
                on.append((t, d))
                t += d+dot*r.normal(1, hand)
            t += 2*dot
        t += 4*dot
    n = int((t+.2)*sr)
    e = np.zeros(n)
    for a, d in on:
        e[int(a*sr):int((a+d)*sr)] = 1
    q = np.arange(n)/sr
    return lp(e, sr, 90, 1)*np.sin(TAU*f*q), n


@sound('morse', 4, level=-14, near=2, reach=45, bend=.0, rate=11025)
def morse(r, i):
    """Mere Radio on 500 kilohertz, through an open window. The last one is for the last night of December only."""
    sr = 11025
    text = ('CQ CQ DE KMR KMR QRU ? QSW 484', 'DE KMR = WX MERE SW 5 OCNL 7 RAIN GOOD', 'VVV DE KMR K', 'CQ DE KMR = WE CLOSE FOR EVER = 73 ES GOOD WATCH TO ALL = DE KMR SK')[i]
    x, n = keyed(text, sr, .062 if i < 3 else .085, 612, r, .08 if i < 3 else .17)
    hiss = bp(r.standard_normal(n), sr, 350, 2600)*.10*(1+.6*np.sin(np.arange(n)/sr*.9))
    crackle = bp(dust(r, n, sr, 9, 1, 2), sr, 300, 3000)*1.5
    return bp(x+hiss+crackle, sr, 350, 3000, 1), sr


# ------------------------------------------------------------------------------------------------- the quays
@sound('halyard', 10, level=-6, near=4, reach=150, bend=.0)
def halyard(r, i):
    """A rope slaps an aluminium mast; every mast has its own note."""
    n = int(.7*SR)
    f = np.array((1., 2.05, 3.25, 4.6, 6.1))*(620*2**(i*.137))
    x = struck(r, n, SR, f, (.7, 1, .7, .45, .3), damp(f, 7, .0032), .0005, .004)
    x += struck(r, n, SR, np.array((180, 330))*2**(i*.05), (.5, .4), .03, .001)
    x = late(x, x*.6, r.uniform(.05, .09), r.uniform(.1, .5))
    return x[:n], SR


@sound('rope', 6, level=-9, near=3, reach=60, bend=.1, rate=22050)
def rope(r, i):
    return creak(r, r.uniform(.6, 1.6), r.uniform(150, 340), r.uniform(12, 34), True), SR


def creak(r, seconds, f, rate, deep=False):
    """Stick and slip: a click each time it gives, through whatever it is made of."""
    n = int(seconds*SR)
    u = np.arange(n)/n
    pace = rate*(.6+1.3*np.sin(math.pi*u)**1.3)*(1+.25*lp(r.standard_normal(n), SR, 6, 1)*40)
    tick = np.diff(np.floor(np.cumsum(np.maximum(pace, 1))/SR), prepend=0) > 0
    x = np.where(tick, r.uniform(.4, 1, n), 0.)
    k = int(.12*SR)
    body = struck(r, k, SR, f*np.array((1, 1.9, 2.8, 4.3, 6.4)), (1, .9, .8, .7, .55), .010 if not deep else .022, .0002, .03)
    y = np.convolve(x, body)[:n] if n*k < 1 else np.fft.irfft(np.fft.rfft(x, n+k)*np.fft.rfft(body, n+k), n+k)[:n]
    return y*np.sin(math.pi*u)**.6


@sound('slap', 9, level=-3, near=3, reach=70, bend=.10)
def slap(r, i):
    """The harbour pats its wall."""
    n = int(r.uniform(.9, 1.5)*SR)
    t = t_(n)
    a = r.uniform(.06, .16)
    e = np.exp(-((t-a)/(a*.5))**2)+.4*np.exp(-np.maximum(t-a, 0)/.28)*(t > a)
    x = bp(r.standard_normal(n), SR, 160, 1500, 1)*e*.6+bubbles(r, n, SR, 260*e, 240, 2600, .08)[:n]*2.+bp(r.standard_normal(n), SR, 1500, 7000, 1)*e**2*.35
    return x+thud(r, n, 95, .05)*.25, SR


@sound('wave', 5, level=4, near=8, reach=420, bend=.07)
def wave(r, i):
    """One sea on the shingle: it rears, falls, runs up hissing, and drags the stones down again."""
    n = int(r.uniform(7.2, 8.6)*SR)
    t = t_(n)
    brk = 1.5+.3*r.random()
    size = r.uniform(.8, 1.2)
    e1 = np.exp(-((t-brk)/.55)**2)*(t < brk)+np.exp(-(t-brk)/.7)*(t >= brk)
    fc = 260+2600*size*np.exp(-((t-brk-.15)/.45)**2)+900*np.exp(-np.maximum(t-brk, 0)/1.3)
    x = sweep(r.standard_normal(n), SR, fc, .7, 0)*e1*(1+.5*lp(r.standard_normal(n), SR, 14, 1)*20)
    run = ease((t-brk-.2)/.7)*np.exp(-np.maximum(t-brk-1., 0)/.9)
    x += hp(r.standard_normal(n), SR, 1700, 1)*run*.16*(1+.4*lp(r.standard_normal(n), SR, 9, 1)*25)
    back = ease((t-brk-1.5)/.9)*ease((n/SR-.1-t)/2.2)
    stones = np.zeros(n)
    k = r.random(n) < back*2300/SR
    stones[k] = r.choice((-1, 1), k.sum())*r.random(k.sum())**3
    size = r.integers(0, 30, n)
    for q in range(30):                                     # pebbles from an egg to a pea
        f = 1500*2**(q/30*2.4)
        x += np.convolve(np.where(size == q, stones, 0.), modes(np.array((f, f*1.57)), np.array((1., .5)), np.array((3.4, 2.))/f, np.zeros(2), 300, SR))[:n]*.6
    return x+bubbles(r, n, SR, 500*e1, 90, 900, .05)[:n]*.35, SR


@sound('clank', 8, level=-2, near=8, reach=420, bend=.1, rate=22050)
def clank(r, i):
    """Somewhere in the docks somebody drops a shackle; by the third yard wall only this is left of it."""
    n = int(2.4*SR)
    f = np.sort(r.uniform(260, 3400, 18))*(1 if i % 2 else .6)
    x = struck(r, n, SR, f, (500/f)**.2, damp(f, 3.2, .0022), .0002, .003)
    if i % 3 == 1:
        x = late(x, x.copy(), r.uniform(.12, .4), .5)[:n]
    return away(in_room(x, room(r, SR, 1.6, 1800, .05), .8, .5), SR, 60), SR


@sound('chain', 3, level=-3, near=5, reach=220, bend=.06, rate=22050)
def chain(r, i):
    """A cable runs out through its hawse."""
    long = r.uniform(1.8, 3.2)
    n = int(long*SR)
    x = np.zeros(n)
    t = 0.
    f = np.sort(r.uniform(300, 4200, 16))
    while t < long-.3:
        x = late(x, struck(r, 7000, SR, f*r.uniform(.94, 1.06), (700/f)**.1, damp(f, 16, .006), .00015), t, r.uniform(.4, 1))
        t += r.uniform(.045, .09)*(1+.8*(t/long)**3)
    return x[:n]*arc(n, .05, .3, SR), SR


@sound('goods', 4, level=0, near=10, reach=500, bend=.06, rate=22050)
def goods(r, i):
    """Boxes put down on boxes: the crane's cable, the corner castings, the boom of forty empty feet."""
    x = hit_box(r, i)[0]
    x = late(x, hit_box(r, i+1)[0], r.uniform(.15, .5), .6)
    n = int(1.4*SR)
    whirr = sweep(r.standard_normal(n), SR, 700+500*np.arange(n)/n, 6, 1)*arc(n, .3, .3, SR)
    return away(late(whirr*.5, x, 1.2), SR, 45), SR


# ------------------------------------------------------------------------------------------------- creatures
def cry(r, sr, way, body, harm, rough=0., rate=70., noise=.03, vib=0.):
    """A voice along points (seconds, hertz, loudness); harm: strength of its harmonics; body: (hertz, octaves) the throat likes."""
    t0, f0, a0 = np.array(way, float).T
    n = int(t0[-1]*sr)
    t = np.arange(n)/sr
    f = np.interp(t, t0, f0)
    f = lp(np.r_[np.full(400, f[0]), f], sr, 60, 1)[400:]*(1+vib*np.sin(TAU*24*t))
    a = lp(np.interp(t, t0, a0), sr, 90, 1)
    p = TAU*np.cumsum(f*(1+.004*lp(r.standard_normal(n), sr, 30, 1)*15))/sr
    x = np.zeros(n)
    for k, h in enumerate(harm, 1):
        fk = f*k
        g = np.exp(-.5*(np.log2(np.maximum(fk, 1)/body[0])/body[1])**2)*(fk < sr*.45)
        x += h*g*np.sin(k*p)
    if rough:
        x *= 1-rough*(.5+.5*np.sin(TAU*rate*t+2*np.sin(TAU*rate*.31*t)))
    return (x+bp(r.standard_normal(n), sr, body[0]*.6, min(body[0]*2.2, sr*.45), 1)*noise)*a


GULL = (.55, 1., .85, .7, .5, .35, .22, .14, .08)


@sound('gull_long', 5, level=2, near=8, reach=520, bend=.07, rate=22050)
def gull_long(r, i):
    """The herring gull's long call: two drawn out with the head down, then the string of them thrown at the sky."""
    b = r.uniform(.92, 1.1)
    x = np.zeros(200)
    t = .02
    for k in range(2):
        d = r.uniform(.5, .7)
        x = late(x, cry(r, SR, ((0, 620*b, 0), (.08, 780*b, .6), (d*.6, 830*b, .8), (d, 640*b, 0)), (2300, .9), GULL, .35, 82), t, .6)
        t += d+.08
    for k in range(r.integers(6, 11)):
        d = r.uniform(.24, .30)
        top = 1180*b*(1-.018*k)
        x = late(x, cry(r, SR, ((0, 700*b, 0), (.035, top, 1), (d*.5, top*.95, .9), (d*.85, top*.62, .5), (d, top*.55, 0)), (2600, .9), GULL, .22, 95), t, .95-.04*k)
        t += d+r.uniform(.05, .08)+.006*k
    return x, SR


@sound('gull_mew', 6, level=0, near=8, reach=420, bend=.08, rate=22050)
def gull_mew(r, i):
    d = r.uniform(.6, 1.15)
    b = r.uniform(.9, 1.15)
    x = cry(r, SR, ((0, 700*b, 0), (.07, 960*b, .8), (d*.45, 1090*b, 1), (d*.8, 900*b, .7), (d, 690*b, 0)), (2300, 1.), GULL, .12, 60, vib=.006)
    if i % 2:
        x = late(x, cry(r, SR, ((0, 720*b, 0), (.05, 980*b, .7), (.3, 1010*b, .8), (.5, 720*b, 0)), (2300, 1.), GULL, .12, 60), d+.12, .8)
    return x, SR


@sound('gull_laugh', 4, level=0, near=8, reach=420, bend=.06, rate=22050)
def gull_laugh(r, i):
    b = r.uniform(.9, 1.1)
    x = np.zeros(100)
    t = .01
    for k in range(r.integers(3, 6)):
        x = late(x, cry(r, SR, ((0, 560*b, 0), (.02, 800*b, 1), (.08, 740*b, .8), (.13, 520*b, 0)), (1900, .9), GULL, .3, 90), t)
        t += r.uniform(.17, .21)
    return x, SR


@sound('pigeon_wood', 3, level=-4, near=6, reach=220, bend=.04, rate=16000)
def pigeon_wood(r, i):
    """Two Sundays out of three in one bird: my TOE hurts, Bet-ty."""
    x = np.zeros(100)
    t = .05
    f = r.uniform(455, 500)
    for rep in range(3):
        for d, p, a, gap in ((.28, .96, .6, .06), (.52, 1.04, 1., .10), (.46, 1., .9, .22), (.24, 1.02, .7, .06), (.30, .98, .75, .3)):
            x = late(x, cry(r, SR, ((0, f*p*.9, 0), (.05, f*p, a), (d*.7, f*p*.98, a*.9), (d, f*p*.88, 0)), (520, .8), (1, .22, .06), .10, 28, .10), t)
            t += d+gap
        if rep == 1 and i == 2:
            break
    return late(x, cry(r, SR, ((0, f*.9, 0), (.05, f*.96, .6), (.25, f*.86, 0)), (520, .8), (1, .2), .1, 28, .1), t), SR


@sound('pigeon_town', 5, level=-8, near=4, reach=70, bend=.08, rate=16000)
def pigeon_town(r, i):
    """Feral ones under an eave: a bubbling coo that turns over itself."""
    x = np.zeros(100)
    t = .02
    for k in range(r.integers(1, 4)):
        d = r.uniform(.5, .8)
        f = r.uniform(250, 300)
        x = late(x, cry(r, SR, ((0, f, 0), (.1, f*1.1, .7), (d*.45, f*1.55, 1), (d*.75, f*1.2, .8), (d, f*.9, 0)), (420, .9), (1, .35, .1), .55, r.uniform(20, 26), .10), t)
        t += d+r.uniform(.12, .5)
    return x, SR


@sound('wings', 4, level=-8, near=3, reach=60, bend=.1)
def wings(r, i):
    """Off they go: claps first, then air."""
    n = int(1.9*SR)
    x = np.zeros(n)
    for b in range(r.integers(1, 4)):
        t, gap = r.uniform(0, .15), r.uniform(.085, .11)
        for k in range(14):
            x = late(x, burst(r, 2200, 350, 3600, .012, .004)*(1.6 if k < 4 else .8), t, r.uniform(.5, 1)*math.exp(-k/9))[:n]
            t += gap
    return x, SR


@sound('sparrow', 7, level=-6, near=4, reach=90, bend=.1)
def sparrow(r, i):
    x = np.zeros(100)
    t = .01
    for k in range(r.integers(2, 7)):
        f = r.uniform(3100, 4300)
        d = r.uniform(.05, .10)
        x = late(x, cry(r, SR, ((0, f*.8, 0), (d*.25, f*1.18, 1), (d*.6, f*.95, .8), (d, f*.72, 0)), (4000, 1.), (1, .35, .1), .2, 130, .02), t, r.uniform(.5, 1))
        t += d+r.uniform(.12, .42)
    return x, SR


@sound('blackbird', 9, level=-3, near=6, reach=260, bend=.06, rate=44100)
def blackbird(r, i):
    """From a chimney pot: a slow fluted phrase, and a scratchy afterthought."""
    sr = 44100
    x = np.zeros(100)
    t = .02
    f = r.uniform(1750, 2150)
    for k in range(r.integers(4, 7)):
        d = r.uniform(.11, .26)
        a = f*r.choice((.84, 1., 1.12, 1.26, 1.34, 1.5))
        b = a*r.choice((.8, .94, 1., 1.12, 1.25))
        x = late(x, cry(r, sr, ((0, a, 0), (.02, a, 1), (d*.6, b, .9), (d, b*.97, 0)), (2300, 1.2), (1, .10, .03), 0, 40, .01, vib=r.choice((0, 0, .02))), t, r.uniform(.6, 1), sr)
        t += d+r.uniform(.01, .07)
    for k in range(r.integers(3, 9)):
        d = r.uniform(.02, .05)
        a = r.uniform(3800, 7200)
        x = late(x, cry(r, sr, ((0, a, 0), (d*.3, a*r.uniform(.7, 1.4), .5), (d, a, 0)), (5200, 1.), (1, .2), .2, 200, .01), t, .35, sr)
        t += d+r.uniform(.005, .04)
    return x, sr


@sound('robin', 5, level=-8, near=5, reach=160, bend=.05, rate=44100)
def robin(r, i):
    """Winter evenings under the lamps: thin silver, falling."""
    sr = 44100
    x = np.zeros(100)
    t = .02
    for k in range(r.integers(6, 12)):
        d = r.uniform(.05, .28)
        a = r.uniform(3000, 6200)
        b = a*r.uniform(.6, 1.1)
        x = late(x, cry(r, sr, ((0, a, 0), (.012, a, .9), (d*.7, b, .7), (d, b, 0)), (4500, 1.2), (1, .06), 0, 40, .005, vib=r.choice((0, 0, .035))), t, r.uniform(.4, 1), sr)
        t += d+r.uniform(.0, .06)
    return x, sr


@sound('swifts', 4, level=-10, near=10, reach=320, bend=.05, rate=44100)
def swifts(r, i):
    """A screaming party goes round the houses."""
    sr = 44100
    n = int(2.4*sr)
    x = np.zeros(n)
    for b in range(r.integers(3, 7)):
        d = r.uniform(.5, .9)
        f = r.uniform(5000, 6300)
        s = cry(r, sr, ((0, f*.8, 0), (.05, f, .8), (d*.6, f*1.08, 1), (d, f*.86, 0)), (5600, .8), (1, .2), .75, r.uniform(95, 130), .05)
        x = late(x, s, r.uniform(0, 1.4), r.uniform(.3, 1), sr)
    return x[:n], sr


@sound('crow', 5, level=-5, near=8, reach=420, bend=.07, rate=22050)
def crow(r, i):
    x = np.zeros(100)
    t = .02
    for k in range(r.integers(1, 5)):
        d = r.uniform(.22, .34)
        f = r.uniform(300, 360)
        s = cry(r, SR, ((0, f*.8, 0), (.03, f*1.1, 1), (d*.7, f, .9), (d, f*.7, 0)), (1350, .85), (1, .9, 1, .95, .8, .7, .6, .5, .35, .25), .55, r.uniform(60, 90), .5)
        x = late(x, np.tanh(s*1.4), t)
        t += d+r.uniform(.16, .5)
    return x, SR


@sound('owl', 2, level=-6, near=10, reach=420, bend=.04, rate=16000)
def owl(r, i):
    if i:                                                   # she answers
        return cry(r, SR, ((0, 800, 0), (.04, 1300, .8), (.12, 1900, 1), (.28, 1500, .6), (.36, 1100, 0)), (1600, .9), (1, .5, .3, .1), .35, 70, .15), SR
    x = cry(r, SR, ((0, 700, 0), (.12, 780, .8), (.7, 760, .9), (.95, 640, 0)), (800, .7), (1, .12, .05), 0, 20, .05)
    x = late(x, cry(r, SR, ((0, 700, 0), (.05, 740, .4), (.12, 700, 0)), (800, .7), (1, .1), 0, 20, .05), 2.6)
    s = cry(r, SR, ((0, 720, 0), (.1, 800, .9), (1.2, 780, 1), (1.6, 640, 0)), (800, .7), (1, .14, .05), .55, 13, .05, vib=.004)
    return late(x, s, 2.9), SR


@sound('dog', 8, level=2, near=5, reach=360, bend=.03)
def dog(r, i):
    """Four dogs, two moods each."""
    who = i//2
    f = (190, 270, 430, 620)[who]*r.uniform(.96, 1.04)
    body = ((750, .9), (950, .9), (1300, .85), (1800, .8))[who]
    x = np.zeros(100)
    t = .01
    for k in range(r.integers(1, 3) if i % 2 else r.integers(3, 7)):
        d = (.20, .17, .13, .09)[who]*r.uniform(.85, 1.15)
        s = cry(r, SR, ((0, f*.8, 0), (.018, f*1.5, 1), (d*.45, f*1.75, .9), (d, f*.75, 0)), body, (1, 1, .9, .8, .7, .55, .4, .3, .2, .15), .25, 45, .7)
        x = late(x, np.tanh(s*2), t, r.uniform(.7, 1))
        t += d+r.choice((r.uniform(.1, .2), r.uniform(.35, .8)), p=(.6, .4))
    return x, SR


# ------------------------------------------------------------------------------------------------- the town's own noises
@sound('door', 6, level=-5, near=3, reach=70, bend=.08)
def door(r, i):
    """A front door: the latch, the slam in its frame, a knocker that jumps, sometimes a letterbox after it."""
    n = int(.8*SR)
    x = thud(r, n, 72, .06)*1.4+struck(r, n, SR, r.uniform(90, 900, 14), np.ones(14), .03, .002)*.8+burst(r, n, 300, 3000, .008)*.6
    x = late(burst(r, 1200, 1800, 6000, .004)*.35, x, .05)
    if i % 2:
        x = late(x, struck(r, 9000, SR, (1450, 2380, 3700), (1, .7, .5), .05, .0004), .085, .22)
    return in_room(x, room(r, SR, .35, 1500, .008), 1, .25), SR


@sound('door_pub', 4, level=-6, near=3, reach=60, bend=.06)
def door_pub(r, i):
    """Spring, creak, swing, and swing again."""
    x = creak(r, .5, r.uniform(380, 620), 30)*.5
    n = int(.4*SR)
    for k, g in enumerate((1, .5, .22)):
        x = late(x, thud(r, n, 92, .035)*g+burst(r, n, 250, 1500, .012)*.4*g, .75+k*.42)
    return x, SR


@sound('car_door', 6, level=-2, near=3, reach=110, bend=.05)
def car_door(r, i):
    n = int(.55*SR)
    x = thud(r, n, r.uniform(62, 80), .05)*1.5+struck(r, n, SR, r.uniform(110, 1300, 18), (1,)*18, damp(r.uniform(110, 1300, 18), 22, .02), .0015)*.9+burst(r, n, 900, 6000, .005)*.5
    return late(x, burst(r, 2500, 1500, 5000, .006), r.uniform(.012, .03), .3), SR


@sound('slam_train', 8, level=6, near=5, reach=260, bend=.07)
def slam_train(r, i):
    """A compartment door goes home: a hundredweight of steel, wood and glass in a hollow coach."""
    n = int(1.1*SR)
    f = r.uniform(70, 1700, 26)
    x = thud(r, n, 58, .07)*1.8+struck(r, n, SR, f, (200/np.maximum(f, 80))**.4, damp(f, 9, .012), .0011)*1.1+burst(r, n, 400, 5000, .009)*.8
    x = late(x, struck(r, 9000, SR, (980, 1670, 2650, 4100), (1, .8, .6, .4), .05, .0004), .02, .35)      # its handle and its lock
    return in_room(x, room(r, SR, 1.3, 2200, .015), 1, .3), SR


@sound('shutter', 3, level=-1, near=5, reach=220, bend=.05)
def shutter(r, i):
    """A shop's roller goes up; the last one comes down."""
    long = r.uniform(1.6, 2.6)
    x = np.zeros(int((long+.7)*SR))
    f = np.sort(r.uniform(220, 5200, 24))
    t = .02
    while t < long:
        x = late(x, struck(r, 6000, SR, f*r.uniform(.97, 1.03), (700/f)**.25, damp(f, 20, .010), .0005), t, r.uniform(.4, .9)*(.5+.5*t/long))
        t += r.uniform(.028, .042)*(1.3-.5*t/long)
    return late(x, hit_steel(r, 0)[0], long, 1.3), SR


@sound('gate', 4, level=-6, near=3, reach=60, bend=.06)
def gate(r, i):
    """An iron gate on a dry hinge, and its latch."""
    n = int(r.uniform(.5, .9)*SR)
    u = np.arange(n)/n
    f = r.uniform(900, 1500)*(1+.35*np.sin(math.pi*u)+.05*lp(r.standard_normal(n), SR, 20, 1)*20)
    p = TAU*np.cumsum(f)/SR
    x = (np.sin(p)+.6*np.sin(2.01*p)+.4*np.sin(3.03*p)+.2*np.sin(4.9*p))*np.sin(math.pi*u)**.7*(.6+.4*np.sign(np.sin(p/19)))
    x = bp(x, SR, 700, 8000, 1)*.5
    return late(x, struck(r, 16000, SR, r.uniform(500, 4200, 9), np.ones(9), .06, .0004), n/SR+.05, .5), SR


@sound('swing', 3, level=-9, near=5, reach=110, bend=.04, rate=22050)
def swing(r, i):
    """A chain on a hook, to and fro."""
    x = np.zeros(int(5.2*SR))
    for k in range(4):
        for q, f in ((0, 1.), (.62, .83)):
            n = int(.30*SR)
            u = np.arange(n)/n
            p = TAU*np.cumsum(f*(760+90*i)*(1+.22*np.sin(math.pi*u)))/SR
            s = (np.sin(p)+.7*np.sin(2*p+.4)+.5*np.sin(3*p)+.25*np.sin(5*p))*np.sin(math.pi*u)*(.7+.3*np.sin(p/11))
            x = late(x, bp(s, SR, 600, 7000, 1), k*1.27+q+r.normal(.02, .01), r.uniform(.6, 1)*(1 if q == 0 else .7))
    return x, SR


@sound('ball', 5, level=-7, near=4, reach=140, bend=.06)
def ball(r, i):
    n = int(.5*SR)
    x = thud(r, n, r.uniform(120, 150), .045, .6)+struck(r, n, SR, (310, 520, 780), (.6, .5, .3), .03, .003)
    if i > 2:                                               # against a wall
        x = late(x, thud(r, n, 100, .03)+burst(r, n, 400, 2500, .01)*.5, .55, .7)
    return in_room(x, room(r, SR, .5, 1800, .02), 1, .2), SR


@sound('scaffold', 6, level=-1, near=6, reach=300, bend=.05, rate=22050)
def scaffold(r, i):
    """A tube is put down on a tube."""
    n = int(1.8*SR)
    k = np.arange(1, 12)
    f = r.uniform(26, 42)*(k+.5)**2
    x = struck(r, n, SR, f, (500/np.maximum(f, 200))**.2, damp(f, 2., .0016), .0003, .004)
    for q in range(i % 3):
        x = late(x, struck(r, n, SR, f*1.17, (500/np.maximum(f, 200))**.2, damp(f, 3., .002), .0004, .004), r.uniform(.08, .5), .6)
    return x, SR


@sound('hammer', 4, level=-3, near=6, reach=260, bend=.04, rate=22050)
def hammer(r, i):
    """Four to seven blows on a nail."""
    x = np.zeros(200)
    gap = r.uniform(.36, .52)
    f = r.uniform(700, 1000)
    for k in range(r.integers(4, 8)):
        n = 9000
        s = struck(r, n, SR, (f*.35, f, f*1.9*(1+.02*k), f*3.1), (1, .7, .6, .3), (.02, .02, .03, .02), .0005, .01)+burst(r, n, 1500, 7000, .003)*.5
        x = late(x, s, k*gap+r.normal(.02, .012), r.uniform(.7, 1))
    return in_room(x, room(r, SR, .6, 2200, .04), 1, .25), SR


@sound('bottles', 5, level=-6, near=3, reach=90, bend=.05)
def bottles(r, i):
    """The milkman puts two down; or a crate of empties goes on the step."""
    x = hit_glass(r, i)[0]
    for k in range(r.integers(1, 9 if i > 2 else 3)):
        x = late(x, hit_glass(r, i)[0], r.uniform(.05, .8), r.uniform(.3, 1))
    return late(x, hit_plastic(r, 0)[0], r.uniform(.02, .1), .35), SR


@sound('bottle_roll', 2, level=-7, near=3, reach=70, bend=.05)
def bottle_roll(r, i):
    """Friday's last word: it rolls into the gutter and stops against something."""
    n = int(2.6*SR)
    t = t_(n)
    rate = 9*np.exp(-t/1.6)+2
    ph = np.cumsum(rate)/SR
    f = 1850.
    tick = np.where(np.diff(np.floor(ph*3), prepend=0) > 0, r.uniform(.2, 1, n), 0.)
    ring = struck(np.random.default_rng(4), 6000, SR, f*np.array((.5, 1, 1.9, 2.8)), (.4, 1, .7, .4), .03, .0002)
    x = np.convolve(tick, ring)[:n]*np.exp(-t/2.)+bp(r.standard_normal(n), SR, 1200, 5000)*np.exp(-t/1.3)*.05*(1+np.sin(TAU*ph))
    return late(x, hit_glass(r, 0)[0], 2.45, 1.3), SR


@sound('air_brake', 4, level=0, near=4, reach=130, bend=.08)
def air_brake(r, i):
    """A bus lets its breath go at the stop."""
    n = int(r.uniform(.5, 1.1)*SR)
    t = t_(n)
    x = hp(r.standard_normal(n), SR, 1500, 1)*np.exp(-t/.22)*np.minimum(1, t/.012)
    if i % 2:
        x = late(x, hp(r.standard_normal(9000), SR, 2200, 1)*fall(9000, SR, .05), n/SR+.12, .7)
    return x, SR


@sound('flapboard', 3, level=-5, near=5, reach=80, bend=.03)
def flapboard(r, i):
    """The departures think again."""
    long = r.uniform(1.6, 2.8)
    n = int(long*SR)
    x = np.zeros(n)
    for row in range(r.integers(6, 12)):
        t, end = r.uniform(0, .5), r.uniform(.6, 1)*long
        g = r.uniform(.3, 1)
        while t < end:
            x = late(x, burst(r, 700, 900, 6500, .0025, .0002)+thud(r, 700, 210, .006)*.4, t, g*r.uniform(.5, 1))[:n]
            t += .052+r.normal(0, .002)
    return in_room(x, room(r, SR, 1.6, 2600, .02), 1, .3), SR


@sound('tannoy', 5, level=-4, near=10, reach=240, bend=.02, rate=22050)
def tannoy(r, i):
    """Two notes, and a voice the roof eats before it reaches anybody."""
    sr = 22050
    x = np.zeros(int(1.6*sr))
    for k, f in enumerate((659., 523.)):
        x = late(x, struck(r, int(1.4*sr), sr, (f, 2*f, 3.01*f, 5.4*f), (1, .3, .15, .05), (.6, .35, .2, .08), .001, 0.), k*.42, .8, sr)
    v = talk(r, sr, r.uniform(4.5, 7), 205 if i % 2 else 118, .87 if i % 2 else 1., .35, 4.6)
    v = np.tanh(bp(v/v.std(), sr, 420, 2900, 2)*.8)
    x = late(x, v, 1.4, .33, sr)
    return in_room(x, room(r, sr, 2.8, 1900, .03), .25, 1.), sr


# ------------------------------------------------------------------------------------------------- people, none of them near
def shouted(r, i, way, size, loud=.9):
    x = talk(r, SR, sum(q[1] for q in way)+.05, way[0][2], size, loud, sung=way)
    return x/np.abs(x).max()


@sound('trader', 9, level=6, near=6, reach=150, bend=.03, rate=22050)
def trader(r, i):
    """A market man's cry. All tune, no words: they lose those by nine in the morning."""
    f = r.uniform(170, 260)
    rise, top = r.uniform(1.15, 1.35), r.uniform(1.4, 1.75)
    v = r.choice(list('aeioAOE'), 6)
    plan = ([(v[0], .16, f), (v[1], .15, f*1.05), (v[2], .17, f*rise), (v[3], .55, f*top), (v[4], .30, f*1.1)],
            [(v[0], .5, f*rise), (v[1], .14, f*rise), (v[2], .14, f*1.05), (v[3], .7, f*top)],
            [(v[0], .13, f), (v[1], .13, f), (v[2], .13, f*1.1), (v[3], .13, f*1.1), (v[4], .2, f*rise), (v[5], .45, f*top)])[i % 3]
    x = shouted(r, i, plan, r.uniform(.92, 1.04) if i % 4 else .86)
    return away(in_room(np.r_[x, np.zeros(SR//2)], room(r, SR, .9, 2400, .03), .7, .45), SR, 35), SR


@sound('shout', 8, level=2, near=6, reach=190, bend=.05, rate=22050)
def shout(r, i):
    """Closing time, two streets away."""
    f = r.uniform(180, 280) if i % 3 else r.uniform(330, 420)
    v = r.choice(list('aeoiE'), 4)
    plan = ([(v[0], .38, f*1.5)], [(v[0], .2, f*1.2), (v[1], .5, f*1.55)], [(v[0], .14, f), (v[1], .14, f*1.1), (v[2], .3, f*1.4), (v[3], .22, f)], [(v[0], .9, f*1.35)])[i % 4]
    x = shouted(r, i, plan, .85 if i % 3 == 0 else 1.)
    return away(in_room(np.r_[x, np.zeros(SR)], room(r, SR, 1.3, 1800, .05), .5, .7), SR, 60), SR


@sound('laugh', 6, level=-1, near=5, reach=130, bend=.05, rate=22050)
def laugh(r, i):
    """Several at once, over a table or outside a door."""
    x = np.zeros(int(2.6*SR))
    for who in range(r.integers(2, 5)):
        lady = r.random() < .5
        f, size = (r.uniform(260, 340), .86) if lady else (r.uniform(140, 200), 1.)
        t = r.uniform(0, .5)
        plan = []
        v = r.choice(list('aAE@'))
        for k in range(r.integers(4, 9)):
            plan += [(v, .085, f*(1.25-.05*k)), (None, .075, f)]
        y = talk(r, SR, sum(q[1] for q in plan)+.05, f, size, .5, sung=plan)
        x = late(x, y/np.abs(y).max(), t, r.uniform(.4, 1)*.8)
    return away(in_room(x, room(r, SR, .8, 2200, .03), .6, .5), SR, 40), SR


@sound('child_call', 7, level=0, near=6, reach=170, bend=.06, rate=22050)
def child_call(r, i):
    f = r.uniform(380, 520)
    v = r.choice(list('aeiE'), 3)
    plan = ([(v[0], .45, f*1.35)], [(v[0], .16, f), (v[1], .38, f*1.3)], [(v[0], .7, f*1.5)], [(v[0], .13, f), (v[1], .13, f*1.1), (v[2], .28, f*1.2)])[i % 4]
    x = shouted(r, i, plan, .70, .7)
    return away(in_room(np.r_[x, np.zeros(SR//2)], room(r, SR, .9, 2600, .04), .6, .5), SR, 45), SR


@sound('roar', 3, level=9, near=40, reach=1500, bend=.03, rate=22050)
def roar(r, i):
    """Saturday, ten to four: eleven thousand people see the same thing."""
    sr = 22050
    n = int((7.5, 5., 6.5)[i]*sr)
    t = np.arange(n)/sr
    a = (ease(t/.5)*np.exp(-np.maximum(t-1.8, 0)/1.8), ease(t/1.3)*np.exp(-np.maximum(t-1.5, 0)/.9)*.7, ease(t/.3)*np.exp(-np.maximum(t-1., 0)/2.))[i]
    c = people(r, sr, 6., 46, 0, .95)
    c = np.tile(c/c.std(), 2)[:n]
    x = r.standard_normal(n)
    vow = (640, 1050, 2500) if i != 1 else (480, 850, 2400)                 # aah, or ooh
    f = lambda q: sum(np.exp(-.5*((q-p)/(p*.24))**2)*g for p, g in zip(vow, (1, .8, .3)))+.08*(q > 200)*(q < 3500)
    x = shape(x, sr, f)
    x = x/x.std()*.8+c*.6
    return away(in_room(x*(a+.05)*(1-ease((t-n/sr+1.5)/1.4)), room(r, sr, 2.2, 1500, .08), .5, .7), sr, 90), sr


# ------------------------------------------------------------------------------------------------- the calendar's own
@sound('firework', 6, level=8, near=30, reach=2600, bend=.06, rate=22050)
def firework(r, i):
    """Half of them: only the bang and what the houses say to it. The others whistle first or crackle after."""
    sr = 22050
    n = int(3.6*sr)
    x = late(burst(r, n, 60, 5000, .02, .0006, sr)*1.6, burst(r, n, 30, 260, .12, .002, sr)*2., .0, 1., sr)
    if i % 3 == 1:
        m = int(1.1*sr)
        w = np.sin(TAU*np.cumsum(2900-1300*np.arange(m)/m)/sr)*arc(m, .05, .1, sr)*.18+hp(r.standard_normal(m), sr, 2000)*arc(m, .05, .1, sr)*.05
        x = late(w, x, 1.5, 1., sr)
    if i % 3 == 2:
        for _ in range(130):
            x = late(x, burst(r, 500, 1200, 8000, .003, .0002, sr), .5+r.exponential(.5), r.random()**2*.35, sr)
    return away(in_room(x, room(r, sr, 2.8, 900, .12), 1, .6), sr, 120), sr


@sound('banger', 4, level=6, near=10, reach=900, bend=.08)
def banger(r, i):
    """A penny's worth, sold for the last time."""
    n = int(1.6*SR)
    return in_room(burst(r, n, 250, 9000, .006, .0002)*2+burst(r, n, 90, 700, .02, .0008), room(r, SR, 1.5, 2000, .06), 1, .5), SR


@sound('thunder', 4, level=9, near=60, reach=6000, bend=.05, rate=16000)
def thunder(r, i):
    sr = 16000
    n = int(11*sr)
    t = np.arange(n)/sr
    x = np.zeros(n)
    k = r.integers(5, 11)
    for q in range(k):                                      # each bend of the stroke arrives by itself
        a = r.exponential(1.4)*(q > 0)
        m = int(3.5*sr)
        s = np.cumsum(r.standard_normal(m))
        s = hp(s, sr, 24, 2)*np.exp(-np.arange(m)/sr/r.uniform(.25, .9))*np.minimum(1, np.arange(m)/sr/.02)
        x = late(x, s/np.abs(s).max(), a, r.uniform(.4, 1)*math.exp(-a/3.2), sr)[:n]
    if i < 2:
        x += burst(r, n, 200, 5000, .05, .001, sr)*.5+burst(r, n, 300, 3500, .3, .001, sr)*.12
    x = lp(x, sr, 420 if i > 1 else 1500, 1)
    return in_room(x, room(r, sr, 4.5, 420, .3), 1, .8)[:n]*(1-ease((t-8.5)/2.4)), sr


@sound('jet', 1, level=-2, near=200, reach=9000, bend=.05, rate=16000)
def jet(r, i):
    """Somebody's holiday, five miles up."""
    sr = 16000
    n = int(34*sr)
    u = np.arange(n)/n
    x = sweep(r.standard_normal(n), sr, 140+420*np.sin(math.pi*u)**2, .8, 0)
    slow = np.interp(np.arange(n), np.linspace(0, n, 60), r.uniform(.45, 1.1, 60))
    return x*np.sin(math.pi*u)**2*lp(slow, sr, 2, 1), sr


@sound('ices', 1, level=0, near=8, reach=420, bend=0, fine=True, rate=22050)
def ices(r, i):
    """The ice-cream van's own eight bars, played on what is left of its chime."""
    sr = 22050
    beat = .235
    tune = ((0, 1), (4, 1), (7, 1), (12, 2), (9, 1), (7, 2), (4, 1), (5, 1), (9, 1), (7, 3), (2, 1), (5, 1), (9, 1), (11, 2), (7, 1), (5, 2), (2, 1), (4, 1), (2, 1), (0, 4))
    x = np.zeros(sr)
    t = .05
    for k, d in tune:
        f = 784*2**(k/12)
        x = late(x, struck(np.random.default_rng(k), int(1.1*sr), sr, (f, 2*f, 2.98*f, 5.2*f), (1, .55, .35, .15), (.35, .2, .1, .04), .0003, .002), t, 1., sr)
        t += d*beat*r.normal(1, .012)
    return np.tanh(bp(x, sr, 500, 5000, 1)*1.2), sr


@sound('call_box', 1, level=-10, near=3, reach=40, bend=.0, fine=True, rate=16000)
def call_box(r, i):
    """A modem behind one door in ten: tones, then the quarrel, then hiss."""
    sr = 16000
    parts = []
    for d in '0147':
        n = int(.12*sr)
        t = np.arange(n)/sr
        a, b = {'0': (941, 1336), '1': (697, 1209), '4': (770, 1209), '7': (852, 1209)}[d]
        parts += [np.sin(TAU*a*t)+np.sin(TAU*b*t), np.zeros(int(.07*sr))]
    parts.append(np.zeros(int(.7*sr)))
    n = int(1.6*sr)
    t = np.arange(n)/sr
    parts.append(np.sin(TAU*2100*t+math.pi*np.floor(t/.45)))
    n = int(.9*sr)
    t = np.arange(n)/sr
    parts.append(np.sin(TAU*np.where((t*31) % 1 < .5, 1300, 2100)*t)+.5*np.sin(TAU*1800*t))
    parts.append(bp(r.standard_normal(int(2.6*sr)), sr, 500, 3400)*1.2)
    return bp(np.concatenate(parts), sr, 300, 3400), sr


__all__ = ['creak', 'engine', 'put']
