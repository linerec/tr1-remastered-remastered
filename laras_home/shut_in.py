"""shut_in.py GYM.PHD [GYM.CLB]: where can she get to in Lara's Home and its country and not back? Floors, steps, vaults, ledges
she jumps for, leaps over gaps, falls, water and its edges, room by room as the portals join them. Not seen here: meshes
that stand in the way (hedges, furniture), doors (taken as open), climbing walls. Levels only read.

FROM=x,z begins there instead of at her start and says whether the manor can be reached. The harbour of Kingsmere (rooms 179, 253)
comes out as shut: its stairs stand in the city file, tools/stuck.cpp walks those."""
import collections
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
from build_home import fd_parse
L = read_level(sys.argv[1]); R = L.rooms; WALL = -127; U = 256
alt = {r.alt for r in R if r.alt >= 0}
def sec(ri, X, Z):
    r = R[ri]; i, k = X-(r.x >> 10), Z-(r.z >> 10)
    return r.sectors[i*r.nz+k] if 0 <= i < r.nx and 0 <= k < r.nz else None
def floor(ri, X, Z, d=0):
    s = sec(ri, X, Z)
    if s is None or d > 12: return None
    if s[2] != 255: return floor(s[2], X, Z, d+1)
    return None if s[3] == WALL else (ri, s[3]*U)
def ceil(ri, X, Z, d=0):
    s = sec(ri, X, Z)
    if s is None or d > 12: return None
    if s[4] != 255: return ceil(s[4], X, Z, d+1)
    return None if s[5] == WALL else s[5]*U
wet = lambda ri: bool(R[ri].flags & 1)
cells = collections.defaultdict(list); node = []; steep = []
for ri, r in enumerate(R):
    if ri in alt: continue
    for i in range(1, r.nx-1):
        for k in range(1, r.nz-1):
            s = r.sectors[i*r.nz+k]
            if s[2] != 255 or s[3] == WALL: continue
            X, Z = (r.x >> 10)+i, (r.z >> 10)+k
            c = ceil(ri, X, Z)
            if c is None: continue
            f = s[3]*U; top = None
            if wet(ri):                                   # the surface: where the highest water above it ends
                q, y = ri, None
                while True:
                    t = sec(q, X, Z)
                    if t[4] != 255 and wet(t[4]): q = t[4]; continue
                    top = t[5]*U if t[4] == 255 else R[q].yt; break
            sl = 0
            for w, d in fd_parse(L.floordata, s[0]):
                if (w & 31) == 2:
                    a, b = d[0] & 255, d[0] >> 8; sl = max(abs(a-256 if a > 127 else a), abs(b-256 if b > 127 else b))
            n = len(node); node.append((ri, X, Z, f, c, top)); steep.append(sl > 2); cells[X, Z].append(n)
byplace = {(node[n][0], node[n][1], node[n][2]): n for n in range(len(node))}
stack = {}                                                # rooms one over the other at a place belong together
def column(n):
    if n not in stack:
        ri, X, Z = node[n][:3]; s = {ri}; q = ri
        while True:
            t = sec(q, X, Z)
            if t is None or t[4] == 255: break
            q = t[4]; s.add(q)
        stack[n] = s
    return stack[n]
doors = {}
def over(rooms, X, Z):                                    # the rooms one comes to at the next place, as the engine asks its sector
    out = set()
    for q in rooms:
        k = (q, X, Z)
        if k not in doors:
            t = sec(q, X, Z); d = None
            if t is not None:
                go = [x[0] for w, x in fd_parse(L.floordata, t[0]) if (w & 31) == 1]
                d = go[0] if go else (q if t[3] != WALL or t[2] != 255 else None)
            doors[k] = d
        if doors[k] is not None: out.add(doors[k])
    return out
def standing(rooms, X, Z):
    out = set()
    for q in rooms:
        f = floor(q, X, Z)
        if f and (f[0], X, Z) in byplace: out.add(byplace[f[0], X, Z])
    return out
H = 762
KIND = bool(os.environ.get('KIND'))                   # as generous to her as can be: ledges grabbed in a leap, a click more than she can jump, diagonals, steep ground held
def reach(a):
    ra, X, Z, f, c, top = node[a]; swims = top is not None and f-top > 700; out = []
    lev = top if swims else f
    for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1))+(((1, 1), (1, -1), (-1, 1), (-1, -1)) if KIND else ()):
        open_ = True; rooms = column(a)
        for far in (1, 2, 3):
            rooms = over(rooms, X+dx*far, Z+dz*far)
            hit = standing(rooms, X+dx*far, Z+dz*far)
            if not hit or not open_: break
            open_ = False
            for b in hit:
                rb, _, _, g, d, tb = node[b]; sb = tb is not None and g-tb > 700; to = tb if sb else g
                if d <= min(lev, to)-H or (swims and sb): open_ |= c <= lev-H and d <= lev-H and to > lev-400
                if swims:
                    if sb: out.append(b)                    # swimming on, under water as well
                    elif to-lev >= -512 and to-d >= H: out.append(b)
                    continue
                up = f-to
                if far > 1:
                    if up <= ((1536 if far == 2 else 768) if KIND else 512) and to-lev < 5000 and to-d >= H and c <= f-900: out.append(b)
                    continue
                if up <= 384:
                    if (sb or to-lev < 5000) and lev-max(c, d) >= H-256 and (sb or to-d >= H): out.append(b)
                elif up <= (2048 if KIND else 1792) and to-d >= (0 if KIND else H) and c <= to-(0 if KIND else 256): out.append(b)
    if steep[a] and not swims and not (KIND and os.environ['KIND'] == '2'): out = [b for b in out if node[b][3] >= f]
    return out
# Climbable walls (GYM.CLB: room x z facing): up them to whatever lies on the other side or over her, however high
climbs = collections.defaultdict(list)
if len(sys.argv) > 2:
    for l in open(sys.argv[2]):
        q = l.split()
        if len(q) >= 4 and all(v.lstrip('-').isdigit() for v in q[:4]): climbs[int(q[1]), int(q[2])].append((int(q[0]), int(q[3])))
plain = reach
def reach(a):
    out = plain(a); ra, X, Z, f, c, top = node[a]
    for cell in ((X, Z), (X+1, Z), (X-1, Z), (X, Z+1), (X, Z-1)):
        for room, face in climbs.get(cell, ()):
            if room not in column(a) and room not in over(column(a), *cell): continue
            for dx in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for b in cells.get((cell[0]+dx, cell[1]+dz), ()):
                        g = node[b][3]
                        if g < f and g-node[b][4] >= H and (node[b][0] in near_(ra)): out.append(b)
    return out
links = collections.defaultdict(set)
for ri, r in enumerate(R):
    links[ri].add(ri)
    for p_ in r.portals: links[ri].add(p_['room']); links[p_['room']].add(ri)
def near_(ri): return links[ri] | {q for p_ in links[ri] for q in links[p_]}
start = None
for it in L.items:
    if it[0] == 0: start = (it[1], it[2] >> 10, it[4] >> 10); break
s0 = next(n for n in cells[start[1], start[2]] if node[n][0] == start[0] or start[0] in column(n))
home = s0
if os.environ.get('FROM'):
    fx, fz = map(int, os.environ['FROM'].split(',')); hits = cells[fx, fz]; print('at', fx, fz, 'floors', [(node[n][0], node[n][3]) for n in hits]); s0 = hits[0]
way = {}; todo = collections.deque([s0]); seen = {s0: -1}
while todo:
    a = todo.popleft(); way[a] = reach(a)
    for b in way[a]:
        if b not in seen: seen[b] = a; todo.append(b)
back = collections.defaultdict(list)
for a, q in way.items():
    for b in q: back[b].append(a)
good = {s0}; todo = [s0]
while todo:
    b = todo.pop()
    for a in back[b]:
        if a not in good: good.add(a); todo.append(a)
lost = [a for a in seen if a not in good]
if os.environ.get('FROM'):
    rooms_ = collections.Counter(node[a][0] for a in seen); print('from there', len(seen), 'floors in rooms', sorted(rooms_.items())); print('to the manor:', home in seen)
    xs = [node[a][1] for a in seen]; zs = [node[a][2] for a in seen]; print('x %d..%d z %d..%d' % (min(xs), max(xs), min(zs), max(zs))); sys.exit()
print(len(R), 'rooms,', len(node), 'floors,', len(seen), 'to be reached,', len(lost), 'without a way back; start', start)
group = {}; sizes = []
for a in lost:
    if a in group: continue
    st = [a]; group[a] = len(sizes); mem = []
    while st:
        q = st.pop(); mem.append(q)
        for b in list(way[q])+back[q]:
            if b not in good and b not in group: group[b] = len(sizes); st.append(b)
    sizes.append(mem)
for mem in sorted(sizes, key=len, reverse=True)[:40]:
    xs = [node[m][1] for m in mem]; zs = [node[m][2] for m in mem]; ys = [node[m][3] for m in mem]
    ent = next(((seen[m], m) for m in mem if seen[m] in good), None)
    e = node[ent[0]] if ent else None; w = sum(node[m][5] is not None for m in mem)
    print('%5d  x %d..%d z %d..%d floor %d..%d rooms %s%s  from %s' % (len(mem), min(xs), max(xs), min(zs), max(zs), min(ys), max(ys), sorted({node[m][0] for m in mem})[:6], ' water %d' % w if w else '', (e[0], e[1], e[2], e[3]) if e else '?'))
