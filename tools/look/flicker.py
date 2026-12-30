"""Read pairs from JOB/stroll.cpp (raw bottom-up BGR, no JPEG error).
py.sh tools/look/flicker.py JOB/walk/* or pass individual run directories.
The red mask is the photometric test. Yellow marks changes which also fall
outside the local horizontal colour range, less likely to be parallax.
"""
import argparse
import csv
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw


def examine(a, b):
    a, b = a.astype(np.int16), b.astype(np.int16)
    # Remove only the change common to the frame. Keep fine alternating noise.
    diff = b-a
    shift = np.median(diff[::8, ::8], axis=(0, 1)).astype('i2')
    residual = np.abs(diff-shift).max(2)
    med = np.median(residual[::8, ::8])
    threshold = max(8., med+6*np.median(abs(residual[::8, ::8]-med)))
    mask = residual > threshold
    left, right = np.roll(a, 1, 1), np.roll(a, -1, 1)
    lo, hi = np.minimum(a, np.minimum(left, right)), np.maximum(a, np.maximum(left, right))
    strong = mask & ((np.maximum(b-shift-hi, lo-b+shift)).max(2) > threshold)
    return mask, strong, residual, threshold


def plant():
    a = np.full((96, 160, 3), 80, np.uint8)
    b = a+4
    assert not examine(a, b)[0].any()
    for i in range(10):
        x = 8+14*i
        b[10:20, x:x+4] = 137
    mask, strong, _, _ = examine(a, b)
    assert mask.sum() == strong.sum() == 400
    print('10/10 changed patches, uniform light rejected')


def run(folder):
    first = sorted(folder.glob('q*a.bmp.raw'))
    if not first:
        raise ValueError(f'no pairs in {folder}')
    rows = []
    for path in first:
        stem = path.name.split('.')[0][:-1]
        second = folder/(stem+'b.bmp.raw')
        if not second.exists():
            print('incomplete pair', second, flush=True)
            continue
        ref = next(folder.glob(stem+'a.jpg'), folder/(stem+'a.bmp'))
        with Image.open(ref) as im:
            w, h = im.size
        a, b = [np.fromfile(p, 'u1').reshape(h, w, 3)[::-1, :, ::-1] for p in (path, second)]
        mask, strong, delta, threshold = examine(a, b)
        marked = a.copy()
        marked[mask] = [233, 22, 45]
        marked[strong] = [255, 218, 0]
        Image.fromarray(marked).save(folder/(stem+'-marked.jpg'), quality=94)
        Image.fromarray(mask.astype('u1')*127+strong.astype('u1')*128).save(folder/(stem+'-mask.png'))
        y, x = np.unravel_index(delta.argmax(), delta.shape)
        rows.append([stem, int(mask.sum()), int(strong.sum()), int(delta.max()), x, y, threshold])
    if not rows:
        raise ValueError(f'no complete pairs in {folder}')
    with (folder/'changes.csv').open('w', newline='') as f:
        c = csv.writer(f, lineterminator='\n')
        c.writerow(['name', 'pixels', 'outside_neighbours', 'peak', 'x', 'y', 'threshold'])
        c.writerows(rows)
    print(folder.name, len(rows), 'pairs, worst', max(rows, key=lambda row: row[2]), flush=True)
    for part in range(0, len(rows), 32):
        sheet = Image.new('RGB', (4*320, ((min(32, len(rows)-part)+3)//4)*198))
        label = ImageDraw.Draw(sheet)
        for i, (name, changed, strong, *_) in enumerate(rows[part:part+32]):
            pic = next(folder.glob(name+'a.jpg'), folder/(name+'a.bmp'))
            x, y = i%4*320, i//4*198
            with Image.open(pic) as im:
                sheet.paste(im.resize((320, 180), Image.Resampling.LANCZOS), (x, y))
            label.text((x+3, y+181), f'{name}    {changed}   {strong}', fill='#ffde92')
        sheet.save(folder/f'review{part//32}.jpg', quality=93)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('folders', nargs='*', type=Path)
    cli.add_argument('--plant', action='store_true')
    args = cli.parse_args()
    if args.plant:
        plant()
    for folder in args.folders:
        run(folder)

