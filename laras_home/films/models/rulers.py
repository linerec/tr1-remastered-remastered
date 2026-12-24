"""The two judges of prison.film (black shadows in FILM3's `before_khamoon`): Qualopec, narrow, with a tall plain crown out of which light
falls; Tihocan, broad, with a collar as wide as his arms and a bull's horns turned down. Nobody sees a face: they wear plates of bronze.
Clothes and body as elders.py makes them (30 joints of the pack; its axes: x to his left, y up, z ahead), hands of the pack in bronze.

    rulers.model(M, 'qualopec')         clips out of films/moves/NAME.npz, spots eye, eyes, neck, hand_l, hand_r, belt, crown"""
import math
import os
import sys

import numpy as np

import elders
from art4 import art, grey
from elders import B, Figure, ease, near_weights
from modelkit import BOTH_SIDES, GLOW
from pour import Pour, four, rows
from setkit import tiling
from shapes import Bag

BODY = 'Male_Adult_10'
SCALE = dict(qualopec=1.115, tihocan=1.075)
MATS = dict(bronze=dict(colour=(.200, .135, .072), rough=.42, metal=.85), edge=dict(colour=(.52, .35, .15), rough=.28, metal=.95), under=dict(colour=(.035, .030, .032), rough=.8),
            cord=dict(colour=(.34, .20, .09), rough=.85), crystal=dict(colour=(.30, 1., .55), rough=.05, glow=3.2), slit=dict(colour=(.24, 1., .50), rough=.05, glow=2.6),
            fire=dict(colour=(1., .74, .36), rough=.5, glow=5.0))


def pictures():
    c, b, s = art('mantle_cloth'), art('bronze_plate'), art('collar_scales', 1024, 'L')
    n = len(s)
    age = tiling(n, 31, 2.2, 1, 60)[..., None]
    plate = np.array([.23, .155, .082], np.float32)*(1+.10*age)*(.55+.65*s[..., None])
    old = b*np.array([1.9, 1.55, 1.15], np.float32)
    return dict(mantle=dict(colour=np.clip(c*1.12, 0, 1), high=grey(c), rough=.86, relief=.002, metres=1., flags=BOTH_SIDES), scales=dict(colour=np.clip(plate+.25*old*(1-s[..., None]), 0, 1), high=s, rough=np.clip(.62-.28*s, .2, .9), metal=.8, relief=.012, metres=.30),
                cast=dict(colour=np.clip(old, 0, 1), high=grey(b), rough=np.clip(.62-.20*grey(b), .3, .9), metal=.75, relief=.004, metres=.6))


def mask(name, box, wide, high, deep, bend):
    """A plate out of its height picture: corners over a grid, cut out where the picture is black, bent round the head. -> V (middle 0, x right, z ahead), F, uv, the picture"""
    h = art(name, 512, 'L', box)
    h = np.clip((h-.03)/.97, 0, 1)
    n, m = 110, max(24, int(110*wide/high))
    y, x = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, m), indexing='ij')
    from scipy import ndimage
    soft = ndimage.gaussian_filter(h, 1.6)
    at = lambda q: q[np.minimum((y*511).astype(int), 511), np.minimum((x*511).astype(int), 511)]
    z = at(soft)
    X, Y = (x-.5)*wide, (.5-y)*high
    V = np.stack([X, Y, deep*z-bend*(X/(wide/2))**2-bend*.35*(Y/(high/2))**2], -1).reshape(-1, 3)
    i = (np.arange(n-1)[:, None]*m+np.arange(m-1)[None]).ravel()
    F = np.concatenate([np.stack([i, i+m, i+m+1], 1), np.stack([i, i+m+1, i+1], 1)])
    solid = at(ndimage.gaussian_filter((h > .05).astype(np.float32), 1.)).ravel() > .5
    F = F[solid[F].all(1)]
    uv = np.stack([x, y], -1).reshape(-1, 2)
    tone = np.array([.44, .30, .145], np.float32)*(.45+.75*h[..., None])*(1+.07*tiling(512, 5, 2.0, 2, 80)[..., None])
    return V, F, uv, dict(colour=np.clip(tone, 0, 1), high=ndimage.gaussian_filter(h, .7), rough=np.clip(.55-.22*h, .2, .9), metal=.9, relief=.02, metres=wide)


def make(name):
    os.environ.setdefault('TRR_ROCKETBOX', 'build/rocketbox')
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'city'))
    import rocketbox as X
    a = X.avatar(BODY, 'build/people')
    f = Figure(a, 41 if name == 'qualopec' else 77)
    j, pics, spots = a['j'], pictures(), {}
    # hands (and the wrists): the pack's own, cast in bronze
    w, t = a['w'], a['t']
    for s in ('L ', 'R '):
        hand = w[:, [B[s+q] for q in ('Hand', 'Finger2', 'Finger21', 'Finger0', 'Finger01')]].sum(1)
        F = t[(a['part'][t[:, 0]] == 0) & (hand[t].min(1) > .02)]
        k, F2 = np.unique(F, return_inverse=True)
        f.parts.append((a['v'][k], F2.reshape(-1, 3), a['v'][k][:, :2]*3, np.ones((len(k), 3)), 'cast', w[k]))
    head = j[B['Head']]
    face = (a['face']['LEye']+a['face']['REye'])/2 if 'LEye' in a.get('face', {}) else head+(0, .08, .09)
    R = Bag()                                                      # all that is stiff on the head
    skull = face+np.array([0, .035, -.088])
    wide = name == 'tihocan'
    # a hood of bronze down to the shoulders, open where the plate sits
    prof = [(.074, -.215), (.082, -.17), (.088, -.12), (.097, -.06), (.103, 0.), (.101, .05), (.088, .095), (.060, .125), (.0, .136)]
    G = []
    ang = np.linspace(0, 2*math.pi, 40, endpoint=False)
    for r, h in prof:
        G.append(np.stack([skull[0]+r*.90*np.sin(ang), np.full(40, skull[1]+h), skull[2]+r*1.06*np.cos(ang)], 1))
    R.grid('cast', np.array(G), close=True, metres=.6)
    if not wide:                                                   # ---------------------------------------- the first
        ys, G = f.shell('mantle', (1, 1, 1), f.neck+.02, .025, off=.010, flare=.050, fold=.55, metres=1.)
        f.belt(ys, G, 'cast', (1, 1, 1), .030, .015)
        for s in ('L', 'R'):
            f.sleeve(s, 'mantle', (1, 1, 1), (.078, .066, .060, .058), .12, .97, 1.)
            f.shoe(s, 'under', (1, 1, 1))
        yoke(f, 'scales', .235, .175, .115, .030)
        # a stole: two bands from the yoke to the shins, with an edge
        for q in (-1, 1):
            u = np.linspace(-1, 1, 5)
            P = []
            for y in np.linspace(f.neck-.10, .30, 34):
                k = int(np.argmin(np.abs(ys-y)))
                b = q*(.055+.030*np.clip((f.waist-y)/.8, 0, 1))
                o = f.c.axis(max(y, .5))
                row = []
                for v in u:
                    x = b+v*.030
                    i = int(np.argmin(np.where(G[k][:, 2] > o[1], np.abs(G[k][:, 0]-x), 9)))
                    row.append((x, y, G[k][i, 2]+.012+.004*(1-v*v)))
                P.append(row)
            P = np.array(P)
            f.add(P, f.weights(P.reshape(-1, 3)), 'scales', (1, 1, 1), .30, close=False)
        # knotted cords at the belt: what has been counted
        r = np.random.default_rng(6)
        for i in range(9):
            a_ = .55+.16*i+r.uniform(-.03, .03)
            k = int(np.argmin(np.abs(f.ang-a_)))
            y0 = f.waist-.02
            long_ = r.uniform(.42, .78)
            p = []
            for y in np.linspace(y0, y0-long_, 22):
                m = int(np.argmin(np.abs(ys-y)))
                o = f.c.axis(max(y, .5))
                d = G[m][k]-np.array([o[0], y, o[1]])
                p.append(np.array([o[0], y, o[1]])+d*(1+.022/np.linalg.norm(d)))
            p = np.array(p)
            knots = np.full(22, .0045)
            for at in r.choice(np.arange(3, 21), 5, replace=False):
                knots[at] = .0105
            C = Bag()
            C.tube('cord', p, knots, 6, tint=[(1, 1, 1), (1.5, .55, .35), (.6, .75, .9)][i % 3])
            for m, (V, F, U, T) in C.out().items():
                f.parts.append((V, F, U, T, m, f.weights(V)))
        V, F, U, pics['plate_q'] = mask('face_plate_qualopec', (.355, .035, .645, .965), .150, .335, .050, .030)
        at = face+np.array([0, .012, .030])
        R._put('plate_q', V+at, F, U, (1, 1, 1))
        hole = at+np.array([0, .335*(.5-(.290-.035)/.93), .030])
        R.lathe('crystal', [(0, -.012), (.011, -.008), (.0145, 0), (.011, .009), (0, .013)], 16, at=hole, axis='z')
        spots['eye'] = ('Head', hole)
        # the crown: a plain chimney of bronze, a rim, the light in it
        c = skull+np.array([0, .070, -.010])
        R.lathe('cast', [(.098, -.03), (.104, .00), (.096, .03), (.082, .10), (.074, .24), (.071, .44), (.073, .52), (.080, .555), (.080, .570), (.066, .570), (.063, .52), (.060, .40)], 36, at=c, metres=.6)
        for h, q in ((.004, .105), (.17, .0795), (.34, .0735), (.56, .081)):
            R.tube('edge', [c+np.array([q*math.sin(e), h, q*math.cos(e)]) for e in np.linspace(0, 2*math.pi, 40, endpoint=False)], .0045, 6, close=True)
        R.lathe('fire', [(0, .44), (.062, .44)], 24, at=c)
        spots['crown'] = ('Head', c+np.array([0, .60, 0]))
    else:                                                          # ---------------------------------------- the second
        ys, G = f.shell('mantle', (1, 1, 1), f.neck+.02, .020, off=.026, flare=.135, fold=1.0, metres=1.)
        f.belt(ys, G, 'cast', (1, 1, 1), .045, .022)
        for s in ('L', 'R'):
            f.sleeve(s, 'mantle', (1, 1, 1), (.092, .084, .080, .074), .55, .90, 1.)
            f.shoe(s, 'under', (1, 1, 1))
        yoke(f, 'scales', .455, .215, .075, .042)
        # the mantle behind, from the collar to the ground and a little further
        n = 21
        u = np.linspace(-1, 1, n)
        P = []
        for t_ in np.linspace(0, 1, 30):
            y = f.neck-.055-t_*(f.neck-.075)
            wdt = .33+.16*t_
            z = -.150-.11*math.sin(min(t_*2.2, 1.5))-.20*t_**2
            P.append(np.stack([u*wdt, np.full(n, y)-.035*u*u*(1-t_), z+.13*u*u*(1-t_*.5)+(.010+.040*t_)*np.sin(u*8+t_*2.5)+.02*np.sin(u*19+1)*t_], 1))
        P = np.array(P)
        W = np.zeros((P.shape[0]*n, 30))
        t_ = np.repeat(np.linspace(0, 1, 30), n)
        W[:, B['Spine2']] = 1-ease(t_*1.3)
        W[:, B['Pelvis']] = ease(t_*1.3)
        f.add(P, W, 'mantle', (.8, .8, .8), 1., close=False)
        V, F, U, pics['plate_t'] = mask('face_plate_tihocan', (.095, .055, .905, .945), .235, .240, .052, .055)
        at = face+np.array([0, -.018, .040])
        R._put('plate_t', V+at, F, U, (1, 1, 1))
        y = .240*(.5-(.352-.055)/.89)
        for q in np.linspace(-.066, .066, 9):
            pass
        s = np.linspace(-.074, .074, 15)
        for h in (-.0032, .0032):                                  # behind the slit a line of light
            R.grid('slit', np.array([[at+np.array([x, y+h+e, .012-.055*(x/.1175)**2*.8]) for x in s] for e in (-.0024, .0024)]))
        spots['eyes'] = ('Head', at+np.array([0, y, .02]))
        for q in (-1, 1):                                          # the horns, turned down
            h = np.array([(.088, .058, -.01), (.165, .092, -.02), (.232, .078, -.012), (.268, .020, .004), (.272, -.052, .024), (.250, -.112, .046)])
            p = skull+h*(q, 1, 1)
            k = np.linspace(0, 1, 26)
            g = np.stack([np.interp(k, np.linspace(0, 1, 6), p[:, i]) for i in range(3)], 1)
            from scipy import ndimage
            g[1:-1] = ndimage.gaussian_filter1d(g, 1.8, axis=0, mode='nearest')[1:-1]
            R.tube('cast', g, .034*(1-k**1.6)+.004, 14, metres=.6)
            for m in (.03, .10, .17):
                i = int(m*25)
                R.tube('edge', ring_round(g[i], g[i+1]-g[i], .036*(1-m**1.6)+.004), .004, 6, close=True)
    f.rigid(R, 'Head')
    spots['neck'] = ('Neck', j[B['Neck']]+np.array([0, -.03, .09]))
    spots['belt'] = ('Pelvis', np.array([j[B['Pelvis'], 0], f.waist, f.c.axis(f.waist)[1]+.16]))
    return dict(parts=f.parts, pictures=pics, j=j, r=a['r'], spots=spots)


def ring_round(p, d, r, n=22):
    d = d/np.linalg.norm(d)
    u = np.cross(d, (0, 0, 1.))
    u /= np.linalg.norm(u)
    v = np.cross(d, u)
    return [p+r*(math.cos(a)*u+math.sin(a)*v) for a in np.linspace(0, 2*math.pi, n, endpoint=False)]


def yoke(f, m, wide, deep, drop, rise):
    """A collar of plates from the neck out over the shoulders: wide to the sides, deep before and behind; stiff, with a bronze edge."""
    a = np.linspace(0, 2*math.pi, 64, endpoint=False)
    o = np.array([0, f.neck+.018, f.c.axis(f.neck)[1]])
    G = []
    for t in np.linspace(0, 1, 12):
        rx, rz = .078+(wide-.078)*t, .080+(deep-.080)*t
        y = rise*math.sin(math.pi*min(t*1.15, 1))-drop*t**1.7
        G.append(np.stack([o[0]+rx*np.sin(a), np.full(64, o[1]+y)-.030*t*np.cos(a)**2, o[2]+rz*np.cos(a)], 1))
    G = np.array(G)
    W = np.zeros((G.shape[0]*64, 30))
    side = np.clip(np.abs(G[..., 0]).ravel()-.16, 0, .3)/.3*.35
    W[:, B['Spine2']] = 1-side
    for s, q in (('L', 1), ('R', -1)):
        W[:, B[s+' Clavicle']] = side*(G[..., 0].ravel()*q > 0)
    W /= W.sum(1, keepdims=True)
    f.add(G, W, m, (1, 1, 1), .30)
    f.add(G-np.array([0, .012, 0]), W, 'under', (1, 1, 1), .30)
    E = Bag()
    E.tube('edge', G[-1], .008, 8, close=True)
    for mm, (V, F, U, C) in E.out().items():
        f.parts.append((V, F, U, C, mm, near_weights(V, G[-1], W.reshape(12, 64, 30)[-1], 2)))


def model(M, name):
    f = make(name)
    import rocketbox as X
    k = SCALE[name]
    S = np.diag([-1., 1, 1])
    parent = list(X.PARENT)
    j = f['j']*[-1, 1, 1]*k
    M.bones([n.replace(' ', '_') for n in B], parent, rows((S@f['r']@S)[None], j[None], parent)[0])
    P = Pour(M, MATS, f['pictures'])
    for V, F, U, C, m, W in f['parts']:
        if m in ('crystal', 'slit', 'fire'):
            q = MATS[m]
            if m not in M.names:
                M.material(m, colour=q['colour'], emit=q['glow'], flags=GLOW | BOTH_SIDES)
            M.mesh(V*[-1, 1, 1]*k, np.asarray(F)[:, ::-1], m, bones=four(W))
            continue
        P.mesh(V*[-1, 1, 1]*k, np.asarray(F)[:, ::-1], U, C, m, bones=four(W), split=62.)
    r = S@f['r']@S
    for side, spot in (('R', 'hand_r'), ('L', 'hand_l')):          # the palm: beyond the wrist as the forearm goes, in the hand's own axes
        h, e = B[side+' Hand'], B[side+' Forearm']
        way = (j[h]-j[e])/np.linalg.norm(j[h]-j[e])
        M.spot(spot, side+'_Hand', r[h].T@(way*.085*k))
    for n, (bone, at) in f['spots'].items():
        i = B[bone]
        M.spot(n, bone.replace(' ', '_'), r[i].T@(np.asarray(at)*[-1, 1, 1]*k-j[i]))
    at = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'moves', name+'.npz')
    if os.path.exists(at):
        z = np.load(at)
        for c in z.files:
            if not c.endswith('_loop'):
                M.clip(c, z[c], 30., c+'_loop' in z.files)
