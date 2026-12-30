"""run.py stage_rules OLD NEW FILES..  Bind stage rules to a split or unsplit rooms file."""
from pathlib import Path
import re
import shutil
import struct
import sys

import numpy as np

import rooms
from places_under import unpack


SECTIONS = ('kc_walk kc_halt kc_cable', 'kc_shed kc_pits', 'kc_storm kc_drain',
            'kc_bath kc_hypo kc_shaft', 'kc_river kc_lock kc_shelter')
THINGS = set('fuse kioskkey crank accu sluice boxkey seal1 seal2 seal3 seal4 valvekey shelterkey lamp ticket'.split())
THINGS.update(f'{kind}{i}' for kind in ('token', 'leaf') for i in range(1, 6))
FLAGS = set('gate1 gate2 gate3 gate4 gate5 five green done inspector loan ticket lamp_parked'.split())
BEASTS = set('rat coat brolly fish inspector'.split())
IDENT = r'[a-zA-Z0-9_]{1,31}'
HEADER = struct.Struct('<4sIQQII')


def check(ok, message):
    if not ok:
        raise ValueError(message)


def unpack_tables(data):
    magic, count = struct.unpack_from('<8sI', data)
    check(magic == b'TRROOMS2' and count <= 64, 'expected TRROOMS2')
    tables, packed = {}, {}
    for i in range(count):
        tag, stride, pos, size, how, blocks = HEADER.unpack_from(data, 32+32*i)
        end = pos+blocks*4+sum(struct.unpack_from(f'<{blocks}I', data, pos))
        check(end <= len(data) and tag not in packed, f'bad {tag!r}')
        if tag in (b'PLAN', b'USES', b'WORK', b'WORD', b'RULE'):
            tables[tag] = unpack(data, pos, size, stride, how, blocks)
        packed[tag] = stride, size, how, blocks, memoryview(data)[pos:end]
    return tables, packed


class Index:
    def __init__(self, tables):
        self.rooms, self.rows = set(), {}
        self.words = set()
        self.flags = FLAGS.copy()
        self.tests = []
        self.seen = set()
        uses = np.frombuffer(tables[b'USES'], rooms.USE)
        plans = np.frombuffer(tables[b'PLAN'], rooms.PLAN)
        for plan in plans:
            room = plan['name'].decode()
            if not room.startswith('kc_'):
                continue
            self.rooms.add(room)
            start, n = map(int, plan['uses'])
            check(start+n <= len(uses), f'{room} uses')
            for u in uses[start:start+n]:
                name = u['name'].decode()
                kind = 'mark' if u['reach'] < 0 else 'use'
                self.add(kind, name, room)
                if kind != 'use':
                    continue
                if name.startswith('st_'):
                    check(name[3:] in THINGS - {'lamp', 'ticket'}, name)
                if name.startswith('ss_'):
                    check(re.fullmatch(r'ss_(0[1-9]|1[0-5])', name), name)
                    area = (int(name[3:])-1)//3
                    check(room in SECTIONS[area].split(), f'{name} belongs in section {area+1}')
                if name.startswith('sg_'):
                    check(re.fullmatch('sg_[1-5]', name), name)
                if name.startswith('sp_'):
                    check(re.fullmatch(r'sp_((small|large|shells|magnum|uzi)[0-9]*|charge_[0-9]+|pistols)', name), name)
                if name.startswith(('ss_', 'st_', 'sg_')):
                    check(name not in self.seen, f'duplicate {name}')
                    self.seen.add(name)
        for w in np.frombuffer(tables.get(b'WORK', b''), rooms.WORK):
            room = plans[w['room']]['name'].decode()
            if room in self.rooms and w['name']:
                self.add('work', w['name'].decode(), room, w)
        for line in tables[b'WORD'].decode('utf-8').splitlines():
            if line.count('|') >= 2:
                self.words.add(line.split('|')[0])

    def add(self, kind, name, room, value=True):
        group = self.rows.setdefault((kind, name), {})
        if kind == 'work' or (kind == 'use' and name.startswith(('sp_', 'sw_'))):
            check(room not in group, f'duplicate {room} {kind} {name}')
        group[room] = value

    def find(self, kind, name, room, local=False):
        group = self.rows.get((kind, name), {})
        if room in group:
            return room, group[room]
        check(not (local and room) and len(group) == 1,
              f'unknown or ambiguous {kind} {name} in {room or "line"}')
        return next(iter(group.items()))


class Parser:
    def __init__(self, index, line, where):
        self.index, self.where = index, where
        self.tokens = re.findall(r'[<>=!]=|[:;&!<>=]|[^\s:;&!<>=]+', line)[::-1]
        self.room = self.level_room = self.used = None
        self.needs, self.spends = set(), False

    def peek(self):
        return self.tokens[-1] if self.tokens else ''

    def eat(self, token):
        if self.peek() != token:
            return False
        self.tokens.pop()
        return True

    def need(self, token):
        check(self.eat(token), f'expected {token}')

    def get(self, pattern=IDENT):
        check(self.tokens, 'missing argument')
        value = self.tokens.pop()
        check(re.fullmatch(pattern, value), f'unexpected {value}')
        return value

    def known(self, names):
        word = self.get()
        check(word in names, f'unknown {word}')
        return word

    def number(self, positive=False):
        s = self.get(r'[+-]?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][+-]?[0-9]+)?')
        n = float(s)
        check(abs(n) <= 1e6 and (not positive or n > 0), f'bad number {s}')
        return n

    def scope(self, room):
        check(self.room in (None, room), f'{room} conflicts with {self.room}')
        self.room = room

    def bind(self, kind, name):
        room, row = self.index.find(kind, name, self.room, True)
        self.scope(room)
        return row

    def check_water(self, room, name):
        w = self.index.find('work', name, room, True)[1]
        check(w['kind'] == 3, f'{name} is not water')
        self.level_room = self.level_room or room

    def tests(self):
        while True:
            self.eat('!')
            if self.eat('have'):
                self.known(THINGS)
            elif self.eat('did'):
                self.index.find('use', self.get(), self.room)
            elif self.eat('level'):
                self.check_water(self.known(self.index.rooms), self.get())
                self.get(r'<|>|<=|>=|==|!=')
                self.number()
            elif not self.eat('lit'):
                self.index.tests.append((self.get(), self.where))
            if not self.eat('&'):
                return

    def action(self):
        verb = self.get()
        if verb in ('work', 'toggle', 'level', 'shut'):
            if verb == 'toggle':
                self.need('work')
            name = self.get()
            room, w = self.index.find('work', name, self.room)
            self.room = self.room or room
            if verb == 'work':
                check(0 <= self.number() <= 1, f'{name} stroke outside 0..1')
                if self.eat('for'):
                    self.number(True)
            if verb == 'level':
                self.check_water(room, name)
                a, b = sorted((float(w['a'][1]), float(w['b'][1])))
                check(a != b and a-1e-5 <= self.number() <= b+1e-5, f'{name} outside {a}..{b}')
        elif verb == 'lamps':
            room = self.known(self.index.rooms)
            self.room = self.room or room
            self.get('[01]')
        elif verb in ('set', 'clear'):
            self.index.flags.add(self.get())
        elif verb in ('beast', 'calm'):
            kind = self.known(BEASTS)
            if verb == 'beast':
                while True:
                    i = int(self.get('[0-9]{1,6}'))
                    check(1 <= i <= 9999, 'bad beast number')
                    self.bind('mark', f'bt_{kind}_{i}')
                    if self.peek() in (';', ''):
                        break
        elif verb == 'sound':
            self.get()
            if self.eat('at'):
                self.bind('mark', self.get())
        elif verb == 'say':
            self.known(self.index.words)
        elif verb == 'gate':
            n = self.get('[1-5]')
            check(self.used == 'sg_'+n and not self.spends, 'wrong machine or spends')
            w = self.bind('work', 'kg_'+n)
            check(w['kind'] == 0 and w['b'][1] > w['a'][1] and abs(w['seconds']-3.2) < .001,
                  f'kg_{n} must be a 3.2 s upward slide')
        elif verb == 'crumble':
            name = self.get()
            for kind in ('mark', 'use', 'work'):
                if self.room in self.index.rows.get((kind, name), {}) or (
                        not self.room and len(self.index.rows.get((kind, name), {})) == 1):
                    self.bind(kind, name)
                    break
            else:
                raise ValueError(f'unknown crumble {name}')
        else:
            raise ValueError(f'unknown verb {verb}')

    def read(self):
        if self.eat('room'):
            self.scope(self.known(self.index.rooms))
        trigger = self.get()
        if trigger == 'use':
            self.used = self.get()
            self.bind('use', self.used)
        elif trigger == 'take':
            key = self.known(THINGS)
            self.bind('use', ('kc_' if key in ('ticket', 'lamp') else 'st_')+key)
        elif trigger in ('enter', 'leave'):
            self.scope(self.known(self.index.rooms))
            if trigger == 'enter':
                self.eat('first')
        elif trigger == 'near':
            self.bind('mark', self.get())
            self.number(True)
        elif trigger == 'every':
            self.number(True)
        elif trigger in ('when', 'always'):
            if trigger == 'always':
                self.need('when')
            self.tests()
        else:
            raise ValueError(f'unknown trigger {trigger}')
        if self.eat('if'):
            self.tests()
        if self.eat('needs'):
            while True:
                self.needs.add(self.known(THINGS))
                if self.peek() in (':', 'spends'):
                    break
                self.eat('&')
            self.spends = self.eat('spends')
            if self.spends:
                check(not any(k.startswith('token') or k == 'lamp' for k in self.needs), 'cannot spend lamp or token')
        self.need(':')
        while True:
            self.action()
            if not self.eat(';') or not self.tokens:
                break
        check(not self.tokens, f'unexpected {self.peek()}')
        check(self.room or self.level_room, 'ambiguous scope, prefix with room NAME')


def validate(tables, files):
    index = Index(tables)
    lines = []
    for path in files:
        near = ()                       # the section of the line before: a mark two sections have is meant in this one
        for i, s in enumerate(Path(path).read_text(encoding='utf-8-sig').splitlines(), 1):
            line = s.partition('#')[0].strip()
            if not line:
                continue
            where = f'{path}:{i}'
            p = Parser(index, line, where)
            try:
                p.read()
            except ValueError as e:
                fits = []
                for room in near:
                    q = Parser(index, f'room {room} {line}', where)
                    try:
                        q.read()
                        fits.append((room, q))
                    except ValueError:
                        pass
                if 'ambiguous' not in str(e) or len(fits) != 1:
                    raise ValueError(f'{where} {e}') from None
                line, p = f'room {fits[0][0]} {line}', fits[0][1]
            near = next((s.split() for s in SECTIONS if (p.room or p.level_room) in s.split()), near)
            lines.append(line)
    for flag, where in index.tests:
        check(flag in index.flags, f'{where} unknown flag {flag}')
    check(lines, 'no rules')
    return ('\n'.join(lines)+'\n').encode('ascii')


def refit(src, dst, *files):
    src, dst = Path(src), Path(dst)
    old = src/'rooms.trr' if src.is_dir() else src
    new = dst if dst.suffix.lower() == '.trr' else dst/'rooms.trr'
    check(old.resolve() != new.resolve(), 'use a new destination')
    tables, packed = unpack_tables(old.read_bytes())
    words = Path(__file__).with_name('rooms_words_closed.txt').read_bytes()
    before = tables.get(b'WORD', b'').rstrip(b'\0\n')
    if not before.endswith(words.rstrip()):
        before += b'\n'+words.rstrip()
    tables[b'WORD'] = before+b'\n\0'
    tables[b'RULE'] = validate(tables, files)
    for tag in (b'WORD', b'RULE'):
        raw = tables[tag]
        how, body, blocks = rooms.squeeze(tag, 1, raw)
        packed[tag] = 1, len(raw), how, blocks, body
    check(len(packed) <= 64, 'too many sections')
    new.parent.mkdir(parents=True, exist_ok=True)
    # A file here may be one and the same as another folder's (hard link): never write through it.
    new.unlink(missing_ok=True)
    with old.open('rb') as f:
        header = bytearray(f.read(32))
    struct.pack_into('<I', header, 8, len(packed))
    with new.open('wb') as f:
        f.write(header+bytes(32*len(packed)))
        for tag, (stride, size, how, blocks, body) in packed.items():
            f.write(bytes(-f.tell() % 16))
            header.extend(HEADER.pack(tag, stride, f.tell(), size, how, blocks))
            f.write(body)
        f.seek(0)
        f.write(header)
    if src.is_dir() and dst == new.parent:
        for name in ('city.trc', 'deep.trr', 'light1024.npz'):
            if (src/name).is_file():
                (dst/name).unlink(missing_ok=True)
                shutil.copyfile(src/name, dst/name)
    print(f'{new} RULE {len(tables[b"RULE"].splitlines())} rules')


if __name__ == '__main__':
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    try:
        refit(*sys.argv[1:])
    except ValueError as error:
        sys.exit(str(error))
