"""Everybody's week: seven days and one for the school holidays, in the places of the city file.

A day is a list of departures: [minute, place, purpose, flags, leader or -1, followers]. The clock runs twenty times as
fast as legs do, so a walk across town takes an hour or two of it, and everything here reckons with that. Who goes with
whom has the same line in his own day, led. Closed doors stay shut and small children go with somebody.
"""
import math
from random import Random

import numpy as np

from . import outings, posts
from .atlas import KINDS, S
from .persons import CLUBS, rnd
from .rooms import ROOMS, room_of, shift as room_shift
from .works import HOUSES, TITLES, TRADES

RATE = 20.
BUS, WAIT, CAR = 7.5, .11, 8.5                # metres a second with the stops in between; hours of the clock at the stop: twenty seconds of a pair of legs
HOME, WORK, SCHOOL, SHOP, LUNCH, PUB, BACK, SEE, MARKET, REST, STATION = range(11)
INSIDE = 1                          # whatever the place is, he is not to be seen there
MON, SAT, SUN, HOL = 0, 5, 6, 7
OPEN_PUB = (11., 23.)
FOOD = {'grocer': 7, 'baker': 5, 'butcher': 3, 'greengrocer': 4, 'newsagent': 5, 'chemist': 3, 'dairy': 1.5, 'deli': 2, 'hardware': 1.5, 'cleaner': 1, 'cobbler': 1, 'bank': 1.5, 'books': 1, 'wool': 1, 'shoes': 1, 'outfitter': 1.5, 'furnisher': .8, 'records': 1,
        'toys': 1, 'florist': 1, 'second_hand': 1, 'cycles': .5, 'video': .6, 'photo': .6, 'cakes': 2, 'electrical': .7, 'fabric': .7, 'optician': .4, 'jeweller': .4, 'antiques': .5, 'gallery': .3, 'maps': .2, 'pianos': .2, 'leather': .4, 'tackle': .5, 'chandler': .4, 'travel': .5}
EAT = {'cafe': 5, 'baker': 4, 'chippy': 3, 'cakes': 2, 'deli': 2, 'ices': 1}
SHIFT = {'early': (6, 14), 'late': (14, 22), 'night': (22, 30), 'day7': (7.5, 16), 'day8': (8, 16.5), 'day9': (9, 17.25), 'office': (8.75, 17.25), 'school': (8.5, 16), 'school_care': (7.25, 16.75), 'dinner': (11.25, 13.75), 'dawn': (5, 12.5), 'dawn_day': (6, 13.5), 'baker': (4.75, 12.5),
         'fishing': (4.5, 15), 'library': (9.25, 17.5), 'museum': (9.75, 17.25), 'pub_eve': (18.75, 23.6), 'evening': (17.5, 22.75), 'lorry': (6, 15.5), 'training': (9.75, 13), 'radio': (8, 16), 'ferry': (7, 19), 'cleaner': (17.5, 20.5), 'pt_am': (8.75, 12.75), 'market': (6, 16), 'church': (8.5, 17)}
# Whose work is from door to door, or here and there about the town; and who is sent out on errands.
ROUND = {'postman', 'milkman', 'dustman', 'window', 'insurance_agent', 'estate_neg', 'constable', 'warden', 'park_keeper', 'gardener', 'roadman', 'home_help', 'midwife', 'gas_fitter', 'phone_eng', 'plumber', 'electrician', 'decorator', 'social', 'sweep', 'surveyor', 'detective',
         'water_eng', 'roofer', 'carpenter', 'driving_i', 'rent', 'reporter', 'photographer', 'charwoman', 'clergy', 'fitter_tv', 'bricklayer', 'musician', 'vet', 'gp', 'estate', 'sergeant'}
ERRAND = {'shipping_clerk', 'port_office', 'legal_sec', 'secretary', 'typist', 'bank_clerk', 'bookkeeper', 'council_clerk', 'tally', 'yard_office', 'assistant', 'shopkeeper', 'hotel_porter', 'chef', 'cook_house', 'barman', 'storekeeper', 'insurance_clerk', 'printer', 'planner', 'curator', 'caretaker_s', 'manager_shop', 'customs', 'saturday', 'hosp_office', 'post_clerk', 'solicitor'}
# Work that goes on when the offices are shut.
ALWAYS = {'early', 'late', 'night', 'pub', 'pub_eve', 'taxi', 'ferry', 'evening', 'evening_split', 'church'}


class Weeks(outings.Outings):
    def __init__(self, folk, net, bound, say=lambda *a: None):
        """net: the records of WPLC; bound: {('h', i) or ('p', i): place}."""
        self.F, self.T, self.P, self.say = folk, folk.T, folk.P, say
        self.x, self.z = net['x']/S, net['z']/S
        self.kind = net['kind']
        self.room = net['room']
        self.bound = bound
        self.link = net['link']
        self.by_kind = {k: np.flatnonzero(self.kind == i) for i, k in enumerate(KINDS)}
        self.trade_at = {}
        pr = self.T.plan['premises']
        rows = [(self.bound['p', i], p[7], p[6]) for i, p in enumerate(pr) if p[0] in ('shop', 'pub', 'cafe') and p[7] and p[7] != 'tables' and ('p', i) in bound]
        for place, trade, sign in rows:
            self.trade_at[place] = trade
        for name, (_, _, trade, _, _, hours) in ROOMS.items():
            if trade:
                self.trade_at[bound['r', name]] = trade
        for name, h in posts.HOUSES.items():
            if h['trade'] and ('r', name) in bound:
                self.trade_at[bound['r', name]] = h['trade']
        self.stands = getattr(folk, 'stands', {})
        self.roster, self.stops = getattr(folk, 'roster', {}), getattr(folk, 'stops', {})
        self.shops = [q for q in sorted(self.trade_at) if self.trade_at[q] in FOOD]
        self.eats = [q for q in sorted(self.trade_at) if self.trade_at[q] in EAT]
        self.pubs = [q for q in sorted(self.trade_at) if self.trade_at[q] == 'pub']
        self.heart = self.near(198, 294, ('stall', 'bench', 'shop'))[0]
        self.steps = np.concatenate([self.by_kind[k] for k in ('bench', 'grass', 'quay', 'post', 'phone', 'news')])
        self.sights_ = np.concatenate([self.by_kind[k] for k in ('monument', 'quay', 'cafe')])
        self.airings = np.concatenate([self.by_kind[k] for k in ('bench', 'grass', 'quay', 'monument', 'cafe')])
        self.turns = np.concatenate([self.by_kind[k] for k in ('bench', 'grass', 'quay', 'stall', 'post', 'phone', 'news')])
        self.beat = np.concatenate([self.by_kind[k] for k in ('shop', 'office')])
        self.rests = np.concatenate([self.by_kind[k] for k in ('bench', 'grass', 'quay')])
        mine = [bound['r', name] for name, q in ROOMS.items() if q[2]]+[bound['r', name] for name, h in posts.HOUSES.items() if h['trade'] and ('r', name) in bound]
        self.inside = {id(pool): [q for q in mine if q in set(pool)] for pool in (self.pubs, self.eats, self.shops)}
        self.pace = {p.n: self.step(p) for p in folk.L}
        self.sent = [int(q) for q in self.by_kind['post']]+[q for q in self.shops if self.trade_at[q] in ('bank', 'hardware', 'newsagent')]      # stamps, change, a hinge
        self.sent_far = self.sent+[int(q) for q in self.by_kind['office'][::3]]
        self.halts = [int(q) for q in self.by_kind['stop'] if self.link[q] >= 0]
        self.buses, self.rides, self.halt_of = {}, {}, {}
        self.full = {}                                      # (place, day, hour): how many are on that bench by then
        self.homes = {p.n: self.home_of(p) for p in folk.L}
        self.spots()
        self.local, self.about_, self.likes_ = {}, {}, {}
        self.day = {}               # (n, d): list
        self.minder = {}            # household: who has the little one by day
        self.meet = {}              # n: [(weekday, hour, what, others)] for the sheet
        self.phase = {}
        self.venues()
        self.plan_dates()
        for h in self.T.H:
            if h.who and h.who[0].n in self.homes:
                self.household(h)
        self.keep_dates()
        self.special()
        self.put_right()
        for rows in self.day.values():
            for q in rows:
                q[3] &= INSIDE
        taken = self.by_bus()
        say(f'{taken} rides on the bus in fifteen kinds of days; most lines of a day {max(len(v) for v in self.day.values())}, {getattr(self, "left_out", 0)} did not fit')
        say(f'{sum(self.there.values())//4} hours of guests in the new houses a week; went out together: '+', '.join(f'{k} {v}' for k, v in sorted(self.kept.items()))
            + '; '+'; '.join(f'{k}: '+', '.join(f'{a} {b}' for a, b in v.items()) for k, v in self.sp.items()))

    # ------------------------------------------------------------------------------------------------ ground
    def step(self, p):
        a, t = p.exact(), rnd('pace', p.n)
        lo, hi = (.85, 1.1) if a < 6 else (1.1, 1.4) if a < 14 else (.8, 1.1) if a > 74 else (.95, 1.25) if a > 62 else (1.2, 1.6)
        v = lo+(hi-lo)*t
        return round(v*(.9 if 'chest' in self.F.tags[p.n] else 1)*40)/40

    def home_of(self, p):
        u = self.T.U[p.hh.unit]
        a = u[5]
        if a[0] == 'r':
            return self.bound[a]
        if a[0] == 'g':
            return self.bound['r', 'grand_hotel']
        if a[0] == 'h':
            return self.bound['h', a[1]]
        if a[0] == 't':
            return self.bound[self.T.towers[a[1]][2] if self.T.towers[a[1]][2][0] == 'p' else ('h', self.T.towers[a[1]][2][1])]
        if a[0] == 'l':
            return self.bound['p', self.T.lofts[a[1]]]
        if a[0] == 'o':
            return self.bound['p', a[1]]
        if a[0] == 'x':                                     # the way in from that village
            pool = self.by_kind['station'] if a[1] == 2 and len(self.by_kind['station']) else self.by_kind['edge'] if len(self.by_kind['edge']) else self.by_kind['stop']
            d = np.hypot(self.x[pool]-u[6], self.z[pool]-u[7])
            return int(pool[int(np.argsort(d)[p.hh.n % min(3, len(pool))])])
        pool = np.concatenate([self.by_kind['works'], self.by_kind['home'], self.by_kind['office']])
        return int(pool[int(np.argmin(np.hypot(self.x[pool]-u[6], self.z[pool]-u[7])))])

    def near(self, u, v, kinds, n=1):
        pool = np.concatenate([self.by_kind[k] for k in kinds])
        d = np.hypot(self.x[pool]-u, self.z[pool]-v)
        return [int(q) for q in pool[np.argsort(d)[:n]]]

    def spots(self):
        """The meeting places of clubs and congregations."""
        site = lambda key: self.site(key, 0)
        self.at = {'mission': site('mission'), 'minster': site('minster'), 'chapel': site('chapel'), 'theatre': site('theatre'), 'stagnes': site('stagnes'), 'inkerman': site('inkerman'), 'baths': site('baths'), 'library': site('library'), 'college': site('college'), 'pier': site('pier')}
        self.at['castle'] = self.near(168, 317, ('bench', 'grass', 'monument', 'pub', 'shop'))[0]
        self.at['allotment'] = self.near(226, 431, ('grass', 'bench', 'stop', 'cafe'))[0]
        self.at['meadows'] = self.near(92, 266, ('grass', 'bench'))[0]
        self.at['mole'] = self.near(345, 184, ('quay', 'bench'))[0]
        self.club = {c[0]: c for c in CLUBS}

    def site(self, key, n):
        """The door of a firm this person uses."""
        s = [q for q in self.T.site.get(key, []) if q in self.bound]
        return self.bound[s[n % len(s)]] if s else None

    def far(self, a, b):
        return math.hypot(self.x[a]-self.x[b], self.z[a]-self.z[b])

    def foot(self, a, b, v):
        """Hours on the clock, on foot."""
        return self.far(a, b)*S*1.35/434./v/3600.*RATE

    def walk(self, a, b, v):
        """The same, with the bus where one would take it."""
        r = self.ride(a, b)
        return min(self.foot(a, b, v), self.foot(a, r[0], v)+r[2]+self.foot(r[1], b, v)) if r else self.foot(a, b, v)

    def ride(self, a, b):
        """(stop to get on, stop to get off, hours from the one to the other with the waiting) if a bus is worth it, else None."""
        if self.far(a, b) < 55 or not self.halts:
            return None
        if (a, b) not in self.rides:
            for q in (a, b):
                if q not in self.halt_of:
                    d = np.hypot(self.x[self.halts]-self.x[q], self.z[self.halts]-self.z[q])
                    self.halt_of[q] = self.halts[int(d.argmin())]
            on, off = self.halt_of[a], self.halt_of[b]
            good = on != off and self.far(a, on)+self.far(off, b) < .45*self.far(a, b)
            self.rides[a, b] = (on, off, WAIT+self.far(on, off)*S*1.35/434./BUS/3600.*RATE) if good else None
        return self.rides[a, b]

    def trip(self, who, h, a, b):
        """(hours, 'foot', 'bus' or 'car') at that time of day. The first bus goes at a quarter past five, the last at twenty past eleven. Who likes to
        walk walks an hour; who has a car takes it for a long way as often as not; and where there is no bus and it is hours, somebody gives him
        a lift: a mate from work, a brother-in-law, a taxi after the pub."""
        v = min(self.pace[q.n] for q in who)
        w, r = self.foot(a, b, v), self.ride(a, b)
        tags = self.F.tags.get(who[0].n, ())
        if w < (1.5 if 'walker' in tags else .9) or w < 1.4 and rnd('legs', who[0].n) < .25:
            return w, 'foot'
        car = .08+self.far(a, b)*S*1.35/434./CAR/3600.*RATE
        owner = any('car' in self.F.tags.get(q.n, ()) for q in who)
        if owner and w > 1.3 and rnd('keys', who[0].n) < .5:
            return car, 'car'
        if r is not None and (all(q.exact() < 10 for q in who) or max(self.foot(a, r[0], v), self.foot(r[1], b, v)) > (.6 if who[0].exact() > 60 else .9)):
            return car, 'car'                               # no bus for the smallest without anybody, nor for whom the way to the stop is a day's march: a neighbour drives
        if r is not None:
            t = self.foot(a, r[0], v)+r[2]+self.foot(r[1], b, v)
            if t < w*.85 and 5.2 <= h+self.foot(a, r[0], v) <= 23.35:
                return t, 'bus'
        return (car, 'car') if owner or w > 1.5 else (w, 'foot')

    def by_bus(self, ns=None):
        """At the end: whoever takes one goes to the stop, waits, and gets off at another; each is a line of his day. Nobody's day gets more than the
        twenty-four lines that are read of it. ns: only theirs, for those who come later (visitors.py)."""
        days = {k: self.day[k] for k in self.day} if ns is None else {(n, d): self.day[n, d] for n in ns for d in range(8) if (n, d) in self.day}
        full = {k: len(v) for k, v in days.items()}
        chosen = {}
        for (n, d), rows in days.items():
            for z in rows[1:]:
                if z[4] >= 0:
                    continue
                r = self.taken(n, d, z)
                if r is None:
                    continue
                crew = [(q, d if (q, d) in self.day else outings.BASE.get(d, d)) for q in (n, *z[5])]
                more = 1 if r[0] is None else 2
                if more == 2 and max(full[q] for q in crew) == 23:              # no line left for the second stop: they share a taxi
                    k = n, d, z[0], z[1]
                    r, more = (None, None, None, r[3]), 1
                    self.buses[k if k in self.buses else (n, outings.BASE.get(d, d), *k[2:])] = r
                if all(full[q] <= 24-more for q in crew):
                    chosen[n, d, z[0], z[1]] = r
                    for q in crew:
                        full[q] += more
                else:
                    self.left_out = getattr(self, 'left_out', 0)+1
        taken = 0
        for (n, d), rows in days.items():
            out = rows[:1]
            for z in rows[1:]:
                boss = z[4] if z[4] >= 0 else n
                r = chosen.get((boss, d, z[0], z[1])) or (chosen.get((boss, outings.BASE.get(d, d), z[0], z[1])) if (boss, d) not in self.day else None)
                if r is None:
                    out.append(z)
                    continue
                on, off, a, b = r
                if on is None:                      # out of sight from door to door: nobody sees who sits in a car
                    out += [[z[0], z[1], STATION, INSIDE, z[4], z[5]], [b, *z[1:]]]
                    continue
                out += [[z[0], on, STATION, 0, z[4], z[5]], [a, off, STATION, 0, z[4], z[5]], [b, *z[1:]]]
                taken += 1
            self.day[n, d] = out
        return taken

    def taken(self, n, d, z):
        """(stop, stop, minute on, minute off) of the bus he takes for that line, (None, None, None, minute) of a car, None: he walks."""
        k = n, d, z[0], z[1]
        return (self.buses[k] if k in self.buses else self.buses.get((n, outings.BASE.get(d, d), z[0], z[1]))) or None

    def on_the_bus(self, n, d, z):
        """The minute at which he is off the bus again, if he takes one for that line of his day; None: he does not."""
        k = z[4] if z[4] >= 0 else n
        r = self.taken(k, d, z)
        return r[3] if r is not None and r[0] is not None else None

    def shop(self, at, r, reach, weight, ok=None, been=()):
        """A shop for what is needed: rather the grocer round two corners than the florist next door, and never the same trade twice on one way."""
        seen = {self.trade_at.get(q) for q in been}
        want = lambda t: weight.get(t, weight.get('', 1))
        key = ('shop', at, reach)
        if key not in self.about_:
            s = np.asarray(self.shops)
            far = np.hypot(self.x[s]-self.x[at], self.z[s]-self.z[at])
            near = np.argsort(far)
            self.about_[key] = [(int(s[i]), math.exp(-1.3*far[i]/reach)) for i in near[:max(16, int((far < reach).sum()))][:60] if s[i] != at]
        some = [(q, w*want(self.trade_at[q])) for q, w in self.about_[key] if self.trade_at[q] not in seen and want(self.trade_at[q]) > 0 and (ok is None or ok(q))]
        there = [q for q in self.inside[id(self.shops)] if q != at and self.far(at, q) < reach and self.trade_at[q] not in seen and want(self.trade_at[q]) > .06 and (ok is None or ok(q))]
        if there and r.random() < .2:                       # the houses one can walk into are the ones people talk about
            return there[int(r.random()*len(there))]
        return r.choices([q for q, _ in some], [w for _, w in some])[0] if some else None

    def choose(self, pool, at, r, reach, weight=None, ok=None):
        """One of these places, by lot, near rather than far."""
        if not len(pool):
            return None
        if pool is self.shops:
            return self.shop(at, r, reach, weight or FOOD, ok)
        # The houses one can walk into are the ones people talk about: whoever has one in reach goes there now and then.
        there = [q for q in self.inside.get(id(pool), ()) if q != at and self.far(at, q) < reach and (ok is None or ok(q))]
        if there and r.random() < .22:
            return there[int(r.random()*len(there))]
        best, least = None, 1e9
        if len(pool) > 30:                                  # those round about, if there are enough of them
            key = (id(pool), at, reach)
            if key not in self.about_:
                p_ = np.asarray(pool)
                d_ = np.hypot(self.x[p_]-self.x[at], self.z[p_]-self.z[at])
                some = p_[d_ < reach]
                self.about_[key] = [int(q) for q in some] if len(some) > 4 else None
            pool = self.about_[key] or pool
        for _ in range(9):
            q = int(pool[int(r.random()*len(pool))])
            if ok is not None and not ok(q):
                continue
            c = abs(self.far(at, q)-reach*.3)/reach-(.12*min(7, weight.get(self.trade_at.get(q), 1)) if weight else 0)+r.random()*.3+(1 if weight and weight.get(self.trade_at.get(q), 1) < .06 else 0)
            if c < least and self.far(at, q) < reach*1.6:
                best, least = q, c
        return best

    def needs_(self, p):
        """What he goes into a shop for: FOOD, but nobody of seventy hires films, and rope is for whoever has a boat."""
        if p.n not in self.likes_:
            a, t = p.exact(), self.F.tags.get(p.n, ())
            w = dict(FOOD)
            kids = 'kids' in t or 'smallkid' in t or 'baby' in t
            few = lambda k, v: w.__setitem__(k, w.get(k, 1)*v)
            few('chandler', 1 if 'fishing' in t or 'the_sea' in t else .02)
            few('tackle', 1 if 'fishing' in t or 'fishing_h' in t else .05)
            few('toys', 1.5 if kids else .15)
            few('video', 1.6 if a < 40 else .8 if a < 60 else .05)
            few('records', 1.5 if a < 40 or 'records' in t else .15)
            few('cycles', 1 if a < 45 else .05)
            few('wool', 2 if p.sex == 'f' and a > 45 else .1)
            few('fabric', 2 if p.sex == 'f' and a > 30 else .1)
            few('books', 3 if 'books' in t else .7)
            few('gallery', .4 if p.status > 2.8 else .05)
            few('jeweller', .5)
            few('antiques', .6 if a > 40 else .1)
            few('chemist', 2 if a > 60 or kids else 1)
            self.likes_[p.n] = w
        return self.likes_[p.n]

    def nearby(self, name, pool, at, reach):
        """All of them within so many blocks of a place."""
        self.around = getattr(self, 'around', {})
        key = (name, at, reach)
        if key not in self.around:
            self.around[key] = [int(q) for q in pool[np.hypot(self.x[pool]-self.x[at], self.z[pool]-self.z[at]) < reach] if int(q) != at]
        return self.around[key]

    def open(self, q, d, h):
        t = self.trade_at.get(q)
        if t is None:
            return self.room_at(q, d, h)
        d = outings.BASE.get(d, d)
        own = self.is_open(q, d, h)
        if own is not None:
            return own
        t = TRADES[t]
        return t['days'][min(d, 6) if d < 7 else 2] and t['a']+.05 <= h <= t['b']-.35

    def room_at(self, q, d, h, many=1):
        """Is there room for them on that bench, that piece of grass?"""
        return self.full.get((q, d, int(h)), 0)+many <= 12

    # ------------------------------------------------------------------------------------------------ a day
    def start(self, p, d):
        self.day[p.n, d] = [[4*60, self.homes[p.n], HOME, INSIDE, -1, ()]]
        self.now = getattr(self, 'now', {})
        self.now[p.n, d] = 4.

    def last(self, p, d):
        return self.day[p.n, d][-1]

    def go(self, who, d, h, place, why, stay=.1, late=28.4, flags=0):
        """Sets out at h (or when they have finished where they are); whether it could be done. who[0] leads."""
        if place is None:
            return False
        p = who[0]
        at = self.last(p, d)[1]
        if at == place:
            return True
        h = max([h]+[self.now[q.n, d] for q in who])
        need, how = self.trip(who, h, at, place)
        if why in (SHOP, LUNCH, PUB) and (not flags or place in self.hours_at) and not self.open(place, d, h+need):
            return False
        back = self.trip(who, h+need+stay, place, self.homes[p.n])[0]
        if why != BACK and h+need+back > late:
            return False
        if p.exact() > 60 and why not in (BACK, WORK) and h+need+stay+back > 25.5:       # they like to be in by half past one
            return False
        if p.exact() < 14 and why not in (BACK, SCHOOL) and h+need > 20.4:              # there by then, or not at all
            return False
        if why not in (BACK, WORK) and h+need+stay+back > 25 and any(len(z) > 1 and z[1][0] < 5*60 for z in (self.day[q.n, d] for q in who)):      # up since four
            return False
        lead = p.n
        follow = tuple(q.n for q in who[1:5])
        for q in who:
            row = self.day[q.n, d]
            if q is not p and row[-1][1] != at:             # she is somewhere else: fetched on the way is another line
                return False
        if how == 'car':
            self.buses[p.n, d, int(round(h*60)), place] = None, None, None, int(round((h+need)*60))
        elif how == 'foot':
            self.buses[p.n, d, int(round(h*60)), place] = None                  # also where the same line of the ordinary day was a ride
        elif how == 'bus':
            on, off, ride = self.ride(at, place)
            v = min(self.pace[q.n] for q in who)
            t = h+self.foot(at, on, v)+WAIT
            self.buses[p.n, d, int(round(h*60)), place] = on, off, int(round(t*60)), int(round((t+ride-WAIT)*60))
        for q in who:
            self.day[q.n, d].append([int(round(h*60)), place, why, flags, -1 if q is p else lead, follow if q is p else ()])
            self.now[q.n, d] = h+need+stay
        if not flags and why != BACK:
            for t in range(int(h+need), int(h+need+stay)+1):
                self.full[place, d, t] = self.full.get((place, d, t), 0)+len(who)
        return True

    def by(self, who, d, h, place, why, sharp=False, **k):
        """To be there at h; sharp: or not to go at all, for it begins then."""
        if place is None:
            return False
        at = self.last(who[0], d)[1]
        need, _ = self.trip(who, h-self.walk(at, place, min(self.pace[q.n] for q in who)), at, place)
        if sharp and max(self.now[q.n, d] for q in who) > h-need+.4:
            return False
        return self.go(who, d, h-need-.05, place, why, **k)

    def home(self, who, d, h):
        return self.go(who, d, h, self.homes[who[0].n], BACK)

    # ------------------------------------------------------------------------------------------------ the people of one door
    def household(self, h):
        who = sorted(h.who, key=lambda p: p.exact(), reverse=True)
        grown = [p for p in who if p.exact() >= 18]
        kids = [p for p in who if p.exact() < 18]
        for p in who:
            self.F.hours.setdefault(p.n, None)
        if any(k.exact() < 8 for k in kids):
            self.share_out(grown)
        for d in range(8):
            for p in who:
                self.start(p, d)
            self.one_day(h, who, grown, kids, d)
            self.close(who, d)
            if any(k.exact() < 8 for k in kids) and not self.fine(who, d):
                for p in who:
                    self.start(p, d)
                    if p.n in self.meet:
                        self.meet[p.n] = [z for z in self.meet[p.n] if z[0] != d]
                self.careful(h, who, grown, kids, d)
                self.close(who, d)
                self.tried = getattr(self, 'tried', 0)+1
                if not self.fine(who, d):
                    self.plain(who, grown, d)

    def plain(self, who, grown, d):
        """When nothing works out: one of them stays in with the small ones, and the others go to work and come back."""
        for p in who:
            self.start(p, d)
            if p.n in self.meet:
                self.meet[p.n] = [z for z in self.meet[p.n] if z[0] != d]
        if not grown:
            return
        keeper = min(grown, key=lambda p: (p.job is not None, p.sex != 'f', p.n))
        for p in grown:
            s = self.shift(p, d) if p is not keeper else None
            if s and s[2] is not None and s[2] != self.homes[p.n] and self.by([p], d, s[0], s[2], WORK, late=33):
                self.home([p], d, s[1])
        for k in who:
            if 8 <= k.exact() < 18 and k.sch and not k.sch[-1][2] and d < 5:
                place = self.site(k.sch[-1][0], k.n) if k.sch[-1][0] in self.T.site else None
                if place is not None and self.by([k], d, 8.75, place, SCHOOL):
                    self.home([k], d, 15.4)
        self.close(who, d)

    def close(self, who, d):
        for p in who:                                       # whoever is out at the end goes home, the small ones with whom they came
            at = self.last(p, d)[1]
            if at != self.homes[p.n]:
                small = [q for q in who if q.exact() < 14 and self.last(q, d)[1] == at][:3] if p.exact() >= 16 else []
                if not small or not self.home([p]+small, d, 0):
                    self.home([p], d, self.now[p.n, d])

    def share_out(self, grown):
        """Where both would be at work at once, one of them has hours that fit the school gate."""
        some = [p for p in grown if p.exact() < 80]
        if not some or any(not p.job for p in some):
            return
        hit = len(some) == 1
        if not hit:
            for d in range(8):
                s = [self.shift(p, d) for p in some]
                if all(s) and max(q[0] for q in s) < min(q[1] for q in s)+1.6:
                    hit = True
        if hit:
            p = min(some, key=lambda p: (p.sex != 'f', p.status, p.n))
            self.gate = getattr(self, 'gate', set())
            self.gate.add(p.n)

    def fine(self, who, d):
        """Is somebody with every small child, at every quarter of the day?"""
        small = [k for k in who if k.exact() < 8]
        old = [p for p in who if p.exact() >= 14]

        def at(p, t):
            q = self.day[p.n, d][0]
            for r in self.day[p.n, d]:
                if r[0] <= t:
                    q = r
            return q
        for k in small:
            rows = self.day[k.n, d]
            for j, r in enumerate(rows[1:], 1):
                if r[4] < 0 and not (k.exact() >= 5 and r[2] in (SCHOOL, BACK) and self.on_the_bus(k.n, d, r) is None and r[0]/60+self.walk(rows[j-1][1], r[1], self.pace[k.n]) < 17.4):
                    return False
            if k.sch and not k.sch[-1][2] and d < 5 and not any(r[2] == SCHOOL for r in rows) and k.exact() >= 5:
                return False
            for t in range(5*60, 28*60, 15):
                r = at(k, t)
                if r[1] == self.homes[k.n]:
                    if not any(at(p, t)[1] == r[1] for p in old) and not (k.hh.n in self.minder and self.homes[self.minder[k.hh.n]] == r[1]):
                        return False
                elif r[2] != SCHOOL and not r[3] & INSIDE and not any(at(p, t)[1] == r[1] for p in old):
                    return False
                elif r[2] == SCHOOL and self.F.status(k) == 'tot' and not any(at(p, t)[1] == r[1] for p in old):
                    return False
        return True

    def careful(self, h, who, grown, kids, d):
        """The same day with one of them minding the small ones and the rest going about their business."""
        r = Random(h.n*8+d+5)
        shifts = {p.n: self.shift(p, d) for p in who}
        able = [p for p in grown if p.exact() < 82] or grown
        if not able:
            return
        gate = getattr(self, 'gate', set())
        keeper = min(able, key=lambda p: (p.n in self.roster and shifts[p.n] is not None, p.n not in gate, shifts[p.n] is not None, p.sex != 'f', p.n))
        rest = [p for p in who if p is not keeper and p.exact() >= 8]
        tots = [k for k in kids if self.F.status(k) == 'tot'][:4]
        small = [k for k in kids if k.exact() < 8 and k not in tots][:4]
        school = d < 5
        s = shifts[keeper.n]
        if s is not None and keeper.n not in gate and (len(able) == 1 or any(shifts[p.n] for p in able if p is not keeper)):
            s = (9.6, 14.7, s[2]) if d < 5 else None
        if s is not None and s[2] is not None:              # is there time for all of that before the bell?
            way = [self.homes[keeper.n]]
            if school and small and small[0].sch:
                way.append(self.site(small[0].sch[-1][0], 0))
            if tots:
                m = self.helper(h, tots[0])
                if m is not None:
                    way.append(self.homes[m.n])
            t = 8.9 if school and small else 7.6
            need = lambda a, b: self.trip([keeper]+tots, t, a, b)[0]
            if t+sum(need(a, b) for a, b in zip(way[1:] if school and small else way, way[2:]+[s[2]] if school and small else way[1:]+[s[2]])) > 11.6 or need(s[2], way[-1]) > 1.7:
                s = None
        crew = (tots+small)[:4]
        if school and small:
            for g in dict.fromkeys(self.site(k.sch[-1][0], 0) for k in small if k.sch):
                pupils = [k for k in small if self.site(k.sch[-1][0], 0) == g]
                self.by([keeper]+[k for k in crew if self.last(k, d)[2] != SCHOOL or k in pupils][:4], d, 8.8, g, SCHOOL)
                for k in pupils:
                    if self.last(k, d)[1] != g:
                        self.by([k], d, 8.8, g, SCHOOL)
        mind = None
        if s is not None and s[2] is not None and (school or not tots):
            if tots:
                mind = self.helper(h, tots[0])
                if mind is not None:
                    self.go([keeper]+tots, d, 7.6 if not small else 0, self.homes[mind.n], SEE, flags=INSIDE)
            if not tots or mind is not None:
                if self.go([keeper], d, 0 if small or tots else s[0]-self.walk(self.homes[keeper.n], s[2], self.pace[keeper.n]), s[2], WORK, late=30):
                    self.now[keeper.n, d] = max(self.now[keeper.n, d], 14.4)
                if tots:
                    self.minder[h.n] = mind.n
                    self.go([keeper], d, 14.4, self.homes[mind.n], SEE, flags=INSIDE)
                    for k in tots:
                        self.now[k.n, d] = max(self.now[k.n, d], self.now[keeper.n, d])
        if self.last(keeper, d)[2] == SCHOOL:               # nobody stands at the gate until the bell goes again
            q = self.shop(self.last(keeper, d)[1], r, 60, self.needs_(keeper), lambda q: self.open(q, d, 9.5)) if r.random() < .6 else None
            if q is not None:
                self.go([keeper]+[k for k in tots if self.last(k, d)[1] == self.last(keeper, d)[1]], d, 9.1, q, SHOP, stay=.2+.3*r.random())
            self.home([keeper]+[k for k in tots if self.last(k, d)[1] == self.last(keeper, d)[1]], d, 9.1)
        if school and small:
            if self.last(keeper, d)[1] != self.last(small[0], d)[1]:
                if self.now[keeper.n, d] < 13 and self.last(keeper, d)[1] != self.homes[keeper.n]:
                    self.home([keeper]+[k for k in tots if self.last(k, d)[1] == self.last(keeper, d)[1]], d, 0)
            for g in dict.fromkeys(self.last(k, d)[1] for k in small if self.last(k, d)[2] == SCHOOL):
                with_ = [k for k in tots+small if self.last(k, d)[1] == self.last(keeper, d)[1] and self.last(k, d)[1] != g][:4]
                self.by([keeper]+with_, d, 15.35, g, SEE)
                for k in small:
                    if self.last(k, d)[1] == g:
                        self.now[k.n, d] = max(self.now[k.n, d], self.now[keeper.n, d], 15.3)
                self.now[keeper.n, d] = max(self.now[keeper.n, d], 15.3)
        crew = [k for k in tots+small if self.last(k, d)[1] == self.last(keeper, d)[1]][:4]
        if self.last(keeper, d)[1] != self.homes[keeper.n]:
            self.home([keeper]+crew, d, 0)
        elif not school and len(tots+small) < 5 and r.random() < .7:
            q = self.choose(self.rests if r.random() < .6 else self.by_kind['cafe'], self.homes[keeper.n], r, 60)
            if q is not None and self.go([keeper]+tots+small, d, 10.5+3.5*r.random(), q, REST, stay=.5+.6*r.random(), late=18):
                self.home([keeper]+tots+small, d, 0)
        for p in rest:                                      # the others as on any day
            t = shifts[p.n]
            if p.exact() < 18:
                if school and p.sch and not p.sch[-1][2]:
                    g = self.site(p.sch[-1][0], 0)
                    if self.by([p], d, 8.7, g, SCHOOL):
                        self.now[p.n, d] = max(self.now[p.n, d], 15.5)
                        self.home([p], d, 15.5)
                elif not school:
                    self.play(p, d, r)
                continue
            if t is None:
                self.free_day(p, d, r, h, [], [p], d in (SAT, SUN))
            elif t[2] is not None and t[2] != self.homes[p.n]:
                if self.by([p], d, t[0], t[2], WORK, late=33, flags=INSIDE if self.kind[t[2]] > 9 else 0):
                    self.now[p.n, d] = max(self.now[p.n, d], t[1] if t[1] < 26 else 28.2)
                    self.home([p], d, 0)
            self.evening(p, d, r, t, [], grown)

    def shift(self, p, d):
        """(from, to, place) of his work on that day, or None."""
        if not p.job:
            return None
        d = outings.BASE.get(d, d)
        if p.n in self.stops:                               # his hours are written down: his_hours()
            return None
        if p.n in self.roster:                              # he has a post, and the others count on it
            house, _, days = self.roster[p.n]
            s = days.get(2 if d == HOL else d)
            return (*s, self.bound['r', house]) if s else None
        name = room_of(p.job[0])
        if name and p.key:                                  # behind the counter whenever the house is open
            s = room_shift(name, d)
            return (*s, self.bound['r', name]) if s else None
        if p.n in getattr(self, 'gate', ()):
            place = self.site(p.job[0], p.n) if p.job[0] in self.T.site else None
            return (9.6, 14.7, place) if d < 5 and place is not None else None
        key, title, _ = p.job
        e, t = self.T.E[key], TITLES[title]
        h = self.F.hours[p.n]
        dd = 2 if d == HOL else d
        off = int(rnd('off', p.n)*7)
        place = self.site(key, p.n) if key in self.T.site else None
        if title == 'postman' or title == 'dustman':
            return None if d == SUN or title == 'dustman' and d >= SAT and d != HOL else (*SHIFT['dawn' if title == 'postman' else 'dawn_day'], place)
        if e.kind == 'shop':
            tr = TRADES[e.trade]
            if not tr['days'][dd]:
                return None
            if e.trade in ('curry', 'chinese', 'bistro', 'chippy', 'pub'):
                if title in ('landlord',) or title == 'shopkeeper':
                    return (tr['a']-.5, min(23.4, tr['b']+.2), place) if dd != off or title == 'landlord' else None
                if dd == off or dd == (off+1) % 7:
                    return None
                return (17.6, 23.3, place) if title in ('barmaid', 'barman', 'chef', 'waiter') and rnd('eve', p.n) < .7 else (tr['a']-.25, 16.2, place)
            if title in ('shopkeeper', 'manager_shop', 'solicitor', 'bank_manager'):
                return tr['a']-.35, min(tr['b']+.25, 19.), place
            if dd == off or tr['b']-tr['a'] > 11 and dd == (off+3) % 7:
                return None
            if tr['b']-tr['a'] > 11:
                half = (tr['a']+tr['b'])/2
                return (tr['a'], half+.5, place) if rnd('half', p.n) < .5 else (half, tr['b'], place)
            return tr['a']-.1, tr['b'], place
        if h == 'home_day' or key == 'sea':
            return None
        if key == 'service':
            return None
        if key == 'market':                                 # by the plan of the square; behind the boards the market itself draws him (city_market.cpp)
            if p.n not in self.stands:
                return (*SHIFT['market'], place) if dd in (2, 4, 5) else None
            place, week = self.stands[p.n]
            return (*week[dd], place) if dd in week else None
        if key == 'own' or place is None:
            if d in (SAT, SUN) and rnd('own', p.n, d) < .8:
                return None
            pool = self.by_kind['home']
            r = Random(p.n*8+d)
            place = self.choose(pool, self.homes[p.n], r, 110)
            a, b = SHIFT.get(h, (8, 16.5))
            return (a, b, place) if place is not None else None
        if h == 'taxi':
            if dd == off:
                return None
            return (7, 15.5, place) if rnd('taxi', p.n) < .5 else (17, 25, place)
        if h in ('early', 'late', 'night'):
            if key in ('biscuits', 'orbit', 'marshend', 'tarn', 'lusk') or t['look'] == 'woman' and t['field'] in ('packing', 'electronics', 'biscuits', 'knitting'):
                if d in (SAT, SUN):
                    return None
            elif dd == off or dd == (off+1) % 7:
                return None
            return (*SHIFT[h], place)
        if h == 'evening_split':
            return None if dd == off or dd == (off+1) % 7 else (10.75, 22.75, place)
        if h in ALWAYS or h in ('museum',):
            if h == 'church':
                return None if d == SAT else (*SHIFT['church'], place) if d != SUN else (7.5, 13, place)
            if h == 'museum':
                return (*SHIFT['museum'], place) if dd in (1, 2, 3, 4, 5) else None
            return None if dd == off or dd == (off+1) % 7 else (*SHIFT.get(h, (9, 17)), place)
        if h == 'fishing':
            return (*SHIFT['fishing'], place) if dd < 5 else None
        if h in ('school', 'school_care', 'dinner') and d == HOL:
            return None
        if h == 'training' and d == SAT:
            return 12.5, 17.5, place
        if h == 'library' and d == SAT:
            return (9.25, 16, place) if off < 4 else None
        if d in (SAT, SUN):
            return None
        a, b = SHIFT.get(h, (8.75, 17.25))
        if self.F.tags[p.n] & {'smallkid', 'kids'} and p.sex == 'f' and h in ('office', 'day9', 'day8') and rnd('pt', p.n) < .45:
            a, b = 9.35, 14.75                              # hours that fit round the school gate
        return a, b, place

    def one_day(self, h, who, grown, kids, d):
        T, F = self.T, self.F
        r = Random(h.n*8+d+91)
        weekend = d in (SAT, SUN)
        shifts = {p.n: self.shift(p, d) for p in who}
        tots = [k for k in kids if k.exact() < 5 and F.status(k) == 'tot']
        small = [k for k in kids if k not in tots and k.exact() < 8]
        mid = [k for k in kids if 8 <= k.exact() < 11 and k not in tots]
        big = [k for k in kids if k.exact() >= 11]
        school = d < 5
        # ---- the morning: work, school, and who takes the little ones
        free = [p for p in grown if shifts[p.n] is None or shifts[p.n][0] > 9.2 and shifts[p.n][0]-(8.9) >= 0]
        free.sort(key=lambda p: (p.exact() > 72, shifts[p.n] is not None, p.sex != 'f', p.n))
        keeper = next((p for p in free if p.exact() < 80), None)
        led = small+[k for k in mid if len(small) < 2]
        gate = {}
        for k in small+mid+big:
            if k.sch and not k.sch[-1][2]:
                gate[k.n] = self.site(k.sch[-1][0], 0)
        if school:
            lead = keeper
            if small and lead is None:                      # both at work: grandmother, the minder or the mother next door
                lead = self.helper(h, small[0])
            walked = set()
            if lead is not None and small:
                first = gate.get(small[0].n)
                group = [k for k in led if gate.get(k.n) == first][:3]
                with_tot = [k for k in tots if lead.hh is h][:max(0, 3-len(group))]
                if lead.hh is h:
                    if self.by([lead]+group+with_tot, d, 8.8, first, SCHOOL):
                        walked |= {k.n for k in group}
                        s = shifts[lead.n]
                        if s is None or s[2] in (None, self.homes[lead.n]) or s[0] > 10.5:       # a landlady too
                            if r.random() < .3:
                                q = self.choose(self.shops, self.last(lead, d)[1], r, 60, FOOD, lambda q: self.open(q, d, 9.4))
                                if q is not None:
                                    self.go([lead]+with_tot, d, 9.1, q, SHOP, stay=.3)
                            self.home([lead]+with_tot, d, 9.1)
                        elif with_tot:
                            pass
            for k in small+mid:
                if k.n in walked:
                    continue
                # with an older one of the house, or, from eight, with a friend
                older = next((b for b in big+mid if b is not k and b.exact() >= 9 and self.last(b, d)[1] == self.homes[k.n] and len(self.day[b.n, d]) == 1), None)
                place = gate.get(k.n)
                if place is None:
                    continue
                if older is not None and k.exact() < 11 and self.trip([older, k], 8.4, self.homes[k.n], place)[1] == 'foot' and (gate.get(older.n) in (None, place) or self.foot(place, gate[older.n], self.pace[older.n]) < .7):
                    group = [older, k]
                    if self.by(group, d, 8.7, place, SCHOOL):
                        walked.add(k.n)
                        if gate.get(older.n) not in (None, place):
                            self.go([older], d, 8.7, gate[older.n], SCHOOL)
                        walked.add(older.n)
                        continue
                if self.by([k], d, 8.8, place, SCHOOL, flags=0):
                    walked.add(k.n)
            for k in big:
                if k.n not in walked and gate.get(k.n) is not None:
                    self.by([k], d, 8.7+.1*r.random(), gate[k.n], SCHOOL)
        # tots of parents who both work are taken to somebody
        minder = None
        day_home = [p for p in grown if shifts[p.n] is None and p.exact() < 82]
        if tots and not day_home:
            late = [p for p in grown if shifts[p.n]]
            late.sort(key=lambda p: (p.sex != 'f', -shifts[p.n][0]))
            cover = len(late) > 1 and not (shifts[late[0].n][0] < shifts[late[1].n][1] and shifts[late[1].n][0] < shifts[late[0].n][1])
            if late and not cover:
                minder = self.helper(h, tots[0], stay=True)
                p = late[0]
                s = shifts[p.n]
                if minder is not None and self.last(p, d)[1] == self.homes[p.n] and s[2] is not None:
                    v = min(self.pace[q.n] for q in [p]+tots[:2])
                    m = self.homes[minder.n]
                    a = s[0]-self.walk(m, s[2], self.pace[p.n])-self.walk(self.homes[p.n], m, v)-.3
                    if a > 5:
                        self.go([p]+tots[:3], d, a, m, SEE, flags=INSIDE)
        for p in grown:
            s = shifts[p.n]
            if s is None or s[2] is None:
                continue
            a, b, place = s
            if len(self.day[p.n, d]) > 1:
                a = max(a, self.now[p.n, d]+self.walk(self.last(p, d)[1], place, self.pace[p.n]))
            way = self.walk(self.homes[p.n], place, self.pace[p.n])
            if way > 6 and a < 17 and 27-way > a+2:         # hours to walk: he is let go in time to see his bed
                b = min(b, 27-way)
                shifts[p.n] = a, b, place
            if a > 17 and b <= 31:
                self.before_work(p, d, r, a)
            if self.homes[p.n] == place:                    # over the shop: down the stairs and up again
                self.counter(p, d, a, b)
                continue
            self.by([p], d, a, place, WORK, late=33, flags=INSIDE if self.kind[place] > 9 else 0)
            if room_of(p.job[0]) and p.key or p.n in self.roster:                 # who would mind the shop?
                continue
            if b-a > 6.5 and a < 11 and b > 13 and r.random() < (.82 if not weekend else .55) and F.hours[p.n] not in ('fishing', 'lorry', 'ferry', 'sea', 'night'):
                self.lunch(p, d, r, place)
            self.about(p, d, r, place, a, b)
            if F.hours[p.n] == 'evening_split' and a < 14:
                self.home([p], d, 15) if self.far(place, self.homes[p.n]) < 60 else self.rest(p, d, r, 15.1)
                self.by([p], d, 17.75, place, WORK)
        # ---- after school
        if school:
            picker = None
            out = 15.35
            late = [p for p in grown if (shifts[p.n] is None or shifts[p.n][1] <= 14.95 or shifts[p.n][0] >= 17.4) and p.exact() < 80 and self.now[p.n, d] < 15.1]
            late.sort(key=lambda p: (p.exact() > 70, p.sex != 'f', p.n))
            inside = [k for k in small if self.last(k, d)[2] == SCHOOL]
            if inside:
                picker = late[0] if late else None
                if picker is None:
                    picker = self.helper(h, inside[0])
                first = self.last(inside[0], d)[1]
                group = [k for k in inside+[m for m in mid if self.last(m, d)[2] == SCHOOL] if self.last(k, d)[1] == first][:3]
                if picker is not None and picker.hh is h:
                    carry = [k for k in tots if self.last(k, d)[1] == self.last(picker, d)[1] and self.now[k.n, d] < 15][:max(0, 3-len(group))]
                    if self.last(picker, d)[1] != first:
                        self.by([picker]+carry, d, out, first, SEE)
                    if self.last(picker, d)[1] == first and self.now[picker.n, d] < 16.5:
                        t = r.random()
                        for k in group:
                            self.now[k.n, d] = max(self.now[k.n, d], out)
                        crew = [picker]+group+carry
                        if t < .25:
                            q = self.choose(self.rests, first, r, 50)
                            self.go(crew[:4], d, out, q, REST, stay=.5)
                        elif t < .45:
                            q = self.choose(self.shops, first, r, 60, FOOD, lambda q: self.open(q, d, 16.2))
                            self.go(crew[:4], d, out, q, SHOP, stay=.25)
                        self.home(crew[:4], d, out)
            for k in small:                                 # nobody could come: the school keeps them till a parent does
                if self.last(k, d)[1] != self.homes[k.n]:
                    late = next((p for p in grown if self.last(p, d)[1] == self.homes[p.n] or shifts[p.n] and shifts[p.n][1] < 18.3), None)
                    if late is not None:
                        self.now[late.n, d] = max(self.now[late.n, d], shifts[late.n][1] if shifts[late.n] and self.last(late, d)[1] != self.homes[late.n] else 0)
                        same = [q for q in small+mid if self.last(q, d)[1] == self.last(k, d)[1]][:3]
                        self.by([late], d, 15.5, self.last(k, d)[1], SEE)
                        if self.last(late, d)[1] == self.last(k, d)[1]:
                            for q in same:
                                self.now[q.n, d] = max(self.now[q.n, d], self.now[late.n, d])
                            self.home([late]+same, d, self.now[late.n, d])
                            continue
                    back = [p for p in grown if self.last(p, d)[1] != self.homes[p.n] and shifts[p.n] is not None]
                    self.now[k.n, d] = max(self.now[k.n, d], 15.4)
                    big_one = next((b for b in big+mid if b.exact() >= 9), None)
                    if big_one is not None and self.last(big_one, d)[1] == self.last(k, d)[1]:
                        self.now[big_one.n, d] = max(self.now[big_one.n, d], 15.4)
                        self.home([big_one, k], d, 15.4)
                    else:
                        self.home([k], d, 15.4+.5*r.random())
            for k in mid+big:
                if self.last(k, d)[2] != SCHOOL:
                    continue
                self.now[k.n, d] = max(self.now[k.n, d], 15.35 if k.exact() < 11 else 15.6)
                if r.random() < (.25 if k.exact() < 11 else .42):
                    pool = self.shops if r.random() < .5 else self.rests
                    q = self.choose(pool, self.last(k, d)[1], r, 50, outings.YOUNG if pool is self.shops else None, (lambda q: self.open(q, d, 16.4)))
                    if q is not None:
                        self.go([k], d, 15.6, q, SHOP if pool is self.shops else REST, stay=.2+.5*r.random(), late=18.6 if k.exact() < 11 else 21)
                self.home([k], d, 15.6)
        # ---- home from work, by way of a shop or the bar
        for p in grown:
            s = shifts[p.n]
            if s is None or s[2] is None or self.last(p, d)[1] == self.homes[p.n]:
                continue
            b = s[1]+.12*r.random()
            if b >= 26 or s[0] >= 21:
                self.home([p], d, 28.2)
                continue
            self.now[p.n, d] = max(self.now[p.n, d], b)
            fetch = [k for k in tots if minder is not None and self.last(k, d)[1] == self.homes[minder.n]]
            if fetch and p is min((q for q in grown if shifts[q.n]), key=lambda q: (q.sex != 'f', q.n)):
                m = self.homes[minder.n]
                if self.last(p, d)[1] != m:
                    self.go([p], d, b, m, SEE, flags=INSIDE)
                for k in fetch:
                    self.now[k.n, d] = max(self.now[k.n, d], self.now[p.n, d])
                self.home([p]+fetch[:3], d, self.now[p.n, d])
                continue
            t = r.random()
            if b < 17.4 and t < .52 and d < 6:
                q = self.choose(self.shops, self.last(p, d)[1], r, 45, self.needs_(p), lambda q: self.open(q, d, b+.3))
                if q is not None:
                    self.go([p], d, b, q, SHOP, stay=.25)
            elif d < 6 and 14 < b < 18.2 and t < .9 and self.far(self.last(p, d)[1], self.heart)+self.far(self.heart, self.homes[p.n]) < 34+self.far(self.last(p, d)[1], self.homes[p.n]):     # by way of the old town
                self.by_the_cross(p, d, b, r)
            elif 'pub' in F.tags[p.n] and 14 < b < 22 and t > .9:
                q = self.choose(self.pubs, self.last(p, d)[1], r, 50)
                self.go([p], d, b, q, PUB, stay=.7+.8*r.random(), late=24)
            self.home([p], d, b)
        # ---- those with the day to themselves
        idle = [p for p in grown if shifts[p.n] is None]
        along = tots                                        # without school the small ones come along, to the shops, the market and to their grandmother's
        if weekend or d == HOL:
            along = tots+small+[k for k in mid if r.random() < .3]
        for p in idle:
            self.free_day(p, d, r, h, [k for k in along if self.last(k, d)[1] == self.homes[k.n]], grown, weekend)
            self.near_home(p, d, r)
        if weekend or d == HOL:
            for k in mid+big:
                self.play(k, d, r)
            for k in small:
                self.child_out(k, d, r, [p for p in idle if p.exact() < 80])
            if weekend and len(idle) > 1 and r.random() < .5:
                self.outing(idle, tots+small, d, r)
        # ---- out in the street till they are called in
        if school:
            for k in mid+big:
                if k.exact() > 11 and r.random() < .58 and self.now[k.n, d] < 16.8 and self.far(self.homes[k.n], self.heart) < 130:
                    self.by_the_cross(k, d, 15.8+.6*r.random(), r, 19.4 if k.exact() < 14 else 20.5)
                    self.home([k], d, 0)
                elif self.last(k, d)[1] == self.homes[k.n] and self.now[k.n, d] < 17 and r.random() < (.72 if k.exact() < 14 else .5):
                    end = 18. if k.exact() < 11 else 19.2
                    pool = self.nearby('rest', self.rests, self.homes[k.n], 18)
                    q = r.choice(pool) if pool else None
                    if q is not None and self.go([k], d, 16+.8*r.random(), int(q), REST, stay=.6+.9*r.random(), late=end+.4):
                        self.home([k], d, 0)
        self.mishaps(who, grown, d, r)
        # ---- evenings
        for p in big+grown:
            self.evening(p, d, r, shifts[p.n], tots+small, grown)
        for k in mid+small:
            self.kid_club(k, d, r, grown)

    def counter(self, p, d, a, b):
        """Behind his own counter in opening hours; a publican has the dead hour of the afternoon to himself."""
        place = self.homes[p.n]
        spells = [(a, 14.9), (17.4, b)] if p.job[1] == 'landlord' and b > 21 and a < 13 else [(a, b)]
        for x, y in spells:
            x = max(x, self.now[p.n, d])
            if y-x < .5 or self.last(p, d)[1] != place:
                continue
            self.day[p.n, d].append([int(round(x*60)), place, WORK, 0, -1, ()])
            self.day[p.n, d].append([int(round(y*60)), place, HOME, INSIDE, -1, ()])
            self.now[p.n, d] = y+.02

    def before_work(self, p, d, r, a):
        """The afternoon of somebody whose work begins at night."""
        if r.random() < .5:
            q = self.choose(self.shops, self.homes[p.n], r, 50, self.needs_(p), lambda q: self.open(q, d, 14.8))
            if self.go([p], d, 14+1.2*r.random(), q, SHOP, stay=.3, late=a-1.5):
                self.home([p], d, 15.4)

    def about(self, p, d, r, work, a, b):
        """Out in working hours: a round of doors, or something that wants fetching."""
        title = p.job[1]
        if d > 5 and title not in ('constable', 'sergeant') or b-a < 4 or self.last(p, d)[1] != work:
            return
        doors = self.by_kind['home'] if title not in ('constable', 'warden', 'reporter', 'detective') else self.beat
        if title in ROUND:
            for _ in range(r.randrange(3, 8)):
                t = max(self.now[p.n, d], a+.6, 7.2)
                if t > min(b-1.2, 17):
                    break
                q = self.choose(doors, self.last(p, d)[1], r, 38)
                if q is not None and q != self.homes[p.n]:
                    self.go([p], d, t, int(q), WORK, stay=.12+.3*r.random(), late=33)
        elif title in ERRAND and r.random() < .45 or r.random() < .1:
            t = max(self.now[p.n, d], a+1+4*r.random())
            if t < min(b-1.5, 16):
                pool = self.sent_far if title in ERRAND else self.sent
                q = self.choose(pool, work, r, 55, None, lambda q: self.open(q, d, t+.6))
                if q is not None:
                    self.go([p], d, t, q, WORK, stay=.15, late=33)
        if self.last(p, d)[1] != work:
            self.go([p], d, 0, work, WORK, late=33)

    def lunch(self, p, d, r, work):
        at = 11.9+1.4*r.random()
        if 'post_office' in self.house and self.far(work, self.house['post_office']) < 60 and r.random() < .09 and self.visit([p], 'post_office', d, at, .2, SHOP):
            self.go([p], d, 0, work, WORK)                  # half of the dinner hour is the queue
            return
        q = None
        if r.random() < .62:
            q = self.choose(self.eats, work, r, 40, EAT, lambda q: self.open(q, d, at+.3))
        if q is None:
            q = self.choose(self.rests, work, r, 40)
        if q is None or not self.go([p], d, at, q, LUNCH, stay=.2+.3*r.random()):
            return
        if r.random() < .35:
            q = self.choose(self.turns, self.last(p, d)[1], r, 30, None, lambda q: self.kind[q] != 12 or d in (2, 4, 5, HOL))
            if q is not None:
                self.go([p], d, 0, q, REST, stay=.12+.2*r.random())
        self.go([p], d, 0, work, WORK)

    def rest(self, p, d, r, h, stay=None):
        q = self.choose(self.rests, self.last(p, d)[1], r, 55)
        return self.go([p], d, h, q, REST, stay=stay or .4+.6*r.random())

    def helper(self, h, child, stay=False):
        """A grandparent in the town, or the minder: somebody at home by day."""
        key = ('help', h.n)
        self.help = getattr(self, 'help', {})
        if key in self.help:
            return self.help[key]
        P = self.P
        pool = []
        for k in (child.mo, child.fa):
            if k >= 0:
                for g in (P[k].mo, P[k].fa):
                    if g >= 0 and P[g].here and not P[g].died and not P[g].job and P[g].hh is not h and P[g].exact() < 78 and g in self.homes and self.far(self.homes[g], self.homes[child.n]) < 70:
                        pool.append(P[g])
        if not pool:
            pool = [p for p in self.F.L if p.job and p.job[1] == 'childminder' or p.sex == 'f' and not p.job and 'smallkid' in self.F.tags[p.n] and p.hh is not h]
            pool = [p for p in pool if p.n in self.homes]
            home = self.homes[child.n]
            pool = sorted(pool, key=lambda p: self.far(self.homes[p.n], home))[:3]
        self.help[key] = pool[0] if pool else None
        return self.help[key]

    def his_hours(self, p, d):
        """Somebody whose day is written by hand: from place to place, as far as legs go in the time. False: none on that day."""
        out = False
        for days, a, b, where in self.stops[p.n]:
            if str(2 if d == HOL else d) not in days:
                continue
            place = self.site(p.job[0], p.n) if where == 'work' else self.bound[where] if where[0] == 'r' else self.near(*where, ('bench', 'quay', 'grass', 'monument', 'phone', 'post'))[0]
            why = WORK if where == 'work' else REST if where[0] != 'r' else SEE
            if self.now[p.n, d]+self.walk(self.last(p, d)[1], place, self.pace[p.n]) > b-.4:
                self.say(f'{p.key}: cannot be at {where} on day {d} by {a}')
                continue
            if place == self.homes[p.n]:                    # downstairs
                self.day[p.n, d] += [[int(a*60), place, why, 0, -1, ()], [int(b*60), place, BACK, INSIDE, -1, ()]]
                self.now[p.n, d], out = b, True
                continue
            out = self.by([p], d, a, place, why, stay=.1, late=30) or out
            self.now[p.n, d] = max(self.now[p.n, d], b)
        if out:
            self.home([p], d, 0)
        return out

    def free_day(self, p, d, r, h, tots, grown, weekend):
        if p.n in self.stops and self.his_hours(p, d):
            return
        F = self.F
        a = p.exact()
        tags = F.tags[p.n]
        if 'care' in tags:
            if a < 90 and d in (1, 4, 6) and r.random() < .4:
                self.rest(p, d, r, 13.5+r.random(), .6)
                self.home([p], d, 15)
            return
        if a > 86 and r.random() < .55:
            return
        crew = [p]
        if tots and p is min((q for q in grown if len(self.day[q.n, d]) == len(self.day[p.n, d])), key=lambda q: (q.sex != 'f', q.n), default=p):
            crew = [p]+tots[:3]
        mate = self.T.mate(p)
        if weekend and mate is not None and mate in grown and mate.n > p.n and self.last(mate, d)[1] == self.homes[mate.n] and self.now[mate.n, d] < 10 and len(crew) < 3 and r.random() < .5 and self.last(p, d)[1] == self.homes[p.n]:
            crew = [p, mate]+crew[1:]
        t0 = max(self.now[p.n, d], 9+2.1*r.random())
        # service
        if d == SUN and 'churchgoer' in tags or d == SUN and p.faith == 'sikh' and r.random() < .7:
            key = {'catholic': 'starofsea', 'chapel': 'chapel', 'pentecostal': 'livingstone', 'sikh': 'gurdwara', 'orthodox': 'starofsea'}.get(p.faith, 'minster')
            at = {'starofsea': 9.5, 'chapel': 10.5, 'livingstone': 11., 'gurdwara': 11.}.get(key, 10.)
            if self.by(crew, d, at, self.site(key, 0), SEE, stay=1.1 if key != 'livingstone' else 2):
                if r.random() < .3:
                    self.rest_crew(crew, d, r, .3)
                self.home(crew, d, at+1.1)
                self.meet.setdefault(p.n, []).append((d, at, 'service.'+key, ()))
                t0 = 13.5
        elif d == SAT and p.faith == 'jewish' and r.random() < .6:
            if self.by(crew, d, 10, self.site('synagogue', 0), SEE, stay=2):
                self.home(crew, d, 12)
        elif d == 4 and p.faith == 'muslim' and p.sex == 'm' and r.random() < .75:
            if self.by([p], d, 13, self.site('mosque', 0), SEE, stay=.8):
                self.home([p], d, 13.8)
                self.meet.setdefault(p.n, []).append((d, 13., 'service.mosque', ()))
        # clubs by day
        for key in F.club.get(p.n, ()):
            c = self.club[key]
            if c[4] == d and c[6] <= 17.5:
                if self.by([p], d, c[5], self.at[c[7]] if c[7] in self.at else None, SEE, sharp=True, stay=c[6]-c[5]-.1, flags=0 if c[7] in ('meadows', 'mole', 'allotment') else INSIDE):
                    self.home([p], d, c[6])
                    self.meet.setdefault(p.n, []).append((d, c[5], 'club.'+key, ()))
        if 'dog' in tags and p is self.T.head(h) and r.random() < .8:
            if self.now[p.n, d] < 9:
                q = self.choose(self.rests, self.homes[p.n], r, 45)
                if self.go([p], d, 7+1.2*r.random(), q, REST, stay=.12):
                    self.home([p], d, 0)
        if self.last(p, d)[1] != self.homes[p.n]:
            return
        if (p.n, d) not in self.date_of:
            if self.business(crew, p, d, r):
                if r.random() < .6:
                    self.home(crew, d, 0)
                    return
            elif self.tea_at_the_grand(crew, p, d, r):
                self.home(crew, d, 0)
                return
        # the shops, the market on Saturday
        if (p.n, d) in self.date_of and self.dates[self.date_of[p.n, d]][3] < 16.5:
            return
        if r.random() < (.36 if d == SUN else .9 if a > 60 else .86):
            market = r.random() < (.56 if d == SAT else .30 if d in (2, 4, HOL) else .07 if d != SUN else 0)      # Wednesday, Friday and Saturday they all come; on the others a few with greens (city_market_plan.h)
            n = 1+(r.random() < .7)+(r.random() < .45)+(r.random() < .2)
            ok = False
            for i in range(n):
                at = max(t0, self.now[p.n, d])
                if at > 16.2:
                    break
                if market and at < 15.6:
                    q = self.choose(self.by_kind['stall'], self.last(p, d)[1], r, 150 if i == 0 else 16)
                    why = MARKET
                else:
                    fits = lambda q: self.open(q, d, min(at+.7, 16.9)) and at > 8.5
                    if r.random() < .86:
                        q = self.shop(self.last(p, d)[1], r, 62 if i == 0 else 30, self.needs_(p), fits, [z[1] for z in self.day[p.n, d] if z[2] == SHOP])
                    else:
                        q = self.choose(self.eats, self.last(p, d)[1], r, 62 if i == 0 else 30, None, fits)
                    why = SHOP
                if q is None:
                    continue
                ok = self.go(crew, d, at, q, why, stay=.12+.4*r.random()) or ok
            if ok:
                if r.random() < .3 and self.now[p.n, d] < 16.5:
                    self.rest_crew(crew, d, r, .2+.5*r.random())
                self.home(crew, d, 0)
        # after dinner
        if r.random() < (.72 if a > 58 else .62) and self.now[p.n, d] < 16:
            t = 13.6+1.9*r.random()
            if d == SUN and p.kids == [] and False:
                pass
            mum = [self.P[k] for k in (p.mo, p.fa) if k in self.homes and self.P[k].hh is not h]
            pal = [self.P[n] for n, q in sorted(F.tie[p.n].items()) if q[2] > 45 and self.P[n].exact() > 17 and self.homes[n] != self.homes[p.n]]
            u = r.random()
            if d == SUN and mum and u < .75:
                if self.go(crew, d, 11.6+r.random() if self.now[p.n, d] < 12 else t, self.homes[mum[0].n], SEE, stay=2.6, flags=INSIDE):
                    self.meet.setdefault(p.n, []).append((d, 13., 'visit', (mum[0].n,)))
                    self.home(crew, d, 15.6)
            elif pal and u < .35:
                q = pal[int(r.random()*len(pal))]
                if self.go(crew, d, t, self.homes[q.n], SEE, stay=1.2, flags=INSIDE):
                    self.meet.setdefault(p.n, []).append((d, t, 'visit', (q.n,)))
                    self.home(crew, d, 0)
            else:
                if self.rest_crew(crew, d, r, .5+.9*r.random(), t) and d in (SAT, SUN) and r.random() < .3:
                    q = self.choose(self.sights_, self.last(p, d)[1], r, 60)
                    self.go(crew, d, 0, q, SEE, stay=.4)
                self.home(crew, d, 0)

    def rest_crew(self, crew, d, r, stay, h=0):
        q = self.choose(self.rests, self.last(crew[0], d)[1], r, 60)
        return self.go(crew, d, h, q, REST, stay=stay)

    def outing(self, idle, small, d, r):
        """Saturday or Sunday afternoon, together."""
        p = idle[0]
        kids = [k for k in small if self.last(k, d)[1] == self.homes[k.n] and self.now[k.n, d] < 14.5]
        if not kids or self.now[p.n, d] > 14.5 or self.last(p, d)[1] != self.homes[p.n]:
            return
        crew = [p]+kids[:3]
        if len(crew) < 4:
            m = self.T.mate(p)
            if m is not None and m in idle and self.now[m.n, d] < 14.5 and self.last(m, d)[1] == self.homes[m.n]:
                crew = [p, m]+kids[:2]
        if min(k.exact() for k in kids[:2]) > 4 and r.random() < .16 and self.matinee(crew, d, r):
            self.home(crew, d, 0)
            return
        q = self.choose(self.airings, self.homes[p.n], r, 90)
        if self.go(crew, d, 13.7+1.2*r.random(), q, SEE, stay=.7+r.random()):
            if r.random() < .4:
                self.rest_crew(crew, d, r, .4)
            self.home(crew, d, 0)

    def play(self, k, d, r):
        """Older children out by daylight, to a friend, the green or the shops; the big ones may stay longer."""
        a = k.exact()
        if self.last(k, d)[1] != self.homes[k.n]:
            return
        if r.random() < (.2 if d == SUN else .14) or (k.n, d) in self.date_of:
            return
        end = 17.8 if a < 11 else 19.5 if a < 14 else 21.5
        t = 10+3*r.random()
        pals = [self.P[n] for n, q in sorted(self.F.tie[k.n].items()) if abs(self.P[n].exact()-a) < 3 and n in self.homes]
        if pals and r.random() < .4:
            q = pals[int(r.random()*len(pals))]
            if self.go([k], d, t, self.homes[q.n], SEE, stay=1.2, late=end, flags=INSIDE):
                self.meet.setdefault(k.n, []).append((d, t, 'visit', (q.n,)))
        for _ in range(1+(r.random() < .5)):
            pool = self.shops if a > 10 and r.random() < .45 and d != SUN else self.rests
            at = max(t, self.now[k.n, d])
            q = self.choose(pool, self.last(k, d)[1], r, 45 if a < 11 else 80, outings.YOUNG if pool is self.shops else None, lambda q: self.open(q, d, min(16.8, at+.5)))
            if q is not None and at < end-1.5:
                self.go([k], d, at, q, REST if pool is self.rests else SHOP, stay=.4+.8*r.random(), late=end)
        self.home([k], d, 0)

    def child_out(self, k, d, r, adults):
        for p in adults:
            if self.last(p, d)[1] == self.homes[p.n] and self.last(k, d)[1] == self.homes[k.n] and r.random() < .3:
                t = max(self.now[p.n, d], self.now[k.n, d], 10.5+4*r.random())
                if t < 16:
                    q = self.choose(self.rests, self.homes[p.n], r, 45)
                    if self.go([p, k], d, t, q, REST, stay=.6, late=19):
                        self.home([p, k], d, 0)
                return

    def kid_club(self, k, d, r, grown):
        for key in self.F.club.get(k.n, ()):
            c = self.club[key]
            if c[4] != d or self.last(k, d)[1] != self.homes[k.n]:
                continue
            place = self.at.get(c[7])
            flags = 0 if c[7] in ('meadows', 'mole', 'allotment') else INSIDE
            v = self.trip([k], c[6], place, self.homes[k.n])[0] if place != self.homes[k.n] else 0
            if v > 1.6 or c[6]+v > (20.5 if k.exact() < 11 else 21.1):
                continue
            p = next((p for p in grown if self.last(p, d)[1] == self.homes[p.n] and self.now[p.n, d] < c[5]-v and p.exact() < 78), None)
            if p is None and (k.exact() < 9 or c[6]+v > 20.8):
                continue
            crew = [p, k] if p is not None else [k]
            if self.by(crew, d, c[5], place, SEE, sharp=True, stay=c[6]-c[5]-.05, late=22.4, flags=flags):
                self.home(crew, d, c[6])
                self.meet.setdefault(k.n, []).append((d, c[5], 'club.'+key, ()))

    def by_the_cross(self, p, d, h, r, late=22):
        """The old town at five: a look round the stalls while they pack up, a wall to sit on, a friend at the cross."""
        pool = self.nearby('heart', np.concatenate([self.by_kind[k] for k in ('bench', 'stall', 'news', 'phone', 'post', 'monument', 'stop')]), self.heart, 26)
        for i in range(1+(r.random() < .5)):
            t = max(h, self.now[p.n, d])
            if t > 18.6 or not pool:
                return
            q = r.choice(pool)                              # and nobody walks an hour to sit there for ten minutes
            self.go([p], d, t, q, REST, stay=max(.2+.5*r.random(), .5*self.walk(self.last(p, d)[1], q, self.pace[p.n])), late=late)

    def near_home(self, p, d, r):
        """To the postbox and back, a word at next door's gate, round the green: what a street is full of."""
        if 'care' in self.F.tags[p.n] or p.exact() > 84 or p.n in self.stops:
            return
        if d < 5 and p.exact() < 76 and r.random() < .3 and self.now[p.n, d] < 16.4 and self.far(self.homes[p.n], self.heart) < 62:
            self.by_the_cross(p, d, 15.6+1.2*r.random(), r)
            self.home([p], d, 0)
        been = {q[1] for q in self.day[p.n, d]}
        for _ in range(1+(r.random() < .45)):
            t = max(self.now[p.n, d], 9.3+8.4*r.random())
            if (p.n, d) in self.date_of and t > self.dates[self.date_of[p.n, d]][3]-.8:
                return
            if self.last(p, d)[1] != self.homes[p.n] or t > 18.2:
                return
            pool = self.nearby('door', self.by_kind['home'], self.homes[p.n], 9) if r.random() < .3 else self.nearby('step', self.steps, self.homes[p.n], 16)
            pool = [q for q in pool if q not in been]
            q = r.choice(pool) if pool else None
            if q is not None and self.go([p], d, t, int(q), REST, stay=.12+.4*r.random(), late=20):
                been.add(q)
                self.home([p], d, 0)

    def out_tonight(self, p, d, r):
        """Friday and Saturday: from one bar to the next in the old town, or the pictures, or chips on a wall."""
        a = p.exact()
        t = 18.9+1.5*r.random()
        if self.now[p.n, d] > t+.3:
            return False
        end = 21.2 if a < 18 else 23.1
        ok = False
        for i in range(2+(r.random() < .55)):
            t = max(t, self.now[p.n, d])
            if t > end-.5:
                break
            if a < 18:
                pool, why, fine = (self.eats, SEE, lambda q: self.open(q, d, t+.5)) if r.random() < .5 else (self.rests, REST, None)
            elif i and r.random() < .22:
                pool, why, fine = self.eats, SEE, lambda q: self.open(q, d, t+.3)
            else:
                pool, why, fine = self.pubs, PUB, lambda q: self.open(q, d, t+.6)
            at = self.last(p, d)[1]
            q = self.choose(pool, at, r, 34 if i else max(40, self.far(at, self.heart)*1.2), None, fine)
            if q is not None and self.go([p], d, t, int(q), why, stay=.4+.5*r.random(), late=22.6 if a < 18 else 26.8):
                ok = True
            t += .3
        if ok:
            self.home([p], d, 0)
        return ok

    def evening(self, p, d, r, s, small, grown):
        F = self.F
        a = p.exact()
        tags = F.tags[p.n]
        if self.last(p, d)[1] != self.homes[p.n] or 'care' in tags or (p.n, d) in self.date_of or (p.n, d) in self.sits:              # he is expected somewhere
            return
        early = s is not None and s[0] < 6.6
        if a > 16 and not small and not early and self.now[p.n, d] < 20.2 and self.alone_to_the_pictures(p, d, r):
            self.home([p], d, 0)
            return
        for key in F.club.get(p.n, ()):
            c = self.club[key]
            if c[4] == d and c[6] > 17.5 and self.now[p.n, d] < c[5]:
                place = self.at.get(c[7])
                if a < 14 and c[6]+self.trip([p], c[6], place, self.homes[p.n])[0] > 21.1:
                    continue
                if self.walk(self.homes[p.n], place, self.pace[p.n]) < 2.2 and self.by([p], d, c[5], place, SEE, sharp=True, stay=c[6]-c[5]-.05, late=23.2 if a < 18 else 25, flags=INSIDE):
                    self.meet.setdefault(p.n, []).append((d, c[5], 'club.'+key, ()))
                    self.home([p], d, c[6])
                    return
        if small and all(self.last(q, d)[1] != self.homes[q.n] or q is p or q.exact() < 15 for q in grown):
            return                                          # somebody stays with them
        keen = .5 if a < 30 else .34 if a < 45 else .18 if a < 62 else 0
        if a >= 14 and not small and not (p.job and p.job[1] in ('landlord', 'clergy', 'imam')) and r.random() < keen*(1.15 if d == 4 else 1.3 if d == SAT else .3 if d in (3, HOL) else .12) and self.out_tonight(p, d, r):
            return
        if a >= 18 and 'pub' in tags and not (p.job and p.job[1] == 'landlord'):
            nights = 1+int(rnd('nights', p.n)*(3.2 if a < 60 else 2.2))
            mine = sorted(range(7), key=lambda q: rnd('night', p.n if rnd('pn', p.n) < .6 else (self.site(p.job[0], 0) if p.job and p.job[0] in self.T.site else p.n), q)-(.35 if q in (4, 5) else 0))[:nights]
            dd = 4 if d == HOL else d
            if dd in mine and not (early and dd not in (4, 5)) and self.now[p.n, d] < 20.8:
                pub = self.pub(p)
                t = 19+1.8*r.random()
                last = 22.2 if d == SUN else 22.9
                if pub is not None and self.go([p], d, t, pub, PUB, stay=.6, late=25.6):
                    self.meet.setdefault(p.n, []).append((d, round(t*2)/2, 'pub', ()))
                    end = min(last+.35, max(self.now[p.n, d]+.4, 21+2.2*r.random()))
                    self.home([p], d, end)
                    return
        if a >= 14 and r.random() < (.10 if a < 60 else .05) and self.now[p.n, d] < 19:
            q = self.choose(self.eats if a > 17 else self.rests, self.homes[p.n], r, 60, None, lambda q: self.open(q, d, 19.2) or a < 18)
            if q is not None and self.go([p], d, 18.6, q, SEE, stay=.6, late=21.4 if a < 18 else 24):
                self.home([p], d, 0)
        elif 'dog' in tags and p is self.T.head(p.hh) and self.now[p.n, d] < 20 and r.random() < .6:
            q = self.choose(self.rests, self.homes[p.n], r, 40)
            if self.go([p], d, 18.5+1.8*r.random(), q, REST, stay=.12, late=23.5):
                self.home([p], d, 0)

    def pub(self, p):
        """The one he calls his."""
        if p.n not in self.local:
            pool = sorted(self.pubs, key=lambda q: self.far(q, self.homes[p.n])+40*rnd('pub', p.n, q))
            m = self.T.mate(p)
            self.local[p.n] = self.local.get(m.n) if m is not None and m.n in self.local else pool[0] if pool else None
        return self.local[p.n]
