"""The tables of townsfolk/small*.txt for a game without a companion: python -B -I small_words.py [--check]

Writes src/city_small_words.inl (ASCII, \\u escapes): the same topics, patterns, conditions and lines that small.py reads, the Korean at both
levels a stranger is spoken to in. src/city_small.cpp has the same rules as small.py. --check: is the file what the tables say?
"""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from townsfolk import korean as K, small as S, words as W    # noqa: E402
from townsfolk.city import TALK                              # noqa: E402
from townsfolk.ko import particles                           # noqa: E402
from townsfolk.prepared import COMMON                        # noqa: E402

OUT = HERE.parent.parent/'src'/'city_small_words.inl'
KINDS = ('hello', 'thanks', 'name', 'doing', 'life', 'lara', 'any')
# What only the companion knows: a line with one of these is left out of the DLL's tables.
WITHOUT = {'friend', 'club', 'club_ko', 'own', 'trade', 'past', 'since', 'n', 'school', 'firm'}
# Sections of spoken.txt and talk.txt / common.txt that the DLL says, too: name there, name here.
SECTIONS = ('name', 'age', 'way', 'way_here', 'way_not', 'her_face', 'her_none', 'lara_known', 'lara_faded', 'her_name', 'her_unheard', 'again', 'again_long', 'praise', 'sorry', 'kind', 'rude')


def lit(text):
    out = []
    for c in text:
        n = ord(c)
        out.append('\\\\' if c == '\\' else '\\"' if c == '"' else c if 32 <= n < 127 else f'\\u{n:04x}' if n < 0x10000 else ''.join(f'\\u{q:04x}' for q in (0xd800+((n-0x10000) >> 10), 0xdc00+((n-0x10000) & 1023))))
    return 'L"'+''.join(out)+'"'


# What the general rule makes of these is no Korean, or not what is meant: the line as it is said.
FORMAL = (
    ('로버스가 결승에서 이겼습니다. 우리 로버스갑니다. 저도 아직 안 믿깁니다.', '로버스가 결승에서 이겼습니다. 우리 로버스가 말입니다. 저도 아직 안 믿깁니다.'),
    ('찬송갑니다. 여럿이 부르면 제 목소리가 안 들려서 좋습니다.', '찬송가입니다. 여럿이 부르면 제 목소리가 안 들려서 좋습니다.'),
    ('나무가 갑자기 튀어나왔답니다. 구십 살 먹은 나무갑니다.', '나무가 갑자기 튀어나왔답니다. 구십 살 먹은 나무가 말입니다.'),
    ('{when_} {saw}잖습니까. 그 얘기지요, 뭐.', '{when_} {saw}잖습니까. 그건 제가 직접 봤습니다.'),
    ('온몸에서 과자 냄새가 나서, 애들이 따라옵니다.', '우리 고양이가 제 신발을 가만두질 않습니다.'),
    ('서서 때우지 말고, 앉아서 제대로 먹습니다.', '서서 때우지 마시고, 앉아서 제대로 드십시오.'),
    ('{here}입니다. 지금 서 계신 데갑니다.', '{here}입니다. 지금 서 계신 곳입니다.'),
    ('저는 괜찮습니다. 그쪽이나 조심하십시오.', '저는 괜찮습니다. 몸조심하십시오.'),
    ('돌아서 갑니다. 난 방향을 잘 못 틀어.', '돌아서 가십시오. 저는 방향을 잘 못 틉니다.'),
    ('오늘 주의회에서 시청에 손님이 왔습니다.', '오늘 카운티 의회에서 시청에 손님이 왔습니다.'),
    ('애들 있는 집에 늦잠이 어디 있습니다.', '애들 있는 집에 늦잠이 어디 있습니까.'),
    ('이 동네 날씨에 이유가 어디 있습니다.', '이 동네 날씨에 이유가 어디 있습니까.'),
    ('손수레는 꼭 누가 딴 데 갖다 놉니다.', '손수레는 꼭 누가 딴 데 갖다 놓습니다.'),
    ('좀 앉습니다. 보는 내가 다 어지럽네.', '좀 앉으십시오. 보는 제가 다 어지럽습니다.'),
    ('설거지요. 끝났다 싶으면 또 오십시오.', '설거지입니다. 끝났다 싶으면 또 쌓입니다.'),
    ('당신은 그렇게 천천히 안 지나가잖아.', '그렇게 천천히 안 지나가잖아.'),
    ('길에서 만나면 다들 입을 다묻습니다.', '길에서 만나면 다들 길 건너편으로 피합니다.'),
    ('천천히 갑니다. 어디 안 도망가니까.', '천천히 가십시오. 어디 안 도망갑니다.'),
    ('그만하십시오! 진짜 왜 이러십시오!', '그만하십시오! 진짜 왜 이러십니까!'),
    ('아, 그쪽이네. 네, 말씀하십시오.', '아, 또 오셨군요. 네, 말씀하십시오.'),
    ('안녕하십니까! 머리 진짜 길다!', '안녕하세요! 왜 머리를 땋으셨어요?'),
    ('아직도 문을 조금 열어 놉니다.', '아직도 문을 조금 열어 놓습니다.'),
    ('"안 된답니다" 한마디 합니다.', '"안 됩니다" 한마디 합니다.'),
    ('네! 밖에서 놀 수 있습니다!', '외투 벗어도 돼요?'),
    ('일하면서 라디오 틀어 놉니다.', '일하면서 라디오 틀어 놓습니다.'),
    ('네, 그럼 가 보시든갑니다.', '네, 그럼 가 보시든지요.'),
    ('이상한 말 하지 마십시오.', '재밌으시네요.'),
    ('아직인데, 사 주십니까?', '아직인데, 사 주시겠습니까?'),
    ('저 1파운드 주웠습니다!', '저 1파운드 주웠어요!'),
    ('아이고, 왜 이러십시오.', '아이고, 왜 이러십니까.'),
    ('또 왔다! 안녕하십니까!', '또 오셨네요! 안녕하세요!'),
    ('왜 이제 오십시오.', '왜 이제 오십니까.'),
    ('그냥 틀어 놉니다.', '그냥 틀어 놓습니다.'),
    ('또 물어보십시오!', '또 물어보세요!'),
    ('빌려드립니까?', '빌려드릴까요?'),
    ('그런갑니다.', '그런가 봅니다.'),
)


def formal(text):
    """A line of the tables, slots and particles still in it, at the formal level."""
    def ending(m):
        z = K.register('책'+m[1]+'.', K.FORMAL)
        z = z[1:].rstrip('.')
        return z if z == '입니다' else '['+z+']'
    text = re.sub(r'\[(이(?:요|에요|이요|잖아요|고요|거든요|래요|었어요|네요|죠|지요|었거든요|었고요))\]', lambda m: '입니다' if m[1] == '이요' else ending(m), text)
    text = re.sub(r'\s+', ' ', K.register(text, K.FORMAL)).strip()
    for wrong, right in FORMAL:
        text = text.replace(wrong, right)
    return text


def rows_of(rows, low=False):
    """[(conditions, English, Korean, formal, plain)] of rows as small.py has them. low: they are said to a friend as well (small_pairs.txt)."""
    out = []
    for cond, en, ko, s_en, s_ko, none in rows:
        need, ko = set(s_en) | set(s_ko), aged(ko)
        if need & WITHOUT or set(none) & WITHOUT:
            continue
        out.append((' '.join(cond)+''.join(f' !{{{z}}}' for z in none)+''.join(f' {{{z}}}' for z in sorted(need-set(re.findall(r'\{(\w+)\}', en)+re.findall(r'\{(\w+)\}', ko)))), en, ko, ko if 'a<14' in cond else formal(ko), plain(ko) if low else None))
    return out


def aged(text):
    return text.replace('{age}살', '{age} 살')               # the DLL counts in words, too


def plain(text):
    """The same as said by one who speaks plainly to the other (small_pairs.txt)."""
    text = re.sub(r'\[이요\](?=[.!?]|$)', '', text)
    text = re.sub(r'\[(이(?:에요|잖아요|고요|거든요|래요|었어요|네요|죠|지요|었거든요|었고요))\]', lambda m: '['+K.register('책'+m[1]+'.', K.PLAIN)[1:].rstrip('.')+']', text)
    return K.register(text, K.PLAIN)


def pairs(L):
    """The exchanges of small_pairs.txt, the town's news said plainly, and who speaks plainly to whom."""
    from townsfolk import relations as R
    lines, some = [], []
    for x in S.PAIRS:
        at = len(lines)
        lines += [(who, en, ko, plain(ko)) for who, en, ko in x.lines]
        some.append((x.key, ' '.join(x.cond+tuple('{'+z+'}' for z in x.need)), at, len(x.lines)))
    L.append('const Line2 kPairLines[] = {')
    L += [f'    {{{who}, {lit(en)}, {lit(ko)}, {lit(low) if low != ko else "nullptr"}}},' for who, en, ko, low in lines]
    L.append('};')
    L.append('const Exchange kExchanges[] = {')
    L += [f'    {{"{key}", "{cond}", {at}, {n}}},' for key, cond, at, n in some]
    L.append('};')
    L.append('// of each relation what the two are to each other, and how he speaks: 0 politely, 1 by their ages, 2 plainly')
    two = {name: k for k, v in S.TWO.items() for name in v}
    L.append('const Two kTwo[] = {')
    L += [f'    {{"{two.get(name, "")}", {("high", "ages", "low").index(R.REL[name].call[1])}}},' for name in R.BY_ID]
    L.append('};')


def guests():
    """small_guests.txt: [(npc, how he speaks, [(kind, English, Korean)])], the four levels first."""
    out = []
    for no, row in W._rows('small_guests.txt'):
        if row.startswith('=='):
            who, how = row[2:].split()
            assert how in ('formal', 'polite', 'plain', 'old'), row
            out.append((who, how, []))
        else:
            kind, _, both = row.partition('|')
            en, ko = W._two(both, f'small_guests {no}')
            assert kind.strip() in KINDS and len(ko) <= 120 and len(en) <= 230, row
            out[-1][2].append((kind.strip(), en, ko))
    for who, _, rows in out:
        assert who == '*' or [k for k, _, _ in rows[:4]] == ['name', 'doing', 'life', 'lara'] and sum(k == 'any' for k, _, _ in rows) > 2, who
    return out


def section(name):
    """The rows of a section of the talk files: English ones and Korean ones, each with nothing in the other language."""
    en = [(' '.join(q[0]), q[1]) for q in (TALK.get(name) or COMMON.get(name) or ())]
    ko = [(' '.join(c), aged(t)) for c, t in K.SAY.get(name) or [(q[0], q[2]) for q in COMMON.get(name) or TALK.get(name) or ()]]
    drop = lambda t: set(re.findall(r'\{(\w+)\}', t)) & (WITHOUT | {'place_', 'work', 'work_ko', 'topic', 'call'})
    return [(c, t, None, None, None) for c, t in en if not drop(t)]+[(c, None, t, formal(t), None) for c, t in ko if not drop(t)]


def table():
    rows, L = [], ['// Made by laras_home/world/small_words.py from townsfolk/small*.txt: do not edit.']

    def put(some):
        at = len(rows)
        rows.extend(some)
        return at, len(some)
    topics = []
    for t in S.TOPICS.values():
        if t.to:
            continue
        at, n = put(rows_of(t.rows, t.key == 'news' or t.key.startswith('hint_')))
        topics.append((t.key, t.tone, t.act, t, at, n))
    for name in SECTIONS:
        at, n = put(section(name))
        assert n, name
        topics.append(('.'+name, '', '', None, at, n))
    jobs = []
    for title in sorted(set(S.JOBS)):
        jobs.append((title, *put(rows_of(S.JOBS[title]))))
    backs = []
    for b in S.BACKS.values():
        ask = put(rows_of(b.ask))
        marks = []
        for m, (en, ko) in b.says.items():
            marks.append((m, en, ko, *put(rows_of(b.then[m])), *put(rows_of(b.later.get(m, ())))))
        backs.append((b.key, ' '.join(b.after), ' '.join(b.cond), ask, marks))
    text = lambda t: 'nullptr' if t is None else lit(t)
    L.append(f'constexpr int kRowCount = {len(rows)};')
    L.append('const Row kRows[] = {')
    for cond, en, ko, high, low in rows:
        L.append(f'    {{"{cond}", {text(en)}, {text(ko)}, {text(None if high == ko else high)}{", "+text(low) if low and low != ko else ""}}},')
    L.append('};')

    def pats(some):
        return ', '.join(('=' if whole else '')+'+'.join(terms)+''.join('!'+z for z in nots) for terms, nots, whole in some)
    L.append('const Topic kTopics[] = {')
    for key, tone, act, t, at, n in topics:
        L.append(f'    {{"{key}", "{tone}", "{act}", {lit(pats(t.en) if t else "")}, {lit(pats(t.ko) if t else "")}, {at}, {n}}},')
    L.append('};')
    L.append('const Job kJobs[] = {')
    L += [f'    {{"{title}", {at}, {n}}},' for title, at, n in jobs]
    L.append('};')
    L.append('const Mark kMarks[] = {')
    first = []
    n = 0
    for _, _, _, _, marks in backs:
        first.append((n, len(marks)))
        for m, en, ko, a, b, c, d in marks:
            L.append(f'    {{"{m}", {lit(en)}, {lit(ko)}, {a}, {b}, {c}, {d}}},')
            n += 1
    L.append('};')
    L.append('const Back kBacks[] = {')
    L += [f'    {{"{key}", "{after}", "{cond}", {a}, {k}, {at}, {many}}},' for (key, after, cond, (a, k), _), (at, many) in zip(backs, first)]
    L.append('};')
    L.append('const Question kQuestions[] = {')
    L += [f'    {{"{key}", "{" ".join(cond)}", {lit(en)}, {lit(ko)}}},' for key, cond, en, ko in S.ASKS]
    L.append('};')
    pairs(L)
    L.append('const Said kSaid[] = {')
    first, n = [], 0
    for who, how, some in guests():
        first.append((who, how, n, len(some)))
        n += len(some)
        L += [f'    {{"{kind}", {lit(en)}, {lit(ko)}}},' for kind, en, ko in some]
    L.append('};')
    L.append('const Guest kGuests[] = {')
    L += [f'    {{"{who}", "{how}", {at}, {many}}},' for who, how, at, many in first]
    L.append('};')
    L.append('// the pastimes in the order of the bits in citizens.dat, table TALK')
    L.append('const Doing kDoings[] = {')
    L += [f'    {{"{h}", {lit(en)}, {lit(ko)}, {lit(formal(ko))}}},' for h, (en, ko) in S.DO.items()]
    L.append('};')
    return '\n'.join(L)+'\n'


def cases():
    """Questions and the topic each comes to, for test/city_small_test.cpp."""
    some = [(lang, q) for key, _, en, ko in S.ASKS for lang, q in ((0, en), (1, ko))]
    some += [(1, q) for q in '아 그렇구나|ㅋㅋㅋ|진짜요?|저 텔레비전에서 봤어요?|텔레비전 뭐 봐요?|전쟁 때 얘기 해 주세요|제 책 읽어 보셨어요?|화장실 어디예요?|도서관이 어디예요?|요즘 어떻게 지내세요?|밥 먹었어요?|오늘 며칠이에요?|피곤해 보이세요|저 이집트 가요|총소리 들었어요?|괜찮아요?|이름이 뭐예요?'.split('|')]
    some += [(0, q) for q in "Really?|Oh, I see|That's funny|What's on television?|Where is the library?|You look tired|Lend me some money|I'm hungry|What's your name?|Have you read my book?|Did you hear a shot?|How are you keeping?".split('|')]
    L = ['// Made by laras_home/world/small_words.py: do not edit.', 'const struct { bool ko; const wchar_t* question; const char* key; bool plain; } kCases[] = {']
    for lang, q in some:
        t, _, plain = S.matched(q, 'ko' if lang else 'en')
        L.append(f'    {{{"true" if lang else "false"}, {lit(q)}, "{t.key if t else ""}", {"true" if plain and t else "false"}}},')
    L.append('};')
    return '\n'.join(L)+'\n'


def main():
    test = OUT.parent.parent/'test'/'city_small_cases.inl'
    if '--check' in sys.argv:
        same = OUT.read_text(encoding='ascii') == table() and test.read_text(encoding='ascii') == cases()
        print('city_small_words.inl is', 'up to date' if same else 'OLD: run small_words.py')
        return int(not same)
    OUT.write_text(table(), encoding='ascii', newline='\n')
    test.write_text(cases(), encoding='ascii', newline='\n')
    print(OUT.name, OUT.stat().st_size, 'bytes')
    return 0


if __name__ == '__main__':
    assert particles
    sys.exit(main())
