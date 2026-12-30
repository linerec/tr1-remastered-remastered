"""run.py room_catalogue OLD NEW REPORT. Write comparable room lists, cutaways and their index."""
import csv
import hashlib
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

import deep_split
import lotsof
import room_proof
import room_sweep
import rooms
from fit_rooms import span


def read(path):
    with path.open(encoding='utf8') as f:
        return list(csv.DictReader(f))


def manifest(src, dst):
    old = lotsof.Town(src/'city.trc')
    new = lotsof.Town(dst/'city.trc')
    assert old.order == new.order
    assert all(old.sec[tag] == new.sec[tag] for tag in old.order if tag != b'PLAT')
    del old, new
    upper, a = deep_split.read(dst/'rooms.trr')
    lower, b = deep_split.read(dst/'deep.trr')
    assert a['RFIT'][1] == hashlib.sha256((dst/'deep.trr').read_bytes()).digest()
    n, nv, ni, _ = struct.unpack('<4I', a['DEEP'][1])
    assert (n, nv*24, ni*4) == (lower[3], len(b['VERT'][1]), len(b['INDX'][1]))
    draw, model, copies, plan = [np.frombuffer(a[k][1], dt) for k, dt in deep_split.TYPES.items()]
    # Drawings, model solids and clear parts each have their own base.
    for below, sec in enumerate((a, b)):
        ix = np.frombuffer(sec['INDX'][1], '<u4')
        size = len(sec['VERT'][1])//rooms.VERTEX.itemsize
        for rows, start, count, base in ((draw[draw['pad'][:, 0] == below], 'first', 'count', 'base'),
                                          (model[model['near'] >> 1 == below], 'first', 'count', 'base'),
                                          (model[model['near'] >> 1 == below], 'clear', 'nclear', 'pad')):
            for r in rows:
                if r[count]:
                    tri = ix[span(r[start], r[count])]
                    assert len(tri) == r[count] and len(tri)%3 == 0 and int(tri.max())+int(r[base]) < size
    for j, row in enumerate(plan):
        here = copies[span(*row['copies'])]
        assert len(here) == row['copies'][1] and np.all(here['room'] == j) and np.all(here['model'] < len(model))
    print('Pair matches. All geometry spans within bounds.', flush=True)


def detail(src, dst, report):
    # Examples of the two invisible changes. Match actual corners in millimetres, independent of index packing.
    data = room_proof.load(src), room_proof.load(dst)
    rows = read(report/'before'/'faces.csv')
    sheet = Image.new('RGB', (1380, 816), '#12202b')
    draw = ImageDraw.Draw(sheet)
    label = room_proof.label
    label(draw, 26, 16, 'ROOMS     /     SURFACE DIAGNOSTICS', 20, '#d8b178', True)
    for i, kind in enumerate(('back', 'black')):
        y = 68+374*i
        rows_ = [r for r in rows if r['kind'] == kind and float(r['area']) > .015]
        rows_.sort(key=lambda r: -int(r['rays']))
        for name in dict.fromkeys(r['room'] for r in rows_):
            if name in ('grand_hotel', 'sovereign'):
                continue
            j = data[0][0]['name'].tolist().index(name.encode())
            sec = data[0][4][data[0][0][j]['pad']]
            base = np.frombuffer(sec['VERT'][1], rooms.VERTEX)
            _, other = room_proof.extract(name, data[1])
            def key(a):
                return np.sort(a, axis=1).reshape(-1, 9).copy().view('V18').ravel()
            keys = key(other['p'])
            unique, ids, counts = np.unique(keys, return_index=True, return_counts=True)
            keep = counts >= 2 if i == 0 else (other['lm'][ids] == 65535).all((1, 2))
            match = set(unique[keep].view('S18').tolist())
            rr = [r for r in rows_ if r['room'] == name]
            old = base[np.array([[int(r[a]) for a in 'abc'] for r in rr])]
            got = [n for n, value in enumerate(key(old['p']).view('S18').tolist()) if value in match]
            if got:
                r = rr[got[0]]
                t = old[got[0]]['p'].astype(float)*.001
                break
        else:
            continue
        u, v = t[1:]-t[0]
        x = room_proof.unit(u if np.linalg.norm(u) >= np.linalg.norm(v) else v)
        up = room_proof.unit(np.cross(np.cross(u, v), x))
        q = (t-t[0])@np.array([x, up]).T
        q -= (q.min(0)+q.max(0))/2
        q *= min(572/np.ptp(q[:, 0]), 194/np.ptp(q[:, 1]))
        label(draw, 26, y, ('Single-sided face' if i == 0 else 'Unlit lightmap')+'     /     '+name, 22, heavy=True)
        label(draw, 703, y+2, 'Centre (%s, %s, %s) m     /     %s m²     /     %s rays' %
              (r['x'], r['y'], r['z'], r['area'], r['rays']), 17, '#b3cbd5')
        for col in range(2):
            a = col*677+26
            draw.rectangle((a, y+48, a+651, y+285), fill='#212e39')
            pts = [tuple(p) for p in q+[a+325, y+165]]
            draw.polygon(pts, fill='#488e8a' if col else '#10191e', outline='#98d3cb' if col else '#e2a677', width=3)
            text = (('Source    /    no opposing triangle', 'Refit    /    reverse face added'),
                    ('Source    /    both light passes dark at centre', 'Refit    /    room probe coordinates'))[i][col]
            label(draw, a, y+299, text, 18)
    sheet.save(report/'proof'/'diagnostics.png')



def index(out):
    before, after = [read(out/k/'rooms.csv') for k in ('before', 'after')]
    assert [r['room'] for r in before] == [r['room'] for r in after]
    cols = 'eyes hang raw back uv black misses high low'.split()
    html = ['''<!doctype html><html lang="en"><meta charset="utf-8"><title>Rooms / 113316-844</title>
<style>body{max-width:1190px;margin:3em auto;padding:0 2%;font:17px/1.5 Segoe UI,sans-serif;color:#d4e3e7;background:#12202b}
h1,h2{color:#ffdaaa}a{color:#7dd9cd}nav{display:flex;gap:20px;flex-wrap:wrap}img,table{width:100%}
table{font:14px Consolas,monospace;border-collapse:collapse;text-align:right}th{background:#21323e;color:#ffdaaa;position:sticky;top:0}
td,th{padding:7px 3px}tr:nth-child(even){background:#1b2a36}td:first-child{text-align:left}b{color:#86d5c9}
p{max-width:85ch}details{margin-bottom:1em}summary{cursor:pointer}summary:hover{color:white}</style>
<h1>Rooms &nbsp; / &nbsp; 113316-844</h1>
<nav><a href="#grand">The Grand</a><a href="#sections">Twenty repairs</a><a href="#walk">Room lists</a>
<a href="step.log">Installer log</a><a href="STATUS.md">Handoff</a></nav>
<h2 id="grand">The Grand</h2><p>Five views from the offline viewer, before the final small mends. Open a view for 1920 × 1080.</p>
<nav>''']
    for name in ('report', 'cord', 'console', 'glass', 'return'):
        html.append(f'<a href="grand/{name}_f.png">{name.title()}</a>')
    html.append('''</nav><img src="grand.jpg" alt="Five views of the stair hall">
<h2 id="sections">Twenty repairs</h2>
<p>Paired sections drawn from the installed triangles, with the same scale and cut plane on both sides.
Glass is omitted. Colours represent materials, with a measuring grid on tiled faces in studies 17–19.
These drawings show fittings, support and alignment. They do not simulate the game lighting.</p>''')
    for j in range(1, 8):
        name = f'proof/pair_{j:02d}.png'
        html.append(f'<a href="{name}"><img loading="lazy" src="{name}" alt="Comparisons {3*j-2} to {min(20,3*j)}"></a>')
    html.append('''<p>Diagnostic colours below indicate geometry or the light source assigned to a sampled face.
Both examples match triangle corners across the two files.</p>
<img loading="lazy" src="proof/diagnostics.png" alt="Reverse and lightmap examples">
<h2 id="walk">Room lists</h2>
<p>Each cell gives the source and <b>refitted</b> totals. Each standing and hanging point sends 26 rays.
The raw columns are review candidates. A ray can leave through the entrance, a lift, the train opening or a window.
The rectangular walk includes points inside walls and behind the set. A high or low result compares the bottom
of a prop with the nearest horizontal support at the centre of its bounds. It also catches hooks, hanging keys,
suspended equipment, stacked goods and foliage.</p>''')
    for folder in ('before', 'after'):
        html.append('<nav>'+folder.title()+' &nbsp; '+' '.join(f'<a href="{folder}/{n}.csv">{n}</a>'
                    for n in ('rooms', 'faces', 'supports', 'doors', 'gaps', 'open'))+'</nav>')
    html.append('''<p>Back counts distinct unpaired reverse triangles, without a free-edge requirement.
Black is a dark centroid, including local shadow. The installer requires four dark samples and protects connected lit charts.
UV measures a ratio over 3 on repeating materials. Misses counts open directions from supported points.</p>''')
    html.append('<table><tr><th>Room</th>'+''.join(f'<th>{k}</th>' for k in cols)+'</tr>')
    for a, b in zip(before, after):
        html.append('<tr><td>'+a['room']+'</td>'+''.join(f'<td>{a[k]} / <b>{b[k]}</b></td>' for k in cols)+'</tr>')
    html.append('</table></html>')
    (out/'index.html').write_text('\n'.join(html), encoding='utf8')
    for rows in (before, after):
        print({k: sum(int(row[k]) for row in rows) for k in cols}, flush=True)


def main(old, new, report):
    report.mkdir(parents=True, exist_ok=True)
    manifest(old, new)
    for folder, src in [('before', old), ('after', new)]:
        room_sweep.audit(src, report/folder)
    room_proof.main(old, new, report/'proof')
    detail(old, new, report)
    index(report)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
