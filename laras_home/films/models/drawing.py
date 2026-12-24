"""The keeper's evidence in prison.film, scratched into the floor with one finger: her, with wings, at a desk, and what stands before it.
Only the lines, 1.25 x .95 m, 0 0 0 in the middle; the top of the picture lies along +z."""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from modelkit import SOFT

SIDE = 1024
WIDE, HIGH = 1.25, .95


def picture(n=SIDE):
    r = np.random.default_rng(11)
    im = Image.new('L', (n, n), 0)
    d = ImageDraw.Draw(im)

    def scratch(pts, wide=11., twice=.35):
        """a line of one who has never held anything to draw with: it trembles, overshoots, and is gone over again here and there"""
        p = np.array(pts, float)
        for again in range(1+(r.random() < twice)):
            q = p+r.normal(size=p.shape)*(3+4*again)
            out = []
            for a, b in zip(q[:-1], q[1:]):
                m = max(2, int(np.hypot(*(b-a))/14))
                t = np.linspace(0, 1, m, endpoint=False)[:, None]
                out.append(a+(b-a)*t+np.cumsum(r.normal(size=(m, 2)), 0)*.55)
            c = np.concatenate(out+[q[-1:]])
            for i in range(len(c)-1):
                w = 1.35*wide*(.75+.35*np.sin(i*.31+again)+.2*r.random())
                d.line([tuple(c[i]), tuple(c[i+1])], fill=255, width=max(3, int(w)))
                d.ellipse([c[i][0]-w/2, c[i][1]-w/2, c[i][0]+w/2, c[i][1]+w/2], fill=255)

    def ring(x, y, a, b, start=0., turns=1.04, n_=22):
        t = np.linspace(start, start+6.2832*turns, n_)
        return np.stack([x+a*np.cos(t), y+b*np.sin(t)], 1)
    # the desk
    scratch([(395, 560), (905, 548)], 12, 1)
    scratch([(430, 562), (424, 800)], 10)
    scratch([(868, 552), (880, 792)], 10)
    scratch([(430, 640), (866, 632)], 7, 0)
    for k in range(4):                                               # papers, a high pile
        scratch([(770+r.integers(-8, 8), 540-k*16), (862+r.integers(-8, 8), 537-k*16)], 6, 0)
    # her: round head, hair on one side, a great smile, two wings as large as the rest of her
    scratch(ring(640, 270, 66, 72, -1.2), 10, 1)
    scratch([(585, 232), (640, 190), (706, 226), (722, 300)], 9)
    scratch([(606, 292), (624, 316), (652, 320), (682, 288)], 9, 1)
    for x in (617, 664):
        scratch(ring(x, 254, 6, 6, 0, 1.1, 8), 7, 0)
    scratch([(622, 344), (598, 552)], 10)
    scratch([(662, 344), (694, 550)], 10)
    scratch([(610, 410), (520, 470), (486, 545)], 9)                 # her arms, on the desk
    scratch([(676, 410), (746, 462), (752, 540)], 9)
    scratch([(604, 392), (470, 210), (352, 150), (330, 300), (404, 420), (590, 452)], 11, 1)
    scratch([(682, 388), (812, 196), (930, 140), (956, 290), (880, 414), (696, 446)], 11, 1)
    for a, b in (((372, 190), (560, 424)), ((356, 290), (560, 436)), ((912, 186), (722, 416)), ((934, 290), (716, 432))):
        scratch([a, b], 6, 0)
    # before the desk, small: one of hers, too many arms, a line for a mouth
    scratch(ring(190, 560, 40, 44, .4), 9)
    scratch([(190, 606), (186, 728)], 9)
    scratch([(186, 726), (150, 806)], 9)
    scratch([(186, 726), (232, 800)], 9)
    for y, u in ((634, -26), (654, 8), (676, 34)):
        scratch([(190, y), (118, y+u)], 7, 0)
        scratch([(190, y), (266, y+u-10)], 7, 0)
    scratch([(176, 578), (208, 576)], 6, 0)
    for x in (176, 204):
        scratch(ring(x, 552, 4, 4, 0, 1.1, 7), 6, 0)
    # the ground they stand on, and under everything three fingers at once: it has signed
    scratch([(70, 812), (965, 800)], 8, 1)
    for k in range(3):
        scratch([(396+k*7, 868+k*26), (470, 884+k*26), (560+k*5, 866+k*26), (640, 878+k*26)], 8, 0)
    return im.filter(ImageFilter.GaussianBlur(1.1))


def build(M):
    a = np.asarray(picture(), np.float32)/255
    r = np.random.default_rng(3)
    chips = np.asarray(Image.fromarray((r.random((SIDE//4, SIDE//4))*255).astype(np.uint8)).resize((SIDE, SIDE), 3), np.float32)/255
    a = np.clip((a*(.62+.5*chips)-.30)/.25, 0, 1)                    # the edges of a scratch crumble; blended, not cut out: from afar thin lines would be gone
    c = np.array([.62, .55, .45])*(.75+.45*chips[..., None])
    M.material('scratch', colour=c, alpha=a, rough=.95, flags=SOFT)
    x, z = WIDE/2, HIGH/2
    M.mesh([(-x, .03, z), (x, .03, z), (x, .03, -z), (-x, .03, -z)], [(0, 2, 1), (0, 3, 2)], 'scratch', uv=[(.001, .001), (.999, .001), (.999, .999), (.001, .999)], smooth_=0)
