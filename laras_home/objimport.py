"""Copy moveable objects (a switch, a door, inventory models for the museum) from other TR1 levels into GYM.

TR1 Remastered keeps two copies of the animation data: the PHD's (classic) and the level's .PDP (the remastered
game's: anims, state changes, dispatches, anim commands, mesh trees, frames, moveables; the same records as the
PHD, nothing else in the file). Meshes live only in the PHD; the HD model of an object type is ITEM\\<name>.TRM,
chosen per level by the .MAP file ("SLOT=TRMNAME" lines; a slot without a line uses ITEM\\<SLOT>.TRM). So an
object comes over with: its PHD meshes (textures repacked into new tiles in GYM's palette), its PHD and PDP
animation records (re-based), and a MAP line when its TRM is not the default one.
"""
import struct

import numpy as np

ANIM = struct.Struct('<IBBHiiHHHHHHHH')          # 32 bytes
MOV = struct.Struct('<IHHIIH')                   # 18 bytes
PDP_ARRAYS = (('anims', 32), ('statechanges', 6), ('dispatches', 8), ('commands', 2), ('meshtrees', 4),
              ('frames', 2), ('moveables', 18))


# ---------------------------------------------------------------- PDP
def read_pdp(path):
    with open(path, 'rb') as stream:
        b = stream.read()
    o = 0
    P = {}
    for name, size in PDP_ARRAYS:
        n = struct.unpack_from('<I', b, o)[0]; o += 4
        P[name] = (n, b[o:o + n * size]); o += n * size
    assert o == len(b), (o, len(b))
    return P


def write_pdp(P):
    return b''.join(struct.pack('<I', P[name][0]) + P[name][1] for name, _ in PDP_ARRAYS)


class AnimSet:
    """the seven animation arrays of a PHD level or a PDP, as editable lists"""

    def __init__(self, src):
        get = (lambda k: getattr(src, k)) if not isinstance(src, dict) else (lambda k: src[k])
        n, raw = get('anims'); self.anims = [list(ANIM.unpack_from(raw, k * 32)) for k in range(n)]
        n, raw = get('statechanges'); self.sc = [list(struct.unpack_from('<HHH', raw, k * 6)) for k in range(n)]
        n, raw = get('dispatches'); self.disp = [list(struct.unpack_from('<hhhh', raw, k * 8)) for k in range(n)]
        n, raw = get('commands'); self.cmds = list(struct.unpack_from('<%dh' % n, raw))
        n, raw = get('meshtrees'); self.trees = list(struct.unpack_from('<%di' % n, raw))
        n, raw = get('frames'); self.frames = bytearray(raw)
        n, raw = get('moveables'); self.movs = [list(MOV.unpack_from(raw, k * 18)) for k in range(n)]

    def store(self, dst):
        arrays = dict(
            anims=(len(self.anims), b''.join(ANIM.pack(*a) for a in self.anims)),
            statechanges=(len(self.sc), b''.join(struct.pack('<HHH', *s) for s in self.sc)),
            dispatches=(len(self.disp), b''.join(struct.pack('<hhhh', *d) for d in self.disp)),
            commands=(len(self.cmds), struct.pack('<%dh' % len(self.cmds), *self.cmds)),
            meshtrees=(len(self.trees), struct.pack('<%di' % len(self.trees), *self.trees)),
            frames=(len(self.frames) // 2, bytes(self.frames)),
            moveables=(len(self.movs), b''.join(MOV.pack(*m) for m in self.movs)))
        for k, v in arrays.items():
            if isinstance(dst, dict):
                dst[k] = v
            else:
                setattr(dst, k, v)

    def anim_count(self, mov):
        """number of anims of a moveable: up to the next larger anim index of any moveable"""
        a = mov[5]
        later = [m[5] for m in self.movs if m[5] > a and m[5] != 0xFFFF]
        return (min(later) if later else len(self.anims)) - a

    def copy_object(self, S, oid, mesh_start, new_oid=None, tr2=False):
        """append object oid of AnimSet S as new_oid (default: the same id); its meshes start at mesh_start in the
        target; tr2: S holds TR2 data (frames converted to TR1's, sound and flip-effect commands dropped)"""
        m = [m for m in S.movs if m[0] == oid][0]
        new_oid = oid if new_oid is None else new_oid
        assert not any(t[0] == new_oid for t in self.movs), f'object {new_oid} already in the level'
        n_an = S.anim_count(m)
        a0 = m[5]
        da = len(self.anims) - a0
        # frames: from the moveable's frame offset up to the next object's frames (TR1 frames are variable
        # length - bbox, offset, count, 2 words per mesh - and the anims' frame size field is 0)
        f0 = m[4]
        later = [t[4] for t in S.movs if t[4] > f0]
        f1 = min(later) if later else len(S.frames)
        while len(self.frames) % 4:
            self.frames += b'\0\0'
        base = len(self.frames)
        if tr2:
            # TR2 frame sizes differ per anim (single-axis words make some poses shorter), so each anim's block -
            # from its frame offset to the next anim's - is converted with its own stride; blocks stay in order
            sizes = {}
            for a in S.anims[a0:a0 + n_an]:
                assert a[2] and sizes.get(a[0], a[2]) == a[2], ('frame size', a[0], a[2])
                sizes[a[0]] = a[2]
            starts = sorted(sizes)
            new_at = {}
            for o, e in zip(starts, starts[1:] + [f1]):
                new_at[o] = len(self.frames)
                stride, k = sizes[o] * 2, o
                while k + stride <= e:
                    self.frames += tr2_frame_to_tr1(S.frames, k, m[1])
                    k += stride
            frame_at = lambda off: new_at[off] if off in new_at else len(self.frames)
        else:
            frame_at = lambda off: off + base - f0
            self.frames += S.frames[f0:f1]
        # mesh tree
        nt = (m[1] - 1) * 4
        tree_at = len(self.trees)
        self.trees += S.trees[m[3]:m[3] + nt]
        # anims, state changes, dispatches, commands
        for a in S.anims[a0:a0 + n_an]:
            a = list(a)
            a[0] = frame_at(a[0])
            if tr2:
                a[2] = 0
            # fields: 0 frame offset, 1 rate, 2 frame size (words), 3 state, 4 speed, 5 accel, 6 frame start,
            # 7 frame end, 8 next anim, 9 next frame, 10/11 state changes count/at, 12/13 commands count/at
            a[8] = a[8] + da
            if a[10]:
                sc_at = len(self.sc)
                for s in S.sc[a[11]:a[11] + a[10]]:
                    d_at = len(self.disp)
                    for d in S.disp[s[2]:s[2] + s[1]]:
                        self.disp.append([d[0], d[1], d[2] + da, d[3]])
                    self.sc.append([s[0], s[1], d_at])
                a[11] = sc_at
            if a[12]:
                c_at = len(self.cmds)
                i = a[13]
                kept = 0
                for _ in range(a[12]):
                    c = S.cmds[i]; i += 1
                    nops = {1: 3, 2: 2, 5: 2, 6: 2}.get(c, 0)
                    if not (tr2 and c in (5, 6)):        # TR2 sound / flip-effect numbers mean other things in TR1
                        self.cmds += [c] + S.cmds[i:i + nops]; kept += 1
                    i += nops
                a[12] = kept
                a[13] = c_at if kept else 0
            self.anims.append(a)
        new = [new_oid, m[1], mesh_start, tree_at, frame_at(f0), a0 + da if n_an else 0xFFFF]
        self.movs.append(new)
        self.movs.sort(key=lambda t: t[0])
        return new


def tr2_frame_to_tr1(fr, k, nmesh):
    """one TR2 frame at byte k -> TR1 bytes: bbox (6), offset (3), mesh count, then 2 words per mesh with the low
    word first. TR2 writes the high word first and packs single-axis rotations into one word (flag 0x4000 x,
    0x8000 y, 0xC000 z; 10-bit angle); TR1 always has all three 10-bit angles."""
    head = struct.unpack_from('<9h', fr, k)
    p = k + 18
    rots = []
    for _ in range(nmesh):
        a = struct.unpack_from('<H', fr, p)[0]; p += 2
        t = a & 0xC000
        if t == 0:
            hi, lo = a, struct.unpack_from('<H', fr, p)[0]; p += 2
        else:
            ang = a & 0x3FF
            x, y, z = (ang if t == 0x4000 else 0), (ang if t == 0x8000 else 0), (ang if t == 0xC000 else 0)
            hi, lo = (x << 4) | (y >> 6), ((y & 0x3F) << 10) | z
        rots += [lo, hi]
    return struct.pack('<9hh%dH' % len(rots), *head, nmesh, *rots)


# ---------------------------------------------------------------- meshes and textures
def mesh_parts(md, off):
    o = off + 10
    nv = struct.unpack_from('<h', md, o)[0]; o += 2 + nv * 6
    nn = struct.unpack_from('<h', md, o)[0]; o += 2 + (nn * 6 if nn > 0 else -nn * 2)
    parts = {}
    for key, size in (('tr', 10), ('tt', 8), ('cr', 10), ('ct', 8)):
        n = struct.unpack_from('<h', md, o)[0]
        parts[key] = (o + 2, n, size)
        o += 2 + n * size
    return parts, o


def nearest_index(pal, cols):
    p = pal[1:].astype(np.int32)
    c = cols.astype(np.int32)
    d = ((c[:, None, :] - p[None, :, :]) ** 2).sum(2)
    return (d.argmin(1) + 1).astype(np.uint8)


class Packer:
    """shelf packer of texture rectangles into new 256x256 8-bit tiles"""

    def __init__(self, A):
        self.A = A
        self.tiles = []                      # (index in A.tiles8, bytearray)
        self.x = self.y = self.row = 256     # force a new tile on first use

    def place(self, w, h):
        if self.x + w > 256:
            self.x, self.y, self.row = 0, self.y + self.row, 0
        if self.y + h > 256:
            self.tiles.append(len(self.A.tiles8))
            self.A.tiles8.append(bytes(65536))
            self.x = self.y = self.row = 0
        at = (self.tiles[-1], self.x, self.y)
        self.x += w; self.row = max(self.row, h)
        return at

    def blit(self, tile, x, y, pix):
        t = bytearray(self.A.tiles8[tile])
        h, w = pix.shape
        for r in range(h):
            t[(y + r) * 256 + x:(y + r) * 256 + x + w] = pix[r].tobytes()
        self.A.tiles8[tile] = bytes(t)


class Importer:
    def __init__(self, A, P, say=print):
        """A: target PHD level (edited in place), P: target PDP dict (edited in place)"""
        self.A, self.P, self.say = A, P, say
        self.phd = AnimSet(A)
        self.pdp = AnimSet(P)
        self.pal = np.clip(np.frombuffer(A.palette, np.uint8).reshape(256, 3).astype(np.int32) * 4, 0, 255)
        self.md = bytearray(A.meshdata[1])
        self.mptr = list(struct.unpack('<%dI' % A.meshptrs[0], A.meshptrs[1]))
        self.packer = Packer(A)
        self.ot_maps = {}                     # source level path -> {objtex: new objtex}
        self.new_objtex = 0
        self.flat_cols = {}                   # (source level path, objtex) -> target palette index

    def _texture(self, S, t):
        key = S.path
        m = self.ot_maps.setdefault(key, {})
        t &= 0x7FFF
        if t in m:
            return m[t]
        attr, tile, uv = S.objtex[t]
        xs = [c[1] for c in uv]; ys = [c[3] for c in uv]
        if uv[3] == (0, 0, 0, 0):            # triangle textures: the 4th corner is unused
            xs, ys = xs[:3], ys[:3]
        x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
        src = np.frombuffer(S.tiles8[tile & 0x7FFF], np.uint8).reshape(256, 256)[y0:y1 + 1, x0:x1 + 1]
        spal = np.clip(np.frombuffer(S.palette, np.uint8).reshape(256, 3).astype(np.int32) * 4, 0, 255)
        lut = np.zeros(256, np.uint8)
        used = np.unique(src)
        lut[used] = nearest_index(self.pal, spal[used])
        lut[0] = 0
        pix = lut[src]
        nt, nx, ny = self.packer.place(pix.shape[1], pix.shape[0])
        self.packer.blit(nt, nx, ny, pix)
        nuv = []
        for k, c in enumerate(uv):
            if k == 3 and uv[3] == (0, 0, 0, 0):
                nuv.append(c)
            else:
                nuv.append((c[0], c[1] - x0 + nx, c[2], c[3] - y0 + ny))
        self.A.objtex.append([attr, nt, nuv])
        m[t] = len(self.A.objtex) - 1
        self.new_objtex += 1
        return m[t]

    def _flat_colour(self, S, t):
        """the target palette index of the mean colour of source object texture t (its opaque pixels)"""
        key = (S.path, t & 0x7FFF)
        if key not in self.flat_cols:
            attr, tile, uv = S.objtex[t & 0x7FFF]
            xs = [c[1] for c in uv]; ys = [c[3] for c in uv]
            if uv[3] == (0, 0, 0, 0):
                xs, ys = xs[:3], ys[:3]
            src = np.frombuffer(S.tiles8[tile & 0x7FFF], np.uint8).reshape(256, 256)[min(ys):max(ys) + 1,
                                                                                    min(xs):max(xs) + 1]
            spal = np.clip(np.frombuffer(S.palette, np.uint8).reshape(256, 3).astype(np.int32) * 4, 0, 255)
            px = src[src != 0]
            mean = spal[px].mean(0) if len(px) else np.array([128, 128, 128])
            self.flat_cols[key] = int(nearest_index(self.pal, mean[None, :])[0])
        return self.flat_cols[key]

    def _flatten(self, S, off):
        """mesh at off of S with its textured faces turned into coloured ones (their texture's mean colour, already a
        target palette index; the mesh's own coloured faces keep source indices for _mesh to convert). TR1 reads at
        most 4096 object textures (tomb1_orig 0x180090eb0), so models only seen in HD can go without."""
        md = S.meshdata[1]
        parts, end = mesh_parts(md, off)
        faces = {}
        for key, (o, n, size) in parts.items():
            faces[key] = [bytearray(md[o + k * size:o + (k + 1) * size]) for k in range(n)]
        spal = np.clip(np.frombuffer(S.palette, np.uint8).reshape(256, 3).astype(np.int32) * 4, 0, 255)
        for key in ('cr', 'ct'):
            for f in faces[key]:
                c = struct.unpack_from('<H', f, len(f) - 2)[0]
                struct.pack_into('<H', f, len(f) - 2, int(nearest_index(self.pal, spal[c & 0xFF][None, :])[0]))
        for src, dst in (('tr', 'cr'), ('tt', 'ct')):
            for f in faces[src]:
                struct.pack_into('<H', f, len(f) - 2, self._flat_colour(S, struct.unpack_from('<H', f, len(f) - 2)[0]))
                faces[dst].append(f)
            faces[src] = []
        m = bytearray(md[off:parts['tr'][0] - 2])
        for key in ('tr', 'tt', 'cr', 'ct'):
            m += struct.pack('<h', len(faces[key])) + b''.join(faces[key])
        return m

    def _mesh(self, S, off, flat=False):
        if flat:
            m = self._flatten(S, off)
            while len(self.md) % 4:
                self.md += b'\0\0'
            self.mptr.append(len(self.md))
            self.md += m
            return len(self.mptr) - 1
        mdS = S.meshdata[1]
        parts, end = mesh_parts(mdS, off)
        m = bytearray(mdS[off:end])
        spal = np.clip(np.frombuffer(S.palette, np.uint8).reshape(256, 3).astype(np.int32) * 4, 0, 255)
        for key in ('tr', 'tt'):
            o, n, size = parts[key]
            for k in range(n):
                p = o - off + k * size + size - 2
                struct.pack_into('<H', m, p, self._texture(S, struct.unpack_from('<H', m, p)[0]))
        for key in ('cr', 'ct'):
            o, n, size = parts[key]
            for k in range(n):
                p = o - off + k * size + size - 2
                c = struct.unpack_from('<H', m, p)[0]
                struct.pack_into('<H', m, p, int(nearest_index(self.pal, spal[c & 0xFF][None, :])[0]))
        while len(self.md) % 4:
            self.md += b'\0\0'
        self.mptr.append(len(self.md))
        self.md += m
        return len(self.mptr) - 1

    def add(self, S, SP, oid, new_oid=None, flat=False):
        """copy object oid from source level S (TR1 PHD or TR2) and its PDP SP (a dict from read_pdp), as new_oid;
        flat: its classic meshes get coloured faces instead of textures (see _flatten)"""
        # decided once per source level: the palette set below would make a second object of the same TR2 level look
        # like TR1 and keep its TR2 frames unconverted (drawn as stretched polygons)
        if not hasattr(S, 'is_tr2'):
            S.is_tr2 = not hasattr(S, 'palette')
        tr2 = S.is_tr2
        if tr2:
            S.palette = S.pal8                   # TR2's 8-bit tiles use the 8-bit palette, as TR1's do
        SA = AnimSet(S)
        mov = [m for m in SA.movs if m[0] == oid][0]
        ptrS = struct.unpack('<%dI' % S.meshptrs[0], S.meshptrs[1])
        first = None
        for k in range(mov[1]):
            i = self._mesh(S, ptrS[mov[2] + k], flat)
            first = i if first is None else first
        self.phd.copy_object(SA, oid, first, new_oid, tr2)
        self.pdp.copy_object(AnimSet(SP), oid, first, new_oid, tr2)
        self.say(f'import: object {oid} from {S.path.split(chr(92))[-1]} as {new_oid if new_oid is not None else oid}:'
                 f' {mov[1]} meshes at {first}' + (' (classic: flat colours)' if flat else ''))

    def finish(self):
        self.A.meshdata = (len(self.md) // 2, bytes(self.md))
        self.A.meshptrs = (len(self.mptr), struct.pack('<%dI' % len(self.mptr), *self.mptr))
        self.phd.store(self.A)
        self.pdp.store(self.P)
        self.say(f'import: {self.new_objtex} object textures in {len(self.packer.tiles)} new tiles')
        return self.new_objtex
