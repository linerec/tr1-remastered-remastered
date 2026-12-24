"""The films' folder as it is shipped: every picture once.

    python -B share.py IN OUT [--far FAR.json] [--alone NAME ...]      IN: a trr_films folder as the builders write it. OUT: must not exist
    python -B share.py --check IN OUT [--far FAR.json]                 reads OUT again and compares every picture with IN

Sets and models hold all their pictures, and many hold the same ones. Here a picture that two or more files want goes to OUT/pictures/NAME.bc7,
and one that only one file wants stays in it, once. The files then name their pictures (src/film_pictures.h reads both layouts).
FAR.json: {"sets/desert": {"3": 4}}: picture 3 of that file is never seen from near; it begins four sizes smaller, and the program makes the
larger ones, softly. --alone: files that must not lean on the shared folder (what the archive of Lara's Home takes along: the entrance on the hill).
Everything else is copied as it is.
"""
import argparse
import collections
import hashlib
import json
import shutil
import struct
from pathlib import Path

TEX, TEX_ONCE, FILE = 0x58455454, 0x32455454, 0x43495054


def sizes(side, mips):
    return [max(1, (max(1, side >> m)+3)//4)**2*16 for m in range(mips)]


def held(data, at, side, count, mips):
    """The pictures of both kinds out of the old layout: [kind][picture] -> bytes of all sizes."""
    b = sizes(side, mips)
    out = [[bytearray() for _ in range(count)] for _ in range(2)]
    for kind in range(2):
        for n in b:
            for p in out[kind]:
                p += data[at:at+n]
                at += n
    if any(len(p) != sum(b) for k in out for p in k):
        raise ValueError('cut short')
    return out, at


class Pictures:
    """What one file holds: where they begin, how many, how large; what stands before and behind them."""

    def __init__(self, path):
        d = path.read_bytes()
        self.path, self.ok = path, False
        if path.suffix == '.tex':
            head = struct.unpack_from('<8I', d)
            if head[0] != TEX:
                return
            self.head, (self.side, self.count, self.mips) = head, head[1:4]
            self.kinds, end = held(d, 32, self.side, self.count, self.mips)
            self.behind = d[end:]
        else:
            if d[:8] != b'TRFILM01':
                return
            n = struct.unpack_from('<I', d, 8)[0]
            self.sections = [struct.unpack_from('<4sIQQ', d, 16+24*k) for k in range(n)]
            self.data = d
            at, size = next(((a, s) for t, _, a, s in self.sections if t == b'PICS'), (0, 0))
            if size < 16:
                return
            self.side, self.count, self.mips, kind = struct.unpack_from('<4I', d, at)
            if kind or not self.count:
                return
            self.kinds, _ = held(d, at+16, self.side, self.count, self.mips)
        self.ok = True

    def write(self, path, rows, own):
        """rows: [(name, level, index in own or -1)]; own: the pictures that stay in the file."""
        table, at = b'', []
        start = 32+24*len(rows)+(len(self.behind) if path.suffix == '.tex' else 0) if path.suffix == '.tex' else 16+24*len(rows)
        for p in own:
            at.append(start)
            start += len(p)
        for name, level, k in rows:
            table += name+struct.pack('<2I', level, at[k] if k >= 0 else 0)
        path.parent.mkdir(parents=True, exist_ok=True)
        if path.suffix == '.tex':
            path.write_bytes(struct.pack('<8I', TEX_ONCE, *self.head[1:])+table+self.behind+b''.join(own))
            return
        pics = struct.pack('<4I', self.side, self.count, self.mips, 2)+table+b''.join(own)
        pos, toc, body = 16+24*len(self.sections), b'', []
        for t, stride, a, size in self.sections:
            raw = pics if t == b'PICS' else self.data[a:a+size]
            pos = (pos+15) & ~15
            toc += struct.pack('<4sIQQ', t, stride, pos, len(raw))
            body.append((pos, raw))
            pos += len(raw)
        out = bytearray(self.data[:16]+toc)
        for p, raw in body:
            out += b'\0'*(p-len(out))+raw
        path.write_bytes(out)


def files_of(folder):
    return sorted([*folder.glob('sets/*/city.tex'), *folder.glob('models/*.fmd')])


def key(folder, path):
    n = path.relative_to(folder).as_posix()
    return n.rsplit('/', 1)[0] if n.startswith('sets/') else n.rsplit('.', 1)[0]


def cut(p, kind, k, far):
    """One picture from its first shipped size on, and the name it gets: md5 of the file it would be."""
    level = min(int(far.get(str(k), 0)), max(0, p.side.bit_length()-5))       # 16 a side at least
    data = bytes(p.kinds[kind][k][sum(sizes(p.side, p.mips)[:level]):])
    file = struct.pack('<4I', FILE, p.side >> level, p.mips-level, kind)+data
    return hashlib.md5(file).digest(), level, data, file


def share(folder, out, far, alone):
    if out.exists():
        raise SystemExit(f'{out} is there already')
    known, wanted = {}, collections.defaultdict(set)
    for path in files_of(folder):                                       # one after the other: a set has up to 90 MB
        p = Pictures(path)
        if p.ok:
            name = key(folder, path)
            for kind in range(2):
                for k in range(p.count):
                    wanted[cut(p, kind, k, far.get(name, {}))[0]].add(name)
    common = {n for n, w in wanted.items() if len(w-alone) > 1}
    before = after = 0
    for path in sorted(folder.rglob('*')):
        if not path.is_file():
            continue
        to = out/path.relative_to(folder)
        to.parent.mkdir(parents=True, exist_ok=True)
        p = Pictures(path) if path.name == 'city.tex' or path.suffix == '.fmd' else None
        if not p or not p.ok:
            shutil.copyfile(path, to)
            continue
        name, rows, own, place = key(folder, path), [], [], {}
        for kind in range(2):
            for k in range(p.count):
                n, level, data, file = cut(p, kind, k, far.get(name, {}))
                if n in common and name not in alone:
                    rows.append((n, level, -1))
                    q = out/'pictures'/(n.hex()+'.bc7')
                    if n not in known:
                        q.parent.mkdir(parents=True, exist_ok=True)
                        q.write_bytes(file)
                        known[n] = len(file)
                else:
                    if n not in place:
                        place[n] = len(own)
                        own.append(data)
                    rows.append((n, level, place[n]))
        p.write(to, rows, own)
        before, after = before+path.stat().st_size, after+to.stat().st_size
    print(f'{len(known)} pictures in the shared folder, {sum(known.values())/1e6:.1f} MB; sets and models {before/1e6:.1f} MB -> {after/1e6:.1f} MB')


def check(folder, out, far):
    seen = 0
    for path in files_of(folder):
        p = Pictures(path)
        if not p.ok:
            continue
        q, name = (out/path.relative_to(folder)).read_bytes(), key(folder, path)
        if path.suffix == '.tex':
            base, start = 0, 32
            if struct.unpack_from('<I', q)[0] != TEX_ONCE or q[4:32] != struct.pack('<7I', *p.head[1:]) or q[32+48*p.count:32+48*p.count+len(p.behind)] != p.behind:
                raise SystemExit(f'{name}: another head')
        else:
            n = struct.unpack_from('<I', q, 8)[0]
            sections = [struct.unpack_from('<4sIQQ', q, 16+24*k) for k in range(n)]
            for (t, s, a, z), (t2, s2, a2, z2) in zip(p.sections, sections, strict=True):
                if t != t2 or s != s2 or (t != b'PICS' and p.data[a:a+z] != q[a2:a2+z2]):
                    raise SystemExit(f'{name}: section {t} is another one')
                if t == b'PICS':
                    base = a2
            start = base+16
        for i in range(2*p.count):
            kind, k = divmod(i, p.count)
            n, level, at = struct.unpack_from('<16s2I', q, start+24*i)
            want, lv, data, file = cut(p, kind, k, far.get(name, {}))
            got = q[base+at:base+at+len(data)] if at else (out/'pictures'/(n.hex()+'.bc7')).read_bytes()[16:]
            if n != want or level != lv or got != data or (not at and (out/'pictures'/(n.hex()+'.bc7')).read_bytes()[:16] != file[:16]):
                raise SystemExit(f'{name}: picture {k} of kind {kind} is another one')
            seen += 1
    print(seen, 'pictures compared, all as they were')


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('folder', type=Path)
    a.add_argument('out', type=Path)
    a.add_argument('--far', type=Path)
    a.add_argument('--alone', nargs='*', default=[])
    a.add_argument('--check', action='store_true')
    a = a.parse_args()
    far = json.loads(a.far.read_text(encoding='utf8')) if a.far else {}
    if a.check:
        check(a.folder, a.out, far)
    else:
        share(a.folder, a.out, far, set(a.alone))


if __name__ == '__main__':
    main()
