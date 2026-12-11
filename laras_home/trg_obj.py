"""Export the remastered (TRG) room meshes of a level as OBJ + MTL with PNG textures, for a look in Blender.
usage: trg_obj.py <game 1/2/3> <LEVEL> [rooms comma list]"""
import sys, os, struct, subprocess
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_level, GAME
g, lv = sys.argv[1], sys.argv[2]
only = set(int(v) for v in sys.argv[3].split(',')) if len(sys.argv) > 3 else None
ext = 'PHD' if g == '1' else 'TR2'
BUILD = os.environ.get('BUILD')  # folder with a built level (and TEX\\ with extra DDS)
DATA = BUILD or os.path.join(GAME, g, 'DATA')
L = read_level(os.path.join(DATA, f'{lv}.{ext}'))
T = read_trg(os.path.join(DATA, f'{lv}.TRG'), False)
blob = T['blob']
ni, nv = struct.unpack_from('<II', blob, 0)
assert 8 + ni * 4 + nv * 20 == len(blob), 'blob size'
idx = np.frombuffer(blob, '<u4', ni, 8)
V = np.frombuffer(blob, np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)]), nv, 8 + ni * 4)
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', f'obj_{g}_{lv}' + ('_build' if BUILD else ''))
os.makedirs(os.path.join(out, 'tex'), exist_ok=True)
TEXC = (os.environ.get('TEXCONV') or os.path.expanduser(r'~\tools\texconv\texconv.exe'))
ids = T['ids']
for li, tid in enumerate(ids):
    png = os.path.join(out, 'tex', f'{tid}.png')
    if not os.path.exists(png):
        src = os.path.join(GAME, g, 'TEX', f'{tid}.DDS')
        if BUILD and os.path.exists(os.path.join(BUILD, 'TEX', f'{tid}.DDS')):
            src = os.path.join(BUILD, 'TEX', f'{tid}.DDS')
        if os.path.exists(src):
            subprocess.run([TEXC, '-nologo', '-y', '-ft', 'png', '-f', 'R8G8B8A8_UNORM', '-m', '1', '-o', os.path.join(out, 'tex'), src], capture_output=True)
            if os.path.exists(os.path.join(out, 'tex', f'{tid}.PNG')):
                os.replace(os.path.join(out, 'tex', f'{tid}.PNG'), png)
with open(os.path.join(out, 'level.mtl'), 'w') as f:
    for li, tid in enumerate(ids):
        f.write(f'newmtl L{li + 1}\nKd 1 1 1\nmap_Kd tex/{tid}.png\n\n')   # layers are 1-based
nrooms_phd = len(L.rooms)
lines = ['mtllib level.mtl']
vbase = 1
for ri, tr in enumerate(T['rooms']):
    if only is not None and ri not in only: continue
    if only is None and ri >= nrooms_phd: continue
    if ri < nrooms_phd:
        ox, oz = L.rooms[ri].x, L.rooms[ri].z
    else:
        ox, oz = 0, 0
    tri = []
    for k in range(tr['n44']):
        rec = struct.unpack_from('<11i', tr['r44'], k * 44)
        s, c1, c2, c3 = rec[5], rec[6], rec[8], rec[10]
        tri.append(idx[s:s + c1 + c2 + c3])
    if not tri: continue
    tri = np.concatenate(tri).reshape(-1, 3)
    used, inv = np.unique(tri, return_inverse=True)
    inv = inv.reshape(-1, 3)
    vv = V[used]
    p = vv['p'].astype(np.float64)
    x = (p[:, 0] + ox) / 1024.0; y = (p[:, 2] + oz) / 1024.0; z = -p[:, 1] / 1024.0
    col = np.clip(vv['l'][:, :3].astype(float) * vv['c'][:, :3].astype(float) / (255 * 255) * 2.0, 0, 1)
    lines.append(f'o room{ri}')
    for i in range(len(used)):
        lines.append(f'v {x[i]:.4f} {y[i]:.4f} {z[i]:.4f} {col[i,0]:.3f} {col[i,1]:.3f} {col[i,2]:.3f}')
    for i in range(len(used)):
        lines.append(f'vt {vv["l"][i,3] / 255.0:.4f} {1 - vv["c"][i,3] / 255.0:.4f}')
    lay = vv['n'][:, 3][inv[:, 0]]
    order = np.argsort(lay, kind='stable')
    cur = -1
    for t in order:
        if lay[t] != cur:
            cur = lay[t]; lines.append(f'usemtl L{cur}')
        a, b, c = inv[t] + vbase
        lines.append(f'f {a}/{a} {c}/{c} {b}/{b}')
    vbase += len(used)
open(os.path.join(out, 'level.obj'), 'w').write('\n'.join(lines))
print('wrote', out, 'verts', vbase - 1)
