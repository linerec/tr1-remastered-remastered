"""Twelve small botanical studies for the cut-out flower page. No new layers."""
from math import sin, cos, tau
from random import Random
import os
import struct

import numpy as np
from PIL import Image, ImageDraw

from fit_s_objects2 import _bc7_mode6_level, bleed_rgb

DAFF, TWIG, CROCUS, SEED, ROSE, LAVENDER, BASKET, HOLLY, MAY, MAGNOLIA, VINE, RED = (
    2, 3, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)


def paint(tile):
    rng = Random(9700+tile)
    rand, pick = rng.uniform, rng.choice
    page = Image.new('RGBA', (256, 256))
    pen = ImageDraw.Draw(page)

    def shade(c, k):
        return tuple(max(0, min(255, int(v*k))) for v in c)

    def dot(x, y, r, c):
        pen.ellipse((x-r, y-r, x+r, y+r), c)

    def leaf(x, y, a, length, wide, c):
        u, v = length*sin(a), -length*cos(a)
        l, h = wide*cos(a), wide*sin(a)
        tip = (x+u, y+v)
        for side in (-1, 1):
            pen.polygon([(x, y), (x+.36*u+side*l, y+.36*v+side*h),
                         (x+.68*u+side*.83*l, y+.68*v+side*.83*h), tip],
                        shade(c, .77 if side < 0 else 1.09))

    def head(x, y, size, c, petals=6):
        a = rand(0, tau)
        for i in range(petals):
            leaf(x, y, a+i*tau/petals, size*rand(.78, 1.1), size*.42, shade(c, rand(.81, 1.16)))
        dot(x, y, size*.24, (249, 172, 29))

    def fork(x, y, a, length, width):
        for i in range(5):
            a += rand(-.21, .21)
            u, v = x+length*sin(a)*.2, y-length*cos(a)*.2
            if min(u, v, 256-u) < 5:
                break
            pen.line((x, y, u, v), shade((86, 64, 65), rand(.77, 1.22)), max(1, round(width*(1-.14*i))))
            if length > 34 and i in (1, 2, 3, 4):
                fork(u, v, a+(-1)**i*rand(.45, 1.), length*rand(.37, .63), width*.56)
            x, y = u, v
        dot(x, y, 1.25, (76, 42, 36))

    if tile == TWIG:
        fork(128, 254, -.21, 208, 4)
        fork(128, 249, .60, 135, 3)
    elif tile in (DAFF, CROCUS, SEED, LAVENDER):
        for i in range(85):
            x = rand(31, 225)
            leaf(x, 253, rand(-.29, .29), rand(36, 173), rand(1, 4.2),
                 shade((175, 136, 72) if tile == SEED else (94, 131, 47), rand(.52, 1.24)))
        for i in range(19 if tile != LAVENDER else 41):
            x = rand(24, 232)
            y = rand(29, 135)+abs(x-128)*.23
            pen.line((x+rand(-18, 18), 251, x, y), (143, 116, 72) if tile == SEED else (102, 139, 56), 2)
            if tile == DAFF:
                head(x, y, 15, pick([(255, 228, 18), (255, 245, 149), (255, 206, 11)]))
                dot(x+2, y, 6, (255, 181, 0))
                dot(x+3, y+1, 3.5, (190, 89, 3))
            elif tile == CROCUS:
                c = pick([(179, 103, 247), (239, 227, 255), (123, 69, 206)])
                for j in (-1, 0, 1):
                    leaf(x, y+12, j*.45, rand(21, 29), 6, c)
                dot(x, y-1, 2, (255, 188, 7))
            elif tile == SEED:
                for a in np.arange(-1.2, 1.3, .28):
                    u, v = x+sin(a)*14, y-cos(a)*14
                    pen.line((x, y, u, v), (124, 89, 47))
                    dot(u, v, 2.4, (187, 151, 100))
            else:
                for j in range(14):
                    dot(x+rand(-3, 3), y-j*1.7, rand(1, 3.8), shade((154, 112, 234), rand(.57, 1.31)))
    elif tile == MAY:
        for i in range(100):
            leaf(rand(24, 224), rand(23, 65), rand(-1.8, 1.8), rand(14, 27), 7, shade((85, 133, 52), rand(.57, 1.15)))
        for x in range(24, 234, 15):
            length = int(rand(74, 202))
            for i in range(length):
                f = 1.-i/length
                dot(x+rand(-9, 9)*f, 42+i, 1+rand(2, 7)*f, shade((169, 128, 238), rand(.59, 1.33)))
    elif tile == MAGNOLIA:
        for x in range(34, 226, 28):
            top = rand(42, 99)
            pen.line((128, 254, x, top), (77, 55, 44), 4)
            for j in range(4):
                u = x+(128-x)*j*.18
                y = top+(254-top)*j*.18
                for a in (-.85, .74, -.4, .37, .05):
                    leaf(u, y, a, rand(19, 39), 8, shade((255, 186, 214), rand(.76, 1.34)))
    else:
        vine = tile in (VINE, RED)
        for i in range(280):
            x, y = rand(26, 230), rand(29, 227)
            if not vine and ((x-128)/108)**2+((y-124)/114)**2 > 1:
                continue
            a = rand(0, tau)
            green = (31, 91, 58) if tile == HOLLY else (66, 114, 36)
            c = shade(pick([(170, 18, 35), (240, 52, 17), (136, 24, 48)]) if tile == RED else green, rand(.48, 1.24))
            for angle in ([-.55, .55, 0] if vine else [0]):
                leaf(x, y, a+angle, rand(12, 26), rand(4, 10), c)
        if not vine:
            for i in range(24 if tile != BASKET else 52):
                a, r = rand(0, tau), rand(8, 108)
                x, y = 128+r*cos(a), 126+r*sin(a)
                if tile == HOLLY:
                    for j in range(4):
                        dot(x+rand(-5, 5), y+rand(-5, 5), 3.3, (206, 21, 9))
                elif tile == ROSE:
                    c = pick([(247, 35, 64), (238, 71, 99), (255, 184, 155)])
                    for w in (18, 13, 9, 5):
                        head(x, y, w, shade(c, .53+w*.039))
                else:
                    head(x, y, rand(8, 16), pick([(239, 21, 48), (249, 73, 125), (253, 221, 238), (142, 64, 234)]), 5)
    return page


def flowers(src, dst, layer):
    raw = bytearray((src/'city.tex').read_bytes())
    magic, side, layers, levels = struct.unpack_from('<4I', raw)
    if (magic, side, levels) != (0x58455454, 1024, 11) or not 0 <= layer < layers:
        raise ValueError('unknown city texture layout')
    off = 32+layer*side**2
    old = Image.frombytes('RGBA', (side, side), bytes(raw[off:off+side**2]), 'bcn', (7, 'BC7'))
    page = Image.new('RGBA', (side, side))
    page.paste(old.resize((508, 508), Image.LANCZOS), (2, 2))
    for t in range(16):
        if t%4 >= 2 or t >= 8:
            page.paste(paint(t), (t%4*256, t//4*256))
    start = 32
    for level in range(levels):
        n = side >> level
        a = np.array(page.resize((n, n), Image.LANCZOS))
        # Keep thin stems and the winter lace as their width falls below a pixel.
        alpha = a[:, :, 3].astype(float)
        a[:, :, :3] = bleed_rgb(a[:, :, :3], alpha, 90)
        if level:
            alpha *= 1.24
            alpha[:n//4, 3*n//4:] *= min(3.1, 1.+level*.36)
            a[:, :, 3] = np.clip(alpha, 0, 255)
        data = _bc7_mode6_level(a)
        off = start+layer*len(data)
        raw[off:off+len(data)] = data
        start += layers*len(data)
    tmp = dst/'city.tex.new'
    tmp.write_bytes(raw)
    os.replace(tmp, dst/'city.tex')
