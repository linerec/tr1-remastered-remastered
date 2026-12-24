"""What only the Courier and the studio of 97.1 sound like (places_press.py, places_press_radio.py, src/city_rooms_press.cpp): keys, a
ticker, the pneumatic post, a dish that is rocked, eleven records in a toast rack, a kettle that switches itself off. All computed."""
import numpy as np

from sound_kit import TAU, bp, bubbles, dust, ease, hp, lp, sound, struck
from sound_short import SR, burst, late, thud, t_


@sound('np_ring', 2, level=-9, near=2, reach=34, bend=.0, fine=True)
def np_ring(r, i):
    """A desk telephone of 1986: two gongs and a clapper, twice, as the exchange sends it."""
    n = int(2.3*SR)
    x = np.zeros(n)
    f0 = (1240, 1120)[i]
    gongs = [struck(r, int(.55*SR), SR, (f, f*2.02, f*2.74, f*3.9), (.5, .22, .16, .08), (.30, .16, .10, .05), .0002, .0) for f in (f0, f0*1.19)]
    for burst_ in (0., .60):
        for k in range(16):                                   # twenty-five strokes a second between them, for four tenths
            x = late(x, gongs[k % 2], burst_+k*.025+r.uniform(0, .002), .34)[:n]
    return x+burst(r, n, 700, 2600, .02)*.05, SR


@sound('np_lift', 3, level=-17, near=1, reach=12, bend=.05)
def np_lift(r, i):
    """The receiver off its hook: plastic, a spring, the curl of the cord."""
    n = int(.5*SR)
    x = struck(r, n, SR, (430, 1180, 2350, 3900), (.5, .4, .25, .15), (.030, .02, .012, .008), .0008, .05)
    x = late(x, struck(r, int(.2*SR), SR, (2900, 4600), (.3, .2), (.012, .008), .0003, .05), .05+.02*r.random())[:n]
    return x+bp(dust(r, n, SR, 300, .3, 2.), SR, 1500, 6000)*np.clip((t_(n)-.08)/.05, 0, 1)*np.clip((.42-t_(n))/.2, 0, 1), SR


@sound('np_key', 6, level=-13, near=1, reach=16, bend=.05)
def np_key(r, i):
    """A type bar of 1931 going up, hitting paper on rubber, and falling back into its basket."""
    n = int(.26*SR)
    x = burst(r, n, 900, 5200, .0035)*1.0+thud(r, n, 210+20*r.random(), .012)*.8
    x += struck(r, n, SR, (1620, 2870, 4300, 6100), (.32, .26, .2, .12), (.018, .012, .009, .006), .0002, .06)*.7
    return late(x, struck(r, int(.12*SR), SR, (1100, 2300, 3700), (.3, .2, .12), (.014, .01, .006), .0005, .08)*.4, .075+.02*r.random())[:n], SR


@sound('np_bell', 1, level=-15, near=1, reach=18, bend=.0, fine=True)
def np_bell(r, i):
    """Six letters from the end of the line."""
    n = int(1.3*SR)
    return struck(r, n, SR, (2630, 5490, 7120), (.6, .22, .1), (.45, .22, .12), .0002, .0), SR


@sound('np_ticker', 3, level=-17, near=2, reach=18, bend=.02)
def np_ticker(r, i):
    """The teleprinter behind its glass: ten characters a second, a carriage that comes home."""
    n = int(2.6*SR)
    t = t_(n)
    x = np.zeros(n)
    at = .05
    while at < 2.0:
        if r.random() < .88:
            k = thud(r, int(.06*SR), 170, .010)*.55+burst(r, int(.06*SR), 700, 3400, .004)*r.uniform(.6, 1.)
            x = late(x, k, at)[:n]
        at += .0985
    x = late(x, bp(dust(r, int(.3*SR), SR, 900, .8, 2.), SR, 500, 3000)*np.linspace(.3, 1, int(.3*SR)), 2.05)[:n]
    x = late(x, thud(r, int(.12*SR), 130, .03)+burst(r, int(.12*SR), 500, 2600, .008)*.7, 2.36)[:n]
    motor = (np.sin(TAU*100*t)+.4*np.sin(TAU*200*t+.6)+.2*np.sin(TAU*347*t))*.05
    return lp(x, SR, 3600)+motor*ease(np.clip(t/.1, 0, 1))*ease(np.clip((2.6-t)/.2, 0, 1)), SR


@sound('np_flap', 2, level=-14, near=1, reach=16, bend=.03)
def np_flap(r, i):
    """The tin goes in, the brass flap falls to."""
    n = int(.55*SR)
    x = bp(r.standard_normal(n), SR, 700, 3200)*.14*np.clip(t_(n)/.05, 0, 1)*np.clip((.20-t_(n))/.05, 0, 1)
    return late(x, struck(r, int(.35*SR), SR, (780, 1690, 2540, 4120), (.5, .4, .3, .2), (.09, .06, .04, .025), .0005, .03)+thud(r, int(.35*SR), 240, .02)*.5, .20)[:n], SR


@sound('np_whoosh', 1, level=-10, near=2, reach=34, bend=.0)
def np_whoosh(r, i):
    """Air, a tin in a tube: up, round the first bend, along the ceiling, round the second, gone; and a thump in the cellar."""
    sec = 3.4
    n = int(sec*SR)
    t = t_(n)
    env = ease(np.clip(t/.12, 0, 1))*np.exp(-np.maximum(0, t-.35)/.85)
    f = 420+520*np.exp(-t/.5)
    x = bp(r.standard_normal(n), SR, 250, 2600)*.30*env
    x += np.sin(TAU*np.cumsum(f*(1+.01*lp(r.standard_normal(n), SR, 20)*20))/SR)*.10*env
    for at, k in ((.10, 1.), (.42, .8), (1.25, .45)):         # it knocks at every bend
        x = late(x, struck(r, int(.2*SR), SR, (520, 1240, 2280), (.4, .3, .2), (.05, .03, .02), .0008, .05)*k, at)[:n]
    rattle = bp(dust(r, n, SR, 160*np.exp(-t/.7)+4, 1., 1.6), SR, 700, 3600)*.8*env
    return late(x+rattle, lp(thud(r, int(.3*SR), 95, .05), SR, 500)*.35, 2.75)[:n], SR


@sound('np_slosh', 3, level=-20, near=1, reach=9, bend=.05)
def np_slosh(r, i):
    """An inch of developer in an enamel dish that somebody rocks."""
    n = int(1.7*SR)
    t = t_(n)
    env = np.abs(np.sin(np.pi*np.clip(t/1.7, 0, 1)*2))**1.4
    return bubbles(r, n, SR, 70*env+3, 300, 1500, .07, .6)[:n]*env+bp(r.standard_normal(n), SR, 400, 2400)*.05*env, SR


# ---------------------------------------------------------------------------------------------------- the studio
@sound('ra_sleeve', 4, level=-19, near=1, reach=8, bend=.06)
def ra_sleeve(r, i):
    """One card sleeve goes by its neighbour, and leans on the ones before."""
    n = int(.42*SR)
    t = t_(n)
    x = bp(r.standard_normal(n), SR, 1300, 6500)*.20*np.clip(t/.03, 0, 1)*np.clip((.17-t)/.05, 0, 1)
    return late(x, thud(r, int(.2*SR), 190+30*r.random(), .012)*.7+burst(r, int(.2*SR), 500, 2600, .006)*.6, .17)[:n], SR


@sound('ra_switch', 2, level=-16, near=1, reach=14, bend=.03)
def ra_switch(r, i):
    n = int(.2*SR)
    return struck(r, n, SR, (980, 2160, 3420), (.5, .4, .25), (.016, .01, .007), .0004, .05)+thud(r, n, 260, .008)*.5, SR


@sound('ra_click', 2, level=-9, near=2, reach=26, bend=.0)
def ra_click(r, i):
    """The thermostat lets go. In a room full of microphones it is a gunshot."""
    n = int(.5*SR)
    x = struck(r, n, SR, (1240, 2680, 4210, 6300), (.6, .5, .4, .2), (.022, .014, .010, .006), .0002, .03)+thud(r, n, 330, .010)*.8
    t = t_(n)
    return x+bubbles(r, n, SR, 90*np.exp(-t/.2), 250, 900, .05, .4)[:n]*.5, SR


@sound('ra_boil', 1, level=-17, near=2, reach=18, bend=.0)
def ra_boil(r, i):
    """Nine seconds of a plastic jug: a tick of the element, a mutter, a roar."""
    sec = 9.4
    n = int(sec*SR)
    t = t_(n)
    k = np.clip(t/8.2, 0, 1)
    x = bp(r.standard_normal(n), SR, 180, 1100)*.26*k**1.7+bubbles(r, n, SR, 24+300*k**2, 240, 1100, .05, .6)[:n]*(.15+.85*k**2)
    x += hp(r.standard_normal(n), SR, 2600)*.05*np.clip((t-6.5)/1.5, 0, 1)
    x += bp(dust(r, n, SR, 6*(1-k)+.5, 1., 2.), SR, 1200, 5000)*.35
    off = np.where(t > 9., np.exp(-np.maximum(0, t-9.)/.18), 1.)
    return x*off*ease(np.clip(t/.4, 0, 1))*np.clip((sec-t)/.05, 0, 1), SR
