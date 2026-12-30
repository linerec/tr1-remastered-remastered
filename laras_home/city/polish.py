"""python -B -I run.py polish OLD NEW [hook_crew.png] on directories or on matching .tex / .trc paths."""
import sys
from pathlib import Path


def crew(src, dst, photo=None):
    # A single named RGBA print following the last dirt mip. No changes to the array indices.
    name = b'hook_crew'.ljust(16, b'\0')
    w, h = 1024, 640
    data = src.read_bytes()
    if data[:4] != b'STRT':
        raise ValueError('expected street.tex')
    n = w*h*4+16
    old = data[-n:][:16] == name
    if photo:
        from PIL import Image
        with Image.open(photo) as im:
            if im.size != (w, h):
                raise ValueError('hook_crew should be 1024 by 640')
            pixels = im.convert('RGBA').tobytes()
    else:
        pixels = data[-n+16:] if old else bytes((146, 143, 136, 255))*(w*h)
    with dst.open('wb') as out:
        out.write(data[:-n] if old else data)
        out.write(name)
        out.write(pixels)
    print('hook_crew', dst, dst.stat().st_size-n+16)


def models(src, dst):
    import numpy as np
    import addcar
    from holds_things import pattern
    from kit import Kit
    from pack import MESH, THING, VERTEX, CHNK

    head, order, sec = addcar.load(str(src))
    names = sec[b'PNAM'].decode().split('\0')[:-1]
    if len(names) != head[4]-head[3]:
        raise ValueError('prop table mismatch')
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    th = np.frombuffer(sec[b'THNG'], THING).copy()
    sit, nap = 'grip_ginger_cat_0', 'grip_ginger_cat_1'
    added = nap not in names
    if added:
        names.append(nap)
        end = head[4]
        mesh = np.concatenate((mesh[:end], np.zeros(1, MESH), mesh[end:]))
        head[4] += 1
        sec[b'PNAM'] += nap.encode()+b'\0'
        stride = dict(order)[b'BODY']
        sec[b'BODY'] += bytes(stride)
    cats = [head[3]+names.index(name) for name in (sit, nap)]
    where = np.flatnonzero(np.isin(th['mesh'], cats))
    th['mesh'][where[::2]], th['mesh'][where[1::2]] = cats
    print(len(where), 'tabbies')
    # The rope and ironwork stay in THNG. Play hangs the moving garments.
    def maker(name, lod):
        if name == 'high_washing.97':
            k = Kit(lod == 0)
            k.tube([(3.02*x, -.76*x*(1-x), 0) for x in np.linspace(0, 1, 17)], .011, 'cloth', 5)
            for x in (0, 3.02):
                k.tube([(x, 0, -.41), (x, 0, .02)], .018, 'steel', 6)
            return k
        measure = int(name.rsplit('_', 1)[1])
        return pattern(('ginger_cat' if name in (sit, nap) else 'wire', measure), lod)
    rows = {head[3]+i: name for i, name in enumerate(names)
            if name in (sit, nap, 'high_washing.97') or name.startswith('grip_linen_')}
    vs = [np.frombuffer(sec[b'VERT'], VERTEX)]
    ts = [np.frombuffer(sec[b'INDX'], '<u4')]
    nv, ni = len(vs[0]), len(ts[0])
    start = min(int(mesh[i]['base']) for i in rows)
    old = min(int(mesh[i]['first'].min()) for i in rows)
    other = np.delete(mesh, list(rows))
    if start and (other['base'] < start).all() and (other['first']+other['count'] <= old).all():
        nv, ni = start, old
        vs[0], ts[0] = vs[0][:nv], ts[0][:ni]
    for i, name in rows.items():
        row = mesh[i]
        row['base'] = base = nv
        row['scale'] = 1/16
        if i in cats:
            row['near'] = (3800, 9400, 0)
            row['flags'] = 0x20000 | (0x40000 if name == nap else 0x80000)
        for lod in range(3):
            k = maker(name, lod)
            if lod == 0:
                p = k.arrays()[0]
                row['c'] = (p.max(0)+p.min(0))/2
                row['r'] = np.linalg.norm(np.ptp(p, axis=0))/2
            v, t, _ = k.finish(float(row['scale']))
            vs.append(v)
            ts.append(t+(nv-base))
            row['first'][lod], row['count'][lod] = ni, len(t)
            nv, ni = nv+len(v), ni+len(t)
        print(name, row['count']//3)
    ch = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    if added:
        ch['mesh'] += 1
    assert (ch['mesh'] >= head[4]).all() and (ch['mesh'] < len(mesh)).all()
    for c in ch:
        a, size = map(int, c['things'])
        for j in where[(where >= a) & (where < a+size)]:
            m = mesh[th[j]['mesh']]
            d = th[j]['p']-c['c']
            d[1] += m['c'][1]
            c['pad'] = max(int(c['pad']), int(np.linalg.norm(d)+m['r']+np.linalg.norm(m['c'][::2])-c['r'])+1)
    sec[b'MESH'], sec[b'THNG'], sec[b'CHNK'] = mesh.tobytes(), th.tobytes(), ch.tobytes()
    sec[b'VERT'], sec[b'INDX'] = np.concatenate(vs).tobytes(), np.concatenate(ts).tobytes()
    addcar.save(str(dst), head, order, sec)


def refit(src, dst, photo=None):
    src, dst = Path(src), Path(dst)
    if src.resolve() == dst.resolve():
        raise ValueError('choose a different output')
    if src.is_dir():
        dst.mkdir(parents=True, exist_ok=True)
        crew(src/'street.tex', dst/'street.tex', photo)
        models(src/'city.trc', dst/'city.trc')
    elif src.suffix == '.tex':
        crew(src, dst, photo)
    else:
        models(src, dst)


if __name__ == '__main__':
    refit(*sys.argv[1:])
