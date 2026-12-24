"""What only the police's front desk and casualty sound like (places_care.py, src/city_rooms_care.cpp). Doors, keys, stamps, curtains
and the two rooms as such are in sound_rooms_w2.py."""
import numpy as np

from sound_kit import bp, bubbles, dust, hp, lp, sound, struck
from sound_short import SR, burst, late, thud, t_


@sound('pd_bell', 3, level=-9, near=2, reach=40, bend=.004, fine=True)
def pd_bell(r, i):
    """A desk bell of 1936 under one finger: the button, the clapper, two seconds of brass."""
    n = int(2.2*SR)
    x = struck(r, n, SR, (1864, 1872, 3130, 4660, 6020, 7410), (.6, .42, .42, .26, .15, .08), (.62, .58, .36, .20, .12, .07), .00018, .0)
    x = late(thud(r, n, 240, .010)*.10, x, .012)[:n]
    return late(x, struck(r, int(.1*SR), SR, (900, 2300), (.2, .1), (.012, .006), .0008, .05)*.4, .10+.02*i)[:n], SR


@sound('pd_bell_hand', 1, level=-15, near=1, reach=18, bend=.02)
def pd_bell_hand(r, i):
    """The same with a hand on it: tk."""
    n = int(.30*SR)
    x = struck(r, n, SR, (2210, 3480, 5120, 7650), (.7, .5, .3, .15), (.040, .026, .016, .009), .0003, .02)
    return x+thud(r, n, 160, .012)*.10, SR


@sound('pd_scratch', 4, level=-17, near=1, reach=10, bend=.08)
def pd_scratch(r, i):
    """A nail down four centimetres of plaster, and what falls off."""
    n = int(.62*SR)
    t = t_(n)
    on = np.clip(t/.03, 0, 1)*np.clip((.30+.04*i-t)/.05, 0, 1)
    x = bp(r.standard_normal(n), SR, 1900+200*i, 6800)*on*(.6+.4*np.sin(2*np.pi*(31+5*i)*t))*.5
    x += bp(dust(r, n, SR, 900*on+1, 1., 2.), SR, 900, 5200)*1.4
    return x+bp(dust(r, n, SR, 90*np.clip((t-.28)/.04, 0, 1)*np.exp(-np.maximum(0, t-.30)/.09), 1., 2.), SR, 2200, 9000)*.8, SR


@sound('cs_ticket', 3, level=-13, near=1, reach=18, bend=.05)
def cs_ticket(r, i):
    """A paper tongue pulled out of a drum: zip, tear."""
    n = int(.70*SR)
    t = t_(n)
    x = np.zeros(n)
    for k in range(9):                                      # the teeth of the wheel
        x = late(x, struck(r, int(.05*SR), SR, (1500, 3400, 5200), (.3, .2, .12), (.006, .004, .003), .0003, .1), .04+.021*k*(1+.02*k))[:n]
    x += bp(r.standard_normal(n), SR, 2400, 8200)*np.clip((t-.03)/.02, 0, 1)*np.clip((.27-t)/.03, 0, 1)*.10
    tear = np.clip((t-.33)/.012, 0, 1)*np.exp(-np.maximum(0, t-.36)/.045)
    return x+bp(r.standard_normal(n), SR, 1500, 9500)*tear*(.55+.45*np.sign(np.sin(2*np.pi*120*t)))*.34, SR


@sound('cs_coin', 2, level=-11, near=1, reach=20, bend=.03)
def cs_coin(r, i):
    """Twenty pence down a slot, round a bend, onto its friends."""
    n = int(1.15*SR)
    x = np.zeros(n)
    for at, k, f in ((.02, .6, 5200), (.13, .35, 4300), (.21, .30, 4700), (.42, .8, 3900), (.50, .4, 4400), (.55, .25, 4900)):
        x = late(x, struck(r, int(.3*SR), SR, (f, f*1.52, f*2.1, 620), (.5, .34, .2, .25), (.05, .035, .02, .02), .0002, .03)*k, at)[:n]
    x = late(x, thud(r, int(.2*SR), 170, .025)*.5, .62)[:n]
    return late(x, struck(r, int(.2*SR), SR, (380, 940, 1720), (.4, .25, .12), (.03, .02, .012), .001, .06)*.6, .80)[:n], SR


@sound('cs_cup', 3, level=-13, near=1, reach=18, bend=.05)
def cs_cup(r, i):
    """A plastic cup drops ten centimetres and thinks about falling over."""
    n = int(.60*SR)
    x = np.zeros(n)
    at = .03
    for k in (1., .5, .32, .2, .12):
        x = late(x, struck(r, int(.12*SR), SR, (540, 1180, 2050, 3300), (.5, .4, .25, .12), (.020, .014, .009, .005), .0006, .06)*k, at)[:n]
        at += .085*k**.35
    return x, SR


@sound('cs_pour', 2, level=-17, near=1, reach=16, bend=.02)
def cs_pour(r, i):
    """A pump, a valve, three seconds of something hot into plastic; the note climbs as it fills."""
    n = int(3.5*SR)
    t = t_(n)
    on = np.clip((t-.12)/.10, 0, 1)*np.clip((3.0-t)/.06, 0, 1)
    f = 700+500*np.clip(t/3, 0, 1)
    x = bp(r.standard_normal(n), SR, 700, 4200)*.10*on+bubbles(r, n, SR, 120*on, 600, 2100)[:n]*.16
    x += np.sin(2*np.pi*np.cumsum(f*(1+.01*lp(r.standard_normal(n), SR, 9)*8))/SR)*on*.030
    x += lp(np.sign(np.sin(2*np.pi*50*t)), SR, 420)*.05*np.clip(t/.05, 0, 1)*np.clip((3.12-t)/.05, 0, 1)
    x = late(x, thud(r, int(.12*SR), 210, .014)*.5, .05)[:n]
    for k in range(4):                                      # and the last drops
        x = late(x, struck(r, int(.08*SR), SR, (980+90*k, 1900), (.3, .12), (.02, .01), .0006, .04)*.35/(k+1), 3.06+.10*k)[:n]
    return x, SR


@sound('cs_thump', 2, level=-4, near=2, reach=40, bend=.04)
def cs_thump(r, i):
    """The side of a fist on a hundred kilos of sheet metal, then the machine changing its mind."""
    n = int(1.3*SR)
    x = thud(r, n, 74, .06)*1.1+struck(r, n, SR, (118, 187, 263, 402, 640, 980), (.7, .6, .45, .3, .2, .1), (.20, .16, .12, .08, .05, .03), .002, .05)
    x += bp(dust(r, n, SR, 300*np.exp(-t_(n)/.12), 1., 2.), SR, 900, 5000)*.35                       # coins, cups, a panel
    return late(x, struck(r, int(.3*SR), SR, (520, 1240, 2210), (.4, .3, .1), (.04, .02, .01), .001, .05)*.45, .55+.05*i)[:n], SR


@sound('cs_pump', 1, level=-27, near=1, reach=9, bend=.0, rate=22050)
def cs_pump(r, i):
    """Three seconds of an air stone; the room asks for it again and again."""
    sr = 22050
    n = int(3.0*sr)
    t = np.arange(n)/sr
    x = bubbles(r, n, sr, 46, 420, 1500)[:n]*.5
    x += lp(np.sin(2*np.pi*50*t)+.4*np.sin(2*np.pi*150*t), sr, 260)*.05
    return x*np.clip(t/.25, 0, 1)*np.clip((3.0-t)/.25, 0, 1), sr


@sound('cs_film', 3, level=-14, near=1, reach=16, bend=.05)
def cs_film(r, i):
    """A sheet of film wobbles once and goes up into its clips."""
    n = int(.62*SR)
    t = t_(n)
    w = np.sin(2*np.pi*(26+3*i)*t+.6)
    x = lp(r.standard_normal(n), SR, 1300)*np.clip(w, 0, 1)**3*np.exp(-t/.16)*.7+np.sin(2*np.pi*np.cumsum(190+60*w)/SR)*np.exp(-t/.13)*.18
    x = late(x, bp(r.standard_normal(int(.12*SR)), SR, 2600, 8800)*np.linspace(1, .2, int(.12*SR))*.13, .26)[:n]
    return late(x, struck(r, int(.1*SR), SR, (1800, 3900), (.4, .2), (.008, .005), .0003, .05), .39)[:n], SR


@sound('cs_tap', 3, level=-15, near=1, reach=14, bend=.05)
def cs_tap(r, i):
    """A finger nail on five millimetres of glass with eighty litres behind it."""
    n = int(.42*SR)
    x = np.zeros(n)
    for at, k in ((.01, 1.), (.15+.01*i, .7)):
        x = late(x, struck(r, int(.2*SR), SR, (410, 1130, 2240, 3700), (.6, .45, .22, .1), (.030, .020, .010, .006), .0005, .03)*k, at)[:n]
    return x, SR


@sound('cs_snore', 2, level=-15, near=1, reach=16, bend=.03, rate=22050)
def cs_snore(r, i):
    """In, with gravel; out, with a small whistle at the end."""
    sr = 22050
    n = int(4.4*sr)
    t = np.arange(n)/sr
    into = np.clip(t/.5, 0, 1)*np.clip((1.75-t)/.25, 0, 1)
    out = np.clip((t-2.15)/.3, 0, 1)*np.clip((3.9-t)/.9, 0, 1)
    f = 34+5*np.sin(2*np.pi*.7*t)+2*i
    rattle = np.clip(np.sin(2*np.pi*np.cumsum(f)/sr), 0, 1)**4
    x = bp(r.standard_normal(n), sr, 180, 900)*rattle*into*1.3+bp(r.standard_normal(n), sr, 400, 2200)*into*.16
    x += bp(r.standard_normal(n), sr, 250, 1500)*out*.16
    w = np.clip((t-2.9)/.25, 0, 1)*np.clip((3.8-t)/.35, 0, 1)
    x += np.sin(2*np.pi*np.cumsum(1180-160*(t-2.9)+18*np.sin(2*np.pi*5.2*t))/sr)*w*.055
    return hp(x, sr, 60), sr
