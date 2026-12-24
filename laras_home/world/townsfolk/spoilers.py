"""What a model may not say of Lara: names out of chapters she has not finished (exploits.txt, `names:`; the bits are fame::Chapter's).

    spoils(text, finished)      the first such name in the text, '' if there is none
"""
import re
from functools import lru_cache
from pathlib import Path


# city_fame.h's order, which is not the file's; `home` and `before` are there as HomeAgain and Before
CHAPTERS = 'peru greece egypt atlantis cat hive wall venice rig tibet xian home mask vegas india pacific london nevada antarctica hallows artifact before'.split()
BEFORE = 1 << CHAPTERS.index('before')                      # what she did before the games: always finished


@lru_cache(None)
def _names():
    """[(bit, [English], [Korean])], one a chapter."""
    out = []
    path = Path(__file__).with_name('exploits.txt')
    for line in path.read_text(encoding='utf8').splitlines() if path.exists() else ():
        if line.startswith('== '):
            name = line[3:].split('|')[0].strip()
            out.append((1 << CHAPTERS.index(name) if name in CHAPTERS else BEFORE, [], []))
        elif line.startswith('names:') and out:
            for pair in line[6:].split(','):
                en, _, ko = (w.strip() for w in pair.partition('='))
                out[-1][1].extend([en] if en else [])
                out[-1][2].extend([ko] if ko else [])
    return out


def spoils(text, finished=BEFORE, asked=''):
    """asked: what she has said herself, for a name out of her own mouth gives nothing away."""
    low, own = text.casefold(), asked.casefold()
    for bit, en, ko in _names():
        if (finished | BEFORE) & bit:
            continue
        for w in en:
            if re.search(rf'\b{re.escape(w.casefold())}\b', low) and w.casefold() not in own:
                return w
        for w in ko:
            if w in text and w not in asked:
                return w
    return ''
