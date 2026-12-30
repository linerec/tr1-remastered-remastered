"""run.py fit_joy_snd NONE OUT BANK. BANK contains name_01.wav ... and sits by NAMES.md."""
from pathlib import Path
import os
import sys
import wave

import numpy as np
from scipy import ndimage, signal

from sound_fit_deep import encode, save
from sound_kit import GROUP

RATE = 48000
MS = RATE // 1000


def read(path):
    with wave.open(str(path), 'rb') as f:
        if (f.getnchannels(), f.getsampwidth(), f.getframerate()) != (1, 2, RATE):
            raise ValueError(f'{path}: expected mono PCM16 at 48000')
        x = np.frombuffer(f.readframes(f.getnframes()), '<i2').astype(float) / 32768
    if len(x) < 10*MS or np.ptp(x) < .0001:
        raise ValueError(f'{path}: missing sound')
    # Remove rumble without putting a ripple before a strike.
    return signal.sosfilt(signal.butter(2, 28, 'highpass', fs=RATE, output='sos'), x)


def strike(x):
    # Find the leading edge in half milliseconds. Keep a millisecond for
    # the mixer to open its envelope before the blow.
    hop = MS//2
    power = np.mean(x[:len(x)//hop*hop].reshape(-1, hop)**2, axis=1)
    i = np.flatnonzero(power >= .012*power.max())[0]
    # A long roll can begin with a faint rustle. Put the audible part
    # of the first transient at the cue, even for a very high crest factor.
    edge = i*hop
    front = abs(x[edge:edge+60*MS])
    edge += np.argmax(front >= .16*front.max())
    x = np.pad(x[max(0, edge-MS):], (max(0, MS-edge), 0))
    x[:MS] *= np.linspace(0, 1, MS)
    n = min(len(x)//4, 18*MS)
    x[-n:] *= np.linspace(1, 0, n)**2
    # Peak six millisecond energy in the first sixty.
    return x, attack_level(x)


def attack_level(x):
    e = np.cumsum(np.r_[0., x[:60*MS]**2])
    width = min(len(x), 6*MS)
    return np.sqrt((e[width:]-e[:-width]).max()/width)


def level_take(x, level, bed):
    target = .075 if bed else .16
    y = x*(target/level)
    # A stray click in one slide must not turn down all the slides. Dip
    # just around oversized peaks, keeping the shape of each wave intact.
    if abs(y).max() > 1.25:
        mode = 'wrap' if bed else 'nearest'
        peak = ndimage.maximum_filter1d(abs(y), 8*MS, mode=mode)
        gain = 1.25/np.maximum(peak, 1.25)
        y *= ndimage.uniform_filter1d(gain, 6*MS, mode=mode)
        measured = np.sqrt(np.mean(y*y)) if bed else attack_level(y)
        y *= target/measured
    return y


def loop(x):
    # Match the wave and the energy on the two sides. Avoid any fades at
    # the very ends of a recording. Search sample by sample for the phase.
    n = min(120*MS, len(x)//5)
    if n < 80*MS:
        raise ValueError('loop shorter than .4 seconds')
    room = min((len(x)-3*n)//2, 550*MS)
    best = -np.inf
    tail = x[-n-room:-room//4] if room else x[-n:]
    e = np.cumsum(np.r_[0., tail**2])
    b = e[n:]-e[:-n]
    target = n*np.mean(x**2)
    for a in np.linspace(room//4, room, 9, dtype=int):
        start = x[a:a+n]
        power = start@start
        corr = signal.correlate(tail, start, 'valid', method='fft')
        score = (2*corr - .6*abs(b-power) - .25*abs(b+power-2*target))/(b+power+1.e-18)
        i = score.argmax()
        if score[i] > best:
            best, left, right = score[i], a, len(x)-n-room+i
    t = np.linspace(0, np.pi/2, n)
    join = x[right:right+n]*np.cos(t) + x[left:left+n]*np.sin(t)
    y = np.r_[x[left+n:right], join]
    return y, np.sqrt(np.mean(y*y))


def pack(source, dest):
    listing = source.parent/'NAMES.md'
    if not listing.exists():
        listing = Path(__file__).resolve().parents[3]/'job_joy_snd/NAMES.md'
    groups = {}
    for line in listing.read_text(encoding='utf-8-sig').splitlines():
        row = [s.strip() for s in line.split('|')]
        if len(row) != 5 or row[3] not in ('one', 'loop'):
            continue
        name, count, _, kind, _ = row
        if name in groups or len(name.encode('ascii')) >= 24:
            raise ValueError(name)
        bed = kind == 'loop'
        g = np.zeros((), GROUP)
        g['name'], g['flags'] = name.encode(), int(bed)
        g['level'], g['near'], g['reach'], g['bend'] = 1, 5, 75, .03
        cuts = []
        for i in range(1, int(count)+1):
            path = source/f'{name}_{i:02}.wav'
            x, level = (loop if bed else strike)(read(path))
            if not level > 1.e-8:
                raise ValueError(f'{path}: silent')
            cuts.append(level_take(x, level, bed))
        # Preserve relative levels even for a group with a very sharp peak.
        gain = min(1., 1.65/max(abs(y).max() for y in cuts))
        groups[name] = g, [y*gain for y in cuts]
    if len(groups) != 55:
        raise ValueError(f'{listing}: expected 55 groups, got {len(groups)}')

    # Keep the blows in PCM at full bandwidth. Only compress if needed.
    size = 32 + sum(56+sum(32+2*len(x) for x in xs) for _, xs in groups.values())
    # Keep an integral number of periods at a slightly lower sample rate
    # when the full-rate pack is just over budget. Resample across the seam.
    total = sum(len(x) for g, xs in groups.values() if g['flags'] for x in xs)
    if size >= 24000000 and total:
        for rate in (44100, 40000, 36000, 32000):
            if size-2*total*(1-rate/RATE) < 23999000:
                for name, (g, xs) in groups.items():
                    if g['flags']:
                        groups[name] = g, [signal.resample(x, round(len(x)*rate/RATE)) for x in xs]
                size = 32 + sum(56+sum(32+2*len(x) for x in xs) for _, xs in groups.values())
                break
        else:
            rate = RATE
    else:
        rate = RATE
    for loops in (True, False):
        compress = size >= 24000000
        for name, (g, xs) in groups.items():
            if bool(g['flags']) != loops:
                continue
            rows = []
            for y in xs:
                if loops:
                    # Put the file boundary at a quiet crossing of the finished loop.
                    y = np.roll(y, -int(np.argmin(abs(y[:-1])+abs(y[1:]))))
                row, data = encode(y, rate if loops else RATE, ima=compress)
                size += len(data)-2*len(y)
                rows.append((row, data))
            groups[name] = g, rows
    frames = sum(int(row['frames']) for _, rows in groups.values() for row, _ in rows)
    if size >= 24000000 or frames > 24000000:
        raise ValueError('takes too long for joy.snd')
    temp = dest/'joy.snd.new'
    save(temp, groups)
    os.replace(temp, dest/'joy.snd')


if __name__ == '__main__':
    pack(Path(sys.argv[3]), Path(sys.argv[2]))
