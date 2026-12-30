"""run.py fit_s_goods3 OLD NEW. Market boards, close shop displays and pavement stock.

The bare frame, roof, full and depleted boards and the thrown articles remain
separate. All measurements below are metres in kit axes (+z towards the buyer).
"""
import math
import os
import shutil
import struct
import tempfile
import sys
from types import FunctionType
from collections import Counter
from pathlib import Path
from random import Random

import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter
from scipy.spatial import cKDTree

import fit_s_market  # install the city's earcut fallback before importing kit
import addcar
import facade
import fit_loose
import fit_s_shops2 as shops
import kit
import market
import market_paint as paint
from kit import Kit, M, rgb
from mesh import MAT, VERTEX
from pack import FACADE, MESH, THING

PI = math.pi
STEEL = ('metal', rgb(160, 167, 165))
LIP = ('chrome', rgb(188, 198, 201))
DARK = ('metal', rgb(47, 48, 46))
ENAMEL = ('gloss', rgb(211, 207, 180))
JUTE = ('cloth', rgb(144, 109, 74))
PINE = ('oak', rgb(196, 160, 113))
GLASS = ('gloss', rgb(38, 66, 43))
INK = ('gloss', rgb(23, 26, 25))
RED = ('gloss', rgb(168, 45, 29))
FOAM = ('cloth', rgb(201, 204, 197))
RIM = ('cloth', rgb(222, 222, 210))
TRADES = 'fruit veg fish bread cheese flowers cloth crockery books records tools'.split()
TICKETS = [('MACKEREL', '89P / LB'), ('PLAICE', '#1.45 / LB'), ('COD', '#1.95 / LB'),
           ('SPRATS', '49P / LB'), ('CRAB', '#1.85 / LB'), ('WHELKS', '#1.25 / LB'),
           ('COX', '48P / LB'), ('ORANGES', '5 FOR 60P'), ('TOMS', '39P / LB'),
           ('SPUDS', '18P / LB'), ('GREENS', '35P EA'), ('GRANNYS', '54P / LB'),
           ('CARROTS', '24P / LB'), ('ONIONS', '22P / LB'), ('PLUMS', '69P / LB'),
           ('FRESH IN', 'THIS TIDE'), ('CASH', 'ONLY'), ('SECOND', 'HAND'),
           ('LOCAL', 'EGGS'), ('EVENING', 'MAIL'), ('BAKED', 'TODAY'), ('OPEN', '9 - 5'),
           ('FOR SALE', 'ENQUIRE'), ('CHILDREN', 'WELCOME')]


def uv(x, y, w, h, e=3):
    return (x+e)/1024, 1-(y+h-e)/1024, (x+w-e)/1024, 1-(y+e)/1024


def ticket(i):
    return uv(i%8*128, 768+i//8*84, 128, 84)


def lettering(d, word, x, y, width, height, colour, r):
    # Loosely spaced felt pen, including the two strokes of the pound sign.
    shapes = dict(kit.FONT, **{'#': '45 36 26 15 21 00 40|03 33'})
    advances = [3 if c in "I. 1" else 6 for c in word]
    u = width/sum(advances)
    for c, step in zip(word, advances):
        dy, slope = r.uniform(-1, 1), r.uniform(.04, .22)
        for path in shapes[c].split('|'):
            points = []
            for q in path.split():
                a, b = int(q[0]), int(q[1])
                points.append((x+u*(a+slope*b-(1 if step == 3 else 0))+r.uniform(-.55, .55),
                               y+dy+(6-b)*height/6+r.uniform(-.75, .75)))
            if points:
                d.line(points, fill=colour, width=3 if height < 25 else 4, joint='curve')
        x += step*u


def sheet():
    """One shared UV layer. Only the pigment wraps the modelled bodies."""
    rng, r = np.random.default_rng(912), Random(427)
    im = Image.new('RGB', (1024, 1024), (185, 182, 168))
    d = ImageDraw.Draw(im)
    for i, (name, price) in enumerate(TICKETS):
        x, y = i%8*128, 768+i//8*84
        stock = [(237, 232, 208), (238, 206, 93), (216, 225, 219), (223, 219, 188)][i%4]
        d.rectangle((x, y, x+127, y+83), fill=stock)
        w = min(111, len(name)*20)
        lettering(d, name, x+64-w/2, y+10, w, 21, (32, 41, 46), r)
        d.line((x+12, y+37, x+113, y+r.randrange(34, 40)), fill=(81, 71, 65), width=2)
        lettering(d, price, x+10, y+44, 111, 27, (139, 41, 24), r)
    # Three local front pages on folded newsprint. Columns and a halftone.
    for index, title in enumerate(('MERE POST', 'THE BEACON', 'GAZETTE')):
        x, y = 128*index, 936
        d.rectangle((x,y,x+127,y+83), (215,207,184))
        ink = [(26,45,63),(134,28,14),(39,55,40)][index]
        d.rectangle((x+3,y+3,x+124,y+23), ink)
        lettering(d,title,x+9,y+5,110,15,(234,228,207),r)
        lettering(d,['QUAY PLAN','PIER OPEN','CUP FINAL'][index],x+8,y+27,112,12,(40,37,31),r)
        for col in range(4):
            for row in range(11):
                u, v = x+6+col*30, y+44+row*3
                d.line((u,v,u+r.randint(16,26),v),fill=(67,63,59),width=1)
        u = x+6+index*30
        d.rectangle((u,y+43,u+54,y+78),(139,141,135))
        for off in range(0,53,8):
            v = y+58+r.randint(-6,6)
            d.rectangle((u+off,v,u+off+6,y+76),ink)
            d.rectangle((u+off+2,v+4,u+off+4,v+7),(177,171,148))
    # Price slate, chalk on a greenish ground, in the four spare ticket cells.
    d.rectangle((512,936,1023,1023), (40,51,48))
    lettering(d, 'LANDED TODAY', 540,946,454,32, (228,221,197),r)
    lettering(d, 'FILLETED TO ORDER', 558,987,416,27, (206,205,184),r)
    # Dial.
    d.rectangle((768, 512, 1023, 767), (221, 217, 198))
    for t in range(60):
        a = t*PI/30
        p = [(896+math.sin(a)*rr, 640-math.cos(a)*rr) for rr in (110, 90 if t%5 else 81)]
        d.line(p, fill=(53, 44, 32), width=2 if t%5 else 5)
        if not t%5:
            lettering(d, str(t//5), 887+math.sin(a)*66, 632-math.cos(a)*66, 17, 15, (47, 46, 43), r)
    d.line((883, 659, 941, 559), fill=(168, 38, 24), width=6)
    d.ellipse((888, 632, 904, 648), fill=(33, 29, 26))
    c = np.asarray(im).astype(float)
    h = rng.normal(0, .025, (1024, 1024))
    rough = np.full_like(h, .76)
    # Crushed ice, many short facets and small blue fissures.
    v, u = np.mgrid[:512, :512]
    dist, idx = cKDTree(rng.random((5350, 2))*512).query(np.stack([u, v], -1), 2)
    edge = np.minimum((dist[..., 1]-dist[..., 0])*.7, 1)
    ice = rng.normal(0, 17, 5350)[idx[..., 0]]+edge*24-dist[..., 0]*2
    c[:512, :512] = (143, 164, 177)+ice[..., None]*1.24
    h[:512, :512] += ice*.009
    rough[:512, :512] = .13+edge*.17
    # Warp, weft, greasy vertical streaks and the two stitched edges of drill.
    grime = gaussian_filter(rng.normal(0, 1, u.shape), (32, 4))*350
    cloth = 182+grime+7*np.sin(.4*u+.03*v)+6*np.cos(2.8*v)+5*np.cos(3*u)
    cloth -= 34*np.exp(-np.minimum(v, 511-v)/29)
    cloth[[12, 16, 497, 501]] -= 32
    c[:512, 512:] = cloth[..., None]*[1, .974, .90]
    h[:512, 512:] += cloth*.004
    # Flanks unrolled, dark dorsum along the upper edge, gill plate to the left.
    for j in range(4):
        y, x = np.mgrid[:128, :384]
        box = np.s_[512+j//2*128:640+j//2*128, j%2*384:384+j%2*384]
        dark = [(22, 51, 63), (76, 65, 44), (73, 62, 37), (56, 84, 93)][j]
        light = [(215, 218, 211), (206, 197, 170), (151, 134, 93), (211, 217, 221)][j]
        w = np.clip((y-16)/80, 0, 1)[..., None]
        pix = dark*(1-w)+light*w
        freckle = gaussian_filter(rng.normal(0., 1., x.shape), 2)*108
        pix += (freckle*.4+10*np.sin(x*.07-y*.12)+7*np.cos(x*1.4)*np.cos(y*1.6))[..., None]
        if j == 0:
            band = np.cos(.37*x+.6*np.sin(.1*x)+1.8*np.sin(y*.12+x*.074))
            pix[(band > .05) & (y < 71+6*np.sin(x*.09))] *= (.40, .47, .55)
            pix[(band <= .05) & (y < 71)] += (8, 38, 39)
        if j == 2:
            pix[freckle > 29] = (200, 90, 38)
        if j == 1:
            pix[freckle > 17] *= .68
        if j != 2:
            pix[np.abs(y-64-4*np.sin(x*.023)) < 1.6] += 22
        pix[abs(x-74+.007*(y-65)**2)<2] *= .42
        c[box] = pix
        rough[box] = .22
        h[box] += freckle*.003
    c += rng.normal(0, 4, h.shape)[..., None]
    colour = np.dstack([np.clip(c, 0, 255), np.full_like(h, 255)]).astype('u1')
    return colour, shops.height_to_shape(h, strength=1.45, rough=rough)


def atlas(src, dst, sec):
    with src.open('rb') as f, tempfile.NamedTemporaryFile(dir=dst.parent, delete=False) as out:
        head = list(struct.unpack('<8I', f.read(32)))
        magic, side, n, levels = head[:4]
        assert magic == 0x58455454 and side == 1024
        head[2] += 1
        out.write(struct.pack('<8I', *head))
        for i, layer in enumerate(sheet()):
            for k, blob in enumerate(shops.encode_mips(layer, i == 0, levels)):
                assert len(blob) == max(4, side >> k)**2
                left = len(blob)*n
                while left:
                    data = f.read(min(left, 1 << 20))
                    assert data
                    out.write(data)
                    left -= len(data)
                out.write(blob)
        shutil.copyfileobj(f, out)
        print('city.tex', n, '->', n+1, out.tell(), flush=True)
        assert out.tell() < 330000000
    os.replace(out.name, dst)
    row = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8)[MAT['wares']].copy()
    row[0], row[7] = n, 32769
    sec[b'MTAB'] += row.tobytes()
    sec[b'MATS'] += b'goods3\0'


def card(k, x, y, z, i, angle=0, w=.167):
    with k.at(x, y, z, turn=angle, tilt=-16, roll=math.sin(i*3.9)*5):
        k.box(-.003, -.102, -.006, .003, .055, -.001, DARK, 'du')
        market.pane(k, -w/2, 0, w/2, w*.64, 0, ticket(i), 'goods3')
        k.quads([[(w/2, 0, -.001), (-w/2, 0, -.001), (-w/2, w*.64, -.001), (w/2, w*.64, -.001)]], ENAMEL)


def scales(k, x, y, z, turn):
    with k.at(x, y, z, turn=turn):
        k.box(-.144, 0, -.122, .146, .051, .12, DARK, 'd')
        k.box(-.112, .051, -.088, .112, .195, .074, ENAMEL, 'd')
        with k.at(0, .217, .044, tilt=90):
            k.lathe([(.122, -.113), (.135, -.016), (.144, -.01), (.145, .016),
                     (.131, .019)], 17, STEEL, cap=False)
        a = np.arange(20)*PI/10
        k.poly([(.133*math.cos(t), .217+.133*math.sin(t), .0635) for t in a], 'goods3',
               uv=[(.875+.125*math.cos(t), .375+.125*math.sin(t)) for t in a])
        k.box(-.027, .31, -.044, .027, .384, .006, LIP)
        k.lathe([(.03, .378), (.118, .386), (.198, .438), (.195, .445),
                 (.107, .40), (.0, .40)], 12, LIP, cap=False)


def ice(k, w, d, y, r, small=False):
    u, v = np.meshgrid(np.linspace(0, 1, 6 if small else 8),
                       np.linspace(0, 1, 6 if small else 10), indexing='ij')
    size = u.size
    noise = np.array([r.uniform(-.017, .016) for _ in range(size)]).reshape(u.shape)
    crown = np.sin(u*PI)*np.sin(v*PI)
    g = np.stack([(u-.5)*w+noise*crown, y+.034*crown+noise, (v-.5)*d+noise*crown], -1)
    k.sheet(g, 'goods3', flip=True, smooth=False, uv=np.stack([.014+.46*u, .976-.46*v], -1))
    for i in range(13 if small else 16):
        a, b = r.uniform(-.46, .46), r.uniform(-.46, .46)
        s = r.uniform(.011, .027)
        with k.at(a*w, y+.03*math.cos(a*PI)*math.cos(b*PI), b*d, turn=i*139):
            p = [(s, -.01, s), (s*.6, 0, -s), (-s, -.009, -s), (-s, 0, s)]
            mat = ('gloss', rgb(*r.choice([(221, 232, 232), (181, 203, 218), (157, 177, 189)])))
            for j in range(4):
                k.poly([p[j-1], p[j], (.1*s, s, 0)], mat)


def fish(k, x, y, z, species, length, turn, roll=0):
    """Skin over a bowed spine, gill, forked or paddle tail, fins and raised eyes."""
    flat = species == 2
    sprat = species == 3
    w = length*(.245 if flat else .126 if species == 1 else .101)
    ht = length*(.064 if flat else .094)
    with k.at(x, y, z, turn=turn, roll=roll):
        t = np.array([0, .14, .34, .55, .76, .88])[:, None]
        span = np.array([.12, .64, 1, .87, .33, .14] if flat else [.09, .71, 1, .82, .40, .13])[:, None]
        a = np.linspace(-1.98, 1.98, 5 if sprat else 7)
        bend = .32*w*np.sin(t*6.2)
        q = np.stack([np.broadcast_to((t-.50)*length, (6, len(a))), ht*span*np.cos(a),
                      bend+w*span*np.sin(a)], -1)
        u, v, u1, v1 = uv(species%2*384, 512+species//2*128, 384, 128)
        tex = np.stack(np.broadcast_arrays(u+(u1-u)*t/.88, v1-(v1-v)*(a+1.98)/3.96), -1)
        k.sheet(q, 'goods3', flip=True, uv=tex)
        fin = ('gloss', rgb(*[(69, 93, 94), (126, 114, 86), (124, 99, 64), (115, 137, 141)][species]))
        for side in (-1, 1):
            tail = [(.331*length, .002, -.195*w), (.497*length, .009, (side*(.68 if flat else 1.05)-.16)*w),
                    ((.48 if flat or species == 1 else .42)*length, .006, -.12*w)]
            k.poly(tail if side > 0 else tail[::-1], fin)
            if not sprat:
                k.poly([(-.26*length, ht*.47, w*(.32+side*.45)),
                        (-.088*length, .002, w*(.19+side*1.26)),
                        (-.142*length, ht*.68, w*(.22+side*.54))], fin, n=(0, 1, 0))
        for offset in ((-.29, .15) if flat else (-.12,)):
            with k.at(-length*.36, ht*.69, (.24+offset)*w):
                rad = length*(.029 if not flat else .024)
                for m, size, yy in ((ENAMEL, 1, .0006), (INK, .72, .0014)):
                    k.poly([(math.cos(a)*rad*size, yy, -math.sin(a)*rad*size)
                            for a in np.arange(7)*math.tau/7], m)
                k.poly([(0, .0017, 0), (rad*.55, .0017, 0), (0, .0017, -rad*.47)], RIM)


def parsley(k, x, y, z, r):
    for _ in range(8):
        with k.at(x+r.uniform(-.04, .04), y, z+r.uniform(-.024, .024), turn=r.random()*360):
            leaf = ('cloth', rgb(41, r.randrange(78, 139), 26))
            # A cupped, lobed sprig rising from the ice.
            k.poly([(0,-.016,0),(-.019,.014,.009),(-.022,.021,.022),(-.009,.02,.02),
                    (-.004,.029,.039),(.009,.028,.035),(.007,.017,.019),(.022,.013,.015)], leaf)


def crab(k, x, y, z, turn):
    shell = ('gloss', rgb(172, 74, 39))
    flesh = ('gloss', rgb(219, 126, 69))
    with k.at(x, y, z, turn=turn):
        with k.at(scale=(1, 1, .72)):
            k.lathe([(.066, 0), (.103, .032), (.096, .044), (.061, .066), (0, .07)], 12, shell, cap=False)
        for s in (-1, 1):
            for a in range(4):
                dz = .019-a*.024
                k.tube([(.065*s, .014, dz), ((.126-a*.004)*s, .038, dz*1.5),
                        ((.166-a*.009)*s, -.004, dz*2)], [.011, .009, .003], flesh, 4, cap=False)
            k.tube([(.05*s, .016, .03), (.116*s, .037, .082), (.075*s, .04, .126),
                    (.045*s, .041, .116)], [.012, .016, .024, .012], shell, 6)
            k.tube([(.066*s, .042, .13), (.028*s, .049, .126), (.013*s, .048, .102)],
                   [.01, .008, .002], DARK, 4, cap=False)
            k.tube([(.05*s, .041, .11), (.029*s, .045, .097)], [.01, .001], INK, 5, cap=False)


def whelks(k, x, y, z, r):
    k.lathe([(.08, 0), (.129, .038), (.151, .105), (.14, .105), (.116, .06),
             (0, .049)], 18, ENAMEL, (x, y, z), cap=False)
    k.lathe([(.151, .094), (.153, .102)], 18, market.BLUE, (x, y, z), cap=False)
    for i in range(12):
        a, radius = i*2.40, .117*math.sqrt(i/12)
        with k.at(x+radius*math.cos(a), y+.116-.37*radius, z+radius*math.sin(a),
                  turn=r.randrange(360), tilt=r.randrange(25, 84)):
            k.lathe([(.019, 0), (.027, .021), (.022, .03), (.015, .045), (.002, .06)],
                    6, ('gloss', rgb(*r.choice([(142, 99, 62), (181, 140, 87), (101, 78, 54)]))))


def crate(k, w=.48, d=.35, h=.24, planks='planks'):
    k.box(-w/2, 0, -d/2, w/2, .016, d/2, planks, 'd', ao=.55)
    for s in (-1, 1):
        x = s*(w/2-.012)
        k.box(x-.012, .013, -d/2, x+.012, h, d/2, planks, 'd')
        for i in range(3):
            z = s*(d/2+.006)
            k.box(-w/2, h*i/3+.008, z-.007, w/2, h*(i+1)/3, z+.007, planks, 'd', ao=.72+.13*i)


def foam(k, r, contents, w=.57, d=.38, height=.185):
    # Shallow insulated trays. Broad upper rim, stepped foot and finger-grips.
    a, b = w/2, d/2
    k.box(-a+.013, 0, -b+.012, a-.013, height-.027, b-.012, FOAM, 'd', ao=.82)
    for s in (-1, 1):
        x, z = s*(a-.014), s*(b-.014)
        k.box(x-.014, height-.032, -b+.028, x+.014, height, b-.028, RIM, 'd')
        k.box(-a, height-.032, z-.014, a, height, z+.014, RIM, 'd')
        h = s*(a-.0125)
        k.box(h-.001, height-.077, -.062, h+.001, height-.048, .062, STEEL, 'du')
        with k.at(0, .037, s*(b-.011), turn=90-90*s):
            market.pane(k, -.212, 0, -.099, .074, 0, ticket({2:1, 0:0}.get(contents,15)), 'goods3')
            k.box(-.067, .042, -.002, .165, .047, .002, market.BLUE, 'udlr')
    if contents is None:
        return
    ice(k, w-.052, d-.052, height-.018, r, True)
    if contents == 4:
        crab(k, 0, height+.003, 0, -17)
    else:
        for i in range(2 if contents == 2 else 3):
            fish(k, r.uniform(-.038, .038), height+.011, -.103+.102*i if contents != 2 else -.081+.162*i,
                 contents, min(w*.71, r.uniform(.284, .358)), 180*(i%2)+r.uniform(-7, 7))
    parsley(k, a-.089, height+.005, .094, r)


def frame(k):
    for s in (-1, 1):
        x = s*1.29
        for z, y in ((-.78, 2.55), (.76, 2.27)):
            k.box(x-.02, -.135, z-.02, x+.02, y, z+.02, STEEL, 'du')
            if k.fine:
                k.box(x-.066, -.046, z-.066, x+.066, .134, z+.066, DARK, 'd')
                for h in (.707, y-.063):
                    k.box(x-.034, h-.04, z-.033, x+.034, h+.04, z+.033, DARK)
                    k.box(x-.041, h-.012, z-.013, x+.041, h+.012, z+.013, STEEL, 'bfdu')
        k.bars([(x, 2.53, -.78), (x, .712, -.78)], [(x, 2.25, .76), (x, .712, .76)], .034, STEEL)
        if k.fine:
            k.bars([(x, 2.09, -.78), (x, 1.94, .76)], [(x, 2.47, -.45), (x, 2.315, .43)], .024, DARK)
    for z, y in ((-.78, 2.53), (.76, 2.25), (-.76, .744), (.76, .744)):
        k.box(-1.31, y-.028, z-.02, 1.31, y+.028, z+.02, STEEL, 'lr')
    k.bars([(0, 2.53, -.78)], [(0, 2.25, .76)], .032, STEEL)
    for z in np.linspace(-.78, .87, 8 if k.fine else 2)[:-1]:
        k.box(-1.38, .773, z, 1.38, .83, z+1.65/(7 if k.fine else 1)-.002, 'planks')


def roof(k, variant=0):
    fine = k.fine
    s, t = np.meshgrid(np.linspace(0, 1, 13 if fine else 5), np.linspace(0, 1, 6 if fine else 3), indexing='ij')
    ripple = np.sin(45*s+12*t+variant*2)*.011+np.sin(s*21-10*t)*.008
    sag = abs(np.sin(s*math.tau))*(.053+ripple)*np.sin(t*PI)
    g = np.stack([-1.52+3.04*s, 2.61-.392*t-sag, -.97+2.17*t], -1)
    phase = variant*.219
    stripe = [2.57, 2.02, 2.83, 2.35, 2.19, 2.64][variant]
    k.sheet(g, 'fabric', two=True, uv=np.stack([s*stripe+phase, 1-t], -1), ao=.90)
    s, t = np.meshgrid(np.linspace(0, 1, 33 if fine else 9), [0, 1], indexing='ij')
    w = .141+.024*np.sin(18*s+variant)+.058*abs(np.sin(PI*(s*(9+variant%3)+.12*np.cos(10*s))))
    k.sheet(np.stack([-1.52+3.04*s, 2.218-w*(1-t), 1.2+.025*np.cos(35*s+phase)*(1-t)], -1),
            'fabric', two=True, uv=np.stack([s*stripe+phase, .122*t], -1), ao=.89)
    market.folds(k, -1.35, 1.35, 1.931+.041*math.sin(variant*2.5), 2.56, -.90, 'fabric',
                 uv=(phase, 0, stripe+phase, .5), two=True, deep=.018, seed=variant)
    if not fine:
        return
    for side in (-1, 1):
        x = side*1.29
        s, t = np.meshgrid(np.linspace(0, 1, 11), [0, 1], indexing='ij')
        k.sheet(np.stack([1.52*side+.016*np.sin(s*23)*(1-t), 2.61-.392*s-(1-t)*.15, -.97+2.17*s], -1),
                'fabric', two=True, uv=np.stack([s*1.73, t*.09], -1))
        for z, y, pole in ((1.2, 2.205, .76), (-.965, 2.594, -.78)):
            k.tube([(side*1.512, y, z), (side*1.36, 1.73, pole), (x, .72, pole)], .006, JUTE, 4, cap=False)
            k.box(x-.025, .71, pole-.029, x+.028, .752, pole+.029, JUTE)
    k.bars([(-1.29, 2.201, .69)], [(1.29, 2.201, .69)], .009, DARK)
    for x in (-1.02, -.34, .34, 1.02):
        k.lathe([(.0, 2.079), (.034, 2.10), (.032, 2.135), (.012, 2.177)], 6, 'lamp', (x, 0, .69), cap=False)
        k.lathe([(.089, 2.144), (.021, 2.171), (.018, 2.208)], 8, DARK, (x, 0, .69))


def skirt(k, trade):
    seed = TRADES.index(trade)
    x, y = np.meshgrid(np.linspace(-1.397, 1.397, 50 if k.fine else 7), np.linspace(0, 1, 4 if k.fine else 2), indexing='ij')
    wave = (np.cos(26*x+3*y+.72*np.sin(9*x+seed))+.45*np.sin(46*x+seed-4*y))
    edge = .064+.027*np.sin(x*4+seed)+.14*np.clip(x-.94, 0, 1)
    z = .905+wave*(.034-.025*y)
    g = np.stack([x, edge+(.893-edge)*y, z], -1)
    mat = [('cloth', rgb(*c)) for c in [(49, 81, 61), (34, 72, 51), (207, 206, 193), (138, 72, 57),
           (198, 185, 134), (40, 63, 47), (89, 65, 74), (45, 64, 91), (104, 54, 43), (42, 42, 46), (74, 77, 61)]][seed]
    tex = None
    if trade == 'fish':
        mat = 'goods3'
        tex = np.stack([.506+.488*(x/2.8+.5), .506+.488*y], -1)
    elif trade in ('bread', 'cheese', 'cloth'):
        mat = 'wares'
        u, v, a, b = paint.uv(dict(bread='check', cheese='towel', cloth='stripe')[trade])
        tex = np.stack([u+(a-u)*(x/2.8+.5), v+(b-v)*y], -1)
    ao = np.clip(.77+.17*y+.15*wave, .42, 1)
    k.sheet(g, mat, uv=tex, ao=ao, two=True)
    if k.fine:
        k.line(g[:, 0], .009, JUTE if seed in (2, 4) else DARK)


def back(k, trade):
    """Keep clear of the central two serving positions, especially on Saturdays."""
    seed = TRADES.index(trade)
    r = Random(228+seed)
    # String, folded bags with staggered corners, and a cash tin with clasp.
    s = 1 if seed%2 else -1
    with k.at(s*1.274, 1.74, -.743, turn=-42*s):
        k.tube([(0, .07, -.045), (0, .09, .059), (0, 0, .063)], .006, STEEL, 4)
        for j in range(5):
            with k.at(y=-.015*j, z=.061+.006*j, roll=r.uniform(-9, 9)):
                k.box(-.084, -.30, 0, .084, 0, .005, JUTE if j%2 else ENAMEL, 'b')
                k.box(-.083, -.293, .005, .083, -.26, .007, JUTE, 'bud')
        k.line([(-.04, -.04, .10), (0, .050, .075), (.058, -.031, .101)], .004, DARK)
    with k.at(.938, .831, -.61, turn=7*math.sin(seed)):
        k.box(-.14, 0, -.10, .14, .085, .10, market.BLUE if seed%2 else DARK)
        k.box(-.144, .072, -.104, .144, .096, .104, STEEL)
        k.box(-.021, .042, -.11, .021, .087, -.104, LIP)
        k.line([(-.047, .097, 0), (-.042, .117, 0), (.042, .117, 0), (.047, .097, 0)], .009, INK)
    for i in range(4):
        with k.at(-.91+.088*i, .035, -.54, turn=r.randrange(180)):
            k.lathe([(.03, 0), (.05, .045), (.029, .08), (0, .09)], 5, JUTE, ao=.57)


def fish_board(k, late):
    r = Random(316)
    with k.at(0, .839, .874, tilt=12):
        k.box(-1.376, 0, -1.275, 1.376, .054, 0, STEEL, 'd')
        k.box(-1.38, .04, -.022, 1.38, .123, .005, LIP)
        k.box(-1.38, .044, -1.278, 1.38, .119, -1.25, STEEL)
        for x in (-1.36, -.789, -.251, .341, .81, 1.36):
            k.box(x-.012, .05, -1.26, x+.012, .125, -.02, LIP, 'dfb')
        for i, (x, width, species, rows, length) in enumerate([
                (-1.075, .545, 0, 8, .381), (-.52, .514, 2, 5, .335),
                (.045, .569, 1, 6, .448), (.574, .444, 3, 8, .157), (1.085, .528, 4, 0, 0)]):
            if not k.fine:
                k.box(x-width/2, .054, -1.24, x+width/2, .102, -.03, FOAM, 'd')
                if not (late and i == 4):
                    for j in range(4):
                        body = [STEEL, JUTE, ENAMEL, LIP, RED][i]
                        k.box(x-width*.38, .104, -.31-j*.256, x+width*.38, .14, -.18-j*.256, body, 'd')
                continue
            with k.at(x, 0, -.636):
                ice(k, width, 1.23, .092 if late else .103, r)
            if species < 4:
                for j in range(rows):
                    if late and j%3 == i%3:
                        continue
                    z = -.147-(j+.5)*1.01/rows
                    lift = .144-.021*((z+.63)/.58)**2
                    for sign in ((-1, 1) if species == 3 else (0,)):
                        fish(k, x+r.uniform(-.018, .018)+sign*.089, lift-(.012 if late else 0),
                             z+r.uniform(-.017, .017), species, length*r.uniform(.87, 1.06),
                             ((j+i+sign)%2)*180+r.uniform(-9, 10), r.uniform(-3, 3))
            else:
                crab(k, x, .124, -.337, 13)
                if not late:
                    crab(k, x-.048, .137, -.67, -21)
                whelks(k, x+.028, .106, -.995, r)
                card(k, x+.115, .241, -.79, 5, -9)
            parsley(k, x-.144, .119, -.134, r)
            parsley(k, x+.151, .117, -1.156, r)
            card(k, x+.055, .155, -.089, i, r.uniform(-10, 10))
    for x in (-1.25, -.06, 1.26):
        k.box(x-.03, .83, -.38, x+.03, 1.104, -.31, DARK, 'du')
    if not k.fine:
        return
    k.box(-1.119, .831, -.776, -.757, 1.155, -.464, STEEL, 'd')
    scales(k, -.931, 1.155, -.607, 14)
    with k.at(.61, 1.846, -.824, roll=-1):
        k.box(-.531, -.011, -.024, .531, .191, 0, market.WOOD)
        market.pane(k, -.515, 0, .515, .18, .002, uv(512,936,512,88), 'goods3')
        for side in (-.458, .458):
            k.bars([(side, .186, -.014)], [(side, .661, .039)], .008, JUTE)
    # Side rack fixed to the post, steels and knives with their blades down.
    with k.at(1.286, 1.297, -.614, turn=86):
        k.box(-.15, -.237, -.019, .162, .026, .015, PINE)
        for j in range(4):
            x = -.098+.065*j
            k.box(x-.018, -.2+j*.024, .015, x+.018, .027, .022, LIP)
            k.box(x-.009, .027, .012, x+.009, .148, .032, INK if j%2 else RED)
        k.box(-.165, -.051, .023, .177, -.027, .049, STEEL)
    # Long bib, two ties and neck loop over the other post.
    with k.at(1.33, 1.52, -.45, turn=90):
        u, v = np.meshgrid(np.linspace(-1, 1, 12), np.linspace(0, 1, 9), indexing='ij')
        w = .245-.114*np.clip((v-.57)*3, 0, 1)
        k.sheet(np.stack([w*u, v*.875-.815+.016*np.cos(7*u), .023*np.cos(11*u+v*2)], -1),
                'goods3', two=True, uv=np.stack([.75+.225*u, .507+.484*v], -1))
        k.line([(-.105, 0, 0), (-.064, .18, 0), (.20, .271, -.036), (.105, 0, 0)], .017, ENAMEL)
        k.box(.18, .239, -.072, .216, .275, .026, STEEL)
        for s in (-1, 1):
            k.line([(.218*s, -.31, 0), (.26*s, -.48, 0), (.239*s, -.751, .035)], .014, ENAMEL)
    # Drain spout with the end of a drip.
    k.tube([(-1.364, .891, .835), (-1.578, .863, .847), (-1.578, .75, .85)], .019, LIP, 7, cap=False)
    k.lathe([(0, -.02), (.008, -.012), (.003, 0)], 6, LIP, (-1.578, .74, .85))
    path = [(-1.364, .869, -.21), (-1.449, .663, -.20), (-1.44, .184, .271)]
    for a in np.linspace(0, 4.68*PI, 43):
        path.append((-1.299-.138*math.cos(a), .031+.004*a, .459+.204*math.sin(a)))
    k.tube(path, .014, ('gloss', rgb(33, 93, 73)), 5)


def fruit_tray(k, kind, stock, r):
    w, d = .637, .368
    h = .119
    if k.fine:
        crate(k, w, d, h, PINE)
    else:
        k.box(-w/2, 0, -d/2, w/2, h, d/2, PINE, 'du')
    size = {11: .082, 12: .087, 13: .099, 14: .105, 15: .096, 7: .039,
            5: .048, 2: .053, 3: .049, 4: .044, 6: .045}.get(kind, .047)
    col, rows = ((3,2) if kind >= 11 else (6,3) if kind in (4,7) else (5,3))
    size = max(size, .054 if col == 5 else .049)
    if not stock:
        return
    base = .101 if stock == 2 else .048
    if not k.fine:
        colour = [(151, 46, 30), (151, 172, 69), (204, 113, 30), (209, 177, 58), (161, 34, 21),
                  (133, 98, 63), (172, 123, 69), (85, 52, 73), (176, 55, 34), (165, 143, 108),
                  (210, 196, 165), (63, 99, 41), (71, 113, 52), (192, 189, 143), (68, 99, 46), (76, 109, 43)]
        k.box(-.292, .041, -.165, .292, base+size, .165, ('cloth', rgb(*colour[kind])), 'd')
        return
    skin = paint.uv('skins', kind, 4)
    spacing = (.594/col, .336/rows)
    pts = []
    for j in range(rows):
        for i in range(col):
            x = (i+.5-col*.5)*spacing[0]+r.uniform(-.008, .008)
            z = (j+.5-rows*.5)*spacing[1]+r.uniform(-.008, .008)
            if stock == 1 and r.random() < .41:
                continue
            y = base+r.uniform(-.016, .014)+.026*(1-abs(x)*3.3)
            x += .013*math.sin(j*12+i*4+kind)*(1-abs(x)*2.7)
            z += .012*math.sin(i*2+j*3+kind)
            pts.append((x, y, z, r.uniform(.89, 1.109), r.random()*6.28))
            if stock == 2 and i < col-1 and j < rows-1 and r.random() < .394:
                pts.append((x+spacing[0]*.49, y+size*1.14, z+spacing[1]*.52, r.uniform(.934, 1.084), r.random()*6))
    if stock == 2:
        # Put the last handful into the hollows of the first course.
        if col >= 5:
            extra = Random(277*kind + int(pts[0][4]*117))
            gaps = [(i,j) for i in range(col-1) for j in range(rows-1)]
            extra.shuffle(gaps)
            added = 0
            for i,j in gaps:
                x = (i+1-col*.5)*spacing[0]+extra.uniform(-.012,.012)
                z = (j+1-rows*.5)*spacing[1]+extra.uniform(-.011,.011)
                if any(y > base+size*.78 and math.hypot(x-u,z-v) < size*1.47 for u,y,v,_,_ in pts):
                    continue
                pts.append((x,base+size*1.54,z,extra.uniform(.92,1.1),extra.uniform(0,6.28)))
                added += 1
                if added == 2:
                    break
        k.box(-.293, .013, -.172, .293, base-.018, .17, ('cloth', rgb(92, 59, 32)), 'd')
    market.domes(k, pts, (spacing[0]*.553, size*1.08, spacing[1]*.554), skin,
                 8 if col < 4 else 7, 3 if col < 4 else 2, 2.16, 117)
    if kind < 2:
        for x, y, z, s, _ in pts[::6]:
            k.bars([(x, y+size*s*.89, z)], [(x+.006, y+size*s+.012, z)], .004, PINE)


def greengrocer(k, veg, cold, late):
    r = Random(639 if veg else 317+int(cold))
    kinds = ([4, 5, 6, 11, 12, 13, 4, 5, 15, 6, 12, 13] if veg else
             [0, 2, 1, 7, 1, 3, 0, 2, 14 if not cold else 1, 2, 7, 3])
    for i, kind in enumerate(kinds):
        j, b = divmod(i, 4)
        x = -.996+.664*b
        y, z = .908+.173*j, .643-.422*j
        if k.fine:
            k.box(x-.324, .83, z-.183, x+.324, y-.058, z+.171, 'planks', 'd')
        with k.at(x, y, z, turn=r.uniform(-2, 2), tilt=16):
            fruit_tray(k, kind, 2 if not late else r.choice([0, 1, 1, 2]), r)
            if k.fine and i in (0, 1, 3, 4, 6, 9, 11):
                label = {0: 6, 1: 11, 2: 7, 3: 7, 4: 8, 5: 9, 6: 13, 7: 14}.get(kind, 10)
                if kind != 3:
                    card(k, r.uniform(-.12, .14), .156, .167, label, r.uniform(-9, 9), .146)
    if k.fine:
        scales(k, -.815, .83, -.604, -13)
        if not veg:
            for i, x in enumerate((-.87, .27, .96)):
                k.tube([(x, 2.202, .709), (x, 1.887+.076*(i%2), .716)], .005, JUTE, 4)
                for j in range(5):
                    with k.at(x, 1.897+.076*(i%2), .715, turn=j*60):
                        k.tube([(0, 0, .012), (0, -.086, .071), (0, -.161, .085), (0, -.213, .053)],
                               [.011, .026, .023, .007], ('gloss', rgb(199, 173+j*4, 57)), 5)


def old_stock(k, trade, late, cold):
    """Use the town's existing models of the individual wares without
    inheriting their duplicate skirts, temporary boxes and keeper's stool."""
    fn = dict(bread=market.baker, cheese=market.cheeses, flowers=market.florist,
              cloth=market.draper, crockery=market.potter, books=market.books,
              records=market.records, tools=market.ironmonger)[trade]

    def folds(kit_, x0, x1, y0, y1, z, *args, **kw):
        if z < .86 or y0 > .6:
            market.folds(kit_, x0, x1, y0, y1, z, *args, **kw)

    def weigh(kit_, x, z, y=.83, turn=8):
        scales(kit_, x, y, z, turn)

    scope = dict(vars(market), folds=folds, behind=lambda *a, **kw: None, scales=weigh)
    # Bind just this maker. Leave market.py's builders intact for the hall.
    maker = FunctionType(fn.__code__, scope, fn.__name__, fn.__defaults__)
    first = len(k.parts)
    k.fine = trade != 'crockery'
    maker(k, .49 if late else 1., **({'winter': cold} if trade == 'flowers' else {}))
    k.fine = True
    if trade in ('books', 'flowers', 'records', 'tools', 'cloth'):
        k.parts[first:] = [p for p in k.parts[first:] if not (p[0][:, 2].mean() > .91 and p[0][:, 1].min() < .78)]
    if trade == 'crockery':
        for i in range(5):
            with k.at(-1.17+.21*i, .841, .68):
                for j in range(2 if late else 4):
                    k.lathe([(.06, .012*j), (.099, .016+.012*j), (.099, .021+.012*j)],
                            12, [market.BLUE, ENAMEL, market.WHITE][(i+j)%3], cap=False)
        for i in range(4):
            market.cup(k, .37+.22*i, .84, .33, [ENAMEL, market.BLUE][i%2], i*41)
    if trade in ('bread', 'cheese'):
        # Soft round rolls and apple-sized truckles in the front baskets.
        if trade == 'bread':
            for i in range(4 if late else 9):
                x = -.98+(i%3-1)*.136
                market.domes(k, [(x, .967, .399+.12*(i//3), .96, i*.718)],
                             (.063, .059, .061), paint.uv('bread', 0, 2), 8, 3, 2.6, 134)
        else:
            for i in range(2 if late else 4):
                k.lathe([(.062, 0), (.073, .009), (.073, .048), (.064, .059)], 12, RED,
                        (.985+.154*(i%2), .88+.06*(i//2), .63))
    if trade == 'books':
        for i in range(12):
            with k.at(-1.18+.206*i, .864, .078, turn=i*7-30):
                market.pane(k, -.07, 0, .07, .017, 0, paint.uv('covers', i%9, 3))
                k.box(-.07, 0, -.03, .07, .202, -.003, JUTE, 'd')
                market.pane(k, -.07, 0, .07, .202, .001, paint.uv('covers', i%9, 3))
    if trade == 'records':
        for i in range(4):
            with k.at(-.92+.55*i, .968, .32, tilt=-9, turn=3-i):
                market.pane(k, -.146, 0, .146, .296, .02, paint.uv('records', i, 2), two=True)
    if trade == 'cloth':
        for i in range(5):
            k.line([(-1.14+.51*i, 2.15, -.8), (-1.09+.51*i, 2.4, -.77),
                    (-1.04+.51*i, 2.15, -.8)], .012, DARK)


def distant(k, trade, late):
    # Keep the different stepped silhouettes from the far side of the square.
    material = dict(bread=('goods', 'bread'), cheese=('goods', 'cheese'), flowers=('wares', 'floral'),
                    cloth=('wares', 'paisley'), crockery=('wares', 'plate'), books=('wares', 'covers'),
                    records=('wares', 'records'), tools=('wares', 'tools'))
    m, name = material[trade]
    tall = trade in ('flowers', 'books', 'tools', 'records', 'cloth')
    for j in range(2):
        for i in range(5):
            if late and (j+3*i)%4 == 1:
                continue
            x, z = (i-2)*.522, .477-j*.619
            y = .91+(.42 if tall else .17)*j+.053*math.cos(i*7)
            k.box(x-.253, .83, z-.258, x+.253, y, z+.258, PINE, 'duf')
            market.flat(k, x-.25, z-.258, x+.25, z+.258, y, paint.uv(name), m)
            market.pane(k, x-.251, .83, x+.251, y, z+.258, paint.uv(name), m)


def boards(k, trade, late=False, cold=False):
    skirt(k, trade)
    if trade == 'fish':
        fish_board(k, late)
    elif trade in ('fruit', 'veg'):
        greengrocer(k, trade == 'veg', cold, late)
    elif k.fine:
        old_stock(k, trade, late, cold)
    else:
        distant(k, trade, late)
    if k.fine:
        back(k, trade)


def make(fn, *args):
    pair = []
    for fine in (True, False):
        k = Kit(fine)
        fn(k, *args)
        pair.append(k)
    return pair


# Loose bodies use the same pivot as loose_things.py (centre of the foot).
def article(k, name):
    fine = k.fine
    n = 14 if fine else 6
    r = Random(913)
    if not fine and name in ('tea', 'salt', 'ash', 'sack', 'bucket', 'blooms'):
        _, rad, h = LOOSE[name]
        k.lathe([(rad*.84, 0), (rad, h*1.93), (0, h*1.96)], 6,
                dict(tea=ENAMEL, salt=ENAMEL, ash=GLASS, sack=JUTE).get(name, STEEL), cap=False)
    elif not fine and name == 'paper':
        k.quads([[(-.06, .013, .05), (.05, .017, .04), (.07, .022, -.04), (-.05, .01, -.05)]], ENAMEL)
    elif name in ('foam', 'catch', 'flat'):
        if fine:
            foam(k, r, {'foam': None, 'catch': 0, 'flat': 2}[name], .56, .39)
        else:
            k.box(-.28, 0, -.195, .28, .185, .195, FOAM, 'd')
    elif name == 'broom':
        k.tube([(0, .081, 0), (.03, 1.322, -.123)], .012, PINE, 7 if fine else 4, cap=False)
        k.box(-.151, .064, -.03, .151, .101, .03, JUTE)
        k.box(-.146, 0, -.024, .146, .064, .024, DARK, 'u')
        if fine:
            for i in range(11):
                x = (i-5)*.026
                k.box(x-.009, .002, -.027, x+.009, .062, .027, INK, 'du')
    elif name == 'crate':
        if fine:
            crate(k)
        else:
            k.box(-.24, 0, -.175, .24, .24, .175, PINE, 'd')
    elif name == 'bucket':
        k.lathe([(.115, 0), (.154, .266), (.164, .273), (.16, .286), (.15, .276),
                 (.11, .01)], n, STEEL, cap=False)
        k.lathe([(.143, .24), (0, .24)], n, ('gloss', rgb(65, 83, 88)), cap=False)
        if fine:
            k.tube([(.158*math.cos(t), .236-.1*math.sin(t), .136*math.sin(t))
                    for t in np.linspace(0, PI, 13)], .005, DARK, 4)
    elif name == 'keg':
        k.lathe([(.21, 0), (.23, .04), (.255, .305), (.228, .58), (.202, .608),
                 (.19, .606), (.19, .575), (0, .575)], n, STEEL, cap=False)
        for y, rad in ((.018, .236), (.139, .25), (.422, .251), (.566, .235)):
            k.lathe([(rad, y), (rad, y+.033)], n, DARK, cap=False)
        if fine:
            k.lathe([(.054, .576), (.054, .612), (.022, .616)], 10, LIP)
            k.lathe([(.021, .615), (.021, .621)], 9, RED)
            for s in (-1, 1):
                k.box(-.071, .503, .238*s-.002, .071, .55, .238*s+.002, INK, 'ud')
    elif name == 'beer':
        if fine:
            crate(k, .437, .319, .212, ('wood', rgb(125, 82, 44)))
            for i in range(12):
                with k.at((i%4-1.5)*.092, .019, (i//4-1)*.094):
                    k.lathe([(.038, 0), (.038, .168), (.014, .212), (.014, .272), (.017, .277)],
                            7, [GLASS, ('gloss', rgb(82, 49, 24))][i%2])
        else:
            k.box(-.22, 0, -.16, .22, .215, .16, PINE)
    elif name == 'dog':
        k.lathe([(.145, 0), (.135, .06), (.123, .076), (.107, .075), (.097, .005)],
                n, market.RED, cap=False)
        k.lathe([(.108, .062), (0, .062)], n, LIP, cap=False)
    elif name == 'tea':
        k.lathe([(.045, 0), (.078, .009), (.084, .019), (.073, .017), (.046, .008)],
                n, ENAMEL, cap=False)
        with k.at(y=.01):
            market.cup(k, 0, 0, 0, market.WHITE, 38)
            k.lathe([(.04, .078), (0, .078)], n, ('gloss', rgb(129, 82, 48)), cap=False)
            k.lathe([(.044, .070), (.044, .074)], n, market.BLUE, cap=False)
            k.bars([(-.029, .002, -.028)], [(-.094, .016, .047)], .007, LIP)
    elif name == 'ash':
        k.lathe([(.053, 0), (.064, .031), (.054, .034), (.043, .009), (0, .009)], n, GLASS, cap=False)
        if fine:
            for i in range(3):
                with k.at(.02*i-.018, .015, 0, turn=i*48):
                    k.tube([(0, 0, -.016), (0, 0, .017)], .0045, ENAMEL, 6)
                    k.tube([(0, 0, .008), (0, 0, .017)], .0047, JUTE, 6)
    elif name == 'salt':
        k.lathe([(.029, 0), (.028, .076), (.017, .092)], 8, ENAMEL)
        k.lathe([(.021, .09), (.019, .105), (.009, .112)], 10, LIP)
        if fine:
            k.lathe([(.024, .082), (.024, .086)], 8, RED, cap=False)
    elif name == 'paper':
        x, z = np.meshgrid(np.linspace(-.067, .067, 6), np.linspace(-.048, .05, 5), indexing='ij')
        h = np.random.default_rng(103).uniform(.001, .025, x.shape)
        k.sheet(np.stack([x, h+np.abs(x*z)*3, z], -1), 'goods3', two=True, smooth=False,
                uv=np.stack([.436+x*.76, .123-z*.57], -1))
    elif name == 'apple':
        market.domes(k, [(0, .038, 0, 1, .72)], (.04, .038, .04), paint.uv('skins', 0, 4),
                     9 if fine else 5, 5 if fine else 3, 2.5, 178)
        if fine:
            k.bars([(0, .072, 0)], [(.009, .09, 0)], .004, PINE)
    elif name == 'sack':
        t, y = np.meshgrid(np.linspace(0, math.tau, n+1), [0, .043, .33, .456, .47, .433], indexing='ij')
        rad = np.array([.139, .177, .186, .159, .179, .145])[None, :]*(1+.072*np.sin(7*t+5*y))
        k.sheet(np.stack([rad*np.cos(t), y*(1+.047*np.cos(t*3+2)), -rad*np.sin(t)], -1),
                JUTE, around=True)
        k.lathe([(.153, .437), (0, .462)], n, JUTE, cap=False)
        if fine:
            market.domes(k, [(.108*math.sin(i*2.38)*math.sqrt(i/9), .454, .108*math.cos(i*2.38)*math.sqrt(i/9),
                              r.uniform(.88, 1.1), i*.74) for i in range(10)], (.046, .041, .05),
                         paint.uv('skins', 5, 4), 6, 2, 2.1, 134)
    elif name == 'blooms':
        market.bucket(k, 0, 0, 0, 75, STEEL, .97)
    elif name == 'reading':
        if fine:
            crate(k, h=.175)
            for i in range(8):
                with k.at((i%2-.5)*.19, .018, .12-.071*(i//2), tilt=-7, turn=r.uniform(-4, 4)):
                    k.box(-.082, 0, -.035, .082, .218, .0, ENAMEL)
                    market.pane(k, -.084, 0, .084, .22, .001, paint.uv('covers', i, 3))
        else:
            k.box(-.24, 0, -.175, .24, .21, .175, PINE)
    else:
        raise KeyError(name)


# Radius and half-height of the solver shape in metres, not the visual bounds.
LOOSE = dict(broom=('board', .094, .653), foam=('carton', .232, .0925), catch=('crate', .232, .102), flat=('crate', .232, .102),
             crate=('crate', .205, .12), bucket=('bucket', .141, .143), keg=('crate', .236, .305),
             beer=('crate', .188, .146), dog=('pot', .123, .038), tea=('can', .061, .049),
             ash=('pot', .058, .017), salt=('bottle', .024, .056), paper=('paper', .049, .014),
             apple=('fruit', .039, 0.), sack=('bag', .19, .222), blooms=('pot', .131, .241),
             reading=('crate', .20, .117))


def basket(k, fork):
    with k.at(-.02 if not fork else 0., .762-(.83 if fork else 0), .576-(.33 if fork else 0)):
        k.box(-.159, 0, -.098, .159, .011, .098, DARK)
        for i in range(6 if k.fine else 2):
            t = i/(5 if k.fine else 1)
            w, d, h = .158+.042*t, .096+.042*t, .008+.239*t
            k.line([(-w, h, d), (w, h, d), (w, h, -d), (-w, h, -d)], .009 if i not in (0, 5) else .013,
                   ('metal', rgb(61, 65, 64)), closed=True)
        for side in (-1, 1):
            k.bars([(side*.121, .015, -.097)], [(side*.072, .21, -.23)], .014, STEEL)
            if k.fine:
                for i in range(9):
                    x = (i-4)/4
                    k.bars([(.158*x, 0, .095*side)], [(.20*x, .247, .138*side)], .005, DARK)
                for i in range(5):
                    z = (i-2)/2
                    k.bars([(.158*side, 0, .095*z)], [(.20*side, .247, .138*z)], .005, DARK)


def papers(k):
    if not k.fine:
        return
    # Match the shallow newsstand of fit_s_things (84 percent width, 55 depth).
    for j in range(3):
        for i in range(8):
            x, y = (i*154-539)*.84/M, (438+195*j)/M
            market.pane(k,x-.131,y,x+.131,y+.374,.106,ticket(16+(i+i//3+2*j)%3),'goods3')
        y = (426+195*j)/M
        k.box(-1.26,y,-.01,1.26,y+.024,.174,PINE)
    for i in range(6):
        x,y = (-560+224*i)*.84/M, (440+14*(i%3))/M
        market.pane(k,x-.168,.949,x+.168,y,.69,ticket(16+i%3),'goods3')
        market.flat(k,x-.171,.526,x+.171,.689,y+.006,ticket(16+i%3),'goods3')
    with k.at(-.855, .213, .635, turn=3, tilt=-5):
        k.box(-.233, 0, -.029, .233, .538, 0, DARK)
        market.pane(k, -.212, .243, .212, .517, .002, ticket(19), 'goods3')
        market.pane(k, -.212, .023, .212, .245, .002, ticket(18), 'goods3')


def wet(k):
    # Ground itself gets wet, see G3DR. Only the glints of scales stand proud.
    r = Random(517)
    for i in range(4 if k.fine else 1):
        with k.at(r.uniform(-.207,.28), .01, r.uniform(-.118,.13), turn=i*79, roll=i-4):
            k.lathe([(.007, 0), (0, .003)], 7, LIP if i%3 else RIM, cap=False)


PLAN = ('fruit bread flowers veg cheese fish cloth fruit books veg crockery records bread fish veg '
        'tools flowers fruit cloth cheese veg books').split()
WHEN = 0x2000
PITCH = 0x6d000000  # city_nods.cpp, including the physical set-out bit
BINS = 0x6f000000


def displays(sec):
    """Ten bays by location. Use the live frontage seeds in case other steps have changed them."""
    targets = {2:(222.915, 300.132), 3:(222.645, 298.767), 4:(223.170, 297.869),
               5:(224.490, 297.446), 7:(227.493, 296.682), 8:(229.540, 296.426),
               11:(235.029, 260.440), 12:(236.527, 260.079), 14:(239.561, 259.804),
               19:(253.814, 256.956)}
    fac = np.frombuffer(sec[b'FACD'], FACADE)
    rows, header = [], []

    def box(x, y, z, a, b, c, paint, lean=0., gloss=-1.):
        rows.extend([(x, y, z, lean), (a, b, c, gloss), (*paint, 0.)])

    def oval(x, y, z, a, b, c, paint, gloss=.28):
        box(x, y, z, a, b, c, paint, gloss=gloss)

    oak, gold, linen = (.215,.115,.057), (.63,.395,.134), (.714,.642,.504)
    iron, red, jade = (.048,.046,.041), (.294,.045,.027), (.028,.099,.072)
    dark, cream = (.086,.046,.025), (.836,.707,.503)
    start = fac['o'][:,::2]
    for bay, pos in targets.items():
        delta = np.array(pos)*1024-start
        cell = np.sum(delta*fac['along'],axis=1)/fac['cell'][:,0].clip(1)
        j = np.floor(cell).astype(int)
        miss = np.linalg.norm(delta-fac['along']*((j+.5)*fac['cell'][:,0])[:,None],axis=1)
        candidates = np.flatnonzero((miss < 24) & (j >= 0) & (j < fac['cols']))
        assert len(candidates), (bay, pos)
        cells = np.frombuffer(sec[b'GRID'], '<u2')
        module = 'timber_shop' if bay < 6 else 'shop_plate_door' if bay == 8 else 'shop_door' if bay == 11 else 'shop_wood'
        kinds = cells[fac['grid'][candidates]+j[candidates]]
        candidates = candidates[kinds == facade.NAMES.index(module)]
        assert len(candidates), (bay, module)
        i = candidates[miss[candidates].argmin()]
        seed = int(fac[i]['seed']) ^ (int(j[i])*2654435)
        wide = fac[i]['cell'][0]/M*(.425 if bay < 6 else .352 if bay in (8,11) else .447)
        first = len(rows)
        deck = .107 if bay < 6 else .218
        bar = bay in (8,11,19)
        if bar:
            # The top of the etched panel is at .47 of the module height.
            deck = fac[i]['cell'][1]/M*(.407 if bay == 8 else .351)
        box(0,deck-.028,.344,wide,.028,.286,dark if bar else oak)
        box(0,deck-.008,.058,wide,.005,.005,gold)
        if not bar:
            box(0,deck*.43,.081,wide,.45*deck,.012,dark)
            if bay != 14:
                box(.05,deck+.072,.466,wide*.81,.072,.134,oak)
        if bay in (2,5,7):
            # Floury bloomers and glace cherries, a turned cake stand.
            buns = bay != 2
            pitch = .176 if buns else .296
            for t in range(-10,11):
                x = t*pitch
                if abs(x) > wide-.19 or (bay == 7 and x < -.06):
                    continue
                h = .073+.011*math.sin(t*74)
                crust = (.61+.14*math.sin(t*19), .297+.13*math.sin(t*19), .063)
                oval(x,deck+h*.74,.225,pitch*.48,h,.096,crust,.067)
                if buns:
                    oval(x,deck+h*1.47,.218,.067,.025,.072,linen,.19)
                    oval(x,deck+h*1.83,.204,.014,.014,.014,red,.4)
                else:
                    for k in (-1,0,1):
                        oval(x+k*.053,deck+h*1.443,.186,.012,.016,.043,cream,.05)
            x = {2:.57, 5:-.66, 7:-.47}[bay]
            y, z = (deck,.253) if bay == 7 else (deck+.144,.461)
            oval(x,y+.018,z,.116,.018,.111,linen)
            oval(x,y+.077,z,.032,.085,.032,linen)
            oval(x,y+.161,z,.198,.024,.176,cream)
            for k in range(4):
                oval(x,y+.211+k*.038,z,.156,.039,.147,cream if k%2 else (.451,.182,.057),.148)
            oval(x,y+.37,z,.028,.028,.028,red,.6)
        elif bay == 3:
            for k in range(4):
                x = -.976+.178*k
                h = .87-.084*k
                box(x+.143*h,.11+h,.243,.007,h,.007,iron,.143)
                box(x+.031,.332,.243,.023,.221,.021,gold,.143)
                for l in range(3):
                    y = .593+.329*l
                    box(x+.143*(y-.11),y,.241,.012,.016,.011,red,.143)
                oval(x+.069,.431,.173,.069,.069,.032,iron,.55)
                oval(x+.069,.431,.146,.049,.049,.018,gold,.74)
                oval(x+.069,.431,.127,.014,.014,.014,iron)
            for k in range(6):
                x = .191+.127*k
                y = .402+.078*math.sin(x*11.)
                box(x,y,.429,.004,.147,.004,linen)
                oval(x,y+.031,.43,.025,.056,.023,gold if k%2 else red,.45)
        elif bay == 4:
            for k in (-1,0,1):
                x,y = .572*k,deck+.136
                box(x,y,.211,.22,.136,.085,iron if k else red)
                box(x,y,.126,.212,.12,.007,(.128,.124,.103))
                box(x,y+.036,.113,.045,.021,.006,gold)
                box(x,y+.203,.211,.138,.012,.013,iron)
                for side in (-1,1):
                    a = x+.129*side
                    oval(a,y,.118,.08,.08,.014,(.021,.022,.019),.12)
                    oval(a,y,.106,.039,.039,.011,iron,.22)
                    box(a,y+.161,.211,.009,.043,.01,iron)
        elif bar:
            side = -1 if bay == 19 else 1
            x = side*{8:.894, 11:.598, 19:1.175}[bay]
            oval(x,deck+.03,.317,.149,.032,.147,oak)
            box(x,deck+.211,.317,.017,.211,.017,gold)
            oval(x,deck+.443,.317,.231,.16,.231,red if bay == 11 else jade,.38)
            oval(x,deck+.404,.317,.241,.022,.238,gold,.36)
            for k in range(5):
                h = .191+.066*math.sin(7.45*k+bay)
                x,z = side*(.128*k-(1.425 if bay == 19 else .91)),.166+.082*math.cos(k*2)
                bottle = (.144,.051,.015) if k%2 else jade
                oval(x,deck+h*.5,z,.052,h*.64,.05,bottle,.37)
                oval(x,deck+h+.026,z,.021,.086,.02,bottle,.42)
                box(x,deck+h*.47,z-.049,.032,.041,.003,red if k%3==1 else linen)
                box(x,deck+h+.106,z,.021,.01,.019,gold)
        elif bay == 12:
            for k in range(-13,14):
                if 2 < k < 9:
                    continue
                x, z = k/15, .175+.023*math.cos(k*11)
                h = .242+.066*math.cos(k*4.376)
                binding = red if math.sin(k*3.413)>.1 else jade if math.cos(k*11)>.17 else oak
                box(x,deck+h*.5,z+.112,.032,h*.5,.104,binding)
                box(x,deck+h*.77,z+.007,.024,.003,.005,gold)
                box(x,deck+h*.16,z+.007,.025,.005,.005,gold)
                box(x,deck+h*.59,z+.007,.018,.012,.005,linen)
            for k in range(6):
                x,y = .372+.014*math.sin(k*2.3),deck+.024+.049*k
                box(x,y,.21,.154,.024,.114,jade if k%2 else red)
                box(x,y,.097,.142,.018,.004,linen)
        else:
            x = -.963
            oval(x,deck+.039,.355,.178,.04,.154,oak)
            box(x,.6,.355,.024,.38,.022,oak)
            oval(x,.96,.355,.2,.238,.149,jade,.06)
            oval(x,1.167,.355,.18,.26,.154,jade,.06)
            oval(x,1.32,.355,.245,.128,.142,jade,.07)
            oval(x,1.443,.355,.078,.107,.075,linen,.16)
            oval(x,1.562,.355,.057,.057,.057,gold,.37)
            oval(x,1.354,.345,.191,.103,.181,red,.06)
            oval(x+.102,1.187,.192,.049,.194,.02,red,.08)
            x,y = .252,deck+.137
            oval(x,y,.251,.143,.143,.081,gold,.58)
            oval(x,y,.196,.117,.117,.038,linen,.21)
            box(x-.028,y,.156,.039,.005,.004,iron)
            box(x,y+.044,.156,.004,.045,.004,iron)
            for side in (-1,1):
                oval(x+.092*side,y+.131,.251,.052,.041,.047,gold,.48)
        header.append((seed,first,len(rows),bay))
    print('windows',len(rows)//3,'solids', [row[0] for row in header])
    return np.array(header,'<u4').tobytes()+np.array(rows,'<f4').tobytes()


class Goods:
    def __init__(self, head, order, sec):
        self.head, self.order, self.sec = head, order, sec
        self.first = head[3]
        self.names = ['']*self.first+sec[b'PNAM'].decode().split('\0')[:-1]
        self.prop = {name: i for i, name in enumerate(self.names)}
        self.old = np.frombuffer(sec[b'MESH'], MESH)
        self.th = np.frombuffer(sec[b'THNG'], THING).copy()
        self.ground = shops.ground_fn(sec)
        self.repl, self.specs, self.more = {}, [], []
        self.pitches = sorted(self.th[self.th['mesh'] == self.prop['stall']],
                              key=lambda t: t['p'][0]*.83+t['p'][2]*2.9)
        self.positions = np.array([t['p'][::2] for t in self.pitches])
        self.count = Counter()

    def change(self, name, pair):
        self.repl[self.prop[name]] = shops.encode_lods_pair(pair)

    def extend(self, name, pair):
        row = self.old[self.prop[name]]
        v = np.frombuffer(self.sec[b'VERT'], VERTEX)
        ix = np.frombuffer(self.sec[b'INDX'], '<u4')
        result = []
        for (a, n), k in zip(zip(row['first'], row['count']), pair):
            used, t = np.unique(ix[a:a+n], return_inverse=True)
            orig = v[used+row['base']]
            if k.parts:
                more, tri, _ = k.finish(row['scale'])
                result.append((np.concatenate([orig, more]), np.r_[t.ravel(), tri+len(orig)].astype('<u4')))
            else:
                result.append((orig, t.ravel().astype('<u4')))
        self.repl[self.prop[name]] = result, row['scale']

    def extra(self, name, pair, near=11, far=46):
        assert name not in self.prop
        self.specs.append((name, *pair, near, far, 0))
        self.prop[name] = len(self.names)
        self.names.append(name)

    def models(self):
        self.change('stall', make(frame))
        self.change('stall_top', make(roof))
        for i in range(1, 6):
            self.extra('goods3_top'+str(i), make(roof, i), 26, 190)
        for trade in TRADES:
            for cold in ([False, True] if trade in ('flowers', 'fruit') else [False]):
                for late in (False, True):
                    name = 'market_'+trade+('_winter' if cold else '')+('_late' if late else '')
                    self.change(name, make(boards, trade, late, cold))
        self.extend('bicycle', make(basket, False))
        self.extend('bicycle.fork', make(basket, True))
        self.extend('newsstand', make(papers))
        for name in LOOSE:
            self.extra('goods3_'+name, make(article, name))
        self.extra('goods3_wet', make(wet), 10, 16)
        print('compacting live indices', len(self.repl), 'changed', len(self.specs), 'new', flush=True)
        shops.compact_and_replace_meshes(self.sec, self.repl, {})
        added = shops.append_new_props(self.head, self.sec, self.specs)
        assert all(self.prop[n] == m for n, (m, _) in added.items())
        self.mesh = np.frombuffer(self.sec[b'MESH'], MESH)
        rows = []
        for name, (kind, r, h) in LOOSE.items():
            mass = dict(broom=1.1, tea=.31, salt=.16, ash=.24, keg=13, catch=6., flat=6., beer=8.,
                        crate=2.1, sack=8., dog=.44, foam=.45).get(name, fit_loose.PRICE[kind])
            rows.append((self.prop['goods3_'+name]-self.first, fit_loose.KINDS.index(kind), r*M, h*M, mass, -2))
        # -2 means unsplittable and never used as a scrap from a torn bag.
        # Two old wire carriers already have glass bottles inside them.
        existing = set(np.frombuffer(self.sec[b'LOOS'], fit_loose.ROW)['mesh'])
        for name in ('obj2_milk_0', 'obj2_milk_1'):
            if name in self.prop and self.prop[name]-self.first not in existing:
                rows.append((self.prop[name]-self.first, fit_loose.KINDS.index('milkcrate'), .105*M, .132*M, 1.7, -2))
        self.sec[b'LOOS'] += np.array(rows, fit_loose.ROW).tobytes()

    def place(self, name, ref, x, z, turn=0, height=0, clock=0, row=None, size=1., pavement=True):
        mesh = self.prop.get('goods3_'+name, self.prop.get(name))
        assert mesh is not None, name
        a = int(ref['yaw'])*math.tau/65536
        u = ref['p'][0]+M*(x*math.cos(a)+z*math.sin(a))
        v = ref['p'][2]+M*(x*math.sin(a)-z*math.cos(a))
        y = self.ground(u, v)[0] if pavement else ref['p'][1]
        q = np.zeros((), THING)
        q['mesh'], q['p'] = mesh, (u, y+height*M, v)
        q['yaw'] = (int(ref['yaw'])+round(turn*65536/360)) & 65535
        q['scale'], q['tint'] = round(size*4096), 0xffffffff
        q['flags'], q['seed'] = (WHEN, clock) if clock else (0, (int(u)*391+int(v)) & 65535)
        q['far'] = min(19000, self.mesh[mesh]['near'][1])
        if row is None:
            self.more.append(q)
        else:
            for field in THING.names:
                row[field] = q[field]
        self.count[name] += 1
        return q

    def stalls(self):
        for t in self.th:
            name = self.names[t['mesh']]
            if not name.startswith(('yard97_fish_box_', 'yard97_crates_', 'yard97_sacks_', 'high_crate.',
                                    'print2_price_card', 'high_broom.', 'high_bucket.')):
                continue
            d = np.linalg.norm(self.positions-t['p'][::2], axis=1)/M
            i = int(d.argmin())
            square = d[i] < 2.55 and t['flags'] == WHEN
            clock = PITCH+i if square else 0
            if name.startswith('yard97_fish_box_'):
                ref = t.copy()
                layers = 3+int(name.endswith('_1'))
                for j in range(layers):
                    item = ('flat' if name.endswith('_1') else 'catch') if j == layers-1 else 'foam'
                    self.place(item, ref, 0, 0, turn=4*j, height=.185*j, clock=clock, row=t if j == 0 else None)
            elif square:
                if name == 'print2_price_card':
                    if PLAN[i%len(PLAN)] in ('fish', 'fruit', 'veg'):
                        t['far'] = 0  # new tickets follow stock, including late and spill states
                elif name.startswith(('yard97_crates_', 'high_crate.')):
                    ref = t.copy()
                    self.place('crate', ref, 0, 0, clock=clock, row=t)
                    if i%3:
                        self.place('crate', ref, -.015, .01, turn=11-i%8, height=.24, clock=clock)
                elif name.startswith('high_broom.'):
                    self.place('broom', t.copy(), 0, 0, clock=clock, row=t)
                elif name.startswith('yard97_sacks_'):
                    self.place('sack', t.copy(), 0, 0, clock=clock, row=t)
                else:
                    t['seed'] = clock
        for i, ref in enumerate(self.pitches):
            def put(name, x, z, turn=0):
                self.place(name, ref, x, z, turn, clock=PITCH+i)
            trade = PLAN[i%len(PLAN)]
            r = Random(795*i+65)
            if trade == 'fish':
                put('catch', .916, 1.164, r.uniform(-9, 6))
                put('flat', .285, 1.143, -4)
                put('bucket', -1.604, .902, 33)
                put('wet', -1.419, 1.124, 5)
            elif trade in ('fruit', 'veg'):
                side = 1 if i%2 else -1
                put('sack', side*1.177, 1.143, i*47)
                if trade == 'fruit':
                    for j in range(2):
                        put('apple', side*(.178+.38*j+r.random()*.091), 1.24+r.random()*.231, j*49)
            elif trade == 'flowers':
                for j in range(3):
                    put('blooms', -1.103+j*.385, 1.105+r.random()*.123, r.uniform(-60, 60))
            elif trade in ('books', 'records'):
                put('reading', -.896, 1.144, r.uniform(-7, 10))
            for j in range(2):
                x, z = (-.923 if j == 0 else .737), r.uniform(-.34, .24)
                put('crate', x, z, r.uniform(-14, 12))
                if trade != 'fish' and (i+j)%3 == 0:
                    self.place('crate', ref, x-.03, z+.02, 11, .24, clock=PITCH+i)
            # Wrapping, swept towards the back feet out of the way of the sellers.
            put('paper', (1 if i%2 else -1)*1.17, -r.uniform(.91, 1.062), i*37)

    def pavement(self):
        for t in self.th:
            name = self.names[t['mesh']]
            x, z = t['p'][::2]/1024
            if name == 'street_loose_table' and t['far'] > 0:
                r = Random(int(t['seed']))
                if abs(x-201.207) > .01 and r.random() < .32:
                    continue
                phase = r.random()*math.tau
                table_by_square = abs(x-201.207) < .01 and abs(z-282.364) < .01
                for i, (part, radius) in enumerate([('tea', .241), ('salt', .177), ('tea', .272),
                                                     ('ash', .225), ('paper', .33)]):
                    if i == 2 and r.random() < .5:
                        continue
                    a = phase+i*1.256+r.uniform(-.12, .12)
                    if table_by_square:
                        # Two diners at the side chairs, ashtray near the aisle.
                        a = (-.83, .025, 2.28, 1.23, -1.95)[i]
                    self.place(part, t, radius*math.sin(a), radius*math.cos(a), r.random()*360, .734,
                               pavement=False)
            if name == 'shops2_cellar_flap' and t['far'] > 0:
                if math.hypot(x-235.17, z-260.11) < .1:
                    self.place('keg', t, -1.03, -.057, -22)
                    self.place('beer', t, -1.58, -.123, 8)
                    self.place('dog', t, .94, -.13)
                elif math.hypot(x-229.22, z-296.18) < .1:
                    self.place('beer', t, .96, -.13, -7)
                    self.place('dog', t, -1.32, -.15)
        self.steps()

    def steps(self):
        # Domestic deliveries sit against the hinge pier. Keep room entrances clear.
        locked = set(np.frombuffer(self.sec[b'ROOM'], '<u4').reshape(-1, 21)[:, 12])
        f = np.frombuffer(self.sec[b'FACD'], FACADE)
        cells = np.frombuffer(self.sec[b'GRID'], '<u2')
        doors = {facade.NAMES.index(n) for n in ('house_door', 'timber_door')}
        done = []
        milk = 5+(11 << 5)+(1 << 24)
        carriers = np.flatnonzero(np.isin(self.th['mesh'], [m for n,m in self.prop.items() if n.startswith('obj2_milk_')]))
        self.th['flags'][carriers] = WHEN
        self.th['seed'][carriers] = milk
        for i, front in enumerate(f):
            x, y, z = front['o']
            if i in locked or not any(abs(x/1024-u) < w and abs(z/1024-v) < h
                    for u, v, w, h in [(221, 303, 12, 14), (231, 261, 13, 10), (135, 415, 9, 9)]):
                continue
            a, b = front['along']
            cw = float(front['cell'][0])
            start = int(front['grid'])
            for j, m in enumerate(cells[start:start+int(front['cols'])]):
                if m not in doors or cw < 949:
                    continue
                u, v = x+a*(j+.5)*cw, z+b*(j+.5)*cw
                ground, flag = self.ground(u+b*120, v-a*120)
                if abs(y-ground) > 85 or any(math.hypot(u-p, v-q) < 7*M for p, q in done):
                    continue
                ref = np.zeros((), THING)
                ref['p'], ref['yaw'] = (u, ground, v), round(math.atan2(b, a)*65536/math.tau) & 65535
                if len(done) < 3 or 214 < u/1024 < 240:
                    print('at door', 'bins' if len(done)%3 == 1 else 'milk',
                          '%.5f %.5f %.3f' % (u/1024, v/1024, math.degrees(math.atan2(b,a))))
                if len(done)%3 == 1:
                    for sign in (-1, 1):
                        self.place('street_loose_sack00' if sign == 1 else 'street_loose_sack11',
                                   ref, -.97+sign*.224, .503, sign*28, clock=BINS+3, size=.81)
                else:
                    nearby = self.th['p'][carriers][:,::2]-[u,v]
                    if not (np.linalg.norm(nearby,axis=1) < 1.25*M).any():
                        for xx in (.684, .811):
                            self.place('street_loose_milk', ref, xx, .302, clock=milk, size=.87)
                done.append((u, v))
        print('deliveries', len(done))

    def save_rows(self):
        # THNG order is persistent (climbing holds, finds, cars, doors). A second
        # per-chunk span at the tail leaves even the unchunked car pool intact.
        extra = np.array(self.more, THING)
        cell = np.clip((extra['p'][:, ::2]/32768).astype(int), 0, 15)
        ids = cell[:, 0]*16+cell[:, 1]
        perm = np.argsort(ids, kind='stable')
        edges = np.searchsorted(ids[perm], np.arange(257))
        spans = np.stack((edges[:-1]+len(self.th), np.diff(edges)), 1).astype('<u4')
        assert b'GDS3' not in self.sec
        self.order.append((b'G3DR', 4))
        drains = np.flatnonzero(extra['mesh'][perm] == self.prop['goods3_wet'])+len(self.th)
        self.sec[b'G3DR'] = drains.astype('<u4').tobytes()
        self.order.append((b'G3WD', 16))
        self.sec[b'G3WD'] = displays(self.sec)
        self.order.append((b'GDS3', 8))
        self.sec[b'GDS3'] = spans.tobytes()
        self.sec[b'THNG'] = self.th.tobytes()+extra[perm].tobytes()
        print('appended', len(extra), 'placed including reused rows', dict(self.count))

    def report(self):
        def triangles(mesh, name):
            return mesh[self.prop[name]]['count'][:2].astype(np.int64)//3

        base = triangles(self.old, 'stall')+triangles(self.old, 'stall_top')
        roof_max = np.max([triangles(self.mesh, n) for n in ['stall_top']+['goods3_top'+str(i) for i in range(1, 6)]], 0)
        rebuilt = triangles(self.mesh, 'stall')+roof_max
        for trade in TRADES:
            for suffix in ('', '_late', '_winter', '_winter_late'):
                n = 'market_'+trade+suffix
                if n not in self.prop:
                    continue
                a, b = base+triangles(self.old, n), rebuilt+triangles(self.mesh, n)
                print(n, *a, '->', *b)
                assert b[0] <= 12000 and b[1] < 900, (n, b)
        placed = np.frombuffer(self.sec[b'THNG'], THING)
        peak = np.zeros(2, dtype=np.int64)
        for i in range(len(self.pitches)):
            trade = PLAN[i%len(PLAN)]
            side = placed[(placed['flags'] == WHEN) & (placed['seed'] == PITCH+i) & (placed['far'] > 0)]
            add = self.mesh[side['mesh']]['count'][:, :2].astype(np.int64).sum(0)//3
            board = np.max([triangles(self.mesh, 'market_'+trade+s)
                            for s in ('', '_late', '_winter', '_winter_late')
                            if 'market_'+trade+s in self.prop], 0)
            cost = rebuilt+board+add
            peak = np.maximum(peak, cost)
            if trade == 'fish' or cost[0] > 11900 or cost[1] >= 900:
                print('pitch', i, trade, cost, Counter(self.names[m] for m in side['mesh']))
        print('maximum with loose and side stock', peak, flush=True)
        assert peak[0] <= 12000 and peak[1] < 900, peak
        for winter in (False, True):
            def total(mesh, common):
                return sum(common+triangles(mesh, 'market_'+n+('_winter' if winter and n in ('fruit','flowers') else ''))
                           for n in (PLAN[i%len(PLAN)] for i in range(len(self.pitches))))
            before, after = total(self.old, base), total(self.mesh, rebuilt)
            print('all pitches', len(self.pitches), 'winter', winter, before, '->', after)
            assert np.all(after <= before*1.15)
        for sec, table in ((self.old, self.original), (self.mesh, np.frombuffer(self.sec[b'THNG'], THING))):
            area = (table['far'] > 0) & (abs(table['p'][:, 0]/1024-199) < 13) & (abs(table['p'][:, 2]/1024-296) < 11)
            total = sec[table['mesh'][area]]['count'][:, :2].sum(0)//3
            moving = sum(triangles(sec, 'stall_top')+triangles(sec, 'market_'+PLAN[i%len(PLAN)]) for i in range(len(self.pitches)))
            print('square including all standing props and side stock', int(area.sum()), total+moving)
            if sec is self.old:
                prior = total+moving
            else:
                assert np.all(total+moving <= 1.15*prior)


def fit(old, new):
    old, new = Path(old).resolve(), Path(new).resolve()
    assert new != old
    new.mkdir(parents=True, exist_ok=True)
    head, order, sec = addcar.load(old/'city.trc')
    atlas(old/'city.tex', new/'city.tex', sec)
    mats = sec[b'MATS'].decode().split('\0')[:-1]
    MAT.update({key: i for i, key in enumerate(mats)})
    paint.set_extra_mats(MAT)
    g = Goods(head, order, sec)
    g.original = g.th.copy()
    g.models()
    g.stalls()
    g.pavement()
    g.save_rows()
    g.report()
    addcar.save(str(new/'city.trc'), head, order, sec)


if __name__ == '__main__':
    fit(*sys.argv[1:])

