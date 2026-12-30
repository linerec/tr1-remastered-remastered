"""The stage in the browser: films and single motions by the game's own renderer (server.cpp), with hands on every joint, and what the
owner says about them. Private: it shows the player's own game. Only this PC and the owner's own Tailscale network are answered.

    python serve.py [--port 8792] [--local]

What is sent lands in WORK/inbox/ID (message.json, message.md, pictures); WORK/outbox/ID.txt is shown under it as the answer, its first line
one of: seen, working, done, no."""
import argparse
import base64
import hashlib
import ipaddress
import json
import os
import re
import socket
import struct
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

HERE = Path(__file__).resolve().parent
LEAD = HERE.parents[1]
WORK = Path(os.environ.get('STAGE_WORK', LEAD.parent / 'stageview'))
DATA = Path(os.environ.get('STAGE_DATA', LEAD.parent / 'data_deep/front2/out'))
VOICES = Path(os.environ.get('STAGE_VOICES', LEAD.parent / 'own/voices.trv'))
GAME = Path(os.environ.get('STAGE_GAME', 'build/game'))
LARA = GAME / '1/DATA'                                                     # her moves as the game that is played has them
OWN = Path(os.environ.get('STAGE_OWN', 'C:/Program Files (x86)/Steam/steamapps/common/Tomb Raider I-III Remastered/1'))       # only ever read
FILMS = LEAD / 'laras_home/films'
ROOT = WORK / 'films'
# What she can put on (posture.h, kClothes; the first fourteen of the game's list).
CLOTHES = {'TR1_CLASSIC': '1편 기본', 'TR1_GYM': '1편 집 운동복', 'TR2_CLASSIC': '2편 기본', 'TR2_GYM': '2편 집 운동복', 'TR2_SWIM': '2편 잠수복', 'TR2_TIBET': '2편 티베트', 'TR2_HOME': '2편 실내 가운',
           'TR3_GYM': '3편 집 운동복', 'TR3_NEVADA': '3편 네바다', 'TR3_COAST': '3편 남태평양', 'TR3_CATSUIT': '3편 런던', 'TR3_ANTARC': '3편 남극', 'TR1_BLOODY': '1편 상처 입은 옷', 'TR2_VEGAS': '2편 라스베이거스'}
TAILNET = ipaddress.ip_network('100.64.0.0/10')
IDLE = 25 * 60                                                             # then the renderer gives its memory back
sys.path.insert(0, str(HERE))
import acts                                                                # noqa: E402


class Eye:
    """The renderer: one process, one question at a time."""
    def __init__(self):
        self.gate, self.p, self.what, self.film, self.rev, self.used, self.state, self.taps = threading.RLock(), None, None, None, None, time.time(), 'asleep', 0
        self.rigs, self.root, self.worn = {}, ROOT, None

    def start(self):
        self.state = 'waking'
        self.what = self.rev = self.worn = None
        log = open(WORK / 'server.log', 'w', encoding='utf-8')
        self.p = subprocess.Popen([str(LEAD / 'build/stage/stage_server.exe'), str(self.root), str(DATA), str(VOICES), str(GAME), str(WORK / 'home'), str(LARA)],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=log, creationflags=0x08000000 if os.name == 'nt' else 0)

    def ask(self, text):
        with self.gate:
            for again in range(2):
                if self.p is None or self.p.poll() is not None:
                    self.start()
                    if self.film_line and not text.startswith('open'):
                        self._ask(self.film_line)
                try:
                    out = self._ask(text)
                    self.state, self.used = 'awake', time.time()
                    return out
                except (OSError, EOFError, struct.error):
                    self.p, self.state = None, 'asleep'
            raise RuntimeError('그림을 그리는 프로그램이 멈췄습니다. server.log를 확인하세요.')
    film_line = None

    def _ask(self, text):
        self.p.stdin.write((text + '\n').encode())
        self.p.stdin.flush()
        h = self.p.stdout.read(12)
        if len(h) < 12:
            raise EOFError
        mark, a, b = struct.unpack('<3I', h)
        if mark != 0x31475453:
            raise EOFError
        return self.p.stdout.read(a), self.p.stdout.read(b)

    def open(self, what):
        """what: {film, version, conds} or {act ...}. Read anew when the script has changed."""
        path, version, conds = script(what)
        key = str(path), path.stat().st_mtime_ns, version, conds
        with self.gate:
            root = OWN / 'trr_films' if what.get('build') == 'game' else ROOT      # the films as they are installed, with their own sets and people
            if root != self.root:
                if self.p and self.p.poll() is None:
                    self.p.stdin.close()
                    self.p.wait(20)
                self.root, self.p = root, None
            if key != self.what or self.p is None or self.p.poll() is not None:
                line = f'open {path}\t{version}\t{conds}'
                self.film = json.loads(self.ask(line)[0])
                if 'error' in self.film:
                    raise RuntimeError(self.film['error'])
                self.what, self.film_line, self.rev = key, line, None
                self.film['stamp'] = hashlib.sha1(repr(key).encode()).hexdigest()[:12]
            return self.film

    def frame(self, q):
        with self.gate:
            film = self.open(q['what'])
            own = wears()
            worn = tuple('OUTFIT_' + (q.get('wear') if (q.get('wear') or '').split('__')[0] in CLOTHES else k) for k in own)
            if worn != self.worn:
                self.ask('wear ' + ' '.join(worn))
                self.worn = worn
            if q.get('tracks') is not None:
                rows = []
                for t in q['tracks']:
                    keys = ' '.join(' '.join(f'{float(v):.6g}' for v in (k['ms'], *k['q'], *k['p'])) for k in t['keys'])
                    rows.append(f"{int(t['shot'])} {word(t['who'])} {int(t['bone'])} {float(t['fade'])} {int(bool(t['hold']))} {len(t['keys'])} {keys}")
                self.ask('\n'.join([f'tracks {len(rows)}', *rows]))
                self.rev = q['rev']
            elif q['rev'] != self.rev:
                return None
            cam = q.get('cam')
            line = f"frame {int(q['shot'])} {float(q['ms']):.1f} {int(q['w'])} {min(20, int(q.get('settle', 0)))}"
            if cam:
                line += ' ' + ' '.join(f'{float(v):.5f}' for v in cam)
            j, jpg = self.ask(line)
            head = json.loads(j)
            head['stamp'] = film['stamp']
            self.rigs.update(head['rigs'])
            return head, jpg

    def rest(self):
        while True:
            time.sleep(30)
            with self.gate:
                if self.p and self.p.poll() is None and time.time() - self.used > IDLE:
                    self.p.stdin.close()
                    self.p, self.state, self.what = None, 'asleep', None


def wears():
    """In the house, in the stages: as the game has her now. It writes what she puts on for the stages into its log; at home she has the house's own."""
    kept = WORK / 'wears.txt'
    try:
        found = re.findall(r'lara_hd: outfit \d+ \(OUTFIT_(\w+)\)', (OWN / 'trr.log').read_text(encoding='utf-8', errors='replace'))
        found = [f for f in found if f in CLOTHES and f != 'TR1_GYM']
        if found and (not kept.exists() or kept.read_text() != found[-1]):
            kept.write_text(found[-1])
    except OSError:
        pass
    return 'TR1_GYM', kept.read_text() if kept.exists() else 'TR1_CLASSIC'


def word(s):
    if not re.fullmatch(r'[@A-Za-z0-9_.]{1,60}', s):
        raise ValueError('name')
    return s


def script(what):
    if 'act' in what or 'pair' in what:
        text = acts.film(what, LARA / 'GYM.PDP')
        path = WORK / 'made' / (hashlib.sha1(text.encode()).hexdigest()[:16] + '.film')
        if not path.exists():
            path.parent.mkdir(exist_ok=True)
            path.write_text(text, encoding='utf-8', newline='\n')
        return path, '', ''
    name = word(what['film'])
    version = word(what['version']) if what.get('version') else ''
    conds = what.get('conds') or ''
    if not re.fullmatch(r'[a-z0-9_:,. ]*', conds):
        raise ValueError('conds')
    path = (OWN / 'trr_films' if what.get('build') == 'game' else FILMS) / (name + '.film')
    if not path.is_file():
        raise ValueError('film')
    return path, version, conds


def installed(p):
    """0: this film is not in the game that is played; 1: it is there, but an older one; 2: the same."""
    there = OWN / 'trr_films'
    if not (there / p.name).exists():
        return 0
    same = lambda a, b: a.exists() == b.exists() and (not a.exists() or a.read_bytes().replace(b'\r', b'') == b.read_bytes().replace(b'\r', b''))
    return 2 if same(ROOT / p.name, there / p.name) and same(ROOT / 'models' / (p.stem + '.ppl'), there / 'models' / (p.stem + '.ppl')) else 1


def films():
    out = []
    for p in sorted(FILMS.glob('*.film')):
        s = p.read_text(encoding='utf-8')
        get = lambda k: (re.search(rf'^{k} (.*)$', s, re.M) or [None, ''])[1]
        title = [x.strip() for x in get('title').split('|')] + ['', '']
        shown = [x.strip() for x in get('shown').split('|')] + ['', '']
        versions = [[y.strip() for y in x.split('|')] for x in re.findall(r'^version (.*)$', s, re.M)]
        out.append(dict(film=p.stem, en=title[0], ko=title[1], when=shown[1], home=bool(re.search(r'^\s*set home', s, re.M)),
                        versions=[dict(id=v[0], ko=v[2] if len(v) > 2 else v[0]) for v in versions], installed=installed(p)))
    order = 'telephone hill mansion before_caves before_folly before_khamoon before_mines prologue modern ancient prison pyramid end'.split()
    return sorted(out, key=lambda f: order.index(f['film']) if f['film'] in order else 99)


def sounds():
    folder, out = ROOT / 'sounds', {}
    takes = {}
    for f in sorted(folder.glob('*.wav')) + sorted(folder.glob('*.ogg')):
        takes.setdefault(f.stem, f.name)
    told = {}
    for line in (folder / 'sounds.txt').read_text(encoding='utf-8').split('\n'):
        w = line.split()
        if not w or w[0].startswith('#'):
            continue
        o = dict(loop='loop' in w, shot='shot' in w, vol=float(w[w.index('vol') + 1]) if 'vol' in w else 1.0)
        told[w[0]] = o
    names = set(told) | {re.sub(r'_\d+$', '', t) for t in takes} | set(takes)
    for n in names:
        files = [takes[n]] if n in takes else [takes[t] for t in sorted(takes) if re.fullmatch(re.escape(n) + r'_\d+', t)]
        if files:
            out[n] = dict(files=files, **told.get(n, dict(loop=False, shot=False, vol=1.0)))
    return out


class Bank:
    """voices.trv: the recorded lines (src/speech.cpp)."""
    def __init__(self, path):
        self.f = open(path, 'rb')
        tag, count, self.rate, head, _ = struct.unpack('<8s4I', self.f.read(24))
        rows = self.f.read(24 * count)
        self.rows = {k: (at, n) for k, at, n, _, _ in struct.iter_unpack('<Q4I', rows)}
        self.head = self.f.read(head)
        self.data = 24 + 24 * count + head
        self.gate = threading.Lock()

    def take(self, key):
        at, n = self.rows[key]
        with self.gate:
            self.f.seek(self.data + at)
            return self.head + self.f.read(n)


def wav(ogg):                                                              # for a browser that cannot read Vorbis
    return subprocess.run(['ffmpeg', '-loglevel', 'error', '-i', '-', '-f', 'wav', '-'], input=ogg, capture_output=True, check=True, creationflags=0x08000000 if os.name == 'nt' else 0).stdout


def draft_path(key):
    return WORK / 'draft' / (hashlib.sha1(key.encode()).hexdigest()[:16] + '.json')


def send(q):
    """A message for Claude: what the owner saw, said and moved, with pictures of before and after."""
    ident = time.strftime('%m%d-%H%M%S')
    out = WORK / 'inbox' / ident
    out.mkdir(parents=True, exist_ok=False)
    film = EYE.open(q['what'])
    shots = film['shots']
    md = [f"# {q.get('title') or film['name']}", '', f"what: `{json.dumps(q['what'], ensure_ascii=False)}`, 옷: {q.get('wear') or '게임과 같게 ' + ' / '.join(wears())}", '']
    if q.get('text'):
        md += ['> ' + q['text'].replace('\n', '\n> '), '']
    for n, note in enumerate(q.get('notes', []), 1):
        pic = note.pop('pic', None)
        s = shots[note['shot']]
        md += [f"## 지적 {n}: 장면 {s['number']} (대본 {s['line']}행, {s['set']}), {note['ms'] / 1000:.2f}초 / {s['total'] / 1000:.1f}초",
               f"- 종류: {', '.join(note.get('kinds', [])) or '-'}", f"- 누구: {note.get('who') or '-'} {note.get('boneName') or ''}", f"- 말: {note.get('text') or '-'}"]
        if note.get('cam'):
            md += [f"- 자유 카메라: {[round(v, 3) for v in note['cam']]}"]
        if pic and pic.startswith('data:image/jpeg;base64,'):
            (out / f'note_{n}.jpg').write_bytes(base64.b64decode(pic.split(',', 1)[1]))
            md += [f'- 그림: note_{n}.jpg']
        md += ['']
    tracks = q.get('tracks', [])
    moments = {}
    for t in tracks:
        for k in t['keys']:
            moments[t['shot'], k['ms']] = moments.get((t['shot'], k['ms'])) or k.get('cam')
    for n, t in enumerate(tracks, 1):
        s = shots[t['shot']]
        md += [f"## 손댄 것 {n}: 장면 {s['number']} (대본 {s['line']}행), {t['who']} {t.get('boneName', t['bone'])}",
               f"- {'장면 끝까지 유지' if t['hold'] else '되돌아감'}, 들어가고 나오는 데 {t['fade']} ms"]
        md += [f"- {k['ms'] / 1000:.2f}초: q {[round(v, 4) for v in k['q']]} p {[round(v, 4) for v in k['p']]}" for k in t['keys']] + ['']
    for (shot, ms), cam in sorted(moments.items(), key=lambda m: m[0])[:8]:
        base = dict(what=q['what'], shot=shot, ms=ms, w=1280, settle=12, cam=cam, wear=q.get('wear'))
        for name, tr in (('before', []), ('after', tracks)):
            try:
                got = EYE.frame(dict(base, rev=ident + name, tracks=tr))
            except Exception as e:                                          # the message itself matters more than its pictures
                md += [f'그림 없음 ({shot}, {ms}, {name}): {e}']
                continue
            (out / f'move_{shots[shot]["number"]}_{int(ms)}_{name}.jpg').write_bytes(got[1])
            (out / f'move_{shots[shot]["number"]}_{int(ms)}_{name}.json').write_text(json.dumps(got[0]), encoding='utf-8')
    q['film_stamp'] = film['stamp']
    (out / 'message.json').write_text(json.dumps(q, ensure_ascii=False, indent=1), encoding='utf-8')
    (out / 'message.md').write_text('\n'.join(md), encoding='utf-8')        # last: who waits for the message waits for this file
    return ident


def sent():
    out = []
    for d in sorted((WORK / 'inbox').glob('*/message.json'), reverse=True)[:40]:
        q = json.loads(d.read_text(encoding='utf-8'))
        a = WORK / 'outbox' / (d.parent.name + '.txt')
        lines = a.read_text(encoding='utf-8').strip().split('\n') if a.exists() else []
        state = lines[0].strip() if lines and lines[0].strip() in ('seen', 'working', 'done', 'no') else ('seen' if lines else 'sent')
        out.append(dict(id=d.parent.name, title=q.get('title', ''), text=q.get('text', ''), notes=len(q.get('notes', [])), tracks=len(q.get('tracks', [])), what=q['what'],
                        state=state, answer='\n'.join(lines[1:] if lines and lines[0].strip() == state else lines)))
    return out


EYE = Eye()
BANK = None
TYPES = {'.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8', '.svg': 'image/svg+xml', '.wav': 'audio/wav', '.ogg': 'audio/ogg'}


def allowed(ip):
    try:
        a = ipaddress.ip_address(ip.split('%')[0])
    except ValueError:
        return False
    a = getattr(a, 'ipv4_mapped', None) or a
    return a.is_loopback or (a.version == 4 and a in TAILNET)


class Handler(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *a):
        pass

    def reply(self, body, kind='application/json; charset=utf-8', status=200, keep=False):
        if not isinstance(body, (bytes, bytearray)):
            body = json.dumps(body, ensure_ascii=False).encode()
        self.send_response(status)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'private, max-age=86400' if keep else 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.end_headers()
        self.wfile.write(body)

    def known(self):                                                       # the name in the address must be ours, too: no page of somebody else's asks through the browser
        host = (self.headers.get('Host') or '').rsplit(':', 1)[0].lower()
        return host == 'localhost' or host.endswith('.ts.net') or host == socket.gethostname().lower() or (re.fullmatch(r'[\d.]+', host) is not None and allowed(host))

    def do_GET(self):
        if not self.known():
            return self.reply({'error': 'host'}, status=403)
        u = urlparse(self.path)
        q = {k: v[0] for k, v in parse_qs(u.query).items()}
        try:
            if u.path == '/api/list':
                return self.reply(dict(films=films(), acts=acts.catalogue(lara_clips()), sounds=sounds(), sent=sent(), state=EYE.state, clothes=CLOTHES, wears=wears()))
            if u.path == '/api/rigs':
                return self.reply(EYE.rigs)
            if u.path == '/api/sent':
                return self.reply(dict(sent=sent(), state=EYE.state))
            if u.path == '/api/sound':
                name = q.get('file', '')
                if not re.fullmatch(r'[a-z0-9_]+\.(wav|ogg)', name):
                    return self.reply({'error': 'name'}, status=400)
                return self.reply((ROOT / 'sounds' / name).read_bytes(), TYPES[name[-4:]], keep=True)
            if u.path == '/api/voice':
                ogg = BANK.take(int(q['key'], 16))
                return self.reply(wav(ogg), 'audio/wav', keep=True) if q.get('wav') else self.reply(ogg, 'audio/ogg', keep=True)
            if u.path == '/api/draft':
                p = draft_path(q['key'])
                return self.reply(p.read_bytes() if p.exists() else b'{}')
            if u.path == '/api/message':
                return self.reply((WORK / 'inbox' / re.sub(r'[^\d-]', '', q['id']) / 'message.json').read_bytes())
            name = u.path.lstrip('/') or 'index.html'
            if re.fullmatch(r'[a-z]+\.(html|js|css|svg)', name) and (HERE / 'page' / name).is_file():
                return self.reply((HERE / 'page' / name).read_bytes(), TYPES[Path(name).suffix])
            self.reply({'error': 'not here'}, status=404)
        except (KeyError, ValueError, FileNotFoundError) as e:
            self.reply({'error': str(e)}, status=404)
        except (ConnectionError, TimeoutError):
            pass
        except Exception as e:
            self.reply({'error': str(e)}, status=500)

    def do_POST(self):
        n = int(self.headers.get('Content-Length') or 0)
        if not self.known() or self.headers.get('X-Stage') != '1' or n > 60 << 20:
            self.close_connection = True
            return self.reply({'error': 'no'}, status=403)
        try:
            q = json.loads(self.rfile.read(n))
            if self.path == '/api/frame':
                got = EYE.frame(q)
                if not got:
                    return self.reply({'error': 'tracks'}, status=409)
                head = json.dumps(got[0]).encode()
                return self.reply(struct.pack('<I', len(head)) + head + got[1], 'application/octet-stream')
            if self.path == '/api/open':
                return self.reply(EYE.open(q['what']))
            if self.path == '/api/draft':
                p = draft_path(q['key'])
                p.parent.mkdir(exist_ok=True)
                p.with_suffix('.new').write_text(json.dumps(q['draft'], ensure_ascii=False), encoding='utf-8')
                os.replace(p.with_suffix('.new'), p)
                return self.reply({'ok': True})
            if self.path == '/api/send':
                return self.reply({'id': send(q)})
            self.reply({'error': 'not here'}, status=404)
        except (ConnectionError, TimeoutError):
            pass
        except Exception as e:
            self.reply({'error': str(e)}, status=500)


class Server(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = False

    def verify_request(self, request, address):
        request.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        return allowed(address[0])

    def handle_error(self, request, address):
        pass


CLIPS = {}


def lara_clips():
    if not CLIPS:
        for f in sorted((ROOT / 'models').glob('clips_*.fmd')):
            CLIPS[f.stem[6:]] = [c for c in json.loads(EYE.ask(f'clips {f}')[0])['clips']]
    return CLIPS


def own_address():
    try:
        out = subprocess.run(['tailscale', 'ip', '-4'], capture_output=True, text=True, timeout=5, creationflags=0x08000000 if os.name == 'nt' else 0).stdout.split()
        return out[0] if out and allowed(out[0]) else None
    except (OSError, subprocess.SubprocessError):
        return None


def main():
    global BANK
    a = argparse.ArgumentParser()
    a.add_argument('--port', type=int, default=8792)
    a.add_argument('--local', action='store_true', help='this PC only')
    a = a.parse_args()
    for d in ('inbox', 'outbox', 'draft', 'made'):
        (WORK / d).mkdir(parents=True, exist_ok=True)
    BANK = Bank(VOICES)
    servers = [Server(('127.0.0.1', a.port), Handler)]
    far = None if a.local else own_address()
    if far:
        try:
            servers.append(Server((far, a.port), Handler))
        except OSError as e:
            print('not on the tailnet:', e)
            far = None
    print(f'http://127.0.0.1:{a.port}/' + (f'   http://{far}:{a.port}/' if far else ''), flush=True)
    threading.Thread(target=EYE.rest, daemon=True).start()

    def wake():                                                            # the card's driver needs half a minute the first time: before anybody asks
        try:
            EYE.frame(dict(what=dict(film='telephone', version='full'), shot=0, ms=1500, w=640, settle=0, rev='wake', tracks=[]))
        except Exception as e:
            print('wake:', e, flush=True)
    threading.Thread(target=wake, daemon=True).start()
    for s in servers[1:]:
        threading.Thread(target=s.serve_forever, daemon=True).start()
    try:
        servers[0].serve_forever()
    except KeyboardInterrupt:
        pass
    if EYE.p and EYE.p.poll() is None:
        EYE.p.stdin.close()


if __name__ == '__main__':
    main()
