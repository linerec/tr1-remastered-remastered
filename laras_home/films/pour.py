"""From a Bag (or a list of skinned pieces) into a model of modelkit: faces turned outwards, one material a colour, pictures once."""
import numpy as np

from facing import out


class Pour:
    def __init__(self, M, mats, pics):
        self.M, self.mats, self.pics, self.known, self.laid, self.eye = M, mats, pics, set(), {}, {}      # eye: material -> the point its faces look to (a lining is seen from inside)

    def material(self, m, tint=(1, 1, 1)):
        """a material of this model in this tint; made when first asked for"""
        t = tuple(round(float(v), 3) for v in tint); n = m if t == (1., 1., 1.) else f'{m}_{len([k for k in self.known if k.startswith(m)])}_{t}'
        if n in self.known: return n
        self.known.add(n); q = dict(self.pics[m]) if m in self.pics else dict(self.mats[m]); glow = q.pop('glow', 0.); q.setdefault('metres', 1.)
        if np.ndim(q.get('colour')) == 1: q['colour'] = tuple(np.asarray(q['colour'], float)*t)
        if np.ndim(q.get('colour')) != 1 and m in self.laid:      # the same picture in another tint: once is enough
            self.M.material(n, colour=(1., 1., 1.), emit=glow); row = self.M.mats[-1]; first = self.M.mats[self.laid[m]]
            for k in ('pic', 'relief', 'rough', 'metal'): row[k] = first[k]
            row['colour'][:3] = t; return n
        self.M.material(n, emit=glow, **({k: v for k, v in q.items()}))
        if np.ndim(q.get('colour')) != 1: self.laid[m] = len(self.M.mats)-1; self.M.mats[-1]['colour'][:3] = t
        return n

    def mesh(self, V, F, U, C, m, bone='root', bones=None, at=(0, 0, 0), smooth=60., split=40.):
        """C: a tint a corner; where it changes the piece is divided"""
        V, C = np.asarray(V, float), np.round(np.asarray(C, float), 2); G, src = towards(V, F, self.eye[m]) if m in self.eye else out(V, F); tones, own = np.unique(C[G[:, 0]], axis=0, return_inverse=True); own = own.ravel()
        if len(tones) > 6: tones, own = C[G[:, 0]].mean(0, keepdims=True), np.zeros(len(G), int)
        for i, t in enumerate(tones):
            f = G[own == i]; N = corner(V, f, split); k = f.ravel(); key = np.concatenate([np.rint(V[k]*8000), np.rint(np.asarray(U)[k]*4096), np.rint(N*60)], 1).astype(np.int64); _, first, back = np.unique(key, axis=0, return_index=True, return_inverse=True); k2 = k[first]
            self.M.mesh(V[k2]+np.asarray(at, float), back.reshape(-1, 3), self.material(m, t), uv=np.asarray(U)[k2], bone=bone, N=N[first], bones=None if bones is None else (bones[0][k2], bones[1][k2]))

    def bag(self, B, bone='root', at=(0, 0, 0), split=40.):
        for m, (V, F, U, C) in B.out().items(): self.mesh(V, F, U, C, m, bone, at=at, split=split)


def towards(V, F, eye):
    F = np.asarray(F, np.int64); away = (np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])*(np.asarray(eye, float)-V[F[:, 0]])).sum(1) > 0; return np.where(away[:, None], F[:, ::-1], F), np.arange(len(F))


def corner(V, F, angle):
    """normals a corner of a face, looking outwards; edges sharper than `angle` stay edges"""
    a, b, c = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]; f = -np.cross(b-a, c-a); n = f/np.maximum(np.linalg.norm(f, axis=1, keepdims=True), 1e-12); _, same = np.unique(np.round(V*8000).astype(np.int64), axis=0, return_inverse=True); same = same.ravel(); s = np.zeros((same.max()+1, 3))
    for k in range(3): np.add.at(s, same[F[:, k]], f)
    s /= np.maximum(np.linalg.norm(s, axis=1, keepdims=True), 1e-12); N = s[same[F]]; sharp = (N*n[:, None]).sum(-1) < np.cos(np.radians(angle)); return np.where(sharp[..., None], n[:, None], N).reshape(-1, 3)


def four(W):
    """thirty weights -> the four heaviest"""
    i = np.argsort(-W, 1)[:, :4]; w = np.take_along_axis(W, i, 1); return i, w/np.maximum(w.sum(1, keepdims=True), 1e-9)


def rows(g, p, parent):
    """turns (f x n x 3 x 3) and places in the model's room -> f x n x 7 in the parent's axes"""
    from modelkit import qmat
    n = len(parent); out_ = np.empty((len(g), n, 7))
    for i in range(n):
        k = parent[i]
        if k < 0: out_[:, i, :3], out_[:, i, 3:] = p[:, i], qmat(g[:, i])
        else: T = np.swapaxes(g[:, k], 1, 2); out_[:, i, :3] = np.einsum('fab,fb->fa', T, p[:, i]-p[:, k]); out_[:, i, 3:] = qmat(np.einsum('fab,fbc->fac', T, g[:, i]))
    q = out_[..., 3:]
    for f in range(1, len(q)): s = (q[f]*q[f-1]).sum(-1) < 0; q[f][s] = -q[f][s]
    return out_
