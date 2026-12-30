"""run.py fit_fight OLD NEW [job_f_sound [job_shot]]. A separate one-shot pack, no changes to city.snd."""
from pathlib import Path
import re
import sys
import wave
import numpy as np
from sound_fit_deep import encode, save
import sound_kit as kit


def take(path):
    with wave.open(str(path), 'rb') as f:
        assert (f.getnchannels(), f.getsampwidth(), f.getframerate()) == (1, 2, 48000), path
        return np.frombuffer(f.readframes(f.getnframes()), dtype='<i2').astype(float) / 32768


def pack(source, dest, fresh=None):
    groups = {}

    def add(name, takes):
        assert len(name.encode()) < 24 and name not in groups, name
        g = np.zeros((), kit.GROUP)
        g['name'] = name.encode()
        loud = name.startswith(('gun_', 'tail_', 'far_'))
        g['level'], g['near'], g['reach'], g['bend'] = 1, 12 if loud else 5, 400 if loud else 75, .024
        groups[name] = g, [encode(x, 48000) for x in takes]

    listing = (source/'NAMES.md').read_text(encoding='utf8')
    for name, n in re.findall(r'^\| `(\w+)` \| (\d+) ', listing, re.M):
        add(name.replace('service_pistol', 'service'),
            (take(source/'out'/f'{name}_{i:02}.wav') for i in range(1, int(n)+1)))
    # BANG. Overlay only complete sets. Keep the old mechanisms and impacts.
    if fresh:
        for path in sorted((fresh/'out').glob('*_01.wav')):
            stem = path.stem[:-3]
            name = stem.replace('service_pistol', 'service')
            if not name.startswith(('gun_', 'tail_', 'far_shot_', 'echo_', 'reload_pump')):
                continue
            takes = sorted(path.parent.glob(stem+'_[0-9][0-9].wav'))
            if len(takes) >= 4:
                groups.pop(name, None)
                add(name, map(take, takes))
    # A dry click and its heavier, lower answer cut from the same mechanism.
    x = take(source/'out/gun_magnum_mech_01.wav')
    start = max(0, abs(x).argmax()-115)
    x = x[start:start+1200].copy()
    x *= np.minimum(1, np.arange(x.size)/24)*np.linspace(1, 0, x.size)**1.4
    add('fg_hit', [x])
    low = np.interp(np.arange(2*len(x))*.5, np.arange(len(x)), x)
    add('fg_kill', [low + np.pad(.38*x, (0, len(x)))])
    assert len(groups) >= 77 and all(groups[k][1] for k in groups)
    dest.mkdir(parents=True, exist_ok=True)
    save(dest/'fight.snd', groups)
    print(len(groups), 'groups', sum(len(v) for _, v in groups.values()), 'clips')


if __name__ == '__main__':
    pack(Path(sys.argv[3]) if len(sys.argv)>3 else Path(__file__).resolve().parents[3]/'job_f_sound',
         Path(sys.argv[2]), Path(sys.argv[4]) if len(sys.argv)>4 else None)
