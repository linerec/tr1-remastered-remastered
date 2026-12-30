"""Append the platform sounds. Usage: deep_breath.py OLD.snd NEW.snd LISTEN_DIR"""
from pathlib import Path
import struct
import sys
import numpy as np
from PIL import Image, ImageDraw
from scipy.signal import welch
import sound_kit as k


def make(r, kind, seconds, sr):
    n = round(sr*seconds)
    t = np.arange(n)/sr

    def band(hz, width):
        y = k.shape(r.normal(size=n), sr, lambda f: k.hump(f, hz, width))
        return y/(y.std()+1.e-12)

    def slow(hz):
        return np.tanh(k.drift(r, n, sr, hz))

    def ring(hz, life, at=0, start=.0007):
        u = np.maximum(t-at, 0)
        return np.sin(k.TAU*hz*u)*np.exp(-u/life)*(1-np.exp(-u/start))

    if kind == 'rail':
        # Two continuous welded rails, tuned a little apart. Everything,
        # including the slow change of pressure, wraps at the same sample.
        x = .23*band(2140, .32)
        for f, level in ((1163, .37), (1167, .31), (1811, .69), (1812, .45),
                         (2797, .21), (3823, .11)):
            x += level*(1+.61*slow(.51))*np.sin(k.TAU*f*t+1.4*slow(1.2))
        return x
    if kind == 'wind':
        return ((1+.36*slow(.75))*band(217, .94)+.63*(1+.45*slow(1.2))*band(826, .52)
                + .19*(1+.82*slow(3.4))*band(2580, .59))
    if kind == 'rumble':
        return (band(47, .32)+.66*band(68, .19))*(1+.21*slow(.9))+.29*band(135, .31)
    if kind == 'horn':
        # Stagger the two reeds. Air first, then pitch locks, then pressure falls.
        x = .075*band(1610, .91)*np.exp(-3*t)
        for f, delay in ((344, 0), (429.4, .021)):
            u = t-delay
            env = np.clip(u/.045, 0, 1)*np.clip((1.07-u)/.106, 0, 1)
            phase = k.TAU*np.cumsum(f*(1-.086*(1-env)**2+.0018*slow(12)))/sr
            for j, level in enumerate((1, .64, .4, .29, .38, .21, .12, .07), 1):
                x += level*env*np.sin(j*phase)
        x = np.tanh(.68*x)
    elif kind == 'brake':
        speed = np.maximum(0, 1-t/2.71)
        pressure = np.clip(t*6, 0, 1)*np.clip(8*speed, 0, 1)
        x = pressure*(.37*band(1900, .71)+.46*band(390, .92))
        for f, gain in ((735, .59), (1411, .77), (2146, .46), (3126, .29), (3920, .18)):
            phase = k.TAU*np.cumsum(f*(.91+.09*np.sqrt(speed)+.006*slow(17)))/sr
            x += gain*pressure*np.sin(phase)*(1+.75*slow(5.6))*(1+.22*np.sin(41*t-6*t*t))
    elif kind == 'spark':
        x = np.zeros(n)
        for at, amp in ((0, 1), (.012, .61), (.036, .85), (.052, .29)):
            x += amp*(band(4800, .74)*np.exp(-np.abs(t-at)*454)+.56*ring(2567, .023, at))
    else:
        # A coupler striking its stops. No vocal or bodily detail.
        x = band(98, .77)*np.exp(-t*9)+.57*band(1470, 1.08)*np.exp(-t*42)
        for f, life, amp in ((56, .23, 2), (147, .34, .69), (419, .26, .52), (789, .16, .48)):
            x += amp*(ring(f, life)+.44*ring(f*1.072, life*.7, .083))
    for at, level in ((.023, .23), (.079, -.19), (.127, .14), (.232, .08)):
        d = round(at*sr)
        x[d:] += level*x[:-d]
    return x


def listen(folder, name, x, sr, ref, bank):
    # Compare against the nearest existing sound in the supplied bank.
    row, raw = bank[ref][0]
    y = (k.unima(np.frombuffer(raw, np.uint8), int(row['frames']), k.STEP, k.TURN)
         if row['coding'] else np.frombuffer(raw, '<i2')).astype(float)
    page = Image.new('RGB', (960, 300), '#131b24')
    d = ImageDraw.Draw(page)
    def pos(f):
        return 34+np.log2(f/20)*101
    for hz in (20, 50, 100, 200, 500, 1000, 2000, 5000, 10000):
        u = pos(hz)
        d.line((u, 44, u, 264), '#34404b')
        d.text((u-9, 272), str(hz), '#e2e7ed')
    for i in range(5):
        d.text((4, 40+52*i), str(-15*i), '#e2e7ed')
        d.line((35, 45+i*52, 944, 45+i*52), '#34404b')
    for j, (key, a, rate, col) in enumerate(((ref, y, int(row['rate']), '#78bde8'), (name, x, sr, '#f4bb64'))):
        k.wav(folder/(key+'.wav'), a*.85/max(abs(a)), rate)
        f, p = welch(a, rate, nperseg=min(4096, len(a)))
        db = np.maximum(-62, 10*np.log10(1.e-12+p/max(p)))
        d.line([(pos(hz), 45-v*52/15) for hz, v in zip(f, db) if 20 <= hz <= 10000], col, 2)
        d.text((38+174*j, 14), key, col)
    d.text((540, 14), 'Power relative to each peak (dB)   /   Frequency (Hz)', '#e2e7ed')
    page.save(folder/(name+'.png'))


def bake(src, dest, folder):
    bank = k.ready(src)
    folder.mkdir(parents=True, exist_ok=True)
    made = {}
    for kind, seconds, level, ref in (
            ('rail', 7, -3, 'ud_joint'), ('wind', 9, -2, 'ud_rush'), ('rumble', 8, -5, 'ud_wheels'),
            ('horn', 1.68, 1, 'ud_motor'), ('brake', 3.28, -1, 'air_brake'),
            ('spark', .45, -2, 'kc_spark'), ('hit', 1.65, 2, 'slam_train')):
        loop = seconds >= 7
        name = 'ub_'+kind
        assert name not in bank
        sr = 16000 if loop else 24000
        k.sound(name, 1, level, 36 if kind in ('horn', 'brake') else 8, 96, 0, sr,
                loop=loop, tone=loop, fine=True)(lambda r, i: (make(r, kind, seconds, sr), sr))
        made[name] = k.make(name)
        x, sr = made[name][0]
        listen(folder, name, x, sr, ref, bank)
        print(name, len(x)/sr, 's', 'seam %.2f' % k.seam(x) if loop else '')
    # Append without changing an earlier clip number, level or encoded sample.
    new = folder/'ub.snd'
    k.pack(new, made)
    groups, clips, data = [], [], []
    for path in (src, new):
        b = path.read_bytes()
        ng, nc = struct.unpack_from('<2I', b, 8)
        g = np.frombuffer(b, k.GROUP, ng, 32).copy()
        g['first'] += len(clips)
        groups.extend(g)
        for c in np.frombuffer(b, k.CLIP, nc, 32+ng*k.GROUP.itemsize):
            start = int(c['at'])
            clips.append(c.copy())
            data.append(b[start:start+int(c['bytes'])])
    size = 32+len(groups)*56+len(clips)*32
    for c, raw in zip(clips, data):
        c['at'] = (size+15) & ~15
        size = int(c['at'])+len(raw)
    with dest.open('wb') as f:
        f.write(struct.pack('<8s6I', b'TRCSND01', len(groups), len(clips), 0, 0, 0, 0))
        f.write(np.array(groups, k.GROUP).tobytes()+np.array(clips, k.CLIP).tobytes())
        for c, raw in zip(clips, data):
            f.write(bytes(int(c['at'])-f.tell())+raw)
    print(len(groups), 'groups', len(clips), 'clips', size, 'bytes')


if __name__ == '__main__':
    bake(*map(Path, sys.argv[1:]))
