"""The beast of `ancient.film`: a long dragon as old bronzes and roof ridges have it: antlers, mane, whiskers, a back of low flames, four legs, four claws, no wings. Our own drawing.
Metres; it stands along +z, the soles at y 0, the back at 3.6; 26 m from the tip of the tail to the snout. One skin, 46 bones.
Bones: 0..9 tail from the root to the tip, 10..15 trunk from the hips to the shoulders, 16..23 neck, 24 head, 25 jaw, 26..41 legs (fore left, fore right, hind left, hind right: upper, lower, foot, toes), 42..45 whiskers."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import pictures as pic                                      # noqa: E402
from sculpt import Clay                                     # noqa: E402
from shapes import Bag, eye, lin, rough                               # noqa: E402

# the back: z, y of the middle, radius
SPINE = np.array([(-15.2, 1.10, .02), (-13.5, 1.05, .12), (-11.5, 1.15, .22), (-9.5, 1.45, .34), (-7.5, 1.95, .50), (-5.8, 2.38, .72), (-4.2, 2.55, .94), (-2.4, 2.55, 1.02), (-.6, 2.60, 1.05), (1.2, 2.66, 1.10), (2.8, 2.78, 1.02), (4.1, 3.05, .82), (5.4, 3.50, .62), (6.7, 4.05, .50),
                  (8.0, 4.62, .43), (9.1, 5.05, .40), (10.0, 5.30, .38)])
JOINTS_Z = [-5.0, -6.1, -7.2, -8.3, -9.4, -10.5, -11.6, -12.7, -13.7, -14.5, -4.0, -2.7, -1.4, -.1, 1.2, 2.5, 3.6, 4.5, 5.3, 6.1, 6.9, 7.7, 8.5, 9.3]
HEAD, JAW = np.array([0, 5.30, 10.05]), np.array([0, 5.10, 10.35])
LEGS = {0: [(-.80, 2.30, 2.70), (-1.18, 1.42, 2.15), (-1.12, .52, 2.75), (-1.12, .16, 3.12)], 2: [(-.78, 2.20, -3.60), (-1.22, 1.45, -2.75), (-1.16, .66, -3.85), (-1.16, .16, -3.45)]}


def back(z): return np.interp(z, SPINE[:, 0], SPINE[:, 1])


def joints():
    J = [np.array([0, back(z), z]) for z in JOINTS_Z]+[HEAD, JAW]
    for leg in (0, 2):
        for s in (1, -1): J += [np.array(p)*(s, 1, 1) for p in LEGS[leg]]
    J += [np.array((-.20, 5.36, 11.95)), np.array((.20, 5.36, 11.95)), np.array((-.62, 5.36, 12.35)), np.array((.62, 5.36, 12.35))]
    parent = [10]+list(range(9))+[-1]+list(range(10, 15))+[15]+list(range(16, 23))+[23, 24]
    for a in (15, 15, 10, 10): k = len(parent); parent += [a, k, k+1, k+2]
    parent += [24, 24, 42, 43]
    return np.array(J, float), parent


def body(s=.105):
    c = Clay(); S = SPINE
    for i in range(len(S)-1): c.cone((0, S[i, 1], S[i, 0]), (0, S[i+1, 1], S[i+1, 0]), S[i, 2], S[i+1, 2], .22)
    c.ball((0, 2.05, 2.4), (.86, .78, 1.5), .5); c.ball((0, 2.15, -.6), (.95, .72, 2.6), .5)                 # breast and belly
    def legs(c):
        for leg, r in ((0, (.52, .36, .24, .20)), (2, (.66, .42, .24, .20))):
            p = LEGS[leg]; c.cone(p[0], p[1], r[0], r[1], .30); c.cone(p[1], p[2], r[1]*.98, r[2], .12); c.cone(p[2], p[3], r[2], r[3], .10)
            c.ball((p[1][0], p[1][1]+.02, p[1][2]-(.12 if leg == 0 else -.10)), (.22, .26, .30), .14)          # elbow, knee
            q = np.array(p[3])
            for a in (-34, -10, 14, 38):                                                                    # four toes, a fifth behind is only a spur
                d = np.array([math.sin(math.radians(a)), 0, math.cos(math.radians(a))]); m = q+d*.42+(0, .10, 0); c.cone(q, m, .14, .115, .06); c.cone(m, q+d*.74+(0, -.02, 0), .115, .085, .04)
            c.cone(q, q+np.array([-.05, .06, -.42]), .10, .07, .05)
    c.both(legs); return c.mesh(s)


def claws(B):
    for leg in (0, 2):
        for s in (1, -1):
            q = np.array(LEGS[leg][3])*(s, 1, 1)
            for a in (-34, -10, 14, 38):
                d = np.array([math.sin(math.radians(a))*s, 0, math.cos(math.radians(a))]); p = [q+d*.70+(0, .02, 0), q+d*.86+(0, .05, 0), q+d*1.02+(0, -.03, 0), q+d*1.10+(0, -.15, 0)]; B.tube('dragon_horn', p, (.075, .066, .040, .006), 8)


def skull(jaw=False, s=.034):
    """the head, looking along +z, its joint at (0 0 0); 2.3 m long"""
    c = Clay()
    if not jaw:
        c.cone((0, .02, -.10), (0, .16, .42), .36, .40, .12); c.ball((0, .24, .55), (.37, .30, .52), .16)                                    # brain case
        c.cone((0, .16, .72), (0, .07, 1.72), .29, .205, .14); c.ball((0, .10, 1.86), (.25, .17, .24), .12); c.ball((0, .02, 1.25), (.265, .11, .62), .10)   # muzzle, nose, lip
        c.ball((0, .27, 1.20), (.10, .09, .50), .12)                                                                                       # bridge
        def side(c):
            c.ball((-.27, .43, .82), (.13, .085, .25), .06, (-14, 6, -20)); c.cone((-.24, .50, .60), (-.36, .40, 1.04), .075, .045, .05)            # brow
            c.ball((-.33, .13, .64), (.14, .16, .30), .10); c.ball((-.27, .10, 1.10), (.09, .10, .34), .08)                                   # cheek, whisker muscle
            c.ball((-.135, .19, 1.93), (.10, .085, .12), .05); c.ball((-.36, .02, .20), (.13, .24, .22), .12)                                 # nostril's wing, jaw muscle
            c.cut.ball((-.150, .20, 2.03), (.045, .034, .07), .03, (-28, 12, 0)); c.cut.ball((-.315, .285, .865), (.105, .070, .115), .03, (-38, 4, -12))      # nostril, eye socket
        c.both(side)
        c.cut.ball((0, -.17, 1.32), (.19, .16, .72), .05); c.cut.ball((0, -.22, .75), (.24, .16, .6), .05)                                    # roof of the mouth
    else:
        c.cone((0, -.18, -.12), (0, -.24, .85), .24, .185, .10); c.cone((0, -.24, .80), (0, -.16, 1.42), .19, .13, .10); c.ball((0, -.17, 1.50), (.16, .10, .14), .08)
        def side(c): c.cone((-.20, -.10, -.10), (-.18, -.10, .80), .13, .075, .08); c.cone((-.18, -.10, .80), (-.10, -.055, 1.50), .06, .045, .05)
        c.both(side); c.cut.ball((0, .03, .75), (.150, .16, .82), .04); c.ball((0, -.33, .95), (.05, .12, .25), .06)
        c.ball((0, -.08, .72), (.095, .05, .62), .03)                                                                                         # the tongue's bed
    return c.mesh(s)


def paint(n=1024):
    """scales in rows, bronze green to rust; a broad plate for the belly"""
    q = pic.art('dragon_skin')
    if q is not None: h = pic.raised(q, 1.2, 26.); f = pic.raised(q, .6, 4.); return dict(colour=pic.u8(q*1.35), high=pic.blur(h*.8+.2*f, .8), rough=pic.u8(255*(.62-.22*h+.12*f)), relief=.03)
    r = np.random.default_rng(3); rows, cols = 16, 16; y, x = np.mgrid[0:n, 0:n].astype(float); x = (x+(pic.field(n, 2.2, 301)-.5)*14) % n; y = (y+(pic.field(n, 2.2, 302)-.5)*14) % n
    best, own = np.full((n, n), -9.), np.zeros((n, n), int); ch, cw = n/rows, n/cols
    for dr in (1, 0, -1):                                   # a scale hangs over the row below it
        row = np.floor(y/ch).astype(int)+dr
        for dc in (-1, 0, 1):
            col = np.floor(x/cw-(row % 2)*.5).astype(int)+dc; u = (x-(col+.5+(row % 2)*.5)*cw)/(cw*.62); v = (y-(row+.10)*ch)/(ch*1.20)
            d = 1-np.sqrt(u*u+np.where(v > 0, v*v, (v*1.6)**2)); m = d > 0; h = np.where(m, .55+.45*np.clip(d*3.2, 0, 1)-.42*np.clip(v+.2, 0, 1)*-1-(row-np.floor(y/ch))*-.0+.12*np.exp(-(u/.10)**2)*np.clip(d*3, 0, 1)-dr*-.35, -9)
            up = h > best; best = np.where(up, h, best); own = np.where(up, (row % rows)*cols+(col % cols), own)
    h = np.clip((best-best[best > -5].min())/np.ptp(best[best > -5]), 0, 1); l = r.random(rows*cols)[own]; f = pic.field(n, 1.3, 303, low=10); g = pic.field(n, 1.9, 304)
    c = pic.ramp(np.clip(h*.8+l*.25-.05, 0, 1), (0, (22, 16, 10)), (.35, (74, 34, 18)), (.65, (72, 66, 36)), (1, (126, 118, 66)))*(.72+.5*f[..., None]); c = pic.mix(c, (104, 40, 20), (g-.62)*2.2)
    return dict(colour=pic.u8(c), high=pic.blur(h*.85+.15*f, .9), rough=pic.u8(255*(.46+.22*f-.12*h)), relief=.03)


def belly(n=512):
    y = np.arange(n)[:, None]/n*6; t = y % 1; f = pic.field(n, 1.4, 311, low=6); h = np.clip(np.minimum(t*9, (1-t)*2.2+.2), 0, 1)*np.ones((1, n))
    c = pic.ramp(h, (0, (40, 26, 14)), (.6, (150, 112, 62)), (1, (182, 146, 88)))*(.74+.4*f[..., None]); return dict(colour=pic.u8(c), high=pic.blur(h*.8+.2*f, .8), rough=pic.u8(255*(.55+.2*f)), relief=.03)


def flame(seed, high=.6):
    """one of the low flames on its back: a bent leaf, thick at the foot"""
    r = np.random.default_rng(seed); n = 9; t = np.linspace(0, 1, n); z = -.62*high*t**1.6; y = high*t; w = high*.34*(1-t)**.8*(1+.5*np.sin(t*3.1)); th = .045*(1-t)+.004
    P = np.stack([np.stack([np.zeros(n), y, z+w], 1), np.stack([th, y, z+w*.2], 1), np.stack([np.zeros(n), y, z-w*.9], 1), np.stack([-th, y, z+w*.2], 1)], 1); return P


def weights(V, spine_only=False):
    J, parent = joints(); W = np.zeros((len(V), len(J)))
    z = V[:, 2]; order = sorted(range(24), key=lambda i: JOINTS_Z[i]); zz = np.array([JOINTS_Z[i] for i in order]); mid = np.r_[(zz[1:]+zz[:-1])/2]
    # a bone carries from its joint to the next one: ahead of the hips forwards, behind them backwards
    for k, i in enumerate(order):
        a = zz[k]; tail = i < 10
        nxt = (zz[k-1] if k else a-1) if tail else (zz[k+1] if k+1 < 24 else a+.9); c, half = (a+nxt)/2, abs(nxt-a)/2; W[:, i] = np.clip(1.5-np.abs(z-c)/half*.75, 0, 1)
    W[:, 24] = np.clip((z-9.75)/.5, 0, 1)*4
    if not spine_only:
        for b in range(4):
            k = 26+4*b; p = [J[k+i] for i in range(4)]; p.append(p[3]+(0, -.05, .8)); s = np.sign(p[1][0]); own = np.clip(((V[:, 0]*s)-.55)/.35, 0, 1)*np.clip((2.45-V[:, 1])/.5, 0, 1)
            near = np.abs(V[:, 2]-p[0][2]) < 1.9; D = []
            for i in range(4): a, e = np.array(p[i]), np.array(p[i+1])-np.array(p[i]); t = np.clip(((V-a)@e)/(e@e), 0, 1); D.append(np.linalg.norm(V-a-t[:, None]*e, axis=1))
            D = np.array(D).T; w = np.maximum(1-(D-D.min(1, keepdims=True))/.22, 0); w /= w.sum(1, keepdims=True); low = np.clip((1.75-V[:, 1])/.35, 0, 1)*(V[:, 0]*s > .3); own = np.maximum(own, low)*near
            W[:, :24] *= (1-own)[:, None]; W[:, k:k+4] += w*own[:, None]*np.maximum(W[:, :24].sum(1), 1)[:, None]
    return W/np.maximum(W.sum(1, keepdims=True), 1e-9)


def build_skin():
    """-> list of (V, F, UV, tint, material, W), {picture}"""
    out = []; V, F = body(); W = weights(V)
    # scales lie along the way of the body; on a leg round it
    leg = W[:, 26:42].sum(1) > .5; ang = np.arctan2(V[:, 0], V[:, 1]-back(V[:, 2])+.0); R = np.interp(V[:, 2], SPINE[:, 0], SPINE[:, 2]); U = np.stack([ang/(2*math.pi)*4, V[:, 2]/1.9], 1)
    f = F.ravel(); P = V[f]; UV = U[f].reshape(-1, 3, 2); UV[..., 0] = np.where(UV[..., 0]-UV[..., 0].max(1, keepdims=True) < -2, UV[..., 0]+4, UV[..., 0]); l = leg[F].all(1); q = P.reshape(-1, 3, 3)
    n = np.abs(np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0])).argmax(1); alt = np.where((n == 0)[:, None, None], q[..., [2, 1]], q[..., [0, 1]])/(1.1, -1.1); UV[l] = alt[l]
    from pixnormals import corner; A = np.concatenate([q, UV, corner(V, F)[f].reshape(-1, 3, 3), W[f].reshape(-1, 3, W.shape[1])], 2)
    # the belly's plates end in an even line: triangles across it are cut in three
    side = lambda A: np.minimum(np.cos(np.arctan2(A[..., 0], -(A[..., 1]-back(A[..., 2]))))-.72, (.42-A[..., 34:50].sum(-1))*.8)       # not where a leg begins
    g = side(A); can = A[..., 2].mean(1) > -9; g[~can] = -1; up = g > 0; odd = up.sum(1) == 1; even = up.sum(1) == 2; whole = ~(odd | even); parts, under = [A[whole]], [up[whole, 0]]
    for m, k in ((odd, up), (even, ~up)):                   # the corner that stands alone comes first
        a = A[m]; h = g[m]; o = k[m].argmax(1); ix = (o[:, None]+np.arange(3)) % 3; a = np.take_along_axis(a, ix[..., None], 1); h = np.take_along_axis(h, ix, 1); t = h[:, :1]/(h[:, :1]-h[:, 1:]); p1, p2 = a[:, 0]+(a[:, 1]-a[:, 0])*t[:, :1], a[:, 0]+(a[:, 2]-a[:, 0])*t[:, 1:]
        own = h[:, 0] > 0; parts += [np.stack([a[:, 0], p1, p2], 1), np.stack([p1, a[:, 1], a[:, 2]], 1), np.stack([p1, a[:, 2], p2], 1)]; under += [own, ~own, ~own]
    A, under = np.concatenate(parts), np.concatenate(under); A[under, :, 3] = A[under, :, 0]/2+.5; A[under, :, 4] = A[under, :, 2]/2.2
    for m, k in (('dragon_skin', ~under), ('dragon_belly', under)): c = A[k].reshape(-1, A.shape[2]); out.append((c[:, :3], np.arange(len(c)).reshape(-1, 3), c[:, 3:5], np.ones((len(c), 3)), m, c[:, 8:], c[:, 5:8]))
    J, _ = joints()
    def rigid(B, bone):
        for m, (V, F, U, C) in B.out().items(): w = np.zeros((len(V), 46)); w[:, bone] = 1; out.append((V, F, U, C, m, w, None))
    for jaw, bone in ((False, 24), (True, 25)):
        V, F = skull(jaw); V = V+rough(V, 5, .35, .010)[:, None]*[1, 1, 0]; q = V[F]; nn = np.abs(np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0])).argmax(1)
        UV = np.where((nn == 0)[:, None, None], q[..., [2, 1]], np.where((nn == 1)[:, None, None], q[..., [0, 2]], q[..., [0, 1]]))/(.95, -.95); w = np.zeros((F.size, 46)); w[:, bone] = 1; k = corner(V, F)[F.ravel()]
        inside = ((V[F].mean(1)[:, 1] < -.03) & (np.abs(V[F].mean(1)[:, 0]) < .19) & (k.reshape(-1, 3, 3).mean(1)[:, 1] < .2)) if not jaw else (k.reshape(-1, 3, 3).mean(1)[:, 1] > .35) & (np.abs(V[F].mean(1)[:, 0]) < .13)
        for m, z in (('dragon_skin', ~inside), ('dragon_mouth', inside)): i = np.repeat(z, 3); out.append((q.reshape(-1, 3)[i]+HEAD, np.arange(i.sum()).reshape(-1, 3), UV.reshape(-1, 2)[i], np.ones((i.sum(), 3))*(.92 if m == 'dragon_skin' else 1), m, w[i], k[i]))
    # teeth, horns, eyes, brows' tufts
    B, G = Bag(), Bag()
    for s in (-1, 1):
        for z, h in ((1.90, .10), (1.74, .30), (1.52, .12), (1.36, .11), (1.20, .10), (1.04, .10), (.88, .09)): x = s*(.215 if z < 1.7 else .155); B.tube('dragon_horn', [HEAD+(x, -.02, z), HEAD+(x*1.02, -.02-h*.55, z+.02), HEAD+(x*.96, -.02-h, z-.02)], (.038 if h > .2 else .026, .026 if h > .2 else .018, .003), 7)
        for z, h in ((1.52, .14), (1.42, .26), (1.22, .10), (1.06, .10), (.90, .09), (.74, .09)): x = s*(.105 if z > 1.45 else .150); G.tube('dragon_horn', [HEAD+(x, -.09, z), HEAD+(x*1.08, -.09+h*.55, z+.01), HEAD+(x*1.04, -.09+h, z-.03)], (.034 if h > .2 else .024, .024 if h > .2 else .016, .003), 7)
        t = np.linspace(0, 1, 16)                           # antlers: back, out and up, with two tines
        main = HEAD+np.stack([s*(.20+.42*np.sin(t*2.0)), .48+1.15*t**.9, .42-1.55*t+.75*t**2.2], 1); B.tube('dragon_horn', main, .085*(1-t)**.7+.010, 10, metres=.5)
        for k, d in ((5, (s*.16, .34, .30)), (9, (s*.26, .30, .12))): B.tube('dragon_horn', [main[k], main[k]+np.array(d)*.5+(0, -.02, 0), main[k]+np.array(d)], (.05, .036, .006), 8, metres=.5)
        eye(B, HEAD+(s*.300, .285, .872), (s*.80, .10, .59), .088, 'dragon_eye', 'dragon_pupil', 'dragon_skin')
        ear = [HEAD+(s*.34, .30, .16), HEAD+(s*.60, .44, .02), HEAD+(s*.84, .42, -.22)]; B.tube('dragon_skin', ear, (.10, .13, .01), 8, metres=.5)
    rigid(B, 24); rigid(G, 25)
    claw = Bag(); claws(claw)
    V, F, U, C = claw.out()['dragon_horn']; out.append((V, F, U, C, 'dragon_horn', weights(V), None))
    # the back's flames
    B = Bag()
    for k, z in enumerate(np.linspace(9.3, -14.2, 58)):
        r = float(np.interp(z, SPINE[:, 0], SPINE[:, 2])); h = (.36+.34*np.interp(z, (-14, -4, 2, 9), (.1, 1., 1., .7)))*(1+.15*math.sin(k*2.3)); B.grid('dragon_fin', flame(k, h)+(0, back(z)+r-.04, z), close=True, metres=.5)
    V, F, U, C = B.out()['dragon_fin']; out.append((V, F, U, C, 'dragon_fin', weights(V, True), None))
    # mane and beard: strands that lie back
    r = np.random.default_rng(9); B = Bag()
    for k in range(230):
        a = r.uniform(-1.9, 1.9); z = 10.25-r.random()**1.5*2.6; ra = float(np.interp(z, SPINE[:, 0], SPINE[:, 2])); y = back(z); p = np.array([math.sin(a)*ra*.95, y+math.cos(a)*ra*.95, z]); l = r.uniform(.45, 1.0)*(1 if z > 9 else .7); o = np.array([math.sin(a), math.cos(a)*.8+.15, 0])
        t = np.linspace(0, 1, 7)[:, None]; w = np.array([math.cos(a), -math.sin(a), 0])*.055; Q = p+o*l*.42*np.sin(t*2.1)+np.array([0, -.10, -1.])*l*t+np.array([0, .10*math.sin(k), 0])*t*t; s = (1-t**2.5); B.grid('dragon_mane', np.stack([Q-w*s, Q+o*.02*s, Q+w*s], 1), metres=.5)
    for k in range(46):
        x = r.uniform(-.17, .17); z = r.uniform(.5, 1.45); p = HEAD+(x, -.36+.05*abs(x)/.17, z); l = r.uniform(.25, .62); t = np.linspace(0, 1, 6)[:, None]; w = np.array([.028, 0, .02]); Q = p+np.array([x*.5, -1, -.45])*l*t+np.array([0, 0, .25])*l*t*t; B.grid('dragon_mane', np.stack([Q-w*(1-t**2), Q+w*(1-t**2)], 1), metres=.5)
    V, F, U, C = B.out()['dragon_mane']; w = weights(V, True); b = V[:, 1] < HEAD[1]-.30; w[b & (V[:, 2] > 10.3)] = np.eye(46)[25]; out.append((V, F, U, C, 'dragon_mane', w, None))
    # the two long whiskers from the upper lip
    for s, b in ((-1, 42), (1, 43)):
        t = np.linspace(0, 1, 26); p = HEAD+np.stack([s*(.21+.95*t**.8), .06+.25*np.sin(t*4.2)-.35*t, 1.88+.55*np.sin(t*2.4)-1.2*t*t], 1); B = Bag(); B.tube('dragon_whisker', p, .030*(1-t)+.004, 6, metres=.3); V, F, U, C = B.out()['dragon_whisker']
        w = np.zeros((len(V), 46)); k = np.repeat(t, 6)[:len(V)] if len(V) >= 156 else np.linspace(0, 1, len(V)); k = np.clip((np.linalg.norm(V-p[0], axis=1)-.25)/.5, 0, 1); w[:, b] = 1-k; w[:, b+2] = k; out.append((V, F, U, C, 'dragon_whisker', w, None))
    pics = {'dragon_skin': paint(), 'dragon_belly': belly()}
    return out, pics


MATS = dict(dragon_horn=dict(colour=lin(196, 178, 140), rough=.42), dragon_eye=dict(colour=lin(206, 122, 16), rough=.08, glow=.12), dragon_pupil=dict(colour=(.002, .002, .002), rough=.08), dragon_fin=dict(colour=lin(74, 30, 18), rough=.6), dragon_mane=dict(colour=lin(70, 34, 18), rough=.8), dragon_mouth=dict(colour=lin(122, 30, 26), rough=.35), dragon_whisker=dict(colour=lin(150, 108, 58), rough=.5))


def build_parts():
    """for looking at it alone"""
    pieces, pics = build_skin(); B = Bag()
    for V, F, U, C, m, W, N in pieces: B._put(m, V, F, U, C)
    return {'body': B}, pics


def build(M, clips=True):
    from pour import Pour, four, rows
    pieces, pics = build_skin(); J, parent = joints(); names = [f'b{i}' for i in range(46)]; names[10], names[24], names[25] = 'hips', 'head', 'jaw'; I = np.tile(np.eye(3), (1, 46, 1, 1)); q = []
    while len(q) < 46: q += [i for i in range(46) if i not in q and (parent[i] < 0 or parent[i] in q)]       # the reader wants a bone's parent before it: the tail runs the other way
    M.bones([names[i] for i in q], [q.index(parent[i]) if parent[i] >= 0 else -1 for i in q], rows(I, J[None], parent)[0][q]); P = Pour(M, MATS, pics)
    for V, F, U, C, m, W, N in pieces: P.mesh(V, F, U, C, m, bones=four(W[:, q]), split=75.)
    M.spot('mouth', 'head', (0, -.05, 1.95)); M.spot('breast', 'b15', (0, -1.0, .1)); M.spot('eye_l', 'head', (-.30, .285, .87))
    at = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'moves', 'dragon.npz')
    if clips and os.path.exists(at):
        z = np.load(at)
        for k in z.files: M.clip(k, z[k][::2][:, q], 15., k in ('prowl', 'stand'))      # it is slow and heavy: 15 a second are enough
