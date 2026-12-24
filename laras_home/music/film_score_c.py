"""film_score_c.py OUT [names]: the prologue's sun and the telephone in the study (the DIRECTOR's film). One thin A holds the two films together: it is
left over when the light breaks off, it dies in the next film's rain, and then the telephone rings on it (films/phone.py, BELL)."""
from film_score_b import *

BELL = 1760.


def thin(r, seconds, level):
    """A bow on glass: the bell's own pitch, nothing under it. level: function of the seconds."""
    n = int(seconds*SR); t = np.arange(n)/SR; shimmer = 1+.10*np.sin(TAU*.61*t+.4)+.06*np.sin(TAU*1.37*t)
    y = np.sin(TAU*BELL*t)+.10*np.sin(TAU*2*BELL*t+1)+.045*np.sin(TAU*3*BELL*t+2)+.12*np.sin(TAU*(BELL+.7)*t+3)
    bow = bp(r.standard_normal((2, n)), 1500, 5200, 1)*.010
    return (np.stack([y, .94*np.sin(TAU*BELL*t+.5)+.09*np.sin(TAU*2*BELL*t+1.6)+.12*np.sin(TAU*(BELL+.7)*t+3.4)])*shimmer+bow)*level(t)


class Ready:                                                  # a piece that is already as loud as it is to be
    def __init__(s, y, log): s.y, s.log = y, log
    def done(s): return s.y


NOTE = .040                                                   # how loud it is when it is alone, in both films alike


def prologue_sun(r):                                          # shot 12 from 2.0 s: one low note, four seconds in which it opens like the light, and at 4.0 s all of it is gone but the A
    T = 8.5; n = int(T*SR); H = Hall(T, r, 2.8, 3600, .40)
    H.add(section('bass', [(0, 4.4, 33, .10, .52, 'long')], n, r, 4), 1., .9, name='basses'); H.add(section('cello', [(0, 4.4, 45, .10, .54, 'long'), (1.0, 3.4, 52, .05, .48, 'long')], n, r, 6), 1., 1., name='celli')
    H.add(section('viola', [(1.6, 2.8, 57, .05, .46, 'long'), (2.2, 2.2, 64, .05, .46, 'long')], n, r, 5), .9, 1.1, name='violas'); H.add(brass('trombone', [(1.9, 2.5, 45, .52, False)], n, r)+brass('horn', [(2.4, 2., 57, .50, False)], n, r)+brass('horn', [(2.8, 1.6, 64, .54, False)], n, r), .42, 1.2, .5, 'brass')
    H.add(section('violin', [(2.0, 2.4, 76, .05, .50, 'long'), (2.7, 1.7, 81, .06, .54, 'long'), (3.2, 1.2, 83, .08, .50, 'trem')], n, r, 9), .85, 1.3, name='violins')
    y = H.done(-17.5); t = np.arange(y.shape[1])/SR; y = y*np.clip((4.0-t)/.035, 0, 1); return Ready(y+thin(r, T, lambda t: NOTE*ease((t-2.6)/1.2)), H.log+[('the A', -30.)])


def phone_note(r):                                            # the same A at the same strength, on the same white: it dies in 2.4 s
    return Ready(thin(r, 2.6, lambda t: NOTE*np.minimum(1, t/.02)*np.exp(-t/.62)*np.clip((2.45-t)/.3, 0, 1)), [('the A', -30.)])


def still_room(r):                                            # 9 s: three notes on the piano that wait for somebody. None of them is the bell's
    T = 11.; n = int(T*SR); H = Hall(T, r, 1.6, 3000, .30)
    H.add(lp(at_(n, r, [(.45, 66, 4.5, .24), (3.55, 64, 4.5, .20), (3.62, 52, 4.5, .13), (6.7, 59, 4.0, .17)], lambda r, m, l, v: piano(r, m, l, v, .05)), 3800, 1), 1., 1.1, .46, 'piano'); return H


def no_way_out(r):                                            # one low tone under three questions; the script stops it with her last word. 14 s if nobody does
    T = 14.5; n = int(T*SR); H = Hall(T, r, 2.4, 1900, .36); H.add(section('bass', [(0, 13.6, 26, .10, .30, 'long')], n, r, 3, .7), 1., .9, name='basses'); H.add(section('cello', [(1.2, 12.4, 38, .03, .22, 'long')], n, r, 2, .6), .7, 1., name='cello'); return H


def kettle_once(r):                                           # 7 s: the cafe's four notes, once, on one horn, and the last one is left standing
    T = 9.; n = int(T*SR); H = Hall(T, r, 2.2, 3200, .36); H.add(horns(line([(.95, 62, .30), (.95, 65, .34), (1.35, 69, .38), (3.1, 64, .30)], .35), n, r, 1), .95, 1.2, .40, 'horn')
    H.add(section('viola', [(2.2, 4.6, 57, .05, .12, 'long')], n, r, 3, .8), .7, 1.1, name='viola'); H.add(section('cello', [(2.2, 4.4, 50, .06, .10, 'long'), (3.6, 3.0, 43, .06, .06, 'long')], n, r, 3, .8), .7, 1., name='cello'); return H


SCORE_C = {f.__name__: f for f in (prologue_sun, phone_note, still_room, no_way_out, kettle_once)}
if __name__ == '__main__':
    main(SCORE_C)
