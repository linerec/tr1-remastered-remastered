"""The lift of Kestrel House, a brass telescope, a piano that is being mended and what a train does to it."""
import numpy as np

from sound_kit import TAU, bp, hp, in_room, lp, room, sound, struck
from sound_rooms import ring
from sound_short import SR, burst, late, t_, thud


@sound('lift_doors', 2, level=-13, near=2, reach=20, bend=.03)
def lift_doors(r, i):
    """A motor, two leaves on a dirty sill, rubber."""
    n = int(1.35*SR)
    t = t_(n)
    e = np.clip(t/.12, 0, 1)*np.clip((1.05-t)/.12, 0, 1)
    f = 96+22*np.sin(np.pi*np.clip(t/1.05, 0, 1))
    hum = np.sin(TAU*np.cumsum(f)/SR)+.5*np.sin(TAU*2.02*np.cumsum(f)/SR)+.24*np.sin(TAU*5.03*np.cumsum(f)/SR)
    scrape = bp(r.standard_normal(n), SR, 700, 3400)*(.4+.6*np.clip(np.sin(TAU*6.3*t+r.random()*6), 0, 1))
    x = (hum*.34+scrape*.5)*e
    x = late(x, thud(r, n//3, 84, .05)*.9, 1.02)[:n]
    return in_room(late(x, burst(r, n//4, 300, 2200, .012)*.5, 1.04)[:n], room(r, SR, .5), 1., .25), SR


@sound('lift_bell', 1, level=-17, near=2, reach=16, bend=0.)
def lift_bell(r, i):
    n = int(1.3*SR)
    return ring(r, n, (1046, 2110, 3260), .42, (1., .4, .16)), SR


def running(r, n, up, down):
    t = t_(n)
    e = np.clip(t/up, 0, 1) if up else np.ones(n)
    e = e*(np.clip((t[-1]-t)/down, 0, 1) if down else 1.)
    f = 41*(.35+.65*e)
    ph = TAU*np.cumsum(f)/SR
    x = np.sin(ph)*.7+np.sin(2*ph)*.5+.3*np.sin(3.01*ph)+.15*np.sin(7.02*ph)
    wind = lp(r.standard_normal(n), SR, 420)*2.2*e
    x = x*(.3+.7*e)+wind
    for q in np.arange(.5, n/SR-.4, .92):                    # the joints of the rails
        x = late(x, thud(r, int(.12*SR), 118, .018)*.55, q)[:n]
    rattle = bp(r.standard_normal(n), SR, 1800, 4200)*np.clip(np.sin(TAU*11.7*t), .6, 1)*.20*e
    return in_room(x+rattle, room(r, SR, .35), 1., .22)


@sound('lift_run', 1, level=-12, near=2, reach=14, bend=0.)
def lift_run(r, i):
    """Off with a jerk, and up."""
    n = int(5.0*SR)
    x = running(r, n, 1.0, .06)
    return late(x, thud(r, n//8, 52, .09)*1.4, .02)[:n], SR


@sound('lift_run2', 1, level=-12, near=2, reach=14, bend=0.)
def lift_run2(r, i):
    """The rest of the way, and a stop that is nearly level."""
    n = int(5.3*SR)
    x = running(r, n, .06, 1.1)
    return late(x, thud(r, n//8, 47, .10)*1.6, 4.75)[:n], SR


@sound('scope_brass', 1, level=-18, near=1, reach=8, bend=0.)
def scope_brass(r, i):
    n = int(.8*SR)
    x = struck(r, n, SR, (930, 1720, 2890, 4100), (.6, .5, .3, .2), (.05, .04, .03, .02), .0004, .1)
    s = bp(r.standard_normal(n), SR, 1200, 4200)*np.exp(-((t_(n)-.30)/.10)**2)*.35
    return late(x+s, burst(r, n//3, 1500, 5200, .004)*.7, .52)[:n], SR


@sound('scope_turn', 3, level=-26, near=1, reach=6, bend=.06)
def scope_turn(r, i):
    n = int(.5*SR)
    t = t_(n)
    s = np.sign(np.sin(TAU*(150+40*r.random())*t+3*np.sin(TAU*2.1*t)))
    return bp(s, SR, 500, 2600)*np.sin(np.pi*t/t[-1])**2*(.4+.3*r.random()), SR


KEYS = (0, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24)
LOW = 22050


def note(r, half):
    """An upright of 1911, two of its three strings in tune: C below the middle is 0."""
    f0 = 130.81*2**(half/12)
    n = int((2.7-.035*half)*LOW)
    t = t_(n, LOW)
    x = np.zeros(n)
    b = .00042*(1+half/14)
    for cents, a in ((0., 1.), (1.6+r.random()*2.2, .8), (-5.-r.random()*4, .34)):       # the third one is why it is here
        f = f0*2**(cents/1200)
        for k in range(1, 15):
            fk = f*k*np.sqrt(1+b*k*k)
            if fk > 9500:
                break
            strike = abs(np.sin(np.pi*k/8.2))+.05
            amp = a*strike/k**(1.05+.012*half)
            slow = 1.5/(1+.32*k)*(1-.012*half)
            x += amp*np.sin(TAU*fk*t+r.random()*.6)*(.72*np.exp(-t/(slow*.30))+.28*np.exp(-t/(slow*1.6)))
    x *= np.minimum(1, t/.0014)
    knock = lp(r.standard_normal(n), LOW, 900)*np.exp(-t/.013)*.9+np.sin(TAU*96*t)*np.exp(-t/.05)*.35
    x = x+knock*.55
    x *= np.minimum(1, (t[-1]-t)/.35)
    return in_room(x, room(r, LOW, .9), 1., .16)[:n]


for _h in KEYS:
    @sound(f'piano_{_h:02d}', 1, level=-13, near=2, reach=26, bend=0., rate=22050, fine=True)
    def _(r, i, h=_h):
        return note(r, h), LOW


@sound('strings_hum', 2, level=-19, near=3, reach=18, bend=0., rate=16000)
def strings_hum(r, i):
    """Nine pianos with their dampers off while a train goes over."""
    n = int(8.5*LOW)
    t = t_(n, LOW)
    e = np.sin(np.pi*np.clip(t/t[-1], 0, 1)**.62)**1.6
    x = np.zeros(n)
    for f0 in (55., 65.4, 82.4, 98., 110., 130.8, 164.8, 196., 220., 261.6, 329.6, 392.):
        for cents in (0., 7*r.random(), -9*r.random()):
            for k in (1, 2, 3, 5):
                f = f0*k*2**(cents/1200)
                if f < 2400:
                    x += np.sin(TAU*f*t+r.random()*6.3)*(.5+.5*np.sin(TAU*(.21+.5*r.random())*t+r.random()*6))/(k**1.2*(1+f/500))
    shake = 1+.35*np.sin(TAU*7.3*t)*np.sin(TAU*.4*t)
    return in_room(hp(x*e*shake, LOW, 70), room(r, LOW, 1.6), 1., .4)[:n], LOW


@sound('arch_train', 2, level=-9, near=4, reach=30, bend=0., rate=11025)
def arch_train(r, i):
    """From below: the brick has it before the ear."""
    n = int(8.8*LOW)
    t = t_(n, LOW)
    e = np.sin(np.pi*np.clip(t/t[-1], 0, 1))**1.3
    x = lp(r.standard_normal(n), LOW, 95)*7*e+lp(r.standard_normal(n), LOW, 260)*1.2*e
    at = .9
    while at < 7.6:                                         # bogies over a joint
        for q in (0., .14):
            x = late(x, thud(r, int(.4*LOW), 44+5*r.random(), .08, sr=LOW)*(1.6*np.interp(at, (0, 4.4, 8.8), (.1, 1, .1))), at+q)[:n]
        at += .62
    return in_room(x, room(r, LOW, 1.0), 1., .3)[:n], LOW
