"""The guide page of the public site: guide.html and guide.ko.html from entries.json.

py build.py                 check, convert new pictures, write both pages into the site folder
py build.py --check         check only
Options: --site FOLDER (default ROOT/onecity/site), --root FOLDER (where pictures.json counts from).
"""
import argparse, hashlib, html, io, json, re, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
LANGS = ('en', 'ko')
BIG, SMALL = (1280, 160_000), (640, 60_000)          # width, most bytes
TAKEN = {'top', 'content', 'menu', 'things', 'find', 'plate', 'none', 'count'}
# Whole-word English, plain Korean. What the public text never says.
NEVER = (r'\bunfinished\b', r'\bpreview\b', r'\bbeta\b', r'work in progress', r'coming soon', r'not (there )?yet',
         r'\brough edges\b', r'\bno longer\b', r'\bbug(s|gy)?\b', r'\bcrash', r'\bfixed\b', r'\bmended\b',
         r'\bblood', r'\bkill', r'\bwound', r'\bcorpse', r'\bshit\b', r'\bfuck', r'titanic', '타이타닉', '미완성', '준비 중', '개발 중', '작업 중', '베타', '프리뷰', '공사 중인 기능',
         '버그', '오류를 고', '살인', '시체', '핏자국', '욕설', r'[a-z]:[\\/]', r'trr_', r'@[a-z]')
# Single words, kept as sums (sha1, ten digits), that have no place on a public page either.
NEVER_SUMS = {'cf22f87809', '8b87262a72', 'fc250f6054', '9af3442c42', 'a06fc12e68'}

WORDS = {
 'en': dict(
  file='guide.html', other='guide.ko.html?lang=ko', other_name='한국어', other_lang='ko', menu='menu.js', s='',
  title='Things to do — TRR', skip='Skip to content', home='TRR home', nav='Main navigation', hamb='Menu',
  about='Climb a minster, ride the last train, wait for the lights on the pier: {n} things to do in Lara’s Home and Kingsmere, each with a picture from the game.',
  links=[('index.html#world', 'Lara’s Home'), ('kingsmere.html', '3D map'), ('guide.html', 'Things to do'), ('features.html', 'Features'), ('history.html', 'Journal'), ('index.html#install', 'Installation')],
  kicker='The guide', h1='What will you<br>do first<span>?</span>',
  lead='A manor, a mountain, a harbour town and a second town below it.<br>Pick something and go.',
  hero='Lara leaps high over the clock and the crowd of the market',
  start='Show me <b>↓</b>', facts='{n} things to do, with pictures from the game',
  find='Search', hint='rain, roof, train …', clear='Clear', all='Everything', groups='Choose a chapter',
  now='In {v} today', badge='Next update',
  ready='Everything on this page is in {v}, ready to download.',
  legend='You can download {v} today. Whatever carries the mark <span class="badge">Next update</span> comes with the release after it.',
  shown=['{n} thing', '{n} things'], none='Nothing by that name. Try a shorter word, or', none_go='see everything',
  enlarge='Enlarge the picture', link='Link to this entry', close='Close', prev='Previous', next='Next',
  end='And now?', ends=[('kingsmere.html', 'Look around in the 3D map'), ('features.html', 'Watch the scenes'), ('index.html#install', 'Install it')],
  foot='Unofficial fan mod. The game and trademarks belong to their respective owners.', up='Back to top ↑'),
 'ko': dict(
  file='guide.ko.html', other='guide.html?lang=en', other_name='English', other_lang='en', menu='menu.ko.js', s='.ko',
  title='즐길 거리 — TRR', skip='본문으로', home='TRR 처음으로', nav='주요 메뉴', hamb='메뉴',
  about='대성당에 오르고, 자정 무렵 열차를 기다리고, 부두에 불이 켜지는 순간을 보세요. 라라의 집과 킹스미어에서 할 수 있는 {n}가지를 실제 게임 화면과 함께 소개합니다.',
  links=[('index.ko.html#world', '라라의 집'), ('kingsmere.ko.html', '3D 지도'), ('guide.ko.html', '즐길 거리'), ('features.ko.html', 'Features'), ('history.ko.html', '개발 기록'), ('index.ko.html#install', '설치 안내')],
  kicker='즐길 거리', h1='무엇부터<br>해 볼까요<span>?</span>',
  lead='저택과 산, 항구 도시, 그리고 그 아래의 또 다른 도시.<br>하나 골라서 떠나 보세요.',
  hero='시장의 시계와 인파 위로 높이 뛰어오른 라라',
  start='둘러보기 <b>↓</b>', facts='즐길 거리 {n}가지, 실제 게임 화면과 함께',
  find='검색', hint='비, 지붕, 기차 …', clear='지우기', all='전체', groups='장 고르기',
  now='{v}에서 바로', badge='다음 업데이트',
  ready='이 페이지의 모든 것이 {v}에 들어 있습니다. 지금 내려받을 수 있습니다.',
  legend='지금 내려받을 수 있는 버전은 {v}입니다. <span class="badge">다음 업데이트</span> 표시가 있는 항목은 그다음 버전에 함께 들어갑니다.',
  shown=['{n}가지', '{n}가지'], none='찾는 항목이 없습니다. 더 짧은 낱말로 찾거나', none_go='전체를 보세요',
  enlarge='사진 크게 보기', link='이 항목으로 가는 링크', close='닫기', prev='이전', next='다음',
  end='이제 어디로 갈까요?', ends=[('kingsmere.ko.html', '3D 지도에서 둘러보기'), ('features.ko.html', '장면 보기'), ('index.ko.html#install', '설치하기')],
  foot='비공식 팬 모드 · 게임과 상표의 권리는 각 권리자에게 있습니다.', up='맨 위로 ↑')}
esc = html.escape


def shots(e):
    """Every picture name an entry uses, by language."""
    return {l: e.get('picture_' + l, e.get('picture')) for l in LANGS}


def check(data, pictures, out, root):
    bad, seen = [], set()
    groups = [g['id'] for g in data['groups']]
    say = lambda i, t: bad.append(f'{i}: {t}')
    for g in data['groups']:
        for k in ('en', 'ko', 'en_chip', 'ko_chip', 'en_line', 'ko_line'):
            if not g.get(k, '').strip(): say(g['id'], 'group has no ' + k)
        if not any(e['group'] == g['id'] for e in data['entries']): say(g['id'], 'group has no entry')
    if not re.fullmatch(r'\d+(\.\d+)+', data['released']): say('released', 'not a version number')
    for e in data['entries']:
        i = e.get('id', '?')
        if not re.fullmatch(r'[a-z][a-z0-9-]+', i): say(i, 'id wants small letters, digits and hyphens')
        if i in seen or i in TAKEN or i.startswith('part-'): say(i, 'id is taken')
        seen.add(i)
        if e.get('group') not in groups: say(i, 'unknown group')
        if not re.fullmatch(r'next|\d+(\.\d+)+', e.get('version', '')): say(i, 'version is "next" or a number')
        for l in LANGS:
            for k, most in (('title', 48), ('text', 330), ('alt', 125)):
                t = e.get(l, {}).get(k, '').strip()
                if not t: say(i, f'no {k} in {l}')
                if len(t) > most: say(i, f'{k} in {l} is {len(t)} long, at most {most}')
            if l == 'ko' and not re.search('[가-힣]', e.get('ko', {}).get('text', '')): say(i, 'Korean text without Korean')
            if l == 'en' and re.search('[가-힣]', json.dumps(e.get('en', {}), ensure_ascii=False)): say(i, 'Korean in the English text')
        for name in set(shots(e).values()):
            if not name: say(i, 'no picture'); continue
            source = pictures.get(name)
            if not (out/f'{name}.webp').exists() and not (source and (root/source[0]).exists()): say(i, f'picture {name} is nowhere')
    for where, text in [(e['id'], json.dumps([e.get('en'), e.get('ko'), e.get('words')], ensure_ascii=False)) for e in data['entries']] + \
                       [('page', json.dumps(WORDS, ensure_ascii=False)), ('groups', json.dumps(data['groups'], ensure_ascii=False))]:
        for n in NEVER:
            if m := re.search(n, text, re.I): say(where, f'never says "{m[0]}"')
        for t in re.findall('[a-z]+', text.lower()):
            if hashlib.sha1(t.encode()).hexdigest()[:10] in NEVER_SUMS: say(where, f'never says "{t}"')
    return bad


def convert(name, spec, out, root, force):
    """One picture as 16:9 webp, large and small. Returns 1 when written."""
    from PIL import Image
    source, big = root/spec[0], out/f'{name}.webp'
    mark = hashlib.sha1(json.dumps(spec).encode()).hexdigest()[:12]
    if not source.exists() or (big.exists() and marks.get(name) == mark and not force): return 0
    im = Image.open(source).convert('RGB')
    if len(spec) > 1:
        w, h = im.size; l, t, r, b = spec[1]
        im = im.crop((round(w*l/100), round(h*t/100), round(w*r/100), round(h*b/100)))
    w, h = im.size
    if w*9 > h*16: d = w-h*16//9; im = im.crop((d//2, 0, w-(d-d//2), h))
    elif w*9 < h*16: d = h-w*9//16; im = im.crop((0, d//2, w, h-(d-d//2)))
    for (width, most), tail in ((BIG, ''), (SMALL, '-s')):
        width = min(width, im.width)
        small = im.resize((width, round(width*9/16)), Image.LANCZOS)
        for q in range(84, 40, -4):
            f = io.BytesIO(); small.save(f, 'webp', quality=q, method=6)
            if f.tell() <= most: break
        (out/f'{name}{tail}.webp').write_bytes(f.getvalue())
    marks[name] = mark
    return 1


def sizes(path):
    from PIL import Image
    with Image.open(path) as im: return im.size


def page(lang, data, out):
    w = WORDS[lang]; entries = data['entries']; n = len(entries); v = data['released']
    fill = lambda t: t.replace('{n}', str(n)).replace('{v}', v)
    stamp = lambda f: f'{f}?v={hashlib.sha1((HERE/f).read_bytes()).hexdigest()[:8]}'
    links = ''.join(f'<a{" aria-current=" + chr(34) + "page" + chr(34) if h == w["file"] else ""} href="{h}"{" lang=" + chr(34) + "en" + chr(34) if lang == "ko" and t == "Features" else ""}>{t}</a>' for h, t in w['links'])
    chips = f'<button type="button" data-group="" aria-pressed="true">{w["all"]}</button>' + ''.join(
        f'<button type="button" data-group="{g["id"]}" aria-pressed="false">{esc(g[lang + '_chip'])}</button>' for g in data['groups'])
    parts = []
    for g in data['groups']:
        mine = [e for e in entries if e['group'] == g['id']]; cards = []
        for e in mine:
            t, name = e[lang], shots(e)[lang]; bw, bh = sizes(out/f'{name}.webp'); sw, _ = sizes(out/f'{name}-s.webp')
            other = e['ko' if lang == 'en' else 'en']['title']
            keys = ' '.join([t['title'], t['text'], e.get('words', ''), other, g[lang]]).lower()
            badge = f'<span class="badge">{w["badge"]}</span>' if e['version'] == 'next' else ''
            go = f'<p class="go"><a href="{e["link"]}{w["s"]}.html">{esc(t["go"])} <span>→</span></a></p>' if e.get('link') else ''
            lead = not cards
            cards.append(f'''<article id="{e['id']}" class="card{' lead' if lead else ''}" data-keys="{esc(keys)}"{' data-next' if badge else ''}>
<a class="shot" href="guide/{name}.webp"><img src="guide/{name}-s.webp" srcset="guide/{name}-s.webp {sw}w, guide/{name}.webp {bw}w" sizes="{'(max-width:760px) 89vw, 700px' if lead else '(max-width:640px) 89vw, (max-width:1000px) 43vw, 370px'}" width="{bw}" height="{bh}" loading="lazy" decoding="async" alt="{esc(t['alt'])}"></a>
<div class="words">{badge}<h3><a href="#{e['id']}" title="{w['link']}">{esc(t['title'])}</a></h3>
<p>{esc(t['text'])}</p>{go}</div>
</article>''')
        parts.append(f'''<section class="part" id="part-{g['id']}" data-group="{g['id']}">
<div class="part-head"><h2>{esc(g[lang])}</h2><p>{esc(g[lang + '_line'])}</p></div>
<div class="cards">
{chr(10).join(cards)}
</div></section>''')
    ends = ''.join(f'<a href="{h}">{t} <span>→</span></a>' for h, t in w['ends'])
    js = json.dumps({k: w[k] for k in ('shown', 'close', 'prev', 'next', 'enlarge')}, ensure_ascii=False)
    return f'''<!doctype html>
<html lang="{lang}">
<head>
<meta charset="utf-8">
<script src="locale.js"></script>
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#121812">
<title>{w['title']}</title>
<meta name="description" content="{esc(fill(w['about']))}">
<link rel="stylesheet" href="style.css">
<link rel="stylesheet" href="pages.css">
<link rel="stylesheet" href="edition.css">
<link rel="stylesheet" href="{stamp('guide-page.css')}">
<script defer src="{w['menu']}"></script>
<script defer src="{stamp('guide-page.js')}"></script>
</head>
<body id="top" class="things">
<a href="#content" class="skip">{w['skip']}</a>
<header><div class="inner bar">
<a href="index{w['s']}.html" class="brand" aria-label="{w['home']}">TRR<span>REMASTERED<br>REMASTERED</span></a>
<nav id="menu" aria-label="{w['nav']}">{links}</nav>
<a class="nexus" href="https://www.nexusmods.com/tombraidertrilogyremastered/mods/1147">Nexus Mods <span>↗</span></a>
<a class="language" lang="{w['other_lang']}" href="{w['other']}">{w['other_name']}</a>
<button class="hamb" aria-expanded="false" aria-controls="menu">{w['hamb']}</button>
</div></header>
<main id="content">
<section class="summit">
<img class="panorama" src="guide/awnings.webp" width="1280" height="720" alt="{esc(w['hero'])}" fetchpriority="high">
<div class="inner summit-title">
<div class="kicker">{w['kicker']}</div>
<h1>{w['h1']}</h1>
<p>{w['lead']}</p>
<a href="#things" class="gold">{w['start']}</a>
</div>
<div class="inner markers"><span>{fill(w['facts'])}</span></div>
</section>
<div id="things">
<form id="find" role="search" hidden><div class="inner">
<label class="search"><span aria-hidden="true">⌕</span><input type="search" aria-label="{w['find']}" placeholder="{w['hint']}" autocomplete="off" enterkeyhint="search"></label>
<output id="count" aria-live="polite"></output>
<button type="button" class="now" aria-pressed="false">{fill(w['now'])}</button>
<div class="chips" role="group" aria-label="{w['groups']}">{chips}</div>
</div></form>
<div class="inner">
<p class="legend">{fill(w['legend' if any(e['version'] == 'next' for e in data['entries']) else 'ready'])}</p>
{chr(10).join(parts)}
<p id="none" hidden>{w['none']} <button type="button">{w['none_go']}</button>.</p>
<section class="onward"><h2>{w['end']}</h2><div class="endlinks">{ends}</div></section>
</div></div>
</main>
<dialog id="plate" aria-label="{w['enlarge']}"><button type="button" class="shut">{w['close']} ×</button><img alt=""><div class="plate-foot"><button type="button" class="prev" aria-label="{w['prev']}">←</button><p></p><button type="button" class="next" aria-label="{w['next']}">→</button></div></dialog>
<script id="page-words" type="application/json">{js}</script>
<footer><div class="inner"><div><b>TRR</b> <span>{w['foot']}</span></div><a href="https://github.com/linerec/tr1-remastered-remastered">GitHub ↗</a><a href="#top">{w['up']}</a></div></footer>
</body>
</html>
'''


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    a = argparse.ArgumentParser(); a.add_argument('--check', action='store_true'); a.add_argument('--again', action='store_true', help='convert every picture again')
    a.add_argument('--root', type=Path, default=HERE.parents[3]); a.add_argument('--site', type=Path); o = a.parse_args()
    site = o.site or o.root/'onecity'/'site'; out = site/'guide'
    data = json.loads((HERE/'entries.json').read_text(encoding='utf-8')); pictures = json.loads((HERE/'pictures.json').read_text(encoding='utf-8'))
    bad = check(data, pictures, out, o.root)
    if bad: print('\n'.join(bad)); sys.exit(f'{len(bad)} to put right, nothing written')
    per = {g['id']: sum(e['group'] == g['id'] for e in data['entries']) for g in data['groups']}
    print(len(data['entries']), 'entries', per, 'next:', sum(e['version'] == 'next' for e in data['entries']))
    if o.check: sys.exit()
    out.mkdir(exist_ok=True); keep = HERE/'converted.json'
    marks = json.loads(keep.read_text(encoding='utf-8')) if keep.exists() else {}
    used = sorted({n for e in data['entries'] for n in shots(e).values()})
    print('pictures written:', sum(convert(n, pictures[n], out, o.root, o.again) for n in used if n in pictures))
    keep.write_text(json.dumps(marks, indent=0, sort_keys=True) + '\n', encoding='utf-8', newline='\n')
    spare = [p.name for p in out.glob('*.webp') if re.sub(r'(-s)?\.webp$', '', p.name) not in used]
    if spare: print('no entry uses:', *spare)
    for f in ('guide-page.css', 'guide-page.js'): (site/f).write_bytes((HERE/f).read_bytes())
    for l in LANGS:
        (site/WORDS[l]['file']).write_text(page(l, data, out), encoding='utf-8', newline='\n')
        print(WORDS[l]['file'], (site/WORDS[l]['file']).stat().st_size)
    print('kB of pictures:', sum(p.stat().st_size for p in out.glob('*.webp'))//1000, 'largest:', max(p.stat().st_size for p in out.glob('*.webp'))//1000)
