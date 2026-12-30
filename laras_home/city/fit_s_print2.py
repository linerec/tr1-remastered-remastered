"""run.py fit_s_print2 OLD NEW [ROOT]
Round 5: printed things (date-bound posters, torn remnants, notice boards, hoardings,
enamel signs, A-boards, bus route panels, price cards) and small 1997 English street clutter.
Idempotent from m9 (or after ground2/gables2/objects2). Never writes into OLD or hard links.
"""
from collections import Counter, defaultdict
import json
import math
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

import numpy as np
from PIL import Image
from scipy.spatial import cKDTree
import shapely as sh

import bodies
import facade
from kit import M, rgb
from mesh import MAT, VERTEX
import print2_models as pm

THING = np.dtype([('p', '3f4'), ('yaw', 'u2'), ('scale', 'u2'), ('mesh', 'u2'), ('flags', 'u2'),
                  ('tint', 'u4'), ('seed', 'u4'), ('far', 'f4')])
CHNK = np.dtype([('c', '3f4'), ('r', 'f4'), ('mesh', 'u4'), ('things', '2u4'),
                 ('low', 'f4'), ('high', 'f4'), ('cells', '2u4'), ('pad', 'u4')])
MESH = np.dtype([('c', '3f4'), ('r', 'f4'), ('scale', 'f4'), ('base', 'u4'), ('first', '3u4'),
                 ('count', '3u4'), ('near', '3f4'), ('flags', 'u4')])
FACADE = np.dtype([('o', '3f4'), ('along', '2f4'), ('cell', '2f4'), ('cols', 'u2'), ('rows', 'u2'),
                   ('grid', 'u4'), ('mats', '4u1'), ('wall', 'u4'), ('trim', 'u4'), ('paint', 'u4'),
                   ('frame', 'u4'), ('seed', 'u4'), ('chunk', 'u4')])
LANE = np.dtype([('first', 'u4'), ('data', 'V32'), ('count', 'u2'), ('rest', 'V26')])
POINT = np.dtype([('x', 'f4'), ('z', 'f4'), ('yaw', 'f4')])
WAY = np.dtype([('ends', '2u2'), ('first', 'u4'), ('length', 'f4'), ('count', 'u2'), ('crossing', 'i2'), ('rest', 'V4')])
STEP = np.dtype([('x', 'u2'), ('z', 'u2'), ('sides', '2u2')])
PLACE = np.dtype([('x', 'f4'), ('z', 'f4'), ('s', 'f4'), ('d', 'f4'), ('yaw', 'u2'), ('room', 'u2'),
                  ('way', 'u2'), ('link', 'i2'), ('kind', 'u1'), ('zone', 'u1'), ('pad', 'u2')])

WHEN = 0x2000
TEXCONV = os.environ.get('TEXCONV') or os.path.expanduser(r'~\tools\texconv\texconv.exe')
FORBIDDEN = {'panel_bus_timetable', 'poster_night_bus', 'map_town_visitors'}

SIGNS_TEXT = (
    "Harcourt & Sons|The Copper Kettle|Pennington Bakers|A. Whitlock Butcher|Mere Records|Kingsmere Savings Bank|Star of Bengal|Fairweather Travel\n"
    "The Three Herons|Mariners' Arms|Trimble & Co. Tailors|Marlowe Books|Lantern Chinese Kitchen|Saddler's Yard|Quayside Chandlery|Nell's Cafe\n"
    "Bright's Pharmacy|Dunmore Jewellers|The Crossed Keys|Hobb's Hardware|Regal Shoes|Amber Dry Cleaners|Fenwicke's|The Anchor\n"
    "Papworth Pianos|Corner Greengrocer|Golden Fry|Swift Repairs|Bellamy Antiques|Wren Florist|Tolliver's Toys|Minster Tea Rooms\n"
    "Kowalski & Daughter|Le Petit Four|Haddon Opticians|The Mitre|Victory Video|Bakhshi Textiles|Rosetti Ices|Mapstone Maps\n"
    "The Old Dock|Fernley Dairy|Cutler & Webb|Moon & Sixpence|Portside Radio|Seven Stars|Linden Studio|Gallery on the Walls\n"
    "Hartwell Insurance|Kemp Estate Agents|The Weaver|Nightingale Knits|Tandem Cycles|Oxley Tobacconist|Blue Door Bistro|Northfield Stores\n"
    "Sovereign Cinema|Aldhelm Press|Pike & Perch|Cobbler's Last|Tide Tables|The Ferryman|Ballantyne|Lost Property"
)
SIGN_NAMES = [t for line in SIGNS_TEXT.split('\n') for t in line.split('|')]


def day_of(month, day):
    before = (0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334)
    return before[max(1, min(12, month)) - 1] + day - 1


def when_range(first, last, h0=0, h1=0, phys=False):
    """Bit-31 day-of-year range for city_nods.cpp."""
    return (1 << 31) | (first & 511) | ((last & 511) << 9) | ((h0 & 31) << 18) | ((h1 & 31) << 23) | ((1 << 28) if phys else 0)


def when_hours(h0, h1, phys=True):
    """Standard nods.py hour-of-day mask (morning bundles)."""
    return (h0 & 31) | ((h1 & 31) << 5) | ((1 << 24) if phys else 0)


def gl_hash(x):
    x = np.uint32(x)
    x ^= x >> np.uint32(16)
    x = np.uint32((int(x) * 0x7feb352d) & 0xffffffff)
    x ^= x >> np.uint32(15)
    x = np.uint32((int(x) * 0x846ca68b) & 0xffffffff)
    return int(x ^ (x >> np.uint32(16)))


def yaw_from_normal(nx, nz):
    """Thing.yaw whose local +z faces (nx, nz)."""
    return int(round(math.atan2(nx, -nz) * 32768.0 / math.pi)) & 65535


def frame(yaw):
    a = np.asarray(yaw, float) * (math.pi / 32768.0)
    u = np.stack((np.cos(a), np.sin(a)), -1)
    v = np.stack((u[..., 1], -u[..., 0]), -1)
    return u, v


def corners(p, u, v, bounds):
    x0, z0, x1, z1 = bounds.T[:, :, None]
    return p[:, None] + np.stack((u * x0 + v * z0, u * x1 + v * z0, u * x1 + v * z1, u * x0 + v * z1), 1)


def pack_tint(layer, cell, cols, rows, wear):
    """Pack atlas reference into Thing.tint (matches city_shaders.h)."""
    return (int(layer) & 255) | ((int(cell) & 255) << 8) | ((int(cols) & 15) << 16) | ((int(rows) & 15) << 20) | ((int(wear) & 255) << 24)


# ------------------------------------------------------------------------------------------------ Atlas definition
# Each entry: (key, src_group, stem)
# Groups: 'pic' -> job_s_pic_print/art, 'cx' -> job_s_cx_print/art, 'cx2' -> job_s_cx_print2/art
PORTRAIT_PAGES = [
    # Page 0: May-June dated events (active / recently torn on May 14)
    [('pic:circus', 'pic', 'poster_circus_acrobats'),
     ('pic:jumble', 'pic', 'poster_jumble_sale'),
     ('cx:blood_jun', 'cx', 'poster_blood_donors'),
     ('cx:swim_jun', 'cx', 'poster_swimming_gala'),
     ('cx:rave_jun', 'cx', 'poster_rave_flyer'),
     ('cx:bypass_may', 'cx', 'poster_bypass_protest')],
    # Page 1: Spring & Summer dated events
    [('cx:record_apr', 'cx', 'poster_record_fair'),
     ('pic:carnival', 'pic', 'poster_town_carnival'),
     ('cx:road_carnival', 'cx', 'notice_road_closed_carnival'),
     ('pic:regatta', 'pic', 'poster_harbour_regatta'),
     ('pic:brass', 'pic', 'poster_brass_band_pier'),
     ('pic:classes', 'pic', 'poster_evening_classes')],
    # Page 2: Autumn dated events (active Sep-Nov)
    [('pic:amateur', 'pic', 'poster_amateur_dramatics'),
     ('pic:blood_oct', 'pic', 'poster_blood_donors'),
     ('pic:rave_oct', 'pic', 'poster_rave_flyer'),
     ('pic:swim_oct', 'pic', 'poster_swimming_gala'),
     ('pic:bonfire', 'pic', 'poster_bonfire_night'),
     ('pic:record_nov', 'pic', 'poster_record_fair')],
    # Page 3: Late-Autumn & Winter dated events + planning notices
    [('pic:bypass_nov', 'pic', 'poster_bypass_protest'),
     ('pic:panto_aladdin', 'pic', 'poster_pantomime'),
     ('cx:panto_cindy', 'cx', 'poster_pantomime'),
     ('pic:plan_oct', 'pic', 'notice_planning'),
     ('cx:plan_jun', 'cx', 'notice_planning'),
     ('pic:darts_win', 'pic', 'poster_darts_league')],
    # Page 4: Undated community flyers & seasonal tours
    [('pic:lost_cat', 'pic', 'poster_lost_cat'),
     ('cx:lost_cat', 'cx', 'poster_lost_cat'),
     ('pic:missing_glove', 'pic', 'poster_missing_glove'),
     ('cx:darts', 'cx', 'poster_darts_league'),
     ('pic:coach', 'pic', 'poster_coach_tours'),
     ('cx:coach', 'cx', 'poster_coach_tours')],
    # Page 5: Commercial ads A
    [('pic:cola', 'pic', 'poster_soft_drink'),
     ('cx:fizz', 'cx', 'poster_soft_drink'),
     ('pic:tea_mere', 'pic', 'poster_tea_brand'),
     ('cx:tea_quay', 'cx', 'poster_tea_brand'),
     ('pic:gleam', 'pic', 'poster_washing_powder'),
     ('cx:briskwash', 'cx', 'poster_washing_powder')],
    # Page 6: Commercial ads B & seasonal boards
    [('pic:wallpaper_aut', 'pic', 'poster_wallpaper_sale'),
     ('cx:wallpaper', 'cx', 'poster_wallpaper_sale'),
     ('pic:ices_board', 'pic', 'poster_ice_lolly_board'),
     ('cx:ices_board', 'cx', 'poster_ice_lolly_board'),
     ('pic:postcards', 'pic', 'poster_postcard_rack'),
     ('cx:postcards', 'cx', 'poster_postcard_rack')],
    # Page 7: Official notices A
    [('pic:bill_posters', 'pic', 'notice_bill_posters'),
     ('cx:bill_posters', 'cx', 'notice_bill_posters'),
     ('pic:no_parking', 'pic', 'notice_no_parking'),
     ('cx:no_parking', 'cx', 'notice_no_parking'),
     ('pic:polite', 'pic', 'notice_polite'),
     ('cx:polite', 'cx', 'notice_polite')],
    # Page 8: Official notices B & heritage enamel signs
    [('cx:wet_paint', 'cx', 'notice_wet_paint'),
     ('cx:beware_dog', 'cx', 'notice_beware_dog'),
     ('cx:enamel_ices', 'cx', 'enamel_ices'),
     ('cx:enamel_tea', 'cx', 'enamel_tea_rooms'),
     ('cx:enamel_tobacco', 'cx', 'enamel_tobacco'),
     ('cx:enamel_rail', 'cx', 'enamel_railway_parcels')],
    # Page 9: Bus timetables & last bus (cx_print2)
    [('cx2:bus_4', 'cx2', 'panel_bus_4'),
     ('cx2:bus_11', 'cx2', 'panel_bus_11'),
     ('cx2:bus_27', 'cx2', 'panel_bus_27'),
     ('cx2:bus_36', 'cx2', 'panel_bus_36'),
     ('cx2:last_bus', 'cx2', 'poster_last_bus'),
     ('cx2:last_bus_b', 'cx2', 'poster_last_bus')],
    # Page 10: Pavement A-boards (cafe, pub, Courier bills)
    [('cx:cafe_chalk', 'cx', 'board_cafe_menu_chalk'),
     ('cx:pub_chalk', 'cx', 'board_pub_quiz_chalk'),
     ('cx:bill_gulls', 'cx', 'bill_council_seagulls'),
     ('cx:bill_bingo', 'cx', 'bill_pier_bingo_shock'),
     ('cx:bill_clock', 'cx', 'bill_town_hall_clock'),
     ('pic:ices_board_b', 'pic', 'poster_ice_lolly_board')],
]

# Dated windows: key -> (full_first, full_last, torn_first, torn_last) using day_of(m, d)
# None for torn_first means seasonal commercial/notice removed cleanly (no torn rest)
DATES = {
    'pic:circus':       (day_of(4, 18), day_of(5, 18), day_of(5, 19), day_of(7, 5)),
    'pic:jumble':       (day_of(5, 10), day_of(6, 14), day_of(6, 15), day_of(7, 30)),
    'cx:blood_jun':     (day_of(5, 10), day_of(6, 12), day_of(6, 13), day_of(7, 28)),
    'cx:swim_jun':      (day_of(5, 10), day_of(6, 14), day_of(6, 15), day_of(7, 30)),
    'cx:rave_jun':      (day_of(5, 12), day_of(6, 14), day_of(6, 15), day_of(7, 30)),
    'cx:plan_jun':      (day_of(5, 12), day_of(6, 16), day_of(6, 17), day_of(7, 25)),
    'cx:bypass_may':    (day_of(4, 9),  day_of(5, 7),  day_of(5, 8),  day_of(6, 25)),
    'cx:record_apr':    (day_of(3, 9),  day_of(4, 6),  day_of(4, 7),  day_of(5, 28)),
    'pic:carnival':     (day_of(6, 18), day_of(7, 19), day_of(7, 20), day_of(9, 5)),
    'cx:road_carnival': (day_of(6, 25), day_of(7, 19), day_of(7, 20), day_of(8, 10)),
    'pic:regatta':      (day_of(7, 3),  day_of(8, 2),  day_of(8, 3),  day_of(9, 20)),
    'pic:brass':        (day_of(7, 12), day_of(8, 10), day_of(8, 11), day_of(9, 25)),
    'pic:classes':      (day_of(8, 10), day_of(9, 9),  day_of(9, 10), day_of(10, 28)),
    'pic:amateur':      (day_of(9, 15), day_of(10, 18), day_of(10, 19), day_of(12, 2)),
    'pic:blood_oct':    (day_of(9, 16), day_of(10, 16), day_of(10, 17), day_of(11, 30)),
    'pic:rave_oct':     (day_of(9, 18), day_of(10, 18), day_of(10, 19), day_of(12, 2)),
    'pic:swim_oct':     (day_of(9, 18), day_of(10, 25), day_of(10, 26), day_of(12, 5)),
    'pic:plan_oct':     (day_of(10, 4), day_of(10, 25), day_of(10, 26), day_of(11, 20)),
    'pic:bonfire':      (day_of(10, 6), day_of(11, 5), day_of(11, 6), day_of(12, 22)),
    'pic:record_nov':   (day_of(10, 10), day_of(11, 9), day_of(11, 10), day_of(12, 24)),
    'pic:bypass_nov':   (day_of(10, 13), day_of(11, 12), day_of(11, 13), day_of(12, 25)),
    'pic:panto_aladdin': (day_of(11, 14), day_of(1, 3), day_of(1, 4), day_of(2, 20)),
    'cx:panto_cindy':   (day_of(11, 20), day_of(12, 30), day_of(12, 31), day_of(2, 15)),
    'pic:darts_win':    (day_of(9, 1),  day_of(3, 31), day_of(4, 1),  day_of(5, 20)),
    'pic:wallpaper_aut': (day_of(9, 1), day_of(11, 30), day_of(12, 1), day_of(1, 15)),
    'pic:coach':        (day_of(3, 15), day_of(10, 15), None, None),
    'cx:coach':         (day_of(3, 15), day_of(10, 15), None, None),
    'pic:ices_board':   (day_of(4, 1),  day_of(9, 30), None, None),
    'cx:ices_board':    (day_of(4, 1),  day_of(9, 30), None, None),
    'pic:ices_board_b': (day_of(4, 1),  day_of(9, 30), None, None),
}

ENAMEL_KEYS = {'cx:enamel_ices', 'cx:enamel_tea', 'cx:enamel_tobacco', 'cx:enamel_rail'}


def _art_path(root, grp, stem):
    assert stem not in FORBIDDEN, f'forbidden artwork {stem}'
    sub = {'pic': 'job_s_pic_print/art', 'cx': 'job_s_cx_print/art', 'cx2': 'job_s_cx_print2/art'}[grp]
    p = root / sub / f'{stem}.png'
    if not p.exists():
        raise FileNotFoundError(p)
    return p


def _encode_bc7(images, tmp_dir, srgb=True):
    """Encode PIL RGBA images to BC7 mip chains using a workspace-local temp dir."""
    tmp_dir.mkdir(parents=True, exist_ok=True)
    try:
        paths = []
        for i, im in enumerate(images):
            p = tmp_dir / f'p_{i}.png'
            im.convert('RGBA').save(p)
            paths.append(str(p))
        cmd = [str(TEXCONV), '-nologo', '-y', '-f', 'BC7_UNORM_SRGB' if srgb else 'BC7_UNORM',
               '-m', '0', '-dx10', '-o', str(tmp_dir), '-sepalpha']
        if srgb:
            cmd.append('-srgb')
        subprocess.run(cmd + paths, check=True, capture_output=True)
        out = []
        for i, im in enumerate(images):
            raw = (tmp_dir / f'p_{i}.dds').read_bytes()
            assert raw[84:88] == b'DX10'
            at, w, h, mips = 148, im.width, im.height, []
            while True:
                n = max(1, (w + 3) // 4) * max(1, (h + 3) // 4) * 16
                mips.append(raw[at:at + n])
                at += n
                if w == 1 and h == 1:
                    break
                w, h = max(1, w // 2), max(1, h // 2)
            out.append(mips)
        return out
    finally:
        shutil.rmtree(tmp_dir, ignore_errors=True)


def _paste_with_gutter(sheet, src, x0, y0, cw, ch, pad=6):
    """Resize src into (cw - 2*pad, ch - 2*pad) and pad edges to eliminate mip bleed."""
    inner = np.asarray(src.convert('RGBA').resize((cw - 2 * pad, ch - 2 * pad), Image.LANCZOS))
    padded = np.pad(inner, ((pad, pad), (pad, pad), (0, 0)), mode='edge')
    sheet.paste(Image.fromarray(padded, 'RGBA'), (x0, y0))


def build_street_tex(old_path, new_path, root, work_tmp):
    """Append 13 new 1024x1024 BC7 layers to street.tex and return atlas lookup dict."""
    raw = old_path.read_bytes()
    h = list(struct.unpack_from('<8I', raw))
    magic, side, old_layers, mask_layers, mips = h[:5]
    if (magic, side, mask_layers, mips) != (0x54525453, 1024, 2, 11):
        raise ValueError(f'unexpected street.tex header {h}')
    base = old_layers
    atlas = {}  # key -> (layer, cell, cols, rows)
    pages = []
    # 11 portrait 3x2 sheets
    cw_list = [341, 342, 341]
    cx_list = [0, 341, 683]
    for pi, entries in enumerate(PORTRAIT_PAGES):
        sheet = Image.new('RGBA', (1024, 1024), (180, 174, 160, 255))
        for ci, (key, grp, stem) in enumerate(entries):
            col, row = ci % 3, ci // 3
            with Image.open(_art_path(root, grp, stem)) as im:
                _paste_with_gutter(sheet, im, cx_list[col], row * 512, cw_list[col], 512, pad=7)
            atlas[key] = (base + pi, ci, 3, 2)
        pages.append(sheet)
    # Page 11: square estate boards (2x2)
    sq_sheet = Image.new('RGBA', (1024, 1024), (220, 218, 210, 255))
    sq_entries = [
        ('cx:for_sale', 'cx', 'board_for_sale'),
        ('cx:to_let', 'cx', 'board_to_let'),
        ('cx:for_sale_b', 'cx', 'board_for_sale'),
        ('cx:to_let_b', 'cx', 'board_to_let'),
    ]
    for ci, (key, grp, stem) in enumerate(sq_entries):
        col, row = ci % 2, ci // 2
        with Image.open(_art_path(root, grp, stem)) as im:
            _paste_with_gutter(sq_sheet, im, col * 512, row * 512, 512, 512, pad=8)
        atlas[key] = (base + 11, ci, 2, 2)
    pages.append(sq_sheet)
    # Page 12: market price cards (4x6 native sheet)
    with Image.open(_art_path(root, 'cx', 'sheet_market_price_cards')) as im:
        card_sheet = im.convert('RGBA').resize((1024, 1024), Image.LANCZOS)
    pages.append(card_sheet)
    for ci in range(24):
        atlas[f'price:{ci}'] = (base + 12, ci, 4, 6)

    encoded = _encode_bc7(pages, work_tmp / '_enc_street', srgb=True)
    new_layers = old_layers + len(pages)
    assert new_layers <= 192, f'too many street.tex layers: {new_layers}'
    h[2] = new_layers
    tmp = new_path.with_suffix('.tex.new')
    with tmp.open('wb') as f:
        f.write(struct.pack('<8I', *h))
        at = 32
        for level in range(mips):
            sz = len(encoded[0][level])
            f.write(raw[at:at + old_layers * sz])
            at += old_layers * sz
            for enc in encoded:
                f.write(enc[level])
        f.write(raw[at:])
    added = tmp.stat().st_size - len(raw)
    assert 0 < added < 24_000_000, f'street.tex grew by {added} bytes (> 24 MB)'
    os.replace(tmp, new_path)
    print(f'street.tex: {old_layers} -> {new_layers} layers (+{added/1e6:.2f} MB)', flush=True)
    return atlas


def refresh_city_tex_posters(old_path, new_path, root, work_tmp):
    """Replace tPosters in-place in city.tex (0 bytes growth) using valid undated/commercial 1997 art."""
    raw = old_path.read_bytes()
    h = list(struct.unpack_from('<8I', raw))
    if h[0] != 0x58455454 or h[1] != 1024:
        raise ValueError('unexpected city.tex')
    pw, ph = h[6], h[7]
    if (pw, ph) != (2048, 1536):
        return
    cw, ch = 256, 384
    sheet = Image.new('RGBA', (pw, ph), (60, 56, 50, 255))
    # 32 cells: 0..15 shelters/billboards, 16..31 bus flanks. Only undated / broad-season valid prints (no forbidden files).
    picks = [
        ('pic', 'poster_soft_drink'), ('pic', 'poster_tea_brand'), ('pic', 'poster_washing_powder'),
        ('pic', 'poster_coach_tours'), ('cx', 'poster_wallpaper_sale'), ('pic', 'poster_postcard_rack'),
        ('cx', 'poster_soft_drink'), ('cx', 'poster_tea_brand'), ('cx', 'poster_washing_powder'),
        ('cx', 'poster_coach_tours'), ('pic', 'poster_ice_lolly_board'), ('cx2', 'poster_last_bus'),
        ('cx', 'enamel_tea_rooms'), ('cx', 'enamel_ices'), ('cx', 'poster_postcard_rack'), ('cx', 'poster_darts_league'),
    ]
    for i in range(32):
        grp, stem = picks[i % len(picks)]
        with Image.open(_art_path(root, grp, stem)) as im:
            cell = im.convert('RGBA').resize((cw, ch), Image.LANCZOS)
        sheet.paste(cell, ((i % 8) * cw, (i // 8) * ch))
    enc = _encode_bc7([sheet], work_tmp / '_enc_city', srgb=True)[0]
    page = b''.join(q for m, q in enumerate(enc) if (pw >> m) >= 4 and (ph >> m) >= 4)
    n, mips = h[2], h[3]
    arr_bytes = sum(max(1, ((h[1] >> m) + 3) // 4) ** 2 * 16 * n for m in range(mips)) * 2
    nsign = sum(max(1, ((h[4] >> m) + 3) // 4) * max(1, ((h[5] >> m) + 3) // 4) * 16
                for m in range(16) if (h[4] >> m) >= 4 and (h[5] >> m) >= 4)
    start = 32 + arr_bytes + nsign
    assert start + len(page) <= len(raw)
    tmp = new_path.with_suffix('.tex.new')
    with tmp.open('wb') as f:
        f.write(raw[:start])
        f.write(page)
        f.write(raw[start + len(page):])
    os.replace(tmp, new_path)
    print(f'city.tex: refreshed tPosters in-place (0 bytes growth)', flush=True)


# ------------------------------------------------------------------------------------------------ TRC I/O & Geometry
def load_trc(path):
    with path.open('rb') as f:
        magic, *head = struct.unpack('<8s6I', f.read(32))
        if magic != b'TRCITY01':
            raise ValueError(path)
        order, sec = [], {}
        for tag, size, at, n in struct.iter_unpack('<4sIQQ', f.read(head[0] * 24)):
            order.append((tag, size))
            sec[tag] = np.memmap(path, dtype='u1', mode='r', offset=at, shape=n) if n else b''
    sec[b'PNAM'] = bytes(sec[b'PNAM'])
    return head, order, sec


def save_trc(path, head, order, sec):
    pos = 32 + 24 * len(order)
    entries = []
    for tag, size in order:
        pos = (pos + 15) & ~15
        n = len(sec[tag])
        entries.append((tag, size, pos, n))
        pos += n
    tmp = path.with_suffix('.trc.new')
    with tmp.open('wb') as f:
        f.write(struct.pack('<8s6I', b'TRCITY01', *head))
        for e in entries:
            f.write(struct.pack('<4sIQQ', *e))
        for tag, _, at, _ in entries:
            f.write(bytes(at - f.tell()))
            f.write(sec[tag])
    os.replace(tmp, path)


def register_models(head, sec):
    """Append the 12 new print2 kit models to MESH, VERT, INDX, PNAM, BODY, PART; shift CHNK.mesh."""
    start = head[4]
    rows = np.zeros(len(pm.NAMES), MESH)
    vert_parts = [bytes(sec[b'VERT'])]
    indx_parts = [bytes(sec[b'INDX'])]
    nv = len(vert_parts[0]) // 16
    ni = len(indx_parts[0]) // 4
    info = {}  # name -> (mesh_idx, lo_m, hi_m, far_units)
    body_table = {}
    for j, name in enumerate(pm.NAMES):
        lods, lo, hi, mflags = pm.encode_model(name)
        row = rows[j]
        row['base'] = base = nv
        scale = lods[0][2]
        for lod, (v, t, _) in enumerate(lods):
            row['first'][lod], row['count'][lod] = ni, len(t)
            vert_parts.append(v.tobytes())
            indx_parts.append((t + np.uint32(nv - base)).astype('<u4').tobytes())
            nv += len(v)
            ni += len(t)
        row['first'][2], row['count'][2] = row['first'][1], row['count'][1]
        r_m = float(np.linalg.norm(hi - lo) * 0.5)
        row['c'] = (lo + hi) * 0.5 * M
        row['r'] = max(20.0, r_m * M)
        row['scale'] = scale
        row['flags'] = mflags
        near_m = 22.0 if name in ('print2_notice_board', 'print2_hoarding', 'print2_cable_cab') else 16.0
        far_m = 82.0 if name in ('print2_notice_board', 'print2_hoarding', 'print2_cable_cab', 'print2_board_sq') else 56.0
        if name == 'print2_price_card':
            near_m, far_m = 10.0, 28.0
        row['near'] = (near_m * M, far_m * M, 0.0)
        info[name] = (start + j, lo, hi, far_m * M)
        if name in pm.WALL_MODELS:
            body_table[name] = None
        else:
            b_lo = np.maximum(lo, [-2.0, 0.0, -2.0]) * M
            b_hi = hi * M
            body_table[name] = bodies.fixed(pm.MATTER[name], bodies.box(*b_lo, *b_hi))
    bodies.TABLE.update(body_table)
    try:
        shapes, parts = bodies.tables(body_table)
    finally:
        for name in body_table:
            del bodies.TABLE[name]
    shapes['first'] += len(sec[b'PART']) // bodies.PART.itemsize
    sec[b'BODY'] = bytes(sec[b'BODY']) + shapes.tobytes()
    sec[b'PART'] = bytes(sec[b'PART']) + parts.tobytes()
    sec[b'VERT'] = b''.join(vert_parts)
    sec[b'INDX'] = b''.join(indx_parts)
    mesh = np.frombuffer(sec[b'MESH'], MESH)
    sec[b'MESH'] = np.concatenate((mesh[:start], rows, mesh[start:])).tobytes()
    sec[b'PNAM'] = bytes(sec[b'PNAM']) + b''.join((n + '\0').encode() for n in pm.NAMES)
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    chunks['mesh'] += len(rows)
    sec[b'CHNK'] = chunks.tobytes()
    head[4] += len(rows)
    assert head[4] - head[3] == len(sec[b'BODY']) // bodies.BODY.itemsize
    print(f'Registered {len(pm.NAMES)} kit models (mesh {start}..{head[4]-1})', flush=True)
    return info


# ------------------------------------------------------------------------------------------------ World query & Deck
def heights(s, xy):
    g = np.frombuffer(s[b'HGHT'], '<i2').reshape(1025, 1025)
    xy = np.asarray(xy, float).reshape(-1, 2)
    i, j = np.clip(xy // 512, 0, 1023).astype(int).T
    a, b = (xy / 512.0).T - [i, j]
    return ((1 - a) * g[i, j] + a * g[i + 1, j]) * (1 - b) + ((1 - a) * g[i, j + 1] + a * g[i + 1, j + 1]) * b


def surface(s, xy):
    xy = np.asarray(xy, float).reshape(-1, 2)
    i, j = np.clip(xy // 256, 0, 2047).astype(int).T
    return np.frombuffer(s[b'SURF'], 'u1').reshape(2048, 2048)[i, j]


def segments(rows, points, scale=1.0):
    use = rows['count'] > 1
    rows = rows[use]
    which = np.repeat(np.arange(len(rows)), rows['count'] - 1)
    starts = rows['first'].astype(int) - np.r_[0, np.cumsum(rows['count'].astype(int) - 1)[:-1]]
    j = starts[which] + np.arange(len(which))
    xy = np.column_stack((points['x'], points['z'])).astype(float) * scale
    return sh.linestrings(np.stack((xy[j], xy[j + 1]), 1)), rows[which]


class World:
    def __init__(self, head, sec, new_info):
        self.head = head
        self.s = sec
        self.names = sec[b'PNAM'].decode().rstrip('\0').split('\0')
        self.kind = np.array([n.split('.')[0] for n in self.names])
        self.mesh = np.frombuffer(sec[b'MESH'], MESH)
        self.vert = np.frombuffer(sec[b'VERT'], VERTEX)
        self.indx = np.frombuffer(sec[b'INDX'], '<u4')
        self.chunks = np.frombuffer(sec[b'CHNK'], CHNK)
        self.orig = np.frombuffer(sec[b'THNG'], THING).copy()
        self.new_info = new_info

        # Compute exact prop mesh bounds (lo_x, lo_y, lo_z, hi_x, hi_y, hi_z, fx0, fz0, fx1, fz1) in level units
        self.bounds = np.zeros((head[4], 10))
        for i, m in enumerate(self.mesh[:head[4]]):
            ids = self.indx[m['first'][0]:][:m['count'][0]]
            if not len(ids):
                continue
            p = self.vert['p'][ids + m['base']].astype(float) * float(m['scale'])
            lo, hi = p.min(0), p.max(0)
            foot = p[p[:, 1] <= lo[1] + min(880, max(25, (hi[1] - lo[1]) * 0.95))][:, [0, 2]]
            self.bounds[i] = np.r_[lo, hi, foot.min(0), foot.max(0)]

        # Reusable existing prop lookup (by base name -> mesh idx)
        self.existing = {}
        for i, n in enumerate(self.names):
            k = n.split('.')[0]
            self.existing.setdefault(n, head[3] + i)
            self.existing.setdefault(k, head[3] + i)

        # Roads, walkways, crossings, bus stops
        self.lane, _ = segments(np.frombuffer(sec[b'TLAN'], LANE), np.frombuffer(sec[b'TPNT'], POINT))
        self.walk, way = segments(np.frombuffer(sec[b'WWAY'], WAY), np.frombuffer(sec[b'WPNT'], STEP), 8.0)
        self.cross = self.walk[way['crossing'] >= 0]
        self.lane_tree = sh.STRtree(self.lane)
        self.walk_tree = sh.STRtree(self.walk)
        self.cross_tree = sh.STRtree(self.cross)
        tstp = np.frombuffer(sec[b'TSTP'], '<f4').reshape(-1, 5)
        self.bus_xy = tstp[:, :2].astype(float)
        self.bus_tree = sh.STRtree(sh.points(self.bus_xy))

        # Building prisms
        pr = np.frombuffer(sec[b'PRSM'], [('first', '<u4'), ('count', '<u4'), ('lo', '<f4'), ('hi', '<f4')])
        ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1, 2)
        self.pr = pr
        ids = np.repeat(np.arange(len(pr)), pr['count'])
        start = pr['first'].astype(int) - np.r_[0, np.cumsum(pr['count'])[:-1]].astype(int)
        self.walls = sh.polygons(sh.linearrings(ring[start[ids] + np.arange(len(ids))], indices=ids))
        self.wall_tree = sh.STRtree(self.walls)

        # Doors & shop zones from FACD
        self.facd = np.frombuffer(sec[b'FACD'], FACADE)
        self.grid = np.frombuffer(sec[b'GRID'], '<u2')
        f = self.facd
        f_ids = np.repeat(np.arange(len(f)), f['cols'])
        j = np.arange(len(f_ids)) - np.repeat(np.r_[0, np.cumsum(f['cols'])[:-1]], f['cols']).astype(int)
        mod = self.grid[f['grid'][f_ids] + j]
        door_mods = [i for i, n in enumerate(facade.NAMES) if 'door' in n or n in ('garage', 'service', 'arcade')]
        door_mask = np.isin(mod, door_mods)
        shop_mask = np.isin(mod[door_mask], [i for i, n in enumerate(facade.NAMES) if 'shop' in n])
        fr = f[f_ids[door_mask]]
        u = fr['along'].astype(float)
        v = u[:, ::-1] * [1, -1]
        p_d = fr['o'][:, [0, 2]] + u * ((j[door_mask] + 0.5 + shop_mask * (0.5 - 281.0 / 2048.0)) * fr['cell'][:, 0])[:, None]
        # Generous door clearance box: +-0.75 m wide, 1.40 m outward
        self.door_polys = sh.polygons(corners(p_d, u, v, np.tile([-0.75 * M, -0.05 * M, 0.75 * M, 1.40 * M], (len(p_d), 1))))
        self.door_tree = sh.STRtree(self.door_polys)

        # Existing live ground-level THNG footprints for collision avoidance
        live = (self.orig['far'] > 0) & (self.orig['mesh'] >= head[3]) & (self.orig['mesh'] < head[4])
        t = self.orig[live]
        xy = t['p'][:, [0, 2]].astype(float)
        land = heights(sec, xy)
        b = self.bounds[t['mesh']] * (t['scale'][:, None] / 4096.0)
        lo = t['p'][:, 1] + b[:, 1]
        hi = t['p'][:, 1] + b[:, 4]
        # Keep only things near pedestrian height (skip roofs, high wires, ground-flush 2cm plates)
        solid = (lo < land + 2.4 * M) & (hi > land + 0.06 * M) & (np.maximum(b[:, 8] - b[:, 6], b[:, 9] - b[:, 7]) < 14.0 * M)
        tu, tv = frame(t['yaw'][solid])
        self.solid_polys = sh.polygons(corners(xy[solid], tu, tv, b[solid, 6:]))
        self.solid_lo = lo[solid]
        self.solid_hi = hi[solid]
        self.solid_tree = sh.STRtree(self.solid_polys)

        # Kerb edge segments from chunk meshes (for crisp drain gullies & kerbside clutter!)
        self.kerbs = self._extract_kerbs()
        # Per-chunk floor triangle caches (lazy built per chunk for exact deck height!)
        self._deck_cache = {}
        self._floor_mats = np.array([MAT[m] for m in (
            'asphalt', 'asphalt_old', 'paving', 'cobbles', 'setts', 'kerb',
            'yorkstone', 'concrete', 'granite', 'grass', 'gravel', 'soil')])

        # Dynamic placement tracking
        self.placed_ground = []     # (poly, lo, hi)
        self.placed_cells = defaultdict(list)  # spatial hash (4m) -> indices into placed_ground
        self.placed_posters = []    # (pos3d, normal3d, w, h, key, d_first, d_last)
        self.poster_by_key = defaultdict(list)  # key -> list of (x, z)
        self.adds = []              # list of THING tuples
        self.manifest = []          # list of dicts for check_print2.py

    def _extract_kerbs(self):
        kerb_mat = MAT['kerb']
        out = []
        for chunk in self.chunks:
            r = self.mesh[chunk['mesh']]
            tri = self.indx[r['first'][0]:][:r['count'][0]].reshape(-1, 3) + r['base']
            v0 = self.vert[tri[:, 0]]
            # Vertical kerb face triangles (n.y == 0)
            sel = (v0['m'] == kerb_mat) & (v0['n'][:, 1] == 0)
            if not np.any(sel):
                continue
            pts = self.vert['p'][tri[sel]].astype(float) * float(r['scale']) + [chunk['c'][0], self.head[5], chunk['c'][2]]
            ns = v0['n'][sel][:, [0, 2]].astype(float) / 127.0
            for p, n in zip(pts, ns):
                nl = math.hypot(n[0], n[1])
                if nl < 0.5:
                    continue
                n = n / nl
                ends = np.unique(np.round(p[:, [0, 2]], 1), axis=0)
                if len(ends) == 2 and np.linalg.norm(ends[0] - ends[1]) > 0.45 * M:
                    mid = (ends[0] + ends[1]) * 0.5
                    out.append((mid, n, float(p[:, 1].min())))
        return out

    def deck_y(self, xy):
        """Exact rendered ground height & material at points xy (N x 2)."""
        xy = np.asarray(xy, float).reshape(-1, 2)
        out_y = heights(self.s, xy)
        out_m = np.full(len(xy), -1, int)
        cells = np.clip((xy // 32768).astype(int), 0, 15) @ [16, 1]
        for c in np.unique(cells):
            ids = np.flatnonzero(cells == c)
            cache = self._deck_cache.get(int(c))
            if cache is None:
                chunk = self.chunks[c]
                r = self.mesh[chunk['mesh']]
                tri = self.indx[r['first'][0]:][:r['count'][0]].reshape(-1, 3) + r['base']
                first = self.vert[tri[:, 0]]
                tri = tri[np.isin(first['m'], self._floor_mats) & (first['n'][:, 1] > 82)]
                if len(tri):
                    p = self.vert['p'][tri].astype(float) * float(r['scale']) + [chunk['c'][0], self.head[5], chunk['c'][2]]
                    a, b, d = p[:, 0], p[:, 1], p[:, 2]
                    normal = np.cross(b - a, d - a)
                    valid = np.abs(normal[:, 1]) > 1e-6
                    p, normal, mats = p[valid], normal[valid], self.vert['m'][tri[valid, 0]]
                    cache = (sh.STRtree(sh.polygons(p[:, :, [0, 2]])), p[:, 0], normal, mats)
                else:
                    cache = False
                self._deck_cache[int(c)] = cache
            if not cache:
                continue
            tree, a_pts, normals, mats = cache
            i, j = tree.query(sh.points(xy[ids]), predicate='intersects')
            if not len(i):
                continue
            ii = ids[i]
            y = a_pts[j, 1] - ((xy[ii] - a_pts[j][:, [0, 2]]) * normals[j][:, [0, 2]]).sum(1) / normals[j, 1]
            good = np.flatnonzero(np.abs(y - out_y[ii]) < 120.0)
            if len(good):
                take = good[np.argsort(y[good])]
                out_y[ii[take]] = y[take]
                out_m[ii[take]] = mats[j[take]]
        return out_y, out_m

    def _cell_keys(self, poly):
        x0, z0, x1, z1 = poly.bounds
        s = 4.0 * M
        for i in range(int(math.floor(x0 / s)), int(math.floor(x1 / s)) + 1):
            for j in range(int(math.floor(z0 / s)), int(math.floor(z1 / s)) + 1):
                yield (i, j)

    def _hits_placed(self, poly, lo, hi, gap):
        seen = set()
        for ck in self._cell_keys(poly.buffer(gap)):
            for idx in self.placed_cells.get(ck, ()):
                if idx in seen:
                    continue
                seen.add(idx)
                gp, glo, ghi = self.placed_ground[idx]
                if ghi > lo + 12.0 and glo < hi - 12.0 and sh.dwithin(poly, gp, gap):
                    return True
        return False

    def _record_ground(self, poly, lo, hi):
        idx = len(self.placed_ground)
        self.placed_ground.append((poly, lo, hi))
        for ck in self._cell_keys(poly):
            self.placed_cells[ck].append(idx)

    def _pavement_clear_120(self, poly, lo=None, hi=None):
        """Verify >= 1.25 m continuous clear pedestrian pavement passage beside poly."""
        # Keep >= 0.36 m clear of the WWAY centerline so pedestrians never brush the prop
        if len(self.walk_tree.query(poly, predicate='dwithin', distance=0.36 * M)):
            return False
        c = np.array([poly.centroid.x, poly.centroid.y])
        near_w = self.walk[self.walk_tree.nearest(sh.Point(c))]
        foot = np.asarray(near_w.interpolate(near_w.project(sh.Point(c))).coords[0])
        dv = foot - c
        dl = math.hypot(dv[0], dv[1])
        if dl < 0.38 * M:
            return False
        d_unit = dv / dl
        # Find poly's outermost point along d_unit (facing the pedestrian passage)
        verts = np.asarray(poly.exterior.coords)[:-1]
        edge_d = float(np.max((verts - c) @ d_unit))
        edge_pt = c + d_unit * edge_d
        # Sample a continuous 1.28 m wide corridor starting at poly's outer edge (finer than check_print2.py!):
        # every sample must be walkable pavement (not carriageway, water, rail, wall, or solid prop)
        for off in (0.12, 0.15, 0.30, 0.45, 0.60, 0.75, 0.90, 1.05, 1.20, 1.28):
            pt = edge_pt + d_unit * (off * M)
            sf = int(surface(self.s, pt)[0])
            if (sf & 24) != 0 or (sf & 7) == 6:
                return False
            sp = sh.Point(pt)
            if len(self.wall_tree.query(sp, predicate='intersects')):
                return False
            if lo is not None and hi is not None:
                shits = self.solid_tree.query(sp, predicate='dwithin', distance=0.14 * M)
                if len(shits) and np.any((self.solid_hi[shits] > lo + 25.0) & (self.solid_lo[shits] < hi + 400.0)):
                    return False
        return True

    def try_ground_prop(self, mesh_idx, xy, yaw, scale=1.0, tint=0xffffffff, seed=1, flags=0,
                        far_m=None, flush=False, road_edge=False, market_ok=False, label='', art_key=None):
        """Validate & place a ground-standing (or flush ground-ironwork) prop."""
        xy = np.asarray(xy, float)
        if xy[0] < 2048 or xy[0] > 522240 or xy[1] < 2048 or xy[1] > 522240:
            return False
        b = self.bounds[mesh_idx] * scale
        u, v = frame(yaw)
        q = corners(xy[None], u[None], v[None], b[None, 6:])[0]
        poly = sh.Polygon(q)

        # Surface check
        pts5 = np.vstack((xy[None], q))
        sf = surface(self.s, pts5)
        if road_edge:
            # Flush drain gully along kerb gutter (tarmac / setts road allowed)
            if np.any((sf & 16) != 0) or np.any((sf & 7) == 6):
                return False
        else:
            # Never on carriageway (bit 3 = 8), water (bit 4 = 16), rail (6)
            if np.any((sf & 24) != 0) or np.any((sf & 7) == 6):
                return False

        # Exact rendered ground height & slope check
        ys, mats = self.deck_y(pts5)
        if np.any(mats < 0):
            return False
        max_slope = (0.015 if flush else 0.055) * M
        if float(np.ptp(ys)) > max_slope:
            return False
        if flush and not road_edge:
            # Stop-tap / coal hole / gutter micro-clutter only on paved stone/concrete/kerb
            paved = [MAT[k] for k in ('paving', 'cobbles', 'setts', 'yorkstone', 'concrete', 'granite', 'kerb')]
            if not np.all(np.isin(mats, paved)):
                return False

        base_y = float(ys.max()) + (1.5 if flush else 0.0) - float(b[1])
        lo = base_y + float(b[1])
        hi = base_y + float(b[4])

        # Wall prism check (0 tolerance for standing props)
        if not flush:
            pad_poly = poly.buffer(0.03 * M)
            j = self.wall_tree.query(pad_poly, predicate='intersects')
            if len(j) and np.any((self.pr['hi'][j] > lo + 12.0) & (self.pr['lo'][j] < hi - 12.0)):
                return False
            # Never block door, crossing, bus stop, or road lane
            if len(self.door_tree.query(poly, predicate='intersects')):
                return False
            if len(self.cross_tree.query(poly, predicate='dwithin', distance=1.60 * M)):
                return False
            if len(self.bus_tree.query(poly, predicate='dwithin', distance=1.65 * M)):
                return False
            if len(self.lane_tree.query(poly, predicate='dwithin', distance=1.20 * M)):
                return False
            # Leave >= 1.2 m of pavement free for people (market square stalls sit in open square)
            if not market_ok and not self._pavement_clear_120(poly, lo, hi):
                return False
            # Never hit any existing live THNG
            gap = 0.08 * M
            hits = self.solid_tree.query(poly, predicate='dwithin', distance=gap)
            if len(hits) and np.any((self.solid_hi[hits] > lo + 12.0) & (self.solid_lo[hits] < hi - 12.0)):
                return False
            # Never hit any newly placed print2 ground prop
            if self._hits_placed(poly, lo, hi, gap):
                return False
        else:
            # Flush ironwork: still keep clear of walls, doors, crossings, and existing props
            if len(self.wall_tree.query(poly.buffer(0.04 * M), predicate='intersects')):
                return False
            if not road_edge:
                if len(self.door_tree.query(poly, predicate='intersects')):
                    return False
                if len(self.cross_tree.query(poly, predicate='dwithin', distance=0.80 * M)):
                    return False
                hits = self.solid_tree.query(poly, predicate='dwithin', distance=0.14 * M)
                if len(hits) and np.any((self.solid_hi[hits] > lo + 10.0) & (self.solid_lo[hits] < hi + 200.0)):
                    return False
            if self._hits_placed(poly, lo - 10.0, hi + 40.0, 0.25 * M):
                return False

        far = (far_m * M) if far_m is not None else float(self.mesh[mesh_idx]['near'][1] or 48.0 * M)
        self.adds.append(((float(xy[0]), float(base_y), float(xy[1])), int(yaw) & 65535,
                          int(round(scale * 4096)), int(mesh_idx), int(flags), int(tint), int(seed), float(far)))
        self._record_ground(poly, lo, hi)
        self.manifest.append({
            'kind': 'flush' if flush else 'ground',
            'label': label,
            'mesh': self.names[mesh_idx - self.head[3]],
            'art': art_key,
            'x': float(xy[0]), 'y': float(base_y), 'z': float(xy[1]),
            'yaw': int(yaw) & 65535, 'scale': float(scale),
            'lo': float(lo), 'hi': float(hi),
            'road_edge': bool(road_edge), 'market_ok': bool(market_ok),
        })
        return True

    def can_use_art(self, art_key, xy, min_dist_m=78.0):
        """Ensure the same poster/notice never appears twice within sight."""
        pts = self.poster_by_key.get(art_key)
        if not pts:
            return True
        d2 = (min_dist_m * M) ** 2
        x, z = float(xy[0]), float(xy[1])
        return all((x - px) ** 2 + (z - pz) ** 2 >= d2 for px, pz in pts)

    def _poster_overlaps(self, pos3, norm3, w_m, h_m, d_first, d_last):
        """Check no two active posters overlap by accident on the same face."""
        hw, hh = w_m * 0.54 * M, h_m * 0.54 * M
        for p2, n2, w2, h2, _, f2, l2 in self.placed_posters:
            if abs(pos3[0] - p2[0]) > 2.2 * M or abs(pos3[2] - p2[2]) > 2.2 * M:
                continue
            if float(np.dot(norm3, n2)) < 0.85:
                continue
            # Check vertical & along-plane overlap
            dv = pos3 - p2
            if abs(float(np.dot(dv, norm3))) > 0.18 * M:
                continue
            dy = abs(float(dv[1]))
            if dy >= hh + h2 * 0.54 * M:
                continue
            along = math.hypot(float(dv[0]), float(dv[2]))
            if along >= hw + w2 * 0.54 * M:
                continue
            # Overlap in space: only allowed if date ranges are strictly disjoint
            if d_first is None or f2 is None:
                return True
            if _dates_overlap(d_first, d_last, f2, l2):
                return True
        return False

    def place_poster(self, atlas, art_key, pos3, norm2, scale=1.0, style='full', wear=None,
                     min_dist_m=78.0, venue='wall', rng=None, check_unique=True):
        """Place a date-bound (or permanent) poster/notice/enamel/bus panel + its post-date torn remnant."""
        if check_unique and not self.can_use_art(art_key, (pos3[0], pos3[2]), min_dist_m):
            return False
        layer, cell, cols, rows = atlas[art_key]
        w_m, h_m = 0.40 * scale, 0.60 * scale
        n3 = np.array([norm2[0], 0.0, norm2[1]], float)
        dates = DATES.get(art_key)
        d_first, d_last = (dates[0], dates[1]) if dates else (None, None)
        if self._poster_overlaps(pos3, n3, w_m, h_m, d_first, d_last):
            return False
        if dates and dates[2] is not None and self._poster_overlaps(pos3, n3, w_m, h_m, dates[2], dates[3]):
            return False

        yaw = yaw_from_normal(norm2[0], norm2[1])
        if wear is None:
            if art_key in ENAMEL_KEYS:
                wear = 0
            else:
                wear = int(rng.integers(38, 125)) if rng is not None else 68

        tint = pack_tint(layer, cell, cols, rows, wear)
        mesh_name = {'full': 'print2_poster', 'over': 'print2_poster_over', 'torn': 'print2_poster_torn'}[style]
        m_idx = self.new_info[mesh_name][0]
        far = 52.0 * M if scale >= 0.85 else 34.0 * M

        if dates is None:
            flags, seed = 0, int(rng.integers(1, 0x7fffffff)) if rng is not None else 1997
            self.adds.append(((float(pos3[0]), float(pos3[1]), float(pos3[2])), yaw,
                              int(round(scale * 4096)), m_idx, flags, tint, seed, far))
            self.placed_posters.append((pos3.copy(), n3, w_m, h_m, art_key, None, None))
        else:
            f0, l0, tf0, tl0 = dates
            flags = WHEN
            seed = when_range(f0, l0)
            self.adds.append(((float(pos3[0]), float(pos3[1]), float(pos3[2])), yaw,
                              int(round(scale * 4096)), m_idx, flags, tint, seed, far))
            self.placed_posters.append((pos3.copy(), n3, w_m, h_m, art_key, f0, l0))
            # After the event date: a torn rest stays!
            if tf0 is not None:
                t_idx = self.new_info['print2_poster_torn'][0]
                t_tint = pack_tint(layer, cell, cols, rows, min(255, wear + 95))
                t_seed = when_range(tf0, tl0)
                self.adds.append(((float(pos3[0]), float(pos3[1]), float(pos3[2])), yaw,
                                  int(round(scale * 4096)), t_idx, WHEN, t_tint, t_seed, far))
                self.placed_posters.append((pos3.copy(), n3, w_m, h_m, art_key + ':torn', tf0, tl0))

        self.poster_by_key[art_key].append((float(pos3[0]), float(pos3[2])))
        self.manifest.append({
            'kind': 'poster', 'venue': venue, 'art': art_key, 'style': style,
            'x': float(pos3[0]), 'y': float(pos3[1]), 'z': float(pos3[2]),
            'yaw': yaw, 'scale': float(scale), 'dated': dates is not None,
        })
        return True

    def place_wall_fixture(self, mesh_idx, pos3, norm2, scale=1.0, label=''):
        """Place a wall-mounted cable / junction box / meter box flush on a wall face."""
        yaw = yaw_from_normal(norm2[0], norm2[1])
        far = 48.0 * M
        self.adds.append(((float(pos3[0]), float(pos3[1]), float(pos3[2])), yaw,
                          int(round(scale * 4096)), int(mesh_idx), 0, 0xffffffff, 1997, far))
        self.manifest.append({
            'kind': 'wall', 'label': label, 'mesh': self.names[mesh_idx - self.head[3]],
            'x': float(pos3[0]), 'y': float(pos3[1]), 'z': float(pos3[2]), 'yaw': yaw,
        })
        return True


def _day_set(a, b):
    if a <= b:
        return set(range(a, b + 1))
    return set(range(a, 365)) | set(range(0, b + 1))


def _dates_overlap(a0, a1, b0, b1):
    return bool(_day_set(a0, a1) & _day_set(b0, b1))


# ------------------------------------------------------------------------------------------------ Placement Passes
def classify_trade(sname):
    low = sname.lower()
    if any(w in low for w in ('arms', 'herons', 'keys', 'anchor', 'mitre', 'old dock', 'seven stars', 'ferryman', 'perch', 'moon & sixpence')):
        return 'pub'
    if any(w in low for w in ('cafe', 'kettle', 'tea rooms', 'bistro', 'petit four', 'golden fry')):
        return 'cafe'
    if 'cleaners' in low:
        return 'launderette'
    if any(w in low for w in ('greengrocer', 'dairy', 'stores', 'bakers', 'butcher')):
        return 'corner'
    if 'florist' in low:
        return 'florist'
    if any(w in low for w in ('tobacconist', 'press', 'books', 'records')):
        return 'news'
    if 'ices' in low:
        return 'ices'
    if any(w in low for w in ('hardware', "fenwicke's")):
        return 'hardware'
    return 'shop'


def is_busy_zone(u, v):
    """Busy town core, High Street, Market, Quay, Station, Corner, Docks front."""
    return (175 < u < 345 and 235 < v < 360) or (350 < u < 450 and 330 < v < 390)


def furnish_notice_board(w, atlas, pos, yaw, pool_dated, pool_perm, rng, venue, torn_pool=None):
    """Populate a newly placed print2_notice_board's cork face with 6 non-overlapping dated/perm notices."""
    u, v = frame(yaw)
    # Cork face sits at local y in [0.97, 1.81] m, z = +0.046 m
    # 3 columns x 2 rows on the 1.26 x 0.84 m cork board
    slots = [
        (-0.40, 1.56), (0.00, 1.56), (0.40, 1.56),
        (-0.40, 1.18), (0.00, 1.18), (0.40, 1.18),
    ]
    base_y = w.adds[-1][0][1]
    placed = 0
    for si, (lx, ly) in enumerate(slots):
        p3 = np.array([pos[0] + (u[0] * lx + v[0] * 0.048) * M,
                       base_y + ly * M,
                       pos[1] + (u[1] * lx + v[1] * 0.048) * M])
        if si == 0 and torn_pool:
            pool = torn_pool
        elif si < 4:
            pool = pool_dated
        else:
            pool = pool_perm
        for key in rng.permutation(pool):
            sc = float(rng.uniform(0.50, 0.56))
            if w.place_poster(atlas, str(key), p3, v, scale=sc, style='full',
                              min_dist_m=48.0, venue=f'board:{venue}', rng=rng):
                placed += 1
                break
    return placed


def place_all(w, atlas):
    rng = np.random.default_rng(19970514)
    counts = Counter()

    dated_community = [
        'pic:circus', 'pic:jumble', 'cx:blood_jun', 'cx:swim_jun', 'cx:rave_jun',
        'cx:bypass_may', 'cx:record_apr', 'cx:plan_jun', 'pic:carnival', 'pic:regatta',
        'pic:brass', 'pic:classes', 'pic:amateur', 'pic:blood_oct', 'pic:rave_oct',
        'pic:swim_oct', 'pic:bonfire', 'pic:record_nov', 'pic:bypass_nov',
        'pic:panto_aladdin', 'cx:panto_cindy', 'pic:plan_oct', 'pic:darts_win',
    ]
    dated_may_active = ['pic:circus', 'pic:jumble', 'cx:blood_jun', 'cx:swim_jun', 'cx:rave_jun', 'cx:plan_jun']
    dated_may_torn = ['cx:bypass_may', 'cx:record_apr', 'pic:darts_win']
    dated_sep_active = ['pic:amateur', 'pic:blood_oct', 'pic:rave_oct', 'pic:swim_oct', 'pic:plan_oct', 'pic:classes']
    dated_dec_active = ['pic:panto_aladdin', 'cx:panto_cindy', 'pic:darts_win', 'pic:bonfire', 'pic:record_nov', 'pic:bypass_nov']
    undated_local = ['pic:lost_cat', 'cx:lost_cat', 'pic:missing_glove', 'cx:darts', 'pic:coach', 'cx:coach']
    commercial = ['pic:cola', 'cx:fizz', 'pic:tea_mere', 'cx:tea_quay', 'pic:gleam', 'cx:briskwash',
                  'pic:wallpaper_aut', 'cx:wallpaper', 'pic:postcards', 'cx:postcards']

    # Existing reusable mesh indices (looked up dynamically by name)
    def ex(name):
        return w.existing.get(name)

    m_drain = ex('high_drain')
    m_grating = ex('high_grating')
    m_stoptap = ex('stop_tap')
    m_coal = ex('high_coal_hole')
    m_milk = ex('high_milk') or ex('street_loose_milkcrate')
    m_milk2 = ex('street_loose_milkcrate') or m_milk
    m_bundle = ex('street_loose_bundle')
    m_broom = ex('high_broom')
    m_bucket = ex('high_bucket')
    m_bouquet = ex('high_bouquet')
    m_roses = ex('high_roses')
    m_crates = ex('yard97_crates_0') or ex('crate')
    m_crate1 = ex('high_crate') or ex('crate')
    m_empties = ex('high_empties') or m_crate1
    m_fishbox = ex('yard97_fish_box_0') or m_crate1
    m_sacks = ex('yard97_sacks_0') or ex('street_loose_sack00')
    m_sack1 = ex('street_loose_sack00') or m_sacks
    m_dustbin = ex('yard97_dustbin_0') or ex('high_dustbin')
    m_wheelie = ex('wheelie')
    m_leaves = ex('high_leaves')
    m_butts = ex('high_butts')
    m_cable = ex('high_cable')
    m_ycable = ex('yard97_cable_0')
    m_meter = ex('high_meter_box')

    # New 12 kit model indices
    m_nboard = w.new_info['print2_notice_board'][0]
    m_hoard = w.new_info['print2_hoarding'][0]
    m_aboard = w.new_info['print2_aboard'][0]
    m_pcard = w.new_info['print2_price_card'][0]
    m_cab = w.new_info['print2_cable_cab'][0]
    m_binnum = w.new_info['print2_bin_num'][0]
    m_fbucket = w.new_info['print2_flower_bucket'][0]
    m_wbox = w.new_info['print2_wall_box'][0]
    m_sqboard = w.new_info['print2_board_sq'][0]

    # ------------------------------------------------------------------ A. Civic & Landmark Notice Boards
    # Church (Minster, Chapel), Town Hall, Library/Civic, College/Schools
    civic_spots = [
        # (u, v, yaw_deg_approx, venue, pool_dated)
        (189.2, 299.6, 175, 'church_minster_market', ['pic:jumble', 'cx:blood_jun', 'pic:circus', 'cx:swim_jun', 'pic:amateur', 'pic:panto_aladdin']),
        (178.5, 286.0, 45,  'church_minster_west',   ['pic:jumble', 'pic:classes', 'pic:brass', 'pic:panto_aladdin', 'cx:rave_jun', 'pic:carnival']),
        (85.8,  204.5, 110, 'church_chapel',         ['pic:jumble', 'cx:blood_jun', 'pic:amateur', 'pic:bonfire', 'cx:panto_cindy']),
        (269.5, 258.2, 180, 'town_hall',             ['cx:plan_jun', 'pic:carnival', 'cx:road_carnival', 'pic:regatta', 'cx:swim_jun', 'pic:plan_oct']),
        (241.5, 296.5, 210, 'library_station',       ['pic:classes', 'pic:amateur', 'cx:blood_jun', 'pic:record_nov', 'pic:circus', 'pic:panto_aladdin']),
        (193.0, 349.5, 180, 'college_georgian',      ['pic:classes', 'cx:rave_jun', 'pic:rave_oct', 'cx:swim_jun', 'pic:amateur', 'pic:record_nov']),
        (95.0,  345.0, 180, 'school_terrace',        ['pic:circus', 'pic:jumble', 'cx:swim_jun', 'pic:carnival', 'pic:bonfire', 'cx:panto_cindy']),
        (237.5, 44.0,  0,   'school_estate',         ['pic:jumble', 'cx:blood_jun', 'pic:carnival', 'pic:bonfire', 'pic:panto_aladdin']),
        (271.5, 244.5, 90,  'quay_promenade',        ['pic:regatta', 'pic:brass', 'pic:carnival', 'pic:amateur', 'pic:bonfire', 'cx2:last_bus']),
        (240.0, 290.5, 250, 'market_hall_front',     ['pic:circus', 'pic:jumble', 'cx:swim_jun', 'pic:panto_aladdin', 'pic:bonfire']),
        (230.5, 265.0, 100, 'quay_corner',           ['pic:regatta', 'cx:blood_jun', 'cx:rave_jun', 'pic:amateur', 'cx:panto_cindy']),
    ]
    for u0, v0, deg, venue, pool in civic_spots:
        base_xy = np.array([u0 * 1024.0, v0 * 1024.0])
        placed = False
        for rad in (0.0, 1.5, 3.0, 4.5, 6.5, 9.0):
            if placed:
                break
            for ang in np.linspace(0, math.tau, 12, endpoint=False):
                xy = base_xy + np.array([math.cos(ang), math.sin(ang)]) * (rad * M)
                # Orient facing nearest road/walkway
                near_l = w.lane[w.lane_tree.nearest(sh.Point(xy))]
                foot = np.asarray(near_l.interpolate(near_l.project(sh.Point(xy))).coords[0])
                dv = foot - xy
                dl = math.hypot(dv[0], dv[1])
                yaw = yaw_from_normal(dv[0] / max(dl, 1.0), dv[1] / max(dl, 1.0)) if dl > 10 else int(deg * 65536 / 360) & 65535
                if w.try_ground_prop(m_nboard, xy, yaw, label=f'notice_board:{venue}', market_ok=('market' in venue)):
                    furnish_notice_board(w, atlas, xy, yaw, pool, undated_local + ['pic:polite', 'cx:plan_jun'], rng, venue,
                                         torn_pool=['cx:bypass_may', 'cx:record_apr', 'pic:darts_win'])
                    counts['notice_board'] += 1
                    placed = True
                    break

    # ------------------------------------------------------------------ B. Market Square: Trade-Matched Price Cards, Crates, Sacks, Broom, Flower Buckets
    # Exact pitch -> Trade order from src/city_market_plan.h:
    # 0=Fruit, 1=Veg, 2=Fish, 3=Bread, 4=Cheese, 5=Flowers, 6=Cloth, 7=Crockery, 8=Books, 9=Records, 10=Tools
    K_PLAN = (0, 3, 5, 1, 4, 2, 6, 0, 8, 1, 7, 9, 3, 2, 1, 10, 5, 0, 6, 4, 1, 8)
    PRICE_BY_TRADE = {
        0: [0, 1, 2, 3, 4, 5],       # Fruit: Apples, Pears, Plums, Lemons, Grapes, Peaches
        1: [6, 7, 8, 9, 10, 11],     # Veg: Carrots, Onions, Leeks, Peas, Beans, Spuds
        2: [12, 13, 14, 15, 16, 17], # Fish: Cod, Plaice, Sole, Hake, Trout, Eels
        5: [18, 19, 20, 21, 22, 23], # Flowers: Roses, Pinks, Lilies, Irises, Tulips, Daisies
    }
    st_idx = ex('stall')
    if st_idx is not None:
        stalls = w.orig[(w.orig['mesh'] == st_idx) & (w.orig['far'] > 0)]
        # Sort by along_rows(x, z) = x * 0.83 + z * 2.9 exactly as city_market.cpp does
        order_st = np.argsort(stalls['p'][:, 0] * 0.83 + stalls['p'][:, 2] * 2.9)
        for pitch, idx_st in enumerate(order_st):
            st = stalls[idx_st]
            trade = K_PLAN[pitch % len(K_PLAN)]
            sx, sy, sz = float(st['p'][0]), float(st['p'][1]), float(st['p'][2])
            su, sv = frame(int(st['yaw']))
            # 1) Hand-written price cards strictly matched to Fruit/Veg/Fish/Flowers stalls,
            #    time-bound to market hours (08:00-16:00) so cards never float at night!
            card_pool = PRICE_BY_TRADE.get(trade)
            if card_pool:
                n_cards = 3
                chosen = rng.choice(card_pool, size=n_cards, replace=False)
                for ci, card_num in enumerate(chosen):
                    lx = -0.82 + 0.82 * ci + float(rng.uniform(-0.10, 0.10))
                    lz = 0.42 + float(rng.uniform(-0.06, 0.10))
                    px = sx + (su[0] * lx + sv[0] * lz) * M
                    pz = sz + (su[1] * lx + sv[1] * lz) * M
                    py = sy + float(rng.uniform(0.86, 0.93)) * M
                    key = f'price:{int(card_num)}'
                    layer, cell, cols, rows = atlas[key]
                    tint = pack_tint(layer, cell, cols, rows, int(rng.integers(22, 75)))
                    cyaw = (int(st['yaw']) + int(rng.integers(-2000, 2000))) & 65535
                    w.adds.append(((px, py, pz), cyaw, 4096, m_pcard, WHEN, tint, when_hours(8, 16, phys=False), 28.0 * M))
                    w.manifest.append({'kind': 'price_card', 'art': key, 'x': px, 'y': py, 'z': pz})
                    counts['price_card'] += 1

            # 2) Stacked crates, sacks, fish boxes, broom, flower buckets matched to stall trade (daytime 06:00-17:00)
            # Stall footprint is ~2.5 x 1.8 m, so place clutter cleanly outside the frame (x ~ +-1.95 m or z ~ -1.40 m)
            side_spots = [
                (-1.92, -0.30), (1.92, -0.30), (-0.85, -1.42), (0.85, -1.42),
                (-1.98, 0.35), (1.98, 0.35), (0.0, -1.48), (-1.55, -1.35), (1.55, -1.35),
            ]
            rng.shuffle(side_spots)
            if trade == 2:  # Fish
                clutter_choices = [m_fishbox, m_crate1 or m_crates, m_broom]
            elif trade == 5:  # Flowers
                clutter_choices = [m_fbucket, m_fbucket, m_broom]
            elif trade in (0, 1):  # Fruit / Veg
                clutter_choices = [m_crates, m_sacks, m_broom if (pitch % 2 == 0) else (m_crate1 or m_crates)]
            else:
                clutter_choices = [m_crates, m_sacks, m_broom]
            placed_here = 0
            for lx, lz in side_spots:
                if placed_here >= 3:
                    break
                px = sx + (su[0] * lx + sv[0] * lz) * M
                pz = sz + (su[1] * lx + sv[1] * lz) * M
                pyaw = (int(st['yaw']) + int(rng.integers(-6000, 6000))) & 65535
                cm = clutter_choices[placed_here % len(clutter_choices)]
                if cm and w.try_ground_prop(cm, (px, pz), pyaw, flags=WHEN, seed=when_hours(6, 17, phys=True),
                                            market_ok=True, label=f'market_clutter:{trade}'):
                    placed_here += 1
                    counts['market_clutter'] += 1

    # ------------------------------------------------------------------ C. Bus Shelters & Bus Stops (Timetables + Last Bus)
    route_keys = ['cx2:bus_4', 'cx2:bus_11', 'cx2:bus_27', 'cx2:bus_36']
    shelter_meshes = [w.head[3] + i for i, n in enumerate(w.names) if 'shelter' in n]
    for sh_row in w.orig[np.isin(w.orig['mesh'], shelter_meshes) & (w.orig['far'] > 0)]:
        sx, sy, sz = float(sh_row['p'][0]), float(sh_row['p'][1]), float(sh_row['p'][2])
        su, sv = frame(int(sh_row['yaw']))
        # Mount route timetable panel + last_bus + 1 dated poster inside back glass/wall (z = -0.46 m, y = 1.48 m)
        rkey = route_keys[int(abs(sx + sz)) % 4]
        for lx, key, sc in [(-0.72, rkey, 0.72), (0.05, 'cx2:last_bus', 0.90), (0.82, str(rng.choice(dated_may_active + dated_may_torn)), 0.85)]:
            p3 = np.array([sx + (su[0] * lx + sv[0] * -0.45) * M, sy + 1.46 * M, sz + (su[1] * lx + sv[1] * -0.45) * M])
            if w.place_poster(atlas, key, p3, sv, scale=sc, style='full', min_dist_m=45.0, venue='bus_shelter', rng=rng):
                counts['shelter_poster'] += 1

    # Also put a compact route timetable / last-bus notice on nearby walls by major bus stops (TSTP)
    facd_mid = w.facd['o'][:, [0, 2]] + w.facd['along'] * (w.facd['cols'] * w.facd['cell'][:, 0] * 0.5)[:, None]
    facd_tree = cKDTree(facd_mid)
    for bi, bxy in enumerate(w.bus_xy):
        d, fi = facd_tree.query(bxy)
        if d > 8.0 * M:
            continue
        f = w.facd[fi]
        if f['rows'] != 1 or f['cell'][1] < 950:
            continue
        along = f['along'].astype(float)
        n2 = np.array([along[1], -along[0]])
        span = float(f['cols'] * f['cell'][0])
        proj = float(np.clip(np.dot(bxy - f['o'][[0, 2]], along), 0.5 * M, max(0.5 * M, span - 0.5 * M)))
        wp = f['o'][[0, 2]] + along * proj + n2 * 0.025 * M
        gy = float(heights(w.s, wp)[0])
        if abs(gy - float(f['o'][1])) > 1.2 * M:
            continue
        rkey = route_keys[bi % 4]
        p3 = np.array([wp[0], gy + 1.50 * M, wp[1]])
        if w.place_poster(atlas, rkey, p3, n2, scale=0.72, style='full', min_dist_m=45.0, venue='bus_stop_wall', rng=rng):
            counts['bus_panel'] += 1

    # ------------------------------------------------------------------ D. Telephone Boxes (Flyers taped inside/on glass)
    phone_meshes = [w.head[3] + i for i, n in enumerate(w.names) if n in ('phone_box', 'yard97_phone_0', 'yard97_phone_1', 'high_phone')]
    phone_flyers = ['pic:lost_cat', 'cx:lost_cat', 'pic:missing_glove', 'cx:rave_jun', 'pic:rave_oct',
                    'pic:jumble', 'pic:circus', 'cx:darts', 'cx:record_apr', 'pic:record_nov']
    for pi, ph in enumerate(w.orig[np.isin(w.orig['mesh'], phone_meshes) & (w.orig['far'] > 0)]):
        px, py, pz = float(ph['p'][0]), float(ph['p'][1]), float(ph['p'][2])
        pu, pv = frame(int(ph['yaw']))
        # Put 1-2 small flyers on the left/right side glass (x = +-0.47 m) or back panel (z = -0.47 m)
        for side_v, off_xy, ny_m in [
            (pu, (0.47, 0.0), float(rng.uniform(1.18, 1.52))),
            (-pu, (-0.47, 0.0), float(rng.uniform(1.05, 1.48))),
        ]:
            if rng.random() > 0.68:
                continue
            p3 = np.array([px + (pu[0] * off_xy[0] + pv[0] * off_xy[1]) * M,
                           py + ny_m * M,
                           pz + (pu[1] * off_xy[0] + pv[1] * off_xy[1]) * M])
            key = phone_flyers[(pi * 3 + (0 if off_xy[0] > 0 else 1)) % len(phone_flyers)]
            if w.place_poster(atlas, key, p3, side_v, scale=0.52, style='full', min_dist_m=55.0, venue='phone_box', rng=rng):
                counts['phone_flyer'] += 1

    # ------------------------------------------------------------------ E. Building Sites: Hoardings + Fly-Posted Layered Posters
    site_meshes = [w.head[3] + i for i, n in enumerate(w.names) if any(k in n for k in ('skip', 'scaffold', 'excavation', 'site_office'))]
    site_rows = w.orig[np.isin(w.orig['mesh'], site_meshes) & (w.orig['far'] > 0)]
    hoard_positions = []
    for sr in site_rows:
        sxy = sr['p'][[0, 2]].astype(float)
        if any(np.linalg.norm(sxy - hp) < 18.0 * M for hp in hoard_positions):
            continue
        # Orient hoarding parallel to nearest road facing the street
        near_l = w.lane[w.lane_tree.nearest(sh.Point(sxy))]
        foot = np.asarray(near_l.interpolate(near_l.project(sh.Point(sxy))).coords[0])
        dv = foot - sxy
        dl = math.hypot(dv[0], dv[1])
        if dl < 2.0 * M or dl > 28.0 * M:
            continue
        n2 = dv / dl
        along = np.array([-n2[1], n2[0]])
        yaw = yaw_from_normal(n2[0], n2[1])
        for off_n in (2.2, 3.0, 3.8):
            hxy = sxy + n2 * (off_n * M)
            if w.try_ground_prop(m_hoard, hxy, yaw, label='site_hoarding'):
                hoard_positions.append(hxy)
                counts['hoarding'] += 1
                hy = w.adds[-1][0][1]
                # Paste 3-4 posters across the 2.4 m hoarding: "BILL POSTERS WILL BE PROSECUTED" + layered event posters!
                h_slots = [(-0.78, 1.38, 'pic:bill_posters', 'full', 0.85),
                           (-0.12, 1.32, str(rng.choice(dated_may_active + ['pic:carnival', 'pic:bonfire', 'pic:panto_aladdin'])), 'over', 1.05),
                           (0.58,  1.28, str(rng.choice(dated_may_torn + ['pic:rave_oct', 'pic:bypass_nov', 'cx:rave_jun'])), 'over', 1.00)]
                for lx, ly, key, st_m, sc in h_slots:
                    p3 = np.array([hxy[0] + (along[0] * lx + n2[0] * 0.032) * M,
                                   hy + ly * M,
                                   hxy[1] + (along[1] * lx + n2[1] * 0.032) * M])
                    if w.place_poster(atlas, key, p3, n2, scale=sc, style=st_m, min_dist_m=60.0, venue='hoarding', rng=rng):
                        counts['hoarding_poster'] += 1
                # Try placing a second adjacent hoarding panel 2.5 m along
                hxy2 = hxy + along * (2.52 * M)
                if w.try_ground_prop(m_hoard, hxy2, yaw, label='site_hoarding'):
                    counts['hoarding'] += 1
                    hy2 = w.adds[-1][0][1]
                    for lx, ly, key, st_m, sc in [
                        (-0.62, 1.34, str(rng.choice(commercial)), 'over', 1.02),
                        (0.32,  1.30, str(rng.choice(dated_community)), 'full', 0.96),
                    ]:
                        p3 = np.array([hxy2[0] + (along[0] * lx + n2[0] * 0.032) * M,
                                       hy2 + ly * M,
                                       hxy2[1] + (along[1] * lx + n2[1] * 0.032) * M])
                        if w.place_poster(atlas, key, p3, n2, scale=sc, style=st_m, min_dist_m=60.0, venue='hoarding', rng=rng):
                            counts['hoarding_poster'] += 1
                break

    # ------------------------------------------------------------------ F. Shopfronts, Pubs, Cafes, Launderettes, Corner Shops, Doors & Windows
    shop_mods = {i for i, n in enumerate(facade.NAMES) if 'shop' in n}
    house_door_mod = facade.NAMES.index('house_door')
    house_gnd_mods = {facade.NAMES.index(n) for n in ('house_ground', 'house_ground_arch', 'bay')}
    mill_mods = {facade.NAMES.index(n) for n in ('mill', 'mill_door', 'service', 'garage')}

    # Order facades so busy town centre & panel streets get priority
    f_order = list(range(len(w.facd)))
    rng.shuffle(f_order)
    f_order.sort(key=lambda fi: not is_busy_zone(float(w.facd[fi]['o'][0]) / 1024.0, float(w.facd[fi]['o'][2]) / 1024.0))

    # Track per-10m clutter budget to avoid crowding while reaching target 8-12 busy / 2-4 quiet
    cell10_count = Counter()

    def cell10(xy):
        return (int(xy[0] // (10.0 * M)), int(xy[1] // (10.0 * M)))

    for fi in f_order:
        f = w.facd[fi]
        if f['rows'] != 1 or f['cell'][1] < 900:
            continue
        ox, oy, oz = float(f['o'][0]), float(f['o'][1]), float(f['o'][2])
        if not (2500 < ox < 521500 and 2500 < oz < 521500):
            continue
        along = f['along'].astype(float)
        n2 = np.array([along[1], -along[0]])
        cw = float(f['cell'][0])
        ch = float(f['cell'][1])
        cols = int(f['cols'])
        g0 = int(f['grid'])
        busy = is_busy_zone(ox / 1024.0, oz / 1024.0)
        wall_yaw = yaw_from_normal(n2[0], n2[1])

        # Check ground level at facade midpoint
        mid_xy = np.array([ox, oz]) + along * (0.5 * cols * cw) + n2 * (0.40 * M)
        gy_mid = float(heights(w.s, mid_xy)[0])
        if abs(gy_mid - oy) > 1.3 * M:
            continue

        cells = [int(w.grid[g0 + k]) for k in range(cols)]
        # Skip plain walls here (handled in pass G below)
        if all(c == 65535 for c in cells):
            continue

        for k, mod in enumerate(cells):
            cx = ox + along[0] * (k + 0.5) * cw
            cz = oz + along[1] * (k + 0.5) * cw
            cxy = np.array([cx, cz])
            c10 = cell10(cxy)
            limit10 = 15 if busy else 5

            # ---------------- SHOPFRONTS (cafes, pubs, corner shops, launderettes, florists, newsagents, hardware, ices)
            if mod in shop_mods:
                v_seed = int(f['seed']) ^ ((k * 2654435) & 0xffffffff)
                sname = SIGN_NAMES[gl_hash(v_seed) % 64]
                trade = classify_trade(sname)
                has_door = facade.NAMES[mod].endswith('_door')
                # Side pier position (clear of doorway & glass centre)
                pier_side = -0.44 * cw if has_door else float(rng.choice([-0.42, 0.42])) * cw
                pier_xy = cxy + along * pier_side

                # 1) Sandwich A-board before cafes, pubs, newsagents, ice cream shops
                if trade in ('cafe', 'pub', 'news', 'ices') and cell10_count[c10] < limit10:
                    ab_key = {
                        'cafe': 'cx:cafe_chalk',
                        'pub': 'cx:pub_chalk',
                        'news': str(rng.choice(['cx:bill_gulls', 'cx:bill_bingo', 'cx:bill_clock'])),
                        'ices': 'pic:ices_board_b',
                    }[trade]
                    # Check spacing so same A-board art isn't repeated right next door
                    min_ab_d = 42.0 if trade in ('cafe', 'pub') else 48.0
                    if w.can_use_art(ab_key, pier_xy, min_ab_d) and rng.random() < (0.88 if busy else 0.40):
                        for off_n in (0.44, 0.62, 0.82, 1.05):
                            ab_xy = pier_xy + n2 * (off_n * M)
                            ab_yaw = (wall_yaw + int(rng.choice([-1, 1]) * rng.integers(12000, 18000))) & 65535
                            layer, cell, col_g, row_g = atlas[ab_key]
                            tint = pack_tint(layer, cell, col_g, row_g, int(rng.integers(35, 95)))
                            ab_flags, ab_seed = 0, int(rng.integers(1, 0xffffff))
                            if ab_key in DATES:
                                ab_flags = WHEN
                                ab_seed = when_range(DATES[ab_key][0], DATES[ab_key][1], phys=True)
                            if w.try_ground_prop(m_aboard, ab_xy, ab_yaw, tint=tint, seed=ab_seed, flags=ab_flags,
                                                 label=f'aboard:{trade}', art_key=ab_key):
                                w.poster_by_key[ab_key].append((float(ab_xy[0]), float(ab_xy[1])))
                                counts[f'aboard_{trade}'] += 1
                                cell10_count[c10] += 1
                                break

                # 2) Pub window posters & shop door / window posters!
                if rng.random() < (0.90 if busy else 0.36):
                    if trade == 'pub':
                        pool = ['cx:darts', 'pic:darts_win', 'pic:circus', 'cx:rave_jun', 'cx:blood_jun', 'pic:jumble', 'cx:bypass_may']
                    elif trade == 'launderette':
                        pool = ['pic:lost_cat', 'cx:lost_cat', 'pic:missing_glove', 'pic:jumble', 'pic:gleam', 'cx:briskwash']
                    elif trade == 'corner':
                        pool = ['pic:lost_cat', 'pic:missing_glove', 'pic:tea_mere', 'cx:tea_quay', 'pic:cola', 'cx:fizz', 'pic:jumble', 'cx:blood_jun']
                    elif trade == 'hardware':
                        pool = ['pic:wallpaper_aut', 'cx:wallpaper', 'cx:wet_paint', 'pic:jumble']
                    elif trade == 'news':
                        pool = ['pic:postcards', 'cx:postcards', 'cx:record_apr', 'pic:circus', 'cx:rave_jun', 'pic:jumble']
                    elif trade == 'ices':
                        pool = ['pic:ices_board', 'cx:ices_board', 'pic:circus', 'cx:swim_jun']
                    else:
                        pool = dated_may_active + dated_may_torn + undated_local + commercial
                    # Place inside/on shop window or door glass
                    lx = float(rng.uniform(-0.26, 0.26)) * cw if not has_door else -0.28 * cw
                    p_xy = cxy + along * lx + n2 * (0.04 * M)
                    p3 = np.array([p_xy[0], oy + float(rng.uniform(1.32, 1.66)) * M, p_xy[1]])
                    sc = float(rng.uniform(0.62, 0.85))
                    placed_main = None
                    for key in rng.permutation(pool)[:6]:
                        if w.place_poster(atlas, str(key), p3, n2, scale=sc, style='full',
                                          min_dist_m=44.0, venue=f'shop:{trade}', rng=rng):
                            counts[f'poster_{trade}'] += 1
                            cell10_count[c10] += 1
                            placed_main = str(key)
                            break
                    # In busy streets, also bind a time-disjoint Autumn/December poster to the same shop window
                    # (or adjacent glass bay if slot 1 was permanent) so Sep & Dec views are rich with seasonal posters!
                    if busy and rng.random() < 0.80:
                        p3_s = p3 if (placed_main in DATES) else np.array([
                            (cxy + along * (-lx * 0.8) + n2 * (0.04 * M))[0],
                            oy + float(rng.uniform(1.28, 1.62)) * M,
                            (cxy + along * (-lx * 0.8) + n2 * (0.04 * M))[1],
                        ])
                        for dkey in rng.permutation(dated_dec_active + dated_sep_active)[:6]:
                            if w.place_poster(atlas, str(dkey), p3_s, n2, scale=sc, style='full',
                                              min_dist_m=44.0, venue=f'shop_season:{trade}', rng=rng):
                                counts['poster_season'] += 1
                                break

                # 3) Enamel signs on heritage shop pilasters (tea rooms, ices, tobacconist)
                en_map = {'cafe': 'cx:enamel_tea', 'ices': 'cx:enamel_ices', 'news': 'cx:enamel_tobacco'}
                if trade in en_map and rng.random() < 0.45:
                    ekey = en_map[trade]
                    p_xy = pier_xy + n2 * (0.03 * M)
                    p3 = np.array([p_xy[0], oy + float(rng.uniform(1.85, 2.25)) * M, p_xy[1]])
                    if w.place_poster(atlas, ekey, p3, n2, scale=0.80, style='full', wear=0,
                                      min_dist_m=52.0, venue='enamel', rng=rng):
                        counts['enamel'] += 1

                # 4) Milk crates, morning newspaper bundles, flower buckets, brooms, crates & sacks by shops!
                if cell10_count[c10] < limit10:
                    # Milk crates by corner shops, cafes, dairies, pubs
                    if trade in ('corner', 'cafe', 'shop', 'pub') and m_milk and rng.random() < (0.65 if trade == 'corner' else (0.36 if busy else 0.16)):
                        mc_xy = pier_xy + n2 * (0.36 * M)
                        mc_m = m_milk if rng.random() < 0.65 else m_milk2
                        if w.try_ground_prop(mc_m, mc_xy, (wall_yaw + int(rng.integers(-2500, 2500))) & 65535, label='milk_crate'):
                            counts['milk_crate'] += 1
                            cell10_count[c10] += 1
                    # Morning bundles of newspapers outside newsagents & corner shops (5:00 - 11:00 via kWhen!)
                    if trade in ('news', 'corner', 'cafe') and m_bundle and rng.random() < (0.90 if trade == 'news' else (0.55 if busy else 0.30)):
                        for d_a, d_n in ((0.0, 0.30), (0.35, 0.34), (-0.35, 0.34), (0.0, 0.48)):
                            nb_xy = pier_xy + along * (d_a * M) + n2 * (d_n * M)
                            if w.try_ground_prop(m_bundle, nb_xy, (wall_yaw + int(rng.integers(-4000, 4000))) & 65535,
                                                 flags=WHEN, seed=when_hours(5, 11, phys=True), label='morning_newspapers'):
                                counts['morning_bundle'] += 1
                                cell10_count[c10] += 1
                                break
                    # Buckets of flowers outside florists, corner greengrocers, & busy cafes/pubs (+ flower price card!)
                    if trade in ('florist', 'corner', 'cafe') and rng.random() < (0.98 if trade == 'florist' else (0.55 if trade == 'corner' else 0.22)):
                        want_n = 2 if trade == 'florist' else 1
                        got_b = 0
                        for d_a, d_n in ((0.0, 0.32), (0.42, 0.34), (-0.42, 0.34), (0.20, 0.48), (-0.20, 0.48)):
                            if got_b >= want_n:
                                break
                            fb_xy = pier_xy + along * (d_a * M) + n2 * (d_n * M)
                            bm = m_fbucket if got_b == 0 else (m_bouquet or m_roses or m_fbucket)
                            if w.try_ground_prop(bm, fb_xy, int(rng.integers(0, 65535)), label='flower_bucket'):
                                got_b += 1
                                counts['flower_bucket'] += 1
                                cell10_count[c10] += 1
                                if bm == m_fbucket and trade in ('florist', 'corner'):
                                    fby = w.adds[-1][0][1]
                                    fkey = f'price:{int(rng.integers(18, 24))}'
                                    fl, fc, fcg, frg = atlas[fkey]
                                    ftint = pack_tint(fl, fc, fcg, frg, int(rng.integers(25, 70)))
                                    w.adds.append(((float(fb_xy[0]), fby + 0.44 * M, float(fb_xy[1])), wall_yaw,
                                                   3480, m_pcard, 0, ftint, int(rng.integers(1, 0xffffff)), 26.0 * M))
                                    w.manifest.append({'kind': 'price_card', 'art': fkey, 'x': float(fb_xy[0]), 'y': fby + 0.44 * M, 'z': float(fb_xy[1])})
                                    counts['price_card'] += 1
                    # Broom leaning by hardware, pub, cafe, corner shop
                    if trade in ('hardware', 'pub', 'corner', 'cafe', 'shop') and m_broom and rng.random() < (0.42 if busy else 0.14):
                        for d_a, d_n in ((0.0, 0.28), (0.35, 0.30), (-0.35, 0.30)):
                            br_xy = pier_xy + along * (d_a * M) + n2 * (d_n * M)
                            if w.try_ground_prop(m_broom, br_xy, (wall_yaw + int(rng.integers(-3000, 3000))) & 65535, label='broom'):
                                counts['broom'] += 1
                                cell10_count[c10] += 1
                                break
                    # Wooden crates / sacks by hardware, corner shops, pubs (beer/veg crates)
                    if trade in ('corner', 'hardware', 'pub', 'shop') and m_crate1 and rng.random() < (0.45 if busy else 0.14):
                        cm = m_sacks if (trade == 'corner' and m_sacks and rng.random() < 0.45) else (m_empties if trade == 'pub' and m_empties else m_crate1)
                        for d_a, d_n in ((0.0, 0.38), (0.40, 0.40), (-0.40, 0.40)):
                            cr_xy = pier_xy + along * (d_a * M) + n2 * (d_n * M)
                            if w.try_ground_prop(cm, cr_xy, (wall_yaw + int(rng.integers(-3000, 3000))) & 65535, label='shop_crate_sack'):
                                counts['shop_crate_sack'] += 1
                                cell10_count[c10] += 1
                                break
                    # Launderette / corner shop community notice board
                    if trade in ('launderette', 'corner') and rng.random() < 0.35:
                        nb_xy = pier_xy + n2 * (0.42 * M)
                        if w.try_ground_prop(m_nboard, nb_xy, wall_yaw, label=f'notice_board:{trade}'):
                            furnish_notice_board(w, atlas, nb_xy, wall_yaw, dated_may_active + dated_dec_active,
                                                 undated_local + ['pic:polite'], rng, trade, torn_pool=dated_may_torn)
                            counts['notice_board'] += 1
                            cell10_count[c10] += 1
                    # Wall junction box & cable on busy shop pilasters (~1 in 4 bays)
                    if busy and rng.random() < 0.28:
                        wb_xy = pier_xy + n2 * (0.015 * M)
                        w.place_wall_fixture(m_wbox, np.array([wb_xy[0], oy + float(rng.uniform(1.25, 1.70)) * M, wb_xy[1]]), n2, label='shop_wall_box')
                        counts['wall_box_cable'] += 1
                        cell10_count[c10] += 1

            # ---------------- RESIDENTIAL TERRACES & TIMBER GROUND BAYS (quiet streets: 2-4 true things per 10 m)
            elif mod == house_door_mod or mod in house_gnd_mods or facade.NAMES[mod] in ('timber_ground', 'timber_door'):
                if cell10_count[c10] >= limit10:
                    continue
                side_xy = cxy + along * (0.38 * cw * float(rng.choice([-1, 1])))
                # 1) Bins with painted house numbers + standard dustbins (print2_bin_num rear is -0.416 m -> place at 0.49 m!)
                if rng.random() < (0.30 if busy else 0.24):
                    use_num = rng.random() < 0.65
                    bm = m_binnum if use_num else (m_dustbin or m_wheelie or m_binnum)
                    off_b = 0.49 if bm == m_binnum else 0.40
                    b_xy = side_xy + n2 * (off_b * M)
                    if w.try_ground_prop(bm, b_xy, (wall_yaw + int(rng.integers(-2200, 2200))) & 65535, label='house_bin'):
                        counts['bin_numbered' if bm == m_binnum else 'bin_other'] += 1
                        cell10_count[c10] += 1
                # 2) Milk crates/bottles by front step (~1 in 6 houses)
                elif mod == house_door_mod and m_milk2 and rng.random() < 0.18:
                    mk_xy = side_xy + n2 * (0.32 * M)
                    if w.try_ground_prop(m_milk2, mk_xy, (wall_yaw + int(rng.integers(-3500, 3500))) & 65535, label='doorstep_milk'):
                        counts['milk_crate'] += 1
                        cell10_count[c10] += 1
                # 3) Estate agent For Sale / To Let square board (~1 in 25 houses)
                elif rng.random() < 0.05:
                    ekey = 'cx:for_sale' if rng.random() < 0.58 else 'cx:to_let'
                    if w.can_use_art(ekey, side_xy, 55.0):
                        es_xy = side_xy + n2 * (0.45 * M)
                        layer, cell, col_g, row_g = atlas[ekey]
                        tint = pack_tint(layer, cell, col_g, row_g, int(rng.integers(25, 80)))
                        es_yaw = (wall_yaw + int(rng.choice([-16384, 16384]) + rng.integers(-1800, 1800))) & 65535
                        if w.try_ground_prop(m_sqboard, es_xy, es_yaw, tint=tint, label='estate_board', art_key=ekey):
                            w.poster_by_key[ekey].append((float(es_xy[0]), float(es_xy[1])))
                            counts['estate_board'] += 1
                            cell10_count[c10] += 1
                # 4) Small residential notices (Beware of Dog, Polite Milkman, No Parking)
                if rng.random() < 0.08:
                    nkey = str(rng.choice(['cx:beware_dog', 'cx:polite', 'cx:no_parking', 'pic:no_parking']))
                    p_xy = side_xy + n2 * (0.03 * M)
                    p3 = np.array([p_xy[0], oy + float(rng.uniform(1.25, 1.55)) * M, p_xy[1]])
                    if w.place_poster(atlas, nkey, p3, n2, scale=0.55, style='full', min_dist_m=52.0, venue='house_notice', rng=rng):
                        counts['house_notice'] += 1
                # 5) Wall junction boxes & cables (~1 in 4 busy, ~1 in 5 quiet)
                if rng.random() < (0.34 if busy else 0.18):
                    wb_xy = side_xy + n2 * (0.015 * M)
                    wb_y = oy + float(rng.uniform(1.15, 1.65)) * M
                    wm = m_wbox if rng.random() < 0.62 else (m_ycable or m_meter or m_wbox)
                    w.place_wall_fixture(wm, np.array([wb_xy[0], wb_y, wb_xy[1]]), n2, label='wall_junction_cable')
                    counts['wall_box_cable'] += 1
                    cell10_count[c10] += 1

            # ---------------- WAREHOUSES / WORKSHOPS / GARAGES
            elif mod in mill_mods:
                if cell10_count[c10] >= limit10:
                    continue
                side_xy = cxy + along * (0.44 * cw * float(rng.choice([-1, 1])))
                if rng.random() < 0.32:
                    nkey = str(rng.choice(['pic:no_parking', 'cx:no_parking', 'pic:polite', 'pic:bill_posters', 'cx:enamel_rail']))
                    p_xy = side_xy + n2 * (0.03 * M)
                    p3 = np.array([p_xy[0], oy + float(rng.uniform(1.45, 1.85)) * M, p_xy[1]])
                    if w.place_poster(atlas, nkey, p3, n2, scale=0.78, style='full', min_dist_m=65.0, venue='mill_notice', rng=rng):
                        counts['mill_notice'] += 1
                if rng.random() < 0.35:
                    wb_xy = side_xy + n2 * (0.015 * M)
                    w.place_wall_fixture(m_wbox if rng.random() < 0.65 else (m_cable or m_wbox),
                                         np.array([wb_xy[0], oy + 1.40 * M, wb_xy[1]]), n2, label='mill_junction_box')
                    counts['wall_box_cable'] += 1
                    cell10_count[c10] += 1
                if rng.random() < 0.35 and (m_crates or m_sacks):
                    cr_xy = side_xy + n2 * (0.50 * M)
                    cm = m_sacks if (m_sacks and rng.random() < 0.45) else (m_crates or m_crate1)
                    if w.try_ground_prop(cm, cr_xy, (wall_yaw + int(rng.integers(-3500, 3500))) & 65535, label='mill_clutter'):
                        counts['mill_clutter'] += 1
                        cell10_count[c10] += 1

    # ------------------------------------------------------------------ G. Blank Flank Walls & Railway Bridge/Viaduct Walls
    # Inspect contiguous runs of blank/service/flank cells (not only all-65535 facades!) so bare gable walls
    # like 06_corner, 03_highstreet, 14_night, 15_wet, 10_backs, and railway bridge walls get weathered fly-posting & cable boxes!
    blank_mods = {65535} | {i for i, n in enumerate(facade.NAMES) if n.endswith('_blank') or n == 'service'}
    viaduct_idx = [w.head[3] + i for i, n in enumerate(w.names) if n.startswith('viaduct.')]
    v_xy = w.orig[np.isin(w.orig['mesh'], viaduct_idx) & (w.orig['far'] > 0)]['p'][:, [0, 2]]
    v_tree = cKDTree(v_xy) if len(v_xy) else None

    for fi in f_order:
        f = w.facd[fi]
        if f['rows'] != 1 or f['cell'][1] < 900:
            continue
        cols = int(f['cols'])
        g0 = int(f['grid'])
        ox, oy, oz = float(f['o'][0]), float(f['o'][1]), float(f['o'][2])
        along = f['along'].astype(float)
        n2 = np.array([along[1], -along[0]])
        cw = float(f['cell'][0])
        busy = is_busy_zone(ox / 1024.0, oz / 1024.0)

        # Extract contiguous runs of blank/flank cells along this ground-floor facade
        runs = []
        r0 = None
        for k in range(cols + 1):
            is_b = (k < cols) and (int(w.grid[g0 + k]) in blank_mods)
            if is_b and r0 is None:
                r0 = k
            elif not is_b and r0 is not None:
                runs.append((r0, k))
                r0 = None

        for a_k, b_k in runs:
            span = (b_k - a_k) * cw
            if span < 1.8 * M:
                continue
            r_ox = ox + along[0] * (a_k * cw)
            r_oz = oz + along[1] * (a_k * cw)
            mid_xy = np.array([r_ox, r_oz]) + along * (span * 0.5) + n2 * (0.45 * M)
            if sh.distance(sh.Point(mid_xy), w.walk[w.walk_tree.nearest(sh.Point(mid_xy))]) > 8.0 * M:
                continue
            gy = float(heights(w.s, mid_xy)[0])
            if abs(gy - oy) > 1.2 * M:
                continue
            near_rail = v_tree is not None and v_tree.query(mid_xy)[0] < 32.0 * M
            if not busy and not near_rail and rng.random() > 0.30:
                continue

            # 1) Wall junction box & clipped cables on flank wall
            if rng.random() < (0.68 if busy else 0.35):
                lx = float(rng.uniform(0.55 * M, max(0.60 * M, span - 0.55 * M)))
                w_xy = np.array([r_ox, r_oz]) + along * lx + n2 * (0.025 * M)
                w.place_wall_fixture(m_wbox, np.array([w_xy[0], gy + float(rng.uniform(1.15, 1.55)) * M, w_xy[1]]), n2, label='flank_wall_box')
                counts['wall_box_cable'] += 1

            # 2) Numbered bin, cable cabinet, or milk crate/sack tucked neatly against a wide busy flank wall
            if busy and span >= 2.2 * M:
                fyaw = yaw_from_normal(n2[0], n2[1])
                for frac, bm in ((0.22, m_binnum if rng.random() < 0.60 else m_cab),
                                 (0.78, m_milk if rng.random() < 0.55 else m_stoptap)):
                    if bm is None or rng.random() > 0.62:
                        continue
                    off_w = 0.50 if bm == m_binnum else (0.34 if bm == m_cab else 0.42)
                    fl_xy = np.array([r_ox, r_oz]) + along * (span * frac) + n2 * (off_w * M)
                    is_fl = (bm == m_stoptap)
                    if w.try_ground_prop(bm, fl_xy, fyaw, flush=is_fl,
                                         tint=rgb(62, 66, 64) if is_fl else 0xffffffff, label='flank_clutter'):
                        k_lbl = 'bin_numbered' if bm == m_binnum else ('cable_cabinet' if bm == m_cab else ('stop_tap' if is_fl else 'milk_crate'))
                        counts[k_lbl] += 1

            # 3) Fly-posted posters & notices (1 to 3 spaced cleanly along the flank wall / railway wall)
            if near_rail:
                pool = ['cx:enamel_rail', 'pic:bill_posters', 'cx:bill_posters', 'pic:circus', 'cx:rave_jun',
                        'cx:bypass_may', 'pic:coach', 'cx:record_apr', 'cx:blood_jun', 'pic:jumble']
                n_try = 3 if span > 3.8 * M else 2
            else:
                pool = dated_may_active + dated_may_torn + commercial + ['pic:bill_posters', 'cx:bill_posters', 'pic:no_parking', 'cx:enamel_tea', 'cx:enamel_tobacco']
                n_try = 3 if (busy and span > 4.6 * M) else (2 if (busy and span > 2.4 * M) else 1)
            for pi_s in range(n_try):
                lx = span * ((pi_s + 0.5) / n_try) + float(rng.uniform(-0.28, 0.28)) * M
                lx = max(0.50 * M, min(span - 0.50 * M, lx))
                p_xy = np.array([r_ox, r_oz]) + along * lx + n2 * (0.030 * M)
                p3 = np.array([p_xy[0], gy + float(rng.uniform(1.32, 1.68)) * M, p_xy[1]])
                placed_k = None
                for key in rng.permutation(pool)[:8]:
                    style = 'over' if (rng.random() < 0.55 and key not in ENAMEL_KEYS and not key.startswith(('pic:bill', 'cx:bill', 'pic:no_', 'cx:no_'))) else 'full'
                    sc = float(rng.uniform(0.92, 1.18)) if near_rail else float(rng.uniform(0.82, 1.08))
                    if w.place_poster(atlas, str(key), p3, n2, scale=sc, style=style, min_dist_m=44.0,
                                      venue='rail_wall' if near_rail else 'flank_wall', rng=rng):
                        counts['rail_poster' if near_rail else 'flank_poster'] += 1
                        placed_k = str(key)
                        break
                # Bind a disjoint Autumn/Dec poster to busy/rail walls so Sep & Dec views also show posters!
                if (busy or near_rail) and placed_k in DATES and rng.random() < 0.78:
                    for dkey in rng.permutation(dated_dec_active + dated_sep_active)[:6]:
                        if w.place_poster(atlas, str(dkey), p3, n2, scale=0.95, style='over', min_dist_m=44.0,
                                          venue='rail_season' if near_rail else 'flank_season', rng=rng):
                            counts['poster_season'] += 1
                            break

    # ------------------------------------------------------------------ H. Street-Edge Clutter: Grey Cable Cabinets, Drain Gullies, Stop-Taps, Small Clutter
    # Work systematically along kerb edges!
    kerbs = list(w.kerbs)
    rng.shuffle(kerbs)
    # Prioritize busy streets first so every busy street hits 8-12 items per 10 m
    kerbs.sort(key=lambda item: not is_busy_zone(float(item[0][0]) / 1024.0, float(item[0][1]) / 1024.0))

    def _grid_far(grid_d, pt, sep):
        gx, gz = int(pt[0] // sep), int(pt[1] // sep)
        s2 = sep * sep
        for a in range(gx - 1, gx + 2):
            for b in range(gz - 1, gz + 2):
                for q in grid_d.get((a, b), ()):
                    if (pt[0] - q[0]) ** 2 + (pt[1] - q[1]) ** 2 < s2:
                        return False
        return True

    def _grid_add(grid_d, pt, sep):
        grid_d[(int(pt[0] // sep), int(pt[1] // sep))].append(pt)

    cab_grid = defaultdict(list)
    gully_grid = defaultdict(list)
    stoptap_grid = defaultdict(list)

    for mid, kn, _ in kerbs:
        u_blk, v_blk = float(mid[0]) / 1024.0, float(mid[1]) / 1024.0
        busy = is_busy_zone(u_blk, v_blk)
        c10 = cell10(mid)
        limit10 = 15 if busy else 5

        # kn points OUT from kerb toward carriageway. -kn points IN onto pavement!
        pave_in = -kn
        kyaw = yaw_from_normal(kn[0], kn[1])  # faces road

        # 1) Drain gullies flush in road gutter channel (every ~10 m on busy streets, ~20 m on quiet)
        g_sep = (9.5 if busy else 19.0) * M
        if m_drain and _grid_far(gully_grid, mid, g_sep):
            g_xy = mid + kn * (0.28 * M)
            gm = m_drain if rng.random() < 0.72 else (m_grating or m_drain)
            if w.try_ground_prop(gm, g_xy, kyaw, flush=True, road_edge=True, label='drain_gully'):
                _grid_add(gully_grid, mid, g_sep)
                counts['drain_gully'] += 1
                cell10_count[c10] += 1

        # 2) Stop-tap covers & coal holes flush on pavement service strip (every ~5.5 m busy, ~12 m quiet)
        st_sep = (5.5 if busy else 12.0) * M
        if m_stoptap and cell10_count[c10] < limit10 and _grid_far(stoptap_grid, mid, st_sep):
            st_xy = mid + pave_in * (float(rng.uniform(0.36, 0.72)) * M)
            sm = m_stoptap if rng.random() < 0.75 else (m_coal or m_stoptap)
            st_tint = rgb(62, 66, 64) if sm == m_stoptap else 0xffffffff
            if w.try_ground_prop(sm, st_xy, kyaw, tint=st_tint, flush=True, label='stop_tap'):
                _grid_add(stoptap_grid, mid, st_sep)
                counts['stop_tap'] += 1
                cell10_count[c10] += 1

        # 3) Grey steel telecom/cable cabinets (1 every ~24 m on busy streets, ~50 m on quiet)
        cab_sep = (24.0 if busy else 50.0) * M
        if cell10_count[c10] < limit10 and _grid_far(cab_grid, mid, cab_sep):
            for off_in, face_n in [(0.42, kn), (2.25, kn)]:
                c_xy = mid + pave_in * (off_in * M)
                cyaw = yaw_from_normal(face_n[0], face_n[1])
                if w.try_ground_prop(m_cab, c_xy, cyaw, label='grey_cable_cabinet'):
                    _grid_add(cab_grid, c_xy, cab_sep)
                    counts['cable_cabinet'] += 1
                    cell10_count[c10] += 1
                    break

        # 4) Small gutter/kerb micro-clutter (leaves, butts along kerb strip)
        if cell10_count[c10] < limit10 and rng.random() < (0.35 if busy else 0.10):
            cl_xy = mid + pave_in * (float(rng.uniform(0.22, 0.44)) * M)
            cm = m_leaves if (m_leaves and rng.random() < 0.65) else m_butts
            if cm and w.try_ground_prop(cm, cl_xy, int(rng.integers(0, 65535)), flush=True, label='gutter_micro'):
                counts['gutter_micro'] += 1
                cell10_count[c10] += 1

        # Cap total additions safely so file stays lean and fast
        if len(w.adds) > 15000:
            break

    print('Placed counts:', dict(sorted(counts.items())), flush=True)
    print(f'Total new THNG entries: {len(w.adds)}', flush=True)


def reindex_and_save(head, order, sec, original, adds, old_dir, new_dir):
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    extra = np.array(adds, THING)
    cells = np.clip((extra['p'][:, [0, 2]] / 32768.0).astype(int), 0, 15)
    ids = np.repeat(np.arange(256), chunks['things'][:, 1])
    ids = np.r_[ids, np.full(len(original) - len(ids), 256), cells[:, 0] * 16 + cells[:, 1]]
    perm = np.argsort(ids, kind='stable')
    remap = np.argsort(perm)[:len(original)]
    edges = np.searchsorted(ids[perm], np.arange(257))
    chunks['things'] = np.stack((edges[:-1], np.diff(edges)), 1)
    table = np.concatenate((original, extra))[perm]
    assert np.array_equal(table[remap], original)
    meshes = np.frombuffer(sec[b'MESH'], MESH)
    for chunk in chunks:
        i, n = chunk['things']
        if n:
            t = table[i:i + n]
            m = meshes[t['mesh']]
            reach = np.linalg.norm(t['p'] - chunk['c'], axis=1) + (np.linalg.norm(m['c'], axis=1) + m['r']) * t['scale'] / 4096.0
            chunk['pad'] = max(int(chunk['pad']), int(np.ceil(reach.max() - chunk['r'])))
    sec[b'THNG'] = table.tobytes()
    sec[b'CHNK'] = chunks.tobytes()
    for tag, stride, col, bit in ((b'ROOM', 21, -1, 0), (b'HOLD', 12, 10, 1 << 31), (b'CFIT', 1, 0, 0)):
        if tag not in sec:
            continue
        data = np.frombuffer(sec[tag], '<u4').copy().reshape(-1, stride)
        refs = data[:, col]
        active = (refs >= bit) & (refs != 0xffffffff)
        old_i = refs[active] - bit
        refs[active] = remap[old_i] + bit
        assert np.array_equal(table[refs[active] - bit], original[old_i])
        sec[tag] = data.tobytes()
    finds = old_dir / 'finds.json'
    if finds.exists():
        records = json.loads(finds.read_text('utf8'))
        for f in records:
            f['thing'] = int(remap[f['thing']])
        tmp_f = new_dir / 'finds.json.new'
        tmp_f.write_text(json.dumps(records, indent=2) + '\n', encoding='utf8', newline='\n')
        os.replace(tmp_f, new_dir / 'finds.json')
    save_trc(new_dir / 'city.trc', head, order, sec)


def main(old, new, root='build/street'):
    old, new, root = Path(old), Path(new), Path(root)
    if old.resolve() == new.resolve():
        raise ValueError('OLD and NEW must be separate folders')
    new.mkdir(parents=True, exist_ok=True)
    head, order, sec = load_trc(old / 'city.trc')
    if b'print2_poster\0' in sec[b'PNAM']:
        print('fit_s_print2 already fitted in OLD; skipping')
        return
    atlas = build_street_tex(old / 'street.tex', new / 'street.tex', root, new)
    refresh_city_tex_posters(old / 'city.tex', new / 'city.tex', root, new)
    new_info = register_models(head, sec)
    w = World(head, sec, new_info)
    place_all(w, atlas)
    reindex_and_save(head, order, sec, w.orig, w.adds, old, new)
    man = new / 'print2_manifest.json.new'
    man.write_text(json.dumps(w.manifest, indent=1) + '\n', encoding='utf8', newline='\n')
    os.replace(man, new / 'print2_manifest.json')
    print('fit_s_print2 DONE ->', new, flush=True)


if __name__ == '__main__':
    main(*sys.argv[1:])
