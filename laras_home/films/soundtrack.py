"""What a film sounds like from beginning to end, without its picture:  python -B soundtrack.py NAME.film SOUNDS OUT.wav [callum|geoffrey|none] [short] [night] [fog] [the version's own word ...]

Reads the script's `sound` and `music` lines and plays the files of SOUNDS by the rules of src/film_sound.h: a blow rings on over the cut,
a bed goes on until another of its family comes, a new piece of music takes over. Spoken lines are not in it, and shots have the length
the script gives them. Prints what plays when, how loud it is, and which names have no file.
"""
import re
import sys
import wave
from pathlib import Path

import numpy as np

from foley import SR, env, heard, load


def fits(words, who, version):
    for w in re.split(r'\s*&\s*|\s*\|\s*', words):
        no, w = w.startswith('!'), w.lstrip('!').strip()
        if w.startswith('companion'):
            ok = who in w.split()[1].split('|')
        elif w.startswith('version'):
            ok = w.split()[1] in version.split('+')
        elif w in ('night', 'fog'):
            ok = w in version.split('+')
        elif w in ('first', 'again'):
            ok = (w == 'again') == (('short' in version))
        else:
            ok = True
        if ok == no:
            return False
    return True


def shots(text, who, version):
    """[(number, ms, [(kind, name, at, gain)])], the first variant that fits of each number."""
    out, now, skip, taken = [], None, [], set()
    for l in text.splitlines():
        l = l.split('#')[0].strip()
        w = l.split()
        if not w:
            continue
        if w[0] == 'shot':
            now, skip = dict(n=int(w[1]), ms=int(w[2]), cues=[], ok=True, kept='short' not in version), []
            out.append(now)
        elif now is None:
            continue
        elif w[0] == 'when':
            now['ok'] = all(fits(q, who, version) for q in l[4:].split('|') if q.strip())
            now['kept'] = 'short' not in version or 'again' in l or 'version short' in l
        elif w[0] == 'if':
            skip.append(not fits(l[2:].strip(), who, version))
        elif w[0] == 'else' and skip:
            skip[-1] = not skip[-1]
        elif w[0] == 'end' and skip:
            skip.pop()
        elif w[0] in ('sound', 'music') and not any(skip):
            n = [float(q) for q in w[2:4] if re.fullmatch(r'-?[\d.]+', q)]+[0., 1.]
            now['cues'].append((w[0], w[1], n[0], n[1] if len([q for q in w[2:4] if re.fullmatch(r'-?[\d.]+', q)]) > 1 else 1.))
    good = []
    for s in out:
        if s['ok'] and s['kept'] and s['n'] not in taken:
            taken.add(s['n'])
            good.append(s)
    return good


def main(film, sounds, path, who='callum', version='full'):
    sounds, listed, short, r = Path(sounds), {}, set(), np.random.default_rng(7)
    for l in (sounds/'sounds.txt').read_text('utf8').splitlines() if (sounds/'sounds.txt').exists() else []:
        w = l.split('#')[0].split()
        if w:
            listed[w[0]] = ('loop' in w, float(w[w.index('vol')+1]) if 'vol' in w else 1.)
            if 'shot' in w:
                short.add(w[0])
    list_ = shots(Path(film).read_text('utf8'), who, version)
    total = sum(s['ms'] for s in list_)/1000+4
    mix, t, missing = np.zeros((int(total*SR), 2)), 0., set()
    beds, music = {}, None

    def lay(name, start, stop, gain, up, down, loop):
        x = load(name)
        i, n = int(start*SR), int((min(stop, total)-start)*SR)
        if loop and len(x) < n:
            x = np.tile(x, (n//len(x)+1, 1))
        y = x[:n]*gain
        t_ = np.arange(len(y))/SR
        e = np.minimum(1, t_/up) if up else np.ones(len(y))
        if stop < total and len(x) > n-1:
            e = e*np.clip((n/SR-t_)/down, 0, 1)
        mix[i:i+len(y)] += y*e[:, None]
    stops, a = [], 0.                                        # gain 0 also ends what is played once
    for s in list_:
        stops += [(a+c[2]/1000, c[1]) for c in s['cues'] if c[0] == 'sound' and (c[3] <= 0 or c[1] == 'silence')]
        a += s['ms']/1000
    for s in list_:
        print(f"{t:6.2f}  shot {s['n']}  "+', '.join(f"{'*' if c[0] == 'music' else ''}{c[1]} +{c[2]/1000:.2f}" for c in s['cues']))
        for family, old in list(beds.items()):               # a bed of a single shot ends with it, unless this one names it again
            if old[0] in short and not any(c[1] == old[0] for c in s['cues']):
                lay(old[1], old[2], t+.3, old[4], .3, .3, True)
                del beds[family]
        for kind, name, at, gain in sorted(s['cues'], key=lambda c: c[2]):
            files = [p for p in [sounds/(name+'.wav')]+[sounds/f'{name}_{k}.wav' for k in range(1, 13)] if p.exists()]
            loop, vol = listed.get(name, (False, 1.))
            a = t+at/1000
            if name == 'silence':
                for old in beds.values():
                    lay(old[1], old[2], a+.06, old[4], .3, .06, True)
                beds.clear()
                if music:
                    lay(music[0], music[1], a+.06, music[2], 0, .06, False)
                music = None
                continue
            if kind == 'sound' and (loop or name.startswith('wind_')):
                old = beds.pop(name.split('_')[0], None)
                if old and old[0] == name and old[3] == gain:
                    beds[name.split('_')[0]] = old
                    continue
                if old:
                    lay(old[1], old[2], a+.3, old[4], .3, .3, True)
                if gain > 0 and files:
                    beds[name.split('_')[0]] = (name, files[0], a, gain, gain*vol)
            elif kind == 'music':
                if music:
                    lay(music[0], music[1], a+.4, music[2], 0, .4, False)
                music = (files[0], a, gain*vol) if files else None
            elif files and gain > 0:
                lay(files[int(r.integers(len(files)))], a, min([q for q, n in stops if n in (name, 'silence') and q >= a] or [total]), gain*vol, 0, .06, False)
            if not files and name not in missing:
                missing.add(name)
        t += s['ms']/1000
    for old in beds.values():
        lay(old[1], old[2], t, old[4], .3, 1., True)
    if music:
        lay(music[0], music[1], total, music[2], 0, .4, False)
    e = 20*np.log10(env(heard(mix), 1.))
    print(f'{t:.1f} s; second by second, dB: '+' '.join(f'{v:.0f}' for v in e))
    print('no file yet:', ', '.join(sorted(missing)) or 'none')
    p = np.abs(mix).max()
    print(f'peak {p:.2f}'+(' (the player rounds that off)' if p > .7 else ''))
    big = np.abs(mix) > .7
    mix[big] = np.sign(mix[big])*(.7+.3*np.tanh((np.abs(mix[big])-.7)/.3))
    with wave.open(path, 'wb') as w:
        w.setnchannels(2), w.setsampwidth(2), w.setframerate(SR)
        w.writeframes((mix*32767).astype('<i2').tobytes())


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2], sys.argv[3], *(sys.argv[4:5] or ['callum']), '+'.join(sys.argv[5:]) or 'full')
