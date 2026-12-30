"""An open line to a model for one whole talk: what has been said stays said, and the words come as they are written.

    line = lines.open(rules)                a Line: the model has the rules and waits
    line.say(text, on)                      one turn; on(all that has come so far) is called while it is written; the whole text at the end
    line.used                               (sent, of these from a cache, written) of the last turn, or None
    line.close()

The signed-in Claude client is started once for a talk and kept open: a turn costs its own words, and nobody waits for a start.
One more stands ready for the next talk (Lines.warm). HTTP providers get the whole talk every time and stream. Codex answers in
one piece. No game, no settings, nothing kept on disk. Called from the desk's own thread; close() from any.
"""
import http.client
import json
import os
import queue
import re
import subprocess
import tempfile
import threading
import time

from providers import Chat, ClaudePlan, CodexPlan, ProviderError
from townsfolk.budget import usage

# The better model for talk where that costs nothing by the token; elsewhere what the owner has chosen.
TALK_MODEL = {'haiku': 'sonnet'}
MOST = 12000                                                # letters of one turn's answer


class Line:
    """For providers that remember nothing: the talk is kept here and sent whole."""
    def __init__(self, provider, rules):
        self.provider, self.rules, self.said, self.used, self.shut = provider, rules, [], None, False

    def say(self, text, on):
        self.used = None
        self.said.append({'role': 'user', 'content': text})
        try:
            answer = self.turn(on)
        except Exception:
            self.said.pop()
            raise
        self.said.append({'role': 'assistant', 'content': answer})
        return answer

    def close(self):
        self.shut = True


class HttpLine(Line):
    """Chat Completions or Anthropic Messages, streamed."""
    def turn(self, on):
        p = self.provider
        headers = {'Content-Type': 'application/json'}
        body = {'model': p.model, 'max_tokens': 2000, 'stream': True}
        if p.kind == 'anthropic':
            headers.update({'x-api-key': p.key, 'anthropic-version': '2023-06-01'})
            mark = {'cache_control': {'type': 'ephemeral'}}
            body['system'] = [{'type': 'text', 'text': self.rules, **mark}]
            body['messages'] = [dict(m) for m in self.said]
            last = body['messages'][-1]
            last['content'] = [{'type': 'text', 'text': last['content'], **mark}]
            if re.search(r'-5-[56]\b', p.model):            # a word in the street wants no long thinking
                body['output_config'] = {'effort': 'low'}
                if 'haiku' in p.model:
                    body['thinking'] = {'type': 'disabled'}
        else:
            if p.key:
                headers['Authorization'] = 'Bearer '+p.key
            body['messages'] = [{'role': 'system', 'content': self.rules}]+self.said
            body['stream_options'] = {'include_usage': True}
            if p.kind == 'gemini':
                body['reasoning_effort'] = 'low'
        cls = http.client.HTTPSConnection if p.url.scheme == 'https' else http.client.HTTPConnection
        conn = cls(p.url.hostname, p.url.port, timeout=p.timeout)
        text, used = '', {}
        try:
            conn.request('POST', p.url.path, json.dumps(body).encode(), headers)
            reply = conn.getresponse()
            if reply.status != 200:
                raise ProviderError({401: '키 확인 필요', 403: '서비스 접근 거부', 429: '사용 한도 초과'}.get(reply.status, f'HTTP {reply.status}'))
            if 'event-stream' not in (reply.getheader('Content-Type') or ''):       # a server that does not stream
                whole = json.loads(reply.read(1 << 18))
                self.used = usage(whole.get('usage'))
                text = ''.join(b.get('text', '') for b in whole['content']) if p.kind == 'anthropic' else whole['choices'][0]['message']['content']
                on(text)
                return text
            for raw in reply:
                if self.shut or len(text) > MOST:
                    break
                if not raw.startswith(b'data:'):
                    continue
                raw = raw[5:].strip()
                if raw == b'[DONE]':
                    break
                o = json.loads(raw)
                if p.kind == 'anthropic':
                    used.update((o.get('message') or {}).get('usage') or {})
                    used.update({k: v for k, v in (o.get('usage') or {}).items() if v is not None})
                    if o.get('type') == 'error':
                        raise ProviderError('서비스 오류')
                    more = (o.get('delta') or {}).get('text', '') if o.get('type') == 'content_block_delta' else ''
                else:
                    used.update(o.get('usage') or {})
                    more = ((o.get('choices') or [{}])[0].get('delta') or {}).get('content') or ''
                if more:
                    text += more
                    on(text)
        finally:
            conn.close()
        self.used = usage(used)
        if not text.strip():
            raise ProviderError('빈 응답')
        return text


class PlainLine(Line):
    """A client that takes one text and gives one back."""
    def turn(self, on):
        talk = '\n\n'.join(('THE GAME: ' if m['role'] == 'user' else 'YOU: ')+m['content'] for m in self.said)
        text = self.provider({'citizen': 0, 'thought': True, 'system': self.rules, 'user': talk})[0]['raw']
        on(text)
        return text


class ClaudeLine:
    """The installed official client with its own sign-in, open for as long as the talk lasts. No tools, no settings, no files."""
    def __init__(self, plan, rules, model):
        self.used, self.shut, self.lines, self.turns = None, False, queue.Queue(), 0
        self.folder = tempfile.TemporaryDirectory(prefix='trr-talk-', ignore_cleanup_errors=True)
        self.born = time.monotonic()
        self.timeout = plan.timeout
        self.p = subprocess.Popen([plan.exe, '-p', '--model', model, '--effort', 'low', '--input-format', 'stream-json', '--output-format', 'stream-json', '--include-partial-messages', '--verbose',
                                   '--no-session-persistence', '--restricted', '--strict-mcp-config', '--no-chrome', '--disable-slash-commands', '--tools', '', '--system-prompt', rules],
                                  cwd=self.folder.name, env=plan.env(), stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        try:
            for raw in self.p.stdout:
                self.lines.put(raw)
        except (OSError, ValueError):
            pass
        self.lines.put(None)

    @property
    def alive(self):
        return not self.shut and self.p.poll() is None

    def say(self, text, on):
        self.used, out, end = None, '', time.monotonic()+self.timeout*2
        try:
            self.p.stdin.write((json.dumps({'type': 'user', 'message': {'role': 'user', 'content': text}})+'\n').encode())
            self.p.stdin.flush()
        except OSError:
            raise ProviderError('Claude Code 로그인, 버전 또는 사용 한도를 확인하세요.') from None
        while True:
            try:
                raw = self.lines.get(timeout=max(.05, end-time.monotonic()))
            except queue.Empty:
                self.close()
                raise ProviderError('Claude 응답 시간 초과') from None
            if raw is None:
                raise ProviderError('Claude Code 로그인, 버전 또는 사용 한도를 확인하세요.')
            try:
                o = json.loads(raw)
            except ValueError:
                continue
            if o.get('type') == 'stream_event':
                e = o.get('event') or {}
                if e.get('type') == 'content_block_delta' and (e.get('delta') or {}).get('text'):
                    out += e['delta']['text']
                    if len(out) > MOST:
                        self.close()
                        raise ProviderError('응답 용량 초과')
                    on(out)
            elif o.get('type') == 'result':
                self.used, self.turns = usage(o.get('usage')), self.turns+1
                if o.get('is_error'):
                    raise ProviderError('Claude 응답 실패')
                return out if out.strip() else str(o.get('result') or '')

    def close(self):
        if self.shut:
            return
        self.shut = True

        def end():                                          # nobody waits for the client to go
            for step in (self.p.stdin.close, self.p.terminate):
                try:
                    step()
                except OSError:
                    pass
            try:
                self.p.wait(5)
            except subprocess.TimeoutExpired:
                self.p.kill()
            self.folder.cleanup()
        threading.Thread(target=end, daemon=True).start()


class Lines:
    """Where the lines come from: one kind for each kind of provider."""
    REST = 600.                                             # seconds one that nobody has used is kept ready

    def __init__(self, provider, model=''):
        inner = getattr(provider, 'inner', provider)        # providers.Resilient
        self.provider, self.spare, self.rules = inner, None, None
        self.model = model or TALK_MODEL.get(getattr(inner, 'model', ''), getattr(inner, 'model', ''))
        self.kind = 'claude' if isinstance(inner, ClaudePlan) else 'http' if isinstance(inner, Chat) else 'plain' if isinstance(inner, CodexPlan) or callable(inner) else ''

    def warm(self, rules):
        """One in store. Cheap to call again and again."""
        if self.kind != 'claude':
            return
        if self.spare and (not self.spare.alive or self.rules != rules):
            self.spare.close()
            self.spare = None
        if self.spare is None:
            self.spare, self.rules = ClaudeLine(self.provider, rules, self.model), rules

    def rest(self):
        """Nobody has spoken to anybody for a while: none is kept."""
        if self.spare and time.monotonic()-self.spare.born > self.REST:
            self.spare.close()
            self.spare = None

    def open(self, rules):
        if self.kind == 'claude':
            self.warm(rules)
            line, self.spare = self.spare, None
            return line
        return HttpLine(self.provider, rules) if self.kind == 'http' else PlainLine(self.provider, rules)

    def close(self):
        if self.spare:
            self.spare.close()
            self.spare = None
