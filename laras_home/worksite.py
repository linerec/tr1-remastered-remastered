"""A building site at the east tower of the Great Wall (wallport.py): the theme park is not open yet.

The Great Wall's start (TR2's opening ravine, gully and hills) stays open to Lara. The way on was the east tower's
door, high in its east face above the gully (TR2 room 70 -> 31): she climbs a ledge, steps up into the doorway and
drops through the tower's floor into its pool. That doorway is now boarded up: a plywood hoarding over the
opening with two striped boards and a danger sign, the park's sign on the step below it, scaffolding up the tower's
face under the eaves with orange netting. A foreman stands on the ledge below the doorway, in front of the park's
sign (the quest's NPC: home.quest, `foreman`).

Everything past the doorway is gone from the level (wallport.SET): from the hills the tower was the only window
onto the wall, so with the doorway shut none of it can be seen.

One new HD picture (ATLAS, 512 px, drawn here) holds every surface: plywood, the two signs, red / white and
yellow / black stripes, galvanised tube, scaffold boards, orange netting. UVs are atlas bytes (0..255 = 512 px).
Classic: the hoarding only, on GYM's crate wood (the hall's crates are gone, their object texture is free).

Coordinates: world units (one sector = 1024), y down. The doorway (the sealed portal) is the plane x = DOOR_X,
z -1024..1024, y -24832 (lintel) .. -23552 (the landing in front of it, floor -92 clicks).
"""
import os

import numpy as np

S = 1024
FOREMAN = 33                    # TR1 slot NATLA: TR2's WORKER3B, the stick-wielding rig hand (extras.IMPORTS_TR2)
NPC_SPOT = (169.55, 0.5, -86)   # x, z sectors, floor clicks: the ledge below the doorway, where Lara climbs up
NPC_ANGLE = -135                # facing the gully she comes up (toward -x, -z)
WALL_ROOM = 70                  # the TR2 room the site stands in (the hills above the gully)
CLASSIC_OT = 213                # GYM's crate face (build_home.HALL_CRATE_OT): wood

# the tower around the doorway (world sectors / clicks, measured from WALL.TR2 after the turn)
FACE_X = 170 * S                # the tower's east face; the doorway is a recess one sector deep behind it
EAVES = -99                     # the first roof's underside over the ledge (room 70's ceiling at x 169)
FLOOR_N, FLOOR_S = -86, -80     # the lowest ground under the scaffold's north / south standards (sloped sectors)

# atlas regions: (u0, v0, u1, v1) in atlas bytes
A_PLY = (1, 1, 126, 126)
A_DANGER = (129, 1, 254, 62)
A_PARK = (129, 65, 254, 126)
A_RED = (1, 129, 126, 158)
A_YEL = (1, 161, 126, 190)
A_METAL = (129, 129, 158, 254)
A_PLANK = (161, 129, 190, 254)
A_NET = (193, 129, 254, 254)
A_CONE = (1, 193, 126, 254)     # spare: plain orange

LIGHT_L = 17.0                  # the vertex light bytes of TR2's own faces round the doorway (opaque records)
LIGHT_C = np.array([62.0, 67.0, 60.0])


# ---------------------------------------------------------------- the picture
def _font(names, size):
    from PIL import ImageFont
    for n in names:
        p = os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts', n)
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def _noise(rng, h, w, sx, sy):
    """smooth value noise 0..1, features sx by sy pixels"""
    gh, gw = h // sy + 2, w // sx + 2
    g = rng.random((gh, gw))
    yy = np.arange(h)[:, None] / sy
    xx = np.arange(w)[None, :] / sx
    y0, x0 = np.floor(yy).astype(int), np.floor(xx).astype(int)
    fy, fx = yy - y0, xx - x0
    fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
    a, b = g[y0, x0], g[y0, x0 + 1]
    c, d = g[y0 + 1, x0], g[y0 + 1, x0 + 1]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def make_atlas(out_dir):
    """draw the site's picture at 1024 px, keep it at 512: returns the PNG's path"""
    from PIL import Image, ImageDraw
    N = 1024
    rng = np.random.default_rng(1212)
    img = np.zeros((N, N, 3), np.float32)

    def px(r):                                    # atlas bytes -> pixel box at 1024
        u0, v0, u1, v1 = r
        return u0 * 4, v0 * 4, (u1 + 1) * 4, (v1 + 1) * 4

    # plywood: two sheets side by side, grain, a seam, nails along the edges and the seam
    x0, y0, x1, y1 = px(A_PLY)
    h, w = y1 - y0, x1 - x0
    grain = 0.55 * _noise(rng, h, w, 180, 7) + 0.3 * _noise(rng, h, w, 60, 3) + 0.15 * _noise(rng, h, w, 9, 2)
    knots = _noise(rng, h, w, 22, 12)
    base = np.array([196, 160, 112], np.float32)
    ply = base[None, None, :] * (0.78 + 0.34 * grain[..., None]) * (1 - 0.12 * (knots[..., None] > 0.86))
    weather = _noise(rng, h, w, 120, 120)[..., None]
    ply = ply * (0.92 + 0.1 * weather) - np.array([8, 11, 16]) * np.clip((weather - 0.55) / 0.35, 0, 1)
    ply[:, w // 2 - 3:w // 2 + 3] *= 0.45                     # the seam between the sheets
    ply[:, :4] *= 0.5; ply[:, -4:] *= 0.5; ply[:4] *= 0.6; ply[-4:] *= 0.5
    for xx in (14, w // 2 - 14, w // 2 + 14, w - 14):          # nail heads
        for yy in range(24, h - 10, 64):
            ply[yy - 3:yy + 3, xx - 3:xx + 3] = (70, 66, 60)
    img[y0:y1, x0:x1] = ply

    # stripes: red / white and yellow / black, diagonal, a little worn
    for reg, ca, cb in ((A_RED, (196, 32, 28), (236, 232, 222)), (A_YEL, (232, 186, 24), (28, 26, 24))):
        x0, y0, x1, y1 = px(reg)
        h, w = y1 - y0, x1 - x0
        yy, xx = np.mgrid[0:h, 0:w]
        band = ((xx + yy) // 64) % 2 == 0
        st = np.where(band[..., None], np.array(ca, np.float32), np.array(cb, np.float32))
        st *= (0.88 + 0.16 * _noise(rng, h, w, 30, 10))[..., None]
        st[:5] *= 0.55; st[-5:] *= 0.55
        img[y0:y1, x0:x1] = st

    # galvanised tube, scaffold boards, netting, plain orange
    x0, y0, x1, y1 = px(A_METAL)
    h, w = y1 - y0, x1 - x0
    m = 150 + 40 * _noise(rng, h, w, 6, 90) + 20 * _noise(rng, h, w, 30, 30)
    img[y0:y1, x0:x1] = np.stack([m, m * 1.02, m * 1.05], -1)
    x0, y0, x1, y1 = px(A_PLANK)
    h, w = y1 - y0, x1 - x0
    g = 0.6 * _noise(rng, h, w, 5, 140) + 0.4 * _noise(rng, h, w, 20, 40)
    pl = np.array([150, 118, 78], np.float32)[None, None, :] * (0.7 + 0.45 * g[..., None])
    pl[:, :4] *= 0.5; pl[:, -4:] *= 0.5
    for yy in range(0, h, 170):
        pl[yy:yy + 6] *= 0.45
    img[y0:y1, x0:x1] = pl
    x0, y0, x1, y1 = px(A_NET)
    h, w = y1 - y0, x1 - x0
    yy, xx = np.mgrid[0:h, 0:w]
    hole = (((xx + yy) % 36) > 9) & (((xx - yy) % 36) > 9)          # diamond mesh: holes show the wall behind dark
    net = np.where(hole[..., None], np.array([60, 52, 44], np.float32), np.array([236, 108, 24], np.float32))
    net *= (0.85 + 0.2 * _noise(rng, h, w, 50, 50))[..., None]
    img[y0:y1, x0:x1] = net
    x0, y0, x1, y1 = px(A_CONE)
    img[y0:y1, x0:x1] = np.array([228, 96, 22], np.float32)

    im = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    bold = ['impact.ttf', 'arialbd.ttf']
    sans = ['arialbd.ttf', 'segoeuib.ttf']
    serif = ['georgiab.ttf', 'timesbd.ttf']

    def centred(box, y, text, font, fill):
        l, t, r, b = d.textbbox((0, 0), text, font=font)
        d.text((box[0] + (box[2] - box[0] - (r - l)) / 2 - l, y), text, font=font, fill=fill)

    # the danger sign: red band, white board, black lettering, a hard hat
    x0, y0, x1, y1 = px(A_DANGER)
    d.rectangle((x0, y0, x1 - 1, y1 - 1), fill=(240, 238, 230))
    d.rectangle((x0 + 6, y0 + 6, x1 - 7, y1 - 7), outline=(20, 20, 20), width=5)
    d.rectangle((x0 + 14, y0 + 14, x1 - 15, y0 + 74), fill=(200, 24, 24))
    centred((x0, y0, x1, y1), y0 + 14, 'DANGER', _font(bold, 58), (255, 255, 255))
    centred((x0 + 120, y0, x1, y1), y0 + 92, 'CONSTRUCTION SITE', _font(sans, 31), (16, 16, 16))
    centred((x0 + 120, y0, x1, y1), y0 + 134, 'KEEP OUT', _font(bold, 60), (16, 16, 16))
    centred((x0 + 120, y0, x1, y1), y0 + 204, 'Hard hats must be worn', _font(sans, 24), (40, 40, 40))
    cx, cy = x0 + 74, y0 + 170                                       # a blue circle with a white hard hat
    d.ellipse((cx - 52, cy - 52, cx + 52, cy + 52), fill=(24, 74, 160))
    d.chord((cx - 34, cy - 30, cx + 34, cy + 30), 180, 360, fill=(250, 250, 250))
    d.rectangle((cx - 42, cy, cx + 42, cy + 9), fill=(250, 250, 250))
    # the park's sign: green board, gold rim and letters
    x0, y0, x1, y1 = px(A_PARK)
    d.rectangle((x0, y0, x1 - 1, y1 - 1), fill=(22, 70, 44))
    d.rectangle((x0 + 7, y0 + 7, x1 - 8, y1 - 8), outline=(214, 172, 70), width=6)
    d.rectangle((x0 + 18, y0 + 18, x1 - 19, y1 - 19), outline=(160, 124, 44), width=2)
    centred((x0, y0, x1, y1), y0 + 30, 'CROFT ADVENTURE PARK', _font(serif, 34), (232, 194, 92))
    centred((x0, y0, x1, y1), y0 + 78, 'THE GREAT WALL', _font(bold, 70), (246, 240, 224))
    d.rectangle((x0 + 120, y0 + 176, x1 - 120, y0 + 222), fill=(196, 34, 30))
    centred((x0, y0, x1, y1), y0 + 178, 'OPENING SOON', _font(sans, 36), (255, 255, 255))

    out = os.path.join(out_dir, 'worksite.png')
    im.resize((512, 512), Image.LANCZOS).save(out)
    return out


# ---------------------------------------------------------------- the faces (world coordinates)
def _uv(reg, fu0, fv0, fu1, fv1):
    """a sub-rectangle of an atlas region, fractions 0..1 -> four UVs for the corners (0,0) (1,0) (1,1) (0,1)"""
    u0, v0, u1, v1 = reg
    U = lambda f: u0 + (u1 - u0) * f
    V = lambda f: v0 + (v1 - v0) * f
    return [(U(fu0), V(fv0)), (U(fu1), V(fv0)), (U(fu1), V(fv1)), (U(fu0), V(fv1))]


class Faces:
    """quads: (4 points, outward normal, uv 4, shade factor)"""

    def __init__(self):
        self.q = []

    def quad(self, P, n, uv, shade=1.0):
        self.q.append(([np.asarray(p, float) for p in P], np.asarray(n, float), uv, shade))

    def wall(self, axis, at, n, a0, a1, top, bot, uv, shade=1.0):
        """an upright rectangle in the plane axis = at ('x' or 'z'), a0..a1 along the other axis, y top..bot (top
        the smaller y), seen from the side of its normal n: corners top-left, top-right, bottom-right, bottom-left
        as the viewer sees them, so a picture reads the right way round"""
        right = np.cross(np.asarray(n, float), (0.0, 1.0, 0.0))     # the viewer looks along -n, up is -y
        k = 2 if axis == 'x' else 0
        l, r = (a0, a1) if right[k] > 0 else (a1, a0)

        def p(a, y):
            return (at, y, a) if axis == 'x' else (a, y, at)
        self.quad([p(l, top), p(r, top), p(r, bot), p(l, bot)], n, uv, shade)

    def box(self, lo, hi, reg, skip=(), shade=1.0, uvs=None):
        """an axis box lo..hi; reg its region (or uvs: side -> region or uv list); skip: sides not drawn"""
        (x0, y0, z0), (x1, y1, z1) = lo, hi

        def uv(k):
            r = (uvs or {}).get(k, reg)
            return r if isinstance(r, list) else _uv(r, 0, 0, 1, 1)
        for k, axis, at, n, a0, a1 in (('-x', 'x', x0, (-1, 0, 0), z0, z1), ('+x', 'x', x1, (1, 0, 0), z0, z1),
                                       ('-z', 'z', z0, (0, 0, -1), x0, x1), ('+z', 'z', z1, (0, 0, 1), x0, x1)):
            if k not in skip:
                self.wall(axis, at, n, a0, a1, y0, y1, uv(k), shade)
        if '-y' not in skip:                                             # the top (y down)
            self.quad([(x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0)], (0, -1, 0), uv('-y'), shade)
        if '+y' not in skip:
            self.quad([(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], (0, 1, 0), uv('+y'), shade)

    def tube(self, a, b, r, reg, sides=6, shade=1.0):
        """a prism of `sides` faces from point a to point b, radius r"""
        a, b = np.asarray(a, float), np.asarray(b, float)
        ax = (b - a) / np.linalg.norm(b - a)
        t = np.cross(ax, (0, 1, 0) if abs(ax[1]) < 0.9 else (1, 0, 0)); t /= np.linalg.norm(t)
        s = np.cross(ax, t)
        for k in range(sides):
            a0, a1 = 2 * np.pi * k / sides, 2 * np.pi * (k + 1) / sides
            d0 = np.cos(a0) * t + np.sin(a0) * s
            d1 = np.cos(a1) * t + np.sin(a1) * s
            n = (d0 + d1) / np.linalg.norm(d0 + d1)
            self.quad([a + d0 * r, a + d1 * r, b + d1 * r, b + d0 * r], n,
                      _uv(reg, k / sides, 0, (k + 1) / sides, 1), shade)


def site_faces(door_x):
    """every face of the site: the hoarding first (classic draws those), then the rest (HD only)"""
    F = Faces()
    X = door_x - 16                                   # the hoarding's face, just proud of the doorway's plane
    Y0, Y1 = -23552 + 40, -24832 - 160                # bottom (a hair under the landing), top (into the lintel)
    Z0, Z1 = -1024 - 80, 1024 + 80
    for za, zb in ((Z0, 0), (0, Z1)):                 # two sheets
        F.wall('x', X, (-1, 0, 0), za, zb, Y1, Y0, _uv(A_PLY, 0, 0, 1, 1), 0.85)
    nhoard = len(F.q)
    fy = lambda h: -23552 - h                         # height above the landing -> y
    rim = {k: _uv(A_YEL, 0, 0, 1, 0.1) for k in ('-y', '+y', '-z', '+z')}
    # The doorway's head slopes (TR2's own roof over the recess): 256 above the landing at z -1024, 1024 at z 0,
    # 1280 at z 1024 (DOOR_TOP). Two striped boards across it, proud of the plywood, and the danger sign in the
    # high half, under the slope.
    for h0, h1 in ((120, 250), (390, 510)):
        F.box((X - 46, fy(h1), -1024 - 40), (X - 1, fy(h0), 1024 + 40), A_RED, skip=('+x',), shade=0.95,
              uvs={'-y': _uv(A_RED, 0, 0, 1, 0.2), '+y': _uv(A_RED, 0, 0.8, 1, 1)})
    F.box((X - 30, fy(1010), 60), (X - 3, fy(565), 960), A_DANGER, skip=('+x',), shade=1.0, uvs=rim)
    # the park's sign on the step below the doorway, over the ledge where the foreman stands: above his head,
    # behind him as he talks, and in sight from the gully
    F.box((FACE_X - 40, -23552 + 110, -1010), (FACE_X - 6, -23552 + 110 + 640, 290), A_PARK, skip=('+x',),
          shade=1.0, uvs=rim)
    # scaffolding up the tower's face beside the recess, under the eaves: four standards, ledgers, a deck of boards
    XS = FACE_X - 190
    top = EAVES * 256 + 190                           # the deck's top, under the eaves
    R = 26
    zs = (-2300, -1220, 1220, 2300)
    for z in zs:
        bottom = (FLOOR_N if z > 0 else FLOOR_S) * 256 + 200
        F.tube((XS, bottom, z), (XS, top - 30, z), R, A_METAL)
        if abs(z) > 2000:                             # the outer bays stand on two rows
            F.tube((XS - 520, bottom, z), (XS - 520, top - 30, z), R, A_METAL)
    F.tube((XS, top + 40, zs[0] - 120), (XS, top + 40, zs[-1] + 120), R, A_METAL)           # ledger under the deck
    F.tube((XS - 520, top + 40, zs[0] - 120), (XS - 520, top + 40, zs[0] + 400), R, A_METAL)
    F.tube((XS - 520, top + 40, zs[-1] - 400), (XS - 520, top + 40, zs[-1] + 120), R, A_METAL)
    for z in (zs[0], zs[-1]):                                                                 # transoms
        F.tube((XS - 600, top + 40, z), (XS + 60, top + 40, z), R, A_METAL)
    for za, zb in ((zs[0], zs[1]), (zs[2], zs[3])):                                           # ledgers, outer bays
        F.tube((XS, -94 * 256, za - 60), (XS, -94 * 256, zb + 60), R, A_METAL)
        F.tube((XS, -94 * 256, za), (XS, top + 40, zb), R * 0.8, A_METAL)                    # a brace
    for k, (z0, z1) in enumerate(((zs[0] - 150, -760), (-760, 760), (760, zs[-1] + 150))):     # the deck
        F.box((XS - 560, top - 46, z0 + 8), (XS + 120, top, z1 - 8), A_PLANK, shade=1.05,
              uvs={'-y': _uv(A_PLANK, 0, 0, 1, 1), '+y': _uv(A_PLANK, 0, 0, 1, 1)})
    F.box((XS - 560, top - 150, zs[0] - 150), (XS - 530, top - 46, zs[-1] + 150), A_YEL, shade=1.0)   # toe board
    # orange netting on the outer bays, above head height
    for za, zb in ((zs[0], zs[1]), (zs[2], zs[3])):
        F.wall('x', XS - 34, (-1, 0, 0), za, zb, top - 10, -94 * 256 + 60, _uv(A_NET, 0, 0, 1, 1), 0.95)
        F.wall('x', XS - 34, (1, 0, 0), za, zb, top - 10, -94 * 256 + 60, _uv(A_NET, 0, 0, 1, 1), 0.7)
    return F, nhoard


def hd_records(door_x, ox, oz, layer, Tris):
    """the site's HD records for its room (origin ox, oz): (head, V, [I, -, -]) like wallport's"""
    F, _n = site_faces(door_x)
    T = Tris(ox, oz)
    for P, n, uv, shade in F.q:
        up = max(0.0, -n[1])
        c = LIGHT_C * shade * (0.92 + 0.3 * up - 0.12 * max(0.0, n[1]))
        T.quad(P, n, layer, uv, l=LIGHT_L, c=c)
    return [([rt, *pr], V, [I, np.zeros(0, np.uint32), np.zeros(0, np.uint32)]) for rt, pr, V, I in T.arrays()]


def classic_quads(door_x, rm, light=5600):
    """the hoarding in the classic room rm (room-relative vertices appended): GYM's crate wood"""
    F, n = site_faces(door_x)
    for P, nrm, _uv_, _s in F.q[:n]:
        a = [np.array(p) for p in P]
        order = [0, 1, 2, 3]
        if np.dot(np.cross(a[1] - a[0], a[2] - a[0]), nrm) > 0:     # classic: the visible side has cross() away
            order = [0, 3, 2, 1]
        base = len(rm.verts)
        for k in order:
            rm.verts.append((int(round(a[k][0] - rm.x)), int(round(a[k][1])), int(round(a[k][2] - rm.z)), light))
            rm.vattr.append(0); rm.vlight2.append(light)
        rm.quads.append((base, base + 1, base + 2, base + 3, CLASSIC_OT))
