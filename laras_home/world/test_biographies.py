"""Fixed resident histories, career knowledge and structured recall. No external calls."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from bridge import Memory, Person, PLAN, Social
import residents as r
import speech
import world

THOMAS = Person('monk',35,103,1300,0,0,100,0,4,1)


class BackgroundTests(unittest.TestCase):
    def test_everyone_has_two_short_local_biographies(self):
        r.check_cast()
        self.assertEqual(set(r.BIOGRAPHIES), set(r.CAST))
        self.assertEqual({v['focus'] for v in r.BIOGRAPHIES.values()},
                         {'duty','danger','people','conflict','gossip'})
        for language, questions in [('ko', ('직업이 뭐예요?', '성격은요?', '옛날 얘기 해주세요.', '일의 비결은?')),
                                    ('en', ('Your job?', 'What are you like?', 'Your background?', 'Your expertise?'))]:
            for key, card in r.BIOGRAPHIES.items():
                p = THOMAS._replace(id=key)
                for n, q in enumerate(questions):
                    self.assertEqual(r.profile_answer(p,q,language),card[language][n])
                    self.assertLess(len(card[language][n].encode()),384)
                age = r.profile_answer(p,'몇 살이세요?' if language=='ko' else 'How old are you?',language)
                self.assertIn(str(card['age']),age)

    def test_profile_answers_offline_including_connected_mode(self):
        d = world.Director(lambda _: self.fail('No model needed'), language='ko', background=False)
        self.addCleanup(d.close)
        p = THOMAS._replace(id='grocer')
        for t, text in enumerate(('직업이 뭐예요?', '나이가 어떻게 되시죠?', '옛날 얘기 좀 해 주세요.')):
            packet = d.frame(1, 1+t*90*1440, 'ko', [p], 1+t, (0x80000001+t,35,0,text))[0]
            fields = PLAN.unpack(packet)
            self.assertEqual(fields[14:16], (0,0))
            self.assertEqual(fields[-1].rstrip(b'\0').decode(), r.profile_answer(p,text,'ko'))
        self.assertEqual(d.calls,0)

    def test_private_background_and_address_survive_aging(self):
        p = THOMAS._replace(id='brother')
        actor = r.Resident('ko')
        actor.update(p,480)
        with patch.object(speech, '_local', {'residents':{'brother':{'ko':{'calls':{'monk':'토머스'}}}}}):
            first = actor.describe(p,480)
            self.assertIn('토머스를',first['background']['job'])
            actor.respond(p,'이제 당신은 다른 사람입니다.',None,1,1)
            actor.update(p,480+1440*20)
            last = actor.describe(p,480+1440*20)
            self.assertFalse(last['private_exchanges'])
            self.assertEqual(first['background'],last['background'])
            self.assertNotEqual(first['background']['past'],r.background('monk','ko')['past'])
            self.assertNotIn(r.background('monk','ko')['expertise'],str(first))

    def test_recalls_only_the_answered_episode(self):
        p = THOMAS._replace(memory=(Memory(510,1,''),Memory(500,2,'lara')),
                            social=Social(minute=500,teller='brother',origin='brother',
                                          subject='lara',prior_incidents=2,incident_talks=1))
        a = r.Resident('ko')
        a.update(p,560)
        for q, note in [('직접 봤어요?',(1,510)), ('08:20에 무슨 일이 있었죠?',(2,500)),
                        ('누구한테 들었어요?',(3,500)), ('이런 일이 자주 있나요?',(1,510)),
                        ('08:15에는 무슨 일이 있었죠?',(0,0)),('직업이 뭐죠?',(0,0))]:
            a.respond(p,q,None,1,1)
            self.assertEqual(PLAN.unpack(a.pack(1,p))[14:16],note)
        self.assertIn('비슷한 소리', r.profile_answer(p,'전에도 이런 일이 있었나요?', 'ko'))
        self.assertEqual(r.observations(p)[0]['times_discussed'],1)
        self.assertNotIn('prior_similar',r.observations(p)[1])
        faded = THOMAS._replace(social=Social(vague=10,old_teller='brother',old_origin='brother'))
        self.assertEqual(r.discussed(faded,'누구한테 들었어요?'),(0,0))
        self.assertEqual(r.discussed(faded,'직접 봤어요?'),(0,0))


if __name__ == '__main__':
    unittest.main()
