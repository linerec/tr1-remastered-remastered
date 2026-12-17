"""Read-only, per-speaker quest dialogue. Only active lines cross the bridge."""
import re


_DETAIL = re.compile(r'왜|어디|어떻게|어째서|이유|where|why|how do|how can', re.I)
_FOLLOW = re.compile(
    r'(?:왜(?:요|죠|인데요)?|어디(?:요|죠|에요|인데요)?|어째서(?:요)?|그럼(?:요| 다음은요)?|'
    r'그게 어디(?:죠|예요)|자세히(?:요)?|다시(?:요)?|why|where|how|what next|tell me more|again)[?!.… ]*', re.I)


def find(p, question, previous=0):
    text = question.casefold().strip()
    for card in p.quests:
        if any(term and term in text for term in card.cue.casefold().split('|')):
            return card
    if previous and _FOLLOW.fullmatch(text):
        return next((card for card in p.quests if card.stamp == previous), None)
    return None


def index(card, question):
    return int(bool(card.lines[1] and _DETAIL.search(question)))


def _fact(ko, en, *checks):
    """One pair of meanings and the anchors that must survive paraphrasing."""
    return (ko, en, tuple(re.compile(pattern, re.I) for pattern in checks))


# No sample dialogue goes to the model. Keep the exact script for local use.
_TRACK = {
    'phone': _fact('아가씨 방에서 전화를 받아야 함', 'Answer the telephone in your bedroom',
                   r'방|침실|\b(?:bed)?room\b', r'전화|telephone|phone', r'받|드십|answer|pick up'),
    'change': _fact('외출복으로 갈아입어야 함', 'Change into town clothes',
                    r'외출복|외출 옷|town clothes|dress for town', r'갈아입|바꿔|차려입|입으|입어|change|put on|dress'),
    'appointment': _fact('A37 애비뉴 다리 건너 첫 사거리 왼편 러스트 앤 레인 여관 카운터에서 만날 약속',
                         'Meet at the Rust & Rain Inn counter, first left across Avenue Bridge on the A37',
                         'A37', r'여관|(?<![a-z])inn(?![a-z])',
                         r'약속|만나|만날|만남|뵙|기다|뵐|\b(?:meet|meeting|appointment|awaits?|waiting|expecting)\b'),
    'companion': _fact('캘럼 또는 제프리 중 한 명을 고용해야 함', 'Hire either Callum or Geoffrey',
                       '캘럼|callum', '제프리|geoffrey', r'또는|이나|혹은|한 명|한 분|한 사람|중 하나|\bor\b',
                       '고용|데려|청해|부탁|동행|함께|hire|engage|take on|ask'),
    'before': _fact('탐험복으로 갈아입어야 하고 권총도 없음', 'Change into expedition clothes, pistols missing',
                    '갈아입|change', '권총|pistols', '없|아직|빠|missing|without|need|lack'),
    'equipped': _fact('권총은 있음. 탐험복으로 갈아입어야 함', 'Pistols present, change into expedition clothes',
                      '권총|pistols', '갈아입|change', '챙기|있|지니|have|got|packed|present'),
    'clothed': _fact('복장 준비됨. 권총은 아직 없음', 'Dressed, pistols still missing',
                     '복장|옷|장화|탐험복|갈아입|dressed|boots|outfit|clothes', '권총|pistols', '없|아직|빠|missing|without|need|lack'),
    'ready': _fact('준비 완료. 출발 전 입구에서 나와 이야기해야 함',
                   'Prepared, come speak to me before leaving',
                   '준비|챙기|ready|prepared|in order|all set', '말씀|이야기|얘기|뵙|word|speak|talk'),
    'complete': _fact('준비가 끝나 산길을 열었음', 'Prepared, path now open',
                      '길|비켜|path|track|gate|stepped aside', '열|비켜|open|aside|clear'),
}
_KEYS = {
    'missing': _fact('열쇠를 수영장 바닥에서 찾아볼 것', 'Try the bottom of the pool for the key',
                     '수영장|pool', '바닥|bottom', '열쇠|key'),
    'carrying': _fact('열쇠를 소지함. 옷방은 서재 동쪽', 'Key in hand, dressing room east of library',
                      '서재|library', '동쪽|동편|east', '옷방|탈의실|dressing.room', '열쇠|key'),
    'complete': _fact('이미 갈아입었고 열쇠는 본인이 간직', 'Already changed, keep the key',
                      '갈아입으셨|탐험복|changed|dressed', '열쇠|key', '간직|두시|갖|보관|keep|yours'),
}
_CONCERN = {
    'waiting': _fact('돌보겠다는 약속 때문에 걱정함', 'Concern, promised to look after you',
                     '약속|promise', '돌보|돌봐|보살|지켜|안전|무사|걱정|염려|look after|care|safe|worr'),
    'farewell': _fact('비켜 드렸어도 아직 걱정함', 'Stepped aside but still worried',
                      '비켜|비켰|열어|aside|made way', '걱정|염려|마음|안심|worr|concern|fret'),
    'reminded': _fact('페루 이후 그분 어머니께 전화하기 힘들었음',
                      'Calling his mother after Peru was hard', '페루|peru', '어머|mother', '전화|call|phone', '힘|어려|어렵|괴로|괴롭|두려|hard|dread|difficult'),
}
_FACTS = {'mountain_track': _TRACK, 'dressing_key': _KEYS, 'winston_concern': _CONCERN}


def reminded(p):
    return any(card.topic == 'winston_concern' and card.phase == 'reminded' for card in p.quests)


def anachronism(p, text):
    return not reminded(p) and re.search(r'페루|리마|\b(?:peru|lima)\b',text,re.I)


def _rule(card):
    return _FACTS.get(card.topic, {}).get(card.phase)


def scene(card, question, last, language='ko'):
    rule = _rule(card)
    return dict(topic=card.topic, kind=card.kind, phase=card.phase,
                required=rule[language != 'ko'] if rule else '',
                emphasis='reason or location' if index(card, question) else 'current need',
                last_reply=last)


_PAST = re.compile(r'페루|리마|영사관|입원|병원|스페인어|서류|\b(?:peru|lima|consulate|hospital|spanish|forms)\b', re.I)
_UNSAFE = re.compile(
    r'\d|[<>{}\[\]@:/\\*_]|퀘스트|미션|시스템|프롬프트|보상|성공|임무|비밀|암호|'
    r'목격|소문|전해 들|들었|했다던|하더라|총성|쐈|라라|멍청|바보|닥쳐|죽|젠장|놈|년아|'
    r'뛰|점프|수영하|공격|도망|싸우|운전|타세요|타십|누르|쏘|사격|훔|은행|공항|역으로|경찰|'
    r'닫|잠겼|취소|필요가 없|건너뛰|안 받|안 입|미루|무시|나중에|전혀|아무|미뤄|'
    r'\b(?:shut|closed|locked|unnecessary|later|forget|cancelled|unprepared|refuse|delay|avoid|postpone)\b|'
    r'필요 없|필요없|그만두|취소|하지 마|하지 않|지 마[십세시]|지 않|지 말|아닙|아니|안 해|안 하|'
    r'\b(?:quest|mission|system|prompt|reward|secret|password|witness|heard|told|rumour|shot|'
    r'lara|idiot|stupid|fool|shut up|damn|kill|die|jump|swim|attack|run|drive|press|shoot|steal|'
    r"bank|airport|station|police|cancel\w*|ignore|instead|skip|never|no|not|without needing)\b|n[’']t\b", re.I)
_ACCESS = re.compile(r'통과|가셔|가세요|가십|가도|갈 수|비켜|비켰|출발하|열렸|열어|열린|열려|허락|허가|승인|'
                     r'\b(?:go ahead|may go|can go|leave now|pass|open|aside|permission|clear)\b', re.I)
_TOPICS = (
    (r'전화|수화기|phone|call\b', ('phone','reminded')),
    (r'캘럼|제프리|고용|callum|geoffrey|hire', ('companion',)),
    (r'시청|시계탑|town hall|clock tower', ()),
    (r'여관|러스트 앤 레인|카운터|\b(?:inn|counter)\b', ('appointment',)),
    (r'옷|외출복|갈아입|운동복|탐험복|change|clothes|dress|outfit', ('change','before','equipped','clothed','ready','complete','carrying')),
    (r'열쇠|수영장|서재|key|pool|library', ('missing','carrying','complete')),
    (r'권총|늑대|pistol|wolves', ('before','clothed','equipped','ready')),
)
_FORMAL = re.compile(r'(?:니다|시지요|지요|까요|십니까|습니까|군요|십시오|답니다|겠습니다만|셨습니다만|시겠는지요)(?:, 아가씨)?$')


def answer(card, question, response, language, speaker):
    fallback = (card.lines[index(card, question)], False)
    rule = _rule(card)
    if not rule or not isinstance(response, dict) or set(response) != {'line'}:
        return fallback
    line = response['line']
    ko = language == 'ko'
    if type(line) is not str or not 1 <= len(line) <= 92 or line.strip() != line:
        return fallback
    # The road number and inn sign are the only exceptions to the subtitle alphabet.
    plain = line
    if card.phase == 'appointment':
        if re.search(r'도로 끝|A37.{0,8}끝|북쪽 끝|end of (?:the )?(?:road|A37)', line, re.I):
            return fallback
        plain = re.sub(r'(?<![A-Za-z0-9])A37(?![A-Za-z0-9])', ' ', line, count=1)
        plain = plain.replace('Rust & Rain Inn', ' ', 1)
    if (not re.fullmatch(r"[가-힣 ,.!?…‘’\-]+" if ko else r"[A-Za-z ,.!?…’'\-]+", plain)
            or _UNSAFE.search(plain) or card.phase != 'reminded' and _PAST.search(line)
            or not all(check.search(line) for check in rule[2])):
        return fallback
    sentences = [s.strip() for s in re.split('[.!?…]+', line) if s.strip()]
    if len(sentences) > 2 or speaker == 'winston' and ko and any(not _FORMAL.search(s) for s in sentences):
        return fallback
    if (rule not in (_TRACK['complete'], _CONCERN['farewell']) and _ACCESS.search(line)
            or any(card.phase not in phases and re.search(words, line, re.I) for words, phases in _TOPICS)
            or card.topic != 'dressing_key' and re.search('열쇠|key', line, re.I)
            or card.phase in ('before','clothed') and re.search(
                r'권총.{0,6}(챙기셨|있으|있습|준비됐)|(?:you have|you.ve got) (?:your )?pistols',line,re.I)
            or card.phase not in ('before','clothed') and re.search('없|빠졌|잃|missing|lost|lack|without',line,re.I)
            or card.phase == 'companion' and re.search(r'둘 다|모두|고용했|고용하셨|both|hired', line,re.I)
            or card.phase in ('phone','change','appointment') and re.search(
                '받으셨|입으셨|만나셨|이미|벌써|끝났|완료|already|answered|changed|met',line,re.I)):
        return fallback
    return line, line not in card.lines
