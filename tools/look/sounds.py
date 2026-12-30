"""Offline gate. Give the assembled town directory, the loose library and a report directory."""
import argparse
import collections
import concurrent.futures
import csv
import ctypes as ct
import math
from pathlib import Path
import re
import statistics
import struct
import subprocess
import time
import wave
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
TREE = HERE.parents[1]
PACKS = 'city cry deep fight footsteps joy rewind ropeway street venice'.split()
GROUP = struct.Struct('<24sIIffffII')
CLIP = struct.Struct('<IIIIQfI')


def native(tree, out):
    global lib
    sys.path.insert(0,str(tree/'laras_home'))
    dll = out / 'meter.dll'
    if not dll.exists() or any(p.stat().st_mtime > dll.stat().st_mtime for p in
            (HERE/'meter.cpp', tree/'src/city_mix.cpp', tree/'src/city_mix.h', tree/'src/vorbis.c',tree/'src/voice_level.h')):
        subprocess.run([str(HERE/'build_meter.cmd'), str(tree.resolve()), str(out.resolve())], check=True)
    lib = ct.CDLL(str(dll.resolve()))
    lib.ogg.argtypes = [ct.c_char_p, ct.c_int, ct.c_int, ct.c_int, ct.c_void_p]
    lib.voice.argtypes = [ct.c_void_p, ct.c_int, ct.c_int]
    lib.voice.restype = None
    lib.ima.argtypes = [ct.c_char_p, ct.c_int, ct.c_void_p]
    lib.meter.argtypes = [ct.c_void_p, ct.c_int, ct.c_int, ct.c_int, ct.c_void_p, ct.c_void_p]
    lib.ima.restype = lib.meter.restype = None


def db(power):
    return 10*math.log10(max(1.e-12, power))


def read_wav(path):
    raw = path.read_bytes()
    if raw[20:22] == b'\x11\0':
        from homesound import decode_ima_adpcm_bytes
        ch, rate, _, align, _, _, samples = struct.unpack_from('<HIIHHHH', raw, 22)
        n, = struct.unpack_from('<I', raw, raw.index(b'fact')+8)
        return rate, decode_ima_adpcm_bytes(raw[raw.index(b'data')+8:], ch, align, samples, n)
    with wave.open(str(path)) as f:
        assert f.getsampwidth() == 2 and f.getnchannels() in (1, 2), path
        data = f.readframes(f.getnframes())
        return f.getframerate(), np.frombuffer(data, '<i2').reshape(f.getnframes(), f.getnchannels())


def ogg(data, rate, n):
    x = np.zeros((n, 2 if rate == 44100 else 1), np.int16)
    got = lib.ogg(data, len(data), rate, n, x.ctypes.data)
    if not got or (rate != 44100 and got <= .9*n):
        raise ValueError(f'Vorbis decode {got}/{n}')
    return x[:got] if rate == 44100 else x


def pcm(data, n, coding):
    if not coding:
        return np.frombuffer(data, '<i2', n)
    assert coding == 1 and len(data) == (n+1)//2
    x = np.empty(n, np.int16)
    lib.ima(data, n, x.ctypes.data)
    return x


def name(b):
    return b.partition(b'\0')[0].decode('ascii')


def groups(data):
    tag, ng, nc = struct.unpack_from('<8sII', data)
    assert tag == b'TRCSND01' and 0 < ng <= 4096 and 0 < nc <= 65535
    used = set()
    for j in range(ng):
        key, first, count, level, near, reach, bend, flags, pad = GROUP.unpack_from(data, 32+56*j)
        assert count and first+count <= nc and level > 0
        for i in range(first, first+count):
            offset = 32+56*ng+32*i
            rate, n, coding, size, pos, gain, cycles = CLIP.unpack_from(data, offset)
            assert 8000 <= rate <= 48000 and 16 <= n <= rate*360 and gain > 0
            assert pos+size <= len(data) and size == ((n+1)//2 if coding else n*2)
            used.add(i)
            yield name(key), i, rate, n, coding, data[pos:pos+size], gain, level, near, reach, flags, cycles, offset
    assert len(used) == nc


def takes(path):
    pack = path.stem
    data = path.read_bytes()
    tag, count, rate = struct.unpack_from('<8sII', data)
    if tag == b'TRVOICE1':
        size, = struct.unpack_from('<I', data, 16)
        base = 24+24*count
        head = data[base:base+size]
        assert rate == 24000 and len(head) == size and count
        prev = -1
        for i in range(count):
            key, start, length, n, _ = struct.unpack_from('<QIIII', data, 24+24*i)
            assert prev < key and 0 < n <= rate*120
            prev = key
            at = base+size+start
            assert at+length <= len(data)
            yield pack, f'{key:016x}', i, rate, n, 2, head+data[at:at+length], 1, 1, 0, 0, 0, 0
    elif tag == b'TRRHUM02':
        at = 16
        assert rate == 24000 and count
        for i in range(count):
            key, _, _, n, _ = struct.unpack_from('<64sIIIf', data, at)
            assert 16 <= n <= rate*360
            at += 80
            size = (n+1)//2
            yield pack, name(key), i, rate, n, 1, data[at:at+size], 1, 1, 0, 0, int(key.startswith(b'mur_')), 0
            at += size+(n+479)//480
        assert at == len(data)
    else:
        for item in groups(data):
            yield (pack, *item[:-1])


def spectral(x, rate):
    # 99.9% energy bandwidth, including quiet consonants. Sample up to 32 windows.
    n = min(len(x), 1024)
    blocks = min(32, max(1, len(x)//n))
    if len(x) <= 32*n:
        y = x[:blocks*n].reshape(blocks, n)
    else:
        y = np.lib.stride_tricks.sliding_window_view(x, n)[::(len(x)-n)//31][:32]
    power = (abs(np.fft.rfft(y*np.hanning(n)))**2).sum(axis=0)
    z = np.cumsum(power)
    return int(np.searchsorted(z, z[-1]*.999)*rate/n)


def seam(x, rate, env):
    n = min(len(x)//2, rate//8)
    edges = np.array([x[-n:], x[:n]], float)
    p = abs(np.fft.rfft(edges*np.hanning(n)))**2
    bands = np.unique(np.clip(np.array([0,100,250,500,1000,2000,4000,8000])*n//rate, 0, p.shape[1]-1))
    power = np.add.reduceat(p, bands, axis=1)
    a, b = np.sqrt(power/(power.sum(axis=1, keepdims=True)+1e-12))
    # Brightness pattern in the amplitude envelope. Require at least three periods.
    y = np.sqrt(env)
    y -= y.mean()
    period = corr = 0
    if len(y) >= 60 and y@y > 1.e-12:
        r = np.fft.irfft(abs(np.fft.rfft(y, n=2*len(y)))**2)
        local = np.flatnonzero((r[1:-1]>r[2:]) & (r[1:-1]>r[:-2]))+1
        local = local[(local>=15)&(local<len(y)//3)]
        if len(local):
            period = local[np.argmax(r[local])]
            corr = r[period]/r[0]
    return np.linalg.norm(a-b), period*10, corr, abs(db(power[0].sum())-db(power[1].sum()))


def measure(x, rate, loop=False):
    x = np.ascontiguousarray(x, dtype=np.int16)
    assert len(x) >= 16
    m = np.zeros(21+len(x)*10//rate)
    env = np.zeros((len(x)*100+rate-1)//rate)
    lib.meter(x.ctypes.data, len(x), rate, int(loop), m.ctypes.data, env.ctypes.data)
    env *= 100/rate
    start, last = int(x[0]), int(x[-1])
    a = abs(start-last) if loop else 0
    slope = abs(start-int(x[1])+last-int(x[-2])) if loop else 0
    shape, beat, corr, change = seam(x, rate, env) if loop else (0,)*4
    pause=0
    if loop:
        quiet=env<10**(-75/10)
        pause=10*min(len(env),int(np.diff(np.flatnonzero(~np.r_[False,quiet,quiet,False])).max()-1))
    r = dict(pause_ms=pause,seconds=len(x)/rate, peak=db((m[0]/32768)**2), tp=db((m[1]/32768)**2), lufs=m[11],
             floor=db(np.partition(env,len(env)//10)[len(env)//10]), dc=m[2]/32768,
             runs=int(m[3]), longest=int(m[4]), front_ms=m[5]*1000/rate, tail_ms=m[6]*1000/rate,
             first=start, last=last, isolation=m[18], jump=int(m[7]), jump_at=int(m[8]), diff_rms=m[9],
             hz50=db(m[13]), hz60=db(m[16]), bandwidth=spectral(x, rate),
             seam=a, slope=slope, spectrum=shape, change_db=change, beat_ms=beat, correlation=corr,
             repeat_hz=rate/len(x) if loop else 0)
    r['hum'] = max((db(m[i])-max(db(m[i-1]),db(m[i+1])) for i in (13,16)
                    if len(x)>=rate and db(m[i]) > -48), default=0)
    r['_blocks'] = m[19:][m[19:] >= 0][:max(1,len(x)*10//rate-3)]
    return r


def analyse(item, playback=False):
    pack, key, i, rate, n, coding, data, gain, level, near, reach, flags, cycles = item
    x = ogg(data, rate, n)[:,0] if coding == 2 else pcm(data, n, coding)
    if playback and pack=='voices':
        lib.voice(x.ctypes.data,len(x),rate)
    return record(pack, key, i, rate, x, gain, level, near, reach, flags, cycles)


def record(pack, key, i, rate, x, gain=1., level=1., near=0., reach=0., flags=0, cycles=0):
    channels = [measure(c, rate, bool(flags&1)) for c in np.asarray(x).reshape(len(x), -1).T]
    blocks = sum(c.pop('_blocks') for c in channels)
    row = channels[0].copy()
    if len(channels)>1:
        for k in ('peak','tp','jump','runs','longest','isolation','hum','hz50','hz60','bandwidth'):
            row[k] = max(c[k] for c in channels)
        for k in ('seam','slope','spectrum','change_db','correlation','front_ms','tail_ms','pause_ms'):
            row[k] = max(c[k] for c in channels)
        for k in ('first','last','dc'):
            row[k] = max((c[k] for c in channels),key=abs)
        blocks = blocks[blocks >= 10**((-70+.691)/10)]
        row['lufs'] = -.691+db(blocks[blocks >= .1*blocks.mean()].mean()) if len(blocks) else -120
    return dict(pack=pack, key=key, index=i, rate=rate, channels=len(channels), gain=gain,
                level=level, near=near, reach=reach, flags=flags, cycles=cycles,
                **row, playback=row['lufs']+db(gain**2))


def action(r):
    if r['key'].startswith(('echo_', 'tail_', 'rope_tune', 'rw_')): return False
    return not r['flags']&1 and (r['pack'] in ('joy','footsteps','rewind','fight','ropeway','wav','venice')
        or re.match(r'(step_|bare_|land|foot|knock|palm|hand|impact|hit|jump|door|switch|click|lock|car_door|car_latch|ud_(step|hit))',r['key']))


def faults(r):
    if r['lufs'] <= -100: yield 'silent'
    if r['runs']: yield 'rail'
    if r['tp'] >= 0: yield 'true_peak'
    if abs(r['dc']) > .003: yield 'dc'
    if r['hum'] > 14: yield 'hum'
    if r['isolation'] > 18: yield 'jump'
    if r['flags']&1:
        if r['pause_ms']>=100: yield 'pause'
        if r['seam'] > max(300,4*r['diff_rms']): yield 'seam'
        if r['slope'] > max(500,6*r['diff_rms']): yield 'slope'
        if r['spectrum'] > .65 or r['change_db'] > 12: yield 'colour'
        if r['correlation'] > .65 and not r['flags']&2: yield 'pulse'
    else:
        if max(abs(r['first']),abs(r['last']))>300: yield 'edge'
        if action(r) and r['front_ms'] > 30: yield 'late'
    if abs(r['delta']) > 4: yield 'level'
    if r['bandwidth'] < .5*r['peer_hz'] and r['peer_hz'] >= 6000: yield 'narrow'


def compare(rows):
    families = collections.defaultdict(list)
    for r in rows:
        key = r['key']
        if r['pack']=='wav': key = re.sub(r'_[abc]$', '', key)
        if r['pack']=='voices': key = 'speech'
        families[r['pack'],key].append(r)
    for family in families.values():
        ref = statistics.median(r['playback'] for r in family)
        hz = statistics.median(r['bandwidth'] for r in family)
        for r in family:
            r.update(delta=r['playback']-ref, peer_hz=hz)
            r['faults'] = ' '.join(faults(r))


def table(path, rows):
    with path.open('w', newline='', encoding='utf-8') as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]), delimiter='\t')
        w.writeheader()
        for r in rows:
            w.writerow({k:round(float(v),6) if isinstance(v,float) else v for k,v in r.items()})


def scan(args):
    native(args.tree,args.out)
    rows, missing = [], []
    def pick(p):
        if args.overlay and (args.overlay/p.name).exists() and p.stem!='deep':
            return args.overlay/p.name
        return p
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for pack in PACKS+['voices']:
            path = pick(args.data/(pack+'.snd') if pack!='voices' else args.own/'voices.trv')
            if not path.exists():
                missing.append(path.name)
                continue
            items = list(pool.map(lambda item: analyse(item,args.playback),takes(path)))
            print(pack,len(items),flush=True)
            rows.extend(items)
    script = (args.tree/'laras_home/sounds/home.sound').read_text('utf-8-sig')
    beds = set(re.findall(r'(?m)^file\s*=\s*(\S+)',script.split('[sound ')[0]))
    wavs = {p.name:p for p in (args.own/'sounds').glob('*.wav')}
    if args.home: wavs.update({p.name:p for p in args.home.glob('*.wav')})
    for i,path in enumerate(sorted(wavs.values())):
        rate, x = read_wav(pick(path))
        rows.append(record('wav',path.stem,i,rate,x,flags=int(path.name in beds)))
    for i,path in enumerate(sorted((args.own/'sea').glob('*.ogg'))):
        data = path.read_bytes()
        n = struct.unpack_from('<Q',data,data.rindex(b'OggS')+6)[0]
        assert 16 <= n <= 44100*180
        x = ogg(data,44100,n)
        if args.playback:
            for part in (x,x[::-1]):
                part[:132] = part[:132]*(np.arange(132)[:,None]/132)
        rows.append(record('sea',path.stem,i,44100,x))
    for file in sorted(set(re.findall(r'(?m)^\s*file\s*=\s*(\S+)',script))):
        if file not in wavs: missing.append(file)
    (args.out/'missing.txt').write_text(''.join(f'{f}\n' for f in missing),encoding='utf8')
    compare(rows)
    table(args.out/'clips.tsv',rows)
    bad = sum(bool(r['faults']) for r in rows)
    print(collections.Counter(f for r in rows for f in r['faults'].split()))
    print(len(rows),'takes,',bad,'flagged. Missing:',*missing)
    return bool(bad or missing)


def arguments():
    p = argparse.ArgumentParser(description=__doc__)
    for k in ('data','own','out'): p.add_argument(k,type=Path)
    p.add_argument('--tree',type=Path,default=TREE)
    p.add_argument('--playback',action='store_true',help='also apply the speech and sea loader edits')
    p.add_argument('--home',type=Path,help='generated Home WAV directory')
    p.add_argument('--overlay',type=Path)
    a = p.parse_args()
    a.out.mkdir(exist_ok=True,parents=True)
    return a


if __name__ == '__main__':
    start = time.monotonic()
    bad = scan(arguments())
    print('FAIL' if bad else 'PASS', round(time.monotonic()-start,2),'s')
    raise SystemExit(bad)
