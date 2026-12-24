"""Exercise the DLL packet, local dialogue and the optional model, without a game or network."""
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bridge as b
import providers
import quest_memory as q
import residents
import world

GATE = b.QuestCard(1, 'mountain_track', 'prepare', 'before', '산길|준비',
                   ('옷부터 갈아입으시지요, 아가씨.', '걱정이 되어서지요, 아가씨.', '찻잔은 두 개입니다.'))
KEY = b.QuestCard(2, 'wardrobe', 'collect', 'missing', '열쇠|수영장',
                  ('열쇠가 없군요.', '수영장입니다, 아가씨.', ''))
DONE = GATE._replace(stamp=3, phase='complete', lines=('길이 열렸습니다.', '', ''))
W = b.Person('winston',21,90,1200,0,0,100,0,4,0,quests=(KEY,GATE))
QUESTION = (0x80000005,21,0,'산길을 왜 막고 계세요?')


class Memory(unittest.TestCase):
    def test_bridge(self):
        data = bytearray(b.SIZE)
        word = lambda text: text.encode('utf-16le')
        b.QUEST.pack_into(data,b.QUESTS+4*b.QUEST.size,GATE.stamp,b'mountain_track',b'prepare',b'before',
                          word(GATE.cue),*map(word,GATE.lines))
        self.assertEqual(b.read_quests(data,0),())
        self.assertEqual(b.read_quests(data,1),(GATE,))
        self.assertEqual(b.read_quests(data[:b.QUESTS],1),())
        self.assertEqual(b.PLAN.size,560)

    def test_local_and_followup(self):
        actor = residents.Resident('ko')
        actor.update(W,510)
        self.assertEqual(actor.respond(W,'열쇠요?',None,4,100),KEY.lines[0])
        self.assertEqual(actor.respond(W,'어디요?',None,5,110),KEY.lines[1])
        self.assertEqual(actor.respond(W,QUESTION[-1],None,6,120),GATE.lines[1])
        self.assertEqual(actor.turns,[])
        self.assertEqual(actor.discussed_note,(0,0))
        self.assertEqual(b.PLAN.unpack(actor.pack(1,W))[16],1)
        actor.reply = 0
        self.assertEqual(b.PLAN.unpack(actor.pack(1,W))[16],0)
        self.assertIsNone(actor.quest(W,'몇 살이세요?'))
        self.assertIsNone(q.find(W._replace(id='porter',quests=()),'산길'))
        self.assertIsNone(q.find(W._replace(quests=(DONE,)),'왜요?',GATE.stamp))

    def test_model_contract(self):
        scene = dict(quest=q.scene(GATE,'산길',''),language='ko',player_question='산길')
        self.assertIs(providers.prompt(scene),providers.QUEST)
        for bad in [dict(phase='ready'),dict(choice=True,line=''),dict(choice=3,line=''),
                    dict(choice=1,line='',action='open')]:
            with self.assertRaises(providers.ProviderError):
                providers.decode(json.dumps(bad),scene)
        for tail in ['통과하셔도 됩니다.', '빨리 가라!', 'Go ahead.', '열쇠는 여기 있습니다.', '바보시군요.']:
            self.assertEqual(q.answer(GATE,'산길',dict(line=tail),'ko','winston'),
                             (GATE.lines[0],False))
        self.assertEqual(q.answer(DONE,'왜요?',dict(choice=1,line=''),'ko','winston'),(DONE.lines[0],False))

    def test_only_current_topic_reaches_model(self):
        scenes = []
        def provider(scene):
            scenes.append(scene)
            return providers.decode('{"line":"권총이 아직 없으시니 우선 운동복부터 갈아입으시지요."}',scene)
        d = world.Director(provider,limit=1,language='en',background=False)
        self.addCleanup(d.close)
        d.frame(1,450,'ko',[W],1,QUESTION)
        d.pending[0].result(timeout=2)
        fields = b.PLAN.unpack(d.frame(1,460,'ko',[W],2,QUESTION)[0])
        self.assertEqual(fields[13:17],(QUESTION[0],0,0,1))
        self.assertEqual(fields[-1].rstrip(b'\0').decode(),'권총이 아직 없으시니 우선 운동복부터 갈아입으시지요.')
        self.assertEqual(scenes[0]['language'],'ko')
        self.assertEqual(scenes[0]['speech']['address'],'아가씨')
        self.assertNotIn('advice',scenes[0])
        self.assertNotIn('wardrobe',providers.payload(scenes[0]))
        self.assertNotIn('gate_open',providers.payload(scenes[0]))
        self.assertNotIn('quest',d.actors[('winston',21)].describe(W,500))

    def test_model_gets_only_speaker_context(self):
        actor = residents.Resident('ko')
        actor.update(W,510)
        context = actor.describe(W,510)
        context.update(quest=q.scene(GATE,'준비',''),player_question='준비',
                       private_exchanges=[dict(player='private question',reply='private reply')])
        request = json.loads(providers.payload(context))
        self.assertEqual(request['quest']['phase'],'before')
        self.assertIn('register',request['speech'])
        self.assertEqual(request['background']['age'],73)
        for key in ('private_exchanges','neighbours','observations','trust'):
            self.assertIn(key,request)
        for key in ('allowed_actions','address_book','allowed'):
            self.assertNotIn(key,request)
        self.assertNotIn(GATE.lines[0],str(request))
        self.assertIn('private question',str(request))

    def test_anchors(self):
        for phase, ko, en in [
            ('phone','아가씨 방 전화부터 받아 주십시오.','Please answer the phone in your room, Madam.'),
            ('change','외출복으로 갈아입으시지요.','Change into town clothes, Madam.'),
            ('appointment','킹스미어의 코퍼 케틀에서 만나시지요.','Meet at the Copper Kettle in Kingsmere, Madam.'),
            ('companion','캘럼이나 제프리를 고용하시지요.','Hire Callum or Geoffrey, Madam.'),
            ('ready','준비가 끝났군요. 잠시 말씀 좀 나누시지요.','All set, Madam. A word before you leave?'),
            ('complete','산길은 열렸습니다. 찻잔은 두 개입니다.','The path is open. Shall I warm the pot?')]:
            card = GATE._replace(phase=phase)
            for lang, line in [('ko',ko),('en',en)]:
                with self.subTest(phase=phase,lang=lang):
                    self.assertEqual(q.answer(card,'',dict(line=line),lang,'winston'),(line,True))
        for line in ('아가씨 방 전화를 이미 받으셨군요.', '방 전화를 받으십시오. 길이 열렸습니다.',
                     '방 전화를 받으십시오. 페루 때처럼요.', '방 전화를 받으십시오. 점프하십시오.',
                     '방 전화를 받으십시오. 전화가 옵니다. 차는 식었습니다.'):
            self.assertFalse(q.answer(GATE._replace(phase='phone'),'',dict(line=line),'ko','winston')[1])
        card = GATE._replace(topic='winston_concern',phase='reminded')
        line = '페루 일로 그분 어머님께 전화하기가 참 어려웠습니다.'
        self.assertTrue(q.answer(card,'',dict(line=line),'ko','winston')[1])
        self.assertFalse(q.answer(card._replace(phase='waiting'),'',dict(line=line),'ko','winston')[1])

    def test_cafe_appointment(self):
        card = GATE._replace(phase='appointment')
        for lang, question, line in [
            ('ko','어디죠?', 'A37로 능선을 넘어 킹스미어의 카페 코퍼 케틀에서 만나시지요.'),
            ('ko','어디죠?', '킹스미어의 코퍼 케틀에서 만나기로 하셨습니다.'),
            ('en','Where?', 'Your meeting is at the Copper Kettle in Kingsmere, along the A37, Madam.')]:
            scene = dict(quest=q.scene(card,question,'',lang),language=lang,player_question=question)
            self.assertIn('A37',scene['quest']['required'])
            self.assertIn('코퍼 케틀' if lang=='ko' else 'Copper Kettle',scene['quest']['required'])
            response, = providers.decode(json.dumps(dict(line=line)),scene)
            self.assertEqual(q.answer(card,question,response,lang,'winston'),(line,True))
        for lang, lines in (
            ('ko',('A37 도로 끝 킹스미어 카페에서 만나시지요.', '카페에서 만나시지요.', '킹스미어에서 만나시지요.', '킹스미어 카페입니다.',
                   '킹스미어 카페에서 3시에 만나시지요.', '킹스미어 카페에서 만나고 시청으로 오십시오.',
                   '킹스미어 카페에서 만나시지요. 외출복으로 갈아입으십시오.')),
            ('en',('Meet at the Kingsmere cafe at the end of the A37.', 'Meet at the Kingsmere cafe on the A370.', 'Meet at the Kingsmere cafe on the BA37.',
                   'Meet at the Kingsmere cafe by the A37 and A38.', 'Meet at the Kingsmere cafe at 5.',
                   'Meet at the Kingsmere cafe by the town hall.', 'Meet for dinner in Kingsmere.',
                   'Meet at the Kingsmere cafe and hire Callum.'))):
            for line in lines:
                with self.subTest(line=line):
                    self.assertEqual(q.answer(card,'',dict(line=line),lang,'winston'),(card.lines[0],False))
        phone = card._replace(phase='phone')
        for line in ('Answer the phone in your room on the A37.', 'Answer the phone in your cafe room.'):
            self.assertFalse(q.answer(phone,'',dict(line=line),'en','winston')[1])

    def test_known_phase_facts(self):
        for topic, phase, line in [
            ('mountain_track','equipped','권총은 챙기셨으니 운동복을 갈아입으시지요.'),
            ('mountain_track','clothed','장화는 신으셨지만 권총이 아직 없으십니다.'),
            ('dressing_key','missing','열쇠라면 수영장 바닥을 살펴보시지요.'),
            ('dressing_key','carrying','그 열쇠로 서재 동쪽 옷방을 여십시오.'),
            ('dressing_key','complete','갈아입으셨군요. 열쇠는 갖고 계십시오.'),
            ('winston_concern','waiting','아가씨를 돌보겠다고 약속했으니 걱정이 됩니다.'),
            ('winston_concern','waiting','그렇습니다, 아가씨. 돌봐 드리겠다고 약속한 터라 마음이 편치 않습니다.'),
            ('winston_concern','farewell','길은 비켜 드려도 걱정은 남습니다.')]:
            card = GATE._replace(topic=topic,phase=phase)
            self.assertEqual(q.answer(card,'',dict(line=line),'ko','winston'),(line,True))
            self.assertEqual(q.answer(card,'',dict(line=line+' 페루 일이지요.'),'ko','winston'),
                             (GATE.lines[0],False))
        self.assertTrue(q.anachronism(W,'After Peru.'))
        self.assertFalse(q.anachronism(W._replace(quests=(card._replace(phase='reminded'),)), 'After Peru.'))

    def test_language_changes_only_the_quest_speaker(self):
        d = world.Director(language='en',background=False)
        self.addCleanup(d.close)
        neighbour = W._replace(id='porter',item=25,quests=())
        d.frame(1,450,'ko',[W,neighbour],1,QUESTION)
        self.assertEqual(d.actors[('winston',21)].language,'ko')
        self.assertEqual(d.actors[('porter',25)].language,'en')
        old = d.actors[('winston',21)]
        d.frame(1,460,'en',[W,neighbour],2)
        self.assertIsNot(d.actors[('winston',21)],old)
        self.assertEqual(d.actors[('winston',21)].quest_stamp,0)

    def test_changed_conditions_retire_delayed_reply(self):
        d = world.Director(lambda scene:[dict(line='조심하십시오.')],limit=1,background=False)
        self.addCleanup(d.close)
        d.frame(1,450,'ko',[W],1,QUESTION)
        d.pending[0].result(timeout=2)
        current = W._replace(quests=(KEY,DONE))
        packet = d.frame(1,460,'ko',[current],2,QUESTION)[0]
        self.assertEqual(b.PLAN.unpack(packet)[16],DONE.stamp)
        self.assertEqual(d.responses[-1][2],DONE.lines[0])

    def test_english(self):
        card = GATE._replace(cue='mountain|track',lines=('Please change, Madam.', 'Wet rock, Madam.', ''))
        self.assertEqual(q.find(W._replace(quests=(card,)),'MOUNTAIN?'),card)
        self.assertEqual(q.answer(card,'Why?',None,'en','winston'),('Wet rock, Madam.',False))
        self.assertFalse(q.answer(card,'Why?',dict(line='You may pass.'),'en','winston')[1])


if __name__ == '__main__':
    unittest.main()
