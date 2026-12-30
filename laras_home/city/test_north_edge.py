"""python -B -I run.py test_north_edge. A gate cut must not damage the next road."""
import numpy as np

import pack
from fit_x_north import old_edge
from mesh import MAT


def test_sparse_edge():
    chunks = np.zeros(1024, pack.CHNK)
    chunks['mesh'] = np.arange(len(chunks))
    chunks[15]['c'] = (16*1024, 0, 496*1024)
    meshes = np.zeros(len(chunks), pack.MESH)
    meshes['scale'] = 2
    meshes[15]['count'] = 9
    meshes[32]['base'], meshes[32]['first'], meshes[32]['count'] = 3, 9, 3
    # Three original corners, the neighbouring road and two later additions.
    verts = np.zeros(12, pack.VERTEX)
    verts['m'] = MAT['sandstone']
    verts['m'][3:6] = MAT['asphalt']
    verts['p'][:, 0] = np.arange(12)
    verts['p'][6:9, 2] = 8192  # the opening at block (16, 512)
    indices = np.array([0, 1, 2, 6, 7, 8, 9, 10, 11, 0, 1, 2], '<u4')
    bank = {b'VERT': verts.tobytes(), b'INDX': indices.tobytes(),
            b'CHNK': chunks.tobytes(), b'MESH': meshes.tobytes()}
    old_edge(bank, None)
    after = np.frombuffer(bank[b'MESH'], pack.MESH)
    index = np.frombuffer(bank[b'INDX'], '<u4')
    assert np.all(after[15]['count'] == 6)
    assert list(index[:6]) == [0, 1, 2, 9, 10, 11]
    assert np.array_equal(after[32], meshes[32])
    assert np.array_equal(index[9:], indices[9:])
    assert bank[b'VERT'] == verts.tobytes()


if __name__ == '__main__':
    test_sparse_edge()
