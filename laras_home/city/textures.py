"""city.tex: the pictures of materials.PICTURES, the shop signs and the posters.

    python -B -I run.py textures RAW_FOLDER TEXCONV OUT.tex
    python -B -I run.py textures RAW_FOLDER TEXCONV OUT.tex OLD.tex leaves ...      only these anew, the rest as it is there

RAW_FOLDER/<name>/ holds Color, NormalGL, Roughness, AmbientOcclusion and Displacement as jpg: photographed materials
from ambientCG.com, released under CC0 (SOURCES below). Leaves, hedges, flowers, awnings, signs and posters are drawn
here. Two pictures per material: colour with the share of it that takes paint (or the cut-out) in alpha; and normal,
roughness, occlusion.
"""
import math
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from random import Random

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

import market_paint
import trees
import yard
from materials import PICTURES

N = 1024
SOURCES = dict(brick_red='Bricks101', brick_dark='Bricks074', brick_stock='Bricks105', brick_blue='Bricks059', limestone='Tiles139', rustic='Bricks113A',
               sandstone='Tiles143', stucco='Plaster001', concrete='Concrete044A', panel='Concrete008', granite='Granite005A', faience='Tiles107',
               corrugated='CorrugatedSteel005', rust='Rust009', planks='Planks023B', beam='Planks023A', slate='RoofingTiles003', tiles='RoofingTiles011B',
               felt='Road012C', copper='Metal058C', asphalt='Road012A', asphalt_old='Road015C', paving='PavingStones109', yorkstone='PavingStones126A',
               setts='PavingStones070', cobbles='PavingStones142', grass='Grass004', gravel='Gravel041', bark='Bark014', soil='Ground103', metro='Tiles133A',
               metal='PaintedMetal012', leafset='LeafSet024', leafset2='LeafSet017')
# How a photograph is brought to the light of this town: brightness, saturation.
GRADE = {'stucco': (1.12, .3), 'brick_dark': (.72, .8), 'brick_blue': (.5, .25), 'grass': (.8, .9), 'asphalt': (.85, .6), 'paving': (1.12, .5), 'setts': (.85, .5),
         'faience': (1., .6), 'metal': (1.1, .2), 'corrugated': (1.25, .1), 'felt': (.8, .4), 'copper': (.95, .8), 'concrete': (1.1, .6), 'panel': (.92, .3),
         'slate': (.9, .5), 'cobbles': (.8, .7), 'gravel': (.95, .7), 'tiles': (.9, .9), 'brick_red': (.88, .92)}


def photo(folder, name):
    def get(kind, mode, other):
        p = folder/name/(kind+'.jpg')
        return np.asarray(Image.open(p).convert(mode).resize((N, N), 3), np.float32)/255 if p.exists() else np.full((N, N)+((3,) if mode == 'RGB' else ()), other, np.float32)
    c, n = get('Color', 'RGB', .5), get('NormalGL', 'RGB', .5)
    rough, ao, high = get('Roughness', 'L', .8), get('AmbientOcclusion', 'L', 1.), get('Displacement', 'L', .5)
    gain, sat = GRADE.get(name, (1., 1.))
    grey = c.mean(-1, keepdims=True)
    c = np.clip((grey+(c-grey)*sat)*gain, 0, 1)
    paint = np.ones((N, N), np.float32)
    if name == 'metal':                                         # chips in the paint keep their own colour
        paint = np.clip((grey[..., 0]*gain-.42)*4, 0, 1)
        c = np.where(paint[..., None] > .5, .72+.28*c, c*.55)
    ao = np.clip(ao*(.72+.28*np.clip((high-high.min())/max(np.ptp(high), 1e-3)*1.6, 0, 1)), 0, 1)
    return np.dstack([c, paint]), np.dstack([n[..., 0], 1-n[..., 1], rough, ao])


def leaves(folder, name, cols, rows):
    """Single leaves cut out of a sheet."""
    c = Image.open(folder/name/'Color.jpg').convert('RGB')
    a = Image.open(folder/name/'Opacity.jpg').convert('L')
    out = []
    w, h = c.width//cols, c.height//rows
    for i in range(cols):
        for j in range(rows):
            b = (i*w, j*h, i*w+w, j*h+h)
            m = a.crop(b)
            f = m.point(lambda v: 255 if v > 100 else 0).getbbox()
            if f and (f[2]-f[0]) > w*.25:
                q = c.crop(b).crop(f).convert('RGBA')
                q.putalpha(m.crop(f))
                out.append(q)
    return out


def spray(single, r, count, size, shade, cover=None, round_=True):
    """Leaves heaped up from the back to the front."""
    im = Image.new('RGBA', (N, N), (0, 0, 0, 0))
    depth = np.zeros((N, N), np.float32)
    for k in range(count):
        t = k/count
        if round_:
            a, d = r.random()*math.tau, math.sqrt(r.random())*N*.44
            x, y = N/2+d*math.cos(a), N/2+d*math.sin(a)
        else:
            x, y = r.random()*N, r.random()*N
        q = r.choice(single)
        s = size*r.uniform(.7, 1.25)/max(q.size)
        q = q.resize((max(2, int(q.width*s)), max(2, int(q.height*s))), 1).rotate(r.random()*360, 3, expand=True)
        dark = shade+(1-shade)*t**.8
        g = np.asarray(q, np.float32).copy()
        g[..., 0] *= dark*r.uniform(.8, 1.12)
        g[..., 1] *= dark*r.uniform(.88, 1.08)
        g[..., 2] *= dark*r.uniform(.7, 1.1)
        q = Image.fromarray(np.clip(g, 0, 255).astype(np.uint8))
        for ox in ((0, -N, N) if not round_ else (0,)):
            for oy in ((0, -N, N) if not round_ else (0,)):
                px, py = int(x-q.width/2+ox), int(y-q.height/2+oy)
                if -q.width < px < N and -q.height < py < N:
                    im.alpha_composite(q, (max(px, 0), max(py, 0)), (max(-px, 0), max(-py, 0)))
        del depth
        depth = None
    return im


def hedge(folder, r):
    one = leaves(folder, 'leafset', 3, 3)+leaves(folder, 'leafset2', 2, 3)
    im = Image.new('RGBA', (N, N), (14, 24, 9, 255))
    im.alpha_composite(spray(one, r, 900, 92, .25, round_=False))
    a = np.asarray(im, np.float32)/255
    rgb = a[..., :3]*np.array([.52, .66, .42])
    high = np.asarray(Image.fromarray((np.clip(rgb.mean(-1)*2.5, 0, 1)*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(3)), np.float32)/255
    return np.dstack([rgb, np.ones((N, N))]), bumps(high, 5., .7)


def bumps(high, strength, rough, ao=None):
    dx = (np.roll(high, -1, 1)-np.roll(high, 1, 1))*strength
    dy = (np.roll(high, -1, 0)-np.roll(high, 1, 0))*strength
    l = np.sqrt(dx*dx+dy*dy+1)
    return np.dstack([.5-dx/l*.5, .5-dy/l*.5, np.full(high.shape, rough), np.clip(.45+.75*high, 0, 1) if ao is None else ao]).astype(np.float32)


def flowers(folder, r):
    one = leaves(folder, 'leafset', 3, 3)
    im = Image.new('RGBA', (N, N), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for k in range(26):
        x = N*(.12+.76*r.random())
        d.line([(N/2+(x-N/2)*.35, N), (x, N*r.uniform(.15, .5))], fill=(46, 74, 26, 255), width=7)
    low = spray(one, r, 80, 170, .4)
    low = ImageChops.offset(low.resize((N, int(N*.62))).crop((0, 0, N, N)), 0, int(N*.38))
    im.alpha_composite(low)
    d = ImageDraw.Draw(im)
    for k in range(70):
        x, y = N*(.08+.84*r.random()), N*(.06+.62*r.random())
        c = r.choice(((208, 44, 52), (232, 190, 60), (226, 226, 214), (150, 72, 170), (226, 116, 146), (220, 96, 40)))
        q = r.uniform(26, 48)
        turn = r.random()*6
        n = r.choice((5, 6, 8))
        for i in range(n):
            a = turn+math.tau*i/n
            px, py = x+q*.62*math.cos(a), y+q*.62*math.sin(a)*.8
            shade = r.uniform(.8, 1.05)
            d.ellipse([px-q*.46, py-q*.42, px+q*.46, py+q*.42], fill=tuple(min(255, int(v*shade)) for v in c)+(255,))
        d.ellipse([x-q*.26, y-q*.22, x+q*.26, y+q*.22], fill=(236, 200, 70, 255))
    a = np.asarray(im, np.float32)/255
    rgb = np.where(a[..., 3:] > .02, a[..., :3], [.25, .34, .16])
    return np.dstack([rgb*.85, a[..., 3]]), np.dstack([np.full((N, N), .5), np.full((N, N), .5), np.full((N, N), .7), np.ones((N, N))]).astype(np.float32)


def fabric(r):
    x = np.arange(N)
    stripe = (np.floor(x/N*4) % 2).astype(np.float32)           # painted, bare
    weave = .92+.05*np.sin(x*math.pi/2)[None]*np.sin(np.arange(N)*math.pi/2)[:, None]
    grain = Image.fromarray((np.random.default_rng(3).random((N//8, N//8))*255).astype(np.uint8)).resize((N, N), 3)
    c = weave*(.86+.14*np.asarray(grain, np.float32)/255)
    return np.dstack([c, c*.985, c*.95, np.tile(stripe, (N, 1))]).astype(np.float32), bumps(c.astype(np.float32), 1.2, .9, np.ones((N, N)))


SIGNS = """Harcourt & Sons|The Copper Kettle|Pennington Bakers|A. Whitlock Butcher|Mere Records|Kingsmere Savings Bank|Star of Bengal|Fairweather Travel
The Three Herons|Mariners' Arms|Trimble & Co. Tailors|Marlowe Books|Lantern Chinese Kitchen|Saddler's Yard|Quayside Chandlery|Nell's Cafe
Bright's Pharmacy|Dunmore Jewellers|The Crossed Keys|Hobb's Hardware|Regal Shoes|Amber Dry Cleaners|Fenwicke's|The Anchor
Papworth Pianos|Corner Greengrocer|Golden Fry|Swift Repairs|Bellamy Antiques|Wren Florist|Tolliver's Toys|Minster Tea Rooms
Kowalski & Daughter|Le Petit Four|Haddon Opticians|The Mitre|Victory Video|Bakhshi Textiles|Rosetti Ices|Mapstone Maps
The Old Dock|Fernley Dairy|Cutler & Webb|Moon & Sixpence|Portside Radio|Seven Stars|Linden Studio|Gallery on the Walls
Hartwell Insurance|Kemp Estate Agents|The Weaver|Nightingale Knits|Tandem Cycles|Oxley Tobacconist|Blue Door Bistro|Northfield Stores
Sovereign Cinema|Aldhelm Press|Pike & Perch|Cobbler's Last|Tide Tables|The Ferryman|Ballantyne|Lost Property"""


def fonts():
    base = Path('C:/Windows/Fonts')
    names = ['georgiab.ttf', 'timesbd.ttf', 'palab.ttf', 'GILB____.TTF', 'BOD_B.TTF', 'ROCKB.TTF', 'COOPBL.TTF', 'BASKVILL.TTF', 'impact.ttf', 'arialbd.ttf', 'BRUSHSCI.TTF',
             'GARABD.TTF', 'COPRGTB.TTF', 'cambriab.ttf', 'trebucbd.ttf']
    return [str(base/n) for n in names if (base/n).exists()]


def signs(r):
    w, h = 512, 128
    im = Image.new('RGBA', (4*w, 16*h), (0, 0, 0, 0))
    faces = fonts()
    text = [t for line in SIGNS.split('\n') for t in line.split('|')]
    inks = [(238, 206, 120), (246, 238, 214), (250, 250, 244), (240, 180, 70), (228, 232, 236)]
    for i, t in enumerate(text[:64]):
        cell = Image.new('RGBA', (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(cell)
        face, ink = r.choice(faces), r.choice(inks)
        up = r.random() < .55
        t = t.upper() if up else t
        size = 92
        while True:
            f = ImageFont.truetype(face, size)
            b = d.textbbox((0, 0), t, font=f)
            if (b[2]-b[0] < w-44 and b[3]-b[1] < h-30) or size < 14:
                break
            size -= 2
        x, y = (w-(b[2]-b[0]))/2-b[0], (h-(b[3]-b[1]))/2-b[1]
        d.text((x+3, y+4), t, font=f, fill=(12, 10, 8, 255))
        d.text((x, y), t, font=f, fill=ink+(255,))
        if r.random() < .3:
            d.rectangle([8, 8, w-9, h-9], outline=ink+(255,), width=3)
        elif r.random() < .3 and b[2]-b[0] < w-150:
            for s in (-1, 1):
                cx = w/2+s*((b[2]-b[0])/2+34)
                d.polygon([(cx-14, h/2), (cx, h/2-14), (cx+14, h/2), (cx, h/2+14)], fill=ink+(255,))
        im.paste(cell, (i % 4*w, i//4*h))
    a = np.asarray(im, np.float32).copy()
    empty = a[..., 3] < 2
    a[empty, :3] = (190, 170, 120)
    return Image.fromarray(a.astype(np.uint8))


POSTERS = [('KINGSMERE\nJAZZ', 'Assembly Rooms  Fridays'), ('SAIL\nTONIGHT', 'Night Star Ferries from the Docks'), ('CIRCUS\nZARELLI', "Queen's Park"), ('ORBIT', 'the cola with a pull'),
           ('MERE\nMARATHON', 'Sunday 8 am'), ('MINSTER\nORGAN', 'Recitals at one'), ('LAST TRAM\nTO MARSH END', 'A film by I. Vance'), ('HALCYON', 'holidays by rail'),
           ('CITY\nROVERS', 'v Port Athletic'), ('DINE\nOUT', 'Blue Door Bistro'), ('LOST:\nONE CAT', 'answers to Admiral'), ('BRIGHTER\nHOMES', 'Fenwicke\'s summer sale'),
           ('TIDE\nWARNING', 'Mind the quay'), ('GIANTS OF\nTHE DEEP', 'Toll House Museum'), ('ELECTRO\nNITE', 'Warehouse 9'), ('PEDAL', 'Tandem Cycles')]


def posters(r, folder=None):
    w, h = 256, 384
    im = Image.new('RGB', (8*w, 4*h), (60, 50, 40))
    faces = fonts()
    pal = [((22, 34, 66), (236, 176, 64), (232, 226, 206)), ((150, 38, 34), (240, 214, 150), (250, 244, 230)), ((28, 86, 82), (240, 140, 80), (240, 236, 220)),
           ((236, 190, 70), (30, 30, 34), (170, 40, 30)), ((238, 230, 210), (32, 60, 110), (200, 60, 40)), ((60, 30, 70), (240, 120, 150), (250, 230, 200))]
    for i in range(32):
        big, small = POSTERS[i % len(POSTERS)]
        a, b, c = r.choice(pal)
        q = Image.new('RGB', (w, h), a)
        d = ImageDraw.Draw(q)
        kind = r.randrange(5)
        if kind == 0:
            for k in range(14):
                t = math.tau*k/14+.1
                d.polygon([(w/2, h*.6), (w/2+400*math.cos(t), h*.6+400*math.sin(t)), (w/2+400*math.cos(t+.22), h*.6+400*math.sin(t+.22))], fill=tuple((x+y)//2 for x, y in zip(a, b)))
            d.ellipse([w*.2, h*.6-w*.3, w*.8, h*.6+w*.3], fill=b)
        elif kind == 1:
            for k in range(6):
                y = h*(.42+.07*k)
                d.polygon([(0, y), *[(x, y+16*math.sin(x*.05+k)) for x in range(0, w+9, 8)], (w, h), (0, h)], fill=tuple(int(x+(y2-x)*k/6) for x, y2 in zip(a, b)))
        elif kind == 2:
            for k in range(9):
                x, y, s = r.uniform(0, w), r.uniform(h*.35, h*.9), r.uniform(20, 80)
                d.ellipse([x-s, y-s, x+s, y+s], fill=r.choice((b, c, tuple(v//2 for v in b))))
        elif kind == 3:
            d.polygon([(w*.1, h*.88), (w*.5, h*.36), (w*.9, h*.88)], fill=b)
            d.polygon([(w*.5, h*.36), (w*.9, h*.88), (w*.62, h*.88)], fill=c)
        else:
            for k in range(8):
                x = w*(.08+.11*k)
                d.rectangle([x, h*r.uniform(.4, .7), x+w*.08, h*.9], fill=r.choice((b, c)))
        f1 = r.choice(faces)
        size = 74
        while size > 16:
            f = ImageFont.truetype(f1, size)
            bb = d.multiline_textbbox((0, 0), big, font=f, align='center', spacing=2)
            if bb[2]-bb[0] < w-28 and bb[3]-bb[1] < h*.36:
                break
            size -= 2
        d.multiline_text(((w-(bb[2]-bb[0]))/2-bb[0], 18-bb[1]), big, font=f, fill=c, align='center', spacing=2)
        size = 22
        while size > 9:
            f = ImageFont.truetype(faces[-1], size)
            bb = d.textbbox((0, 0), small, font=f)
            if bb[2]-bb[0] < w-24:
                break
            size -= 1
        d.rectangle([0, h-44, w, h], fill=tuple(v//3 for v in a))
        d.text(((w-(bb[2]-bb[0]))/2-bb[0], h-32), small, font=f, fill=(244, 240, 226))
        # Weather gets at paper.
        g = np.asarray(q, np.float32)
        n = np.asarray(Image.fromarray((np.random.default_rng(i).random((h//16, w//16))*255).astype(np.uint8)).resize((w, h), 3), np.float32)/255
        g = g*(.8+.25*n[..., None])+8
        im.paste(Image.fromarray(np.clip(g, 0, 255).astype(np.uint8)), (i % 8*w, i//8*h))
    if folder:
        # Use the second edition of the bills. Leave one museum listing.
        order = [29, 18, 16, 17, 19, 20, 21, 22, 23]
        for i, p in zip(order, sorted((Path(folder)/'job_s_pic_print/art').glob('poster_*.png'))):
            with Image.open(p) as src:
                im.paste(src.convert('RGB').resize((w, h), Image.LANCZOS), (i % 8*w, i//8*h))
    return im


def encode(images, texconv, srgb, form='BC7', size=16):
    """BC7 blocks of every mip: [mip][picture] bytes. form, size: another code, and how many bytes a block of it has."""
    out = []
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        for i, im in enumerate(images):
            im.save(tmp/f'{i}.png')
        cmd = [str(texconv), '-nologo', '-y', '-f', form+('_UNORM_SRGB' if srgb else '_UNORM'), '-m', '0', '-dx10', '-o', str(tmp), '-sepalpha']
        cmd += ['-srgb'] if srgb else []
        subprocess.run(cmd+[str(tmp/f'{i}.png') for i in range(len(images))], check=True, capture_output=True)
        for i, im in enumerate(images):
            raw = (tmp/f'{i}.dds').read_bytes()
            if raw[84:88] != b'DX10':
                raise ValueError('unexpected DDS')
            at, w, h, mips = 148, im.width, im.height, []
            while True:
                n = max(1, (w+3)//4)*max(1, (h+3)//4)*size
                mips.append(raw[at:at+n])
                at += n
                if w == 1 and h == 1:
                    break
                w, h = max(1, w//2), max(1, h//2)
            out.append(mips)
    return out


def image(a):
    return Image.fromarray((np.clip(a, 0, 1)*255+.5).astype(np.uint8), 'RGBA')


def small(name, c, s):
    """Their own smaller copies, where the usual ones will not do."""
    return trees.levels(c, s) if name == 'leaves' else None


def refit(folder, texconv, path, old, names):
    """An existing file with some pictures drawn anew, and new ones behind them."""
    raw = Path(old).read_bytes()
    head = list(struct.unpack_from('<8I', raw))
    n, mips = head[2], head[3]
    if n > len(PICTURES) or set(PICTURES[n:]) - set(names):
        raise ValueError(f'{old} has {n} pictures, there are {len(PICTURES)}')
    anew = {k: draw(Path(folder), k) for k in names}
    sets = []
    for i in range(2):
        q = encode([image(anew[k][i]) for k in names], texconv, not i)
        for k, name in enumerate(names):
            own = small(name, *anew[name])
            if own:
                q[k] = [e[0] for e in encode([image(c[i]) for c in own], texconv, not i)]
        sets.append(dict(zip(names, q)))
    out, at = [], 32
    for new in sets:
        for m in range(mips):
            size = max(1, (head[1] >> m)+3 >> 2)**2*16
            for k, name in enumerate(PICTURES):
                out.append(new[name][m] if name in new else raw[at+k*size:at+(k+1)*size])
            at += n*size
    head[2] = len(PICTURES)
    Path(path).write_bytes(struct.pack('<8I', *head)+b''.join(out)+raw[at:])
    print(names, Path(path).stat().st_size//1000000, 'MB')


def draw(folder, name):
    """-> colour, shape"""
    r = Random(name)
    if name == 'leaves':
        return trees.picture(leaves(folder, 'leafset', 3, 3), leaves(folder, 'leafset2', 2, 3), r)
    if name == 'hedge':
        return hedge(folder, r)
    if name == 'flowers':
        return flowers(folder, r)
    if name == 'fabric':
        return fabric(r)
    if name in ('goods', 'wares'):
        return market_paint.pictures()[name]
    if name in yard.DRAWN:
        return yard.DRAWN[name]()
    if name == 'alu':
        g = np.asarray(Image.fromarray((np.random.default_rng(5).random((N, 4))*255).astype(np.uint8)).resize((N, N), 3), np.float32)/255
        return np.dstack([.70+.06*g]*3+[np.ones((N, N))]), np.dstack([np.full((N, N), .5), np.full((N, N), .5), .34+.14*g, np.ones((N, N))])
    return photo(folder, name)


def main(folder, texconv, path):
    folder = Path(folder)
    colour, shape, own = [], [], {}
    for i, name in enumerate(PICTURES):
        c, s = draw(folder, name)
        if small(name, c, s):
            own[i] = small(name, c, s)
        colour.append(image(c))
        shape.append(image(s))
        print(name, np.asarray(colour[-1])[..., :3].reshape(-1, 3).mean(0).round(), flush=True)
    mips = 11
    a, b = encode(colour, texconv, True), encode(shape, texconv, False)
    for i, q in enumerate((a, b)):
        for k, levels in own.items():
            q[k] = [e[0] for e in encode([image(c[i]) for c in levels], texconv, not i)]
    sign, post = signs(Random(6)), posters(Random(8))
    extra = [encode([sign], texconv, True)[0], encode([post.convert('RGBA')], texconv, True)[0]]
    with open(path, 'wb') as f:
        f.write(struct.pack('<8I', 0x58455454, N, len(colour), mips, sign.width, sign.height, post.width, post.height))
        for arr in (a, b):
            for m in range(mips):
                for q in arr:
                    f.write(q[m])
        for q, im in zip(extra, (sign, post)):
            m = 1
            while (im.width >> m) >= 4 and (im.height >> m) >= 4:
                m += 1
            for k in range(m):
                f.write(q[k])
    print(Path(path).stat().st_size//1000000, 'MB')
    prev = Path(path).with_suffix('.preview.jpg')
    k = 160
    W = Image.new('RGB', (10*k, ((len(colour)+9)//10)*k), (90, 60, 90))
    for i, im in enumerate(colour):
        W.paste(im.resize((k, k), 1).convert('RGB'), (i % 10*k, i//10*k), im.resize((k, k), 1).getchannel('A') if PICTURES[i] in ('leaves', 'flowers') else None)
    W.save(prev)
    sign.convert('RGB').save(Path(path).with_suffix('.signs.jpg'))
    post.save(Path(path).with_suffix('.posters.jpg'))


if __name__ == '__main__':
    if len(sys.argv) > 4:
        refit(*sys.argv[1:5], sys.argv[5:])
    else:
        main(*sys.argv[1:4])
