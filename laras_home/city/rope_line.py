"""The festival ropeway's line: the one place where its numbers are. Models, collision, map and movement all take them from here.

Metres along the way and up, blocks (2.359 m) for places of the town: x = u*1024 east, z = v*1024 north, y up.
Rules it keeps (code of practice for aerial ropeways, sections 6, 15, 34, 35): not over 60 m above the ground; cabins 2.5 m clear of all that
stands below; two cabins swung 15 degrees towards each other still 1 m apart; not over 6 m/s; a crawl where people step in
(today 0.25 m/s, a festival of 1988 took it at 0.3); every pylon with a ladder, a walkway with rails and a number one can read from 200 m.
"""
import math

import numpy as np

M, BLOCK = 434., 1024.
B = BLOCK/M                                                 # metres in a block
GAUGE = 5.2                                                 # between the two ropes
ROOF, FLOOR, UNDER = 2.35, 4.35, 4.53                       # below the rope: a cabin's roof, its floor, its lowest part
WIDE = 1.05                                                 # a cabin is round: its radius at the widest
SPEED, CREEP, GAIN = 4.6, .3, 1.                             # m/s on the line, m/s in a station, m/s2 between
CABINS = 36
PARK, ISLAND, PIER = (305., 396.), (241.6, 299.), (390., 97.5)
DECK = {'park': 1.5, 'island': 7.2, 'pier': 1.6}            # a station's platform, metres over the town's zero
BEND = 7.5                                                  # the middle of the two ways round the island's corner
STAND = 3.5                                                 # straight and slow this far from a wheel's middle
# Pylons: metres from the park (first leg) or from the island (second), height of the rope over the town's zero.
FIRST = [(62., 36.1), (175., 32.6)]
SECOND = [(51., 33.4), (113., 35.3), (200., 32.1), (301., 34.1), (396., 28.1), (456., 18.6), (518., 13.2)]
SAG = .0105                                                 # of a span of 100 m; it goes with the square of the span
ROUND = 2.6                                                 # half the length of a row of sheaves


def metres(p):
    return np.array(p, float)*B


def right(d):
    """To the right of somebody who goes that way (east, north)."""
    return np.array([d[1], -d[0]])


def leg(a, b):
    a, b = metres(a), metres(b)
    d = b-a
    n = float(np.hypot(*d))
    return a, d/n, n


def station(name):
    return DECK[name]+UNDER+.04                              # so one steps up 0.22 m into a cabin


def height(marks):
    """The rope over a leg: it hangs between its supports and is laid round over each row of sheaves."""
    def raw(s):
        for (a, p), (b, q) in zip(marks, marks[1:]):
            if s <= b or b == marks[-1][0]:
                f = (s-a)/(b-a)
                level = a in LEVEL.get(id(marks), ()) and b in LEVEL.get(id(marks), ())
                return p+(q-p)*f-(0 if level else 4*SAG*(b-a)**2/100*f*(1-f))
    def at(s):
        for a, _ in marks[1:-1]:
            if abs(s-a) < ROUND:                            # a parabola that touches both sides
                y0, y1 = raw(a-ROUND), raw(a+ROUND)
                m0, m1 = (raw(a-ROUND)-raw(a-ROUND-.05))/.05, (raw(a+ROUND+.05)-raw(a+ROUND))/.05
                t = (s-a+ROUND)/(2*ROUND)
                h = 2*ROUND
                return (2*t**3-3*t*t+1)*y0+(t**3-2*t*t+t)*h*m0+(3*t*t-2*t**3)*y1+(t**3-t*t)*h*m1
        return raw(s)
    return at


LEVEL = {}


def marks():
    """Supports of both legs, ends included: (metres from the leg's beginning, rope's height)."""
    out = []
    for a, b, rows, p, q in ((PARK, ISLAND, FIRST, 'park', 'island'), (ISLAND, PIER, SECOND, 'island', 'pier')):
        _, _, n = leg(a, b)
        lead = {'park': 15., 'island': 17., 'pier': 15.}    # level until its canopy ends
        m = [(0., station(p)), (lead[p], station(p)), *rows, (n-lead[q], station(q)), (n, station(q))]
        LEVEL[id(m)] = (m[0][0], m[1][0], m[-2][0], m[-1][0])
        out.append(m)
    return out


MARKS = marks()


def pylons():
    """number, u, v, rope's height, the line's way (east, north), slopes of the rope before and behind."""
    out = []
    for (a, b), m in zip(((PARK, ISLAND), (ISLAND, PIER)), MARKS):
        o, d, _ = leg(a, b)
        h = height(m)
        for s, y in m[2:-2]:
            p = (o+d*s)/B
            out.append(dict(number=len(out)+1, u=float(p[0]), v=float(p[1]), rope=h(s), way=d,
                            slopes=((h(s-ROUND)-h(s-ROUND-1)), (h(s+ROUND+1)-h(s+ROUND)))))
    return out


def corner():
    """The bend at the island, metres: its middle (east, north), the turn to the left in radians, how far before the corner it begins."""
    (_, d1, _), (c, d2, _) = leg(PARK, ISLAND), leg(ISLAND, PIER)
    turn = math.atan2(d1[0]*d2[1]-d1[1]*d2[0], d1@d2)
    cut = BEND*math.tan(abs(turn)/2)
    return c-d1*cut-right(d1)*BEND, turn, cut


def loop(step=1.5):
    """The closed way of a cabin's grip, metres: places (east, up, north), whether slow, one row a step. It keeps to the right."""
    (a, d1, n1), (c, d2, n2) = leg(PARK, ISLAND), leg(ISLAND, PIER)
    h1, h2 = height(MARKS[0]), height(MARKS[1])
    g = GAUGE/2
    hub, turn, cut = corner()
    out = []
    def put(p, y, s):
        out.append((p[0], y, p[1], s))
    def straight(o, d, side, s0, s1, h, slow):
        n = max(2, int(abs(s1-s0)/step))
        for i in range(n):
            s = s0+(s1-s0)*i/n
            put(o+d*s+right(d)*side, h(s), slow(s))
    def arc(o, r, a0, a1, y):
        n = max(6, int(abs(a1-a0)*r/.45))
        for i in range(n):
            q = a0+(a1-a0)*i/n
            put(o+r*np.array([math.cos(q), math.sin(q)]), y, True)
    ang = lambda v: math.atan2(v[1], v[0])
    # park, outwards: from the wheel to the corner, round it on the outside, on to the pier
    straight(a, d1, g, 0, n1-cut, h1, lambda s: s < STAND or s > n1-cut-1.5)
    q = ang(right(d1))
    arc(hub, BEND+g, q, q+turn, station('island'))
    straight(c, d2, g, cut, n2, h2, lambda s: s < cut+1.5 or s > n2-STAND)
    p, q = metres(PIER), ang(right(d2))
    arc(p, g, q, q+math.pi, station('pier'))
    straight(c, d2, -g, n2, cut, h2, lambda s: s < cut+4.5 or s > n2-STAND)
    q = ang(right(d2))
    arc(hub, BEND-g, q, q-turn, station('island'))
    straight(a, d1, -g, n1-cut, 0, h1, lambda s: s < STAND or s > n1-cut-4.5)
    q = ang(-right(d1))
    arc(a, g, q, q+math.pi, station('park'))
    # The seam lies in the slowest part, where nobody sees the engine ease over it.
    k = 2
    out = out[k:]+out[:k]
    return np.array([r[:3] for r in out]), np.array([r[3] for r in out], bool)


def table(step=1.5, path=None):
    """Rows (x, y, z, seconds) in town units for TPTS, the first place again at the end; and the seconds of one round."""
    p, slow = loop(step) if path is None else path  # JOY hill
    n = len(p)
    d = np.linalg.norm(np.roll(p, -1, 0)-p, axis=1)
    v = np.where(slow, CREEP, 1e9)
    for _ in range(2):                                      # not faster than it can gain, nor than it can lose
        for i in list(range(n))*2:
            v[(i+1) % n] = min(v[(i+1) % n], math.sqrt(v[i]**2+2*GAIN*d[i]), SPEED)
        for i in list(range(n-1, -1, -1))*2:
            v[i] = min(v[i], math.sqrt(v[(i+1) % n]**2+2*GAIN*d[i]), SPEED)
    t = np.concatenate([[0], np.cumsum(2*d/(v+np.roll(v, -1)))])
    q = np.vstack([p, p[:1]])
    return np.column_stack([q*M, t]).astype('<f4'), float(t[-1])


def clear(top):
    """For each metre of both ropes what is left under a cabin that hangs still and one that swings 15 degrees. top(u, v) metres."""
    p, _ = loop(1.)
    out = []
    for i, q in enumerate(p):
        d = p[(i+1) % len(p)]-q
        r = right(np.array([d[0], d[2]])/max(1e-6, math.hypot(d[0], d[2])))
        best = 99.                                          # over the ground of its own lane, 1.05 m round
        for a in (-15, 0, 15):
            o = np.array([q[0], q[2]])+r*math.sin(math.radians(a))*3.
            low = q[1]-(UNDER if not a else UNDER*math.cos(math.radians(a))-.25)
            for w in (-WIDE, 0, WIDE):
                e = o+r*w
                best = min(best, low-top(e[0]/B, e[1]/B))
        out.append(best)
    return p, np.array(out)


if __name__ == '__main__':
    t, whole = table()
    q, slow = loop()
    print('one round', round(whole, 1), 's,', len(t), 'rows; a cabin every', round(whole/CABINS, 1), 's;', 'slow for',
          round(sum(b[3]-a[3] for a, b, s in zip(t, t[1:], slow) if s), 1), 's')
    h, q, cut = corner()
    print('the bend at the island: middle', (h/B).round(3).tolist(), 'blocks, turn', round(math.degrees(q), 1), 'degrees, begins', round(cut, 2), 'm before')
    for r in pylons():
        print({k: (np.round(v, 3).tolist() if not isinstance(v, int) else v) for k, v in r.items()})
