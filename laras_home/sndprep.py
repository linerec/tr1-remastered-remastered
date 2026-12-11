"""Coast sounds for MAIN.SFX: decode the downloaded recordings, look at them, cut loops and one-shots.

python sndprep.py look            envelope + spectrogram sheets of every download (out/snd/look_*.png)
python sndprep.py make            write the game clips (out/snd/clips/*.wav, 44.1 kHz 16 bit mono) per CLIPS
"""
import os
import subprocess
import sys
import wave

import numpy as np

ROOT = os.path.dirname(os.path.abspath(__file__))
DL = os.path.join(ROOT, 'out', 'snd', 'dl')
OUT = os.path.join(ROOT, 'out', 'snd')
SR = 44100


def decode(name, mono=True):
    """mp3 -> float32 array (n,) or (n, 2) at 44.1 kHz"""
    p = os.path.join(DL, name + '.mp3')
    ch = 1 if mono else 2
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', p, '-f', 's16le', '-ac', str(ch), '-ar', str(SR), '-'],
                         capture_output=True, check=True).stdout
    a = np.frombuffer(raw, '<i2').astype(np.float32) / 32768.0
    return a if mono else a.reshape(-1, 2)


def env(a, win=0.1):
    n = int(SR * win)
    m = len(a) // n
    return np.sqrt((a[:m * n].reshape(m, n) ** 2).mean(1) + 1e-12)


def look():
    from PIL import Image, ImageDraw
    for f in sorted(os.listdir(DL)):
        if not f.endswith('.mp3'):
            continue
        name = f[:-4]
        a = decode(name)
        e = 20 * np.log10(env(a))
        # spectrogram 1024 fft, hop 2048 (log magnitude), 0..12 kHz
        hop, nf = 2048, 1024
        frames = (len(a) - nf) // hop
        win = np.hanning(nf).astype(np.float32)
        S = np.stack([np.abs(np.fft.rfft(a[i * hop:i * hop + nf] * win)) for i in range(frames)], 1)
        S = 20 * np.log10(S[:int(12000 / SR * nf)] + 1e-6)
        S = np.clip((S - S.max() + 80) / 80, 0, 1)[::-1]
        W = 1600
        spec = Image.fromarray((S * 255).astype(np.uint8)).resize((W, 300))
        img = Image.new('RGB', (W, 520), (20, 20, 24))
        img.paste(spec.convert('RGB'), (0, 210))
        d = ImageDraw.Draw(img)
        xs = np.linspace(0, W - 1, len(e))
        ys = 200 - np.clip((e + 60) / 60, 0, 1) * 190
        d.line(list(zip(xs.tolist(), ys.tolist())), fill=(255, 210, 90), width=1)
        dur = len(a) / SR
        for t in range(0, int(dur) + 1, 5):
            x = t / dur * (W - 1)
            d.line([(x, 0), (x, 205)], fill=(70, 70, 80) if t % 10 else (120, 120, 140))
            if t % 10 == 0:
                d.text((x + 2, 2), '%ds' % t, fill=(200, 200, 200))
        for db in (-50, -40, -30, -20, -10):
            y = 200 - (db + 60) / 60 * 190
            d.text((W - 40, y - 6), '%d' % db, fill=(150, 150, 150))
        d.text((4, 190), '%s  %.1fs  rms %.1f dB  peak %.2f' % (name, dur, 20 * np.log10(np.sqrt((a ** 2).mean())),
                                                               np.abs(a).max()), fill=(255, 255, 255))
        img.save(os.path.join(OUT, 'look_%s.png' % name))
        print(name, 'dur %.1f' % dur, 'env dB min %.1f med %.1f max %.1f' % (e.min(), np.median(e), e.max()))


def write_wav(path, a):
    a = np.clip(a, -1, 1)
    with wave.open(path, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((a * 32767).astype('<i2').tobytes())


def seamless(a, t0, t1, xf):
    """loop of a[t0:t1] (seconds) whose end crossfades (equal power) into its start over xf seconds"""
    i0, i1, n = int(t0 * SR), int(t1 * SR), int(xf * SR)
    body = a[i0 + n:i1].copy()
    head = a[i0:i0 + n]
    tail = a[i1:i1 + n]
    x = np.linspace(0, 1, n, dtype=np.float32)
    body[-n:] = body[-n:]                     # body ends at i1; the region after it (tail) fades out as head fades in
    mix = tail * np.cos(x * np.pi / 2) + head * np.sin(x * np.pi / 2)
    return np.concatenate([body, mix])        # length (i1 - i0): ...body | tail->head, and head continues as body


def shot(a, t0, t1, fin=0.05, fout=0.4):
    i0, i1 = int(t0 * SR), int(t1 * SR)
    s = a[i0:i1].copy()
    nf, no = int(fin * SR), int(fout * SR)
    s[:nf] *= np.linspace(0, 1, nf)
    s[-no:] *= np.cos(np.linspace(0, np.pi / 2, no)) ** 2
    return s


def norm_peak(a, pk):
    return a * (pk / (np.abs(a).max() + 1e-9))


def norm_rms(a, db):
    r = np.sqrt((a ** 2).mean())
    g = 10 ** (db / 20) / (r + 1e-9)
    pk = np.abs(a).max() * g
    if pk > 0.98:
        g *= 0.98 / pk
    return a * g


# name: (download, kind, t0, t1, level)   loop: seamless with a 3 s crossfade, RMS dB; shot: faded, peak
CLIPS = {
    'surf_beach': ('beach', 'loop', 18.0, 52.0, -17.0),     # high tide on sand, medium close
    'surf_rocks': ('rocks', 'loop', 12.0, 46.0, -18.0),     # distant surf on a rocky shore (the cliff foot)
    'surf_far':   ('rocks', 'far', 46.0, 82.0, -19.0),      # the sea heard from the downs: low roar, no hiss
    'wind':       ('wind_coast', 'loop', 40.0, 84.0, -21.0),  # gusts over the clifftop
    'geese_a':    ('geese', 'shot', 3.0, 23.0, 0.55),       # a skein passing over, honking
    'geese_b':    ('geese', 'shot', 51.0, 70.0, 0.55),
    'gull_a':     ('gulls', 'shot', 59.6, 68.6, 0.70),      # a herring gull's long call
    'gull_b':     ('gulls', 'shot', 35.8, 44.0, 0.70),
    'gull_c':     ('gulls', 'shot', 3.0, 10.5, 0.60),
}
SHOT_FADE = {'geese_a': (2.5, 5.0), 'geese_b': (3.0, 5.0)}
# high-pass (Hz, 12 dB/octave) per loop: the recordings carry wind-on-mic rumble and sub-bass drift below
# 60-100 Hz that eats the loudness budget and only sounds like buffeting
HP = {'surf_beach': 45.0, 'surf_rocks': 70.0, 'surf_far': 55.0, 'wind': 120.0}


def make():
    os.makedirs(os.path.join(OUT, 'clips'), exist_ok=True)
    cache = {}
    for name, (src, kind, t0, t1, level) in CLIPS.items():
        if src not in cache:
            cache[src] = decode(src)
        a = cache[src]
        if kind in ('loop', 'far'):
            c = seamless(a, t0, t1, 3.0)
            F = np.fft.rfft(c)                # circular filters on the finished loop keep its seam seamless
            f = np.fft.rfftfreq(len(c), 1 / SR)
            with np.errstate(divide='ignore'):
                F *= np.nan_to_num(1 / np.sqrt(1 + (HP.get(name, 20.0) / f) ** 4))
            if kind == 'far':                 # the sea from afar: no hiss, a low roar
                F *= 1 / np.sqrt(1 + (f / 650.0) ** 6) * (1 + 0.6 / (1 + (f / 160.0) ** 2))
            c = np.fft.irfft(F, len(c)).astype(np.float32)
            c = norm_rms(c, level)
            seam = np.abs(np.diff(np.concatenate([c[-2000:], c[:2000]]))).max()
        else:
            fi, fo = SHOT_FADE.get(name, (0.05, 0.8))
            c = norm_peak(shot(a, t0, t1, fi, fo), level)
            seam = 0
        write_wav(os.path.join(OUT, 'clips', name + '.wav'), c)
        print('%-11s %-5s %5.1fs rms %6.1f dB peak %.2f seam step %.3f' %
              (name, kind, len(c) / SR, 20 * np.log10(np.sqrt((c ** 2).mean())), np.abs(c).max(), seam))


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    {'look': look, 'make': make}[sys.argv[1]]()
