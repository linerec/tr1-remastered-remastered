"""The people of Kingsmere: python -B -I run.py citizens COMMAND, with the city environment (README.md).

    survey CITY.trc EDGE.npy      freezes the town the lives are told in (folk/plan.json): only when streets change for good
    build CITY.trc FOLDER         ninety years, then kingsmere.folk (for laras_home/world) and citizens.dat (for the game)
    check FOLDER                  contradictions and the distribution tables of what build made
    dump FOLDER [ko|en] k04217 .. a person to read; "some 5" takes that many by lot
    talk FOLDER [ko|en] k04217 [day 40] [hour 14.5] QUESTION ..     what he says without a model; day 0 is 29 March 1997
    prompt FOLDER [ko|en] k04217 [day 40] [hour 14.5] QUESTION      what a model would be sent for that
    web FOLDER [ko] k04217 ..     who he is to whom, what he feels for them and why; "web FOLDER stances" for the test

folk/atlas.py the town, works.py who gives work, lives.py the years, persons.py traits and friends, cares.py what is on
their minds, weeks.py the timetable, written.py the people written by hand (folk/written/*.txt), book.py both files.
A later city file needs build only: numbers and lives stay (folk/ledger.json), doors move.
"""
import json
import pickle
import struct
import sys
import time
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent/'world')]
from folk import atlas, book, cares, check, lives, needs, persons, posts, rooms, visitors, weeks, written  # noqa: E402

DOORS = ('home', 'shop', 'office', 'pub', 'cafe', 'works', 'school', 'church', 'station', 'hall')


def over_doors(sec, net):
    """{place: the board over it in this file}, and whether the names of the houses one can walk into are theirs alone in it (rooms.OTHERS)."""
    signs = atlas.boards(sec)
    out = {}
    if len(signs):
        for i in np.flatnonzero(np.isin(net['kind'], [atlas.KINDS.index(k) for k in ('shop', 'pub', 'cafe')])):
            d = np.hypot(signs[:, 0]-net['x'][i]/atlas.S, signs[:, 1]-net['z'][i]/atlas.S)
            k = int(d.argmin())
            if d[k] < 1.5:
                out[int(i)] = atlas.SIGNS[int(signs[k, 2])][0]
    return out, len(signs) > 0 and sum(n == 'Pennington Bakers' for n in out.values()) <= 2


def bind(plan, net, but=(), over=None, alone=False):
    """{('h', i) or ('p', i): place in this file}. The same kind near by, else the nearest door; but: doors that are somebody's own
    (the houses one can walk into), or the Infirmary would clock on in the library. A shop with a name goes to a door with that board (over),
    if there is one in its street."""
    x, z, kind = net['x']/atlas.S, net['z']/atlas.S, net['kind']
    free = ~np.isin(np.arange(len(kind)), list(but))
    pool = {k: np.flatnonzero(free & (kind == atlas.KINDS.index(k))) for k in atlas.KINDS}
    door = np.flatnonzero(free & (kind <= atlas.KINDS.index('hall')))
    out, far = {}, 0
    rows = [(('h', i), 'home', h[1], h[2]) for i, h in enumerate(plan['homes'])]+[(('p', i), p[0], p[2], p[3]) for i, p in enumerate(plan['premises'])]
    had = {}                                                # shops, pubs and tables: a door each while there are doors
    named = {}
    for q, name in (over or {}).items():
        if free[q]:
            named.setdefault(name, []).append(q)
    named = {k: np.array(v) for k, v in named.items()}
    for key, k, u, v in rows:
        name = plan['premises'][key[1]][6] if key[0] == 'p' else ''
        same = named.get(rooms.OTHERS.get(name, (name,))[0] if alone and not rooms.has_room(name, u, v) else name, pool['shop'][:0]) if name else pool['shop'][:0]
        for some, most in ((same, 26.), (pool[k], 6.), (pool[k] if k in ('shop', 'pub', 'cafe') else pool[k][:0], 40.), (door, 1e9)):
            if len(some):
                d = np.hypot(x[some]-u, z[some]-v)
                if k in ('shop', 'pub', 'cafe'):
                    d = d+np.array([30.*had.get(int(q), 0) for q in some])
                j = int(d.argmin())
                if d[j] < most:
                    out[key] = int(some[j])
                    had[out[key]] = had.get(out[key], 0)+1
                    far += d[j] > 6
                    break
    return out, far


def stalls(sec, city):
    """Where the stalls of the square stand, in blocks, counted along the rows as city_market.cpp counts them."""
    from pack import THING
    names = [q.decode() for q in sec[b'PNAM'].split(b'\0')] if b'PNAM' in sec else []
    if 'stall' not in names:
        return []
    t = np.frombuffer(sec[b'THNG'], THING)
    with open(city, 'rb') as f:
        first = struct.unpack_from('<6I', f.read(32), 8)[3]
    t = t[t['mesh'] == first+names.index('stall')]
    x, z = t['p'][:, 0], t['p'][:, 2]
    return [(float(x[i])/1024, float(z[i])/1024) for i in np.argsort(x*.83+z*2.9)]


def make(city, say=print, people=9000):
    t = time.time()
    plan = rooms.boards(atlas.load())
    sec = atlas.sections(city)
    net = atlas.places(sec)
    inside = rooms.doors(sec, net, atlas.KINDS)
    inside.update(posts.doors(np.frombuffer(sec[b'ROOM'], rooms.ROW) if b'ROOM' in sec else (), net, atlas.KINDS, inside.values()))
    over, alone = over_doors(sec, net)
    bound, far = bind(plan, net, inside.values(), over, alone)
    bound.update(inside)
    say(f'{"the rooms of the file" if b"ROOM" in sec else "no rooms in the file: the nearest doors instead"}')
    say(f'{len(net)} places, {len(bound)} doors bound, {far} of them moved')
    hand = written.read(plan, say)
    town = lives.Town(plan, say=say, people=people-hand.count, reserved=hand.reserved, seats=hand.seats).run()
    hand.move_in(town)
    lives.exchange(town, hand.n['orr_k'].job[0], posts.firm_of(town, 'victory_video'))
    if alone:
        rooms.rename(town)
    say(f'{rooms.follow(town, bound, over)} shops go by the board of the door they have in this file')
    at_the_grand = posts.residents(town)
    say(f'{lives.right_titles(town)} too old or too young for what they did do something else')
    say(f'{lives.right_boards(town)} boards with another name over the door')
    posts.move(town, bound)
    say(f'{time.time()-t:.0f} s lives')
    folk = persons.Persons(town, say=say, written=hand.rows)
    hand.know(folk)
    mind = cares.Cares(folk, busy=hand.busy, say=say)
    say(f'{time.time()-t:.0f} s persons and cares')
    folk.stands, folk.pitch = posts.market(folk, net, stalls(sec, city), atlas.KINDS)
    nights = {n for n, L in mind.M.has.items() if any(mind.M.list[z[0]]['k'] == 'nights' and z[1] == 'a' for z in L)}
    folk.stops = {**at_the_grand, **{hand.n[s].n: q['at_'] for s, q in hand.cast.items() if q.get('at_')}}
    folk.roster, short = posts.rosters(folk, {p.n for p in folk.L if p.sex == 'f' and 'smallkid' in folk.tags[p.n]}, nights)
    say(f'{len(folk.roster)} have a post in {len(posts.HOUSES)} houses; nobody for '+(', '.join(sorted({f"{a} {b}" for a, b, *_ in short})) or 'none'))
    days = weeks.Weeks(folk, net, bound, say=say)
    say(f'{time.time()-t:.0f} s weeks')
    b = book.Book(folk, mind, days, net, bound, hand.rows, say=say)
    hand.finish(b)
    visitors.Visitors(b, days, say=say)
    needs.add(b, days, say=say)
    say(f'{time.time()-t:.0f} s records')
    return b


def main(args):
    sys.stdout.reconfigure(encoding='utf8', errors='replace')           # whatever the output goes to
    if args[:1] == ['survey']:
        plan = atlas.survey(args[1], args[2])
        atlas.save(plan)
        print(len(plan['streets']), 'streets', len(plan['homes']), 'houses', len(plan['premises']), 'other doors')
    elif args[:1] == ['build']:
        out = Path(args[2])
        b = make(args[1])
        b.save(out/'kingsmere.folk')
        b.save_ledger()
        from folk import dat
        size = dat.write(b, out/'citizens.dat')
        print((out/'kingsmere.folk').stat().st_size, 'bytes for the companion,', size, 'for the game')
        return check.run(out)
    elif args[:1] == ['check']:
        return check.run(Path(args[1]))
    elif args[:1] == ['dump']:
        from townsfolk import sheets
        folk = sheets.Folk(Path(args[1])/'kingsmere.folk')
        rest = args[2:]
        lang = rest.pop(0) if rest and rest[0] in ('ko', 'en') else 'ko'
        if rest[:1] == ['some']:
            import random
            r = random.Random(int(rest[2]) if len(rest) > 2 else 5)
            rest = ['k%05d' % r.randrange(folk.n) for _ in range(int(rest[1]))]
        for k in rest:
            print(folk.page(int(k.lstrip('k')), lang))
            print()
    elif args[:1] == ['web']:
        from townsfolk import relations, sheets
        folk = sheets.Folk(Path(args[1])/'kingsmere.folk')
        web = relations.Web(folk)
        if args[2:3] == ['stances']:                        # for city_citizens_test: the same sums in both languages
            import random
            r = random.Random(97)
            with open(Path(args[1])/'stances.txt', 'w', newline='\n') as f:
                for _ in range(4000):
                    a, day = r.randrange(folk.n), r.randrange(87, 365)
                    near = sorted({y for _, y in web.of[a]})
                    b = r.choice(near) if near and r.random() < .9 else r.randrange(folk.n)
                    if a != b:
                        print(a, b, day, *web.stance(a, b, day), file=f)
                    fig = r.choice(relations.figures.FIGURES) if r.random() < .6 else relations.figures.FIGURES[0]
                    print(a, -1-fig.id, day, *web.regard(a, fig, day), file=f)
            return 0
        for k in args[3:] if args[2:3] == ['ko'] else args[2:]:
            k, i = int(k.lstrip('k')), 1 if args[2] == 'ko' else 0
            lang = ('en', 'ko')[i]
            print(folk.full(k, lang))
            for q in web.facts(k):
                feel = web.stance(k, q.to) if isinstance(q.to, int) else None
                name = relations.named(feel) if feel else None
                print(f'    {q.rel:24} {folk.full(q.to, lang):24} {web.says(k, q, lang)} | {" ".join(map(str, feel or ()))} {name[1][i] if name else ""} | {q.knows} {web.why(k, q, lang)}')
    elif args[:1] in (['talk'], ['prompt']):
        from townsfolk import city
        town, rest = city.City(Path(args[1])/'kingsmere.folk'), args[2:]
        lang = rest.pop(0) if rest and rest[0] in ('ko', 'en') else 'ko'
        k, when = int(rest.pop(0).lstrip('k')), {'day': 0., 'hour': 14.}
        while rest and rest[0] in when:
            name = rest.pop(0)
            when[name] = float(rest.pop(0))
        minute = int(when['day'])*1440+int(when['hour']*60)
        for i, q in enumerate(rest):
            if args[0] == 'talk':
                print('>', q)
                print(town.answer(k, minute+i, lang, q))
            else:
                print('\n\n'.join(town.prompt(town.scene(k, minute, lang, q))))
    else:
        print(__doc__)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
