"""What only the Copper Kettle sounds like (places_cafe.py, src/city_rooms_cafe.cpp): the espresso machine, the bucket."""
import numpy as np

from sound_kit import bp, bubbles, dust, hp, lp, sound, struck
from sound_short import SR, burst, late, thud, t_


@sound('ck_plink', 4, level=-15, near=2, reach=22, bend=.03, fine=True)
def ck_plink(r, i):
    """A drop from thirteen foot into a zinc bucket, half full: the water, the bubble it takes down, and the wall that answers."""
    n = int(1.1*SR)
    t = t_(n)
    f = (1180, 1290, 1120, 1360)[i]
    sweep = np.sin(2*np.pi*np.cumsum(f*(1+.55*np.clip((t-.012)/.05, 0, 1)))/SR)*np.exp(-np.maximum(0, t-.012)/.030)*np.clip((t-.010)/.003, 0, 1)*.9
    tap = burst(r, n, 1800, 9000, .0022)*.55
    zinc = struck(r, n, SR, (612+9*i, 1494, 2310+22*i, 3320), (.34, .26, .16, .08), (.34, .22, .15, .09), .0004, .0)
    x = tap+sweep+late(np.zeros(n), zinc[:n], .008)[:n]*.75
    again = sweep*.22*np.exp(-t/.2)
    return late(x, again[:int(.3*SR)], .115+.02*i)[:n], SR


@sound('ck_gina', 1, level=-13, near=2, reach=26, bend=.0, fine=True)
def ck_gina(r, i):
    """The handle knocked home, the lever down with a sigh, four seconds of coffee, then the milk is told off by steam."""
    n = int(6.4*SR)
    t = t_(n)
    white = r.standard_normal(n)

    def span(a, b, up=.03, down=.08):
        return np.clip((t-a)/up, 0, 1)*np.clip((b-t)/down, 0, 1)
    x = np.zeros(n)
    for at, k in ((.02, .8), (.13, .5)):
        x = late(x, thud(r, int(.2*SR), 190, .016)*k+struck(r, int(.2*SR), SR, (860, 2140, 3900), (.4, .3, .15), (.05, .03, .02), .0004, .05)*k*.6, at)[:n]
    x += bp(white, SR, 500, 3400)*span(.32, 1.0, .10, .30)*.16                                  # the spring is wound, the water comes in
    x = late(x, thud(r, int(.2*SR), 120, .03)*.7, .98)[:n]
    pour = bp(r.standard_normal(n), SR, 900, 5200)*.050+bubbles(r, n, SR, 85, 700, 2400)[:n]*.10    # two thin streams into china
    x += pour*span(1.25, 4.7, .5, .6)*(1+.25*np.sin(2*np.pi*3.1*t))
    x += lp(r.standard_normal(n), SR, 260)*span(1.0, 4.8, .3, .5)*.09
    hiss = hp(r.standard_normal(n), SR, 2600)*.17+bp(r.standard_normal(n), SR, 5200, 9500)*.12   # steam
    growl = bp(dust(r, n, SR, 420, 1., 2.), SR, 180, 900)*.55
    x += (hiss*(1-.55*span(4.9, 5.7, .15, .1))+growl*span(4.85, 5.75, .15, .10)*.5)*span(4.6, 6.05, .04, .16)
    x = late(x, struck(r, int(.3*SR), SR, (1730, 3260, 5100), (.4, .3, .2), (.07, .05, .03), .0003, .04)*.5, 6.02)[:n]
    return x, SR
