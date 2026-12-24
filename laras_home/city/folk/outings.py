"""What a town does besides working, shopping and sitting on benches. Part of weeks.py.

Errands of a kind (the pension, a parcel, a lost umbrella, a grazed knee), tea at the Grand, a film for the evening; and that people go
out with each other: whoever is courting fetches her at her door and sees her home, friends of twenty go out by three and four, and
not everybody by himself from bar to bar.

And the days that are like no other: a home match, a bank holiday, the hot weeks of August, December. Each is one of the eight days of
the week with something changed for those it concerns (SPECIAL); the rest of the town has its Saturday as ever.
"""
import re
from collections import Counter
from pathlib import Path
from random import Random

import numpy as np

from .persons import rnd
from .posts import HOUSES
from .rooms import ROOMS

HOME, WORK, SCHOOL, SHOP, LUNCH, PUB, BACK, SEE, MARKET, REST, STATION = range(11)
INSIDE = 1
MON, TUE, WED, THU, FRI, SAT, SUN, HOL = range(8)

# How many a house holds at once besides its own people: about what it has seats for, and in the pictures all of the stalls.
# How often going out means the pictures.
# What takes somebody of fourteen into a shop, and what one buys in December; '' stands for every other trade.
YOUNG = {'': 0, 'newsagent': 7, 'baker': 4, 'cakes': 4, 'toys': 4, 'records': 5, 'video': 3, 'grocer': 2, 'books': 1.5, 'cycles': 1.5, 'tackle': .5, 'shoes': .7, 'second_hand': .7}
GIFTS = {'': 0, 'toys': 6, 'books': 5, 'records': 5, 'outfitter': 4, 'shoes': 2, 'jeweller': 2.5, 'electrical': 3, 'florist': 1.5, 'cakes': 3, 'deli': 2.5, 'chemist': 3, 'leather': 2, 'photo': 1.5, 'cycles': 1.5, 'wool': 1.5, 'maps': 1, 'gallery': 1, 'antiques': 1,
         'butcher': 2, 'greengrocer': 2, 'furnisher': 1, 'pianos': .1}
PICTURES = {'date': .42, 'couple': .36, 'friends': .2, 'mates': .24, 'pair': .24}
HOLDS = {'sovereign': 90, 'bengal': 26, 'grand_hotel': 22, 'post_office': 13, 'casualty': 15, 'police_desk': 5, 'buffet': 18, 'booking_hall': 18, 'victory_video': 9, 'brights': 7, 'courier_news': 3, 'radio_971': 2}
SHOWS = (14.25, 17.5, 20.25)                        # an hour and three quarters each: city_rooms, the board in the hall

# The days that are different: name, the day of the week they are made of. Their numbers are 8 and on, in citizens.dat too.
SPECIAL = (('match', SAT), ('bank', SUN), ('beach', HOL), ('summer', SAT), ('hot_sunday', SUN), ('december', SAT), ('late_shops', THU))
NUMBER = {name: 8+i for i, (name, _) in enumerate(SPECIAL)}
BASE = {8+i: base for i, (_, base) in enumerate(SPECIAL)}
FOUL = 128                                          # added to the number of a plan: weather in which nobody sits on a bench


def weather():
    """[(sky, warm, wind)] of the 365 days, as src/year_air.h has them."""
    text = (Path(__file__).resolve().parents[3]/'src'/'year_air.h').read_text(encoding='ascii')
    body = text[text.index('month[12]'):text.index('const auto d = almanac')]
    words = ' '.join(re.findall(r'"([^"]*)"', body)).split()
    assert len(words) == 365, len(words)
    return [(w[0], int(w[2]), int(w[3])) for w in words]


def calendar():
    """The plan of every day of the year, 1 January first: 0..6 a weekday from Monday, 7 school holidays, 8.. SPECIAL; and FOUL. citizens.dat has it
    as it is here, so that the street, the minds and the sheets go by the same."""
    bank = {0: SUN, 86: SUN, 89: 'bank', 124: 'bank', 145: 'bank', 236: 'bank', 358: SUN, 359: 'bank'}
    away = ((0, 5), (47, 51), (85, 100), (145, 149), (204, 244), (299, 303), (353, 364))
    out = []
    for y, (sky, warm, wind) in enumerate(weather()):
        week = (y+2) % 7                            # 1 January 1997 is a Wednesday
        plan = bank.get(y, HOL if week < 5 and any(a <= y <= b for a, b in away) else week)
        fine = sky in 'cfe'
        if y not in bank:
            if week == SAT and (y < 122 and (115-y) % 14 == 0 or y >= 220 and (y-220) % 14 == 0 and y not in (248, 360)):
                plan = 'match'
            elif week == SAT and 333 <= y <= 353:
                plan = 'december'
            elif week == SAT and 150 <= y <= 262 and warm > 6 and fine:
                plan = 'summer'
            elif week == SUN and 120 <= y <= 262 and warm > 6 and fine:
                plan = 'hot_sunday'
            elif plan == HOL and 204 <= y <= 244 and warm > 6 and sky in 'cfeto':
                plan = 'beach'
            elif week == THU and 330 <= y <= 352:
                plan = 'late_shops'
        out.append(NUMBER.get(plan, plan) | (FOUL if sky in 'RrS' or wind > 7 else 0))
    return out


class Outings:
    # ------------------------------------------------------------------------------------------------ the houses
    def venues(self):
        self.house = {name: self.bound['r', name] for name in HOUSES if ('r', name) in self.bound}
        self.hours_at = {self.bound['r', n]: q[5] for n, q in ROOMS.items() if q[5] and ('r', n) in self.bound}
        self.hours_at.update({q: HOUSES[n]['hours'] for n, q in self.house.items()})
        self.there, self.pools = Counter(), {}
        self.dates, self.date_of, self.sits = [], {}, set()
        near = lambda u, v, kinds, reach: [int(q) for q in np.concatenate([self.by_kind[k] for k in kinds]) if np.hypot(self.x[q]-u, self.z[q]-v) < reach]
        self.beach = near(333, 100, ('quay', 'bench', 'grass'), 26) or [int(q) for q in self.by_kind['quay'][:40]]
        self.parks = near(309, 397, ('bench', 'grass'), 26)+near(92, 266, ('bench', 'grass'), 24)+near(207, 416, ('bench', 'grass'), 14)
        self.front = near(345, 184, ('quay', 'bench'), 30) or self.beach
        spots = [near(u, v, ('monument', 'bench', 'quay', 'phone'), 9)[:2] for u, v in ((198, 294), (209.8, 178), (266, 341), (333, 104), (345, 184), (251, 300), (207, 416), (309, 397), (92, 266), (132, 420), (60, 120), (240, 220))]
        self.known_spots = sorted({q for s in spots for q in s})        # the cross, the Sovereign, Exchange Square, the pier, the station clock ..
        self.town = [q for q in self.shops if np.hypot(self.x[q]-self.x[self.heart], self.z[q]-self.z[self.heart]) < 55]

    def is_open(self, q, d, h):
        """A house one can walk into, by its own hours; None: it is none of them."""
        if q not in self.hours_at:
            return None
        day = self.hours_at[q][((2 if d == HOL else d)+1) % 7]
        return any(day[i]+.02 <= h <= day[i+1]-.3 for i in range(0, len(day), 2))

    def there_by(self, crew, d, h, place):
        """Can they be there by then?"""
        v = min(self.pace[q.n] for q in crew)
        return all(self.now[q.n, d]+self.walk(self.last(q, d)[1], place, v) <= h+.05 for q in crew)

    def visit(self, crew, name, d, h, stay, why=SEE, late=28.4, prompt=False):
        """To one of the houses at h, if it is open and not full."""
        place = self.house.get(name)
        if place is None or not self.is_open(place, d, h+.1) or prompt and not self.there_by(crew, d, h, place):
            return False
        bins = [(name, d, int(h*4)+i) for i in range(int(stay*4)+1)]
        if any(self.there[b]+len(crew) > HOLDS.get(name, 9) for b in bins):
            return False
        if not self.by(crew, d, h, place, why, sharp=True, stay=stay, late=late):
            return False
        for b in bins:
            self.there[b] += len(crew)
        return True

    # ------------------------------------------------------------------------------------------------ by day
    def business(self, crew, p, d, r):
        """What has to be seen to: once in a few weeks for most, once a week for a pension."""
        a, home = p.exact(), self.homes[p.n]
        near = lambda name, reach: name in self.house and self.far(home, self.house[name]) < reach
        open_day, which = d < SUN or d == HOL, rnd('which', p.n)          # HOL stands for any weekday of the school holidays: two pension days in five
        mine = which < .5 if d == TUE else which >= .5 if d == THU else d == HOL and which < .4
        if mine and a >= (60 if p.sex == 'f' else 65) and near('post_office', 230) and rnd('pension', p.n) < .75:
            return self.visit(crew, 'post_office', d, 9.2+2.4*r.random(), .3, SHOP)
        if (d == MON or d == HOL and which > .8) and a < 45 and p.sex == 'f' and len(crew) > 1 and near('post_office', 110) and rnd('allowance', p.n) < .6:
            return self.visit(crew, 'post_office', d, 9.5+2*r.random(), .25, SHOP)
        t = rnd('errand', p.n, d)
        if open_day and (t < .17 and near('post_office', 150) or t < .11 and near('post_office', 230)):
            return self.visit(crew, 'post_office', d, 9.6+(2.4 if d == SAT else 6)*r.random(), .2, SHOP)
        if .17 <= t < .182 and near('police_desk', 120):           # an umbrella, a neighbour's hedge, papers to be shown within seven days
            return self.visit([p], 'police_desk', d, 10+7*r.random(), .35)
        if open_day and d != SAT and .19 <= t < .198 and near('courier_news', 100):
            return self.visit([p], 'courier_news', d, 10+6*r.random(), .2)
        if .20 <= t < (.24 if d in (WED, FRI, SUN) else .215) and near('booking_hall', 140):                                # somebody comes in on the 14.10
            return self.visit(crew, 'booking_hall', d, 12+5*r.random(), .4) and (r.random() > .7 or self.visit(crew, 'buffet', d, self.now[p.n, d]+.05, .4) or True)
        if open_day and d != SAT and .25 <= t < .258 and near('radio_971', 90) and 15 < a < 70:
            return self.visit([p], 'radio_971', d, 11+5*r.random(), .3)
        return False

    def mishaps(self, who, grown, d, r):
        """A knee, a thumb, a chest: with somebody, and it takes as long as it takes."""
        if 'casualty' not in self.house:
            return
        for p in who:
            a = p.exact()
            risk = .0045 if a < 5 else .0065 if a < 15 else .0022 if a < 60 else .0040
            if rnd('hurt', p.n, d) > risk*(1.6 if d in (SAT, SUN) else 1) or self.last(p, d)[1] != self.homes[p.n]:
                continue
            with_ = next((q for q in grown if q is not p and self.last(q, d)[1] == self.homes[q.n] and q.exact() < 80), None)
            if a < 16 and with_ is None:
                continue
            crew = [with_, p] if with_ is not None and (a < 16 or a > 66 or r.random() < .5) else [p]
            t = max([10+8*r.random()]+[self.now[q.n, d]+.2 for q in crew])
            if t < 21 and self.visit(crew, 'casualty', d, t+.4, 1.1+1.6*r.random(), late=30):
                self.home(crew, d, 0)

    def tea_at_the_grand(self, crew, p, d, r):
        """Once in a while, with somebody, in the good coat."""
        a = p.exact()
        if a < 24 or p.status < 1.6 and r.random() < .6 or rnd('tea', p.n, d) > (.036 if d in (SAT, SUN) else .018)*(1.7 if a > 55 else 1):
            return False
        if self.far(self.homes[p.n], self.house.get('grand_hotel', self.homes[p.n])) > 200:
            return False
        return self.visit(crew[:3], 'grand_hotel', d, 15+1.7*r.random(), .9)

    def alone_to_the_pictures(self, p, d, r):
        """On a Tuesday, in the middle of a row."""
        return rnd('flicks', p.n, d) < (.05 if 'cinema_goer' in self.F.tags[p.n] else .004) and self.all_to_a_film([p], d, r.choice((17., 18, 19.9)), 20.75)

    # ------------------------------------------------------------------------------------------------ with each other
    def free_evening(self, p, d):
        s = self.shift(p, d) if p.job else None
        if s is not None and s[1] > 18.7 and s[0] < 23:
            return False
        nxt = self.shift(p, {SAT: SUN, SUN: MON, HOL: HOL}.get(d, d+1)) if p.job else None
        return not (nxt is not None and nxt[0] < 6.8)

    def in_by(self, p, d, t):
        """Is he home from work by then, and stays?"""
        s = self.shift(p, d) if p.job else None
        return self.free_evening(p, d) and (s is None or s[2] is None or s[0] > 22 or s[1]+self.walk(s[2], self.homes[p.n], self.pace[p.n]) < t)

    def plan_dates(self):
        """Who goes out with whom, and when; the rest of the evening keeps clear of it (one_day), and keep_dates() does it."""
        F, T = self.F, self.T
        L = [p for p in F.L if p.n in self.homes]
        care = lambda p: 'care' in F.tags[p.n]
        taken = set()

        def plan(kind, crew, d, t):
            if len({q.n for q in crew}) < 2 or any((q.n, d) in taken or (q.n, d) in self.sits for q in crew):
                return False
            sitters = []                                    # where there is a small one somebody stays in with him, all evening
            for q in crew:
                if q.exact() > 16 and any(k.exact() < 13 and k not in crew for k in q.hh.who):
                    z = next((z for z in sorted(q.hh.who, key=lambda z: -z.exact()) if z.exact() >= 16 and z not in crew and z.n in self.homes and (z.n, d) not in taken and (self.in_by(z, d, t-.7) if t > 17 else self.shift(z, d) is None)), None)
                    if z is None:
                        return False
                    sitters.append((z.n, d))
            self.sits.update(sitters)
            for q in crew:
                taken.add((q.n, d))
                self.date_of[q.n, d] = len(self.dates)
            self.dates.append((kind, [q.n for q in crew], d, t))
            return True
        # ---- courting
        self.courting = set()
        for p in L:
            for n, q in sorted(F.tie[p.n].items()):
                if q[0] == 'love' and p.n < n and n in self.homes:
                    a, b = (p, self.P[n]) if p.sex == 'm' or self.P[n].sex == 'f' and p.sex == self.P[n].sex else (self.P[n], p)
                    if min(a.exact(), b.exact()) < 18 or a.hh is b.hh:
                        continue
                    self.courting.add((a.n, b.n))
                    for d, much in ((SAT, .85), (FRI, .45), (WED, .35), (HOL, .4)):
                        if rnd('date', a.n, b.n, d) < much and self.free_evening(a, d) and self.free_evening(b, d):
                            plan('date', [a, b], d, 18.6+1.1*rnd('when', a.n, d))
                    if rnd('walk', a.n, b.n) < .7:
                        plan('walk', [a, b], SUN, 14.2+1.2*rnd('when', a.n, SUN))
        # ---- married, and out for once
        for p in L:
            m = T.mate(p)
            if m is None or m.n < p.n or m.n not in self.homes or p.hh is not m.hh or care(p) or care(m) or min(p.exact(), m.exact()) < 18 or max(p.exact(), m.exact()) > 80:
                continue
            kids = [k for k in p.hh.who if k.exact() < 14]
            for d, much in ((SAT, .15), (FRI, .10), (WED, .03), (TUE, .02), (THU, .03), (HOL, .04)):
                if rnd('couple', p.n, d) < much*(1 if not kids else .6) and self.free_evening(p, d) and self.free_evening(m, d):
                    plan('couple', [p, m], d, 18.7+1.2*rnd('when', p.n, d))
        # ---- by three and four: friends of that age
        order = sorted(L, key=lambda p: rnd('gang', p.n))
        for d in (FRI, SAT, HOL):
            for p in order:
                a = p.exact()
                if not 18 <= a < 31 or (p.n, d) in taken or care(p) or rnd('gang', p.n, d) > (.62 if d == SAT else .5 if d == FRI else .15) or not self.free_evening(p, d):
                    continue
                pals = [self.P[n] for n, q in sorted(F.tie[p.n].items(), key=lambda z: -z[1][2]) if q[0] != 'love' and q[2] > 48 and n in self.homes and 18 <= self.P[n].exact() < 34]
                pals = [q for q in pals if (q.n, d) not in taken and self.free_evening(q, d) and not (T.mate(q) is not None and any(k.exact() < 12 for k in q.hh.who))]
                if pals:
                    plan('friends', [p]+pals[:3], d, 19+1.2*rnd('when', p.n, d))
        # ---- fourteen, and the town is theirs until tea
        for d in (SAT, HOL):
            for p in order:
                if not 12 <= p.exact() < 17 or (p.n, d) in taken or rnd('mates', p.n, d) > (.6 if d == SAT else .35):
                    continue
                pals = [self.P[n] for n, q in sorted(F.tie[p.n].items(), key=lambda z: -z[1][2]) if q[2] > 48 and n in self.homes and abs(self.P[n].exact()-p.exact()) < 2.5 and self.P[n].exact() >= 12 and (n, d) not in taken]
                if pals:
                    plan('mates', [p]+pals[:3], d, 13.2+.8*rnd('when', p.n, d))
        # ---- and the afternoons of those who have them
        for p in order:
            if not 45 <= p.exact() < 82 or care(p):
                continue
            pals = [self.P[n] for n, q in sorted(F.tie[p.n].items(), key=lambda z: -z[1][2]) if q[0] != 'love' and q[2] > 52 and n in self.homes and 40 <= self.P[n].exact() < 84 and not care(self.P[n])]
            for d in (TUE, WED, FRI):
                pal = next((q for q in pals if (q.n, d) not in taken and self.shift(q, d) is None), None)
                if pal is not None and (p.n, d) not in taken and self.shift(p, d) is None and rnd('pair', p.n, d) < .16:
                    plan('pair', [p, pal], d, 13.4+rnd('when', p.n, d))

    def fetch(self, crew, d, t):
        """The first of them calls for the others at their doors, if that is on the way; who it is not for comes by himself. [those together]"""
        lead = crew[0]
        got = [lead]
        for q in sorted(crew[1:], key=lambda q: self.far(self.homes[q.n], self.homes[lead.n])):
            door = self.homes[q.n]
            if self.last(q, d)[1] != door or self.now[q.n, d] > t+.6:
                continue
            if door != self.last(lead, d)[1]:
                if self.far(door, self.last(lead, d)[1]) > 46 or not self.go(got, d, t, door, SEE, stay=.04):
                    continue
            for z in got:
                self.now[z.n, d] = max(self.now[z.n, d], self.now[q.n, d])
            got.append(q)
        return got

    def under_the_clock(self, crew, d, t):
        """Too far to call for each other: they meet, at the hour they said, somewhere everybody knows."""
        best, least = None, 1e9
        for q in self.known_spots:
            way = [self.now[p.n, d]*0+self.walk(self.last(p, d)[1], q, self.pace[p.n]) for p in crew]
            if max(way) < 2.1 and sum(way)+.4*rnd('spot', crew[0].n, d, q) < least and self.room_at(q, d, t+.5, len(crew)):
                best, least = q, sum(way)+.4*rnd('spot', crew[0].n, d, q)
        if best is None:
            return False
        at = max([t+.5]+[self.now[p.n, d]+self.walk(self.last(p, d)[1], best, self.pace[p.n])+.1 for p in crew])
        if at > t+1.7:
            return False
        for p in crew:
            if not self.by([p], d, at-.12*rnd('early', p.n, d), best, SEE, stay=.03):
                for q in crew:                      # he does not come: the others do not wait for ever
                    if self.last(q, d)[1] == best:
                        self.now[q.n, d] = max(self.now[q.n, d], at+.3)
                return False
        for p in crew:
            self.now[p.n, d] = max(self.now[p.n, d], at)
        return True

    def see_home(self, crew, d):
        """Everybody to his own door, the nearest last."""
        lead, rest = crew[0], list(crew[1:])
        rest.sort(key=lambda q: -self.far(self.homes[q.n], self.homes[lead.n]))
        for q in rest:
            door = self.homes[q.n]
            if door == self.homes[lead.n]:
                self.home([lead]+[z for z in crew if z is not lead and self.homes[z.n] == door], d, 0)
                return
            left = [z for z in crew if self.last(z, d)[1] == self.last(lead, d)[1]]
            if self.far(self.last(lead, d)[1], door) < 120 and q in left and self.go([lead]+[z for z in left if z is not lead], d, 0, door, SEE, stay=.08, late=33):
                row = self.day[q.n, d][-1]          # for her that is home
                if row[2] == SEE:
                    row[2], row[3] = BACK, INSIDE
            elif q in left:
                self.home([q], d, 0)
        self.home([lead], d, 0)

    def keep_dates(self):
        kept = Counter()
        for kind, ns, d, t in self.dates:
            crew = [self.P[n] for n in ns if self.last(self.P[n], d)[1] == self.homes[n] and self.now[n, d] <= t+.4]
            r = Random(ns[0]*8+d+17)
            together = len(crew) > 1 and r.random() < PICTURES.get(kind, 0) and self.all_to_a_film(crew, d, t, 16.25 if kind in ('mates', 'pair') else 20.75)
            if len(crew) > 1 and not together:
                near = [q for q in crew[1:] if self.far(self.homes[q.n], self.homes[crew[0].n]) < 46]
                if near or self.homes[crew[1].n] == self.homes[crew[0].n]:
                    crew = self.fetch(crew, d, max(t, self.now[crew[0].n, d]))
                elif not self.under_the_clock(crew, d, t):
                    for q in crew:
                        self.home([q], d, 0)
                    kept[kind+' too far'] += 1
                    continue
            if len(crew) < 2:
                kept[kind+' alone'] += 1
                if crew:
                    self.see_home(crew, d)
                continue
            t = max([0 if together else t]+[self.now[q.n, d] for q in crew])
            for q in crew:
                self.now[q.n, d] = max(self.now[q.n, d], t)
            ok = 'film' if together else getattr(self, 'out_'+kind)(crew, d, t+.05, r)
            kept[kind if ok else kind+' nothing'] += 1
            if ok:
                for q in crew:
                    self.meet.setdefault(q.n, []).append((d, t, 'out.'+ok, tuple(z.n for z in crew if z is not q)[:3]))
            self.see_home(crew, d)
        self.kept = kept

    def all_to_a_film(self, crew, d, t, last):
        """They meet on the steps of the Sovereign, each from his own door."""
        place = self.house.get('sovereign')
        if place is None:
            return False
        for s in SHOWS:
            if not t-.3 <= s-.2 <= last or s-t > 2.6 or not self.is_open(place, d, s) or not all(self.there_by([q], d, s-.1, place) for q in crew):
                continue
            bins = [('sovereign', d, int(s*4)+i) for i in range(7)]
            if any(self.there[b]+len(crew) > HOLDS['sovereign'] for b in bins):
                return False
            went = [q for q in crew if self.by([q], d, s-.28+.12*rnd('early', q.n, d), place, SEE, stay=.1, late=28)]
            for q in went:
                self.now[q.n, d] = s+1.85
            for b in bins:
                self.there[b] += len(went)
            return len(went) == len(crew)
        return False

    def matinee(self, crew, d, r):
        """A wet Saturday, a dry one: the quarter past two, or for the bigger ones the half past five."""
        return self.all_to_a_film(crew, d, 13.7 if r.random() < .6 or min(q.exact() for q in crew) < 11 else 16.8, 17.4)

    def film(self, crew, d, t, r, last=20.75):
        for s in SHOWS:
            if t-.1 <= s-.2 <= last and s-t < 2.2 and self.visit(crew, 'sovereign', d, s-.25, 2.05, prompt=True):
                return True
        return False

    def bar(self, crew, d, t, r, near=None):
        at = self.last(crew[0], d)[1]
        q = self.choose(self.pubs, near if near is not None else at, r, max(34, min(70, self.far(at, self.heart)*1.2)), None, lambda q: self.open(q, d, t+.5))
        return q is not None and self.go(crew, d, t, int(q), PUB, stay=.7+.7*r.random(), late=27)

    def supper(self, crew, d, t, r):
        if r.random() < .45 and self.visit(crew, 'bengal', d, max(t+.3, 18.4), 1.2, late=27.5):
            return True
        pool = [q for q in self.eats if self.trade_at[q] in ('curry', 'chinese', 'bistro', 'chippy')] or self.eats
        q = self.choose(pool, self.last(crew[0], d)[1], r, 70, None, lambda q: self.open(q, d, t+.5))
        return q is not None and self.go(crew, d, t, int(q), SEE, stay=.9+.4*r.random(), late=27.5)

    def by_the_water(self, crew, d, t, r):
        at = self.last(crew[0], d)[1]
        fits = lambda q: self.room_at(q, d, max(t, self.now[crew[0].n, d])+.6, len(crew))
        pool = [q for q in self.front+self.beach if self.far(at, q) < 90 and fits(q)] or [int(q) for q in self.rests if self.far(at, q) < 40 and fits(q)]
        return bool(pool) and self.go(crew, d, t, r.choice(pool), SEE, stay=.35+.4*r.random(), late=27)

    def out_date(self, crew, d, t, r):
        u = r.random()
        done = ''
        if u < .40 and self.film(crew, d, t, r):
            done = 'film'
        elif u < .75 and self.supper(crew, d, t, r):
            done = 'supper'
        if (not done or r.random() < .5) and self.now[crew[0].n, d] < 22 and self.bar(crew, d, self.now[crew[0].n, d], r):
            done = done or 'bar'
        if r.random() < .45 and self.now[crew[0].n, d] < 23.4 and self.by_the_water(crew, d, 0, r):
            done = done or 'walk'
        return done

    def out_walk(self, crew, d, t, r):
        done = 'walk' if self.by_the_water(crew, d, t, r) else ''
        if r.random() < .4:
            q = self.choose(self.by_kind['cafe'], self.last(crew[0], d)[1], r, 40, None, lambda q: self.open(q, d, self.now[crew[0].n, d]+.3))
            if q is not None and self.go(crew, d, 0, int(q), SEE, stay=.6):
                done = 'cafe'
        return done or ('walk' if self.rest_crew(crew, d, r, .6) else '')

    def out_couple(self, crew, d, t, r):
        u = r.random()
        if u < .38 and self.film(crew, d, t, r):
            if r.random() < .3 and self.now[crew[0].n, d] < 22:
                self.bar(crew, d, self.now[crew[0].n, d], r)
            return 'film'
        if u < .82 and self.supper(crew, d, t, r):
            return 'supper'
        return 'bar' if self.bar(crew, d, t, r) else ''

    def out_friends(self, crew, d, t, r):
        """From one bar to the next in the old town, and afterwards something hot."""
        if r.random() < .2 and self.film(crew, d, t, r):
            return 'film'
        n, end = 0, 23.1
        for i in range(3):
            t = max(t, self.now[crew[0].n, d])
            if t > end-.6 or i == 2 and r.random() < .5:
                break
            n += self.bar(crew, d, t, r, self.heart if i == 0 else None)
        t = self.now[crew[0].n, d]
        if n and r.random() < .4 and t < 23:
            self.supper(crew, d, t, r)
        return 'bar' if n else ''

    def out_mates(self, crew, d, t, r):
        """Records, the arcade, chips; home for tea."""
        end = 17.6 if min(q.exact() for q in crew) < 14 else 18.6
        done = ''
        if r.random() < .28 and self.film(crew, d, t, r, 16.25):
            return 'film'
        for i in range(3):
            t = max(t, self.now[crew[0].n, d])
            if t > end-1:
                break
            pool = self.town if r.random() < .6 else self.eats if i else self.rests
            fits = lambda q: self.open(q, d, t+.5)
            q = self.in_town(self.last(crew[0], d)[1], r, 60, YOUNG, fits, crew[0], d) if pool is self.town else self.choose(pool, self.last(crew[0], d)[1], r, 60, None, fits)
            if q is not None and self.go(crew, d, t, int(q), SHOP if pool is self.town else SEE, stay=.3+.4*r.random(), late=end+.6):
                done = 'town'
        return done

    def out_pair(self, crew, d, t, r):
        """Two of sixty with an afternoon: a film for the pensioners' price, tea, or a bench and the news."""
        u = r.random()
        if u < .3 and self.film(crew, d, t, r, 14.3):
            return 'film'
        if u < .55 and self.visit(crew, 'grand_hotel', d, max(t+.3, 15), .9):
            return 'tea'
        q = self.choose(self.by_kind['cafe'], self.last(crew[0], d)[1], r, 50, None, lambda q: self.open(q, d, t+.4))
        if q is not None and self.go(crew, d, t, int(q), SEE, stay=.7):
            if r.random() < .4:
                self.rest_crew(crew, d, r, .4)
            return 'cafe'
        return 'walk' if self.rest_crew(crew, d, r, .7) else ''

    # ------------------------------------------------------------------------------------------------ once more through it
    def rows_of(self, n, v):
        return self.day.get((n, v)) or self.day[n, BASE.get(v, v)]

    def own_rows(self, n, v):
        """The same, to be changed: on a day like no other he gets a day of his own for it."""
        if (n, v) not in self.day:
            self.day[n, v] = [[*z[:5], tuple(z[5])] for z in self.day[n, BASE[v]]]
        return self.day[n, v]

    def lines(self, n, v):
        """How many lines a day has when every ride is written into it."""
        rows = self.rows_of(n, v)
        out = len(rows)
        for z in rows[1:]:
            k = z[4] if z[4] >= 0 else n
            r = self.taken(k, v, z)
            out += 0 if r is None else 1 if r[0] is None else 2
        return out

    def ways_out(self, n, v, mates=()):
        """[(from, to, i, j)]: every time he leaves the house for his own pleasure and comes back, alone or with those of his household."""
        rows, home, out, i = self.rows_of(n, v), self.homes[n], [], 1
        while i < len(rows):
            j = i
            while j < len(rows) and rows[j][1] != home:
                j += 1
            if j > i and j < len(rows) and rows[i-1][1] == home and all(z[2] in (SHOP, SEE, PUB, MARKET, REST, BACK) and (z[4] < 0 or z[4] in mates) and all(o in mates for o in z[5]) for z in rows[i:j+1]):
                out.append((rows[i][0], rows[j][0], i, j))
            i = j+1
        return out

    def stay_in(self, n, v, way, mates):
        """He does not go; and whoever of the house would have gone along does not either."""
        gone = {(z[0], z[1]) for z in self.rows_of(n, v)[way[2]:way[3]+1]}
        with_ = {o for z in self.rows_of(n, v)[way[2]:way[3]+1] for o in (*z[5], z[4]) if o >= 0} | {n}
        if any(sum((z[0], z[1]) in gone for z in self.rows_of(o, v)) != len(gone) for o in with_):
            return False
        for o in with_:
            rows = self.own_rows(o, v)
            rows[:] = [z for z in rows if (z[0], z[1]) not in gone]
            if v < 8 and o in self.meet:
                self.meet[o] = [z for z in self.meet[o] if z[0] != v or not way[0]/60-.7 <= z[1] <= way[1]/60]
        return True

    def wait_for(self, who, v, t):
        """Whoever goes to work just before somebody else comes in waits for him at the door."""
        home = self.homes[who[0].n]
        after = min((b for p in who if p.exact() >= 14 for z in self.rows_of(p.n, v) if z[1] == home for b in [self.on_the_bus(p.n, v, z) or z[0]] if b > t), default=None)
        if after is None or after-t > 110:
            return False
        for p in who:
            if p.exact() < 14:
                continue
            rows = self.rows_of(p.n, v)
            i = next((i for i, z in enumerate(rows) if z[0] == t and i and z[1] != home and z[4] < 0 and not z[5]), None)
            if i is None:
                continue
            d = v if (p.n, v, t, rows[i][1]) in self.buses else BASE.get(v, v)
            ride = self.buses.get((p.n, d, t, rows[i][1]))
            way = ride[3]-t if ride else round(self.foot(home, rows[i][1], self.pace[p.n])*60)
            if i+1 < len(rows) and after+2+way > rows[i+1][0]-10:
                continue
            row = self.own_rows(p.n, v)[i]
            row[0] = after+2
            if ride:
                self.buses[p.n, v, after+2, row[1]] = tuple(None if k is None else k if j < 2 else k+after+2-t for j, k in enumerate(ride))
            return True
        return False

    def put_right(self):
        """The evenings out and the days like no other lie over the days of the houses. Is everybody home at the end, is somebody with the small ones,
        and has a day more lines than are read of it?"""
        was = Counter()
        for v in range(8+len(SPECIAL)):
            for h in self.T.H:
                who = [p for p in h.who if p.n in self.homes]
                if not who or v > 7 and not any((p.n, v) in self.day for p in who):
                    continue
                mates = {p.n for p in who}
                for p in who:
                    if (p.n, v) in self.day and self.last(p, v)[1] != self.homes[p.n]:
                        z = self.last(p, v)
                        after = min((y[0] for y in self.rows_of(z[4], v) if y[0] > z[0]), default=z[0]+90) if z[4] >= 0 else z[0]+90
                        self.now[p.n, v] = after/60
                        self.home([p], v, 0)
                        was['sent home'] += 1
                for k in who:
                    if k.exact() >= 8:
                        continue
                    for _ in range(8):
                        t = self.alone(k, who, v)
                        if t is None:
                            break
                        some = sorted((w[1]-w[0], p.n, w) for p in who if p.exact() >= 14 for w in self.ways_out(p.n, v, mates) if w[0] <= t < w[1])
                        if not any(self.stay_in(n, v, w, mates) for _, n, w in some) and not self.wait_for(who, v, t):
                            was['a child alone'] += 1
                            self.say(f'  {k.g} {k.s}, {k.exact():.0f}, alone on day {v} at {t//60}.{t%60:02d}: '+'; '.join(f'{p.g} '+' '.join(f'{z[0]//60}.{z[0]%60:02d}:{z[2]}{"*" if z[4] >= 0 or z[5] else ""}' for z in self.rows_of(p.n, v)) for p in who))
                            break
                        was['stayed in'] += 1
                for p in who:
                    while (p.n, v) in self.day and self.lines(p.n, v) > 24:
                        some = sorted((w[1]-w[0], w) for w in self.ways_out(p.n, v))
                        if not any(self.stay_in(p.n, v, w, ()) for _, w in some):
                            was['too long a day'] += 1
                            break
                        was['did not go out once more'] += 1
        self.say('looked at once more: '+', '.join(f'{k} {n}' for k, n in sorted(was.items())))

    def alone(self, k, who, v):
        """The minute from which a small one is in the house by himself for longer than a quarter of an hour's shopping, or None."""
        def at(n, t):
            z = [z for z in self.rows_of(n, v) if z[0] <= t][-1]
            return z[1] if (self.on_the_bus(n, v, z) or 0) <= t else -1
        if k.hh.n in self.minder and self.homes[self.minder[k.hh.n]] == self.homes[k.n]:
            return None
        old = [p.n for p in who if p.exact() >= 14]
        times = sorted({b for n in old+[k.n] for z in self.rows_of(n, v) for b in (z[0], self.on_the_bus(n, v, z) or z[0])})
        since = None
        for t in times:
            if not 300 <= t < 28*60:
                continue
            if at(k.n, t) == self.homes[k.n] and not any(at(n, t) == self.homes[k.n] for n in old):
                since = t if since is None else since
            elif since is not None:
                if t-since > (45 if k.exact() >= 5 else 25):        # less than that is next door's ear at the wall
                    return since
                since = None
        return since

    # ------------------------------------------------------------------------------------------------ days like no other
    def special(self):
        """self.day[n, 8..] for whom it concerns: until some hour as on the day of the week, and then otherwise."""
        self.sp = {name: Counter() for name, _ in SPECIAL}
        for name, base in SPECIAL:
            getattr(self, 'on_'+name)(NUMBER[name], base)

    def till(self, crew, v, base, hour):
        """They have had that day until then, and are at home. False: somebody is at work, or out with somebody who does not come along."""
        ns = {q.n for q in crew}
        for q in crew:
            if (q.n, v) in self.day:
                return False
            left = [k for k in q.hh.who if k.exact() < 8 and k.n not in ns]
            if left and not any(z.exact() >= 16 and z.n not in ns and z.n in self.homes and (z.n, v) not in self.day and self.grown_free(z, base) and self.at_home(z, base, hour) for z in q.hh.who):
                return False                                # nobody would be with them
            rows = self.day[q.n, base]
            keep = [z for z in rows if z[0] <= hour*60]
            cut = rows[len(keep):]
            if keep[-1][1] != self.homes[q.n] or any(z[2] in (WORK, SCHOOL) or z[4] >= 0 and z[4] not in ns or any(o not in ns for o in z[5]) for z in cut):
                return False
            if len(keep) > 1 and self.there_at(q.n, base, keep) > hour+.3:
                return False
        for q in crew:
            rows = [z for z in self.day[q.n, base] if z[0] <= hour*60]
            self.day[q.n, v] = [[*z[:5], tuple(z[5])] for z in rows]
            self.now[q.n, v] = max(hour, self.there_at(q.n, base, rows)+.1)
        return True

    def there_at(self, n, d, rows):
        """The hour at which he is where the last of these lines of his day takes him."""
        z = rows[-1]
        k = z[4] if z[4] >= 0 else n
        r = self.buses.get((k, d, z[0], z[1]))
        if r is not None:
            return r[3]/60+(self.foot(r[1], z[1], self.pace[n]) if r[0] is not None else 0)
        crew = [n, k, *z[5]]
        return z[0]/60+(self.foot(rows[-2][1], z[1], min(self.pace[q] for q in crew)) if len(rows) > 1 else 0)

    def then(self, crew, v, base):
        """And the evening as ever, if they are home for it."""
        ns = {q.n for q in crew}
        for q in crew:
            if self.last(q, v)[1] != self.homes[q.n]:
                continue
            rows = self.day[q.n, base]
            for i, z in enumerate(rows[1:], 1):
                if z[0]/60 >= self.now[q.n, v] and rows[i-1][1] == self.homes[q.n]:
                    rest = rows[i:]
                    if all((z[4] < 0 or z[4] in ns or (z[4], v) not in self.day) and all(o in ns or (o, v) not in self.day for o in z[5]) for z in rest):
                        self.day[q.n, v] += [[*z[:5], tuple(z[5])] for z in rest]
                    break
        # Nobody is led by somebody whose evening has changed.
        for q in crew:
            rows = self.day[q.n, v]
            good = [z for z in rows if z[4] < 0 or any(y[0] == z[0] and y[1] == z[1] for y in self.day.get((z[4], v), self.day.get((z[4], base), ())))]
            if len(good) != len(rows):
                self.day[q.n, v] = good if good[-1][1] == self.homes[q.n] else good+[[min(28*60, good[-1][0]+90), self.homes[q.n], HOME, INSIDE, -1, ()]]

    def at_home(self, p, d, hour):
        """In from that hour until the evening."""
        rows = self.day[p.n, d]
        now = [z for z in rows if z[0] <= hour*60][-1]
        return now[1] == self.homes[p.n] and not any(hour*60 < z[0] < 19*60 for z in rows)

    def grown_free(self, p, base):
        return p.job is None or self.shift(p, base) is None

    def on_match(self, v, base):
        """Three o'clock, City Rovers at home: a drink before it if one is old enough, and the way back in a crowd."""
        ground = self.site('rovers', 0)
        if ground is None:
            return
        F = self.F
        fans = [p for p in F.L if p.n in self.homes and 15 < p.exact() < 80 and 'care' not in F.tags[p.n] and rnd('fan', p.n) < (.9 if 'rovers' in F.tags[p.n] else (.17 if p.sex == 'm' else .03)*(1.4 if p.exact() < 40 else 1))]
        for p in sorted(fans, key=lambda p: rnd('turn', p.n)):
            if (p.n, v) in self.day or not self.grown_free(p, base):
                continue
            r = Random(p.n+5)
            kids = [k for k in p.hh.who if 6 < k.exact() < 16 and k is not p and (k.sex == 'm' or r.random() < .3)][:2] if p.exact() > 24 else []
            pals = [self.P[n] for n, q in sorted(F.tie[p.n].items()) if n in self.homes and 'rovers' in F.tags[n] and q[2] > 45 and self.P[n].exact() > 15 and (n, v) not in self.day and self.grown_free(self.P[n], base)][:2]
            crew = [p]+kids+pals
            hour = 12.2+.8*r.random()
            if not self.till(crew, v, base, hour):
                crew = [p]
                if not self.till(crew, v, base, hour):
                    continue
            drink = all(q.exact() > 17 for q in crew) and r.random() < .55
            together = [p]
            for q in crew[1:]:
                if self.homes[q.n] == self.homes[p.n]:
                    together.append(q)
                    self.now[p.n, v] = max(self.now[p.n, v], self.now[q.n, v])
            for q in crew:
                if q in together:
                    continue
                if self.far(self.homes[q.n], self.last(p, v)[1]) < 46 and self.go(together, v, 0, self.homes[q.n], SEE, stay=.03):
                    self.now[p.n, v] = max(self.now[p.n, v], self.now[q.n, v])
                    together.append(q)
            lone = [q for q in crew if q not in together]
            if drink:
                pool = [q for q in self.pubs if self.far(q, ground) < 70] or self.pubs
                self.go(together, v, 0, int(r.choice(pool)), PUB, stay=.5+.4*r.random())
            went = 0
            for some in [together]+[[q] for q in lone]:
                if self.by(some, v, 14.35+.45*r.random(), ground, SEE, stay=.1, flags=INSIDE):
                    went += len(some)
                    for q in some:
                        self.now[q.n, v] = max(self.now[q.n, v], 16.82+.12*r.random())
                    out = max(self.now[q.n, v] for q in some)
                    for q in some:
                        self.now[q.n, v] = out
                    if all(q.exact() > 17 for q in some) and r.random() < .3:
                        self.bar(some, v, out, r)
                self.see_home(some, v)
            self.sp['match']['at the ground'] += went
            self.then(crew, v, base)

    def families(self, v, base, share, pool, name, a=10.2, b=12.2, stay=(2.2, 4.2), flags=0, lone=.12):
        """Households that make a day of it: up to five of them, and whoever is eighteen with whom he likes."""
        pool = self.pools.setdefault(tuple(pool), np.array(pool))        # one array for good: choose() remembers by its id
        done = set()
        for p in self.F.L:
            h = p.hh
            if p.n not in self.homes or h.n in done:
                continue
            done.add(h.n)
            r = Random(h.n*31+v)
            who = [q for q in h.who if q.n in self.homes and 'care' not in self.F.tags[q.n] and q.exact() < 82 and (q.n, v) not in self.day]
            grown = [q for q in who if q.exact() >= 18 and self.grown_free(q, base)]
            kids = [q for q in who if q.exact() < 15]
            if not grown or r.random() > (share if kids else share*.45):
                continue
            crew = sorted(grown, key=lambda q: -q.exact())[:2]+sorted(kids, key=lambda q: q.exact())[:3]
            hour = a+(b-a)*r.random()
            if len(kids) > 3 and len(grown) < 3 or not self.till(crew, v, base, hour):
                continue
            q = self.choose(pool, self.homes[crew[0].n], r, 150, None, lambda q: all(self.room_at(q, v, hour+i, len(crew)) for i in (1, 2, 3)))
            if q is None or not self.go(crew, v, hour, int(q), SEE, stay=stay[0]+(stay[1]-stay[0])*r.random(), late=20.3 if kids else 28, flags=flags):
                for z in crew:
                    del self.day[z.n, v]
                continue
            t = self.now[crew[0].n, v]
            if t < 17.5 and r.random() < .5:
                z = self.choose(self.eats, self.last(crew[0], v)[1], r, 40, EAT_OUT, lambda q: self.open(q, base, t+.3))
                if z is not None:
                    self.go(crew, v, t, int(z), SEE, stay=.35)
            self.home(crew, v, 0)
            self.sp[name]['out for the day'] += len(crew)
            self.then(crew, v, base)
        for a_, b_ in sorted(self.courting):
            crew = [self.P[a_], self.P[b_]]
            r = Random(a_+v)
            if r.random() < .6 and all(self.grown_free(q, base) for q in crew) and self.till(crew, v, base, 12.5):
                got = self.fetch(crew, v, 12.6)
                if len(got) > 1:
                    q = self.choose(pool, self.last(crew[0], v)[1], r, 150, None, lambda q: self.room_at(q, v, 14, 2))
                    if q is not None and self.go(got, v, 0, int(q), SEE, stay=2+r.random()):
                        self.sp[name]['couples'] += 2
                self.see_home(got, v)
                for z in crew:
                    if z not in got:
                        self.home([z], v, 0)
                self.then(crew, v, base)

    def gone_away(self, v, base, share, name):
        """A fortnight somewhere else: nobody is at home, and next door has the key."""
        done = set()
        for p in self.F.L:
            h = p.hh
            if p.n not in self.homes or h.n in done:
                continue
            done.add(h.n)
            who = [q for q in h.who if q.n in self.homes]
            if any(q.exact() > 78 or q.key or 'care' in self.F.tags[q.n] for q in who) or not any(q.exact() < 16 for q in who) and rnd('spain', h.n) > share*.5 or rnd('spain', h.n) > share:
                continue
            if any((q.n, v) in self.day for q in who) or any(z[4] >= 0 and z[4] not in {q.n for q in who} or any(o not in {q.n for q in who} for o in z[5]) for q in who for z in self.day[q.n, base]):
                continue
            if any(q.n in self.roster for q in who) or any(q.job and q.job[1] in ('landlord', 'shopkeeper') for q in who):
                continue
            for q in who:
                self.day[q.n, v] = [[4*60, self.homes[q.n], HOME, INSIDE, -1, ()]]
                self.now[q.n, v] = 4.
            self.sp[name]['away'] += len(who)

    def on_bank(self, v, base):
        """A Monday that is a Sunday, but nobody goes to church on it: the front, the park, his mother."""
        self.families(v, base, .5, self.beach+self.parks+self.front, 'bank')
        for p in self.F.L:                                  # no service: the bells are for Sundays
            if p.n not in self.homes or (p.n, v) in self.day:
                continue
            rows = self.day[p.n, base]
            for kind, h, what, _ in self.meet.get(p.n, ()):
                if kind == SUN and what.startswith('service.'):
                    i = next((i for i, z in enumerate(rows) if z[2] == SEE and abs(z[0]/60-h) < 2.2), None)
                    if i is not None and all(z[4] < 0 and not z[5] for z in rows):
                        j = next((j for j in range(i+1, len(rows)) if rows[j][1] == self.homes[p.n]), None)
                        if j is not None and rows[i-1][1] == self.homes[p.n]:
                            self.day[p.n, v] = [[*z[:5], ()] for z in rows[:i]+rows[j+1:]]
                            self.now[p.n, v] = rows[-1][0]/60
                            self.sp['bank']['no church'] += 1
                    break

    def on_beach(self, v, base):
        self.gone_away(v, base, .10, 'beach')
        self.families(v, base, .30, self.beach+self.beach+self.parks, 'beach', stay=(2.5, 5))

    def on_summer(self, v, base):
        self.gone_away(v, base, .06, 'summer')
        self.families(v, base, .24, self.beach+self.parks+self.front, 'summer', a=11, b=13.4)

    def on_hot_sunday(self, v, base):
        self.families(v, base, .38, self.beach+self.parks+self.front, 'hot_sunday', a=11.5, b=13.4)

    def in_town(self, at, r, reach, weight, ok, p, d):
        """A shop of the old town for these wishes, and none of a trade they have been to."""
        seen = {self.trade_at.get(z[1]) for z in self.day[p.n, d]}
        some = [(q, weight.get(self.trade_at[q], weight['']) * 2.72**(-self.far(at, q)/reach)) for q in self.town if q != at and self.trade_at[q] not in seen]
        some = [(q, w) for q, w in some if w > 0 and ok(q)]
        return r.choices([q for q, _ in some], [w for _, w in some])[0] if some else None

    def shopping(self, crew, v, r, t, end, many, hours):
        n = 0
        for _ in range(many):
            t = max(t, self.now[crew[0].n, v])
            if t > end:
                break
            at = self.last(crew[0], v)[1]
            q = self.in_town(at, r, 90 if n == 0 else 26, GIFTS, lambda q: hours and q not in self.hours_at or self.open(q, SAT if not hours else THU, t+.4 if hours else min(t+.4, 16.9)), crew[0], v)
            if q is not None and int(q) != at and self.go(crew, v, t, int(q), SHOP, stay=.2+.3*r.random(), late=22, flags=0 if not hours else 2):
                n += 1
        return n

    def on_december(self, v, base):
        """Everybody at once, with a list, and the children to see the window."""
        for p in sorted(self.F.L, key=lambda p: rnd('list', p.n)):
            if p.n not in self.homes or (p.n, v) in self.day or not 17 < p.exact() < 80 or 'care' in self.F.tags[p.n] or not self.grown_free(p, base) or rnd('list', p.n) > .85:
                continue
            r = Random(p.n+77)
            m = self.T.mate(p)
            kids = [k for k in p.hh.who if k.exact() < 12][:2]
            crew = [p]+([m] if m is not None and m.n in self.homes and m.hh is p.hh and self.grown_free(m, base) and r.random() < .6 else [])+kids
            hour = 9.4+4*r.random()
            if kids and len(crew) < 2 or not self.till(crew, v, base, hour):
                crew = [p]
                if any(k.exact() < 12 for k in p.hh.who) or not self.till(crew, v, base, hour):
                    continue
            if self.shopping(crew, v, r, hour, 16.6, 3+int(3*r.random()), False):
                self.sp['december']['shopping'] += len(crew)
                if r.random() < .35:
                    self.rest_crew(crew, v, r, .3)
            self.home(crew, v, 0)
            self.then(crew, v, base)

    def on_late_shops(self, v, base):
        """Thursdays until Christmas the shops of the old town are open till eight."""
        for p in sorted(self.F.L, key=lambda p: rnd('late', p.n)):
            if p.n not in self.homes or (p.n, v) in self.day or not 17 < p.exact() < 72 or 'care' in self.F.tags[p.n] or rnd('late', p.n) > .22 or self.far(self.homes[p.n], self.heart) > 130:
                continue
            r = Random(p.n+99)
            hour = 17.2+.8*r.random()
            if any(k.exact() < 12 for k in p.hh.who) or not self.till([p], v, base, hour):
                continue
            if self.shopping([p], v, r, hour, 19.4, 1+int(3*r.random()), True):
                self.sp['late_shops']['shopping'] += 1
            self.home([p], v, 0)
            self.then([p], v, base)


EAT_OUT = {'ices': 5, 'chippy': 5, 'cafe': 4, 'cakes': 2, 'baker': 1}
