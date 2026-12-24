"""A written tune (tunes.py) and what a band makes of it: when a note falls, who has the melody, comping, walking bass, drums."""
import math
import chords as C
from tunes import TUNES
E8 = [k*.5 for k in range(8)]


class Song:
    def __init__(s, k, r):
        s.t = TUNES[k]; s.mel, s.ch = C.song(s.t); s.per, s.bpm, s.sw = s.t['per'], s.t['bpm'], s.t['swing']
        s.beat = 60/s.bpm; s.bar = s.per*s.beat; s.beats = s.ch[-1][0]+s.ch[-1][2]; s.secs = s.beats*s.beat; s.r = r; s._v = {}
        s.parts = []; b = 0
        for p in s.t['form'].split():
            n = sum(1 for l in s.t['parts'][p].splitlines() if l.strip()); s.parts.append((p, b, b+n)); b += n
        s.bars = b

    def at(s, b):
        """Seconds of a beat; the off beats lie where the tune's swing has them."""
        i = math.floor(b+1e-9); f = b-i
        return (i+(f*2*s.sw if f < .5 else s.sw+(f-.5)*2*(1-s.sw)))*s.beat

    def n(s, b, d, m, v, i='x'): return (i, s.at(b), s.at(b+d)-s.at(b), m, v)

    def part(s, bar): return next((p, k, a, e) for k, (p, a, e) in enumerate(s.parts) if a <= bar < e)

    def melody(s, take, v=.8, up=0):
        """take(part, the how many eth): is it his?"""
        out = []
        for b, d, m in s.mel:
            p, k, a, e = s.part(int(b//s.per+1e-6))
            if take(p, k): out.append(s.n(b, d, m+up, v*(1.08 if b % s.per < .01 else 1)*(1+.012*(m-72))))
        return out

    def chord(s, b): return [x for x in s.ch if x[0] <= b+1e-6][-1][1]

    def voiced(s, lo=52, hi=70):
        if (lo, hi) not in s._v:
            last, out = None, []
            for x in s.ch: last = C.voicing(x[1], last, lo, hi); out.append((x[0], x[2], last, x[3], x[4]))
            s._v[lo, hi] = out
        return s._v[lo, hi]

    def comp(s, pattern, v, lo=52, hi=70, take=lambda p, k: True):
        """pattern(part, bar): [(beat, beats, loud)]: the chord of that moment"""
        out = []; vv = s.voiced(lo, hi)
        for bar in range(s.bars):
            p, k, a, e = s.part(bar)
            if not take(p, k): continue
            for b, d, g in pattern(p, bar-a):
                w = [x for x in vv if x[0] <= bar*s.per+b+1e-6][-1]
                out += [s.n(bar*s.per+b, d, m, v*g) for m in w[2]]
        return out

    def low(s, c, lo=28): return lo+(C.split(c)[0]-lo) % 12

    def walk(s, v=.7, lo=31):
        """The bass goes from root to root: down on the one, two notes of the chord, a step beside the next root."""
        out = []; L = s.ch; pos = None
        for i, (b, c, d, p, k) in enumerate(L):
            root = s.low(c, lo)
            if pos is not None and abs(root+12-pos) < abs(root-pos) and root+12 <= lo+17: root += 12
            nxt = s.low(L[i+1][1], lo) if i+1 < len(L) else root; tones = [x for x in range(lo-1, lo+19) if x % 12 in C.pitches(c)]
            line = [root]
            for j in range(1, int(d)):
                if j == int(d)-1 and d > 2:
                    aim = nxt if abs(nxt-line[-1]) < abs(nxt+12-line[-1]) else nxt+12; line.append(aim+int(s.r.choice((-1, 1, -1, -2))))
                else:
                    want = line[-1]+(3 if (i+j) % 3 else -3); line.append(min((x for x in tones if x != line[-1]), key=lambda x: abs(x-want)))
            out += [s.n(b+j, .94, m, v*(1.1 if j == 0 else .9)) for j, m in enumerate(line)]; pos = line[-1]
        return out

    def bass(s, pattern, v=.8, lo=28):
        """pattern(part, bar): [(beat, beats, steps above the root, loud)]"""
        out = []
        for bar in range(s.bars):
            p, k, a, e = s.part(bar)
            out += [s.n(bar*s.per+b, d, s.low(s.chord(bar*s.per+b), lo)+up, v*g) for b, d, up, g in pattern(p, bar-a)]
        return out

    def drums(s, pattern, fill=None):
        """pattern(part, bar): {'kick': [(beat, loud)], ..}; fill: what the last bar of each part has instead"""
        out = []
        for bar in range(s.bars):
            p, k, a, e = s.part(bar); q = pattern(p, bar-a)
            if fill and bar == e-1 and bar < s.bars-1 and q: q = {**q, **fill}
            for i, l in q.items(): out += [s.n(bar*s.per+b, .1, 0, v, i) for b, v in l]
        return out

    def second(s, parts, lo, hi, v=.6):
        """A second voice of long notes: the chord's third or seventh, whichever lies nearest."""
        out, last = [], (lo+hi)/2
        for b, c, d, p, k in s.ch:
            if p not in parts: continue
            m = min((x for x in range(lo, hi+1) if x % 12 in C.pitches(c)[1:]), key=lambda x: abs(x-last-(1 if k % 4 < 2 else -1))); last = m; out.append(s.n(b, d*.97, m, v))
        return out

    def inner(s, parts, voice, v): return [s.n(b, d*.98, w[min(voice, len(w)-1)], v) for b, d, w, p, k in s.voiced(55, 70) if p in parts]
