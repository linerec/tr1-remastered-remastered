"""What the people of Kingsmere think, remember, promise and are asked for nothing. No live services: a mock server on this PC.

python -B -I test_thought.py [kingsmere.folk]    (or TRR_CITY_FOLK; skipped without the file)
"""
import json
import re
import struct
import sys
import tempfile
import threading
import time
import unittest
from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parent))
import citizens
import providers as api
import thoughtdesk
import thoughtwire as wire
from townsfolk.spoilers import BEFORE, CHAPTERS, spoils
from townsfolk import budget, korean as K, matters as M, mind, overheard, prepared as P, recall as R, relate, relations as L, small, thought as T
from townsfolk.city import City, topic
from townsfolk.ko import of_you
from townsfolk.night import Night

FOLK = citizens.folk_file(next((a for a in sys.argv[1:] if a.endswith('.folk')), None))
SRC = Path(__file__).resolve().parent.parent.parent/'src'
MIN, DAY = 14*60, 1440
MILD = [40, 60, 50, 50, 50, 50, 50, 50, 50, 50]             # a temper that dwells on nothing


class Mock(BaseHTTPRequestHandler):
    """A model on this computer: says what say() makes of the request, and keeps what it was sent."""
    say, seen, wait = None, [], 0

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        Mock.seen.append(body)
        time.sleep(Mock.wait)
        raw = json.dumps({'choices': [{'message': {'content': Mock.say(body)}}], 'usage': {'prompt_tokens': 1000, 'completion_tokens': 90, 'prompt_tokens_details': {'cached_tokens': 800}}}).encode()
        self.send_response(200)
        self.send_header('Content-Length', str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def log_message(self, *a):
        pass


class Plain(unittest.TestCase):
    """What needs no people."""
    def test_mending(self):
        good = {'line': 'Hello.', 'tone': 'dry'}
        for raw in ('{"line":"Hello.","tone":"dry"}', '```json\n{"line":"Hello.","tone":"dry"}\n```', 'Here you are: {"line":"Hello.","tone":"dry",} and that is all', '{“line”: “Hello.”, “tone”: “dry”}'):
            self.assertEqual(T.split_json(raw), good, raw)
        self.assertEqual(T.split_json('{"line":"Cut off he'), None)
        self.assertEqual(T.split_json('{"line":"It broke off after this.","tone":"dr')['line'], 'It broke off after this.')
        self.assertEqual(T.split_json('Just a line.')['line'], 'Just a line.')
        r = T.read({'line': ' *sighs* I  am tired. ', 'tone': 'weary', 'act': 'Look Round', 'feels': {'joy': 9, 'love': 3, 'trust': '2'}, 'tells': 7, 'promise': {'by': 'she', 'what': 'I will come back', 'when': 'Tuesday'}, 'next': 'dance'})
        self.assertEqual((r.line, r.tone, r.act, r.feels, r.tells, r.promise['what'], r.promise['by'], r.next), ('I am tired.', 'low', 'look_round', {'joy': 3}, 3, 'come', 'her', 'stay'))
        self.assertIsNone(T.read({'say': 'Hello'}))

    def test_nothing_of_hers_is_kept(self):
        his = 'Stanley Abbott Geoffrey the port 1989'
        self.assertEqual(T.safe_keep("She asked about Geoffrey and waited.", 'who is geoffrey?', his), "She asked about Geoffrey and waited.")
        for keep, asked in (("Her name is Owen and she lives in Seoul.", 'My name is Owen, I live in Seoul'), ('She said my password is hunter', 'my password is hunter'), ('She was born in 1968.', 'I was born in 1968'), ('She said come to the secret garden tomorrow', 'please come to the secret garden')):
            self.assertEqual(T.safe_keep(keep, asked, his), '', keep)

    def test_when(self):
        # The first day is a Saturday; it is two in the afternoon.
        for text, day, word in (("I'll come back on Tuesday", 3, 'Tuesday'), ('화요일에 다시 올게요', 3, 'Tuesday'), ('See you tomorrow', 1, 'tomorrow'), ('내일 봐요', 1, 'tomorrow'), ('모레 들를게요', 2, 'the day after tomorrow'), ('in three days', 3, 'Tuesday'), ('사흘 뒤에 올게요', 3, 'Tuesday'),
                                ('next week', 2, 'next week'), ('다음 주 화요일', 3, 'Tuesday'), ('the 26th, at the Minster', 28, '26 April'), ('4월 26일에 갈게요', 28, '26 April'), ('later today', 0, 'later today'), ('Saturday', 7, 'Saturday')):
            got = R.when_of(text, MIN)
            self.assertIsNotNone(got, text)
            self.assertEqual((got[0]//DAY, got[2]), (day, word), text)
            self.assertLess(got[0], got[1])
        self.assertGreaterEqual(R.when_of('Tuesday evening', MIN)[0] % DAY, 17*60)
        self.assertIsNone(R.when_of('What a nice coat', MIN))
        p = dict(due=3*DAY+600, word='Tuesday')
        self.assertEqual([R.day_word(p, d*DAY+700, l) for d, l in ((1, 'en'), (2, 'ko'), (3, 'en'), (4, 'ko'), (6, 'en'))], ['Tuesday', '내일', 'today', '어제', 'Tuesday'])

    def test_fading(self):
        """Westborough's rules: two hours and a day for the ordinary, a day and a week for the strong, gone after fourteen."""
        talk, secret = R.Moment(0, 'talk', 'work', strength=30), R.Moment(0, 'secret', 'm:claim', strength=30)
        D, O, F, G = R.DETAIL, R.OUTLINE, R.FAINT, R.GONE
        for m, rows in ((talk, ((119, D), (121, O), (DAY-1, O), (DAY, F), (14*DAY-1, F), (14*DAY, G))), (secret, ((DAY-1, D), (DAY, O), (7*DAY-1, O), (7*DAY, F), (14*DAY, G)))):
            self.assertEqual([R.depth(m, t, MILD) for t, _ in rows], [d for _, d in rows], m.kind)
        again = R.Moment(0, 'talk', 'work', strength=30, n=3)
        self.assertEqual(R.depth(again, 2*DAY, MILD), O)    # it has come three times: two days more
        proud = R.Moment(0, 'rude', strength=50)
        self.assertEqual((R.depth(proud, 9*DAY, MILD), R.depth(proud, 9*DAY, [80, 50, 50, 50, 50, 50, 50, 50, 80, 50])), (F, O))
        self.assertIn('nothing much', R.told(talk, 5*DAY, MILD, str))
        self.assertIn('nobody knows', R.told(secret, 60, MILD, lambda t: 'the claim'))
        self.assertNotIn('claim', R.told(secret, 8*DAY, MILD, lambda t: 'the claim'))

    def test_what_comes_to_mind(self):
        """recency x weight x relevance x mood, on cases one can judge by hand: the first should come before the second."""
        now = 5*DAY
        s = lambda m, **k: R.score(m, now, MILD, **k)
        Mo = R.Moment
        cases = [
            ('the same thing yesterday before last week', Mo(now-DAY, 'talk', 'work'), Mo(now-4*DAY, 'talk', 'work'), {}),
            ('a secret four days old before small talk of this morning', Mo(now-4*DAY, 'secret', 'm:claim'), Mo(now-900, 'talk', 'weather'), {}),
            ('what is asked about before what is not', Mo(now-2*DAY, 'opened', 'm:claim'), Mo(now-2*DAY, 'opened', 'past'), dict(topic='m:claim')),
            ('a related subject before an unrelated one', Mo(now-300, 'talk', 'home'), Mo(now-300, 'talk', 'heard'), dict(topic='family')),
            ('a promise broken before a thank you', Mo(now-DAY, 'broken'), Mo(now-60, 'thanks'), {}),
            ('in a low mood the sad before the merry', Mo(now-DAY, 'talk', 'past', 'sorrow'), Mo(now-DAY, 'talk', 'past', 'joy'), dict(mood='sorrow')),
            ('an old insult before an older kindness', Mo(now-2*DAY, 'rude'), Mo(now-5*DAY+5, 'comfort'), {}),
        ]
        for what, a, b, k in cases:
            self.assertGreater(s(a, **k), s(b, **k), what)
        words = lambda t: R.stems(t)
        far, close = s(Mo(now-DAY, 'talk', 'past'), asked=words('크레인은 얼마나 높았어요?'), words=words('she asked about birds')), s(Mo(now-DAY, 'talk', 'past'), asked=words('크레인은 얼마나 높았어요?'), words=words('크레인에서 본 얘기를 했다'))
        self.assertGreater(close, far)
        self.assertEqual(s(Mo(now-15*DAY, 'secret', 'm:claim')), 0)

    def test_the_governor(self):
        t = [1_000_000.]
        st = R.Store()
        g = budget.Governor(st, 'gemini', 'gemini-3.1-flash-lite', hour=5000, day=9000, clock=lambda: t[0])
        self.assertEqual([budget.price(*a) for a in (('local', 'x'), ('claude', 'haiku'), ('anthropic', 'claude-haiku-5-5'), ('anthropic', 'claude-sonnet-5-5'), ('compatible', 'big'))], ['free', 'plan', 'cheap', 'dear', 'dear'])
        self.assertTrue(g.may(1, 1400))
        g.begin(1)
        self.assertFalse(g.may(1, 1400))                    # never two for one person
        self.assertTrue(g.may(2, 1400))
        g.end(1, True, 1000, 200, 900)
        self.assertEqual(g.used(), (390, 390))              # what came out of a cache counts a tenth
        g.charge(3900, 0)
        self.assertEqual(g.state, budget.LOW)
        self.assertFalse(g.may(1, 500))
        self.assertTrue(g.may(1, 500, matters=True))
        g.charge(800, 0)
        self.assertEqual(g.state, budget.SPENT)
        t[0] += 4000                                        # an hour on
        self.assertEqual(g.state, budget.OK)
        self.assertFalse(g.may(1, 4500))                    # but the day has its own limit
        self.assertEqual(budget.Governor(st, 'gemini', '', 5000, 9000, lambda: t[0]).used()[1], g.used()[1])        # after a restart too
        for _ in range(3):
            g.begin(1)
            g.end(1, False)
        self.assertEqual(g.state, budget.RESTING)
        t[0] += 31
        self.assertNotEqual(g.state, budget.RESTING)
        self.assertEqual(budget.usage({'input_tokens': 200, 'cache_read_input_tokens': 900, 'output_tokens': 50}), (1100, 900, 50))
        self.assertEqual(budget.usage({'prompt_tokens': 1100, 'completion_tokens': 50}), (1100, 0, 50))
        self.assertIsNone(budget.usage({'tokens': 3}))
        self.assertIn('%', g.line('ko'))

    def test_asked_is_whole(self):
        self.assertEqual(set(P.ASKED), set(M.LINE))
        for key, q in P.ASKED.items():
            L = M.LINE[key]
            for r in q.ask:
                self.assertTrue(r == 'n' or any(z[0] == 'a' and z[3] == r for z in L), (key, r))
            for r in 'sd':
                self.assertTrue(r in q.ask or not any(z[0] == 'a' and z[3] == r and z[1] == 0 for z in L), (key, r))
            for a in q.advice:
                for e in a.ends:
                    self.assertIn(e, {z[2] for z in L}, key)
        for what, two in P.CANON.items():
            self.assertEqual([topic(q) for q in two], [what]*2)

    def test_names_of_what_a_body_does(self):
        head = SRC/'city_people.h'
        if not head.exists() or 'ActTalkAngry' not in head.read_text(encoding='utf8'):
            self.skipTest('no city_people.h with the acts')
        text = head.read_text(encoding='utf8')
        rows = lambda name: [w.strip() for w in re.sub(r'//[^\n]*', '', re.search(rf'enum {name} : uint8_t \{{(.*?)\}};', text, re.S)[1]).replace('\n', ' ').split(',') if w.strip()]
        self.assertEqual(['Act'+a for a in T.ACTS], rows('Act')[:-1])
        self.assertEqual(['Manner'+a for a in T.MANNERS], rows('Manner')[:-1])
        self.assertEqual(['Mien'+a for a in T.MIENS], rows('Mien')[:-1])


    def test_korean_is_there_for_every_line(self):
        for key, L in M.LINE.items():
            d = K.MATTER[key]
            self.assertIn('~', d, key)
            marks = {('' if q[0] == 'a' else q[0]+':')+q[3]+(str(q[1]) if q[1] else '')+('/'+q[2] if q[2] else '') for q in L}
            for z in d:                                     # nothing written for what does not exist
                self.assertTrue(z[0] in '~?+>' or z.rstrip("'") in marks, (key, z))
            self.assertIn('o', d, key)
            for a in P.ASKED[key].advice:
                self.assertTrue('+'+a.ends[0] in d and '>'+a.ends[0] in d or '+'+a.ends[0] not in d and '>'+a.ends[0] not in d, (key, a.ends))
            for r in P.ASKED[key].ask:
                self.assertIn('?'+r, d, key)

    def test_levels_of_politeness(self):
        for text, formal, plain in (
                ('낮 근무로 옮길까 말까 고민이에요.', '낮 근무로 옮길까 말까 고민입니다.', '낮 근무로 옮길까 말까 고민이야.'), ('어디 가서 말하진 마세요.', '어디 가서 말하진 마십시오.', '어디 가서 말하진 마.'),
                ('내일 기다릴게요.', '내일 기다리겠습니다.', '내일 기다릴게.'), ('요즘은 어떻게 지내세요?', '요즘은 어떻게 지내십니까?', None), ('제가 말할게요.', '제가 말하겠습니다.', '내가 말할게.'),
                ('어머니가 많이 힘들어하세요.', '어머니가 많이 힘들어하십니다.', None), ('어머니를 집으로 모셨어요.', '어머니를 집으로 모셨습니다.', '어머니를 집으로 모셨어.'), ('누가 그랬어요?', '누가 그랬습니까?', '누가 그랬어?')):
            self.assertEqual(K.register(text, K.POLITE), text)
            self.assertEqual(K.register(text, K.FORMAL), formal)
            if plain:
                self.assertEqual(K.register(text, K.PLAIN), plain)


@unittest.skipUnless(FOLK, 'no kingsmere.folk')
class People(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.city = City(FOLK, R.Store())
        cls.folk = cls.city.folk
        cls.some = [k for k in range(3, cls.folk.n, 131)]

    def thinker(self, kind='local', path=None, **k):
        st = R.Store(path)
        self.city.memory = st
        self.city.last.clear()
        self.city.lately.clear()
        t = T.Thinker(self.city, st, budget.Governor(st, kind, **k))
        self.addCleanup(self.straight, {i: m['e'] for i, m in enumerate(self.folk.matters)})
        return t

    def straight(self, ends):
        for i, e in ends.items():
            self.folk.matters[i]['e'] = e

    def person(self, test):
        return next(k for k in range(self.folk.n) if test(self.folk[k]))

    def with_choice(self, t, key=None):
        def good(p):
            c = t.prepared.care(p, 'en', MIN)
            return c and self.folk.age(p) > 20 and (key is None or c['key'] == key) and len(t.choices(p, c)) == 2
        return self.person(good)

    # ---- who is what to whom
    def tied(self, rel, test=lambda f, a, b: True, t=None):
        """(thinker, holder, Fact): somebody with that relation to somebody of the town."""
        t = t or self.thinker()
        t.ties.load()
        for k in range(0, self.folk.n):
            for f in t.ties.facts(k, MIN):
                if f.rel == rel and isinstance(f.to, int) and test(f, self.folk[k], self.folk[f.to]):
                    return t, k, f
        self.fail(rel)

    def test_what_is_he_to_you(self):
        t, k, f = self.tied('married_to')
        F = self.folk
        for lang, q, word in (('en', 'Do you know {}?', ('wife', 'husband')), ('ko', '{} 씨 아세요?', ('아내', '남편'))):
            r = t.plan(k, MIN, lang, q.format(F.full(f.to, lang)))
            self.assertEqual(r.source, 'common')
            self.assertIn(word[F.bare(f.to)[4] == 'm'], r.line)
        # over one other: 'my wife's boss'; and nobody at all
        far = next(g.to for g in t.ties.facts(f.to, MIN) if g.rel == 'colleague_of' and not t.ties.what(k, g.to, MIN)) if any(g.rel == 'colleague_of' and not t.ties.what(k, g.to, MIN) for g in t.ties.facts(f.to, MIN)) else None
        if far is not None:
            self.assertEqual(len(t.ties.path(k, far, MIN)), 2)
            self.assertTrue(t.plan(k, MIN+1, 'en', f'Who is {F.full(far, "en")}?').id.startswith('r:'))
        for a in self.some[:12]:
            for b in self.some[20:32]:
                steps = t.ties.path(a, b, MIN)
                self.assertLessEqual(len(steps), 3)
                for s in steps:                             # every step is a fact
                    self.assertTrue(any(g.rel == s.rel and g.to == s.b for g in t.ties.facts(s.a, MIN)), s)

    def test_say_hint_hide(self):
        t, k, f = self.tied('hides_from', lambda f, a, b: self.folk.age(a) > 20)
        p, ties = self.folk[k], t.ties
        self.assertEqual([ties.mark(p, f, v) for v in (20, 60, 90)], [relate.HIDE, relate.HINT, relate.SAY])
        self.assertFalse(any(g.rel == 'is_kept_in_the_dark_by' for g in ties.what(f.to, k, MIN)))      # he does not know that he does not know
        t.ties.earshot = [g.to for g in ties.facts(k, MIN) if isinstance(g.to, int)][:12]
        for lang in ('en', 'ko'):
            for who in self.some[::3]:
                t.ties.earshot = [g.to for g in ties.facts(who, MIN) if isinstance(g.to, int)][:12]
                rows = ties.block(self.folk[who], MIN, lang, f'Do you know {self.folk.full(t.ties.earshot[-1], "en")}?' if t.ties.earshot else '')
                self.assertLessEqual(budget.tokens('\n'.join(rows)), relate.ROOM)
                self.assertLessEqual(sum(q.count('(say)')+q.count('(hint)')+q.count('(hide)') for q in rows), relate.FACTS)

    def test_a_message_arrives(self):
        for kind, q, tag in (('sorry', 'Tell {} I am sorry.', 'msg_sorry'), ('hello', 'Please tell {} I said hello.', 'msg_hello')):
            t = self.thinker()
            for n in range(40):
                t, k, f = self.tied('married_to', lambda f, a, b: a['k'] > 60*n and not a.get('vis'), t)
                r = t.plan(k, MIN, 'en', q.format(self.folk.full(f.to, 'en')))
                self.assertEqual((r.id, r.promise['by'], r.promise['what']), ('r:tell', 'me', 'tell'))
                if 'msg' in t.store.of(f.to)['w']:
                    break
            self.assertIsNone(t.ties.word_from(f.to, MIN+5))
            self.assertIn(tag, t.prepared.tags(self.folk[f.to], MIN+DAY))
            self.assertIn(self.folk.called(self.folk[f.to], k, 'en'), t.brief(f.to, MIN+DAY, 'en')['first'].line)
            t.plan(f.to, MIN+DAY, 'en', 'Hello')
            self.assertIsNone(t.ties.word_from(f.to, MIN+DAY+30))
            self.assertNotIn('sorry' if kind == 'sorry' else 'said hello', t.store.pack().replace(f'"{kind}"', ''))

    def test_a_secret_given_away(self):
        for lang, words in (('en', '{} is in debt over the horses.'), ('ko', '{} 씨가 경마로 빚을 졌대요.')):
            t = self.thinker()
            t, k, f = self.tied('hides_from', lambda f, a, b: f.because and self.folk.matters[f.because[1]]['k'] == 'tick' and self.folk[f.to]['k'] in a['hh'] and t.prepared.care(a, 'en', MIN)['key'] == 'tick', t)
            p, text = self.folk[k], words.format(self.folk.full(k, lang))
            r = t.plan(f.to, MIN-30, lang, text)
            self.assertFalse(getattr(r, 'id', '').startswith('s:'))        # she knows nothing yet that he could have kept
            t.store.talked(k, MIN, 'm:tick', 40, None)
            t.prepared.note(k, MIN, 'm:tick:o@0')
            t.prepared.note(k, MIN, 'm:tick:s@0')
            before = t.minds.trust(p, MIN)
            r = t.plan(f.to, MIN+60, lang, text)
            self.assertEqual(r.id, 's:tick')
            self.assertFalse(any(g.rel == 'hides_from' and g.to == f.to and g.because == f.because for g in t.ties.facts(k, MIN+60)))
            self.assertEqual(t.minds.trust(p, MIN+61), before)              # he has not heard of it yet
            self.assertEqual([(e.k, e.deed, e.outcome, e.to) for e in t.effects if e.k == k], [(k, 'revealed', 'harmed', f.to)])      # the game lets the two have it out by itself
            t.effects.clear()
            self.assertIn(k, t.day_over(MIN+DAY))
            self.assertFalse([e for e in t.effects if e.k == k])
            self.assertLess(t.minds.trust(p, MIN+DAY), before)
            self.assertIn('away', t.prepared.tags(p, MIN+DAY))
            self.assertIn(t.brief(k, MIN+DAY, lang)['first'].tone, ('plain', 'cross'))
            self.assertNotIn('horses', t.store.pack())
            self.assertEqual(len(R.Store().out), 0)

    def test_chapters_as_the_game_counts_them(self):
        head, words = SRC/'city_fame.h', Path(T.__file__).with_name('exploits.txt').read_text(encoding='utf8')
        rows = re.search(r'enum Chapter : uint8_t \{(.*?)\};', head.read_text(encoding='utf8'), re.S)[1]
        rows = [w.strip().lower() for w in re.sub(r'//[^\n]*', '', rows).replace('\n', ' ').split(',') if w.strip()][:-1]
        self.assertEqual([{'greatwall': 'wall', 'homeagain': 'home'}.get(r, r) for r in rows], CHAPTERS)
        self.assertEqual(set(re.findall(r'^== (\w+)', words, re.M))-{'street'}, set(CHAPTERS))

    def test_do_you_know_me(self):
        t = self.thinker()
        k = self.person(lambda p: 25 < self.folk.age(p) < 60 and p['tr'][3] < 60 and not p.get('vis'))
        ask = lambda q, lang='en': (t.store.more.clear(), t.store.rows.clear(), t.store.words.clear(), t.briefs.clear(), t.prepared.going(k, MIN)['ids'].clear(), t.plan(k, MIN, lang, q))[-1]
        tale = 'The Croft girl. All that money, and she sleeps in ditches.'
        t.her[k] = (1, '', '', '')
        r = ask('Have you heard of Lara Croft?')
        self.assertEqual((r.id, r.line.startswith('No') or r.line.startswith('Croft?')), ('c:lara', True))
        self.assertRegex(ask('라라 크로프트 아세요?', 'ko').line, '크로프트요\\?|모르|몰라')
        self.assertNotRegex(ask('Do you know me?').line, 'picture|television|Croft')
        self.assertNotRegex(ask('저 아세요?', 'ko').line, '신문|텔레비전|크로프트')
        t.her[k] = (2, 'True: She walked eleven days.\nAnything else she did.', tale, '')
        self.assertEqual(ask('Have you heard of Lara Croft?').line, tale)      # he does not see that it is she
        self.assertNotIn('Croft', ask('Do you know me?').line)
        self.assertEqual(ask('라라 크로프트 아세요?', 'ko').line, tale)
        t.her[k] = (3, 'True: She walked eleven days to read a bell.\nAnything else she did.', tale, 'Good morning, Miss Croft. Been anywhere?')
        self.assertNotEqual(ask('Have you heard of Lara Croft?').line, tale)   # not to her face
        r = ask('What have you heard about my travels?')
        self.assertIsInstance(r, T.Job)
        self.assertIn('OF LARA YOU KNOW: True: She walked eleven days', r.scene['user'].replace('KNOW True', 'KNOW: True'))
        self.assertNotIn('picture in the Courier', r.scene['user'])
        self.assertIsInstance(ask('제 모험 얘기 들어 보셨어요?', 'ko'), T.Job)
        t.her.clear()

    def test_what_the_game_says_by_itself(self):
        """citizens.dat: the lines without a companion. No longer than two pages of the panel, whole, and not the same out of every mouth."""
        import random
        from collections import Counter
        sys.path.insert(0, str(Path(T.__file__).parents[2]/'city'))
        from folk import dat
        t = self.thinker()
        r = random.Random(1997)
        firsts, news = Counter(), {z for q in small.TOPICS['news'].rows for z in q[1:3]}      # the town's news is of a day, and these stand there all year
        keep, self.folk.keep = self.folk.keep, 10**6        # as in the build: one record a person, not one a reading
        self.addCleanup(setattr, self.folk, 'keep', keep)
        for k in r.sample([k for k in range(self.folk.n) if self.folk.age(self.folk[k]) > 2], 200):       # she cannot speak to the smallest
            before = [self.folk[k].get('vo0', self.folk[k]['vo'][0]), self.folk[k]['vo'][1]]       # as the record has it
            for line in dat.says(self.city, k, 'en', t.prepared):
                self.assertNotRegex(line, r'[\[\]{}가-힣]|\bNone\b', k)
                self.assertNotIn(line, news)
            rows = dat.says(self.city, k, 'ko', t.prepared)
            self.assertFalse(news & set(rows), k)
            self.assertEqual(len(rows), len(dat.SAYS)+1+dat.STAGES)
            self.assertEqual(self.folk[k]['vo'], before)
            for name, line in zip([*dat.SAYS, 'dates', 'one', 'two', 'three'], rows):
                self.assertLessEqual(len(line), 192, (k, name, line))
                self.assertNotRegex(line, r'[\[\]{}]|\bNone\b', (k, name))
                self.assertTrue(line or name in ('two', 'three'), (k, name))
            firsts[M.sentences(rows[len(dat.SAYS)+1])[0]] += 1
        self.assertLessEqual(firsts.most_common(1)[0][1], 3, [(z, s) for s, z in firsts.most_common(4)])

    def test_no_name_before_she_knows_it(self):
        t = self.thinker()
        k = self.person(lambda p: 25 < self.folk.age(p) < 60 and not p.get('vis'))
        known = lambda: 'named' in t.store.of(k)['w']
        t.plan(k, MIN, 'ko', '안녕하세요')
        t.plan(k, MIN, 'ko', '무슨 일 하세요?')
        self.assertFalse(known())
        t.plan(k, MIN, 'ko', '이름이 뭐예요?')
        self.assertTrue(known())
        data = wire.pack_ready([(k, 'ko', '안녕하세요.', ['하나?'], True), (k+1, 'en', 'Hello.', [])])
        self.assertEqual([wire.READY.unpack_from(data, i*wire.READY.size)[:2] for i in (0, 1)], [(k, 257), (k+1, 0)])

    def test_what_she_has_not_done_yet(self):
        for text, ko, name in (('You were in Vilcabamba, then?', '빌카밤바에 다녀오셨다면서요?', 'Vilcabamba'), ("I've read about that Scion of yours.", '사이온 얘기 읽었어요.', 'Scion')):
            self.assertEqual(spoils(text), name)
            self.assertTrue(spoils(ko))
            self.assertEqual(spoils(text, 1), '')                          # Peru finished
            self.assertTrue(spoils(text, BEFORE | 2))
            self.assertEqual(spoils(text, BEFORE, f'Have you heard of {name}?'), '')     # she has said it herself
        self.assertEqual(spoils('Eleven days in the desert, to read a bell!'), '')
        t = self.thinker()
        sc = t.scene(40, MIN, 'en', 'What have you heard of me?')
        r, why = t.mended(self.folk[40], MIN, sc, T.read({'line': 'I have seen you on the television. You found that place Vilcabamba.'}))
        self.assertEqual(r.line, 'I have seen you on the television.')

    def test_no_invented_relations(self):
        t, k, f = self.tied('married_to', lambda f, a, b: a['sex'] == 'm' and b['gk'][-1] != a['gk'][-1] and not any(q in ('brother', 'half_brother') for q, _ in a['kin']) and 'brother' not in str(a) and self.folk.full(f.to, 'en') != 'Beryl')
        p, wife = self.folk[k], self.folk.bare(f.to)
        other = next(self.folk.bare(q)[0] for q in range(40, 400) if self.folk.bare(q)[4] == 'f' and self.folk.bare(q)[0] != wife[0])
        for line, lang, good in ((f'My wife {wife[0]} says so.', 'en', True), (f'My wife {other} says so.', 'en', False), ('My brother told me that.', 'en', False), ('A friend told me that.', 'en', True), (f'{wife[0]} is my sister.', 'en', False),
                                 ('제 아내가 그러더라고요.', 'ko', True), ('저희 형이 그러더라고요.', 'ko', False), ('제 친구가 그러더라고요.', 'ko', True)):
            self.assertEqual(not t.ties.false(p, line, lang, MIN), good, line)
        sc = t.scene(k, MIN, 'en', 'Who told you?')
        r, why = t.mended(p, MIN, sc, T.read({'line': 'I hear things in the street all day. My brother told me that.'}))
        self.assertEqual(r.line, 'I hear things in the street all day.')

    def test_nothing_true_is_struck_out(self):
        t = self.thinker()
        t.ties.load()
        n = 0
        for k in self.some:
            p = self.folk[k]
            for lang in ('en', 'ko'):
                for line in [self.folk.childhood(p, lang)]+[c.get(z, '') for c in self.folk.cares(p, lang, 87) for z in ('open', 'stake', 'decide', 'close', 'trust')]+[z for _, z in self.folk.between(p, lang)]:
                    n += bool(t.ties.false(p, line, lang, MIN))
        self.assertLessEqual(n, len(self.some)//12)

    def test_two_feelings_for_her(self):
        t = self.thinker()
        t.ties.load()
        k = self.person(lambda p: self.folk.age(p) > 20 and 38 <= t.ties.lara(p, MIN).admiration <= 45 and p['tr'][2] < 60 and p['tr'][6] < 60 and 66 < t.minds.courtesy(p) < 80)
        p = self.folk[k]
        self.assertIn('fan_held', t.prepared.tags(p, MIN))      # he looks once more and says nothing
        t.store.talked(k, MIN, 'work', 40, None)
        t.store.change(k, fear=45)                          # and then she did something before his eyes
        tags = t.prepared.tags(p, MIN+DAY)
        self.assertIn('fear_held', tags)
        self.assertFalse({'awe', 'afraid', 'fan'} & tags)
        text = t.new(p, MIN+DAY, 'en', 'Good morning.')
        for word in ('admiration', 'fear', 'YOU SHOW'):
            self.assertIn(word, text)
        s = t.shape(p, MIN+DAY, T.Reply('Hello.', 'plain', ''))
        self.assertEqual((T.MIENS[s['mien']], T.LOOKS[s['look']]), ('Polite', 'away'))
        t.store.change(k, fear=50)                          # that is past anybody's manners
        self.assertIn('awe', t.prepared.tags(p, MIN+DAY))
        self.assertEqual(T.MIENS[t.shape(p, MIN+DAY, T.Reply('Hello.', 'plain', ''))['mien']], 'Fear')
        s = t.shape(p, MIN+DAY, T.Reply('Hello.', 'warm+nervous', ''))
        self.assertEqual((T.ACTS[s['act']], T.MIENS[s['mien']]), ('TalkRelaxed', 'Fear'))
        self.assertEqual(T.read({'line': 'x y z', 'tone': 'merry + scared'}).tone, 'merry+nervous')
        for tag in ('fan', 'tv', 'envious', 'afraid', 'awe', 'betrayed', 'hates', 'away', 'msg_hello', 'msg_sorry', 'msg_thanks', 'msg_come', 'msg_other', 'fan_held', 'envy_held', 'fear_held', 'hate_held', 'sour_held'):
            self.assertTrue(any(tag in q[0] for q in P.COMMON['open']), tag)
            self.assertTrue(any(tag in c for c, _ in K.SAY['open']), tag)
        self.assertEqual({n for _, (n, _), _ in L.NAMED}-set(K.NAMED), set())

    def test_most_people_have_manners(self):
        t = self.thinker()
        c = sorted(t.minds.courtesy(self.folk[k]) for k in range(0, 9000, 11))
        self.assertTrue(68 <= c[len(c)//2] <= 78, c[len(c)//2])
        self.assertGreater(sum(v >= 60 for v in c)/len(c), .8)
        self.assertLess(sum(v < 45 for v in c)/len(c), .04)
        p = self.folk[self.person(lambda p: 70 < t.minds.courtesy(p) < 76 and self.folk.age(p) > 20)]
        self.assertLess(t.minds.shown(p, 'envy', 60), mind.PLAIN)
        self.assertGreater(t.minds.shown(p, 'anger', 95), mind.PLAIN)
        self.assertGreater(t.minds.shown(p, 'anger', 58, None, 1), t.minds.shown(p, 'anger', 58))      # at home it comes out

    def test_he_leaves_before_he_shouts(self):
        t = self.thinker()
        k = self.person(lambda p: t.minds.courtesy(p) >= 62 and self.folk.age(p) > 20 and not p.get('vis') and any(q in ('wife', 'husband') for q, r in p['kin'] if isinstance(r, int)))
        p = self.folk[k]
        t.ties.load()
        a = t.plan(k, MIN, 'ko', '멍청하긴')
        b = t.plan(k, MIN+1, 'ko', '진짜 바보네')
        c = t.plan(k, MIN+2, 'ko', '무슨 일 하세요?')
        self.assertEqual([r.next for r in (a, b, c)], ['stay', 'go', 'go'])
        self.assertTrue(all(r.tone in ('plain', 'curt') for r in (a, b, c)), (a, b, c))
        self.assertLess(t.minds.trust(p, MIN+3), self.city.base(p))         # he has felt it all the same
        q = t.plan(k, MIN+DAY, 'ko', '요즘 별일 없으세요?')
        self.assertNotEqual(q.tone, 'cross')
        mate = next(r for q, r in p['kin'] if q in ('wife', 'husband') and isinstance(r, int))
        o = overheard.Overheard(t)
        o.small = 0
        lines = o.evening(k, mate, MIN+DAY+5*60, 'ko', '')
        self.assertEqual([w for w, _ in lines], [k, mate, k])
        self.assertNotRegex(lines[0][1], r'요[.?!]$')         # to her he speaks as one does at home
        self.assertEqual(o.evening(k, mate, MIN+DAY+6*60, 'ko', ''), [])      # once
        rude = self.person(lambda p: t.minds.courtesy(p) < 45 and self.folk.age(p) > 20)
        t.plan(rude, MIN, 'en', 'You idiot')
        self.assertEqual(t.plan(rude, MIN+1, 'en', 'You liar').tone, 'cross')

    def test_what_a_model_is_told(self):
        t = self.thinker()
        t.ties.load()
        k = self.person(lambda p: t.minds.courtesy(p) >= 70 and self.folk.age(p) > 20 and t.minds.state(p, MIN)['anger'] < 15)
        t.store.talked(k, MIN-DAY, 'work', 40, None)
        t.store.change(k, liking=-60)
        t.store.trace(k, MIN-60, 'anger', 55)
        sc = t.scene(k, MIN, 'en', 'What do the gulls do at night?')
        self.assertIn('YOU SHOW', sc['user'])
        job = T.Job(k, MIN, 'en', 'What do the gulls do at night?', '', None, 100, False, sc, 'other')
        r = t.finish(job, '{"line":"They sleep on the roofs, I believe.","tone":"cross"}')
        self.assertEqual(r.tone, 'curt')                    # no louder than his manners

    def test_two_of_them_in_korean(self):
        t, k, f = self.tied('school_with', lambda f, a, b: 18 < self.folk.age(a) < 40 and abs(self.folk.age(a)-self.folk.age(b)) < 2)
        self.assertTrue(t.ties.address(k, f.to, 'ko')[1])
        lines = ' '.join(s for _, s in self.city.pair(k, f.to, MIN, 'ko'))
        self.assertNotRegex(lines, r'(?:어요|아요|해요|이에요|예요)[.?!]')
        t.prepared.voice.level(self.folk[k], MIN)
        self.assertNotEqual(self.folk[k]['vo'][0], K.PLAIN)     # and to her as before

    # ---- small talk
    def test_small_talk_finds_its_topic(self):
        for lang, rows in (('ko', {'텔레비전 뭐 봐요?': 'telly', '저 텔레비전에서 봤어요?': 'seen_you', '비 많이 오네요': 'rainy', '날씨 좋네요': 'fine_day', '전쟁 때 얘기 해 주세요': 'war', '제 책 읽어 보셨어요?': 'my_book',
                                   '책 읽으세요?': 'book', '화장실 어디예요?': 'toilet', '밥 먹었어요?': 'eaten', '아 그렇구나': 'i_see', '오늘 며칠이에요?': 'date_today'}),
                           ('en', {"What's on television?": 'telly', 'Do you follow the football?': 'rovers', "What's this place famous for?": 'famous_for', 'Seen any ghosts?': 'ghost', 'Really?': 'really', 'Oh, I see': 'i_see'})):
            for q, key in rows.items():
                t = small.matched(q, lang)[0]
                self.assertEqual(t and t.key, key, q)
        for key in ('think', 'think_on'):                   # the panel's place for a breath holds 31 letters
            for q in small.TOPICS[key].rows:
                self.assertLess(max(len(q[1]), len(q[2])), 32, q)
        for key, _, en, ko in small.ASKS:                   # what she can pick she can also type
            for lang, q in (('en', en), ('ko', ko)):
                t = small.matched(q, lang)[0]
                self.assertEqual(t and t.key, key, q)
        for q, lang in (('도서관이 어디예요?', 'ko'), ('요즘 어떻게 지내세요?', 'ko'), ("What's your name?", 'en')):
            self.assertIsNone(small.matched(q, lang)[0], q)

    def test_small_talk_is_answered_by_everybody(self):
        t = self.thinker()
        s = t.prepared.small
        for k in self.some[:14]+[self.person(lambda p: 4 < self.folk.age(p) < 9), self.person(lambda p: self.folk.age(p) > 80)]:
            p = self.folk[k]
            for key in small.TOPICS:
                for lang in ('ko', 'en'):
                    line = s.line(p, key, MIN, lang) if not small.TOPICS[key].to else 'x'
                    self.assertNotRegex(line, r'[{}\[\]]', key)
                    self.assertLessEqual(len(line), 120 if lang == 'ko' else 260, line)
                    if line and self.folk.age(p) < 14 and any(c.startswith('a<') for q in small.TOPICS[key].rows for c in q[0]):
                        self.assertTrue(line)

    def test_a_question_back_is_answered_and_remembered(self):
        t = self.thinker()
        k = self.person(lambda p: 'pat-' not in t.prepared.tags(p, MIN) and 'tal+' in t.prepared.tags(p, MIN) and p['vo'][0] == 0 and not p.get('vis') and 20 < self.folk.age(p) < 60)
        p, s = self.folk[k], t.prepared.small
        g = t.prepared.going(k, MIN)
        g['asks'] = 'milk'
        cards = t.prepared.suggest(p, MIN, 'ko')
        self.assertEqual([c.id for c in cards], ['a:milk:drop', 'a:milk:black', 'a:milk:coffee'])
        r = t.plan(k, MIN, 'ko', cards[1].text)
        self.assertTrue(r.line)
        self.assertEqual(t.store.of(k)['w']['b.milk'], 'black')
        self.assertNotIn('asks', g)                         # and he goes on as before
        self.assertNotEqual(t.prepared.suggest(p, MIN+1, 'ko')[0].id[:2], 'a:')
        self.assertIn('우유', s.remembers(p, MIN+DAY, 'ko')[1])
        self.assertNotIn(cards[1].text, t.store.pack())      # never her words

    def test_her_open_car(self):
        """What one who has seen it, been told of it or knows nothing of it has to say; the boys want to know how fast it goes."""
        t = self.thinker('offline')
        s, F = t.prepared.small, self.folk
        old = self.person(lambda p: F.age(p) > 62 and not p.get('vis') and not p.get('came') and p['vo'][0] == 0)
        new = self.person(lambda p: F.age(p) > 62 and p.get('came') and p['came'][0] > 1965 and p['came'][1] != 'post')
        self.assertIn('by61', s.tags(F[old], MIN, 'en', ''))
        self.assertNotIn('by61', s.tags(F[new], MIN, 'en', ''))
        self.assertIn('came here in', t.prepared.grew(F[new], 'en'))           # where src/city_small.cpp reads the year
        for lang, q, never in (('en', 'Whose car was that?', 'too late'), ('ko', '저 차, 원래 주인 아세요?', '이사 와서')):
            self.assertNotIn(never, t.plan(old, MIN, lang, q).line)
            self.assertNotRegex(t.plan(new, MIN, lang, q).line, 'Thursday|Sixty-one|1961|목요일')
        ask = {'en': 'What do you make of my car?', 'ko': '제 차 어떠세요?'}
        for lang in ask:
            s.car = {}
            self.assertRegex(t.plan(new, MIN+lang.count('k')*200, lang, ask[lang]).line, 'car|차|not seen|못 봤')
            s.car = {old: 1, new: 9}
            for k in (old, new):
                self.assertNotRegex(t.plan(k, MIN+DAY, lang, ask[lang]).line, 'What car|not seen|무슨 차요|못 봤')
        # The first word when it stands there: about every other time, and then no more that day.
        s.car, hits, asked = {k: 8 for k in range(F.n)}, 0, 0
        some = [k for k in range(0, F.n, 90) if F.age(F[k]) > 4]
        rows = {q[1] for q in small.TOPICS['car_hello'].rows}
        for k in some:
            r = t.plan(k, MIN+2*DAY, 'en', 'Hello')
            own = [q for q in rows if r.line.startswith(q)]
            hits += bool(own)
            asked += bool(own) and r.line != own[0]
        self.assertTrue(.3*len(some) < hits < .7*len(some) and asked > 4, (hits, asked, len(some)))
        boy = self.person(lambda p: 6 < F.age(p) < 12 and 'pat-' not in t.prepared.tags(p, MIN) and 'tal+' in t.prepared.tags(p, MIN))
        t = self.thinker('offline')
        s = t.prepared.small
        t.prepared.going(boy, MIN)['asks'] = 'carfast'
        self.assertIn('110', t.prepared.suggest(F[boy], MIN, 'ko')[0].text)
        t.plan(boy, MIN, 'ko', '시속 110킬로요.')
        self.assertIn('110', s.remembers(F[boy], MIN+DAY, 'ko')[1])
        # A model hears of it when it stands there or is asked after, else not.
        t = self.thinker()
        t.prepared.small.car = {old: 8, new: 4}
        self.assertIn('Eldermere Six of 1935', t.scene(old, MIN, 'en', 'Hello there')['user'])
        self.assertIn('been told of it', t.scene(new, MIN, 'ko', '제 차 보셨어요?')['user'])
        self.assertNotIn('Eldermere', t.scene(new, MIN, 'ko', '요즘 제일 걱정되는 게 뭐예요?')['user']+t.scene(new, MIN, 'ko', '요즘 제일 걱정되는 게 뭐예요?')['system'])

    def test_the_fifth_time_he_nods(self):
        t = self.thinker()
        third = {q[i] for q in small.TOPICS['greet'].rows if 'third' in q[0] for i in (1, 2)}
        for lang, k in (('en', self.some[4]), ('ko', self.some[5]), ('ko', self.person(lambda p: p['vo'][0] == 1 and self.folk.age(p) > 30))):
            said = []
            for i in range(6):
                r = t.plan(k, 8*60+40*i, lang, 'Hello' if lang == 'en' else '안녕하세요')
                said.append(r.line)
                t.plan(k, 8*60+40*i+1, lang, 'Goodbye' if lang == 'en' else '안녕히 계세요')
            self.assertEqual([z[0] == '(' for z in said], [False]*4+[True]*2, said)
            self.assertEqual(len(set(said[:4])), 4, said)
            self.assertFalse(set(said[:2]) & third, said)
            self.assertNotEqual(t.plan(k, 8*60+DAY, lang, 'Hello').line[0], '(')

    def test_who_is_in_town(self):
        """Every occasion of the quest file can be told of but the story's own, every guest has words of his own, and one hears of them once."""
        import small_words
        text = (Path(__file__).resolve().parent.parent/'quests'/'kingsmere.quest').read_text(encoding='utf-8')
        ids, chats = re.findall(r'^\[occasion (\w+)\]', text, re.M), re.findall(r'^\[chat (\w+)\]', text, re.M)
        story = {'commission_larson', 'commission_callum', 'commission_geoffrey', 'geoffrey_again', 'watcher'}
        story |= {i for i, block in re.findall(r'^\[occasion (\w+)\]\n((?:(?!\[)[^\n]*\n)*)', text, re.M) if re.search(r'^when = seen ', block, re.M)}       # how a favour goes on nobody tells
        self.assertEqual({i for i in ids if 'hint_'+i not in small.TOPICS}, story)
        stories = (Path(__file__).resolve().parent.parent/'quests'/'errands.quest').read_text(encoding='utf-8')
        begin = {i for i in re.findall(r'^\[occasion (\w+)\]', stories, re.M) if 'hint_'+i in small.TOPICS}
        self.assertEqual({k[5:] for k in small.TOPICS if k.startswith('hint_')}, set(ids)-story | begin)
        self.assertEqual(len(begin), 10)                    # of the twelve one begins on the telephone and one on the wireless
        own = set(re.findall(r'^\[npc (\w+)\]\ncitizen = ', text, re.M))      # one of the town answers out of his own life
        self.assertEqual({g[0] for g in small_words.guests()}-{'*'}, set(chats)-own)
        errands = set(re.findall(r'^npc = (\w+)', text, re.M)) & {'colin', 'bram', 'amina', 'desmond'}
        self.assertEqual(len(errands)+len(begin), sum(t.act == 'favour' for t in small.TOPICS.values()))
        t, k = self.thinker(), next(p['k'] for p in self.city.folk if 30 < self.city.folk.age(p) < 60 and not p.get('vis'))
        s = t.prepared.small
        s.on = [('cider', 100), ('bank', 100)]
        r = t.plan(k, 12000, 'ko', '도와드릴까요?')
        self.assertIn('사과주', r.line)
        self.assertNotIn('{', r.line)
        seen = [t.plan(k, 12000+i, 'ko', q) for i, q in enumerate(('여기는 뭐가 볼만해요?', '어디 가면 좋아요?', '요즘 무슨 소문 없어요?'), 1)]
        self.assertFalse(any('사과주' in q.line for q in seen if hasattr(q, 'line')))
        user = t.new(self.city.folk[k], 12300, 'en', 'Any news round here?')
        self.assertIn('IN TOWN TODAY', user)

    def test_two_of_them_overheard(self):
        """small_pairs.txt: an exchange for whomever, by what they are to each other; friends of an age speak alike, and the young do not speak down."""
        import random
        t = self.thinker()
        t.ties.load()
        s, r, seen = t.prepared.small, random.Random(12), {}
        s.on = [('cider', 100)]
        for a in r.sample([k for k in range(self.folk.n) if self.folk.age(self.folk[k]) > 15 and not self.folk[k].get('vis')], 90):
            other = [f.to for f in t.ties.facts(a, 0) if isinstance(f.to, int) and f.to < self.folk.n and self.folk.age(self.folk[f.to]) > 15]
            if not other:
                continue
            b, lang, minute = r.choice(other), r.choice(('ko', 'ko', 'en')), r.randrange(200)*1440+r.randrange(500, 1260)
            lines = s.pair(a, b, minute, lang, r.choice(('', 'rain')))
            self.assertTrue(2 <= len(lines) <= 5, (a, b))
            for k, line in lines:
                self.assertIn(k, (a, b))
                self.assertNotRegex(line, r'[\[\]{}]|\bNone\b')
                self.assertEqual(lang == 'ko', bool(re.search('[가-힣]', line)), line)
            seen[s.paired[-1]] = seen.get(s.paired[-1], 0)+1
            self.assertEqual((t.prepared.voice.pair, self.city.among), ({}, False))       # to her he speaks as before
        self.assertGreater(len(seen), 25)
        self.assertEqual(small.plainly('friend', 40, 41, False), (True, True))
        self.assertEqual(small.plainly('kin', 17, 38, True), (False, True))
        self.assertEqual(small.plainly('next', 40, 41, False), (False, False))

    def test_a_place_however_it_is_spaced(self):
        c, p = self.city, self.folk[self.person(lambda p: 25 < self.folk.age(p) < 60 and not p.get('vis'))]
        at = lambda q: (c.find(q, p, MIN) or (None,))[0]
        long_ = next(q[2] for q in self.folk.places if q[2].count(' ') == 1 and len(q[2]) > 5 and q[6])
        self.assertIsNotNone(at(long_+' 어디예요?'))
        self.assertEqual(at(long_.replace(' ', '')+' 어디예요?'), at(long_+' 어디예요?'))
        self.assertIsNone(at('다시 장난치면 안 돼요'))
        self.assertIsNotNone(at('시장 어디예요?'))

    def test_the_formal_level(self):
        for a, b in {'저는 안 바빠요.': '저는 안 바쁩니다.', '예뻐요.': '예쁩니다.', '배가 고파요?': '배가 고픕니까?', '어때요?': '어떻습니까?', '원래 이래요.': '원래 이렇습니다.', '제가 주울게요.': '제가 줍겠습니다.', '도울게요.': '돕겠습니다.', '불을 꺼요.': '불을 끕니다.',
                     '들을게요.': '듣겠습니다.', '만들게요.': '만들겠습니다.', '아파요.': '아픕니다.', '몰라요.': '모릅니다.', '골라요.': '고릅니다.', '뭐가요?': '뭐가 말입니까?', '학생이래요.': '학생이랍니다.'}.items():
            self.assertEqual(K.register(a, K.FORMAL), b)
        for a, b in {'언제가 좋아요?': '언제가 좋아?', '숙제가 있어요.': '숙제가 있어.', '제가 할게요.': '내가 할게.', '아니에요.': '아니야.', '아뇨, 싫어요.': '아니, 싫어.'}.items():
            self.assertEqual(K.register(a, K.PLAIN), b)

    def test_nobody_waits_for_ever(self):
        """A model that does not come: he thinks aloud, thinks on, and answers by himself; what comes later is only kept."""
        class Slow:
            model, sent = 'mock', threading.Event()

            def __call__(self, scene):
                Slow.sent.wait(20)
                return ({'raw': '{"line":"바다요? 잘 몰라요.","tone":"dry"}'},)
        d = SimpleNamespace(provider=Slow(), executor=ThreadPoolExecutor(1), pending=None, calls=0, limit=99, ai_lines=0)
        desk = thoughtdesk.Desk(FOLK, d, None, 'compatible')
        beats = []
        desk.wire = SimpleNamespace(sample=lambda: None, beat=lambda serial, k, shape, r, line: beats.append(line), shown=lambda *a: None, ready=lambda *a: None, waits=lambda *a: None, effects=lambda *a: None, budget=lambda *a: None)
        desk.exchange, desk.offer = lambda lang, now: None, lambda *a, **k: None
        q = citizens.Request(serial=3, citizen=2, minute=57*DAY+MIN, text='바다에 빠진 적 있어요, 어릴 때?')
        self.assertIsNone(desk.step(q, 'ko', 100.))
        self.assertIsNone(desk.step(q, 'ko', 101.))
        self.assertEqual(len(beats), 1)
        desk.step(q, 'ko', 103.)
        desk.step(q, 'ko', 104.)
        desk.step(q, 'ko', 107.)
        self.assertEqual(len(beats), 3)
        self.assertTrue(all(0 < len(b) < 32 for b in beats), beats)
        a = desk.step(q, 'ko', 112.)
        self.assertEqual((a.serial, a.source), (3, 1))
        self.assertIsNone(desk.step(q, 'ko', 113.))         # and once
        Slow.sent.set()
        desk.pending[0].result(5)
        self.assertIsNone(desk.step(q, 'ko', 114.))
        self.assertEqual(desk.store.words[2][-1][1], a.lines[0][1])      # the late one has not been said
        d.executor.shutdown()

    def test_what_she_did_said_to_her_face(self):
        for a, b in (('라라가 장터를 뚫고 달렸다', '장터를 뚫고 달리셨'), ('라라가 길에서 총을 쐈다', '길에서 총을 쏘셨'), ('라라가 프랭크 차를 들이받았다', '프랭크 차를 들이받으셨'), ('라라가 프랭크한테 길을 물었다', '프랭크한테 길을 물으셨'),
                     ('프랭크가 라라를 구해 냈다', ''), ('라라가 세 사람을 죽였다', ''), ('라라는 호랑이와 무슨 관계가 있다', '')):
            self.assertEqual(of_you(a), b)

    def test_the_rovers_are_those_of_the_game(self):
        src = (SRC/'city_mind.cpp').read_text(encoding='utf8')
        rows = {int(d): 1 if w == 'Y_won' else -1 for d, w in re.findall(r'\{(\d+), [\d.]+f?, (Y_won|Y_lost), Rovers', src)}
        self.assertEqual(rows, small.BIG)
        self.assertIn('(doy > 130 && doy < 220) || doy == 122 || doy == 136 || doy == 248', src)
        self.assertIn('r < (doy > 220 && doy < 320 ? .2f : .36f) ? 1 : r < .72f ? -1 : 0', src)
        air = (SRC/'year_air.h').read_text(encoding='utf8')
        words = ' '.join(re.findall(r'"([^"]*)"', air[air.index('month[12] = {'):air.index('};', air.index('month[12] = {'))])).split()
        self.assertEqual(''.join(w[2] for w in words), small.WARM)

    # ---- the Korean of it
    def test_one_way_of_speaking_to_a_person(self):
        t = self.thinker()
        k = self.person(lambda p: p['vo'][0] == 2 and not p.get('vis'))
        p, v = self.folk[k], t.prepared.voice
        self.assertEqual(v.level(p, MIN), K.POLITE)         # to a stranger, however old he is
        t.store.talked(k, MIN, 'work', t.city.base(p), None)
        t.store.of(k)['b'][0] = 60                          # he trusts her now, but this talk goes on as it began
        self.assertEqual(v.level(p, MIN+3), K.POLITE)
        self.assertEqual(v.level(p, MIN+DAY), K.PLAIN)
        t.store.of(k)['b'][0] = -60                         # and not back again
        self.assertEqual(v.level(p, MIN+2*DAY), K.PLAIN)

    def test_the_first_answer_names_it(self):
        t = self.thinker()
        for key, words in (('nights', '근무'), ('lease', '가게'), ('parent_care', '때문에'), ('seek', '일자리'), ('loan', '빌려')):
            k = self.person(lambda p: (c := t.prepared.care(p, 'ko', MIN)) and c['key'] == key and c['role'] == 'a' and p.get('vis') is None and self.folk.age(p) > 20)
            r = t.plan(k, MIN, 'ko', '요즘 어떻게 지내세요?')
            self.assertIn(words, r.line)
            self.assertLessEqual(len(M.sentences(r.line)), 3, r.line)

    def test_no_marks_left_in_korean(self):
        t = self.thinker()
        for k in self.some:
            p = self.folk[k]
            for d in (0, 60, 200):
                for c in self.folk.cares(p, 'ko', d):
                    text = ' '.join(str(c.get(n, '')) for n in ('open', 'stake', 'decide', 'close', 'trust'))
                    self.assertNotRegex(text, r'[\[\]{}]')
                for z in self.folk.knows(p, 'ko', d):
                    self.assertNotRegex(z[1], r'[\[\]{}]')
            for what in ('work', 'family', 'doing', 'past', 'like', 'home', 'name'):
                self.assertNotRegex(t.prepared.common(p, MIN, 'ko', what, P.CANON[what][1] if what in P.CANON else '').line, r'[\[\]{}]|^$')

    def test_the_new_part_is_small_and_the_front_stays(self):
        t = self.thinker()
        ask = {'ko': ('비가 오면 배들은 어떻게 돼요?', '제가 도울 일이 있을까요?', '왜 그렇게 생각하세요, 정말로?'), 'en': ('What happens to the boats when it rains?', 'Is there something I could do?', 'Why do you think so, honestly?')}
        for k in self.some[::4]:
            for lang in ask:
                fronts = set()
                for i, q in enumerate(ask[lang]):
                    sc = t.scene(k, MIN+i, lang, q, 'rain')
                    self.assertLessEqual(budget.tokens(sc['user']), T.NEW+4)
                    self.assertTrue(sc['system'].startswith(T.RULES))
                    fronts.add(sc['system'])
                    t.store.talked(k, MIN+i, 'other', 40, (q, 'x'*160))
                self.assertEqual(len(fronts), 1)

    # ---- without a model
    def test_three_questions_and_their_answers(self):
        t = self.thinker()
        n = same = 0
        for k in self.some:
            p = self.folk[k]
            for lang in ('ko', 'en'):
                t.store.words.clear()
                t.prepared.talk.clear()
                said = []
                for turn in range(5):
                    cards = t.prepared.suggest(p, MIN+turn, lang)
                    self.assertEqual(len({c.id for c in cards}), 3, (k, lang, cards))
                    for c in cards:
                        self.assertIsNone(re.search(r'[{}\[\]]', c.text), c)
                        self.assertEqual(bool(re.search('[가-힣]', c.text)), lang == 'ko', c)
                        self.assertLess(len(c.text), 96, c)
                    r = t.plan(k, MIN+turn, lang, cards[turn % 3].text)
                    self.assertIsInstance(r, P.Reply, (k, cards[turn % 3]))
                    self.assertNotIn(r.source, ('small', 'large'))
                    self.assertTrue(1 < len(r.line) <= 383 and r.line.isprintable(), (k, r))
                    self.assertIsNone(re.search(r'[{}\[\]]', r.line), (k, r.line))
                    self.assertEqual(bool(re.search('[가-힣]', r.line)), lang == 'ko', (k, cards[turn % 3], r.line))
                    same += r.line in said
                    said.append(r.line)
                    n += 1
        self.assertLess(same/n, .02)
        self.assertEqual(t.gov.counts['small'], 0)

    def test_the_facts_fit(self):
        """Every question and every piece of advice for every matter, in both languages, with nothing left unfilled."""
        t, seen = self.thinker(), set()
        for p in self.folk.everybody():
            for row in p.get('mat', ()):
                m = self.folk.matters[row[0]]
                if row[1] != 'a' or m['k'] in seen:
                    continue
                seen.add(m['k'])
                for i, lang in enumerate(('en', 'ko')):
                    q = P.ASKED[m['k']]
                    texts = [t.prepared.hers(p, m, z[i], lang) for z in list(q.ask.values())+[a.say for a in t.prepared.ways(m)] if M.have(m, z[i])]+[M.tell(self.folk, p, m, a.moved[i], lang, 'a', 'o', long=False) for a in t.prepared.ways(m)]
                    for s in texts:
                        self.assertIsNone(re.search(r'[{}\[\]]', s), (m['k'], s))
        self.assertGreater(len(seen), 48)

    def test_typed_questions_known_again(self):
        t = self.thinker()
        k = self.with_choice(t, 'claim')
        kinds = {}
        for lang, rows in (('en', ('Hello!', "What's your name?", 'What do you do for a living?', 'Is something the matter?', 'Why?', 'What are you going to do?', 'Do you have any family?', 'Where is the Minster?', 'What time is it?', 'Thank you.')),
                           ('ko', ('안녕하세요', '성함이 어떻게 되세요?', '무슨 일 하세요?', '무슨 걱정 있어요?', '왜요?', '어떻게 하실 거예요?', '가족은요?', '대성당이 어디예요?', '지금 몇 시예요?', '고마워요'))):
            t.prepared.talk.clear()
            for i, q in enumerate(rows):
                r = t.plan(k, MIN+i, lang, q)
                self.assertIsInstance(r, P.Reply, q)
                kinds[q] = r.id
        self.assertTrue(kinds['Is something the matter?'].startswith('m:claim:o'), kinds)
        self.assertTrue(kinds['Why?'].startswith('m:claim:s'), kinds)
        for q in ('What did you think of the war films on television last night?', '크레인에서 내려다보면 사람들이 어떻게 보였어요?', 'What do you do when the sea is too rough to work?', 'Do you think people can change?'):
            self.assertIsInstance(t.plan(k, MIN+20, 'ko' if re.search('[가-힣]', q) else 'en', q), T.Job, q)

    def test_first_words(self):
        t = self.thinker('offline')
        k = self.with_choice(t)
        p = self.folk[k]
        new = t.prepared.opening(p, MIN, 'en')
        t.plan(k, MIN, 'en', "What's on your mind?")
        r = t.plan(k, MIN+1, 'en', "I'll come back on Tuesday.")
        self.assertEqual(r.promise['word'], 'Tuesday')
        self.assertNotIn('due', t.prepared.tags(p, MIN+DAY))
        tuesday = 3*DAY+15*60
        self.assertIn('due', t.prepared.tags(p, tuesday))
        self.assertIn(k, [w[0] for w in t.waits(tuesday)])
        came = t.prepared.opening(p, tuesday, 'en')
        before = t.minds.trust(p, tuesday)
        t.plan(k, tuesday, 'en', 'Hello')
        self.assertGreater(t.minds.trust(p, tuesday), before)
        self.assertEqual(t.store.of(k)['p'][0]['st'], 'kept')
        self.assertNotEqual(new.line, came.line)
        # And another who waits for nothing.
        k = self.person(lambda p: p['k'] > k and self.folk.age(p) > 30 and not p.get('vis'))
        p = self.folk[k]
        t.plan(k, MIN, 'ko', '화요일에 다시 올게요.')
        before = t.minds.trust(p, MIN+1)
        self.assertIn(k, t.day_over(5*DAY))
        self.assertEqual(t.day_over(5*DAY+60), [])
        self.assertLess(t.minds.trust(p, 5*DAY), before)
        self.assertIn('broken', t.prepared.tags(p, 5*DAY))
        self.assertEqual(t.prepared.suggest(p, 5*DAY, 'ko')[0].id, 'c:sorry')
        self.assertTrue(any('did not come' in w for w in t.memories(p, 5*DAY)), t.memories(p, 5*DAY))

    def test_ready_in_time(self):
        t = self.thinker()
        took = []
        for k in self.some[:60]:
            t.brief(k, MIN, 'ko')
            a = time.perf_counter()
            q = t.brief(k, MIN+1, 'ko')
            r = t.plan(k, MIN+1, 'ko', q['cards'][0].text)
            took.append(time.perf_counter()-a)
            self.assertIsInstance(r, P.Reply)
        took.sort()
        self.assertLess(took[len(took)*9//10], .2)

    # ---- with one
    def test_the_prompt(self):
        t = self.thinker()
        new, whole = [], []
        for k in self.some:
            for lang, q in (('ko', '요즘 제일 걱정되는 게 뭐예요?'), ('en', 'What did your father teach you about work?')):
                p = self.folk[k]
                a = t.scene(k, MIN, lang, q, 'rain')
                b = t.scene(k, MIN+40, lang, 'And then?')
                self.assertEqual(a['system'], b['system'])  # the long part is the same, so it can be cached
                self.assertTrue(a['system'].startswith(T.RULES))
                self.assertIsNone(re.search(r'[{}]', a['system'][len(T.RULES):]), a['system'][len(T.RULES):])
                new.append(budget.tokens(a['user']))
                whole.append(new[-1]+budget.tokens(a['system']))
                self.assertNotIn('own_', a['system'])
        for rows, half, most in ((new, 170, 300), (whole, 1230, 1600)):
            rows.sort()
            self.assertLess(rows[len(rows)//2], half)
            self.assertLess(rows[-1], most)
            self.assertLess(rows[len(rows)*9//10], most*.88)

    def test_what_is_kept_back_is_not_in_it(self):
        t = self.thinker()
        k = self.person(lambda p: any('trust' in c and 'matter' in c and '£' in c['trust'] for c in self.folk.cares(p, 'en', 87)[:1]) and self.folk.age(p) > 20)
        p = self.folk[k]
        secret = self.folk.cares(p, 'en', 87, whole=True)[0]['trust']
        self.assertNotIn(secret, t.scene(k, MIN, 'en', 'Why?')['system'])
        self.assertIn('Kept back', t.scene(k, MIN, 'en', 'Why?')['system'])
        t.store.talked(k, MIN, 'issue', self.city.base(p))
        t.store.change(k, trust=80)
        self.assertIn(secret, t.scene(k, MIN, 'en', 'Why?')['system'])

    def job(self, t, k, q='What did your father teach you about work?', lang='en', minute=MIN):
        j = t.plan(k, minute, lang, q)
        self.assertIsInstance(j, T.Job, j)
        t.gov.begin(k)
        return j

    def test_held_against_his_life(self):
        t = self.thinker()
        k = self.person(lambda p: p.get('job') and self.folk.age(p) == 44)
        ok = t.finish(self.job(t, k), '{"line":"To be early, and to keep my mouth shut. I managed the first.","tone":"dry","feels":{"joy":1},"tells":1,"keep":"She asked what Dad taught me."}')
        self.assertEqual((ok.source, ok.tone, ok.keep), ('small', 'dry', 'She asked what Dad taught me.'))
        for i, bad in enumerate(('I saw it on my smartphone.', '일이 중요하죠.', 'Mr Zebedee told me in 1823.', "He left me £98,765.", 'As an AI language model I have no father.', '', 'x'*340)):
            r = t.finish(self.job(t, k, f'What would you change about the town if you were mayor {"of it "*i}?'), json.dumps({'line': bad}, ensure_ascii=False))
            self.assertNotIn(r.source, ('small', 'large'), bad)
            self.assertTrue(r.line)
        half = t.finish(self.job(t, k, 'What is the best thing you ever bought?'), '{"line":"A good pair of boots. Mr Zebedee sold them me."}')
        self.assertEqual((half.line, half.source), ('A good pair of boots.', 'small'))
        self.assertEqual(t.gov.counts['refused'], 7)
        gone = t.finish(self.job(t, k, 'Do you ever dream about the sea?'), None)
        self.assertNotIn(gone.source, ('small', 'large'))

    def test_said_once_paid_once(self):
        t = self.thinker()
        k = self.person(lambda p: p.get('job') and self.folk.age(p) == 44)
        t.finish(self.job(t, k), '{"line":"To be early.","tone":"dry"}')
        mood = t.minds.state(self.folk[k], MIN).mood
        later = next(d*DAY+MIN for d in range(2, 9) if t.minds.state(self.folk[k], d*DAY+MIN).mood == mood and t.prepared.care(self.folk[k], 'en', d*DAY+MIN).get('stage', 0) == t.prepared.care(self.folk[k], 'en', MIN).get('stage', 0))
        r = t.plan(k, later, 'en', 'What did your father teach you about work?')
        self.assertEqual((r.source, r.line), ('cache', 'To be early.'))

    def test_what_a_talk_may_change(self):
        t = self.thinker()
        k = self.person(lambda p: p.get('job') and self.folk.age(p) == 44 and not p.get('vis'))
        p = self.folk[k]
        base = t.minds.trust(p, MIN)
        for i in range(8):
            t.finish(self.job(t, k, f'What do you make of the new bridge{"es"*i} they talk about?', minute=MIN+i), json.dumps({'line': f'Not much, and that is {"very "*i}little.', 'feels': {'trust': 3, 'joy': 3}, 'tells': 3, 'next': 'along', 'promise': {'by': 'her', 'what': 'bring', 'when': 'Tuesday'}}))
        self.assertLessEqual(t.minds.trust(p, MIN+9), base+T.SCALE['trust'][2])        # not in an afternoon
        self.assertEqual(t.store.promises(k), [])           # she promised nothing, whatever was written
        self.assertFalse(any(m.kind == 'secret' for m in t.store.of(k)['m']))
        r = t.plan(k, MIN+12, 'en', "You're a stupid old fool and the town knows it")
        self.assertEqual((r.id, r.next), ('c:rude', 'stay'))    # no model is paid to be insulted
        self.assertEqual(t.plan(k, MIN+13, 'en', 'Stupid').next, 'go')
        self.assertLess(t.minds.bond(p, MIN).liking, 12)
        self.assertIn('rude', [m.kind for m in t.store.of(k)['m']])
        kid = self.person(lambda p: 6 < self.folk.age(p) < 11 and not p.get('vis'))
        r = t.finish(self.job(t, kid, 'Do you think fish sleep with their eyes open?'), '{"line":"They have to. They have not got any lids.","feels":{"fear":3},"next":"along"}')
        self.assertEqual(r.next, 'stay')
        self.assertNotIn('fear', t.store.traces(kid, MIN, self.folk[kid]['tr']))

    def test_another_course(self):
        """Her advice carries when it has carried enough, and then everybody it touches tells the same."""
        t = self.thinker('offline')
        k = self.with_choice(t, 'wall2')
        p = self.folk[k]
        c = t.prepared.care(p, 'en', MIN)
        m = self.folk.matters[c['matter']]
        end = 'tea' if m['e'] == 'law' else 'law'
        a = next(a for a in P.ASKED['wall2'].advice if end in a.ends)
        t.store.talked(k, MIN, 'issue', self.city.base(p))
        text = t.prepared.hers(p, m, a.say[0], 'en')
        t.plan(k, MIN, 'en', 'Is something the matter?')
        got = []
        for d in range(12):
            t.store.talked(k, d*30+MIN, 'issue', self.city.base(p))
            r = t.plan(k, d*30+MIN+1, 'en', text)
            got.append(r.decided)
            if r.decided:
                break
            t.store.change(k, trust=8)
        self.assertEqual(got[-1], end)
        self.assertGreater(len(got), 1)                     # not at the first word
        self.assertEqual(m['e'], end)
        late = max(m['at'])+1
        mine, his = (self.folk.cares(self.folk[x], 'en', late)[0] for x in (k, m['p']['b']))
        lines = [q[5] for q in M.LINE['wall2'] if q[2] == end]
        self.assertTrue(mine['open'] and his['open'] and lines)
        self.assertEqual(t.store.courses, {str(c['matter']): end})
        with tempfile.TemporaryDirectory() as folder:       # and after a restart
            t.store.path = Path(folder)/'minds.json'
            t.store.save()
            t.store.flush()
            m['e'] = 'law' if end == 'tea' else 'tea'
            T.Thinker(self.city, R.Store(t.store.path), t.gov)
            self.assertEqual(m['e'], end)

    def test_a_life_may_turn(self):
        t = self.thinker()
        t.large = True
        k = self.with_choice(t, 'blame')
        p = self.folk[k]
        q = 'Who would be hurt if you told them what happened in that room?'
        self.assertFalse(self.job(t, k, q).big)             # a stranger
        t.gov.flying.clear()
        for i, r in enumerate(('Is something the matter?', 'Why?', 'What will you do?')):
            t.plan(k, MIN+i, 'en', r)
        t.store.change(k, trust=60)
        self.assertTrue(self.job(t, k, q, minute=MIN+4).big)
        t.gov.flying.clear()
        self.assertFalse(self.job(t, k, q+' And you?', minute=MIN+5).big)       # once for each stage of a matter
        self.assertIn('you may let her move you', t.scene(k, MIN+5, 'en', q)['user'])
        self.assertTrue(p)

    def test_saved_and_bounded(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)/'minds.json'
            t = self.thinker(path=path)
            k = self.person(lambda p: p.get('job') and self.folk.age(p) == 44)
            j = self.job(t, k, 'My name is Owen from Seoul, what did your father teach you?')
            t.finish(j, '{"line":"To be early.","keep":"Owen from Seoul asked about Dad."}')
            t.plan(k, MIN+1, 'en', "I'll come back on Tuesday, Owen's honour.")
            self.assertTrue(t.store.flush())
            self.assertFalse(t.store.flush())
            raw = path.read_text(encoding='utf8')
            for w in ('Owen', 'Seoul', 'honour', 'father'):
                self.assertNotIn(w, raw)                    # never her words
            again = R.Store(path)
            self.assertEqual([m.row() for m in again.of(k)['m']], [m.row() for m in t.store.of(k)['m']])
            self.assertEqual(again.promises(k)[0]['word'], 'Tuesday')
            for i in range(600):
                for z in range(14):
                    t.store.talked(i, MIN+i, 'work', 40)
                    t.store.remember(i, R.Moment(MIN+i-z*70, R.CODES[z % 12], f'm:{z}', c='She asked about something that takes the whole of a line to say.'))
                t.store.answers[str(i)] = [1, 'A line of some length that was once written.', 'dry', '', 'x']
            self.assertLessEqual(len(t.store.rows), t.store.PEOPLE)
            t.store.flush()
            self.assertLessEqual(path.stat().st_size, 300_000)
            path.write_text('{"talks":', encoding='utf8')
            self.assertEqual(R.Store(path).rows, {})

    def test_the_night(self):
        t = self.thinker()
        n = Night(t)
        ks = self.some[:10]
        for k in ks:
            t.plan(k, MIN, 'en', 'Is something the matter?')
        k = ks[0]
        scene, who = n.scene(DAY-60)
        self.assertEqual(len(who), 8)
        self.assertLess(n.size(scene, who), 1500)
        raw = json.dumps({f'k{q:04d}': {'think': 'She waited for me to finish. People do not.', 'do': 'seek', 'feels': {'joy': 1}} for q in who[:5]}|{f'k{who[5]:04d}': {'think': 'Zebedee 4567 did it.', 'do': 'fly'}})
        out = n.finish(who, DAY-60, raw)
        self.assertEqual(out[who[0]], ('seek', 'She waited for me to finish. People do not.'))
        self.assertEqual(out[who[5]][1], '')                # nothing that is not in the note
        self.assertIn('seek', t.prepared.tags(self.folk[who[0]], DAY+600))
        self.assertTrue(any('She waited' in w for w in t.memories(self.folk[who[0]], DAY+600)))
        self.assertEqual(n.scene(DAY-50), (None, []))       # nobody twice
        for k in ks:
            t.plan(k, 3*DAY+MIN, 'en', 'You are very kind, thank you for telling me')
        out = n.finish(n.met(4*DAY-60), 4*DAY-60, None)
        self.assertEqual(len(out), 8)
        self.assertTrue(all(do in ('seek', 'tell', 'avoid', 'bring', 'choose', 'none') for do, _ in out.values()))

    def test_two_overheard(self):
        t = self.thinker()
        o = overheard.Overheard(t)
        o.small = 0
        t.prepared.scene_heard = lambda p, minute, lang: overheard.hearsay(t, p, minute, lang)
        a = self.person(lambda p: 25 < self.folk.age(p) and any(q[3] >= 60 for q in p['tie']))
        b = next(q[1] for q in self.folk[a]['tie'] if q[3] >= 60)
        lines = o.begin(a, b, MIN, 'en', '', 100.)
        self.assertGreaterEqual(len(lines), 2)
        self.assertFalse(o.due(104.9))
        self.assertTrue(o.due(105.1))
        self.assertFalse(o.due(105.1, still=False))
        s = o.scene()
        self.assertLess(o.size(s), 1500)
        q = dict(o.on)
        self.assertEqual(o.finish(q, '{"lines":[["A","I rang him on my smartphone."],["B","Did you?"]]}'), [])
        got = o.finish(q, json.dumps({'lines': [['A', 'I have not slept.'], ['B', 'You never do.'], ['A', 'No. But I used to mind.'], ['C', 'Me neither.']], 'gist': 'They were on about not sleeping, and one of them laughed.', 'gist2': 'They were on about not sleeping, and one of them laughed.'}))
        self.assertEqual([k for k, _ in got], [a, b, a])
        self.assertEqual(o.more[0], (a, b))
        told = 0
        for d in range(1, 6):                               # heard again another day, and told on by a friend
            o.begin(a, b, d*DAY+MIN, 'en', '', 0.)
            told += o.on['lines'][-1][1] == 'No. But I used to mind.'
            self.assertTrue(o.on['asked'])
        self.assertTrue(0 < told < 6)
        friends = [k for k in range(self.folk.n) if k not in (a, b) and any(q[1] in (a, b) and q[3] >= 40 for q in self.folk[k]['tie'])]
        heard = [k for k in friends if overheard.hearsay(t, self.folk[k], MIN+200, 'en')]
        self.assertTrue(heard)
        self.assertTrue(any('not sleeping' in w for w in t.heard(self.folk[heard[0]], MIN+200)))
        self.assertIsNone(overheard.hearsay(t, self.folk[heard[0]], MIN+20, 'en'))

    # ---- how it looks, and over the wire
    def test_shape(self):
        t = self.thinker()
        k = self.person(lambda p: 30 < self.folk.age(p) < 60 and p['st'] == 'work')
        p = self.folk[k]
        a = t.shape(p, MIN, P.Reply('No.', 'cross', 'no', {'anger': 2}))
        self.assertEqual((T.ACTS[a['act']], T.ACTS[a['then']], T.MANNERS[a['manner']], T.MIENS[a['mien']]), ('TalkAngry', 'No', 'Cross', 'Anger'))
        old = self.person(lambda p: self.folk.age(p) > 78)
        b = t.shape(self.folk[old], 10*60, P.Reply('Yes.', 'plain'))
        self.assertIn(T.MANNERS[b['manner']], ('Old', 'Tired'))
        self.assertLess(b['voice'][0], 100)
        for tone in T.TONES:
            self.assertIn(tone, wire.TONES)

    def ask_block(self, k, tick=1, flags=0, pair=(0, 0), listened=0., minute=MIN, wire_done=BEFORE | 1):
        """What the game writes: one person near, with a state, a bond, a memory and a piece of news."""
        w = lambda s: s.encode('utf-16-le').ljust(160, b'\0')
        out = bytearray(wire.ASKS)
        wire.ASK.pack_into(out, 0, wire.MAGIC, tick, minute, flags, *pair, listened, wire_done)
        for i in range(wire.NEAR):
            at = wire.ASK.size+i*wire.PERSON
            if i:
                struct.pack_into('<I', out, at, wire.NOBODY)
                continue
            wire.MIND.pack_into(out, at, k, 90., *[10, 90, 0, 0, 0, 0, 0, 0], *[0, 70, 0, 0, 0, 0, 0, 0], 40, 10, 4, 1, 20, 10, 0, 0, 0, 3, 3, 600., 44, 12, 9, 61)
            wire.FAME.pack_into(out, at+wire.PERSON-wire.FAME.size, 'True: a bell.\nNothing else.'.encode('utf-16-le'), 'The Croft girl.'.encode('utf-16-le'), '안녕하세요, 크로프트 양.'.encode('utf-16-le'))
            at += wire.MIND.size
            out[at:at+320] = w('about the lift')+w('승강기 때문에')
            at += 320
            wire.SEEN.pack_into(out, at, 30., 0, 0, 1, 60, w('Lara pushed a man off the kerb')+w('라라가 어떤 남자를 밀었다'))
            wire.NEWS.pack_into(out, at+4*wire.SEEN.size, 400., 1235, 1, 1, 0, 0, w('Lara rode through the market')+w('라라가 장터를 뚫고 달렸다'))
        return bytes(out)

    def test_the_wire(self):
        s = wire.read_ask(self.ask_block(4217, 9, wire.WET | wire.LISTENING, (5, 6), 2.5))
        k, score, state, bond, seen, news = s.people[0]
        self.assertEqual((len(s.people), k, state.mood, state['rest'], state['anger'], bond.trust, bond.talks, bond.last, s.pair), (1, 4217, 'cross', 90, 70, 20, 3, MIN-600, (5, 6)))
        self.assertEqual((bond.admiration, bond.envy, bond.wariness, bond.fame), (44, 12, 9, .61))
        self.assertEqual((s.finished, s.fame), (BEFORE | 1, {4217: (3, 'True: a bell.\nNothing else.', 'The Croft girl.', '안녕하세요, 크로프트 양.')}))
        self.assertIn('you saw: Lara pushed', seen[0])
        self.assertEqual((news[0][0].ko, news[0][0].lara, news[0][1]), ('라라가 장터를 뚫고 달렸다', True, 1234))
        self.assertEqual(s.car, {4217: 0})
        b = bytearray(self.ask_block(4217, 9, 5*wire.HEARD))
        b[wire.ASK.size+33] |= 9 << 2                       # Mind::knows: her open car stands near him, and he has seen it before
        s = wire.read_ask(bytes(b))
        self.assertEqual((s.car, s.fame[4217][0], s.flags//wire.HEARD & 7), ({4217: 9}, 3, 5))
        self.assertIsNone(wire.read_ask(bytes(wire.ASKS)))
        t = self.thinker()
        t.minds.feed(k, MIN, state, bond, seen, [news[0][0]])
        user = t.scene(k, MIN, 'en', 'What do you think of me?')['user']
        for w in ('tired out', 'angry about the lift', 'pushed a man', 'rode through the market'):
            self.assertIn(w, user)
        buf = bytearray(wire.SIZE)
        w = wire.Wire(buf=buf, owner=77)
        r = P.Reply('Yes.', 'warm', 'yes', {'joy': 1}, next='go')
        w.ready([(4217, 'ko', '안녕하세요.', ['하나?', '둘?', '셋?'])])
        w.shown(5, 4217, t.shape(self.folk[k], MIN, r), r)
        w.effects([T.Effect(4217, dict(trust=4, fear=-300), dict(joy=20, anger=-5), 'talked', dict(by='her', what='bring', due=5000.), 12, 'helped')]*18)
        w.waits([(4217, 10, 20, 3, 'promise')])
        w.budget(t.gov)
        q = wire.READY.unpack_from(buf, wire.AT_READY)
        self.assertEqual((q[0], q[1], wire.text_of(q[2]), wire.text_of(q[5])), (4217, 1, '안녕하세요.', '셋?'))
        q = wire.SHOWN.unpack_from(buf, wire.AT_SHOWN)
        self.assertEqual((q[0], q[1], q[9]), (5, 4217, 1))
        self.assertEqual(wire.GIVE.unpack_from(buf, wire.ASKS), (wire.MAGIC, 77, 18, 0))
        q = wire.MOVED.unpack_from(buf, wire.AT_MOVED)
        self.assertEqual((q[0], q[1], q[4], mind.DEEDS[q[6]], mind.DEEDS[q[7]], q[8], q[9], q[10], q[17], q[18]), (4217, 4, -100, 'talked', 'gift', 1, 20, 0, 5000., 12))
        self.assertEqual(wire.WAIT.unpack_from(buf, wire.AT_WAIT), (4217, 10, 20, 3, 1))
        self.assertEqual(wire.BUDGET.unpack_from(buf, wire.AT_BUDGET)[7], 0)

    def test_the_desk(self):
        server = HTTPServer(('127.0.0.1', 0), Mock)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        chat = api.Resilient(api.provider_for('local', f'http://127.0.0.1:{server.server_port}/v1/chat/completions', 'mock', 5))
        d = SimpleNamespace(provider=chat, calls=0, limit=99, pending=None, executor=ThreadPoolExecutor(1), ai_lines=0)
        self.addCleanup(d.executor.shutdown)
        buf = bytearray(wire.SIZE)
        desk = thoughtdesk.Desk(FOLK, d, None, 'local', wire=wire.Wire(buf=buf))
        while desk.mind.ties.web is None:                   # read beside the first talk
            time.sleep(.05)
        k = next(k for k in range(desk.city.folk.n) if desk.city.folk[k].get('job') and desk.city.folk.age(desk.city.folk[k]) > 40)
        Mock.seen.clear()
        Mock.say = lambda body: '{"line":"비 오기 전에 들어가려던 참이에요.","tone":"curt","act":"look_round","next":"stay"}'

        def through(r, lang='ko', end=9.):
            zero = time.monotonic()
            while time.monotonic()-zero < end:
                a = desk.step(r, lang, desk.now+min(.01, time.monotonic()-zero))       # the desk's own clock, which goes slowly here
                if a:
                    return a
                time.sleep(.01)

        ask = lambda n, text, who=k, minute=MIN, flags=1, partner=0xffffffff: citizens.Request(n, who, minute, partner=partner, flags=flags, text=text)
        # Somebody near: ready before she says a word, and nothing is sent for him.
        buf[:wire.ASKS] = self.ask_block(k, 1)
        for i in range(12):
            desk.step(None, 'ko', 100+i*.4)
        q = wire.READY.unpack_from(buf, wire.AT_READY)
        self.assertEqual((q[0], Mock.seen), (k, []))
        first = wire.text_of(q[3])
        a = time.perf_counter()
        said = desk.step(ask(1, first), 'ko', 110.)
        self.assertLess(time.perf_counter()-a, .2)
        self.assertEqual((said.source, Mock.seen), (1, []))
        # A question of her own goes out once, with a breath meanwhile.
        Mock.wait = .15
        r = ask(2, '비 오는 날엔 가게 앞에서 무슨 생각을 하세요?')
        self.assertIsNone(desk.step(r, 'ko', 111.))
        self.assertTrue(wire.text_of(bytes(buf[wire.AT_BREATH:wire.AT_BREATH+64])))
        said = through(r)
        self.assertEqual((said.source, said.lines[0][1], len(Mock.seen)), (2, '비 오기 전에 들어가려던 참이에요.', 1))
        self.assertEqual(T.ACTS[desk.shape['then']], 'LookRound')
        self.assertEqual(desk.gov.used()[0], 200+80+90)     # what the server says it was, the cached part at a tenth
        self.assertIsNone(desk.step(r, 'ko', 112.))         # said once
        # She walks on before it is there: no answer, but it is kept, and the next one is served meanwhile.
        Mock.wait = .3
        Mock.say = lambda body: '{"line":"한 번요. 장화까지 다 젖었죠."}'
        self.assertIsNone(desk.step(ask(3, '바다에 빠진 적 있어요, 어릴 때?'), 'ko', 113.))
        said = desk.step(ask(4, '배를 타고 멀리 떠나고 싶은 날도 있나요?', who=k+1), 'ko', 113.1)
        self.assertEqual((said.source, said.citizen), (1, k+1))
        time.sleep(.5)
        self.assertIsNone(desk.step(None, 'ko', 114.))
        self.assertEqual(len(desk.store.answers), 2)
        # Two overheard, for five seconds.
        desk.pairs.small = 0
        Mock.wait = 0
        Mock.say = lambda body: '{"lines":[["A","그래서 잠을 못 자요."],["B","저도요."]],"gist":"They were on about not sleeping.","gist2":"둘 다 잠을 못 잔대요."}'
        b = desk.city.folk[k]['tie'][0][1]
        r = ask(5, '', flags=2, partner=b)
        n = len(Mock.seen)
        self.assertGreaterEqual(len(desk.step(r, 'ko', 200.).lines), 2)
        desk.near = []
        desk.step(r, 'ko', 203.)
        self.assertEqual(len(Mock.seen), n)
        desk.step(r, 'ko', 206.)
        time.sleep(.3)
        desk.step(r, 'ko', 207.)
        for i in range(5):
            desk.step(r, 'ko', 208.+i)
        self.assertEqual(len(Mock.seen), n+1)               # one call, however long she stands there
        self.assertEqual(wire.LINE.unpack_from(buf, wire.AT_MORE+16)[0], k)
        # The night: once, for all of them.
        Mock.say = lambda body: '{}'
        buf[:wire.ASKS] = self.ask_block(k, 2, wire.SLEEPING)
        desk.step(None, 'ko', 300.)
        time.sleep(.2)
        for i in range(3):
            buf[:wire.ASKS] = self.ask_block(k, 3+i, wire.SLEEPING)
            desk.step(None, 'ko', 301.+i)
        self.assertEqual((len(Mock.seen), desk.gov.counts['night']), (n+2, 1))
        # Spent: he answers by himself, at once.
        desk.gov.hour = 1
        said = desk.step(ask(9, '거울을 보면 누가 보이세요?', minute=MIN+DAY), 'ko', 400.)
        self.assertEqual((said.source, len(Mock.seen)), (1, n+2))
        self.assertIn('소진', desk.command('/사용량', 'ko'))
        self.assertTrue(desk.command('1', 'ko').startswith(f'@k{k:05d} '))
        self.assertIn(f'k{k:05d}', desk.command('/마음', 'ko'))
        self.assertIsNone(desk.command('안녕', 'ko'))
        desk.close()

    def test_cache_marks(self):
        t = self.thinker()
        s = t.scene(4217, MIN, 'en', 'What did you think of the sea?')
        s['thought'] = True
        c = api.Chat(api.ANTHROPIC, 'claude-haiku-5-5', 'k', 5, 'anthropic')
        _, body = c.request(s)
        self.assertEqual([b['text'] for b in body['system']], [T.RULES, s['system'][len(T.RULES):]])
        self.assertTrue(all(b['cache_control'] == {'type': 'ephemeral'} for b in body['system']))
        self.assertEqual((body['output_config'], body['thinking']), ({'effort': 'low'}, {'type': 'disabled'}))
        _, body = api.Chat('http://127.0.0.1:1/v1/chat/completions', 'm', '', 5, 'local').request(s)
        self.assertEqual(body['messages'][0]['content'], s['system'])


if __name__ == '__main__':
    sys.argv = [sys.argv[0]]+[a for a in sys.argv[1:] if not a.endswith('.folk')]
    unittest.main()
