"""Generate Home's source inventory and recipe plan without promoting a candidate to reviewed."""
import argparse
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
HOME = ROOT/'laras_home'
ASSETS = HOME/'home_assets.json'
PLAN = HOME/'home_release.json'


@dataclass(frozen=True)
class Kind:
    source: str
    target: str
    names: str
    reason: str = ''   # private if nonempty


def sea():
    code = (ROOT/'src/sea_voice.cpp').read_text('utf8')
    names = re.findall(r'L"(\w+)"', code.split('name[Whichs] = {')[1].split('}')[0])
    if not names:
        raise ValueError('cannot read sea_voice.cpp')
    return ' '.join('sea/' + n + '.ogg' for n in names)


def recordings():
    # These additions to FIRST have no definition in the source folder.
    yield from 'doors.sound house.sound kingsmere.sound story_clarinet.wav mountain_high.wav mountain_high.wav.lip'.split()
    for door in ('front', 'study'):
        for action in ('open', 'push', 'shut'):
            yield f'{door}_{action}.wav'
    yield 'film_41a956716006a59f.wav'
    yield 'film_bb218ba365709702.wav'
    for key in ('4443fd11ab4e50e0', '64d0095c3e298192', '686d1d29df92b62d_6050', '77e75278d2523a58'):
        yield f'film_{key}.wav'
        yield f'film_{key}.wav.lip'
    for i in range(40, 49):
        if i != 42:
            yield f'reel{i}_sfx.wav'


# The source of names, their installation directory, and exclusions. A need
# is never a wildcard. New files in a data folder require a decision here.
KINDS = (
    Kind('TARGET', 'DATA', 'GYM.HGP GYM.LND GYM.RWT GYM.WCL'),
    Kind('TARGET', 'TEX', ' '.join(f'{i}.DDS' for i in (*range(6600, 6627), *range(6700, 6760)))),
    Kind('TARGET', 'trr_vehicles', 'kingsmere.vehicle'),
    Kind('TARGET', 'trr_sounds', ' '.join(recordings())),
    Kind('quests', 'trr_quests', '*.quest'),
    Kind('sounds', 'trr_sounds', '*.sound'),
    Kind('vehicles_def', 'trr_vehicles', '*.vehicle'),
    Kind('City', 'trr_city', 'city.trc city.tex street.tex far rooms.trr deep.trr'),
    Kind('City', 'trr_city', 'beasts.trp people.tex people.trp citizens.dat minds.dat kingsmere.folk'),
    Kind('City', 'trr_city', 'kingsmere.map lara_moves.bin print1908.dds gunfx.dds blood.dds museum.mus'),
    Kind('City', 'trr_city', 'shore.bin beach.cloth whale.bin ' + sea()),  # JOY voice
    Kind('City', 'trr_city', 'hill.look country.look litter.map leaves.art air.map mist.map'),
    Kind('City', 'trr_city', 'city.snd cry.snd fight.snd street.snd joy.snd venice.snd ropeway.snd footsteps.snd rewind.snd'),
    Kind('City', 'trr_city', 'deep.snd voices.trv'),  # only after bank checks below
    Kind('Gate', 'trr_films', 'sets/home_gate/city.trc sets/home_gate/city.tex sets/nothing/city.trc '
                              'sets/nothing/city.tex models/peak_doors.fmd models/towerdoor.fmd'),
    Kind('quests', '', 'gaps.txt check_known.txt', 'authoring and checker notes'),
    Kind('City', '', 'finds.json print2_manifest.json', 'build indices and placement report, no runtime reader'),
    Kind('City', '', 'LICENSE.txt', 'package takes the reviewed licence from the tree'),
    Kind('City', '', 'home.trsb', 'local map board'),
    Kind('City', '', 'drive.trva', 'optional unreviewed vehicle recordings'),
    Kind('City', '', 'deep.sources.tsv', 'local recording provenance'),
    Kind('City', '', 'music/* tracks/* *.mp3 *.flac *.mid', 'outside music or unreviewed audio'),
    Kind('City', '', '2/* 3/* tr2/* tr3/* *.tr2 *.tr3 tomb2* tomb3*', 'second or third game'),
    Kind('City', '', 'voices_*.trv', 'alternate voice bank'),
)

# Permitted recipe outputs, never candidates for a raw file copy from GAME.
OUTPUT = {
    'DATA': r'GYM\.(?:PHD|TRG|PDP|TEX|MAP|MOT|BIK|CLB|DRV|SRF|LND|GRP|HGP|RWT|WCL|SET|motions\.json)',
    'TEX': r'\d+\.DDS', 'ITEM': r'[\w-]+\.TRM', 'SFX': r'MAIN\.SFX',
    'VFX': r'[\w-]+\.DDS', 'trr_materials': r'\d+\.DDS',
    'trr_sounds': r'[\w-]+\.(?:sound|wav|wav\.lip)',
    'trr_quests': r'[\w-]+(?:\.ko)?\.quest',
    'trr_vehicles': r'[\w-]+\.(?:vehicle|mot|motions\.json)',
}


def target(name):
    folder, _, leaf = name.partition('/')
    return folder in OUTPUT and re.fullmatch(OUTPUT[folder], leaf, re.ASCII) is not None


def digest(path):
    with path.open('rb') as f:
        h = hashlib.sha256()
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
        return h.hexdigest()


def bank_problem(path, sha):
    with path.open('rb') as f:
        magic = f.read(8)
        f.seek(0)
        if path.name == 'deep.snd' or magic == b'TRCSND01':
            tag, count, clips = struct.unpack('<8sII16x', f.read(32))
            if tag != b'TRCSND01' or not count or not clips or 32+56*count+32*clips > path.stat().st_size:
                return f'invalid {path.name} header'
            groups = own = 0
            for _ in range(count):
                variants, pad = struct.unpack('<28xI20x4s', f.read(56))
                if pad == b'own\0':
                    groups += 1
                    own += variants
            if groups:
                return f'PRIVATE {path.name} has {own} own clips in {groups} groups. Rebuild without them before packing!'
        if path.name == 'voices.trv' or magic == b'TRVOICE1':
            f.seek(0)
            key = 'fcf50b35'
            header = f.read(24)
            if sha.startswith(key) or bytes.fromhex(key) in header or bytes.fromhex(key)[::-1] in header:
                return 'PRIVATE voices.trv key ' + key
            tag, count, rate, head, _ = struct.unpack('<8sIIII', header)
            size = path.stat().st_size - 24 - 24*count - head
            if tag != b'TRVOICE1' or not 0 < count <= 200000 or not 8000 <= rate <= 48000 or head > 65536 or size < 0:
                return 'invalid voices.trv header'
            last = -1
            for n, at, length, frames, _ in struct.iter_unpack('<QIIII', f.read(24*count)):
                if key in f'{n:016x}':
                    return 'PRIVATE voices.trv key ' + key
                if last >= n or not length or not frames or at+length > size or frames > rate*120:
                    return 'invalid voices.trv index'
                last = n
    return ''


def read(path):
    return json.loads(path.read_text('utf-8'))


def write(path, value):
    tmp = path.with_suffix('.json.new')
    tmp.write_text(json.dumps(value, indent=1, sort_keys=True)+'\n', encoding='utf8', newline='\n')
    tmp.replace(path)


def generate(catalog, errors):
    files = catalog['files']
    add, sources, needs = {}, {}, {}
    for name in files:
        if not target(name):
            errors.append('no recipe kind ' + name)
    for k in KINDS:
        if k.reason:
            continue
        if k.source == 'TARGET':
            for leaf in k.names.split():
                name = k.target + '/' + leaf
                if name not in files:
                    errors.append('missing reviewed addition ' + name)
                else:
                    add[name] = files[name][0]
            continue
        if k.source in ('City', 'Gate'):
            for leaf in k.names.split():
                if private(k.source, leaf):
                    errors.append('private file in needs ' + leaf)
                needs[k.target + '/' + leaf] = k.source + '/' + leaf
            continue
        for p in sorted((HOME/k.source).rglob('*')):
            if p.is_dir():
                continue
            leaf = p.relative_to(HOME/k.source).as_posix()
            if private(k.source, leaf):
                continue
            name = k.target + '/' + leaf
            if not any(p.match(pat) for pat in k.names.split()) or not target(name) or p.is_symlink():
                errors.append('no source kind ' + k.source + '/' + leaf)
                continue
            sources[name] = [k.source + '/' + leaf, digest(p)]
            add[name] = 'authored'
            if p.suffix == '.sound':
                for wav in re.findall(r'(?im)^\s*file\s*=\s*([^\s#;]+)', p.read_text('utf-8-sig')):
                    audio = k.target + '/' + wav
                    if not target(audio) or not wav.endswith('.wav'):
                        errors.append('unreviewed sound path ' + audio)
                    else:
                        add[audio] = 'audio'
    for name in files.keys() - sources.keys():
        if name.startswith('trr_quests/'):
            errors.append('gone from source, still in reviewed files ' + name)
    if not any(n.startswith('trr_quests/') for n in sources):
        errors.append('no quest files')
    for name in sources:
        if name.endswith('.quest'):
            stem = name.removesuffix('.quest').removesuffix('.ko')
            if stem+'.quest' not in sources or stem+'.ko.quest' not in sources:
                errors.append('missing quest pair ' + stem)
    if len(needs) > 64:
        errors.append('too many needs for selfbuild.cpp')
    gone = catalog['gone']
    if set(gone) & (add.keys() | files.keys()):
        errors.append('removal still shipped')
    for name in gone:
        if not target(name):
            errors.append('unsafe removal ' + name)
    plan = dict(add=add, gone=sorted(gone), needs=sorted(n[9:] if n.startswith('trr_city/') and n.count('/') == 1
                                                    else n for n in needs))
    inventory = dict(sources=sources, companions=needs)
    return plan, inventory


def private(source, name):
    for k in KINDS:
        if k.reason and k.source == source:
            for pattern in k.names.split():
                if re.fullmatch(re.escape(pattern).replace(r'\*', '.*'), name, re.I):
                    return k.reason
    return ''


def changes(label, old, new):
    for name in sorted(old.keys() | new.keys()):
        if name not in old:
            yield f'new {label} {name}'
        elif name not in new:
            yield f'gone {label} {name}'
        elif old[name] != new[name]:
            yield f'changed {label} {name}'


def inspect(folder, gate, inventory, catalog, errors):
    expected = inventory['companions']
    found = {}
    for kind, root, dest in [('City', folder, 'trr_city'), ('Gate', gate, 'trr_films')]:
        if root is None:
            continue
        if not root.is_dir():
            errors.append('missing folder ' + str(root))
            continue
        # Gate can be the complete films folder. Only the six specified entries are taken.
        paths = (sorted(root.rglob('*')) if kind == 'City' else
                 [root/n.split('/', 1)[1] for n in expected if n.startswith(dest+'/')])
        for p in paths:
            if p.is_symlink() or getattr(p, 'is_junction', lambda: False)():
                errors.append('link in input ' + str(p))
                continue
            if not p.is_file():
                continue
            leaf = p.relative_to(root).as_posix()
            name = dest + '/' + leaf
            if name not in expected:
                why = private(kind, leaf)
                if why:
                    print(f'PRIVATE {kind}/{leaf}  {why}')
                else:
                    errors.append('new file with no kind ' + name)
                continue
            if not 0 < p.stat().st_size <= 1 << 30:
                errors.append('bad size ' + name)
                continue
            sha = digest(p)
            found[name] = sha
            if sha.startswith('fcf50b35'):
                errors.append('PRIVATE voice bank fcf50b35 in ' + name)
            if sha in catalog['sources'].values():
                errors.append('original game input in ' + name)
            try:
                why = bank_problem(p, sha)
            except struct.error:
                why = 'invalid bank ' + name
            if why:
                errors.append(why)
    for name, source in sorted(expected.items()):
        if source.startswith('Gate/') and gate is None:
            continue
        if name not in found:
            errors.append('missing ' + name)
    old = {n: h for n, h in catalog['needs'].items() if gate or not n.startswith('trr_films/')}
    errors.extend(changes('vs reviewed', old, found))


def check_pins(catalog, inventory, plan, recipe, errors):
    # Promotion belongs to home_update.py --pin after checking the built result.
    for name, (_, sha) in inventory['sources'].items():
        if catalog['files'].get(name, [None]*3)[2] != sha:
            errors.append('new or changed source not in reviewed recipe ' + name)
    for name, kind in plan['add'].items():
        if catalog['files'].get(name, [None])[0] != kind:
            errors.append('missing reviewed addition ' + name)
    lines = (recipe/'home.recipe').read_text('ascii').splitlines()
    needs = {}
    for line in lines:
        if line.startswith('need '):
            _, name, size, sha = line.split()
            if name in needs or not 0 < int(size) <= 1 << 30:
                errors.append('bad recipe need ' + name)
            needs[name] = sha
    errors.extend(changes('recipe need', catalog['needs'], needs))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument('--check', action='store_true', help='compare generated lists, fail on drift')
    mode.add_argument('--write', action='store_true', help='refresh source inventory and plan, never reviewed pins')
    mode.add_argument('--dry-run', action='store_true', help='print every decision, no writes or packaging')
    mode.add_argument('--pack', type=Path, metavar='RECIPE', help='also require reviewed recipe and inputs')
    cli.add_argument('--data', '--city', type=Path, help='assembled trr_city folder')
    cli.add_argument('--gate', type=Path)
    args = cli.parse_args()
    if args.pack and (not args.data or not args.gate):
        cli.error('--pack needs --data and --gate')
    if args.write and (args.data or args.gate):
        cli.error('use --check or --dry-run for external data')
    errors = []
    catalog, old = read(ASSETS), read(PLAN) if PLAN.exists() else {}
    plan, inventory = generate(catalog, errors)
    previous = catalog.get('inventory', {})
    drift = []
    for key in ('sources', 'companions'):
        drift.extend(changes(key, previous.get(key, {}), inventory[key]))
    for key in ('add', 'needs', 'gone'):
        a, b = old.get(key, {}), plan[key]
        if key != 'add':
            a, b = dict.fromkeys(a), dict.fromkeys(b)
        drift.extend(changes(key, a, b))
    for name in catalog['needs'].keys() - inventory['companions'].keys():
        errors.append('unclassified or private reviewed need ' + name)
    for name, sha in catalog['needs'].items():
        if sha.lower().startswith('fcf50b35'):
            errors.append('PRIVATE voice bank fcf50b35 in ' + name)
    for name in old.get('add', {}):
        if not target(name):
            errors.append('unclassified or private addition ' + name)
    if args.dry_run:
        print('PRIVATE deep.snd with own clips and voices.trv with key fcf50b35. Use clean builds only.')
        for name in sorted(plan['add'].keys() | catalog['files'].keys()):
            source = inventory['sources'].get(name, ['TARGET/' + name])[0]
            action = 'add' if name in plan['add'] else 'base'
            print(f'{action} {source} -> {name}')
        for name in plan['gone']:
            print('gone', name)
        for name, source in sorted(inventory['companions'].items()):
            print(f'need {source} -> {name}')
        for k in KINDS:
            if k.reason:
                print('PRIVATE', k.source, k.names, ' ', k.reason)
    for line in drift:
        print(line)
    if args.data or args.gate:
        inspect(args.data, args.gate, inventory, catalog, errors)
    if args.pack:
        check_pins(catalog, inventory, plan, args.pack, errors)
    for problem in errors:
        print('REFUSE', problem)
    print(f"{len(inventory['sources'])} tree files, {len(plan['add'])} additions, "
          f"{len(plan['gone'])} removals, {len(plan['needs'])} needs")
    if args.dry_run:
        print('Dry run complete. No files written or packed.')
        return 0
    if errors:
        return 1
    if args.write:
        write(PLAN, plan)
        write(ASSETS, dict(catalog, inventory=inventory))
        print('Generated both lists. Reviewed hashes unchanged.')
        return 0
    if plan != old or inventory != previous:
        print('Run tools/release_list.py --write after reviewing the differences.')
        return 1
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (ValueError, KeyError, IndexError, OSError) as exc:
        sys.exit(f'release list refused: {exc}')
