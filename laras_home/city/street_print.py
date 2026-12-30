"""Print shop. python -B -I run.py street_print words.json texconv.exe OLD.tex NEW.tex print_plan.json"""
import json
import os
import struct
import sys
from pathlib import Path
from random import Random

# Entries keep their places when the words or the artwork change. Half-open pixel boxes.
SHEETS = [('chalk', 24, 2, 2), ('poster', 24, 2, 2), ('headline', 24, 2, 2),
          ('card', 50, 3, 4), ('plate', 20, 3, 4), ('label', 40, 3, 5), ('price', 60, 4, 5), ('left', 20, 3, 4)]


def layout():
    page = 60
    for name, count, n, m in SHEETS:
        for i in range(count):
            col, row = i%n, i//n%m
            yield f'{name}_{i+1:02}', page+i//(n*m), (1024*col//n+6, 1024*row//m+6, 1024*(col+1)//n-6, 1024*(row+1)//m-6)
        page += (count+n*m-1)//(n*m)


PIECES = {key:(page-60, b) for key, page, b in layout()}


def uv(key):
    i, (x, y, u, v) = PIECES[key]
    return [(i%14-7+a/1024, -(i//14+b/1024)) for a, b in ((x, v), (u, v), (u, y), (x, y))]


def paint(key, item, w, h):
    from PIL import Image, ImageDraw, ImageFont
    import numpy as np
    import textwrap
    kind, num = key.split('_')
    num = int(num)
    rng = Random(key)
    paper = rng.choice(['#f5eaca', '#eee5ce', '#f4edd9', '#e5ddc7'])
    ink, spot = '#1c2a39', '#b43526'
    bold, face = 'ARIALNB', 'georgia'
    lines = item['lines']
    weights = [1.3]+[1.]*(len(lines)-1)
    if kind == 'chalk':
        paper, ink, spot = '#192e2e', '#f7f0d5', rng.choice(['#ffc46c', '#a3e5ce', '#f29587'])
        bold, face = 'comicbd', 'segoeprb'
        lines = textwrap.wrap(lines[0], 18)+lines[1:]
        weights = [1.45 if t.isupper() else 1 for t in lines]
    elif kind == 'headline':
        paper, ink, spot = '#f5efdd', '#141921', '#a12d1e'
        bold, face = 'georgiab', 'impact'
        lines = lines[:1]+textwrap.wrap(' '.join(lines[1:]), 16)
        weights = [.56]+[1.25]*(len(lines)-1)
    elif kind == 'price':
        paper = rng.choice(['#fff1b4', '#f6efde', '#ffd876'])
        weights[1] = 1.75
        face = 'comicbd'
    elif kind == 'poster':
        paper, ink, spot = rng.choice([('#213952', '#f2e6bb', '#fcc446'), ('#f5bc55', '#18283b', '#9a282b'),
                                     ('#f1e9c9', '#235c52', '#a13122'), ('#782839', '#f1dcad', '#f9a06b')])
        bold, face = 'georgiab', 'arialbd'
    elif kind == 'card':
        paper = rng.choice([paper, '#d4e4e7', '#f6d0a8', '#d7dfb7'])
        face = rng.choice(['segoeprb', 'consola', 'arial'])
    elif kind == 'plate':
        paper, ink, spot = rng.choice([('#c59b54', '#261c16', '#482616'), ('#163858', '#f8edcf', '#efe8d4')])
        face = 'ARIALNB'
    elif kind == 'left':
        face = bold = 'segoeprb'
    else:
        face = 'consolab'
    im = Image.new('RGB', (w, h), paper)
    d = ImageDraw.Draw(im)
    d.rectangle((5, 5, w-6, h-6), outline=ink, width=3 if w > 400 else 2)
    if kind in ('plate', 'poster', 'chalk'):
        d.rectangle((11, 11, w-12, h-12), outline=spot, width=1)
        for x in (19, w-20):
            for y in (19, h-20):
                d.ellipse((x-3, y-3, x+3, y+3), fill=ink)
    top = h*.07
    if kind == 'poster':
        # A two-ink woodcut of the port. House fronts cut out of the hill.
        y = int(h*.29)
        d.ellipse((175, 18, 306, 146), fill=spot)
        d.rectangle((14, y-8, w-15, y+6), fill=paper)
        for i in range(17):
            x = 23+i*27
            t = y-rng.randrange(22, 58)
            d.polygon([(x, y), (x, t), (x+12, t-13), (x+26, t), (x+26, y)], ink)
            for j in (5, 16):
                d.rectangle((x+j, t+6, x+j+4, t+13), fill=paper)
        d.polygon([(343, y), (348, 55), (367, 55), (372, y)], ink)
        d.polygon([(341, 52), (358, 36), (375, 52)], ink)
        d.rectangle((352, 59, 364, 67), fill=paper)
        for i in range(4):
            for x in range(19+i%2*11, w-32, 22):
                d.arc((x, y-5+i*6, x+22, y+6+i*6), 0, 180, ink, 2)
        top = h*.36
    step = (h*.94-top)/sum(weights)
    for i, (line, weight) in enumerate(zip(lines, weights)):
        if not line.strip():
            continue
        font = ImageFont.truetype(str(Path(os.environ['WINDIR'])/'Fonts'/((bold if i == 0 else face)+'.ttf')), 96)
        a, b, c, e = font.getbbox(line)
        mask = Image.new('L', (c-a+6, e-b+6))
        ImageDraw.Draw(mask).text((3-a, 3-b), line, font=font, fill=255)
        tall = step*weight
        scale = min(w*.86/mask.width, tall*.79/mask.height)
        width = int(min(w*.86, mask.width*scale*1.16))
        height = int(min(tall*.8, mask.height*scale*(1.6 if kind in ('chalk', 'headline') else 1.15)))
        mask = mask.resize((max(width, 1), max(height, 1)), Image.Resampling.LANCZOS)
        colour = spot if i == (1 if kind == 'price' else 0) or kind == 'chalk' and i == len(lines)-1 else ink
        im.paste(colour, ((w-width)//2, int(top+(tall-height)/2), (w-width)//2+mask.width, int(top+(tall-height)/2)+mask.height), mask)
        top += tall
        if i == 0 and kind in ('headline', 'chalk', 'label', 'plate'):
            d.line((w*.1, top, w*.9, top), spot, 3 if w > 400 else 1)
    noise = np.random.default_rng(rng.randrange(1000000))
    a = np.asarray(im, dtype=float)
    a += noise.normal(0, 7 if kind == 'chalk' else 4, (h, w, 1))
    a *= np.linspace(1.03, .92, h)[:, None, None]
    return Image.fromarray(np.uint8(np.clip(a, 0, 255)))


def main(words, texconv, src, dst, plan):
    from PIL import Image
    from textures import encode
    copy = {q['id']:q for k, v in json.loads(Path(words).read_text(encoding='utf-8-sig')).items() if k != 'groups' for q in v}
    pages, entries = [], []
    for key, page, bounds in layout():
        if page == 60+len(pages):
            pages.append(Image.new('RGBA', (1024, 1024), '#b7a988'))
        x, y, r, b = bounds
        entry = copy[key]
        im = paint(key, entry, r-x, b-y)
        pages[page-60].paste(im, (x, y))
        entries.append(dict(name=key, layer=page, box=bounds, shows=entry['where'], lines=entry['lines'], note=entry['note']))
    Path(plan).write_text(json.dumps(entries, ensure_ascii=False, indent=2)+'\n', encoding='utf8', newline='\n')
    raw = Path(src).read_bytes()
    h = list(struct.unpack_from('<8I', raw))
    assert h[:2] == [0x54525453, 1024] and h[2] >= 60 and h[3:5] == [2, 11]
    c = encode(pages, texconv, True)
    old, at = h[2], 32
    h[2] = 60+len(c)
    with open(dst, 'wb') as f:
        f.write(struct.pack('<8I', *h))
        for level in range(11):
            size = len(c[0][level])
            f.write(raw[at:at+60*size])
            at += old*size
            for layer in c:
                f.write(layer[level])
        f.write(raw[at:])
    print(len(entries), 'prints in', len(pages), 'layers')


if __name__ == '__main__':
    main(*sys.argv[1:])
