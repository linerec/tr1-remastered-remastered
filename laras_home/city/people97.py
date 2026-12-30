"""The people of Kingsmere in 1997: people.trp and people.tex, which src/city_people.cpp draws.

    run.py people97 OUT_FOLDER WORK_FOLDER

The figures are Microsoft Rocketbox avatars (MIT, ROCKETBOX-LICENSE.txt), read by rocketbox.py. people_cut takes them apart
at the neck so that any head goes on any body, people_dye and people_face wash the colour out of cloth, skin and hair,
people_layers bakes that into one layer of the pictures for each body and head, people_gear has the hats and bags,
people_motion the clips, people_cast says who is used in which colours and people_looks puts the persons together.
"""
import math
import struct
import sys
from multiprocessing import Pool
from pathlib import Path
from random import Random

import numpy as np

import limbs
import people_cloth as C
import people_acts as T
import people_dog as W
import people_gear as E
import people_gown as N
import people_ground as O
import people_layers as L
import people_looks as Q
import people_motion as M
import people_press as P
import people_things as G
import rocketbox as X
from people_cast import BODIES, FACES, HEADS
from people_looks import FIGURES, LOOK

VERTEX = np.dtype([('p', '<i2', 4), ('n', 'i1', 4), ('uv', '<u2', 2), ('bone', 'u1', 4), ('weight', 'u1', 4)])
MESH = np.dtype([('first', '<u4', 4), ('count', '<u4', 4), ('base', '<u4', 4), ('hair', '<u4'), ('r', '<f4'), ('pad', '<u4', 2)])
CLIP = np.dtype([('row', '<u4'), ('rows', '<u4'), ('fps', '<f4'), ('stride', '<f4'), ('cycles', '<f4'), ('flags', '<u4'), ('pad', '<u4', 2)])
KIND = np.dtype([('name', 'S16'), ('first', '<u4'), ('count', '<u4')])


class Book:
    """Meshes on their way into the file. Those with moves of the face come first."""

    def __init__(self):
        self.v, self.i, self.mesh, self.names, self.mien = [], [], [], {}, []
        self.nv = self.ni = 0

    def store(self, name, lods, hair=False, miens=None):
        """lods: v n uv w ao t zone, finest first; w: corner x SLOTS. miens: for each of the first lods corner x 10 x 3."""
        m = np.zeros((), MESH)
        m['hair'] = hair
        for k, (v, n, uv, w, ao, t, zone) in enumerate(lods):
            w = np.asarray(w, float)
            if w.shape[1] < G.SLOTS:
                w = np.concatenate([w, np.zeros((len(w), G.SLOTS-w.shape[1]))], 1)
            o = np.argsort(-w, axis=1)[:, :4 if k == 0 else 3 if k == 1 else 2]
            q = np.take_along_axis(w, o, 1)
            q /= q.sum(1, keepdims=True)
            b = np.floor(q*255+.5).astype(int)
            b[:, 0] += 255-b.sum(1)
            x = np.zeros(len(v), VERTEX)
            p = np.rint(np.asarray(v)*12000).astype(int)
            assert np.abs(p).max() < 32768, (name, np.abs(v).max())
            x['p'][:, :3] = p
            u = np.rint(np.clip(ao, 0, 1)*255).astype(int) | np.asarray(zone).astype(int) << 8
            x['p'][:, 3] = u.astype(np.uint16).view(np.int16)
            x['n'][:, :3] = np.rint(np.asarray(n)/np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)*127)
            x['uv'] = np.rint(np.clip(uv, 0, 1)*65535)
            x['bone'][:, :o.shape[1]], x['weight'][:, :o.shape[1]] = o, np.clip(b, 0, 255)
            t = np.asarray(t).astype('<u2').ravel()
            assert len(v) < 65536
            m['first'][k], m['count'][k], m['base'][k] = self.ni, len(t), self.nv
            m['r'] = max(m['r'], np.linalg.norm(v, axis=1).max())
            if miens is not None:
                assert self.nv == sum(len(e) for e in self.mien), name
                self.mien.append(miens[k] if k < len(miens) else np.zeros((len(v), 10, 3)))
            self.v.append(x)
            self.i.append(t)
            self.nv += len(x)
            self.ni += len(t)
        self.names[name] = len(self.mesh)
        self.mesh.append(m)

    def moves(self):
        """What the card reads for a corner: thirty signed bytes, 3 cm the most, and two free."""
        d = np.concatenate(self.mien).reshape(-1, 30)
        b = np.zeros((len(d), 32), 'i1')
        b[:, :30] = np.rint(np.clip(d/.03, -1, 1)*127)
        return b.view('<u4')


# ------------------------------------------------------------------------------------------------- joints
# How fat goes on a joint: along it, front to back, across.
FAT = {'Pelvis': (0, .15, .13), 'Spine': (0, .30, .16), 'Spine1': (0, .26, .15), 'Spine2': (0, .12, .09), 'Neck': (0, .08, .10), 'Head': (0, .015, .02), 'Clavicle': (0, .05, .05), 'UpperArm': (0, .16, .16),
       'Forearm': (0, .11, .11), 'Hand': (0, .05, .05), 'Thigh': (0, .16, .16), 'Calf': (0, .10, .10), 'Foot': (0, 0, .04)}


def quaternion(m):
    return M.quat(np.asarray(m)[None])[0]


def hands_up(reel, sex):
    """For each hand what makes a thing in it stand upright while it holds a glass (right) or a file (left)."""
    from scipy.spatial.transform import Rotation as R
    out = {}
    s = 'm' if sex in ('man', 'boy') else 'f'
    like = 'man' if s == 'm' else 'woman'
    body = reel.bodies[like]
    for hand, clip in ((9, 'm_documents_check@3-9'), (17, s+'_drink_idle@4-20')):
        q, h = T.piece(clip, like, body, reel.work)
        out[hand] = R.from_matrix(body.pose(M.matrix(q), h)[0][:, hand]).mean().as_matrix().T
    return out


def figure_rows(body, up=None):
    """The renderer's joints of a figure: SLOTS x (offset, three rows)."""
    o = np.zeros((G.SLOTS, 4, 4))
    J, R = body.j, body.rest
    for i in range(30):
        if i:
            o[i, 0, :3] = body.off[i]
        o[i, 1:, :3], o[i, 1:, 3] = R[i].T, -R[i].T@J[i]
    for i in (30, 31, 32, 34):                              # what hangs, hats, what stands on the ground
        o[i, 1:, :3] = np.eye(3)
    for (s, _), i in G.SKIRT.items():                       # hang from the hip; off: how the leg hangs on the dummy
        a, b, c = ((22, 23, 24) if s == 'Left' else (26, 27, 28))
        o[i, 1:, :3], o[i, 1:, 3] = np.eye(3), -J[a]
        d, e = J[b]-J[a], J[b]*.65+J[c]*.35-J[a]
        o[i, 0] = math.atan2(d[2], -d[1]), math.atan2(e[2], -e[1]), math.asin(d[0]/np.linalg.norm(d)), 0
    for i, h, f in ((30, 9, 10), (31, 17, 18)):             # what hangs from a hand hangs from the crook of the fingers
        palm = J[f]*.6+J[f+1]*.4+(J[f+2]-J[f])*.15
        o[i, 0, :3], o[i, 0, 3] = R[h].T@(palm-J[h]), .22
    for i, h in ((G.HOLDL, 9), (G.HOLDR, 17)):
        o[i, 0, :3] = o[30 if h == 9 else 31, 0, :3]
        o[i, 1] = quaternion(up[h]) if up else (0, 0, 0, 1)
    o[33, 1:, :3], o[33, 1:, 3] = R[3].T, -R[3].T@J[3]
    o[34, 0] = quaternion(R[5])
    o[35, 0] = body.like, 0, 0, 0
    o[35, 1] = quaternion(R[0])
    o[35, 2, :3] = R[5].T@[0, 0, 1.]
    return o


def dog_rows(f):
    o = np.zeros((G.SLOTS, 4, 4))
    J = f.j[M.sources(f.names)]
    o[:35, 1:, :3] = np.eye(3)
    for i in range(30):
        if i:
            o[i, 0, :3] = J[i]-J[X.PARENT[i]]
        o[i, 1:, 3] = -J[i]
    o[34, 0] = o[35, 1] = 0, 0, 0, 1
    o[35, 0], o[35, 2] = (1, 0, 0, 0), (0, 0, 1, 0)
    return o


def fat_rows():
    o = np.zeros((G.SLOTS, 4, 4))
    for i, n in enumerate(X.BONES):
        o[i, 0, :3] = FAT.get(n.split(' ')[-1], (0, 0, 0))
    return o


def true_step(rows, b, hips):
    """How far a figure really gets with the double step of a clip made for somebody else, against them: measured on its
    planted feet, as the renderer turns its joints (city_people_shaders.h). hips: as the file has them."""
    g = M.matrix(b['q'])
    n = len(g)
    p, t = [hips*rows[35, 0, 0]], [g[:, 0]]
    for i in range(1, 30):
        u = X.PARENT[i]
        p.append(p[u]+t[u]@rows[i, 0, :3])
        t.append(t[u]@g[:, i])
    out = []
    for ball in (25, 29):
        z, y = p[ball][:, 2], p[ball][:, 1]
        low = np.sort(y)[max(1, n//5)]+.004
        out += [z[i]-z[i+1] for i in range(n-1) if max(y[i], y[i+1]) < low]
    return float(np.median(out)/b['step'])


# ------------------------------------------------------------------------------------------------- the pictures
def mips_of(c, cards=None):
    """Light averaged as light; hair keeps as much of itself in the distance as it has near by."""
    out = [c]
    mask = None if cards is None else cards.astype(np.float32)
    whole = 0 if cards is None or not cards.any() else (c[..., 3][cards] > .5).mean()
    while out[-1].shape[0] > 4:
        a = out[-1]
        b = np.dstack([np.sqrt(P.halve(a[..., :3]**2)), P.halve(a[..., 3])])
        if mask is not None:
            mask = P.halve(mask)
            on = mask > .5
            if on.sum() > 30 and whole:
                lo, hi = 1., 3.
                for _ in range(8):
                    k = (lo+hi)/2
                    lo, hi = (k, hi) if (b[..., 3][on]*k > .5).mean() < whole else (lo, k)
                q = b[..., 3]
                q[on] = np.minimum(1, q[on]*lo)
        out.append(b.astype(np.float32))
    return out


SHOP = None


def _start(work):
    global SHOP
    SHOP = L.Shop(work, {b.split('+')[0] for g in BODIES for b in g} | {n for h in HEADS.values() for n in [h[0], h[1], *[k for k, _ in h[2]]] if n})


def _one(job):
    what, key = job
    if what == 'head':
        return SHOP.kept('head.'+key, lambda: SHOP.head(*HEADS[key]))
    if what == 'gear':
        return SHOP.kept('gear', lambda: E.layer(SHOP))
    return SHOP.kept('body.'+key, lambda: SHOP.bodies(key.split('|')))


# ------------------------------------------------------------------------------------------------- the file
def carried(book, reel, figures, work):
    """Hats, bags and what an act puts into somebody's hands."""
    a = {n: X.avatar(n, work) for n in ('Male_Adult_07', 'Female_Adult_17', 'Male_Child_01')}
    skull = {w: E.Skull(a[n], k) for w, n, k in (('man', 'Male_Adult_07', 1.03), ('woman', 'Female_Adult_17', .97), ('child', 'Male_Child_01', .92))}
    things = G.carried()
    # An umbrella goes from the hand that holds it past the side of the face to over the head.
    for who, over in (('man', -.19), ('woman', -.27)):
        reel.clip('umbrella_up', who)
        b = reel.whole['umbrella_up', who]
        h = figures[who].pose(M.matrix(b['q']), b['hips'])[1][:, 17].mean(0)
        y = np.array([over, 2.04, .08])-h
        y /= np.linalg.norm(y)
        x = np.cross(y, [0, 0, 1.])
        x /= np.linalg.norm(x)
        R = np.stack([x, y, np.cross(x, y)], 1)
        book.store('umbrella.'+who, [[l[0]@R.T, l[1]@R.T]+list(l[2:]) for l in things['umbrella']])
    first = ['receiver', 'chips', 'paper', 'cigarette', 'shovel', 'pint', 'papers', 'camera', 'mug', 'coat_back', 'coat_front', 'coat_side', 'autograph', 'coat',
             'stretcher', 'notebook', 'pen', 'purse', 'broom', 'cloth', 'guitar', 'snowshovel', 'tray']
    things.update(E.tools(reel, T))
    things['receiver'], things['paper'] = E.telephone(skull['man'], things['receiver']), E.newspaper()
    things['camera'] = E.raised(things['camera'], reel, T)
    man = X.avatar(T.DUMMY['man'], work)
    for n, act in (('coat_back', 'HitBack'), ('coat_front', 'HitFront'), ('coat_side', 'HitSide')):
        q, h = T.fallen(act, 'man', figures['man'], work)
        things[n] = O.draped(man, figures['man'], q[-1], h[-1])
    things['autograph'], things['coat'] = E.autograph(reel, T), O.coat_in_hand()
    for n in first:                                         # city_people.cpp counts on these in a row
        book.store(n, things[n])
    things['apron'] = None
    for n, m in things.items():
        if n in first or n in ('sack', 'stereo', 'pager', 'umbrella', 'umbrella_shut'):
            continue
        if n in ('handbag', 'satchel', 'rucksack'):         # a strap lies on the one coat it is made for
            for w in (w for g in BODIES for w in g):
                if n in Q.bags_for(w):
                    a = X.avatar(w.split('+')[0], work)
                    book.store(f'{n}.{w}', E.shouldered(m, figures[Q.K.family(w)], [a]))
        elif n == 'apron':                                  # cut to those who wear one at work
            for w, bib in Q.APRONS:
                book.store(f'apron.{w}', E.apron(figures[Q.K.family(w)], X.avatar(w.split('+')[0], work), bib))
        elif n == 'pram':                                   # stands where the hands that push it are
            for who in ('man', 'woman'):
                reel.clip('stand_pram', who)
                b = reel.whole['stand_pram', who]
                p = figures[who].pose(M.matrix(b['q']), b['hips'])[1]
                h = (p[:, 9]+p[:, 17]).mean(0)/2+[0, -.03, .06]
                q = []
                for l in m:
                    k = C.ease(l[0][:, 1], .60, .95)*(l[0][:, 2] < .60)
                    q.append([l[0]+[0, 0, h[2]-.42]+k[:, None]*[0, h[1]-.98, 0]]+list(l[1:]))
                book.store('pram.'+who, q)
        else:
            book.store(n, m)
    for who, s in skull.items():
        for n, m in G.hats(s).items():
            if 'glasses' in n or n in ('shades', 'custodian', 'bowler'):
                book.store(f'{n}.{who}', s.place(m))
    for n, (_, _, ages, hat) in FACES.items():              # wool and cloth lie on the hair of the head they are made for
        if hat:
            s = E.Skull(X.avatar(n.split('.')[-1], work), skull[Q.sex_of(n)].k, 1.3 if 'old.' in n else 1.08)
            m = G.hats(s)
            for h in Q.hats_for(n):
                book.store(f'{h}.{n}', s.place(s.lifted(m[h])))
    book.store('dog', W.dog_mesh())


def build(out, work):
    jobs = [('body', '|'.join(g)) for g in BODIES]+[('head', n) for n in HEADS]+[('gear', '')]
    with Pool(4, _start, (str(work),)) as pool:
        done = pool.map(_one, jobs, chunksize=1)
    cloth, faces, gear = done[:len(BODIES)], dict(zip(HEADS, done[len(BODIES):-1])), done[-1]
    print('layers', len(cloth)+1, 'heads', len(faces), 'gear at', round(gear['scale'], 2), 'bodies at', ' '.join(f"{b['scale']:.2f}" for b in cloth), flush=True)
    figures = {}
    for f, n in M.FIGURES.items():
        figures[f] = M.Body(X.avatar(n, work), figures.get('man'))
    reel, book = M.Reel(work, figures, lambda *a: None), Book()
    layers, heads = {}, {}
    for i, (n, h) in enumerate(faces.items()):
        book.store('head.'+n, h['head'], miens=h['moves'])
        for k, (sizes, moves) in enumerate(h['kin']):
            book.store(f'head.{n}~{k}', sizes, miens=moves)
        heads[n] = i
    for i, g in enumerate(cloth):
        for n, b in g['bodies'].items():
            book.store('body.'+n, b['mesh'])
            layers[n] = i, {k: tuple(np.clip(P.srgb(v), 0, 1)*255) for k, v in b['born'].items()}
    cloth.append(N.layer(work))                             # the woman of the prologue
    book.store('body.'+N.NAME, cloth[-1]['bodies'][N.NAME]['mesh'])
    layers[N.NAME] = len(cloth)-1, {k: tuple(np.clip(P.srgb(v), 0, 1)*255) for k, v in cloth[-1]['bodies'][N.NAME]['born'].items()}
    layers['gear'] = len(cloth), {}
    for n, m in gear['meshes'].items():
        book.store(n, m)
    carried(book, reel, figures, work)
    solid = len(book.mesh)
    for n, h in faces.items():
        if 'hair_mesh' in h:
            book.store('hair.'+n, h['hair_mesh'], hair=True)
    print('meshes', len(book.mesh), 'of them hair', len(book.mesh)-solid, 'corners', book.nv, 'triangles', book.ni//3, flush=True)

    dog = W.dog_figure()
    one, two = (M.chosen(n, work/'motion', reel.soma) for n in ('walk_man', 'stand_a'))
    for n, b in M.dog_clips(reel.soma, one, two, dog).items():
        reel.add(n, b, figures['man'])
    joints = [figure_rows(figures[f], hands_up(reel, f)) for f in FIGURES[:4]]+[dog_rows(dog), fat_rows()]
    step = {'man': 1., 'woman': 1.}
    for f, like in (('boy', 'man'), ('girl', 'woman')):
        k = []
        for c in ('walk_a', 'walk_b', 'walk_child'):
            reel.clip(c, like)
            b = reel.whole[c, like]
            k.append(true_step(joints[FIGURES.index(f)], b, figures[like].kept(b['hips'])))
        step[f] = float(np.mean(k))
        print(f'a {f} gets', np.round(k, 3), 'as far as who the clip was made for')
    m = Q.Maker(book, reel, layers, heads, step)
    again = Q.everybody(m, Random(1997))
    first = len(m.rows)
    N.ancient(m, Random(1))                                 # behind everybody, so that nobody's number changes
    m.kind('ancient.f', first)
    looks, acts, worn = np.array(m.rows, LOOK), np.array(m.acts, 'u1'), np.array(m.worn(), '<u2')
    print('looks', len(looks), 'made again because somebody had it', again)
    sets = T.Sets(reel)
    sets.fill()
    bearing, bent = reel.raw(sets.bearings()), reel.raw(sets.bents())
    kinds = np.zeros(len(m.kinds)+1, KIND)
    kinds[0] = (b'', 0, next(k[1] for k in m.kinds if k[0] in Q.JOBS))       # anybody but who is at work indoors, and the dogs
    for i, k in enumerate(m.kinds):
        kinds[i+1] = (k[0].encode(), k[1], k[2])
    rows, clips = reel.done(CLIP)
    sections = [(b'VERT', np.concatenate(book.v)), (b'INDX', np.concatenate(book.i)), (b'MESH', np.array(book.mesh, MESH)), (b'BONE', np.array(joints, '<f4').reshape(-1)), (b'MOVE', rows.reshape(-1, 4)), (b'MIEN', book.moves()),
                (b'INFO', np.array([len(FIGURES), solid, bearing, len(T.ACTS), len(T.MANNERS), bent], '<u4')), (b'SETS', sets.table.reshape(-1)), (b'LOOK', looks), (b'CLIP', clips), (b'ACTS', acts.reshape(-1, 32)), (b'KIND', kinds), (b'WORN', worn)]
    size = write(out/'people.trp', sections)
    limbs.refit(out/'people.trp', out/'people.trp')          # knees and elbows bend one way only
    cloth.append(gear)
    flat = lambda q: [P.mips(h['normal'], 'plain') for h in q]
    tex = P.write(out/'people.tex', [(P.BC7, [mips_of(b['colour']) for b in cloth]), (P.BC5, flat(cloth)), (P.BC4, [P.mips(b['parts'].astype(np.float32)/7, 'kind') for b in cloth]),
                                     (P.BC7, [mips_of(h['colour'], h['cards']) for h in faces.values()]), (P.BC5, flat(faces.values()))], work/'press')
    (out/'people.looks').write_text('\n'.join(f'{i} {next(k[0] for k in reversed(m.kinds) if k[1] <= i)} {s}' for i, s in enumerate(m.said)))
    (out/'people.names').write_text('\n'.join(f'{i} {n}' for n, i in book.names.items()))
    print(f'clips {len(clips)}, rows {len(rows)}, people.trp {size/1e6:.1f} MB, people.tex {tex/1e6:.1f} MB')


def write(path, sections):
    pos, table, body = 16+24*len(sections), b'', []
    for tag, a in sections:
        raw = a.tobytes()
        pos = pos+15 & ~15
        stride = a.dtype.itemsize*(int(np.prod(a.shape[1:])) if a.ndim > 1 else 1)
        table += struct.pack('<4sIQQ', tag, stride, pos, len(raw))
        body.append((pos, raw))
        pos += len(raw)
    with open(path, 'wb') as f:
        f.write(struct.pack('<8sII', b'TRPEOP01', len(sections), 0)+table)
        for p, raw in body:
            f.write(b'\0'*(p-f.tell()))
            f.write(raw)
    return pos


if __name__ == '__main__':
    build(Path(sys.argv[1]), Path(sys.argv[2]))
