"""film_score.py OUT [names]: the films' own music, written to the seconds of their scripts. D is the note all of it goes home to; the four notes
D F A E are the cafe's (cinema_score.py), and the horn has them when she goes in."""
from orchestra import *


def horns(notes, n, r, many=2, kind='horn', loose=.014): return sum(brass(kind, [(a+r.normal(.01, loose), l, m, v*r.lognormal(0, .04), s) for a, l, m, v, s in notes], n, r) for _ in range(many))/many**.6


def peak_climb(r):                                           # 13.6 s, wide: the lens goes along with two small figures. One line, a low D that does not move
    T = 15.5; n = int(T*SR); H = Hall(T, r, 2.8, 3400, .40)
    H.add(section('bass', [(0, 13.4, 26, .20, .34, 'long')], n, r, 3), .9, .7, name='basses'); H.add(section('cello', [(0, 6.6, 38, .16, .30, 'long'), (0, 6.6, 45, .10, .22, 'long'), (6.6, 7.0, 38, .30, .40, 'long'), (6.6, 3.5, 46, .24, .28, 'long'), (10.1, 3.5, 43, .28, .34, 'long')], n, r, 5), .9, .8, name='celli')
    H.add(section('violin', [(1.2, 5.4, 81, .05, .13, 'trem'), (1.2, 5.4, 76, .05, .12, 'trem'), (6.6, 3.5, 82, .12, .16, 'trem'), (6.6, 3.5, 77, .12, .16, 'trem'), (10.1, 3.4, 81, .16, .20, 'trem'), (10.1, 3.4, 79, .16, .20, 'trem')], n, r, 7), .8, 1.2, name='violins')
    tune = line([(1.5, 57, .34), (.75, 62, .40), (2.25, 64, .46), (.75, 65, .46), (.75, 64, .42), (1.5, 60, .40), (1.5, 62, .50), (.75, 65, .54), (2.6, 69, .60)], 1.9)
    H.add(horns(tune, n, r, 2), .95, 1.2, .36, 'horn'); H.add(section('viola', [(6.6, 3.5, 62, .16, .24, 'long'), (6.6, 3.5, 65, .14, .22, 'long'), (10.1, 3.5, 62, .22, .28, 'long'), (10.1, 3.5, 67, .20, .26, 'long')], n, r, 4), .8, 1., name='violas')
    x = np.zeros(n)
    for a, v in ((1.8, .4), (6.55, .62), (10.05, .5)): i = int(a*SR); y = drum(r, v); e = min(n, i+len(y)); x[i:e] += y[:e-i]
    H.add(x, .5, 1.2, .62, 'drum'); return H


def peak_wolves(r):                                          # seven to the bar, driven. 11.6 s after it began the last one falls: a blow, and what is left is one note
    e8 = .181; bar = 7*e8; bars = 9; hit_ = 11.59; T = 16.5; n = int(T*SR); H = Hall(T, r, 2.0, 3800, .28); t0 = hit_-bars*bar; low, mid, high, tr, tm, dr = [], [], [], [], [], []
    roots = [38, 38, 39, 38, 36, 36, 39, 40, 41]
    for b in range(bars):
        a = t0+b*bar; R = roots[b]; g = .55+.05*b
        for k, (up, v) in enumerate(((0, 1), (0, .6), (12, .75), (0, .9), (7, .6), (0, .85), (1, .75))): low.append((a+k*e8, e8*.8, R-12+up, g*v, g*v, 'short')); mid.append((a+k*e8, e8*.8, R+up, g*v*.9, g*v*.9, 'short'))
        if b >= 2:
            top = [62, 63, 62, 65, 63, 62, 60][(b*2) % 7]
            for k, d in enumerate((0, 1, 0, 3, 1, 0, -2)): high.append((a+k*e8, e8*.75, top+d+(12 if b >= 6 else 0), g*.8*(1.1 if k in (0, 3, 5) else .75), .3, 'short'))
        for k in ((0, 3, 5) if b % 2 else (0, 5)): tr.append((a+k*e8, e8*(1.4 if k == 5 else .9), R+12, min(1., .55+.05*b), False))
        for k in (0, 3, 5): dr.append((a+k*e8, .95 if k == 0 else .62))
        if b >= 4: tm += [(a+k*e8, 38 if b % 2 else 41, .45+.05*b) for k in (0, 2, 3, 5, 6)]
    for i, m in enumerate((74, 75, 77)): high.append((t0+(6+i)*bar, bar*.96, m+12, .30+.12*i, .42+.14*i, 'trem'))
    H.add(section('bass', low, n, r, 3), 1.7, .6, name='basses'); H.add(section('cello', mid, n, r, 5), 1.5, .7, name='celli'); H.add(section('viola', [(a, l, m-0, v0*.8, v1, h) for a, l, m, v0, v1, h in high if h == 'short'], n, r, 4), .9, .8, name='violas')
    H.add(section('violin', high, n, r, 7), .85, .9, name='violins'); H.add(horns(tr, n, r, 2, 'trombone', .008)+.7*horns([(a, l, m-12, v, s) for a, l, m, v, s in tr], n, r, 1, 'tuba', .01), .46, .9, .66, 'low brass')
    call = [(t0+bar*3, bar*1.9, 57, .62, False), (t0+bar*5, bar*.9, 60, .66, False), (t0+bar*6, bar*1.9, 63, .78, True), (t0+bar*8, bar*.95, 65, .92, True)]; H.add(horns(call, n, r, 3), .8, 1.1, .34, 'horns')
    x = np.zeros(n+4*SR); w = np.zeros(n+4*SR)
    for a, v in dr+[(hit_, 2.0)]: i = int(a*SR); y = drum(r, v, 52); x[i:i+len(y)] += y
    for a, m, v in tm+[(hit_, 38, 1.9)]: i = int(a*SR); y = timp(r, m, v); w[i:i+len(y)] += y
    H.add(x[:n], .85, .9, .6, 'drum'); H.add(w[:n], .62, 1., .7, 'timpani')
    H.add(section('bass', [(hit_, .5, 26, 1., .7, 'long')], n, r, 3)+section('cello', [(hit_, .5, 38, 1., .7, 'long'), (hit_, .5, 39, .8, .5, 'long')], n, r, 5), 2.6, 1.2, name='the blow'); H.add(section('violin', [(hit_-.05, T-hit_, 81, .34, .20, 'long')], n, r, 8, .8), .8, 1.3, name='the note'); return H


def peak_still(r):                                           # the note that is left, over four grey heaps; it thins out while she walks to him and kneels, and when her hand is on his neck (5.15 s) there is nothing
    T = 8.; n = int(T*SR); H = Hall(T, r, 2.0, 3000, .36); H.add(section('violin', [(0, 4.4, 81, .20, .02, 'long')], n, r, 8, .8), .8, 1.3, name='the note')
    H.add(section('viola', [(1.3, 3.0, 65, .03, .02, 'long')], n, r, 4, .8), .7, 1.2, name='under it')
    x = np.zeros(n+6*SR)
    for a, m, v in ((1.6, 76, .22), (3.4, 72, .14)): i = int(a*SR); y = harp(r, m, v); x[i:i+len(y)] += y
    x[:n] *= np.clip((5.25-np.arange(n)/SR)/1.2, 0, 1); H.add(x[:n], .30, 1.2, .7, 'harp'); return H


def peak_relief(r):                                          # he speaks: D, at last, and warm. Seven seconds, and out of the way of what they say
    T = 9.; n = int(T*SR); H = Hall(T, r, 2.6, 3400, .36)
    H.add(section('bass', [(0, 6.4, 38, .26, .10, 'long')], n, r, 3), .8, .8, name='basses'); H.add(section('cello', [(0, 6.4, 45, .28, .10, 'long'), (0, 6.4, 50, .26, .10, 'long')], n, r, 5), .8, 1., name='celli'); H.add(section('viola', [(.05, 6.2, 54, .28, .10, 'long'), (.05, 6.2, 57, .24, .08, 'long')], n, r, 4), .8, 1., name='violas')
    H.add(section('violin', [(0, 1.9, 81, .24, .22, 'long'), (1.8, 4.6, 78, .24, .08, 'long')], n, r, 7, .9), .7, 1.2, name='the note comes down'); H.add(brass('flugel', line([(.9, 62, .30), (.6, 66, .34), (2.6, 69, .30)], 1.5), n, r), .5, 1.3, .4, 'flugelhorn')
    x = np.zeros(n+6*SR)
    for k, m in enumerate((50, 57, 62, 66, 69, 74)): i = int((.02+.085*k)*SR); y = harp(r, m, .5-.04*k, 3.); x[i:i+len(y)] += y
    H.add(x[:n], .34, 1.3, .7, 'harp'); return H


def peak_doors(r):                                           # she goes in: the cafe's four notes in the horn, and the last one is held and let go before she thinks (6.5 s). The doors have the rest to themselves
    T = 9.; n = int(T*SR); H = Hall(T, r, 1.9, 3000, .38)
    H.add(section('bass', [(0, 3.1, 26, .16, .30, 'long'), (3.0, 2.9, 26, .30, .05, 'long')], n, r, 3), .9, .8, name='basses'); H.add(section('cello', [(0, 3.1, 45, .14, .24, 'long'), (0, 3.1, 50, .12, .22, 'long'), (3.0, 2.8, 45, .24, .04, 'long'), (3.0, 2.8, 52, .22, .04, 'long')], n, r, 5), .85, 1., name='celli')
    H.add(section('violin', [(1.5, 2.2, 74, .04, .15, 'trem'), (3.5, 2.2, 76, .15, .02, 'long')], n, r, 7), .7, 1.2, name='violins'); H.add(horns(line([(1.15, 62, .40), (1.1, 65, .46), (1.1, 69, .52), (2.2, 64, .36)], .35), n, r, 2), .95, 1.1, .36, 'horns')
    return H


def prologue_dawn(r):                                        # a held note, thin; now and then something low is plucked. 24 s, ends by itself
    T = 26.; n = int(T*SR); H = Hall(T, r, 3.2, 2800, .46); H.add(section('violin', [(0, 23.5, 86, .03, .12, 'long')], n, r, 5, .7), .7, 1.4, name='the note'); H.add(section('viola', [(9, 14.5, 74, .02, .09, 'trem')], n, r, 4, .7), .6, 1.3, name='shiver')
    H.add(section('bass', [(a, 2.6, m, v, v, 'pizz') for a, m, v in ((3.2, 26, .7), (7.9, 33, .55), (12.1, 26, .7), (13.4, 27, .5), (17.6, 26, .75), (21.2, 33, .5))], n, r, 3), 1.5, 1.1, name='plucked'); return H


def prologue_light(r):                                       # after the wave: very low, something wakes, and it presses upwards with the light. At 11.0 s it is as strong as it gets, and there the script cuts it off
    T = 13.; n = int(T*SR); H = Hall(T, r, 2.8, 2600, .40)
    H.add(section('bass', [(0, 4.6, 26, .10, .26, 'long'), (4.4, 3.4, 25, .26, .36, 'long'), (7.6, 1.8, 27, .36, .50, 'long'), (9.3, 3.3, 28, .50, .85, 'long')], n, r, 4), 1., .9, name='basses')
    H.add(section('cello', [(2.2, 2.4, 38, .06, .18, 'long'), (4.4, 3.4, 40, .20, .34, 'long'), (7.6, 1.8, 39, .32, .46, 'long'), (7.6, 1.8, 46, .28, .42, 'long'), (9.3, 3.3, 40, .46, .80, 'long'), (9.3, 3.3, 47, .42, .76, 'long')], n, r, 5), .9, 1., name='celli')
    H.add(brass('tuba', line([(2.6, 38, .28), (.5, 0, 0), (1.6, 39, .38), (3.2, 40, .62)], 4.6), n, r)+.8*brass('trombone', line([(1.6, 45, .30), (1.6, 51, .38), (3.2, 52, .66)], 6.1), n, r), .7, 1.2, .64, 'low brass')
    H.add(section('violin', [(5.6, 7.0, 73, .02, .34, 'trem'), (7.6, 5.0, 79, .05, .40, 'trem'), (9.3, 3.3, 80, .08, .42, 'trem')], n, r, 7), .75, 1.2, name='violins'); x = np.zeros(n+4*SR)
    for a, v in ((.1, .45), (2.6, .42), (4.4, .55), (6.1, .5), (7.6, .75), (8.7, .65), (9.5, .75), (10.1, .8), (10.5, .85), (10.8, .95)): i = int(a*SR); y = drum(r, v, 34); x[i:i+len(y)] += y
    H.add(x[:n], .36, 1.2, .55, 'drum'); return H


def silk(r, m, ln, v, slide=0., shake=0.):
    """One string of a long box, stopped by a fingertip: it is plucked, and then the finger goes on speaking. slide: semitones it comes from; shake: a slow wide vibrato."""
    y = pluck(r, m, ln, v, 'nylon', .09, 1.9); n = len(y); t = np.arange(n)/SR; c = -slide*np.exp(-t/.11)
    if shake: c = c+shake*ease((t-.35)/.5)*np.sin(TAU*4.3*t)
    p = np.cumsum(2**(c/12)); p = p*(n-1)/max(p[-1], n-1); y = np.interp(p, np.arange(n), y)         # the note bends with the finger
    box = dying(np.array([88., 141, 207, 318, 466, 720, 1130]), np.array([1., .8, .7, .5, .4, .3, .2])*.02, np.array([.08, .06, .05, .035, .02, .012, .008]), np.zeros(7), int(.3*SR), SR); box[0] += 1
    y = fftconvolve(y, box)[:n]; k = int(.02*SR); y[:k] += bp(r.standard_normal(k), 900, 4200, 1)*np.hanning(k)*.05*v; return y


def frame(r, v, edge=False):
    """A frame drum: a hand in the middle, or fingers at its edge."""
    n = int(1.6*SR); t = np.arange(n)/SR
    if edge: return dying(np.array([196., 311, 402, 587, 760]), np.array([.5, 1., .8, .5, .3]), np.array([.07, .06, .05, .03, .02]), r.uniform(0, 6, 5), n, SR)*v*.5+bp(r.standard_normal(n), 1500, 6000, 1)*np.exp(-t/.008)*.35*v
    return (dying(np.array([71., 113, 152, 163, 208]), np.array([1., .55, .35, .3, .2]), np.array([.38, .2, .14, .12, .09]), r.uniform(0, 6, 5), n, SR)+lp(r.standard_normal(n), 700, 1)*np.exp(-t/.016)*1.1)*v


def one_man(r, T, notes, beats, wet=.30, rt=1.9):
    """notes: (s, midi, length, loud, slide, shake); beats: (s, loud, at the edge). He is not in a hurry, and he is alone in the room."""
    n = int(T*SR); H = Hall(T, r, rt, 3000, wet); x, d = np.zeros(n+8*SR), np.zeros(n+3*SR)
    for a, m, ln, v, sl, sh in notes: i = int((a+r.normal(0, .018))*SR); i = max(0, i); y = silk(r, m, ln, v, sl, sh); x[i:i+len(y)] += y
    for a, v, e in beats: i = max(0, int((a+r.normal(0, .012))*SR)); y = frame(r, v, e); d[i:i+len(y)] += y
    H.add(x[:n], 1., 1., .46, 'string'); H.add(d[:n], 2.4, 1.2, .6, 'drum'); return H


def ancient_plain(r):                                        # 20 s, the plain at sundown: D, with the F a little late and the C under it. A hand on the drum where the bows are drawn
    return one_man(r, 23., [(.6, 38, 4, .75, 0, .10), (2.3, 45, 3, .5, 0, 0), (3.4, 53, 2.6, .55, 1., .16), (5.6, 50, 3, .55, 0, .12), (7.2, 48, 2, .45, 0, 0), (8.0, 45, 3.6, .6, 2., .14), (10.6, 38, 4, .8, 0, 0), (11.4, 50, 2, .5, 0, 0), (12.1, 55, 1.6, .55, 0, 0), (12.9, 57, 3, .65, 2., .2),
                            (15.0, 53, 1.2, .55, 0, 0), (15.7, 50, 1.2, .5, 0, 0), (16.4, 48, 3, .6, 0, .16), (18.4, 38, 5, .8, 0, .08)], [(4.0, .4, True), (8.9, .5, False), (11.0, .55, False), (12.5, .4, True), (13.0, .45, True), (15.0, .7, False), (18.4, .8, False)])


def ancient_wall(r):                                         # 45 s, night on the Wall and the room without a window: the same few notes, further apart, and lower at the end
    a = [(.8, 45, 4, .6, 0, .12), (3.0, 53, 3, .5, 1., .15), (5.2, 50, 3.6, .55, 0, 0), (7.6, 48, 2.4, .5, 0, 0), (8.8, 45, 4, .6, 2., .14), (12.4, 38, 5, .75, 0, 0), (14.6, 57, 2.4, .5, 0, .18), (16.2, 55, 1.4, .45, 0, 0), (17.0, 53, 3.4, .55, 0, .16), (20.2, 50, 3, .55, 0, 0), (22.8, 45, 4, .55, 0, .12),
         (26.0, 48, 2, .5, 0, 0), (27.4, 50, 4, .55, 2., .16), (31.6, 38, 5, .75, 0, 0), (34.4, 53, 3, .45, 1., .16), (37.4, 52, 4, .45, 1., .14), (41.0, 38, 5, .6, 0, .06)]
    return one_man(r, 48., a, [(12.4, .55, False), (20.2, .4, True), (21.0, .35, True), (31.6, .6, False), (41.0, .5, False)], .38, 2.4)


SCORE = dict(ancient_plain=ancient_plain, ancient_wall=ancient_wall, peak_climb=peak_climb, peak_wolves=peak_wolves, peak_still=peak_still, peak_relief=peak_relief, peak_doors=peak_doors, prologue_dawn=prologue_dawn, prologue_light=prologue_light)
def main(score):
    out = sys.argv[1]; os.makedirs(out, exist_ok=True)
    for name in sys.argv[2:] or score:
        t = time.time(); r = np.random.default_rng(sum(map(ord, name))); H = score[name](r); y = H.done(); f = int(.8*SR); y[:, -f:] *= np.linspace(1, 0, f)**1.5; write(f'{out}/{name}.wav', y); tot = 10*np.log10(sum(10**(l/10) for _, l in H.log))
        print(f'{name:16s} {y.shape[1]/SR:5.1f} s in {time.time()-t:3.0f} s  peak {np.abs(y).max():.2f} {"finite" if np.isfinite(y).all() else "NOT FINITE"}  '+', '.join(f'{a} {l-tot:.0f}' for a, l in H.log), flush=True)


if __name__ == '__main__':
    main(SCORE)
