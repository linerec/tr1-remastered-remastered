# menu_words.txt -> src/menu_words.inl, and what the menus' sources say that has no Korean yet.
#   python -B tools/menu_words.py          writes the include, prints what is missing or no longer used; exit 1 if anything is
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', 'src')


def words():
    out, cur = [], None
    for n, line in enumerate(open(os.path.join(HERE, 'menu_words.txt'), encoding='utf8'), 1):
        line = line.rstrip('\n')
        if line.startswith('#') or not line.strip():
            continue
        tag, text = line[0], line[2:]
        assert tag in '=ek' and line[1] == ' ', 'line %d: %r' % (n, line)
        if tag == '=':
            cur = [text, None, None]
            out.append(cur)
        else:
            cur['=ek'.index(tag)] = text
    seen = {}
    for w in out:
        assert w[2], 'no Korean: ' + w[0]
        assert w[0] not in seen, 'twice: ' + w[0]
        assert max([int(q) for q in re.findall(r'#(\d)', w[2])] + [w[2].count('#')]) <= w[0].count('#'), 'numbers: ' + w[0]
        seen[w[0]] = w
    return out


def c(s):
    if s is None:
        return 'nullptr'
    return 'L"' + ''.join('\\"' if q == '"' else '\\\\' if q == '\\' else q if ord(q) < 128 else '\\u%04x' % ord(q) for q in s) + '"'


def literals(s):                        # wide strings of a piece of source, adjacent ones joined
    s = re.sub(r'(?m)//[^\n"]*$', '', s)
    out, cur = [], None
    for m in re.finditer(r'\s+|L"((?:[^"\\]|\\.)*)"|"(?:[^"\\]|\\.)*"|\'(?:[^\'\\]|\\.)*\'|.', s, re.S):
        t = m.group()
        if t.isspace():
            continue
        if t.startswith('L"'):
            cur = (cur or '') + m.group(1)
        elif cur is not None:
            out.append(cur)
            cur = None
    return [re.sub(r'\\u([0-9a-fA-F]{4})', lambda m: chr(int(m.group(1), 16)), x).replace('\\"', '"').replace('\\\\', '\\') for x in out]


def said():                             # what the menus can show
    def read(f):
        return open(os.path.join(SRC, f), encoding='utf8').read()

    def part(f, a, b):
        s = read(f)
        i = s.index(a)
        return s[i:s.index(b, i)]
    out = []
    out += literals(part('menu.cpp', 'const wchar_t kExplore[]', 'struct Feat {'))
    out += literals(part('menu.cpp', 'kCheats[] = {', 'Mod* g_cheat[8]'))
    out += literals(part('menu.cpp', 'const wchar_t kNoRock[]', '// ------'))
    out += literals(part('menu.cpp', 'void hub_status(', 'void start_choose'))
    out += literals(part('menu.cpp', 'void build_view(', '// The shaders\' progress as last drawn'))
    out += literals(read('road_checks.h'))
    out += [x for x in literals(read('warps.h'))]
    out += literals(read('menu_draw.cpp'))
    wheel = read('wheel.cpp')
    for a, b in (('const KindDef kKinds', '};'), ('const wchar_t* name_of(', 'enum Button'), ('const ButtonDef kButtons', '};'), ('void slot_count_text(', '// Middle of ring slot'), ('            wchar_t state[32];', 'wchar_t title[64]')):
        i = wheel.index(a)
        out += literals(wheel[i:wheel.index(b, i)])
    rock = read('rock.cpp')
    for a in re.findall(r'const wchar_t\* const (k\w+Label)\[', rock):
        i = rock.index('const wchar_t* const ' + a + '[')
        out += literals(rock[i:rock.index(';', i)])
    i = rock.index('const ValueRow kValues[]')
    out += literals(rock[i:rock.index('constexpr int kValueRows', i)])
    i = rock.index('void rock_panel_row(int panel, int i, RockRowInfo* r) {')
    out += literals(rock[i:rock.index('void rock_panel_step(', i)])
    film = read('film_panel.cpp')
    out += literals(film[film.index('const wchar_t* const kShown'):film.index('}  // namespace\n')])+literals(film[film.index('switch (at.what)'):film.index('void film_panel_step(')])
    ai = read('ai_panel.cpp')
    out += literals(ai[ai.index('void row_info('):ai.index('int ai_panel_rows()')])
    out += literals(part('ai_panel.cpp', 'const wchar_t* const kLanguage[3]', '\n\n'))
    out += literals(re.sub(r'(?m)^.*(--|chat/completions|TRR_WORLD).*$', '', read('ai_companion.h')))
    return out


NOT_WORDS = re.compile(r'([A-Z]|v|%\w+|MButton|map|dash|flare|wheel|TRR|TRR  v|\{.*\}|[a-z]+_?[a-z_]*=?|[A-Z_]+_KEY|Palatino.*|Book Antiqua|Georgia|'
                       r'Times New Roman|Segoe UI.*|Malgun Gothic|Gulim|Tahoma|Arial|Enter|ready  |small_medi|large_medi|m16|image/png|gemini|claude|http.*|\W*|(\\x[0-9A-F]{4})+(%d)?|\\n|'
                       r'Mon|Tue|Wed|Thu|Fri|Sat|Sun|Jan|Feb|Mar|Apr|May|June|July|Aug|Sept|Oct|Nov|Dec)\Z')


def main():
    sys.stdout.reconfigure(encoding='utf8')
    w = words()
    with open(os.path.join(SRC, 'menu_words.inl'), 'w', encoding='ascii', newline='\n') as f:
        f.write('// Made by tools/menu_words.py from tools/menu_words.txt: do not edit.\n')
        for a, e, k in w:
            f.write('{%s, %s, %s},\n' % (c(a), c(e), c(k)))
    have = {re.sub(r'\d+(\.\d+)?', '#', a): 0 for a, _, _ in w}
    missing = []
    for x in said():
        k = re.sub(r'%\.?\d*[lh]*[dsufc]', lambda m: m.group() if m.group() == '%s' and x in have else '#', x)
        k = re.sub(r'%%', '%', re.sub(r'\d+(\.\d+)?', '#', k))
        if k in have:
            have[k] = 1
        elif x in have:
            have[x] = 1
        elif any(re.fullmatch(re.escape(h).replace(r'\*', '.*').replace(r'\#', '.*'), k) for h in have if '*' in h):
            pass
        elif re.search(r'[A-Za-z]', re.sub(r'%\.?\d*[lh]*[dsufc]', '', x)) and not NOT_WORDS.match(x):
            missing.append(x)
    for x in dict.fromkeys(missing):
        print('no Korean:', x)
    for x, u in have.items():
        if not u and '*' not in x:
            print('not used:', x)
    print('%d words' % len(w))
    return 1 if missing else 0


if __name__ == '__main__':
    sys.exit(main())
