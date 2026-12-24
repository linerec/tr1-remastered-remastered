"""film_score_b.py OUT [names]: the music of the films of the house, the hill, the island and the vote (FILM4) and of the lift, the pieces and the
cargo (FILM3). Two tunes run through all of it: the house's own, a long line that comes home and leaves the last step to the clock in the hall;
and the cafe's four notes D F A E, which rise and do not arrive until the island is seen."""
from film_score import *


# ------------------------------------------------------------------------------------------------- two more players, a clock
def reed(kind, notes, n, r):
    """clarinet: hollow, every second partial nearly missing; oboe: thin at the bottom, two loud places higher up. notes as for brass()."""
    out = np.zeros(n+2*SR); me = r.normal(0, 3)
    for q, (at, ln, m, loud, slur) in enumerate(notes):
        if at*SR >= n: break
        nxt = notes[q+1] if q+1 < len(notes) else None; rel = .04 if nxt is not None and nxt[4] else .10
        N = int((ln+rel+.03)*SR); t = np.arange(N)/SR; f = 440*2**((m-69)/12); hop = 128; M = N//hop+2; tt = np.arange(M)*hop/SR
        vib = (13 if kind == 'oboe' else 4)*ease((t-.3)/.6)*np.sin(TAU*(5.3 if kind == 'oboe' else 4.6)*t+r.uniform(0, 6)); f0 = f*2**((me+vib+wander(r, N, 2.5, 2.)-(16 if not slur else 5)*np.exp(-t/.025))/1200)
        L = loud*(1-np.exp(-tt/(.045 if not slur else .02)))*(1+.16*np.sin(math.pi*np.clip(tt/max(ln, .05), 0, 1))*(ln > .5))*np.where(tt > ln, np.exp(-(tt-ln)/(rel*.4)), 1)*(1+np.interp(tt, t, wander(r, N, 7, .02)))
        k = np.arange(1, int(min(40, 12000/f))+1); fk = k*f
        if kind == 'oboe': a = (.35+1.9*np.exp(-.5*((fk-1150)/420)**2)+.9*np.exp(-.5*((fk-2900)/600)**2))/k**.35; corner = 2300+3600*L
        else: a = np.where(k % 2 == 1, 1., .05+.35*np.clip((f-330)/500, 0, 1)*np.exp(-k/9))/k**.75; corner = 900+3600*L
        A = a[:, None]*db(r.normal(0, 1., len(k)))[:, None]*L[None, :]/(1+(fk[:, None]/corner[None, :])**3)
        y = additive(f0, A, hop, k.astype(float), r.uniform(0, 6.28, len(k)), SR)+bp(r.standard_normal(N), 1200, 6500, 1)*np.interp(t, tt, L)*.022
        i = int(at*SR); e = min(len(out), i+N); y = y*np.minimum(1, t/.002); out[i:e] += y[:e-i]
    return out[:n]


def clock_one(r, v=1.):
    """The clock in the hall strikes one: a coil of steel behind a wooden door, a leather hammer. D."""
    n = int(5*SR); t = np.arange(n)/SR; f = 293.66*np.array([.5, 1., 1.004, 2.01, 2.98, 4.17, 5.43, 6.9])
    y = dying(f, np.array([.35, 1., .5, .42, .30, .15, .10, .05]), np.array([1.5, 1.9, 2.1, 1.1, .7, .4, .25, .15]), r.uniform(0, 6, 8), n, SR); return (y+bp(r.standard_normal(n), 300, 1800, 1)*np.exp(-t/.006)*.5)*v*np.minimum(1, t/.001)


def at_(n, r, notes, make):
    x = np.zeros(n+12*SR)
    for a, *q in notes: i = max(0, int(a*SR)); y = make(r, *q); x[i:i+len(y)] += y
    return x[:n]
def pizz(notes): return [(a, 1.2, m, v, v, 'pizz') for a, m, v in notes]


# ------------------------------------------------------------------------------------------------- the house
HOME = [(1.5, 81), (.5, 78), (1, 76), (1, 74), (1, 71), (1, 74), (1, 79), (.5, 78), (.5, 76), (1, 74), (1, 73), (2, 76)]        # twelve beats of it; the thirteenth is the clock's


def home_arrives(r):                                         # day: a clarinet, three strings and a bass; the clock at 8.50 s
    b = 8.5/12; T = 13.; n = int(T*SR); H = Hall(T, r, 1.5, 3600, .24); t = 0; mel = []
    for i, (l, m) in enumerate(HOME): mel.append((t*b, l*b*.98, m-12, .40+.05*math.sin(i/11*math.pi)-(.08 if i == 11 else 0), i > 0)); t += l
    H.add(reed('clarinet', mel, n, r), .52, 1.1, .40, 'clarinet'); H.add(section('violin', [(0, 3*b, 66, .10, .14, 'long'), (3*b, 3*b, 67, .14, .13, 'long'), (6*b, 3*b, 67, .13, .15, 'long'), (9*b, b, 67, .15, .15, 'long'), (10*b, 2*b, 67, .14, .10, 'long'), (12*b, 3.4, 66, .11, .02, 'long')], n, r, 2), 1.25, 1.1, name='violins')
    H.add(section('viola', [(0, 3*b, 57, .11, .14, 'long'), (3*b, 3*b, 59, .14, .13, 'long'), (6*b, 3*b, 59, .13, .15, 'long'), (9*b, b, 62, .15, .14, 'long'), (10*b, 2*b, 61, .14, .10, 'long'), (12*b, 3.4, 62, .11, .02, 'long')], n, r, 1), 1.0, 1., name='viola')
    H.add(section('cello', [(0, 3*b, 50, .13, .16, 'long'), (3*b, 3*b, 47, .16, .15, 'long'), (6*b, 3*b, 52, .15, .17, 'long'), (9*b, 3*b, 45, .17, .11, 'long'), (12*b, 3.4, 50, .13, .02, 'long')], n, r, 1), 1.15, 1., name='cello')
    H.add(section('bass', pizz([(0, 38, .45), (3*b, 43, .4), (6*b, 40, .4), (9*b, 33, .45)]), n, r, 1), .9, .8, name='bass'); H.add(at_(n, r, [(12*b, .55)], clock_one), .62, 1.6, .56, 'the clock'); return H


def home_arrives_night(r):                                   # night: a piano that is nearly asleep, one low string; it leaves out what one knows already
    b = .944; T = 13.; n = int(T*SR); H = Hall(T, r, 1.8, 2600, .30); line_ = [(0, 1.5, 81, .30), (1.5, .5, 78, .22), (2, 1, 76, .26), (3, 1, 79, .28), (4, .5, 78, .22), (4.5, .5, 76, .22), (5, 1, 74, .26), (6, 1, 73, .24), (7, 2, 76, .24)]
    under = [(0, 3, 50, .20), (.04, 3, 57, .16), (3, 2, 52, .18), (3.03, 2, 59, .15), (5, 1, 47, .16), (6, 3, 45, .18), (6.03, 3, 55, .14)]
    H.add(lp(at_(n, r, [(a*b, m, l*b+.9, v) for a, l, m, v in line_+under], lambda r, m, l, v: piano(r, m, l, v, .05)), 4200, 1), 1., 1.2, .46, 'piano')
    H.add(section('cello', [(0, 3*b, 38, .06, .12, 'long'), (3*b, 3*b, 40, .12, .12, 'long'), (6*b, 3*b, 33+12, .12, .08, 'long'), (9*b, 3.4, 38, .10, .02, 'long')], n, r, 1, .8), .8, 1.1, name='low string'); H.add(at_(n, r, [(9*b, .42)], clock_one), .5, 1.6, .56, 'the clock'); return H


def home_arrives_wet(r):                                     # rain: the same line plucked, one drop beside the other
    b = 8.5/12; T = 13.; n = int(T*SR); H = Hall(T, r, 1.5, 3600, .26); t = 0; top = []
    for l, m in HOME: top.append((t*b+r.normal(0, .012), m-12, .52, 2.2)); t += l
    drops = [(k*b*.5+r.normal(0, .02), c[k % 3], .20+.06*(k % 3 == 0), 1.6) for bar, c in enumerate(((62, 66, 69), (59, 62, 67), (59, 64, 67), (61, 64, 67))) for k in range(bar*6, bar*6+6)]
    H.add(at_(n, r, top+[(12*b, 62, .3, 3.), (12*b+.03, 66, .22, 3.)], lambda r, m, v, l: harp(r, m, v, l)), 1., 1., .42, 'harp'); H.add(at_(n, r, drops, lambda r, m, v, l: pluck(r, m, l, v, 'nylon', .12)), 1.0, 1.2, .6, 'guitar')
    H.add(section('bass', pizz([(0, 38, .5), (3*b, 43, .42), (6*b, 40, .42), (9*b, 45, .45), (12*b, 38, .3)]), n, r, 1), .9, .8, name='bass'); H.add(section('viola', [(6*b, 3*b, 59, .03, .09, 'long'), (9*b, 3*b, 61, .09, .07, 'long'), (12*b, 3., 62, .07, .02, 'long')], n, r, 1), .6, 1.2, name='viola')
    H.add(at_(n, r, [(12*b, .5)], clock_one), .5, 1.6, .56, 'the clock'); return H


QUAY = [  # beat of three: melody, then bass and inner voices of each bar
    ('D', [(1.5, 81), (.5, 78), (1, 76)]), ('G', [(1, 74), (1, 71), (1, 74)]), ('D/', [(2, 69), (1, 66)]), ('A', [(3, 64)]), ('D', [(1.5, 81), (.5, 78), (1, 76)]), ('Bm', [(1, 74), (1, 78), (1, 83)]), ('G', [(2, 81), (1, 79)]), ('A7', [(3, 76)]),
    ('F#m', [(1, 73), (1, 78), (1, 81)]), ('Bm', [(2, 83), (1, 78)]), ('G', [(1, 79), (1, 78), (1, 76)]), ('A7', [(2, 76), (1, 0)]), ('D', [(1.5, 81), (.5, 78), (1, 76)]), ('G', [(1, 74), (1, 71), (1, 74)]), ('Em', [(1, 79), (.5, 78), (.5, 76), (1, 74)]), ('A7', [(1, 73), (2, 76)]), ('D', [(3, 74)]), ('D', [(3, 0)])]
LAID = {'D': (38, 57, 62, 66), 'D/': (42, 57, 62, 66), 'G': (43, 55, 59, 62), 'A': (45, 57, 61, 64), 'A7': (45, 55, 61, 64), 'Bm': (47, 54, 59, 62), 'F#m': (42, 54, 57, 61), 'Em': (40, 55, 59, 64)}


def home_quay(r):                                            # 45 s, before sunrise: the tune whole, and this time it takes the last step itself
    b = .745; bar = 3*b; lead = 3.2; T = 48.; n = int(T*SR); H = Hall(T, r, 1.9, 3400, .28); cl, vl, va, vc, bs, hp_ = [], [], [], [], [], []
    for k, (c, mel) in enumerate(QUAY):
        a, L = lead+k*bar, LAID[c]; g = .26+.10*math.sin(min(1, k/15)*math.pi*.8)+(.06 if 12 <= k < 17 else 0); t = a
        for l, m in mel:
            if m and (k < 8 or k >= 12): cl.append((t, l*b*.98, m-12, g+.14, bool(cl) and abs(cl[-1][0]+cl[-1][1]-t) < .05))
            if m and k >= 8: vl.append((t, l*b, m, g*.9, g*.9, 'long'))
            t += l*b
        long_ = bar*(1 if k < 17 else 2); va.append((a, long_, L[2], g*.55, g*.5, 'long')); va.append((a, long_, L[1], g*.5, g*.45, 'long')); vc.append((a, long_, L[0]+(12 if L[0] < 43 else 0), g*.7, g*.6, 'long')); bs.append((a, L[0]-(12 if L[0] >= 45 else 0), .34+.2*g))
        if k < 8: vl.append((a, bar, L[3], g*.45, g*.45, 'long'))
        if 4 <= k < 17: hp_ += [(a+j*b*.5, L[1+j % 3]+(12 if j > 2 else 0), .16, 1.5) for j in range(1, 6)]
    vc = [(0, lead, 50, .03, .15, 'long')]+vc; va = [(1., lead-1, 57, .02, .10, 'long')]+va
    H.add(reed('clarinet', cl, n, r), .55, 1.1, .40, 'clarinet'); H.add(section('violin', vl, n, r, 4), .85, 1.1, name='violins'); H.add(section('viola', va, n, r, 3), .75, 1., name='violas'); H.add(section('cello', vc, n, r, 3), .85, 1., name='celli'); H.add(section('bass', pizz(bs), n, r, 2), .9, .8, name='bass')
    H.add(at_(n, r, hp_, lambda r, m, v, l: harp(r, m, v, l)), .5, 1.3, .66, 'harp'); return H


# ------------------------------------------------------------------------------------------------- the hill, the island, the vote
def hill_wakes(r):                                           # 8.6 s, no brass: what one hears before one knows that it breathes
    T = 11.; n = int(T*SR); H = Hall(T, r, 3., 2600, .44); H.add(section('bass', [(0, 1.7, 26, .08, .34, 'long'), (1.7, 1.1, 27, .5, .3, 'trem'), (2.85, 5.0, 25, .45, .2, 'long'), (7.9, 2., 26, .16, .04, 'long')], n, r, 4), 1., 1., name='basses')
    H.add(section('cello', [(.4, 1.3, 38, .04, .34, 'trem'), (2.85, 5., 37, .4, .16, 'long'), (2.85, 5., 44, .32, .12, 'long')], n, r, 5), .9, 1., name='celli'); H.add(section('violin', [(3.0, 4.6, 80, .04, .22, 'trem'), (3.0, 4.6, 85, .03, .2, 'trem'), (4.4, 3.2, 87, .03, .18, 'trem')], n, r, 8), .85, 1.3, name='violins')
    H.add(at_(n, r, [(1.7, .9, 32), (2.85, 1.1, 34)], drum), .7, 1.2, .55, 'drum'); H.add(at_(n, r, [(3.0+.055*k, m, .3, 3.) for k, m in enumerate((61, 68, 73, 75, 80, 85, 87, 92))], lambda r, m, v, l: harp(r, m, v, l)), .5, 1.6, .64, 'harp'); return H


def driven(r, T, e8, groups, roots, lead, stop, themes, heavy=1., tops=(), wet=.26):
    """Strings off the bow in groups of eighths, a drum under them, low brass on the groups, the four notes in the horns; stops at `stop` with a blow, or in the air (heavy 0)."""
    n = int(T*SR); H = Hall(T, r, 1.9, 3800, wet); size = sum(groups); bar = size*e8; starts = [sum(groups[:i]) for i in range(len(groups))]; low, mid, high, tr, dr, tm = [], [], [], [], [], []; b = 0
    while lead+b*bar < stop-.02:
        a = lead+b*bar; R = roots[b % len(roots)]; g = min(1., .5+.045*b)
        for k in range(size):
            if a+k*e8 >= stop-.02: break
            s = k in starts; up = (0, 0, 12, 7, 0, 10, 12, 3)[k % 8]; v = g*(1. if s else .66); low.append((a+k*e8, e8*.8, R-12+(up if up in (0, 12) else 0), v, v, 'short')); mid.append((a+k*e8, e8*.8, R+up, v*.9, v*.9, 'short'))
            if b >= 2 and b % 4 != 3: high.append((a+k*e8, e8*.75, R+24+(0, 3, 7, 3, 2, 3, 7, 10)[(k+b) % 8], v*.7, v*.7, 'short'))
            if s: dr.append((a+k*e8, (.9 if k == 0 else .6)*g, 50)); (b >= 1) and tr.append((a+k*e8, e8*.9, R+12, .45*g+.12, False))
            if b >= 4 and not s and k % 2: tm.append((a+k*e8, R if R < 46 else R-12, .5*g))
        b += 1
    for nm, notes, p, gain, w in (('basses', low, 3, 1.7, .6), ('celli', mid, 5, 1.5, .7), ('violins', high, 7, .9, .9)): H.add(section({'basses': 'bass', 'celli': 'cello', 'violins': 'violin'}[nm], notes, n, r, p), gain, w, name=nm)
    H.add(horns(tr, n, r, 2, 'trombone', .008), .52, .9, .66, 'low brass'); H.add(horns(themes, n, r, 3), .75, 1.1, .34, 'horns')
    if tops: H.add(section('violin', list(tops), n, r, 8), .9, 1.2, name='high violins')
    if heavy: dr.append((stop, 2.*heavy, 44)); H.add(section('bass', [(stop, .45, 26, 1., .6, 'long')], n, r, 3)+section('cello', [(stop, .45, 38, 1., .6, 'long')], n, r, 5), 4.5*heavy, 1.2, name='the blow')
    H.add(at_(n, r, dr, drum), .8, .9, .6, 'drum'); tm and H.add(at_(n, r, tm, timp), .5, 1., .7, 'timpani'); return H


def rise(at, beats, e, notes=(62, 65, 69, 76), v=.7): return line([(l*e, m, v*(1+.06*i)) for i, (l, m) in enumerate(zip(beats, notes))], at)


def end_run(r):                                              # 36.9 s, twenty-five bars: over the beach, through the water, up the side; it stops dead where the calm begins
    e = .1845; u = 2*e; bar = 8*e; th = rise(4*bar, (3, 3, 6, 8), u)+rise(9*bar, (3, 3, 6, 8), u, (62, 65, 69, 77), .75)+rise(14*bar, (4, 4, 8, 6), u, (57, 60, 64, 71), .6)+rise(36.9-21*u, (3, 3, 6, 9), u, (62, 65, 69, 76), .9)
    return driven(r, 42., e, (4, 4), (38, 38, 41, 43, 38, 38, 46, 45), .0, 36.9, th, 1., [(22.1, 4.4, 86, .06, .28, 'trem'), (26.5, 5, 88, .2, .34, 'trem'), (31.4, 5.4, 89, .3, .5, 'trem')])


def third_vote(r):                                           # 105 s, hardly there: a fifth that nobody lets go of, a drum of skin like a slow heart. With "Eleven drafts" a third is tried; it is taken away when hers is (63.75 s)
    T = 106.; n = int(T*SR); H = Hall(T, r, 2.6, 2400, .34); lo, hi = [], []
    for k in range(9): a = k*12.; v = .15+.03*math.sin(k*1.1); w = .02 if k == 8 else v; z = 8.6 if k == 8 else 12.6; lo.append((a, z, 38, v, w, 'long')); hi.append((a+.4, z-.2, 45, v*.8, w*.8, 'long'))
    H.add(section('bass', [(a, l, m-12, x, y, h) for a, l, m, x, y, h in lo], n, r, 2, .7), .9, 1., name='low D'); H.add(section('cello', lo+hi, n, r, 3, .7), .8, 1., name='the fifth'); H.add(section('viola', [(48.7, 8., 53, .02, .10, 'long'), (56.5, 7.2, 53, .10, .09, 'long'), (80.4, 12., 46, .02, .15, 'long')], n, r, 3, .7), .7, 1.2, name='the third')
    beats = []; a = 3.                                       # the vote falls at 78.95 s, the lever at 84.55
    while a < 97:
        if abs(a-78.95) > 2 and abs(a-84.55) > 2: beats += [(a, .30+.10*(a > 60), False), (a+.62, .16, False)]
        a += 6.1-.02*a
    H.add(at_(n, r, beats+[(63.75, .5, False), (78.95, .85, False), (84.55, .6, False)], frame), 1.6, 1.4, .56, 'skin'); return H


# ------------------------------------------------------------------------------------------------- the lift
def going_up(r):                                             # 17 s in six eighths, from the snap to the hand that lets go: it stops in the air, on the note that does not arrive
    e = .165; th = rise(3.0, (3, 3, 6, 9), e*1.0)+rise(7.0, (3, 3, 6, 9), e, (65, 69, 72, 79), .8)+rise(11., (3, 3, 6, 6), e, (69, 72, 76, 81), .85)+line([(3*e, 74, .8), (3*e, 77, .85), (3*e, 81, .9), (2.6, 88, .9)], 14.2)
    return driven(r, 21., e, (3, 3), (38, 38, 36, 36, 34, 34, 33, 45), 0., 16.9, [(a, l, m if m < 80 else m-12, v, s) for a, l, m, v, s in th], 0., [(9, 4, 86, .06, .24, 'trem'), (13, 3.9, 88, .2, .5, 'trem')], .3)


def still(r):                                                # one low note under the reading; it may be cut anywhere. 40 s
    T = 42.; n = int(T*SR); H = Hall(T, r, 2.4, 2200, .30); H.add(section('cello', [(0, 13, 38, .07, .13, 'long'), (12.6, 13.4, 38, .12, .13, 'long'), (25.6, 14, 38, .12, .09, 'long')], n, r, 3, .6), .9, 1.1, name='the note'); H.add(section('bass', [(0, 20, 26, .06, .10, 'long'), (19.6, 20, 26, .10, .08, 'long')], n, r, 2, .6), .9, 1., name='under it'); return H


def folly_dawn(r):                                           # 22 s: a drone, one oboe, the four notes, twice, and the second time it thinks better of it
    T = 25.; n = int(T*SR); H = Hall(T, r, 2.8, 3000, .40); H.add(section('cello', [(0, 22, 38, .10, .12, 'long'), (.5, 21.5, 45, .08, .10, 'long')], n, r, 4, .7), 3.0, 1.1, name='drone')
    H.add(reed('oboe', line([(1.6, 62, .34), (1.2, 65, .38), (1.4, 69, .42), (3.4, 76, .40), (.5, 0, 0), (.6, 74, .34), (.6, 72, .34), (2.4, 69, .36), (1.0, 0, 0), (1.2, 65, .34), (1.2, 69, .36), (.8, 67, .32), (.8, 65, .32), (3.6, 64, .32)], 1.6), n, r), .55, 1.4, .44, 'oboe'); return H


# ------------------------------------------------------------------------------------------------- what the pieces remember
def remember(r):                                             # 44 s, the four notes upside down: D B G C. A frame drum, low brass, strings where voices would be; from 26 s it falls, and breaks off at the canyon
    T = 48.; n = int(T*SR); H = Hall(T, r, 3., 2900, .38); inv = (62, 59, 55, 60)
    low = [(1.4, 5.6, 38, .14, .3, 'long'), (7, 5.6, 35, .28, .34, 'long'), (12.6, 5.6, 31, .32, .4, 'long'), (18.2, 7.8, 36, .4, .55, 'long'), (26, 5.6, 37, .55, .6, 'long'), (31.6, 5.6, 38, .55, .7, 'long'), (37.2, 5.6, 26, .7, .3, 'long')]
    H.add(section('bass', [(a, l, m-(12 if m > 36 else 0), x, y, h) for a, l, m, x, y, h in low], n, r, 4)+section('cello', low+[(a, l, m+7, x*.8, y*.8, h) for a, l, m, x, y, h in low], n, r, 5), .9, 1., name='low strings')
    H.add(horns(line([(2.8, m, .40+.05*i) for i, m in enumerate(inv)], 7.)+line([(1.4, m-12, .62) for m in inv]+[(1.4, m-13, .66) for m in inv], 26.), n, r, 2, 'trombone')+.7*horns(line([(5.6, m, .5) for m in (38, 35)], 26.), n, r, 1, 'tuba'), .5, 1.2, .64, 'low brass')
    H.add(section('violin', [(9.8, 5.6, 86, .02, .16, 'long'), (15.4, 5.6, 83, .14, .18, 'long'), (21, 5, 79, .16, .24, 'long'), (26, 4, 85, .2, .32, 'trem'), (30, 4, 88, .28, .4, 'trem'), (34, 3.2, 91, .36, .5, 'trem')], n, r, 8, .8), .8, 1.4, name='high strings')
    b = [(1.4, .5, False), (4.2, .35, False), (7, .55, False), (9.8, .4, False), (11.2, .3, True), (12.6, .6, False), (15.4, .45, False), (16.8, .35, True), (18.2, .65, False), (21, .6, False), (22.4, .45, True), (23.8, .6, False), (25.2, .55, False)]; b += [(26+.7*k, .55+.02*k, k % 4 == 3) for k in range(16)]
    H.add(at_(n, r, b, frame), 1.4, 1.2, .56, 'frame drum'); H.add(at_(n, r, [(18.2, .7, 38), (26, 1., 40), (31.6, 1.1, 40), (37.2, 1.5, 36)], drum), .8, 1.2, .5, 'drum'); return H


# ------------------------------------------------------------------------------------------------- one item of cargo
def chase(r):                                                # 40 s in seven eighths, from the kick to the arch
    e = .172; th = rise(5, (4, 3, 7, 10), e)+rise(12, (4, 3, 7, 10), e, (62, 65, 69, 77))+rise(20, (4, 3, 7, 10), e, (65, 69, 72, 79), .78)+rise(29, (4, 3, 7, 14), e, (62, 65, 69, 76), .9)
    return driven(r, 44., e, (2, 2, 3), (38, 38, 38, 41, 36, 36, 38, 34), 0., 40., th, .7)


def chase_bay(r):                                            # 25.7 s, twenty-two bars: the sea is seen and it opens out, the same four notes twice as slow over it; it breaks off
    e = 25.7/154; bar = 7*e; th = rise(3*bar, (7, 7, 14, 21), e, (57, 62, 69, 76), .7)+rise(10*bar, (7, 7, 14, 28), e, (62, 65, 69, 76), .88)
    return driven(r, 29., e, (2, 2, 3), (34, 34, 41, 41, 36, 36, 38, 38), 0., 25.7, [(a, l, m if m < 74 else m-12, v, s) for a, l, m, v, s in th], 0., [(3*bar, 8.1, 81, .1, .3, 'long'), (10*bar, 9.3, 84, .26, .4, 'long'), (10*bar, 9.3, 77, .2, .34, 'long'), (18*bar, 4.6, 86, .36, .44, 'long')], .32)


def asleep(r):                                               # 5.5 s, two clarinets rock her; at 3.3 the anchor falls: the lower one stops in the middle of its bar, the upper one stays on a note that asks
    T = 9.; n = int(T*SR); H = Hall(T, r, 1.7, 2600, .28); b = .66; H.add(reed('clarinet', line([(2*b, 62, .28), (b, 65, .30), (2*b, 69, .32), (2.5, 64, .22)], 0), n, r), .8, 1.1, .40, 'first')
    H.add(reed('clarinet', line([(3*b, 50, .22), (2*b, 53, .22)], 0), n, r), .8, 1., .58, 'second'); return H


def island(r):                                               # 17 s: the four notes arrive for the first time, D F A D, and on the last (7.4 s) she dives; under that D lies a B flat
    T = 19.; n = int(T*SR); H = Hall(T, r, 3., 2900, .40); H.add(horns(line([(1.75, 62, .44), (1.75, 65, .48), (2.3, 69, .54), (6.4, 74, .50)], 1.6), n, r, 3), .9, 1.2, .36, 'horns')
    H.add(section('cello', [(0, 7.4, 45, .10, .26, 'long'), (0, 7.4, 50, .08, .22, 'long'), (7.4, 9., 46, .36, .10, 'long'), (7.4, 9., 53, .3, .08, 'long')], n, r, 5), .9, 1., name='celli'); H.add(section('bass', [(0, 7.4, 38, .10, .26, 'long'), (7.4, 9.2, 34, .42, .10, 'long')], n, r, 4), .9, .9, name='basses')
    H.add(section('violin', [(7.4, 8.4, 81, .16, .05, 'long'), (7.4, 8.4, 77, .16, .05, 'long')], n, r, 7), .75, 1.3, name='violins'); H.add(at_(n, r, [(7.4, 1., 34)], drum), .7, 1.2, .55, 'drum'); return H


SCORE_B = {f.__name__: f for f in (home_arrives, home_arrives_night, home_arrives_wet, home_quay, hill_wakes, end_run, third_vote, going_up, still, folly_dawn, remember, chase, chase_bay, asleep, island)}
if __name__ == '__main__':
    main(SCORE_B)
