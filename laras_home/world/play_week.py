"""A player who lives a week in Kingsmere: offline, with a model that only repeats what the prompt gives it.

    python -B -I play_week.py [kingsmere.folk] [--ko] [--talks 12] [--cards 45] [--common 20] [--seed 1] [--show 3] [--all]

She lodges in the town, walks about, speaks to whoever is near and to those she knows, clicks one of the three questions (45 in
a hundred), types a common one (20) or something of her own (35), keeps most promises and sleeps at night. Printed at the end:
how much of it needed a model and what that cost, what was said twice, what stood against a person's record, and how long it
took to be ready. --all runs three kinds of player and both languages.
"""
import json
import math
import random
import sys
import time
from collections import Counter, deque
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import citizens
from townsfolk import budget, overheard
from townsfolk.city import City
from townsfolk.night import Night
from townsfolk.recall import Store
from townsfolk.thought import Job, Thinker, record, strange

DAY = 1440
COMMON = {'en': '''Hello|Hi there|What's your name?|How are you?|You all right?|What's wrong?|What do you do?|Do you like your job?|How long have you worked there?|Are you married?|Do you have kids?|Where do you live?|How long have you lived here?|Where are you going?|What time is it?|Nice weather|Where's the library?|How do I get to the station?|Any news?|What's on in town today?|Do you know who I am?|Do you remember me?|What do you do for fun?|Did you grow up here?|Why?|And then?|Go on|What will you do?|Who told you?|I'm sorry to hear that|Good luck|Thank you|Bye|I'll come back tomorrow|What's in your pocket?|Are you afraid of anything?|I like your coat''',
          'ko': '''안녕하세요|저기요|이름이 뭐예요?|잘 지내세요?|괜찮으세요?|무슨 일 있어요?|무슨 일 하세요?|일은 재밌어요?|거기서 일한 지 얼마나 됐어요?|결혼하셨어요?|아이 있어요?|어디 사세요?|여기 산 지 오래됐어요?|어디 가세요?|지금 몇 시예요?|날씨 좋네요|도서관이 어디예요?|역까지 어떻게 가요?|새로운 소식 있어요?|오늘 시내에 뭐 있어요?|제가 누군지 아세요?|저 기억해요?|쉬는 날엔 뭐 해요?|여기서 자랐어요?|왜요?|그래서요?|계속해 봐요|어떻게 할 거예요?|누가 그래요?|안됐네요|힘내세요|고마워요|잘 가요|내일 다시 올게요|주머니에 뭐 있어요?|무서운 거 있어요?|외투가 예쁘네요'''}
OWN = {'en': '''What would you change about this town?|Do you believe in ghosts?|What do you think of the new government?|What's the worst thing that ever happened to you?|Have you ever been in love?|Tell me a secret|If you could go anywhere, where would it be?|What did you want to be when you were small?|Do you trust your neighbours?|What do you think about when you can't sleep?|Is there anybody you miss?|What would your mother say about it?|Do you ever feel like leaving?|I climbed a tower in Cambodia once. Have you ever climbed anything?|What makes you laugh?|Do you think people can change?|What's the bravest thing you've done?|Who do you talk to when things go wrong?|Would you do it all again?|What's the sea like here in winter?|I'm looking for something old. Older than the Minster.|What do you do with your money?|Were you happy as a child?|What do you want for your children?|Do you think I should stay here?|That doesn't sound fair at all|You sound tired of it|What did they say to that?|And how did that make you feel?|Doesn't that worry you?|I would have done the same|Who else knows about this?|What would happen if you said no?|You should talk to them about it|What would you do in my place?''',
       'ko': '''이 도시에서 하나만 바꿀 수 있다면 뭘 바꾸고 싶어요?|귀신 믿어요?|새 정부는 어떻게 생각해요?|살면서 제일 힘들었던 일이 뭐예요?|사랑에 빠져 본 적 있어요?|비밀 하나만 말해 줘요|어디든 갈 수 있다면 어디로 가고 싶어요?|어릴 때 꿈이 뭐였어요?|이웃들은 믿을 만해요?|잠이 안 올 땐 무슨 생각 해요?|보고 싶은 사람 있어요?|어머니라면 뭐라고 하셨을까요?|떠나고 싶을 때는 없어요?|전 캄보디아에서 탑에 올라간 적이 있어요. 높은 데 올라가 봤어요?|뭐가 제일 웃겨요?|사람은 변할 수 있다고 생각해요?|제일 용감했던 일이 뭐예요?|힘들 땐 누구한테 말해요?|다시 태어나도 그렇게 살 거예요?|겨울 바다는 어때요?|오래된 걸 찾고 있어요. 대성당보다 더 오래된 거요.|돈 벌면 어디에 써요?|어릴 때 행복했어요?|아이들이 어떻게 살았으면 좋겠어요?|제가 여기 더 있어도 될까요?|그건 너무 불공평하네요|이제 지치신 것 같아요|그쪽에선 뭐라고 했어요?|그때 기분이 어땠어요?|불안하진 않아요?|저라도 그랬을 거예요|이 일 아는 사람 또 있어요?|싫다고 하면 어떻게 되는데요?|그분들이랑 얘기를 해 보셔야죠|저라면 어떻게 했을 것 같아요?'''}
TONES = 'plain warm dry curt low merry nervous tender'.split()


class Echo:
    """A model that knows nothing but the prompt: it says one thing out of the sheet, sometimes badly, sometimes not at all."""
    def __init__(self, thinker, rnd):
        self.t, self.r = thinker, rnd

    def __call__(self, job):
        r, p = self.r, self.t.folk[job.k]
        dice = r.random()
        if dice < .015:
            return None                                     # nothing came
        if dice < .04:
            return r.choice(['{"line":"I read it on my smartphone.","tone":"dry"}', '{"line":"Mr Zebedee lent me £98,712."}', 'I am sorry, as an AI', '{"tone":"dry"}'])
        rows = self.t.prepared.lore(p, job.minute, job.lang)
        care = self.t.prepared.care(p, job.lang, job.minute) or {}
        rows += [('issue', care[n]) for n in ('open', 'stake', 'decide') if n in care]
        said = ' '.join(b for _, b, _ in self.t.store.words.get(job.k, ()))
        fresh = [s for _, s in rows if s not in said and len(s) < (150 if job.lang == 'ko' else 260)] or [self.t.city.say(p, 'other', job.minute, job.lang)]
        out = {'line': r.choice(fresh), 'tone': r.choice(TONES), 'act': r.choice(['', 'think', 'shrug', 'yes', 'look_away']), 'feels': {r.choice(['joy', 'sorrow', 'fondness', 'trust', 'trust', 'surprise']): r.choice([1, 1, 2, -1])},
               'tells': r.choice([0, 1, 1, 2]), 'next': 'go' if r.random() < .06 else 'stay', 'keep': r.choice(['She asked, and then she waited for the answer.', 'She does not talk like people here.', 'She stood in the wind and listened.', ''])}
        if 'you may let her move you' in job.scene['user'] and r.random() < .5:
            out['promise'] = {'by': 'me', 'what': r.choice('AB'), 'when': ''}
        text = json.dumps(out, ensure_ascii=False)
        return '```json\n'+text+'\n```' if dice > .9 else text


class Week:
    def __init__(self, folk, lang='en', seed=1, talks=12, cards=45, common=20, days=7, show=0, kind='gemini', path=None, city=None):
        self.r, self.lang, self.talks, self.cards, self.common, self.days, self.show = random.Random(seed), lang, talks, cards, common, days, show
        self.clock = 1_700_000_000.
        self.store = Store(path)
        self.city = city or City(folk, self.store)
        self.city.memory = self.store
        self.city.last.clear()
        self.city.lately.clear()
        self.gov = budget.Governor(self.store, kind, 'gemini-3.1-flash-lite', clock=lambda: self.clock)
        self.t = Thinker(self.city, self.store, self.gov)
        self.t.ties.load()
        self.t.large = True
        self.model, self.night = Echo(self.t, random.Random(seed+9)), Night(self.t)
        self.pairs = overheard.Overheard(self.t)
        self.t.prepared.scene_heard = lambda p, minute, lang: overheard.hearsay(self.t, p, minute, lang)
        self.ends = {i: m['e'] for i, m in enumerate(self.city.folk.matters)}
        self.said, self.lately, self.known = [], deque(maxlen=40), {}
        self.n, self.bad, self.took, self.ready = Counter(), [], [], []
        self.hours, self.hour = [], 0
        self.at = next(q[4:6] for q in self.city.folk.places if q[0] == 'station')
        self.weather = ''

    def near(self, minute):
        """[citizens out of doors near her], the nearest first; she has moved on a little."""
        F = self.city.folk
        place = self.r.choice(F.places)
        self.at = tuple(a+(b-a)*min(1, 40/max(1, math.dist(self.at, place[4:6]))) for a, b in zip(self.at, place[4:6]))
        out = []
        for k in self.r.sample(range(F.n), 420):
            now, _, _, there = self.city.position(F[k], minute)
            if now[2] not in (0, 6) or not there:
                out.append((math.dist(F.places[now[1]][4:6], self.at), k))
        return [k for _, k in sorted(out)[:6]]

    def whom(self, minute, near):
        """Somebody who waits for her, somebody she has met, or somebody new."""
        due = [k for k, _ in self.store.waiting(minute)]
        if due and self.r.random() < .75:
            return self.r.choice(due)
        old = [k for k, q in self.store.rows.items() if minute-q['last'] > 200]
        if old and self.r.random() < .33:
            return self.r.choices(old, [1+self.store.important(k) for k in old])[0]
        return near[0] if self.r.random() < .6 or len(near) < 2 else self.r.choice(near[1:])

    def words(self, k, minute):
        """(what she says, which kind)."""
        dice = self.r.random()*100
        offered = self.t.prepared.offered.get(k) or self.t.prepared.suggest(self.city.folk[k], minute, self.lang, self.weather)
        if dice < self.cards and offered:
            return self.r.choices(offered, [3, 2, 1.5][:len(offered)])[0].text, 'card'
        if dice < self.cards+self.common:
            return self.r.choice(COMMON[self.lang].split('|')), 'common'
        return self.r.choice(OWN[self.lang].split('|')), 'own'

    def exchange(self, k, minute, text, kind):
        a = time.perf_counter()
        got = self.t.plan(k, minute, self.lang, text, self.weather)
        if isinstance(got, Job):
            self.gov.begin(k)
            self.clock += self.r.uniform(.8, 3.5)
            raw = self.model(got)
            sent = got.size-self.t.ANSWER
            front = budget.tokens(got.scene['system'])
            kept = front if self.front == (k, front) else 0 # the same person within the talk: the front comes out of the cache
            self.front = k, front
            got = self.t.finish(got, raw, (sent, kept, budget.tokens(raw)) if raw else None)
        else:
            self.took.append(time.perf_counter()-a)
        self.n[f'{kind}>{got.source}'] += 1
        self.n['all'] += 1
        self.judge(k, minute, text, got)
        return got

    def judge(self, k, minute, text, r):
        """Said twice, and against the record."""
        p = self.city.folk[k]
        mine = [s for w, m, s in self.said if w == k and minute-m < 60]
        if r.line in mine:
            self.n['twice in a talk'] += 1
        if len(r.line) > 24 and r.line in self.lately:
            self.n['heard within forty'] += 1
        self.lately.append(r.line)
        if r.source not in ('small', 'large'):
            key = k, minute//DAY, len(self.store.courses)
            if key not in self.known:
                self.known[key] = record(self.t, p, minute)
            why = strange(r.line, self.lang, self.known[key]+self.city.clock(minute, self.lang == 'ko'), self.city.folk.age(p))
            if why:
                self.bad.append((k, minute, text, r.line, why))
        c = self.t.prepared.care(p, self.lang, minute)
        trust = self.t.minds.trust(p, minute)
        if c and 'trust' in c and c['trust'] in r.line and trust < 70:
            self.bad.append((k, minute, text, r.line, f'told too soon, at {trust}'))
        self.said.append((k, minute, r.line))

    def run(self):
        for day in range(self.days):
            minute = day*DAY+9*60+20
            step = (22.5-9.5)*60/self.talks
            self.weather = 'rain' if self.r.random() < .3 else ''
            for n in range(self.talks):
                minute = day*DAY+int(9*60+20+step*n+self.r.uniform(0, step*.5))
                self.t.day_over(minute)
                near = self.near(minute)
                if not near:
                    continue
                for k in near:
                    a = time.perf_counter()
                    self.t.brief(k, minute, self.lang, self.weather)
                    self.ready.append(time.perf_counter()-a)
                k = self.whom(minute, near)
                self.t.brief(k, minute, self.lang, self.weather)
                self.front = None
                self.clock += step*60/20*.55                # a day of the town is seventy-two minutes; she also walks, climbs and looks
                loud = self.show and self.n['talks'] >= self.show_from
                if loud:
                    self.show -= 1
                    p = self.city.folk[k]
                    print(f'\n{self.city.folk.full(k, self.lang)}, {self.city.folk.age(p)}, day {day+1} {minute//60 % 24}:{minute % 60:02d}. ({self.t.briefs[k]["first"].line})')
                self.n['talks'] += 1
                for turn in range(min(9, 2+int(self.r.expovariate(1/2.6)))):
                    minute += 1
                    self.clock += self.r.uniform(9, 24)
                    text, kind = self.words(k, minute)
                    r = self.exchange(k, minute, text, kind)
                    self.t.prepared.suggest(self.city.folk[k], minute, self.lang, self.weather)
                    if loud:
                        print(f'  > {text}\n    {r.line}   [{r.source}{", "+r.id if r.id else ""}, {r.tone}]')
                    if r.next == 'go' and self.r.random() < .7:
                        break
                if self.r.random() < .15:
                    self.listen(minute+3)
                h = int(self.clock//3600)
                if h != self.hour:
                    self.hour = h
                self.hours.append(self.gov.used()[0])
            scene, who = self.night.scene(day*DAY+DAY-30)
            if who:
                size = self.night.size(scene, who)
                if self.gov.may(who[0], size, True):
                    self.gov.counts['night'] += 1
                    self.gov.charge(size-45*len(who), 45*len(who))
                    self.night.finish(who, day*DAY+DAY-30, json.dumps({f'k{k:04d}': {'think': 'She waited for the end of the sentence.', 'do': self.r.choice(['none', 'none', 'tell', 'seek'])} for k in who}))
                else:
                    self.night.finish(who, day*DAY+DAY-30, None)
            self.clock += 60
        self.store.save()
        for i, e in self.ends.items():
            self.city.folk.matters[i]['e'] = e
        return self

    show_from = 14

    def listen(self, minute):
        """She stands beside two who talk: past them, or long enough."""
        F = self.city.folk
        for k in self.r.sample(range(F.n), 60):
            ties = [q[1] for q in F[k]['tie'] if q[3] >= 50]
            if ties and F.age(F[k]) > 17:
                self.n['pairs'] += 1
                self.pairs.begin(k, ties[0], minute, self.lang, self.weather, 0.)
                if self.r.random() < .4 and self.pairs.due(6.):
                    s = self.pairs.scene()
                    size = self.pairs.size(s)
                    if self.gov.may(k, size):
                        self.gov.counts['overheard'] += 1
                        self.gov.charge(size-200, 200)
                        two = ('그건 몰랐네요.', '저도 어제 알았어요.') if self.lang == 'ko' else ('I never knew that.', 'Nor did I, till yesterday.')
                        self.pairs.finish(dict(self.pairs.on), json.dumps({'lines': [['A', two[0]], ['B', two[1]]], 'gist': 'They were talking low, and stopped when somebody passed.', 'gist2': '소곤거리다가 누가 지나가니까 뚝 그쳤대요.' if self.lang == 'ko' else 'They were talking low, and stopped when somebody passed.'}))
                return

    def report(self):
        c, g = self.n, self.gov
        free = sum(v for q, v in c.items() if '>' in q and q.partition('>')[2] not in ('small', 'large'))
        by = lambda kind: (sum(v for q, v in c.items() if q.startswith(kind+'>') and q.partition('>')[2] not in ('small', 'large')), sum(v for q, v in c.items() if q.startswith(kind+'>')))
        q = lambda rows, part: sorted(rows)[min(len(rows)-1, int(len(rows)*part))]*1000 if rows else 0
        size = len(self.store.bounded().encode())
        calls = g.counts['small']+g.counts['large']
        real = (self.clock-1_700_000_000.)/3600
        print(f'{self.lang}  cards {self.cards} common {self.common} own {100-self.cards-self.common}:  {c["talks"]} talks, {c["all"]} exchanges, {len(self.store.rows)} people met, {real:.1f} hours of play')
        print(f'  without a model {100*free/c["all"]:.0f} %   (offered {"%d/%d" % by("card")}, common {"%d/%d" % by("common")}, her own {"%d/%d" % by("own")})')
        print(f'  requests: small {g.counts["small"]}, large {g.counts["large"]}, nights {g.counts["night"]}, overheard {g.counts["overheard"]} of {c["pairs"]} pairs; not used {g.counts["refused"]}, nothing came {g.counts["failed"]}, from the cache of answers {g.counts["cached"]}')
        print(f'  tokens: sent {g.sent:,} (of these {g.kept:,} a repeated front), written {g.written:,}; a talk request {(g.sent/max(1, calls)):.0f} + {(g.written/max(1, calls)):.0f}; most in an hour {max(self.hours):,} of {g.hour:,}; all together {(g.sent+g.written)/real:,.0f} an hour')
        print(f'  said twice in one talk {c["twice in a talk"]} ({100*c["twice in a talk"]/c["all"]:.1f} %), the same words within forty lines {c["heard within forty"]} ({100*c["heard within forty"]/c["all"]:.1f} %), against the record {len(self.bad)}')
        print(f'  ready before she speaks in {q(self.ready, .5):.0f} ms (nine of ten under {q(self.ready, .9):.0f}); a prepared answer in {q(self.took, .5):.0f} ms (nine of ten under {q(self.took, .9):.0f}, most {q(self.took, 1):.0f}); saved {size/1000:.0f} KB')
        moments = Counter(m.kind for z in self.store.more.values() for m in z['m'])
        ways = Counter(z['st'] for w in self.store.more.values() for z in w['p'])
        print(f'  remembered: {dict(moments.most_common())}; promises {dict(ways)}; lives that took another course {len(self.store.courses)}')
        for k, minute, text, line, why in self.bad[:6]:
            print(f'    ! k{k:05d} {why}: {text!r} -> {line!r}')
        return self


def main(args):
    folk = citizens.folk_file(next((a for a in args if a.endswith('.folk')), None))
    if not folk:
        print(__doc__)
        return 1
    num = lambda name, default: int(args[args.index(name)+1]) if name in args else default
    k = dict(talks=num('--talks', 12), seed=num('--seed', 1), days=num('--days', 7))
    if '--all' in args:
        city = City(folk)
        for lang in ('ko', 'en'):
            for cards, common in ((45, 20), (70, 15), (0, 35)):
                Week(folk, lang, cards=cards, common=common, city=city, **k).run().report()
        return 0
    Week(folk, 'ko' if '--ko' in args else 'en', cards=num('--cards', 45), common=num('--common', 20), show=num('--show', 3), **k).run().report()
    return 0


if __name__ == '__main__':
    if hasattr(sys.stdout, 'reconfigure'):
        sys.stdout.reconfigure(encoding='utf8')
    sys.exit(main(sys.argv[1:]))

