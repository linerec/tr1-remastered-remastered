"""Turn a new map into a recipe for the player's PC, on top of the reviewed first build. Developer side only.

    python -B -I laras_home/home_update.py GAME FIRST BASE TARGET NEW_DIRECTORY [--trace NPZ --via TRG --town BIN] [--pin]

GAME is the game folder. FIRST is the reviewed home_compile.py output (version 3.0) and BASE the files it makes.
TARGET is the tested folder 1 of the new version. Unchanged files keep their operations. GYM.TRG becomes the first
build plus a home_town payload, GYM.PHD and GYM.DRV the first build plus a delta, and TRR's own files are stored
whole. NEW_DIRECTORY receives home.recipe, its payloads and built/, the files whose bytes the new recipe settles:
install built/ over TARGET before the last check in the game. --pin writes the reviewed hashes to home_assets.json.

With --trace the level was packed anew (home_trace.py wrote the file): VIA is the GYM.TRG its builder started from and
TOWN the home_town payload VIA began as. GYM.TRG is then a home_weave payload and comes out byte for byte as tested.
home_release.json names the files this version adds, those it takes away, and those that lie beside trr_home.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import home_town  # noqa: E402
import home_weave  # noqa: E402

OWN = ('audio', 'art', 'vehicle', 'authored', 'sidecar', 'motion')
DELTA = {'DATA/GYM.PHD': 2, 'DATA/GYM.DRV': 1}
WINDOW = 32


def sha(data):
    return hashlib.sha256(data).hexdigest()


def windows(data, step=1):
    """A number for every WINDOW bytes in a row, one every step bytes."""
    n = len(data)-WINDOW+1
    if n <= 0:
        return np.zeros(0, np.uint64)
    word = np.empty(len(data)-7, np.uint64)          # eight bytes from every place on
    for k in range(8):
        word[k::8] = np.frombuffer(data, '<u8', (len(data)-k)//8, k)
    out = np.zeros(len(range(0, n, step)), np.uint64)
    with np.errstate(over='ignore'):
        for k in range(0, WINDOW, 8):
            out = out*np.uint64(0x9E3779B97F4A7C15)+word[k:k+n:step]
    return out


def foreign(parts, sources):
    """Stored bytes that also stand in a file of the games: {source: bytes found}."""
    mine = np.unique(np.concatenate([windows(p) for p in parts]))
    stored, found = b'\0'.join(parts), {}
    for name, data in sources:
        # Any copied run of 2 * WINDOW bytes covers a whole window at this step.
        w = windows(data, WINDOW)
        hit = np.flatnonzero(mine[np.minimum(np.searchsorted(mine, w), len(mine)-1)] == w)*WINDOW
        # Fewer than eight different values: counters, padding and file signatures. The rest is looked up byte for byte.
        real = {b for b in {data[k:k+WINDOW] for k in hit.tolist()} if len(set(b)) >= 8 and b in stored}
        if real:
            found[name] = sum(data[k:k+WINDOW] in real for k in hit.tolist())*WINDOW
    return found


class Recipe:
    def __init__(self, folder):
        self.folder = folder
        lines = (folder/'home.recipe').read_text(encoding='ascii').split('\n')
        if lines[0] != 'TRRH1' or lines[-2:] != ['done', '']:
            raise ValueError('not a Home recipe')
        self.sources, self.files, block = [], {}, None
        self.gone, self.needs = [], []
        for line in lines[1:-2]:
            word = line.split(' ', 1)[0]
            if word == 'source':
                self.sources.append(line.split(' ')[1:])
            elif word == 'file':
                name, size, digest = line.split(' ')[1:]
                block = self.files[name] = [int(size), digest, []]
            elif word != 'end':
                block[2].append(line)
        self.data = {s[2]: (folder/s[0][2:]).read_bytes() for s in self.sources if s[0].startswith('0/')}

    def payload(self, data, old=None):
        """The number of a stored file. A replaced one keeps its number, so nothing else moves."""
        digest = sha(data)
        entry = ['0/'+digest+'.bin', str(len(data)), digest]
        for k, s in enumerate(self.sources):
            if s[2] == digest:
                return k
        self.data[digest] = data
        if old is None:
            self.sources.append(entry)
            return len(self.sources)-1
        self.data.pop(self.sources[old][2])
        self.sources[old] = entry
        return old

    def drop(self, name):
        """Take a file out. The numbers of payloads only it reads are free for new ones: number() hands them out."""
        ops = self.files.pop(name)[2]
        old = int(ops[0].split(' ')[1])
        if len(ops) != 1 or not ops[0].startswith('copy ') or self.sources[old][0][0] != '0':
            raise ValueError(name+' is not a stored file')
        return [] if self.users(old) else [old]

    def source(self, name):
        return next(k for k, s in enumerate(self.sources) if s[0] == name)

    def users(self, number):
        """Files that read a payload. Only plain copies matter: nothing else is ever replaced."""
        return [n for n, (_, _, ops) in self.files.items() if any(o.split(' ')[1] == str(number) for o in ops
                                                                  if o.startswith('copy '))]

    def text(self, prior):
        out = ['TRRH1']+['source '+' '.join(s) for s in self.sources]
        out += [f'prior {name} {digest}' for name in sorted(prior) for digest in prior[name]]
        out += [f'gone {name}' for name in self.gone]
        out += [f'need {name} {size} {digest}' for name, size, digest in self.needs]
        for name, (size, digest, ops) in self.files.items():
            out += [f'file {name} {size} {digest}', *ops, 'end']
        return '\n'.join(out+['done', ''])


def main():
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for key in ('game', 'first', 'base', 'target', 'out'):
        cli.add_argument(key, type=Path)
    for key in ('trace', 'via', 'town'):
        cli.add_argument('--'+key, type=Path)
    cli.add_argument('--pin', action='store_true')
    a = cli.parse_args()
    catalog = json.loads((HERE/'home_assets.json').read_text(encoding='utf8'))
    pinned = catalog.get('firstRecipe', catalog['reviewedRecipe'])
    if sha((a.first/'home.recipe').read_bytes()) != pinned:
        raise SystemExit('FIRST is not the reviewed first build')
    catalog.setdefault('prior', {})
    recipe = Recipe(a.first)
    first = dict(catalog.get('firstFiles', {}))
    plants = next(k for k, s in enumerate(recipe.sources) if recipe.data.get(s[2], b'')[:4] == b'TRE1')
    assault = recipe.source('2/DATA/ASSAULT.TRG')
    a.out.mkdir()
    (a.out/'built/DATA').mkdir(parents=True)
    before = {n: {f[2], *recipe.files.get(n, [0, f[2]])[1:2]} for n, f in catalog['files'].items()}
    changed, authored, stored = [], set(catalog['authoredParts']), []
    plan = json.loads((HERE/'home_release.json').read_text(encoding='utf8'))
    free = []
    for name in plan['gone']:
        if name in recipe.files:
            free += recipe.drop(name)
            catalog['files'].pop(name, None)
    recipe.gone = sorted(plan['gone'])
    for name in plan['needs']:
        name = name if '/' in name else 'trr_city/'+name       # with a folder: what the level needs of trr_films
        data = (a.target/name).read_bytes()
        recipe.needs.append((name, len(data), sha(data)))
    for name, kind in plan['add'].items():
        if kind not in OWN:
            raise SystemExit(name+': only what TRR made is stored')
        data = (a.target/name).read_bytes()
        if any((a.game/g/name).exists() and sha((a.game/g/name).read_bytes()) == sha(data) for g in '23'):
            raise SystemExit(name+' is a file of the games')
        stored.append(data)
        if name not in recipe.files:              # the numbers of files that went are used again, so no other moves
            digest = sha(data)
            old = free.pop() if free and all(s[2] != digest for s in recipe.sources) else None
            recipe.files[name] = [len(data), digest, [f'copy {recipe.payload(data, old)} 0 {len(data)}']]
            changed.append(name)
        catalog['files'][name] = [kind, '', sha(data)]
    if free:
        raise SystemExit(f'{len(free)} payloads nobody reads any more: add removing them')
    for name, (kind, src, known) in catalog['files'].items():
        size, digest, ops = recipe.files[name]
        data = (a.target/name).read_bytes()
        now = sha(data)
        # A picture the builder packs itself counts as our reference of it. Nothing else may be taken for known: after a run with --pin
        # the catalog has this version's own checksums, and the recipe would keep the first build's files.
        if now == digest or (name in catalog['native'] and now == known):
            continue
        changed.append(name)
        if name == 'DATA/GYM.TRG' or name in DELTA:
            base = (a.base/name).read_bytes()
            if sha(base) != digest:
                raise SystemExit('BASE is not what the first build makes: '+name)
            first[name] = digest
            if len(base) > len(data):
                ops.insert(0, f'first {len(base)}')
            if name not in DELTA and a.trace:
                town = a.town.read_bytes()
                patch = home_weave.encode(base, data, np.load(a.trace)['number'], len(home_town.split(a.via.read_bytes())[2]), town, a.game)
                ops.append(f'weave {recipe.payload(patch)} {plants} {assault}')
            elif name in DELTA:
                patch = home_town.pack_delta(data, base, DELTA[name])
                if home_town.apply_delta(patch, base) != data:
                    raise SystemExit('delta: '+name)
                ops.append(f'delta {recipe.payload(patch)}')
            else:
                patch, data = home_town.encode(base, data, a.game)
                (a.out/'built'/name).write_bytes(data)
                ops.append(f'town {recipe.payload(patch)} {plants} {assault}')
            authored.add(sha(patch))
            stored.append(patch)
        elif kind in OWN and len(ops) == 1 and ops[0].startswith('copy '):
            old = int(ops[0].split(' ')[1])
            alone = recipe.users(old) == [name]
            ops[0] = f'copy {recipe.payload(data, old if alone else None)} 0 {len(data)}'
            stored.append(data)
        else:
            raise SystemExit(f'{name} ({kind}) changed: add a way to record it')
        recipe.files[name] = [len(data), sha(data), ops]
        catalog['files'][name] = [kind, src, sha(data)]
        print(name, kind, len(data), flush=True)
    # Whoever has a file of an earlier version, with or without our cache, gets the new one.
    for name, digests in before.items():
        old = {*catalog['prior'].get(name, []), *digests}-{f[1] for n, f in recipe.files.items() if n == name}
        if old:
            catalog['prior'][name] = sorted(old)
    games = [(s[0], (a.game/s[0]).read_bytes()) for s in recipe.sources if s[0][0] in '23']
    copied = foreign(stored, games)
    if copied:
        raise SystemExit(f'game content in the new payloads: {copied}')
    wrong = [n for n, f in recipe.files.items() if f[1] != sha((a.target/n).read_bytes()) and f[1] != catalog['native'].get(n)]
    if wrong or {*recipe.files} != {*catalog['files']}:
        raise SystemExit(f'the recipe does not build TARGET: {wrong[:6]}')
    text = recipe.text(catalog['prior']).encode('ascii')
    (a.out/'home.recipe').write_bytes(text)
    for s in recipe.sources:
        if s[0].startswith('0/'):
            (a.out/s[0][2:]).write_bytes(recipe.data[s[2]])
    print(len(changed), 'files changed,', len(recipe.sources), 'inputs, recipe', sha(text))
    if a.pin:
        live = {s[2] for s in recipe.sources}
        catalog.update(gone=recipe.gone, needs={n: h for n, _, h in recipe.needs})
        catalog.update(firstRecipe=pinned, firstFiles=first, reviewedRecipe=sha(text),
                       authoredParts=sorted(p for p in authored if p in live))
        (HERE/'home_assets.json').write_text(json.dumps(catalog, indent=1, sort_keys=True)+'\n', encoding='utf8', newline='')


if __name__ == '__main__':
    main()
