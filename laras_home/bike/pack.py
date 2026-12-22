"""triangles + ambient occlusion -> the game's model format.

TRM: 'TRM\\x02', u32 shader count, 44 bytes per shader (u32 type, 4 x float, then offset / count of its solid, blended
and additive indices), u32 picture count, u16 ids, pad to 4, u32 0 (no baked animation), u32 indices, u32 vertices, u16
indices, pad, 24-byte vertices: 3 float position, normal (x 126 + 127), picture number (from 1), 3 bones, u, 3 weights, v.
Shader 0: light x picture = d. Shader 14 (reflection picture number, s, -, -): d (1 - alpha) + mirror x F x alpha x s, F the
Fresnel share of a varnish (0.04 head on, 1 at a glancing look). Shader 3 (reflection picture number, -, m, -): d + mirror x
alpha x mix(F, mix(0.04, d, m), m); with m = 2 that is about 4 d - F: strong, even mirroring from a dark picture (chrome)."""
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from model import STRIP, STRIP_H, STRIP_W  # noqa: E402

# which materials mirror: shader and its number (see above); the rest are plain
MIRROR = dict(chrome=(3, 2.0), spring=(3, 2.0), alu=(3, 1.5), lens=(14, 8.0), paint=(14, 4.0), enamel=(14, 4.0), tail=(14, 4.0))
IDS = (9998, 9999)                       # placeholders: atlas, reflection map (build_home puts the real ids in)
TEX_LAYER = 1


def strip_uv(mat, V, N, ao):
    """plain materials: across the strip = fine grain (a folded walk over the part), down = shade"""
    y = np.array([STRIP[m] for m in mat])[:, None] * STRIP_H + 2 + (1 - np.clip(ao, 0, 1)) * (STRIP_H - 4)
    walk = V @ np.array([0.83, 0.61, 0.97]) * 2.1
    w = STRIP_W - 8
    x = 4 + np.abs((walk % (2 * w)) - w)
    # a triangle that steps over the fold keeps its first corner's side
    return np.stack([x / 512, y / 512], -1)


def corners(D, ao):
    V, F, N = D['V'], D['F'], D['N']
    P = V[F]
    uv = D['uv'].copy()
    plain = np.isnan(uv[:, 0, 0])
    uv[plain] = strip_uv(D['mat'][plain], P[plain], N[plain], ao[plain])
    return P, N, uv


def vertices(D, ao):
    """unique 24-byte vertices, and the index lists per shader"""
    P, N, uv = corners(D, ao)
    k = len(P) * 3
    rec = np.zeros((k, 24), np.uint8)
    rec[:, :12] = np.frombuffer(P.reshape(-1, 3).astype('<f4').tobytes(), np.uint8).reshape(k, 12)
    rec[:, 12:15] = np.clip(np.rint(N.reshape(-1, 3) * 126 + 127), 0, 255)
    rec[:, 15] = TEX_LAYER
    rec[:, 16] = np.repeat(D['bone'], 3)
    q = np.clip(np.rint(uv.reshape(-1, 2) * 255), 0, 255)
    rec[:, 19] = q[:, 0]; rec[:, 23] = q[:, 1]; rec[:, 20] = 255
    u, inv = np.unique(rec.view('V24').reshape(-1), return_inverse=True)
    return u, inv.reshape(-1, 3)[:, ::-1]            # the game's triangles turn the other way round


def write(path, D, ao, ids=IDS):
    u, tri = vertices(D, ao)
    assert len(u) < 65536, len(u)
    groups = [(0, (0.0, 0.0, 0.0, 0.0), np.array([m not in MIRROR for m in D['mat']]))]
    for s in sorted(set(MIRROR.values())):
        par = (2.0, s[1], 0.0, 0.0) if s[0] == 14 else (2.0, 0.0, s[1], 0.0)
        groups.append((s[0], par, np.array([MIRROR.get(m) == s for m in D['mat']])))
    idx, head = [], b''
    n = 0
    for typ, par, sel in groups:
        t = tri[sel].reshape(-1)
        head += struct.pack('<I4f6I', typ, *par, n, len(t), n + len(t), 0, n + len(t), 0)
        idx.append(t); n += len(t)
    b = b'TRM\x02' + struct.pack('<I', len(groups)) + head + struct.pack('<I', len(ids)) + struct.pack('<%dH' % len(ids), *ids)
    b += b'\0' * (-len(b) % 4) + struct.pack('<III', 0, n, len(u)) + np.concatenate(idx).astype('<u2').tobytes()
    b += b'\0' * (-len(b) % 4) + u.tobytes()
    with open(path, 'wb') as output:
        output.write(b)
    return len(u), n // 3


if __name__ == '__main__':
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, 'MOTORBIKE.npz')
    dst = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'MOTORBIKE.TRM')
    D = dict(np.load(src))
    ao = D['ao'] if 'ao' in D else np.ones((len(D['F']), 3))
    print('vertices, triangles', write(dst, D, ao), os.path.getsize(dst), 'bytes')
