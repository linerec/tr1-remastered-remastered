"""fit_hum.py NONE NEW FOLDER_WITH_WAVS. TRRHUM02, mono 24 kHz, continuous IMA per take."""
import json
import math
from pathlib import Path
import re
import struct
import sys
import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly
import sound_kit as kit
from sound_fit_deep import join

rate = 24000
names = re.compile(r'(mur_(?:few|some|many|in)|st_n_ring|st_(?:[A-Za-z0-9_]{1,48}_[0-9]{2}|n_(?:cough|sneeze|sniff|laugh|giggle|sigh|yawn|hum|whistle|throat|kiss|oof|huh|tut))_(?:[wm][1-8]|o[wm][12]|x[1-4])|jf_[a-z]{2,12}_(?:first|again|regular|miss|aside))(?:_(\d+))?')


def said(path):
    """How loud it was said, as the recording has it."""
    sr, x = wavfile.read(path)
    return kit.loudness(x.astype(float).reshape(len(x), -1).mean(axis=1)/32768, sr, False)


def encode(path, loop, middle):
    sr, x = wavfile.read(path)
    more = 0 if loop else max(-5., min(4., .6*(said(path)-middle)))     # a whisper stays one, a little
    x = x.astype(float)
    if x.ndim == 2:
        x = x.mean(axis=1)
    if len(x) < 16 or not np.isfinite(x).all() or sr < 8000:
        raise ValueError(path)
    x -= x.mean()
    if sr != rate:
        div = math.gcd(rate, sr)
        x = resample_poly(x, rate//div, sr//div)
    if len(x)<64 or not abs(x).max():
        raise ValueError(path)
    x /= abs(x).max()
    if loop:
        x = join(x, rate)
    else:
        edges = np.flatnonzero(abs(x)>.018)
        x = x[max(0, edges[0]-240):edges[-1]+960].copy()
        n = min(len(x)//2, 96)
        x[:n] *= np.linspace(0, 1, n)
        x[-n:] *= np.linspace(1, 0, n)
    x *= min(.94/abs(x).max(), kit.db(kit.TARGET+more-kit.loudness(x, rate, loop)))
    rms = np.sqrt(np.pad(x*x, (0, -len(x)%480)).reshape(-1, 480).mean(axis=1))
    curve = np.clip(230*np.sqrt(rms/max(.001, np.percentile(rms, 94)))-12, 0, 255).astype('u1')
    pcm = np.rint(x*32767).astype(np.int32)
    return len(x), kit.ima(pcm, kit.STEP, kit.TURN).tobytes(), curve.tobytes()


def pack(source, dest):
    files, coverage = {}, {}
    for path in sorted(source.rglob('*.wav')):
        match = names.fullmatch(path.stem)
        if not match:
            if path.stem.startswith(('st_', 'mur_')):
                raise ValueError(path)
            continue
        name, take = match.groups()
        key = name, int(take or 1)
        if key in files:
            raise ValueError(f'duplicate {key}')
        files[key] = path
        if name.startswith('st_') and name != 'st_n_ring':
            line, voice = name.rsplit('_', 1)
            coverage.setdefault(line, set()).add(voice)
    if not 0 < len(files) <= 65535:
        raise ValueError(source)
    dest.mkdir(parents=True, exist_ok=True)
    # Keep the recording rounds in order, including a partial bank.
    order, rounds = {}, {}
    timing = source/'pauses.json'
    pauses = json.loads(timing.read_text(encoding='utf-8-sig')) if timing.exists() else {}
    manifest = source/'cast.json'
    if not manifest.exists():
        manifest = source.parent/'cast.json'
    if manifest.exists():
        for scene, rows in json.loads(manifest.read_text(encoding='utf-8-sig')).items():
            if not scene.startswith(('pair.', 'phone.')):
                continue
            number = int(scene.split('.')[-1])
            for group, _ in rows:
                order.setdefault(group, len(order))
                rounds[group] = rounds.get(group, 0) | (1 << (number-1))
    level = [said(p) for (name, _), p in files.items() if name.startswith('st_') and not name.startswith('st_n_')]
    middle = float(np.median(level)) if level else 0.
    with (dest/'street.snd').open('wb') as out:
        out.write(struct.pack('<8sII', b'TRRHUM02', len(files), rate))
        for (name, number), path in sorted(files.items(), key=lambda item: (order.get(item[0][0], len(order)), item[0])):
            frames, raw, curve = encode(path, name.startswith('mur_'), middle)
            pause = float(pauses.get(path.stem, -1))
            if not (0 <= number < 32 and (pause == -1 or 0 <= pause <= 60)):
                raise ValueError(path)
            out.write(struct.pack('<64sIIIf', name.encode(), number, rounds.get(name, 0), frames, pause))
            out.write(raw)
            out.write(curve)
        if out.tell() > 192 << 20:
            raise ValueError('street.snd exceeds 192 MiB')
        print(len(files), 'takes,', out.tell(), 'bytes')
    for line, voices in sorted(coverage.items()):
        print(line, *sorted(voices))


if __name__ == '__main__':
    pack(Path(sys.argv[3]), Path(sys.argv[2]))
