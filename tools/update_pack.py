"""The list of a release (trr-update.txt) and what an update from the last one needs. docs/UPDATES.md.

    python -B tools/update_pack.py --version 4.1.0 --mod DIR --home DIR --films DIR --previous OLD.txt --out DIR
                                   [--note TEXT] [--online DLL] [--from 4.0.0] [--no-files]

--mod, --home, --films: the unpacked release folders of package.ps1 (dist/stage/TRR-V, ...-LarasHome, ...-Films).
Writes to OUT:
  trr-update.txt, TRR-V.pack   both go to the GitHub release V; the list there names the DLL of --online
  TRR-V-Update/, .zip          for download sites: the same update as plain files, for whoever has --from or later
The first list ever has no --previous and --no-files: it only writes down what that version shipped.
"""
import argparse
import ctypes
import hashlib
import re
import shutil
import zipfile
from pathlib import Path

LZMS = 5


def compress(data):
    dll = ctypes.WinDLL('cabinet.dll')
    size, handle, need = ctypes.c_size_t, ctypes.c_void_p(), ctypes.c_size_t()
    if not dll.CreateCompressor(LZMS, None, ctypes.byref(handle)):
        raise OSError('CreateCompressor')
    try:
        room = ctypes.create_string_buffer(len(data) + len(data) // 8 + 65536)
        if not dll.Compress(handle, data, size(len(data)), room, size(len(room)), ctypes.byref(need)):
            raise OSError('Compress')
        return room.raw[:need.value]
    finally:
        dll.CloseCompressor(handle)


def number(v):
    return tuple(int(x) for x in v.split('.')) + (0,) * (4 - v.count('.'))


def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while block := f.read(1 << 22):
            h.update(block)
    return h.hexdigest()


def seal(lines):
    text = ''.join(x + '\n' for x in lines)
    return text + 'end ' + hashlib.sha256(text.encode('ascii')).hexdigest() + '\n'


def read(path):
    text = path.read_bytes().decode('ascii')
    lines = text.splitlines()
    assert seal(lines[:-1]) == text, f'{path} is damaged'
    rows = [x.split('\t') for x in lines[1:-1]]
    return {'version': next(r[1] for r in rows if r[0] == 'version'),
            'packs': [r[1:] for r in rows if r[0] == 'pack'],
            'files': {r[2]: r for r in rows if r[0] == 'file'},
            'gone': {r[1]: r[2] for r in rows if r[0] == 'gone'},
            'was': {(r[1], r[2]) for r in rows if r[0] == 'was'}}


def collect(a):
    out = {'tomb1.dll': ('mod', a.mod / 'tomb1.dll')}
    for part, top in (('home', a.home / 'LarasHome/1'), ('films', a.films / 'Films/1')):
        for f in sorted(top.rglob('*')):
            name = f.relative_to(top).as_posix()
            if f.is_file() and name not in out:            # the gate on the hill is in both: it belongs to the home
                assert re.fullmatch(r'trr_(home|city|films|video|quests|vehicles|sounds|shaders|materials)/[\w. ()/-]+', name, re.A) and len(name) <= 180, name
                out[name] = (part, f)
    return out


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--version', required=True)
    for x in ('mod', 'home', 'films', 'out'):
        p.add_argument('--' + x, type=Path, required=True)
    p.add_argument('--previous', type=Path)
    p.add_argument('--online', type=Path)
    p.add_argument('--from', dest='base')
    p.add_argument('--note', default='')
    p.add_argument('--no-files', action='store_true')
    a = p.parse_args()
    assert re.fullmatch(r'\d+(\.\d+){1,3}', a.version) and a.note.isascii() and '\t' not in a.note and len(a.note) <= 300
    old = read(a.previous) if a.previous else {'version': a.version, 'packs': [], 'files': {}, 'gone': {}, 'was': set()}
    assert not a.previous or number(a.version) > number(old['version'])
    base = a.base or old['version']
    here = collect(a)
    a.out.mkdir(parents=True, exist_ok=True)
    pack_name, packs = f'TRR-{a.version}.pack', list(old['packs'])
    was, gone = set(old['was']), dict(old['gone'])
    online, plain, at, shipped = [], [], 0, []
    plain_top = a.out / f'TRR-{a.version}-Update'
    if plain_top.exists():
        shutil.rmtree(plain_top)
    pack = None if a.no_files else open(a.out / pack_name, 'wb')
    for name, (part, path) in here.items():
        real = a.online if name == 'tomb1.dll' and a.online else path
        size, digest, before = real.stat().st_size, sha(real), old['files'].get(name)
        gone.pop(name, None)
        same = before and before[5] == digest and name != 'tomb1.dll'
        since = before[3] if same else a.version
        if before and not same:
            was.add((name, before[5]))
        head = ['file', part, name, since]
        if same or a.no_files:
            online.append(head + [str(size), digest] + (before[6:] if same else ['-']))
        else:
            data = real.read_bytes()
            small = compress(data)
            kind, body = ('lzms', small) if len(small) < len(data) * .97 else ('raw', data)
            pack.write(body)
            online.append(head + [str(size), digest, kind, str(len(packs)), str(at), str(len(body))])
            at += len(body)
        carried = not a.no_files and number(since) > number(base)
        if carried:
            to = plain_top / 'trr_update/files' / name
            to.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, to)
            shipped.append(name)
        plain.append(head + [str(path.stat().st_size), sha(path) if real is not path else digest, 'plain' if carried else '-'])
    for name, row in old['files'].items():
        if name not in here:
            gone[name] = a.version
            was.add((name, row[5]))
    if pack:
        pack.close()
        packs.append([a.version, pack_name, str(at)])
    # A file of each part that shows it is installed.
    films = [n for n, (part, _) in here.items() if part == 'films' and n.endswith('.film')]
    kept = [n for n in films if n in old['files']] or films
    parts = [['part', 'mod', '-'], ['part', 'home', 'trr_home/home.recipe'], ['part', 'films', min(kept)]]
    assert 'trr_home/home.recipe' in here

    def lines(rows, pack_rows):
        body = parts + [['pack'] + x for x in pack_rows] + rows
        body += [['gone', n, v] for n, v in sorted(gone.items())] + [['was', *x] for x in sorted(was)]
        return ['TRR-UPDATE 1', f'version\t{a.version}', f'note\t{a.note}'] + ['\t'.join(x) for x in body]

    (a.out / 'trr-update.txt').write_bytes(seal(lines(online, packs)).encode('ascii'))
    print(f'{a.version}: {len(here)} files, {len(shipped)} changed since {base}, {len(gone)} gone; pack {at / 1e6:.1f} MB')
    if a.no_files:
        return
    (plain_top / 'trr_update/trr-update.txt').write_bytes(seal(lines(plain, [])).encode('ascii'))
    (plain_top / 'README.txt').write_bytes((
        f'TRR {a.version} - update from {base} or later\n\n'
        '1. Close the game.\n'
        '2. Copy the folder trr_update into the folder 1 of Tomb Raider I-III Remastered.\n'
        '   (Steam: right-click the game > Manage > Browse local files.)\n'
        '3. Start Tomb Raider I and choose "Update now". TRR adds, replaces and removes its own files, then asks you to\n'
        '   start the game again. Your settings and saves stay as they are.\n\n'
        f'Older than {base}, or something is missing? Use the full download instead.\n').replace('\n', '\r\n').encode('ascii'))
    with zipfile.ZipFile(a.out / f'TRR-{a.version}-Update.zip', 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for f in sorted(plain_top.rglob('*')):
            if f.is_file():
                z.write(f, f.relative_to(plain_top.parent).as_posix())


if __name__ == '__main__':
    main()
