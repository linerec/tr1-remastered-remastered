"""Pictures for the people of Kingsmere, pressed as the card reads them: BC7, BC5 and BC4 with mips of our own."""
import hashlib
import os
import struct
import subprocess
import tempfile
from pathlib import Path

import numpy as np

BC7, BC5, BC4 = 0, 1, 2
TEXCONV = os.environ.get('TEXCONV') or os.path.expanduser(r'~\tools\texconv\texconv.exe')


def linear(c):
    c = np.asarray(c, np.float32)
    return np.where(c <= .04045, c/12.92, ((c+.055)/1.055)**2.4).astype(np.float32)


def srgb(c):
    c = np.clip(np.asarray(c, np.float32), 0, None)
    return np.where(c <= .0031308, c*12.92, 1.055*c**(1/2.4)-.055).astype(np.float32)


def halve(a):
    return (a[::2, ::2]+a[1::2, ::2]+a[::2, 1::2]+a[1::2, 1::2])/4


def smaller(a, n):
    """To a side of n, by halves; both are powers of two."""
    while a.shape[0] > n:
        a = halve(a)
    return a


def mips(a, how):
    """how: 'light' averages the light (what is stored is its root), 'plain' the numbers, 'normal' makes them long again,
    'kind' takes what most of the four are, 'hair' averages light and keeps as much of the cards as there was."""
    out = [a]
    first = None
    while min(out[-1].shape[:2]) > 4:
        b = out[-1]
        if how == 'kind':
            q = np.stack([b[::2, ::2], b[1::2, ::2], b[::2, 1::2], b[1::2, 1::2]], -1)
            q = np.sort(q, -1)
            m = np.where((q[..., 0] == q[..., 1]) | (q[..., 1] == q[..., 2]), q[..., 1], q[..., 2])
            out.append(m)
            continue
        c = halve(b**2 if how == 'light' else b)
        if how == 'light':
            c = np.sqrt(c)
        out.append(c)
    return out


def _dds(levels):
    """An uncompressed RGBA picture with its mips."""
    h, w = levels[0].shape[:2]
    n = len(levels)
    head = struct.pack('<4s7I44x', b'DDS ', 124, 0x2100F, h, w, w*4, 0, n)
    head += struct.pack('<8I', 32, 0x41, 0, 32, 0xFF, 0xFF00, 0xFF0000, 0xFF000000)
    head += struct.pack('<5I', 0x401008, 0, 0, 0, 0)
    assert len(head) == 128
    return head+b''.join(x.tobytes() for x in levels)


def bc4(a):
    """Parts 0..7 kept exactly: two ends and seven steps to a block; a is 0..255."""
    h, w = a.shape
    q = a.reshape(h//4, 4, w//4, 4).swapaxes(1, 2).reshape(-1, 16).astype(int)
    hi, lo = q.max(1), q.min(1)
    d = np.maximum(hi-lo, 1)
    k = np.rint((hi[:, None]-q)*7/d[:, None]).astype(np.uint64)          # 0 the high end .. 7 the low one
    code = np.where(k == 0, 0, np.where(k == 7, 1, k+1)).astype(np.uint64)
    code[hi == lo] = 0
    bits = (code << (3*np.arange(16, dtype=np.uint64))[None]).sum(1, dtype=np.uint64)
    out = hi.astype(np.uint64) | lo.astype(np.uint64) << np.uint64(8) | bits << np.uint64(16)
    return out.astype('<u8').tobytes()


def press(jobs, kept):
    """jobs: (levels, how) with levels as lists of arrays 0..1 (h w, h w 2 or h w 4). Bytes of every level of each; what
    was pressed before comes from the folder kept."""
    kept = Path(kept)
    kept.mkdir(parents=True, exist_ok=True)
    keys, todo = [], {}
    for levels, how in jobs:
        raw = [np.rint(np.clip(x, 0, 1)*255).astype(np.uint8) for x in levels]
        if how == BC5:
            raw = [np.dstack([x[..., 0], x[..., 1], 0*x[..., 0], 0*x[..., 0]+255]) for x in raw]
        key = hashlib.sha1(b''.join(x.tobytes() for x in raw)+str((how, raw[0].shape)).encode()).hexdigest()[:24]
        keys.append(key)
        if not (kept/f'{key}.bc').exists():
            todo[key] = raw, how
    for how, form in ((BC7, 'BC7_UNORM'), (BC5, 'BC5_UNORM')):
        mine = [(k, r) for k, (r, h) in todo.items() if h == how]
        by = {}
        for k, r in mine:
            by.setdefault(len(r), []).append((k, r))
        for n, group in by.items():
            for at in range(0, len(group), 24):
                with tempfile.TemporaryDirectory(dir=kept) as d:
                    os.mkdir(d+'/o')
                    for k, r in group[at:at+24]:
                        Path(d, k+'.dds').write_bytes(_dds(r))
                    subprocess.run([TEXCONV, '-nologo', '-y', '-f', form, '-m', str(n), '-if', 'LINEAR', *(['-sepalpha'] if how == BC7 else []), '-dx10', '-o', d+r'\o', '-ft', 'dds', d+r'\*.dds'], check=True, stdout=subprocess.DEVNULL)
                    for k, r in group[at:at+24]:
                        q = Path(d, 'o', k+'.dds').read_bytes()[148:]
                        want = sum(((x.shape[0]+3)//4)*((x.shape[1]+3)//4)*16 for x in r)
                        assert len(q) == want, (k, len(q), want)
                        (kept/f'{k}.bc').write_bytes(q)
    for k, (r, h) in todo.items():
        if h == BC4:
            (kept/f'{k}.bc').write_bytes(b''.join(bc4(x) for x in r))
    out = []
    for key, (levels, how) in zip(keys, jobs):
        data, at, q = (kept/f'{key}.bc').read_bytes(), 0, []
        for x in levels:
            n = ((x.shape[0]+3)//4)*((x.shape[1]+3)//4)*(8 if how == BC4 else 16)
            q.append(data[at:at+n])
            at += n
        out.append(q)
    return out


def write(path, arrays, kept):
    """arrays: (how, [levels of each layer]). The file: every array's levels, each with all its layers."""
    jobs = [(levels, how) for how, layers in arrays for levels in layers]
    done = press(jobs, kept)
    head, body, at = struct.pack('<2I', 0x32585450, len(arrays)), [], 0
    for how, layers in arrays:
        h, w = layers[0][0].shape[:2]
        head += struct.pack('<8I', how, w, h, len(layers), len(layers[0]), 0, 0, 0)
        mine = done[at:at+len(layers)]
        at += len(layers)
        for m in range(len(layers[0])):
            body += [q[m] for q in mine]
    with open(path, 'wb') as f:
        f.write(head)
        for b in body:
            f.write(b)
        return f.tell()
