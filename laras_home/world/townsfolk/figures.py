"""The famous: figures.txt read, how much of them somebody has seen, and what he feels for them to begin with.

    exposure(reach(p, age), FIGURES[0], day)        0..1, how much of Lara he knows by the television, the paper ...
    regard(k, p, age, FIGURES[0], day)              the eight gauges towards her, before he has met her
One-sided: they know nothing of him. reach() is kept in bytes (citizens.dat, RECH) and city_citizens.cpp does the same sums.
"""
import re
from collections import namedtuple

from . import words as W

ROADS = ('set', 'paper', 'wireless', 'cinema', 'books', 'talk')
# How somebody takes news of Lara, and by which way: src/city_fame.h Sort, in its order (a voice each in exploits.txt).
SORTS = ('anybody', 'pupil', 'scholar', 'docker', 'clergy', 'police', 'dealer', 'press', 'shop', 'old', 'young', 'traveller', 'envious')
BY_FIELD = {'teaching': 'scholar', 'museum': 'scholar', 'library': 'scholar', 'docks': 'docker', 'the_sea': 'docker', 'ferries': 'docker', 'church': 'clergy', 'policing': 'police', 'press': 'press', 'radio': 'press', 'shop': 'shop', 'market': 'shop', 'pubs': 'shop'}
BY_TITLE = {'curator': 'scholar', 'librarian': 'scholar', 'lecturer': 'scholar', 'reporter': 'press', 'photographer': 'press', 'presenter': 'press', 'clergy': 'clergy', 'imam': 'clergy', 'granthi': 'clergy', 'verger': 'clergy',
            'customs': 'police', 'detective': 'police', 'scrap': 'dealer', 'seaman': 'traveller', 'stewardess': 'traveller', 'taxi': 'traveller'}
Figure = namedtuple('Figure', 'key id name what seen feel fans says on')
AGES = {'lara': 29}                                         # who is near her in years compares himself; the others are nobody's age
AGG, COU, WAR, TAL, HUM, NEAT, PAT, TRU, PRI, WOR = range(10)


def _read():
    out, roads, cur, sec = [], {}, None, None
    for no, row in W._rows('figures.txt'):
        at = f'figures {no}'
        if row.startswith('=='):
            key, name, what = (q.strip() for q in re.split(r'(?<!\|)\|(?!\|)', row[2:]))
            cur = dict(key=key, name=W._two(name, at), what=W._two(what, at), says=[], on=[], fans=())
            out.append(cur)
        elif row.startswith('['):
            sec, cur = row[1:-1], None
        elif cur is not None:
            word, _, rest = row.partition(' ')
            if word == 'seen':
                q = rest.split()
                cur['seen'] = [float(q[q.index(r)+1]) for r in ROADS]
            elif word == 'feel':
                cur['feel'] = [float(q) for q in rest.split()]
            elif word == 'for':
                cur['fans'] = tuple(rest.split())
            elif word == 'says':
                cur['says'].append(W._two(rest, at))
            elif word == 'on':
                day, road, what = (q.strip() for q in re.split(r'(?<!\|)\|(?!\|)', rest))
                road, more = road.split()
                cur['on'].append((W.yearday(day), ROADS.index(road), float(more), W._two(what, at)))
            else:
                raise ValueError(f'{at}: what is {word}')
        elif sec == 'reach':
            road, base, more = (q.strip() for q in row.split('|'))
            roads[road] = float(base), [(q.split()[0], float(q.split()[1])) for q in more.split(';')]
    if set(roads) != {*ROADS, 'interest'} or any(len(q['feel']) != 4 or len(q['says']) != 2 for q in out):
        raise ValueError('figures.txt: something is missing')
    return [Figure(q['key'], i, q['name'], q['what'], q['seen'], q['feel'], q['fans'], q['says'], q['on']) for i, q in enumerate(out)], roads


FIGURES, REACH = _read()
within = lambda v, lo=0., hi=1.: lo if v < lo else hi if v > hi else v


def is_(p, age, word):
    return word in p['hob'] or word == p['st'] or word == 'young' and age < 20 or word == 'old' and age > 60 or word == 'man' and p['sex'] == 'm' or word == 'woman' and p['sex'] == 'f'


def reach(p, age):
    """How far each road goes with him, in two hundredths. Who does not live here has not the town's paper, wireless or gossip."""
    if age < 4:
        return [0]*6
    out = []
    for road in ROADS:
        base, more = REACH[road]
        v = base+sum(q*(p['tr'][TAL]-50)/46 if w == 'tal' else q if is_(p, age, w) else 0 for w, q in more)
        if 'vis' in p:
            v *= {'paper': .4, 'wireless': .4, 'talk': .5}.get(road, 1)
        out.append(int(round(200*within(v))))
    return out


def interest(p, age):
    """0..200: old stones, foreign parts, danger."""
    if age < 4:
        return 0
    base, more = REACH['interest']
    return int(round(200*within(base+sum(q*(p['tr'][COU]-50)/46 if w == 'brave' else q if is_(p, age, w) else 0 for w, q in more))))


def sort(p, age, trades=None):
    """The number in SORTS: how he takes it when he hears of her."""
    job = p.get('job') or (p['past'][-1] if p.get('past') else None)
    if 'vis' in p:
        return SORTS.index('traveller')
    if p['st'] in ('school', 'student'):
        return SORTS.index('pupil')
    if job and p['st'] != 'retired':
        if trades and trades.get(job[0]) in ('antiques', 'second_hand', 'jeweller'):
            return SORTS.index('dealer')
        for table, key in ((BY_TITLE, job[1]), (BY_FIELD, (p.get('field') or [''])[0])):
            if key in table:
                return SORTS.index(table[key])
    if p['tr'][PRI] > 68 and p['tr'][WAR] < 46:
        return SORTS.index('envious')
    return SORTS.index('old' if age > 64 else 'young' if age < 26 else 'anybody')


def fan(p, age, fig):
    """Whether they are his: one thing he does, or two that he is."""
    return sum(.5 if w in ('young', 'old', 'man', 'woman') else 1 for w in fig.fans if is_(p, age, w)) >= 1


def exposure(far, fig, day=87):
    """How much of somebody he has had, 0..1: all roads together, what was on since included."""
    miss = 1.
    for i in range(6):
        there = within(fig.seen[i]+sum(more for d, road, more, _ in fig.on if road == i and day >= d))
        miss *= 1-far[i]/200*there
    return 1-miss


def regard(k, p, age, fig, day=87, far=None, his=None, known=None):
    """What he feels for one he knows from afar: pride and being of an age make envy, courage and warmth admiration, distrust and worry
    wariness, youth a fan. In the order of relations.GAUGES. known: how much he has had of them, 0..1, if somebody else has reckoned it (Lara:
    src/city_fame.h)."""
    t, e = p['tr'], exposure(far or reach(p, age), fig, day) if known is None else known
    his = fan(p, age, fig) if his is None else his
    a, b = (k*7919+fig.id*104729) % 1000/1000-.5, (k*6101+fig.id*65537) % 1000/1000-.5
    near = within(1-abs(age-AGES[fig.key])/30) if fig.key in AGES else .3
    adm = 100*e*within(.33+.012*(t[COU]-50)+.008*(t[WAR]-50)-.011*(t[PRI]-50)+.12*(age < 20)+.34*a+.17*his)*fig.feel[0]
    envy = 100*e*within(.12+.019*(t[PRI]-50)-.010*(t[WAR]-50)+.06*(2-p['money'])+.26*near+.28*b)*fig.feel[1]
    warm = 100*e*within(.24+.013*(t[WAR]-50)-.005*(t[PRI]-50)+.15*(age < 16)+.26*b+.20*his)*fig.feel[2]
    trust = 30*e*within(.5+.01*(t[TRU]-50))
    wary = within(14+.62*(50-t[TRU])+.42*(t[WOR]-50), 0, 100)*fig.feel[3]
    out = [warm, adm, envy, trust, 0., wary, .5*adm+10*e, 0.]
    return [int(round(within(v, 0, 70))) for v in out]      # nobody is beside himself over a photograph
