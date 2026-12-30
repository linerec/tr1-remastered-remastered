"""run.py places_under OLD NEW [words.json] refits a finished city and rooms pair."""
import os
import sys
import math
import struct
import zlib
import hashlib
from pathlib import Path

import numpy as np
import rooms
import lotsof
import kit
import room_paint
import paint_under
import things_under as stock
from kit import M, rgb
from room_kit import Site, RoomKit, FRONT, WALL, SHINY, ALWAYS, LIT
import paint_deep
from things_under import board, cage, JADE, TRIM, MILK, OAK, BULB, NEON, RED, INK, GOLD, STEEL

PLACES = {}  # requires the final street, not part of the town bake
FRONTS = (19484, 23374)
TILE = ('ku_wine', 'ku_jade')
DEEP = -5000.


def band(k, i, left, right, top):
    for a, b, key in [(0, .16, 'ku_soot'), (.16, .96, TILE[i]), (.96, 1.12, 'ku_ivory'),
                      (1.12, 1.28, TILE[i]), (1.28, top-.16, 'ku_ivory'), (top-.16, top, TILE[i])]:
        with k.papered(key, 1.28, shiny=True):
            k.rect(left, a, right, b, 0, None)
    k.box(left, .95, -.01, right, 1, .025, TRIM[i])


def tube(k, x, y, z, power=1.):
    with k.at(x, y, z):
        k.box(-.85, 0, -.18, .85, .11, .18, STEEL)
        for s in (-1, 1):
            k.tube([(-.76, -.04, s*.076), (.76, -.04, s*.076)], .042, NEON, 8, ao=.46)
            k.lamp(s*.47, -.14, 0, (.98*power, 1.08*power, power), .15)


def passage(k, i):
    # The lift car at this end faces down the passage.
    with k.at(z=-2.1, turn=180):
        band(k, i, -2.45, -.9, 3)
        band(k, i, .9, 2.45, 3)
        k.box(-.92, 2.61, -.2, .92, 3, 0, MILK)
        board(k, 'ku_steps', -1.72, 2.31, .07, 1.25, .26)
        k.box(-2.28, 0, 0, -1.16, 2.09, .05, OAK)
        for a in (-2.12, -1.64):
            k.box(a, .13, .05, a+.35, 1.95, .074, INK)
            k.box(a+.02, .15, .074, a+.33, 1.93, .08, OAK)
        k.box(-1.38, .91, .08, -1.30, 1, .16, GOLD)
        k.use('ku_steps', -1.72, 1, .05, 1.42)
    cage(k, 0, -2.1, 180, 'ku_h'+str(i))
    k.solid(-2.55, -2.1, -.8, -.3, 0, 3.5, True)
    k.solid(.8, -2.1, 2.55, -.3, 0, 3.5, True)
    k.floor(-2.45, -6, 2.45, -.35, 3, MILK, up=False)
    for s in (-1, 1):
        with k.at(s*2.45, 0, -4.05, turn=-90*s):
            band(k, i, -1.95, 1.95, 3)
            k.solid(-2.1, -.4, 2, 0, 0, 4, True)
            if s<0:
                k.box(-.75, 0, 0, .47, 2.15, .06, INK)
                k.box(-.66, .02, .06, .38, 2.05, .075, JADE)
                board(k, 'ku_shut', -.14, 1.61, .09, .77, .18)
                k.tube([(.19, .84, .12), (.19, 1.13, .12)], .034, GOLD)
                k.use('ku_private', -.14, 1, .09, 1.35)
            else:
                board(k, 'ku_map', 0, 1.62, .06, 2.2, .8)
    tube(k, 0, 2.85, -3.94, 1.6)
    board(k, 'ku_head'+str(1-i), 0, 2.52, -5.78, 2.62, .4)
    board(k, 'ku_way', 0, 2.52, -5.88, 2.62, .4, 180)


def deep_room(w, d, h):
    site = Site(w, d, h, -w/2, w/2, 0, h, 0, 999)
    k = RoomKit(site)
    k.marks['height'] = h
    k.tread((-w/2-1, 0, -d/2-.35), (w/2+1, 0, -d/2-.35), d/2+1, 2, 257)
    for x in (-w/2, w/2):
        k.solid(x-.13, -d-.6, x+.13, 0, -1, h, True)
    for z in (-.35, -d-.35):
        k.solid(-w/2, z-.13, w/2, z+.13, -1, h, True)
    return k


# Append to TRROOMS2 without re-baking or re-compressing the other houses' pictures.
def unpack(data, pos, size, stride, how, blocks):
    chunks = []
    start = pos+blocks*4
    for length in struct.unpack_from(f'<{blocks}I', data, pos):
        chunks.append(zlib.decompress(data[start:start+length], -15))
        start += length
    raw = b''.join(chunks)
    assert len(raw) == size
    if not how:
        return raw
    a = np.frombuffer(raw, 'u1').reshape(stride, -1).T.copy()
    if how == 1:
        return np.cumsum(a, axis=0, dtype='u1').tobytes()
    v = a.view('<u4')
    return np.cumsum((v >> 1) ^ (0-(v & 1)), dtype='<u4').tobytes()


def add_mips(a, b, n, m, side, levels, stride):
    out = []
    j = k = 0
    for level in range(levels):
        length = max(1, (side >> level)//4)**2*stride
        out += [a[j:j+length*n], b[k:k+length*m]]
        j += length*n
        k += length*m
    assert j == len(a) and k == len(b)
    return b''.join(out)


def append(path, dst, builds, models, words, pack_room=None, deep_light=None):
    from textures import encode
    data = path.read_bytes()
    magic, count, side, sheets, tiles, count0, cube = struct.unpack_from('<8s6I', data)
    assert magic == b'TRROOMS2' and side == 512 and cube == 64 and count0+len(builds) <= rooms.most_rooms()
    sec = {}
    for j in range(count):
        name, stride, pos, size, how, blocks = struct.unpack_from('<4sIQQII', data, 32+j*32)
        sec[name.decode()] = (stride, unpack(data, pos, size, stride, how, blocks))
    # What is seen from the street or in a booking hall comes first: deep_split leaves the town every picture up to the last it uses.
    top = [k for n, k in builds.items() if n.startswith('ku_h') or not n.startswith(('kd_', 'ku_', 'kc_', 'kt_'))]
    near = {c[0] for k in top for c in k.copies} | {n for n in models if n.startswith(('ku_', 'tr_find', 'line_shelf'))}
    used = lambda kits: {t['pic'] for k in kits for t in k.tag if t['pic']}
    pics = used([*top, *(models[n] for n in near if n in models)])
    rest = used([*builds.values(), *models.values()])-pics
    layers, art, tl, repeat = [], {}, [], {}
    for some in (pics, rest):
        q, where = room_paint.sheet({n for kind, n in some if kind == 'pic'})
        art.update({n: (i+len(layers), *box) for n, (i, *box) in where.items()})
        layers = [*layers, *q]
        q, where = room_paint.tiles({n for kind, n in some if kind == 'tile'})
        repeat.update({n: i+len(tl) for n, i in where.items()})
        tl = [*tl, *q]
        print('sheets', len(layers), 'tiles', len(tl), 'with those of the town' if some is pics else 'with those below', flush=True)
    print('new sheets', len(layers), 'tiles', len(tl), flush=True)
    assert tiles+len(tl) <= 255 and sheets+len(layers) <= 255
    types = dict(DRAW=rooms.DRAW, MODL=rooms.MODEL, COPY=rooms.COPY, PLAN=rooms.PLAN, LAMP=rooms.LAMP,
                 WIND=rooms.WINDOW, SEAT=rooms.SEAT, LEAF=rooms.LEAF, USES=rooms.USE, HOUR=rooms.HOURS, CUPS=rooms.CUP)
    if 'WORK' in sec or any(k.works for k in builds.values()):
        types['WORK'] = rooms.WORK
        sec.setdefault('WORK', (rooms.WORK.itemsize, b''))
    out = {n: list(np.frombuffer(sec[n][1], t)) for n, t in types.items()}
    out.update(VERT=[], INDX=[], LGHT=[], CUBE=[], models={}, nv=len(sec['VERT'][1])//24, ni=len(sec['INDX'][1])//4,
               AIR0=bytearray(sec['AIR0'][1]), NAVG=bytearray(sec['NAVG'][1]),
               sheets={n: (i+sheets, *box) for n, (i, *box) in art.items()}, tiles={n: t+tiles for n, t in repeat.items()})
    for name, model in models.items():
        out['models'][name] = len(out['MODL'])
        if name == 'kt_fogbox':  # railway signals: separate pass for the glass
            from signal_boxes import pack_model
            out['MODL'].append(pack_model(out, name, model))
            continue
        vs, ts, offset = [], [], 0
        for t, p, normal, ao, uv, tri in model.pieces():
            vs.append(rooms.corners(t, p, normal, ao, uv, None, out['sheets'], out['tiles']))
            ts.append(tri+offset)
            offset += len(p)
        start, length, base = rooms.store(out, vs, ts, None, 0, -1)
        out['models'][name] = len(out['MODL'])
        radius = max(np.linalg.norm(p, axis=1).max() for t, p, *_ in model.pieces())
        out['MODL'].append(np.array((name.encode(), start, length, 0, 0, base, radius, 0, 0), rooms.MODEL))
    things = {n: [(t, p, normal, tri, uv, ao) for t, p, normal, ao, uv, tri in model.pieces()]
              for n, model in models.items() if any(c[0] == n for k in builds.values() for c in k.copies)}
    for name, k in builds.items():
        print(name, flush=True)
        if pack_room:
            pack_room(name, k, out)
            continue
        light = rooms.bake(name, k, k.site, things, True, lambda s: print(s, flush=True))
        if deep_light is not None:
            assert rooms.SIDE == 2*side
            deep_light[name] = np.stack([rooms.room_bake.bc6(q) for q in light.pics])
            light.pics = [q.reshape(side, 2, side, 2, 3).mean((1, 3)) for q in light.pics]
        if name not in ('ku_h0', 'ku_h1') and not name.startswith('kc_'):
            for q in (light.air[1], light.pics[1], light.cube[1]):
                q.fill(0)
        rooms.pack(name, dict(kind='works', hours=[(0, 28)]*7), k, k.site, light, {}, out)
    for n, t in types.items():
        sec[n] = (t.itemsize, np.array(out[n], t).tobytes())
    for n in ('VERT', 'INDX', 'LGHT', 'CUBE'):
        sec[n] = (sec[n][0], sec[n][1]+b''.join(out[n]))
    for n in ('AIR0', 'NAVG'):
        sec[n] = (sec[n][0], bytes(out[n]))
    sec['WORD'] = (1, sec['WORD'][1].rstrip(b'\0')+b'\n'+words.encode()+b'\n\0')
    for n, pics, old, dim, levels in [('SHEE', layers, sheets, 1024, 8), ('TILE', tl, tiles, 512, 10)]:
        if not pics:
            continue
        stride, raw = sec[n]
        key = hashlib.sha1(b''.join(p.tobytes() for p in pics)).hexdigest()
        cache = kit.CACHE/f'under_{stride}_{key}.bin'
        if not cache.exists():
            conv = os.environ.get('TEXCONV') or str(Path.home()/'tools/texconv/texconv.exe')
            enc = encode([q.convert('RGBA') for q in pics], conv, True, 'BC7' if stride == 16 else 'BC1', stride)
            cache.write_bytes(b''.join(q[m] for m in range(levels) for q in enc))
        sec[n] = (stride, add_mips(raw, cache.read_bytes(), old, len(pics), dim, levels, stride))
    count = len(sec)
    dst.unlink(missing_ok=True)                   # it may be one and the same file as another folder's
    with dst.open('wb') as f:
        f.write(struct.pack('<8s6I', magic, count, side, sheets+len(layers), tiles+len(tl), count0+len(builds), cube))
        f.write(bytes(count*32))
        table = []
        for n, (stride, raw) in sec.items():
            f.write(bytes(-f.tell()%16))
            how, packed, blocks = rooms.squeeze(n.encode(), stride, raw)
            table.append(struct.pack('<4sIQQII', n.encode(), stride, f.tell(), len(raw), how, blocks))
            f.write(packed)
        f.seek(32)
        f.write(b''.join(table))


def bench(k, x, z):
    with k.at(x, 0, z, turn=180):
        for a in (-1.22, 0, 1.22):
            for b in (.12, .52):
                k.box(a-.04, .01, b-.04, a+.04, .5, b+.04, INK)
            k.box(a-.05, .40, .07, a+.05, .46, .6, INK)
            k.box(a-.035, .45, .08, a+.035, 1.06, .16, INK)
            k.tube([(a, .5, .5), (a, .69, .5), (a, .69, .13)], .029, GOLD)
        for j in range(5):
            k.box(-1.4, .46, .13+j*.096, 1.4, .505, .215+j*.096, OAK, bevel=.008)
            k.box(-1.4, .56+j*.105, .16, 1.4, .65+j*.105, .215, OAK, bevel=.008)
        k.solid(-1.39, 0, 1.39, .6, 0, 1)


def platform(i):
    k = deep_room(27, 14, 6.3)
    passage(k, i)
    with k.papered('ku_flags', 1.44):
        k.floor(-13.5, -10.26, 13.5, -.35, 0, None)
    k.box(-13.5, -.82, -10.4, 13.5, 0, -10.26, MILK)
    k.solid(-13.6, -10.57, 13.6, -10.29, -1, 6.3, True)
    k.box(-13.6, -.84, -14.4, 13.6, -.82, -10.4, INK)
    for x in np.arange(-13.3, 13.45, .58):
        k.box(x-.1, -.82, -13.7, x+.1, -.73, -10.63, OAK)
    for z in (-11.08, -11.6, -13.04, -13.56):
        k.box(-13.6, -.73, z-.046, 13.6, -.58, z+.046, STEEL)
    k.floor(-13.5, -10.03, 13.5, -9.95, .004, GOLD)
    for x in (-9, -3, 3, 9):
        with k.at(x, 0, -10.17):
            k.lying('ku_gap', -.67, -.079, .67, .079, .005, turn=2)
    with k.at(z=-6, turn=180):
        band(k, i, 2.45, 13.5, 2.32)
        band(k, i, -13.5, -2.45, 2.32)
        for s in (-1, 1):
            k.solid(2.45*s, -5.7, 13.6*s, 0, -1, 6, True)
            board(k, 'ku_'+str(i), 7*s, 1.74, .085, 3.5, .55)
            for x in (4.56, 9.44, 11.76):
                board(k, 'ku_art'+str(int(x+s)%2), x*s, 1.41, .064, .97, 1.46)
            board(k, 'ku_ban', 7*s, 1.23, .069, .77, .16)
    # Elliptical lining. Keep tile widths in metres over the crown.
    def arc(x, a, r=4.16):
        return [x, 2.32+.91*r*math.sin(a), -10.16+r*math.cos(a)]
    for j in range(32):
        a, b = math.pi*j/32, math.pi*(j+1)/32
        key = TILE[i] if j in (1, 3, 28, 30) else 'ku_ivory' if j<22 else 'ku_soot'
        with k.papered(key, 1.28, shiny=True):
            k.poly([arc(-13.5, a), arc(13.5, a), arc(13.5, b), arc(-13.5, b)][::-1], None)
    for x in (-12, -8, -4, 0, 4, 8, 12):
        k.tube([arc(x, a, 4.14) for a in np.linspace(0, math.pi, 33)], .044, TRIM[i])
        k.tube([(x, 3.32, -8.1), (x, 5.7, -8.1)], .024, INK)
        tube(k, x, 3.25, -8.1, 1.7)
    for y in (3.31, 3.37, 3.43):
        k.tube([(-13.5, y, -8.1), (13.5, y, -8.1)], .031, INK)
    with k.papered('ku_soot', 1.6):
        k.rect(-13.5, -.88, 13.5, 2.32, -14.32, None)
    for j in range(8):
        y = .48+.12*j
        k.tube([(-13.5, y, -14.14), (13.5, y, -14.14)], .045, INK if j!=3 else RED)
    for s in (-1, 1):
        with k.at(s*13.5, 0, -10.16, turn=-90*s):
            k.rect(-5, -.9, 5, 6.5, 0, ('gloss', rgb(6, 7, 9)))
            with k.at(z=.02):
                band(k, i, *sorted((s*.03, s*4.16)), 3.11)
                board(k, 'ku_way', s*2.16, 1.7, .06, 2.47, .46)
        bench(k, 7*s, -6.12)
        k.use('ku_board', s*3, 1.1, -10.32, 1.87)
        for y in (2.46, 2.53, 2.60):
            k.tube([(s*2.49, y, -6.08), (s*13.5, y, -6.08)], .024, INK)
    k.use('ku_edge', -12.6, 1, -10.15, 1.6)
    # Amber display, read from either end of the platform.
    for s in (-1, 1):
        with k.at(s*4, 0, -8, turn=s*90):
            k.box(-1.4, 2.34, -.19, 1.4, 2.93, 0, INK, bevel=.04)
            for x in (-1, 1):
                k.tube([(x, 2.9, -.1), (x, 3.35, -.1)], .023, STEEL)
            board(k, 'ku_way', 0, 2.65, -.20, 2.53, .4, 180)
    with k.at(-3.37, 0, -6.18, turn=180):
        k.box(-.46, 0, -.12, .46, 1.82, .52, RED, bevel=.045)
        board(k, 'ku_choc', 0, 1.61, .53, .79, .19)
        k.box(-.39, .57, .52, .39, 1.43, .54, INK)
        for j in range(3):
            for l in range(4):
                x, y = -.33+l*.17, .87+j*.18
                k.box(x, y, .54, x+.14, y+.13, .56, (MILK, RED, GOLD, JADE)[l])
                k.box(x+.02, y-.04, .56, x+.12, y-.01, .585, STEEL)
        k.box(-.33, .29, .52, .33, .46, .6, INK)
        k.solid(-.46, -.12, .46, .6, 0, 1.86)
        k.use('ku_sweet', 0, 1.1, .56, 1.24)
    with k.at(3.39, 0, -6.18, turn=180):
        board(k, 'ku_fire', 0, 1.29, .06, .7, .15)
        for x in (-.21, .21):
            k.lathe([(.12, .11), (.19, .42), (.17, .42), (.12, .21)], 12, RED, (x, 0, .23))
            k.tube([(x-.18, .4, .23), (x, .68, .23), (x+.18, .4, .23)], .015, STEEL)
        k.solid(-.44, 0, .44, .42, 0, .65)
    # A battered open case and coins at the busker's feet.
    k.box(10.02, 0, -7.62, 11, .1, -7.24, OAK, bevel=.04)
    k.box(10.05, .1, -7.59, 10.97, .11, -7.27, RED)
    for j in range(8):
        x = 10.22+j*.078
        k.lathe([(.022, 0), (.022, .009)], 8, GOLD, (x, .11, -7.43+.08*math.sin(j*4)))
    return k


def carriage():
    k = deep_room(15, 7, 3.4)
    k.floor(-7.5, -7.4, 7.5, -.33, -.1, INK)
    k.floor(-7.5, -5.35, 7.5, -2.35, 0, 'rubber')
    k.floor(-7.5, -7.4, 7.5, -.33, 3.4, INK, up=False)
    for s in (-1, 1):
        with k.at(z=-3.85, turn=90+90*s):
            k.rect(-7.51, -.11, 7.51, 3.41, -3.5, ('gloss', rgb(7, 9, 12)))
            k.box(-7.5, 0, -1.52, 7.5, .83, -1.43, OAK)
            k.box(-7.5, 1.94, -1.52, 7.5, 2.52, -1.43, MILK)
            k.box(-7.5, .80, -1.49, 7.5, .88, -1.36, GOLD)
            k.solid(-7.5, -1.6, 7.5, -1.4, 0, 3, True)
            for x in (-7.4, -5.55, -3.78, -2.22, -.74, .74, 2.22, 3.78, 5.55, 7.4):
                k.box(x-.096, .85, -1.5, x+.096, 2.01, -1.415, INK)
                k.box(x-.07, .82, -1.42, x+.07, 2.38, -1.386, OAK)
            k.tube([(-7.5, 1.72, -1.48), (7.5, 1.72, -1.48)], .021, STEEL)
            for x in (-5.63, 0, 5.63):
                board(k, 'ku_map', x, 2.135, -1.36, 1.54, .31)
                w = 2.12 if not x else 1.71
                k.solid(x-w, -1.47, x+w, -.82, 0, .96)
                k.box(x-w, .04, -1.44, x+w, .36, -.92, OAK)
                with k.papered('ku_plush', .54):
                    k.box(x-w, .36, -1.39, x+w, .5, -.81, None, bevel=.046)
                    k.box(x-w, .49, -1.39, x+w, .98, -1.26, None, bevel=.043)
                for e in (-1, 1):
                    a = x+e*w
                    k.tube([(a, .46, -.86), (a, 2.36, -.86)], .032, GOLD, 8)
                    k.tube([(a, .46, -.86), (a, .69, -.86), (a, .69, -1.35)], .033, STEEL)
            k.tube([(-7.49, 2.23, -.76), (7.49, 2.23, -.76)], .025, STEEL)
            for x in np.arange(-7, 7.1, .8):
                k.tube([(x-.08, 2.24, -.76), (x-.12, 1.98, -.76), (x+.12, 1.98, -.76), (x+.08, 2.24, -.76)], .016, OAK)
                k.tube([(x-.12, 1.98, -.76), (x+.12, 1.98, -.76)], .032, MILK)
            for x in (-3, 3):
                for e in (-1, 1):
                    a = x+e*.35
                    k.box(a-.35, .02, -1.39, a+.35, .98, -1.35, RED)
                    for b in (a-.31, a+.31):
                        k.box(b-.04, .03, -1.42, b+.04, 2.03, -1.34, RED)
                board(k, 'ku_ban', x, 2.124, -1.36, .76, .16)
        with k.at(x=-7.49*s, z=-3.85, turn=90*s):
            k.rect(-3.6, -.1, 3.6, 3.4, 0, INK)
            k.box(-1.5, 0, 0, 1.5, 2.4, .06, OAK)
            k.box(-.51, .03, .06, .51, 2.18, .1, MILK)
            k.box(-.42, .95, .1, .42, 2.09, .11, INK)
            board(k, 'ku_k', 0, .54, .13, .28, .36)
        k.box(-7.5, 2.3, -3.85+s*.98-.51, 7.5, 2.42, -3.85+s*.98+.51, MILK)
        k.box(-7.5, 2.28, -3.85+s*.54-.046, 7.5, 2.32, -3.85+s*.54+.046, OAK)
    k.box(-7.5, 2.42, -5.35, 7.5, 2.5, -2.35, MILK)
    for j in range(-6, 7, 2):
        k.box(j-.94, 2.36, -4.1, j+.94, 2.42, -3.6, BULB, ao=.34)
        k.lamp(j, 2.25, -3.85, (1.4, 1.13, .86), .29)
    k.box(-.12, 2.28, -4.17, .12, 2.42, -4, INK)
    k.box(-.064, 2.269, -4.14, .064, 2.28, -4.03, ('gloss', rgb(101, 15, 8), ALWAYS))
    k.use('ku_exit', -3, 1, -3.85, 9)
    return k


def refit(src, dst, script=None):
    src, dst = Path(src), Path(dst)
    if src.resolve() == dst.resolve():
        raise ValueError('Give the refit its own folder')
    dst.mkdir(exist_ok=True, parents=True)
    town = lotsof.Town(src/'city.trc')
    existing = town.get(b'ROOM', rooms.ROW)
    if any(n.startswith(b'ku_') for n in existing['name']):
        raise ValueError('Begin with the street without the line')
    lots = {q.front: q for q in town.lots() if q.front in FRONTS}
    decks, above, below, builds = [], [], [], {}
    def install(n, q, f, k, street=False):
        s = k.site
        print(n, 'origin', f(0, 0, 0), 'along', q.d, 'door', s.door, 'height', s.h, flush=True)
        decks.append((n.encode(), f(0, 0, 0), q.d, s.w, s.d, k.marks['height'], q.front if street else 0,
                      q.cell if street else 0, len(q.names) if street else 0, -1, s.door, 6, 0, 0, -1))
        if street:
            above.append((q, s, f, k))
        else:
            below.append((q._replace(prism=-1, low=-30000), s, f, k))
        builds[n] = k
    for i, front in enumerate(FRONTS):
        q = lots[front]
        assert front not in existing['front'] and q.low < q.base+100
        _, s, mid, floor = rooms.site(town, q, dict(size=(10.5, 8.6, 3)))
        assert s.w >= 10.49 and s.d >= 8.59
        s.door = 0.
        install('ku_h'+str(i), q, rooms.Frame(q, mid, floor), hall(i, s), True)
        f = rooms.Frame(q, mid, DEEP)
        f.o = f(0, 0, -6.17)[[0, 2]]
        install('ku_p'+str(i), q, f, platform(i))
        if i==0:
            for name, x in [('ku_spiral', 19), ('ku_car', -25), ('ku_lost', 32)]:
                g = rooms.Frame(q, mid, DEEP)
                g.o = f(x, 0, 0)[[0, 2]]
                if name == 'ku_spiral':
                    k = deep_room(4, 4, 11)
                    stock.spiral(k)
                elif name == 'ku_car':
                    k = carriage()
                else:
                    k = lost()
                install(name, q, g, k)
    town.put(b'ROOM', np.concatenate([existing, np.array(decks, rooms.ROW)]))
    if above:
        print('street', rooms.carve(town, above))
    # Only doors at street level cut the height field.
    h, surface = town.sec[b'HGHT'], town.sec[b'SURF']
    print('line', rooms.carve(town, below))
    town.sec[b'HGHT'], town.sec[b'SURF'] = h, surface
    town.write(dst/'city.trc')
    append(src/'rooms.trr', dst/'rooms.trr', builds, stock.fittings(stock.wayside(stock.models())), words(script))



def frontage(k, i):
    from room_parts import door_frame, door_leaf, front_wall, glazed, steps_out
    s = k.site
    way = kit.rect(0, 0, 1.48, 2.45)
    bays = [kit.rect(x, .53, 2.32, 1.7) for x in (-2.74, 2.74)]
    with k.papered(TILE[i], 1.28, shiny=True):
        front_wall(k, [way]+bays, None)
    with k.papered('kd_tin', 1.3):
        k.shell(s.w, s.d, 3.62, MILK, 'granite', None, [way]+bays)
    for window in bays:
        glazed(k, window, OAK, 4, 2, transoms=(1.88,))
    door_frame(k, way, GOLD, step='granite')
    steps_out(k, way)
    door_leaf(k, way, OAK, glass=(.73, 2.27), wide=.05)
    k.use('door', 0, 1, -.4)
    k.marks.update(door=(0,), height=3.62)
    k.boundary([(-.68, .68)])
    k.tread((0, 0, .05), (0, 0, -8.93), 5.25, .5)
    with k.of(group=FRONT):
        for x in (-4.42, -1.11, 1.11, 4.42):
            k.box(x-.18, s.foot, 0, x+.18, 2.59, .15, TRIM[i], bevel=.04)
            for y in (.24, 2.25, 2.43):
                k.box(x-.235, y, 0, x+.235, y+.095, .22, MILK, bevel=.018)
            k.box(x-.13, .39, .15, x+.13, 2.21, .17, GOLD)
            k.box(x-.11, .43, .17, x+.11, 2.17, .18, TRIM[i])
        for y in (2.56, 3.22, s.head-.18):
            k.box(s.left, y, 0, s.right, y+.12, .19, MILK, bevel=.02)
            k.box(s.left, y+.042, .18, s.right, y+.067, .205, GOLD)
        board(k, 'ku_rail', 0, 2.94, .09, 5.96, .53)
        for x in (-4.06, 4.06):
            board(k, 'ku_head'+str(i), x, 2.94, .08, 1.84, .35)
        for x in (-2.74, 2.74):
            k.box(x-1.25, .42, 0, x+1.25, .54, .16, MILK, bevel=.025)
        for x in (-1.11, 1.11):
            k.tube([(x, 2.43, .09), (x, 2.43, .68)], .045, INK)
            k.tube([(x, 2.12, .1), (x, 2.4, .62)], .022, GOLD)
            with k.at(x, 2.42, .68):
                k.lathe([(.12, -.65), (.29, -.56), (.28, -.09), (.34, -.05), (.13, .10), (.046, .17)], 6, INK)
                for j in range(6):
                    with k.at(turn=j*60):
                        k.picture('ku_k', -.127, -.54, .127, -.103, .253, flags=ALWAYS)
                k.lathe([(.052, -.7), (.1, -.65)], 8, GOLD)
            k.lamp(x, 2.06, .4, (.75, .47, .22), .16)
        for sgn in (-1, 1):
            for x in np.arange(5.48, min(s.right, -s.left)-.33, 1.87):
                board(k, 'ku_art'+str(int(x/1.87)%2), x*sgn, 1.74, .06, .99, 1.48)
        if s.head > 4.6:
            k.letters('M C M V I', 0, 3.72, .04, .57, MILK, wide=4.8)
            for x in (-7, -4, 4, 7):
                with k.at(x, 4.06, .04, roll=45):
                    k.box(-.35, -.35, 0, .35, .35, .04, MILK)
                    k.box(-.25, -.25, .04, .25, .25, .06, TRIM[i])


def hall(i, s):
    k = RoomKit(s)
    frontage(k, i)
    with k.papered('ku_flags', 1.36):
        k.floor(-5.25, -8.95, 5.25, -.35, .005, None)
    with k.against('front'):
        for a, b in [(-5.25, -.74), (.74, 5.25)]:
            k.box(a, 0, 0, b, .45, .13, TRIM[i])
            k.box(a, .45, 0, b, .51, .15, OAK)
    for side in ('left', 'right'):
        with k.against(side):
            with k.at(z=.01):
                band(k, i, -4.3, 4.3, 3.6)
            board(k, 'ku_art'+str(i), 1.36, 1.56, .09, 1.03, 1.55)
            board(k, 'ku_art'+str(1-i), -1.36, 1.56, .09, 1.03, 1.55)
    for x in (-4.62, -1.22, 1.22, 4.62):
        k.box(x-.055, .006, -8.9, x+.055, .009, -.39, TRIM[i])
    for z in (-1.8, -4.45, -6.91):
        k.box(-5.25, 3.45, z-.14, 5.25, 3.62, z+.14, OAK)
        for x in (-2.32, 2.32):
            k.tube([(x, 2.99, z), (x, 3.5, z)], .033, GOLD)
            k.lathe([(.13, 2.71), (.23, 2.78), (.23, 2.93), (.12, 3)], 12, BULB, (x, 0, z))
            k.lathe([(.26, 2.92), (.11, 3.07)], 12, GOLD, (x, 0, z))
            k.lamp(x, 2.59, z, (2.19, 1.84, 1.26), .21)
    cage(k, 0, -7.25, 0, 'ku_p'+str(i))
    for a, b in [(-5.25, -.9), (.9, 5.25)]:
        with k.at(z=-7.25):
            band(k, i, a, b, 3.62)
            k.solid(a, -1.7, b, 0, 0, 3.62, True)
    k.box(-.9, 2.62, -7.45, .9, 3.62, -7.26, MILK)
    board(k, 'ku_head'+str(1-i), 0, 3.07, -7.15, 2.86, .4)
    from room_parts import plain_door
    with k.at(z=-7.17):
        plain_door(k, 1.72, OAK, w=1.12)
        board(k, 'ku_steps', 1.72, 2.33, .04, 1.31, .25)
        k.use('ku_steps', 1.72, 1.1, .03, 1.37)
        board(k, 'ku_map', 3.79, 1.7, .06, 2.44, .9)
    # Ticket office and sliding grille.
    with k.at(-2.95, 0, -5.5):
        k.solid(-1.84, -1.72, 1.32, .23, 0, 2.8, True)
        k.box(-1.9, 0, -.22, 1.35, 1.01, .15, OAK)
        k.box(-1.93, .97, -.26, 1.41, 1.045, .32, GOLD, bevel=.017)
        for x in (-1.8, -1.13, -.46, .21, .88):
            k.box(x, .14, .15, x+.42, .84, .18, GOLD)
            k.box(x+.02, .16, .18, x+.4, .82, .2, OAK)
        for x in (-1.85, -.86, .78, 1.3):
            k.box(x-.05, 1, -.17, x+.05, 2.23, .11, OAK)
        for x in np.arange(-1.76, 1.3, .106):
            k.tube([(x, 1.32 if abs(x)<.4 else 1.05, 0), (x, 2.12, 0)], .012, GOLD)
        k.box(-1.91, 2.11, -.22, 1.36, 2.27, .2, OAK)
        board(k, 'ku_ticket', 0, 2.18, .21, 1.61, .26)
        k.use('ku_grille', 0, 1, .28, 1.57)
    board(k, 'ku_clock', -2.95, 2.62, -6.97, .73, .73)
    # The brass gate leaves a clear way out.
    for x in (-.73, .73, 2.71):
        k.box(x-.14, 0, -5.33, x+.14, 1.01, -4.61, TRIM[i], bevel=.035)
        k.box(x-.15, 1.01, -5.34, x+.15, 1.1, -4.6, GOLD)
        k.solid(x-.14, -5.33, x+.14, -4.61, 0, 1.14)
    for a, b in ((-1.62, -.74), (2.78, 5.23)):
        k.box(a, .89, -5, b, .96, -4.94, GOLD)
        for x in np.arange(a, b, .14):
            k.tube([(x, .01, -4.97), (x, .94, -4.97)], .019, STEEL)
        k.solid(a, -5, b, -4.94, 0, 1.04)
    k.use('ku_check', -.79, 1, -4.86, 1.16)
    board(k, 'ku_chalk', 3.87, 1.32, -4.87, 1.14, 1.23, edge=OAK)
    for x in (3.32, 4.43):
        with k.at(x, 0, -3.42):
            k.box(-.48, 0, -.21, .48, 1.84, .52, TRIM[i], bevel=.055)
            k.solid(-.48, -.23, .48, .53, 0, 1.94)
            board(k, 'ku_fare', 0, 1.57, .56, .81, .2)
            k.box(-.36, .89, .52, .36, 1.39, .55, STEEL)
            k.box(.15, 1.17, .55, .29, 1.2, .56, INK)
            k.box(-.3, 1.12, .55, -.1, 1.28, .59, RED)
            k.box(-.24, .83, .52, .24, .99, .565, INK)
            k.box(-.25, .77, .52, .25, .83, .74, GOLD)
            k.use('ku_coin', 0, 1.15, .6, 1.17)
    with k.at(-4.55, 0, -2.45, turn=90):
        k.solid(-.58, -.58, .58, .58, 0, 2.4, True)
        k.box(-.56, .01, -.56, .56, 2.23, -.48, OAK)
        for x in (-.53, .53):
            k.box(x-.05, .01, -.51, x+.05, 2.23, .51, OAK)
            for j in range(5):
                k.box(x-.048, .17+j*.39, .5, x+.048, .22+j*.39, .56, GOLD)
        k.box(-.64, 2.14, -.64, .64, 2.43, .64, OAK)
        board(k, 'ku_phone', 0, 2.28, .65, 1.07, .19)
        k.box(-.42, .93, -.49, .42, .98, .15, OAK)
        k.box(-.23, 1, -.47, .23, 1.68, -.21, RED)
        k.box(-.16, 1.1, -.21, .16, 1.47, -.17, STEEL)
        k.tube([(-.21, 1.17, -.18), (-.32, 1.17, -.1), (-.32, 1.58, -.1), (-.21, 1.58, -.18)], .055, INK)
        k.lamp(0, 2, 0, (.53, .41, .24), .08)
    return k


def lost():
    # A watchman's platform cut off from the shaft. The tea was poured before the door was bricked up.
    k = deep_room(14, 6, 4.4)
    with k.papered('ku_flags', 1.35, rgb(178, 164, 143)):
        k.floor(-7, -4, 7, -.35, 0, None)
    k.box(-7, -.72, -6.36, 7, -.68, -4, INK)
    k.box(-7, -.74, -4.04, 7, .001, -3.88, 'granite')
    k.solid(-7, -4.3, 7, -4.03, -1, 5, True)
    for z in (-4.57, -6.01):
        k.box(-7, -.68, z-.04, 7, -.54, z+.04, STEEL)
    with k.papered('ku_soot', 1.21):
        k.rect(-7, -.73, 7, 4.4, -6.35, None)
        k.floor(-7, -6.35, 7, -.35, 4.4, None, up=False)
        for s in (-1, 1):
            with k.at(s*7, 0, -3.35, turn=-90*s):
                k.rect(-3, -.73, 3, 4.4, 0, None)
    with k.at(z=-.35, turn=180):
        with k.papered('ku_ivory', 1.24, rgb(168, 143, 118)):
            k.rect(-7, 0, 7, 4.4, 0, None)
        with k.papered('ku_wine', 1.24, rgb(136, 117, 95)):
            k.rect(-7, 0, 7, .93, .008, None)
        for y in (.89, 1.06, 2.24, 2.36):
            k.box(-7, y, .01, 7, y+.09, .04, GOLD)
        board(k, 'ku_2', -.75, 1.72, .06, 3, .55)
        board(k, 'ku_dance', -2.99, 1.64, .07, 1.04, 1.43, edge=OAK)
        board(k, 'ku_tag', 2.13, 1.56, .08, .57, .15)
        board(k, 'ku_paper', 3.04, 1.64, .085, .87, .56)
        k.box(1.31, 0, .05, 3.86, .94, .92, OAK)
        k.box(1.22, .94, .03, 3.94, 1, 1.1, INK)
        k.solid(1.2, 0, 3.97, 1.11, 0, 1.15)
        board(k, 'ku_closed', 3.14, 1.26, .55, 1.24, .48, edge=OAK)
        k.lathe([(.073, 0), (.078, .15), (.067, .15), (.061, .05)], 12, MILK, (1.55, 1, .84))
        k.tube([(1.55, 1.04, .84), (1.48, 1.23, .79)], .007, STEEL)
        k.box(1.84, 1, .66, 2.16, 1.04, 1.02, GOLD)
        k.box(1.86, 1.04, .69, 2.14, 1.21, .77, INK)
        k.tube([(2, 1.17, .76), (2, 1.42, 1.04)], .024, GOLD)
        k.use('ku_find', 2, 1, 1.03, 1.46)
        k.box(4.36, .01, .01, 6.11, 2.61, .12, 'brick_red')
        board(k, 'ku_seal', 5.12, 1.33, .132, 1.28, .22)
        k.box(-6.44, .01, .01, -5, 2.5, .11, OAK)
        k.box(-6.34, .02, .11, -5.1, 2.32, .12, JADE)
        board(k, 'ku_way', -5.73, 1.54, .14, 1.18, .25)
        k.tube([(-5.34, .85, .16), (-5.34, 1.15, .16)], .03, GOLD)
        k.use('ku_back', -5.7, 1, .08, 1.74)
    for x in (-4.58, -.63, 4.28):
        k.box(x-.093, 0, -1.12, x+.093, 4.2, -.94, INK)
        k.box(x-.24, 4.2, -6, x+.24, 4.4, -.35, OAK)
        k.bars([(x, 2.54, -1)], [(x, 4.24, -2.6)], .12, INK)
        k.solid(x-.13, -1.16, x+.13, -.92, 0, 4, True)
    k.tube([(-1.46, 4.4, -1.82), (-1.46, 2.38, -1.82)], .019, INK)
    k.lathe([(.15, 2.04), (.15, 2.34)], 10, BULB, (-1.46, 0, -1.82))
    k.lathe([(.28, 2.34), (.085, 2.51)], 10, OAK, (-1.46, 0, -1.82))
    k.lamp(-1.46, 1.95, -1.82, (2.15, 1.28, .62), .14)
    k.lamp(5.58, 1.65, -1.56, (.28, .48, .59), .25)
    bench(k, 1.46, -.54)
    return k


def words(script):
    import json
    path = Path(script) if script else Path(__file__).with_name('words_under.json')
    rows = {r['id']: r for r in json.loads(path.read_text(encoding='utf-8-sig'))['under']}
    text = """ku_h0|High Street booking hall|하이 스트리트 매표소
ku_h1|Station Square booking hall|역 광장 매표소
ku_p0|High Street|하이 스트리트
ku_p1|Station Square|역 광장
ku_lost|Beacon Halt|비컨 간이역
ku_car|Lantern line|등불선
ku_spiral|Spiral stair|나선 계단
do_ku_steps|Take the stairs · 48 steps|계단으로 가기 · 48단
do_ku_private|Try the brass handle|황동 손잡이 돌리기
do_ku_edge|Follow the inspection walk|점검로로 가기
do_ku_coin|Insert 45p for a single|45펜스 넣고 편도표 사기
do_ku_grille|Buy a single · 45p|편도표 사기 · 45펜스
do_ku_check|Show your ticket|승차권 보여 주기
do_ku_sweet|Try a caramel · 20p|캐러멜 사기 · 20펜스
do_ku_find|Free the ticket from the punch|펀치에 끼인 표 빼내기
do_ku_back|Return to the passage|통로로 돌아가기
do_ku_board|Board the train|열차 타기
do_ku_exit|Return to the platform|승강장으로 돌아가기
ku_cocoa|Two for one. The second has stuck to the first.|하나 값에 두 개. 둘이 붙어 있다.
ku_have|One single. Keep it until you leave.|편도표 한 장입니다. 나가실 때까지 간직하세요.
ku_paid|A paper single with a brown stripe.|갈색 줄이 그어진 종이 편도표.
ku_need|Singles at the booking window or either machine upstairs.|위층 매표소나 발매기에서 편도표를 사세요.
ku_to0|This train is for High Street.|하이 스트리트행 열차입니다.
ku_to1|This train is for Station Square.|역 광장행 열차입니다.
ku_next0|High Street. Take all your belongings, please.|하이 스트리트입니다. 두고 내리는 물건이 없도록 하십시오.
ku_next1|Station Square. Change here for mainline trains.|역 광장입니다. 간선 열차로 갈아타실 수 있습니다.
ku_last|Last train tonight. Please stand clear.|오늘의 마지막 열차입니다. 뒤로 물러나 주십시오.
ku_coming|The train now approaching will terminate at the next station.|곧 들어오는 열차는 다음 역에서 운행을 마칩니다."""
    for n, key in [(8, 'ku_close'), (10, 'ku_gap'), (26, 'ku_delay'), (14, 'ku_beacon'), (23, 'ku_crumble'),
                   (79, 'under_079'), (80, 'under_080'), (82, 'under_082'), (92, 'ku_hint'), (28, 'ku_property')]:
        row = rows[f'under_{n:03}']
        text += f"\n{key}|{row['en']}|{row['ko']}"
    return text


if __name__ == '__main__':
    refit(*sys.argv[1:])
