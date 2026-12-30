"""Look round Lara's Home and the original stages in a browser, on this computer only.

    python serve.py [GAME_FOLDER] [CACHE] [TOWN_PAGE] [PORT]

It listens on 127.0.0.1 and answers nobody else. Levels are read from the installed game when they are asked for
(level.py) and kept in CACHE; pictures go straight from the game's TEX folder to the browser. Nothing leaves the PC."""
import json
import mimetypes
import re
import shutil
import sys
import threading
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import level  # noqa: E402
from assetlib.objnames import LEVEL_INFO  # noqa: E402

ARGS = [a for a in sys.argv if a != '--quiet']
GAME = Path(ARGS[1] if len(ARGS) > 1 else r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered')
CACHE = Path(ARGS[2] if len(ARGS) > 2 else r'build\street\home_view\cache')
TOWN = Path(ARGS[3] if len(ARGS) > 3 else r'build\street\job_web_deep\out')
PORT = int(ARGS[4]) if len(ARGS) > 4 else 8791
MORE = {(1, 'UB/EGYPT'): '이집트로 돌아가다', (1, 'UB/CAT'): '고양이 신전', (1, 'UB/END'): '아틀란티스 요새', (1, 'UB/END2'): '벌집'}
ORDER = [k for k in LEVEL_INFO]
busy, gate = {}, threading.Lock()


def levels():
    out = []
    for g in (1, 2, 3):
        d = GAME / str(g) / 'DATA'
        for f in sorted(d.rglob('*.TRG')):
            n = f.relative_to(d).with_suffix('').as_posix()
            if n == 'TITLE' or not level.files(GAME, g, n)[0].is_file():
                continue
            en, ko, _ = LEVEL_INFO.get((g, n), (n, MORE.get((g, n), n), ''))
            if (g, n) == (1, 'GYM'):
                ko = '라라의 집과 바깥'
            out.append((ORDER.index((g, n)) if (g, n) in ORDER else 999, dict(g=g, n=n, ko=ko, en=en.split(' (')[0] if n == 'GYM' else en)))
    return [e for _, e in sorted(out, key=lambda e: (e[1]['g'], e[0], e[1]['n']))]


def packed(g, n):
    """The level's file in the cache, made anew when the game's files or the reader changed."""
    src = [f for f in level.files(GAME, g, n) if f.is_file()] + [HERE / 'level.py']
    out = CACHE / f'{g}_{n.replace("/", "_")}.bin'
    with gate:
        lock = busy.setdefault(out.name, threading.Lock())
    with lock:
        if not out.is_file() or out.stat().st_mtime < max(f.stat().st_mtime for f in src):
            level.build(GAME, g, n, out)
    return out


class Answer(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *a):
        pass

    def send(self, body, kind, keep=False):
        size = body.stat().st_size if isinstance(body, Path) else len(body)
        self.send_response(200)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(size))
        self.send_header('Cache-Control', 'max-age=86400' if keep else 'no-store')
        self.end_headers()
        if isinstance(body, Path):
            with body.open('rb') as f:
                shutil.copyfileobj(f, self.wfile, 1 << 20)
        else:
            self.wfile.write(body)

    def file(self, root, rel):
        f = (root / rel).resolve()
        if not f.is_relative_to(root.resolve()) or not f.is_file():
            return self.send_error(404)
        kind = {'.js': 'text/javascript', '.webp': 'image/webp'}.get(f.suffix) or mimetypes.guess_type(f.name)[0] or 'application/octet-stream'
        self.send(f, kind + ('; charset=utf-8' if kind.startswith('text') else ''))

    def do_GET(self):
        # A page of the web that knows this port cannot use it: its requests carry another host or origin.
        if self.headers.get('Host', '').rsplit(':', 1)[0] not in ('127.0.0.1', 'localhost') or self.headers.get('Sec-Fetch-Site') == 'cross-site':
            return self.send_error(403)
        p = self.path.split('?')[0]
        try:
            if p == '/':
                return self.file(HERE / 'page', 'index.html')
            if p == '/levels.json':
                return self.send(json.dumps(dict(levels=levels(), town=(TOWN / 'index.html').is_file()), ensure_ascii=False).encode(), 'application/json')
            if m := re.fullmatch(r'/level/([123])/((?:[A-Z0-9]+/)?[A-Z0-9]+)', p):
                if not level.files(GAME, int(m[1]), m[2])[1].is_file():
                    return self.send_error(404)
                return self.send(packed(int(m[1]), m[2]), 'application/octet-stream')
            if m := re.fullmatch(r'/tex/([123])/(\d+)', p):
                for g in dict.fromkeys((m[1], '1', '2', '3')):             # (the games lend each other pictures)
                    if (f := GAME / g / 'TEX' / f'{m[2]}.DDS').is_file():
                        return self.send(f, 'application/octet-stream', True)
                return self.send_error(404)
            if p == '/kingsmere':
                self.send_response(302)
                self.send_header('Location', '/kingsmere/')
                self.send_header('Content-Length', '0')
                return self.end_headers()
            if p == '/kingsmere/':                                     # its fonts would come from the web: without them here
                page = re.sub(r'<link [^>]*https:[^>]*>', '', (TOWN / 'index.html').read_text(encoding='utf-8'))
                return self.send(page.encode(), 'text/html; charset=utf-8')
            if p.startswith('/kingsmere/'):
                return self.file(TOWN, p[11:])
            return self.file(HERE / 'page', p[1:])
        except (ConnectionError, BrokenPipeError):
            self.close_connection = True


class Server(ThreadingHTTPServer):
    daemon_threads = True

    def handle_error(self, request, address):                          # a page closed while it read: nothing to tell
        if not isinstance(sys.exc_info()[1], ConnectionError):
            super().handle_error(request, address)


if __name__ == '__main__':
    url = f'http://127.0.0.1:{PORT}/'
    try:
        server = Server(('127.0.0.1', PORT), Answer)
    except OSError:                                                    # already open: show it
        webbrowser.open(url)
        sys.exit(0)
    print('라라의 집 둘러보기:', url, '\n이 창을 닫으면 끝납니다. 이 PC 밖으로는 아무것도 나가지 않습니다.')
    if '--quiet' not in sys.argv:
        webbrowser.open(url)
    server.serve_forever()
