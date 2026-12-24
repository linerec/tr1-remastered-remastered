"""How a part gets from the paper to the player: when each note really falls, how hard, what hangs together, what a hand rolls."""
from band import *


def strike(n, r, T, notes, make, late=0., loose=8., bar=None, swell=1.):
    """Every note of a list through make(note, loudness), each at the player's own moment."""
    x = np.zeros(n+6*SR); w = T.player(late, loose)
    for q in notes:
        if q[1]*SR > n: continue
        v = q[4]*(arch(q[1], bar)**swell if bar else 1)*r.lognormal(0, .09); i = int(w(q[1])*SR)
        if i >= n: continue
        y = make(q, min(1.2, v)); e = min(len(x), i+len(y)); x[i:e] += y[:e-i]
    return x[:n]


def roll(notes, r, ms):                      # a chord under a hand: not all strings at once
    out = []; last = -9; k = 0
    for q in sorted(notes, key=lambda q: (round(q[1], 2), q[3])):
        k = k+1 if abs(q[1]-last) < .03 else 0; last = q[1]; out.append((q[0], q[1]+k*ms*r.uniform(.6, 1.4)/1000, q[2]*r.uniform(.8, 1.05), q[3], q[4]*r.uniform(.8, 1.1)))
    return out


def sung(T, r, notes, late, loose, bar, gain, slur=.6, short=1.):
    """A line for a wind player: which notes hang together, where the phrase leans."""
    at = T.player(late, loose); out = []; prev = None
    for q in notes:
        s = at(q[1]); ln = q[2]*short*r.uniform(.94, 1.03)
        tie = prev is not None and q[1]-(prev[1]+prev[2]) < .09 and q[3] != prev[3] and (q[1]/bar*4) % 1 > .01 and r.random() < slur
        if tie and out: a = out[-1]; out[-1] = (a[0], max(.06, s-a[0]), a[2], a[3], a[4])
        out.append((s, ln, q[3], np.clip(gain*q[4]*arch(q[1], bar)*r.lognormal(0, .05)*(1.12 if (q[1]/bar) % 1 < .02 else 1), .05, 1.1), tie)); prev = q
    return out


def drums(n, r, T, notes, kit, late=(0, 6, 1), swing=0.):
    kick, sn, hat, over = (np.zeros(n+5*SR) for _ in range(4)); w = T.player(0, 5)
    for q in notes:
        k, v = q[0], q[4]*r.lognormal(0, .10)
        if k not in ('kick', 'snare', 'hat', 'open', 'shaker', 'clap', 'rim') or q[1]*SR > n: continue
        i = max(0, int((w(q[1])+(late[1] if k == 'snare' else late[2] if k in ('hat', 'open', 'shaker') else late[0])/1000)*SR))
        y, to = {'kick': (lambda: kit.kick(v), kick), 'snare': (lambda: kit.snare(v), sn), 'hat': (lambda: kit.hat(v), hat), 'open': (lambda: kit.hat(v, True), hat), 'shaker': (lambda: kit.shaker(v), over), 'clap': (lambda: kit.snare(v*.8), sn), 'rim': (lambda: kit.rim(v), over)}[k]
        y = y() if callable(y) else y; e = min(len(to), i+len(y)); to[i:e] += y[:e-i]
    return kick[:n], sn[:n], hat[:n], over[:n]


def nrm(x, want): return x if not np.any(x) else x/(np.sqrt(np.mean(np.sort(np.abs(x))[-max(1, len(x)//4):]**2))+1e-9)*want


def nrm_gain(x, want): return want/(np.sqrt(np.mean(np.sort(np.abs(x))[-len(x)//4:]**2))+1e-9)


def strings(n, r, T, notes, bar, players=5):
    """A small section: bowed strings, each desk a little apart. Stereo."""
    out = np.zeros((2, n+3*SR)); box = np.sort(r.uniform(240, 4200, 26)); bg = r.uniform(-7, 7, 26)
    for q in notes:
        for p in range(players):
            i = int((T(q[1])+abs(r.normal(.03, .03)))*SR); ln = q[2]*r.uniform(.97, 1.05); N = int((ln+.5)*SR)
            if i >= n: break
            f = 440*2**((q[3]-69)/12)*2**(r.normal(0, 6)/1200); t = np.arange(N)/SR; hop = 256; M = N//hop+2; tt = np.arange(M)*hop/SR; K = int(min(34, 9000/f)); k = np.arange(1, K+1)
            f0 = f*2**((9*np.sin(TAU*r.uniform(4.9, 5.8)*t+r.uniform(0, 6))*ease((t-.25)/.5)+wander(r, N, 3, 4))/1200); fk = k*f
            res = sum(g*np.exp(-.5*(np.log2(fk/b)/.10)**2) for b, g in zip(box, bg)); e = ease(tt/.30)*np.where(tt < ln, 1, np.exp(-(tt-ln)/.14))
            A = (1/k**1.05*db(res)/(1+(fk/3200)**2))[:, None]*e[None, :]*(1+.05*r.standard_normal((K, M)))
            y = additive(f0, A, hop, k.astype(float), r.uniform(0, 6, K), SR)+.02*bp(r.standard_normal(N), 1200, 7000, 1)*np.interp(t, tt, e); y *= q[4]/players**.5
            a = (.32+.36*r.random())*1.57; en = min(out.shape[1], i+N); out[0, i:en] += y[:en-i]*math.cos(a); out[1, i:en] += y[:en-i]*math.sin(a)
    out = out[:, :n]; return out/(np.sqrt((out**2).mean())+1e-9), None


kit3 = Kit(np.random.default_rng(3), 'soft')
