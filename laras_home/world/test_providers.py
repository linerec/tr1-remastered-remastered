"""No live services or real credentials. Run with python -B -I."""
from pathlib import Path
import json
import os
import sys
import tempfile
import unittest
from unittest.mock import patch
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parent))
import providers as api
import speech
import world
from bridge import Memory, Person
from residents import Resident

P = Person('monk', 35, 103, 1300, 0, 0, 100, 0, 4, 0, memory=(Memory(485,1,''),))
LINE = '08:05쯤 총성만 들었습니다. 누군지는 못 봤어요.'
CONTENT = json.dumps({'line':LINE})


def scene():
    actor = Resident(language='ko')
    actor.update(P, 485)
    return dict(actor.describe(P,485), player_question='그때 직접 봤어요?')


class Tests(unittest.TestCase):
    def test_connection_selection(self):
        with patch.dict(os.environ, {'GEMINI_API_KEY':'gemini-test','ANTHROPIC_API_KEY':'anthropic-test',
                                     'TRR_WORLD_ENDPOINT':'https://example.org/api', 'TRR_WORLD_KEY':'custom-test'}):
            gemini = api.provider_for('gemini', None, None, 7)
            headers, body = gemini.request(scene())
            self.assertEqual(headers['Authorization'], 'Bearer gemini-test')
            self.assertEqual(body['model'], 'gemini-3.1-flash-lite')
            self.assertNotIn('gemini-test',json.dumps(body))
            self.assertEqual(body['response_format']['type'],'json_object')
            claude = api.provider_for('anthropic', None, None, 7)
            headers, body = claude.request(scene())
            self.assertEqual(headers['x-api-key'],'anthropic-test')
            self.assertNotIn('Authorization',headers)
            self.assertEqual(len(body['messages']),1)
            self.assertTrue(body['system'])
            local = api.provider_for('local', None,'local-model',5)
            self.assertNotIn('Authorization',local.request(scene())[0])
            with self.assertRaises(api.ProviderError):
                api.provider_for('local','https://example.org/api','model',5)
            with self.assertRaises(api.ProviderError):
                api.provider_for('gemini','https://example.org/api',None,5)
            with self.assertRaises(ValueError):
                api.Chat('https://example.org/api','model','key',1,'anthropic')
            custom = api.provider_for('compatible','https://example.org/api','other',3)
            self.assertEqual(custom.key,'custom-test')
            with patch.object(sys.stdin,'isatty',return_value=False),self.assertRaises(api.ProviderError):
                api.provider_for('compatible','https://different.example/api','other',3)

    def test_preset_prompt(self):
        with patch.dict(os.environ,{},clear=True), patch.object(sys.stdin,'isatty',return_value=True), \
                patch('providers.getpass.getpass',return_value='test-secret') as ask:
            self.assertEqual(api.provider_for('gemini',None,None,1).key,'test-secret')
            self.assertEqual(ask.call_count,1)
            self.assertNotIn('test-secret',str(ask.call_args))

    def test_service_replies(self):
        with patch('providers.http.client.HTTPSConnection') as connect:
            response = connect.return_value.getresponse.return_value
            response.status = 200
            for url, kind, raw in [
                (api.ANTHROPIC,'anthropic',{'content':[{'type':'text','text':CONTENT}]}),
                (api.GEMINI,'gemini',{'choices':[{'message':{'content':CONTENT}}]})]:
                response.read.return_value = json.dumps(raw).encode()
                model = api.Chat(url,'test','key',1,kind)
                self.assertEqual(model(scene()),[{'line':LINE}])
                response.status = 429
                with self.assertRaisesRegex(api.ProviderError,'한도'):
                    model(scene())
                response.status = 200
            for text in ['{"line":"wrong language"}','{"line":"대화","command":"bad"}','{"line":"오류\\n줄"}']:
                with self.assertRaises((api.ProviderError,ValueError)):
                    api.decode(text,scene())

    def test_claude_uses_login_and_no_tools(self):
        def response(data):
            return SimpleNamespace(stdout=json.dumps(data).encode(),returncode=0)
        auth = dict(loggedIn=True,authMethod='claude.ai',apiProvider='firstParty',subscriptionType='max')
        reply = dict(result=CONTENT,modelUsage={'example':{}})
        exe = str(Path(tempfile.gettempdir()).resolve()/'claude.exe')
        with patch.dict(os.environ,{'ANTHROPIC_API_KEY':'never','GEMINI_API_KEY':'never'}), \
                patch('providers.shutil.which',return_value=exe),patch('providers.subprocess.run') as run:
            run.side_effect = [response(auth),response(reply),response(dict(auth,authMethod='apiKey'))]
            model = api.ClaudePlan()
            self.assertEqual(model(scene()), [{'line':LINE}])
            args = run.call_args.args[0]
            self.assertNotIn('never',str(run.call_args.kwargs['env']))
            self.assertEqual(args[args.index('--tools')+1],'')
            for flag in ('--no-session-persistence','--strict-mcp-config','--restricted','--disable-slash-commands'):
                self.assertIn(flag,args)
            q = scene()['player_question']
            self.assertNotIn(q,str(args))
            self.assertIn(q, run.call_args.kwargs['input'].decode())
            with self.assertRaises(api.ProviderError):
                api.ClaudePlan()

    def test_private_turn(self):
        contexts = []
        def generate(data):
            contexts.append(data)
            return [{'line':LINE}]
        d = world.Director(generate, limit=1, language='ko', background=False)
        self.addCleanup(d.close)
        d.frame(1,450,'ko',[P],1)
        actor = d.actors['monk',35]
        slots = actor.slots.copy()
        self.assertFalse(d.pending)
        q = (0x80000001,35,0,'그때 직접 봤어요?')
        d.frame(1,451,'ko',[P],2,q)
        d.pending[0].result(timeout=1)
        d.frame(1,460,'ko',[P],3,q)
        self.assertIn('08:05',contexts[0]['required_fact'])
        self.assertEqual(actor.slots,slots)
        self.assertEqual(actor.reply_text,LINE)
        self.assertTrue(actor.used_ai)
        self.assertNotIn('speech',str(d.responses))
        self.assertEqual(len(contexts),1)
        d.frame(1,470,'ko',[P],4,(0x80000002,35,0,'그때 직접 봤어요?'))
        self.assertFalse(actor.used_ai)
        self.assertEqual(len(contexts),1)

    def test_private_reply_crosses_schedule_boundary(self):
        d = world.Director(lambda scene: [{'line':LINE}], language='ko', background=False)
        self.addCleanup(d.close)
        q = (0x80000001,35,0,'그때 직접 봤어요?')
        d.frame(1,450,'ko',[P],1,q)
        d.pending[0].result(timeout=1)
        actor = d.actors['monk',35]
        actor.stage += 1
        d.frame(1,460,'ko',[P],2,q)
        self.assertTrue(actor.used_ai)
        self.assertEqual(actor.reply, q[0])
        self.assertEqual(d.calls, 1)

    def test_private_reply_cannot_cross_memory_expiry(self):
        d = world.Director(lambda scene: [{'line':LINE}], language='ko', limit=1, background=False)
        self.addCleanup(d.close)
        q = (0x80000001,35,0,'그때 직접 봤어요?')
        d.frame(1,450,'ko',[P],1,q)
        d.pending[0].result(timeout=1)
        forgotten = P._replace(memory=(), social=P.social._replace(vague=2))
        d.frame(1,460,'ko',[forgotten],2,q)
        actor = d.actors['monk',35]
        self.assertFalse(actor.used_ai)
        self.assertNotIn('08:05', actor.reply_text)
        self.assertIn('어렴풋', actor.reply_text)

    def test_edit_speech(self):
        with tempfile.TemporaryDirectory() as root,patch.dict(os.environ,{'LOCALAPPDATA':root}):
            speech.load_overrides()
            base = speech.profile('monk','ko')
            self.assertIn('토끼 양', speech.command('/말투 @35 호칭 토끼 양',[P],'ko'))
            self.assertEqual(speech.profile('monk','ko')['address'],'토끼 양')
            self.assertEqual(speech.profile('monk','ko')['habit'],base['habit'])
            speech.command('/말투 monk 호칭 복원',[P],'ko')
            self.assertEqual(speech.profile('monk','ko'),base)
            file = Path(root)/'TRR'/'Westborough-speech.json'
            self.assertNotIn(b'\r',file.read_bytes())
            file.write_bytes(b'{broken')
            self.assertIn('저장하지 못',speech.command('/말투 monk 호칭 안녕',[P],'ko'))
            self.assertEqual(file.read_bytes(),b'{broken')
            speech.load_overrides()


if __name__ == '__main__':
    unittest.main()
