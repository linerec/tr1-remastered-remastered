"""The avatars and the captured motion of Microsoft Rocketbox (MIT, see ROCKETBOX-LICENSE.txt), read into plain arrays.

Metres; x is the person's left, y up, z forward, as the renderer has them. A figure of the pack has 80 bones; ours are 30:
the face goes with the head, four fingers with one another.
"""
import os
import pickle
from pathlib import Path

import numpy as np

import fbx

PACK = Path(os.environ.get('TRR_ROCKETBOX', 'rocketbox'))/'Assets'        # where the pack was unpacked
BONES = ['Pelvis', 'Spine', 'Spine1', 'Spine2', 'Neck', 'Head',
         'L Clavicle', 'L UpperArm', 'L Forearm', 'L Hand', 'L Finger2', 'L Finger21', 'L Finger0', 'L Finger01',
         'R Clavicle', 'R UpperArm', 'R Forearm', 'R Hand', 'R Finger2', 'R Finger21', 'R Finger0', 'R Finger01',
         'L Thigh', 'L Calf', 'L Foot', 'L Toe0', 'R Thigh', 'R Calf', 'R Foot', 'R Toe0']
PARENT = [-1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 9, 10, 9, 12, 3, 14, 15, 16, 17, 18, 17, 20, 0, 22, 23, 24, 0, 26, 27, 28]
FACE = 5
SHAPES = ['AU_45_Blink', 'AK_25_JawOpen', 'AA_VI_13_O', 'AA_VI_12_I', 'AA_VI_01_PP', 'AU_61_EyesTurnLeft', 'AU_63_EyesUp',
          'AU_12_LipCornerPuller', 'AU_06_CheekRaiser', 'HB_07_MouthSmile', 'AK_48_MouthUpperUpLeft', 'AK_49_MouthUpperUpRight', 'AU_04_BrowLowerer', 'AU_01_InnerBrowRaiser', 'AU_02_OuterBrowRaiser', 'AU_15_LipCornerDepressor',
          'AU_05_UpperLidRaiser', 'AU_09_NoseWrinkler', 'AU_10_UpperLipRaiser']


def ours(name):
    """Which of the 30 a bone of the pack goes with."""
    n = name.replace('Bip01 ', '')
    if n in BONES:
        return BONES.index(n)
    if 'Finger' in n:
        side, f = n.split(' ')
        d = f[6:]
        if d[0] == '0':
            return BONES.index(side+(' Finger0' if len(d) == 1 else ' Finger01'))
        return BONES.index(side+(' Finger2' if len(d) == 1 else ' Finger21'))
    return FACE


def find(name):
    for k in ('Adults', 'Children', 'Professions'):
        if (PACK/'Avatars'/k/name).exists():
            return PACK/'Avatars'/k/name
    raise KeyError(name)


def axes(m):
    """The pack's up and front are ours already; its x is the person's left."""
    return m


def avatar(name, work, shapes=True):
    """A dict of the high mesh: v, n (per corner of a triangle joined where equal), uv, part (0 body 1 head 2 hair cards),
    t, w (30), joints j, rest frames r, shapes {name: moves}."""
    at = Path(work)/'avatars'/f'{name}.{len(SHAPES)}.pkl'
    if at.exists():
        return pickle.load(open(at, 'rb'))
    p = find(name)/'Export'/f'{name}_facial.fbx'
    if not p.exists():
        p = find(name)/'Export'/f'{name}.fbx'
    s = fbx.Scene(p)
    g, geo = next((i, n) for i, n in s.o.items() if n.name == 'Geometry' and n.p[2] == 'Mesh')
    model = s.up[g][0][0]
    v = geo.get('Vertices').reshape(-1, 3)
    corner = geo.get('PolygonVertexIndex').copy()
    ends = np.flatnonzero(corner < 0)
    corner[ends] = ~corner[ends]
    assert (np.diff(ends) == 3).all() and ends[0] == 2, name
    e = geo.one('LayerElementNormal')
    n = e.get('Normals').reshape(-1, 3)
    if e.get('ReferenceInformationType') != 'Direct':
        n = n[e.get('NormalsIndex')]
    e = geo.one('LayerElementUV')
    uv = e.get('UV').reshape(-1, 2)[e.get('UVIndex')]
    mats = [s.title(x) for _, x, _ in s.under(model, 'Material')]
    # 0 body, 1 head, 2 hair cards, then whatever else there is: helmets, tools, pistols.
    word = ['_'.join(m.split('_')[1:]) or m for m in mats]
    known = dict(body=0, head=1, opacity=2, A_head=1)
    more = sorted({w for w in word if w not in known})
    kind = np.array([known.get(w, 3+more.index(w) if w in more else 0) for w in word])
    e = geo.one('LayerElementMaterial').get('Materials')
    part = kind[e if len(e) > 1 else np.full(len(ends), e[0])]
    # The mesh lies in 3ds Max's axes: its model turns it up. The skin says where every bone was when it was bound.
    skin = next(d for _, d, _ in s.under(g, 'Deformer') if d.p[2] == 'Skin')
    W = np.zeros((len(v), 30))
    j, r = np.full((30, 3), np.nan), np.zeros((30, 3, 3))
    whole = None
    face = {}
    for c, cl, _ in s.under(skin.p[0], 'Deformer'):
        b = next((s.title(x) for _, x, _ in s.under(c, 'Model')), None)
        L = cl.get('TransformLink').reshape(4, 4).T
        T = cl.get('Transform').reshape(4, 4).T
        k = ours(b)
        if cl.one('Indexes') is not None:
            np.add.at(W, (cl.get('Indexes'), k), cl.get('Weights'))
        M = L@T                                             # mesh to world when it was bound
        whole = M if whole is None else whole
        assert np.abs(M-whole).max() < .05, (name, b, np.abs(M-whole).max())
        m = L[:3, :3]/np.linalg.norm(L[:3, :3], axis=0)
        if b.replace('Bip01 ', '') in BONES:
            j[k], r[k] = L[:3, 3]/100, m
        else:
            face[b.replace('Bip01 ', '')] = L[:3, 3]/100
    v = v@whole[:3, :3].T+whole[:3, 3]
    nm = np.linalg.inv(whole[:3, :3])
    n = n@nm
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    # One corner where place, normal and picture agree.
    key = np.concatenate([corner[:, None], np.rint(n*500), np.rint(uv*8192), part[np.arange(len(corner))//3, None]], 1).astype(np.int64)
    _, first, t = np.unique(key, axis=0, return_index=True, return_inverse=True)
    src = corner[first]
    out = dict(name=name, v=v[src]/100, n=n[first], uv=np.stack([uv[first, 0], 1-uv[first, 1]], 1), part=part[first//3], t=t.reshape(-1, 3), w=W[src]/W[src].sum(1, keepdims=True),
               j=j, r=r, face=face, src=src, shapes={}, more=more)
    bs = next((d for _, d, _ in s.under(g, 'Deformer') if d.p[2] == 'BlendShape'), None)
    if bs is not None and shapes:
        for c, ch, _ in s.under(bs.p[0], 'Deformer'):
            for _, sh, _ in s.under(c, 'Geometry'):
                q = s.title(sh)
                if q in SHAPES and sh.one('Indexes') is not None:
                    d = np.zeros((len(v), 3))
                    d[sh.get('Indexes')] = sh.get('Vertices').reshape(-1, 3)@whole[:3, :3].T/100
                    out['shapes'][q] = d[src]
    at.parent.mkdir(parents=True, exist_ok=True)
    pickle.dump(out, open(at, 'wb'), 4)
    return out


def picture(name, what):
    """One of an avatar's pictures as numbers 0..1, h w 4; None if it has none. what: body_color, head_normal ..."""
    from PIL import Image
    f = [q for q in sorted((find(name)/'Textures').glob('*.tga')) if f'_{what}' in q.stem and 'wr' not in q.stem and (what.startswith('opacity') or 'glasses' not in q.stem)]
    if not f:
        return None
    return np.asarray(Image.open(min(f, key=lambda q: len(q.stem))).convert('RGBA'), np.float32)/255


def names(*kinds):
    return sorted(d.name for k in kinds or ('Adults', 'Children', 'Professions') for d in (PACK/'Avatars'/k).iterdir())


# ------------------------------------------------------------------------------------------------- captured motion
def clip_file(name):
    for k in ('static', 'xy', 'xyz'):
        p = PACK/'Animations'/f'all_animations_max_motextr_{k}'/f'{name}.max.fbx'
        if p.exists():
            return p
    raise KeyError(name)


def motion(name, work, fps=30):
    """Turns (frames, 30, 3, 3) and places (frames, 30, 3) of our joints in the room, metres."""
    at = Path(work)/'captured'/f'{name}.npz'
    if at.exists():
        d = np.load(at)
        return d['g'], d['p']
    s = fbx.Scene(clip_file(name))
    models = {i: n for i, n in s.o.items() if n.name == 'Model'}
    curves, end = {}, 0
    for i, n in s.o.items():
        if n.name != 'AnimationCurveNode':
            continue
        to = [(b, how) for b, how in s.up.get(i, []) if b in models]
        if not to:
            continue
        b, how = to[0]
        for _, c, axis in s.under(i, 'AnimationCurve'):
            t = c.get('KeyTime')/fbx.TICKS
            curves[b, how, 'XYZ'.index(axis[-1])] = t, c.get('KeyValueFloat').astype(float)
            end = max(end, t[-1])
    N = int(round(end*fps))+1
    time = np.arange(N)/fps
    done = {}

    def world(i):
        if i in done:
            return done[i]
        m, p = models[i], models[i].props()
        up = s.parent(i)
        G, P = world(up) if up else (np.tile(np.eye(3), (N, 1, 1)), np.zeros((N, 3)))

        def track(prop, rest):
            base = p.get(prop, rest)
            return np.stack([np.interp(time, *curves[i, prop, a]) if (i, prop, a) in curves else np.full(N, float(base[a])) for a in range(3)], 1)
        T, E = track('Lcl Translation', [0, 0, 0]), track('Lcl Rotation', [0, 0, 0])
        R = fbx.euler(E[:, 0], E[:, 1], E[:, 2])
        if 'PreRotation' in p and p.get('RotationActive', 0):
            R = fbx.euler(*p['PreRotation'])@R
        if 'PostRotation' in p and p.get('RotationActive', 0):
            R = R@fbx.euler(*p['PostRotation']).T
        done[i] = G@R, P+np.einsum('nij,nj->ni', G, T)
        return done[i]
    g, x = np.zeros((N, 30, 3, 3)), np.zeros((N, 30, 3))
    for i, m in models.items():
        k = s.title(m).replace('Bip01 ', '')
        if k in BONES:
            g[:, BONES.index(k)], x[:, BONES.index(k)] = world(i)
    x /= 100
    at.parent.mkdir(parents=True, exist_ok=True)
    np.savez_compressed(at, g=g.astype('f4'), p=x.astype('f4'))
    return g, x
