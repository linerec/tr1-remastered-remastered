"""Small paper town for exercising the actual talk and scene wires without a game, city file or network."""
import time
import unittest
from concurrent.futures import ThreadPoolExecutor
from types import SimpleNamespace

import talkdesk as D
import thoughtdesk
from talkline import Lines
from townsfolk import budget, live, thought, wills
from townsfolk.mind import Minds, State
from townsfolk.prepared import Prepared, Reply
from townsfolk.recall import Moment, Store
from townsfolk.relate import Ties
from townsfolk.spoilers import BEFORE

MINUTE = 11*60
PEOPLE = [
    ('Len Hatch', '렌 해치', 42, 'm', 'docker', 91, 'Direct, busy. You are splicing a frayed mooring rope at the quay.'),
    ('May Reed', '메이 리드', 31, 'f', 'nurse', 84, 'Practical, gentle. You have just come off nights and carry a clean bandage.'),
    ('Kit Bell', '킷 벨', 9, 'f', 'schoolgirl', 42, 'Curious. You and your grandad are counting the skips of a flat shell. You have another in your pocket.'),
    ('Gil Bell', '길 벨', 76, 'm', 'retired sailor', 61, "Dry, proud. You are with your granddaughter Kit. Nell's cafe is just here. You are getting a tea."),
    ('Dot Pike', '닷 파이크', 27, 'f', 'busker', 48, 'Playful. You play the fiddle on the quay. A string keeps slipping out of tune.'),
    ('Ed Fry', '에드 프라이', 23, 'm', 'postman and fan', 74, 'Shy but eager. You recognise Lara and have a camera. Your friend Jo is just here.'),
]


class Folk:
    n, places, calls = len(PEOPLE), [], [('', '라라 씨')]

    def __init__(self):
        self.rows = []
        for k, (name, ko, age, sex, work, courage, temper) in enumerate(PEOPLE):
            kin = [('grandfather', 3)] if k == 2 else [('granddaughter', 2)] if k == 3 else []
            self.rows.append(dict(k=k, sex=sex, age=age, work=work, temper=temper, vo=(2 if age < 16 else 0, 0),
                                  kin=kin, tie=[], know=[], tr=[30, courage]+[55]*8))

    def __getitem__(self, k):
        return self.rows[k]

    def full(self, k, lang):
        return PEOPLE[k][int(lang == 'ko')]

    def bare(self, k):
        return (*PEOPLE[k][0].split(), *PEOPLE[k][1].split())

    def age(self, p, day=0):
        return p['age']

    def rel(self, p, k):
        return next((r for r, ref in p['kin'] if k == ref), '')

    def work(self, p, lang):
        return p['work']

    def line(self, p, sec, lang):
        return [p['temper']]

    def cares(self, *args, **kw):
        return []

    knows = cares


class Paper(thought.Thinker):
    """Supply the six records and one minute. Keep Thinker.check, mended, shape, framed and done."""
    def __init__(self, store, gov):
        self.folk, self.store, self.gov = Folk(), store, gov
        self.city = SimpleNamespace(folk=self.folk, last={}, find=lambda *a: None, base=lambda p: 48,
                                    position=lambda *a: (None, None, None, False), when=lambda m: (87, 11, 87))
        self.minds = Minds(self.city, store)
        for k in range(self.folk.n):
            self.minds.feed(k, MINUTE, State((0,)*8, (0,)*8))
        self.prepared = SimpleNamespace(city=self.city, folk=self.folk, store=store, minds=self.minds, voice=SimpleNamespace(),
                                        bare=Prepared.bare, going=lambda *a: {'left': False}, knows_her=lambda p: 3 if p['k'] == 5 else 1,
                                        care=lambda *a: None)
        self.ties = Ties(self.prepared)
        self.finished, self.her, self.log, self.effects, self.briefs = BEFORE, {}, [], [], {}

    def front(self, p, d, lang, tier, minute):
        name, ko = PEOPLE[p['k']][:2]
        return thought.RULES+f"\nYou are {name}, {p['age']}, {p['work']}. {p['temper']}\nSPEAK Korean. 한글 이름: {name}={ko}."

    def new(self, p, minute, lang, text, *args, **kw):
        return 'NOW 11:00 on the quay. LARA '+self.lara(p, minute)+'.\nShe says: '+text

    def topic(self, p, minute, text):
        return 'other'

    def alone(self, *args):
        return Reply('', id='c:other')


class Desk(thoughtdesk.Desk):
    def __init__(self, provider, kind):
        self.director = SimpleNamespace(provider=provider, calls=0, limit=14, pending=None, executor=ThreadPoolExecutor(1), ai_lines=0)
        self.store = Store()
        self.gov = budget.Governor(self.store, kind, getattr(provider, 'model', ''))
        self.mind = Paper(self.store, self.gov)
        self.city, self.flags, self.near = self.mind.city, 0, list(range(len(PEOPLE)))
        self.pending = self.wire = None


class Stub:
    def __init__(self):
        self.seen, self.answers = [], []

    def __call__(self, request):
        self.seen.append(request)
        return [{'raw': self.answers.pop(0)}]


class Bench:
    def __init__(self, provider=None, kind='local', model='', desk_type=D.TalkDesk):
        self.provider = provider or Stub()
        self.d = Desk(self.provider, kind)
        self.buf = bytearray(D.SIZE)
        self.t = desk_type(self.d, Lines(self.provider, model), D.TalkWire(buf=self.buf))

    def close(self):
        self.t.close()
        self.d.director.executor.shutdown()
        self.d.close()

    def say(self, k, no, turn, text, can='', did='', flags=0, event='', deed='', tags=''):
        wide = D.thoughtwire.wide
        D.WORD.pack_into(self.buf, 0, D.MAGIC, no, turn, k, D.ON | flags, 0, MINUTE, 0, tags.encode(), b'', event.encode(),
                         wide(text, 512), b'', wide(deed, 160), can.encode(), did.encode())
        self.t.step()
        limit = time.monotonic()+65
        while self.t.writing:
            if time.monotonic() > limit:
                raise TimeoutError('talk')
            time.sleep(.002)
            self.t.step()
        h = D.LIVE.unpack_from(self.buf, D.AT_LIVE)
        lines = [D.thoughtwire.text_of(bytes(self.buf[D.AT_BEAT+i*384:D.AT_BEAT+(i+1)*384])) for i in range(h[7])]
        actions = [unpack(D.CHOSEN.unpack_from(self.buf, D.AT_WILL+i*D.CHOSEN.size)) for i in range(2)]
        return h[5], lines, [w for w in actions if w.name]

    def scene(self, serial, event, cast, flags=0):
        D.SCENE.pack_into(self.buf, D.AT_SCENE, D.MAGIC, serial, MINUTE, 0, flags, b'', D.thoughtwire.wide(event, 320))
        for i in range(4):
            k, role, can = cast[i] if i < len(cast) else (D.thoughtwire.NOBODY, '', '')
            D.ACTOR.pack_into(self.buf, D.AT_CAST+i*D.ACTOR.size, k, 3.+i, role.encode(), can.encode())
        self.t.step()
        if self.d.pending:
            self.d.pending[0].exception(timeout=65)
            self.d.landed('ko' if flags & D.KOREAN else 'en')
        self.t.step()
        magic, number, state, _ = D.ANSWERED.unpack_from(self.buf, D.AT_ANSWERED)
        assert (magic, number) == (D.MAGIC, serial)
        out = {}
        for i in range(4):
            k, w, how, line = D.DOES.unpack_from(self.buf, D.AT_DOES+i*D.DOES.size)
            if k != D.thoughtwire.NOBODY:
                assert k == cast[i][0]
                shown = D.thoughtwire.SHOWN.unpack(how)
                assert shown[:2] == (serial, k)
                out[k] = unpack(D.CHOSEN.unpack(w)), D.thoughtwire.TONES[shown[10]], D.thoughtwire.text_of(line)
        return state, out


def unpack(row):
    return wills.Chosen(D.narrow(row[0]), D.narrow(row[1]), row[2])


class WillTest(unittest.TestCase):
    def setUp(self):
        self.b = Bench()
        self.addCleanup(self.b.close)
        self.model = self.b.provider

    def test_book(self):
        self.assertGreaterEqual(len(wills.BOOK), 83)
        for w in wills.BOOK.values():
            self.assertNotIn('{to}', w.line('Jo'))
        all_talk = ';'.join(name+('=Jo' if '{to}' in w.what else '') for name, w in wills.BOOK.items() if 'talk' in w.when)
        can = wills.offers('made_up;ring_for_help;call_friend;show_spot='+'가'*16+';'+all_talk)
        self.assertEqual(len(can), 12)
        self.assertNotIn('fetch_ice', can)
        self.assertIn('Jo', wills.menu(can))

    def test_stream(self):
        t = live.Talk(self.b.d.mind, 0, 'en', MINUTE)
        can = 'work_on;call_friend=Jo|Sue;walk_with'
        self.assertIn('YOU COULD', t.open(can=can))
        self.assertNotIn('YOU COULD', t.turn('Anyone here?', can=can))
        first = 'SAY plain: Just a moment.\nSAY merry: Over here!\nDO call_friend: J'
        self.assertEqual([x for x, _ in t.feed(first)], ['say'])
        rest = 'o\nSAY warm: Mind the rope.\nDO work_on:\nSAY plain: Off now.\nDO walk_with:\n'
        t.feed(first+rest, True)
        self.assertEqual(t.will, [('call_friend', 'Jo', 1), ('work_on', '', 2)])
        self.assertIn('nothing here', t.turn('Again?', can=''))
        self.assertEqual(t.will, [])
        t.reopen()
        self.assertIn('YOU COULD', t.turn('Hello?'))

    def test_wrong(self):
        t = live.Talk(self.b.d.mind, 0, 'en', MINUTE)
        t.turn('Who?', can='call_friend=Jo;walk_with')
        t.feed('DO walk_with:\nSAY dry: Why?\nDO call_friend: Sue\nSAY plain: Wait.\nDO invented:\n'
               'SAY low: Mr Quibble left in 2026.\nDO walk_with:\nNEXT stay\nDO call_friend: Jo', True)
        self.assertEqual((len(t.beats), t.will), (2, []))
        self.assertTrue(t.refused)

    def test_return(self):
        self.model.answers = ['SAY dry: Sugar?\nSAY warm: I’ll get it.\nDO fetch_tea: Nell’s', 'SAY warm: Mind the cup.', 'SAY dry: Still hot?']
        can = 'fetch_tea=Nell’s|Quay Cafe'
        state, _, actions = self.b.say(3, 1, 1, 'Could you fetch some tea?', can)
        self.assertEqual((state, actions), (D.WHOLE, [('fetch_tea', 'Nell’s', 1)]))
        st = self.b.d.store
        self.assertFalse(st.together(3, MINUTE, [50]*10))
        state, _, actions = self.b.say(3, 1, 2, '', '', 'fetch_tea done')
        self.assertEqual((state, actions), (D.WHOLE, []))
        self.assertIn('THE GAME: You have come back with the tea', self.model.seen[1]['user'])
        m, = [m for m in st.of(3)['m'] if m.kind == 'did']
        self.assertEqual(Moment.read(m.row()).c, 'bought her a tea at Nell’s')
        self.b.say(3, 2, 1, 'Hello.')
        self.assertIn('you bought her a tea at Nell’s', self.model.seen[2]['user'])

    def test_refusal(self):
        self.model.answers = ['SAY plain: 싫어. 여기 있을래.\nNEXT along', 'SAY dry: 그럼 서 있어요.']
        self.assertEqual(self.b.say(2, 1, 1, '같이 갈래?', 'walk_with;copy_her', flags=D.KOREAN), (D.WHOLE, ['싫어. 여기 있을래.'], []))
        self.assertNotIn('walk_with', self.model.seen[0]['user'])
        self.assertEqual(self.b.t.talk.next, 'stay')
        self.b.say(0, 2, 1, '전 서 있을게요.', did='sit_with_her refused', flags=D.KOREAN)
        self.assertIn('She refused', self.model.seen[1]['user'])
        self.assertFalse(self.b.d.store.together(0, MINUTE, [50]*10))

    def test_guests(self):
        self.model.answers = ['SAY dry: Watch.\nDO act_it_out:', 'SAY warm: 차를 가져오겠습니다.\nDO fetch_tea: 부엌', 'SAY warm: 여기 있습니다.']
        _, _, act = self.b.say(D.ALIEN, 1, 1, 'How?', 'act_it_out;walk_with', flags=D.GUEST, event='blackcoat')
        self.assertEqual(act, [('act_it_out', '', 0)])
        self.assertNotIn('walk_with', self.model.seen[0]['user'])
        home = dict(flags=D.KOREAN | D.GUEST | D.HOME, event='winston', deed='윈스턴')
        self.assertEqual(self.b.say(D.ALIEN, 2, 1, '차 좀 부탁해요.', 'fetch_tea=부엌', **home)[2], [('fetch_tea', '부엌', 0)])
        self.b.say(D.ALIEN, 2, 2, '', did='fetch_tea done', **home)
        self.b.t.finish()
        self.assertIn('부엌', self.b.d.store.apart['winston']['did'][0])

    def test_cast(self):
        cast = [(0, 'helper', 'hold_them_back'), (1, 'helper', 'tend_him'), (3, 'teller', 'note_the_number'), (2, 'child', 'hide_from_it')]
        rows = [('hold_them_back', 'Room, please.', '비켜 주세요.'), ('tend_him', 'Let me through.', '제가 볼게요.'),
                ('note_the_number', 'Got the number.', '번호 적었어요.'), ('hide_from_it', 'Grandad!', '할아버지!')]
        for n in range(1, 5):
            ko = n % 2
            self.model.answers.append('\n'.join(f'{PEOPLE[k][0]} DO {r[0]}: [curt] {r[1+ko]}' for (k, _, _), r in zip(cast[:n], rows)))
            state, got = self.b.scene(n, 'A cart overturned. An adult fell.', cast[:n], ko)
            self.assertEqual((state, len(got), len(self.model.seen)), (D.WHOLE, n, n))
            for (k, _, name), r in zip(cast[:n], rows):
                self.assertEqual(got[k], ((name, '', 0), 'curt', r[1+ko]))
        self.assertIn('grandfather', self.model.seen[-1]['user'])
        self.assertFalse(self.b.d.gov.flying)
        self.assertGreater(self.b.d.gov.sent, 0)

    def test_scene_limits(self):
        cast = [(0, 'helper', 'lend_a_hand=Jo'), (3, 'teller', 'note_the_number'), (2, 'child', 'hide_from_it')]
        self.model.answers = ['Nobody DO hide_from_it: [plain] Wait.\nLen Hatch DO lend_a_hand John: [warm] Fine.\n'
                              'Gil Bell DO note_the_number: [plain] It was 2067.\nKit Bell DO hide_from_it: [nervous]']
        state, got = self.b.scene(1, 'A cart overturned.', cast)
        self.assertEqual((state, list(got)), (D.WHOLE, [3, 2]))  # Gil's words are refused (the year), what he does stands
        self.b.d.gov.hour = 10000
        self.b.d.gov.charge(8200, 0)
        self.assertEqual(self.b.scene(2, 'A cart overturned.', cast), (D.FAILED, {}))
        self.assertEqual(len(self.model.seen), 1)


class TemperTest(unittest.TestCase):
    def test_temper_and_fondness(self):
        names = wills.QUARREL | wills.FOND
        self.assertTrue(names <= wills.BOOK.keys())
        self.assertEqual(len(wills.BOOK), 96)
        self.assertEqual(list(wills.BOOK)[82], 'shout_to_a_friend')
        for name in names:
            self.assertEqual(wills.BOOK[name].who, ('adult', 'old'))
        b = Bench()
        self.addCleanup(b.close)
        with self.subTest('adult talk'):
            can = 'turn_and_go;shove_her;hug_her'
            b.provider.answers = ['SAY cross: That’s enough.\nDO turn_and_go:\nSAY plain: Tea?\nNEXT stay',
                                  'SAY warm: 안아 드려도 돼요?\nDO hug_her:', 'SAY plain: 네, 알겠어요.\nDO hug_her:']
            self.assertEqual(b.say(0, 1, 1, 'You idiot!', can), (D.WHOLE, ['That’s enough.'], [('turn_and_go', '', 0)]))
            self.assertEqual(b.t.talk.next, 'go')
            self.assertNotIn('hug_her', b.t.talk.can)
            self.assertEqual(b.say(1, 2, 1, '안아 주실래요?', can, flags=D.KOREAN)[2], [('hug_her', '', 0)])
            self.assertFalse(b.say(1, 2, 2, '아니요, 됐어요.', can, 'hug_her refused', D.KOREAN)[2])
            self.assertFalse(b.d.store.together(1, MINUTE, [50]*10))
            b.d.mind.folk[5]['age'] = 17
            young = live.Talk(b.d.mind, 5, 'en', MINUTE)
            young.turn('Hi.', can=';'.join(names))
            self.assertFalse(young.can)


if __name__ == '__main__':
    unittest.main()
