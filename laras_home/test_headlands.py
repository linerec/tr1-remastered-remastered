"""Check tagged, rigid submeshes and rotor clearance without the game."""
from pathlib import Path
import sys
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import downland
import headlands
import layby
import riverside
import trg
from westborough import M, S, Y


def inspect(site, tag):
    level = SimpleNamespace(rooms=[])
    r = riverside.scenery_room(level, downland.plots()[site])
    for cell in r.sectors:
        cell[3] = 10
    b = downland.Down(r)
    b.ri, b.hd_mode = site, True
    # Exercise both normal and wide layer encoding.
    b.layers = {item[0]: 255 + n for n, item in enumerate(M.values())}
    b.layers[1103] = 50
    b.layers[592] = 1
    grid = np.zeros((320, 540))
    headlands.build(b, None, grid)
    active = [(p, raw, ix) for p, raw, ix in layby.pieces(b, grid) if p[0] == 7]
    assert len(active) == 1
    params, raw, ix = active[0]
    assert params[:3] == (7, .5, tag) and 0 <= ix.min() <= ix.max() < len(raw)
    assert len(ix) % 3 == 0
    # Decode exactly as on disk, then check both the axis and the swept area.
    v = trg.read_vertices(np.array([0, len(raw)], '<u4').tobytes() + raw.tobytes())
    assert not v['p'][:, 3].any()
    assert v['n'][:, 3].min() < 256 <= v['n'][:, 3].max()
    x, y, z = v['p'][:, :3].astype(float).T
    a, c = params[3:]
    if tag == headlands.WHEEL:
        assert abs(a - (Y - 8.15*256)) < .01 and abs(c + r.z - 154.8*S) < .01
        assert 1.91 < np.hypot(y-a, z-c).max()/S < 1.93
    else:
        assert a + r.x == 117.5*S and c + r.z == 478*S
        radius = np.hypot(x-a, z-c)/S
        assert 4.2 < radius.max() < 4.6  # inner edge of the nearest mast
        assert np.min((Y-y[radius>1.31])/256) > 15 + 3.5  # roof + headroom


if __name__ == '__main__':
    inspect(204, headlands.WHEEL)
    inspect(247, headlands.DISH)
    print('ALL PASS (mill wheel and radar dish)')
