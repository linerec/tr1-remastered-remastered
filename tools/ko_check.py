"""Reads every Korean sentence a player can meet and names what an editor would stop at.

    python -B tools/ko_check.py              faults: misspellings, names written two ways, particles after filled-in names, raw letters in C++; exit 1 if there are any
    python -B tools/ko_check.py marks [N]    marks of translated Korean: for the eye, N lines of each kind
    python -B tools/ko_check.py count        how much Korean stands where

The names are those of docs/names.ko.md: a table with the column "not" for the spellings that are wrong."""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HAN = re.compile(r'[가-힣]')
ESC = re.compile(r'\\u([0-9a-fA-F]{4})')
# Made from the texts beside them, or not for players.
SKIP = re.compile(r'(^|/)(test_\w+|play_week|objnames|kits)\.py$|^docs/|^test/|\.inl$(?<!town_editor\.inl)(?<!city_relations\.inl)|_words\.inl$|README|SPEECH\.md|^tools/(?!menu_words\.txt)')
KEEP = re.compile(r'^src/\w+\.(inl|cpp|h)$')
WORDS_INL = re.compile(r'^src/(\w*words|fame_\w+|year_(boards|days|months)|minds_(deeds|cards))\.inl$')

# word : what is right (for the eye); every one of these is wrong wherever it stands
WRONG = {
    r'할께|갈께|줄께|볼께|올께|을께': '-ㄹ게', r'어떻해': '어떡해', r'(?<![가-힣])몇일': '며칠', r'왠만|왠일|왠지로': '웬만, 웬일', r'웬지': '왠지', r'설겆이': '설거지',
    r'금새': '금세', r'오랫만': '오랜만', r'희안': '희한', r'(?<![가-힣])않되|(?<![가-힣])않돼': '안 되/돼', r'되요|되서(?![는])': '돼요, 돼서', r'됬': '됐', r'뵈요': '봬요', r'(?<![가-힣])바램(?![가-힣])': '바람',
    r'어짜피': '어차피', r'일부로 ': '일부러', r'곰곰히|깨끗히|일일히|틈틈히': '-이', r'(?<![가-힣])구지 ': '굳이', r'문안하': '무난', r'역활': '역할', r'제작년': '재작년', r'통채': '통째', r'재털이': '재떨이',
    r'삼가해': '삼가', r'잊혀진|잊혀졌|쓰여진|쓰여졌|불리워|보여집|보여진|되어지|되어졌|믿겨지': '겹친 피동', r'하였다가는것': '', r'넓다랗': '널따랗', r'베게': '베개', r'찌게(?![가-힣])': '찌개', r'육계장': '육개장',
    r'한 번 (해|가|와|먹어|들어|만나|읽어|찾아|물어|써|들러|불러) ?(보|봐|봤|볼|보세|보시)': '한번 (시험 삼아)', r'\.\.\.\.|…\.\.': '말줄임표', r'  +(?=[가-힣]{2,}[^|]*$)(?<=[가-힣]  )': '빈칸 둘',
}
# for the eye: often right, often a trace of English
MARKS = {
    '당신': r'당신', '그녀': r'그녀(?!석)', '그것/이것': r'(?<![가-힣])(그것|이것)(은|이|을|들)', '에 대해': r'에 대(해|한|하여)', '~하는 것': r'는 것(이|은|을|입|이다)', '에 의해': r'에 의(해|한)',
    '가지고 있': r'(을|를) 가지고 있', '무엇보다': r'무엇보다', '~중 하나': r'중 (하나|한 명)', '~적으로': r'[가-힣]적으로', '하나의': r'(?<![가-힣])하나의|(?<![가-힣])한 (잔|명|개|대)의', '줄표': r'[가-힣.,] ?[—–] ?[가-힣]|[가-힣] - [가-힣]',
    '~들이 많은': r'들이 많', '매우': r'(?<![가-힣])매우 ', '~지 않을 수': r'지 않을 수', '~로부터': r'로부터', '~에게서': r'에게서', '를 위해': r'(을|를) 위(해|한)', '모든': r'(?<![가-힣])모든 ', '저녁입니다': r'(저녁|아침|오후|밤)입니다, ',
    '-ㄹ 것입니다': r'[가-힣] 것입니다', '즐거운 시간': r'즐거운 시간|좋은 하루|행운을', '쉼표 겹침': r'(면|고|서|데|니), [^,]{2,14}, [^,]{2,14}, ', '-군(요)': r'[가-힣]군[.!]',
}
LEVEL = {'합쇼': r'(습니다|습니까|십시오|입니다|입니까|ㅂ니다)[.!?…]', '해요': r'[가-힣](요|죠)[.!?…]'}


def there(*where):
    """The files of the tree, those git has not been told of as well: a new one is where a fault is likeliest."""
    names = subprocess.run(['git', '-C', str(ROOT), 'ls-files', '-co', '--exclude-standard', *where], capture_output=True, text=True, encoding='utf8').stdout.split('\n')
    return [n for n in dict.fromkeys(names) if n and (ROOT / n).is_file()]


def files():
    for n in there():
        if not n.endswith(('.txt', '.quest', '.film', '.reel', '.json', '.py', '.cpp', '.inl', '.h', '.ini')): continue
        if n.startswith('laras_home/city/web') or WORDS_INL.search(n) or n == 'tools/ko_check.py': continue
        if SKIP.search(n) and not KEEP.search(n): continue
        yield n


def lines():
    for n in files():
        try: text = (ROOT / n).read_text('utf8')
        except UnicodeDecodeError: continue
        for i, l in enumerate(text.split('\n'), 1):
            if '\\u' in l: l = ESC.sub(lambda m: chr(int(m.group(1), 16)), l)
            if HAN.search(l) and not l.lstrip().startswith(('#', ';', '//')): yield n, i, l


def raw():
    """Letters written as they are in the C++ sources: the compiler takes them for others, and the player sees broken signs. They have to be \\u escapes."""
    for n in there('src'):
        if not n.endswith(('.cpp', '.inl', '.h')): continue
        for i, l in enumerate((ROOT / n).read_bytes().split(b'\n'), 1):
            if any(c > 127 for c in l): yield n, i


def names():
    """[(right, wrong spellings)] out of the table."""
    out = []
    p = ROOT / 'docs' / 'names.ko.md'
    if not p.exists(): return out
    for l in p.read_text('utf8').split('\n'):
        c = [x.strip() for x in l.strip().strip('|').split('|')]
        if len(c) >= 3 and l.startswith('|') and c[2] and not set(c[2]) <= set('- ') and c[2] != 'not':
            out.append((c[1], [w.strip() for w in c[2].split(',')]))
    return out


def part(l, m, wide=46):
    a, b = max(0, m.start() - wide), min(len(l), m.end() + wide)
    return ('…' if a else '') + l[a:b].strip() + ('…' if b < len(l) else '')


def main():
    what = sys.argv[1] if len(sys.argv) > 1 else ''
    all_ = list(lines())
    if what == 'count':
        n = {}
        for f, _, l in all_: n[f] = n.get(f, 0) + len(HAN.findall(l))
        for f, k in sorted(n.items(), key=lambda x: -x[1]): print('%7d  %s' % (k, f))
        print(sum(n.values())); return 0
    if what == 'marks':
        most = int(sys.argv[2]) if len(sys.argv) > 2 else 12
        only = sys.argv[3] if len(sys.argv) > 3 else ''
        for name, r in MARKS.items():
            if only and only != name: continue
            hits = [(f, i, part(l, m)) for f, i, l in all_ for m in [re.search(r, l)] if m]
            by = {}
            for f, _, _ in hits: by[f] = by.get(f, 0) + 1
            print('== %s: %d   %s' % (name, len(hits), ', '.join('%s %d' % (f.split('/')[-1], k) for f, k in sorted(by.items(), key=lambda x: -x[1])[:7])))
            for f, i, t in hits[:most]: print('   %s:%d  %s' % (f.split('/')[-1], i, t))
        return 0
    bad = 0
    table = names()
    for f, i in raw():
        bad += 1; print('%s:%d: raw letters, the compiler breaks them: write \\u escapes' % (f, i))
    for f, i, l in all_:
        for r, right in WRONG.items():
            for m in re.finditer(r, l):
                bad += 1; print('%s:%d: %s: %s' % (f, i, right or m.group(0), part(l, m, 24)))
        for right, wrongs in table:
            for w in wrongs:
                for m in re.finditer(r'(?<![가-힣])' + re.escape(w), l):
                    bad += 1; print('%s:%d: %s, not %s: %s' % (f, i, right, w, part(l, m, 24)))
    print('%d Korean lines, %d faults' % (len(all_), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf8')
    sys.exit(main())
