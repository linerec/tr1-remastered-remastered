"""The door of the Wall's cliff tower, which nobody has seen so far: a low arch of dressed stone set before the tower's north face, two leaves of old planks with iron, a striped barrier and the site's board.
0 0 0: the middle of its sill, on the plane where the level's wall is solid (level 153088 -19456 34816; the masonry leans back from it, by 1 cm at the floor, 11 cm at 2.7 m); it looks along +z.
She stops .23 m before that plane, so nothing stands out more than .21 m. Behind the leaves it is black: that has to lie before the level's masonry, so opened leaves go into the dark.
 Bones: left, right (the leaves, hinged at the jambs, they open inwards), bar (the barrier), notice (it hangs on the closed leaf; in the film's last shot it is Lara who has it: notice.py)."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import pictures as pic                                      # noqa: E402
from shapes import Bag, lin, rough                          # noqa: E402

SIDE = 512
WIDE, HIGH, DEEP, LEAF, BAR = 1.70, 1.75, .19, .055, .172
NOTICE, HANGS = (.46, .30), (-.42, 1.30, .11)             # wide, high; where the middle of its upper edge hangs                          # the opening, to where the arch begins; how far the porch stands out


def board():
    from PIL import Image, ImageDraw, ImageFont
    w, h = 1024, 640; im = Image.new('RGB', (w, h), (238, 236, 226)); d = ImageDraw.Draw(im); f = lambda s, n='arialbd.ttf': ImageFont.truetype(os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts', n), s)
    d.rectangle((0, 0, w, 150), fill=(196, 28, 24)); d.text((w/2, 78), 'NO ENTRY', font=f(118), fill=(240, 238, 230), anchor='mm'); d.text((w/2, 238), 'THE GREAT WALL', font=f(76), fill=(24, 24, 26), anchor='mm'); d.text((w/2, 326), 'opens in about a month', font=f(56, 'arial.ttf'), fill=(24, 24, 26), anchor='mm')
    d.line((70, 390, w-70, 390), fill=(24, 24, 26), width=4); d.text((w/2, 452), 'No hard hat, no entry.', font=f(56, 'arial.ttf'), fill=(24, 24, 26), anchor='mm'); d.text((w/2, 540), 'This includes the owner.', font=f(60), fill=(196, 28, 24), anchor='mm'); d.rectangle((6, 6, w-7, h-7), outline=(24, 24, 26), width=6)
    a = np.asarray(im, float); return a*(.80+.24*pic.field(1024, 1.6, 601)[:h, :w])[..., None]


def notice(m):
    """0 0 0: the middle of its upper edge; it is read from +z (so the reader's right is -x)"""
    w, h = NOTICE; Q = Bag(); u, v = [0, 1, 1, 0], [0, 0, 1, 1]; Q.tri('board', [(w/2-w*a_, -h*b_, .009) for a_, b_ in zip(u, v)], [(0, 1, 2), (0, 2, 3)], np.array([(a_*w/m, b_*h/m) for a_, b_ in zip(u, v)])); Q.box('timber', (-w/2-.006, -h-.006, -.006), (w/2+.006, .006, .0085))
    Q.tube('iron', [(-.13, -.012, .002), (0, .055, -.004), (.13, -.012, .002)], .0022, 5); return Q


def build_parts():
    pics = {'planks_old': pic.timber(71, (84, 60, 42), None), 'stone': pic.rock(44, (.74, .76, .80))}; c, m = pic.sheet(board(), NOTICE[0], NOTICE[1], 1024); pics['board'] = dict(colour=c, rough=.5); pics['board_m'] = m
    S = Bag(); S.size = dict(stone=1.2); n = 17; a = np.linspace(0, math.pi, n); r = WIDE/2; inner = [(-r, 0)]+[(r*math.cos(math.pi-q), HIGH+r*.62*math.sin(q)) for q in a]+[(r, 0)]; outer = [(-r-.36, 0)]+[((r+.36)*math.cos(math.pi-q), HIGH+(r*.62+.38)*math.sin(q)) for q in a]+[(r+.36, 0)]
    G = np.array([[(x, y, z) for x, y in inner] for z in (-.35, DEEP)]); S.grid('stone', G); G = np.array([[(x, y, z) for x, y in outer] for z in (-.35, DEEP)]); S.grid('stone', G); S.grid('stone', np.array([[(x, y, DEEP) for x, y in inner], [(x, y, DEEP) for x, y in outer]]))
    for k in range(9): q = math.pi*(k+.5)/9; e = np.array([(r+.19)*math.cos(q), HIGH+(r*.62+.20)*math.sin(q), DEEP+.012]); S.box('stone', (-.115, -.17, -.02), (.115, .17, .03), at=e) if False else None
    S.box('stone', (-r-.42, 0, -.35), (-r+.0, .16, DEEP+.02)); S.box('stone', (r, 0, -.35), (r+.42, .16, DEEP+.02)); S.box('stone', (-r-.1, -.08, -.35), (r+.1, .05, DEEP+.02)); k = len(inner); S.tri('dark', [(x*1.02, y*1.01, .010) for x, y in inner]+[(0, 1., .010)], [(i, (i+1) % k, k) for i in range(k)])
    leaves = []
    for s in (-1, 1):
        L = Bag(); L.size = dict(planks_old=1.); w = r-.01
        for k in range(5):
            x0, x1 = w*k/5+.004, w*(k+1)/5-.004; top = lambda x: HIGH+.62*r*math.sqrt(max(0, 1-((x-0)/r-1)**2 if False else 1-((r-x)/r)**2))-.03; P = [(x0, .07), (x1, .07), (x1, top(x1)), (x0, top(x0))]
            for z in (-.03, .03): L.quad('planks_old', *[(-s*x, y, z) for x, y in P])
            L.quad('planks_old', (-s*x1, .07, -.03), (-s*x1, .07, .03), (-s*x1, top(x1), .03), (-s*x1, top(x1), -.03)); L.quad('planks_old', (-s*x0, .07, -.03), (-s*x0, .07, .03), (-s*x0, top(x0), .03), (-s*x0, top(x0), -.03))
        for y in (.45, 1.25): L.box('iron', (min(0, -s*w*.92), y-.03, .03), (max(0, -s*w*.92), y+.03, .042)); [L.lathe('iron', [(.022, 0), (.016, .012), (0, .018)], 8, at=(-s*w*q, y, .042), axis='z') for q in (.15, .4, .65, .88)]
        L.tube('iron', [(-s*w*.86+.055*math.cos(q), 1.02+.055*math.sin(q), .062) for q in np.linspace(0, 2*math.pi, 18, endpoint=False)], .009, 6, close=True); leaves.append(L)
    B = Bag()
    for k in range(9): x = -1.05+k*.2333; B.quad('white' if k % 2 else 'red', (x, .92, .0), (x+.2333, .92, 0), (x+.2333+.07, 1.07, 0), (x+.07, 1.07, 0))
    B.box('timber', (-1.05, .925, -.028), (1.10, 1.065, -.003))
    for x in (-1.02, 1.02): B.box('timber', (x-.035, .0, -.06), (x+.035, 1.10, -.03)); B.box('timber', (x-.035, 0, -.10), (x+.035, .06, .035))
    N = notice(m)
    pics.pop('board_m'); return dict(porch=S, left=leaves[1], right=leaves[0], bar=B, notice=N), pics


def build(M):
    from modelkit import qaxis
    from pour import Pour
    parts, pics = build_parts(); P = Pour(M, MATS, pics); r = WIDE/2; M.bone('left', 'root', (r, 0, LEAF)); M.bone('right', 'root', (-r, 0, LEAF)); M.bone('bar', 'root', (0, 0, BAR)); M.bone('notice', 'root', HANGS); P.bag(parts['porch']); P.bag(parts['left'], 'left', (r, 0, LEAF)); P.bag(parts['right'], 'right', (-r, 0, LEAF)); P.bag(parts['bar'], 'bar', (0, 0, BAR)); P.bag(parts['notice'], 'notice', HANGS); M.spot('ring', 'right', (.73, 1.02, .07))
    def clip(name, seconds, leaf=lambda t: 0*t, aside=0., gone=None):
        t = np.arange(int(seconds*30)+1)/30; q = np.tile(np.array(M.rest, float), (len(t), 1, 1)); q[:, 1, 3:] = qaxis((0, 1., 0), -np.radians(leaf(t))); q[:, 3, 0] = aside
        if gone: q[(t >= gone[0]) & (t < gone[1]), 4, 1] = -9.                      # she has it in her hand
        M.clip(name, q, 30.)
    e = lambda t, a, b: (lambda u: u*u*(3-2*u))(np.clip((t-a)/(b-a), 0, 1)); out = 2.25       # once somebody has been through, the barrier stands beside the arch, on the side of the mountain
    clip('shut', 1); clip('ajar', 1, lambda t: 0*t+34, out); clip('visit', 6.2, lambda t: (34+50*e(t, 2.55, 3.15))*(1-e(t, 5.45, 6.05)), out, (1.52, 5.18))


MATS = dict(iron=dict(colour=lin(48, 46, 44), rough=.5, metal=.6), dark=dict(colour=(.0012, .0012, .0016), rough=1.), red=dict(colour=lin(190, 30, 24), rough=.5), white=dict(colour=lin(232, 228, 216), rough=.5), timber=dict(colour=lin(150, 118, 78), rough=.8))
