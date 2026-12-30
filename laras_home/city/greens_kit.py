"""Models for the greens: parks, the Minster's close, Ringway's furniture, dock aprons, estate greens, the sea front.

Kit builds in metres (greens_mesh.py): x along the front, y up, z out towards whoever looks at it. Every maker here is
build(k) and goes into fit_s_greens.py. Colours are the council's of 1997: park green, cream, black iron, white lines,
and Ministry of Transport blue and green signs.
"""
import math

import numpy as np

from greens_mesh import Kit, rgb

IRON = ('metal', rgb(34, 38, 36))
PARK_GREEN = ('gloss', rgb(34, 74, 48))
CREAM = ('gloss', rgb(228, 220, 192))
WHITE = ('gloss', rgb(238, 238, 232))
BLACK = ('gloss', rgb(22, 24, 24))
RED = ('gloss', rgb(192, 30, 30))
YELLOW = ('gloss', rgb(248, 204, 28))
BLUE_SIGN = ('gloss', rgb(18, 62, 152))
GREEN_SIGN = ('gloss', rgb(18, 92, 54))
GALV = ('steel', rgb(168, 172, 170))
PLATE = ('steel', rgb(142, 146, 146))
TIMBER = ('wood', rgb(120, 90, 58))
TIMBER_DARK = ('wood', rgb(76, 56, 36))
SOIL = 'soil'
LETTER_W = ('gloss', rgb(248, 248, 242))
LETTER_K = ('gloss', rgb(18, 18, 18))
LETTER_Y = ('gloss', rgb(252, 212, 40))

# Spray cells in leaves texture (same as trees.py)
LEAF_OVAL = (0.004, 0.504, 0.496, 0.996)
LEAF_LOBED = (0.504, 0.504, 0.996, 0.996)
LEAF_BOUGH = (0.004, 0.004, 0.496, 0.496)
LEAF_SMALL = (0.504, 0.004, 0.996, 0.496)


def post(k, x, z, h, r, m, n=6):
    k.lathe([(r, 0), (r, h), (0, h + r * 0.6)], n if k.fine else 4, m, (x, 0, z))


def panel(k, w, h, y, m, edge=None, deep=0.04, z=0.0):
    """A flat board facing +z, its middle at x 0, bottom at y."""
    k.box(-w / 2, y, z - deep / 2, w / 2, y + h, z + deep / 2, m)
    if m in (BLUE_SIGN, GREEN_SIGN):                         # sheet aluminium: painted on the face alone
        k.box(-w / 2, y, z - deep / 2 - .004, w / 2, y + h, z - deep / 2 + .012, PLATE)
        if k.fine:                                           # two rails across the back carry it
            for f in (.22, .74):
                k.box(-w / 2 + .05, y + h * f, z - deep / 2 - .034, w / 2 - .05, y + h * f + .05, z - deep / 2 - .004, GALV)
    if edge is not None and k.fine:
        e = min(w, h) * 0.055
        zf = z + deep / 2
        for a, b, c, d in ((-w / 2, y, w / 2, y + e), (-w / 2, y + h - e, w / 2, y + h),
                           (-w / 2, y, -w / 2 + e, y + h), (w / 2 - e, y, w / 2, y + h)):
            k.box(a, b, zf, c, d, zf + 0.006, edge)


def words(k, lines, y0, high, m, z, wide, gap=1.5):
    """Lines of letters from the top down, centred, on a board's face at z."""
    y = y0
    for text in lines:
        k.letters(text, 0.0, y - high, z, high, m, deep=0.005, lift=0.003, wide=wide)
        y -= high * gap


# ---------------------------------------------------------------------------------------------------- park
def bandstand(k):
    """An octagonal cast-iron bandstand of 1898 on a brick plinth, cream and green, with a verdigris roof."""
    r, n = 4.2, 8
    a = np.arange(n) * 2 * math.pi / n + math.pi / 8
    ring = np.stack([np.cos(a), np.sin(a)], 1)
    k.lathe([(r + 0.15, 0), (r + 0.15, 0.9), (r + 0.3, 0.95), (r + 0.3, 1.05), (0, 1.05)], n,
            ('brick_red', rgb(150, 70, 52)), a0=math.pi / 8)
    k.lathe([(r + 0.32, 1.05), (r + 0.32, 1.1), (0, 1.1)], n, ('sandstone', rgb(202, 188, 162)), a0=math.pi / 8)
    # steps on the +z side
    for i in range(4):
        k.box(-1.05, 0.275 * i, r + 0.25 + 0.32 * (3 - i), 1.05, 0.275 * (i + 1), r + 0.25 + 0.32 * (4 - i),
              ('sandstone', rgb(196, 182, 156)))
    for s in (-1.02, 1.02):
        k.line([(s, 0.95, r + 1.5), (s, 1.95, r + 0.25)], 0.04, PARK_GREEN)
        k.line([(s, 0.0, r + 1.5), (s, 0.95, r + 1.5)], 0.04, PARK_GREEN)
    for c in ring * r:
        post(k, c[0], c[1], 4.15, 0.075, CREAM if k.fine else PARK_GREEN, 8)
        k.box(c[0] - 0.1, 1.1, c[1] - 0.1, c[0] + 0.1, 1.38, c[1] + 0.1, PARK_GREEN)
        k.box(c[0] - 0.11, 3.95, c[1] - 0.11, c[0] + 0.11, 4.16, c[1] + 0.11, PARK_GREEN)
    # railing between columns, open at the steps
    for i in range(n):
        p, q = ring[i] * r, ring[(i + 1) % n] * r
        if abs((p[0] + q[0]) / 2) < 1.1 and (p[1] + q[1]) > 0:
            continue
        d = q - p
        l = float(np.hypot(*d))
        with k.at(p[0], 1.1, p[1], -math.degrees(math.atan2(d[1], d[0]))):
            k.box(0, 0.85, -0.03, l, 0.91, 0.03, PARK_GREEN)
            k.box(0, 0.05, -0.03, l, 0.1, 0.03, PARK_GREEN)
            if k.fine:
                for j in range(1, int(l / 0.16)):
                    k.box(j * 0.16 - 0.012, 0.1, -0.012, j * 0.16 + 0.012, 0.85, 0.012, PARK_GREEN)
    # frieze, brackets, and domed copper roof
    k.lathe([(r + 0.25, 4.15), (r + 0.25, 4.52), (r + 0.48, 4.56), (r + 0.48, 4.64)], n, CREAM, a0=math.pi / 8, cap=False)
    k.lathe([(r + 0.48, 4.64), (r * 0.56, 5.65), (r * 0.22, 6.05), (0.18, 6.35), (0, 6.95)], n,
            ('copper', rgb(76, 114, 98)), a0=math.pi / 8)
    k.lathe([(r + 0.25, 4.15), (0, 4.16)], n, ('planks', rgb(206, 194, 172)), a0=math.pi / 8)
    k.lathe([(0.05, 6.95), (0.03, 7.45), (0, 7.5)], 5, IRON)


def bandstand_chairs(k):
    """Folding deckchairs in rows before the bandstand, green and cream canvas."""
    for row in range(2):
        for i in range(6):
            x, z = -3.0 + 1.2 * i + (0.45 if row % 2 else 0.0), row * 1.45
            with k.at(x, 0, z, 180 + ((i * 37 + row * 11) % 9) - 4):
                for s in (-0.28, 0.28):
                    k.line([(s, 0.0, -0.36), (s, 0.45, -0.32)], 0.035, TIMBER)
                    k.line([(s, 0.0, 0.26), (s, 0.92, 0.30)], 0.035, TIMBER)
                    k.line([(s, 0.44, -0.33), (s, 0.35, 0.28)], 0.03, TIMBER)
                col = rgb(44, 112, 70) if (i + row) % 2 else rgb(232, 224, 200)
                k.quads([[(-0.26, 0.38, -0.32), (0.26, 0.38, -0.32), (0.26, 0.90, 0.28), (-0.26, 0.90, 0.28)]],
                        ('cloth', col), two=True)


def swings(k):
    """A pair of swings on a galvanised A-frame, seats on chains, over red rubber safety tiles."""
    for x in (-2.0, 2.0):
        for s in (-1, 1):
            k.line([(x, 0, s * 0.95), (x, 2.45, 0)], 0.075, GALV)
    k.line([(-2.08, 2.45, 0), (2.08, 2.45, 0)], 0.085, GALV)
    for x in (-0.85, 0.85):
        for s in (-0.22, 0.22):
            k.line([(x + s, 2.42, 0), (x + s, 0.46, 0)], 0.015, IRON)
        k.box(x - 0.26, 0.42, -0.1, x + 0.26, 0.47, 0.1, ('rubber', rgb(28, 28, 30)))
    k.box(-2.6, 0.0, -1.7, 2.6, 0.04, 1.7, ('concrete', rgb(156, 68, 56)), 'd')


def slide(k):
    """A steel slide with a ladder, chute on -z side, over red rubber safety tiles."""
    h = 2.05
    for x in (-0.32, 0.32):
        k.line([(x, 0.04, 1.65), (x, h + 0.9, 0.55)], 0.05, GALV)
        k.line([(x, h, 0.42), (x, h + 0.9, 0.42)], 0.05, GALV)
        k.line([(x, h + 0.85, 0.55), (x, h + 0.85, 0.0)], 0.045, GALV)
    for i in range(1, 8):
        t = i / 8.0
        k.line([(-0.32, h * t, 1.65 - 1.1 * t), (0.32, h * t, 1.65 - 1.1 * t)], 0.035, GALV)
    k.box(-0.36, h - 0.05, 0.0, 0.36, h, 0.56, GALV)
    pts = [(0, h, 0.0), (0, h * 0.85, -0.5), (0, h * 0.46, -1.65), (0, 0.45, -2.75), (0, 0.32, -3.25)]
    for (x0, y0, z0), (x1, y1, z1) in zip(pts[:-1], pts[1:]):
        k.quads([[(-0.26, y0, z0), (0.26, y0, z0), (0.26, y1, z1), (-0.26, y1, z1)]], ('chrome', rgb(206, 206, 202)), two=True)
        for s in (-0.28, 0.28):
            k.quads([[(s, y0, z0), (s, y1, z1), (s, y1 + 0.22, z1), (s, y0 + 0.22, z0)]], ('steel', rgb(188, 42, 34)), two=True)
    for x in (-0.26, 0.26):
        k.line([(x, 0.32, -3.25), (x, 0.04, -3.25)], 0.045, GALV)
        k.line([(x, h * 0.46, -1.65), (x, 0.04, -1.65)], 0.045, GALV)
    k.box(-1.35, 0.0, -3.9, 1.35, 0.04, 2.2, ('concrete', rgb(156, 68, 56)), 'd')


def roundabout_play(k):
    """A small playground roundabout: steel disc with four yellow rails over rubber tiles."""
    k.lathe([(1.22, 0.25), (1.22, 0.33), (0, 0.34)], 14, ('steel', rgb(42, 108, 168)))
    k.lathe([(0.12, 0.04), (0.12, 0.25)], 8, GALV, cap=False)
    for i in range(4):
        a = i * math.pi / 2
        k.line([(math.cos(a) * 1.12, 0.33, math.sin(a) * 1.12), (math.cos(a) * 0.16, 1.02, math.sin(a) * 0.16)],
               0.038, ('steel', rgb(232, 198, 32)))
    k.box(-1.85, 0.0, -1.85, 1.85, 0.04, 1.85, ('concrete', rgb(156, 68, 56)), 'd')


def play_fence(k):
    """One 2.5 m bay of low green bow-top playground fence."""
    for x in (0.0, 2.5):
        k.box(x - 0.035, 0, -0.035, x + 0.035, 1.02, 0.035, PARK_GREEN)
    k.box(0, 0.9, -0.018, 2.5, 0.95, 0.018, PARK_GREEN)
    k.box(0, 0.1, -0.018, 2.5, 0.14, 0.018, PARK_GREEN)
    if k.fine:
        for i in range(1, 18):
            x = i * (2.5 / 18.0)
            k.box(x - 0.009, 0.14, -0.009, x + 0.009, 0.92, 0.009, PARK_GREEN)


def tennis_net(k):
    """Net posts and a sagging net across a court, 12.8 m between posts."""
    for x in (-6.4, 6.4):
        k.lathe([(0.045, 0), (0.045, 1.08), (0, 1.11)], 6, PARK_GREEN, (x, 0, 0))
    # Two non-overlapping halves sagging to 0.914 m at centre
    k.quads([
        [(-6.4, 0.08, 0), (0.0, 0.08, 0), (0.0, 0.914, 0), (-6.4, 1.07, 0)],
        [(0.0, 0.08, 0), (6.4, 0.08, 0), (6.4, 1.07, 0), (0.0, 0.914, 0)],
    ], ('net', rgb(32, 34, 34)), two=True)
    # White headband tape following sag
    k.line([(-6.4, 1.07, 0), (0.0, 0.914, 0), (6.4, 1.07, 0)], 0.055, WHITE, d=0.04)
    # Centre strap
    k.box(-0.025, 0.0, -0.025, 0.025, 0.92, 0.025, WHITE)


def court_fence(k):
    """One 3 m bay of tennis chain-link fence, 2.75 m high, green posts and mesh."""
    for x in (0.0, 3.0):
        k.box(x - 0.035, 0, -0.035, x + 0.035, 2.8, 0.035, PARK_GREEN)
    k.box(0, 2.72, -0.022, 3.0, 2.77, 0.022, PARK_GREEN)
    k.box(0, 1.38, -0.015, 3.0, 1.42, 0.015, PARK_GREEN)
    k.quads([[(0, 0.05, 0), (3.0, 0.05, 0), (3.0, 2.72, 0), (0, 2.72, 0)]], ('net', rgb(42, 74, 52)), two=True)


def bowls_hut(k):
    """The bowling club's timber pavilion: verandah, white weatherboards, gable clock."""
    w, d, h = 6.0, 4.0, 2.65
    k.box(-w / 2 - 0.2, 0, -d / 2 - 0.2, w / 2 + 0.2, 0.3, d / 2 + 1.6, ('concrete', rgb(172, 170, 162)))
    k.box(-w / 2, 0.3, -d / 2, w / 2, h, d / 2, ('stucco', rgb(238, 234, 222)))
    for x in (-1.8, 1.8):
        k.box(x - 0.6, 0.95, d / 2, x + 0.6, 2.0, d / 2 + 0.04, ('glass', rgb(56, 68, 76)))
        k.box(x - 0.66, 0.9, d / 2 + 0.02, x + 0.66, 0.96, d / 2 + 0.09, PARK_GREEN)
    k.box(-0.5, 0.3, d / 2, 0.5, 2.2, d / 2 + 0.06, PARK_GREEN)
    for x in (-w / 2, -1.0, 1.0, w / 2):
        k.box(x - 0.06, 0.3, d / 2 + 1.4, x + 0.06, h, d / 2 + 1.52, PARK_GREEN)
    k.gable(-w / 2 - 0.3, w / 2 + 0.3, -d / 2 - 0.3, d / 2 + 1.7, h, 1.25,
            ('tiles', rgb(134, 62, 46)), over=0.12, wall=('stucco', rgb(238, 234, 222)))
    # Vertical clock face in the front gable
    k.disc_z(0.0, h + 0.52, 0.28, d / 2 + 1.72, PARK_GREEN, 14)
    k.disc_z(0.0, h + 0.52, 0.24, d / 2 + 1.73, WHITE, 14)
    k.box(-0.015, h + 0.52, d / 2 + 1.735, 0.015, h + 0.72, d / 2 + 1.75, BLACK)
    k.box(0.0, h + 0.505, d / 2 + 1.735, 0.16, h + 0.535, d / 2 + 1.75, BLACK)
    k.box(-1.6, 2.22, d / 2 + 1.5, 1.6, 2.54, d / 2 + 1.56, PARK_GREEN)
    words(k, ['KINGSMERE BOWLING CLUB'], 2.48, 0.16, LETTER_W, d / 2 + 1.56, 3.0)


def keeper_hut(k):
    """The park keeper's brick hut with hipped slate roof, green door and water butt."""
    w, d, h = 3.2, 2.6, 2.4
    k.box(-w / 2, 0, -d / 2, w / 2, h, d / 2, ('brick_red', rgb(150, 72, 54)))
    k.box(-0.45, 0, d / 2, 0.45, 2.02, d / 2 + 0.05, PARK_GREEN)
    k.box(0.75, 1.0, d / 2, 1.38, 1.72, d / 2 + 0.04, ('glass', rgb(50, 60, 66)))
    k.box(0.71, 0.95, d / 2 + 0.02, 1.42, 1.0, d / 2 + 0.12, ('sandstone', rgb(202, 192, 172)))
    k.gable(-w / 2 - 0.25, w / 2 + 0.25, -d / 2 - 0.25, d / 2 + 0.25, h, 0.9,
            ('slate', rgb(72, 76, 82)), over=0.06, wall=('brick_red', rgb(150, 72, 54)), hip0=0.8, hip1=0.8)
    k.lathe([(0.3, 0), (0.32, 0.82), (0, 0.83)], 10, PARK_GREEN, (-1.1, 0, d / 2 + 0.42))
    k.box(-0.55, 2.08, d / 2, 0.55, 2.3, d / 2 + 0.05, CREAM)
    words(k, ['PARK KEEPER'], 2.26, 0.1, LETTER_K, d / 2 + 0.05, 1.0)


def notice(k, title="QUEEN'S PARK"):
    """A borough park noticeboard on two green posts: name, opening hours, bylaws."""
    for x in (-0.58, 0.58):
        k.box(x - 0.045, 0, -0.045, x + 0.045, 2.02, 0.045, PARK_GREEN)
    panel(k, 1.35, 0.95, 1.0, PARK_GREEN, CREAM, 0.055)
    k.box(-0.62, 1.06, 0.028, 0.62, 1.64, 0.032, ('stucco', rgb(238, 234, 220)))
    words(k, [title.upper()], 1.87, 0.13, LETTER_W, 0.030, 1.2)
    words(k, ['KINGSMERE BOROUGH COUNCIL', 'OPEN 7.30 AM TILL DUSK', 'NO CYCLING  DOGS ON LEADS', 'BYELAWS IN FORCE'],
          1.58, 0.058, LETTER_K, 0.033, 1.12, 1.9)


def parish_notice(k):
    """A glazed oak cathedral close noticeboard under a gabled hood."""
    for x in (-0.65, 0.65):
        k.box(x - 0.055, 0, -0.055, x + 0.055, 2.15, 0.055, TIMBER_DARK)
    panel(k, 1.5, 1.05, 1.05, TIMBER_DARK, CREAM, 0.08)
    k.box(-0.68, 1.12, 0.041, 0.68, 1.78, 0.045, ('gloss', rgb(30, 52, 86)))
    k.gable(-0.88, 0.88, -0.22, 0.22, 2.12, 0.28, ('slate', rgb(72, 76, 82)), over=0.05, wall=TIMBER_DARK)
    words(k, ['KINGSMERE MINSTER'], 2.02, 0.13, LETTER_Y, 0.043, 1.32)
    words(k, ['MATINS 8.00  EVENSONG 5.30', 'SERVICES DAILY  ALL WELCOME', 'PLEASE RESPECT THE CLOSE'],
          1.68, 0.068, LETTER_W, 0.046, 1.25, 1.95)


def gate_pier(k):
    """A park gate pier: brick with stone cap and ball finial, 2.25 m."""
    k.box(-0.32, 0, -0.32, 0.32, 1.82, 0.32, ('brick_red', rgb(142, 68, 52)))
    k.box(-0.38, 1.82, -0.38, 0.38, 1.97, 0.38, ('sandstone', rgb(208, 196, 172)))
    k.lathe([(0.14, 1.97), (0.21, 2.08), (0.19, 2.21), (0.08, 2.28), (0, 2.3)], 10 if k.fine else 5,
            ('sandstone', rgb(208, 196, 172)))


def gate_open(k):
    """A pair of black iron park gates folded open symmetrically inward (-z) against piers at x=+-1.7."""
    for s in (-1, 1):
        # Left leaf hinges at x=-1.55 and swings -z (inward); right leaf hinges at x=+1.55 and swings -z (inward)
        x = s * 1.55
        k.box(x - 0.03, 0.1, -1.45, x + 0.03, 0.16, 0.0, IRON)
        k.box(x - 0.03, 1.5, -1.45, x + 0.03, 1.56, 0.0, IRON)
        k.box(x - 0.03, 0.1, -1.45, x + 0.03, 1.72, -1.39, IRON)
        if k.fine:
            for i in range(11):
                z = -0.08 - i * 0.125
                k.box(x - 0.012, 0.16, z - 0.012, x + 0.012, 1.74, z + 0.012, IRON)
        else:
            k.box(x - 0.012, 0.16, -1.4, x + 0.012, 1.5, -0.05, IRON)


def rose_arch(k):
    """A wrought-iron park rose pergola arch (2.4 m clear width, 2.5 m high) draped with leaves and roses."""
    for x in (-1.2, 1.2):
        for z in (-0.35, 0.35):
            k.box(x - 0.025, 0, z - 0.025, x + 0.025, 1.9, z + 0.025, PARK_GREEN)
        k.box(x - 0.02, 0.9, -0.35, x + 0.02, 0.94, 0.35, PARK_GREEN)
        k.box(x - 0.02, 1.5, -0.35, x + 0.02, 1.54, 0.35, PARK_GREEN)
    pts = [(1.2 * math.cos(a), 1.9 + 0.72 * math.sin(a)) for a in np.linspace(0, math.pi, 11 if k.fine else 6)]
    for z in (-0.35, 0.35):
        k.line([(x, y, z) for x, y in pts], 0.04, PARK_GREEN)
    for x, y in pts[::2]:
        k.line([(x, y, -0.36), (x, y, 0.36)], 0.03, PARK_GREEN)
    # Climbing foliage & blossoms
    r = k.r
    for x, y in pts:
        k.spray((x + r.uniform(-0.1, 0.1), y - 0.12, r.uniform(-0.35, 0.35)), 0.55, 0.45,
                r.uniform(0, 180), 0.15, 'leaves', LEAF_OVAL)
        if k.fine:
            k.spray((x + r.uniform(-0.08, 0.08), y - 0.06, r.uniform(-0.3, 0.3)), 0.34, 0.34,
                    r.uniform(0, 180), 0.1, 'flowers')


def council_bed(k, w=4.4, d=2.0, style=0):
    """A rectangular council flower bed with sandstone edging, mounded soil and bright 1997 civic bedding."""
    hw, hd = w / 2.0, d / 2.0
    for a, b, c, e in ((-hw, -hd, hw, -hd + 0.12), (-hw, hd - 0.12, hw, hd),
                       (-hw, -hd, -hw + 0.12, hd), (hw - 0.12, -hd, hw, hd)):
        k.box(a, 0.0, b, c, 0.16, e, ('sandstone', rgb(196, 184, 160)), 'd')
    k.box(-hw + 0.1, 0.02, -hd + 0.1, hw - 0.1, 0.14, hd - 0.1, SOIL, 'd')
    r = k.r
    count = (32 if k.fine else 12)
    for i in range(count):
        x = r.uniform(-hw + 0.22, hw - 0.22)
        z = r.uniform(-hd + 0.22, hd - 0.22)
        if i % 4 == 0:
            k.spray((x, 0.11, z), 0.58, 0.44, r.uniform(0, 180), 0.1, 'leaves', LEAF_SMALL)
        else:
            k.spray((x, 0.12, z), 0.54, 0.48, r.uniform(0, 180), 0.08, 'flowers')


def shrubbery(k, r_max=2.4):
    """A park shrubbery mound: layered dark green foliage sprays and woody stems."""
    r = k.r
    k.lathe([(r_max * 0.92, 0.0), (r_max * 0.65, 0.12), (0, 0.18)], 8 if k.fine else 5, SOIL)
    n = 26 if k.fine else 10
    for i in range(n):
        ang = r.uniform(0, math.tau)
        rad = r_max * 0.8 * math.sqrt(r.random())
        h = (1.0 - 0.45 * rad / r_max) * r.uniform(0.75, 1.45)
        w = r.uniform(0.85, 1.30)
        cell = LEAF_LOBED if i % 2 else LEAF_OVAL
        k.spray((rad * math.cos(ang), 0.1, rad * math.sin(ang)), w, h, r.uniform(0, 180),
                r.uniform(-0.18, 0.18), 'leaves', cell, ao=0.65 + 0.35 * (rad / r_max))


def willow_tree(k):
    """A large weeping willow for ponds and Abbey Meadows riverside: gnarled trunk and hanging green curtains."""
    r = k.r
    k.lathe([(0.48, 0), (0.34, 0.5), (0.28, 2.2), (0.22, 3.6)], 8 if k.fine else 5, ('bark', rgb(104, 88, 70)), cap=False)
    for i in range(6):
        a = i * math.tau / 6 + r.uniform(-0.2, 0.2)
        p0 = (0.0, 2.6 + (i % 2) * 0.4, 0.0)
        p1 = (math.cos(a) * 1.9, 4.4 + r.uniform(-0.3, 0.4), math.sin(a) * 1.9)
        p2 = (math.cos(a) * 3.4, 3.8 + r.uniform(-0.3, 0.3), math.sin(a) * 3.4)
        k.tube([p0, p1, p2], [0.16, 0.10, 0.05], ('bark', rgb(104, 88, 70)), 4 if k.fine else 3, cap=False)
    n = 44 if k.fine else 14
    for i in range(n):
        a = r.uniform(0, math.tau)
        rad = r.uniform(1.4, 4.3)
        y_top = 4.9 - 0.25 * rad + r.uniform(-0.4, 0.5)
        drop = r.uniform(1.8, 3.2)
        x, z = math.cos(a) * rad, math.sin(a) * rad
        k.spray((x, max(0.55, y_top - drop), z), r.uniform(1.3, 1.9), drop,
                math.degrees(a) + r.uniform(-40, 40), 0.06, 'leaves', LEAF_SMALL, ao=0.55 + 0.45 * (rad / 4.3))


def lime_tree(k):
    """A tall stately avenue lime tree (for Minster Close and Queen's Park avenues)."""
    r = k.r
    k.lathe([(0.36, 0), (0.26, 0.6), (0.22, 3.2), (0.14, 5.8)], 8 if k.fine else 5, ('bark', rgb(92, 82, 72)), cap=False)
    for i in range(5):
        a = i * math.tau / 5 + 0.3
        k.tube([(0, 3.1 + 0.35 * (i % 2), 0), (math.cos(a) * 1.4, 5.2, math.sin(a) * 1.4),
                (math.cos(a) * 2.2, 7.0, math.sin(a) * 2.2)], [0.13, 0.08, 0.04], ('bark', rgb(92, 82, 72)), 4, cap=False)
    n = 42 if k.fine else 14
    for i in range(n):
        u = r.uniform(0, 1)
        a = r.uniform(0, math.tau)
        y = 3.0 + u * 5.8
        rad_max = 3.1 * math.sin(min(1.0, max(0.1, u)) * math.pi) ** 0.7
        rad = rad_max * math.sqrt(r.random())
        k.spray((math.cos(a) * rad, y, math.sin(a) * rad), r.uniform(1.3, 1.9), r.uniform(1.2, 1.8),
                r.uniform(0, 180), r.uniform(-0.25, 0.25), 'leaves', LEAF_OVAL, ao=0.5 + 0.5 * u)


def daisy_tuft(k):
    """Long grass tufts and wild daisies under park trees and along lawn edges."""
    r = k.r
    n = 18 if k.fine else 7
    for i in range(n):
        a = r.uniform(0, math.tau)
        d = r.uniform(0.0, 1.3)
        x, z = d * math.cos(a), d * math.sin(a)
        k.spray((x, 0.0, z), 0.42, 0.36, r.uniform(0, 180), 0.12, 'leaves', LEAF_SMALL)
        if i % 2 == 0:
            k.box(x - 0.035, 0.06, z - 0.035, x + 0.035, 0.11, z + 0.035, WHITE)
            k.box(x - 0.015, 0.11, z - 0.015, x + 0.015, 0.125, z + 0.015, YELLOW)


def reed_clump(k):
    """Pond-edge reeds and irises."""
    r = k.r
    n = 22 if k.fine else 8
    for i in range(n):
        x, z = r.uniform(-0.8, 0.8), r.uniform(-0.8, 0.8)
        h = r.uniform(0.65, 1.25)
        k.line([(x, -0.1, z), (x + r.uniform(-0.15, 0.15), h, z + r.uniform(-0.15, 0.15))], 0.025, ('leaves', rgb(64, 108, 52)))
        if i % 5 == 0:
            k.box(x - 0.022, h - 0.18, z - 0.022, x + 0.022, h - 0.02, z + 0.022, ('wood', rgb(92, 54, 30)))


def park_lamp(k):
    """A Victorian green municipal park lamp post (3.4 m) with a glowing glass lantern."""
    n = 10 if k.fine else 5
    k.lathe([(0.16, 0), (0.16, 0.12), (0.11, 0.22), (0.09, 0.72), (0.06, 0.82), (0.048, 2.72), (0.07, 2.78), (0.045, 2.86)], n, PARK_GREEN)
    if k.fine:
        k.line([(-0.32, 2.62, 0), (0.32, 2.62, 0)], 0.025, PARK_GREEN)
    k.lathe([(0.10, 2.86), (0.18, 3.24)], 6, ('lamp', rgb(255, 236, 175)), cap=False)
    k.lathe([(0.22, 3.24), (0.11, 3.40), (0.03, 3.48), (0, 3.55)], 6, PARK_GREEN)


def no_ball_games(k):
    """The council estate's classic sign: white with red border and black letters, on a galvanised post."""
    k.box(-0.04, 0, -0.04, 0.04, 1.65, 0.04, GALV)
    panel(k, 0.74, 0.44, 1.6, WHITE, RED, 0.03)
    words(k, ['NO BALL', 'GAMES'], 1.98, 0.115, LETTER_K, 0.017, 0.62, 1.42)


def estate_sign(k, title='LARCH COURT'):
    """Council estate nameboard on twin posts."""
    for x in (-0.65, 0.65):
        k.box(x - 0.04, 0, -0.04, x + 0.04, 1.6, 0.04, GALV)
    panel(k, 1.5, 0.46, 1.15, WHITE, BLUE_SIGN, 0.04)
    words(k, [title.upper(), 'KINGSMERE BOROUGH COUNCIL'], 1.54, 0.13, LETTER_K, 0.022, 1.32, 1.55)


def keep_off(k):
    """A low cast-iron plate on a stake at the lawn's edge."""
    k.box(-0.02, 0, -0.02, 0.02, 0.46, 0.02, IRON)
    panel(k, 0.44, 0.18, 0.42, CREAM, IRON, 0.02)
    words(k, ['PLEASE KEEP', 'OFF THE GRASS'], 0.57, 0.048, LETTER_K, 0.012, 0.4, 1.35)


def chain_post(k):
    """A short white-painted timber/stone post the Minster Close lawn chains hang from."""
    k.box(-0.055, 0, -0.055, 0.055, 0.44, 0.055, WHITE)
    k.lathe([(0.068, 0.44), (0, 0.52)], 4, WHITE)


def chain_perimeter_mesh(k, half_l=11.75, half_w=6.45):
    """All white posts and sagging black iron chains around a rectangular cathedral lawn baked into one mesh."""
    corners = [(-half_l, -half_w), (half_l, -half_w), (half_l, half_w), (-half_l, half_w)]
    for side in range(4):
        p0, p1 = corners[side], corners[(side + 1) % 4]
        length = math.hypot(p1[0] - p0[0], p1[1] - p0[1])
        n_seg = max(1, int(round(length / 2.2)))
        step = length / n_seg
        dx, dz = (p1[0] - p0[0]) / length, (p1[1] - p0[1]) / length
        for i in range(n_seg):
            x0, z0 = p0[0] + dx * i * step, p0[1] + dz * i * step
            x1, z1 = p0[0] + dx * (i + 1) * step, p0[1] + dz * (i + 1) * step
            # White post
            k.box(x0 - 0.055, 0, z0 - 0.055, x0 + 0.055, 0.46, z0 + 0.055, WHITE)
            if k.fine:
                k.lathe([(0.068, 0.46), (0, 0.53)], 4, WHITE, (x0, 0, z0))
            # Sagging iron chain
            t = np.linspace(0, 1, 5 if k.fine else 3)
            pts = [(x0 + (x1 - x0) * s, 0.38 - 0.14 * 4 * s * (1 - s), z0 + (z1 - z0) * s) for s in t]
            k.line(pts, 0.016, IRON)


def goal_posts(k):
    """Park football goal posts without a net: 5.5 m by 2.2 m, worn white timber."""
    for x in (-2.75, 2.75):
        k.box(x - 0.055, 0, -0.055, x + 0.055, 2.25, 0.055, ('wood', rgb(224, 222, 214)))
    k.box(-2.8, 2.18, -0.055, 2.8, 2.28, 0.055, ('wood', rgb(224, 222, 214)))


def mole_hill(k):
    k.lathe([(0.24, 0), (0.18, 0.07), (0.07, 0.12), (0, 0.13)], 7 if k.fine else 4, SOIL)


def young_tree(k):
    """A young estate/suburb sapling held to a timber stake with a rubber tie, plus leafy young crown."""
    k.lathe([(0.042, 0), (0.028, 2.2)], 6, ('bark', rgb(112, 96, 78)), cap=False)
    k.box(0.07, 0, -0.03, 0.13, 1.55, 0.03, TIMBER)
    k.box(-0.015, 1.18, -0.035, 0.14, 1.24, 0.035, ('rubber', rgb(28, 28, 30)))
    k.lathe([(0.44, 0), (0.4, 0.04), (0, 0.05)], 8, SOIL)
    r = k.r
    for i in range(18 if k.fine else 7):
        a = r.uniform(0, math.tau)
        rad = r.uniform(0.05, 0.72)
        y = r.uniform(1.85, 3.05)
        k.spray((math.cos(a) * rad, y, math.sin(a) * rad), 0.75, 0.72, r.uniform(0, 180), 0.1, 'leaves', LEAF_SMALL)


def garden_gate(k):
    """A suburban 1930s timber front garden gate between low brick piers (1.1 m opening)."""
    for x in (-0.65, 0.65):
        k.box(x - 0.16, 0, -0.16, x + 0.16, 0.96, 0.16, ('brick_red', rgb(146, 72, 54)))
        k.box(x - 0.19, 0.96, -0.19, x + 0.19, 1.03, 0.19, ('sandstone', rgb(206, 196, 174)))
    # Gate leaf slightly ajar
    with k.at(-0.48, 0, 0, 22):
        k.box(0.0, 0.08, -0.02, 0.94, 0.14, 0.02, TIMBER)
        k.box(0.0, 0.78, -0.02, 0.94, 0.84, 0.02, TIMBER)
        for i in range(7 if k.fine else 3):
            x = 0.05 + i * (0.84 / (6 if k.fine else 2))
            k.box(x - 0.035, 0.06, -0.015, x + 0.035, 0.92, 0.015, TIMBER)


def dryer(k):
    """A rotary washing line on the council estate drying green."""
    k.lathe([(0.032, 0), (0.026, 1.95)], 6, GALV, cap=False)
    for i in range(4):
        a = i * math.pi / 2 + 0.3
        k.line([(0, 1.4, 0), (math.cos(a) * 1.32, 1.78, math.sin(a) * 1.32)], 0.022, GALV)
    if k.fine:
        for r in (0.5, 0.9, 1.26):
            pts = [(math.cos(i * math.pi / 2 + 0.3) * r, 1.4 + 0.28 * r, math.sin(i * math.pi / 2 + 0.3) * r) for i in range(5)]
            k.line(pts, 0.008, WHITE)


def washing(k):
    """A line of washing between two posts, 4 m: sheets, shirts, towels."""
    for x in (-2.0, 2.0):
        k.box(x - 0.045, 0, -0.045, x + 0.045, 1.95, 0.045, TIMBER_DARK)
    k.line([(-2.0, 1.84, 0), (0, 1.74, 0), (2.0, 1.84, 0)], 0.008, WHITE)
    cols = [rgb(236, 236, 230), rgb(86, 118, 186), rgb(196, 68, 60), rgb(238, 218, 148), rgb(236, 236, 230), rgb(110, 152, 114)]
    x = -1.82
    for i, c in enumerate(cols):
        w, h = (0.86, 0.88) if i in (0, 4) else (0.48, 0.54)
        y = 1.79 - 0.05 * (1.0 - abs(x + w / 2) / 2.0)
        k.quads([[(x, y - h, 0), (x + w, y - h, 0), (x + w, y, 0), (x, y, 0)]], ('cloth', c), two=True)
        x += w + 0.08


def garage_row(k, n=6):
    """A council garage court: n lock-ups in a row, 2.6 m each, faded up-and-over doors."""
    w = 2.6 * n
    k.box(0, 0, -5.5, w, 2.32, 0, ('brick_stock', rgb(162, 142, 112)), skip='d')
    k.box(-0.1, 2.32, -5.6, w + 0.1, 2.48, 0.16, ('felt', rgb(50, 50, 54)))
    cols = [rgb(168, 58, 48), rgb(58, 88, 138), rgb(202, 192, 162), rgb(68, 108, 78), rgb(148, 150, 152), rgb(198, 138, 58)]
    for i in range(n):
        x = 2.6 * i
        k.box(x + 0.2, 0, -0.02, x + 2.4, 2.06, 0.025, ('corrugated', cols[(i * 5 + 2) % len(cols)]))
        k.box(x + 0.15, 2.06, -0.02, x + 2.45, 2.14, 0.045, ('concrete', rgb(182, 178, 172)))
        k.letters(str(i + 1), x + 1.3, 1.72, 0.028, 0.2, LETTER_W, deep=0.005, lift=0.003)


# ---------------------------------------------------------------------------------------------------- docks
def dock_gatehouse(k):
    """The dock gate's office: flat-roofed brick box with windows and signboard."""
    w, d, h = 3.6, 2.8, 2.72
    k.box(-w / 2, 0, -d / 2, w / 2, h, d / 2, ('brick_red', rgb(134, 62, 48)))
    k.box(-w / 2 - 0.2, h, -d / 2 - 0.2, w / 2 + 0.2, h + 0.25, d / 2 + 0.2, ('concrete', rgb(172, 168, 162)))
    for z in (-d / 2 - 0.02, d / 2 + 0.02):
        k.box(-1.2, 1.0, z - 0.02, 1.2, 2.1, z + 0.02, ('glass', rgb(58, 68, 74)))
    k.box(w / 2, 0, -0.45, w / 2 + 0.05, 2.05, 0.45, ('gloss', rgb(56, 78, 110)))
    panel(k, 3.0, 0.48, h + 0.26, WHITE, BLACK, 0.05, d / 2 + 0.2)
    words(k, ['KINGSMERE DOCKS  GATE 2', 'ALL VISITORS REPORT HERE'], h + 0.70, 0.12, LETTER_K, d / 2 + 0.23, 2.45, 1.48)


def barrier_arm(k):
    """A dock gate's lifting barrier, red and white stripes, raised/down."""
    k.box(-0.22, 0, -0.22, 0.22, 1.02, 0.22, ('gloss', rgb(224, 200, 38)))
    for i in range(9):
        k.box(0.22 + i * 0.55, 0.9, -0.04, 0.22 + (i + 1) * 0.55, 1.0, 0.04, RED if i % 2 else WHITE)


def weighbridge(k):
    """A road weighbridge: flush steel deck plate (14 m x 3 m) and brick/panel weigh cabin beside."""
    k.box(-7.0, 0.0, -1.5, 7.0, 0.04, 1.5, ('plating', rgb(86, 88, 86)), 'd')
    k.box(-7.15, 0.0, -1.65, 7.15, 0.025, 1.65, ('concrete', rgb(154, 150, 144)), 'd')
    with k.at(0, 0, 3.4):
        k.box(-1.6, 0, -1.2, 1.6, 2.52, 1.2, ('panel', rgb(198, 194, 180)))
        k.box(-1.7, 2.52, -1.3, 1.7, 2.68, 1.3, ('felt', rgb(50, 50, 54)))
        k.box(-1.05, 1.0, -1.23, 1.05, 2.0, -1.19, ('glass', rgb(58, 68, 74)))
        k.box(1.6, 0, -0.4, 1.65, 2.02, 0.4, ('gloss', rgb(56, 78, 110)))
        panel(k, 2.4, 0.38, 2.68, WHITE, BLACK, 0.05, -1.28)
        with k.at(0, 0, 0, 180):
            words(k, ['WEIGHBRIDGE'], 2.98, 0.18, LETTER_K, 1.31, 2.2)


def lamp_tower(k):
    """A dock floodlight tower: 20 m galvanised lattice mast with a bank of sodium floodlights."""
    k.mast(1.6, 0.52, 20.0, 9 if k.fine else 4, 0.08, GALV)
    k.box(-1.35, 20.0, -0.62, 1.35, 20.16, 0.62, GALV)
    for x in (-1.0, -0.35, 0.35, 1.0):
        k.box(x - 0.25, 20.16, -0.35, x + 0.25, 20.62, 0.1, ('steel', rgb(58, 60, 64)))
        k.box(x - 0.22, 20.2, 0.1, x + 0.22, 20.56, 0.13, ('lamp', rgb(255, 232, 178)))


def timber_stack(k):
    """Sawn timber stacked in strapped packs on dark bearers, 6 m long."""
    r = k.r
    for j in range(2):
        for i in range(3):
            y = 0.12 + i * 0.62
            x0 = -3.0 + r.uniform(-0.1, 0.1)
            k.box(x0, y, j * 1.25 - 1.15, x0 + 6.0, y + 0.55, j * 1.25 - 0.05, ('planks', rgb(198, 170, 128)))
            k.box(x0 - 0.02, y - 0.12, j * 1.25 - 1.2, x0 + 0.14, y, j * 1.25, TIMBER_DARK)
            k.box(x0 + 5.86, y - 0.12, j * 1.25 - 1.2, x0 + 6.02, y, j * 1.25, TIMBER_DARK)
            for s in (-2.0, 0.0, 2.0):
                k.box(x0 + 3 + s - 0.02, y - 0.005, j * 1.25 - 1.16, x0 + 3 + s + 0.02, y + 0.56, j * 1.25 - 0.04,
                      ('steel', rgb(38, 38, 40)))


def pallet_stack(k):
    """Empty wooden shipping pallets stacked eight high."""
    for i in range(8):
        y = i * 0.145
        k.box(-0.6, y, -0.5, 0.6, y + 0.025, 0.5, ('planks', rgb(172, 142, 102)))
        for z in (-0.44, 0.0, 0.44):
            k.box(-0.6, y + 0.025, z - 0.05, 0.6, y + 0.12, z + 0.05, ('planks', rgb(150, 120, 84)))
        k.box(-0.6, y + 0.12, -0.5, 0.6, y + 0.145, 0.5, ('planks', rgb(178, 148, 106)))


def rope_coil(k):
    """A heavy mooring hawser's spare end flaked neatly in a coil beside a bollard."""
    for i in range(5):
        r = 0.24 + 0.075 * i
        pts = [(r * math.cos(a), 0.032 + 0.012 * math.sin(a * 3), r * math.sin(a))
               for a in np.linspace(0, 2 * math.pi, 17 if k.fine else 7)]
        k.tube(pts, 0.028, ('cloth', rgb(176, 152, 98)), 5 if k.fine else 4, cap=False)


def dock_fence(k):
    """One 3 m panel of green steel palisade security fence round the dock estate."""
    m = ('steel', rgb(40, 72, 50))
    for x in (0.0, 3.0):
        k.box(x - 0.05, 0, -0.05, x + 0.05, 2.52, 0.05, m)
    for y in (0.4, 2.0):
        k.box(0, y, -0.04, 3.0, y + 0.06, 0.0, m)
    n = 14 if k.fine else 5
    for i in range(n):
        x = (i + 0.5) * 3.0 / n
        k.box(x - 0.035, 0, 0.0, x + 0.035, 2.42, 0.025, m)
        if k.fine:
            # Double-sided spiked pale tip
            k.box(x - 0.022, 2.42, 0.0, x + 0.022, 2.56, 0.022, m)


def dock_sign(k, text=('KINGSMERE DOCKS', 'PRIVATE ROAD', 'HARD HATS MUST BE WORN')):
    for x in (-0.8, 0.8):
        k.box(x - 0.04, 0, -0.04, x + 0.04, 2.42, 0.04, GALV)
    panel(k, 1.9, 1.02, 1.4, WHITE, BLUE_SIGN, 0.045)
    k.box(-0.95, 2.06, 0.024, 0.95, 2.42, 0.030, BLUE_SIGN)
    words(k, [text[0]], 2.33, 0.135, LETTER_W, 0.030, 1.52)
    words(k, list(text[1:]), 1.94, 0.095, LETTER_K, 0.025, 1.52, 1.62)


def quay_coping_bar(k, l=4.0):
    """Heavy timber/concrete container-berth wheel-guard kerb (replaces flimsy seaside railings on Long Dock)."""
    k.box(0, 0, -0.22, l, 0.28, 0.22, ('concrete', rgb(156, 152, 146)), 'd')
    for i in range(int(l)):
        k.box(i, 0.28, -0.22, i + 0.5, 0.30, 0.22, YELLOW if i % 2 == 0 else BLACK, 'd')


# ---------------------------------------------------------------------------------------------------- road
def crash_barrier(k, l=4.0):
    """One length of open-box Armco steel barrier on Z-posts, 0.65 m high, along x."""
    for x in np.arange(0, l + 0.01, 2.0 if k.fine else 4.0):
        k.box(x - 0.04, 0, -0.06, x + 0.04, 0.66, 0.06, GALV)
    for y in (0.44, 0.56):
        k.box(0, y - 0.075, -0.11, l, y + 0.075, -0.055, GALV)
    k.box(0, 0.36, -0.13, l, 0.64, -0.105, GALV)


def central_barrier(k, l=4.0):
    """Double-sided Ringway central reservation: raised granite kerb strip + twin Armco beams."""
    k.box(0, 0, -0.42, l, 0.14, 0.42, ('kerb', rgb(146, 142, 136)), 'd')
    for x in np.arange(0.5, l, 2.0 if k.fine else 4.0):
        k.box(x - 0.045, 0.14, -0.07, x + 0.045, 0.72, 0.07, GALV)
    for s in (-1, 1):
        k.box(0, 0.42, s * 0.14 - 0.03, l, 0.68, s * 0.14 + 0.03, GALV)
        k.box(0, 0.50, s * 0.17 - 0.015, l, 0.60, s * 0.17 + 0.015, ('steel', rgb(138, 142, 144)))


def chevron(k, n=4):
    """A UK roundabout chevron board: white chevrons on black, on twin posts, 2.4 m wide."""
    for x in (-0.9, 0.9):
        k.box(x - 0.04, 0, -0.04, x + 0.04, 1.02, 0.04, GALV)
    panel(k, 2.4, 0.62, 1.0, BLACK, None, 0.045)
    for i in range(n):
        x = -0.9 + 0.6 * i
        k.quads([
            [(x - 0.18, 1.06, 0.026), (x - 0.05, 1.06, 0.026), (x + 0.13, 1.31, 0.026), (x, 1.31, 0.026)],
            [(x, 1.31, 0.026), (x + 0.13, 1.31, 0.026), (x - 0.05, 1.56, 0.026), (x - 0.18, 1.56, 0.026)],
        ], WHITE)


def keep_left(k):
    """An illuminated UK keep-left bollard: white shell, vertical blue disc with white arrow pointing down-left."""
    k.box(-0.22, 0, -0.22, 0.22, 0.92, 0.22, WHITE)
    k.lathe([(0.24, 0.92), (0, 0.98)], 4, WHITE, a0=math.pi / 4)
    # Vertical illuminated blue circle facing +z
    k.disc_z(0.0, 0.58, 0.17, 0.224, ('lamp', rgb(32, 86, 206)), 14)
    # White diagonal arrow pointing down-left (-x, -y)
    k.line([(0.08, 0.66, 0.232), (-0.07, 0.51, 0.232)], 0.04, WHITE, d=0.01)
    k.line([(-0.08, 0.50, 0.232), (-0.08, 0.61, 0.232)], 0.035, WHITE, d=0.01)
    k.line([(-0.08, 0.50, 0.232), (0.03, 0.50, 0.232)], 0.035, WHITE, d=0.01)


def verge_post(k):
    """A white highway verge marker post with black band and red/white reflectors."""
    k.box(-0.05, 0, -0.05, 0.05, 1.0, 0.05, WHITE)
    k.box(-0.054, 0.78, -0.054, 0.054, 0.92, 0.054, BLACK)
    k.box(-0.032, 0.81, 0.054, 0.032, 0.89, 0.062, ('lamp', rgb(228, 42, 30)))
    k.box(-0.032, 0.81, -0.062, 0.032, 0.89, -0.054, ('lamp', rgb(248, 248, 238)))


def direction_sign(k, kind='green', lines=(('A37', 'Brackenford 14'), ('', 'Easterby 9'), ('', 'Town Centre'))):
    """A UK advance direction sign on twin grey posts: yellow route on green, or white on blue."""
    back = GREEN_SIGN if kind == 'green' else BLUE_SIGN
    w, h = 3.2, 0.54 * len(lines) + 0.42
    for x in (-1.1, 1.1):
        k.box(x - 0.055, 0, -0.170, x + 0.055, 1.35 + h - .08, -0.060, GALV)
    panel(k, w, h, 1.35, back, WHITE, 0.055)
    y = 1.35 + h - 0.26
    for road, place in lines:
        if road:
            k.letters(road, -1.0, y - 0.36, 0.030, 0.28, LETTER_Y if kind == 'green' else LETTER_W, deep=0.005, lift=0.003)
        k.letters(place.upper(), 0.42 if road else 0.0, y - 0.36, 0.030, 0.26, LETTER_W,
                  deep=0.005, lift=0.003, wide=1.85 if road else 2.8)
        y -= 0.54


def speed_sign(k, limit=30):
    """A UK speed limit roundel (vertical disc facing +z) on a grey post; limit=0 gives National Speed Limit."""
    k.lathe([(0.042, 0), (0.042, 2.35)], 6, GALV, cap=False)
    z = 0.05
    if limit == 0:
        # National Speed Limit: white disc with broad black diagonal stripe
        k.disc_z(0.0, 2.02, 0.38, z, WHITE, 18)
        k.disc_z(0.0, 2.02, 0.38, z - 0.02, ('steel', rgb(156, 158, 160)), 18, back=True)
        k.line([(-0.24, 1.78, z + 0.008), (0.24, 2.26, z + 0.008)], 0.14, BLACK, d=0.01)
    else:
        k.disc_z(0.0, 2.02, 0.38, z, RED, 18)
        k.disc_z(0.0, 2.02, 0.29, z + 0.006, WHITE, 18)
        k.disc_z(0.0, 2.02, 0.38, z - 0.02, ('steel', rgb(156, 158, 160)), 18, back=True)
        k.letters(str(limit), 0.0, 1.88, z + 0.010, 0.28, LETTER_K, deep=0.005, lift=0.003, w=0.052)


def welcome(k):
    """The town boundary welcome board: WELCOME TO KINGSMERE with arms and twin towns, white on blue."""
    for x in (-1.35, 1.35):
        k.box(x - 0.06, 0, -0.180, x + 0.06, 2.70, -0.060, GALV)
    panel(k, 3.3, 1.65, 1.1, BLUE_SIGN, WHITE, 0.055)
    words(k, ['WELCOME TO'], 2.60, 0.16, LETTER_W, 0.032, 2.6)
    words(k, ['KINGSMERE'], 2.34, 0.38, LETTER_W, 0.032, 2.95)
    words(k, ['HISTORIC MARKET TOWN AND PORT'], 1.74, 0.105, LETTER_Y, 0.032, 2.75)
    words(k, ['TWINNED WITH ST AUBIN-SUR-LOIRE', 'AND BAD HELMSTEDE'], 1.50, 0.10, LETTER_W, 0.032, 2.9, 1.52)
    # Crest board above
    k.box(-1.55, 2.77, -0.03, 1.55, 3.32, 0.03, WHITE)
    k.disc_z(-1.15, 3.04, 0.21, 0.034, ('gloss', rgb(172, 36, 36)), 12)
    k.disc_z(-1.15, 3.04, 0.11, 0.038, YELLOW, 8)
    words(k, ['PLEASE DRIVE CAREFULLY'], 3.12, 0.14, LETTER_K, 0.034, 2.1)


def price_board(k):
    """A 1997 filling station's price totem: MERE FUELS, four grades in pence a litre."""
    k.box(-0.12, 0, -0.12, 0.12, 4.6, 0.12, ('steel', rgb(192, 194, 192)))
    panel(k, 1.68, 2.15, 2.85, WHITE, ('gloss', rgb(26, 98, 56)), 0.22)
    k.box(-0.84, 4.58, -0.12, 0.84, 5.04, 0.12, ('gloss', rgb(26, 98, 56)))
    words(k, ['MERE FUELS'], 4.94, 0.26, LETTER_W, 0.124, 1.52)
    rows = [('UNLEADED', '62.9'), ('SUPER UL', '67.9'), ('4 STAR', '67.4'), ('DERV', '64.9')]
    y = 4.52
    for name, p in rows:
        k.letters(name, -0.36, y - 0.26, 0.112, 0.15, LETTER_K, deep=0.005, lift=0.003, wide=0.76)
        k.box(0.10, y - 0.34, 0.11, 0.76, y - 0.04, 0.116, BLACK)
        k.letters(p, 0.43, y - 0.30, 0.118, 0.20, ('lamp', rgb(252, 128, 42)), deep=0.005, lift=0.003, wide=0.58)
        y -= 0.40


def field_gate(k):
    """A five-bar galvanised field gate between heavy timber posts, 3.6 m."""
    for x in (0.0, 3.7):
        k.box(x - 0.1, 0, -0.1, x + 0.1, 1.36, 0.1, TIMBER_DARK)
    for i in range(5):
        y = 0.24 + i * 0.24
        k.box(0.12, y, -0.022, 3.6, y + 0.05, 0.022, GALV)
    k.line([(0.12, 0.24, 0), (3.6, 1.24, 0)], 0.042, GALV)
    k.box(0.12, 0.24, -0.026, 0.2, 1.32, 0.026, GALV)
    k.box(3.52, 0.24, -0.026, 3.6, 1.32, 0.026, GALV)


def layby_sign(k):
    """The blue-and-white P LAY-BY sign."""
    k.lathe([(0.04, 0), (0.04, 2.42)], 6, GALV, cap=False)
    panel(k, 0.62, 0.62, 1.8, BLUE_SIGN, WHITE, 0.035)
    k.letters('P', 0.0, 1.90, 0.020, 0.40, LETTER_W, deep=0.005, lift=0.003, w=0.075)
    panel(k, 0.62, 0.24, 1.54, WHITE, None, 0.035)
    words(k, ['LAY-BY'], 1.72, 0.105, LETTER_K, 0.020, 0.52)


def footbridge(k, span=26.0, high=5.4):
    """A 1960s concrete pedestrian footbridge over Ringway dual carriageway, with parallel verge stairs."""
    w = 2.4
    half = span / 2.0
    k.box(-half - 1.2, high, -w / 2, half + 1.2, high + 0.52, w / 2, ('concrete', rgb(178, 174, 166)))
    for x in (-half, 0.0, half):
        k.box(x - 0.35, 0, -0.58, x + 0.35, high, 0.58, ('concrete', rgb(168, 164, 156)))
    # Mesh parapets along main span
    for s in (-1, 1):
        z0 = s * (w / 2 - 0.06)
        x0 = -half - 1.2 if s == -1 else -half + 1.2
        x1 = half + 1.2 if s == -1 else half - 1.2
        k.quads([[(x0, high + 0.52, z0), (x1, high + 0.52, z0),
                  (x1, high + 1.62, z0), (x0, high + 1.62, z0)]], ('net', rgb(48, 72, 60)), two=True)
        k.box(x0, high + 1.56, z0 - 0.05, x1, high + 1.64, z0 + 0.05, ('steel', rgb(54, 86, 68)))
        for x in np.linspace(x0, x1, 11 if k.fine else 5):
            k.box(x - 0.03, high + 0.52, z0 - 0.03, x + 0.03, high + 1.6, z0 + 0.03, ('steel', rgb(54, 86, 68)))
    # End caps on landing outer edges
    for s in (-1, 1):
        xe = s * (half + 1.15)
        k.box(xe - 0.05, high + 0.52, -w / 2, xe + 0.05, high + 1.64, w / 2, ('steel', rgb(54, 86, 68)))
    # Parallel return stairs running along +z (parallel to carriageway along both grass verges!)
    n = int(high / 0.18)
    step_d = 0.30
    for s in (-1, 1):
        xc = s * half
        for i in range(n):
            za = w / 2 + step_d * (n - 1 - i)
            zb = w / 2 + step_d * (n - i)
            k.box(xc - 1.05, 0.18 * i, za, xc + 1.05, 0.18 * (i + 1), zb, ('concrete', rgb(176, 172, 164)))
        # Support pier halfway down stair flight
        zm = w / 2 + step_d * (n * 0.5)
        k.box(xc - 0.25, 0, zm - 0.25, xc + 0.25, high * 0.5, zm + 0.25, ('concrete', rgb(168, 164, 156)))
        # Handrails on both sides of stair flight
        for side in (-1, 1):
            xs = xc + side * 1.02
            z_top, z_bot = w / 2, w / 2 + step_d * n
            k.line([(xs, high + 1.05, z_top), (xs, 1.05, z_bot)], 0.05, ('steel', rgb(54, 86, 68)))
            for j in (0, n // 2, n):
                zj = w / 2 + step_d * j
                yj = high * (1.0 - j / n)
                k.line([(xs, yj, zj), (xs, yj + 1.05, zj)], 0.04, ('steel', rgb(54, 86, 68)))


# ---------------------------------------------------------------------------------------------------- church and sea
def gravestone(k, kind=0):
    """A weathered churchyard headstone (0=round top, 1=shouldered, 2=cross)."""
    stone = ('sandstone', rgb(154 + kind * 8, 148, 132)) if kind != 2 else ('limestone', rgb(176, 174, 166))
    if kind == 2:
        k.box(-0.08, 0, -0.06, 0.08, 1.08, 0.06, stone)
        k.box(-0.32, 0.72, -0.06, 0.32, 0.86, 0.06, stone)
        k.box(-0.26, 0, -0.2, 0.26, 0.14, 0.2, stone)
        return
    w = 0.32 if kind == 0 else 0.38
    k.box(-w, -0.15, -0.06, w, 0.82, 0.06, stone)
    if kind == 0:
        # Vertical semicircular arch front, back, and rim
        k.disc_z(0.0, 0.82, w, 0.06, stone, 10 if k.fine else 5, back=False, arc=0.5, a0=0.0)
        k.disc_z(0.0, 0.82, w, -0.06, stone, 10 if k.fine else 5, back=True, arc=0.5, a0=0.0)
        top = [(w * math.cos(a), 0.82 + w * math.sin(a)) for a in np.linspace(0, math.pi, 11 if k.fine else 6)]
        for (x0, y0), (x1, y1) in zip(top[:-1], top[1:]):
            k.quads([[(x0, y0, 0.06), (x0, y0, -0.06), (x1, y1, -0.06), (x1, y1, 0.06)]], stone)
    else:
        k.box(-w * 0.68, 0.82, -0.06, w * 0.68, 1.0, 0.06, stone)
    # Faint weathered inscription lines
    k.box(-w * 0.6, 0.50, 0.061, w * 0.6, 0.52, 0.064, ('soot', rgb(72, 68, 62)))
    k.box(-w * 0.45, 0.41, 0.061, w * 0.45, 0.43, 0.064, ('soot', rgb(72, 68, 62)))
    k.box(-w * 0.35, 0.33, 0.061, w * 0.35, 0.345, 0.064, ('soot', rgb(72, 68, 62)))


def table_tomb(k):
    """A Georgian stone table tomb: panelled chest and projecting ledger slab, 2 m x 0.9 m."""
    s = ('sandstone', rgb(162, 152, 132))
    k.box(-1.02, 0, -0.46, 1.02, 0.12, 0.46, s)
    k.box(-0.92, 0.12, -0.38, 0.92, 0.86, 0.38, s)
    k.box(-1.08, 0.86, -0.52, 1.08, 0.99, 0.52, s)
    if k.fine:
        for x in (-0.58, 0.0, 0.58):
            for z in (-0.383, 0.383):
                k.box(x - 0.2, 0.25, z - 0.004, x + 0.2, 0.72, z + 0.004, ('sandstone', rgb(144, 134, 116)))


def close_wall(k, l=6.0):
    """A length of the canons' limestone garden wall, 2.2 m high, with chamfered coping along x."""
    k.box(0, 0, -0.25, l, 2.1, 0.25, ('limestone', rgb(178, 168, 148)), skip='d')
    k.box(0, 2.1, -0.30, l, 2.24, 0.30, ('sandstone', rgb(194, 184, 164)))


def close_gate(k):
    """An arched doorway in the canons' garden wall with heavy boarded oak door and iron strap hinges."""
    k.box(-1.12, 0, -0.3, -0.62, 2.6, 0.3, ('limestone', rgb(178, 168, 148)))
    k.box(0.62, 0, -0.3, 1.12, 2.6, 0.3, ('limestone', rgb(178, 168, 148)))
    k.box(-1.12, 2.3, -0.32, 1.12, 2.72, 0.32, ('sandstone', rgb(194, 184, 164)))
    k.box(-0.62, 0, -0.05, 0.62, 2.3, 0.05, ('oak', rgb(88, 60, 38)))
    for y in (0.48, 1.72):
        k.box(-0.60, y, 0.05, 0.60, y + 0.065, 0.075, IRON)
    k.box(0.42, 1.02, 0.05, 0.52, 1.12, 0.09, IRON)


def shelter_sea(k):
    """A Victorian seafront shelter: glazed centre screen, timber benches both sides, cream & navy canopy."""
    w, d = 6.0, 3.0
    navy = ('gloss', rgb(34, 64, 116))
    k.box(-w / 2, 0, -d / 2, w / 2, 0.16, d / 2, ('concrete', rgb(192, 188, 178)))
    k.box(-w / 2 + 0.1, 0.16, -0.04, w / 2 - 0.1, 2.35, 0.04, ('glass', rgb(120, 142, 156)))
    for x in (-w / 2 + 0.1, 0.0, w / 2 - 0.1):
        k.box(x - 0.06, 0.16, -0.06, x + 0.06, 2.6, 0.06, navy)
        for z in (-d / 2 + 0.2, d / 2 - 0.2):
            k.box(x - 0.05, 0.16, z - 0.05, x + 0.05, 2.52, z + 0.05, navy)
    for s in (-1, 1):
        k.box(-w / 2 + 0.28, 0.55, s * 0.10, w / 2 - 0.28, 0.61, s * 0.56, ('planks', rgb(164, 122, 82)))
        k.box(-w / 2 + 0.28, 0.61, s * 0.08, w / 2 - 0.28, 1.02, s * 0.13, ('planks', rgb(164, 122, 82)))
    k.gable(-w / 2 - 0.3, w / 2 + 0.3, -d / 2 - 0.3, d / 2 + 0.3, 2.6, 0.72,
            ('felt', rgb(62, 86, 126)), over=0.1, wall=CREAM)
    k.box(-w / 2 - 0.32, 2.46, -d / 2 - 0.32, w / 2 + 0.32, 2.61, d / 2 + 0.32, CREAM)


def putting_flag(k):
    """A putting green hole cup and red triangular flag."""
    k.line([(0, 0, 0), (0, 1.25, 0)], 0.018, WHITE)
    k.quads([[(0, 0.96, 0), (0.34, 1.05, 0), (0.34, 1.24, 0), (0, 1.24, 0)]], RED, two=True)
    k.lathe([(0.065, 0), (0.065, 0.015), (0, 0.016)], 8, ('rubber', rgb(22, 22, 22)))


def putting_hut(k):
    """The putting green's ticket kiosk: white weatherboard booth with green roof and putter rack."""
    k.box(-1.2, 0, -1.0, 1.2, 2.32, 1.0, ('planks', rgb(236, 234, 224)))
    k.box(-1.35, 2.32, -1.15, 1.35, 2.48, 1.2, ('gloss', rgb(38, 108, 68)))
    k.box(-0.82, 1.0, 1.0, 0.82, 1.82, 1.03, ('glass', rgb(56, 68, 76)))
    k.box(-0.88, 0.95, 1.0, 0.88, 1.01, 1.24, ('gloss', rgb(38, 108, 68)))
    panel(k, 2.25, 0.32, 2.48, WHITE, ('gloss', rgb(38, 108, 68)), 0.045, 1.15)
    words(k, ['PUTTING  18 HOLES'], 2.75, 0.14, LETTER_K, 1.18, 2.05)


def flower_clock_hands(k):
    """The seafront floral clock's hub, 12 Roman marker pads and white hands over the planted dial."""
    # Central stone/white hub and two clock hands
    k.lathe([(0.28, 0), (0.28, 0.24), (0, 0.27)], 12, WHITE)
    k.box(-0.08, 0.22, -0.25, 0.08, 0.29, 2.75, WHITE)
    with k.at(0, 0, 0, 118):
        k.box(-0.10, 0.27, -0.25, 0.10, 0.34, 1.9, WHITE)
    # 12 floral hour markers + planted dial ring
    r = k.r
    for i in range(12):
        a = i * math.tau / 12.0
        mx, mz = math.sin(a) * 2.95, math.cos(a) * 2.95
        k.box(mx - 0.16, 0.06, mz - 0.16, mx + 0.16, 0.18, mz + 0.16, WHITE if i % 3 == 0 else YELLOW)
    for i in range(48 if k.fine else 18):
        a = i * math.tau / (48 if k.fine else 18)
        rad = 1.1 + (i % 3) * 0.72
        k.spray((math.cos(a) * rad, 0.06, math.sin(a) * rad), 0.55, 0.36, r.uniform(0, 180), 0.06, 'flowers')


def sea_steps(k, n=31):
    """Concrete staircase from the promenade sea wall (y=0) down into Kingsmere Beach sand (y=-5.58 m) with mid-landing & handrails (+z seaward)."""
    half = n // 2
    z_off = 0.0
    step_y = []
    for i in range(n):
        if i == half:
            k.box(-1.55, -half * 0.18 - 0.55, z_off, 1.55, -half * 0.18, z_off + 1.2, ('concrete', rgb(186, 182, 172)))
            step_y.append((z_off, z_off + 1.2, -half * 0.18))
            z_off += 1.2
        k.box(-1.55, -(i + 1) * 0.18 - 0.50, z_off, 1.55, -i * 0.18, z_off + 0.32, ('concrete', rgb(186, 182, 172)))
        step_y.append((z_off, z_off + 0.32, -i * 0.18))
        z_off += 0.32
    # Solid sunlit stepped cheek walls on both sides (proper 6-face boxes so lighting is bright & crisp)
    y_bot = -n * 0.18
    for s in (-1, 1):
        xs = s * 1.55
        for z0, z1, yt in step_y:
            k.box(xs - 0.10, yt - 0.95, z0, xs + 0.10, yt + 0.14, z1, ('concrete', rgb(176, 172, 164)))
        z_m1 = half * 0.32
        z_m2 = z_m1 + 1.2
        y_m = -half * 0.18
        pts = [(s * 1.46, 0.96, 0.0), (s * 1.46, y_m + 0.96, z_m1),
               (s * 1.46, y_m + 0.96, z_m2), (s * 1.46, y_bot + 0.96, z_off)]
        k.line(pts, 0.038, GALV)
        for pz, py in ((0.0, 0.0), (z_m1 * 0.5, y_m * 0.5), (z_m1, y_m), (z_m2, y_m),
                       ((z_m2 + z_off) * 0.5, (y_m + y_bot) * 0.5), (z_off, y_bot)):
            k.line([(s * 1.46, py, pz), (s * 1.46, py + 0.96, pz)], 0.03, GALV)


def sea_telescope(k):
    """A coin-operated seaside brass/chrome promenade viewing telescope."""
    k.lathe([(0.16, 0), (0.14, 0.06), (0.055, 0.1), (0.045, 1.38)], 10 if k.fine else 5, ('chrome', rgb(184, 186, 184)))
    k.box(-0.07, 0.95, -0.07, 0.07, 1.25, 0.07, ('gloss', rgb(34, 64, 116)))
    with k.at(0, 1.44, 0, tilt=90):
        k.lathe([(0.05, -0.26), (0.06, 0.05), (0.085, 0.32), (0, 0.33)], 10 if k.fine else 5, ('chrome', rgb(206, 206, 202)))
