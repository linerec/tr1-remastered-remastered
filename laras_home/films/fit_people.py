"""Refit the PPL motion files lent to the films. Root travel is not a joint."""
from pathlib import Path
import struct
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'city'))
import limbs as L


def rig(path):
    with open(path, 'rb') as f:
        magic, n, _ = struct.unpack('<8sII', f.read(16))
        if magic != b'TRPEOP01':
            raise ValueError(path)
        for _ in range(n):
            tag, _, pos, size = struct.unpack('<4sIQQ', f.read(24))
            if tag == b'BONE':
                f.seek(pos)
                return np.frombuffer(f.read(42*64), '<f4').reshape(42, 4, 4)[:30, 0, :3].astype(float)
    raise ValueError('Missing BONE')


def constrain(q, off):
    # Same unmirrored hinge convention as limbs.py. Measured in the town bank.
    axes = L.unit(np.array([[0, y, -1] for y in (.0166, -.0166, -.048, .046)]))
    g, p = L.pose(q, off)
    for k, (a, b, c) in enumerate(L.LIMBS):
        f, side, h, u = L.bent(g, p, (a, b, c), axes[k])
        limit = L.KNEE if k < 2 else L.ELBOW
        # Leave room for short-arc interpolation and the packed bind.
        rows = np.flatnonzero((f < 3.) | (f > 164.) | (abs(side) > limit-.6))
        if not len(rows):
            continue
        old = L.unit(p[rows, c]-p[rows, b])
        bend = np.arccos(np.clip(L.dot(u[rows], old), np.cos(np.radians(164.)), np.cos(np.radians(3.))))
        v = u[rows]*np.cos(bend)+np.cross(h[rows], u[rows])*np.sin(bend)
        turn = L.arc(u[rows]*np.linalg.norm(off[b])+v*np.linalg.norm(off[c]), p[rows, c]-p[rows, a])
        upper = turn@g[rows, a]
        lower = turn@L.arc(old, v)@g[rows, b]
        q[rows, a] = L.quat(g[rows, L.PARENT[a]].transpose(0, 2, 1)@upper)
        q[rows, b] = L.quat(upper.transpose(0, 2, 1)@lower)
        q[rows, c] = L.quat(lower.transpose(0, 2, 1)@g[rows, c])
    g, p = L.pose(q, off)
    down = L.unit(p[:, 0]-p[:, 4])
    for a in (7, 15):
        u = L.unit(p[:, a+1]-p[:, a])
        lift = np.arccos(np.clip(L.dot(down, u)[:, 0], -1, 1))
        rows = np.flatnonzero(lift > np.radians(172.05))
        if len(rows):
            turn = L.about(L.unit(np.cross(u, down))[rows], lift[rows]-np.radians(172))
            q[rows, a] = L.quat(g[rows, a-1].transpose(0, 2, 1)@turn@g[rows, a])
    for a in (9, 17):
        u = L.unit(p[:, a]-p[:, a-1])
        v = L.unit(p[:, a+1]-p[:, a])
        angle = np.arccos(np.clip(L.dot(u, v)[:, 0], -1, 1))
        rows = np.flatnonzero(angle > np.radians(L.WRIST-1))
        if len(rows):
            turn = L.about(L.unit(np.cross(v, u))[rows], angle[rows]-np.radians(L.WRIST-1))
            q[rows, a] = L.quat(g[rows, a-1].transpose(0, 2, 1)@turn@g[rows, a])
    from scipy.spatial.transform import Rotation
    neck = Rotation.from_matrix(g[:, 3].transpose(0, 2, 1)@g[:, 5]).as_rotvec()
    angle = np.linalg.norm(neck, axis=1)
    rows = np.flatnonzero(angle > np.radians(79.))
    if len(rows):
        q[rows, 5] = L.quat(g[rows, 4].transpose(0, 2, 1)@g[rows, 3]@
                            Rotation.from_rotvec(L.unit(neck[rows])*np.radians(79)).as_matrix())
    return q


def refit(old, new, bank):
    off = rig(bank)
    for name in ('prologue', 'before_khamoon', 'before_mines', 'end'):
        file = Path(old)/(name+'.ppl')
        if not file.exists():
            continue
        raw = bytearray(file.read_bytes())
        magic, n, count, _ = struct.unpack_from('<4sIII', raw)
        if magic != b'PPL1' or len(raw) != 16+64*n+count*256:
            raise ValueError(file)
        rows = np.frombuffer(raw, '<i2', offset=16+64*n).reshape(count, 32, 4)
        q = rows.astype(float)/32767
        q[:, :30] = L.unit(q[:, :30])
        before = q.copy()
        constrain(q, off)
        for i in range(n):
            start, length = struct.unpack_from('<II', raw, 16+64*i+40)
            L.same_side(q, start, length)
        change = np.max(abs(q[:, :30]-before[:, :30]), axis=2) > 1e-7
        rows[:, :30][change] = np.rint(q[:, :30][change]*32767).astype('<i2')
        print(file.name, n, 'takes,', count, 'samples,', change.any(1).sum(), 'changed')
        if change.any():
            Path(new).mkdir(parents=True, exist_ok=True)
            (Path(new)/file.name).write_bytes(raw)


if __name__ == '__main__':
    refit(*sys.argv[1:])
