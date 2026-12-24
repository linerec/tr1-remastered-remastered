"""The dogs of Kingsmere: a middling mongrel out of balls and bones, on the joints the people have."""
import numpy as np

import people_body as B
import people_cloth as C
import people_motion as M
import people_things as G
from people_layers import open_sky


def dog_figure():
    f = B.Figure(np.zeros((77, 3)), B.base().names, np.tile(np.eye(3), (77, 1, 1)))
    place = {'Hips': (0, .47, -.26), 'Spine1': (0, .48, -.16), 'Spine2': (0, .48, -.05), 'Chest': (0, .47, .07), 'Neck1': (0, .52, .21), 'Head': (0, .64, .31)}
    for s, x in (('Left', 1), ('Right', -1)):
        place.update({s+'Shoulder': (x*.03, .50, .15), s+'Arm': (x*.075, .40, .19), s+'ForeArm': (x*.080, .27, .12), s+'Hand': (x*.080, .085, .135), s+'HandMiddle1': (x*.080, .03, .150), s+'HandMiddle3': (x*.080, .02, .185),
                      s+'HandThumb1': (x*.080, .05, .14), s+'HandThumb2': (x*.080, .04, .15), s+'Leg': (x*.070, .43, -.27), s+'Shin': (x*.085, .27, -.20), s+'Foot': (x*.085, .135, -.33), s+'ToeBase': (x*.085, .03, -.29)})
    for n, p in place.items():
        f.j[f.ix[n]] = p
    return f


def dog_mesh():
    """A middling mongrel, one piece out of balls and bones. Its coat, eyes, nose and collar are painted by the renderer,
    which knows where on this dog each spot is (city_people_shaders.h, the dog's zone)."""
    f = dog_figure()
    s = C.Space((-.18, -.02, -.60), (.18, .80, .52), .006)

    def bone(a, b, ra, rb):
        a, b = np.array(a, float), np.array(b, float)
        d = b-a
        t = np.clip(((s.p-a)@d)/(d@d), 0, 1)
        return np.linalg.norm(s.p-a-t[..., None]*d, axis=-1)-(ra+(rb-ra)*t)

    def egg(c, r, tilt=0.):
        q = s.p-np.array(c, float)
        y, z = q[..., 1]*np.cos(tilt)+q[..., 2]*np.sin(tilt), q[..., 2]*np.cos(tilt)-q[..., 1]*np.sin(tilt)
        return (np.sqrt((q[..., 0]/r[0])**2+(y/r[1])**2+(z/r[2])**2)-1)*min(r)
    # In turn: how round it runs into what is there, and what.
    q = [(0, egg((0, .475, .10), (.086, .122, .15))), (.05, egg((0, .487, -.04), (.090, .108, .17))), (.05, egg((0, .505, -.17), (.074, .080, .14))), (.05, egg((0, .488, -.27), (.084, .092, .11))),
         (.05, bone((0, .53, .13), (0, .630, .27), .080, .058)), (.03, egg((0, .668, .312), (.058, .056, .070))), (.022, bone((0, .643, .36), (0, .630, .455), .037, .025)), (.012, bone((0, .616, .35), (0, .606, .435), .027, .017)),
         (.02, bone((0, .53, -.33), (0, .57, -.43), .028, .022)), (.02, bone((0, .57, -.43), (0, .635, -.50), .022, .017)), (.015, bone((0, .635, -.50), (0, .71, -.525), .017, .006))]
    for x in (1, -1):
        q += [(.04, bone((x*.052, .47, .15), (x*.078, .29, .12), .060, .034)), (.02, bone((x*.078, .29, .12), (x*.080, .085, .135), .030, .018)), (.012, bone((x*.080, .080, .135), (x*.080, .024, .170), .019, .022)),
              (.045, bone((x*.052, .455, -.27), (x*.085, .275, -.205), .080, .038)), (.02, bone((x*.085, .275, -.205), (x*.085, .135, -.328), .034, .018)), (.012, bone((x*.085, .135, -.328), (x*.085, .035, -.295), .018, .018)),
              (.012, bone((x*.085, .030, -.295), (x*.085, .022, -.262), .019, .021)), (.008, egg((x*.066, .672, .296), (.011, .046, .031), .25))]
        q += [(.006, egg((x*c+t*.0125, .015, z+.004*(abs(t) < 2)), (.0085, .012, .014))) for c, z in ((.080, .186), (.085, -.244)) for t in (-1.6, -.55, .55, 1.6)]
    g = q[0][1]
    for k, e in q[1:]:
        g = C.merge(e, g, k)
    v, t = s.skin(g.astype(np.float32))
    v = C.relax(v, t, 1)
    v[:, 1] = np.maximum(v[:, 1], .003)
    n = C.normals(v, t)
    J = f.j[M.sources(f.names)]
    # Each corner goes with the bones it is nearest to.
    seg = [(0, 1), (1, 2), (2, 3), (3, 4), (4, 5), (5, None), (7, 8), (8, 9), (9, 10), (15, 16), (16, 17), (17, 18), (22, 23), (23, 24), (24, 25), (26, 27), (27, 28), (28, 29)]
    d = []
    for a, b in seg:
        e = (J[b] if b is not None else J[a]+[0, -.03, .16])-J[a]
        u = np.clip(((v-J[a])@e)/(e@e), 0, 1)
        dist = np.linalg.norm(v-J[a]-u[:, None]*e, axis=1)
        d.append(dist*(1.4 if a in (0, 1, 2, 3) else 1.)*(1-.0*u))
    d = np.array(d).T
    w = np.zeros((len(v), G.SLOTS))
    k = np.exp(-(d-d.min(1, keepdims=True))/.012)
    for i, (a, _) in enumerate(seg):
        w[:, a] += k[:, i]
    w = C.relax(w/w.sum(1, keepdims=True), t, 6)
    ao = np.clip(open_sky(v, n, t), .12, 1)
    zone = np.full(len(v), G.ZONES['dog'])
    uv = np.zeros((len(v), 2))
    out = []
    near = (v[:, 2] > .33)*.10+(v[:, 1] < .05)*.05          # the face keeps more of its corners
    for c in (4200, 1000, 240, 60):
        a = np.concatenate([n*.10, near[:, None]*v*4], 1)
        q_ = C.fewer(v, t, a, 1., c)
        if len(q_) > c*1.2:
            q_ = C.fewer(v, t, a*.2, 1., c, options=32)
        out.append(G.take(v, n, uv, w, ao, q_, zone))
    return out
