"""Inside the Wall, for `ancient.film`: a brick forecourt, a wall of red planks with the round door, a low passage with a hanging, and the room of gold with the drum. Nothing of it stands anywhere.
z runs inwards: forecourt -7..0, door at 0 (its own model: models/rounddoor.py), passage .5..7, room 7..16. Marks: door, passage, drum."""
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..'), os.path.join(HERE, '..', 'models')]
import pictures as pic                                      # noqa: E402
from facing import emit, inner                                     # noqa: E402
from shapes import Bag, eye, lin, turned                         # noqa: E402

R, UP = 1.18, 1.42                                          # the opening's radius, its middle above the floor
DRUM = (0., 11.6)
SIDE = 1024


def scroll(n=1024, seed=5):
    """a height picture of rolling clouds: spirals that grow out of each other in rows, as on old bronzes; tiles"""
    from PIL import Image, ImageDraw
    N = n*2; im = Image.new('L', (N, N), 0); d = ImageDraw.Draw(im); r = np.random.default_rng(seed); k = 5; s = N/k
    def line(p, w):
        for ox in (-N, 0, N):
            for oy in (-N, 0, N):
                q = [(x+ox, y+oy) for x, y in p]
                if max(x for x, _ in q) < -w or min(x for x, _ in q) > N+w or max(y for _, y in q) < -w or min(y for _, y in q) > N+w: continue
                d.line(q, fill=255, width=int(w), joint='curve'); [d.ellipse((x-w/2, y-w/2, x+w/2, y+w/2), fill=255) for x, y in (q[0], q[-1])]
    for j in range(k):
        for i in range(k):
            m = 1 if (i+j) % 2 else -1; cx, cy = (i+.5+(j % 2)*.5)*s, (j+.5)*s; t = np.linspace(0, 1, 60); a = t*2*math.pi*1.65; q = s*(.05+.33*t); line([(cx+m*q_*math.cos(b), cy+q_*math.sin(b)) for q_, b in zip(q, a)], s*.075)
            b0 = a[-1]; x0, y0 = cx+m*q[-1]*math.cos(b0), cy+q[-1]*math.sin(b0); u = np.linspace(0, 1, 30); line([(x0+m*s*(.62*v), y0+s*(.20*math.sin(v*3.6)-.30*v)) for v in u], s*.060); line([(cx-m*s*(.10+.42*v), cy+s*(.40-.10*math.sin(v*3.1))) for v in u], s*.045)
    h = np.asarray(im.resize((n, n), 3), float)/255; return pic.blur(h, 2.2)*.75+pic.blur(h, 7.)*.25


def gold_panel():
    q = pic.art('gold_relief_height'); h = scroll() if q is None else pic.blur(q/255, .8); f, g = pic.field(1024, 1.4, 401, low=8), pic.field(1024, 1.9, 402)
    c = pic.ramp(np.clip(h*1.15+(f-.5)*.25, 0, 1), (0, (18, 26, 16)), (.30, (44, 44, 22)), (.55, (142, 98, 36)), (1, (226, 172, 74)))*(.76+.34*g[..., None]); return dict(colour=pic.u8(c), high=h*.9+.1*f, rough=pic.u8(255*np.clip(.66-.38*h+.18*f, 0, 1)), relief=.025)


def hanging():
    """red silk, golden clouds, a mountain among waves; no sign, no beast"""
    q = pic.art('silk_red')
    if q is not None: return pic.u8(q)
    n = 1024; h = np.roll(scroll(n, 9), 90, 0); c = np.asarray(pic.cloth((146, 24, 20), 86, n)['colour'], float); y, x = np.mgrid[0:n, 0:n]/n; f = pic.field(n, 1.2, 411, low=20)
    m = np.clip((h-.42)*5, 0, 1)*(y < .70); top = .74-.16*np.exp(-((x-.5)/.13)**2)-.09*np.exp(-((x-.27)/.08)**2)-.08*np.exp(-((x-.75)/.09)**2); mount = (y > top) & (y < .86); band = np.abs(((y-top)*16) % 1-.5) < .16
    wave = np.abs((np.sqrt(((x*9) % 1-.5)**2+(((y-.80)*12) % 1)**2)*6) % 1-.5) < .18
    c = pic.mix(c, (206, 156, 66), m*(.65+.5*f)); c = pic.mix(c, (34, 54, 58), mount*.85); c = pic.mix(c, (200, 152, 70), (mount & band)*.8); c = pic.mix(c, pic.mix(np.full((n, n, 3), (30., 48, 62)), (190, 150, 84), wave*.9), (y > .84)*1.)
    b = np.minimum(np.minimum(x, 1-x)*.72, np.minimum(y, 1-y)); c = pic.mix(c, (176, 128, 54), (b < .045)*.9); c = pic.mix(c, (58, 18, 14), ((b < .012) | (np.abs(b-.045) < .004))*1.); return pic.u8(c*(.7+.35*pic.field(n, 1.8, 412)[..., None]))


def both(S):
    """the hanging and, below it, the board: two things on one picture"""
    from PIL import Image
    n, m = 2048, 2.1+.42; o, r = np.zeros((n, n, 3), np.uint8), np.full((n, n), 204, np.uint8); k = lambda v: int(round(v/m*n))
    for q, w, y, h, g in ((hanging(), 1.55, 0, 2.1, 204), (board(), 1.72, 2.1, .42, 64)): a = np.asarray(Image.fromarray(pic.u8(q)).resize((k(w), k(y+h)-k(y)), 3)); o[k(y):k(y+h), :k(w)] = a; o[k(y):k(y+h), k(w):] = a[:, -1:]; r[k(y):k(y+h)] = g
    S.material('hanging', colour=o, rough=r, metres=m); S.material('board', like='hanging', metres=m)


def materials(S):
    for n, q, me in (('wall_brick', pic.wall_brick(), 1.6), ('wall_flag', pic.wall_flag(), 2.), ('lacquer', pic.lacquer(), 1.6), ('gold_wall', gold_panel(), 1.5), ('bronze', pic.metal(73, (168, 116, 50), rub=.35), 1.)): S.material(n, metres=me, **q)
    S.material('beam', like='lacquer', metres=1.4, tint=(.80, .74, .74)); S.material('rope', colour=lin(120, 92, 56), rough=.9)       # one picture for all red wood
    S.material('gold', colour=lin(222, 164, 62), rough=.32, metal=.92); S.material('dark', colour=(.0012, .0012, .0016), rough=1.); both(S); S.material('iron', colour=lin(52, 48, 44), rough=.5, metal=.6)


def round_wall(B, m, x0, x1, y1, z, back):
    """planks with the round opening cut out of them, front and back, and the opening's inside"""
    n = 64; a = np.linspace(0, 2*math.pi, n+1)
    for zz in (z, back):
        V, F = [], []
        for i in range(n):
            q = []
            for b in (a[i], a[i+1]):
                c, s = math.cos(b), math.sin(b); t = min((x1 if c > 0 else -x0)/max(abs(c), 1e-9), ((y1-UP) if s > 0 else UP)/max(abs(s), 1e-9)); q.append(((R*c, UP+R*s, zz), (t*c, UP+t*s, zz)))
            k = len(V); V += [q[0][0], q[1][0], q[1][1], q[0][1]]; F += [(k, k+1, k+2), (k, k+2, k+3)]
            # the corners between two rays
            (x2, y2, _), (x3, y3, _) = q[0][1], q[1][1]
            if abs(x2-x3) > 1e-6 and abs(y2-y3) > 1e-6: k = len(V); V += [q[0][1], q[1][1], (x2 if abs(x2-x0) < 1e-6 or abs(x2-x1) < 1e-6 else x3, y2 if abs(y2) < 1e-6 or abs(y2-y1) < 1e-6 else y3, zz)]; F.append((k, k+1, k+2))
        B.tri(m, V, F)
    B.grid('beam', np.array([[(R*math.cos(b), UP+R*math.sin(b), zz) for b in a] for zz in (z, back)]))


def torch_bracket(S, B, x, y, z, yaw, k):
    T = Bag(); T.tube('iron', [(0, -.28, 0), (0, -.26, .16), (0, -.05, .24)], .016, 6); T.lathe('iron', [(.0, -.06), (.05, -.05), (.085, .05), (.09, .12), (.07, .12), (.05, .02)], 12, at=(0, 0, .24)); B.add(T, at=(x, y, z), turn=yaw)
    p = turned(np.array([0, .16, .24]), yaw)+(x, y, z); S.mark(f'torch{k}', *p, yaw); S.lamp(p[0], p[1]+.10, p[2], 6.5, (1., .48, .15), -.45, f'torch{k}'); return p


def drum(S, B, x, z, y=0.):
    """bronze, barrel shaped, cords round it, a rayed sun on its face, and on the face two beasts' heads that look at each other"""
    from dragon import skull
    prof = [(0, 0), (.62, 0), (.66, .05), (.66, .10), (.72, .16), (.79, .45), (.80, .62), (.75, .90), (.70, .96), (.72, 1.0), (.72, 1.05), (.70, 1.07), (.665, 1.055), (0, 1.055)]
    B.lathe('bronze', [(r, h+y) for r, h in prof], 56, at=(x, 0, z), metres=.8); c = np.array([x, y+1.056, z])
    face = pic.drum_face()
    if face:                                                # the cast picture instead of what is modelled below; its square lies from corner to corner
        a = np.linspace(0, 2*math.pi, 56, endpoint=False); T = Bag(); T.tri('drum_face', np.concatenate([np.stack([.664+.664*np.cos(a), 0*a, .664+.664*np.sin(a)], 1), [(.664, 0, .664)]]), [(i, (i+1) % 56, 56) for i in range(56)]); S.material('drum_face', metres=1.328, **face); emit(S, 'drum_face', T, (x-.664, y+1.0585, z-.664))
    for k in range(12 if not face else 0): a = k*math.pi/6; d, e = np.array([math.cos(a), 0, math.sin(a)]), np.array([-math.sin(a), 0, math.cos(a)]); B.tri('gold', [c+d*.13+e*.034+(0, .002, 0), c+d*.13-e*.034+(0, .002, 0), c+d*.30+(0, .002, 0), c+d*.18+(0, .016, 0)], [(0, 1, 3), (1, 2, 3), (2, 0, 3)])
    if not face: B.lathe('gold', [(0, .010), (.12, .006), (.125, 0)], 24, at=c)
    for r in (.33, .42, .61) if not face else (.655,): B.tube('gold', [c+(r*math.cos(a), .003, r*math.sin(a)) for a in np.linspace(0, 2*math.pi, 48, endpoint=False)], .008, 6, close=True)
    for k in range(24 if not face else 0): a = k*math.pi/12; B.lathe('gold', [(.020, 0), (.016, .012), (0, .018)], 8, at=c+(.515*math.cos(a), 0, .515*math.sin(a)))
    for h in (.20, .84): B.tube('rope', [(x+(.755 if h < .5 else .775)*math.cos(a), y+h, z+(.755 if h < .5 else .775)*math.sin(a)) for a in np.linspace(0, 2*math.pi, 48, endpoint=False)], .022, 7, close=True)
    for k in range(16):
        a, b = k*math.pi/8, (k+.5)*math.pi/8; B.tube('rope', [(x+q*math.cos(w), y+h, z+q*math.sin(w)) for q, w, h in ((.765, a, .20), (.815, a+(b-a)*.5, .52), (.785, b, .84))], .013, 6); B.tube('rope', [(x+q*math.cos(w), y+h, z+q*math.sin(w)) for q, w, h in ((.785, b, .84), (.815, b+(b-a)*.5, .52), (.765, b+b-a, .20))], .013, 6)
    V, F = skull(False, .022); J, G = skull(True, .022); s = .165; e = math.radians(20); O = np.array([[1, 0, 0], [0, math.cos(e), math.sin(e)], [0, -math.sin(e), math.cos(e)]])
    for sg in (-1, 1):
        H = Bag(); H.tri('gold', V, F, metres=1.); H.tri('gold', J@O+np.array([0, -.10, .25]), G, metres=1.)
        for q in (-1, 1):
            t = np.linspace(0, 1, 12); H.tube('gold', np.stack([q*(.20+.55*np.sin(t*1.9)), .48+.95*t**.9, .30-1.5*t+.9*t**2.2], 1), .09*(1-t)**.7+.012, 9); eye(H, (q*.30, .285, .87), (q*.80, .10, .59), .10, 'jade', 'slit', 'gold', glint='wet')
            for zz, hh in ((1.74, .30), (1.5, .12), (1.3, .11), (1.1, .10)): H.tube('gold', [(q*.2, -.02, zz), (q*.19, -.02-hh, zz-.02)], (.035, .004), 6)
        for k in range(9): a = (k-4)*.42; t = np.linspace(0, 1, 7)[:, None]; H.tube('gold', np.array([math.sin(a)*.34, .10+.30*math.cos(a), -.05])+np.array([math.sin(a)*.5, .35*math.cos(a)+.1, -.75])*t+np.array([0, .12*math.sin(k), 0])*np.sin(t*3), .075*(1-t[:, 0])+.01, 7)
        B.add(H, at=(x+sg*.50, y+1.17, z), turn=-90*sg, scale=s)


def build(S):
    materials(S); S.material('jade', colour=(.05, .15, .06), rough=.10); S.material('slit', colour=(.002, .002, .002), rough=.08); S.material('wet', colour=(.9, .88, .8), rough=.05); B = Bag(); B.size = dict(wall_brick=1.6, wall_flag=2., lacquer=1.4, beam=1.4, gold_wall=1.5, bronze=.8, rope=.25)
    S.terrain(lambda x, z: np.asarray(x, float)*0-.02, [(24, 1.)], 'wall_flag')
    # forecourt
    size = B.size; Y, P_, G_ = Bag(), Bag(), Bag(); Y.size = P_.size = G_.size = size      # walls seen from inside: the yard, the passage, the room
    for x in (-3.4, 3.4): Y.quad('wall_brick', (x, 0, -7), (x, 0, 0), (x, 4.4, 0), (x, 4.4, -7))
    Y.quad('wall_brick', (-3.4, 0, -7), (3.4, 0, -7), (3.4, 4.4, -7), (-3.4, 4.4, -7)); Y.quad('wall_brick', (-3.4, 4.4, -7), (3.4, 4.4, -7), (3.4, 4.4, 0), (-3.4, 4.4, 0)); inner(S, 'yard', Y, (0, 2, -3.5))
    round_wall(B, 'lacquer', -3.4, 3.4, 4.4, 0., .5)
    a = np.linspace(0, 2*math.pi, 72, endpoint=False)       # the braided rim: three strands that go round each other
    for k in range(3): B.tube('rope', [((R+.10+.040*math.cos(12*b+k*2.094))*math.cos(b), UP+(R+.10+.040*math.cos(12*b+k*2.094))*math.sin(b), -.045-.035*math.sin(12*b+k*2.094)) for b in np.linspace(0, 2*math.pi, 216, endpoint=False)], .036, 7, close=True)
    for x in (-2.35, 2.35): B.box('beam', (x-.16, 0, -.22), (x+.16, 4.4, .02)); B.lathe('gold', [(.0, 0), (.10, .01), (.08, .05), (0, .07)], 14, at=(0, 0, 0)) if False else None
    B.box('beam', (-3.4, 3.62, -.26), (3.4, 3.92, .02)); B.box('beam', (-.95, 2.92, -.16), (.95, 3.50, -.02)); B.box('gold', (-.90, 2.96, -.175), (.90, 3.46, -.165)); Q = Bag(); Q.quad('board', (0, -2.105, 0), (1.715, -2.105, 0), (1.715, -2.515, 0), (0, -2.515, 0)); emit(S, 'sign', Q, (-.8575, 5.52, -.18))
    # passage
    for x in (-1.75, 1.75): P_.quad('wall_brick', (x, 0, .5), (x, 0, 7), (x, 3.0, 7), (x, 3.0, .5)); B.box('beam', (min(x, x*.90), 0, 6.7), (max(x, x*.90), 3.0, 7.0))
    P_.quad('wall_brick', (-1.75, 3.0, .5), (1.75, 3.0, .5), (1.75, 3.0, 7), (-1.75, 3.0, 7)); inner(S, 'passage', P_, (0, 1.5, 3.7))
    for z in (2.2, 4.4): B.box('beam', (-1.75, 2.78, z-.11), (1.75, 3.0, z+.11))
    u, v = np.meshgrid(np.linspace(0, 1, 15), np.linspace(0, 1, 19)); P = np.stack([.05*np.sin(u*9+v*2)*(.3+v*.7), -2.1*v, 1.55*(u-1)], -1); H = Bag(); H.grid('hanging', P); emit(S, 'hanging', H, (-1.70, 2.72, 4.10), smooth=80); B.tube('gold', [(-1.68, 2.75, 2.45), (-1.68, 2.75, 4.2)], .022, 8)
    # the room of gold
    x0, x1, z0, z1, top = -4.6, 4.6, 7., 16.2, 4.3
    for x in (x0, x1): G_.quad('gold_wall', (x, .7, z0), (x, .7, z1), (x, top-.5, z1), (x, top-.5, z0)); B.box('beam', (min(x, x*.985), 0, z0), (max(x, x*.985), .7, z1)); B.box('beam', (min(x, x*.97), top-.5, z0), (max(x, x*.97), top, z1))
    G_.quad('gold_wall', (x0, .7, z1), (x1, .7, z1), (x1, top-.5, z1), (x0, top-.5, z1)); B.box('beam', (x0, 0, z1-.07), (x1, .7, z1)); B.box('beam', (x0, top-.5, z1-.14), (x1, top, z1))
    for s in (-1, 1): G_.quad('gold_wall', (s*1.75, 0, z0), (s*4.6, 0, z0), (s*4.6, top, z0), (s*1.75, top, z0))
    G_.quad('gold_wall', (-1.75, 3.0, z0), (1.75, 3.0, z0), (1.75, top, z0), (-1.75, top, z0)); G_.quad('lacquer', (x0, top, z0), (x1, top, z0), (x1, top, z1), (x0, top, z1)); inner(S, 'gold', G_, (0, 2, 11.6))
    for k in range(1, 6): B.box('beam', (x0, top-.22, z0+k*1.53-.09), (x1, top, z0+k*1.53+.09)); B.box('beam', (x0+k*1.53-.09, top-.20, z0), (x0+k*1.53+.09, top, z1))
    k = 0
    for x in (-3.4, 3.4):
        for z in (8.2, 11.6, 15.0): B.lathe('lacquer', [(.0, 0), (.36, 0), (.36, .18), (.27, .26)], 24, at=(x, 0, z)); B.lathe('beam', [(.24, .24), (.235, 2.2), (.225, top)], 24, at=(x, 0, z), metres=1.4); [B.lathe('gold', [(.25, h), (.262, h+.02), (.262, h+.14), (.25, h+.16)], 24, at=(x, 0, z)) for h in (.42, 3.3)]; torch_bracket(S, B, x*.93, 2.0, z, -90 if x > 0 else 90, k); k += 1
    for s in (-1, 1): torch_bracket(S, B, s*1.70, 1.95, 1.3, -90*s, 6+(s > 0)); torch_bracket(S, B, s*1.95, 2.1, -.1, 180, 8+(s > 0))
    for r, h0, h1 in ((2.1, 0, .12), (1.75, .12, .24)): B.lathe('wall_flag', [(0, h0), (r, h0), (r, h1-.02), (r-.02, h1), (0, h1)], 48, at=(DRUM[0], 0, DRUM[1]), metres=2.)
    drum(S, B, DRUM[0], DRUM[1], .24)
    emit(S, 'room', B, smooth=45)
    S.inside(-3.5, -1, -7.1, 3.5, 4.5, 16.4, .0) if hasattr(S, 'inside') else None; S.inside(-4.7, -1, 6.9, 4.7, 4.5, 16.4, .0) if hasattr(S, 'inside') else None; S.mark('door', 0, 0, -1.2, 0); S.mark('passage', 0, 0, 3.4, 0); S.mark('drum', DRUM[0], .24, DRUM[1]-1.25, 0); S.sky(hour=1.)


def board():
    """the board over the door, read from the right: 勿啓, do not open. Gold on black lacquer"""
    from PIL import Image, ImageDraw, ImageFont
    w, h = 2048, 500; im = Image.new('L', (w, h), 0); d = ImageDraw.Draw(im); f = ImageFont.truetype(os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts', 'batang.ttc'), 390)
    for x, t in ((.27, '\u5553'), (.73, '\u52ff')): d.text((w*x, h*.47), t, font=f, fill=255, anchor='mm', stroke_width=7, stroke_fill=255)
    n = 2048; dx, dy = [((pic.field(n, 2., s)-.5)*14)[:h, :w] for s in (422, 423)]; y, x = np.mgrid[0:h, 0:w]; g = np.asarray(im, float)/255; g = g[np.clip(y+dy, 0, h-1).astype(int), np.clip(x+dx, 0, w-1).astype(int)]; g = np.clip((pic.blur(g, 1.6)-.42)*7, 0, 1)
    a = pic.field(n, 1.4, 421)[:h, :w]; c = np.array((15., 11, 10))+a[..., None]*12; worn = np.clip((pic.field(n, 1.3, 424, low=12)[:h, :w]-.18)*6, .25, 1); c = pic.mix(c, (212, 158, 70), g*worn); b = np.minimum(np.minimum(x, w-1-x), np.minimum(y, h-1-y)); return pic.u8(pic.mix(c, (150, 104, 40), ((b > 16) & (b < 26))*.8))
