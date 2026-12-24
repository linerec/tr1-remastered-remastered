"""Foley for the opening reel: recorded-sounding local takes placed on the picture.

Every sound is one take per name in SOUNDS, generated locally from its prompt
(Stable Audio, a separate worker outside this checkout) and supplied to
cinema.py with --foley. Without a folder, or without a take, the reel simply
has no foley there. Nothing is synthesized: the old numpy placeholders read as
toys and were removed.

Takes are mono or stereo PCM at 44100 Hz. Each is normalized to its peak and
placed at a level in dBFS of that peak.
"""
import json
import wave
from pathlib import Path

import numpy as np

# The folder of takes for this build (cinema.py sets it from --foley).
TAKES = None

# name: (prompt, seconds generated, kind). A 'hit' is trimmed to its onset;
# a 'bed' plays from its start and is faded in and out where it is placed.
SOUNDS = {
    'glass_rain': ('Gentle rain pattering on a single-glazed window pane, heard close from inside a quiet '
                   'study, soft drops tapping and trickling on glass, no thunder, no music', 16., 'bed'),
    'pen': ('Fountain pen writing on writing paper on a wooden desk, close, a few short words with '
            'small pauses, quiet room, no voices, no music', 16., 'bed'),
    'creak': ('An old leather armchair creaks once as a woman settles into it, indoors, close', 2., 'hit'),
    'drip': ('A single drop of water falls from the ceiling into a half-full metal bucket, one plink, '
             'quiet room', 2., 'hit'),
    'paper_lift': ('A paper cheque is picked up off a wooden table, a short light paper rustle, close', 1.5, 'hit'),
    'paper_flick': ('A finger flicks a stiff slip of paper, one crisp paper snap, close', 1.5, 'hit'),
    'paper_land': ('A small slip of paper is tossed onto a wooden table and lands with a soft slap', 1.5, 'hit'),
    'lid': ('A laptop lid is closed firmly, soft plastic thump with a small latch click, close, quiet room',
            1.5, 'hit'),
    'thunder': ('Distant rolling thunder over open countryside heard from indoors through a window, '
                'low rumble swelling and fading, steady rain, no music', 12., 'bed'),
    # Footsteps. w: Lara in boots, m: Larson in heavy shoes. Four of each.
    **{f'step_{floor}_{who}{k}': (p, 1., 'hit')
       for floor, who, p in [
           ('wood', 'w', "A single footstep, a woman's leather boot heel on old wooden pub floorboards, close, dry"),
           ('wood', 'm', "A single heavy footstep, a man's leather shoe on old wooden floorboards, close"),
           ('rug', 'w', "A single soft footstep, a woman's boot on a thick carpet rug, muffled, close"),
           ('rug', 'm', "A single soft heavy footstep, a man's shoe on a thick carpet rug, muffled, close"),
           ('wet', 'w', "A single footstep, a woman's boot on wet stone pavement, a small splash, no rain, no background"),
           ('wet', 'm', "A single heavy footstep, a man's shoe on wet stone pavement, a small splash, no rain, no background")]
       for k in range(4)},
}

# shot: (name, start in seconds (negative: from the end), dBFS, fade in, fade out, length or None)
EVENTS = {
    4: [('glass_rain', 1.0, -19., 6.5, 1.4, None)],
    10: [('pen', 0.6, -22., .3, .6, .5)],          # a length below 1 is a fraction of the shot
    19: [('creak', 4.85, -16., 0, .08, None)],      # the drop at 5.65 s is the cafe's own (cinema.inl, house_tick)
    23: [('paper_lift', 1.08, -22., 0, .05, None), ('paper_flick', 5.6, -15., 0, .05, None),
         ('paper_land', 6.06, -16., 0, .05, None)],
    32: [('lid', 'close', -13., 0, .05, None)],
    37: [('thunder', 0., -11., .9, 1.2, None)],
}
WALKS = {14: 'wet', 16: 'wood', 18: 'wood', 19: 'wood', 36: 'wood', 40: 'wood', 41: 'rug', 43: 'wet', 44: 'wet', 45: 'wet', 46: 'wet', 47: 'wet', 48: 'wet'}   # the cafe has tiles, no rug


def load(name, rate):
    """The take as a mono float array normalized to peak 1, or None."""
    if TAKES is None:
        return None
    path = Path(TAKES) / (name + '.wav')
    if not path.is_file():
        return None
    with wave.open(str(path), 'rb') as w:
        if w.getframerate() != rate or w.getsampwidth() != 2 or w.getnchannels() not in (1, 2):
            raise ValueError(f'{path.name} needs PCM16 at {rate} Hz')
        x = np.frombuffer(w.readframes(w.getnframes()), '<i2').reshape(-1, w.getnchannels()).mean(1) / 32768.
    peak = float(np.abs(x).max()) if x.size else 0.
    if not np.isfinite(x).all() or peak < 1e-4:
        raise ValueError(f'Unusable foley take {path.name}')
    return x / peak


def place(out, start, take, rate, db, fade_in=0., fade_out=0., length=None):
    take = take * 10 ** (db / 20)
    if length is not None:
        take = take[:max(1, round(length * rate))].copy()
    else:
        take = take.copy()
    a = min(take.size, round(fade_in * rate))
    if a > 1:
        take[:a] *= np.linspace(0., 1., a)
    i = round(start * rate)
    if i < 0:
        take = take[-i:]
        i = 0
    n = min(take.size, out.size - i)
    if n <= 0:
        return
    take = take[:n]
    b = min(n, round(fade_out * rate))
    if b > 1:
        take[-b:] *= np.linspace(1., 0., b)
    tiny = min(n, 32)
    take[:tiny] *= np.linspace(0., 1., tiny)
    out[i:i + n] += take


def her_steps(path, seconds, push=False):
    """When Lara's heels come down (stroll in quest.h, lara_walk.h): the right one 260, the left one 565 units into her loop
    of 610.4; out of a stand first the right one after 158, coming to rest the left one beside the other after 440."""
    clips = json.loads((Path(__file__).resolve().parent / 'motions/lara_walk.json').read_text('utf8'))['clips']
    entry = clips['push' if push else 'walk_in']                        # with both hands through a door: four heels on the way
    loop, start, stop, into = 610.4, entry['way'], clips['walk_out']['way'], entry['into']
    heels = (103., 330., 585., 866.) if push else (158.,)
    k = 1
    while k < len(path):
        a, e, units = path[k - 1], k, 0.
        while e < len(path):
            span = seconds * (path[e][0] - path[e - 1][0])
            length = 1024. * np.hypot(path[e][1] - path[e - 1][1], path[e][2] - path[e - 1][2])
            if span <= 0 or length <= 180. * span:
                break
            units, e = units + length, e + 1
        if e == k:
            k += 1
            continue
        t0, t1 = seconds * a[0], seconds * path[e - 1][0]
        rise, rest = a[0] > 0, path[e - 1][0] < 1
        begin, end = start[-1] if rise else 0., stop[-1] if rest else 0.
        turns, first = max(units - begin - end, 0.) / loop, into / 432 if rise else 0.
        if rise and rest:
            part = ((36 - into + 432) % 432) / 432
            turns = max(0., np.floor(turns - part + .5)) + part
        elif rest:
            first = 36 / 432 - turns
        t_in, t_loop, t_out = (len(start) - 1) / 120 * rise, turns * 1.2, (len(stop) - 1) / 120 * rest
        pace = (t1 - t0) / (t_in + t_loop + t_out)
        if pace < .5:
            k = e
            continue
        if rise:
            for heel in heels:
                yield t0 + pace * np.searchsorted(start, heel) / 120
        for n in range(int(np.floor(first)) - 1, int(np.ceil(first + turns)) + 1):
            for heel in (260. / loop, 565. / loop):
                if first <= n + heel < first + turns:
                    yield t0 + pace * (t_in + (n + heel - first) * 1.2)
        if rest:
            for heel in (212., 440.):
                yield t0 + pace * (t_in + t_loop + np.searchsorted(stop, heel) / 120)
        k = e


def heel_strikes(path, seconds):
    """Match stride_frame and the two foot plants in the host's 30-frame stride."""
    distance = 0.
    next_heel = 165.
    for a, b in zip(path, path[1:]):
        span = seconds * (b[0] - a[0])
        length = 1024. * np.hypot(b[1] - a[1], b[2] - a[2])
        if span <= 0 or length <= 180. * span:
            continue
        while next_heel <= distance + length:
            yield seconds * a[0] + span * (next_heel - distance) / length
            next_heel += 330.
        distance += length


def inn_steps(signal, shot, seconds, rate):
    """Render the walkers separately so either mark can change with the edit."""
    floor = WALKS.get(shot.slate)
    if not floor:
        return
    for host, path in enumerate((shot.path, shot.peer)):
        who = 'm' if host else 'w'
        takes = [t for t in (load(f'step_{floor}_{who}{k}', rate) for k in range(4)) if t is not None]
        if not takes:
            continue
        rng = np.random.default_rng(100 * shot.slate + host)
        level = {'wood': -15., 'rug': -21., 'wet': -16.}[floor] + (2. if host else 0.)
        last = -1
        for step, when in enumerate(heel_strikes(path, seconds) if host else her_steps(path, seconds, bool(shot.push))):
            k = int(rng.integers(len(takes)))
            if k == last and len(takes) > 1:
                k = (k + 1) % len(takes)
            last = k
            place(signal, when, takes[k], rate, level + rng.uniform(-1.5, 1.) - (1. if step % 2 else 0.),
                  fade_out=.04, length=.45)


def foley(shot, seconds, rate=44100):
    """Mono foley for a shot, length round(seconds * rate), peak <= 0.45."""
    n = max(0, round(float(seconds) * rate))
    out = np.zeros(n)
    try:
        slate = int(shot)
    except (TypeError, ValueError):
        return out
    for name, start, db, fade_in, fade_out, length in EVENTS.get(slate, ()):
        take = load(name, rate)
        if take is None:
            continue
        if start == 'close':   # the lid comes down just before the cut
            start = min(.82 * seconds, max(.22 * seconds, seconds - .65))
        elif start < 0:
            start += seconds
        if length is not None and length < 1:
            length *= seconds
        place(out, start, take, rate, db, fade_in, fade_out, length)
    peak = float(np.abs(out).max()) if n else 0.
    if peak > .45:
        out *= .45 / peak
    return out
