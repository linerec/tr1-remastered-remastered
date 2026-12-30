"""Check the quest folder, its Korean overlay and optionally a TRVOICE1 index."""
import argparse
from collections import defaultdict
from dataclasses import dataclass, field
from hashlib import sha256
import io
from contextlib import redirect_stdout
import re
import struct
import sys
from pathlib import Path

import limits

ROOT = limits.ROOT
HOME = ROOT / 'laras_home'
YES = ('yes', 'true', '1', 'on')


def voice_keys(path):
    with path.open('rb') as f:
        tag, count, rate, head, _ = struct.unpack('<8sIIII', f.read(24))
        if tag != b'TRVOICE1' or count > 200000 or head > 65536 or not 8000 <= rate <= 48000:
            raise ValueError('invalid voice header')
        size = path.stat().st_size - 24 - count*24 - head
        if size < 0:
            raise ValueError('short voice bank')
        keys = set()
        previous = -1
        for key, at, length, frames, _ in struct.iter_unpack('<QIIII', f.read(count*24)):
            if key <= previous or at + length > size or frames > rate*120:
                raise ValueError('invalid voice row')
            previous = key
            if frames and length:
                keys.add(f'{key:016x}')
        return keys


@dataclass
class Section:
    kind: str
    name: str
    loc: str
    level: int
    rows: list = field(default_factory=list)
    needs: set = field(default_factory=set)
    gives: set = field(default_factory=set)
    plays: set = field(default_factory=set)
    zones: set = field(default_factory=set)

    def get(self, key, default=''):
        return next((v.lower() for k, v, _ in reversed(self.rows) if k == key), default)

    def trigger(self):
        parts = self.get('on', 'auto').split()
        return tuple((parts + ['', ''])[:2])

    def once(self):
        return self.trigger()[0] == 'auto' or self.get('once') in YES


def read(path, report):
    level, section = -1, None
    if path.stat().st_size >= 4 << 20:
        report(f'{path.name}:1', 'file too big')
        return
    for i, raw in enumerate(path.read_text('utf-8-sig').splitlines(), 1):
        line, loc = raw.strip(), f'{path.name}:{i}'
        if not line or line.startswith((';', '#')):
            continue
        if line.startswith('['):
            if section:
                yield section
            head, end, _ = line[1:].partition(']')
            words = head.lower().split()
            section = None
            if not end or not words or len(words) != (1 if words[0] in ('quest', 'lara', 'strings') else 2):
                report(loc, 'bad section')
                continue
            if words[0] not in 'quest strings lara npc zone barrier item talk memory occasion chat errand stage walk watch car prop'.split():
                report(loc, 'unknown section ' + words[0])
                continue
            section = Section(words[0], (words + [''])[1], loc, level)
            continue
        key, eq, value = line.partition('=')
        key, value = key.strip().lower(), value.strip()
        if not section or not eq:
            report(loc, 'expected section and key = value')
            continue
        if section.kind != 'chat' and key not in ('say', 'detail', 'aside', 'name', 'title', 'prompt', 'lara', 'font'):
            if key != 'do' or not re.match(r'(?i)note\b', value):
                value = re.split(r'(?:^|[ \t])[;#]', value, maxsplit=1)[0].strip()
        if section.kind == 'quest' and key == 'level':
            if re.fullmatch(r'-1|\d+', value):
                level = int(value)
            else:
                report(loc, 'bad level')
        section.rows.append((key, value, loc))
    if section:
        yield section


def native(sections):
    """Direct calls, computed predicates and the tables behind name-building calls."""
    writes, reads, seen, zones, goals = set(), set(), set(), set(), set()
    bank = set()
    for path in (ROOT/'src').iterdir():
        if path.suffix not in ('.cpp', '.inl', '.h'):
            continue
        code = re.sub(r'//[^\n]*|/\*.*?\*/', '', path.read_text('utf8'), flags=re.S)
        reads.update(re.findall(r'(?:quest_flag|quest_knows|g_flags\.count|\.flag)\(\s*"(\w+)"\s*\)', code))
        writes.update(re.findall(r'(?:g_flags\.insert|quest_set_flag)\(\s*"(\w+)"\s*(?:\)|,\s*true)', code))
        seen.update(re.findall(r'g_seen\.insert\("(\w+)"', code))
        zones.update(re.findall(r'\b(?:zone_index|zone)\("(\w+)"', code))
        if path.name == 'quest.cpp':
            reads.update(re.findall(r'a.arg=="(\w+)"', code.split('case Action::kSet:')[1].split('case Action::kClear:')[0]))
            body = code.split('bool flag(const std::string& n)')[1].split('return g_flags.count(n)')[0]
            writes.update(re.findall(r'\bn\s*==\s*"(\w+)"', body))
            for prefix, service in re.findall(r'n.compare\(0,\d+,"(\w+)"\)==0\)\s*return ([^;]+)', body):
                if 'stands' in service:
                    writes.update(prefix + name for kind, name in sections if kind == 'car')
                if 'occasion' in service:
                    count = limits.cap('city_play_club.inl', r'times\[', r'\]')[0]
                    writes.update(prefix + str(i) for i in range(count))
            for prefix in re.findall(r'n.compare\(0,\d+,"(\w+)"\)==0\)\s*\{\s*const int i=g_script.zone_index', body):
                writes.update(name for kind, name in sections if kind == 'zone' and name.startswith(prefix))
            reads.update(re.findall(r'"(\w+)"', body.split('there[]=')[-1].split(';')[0]))
        if path.name == 'home_objectives.h':
            goals.update(re.findall(r'"(\w+)"', '\n'.join(re.findall(r'(?:place|visit)\([^;]*Goal::[^;]+', code))))
        if path.name == 'hook_model_story.h':
            writes.update(re.findall(r'"(\w+)"', code.split('constexpr Target targets')[1].split('inline bool award')[0]))
        if path.name == 'dagger_roofs_quest.inl':
            writes.update(re.findall(r'flag\("(\w+)"', code))
            writes.update(re.findall(r'"(\w+)"', code.split('stages[]=')[1].split(';')[0]))
        if path.name == 'dagger_door.inl':
            bank.update(re.findall(r'talk_index\("(\w+)"', code))
            reads.update(re.findall(r'(?:has|take)\("(\w+)"', code))
        if path.name == 'dagger_play_story.h':
            bank.update(re.findall(r'"(\w+)"', code.split('words[]=')[1].split(';')[0]))
        if path.name == 'museum.cpp':
            for prefix in re.findall(r'std::string\("(\w+)"\) \+ thing\(k\).id', code):
                for part in ('museum_a.cpp', 'museum_b.cpp'):
                    table = limits.source(part).split('const Thing things_')[1].split('};')[0]
                    reads.update(prefix + name for name in re.findall(r'\{"(\w+)"', table))
        if path.name in ('venice.h', 'rig.h'):
            for table in ('k_marks[Marks] = {', 'k_late[] = {', *(['k_stop[] = {'] if path.name == 'rig.h' else [])):
                writes.update(re.findall(r'"(\w+)"', code.split(table)[1].split('}')[0]))
        if path.name == 'regions.h':                       # trek::done_flag: wall_done, venice_done
            writes.update(n + '_done' for n in re.findall(r'(?m)^    \{"(\w+)", \d', code))
        if path.name == 'house_tick.inl':
            reads.update(re.findall(r'"(\w+)"', code.split('kShut[')[1].split(';')[0]))
        if path.name == 'exchange.h':
            words = re.findall(r'"(\w+)"', code.split('kStory[]')[1].split(';')[0])
            prefix = re.search(r'w.flag\("(\w+)" \+ word', limits.source('quest.cpp'))[1]
            reads.update(prefix + w for w in words[::2])
            writes.update(prefix + w for w in words[1::2])
        if path.name == 'home_resume.inl':
            for prefix in re.findall(r'g_flags.count\("(\w+)"\s*\+\s*e.id', code):
                reads.update(prefix + name for kind, name in sections if kind == 'errand')
    for path in (HOME/'films').glob('*.film'):
        film = path.read_text('utf8')
        writes.update(re.findall(r'(?m)^\s*sets flag (\w+)', film))
        reads.update(re.findall(r'(?m)^(?:when|if|version)\b.*?\bflag (\w+)', film))
    return writes, reads, seen, zones, goals, bank


def conditions(value):
    for part in value.lower().split(','):
        part = part.strip()
        if part:
            yield (re.sub(r'^(?:!|not )\s*', '', part), not part.startswith(('!', 'not ')))


def words(section, ko, base, report, pinned):
    """Yield overlay slots in loader order. Only the English words select a take."""
    phase = ''
    caption = base.get('captions', 'yes' if base.trigger()[0] == 'hear' else 'no') in YES
    for key, value, loc in section.rows:
        speaker, limit = '', 0
        kind = section.kind
        if kind == 'memory':
            if key == 'phase':
                phase = value
                continue
            if key not in ('match', 'say', 'detail', 'aside'):
                continue
            limit = 135 if key == 'match' else 92
            key += '/' + phase
        elif kind == 'chat':
            parts = [p.strip() for p in value.split('|')]
            speakers = {'ask': ('lara', section.name), 'scene': ('lara',),
                        'hello': (section.name,), 'bye': (section.name,)}.get(key, ())
            if not speakers or len(parts) < len(speakers):
                report(loc, 'bad chat ' + key)
                continue
            for who, text in zip(speakers, parts[-len(speakers):]):
                yield key if key not in ('scene', 'ask') else 'row', key + '/' + who, text, loc, 78 if who == 'lara' else 250
            continue
        elif kind == 'talk' and key == 'say':
            who, colon, value = value.partition(':')
            speaker = who.partition('(')[0].strip().lower()
            value = value.strip()
            if not colon or not speaker:
                report(loc, 'missing speaker or colon')
            limit = 190 if caption else 639
        elif kind == 'talk' and key == 'do' and re.match(r'(?i)note\b', value):
            key, value, limit = 'note', value[4:].strip(), 199
        elif kind == 'talk' and key == 'prompt':
            limit = 39 if pinned else 95
        elif key == 'name' and kind in ('npc', 'car'):
            limit = 47
        elif key == 'title' and kind in ('occasion', 'errand', 'watch'):
            limit = 39 if kind == 'errand' else 63 if kind == 'watch' else 95
        else:
            if ko:
                report(loc, 'unexpected translation key ' + key)
            continue
        yield key, speaker, value, loc, limit


def compare(base, overlay, report, voices, npcs, pinned):
    if base.kind == 'memory' and overlay:
        def phases(section):
            return [v for k, v, _ in section.rows if k == 'phase']
        if phases(base) != phases(overlay):
            report(overlay.loc, 'memory phases differ ' + base.name)

    def slots(section, ko):
        out = defaultdict(list)
        if section:
            for key, who, value, loc, limit in words(section, ko, base, report, pinned):
                out[key].append((who, loc))
                displayed = value.replace('\\n', '\n') if key not in ('name', 'prompt', 'title') else value
                size = len(displayed.encode('utf-16-le')) // 2
                if size > limit:
                    report(loc, f'{base.name} {key} length {size}/{limit}')
                if not value or (ko and re.search('[a-zA-Z]', value) and not re.search('[가-힣]', value)):
                    report(loc, f'{base.name} {key} #{len(out[key])} empty or left in English')
                if key == 'say' and who not in ('lara', '-') and who not in npcs:
                    report(loc, 'unknown speaker ' + who)
                dub = base.get('dub').split()
                dubbed = key == 'say' and len(dub) >= len(out[key]) and dub[len(out[key])-1] != '-'
                # A talk with timed cues has its scene's own sound; "silent" holds up written notes.
                if voices is not None and not ko and who and who not in ('-', 'silent') and not dubbed and not base.get('cue'):
                    actor = who.split('/')[-1]
                    take = sha256(f'{actor}|{value}'.encode()).hexdigest()[:16]
                    if take not in voices:
                        report(loc, f'missing take {actor} {take}')
        return out
    en, ko = slots(base, False), slots(overlay, True)
    for key in en.keys() | ko.keys():
        if len(en[key]) != len(ko[key]):
            report((overlay or base).loc, f'{base.name} {key} English {len(en[key])} Korean {len(ko[key])}')
        for (who, _), (other, loc) in zip(en[key], ko[key]):
            if who != other:
                report(loc, f'{base.name} {key} expected {who}, found {other}')


def links(sections, report):
    def group(kind):
        return {n: s for (k, n), s in sections.items() if k == kind}
    talks, zones, npcs, cars = map(group, ('talk', 'zone', 'npc', 'car'))
    flags, readers, seen, used, goals, bank = native(sections)
    places = zones.keys() | npcs.keys() | cars.keys()
    asked, written, direct, blocked = {}, {}, set(), {}
    stock = set(re.findall(r'\{"(\w+)",\d', limits.source('own_things.h').split('Thing stock[]=')[1].split('};')[0]))
    earlier = defaultdict(list)
    steps, scenes = [], []
    for s in sections.values():
        for key, value, loc in s.rows:
            value = value.lower()
            parts = value.split()
            test = value if key in ('when', 'also', 'open_when') else ''
            if s.kind == 'chat':
                row = [p.strip() for p in value.split('|')]
                count = 2 if key in ('ask', 'scene') else 1
                if len(row) not in (count, count + 1) or not all(row):
                    report(loc, 'bad chat row')
                if len(row) == count + 1:
                    test = row.pop(0)
                if key == 'scene':
                    scenes.append((row[0], loc))
            for name, positive in conditions(test):
                if name.startswith('seen '):
                    if name[5:] not in talks:
                        report(loc, 'unknown ' + name)
                elif name.startswith('owns '):
                    if not re.fullmatch(r'(\w+)(?:>=[1-9]\d*)?', name[5:]) or re.match(r'\w+', name[5:])[0] not in stock:
                        report(loc, 'unknown thing ' + name)
                    continue    # bought at a counter, no talk can give it
                elif name.startswith('money>='):
                    if not re.fullmatch(r'money>=\d+', name):
                        report(loc, 'bad condition ' + name)
                    continue
                elif ' ' not in name:
                    asked.setdefault(name, loc)
                elif not name.startswith(('has ', 'is ', 'finished ')):
                    report(loc, 'bad condition ' + name)
                if s.kind in ('talk', 'walk', 'watch'):
                    s.needs.add((name, positive))
            if key == 'follows' and parts:
                asked.setdefault(parts[0], loc)
            if key == 'over' and s.kind in ('walk', 'watch'):
                # Each controller checks its own completion flag before starting.
                readers.add(value)
                s.gives.add(value)
                written.setdefault(value, loc)
            if key == 'do' and parts and parts[0] in ('set', 'clear', 'play'):
                if len(parts) != 2:
                    report(loc, 'bad action ' + value)
                elif parts[0] == 'set':
                    s.gives.add(parts[1])
                    written.setdefault(parts[1], loc)
                elif parts[0] == 'play':
                    s.plays.add(parts[1])
            if key == 'do' and parts and parts[0] == 'buy' and (len(parts) != 2 or parts[1] not in stock):
                report(loc, 'unknown thing ' + value)
            if key in ('windows', 'shade'):
                s.zones.update(parts)
            if key == 'where':
                if value not in places:
                    report(loc, 'unknown where ' + value)
                if value in zones:
                    s.zones.add(value)
            if key == 'steps':
                for step in parts:
                    ids = step.split('/', 1)
                    steps.append((s, ids, loc))
                    for name in ids:
                        if name not in talks:
                            report(loc, f'{s.name} missing step {name!r}')
        for name in s.plays:
            if name not in talks:
                report(s.loc, 'missing scene or play ' + name)
        if s.kind == 'errand':
            if s.get('npc') not in npcs or not s.get('title') or sum(len(v.split()) for k, v, _ in s.rows if k == 'steps') < 2:
                report(s.loc, f'{s.name} needs npc, title and at least two steps')
        if s.kind == 'zone' and s.name not in used:
            try:
                area = list(map(float, s.get('area').split()))
                if len(area) != 4:
                    raise ValueError
            except ValueError:
                report(s.loc, 'missing or empty area ' + s.name)
        if s.kind == 'talk':
            on, target = s.trigger()
            if len(s.get('on', 'auto').split()) != (1 if on == 'auto' else 2):
                report(s.loc, 'bad trigger ' + s.name)
            if on in ('enter', 'use') and not (on == 'enter' and target in ('indoors', 'outdoors')):
                s.zones.add(target)
                if target in zones and s.level >= 0 and zones[target].level not in (-1, s.level):
                    blocked[s.name] = 'zone on another level ' + target
            elif on in ('talk', 'hear'):
                if target not in npcs:
                    blocked[s.name] = 'missing npc ' + target
            elif (on, target) not in (('call', 'home'), ('auto', ''), ('enter', 'indoors'), ('enter', 'outdoors')):
                blocked[s.name] = 'bad trigger'
            for prev in earlier[on, target]:
                if prev.level >= 0 and s.level != prev.level:
                    continue
                if prev.needs <= s.needs and (not prev.once() or ('seen ' + prev.name, False) in s.needs):
                    blocked[s.name] = 'shadowed by ' + prev.name
                    break
            earlier[on, target].append(s)
        for z in s.zones:
            if z not in zones:
                report(s.loc, f'{s.name} missing zone {z}')
                blocked[s.name] = 'missing zone'
    for name, loc in scenes:
        if name not in talks:
            report(loc, 'unknown scene ' + name)
    for name in asked.keys() - written.keys() - flags:
        report(asked[name], 'never set ' + name)
    for name in written.keys() - asked.keys() - readers:
        report(written[name], 'never asked ' + name)

    # Optimistic closure: items, clock, player actions and negative tests can vary.
    # A positive dependency still needs a way in, even for a cycle of once talks.
    pending = [s for s in sections.values() if s.kind != 'talk' or s.name not in bank or s.gives or s.plays or s.zones]
    while True:
        left = []
        for s in pending:
            if s.kind == 'talk' and s.name not in direct:
                if s.name in blocked or (s.once() and ('seen ' + s.name, True) in s.needs):
                    left.append(s)
                    continue
            if any((n, not positive) in s.needs or
                   (positive and (n[5:] not in seen if n.startswith('seen ') else ' ' not in n and n not in flags))
                   for n, positive in s.needs) and not (s.kind == 'talk' and s.name in direct):
                left.append(s)
                continue
            if s.kind == 'talk':
                seen.add(s.name)
            flags.update(s.gives)
            direct.update(s.plays)
            used.update(s.zones)
        if len(left) == len(pending):
            break
        pending = left
    for s in left:
        if s.kind == 'talk':
            report(s.loc, f'unreachable talk {s.name} ' + blocked.get(s.name, 'conditions'))
    for z in zones.keys() - used - goals - (flags & asked.keys()):
        report(zones[z].loc, 'unused zone ' + z)
    for e, ids, loc in steps:
        if not seen.intersection(ids):
            report(loc, f'{e.name} unreachable step {ids[0]}')
        if ids[0] not in talks:
            continue
        t = talks[ids[0]]
        on, target = t.trigger()
        needs_place = on == 'auto' and any(n.startswith(('is near ', 'is driving ')) and pos for n, pos in t.needs)
        if not t.get('where') and (needs_place or (on not in ('auto', 'call') and target not in places)):
            report(t.loc, f'{e.name} missing goal {t.name}')
    journal = {n for _, ids, _ in steps for n in ids}
    # Outside the journal, look for handoffs between destinations. A puzzle's
    # choices at one site and optional interactions are not separate errands.
    required, sources = defaultdict(set), defaultdict(set)
    marked = set()
    for t in talks.values():
        for flag in t.gives:
            sources[flag].add(t.name)
        if t.get('where') and t.name not in journal:
            marked.add(t.loc.split(':')[0])
        if t.trigger()[0] in ('use', 'talk', 'enter'):
            for n, pos in t.needs:
                if pos:
                    required[n].add(t.trigger()[1])
    for t in talks.values():
        on, target = t.trigger()
        handoff = any(required[n] - {target} and len(sources[n]) <= 1 for n in t.gives | {'seen ' + t.name})
        if (t.level <= 0 and t.name not in journal and on in ('use', 'talk', 'enter') and
                (handoff or (t.loc.split(':')[0] in marked and (t.gives or required['seen ' + t.name]))) and
                not t.plays and t.needs and not t.get('where') and target not in goals and
                t.get('npc') not in goals):
            report(t.loc, 'missing where ' + t.name)


def check(folder, voices):
    issues = []

    def report(loc, message, warning=False):
        issues.append((warning, loc, message))

    files = sorted(p for p in folder.glob('*.quest') if '.' not in p.stem)
    if not files:
        report(f'{folder}:1', 'no quests')
    for path in folder.glob('*.ko.quest'):
        if not path.with_suffix('').with_suffix('.quest').exists():
            report(path.name + ':1', 'no English file')
    main, translated = {}, {}
    for path in files:
        for dest, p in ((main, path), (translated, path.with_suffix('.ko.quest'))):
            if not p.exists():
                report(p.name + ':1', 'missing file')
                continue
            for s in read(p, report):
                if s.kind == 'strings':
                    for k, value, loc in s.rows:
                        if k != 'font' and not re.search('[가-힣]', value):
                            report(loc, 'untranslated ' + k)
                if not s.name:
                    continue
                key = s.kind, s.name
                if key in dest:
                    report(s.loc, 'duplicate ' + ' '.join(key))
                dest[key] = s
    npcs = {n for k, n in main if k == 'npc'}
    steps = set()
    for s in main.values():
        if s.kind == 'errand':
            ids = [step.split('/')[0] for k, v, _ in s.rows if k == 'steps' for step in v.lower().split()]
            steps.update(ids[1:])  # the first marker uses the errand title
    for key in translated.keys() - main.keys():
        report(translated[key].loc, 'unknown translation ' + ' '.join(key))
    for key, s in main.items():
        other = translated.get(key)
        if other and other.loc.split('.ko.quest:')[0] != s.loc.split('.quest:')[0]:
            report(other.loc, 'wrong translation file ' + s.name)
        compare(s, other, report, voices, npcs, s.get('where') or s.name in steps)
    links(main, report)
    if files:
        limits.rows.clear()
        with redirect_stdout(io.StringIO()):
            limits.quests(folder)
        for state, label, used, cap, percent, _, where in limits.rows:
            if state in ('WARN', 'FAIL'):
                # Starred uses count alternatives together, not simultaneous demand.
                warn = label.endswith('*') or int(used.replace(',', '')) <= int(cap.replace(',', ''))
                report(where, f'{label} {used}/{cap} ({percent})', warn)
    known = folder/'check_known.txt'
    allowed = {}
    if known.exists():
        for i, row in enumerate(known.read_text('utf-8-sig').splitlines(), 1):
            if not row.strip() or row.startswith('#'):
                continue
            loc = f'{known.name}:{i}'
            key, _, why = row.partition(' | ')
            if not why.strip() or key in allowed:
                report(loc, 'missing reason or duplicate ' + key)
            elif voices is not None or not key.startswith('missing take '):
                allowed[key] = loc
    active = {msg for _, _, msg in issues}
    for key in allowed.keys() - active:
        report(allowed[key], 'stale exception ' + key)
    errors = 0
    for warn, loc, msg in sorted(issues, key=lambda x: (x[0], x[1].rsplit(':', 1)[0], int(x[1].rsplit(':', 1)[1]), x[2])):
        if msg not in allowed:
            print(loc, ' WARN ' + msg if warn else ' ' + msg)
            errors += not warn
    print(f'{len(files)} pairs, {sum(k=="talk" for k,n in main)} talks, {len(allowed)} exceptions, {errors} errors')
    return int(errors > 0)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', nargs='?', type=Path, default=HOME/'quests')
    parser.add_argument('--voices', type=Path)
    args = parser.parse_args()
    try:
        sys.exit(check(args.folder, voice_keys(args.voices) if args.voices else None))
    except (OSError, ValueError, struct.error) as error:
        sys.exit(f'{args.voices or args.folder}:1  {error}')
