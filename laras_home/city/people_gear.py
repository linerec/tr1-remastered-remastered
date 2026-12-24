"""Hats, spectacles, bags and tools for the people out of the pack: some of the pack's own, freed of their lettering, some
of people_things.py, fitted to these heads and shoulders. Hats are measured from the joint of the head."""
import math

import numpy as np
from scipy.spatial import cKDTree

import people_atlas as A
import people_cloth as C
import people_cut as K
import people_dye as D
import people_layers as L
import people_motion as M
import people_press as P
import people_things as G
import rocketbox as X

SKULL = np.array([[0, 1.668, -.008], [.084, .122, .108]])     # its middle and half its size
OLD_EYE = np.array([0, 1.6484, .0606])                      # where people_things.py takes the eyes to be
PLAIN = dict(uv=None)


class Skull:
    """The head people_things.py fits its hats to, taken from one of ours: moved so that the eyes lie where it has them."""

    def __init__(self, a, scale, room=1.10):
        eye = (a['face']['LEye']+a['face']['REye'])/2
        self.eye, self.k = eye-a['j'][5], scale
        m = (a['part'] == 1) & (a['v'][:, 1] > a['j'][5][1]-.02)
        v, n = (a['v'][m]-eye)/scale+OLD_EYE, a['n'][m]
        off = (np.abs(v[:, 0]) > .0745) & (v[:, 1] < 1.70) & (np.abs(v[:, 2]) < .05)         # ears
        off |= (((v-SKULL[0])/SKULL[1])**2).sum(1) > room**2                                 # and hair that is tied behind
        self.v, self.n, self.room = v[~off], n[~off], room
        self.tree = cKDTree(self.v)

    def out(self, d, off):
        """From outside inwards: there are eyes and a mouth in there. Then a little smoother, as wool is."""
        a, b = (d/SKULL[1]), (G.MID-SKULL[0])/SKULL[1]
        aa, ab = (a*a).sum(-1), (a*b).sum(-1)
        far = (np.sqrt(ab**2-aa*((b*b).sum()-self.room**2))-ab)/aa+off
        r = far.copy()
        off = np.broadcast_to(off, r.shape)
        for _ in range(40):
            p = (G.MID+d*r[..., None]).reshape(-1, 3)
            e, i = self.tree.query(p, k=6)
            w = 1/(e+.004)
            s = ((((p[:, None]-self.v[i])*self.n[i]).sum(-1)*w).sum(1)/w.sum(1)).reshape(r.shape)
            r = np.minimum(r-np.clip(s-off, -.006, .006)*.8, far)
        for _ in range(2):
            r[1:-1] = np.maximum(r[1:-1], (r[:-2]+r[2:]+2*r[1:-1])/4)
            r[0] = r[-1] = max(r[0], (r[1]+r[-2]+2*r[0])/4)
        return G.MID+d*r[..., None]

    def lifted(self, lods, gap=.0025):
        """Few triangles cut corners that hair stands out of: the three corners of each go out until none does."""
        q = self.v[(self.v[:, 1] > 1.655) | (self.v[:, 1] > 1.58) & (self.v[:, 2] < .02)]-G.MID
        out = []
        for l in lods:
            v, t = l[0]-G.MID, l[5]
            for _ in range(6):
                a, e, f = v[t[:, 0]], v[t[:, 1]]-v[t[:, 0]], v[t[:, 2]]-v[t[:, 0]]
                h = np.cross(q[:, None], f[None])
                d = (e*h).sum(-1)
                d = np.where(np.abs(d) < 1e-9, 1e-9, d)
                u = -(a*h).sum(-1)/d
                k = np.cross(-a, e)
                w = (q[:, None]*k).sum(-1)/d
                far = (f*k).sum(-1)/d                       # in lengths of q: under 1 the hair is outside
                far[(u < 0) | (w < 0) | (u+w > 1) | (far < .5)] = -1
                i = far.argmax(1)
                far = far.max(1)
                more = 1+gap/np.linalg.norm(q, axis=1)-far
                bad = (far > 0) & (more > 0)
                if not bad.any():
                    break
                push = np.zeros(len(v))
                for c in range(3):
                    np.maximum.at(push, t[i[bad], c], more[bad])
                at = K.welded(v, t)
                one = np.zeros(at.max()+1)
                np.maximum.at(one, at, push)
                v = v*(1+one[at])[:, None]
            out.append([v+G.MID]+list(l[1:]))
        return out

    def place(self, lods):
        """From where they were made to round the joint of the head."""
        out = []
        for l in lods:
            v = (l[0]-OLD_EYE)*self.k+self.eye
            out.append([v]+list(l[1:]))
        return out


def shouldered(lods, body, ref):
    """A bag's strap over these shoulders: people_things.py made it for others. ref: dressed avatars it must lie on, all of
    them."""
    j = body.j
    wide, high = abs(j[7, 0])/.165, (j[7, 1]+.02)/1.42
    under = K.Under(ref)
    back = lods[0][0][:, 2].min() < -.25                    # on the back a strap comes out of the bag
    out = []
    for l in lods:
        q = l[0]*[min(1., wide), high, 1.]
        q[:, 2] += (j[7, 2]+.02)*.6
        # What goes over the shoulder lies on it; from there it hangs.
        q = under.over(q, l[5], .007, down=(l[6] == 1)*C.ease(q[:, 1], j[7, 1]-.17, j[7, 1]-.08)*(C.ease(q[:, 2], -.16, -.10) if back else 1))
        # A strap goes with the cloth under it, the bag with the back.
        far, w, n = under.beside(q)
        k = ((l[6] == 1)*(1-C.ease(far, .015, .04)))[:, None]
        nn = l[1]*(1-k)+n*k
        out.append([q, nn/np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-6), l[2], l[3]*(1-k)+np.concatenate([w, np.zeros((len(q), G.SLOTS-30))], 1)*k]+list(l[4:]))
    return out


# ------------------------------------------------------------------------------------------------- the pack's own
def chequers(c, box, square=21):
    """Three rows of black and white squares along the band of a cap."""
    x0, y0, x1, y1 = (int(q*c.shape[0]) for q in box)
    y, x = np.mgrid[y0:y1, x0:x1]
    mid = (y1-y0)/2
    row = np.floor((y-y0-mid)/square+1.5)
    on = (row >= 0) & (row < 3)
    white = (np.floor(x/square)+row) % 2 == 0
    c[y0:y1, x0:x1] = np.where(on[..., None], np.where(white[..., None], .72, .02), .02)
    return c


def layer(shop):
    """The picture they share and their meshes: police and warden (caps), baseball, helmet, tools."""
    items, light, parts, flat, todo = [], {}, {}, {}, []

    def part_of(name, which):
        a = shop.a[name]
        t = a['t'][a['part'][a['t'][:, 0]] == 3+a['more'].index(which)]
        return K.take(a, t)

    def add(key, m, c, ids, n, k=1.):
        q = L.isles_of(m['uv'], m['t'], key, k)
        todo.append((key, m, len(items), len(q)))
        items.extend(q)
        light[key], parts[key], flat[key] = c, ids, n
    # A cap with a flat top, twice.
    a = shop.a['Security_Male_01']
    p = shop.apart('Security_Male_01')
    f = shop.face('Security_Male_01', p)
    on = p['head']['t'][f.tag == 4]
    cap = K.take(dict(p['head'], shapes={}, w=p['head']['w'][:, :30]), on)
    src = P.linear(X.picture('Security_Male_01', 'head_color')[..., :3])
    band = (.345, .940, .999, .999)
    for key in ('police', 'warden'):
        c = src.copy()
        ids = np.full((512, 512), D.OUTER)
        if key == 'police':
            chequers(c, band)
            ids[int(.940*512):] = D.ASIS
        else:
            ids[int(.940*512):] = D.TRIM
            y0 = int(.940*2048)
            c[y0:] = c[y0:]*.25+.75*c[y0:].mean((0, 1))
        w, born = D.washed(P.smaller(c, 1024), np.repeat(np.repeat(ids, 2, 0), 2, 1), np.ones((1024, 1024), bool))
        k = np.repeat(np.repeat(ids, 2, 0), 2, 1)
        full = np.where((k == D.ASIS)[..., None], P.smaller(c, 1024), w/4)
        add(key, cap, np.dstack([full, np.full(full.shape[:2], .55, np.float32)]), ids, X.picture('Security_Male_01', 'head_normal')[..., :2], .8)
    c = P.linear(X.picture('Security_Female_01', 'hat_color')[..., :3])
    n = X.picture('Security_Female_01', 'hat_normal')[..., :2]
    c, n = D.clean(c, (.52, .73, .68, .85), (.17, 0)), D.clean(n, (.52, .73, .68, .85), (.17, 0))
    m = part_of('Security_Female_01', 'hat')
    w = c/c[int(.75*c.shape[0]), int(.3*c.shape[1])].mean()
    square = lambda q: np.repeat(q, 2, 0) if q.shape[1] == 2*q.shape[0] else q
    add('baseball', m, square(np.dstack([np.clip(w, 0, 4)/4, np.full(w.shape[:2], .2, np.float32)]).astype(np.float32)), np.full((8, 8), D.OUTER), square(n), .55)
    c = P.linear(X.picture('Construction_Male_02', 'helmet_color')[..., :3])
    m = part_of('Construction_Male_02', 'helmet')
    lum = c.mean(-1)
    dark = lum < .10
    w = np.where(dark[..., None], c, np.clip(c/.62, 0, 4)/4)
    ids = np.where(dark, D.ASIS, D.OUTER)
    add('helmet', m, square(np.dstack([w, np.full(w.shape[:2], .8, np.float32)]).astype(np.float32)), square(ids), square(X.picture('Construction_Male_02', 'helmet_normal')[..., :2]), .6)
    c = P.linear(X.picture('Construction_Male_04', 'tools_color')[..., :3])
    c = D.clean(c, (.10, .752, .40, .815), (0, 0))
    m = part_of('Construction_Male_04', 'tools')
    add('tools', m, np.dstack([c, np.full(c.shape[:2], .4, np.float32)]).astype(np.float32), np.full((8, 8), D.ASIS), X.picture('Construction_Male_04', 'tools_normal')[..., :2], .8)
    sheet = A.Sheet(items, 1024)
    colour = sheet.bake(light)
    colour[..., :3] = np.sqrt(np.clip(colour[..., :3], 0, 1))
    out = dict(colour=colour, normal=sheet.bake(flat, size=512), parts=sheet.bake(parts, 'kind', 512).astype('u1'), meshes={}, scale=sheet.scale)
    joint = dict(police='Security_Male_01', warden='Security_Male_01', baseball='Security_Female_01', helmet='Construction_Male_02')
    for key, m, at, n_ in todo:
        m = L.relaid(m, sheet, at, n_)
        m['ao'] = np.clip(L.open_sky(m['v'], None, m['t'], (m['v'], m['n'])), .3, 1)
        if key in joint:
            m = dict(m, v=(m['v']-shop.a[joint[key]]['j'][5])*(1.07 if key == 'baseball' else 1.02), w=np.eye(G.SLOTS)[np.full(len(m['v']), G.HEAD)])
        out['meshes'][key] = L.sizes(m, (1200, 300, 60), np.zeros(len(m['v']), int))
    return out


def apron(body, a, bib):
    """A white cloth before somebody of that build: tied at the waist, hanging from there over the legs as skirts do; with a
    bib it goes up to the chest and a tape round the neck."""
    j, s = body.j, G.Solid()
    m = (a['part'] == 0) & (a['w'][:, [i for i in range(a['w'].shape[1]) if 7 <= i <= 21]].sum(1) < .3)
    v, w = a['v'][m], a['w'][m]
    waist, hem, top = j[22:30, 1].max()+.10, .50, j[3, 1]+.10
    ys = np.concatenate([np.linspace(hem, waist, 9), np.linspace(waist, top, 6)[1:] if bib else []])
    tree, rows, bones = cKDTree(v[:, :2]), [], []           # seen from the front: whatever is foremost there
    high = {}
    for y in ys:
        half = np.interp(y, [hem, waist, waist+.02, top], [.215, .165, .150, .095])
        x = np.linspace(-half, half, 11)
        near = [tree.query_ball_point((q, y), .05) for q in x]
        z = np.array([v[n, 2].max() if n else -9 for n in near])
        # an open neck has nothing there to lie on: it goes on as below
        high[y] = z = np.where(z < -1, z.max()-.03, z) if z.max() > -1 else high[max(high)]
        rows.append(np.stack([x, np.full(11, y), np.maximum(z, np.convolve(np.pad(z, 1, mode='edge'), [.25, .5, .25], 'valid'))+(.013 if y < waist+.03 else .019)], 1))
        k = np.zeros((11, G.SLOTS))
        hang, left = C.ease(waist-y, .02, .24), C.ease(x, -.11, .11)
        far, i = cKDTree(v).query(rows[-1], k=4)
        k[:, :w.shape[1]] = (w[i]*(1/(far+.01))[..., None]).sum(1)/(1/(far+.01)).sum(1)[:, None]*(1-hang)
        k[:, G.SKIRT['Left', 'front']] += hang*left
        k[:, G.SKIRT['Right', 'front']] += hang*(1-left)
        bones.append(k)
    r = np.stack(rows)
    # It hangs from the belly: never behind what is above it, and tight over the gap between the legs.
    low = [i for i, y in enumerate(ys) if y < waist-.01]
    for i in reversed(low):
        c = r[i, :, 2]
        c = np.maximum(c, r[i+1, :, 2]-.004)
        r[i, :, 2] = np.maximum(c, c.max()-.05*(np.abs(r[i, :, 0])/r[i, -1, 0])**2.4)
    s.grid(r, 'a', np.concatenate(bones), out=(0, .9, -1))
    s.q[-1][2][:] = 0
    b = np.linspace(-np.pi, np.pi, 25)                      # the tapes: round the waist, round the neck
    tree = cKDTree(v[:, [0, 2]][np.abs(v[:, 1]-waist) < .03])
    c = v[np.abs(v[:, 1]-waist) < .03][:, [0, 2]]
    ring = []
    for q in b:
        d = np.array([math.sin(q), math.cos(q)])
        ring.append(((c-c.mean(0))@d).max()+.010)
    p = np.stack([c.mean(0)[0]+np.sin(b)*ring, np.full(25, waist), c.mean(0)[1]+np.cos(b)*ring], 1)
    s.tube(p, .006, 'b', 1, 4, ends=False)
    if bib:
        n = j[4]
        x0, z0 = r[-1][0], r[-1][-1]
        s.tube([x0, [x0[0]*.95, n[1]-.03, n[2]+.055], [x0[0]*.62, n[1]+.03, n[2]-.035], [0, n[1]+.035, n[2]-.062], [z0[0]*.62, n[1]+.03, n[2]-.035], [z0[0]*.95, n[1]-.03, n[2]+.055], z0], .0045, 'b', G.CHEST, 4, ends=False)
    return s.done(None, (420, 130, 34))


def telephone(s, lods):
    """The receiver goes with the head: from the right ear to the mouth. s: a Skull."""
    a, b = np.array([-.092, 1.648, -.004]), np.array([-.058, 1.580, .082])
    y = (a-b)/np.linalg.norm(a-b)
    x = np.cross(y, [0, 0, 1.])
    x /= np.linalg.norm(x)
    R = np.stack([x, y, np.cross(x, y)], 1)
    out = []
    for l in lods:
        l = list(l)
        v = l[0]*[1, 1, -1]
        l[0], l[1] = v@R.T+(a+b)/2, (l[1]*[1, 1, -1])@R.T
        l[3] = np.zeros_like(l[3])
        l[3][:, G.HEAD] = 1
        out.append(l)
    return s.place(out)


def raised(lods, reel, acts):
    """A camera as it is held before the eye: upright then, not when the hand holds a glass."""
    from scipy.spatial.transform import Rotation as R
    body = reel.bodies['man']
    turn = lambda clip: R.from_matrix(body.pose(M.matrix(acts.piece(clip, 'man', body, reel.work)[0]), acts.piece(clip, 'man', body, reel.work)[1])[0][:, 17]).mean().as_matrix()
    k = turn('m_take_picture@2.6-4.2').T@turn('m_drink_idle@4-20')
    return [[l[0]@k, l[1]@k]+list(l[2:]) for l in lods]


def autograph(reel, acts):
    """A notebook lying open on the left hand and a pen in the right, as somebody holds them out."""
    from scipy.spatial.transform import Rotation as R
    body, s = reel.bodies['man'], G.Solid()
    q, h = acts.scene('AskName', 'man', body, reel.work)[0]
    g = body.pose(M.matrix(q), h)[0]
    ref = {}
    for hand, clip in ((9, 'm_documents_check@3-9'), (17, 'm_drink_idle@4-20')):        # hands_up() of people97.py
        ref[hand] = R.from_matrix(body.pose(M.matrix(acts.piece(clip, 'man', body, reel.work)[0]), acts.piece(clip, 'man', body, reel.work)[1])[0][:, hand]).mean().as_matrix()
    k = {j: R.from_matrix(g[:, j]).mean().as_matrix()@ref[j].T for j in (9, 17)}
    s.box((-.085, .002, -.035), (.055, .008, .165), 'red', G.HOLDL).box((-.080, .008, -.030), (.050, .014, .160), 'paper', G.HOLDL)
    for e in s.q:
        e[2] = np.zeros_like(e[2])                          # nothing written on it yet
    s.tube([[.020, -.010, .045], [.0, .045, -.045]], .0052, 'black', G.HOLDR, 6)
    s.tube([[.0225, -.0165, .056], [.020, -.010, .045]], [.0015, .0050], 'chrome', G.HOLDR, 6)
    for e in s.q:
        t = k[9 if e[5] == G.HOLDL else 17]
        e[0], e[1] = e[0]@t, e[1]@t
    return s.done(None, (200, 90, 30))


def tools(reel, acts):
    """What goes with the jobs, in the order city_people.cpp counts them. A broom, a snow shovel, a guitar and a stretcher
    lie between both hands (the renderer sees to that): y goes from the lower hand to the upper one, or along the neck;
    the others lie in a hand as it is held in that act."""
    from scipy.spatial.transform import Rotation as R
    body, o = reel.bodies['man'], {}
    hold = {}
    for hand, clip in ((9, 'm_documents_check@3-9'), (17, 'm_drink_idle@4-20')):        # hands_up() of people97.py
        hold[hand] = R.from_matrix(body.pose(M.matrix(acts.piece(clip, 'man', body, reel.work)[0]), acts.piece(clip, 'man', body, reel.work)[1])[0][:, hand]).mean().as_matrix()

    def lies(s, act, part=(0., 1.)):
        """Things made as somebody stands who does this, about the crook of the hand: into the hand's own axes."""
        q, h = acts.done(act, 'man', body, reel.work)
        n = len(q)
        g = body.pose(M.matrix(q), h)[0][int(part[0]*n):max(int(part[1]*n), 1)]
        for e in s.q:
            j = 9 if e[5] == G.HOLDL else 17
            t = R.from_matrix(g[:, j]).mean().as_matrix()@hold[j].T
            e[0], e[1] = e[0]@t, e[1]@t
        return s

    def plain(s):
        for e in s.q:
            e[2] = np.zeros_like(e[2])
        return s
    s = G.Solid()
    for x in (-.28, .28):
        s.tube([[x, 0, -.08], [x, 0, 2.58]], .017, 'chrome', G.HOLDR, 6)
        for z in (.55, 1.95):
            s.tube([[x, 0, z], [x, -.12, z]], .012, 'black', G.HOLDR, 5)
    z, x = np.linspace(.32, 2.20, 9), np.linspace(-.28, .28, 7)
    s.grid([[[a, .012-.055*(1-(a/.28)**2), b] for b in z] for a in x], 'cream', G.HOLDR, out=(0, -5, 1.2))
    s.pillow((-.17, .0, 1.86), (.17, .075, 2.14), 'paper', G.HOLDR, square=4.)
    o['stretcher'] = plain(s).done(None, (420, 140, 40))
    s = G.Solid().box((-.050, .002, -.010), (.050, .010, .135), 'black', G.HOLDL).box((-.047, .010, -.007), (.047, .015, .132), 'paper', G.HOLDL)
    s.tube([[.012, -.012, .040], [-.012, .060, -.050]], .0045, 'black', G.HOLDR, 6)
    o['notebook'] = plain(lies(s, 'WriteDown')).done(None, (140, 70, 24))
    s = G.Solid().tube([[.012, -.030, .040], [-.012, .070, -.040]], .0045, 'black', G.HOLDR, 6)
    o['pen'] = plain(lies(s, 'Sign', (.3, .7))).done(None, (24, 16, 8))
    s = G.Solid().pillow((-.055, -.030, .005), (.055, .045, .030), 'brown', G.HOLDL, square=5.).box((-.035, -.001, .005), (.035, .001, .145), 'cream', G.HOLDR)
    o['purse'] = plain(lies(s, 'Pay', (.45, .85))).done(None, (160, 70, 20))
    s = G.Solid().tube([[0, -.94, 0], [0, .62, 0]], .013, 'brown', G.HOLDR, 7).box((-.19, -.975, -.030), (.19, -.925, .030), 'brown', G.HOLDR).box((-.185, -1.03, -.024), (.185, -.972, .024), 'black', G.HOLDR, taper=.8)
    o['broom'] = plain(s).done(None, (120, 60, 24))
    o['cloth'] = plain(G.Solid().pillow((-.075, -.020, .010), (.075, .055, .045), 'cream', G.HOLDR, square=3.)).done(None, (90, 40, 14))
    # A guitar: two rounds of wood, a hole, a neck.
    a = np.linspace(0, 2*np.pi, 29)
    edge = []
    for t in a:
        r = max(.185-.0*t, 0)
        y, w = -math.cos(t)*.245, math.sin(t)
        half = .188*math.exp(-((y+.105)/.150)**4)+.140*math.exp(-((y-.120)/.115)**4)
        edge.append((min(half, .19)*np.sign(w)*min(1, abs(w)*2.2), y))
    e = np.array(edge)
    rim = lambda k, z: np.stack([e[:, 0]*k, (e[:, 1]+.01)*k-.01, np.full(29, z)], 1)
    s = G.Solid().grid(np.stack([rim(1, -.045), rim(1, .045)], 1), 'brown', G.HOLDR, out=(0, 0, 0), close=True)
    s.grid(np.stack([rim(0, .046), rim(.5, .048), rim(1, .045)], 1), 'cream', G.HOLDR, out=(0, 0, -2), close=True)
    s.grid(np.stack([rim(0, -.052), rim(1, -.045)], 1), 'brown', G.HOLDR, out=(0, 0, 2), close=True)
    s.add(np.concatenate([[[0, .05, .0495]], np.stack([np.sin(a)*.046, .05+np.cos(a)*.046, np.full(29, .0495)], 1)]), [(0, 2+i, 1+i) for i in range(28)], 'black', G.HOLDR)
    s.box((-.024, .20, .030), (.024, .66, .056), 'brown', G.HOLDR).box((-.034, .66, .022), (.034, .80, .042), 'brown', G.HOLDR).box((-.045, -.135, .046), (.045, -.115, .058), 'black', G.HOLDR)
    o['guitar'] = plain(s).done(None, (420, 140, 36))
    s = G.Solid().tube([[0, -.66, 0], [0, .52, 0]], .015, 'brown', G.HOLDR, 7).tube([[-.06, .52, 0], [.06, .52, 0]], .014, 'black', G.HOLDR, 6)
    s.grid([[[x*.21, -.62-y*.40, .012+.05*y*(1-y)*2+.035*x*x] for y in (0, .25, .5, .75, 1.)] for x in (-1, -.5, 0, .5, 1)], 'chrome', G.HOLDR, out=(0, -.8, 3))
    o['snowshovel'] = plain(s).done(None, (150, 70, 24))
    a = np.linspace(0, 2*np.pi, 21)
    s = G.Solid().grid(np.stack([np.stack([np.cos(a)*r, np.full(21, y), np.sin(a)*r+.03], 1) for r, y in ((0, .020), (.185, .020), (.200, .036), (.205, .034), (.190, .012), (0, .012))], 1), 'chrome', G.HOLDL, close=True, out=(0, -4, 0))
    for x, z in ((-.07, .06), (.075, .0)):
        s.grid(np.stack([np.stack([np.cos(a)*r+x, np.full(21, y), np.sin(a)*r+z], 1) for r, y in ((0, .024), (.034, .024), (.040, .100), (.036, .098), (0, .090))], 1), 'paper', G.HOLDL, close=True)
    o['tray'] = plain(lies(s, 'Tray')).done(None, (420, 130, 34))
    return o


def newspaper():
    """Held open between the two hands."""
    s = G.Solid()
    rows, w = [], []
    for u in np.linspace(0, 1, 9):
        z = .030+.055*(1-abs(2*u-1))**.7
        for y in np.linspace(-.20, .20, 5):
            rows.append((0, y, z+.012*math.sin(u*9)*(y > .1)))
            q = np.zeros(G.SLOTS)
            q[G.HANGL], q[G.HANGR] = 1-u, u
            w.append(q)
    p = np.array(rows).reshape(9, 5, 3)
    x = p.copy()
    x[..., 0] = np.linspace(.3, -.3, 9)[:, None]
    s.grid(x, 'paper', np.array(w), out=(0, 0, 9))
    s.q[-1][0] = p.reshape(-1, 3)
    return s.done(None, (64, 32, 12))
