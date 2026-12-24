"""What build made, read back and held against itself: nobody younger than his child, in two places at once or behind a closed
door; then the tables that show whether the town is a town."""
import collections
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent.parent/'world'))
from townsfolk import ko, matters as M, sheets, words as W  # noqa: E402

from . import needs  # noqa: E402
from .outings import BASE, NUMBER  # noqa: E402
from .posts import HOUSES  # noqa: E402
from .rooms import ROOMS  # noqa: E402

LATE = NUMBER['late_shops']
OWN = [(q[0], *q[3], q[5]) for q in ROOMS.values() if q[5]]+[(h['name'][0], *h['at'], h['hours']) for name, h in HOUSES.items() if name not in ('brights', 'bengal')]      # those two are shops like others until somebody builds them


def own_hours(place):
    """[[(from, to), ..] by day from Sunday] of a house one can walk into; None for any other."""
    _, en, _, _, u, v, *_ = place
    q = next((q for q in OWN if abs(q[1]-u)+abs(q[2]-v) < 7 and q[0] == en), None)
    return [[(t[i], t[i+1]) for i in range(0, len(t), 2)] for t in q[3]] if q else None

DAYS = (87, 89, 95, 106, 120, 125, 150, 153, 165, 176, 205, 230, 250, 259, 280, 307, 320, 345, 358, 364)
MINOR = re.compile(r'\b(drink\w*|beer|pint|smok(?!ehouse)\w*|cigarette\w*|bets?|betting|gambl\w*|pub|wine|whisky|sex\w*|affair|divorc\w*)\b|(?<!수)(?<!미)(?<!예)술(?:집|을|은|이|에)|담배|맥주|경마|도박|연애|사귀', re.I)


def run(folder, say=print):
    f = sheets.Folk(Path(folder)/'kingsmere.folk')
    f.keep = 1 << 30
    P = {p['k']: p for p in f.everybody()}
    guests = {k: p for k, p in P.items() if 'vis' in p}
    for k, p in guests.items():
        for lang in ('en', 'ko'):
            text = ' '.join([f.work(p, lang), f.childhood(p, lang)]+[f.event(p, e, lang) for e in p['ev']]+[v for c in f.cares(p, lang, 87) for w, v in c.items() if w in ('open', 'decide')])
            if re.search(r'[{}\[\]]', text) or f.age(p) < 16 and MINOR.search(text):
                say('BAD visitor', k, text[:120])
    out = [sum(1 for p in guests.values() if len(p['wk'][d]) > 1) for d in range(8)]
    say(f'{len(guests)} who do not live here; on the days of the week {out}')
    gauges(f, P, say)
    P = {k: p for k, p in P.items() if 'vis' not in p}

    bad = collections.defaultdict(list)
    born = lambda r: f.bare(r)[5]
    names = collections.Counter(f.full(k, 'en') for k in P)
    for n, c in names.items():
        if c > 1:
            bad['two of one name'].append(n)
    homes = collections.defaultdict(set)
    lines, kinds, said = collections.Counter(), collections.Counter(), {'en': collections.Counter(), 'ko': collections.Counter()}
    for k, p in P.items():
        who = f'k{k:05d}'
        a = f.age(p)
        b = int(p['b'][:4])
        kin = {ref: r for r, ref in p['kin']}
        # ---- family
        for r, ref in p['kin']:
            y = born(ref)
            r = r.replace('half_', '')
            if r in ('son', 'daughter') and not 14 <= y-b <= (52 if p['sex'] == 'f' else 72):
                bad['child too early or late'].append((who, r, y-b))
            if r in ('mother', 'father') and not 14 <= b-y <= (52 if r == 'mother' else 72):
                bad['parent too young or old'].append((who, r, b-y))
            if isinstance(ref, int):
                back = [z[0].replace('half_', '') for z in P[ref]['kin'] if z[1] == k]
                want = {'wife': ('husband', 'wife'), 'husband': ('wife', 'husband'), 'partner': ('partner',), 'son': ('mother', 'father'), 'daughter': ('mother', 'father'), 'mother': ('son', 'daughter'), 'father': ('son', 'daughter'), 'brother': ('brother', 'sister'), 'sister': ('brother', 'sister')}.get(r)
                if want and not set(back) & set(want):
                    bad['kin on one side only'].append((who, r, ref, back))
            else:
                o = f.others[ref]
                if r in ('wife', 'husband', 'partner') and o[6]:
                    bad['married to the dead'].append(who)
        if sum(1 for r in kin.values() if r in ('wife', 'husband', 'partner')) > 1:
            bad['two spouses'].append(who)
        for o in p['hh']:
            if k not in P[o]['hh'] or P[o]['ad'] != p['ad']:
                bad['household'].append((who, o))
        homes[p['ad']].add(frozenset([k]+p['hh']))
        # ---- years
        last = 0
        for y, kind, q in p['ev']:
            t = y-b
            if y < b or y > 1997 or y < last:
                bad['year out of order'].append((who, y, kind))
            last = y
            low = {'wed': 16, 'together': 16, 'war2': 17, 'war1': 17, 'ns': 17, 'retired': 50, 'own_shop': 18, 'laid_off': 13, 'left_school': 11, 'university': 17, 'widowed': 17, 'strike': 13}.get(kind, 0)
            if t < low or kind == 'left_school' and t > 19 or kind in ('ns', 'war2') and p['sex'] == 'f':
                bad['too young for it'].append((who, y, kind, t))
            o = q.get('o')
            if o is not None:
                if born(o) > y:
                    bad['before the other was born'].append((who, y, kind))
                if isinstance(o, str) and f.others[o][6]:
                    died = f.others[o][6]
                    if kind in ('widowed', 'lost_sib', 'lost_child', 'father', 'mother') and died != y:
                        bad['died in another year'].append((who, y, kind, died))
                    if kind not in ('widowed', 'lost_sib', 'lost_child', 'father', 'mother') and died < y:
                        bad['with the dead'].append((who, y, kind, died))
        for j in p['past']:
            if j[2]-b < 12 or j[3] < j[2]:
                bad['work years'].append((who, j))
        if p.get('job'):
            key, t = p['job'][:2]
            if a < 15 and t != 'saturday' or a > 80:
                bad['works at that age'].append((who, a, t))
            if key not in f.firms:
                bad['no such firm'].append((who, key))
        for s in p['sch']:
            if s[0] not in f.firms:
                bad['no such school'].append((who, s))
        # ---- cares
        if a >= 3 and not p['mat'] and not p.get('own_issue'):
            bad['nothing at stake'].append((who, a, p['st']))
        for mid, role, *_ in p['mat']:
            m = f.matters[mid]
            if role in m['p'] and m['p'][role] != k:
                bad['a matter of somebody else'].append((who, mid, role))
        for row in p['iss']:
            if row[2] is not None and row[0] != 'own':
                if not any(z[0] == row[0] and z[1] != row[1] and z[2] == k and z[4] == row[4] for z in P[row[2]]['iss']):
                    bad['care without its other half'].append((who, row[0]))
        for lang in ('en', 'ko'):
            try:
                text = [f.event(p, e, lang) for e in p['ev']]+[f.childhood(p, lang), f.work(p, lang)]
                for d in DAYS if lang == 'en' else DAYS[::3]:
                    for c in f.cares(p, lang, d):
                        text += [c.get(z, '') for z in ('open', 'stake', 'decide', 'close', 'trust')]
                        if d == 87:
                            for z in ('open', 'stake', 'decide', 'close', 'trust'):
                                said[lang].update(M.units(c[z]) if z in c else ())
                            kinds.update([c['key']] if c.get('role') == 'a' and lang == 'en' else ())
                        if 'open' not in c:
                            bad['nothing to say'].append((who, c['key'], d))
                    if d in (87, 230):
                        text += [z[1] for z in f.knows(p, lang, d)]
                for s in ('habit', 'taste', 'pocket', 'belief', 'want', 'fear', 'regret', 'proud', 'temper', 'manner'):
                    text += [ko.particles(t) for t in f.line(p, s, lang)] if lang == 'ko' else f.line(p, s, lang)
                text += [z[1] for z in f.between(p, lang)]
            except (KeyError, IndexError, TypeError) as e:
                bad['cannot be told'].append((who, lang, repr(e)[:80]))
                continue
            home = {f.childhood(p, lang), f.work(p, lang)}
            for t in text:
                if '{' in t or '[' in t or ko.bald(t):
                    bad['an empty place in a line'].append((who, t[:70]))
                if a < 16 and MINOR.search(t) and t not in home:
                    bad['not for a child'].append((who, a, t[:90]))
            if lang == 'en':
                lines.update(re.sub(r'\d+', '#', t) for t in set(text) if t)
        week(f, P, k, p, a, bad)
    for ad, sets in homes.items():
        if len(sets) > 1:
            bad['two households behind one door'].append((ad, len(sets)))
    for what, rows in sorted(bad.items(), key=lambda q: -len(q[1])):
        say(f'BAD {len(rows):5d} {what}: {rows[:9]}')
    say('contradictions:', sum(len(v) for v in bad.values()))
    for lang, C in said.items():
        over = {t: c for t, c in C.items() if c > 5}
        say(f'{lang}: {len(C)} sentences of cares on the first day, {len(over)} said by more than five ({sum(over.values())} of {sum(C.values())}); most: {sorted(((c, t) for t, c in over.items()), reverse=True)[:8]}')
    say('matters', kinds.most_common())
    tables(f, P, lines, say)
    # Among a hundred thousand days a few are odd (somebody comes to a closed door). A build stops for what is wrong with more than that.
    return 1 if any(len(rows) > 40 for rows in bad.values()) else 0


def gauges(f, P, say):
    """What the minds reckon from: everybody wakes, sleeps and eats, at hours his diary allows; and what Lara could do, told whole."""
    bad, eats, wake, sleep, n, short = collections.Counter(), collections.Counter(), [], [], 0, 0
    for k, p in P.items():
        for d, (up, down, meals) in enumerate(p['life']):
            rows = p['wk'][d]
            hours = (down-up if down > up else 1440-(up-down))/60
            if not 8 < hours < 23.5:                        # a long shift and a long way home: a short night, but one
                bad[f'a day of {hours:.0f} hours, k{k:05d} on {d}'] += 1
            short += hours > 18
            if down > up and any(r[0] < up-1 or down+1 < r[0] < 1680 for r in rows[1:]):
                bad['goes out in his sleep'] += 1
            if any(needs.asleep((up, down), m) for m, _, _ in meals):
                bad['eats in his sleep'] += 1
            eats[len(meals)] += 1
            if d == 1 and down > up:
                wake.append(up)
                sleep.append(down)
        for lang in ('en', 'ko'):
            for q in f.levers(p, lang):
                n += 1
                if re.search(r'[{}\\[\\]]', q['does']+q['after']):
                    bad['a lever with a hole'] += 1
                if q['ending'] and q['ending'] not in {z[2] for z in M.LINE[q['key']]}:
                    bad[f"no such ending {q['key']}:{q['ending']}"] += 1
    # A sentence may be new and its frame the one everybody uses: two people by chance must not open alike.
    frame = collections.Counter()
    for p in P.values():
        for mid, role, *_ in p['mat']:
            q = M.pick(f.matters[mid], mid, role, 0, 'o')
            if q:
                frame[f.matters[mid]['k'], q[0]] += 1
    most = frame.most_common(4)
    say(f'the frames most people open with: {[n for _, n in most]} of {len(P)}, {len(frame)} frames in all')
    if most[0][1] > len(P)//75:
        bad[f'one frame for {most[0][1]} people'] += 1
    civ = sorted(p['civ'][0] for p in P.values())
    few = [p for p in P.values() if p['civ'][0] < 45]
    at = lambda q: civ[int(len(civ)*q)]
    say(f'courtesy: middle {at(.5)}, {100*sum(v >= 60 for v in civ)/len(civ):.0f} % at 60 or more, {100*len(few)/len(civ):.1f} % under 45, for these reasons: {collections.Counter(p["civ"][1] for p in few).most_common()}')
    if not (70 <= at(.5) <= 76 and .82 <= sum(v >= 60 for v in civ)/len(civ) <= .91 and .004 <= len(few)/len(civ) <= .018) or any(not p['civ'][1] for p in few):
        bad['the manners of the town are not what they should be'] += 1
    wake.sort()
    sleep.sort()
    t = lambda v, q: '%d:%02d' % divmod(v[int(len(v)*q)] % 1440, 60)
    say(f'up on a Tuesday {t(wake, .1)} {t(wake, .5)} {t(wake, .9)}, asleep {t(sleep, .1)} {t(sleep, .5)} {t(sleep, .9)}; meals a day {sorted(eats.items())}; under six hours of sleep {100*short/8/len(P):.1f} %; {n//2} things Lara could do')
    for what, c in bad.most_common():
        say(f'BAD {c:5d} {what}')


def week(f, P, k, p, a, bad):
    who = f'k{k:05d}'
    T = f.trades
    for v in [*range(8), *map(int, p.get('sp', ()))]:       # the days like no other as well
        rows, d = day(p, v), BASE.get(v, v)
        if rows[0][0] != 240 or rows[0][2] != 0:
            bad['day does not begin at home'].append((who, d))
        for i, (m, place, why, flags, lead, follow) in enumerate(rows):
            if i:
                q = rows[i-1]
                if m < q[0]:
                    bad['leaves before he comes'].append((who, d, i))
                need = walk(f, q[1], place, min(P[z]['pace'] for z in [k]+list(follow)+([lead]+list((line(P, lead, v, m, place) or [()]*6)[5]) if lead >= 0 else [])))
                if why == 10 and (flags & 1 or rows[i-1][2] == 10 and not rows[i-1][3] & 1):       # in a car, on the bus
                    need = (rows[i+1][0]-m)/60 if i+1 < len(rows) else 0
                if i+1 < len(rows) and rows[i+1][0] < m+need*60-2.5:
                    bad['two places at once'].append((who, v, i, m, round(need*60), rows[i+1][0]))
                there = (m/60+need)
                kind, en, _, _, _, _, key = f.places[place]
                if why in (3, 4) and key and key[0] == 's' and f.firms[key][4] in T and not flags:
                    t = T[f.firms[key][4]]
                    own = own_hours(f.places[place])         # a house one can walk into keeps its own
                    ok = any(a_-.3 < there < b_+.2 for a_, b_ in own[((2 if d == 7 else d)+1) % 7]) if own else t[2][min(d, 6) if d < 7 else 2] and t[3]-.3 <= there <= (20.2 if v == LATE else t[4]+.2)
                    if not ok:
                        bad['a closed shop'].append((who, v, en, round(there, 1)))
                if why == 5 and not 10.9 <= there <= 23.1:
                    bad['a closed bar'].append((who, d, round(there, 1)))
                if why in (3, 4, 7, 8, 9) and there < 5 and not (a > 16 and p.get('job')):
                    bad['out before anybody is up'].append((who, v, why, round(there, 1)))
                if why == 5 and a < 18:
                    bad['a child in the bar'].append(who)
                if why == 2 and d > 4:
                    bad['school at the weekend'].append(who)
                if a < 8 and lead < 0 and not (a >= 5 and (why in (2, 6)) and there < 17.6):
                    bad['small child alone in the street'].append((who, a, d, why, round(there, 1)))
                if a < 14 and lead < 0 and why != 6 and there > (20.6 if a < 11 else 21.2):
                    bad['child out late'].append((who, a, d, round(there, 1)))
                if lead >= 0:
                    z = line(P, lead, v, m, place)
                    if z is None or k not in z[5]:
                        bad['led by nobody'].append((who, v, lead))
        # Somebody is with the smallest.
        if a < 6:
            by_himself = 0
            for t in range(6*60, 27*60, 15):
                at, lead = where(rows, t)
                if at != rows[0][1] or lead >= 0 or 'mind' in p and day(P[p['mind']], v)[0][1] == at or any(P[o]['wk'] and age(P[o]) >= 13 and where(day(P[o], v), t)[0] == at for o in p['hh']):
                    by_himself = 0
                    continue
                by_himself += 1
                if by_himself == 4:
                    bad['small child alone at home'].append((who, a, v, t//60))
                    break


def age(p):
    return 1996-int(p['b'][:4])+(p['b'][5:] <= '03-29')


def where(rows, t):
    q = rows[0]
    for r in rows:
        if r[0] <= t:
            q = r
    return q[1], q[4]


def line(P, lead, v, m, place):
    return next((q for q in day(P[lead], v) if q[0] == m and q[1] == place), None)


def day(p, v):
    """Somebody's rows on one of the eight days, or on a day like no other if it is another for him."""
    return p.get('sp', {}).get(str(v)) or p['wk'][BASE.get(v, v)]


def walk(f, a, b, v):
    p, q = f.places[a], f.places[b]
    return ((p[4]-q[4])**2+(p[5]-q[5])**2)**.5*1024*1.35/434/v/3600*20


def tables(f, P, lines, say):
    C = collections.Counter
    n = len(P)
    say(f'{n} people, {len(set(p["ad"] for p in P.values()))} front doors, {len(f.others)} dead or gone who are spoken of')
    ages = C(min(age(p)//10, 9) for p in P.values())
    say('ages  '+'  '.join(f'{10*a}+ {100*c/n:.1f}%' for a, c in sorted(ages.items())), ' women', f'{100*sum(p["sex"] == "f" for p in P.values())/n:.1f}%')
    say('homes ', C(len(p['hh'])+1 for p in P.values() if all(p['k'] < o for o in p['hh'])).most_common(8))
    say('from  ', C(p['org'] for p in P.values()).most_common(40))
    say('faith ', C(p['f'] or 'none' for p in P.values()).most_common())
    say('are   ', C(p['st'] for p in P.values()).most_common())
    say('trades', C(p['job'][1] for p in P.values() if p.get('job')).most_common(60))
    say('firms ', C(p['job'][0] for p in P.values() if p.get('job') and f.firms[p['job'][0]][6] == 'house').most_common(40))
    say('cares ', C(q[0] for p in P.values() for q in p['iss']).most_common(140))
    say('years ', C(e[1] for p in P.values() for e in p['ev']).most_common(90))
    say('money ', sorted(C(p['money'] for p in P.values()).items()), 'korean levels', C(p['vo'][0] for p in P.values()).most_common(), 'written', sum('key' in p for p in P.values()))
    top = [(c, t) for t, c in lines.most_common(4000) if len(t) > 12]
    say('said by most:')
    for c, t in top[:14]:
        say(f'   {c:4d}  {t[:110]}')
    total = sum(lines.values())
    say(f'{len(lines)} different sentences among {total}; one is shared by {total/len(lines):.1f} people on average')
    for d in (0, 5, 6, 7):
        out = []
        for h in (7, 9, 11, 13, 15, 17, 19, 21, 23):
            m = h*60
            c = 0
            for p in P.values():
                rows = p['wk'][d]
                i = max(i for i, q in enumerate(rows) if q[0] <= m)
                if i and (rows[i][0]+walk(f, rows[i-1][1], rows[i][1], p['pace'])*60 > m or f.places[rows[i][1]][0] in ('bench', 'stop', 'stall', 'quay', 'monument', 'grass', 'cafe') and not rows[i][3]):
                    c += 1
            out.append(f'{h}h {c}')
        say('out of doors', ('Monday', '', '', '', '', 'Saturday', 'Sunday', 'holidays')[d], ' '.join(out))
