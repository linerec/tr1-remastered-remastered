"""run.py fit_s_art OLD_FOLDER NEW_FOLDER PICTURES : the photographs of art.json into city.tex, their materials into city.trc (MTAB, MATS).
Old pictures stay where they are: other files name them by number."""
import os
import struct
import sys
from pathlib import Path
from random import Random

import numpy as np

import addcar
import art
import streetart
import textures
from textures import N, encode, image

TEXCONV = os.environ.get('TEXCONV') or os.path.expanduser(r'~\tools\texconv\texconv.exe')


def main(old, new, pictures, marks=False):
    old, new = Path(old), Path(new)
    head, order, sec = addcar.load(str(old/'city.trc'))
    mt = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8).copy()
    names = sec[b'MATS'].decode().split('\0')
    tail = names[len(mt):]                                 # the zero at the end
    names = names[:len(mt)]
    raw = (old/'city.tex').read_bytes()
    h = list(struct.unpack_from('<8I', raw))
    if h[1] != N or h[0] != 0x58455454:
        raise SystemExit('not this kind of city.tex')
    colour, shape, rows, said = [], [], list(mt), []
    if marks and 'street_marks_0' in names:
        raise ValueError('paint is already fitted')
    for r in art.there(pictures):
        if r.get('objects') and not os.getenv('PAINT_OBJECTS'):
            continue
        if r['name'] in names and (r.get('objects') or int(rows[names.index(r['name'])][7]) & (art.TWO | art.DEEP | art.BEDS)):
            continue
        first = h[2]+len(colour)
        two = r.get('b') and not r.get('beds') and (Path(pictures)/r['b']).exists()
        for which in ('a', 'b') if two else ('a',):
            c, s = art.draw(pictures, r, which)
            colour.append(image(c))
            shape.append(image(s))
        if r['name'] in names:
            row = rows[names.index(r['name'])]
        else:
            names.append(r['name'])
            row = np.array([0, 0, 1, 0, 1, 1, 1, 0], '<f4')
            rows.append(row)
        flags = int(row[7]) & (art.CUTOUT | art.TINTED)
        if 'albedo' in r and not two:
            flags |= art.BEDS
        flags |= (art.TWO if two else 0) | (art.BEDS if r.get('beds') else 0) | (art.CUTOUT if r.get('key') else 0)
        row[0], row[1], row[2], row[3] = first, 1/(r['size']*art.M), 1, 0
        if r.get('uv'):
            flags |= 32769
        if 'height' in r and 'albedo' in r:
            row[2] = -r['size']/r['height']            # negative roughness scale carries the V/U ratio
        if two:
            row[3] = -r['size']/r.get('second', r['size'])
        if r.get('deep'):
            flags |= art.DEEP
            row[3] = r['deep']/100*art.M                   # centimetres
        row[4:7] = r.get('tone', (1, 1, 1))
        row[7] = flags
        said.append(r['name']+('+' if two else ''))
    if os.getenv('PAINT_OBJECTS') and 'hedge' in names and int(rows[names.index('hedge')][7]) & art.TWO:
        # Object models select one species. Both layers are already in the street pair.
        for k, name in enumerate(('hedge_privet', 'hedge_conifer')):
            if name not in names:
                row = rows[names.index('hedge')].copy()
                row[0] += k
                row[3], row[7] = 0., 0.
                rows.append(row)
                names.append(name)
    if marks:
        for name, (c, s) in art.sheets(pictures).items():
            names.append(name)
            rows.append(np.array([h[2]+len(colour), 1., 1., 0., 1., 1., 1., 32769], '<f4'))
            colour.append(c)
            shape.append(s)
    if not colour:
        raise SystemExit('no pictures there')
    if len(rows) > 255 or h[2]+len(colour) > 512:
        raise SystemExit('the tables are full')
    n, mips = h[2], h[3]
    sets, out, at = [encode(colour, TEXCONV, True), encode(shape, TEXCONV, False)], [], 32
    for q in sets:
        for m in range(mips):
            size = max(1, (h[1] >> m)+3 >> 2)**2*16
            out.append(raw[at:at+n*size])
            out += [p[m] for p in q]
            at += n*size
    h[2] = n+len(colour)
    new.mkdir(parents=True, exist_ok=True)
    tail_tex = raw[at:]
    if marks:
        poster = textures.posters(Random(8), pictures).convert('RGBA')
        if poster.size != tuple(h[6:8]):
            raise ValueError('unexpected poster sheet')
        pages = encode([poster], TEXCONV, True)[0]
        page = b''.join(q for m, q in enumerate(pages) if min(poster.size) >> m >= 4)
        # Keep the signs and any trailing bytes intact.
        nsign = sum((max(1, ((h[4] >> m)+3)//4)*max(1, ((h[5] >> m)+3)//4))*16
                    for m in range(16) if min(h[4:6]) >> m >= 4)
        assert nsign+len(page) <= len(tail_tex)
        tail_tex = tail_tex[:nsign]+page+tail_tex[nsign+len(page):]
        if (old/'street.tex').exists():
            streetart.refit(old/'street.tex', new/'street.tex', pictures, TEXCONV)
    payload = struct.pack('<8I', *h)+b''.join(out)+tail_tex
    if len(payload) > 330000000:
        raise ValueError('city.tex exceeds 330 MB')
    (new/'city.tex').write_bytes(payload)
    sec[b'MTAB'] = np.array(rows, '<f4').tobytes()
    sec[b'MATS'] = '\0'.join(names+tail).encode()
    addcar.save(str(new/'city.trc'), head, order, sec)
    print(len(said), 'materials,', len(colour), 'pictures,', (new/'city.tex').stat().st_size >> 20, 'MB:', ' '.join(said))


if __name__ == '__main__':
    main(*sys.argv[1:3], *(sys.argv[3:4] or ['build/street']))
