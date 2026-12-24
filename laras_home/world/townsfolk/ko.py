"""Korean that fits the word before it: particles after names, and the three levels a stranger is spoken to in."""
import re

PAIRS = {'은': ('은', '는'), '이': ('이', '가'), '을': ('을', '를'), '과': ('과', '와'), '이랑': ('이랑', '랑'), '으로': ('으로', '로'), '이에요': ('이에요', '예요'), '이었어요': ('이었어요', '였어요'),
         '아': ('아', '야'), '이라': ('이라', '라'), '이나': ('이나', '나'), '이라고': ('이라고', '라고'), '이요': ('이요', '요'), '으로요': ('으로요', '로요'), '도': ('도', '도'), '의': ('의', '의'), '에': ('에', '에'), '에는': ('에는', '에는'), '인데': ('인데', '인데'),
         '이면': ('이면', '면'), '이래요': ('이래요', '래요'), '이라는': ('이라는', '라는'), '이라던가': ('이라던가', '라던가'), '이라니': ('이라니', '라니'), '이라면': ('이라면', '라면'), '인데요': ('인데요', '인데요'), '이죠': ('이죠', '죠'), '이었죠': ('이었죠', '였죠'), '이었는데': ('이었는데', '였는데'), '이었거든요': ('이었거든요', '였거든요'),
         '이거든요': ('이거든요', '거든요'), '이던': ('이던', '던'), '이고': ('이고', '고'), '이고요': ('이고요', '고요'), '이어야': ('이어야', '여야')}
DIGIT = {'0': 21, '1': 8, '2': 0, '3': 16, '4': 0, '5': 0, '6': 1, '7': 8, '8': 8, '9': 0}
_MARK = re.compile(r'\[('+'|'.join(sorted(PAIRS, key=len, reverse=True))+r'|이[가-힣]+)\]')


def final(word):
    """The closing consonant of a word as it is said: 0 none, 8 l."""
    for c in reversed(word):
        if '가' <= c <= '힣':
            return (ord(c)-0xac00) % 28
        if c in DIGIT:
            return DIGIT[c]
        if c.isalpha():
            return 0 if c.lower() in 'aeiouyrw' else 8 if c.lower() == 'l' else 4
    return 0


TENS = ('', '열', '스물', '서른', '마흔', '쉰', '예순', '일흔', '여든', '아흔')
ONES = ('', '한', '두', '세', '네', '다섯', '여섯', '일곱', '여덟', '아홉')


def count(n):
    """A number before a thing that is counted in Korean: 예순한 (살)."""
    return str(n) if not 0 < n < 100 else '스무' if n == 20 else TENS[n//10]+ONES[n % 10]


def ages(text):
    """'61살이에요' -> '예순한 살이에요', '4명' -> '네 명': nobody says the figure."""
    return re.sub(r'(?<![\d,.])(\d{1,2}) ?(살|명|통|달(?!러)|마리|켤레|그루|송이|가지|군데|상자|개(?![월국년]))(?!리기)', lambda m: count(int(m[1]))+' '+m[2] if int(m[1]) else m[0], text)


def particles(text):
    def put(m):
        k = final(text[:m.start()])
        a, b = PAIRS.get(m[1]) or (m[1], re.sub('^었', '였', m[1][1:]))     # '[이라던데요]': any other ending of 'to be'
        if m[1] in ('으로', '으로요') and k == 8:
            return b
        return a if k else b
    # one by one, for a particle may follow a particle
    while True:
        m = _MARK.search(text)
        if not m:
            return text
        text = text[:m.start()]+put(m)+text[m.end():]


_OWN = {'물었': '물으셨', '들었': '들으셨', '걸었': '걸으셨', '있었': '계셨', '먹었': '드셨', '말했': '말씀하셨', '했': '하셨'}


def of_you(text):
    """'라라가 장터를 뚫고 달렸다' -> '장터를 뚫고 달리셨': what somebody did, said to her face, before an ending. '' if she is not the one who does it."""
    m = re.match(r'라라(?:가|는) (.*?)([가-힣]+)다\.?$', text)
    if not m or '라라' in m[1] or '죽' in m[1]+m[2] or re.search(r'데 .*[은는이가] ', m[1]):
        return ''
    head, w = re.sub(r'(?<=[가-힣])와 (?!함께|같이)', '랑 ', m[1]), m[2]
    if w in ('있', '없'):
        return ''
    if w in _OWN:
        return head+_OWN[w]
    a, b, c = _syll(w[-1])
    if c != 20:                                             # not in the past
        return ''
    if w[-1] == '했':
        return head+w[:-1]+'하셨'
    if w[-1] in '었았':
        n = _syll(w[-2])
        return head+w[:-2]+(w[-2] if not n[2] else _make(n[0], n[1], 0) if n[2] == 8 else w[-2]+'으')+'셨'
    b = {6: 20, 9: 8, 14: 13, 10: 11}.get(b, b)             # yeo: i, wa: o, wo: u, wae: oe
    return head+w[:-1]+_make(a, b, 0)+'셨'


# ---- levels: 0 haeyo as written, 1 hapsyo, 2 the plain speech of the old to the young
FORMAL = {'해요': '합니다', '돼요': '됩니다', '가요': '갑니다', '와요': '옵니다', '봐요': '봅니다', '줘요': '줍니다', '몰라요': '모릅니다', '알아요': '압니다', '살아요': '삽니다', '써요': '씁니다', '만나요': '만납니다', '나요': '납니다',
          '사요': '삽니다', '자요': '잡니다', '서요': '섭니다', '파요': '팝니다', '커요': '큽니다', '아파요': '아픕니다', '놀아요': '놉니다', '들어요': '듭니다', '물어요': '묻습니다', '걸어요': '걷습니다', '달라요': '다릅니다', '불러요': '부릅니다',
          '빨라요': '빠릅니다', '떠나요': '떠납니다', '보내요': '보냅니다', '지내요': '지냅니다', '내요': '냅니다', '새요': '샙니다', '깨요': '깹니다', '쉬워요': '쉽습니다', '추워요': '춥습니다', '무거워요': '무겁습니다', '어려워요': '어렵습니다',
          '피워요': '피웁니다', '채워요': '채웁니다', '배워요': '배웁니다', '싸워요': '싸웁니다', '태워요': '태웁니다', '키워요': '키웁니다', '세워요': '세웁니다', '남아요': '남습니다', '아니에요': '아닙니다', '이에요': '입니다', '예요': '입니다',
          '떨어져요': '떨어집니다', '필요해요': '필요합니다', '세요': '세요', '네요': '네요', '군요': '군요', '거든요': '거든요', '걸요': '걸요', '대요': '대요', '래요': '래요', '고요': '고요', '아세요': '아십니까', '계세요': '계십니다', '하세요': '하십니다', '거예요': '겁니다', '말아요': '마십시오', '지어요': '짓습니다', '기워요': '깁습니다', '그어요': '긋습니다',
          '더워요': '덥습니다', '매워요': '맵습니다', '가벼워요': '가볍습니다', '고마워요': '고맙습니다', '그리워요': '그립습니다', '아까워요': '아깝습니다', '누워요': '눕습니다', '구워요': '굽습니다', '주워요': '줍습니다', '가까워요': '가깝습니다',
          '무서워요': '무섭습니다', '반가워요': '반갑습니다', '더러워요': '더럽습니다', '즐거워요': '즐겁습니다', '괴로워요': '괴롭습니다'}
_KEEP = ('까 봐요', '세요', '네요', '군요', '거든요', '걸요', '대요', '래요', '고요', '어서요', '아서요', '라서요', '는데요', '은데요', '인데요', '지만요', '니까요', '려고요', '까지요', '이요', '던데요', '면요', '까요', '나요?', '든요', '텐데요', '재요', '다고요', '게요', '서요')
_END = re.compile(r'([가-힣]+요)(?=[.?!…,]?(?:\s|$|’))')


def _syll(c):
    n = ord(c)-0xac00
    return n//588, n//28 % 21, n % 28


def _make(a, b, c):
    return chr(0xac00+a*588+b*28+c)


def _formal(word):
    for k in _KEEP:
        if word.endswith(k):
            return word
    for n in range(min(len(word), 5), 1, -1):
        if word[-n:] in FORMAL:
            return word[:-n]+FORMAL[word[-n:]]
    if word.endswith(('어요', '아요')) and len(word) > 2:
        a, b, c = _syll(word[-3])
        if c and c != 8:
            return word[:-2]+'습니다'
        if c == 8:                                          # dol-a-yo: the l falls out
            return word[:-3]+_make(a, b, 17)+'니다'
        if not c and word[-2] == '어':                       # ttwi-eo-yo
            return word[:-3]+_make(a, b, 17)+'니다'
    a, b, c = _syll(word[-2])
    short = {6: 20, 14: 13, 9: 8, 1: 1}.get(b)              # yeo, wo, wa, ae
    if c == 0 and short is not None:
        return word[:-2]+_make(a, short, 17)+'니다'
    return word


def _plain(word):
    if word.endswith('아니에요'):
        return word[:-4]+'아니야'
    if word.endswith('이에요'):
        return word[:-3]+'이야'
    if word.endswith('예요'):
        return word[:-2]+'야'
    if word.endswith('주세요'):
        return word[:-3]+'주게'
    if word.endswith('보세요'):
        return word[:-3]+'보게'
    if word.endswith('하세요'):
        return word[:-3]+'하게'
    if word.endswith('으세요'):
        return word[:-3]+'으시게'
    if word.endswith('세요'):
        return word[:-2]+'시게'
    if word.endswith(('거요', '이요')):
        return word[:-1]+'지'
    return word[:-1]


def level(text, how):
    if not how:
        return text
    text = text.replace('안녕하세요', '안녕하십니까' if how == 1 else '안녕하신가')
    if how == 1:
        text = _END.sub(lambda m: _formal(m[1]), text)
        return re.sub(r'(?<=[가-힣])죠(?=[.?!])', '지요', text).replace('더라고요', '더군요')
    text = _END.sub(lambda m: _plain(m[1]), text)
    text = re.sub(r'(?<=[가-힣])죠(?=[.?!,\s]|$)', '지', text)
    for old, new in ((r'제가(?=\s|[.,])', '내가'), (r'제(?=\s)', '내'), (r'저(?=는|도|만|를|한테|보다|랑|더러|의)', '나'), (r'전(?=\s)', '난'), (r'저희', '우리')):
        text = re.sub(r'(?<![가-힣])'+old, new, text)
    return text


def bald(text):
    """Marks nobody filled: for tests."""
    return _MARK.findall(text)
