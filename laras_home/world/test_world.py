"""Run with python -B -I laras_home/world/test_world.py. No game or external API needed."""
import json
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import sys
import threading
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import world
from bridge import BOOKS, SOCIAL, CHAT, QUESTION, read_question, Social, decode, HEADER, SAMPLE, PLAN, MAGIC, OFFSET, SIZE, Person, Memory
import residents as r

PORTER = Person('porter', 25, 103, 1024, 0, 0, 100, 0, 0, 1)
SCHEDULE = [dict(activity='observe', mood='calm', minutes=5, line='Mind the gate.'),
            dict(activity='rest', mood='tired', minutes=20, line='Time for tea.')]
RAW = json.dumps({'schedule': SCHEDULE})


class WorldTest(unittest.TestCase):
    def test_profiles(self):
        r.check_cast()
        self.assertEqual(len(r.CAST), 168)
        self.assertEqual(len(set(c['name'] for c in r.CAST.values())), 168)
        self.assertTrue(all('wb_pedestrian_%03d' % i in r.CAST for i in range(46, 155)))
        self.assertEqual(set(r.CAST), set(r.PERIOD))
        for person, slots in r.PERIOD.items():
            self.assertIn(person, r.CAST)
            self.assertEqual(len(slots), 4)
            for lang in ('en', 'ko'):
                for s in slots:
                    self.assertTrue(0 < len(s[lang]) <= 92, (person, s))
                    self.assertTrue(s[lang].isprintable())
                    self.assertFalse(r.MODERN.search(s[lang]), (person, s))

    def test_known_facts_and_data_scope(self):
        a = r.Resident(language='ko')
        a.update(PORTER, 480)
        self.assertIn('5분', a.slots[0]['line'])
        self.assertNotIn('Peru', json.dumps(a.describe(PORTER, 480)))
        self.assertIn('Peru', a.describe(PORTER._replace(id='winston'), 480)['knows'])
        self.assertNotIn('Peru', r.SYSTEM)
        self.assertEqual([r.daypart(h*60) for h in (0, 5, 11, 12, 16, 17, 20, 21, 24)], [3,0,0,1,1,2,2,3,3])

    def test_packet(self):
        data = bytearray(SIZE)
        HEADER.pack_into(data, 0, MAGIC, 1, 425, 123, 77, 1, b'ko')
        SAMPLE.pack_into(data, HEADER.size, b'porter', *PORTER[1:16], *((0,0,b'')*4))
        self.assertEqual(decode(data), (123, 77, 'ko', [PORTER]))
        self.assertEqual(OFFSET, 2720)
        d = world.Director()
        records = d.frame(*decode(data), 0)
        plan = PLAN.unpack(records[0])
        self.assertEqual(plan[1:4], (25, 123, 0))
        self.assertEqual(plan[6], r.CAST['porter']['aggression'])
        self.assertEqual(plan[-1].rstrip(b'\0').decode(), r.PERIOD['porter'][0]['ko'])
        self.assertIsNone(d.frame(*decode(data), 60))
        self.assertEqual(d.frame(123, 78, 'ko', [PORTER._replace(id='unknown')], 61), [])

    def test_personal_memory(self):
        a = r.Resident()
        a.update(PORTER, 480)
        hit = PORTER._replace(event=2, revision=1)
        a.update(hit, 481)
        a.update(hit, 482)
        self.assertEqual((a.trust, a.memory), (15, ['hit']))
        a.update(hit._replace(event=1, revision=2), 483)
        self.assertEqual(a.slots[0]['mood'], 'wary')
        self.assertEqual(a.trust, 18)
        a.update(hit._replace(event=1, revision=2), 560)
        self.assertEqual(a.event, 'arrival')
        self.assertEqual(a.trust, 18)

    def test_schedule(self):
        a = r.Resident()
        a.update(PORTER, 480)
        a.assign(SCHEDULE.copy(), 480)
        a.update(PORTER, 484)
        self.assertEqual(a.slots[0]['activity'], 'observe')
        a.update(PORTER, 485)
        self.assertEqual(a.slots[0]['activity'], 'rest')
        a.update(PORTER, 505)
        self.assertEqual(a.energy, 100)
        self.assertNotEqual(a.slots[0]['line'], 'Time for tea.')

    def test_validation(self):
        allowed = r.activities(PORTER)
        self.assertEqual(r.validate(RAW, allowed, 'en'), SCHEDULE)
        for delta in [dict(minutes=True), dict(activity='hurry'), dict(activity='teleport'),
                      dict(mood='alert'), dict(line='\x00hi'), dict(line='x'*93), dict(line='smartphone'),
                      dict(line='One\nTwo'), dict(command='x'), dict(line='[command]')]:
            s = json.dumps({'schedule': [dict(SCHEDULE[0], **delta), SCHEDULE[1]]})
            with self.assertRaises(ValueError):
                r.validate(s, allowed, 'en')
        with self.assertRaises(ValueError):
            r.validate(RAW, allowed, 'ko')

    def test_place_offers(self):
        key = 'rest_on_bench'
        mask = 1 << (r.ACTION_IDS[key] - 1)
        self.assertGreater(mask, 0xffffffff)
        actor = PORTER._replace(available=mask)
        data = bytearray(SIZE)
        HEADER.pack_into(data, 0, MAGIC, 1, 42, 123, 77, 1, b'en')
        SAMPLE.pack_into(data, HEADER.size, b'porter', *actor[1:16], *((0,0,b'')*4))
        self.assertEqual(r.available_actions(decode(data)[3][0]), (key,))
        raw = json.dumps({'schedule': [dict(SCHEDULE[0], action=key), SCHEDULE[1]]})
        r.validate(raw, r.activities(actor), 'en', (key,))
        with self.assertRaises(ValueError):
            r.validate(raw, r.activities(actor), 'en', ())
        source = json.loads((Path(__file__).parents[1]/'motions/daily.json').read_text('utf8'))
        source.update(json.loads((Path(__file__).parents[1]/'motions/errands.json').read_text('utf8')))
        for action in r.ACTIONS:
            if 'clip' in action or action['when'] in ('Seat', 'Market', 'Clock', 'Memorial', 'Phone', 'Coast'):
                self.assertIn(action['clip'], source)

    def test_available_actions(self):
        names = ('wave_hello', 'ask_the_way', 'friendly_dispute')
        mask = sum(1 << (r.ACTION_IDS[key] - 1) for key in names)
        actor = PORTER._replace(available=mask, current=r.ACTION_IDS['ask_the_way'])
        data = bytearray(SIZE)
        HEADER.pack_into(data, 0, MAGIC, 1, 42, 123, 77, 1, b'en')
        SAMPLE.pack_into(data, HEADER.size, b'porter', *actor[1:16], *((0,0,b'')*4))
        self.assertEqual(decode(data)[3], [actor])
        a = r.Resident()
        a.update(actor, 480)
        context = a.describe(actor, 480)
        self.assertEqual(context['current_action'], 'ask_the_way')
        self.assertEqual(context['allowed_actions'], ['wave_hello', 'friendly_dispute'])
        slots = [dict(SCHEDULE[0], action='wave_hello'), SCHEDULE[1]]
        raw = json.dumps({'schedule': slots})
        a.assign(r.validate(raw, r.activities(actor), 'en', context['allowed_actions']), 480)
        self.assertEqual(PLAN.unpack(a.pack(123, actor))[12], r.ACTION_IDS['wave_hello'])
        self.assertEqual(PLAN.unpack(a.pack(123, PORTER))[12], 0)

    def test_forbidden_actions(self):
        for pair in [(dict(action='sit'), {}), (dict(action='check_time'), {}),
                     (dict(action='wave_hello', target=4), {}), (dict(action={}), {}),
                     (dict(action='wave_hello', joints=[1]), {}), ({}, dict(action='wave_hello'))]:
            raw = json.dumps({'schedule': [dict(s, **a) for s, a in zip(SCHEDULE, pair)]})
            with self.assertRaises(ValueError):
                r.validate(raw, r.activities(PORTER), 'en', ['wave_hello'])

    def test_truce(self):
        a = r.Resident()
        a.update(PORTER._replace(event=2), 480)
        before = a.trust
        a.update(PORTER._replace(revision=1, event=6), 481)
        self.assertGreater(a.trust, before)
        self.assertLess(a.trust, 50)
        a.update(PORTER._replace(revision=2, event=7), 482)
        self.assertEqual(a.memory[-2:], ['apology_accepted', 'apology_refused'])

    def test_bad_endpoint(self):
        for endpoint in ['http://example.org/test', 'https://user@example.org/test', 'file:///x',
                         'https://example.org/test?key=1', 'https://example.org/test#x']:
            with self.assertRaises(ValueError):
                world.Chat(endpoint, 'dummy', '', 1)

    def test_loopback_and_budget(self):
        received = []

        class Handler(BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass

            def do_POST(self):
                req = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
                received.append((self.headers.get('Authorization'), req))
                self.send_response(200)
                self.end_headers()
                self.wfile.write(json.dumps({'choices': [{'message': {'content': RAW}}]}).encode())

        with HTTPServer(('127.0.0.1', 0), Handler) as server:
            server.timeout = 2
            thread = threading.Thread(target=server.handle_request)
            thread.start()
            provider = world.Chat('http://127.0.0.1:%d/v1/chat/completions' % server.server_port,
                                  'test', 'test-key', 2)
            d = world.Director(provider, limit=1)
            self.addCleanup(d.close)
            self.assertIsNone(d.frame(0, 0, 'en', [PORTER], 0))
            self.assertEqual(d.frame(1, 1, 'en', [], 0), [])
            d.frame(1, 2, 'en', [PORTER], 1)
            d.pending[0].result(timeout=3)
            thread.join()
            record = d.frame(1, 3, 'en', [PORTER], 2)[0]
            self.assertEqual(PLAN.unpack(record)[-1].rstrip(b'\0'), b'Mind the gate.')
            self.assertEqual(received[0][0], 'Bearer test-key')
            self.assertNotIn('test-key', json.dumps(received[0][1]))
            d.frame(2, 5, 'en', [PORTER], 100)
            self.assertEqual(d.calls, 1)

    def test_neighbourhood(self):
        db = json.loads((Path(__file__).parent/'exchanges.json').read_text('utf8'))
        self.assertEqual(set(db),{str(a['id']) for a in r.ACTIONS if a['when']=='Pair'})
        for options in db.values():
            self.assertEqual(len(options), 3)
            for turns in options:
                self.assertEqual(len(turns), 4)
                self.assertTrue(all(0<len(s)<=76 and s.isprintable() for s in turns))

    def test_knowledge(self):
        data = bytearray(SIZE)
        HEADER.pack_into(data, 0, MAGIC, 1, 42, 123, 270, 1, b'ko')
        # Even corrupt audio-only data must not leak a name.
        SAMPLE.pack_into(data, HEADER.size, b'porter', *PORTER[1:16], 482,1,b'lara',480,2,b'clerk',
                         950,2,b'mayor',0,0,b'')
        heard = decode(data)[3][0]
        self.assertEqual(heard.memory, (Memory(482,1,''),Memory(480,2,'clerk')))
        facts = r.observations(heard)
        self.assertNotIn('person',facts[0])
        self.assertEqual(facts[1]['person'],r.CAST['clerk']['name'])
        self.assertIn('못 봤',r.recollect(heard,'누가 쐈어요?', 'ko'))
        self.assertIn('08:02',r.recollect(heard,'Who fired that shot?', 'en'))
        self.assertIn('recall',r.recollect(PORTER,'Did you hear a shot?', 'en'))

    def test_timestamps_and_route(self):
        p = PORTER._replace(memory=(Memory(481,1,''),Memory(480,2,'lara')))
        self.assertIn('못 봤',r.recollect(p,'방금 무슨 일이 있었나요?', 'ko'))
        self.assertIn('당신',r.recollect(p,'아까 8:00에 누가 쐈나요?', 'ko'))
        self.assertIn('기억나는',r.recollect(p,'09:21에 총성 들었어요?', 'ko'))
        self.assertEqual(r.itinerary(p._replace(flags=17,destination=3))[0],'riverside path')
        self.assertEqual(r.itinerary(p._replace(flags=25,destination=2))[0],'seafront')
        self.assertIn('전화',r.itinerary(p._replace(id='market_walker',destination=1),True)[0])

    def test_private_chat(self):
        first = PORTER._replace(flags=4, duty=3, destination=5, phase=1, memory=(Memory(480,2,'lara'),))
        second = first._replace(id='clerk',item=38,memory=(Memory(480,1,''),))
        d = world.Director()
        d.frame(9,90,'ko',[first,second,PORTER._replace(item=18)],1)
        self.assertFalse(d.ask('안녕하세요',18))
        self.assertFalse(d.ask('hi\nthere',25))
        self.assertTrue(d.ask('누가 쐈죠?',25))
        records = d.frame(9,99,'ko',[first,second],2)
        self.assertIn('당신',d.responses[-1][2])
        self.assertEqual(PLAN.unpack(records[0])[13],1)
        self.assertEqual(PLAN.unpack(records[1])[13],0)
        self.assertTrue(d.ask('누가 쐈죠?',38))
        d.frame(9,107,'ko',[first,second],3)
        self.assertIn('못 봤',d.responses[-1][2])
        self.assertEqual(len(d.actors[('porter',25)].turns),1)
        self.assertTrue(d.ask('어디 가세요?',25))
        d.frame(9,119,'ko',[first,second],4)
        self.assertIn('시청',d.responses[-1][2])
        self.assertTrue(d.ask('잠깐만요',25))
        d.frame(9,129,'ko',[second],5)
        self.assertIsNone(d.question)
        d.frame(10,90,'ko',[first],6)
        self.assertEqual(d.actors[('porter',25)].turns,[])

    def test_faded_report_crosses_without_a_suspect(self):
        data = bytearray(SIZE)
        HEADER.pack_into(data, 0, MAGIC, 1, 42, 123, 270, 1, b'ko')
        SAMPLE.pack_into(data, HEADER.size, b'porter', *PORTER[1:16], *((0,0,b'')*4))
        SOCIAL.pack_into(data, BOOKS, 0,0,0,0,0,0,b'',b'',b'',b'',b'',0x800a,b'brother',b'monk',0,0,0)
        person = decode(data)[3][0]
        self.assertEqual(person.social.vague, 10)
        data = r.neighbours(person)
        self.assertNotIn('hearsay', data)
        report = data['faded']['rumour']
        self.assertEqual(report['told_by'],r.CAST['brother']['name'])
        self.assertEqual(report['original_source'],r.CAST['monk']['name'])
        self.assertNotIn('alleged_person', report)
        self.assertNotIn('time', report)

    def test_social_packet_and_ingame_question(self):
        data = bytearray(SIZE)
        HEADER.pack_into(data, 0, MAGIC, 1, 42, 123, 270, 1, b'ko')
        p = PORTER._replace(flags=4)
        SAMPLE.pack_into(data, HEADER.size, b'porter', *p[1:16], 480,1,b'lara', *((0,0,b'')*3))
        SOCIAL.pack_into(data, BOOKS, 480,490,31,6,482,11,b'brother',b'monk',b'lara',b'clerk',b'mayor',0,b'',b'',2,1,3)
        QUESTION.pack_into(data, CHAT, 0x80000005,25,p.revision,'누구한테 들었어요?'.encode('utf-16-le'))
        frame = decode(data)
        resident = frame[3][0]
        self.assertEqual(r.observations(resident)[0]['perception'],'heard a shot only')
        social = r.neighbours(resident)
        self.assertFalse(social['hearsay']['first_hand'])
        self.assertEqual(social['hearsay']['told_by'],r.CAST['brother']['name'])
        self.assertEqual(social['hearsay']['original_source'],r.CAST['monk']['name'])
        self.assertEqual(social['contact']['last'],'met')
        self.assertEqual(social['hearsay']['times_discussed'],3)
        self.assertEqual(r.observations(resident)[0]['prior_similar'],2)
        director = world.Director()
        request = read_question(data)
        plans = director.frame(*frame, 0, request)
        self.assertEqual(PLAN.unpack(plans[0])[13],0x80000005)
        for id in ('brother','monk'):
            self.assertIn(r.CAST[id]['name'],director.responses[0][2])
        director.frame(123,280,'ko',[resident],1,request)
        self.assertEqual(len(director.responses),1)
        director.frame(123,290,'ko',[resident],2,(0x80000006,25,p.revision+1,'hi'))
        self.assertEqual(len(director.responses),1)
        self.assertIn('못 봤',r.recollect(resident,'누가 쐈어요?', 'ko'))
        self.assertIn('08:02',r.social_answer(resident,'나 기억해요?', 'ko'))
        self.assertIn('08:10',r.social_answer(resident,'약속','ko'))
        self.assertIn(r.CAST['clerk']['name'],r.social_answer(resident,'friends','en'))
        self.assertFalse(r.neighbours(PORTER))
        QUESTION.pack_into(data,CHAT,1,25,p.revision,b'x')
        self.assertIsNone(read_question(data))

    def test_social_limits(self):
        p = PORTER._replace(social=Social(480,0,-35,8,'clerk','clerk','','clerk',''))
        self.assertNotIn('alleged_person',r.neighbours(p)['hearsay'])
        self.assertIn('barely',r.social_answer(p,'neighbour','en'))
        actor = r.Resident(language='ko')
        actor.update(p,480)
        reply = actor.respond(p,'소문 들었어?', [dict(line='False attribution')],1,1)
        self.assertIn(r.CAST['clerk']['name'],reply)
        self.assertNotIn('Lara',reply)
        self.assertEqual(actor.describe(p,480)['neighbours']['contact']['last'],'dispute')
        self.assertNotIn('hearsay',r.neighbours(p._replace(social=Social(teller='invalid',origin='monk'))))

    def test_model_turn(self):
        received = []
        def fake(scene):
            received.append(scene)
            return [dict(SCHEDULE[0],line='I am due at the hall.'), SCHEDULE[1]]
        p = PORTER._replace(flags=4, duty=3, destination=5, phase=1, memory=(Memory(480,1,''),))
        d = world.Director(fake, limit=4, interval=1)
        self.addCleanup(d.close)
        d.frame(1,1,'en',[p],0)
        d.pending[0].result(timeout=2)
        d.frame(1,10,'en',[p],1)
        self.assertTrue(d.ask('Are you in a hurry?'))
        d.frame(1,19,'en',[p],2)
        d.pending[0].result(timeout=2)
        d.frame(1,28,'en',[p],3)
        self.assertEqual(received[-1]['player_question'],'Are you in a hurry?')
        self.assertEqual(received[-1]['destination'],'town hall')
        self.assertNotIn('person',received[-1]['observations'][0])
        self.assertEqual(d.responses[-1][2],'I am due at the hall.')
        self.assertTrue(d.ask('Who fired the shot?'))
        d.frame(1,37,'en',[p],4)
        d.pending[0].result(timeout=2)
        d.frame(1,46,'en',[p],5)
        self.assertEqual(len(received[-1]['private_exchanges']),1)
        self.assertIn('never saw',d.responses[-1][2])

    def test_stale_answer(self):
        for session, rev in [(2, 0), (1, 1)]:
            d = world.Director(lambda _: SCHEDULE.copy(), limit=1)
            self.addCleanup(d.close)
            d.frame(1, 9, 'en', [PORTER], 0)
            d.pending[0].result(timeout=1)
            record = d.frame(session, 18, 'en', [PORTER._replace(revision=rev, event=rev)], 1)[0]
            self.assertNotEqual(PLAN.unpack(record)[-1].rstrip(b'\0'), b'Mind the gate.')


if __name__ == '__main__':
    unittest.main()
