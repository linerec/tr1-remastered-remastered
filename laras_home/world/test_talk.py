"""An open talk from the game's word to the lines it shows: the block, the turns, what happens when nothing comes. No network."""
import json
import os
import threading
import time
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer
from types import SimpleNamespace

import citizens
import providers
import talkdesk as D
import thoughtdesk
from talkline import HttpLine, Lines
from townsfolk import guests, live

FOLK = citizens.folk_file(os.environ.get('TRR_CITY_FOLK'))
MIN = 5*1440+10*60


class Model:
    """Says what it is told to, a piece at a time."""
    def __init__(self):
        self.seen, self.answers, self.hold = [], [], None

    def __call__(self, scene):
        self.seen.append(scene['user'])
        if self.hold:
            self.hold.wait(5)
        a = self.answers.pop(0)
        if isinstance(a, Exception):
            raise a
        return [{'raw': a}]


FULL = """SAY warm look_round: 비가 올 것 같아서 서두르고 있었어요.
SAY dry: 우산은 늘 집에 있죠.
NEXT stay
LARA: 어디까지 가세요?
LARA: 저도 우산이 없어요.
LARA: 이 동네는 늘 이래요?
SILENT plain: 뭐, 그칠 때도 있고요.
BYE warm: 젖지 마세요.
FELT joy+1 told 1
KEEP: she asked about the rain"""


class Stream(BaseHTTPRequestHandler):
    """A server that writes as the two kinds of API do, or one that does not stream at all."""
    seen, plain = [], False

    def log_message(self, *a):
        pass

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        Stream.seen.append((self.path, body))
        anthropic = 'messages' in self.path
        pieces = ['SAY plain: 네, ', '그럼요.\n', 'LARA: 왜요?\n']
        if Stream.plain:
            text = ''.join(pieces)
            o = {'content': [{'type': 'text', 'text': text}], 'usage': {'input_tokens': 9, 'output_tokens': 4}} if anthropic else {'choices': [{'message': {'content': text}}], 'usage': {'prompt_tokens': 9, 'completion_tokens': 4}}
            return self.answer('application/json', json.dumps(o))
        if anthropic:
            rows = [{'type': 'message_start', 'message': {'usage': {'input_tokens': 10, 'cache_read_input_tokens': 90, 'output_tokens': 1}}}]
            rows += [{'type': 'content_block_delta', 'delta': {'type': 'text_delta', 'text': t}} for t in pieces]+[{'type': 'message_delta', 'usage': {'output_tokens': 7}}, {'type': 'message_stop'}]
        else:
            rows = [{'choices': [{'delta': {'content': t}}]} for t in pieces]+[{'choices': [], 'usage': {'prompt_tokens': 100, 'completion_tokens': 7}}]
        self.answer('text/event-stream', ''.join(f'event: x\ndata: {json.dumps(r)}\n\n' for r in rows)+('' if anthropic else 'data: [DONE]\n\n'))

    def answer(self, kind, text):
        self.send_response(200)
        self.send_header('Content-Type', kind)
        self.end_headers()
        self.wfile.write(text.encode())


class Http(unittest.TestCase):
    def test_streams(self):
        server = HTTPServer(('127.0.0.1', 0), Stream)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        for path in ('v1/chat/completions', 'v1/messages'):
            for Stream.plain in (False, True):
                Stream.seen.clear()
                chat = providers.provider_for('local', f'http://127.0.0.1:{server.server_port}/v1/chat/completions', 'claude-sonnet-5-6', 5)
                if 'messages' in path:
                    chat.kind, chat.key, chat.url = 'anthropic', 'k', chat.url._replace(path='/'+path)
                line, got = HttpLine(chat, 'RULES'), []
                self.assertEqual(line.say('one', got.append), 'SAY plain: 네, 그럼요.\nLARA: 왜요?\n')
                self.assertEqual(len(got), 1 if Stream.plain else 3)
                self.assertTrue(line.used and line.used[2] in (4, 7), line.used)
                line.say('two', got.append)
                sent = [m for m in Stream.seen[-1][1]['messages'] if m['role'] != 'system']
                self.assertEqual([m['role'] for m in sent], ['user', 'assistant', 'user'])      # the whole talk goes along


@unittest.skipUnless(FOLK, 'no kingsmere.folk')
class Open(unittest.TestCase):
    def setUp(self):
        self.model = Model()
        d = SimpleNamespace(provider=self.model, calls=0, limit=9, pending=None, executor=None, ai_lines=0)
        self.desk = thoughtdesk.Desk(FOLK, d, None, 'local')
        self.now = 100.
        self.buf = bytearray(D.SIZE)
        self.t = D.TalkDesk(self.desk, Lines(self.model), D.TalkWire(buf=self.buf), lambda: self.now)
        self.k = next(k for k in range(self.desk.city.folk.n) if self.desk.city.folk[k].get('job') and self.desk.city.folk.age(self.desk.city.folk[k]) > 40)
        self.desk.near = [self.k, self.k+1]

    def word(self, talk=7, turn=0, text='', flags=0, tags='', purpose='', table='', deed='', event='', on=True, heard=0):
        w = lambda s, n: s.encode('utf-16-le').ljust(n, b'\0')
        D.WORD.pack_into(self.buf, 0, D.MAGIC, talk, turn, self.k, flags | D.ON*on | D.KOREAN if talk else flags, heard, MIN, 0, tags.encode(), purpose.encode(), event.encode(), w(text, 512), w(table, 512), w(deed, 160), b'', b'')

    def out(self):
        h = D.LIVE.unpack_from(self.buf, D.AT_LIVE)
        text = lambda at, n: D.thoughtwire.text_of(bytes(self.buf[at:at+n]))
        return SimpleNamespace(able=h[2], talk=h[3], turn=h[4], state=h[5], next=h[6], beats=[text(D.AT_BEAT+384*i, 384) for i in range(h[7])], rows=[text(D.AT_ROW+160*i, 160) for i in range(h[8])],
                               goal=h[9], settled=h[10], silent=text(D.AT_BEAT+4*384, 384), bye=text(D.AT_BEAT+5*384, 384), how=[D.thoughtwire.SHOWN.unpack_from(self.buf, D.AT_HOW+28*i) for i in range(6)])

    def through(self):
        end = time.monotonic()+5
        self.t.step()
        while self.t.writing and time.monotonic() < end:
            time.sleep(.005)
            self.t.step()
        self.t.step()
        return self.out()

    def test_a_talk(self):
        self.t.step()
        self.assertEqual((self.out().able, self.out().state), (1, D.NOTHING))
        self.model.answers = [FULL]
        self.word(tags='walking wet', deed='a woman with a plait jumped off the quay')
        a = self.through()
        self.assertEqual((a.talk, a.turn, a.state, len(a.beats), len(a.rows)), (7, 0, D.WHOLE, 2, 3))
        self.assertEqual((a.silent, a.bye), ('뭐, 그칠 때도 있고요.', '젖지 마세요.'))
        self.assertTrue(a.how[0][2] != a.how[1][2])         # a look round, then only talking
        self.assertIn('She is dripping wet', self.model.seen[0])
        self.assertIn('jumped off the quay', self.model.seen[0])
        # Her words, the silence before them, and the talk goes on where it was; the sheet is not told twice.
        self.model.answers = ['SAY plain: 강 건너까지요.\nNEXT go\nLARA: 멀어요?\nBYE plain: 가 볼게요.\n']
        self.word(turn=1, text='어디까지 가세요?', flags=D.SILENT)
        a = self.through()
        self.assertEqual((a.turn, a.state, a.beats, a.next), (1, D.WHOLE, ['강 건너까지요.'], 1))
        new = self.model.seen[1].rpartition('THE GAME: ')[2]
        self.assertIn('She says: "어디까지 가세요?"', new)
        self.assertIn('뭐, 그칠 때도 있고요.', new)
        self.assertNotIn('SHEET', new)
        self.assertEqual(self.desk.store.of(self.k)['w'].get('own'), None)
        self.word(0)
        self.t.step()
        self.assertEqual((self.out().state, self.t.talk), (D.NOTHING, None))

    def test_nothing_comes(self):
        """The game answers by its table; the model hears of it, and on a new line of the whole talk."""
        self.model.answers = [FULL, OSError('gone')]
        self.word()
        self.through()
        self.word(turn=1, text='장사는 잘돼요?')
        self.assertEqual(self.through().state, D.FAILED)
        self.model.answers = ['SAY plain: 네, 그래서 큰일이죠.\nLARA: 왜요?\n']
        self.word(turn=2, text='정말요?', table='요즘은 영 안 돼요.', flags=D.INSTEAD)
        a = self.through()
        self.assertEqual((a.state, a.beats), (D.WHOLE, ['네, 그래서 큰일이죠.']))
        for part in ('SHEET', 'SO FAR', 'You said instead: "요즘은 영 안 돼요."', '장사는 잘돼요?'):
            self.assertIn(part, self.model.seen[-1])

    def test_an_answer_that_cannot_stand(self):
        self.model.answers = [FULL, 'SAY plain: 인터넷으로 스마트폰을 샀어요.\nLARA: 네?\n', 'SAY plain: 그런 건 몰라요.\nLARA: 네?\n']
        self.word()
        self.through()
        self.word(turn=1, text='뭐 샀어요?')
        a = self.through()
        self.assertEqual((a.beats, len(self.model.seen)), (['그런 건 몰라요.'], 3))

    def test_he_has_come_to_her(self):
        """No line of his is asked for; and whether she has granted it is the model's to say, once."""
        self.model.answers = ['LARA: 네, 그런데요?\nLARA: 사람 잘못 보셨어요.\nLARA: 누구시죠?\nBYE warm: 고맙습니다.\n']
        self.word(text='저, 라라 크로프트 씨 맞으시죠? 사인 하나만...', flags=D.FIRST, purpose='autograph')
        a = self.through()
        self.assertEqual((a.state, a.beats, len(a.rows), a.settled), (D.WHOLE, [], 3, 0))
        self.assertIn('Give no SAY', self.model.seen[0])
        self.model.answers = ['SAY warm: 와, 진짜 감사해요!\nLARA: 이름이 뭐예요?\nSETTLED yes\n', 'SAY warm: 평생 간직할게요.\nLARA: 네.\nSETTLED no\n']
        self.word(turn=1, text='좋아요, 어디에 해 드릴까요?')
        self.assertEqual(self.through().settled, 1)
        self.word(turn=2, text='아니에요.')
        self.assertEqual(self.through().settled, 1)

    def test_she_walks_off(self):
        """In the middle of it: nobody waits for that line, and the next one is served at once."""
        self.model.hold = threading.Event()
        self.model.answers = [FULL, 'SAY plain: 네?\nLARA: 안녕하세요.\n']
        self.word()
        self.t.step()
        self.assertTrue(self.t.writing)
        self.word(0)
        self.t.step()
        self.assertFalse(self.t.writing)
        self.k += 1
        self.word(talk=8)
        self.model.hold.set()
        time.sleep(.05)
        a = self.through()
        self.assertEqual((a.talk, a.beats), (8, ['네?']))
        self.assertEqual(self.desk.gov.flying, {})

    def test_she_leaves_him_standing(self):
        """She walks away while he is thinking: nothing more is written, it is remembered, and he comes back to it once."""
        st, k = self.desk.store, self.k
        self.model.hold = threading.Event()
        self.model.answers = [FULL, 'SAY dry: 이번에는 끝까지 들으실 건가요?\nLARA: 미안해요.\n', 'SAY plain: 네.\nLARA: 네.\n']
        liking = st.bond(k).liking
        self.word(turn=1, text='여기 비가 자주 와요?')
        self.t.step()
        self.assertTrue(self.t.writing)
        self.word(turn=1, flags=D.WALKED, on=False)
        self.t.step()
        self.assertFalse(self.t.writing)
        self.model.hold.set()
        time.sleep(.05)
        self.assertEqual([(m.kind, m.n) for m in st.of(k)['m'] if m.kind == 'walked_off'], [('walked_off', 1)])
        self.assertLess(st.bond(k).liking, liking)
        self.word(0)
        self.t.step()
        self.word(talk=8)
        self.through()
        self.assertIn('NOT FORGOTTEN: just now she walked off', self.model.seen[-1])
        self.word(0)
        self.t.step()
        self.word(talk=9)
        self.through()
        self.assertNotIn('NOT FORGOTTEN', self.model.seen[-1])

    def test_she_breaks_off(self):
        """Ended by her before he had answered: he knows, and thinks little of it. Twice over is twice."""
        st, k = self.desk.store, self.k
        for i in range(2):
            self.model.answers = [FULL]
            self.word(talk=20+i)
            self.through()
            self.word(talk=20+i, flags=D.BROKE, on=False, heard=1)
            self.t.step()
        self.assertEqual([(m.kind, m.n) for m in st.of(k)['m'] if m.kind in ('walked_off', 'broke_off')], [('broke_off', 2)])

    def test_a_guest_is_left_standing(self):
        self.k = D.ALIEN
        it = dict(event='blackcoat', deed='검은 옷의 남자')
        self.model.answers = ['SAY dry: 두 글자입니다.\nLARA: 네.\n', 'SAY dry: 또 가시게요?\nLARA: 아뇨.\n']
        self.word(turn=1, text='가로 3번은 뭔데요?', flags=D.GUEST, tags='a0 a1', **it)
        self.through()
        self.word(turn=1, flags=D.WALKED | D.GUEST, on=False, **it)
        self.t.step()
        self.word(0)
        self.t.step()
        self.desk.store.apart = json.loads(self.desk.store.pack())['apart']
        self.word(talk=9, turn=1, text='저기요.', flags=D.GUEST, **it)
        self.through()
        self.assertIn('NOT FORGOTTEN', self.model.seen[-1])

    def test_spent(self):
        self.desk.gov.hour = 1
        self.desk.gov.charge(5, 5)
        self.word()
        a = self.through()
        self.assertEqual((a.able, a.state, self.model.seen), (0, D.FAILED, []))

    def test_a_guest(self):
        """Somebody of an occasion, whom the book does not have: his own lines are what he knows, and he remembers the last talk."""
        self.k = D.ALIEN
        self.model.answers = ["SAY dry: 가로 3번은 '미행'입니다. 두 글자죠.\nLARA: 세로는요?\nBYE plain: 살펴 가십시오.\n"]
        it = dict(event='blackcoat', deed='검은 옷의 남자')
        self.word(turn=1, text='가로 3번은 뭔데요?', flags=D.TYPED | D.GUEST, tags='a0 a1', table='She: "뭘 읽고 계세요?" You: "십자말풀이요."', **it)
        a = self.through()
        self.assertEqual((a.state, len(a.beats), a.rows, a.bye), (D.WHOLE, 1, ['세로는요?'], '살펴 가십시오.'))
        for part in ('검은 옷의 남자', '거꾸로 든 거 맞습니다', 'You: "십자말풀이요."'):
            self.assertIn(part, self.model.seen[-1])
        self.assertNotIn('가족 회사', self.model.seen[-1])     # that row does not hold now
        self.word(0)
        self.t.step()
        self.model.answers = ['SAY dry: 또 뵙습니다.\nLARA: 네.\n']
        self.word(talk=9, turn=1, text='아직도 풀고 계세요?', flags=D.GUEST, **it)
        self.through()
        self.assertIn('LAST TIME you two said', self.model.seen[-1])

    def test_a_neighbour(self):
        """One of the people round the house: his life, his day and his quest's words are what he knows; the talk is his to open and stays with him."""
        import bridge
        import world
        d = world.Director(None, 9, 5, 'ko', False)
        card = bridge.QuestCard(7, 'hill', 'rumour', 'one', '산|언덕', ('산길 문은 제가 잠가 두었습니다.', '', ''))
        d.near = {}
        p = bridge.Person('winston', 5, 7, 900, 1, 0, 1000, 0, 4, 2, quests=(card,))
        d.frame(3, 90, 'ko', [p], 0.)
        d.provider, d.calls, d.limit = self.model, 0, 9
        self.desk.director, self.k = d, D.ALIEN
        it = dict(event='winston', deed='윈스턴', flags=D.GUEST | D.HOME)
        self.model.answers = ['SAY dry: 찻물이 막 끓었습니다, 아가씨.\nLARA: 우편물은요?\nBYE plain: 다녀오십시오.\n',
                              'SAY plain: 한 통도 없었습니다.\nLARA: 다행이네요.\nKEEP: she asked about the post\nTOLD: the kettle has a loose lid\n']
        self.word(turn=0, **it)
        a = self.through()
        self.assertEqual((a.state, a.beats, a.rows), (D.WHOLE, ['찻물이 막 끓었습니다, 아가씨.'], ['우편물은요?']))
        for part in ('윈스턴, 73', 'before the first trip to Peru', '산길 문은 제가 잠가 두었습니다.', '이디스 그레이엄 (Edith Graham, pilgrim)', 'Madam has come up to you.', '아가씨'):
            self.assertIn(part, self.model.seen[-1])
        self.word(turn=1, text='우편물 온 거 있어요?', **it)
        self.assertEqual(self.through().beats, ['한 통도 없었습니다.'])
        self.word(0)
        self.t.step()
        st = self.desk.store
        st.apart = json.loads(st.pack())['apart']           # as it comes back from the disk
        self.desk.mind.finished |= 1
        self.model.answers = ['SAY plain: 네, 아가씨.\nLARA: 차 한 잔 주세요.\n']
        self.word(talk=9, turn=0, **it)
        self.through()
        for part in ('LAST TIME you two said: You: "찻물이', 'she asked about the post', 'the kettle has a loose lid'):
            self.assertIn(part, self.model.seen[-1])
        self.assertNotIn('before the first trip', self.model.seen[-1])

    def test_all_the_neighbours(self):
        for npc in guests.AROUND:
            for lang in ('ko', 'en'):
                text = guests.Neighbour(self.desk.mind, npc, D.ALIEN, npc, lang, MIN).sheet()
                self.assertTrue(800 < len(text) < 4200, (npc, lang, len(text)))
                self.assertNotIn('estborough', text)
                self.assertNotIn('웨스트버러', text)

    def test_children(self):
        f = self.desk.city.folk
        k = next(k for k in range(f.n) if 7 < f.age(f[k]) < 12 and f[k]['sex'] == 'f')
        self.assertIn('"언니"', live.Talk(self.desk.mind, k, 'ko', MIN).sheet())


@unittest.skipUnless(FOLK, 'no kingsmere.folk')
class Guests(unittest.TestCase):
    def test_rows_are_the_games(self):
        q = guests.chats()['blackcoat']
        self.assertEqual((len(q['hello']), len(q['row']), len(q['bye'])), (2, 3, 1))
        self.assertEqual(q['row'][0][1], '')                # the scene stands among them, without an answer
        got = '\n'.join(guests.lines('blackcoat', 'en', {1}))
        self.assertIn('Upside down', got)
        self.assertNotIn('family firm', got)                # does not hold now: it must not get out
        self.assertIn('십자말풀이', '\n'.join(guests.lines('blackcoat', 'ko', {1})))
        for npc, q in guests.chats().items():
            self.assertTrue(all(len(r) == 4 for r in q['row']), npc)


if __name__ == '__main__':
    unittest.main()
