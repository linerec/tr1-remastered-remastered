"""Twelve weathered 1997 English street & print models built with kit.py.
Metres: x along front, y up, z outward (+z faces the viewer/street).
Poster faces use material 'poster' with v_uv.y in [-7.95, -7.05] so city_shaders.h
reads the per-Thing street.tex atlas layer, cell, grid and wear from Thing.tint.
"""
import math
import numpy as np
import kit
from kit import Kit, M, rgb

# Materials & weathered 1997 palettes
G, C = 'gloss', 'cloth'
IRON = ('metal', rgb(48, 52, 54))
GALV = ('steel', rgb(154, 160, 162))
CAB_GREY = ('metal', rgb(138, 144, 145))
CAB_DARK = ('metal', rgb(96, 102, 104))
CONCRETE = ('concrete', rgb(148, 145, 138))
OAK_DARK = ('wood', rgb(86, 56, 36))
OAK_WORN = ('wood', rgb(118, 84, 56))
TIMBER_MUD = ('wood', rgb(72, 56, 44))
BOARD_GREEN = ('metal', rgb(48, 72, 56))
BOARD_SLATE = ('metal', rgb(76, 84, 86))
CORK = ('planks', rgb(134, 104, 72))
PAPER_BACK = (C, rgb(216, 208, 188))
PAPER_DIRTY = (C, rgb(176, 166, 146))
PASTE_GRIME = (C, rgb(118, 110, 96))
BIN_DARK = ('plastic', rgb(44, 48, 46))
BIN_WEAR = ('plastic', rgb(66, 70, 66))
WHITE_PAINT = (G, rgb(232, 228, 214))
BRASS = ('gilt', rgb(188, 148, 66))
RUBBER = ('rubber', rgb(28, 30, 30))
WATER_DARK = (G, rgb(32, 46, 42))
LEAF_DARK = (C, rgb(42, 74, 34))
LEAF_MID = (C, rgb(64, 98, 44))
PETAL_YEL = (C, rgb(228, 184, 46))
PETAL_RED = (C, rgb(186, 42, 46))
PETAL_CREAM = (C, rgb(232, 224, 198))
PETAL_VIO = (C, rgb(146, 86, 164))
RUST_DARK = ('rust', rgb(112, 62, 38))
HAZARD_YEL = (G, rgb(208, 174, 44))

POSTER_FLAG = 0x200000  # city_shaders.h: subtle organic angle from world position

NAMES = [
    'print2_poster',
    'print2_poster_torn',
    'print2_poster_over',
    'print2_board_sq',
    'print2_notice_board',
    'print2_hoarding',
    'print2_aboard',
    'print2_price_card',
    'print2_cable_cab',
    'print2_bin_num',
    'print2_flower_bucket',
    'print2_wall_box',
]


def _puv(u, v, slot=0):
    """Map local poster (u, v) in [0, 1] x [0, 1] to shader sentinel UV."""
    return (u + slot * 2.0, -7.95 + 0.90 * v)


def _poster_sheet(k, w, h, z0, slot=0, curl='tr', wave=0.004, ao_edge=0.86):
    """Slightly wavy paper sheet centred at (0, 0, z0) facing +z, with optional loose curled corner."""
    nx, ny = (5, 7) if k.fine else (2, 3)
    us = np.linspace(0.0, 1.0, nx + 1)
    vs = np.linspace(0.0, 1.0, ny + 1)
    uu, vv = np.meshgrid(us, vs, indexing='ij')
    xs = (uu - 0.5) * w
    ys = (vv - 0.5) * h
    # Gentle damp-paper ripple
    zs = z0 + wave * (np.sin(uu * math.pi * 2.0 + 0.4) * np.sin(vv * math.pi * 1.5)) * (uu * (1.0 - uu) * 4.0)
    ao = np.full_like(uu, 0.96)
    # Darken slightly along top/bottom edges for paste & rain wash
    ao *= 0.88 + 0.12 * np.sin(vv * math.pi)
    ao *= ao_edge + (1.0 - ao_edge) * np.sin(uu * math.pi)

    if curl == 'tr' and k.fine:
        # Loose top-right corner peeling forward & slightly inward
        d = np.clip((uu - 0.62) / 0.38, 0.0, 1.0) * np.clip((vv - 0.68) / 0.32, 0.0, 1.0)
        zs += 0.022 * (d ** 1.6)
        xs -= 0.006 * (d ** 2.0)
        ys -= 0.005 * (d ** 2.0)
    elif curl == 'bl' and k.fine:
        d = np.clip((0.36 - uu) / 0.36, 0.0, 1.0) * np.clip((0.30 - vv) / 0.30, 0.0, 1.0)
        zs += 0.020 * (d ** 1.6)
        xs += 0.005 * (d ** 2.0)
        ys += 0.004 * (d ** 2.0)

    g = np.stack([xs, ys, zs], axis=-1)
    uv = np.stack([uu + slot * 2.0, -7.95 + 0.90 * vv], axis=-1)
    # Front printed face (sheet faces da x db; here da=+x, db=+y so da x db = +z -> flip=False)
    k.sheet(g, 'poster', flip=False, smooth=k.fine, two=False, ao=ao, uv=uv)
    # Pale paper underside visible behind any curled loose corner
    if curl and k.fine:
        gb = g.copy()
        gb[..., 2] -= 0.0015
        k.sheet(gb, PAPER_BACK, flip=True, smooth=True, two=False, ao=0.72)


# ------------------------------------------------------------------------------------------------ 1. print2_poster
def build_poster(k):
    """0.40 x 0.60 m poster/notice with subtle damp ripple and dog-eared loose top-right corner."""
    w, h = 0.40, 0.60
    # Subtle paste backing rim on the wall behind
    k.rect(-w * 0.49, -h * 0.49, w * 0.49, h * 0.49, 0.003, PASTE_GRIME, ao=0.68)
    _poster_sheet(k, w, h, 0.007, slot=0, curl='tr', wave=0.0035)


# ------------------------------------------------------------------------------------------------ 2. print2_poster_torn
def build_poster_torn(k):
    """Torn remnant of a past poster: ragged upper/left scrap + exposed pale tear margin & paste grime."""
    w, h = 0.40, 0.60
    # Faint paste/paper stain lower on wall where the rest was ripped away
    k.poly([
        (-w * 0.46, -h * 0.38, 0.002), (w * 0.22, -h * 0.42, 0.002),
        (w * 0.34, h * 0.14, 0.002), (-w * 0.48, h * 0.44, 0.002)
    ], PASTE_GRIME, ao=0.62)
    # Irregular torn paper remnant (top band + ragged left corner, u/v matching original poster)
    # Normalized (u, v) CCW polygon
    scrap = [
        (0.00, 0.32), (0.14, 0.38), (0.28, 0.56), (0.46, 0.52),
        (0.64, 0.68), (0.82, 0.62), (0.98, 0.78), (1.00, 1.00),
        (0.00, 1.00),
    ]
    # Exposed white torn paper fringe 6 mm below the printed tear line
    fringe = [(u, max(0.0, v - (0.022 if v < 0.95 else 0.0))) for u, v in scrap]
    pts_f = [((u - 0.5) * w, (v - 0.5) * h, 0.0055 + (0.009 if (u > 0.6 and v < 0.72) else 0.0)) for u, v in fringe]
    k.poly(pts_f, PAPER_BACK, ao=0.80)
    # Printed torn scrap in front
    pts = [((u - 0.5) * w, (v - 0.5) * h, 0.008 + (0.011 if (u > 0.6 and v < 0.72) else 0.0)) for u, v in scrap]
    uvs = [_puv(u, v, slot=0) for u, v in scrap]
    k.poly(pts, 'poster', ao=0.84, uv=uvs)


# ------------------------------------------------------------------------------------------------ 3. print2_poster_over
def build_poster_over(k):
    """Layered fly-posting: newer poster pasted slightly crooked over a torn, rain-washed older one."""
    w, h = 0.40, 0.60
    # Older torn under-poster (slot 1), shifted slightly left & tilted -4.5 deg
    with k.at(-0.045, 0.025, 0.004, roll=-4.5):
        under = [
            (0.00, 0.10), (0.24, 0.06), (0.52, 0.18), (0.86, 0.12),
            (1.00, 0.28), (1.00, 1.00), (0.00, 1.00)
        ]
        pts_u = [((u - 0.5) * w, (v - 0.5) * h, 0.002) for u, v in under]
        uvs_u = [_puv(u, v, slot=1) for u, v in under]
        k.poly(pts_u, 'poster', ao=0.76, uv=uvs_u)
    # Newer poster pasted over it (slot 0), tilted +2.5 deg with loose bottom-left corner
    with k.at(0.025, -0.015, 0.010, roll=2.5):
        _poster_sheet(k, w, h, 0.003, slot=0, curl='bl', wave=0.004)


# ------------------------------------------------------------------------------------------------ 4. print2_board_sq
def build_board_sq(k):
    """Square estate-agent For Sale / To Let board (0.60 x 0.60 m) on weathered timber post."""
    # Post standing on y = 0, sunk 3 cm into ground
    k.box(-0.036, -0.03, -0.036, 0.036, 1.92, 0.036, WHITE_PAINT, bevel=0.005, ao=0.88)
    # Mud splash darkening at foot of post
    k.box(-0.038, -0.03, -0.038, 0.038, 0.22, 0.038, TIMBER_MUD, ao=0.72)
    # Post cap
    k.box(-0.046, 1.92, -0.046, 0.046, 1.95, 0.046, WHITE_PAINT, bevel=0.004, ao=0.92)
    # Horizontal timber battens & backing panel centred at y = 1.62 m
    y0, y1 = 1.32, 1.92
    w = 0.60
    k.box(-w * 0.5, y0, -0.012, w * 0.5, y1, 0.012, PAPER_DIRTY, bevel=0.004, ao=0.85)
    # Double-sided printed square board
    uv_f = [_puv(0.0, 0.0), _puv(1.0, 0.0), _puv(1.0, 1.0), _puv(0.0, 1.0)]
    k.rect(-w * 0.49, y0 + 0.006, w * 0.49, y1 - 0.006, 0.014, 'poster', ao=0.94, uv=uv_f)
    with k.at(turn=180):
        k.rect(-w * 0.49, y0 + 0.006, w * 0.49, y1 - 0.006, 0.014, 'poster', ao=0.94, uv=uv_f)
    # Fixing bolts
    if k.fine:
        for y in (1.42, 1.82):
            k.box(-0.012, y - 0.012, 0.014, 0.012, y + 0.012, 0.020, GALV)


# ------------------------------------------------------------------------------------------------ 5. print2_notice_board
def build_notice_board(k):
    """English oak & dark-green timber community notice board (1.50 m wide x 2.08 m tall) on posts."""
    # Two chamfered posts with muddy base collars
    for s in (-1, 1):
        x = s * 0.72
        k.box(x - 0.048, -0.04, -0.048, x + 0.048, 2.02, 0.048, BOARD_GREEN, bevel=0.008)
        k.box(x - 0.054, -0.04, -0.054, x + 0.054, 0.16, 0.054, IRON, bevel=0.005, ao=0.72)
        if k.fine:
            k.lathe([(0.055, 2.02), (0.048, 2.07), (0.025, 2.11), (0.0, 2.12)], 8, BRASS, (x, 0, 0))
    # Main cabinet frame (y = 0.90 .. 1.94 m)
    k.box(-0.70, 0.90, -0.055, 0.70, 1.94, 0.042, OAK_DARK, bevel=0.008)
    # Recessed cork pinboard inside front (z = 0.043 m — individual dated posters sit at z = 0.048 m!)
    k.box(-0.63, 0.97, 0.036, 0.63, 1.84, 0.044, CORK, ao=0.86)
    # Outer moulding frame ribs around cork
    k.box(-0.71, 0.90, 0.036, 0.71, 0.97, 0.072, BOARD_GREEN, bevel=0.006)
    k.box(-0.71, 1.81, 0.036, 0.71, 1.95, 0.072, BOARD_GREEN, bevel=0.006)
    for s in (-1, 1):
        a, b = sorted((s * 0.63, s * 0.71))
        k.box(a, 0.97, 0.036, b, 1.81, 0.072, BOARD_GREEN, bevel=0.006)
    # Header lettering (sits cleanly below the roof eaves shadow)
    if k.fine:
        k.letters('NOTICES', 0.0, 1.842, 0.072, 0.050, WHITE_PAINT, deep=0.005, lift=0.002)
        # Brass hinges & lock plate
        for y in (1.12, 1.66):
            k.box(-0.67, y - 0.022, 0.072, -0.635, y + 0.022, 0.078, BRASS)
        k.box(0.645, 1.38, 0.072, 0.68, 1.44, 0.078, BRASS)
    # Pitched rain hood over the board
    k.gable(-0.76, 0.76, -0.14, 0.16, 1.95, 0.14, 'slate', over=0.04, wall=BOARD_GREEN, thick=0.025)


# ------------------------------------------------------------------------------------------------ 6. print2_hoarding
def build_hoarding(k):
    """2.40 m wide x 2.25 m tall weathered building-site plywood hoarding panel with rear stays."""
    w, h = 2.40, 2.25
    # Two vertical 1.20 m plywood sheets with narrow seam & subtle shade difference
    k.box(-w * 0.5, 0.14, -0.022, -0.004, h - 0.04, 0.020, BOARD_GREEN, ao=0.90)
    k.box(0.004, 0.14, -0.022, w * 0.5, h - 0.04, 0.020, BOARD_SLATE, ao=0.88)
    # Scuffed mud-splashed timber kickboard at bottom
    k.box(-w * 0.5, -0.03, -0.028, w * 0.5, 0.16, 0.030, TIMBER_MUD, bevel=0.005, ao=0.70)
    # Top capping rail & mid-seam batten
    k.box(-w * 0.5 - 0.02, h - 0.05, -0.038, w * 0.5 + 0.02, h + 0.02, 0.042, OAK_WORN, bevel=0.006, ao=0.92)
    if k.fine:
        k.box(-0.022, 0.14, 0.018, 0.022, h - 0.04, 0.034, OAK_DARK, ao=0.84)
        # Galvanized strap plates at corners
        for x in (-w * 0.48, w * 0.48):
            for y in (0.28, h - 0.18):
                k.box(x - 0.03, y - 0.02, 0.020, x + 0.03, y + 0.02, 0.025, GALV)
    # Rear structural posts & raking braces (kept shallow behind z < 0 so hoarding hugs site edge)
    for x in (-0.90, 0.90):
        k.box(x - 0.045, -0.03, -0.10, x + 0.045, h - 0.04, -0.022, OAK_WORN)
        k.bars([(x, 1.55, -0.08)], [(x, 0.02, -0.52)], 0.065, OAK_WORN)
        k.box(x - 0.05, -0.02, -0.58, x + 0.05, 0.06, -0.04, TIMBER_MUD)
    for y in (0.65, 1.60):
        k.box(-w * 0.5, y - 0.04, -0.09, w * 0.5, y + 0.04, -0.022, OAK_WORN)


# ------------------------------------------------------------------------------------------------ 7. print2_aboard
def build_aboard(k):
    """Weathered oak hinged pavement sandwich A-board (0.58 m wide x 0.92 m tall), double-sided poster."""
    # Two inclined leaves hinged at y = 0.92 m
    uv_f = [_puv(0.0, 0.0), _puv(1.0, 0.0), _puv(1.0, 1.0), _puv(0.0, 1.0)]
    for side in (0, 1):
        with k.at(turn=180 * side):
            with k.at(0.0, 0.92, 0.0, tilt=-13.5):
                # Left & right stiles (feet reach y = -0.945 -> grounded at y = 0)
                for s in (-1, 1):
                    x = s * 0.27
                    k.box(x - 0.022, -0.945, -0.018, x + 0.022, 0.0, 0.018, OAK_DARK, bevel=0.004)
                    # Muddy scuffed foot tips
                    k.box(x - 0.024, -0.945, -0.020, x + 0.024, -0.85, 0.020, TIMBER_MUD, ao=0.68)
                # Top & bottom rails
                k.box(-0.25, -0.045, -0.018, 0.25, 0.0, 0.018, OAK_DARK, bevel=0.004)
                k.box(-0.25, -0.82, -0.018, 0.25, -0.775, 0.018, OAK_DARK, bevel=0.004)
                # Recessed backing panel
                k.box(-0.25, -0.775, -0.010, 0.25, -0.045, 0.006, RUBBER, ao=0.80)
                # Printed/chalked board face (0.48 x 0.72 m = exact 2:3 ratio!)
                k.rect(-0.24, -0.77, 0.24, -0.05, 0.009, 'poster', ao=0.95, uv=uv_f)
    # Top brass hinges & side stay chains
    if k.fine:
        for s in (-1, 1):
            k.box(s * 0.20 - 0.022, 0.908, -0.026, s * 0.20 + 0.022, 0.928, 0.026, BRASS)
            k.bars([(s * 0.28, 0.34, -0.135)], [(s * 0.28, 0.34, 0.135)], 0.009, GALV)


# ------------------------------------------------------------------------------------------------ 8. print2_price_card
def build_price_card(k):
    """Hand-written market stall price card (0.14 x 0.18 m) on a thin wooden/wire spike."""
    # Wooden/wire spike stem (0..0.14 m)
    k.box(-0.006, 0.0, -0.004, 0.006, 0.16, 0.004, OAK_WORN, ao=0.82)
    # Slightly tilted card (y = 0.12..0.28 m)
    with k.at(0.0, 0.20, 0.005, tilt=-10.0):
        w, h = 0.15, 0.115
        k.box(-w * 0.5, -h * 0.5, -0.003, w * 0.5, h * 0.5, 0.001, PAPER_BACK, ao=0.86)
        uv_f = [_puv(0.0, 0.0), _puv(1.0, 0.0), _puv(1.0, 1.0), _puv(0.0, 1.0)]
        k.rect(-w * 0.48, -h * 0.48, w * 0.48, h * 0.48, 0.003, 'poster', ao=0.96, uv=uv_f)


# ------------------------------------------------------------------------------------------------ 9. print2_cable_cab
def build_cable_cab(k):
    """Classic 1997 British grey steel street telecom/cable cabinet (0.94 x 1.18 x 0.42 m) on concrete plinth."""
    w, h, d = 0.92, 1.06, 0.40
    # Concrete base plinth (y = -0.03 .. 0.11 m)
    k.box(-w * 0.52, -0.03, -d * 0.54, w * 0.52, 0.11, d * 0.54, CONCRETE, bevel=0.012, ao=0.76)
    # Main grey galvanized steel housing (y = 0.11 .. 1.14 m)
    k.box(-w * 0.5, 0.11, -d * 0.5, w * 0.5, 0.11 + h, d * 0.5, CAB_GREY, bevel=0.014, ao=0.90)
    # Lower weather/splash rust scuff band
    k.box(-w * 0.502, 0.11, -d * 0.502, w * 0.502, 0.19, d * 0.502, CAB_DARK, ao=0.74)
    # Sloped overhanging top rain cap
    k.box(-w * 0.53, 0.11 + h - 0.02, -d * 0.53, w * 0.53, 0.11 + h + 0.045, d * 0.53, CAB_DARK, bevel=0.012, ao=0.94)
    # Double recessed front doors with centre seam, bottom louvres & T-locks
    for s in (-1, 1):
        cx = s * w * 0.245
        dw = w * 0.44
        k.box(cx - dw * 0.5, 0.18, d * 0.5, cx + dw * 0.5, 0.11 + h - 0.06, d * 0.5 + 0.016, CAB_GREY, bevel=0.006, ao=0.92)
        if k.fine:
            # Lower ventilation louvres
            for i in range(6):
                ly = 0.24 + i * 0.038
                k.box(cx - dw * 0.36, ly, d * 0.514, cx + dw * 0.36, ly + 0.012, d * 0.524, IRON, ao=0.65)
            # Recessed key lock + handle
            k.box(cx - s * dw * 0.34 - 0.018, 0.68, d * 0.514, cx - s * dw * 0.34 + 0.018, 0.76, d * 0.528, IRON)
            k.box(cx - s * dw * 0.34 - 0.008, 0.70, d * 0.526, cx - s * dw * 0.34 + 0.008, 0.74, d * 0.534, GALV)
            # Corner door hinges
            for hy in (0.28, 0.96):
                k.box(s * w * 0.48 - 0.012, hy - 0.025, d * 0.48, s * w * 0.48 + 0.012, hy + 0.025, d * 0.518, RUST_DARK)
    # Tiny weathered yellow electrical hazard triangle on upper right door
    if k.fine:
        k.poly([(0.26, 0.92, d * 0.518), (0.34, 0.92, d * 0.518), (0.30, 0.99, d * 0.518)], HAZARD_YEL, ao=0.88)


# ------------------------------------------------------------------------------------------------ 10. print2_bin_num
def build_bin_num(k):
    """Weathered 240L domestic wheelie bin (0.56 x 1.06 x 0.68 m) with bold hand-painted white house number."""
    # Tapered HDPE bin body (y = 0.08 .. 0.96 m)
    b0x, b0z = 0.21, 0.24
    b1x, b1z = 0.27, 0.31
    y0, y1 = 0.08, 0.96
    # Front, back, left, right tapered faces
    k.poly([(-b0x, y0, b0z), (b0x, y0, b0z), (b1x, y1, b1z), (-b1x, y1, b1z)], BIN_DARK, ao=0.86)
    k.poly([(b0x, y0, -b0z), (-b0x, y0, -b0z), (-b1x, y1, -b1z), (b1x, y1, -b1z)], BIN_DARK, ao=0.84)
    k.poly([(b0x, y0, b0z), (b0x, y0, -b0z), (b1x, y1, -b1z), (b1x, y1, b1z)], BIN_WEAR, ao=0.82)
    k.poly([(-b0x, y0, -b0z), (-b0x, y0, b0z), (-b1x, y1, b1z), (-b1x, y1, -b1z)], BIN_WEAR, ao=0.82)
    k.poly([(-b0x, y0, -b0z), (b0x, y0, -b0z), (b0x, y0, b0z), (-b0x, y0, b0z)], RUBBER, ao=0.60)
    # Upper rim lip & hinged slightly scuffed lid
    k.box(-0.29, 0.93, -0.33, 0.29, 0.985, 0.34, BIN_DARK, bevel=0.012, ao=0.90)
    k.box(-0.28, 0.985, -0.32, 0.28, 1.045, 0.33, BIN_WEAR, bevel=0.016, ao=0.94)
    # Rear push handle bar & brackets
    k.tube([(-0.22, 0.99, -0.32), (-0.22, 1.00, -0.40), (0.22, 1.00, -0.40), (0.22, 0.99, -0.32)], 0.016, IRON, 6)
    # Twin rubber wheels on steel rear axle
    k.tube([(-0.27, 0.095, -0.22), (0.27, 0.095, -0.22)], 0.012, GALV, 6)
    for s in (-1, 1):
        with k.at(s * 0.245, 0.095, -0.22, roll=90):
            k.lathe([(0.095, -0.022), (0.095, 0.022), (0.045, 0.024), (0.0, 0.024)], 12 if k.fine else 6, RUBBER)
    # Front base kick-stand feet
    for s in (-1, 1):
        k.box(s * 0.16 - 0.03, 0.0, 0.14, s * 0.16 + 0.03, 0.09, 0.22, RUBBER, ao=0.65)
    # Hand-painted bold white house number on the sloped front face!
    # Front face slope: at y = 0.62 m, z ~ 0.283 m, tilt ~ -4.5 deg
    with k.at(0.0, 0.62, 0.288, tilt=-4.5):
        k.letters('24', 0.0, -0.09, 0.0, 0.21, WHITE_PAINT, w=0.036, deep=0.005, lift=0.002)


# ------------------------------------------------------------------------------------------------ 11. print2_flower_bucket
def build_flower_bucket(k):
    """Galvanized steel florist bucket (0.30 m dia x 0.58 m tall) filled with leafy stems & blooms."""
    n = 14 if k.fine else 7
    r0, r1, h = 0.115, 0.155, 0.30
    # Tapered galvanized bucket with rolled rim
    k.lathe([(r0, 0.0), (r1, h), (r1 + 0.008, h + 0.008), (r1 - 0.006, h + 0.008), (r0 - 0.006, 0.02), (0.0, 0.021)], n, GALV, cap=False)
    # Ribbed strengthening bands + rust scuff at foot
    if k.fine:
        k.lathe([(r0 + 0.004, 0.005), (r0 + 0.007, 0.04)], n, RUST_DARK, cap=False)
        for y in (0.10, 0.21):
            ry = r0 + (r1 - r0) * y / h + 0.004
            k.lathe([(ry, y), (ry + 0.004, y + 0.012), (ry, y + 0.024)], n, GALV, cap=False)
    # Dark water surface inside
    k.lathe([(r1 - 0.016, h * 0.78), (0.0, h * 0.785)], n, WATER_DARK)
    # Drooping steel wire handle on the side
    t = np.linspace(0.0, math.pi, 9 if k.fine else 5)
    with k.at(0.0, h - 0.01, 0.0, tilt=70):
        k.tube([(r1 * math.cos(a), r1 * 0.92 * math.sin(a), 0.0) for a in t], 0.004, IRON, 4)
    # Lush bouquet of stems, leaves & blooms overflowing the rim
    rng = np.random.default_rng(1997)
    pal = [PETAL_YEL, PETAL_CREAM, PETAL_RED, PETAL_VIO]
    count = 22 if k.fine else 9
    for i in range(count):
        ang = i * 2.39996 + rng.uniform(-0.15, 0.15)
        rad = 0.02 + 0.13 * math.sqrt((i + 0.5) / count)
        top_y = h + 0.12 + 0.17 * (1.0 - rad / 0.18) + rng.uniform(-0.03, 0.04)
        bx, bz = rad * 0.45 * math.cos(ang), rad * 0.45 * math.sin(ang)
        tx, tz = rad * 1.15 * math.cos(ang), rad * 1.15 * math.sin(ang)
        k.bars([(bx, h * 0.74, bz)], [(tx, top_y, tz)], 0.006, LEAF_DARK if i % 2 else LEAF_MID)
        # Leaf blade partway up
        if k.fine and i % 2 == 0:
            mx, my, mz = (bx + tx) * 0.55, (h * 0.74 + top_y) * 0.52, (bz + tz) * 0.55
            dx, dz = math.cos(ang) * 0.045, math.sin(ang) * 0.045
            sx, sz = -math.sin(ang) * 0.022, math.cos(ang) * 0.022
            lf = [(mx, my, mz), (mx + dx * 0.5 + sx, my + 0.025, mz + dz * 0.5 + sz),
                  (mx + dx, my + 0.015, mz + dz), (mx + dx * 0.5 - sx, my + 0.025, mz + dz * 0.5 - sz)]
            k.poly(lf, LEAF_MID)
            k.poly(lf[::-1], LEAF_DARK)
        # Multi-faceted flower head at tip
        br = rng.uniform(0.026, 0.042)
        m_pet = pal[i % 3] if i % 5 else pal[3]
        with k.at(tx, top_y, tz):
            k.lathe([(1e-4, -br * 0.5), (br * 0.85, -br * 0.1), (br, br * 0.35), (br * 0.55, br * 0.7), (1e-4, br * 0.55)], 6 if k.fine else 4, m_pet)


# ------------------------------------------------------------------------------------------------ 12. print2_wall_box
def build_wall_box(k):
    """Weathered exterior telecom/electrical junction box & clipped armoured cables on brick/render wall."""
    # Origin at box centre (mounted on wall z = 0, facing +z)
    # Cast grey/black weatherproof junction box (0.24 x 0.30 x 0.11 m)
    k.box(-0.12, -0.15, 0.0, 0.12, 0.15, 0.105, CAB_DARK, bevel=0.010, ao=0.88)
    # Raised bolted lid
    k.box(-0.11, -0.14, 0.098, 0.11, 0.14, 0.116, CAB_GREY, bevel=0.008, ao=0.92)
    if k.fine:
        for sx in (-0.085, 0.085):
            for sy in (-0.115, 0.115):
                k.box(sx - 0.009, sy - 0.009, 0.114, sx + 0.009, sy + 0.009, 0.124, RUST_DARK)
        # Small yellow lightning warning plate
        k.poly([(-0.03, -0.02, 0.118), (0.03, -0.02, 0.118), (0.0, 0.035, 0.118)], HAZARD_YEL)
    # Cable glands entering bottom & side
    for gx in (-0.055, 0.0, 0.055):
        k.lathe([(0.016, -0.185), (0.016, -0.15)], 6, IRON, (gx, 0.0, 0.052))
    # Vertical galvanized steel conduit going up to eaves/first-floor + down to plinth
    k.tube([(-0.055, -0.18, 0.048), (-0.055, -1.15, 0.042), (-0.055, -1.20, -0.03)], 0.014, IRON, 6 if k.fine else 4)
    k.tube([(0.0, 0.15, 0.048), (0.0, 1.35, 0.042), (0.18, 1.48, 0.042), (0.85, 1.48, 0.042)], 0.013, RUBBER, 6 if k.fine else 4)
    # Second clipped black BT drop cable looping out to the right with a drip loop
    k.tube([(0.055, -0.18, 0.048), (0.075, -0.27, 0.055), (0.14, -0.25, 0.046), (0.18, 0.05, 0.038),
            (0.18, 0.85, 0.036), (0.36, 0.96, 0.036), (1.10, 0.96, 0.036)], 0.009, RUBBER, 5 if k.fine else 3)
    # Galvanized wall saddles / P-clips holding conduit & cable to wall
    if k.fine:
        for y in (-0.95, -0.55, 0.45, 0.95):
            x = -0.055 if y < 0 else 0.0
            k.box(x - 0.028, y - 0.012, 0.0, x + 0.028, y + 0.012, 0.058, GALV)
        for x in (0.45, 0.80):
            k.box(x - 0.012, 0.96 - 0.024, 0.0, x + 0.012, 0.96 + 0.024, 0.046, GALV)


BUILDERS = {
    'print2_poster': build_poster,
    'print2_poster_torn': build_poster_torn,
    'print2_poster_over': build_poster_over,
    'print2_board_sq': build_board_sq,
    'print2_notice_board': build_notice_board,
    'print2_hoarding': build_hoarding,
    'print2_aboard': build_aboard,
    'print2_price_card': build_price_card,
    'print2_cable_cab': build_cable_cab,
    'print2_bin_num': build_bin_num,
    'print2_flower_bucket': build_flower_bucket,
    'print2_wall_box': build_wall_box,
}

# Models that sit flat against walls/stalls (no ground physics collider; slight angle on wall posters)
WALL_MODELS = {'print2_poster', 'print2_poster_torn', 'print2_poster_over', 'print2_price_card', 'print2_wall_box'}
TILT_MODELS = {'print2_poster', 'print2_poster_torn', 'print2_poster_over'}

MATTER = {
    'print2_board_sq': 'wood',
    'print2_notice_board': 'wood',
    'print2_hoarding': 'wood',
    'print2_aboard': 'wood',
    'print2_cable_cab': 'steel',
    'print2_bin_num': 'plastic',
    'print2_flower_bucket': 'steel',
}


def build_lods(name):
    """Build fine and far Ready meshes with baked AO (never touching temp cache)."""
    fn = BUILDERS[name]
    out = []
    ground = name not in WALL_MODELS
    for fine in (True, False):
        k = Kit(fine, seed=1997)
        fn(k)
        p, n, m, ao, uv, tri = k.arrays()
        # Bake raytraced ambient occlusion shading into every vertex
        if len(tri):
            ao = kit.lighten(p / M, n, tri, ao, reach=2.4 if ground else 0.8, ground=ground, rays=36 if fine else 16, floor=0.34)
        # Extra ground-contact wear darkening on standing models
        if ground and len(p):
            y_m = p[:, 1] / M
            ao *= 0.78 + 0.22 * np.clip(y_m * 3.0, 0.0, 1.0)
        out.append(kit.Ready((p.astype(np.float32), n.astype(np.float32), m.astype(np.int16),
                              np.clip(ao, 0.0, 1.0).astype(np.float32), uv.astype(np.float64), tri.astype(np.int32))))
    return out


def encode_model(name):
    """-> ([(v, ix, scale), (v_far, ix_far, scale)], lo_m, hi_m, mesh_flags)"""
    lods = build_lods(name)
    scale = max(1 / 16.0, max(float(np.abs(r.data[0]).max()) for r in lods) / 32000.0)
    encoded = [r.finish(scale) for r in lods]
    pts = np.concatenate([v['p'].astype(float) * sc for v, _, sc in encoded])
    lo, hi = pts.min(0) / M, pts.max(0) / M
    flags = POSTER_FLAG if name in TILT_MODELS else 0
    return encoded, lo, hi, flags


if __name__ == '__main__':
    assert len(NAMES) == 12
    for n in NAMES:
        enc, lo, hi, fl = encode_model(n)
        t0, t1 = len(enc[0][1]) // 3, len(enc[1][1]) // 3
        print(f'{n:22s}: fine={t0:4d} tri, far={t1:4d} tri, size=({hi[0]-lo[0]:.2f} x {hi[1]-lo[1]:.2f} x {hi[2]-lo[2]:.2f} m) flags={hex(fl)}')
