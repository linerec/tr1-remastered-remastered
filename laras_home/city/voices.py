"""The voices of telephones, radio and television: who says what, and the file the game plays it from.

    python -B -I run.py voices jobs LINES.tsv OUT       what has to be recorded: OUT/first.json (what each person says first), OUT/lines.json
    python -B -I run.py voices pack LINES.tsv TAKES OUT.trv      the chosen takes (TAKES/KEY.wav) into the game's file
    python -B -I run.py voices list LINES.tsv TAKES     what has no recording, and which recordings nothing asks for

LINES.tsv comes from tools/voice_lines.cpp: every line there can be. The cast is voices.txt; how a line is said stands beside it in
exchange_words.txt, radio.txt, year_words.txt. A recording is found by the voice and the words (src/voice_lines.h), so its name is that number.
"""
import json
import re
import struct
import subprocess
import sys
import wave
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
SRC = HERE.parent.parent/'src'
ONES = 'nought one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen'.split()
TENS = '. . twenty thirty forty fifty sixty seventy eighty ninety'.split()


def key(hz, size, text):
    h = 14695981039346656037
    for c in (hz & 255, hz >> 8, size & 255, size >> 8):
        h = (h ^ c)*1099511628211 & 0xFFFFFFFFFFFFFFFF
    for c in text:
        h = (h ^ (ord(c) & 255))*1099511628211 & 0xFFFFFFFFFFFFFFFF
    return h


def number(n):
    if n < 20:
        return ONES[n]
    if n < 100:
        return TENS[n//10]+('-'+ONES[n % 10] if n % 10 else '')
    if n < 1000:
        return ONES[n//100]+' hundred'+(' and '+number(n % 100) if n % 100 else '')
    return number(n//1000)+' thousand'+((' ' if n % 1000 > 99 else ' and ')+number(n % 1000) if n % 1000 else '')


def digits(s):
    return ' '.join('oh' if c == '0' else ONES[int(c)] for c in s)


def spoken(t):
    """The words as they are read out: numbers as people say them, abbreviations in full, a pager's capitals as speech."""
    if t.upper() == t and len(t) > 3:
        t = '. '.join(s[:1].upper()+s[1:].lower() for s in t.split('. '))
        for w in ('Kingsmere', 'Pell'):
            t = re.sub(r'\b%s\b' % w, w, t, flags=re.I)
    t = re.sub(r'\b(96\d)(\d{3})\b', lambda m: digits(m[1])+', '+digits(m[2]), t)
    t = re.sub(r'\b[Pp]age (\d)(\d)(\d)\b', lambda m: m[0][:5]+digits(m[1]+m[2]+m[3]), t)
    t = re.sub(r'\b(\d),(\d{3})\b', lambda m: number(int(m[1]+m[2])), t)
    t = re.sub(r'\b(1[89])(\d\d)\b', lambda m: number(int(m[1]))+' '+(number(int(m[2])) if m[2] > '09' else 'oh '+ONES[int(m[2])]), t)
    t = re.sub(r'\bA(\d\d)\b', lambda m: 'A '+number(int(m[1])), t)
    t = re.sub(r'\d+', lambda m: number(int(m[0])), t)
    t = re.sub(r'\bSt (?=[A-Z])', 'Saint ', t)
    t = t.replace('"', '')
    return re.sub(r'^(\.\.\. )+', '', t).strip()


def sentences(t):
    """As voice_lines.h cuts them."""
    out, start, i = [], len(t)-len(t.lstrip(' ')), 0
    i = start
    while i < len(t):
        if t[i] not in '.?!':
            i += 1
            continue
        k = i+1
        while k < len(t) and t[k] in '.?!"\'':
            k += 1
        while k+3 < len(t) and t[k:k+4] == ' ...':
            k += 4
        if k < len(t) and t[k] != ' ':
            i = k
            continue
        out.append(t[start:k])
        while k < len(t) and t[k] == ' ':
            k += 1
        start = i = k
    if start < len(t):
        out.append(t[start:])
    return out


class Person:
    def __init__(self, name, pairs, where, who):
        self.name, self.pairs, self.where, self.who, self.first, self.like = name, pairs, where, who, '', ''


NORTH = re.compile('northern|Yorkshire|Manchester|Midlands|Birmingham|Lahore|Nigerian|Filipino|Cantonese')        # their 'laugh' is short by right
HOW = {}                                                      # year_words.txt: its key, how it is said


def cast():
    people, manner = [], {}
    for raw in (HERE/'voices.txt').read_text('utf8').split('\n'):
        line = raw.strip()
        if line.startswith('#') or not line:
            continue
        if line.startswith(('all | ', 'south | ')):
            manner[line.split(' | ')[0]] = line.split(' | ', 1)[1]
        elif line.startswith('== '):
            f = [x.strip() for x in line[3:].split(' | ')]
            f = f if len(f) == 4 else [f[0], f[1], '', f[-1]]
            pairs = [tuple(map(int, p.split())) for p in f[1].split(',')]
            people.append(Person(f[0], pairs, [w.strip() for w in f[2].split(',') if w.strip()], f[3]))
        elif line.startswith('~ '):
            f = [x.strip() for x in line[2:].split(' | ')]
            HOW.update(zip(('year/'+k for k in f[::2]), f[1::2]))
        elif line.startswith('> '):
            people[-1].first = line[2:]
        elif line.startswith('= '):
            people[-1].like = line[2:]
        else:
            raise ValueError(line)
    return people, manner


def whose(people, hz, size, where):
    for p in people:
        if (hz, size) in p.pairs and (not p.where or any(where.startswith(w) for w in p.where)):
            return p
    return None


def moods():
    """The words of every line in the text files, as patterns, with how each is said."""
    exact, loose = {}, []

    def put(en, how):
        en = re.sub(r'^\w+: ', '', en) if re.match(r'(man|woman|oldman|oldwoman|lad|fruity|bright|sober): ', en) else en
        for s in [en]+(sentences(en) if '{' in en else []):
            if '{' in s:
                if len(re.findall('[a-z]', re.sub(r'\{\w+\}', '', s).lower())) < 4: continue         # only a gap to be filled: it would fit every line there is
                loose.append((re.compile('^'+re.sub(r'\\\{\w+\\\}', '.*', re.escape(s))+'$'), how))
                exact.setdefault(s.replace('{s}. ', ''), how)
            else:
                exact.setdefault(s, how)
    for p in (SRC/'exchange_words.txt', HERE/'radio.txt'):
        for raw in p.read_text('utf8').split('\n'):
            f = raw.split(' || ')
            if raw.startswith('#') or len(f) != 3:
                continue
            put(re.sub(r'^([KLS!+] |[a-z][^|]* \| )', '', f[0]).strip(), f[2].strip())
    return exact, loose


OWN = {                                                       # lines that stand in the C++ sources: how they are said
    'operator': 'brisk, amused, all day at the switchboard', 'enquiries': 'brisk, then confiding', 'emergency': 'swift, serious, then dry', 'faults': 'patient, writing it down',
    'ferry': 'reading from a card, steady', 'weather': 'clipped, dry, certain', 'pictures': 'recorded, level', 'network': 'recorded, level', '1471': 'recorded, level', 'own': '', 'bureau': 'reading out a message without judging it',
    'message': 'leaving a message, clear and unhurried', 'passer': 'surprised, chatty', 'choose': 'to a visitor in the studio', 'event': 'local news, dry', 'fame': 'morning talk, impressed and amused', 'undertow': 'low, close, amused',
    'tape': 'on an old home recording', 'tv1': 'reading the news', 'tv3': 'reading the news', 'tv2': 'live commentary', 'tv5': 'in the middle of the show', 'fametv': 'reading the news', 'street': 'only the name of a street, as the beginning of a traffic report, falling at the end',
    'jam': 'traffic report, dry', 'ships': 'reading the shipping forecast, level and slow', 'wish': 'to a visitor in the studio'}


def rows(path):
    out = []
    for raw in Path(path).read_text('ascii').split('\n'):
        if raw:
            hz, size, kind, where, text = raw.split('\t')
            out.append((int(hz), int(size), kind, where, text))
    return out


def parts(all_rows):
    """The clock and the numbers read out: the smallest pieces that make every one of those lines."""
    out = {}
    for hz, size, kind, where, text in all_rows:
        if kind != 'P':
            continue
        got = out.setdefault((hz, size), {})
        for s in sentences(text):
            m = re.match(r'(By the Minster, at the third drop, it will be) (.*)$', s) or re.match(r'(Telephone number .*?) (called (?:today|on another day), at) (.*?) (hours\.)$', s)
            bits = []
            if not m:
                bits = [s]
            elif len(m.groups()) == 2:
                clock, _, rest = m[2].partition(', ')
                bits = [m[1], *halves(clock+','), rest]
            else:
                bits = [m[1], m[2], *halves(m[3]), m[4]]
            if where == 'stamp':
                bits = halves(s)
            for b in bits:
                got.setdefault(b, where)
    return out


def halves(t):
    """'eleven forty-seven,' in two; what is one thing stays one."""
    a, _, b = t.partition(' ')
    return [t] if not b or 'clock' in b or b.startswith('noon') or t.startswith('midnight') else [a, b]


def wanted(path):
    """Every recording the game may ask for: number -> what is said, by whom, how."""
    people, manner = cast()
    exact, loose = moods()
    table, bad = {}, []
    all_rows = rows(path)
    todo = [r for r in all_rows if r[2] != 'P']
    for (hz, size), got in parts(all_rows).items():
        todo += [(hz, size, 'P', w, t) for t, w in got.items()]
    for hz, size, kind, where, text in todo:
        k = '%016x' % key(hz, size, text)
        if k in table:
            continue
        p = whose(people, hz, size, where)
        if not p:
            bad.append((hz, size, where, text))
            continue
        how = HOW.get(where) or exact.get(text) or next((h for r, h in loose if r.match(text)), None)
        if how is None:
            w = where.split('/')[0].rstrip('0123456789L') if not where.startswith('1471') and not where.startswith('tv') else where.split('/')[0]
            how = OWN.get(where.split('/')[0]) or OWN.get(w, '')
        table[k] = dict(key=k, who=p.name, kind=kind, where=where, text=text, say=spoken(text), how=how)
    return table, people, manner, bad


RATE = 24000


def take(path, lead=.03, tail=.09, to=-20.):
    """A take as the game wants it: silence cut off at both ends, one loudness for all, soft at the top."""
    with wave.open(str(path)) as w:
        x = np.frombuffer(w.readframes(w.getnframes()), '<i2').reshape(-1, w.getnchannels()).mean(1)/32768
        sr = w.getframerate()
    if sr != RATE:
        raise ValueError('%s: %d Hz' % (path, sr))
    n = RATE//100
    e = np.sqrt((x[:len(x)//n*n].reshape(-1, n)**2).mean(1))
    top = np.percentile(e, 95)
    on = np.flatnonzero(e > max(.0012, top*.028))
    x = x[max(0, on[0]*n-int(lead*RATE)):min(len(x), (on[-1]+1)*n+int(tail*RATE))].copy()
    k = int(.006*RATE)
    x[:k] *= np.linspace(0, 1, k)
    k = int(.03*RATE)
    x[-k:] *= np.linspace(1, 0, k)
    x *= 10**(to/20)/np.sqrt((e[e > top*.12]**2).mean())
    over = np.abs(x) > .6
    x[over] = np.sign(x[over])*(.6+.32*np.tanh((np.abs(x[over])-.6)/.32))
    return x


def ogg(x, quality):
    """(the pages every stream begins with, the rest, how many frames)"""
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-f', 's16le', '-ar', str(RATE), '-ac', '1', '-i', 'pipe:0', '-c:a', 'libvorbis', '-q:a', str(quality), '-fflags', '+bitexact', '-flags:a', '+bitexact',
                          '-serial_offset', '77', '-f', 'ogg', 'pipe:1'], input=(np.clip(x, -1, 1)*32767).astype('<i2').tobytes(), capture_output=True, check=True).stdout
    at, page = 0, 0
    while True:                                                 # the head: pages whose place in the sound is nought
        if raw[at:at+4] != b'OggS':
            raise ValueError('not an Ogg stream')
        n = raw[at+26]
        size = 27+n+sum(raw[at+27:at+27+n])
        if struct.unpack_from('<q', raw, at+6)[0] != 0 or raw[at+5] & 4:
            break
        at += size
        page += 1
    return raw[:at], raw[at:], len(x)


def pack(takes, out, quality=0.):
    """takes: {key as sixteen hex: path}. The file of speech.cpp."""
    with ThreadPoolExecutor(4) as pool:
        made = list(pool.map(lambda q: (int(q[0], 16), *ogg(take(q[1]), quality)), sorted(takes.items())))
    heads = {m[1] for m in made}
    if len(heads) != 1:
        raise ValueError('%d different heads' % len(heads))
    head, index, data = heads.pop(), b'', []
    at = 0
    for k, _, body, frames in sorted(made, key=lambda m: m[0]):
        index += struct.pack('<QIIII', k, at, len(body), frames, 0)
        data.append(body)
        at += len(body)
    Path(out).write_bytes(struct.pack('<8sIIII', b'TRVOICE1', len(made), RATE, len(head), 0)+index+head+b''.join(data))
    s = sum(m[3] for m in made)/RATE
    print('%s: %d takes, %.1f minutes, %.2f MB, %.1f kbit/s' % (out, len(made), s/60, (at+len(index)+len(head))/1e6, at*8/1000/s))


def main(a):
    if a[0] == 'jobs':
        table, people, manner, bad = wanted(a[1])
        out = Path(a[2])
        out.mkdir(parents=True, exist_ok=True)
        for b in bad:
            print('nobody says', *b)
        voice = {p.name: p.who+' '+manner['all']+('' if NORTH.search(p.who) else ' '+manner['south']) for p in people}
        used = {q['who'] for q in table.values()}
        print('nobody asks for', sorted(p.name for p in people if p.name not in used))
        json.dump([dict(who=p.name, voice=voice[p.name], say=p.first, like=p.like) for p in people if p.first or p.like], open(out/'first.json', 'w', newline='\n'), indent=1)
        json.dump(dict(voice=voice, like={p.name: p.like for p in people if p.like}, first=[p.name for p in people if p.first], lines=list(table.values())), open(out/'lines.json', 'w', newline='\n'), indent=1)
        n = {}
        for q in table.values():
            n.setdefault(q['who'], []).append(len(q['say']))
        for w, v in sorted(n.items(), key=lambda q: -sum(q[1])):
            print('%-14s %5d lines %6.1f min' % (w, len(v), sum(v)/14.5/60))
        print(len(table), 'recordings,', '%.0f minutes at about 14.5 letters a second' % (sum(map(sum, n.values()))/14.5/60), '| without a word on how:', sum(not q['how'] for q in table.values()))
    elif a[0] == 'pack':
        table, *_ = wanted(a[1])
        have = {p.stem: p for p in Path(a[2]).glob('*.wav')}
        for more in a[4:]:                                      # a story's takes: their names are their keys already
            have.update((p.stem, p) for p in Path(more).glob('*.wav'))
            table.update((p.stem, None) for p in Path(more).glob('*.wav'))
        gone = [q for q in table if q not in have]
        print(len(gone), 'lines have no recording;', len([k for k in have if k not in table]), 'recordings are of no line')
        pack({k: have[k] for k in table if k in have}, a[3])
    elif a[0] == 'files':                                       # any takes, named by their keys
        pack({p.stem: p for p in Path(a[1]).glob('*.wav')}, a[2])
    elif a[0] == 'list':
        table, *_ = wanted(a[1])
        have = {p.stem for p in Path(a[2]).glob('*.wav')}
        for k, q in table.items():
            if k not in have:
                print(k, q['who'], q['text'])
        for k in sorted(have-set(table)):
            print(k, 'nothing asks for it')
    else:
        raise SystemExit(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
