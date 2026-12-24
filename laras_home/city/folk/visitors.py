"""Those who are in Kingsmere without living there: trippers off the trains, a coach party, passengers and sailors, students and
clerks who go home at five, drivers with an hour to fill. They come after the nine thousand in both files, each with a short
sheet: a name, a town, why today, one thing on his mind (townsfolk/visitors.txt).
"""
import datetime as dt
import zlib
from random import Random

import numpy as np

from .lives import well_known
from .persons import W, rnd
from .weeks import BACK, FOOD, HOL, HOME, INSIDE, LUNCH, MARKET, PUB, REST, SAT, SEE, SHOP, SUN, WORK

FIRST = 20_000_000                      # their numbers in the sim, far from everybody's
TOWNS = [('Reading', '레딩'), ('Swindon', '스윈던'), ('Bristol', '브리스틀'), ('Bath', '바스'), ('Salisbury', '솔즈베리'), ('Winchester', '윈체스터'), ('Basingstoke', '베이싱스토크'), ('Yeovil', '요빌'), ('Newbury', '뉴버리'), ('Slough', '슬라우'),
         ('Croydon', '크로이던'), ('Watford', '왓퍼드'), ('Luton', '루턴'), ('Oxford', '옥스퍼드'), ('Birmingham', '버밍엄'), ('Taunton', '톤턴'), ('Guildford', '길퍼드'), ('Andover', '앤도버')]
NEAR = [('Marsh End', '마시엔드'), ('Shipley Halt', '시플리 홀트'), ('Westborough', '웨스트버러'), ('Coldharbour', '콜드하버'), ('Yeovil', '요빌'), ('Salisbury', '솔즈베리'), ('Andover', '앤도버'), ('Winchester', '윈체스터')]
ABROAD = {
    'french': ([('Rouen', '루앙'), ('Caen', '캉'), ('Le Havre', '르아브르')], 'Jean 장,Luc 뤼크,Olivier 올리비에,Marc 마르크,Thierry 티에리,Antoine 앙투안', 'Claire 클레르,Sylvie 실비,Nathalie 나탈리,Agnes 아녜스,Camille 카미유,Lucie 뤼시', 'Lefort 르포르,Marchand 마르샹,Vasseur 바쇠르,Perrin 페랭,Delorme 들로름,Baudry 보드리'),
    'dutch': ([('Breda', '브레다'), ('Leiden', '레이던'), ('Delft', '델프트')], 'Pieter 피터르,Joost 요스트,Maarten 마르턴,Kees 케이스,Bram 브람,Henk 헹크,Gerrit 헤릿,Jeroen 예룬,Wim 빔', 'Marieke 마리커,Anneke 아네커,Saskia 사스키아,Ilse 일서,Femke 펨커,Hanneke 하네커,Truus 트뤼스,Lotte 로터', 'Visser 비서르,Mulder 뮐더르,Hoekstra 훅스트라,Dekker 데커르,Kuipers 카위퍼르스,Smits 스미츠,Brouwer 브라우어르,Postma 포스트마,Wiersma 비르스마'),
    'german': ([('Kassel', '카셀'), ('Bremen', '브레멘'), ('Ulm', '울름')], 'Uwe 우베,Klaus 클라우스,Jens 옌스,Matthias 마티아스,Dieter 디터,Holger 홀거,Rainer 라이너,Volker 폴커', 'Heike 하이케,Ulrike 울리케,Anja 아냐,Petra 페트라,Silke 질케,Gudrun 구드룬,Birgit 비르기트,Renate 레나테', 'Brandt 브란트,Lorenz 로렌츠,Vogel 포겔,Ahrens 아렌스,Kessler 케슬러,Hartmann 하르트만,Seidel 자이델,Krause 크라우제,Pohl 폴'),
    'filipino': ([('Iloilo', '일로일로'), ('Cebu', '세부'), ('Batangas', '바탕가스')], 'Rommel 로멜,Ernesto 에르네스토,Jun 준,Dante 단테,Arnel 아르넬,Noel 노엘,Reynaldo 레이날도,Edgardo 에드가르도,Danilo 다닐로,Virgilio 비르힐리오,Nestor 네스토르,Rodel 로델,Crisanto 크리산토,Efren 에프렌', '', 'Villanueva 비야누에바,Salonga 살롱가,Magno 마그노,Dizon 디손,Abella 아베야,Ocampo 오캄포,Bautista 바우티스타,Mercado 메르카도,Pascual 파스쿠알,Trinidad 트리니다드,Agbayani 아그바야니,Lacson 락손,Soriano 소리아노,Tolentino 톨렌티노'),
    'ukrainian': ([('Odessa', '오데사'), ('Kherson', '헤르손'), ('Mariupol', '마리우폴')], 'Oleg 올레그,Vasyl 바실,Taras 타라스,Mykola 미콜라,Andriy 안드리,Petro 페트로,Ivan 이반,Yuriy 유리,Viktor 빅토르,Serhiy 세르히,Bohdan 보흐단,Anatoliy 아나톨리', '', 'Bondar 본다르,Shevchuk 셰우추크,Kravets 크라베츠,Tkach 트카치,Hrytsenko 흐리첸코,Kovalenko 코발렌코,Melnyk 멜니크,Lysenko 리센코,Rudenko 루덴코,Moroz 모로스,Savchenko 사우첸코,Polishchuk 폴리슈크'),
    'indian': ([('Ratnagiri', '라트나기리'), ('Cochin', '코친'), ('Mangalore', '망갈로르')], 'Suresh 수레시,Vinod 비노드,Joseph 조셉,Anil 아닐,Ramesh 라메시,Prakash 프라카시,Mohan 모한,Santosh 산토시,Ashok 아쇼크,Thomas 토머스,Dinesh 디네시,Xavier 자비에', '', 'Naik 나이크,Menon 메논,Dsouza 드수자,Kamath 카마트,Nair 나이르,Pereira 페레이라,Shetty 셰티,Patil 파틸,Fernandes 페르난데스,Pillai 필라이,Sawant 사완트,Rodrigues 로드리게스'),
    'norwegian': ([('Bergen', '베르겐'), ('Haugesund', '하우게순'), ('Tromso', '트롬쇠')], 'Odd 오드,Leif 레이프,Terje 테리에,Arne 아르네,Stig 스티그,Geir 예이르,Kjell 셸,Nils 닐스,Tor 토르,Svein 스베인,Harald 하랄', 'Grete 그레테,Randi 란디,Berit 베리트,Solveig 솔베이,Liv 리브,Ingrid 잉그리드,Astrid 아스트리드,Turid 투리드,Hilde 힐데', 'Lunde 룬데,Haugen 하우겐,Solberg 솔베르그,Moen 모엔,Nygard 뉘고르,Dahl 달,Berge 베르게,Strand 스트란,Eide 에이데,Vik 비크,Lien 리엔'),
}
# kind: (how many groups on the days, how they come, hours of arriving and leaving). days: which of the eight.
PLAN = [('commuter', [((0, 1, 2, 3, 4, 7), 330), ((0, 1, 2, 3, 4), 70)]), ('student', [((0, 1, 2, 3, 4), 170)]), ('sailor', [((d,), 24) for d in range(8)]),
        ('driver', [((0, 2, 4), 26), ((1, 3, 7), 26), ((5,), 20), ((6,), 14)]), ('rep', [((0, 1, 2), 26), ((2, 3, 4), 26), ((7,), 16)]),
        ('trip', [((0, 2), 92), ((1, 3), 128), ((4, 5), 84), ((5,), 250), ((5, 6), 60), ((6,), 170), ((7,), 170)]), ('ferry', [((1, 3), 18), ((2, 4), 18), ((5,), 34), ((6, 7), 26)]), ('coach', [((2,), 22), ((5,), 44), ((6,), 22), ((3, 7), 22)])]


def read():
    out, sec = {}, None
    for no, row in W._rows('visitors.txt'):
        if row.startswith('['):
            sec = out.setdefault(row[1:-1], [])
        elif row.startswith('>'):
            sec[-1] += W._two(row[1:], f'visitors {no}')
        else:
            cond, _, text = row.partition('|')
            sec.append((cond.split(),)+W._two(text, f'visitors {no}'))
    return out


class Guest:
    """As much of a person as weeks.py asks for."""
    __slots__ = ('n', 'sex', 'g', 's', 'gk', 'sk', 'born', 'day', 'org', 'pace')
    kids, job = (), None

    def exact(self):
        return 1996-self.born+(self.day <= 87)


class Visitors:
    def __init__(self, book, days, say=print):
        self.B, self.K, self.r, self.text, self.used = book, days, Random(1997), read(), {}
        self.names()
        K = days
        self.station = K.by_kind['station']
        self.quay = K.site('nightstar', 0)
        self.gate = K.site('port', 0)
        self.coaches = K.near(263, 279, ('stop',), 3)
        self.square = [int(q) for q in K.by_kind['stall']]
        self.sights = [q for q in [K.site('minster', 0), K.site('museum', 0), K.at['pier'], K.site('museum', 0), K.at['castle'], K.at['mole']]+[int(q) for q in K.by_kind['monument']] if q is not None]
        self.offices = [int(q) for q in K.by_kind['office']]+K.shops[:80]
        self.streets = book.T.plan['streets']
        first = len(book.rows)
        n = 0
        for kind, plan in PLAN:
            for on, many in plan:
                for _ in range(many):
                    n += self.group(kind, on, FIRST+n)
        self.count = n
        say(f'{n} more who do not live here, k{first:05d} to k{first+n-1:05d}')

    # ------------------------------------------------------------------------------------------------ who
    def names(self):
        rows = list(self.B.rows.values())
        self.first, self.last, self.taken = {}, {}, {(p['g'], p['s']) for p in rows}
        for p in rows:
            if p['org'] in ('british', 'scottish', 'welsh', 'irish') and 'key' not in p:
                self.first.setdefault((p['sex'], int(p['b'][:4])//10), []).append((p['g'], p['gk']))
                self.last.setdefault('british', []).append((p['s'], p['sk']))
        self.last['british'].sort()

    def person(self, n, sex, born, org, family=None):
        r = self.r
        p = Guest()
        p.n, p.sex, p.org, p.born, p.day = n, sex, org, born, r.randrange(364)
        two = lambda text: [tuple(q.split(' ')) for q in text.split(',')]
        for i in range(300):
            if org in ABROAD:
                _, men, women, last = ABROAD[org]
                (p.g, p.gk), (p.s, p.sk) = r.choice(two(men if sex == 'm' or not women else women)), family or r.choice([q for q in two(last) if q[0] not in self.used_here] or two(last))
            else:
                pool = next(self.first[sex, d] for d in sorted((d for s, d in self.first if s == sex), key=lambda d: abs(d-born//10)))
                (p.g, p.gk), (p.s, p.sk) = r.choice(pool), family or r.choice(self.last['british'])
            if (p.g, p.s) not in self.taken and (family or i > 150 or p.s not in self.used_here):
                break
        if well_known(p.g, p.s):                            # with other dice, so that the rest of the train stays who they are
            x = Random(zlib.crc32(f'{p.g} {p.s}'.encode()))
            while well_known(p.g, p.s) or (p.g, p.s) in self.taken:
                p.g, p.gk = x.choice(pool)
        self.taken.add((p.g, p.s))
        self.used_here.add(p.s)
        a = p.exact()
        lo, hi = (.85, 1.1) if a < 6 else (1.1, 1.4) if a < 14 else (.8, 1.05) if a > 70 else (1.05, 1.5)
        p.pace = round((lo+(hi-lo)*r.random())*40)/40
        return p

    def group(self, kind, on, n):
        r, K = self.r, self.K
        self.used_here = set()                              # friends are not all called the same
        org, town = 'british', r.choice(TOWNS)
        rel = []                                            # (of whom, word, to whom)
        sex = lambda: r.choice('mf')
        if kind in ('commuter', 'student'):
            town = r.choice(NEAR)
            who = [self.person(n, sex(), 1997-r.randrange(*((17, 21) if kind == 'student' else (22, 61))), org)]
        elif kind == 'sailor':
            org = r.choice(('filipino', 'filipino', 'ukrainian', 'indian', 'norwegian'))
            town = r.choice(ABROAD[org][0])
            who = [self.person(n+i, 'm', 1997-r.randrange(21, 56), org) for i in range(1+(r.random() < .6)+(r.random() < .2))]
            rel = [(i, 'friend', j) for i in range(len(who)) for j in range(len(who)) if i != j]
        elif kind in ('driver', 'rep'):
            who = [self.person(n, 'm' if r.random() < (.92 if kind == 'driver' else .6) else 'f', 1997-r.randrange(25, 62), org)]
        else:
            if kind == 'ferry':
                org = r.choice(('french', 'dutch', 'german', 'norwegian'))
                town = r.choice(ABROAD[org][0])
            how = 'pair' if kind == 'coach' else r.choice(('pair', 'pair', 'pair', 'friends', 'family', 'family', 'alone') if kind == 'trip' else ('pair', 'friends', 'class', 'class', 'alone'))
            if kind == 'coach':
                town = ('Swindon', '스윈던') if on == (5,) and r.random() < .5 or on == (2,) else ('Taunton', '톤턴') if on != (5,) else ('Basingstoke', '베이싱스토크')
            y = 1997-(r.randrange(66, 84) if kind == 'coach' else r.randrange(24, 76))
            if how == 'pair':
                m = self.person(n, 'm', y, org)
                wed = kind == 'coach' or y < 1958 or r.random() < .45
                who = [m, self.person(n+1, 'f', y+r.randrange(-3, 6), org, (m.s, m.sk) if wed else None)]
                rel = [(0, 'wife', 1), (1, 'husband', 0)] if wed else [(0, 'partner', 1), (1, 'partner', 0)]
            elif how == 'family':
                y = 1997-r.randrange(28, 45)
                m = self.person(n, 'f', y, org)
                last = (m.s, m.sk)
                who = [m]+([self.person(n+1, 'm', y-r.randrange(0, 6), org, last)] if r.random() < .6 else [])
                big = len(who)
                who += [self.person(n+big+i, sex(), 1997-r.randrange(4, 13), org, last) for i in range(1+(r.random() < .6))]
                rel = [(0, 'husband', 1), (1, 'wife', 0)] if big == 2 else []
                for i in range(big, len(who)):
                    for j in range(big):
                        rel += [(j, 'son' if who[i].sex == 'm' else 'daughter', i), (i, 'mother' if who[j].sex == 'f' else 'father', j)]
                    rel += [(i, 'brother' if who[j].sex == 'm' else 'sister', j) for j in range(big, len(who)) if j != i]
            elif how == 'class':
                y = r.randrange(1980, 1985)
                who = [self.person(n+i, sex(), y, org) for i in range(3+(r.random() < .5))]
            elif how == 'friends':
                s = sex()
                who = [self.person(n+i, s, y+r.randrange(-3, 4), org) for i in range(2+(r.random() < .35))]
            else:
                who = [self.person(n, sex(), y, org)]
            if how in ('class', 'friends'):
                rel = [(i, 'friend', j) for i in range(len(who)) for j in range(len(who)) if i != j]
        self.day(kind, on, who)
        self.K.by_bus({p.n for p in who})
        k0 = len(self.B.rows)
        for i, p in enumerate(who):
            self.B.rows[k0+i] = self.record(kind, on, who, i, k0, rel, town)
        return len(who)

    # ------------------------------------------------------------------------------------------------ the day out
    def day(self, kind, on, who):
        r, K = Random(who[0].n), self.K                     # his own dice: who comes does not hang on how the day goes
        by_train = kind in ('trip', 'commuter', 'student', 'rep')
        home = int(self.station[int(r.random()*len(self.station))]) if by_train else self.quay if kind == 'ferry' else self.gate if kind in ('sailor', 'driver') else self.coaches[on[0] % len(self.coaches)]
        if kind == 'driver' and r.random() < .6 or home is None:
            home = r.choice(self.coaches)
        work = r.choice(self.offices)
        college = K.site('college', 0)
        for p in who:
            K.pace[p.n], K.homes[p.n] = p.pace, home
            for d in range(8):
                K.start(p, d)
        self.back = {}
        for d in on:
            go = lambda h, q, why, stay, flags=0: K.go(who, d, h, q, why, stay=stay, late=26, flags=flags)
            last = lambda: K.last(who[0], d)[1]
            now = lambda: K.now[who[0].n, d]
            if kind in ('commuter', 'student'):
                a = 8.2+.7*r.random()
                desk = college if kind == 'student' else work
                K.by(who, d, a, desk, WORK, flags=INSIDE if kind == 'student' else 0, late=26)
                if r.random() < .85:                        # nobody eats at a desk in a strange town
                    q = K.choose(K.eats, last(), r, 45, None, lambda q: K.open(q, d, 12.6))
                    if q is not None and go(11.8+1.2*r.random(), q, LUNCH, .25):
                        if r.random() < .6:
                            go(0, K.choose(K.rests, last(), r, 35), REST, .3)
                        elif r.random() < .5:
                            q = K.choose(K.shops, last(), r, 35, FOOD, lambda q: K.open(q, d, 13.4))
                            go(0, q, SHOP, .2)
                    go(0, desk, WORK, 0, INSIDE if kind == 'student' else 0)
                out = (15.4 if kind == 'student' else 16.9)+.8*r.random()
                if r.random() < .5:
                    q = K.choose(K.shops, last(), r, 45, FOOD, lambda q: K.open(q, d, out+.3))
                    if q is not None:
                        go(out, q, SHOP, .3)
                if by_train and r.random() < .45:           # the train is not for half an hour, and there is tea
                    K.visit(who, 'buffet', d, max(out+.4, now()+.4), .4, SHOP, late=26)
                K.go(who, d, out, home, BACK)
            else:
                t = {'coach': 10.1, 'sailor': 9.5+4*r.random(), 'driver': 8.5+4*r.random(), 'rep': 9.3+r.random()}.get(kind, 8.6+2.6*r.random())
                end = {'coach': 15.6, 'sailor': t+4+4*r.random(), 'driver': t+2.5+2*r.random(), 'rep': 17.2}.get(kind, (16.2 if d < 5 else 15.2)+3.2*r.random())
                fed = tea = False
                stops = 0
                while t < end-.4 and stops < 11:
                    stops += 1
                    at, u = last(), r.random()
                    if not fed and t > 11.9:
                        fed = True
                        q, why, stay = K.choose(K.eats if kind != 'sailor' or r.random() < .6 else K.pubs, at, r, 60, None, lambda q: K.open(q, d, t+.4)), LUNCH, .5+.4*r.random()
                        if q in K.pubs:
                            why = PUB if min(p.exact() for p in who) > 17 and 11.2 < t else LUNCH
                    elif kind in ('trip', 'ferry', 'coach', 'rep') and not tea and 14.6 < t < 16.9:
                        tea = True                          # the Grand is in every guidebook; and what else is there to do at four
                        if r.random() < (.10 if kind == 'trip' else .22) and K.visit(who, 'grand_hotel', d, max(t+.3, 15), .9, SEE, late=26):
                            t = now()
                            continue
                        t += .05
                        continue
                    elif kind == 'rep':
                        q, why, stay = r.choice(self.offices), WORK, .4+.6*r.random()
                    elif u < (.42 if d in (2, 4, 5) and t < 15 and kind != 'driver' else 0):
                        q, why, stay = K.choose(self.square, at, r, 60 if stops > 1 else 400), MARKET, .15+.25*r.random()
                    elif d < 5 and 15.6 < t < 18 and u < .55:   # the old town, before the train: the shops are shutting, the cross is not
                        q, why, stay = K.choose(self.square, at, r, 60 if stops > 1 else 400), REST, .3+.4*r.random()
                    elif u < .62 and kind in ('trip', 'ferry', 'coach'):
                        q, why, stay = r.choice(self.sights), SEE, .3+.5*r.random()
                    elif u < .84:
                        q, why, stay = K.choose(K.shops, at, r, 60, FOOD, lambda q: K.open(q, d, t+.4)), SHOP, .15+.3*r.random()
                    else:
                        q, why, stay = K.choose(K.rests, at, r, 55), REST, .3+.4*r.random()
                    if q is None or not go(t, int(q), why, stay):
                        t += .3
                        continue
                    t = now()
                if by_train and r.random() < .4 and max(end, t) < 21:
                    K.visit(who, 'buffet', d, max(end, now()+.4), .4, SHOP, late=26)
                K.go(who, d, max(end, t) if end < 24 else t, home, BACK)
            self.back[d] = K.day[who[0].n, d][-1][0]

    # ------------------------------------------------------------------------------------------------ the record
    def one(self, sec, a, mate, tags=()):
        """The line of a list that has been used least, of those that fit."""
        some = [(self.used.get((sec, i), 0)+self.r.random(), i) for i, q in enumerate(self.text[sec]) if W.holds(q[0], set(tags), {'a': a}) and (mate or '{mate}' not in ' '.join(q[1::2]))]
        i = min(some)[1]
        self.used[sec, i] = self.used.get((sec, i), 0)+1
        return self.text[sec][i]

    def record(self, kind, on, who, i, k0, rel, town):
        r, p, B = self.r, who[i], self.B
        a = p.exact()
        mates = [j for j in range(len(who)) if j != i]
        m = self.back[on[0]]
        h, q = (m//60) % 24, (m % 60)//5*5
        H = 'twelve one two three four five six seven eight nine ten eleven'.split()
        clock = (f'{H[h % 12]} o\'clock' if q == 0 else f'half past {H[h % 12]}' if q == 30 else f'{"" if q in (5, 10, 15, 20, 25) else ""}{ {5: "five", 10: "ten", 15: "quarter", 20: "twenty", 25: "twenty-five"}[q if q < 30 else 60-q]} {"past "+H[h % 12] if q < 30 else "to "+H[(h+1) % 12]}',
                 f'{(h-1) % 12+1}시'+(f' {q}분' if q else ''))
        n = r.choice((7, 9, 11, 13, 17, 19, 22, 26, 34, 40, 45))
        one = who[mates[0]] if mates else None

        def put(text, ko):
            from townsfolk.ko import particles
            for name, v in (('town', town), ('back', clock), ('mate', (one.g, one.gk) if one else ('', ''))):
                text = text.replace('{'+name+'}', v[ko])
            text = text.replace('{n}', str(n))
            return particles(text) if ko else text[0].upper()+text[1:]
        kids = a < 20 and kind in ('trip', 'ferry')
        words = [w for x, w, y in rel if x == i]
        tags = {p.sex} | ({'alone'} if not one else {'pair'}) | ({'kid'} if any(z.exact() < 9 for z in who) else set()) | ({'courting'} if words == ['partner'] else set())
        w = self.one(kind+'.who', a, one, tags)
        why = self.one(kind+'.why', a, one, tags)
        mind = self.one(kind+'.mind', a, one, tags)
        lower = lambda s: s[0].lower()+s[1:] if not s.startswith(('I ', "I'")) else s
        two = lambda q, at: [put(q[at], 0), put(q[at+1], 1)]
        work = two(w, 1)
        kin, tie = [], []
        for x, word, y in rel:
            if x == i:
                (tie.append(['friend', k0+y, max(1985, 1997-min(a, 9)), 70]) if word == 'friend' else kin.append([word, k0+y]))
        f = p.sex == 'f'
        look = ('girl' if f else 'boy') if a < 13 else ('teengirl' if f else 'teenboy') if a < 18 else ('youngwoman' if f else 'youngman') if a < 31 else ('oldwoman' if f else 'oldman') if a > 64 else ('woman' if f else 'man')
        smart = ('officewoman' if f else 'officeman') if kind in ('commuter', 'rep') else 'docker' if kind in ('sailor', 'driver') and not f else look
        level = 0 if a < 60 or r.random() < .4 else r.choice((0, 1, 2))
        q = dict(k=k0+i, g=p.g, s=p.s, gk=p.gk, sk=p.sk, sex=p.sex, b=(dt.date(p.born, 1, 1)+dt.timedelta(p.day)).isoformat(), org=p.org, gen=0, f='', st='visitor', vis=kind, ad=town[0], adk=town[1], unit='away', since=0, st_no=-1,
                 hh=[k0+j for j in mates], past=[], sch=[], kin=kin, ev=[[1997, 'own', dict(zip(('en', 'ko'), two(why, 1)))]], iss=[['own', 'a', 0, {}, 0, None]], know=[], mat=[], btw=[], say={}, tie=tie, tr=[r.randrange(20, 81) for _ in range(10)],
                 vo=[level, 0 if a > 19 else 4], look=[smart, smart], pace=p.pace, meet=[], money=2, ill=[], hob=[], club=[], own_work=[lower(work[0]), work[1]], own_up=[f'{town[0]}.', f'{town[1]}에서 자랐어요.'],
                 own_issue=[dict(line=[[0, 'o', 'calm']+two(mind, 1)]+([[0, 'd', 'calm']+two(mind, 3)] if len(mind) > 3 else []))], own_btw=[])
        q['tr'] = [int(v) for v in q['tr']]
        for sec, share in (('manner', .8), ('taste', .5), ('belief', .35)):
            rows = [(self.B.F.used.get((sec, j), 0)+30*r.random(), j) for j, z in enumerate(W.SELVES[sec]) if (not z[0] if a > 15 else z[0] and all(c.startswith('a') for c in z[0]) and W.holds(z[0], set(), {'a': a})) and self.B.F.used.get((sec, j), 0) < 80]
            q[sec] = []
            if rows and r.random() < share:
                j = min(rows)[1]
                self.B.F.used[sec, j] = self.B.F.used.get((sec, j), 0)+1
                q[sec] = [j]
        for sec in ('temper', 'habit', 'pocket', 'want', 'fear', 'regret', 'proud'):
            q[sec] = []
        at = {z.n: k0+j for j, z in enumerate(who)}
        q['wk'] = [[[m, int(place), why_, flags, at[lead] if lead >= 0 else -1, [at[o] for o in follow]] for m, place, why_, flags, lead, follow in self.K.day[p.n, d]] for d in range(8)]
        return q
