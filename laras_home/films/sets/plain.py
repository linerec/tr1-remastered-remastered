"""The field of `ancient.film` at the end of day: grass to the knee, low hills, the Wall far off, the sun behind everything. x east, y up, z towards the sunset.
Five places along x, 120 m apart, each its own shots: PINE 0 | RANKS 120 | AFTER 240 | GUN 360 | WATCH 480."""
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..'), os.path.join(HERE, '..', 'models')]
import pictures as pic                                      # noqa: E402
import warhorse                                             # noqa: E402
from longwall import Run, tower                             # noqa: E402
from shapes import Bag, lin, rough, smooth, spline, turned  # noqa: E402
from facing import emit                                     # noqa: E402
from growth import pine, reed                               # noqa: E402

PINE, RANKS, AFTER, GUN, WATCH = 0., 120., 240., 360., 480.
RINGS = [(300, 3.), (1200, 15.)]
LIES = 244.1, 5.9                                           # the old man of the end
SIDE = 512
WALL = [(300, 700, 34), (420, 640, 48), (520, 640, 58), (640, 700, 50), (760, 800, 66), (900, 900, 60)]


def land(x, z):
    p = np.stack(np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)), -1); x, z = p[..., 0], p[..., 1]
    h = rough(p, 61, 90, .9)+rough(p, 62, 21, .22)
    near = np.min([np.hypot(x-c, (z-6)*.8) for c in (PINE, RANKS, AFTER, GUN)], axis=0); h = h*smooth((near-14)/34)+.05*rough(p, 67, 5, 1.)*(1-smooth((near-14)/34))      # level where people stand and lenses look
    h = h+smooth((z-140)/420)*(16+rough(p, 63, 260, 17)+rough(p, 64, 90, 4))
    h = h+30*np.exp(-(((x-560)/260)**2+((z-690)/120)**2))
    h = h+4.5*np.exp(-(((x-WATCH-14)/22)**2+((z-34)/16)**2))              # the watchtower's mound
    return h


def wheel(B, at, r=.95, turn=0., tilt=0., broken=0., m='cart'):
    """a cart's wheel: felloes, eighteen spokes, a long hub; it stands across x, turned about y, laid over by tilt"""
    W = Bag(); a = np.linspace(0, 2*math.pi, 37)[:-1]; P = np.stack([np.zeros(36), r*np.cos(a), r*np.sin(a)], 1); keep = P
    ring = np.array([[(x, (r+dr)*math.cos(b), (r+dr)*math.sin(b)) for x, dr in ((-.05, -.06), (.05, -.06), (.05, .05), (-.05, .05))] for b in np.r_[a, a[:1]]][int(36*broken*.0):37-int(36*broken)]); W.grid(m, ring, close=True, metres=.7)
    for k in range(18):
        if k/18 > 1-broken+.02: continue
        b = 2*math.pi*k/18+.08; W.tube(m, [(0, .11*math.cos(b), .11*math.sin(b)), (0, (r-.03)*math.cos(b), (r-.03)*math.sin(b))], (.034, .024), 6, metres=.7)
    W.lathe(m, [(0, -.26), (.075, -.26), (.09, -.12), (.14, -.05), (.14, .05), (.09, .12), (.075, .26), (0, .26)], 16, axis='x', metres=.7)
    c, s = math.cos(math.radians(tilt)), math.sin(math.radians(tilt)); T = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]]); y = math.radians(turn); Y = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]]); B.add(W, at=at, matrix=Y@T)


def cart(B, at, turn):
    """a war cart gone down on one side: frame, rails, shafts in the air, one wheel under it, the other against it"""
    C = Bag(); m = 'cart'
    for x in (-.62, .62): C.box(m, (x-.05, -.06, -1.25), (x+.05, .06, 1.25), metres=.8)
    for z in np.linspace(-1.2, 1.2, 8): C.box(m, (-.66, .05, z-.13), (.66, .09, z+.13), metres=.8)
    for x in (-.62, .62):
        for z in np.linspace(-1.2, 1.2, 6): C.box(m, (x-.025, .05, z-.025), (x+.025, .60, z+.025), metres=.8)
        C.box(m, (x-.035, .58, -1.28), (x+.035, .64, 1.28), metres=.8); C.box(m, (x-.02, .32, -1.25), (x+.02, .37, 1.25), metres=.8)
        C.tube(m, [(x*.95, 0, 1.2), (x*.85, .05, 2.2), (x*.62, .22, 3.1)], (.05, .045, .03), 8, metres=.8)
    a = math.radians(-13); b = math.radians(10); X = np.array([[math.cos(a), -math.sin(a), 0], [math.sin(a), math.cos(a), 0], [0, 0, 1]]); Z = np.array([[1, 0, 0], [0, math.cos(b), -math.sin(b)], [0, math.sin(b), math.cos(b)]]); y = math.radians(turn); Y = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    B.add(C, at=np.array(at)+(0, .78, 0), matrix=Y@X@Z); wheel(B, np.array(at)+Y@np.array([-.86, .86, -.15]), turn=turn, tilt=-8); wheel(B, np.array(at)+Y@np.array([1.0, .50, -.35]), turn=turn+14, tilt=32, broken=.22)


def banner(B, at, turn, high=5.2, seed=1, cloth='flag', torn=0.):
    """a long flag hung along its pole, as armies had them; the sign is on the picture"""
    p = np.zeros(3); B.tube('shaft', [p, p+(0, high, 0)], .032, 8, metres=1.); B.lathe('gold', [(0, 0), (.05, .04), (.03, .12), (.055, .18), (0, .30)], 10, at=p+(0, high, 0))
    n, k = 22, 10; u, v = np.meshgrid(np.linspace(0, 1, k), np.linspace(0, 1, n)); w, h = 1.05, 2.7; f = .16*np.sin(u*3.4+v*4.2+seed)*u+.06*np.sin(u*8+v*3)*u; P = np.stack([u*w*(1-.05*v), -v*h-.05*u*u, f], -1)
    if torn: P[-6:, 5:] = P[-6:, 5:5+1]*.6+P[-6:, 5:]*.4
    return P


def sign_cloth():
    """red silk, a black border, the commander's sign 帥 in black brush strokes; nothing else"""
    from PIL import Image, ImageDraw, ImageFont
    n = 1024; c = np.asarray(pic.cloth((150, 26, 20), 85, n)['colour'], float); im = Image.new('L', (n, n), 0); ImageDraw.Draw(im).text((n*.50, n*.40), '\u5e25', font=ImageFont.truetype(os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts', 'batang.ttc'), 640), fill=255, anchor='mm', stroke_width=14, stroke_fill=255)
    g = np.asarray(im.resize((n, int(n*.42))).resize((n, n)) if False else im, float)/255; yy, xx = np.mgrid[0:n, 0:n]; dx, dy = (pic.field(n, 2., 86)-.5)*26, (pic.field(n, 2., 87)-.5)*26
    g = g[np.clip(yy+dy, 0, n-1).astype(int), np.clip(xx+dx, 0, n-1).astype(int)]; g = np.clip((pic.blur(g, 3.)-.45)*6, 0, 1); dry = pic.field(n, 1.1, 88, low=20, stretch=(6., 1)); g = g*np.clip((dry-.10)*7, .35, 1)
    c = pic.mix(c, (18, 12, 10), g); b = np.minimum(np.minimum(xx, n-1-xx)/n*1.05, np.minimum(yy, n-1-yy)/n*2.7)
    c = pic.mix(c, (26, 18, 14), np.clip((.075-b)*200, 0, 1)); return pic.u8(c)


def cannon(B, at, turn):
    """a bronze gun on a timber cradle behind wicker and earth"""
    G = Bag(); prof = [(0, -1.02), (.07, -1.00), (.05, -.92), (.17, -.88), (.21, -.84), (.21, -.70), (.18, -.68), (.18, -.30), (.205, -.28), (.205, -.18), (.165, -.16), (.150, .45), (.175, .47), (.175, .55), (.145, .57), (.135, 1.05), (.17, 1.10), (.18, 1.20), (.15, 1.24), (.075, 1.24), (.07, .9)]
    G.lathe('bronze', prof, 28, axis='z', metres=1.); K = Bag(); e = math.radians(-14); X = np.array([[1, 0, 0], [0, math.cos(e), -math.sin(e)], [0, math.sin(e), math.cos(e)]]); K.add(G, at=(0, 1.02, 0), matrix=X)
    for x in (-.30, .30): K.box('cart', (x-.07, .30, -1.0), (x+.07, .92, .55), metres=.8); wheel(K, (x*2.1, .42, .15), .42)
    K.box('cart', (-.36, .26, -.9), (.36, .40, -.6), metres=.8); K.box('cart', (-.36, .26, .2), (.36, .40, .5), metres=.8); B.add(K, at=at, turn=turn)


def gabion(B, at, r=.45, h=.95, seed=1):
    q = np.random.default_rng(seed); t = np.linspace(0, 1, 41); B.lathe('cart', [(r*(1+.05*math.sin(math.pi*u))+.017*abs(math.sin(math.pi*10*u)), h*u) for u in t], 24, at=at, metres=.6)       # ten withies laid round, on twelve stakes
    for k in range(12): b = k*math.pi/6+.1; B.tube('bark', [(at[0]+(r+.012)*math.cos(b), at[1], at[2]+(r+.012)*math.sin(b)), (at[0]+(r+.02)*math.cos(b), at[1]+h+.05+.07*q.random(), at[2]+(r+.02)*math.sin(b))], .013, 5)
    B.lathe('earth', [(r*.96, h-.08), (r*.6, h+.05), (0, h+.09)], 18, at=at, metres=2.)


def materials(S):
    for n, q, me in (('wall_brick', pic.wall_brick(), 1.6), ('wall_flag', pic.wall_flag(), 2.), ('cart', pic.timber(65, (96, 60, 38), (120, 34, 24), .55), .9), ('bark', pic.timber(66, (70, 52, 38), None), 1.), ('bronze', pic.metal(72, (150, 104, 48)), 1.),
                     ('ashlar', pic.rock(43, (.86, .88, .90)), 3.), ('rock', pic.rock(41), 3.)): S.material(n, metres=me, **q)
    S.ground_material('field', pic.turf(33, .9), pic.turf(37, .35), pic.earth(), metres=5.); S.material('earth', like=('field', 2), metres=3.); S.material('roof_tile', like='ashlar', metres=1.6, tint=(.55, .58, .60))
    c, m = pic.sheet(sign_cloth(), 1.05, 2.8); S.material('flag', colour=c, rough=.75, metres=m); S.material('gold', colour=lin(214, 160, 60), rough=.3, metal=.9); S.material('dark', colour=(.0012, .0012, .0016), rough=1.); S.material('blade', colour=(1., 1., 1.), rough=.8)
    for k, v in warhorse.MATS.items(): S.material(k, **v)


def grown(x, z, y, up):
    p = np.stack([x, z], -1); e = np.clip(rough(p, 66, 9, .6)-.05+(.9-up)*3, 0, 1); g = np.clip(.3+rough(p, 65, 40, .5), 0, 1); return g*(1-e), e


def build(S):
    materials(S)
    S.terrain(land, RINGS, 'field', mix=grown, at=(240., 220.))
    g = lambda x, z: float(land(np.float64(x), np.float64(z)))
    run = Run(WALL, 8.); run.pieces(S, 'far_run', 24.)
    for k in (1, 2, 4): x, z, _ = WALL[k]; i = int(np.argmin(np.hypot(*(run.c-(x, z)).T))); w = run.where(run.s[i]); T = Bag(); tower(T, 0, 0, 0, 0, 14., 9.); emit(S, f'far_tower{k}', T, w[:3], w[3])
    trees = {}
    for k, (x, z, high, lean) in enumerate(((PINE-5, 26, 7.5, 1.5), (PINE+30, 70, 5.5, -1.3), (AFTER+21, 48, 6.5, 1.2), (WATCH-30, 70, 6., -1.6))):
        if k < 2: T = Bag(); pine(T, 4+k, high, lean); trees[k] = emit(S, f'pine{k}', T, (x, g(x, z), z)), high
        else: [S.put(n, x, g(x, z), z, yaw=40*k, scale=high/trees[1][1]) for n in trees[1][0]]
    # the ranks: riders and men, all still, spears against the light
    def add_kind(name, B): S_NAMES[name] = emit(S, name, B, put=False)
    for k in range(5): q = Bag(); warhorse.horse(q, 20+k, head=(0, .15, .7, .05, .3)[k]); warhorse.rider(q, 20+k); add_kind(f'rider{k}', q)
    for k in range(4): q = Bag(); warhorse.foot_soldier(q, 40+k); add_kind(f'man{k}', q)
    q = Bag(); warhorse.horse(q, 31, head=1.); add_kind('horse', q); r = np.random.default_rng(12)
    def stand(kind, x, z, yaw):
        for n in S_NAMES[kind]: S.put(n, x, None, z, yaw=yaw)
    for row in range(5):
        for k in range(18): x, z = RANKS+4.5+k*2.7+r.uniform(-.4, .4)+row*.8, 15+row*7.5+r.uniform(-.8, .8); stand(f'rider{r.integers(5)}', x, z, -90+r.uniform(-9, 9))
    for row in range(9):
        for k in range(26): stand(f'man{r.integers(4)}', RANKS-8-k*1.25+r.uniform(-.2, .2), 22+row*2.2+r.uniform(-.2, .2), 90+r.uniform(-6, 6))
    B = Bag(); B.size = dict(earth=3., cart=.8, bark=1.)
    def flag(x, z, *a, **k):
        T = Bag(); P = banner(T, (0, 0, 0), 0, *a[1:], **k); n = f'banner{x:.0f}_{z:.0f}'; emit(S, n, T, (x, g(x, z), z), a[0]); C = Bag(); C.grid('flag', P); emit(S, n, C, (x, g(x, z)+a[1]-.12, z), a[0], smooth=80)
    flag(RANKS-3.4, 3.6, 20, 5.6, 1)
    for k in range(7): flag(RANKS+7+k*7, 13+k*4, 10, 4.8, k+2)
    flag(AFTER-9, 20, 24, 4.6, 5, torn=1)
    # afterwards
    cart(B, (AFTER+6.5, g(AFTER+6.5, 13), 13), -62); wheel(B, (AFTER-1.35, g(AFTER-1.35, 1.0)+.86, 1.0), .98, 78, -9); stand('horse', AFTER-17, 44, 70)
    for k in range(70):
        x, z = AFTER+r.uniform(-34, 40), 6+r.random()**1.4*60; a = np.array([r.uniform(-.5, .5), 1, r.uniform(-.5, .5)]); a /= np.linalg.norm(a); p = np.array([x, g(x, z), z])
        if k % 3:
            B.tube('shaft', [p-a*.1, p+a*r.uniform(.45, .62)], .006, 5)
            for b in (0, 2.1, 4.2): e = np.array((.035*math.cos(b), 0, .035*math.sin(b))); B.quad('plume', p+a*.42, p+a*.54, p+a*.54+e, p+a*.42+e)
        else: B.tube('shaft', [p-a*.2, p+a*r.uniform(1.4, 2.4)], .016, 6)
    # the gun behind baskets of earth
    cannon(B, (GUN, g(GUN, 2), 2.), 0)
    for k, x in enumerate((-2.6, -1.7, -.82, .82, 1.7, 2.6)): gabion(B, (GUN+x, g(GUN+x, 4.0), 4.0+.1*(k % 2)), seed=k)
    emit(S, 'things', B)
    # the watchtower on its mound, a stump of wall on either side
    R = Run([(WATCH-30, 40, 1.), (WATCH-4, 36, 2.6), (WATCH+14, 34, 4.), (WATCH+34, 38, 2.6), (WATCH+60, 50, 1.)], 5.); R.pieces(S, 'near_run'); i = int(np.argmin(np.hypot(*(R.c-(WATCH+14, 34)).T))); w = R.where(R.s[i]); T = Bag(); tower(T, 0, 0, 0, 0, 8.4, 5.2, 9.); emit(S, 'watch', T, w[:3], w[3])
    for k in range(6): V, F, U, C = reed(200+k, .95+.09*k, 15, .010, .5, .12); S.mesh(f'reed{k}', V, np.concatenate([F, F[:, ::-1]]), 'blade', N=np.tile((0., 1., 0.), (len(V), 1)), tint=(C*.8)**(1/2.2), far=140.)
    for cx, n, rad in ((PINE, 2600, 34), (RANKS, 3400, 30), (AFTER, 4200, 34), (GUN, 1500, 24), (WATCH, 1800, 30)):
        for _ in range(n):
            x, z = cx+r.uniform(-1, 1)*rad, -3+r.random()**1.35*rad*1.6
            if np.hypot(x-cx, z) < .8 or (cx == GUN and abs(x-cx) < 1.2 and -2 < z < 5): continue
            if np.hypot(x-LIES[0], z-LIES[1]) < 1.7 or (LIES[0]-2.6 < x < LIES[0] and abs(z-LIES[1]) < 1.1): continue      # where the old man lies the reeds have been trodden down
            S.put(f'reed{r.integers(6)}', x, None, z, yaw=r.random()*360, scale=r.uniform(.6, 1.15))
    for _ in range(1500):                                   # short grass there
        a, q = r.random()*2*math.pi, 2.6*math.sqrt(r.random()); x, z = LIES[0]+q*math.cos(a), LIES[1]+q*math.sin(a); S.put(f'reed{r.integers(6)}', x, None, z, yaw=r.random()*360, scale=r.uniform(.09, .19), far=60.)
    far(S); S.sky(hour=18.4)


S_NAMES = {}


def far(S):
    a = np.linspace(-1.5, 1.5, 300); rad = np.array([1000, 1100, 1250, 1500, 1900]); X, Z = rad[:, None]*np.sin(a)+300, rad[:, None]*np.cos(a); t = np.stack([X, Z], -1)
    H = np.array([0, .45, .8, 1., .7])[:, None]*(62*(1-np.abs(rough(t, 71, 330, 1.)))+26+rough(t, 72, 95, 12)+rough(t, 73, 38, 5))-3; V = np.stack([X, H, Z], -1); h, w = X.shape
    i = (np.arange(h-1)[:, None]*w+np.arange(w-1)).ravel(); F = np.concatenate([np.stack([i, i+1, i+w+1], 1), np.stack([i, i+w+1, i+w], 1)]); S.material('far_hill', like='rock', metres=160., tint=(.6, .55, .5)); S.far('ranges', V.reshape(-1, 3), F[:, ::-1], 'far_hill', smooth_=80)
