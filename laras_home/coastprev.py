"""OBJ of built coast rooms for a Blender look: opaque records only, vertex colour = (l + c), a flat sea at SL.
usage: coastprev.py rooms(comma) [gain]"""
import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_level
here = os.path.dirname(os.path.abspath(__file__))
rooms = [int(v) for v in sys.argv[1].split(',')]
gain = float(sys.argv[2]) if len(sys.argv) > 2 else 0.8
B = os.path.join(here, 'build')
L = read_level(os.path.join(B, 'GYM.PHD')); T = read_trg(os.path.join(B, 'GYM.TRG'), False)
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8)
V = np.frombuffer(blob, np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)]), nv, 8 + ni * 4)
out = os.path.join(here, 'out', 'coastprev'); os.makedirs(os.path.join(out, 'tex'), exist_ok=True)
src_obj = os.path.join(here, 'out', 'obj_1_GYM_build', 'tex')
ids = T['ids']
import subprocess, shutil
TEXC = (os.environ.get('TEXCONV') or os.path.expanduser(r'~\tools\texconv\texconv.exe'))
need = set()
lines = ['mtllib level.mtl']
vbase = 1
for ri in rooms:
    tr = T['rooms'][ri]; ox, oz = L.rooms[ri].x, L.rooms[ri].z
    tri = []
    for k in range(tr['n44']):
        rec = struct.unpack_from('<11i', tr['r44'], k * 44)
        if rec[0] not in (0, 7):
            continue
        s, c1, c2, c3 = rec[5], rec[6], rec[8], rec[10]
        tri.append(idx[s:s + c1 + c2 + c3])
    tri = np.concatenate(tri).reshape(-1, 3)
    used, inv = np.unique(tri, return_inverse=True); inv = inv.reshape(-1, 3)
    vv = V[used]; p = vv['p'].astype(float)
    x = (p[:, 0] + ox) / 1024.0; y = (p[:, 2] + oz) / 1024.0; z = -p[:, 1] / 1024.0
    col = np.clip((vv['l'][:, :3].astype(float) + vv['c'][:, :3].astype(float)) / 255 * gain, 0, 1)
    lines.append(f'o room{ri}')
    lines += [f'v {x[i]:.4f} {y[i]:.4f} {z[i]:.4f} {col[i,0]:.3f} {col[i,1]:.3f} {col[i,2]:.3f}' for i in range(len(used))]
    lines += [f'vt {vv["l"][i,3] / 255.0:.4f} {1 - vv["c"][i,3] / 255.0:.4f}' for i in range(len(used))]
    lay = vv['n'][:, 3][inv[:, 0]]
    order = np.argsort(lay, kind='stable'); cur = -1
    for t in order:
        if lay[t] != cur:
            cur = lay[t]; lines.append(f'usemtl L{cur}'); need.add(int(cur))
        a, b, c = inv[t] + vbase
        lines.append(f'f {a}/{a} {c}/{c} {b}/{b}')
    vbase += len(used)
# the sea
sl = -20 * 256 / 1024.0
lines.append('o sea')
for xx, yy in ((140, 20), (200, 20), (200, 140), (140, 140)):
    lines.append(f'v {xx} {yy} {sl} 0.08 0.17 0.2')
lines.append('vt 0 0'); lines.append('usemtl SEA')
lines.append(f'f {vbase} {vbase+1} {vbase+2} {vbase+3}')
with open(os.path.join(out, 'level.mtl'), 'w') as f:
    for li in sorted(need):
        tid = ids[li - 1]
        png = os.path.join(out, 'tex', f'{tid}.png')
        if not os.path.exists(png):
            for cand in (os.path.join(B, 'TEX', f'{tid}.DDS'),
                         os.path.join(r'D:\SteamLibrary\steamapps\common\Tomb Raider I-III Remastered', '1', 'TEX', f'{tid}.DDS'),
                         os.path.join(r'D:\SteamLibrary\steamapps\common\Tomb Raider I-III Remastered', '2', 'TEX', f'{tid}.DDS')):
                if os.path.exists(cand):
                    subprocess.run([TEXC, '-nologo', '-y', '-ft', 'png', '-f', 'R8G8B8A8_UNORM', '-m', '1', '-o',
                                    os.path.join(out, 'tex'), cand], capture_output=True)
                    break
        f.write(f'newmtl L{li}\nKd 1 1 1\nmap_Kd tex/{tid}.png\n\n')
    f.write('newmtl SEA\nKd 1 1 1\n\n')
open(os.path.join(out, 'level.obj'), 'w').write('\n'.join(lines))
print('wrote', out, 'verts', vbase - 1, 'layers', sorted(need))
