"""Who stands where in a house one can walk into: the posts, by number. A seat of the kinds serve and work may carry one
(room_kit.py, Seat.pad of rooms.trr), and citizens.dat says which one everybody who works in there has. Append only: the numbers
are in files that have been made already.

Under it the houses of the second wave (places_*.py): whose they are, when they are open, and who has to be there. Nobody is made up
for them. The Infirmary, the police, the Courier and the others have had their people since 1905 or so; here some of them get a post
and a roster that keeps it: the same turn all week, five days, two off, whoever had such hours before.
"""
import math
import re
from pathlib import Path

POSTS = ('',            # anybody who works there
         'keeper',      # whose house it is, or who runs it
         'counter', 'kitchen', 'waiter', 'desk', 'nurse', 'doctor', 'porter', 'sergeant', 'constable', 'detective', 'presenter',
         'producer', 'reporter', 'editor', 'photographer', 'usher', 'projection', 'booking', 'guard', 'sorter', 'clerk', 'cleaner',
         'barber', 'stylist')
NUMBER = {name: i for i, name in enumerate(POSTS)}

ALL, WEEK, SIX = '0123456', '01234', '012345'       # days as weeks.py counts them, Monday 0


def turn(many, *spans):
    """So many at once, by the same people all week: ('01234', 9, 17.5), .. on these days from then to then."""
    return many, {int(d): (a, b) for days, a, b in spans for d in days}


def clock(many, night=None):
    """Round the clock in three turns."""
    return [turn(many, (ALL, 6, 14)), turn(many, (ALL, 14, 22)), turn(many if night is None else night, (ALL, 22, 30))]


# key in rooms.trr: firm (works.py HOUSES) or the board over a shop's door; name; trade whose customers come in (works.py TRADES), or '';
# where, in blocks; kinds of door that would do while there is no room; opening hours from Sunday; posts: (post, titles that fit, turns)
HOUSES = {
    'victory_video': dict(firm='Victory Video', name=('Victory Video', '빅토리 비디오'), trade='video', at=(189.8, 201.8), doors=('shop',),
                          hours=[(12, 20)]+[(10, 21)]*4+[(10, 22)]*2,
                          posts=[('keeper', ('shopkeeper', 'manager_shop'), [turn(1, (SIX, 9.75, 18.5))]),
                                 ('clerk', ('assistant',), [turn(1, ('0123', 16.75, 21.2), ('45', 16.75, 22.2), ('6', 11.75, 20.2))])]),
    'penningtons': dict(firm='Pennington Bakers', name=('Pennington Bakers', '페닝턴 빵집'), trade='baker', at=(194.8, 436.3), doors=('shop',),
                        hours=[()]+[(6, 15.5)]*6,
                        posts=[('keeper', ('shopkeeper',), [turn(1, (SIX, 4.1, 14.5))]), ('counter', ('assistant',), [turn(1, (SIX, 5.9, 15.7))]), ('kitchen', ('baker_b',), [turn(1, (SIX, 4.1, 12))])]),
    'tollivers': dict(firm="Tolliver's Toys", name=("Tolliver's Toys", '톨리버 장난감'), trade='toys', at=(200.6, 319.2), doors=('pub', 'shop'),
                      hours=[()]+[(9, 17.5)]*5+[(9, 18)], posts=[('keeper', ('shopkeeper',), [turn(1, (WEEK, 8.75, 17.7), ('5', 8.75, 18.2))])]),
    'brights': dict(firm="Bright's Pharmacy", name=("Bright's Pharmacy", '브라이트 약국'), trade='chemist', at=(195.3, 276.3), doors=('shop',),
                    hours=[()]+[(9, 17.5)]*5+[(9, 17)],
                    posts=[('keeper', ('manager_shop', 'shopkeeper'), [turn(1, (WEEK, 8.75, 17.65), ('5', 8.75, 17.15))]),
                           ('clerk', ('assistant',), [turn(1, (WEEK, 8.9, 17.6), ('5', 8.9, 17.1))])]),
    'bengal': dict(firm='Star of Bengal', name=('Star of Bengal', '스타 오브 벵골'), trade='curry', at=(207.2, 266.6), doors=('shop', 'cafe'), origin=('bengali', 'bangladeshi', 'pakistani', 'punjabi', 'indian'),
                   hours=[(12, 14.5, 17.5, 23.5)]*7,
                   posts=[('keeper', ('shopkeeper',), [turn(1, ('123456', 11.75, 23.75))]), ('waiter', ('waiter',), [turn(2, ('0', 17.25, 23.6), ('23456', 17.25, 23.6))]),
                          ('kitchen', ('chef', 'kitchen'), [turn(1, (ALL, 11.25, 23.6))])]),
    'post_office': dict(firm='post', name=('the Kingsmere Post Office', '킹스미어 우체국'), trade='', at=(231.9, 366.4), doors=('hall', 'office', 'shop'),
                        hours=[()]+[(9, 17.5)]*5+[(9, 12.5)],
                        posts=[('clerk', ('post_clerk',), [turn(3, (WEEK, 8.75, 17.65), ('5', 8.75, 12.65))]), ('sorter', ('sorter',), [turn(1, (SIX, 6, 13.2))])]),
    'booking_hall': dict(firm='rail', name=('Kingsmere Central', '킹스미어 중앙역'), trade='', at=(253.3, 408.1), doors=('station',), alone=True,
                         hours=[(5, 24)]*7,
                         posts=[('booking', ('ticket_rail',), [turn(1, (ALL, 5, 13.5)), turn(1, (ALL, 13.5, 22)), turn(1, (WEEK, 7, 15))]), ('porter', ('porter', 'guard_train'), [turn(1, (ALL, 6, 14)), turn(1, (ALL, 14, 22))])]),
    'buffet': dict(firm='rail', name=('the Refreshment Room', '역 식당'), trade='cafe', at=(269.8, 409.2), doors=('station', 'cafe'), alone=True,
                   hours=[(8, 21)]+[(6, 22)]*6,
                   posts=[('keeper', ('buffet',), [turn(1, (WEEK, 5.75, 14.4))]), ('counter', ('buffet',), [turn(1, (WEEK, 14, 22.2)), turn(1, ('012', 10, 18), ('5', 6, 16), ('6', 7.75, 17))])]),
    'courier_news': dict(firm='courier', name=('the Kingsmere Courier', '킹스미어 쿠리어 신문사'), trade='', at=(290.2, 348.2), doors=('office', 'works'),
                         hours=[(14, 23)]+[(8, 24)]*5+[(9, 17)],
                         posts=[('clerk', ('secretary',), [turn(1, (WEEK, 8.9, 17.6))]), ('editor', ('editor', 'reporter'), [turn(1, (WEEK, 13, 23), ('6', 14, 23))]),
                                ('reporter', ('reporter',), [turn(2, (WEEK, 8.75, 17.25)), turn(1, (WEEK, 14.5, 23), ('6', 14, 22.5)), turn(1, ('5', 9, 17))]),
                                ('photographer', ('photographer',), [turn(1, (WEEK, 10, 18), ('5', 9, 17))])]),
    'radio_971': dict(firm='radio', name=('Radio Kingsmere', '라디오 킹스미어'), trade='', at=(261.3, 353.8), doors=('office', 'works'),
                      hours=[(6, 24)]*7,
                      posts=[('presenter', ('presenter',), [turn(1, (WEEK, 5.75, 10.5)), turn(1, (WEEK, 10.4, 15.5)), turn(1, (WEEK, 15.4, 20)), turn(1, (WEEK, 19.9, 24.2)), turn(1, ('56', 8, 14))]),
                             ('producer', ('producer_r',), [turn(1, (WEEK, 5.75, 13)), turn(1, (WEEK, 13, 20)), turn(1, ('3456', 17, 24.2))]), ('clerk', ('secretary',), [turn(1, (WEEK, 9, 17.1))])]),
    'police_desk': dict(firm='police', name=('the police station', '경찰서'), trade='', at=(260.0, 316.0), doors=('hall', 'office'),
                        hours=[(4, 28)]*7,
                        posts=[('sergeant', ('sergeant',), clock(1)), ('constable', ('constable',), clock(2, 1)), ('detective', ('detective',), [turn(1, (WEEK, 9, 18))]),
                               ('clerk', ('secretary', 'constable'), [turn(1, (WEEK, 8.75, 17.1))])]),
    'casualty': dict(firm='infirmary', name=('the Infirmary', '시립 병원'), trade='', at=(277.1, 327.7), doors=('hall', 'office'),
                     hours=[(4, 28)]*7,
                     posts=[('desk', ('hosp_office',), clock(1)), ('nurse', ('nurse', 'sister'), clock(2)), ('doctor', ('doctor',), clock(1)), ('porter', ('hosp_porter',), clock(1))]),
    'grand_hotel': dict(firm='grand', name=('the Grand Hotel', '그랜드 호텔'), trade='', at=(335.8, 112.6), doors=('hall', 'office', 'pub'),
                        hours=[(4, 28)]*7,
                        posts=[('desk', ('hotel_recep', 'barman'), [turn(1, (ALL, 7, 15)), turn(1, (ALL, 15, 23)), turn(1, (WEEK, 9, 17)), turn(1, (ALL, 23, 31))]),
                               ('porter', ('hotel_porter',), [turn(1, (ALL, 7, 15)), turn(1, (ALL, 15, 23))]), ('waiter', ('waiter',), [turn(2, (ALL, 7, 15)), turn(2, (ALL, 14.75, 23))])]),
    'sovereign': dict(firm='sovereign', name=('the Sovereign', '소버린 극장'), trade='', at=(209.8, 178.0), doors=('hall', 'office', 'shop', 'pub'),
                      hours=[(13.5, 23)]*7,
                      posts=[('counter', ('box_office', 'usher'), [turn(2, (ALL, 13.25, 22.4))]), ('usher', ('usher',), [turn(2, (ALL, 13.4, 23.1))])]),
}


def doors(sec_rows, net, kinds, taken=()):
    """{('r', house): place}: by the rooms of the city file, else the nearest door of its kind that nobody else has."""
    import numpy as np
    known = {r['name'].decode(): int(r['place']) for r in sec_rows if 0 <= r['place'] < len(net)}
    out, used = {}, set(taken)
    for name, h in HOUSES.items():
        if name in known:
            out['r', name] = known[name]
            used.add(known[name])
    for name, h in HOUSES.items():
        if ('r', name) in out:
            continue
        pool = np.flatnonzero(np.isin(net['kind'], [kinds.index(k) for k in h['doors']]))
        d = np.hypot(net['x'][pool]/1024-h['at'][0], net['z'][pool]/1024-h['at'][1])
        got = next((int(pool[i]) for i in np.argsort(d) if int(pool[i]) not in used), int(pool[int(d.argmin())]))
        out['r', name] = got
        used.add(got)
    return out


def residents(T):
    """Miss Tolliver; and two who live in the Grand Hotel: ROOMS' texts name them. They have lived somewhere in the town until then, alone and without children;
    from now on their name and their room are these, and their hours by the fire. {number of a person: his hours, as written.py has them}"""
    out = {}
    fixed = getattr(T, 'fixed', set())
    # Miss Tolliver, whose name is over the toyshop: whoever had a shop of her own from the war to the sixties, has nobody, and is looked after now.
    toys = next(k for k, e in T.E.items() if e.prem >= 0 and T.site.get(k) == [('p', e.prem)] and any(T.P[n].key == 'toy_n' for n in e.staff))
    old = [p for p in T.P if p.here and not p.died and p.sex == 'f' and p.born < 1916 and not p.kids and not p.mates and p.n not in fixed and p.jobs and p.jobs[-1][1] == 'shopkeeper' and p.jobs[-1][2] < 1950 and 1964 < p.jobs[-1][3] < 1975]
    if old:
        p = min(old, key=lambda p: p.born)
        T.was = {p.n: f'{p.g} {p.s} {p.born}.{p.day}'}
        shop = p.jobs[-1][0]
        for z in p.fa, p.mo:
            if z >= 0 and T.P[z].s == p.s and z not in fixed:
                T.P[z].s = 'Tolliver'
        p.g, p.s = 'Adelaide', 'Tolliver'
        T.ko[p.org, 'f', 'Adelaide'], T.ko[p.org, 's', 'Tolliver'] = '애들레이드', '톨리버'
        p.jobs = [(toys, 'assistant' if t != 'shopkeeper' else t, a, min(b, 1967), why) for key, t, a, b, why in p.jobs if a < 1967]
        p.ev = [(1967 if what == 'retired' else y, what, {**d, **({'e': toys} if 'e' in d else {}), **({'n': 1967-p.jobs[-1][2]} if what == 'retired' else {})}) for y, what, d in p.ev]
        T.fixed = fixed = set(fixed) | {p.n}
    for g, gk, s, sk, sex, room, since, a, b, hours in (
            ('Honor', '아너', 'Loveday', '러브데이', 'f', 12, 1974, 74, 86, (('0123456', 10.3, 11.6), ('0123456', 15.1, 17.4))),
            ('Ambrose', '앰브로즈', 'Dunn', '던', 'm', 31, 1988, 70, 82, (('0123456', 9.2, 9.8), ('0123456', 20.6, 22.2)))):
        pool = [p for p in T.P if p.here and not p.died and p.n not in fixed and not p.key and p.sex == sex and a <= p.exact() <= b and p.hh is not None and len(p.hh.who) == 1 and not p.kids and p.job is None
                and p.org == 'british' and not any(T.P[z[0]].n in fixed for z in p.mates) and (sex == 'm' or any(z[4] == 'd' and z[2] < since for z in p.mates)) and not any(not z[2] for z in p.mates)]
        p = max(pool, key=lambda p: (p.status, p.n))
        for z in p.mates:                                   # her husband's name is hers
            if sex == 'f' and T.P[z[0]].s == p.s:
                T.P[z[0]].s = s
        T.was = getattr(T, 'was', {})
        T.was[p.n] = f'{p.g} {p.s} {p.born}.{p.day}'
        p.g, p.s = g, s
        T.ko[p.org, 'm' if sex == 'm' else 'f', g], T.ko[p.org, 's', s] = gk, sk
        T.U[p.hh.unit][8] = None
        T.U.append(['over', 3.2, 2, 1903, 9999, ('g', room), 335.8, 112.6, p.hh])
        p.hh.unit, p.hh.since = len(T.U)-1, since
        p.homes = [z for z in p.homes if z[1] < since]+[(p.hh.unit, since, 'own')]
        T.fixed = fixed = set(fixed) | {p.n}
        out[p.n] = [(d, a_, b_, ('r', 'grand_hotel')) for d, a_, b_ in hours]
    return out


def firm_of(T, house):
    """The employer it belongs to: a firm by its key, a shop by the board nearest to it."""
    h = HOUSES[house]
    if h['firm'] in T.E:
        return h['firm']
    own = sorted((math.hypot(e.x-h['at'][0], e.z-h['at'][1]), k) for k, e in T.E.items() if e.kind == 'shop' and e.en == h['firm'] and k.startswith('s'))
    # A branch with nobody to run it is run from the next one: the nearest of the name that has somebody for every post.
    full = lambda k: all(any(title in titles for n, title in T.E[k].staff.items() if T.P[n].here and not T.P[n].died) for _, titles, _ in h['posts'])
    from_there = lambda k: 'origin' not in h or any(T.P[n].org in h['origin'] for n, title in T.E[k].staff.items() if title == 'shopkeeper')
    good = [k for far, k in own if full(k) and far < own[0][0]+60]
    return next((k for k in good if from_there(k)), good[0] if good else own[0][1]) if own else None


def move(T, bound):
    """Their people go in by the door of the room: those of a firm that has it to itself all of them, else only who has a post there."""
    for name, h in HOUSES.items():
        key = firm_of(T, name)
        if key is None or h.get('alone'):
            continue
        for ref in T.site.get(key, ()):
            bound[ref] = bound['r', name]


# How near somebody's hours were to a turn: the middle of the day he has always worked.
MIDDLE = {'early': 10, 'late': 18, 'night': 26, 'office': 13, 'day7': 12, 'day8': 12, 'day9': 13, 'shop': 13, 'evening': 20, 'evening_split': 17, 'pub_eve': 21, 'radio': 12, 'dawn': 8, 'pt_am': 11, 'museum': 13}
HOURS = ((10.5, 'early'), (15, 'day9'), (20, 'late'), (99, 'night'))


def rosters(F, minders=(), settled=()):
    """{number of a person: (house, post, {day: (from, to)})}. minders: whoever has to be at the school gate is asked last; settled: whose
    hours are what is on his mind, and stay as they are."""
    T, out = F.T, {}
    folk = {}
    # alone with small ones: there is no evening, night or early turn for him
    tied = lambda p: any(k.exact() < 8 for k in p.hh.who) and not any(q is not p and 18 <= q.exact() < 82 for q in p.hh.who)
    for p in F.L:
        if p.job and p.exact() >= 18 and p.n not in getattr(F, 'stops', {}):
            folk.setdefault(p.job[0], []).append(p)
    short = []
    for name, h in HOUSES.items():
        own = folk.get(firm_of(T, name), [])
        for post, titles, turns in h['posts']:
            pool = [p for p in own if p.job[1] in titles and p.n not in out]
            for many, days in turns:
                slots = sum(1 for _ in days)*many
                middle = sum(sum(s) for s in days.values())/2/len(days)
                want = max(many, math.ceil(slots/5))
                if post == 'editor' or name == 'buffet' and post == 'keeper':      # the one who has been there longest
                    pool.sort(key=lambda p: (p.job[2], p.n))
                else:
                    off = lambda p: abs(MIDDLE.get(F.hours.get(p.n), 13)-middle)
                    by_day = all(a > 8.4 and b < 17.3 for a, b in days.values())
                    pool = [p for p in pool if (p.n not in settled or off(p) < 4) and (by_day or not tied(p))]
                    pool.sort(key=lambda p: (titles.index(p.job[1]), p.n in minders, off(p) > 5, not p.key, off(p), p.n))         # whoever has a life written by hand first
                team, pool = pool[:want], pool[want:]
                got = {p.n: {} for p in team}
                for i, d in enumerate(sorted(days)):
                    free = sorted(team, key=lambda p: (len(got[p.n]), (team.index(p)-i) % len(team)))
                    free = [p for p in free if len(got[p.n]) < (6 if len(team) < want or want == many else 5)]
                    for p in free[:many]:
                        got[p.n][d] = days[d]
                    if len(free) < many:
                        short.append((name, post, d, many-len(free)))
                for p in team:
                    if got[p.n]:
                        out[p.n] = name, post, got[p.n]
                        if abs(MIDDLE.get(F.hours.get(p.n), 13)-middle) > 4:                      # then his hours are these from now on
                            F.hours[p.n] = next(w for top, w in HOURS if middle < top)
    return out, short


# ---------------------------------------------------------------------------------------------------- the market
def pitches():
    """[(trade, {weekday: (from, to)})] of the first pitches, by src/city_market_plan.h: its plan, its days, and whom it is too far for
    on a day that is no market day. Whether somebody is ill or the van will not start is settled there, day by day."""
    text = (Path(__file__).resolve().parents[3]/'src'/'city_market_plan.h').read_text(encoding='ascii')
    names = re.search(r'enum Trade[^{]*\{ Nobody = -1, ([^}]*), Trades \}', text)[1].split(', ')
    plan = re.search(r'kPlan\[\] = \{([^}]*)\}', text)[1].split(', ')
    bits = {'kMon': 1, 'kTue': 2, 'kWed': 4, 'kThu': 8, 'kFri': 16, 'kSat': 32}
    body = re.sub(r'//[^\n]*', '', re.search(r'kDays\[Trades\] = \{(.*?)\};', text, re.S)[1])
    days = [sum(bits[w.strip()] for w in q.split('|')) for q in body.split(',') if q.strip()]
    assert len(days) == len(names) and all(t in names for t in plan)

    def mix(x):
        x &= 0xffffffff
        x = (x ^ x >> 16)*0x7feb352d & 0xffffffff
        x = (x ^ x >> 15)*0x846ca68b & 0xffffffff
        return x ^ x >> 16
    out = []
    for n in range(PITCHES):
        trade = plan[n % len(plan)]
        far = (mix(mix(n*7919+3)) & 0xffffff)/16777216. > .62
        week = {}
        for w in range(6):
            market = w in (2, 4, 5)
            if days[names.index(trade)] >> w & 1 and (market or not far):
                week[w] = (6.1 if market else 7., (14.7 if trade == 'Fish' else 15.6 if trade == 'Bread' else 16.5)-(0 if market else 1))
        out.append((trade, week))
    return out


PITCHES = 33                                        # the stalls of the city file, counted along the rows (city_market.cpp)
STALL = 'stall'


def market(F, net, stands, kinds):
    """({number of a person: (place, {day: (from, to)})}, [[keeper, helper or None]] by pitch). stands: where the stalls are, in blocks, in the
    order they are counted in; whoever wrote down what he sells sells that."""
    import numpy as np
    folk = [p for p in F.L if p.job and p.job[0] == 'market']
    keep, help_ = [p for p in folk if p.job[1] == STALL], [p for p in folk if p.job[1] != STALL]
    own = pitches()
    pool = np.flatnonzero(net['kind'] == kinds.index('stall'))
    near = lambda u, v: int(pool[int(np.hypot(net['x'][pool]/1024-u, net['z'][pool]/1024-v).argmin())])
    who, out = [[None, None] for _ in own], {}
    said = {'stall_pp': 'Crockery', 'stall_v': 'Fruit'}
    first = [(n, p) for p in keep if p.key in said for n in [next(i for i, (t, _) in enumerate(own) if t == said[p.key] and who[i][0] is None)] if not who[n].__setitem__(0, p)]
    left = [p for p in keep+help_ if p not in [p for _, p in first]]
    # What suits whom: flowers a woman, records whoever is young, books and tools whoever is not, the rest as it comes.
    fits = {'Flowers': lambda p: (p.sex != 'f', -p.exact()), 'Records': lambda p: p.exact(), 'Books': lambda p: -p.exact(), 'Tools': lambda p: (p.sex != 'm', -p.exact()),
            'Cloth': lambda p: (p.org not in ('punjabi', 'bengali', 'pakistani', 'indian', 'gujarati'), p.sex != 'f', p.n), 'Fish': lambda p: (p.sex != 'm', p.n)}
    order = sorted(range(len(own)), key=lambda n: (own[n][0] not in fits, -len(own[n][1]), n))
    for n in order:
        if who[n][0] is None and left:
            pool_ = [p for p in left if p.job[1] == STALL] or left
            p = min(pool_, key=fits.get(own[n][0], lambda p: p.n))
            who[n][0] = p
            left.remove(p)
    for n, (trade, week) in enumerate(own):             # a second pair of hands on a Saturday
        if trade in ('Fruit', 'Veg', 'Fish') and left:
            who[n][1] = left.pop(0)
    for n, (trade, week) in enumerate(own):
        for k, p in enumerate(who[n]):
            if p is not None:
                out[p.n] = near(*stands[n]) if n < len(stands) else int(pool[n % len(pool)]), dict(week) if not k else {d: v for d, v in week.items() if d in (4, 5)}
    return out, [[p.n if p is not None else None for p in q] for q in who]
