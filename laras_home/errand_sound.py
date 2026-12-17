"""Short, locally synthesised sounds for the Westborough market and payphone."""
from pathlib import Path
import math
import sys
import wave

import numpy as np


def build(out):
    out.mkdir(exist_ok=True, parents=True)
    defs = ['[level]', 'level = 0']
    rate = 44100
    rng = np.random.default_rng(13056)
    t = np.arange(rate//2)/rate
    grain = rng.standard_normal(t.size)
    soft = np.convolve(grain, np.hanning(28)/8, 'same')

    def add(name, samples, volume):
        stem = 'errand_'+name
        with wave.open(str(out/(stem+'.wav')), 'wb') as f:
            f.setparams((1, 2, rate, 0, 'NONE', ''))
            s = samples/np.max(np.abs(samples))
            f.writeframes(np.rint(s*26500).astype('<i2').tobytes())
        defs.extend(['', f'[sound {stem}]', f'volume = {volume}', 'bus = sfx', f'file = {stem}.wav'])

    def pulse(delay, decay):
        u = np.maximum(0, t-delay)
        return np.minimum(1, u*1700)*np.exp(-u/decay)

    def ring(hz):
        return np.sin(math.tau*hz*t)

    # UK double ring on a brass bell, with a short metallic decay.
    q = np.arange(int(rate*1.32))/rate
    bell = np.zeros_like(q)
    for onset in (0, .60):
        for strike in range(8):
            age = q-onset-strike*.048
            envelope = np.exp(-13*np.maximum(0,age))*(age>=0)
            hz = 868 if strike%2 else 1094
            for partial, gain in [(1,1.),(1.54,.30),(2.06,.26),(3.22,.12)]:
                bell += gain*envelope*np.sin(math.tau*hz*partial*age)
    with wave.open(str(out/'manor_ring.wav'), 'wb') as f:
        f.setparams((1,2,rate,0,'NONE',''))
        f.writeframes(np.rint(bell/np.max(np.abs(bell))*20200).astype('<i2').tobytes())
    defs.extend(['','[sound manor_ring]','volume = 33','bus = sfx','file = manor_ring.wav'])

    coin = 0
    for delay, gain, hz in [(0, .55, 2412), (.041, 1., 2940), (.112, .23, 2412)]:
        coin += gain*(.3*grain*pulse(delay, .006) + pulse(delay, .041)*(
            .53*ring(hz)+.28*ring(hz*1.63)+.14*ring(hz*2.11)))
    add('change', coin, 32)
    snap = .43*soft*pulse(.004, .12)
    for delay in sorted(rng.uniform(.015, .225, 36)):
        snap += (grain*.39+soft)*pulse(delay, rng.uniform(.002, .016))*((.26-delay)*4)
    add('bite', snap, 28)
    latch = (soft+grain*.19+.55*ring(587)+.31*ring(926))*pulse(.002, .014)
    add('lift', latch*.76+np.roll(latch, 2180), 30)
    add('hook', latch+np.roll(latch, 1320)*.56+(ring(227)+soft)*pulse(.011, .047), 37)
    for n, (row, col) in enumerate([(1,0), (0,1), (2,2), (1,1), (0,0), (0,2), (2,1)]):
        beep = ring([697,770,852][row])+ring([1209,1336,1477][col])
        beep *= np.clip(np.minimum(t, .091-t)*160, 0, 1)
        pad = (soft+.3*grain)*(pulse(0, .007)+.6*pulse(.095, .006))
        add('key'+str(n), (.21*beep+pad)[:rate//6], 19)
    (out/'errands.sound').write_text('\n'.join(defs)+'\n', encoding='utf8', newline='')


if __name__ == '__main__':
    build(Path(sys.argv[1]))
