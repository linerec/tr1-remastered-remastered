"""The hired machine of `modern.film`: a light helicopter of no real make, Kingsmere Harbour Air, TRIPS ROUND THE BAY.
Metres; the nose looks along +z, y up from the skids' soles, x to the pilot's right hand seen from behind. Parts: body, rotor (turns about y at HUB), tail (turns about x at TAIL).
The right side has its big door taken off: there she sits. SILL is the middle of its edge, HOOK where the rope is made fast."""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import pictures as pic                                      # noqa: E402
from shapes import Bag, lin                              # noqa: E402

HOOK_RAIL = (1.06, 2.28, -.10)
HUB, TAIL = (0., 3.02, .25), (.34, 2.62, -6.55)
SILL, HOOK = (.98, .98, -.10), (.80, 2.18, -.10)
DOOR = (-.78, .62, .98, 2.10)                               # z from, to, y from, to, on the right side
SIDE = 1024
RED, CREAM, NAVY = (172, 22, 20), (236, 226, 202), (24, 30, 58)

# along the body: z, middle height, half width, half height, how square
SECTIONS = np.array([
    (2.95, 1.28, .02, .02, 2.0), (2.88, 1.28, .28, .20, 2.0), (2.62, 1.30, .56, .42, 2.1), (2.25, 1.36, .75, .60, 2.2), (1.80, 1.44, .88, .75, 2.4), (1.30, 1.50, .95, .83, 2.7),
    (.70, 1.53, .98, .86, 3.0), (0., 1.54, .98, .86, 3.1), (-.80, 1.55, .97, .85, 3.0), (-1.30, 1.60, .90, .78, 2.7), (-1.80, 1.74, .72, .60, 2.4), (-2.30, 1.88, .50, .42, 2.2), (-2.90, 1.97, .33, .28, 2.0),
    (-3.80, 2.05, .24, .21, 2.0), (-5.00, 2.14, .19, .17, 2.0), (-6.20, 2.24, .15, .14, 2.0), (-6.90, 2.32, .11, .11, 2.0), (-7.05, 2.34, .02, .02, 2.0)])


def body_at(z):
    s = SECTIONS[::-1]; return [np.interp(z, s[:, 0], s[:, k]) for k in range(1, 5)]


def surface(z, a):
    """a: angle round, 0 to the right, 90 up"""
    from scipy.interpolate import PchipInterpolator as P
    s = SECTIONS[::-1]; f = [P(s[:, 0], s[:, k])(z) for k in range(1, 5)]
    c, n = np.cos(a), np.sin(a); e = 2/f[3]
    x = np.sign(c)*np.abs(c)**e*f[1]; y = np.sign(n)*np.abs(n)**e*f[2]
    y = np.where(n < 0, y*(1-.10*np.clip(1-np.abs(z)/3, 0, 1)), y)
    return np.stack([x, f[0]+y, np.broadcast_to(z, x.shape)], -1)


def paint(n=2048):
    """the skin, unrolled: along it z from 2.95 (left) to -7.05, down it once round from below left over the top... as two sides laid on from the side: z across, y down"""
    W, H = n*2, n                                           # 10 m x 2.6 m ... y 3.0 .. .4
    im = Image.new('RGB', (W, H), CREAM); d = ImageDraw.Draw(im)
    X = lambda z: (2.95-z)/10*W
    Y = lambda y: (3.0-y)/2.6*H
    d.rectangle((0, Y(1.36), W, H), fill=RED)
    d.polygon([(X(-1.0), Y(1.36)), (X(-2.4), Y(1.80)), (W, Y(2.18)), (W, H), (X(-1.0), H)], fill=RED)
    d.polygon([(0, 0), (W, 0), (W, Y(2.42)), (X(-2.4), Y(2.12)), (X(-1.2), Y(2.24)), (X(1.4), Y(2.24)), (X(2.2), Y(1.98)), (0, Y(1.86))], fill=RED)
    for y0, dy in ((1.40, .035), (1.32, .018)):
        d.polygon([(0, Y(y0)), (X(-1.0), Y(y0)), (X(-2.4), Y(y0+.44)), (W, Y(y0+.82)), (W, Y(y0+.82-dy)), (X(-2.4), Y(y0+.44-dy)), (X(-1.0), Y(y0-dy)), (0, Y(y0-dy))], fill=NAVY)
    f = lambda s, b='georgiab.ttf': ImageFont.truetype(os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts', b), int(s/2.6*H))
    marks = im.copy()                                       # lettering, once for each side (the left one runs the other way)
    return im, d, X, Y, f


def lettering(im, side):
    """side 1: the right flank (nose to the right when looked at), -1 the left one"""
    im = im.copy(); W, H = im.size
    X = lambda z: (2.95-z)/10*W
    Y = lambda y: (3.0-y)/2.6*H
    f = lambda s, b='georgiab.ttf': ImageFont.truetype(os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts', b), int(s/2.6*H))
    def word(t, z, y, s, fill, turn=0.):
        t_ = Image.new('L', (int(4*W/10), int(s*2/2.6*H)), 0); q = ImageDraw.Draw(t_); q.text((t_.width/2, t_.height/2), t, font=f(s), fill=255, anchor='mm')
        if side > 0: t_ = t_.transpose(Image.FLIP_LEFT_RIGHT)                     # laid on in z, seen from the right it runs backwards
        if turn: t_ = t_.rotate(turn*(1 if side < 0 else 1), Image.BICUBIC)
        im.paste(Image.new('RGB', t_.size, fill), (int(X(z)-t_.width/2), int(Y(y)-t_.height/2)), t_)
    word('TRIPS ROUND THE BAY', 1.02 if side < 0 else -.1, .905 if side > 0 else 1.13, .115 if side > 0 else .16, CREAM)
    word('KINGSMERE HARBOUR AIR', -4.15, 2.115, .13, CREAM, -3.4)
    word('7', -1.55, 1.80, .34, NAVY)
    return im


def panes(side):
    """the windows as (z, y) outlines: windscreen, pilot's door, the cabin's, the one behind, the pane at the pilot's feet"""
    q = [[(2.80, 1.50), (2.66, 1.74), (2.30, 2.03), (2.06, 2.14), (2.12, 1.50)], [(2.03, 1.50), (1.96, 2.15), (1.66, 2.22), (1.05, 2.22), (1.05, 1.50)],
         [(-1.02, 1.58), (-1.02, 2.12), (-1.40, 2.10), (-1.66, 1.98), (-1.52, 1.62)], [(2.70, 1.14), (2.40, 1.14), (2.20, .86), (2.44, .90)]]
    if side < 0: q.append([(.56, 1.50), (.56, 2.20), (-.70, 2.20), (-.70, 1.52)])
    return q


def build_parts():
    """-> {part: Bag}, {picture: (colour, normal, rough)}"""
    from shapely.geometry import Polygon
    im, *_ = paint()
    X = lambda z: (2.95-z)/10
    Y = lambda y: (3.0-y)/2.6
    pics = {}
    # panel lines and rivets, a little dirt behind the exhaust
    w, h = im.size
    line = Image.new('L', im.size, 255); d = ImageDraw.Draw(line)
    for z in (1.0, -.80, .64, -1.75, -2.9, -4.2, -5.6): d.line([(X(z)*w, 0), (X(z)*w, h)], fill=40, width=4)
    for y in (1.02, 2.30): d.line([(X(2.2)*w, Y(y)*h), (X(-1.8)*w, Y(y)*h)], fill=60, width=4)
    for z in (1.0, -.80, -1.75, -2.9, -4.2, -5.6):
        for y in np.arange(.6, 2.9, .06): d.ellipse((X(z)*w+12, Y(y)*h-3, X(z)*w+18, Y(y)*h+3), fill=170)
    lines = np.asarray(line, float)/255
    dirt = np.kron(pic.field(1024, 1.6, 77, low=3), np.ones((2, 4)))
    for side, nm in ((1, 'heli_right'), (-1, 'heli_left')):
        c = np.asarray(lettering(im, side), float)*(.94+.08*dirt[..., None])*(.35+.65*lines[..., None])
        g, rim_ = Image.new('L', im.size, 0), Image.new('L', im.size, 0); dg, dr_ = ImageDraw.Draw(g), ImageDraw.Draw(rim_)
        for q in panes(side):
            o = Polygon(q).buffer(-.05).buffer(.05, quad_segs=8)
            dr_.polygon([(X(z)*w, Y(y)*h) for z, y in o.buffer(.022).exterior.coords], fill=255); dg.polygon([(X(z)*w, Y(y)*h) for z, y in o.exterior.coords], fill=255)
        g, r_ = pic.blur(np.asarray(g, float)/255, 1.)[..., None], pic.blur(np.asarray(rim_, float)/255, 1.)[..., None]
        up = np.linspace(1, 0, h)[:, None, None]
        c = c*(1-r_)+np.array([30., 30, 32])*r_; c = c*(1-g)+(np.array([14., 20, 25])+np.array([10., 16, 20])*up)*g
        pics[nm] = dict(colour=pic.u8(c), high=pic.blur(lines*.6-.5*r_[..., 0]+.3*g[..., 0], 1.), rough=pic.u8(255*((.26+.10*dirt)*(1-g[..., 0])+.07*g[..., 0])), relief=.004)
    B = Bag()
    zs = np.concatenate([np.linspace(2.95, 2.2, 14), np.linspace(2.12, .68, 20), [.62], np.linspace(.55, -.71, 14), [-.78], np.linspace(-.86, -2.3, 16), np.linspace(-2.5, -7.05, 20)]); n = 72
    a = np.linspace(-math.pi/2, 1.5*math.pi, n, endpoint=False)+math.pi/n
    G = np.array([surface(np.full(n, z), a) for z in zs])
    G2 = np.concatenate([G, G[:, :1]], 1); hh, ww = G2.shape[:2]
    mid = (G2[:-1, :-1]+G2[1:, 1:])/2; px, py, pz = mid[..., 0], mid[..., 1], mid[..., 2]
    dz0, dz1, dy0, dy1 = DOOR
    door = (px > .4) & (pz > dz0) & (pz < dz1) & (py > dy0) & (py < dy1)
    glass = np.zeros(px.shape, bool)
    i = np.arange((hh-1)*(ww-1)).reshape(hh-1, ww-1); k = (np.arange(hh-1)[:, None]*ww+np.arange(ww-1))
    V = G2.reshape(-1, 3); UV = np.stack([X(V[:, 2]), Y(V[:, 1])], 1)
    for m, mask in (('heli_right', ~door & (px >= 0)), ('heli_left', px < 0)):
        q = k[mask]; B._put(m, V, np.concatenate([np.stack([q, q+1, q+ww+1], 1), np.stack([q, q+ww+1, q+ww], 1)]), UV, (1, 1, 1))
    # the cabin inside: lining, floor, bench at the back, the frame of the opening
    inner = G2.copy(); c = np.array([0, 1.52, 0]); sc = np.array([.93, .93, 1.])
    mm = (pz < 1.0) & (pz > -.82) & ~door; inner = (inner-c)*sc+c; q = k[mm]
    B._put('heli_lining', inner.reshape(-1, 3), np.concatenate([np.stack([q, q+ww+1, q+1], 1), np.stack([q, q+ww, q+ww+1], 1)]), UV, (1, 1, 1))
    B.box('heli_floor', (-.92, .90, -.84), (.96, .975, 1.0))
    B.box('heli_lining', (-.90, .97, -.90), (.90, 2.3, -.84)); B.box('heli_lining', (-.88, .97, 1.0), (.88, 1.55, 1.06))
    B.box('heli_seat', (-.86, 1.16, -.84), (.55, 1.36, -.36)); B.box('heli_seat', (-.86, 1.36, -.86), (.55, 1.98, -.70)); B.box('heli_dark', (-.84, .97, -.80), (.5, 1.16, -.42))
    for sx in (-.42, .42):                                                                                          # the seats before
        B.box('heli_seat', (sx-.25, 1.22, 1.10), (sx+.25, 1.36, 1.58)); B.box('heli_seat', (sx-.24, 1.36, 1.06), (sx+.24, 2.02, 1.18))
    B.box('heli_dark', (-.55, 1.30, 1.95), (.55, 1.62, 2.15))
    e = surface(np.array([dz0]*2+[dz1]*2), np.zeros(4))
    def rim(z0, y0, z1, y1):
        out = []
        for t in np.linspace(0, 1, 9):
            z, y = z0+(z1-z0)*t, y0+(y1-y0)*t; f = body_at(z); v = np.clip((y-f[0])/f[2], -.999, .999); x = f[1]*(1-abs(v)**f[3])**(1/f[3]); out.append((x, y, z))
        return np.array(out)
    for q in ((dz0, dy0, dz1, dy0), (dz1, dy0, dz1, dy1), (dz1, dy1, dz0, dy1), (dz0, dy1, dz0, dy0)):
        o = rim(*q); r = (o-c)*sc+c; B.grid('heli_grey', np.stack([o+(.012, 0, 0), r])); B.tube('heli_grey', o+(.004, 0, 0), .018, 6)
    q = np.array([surface(np.array([z]), np.array([math.pi/2]))[0] for z in np.linspace(2.86, 2.02, 16)]); B.tube('heli_cream', q+(0, .004, 0), .022, 6)      # the windscreen's post
    # rail over the door for the rope, step below it, handles
    B.tube('heli_metal', [(.86, 2.26, -.62), (1.06, 2.28, -.52), (1.06, 2.28, .30), (.86, 2.26, .40)], .022, 8)
    # skids
    for sx in (-1, 1):
        B.tube('heli_red', [(sx*1.18, .34, 2.30), (sx*1.18, .15, 2.08), (sx*1.18, .07, 1.80), (sx*1.18, .05, 1.4), (sx*1.18, .05, -1.35), (sx*1.18, .06, -1.55)], .055, 10)
        for z in (1.05, -.85): B.tube('heli_red', [(0, .80, z), (sx*.62, .74, z), (sx*1.0, .46, z), (sx*1.18, .06, z)], .042, 8)
        B.box('heli_grey', (sx*1.18-.10, .52, -.42), (sx*1.18+.10, .55, .22)) if sx > 0 else None
        if sx > 0:
            for z in (-.36, .16): B.tube('heli_red', [(1.18, .53, z), (1.18, .06, z)], .018, 6)
    # engine house, intake, exhausts, mast
    zz = np.linspace(1.05, -2.1, 24); prof = np.interp(zz, (-2.1, -1.5, -.6, .5, 1.05), (.04, .40, .56, .50, .05)); rows = []
    for z, r in zip(zz, prof):
        t = np.linspace(0, math.pi, 25); f = body_at(z); rows.append(np.stack([.62*np.cos(t)*(r/.56)**.5, f[0]+f[2]-.10+r*np.sin(t)**.8, np.full(25, z)], 1))
    B.grid('heli_red', np.array(rows))
    for sx in (-1, 1):
        B.tube('heli_metal', [(sx*.40, 2.62, -1.15), (sx*.52, 2.74, -1.45), (sx*.66, 2.80, -1.68)], (.10, .11, .115), 12, cap=False); B.tube('heli_dark', [(sx*.52, 2.74, -1.45), (sx*.65, 2.797, -1.67)], .095, 10)
        B.box('heli_dark', (sx*.50-.10, 2.52, .30), (sx*.50+.10, 2.72, .72))
    B.lathe('heli_metal', [(.17, 2.72), (.13, 2.82), (.055, 2.86), (.055, 3.02)], 14, at=(0, 0, .25))
    # tail: fin above and below, stabiliser with its little end plates, bumper
    def fin(m, pts, thick, axis):
        q = np.array(pts, float); c_ = q.mean(0); r = np.array([[p+(p-c_)*0, ] for p in q])[:, 0]
        for s in (-1, 1):
            off = np.zeros(3); off[axis] = s*thick/2; inn = c_+(q-c_)*.82+off; B.tri(m, inn, [(0, i, i+1) for i in range(1, len(q)-1)]); B.grid(m, np.stack([inn, q]), close=True)
    fin('heli_red', [(0, 2.25, -6.10), (0, 3.45, -6.95), (0, 3.50, -7.32), (0, 2.38, -7.00)], .09, 0); fin('heli_red', [(0, 2.25, -6.35), (0, 1.62, -6.90), (0, 1.60, -7.12), (0, 2.28, -6.95)], .08, 0)
    fin('heli_cream', [(1.15, 2.20, -5.22), (1.15, 2.20, -5.62), (-1.15, 2.20, -5.62), (-1.15, 2.20, -5.22)], .06, 1)
    for sx in (-1.15, 1.15): fin('heli_red', [(sx, 2.02, -5.18), (sx, 2.62, -5.45), (sx, 2.62, -5.72), (sx, 2.02, -5.66)], .04, 0)
    B.tube('heli_grey', [(0, 1.62, -6.9), (0, 1.40, -7.05), (0, 1.38, -7.2)], .02, 6); B.tube('heli_metal', [(.0, 2.62, -6.55), (.30, 2.62, -6.55)], .05, 8)
    for x, y, z in ((0, .60, 1.2), (0, 3.50, -7.2)): B.lathe('heli_lamp', [(.0, -.05), (.05, -.03), (.055, .02), (0, .06)], 10, at=(x, y, z))
    parts = {'body': B}
    # main rotor: four blades, hub; HUB is its middle
    R = Bag(); R.lathe('heli_metal', [(.0, -.06), (.16, -.05), (.17, .03), (.07, .10), (0, .11)], 16)
    for k in range(4):
        b = Bag(); n_ = 14; x = np.linspace(.16, 5.25, n_); ch = np.where(x < .8, .05+.10*np.clip((x-.4)/.4, 0, 1), .155); dr = -.012*(x/2)**2+.02*x
        prof = [(-.5, 0), (-.25, .055), (.3, .035), (.5, 0), (.3, -.02), (-.25, -.03)]
        P = np.array([[(x[i], dr[i]+t*ch[i]*2+.02*c_*ch[i], c_*ch[i]*2) for c_, t in prof] for i in range(n_)])
        b.grid('heli_dark', P[:-1], close=True); b.grid('heli_cream', P[-2:], close=True); b.tri('heli_cream', P[-1], [(0, i, i+1) for i in range(1, 5)]); R.add(b, turn=90*k)
    parts['rotor'] = R
    T = Bag(); T.lathe('heli_metal', [(0, -.05), (.06, -.04), (.06, .06), (0, .07)], 10, axis='x')
    for k in range(2):
        s = 1 if k else -1; T.box('heli_dark', (.0, min(.05*s, .92*s), -.075), (.02, max(.05*s, .92*s), .075)); T.box('heli_cream', (-.001, min(.80*s, .93*s), -.077), (.022, max(.80*s, .93*s), .077))
    parts['tail'] = T
    return parts, pics


MATS = dict(heli_red=dict(colour=lin(*RED), rough=.28), heli_cream=dict(colour=lin(*CREAM), rough=.3), heli_grey=dict(colour=lin(96, 98, 100), rough=.5), heli_metal=dict(colour=lin(170, 170, 172), rough=.3, metal=.9),
            heli_dark=dict(colour=lin(26, 26, 28), rough=.6), heli_lining=dict(colour=lin(96, 88, 74), rough=.9), heli_floor=dict(colour=lin(92, 94, 96), rough=.55), heli_seat=dict(colour=lin(120, 34, 28), rough=.7), heli_lamp=dict(colour=lin(255, 60, 40), rough=.3, glow=1.))


def rest(d):
    out = list(d['body'])
    for V, N, F, U, C, m in d['rotor']: out.append((V+np.array(HUB), N, F, U, C, m))
    for V, N, F, U, C, m in d['tail']: out.append((V+np.array(TAIL), N, F, U, C, m))
    return out


def build(M):
    from pour import Pour
    parts, pics = build_parts(); P = Pour(M, MATS, pics); P.eye['heli_lining'] = (0, 1.6, .1); M.bone('rotor', 'root', HUB); M.bone('tail', 'root', TAIL)
    P.bag(parts['body']); P.bag(parts['rotor'], 'rotor', HUB); P.bag(parts['tail'], 'tail', TAIL)
    at = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'moves', 'heli.npz')
    if os.path.exists(at):
        z = np.load(at)
        for k in z.files: M.clip(k, z[k], 30.)
    M.spot('door', 'root', HOOK_RAIL); M.spot('sill', 'root', SILL); M.spot('lamp', 'root', (0, .60, 1.2))
