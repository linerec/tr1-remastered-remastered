"""Opt-in, out-of-process resident schedules for Lara's Home. Run with --help."""
import argparse
import math
import os
import queue
import re
import threading
from collections import deque
from pathlib import Path
import sys
import time
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, str(Path(__file__).resolve().parent))
from bridge import Channel
from residents import CAST, Resident, check_cast, grounded, render, profile_topic
from providers import Chat, LOCAL, MODELS, ProviderError, endpoint_url, provider_for
import providers
import bridge
import citizens
import talkdesk
import thoughtdesk
import thoughtwire
import speech
import knowledge
import quest_memory


class Director:
    def __init__(self, provider=None, limit=24, interval=8, language=None, verbose=False, background=True):
        self.background = background
        self.provider, self.limit, self.interval = provider, limit, interval
        self.language, self.verbose = language, verbose
        self.calls = 0
        self.next_call = 0
        self.session = self.lang = self.tick = None
        self.actors = {}
        self.pending = None
        self.wait_until = 0
        self.question = None
        self.near = {}
        self.serial = 0
        self.last_ingame = None
        self.request_id = 0
        self.interactive = False
        self.desk = None                                    # citizens.Desk, where there is a city
        self.talk = None                                    # and talkdesk.TalkDesk, where a model can hold a talk
        self.responses = deque(maxlen=12)
        self.executor = ThreadPoolExecutor(1) if provider else None

    def close(self):
        if self.executor:
            self.executor.shutdown(wait=False, cancel_futures=True)

    def ask(self, text, item=None):
        """Queue one turn against a specific, current participant."""
        text = text.strip()
        if not 1 <= len(text) <= 240 or not text.isprintable() or self.question:
            return False
        choices = [p for p in self.near.values() if p.audible and p.distance <= 2900
                   and (item is None or p.item == item)]
        if not choices:
            return False
        p = min(choices, key=lambda v: (not v.target, v.distance))
        self.request_id = 0
        self.question = ((p.id, p.item), p.revision, text)
        return True

    def reply(self, actor, p, text, generated):
        self.serial += 1
        answer = actor.respond(p, text, generated, self.request_id or self.serial, self.tick, connected=bool(self.provider))
        self.responses.append((p.item, CAST[p.id]['name'], answer))
        self.ai_lines = getattr(self, 'ai_lines', 0) + bool(getattr(actor, 'used_ai', False))
        if self.provider and (self.verbose or self.interactive):
            source = 'AI' if actor.used_ai else '기본 대사'
            print(f'[{source}]  {self.calls}/{self.limit}', flush=True)

    def process(self, people, minute, now):
        if self.pending:
            future, key, actor, stage, question, request, generation = self.pending
            if future.done():
                self.pending = None
                try:
                    result = future.result()
                except Exception as exc:
                    result = None
                    reason = str(exc) if isinstance(exc, ProviderError) else '응답 시간 또는 형식 오류'
                    print(f'{reason}. 기본 대사로 전환합니다.', flush=True)
                if key in people and self.actors.get(key) is actor and actor.generation == generation:
                    p = people[key]
                    if question:
                        if (request == self.request_id and p.audible and p.distance <= 2900
                                and self.question == (key,p.revision,question)):
                            # A private answer must never become a street subtitle or replace a schedule.
                            self.reply(actor, p, question, result)
                            self.question = None
                    elif (result and actor.stage == stage and actor.revision == request
                          and not any(quest_memory.anachronism(p,slot['line']) for slot in result)):
                        actor.assign(result, minute)
                        if self.verbose:
                            print('AI schedule accepted for', key[0], flush=True)
        if self.question:
            key, revision, text = self.question
            p = people.get(key)
            if not p or p.revision != revision or not p.audible or p.distance > 2900:
                self.question = None
                if self.interactive:
                    print('대화 상대가 자리를 옮겼거나 상황이 바뀌었습니다.', flush=True)
                return
            actor = self.actors[key]
            card = actor.quest(p, text)
            advice = None if card else actor.advice(p, text)
            if ((not card and profile_topic(text) and advice is None) or (advice and knowledge.fixed(advice))
                    or not self.provider or self.calls >= self.limit and not self.pending):
                self.reply(actor, p, text, None)
                self.question = None
                return
            if self.pending or now < self.next_call:
                return
            self.submit(key, actor, p, minute, now, text)
            return
        if self.background and self.provider and not self.pending and self.calls < self.limit and now >= self.next_call:
            candidates = sorted(people.items(), key=lambda kv: (not kv[1].target, not kv[1].event, kv[1].distance))
            for key, p in candidates:
                actor = self.actors[key]
                if actor.asked or actor.reply or p.distance > 3200:
                    continue
                self.submit(key, actor, p, minute, now, None)
                break

    def submit(self, key, actor, p, minute, now, question):
        actor.asked = True
        self.calls += 1
        self.next_call = now + self.interval
        context = actor.describe(p, minute)
        if question:
            context['player_question'] = question
            card = actor.quest(p, question)
            advice = None if card else actor.advice(p, question)
            if card:
                last = actor.quest_answer if actor.quest_stamp == card.stamp else ''
                context['quest'] = quest_memory.scene(card, question, last, actor.language)
            elif advice:
                context['advice'] = advice.context()
            else:
                fact = grounded(p, question, actor.language)
                if fact:
                    context['required_fact'] = fact
        future = self.executor.submit(self.provider, context)
        self.pending = (future, key, actor, actor.stage, question,
                        self.request_id if question else actor.revision, actor.generation)
        self.wait_until = now if question else now+1.5
        if self.verbose:
            print(f'Request {self.calls}/{self.limit} for {p.id}', flush=True)

    def frame(self, session, tick, lang, people, now, ingame=None):
        """Only process fresh samples. Never queue speculative requests while paused."""
        # Authored quest lines are localized by the running game.
        game_language = lang
        lang = self.language or lang
        if not session:
            self.near = {}
            self.question = None
            return None
        if (self.session, self.tick, self.lang) == (session, tick, lang):
            return None
        if (self.session, self.lang) != (session, lang) or tick < self.tick:
            self.actors.clear()
            self.question = None
        self.tick, self.session, self.lang = tick, session, lang
        minute = 480 + tick // 90
        active = {}
        for p in people:
            if p.id not in CAST or not p.hp or p.state == 6:
                continue
            key = (p.id, p.item)
            actor = self.actors.get(key)
            spoken = game_language if p.quests else lang
            if actor is None or actor.language != spoken:
                actor = self.actors[key] = Resident(language=spoken)
            actor.update(p, minute)
            active[key] = p

            if actor.reply and tick>=actor.reply_until:
                actor.reply = 0
        self.near = active
        if self.request_id and self.question and (not ingame or self.request_id != ingame[0]):
            self.question = None
        if ingame and self.last_ingame != (session, ingame[0]) and not self.question:
            serial, item, revision, text = ingame
            if any(p.item == item and p.revision == revision for p in active.values()) and self.ask(text, item):
                self.last_ingame = (session, serial)
                self.request_id = serial
        self.process(active, minute, now)
        # Give a quick reply first say. A slow provider cannot delay the game or other residents.
        hold = None
        if self.pending and now < self.wait_until:
            _, key, actor, stage, *_ = self.pending
            if self.actors.get(key) is actor and actor.stage == stage:
                hold = key
        return [self.actors[key].pack(session, p) for key, p in active.items() if key != hold]



class Conversation:
    """Read the companion's own terminal without polling game input."""
    def __init__(self):
        self.entries = queue.Queue(maxsize=8)
        threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        while True:
            try:
                text = input().strip()
            except (EOFError, KeyboardInterrupt):
                return
            if text:
                self.entries.put(text)

    def tick(self, director, channel):
        while director.responses:
            item, name, answer = director.responses.popleft()
            person = next((p for p in director.near.values() if p.item == item and CAST[p.id]['name'] == name), None)
            if person:
                name = speech.display_name(person.id, director.lang)
                answer = render(person, answer, director.lang)
            print(f'@{item} {name}  {answer}', flush=True)
        if self.entries.empty():
            return True
        text = self.entries.get_nowait()
        if text == '/quit':
            return False
        if text == '/log':
            print('\n'.join(channel.history()) or '아직 들은 대화가 없습니다.', flush=True)
        elif text.split()[0] in ('/말투','/speech'):
            print(speech.command(text, director.near.values(), director.lang or 'ko'), flush=True)
        elif text == '/reload':
            print(speech.load_overrides() or '주민 말투를 다시 읽었습니다.', flush=True)
        elif text == '/near':
            eligible = [f'@{p.item} {speech.display_name(p.id, director.lang)}' for p in director.near.values() if p.audible]
            print('    '.join(eligible) or '근처에 대화할 사람이 없습니다.', flush=True)
        elif director.desk and (said := director.desk.command(text, director.lang or director.language or 'ko')) is not None:
            if said.startswith('@k'):                       # one of the three questions, by its number
                self.citizen(director, said[2:7], said[8:])
            else:
                print(said, flush=True)
        elif text.startswith('/'):
            print('/near   /log   /말투 @35   /사용량   /밤   /마음 @k04217   /reload   /quit   @번호 질문', flush=True)
        else:
            item = None
            if text.startswith('@k') and director.desk:
                target, _, text = text.partition(' ')
                self.citizen(director, target[2:], text)
                return True
            if text.startswith('@'):
                target, _, text = text.partition(' ')
                if not re.fullmatch(r'@[0-9]{1,3}', target):
                    print('예시  @35 방금 무슨 일이 있었나요?', flush=True)
                    return True
                item = int(target[1:])
            if not director.ask(text, item):
                print('대화 거리와 상대 번호를 확인하세요. 한 번에 한 질문, 최대 240자입니다.', flush=True)
            else:
                print('…', flush=True)
        return True

    def citizen(self, director, number, text):
        """@k04217 question: anybody of Kingsmere, wherever he is."""
        desk = director.desk
        if not number.isdigit() or int(number) >= len(desk) or not text.strip():
            print(f'예시  @k04217 무슨 일 하세요?   (0-{len(desk)-1})', flush=True)
            return
        minute = 480+(director.tick or 0)//90
        r = citizens.Request(1 << 30 | (desk.done+1) & 0xfffffff, int(number), minute, text=text)
        lang = director.lang or director.language or 'ko'
        end = time.monotonic()+60
        answer = desk.step(r, lang, time.monotonic())
        while answer is None and time.monotonic() < end:
            time.sleep(.05)
            answer = desk.step(r, lang, time.monotonic())
        if answer:
            print(f'@k{answer.citizen:05d} {answer.name}  {answer.lines[0][1]}', flush=True)
            print('    '+desk.cards(answer.citizen), flush=True)


def setup(opts):
    print("Westborough   /   Lara's Home   /   1997")
    print('1  오프라인 대화와 일정')
    print('2  직접 지정한 서버  (Chat Completions)')
    print('3  Gemini  (Google AI Studio 키)')
    print('4  Claude 구독  (Claude Code 로그인 필요)')
    print('5  Claude API  (Anthropic Console 키)')
    print('6  PC에서 실행 중인 로컬 모델')
    print('Enter  종료')
    mode = input('선택 > ').strip()
    if mode == '1':
        opts.demo = True
        return True
    opts.provider = {'2':'compatible','3':'gemini','4':'claude','5':'anthropic','6':'local'}.get(mode)
    if not opts.provider:
        return False
    opts.connect = True
    if opts.provider in ('compatible', 'local'):
        default = LOCAL if opts.provider=='local' else os.getenv('TRR_WORLD_ENDPOINT', '')
        hint = endpoint_url(default).hostname if default else ''
        opts.endpoint = opts.endpoint or input(f'서버 주소 [{hint}] > ').strip() or default
        if not opts.endpoint:
            return False
        print('서버', endpoint_url(opts.endpoint).hostname)
    if opts.provider == 'gemini':
        print('키 발급  https://aistudio.google.com/apikey')
        print('무료 이용은 AI Studio에서 무료 등급 프로젝트를 선택하세요. 유료 프로젝트는 과금될 수 있습니다.')
        print('무료 등급에서는 입력한 대화가 Google 제품 개선에 쓰일 수 있습니다.')
    elif opts.provider == 'claude':
        print('Claude Code 구독 한도를 사용합니다. 추가 사용 결제를 켜 두었다면 요금이 발생할 수 있습니다.')
    elif opts.provider == 'anthropic':
        print('Anthropic Console의 API 사용량으로 처리됩니다.')
    default = MODELS.get(opts.provider, os.getenv('TRR_WORLD_MODEL','') if opts.provider=='compatible' else '')
    opts.model = opts.model or input(f'모델 ID [{default}] > ').strip() or default
    if not opts.model:
        return False
    print('주민의 설정, 경험, 내 질문과 최근 대화가 선택한 서비스로 전송됩니다.')
    print('기본값은 질문할 때만 AI를 사용합니다. 자동 일정과 주변 대화까지 맡기면 사용량이 늘어납니다.')
    opts.background = opts.background or input('자동 일정도 생성하려면 Y  [기본 N] > ').strip().lower()=='y'
    cap = input(f'이번 실행의 최대 요청 횟수 [{opts.requests}] > ').strip()
    if cap:
        opts.requests = int(cap)
    print(f'{opts.model}   /   최대 {opts.requests}회   /   외부 서비스 이용료가 발생할 수 있습니다.')
    return input('연결하려면 Y > ').strip().lower()=='y'


def main(args=None):
    parser = argparse.ArgumentParser(description=__doc__)
    choice = parser.add_mutually_exclusive_group()
    choice.add_argument('--setup', action='store_true', help='Choose a mode interactively')
    choice.add_argument('--demo', action='store_true', help='Offline dialogue and schedules')
    choice.add_argument('--connect', action='store_true', help='Opt in to the selected provider')
    choice.add_argument('--check', action='store_true', help='List the ways to connect and which are ready; sends nothing')
    parser.add_argument('--provider', choices=['auto','compatible','local','ollama','gemini','anthropic','claude','codex'],default='compatible',
                        help='auto tries: Anthropic key, custom endpoint, Gemini key, a local server, Claude Code, Codex')
    parser.add_argument('--background', action='store_true', help='Also request AI timetables and ambient lines')
    parser.add_argument('--endpoint', help='Custom Chat Completions URL (or TRR_WORLD_ENDPOINT)')
    parser.add_argument('--model', help='Override the preset model ID')
    parser.add_argument('--language', choices=['en', 'ko'], help='Default follows the game, falling back to English')
    parser.add_argument('--requests', type=int, help='Maximum requests per run (default 24; 400 with the city, where tokens are counted)')
    parser.add_argument('--large', help='A larger model of the same provider, for the few turns that may change a life in the city')
    parser.add_argument('--tokens-hour', type=int, help='Most tokens an hour in the city (0: no limit; default by the price of the provider)')
    parser.add_argument('--tokens-day', type=int, help='Most tokens a day in the city (0: no limit)')
    parser.add_argument('--prefetch', action='store_true', help='Let a model write first words before Lara speaks: about 1,300 tokens for each person she stops at')
    parser.add_argument('--interval', type=float, default=4, help='Minimum seconds between requests')
    parser.add_argument('--timeout', type=float, default=14, help='Request timeout in seconds')
    parser.add_argument('--duration', type=float, default=0, help='Optional duration in seconds')
    parser.add_argument('--chat', action='store_true', help='Allow chat in this terminal')
    parser.add_argument('--folk', help='kingsmere.folk, the people of the city (or TRR_CITY_FOLK)')
    parser.add_argument('--verbose', action='store_true', help='Print request count and resident IDs')
    opts = parser.parse_args(args)
    if opts.check:
        providers.check()
        return 0
    if opts.requests is None:
        opts.requests = 400 if citizens.folk_file(opts.folk) else 24
    if opts.setup and not setup(opts):
        return 0
    if not (opts.demo or opts.connect):
        parser.print_help()
        return 0
    if (opts.requests < 0 or not 1 <= opts.timeout <= 60 or not 1 <= opts.interval <= 3600
            or not math.isfinite(opts.duration) or opts.duration < 0):
        parser.error('Check the request limit, interval, duration and timeout')
    check_cast()
    warning = speech.load_overrides()
    if warning:
        print(warning, flush=True)
    provider, chosen = None, opts.model
    if opts.connect and opts.provider == 'auto':
        kind, model, why = providers.detect()
        print(f'auto: {kind} - {why}', flush=True)
        if kind == 'offline':
            opts.connect = False
        else:
            opts.provider, opts.model = kind, opts.model or model
    if opts.connect:
        if opts.provider == 'ollama':
            opts.provider = 'local'
        if opts.provider == 'compatible':
            opts.endpoint = opts.endpoint or os.getenv('TRR_WORLD_ENDPOINT')
            opts.model = opts.model or os.getenv('TRR_WORLD_MODEL')
        if opts.provider in ('compatible','local') and not opts.model:
            parser.error('Specify --model')
        if opts.provider == 'compatible' and not opts.endpoint:
            parser.error('Specify --endpoint')
        provider = providers.Resilient(provider_for(opts.provider,opts.endpoint,opts.model,opts.timeout))
        print(f'{opts.provider} / {provider.model}   최대 {opts.requests}회', flush=True)
    channel = Channel()
    status = bridge.Status(providers.LABELS.get(opts.provider if provider else 'offline', 'AI'))
    seen = 0
    director = Director(provider, opts.requests, opts.interval, opts.language, opts.verbose, opts.background)
    folk = citizens.folk_file(opts.folk)
    if folk:
        try:
            large = providers.Resilient(provider_for(opts.provider, opts.endpoint, opts.large, opts.timeout)) if provider and opts.large else None
            director.desk = thoughtdesk.Desk(folk, director, thoughtdesk.memory_file(), opts.provider if provider else 'offline', large, opts.tokens_hour, opts.tokens_day, opts.prefetch,
                                             thoughtwire.Wire(channel, channel.owner))
            director.talk = talkdesk.make(director.desk, provider, chosen, channel, channel.owner)
            print(f'Kingsmere: {len(director.desk)} citizens.', director.desk.gov.line(opts.language or 'ko'), flush=True)
        except (OSError, ValueError, KeyError) as exc:
            print(f'Kingsmere is not at home: {exc}', flush=True)
    terminal = Conversation() if opts.setup or opts.chat else None
    director.interactive = bool(terminal)
    if terminal:
        print('가까운 주민에게 질문을 입력하세요.  /near 주변 주민   @번호 질문   /log 들은 대화   /말투 @35   /reload 새로고침   /quit 종료', flush=True)
        if provider:
            print('연결한 API에 입력한 질문과 이 주민과의 최근 대화가 전송됩니다.', flush=True)
    start = time.monotonic()
    if opts.setup:
        print('라라의 집에서 작동합니다. 이 창을 닫거나 Ctrl+C를 누르면 꺼집니다.', flush=True)
    print("Home companion active.", "API enabled." if provider else "Offline.", "Ctrl+C to stop.", flush=True)
    try:
        while not opts.duration or time.monotonic() - start < opts.duration:
            frame = channel.sample()
            if frame:
                records = director.frame(*frame, time.monotonic(), channel.question)
                if records is not None:
                    channel.publish(frame[0], records)
                if director.desk:
                    said = director.desk.step(channel.citizen, director.language or frame[2], time.monotonic())
                    if said:
                        channel.tell(said)
            if director.talk:
                director.talk.step()
            ai = getattr(director, 'ai_lines', 0)
            status.set(bridge.THINKING if provider and (director.talk and director.talk.writing or director.pending or director.desk and director.desk.pending) else bridge.IDLE if provider else bridge.OFFLINE, ai > seen)
            seen = ai
            if terminal and not terminal.tick(director, channel):
                break
            time.sleep(0.08)
    except KeyboardInterrupt:
        pass
    finally:
        status.close()
        if director.talk:
            director.talk.close()
        if director.desk:
            director.desk.close()
        channel.close()
        director.close()
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except ProviderError as exc:
        sys.exit(str(exc))
    except (KeyboardInterrupt, EOFError):
        sys.exit(0)
    except (OSError, RuntimeError, ValueError):
        sys.exit('Check the Home companion configuration and that no other copy is running.')
