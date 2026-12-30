"""Inspect a content folder without loading the game or unpacking the town."""
import argparse
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
HOME = ROOT / 'laras_home'
GL = 'city_gl.cpp'
MIX = 'city_mix.cpp'
EARS = 'city_ears.cpp'
QUEST = 'quest_script.cpp'
CITY = 'city_data.h'
ROOM = 'city_rooms_data.h'
NUMBER = r'(0x[\da-fA-F]+|\d+(?:[uUlL]*\s*(?:<<|\*)\s*\d+)*)(?![a-zA-Z0-9])'
rows = []


@lru_cache(None)
def source(name):
    return (ROOT / 'src' / name).read_text('utf8')


def find(name, pattern):
    text = source(name)
    match = re.search(pattern, text, re.M)
    if not match:
        raise ValueError(f'{name}: check changed limit against {pattern}')
    line = text.count('\n', 0, match.start(match.lastindex or 0)) + 1
    return match, f'src/{name}:{line}'


def cap(name, prefix, suffix=''):
    """Only integer literals, shifts and products. A changed expression needs review."""
    m, where = find(name, prefix + NUMBER + suffix)
    value = m[1]
    if '<<' in value:
        a, b = value.split('<<')
        n = int(a.strip().rstrip('uUlL')) << int(b)
    else:
        n = 1
        for x in value.split('*'):
            n *= int(x.strip().rstrip('uUlL'), 0)
    return n, where


def field(name, symbol):
    return cap(name, rf'\b{symbol}\s*=\s*', r'\s*[,;]')


def show(label, used, limit, effect):
    ceiling, where = limit
    state, pct = 'DATA', '-'
    if used is not None and ceiling:
        state = 'FAIL' if used >= ceiling else 'WARN' if 10*used >= 9*ceiling else 'OK'
        pct = f'{100*used/ceiling:.1f}%'
    elif used is not None:
        state = 'INFO'
    rows.append((state, label, '-' if used is None else f'{used:,}',
                 f'{ceiling:,}' if ceiling else 'dynamic', pct, effect, where))


def header(path, fmt):
    if not path.is_file():
        return None
    with path.open('rb') as f:
        return struct.unpack(fmt, f.read(struct.calcsize(fmt)))


def size(path):
    return path.stat().st_size if path.is_file() else None


def clips(data):
    path = data / 'lara_moves.bin'
    h = header(path, '<4sII')
    n = peak = None
    if h:
        tag, n, _ = h
        if tag != b'LMV1':
            raise ValueError(f'{path}: unknown clip bank')
        stride, _ = cap('lara_moves.inl', r'sizeof\(Frame\)==')
        head, _ = cap('lara_moves.inl', r'sizeof\(Header\)==')
        peak = 0
        with path.open('rb') as f:
            f.seek(12)
            for _ in range(n):
                frames, = struct.unpack_from('<H', f.read(head), 4)
                peak = max(peak, frames)
                f.seek(frames*stride, 1)
    for label, value, prefix in [('clips', n, r'h\[1\]>'), ('bytes', size(path), r'sizeof\(Header\)\+12>='),
                                 ('frames/clip', peak, r'r.count>')]:
        show('lara_moves.bin ' + label, value, cap('lara_moves.cpp', prefix), 'bank refused, normal poses')


def street_sounds(path, count):
    peak = last = 0
    with path.open('rb') as f:
        f.seek(16)
        for _ in range(count):
            number, frames = struct.unpack('<64xI4xI4x', f.read(80))
            last = max(last, number+1)
            peak = max(peak, frames)
            f.seek((frames+1)//2 + (frames+479)//480, 1)
    show('street.snd frames/clip', peak, cap(MIX, r'n<16 \|\| n>'), 'bank skipped')
    show('street.snd take index+1', last, cap(MIX, r'number>='), 'bank skipped')


def sounds(data):
    folder = next((p for p in (data, data/'sounds', data/'trr_sounds', data.parent/'trr_sounds',
                                HOME/'sounds') if (p/'home.sound').is_file()), HOME/'sounds')
    entries = {p.name: len(re.findall(r'^\s*\[(?:sound|bed)\s+', p.read_text('utf-8-sig'), re.M | re.I))
               for p in folder.glob('*.sound')}
    limit = field('sound_mix.h', 'kMaxSounds')
    show('home.sound entries', entries.get('home.sound'), limit, 'extra sounds left out')
    show('all .sound in folder', sum(entries.values()), limit, 'shared across levels')
    show('largest .sound bytes', max((p.stat().st_size for p in folder.glob('*.sound')), default=None),
         cap('sound.cpp', r'f.name, bytes, '), 'file skipped')
    if (folder/'drive.trva').is_file():
        show('drive.trva bytes', size(folder/'drive.trva'), cap('sound.cpp', r'drive.trva", bytes, '), 'engine sounds unavailable')
    clips = [p.stat().st_size for p in folder.iterdir() if p.suffix.lower() in ('.ogg', '.wav')]
    if clips:
        show('largest audio file bytes', max(clips), cap('sound.cpp', r'filename, bytes, '), 'file skipped')
    print('Sound definitions in', folder)
    banks = {'city':'City', 'footsteps':'Step', 'rewind':'Step', 'fight':'Fight',
             'joy':'Joy', 'cry':'Cry', 'street':'Street', 'deep':'Deep'}
    tales = re.findall(r'L"(\w+)"', source('city_ears.cpp').split('for (const wchar_t* name : {')[1].split('}')[0])
    banks.update(dict.fromkeys(tales, 'Joy'))              # the sounds of single stories: Bank::tale
    for extra in data.glob('*.snd'):
        if extra.stem.lower() not in banks:
            raise ValueError(f'{extra.name}: no registered loader')
    total_clips = 0
    groups = set()
    for name, key in banks.items():
        path = data / (name + '.snd')
        length = size(path)
        effect = 'town silent' if name == 'city' else 'bank skipped'
        show(path.name + ' bytes', length, field(EARS, 'k'+key+'Bytes'), effect)
        if name == 'fight':
            show('fight.snd outside town', length, field(EARS, 'kGunBytes'), 'level sounds used')
        if name == 'joy':
            show('joy.snd decoder bytes', length, cap(MIX, r'bytes>='), effect)
        if length is None:
            continue
        tag, ng, nc = header(path, '<8sII')
        if name == 'street' and tag == b'TRRHUM02':
            street_sounds(path, ng)
            total_clips += ng
            continue
        if tag != b'TRCSND01':
            raise ValueError(f'{path}: unknown sound bank')
        small = name in ('footsteps', 'rewind')
        if name in tales:
            show(path.name+' groups', ng, cap(MIX, r'h\[0\] > '), effect)
        elif name == 'joy':
            show('joy.snd groups (fixed)', ng, cap(MIX, r'h\[0\]!='), 'must match exactly')
        else:
            show(path.name+' groups', ng, cap(MIX, r'!ng \|\| ng > ' if small else r'ng > '), effect)
        count = cap(MIX, r'!nc \|\| nc > ' if small else r'nc > ')
        if name == 'joy':
            count = cap(MIX, r'!h\[1\] \|\| h\[1\]>')
        if name in tales:
            count = cap(MIX, r'!h\[1\] \|\| h\[1\] > ')
        show(path.name+' clips', nc, count, effect)
        with path.open('rb') as f:
            f.seek(32)
            group_size, _ = cap(MIX, r'sizeof\(Raw\) == ')
            clip_size, _ = cap(MIX, r'sizeof\(RawClip\) == ')
            names = {f.read(group_size)[:24].split(b'\0')[0] for _ in range(ng)}
            frames = sum(struct.unpack_from('<I', f.read(clip_size), 4)[0] for _ in range(nc))
        padding, _ = cap(MIX, r'total \+= q.frames \+ ')
        samples = frames + padding*nc
        if name != 'deep':
            total_clips += nc
            if name != 'cry':
                groups.update(names)
        if small:
            show(path.name+' frames', frames, cap(MIX, r'3:1\) \|\| total > \('), effect)
        elif name == 'city':
            show('city.snd PCM samples', samples, cap(MIX, r'if \(total > \('), effect)
        else:
            if name == 'joy':
                show('joy.snd frames', frames, cap(MIX, r'if \(total>'), effect)
            decoded = (cap(EARS, r'b->bytes\(\) <= \(') if name == 'deep'
                       else cap('city_mix.h' if name == 'cry' else MIX, r'b.bytes\(\)>\('))
            show(path.name+' PCM bytes', samples*2, decoded, effect)
    show('town groups before cry', len(groups) or None, cap(MIX, r'groups_\.size\(\)>'), 'add-on refused')
    show('town clips combined', total_clips or None, cap(MIX, r'clips_\.size\(\)\+b.count\(\)>'), 'add-on refused')
    voice = header(data/'voices.trv', '<8sIII')
    for key, i, desc in [('maxRows', 1, 'takes'), ('maxHead', 3, 'header bytes')]:
        show('voices.trv '+desc, voice and voice[i], field('speech.cpp', key), 'no recorded speech')


def lighting(lamps):
    side, _ = cap(GL, r'void light_squares[^\n]+\n\s*constexpr int side = ')
    cell, _ = cap(GL, r'constexpr float cell = ')
    slots, where = field(GL, 'kCellLamps')
    demand = Counter()
    # Same circle vs square test as light_squares(), before it drops the farthest lamps.
    for x, _, z, r, *_ in struct.iter_unpack('<8f', lamps):
        if r <= 0:
            continue
        for i in range(max(0, int((x-r)/cell)), min(side, int((x+r)/cell)+1)):
            for j in range(max(0, int((z-r)/cell)), min(side, int((z+r)/cell)+1)):
                dx = max(0, abs((i+.5)*cell-x)-cell/2)
                dz = max(0, abs((j+.5)*cell-z)-cell/2)
                if dx*dx + dz*dz <= r*r:
                    demand[i, j] += 1
    show('light slots/cell (peak)', max(demand.values(), default=0), (slots-1, where), 'farthest lamps omitted')
    print('Cells over budget:', sum(x >= slots for x in demand.values()), 'of', side*side)


def town(data):
    for name in ('street', 'city'):
        h = header(data/(name+'.tex'), '<8I')
        show(name+'.tex layers', h and h[2], field(GL, 'k'+name.title()+'Layers'), 'array refused')
        if name == 'city':
            show('city.tex width', h and h[1], cap(GL, r'h\[1\] >= 64 && h\[1\] <= '), 'array refused')
            show('city.tex mip levels', h and h[3], cap(GL, r'h\[3\] >= 1 && h\[3\] <= '), 'array refused')
    art = header(data/'people.tex', '<2I40I')
    show('people.tex largest array', art and max(art[5::8]), field('city_people.cpp','layers'), 'people not drawn')
    show('people.tex mip levels', art and max(art[6::8]), cap('city_people.cpp', r'a\[i\].mips <= '), 'people not drawn')
    path = data/'city.trc'
    total = size(path)
    file_limit = field(CITY, 'limit')
    show('city.trc bytes', total, file_limit, 'town refused')
    counts = {}
    sections = {}
    mesh_bits = thing_bits = first_chunk = n = None
    if total is not None:
        with path.open('rb') as f:
            tag, n, _, _, _, first_chunk, _ = struct.unpack('<8s6I', f.read(32))
            if tag != b'TRCITY01' or 32+24*n > total:
                raise ValueError('bad city.trc header')
            for _ in range(n):
                key, stride, start, length = struct.unpack('<4sIQQ', f.read(24))
                key = key.decode('ascii')
                if not stride or start+length > total or length % stride:
                    raise ValueError('bad city.trc section '+key)
                counts[key] = length//stride
                sections[key] = start, length, stride

            def read(key):
                offset, length, _ = sections[key]
                f.seek(offset)
                return f.read(length)

            def used_bits(key, fmt):
                mask = 0
                for value, in struct.iter_unpack(fmt, read(key)):
                    mask |= value
                return mask.bit_count()

            mesh_bits = used_bits('MESH', '<60xI')
            thing_bits = used_bits('THNG', '<18xH12x')
            if 'LAMP' in sections:
                lighting(read('LAMP'))
            if 'SNDH' in sections:
                h = struct.unpack_from('<5I', read('SNDH'))
                for j, label in [(2, 'sound beds'), (4, 'sound points')]:
                    show(label, h[j], cap('city_sound.cpp', rf'head\[{j}\] > '), 'sound map refused')
    show('city.trc sections', n, cap(CITY, 'count > '), 'town refused')
    show('PLAT rows', counts.get('PLAT'), cap('city_physics.cpp', 'nl > '), 'physics refused')
    # WALL has no independent row guard. Other sections stay fixed, including alignment.
    wall_limit = None
    if 'WALL' in sections:
        _, length, stride = sections['WALL']
        wall_limit = (file_limit[0] - 1 - total + length)//stride
    show('WALL rows (file bound)', counts.get('WALL'), (wall_limit, file_limit[1]), 'town exceeds byte cap')
    show('HOLD rows', counts.get('HOLD'), cap('city_climb.cpp', r'\|\| n > '), 'grips refused')
    show('THNG slots', counts.get('THNG'), cap('city_physics.cpp', 'nt > '), 'physics refused')
    show('mesh flag bits set', mesh_bits, cap(CITY, r'uint', r'_t flags;'), 'extra bits lost')
    width, where = cap(CITY, r'uint', r'_t mesh, flags;')
    show('thing flag bits set', thing_bits, (width, where), 'extra bits lost')
    show('mesh numbers before chunks', first_chunk, (1 << width, where), 'THNG mesh id wraps')


def other_files(data):
    for file, code, effect in [('museum.mus', 'museum_gl.inl', 'no gallery paintings'),
                               ('people.trp', 'city_people.cpp', 'people not drawn')]:
        show(file+' bytes', size(data/file), field(code, 'limit'), effect)
    h = header(data/'people.trp', '<8sI')
    show('people.trp sections', h and h[1], cap('city_people.cpp', r'count <= '), 'people not drawn')
    for name in ('rooms.trr', 'deep.trr'):
        path = data/name
        h = header(path, '<8s6I')
        show(name+' bytes', size(path), field(ROOM, 'limit'), 'rooms refused')
        show(name+' rooms', h and h[5], field(ROOM, 'kMostRooms'), 'rooms refused')
        show(name+' sections', h and h[1], cap(ROOM, 'count > '), 'rooms refused')
        if h and h[0] == b'TRROOMS2':
            with path.open('rb') as f:
                f.seek(32)
                full = sum(struct.unpack('<4sIQQII', f.read(32))[3] for _ in range(h[1]))
                show(name+' decoded bytes', full, cap(ROOM, 'all > '), 'rooms refused')
    book = data/'citizens.dat'
    h = header(book, '<4s4I')
    show('citizens.dat bytes', size(book), cap('city_citizens.cpp', 'size < '), 'diaries unavailable')
    show('citizens.dat decoded bytes', h and h[4], cap('city_citizens.cpp', r'h\[3\] < '), 'diaries unavailable')
    h = header(data/'minds.dat', '<4s8I')
    for i, label in [(1, 'people'), (2, 'places'), (3, 'stages'), (4, 'ties'), (6, 'packed bytes')]:
        limit = field('city_mind.cpp','limit') if i == 6 else cap('city_mind.cpp', rf'h\[{i}\] < ')
        show('minds.dat '+label, h and h[i+1], limit, 'fallback temper and ties')


def definitions(folder):
    for p in sorted(folder.glob('*.quest')):
        if '.' in p.stem:  # translation
            continue
        section = None
        for row in p.read_text('utf-8-sig').splitlines():
            row = row.partition(';')[0].strip()
            if row.startswith('['):
                if section:
                    yield (*section, fields)
                section = row[1:-1].lower().split(maxsplit=1)
                if len(section) != 2:
                    section = None
                fields = defaultdict(list)
            elif section and '=' in row:
                key, value = row.split('=', 1)
                fields[key.strip().lower()].append(value.strip())
        if section:
            yield (*section, fields)


def guest_peak(folder):
    # Only reuse a completed calendar walk against these definitions.
    report = ROOT / 'build/tests/quest_test/out.txt'
    if report.is_file() and folder.resolve() == (HOME/'quests').resolve():
        inputs = [folder, *folder.glob('*.quest'), ROOT/'test/quest_test.cpp',
                  *(ROOT/'src'/p for p in ('quest_script.cpp', 'occasions.h', 'quest.h', 'hook_model_story.h'))]
        if report.stat().st_mtime_ns >= max(p.stat().st_mtime_ns for p in inputs if p.exists()):
            output = report.read_text('utf8', errors='replace')
            peaks = re.findall(r'peak street guests (\d+)', output)
            if peaks and 'quest_test: all passed' in output:
                return max(map(int, peaks))
    print('Street guest peak needs a fresh tools/tests.py quest_test run on the source quests.')


def quests(data):
    folder = next((p for p in (data/'quests', data/'trr_quests', data.parent/'trr_quests', data, HOME/'quests')
                   if any(p.glob('*.quest'))), HOME/'quests')
    print('Quests in', folder)
    flags, zones, objects = set(), set(), set()
    commissions = set()
    cast, phases, routes, cues, props, lit = [], [], [], [], 0, 0
    topics = Counter()
    for kind, name, fields in definitions(folder):
        if kind == 'zone':
            zones.add(name)
        if kind == 'memory':
            topics.update(fields['npc'])
            phases.append(len(fields['phase']))
        if kind == 'npc':
            routes.append(len(fields['route']))
        if kind == 'talk':
            cues.append(len(fields['cue']))
        if kind == 'occasion':
            cast.append(len(fields['cast']))
        if kind == 'prop':
            props += 1
            lit += bool(fields['light'])
        for value in fields['object']:
            if value.isdecimal():
                objects.add(int(value))
        for row in fields['do']:
            if re.match(r'pay\s+\d+', row):
                commissions.add(name)
            match = re.match(r'(?:set|clear)\s+(\w+)', row)
            if match:
                flags.add(match[1])
    for path in (HOME/'vehicles_def').glob('*.vehicle'):
        objects.update(map(int, re.findall(r'^\s*(?:wreck_)?object\s*=\s*(\d+)', path.read_text('utf8'), re.M)))
    print('Most topics:', topics.most_common(1), '  Distinct object IDs:', len(objects))
    show('guests/occasion', max(cast, default=0),
         cap(QUEST, r'o.cast.size\(\) >= '), 'extra cast rejected')
    show('street guests (year peak)', guest_peak(folder),
         cap('city_life.h', r'kGuestsAbout = '), 'extra guests not avoided')
    show('waypoints/route', max(routes, default=0), cap(QUEST, r'n.route.size\(\) >= '), 'route invalid')
    show('cues/talk', max(cues, default=0), cap(QUEST, r't.cues.size\(\)>='), 'scene invalid')
    show('topics/resident', max(topics.values(), default=0), cap(QUEST, r'topicsPerNpc\[m.npc\]>'), 'extra topics invalid')
    show('phases/topic', max(phases, default=0), cap(QUEST, r'm.phases.size\(\)>='), 'topic invalid')
    show('quest flags (set/clear)', len(flags), (None, find('quest.cpp', r'std::set<std::string> g_flags')[1]), 'no fixed count')
    things = set(re.findall(r'^\s*\{"(\w+)",\d+,\d+,', source('own_things.h'), re.M))
    show('account equipment', len(things), field('account.h', 'MaxThings'), 'purchase refused, money kept')
    show('account receipts (one life)', len(commissions)+1, field('account.h', 'MaxReceipts'),
         'talks + encore, shared with daily dish and other lives')
    show('quest zones', len(zones), (None, find('quest.h', r'std::vector<Zone> zones')[1]), 'no fixed count')
    show('largest quest bytes', max((size(p) for p in folder.glob('*.quest')), default=None),
         field(QUEST, 'limit'), 'file skipped')
    show('quest light slots*', lit, field(GL, 'kLent'), 'later lights omitted')
    show('moving slots (props only)*', props, field(GL, 'kMovers'), 'later movers omitted')
    show('original object IDs (max+1)', max(objects, default=-1)+1, field('game_tr1.h', 'OBJECT_COUNT'), 'ID out of range')
    parts = []
    for file in ('museum_a.cpp', 'museum_b.cpp'):
        table = source(file).split('const Thing things_')[1].split('};')[0]
        parts.extend(map(int, re.findall(r'^\s*\{"\w+",\s*[\d.]+,\s*[\d.]+,\s*[\d.]+,\s*(\d+),', table, re.M)))
    show('museum thing slots', len(parts), field('museum.h', 'kThings'), 'no free stand')
    show('museum parts/piece', max(parts), field('museum.h', 'kParts'), 'no room in pose array')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', nargs='?', type=Path)
    args = parser.parse_args()
    data = args.folder
    if data is None:
        data = next((p for p in (Path.cwd(), ROOT/'build/trr_city', HOME/'build/trr_city')
                     if (p/'city.trc').is_file()), ROOT/'build/trr_city')
    elif not data.is_dir():
        parser.error(f'no folder {data}')
    if (data/'trr_city').is_dir():
        data = data/'trr_city'
    print('Town files in', data.resolve())
    rows.clear()
    clips(data)
    sounds(data)
    town(data)
    other_files(data)
    quests(data)
    # JOY trek. Level zero is training, 18 is the epilogue beyond the expeditions.
    visitor = source('stage_two.inl').split('Foot k_feet[] = {')[1].split('};')[0]
    levels = [int(x) for x in re.findall(r'\{(\d+),', visitor)]
    show('TR2 expedition levels', max(levels), field('trek.h', 'TwoResults'), 'no result slot')
    print()
    fmt = '{:5} {:28} {:>12} {:>12} {:>7}  {:30} {}'
    print(fmt.format('', 'Content', 'Used', 'Limit', 'Full', 'At overflow', 'Source'))
    for row in rows:
        print(fmt.format(*row))
    totals = Counter(row[0] for row in rows)
    print(' '.join(f'{key} {totals[key]}' for key in ('FAIL','WARN','OK','INFO','DATA')))
    print('FAIL starts at 100%, including the last legal slot. WARN starts at 90%. DATA means missing input.')
    print('* All quest props together. Conditions and dates can exclude some.')
    print('  Other moving things and temporary lights share these slots. Flags count bits set in the file.')
    return int(bool(totals['FAIL']))


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError, struct.error) as error:
        sys.exit(f'limits: {error}')
