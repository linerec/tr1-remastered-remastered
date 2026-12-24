"""The longer texts of the rooms as tables for the game:  python -B -I run.py words_b

rooms_books.txt -> src/book_words.inl, rooms_paper.txt -> src/paper_words.inl. A line is  key | English | Korean , or for the
paper also a heading  == key  under which several of them stand. ASCII only comes out: every other letter as \\u."""
import sys
from pathlib import Path

HERE = Path(__file__).parent
SRC = HERE.parent.parent/'src'


def quoted(s):
    out = ''
    for c in s.strip():
        if c == '"':
            out += '\\"'
        elif ord(c) < 128:
            out += c                                          # \n stays what it is in a C string
        else:
            assert ord(c) < 0x10000, c
            out += f'\\u{ord(c):04x}'
    return f'L"{out}"'


def table(txt, inl, name):
    rows, seen = [], set()
    for i, line in enumerate((HERE/txt).read_text(encoding='utf8').splitlines(), 1):
        if not line.strip() or line.startswith('#'):
            continue
        p = line.split('|')
        assert len(p) == 3, f'{txt} {i}: {line[:80]}'
        key = p[0].strip()
        assert key not in seen, f'{txt} {i}: {key} twice'
        assert p[1].strip() and p[2].strip(), f'{txt} {i}: empty'
        seen.add(key)
        rows.append(f'    {{"{key}", {quoted(p[1])},\n        {quoted(p[2])}}},')
    text = f'// Written by laras_home/city/words_b.py from {txt}: change that.\nstruct {name}Row {{ const char* key; const wchar_t* en; const wchar_t* ko; }};\nconst {name}Row k{name}[] = {{\n'+'\n'.join(rows)+'\n};\n'
    text.encode('ascii')
    (SRC/inl).write_bytes(text.encode('ascii'))
    print(f'{inl}: {len(rows)} texts')
    return seen


if __name__ == '__main__':
    table('rooms_books.txt', 'book_words.inl', 'Book')
    if (HERE/'rooms_paper.txt').exists():
        table('rooms_paper.txt', 'paper_words.inl', 'Paper')
    sys.exit(0)
