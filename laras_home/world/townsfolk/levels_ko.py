"""The haeyo the town's lines are written in, at the two other levels: what the lists of korean.py cannot know, because it takes the
sentence and not its last syllables. Every line of the town was run through both levels to find these (23 December 2026).

subject(text)       before the particles are put in: who it is said of. '{x}[i] ... haseyo' tells of somebody, '... haseyo.' asks her for
                    something; the first becomes '-syeoyo', which both levels then take for what it is.
forms(text, lv)     before korean.py's own lists: 1 formal, 2 plain.
"""
import re

FORMAL, PLAIN = 1, 2
_OUT = r'(?=[.?!…,’]|\s|$)'


def _syll(c):
    n = ord(c)-0xac00
    return n//588, n//28 % 21, n % 28


def _make(a, b, c=0):
    return chr(0xac00+a*588+b*28+c)


# ---- who it is said of
_WHO = r'(?:어머니|아버지|어머님|아버님|할머니|할아버지|엄마|아빠|이모|고모|삼촌|[가-힣]님|어른|어르신|부인|아저씨|아주머니|스님|씨|분)들?(?:이|가|은|는|도|께서|\[이\]|\[은\]|\[도\])'
_OF = re.compile(r'((?:\[(?:이|은|도)\]|'+_WHO+r') (?:(?!하라|하시라)[^.?!])*?[가-힣])세요(?=[.!,])')
_IS = re.compile(r'((?:편찮으|물으|힘들어하|깜빡하|잊어버리|없어지|걱정하|보이|어울리|멋지|않으|안 좋으|이 많으|(?:기운|법)이 없으|안 하|건 잘하))세요(?=[.!])')
_THERE = re.compile(r'((?:[가-힣](?:이|가|은|는|도|께서)|\[(?:이|은|도)\]) [^.?!]*?계)세요(?=[.!])')


def subject(text):
    for a in (_OF, _IS, _THERE):
        text = a.sub(lambda m: m[0] if re.search(r'마$', m[1]) else m[1]+'셔요', text)
    return text


# ---- haseyo -> hae: the stem as it is before '-seyo', '-eu-' included
_STEM = {'드': '들어', '그러': '그래', '이러': '이래', '저러': '저래', '어떠': '어때', '주무': '자', '아': '알아', '파': '팔아', '버': '벌어', '여': '열어', '노': '놀아', '거': '걸어', '계': '있어', '사': '사', '세': '세'}
_TAIL = {'만드': '만들어', '힘드': '힘들어', '도우': '도와', '놓으': '놔', '들르': '들러', '따르': '따라', '치르': '치러', '말씀하': '말해 봐', '여쭤보': '물어봐', '드시': '들어', '어떠': '어때'}
_NOT_IS = '보먹붙높줄속숙들쌓끓녹절기움망모'               # boi-da, meogi-da ...: a verb in -i; after anything else -i is 'to be'


def bare(stem):
    if stem in _STEM:
        return _STEM[stem]
    for a, b in _TAIL.items():
        if stem.endswith(a):
            return stem[:-len(a)]+b
    if stem.endswith('으') and len(stem) > 1:
        a, b, c = _syll(stem[-2])
        return stem[:-1]+('아' if b in (0, 2, 8) else '어')
    a, b, c = _syll(stem[-1])
    if c:
        return None
    if stem[-1] == '하':
        return stem[:-1]+'해'
    if stem[-1] == '이':
        return stem[:-1]+('여' if len(stem) > 1 and stem[-2] in _NOT_IS else '이야')
    if stem[-1] == '르' and len(stem) > 1:
        d, e, f = _syll(stem[-2])
        return stem[:-2]+_make(d, e, 8)+('라' if e in (0, 2, 8) else '러')
    if b == 18:                                             # sseu -> sseo, apeu -> apa
        d = _syll(stem[-2])[1] if len(stem) > 1 else 4
        return stem[:-1]+_make(a, 0 if d in (0, 2, 8) else 4)
    if b == 16:
        return stem+'어'
    if b in (0, 1, 4, 5, 6):
        return stem
    b = {8: 9, 13: 14, 11: 10, 20: 6}.get(b)
    return stem[:-1]+_make(a, b) if b else None


def _bare(m):
    if m[1][-1] in '구째' or m[1] in ('어디', '여기', '거기', '저기'):        # nugu-seyo, dubeonjjae-seyo: a noun
        return m[1]+'야'
    return bare(m[1]) or m[0]


def _want(m):
    """'galraeyo' -> 'gagesseumnida', and asked of her 'gasigesseumnikka'."""
    a, b, c = _syll(m[1])
    if c != 8 or m[1] in '달말':
        return m[0]
    s = '풀' if m[1] == '풀' else _make(a, b)
    if m[2] != '?':
        return s+'겠습니다'+m[2]
    return s+('' if s == '시' else '시')+'겠습니까?'


_KEEP = '\ue001'                                         # put into a word that no later rule may take for another

# Bare nouns: 'yuryeong-iyo.' is a noun and '-iyo'; 'goyang-iyo' is not, its noun ends in -i.
_ENDS_IN_I = re.compile(r'(?:고양|호랑|어린|젊은|늙은|지팡|웅덩|구덩|엉덩|곰팡|달팽|원숭|올챙|쟁|뱅|종|놀|걸|멍멍|누렁|둥|절름발|손잡|재떨|옷걸|책꽂|미닫|여닫|붙박|턱받|먹|깊|높|많|같|없|굳|일찍|곰곰|틈틈|겹겹|낱낱|나날|더욱|풀)$')


def _noun(plain):
    def put(m):
        c = m[1][-1]
        if '가' <= c <= '힣' and not _syll(c)[2] or _ENDS_IN_I.search(m[1]):
            return m[0]
        return m[1]+('' if plain else '입니다')
    return put


_ALWAYS = [(r'(?<![가-힣])세요(?=[.,!])', {FORMAL: '셉니다', PLAIN: '세'})]          # to count: 'dul da an seyo'
_FORMAL = [(r'(?<![가-힣])(노래|빨래|모래|고래|아래|미래)요', r'\1'+_KEEP+'요'),
           (r'(?<=러)워요'+_OUT, '\0'), (r'(?<=로)워요'+_OUT, '\0'),
           (r'(^|[.!?…,’] ?|다음엔 더 |있으면 )(또|일찍|다시|어서) 와요(?=[.!,])', r'\1\2 오십시오'), (r'(?<=쪽으로 )서요(?=[.!,])', '서십시오'),
           (r'(저것|이것|저거|이거|여기|저기)( 좀)? 봐요(?=[.,!])', r'\1\2 보십시오'), (r'(?<=다)가요(?=[.,])', '가'+_KEEP+'요'), (r'실어요(?=\?)', '싣습니까'), (r'실어요'+_OUT, '싣습니다'),
           (r'(못|안) 대요(?=[.!])', r'\1 댑니다'), (r'시게요(?=\?)', '십니까'), (r'((?:혹시|영영|못|이러다|실) ?[^.?!]*까) 봐요', r'\1 봐서요'),
           (r'거예요(?=,[^.?!]*거예요\?)', '겁니까'), (r'([가-힣0-9]*[가-힣0-9])이요(?=[.!])', _noun(False)),
           (r'그런가요(?=\?)', '그렇습니까'), (r'건가요(?=\?)', '겁니까'), (r'인가요(?=\?)', '입니까'), (r'은가요(?=\?)', '습니까'),
           (r'(?<![가-힣])개요(?=[.!,])', '개입니다'), (r'(만화|영화|전화|동화)요(?=[.!])', r'\1입니다'),
           (r'어쩌겠어요'+_OUT, '어쩌겠습니까'), (r'어때요(?=,)', '어떻습니까'), (r'어디 가세요(?=,)', '어디 가십니까'),
           (r'두고 봐요(?=[.,!])', '두고 보십시오'), (r'(?<!지 )말아요'+_OUT, '맙니다'),
           (r'모아요'+_OUT, '모읍니다'), (r'(비싸|(?<![가-힣])싸)요'+_OUT, lambda m: m[1][:-1]+'쌉니다'), (r'(?<![가-힣])짜요'+_OUT, '짭니다'),
           (r'(?<![가-힣])(타|서|차)요(?=[.!])', lambda m: {'타': '탑니다', '서': '섭니다', '차': '차요'}[m[1]]), (r'(원래|발로|숨이|벅) ?차요(?=[.!])', lambda m: m[0][:-2]+'찹니다'),
           (r'들러요'+_OUT, '들릅니다'), (r'(?<![가-힣])일러요'+_OUT, '이릅니다'), (r'건너요'+_OUT, '건넙니다'), (r'발라요'+_OUT, '바릅니다'),
           (r'([가-힣])래요([.?])', _want), (r'(?<![가-힣])그게요(?=[,.])', '그게 말입니다')]
_PLAIN = [(r'([가-힣0-9]*[가-힣0-9])이요(?=[.!?,…]|$)', _noun(True)), (r'(?<![가-힣])저(?=라면|였|까지|밖에|부터|네)', '나'), (r'뵙네요', '보네'), (r'(부탁|전화|인사|연락|추천|설명|소개|약속)드릴', r'\1할'), (r'드릴까요', '줄까'), (r'드릴게요', '줄게'),
          (r'안녕히 가세요', '잘 가'), (r'안녕히 계세요', '잘 있어'), (r'안녕히 주무세요', '잘 자'), (r'하실 말씀', '할 말'), (r'말씀하실', '말할'),
          (r'(마음에|맘에) 드세요', r'\1 들어'), (r'((?:커피|홍차|차|우유 넣어)(?: 자주)?) 드세요', r'\1 마셔'), (r'(?<![가-힣])드세요', '먹어'),
          (r'말씀드렸', '말했'), (r'말씀드릴', '말할'), (r'말씀드린', '말한'), (r'말씀드리', '말하'), (r'말씀드려', '말해'), (r'무슨 말씀이세요', '무슨 말이야'),
          (r'(혼자|같이|에|에서) 사세요(?=[.?!])', r'\1 살아'), (r'(?<![가-힣])(?!안녕하)([가-힣]+)세요'+_OUT, _bare),
          (r'(?<=[가-힣 ])(하|가|오|보|주|쓰|타|두|으)실(?= )', lambda m: _make(*_syll(m[1])[:2], 8))]
# 'jeo' that points and does not mean the speaker: kept from korean.py's 'na'
_THAT = re.compile(r'(?<![가-힣])저 (?=(?:탑|모퉁이|스웨터|건물|간판|여자|남자|아저씨|아주머니|할머니|할아버지|아이|고양이|갈매기|불빛|소리|차(?! 있| 없)|구름이|돈이면|촌스러운))')
_HOLD = '\ue000 '


def forms(text, lv):
    for a, b in _ALWAYS:
        text = re.sub(a, b[lv], text)
    if lv == FORMAL:
        for a, b in _FORMAL:
            if b == '\0':                                   # bureowoyo -> bureopseumnida: verbs in -uda have no -reo-, -ro- before it
                text = re.sub(r'([러로])워요'+_OUT, lambda m: _make(*_syll(m[1])[:2], 17)+'습니다', text)
            else:
                text = re.sub(a, b, text)
    else:
        for a, b in _PLAIN:
            text = re.sub(a, b, text)
        text = _THAT.sub(_HOLD, text)
    return text


def done(text):
    # 'baega geogil wae gayo.' asks nothing and is a question all the same
    text = re.sub(r'((?<![가-힣])(?:왜|어떻게) [가-힣]+니)다(?=\.)', r'\1까', text)      # and 'geugeol eotteoke ijeoyo.'
    text = re.sub(r'((?:뭐가|누가) [^.?!]*(?<![르좋야])겠습니)다(?=\.)', r'\1까', text)
    return text.replace(_HOLD, '저 ').replace(_KEEP, '')
