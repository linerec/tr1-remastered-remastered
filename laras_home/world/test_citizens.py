"""The people of Kingsmere: prompts, checks, built-in answers, memory and the wire. No live services.

python -B -I test_citizens.py [kingsmere.folk]    (or TRR_CITY_FOLK; skipped without the file)
"""
import json
import re
import sys
import tempfile
import threading
import unittest
from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bridge
import citizens
import providers as api

FOLK = citizens.folk_file(next((a for a in sys.argv[1:] if a.endswith('.folk')), None))
MIN = 14*60


class Mock(BaseHTTPRequestHandler):
    """A model on this computer that says what it is told to say, and keeps what it was sent."""
    say, seen = 'I could not tell you.', []

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        Mock.seen.append(body)
        raw = json.dumps({'choices': [{'message': {'content': json.dumps({'line': Mock.say}, ensure_ascii=False)}}]}).encode()
        self.send_response(200)
        self.send_header('Content-Length', str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def log_message(self, *a):
        pass


@unittest.skipUnless(FOLK, 'no kingsmere.folk')
class Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from townsfolk import city
        cls.module, cls.city = city, city.City(FOLK)
        cls.folk = cls.city.folk

    def setUp(self):
        self.city.memory = self.module.Memory()
        self.city.last.clear()
        Mock.seen.clear()

    def person(self, test):
        return next(k for k in range(self.folk.n) if test(self.folk[k]))

    def test_everybody_answers(self):
        for lang, ask in (('ko', ('성함이 어떻게 되세요?', '무슨 일 하세요?', '어디 사세요?', '가족은요?', '무슨 걱정 있어요?', '왜요?', '들은 얘기 있어요?', '누가 그래요?', '지금 뭐 하세요?', '대성당이 어디예요?')),
                          ('en', ('What is your name?', 'What do you do?', 'Where do you live?', 'Any family?', 'Is something the matter?', 'Why?', 'Heard any gossip?', 'Who told you?', 'What are you doing?', 'Where is the Minster?'))):
            for k in range(0, self.folk.n, 97):
                for q in ask:
                    text = self.city.answer(k, MIN, lang, q)
                    self.assertTrue(text and text.isprintable(), (k, q))
                    self.assertLessEqual(len(text), self.module.MOST)
                    self.assertIsNone(re.search(r'[{}\[\]]', text), (k, q, text))
                    self.assertEqual(bool(re.search('[가-힣]', text)), lang == 'ko', (k, q, text))

    def test_facts(self):
        k = self.person(lambda p: p.get('job') and p['job'][0] == 'infirmary' and self.folk.age(p) > 30)
        p = self.folk[k]
        self.assertIn(self.folk.full(k, 'en'), self.city.answer(k, MIN, 'en', 'What is your name?'))
        self.assertIn(str(self.folk.age(p)), self.city.answer(k, MIN, 'en', 'How old are you?'))
        self.assertIn('Infirmary', self.city.answer(k, MIN, 'en', 'What do you do for a living?'))
        self.assertIn(p['gk'], self.city.answer(k, MIN, 'ko', '이름이 뭐예요?'))

    def test_what_the_minds_read(self):
        """The names and shapes the gauges and the thoughts are written against: hours, pay, limits, company, levers."""
        from townsfolk import matters as M, words as W
        limits = {'chest', 'heart', 'back', 'ears', 'eyes', 'nerves', 'knees', 'expecting', 'frail', 'small'}
        kinds, open_ = set(M.LINE) | {'own'}, 0
        for k in range(0, self.folk.n, 23):
            p = self.folk[k]
            self.assertEqual(len(p['life']), 8)
            for wake, sleep, meals in p['life']:
                self.assertTrue(240 <= wake <= 1680 and 240 <= sleep <= 1680 and wake != sleep)
                for minute, what, place in meals:
                    self.assertIn(what, (0, 1, 2))
                    self.assertLess(place, len(self.folk.places))
                    self.assertFalse(sleep <= minute < wake if sleep < wake else minute < wake or minute >= sleep)
            self.assertIn(p['pay'][0], ('none', 'week', 'month', 'fortnight', 'pension', 'pocket'))
            self.assertTrue(set(p['lim']) <= limits and all(0 <= q <= 3 for q in p['strain']))
            for day, minute in ((1, 13*60), (5, 20*60)):
                for who, how in self.folk.company(p, day, minute):
                    self.assertTrue(who != k and 0 <= who < self.folk.n and isinstance(how, str))
            for lang in ('en', 'ko'):
                for q in self.folk.levers(p, lang):
                    self.assertIn(q['key'], kinds)
                    self.assertIn(q['verb'], W.VERBS)
                    self.assertTrue(q['does'] and q['after'] and '{' not in q['does']+q['after'])
                    self.assertTrue(set(q['feels']) <= set(W.FEELS+('trust',)))
                    self.assertGreater(q['until'], 87)
                    open_ += 1
        self.assertGreater(open_, 200)
        far = [q for k in range(0, self.folk.n, 23) for q in self.folk.levers(self.folk[k], 'en', 364)]
        self.assertTrue(all(q['until'] > 364 for q in far))            # nothing to be done about it when it is over

    def test_ten_in_a_row(self):
        for lang, q in (('en', 'Hello'), ('ko', '지금 뭐 하세요?'), ('en', 'What do you do?'), ('ko', '무슨 걱정 있어요?')):
            said = [self.city.answer(k, MIN, lang, q) for k in range(300, 310)]
            self.assertGreaterEqual(len(set(said)), 7, said)

    def test_secrets_are_earned(self):
        k = self.person(lambda p: any('trust' in c and 'close' not in c for c in self.folk.cares(p, 'en', 87)[:1]) and self.folk.age(p) > 20)
        secret = self.folk.cares(self.folk[k], 'en', 87)[0]['trust']
        said = [self.city.answer(k, MIN, 'en', q) for q in ('What is worrying you?', 'Why?', 'Go on', 'Tell me more', 'Go on', 'Tell me more')]
        self.assertFalse(any(secret in s for s in said), said)
        self.city.memory.rows[k]['trust'] = 90
        self.city.last.clear()
        said = [self.city.answer(k, MIN, 'en', q) for q in ('What is worrying you?', 'Why?', 'Go on', 'Tell me more', 'Go on', 'Tell me more')]
        self.assertTrue(any(secret[1:] in s for s in said), (secret, said))

    def test_prompt(self):
        sizes = []
        for k in range(0, self.folk.n, 61):
            a = self.city.scene(k, MIN, 'ko', '무슨 걱정 있어요?', 'rain')
            b = self.city.scene(k, MIN+7, 'ko', '왜요?')
            (sa, ua), (sb, ub) = self.city.prompt(a), self.city.prompt(b)
            self.assertEqual(sa, sb)                        # the long part is the same, so it can be cached
            self.assertTrue(sa.startswith(self.module.RULES))
            wide = sum(ord(c) > 0x2e80 for c in sa+ua)
            sizes.append((len(sa+ua)-wide)/4.1+wide*.9)
            self.assertNotIn('own_', sa)
            self.assertIn('Korean', ua)
        sizes.sort()
        self.assertLess(sizes[len(sizes)//2], 1200)
        self.assertLess(sizes[-1], 1650)

    def test_check(self):
        k = self.person(lambda p: p.get('job') and self.folk.age(p) == 44)
        s = self.city.scene(k, MIN, 'en', 'How old are you?')
        self.assertEqual(self.city.check(s, "I'm 44, and I've had better offers."), '')
        for bad in ("I'm 45.", 'I saw it on my smartphone.', '저는 마흔넷이에요.', 'Mr Zebedee told me in 1823.', "I've lent him £98,765.", '*sighs* Hello.', '', 'x'*400):
            self.assertTrue(self.city.check(s, bad), bad)
        ko = self.city.scene(k, MIN, 'ko', '안녕하세요')
        self.assertEqual(self.city.check(ko, '안녕하세요. 막 나가던 참이에요.'), '')
        self.assertTrue(self.city.check(ko, 'Hello there.'))

    def test_memory(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)/'talks.json'
            m = self.city.memory = self.module.Memory(path)
            k = 1234
            self.assertIsNone(m.get(k, MIN))
            self.city.answer(k, MIN, 'en', 'What is worrying you?')
            self.city.answer(k, MIN+1, 'en', 'Why?')
            self.assertEqual(m.get(k, MIN+2)['n'], 1)       # one talk, two questions
            self.city.answer(k, MIN+300, 'en', 'Where do you live?')
            self.assertEqual(m.get(k, MIN+301)['n'], 2)
            again = self.module.Memory(path)
            self.assertEqual(again.get(k, MIN+302)['topics'][-1][0], 'home')
            self.assertNotIn('worrying', path.read_text(encoding='utf8'))       # never her words
            self.assertTrue(again.get(k, MIN+9*1440)['faded'])
            self.assertEqual(len(m.turns(k, MIN+302)), 3)
            self.assertEqual(m.turns(k, MIN+3*1440), [])
            for i in range(400):
                m.talked(i, MIN+400+i, 'work', 40)
            self.assertLessEqual(len(m.rows), m.PEOPLE)

    def test_news_goes_along_ties(self):
        told = 0
        for k in range(0, 3000, 7):
            p = self.folk[k]
            friend = next((t[1] for t in p['tie'] if t[3] > 60), None)
            if friend is None:
                continue
            self.city.memory = self.module.Memory()
            self.city.answer(friend, MIN, 'en', 'Where do you live?')
            self.assertEqual(self.city.wind(p, MIN+10, 'en'), '')
            text = self.city.wind(p, MIN+600, 'en')
            told += bool(text)
            if text:
                self.assertIn(self.folk.called(p, friend, 'en'), text)
        self.assertGreater(told, 40)

    def test_two_overheard(self):
        n = 0
        for k in range(0, self.folk.n, 173):
            p = self.folk[k]
            for t in p['tie'][:1]:
                for lang in ('en', 'ko'):
                    rows = self.city.pair(k, t[1], MIN, lang)
                    self.assertGreaterEqual(len(rows), 2)
                    self.assertTrue(all(w in (k, t[1]) and s and not re.search(r'[{}\[\]]', s) for w, s in rows), rows)
                    n += 1
        self.assertGreater(n, 60)

    def desk(self, provider=None, limit=9):
        d = SimpleNamespace(provider=provider, calls=0, limit=limit, pending=None, executor=ThreadPoolExecutor(1))
        self.addCleanup(d.executor.shutdown)
        desk = citizens.Desk(FOLK, d)
        desk.city = self.city
        return desk, d

    def through(self, desk, r, lang):
        import time
        end = time.monotonic()+9
        while time.monotonic() < end:
            a = desk.step(r, lang, 0)
            if a:
                return a
            time.sleep(.01)

    def test_with_the_mock_server(self):
        server = HTTPServer(('127.0.0.1', 0), Mock)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        chat = api.Resilient(api.provider_for('local', f'http://127.0.0.1:{server.server_port}/v1/chat/completions', 'mock', 5))
        desk, d = self.desk(chat, 2)
        k = self.person(lambda p: p.get('job') and self.folk.age(p) > 40)
        Mock.say = '비 오기 전에 들어가려던 참이에요. 뭘 도와 드릴까요?'
        a = self.through(desk, citizens.Request(1, k, MIN, text='바쁘세요?', flags=5), 'ko')
        self.assertEqual((a.source, a.lines), (2, ((k, Mock.say),)))
        sent = Mock.seen[-1]['messages']
        self.assertEqual(sent[0]['role'], 'system')
        self.assertIn(self.folk.full(k, 'en'), sent[0]['content'])
        self.assertIn('바쁘세요?', sent[1]['content'])
        self.assertIn('rain', sent[1]['content'])
        self.assertIsNone(desk.step(citizens.Request(1, k, MIN, text='바쁘세요?'), 'ko', 0))   # said once
        Mock.say = 'As an AI language model I have no name.'
        a = self.through(desk, citizens.Request(2, k, MIN+1, text='What is your name?'), 'en')
        self.assertEqual(a.source, 1)                       # refused, and the built-in answer instead
        self.assertIn(self.folk.full(k, 'en'), a.lines[0][1])
        self.assertIn('said so far', Mock.seen[-1]['messages'][1]['content'])
        a = desk.step(citizens.Request(3, k, MIN+2, text='How old are you?'), 'en', 0)
        self.assertEqual((a.source, len(Mock.seen)), (1, 2))        # over the limit: no more requests

    def test_wire(self):
        data = bytearray(bridge.SIZE)
        bridge.CITIZEN.pack_into(data, bridge.CITY, 7, 4217, 900, 12, 0xffffffff, 5, '어디 가세요?'.encode('utf-16-le'))
        r = bridge.read_citizen(data)
        self.assertEqual((r.serial, r.citizen, r.minute, r.place, r.text, r.weather), (7, 4217, 900, 12, '어디 가세요?', 'rain'))
        self.assertIsNone(bridge.read_citizen(bytes(bridge.SIZE)))
        desk, _ = self.desk()
        for lang in ('ko', 'en'):
            r = r._replace(serial=r.serial+1)
            a = desk.step(r, lang, 0)
            raw = bridge.pack_answer(a)
            self.assertEqual(len(raw), bridge.SIZE-bridge.REPLY-4)
            serial, who, source, trust, name = bridge.ANSWER.unpack_from(raw)
            self.assertEqual((serial, who, source), (r.serial, 4217, 1))
            self.assertEqual(name.decode('utf-16-le').partition('\0')[0], self.folk.full(4217, lang))
        long = a._replace(lines=((4217, 'A sentence of some length that says nothing. '*8),))
        rows = [bridge.SAID.unpack_from(bridge.pack_answer(long), bridge.ANSWER.size+i*bridge.SAID.size) for i in range(4)]
        self.assertEqual([w for w, _ in rows[:2]], [4217, 4217])
        self.assertTrue(rows[0][1].decode('utf-16-le').partition('\0')[0].endswith('.'))
        two = desk.step(r._replace(serial=99, partner=self.folk[4217]['tie'][0][1], flags=2, text=''), 'ko', 0)
        self.assertGreaterEqual(len(two.lines), 2)


if __name__ == '__main__':
    sys.argv = [sys.argv[0]]+[a for a in sys.argv[1:] if not a.endswith('.folk')]
    unittest.main()
