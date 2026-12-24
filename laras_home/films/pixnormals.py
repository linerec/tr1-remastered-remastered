"""Corner normals of a closed skin, weighted by area."""
import numpy as np


def corner(V, F):
    n = np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]]); o = np.zeros_like(V)
    for k in range(3): np.add.at(o, F[:, k], n)
    return o/np.maximum(np.linalg.norm(o, axis=1, keepdims=True), 1e-12)
