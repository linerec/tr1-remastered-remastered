"""What the library, the seamen's church and Mrs Pellow's kitchen sound like (places_d.py, src/city_rooms_d.cpp)."""
import numpy as np

from sound_kit import TAU, bp, bubbles, dust, ease, hp, in_room, lp, room, sound, struck
from sound_rooms import ring
from sound_short import SR, burst, late, thud, t_


@sound('d_tick', 2, level=-24, near=2, reach=20, bend=.0)
def d_tick(r, i):
    """A big clock: tick, and the other one."""
    n = int(.16*SR)
    f = (1450, 2300, 3900) if i == 0 else (1180, 1900, 3300)
    return struck(r, n, SR, f, (.7, .6, .3), (.010, .007, .005), .0003, .02)+thud(r, n, 210 if i == 0 else 180, .010)*.5, SR


@sound('d_drawer', 3, level=-16, near=1, reach=14, bend=.04)
def d_drawer(r, i):
    """A long oak drawer on ninety years of wax."""
    n = int(.62*SR)
    t = t_(n)
    x = bp(r.standard_normal(n), SR, 180, 1500)*np.sin(np.pi*np.clip(t/.5, 0, 1))**.7*.45+bp(dust(r, n, SR, 260, 1., 2.), SR, 300, 2200)*.8
    return late(x, thud(r, int(.2*SR), 130, .022)*.8+burst(r, int(.2*SR), 400, 2400, .006)*.5, .50), SR


@sound('d_card', 5, level=-20, near=1, reach=9, bend=.06)
def d_card(r, i):
    """One stiff card past the next."""
    n = int(.13*SR)
    t = t_(n)
    x = bp(r.standard_normal(n), SR, 1600, 7500)*np.exp(-((t-.03)/.022)**2)*.5
    return late(x, burst(r, n, 1100, 6400, .003)*.9, .045+.01*r.random()), SR


@sound('d_match', 3, level=-17, near=1, reach=12, bend=.05)
def d_match(r, i):
    """Struck, flaring, settling."""
    n = int(1.25*SR)
    t = t_(n)
    scrape = bp(r.standard_normal(n), SR, 2200, 9000)*np.where(t < .12, np.sin(np.pi*np.clip(t/.12, 0, 1)), 0)*.8
    flare = hp(r.standard_normal(n), SR, 900)*np.clip((t-.11)/.03, 0, 1)*np.exp(-np.maximum(0, t-.13)/.20)*.55
    after = bp(r.standard_normal(n), SR, 300, 2600)*np.clip((t-.2)/.2, 0, 1)*np.exp(-np.maximum(0, t-.3)/.35)*.10
    return scrape+flare+after+bp(dust(r, n, SR, 60, 1., 2.5), SR, 900, 6000)*np.clip((t-.2)/.1, 0, 1)*.3, SR


@sound('d_gas', 2, level=-16, near=1, reach=14, bend=.03)
def d_gas(r, i):
    """The tap, the hiss, a click, and the ring goes round with a whump."""
    n = int(1.3*SR)
    t = t_(n)
    x = hp(r.standard_normal(n), SR, 1800)*.16*np.where(t < .46, np.clip(t/.05, 0, 1), np.exp(-np.maximum(0, t-.46)/.05))
    x = late(x, struck(r, int(.1*SR), SR, (2100, 3600), (.6, .4), (.006, .004), .0003, .05), .30)
    x = late(x, struck(r, int(.1*SR), SR, (2100, 3600), (.6, .4), (.006, .004), .0003, .05), .44)
    whump = bp(r.standard_normal(int(.5*SR)), SR, 70, 420)*np.exp(-t_(int(.5*SR))/.09)*1.6
    x = late(x, whump, .47)[:n]
    return x+bp(r.standard_normal(n), SR, 250, 1800)*.05*np.clip((t-.5)/.1, 0, 1)*np.clip((1.3-t)/.4, 0, 1), SR


@sound('d_boil', 1, level=-13, near=2, reach=30, bend=.0, fine=True)
def d_boil(r, i):
    """Eight seconds from the first mutter to the whistle, and off the ring again."""
    sec = 9.2
    n = int(sec*SR)
    t = t_(n)
    k = np.clip(t/6.2, 0, 1)
    simmer = bp(r.standard_normal(n), SR, 160, 900)*.30*k**1.4+bubbles(r, n, SR, 160, 260, 900, .05, .6)[:n]*k**2*.8
    steam = hp(r.standard_normal(n), SR, 2400)*.15*np.clip((t-4.2)/2., 0, 1)
    up = ease(np.clip((t-5.2)/1.5, 0, 1))
    f = 1650+560*up+14*np.sin(TAU*7.1*t)*up+8*np.sin(TAU*11.3*t+1)
    breath = 1+.12*np.sin(TAU*13*t)+.08*lp(r.standard_normal(n), SR, 30)*20
    whistle = (np.sin(TAU*np.cumsum(f)/SR)+.20*np.sin(TAU*np.cumsum(2*f)/SR)+.06*np.sin(TAU*np.cumsum(3*f)/SR))*up**1.5*.42*np.clip(breath, .4, 1.6)
    off = np.where(t > 8.35, np.exp(-np.maximum(0, t-8.35)/.16), 1.)
    x = (simmer*np.where(t > 8.35, np.exp(-np.maximum(0, t-8.35)/.35), 1.)+steam*off+whistle*off)
    x = late(x, struck(r, int(.3*SR), SR, (620, 1450, 2900), (.6, .5, .3), (.05, .03, .02), .0004, .05)*.5, 8.45)[:n]
    return x*np.clip((sec-t)/.2, 0, 1), SR


@sound('d_pour', 2, level=-19, near=1, reach=12, bend=.04)
def d_pour(r, i):
    """Tea into a good cup: the note rises as it fills; the spout knocks once."""
    n = int(1.9*SR)
    t = t_(n)
    k = np.clip(t/1.6, 0, 1)
    x = np.zeros(n)
    for q in range(3):                                      # the air in the cup, shorter and shorter
        w = int(n/3)
        seg = slice(q*w, min(n, (q+1)*w+int(.1*SR)))
        x[seg] += bubbles(r, seg.stop-seg.start, SR, 300, 520+260*q, 1500+500*q, .04, .5)[:seg.stop-seg.start]
    x = x*np.sin(np.pi*k)**.5+bp(r.standard_normal(n), SR, 700, 4200)*.06*np.sin(np.pi*k)**.5
    f = r.uniform(1500, 1800)
    return late(x, ring(r, int(.35*SR), (f, f*1.6, f*2.7), .05, (1., .7, .4))*.35, 1.62)[:n], SR


def _chirp(r, f0, f1, sec, trill=0., rate=38.):
    n = int(sec*SR)
    t = t_(n)
    f = f0+(f1-f0)*ease(np.clip(t/sec, 0, 1))+trill*np.sign(np.sin(TAU*rate*t))
    p = TAU*np.cumsum(f)/SR
    return (np.sin(p)+.22*np.sin(2*p+.4)+.08*np.sin(3*p))*np.sin(np.pi*np.clip(t/sec, 0, 1))**.6


@sound('d_budgie', 5, level=-18, near=1, reach=16, bend=.05)
def d_budgie(r, i):
    """The Admiral: warbles, scolds, and once in a while a word through the nose."""
    x, at = np.zeros(int(.05*SR)), .02
    for k in range(int(r.integers(5, 12))):
        kind = r.random()
        if kind < .45:
            y = _chirp(r, r.uniform(2600, 4200), r.uniform(2600, 5200), r.uniform(.04, .10))
        elif kind < .8:
            y = _chirp(r, r.uniform(3000, 3800), r.uniform(2800, 4200), r.uniform(.12, .24), r.uniform(200, 520), r.uniform(26, 44))
        else:                                               # the scold
            m = int(r.uniform(.07, .13)*SR)
            y = bp(np.sign(np.sin(TAU*np.cumsum(np.full(m, r.uniform(420, 560)))/SR))*(1+.3*r.standard_normal(m)), SR, 1800, 6500)*np.sin(np.pi*np.linspace(0, 1, m))**.5*1.1
        x = late(x, y*r.uniform(.45, 1.), at)
        at += len(y)/SR+r.uniform(.01, .09)
    return in_room(x, room(r, SR, .25), 1., .12), SR


# A hymn that is in no book: thirty-two crotchets for a small harmonium. (soprano, alto, tenor, bass), half tones from A 220, and how long.
_HYMN = [((7, 4, 0, -12), 2), ((9, 5, 0, -7), 1), ((7, 4, 0, -12), 1), ((12, 4, -5, -8), 2), ((11, 7, 2, -5), 2),
         ((9, 5, 0, -7), 1), ((11, 7, 2, -5), 1), ((12, 4, -5, -8), 1), ((9, 5, 0, -3), 1), ((7, 2, -1, -5), 4),
         ((4, 0, -5, -12), 1), ((5, 0, -3, -7), 1), ((7, 4, 0, -8), 2), ((9, 5, 0, -3), 1), ((7, 4, -3, -3), 1), ((5, 0, -3, -10), 2),
         ((4, 0, -5, -12), 1), ((2, -3, -7, -10), 1), ((4, -1, -5, -5), 1), ((2, -1, -5, -17), 1), ((0, -5, -8, -12), 4)]


@sound('d_hymn', 1, level=-19, near=2, reach=26, bend=0., rate=16000, loop=True)
def d_hymn(r, i):
    """Two sets of reeds a hair apart, a leather wind that is fetched twice a second by two feet, and a room of boards."""
    sr, beat = 16000, .74
    total = sum(q for _, q in _HYMN)*beat+1.6
    n = int(total*sr)
    x = np.zeros(n)
    at = 0.
    for chord, long in _HYMN:
        sec = long*beat
        m = int((sec+.10)*sr)
        t = np.arange(m)/sr
        env = np.clip(t/.07, 0, 1)**1.3*np.clip((sec+.10-t)/.10, 0, 1)
        for v, tone in enumerate(chord):
            f = 220*2**(tone/12)*2**(3/12)
            for d, g in ((1., 1.), (1.0042, .55)):
                w = np.zeros(m)
                for h in range(1, 13):
                    if f*h*d < 6500:
                        w += np.sin(TAU*f*h*d*t+r.random()*6)*(1. if h % 2 else .62)/h**1.05*np.exp(-(h-3)**2/60)
                x[int(at*sr):int(at*sr)+m] += w[:n-int(at*sr)]*env[:n-int(at*sr)]*g*(.95, .62, .60, .80)[v]
        at += sec
    t = np.arange(n)/sr
    wind = 1+.035*np.sin(TAU*1.9*t)+.02*np.sin(TAU*.95*t+1)
    pump = bp(r.standard_normal(n), sr, 120, 900)*(.5+.5*np.sin(TAU*1.9*t))**3*np.abs(x).max()*.020
    x = lp(x, sr, 3400)*wind+pump
    return in_room(x, room(r, sr, 1.1, 2600.), 1., .34, loop=True), sr
