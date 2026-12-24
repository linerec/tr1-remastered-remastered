"""What one calls one's own family in Korean: by one's own sex, by who is older, and by the side of the family the way goes over.

    word(web, a, b, name)       '우리 외삼촌', '제 처형': what b is to a, to stand before '이에요'; None if the way is not to be found
web is relations.Web. The word depends on both of them, so relations.txt cannot have it; relations.py asks here, and keeps the number of the
word with every fact of the family (citizens.dat, KINW).
"""
OUR, MY = '우리 ', '제 '
KIN = ('married_to', 'partner_of', 'parent_of', 'child_of', 'step_parent_of', 'step_child_of', 'grandparent_of', 'grandchild_of', 'sibling_of', 'half_sibling_of', 'uncle_of', 'nephew_of', 'cousin_of',
       'parent_in_law_of', 'child_in_law_of', 'sibling_in_law_of', 'ex_of', 'widow_of')


def sex(web, r):
    return web.P[r]['sex'] if isinstance(r, int) else web.F.bare(r)[4]


def born(web, r):
    return web.P[r]['b'] if isinstance(r, int) else f'{web.F.bare(r)[5]:04d}-07-01'


def older(web, a, b):
    """Is a older than b? Twins: the one with the lower number came first."""
    x, y = (born(web, a), str(a)), (born(web, b), str(b))
    return x < y


def rows(web, a, *words):
    """Those who are a's mother, brother ..., in or out of the town, by a's own list."""
    return [r if isinstance(r, int) else r for w, r in web.P[a]['kin'] if w in words and not isinstance(r, list)] if isinstance(a, int) else []


def parents(web, a):
    return rows(web, a, 'mother', 'father')


def brothers(web, a):
    return rows(web, a, 'brother', 'sister', 'half_brother', 'half_sister')


def mates(web, a, *more):
    return rows(web, a, 'wife', 'husband', *more)


def related(web, a, b):
    """Are a and b brothers and sisters, by the list of whichever of them lives here?"""
    return b in brothers(web, a) or a in brothers(web, b)


def sibling(web, a, b):
    """형 누나 남동생 여동생, or 오빠 언니 남동생 여동생: of a's own."""
    f = sex(web, b) == 'f'
    if older(web, b, a):
        return ('누나' if f else '형') if sex(web, a) == 'm' else ('언니' if f else '오빠')
    return '여동생' if f else '남동생'


def side(web, a, test):
    """The sex of that parent of a of whom the test is true: 'f' over the mother, 'm' over the father."""
    return next((sex(web, p) for p in parents(web, a) if test(p)), None)


def grand(web, a, b):
    """The parent of a who is b's child; for those out of town the sheet has it."""
    for x, y in ((a, b), (b, a)):
        if isinstance(x, int) and y in web.P[x].get('side', ()):
            return web.P[x]['side'][y]
    return side(web, a, lambda p: b in parents(web, p) or p in rows(web, b, 'son', 'daughter'))


def uncle(web, a, b):
    f = sex(web, b) == 'f'
    for p in parents(web, a):
        mother = sex(web, p) == 'f'
        if related(web, p, b):                              # by blood
            if mother:
                return '이모' if f else '외삼촌'
            if f:
                return '고모'
            return '큰아버지' if older(web, b, p) else '작은아버지' if mates(web, b) else '삼촌'
        for m in mates(web, b, 'partner'):                  # by marriage
            if related(web, p, m):
                if mother:
                    return '외숙모' if f else '이모부'
                if not f:
                    return '고모부'
                return '큰어머니' if older(web, m, p) else '작은어머니'
    return None


def cousin(web, a, b):
    f = sex(web, b) == 'f'
    if not older(web, b, a):
        return '사촌 여동생' if f else '사촌 동생'
    return '사촌 '+sibling(web, a, b)


def by_marriage(web, a, b):
    """Brothers and sisters of the one he married, and those his own married."""
    man, f = sex(web, a) == 'm', sex(web, b) == 'f'
    for m in mates(web, a):
        if related(web, m, b):
            up = older(web, b, m)
            if man:
                return MY+(('처형' if up else '처제') if f else '처남')
            return OUR+('시누이' if f else '아주버님' if up else '시동생' if mates(web, b) else '도련님')
    for x in brothers(web, a)+[y for y in mates(web, b) if related(web, a, y)]:
        if x in mates(web, b) or b in mates(web, x):
            up = older(web, x, a)
            if f:
                return OUR+(('형수님' if up else '제수씨') if man else '올케언니' if up else '올케')
            return OUR+(('매형' if up else '매제') if man else '형부' if up else '제부')
    for m in rows(web, a, 'partner'):                       # not married: said by the person
        if related(web, m, b):
            return '같이 사는 사람의 '+sibling(web, m, b)
    for x in brothers(web, a)+rows(web, b, 'partner'):
        if related(web, a, x) and (x in rows(web, b, 'partner') or b in rows(web, x, 'partner')):
            w = sibling(web, a, x)
            return OUR+w+('랑' if w in ('누나', '언니', '오빠') else '이랑')+' 같이 사는 사람'
    return None


def word(web, a, b, name):
    """What b is to a, who is `name` b (a parent_of b: his daughter)."""
    f = sex(web, b) == 'f'
    young = isinstance(a, int) and web.age[a] < 30
    if name == 'married_to':
        return MY+('아내' if f else '남편')
    if name == 'partner_of':
        return '저랑 같이 사는 사람'
    if name == 'widow_of':
        return '먼저 간 '+('아내' if f else '남편')
    if name == 'ex_of':
        wed = isinstance(a, int) and any(w in ('ex_wife', 'ex_husband') and r == b for w, r in web.P[a]['kin'])
        return MY+('전처' if f else '전남편') if wed else '전에 같이 살던 사람'
    if name == 'child_of':
        return OUR+(('엄마' if young else '어머니') if f else '아빠' if young else '아버지')
    if name == 'parent_of':
        return OUR+('딸' if f else '아들')
    if name == 'step_child_of':
        return OUR+(('새엄마' if young else '새어머니') if f else '새아빠' if young else '새아버지')
    if name == 'step_parent_of':
        for m in mates(web, a, 'partner'):
            if m in parents(web, b):
                who = MY+('아내' if sex(web, m) == 'f' else '남편') if m in mates(web, a) else '같이 사는 사람'
                return who+'의 '+('딸' if f else '아들')
        return None
    if name == 'sibling_of':
        return OUR+sibling(web, a, b)
    if name == 'half_sibling_of':
        mothers = lambda x: {p for p in parents(web, x) if sex(web, p) == 'f'}
        return ('아버지가 다른 ' if mothers(a) & mothers(b) else '어머니가 다른 ')+sibling(web, a, b)
    if name == 'grandchild_of':
        s = grand(web, a, b)
        return OUR+('외' if s == 'f' else '')+('할머니' if f else '할아버지') if s else None
    if name == 'grandparent_of':
        s = grand(web, b, a)
        return OUR+('외' if s == 'f' else '')+('손녀' if f else '손자') if s else None
    if name == 'nephew_of':
        w = uncle(web, a, b)
        return OUR+w if w else None
    if name == 'uncle_of':
        return OUR+'조카'
    if name == 'cousin_of':
        return OUR+cousin(web, a, b)
    if name == 'child_in_law_of':
        if any(b in parents(web, m) for m in mates(web, a)):
            return OUR+(('시어머니' if f else '시아버지') if sex(web, a) == 'f' else '장모님' if f else '장인어른')
        if any(b in parents(web, m) for m in rows(web, a, 'partner')):
            return '같이 사는 사람의 '+('어머니' if f else '아버지')
        return None
    if name == 'parent_in_law_of':
        if any(a in parents(web, m) for m in mates(web, b)):
            return OUR+('며느리' if f else '사위')
        x = next((m for m in rows(web, b, 'partner') if a in parents(web, m)), None)
        return OUR+('딸이랑' if sex(web, x) == 'f' else '아들이랑')+' 같이 사는 사람' if x is not None else None
    if name == 'sibling_in_law_of':
        return by_marriage(web, a, b)
    return None
