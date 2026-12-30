"""basins.py CITY.TRC src/basin_sea.inl : where the harbour's basins keep the town's own still water, and how the open sea begins at their mouths.

East of the promenade the living sea lies under everything, and in the basins it lay in the same place as the town's water: its crests stood out of
it as white patches. A row a line: the blocks from u0 on. a..p: the town's water, from all its own (a) to all the sea's (p, at the mouth);
0..9: the sea outside, how calm it still is there; a blank: land, or the sea as it is."""
import heapq, struct, sys
import numpy as np
import addcar

FADE, CALM, WEST = 12, 9, 326


def read(path):
    d = np.memmap(path, np.uint8, 'r')
    sections = {}
    for i in range(struct.unpack('<8s6I', d[:32].tobytes())[1]):
        key, _, start, length = struct.unpack('<4sIQQ', d[32+i*24:56+i*24].tobytes())
        sections[key.decode()] = d[start:start+length]
    return sections


def town_water(S):
    """The blocks whose middle lies under a face of the town's water at the sea's level."""
    V, I = S['VERT'].view(addcar.VERTEX), S['INDX'].view('<u4')
    C, M = np.frombuffer(S['CHNK'].tobytes(), '<u4').reshape(-1, 12), np.frombuffer(S['MESH'].tobytes(), '<u4').reshape(-1, 16)
    water = [a.decode('latin1') for a in S['MATS'].tobytes().split(b'\0')].index('water')
    out = np.zeros((512, 512), bool)
    turn = lambda a, b: a[0]*b[1]-a[1]*b[0]
    for c in C:
        r = M[int(c[4])]
        middle, scale, first, count = c.view('<f4')[:3].astype(float), float(r.view('<f4')[4]), int(r[6]), int(r[9])
        v = V[I[first:first+count].astype(np.int64)+int(r[5])]
        q = v['m'].reshape(-1, 3)[:, 0] == water
        if not q.any():
            continue
        p = v['p'].astype(float)*scale
        P = np.stack([(p[:, 0]+middle[0])/1024, p[:, 1]+26000, (p[:, 2]+middle[2])/1024], -1).reshape(-1, 3, 3)[q]
        for t in P[np.abs(P[:, :, 1].mean(1)+2560) < 200][:, :, [0, 2]]:
            lo, hi = np.floor(t.min(0)).astype(int).clip(0, 512), np.ceil(t.max(0)).astype(int).clip(0, 512)
            for x in range(lo[0], hi[0]):
                for z in range(lo[1], hi[1]):
                    m = np.array([x+.5, z+.5])
                    s = [turn(t[(k+1) % 3]-t[k], m-t[k]) for k in range(3)]
                    out[x, z] |= min(s) >= -1e-6 or max(s) <= 1e-6
    return out


def walk(start, over, far):
    """How far by water from `start`, in blocks."""
    d = np.full(start.shape, 1e9)
    d[start] = 0
    heap = [(0., int(x), int(z)) for x, z in zip(*np.nonzero(start))]
    while heap:
        a, x, z = heapq.heappop(heap)
        if a > d[x, z] or a > far:
            continue
        for i in (-1, 0, 1):
            for j in (-1, 0, 1):
                u, v = x+i, z+j
                if 0 <= u < 512 and 0 <= v < 512 and over[u, v] and a+np.hypot(i, j) < d[u, v]:
                    d[u, v] = a+np.hypot(i, j)
                    heapq.heappush(heap, (d[u, v], u, v))
    return d


def main(city, out):
    S = read(city)
    town = town_water(S)
    n = int(round(len(S['SURF'])**.5))
    wet = (S['SURF'].reshape(n, n)[n//1024::n//512, n//1024::n//512] & 7) == 6
    sea = wet & ~town
    sea[:WEST] = False
    # The open sea is what hangs together where it is wide; a sliver between the water's last face and a quay belongs to its basin.
    wide = sea.copy()
    for i in (-1, 0, 1):
        for j in (-1, 0, 1):
            wide &= np.roll(sea, (i, j), (0, 1))
    open_ = walk(np.indices(sea.shape)[0]*1000+np.indices(sea.shape)[1] == 440*1000+180, wide, 1e8) < 1e8
    for i in (-1, 0, 1):
        for j in (-1, 0, 1):
            open_ |= np.roll(open_ & wide, (i, j), (0, 1)) & sea
    town |= sea & ~open_ & (walk(town, sea, 6) < 6)
    sea &= open_
    a, b = walk(sea, town, FADE+2), walk(town, sea, CALM+2)
    t = np.clip(1-(a-1)/FADE, 0, 1)
    share = np.rint(t*t*(3-2*t)*15).astype(int)
    calm = np.rint(9*np.clip(1-(b-1)/CALM, 0, 1)).astype(int)
    # Under the quays the water goes on as it is at their foot, or it would turn to sea within the last block before them.
    mark = np.where(town, 100+share, np.where(sea, calm, -1))
    for _ in range(3):
        most = np.full(mark.shape, -1)
        for i in (-1, 0, 1):
            for j in (-1, 0, 1):
                near = np.roll(mark, (i, j), (0, 1))
                least = np.where(near >= 100, near, 999)
                most = np.where((least < 999) & ((most < 0) | (least < most)), least, most)
        mark = np.where((mark < 0) & (most >= 100), most, mark)
    rows = []
    for v in range(512):
        line = ''.join(chr(97+m-100) if m >= 100 else str(m) if m > 0 else ' ' for m in mark[WEST:, v])
        if line.strip():
            u = WEST+len(line)-len(line.lstrip())
            rows.append('    {%d, %d, "%s"},\n' % (v, u, line.strip()))
    with open(out, 'w', encoding='ascii', newline='\n') as f:
        f.write('// Made by laras_home/city/basins.py from city.trc. a..p: the town\'s own still water, a all of it, p all the open sea\'s (at the mouth);\n'
                '// 0..9: the sea outside, how calm it still is. Blocks of the town: the row, the first of it.\n')
        f.writelines(rows)
    print(len(rows), 'rows,', int(town[WEST:].sum()), 'blocks of town water,', int((share[WEST:][town[WEST:]] > 0).sum()), 'of them shared')


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
