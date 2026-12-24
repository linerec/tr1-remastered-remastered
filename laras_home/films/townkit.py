"""The town's own model shop (laras_home/city/kit.py) for the films: what is built with it goes into a set or into a model of its own.

The kit's axes: x along, y up, z to the front (as boats.py: x to the bow, z to starboard), metres. In a set such a thing stands with x to the east and its front to the south at yaw 0.
In a model it is turned so that x becomes the way ahead (+z): a ship sails the way her path looks.
"""
import hashlib
import sys
from pathlib import Path
import numpy as np

import kit
import materials
from kit import M
from mesh import MATS, VERTEX


def ready(build, name, reach=5., **k):
    """Built and lit once, then kept (CITY_CACHE). The kit asks only the town's own files whether something has changed; a build function of the films lies elsewhere, so its file is part of the key."""
    here = getattr(sys.modules.get(build.__module__), '__file__', None)
    key = hashlib.sha1(Path(here).read_bytes()).hexdigest() if here else ''
    return kit.make(build, True, 'film_'+name, key=key, reach=reach, **k)


def into_set(S, name, build, at=None, yaw=0., reach=5., far=2400., tint='#ffffff', **k):
    """A kind of the set out of a build function of the kit; at: set down there as well."""
    p, n, m, ao, uv, tri = ready(build, name, reach, **k).arrays()
    t = tri.ravel()
    v = np.zeros(len(t), VERTEX)
    v['m'] = m[t]
    v['n'], v['ao'] = np.rint(n[t]*127), np.rint(np.clip(ao[t], 0, 1)*255)
    v['uv'] = np.rint(np.clip(uv[t]/16.+.5, 0, 1)*65535)
    S.number[name] = len(S.kinds)
    S.kinds.append(dict(name=name, lods=[(p[t], v)], far=far, near=1e5, flags=0))
    if at is not None:
        S.put(name, *at, yaw, tint=tint)
    return name


def into_model(M_, name, build, bone='root', pictures=None, reach=5., smooth_=40., **k):
    """The same thing as parts of a model: every material and paint of the town becomes a colour of its own (a picture where `pictures` has one)."""
    p, n, m, ao, uv, tri = ready(build, name, reach, **k).arrays()
    p = np.stack([p[:, 2], p[:, 1], p[:, 0]], 1)/M
    n = np.stack([n[:, 2], n[:, 1], n[:, 0]], 1)
    # two axes changed places, and the set's axes are left-handed: the corners keep their order
    paint = np.rint(np.clip(uv[:, 0]/16.+.5, 0, 1)*65535).astype(int)
    from grid_tone import TONE
    for i in np.unique(m):
        pic, size, rough, metal, rgb, flags = materials.TABLE[MATS[i]][:6]
        dyed = bool(flags & (materials.TINTED | materials.DYED | materials.LAMP | materials.PORT | materials.COAT))
        mine = m[tri[:, 0]] == i
        for c in np.unique(paint[tri[mine, 0]]) if dyed else [0]:
            f = tri[mine & (paint[tri[:, 0]] == c)] if dyed else tri[mine]
            col = np.array(TONE.get(pic or MATS[i], (1., 1., 1.) if pic is None else (.5, .5, .5)))*np.array(rgb)
            if dyed and c:
                col = col*np.array([(c >> 11)/31., (c >> 5 & 63)/63., (c & 31)/31.])
            q = f'{MATS[i]}_{c}'
            if q not in M_.names:
                M_.material(q, tuple(col), rough=rough, metal=metal, emit=4. if flags & (materials.LAMP | materials.PORT) else 0.)
            u, back = np.unique(f, return_inverse=True)
            M_.mesh(p[u], back.reshape(-1, 3), q, N=n[u], ao=ao[u], bone=bone)


def thing_into_set(S, name, mesh, far=2400.):
    """A ready model of the town (cars.built, props) as a kind of the set; a film moves it: cast X city NAME."""
    p, n, m, ao, uv, tri = mesh.arrays()
    t = np.asarray(tri).ravel()
    v = np.zeros(len(t), VERTEX)
    v['m'] = np.asarray(m)[t]
    v['n'], v['ao'] = np.rint(n[t]*127), np.rint(np.clip(ao[t], 0, 1)*255)
    v['uv'] = np.rint(np.clip(uv[t]/16.+.5, 0, 1)*65535)
    S.number[name] = len(S.kinds)
    S.kinds.append(dict(name=name, lods=[(np.asarray(p, float)[t], v)], far=far, near=1e5, flags=0))
    return name
