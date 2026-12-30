"""run.py fit_j_q_folk OLD NEW. Replace the cat models at their existing marks."""
from pathlib import Path
import sys
import numpy as np
import fit_s_things as town
from pack import MESH, THING
import kit
import nods_bits
import nods_sets
from oddments import thrift


def fit(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('separate output folder required')
    head, order, sec = town.load(old/'city.trc')
    names = sec[b'PNAM'].decode().split('\0')
    meshes = np.frombuffer(sec[b'MESH'], MESH).copy()
    things = np.frombuffer(sec[b'THNG'], THING)
    verts, index = bytearray(), bytearray()
    for build in (nods_bits.black_cat, nods_bits.burnt_plates, nods_sets.cat_shoes, nods_sets.fountain_milk):
        name = 'nod_'+build.__name__
        if name not in names:
            print(name, 'absent')
            continue
        slot = names.index(name)
        mesh = meshes[head[3]+slot]
        places = things[things['mesh'] == head[3]+slot]['p']
        print(name, 'positions', (places[:, [0, 2]].astype(float)/1024).round(2).tolist())
        mesh['base'] = (len(sec[b'VERT'])+len(verts))//16
        for lod in range(3):
            if lod == 2:
                for field in ('first', 'count'):
                    mesh[field][2] = mesh[field][1]
                continue
            k = kit.make(thrift(build), not lod, None, reach=.8 if build is nods_bits.black_cat else 2.)
            v, tri, _ = k.finish(float(mesh['scale']))
            used, back = np.unique(tri, return_inverse=True)
            mesh['first'][lod] = (len(sec[b'INDX'])+len(index))//4
            mesh['count'][lod] = tri.size
            idx = back.ravel()+(len(sec[b'VERT'])+len(verts))//16-int(mesh['base'])
            verts.extend(v[used].tobytes())
            index.extend(idx.astype('<u4').tobytes())
            p = v['p'][used]*mesh['scale']
            mesh['r'] = max(mesh['r'], np.linalg.norm(p-mesh['c'], axis=1).max()+1)
            print(' ', lod, len(used), tri.size//3, 'triangles')
    sec[b'MESH'] = meshes.tobytes()
    new.mkdir(parents=True, exist_ok=True)
    town.save(new/'city.trc', head, order, sec, {b'VERT': verts, b'INDX': index})


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:3]))
