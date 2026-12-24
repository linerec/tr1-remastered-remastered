"""arrange.py OUT TUNE... [secs=N]: the tunes of tunes.py, arranged for band.py's players"""
from stage import *
from song import Song, C, E8


def is_(*q): return lambda p, k: p in q


def kit_in(m, n, r, T, notes, kind='rock', gains=(1., .85, .75, .5), near=.4, crash=(), late=(0, 5, -2), wet=1.):
    kit = Kit(r, kind); k, s, h, o = drums(n, r, T, notes, kit, late); w, d = m.size[0], m.size[1]
    for x, lv, g, at, wt in ((k, .5, gains[0], (.50, .55), .6), (s, .5, gains[1], (.53, .55), 1.8), (h, .12, gains[2], (.64, .55), 1.2), (o, .13, gains[3], (.42, .5), 1.2)):
        if np.abs(x).max() > 0: m.add(nrm(x, lv), g, (w*at[0], d*at[1]), wt*wet, near)
    ride = [q for q in notes if q[0] == 'ride']
    if ride: m.add(nrm(strike(n, r, T, ride, lambda q, v: kit.ride(v), 0, 6), .12), gains[2]*.85, (w*.36, d*.55), 1.2*wet, near)
    if crash:
        c = np.zeros(n+4*SR)
        for t, v in crash:
            i = int(T(t)*SR)
            if i < n: y = kit.crash(v); e = min(len(c), i+len(y)); c[i:e] += y[:e-i]
        if np.abs(c[:n]).max() > 0: m.add(nrm(c[:n], .1), gains[2]*.8, (w*.34, d*.56), 1.2*wet, near)


def wind(kind, s, T, r, n, notes, late=6, loose=12, gain=1., slur=.55, short=1.):
    return nrm(brass(kind, sung(T, r, sorted(notes, key=lambda q: q[1]), late, loose, s.bar, gain, slur, short), n, r), .5)


def organ(s, n, r, T, trem, notes, stops, late=0, loose=9, short=1.):
    x = np.zeros(n+2*SR); w = T.player(late, loose)
    for q in notes:
        i = int(w(q[1])*SR)
        if i >= n: continue
        for kind, up, g, c in stops:
            y = pipe(r, q[3]+up, q[2]*short*r.uniform(.94, 1.04), q[4]*g*arch(q[1], s.bar, 8), kind, c, (i, trem), .10); e = min(len(x), i+len(y)); x[i:e] += y[:e-i]
    return x[:n]


def plucked(s, n, r, T, notes, kind, pick, gain=1., late=3, loose=8, long_=1.): return strike(n, r, T, sorted(notes, key=lambda q: q[1]), lambda q, v: pluck(r, q[3], q[2]*long_, min(1.1, v*gain), kind, pick), late, loose, s.bar, .4)


def a0(s, n, r, T):                          # trumpet, a second one, trombone, three horns behind them; guitar, double bass, drums
    m = Mix(n/SR, r, .6, 5000, .17, (9., 7., 3.4)); one = s.melody(is_('intro', 'a', 'b', 'end'), .82); two = s.melody(is_('a2'), .86)
    m.add(wind('trumpet', s, T, r, n, one+two, 8, 11, 1.15), .9, (4., 3.2), 1.3, .4); m.add(wind('trumpet', s, T, r, n, two+s.melody(is_('end'), .7), 15, 14, 1.), .5, (4.7, 3.4), 1.3, .3)
    m.add(wind('trombone', s, T, r, n, s.melody(is_('intro', 'a2', 'end'), .8, -12)+s.second(('b',), 50, 62), 14, 13, 1.05), .62, (5.4, 3.4), 1.2, .3)
    for v in (0, 1, 2): m.add(wind('horn', s, T, r, n, s.inner(('b', 'a2'), v, .42), 12, 14, 1., .3, .98), .26, (6.4+.4*v, 4.8), 1.6)
    chunk = lambda p, b: ([(1, .34, .9), (3, .34, 1.)]+([(2.5, .25, .55)] if b % 4 == 3 else [])) if p != 'end' or b < 3 else [(0, .5, 1), (2.5, 1.4, 1)]
    g = plucked(s, n, r, T, roll(s.comp(chunk, .42, 55, 71), r, 8), 'electric', .16, 2.1); m.add(nrm(amp(g, 1.0, (110, 4800)), .5), .5, (1.6, 3.), .7, .7)
    b = fftconvolve(plucked(s, n, r, T, s.walk(.75), 'double', .2, 1.3, -4, 7), body(r, 'double'))[:n]; m.add(nrm(b, .5), .9, (6.9, 3.4), .5, .7)
    t = np.arange(n+SR)/SR; o = organ(s, n, r, T, np.sin(TAU*6.6*t), s.comp(lambda p, b: [(0, 3.9, 1)], .3, 55, 72, is_('b')), (('tibia', 0, 1, 0),))
    if np.abs(o).max() > 0: m.add(nrm(amp(o, .8, (90, 4000)), .4), .28, (7.8, 3.4), 1, .4)
    def pat(p, b):
        if p == 'end' and b == 3: return dict(kick=[(0, .9), (2.5, .9)], snare=[(0, .7), (2.5, .8)])
        return dict(kick=[(0, .6), (2, .5)]+([(2.5, .35)] if b % 2 else []), snare=[(1, .62), (3, .68)], hat=[(1, .4), (3, .4)], ride=[(0, .55), (1, .62), (1.5, .4), (2, .5), (3, .62), (3.5, .42)])
    kit_in(m, n, r, T, s.drums(pat, dict(snare=[(1, .6), (2, .4), (2.5, .5), (3, .65), (3.5, .7)])), 'rock', (.75, .6, 1.0, .3), .35, [(s.at(a*4), .7) for p, a, e in s.parts if p in ('a2', 'b')]+[(s.at(s.beats-1.5), .9)], (0, 7, 2))
    return m.done(.6)


def a1(s, n, r, T):                          # two guitars, a third for the tune, bass, drums; the tune an octave higher as well in the chorus
    m = Mix(n/SR, r, .45, 5600, .13, (7., 6., 2.8)); full = ('chorus', 'end'); arp = []
    for b, d, v, p, k in s.voiced(56, 72):
        if p in ('verse', 'middle'): arp += [s.n(b+j*.5, 1.1, v[(0, 2, 1, 3, 2, 1, 3, 2)[j % 8] % len(v)], .46 if j % 2 else .58) for j in range(int(d*2))]
    m.add(nrm(amp(plucked(s, n, r, T, arp+s.melody(is_('intro'), .62), 'electric', .10, 1.5, 0), 1.2, (100, 5600)), .5), .60, (1.2, 2.6), .6, .8)
    strum = lambda p, b: [] if p == 'end' and b == 3 else [(0, 5, 1)] if p == 'end' and b == 2 else [(x, .42, 1 if x in (0, 1.5, 3) else .72) for x in (E8 if p in full else (0, 1.5, 3) if p == 'middle' else (0, 2.5))]
    m.add(nrm(amp(plucked(s, n, r, T, roll(s.comp(strum, .42, 52, 68, lambda p, k: p != 'intro' or k > 0), r, 5), 'electric', .15, 2.2, 3, 9, 1.05), 2.8, (95, 4600), .3), .5), .58, (5.8, 2.6), .5, .8)
    y = plucked(s, n, r, T, s.melody(is_('verse'), .72)+s.melody(is_(*full), .9)+s.melody(is_('middle'), .8), 'electric', .22, 1.35, 6, 9)+.6*plucked(s, n, r, T, s.melody(is_(*full), .8, 12), 'electric', .2, 1.3, 9, 9)
    m.add(nrm(amp(y, 4.4, (120, 4300)), .5), .85, (4., 2.6), 1.6, .5)
    line = lambda p, b: ([(0, 6, 0, 1)] if b == 2 else []) if p == 'end' and b >= 2 else [(x, .46, 7 if x == 3.5 and b % 2 else 0, 1 if x in (0, 2) else .82) for x in E8]
    m.add(nrm(amp(plucked(s, n, r, T, s.bass(line, .85), 'bass', .12, 1.25, 2, 6), 1.3, (45, 2600)), .5), .8, (3.3, 2.4), .3, .8)
    def pat(p, b):
        if p == 'end' and b >= 2: return dict(kick=[(0, 1.)]) if b == 2 else {}
        if p in full: return dict(kick=[(0, .95), (.5, .5), (2, .7), (2.5, .85)], snare=[(1, .92), (3, .95)], open=[(x, .5) for x in (0, 1, 2, 3)], hat=[(x+.5, .35) for x in (0, 1, 2, 3)])
        return dict(kick=[(0, .9), (1.5, .6), (2.5, .8)]+([(3.5, .4)] if b % 4 == 2 else []), snare=[(1, .85), (3, .88)], hat=[(x, .62 if x % 1 == 0 else .4) for x in E8])
    kit_in(m, n, r, T, s.drums(pat, dict(snare=[(1, .85), (2, .55), (2.5, .6), (2.75, .6), (3, .8), (3.5, .9)])), 'rock', (1., .72, .85, .4), .45, [(s.at(a*4), .85) for p, a, e in s.parts if p != 'intro']+[(s.at(s.beats-8), 1.)])
    return m.done(.7)


def a2(s, n, r, T):                          # nylon guitar, vibraphone, somebody who whistles, double bass, a shaker
    m = Mix(n/SR, r, .7, 4800, .18, (8., 6., 3.)); over = lambda p, b: p == 'end' and b >= 2
    pat = lambda p, b: ([(0, 3.5, .9)] if b == 2 else []) if over(p, b) else [(0, 1.3, 1), (1.5, 1.2, .8), (3, .9, .9)] if b % 2 == 0 else [(1, 1.2, .9), (2.5, 1.3, 1)]
    m.add(nrm(fftconvolve(plucked(s, n, r, T, roll(s.comp(pat, .5, 52, 67), r, 12), 'nylon', None, 1.7, 2), body(r, 'nylon'))[:n], .5), .72, (2.4, 2.6), 1, .5)
    m.add(nrm(strike(n, r, T, s.melody(lambda p, k: p == 'a' and k == 0 or p == 'end', .8), lambda q, v: bars(r, q[3], q[2], v*1.2), 8, 12, s.bar), .5), .72, (5.8, 2.8), 1.2, .5)
    m.add(nrm(whistle(sung(T, r, s.melody(lambda p, k: p == 'b' or p == 'a' and k > 0, .8), 4, 13, s.bar, 1., .7), n, r), .5), .62, (4.4, 2.2), 1.4, .4)
    line = lambda p, b: ([(0, 4, 0, 1)] if b == 2 else []) if over(p, b) else [(0, 1.4, 0, 1), (1.5, .5, 7, .7), (2, 1.4, 7, .9), (3.5, .5, 0, .65)]
    m.add(nrm(fftconvolve(plucked(s, n, r, T, s.bass(line, .72, 31), 'double', .2, 1.4, 0, 7), body(r, 'double'))[:n], .5), .72, (4.6, 2.8), .4, .6)
    d = lambda p, b: {} if over(p, b) else dict(kick=[(0, .5), (1.5, .32), (2, .45), (3.5, .32)], rim=[(0, .5), (1.5, .5), (3, .5)] if b % 2 == 0 else [(1, .5), (2.5, .5)], shaker=[(x, .5 if x % 1 else .33) for x in E8])
    kit_in(m, n, r, T, s.drums(d), 'soft', (.40, 0, 0, .70), .25, (), (0, 0, 3)); return m.done(.45)


def a3(s, n, r, T):                          # the organ of the tea room on the pier, a glockenspiel the second time, a drummer who also sells the tickets
    m = Mix(n/SR, r, 1.3, 3800, .20, (18., 12., 6.)); t = np.arange(n+SR)/SR; trem = np.sin(TAU*6.4*t+wander(r, len(t), 1, .3)); last = [k for k, q in enumerate(s.parts) if q[0] == 'a'][-1]
    a = organ(s, n, r, T, trem, s.melody(lambda p, k: p == 'a' and k < last, .7), (('tibia', 0, 1, 0), ('reed', 0, .28, 5), ('string', 12, .16, -5)), 3)
    a = a+1.05*organ(s, n, r, T, trem, s.melody(lambda p, k: p == 'a' and k == last or p == 'end', .75), (('tibia', 0, 1, 0), ('reed', 0, .42, 5), ('tibia', 12, .55, 3), ('string', 12, .25, -6)), 3)
    a = a+.9*organ(s, n, r, T, trem, s.melody(is_('b'), .62), (('string', 0, .8, 4), ('string', 0, .7, -6), ('tibia', 0, .5, 0)), 3, 9, 1.03); m.add(nrm(a, .5), 1., (7., 5.))
    stop = lambda p, b: p == 'end' and b == 3
    m.add(nrm(organ(s, n, r, T, trem, s.comp(lambda p, b: [(0, .6, 1.3)] if stop(p, b) else [(1, .42, .9), (2, .42, .8)], .5, 57, 72), (('tibia', 0, 1, -2), ('string', 0, .3, 7))), .3), .75, (11., 5.))
    m.add(nrm(organ(s, n, r, T, trem, s.bass(lambda p, b: [(0, .7, 0, 1.2)] if stop(p, b) else [(0, .8, 0 if b % 2 == 0 else 7, 1)], .7, 34), (('tibia', 0, 1, 0), ('principal', -12, .6, 0)), -4), .4), .82, (12., 6.))
    m.add(nrm(strike(n, r, T, s.melody(lambda p, k: p == 'a' and k == last, .5, 12), lambda q, v: bars(r, q[3], .3, v, 0, 1.8), 6, 7), .2), .30, (15., 6.4))
    q = s.drums(lambda p, b: dict(kick=[(0, .9)], snare=[(0, .8)]) if stop(p, b) else dict(kick=[(0, .5)], brush=[(1, .5), (2, .42)]+([(2.5, .3)] if b % 4 == 3 else []))); k = Kit(r, 'soft')
    m.add(nrm(strike(n, r, T, [x for x in q if x[0] == 'kick'], lambda q, v: k.kick(v)), .3), .5, (13.5, 6.), 1, .2); m.add(nrm(strike(n, r, T, [x for x in q if x[0] != 'kick'], lambda q, v: k.snare(v, q[0] == 'brush'), 3, 8), .2), .55, (13.8, 5.6)); return m.done(.45)


def a4(s, n, r, T):                          # electric piano, a flugelhorn, vibraphone in the middle, strings that wait until then
    m = Mix(n/SR, r, .6, 5200, .17, (7., 6., 3.)); t = np.arange(n)/SR; hold = lambda p, b: p == 'end' and b == 3
    ch = roll(s.comp(lambda p, b: [(0, 3.8, .95)] if hold(p, b) else [(0, 2.3, 1), (2.5, 1.35, .72)], .5, 54, 70), r, 14); x = amp(nrm(strike(n, r, T, ch, lambda q, v: tines(r, q[3], q[2]*1.02, min(1, v*1.45)), 4, 9, s.bar), .5), .55, (60, 5200)); pan = .5+.30*np.sin(TAU*4.3*t)
    y = np.stack([x*np.cos(pan*1.57), x*np.sin(pan*1.57)])*nrm_gain(x, .40); m.dry += y; m.send += .6*y
    m.add(wind('flugel', s, T, r, n, s.melody(is_('a', 'end'), .66), 10, 14, 1., .65), .78, (3.2, 2.4), 1.7, .4)
    m.add(nrm(strike(n, r, T, s.melody(is_('b'), .7), lambda q, a: bars(r, q[3], q[2], a, 4.4), 6, 10, s.bar), .4), .75, (5.2, 3.2), 1.4, .3)
    m.add(nrm(amp(plucked(s, n, r, T, s.bass(lambda p, b: [(0, 3.5, 0, 1)] if hold(p, b) else [(0, 1.4, 0, 1), (1.5, .4, 7, .6), (2.5, 1.2, 0, .8)], .75, 28), 'bass', .3, 1.3, 8), .7, (38, 1500)), .5), .85, (3.4, 2.6), .3, .7)
    y = strings(n, r, T, s.comp(lambda p, b: [(0, 3.95, 1)], .16, 60, 76, is_('b', 'end')), s.bar)[0]; m.dry += y*.075; m.send += y*.14
    d = lambda p, b: {} if p == 'intro' or hold(p, b) else dict(kick=[(0, .6), (2.5, .42)], rim=[(1, .5), (3, .52)], hat=[(x, .24 if x % 1 else .34) for x in E8])
    kit_in(m, n, r, T, s.drums(d), 'soft', (.8, 0, .5, .5), .35, [(s.at(2*4), .3), (s.at(10*4), .35)], (4, 8, 4)); return m.done(.5)


def a5(s, n, r, T):                          # strings, a piano in the next room, a bell now and then
    m = Mix(n/SR, r, 2.4, 3200, .30, (12., 10., 5.)); y = strings(n, r, T, s.comp(lambda p, b: [(0, 4.2, 1)], .3, 56, 74), s.bar, 4)[0]; lo = strings(n, r, T, s.bass(lambda p, b: [(0, 4.1, 0, 1)], .4, 37), s.bar, 3)[0]
    m.dry += y*.07+lo*.10; m.send += y*.18+lo*.10; x = strike(n, r, T, s.melody(lambda p, k: True, .42), lambda q, v: piano(r, q[3], q[2]*1.6+.8, v, .08), 5, 16, s.bar); m.add(nrm(lp(x, 4600, 1), .5), .85, (5., 3.), 1.6, .4)
    bell = [s.n(b*4+2.5, 2, s.voiced(56, 74)[b][2][-1]+12, .3) for b in range(1, s.bars, 2)]; x = strike(n, r, T, bell, lambda q, v: bars(r, q[3], q[2], v, 0, 1.2), 0, 20)
    if np.abs(x).max() > 0: m.add(nrm(x, .3), .24, (9.5, 8.), 2.4)
    return m.done(.4)


def a6(s, n, r, T):                          # double bass, drums out of an old crate, electric piano, a trumpet with a mute
    m = Mix(n/SR, r, .5, 4200, .14, (7., 6., 2.8)); hold = lambda p, b: p == 'end' and b == 3
    line = lambda p, b: [(0, 3, 0, 1)] if hold(p, b) else [(0, .9, 0, 1), (1.5, .5, 0, .7), (2.5, .5, 7, .85), (3, .8, 10 if b % 2 else 3, .8)]
    m.add(nrm(amp(fftconvolve(plucked(s, n, r, T, s.bass(line, .85, 28), 'double', .2, 1.3, 6, 7), body(r, 'double'))[:n], .5, (40, 1800)), .5), 1., (3.4, 2.4), .3, .8)
    ch = roll(s.comp(lambda p, b: [(.5, .5, 1), (3.5, .45, .7)] if b % 2 == 0 else [(.5, .5, 1), (2, .4, .75)], .42, 60, 76, lambda p, k: p != 'intro'), r, 6); x = strike(n, r, T, ch, lambda q, v: tines(r, q[3], q[2], min(1, v*1.7)), 5, 9, s.bar)
    if np.abs(x).max() > 0: m.add(nrm(amp(x, .8, (150, 3200)), .4), .55, (5.2, 2.8), 1.2, .6)
    t = mute(brass('trumpet', sung(T, r, s.melody(lambda p, k: p != 'intro', .8), 14, 16, s.bar, .85, .6), n, r))
    if np.abs(t).max() > 0: m.add(nrm(t+.35*echo(t, s.beat*.75, .4, 2200, 4), .5), .95, (2.6, 2.4), 2., .5)
    y = strings(n, r, T, s.comp(lambda p, b: [(0, 3.9, 1)], .2, 62, 78, is_('b')), s.bar, 4)[0]; m.dry += lp(y, 2800, 1)*.06; m.send += y*.08
    d = lambda p, b: dict(kick=[(0, 1.)]) if hold(p, b) else dict(kick=[(0, 1.), (1.75, .55), (2.5, .85)], snare=[(1, .85), (3, .9)]+([(3.75, .35)] if b % 4 == 3 else [(2.25, .22)]), hat=[(x, .5 if x % 1 else .36) for x in E8])
    kit_in(m, n, r, T, s.drums(d), 'rock', (1.1, .95, .85, .3), .5, [(0, .5)], (4, 9, 6), .6); y = lp(m.done(1.), 8200, 2)
    c = np.zeros((2, y.shape[1])); k = r.integers(0, y.shape[1]-400, int(9*n/SR)); c[r.integers(0, 2, len(k)), k] = r.standard_normal(len(k))*r.lognormal(-1.2, .8, len(k)); return y+bp(c, 900, 7000, 1)*.35+lp(r.standard_normal(y.shape), 900, 1)*.0016


def a7(s, n, r, T):                          # machines, and proud of it: they keep time. A real piano on top
    m = Mix(n/SR, r, .8, 5200, .10, (8., 7., 3.)); T = Time(r, 1e4, 0, 0); tt_ = lambda sec: np.arange(int(sec*SR))/SR
    def one(v): q = tt_(.42); return (np.sin(TAU*np.cumsum(47+150*np.exp(-q/.028)+40*np.exp(-q/.006))/SR)*np.exp(-q/.13)+.25*hp(r.standard_normal(len(q)), 1500, 1)*np.exp(-q/.003))*v
    def clap(v): q = tt_(.3); return bp(r.standard_normal(len(q)), 800, 4200, 1)*sum(np.where(q > a, np.exp(-(q-a)/(.006 if a < .02 else .06)), 0) for a in (0, .010, .021))*v
    def tick(v, long_): q = tt_(.35 if long_ else .06); return hp(sum(np.sign(np.sin(TAU*f*q+f)) for f in (3170, 4210, 5330, 6290, 7440, 8110)), 7000, 2)*np.exp(-q/(.09 if long_ else .014))*v*.2
    def saw(f, ln, v, cut, wide):
        N = int((ln+.15)*SR); k = np.arange(1, int(min(60, 14000/f))+1); y = np.zeros(N); hop = 128; M = N//hop+2; t = np.arange(M)*hop/SR; e = np.where(t < ln, 1, np.exp(-(t-ln)/.04))*np.minimum(1, t/.004); c = cut*(.35+.65*np.exp(-t/.18))
        A = (1/k)[:, None]*e[None, :]/np.sqrt(1+(k[:, None]*f/c[None, :])**4)
        for d in (-wide, 0, wide): y += additive(np.full(N, f*(1+d)), A, hop, k.astype(float), r.uniform(0, 6.28, len(k)), SR)
        return y*v
    P = [s.part(b)[0] for b in range(s.bars)]; kick, hats, cl, bs, pad, ld = (np.zeros(n+2*SR) for _ in range(6))
    def put_(x, sec, y): i = int(sec*SR); e = min(len(x), i+len(y)); x[i:max(i, e)] += y[:max(0, e-i)]
    def put_b(x, b, y): put_(x, s.at(b), y)
    for b in range(s.bars):
        p, k = P[b], s.part(b)[1]; end = p == 'end' and b >= s.bars-2
        if p != 'rest' and b < s.bars-1: [put_b(kick, b*4+q, one(1.)) for q in range(4)]
        if not (p == 'intro' and k == 0) and not end: [(put_b(hats, b*4+q+.5, tick(.4 if p == 'rest' else .8, True)), put_b(hats, b*4+q+.25, tick(.4, False)), put_b(hats, b*4+q+.75, tick(.45, False))) for q in range(4)]
        if p in ('hook', 'end') and not end: put_b(cl, b*4+1, clap(1.)); put_b(cl, b*4+3, clap(1.))
    line = lambda p, b: [(0, 3.8, 0, .7)] if p == 'rest' else [] if p == 'end' and b == 3 else [(.5, .35, 0, 1), (1.5, .35, 0, .9), (2.5, .35, 12, .8), (3.25, .2, 7, .6), (3.5, .35, 0, 1)]
    for q in s.bass(line, .8, 31):
        f = 440*2**((q[3]-69)/12); u = tt_(q[2]+.05); put_(bs, q[1], (np.sin(TAU*f*u)+.5*np.sin(TAU*2*f*u)*np.exp(-u/.09)+.28*np.sin(TAU*3*f*u)*np.exp(-u/.05))*np.minimum(1, u/.003)*np.where(u < q[2], 1, np.exp(-(u-q[2])/.012))*q[4])
    duck = np.ones(n)                                        # everything breathes with the kick
    for b in range(int(s.beats)):
        i = int(s.at(b)*SR); k = min(n-i, int(.30*SR))
        if P[min(s.bars-1, b//4)] != 'rest' and k > 0: duck[i:i+k] = np.minimum(duck[i:i+k], .35+.65*np.arange(k)/k)
    for x, lv, g, at, wet, near in ((kick, .6, 1.15, (4., 3.), .15, .9), (hats, .12, .7, (4.6, 3.), .5, .8), (cl, .4, .5, (3.8, 3.), 1.6, .6), (np.tanh(bs*1.4), .5, .85, (4., 3.), .1, .9)):
        if np.abs(x[:n]).max() > 0: m.add(nrm(x[:n], lv), g, at, wet, near)
    stab = lambda p, b: [] if p == 'end' and b >= 2 else [(0, .3, 1), (.75, .3, .85), (1.5, .4, .95), (2.5, .3, .85), (3.25, .35, .9)] if b % 2 == 0 else [(0, .3, 1), (.75, .3, .85), (1.5, .4, .95), (2.75, .5, .95)]
    x = strike(n, r, T, s.comp(stab, .8, 57, 74, lambda p, k: p in ('hook', 'end') or p == 'intro' and k > 0), lambda q, v: piano(r, q[3], q[2], min(1, v*1.1), .02)+.5*piano(r, q[3]+12, q[2], min(1, v), .02), 0, 2)
    if np.abs(x).max() > 0: m.add(nrm(squeeze(nrm(hp(x, 180, 1), .5), -14, 4)*duck, .5), .6, (3., 2.6), 1.1, .7)
    for q in s.comp(lambda p, b: [(0, 3.95, 1)], .3, 57, 75, is_('rest', 'intro', 'end')): y = saw(440*2**((q[3]-69)/12), q[2], q[4], 1500, .009); put_(pad, q[1], y*ease(np.arange(len(y))/SR/.35))
    m.add(nrm(pad[:n]*(.3+.7*duck), .4), .34, (5., 4.), 1.8, .4)
    for q in s.melody(lambda p, k: True, .9): put_(ld, q[1], saw(440*2**((q[3]-69)/12), q[2]*.92, q[4], 3600, .004))
    if np.abs(ld[:n]).max() > 0: l = nrm(ld[:n], .5); m.add((l+.4*echo(l, s.beat*.75, .42, 3000, 5))*(.5+.5*duck), .55, (4.6, 2.4), 1.3, .6)
    return m.done(.5)


def a8(s, n, r, T):                          # bass, drums, a guitar that says ch on two and four, a melodica, and a tape that will not stop
    m = Mix(n/SR, r, .5, 3800, .10, (7., 6., 2.8)); over = lambda p, b: p == 'end' and b >= 4
    line = lambda p, b: [] if over(p, b) else [(0, 1.4, 0, 1), (1.5, .4, 0, .7), (2.5, 1.2, 7, .85)] if b % 2 == 0 else [(0, .9, 0, .95), (1.5, .4, 3, .7), (2, .5, 0, .8), (3, .8, -2, .7)]
    m.add(nrm(lp(amp(plucked(s, n, r, T, s.bass(line, .85, 28), 'bass', .33, 1.1, 4, 7, .95), .9, (34, 900)), 620, 2), .5), 1.15, (3.4, 2.4), .1, .9)
    sk = s.comp(lambda p, b: [] if over(p, b) else [(1, .28, 1), (3, .28, .95)], .6, 59, 74); g = nrm(amp(plucked(s, n, r, T, roll(sk, r, 4), 'electric', .12, 1.8, 3, 6, .7), 1.1, (260, 4200)), .5); throw = np.zeros(n)
    for b in range(1, s.bars, 2): i = int(s.at(b*4+2.9)*SR); throw[i:i+int(.35*SR)] = 1
    m.add(g+.75*echo(g*throw, s.beat*1.5, .62, 1700, 9), .48, (5.2, 2.6), 1.2, .6); x = melodica(sung(T, r, s.melody(lambda p, k: True, .8), 10, 16, s.bar, 1., .5), n, r)
    if np.abs(x).max() > 0: x = nrm(x, .5); m.add(x+.42*echo(x, s.beat*1.5, .5, 1900, 7), .85, (2.4, 2.4), 1.6, .5)
    q = s.drums(lambda p, b: {} if over(p, b) else dict(kick=[(0, 1.)]+([(2.5, .7)] if b % 2 else []), snare=[(2, .9)], rim=[(3.5, .5)]+([(1.25, .35)] if b % 4 == 3 else []), hat=[(x, .5 if x in (1, 3) else .24) for x in E8]))
    kit_in(m, n, r, T, q, 'rock', (1.05, .85, .9, .8), .5, [(0, .5)], (4, 8, 5), .5); sn = strike(n, r, T, [x for x in q if x[0] == 'snare'][3::4], lambda q, v: Kit.snare(kit3, v), 8, 6)
    if np.abs(sn).max() > 0: m.add(nrm(echo(sn, s.beat*.75, .6, 2100, 8), .3), .21, (4.4, 2.6), 1.5, .4)
    return m.done(.9)


def a12(s, n, r, T):                         # a steel guitar in the open: the thumb from beat to beat, the tune on top, what is left of the chord between
    low = []; taken = {round(b*2)/2 for b, d, m in s.mel}
    for b, d, v, p, k in s.voiced(50, 64):
        q = s.low(s.chord(b), 40); fifth = q+7 if q < 48 else q-5
        low += [s.n(b+j, 1.1, q if j % 2 == 0 else fifth, .52 if j % 2 == 0 else .40) for j in range(int(d))]; low += [s.n(b+j+.5, .9, v[(j*2+1) % len(v)], .26) for j in range(int(d)) if b+j+.5 not in taken]
    x = plucked(s, n, r, T, low, 'steel', .17, 1.15, 0, 8)+1.15*plucked(s, n, r, T, s.melody(lambda p, k: True, .8), 'steel', .13, 1.05, 3, 9, 1.15); x = nrm(fftconvolve(x, body(r, 'steel'))[:n], .5)
    for b in range(3, s.bars, 7):                             # a finger along a wound string
        i = int(T(s.at(b*4-.25))*SR); k = int(.09*SR)
        if i+k < n: x[i:i+k] += bp(r.standard_normal(k), 1500, 4200, 1)*np.hanning(k)*.06
    m = Mix(n/SR, r, .35, 3500, .05, (9., 8., 6.)); m.add(x, 1., (4.5, 3.), 1, .8); return m.done(.15)


if __name__ == '__main__':
    out = sys.argv[1]; os.makedirs(out, exist_ok=True); cap = next((float(a[5:]) for a in sys.argv[2:] if a.startswith('secs=')), 1e9)
    for k in [int(a) for a in sys.argv[2:] if a.isdigit()]:
        t0_ = time.time(); r = np.random.default_rng(97*k+1997); s = Song(k, r); T = Time(r, s.secs, .8, 1. if k not in (7, 8) else 0); n = int(min(cap, T(s.secs)+2.8)*SR); y = globals()[f'a{k}'](s, n, r, T); f = int(1.2*SR)
        if cap > 1e8: y[:, -f:] *= np.linspace(1, 0, f)**2
        write(f'{out}/q{k}.wav', y); print(k, s.t['name'], f'{n/SR:.0f} s in {time.time()-t0_:.0f} s', 'finite' if np.isfinite(y).all() else 'NOT FINITE', flush=True)
