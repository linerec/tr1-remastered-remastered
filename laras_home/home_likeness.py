"""Does anything we ship show a picture or a model of the three games, in other bytes? Developer side only.

    python -B -I laras_home/home_likeness.py pictures GAME TARGET SHEET.png
    python -B -I laras_home/home_likeness.py shapes GAME STOCK LEVEL TRACE.npz FIRST.TRG TOWN.bin

tools/scan_games.cpp finds copied bytes. A picture that was pressed anew, tinted or turned, and a model that was moved,
have other bytes. So `pictures` compares small copies of TRR's own pictures with every picture of the games (a change of
tint does not matter), and for the nearest pairs the fine detail at full size: smooth skies resemble each other in the
small, copies agree in the detail. It draws the nearest pairs side by side, for the eye has the last word. `shapes`
compares what the level stores as TRR's own geometry with every triangle of the games' HD levels, whatever its place and
quarter turn, and says how many would agree by chance. STOCK holds the original GYM.TRG, FIRST and TOWN are home_update.py's.
"""
import io
import json
import struct
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
SMALL = 32
COPY = .5                 # fine detail of a copy, also a tinted one with noise, agrees by more than this


def small(path):
    """A picture of the games' form (BC7, square, with mips) as 32 x 32. Only that part of the file is read."""
    from PIL import Image
    with open(path, 'rb') as f:
        head = bytearray(f.read(148))
        if len(head) < 148 or head[:4] != b'DDS ' or head[84:88] != b'DX10' or struct.unpack_from('<I', head, 128)[0] not in (98, 99):
            return None
        h, w = struct.unpack_from('<2I', head, 12)
        mips, at, n = struct.unpack_from('<I', head, 28)[0], 148, w
        if w == h:
            while n > SMALL and mips > 1:
                at += (n//4)**2*16
                n //= 2
                mips -= 1
            struct.pack_into('<2I', head, 12, n, n)
            struct.pack_into('<I', head, 28, 1)
            f.seek(at)
            data = bytes(head)+f.read(max(1, n//4)**2*16)
        else:
            data = bytes(head)+f.read()
    return np.asarray(Image.open(io.BytesIO(data)).convert('RGB').resize((SMALL, SMALL), Image.BOX), np.float32)


def norm(a):
    v = a.reshape(len(a), -1, 3)
    v = (v-v.mean(1, keepdims=True)).reshape(len(a), -1)
    return v/np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1e-3)


def turned(a):
    for q in (a, a.swapaxes(1, 2)):
        for u in (1, -1):
            for v in (1, -1):
                yield q[:, ::u, ::v]


def detail(image):
    from PIL import ImageFilter
    grey = image.convert('L')
    a = np.asarray(grey, float)-np.asarray(grey.filter(ImageFilter.GaussianBlur(6)), float)
    return a-a.mean()


def agree(a, b):
    """How much of b's fine detail is found somewhere in a, in the best of eight positions."""
    fa, na = np.fft.fft2(a), np.linalg.norm(a)
    return max(float(np.fft.ifft2(fa*np.conj(np.fft.fft2(q[0]))).real.max()/(na*np.linalg.norm(q)+1e-6)) for q in turned(b[None]))


def pictures(game, target, sheet):
    from PIL import Image, ImageDraw
    game, target = Path(game), Path(target)
    files = json.loads((HERE/'home_assets.json').read_text(encoding='utf8'))['files']
    plan = json.loads((HERE/'home_release.json').read_text(encoding='utf8'))['add']
    ours = {k for k in {*files, *plan} if k.startswith('TEX/')}
    names, theirs = [], []
    for g in '123':
        for f in sorted((game/g/'TEX').glob('*.DDS')):
            # 6600 to 6799 are the country's, also those of a later build that lie there already
            mine_too = g == '1' and ('TEX/'+f.name in ours or 6600 <= int(f.stem) < 6800 if f.stem.isdigit() else False)
            p = None if mine_too else small(f)
            if p is not None:
                names.append(f)
                theirs.append(p)
    mine = [k for k in sorted(ours) if plan.get(k, files.get(k, ['art'])[0]) in ('art', 'authored')]
    a = np.stack([small(target/k) for k in mine])
    b = norm(np.stack(theirs))
    best, who = np.full(len(a), -1.), np.zeros(len(a), int)
    for q in turned(a):
        c = norm(q)@b.T
        i = c.argmax(1)
        v = c[np.arange(len(c)), i]
        who, best = np.where(v > best, i, who), np.maximum(best, v)
    r = np.random.default_rng(1)
    probe = names[int(r.integers(len(names)))]

    def full(p):
        return Image.open(p).convert('RGB').resize((512, 512), Image.LANCZOS)
    x = np.asarray(full(probe), float)*[.8, 1.1, .7]+r.normal(0, 6, (512, 512, 3))
    print(f'{len(names)} pictures of the games, {len(mine)} of ours; a tinted copy with noise agrees by '
          f'{agree(detail(Image.fromarray(np.clip(x, 0, 255).astype("u1"))), detail(full(probe))):.2f}')
    look, copies = [i for i in np.argsort(-best) if best[i] > .5][:48], []
    page = Image.new('RGB', (1210, (len(look)+3)//4*170), (30, 30, 30))
    draw = ImageDraw.Draw(page)
    for k, i in enumerate(look):
        p, q = full(target/mine[i]), full(names[who[i]])
        fine = agree(detail(p), detail(q))
        text = f'{mine[i][4:-4]} | {names[who[i]].relative_to(game).as_posix()[:-4]}  {best[i]:.2f}  fine {fine:.2f}'
        copies += [text] if fine > COPY else []
        x0, y0 = k % 4*300+5, k//4*170
        page.paste(p.resize((145, 145)), (x0, y0+18))
        page.paste(q.resize((145, 145)), (x0+148, y0+18))
        draw.text((x0, y0+3), text, fill=(255, 255, 255))
        print('  ', text)
    page.save(sheet)
    print('COPIES:' if copies else 'no copy', *copies, sep='\n  ')
    return 1 if copies else 0


def signature(rows, tri):
    """A triangle whatever its place and its quarter turn, with its corners' places in the picture; and if it is a simple one."""
    p = rows[:, :6].copy().view('<i2').astype('<i4')[tri]
    uv = rows[:, [15, 19]][tri]
    a, b = p[:, 1]-p[:, 0], p[:, 2]-p[:, 0]
    q = np.stack([a[:, 1], b[:, 1], a[:, 0]**2+a[:, 2]**2, b[:, 0]**2+b[:, 2]**2, a[:, 0]*b[:, 0]+a[:, 2]*b[:, 2]], 1).astype('<i4')
    both = np.concatenate([q.view('u1').reshape(len(tri), -1), uv.reshape(len(tri), -1)], 1)
    return np.ascontiguousarray(both).view('V26').ravel(), (np.concatenate([a, b], 1) == 0).sum(1) >= 2


def shapes(game, stock, level, trace, first, town_payload):
    import home_town as town
    import home_weave as weave
    game = Path(game)
    n0 = len(town.split(Path(first).read_bytes())[2])
    trees, _ = weave.town_poses(Path(town_payload).read_bytes())
    _, index, rows = town.split((Path(level)/'GYM.TRG').read_bytes())
    number = np.load(trace)['number']
    layer = rows[:, 11]
    own = ((number < 0) | (number >= n0) & (number < trees)) & ~((rows[:, 7] < 128) & ((layer == town.TRUNK) | (layer == town.LEAVES)))
    tri = index.reshape(-1, 3)
    tri = tri[own[tri].all(1)]
    # The same triangles a tenth larger are certainly nobody's: what agrees with them agrees by chance.
    larger = rows.copy()
    larger[:, :6] = np.rint(rows[:, :6].copy().view('<i2')*1.1).astype('<i2').view('u1').reshape(-1, 6)
    sets = [signature(rows, tri), signature(larger, tri)]
    seen = [np.zeros(len(tri), bool) for _ in sets]
    files = [f for g in '123' for f in sorted((game/g/'DATA').glob('*.TRG')) if (g, f.stem) != ('1', 'GYM')]+[Path(stock)/'GYM.TRG']
    for f in files:
        _, theirs, r = town.split(f.read_bytes())
        key, simple = signature(r, theirs[:len(theirs)//3*3].reshape(-1, 3))
        key = np.unique(key[~simple])
        for (s, plain), found in zip(sets, seen):
            found |= np.isin(s, key) & ~plain
        n = int(seen[0].sum())
        print(f'  {f.name}: {n} so far', flush=True)
    share = [found.sum()/max(int((~plain).sum()), 1) for (_, plain), found in zip(sets, seen)]
    print(f'{len(tri)} own triangles; of those with a shape to speak of {share[0]:.3%} have a twin in {len(files)} levels, {share[1]:.3%} by chance')
    return 1 if share[0] > 3*share[1]+.002 else 0


if __name__ == '__main__':
    sys.exit({'pictures': pictures, 'shapes': shapes}[sys.argv[1]](*sys.argv[2:]))
