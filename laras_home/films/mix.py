"""A film out of the pictures and cues that `film shoot` left (src/film_shoot.h).

    python -B mix.py DIR SOUNDS OUT.mp4 [VOICES ...]      DIR: 00000.jpg .. and cues.json; SOUNDS: 1/trr_films/sounds; VOICES: folders with KEY.wav

It mixes as src/film_sound.cpp plays: what goes round is a bed until the next of its family (the word before the first _) takes over in
300 ms; a new piece of music takes over in 400 ms, gain 0 stops it, or a sound that is played once, in 60; `silence` stops everything; a bed marked
`shot` ends with its shot unless the next one names it (cues of the kind `shot` say where one begins); while somebody speaks all of it steps back.
What is missing is named and left out.
"""
import hashlib
import json
import re
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np

SR = 44100


def load(path):
    with wave.open(str(path)) as w:
        n, c, width, rate = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
        a = w.readframes(n)
    if width != 2:
        raise ValueError(f'{path}: {width*8} bits')
    a = np.frombuffer(a, '<i2').reshape(-1, c).astype(np.float32)/32768
    a = np.repeat(a, 2, 1) if c == 1 else a[:, :2]
    if rate != SR:
        from scipy.signal import resample_poly
        a = resample_poly(a, SR, rate, axis=0).astype(np.float32)
    return a


def ramp(n, up):
    r = np.linspace(0, 1, max(n, 1), dtype=np.float32)
    return (r if up else 1-r)[:, None]


def place(at):
    """Metres from the eye (right, up, ahead) -> the two ears."""
    if not at:
        return np.array([1, 1], np.float32)
    d = max((at[0]**2+at[1]**2+at[2]**2)**.5, 1e-3)
    pan, far = at[0]/d*.7, 1/(1+max(d-2, 0)*.06)
    return np.array([((1-pan)/2)**.5, ((1+pan)/2)**.5], np.float32)*1.414*far


def words(path):
    """sounds.txt: NAME [loop [shot]] [vol .8] [sfx 20 [22 ..]]"""
    out = {}
    if path.exists():
        for line in path.read_text('utf8').splitlines():
            q = line.split('#')[0].split()
            if q:
                vol = float(q[q.index('vol')+1]) if 'vol' in q else 1.
                out[q[0]] = ('loop' in q, vol, 'sfx' in q, 'shot' in q)
    return out


def main(folder, sounds, out, *voices):
    folder, sounds = Path(folder), Path(sounds)
    film = json.loads((folder/'cues.json').read_text('utf8'))
    n = int(film['length']*SR/1000)+SR//2
    bed, talk = np.zeros((n, 2), np.float32), np.zeros((n, 2), np.float32)
    said = words(sounds/'sounds.txt')
    missing, takes = set(), {}
    for v in voices:
        for p in Path(v).rglob('*.wav'):
            if re.fullmatch('[0-9a-f]{16}', p.stem):
                takes.setdefault(p.stem, p)

    def add(track, a, at, gain):
        at = max(at, 0)
        a = a[:max(n-at, 0)]
        track[at:at+len(a)] += a*gain

    cues = sorted(film['cues'], key=lambda c: c['ms'])
    turn = {}
    shots = [c['ms'] for c in cues if c['kind'] == 'shot']
    for i, c in enumerate(cues):
        at = int(c['ms']*SR/1000)
        if c['kind'] == 'line':
            key = hashlib.sha256((c['name']+'|'+c['words']).encode()).digest()[:8]
            name = next((k for k in (key.hex(), key[::-1].hex()) if k in takes), None)
            if name:
                add(talk, load(takes[name]), at, c['gain'])
            else:
                missing.add('voice: '+c['words'])
            continue
        if c['kind'] == 'shot' or c['name'] == 'silence':
            continue
        files = [p for p in [sounds/(c['name']+'.wav')]+sorted(sounds.glob(c['name']+'_[0-9].wav')) if p.exists()]
        loop, vol, sfx, short = said.get(c['name'], (False, 1., False, False))
        hush = next((q['ms'] for q in cues[i+1:] if q['name'] == 'silence' and q['kind'] == 'sound'), None)
        if not files:
            missing.add(c['name']+(" (the player's own sample)" if sfx else ''))
            continue
        if c['gain'] <= 0:                                   # it only ends what is there: whoever plays looks for it below
            continue
        k = turn.get(c['name'], 0)
        turn[c['name']] = k+1
        a, gain = load(files[k % len(files)]), c['gain']*vol*place(c.get('at'))
        music = c['kind'] == 'music'
        if not (loop or music):
            stop = next((q['ms'] for q in cues[i+1:] if q['name'] == c['name'] and q['kind'] == 'sound' and q['gain'] <= 0), None)
            stop = min((q for q in (stop, hush) if q is not None), default=None)
            if stop is not None and int(stop*SR/1000) < at+len(a):
                m, over = max(int(stop*SR/1000)-at, 0), int(.06*SR)
                a = a[:m+over].copy()
                a[m:] *= ramp(len(a)-m, False)
            add(bed, a, at, gain)
            continue
        family = lambda q: 'music' if q['kind'] == 'music' else q['name'].split('_')[0]
        after = next((q for q in cues[i+1:] if family(q) == family(c) and (music or said.get(q['name'], (False,))[0]) and q['kind'] != 'shot'), None)
        end, over = (int(after['ms']*SR/1000) if after else n), int((.4 if music else .3)*SR)
        if music and after and after['gain'] <= 0:
            over = int(.06*SR)
        if hush is not None and int(hush*SR/1000) < end:
            end, over = int(hush*SR/1000), int(.06*SR)
        if short:                                            # until a shot begins that does not name it
            for a_, b_ in zip([q for q in shots if q > c['ms']], [q for q in shots if q > c['ms']][1:]+[1e12]):
                if not any(q['name'] == c['name'] and a_ <= q['ms'] < b_ for q in cues):
                    end = min(end, int(a_*SR/1000))
                    break
        long = max(end-at, 0)+over
        if loop:
            a = np.tile(a, (long//max(len(a), 1)+1, 1))
        a = a[:long].copy()
        if loop:
            a[:over] *= ramp(len(a[:over]), True)
        if len(a) == long:
            a[-over:] *= ramp(len(a[-over:]), False)
        add(bed, a, at, gain)
    # While somebody speaks the rest steps back, softly.
    if abs(talk).max() > 0:
        step = SR//100
        loud = np.sqrt((talk**2).mean(1)[:len(talk)//step*step].reshape(-1, step).mean(1))
        hold = np.zeros(len(loud), np.float32)
        level = 0.
        for i, v in enumerate(loud):
            level += ((v > .01)-level)*(.12 if v > .01 else .03)
            hold[i] = level
        bed *= (1-.5*np.interp(np.arange(n)/step, np.arange(len(hold)), hold))[:, None]
    mix = np.tanh((bed+talk)*.95)
    fade = SR//2
    mix[-fade:] *= ramp(fade, False)
    sound = folder/'sound.wav'
    with wave.open(str(sound), 'wb') as w:
        w.setnchannels(2), w.setsampwidth(2), w.setframerate(SR)
        w.writeframes((np.clip(mix, -1, 1)*32767).astype('<i2').tobytes())
    small = [] if film['high'] <= 1080 else ['-pix_fmt', 'yuv420p']
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-framerate', str(film['fps']), '-i', str(folder/'%05d.jpg'), '-i', str(sound), '-vf', 'crop=trunc(iw/2)*2:trunc(ih/2)*2',
                    '-c:v', 'libx264', '-crf', '19', '-preset', 'medium', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-b:a', '192k', '-shortest', '-movflags', '+faststart', *small, str(out)], check=True)
    print(f'{out}: {film["pictures"]} pictures, {film["pictures"]/film["fps"]:.1f} s, {Path(out).stat().st_size/1e6:.1f} MB; {len(cues)} cues, missing: {", ".join(sorted(missing)) or "nothing"}')


if __name__ == '__main__':
    main(*sys.argv[1:])
