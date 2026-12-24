"""Lara and the people of the pavement, past each other (src/city_crowd.h, citysound::jostle): sleeves, a shoulder, a bag, a step to catch
oneself. (That the talk round her stops for a moment is the director's: it turns the beds down.) All of it small: louder than her soles only where somebody is run into."""
import math

import numpy as np

from sound_kit import arc, bp, dust, fall, lp, sound, struck, sweep
from sound_short import SR, burst, grit, late, thud, t_


def sleeve(r, seconds, lo, hi, weave, crackle, strokes):
    """Cloth drawn over cloth: threads catch and let go, hundreds a second, faster in the middle of the stroke."""
    n = int(seconds*SR)
    x = np.zeros(n)
    for k in range(strokes):
        m = int(n*(.62 if strokes > 1 else 1.)*r.uniform(.8, 1.))
        t = np.arange(m)/m
        e = np.sin(math.pi*t**r.uniform(.6, 1.1))**1.5
        f = lo+(hi-lo)*(.35+.65*e)*(1+.25*lp(r.standard_normal(m), SR, 30)*8)
        y = sweep(r.standard_normal(m), SR, np.maximum(f, 200), .8, 1)*e
        y *= .6+.4*np.abs(lp(r.standard_normal(m), SR, weave))*7
        y += bp(dust(r, m, SR, crackle*e+1, 1, 3), SR, lo*1.3, min(hi*1.6, 14000))*1.1
        x = late(x, y, (0 if k == 0 else n/SR*.36*r.uniform(.8, 1.1)), 1 if k == 0 else r.uniform(.45, .8))[:n]
    return x


@sound('brush_wool', 8, level=-19, near=1, reach=14, bend=.09)
def brush_wool(r, i):
    """Coat past coat: soft, dull, over before one turns round."""
    n = int(.36*SR)
    return lp(sleeve(r, .36, 260, 1250, 60, 300, 1+i % 2), SR, 2300, 1)+thud(r, n, r.uniform(90, 120), .022)*.10, SR


@sound('brush_nylon', 8, level=-18, near=1, reach=16, bend=.09)
def brush_nylon(r, i):
    """An anorak: it whistles."""
    n = int(.30*SR)
    x = sleeve(r, .30, 1500, 6800, 140, 2600, 1+i % 2)
    t = t_(n)
    return x+bp(r.standard_normal(n), SR, 2600, 3900)*np.sin(math.pi*np.minimum(1, t/.2))**3*.35, SR


@sound('bump', 6, level=-10, near=1, reach=20, bend=.08)
def bump(r, i):
    """A shoulder that was in the way: padding, bone behind it, and the coat a moment after."""
    n = int(.42*SR)
    x = thud(r, n, r.uniform(82, 108), .034)*1.0+thud(r, n, r.uniform(150, 190), .018)*.45+burst(r, n, 160, 900, .012, .002)*.7
    x += struck(r, n, SR, (210, 340, 520), (.25, .16, .08), (.018, .012, .008), .002, .1)
    return late(x, sleeve(r, .30, 420, 2600, 70, 600, 1), .035, .30)[:n], SR


@sound('bag_knock', 6, level=-13, near=1, reach=20, bend=.07)
def bag_knock(r, i):
    """A shopping bag against a hip: the plastic first, then what is in it: two tins, or a box of something."""
    n = int(.75*SR)
    e = arc(n, .004, .45, SR)*fall(n, SR, .13)
    x = bp(dust(r, n, SR, 3000*e, 1, 3), SR, 1300, 9500, 1)*1.5+thud(r, n, r.uniform(95, 130), .03)*.5
    for k in range(r.integers(1, 4)):
        f = r.uniform(520, 1150) if i % 3 else r.uniform(240, 420)
        m = int(.22*SR)
        y = struck(r, m, SR, f*np.array((1., 1.62, 2.41, 3.77, 5.2)), (.8, .55, .4, .25, .12), (.030, .022, .015, .010, .006) if i % 3 else (.016, .011, .008, .005, .003), .0006, .06)
        x = late(x, y, .018+.075*k*r.uniform(.6, 1.4), r.uniform(.25, .55))[:n]
    e2 = arc(n, .20, .3, SR)                                # it swings back
    return x+bp(dust(r, n, SR, 420*e2, 1, 3), SR, 1300, 8000, 1)*.6, SR


@sound('catch_step', 6, level=-12, near=2, reach=24, bend=.07)
def catch_step(r, i):
    """One sole scrapes, the other comes down quickly and flat, and the first after it."""
    x = np.zeros(int(.66*SR))
    m = int(.17*SR)
    e = arc(m, .03, .05, SR)
    x = late(x, sweep(r.standard_normal(m), SR, 1300+700*np.sin(math.pi*np.arange(m)/m), 1.2, 1)*e+grit(r, m, 1800, 2200, 8500, .12)*.4, 0, .55)
    at = .15+.03*r.random()
    for k in range(2):
        m = int(.16*SR)
        y = burst(r, m, 260, 2600, .011, .001)*1.2+thud(r, m, r.uniform(78, 96), .026)*.7+grit(r, m, 2400, 2000, 8000, .02)*.5
        x = late(x, y, at, 1. if k == 0 else .62)
        at += r.uniform(.17, .24)
    return x, SR
