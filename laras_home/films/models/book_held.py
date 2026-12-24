"""The cellarer's book open in her left hand (cellarer_book.py with its clips): the palm under its back, the fingers along it, the thumb outside.
0 the palm, the hand's own axes (held.py): the pages look where the palm looks, the top of the page where the fingers go."""
import numpy as np

import cellarer_book
from modelkit import qmat

SIDE = cellarer_book.SIDE
TURN = np.array([[0, 1, 0], [0, 0, -1], [-1, 0, 0]], float)      # columns: the reader's right, the pages' face, the top of the page
AT = np.array([.046, -.03, 0])                                # the fingers are a little bent: the back lies on their tips


def build(M):
    """All the book hangs on one more bone, and its corners lie where that bone has them at rest."""
    M.bone('grip', at=tuple(AT), turn=tuple(qmat(TURN)))
    bone, mesh = M.bone, M.mesh
    M.bone = lambda name, parent='root', **k: bone(name, 'grip' if parent == 'root' else parent, **k)
    M.mesh = lambda V, F, material, *a, N=None, **k: mesh(np.asarray(V, float)@TURN.T+AT, F, material, *a, N=None if N is None else np.asarray(N, float)@TURN.T, **k)
    cellarer_book.build(M)
