"""fit_cry.py OLD_OR_NONE NEW FOLDER_WITH_WAVS. Standalone, optional pack."""
import math
from pathlib import Path
import re
import sys
import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly
from sound_fit_deep import encode, join, save
import sound_kit as kit

loops = {'crowd_panic_near','crowd_panic_far','crowd_shaken'}
names = re.compile(r'(cry_(?:[wm][1-6]|o[wm][12])_(?:startle|yelp|scream|pant|sob|gag|hurt|agony|moan|last|rage|l(?:0[1-9]|[1-4]\d|5[0-8]))|crowd_(?:panic_near|panic_far|shaken|gasp|scream))(?:_(\d+))?')


def pack(source, dest):
    files = {}
    seconds = 0
    for path in sorted(source.rglob('*.wav')):
        match = names.fullmatch(path.stem)
        if not match:
            if path.stem.startswith(('cry_', 'crowd_')):
                raise ValueError(path)
            continue
        name, take = match.groups()
        key = name, int(take or 1)
        if key in files:
            raise ValueError(key)
        sr, x = wavfile.read(path)
        seconds += len(x)/sr
        files[key] = path
    # Leave room for the interpolation guards, even with a full set of readings.
    if not files or len(files)>65535:
        raise ValueError(source)
    rate = min(32000, int(((49<<20)-6*len(files))/seconds))
    if rate < 8000:
        raise ValueError('more than 64 MiB decoded at 8 kHz')
    groups = {}
    for (name, _), path in sorted(files.items()):
        loop = name in loops
        if name not in groups:
            g = np.zeros((), kit.GROUP)
            g['name'], g['flags'] = name.encode(), kit.LOOP if loop else 0
            g['level'], g['near'], g['reach'] = 1, 5, 120
            groups[name] = g, []
        sr, x = wavfile.read(path)
        x = x.astype(float)
        if x.ndim==2:
            x = x.mean(axis=1)
        x -= x.mean()
        div = math.gcd(sr, rate)
        x = resample_poly(x, rate//div, sr//div)
        if loop:
            x = join(x, rate)
        if len(x)<16 or not np.isfinite(x).all() or not abs(x).max():
            raise ValueError(path)
        x /= abs(x).max()
        x *= min(.94, kit.db(kit.TARGET-kit.loudness(x, rate, loop)))
        groups[name][1].append(encode(x, rate))
    if sum(2*(int(c['frames'])+5) for _,rows in groups.values() for c,_ in rows)>180<<20:
        raise ValueError('cry.snd exceeds 180 MiB')
    save(dest/'cry.snd', groups)


if __name__ == '__main__':
    pack(Path(sys.argv[3]), Path(sys.argv[2]))
