"""Inject defects into copies of packed town triangles extracted from a ground chunk."""
import numpy as np
from faces import pairs, singular, uv_faults, displacement
from surface_checks import CELL, gaps, survey


def check(path):
    with np.load(path) as archive:
        faces = archive['base']
        keys = archive['mats'].tolist()
    p = faces['p'].astype(float)*2/434.
    take = np.flatnonzero((faces['m'][:, 0] == keys.index('asphalt')) & (faces['n'][:, 0, 1] > 115))
    successful = []
    for index in take:
        tri = p[index].copy()
        tri -= tri.mean(0)
        tri += [CELL*16.5, 0., CELL*16.5]
        area, length, _, ratio, _ = singular(tri, tri[:, ::2])
        if area < 4 or length < 3 or ratio > 1.01:
            continue
        n = len(successful)
        m = np.array([[12, index, 29, 0], [12, index+len(p), 29, 0]], 'i4')
        s = np.full((2, 5), area, 'f4')
        near = np.array([tri, tri+[0., .001*n, 0.]])
        d = pairs(near, m, s, np.full(13, 300.), np.zeros(2), np.full(2, 40.), 300.)
        assert len(d) == 1 and d[0, -1] > .01
        uv = (tri[:, ::2]-tri[0, ::2])*.5
        med = np.array([512.])
        for j, factor in enumerate(([4, 1], [4, 4], [0, 1], [1, 1])):
            row = np.zeros((1, 11))
            row[0, 6:] = singular(tri if j != 3 else tri*10, uv*factor if j != 3 else uv/length)
            assert uv_faults(row, med)[j][0]
        # A crack beside an otherwise matching reversed edge.
        twin = tri.copy()
        twin[0] = (tri[1]+tri[2])*.5+[0., .012, 0.]
        twin[1] = tri[2]
        twin[2] = tri[1]+[.5, 0., .5]
        faults = gaps(np.array([tri, twin]), m, s, 0., 0., 12, 10)
        assert {8., 9.} <= {row[0] for row in faults}
        u = CELL*16.5
        foot = np.array([[u, .1, u, 1.], [u, -.1, u, 1.]])
        owners = np.array([0, 1])
        wall = np.array([[u+.4, 0., u-1.], [u+.4, 0., u+1.], [u+.4, 8., u-1.]])
        top = np.array([tri, wall, tri+[0., 1.5, 0.]])
        mm = np.vstack([m, m[:1]])
        ss = np.vstack([s, s[:1]])
        cells = np.zeros((32, 32), np.uint8)
        h = np.zeros_like(cells, float)
        def kinds():
            rows, _ = survey(top, mm, ss, 0., 0., cells, h, foot, owners, 12, 10, 16)
            return {int(r[0]) for r in rows}
        assert {1, 2, 4, 5, 6} <= kinds()
        mm[0, 0] = 3
        assert 7 in kinds()
        cells.fill(6)
        cells[16, 16] = 0
        mm[2, 0] = 4
        assert 0 in kinds()
        lost = displacement(tri, tri+[1., 0., 0.])[0].max()
        assert lost*1440/(2*np.tan(np.pi/8)*100) > 6
        successful.append(int(index))
        if len(successful) == 10:
            break
    assert len(successful) == 10
    print('10 copies passed at source faces', successful)


if __name__ == '__main__':
    import sys
    check(sys.argv[1])
