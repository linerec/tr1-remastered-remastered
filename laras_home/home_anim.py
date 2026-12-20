"""Typed Home recipe for both copies of the animation bank and PHY2.

The Steam inputs supply animations, command streams, joints and native poses.
Only TRR's own clips, vehicle parts and placement metadata may enter the art
archive. An uncovered (or double-booked) byte is an error. All offsets in the
recipe are absolute within the indicated source or current output file.
"""
import struct
import hashlib

import climb
import extras
from objimport import AnimSet, PDP_ARRAYS, read_pdp, tr2_frame_to_tr1, write_pdp
from trlev import read_level


def check(ok, why):
    if not ok:
        raise ValueError('Home animations: ' + str(why))


class Bank(AnimSet):
    def __init__(self, path, src=None):
        super().__init__(read_pdp(path) if path.suffix == '.PDP' else read_level(path))
        packed = {}
        self.store(packed)
        self.src, self.raw = src, path.read_bytes()
        self.begin = pos = self.raw.index(write_pdp(packed))
        self.at = {}
        for field, _ in PDP_ARRAYS:
            self.at[field] = pos + 4
            pos += 4 + len(packed[field][1])
        self.end = pos
        self.index = {m[0]: i for i, m in enumerate(self.movs)}


class Recipe:
    def __init__(self, c, data):
        self.c, self.data = c, data
        self.spans = []

    def copy(self, dest, src, off, size):
        check(self.data[dest:dest+size] == src.raw[off:off+size], ('input mismatch', dest, src.src, off))
        if size:
            self.spans.append((dest, size, src.src, off))

    def art(self, dest, size):
        if size:
            self.spans.append((dest, size, 'art', 0))

    def op(self, dest, size, text):
        self.spans.append((dest, size, None, text))

    def word(self, dest, value):
        check(struct.unpack_from('<H', self.data, dest)[0] == value, ('word', dest, value))
        self.op(dest, 2, f'word {value}')

    def relocated(self, dest, src, start, size, fields):
        """Preserve records, replacing only the listed 16-bit index fields."""
        cursor = 0
        for i in fields:
            v = 2*i
            if self.data[dest+v:dest+v+2] == src.raw[start+v:start+v+2]:
                continue
            self.copy(dest+cursor, src, start+cursor, v-cursor)
            self.word(dest+v, struct.unpack_from('<H', self.data, dest+v)[0])
            cursor = v+2
        self.copy(dest+cursor, src, start+cursor, size-cursor)

    def finish(self, start, end):
        cursor, owned, ops = start, bytearray(), []
        for pos, size, src, off in sorted(self.spans):
            check(pos == cursor and size > 0, ('gap/overlap', cursor, pos, size))
            cursor += size
            if src is None:
                ops.append([None, off, size])
                continue
            if src == 'art':
                off = len(owned)
                owned += self.data[pos:cursor]
            if ops and ops[-1][0] == src and ops[-1][1]+ops[-1][2] == off:
                ops[-1][2] += size
            else:
                ops.append([src, off, size])
        check(cursor == end, ('end', cursor, end))
        art = None
        if owned:
            digest = hashlib.sha256(owned).hexdigest()
            check(digest in self.c.catalog['authoredParts'], ('unreviewed art', digest, len(owned)))
            art = self.c.payload(owned)
        return start, end, [off if src is None else f'copy {art if src == "art" else src} {off} {size}'
                            for src, off, size in ops]


def imports(c, pdp):
    rows = [('1', lv, oid, oid, line) for lv, oid, line in extras.IMPORTS]
    rows += extras.IMPORTS_TR2 + [('1', 'LEVEL10C', 33, 121, ''), ('2', 'BOAT', 32, 120, ''),
                                  ('2', 'OPERA', 20, 47, ''), ('3', 'SHORE', 20, 56, '')]
    for number, level, oid, slot, _ in rows:
        ext = '.PDP' if pdp else '.PHD' if number == '1' else '.TR2'
        name = f'{number}/DATA/{level}{ext}'
        src = Bank(c.game/name, c.source(name))
        yield slot, src, src.movs[src.index[oid]], number != '1'


def drivers(c, name):
    # west_traffic.py writes TRR's joint assignments, then one parent and
    # three int16 offsets per joint. Recover XYZ from the original PDPs.
    data = (c.target/name).read_bytes()
    r = Recipe(c, data)
    rig = {}
    pos = data.index(b'PHY2')+12
    count = struct.unpack_from('<H', data, pos-4)[0]
    check(count == 40 and len(data) == 7867, 'unexpected PHY2 layout')
    r.art(0, pos)
    for _ in range(count):
        oid, bones = struct.unpack_from('<HH', data, pos)
        rig[oid] = pos, bones
        r.art(pos, 18)  # TRR slot ID and joint map
        pos += 18+(bones-1)*8
    check(data[pos+168*6+8:][:4] == b'CAB2', 'missing cabin records')
    r.art(pos, len(data)-pos)  # item assignments, cabin and vehicle calibration
    for slot, src, m, _ in imports(c, True):
        if slot not in rig:
            continue
        offset, bones = rig.pop(slot)
        check(m[1] == bones, ('rig', slot))
        parent, stack = 0, []
        for i in range(bones-1):
            flags = src.trees[m[3]+4*i]
            if flags & 1:
                parent = stack.pop()
            if flags & 2:
                stack.append(parent)
            at = offset+18+i*8
            r.word(at, parent)
            for j in (1, 2, 3):
                r.copy(at+2*j, src, src.at['meshtrees']+4*(m[3]+4*i+j), 2)
            parent = i+1
    check(not rig, ('unresolved rigs', rig))
    return r.finish(0, len(data))


class Animation(Recipe):
    def __init__(self, c, name):
        self.pdp = name.endswith('.PDP')
        self.dst = Bank(c.target/name)
        super().__init__(c, self.dst.raw)
        self.stock = Bank(c.stock/name.split('/')[-1], c.source('1/'+name))
        self.anims = set()
        self.movs = set()

    def record(self, src, field, old, new, size, changed):
        self.relocated(self.dst.at[field]+size*new, src, src.at[field]+size*old, size, changed)

    def anim(self, src, old, new, mode):
        a, t = src.anims[old], self.dst.anims[new]
        self.anims.add(new)
        # Frame location, packed key stride, state, successors and table links.
        self.record(src, 'anims', old, new, 32, [0, 1, 2, 3, 10, 11, 12, 13, 14, 15])
        if mode == 'stock':
            return
        sc = t[11]
        for i in range(a[11], a[11]+a[10]):
            goal, count, at = src.sc[i]
            if mode == 'climb' and goal in climb.DROP_GOALS:
                continue
            self.record(src, 'statechanges', i, sc, 6, [0, 2])
            for j in range(count):
                self.record(src, 'dispatches', at+j, self.dst.sc[sc][2]+j, 8, [2, 3])
            sc += 1
        check(sc == t[11]+t[10], ('state count', new))
        if mode == 'rider':
            check(not t[12], 'rider commands')
            return
        k, to, kept = a[13], t[13], 0
        for _ in range(a[12]):
            command = src.cmds[k]
            n = 1 + {1: 3, 2: 2, 5: 2, 6: 2}.get(command, 0)
            tap = mode == 'climb' and command == 5 and src.cmds[k+2] in climb.SOUNDS
            if tap or mode == 'tr1' or command not in (5, 6):
                self.copy(self.dst.at['commands']+2*to, src, src.at['commands']+2*k, 2*(n-int(tap)))
                if tap:
                    self.word(self.dst.at['commands']+2*(to+2), climb.SOUNDS[src.cmds[k+2]])
                to += n
                kept += 1
            k += n
        check(kept == t[12], ('command count', new))

    def moveable(self, slot, src, m):
        self.movs.add(slot)
        self.record(src, 'moveables', src.index[m[0]], self.dst.index[slot], 18, [0, 1, 3, 4, 5, 6, 7, 8])

    def original(self):
        s = self.stock
        for i in range(len(s.anims)):
            self.anim(s, i, i+(4 if self.pdp and i>=162 else 0), 'stock')
        for i in range(len(s.disp)):
            self.record(s, 'dispatches', i, i, 8, [2])
        for field, size in [('statechanges', len(s.sc)*6), ('commands', len(s.cmds)*2),
                            ('meshtrees', len(s.trees)*4), ('frames', len(s.frames))]:
            self.copy(self.dst.at[field], s, s.at[field], size)
        for m in s.movs:
            self.moveable(m[0], s, m)

    def convert(self, src, offset, pos, end, stride, bones):
        count = (end-pos)//stride
        block = b''.join(tr2_frame_to_tr1(src.frames, pos+i*stride, bones) for i in range(count))
        check(count and self.dst.frames[offset:offset+len(block)] == block, ('pose conversion', pos, offset))
        self.op(self.dst.at['frames']+offset, len(block),
                f"frames {src.src} {src.at['frames']+pos} {count} {stride} {bones}")
        return offset+len(block)

    def imported(self):
        for slot, src, m, converted in imports(self.c, self.pdp):
            t = self.dst.movs[self.dst.index[slot]]
            self.moveable(slot, src, m)
            self.copy(self.dst.at['meshtrees']+t[3]*4, src, src.at['meshtrees']+m[3]*4, (m[1]-1)*16)
            n = src.anim_count(m)
            for i in range(n):
                self.anim(src, m[5]+i, t[5]+i, 'tr23' if converted else 'tr1')
            end = min([x[4] for x in src.movs if x[4]>m[4]]+[len(src.frames)])
            if not converted:
                self.copy(self.dst.at['frames']+t[4], src, src.at['frames']+m[4], end-m[4])
                continue
            sizes = {a[0]: 2*a[2] for a in src.anims[m[5]:m[5]+n]}
            starts, k = sorted(sizes), t[4]
            for pos, stop in zip(starts, starts[1:]+[end]):
                k = self.convert(src, k, pos, stop, sizes[pos], m[1])

    def player(self):
        # Stock idle's transition targets retained by motion.insert.
        g = self.stock
        for anim in self.dst.anims[162:166]:
            idle = g.anims[anim[8]]
            check(anim[10] == idle[10], 'idle actions')
            for i in range(idle[10]):
                a, b = idle[11]+i, anim[11]+i
                self.record(g, 'statechanges', a, b, 6, [1, 2])
                self.record(g, 'dispatches', g.sc[a][2], self.dst.sc[b][2], 8, [0, 1])
        path = '3/DATA/HOUSE.PDP'
        src = Bank(self.c.game/path, self.c.source(path))
        ends = climb._frame_blocks(src)
        for i, index in enumerate(climb.ANIMS):
            a = src.anims[index]
            self.anim(src, index, 1160+i, 'climb')
            self.convert(src, self.dst.anims[1160+i][0], a[0], ends[a[0]], a[2]*2, 15)
        start = src.movs[src.index[11]][5]
        for i in range(29):
            self.anim(src, start+i, 1181+i, 'rider')
        self.op(self.dst.at['frames']+1219216, 265*80,
                f"rider {src.src} {g.src} {self.c.source('1/DATA/GYM.PHD')}")

    def duplicate(self, start, stop):
        # Runtime scratch poses, including obsolete allocations preserved by
        # assetlib's reassignment pass, must always reference Steam poses.
        t, base = self.dst, self.dst.at['frames']
        while start < stop:
            size = 20+4*struct.unpack_from('<H', t.frames, start+18)[0]
            off = t.frames.find(t.frames[start:start+size], 0, start)
            check(off >= 0 and start+size <= stop, ('scratch pose', start))
            self.op(base+start, size, f'repeat {base+off} {size}')
            start += size

    def pose(self, i, stop, rig, idle):
        # A TRR animation can retain individual rotations from its actor's
        # initial pose (especially the tray and clothing of actor 184).
        # Reuse these from the rebuilt bank, keeping only authored keys.
        t, base = self.dst, self.dst.at['frames']
        m = t.movs[t.index[rig]]
        a = t.anims[m[5]+idle][0]
        step = 20+4*m[1]
        check(a+step <= i and (stop-i)%step == 0, 'actor pose range')
        cursor = i
        while i < stop:
            check(struct.unpack_from('<H', t.frames, i+18)[0] == m[1], ('pose size', i))
            first = None
            for k in range(0, step+4, 4):
                same = k < step and t.frames[a+k:a+k+4] == t.frames[i+k:i+k+4]
                if same and first is None:
                    first = k
                elif not same and first is not None:
                    self.art(base+cursor, i+first-cursor)
                    self.op(base+i+first, k-first, f'repeat {base+a+first} {k-first}')
                    cursor = i+k
                    first = None
            i += step
        self.art(base+cursor, stop-cursor)

    def authored(self):
        t, base = self.dst, self.dst.at['frames']
        # TRR vehicle hierarchies, animation descriptors and moveables.
        vehicles = {58, 59, 60, 118, 119, 137, 138, 139, 140, 182}
        check(set(t.index)-self.movs == vehicles, 'vehicle set')
        self.art(t.at['meshtrees']+3412*4, (4308-3412)*4)
        for slot in vehicles:
            self.art(t.at['moveables']+18*t.index[slot], 18)
        shift = 6 if self.pdp else 0
        groups = [(303+shift, 10), (532+shift, 6), (606+shift, 6), (996+shift, 7), (1144+shift, 6)]
        groups += [(162, 4), (1180, 1), (1210, 245)] if self.pdp else [(1154, 13)]
        for i, count in groups:
            self.art(t.at['anims']+i*32, count*32)
        # npcanim.py's original seated poses and monk gestures.
        seats = 1078416 if self.pdp else 1066256
        self.art(base+seats, 91920)
        self.pose(seats+91920, seats+107520, 7, 6)
        if not self.pdp:
            self.art(base+1173776, 1176336-1173776)
            return
        self.pose(1185936, 1201216, 0, 103)
        self.art(base+1219136, 80)      # motorbike
        self.art(base+1240416, 232)     # road vehicles
        self.pose(1240648, 1272008, 0, 103)
        self.duplicate(1272008, 1301984)
        self.pose(1301984, 1318784, 0, 103)  # sparring
        self.art(base+1318784, 96)      # pedal cycle
        self.duplicate(1318880, 1319200)
        self.art(base+1319200, 192)
        self.duplicate(1319392, 1320672)
        self.art(base+1320672, 192)
        self.pose(1320864, 1330304, 0, 103)
        # cinema_motion.py and the custom clips baked by the scene builder.
        for i, stop, rig, idle in [(1426,1429,7,6), (1429,1433,27,0), (1433,1435,7,6),
                                   (1435,1436,148,6), (1436,1437,184,0), (1437,1442,27,0),
                                   (1442,1443,16,7), (1443,1444,20,0)]:
            self.pose(t.anims[i][0], t.anims[stop][0], rig, idle)
        self.art(base+1647328, 1650416-1647328)   # cabin rigs
        self.duplicate(1809304, len(t.frames))

    def build(self):
        for field, _ in PDP_ARRAYS:
            pos = self.dst.at[field]-4
            for i in (pos, pos+2):
                self.word(i, struct.unpack_from('<H', self.data, i)[0])
        self.original()
        self.imported()
        if self.pdp:
            self.player()
        self.authored()
        return self.finish(self.dst.begin, self.dst.end)


def compile_animation(compiler, name):
    if name == 'DATA/GYM.DRV':
        return drivers(compiler, name)
    check(name in ('DATA/GYM.PDP', 'DATA/GYM.PHD'), name)
    return Animation(compiler, name).build()
