"""Korean as it is spoken in Kingsmere: composed from the facts (spoken.txt), at one level of politeness for a person and a pair.

Lines are written in haeyo. A person written as formal says hapsyo to a stranger and comes down to haeyo once he trusts her;
an old one says haeyo to a stranger and speaks plainly to a friend; either way once, and for good (Voice.level). Nobody else
changes. What he does, where he works and who is at home are put together here, one thing at a time.
"""
import re

from . import levels_ko, matters as M, words as W
from .ko import ages, final, level, particles

FORMAL, POLITE, PLAIN = 1, 0, 2
FRIEND = 58
LEVELS = {POLITE: '해요체', FORMAL: '하십시오체(-습니다)', PLAIN: '친해진 손아랫사람에게 하는 편한 반말(-아/어, -지, -네)'}
HOW = '이 한 가지 말투를 끝까지 지킴. 영어 문장을 옮기지 말고 사실만 보고 한국어로 새로 말하기. 묻는 말에 먼저 답하고, 무엇 얘기인지부터 밝히고, 한 번에 한 가지만. 영어식 비유는 쓰지 않기. 90자 이내'
SKILL = '모형 만들기,바느질,기타,그림 그리기,당구,카드놀이,빵 굽기,사진,수영,축구하기,스케이트보드'.split(',')
HOME, WORK, SCHOOL, SHOP, LUNCH, PUB, BACK, SEE, MARKET, REST, STATION = range(11)

# what the people from outside do: visitors.txt has it as a label for a card
VISITOR = [(r'(.+)에서 초등학교에 다니는 아이', r'초등학교 다녀요. \1에서요.'), (r'(.+)에서 학교 단체로 온 학생', r'학교에서 단체로 왔어요. \1에서요.'), (r'(.+)에서 철도 일을 하다 은퇴한 사람', '철도 일 하다가 은퇴했어요.'), (r'(.+)에서 온 은퇴한 사람', '은퇴했어요. 요즘은 놀러 다녀요.'), (r'(.+)에서 관광버스로 온 어르신', '일은 진작 그만뒀어요. 오늘은 관광버스 타고 놀러 왔어요.'),
           (r'(.+)의 사무실에서 하루 휴가를 낸 사람', r'\1에서 사무실 다녀요. 오늘은 휴가 냈어요.'), (r'(.+)에서 온 교사, 휴가 중', '교사예요. 지금은 휴가 중이고요.'), (r'(.+)에서 여객선을 타고 온 휴가객', '지금은 휴가 중이에요. 일 얘기는 하지 마세요.'), (r'(.+ 노인회) 총무, 오늘은 단체 나들이', r'\1 총무예요. 오늘은 다 같이 놀러 왔어요.'), (r'(.+)의 (.+ 회사) 영업 사원', r'\2에서 영업해요.'),
           (r'(.+)에서 온 회계 감사, 금요일까지 체류', '회계 감사 일을 해요. 금요일까지 있을 거예요.'), (r'항구에 들어온 배의 선원, .+', '배 타요. 지금 항구에 들어와 있어요.'), (r'항구에 들어온 배의 이등 조리사, .+', '배에서 요리해요.'), (r'컨테이너선 기관부 선원, .+', '컨테이너선 타요. 기관실에서 일해요.'), (r'쉬는 날인 (.+)의 운전면허 시험관', '운전면허 시험관이에요. 오늘은 쉬는 날이고요.'),
           (r'야간 근무 주간을 막 끝낸 (.+)의 간호사', '간호사예요. 야간 근무가 막 끝났어요.'), (r'(.+)에 살면서 이곳 시청에 다니는 사람', '여기 시청에 다녀요.'), (r'(.+)에 살면서 칩 스트리트에서 양탄자를 파는 사람', '양탄자 팔아요. 칩 스트리트에서요.'), (r'(.+)에 살면서 이곳 사무실로 출근하는 사람', '여기 사무실에 다녀요.'), (r'(.+)에서 (?:다니는|출근하는) (.+)', r'\2[이에요]. \1에서 출퇴근해요.'), (r'(.+)에서 기차로 통학하는 (.+) 학생', r'\2 다녀요. \1에서 기차 타고요.'),
           (r'(.+)에 사는 기술 전문학교 조리과 학생', '기술 전문학교에서 요리 배워요.'), (r'(.+)에 사는 전문학교 자동차과 학생', '전문학교에서 자동차 배워요.'), (r'(.+)에 사는 (.+)', r'\2[이에요].'), (r'(.+)의 보험 회사 직원', '보험 회사 다녀요.'), (r'(.+) 어느 학교의 행정 직원', '학교에서 행정 일 해요.'), (r'(.+)에서 온 전기공', '전기 일 해요.'), (r'(.+) 근처 저택의 정원사', r'정원사예요. \1 근처 큰 저택에서 일해요.'), (r'(.+)의 가게 매니저', '가게 매니저예요.')]


def _read():
    say, matter, cur, key = {}, {}, None, None
    for no, row in list(W._rows('spoken.txt'))+list(W._rows('spoken_on.txt')):
        if row.startswith('['):
            cur, key = say.setdefault(row[1:row.index(']')], []), None
        elif row.startswith('=='):
            key = row[2:].strip()
            matter.setdefault(key, {})
        else:
            head, sep, text = row.partition('|')
            if not sep or not text.strip():
                raise ValueError(f'spoken {no}: {row[:40]}')
            if key:
                if head.strip() in matter[key]:
                    raise ValueError(f'spoken {no}: {key} {head} twice')
                matter[key][head.strip()] = text.strip()
            else:
                cur.append((head.split(), text.strip()))
    return say, matter


SAY, MATTER = _read()
NAMED = {' '.join(c): text for c, text in SAY.pop('named')}

# ---- levels
_END = r'(?=[.?!…,]|\s|$|’)'
# haeyo -> hapsyo: what the plain rules of ko.py get wrong or leave
_FORMAL = [(r'(?<=[가-힣] )보세요(?=[.!])', '보십시오'), (r'(하루|시간|저녁|주말|명절)( 잘)? (되|보내)세요(?=[.!])', r'\1\2 \3십시오'), (r'(또|일찍|다시) 와요(?=[.!])', r'\1 오십시오'), (r'세요(?=, [^.!?]*\?)', '십니까'), (r'([가-힣])나요(?=\?)', lambda m: m[1]+('습니까' if (ord(m[1])-0xac00) % 28 in (18, 20) else '나요')), (r'려고요'+_END, '려고 합니다'), (r'때문에요'+_END, '때문입니다'), (r'(?<=[가-힣])재요'+_END, '잡니다'), (r'어떡해요'+_END, '어떡합니까'), (r'볼래요(?=\?)', '보시겠습니까'), (r'까 봐요'+_END, '까 합니다'), (r'나아요'+_END, '낫습니다'), (r'뭐예요', '뭡니까'), (r'뭐가요(?=\?)', '뭐가 말입니까'), (r'있던가요(?=\?)', '있었습니까'), (r'거예요(?=\?)', '겁니까'), (r'거예요'+_END, '겁니다'), (r'([가-힣])래요(?=!)', lambda m: _will(m)), (r'그러게요', '그러게 말입니다'), (r'안녕하세요', '안녕하십니까'), (r'(?<![가-힣])그래요(?=,)', '그렇지요'), (r'(?<![가-힣])그래요(?=[.?!])', '그렇습니다'), (r'봬요', '뵙겠습니다'), (r'아니에요', '아닙니다'), (r'드세요(?=[.!])', '드십시오'), (r'계세요(?=\?)', '계십니까'), (r'계세요(?=[.!])', '계십시오'),
           (r'(으?)세요(?=\?)', r'\1십니까'), (r'(으?)세요'+_END, r'\1십시오'), (r'셨어요(?=\?)', '셨습니까'), (r'셨어요'+_END, '셨습니다'), (r'잖아요'+_END, '잖습니까'), (r'더라고요'+_END, '더군요'), (r'대요'+_END, '답니다'), (r'(?<!그)래요'+_END, '랍니다'), (r'(?<=[가-힣])죠'+_END, '지요'),
           (r'(?<=[가-힣])이에요'+_END, '입니다'), (r'예요'+_END, '입니다')]
# haeyo -> plain speech
_PLAIN = [(r'안녕하세요', '어서 와'), (r'아니에요', '아니야'), (r'(?<![가-힣])아뇨(?=[,.])', '아니'), (r'(?<=[가-힣])가시라고', '가라고'), (r'(?<![가-힣])네(?=[,.])', '응'), (r'감사합니다|고맙습니다', '고마워'), (r'말씀하세요', '말해 봐'), (r'말씀드', '말했'), (r'가세요|들어가세요', '가'), (r'오세요', '와'), (r'하세요', '해'), (r'보세요', '봐'), (r'주세요', '줘'), (r'계세요', '있어'), (r'받으세요', '받아'), (r'앉으세요', '앉아'), (r'들르세요|들러서', '들러'), (r'사세요', '사'), (r'마세요', '마'),
          (r'하셨어요(?=\?)', '했어'), (r'보셨어요(?=\?)', '봤어'), (r'오셨어요(?=\?)', '왔어'), (r'들으셨어요(?=\?)', '들었어'), (r'셨어요', '셨어'), (r'되세요', '돼'), (r'웬일이세요', '웬일이야'), (r'(물|찾|있|없|괜찮)으세요', lambda m: m[1]+('아' if m[1] in '찾괜찮' else '어')), (r'주실래요', '줄래'), (r'살이요', '살'), (r'(?<=[가-힣])세요', '셔'), (r'그쪽은요', '그쪽은'), (r'봬요', '봐'), (r'이에요'+_END, '이야'), (r'예요'+_END, '야'), (r'(?<=[가-힣])죠'+_END, '지'), (r'(?<=[가-힣])요'+_END, '')]
_ME = [(r'(?<![가-힣])제가(?=\s|[.,]|$)', '내가'), (r'(?<![가-힣])저희', '우리'), (r'(?<![가-힣])제(?=\s)', '내'), (r'(?<![가-힣])저(?=는|도|만|를|한테|보다|랑|더러|의|처럼|까지|야|요)', '나'), (r'(?<![가-힣])전(?=\s)', '난'), (r'(?<![가-힣])저(?=\s(?!쪽|사람|집|번|기))', '나')]
_KEEPS_L = '팔들걸풀열벌길밀물'


def _will(m):
    """'halgeyo' -> 'hagesseumnida': the l goes, unless it is the word's own. Without an l it promises nothing ('soljikhageyo.') and stays."""
    c = m[1]
    n = ord(c)-0xac00
    return m[0] if n % 28 != 8 else (c if c in _KEEPS_L else chr(0xac00+n-8))+'겠습니다'


# Verbs whose formal ending cannot be read off the other one.
_ODD = [(rf'(?<![가-힣]){a}'+_END if alone else a+_END, b) for alone, rows in ((0, '바빠요 바쁩니다 나빠요 나쁩니다 예뻐요 예쁩니다 기뻐요 기쁩니다 슬퍼요 슬픕니다 고파요 고픕니다 골라요 고릅니다 흘러요 흐릅니다 올라요 오릅니다 도와요 돕습니다 고와요 곱습니다 잠가요 잠급니다 담가요 담급니다 파래요 파랗습니다 빨개요 빨갛습니다 하얘요 하얗습니다 어때요 어떻습니다 주울게요 줍겠습니다 도울게요 돕겠습니다 구울게요 굽겠습니다 누울게요 눕겠습니다'),
                                                                                (1, '꺼요 끕니다 떠요 뜹니다 펴요 폅니다 이래요 이렇습니다 저래요 저렇습니다 들을게요 듣겠습니다 물을게요 묻겠습니다')) for a, b in zip(rows.split()[::2], rows.split()[1::2])]


def register(text, lv):
    """haeyo, as it is written, at another level."""
    if lv != POLITE:
        text = levels_ko.forms(levels_ko.subject(text), lv)
    if lv == FORMAL:
        for a, b in _ODD:
            text = re.sub(a, b, text)
        text = re.sub(r'(?<=[가-힣])을게요'+_END, '겠습니다', text)
        text = re.sub(r'(?<!그)([가-힣])게요'+_END, _will, text)
        for a, b in _FORMAL:
            text = re.sub(a, b, text)
        return levels_ko.done(re.sub(r'니다(?=\?)', '니까', level(text, 1)))
    if lv == PLAIN:
        for a, b in _PLAIN+_ME:
            text = re.sub(a, b, text)
        text = levels_ko.done(text)
    return text


class Voice:
    def __init__(self, city, minds, store):
        self.city, self.folk, self.minds, self.store = city, city.folk, minds, store
        self.about = None                                   # Prepared.about
        self.ties = None                                    # relate.Ties
        self.trade = None                                   # Small.work: his trade as one says it
        self.pair = {}                                      # {citizen: level} while two of them talk with each other
        self.folk.spoken, self.folk.hails = self.matter, hails

    # ------------------------------------------------------------------------------------------------ how he speaks to her
    def level(self, p, minute):
        """The level of this pair: changed at most once, by trust, and kept (store ... 'w' 'lv')."""
        own = p.setdefault('vo0', p['vo'][0])
        if p['k'] in self.pair:                             # not to her: to somebody he knows
            p['vo'] = [self.pair[p['k']], p['vo'][1]]
            return p['vo'][0]
        w = self.store.more.get(p['k'], {}).get('w', {})
        if 'lv' in w:
            lv = w['lv']
        else:
            lv = FORMAL if own == FORMAL else POLITE
            q = self.store.get(p['k'], minute)
            if own != POLITE and q and q['gone'] >= 20 and self.minds.trust(p, minute) >= FRIEND:      # not in the middle of a talk
                lv = POLITE if own == FORMAL else PLAIN
                self.store.of(p['k'])['w']['lv'] = lv
        p['vo'] = [lv, p['vo'][1]]                          # everything else that asks how he speaks gets the same answer
        return lv

    def finish(self, p, text):
        """Particles, then the level. '[i-yo].' at the end of a bare noun is a word of its own at every level."""
        lv = p['vo'][0]
        if lv != POLITE:
            text = levels_ko.subject(text)                  # while the marks still tell a name from a thing
        if lv == FORMAL:
            text = re.sub(r'\[이요\](?=[.!]|$)', '입니다', text)
        elif lv == PLAIN:
            text = re.sub(r'\[이요\](?=[.!?]|$)', '', text)
        text = register(particles(ages(text)), lv)
        return re.sub(r'\s+', ' ', re.sub(r'\s+([.?!])', r'\1', text)).strip()

    # ------------------------------------------------------------------------------------------------ a line out of spoken.txt
    def say(self, p, sec, minute, weather='', tags=None, **v):
        """The line that fits best and was not just heard; None if spoken.txt has no such section, '' if nothing fits."""
        if sec not in SAY:
            return None
        F, city = self.folk, self.city
        self.level(p, minute)
        if sec == 'today' and str(v.get('event')).startswith('별일 없어요'):
            sec = 'today_none'
        for z in ('issue', 'more', 'hear'):
            if v.get(z):
                v[z] = self.short(v[z], 100)
        t = set(tags if tags is not None else city.tags(p, minute, weather)) | {('lv0', 'lv1', 'lv2')[p['vo'][0]], p.get('vis') or ''} | ({'together'} if self.pair and city.together else set())
        a = F.age(p)
        extra = self.facts(p, sec, minute, v)
        n = (self.store.rows.get(p['k']) or {'n': 0})['n']
        base = dict(name=F.full(p['k'], 'ko'), first=p['gk'], age=a, street=city.street(p, 'ko'), time=city.clock(minute, True), call=F.calls[p['vo'][1]][1])
        base.update({k: z for k, z in v.items() if z is not None})
        base.update(extra)
        some = []
        for i, (cond, text) in enumerate(SAY[sec]):
            if not W.holds(cond, t, {'a': a}) or any(base.get(z) in (None, '') for z in W.names(text)):
                continue
            special = sum(4 if c.startswith(W.FIRST) else 1 for c in cond if not c.startswith('!'))      # what he has to say to her comes first
            if a < 14:                                      # what was written for grown people is not put into a child's mouth
                special += 4*any(c.startswith('a<1') for c in cond)-1.5*any(c[-1] in '+-' for c in cond)
            some.append((3.4*(('ko', sec, i) in city.lately)-.9*special+1.6*W.draw(f'{p["k"]}{sec}{i}{n}{int(minute)//40}', 1000)/1000, i))
        if not some:
            return ''
        i = min(some)[1]
        city.lately.append(('ko', sec, i))
        text = re.sub(r'\{([a-z_]+)\}', lambda m: str(base[m[1]]), SAY[sec][i][1])
        return self.finish(p, re.sub(r'(?<=[는은을를ㄹ가-힣]) 것\.?$', ' 거요.', text) if sec in ('want', 'fear', 'regret', 'proud') else text)

    @staticmethod
    def matter(m, q, k):
        """The Korean of spoken.txt for a row of matters.txt, or None: called by sheets.py for whatever is said of a matter."""
        role, stage, end, reach = q[:4]
        d = MATTER.get(m['k'], {})
        mark = ('' if role == 'a' else role+':')+reach+(str(stage) if stage else '')+('/'+end if end else '')
        some = [d[z] for z in (mark+"'"*i for i in range(9)) if z in d and M.have(m, d[z])]
        return some[W.draw(f'{k}{mark}', len(some))] if some else None

    def facts(self, p, sec, minute, v):
        """What a section needs beyond what city.py hands over."""
        if sec == 'work':
            new = any(self.folk.matters[r[0]]['k'] == 'first_job' and r[1] == 'a' for r in p.get('mat', ()))
            return dict(work_ko=self.work(p), **({'n': None, 'since': None} if new else {}))
        if sec == 'lara_known' and self.about:
            q = self.store.get(p['k'], minute) or {'topics': (), 'gone': 99}
            t = [z[0] for z in q['topics'] if z[0] not in PLAIN_TALK and (q['gone'] >= 20 or minute-z[1] >= 20)]
            return dict(topic=talk_of(self.about(t[-1], 'ko', p)) if t else None)
        if sec == 'pocket':
            said = str(v.get('pocket') or '')
            return dict(pocket=None, thing=said) if re.search(r'[요다]$|[.!?] ', said) else {}
        if sec == 'likes':
            return dict(skill=v.get('hobby') if v.get('hobby') in SKILL else None)
        if sec == 'family':
            return dict(family_ko=self.family(p))
        if sec == 'doing':
            now, _, after, there = self.city.position(p, minute)
            return dict(late_ko='' if there else '늦어서 빨리 가 봐야 해요.', doing_ko=self.doing(p, now, there), with_ko=self.along(p, now), next_ko='그다음엔 '+self.doing(p, after, False) if after is not None and after[2] != now[2] else '')
        return {}

    # ------------------------------------------------------------------------------------------------ put together from the record
    def work(self, p):
        F = self.folk
        text = self.trade(p, 'ko') if self.trade else None
        if text:
            return text
        if p.get('vis'):
            for a, b in VISITOR:
                m = re.fullmatch(a, p['own_work'][1])
                if m:
                    return m.expand(b)
            return p['own_work'][1]+'[이에요].'
        if 'own_work' in p:                                 # one of the known faces: 'the busker, a squeezebox and a hat'
            one, *more = re.split(r'[,.] ', p['own_work'][1])
            more = [re.sub(r'아님$', '아니에요', z) for z in more]
            one = one[:-2]+'였어요.' if one.endswith('였다') else one[:-2]+'알아요.' if one.endswith('안다') else one+('[을] 해요.' if one.endswith(('일', '운전')) else '[이에요].')
            return one+(f' {more[0]}.' if len(more) == 1 and more[0][-1] == '요' else f' {more[0]}[이요].' if len(more) == 1 and more[0][-1] != '다' and len(more[0]) < 20 else '')
        if p.get('job'):
            key, t, *_ = p['job']
            title = F.titles[t][1]
            if key == 'own':
                return f'혼자 {title} 일을 해요.'
            if key == 'sea':
                return f'배 타요. {title}[인데] 지금은 휴가고요.'
            if key == 'away':
                return f'다른 도시로 출퇴근해요. {title}[이에요].'
            firm = F.firm(key, 'ko')
            if title in ('가게 주인', '주인'):
                kind = F.trades.get(F.firms[key][4]) if key in F.firms and F.firms[key][4] else None
                if kind and kind[1].split()[-1] in firm:
                    return f'{firm}[을] 해요.'
                return f'{firm}[이라고], {kind[1] if kind else "가게"}[을] 해요.'
            if title == '가게 점원':
                return f'{firm}에서 일해요.'
            words = title.split()
            if words and firm.endswith(words[0]):
                title = ' '.join(words[1:]) or title        # 'the school, a school's teacher'
            return f'{firm}에서 {title}[으로] 일해요.'
        st = p['st']
        if st in ('school', 'student') and p['sch'] and (not p['sch'][-1][2] or st == 'student'):
            return F.firm(p['sch'][-1][0], 'ko')+' 다녀요.'
        last = p['past'][-1] if p['past'] else None
        was = F.titles[last[1]][1] if last and last[1] in F.titles else ''
        if st == 'retired':
            return f'{was}[이었어요]. 지금은 은퇴했고요.' if was else '은퇴했어요.'
        return {'tot': '아직 학교 안 다녀요.', 'home': '집안일 해요.', 'idle': '지금은 일을 찾고 있어요.', 'sick': '몸이 안 좋아서 쉬고 있어요.'}.get(st, '그냥 집에 있어요.')

    def family(self, p):
        """Who is at home, counted rather than listed."""
        F, a = self.folk, self.folk.age(p)
        kin = p['kin']
        any_ = lambda *s: s[W.draw(f'{p["k"]}family{s[0]}', len(s))]     # the same man says it the same way
        one = lambda *r: next((ref for q, ref in kin if q in r), None)
        if a < 18:
            up = [w for w, r in (('엄마', 'mother'), ('아빠', 'father'), ('새아빠', 'stepfather'), ('새엄마', 'stepmother')) if any(q == r and ref in p['hh'] for q, ref in kin)]
            mine = int(p['b'][:4])
            sib = []
            for q, ref in kin:
                w = q.replace('half_', '')
                if w in ('brother', 'sister') and (isinstance(ref, str) or ref in p['hh']):
                    old = F.bare(ref)[5] < mine
                    sib.append((('형' if p['sex'] == 'm' else '오빠') if w == 'brother' else '누나' if p['sex'] == 'm' else '언니') if old else '동생')
            rows = up+[w if sib.count(w) == 1 else f'{w} {len2(sib.count(w))}' for w in dict.fromkeys(sib)]
            return (glue(rows)+' 있어요.' if rows else '할머니랑 살아요.' if any(q == 'grandmother' for q, _ in kin) else '식구가 별로 없어요.')+(' 형제는 없고요.' if not sib and up else '')
        mate = one('wife', 'husband', 'partner')
        late = one('late_wife', 'late_husband')
        kids = [(q, F.age(F[ref]) if isinstance(ref, int) else 1997-F.bare(ref)[5]) for q, ref in kin if q in ('son', 'daughter') and not (isinstance(ref, str) and F.others[ref][6])]
        small = [q for q, n in kids if n < 18]
        big = [q for q, n in kids if n >= 18]
        count = lambda rows: (('아들' if rows[0] == 'son' else '딸')+' '+('하나' if len(rows) == 1 else len2(len(rows))) if len(set(rows)) == 1 else '애들 '+len2(len(rows)))
        he = '아내' if p['sex'] == 'm' else '남편'
        if mate is not None:
            q = next(q for q, r in kin if r == mate)
            who = he if q != 'partner' else '같이 사는 사람'
            if small:
                return f'{who}[이랑] {count(small)} 있어요.'+(any_('', ' 집이 늘 시끄럽죠.', ' 조용할 날이 없어요.', '') if a < 50 else '')
            return any_(f'{who}[이랑] 둘이 살아요.', f'{who}[이랑] 저, 둘이에요.', f'{who} 있어요. 둘이 살아요.')+(any_(' 애들은 다 컸고요.', ' 애들은 다 커서 나갔어요.', ' 애들은 따로 살고요.') if big else '')
        if late is not None:
            y = F.others[late][6] if isinstance(late, str) else None
            return f'{he}[은] {f"{y}년에 " if y else ""}먼저 갔어요.'+(f' {count(small)}[이랑] 살아요.' if small else ' 애들은 다 컸고요.' if big else '')
        if small:
            return f'{count(small)}[이랑] 살아요.'
        up = [w for w, r in (('어머니', 'mother'), ('아버지', 'father')) if any(q == r and ref in p['hh'] for q, ref in kin)]
        if up:
            return ('부모님이랑' if len(up) == 2 else up[0]+'랑')+' 같이 살아요.'
        near = self.city.kin_here(p)
        if near is not None and W.draw(f'{p["k"]}near', 2):
            elder = (F.rel(p, near) or '').endswith(('mother', 'father'))
            return f'혼자 살아요. {F.called(p, near, "ko", long=True)}[이] 가까이 {"사시" if elder else "살"}고요.'
        if p.get('vis'):
            return any_('집에 가면 저 혼자예요.', '혼자 살아요.', '아직 혼자예요.') if p['vis'] in ('commuter', 'student', 'rep') else any_('오늘은 혼자 왔어요.', '오늘은 저 혼자예요.', '혼자 왔어요. 그게 편해서요.')
        return any_('혼자 살아요.', '저 혼자예요.', '혼자 살아요. 편하긴 해요.', '혼자예요. 조용하고 좋아요.', '저 하나예요. 설거지도 하나고요.', '혼자 살아요. 밥은 잘 챙겨 먹어요.' if a < 40 else '혼자 살아요. 익숙해졌어요.', '혼자 살아요. 저랑은 대체로 잘 지내요.' if 'hum+' in self.city.tags(p, 0) else '혼자 살아요.')

    def along(self, p, row):
        with_ = [w for w in ([row[4]] if row[4] >= 0 else [])+list(row[5])]
        return self.folk.called(p, with_[0], 'ko', long=True)+'[이랑] 같이요.' if with_ else ''

    def doing(self, p, row, there):
        """Where he is off to, in a word or two: to her it matters what for, not the number of the house."""
        F = self.folk
        why, place = row[2], F.places[row[1]]
        kind, name = place[0], place[2]
        shop = name if place[6] else ''
        if p.get('vis') and why == HOME and kind in ('station', 'edge') and row[0] < 12*60:
            return '지금 막 도착했어요.'
        if p.get('vis') and why in (HOME, BACK):
            return {'ferry': '이제 배 타러 가요.', 'coach': '관광버스로 돌아가요.', 'sailor': '배로 돌아가는 길이에요.', 'driver': '차로 돌아가요.'}.get(p['vis'], '이제 역으로 가요.')
        if why in (HOME, BACK):
            return '집에 있어요.' if there else '집에 가는 길이에요.'
        if why == WORK:
            return '일하는 중이에요.' if there else '일하러 가요.'
        if why == SCHOOL:
            return '학교에 있어요.' if there else '학교 가요.'
        if why == SHOP:
            return f'{shop+"에서 " if shop else ""}뭐 좀 사고 있어요.' if there else f'{shop+"에 " if shop else ""}뭐 좀 사러 가요.'
        if why == LUNCH:
            return '점심 먹고 있어요.' if there else '점심 먹으러 가요.'
        if why == PUB:
            return ('놀러 나왔어요.' if there else '놀러 가요.') if F.age(p) < 18 else '한잔하고 있어요.' if there else f'{shop+"에 " if shop else ""}한잔하러 가요.'
        if why == MARKET:
            return '장 보고 있어요.' if there else '장 보러 가요.'
        if why == STATION:
            return '버스 기다려요.' if there else '버스 타러 가요.'
        if why == REST:
            return '잠깐 쉬고 있어요.' if there else '바람 쐬러 가요.'
        if kind in ('home', 'works', 'office') and not shop:
            return '아는 집에 놀러 왔어요.' if there else '친구 집에 가요.' if F.age(p) < 18 else '아는 집에 좀 들르려고요.'
        if kind == 'edge':
            return '산책하고 있어요.' if there else '시내 밖까지 좀 걸으려고요.'
        if kind in ('quay', 'grass', 'bench', 'stop', 'post', 'phone', 'news'):
            return '바람 쐬고 있어요.' if there else '바람 쐬러 가요.'
        if kind == 'monument':
            return '사람 좀 만나려고요.'
        what = shop or name
        return f'{what} 구경하고 있어요.' if there else f'{what}에 가요.'

    def grew(self, p):
        """Where he comes from: one or two sentences of the record."""
        rows = M.sentences(self.folk.childhood(p, 'ko'))
        house = lambda s: re.sub(r' \S*\d\S*(?:번지|호)(?=[ 에]\S*.*태어)', '', s)
        if 'own_up' in p:
            if re.search('태어|자랐|컸|왔|살았', rows[0]):
                return ' '.join(rows[:2])
            base = M.sentences(self.folk.childhood({k: v for k, v in p.items() if k != 'own_up'}, 'ko'))
            first = [house(s) for s in base if '태어' in s][:1] or ([f'{p["came"][0]}년에 왔어요.'] if p.get('came') else [])
            return ' '.join(first+rows[:1])
        rows = [s for s in rows if s]
        if not any(re.search('태어|자랐|컸|왔', s) for s in rows):      # the record has no cradle for him: when he came, or since when he is here
            c = p.get('came')
            place = W.term('places', c[2], 'ko') if c and c[1] == 'post' else ''
            if re.search('[가-힣]', place):
                return f'{place}에서 살다가 {c[0]}년에 왔어요.'
            return ('여기서 컸어요. '+rows[0] if rows else f'{p["since"]}년부터 여기 살았어요.')
        first = house(next((s for s in rows if '태어' in s), rows[0]))
        first = re.sub(r'태어나 (\d+년)', r'태어나서 \1', first)
        two = next((s for s in rows if '남매' in s or '외동' in s), '')
        return (first+' '+two).strip() if two and two != first else first

    @staticmethod
    def short(text, most=62):
        """The first sentences that go into one turn: at least one, at most two."""
        rows = M.sentences(text)
        for i in range(1, len(rows)):                       # who it is about is not named again in the next breath
            m = re.match(r'(\S+?)(이|가|은|는|\[이\]|\[은\]) ', rows[i])
            if m and len(m[1]) > 1 and re.search(rf'(?:^|\s){re.escape(m[1])}(?:이|가|은|는|\[이\]|\[은\]) ', rows[i-1]):
                rows[i] = rows[i][m.end():]
        out = rows[0]
        if len(rows) > 1 and len(out)+len(rows[1]) < most:
            out += ' '+rows[1]
        return out


PLAIN_TALK = ('lara', 'name', 'age', 'hello', 'told', 'doing', 'way')          # nobody would say later that this is what they had talked about


def talk_of(text):
    """'the claim' -> 'talk of the claim'"""
    return text if text.endswith('얘기') else text+' 얘기'


def hails(p, text):
    """What a visitor has on his mind, with where he is from before it, as most of them would say it: a few texts serve them all."""
    first = M.sentences(text)[0]
    if W.draw(f'{p["k"]}hails', 100) >= 80 or p['adk'] in first or not re.search('[가-힣]$', p['adk']):
        return text
    kind = 0 if p['vis'] == 'sailor' else 1 if p['vis'] in ('commuter', 'student') else 2
    if '는데' in first or '인데' in first:                  # one of these is enough for a sentence
        how = ('저 {} 사람이에요. ', '{}에서 매일 다녀요. ', '{}에서 왔어요. ')[kind]
    else:
        how = '집은 {}인데, ' if kind == 2 and '왔' in first else ('저 {} 사람인데, ', '{}에서 매일 다니는데, ', '{}에서 왔는데, ')[kind]
    return how.format(p['adk'])+text


def len2(n):
    return ['', '하나', '둘', '셋', '넷', '다섯', '여섯', '일곱', '여덟', '아홉', '열'][n] if n < 11 else str(n)


def glue(rows):
    """'eomma, appa-rang dongsaeng'"""
    if len(rows) < 2:
        return ''.join(rows)
    return ', '.join(rows[:-1])+('이랑 ' if final(rows[-2]) else '랑 ')+rows[-1]
