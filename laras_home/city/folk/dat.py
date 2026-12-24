"""citizens.dat, what the game itself knows of the nine thousand: src/city_citizens.h reads it.

Who, where and when stands as plain tables. What they say when no companion runs is words, and
words are packed in blocks of 256 people, the same sentence of all of them side by side, with the compressor Windows has
(cabinet.dll, LZMS). The tables are packed as well, in one piece.

The file: b'KMC6', version, mark of the places, packed and unpacked size of the tables, the tables, the blocks of words. The
tables begin with their own list, (tag, where, how many): a reader looks up what it knows and passes over the rest, so a new
table changes nothing for the old ones, and rows are never changed, only added to in a table of a new tag.
    WHO  LINE WITH  who, his lines of the eight days, who goes along          PLCE NAME ALIA  places, all words, other words for places
    DAYS COMM INDX  what is on, sentences everybody has, the blocks           LIFE  wake, sleep, breakfast, dinner, tea: eight times
    BODY  how he is paid and when, purse, strain, limits                      RELX RELS  who he is to whom: first row of each, rows
    RECH  how far television, paper ... go with him, what he cares for, how  KINW  what one calls one's family in Korean: RELS has the number
          he takes news of Lara; whose follower he is, a bit each of figures.txt
    FIRM  number of the firm he works for, 0 none                             ROLE  a, b and c of every matter, 0xffff nobody of the town
    DIRY  the plan of each of the 365 days: one of the eight, or 8 and      SPBS SPCL  the days like no other: which of the eight each is made
          on, + 128 in weather in which nobody sits on a bench                       of; plan << 16 | citizen, first line | lines << 24, sorted
    POST  where he stands at work in a house with an inside: posts.py         PTCH  who sells at every pitch of the market, and who helps him
    CIVI  courtesy, 0..100: how much of what he feels he keeps to himself
    TEMP  his temper, ten numbers of persons.py TRAITS                        MATE UNTL  of every matter its kind, ending and day; which
                                                                              relations end, or begin, with which ending (relations.txt)
    MATX MATR  what is on his mind: first row of each, rows                   LEVR KIND ENDS  what Lara could do, and the names of
                                                                              the kinds and endings
"""
import ctypes as ct
import struct

from . import outings, posts
from .persons import rnd
from townsfolk.ko import level                              # noqa: E402  (persons.py has put it on the path)
from townsfolk import city as talk, figures, matters as M, mind, prepared, recall, relations, sheets     # noqa: E402  (persons.py has put it on the path)

MAGIC, VERSION, BLOCK = b'KMC6', 6, 256
HEAD = struct.Struct('<4s4I')
LIFE = struct.Struct('<40B')            # eight times wake, sleep, three meals; ten minutes from 4:00, 255 none
BODY = struct.Struct('<4BH')            # pay (needs.PAY), day, purse 0..4, strain of body | dullness << 2; limits, a bit each (needs.LIMITS)
MATTER = struct.Struct('<H4B4hHH')      # number (0xffff written by hand), kind, role, ending, weight 0..100, up to three days on which it turns and the
                                        # day it must be decided by (-1 none), the other one of it (0xffff none), verbs of the levers, a bit each
LEVER = struct.Struct('<4B9b3x')        # kind, verb, trust wanted, ending it leads to (0 none); change of the eight feelings and of trust
# How heavily a kind of matter lies on somebody; fifty if it is not here.
WEIGHT = {'arrears': 82, 'custody': 88, 'strain': 78, 'visa': 84, 'back_home': 80, 'parent_care': 74, 'leaving': 58, 'seek': 70, 'tick': 74, 'witness': 66, 'operation': 62, 'due': 60, 'cut': 72, 'blame': 68, 'claim': 58, 'takings': 72, 'lease': 70, 'school': 60, 'rift': 48, 'estate': 46, 'grandkids': 56, 'pension': 58,
          'promise': 44, 'adopted': 54, 'going': 46, 'licence': 48, 'offer': 48, 'old_flame': 40, 'wedding2': 38, 'match2': 42, 'shares2': 34, 'wall2': 36, 'night_class': 36, 'loan': 40, 'own_room': 34, 'club_room': 30, 'lodger': 34, 'street': 40, 'wish': 36, 'big_house': 44, 'back_again': 40, 'start_up': 48, 'fees': 38,
          'nights': 52, 'last_day': 46, 'rival': 48, 'exams': 58, 'nan': 40, 'team': 34, 'first_job': 38, 'lost_toy': 66, 'move_up': 42, 'saving': 22, 'broke_it': 48, 'own': 60}
WHO = struct.Struct('<II8BH6B')         # name, first line, lines on each of the eight days, home, age, flags, looks, pace, talkative
WITH = struct.Struct('<I4H')            # number of the line, those who go along
LOOKS = 'man youngman woman youngwoman oldman oldwoman teenboy teengirl boy girl schoolboy schoolgirl officeman officewoman docker builder police policewoman warden wardenwoman'.split()
# The order of what they say, for each language; src/city_citizens.h has the same.
SAYS = ('hello', 'work', 'home', 'family', 'decide', 'heard', 'told', 'past', 'like', 'closed', 'name')
STAGES = 3


def pack(raw):
    """LZMS with the Windows compression API, in one buffer."""
    dll = ct.WinDLL('cabinet', use_last_error=True)
    h, need = ct.c_void_p(), ct.c_size_t()
    dll.CreateCompressor.argtypes = (ct.c_uint32, ct.c_void_p, ct.POINTER(ct.c_void_p))
    dll.Compress.argtypes = (ct.c_void_p, ct.c_char_p, ct.c_size_t, ct.c_void_p, ct.c_size_t, ct.POINTER(ct.c_size_t))
    dll.CloseCompressor.argtypes = (ct.c_void_p,)
    if not dll.CreateCompressor(5, None, ct.byref(h)):
        raise OSError('no compressor')
    try:
        dll.Compress(h, raw, len(raw), None, 0, ct.byref(need))
        out = ct.create_string_buffer(need.value)
        if not dll.Compress(h, raw, len(raw), out, need.value, ct.byref(need)):
            raise OSError(ct.get_last_error(), 'cannot compress')
        return out.raw[:need.value]
    finally:
        dll.CloseCompressor(h)


def mark(net):
    """Of the places a day was planned in: with another city file the numbers mean other doors (Citizens::fits)."""
    h = 2166136261
    for q in net:
        for v in (int(q['x']), int(q['z']), int(q['kind'])):
            h = (h ^ (v & 0xffffffff))*16777619 & 0xffffffff
    return h


def write(book, path):
    folk = book.live
    n = folk.n = len(book.rows)
    names, name_at = bytearray(), {}

    def name(*words):
        raw = b''.join(w.encode()+b'\0' for w in words)
        if raw not in name_at:
            name_at[raw] = len(names)
            names.extend(raw)
        return name_at[raw]
    who, lines, along = bytearray(), bytearray(), bytearray()
    count = 0
    for k in range(n):
        p = book.rows[k]
        many = []
        first = count
        for d in range(8):
            rows = p['wk'][d]
            many.append(min(255, len(rows)))
            for m, place, why, flags, lead, follow in rows[:255]:
                word = min(1023, int(round(m/2))) | why << 10 | (1 << 14 if lead >= 0 else 0) | (1 << 15 if flags & 1 else 0)
                lines += struct.pack('<HH', word, lead if lead >= 0 else place)
                if follow:
                    f = (list(follow)+[0xffff]*4)[:4]
                    along += WITH.pack(count, *f)
                count += 1
        a = folk.age(p)
        flags = (p['sex'] == 'f') | (a > 64) << 1 | (a < 13) << 2 | (rnd('bag', k) < (.45 if p['sex'] == 'f' and a > 17 else .15)) << 3 | (p['st'] == 'school') << 4 | ('vis' in p) << 5 | (p['vo'][0] == 1) << 6      # to a stranger nobody uses the plain words
        who += WHO.pack(name(folk.full(k, 'en'), folk.full(k, 'ko')), first, *many, p['wk'][0][0][1], min(255, a), flags, LOOKS.index(p['look'][0]), LOOKS.index(p['look'][1]), max(40, min(255, int(p['pace']*100))), p['tr'][3])
    extra = []                                              # the days like no other, for those whose day it changes
    for v in outings.BASE:
        for k in range(n):
            rows = book.rows[k].get('sp', {}).get(str(v))
            if not rows:
                continue
            extra.append((v << 16 | k, count | min(255, len(rows)) << 24))
            for m, place, why, flags, lead, follow in rows[:255]:
                lines += struct.pack('<HH', min(1023, int(round(m/2))) | why << 10 | (1 << 14 if lead >= 0 else 0) | (1 << 15 if flags & 1 else 0), lead if lead >= 0 else place)
                if follow:
                    along += WITH.pack(count, *(list(follow)+[0xffff]*4)[:4])
                count += 1
    assert count < 1 << 24
    places = bytearray()
    for i in range(len(book.places)):
        kind, en, ko, street, *_ = book.places[i]
        folk.places = book.places
        places += struct.pack('<II', name(folk.place(i, 'en'), folk.place(i, 'ko')), name(en, ko))
    # ---- what they say
    folk.head = {'streets': [[s[0]] for s in book.T.plan['streets']], 'clubs': {}}
    folk.places, folk.calls = book.places, __import__('folk.book', fromlist=['CALLS']).CALLS
    c = talk.City.__new__(talk.City)
    c.folk, c.memory, c.last, c.index = folk, recall.Store(), {}, None
    c.spoken, c.manners, c.together, c.among = None, None, False, False
    from collections import deque
    c.lately = deque(maxlen=24)
    voice = prepared.Prepared(c, mind.Minds(c, c.memory), c.memory)     # Korean composed as Korean (korean.py), and the manners of a first meeting
    voice.ties = None
    blocks, at = bytearray(), []
    for b in range(0, n, BLOCK):
        raw = bytearray()
        for lang in ('en', 'ko'):
            said = [says(c, k, lang, voice) for k in range(b, min(n, b+BLOCK))]
            raw += b''.join(t.encode()+b'\0' for row in zip(*said) for t in row)
        z = pack(bytes(raw))
        at.append((len(blocks), len(raw)))
        blocks += struct.pack('<I', len(z))+z
    at.append((len(blocks), 0))
    days = b''.join(struct.pack('<HHI', a, z, name(en, ko)) for a, z, en, ko in talk.CALENDAR)
    common = [name(en, level(ko, lv)) for lv in range(3) for sec in ('way', 'way_not', 'way_here', 'other', 'bye', 'thanks', 'lara_new') for en, ko in [next((q[1], q[2]) for q in talk.TALK[sec] if not q[0])]]
    alias = b''.join(struct.pack('<II', name(w.lower()), i) for w, i in others(c))
    web = relations.Web(folk)
    wrong = web.check()
    for what, a, b in wrong[:40]:
        print(f'BAD {what}: k{a:05d}'+(f' and k{b:05d}' if b is not None else ''))
    print(f'relations: {sum(map(len, web.of))}, {sum(web.found.values())} of them found by {len(relations.RULES)} rules, contradictions: {len(wrong)}')
    far, none, pairs = web.strong(7)
    print(f'{"BAD " if none else ""}strong feelings: {far} of {pairs} pairs, {none} of them without a cause')
    pitch = getattr(book.F, 'pitch', [])
    tables = {'WHO ': (who, n), 'LINE': (lines, count), 'WITH': (along, len(along)//WITH.size), 'PLCE': (places, len(book.places)), 'DAYS': (days, len(talk.CALENDAR)), 'COMM': (struct.pack(f'<{len(common)}I', *common), len(common)),
              'DIRY': (bytes(outings.calendar()), 365), 'SPBS': (bytes(b for _, b in outings.SPECIAL), len(outings.SPECIAL)), 'SPCL': (b''.join(struct.pack('<II', *q) for q in extra), len(extra)),
              'POST': (bytes(posts.NUMBER[q[1]] if (q := book.rows[k].get('post')) else 0 for k in range(n)), n),
              'PTCH': (b''.join(struct.pack('<2H', *(book.k[n] if n is not None else 0xffff for n in q)) for q in pitch), len(pitch)),
              'INDX': (b''.join(struct.pack('<II', *q) for q in at), len(at)), 'ALIA': (alias, len(alias)//8), 'TALK': (struct.pack(f'<{n}I', *(name(ways(voice, folk[k])) for k in range(n))), n), **minds(book, name, web), 'NAME': (names, len(names))}
    out = bytearray(4+12*len(tables))
    struct.pack_into('<I', out, 0, len(tables))
    for i, (tag, (t, many)) in enumerate(tables.items()):
        out += b'\0'*(-len(out) % 8)
        struct.pack_into('<4sII', out, 4+12*i, tag.encode(), len(out), many)
        out += t
    z = pack(bytes(out))
    head = HEAD.pack(MAGIC, VERSION, mark(book.net), len(z), len(out))
    with open(path, 'wb') as f:
        f.write(head+z+blocks)
    return len(head)+len(z)+len(blocks)


def ways(voice, p):
    """What he is, in the words townsfolk/small.txt asks for: 'worker hasmate kidsn h_dog title=assistant years=7' (src/city_small.cpp)."""
    c, t = voice.city, {z for z in voice.city.tags(p, 0) if z in STANDS}
    t |= {'h_'+z for z in p['hob']} | {'ill_'+z for z in p['ill'] if z != 'smoker'} | ({'visitor', p['vis']} if p.get('vis') else set())
    if set(p['ill'])-{'smoker', 'ulcer', 'deaf'}:
        t.add('ill')
    kin = {r for r, _ in p['kin']}
    if kin & {'wife', 'husband'}:
        t.add('married')
    if 'kidsn' in voice.city.tags(p, 0):
        t.add('haskids')
    if voice.small.kidsmall(p):
        t.add('kidsn')
    assert c
    j = p.get('job')
    return ' '.join(sorted(t)+([f'title={j[1]}', f'years={1997-j[2]}'] if j else []))


def minds(book, name, web):
    """What the gauges, the relations and the matters are made of, for src/city_mind.h: {tag: (bytes, rows)}"""
    from .needs import LIMITS, PAY
    kinds = ['own']+list(M.LINE)
    ends = ['']+sorted({q[2] for L in M.LINE.values() for q in L if q[2]})
    ten = lambda m: 255 if m is None else max(0, min(254, int(round((m-240)/10))))
    life, body, temper, mats, mat_at = bytearray(), bytearray(), bytearray(), bytearray(), []
    n_mat, n = 0, len(book.rows)
    for k in range(n):
        p = book.rows[k]
        temper += bytes(p['tr'][:10])
        b = []
        for wake, sleep, meals in p['life']:
            m = {what: t for t, what, _ in meals}
            b += [ten(wake), ten(sleep)]+[ten(m.get(i)) for i in range(3)]
        life += LIFE.pack(*b)
        body += BODY.pack(PAY.index(p['pay'][0]), p['pay'][1], p['money'], p['strain'][0] | p['strain'][1] << 2, sum(1 << LIMITS.index(q) for q in p['lim']))
        mat_at.append(n_mat)
        mine = []
        for mid, role, *_ in p['mat']:
            m = book.matters[mid]
            other = next((v for w, v in sorted(m['p'].items()) if isinstance(v, int) and v != k), 0xffff)
            verbs = sum({1 << sheets.W.VERBS.index(q['verb']) for q in sheets.W.LEVERS.get(m['k'], sheets.W.LEVERS['*'])}) if role == 'a' else 0
            w = WEIGHT.get(m['k'], 50)
            mine.append((w if role == 'a' else w*6//10, mid, m['k'], role, m['e'], m['at'], m['d'].get('d1', -1), other, verbs))
        for i, q in enumerate(p.get('own_issue', ())):
            days = sorted({z[0] for z in q['line'] if z[1] == 'o' and z[0] > 87})
            verbs = sum({1 << sheets.W.VERBS.index(z['verb']) for z in p.get('own_help') or sheets.W.LEVERS['*'][:1 if 'vis' in p else 9]})
            mine.append((24 if 'vis' in p else 60, 0xffff, 'own', 'a', '', days, days[0] if days else -1, 0xffff, verbs))
        for w, mid, kind, role, end, at, due, other, verbs in sorted(mine, key=lambda q: -q[0]):
            a = [t for t in at if t < 400][:3]
            mats += MATTER.pack(mid, kinds.index(kind), 'abck'.index(role), ends.index(end), w, *(a+[-1]*(3-len(a))), int(due) if due < 400 else -1, other, verbs)
            n_mat += 1
    mat_at.append(n_mat)
    rel_at, rels = web.table()
    trades = {key: q[4] for key, q in web.F.firms.items() if len(q) > 4}
    reach = b''.join(struct.pack('<8BI', *figures.reach(p, web.age[k]), figures.interest(p, web.age[k]), figures.sort(p, web.age[k], trades), sum(1 << f.id for f in figures.FIGURES if figures.fan(p, web.age[k], f))) for k, p in ((k, book.rows[k]) for k in range(n)))
    mate = b''.join(struct.pack('<2BH', kinds.index(m['k']), ends.index(m['e']), m['at'][0] if m['at'] else 999) for m in book.matters)
    until = [bytes((kinds.index(kind), relations.REL[r].id, start, ends.index(e))) for kind, rows in relations.MATTERS.items() for _, r, _, over, early, _ in rows for start, es in ((0, over), (1, early)) for e in es]
    feels = sheets.W.FEELS+('trust',)
    levers = [LEVER.pack(kinds.index(kind) if kind != '*' else 255, sheets.W.VERBS.index(q['verb']), q['trust'], ends.index(q['ending']), *(q['feels'].get(f, 0) for f in feels)) for kind, L in sheets.W.LEVERS.items() for q in L]
    words = lambda L: (struct.pack(f'<{len(L)}I', *(name(w) for w in L)), len(L))
    table = lambda v: (struct.pack(f'<{len(v)}I', *v), len(v))
    table16 = lambda v: (struct.pack(f'<{len(v)}H', *v), len(v))
    firm = {}
    return {'LIFE': (life, n), 'BODY': (body, n), 'TEMP': (temper, n), 'RELX': table(rel_at), 'RELS': (struct.pack(f'<{len(rels)}Q', *rels), len(rels)), 'MATE': (mate, len(book.matters)), 'UNTL': (b''.join(until), len(until)),
            'RECH': (reach, n), 'KINW': words(web.words), 'FIRM': table16([firm.setdefault(p['job'][0], len(firm)+1) if p.get('job') and p['job'][0] not in ('own', 'away', 'sea') else 0 for p in (book.rows[k] for k in range(n))]),
            'ROLE': (b''.join(struct.pack('<3H', *(v if isinstance(v := m['p'].get(r), int) else 0xffff for r in 'abc')) for m in book.matters), len(book.matters)), 'CIVI': (bytes(book.rows[k]['civ'][0] for k in range(n)), n), 'MATX': table(mat_at), 'MATR': (mats, n_mat), 'LEVR': (b''.join(levers), len(levers)),
            'KIND': words(kinds), 'ENDS': words(ends)}


def others(c):
    """What else a place is called when somebody asks the way: hospital, chemist, 약국. [(word, number of the place)]"""
    c.find('the library', c.folk[0], 720)                   # makes the index
    out = []
    for words, key in talk.PLACES:
        for w in words.split(','):
            out += [(w, i) for i in c.index.get(w, ())[:24]]
    for f in c.folk.trades.values():
        for w in f[:2]:
            out += [(w, i) for i in c.index.get(w.casefold(), ())[:24]]
    return sorted(set(out))


STANDS = {'worker', 'retired', 'school', 'home', 'idle', 'tot', 'sick', 'hasmate', 'single', 'widow'}
ASK = {'en': {'name': "What's your name?", 'work': 'What do you do?', 'home': 'Where do you live?', 'family': 'Have you any family?', 'past': 'Where were you born?', 'like': 'What do you like to do?', 'heard': 'Any news round here?', 'told': 'Who told you?'},
       'ko': {'name': '이름이 뭐예요?', 'work': '무슨 일 하세요?', 'home': '어디 사세요?', 'family': '가족은 어떻게 되세요?', 'past': '여기가 고향이세요?', 'like': '취미가 뭐예요?', 'heard': '요즘 동네에 무슨 얘기 돌아요?', 'told': '누가 그래요?'}}


def says(c, k, lang, voice):
    """The lines of one citizen: hello, work, ... then what is on his mind at up to three dates; as the companion answers at a first meeting without
    a model. Every line stands for itself, and nothing in it is true of one hour only (hungry, wet, in the shop), for the lines stand there
    all year. voice: townsfolk.prepared.Prepared."""
    folk, p, minute, out = c.folk, c.folk[k], 14*60, {}
    voice.small.timeless = True

    def fresh():
        for rows in (c.last, c.memory.rows, c.memory.more, c.memory.words, voice.talk):
            rows.clear()

    def whole(text):
        return voice.voice.finish(p, voice.voice.short(text, 100)) if lang == 'ko' else voice.finish(p, text, 'en')
    fresh()
    out['hello'] = c.say(p, 'hello', minute, lang)
    for s, q in ASK[lang].items():
        if s == 'told':                                     # who told him: of what he has just said
            voice.note(k, minute, 'c:heard')
        else:
            fresh()
        out[s] = voice.common(p, minute, lang, s, q, tags=c.tags(p, minute) | {'never'}).line
    fresh()
    out['closed'] = c.say(p, 'closed', minute, lang)
    days = [87]
    for row in p.get('mat', ())[:1]:
        days += [d for d in folk.matters[row[0]]['at'] if 87 < d < 365]
    for row in p.get('own_issue', ())[:1]:
        days += sorted({q[0] for q in row['line'] if q[1] == 'o' and q[0] > 87})
    stages, decide = [], None
    for d in days[:STAGES]:
        q = next(iter(folk.cares(p, lang, d)), None)
        if q is None:
            break
        stages.append((d, whole(q['open'])))
        more = q.get('decide') or q.get('stake') or ''
        if len(stages) == 1 and more:                       # said only as long as the first of them holds (Citizens::answer)
            decide = whole(more)
    if not stages:
        stages = [(87, c.say(p, 'no_issue', minute, lang))]
    out['decide'] = decide or out['closed']
    if lang == 'ko':
        p['vo'] = [p.pop('vo0', p['vo'][0]), p['vo'][1]]    # the record as it was: how he speaks to those he knows
    return [out[s] or out['closed'] for s in SAYS]+[' '.join(str(d) for d, _ in stages)]+[t for _, t in stages]+['']*(STAGES-len(stages))
