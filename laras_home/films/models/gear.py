"""What the two carry up the hill: rucksack with a rolled blanket, walking stick, her sunglasses, the rope and its hook, a knife, his notebook, a lamp.

Every thing is a list of (corners, faces, colour 0..1 linear, material word); metres, in the directions of the piece it hangs on (y up, z ahead, x to the right hand's side).
Origins: rucksack the chest piece's joint; stick, knife, hook, notebook, lamp the middle of the fist; sunglasses the head's joint at the neck.
"""
import glob
import os

import numpy as np

WORK = 'build/films/snow/baked'

CANVAS, STRAP, WOOL, WOOD, STEEL, BRASS, BLACK, PAPER, HEMP = ((.235, .135, .060), (.095, .050, .024), (.085, .100, .060), (.215, .115, .048), (.33, .35, .38),
                                                            (.46, .31, .11), (.018, .018, .020), (.62, .57, .45), (.40, .27, .12))


def _grid(nu, nv, ring=False):
    k = np.arange(nu*nv).reshape(nu, nv)
    if ring:
        k = np.concatenate([k, k[:, :1]], 1)
    a, b, c, d = k[:-1, :-1].ravel(), k[1:, :-1].ravel(), k[1:, 1:].ravel(), k[:-1, 1:].ravel()
    return np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, d], 1)])


def out(V, F):
    """the outside outwards, for closed shapes (setkit's left-handed rule: volume positive)"""
    a, b, c = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
    return V, F if np.einsum('ij,ij->', a, np.cross(b, c)) < 0 else F[:, ::-1]


def tube(path, r, sides=10, cap=True):
    P = np.asarray(path, float)
    r = np.broadcast_to(np.asarray(r, float), (len(P),))
    T = np.gradient(P, axis=0)
    T /= np.linalg.norm(T, axis=1, keepdims=True)+1e-12
    n = np.cross(T[0], [.31, 1., .17])
    n /= np.linalg.norm(n)
    V = []
    a = np.arange(sides)*2*np.pi/sides
    for p, t, q in zip(P, T, r):
        n = n-t*(n@t)
        n /= np.linalg.norm(n)
        b = np.cross(t, n)
        V.append(p+q*(np.cos(a)[:, None]*n+np.sin(a)[:, None]*b))
    F = [_grid(len(P), sides, True)]
    V = np.concatenate(V)
    if cap:
        for i, at in ((0, P[0]), (len(P)-1, P[-1])):
            k = len(V)
            V = np.concatenate([V, at[None]])
            j = np.arange(sides)
            F.append(np.stack([np.full(sides, k), i*sides+j, i*sides+(j+1) % sides], 1) if i else np.stack([np.full(sides, k), (j+1) % sides, j], 1))
    return out(V, np.concatenate(F))


def soft(cx, cy, cz, w, h, d, n=4., nu=20, nv=28, dent=0., seed=1):
    """a stuffed box: super-ellipsoid with some lumps"""
    a, b = np.linspace(-np.pi/2, np.pi/2, nu), np.arange(nv)*2*np.pi/nv
    A, B = np.meshgrid(a, b, indexing='ij')
    p = lambda t: np.sign(t)*np.abs(t)**(2/n)
    x, y, z = p(np.cos(A))*p(np.cos(B)), p(np.sin(A)), p(np.cos(A))*p(np.sin(B))
    if dent:
        r = np.random.default_rng(seed).uniform(0, 6.28, 6)
        q = 1+dent*(np.sin(3.1*x*2+r[0])*np.sin(2.7*y*2+r[1])+.6*np.sin(5.3*y+r[2])*np.sin(4.1*z*2+r[3]))
        x, z = x*q, z*q
    V = np.stack([cx+x*w/2, cy+y*h/2, cz+z*d/2], -1).reshape(-1, 3)
    return out(V, _grid(nu, nv, True))


def rucksack():
    """high, of waxed canvas, two side pockets, a flap with two straps, a blanket rolled on top; the straps go over his shoulders"""
    T = [(*soft(0, .16, -.265, .37, .50, .235, 4.5, dent=.025), CANVAS, 'canvas'), (*soft(0, .385, -.262, .395, .125, .262, 5, dent=.02, seed=4), np.array(CANVAS)*1.18, 'canvas'),
         (*soft(0, .06, -.395, .25, .22, .075, 4, seed=5, dent=.02), np.array(CANVAS)*.9, 'canvas')]
    for s in (-1, 1):
        T.append((*soft(s*.215, .06, -.265, .085, .24, .16, 3.5, seed=6+s, dent=.02), np.array(CANVAS)*.92, 'canvas'))
        T.append((*tube([(s*.085, .445, -.20), (s*.085, .452, -.33), (s*.085, .40, -.402), (s*.085, .20, -.392), (s*.085, .10, -.436)], .011, 6), STRAP, 'leather'))
        T.append((*soft(s*.085, .235, -.397, .035, .035, .014, 5, 8, 12), BRASS, 'metal'))
        t = np.linspace(0, 1, 15)                       # over the shoulder, down the front, back under the arm
        path = np.stack([s*(.105+.035*np.sin(t*np.pi)+.05*t), .40+.085*np.sin(t*np.pi*.62)-.50*t**1.7, -.17+.335*np.sin(t*np.pi)**.8], 1)
        T.append((*tube(path, .017, 8), STRAP, 'leather'))
        T.append((*tube([(s*.17, .50, -.27+.088*np.cos(a)) if False else (s*.17, .505+.098*np.sin(a), -.262+.098*np.cos(a)) for a in np.linspace(0, 6.283, 17)], .010, 6, False), STRAP, 'leather'))
    x = np.linspace(-.275, .275, 9)
    T.append((*tube(np.stack([x, .505+0*x, -.262+0*x], 1), .086+.006*np.cos(x*30), 18), WOOL, 'wool'))
    for s in (-1, 1):                                   # the roll's spiral ends
        a = np.linspace(0, 6.283*2.6, 40)
        T.append((*tube(np.stack([np.full(40, s*.278), .505+(.012+.0043*a)*np.sin(a), -.262+(.012+.0043*a)*np.cos(a)], 1), .0055, 5), np.array(WOOL)*.6, 'wool'))
    return T


def stick(length=1.62, grip=.94):
    """ash, bent a little, an iron point; the fist holds it `grip` above the point"""
    y = np.linspace(-grip, length-grip, 14)
    p = np.stack([.006*np.sin(y*3.1+1), y, .005*np.sin(y*4.7)], 1)
    r = np.linspace(.0160, .0230, 14)+.0016*np.sin(np.arange(14)*2.3)
    return [(*tube(p, r, 9), WOOD, 'wood'), (*soft(p[-1, 0], y[-1]+.012, p[-1, 2], .046, .050, .046, 2.2, 12, 14), np.array(WOOD)*.8, 'wood'),
            (*tube([(p[0, 0], -grip+.05, p[0, 2]), (p[0, 0], -grip-.035, p[0, 2])], [.0125, .004], 8), STEEL, 'metal')]


def sunglasses():
    """small round dark red glasses in a thin wire frame; on the head: eyes about .090 up, .135 ahead, .034 aside"""
    T = []
    for s in (-1, 1):
        a = np.arange(20)*2*np.pi/20
        c = np.array([s*.0345, .0845, .1395])
        rim = c+np.stack([.0280*np.cos(a), .0238*np.sin(a), -.0045*np.abs(np.cos(a))*(np.cos(a)*s > 0)], 1)
        T.append((*tube(np.concatenate([rim, rim[:2]]), .0016, 6, False), STEEL, 'metal'))
        V = np.concatenate([[c+[0, 0, .003]], rim])
        F = np.array([[0, k+1, (k+1) % 20+1] for k in range(20)])
        T.append((V, F if -np.cross(V[F[0, 1]]-V[0], V[F[0, 2]]-V[0])[2] > 0 else F[:, ::-1], (.060, .008, .008), 'lens'))
        T.append((*tube([c+[s*.0280, .004, -.006], (s*.080, .092, .100), (s*.090, .094, .030), (s*.087, .084, -.004)], .0015, 6), STEEL, 'metal'))
    T.append((*tube([(-.0070, .0885, .1400), (0, .0925, .1425), (.0070, .0885, .1400)], .0015, 6), STEEL, 'metal'))
    return T


def hook():
    """a three-armed climbing hook; the eye for the rope below at the origin"""
    IRON = (.060, .058, .060)
    T = [(*tube([(0, .02, 0), (0, .20, 0)], .0105, 10), IRON, 'metal')]
    a = np.linspace(0, 6.283, 17)
    T.append((*tube(np.stack([.020*np.cos(a), .020*np.sin(a), 0*a], 1), .006, 8, False), IRON, 'metal'))
    for k in range(3):
        t = np.linspace(0, 1, 14)
        r = .105*np.sin(t*np.pi*.93)**.9
        y = .185+.055*np.sin(t*np.pi*.5)-.150*t**1.5
        c, s = np.cos(k*2.094+.4), np.sin(k*2.094+.4)
        T.append((*tube(np.stack([r*1.0*c+t*.045*c, y, r*s+t*.045*s], 1), np.linspace(.0095, .0025, 14), 8), IRON, 'metal'))
    return T


def rope(points, r=.0115, lay=.052, sides=9):
    """a laid rope along points, three strands that turn round each other"""
    P = np.asarray(points, float)
    L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
    n = max(4, min(700, int(L[-1]/(lay/6))))
    q = np.stack([np.interp(np.linspace(0, L[-1], n), L, P[:, k]) for k in range(3)], 1)
    T = np.gradient(q, axis=0)
    T /= np.linalg.norm(T, axis=1, keepdims=True)
    u = np.cross(T, [.13, .97, .21])
    u /= np.linalg.norm(u, axis=1, keepdims=True)
    v = np.cross(T, u)
    s = np.linspace(0, L[-1], n)*2*np.pi/lay
    return [(*tube(q+.52*r*(np.cos(s+k*2.094)[:, None]*u+np.sin(s+k*2.094)[:, None]*v), r*.56, sides), HEMP, 'hemp') for k in range(3)]


def knife():
    y = np.array([.055, .10, .16, .20, .225])
    w = np.array([.013, .0145, .0125, .008, .0006])
    V = np.concatenate([np.stack([0*y+.0018*(1-(y-.05)/.18), y, -w], 1), np.stack([0*y-.0018*(1-(y-.05)/.18), y, -w], 1), np.stack([0*y, y, w], 1)])
    F = []
    n = len(y)
    for i in range(n-1):
        for a, b in ((0, 2), (2, 1), (1, 0)):
            F += [(a*n+i, b*n+i, b*n+i+1), (a*n+i, b*n+i+1, a*n+i+1)]
    return [(*out(V, np.array(F)), STEEL, 'metal'), (*soft(0, .0, 0, .024, .105, .032, 3, 14, 14), np.array(WOOD)*.45, 'wood'), (*soft(0, .053, 0, .016, .010, .052, 4, 8, 12), BRASS, 'metal')]


def notebook():
    """a small account book, open, a pencil in it"""
    T = []
    for s in (-1, 1):
        T.append((*soft(s*.052, .012, .02, .100, .012, .145, 9, 8, 24), PAPER, 'paper'))
        T.append((*soft(s*.054, .004, .02, .108, .006, .153, 9, 8, 24), (.16, .03, .03), 'leather'))
    T.append((*tube([(.02, .026, -.03), (.075, .024, .075)], .0035, 6), (.52, .33, .05), 'wood'))
    return T


def lamp():
    """a hurricane lamp for the night: held by its bow"""
    t = np.linspace(0, np.pi, 14)
    T = [(*tube(np.stack([.068*np.cos(t), -.135+.135*np.sin(t), 0*t], 1), .0025, 6), STEEL, 'metal')]
    prof = [(.0, -.36), (.062, -.36), (.066, -.345), (.060, -.300), (.030, -.288), (.030, -.275)]
    a = np.arange(24)*2*np.pi/24
    ring = lambda pr: out(np.concatenate([np.stack([r*np.cos(a), 0*a+y, r*np.sin(a)], 1) for r, y in pr]), _grid(len(pr), 24, True))
    T.append((*ring(prof), (.09, .10, .06), 'metal'))
    T.append((*ring([(.0, -.150), (.026, -.150), (.034, -.165), (.040, -.180), (.030, -.186)]), (.09, .10, .06), 'metal'))
    T.append((*ring([(.030, -.275), (.043, -.255), (.046, -.230), (.040, -.200), (.030, -.186)]), (.95, .62, .25), 'flame'))
    for s in (-1, 1):
        T.append((*tube([(s*.052, -.335, 0), (s*.062, -.25, 0), (s*.055, -.17, 0), (s*.030, -.158, 0)], .0045, 7), (.09, .10, .06), 'metal'))
    return T


THINGS = dict(rucksack=rucksack, stick=stick, sunglasses=sunglasses, hook=hook, knife=knife, notebook=notebook, lamp=lamp)


ROUGH = dict(canvas=.86, leather=.55, metal=.34, wool=.95, wood=.6, lens=.08, hemp=.9, paper=.9, flame=.5)
SPOTS = dict(rucksack=(('blanket', (0, .505, -.262)),), stick=(('point', (0, -.975, 0)),), hook=(('eye', (0, 0, 0)), ('crown', (0, .19, 0))), knife=(('tip', (0, .225, 0)),),
             lamp=(('flame', (0, -.23, 0)),))


def into(M, name):
    """a thing of the list as a model of the film: one material a kind and colour"""
    known = {}
    for V, F, c, m in THINGS[name]():
        c = tuple(np.round(np.asarray(c, float), 4))
        if (m, c) not in known:
            known[m, c] = M.material(f'{m}{len(known)}', colour=c, rough=ROUGH[m], metal=1. if m == 'metal' else 0., emit=2.5 if m == 'flame' else 0.)
        M.mesh(V, F, known[m, c], smooth_=60)
    for n, at in SPOTS.get(name, ()):
        M.spot(n, 'root', at)
    for q in sorted(glob.glob(os.path.join(WORK, name+'_s[0-9][0-9].npz'))):       # where it is in each shot, in the frame of the one who has it
        M.clip('bc_'+q[-7:-4], np.load(q)['rows'][:, None], 30.)
