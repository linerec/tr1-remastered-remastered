"""Bounded advice for the optional Home companion. No canned trade facts."""
import json
import re
from dataclasses import dataclass
from pathlib import Path

import speech

CAREERS = json.loads(Path(__file__).with_name('careers.json').read_text(encoding='utf8'))


def validate(cast, cards):
    if CAREERS.keys() != cast.keys():
        raise ValueError('Missing or extra career')
    for key, entry in CAREERS.items():
        years, ties = entry.get('years'), entry.get('knows')
        fields = (entry.get('field'), entry.get('familiar','none'))
        if (set(entry) - {'years','field','familiar','knows'} or
                not all(isinstance(v,str) and re.fullmatch('[a-z_]{2,32}',v) for v in fields) or
                type(years) is not int or not 0 <= years <= cards[key]['age']-16 or
                type(ties) is not list or len(ties)>6 or len(ties)!=len(set(ties)) or
                any(v not in cast or v==key for v in ties)):
            raise ValueError('Invalid career for '+key)


# A few unambiguous questions can be bounded locally, including when a service
# fails. Open-ended subjects are assessed semantically in the same reply.
_CUES = {
    'manuscripts': r'교구 장부|고문서|필사|옛 필체|필체|장부.{0,10}(글|번|흐|읽)|오래된 장부|양피지|manuscript|parish (?:book|register|ledger)|handwriting|palaeography',
    'sketching': r'스케치|원근법|(?:아치|기둥|성당|건물).{0,12}(?:그리|그려|그릴|드로잉)|sketch|perspective drawing|draw an arch',
    'household': r'은식기|만찬 식탁|손님맞이|식탁 예절|테이블 세팅|silverware|lay (?:the|a) table|table setting',
    'produce': r'과일|채소|사과.{0,7}(고르|고를|보관|익)|(?:익은|좋은|먹을) 배|배[는를가].{0,12}(고르|고를|익|보관|신선)|\b(?:pears?|apples?|vegetables?|fruit)\b',
    'horticulture': r'원예|정원수|울타리.{0,6}(다듬|가지)|가지치기|화단|분갈이|gardening|prun(?:e|ing)|hedge trimming',
    'plumbing': r'배관|수도꼭지|싱크대|하수구|수도관|plumb(?:er|ing)|leaking tap|dripping tap|water pipe',
    'cycling': r'자전거|bicycle|bike chain|bike tyre',
    'mower': r'잔디깎|잔디 깎는 기계|lawn ?mower',
    'bus_engine': r'엔진|변속기|자동차 정비|버스 정비|클러치|기화기|engine|gearbox|carburettor|clutch',
    'piano_tuning': r'피아노|조율|piano|tuning fork',
    'concertina': r'콘서티나|concertina',
    'bookbinding': r'제본|책등|bookbind|book spine',
    'cheese': r'치즈|cheese',
    'photography': r'카메라|필름|사진.{0,6}(찍|인화)|photograph|film camera',
    'baking': r'발효종|제빵|빵 반죽|스콘|빵.{0,6}(구울|굽)|baking|scones?|bread dough',
    'tides': r'물때|조수 간만|밀물|썰물|\btides?\b|tidal',
    'timetables': r'버스 시간표|bus timetable',
    'fish': r'생선|고등어|mackerel|fresh fish',
    'advanced_science': r'양자|상대성 이론|블랙홀|초끈|미적분|미분방정식|핵융합|quantum|black hole|relativity|calculus|nuclear fusion',
    'unavailable': r'스마트폰|아이폰|챗지피티|인공지능 모델|블록체인|비트코인|smartphone|iphone|chatgpt|bitcoin|blockchain',
}
_PATTERNS = [(key,re.compile(pattern,re.I)) for key,pattern in _CUES.items()]
_ASK = re.compile(
    r'어떻게|어디부터|누구한테|누구에게|누가 잘|어떤 (?:걸|것|방법)|뭘 봐|어디를 봐|고르는|'
    r'비결|요령|원리|전문|기술|비법|방법|가르쳐|가르치|알려|설명|조언|아세요|알아요|잘 아|할 줄|'
    r'고쳐|고치|수리|판독|해결|추천|소개|상담|왜 |증명|공식|계산해|판별|부탁|잘하|'
    r'\b(?:how|advice|explain|tips?|teach|recommend|expert|specialist|repair|fix|prove|derive|diagnose|who knows|who can)\b',
    re.I)
_REFER = re.compile(r'누구한테|누구에게|누가 (?:더 |잘 )?알|소개해|물어보면|물어봐야|잘 아는 (?:분|사람)|'
                    r'\b(?:who (?:knows|can|could|should|would)|whom|recommend someone|refer me)\b', re.I)
_FOLLOW = re.compile(r'^(?:그럼 |그렇다면 |그러면 |그건 |그래서 |그거 |그런데 )?(?:누구한테|누구에게|누가 잘|'
                     r'그다음|그 다음|좀 더|더 자세|왜요|어떻게요|진짜요|계속해|알려줘|소개해)|'
                     r'^(?:then |and )?(?:who should|who else|tell me more|how so|what next|go on)', re.I)
_INTRICATE = re.compile(r'전문가 수준|정밀|정확한 연대|감정해|위조|진위|복원|증명|수식|고급|'
                        r'authenticate|forgery|restore|advanced|precise date|prove|formula',re.I)
_OUTSIDE = {'unavailable','advanced_science'}


def career(key):
    entry = CAREERS[key]
    years = entry['years']
    return dict(field=entry['field'], years=years, depth='learner' if years<4 else
                'practised' if years<12 else 'seasoned', familiar_only=entry.get('familiar'))


def contacts(p):
    """People known through work or actual contact. An allegation is not a friendship."""
    s = p.social
    invited = [s.partner] if s.due else []
    recent = [s.contact] if s.affinity>0 else []
    return tuple(dict.fromkeys(k for k in (*recent,*invited,*CAREERS[p.id]['knows'])
                               if k in CAREERS and k!=p.id and not (s.contact==k and s.affinity<0)
                               and CAREERS[k]['years']>=4))


@dataclass(frozen=True)
class Advice:
    field: str = ''
    limit: str = 'open'
    candidates: tuple = ()
    explicit: bool = False

    def context(self):
        return dict(limit=self.limit, subject=self.field or None, seeks_person=self.explicit,
                    colleagues=[dict(token=token(k), field=CAREERS[k]['field'],
                                     depth=career(k)['depth']) for k in self.candidates])


def assess(p, question, general=False, previous=''):
    text = question.strip()
    if re.fullmatch(r'(?:how are you(?: doing)?|how have you been|어떻게 지내(?:세요|셨어요)|잘 지내세요)[?.! ]*',text,re.I):
        return Advice(candidates=contacts(p))
    fields = [k for k,rx in _PATTERNS if rx.search(text)]
    explicit = bool(_REFER.search(text))
    own = CAREERS[p.id]
    # Keep everyday small talk ("Do you like pears?") out of trade advice.
    if not fields and previous and _FOLLOW.search(text):
        fields = [previous]
    elif not fields and general:
        fields = [own['field']]
    elif fields and not (_ASK.search(text) or _INTRICATE.search(text) or general or set(fields) & _OUTSIDE):
        return Advice(candidates=contacts(p))
    if not fields:
        return Advice('', 'assess' if _ASK.search(text) else 'open', contacts(p), explicit)
    if len(fields)>1:
        return Advice('', 'clarify')
    field = fields[0]
    colleagues = tuple(sorted((k for k in contacts(p) if CAREERS[k]['field']==field),
                              key=lambda k: -CAREERS[k]['years']))
    if field in _OUTSIDE:
        return Advice(field,'unknown')
    if explicit:
        return Advice(field, 'refer' if colleagues else 'unknown', colleagues, True)
    complex_task = bool(_INTRICATE.search(text))
    if field == own['field'] and own['years']>=4:
        if not complex_task or own['years']>=12:
            return Advice(field,'practice',colleagues)
    if (field==own['field'] or field==own.get('familiar')) and not complex_task:
        return Advice(field,'limited',colleagues)
    return Advice(field,'refer' if colleagues else 'unknown',colleagues)


def token(key):
    # A changed encounter while waiting for the model cannot reassign a token.
    return 'refer_' + key


def fixed(advice):
    return advice.limit in ('refer','unknown','clarify')


def name(p, key, lang):
    return next(iter(speech.references(p.id, lang, (key,)).values()))


def decline(p, advice, lang, exchanges, target=None):
    """The game supplies names and introductions. No generated address or whereabouts."""
    ko = lang == 'ko'
    if p.id == 'winston':
        if target:
            who = name(p, target, lang)
            return (f'{who} 쪽이 저보다 훨씬 정확할 겁니다, 아가씨.' if ko else
                    f'{who} would know better than I, Madam.')
        if advice.limit == 'clarify':
            return '어느 쪽부터 여쭈시는지요, 아가씨?' if ko else 'Which matter first, Madam?'
        return ('모르는 일로 아가씨께 아는 체할 수는 없지요.' if ko else
                'I would hate to mislead you, Madam. That lies outside my experience.')
    if advice.limit == 'clarify':
        return '어느 쪽부터 말씀하시는 거예요?' if ko else 'Which bit did you mean first?'
    seq = (p.item + exchanges) % 3
    if target:
        who = name(p, target, lang)
        if ko:
            if advice.explicit:
                return f'{who}한테 물어보세요. 그쪽 일이거든요.'
            if CAREERS[p.id]['years'] < 4 and advice.field==CAREERS[p.id]['field']:
                return f'저도 아직 배우는 중이라서요. {who}한테 여쭤보세요.'
            return (f'그건 제 소관이 아니에요. {who}한테 물어보시겠어요?',
                    f'{who} 쪽이 저보다 잘 알 거예요. 한번 물어보세요.',
                    f'제가 섣불리 말하면 안 되죠. {who}한테 물어보세요.')[seq]
        return (f'Ask {who}. I’d be guessing.', f'{who} knows that trade better than I do.',
                f'I’d put that question to {who}.')[seq]
    if advice.explicit:
        return ('아는 사람 중엔 그 일에 밝은 분이 떠오르지 않네요.' if ko else
                'I can’t think of anyone I know who does that.')
    if advice.field=='unavailable':
        return '그런 말은 처음 듣는데요. 그게 뭔가요?' if ko else 'That’s a new one on me. What is it?'
    if advice.limit in ('practice','limited'):
        return ('어느 대목에서 막히셨어요? 조금만 더 말씀해 주세요.' if ko else
                'Which part is giving you trouble?')
    if ko:
        if CAREERS[p.id]['years'] < 4:
            return ('아, 그건 저도 잘 몰라요.', '글쎄요. 저도 누가 좀 가르쳐 줬으면 해요.',
                    '제가 아는 건 거기까지예요.')[seq]
        if p.id == 'monk':
            return ('모르는 건 빈칸으로 남겨 두는 편입니다.', '거기까지는 저도 모르겠습니다.',
                    '아는 체하기엔 제가 배운 게 너무 적군요.')[seq]
        return ('글쎄요. 그쪽은 제가 영 문외한이라서요.', '그건 저도 잘 모르겠네요.',
                '제가 말씀드리면 순전히 짐작일 거예요.')[seq]
    return ('That’s outside my line, I’m afraid.', 'I couldn’t tell you. I’d be guessing.',
            'You’ve got me there. I don’t know.')[seq]


_HEDGE = re.compile(r'배우|배운|아는 (?:건|것|한)|정도|까지만|밖에|아직|제가 (?:해|본|아)|'
                    r'확실[하치]|모르|몰라|잘은|적은 있|초보|기초|'
                    r'learning|only|basics?|as far as I|not sure|no expert|just starting|still new',re.I)
_UNASKED = re.compile(r'물어보|물어봐|여쭤|찾아가|소개해|한테 문의|에게 문의|'
                      r'\b(?:go see|speak to|talk to|ask|try|see)\s+[A-Z]')
_CERTAIN = re.compile(r'무조건|틀림없|확실합니다|장담|보장|전문가입니다|반드시|guarantee|definitely|certainly|always|100%',re.I)


def resolve(p, advice, lang, exchanges, response):
    """One request per turn. Enforce the local ceiling even on non-compliant output."""
    mode = response.get('basis','') if response else ''
    text = response.get('line','') if response else ''
    peers = advice.candidates
    target = next((k for k in peers if token(k)==mode),None)
    if advice.limit=='refer':
        target = peers[0]
    if target:
        return decline(p,advice,lang,exchanges,target), False
    if mode.startswith('refer_') or mode=='unknown' or fixed(advice):
        return decline(p,Advice(advice.field, 'unknown' if not fixed(advice) else advice.limit,
                                explicit=advice.explicit),lang,exchanges), False
    if mode=='clarify':
        return decline(p,Advice(limit='clarify'),lang,exchanges), False
    if not text:
        return None, False
    # Older providers may still supply a plain line for a social exchange.
    if not mode and advice.limit=='open':
        mode='life'
    allowed = {'open':('life','practice','limited'), 'assess':('practice','limited'),
               'practice':('practice','limited'), 'limited':('limited',)}
    if mode not in allowed.get(advice.limit,()) or _UNASKED.search(text):
        return decline(p,Advice(limit='unknown'),lang,exchanges), False
    if mode=='practice' and CAREERS[p.id]['years']<4:
        return decline(p,Advice(limit='limited'),lang,exchanges), False
    if mode=='limited' and (not _HEDGE.search(text) or _CERTAIN.search(text)):
        return decline(p,Advice(limit='unknown'),lang,exchanges), False
    return text, True
