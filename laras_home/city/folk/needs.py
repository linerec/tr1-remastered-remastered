"""What the gauges are reckoned from (src/city_mind.h): when somebody wakes, eats and sleeps on each of the eight days, when he is
paid, what his body will not do, what his work asks of him. All of it follows from the diary and the record that are there.

In a record of kingsmere.folk:
    life    for each of the eight days [wake, sleep, [[minute, what, place], ...]]: minutes of the day, which runs from 4:00 to 28:00.
            what: 0 breakfast, 1 dinner (midday), 2 tea. Whoever works at night sleeps from `sleep` to `wake` of the same day, so
            sleep < wake; for everybody else sleep > wake. asleep() below is the rule.
    pay     [how, day]: 'week' a weekday (0 Monday), 'month' a day of the month, 'fortnight' and 'pension' a weekday, 'pocket' a
            weekday, 'none'.
    strain  [body, dullness] of his work, 0..3 each; [0, 0] without work.
    lim     what he has to go gently with: chest heart back ears eyes nerves knees expecting frail small
    civ     [courtesy 0..100, why he has so little of it or '']: how much of what he feels he keeps to himself. Reckoned, never drawn: from
            patience, warmth, neatness, a little pride and less temper, from age, upbringing and trade. The town's middle is 73.
"""
from random import Random

from .persons import rnd
from .works import TITLES

HOME, WORK, SCHOOL, SHOP, LUNCH, PUB, BACK, SEE, MARKET, REST, STATION = range(11)
LIMITS = ('chest', 'heart', 'back', 'ears', 'eyes', 'nerves', 'knees', 'expecting', 'frail', 'small')
PAY = ('none', 'week', 'month', 'fortnight', 'pension', 'pocket')
HEAVY = {'docker', 'stevedore', 'rigger', 'lumper', 'coal', 'stoker', 'platelayer', 'dustman', 'roadman', 'labourer', 'bricklayer', 'scaffolder', 'roofer', 'deckhand', 'drayman', 'plater', 'yard_labour', 'riveter', 'tanner', 'laundress'}
WORKING = {'welder', 'fitter', 'shipwright', 'skipper', 'filleter', 'packer', 'cooper', 'postman', 'milkman', 'gardener', 'park_keeper', 'nurse', 'sister', 'hosp_porter', 'hosp_domestic', 'chambermaid', 'kitchen', 'chef', 'cook_house', 'carpenter', 'plumber', 'decorator', 'care', 'home_help',
           'charwoman', 'baker_b', 'oven', 'butcher_a', 'window', 'sweep', 'groundsman', 'footballer', 'fireman', 'ambulance', 'lorry', 'storekeeper', 'gas_fitter', 'water_eng', 'stagehand', 'machinist_e', 'toolmaker', 'dinner', 'waiter', 'barmaid', 'barman', 'mechanic', 'crane', 'stall', 'ride', 'seaman'}
DULL = {'packer', 'bottling', 'assembler', 'biscuit', 'knitter', 'machinist', 'caller', 'typist', 'tally', 'sorter', 'operator', 'security', 'museum_att', 'usher', 'hosp_office', 'insurance_clerk', 'bank_clerk', 'bookkeeper', 'storekeeper', 'laundress', 'filleter', 'dinner', 'saturday', 'parking'}


def asleep(day, minute):
    """Is he, at a minute of a day of 'life'? The night between two days belongs to the first of them."""
    wake, sleep = day[0], day[1]
    return sleep <= minute < wake if sleep < wake else minute < wake or minute >= sleep


def add(book, days, say=print):
    n = 0
    def manners(k):
        if k not in civ:
            p = book.rows[k]
            up = [o for r, o in p['kin'] if r in ('mother', 'father') and isinstance(o, int) and int(book.rows[o]['b'][:4]) < int(p['b'][:4])]
            civ[k] = courtesy(p, [manners(o)[0] for o in up])
        return civ[k]
    civ = {}
    for k, p in book.rows.items():
        p['civ'] = manners(k)
        p['life'] = [life(book, p, d) for d in range(8)]
        for d in range(8):                                  # early to rise, early to bed: seven hours and a half if the day leaves them
            q, up = p['life'][d], p['life'][(d+1) % 7 if d < 7 else 0][0]
            if q[1] > q[0] and p['life'][(d+1) % 7 if d < 7 else 0][1] > up:
                q[1] = max(min(q[1], up+1440-450), q.pop())
            else:
                q.pop()
            q[2] = [m for m in q[2] if not asleep(q, m[0])]
            for m in q[2]:                                  # a quarter of an hour between the last bite and bed (dat.py rounds to tens)
                if q[1]-15 < m[0] < q[1]:
                    m[0] = q[1]-15
        p['pay'], p['strain'], p['lim'] = pay(p), strain(p), limits(book, p)
        n += sum(len(d[2]) for d in p['life'])
    say(f'{n} meals in a week and a holiday, for {len(book.rows)}')


SERVE = {'shop', 'nursing', 'care', 'teaching', 'policing', 'hotels', 'pubs', 'catering', 'buses', 'railways', 'church', 'council', 'banking', 'insurance', 'telephones', 'law', 'funerals', 'medicine', 'post'}
LOUD = {'docks', 'shipbuilding', 'engineering', 'engines', 'welding', 'building', 'scrap', 'fish', 'the_sea', 'haulage', 'market', 'packing'}
AGG, COU, WAR, TAL, HUM, NEAT, PAT, TRU, PRI, WOR = range(10)


def courtesy(p, seen=()):
    """[0..100, the reason in his life if it is under 45]. seen: his parents', where they are known."""
    t, a = p['tr'], age(p)
    ev = {e[1] for e in p['ev']}
    f = (p.get('field') or [''])[0]
    part = {                                                # what each thing in his life takes away or gives
        'temper': -.47*(t[AGG]-50), 'hard': .37*(t[PAT]-50)+.31*(t[WAR]-50)+.19*(t[NEAT]-50)+.12*(t[PRI]-50),
        'young': -9 if 12 < a < 20 else -4 if a < 13 else 0, 'old': 5 if a > 60 else 0, 'trade': 5 if f in SERVE else 0,
        'noise': -5 if f in LOUD and a > 34 else 0, 'care': -8 if 'care' in ev else 0, 'parted': -4 if 'parents_parted' in ev and a < 40 else 0,
        'drink': -7 if 'drinker' in p['hob'] or 'drinker_h' in p['hob'] else 0, 'idle': -5 if p['st'] == 'idle' and a > 24 else 0,
        'grief': -4 if ev & {'widowed', 'lost_child'} and p['st'] != 'school' and a < 60 else 0, 'court': -5 if ev & {'trial', 'court'} else 0,
        'church': 3 if 'churchgoer' in p['hob'] else 0, 'school': 3 if any(s[0] == 'minster_school' for s in p.get('sch', ())) else 0,
        'home': .22*(sum(seen)/len(seen)-73) if seen else 0}
    v = max(6, min(97, round(70.6+sum(part.values()))))
    if v >= 45:
        return [v, '']
    if part['temper'] < -14 and part['temper'] < part['hard']:              # temper first, unless life has the better reason
        why = 'temper'
    else:
        why = min(('temper', 'hard'), key=part.get)
    worse = min(('care', 'drink', 'court', 'grief', 'idle', 'noise', 'parted'), key=part.get)
    return [v, worse if part[worse] < 0 else 'young' if part['young'] < -5 else why]


def age(p):
    return 1996-int(p['b'][:4])+(p['b'][5:] <= '03-29')


def walk(book, a, b, pace):
    """Minutes on the clock from place to place (weeks.py walks so)."""
    p, q = book.net[a], book.net[b]
    return ((float(p['x'])-float(q['x']))**2+(float(p['z'])-float(q['z']))**2)**.5*1.35/434/pace/60*20


def life(book, p, d):
    """One day: the hours that fit both the man and his diary."""
    rows, a, r = p['wk'][d], age(p), Random(p['k']*8+d+3)
    home = rows[0][1]
    pace = p['pace']
    come = [rows[0][0]]                                     # when he is there, for every row
    for i in range(1, len(rows)):
        come.append(min(rows[i][0]+walk(book, rows[i-1][1], rows[i][1], pace), rows[i+1][0] if i+1 < len(rows) else 1680))
    free = d in (5, 6, 7)

    def at(t):
        i = max(i for i, q in enumerate(rows) if q[0] <= t)
        return i if come[i] <= t else -1                    # -1: on his way

    def home_at(t):
        i = at(t)
        return i >= 0 and rows[i][1] == home
    # ---- the night
    early = 60*(7.4 if a < 5 else 7.2 if a < 13 else 9.6 if a < 20 and free else 7.4 if a < 20 else 8.3 if free and a < 40 else 7.2 if a < 60 else 6.6)+r.gauss(0, 24)
    late = 60*(19.4 if a < 5 else 20.4 if a < 9 else 21.3 if a < 13 else 22.9 if a < 20 else 23.4 if a < 60 else 22.6)+(25 if free and a > 12 else 0)+r.gauss(0, 22)+(p['tr'][9]-50)*.5
    first = rows[1][0] if len(rows) > 1 else 1680
    night = next((i for i, q in enumerate(rows) if q[2] == WORK and q[0] >= 17*60), None)
    if night is not None and (night == len(rows)-1 or come[-1] > 1650 or rows[-1][0] > 1650):
        wake, sleep = int(13*60+r.gauss(20, 30)), int(7*60+r.gauss(10, 15))         # after the shift
        wake = min(wake, first-30) if first > 9*60 else wake
        if first < wake and first > sleep:                  # something of the day before noon: a shorter sleep after it
            wake = max(sleep+60, min(wake, first-25))
    else:
        prep = 25 if a < 13 else 35+25*r.random()+(15 if p['sex'] == 'f' and a > 14 else 0)
        wake = int(max(240, min(early, first-prep)))
        last = max(come[i] for i in range(len(rows)))
        sleep = int(min(1680, max(late, last+25+20*r.random())))
        if sleep <= wake:
            sleep = 1675
    up = (lambda t: sleep <= t < wake) if sleep < wake else (lambda t: t < wake or t >= sleep)
    # ---- what he eats, and where
    meals = []
    out = lambda t, what: meals.append([int(t), what, rows[max(at(t), 0)][1] if at(t) >= 0 else home])
    skips = a > 15 and p['tr'][5] < 38 and rnd('bf', p['k'], d) < .5
    if not skips:
        t = wake+15+20*r.random()
        if home_at(t) or home_at(wake+8):
            out(t if home_at(t) else wake+8, 0)
    dinner = next(((come[i], q[1]) for i, q in enumerate(rows) if q[2] == LUNCH), None)
    if dinner:
        meals.append([int(dinner[0])+4, 1, dinner[1]])
    else:
        t = 12.15*60+45*r.random()+(-10 if a < 12 else 0)
        for _ in range(9):                                  # when he is somewhere, not walking
            i = at(t)
            if i >= 0 and not up(t) and (rows[i][1] == home or rows[i][2] in (WORK, SCHOOL, SEE)):
                out(t, 1)
                break
            t += 20
    t = 17.2*60+60*r.random()-(25 if a < 12 else 0)
    for _ in range(18):
        if home_at(t) and home_at(t+15) and not up(t):
            out(t, 2)
            break
        t += 15
    else:
        for i, q in enumerate(rows):                        # not home before bed: at the bar, or on the shift
            if come[i] > 17*60 and q[2] in (PUB, WORK, SEE, LUNCH) and not up(come[i]+20):
                meals.append([int(come[i])+20, 2, q[1]])
                break
    meals.sort()
    return [wake, sleep, meals, int(min(sleep, max(come)+25)) if sleep > wake else sleep]        # the last: he cannot be in bed before


def pay(p):
    a = age(p)
    if a < 5:
        return ['none', 0]
    if p['st'] in ('school',) and a < 17:
        return ['pocket', 5]
    if p['st'] in ('retired',) or a > 64 and not p.get('job'):
        return ['pension', 0 if rnd('pen', p['k']) < .5 else 3]
    if p.get('job') or p['st'] == 'visitor':
        pay = TITLES[p['job'][1]]['pay'] if p.get('job') else 3
        return ['month', 28 if rnd('pm', p['k']) < .6 else 15] if pay > 3 or pay == 3 and rnd('pw', p['k']) < .5 else ['week', 4]
    if p['st'] in ('idle', 'sick'):
        return ['fortnight', int(rnd('gi', p['k'])*5)]
    return ['week', 1] if a > 17 else ['pocket', 5]         # family allowance on a Tuesday; or what is left of somebody's Friday


def strain(p):
    if not p.get('job'):
        return [0, 0]
    t = p['job'][1]
    return [3 if t in HEAVY else 2 if t in WORKING else 1 if TITLES[t]['look'] not in ('office',) else 0, 3 if t in DULL else 1 if TITLES[t]['pay'] < 3 else 0]


def limits(book, p):
    a, k = age(p), p['k']
    out = [{'deaf': 'ears', 'ulcer': None, 'smoker': None}.get(h, h) for h in p['ill']]
    if a < 7:
        out.append('small')
    if a > 76:
        out.append('frail')
    if a > 57 and rnd('knees', k) < (a-50)/70:
        out.append('knees')
    if a > 66 and rnd('eyes', k) < (a-55)/80:
        out.append('eyes')
    for row in p['mat']:                                    # what this year is about
        m = book.matters[row[0]]
        if m['k'] == 'due' and m['p']['a'] == k:
            out.append('expecting')
        if m['k'] == 'operation' and m['p']['a'] == k:
            word = m['t'].get('op', [''])[0]
            out.append('eyes' if 'catar' in word else 'knees' if 'hip' in word or 'knee' in word else 'back' if 'back' in word else '')
        if m['k'] == 'pension' and m['p']['a'] == k:
            out.append('frail')
    return [q for q in LIMITS if q in out]
