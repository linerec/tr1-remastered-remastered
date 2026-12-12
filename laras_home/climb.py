"""TR3's wall climbing (ladders, nets) for Lara in the extended Lara's Home.

TR1 has no climbing. The TRR proxy DLL (src/climb.cpp in the mod repo) brings TR3's climb states and their
collision code; this module brings the data:

  * Lara's climb animations from TR3 (3\\DATA\\HOUSE.TR2's .PDP: climb stance, up, down, left, right, the climb over
    the top, the back jump and the drop to a hang) appended to GYM's .PDP, the remastered game's animation data.
    TR1 Remastered plays Lara's animations from the .PDP (its numbering differs from the .PHD's: the PDP has extra
    anims), so the PHD is left alone. Frames are converted to TR1's layout, TR3's climb state numbers (56..61, which
    TR1 Remastered uses for other states) become 59..64, and references to TR3 anims outside the set go to the TR1
    anim with the same number (hang 96, the hang-up 102, the back jump 75; checked to be the same move).
  * GYM.CLB, a small text file next to the level: the first climb anim's number and the climbable wall sectors.
    The climbable sectors are TR2 ASSAULT's (floor-data function 6) in rooms that build_home ports: the bits say
    which way Lara faces the wall there (0x100 +z, 0x200 +x, 0x400 -z, 0x800 -x), as in TR2/TR3.
"""
import os
import struct

from objimport import AnimSet, tr2_frame_to_tr1

SRC_LEVEL = 'HOUSE'
# TR3 anims, in the order the DLL expects (it uses base + index):
#  0 160 stand -> climb            1 161 climb up              2 162 climb up end (a)     3 163 climb up end (b)
#  4 164 climb stance (idle)       5 165 stance -> climb up    6 166 climb down end (a)   7 167 climb down end (b)
#  8 168 climb down                9 169 stance -> climb down  10 170 climb right         11 171 climb left
# 12 172 hang -> climb            13 173 hang -> climb (end)   14 174 climb over the top  15 182 back jump off
# 16 183 back jump (end)          17 194 stance -> hang        18 201 climb right -> hang 19 202 climb left -> hang
ANIMS = list(range(160, 175)) + [182, 183, 194, 201, 202]
STATES = {56: 59, 57: 60, 58: 61, 59: 62, 60: 63, 61: 64}   # climb stance, climbing, left, end, right, down
KEEP_STATES = {10, 19, 25}                                  # hang, hang-up (climb over), back jump: TR1 has them
DROP_GOALS = {91}                                            # TR3's crawl: not in TR1
SAME_ANIMS = {34, 75, 96, 97, 102}                           # TR3 anim n is TR1 anim n (state and length checked)
SOUNDS = {117: 0}                                            # TR3 climb tap -> TR1 Lara footstep; others dropped


def _frame_blocks(S):
    """byte offset of each anim's frames -> end of its block (the next anim's frames)"""
    starts = sorted({a[0] for a in S.anims})
    return dict(zip(starts, starts[1:] + [len(S.frames)]))


def add_climb_anims(P, game_dir, say=print):
    """append the climb anims to the PDP dict P (read_pdp); returns the number of the first one"""
    from objimport import read_pdp
    G = AnimSet(P)
    T = AnimSet(read_pdp(os.path.join(game_dir, '3', 'DATA', SRC_LEVEL + '.PDP')))
    for a in SAME_ANIMS:
        g, t = G.anims[a], T.anims[a]
        assert g[3] == t[3] and g[7] - g[6] == t[7] - t[6], ('TR1 and TR3 anim differ', a)
    base = len(G.anims)
    new_index = {src: base + k for k, src in enumerate(ANIMS)}
    blocks = _frame_blocks(T)
    nmesh = [m for m in T.movs if m[0] == 0][0][1]

    def target(anim, frame):
        """a TR3 anim/frame reference -> the GYM one"""
        if anim in new_index:
            return new_index[anim], frame                  # imported anims keep TR3's frame numbering
        assert anim in SAME_ANIMS, ('climb anim refers to a TR3 anim not in TR1', anim)
        g, t = G.anims[anim], T.anims[anim]
        f = g[6] + frame - t[6]
        assert g[6] <= f <= g[7], (anim, frame)
        return anim, f

    for src in ANIMS:
        a = list(T.anims[src])
        st = a[3]
        assert st in STATES or st in KEEP_STATES, (src, st)
        # frames: TR3 keeps a fixed size per anim (a[2] words); TR1's are variable, the size field is 0
        while len(G.frames) % 4:
            G.frames += b'\0\0'
        at = len(G.frames)
        k, stride, end = a[0], a[2] * 2, blocks[a[0]]
        while k + stride <= end:
            G.frames += tr2_frame_to_tr1(T.frames, k, nmesh)
            k += stride
        a[0], a[2] = at, 0
        a[3] = STATES.get(st, st)
        a[8], a[9] = target(a[8], a[9])
        n_sc, sc_at = 0, len(G.sc)
        for s in T.sc[a[11]:a[11] + a[10]]:
            if s[0] in DROP_GOALS:
                continue
            d_at = len(G.disp)
            for d in T.disp[s[2]:s[2] + s[1]]:
                ta, tf = target(d[2], d[3])
                G.disp.append([d[0], d[1], ta, tf])
            G.sc.append([STATES.get(s[0], s[0]), s[1], d_at])
            n_sc += 1
        a[10], a[11] = n_sc, (sc_at if n_sc else 0)
        if a[12]:
            c_at, i, kept = len(G.cmds), a[13], 0
            for _ in range(a[12]):
                c = T.cmds[i]; i += 1
                n = {1: 3, 2: 2, 5: 2, 6: 2}.get(c, 0)
                ops = list(T.cmds[i:i + n]); i += n
                if c == 6:
                    continue
                if c == 5:
                    if ops[1] not in SOUNDS:
                        continue
                    ops[1] = SOUNDS[ops[1]]
                G.cmds += [c] + ops; kept += 1
            a[12], a[13] = kept, (c_at if kept else 0)
        G.anims.append(a)
    G.store(P)
    say(f'climb: {len(ANIMS)} TR3 climb anims appended to GYM.PDP at {base}..{base + len(ANIMS) - 1}')
    return base


def climb_cells(L2, ported, dxz):
    """the climbable sectors of the TR2 level L2 in ported rooms: (world sector x, z in GYM, bits, floor y)"""
    import build_home as bh
    out = []
    for ri in ported:
        r = L2.rooms[ri]
        for k, s in enumerate(r.sectors):
            if not s[0]:
                continue
            for w, _d in bh.fd_parse(L2.floordata, s[0]):
                if (w & 0x1F) == 6:
                    cx, cz = k // r.nz, k % r.nz
                    out.append(((r.x + dxz[0]) // 1024 + cx, (r.z + dxz[1]) // 1024 + cz, w & 0x0F00, s[3] * 256))
    return out


def write_clb(path, base, cells, say=print):
    lines = ['# trr_home: TR3 climbing for Lara (read by the TRR proxy, src/climb.cpp)',
             f'anim_base {base} {len(ANIMS)}',
             f'states {min(STATES.values())} {max(STATES.values())}']
    for sx, sz, bits, floor in sorted(set(cells)):
        # the wall is climbable between 6 blocks above the sector's floor (the pond net's pillars rise 5 blocks from
        # the pond floor, and her hand tests reach about 3 clicks above her feet) and a click below it; the wall itself
        # (TR3's tests of the floor beyond it) decides where she climbs and where she climbs over
        lines.append(f'cell {sx} {sz} 0x{bits:03X} {floor - 6144} {floor + 256}')
    open(path, 'wb').write(('\r\n'.join(lines) + '\r\n').encode('ascii'))
    say(f'climb: {len(cells)} climbable sectors -> {os.path.basename(path)}')


def frames_check(P, base):
    """sanity: every climb anim's frames are whole TR1 frames (bbox, offset, count 15, 30 words)"""
    G = AnimSet(P)
    for k in range(len(ANIMS)):
        a = G.anims[base + k]
        n = struct.unpack_from('<h', G.frames, a[0] + 18)[0]
        assert n == 15, (k, n)
