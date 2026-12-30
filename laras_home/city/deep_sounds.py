"""Bake only deep.snd. Run deep_sounds.py OUTPUT/deep.snd, independently of city.snd."""
from pathlib import Path
import os
import sys
import tempfile

os.environ.setdefault('NUMBA_CACHE_DIR', os.path.join(tempfile.gettempdir(), 'deep_numba'))

import numpy as np
import sound_kit as k

HERE = Path(__file__).resolve().parent
BEDS = set('duct wind drip flex wash paper lung rotor hiss embers motor pulse bubbles links paws well swell wood crowd joint rumble'.split())


def unit(x):
    return x/(x.std()+1.e-12)


def body(r, sr, hz, tau, hard=.0004, bar=False):
    # A bar under tension, or the two bending axes of a rectangular plate.
    j = np.arange(1, 26)
    modes = j*np.sqrt(1+.00054*j*j) if bar else np.sort(
        (np.arange(1, 8)[:, None]**2+1.62*np.arange(1, 8)**2).ravel())[:25]/2.62
    f = modes*hz
    y = k.struck(r, int(sr*min(2.5, 7*tau)), sr, f, modes**-.56,
                 k.damp(f, .81/tau, .19/(hz*tau)), hard)
    return y/(1.e-8+abs(y).max())


def answer(r, sr, distance, rt):
    # A short bay with iron uprights and a hard back, then diffuse returns.
    ir = k.room(r, sr, rt, 3100, distance/343, .42)
    for path, gain in ((1, .64), (1.43, -.36), (2.21, .29), (3.37, -.18)):
        ir[int(sr*distance*path/343)] += gain
    return ir


def bed(r, kind, hz, seconds):
    sr = 16000
    n = round(seconds*sr)
    t = np.arange(n)/sr
    drift = np.tanh(k.drift(r, n, sr, .39))
    noise = r.standard_normal(n)

    def colour(f, width):
        return unit(k.shape(noise, sr, lambda q: k.hump(q, f, width)))

    def wave(f, wobble):
        return np.sin(k.TAU*round(f*seconds)*t/seconds+wobble*drift+r.uniform(0, k.TAU))

    x = colour(hz, .49)*(1+.24*drift)
    if kind == 'rumble':
        # Iron on iron and air, for the ordinary line: noise alone, no note in it that could be taken for music.
        other = unit(k.shape(r.standard_normal(n), sr, lambda q: k.hump(q, hz*1.31, .72)))
        x = .8*colour(hz, .74)*(1+.13*drift)+.5*other*(1+.21*wave(3/seconds, .4))
    elif kind in ('duct', 'lung', 'motor', 'rotor'):
        turns = round(seconds*hz/(15 if kind == 'rotor' else 24))
        shaft = wave(turns/seconds, .11)
        if kind == 'lung':
            x *= .14+.86*(.5+.5*wave(2/seconds, .16))**1.8
        else:
            x *= .61+.19*shaft
        for partial, weight in ((1, .74), (2, .31), (3, .22), (5, .11), (7, .06)):
            x += weight*wave(hz*partial, .07*partial if kind == 'motor' else 1.6)*(1+.12*shaft)
        if kind == 'duct':
            x = .55*x+.8*colour(hz, .31)
    elif kind in ('wash', 'wind', 'swell', 'hiss'):
        # Move the pressure peak with the eddy. Prime the state with the end.
        fc = hz*(1+.33*drift)
        m = sr//2
        y = k.sweep(np.r_[noise[-m:], noise], sr, np.r_[fc[-m:], fc], 1.4, 1)[m:]
        x += unit(y)*(.9+.42*drift)
        if kind == 'swell':
            x *= .55+.43*wave(2/seconds, .22)
            x += .15*colour(295, .16)
        if kind == 'wash' and hz > 500:
            x += .32*unit(k.wrap(k.bubbles(r, n, sr, 660, hz*.73, hz*2.4), n))
    elif kind == 'pulse':
        x *= .014
        for a in np.arange(0, seconds-.01, .8):
            for d, v, pitch in ((0, 1, 1), (.146, .57, 1.36)):
                k.put(x, body(r, sr, hz*pitch, .05, .006), (a+d)*sr, v)
    elif kind in ('bubbles', 'drip'):
        x *= .01
        y = k.bubbles(r, n, sr, (26 if kind == 'bubbles' else 4)*(1+.72*drift), hz*.65, hz*2)
        x += .046*unit(k.wrap(y, n))
    elif kind in ('paper', 'embers', 'paws', 'crowd'):
        rate = dict(paper=4, embers=36, paws=15, crowd=49)[kind]
        x *= .02 if kind != 'crowd' else .15
        for _ in range(round(seconds*rate)):
            i = r.integers(n)
            m = int(sr*r.uniform(.006, .047)*(5 if kind in ('paper', 'crowd') else 1))
            y = k.bp(r.normal(size=m), sr, hz*.46, hz*1.85)
            y *= k.arc(m, .002, m/sr*.89, sr)
            k.put(x, unit(y), i, (.7+.45*drift[i])*r.random()**2)
            if kind == 'paws':
                k.put(x, y, i+sr*.052, .44)
            if kind == 'crowd' and r.random() < .35:
                k.put(x, body(r, sr, r.uniform(265, 580), .048, .001), i, 2.6)
    else:
        x *= .014
        rate = dict(well=2, wood=2.3, links=6, joint=1.65, flex=.59)[kind]
        count = round(seconds*rate)
        for j in range(count):
            i = j*n/count if kind in ('wood', 'joint', 'links') else r.integers(n)
            y = body(r, sr, hz*r.uniform(.85, 1.17), dict(wood=.047, flex=.34, well=.096).get(kind, .072))
            g = r.uniform(.28, 1)
            k.put(x, y, i, g)
            if kind == 'joint':
                k.put(x, y, i+.118*sr, g*.73)
            if kind == 'wood':
                k.put(x, body(r, sr, hz*.6, .04, .001), i+.035*sr, g*.72)
    if kind == 'well':
        ir = answer(r, sr, 22, 2.9)
        for j in range(1, 9):
            ir[round(sr*44*j/343)] += .79**j
        x = k.in_room(x, ir, .42, .94, True)
    elif kind not in ('motor', 'pulse'):
        x = k.in_room(x, answer(r, sr, r.uniform(2, 8), .53), 1, .24, True)
    # Reserve an octave for each sustained source. Keep the slope on both sides of the join.
    x = k.shape(x, sr, lambda f: k.high(f, hz*.51, 4)*k.low(f, hz*1.82, 4))
    dx = np.diff(x)
    at = np.argmin(abs(dx)+.05*abs(x[1:]))
    return np.roll(x, -at-1), sr


def strike(r, kind, f, tau):
    sr = 24000
    x = np.zeros(sr*5)
    f *= r.uniform(.957, 1.047)

    def add(t, y, gain):
        a = round(t*sr)
        x[a:a+len(y)] += y[:len(x)-a]*gain

    def hit(t, pitch=1., gain=1., decay=1., width=.0004, bar=False):
        add(t, body(r, sr, f*pitch, tau*decay, width, bar), gain)

    def rub(t, duration, start, end, gain, attack=.009, q=.95):
        n = round(duration*sr)
        y = k.sweep(r.normal(size=n), sr, np.geomspace(start, end, n), q, 1)
        add(t, unit(y)*k.arc(n, attack, duration*.74, sr), gain)

    def spray(t, dur, amount, pitch=680):
        y = k.bubbles(r, round(dur*sr), sr, amount, pitch, pitch*3.25)
        add(t, y*k.arc(len(y), .01, dur*.74, sr), .85)

    def arc(t):
        for j in range(17):
            rub(t+r.exponential(.036), r.uniform(.002, .019), 6800, 1600, r.uniform(.04, .25), .0004)
        hit(t, .31, .4, .48)

    if kind in ('lever', 'knife', 'latch', 'slot', 'five', 'rung', 'grid', 'stop'):
        if kind in ('slot', 'five'):
            hit(0, 1.85, .48, .8, .0001)
            hit(.061, 1.24, .79)
            rub(.073, .15, 5100, 810, .15)
        for j in range(5 if kind == 'five' else 1):
            t = (0 if kind not in ('slot', 'five') else .24)+j*.374
            rub(t, .1, f*2, f*4, .14)
            hit(t+.017, 1.64, .52, .5)
            hit(t+(.044 if kind in ('grid', 'rung', 'latch') else .132), 1+j*.02)
            if kind == 'knife':
                arc(t+.139)
    elif kind == 'spark':
        arc(0)
    elif kind in ('valve', 'gate', 'sluice', 'doors', 'shut', 'draw'):
        dur = dict(valve=1.91, gate=3.2, sluice=2.3, doors=1.1, shut=1.04, draw=.65)[kind]
        hit(0, 1.63, .62)
        rub(.02, dur, f*2, f*.66, .19, .16)
        if kind in ('doors', 'shut', 'sluice'):
            rub(.03, dur*.94, 3200, 710, .14, .09)
        for a in np.linspace(.03, .98, int(dur*9)):
            t = dur*(1-(1-a)**1.86 if kind == 'valve' else a)
            hit(t, r.uniform(.9, 1.1), .62-.38*a, .33)
            if kind == 'valve':
                rub(t, .154-.106*a, f*2, f*3.5, .22*(1-a), .011, 11)
        if kind != 'draw':
            hit(dur, .77)
            hit(dur+.046, 2.2, .43)
    elif kind in ('crunch', 'collapse', 'plate', 'punch', 'stride', 'canopy', 'ribs'):
        rub(0, .29, f*3, f, .21, .068)
        if kind == 'stride':
            hit(0, 1, 1.3, 1, .006)
            hit(.13, 3.4, .66, .47, .002)
            rub(.14, .23, 630, 171, .09)
        elif kind == 'canopy':
            rub(.053, .19, 5200, 930, .17, .09)
            hit(.158, 1, .94, .49, .001)
            for i in range(8):
                hit(.146+i*.006, r.uniform(4, 8), .182, .61)
        else:
            for _ in range(21):
                hit(r.uniform(.012, .25), r.uniform(1, 5), r.uniform(.1, .41), .17)
            if kind != 'crunch':
                hit(.09, 1, 1.2)
            if kind in ('plate', 'collapse'):
                rub(.21, .63, 1630, 244, .063)
                hit(.94, .83, 1.12)
                hit(1.13, 1.6, .65)
                hit(1.25, 2, .37)
    elif kind in ('shards', 'wet', 'stones', 'dust'):
        hit(0, 151/f, .86, .7, .002)
        rub(.03, .22, 1800, 460, .12)
        for _ in range(22):
            hit(r.uniform(.025, .19), r.uniform(.71, 3.1), r.uniform(.04, .22), .49, .00013)
        if kind == 'wet':
            spray(.043, .2, 320)
    elif kind in ('drop', 'back', 'splash'):
        dur = dict(drop=.35, back=1.63, splash=.71)[kind]
        rub(0, dur, f*2, f*.61, .26, dur*(.38 if kind == 'back' else .04))
        if kind == 'back':
            rub(.27, dur*.79, 227, 790, .11, .34)
        spray(.042, dur, 720 if kind != 'drop' else 38, f*1.64)
    elif kind in ('air', 'cloth', 'sleeve', 'needle', 'brake'):
        dur = tau*4.7
        rub(0, dur, f*.69, f*2.2, .19, dur*.31)
        rub(dur*.34, dur*.64, f*2.1, f*.71, .14, dur*.12)
        if kind == 'sleeve':
            spray(dur*.55, .56, 20, 1060)
        if kind == 'needle':
            hit(.06, .57)
            for i in range(62):
                hit(r.uniform(0, 1.83), r.uniform(.6, 2), .16, .04)
        if kind == 'brake':
            rub(.1, 1.93, 2740, 1650, .074, .41, 32)
            rub(1.69, .64, 4300, 480, .21)
    elif kind == 'gull':
        for t, d in ((0, .44), (.52, .33)):
            a = np.arange(round(sr*d))/sr
            phase = k.TAU*np.cumsum(f*np.interp(a/d, [0, .21, .41, 1], [.68, 1.24, 1, .59]))/sr
            add(t, (np.sin(phase)+.32*np.sin(2*phase))*k.arc(len(a), .068, .23, sr), .39)
            rub(t, d, 1400, 1100, .064)
    else:
        times = dict(bell=[0], phone=np.r_[np.arange(8)*.052, 1+np.arange(8)*.052],
                     button=[0, .199, .317, .39, .44, .48, .507, .522],
                     links_hit=np.cumsum(r.uniform(.04, .13, 12)), wire=[0, .134])[kind]
        for i, t in enumerate(times):
            hit(t, (1 if i%2 == 0 else 1.18), .85**i if kind == 'button' else r.uniform(.5, 1),
                width=.00014, bar=kind == 'wire')
    y = k.in_room(x, answer(r, sr, r.uniform(1, 5), .46), 1, .16)
    return y, sr


def table():
    rows = {}
    for line in (HERE/'deep_cues.txt').read_text().splitlines():
        line = line.partition('#')[0].split()
        if not line:
            continue
        name, body_, level, reach, hz, duration = line
        assert name not in rows and len(name) < 24
        rows[name] = body_, float(level), float(reach), float(hz), float(duration)
    return rows


def bake(path):
    made = {}
    for name, (kind, db, reach, hz, duration) in table().items():
        loop = kind in BEDS
        # Dedicated process, so these new groups never enter the city pack.
        rate = 16000 if loop else 24000
        def make(r, i, recipe=bed if loop else strike, model=kind, pitch=hz, time=duration):
            return recipe(r, model, pitch, time)

        k.sound(name, 1 if loop else 3, db, max(2, reach*.137), reach, .027, rate,
                loop=loop, tone=kind in ('pulse', 'joint', 'motor', 'rotor', 'wood'), fine=True)(make)
        made[name] = k.make(name)
    path.parent.mkdir(parents=True, exist_ok=True)
    rows, size = k.pack(path, made)
    print(len(made), 'groups,', len(rows), 'clips,', size, 'bytes')


if __name__ == '__main__':
    bake(Path(sys.argv[1]))
