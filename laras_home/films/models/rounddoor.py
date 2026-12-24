"""The round door of `ancient.film`: a disc of red planks that rolls aside in its slot, in its middle a turning plate with the rope lock, a gilded bar across, and what closes it at the end: the tied rope and two paper seals.
Parts, each about its own origin, which is the middle of the opening (0 1.42 .25 in the set wall_room): disc, plate (turns about z), bar (lifts up), tie, seals."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import pictures as pic                                      # noqa: E402
from shapes import Bag, lin, spline                         # noqa: E402

R = 1.17
SIDE = 512


def braid(B, path, r, turns, m='rope'):
    """three strands round a line"""
    p = np.asarray(path, float); t = np.gradient(p, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; s /= s[-1]
    a = np.cross(t, (0, 0, 1.)); a /= np.maximum(np.linalg.norm(a, axis=1, keepdims=True), 1e-9); b = np.cross(t, a)
    for k in range(3): w = s*turns*2*math.pi+k*2.094; B.tube(m, p+r*.55*(np.cos(w)[:, None]*a+np.sin(w)[:, None]*b), r*.52, 7)


def seal():
    """a strip of old paper with one sign, 封, sealed; ink and a red stamp without letters"""
    from PIL import Image, ImageDraw, ImageFont
    w, h = 400, 1600; im = Image.new('L', (w, h), 0); ImageDraw.Draw(im).text((w/2, h*.40), '\u5c01', font=ImageFont.truetype(os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts', 'batang.ttc'), 330), fill=255, anchor='mm', stroke_width=7, stroke_fill=255)
    n = 1600; dx, dy = [((pic.field(1600, 2., s)-.5)*12)[:h, :w] for s in (431, 432)]; y, x = np.mgrid[0:h, 0:w]; g = np.asarray(im, float)/255; g = g[np.clip(y+dy, 0, h-1).astype(int), np.clip(x+dx, 0, w-1).astype(int)]; f = pic.field(n, 1.3, 433, low=8)[:h, :w]
    c = np.array((196., 178, 132))*(.82+.26*f)[..., None]; c = pic.mix(c, (24, 18, 16), np.clip(g*np.clip(f*4, .4, 1), 0, 1)); c = pic.mix(c, (150, 30, 22), ((abs(x-w/2) < 74) & (abs(y-h*.70) < 74) & ~((abs(x-w/2) < 58) & (abs(y-h*.70) < 58) & (((x+y)//22) % 2 == 0)))*.8*np.clip(f*3, .3, 1))
    return pic.u8(c)


def build_parts():
    pics = {'lacquer': pic.lacquer(), 'rope': pic.timber(69, (120, 92, 56), None)}
    D = Bag(); D.size = dict(lacquer=1.4, rope=.25); n = 72; a = np.linspace(0, 2*math.pi, n, endpoint=False); ring = lambda r, z: np.stack([r*np.cos(a), r*np.sin(a), np.full(n, z)], 1)
    for z in (-.09, .09): D.tri('lacquer', np.concatenate([ring(R, z), ring(.50, z)]), [q for i in range(n) for q in ((i, (i+1) % n, n+(i+1) % n), (i, n+(i+1) % n, n+i))])
    D.grid('lacquer', np.stack([ring(R, -.09), ring(R, .09)]), close=True); D.tube('iron', [(1.10*math.cos(b), 1.10*math.sin(b), -.10) for b in a], .022, 6, close=True); D.tube('iron', [(.53*math.cos(b), .53*math.sin(b), -.10) for b in a], .020, 6, close=True)
    for k in range(20): b = k*math.pi/10; D.lathe('iron', [(.030, 0), (.022, .016), (0, .024)], 8, at=(0, 0, 0)) if False else D.tri('iron', [(1.10*math.cos(b)+.03*math.cos(c), 1.10*math.sin(b)+.03*math.sin(c), -.115) for c in np.linspace(0, 2*math.pi, 8, endpoint=False)]+[(1.10*math.cos(b), 1.10*math.sin(b), -.145)], [(i, (i+1) % 8, 8) for i in range(8)])
    for s in (-1, 1):                                       # the rope's two ends on the disc, above and below the plate; two rings
        braid(D, spline([(s*.05, s*.50, -.13), (s*.10, s*.72, -.15), (-s*.02, s*.92, -.15), (s*.05, s*1.12, -.13)], .02)[0], .042, 6); D.tube('gold', [(s*.05+.075*math.cos(b), s*.52+.02*math.sin(b), -.13-.075*math.sin(b)) for b in np.linspace(0, 2*math.pi, 24, endpoint=False)], .014, 7, close=True)
    P = Bag(); P.size = D.size; P.lathe('lacquer', [(0, -.115), (.46, -.115), (.485, -.10), (.485, .05)], 56, axis='z', metres=1.4); P.lathe('gold', [(.0, -.16), (.05, -.155), (.085, -.135), (.10, -.115)], 28, axis='z')
    braid(P, spline([(0, .49, -.14), (.09, .30, -.165), (-.03, .13, -.175), (.03, -.13, -.175), (-.09, -.30, -.165), (0, -.49, -.14)], .02)[0], .042, 7)
    G = Bag(); G.box('gold', (-1.30, -.055, -.30), (1.30, .055, -.20)); [G.box('gold', (x-.06, -.085, -.32), (x+.06, .085, -.18)) for x in (-1.24, -.55, .55, 1.24)]
    T = Bag(); T.size = D.size
    for s in (-1, 1): braid(T, spline([(s*1.02, .62, -.18), (s*.55, .30, -.27), (.0, -.02, -.33), (-s*.55, -.34, -.27), (-s*1.02, -.66, -.18)], .025)[0], .036, 9)
    braid(T, [(.10*math.cos(b), -.02+.12*math.sin(b), -.36-.02*math.sin(3*b)) for b in np.linspace(0, 2*math.pi, 40)], .034, 3)
    for s in (-1, 1): braid(T, spline([(s*.03, -.10, -.36), (s*.10, -.26, -.35), (s*.08, -.44, -.31), (s*.12, -.60, -.27)], .02)[0], .030, 4)
    c, m = pic.sheet(seal(), .17, .68, 1024); pics['paper'] = dict(colour=c, rough=.9); S = Bag()
    for s in (-1, 1):
        e = math.radians(38*s); u, v = np.meshgrid(np.linspace(0, 1, 4), np.linspace(0, 1, 9)); x, y = (u-.5)*.17, (.5-v)*.68; q = np.stack([x*math.cos(e)-y*math.sin(e)+s*.86, x*math.sin(e)+y*math.cos(e)+.70, -.135-.012*np.sin(v*7+s)], -1); S.grid('paper', q, uv=np.stack([u*.17/m, v*.68/m], -1))
    return dict(disc=D, plate=P, bar=G, tie=T, seals=S), pics


def rest(d): return [q for p in d.values() for q in p]


MATS = dict(iron=dict(colour=lin(52, 48, 44), rough=.5, metal=.6), gold=dict(colour=lin(222, 164, 62), rough=.32, metal=.92))


def build(M):
    from pour import Pour
    parts, pics = build_parts(); P = Pour(M, MATS, pics)
    for n, q in parts.items(): M.bone(n, 'root' if n in ('disc', 'bar', 'tie', 'seals') else 'disc'); P.bag(q, n)
    M.spot('middle', 'plate', (0, 0, -.2))
    # how it goes, by hand and by its own weight: the bar is lifted out, the plate turned a quarter, the disc rolled into its slot; what is not there yet lies under the floor
    from modelkit import qaxis
    i = {n: M.bone_names.index(n) for n in parts}; ease = lambda t, a, b: (lambda u: u*u*(3-2*u))(np.clip((t-a)/(b-a), 0, 1))
    def clip(name, seconds, bar=lambda t: 0*t, plate=lambda t: 0*t, roll=lambda t: 0*t, sealed=False):
        t = np.arange(int(seconds*30)+1)/30; q = np.tile(np.array(M.rest, float), (len(t), 1, 1)); q[:, i['bar'], 1] = bar(t); q[:, i['plate'], 3:] = qaxis((0, 0, 1.), plate(t)); x = roll(t); q[:, i['disc'], 0] = x; q[:, i['disc'], 3:] = qaxis((0, 0, 1.), -x/R)
        for n in ('tie', 'seals'): q[:, i[n], 1] = 0 if sealed else -30
        if sealed: q[:, i['bar'], 1] = 0
        M.clip(name, q, 30.)
    clip('shut', 1); clip('unlock', 9, bar=lambda t: 1.9*ease(t, 1.2, 3.3), plate=lambda t: -math.pi/2*ease(t, 3.8, 8.)); clip('open', 6, bar=lambda t: 0*t+1.9, plate=lambda t: 0*t-math.pi/2, roll=lambda t: 2.36*(.45*ease(t, .3, 2.6)+.55*ease(t, 1.1, 2.9))); clip('sealed', 1, sealed=True)
