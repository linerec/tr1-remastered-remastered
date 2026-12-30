"""Replay the ordered town fits. See docs/TOWN_DATA.md."""
import argparse
import ast
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve()
CITY = HERE.parents[1]/'laras_home/city'
BOOK = CITY/'town.json'
TRC = 'city.trc'


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def read(path):
    return json.loads(path.read_text('utf-8-sig'))


def save(path, data):
    with tempfile.NamedTemporaryFile('w', encoding='utf8', newline='\n', dir=path.parent, delete=False) as f:
        json.dump(data, f, indent=2)
        f.write('\n')
    os.replace(f.name, path)


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        while block := f.read(2**20):
            h.update(block)
    return dict(bytes=path.stat().st_size, sha256=h.hexdigest())


def key(data):
    return hashlib.sha256(json.dumps(data, sort_keys=True).encode()).hexdigest()


def verify(path, spec):
    require(path.is_file() and not path.is_symlink(), f'missing file {path}')
    require(path.stat().st_size == spec['bytes'], f'wrong size {path}')
    require(digest(path)['sha256'] == spec['sha256'], f'wrong SHA-256 {path}')


def inventory(folder, files):
    diff = set(files) ^ {p.name for p in folder.iterdir()}
    require(not diff, f'{folder} missing or extra: {sorted(diff)}')
    for name, spec in files.items():
        verify(folder/name, spec)


def sections(path):
    size = path.stat().st_size
    with path.open('rb') as f:
        magic, count, side, chunk, prop, ground, _ = struct.unpack('<8s6I', f.read(32))
        end = 32+24*count
        require(magic == b'TRCITY01' and 0 < count <= 120 and end <= size < 2**31
                and side and chunk and side % chunk == 0, f'{path}: bad city header')
        rows, spans = {}, []
        for _ in range(count):
            tag, stride, at, length = struct.unpack('<4sIQQ', f.read(24))
            name = tag.decode('ascii')
            require(name not in rows and stride and not length % stride and not at % 16
                    and end <= at <= at+length <= size, f'{path}: damaged {name}')
            rows[name] = [stride, length//stride]
            if length:
                spans.append((at, at+length, name))
        for at, stop, name in sorted(spans):
            require(at >= end, f'{path}: overlapping {name}')
            end = stop
    for name in 'VERT INDX MESH THNG CHNK FACD GRID CELL MATS'.split():
        require(name in rows, f'{path}: missing {name}')
    require(rows['GRID'][1] == rows['CELL'][1] and rows['CHNK'][1] == (side//chunk)**2
            and prop <= ground and ground+rows['CHNK'][1] == rows['MESH'][1], f'{path}: bad chunk counts')
    return rows


def growth(before, after, row):
    # Two recorded rewrites replace old collision data. Even one further loss must fail.
    allowed = row.get('row_changes', {})
    for name, (stride, n) in before.items():
        require(name in after and after[name][0] == stride, f'lost or changed section {name}')
        diff = after[name][1]-n
        require(diff == allowed[name] if name in allowed else diff >= 0,
                f'{name} rows {n} -> {n+diff}, expected change {allowed.get(name, ">= 0")}')


def sources(row):
    """Include transitive local imports, including imports inside functions."""
    todo = [CITY/'run.py', CITY/row['script']]
    found = {}
    while todo:
        path = todo.pop()
        if path.name in found:
            continue
        found[path.name] = digest(path)
        for node in ast.walk(ast.parse(path.read_bytes(), str(path))):
            if isinstance(node, ast.Import):
                names = [a.name for a in node.names]
            elif isinstance(node, ast.ImportFrom) and node.module:
                names = [node.module]
            else:
                continue
            for name in names:
                local = CITY/(name+'.py')
                if local.is_file():
                    todo.append(local)
    for name in row.get('sources', []):
        found[name] = digest(CITY/name)
    if row.get('texconv'):
        found['texconv'] = digest(Path(os.environ.get('TEXCONV') or Path.home()/'tools/texconv/texconv.exe'))
    return found


def validate(book):
    names = [book['start']['name']]
    for r in book['steps']:
        name = r['step']
        require(re.fullmatch(r'fit_\w+', name) and name not in names, f'bad or repeated step {name}')
        require(r['base'] == names[-1], f"{name} needs {r['base']}, found {names[-1]}")
        require(r['script'] == name+'.py' and (CITY/r['script']).is_file(), f'{name}: missing script')
        require(r['reads'] and r['writes'] and r['why'], f'{name}: incomplete row')
        names.append(name)
    for x in book['extras']:
        require(book['target']['files'][x['file']] == {k:x[k] for k in ('bytes','sha256')},
                'external file differs from target: '+x['file'])
    return names


def link(src, dest):
    # Only into an empty slot. Never fall back to opening an existing destination.
    try:
        os.link(src, dest)
    except OSError:
        with src.open('rb') as f, dest.open('xb') as g:
            shutil.copyfileobj(f, g, 2**20)


def fit(row, old, files, entry, force):
    name = row['step']
    for n in row['reads']:
        require(n in files and (old/n).is_file(), 'missing input '+n)
    if entry.exists() and not force:
        result = read(entry/'files.json')
        inventory(entry/'out', result)
        print('reuse', name, flush=True)
        return result

    print('run', name, '-', row['why'], flush=True)
    with tempfile.TemporaryDirectory(dir=entry.parent) as temp:
        stage = Path(temp)/'step'
        new = stage/'out'
        new.mkdir(parents=True)
        # Fits only see an empty NEW. OLD and every other published folder are read-only inputs.
        subprocess.run([sys.executable, '-B', str(CITY/'run.py'), name, str(old), str(new)],
                       check=True, cwd=temp)
        made = {p.name for p in new.iterdir()}
        require(made, 'nothing written')
        require(made == set(row['writes']), f"wrote {sorted(made)}, expected {row['writes']}")
        result = files.copy()
        for n in made:
            p = new/n
            require(p.is_file() and not p.is_symlink() and p.stat().st_nlink == 1 and p.stat().st_size,
                    'empty or linked output '+n)
            result[n] = digest(p)
        require(result != files, 'unchanged output')
        if TRC in made:
            growth(sections(old/TRC), sections(new/TRC), row)
            if 'checkpoint' in row and result[TRC] != row['checkpoint']:
                print(name, 'differs from recorded checkpoint', result[TRC], flush=True)
        for n in files.keys()-made:
            link(old/n, new/n)
        save(stage/'files.json', result)
        if entry.exists():
            require(read(entry/'files.json') == result, 'same inputs gave different bytes')
            inventory(entry/'out', result)
        else:
            stage.rename(entry)
    return result


def publish(old, out, files, extras, root):
    # Assemble in a sibling directory and publish the complete set in one rename.
    inputs = {n:old/n for n in files}
    for x in extras:
        inputs[x['file']] = root/x['source']
    if out.exists() and any(out.iterdir()):
        inventory(out, {n:digest(p) for n, p in inputs.items()})
        print('already current', out)
        return
    with tempfile.TemporaryDirectory(dir=out.parent) as temp:
        ready = Path(temp)/'out'
        ready.mkdir()
        for n, p in inputs.items():
            link(p, ready/n)
        if out.exists():
            out.rmdir()
        ready.rename(out)
    print('made', out, len(inputs), 'files')


def advance(state, book):
    """One new fit per turn in the shared memory queue. Hits need no extra turns."""
    cache, root, out = (Path(state[k]) for k in ('cache', 'root', 'out'))
    old = Path(state['old'])
    files = state['files']
    inventory(old, files)
    if not state['index']:
        sections(old/TRC)
        for x in book['extras']:
            verify(root/x['source'], x)
    for i in range(state['index'], len(book['steps'])):
        row = book['steps'][i]
        name = row['step']
        try:
            stamp = key([state['key'], files, row, sources(row), sys.version, state['launcher']])
            entry = cache/(name+'-'+stamp)
            force = state['restart'] is not None and i >= state['restart']
            if state['restart'] is not None and not force:
                require(entry.exists(), 'missing or stale prefix, omit --from to rebuild')
            miss = force or not entry.exists()
            files = fit(row, old, files, entry, force)
            old = entry/'out'
            state.update(index=i+1, old=str(old), files=files, key=stamp)
        except Exception as e:
            raise ValueError(f'{name}: {e}') from e
        if miss and i+1 < len(book['steps']):
            return
    publish(old, out, files, book['extras'], root)
    state['done'] = True


def check(out, book, chunk):
    target = book['target']
    actual = sections(out/TRC)
    require(actual == target['sections'], 'section names, strides or row counts differ')
    inventory(out, target['files'])
    print('matched', target['name'], len(target['files']), 'sizes and hashes,', len(actual), 'sections', flush=True)
    result = subprocess.run([sys.executable, '-B', str(chunk), str(out/TRC)],
                            stdout=subprocess.PIPE, text=True, check=True)
    print(result.stdout, end='', flush=True)
    clean = re.search(r'chunks with fronts whose span differs:\s+0\b', result.stdout)
    limits = subprocess.run([sys.executable, '-B', str(HERE.with_name('limits.py')), str(out)])
    require(clean, 'chunk2.py: facade spans differ or no result')
    require(limits.returncode == 0, 'limits.py reported failures')


def add(book, after, name, why):
    names = validate(book)
    require(after in names, 'unknown base '+after)
    i = names.index(after)
    step = dict(step=name, script=name+'.py', reads=[TRC], writes=[TRC], why=why or name, base=after)
    if i < len(book['steps']):
        book['steps'][i]['base'] = name
    book['steps'].insert(i, step)
    validate(book)
    save(BOOK, book)
    print('added', name, 'after', after, '- review reads, writes, why and target pins')


def main():
    book = read(BOOK)
    if sys.argv[1:2] == ['_queued']:
        path = Path(sys.argv[2])
        state = read(path)
        require(state['book'] == key(book), 'town.json changed while queued')
        if 'chunk' in state:
            check(Path(state['out']), book, Path(state['chunk']))
        else:
            advance(state, book)
            save(path, state)
        return

    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='cmd', required=True)
    commands.add_parser('plan')
    insert = commands.add_parser('add')
    insert.add_argument('step')
    insert.add_argument('--after', required=True)
    insert.add_argument('--why')
    make = commands.add_parser('make')
    make.add_argument('start', type=Path)
    make.add_argument('--from', dest='restart', metavar='STEP')
    make.add_argument('--cache', type=Path)
    test = commands.add_parser('check')
    test.add_argument('--chunk', type=Path)
    for p in (make, test):
        p.add_argument('out', type=Path)
        for opt in ('root', 'heavy', 'python-sh', 'local'):
            p.add_argument('--'+opt, type=Path)
    args = parser.parse_args()
    names = validate(book)
    if args.cmd == 'add':
        return add(book, args.after, args.step, args.why)
    if args.cmd == 'plan':
        print('start', names[0], len(book['start']['files']), 'files')
        for i, r in enumerate(book['steps'], 1):
            print(f"{i:2} {r['base']} -> {r['step']}  {r['why']}")
            print('   ', ', '.join(r['reads']), '->', ', '.join(r['writes']))
        for x in book['extras']:
            print('supply', x['file'], 'from', x['source'])
        print('target', book['target']['name'])
        return

    local = args.local or Path('town.local.json')
    cfg = read(local) if args.local or local.exists() else {}

    def setting(name, default=None):
        value = getattr(args, name, None) or cfg.get(name) or default
        require(value, 'supply --'+name.replace('_','-')+' or set '+name+' in '+str(local))
        return Path(value).resolve()

    root = setting('root')
    out = args.out.resolve()
    heavy = setting('heavy', root/'job_closed_b/heavy.sh')
    launcher = setting('python_sh')
    # Use PATH order even on Windows, where CreateProcess otherwise tries System32 first.
    bash = setting('bash', shutil.which('bash'))
    cmd = [str(bash), heavy.as_posix(), 'bash', launcher.as_posix(), HERE.as_posix(), '_queued']
    state = dict(book=key(book), root=str(root), out=str(out))
    if args.cmd == 'check':
        state.update(chunk=str(setting('chunk', root/'job_joy/chunk2.py')))
        work = HERE.parents[1]  # checking a read-only pack must leave its parent alone
    else:
        start = args.start.resolve()
        work = setting('cache', out.parent/'.town-cache')
        for path in (work, out):
            require(path != start and start not in path.parents and path not in start.parents,
                    'keep start, cache and output separate')
        require(work != out and out not in work.parents and work not in out.parents, 'cache overlaps output')
        out.parent.mkdir(parents=True, exist_ok=True)
        work.mkdir(parents=True, exist_ok=True)
        restart = None
        if args.restart:
            require(args.restart in names[1:], 'unknown step '+args.restart)
            restart = names.index(args.restart)-1
        state.update(old=str(start), cache=str(work), index=0, files=book['start']['files'],
                     key=key(book['start']), launcher=digest(launcher), restart=restart)
    with tempfile.TemporaryDirectory(dir=work) as tmp:
        path = Path(tmp)/'state.json'
        save(path, state)
        while True:
            code = subprocess.run([*cmd, str(path)]).returncode
            if code:
                sys.exit(code)
            if args.cmd == 'check' or read(path).get('done'):
                break


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, struct.error, subprocess.CalledProcessError) as error:
        sys.exit(f'town: {error}')
