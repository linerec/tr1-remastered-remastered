"""The town's photographed materials (art.json): what each picture is, how many metres of wall or ground it shows, how deep its relief is.
Names that mesh.MATS knows get a new picture; the others are materials of their own behind them, for fit steps and models:
    from art import number; m = number(sec, 'garage_1')        # sec: the sections of a city.trc, after fit_s_art"""
import json
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, uniform_filter, distance_transform_edt

import textures

TWO, DEEP, BEDS, CUTOUT, TINTED = 1 << 21, 1 << 22, 1 << 23, 1, 2        # (16 to 20 are the films')
N, M = textures.N, 434.
ROWS = json.loads((Path(__file__).parent/'art.json').read_text('utf8'))


def number(sec, name):
    names = sec[b'MATS'].decode().split('\0')
    return names.index(name)


def bleed(c, alpha):
    """Before filtering, fill unreliable edge colour from the nearest opaque pixel."""
    bad = alpha <= .90
    if bad.all():                              # semi-transparent washes
        bad = alpha < .9*alpha.max()
    if bad.any():
        ij = distance_transform_edt(bad, return_distances=False, return_indices=True)
        c = c[tuple(ij)]
    return c, alpha


def through(a):
    over = np.minimum(a[..., 0], a[..., 2])-a[..., 1]
    alpha = 1-np.clip((over-.12)/.46, 0, 1)
    c = a.copy()
    c[..., 0] -= np.maximum(over, 0)
    c[..., 2] -= np.maximum(over, 0)
    return bleed(np.clip(c, 0, 1), alpha)


def edges(a):
    """Mean step across each join, in eight-bit colour values."""
    return tuple(round(float(np.abs(x[0]-x[-1]).mean()*255), 2) for x in (a, a.swapaxes(0, 1)))


def close(a):
    # Do not cross-fade whole bricks. Relax just the mismatch into six pixels on either side.
    for x in (a, a.swapaxes(0, 1)):
        step = (x[-1]-x[0])*.5
        for i in range(6):
            w = (1-i/6)**2
            x[i] += step*w
            x[-1-i] -= step*w


def grade(a, row):
    # Level the light over a quarter of a repeat, retaining the colour of each stone.
    y = a.mean(2)
    broad = uniform_filter(uniform_filter(y, N//5, mode='wrap'), N//6, mode='wrap')
    a = a*np.clip(broad.mean()/np.maximum(.05, broad), .72, 1.35)[..., None]**.8
    a = np.where(a <= .04045, a/12.92, ((a+.055)/1.055)**2.4)
    weights = np.array([.213, .715, .072], np.float32)
    grey = a@weights
    grey = grey[..., None]
    c = grey+(a-grey)*row['saturation']
    c = (c-c.mean((0, 1)))*(row['contrast']/max(.001, grey.std()))
    target = np.array(row['albedo'], np.float32)
    c = np.clip(c+target, .003, .98)
    c = np.clip(c+(target-c.mean((0, 1), dtype=np.float64)).astype(np.float32), .003, .98)
    print('linear', row['name'], c.mean((0, 1), dtype=np.float64).round(3), 'sd', round(float((c@weights).std()), 4))
    return 1.055*c**(1/2.4)-.055


def draw(folder, row, which):
    """Colour and shape. The latter carries the normal, roughness and height."""
    with Image.open(Path(folder)/row[which]) as im:
        a = np.asarray(im.convert('RGBA').resize((N, N), Image.LANCZOS), np.float32)/255
    a, alpha = a[..., :3], a[..., 3]
    tile = row.get('seam', 'xy') == 'xy' and not row.get('key')
    if row.get('key'):
        a, alpha = bleed(a, alpha) if alpha.min() < .99 else through(a)
    elif tile:
        before = edges(a)
        a = grade(a, row) if 'albedo' in row else a.copy()
        close(a)
        print('join', row[which], before, '->', edges(a), flush=True)
    grey = a@np.array([.3, .55, .15], np.float32)
    mode = 'wrap' if tile else 'nearest'
    fine = gaussian_filter(grey, 1., mode=mode)-uniform_filter(grey, row.get('grain', 55), mode=mode)
    high = np.clip(.76+row.get('flip', 1)*fine/(5.*max(fine.std(), 1e-3)), 0, 1)
    top, low = row.get('rough', (.78, .95))
    out = textures.bumps(high, row.get('bump', 1.45), .8, .5+.5*high)
    out[..., 2] = low+(top-low)*high
    if tile:
        close(out)
    return np.dstack([np.clip(a, 0, 1), alpha]), out


def there(folder):
    """The rows whose pictures lie there; what one workshop (job_s_pic_X) has not painted the other (job_s_cx_X) may have."""
    out = []
    for r in ROWS:
        r = dict(r)
        for k in ('a', 'b'):
            if k in r and not (Path(folder)/r[k]).exists():
                r[k] = r[k].replace('job_s_pic_', 'job_s_cx_')
                if not (Path(folder)/r[k]).exists():
                    del r[k]
        if 'a' in r:
            out.append(r)
    return out

# Equal cells, gutters on all sides. Sizes include the transparent margin in the original.
SMALL = dict(manhole_round=.75, manhole_square=.84, gully=.53, stoptap=.19,
             telecom_cover=1., patch_square=.82, patch_trench=2.2, crack_1=1.5,
             crack_2=.9, crack_web=1.65, oil_1=.52, oil_2=.68,
             skid=2.75, tyre_dust=.95, paint_spill=.56, gum=.85,
             leaves_few=.3, leaves_drift=1.15, litter_1=.43, litter_2=.24,
             weeds_joint=.75, moss_edge=.81, chalk_hopscotch=2.65, pigeon_mess=.105,
             rust_stain=.65, salt_line=.8, confetti=.21, utility_marks=1.35,
             flyposts=.82, graffiti_small=.73, soot_top=3.2, damp_foot=2.8)
LARGE = dict(ivy_1=3.2, ivy_2=2.4, ivy_bare=2.6, render_patch=1.5,
             window_bricked_1=1.55, window_bricked_2=1.65,
             ghost_1=(3.6, 2.1), ghost_2=(3.45, 2.1), ghost_4=(3.5, 2.35),
             ghost_6=(3.5, 2.1), ghost_7=(2.95, 1.85), ghost_9=(3.45, 2.1))


def prints():
    for dims, sizes, start in ((4, SMALL, 0), (2, LARGE, 2)):
        side = N//dims
        for i, (name, size) in enumerate(sizes.items()):
            page = start+i//(dims*dims)
            xy = np.array([i % dims, i//dims % dims])*side
            yield name, 'street_marks_'+str(page), xy, side, size if isinstance(size, tuple) else (size, size)


def sheets(folder):
    pages = {}
    for name, key, xy, side, _ in prints():
        group = 'pic_gables' if name.startswith('ghost_') else 'cx_ground' if name in list(SMALL)[:28] else 'cx_gables'
        path = Path(folder)/('job_s_'+group)/'art'/(name+'.png')
        with Image.open(path) as im:
            a = np.asarray(im.convert('RGBA').resize((side-16, side-16), Image.LANCZOS), np.float32)/255
        c, alpha = through(a[..., :3]) if group == 'pic_gables' else bleed(a[..., :3], a[..., 3])
        if alpha.max() < .05 or alpha.min() > .99:
            raise ValueError('bad silhouette '+name)
        # A faint ink or one hairline of a crack must survive the depth test.
        if name.startswith('crack') or name in ('skid', 'gum', 'soot_top', 'damp_foot', 'rust_stain'):
            alpha = np.sqrt(alpha)
        if name == 'skid':
            # Rubber on grey tar. The pale translucent outer tracks are dust.
            c = .14+.28*c.mean(2, keepdims=True)*np.array([.97, 1., 1.03], np.float32)
            alpha = np.clip((alpha-.36)*1.65, 0, 1)
        if name.startswith('ivy'):
            # Lose the transparent margin under the stalk.
            bottom = np.flatnonzero(alpha.max(axis=1) > .5)[-1]+1
            lines = np.arange(len(alpha))-(len(alpha)-bottom)
            c, alpha = c[lines.clip(min=0)], alpha[lines.clip(min=0)]
            alpha[lines < 0] = 0
        grey = c.mean(2)
        high = np.clip(.78+(grey-gaussian_filter(grey, 3))*1.5, .2, 1.)
        relief = name in ('manhole_square', 'manhole_round', 'gully', 'telecom_cover', 'stoptap')
        shape = textures.bumps(high, 1.6 if relief else .45, .49 if relief else .79, .7+.3*high)
        if name.startswith('oil'):
            shape[..., 2] = .32
        if key not in pages:
            pages[key] = (Image.new('RGBA', (N, N)), Image.new('RGBA', (N, N), (128, 128, 220, 255)))
        for out, field in zip(pages[key], (np.dstack([c*.90, alpha]), shape)):
            pad = np.pad(field, ((8, 8), (8, 8), (0, 0)), mode='edge')
            if out is pages[key][0]:
                pad[:8, :, 3] = pad[-8:, :, 3] = pad[:, :8, 3] = pad[:, -8:, 3] = 0
            out.paste(textures.image(pad), tuple(xy))
    return pages
