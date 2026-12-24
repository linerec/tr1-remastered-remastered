"""One person after another: a body, a head and what is carried, in colours that go together (people_cast.py), and how they
move."""
import numpy as np

import people_cut as K
import people_things as G
from people_cast import COATS, DESKS, FACES, GREY, INSIDE, JOBS, KIN, LIGHT, LONG, MUTED, PALE, PRINTS, QUIET, SCHOOL, SHELL, STRONG, SUMMER, VEST, WARM, WEAR, WINTER

FIGURES = ['man', 'woman', 'boy', 'girl', 'dog']
BODY, HEAD, _, HAIR, SOLID = range(5)
FACE, ALONE = 1 << 20, 1 << 21                              # in how: goes with the head, whatever is worn; this body goes with its own head only (a hood)
PLAIN = 0x898989                                            # half grey: a colour that leaves the picture as it is
BIT = np.dtype([('mesh', '<u4'), ('how', '<u4'), ('a', '<u4'), ('b', '<u4'), ('c', '<u4'), ('more', '<u4'), ('d', '<u4'), ('e', '<u4')])
LOOK = np.dtype([('kind', '<u4'), ('tall', '<f4'), ('build', '<f4'), ('legs', '<f4'), ('skin', '<u4'), ('hair', '<u4'), ('n', '<u4'), ('r', '<f4'), ('head', '<f4', 4), ('shape', '<f4', 4), ('hat', '<f4', 4), ('bit', BIT, 16)])

# ------------------------------------------------------------------------------------------------- how they move
ACTS = ['stand', 'walk', 'hurry', 'run', 'talk', 'wait', 'sit', 'lean', 'eat', 'phone', 'shop', 'pram', 'dog', 'look_up', 'point', 'cower', 'fall', 'get_up', 'listen', 'laugh', 'read', 'smoke', 'browse', 'work', 'sit_read', 'sit_talk', 'rail', 'flee']
LEND = ['umbrella_up', 'bag', 'walk_dog', 'stand_pram']
USUAL = dict(stand=['idle_a', 'idle_b', 'idle_c', 'idle_d', 'idle_e', 'look_round'], walk=['walk_a', 'walk_b', 'walk_c', 'walk_d'], hurry=['fast_a', 'fast_b'], run=['run_a', 'run_b'],
             talk=['talk_1', 'talk_2', 'talk_3', 'talk_4', 'talk_5'], wait=['wait_1', 'wait_2', 'look_round', 'idle_c'], sit=['sit_1', 'sit_2', 'sit_3'], lean=['lean_a', 'lean_b'], eat=['eat'], phone=['ring', 'ring_hear'],
             look_up=['look_up'], point=['point'], cower=['cower'], fall=['fall', 'fall_side'], get_up=['get_up'], listen=['hear_1', 'hear_2', 'hear_3', 'hear_4'], laugh=['laugh_1', 'laugh_2'], read=['read_stand'],
             smoke=['smoke'], browse=['browse'], work=['work'], sit_read=['sit_read'], sit_talk=['sit_talk'], rail=['stand_pram'], flee=['run_c', 'run_a'])
WAYS = dict(stroll=dict(walk=['stroll_a', 'stroll_b']), cool=dict(walk=['cool_a', 'cool_b', 'walk_c']), brisk=dict(walk=['fast_a', 'walk_b']),
            old=dict(walk=['slow_a', 'slow_b', 'slow_a', 'stroll_b', 'walk_behind', 'walk_old'], hurry=['stroll_a'], run=['fast_a'], flee=['fast_a'], stand=['idle_a', 'idle_c', 'stand_old'], wait=['stand_old', 'idle_c']),
            child=dict(walk=['walk_child', 'walk_a'], hurry=['skip'], stand=['stand_child', 'idle_b'], wait=['stand_child']), folded=dict(stand=['stand_fold'], wait=['stand_fold']))


def pick(r, weighted):
    t = r.random()*sum(w for _, w in weighted)
    for v, w in weighted:
        t -= w
        if t <= 0:
            return v
    return weighted[-1][0]


def another(r, c):
    """The same colour from another shop, or after another summer: a little lighter or darker, warmer or colder."""
    q = [int(c[i:i+2], 16) for i in (1, 3, 5)]
    m, light, sat, warm = sum(q)/3, r.gauss(0, .11), max(.4, r.gauss(1, .16)), r.gauss(0, 5.)
    q = [(m+(v-m)*sat)*(1+light)+w*warm*(.35+m/255) for v, w in zip(q, (1, .1, -1))]
    return '#'+''.join(f'{min(238, max(12, round(v))):02x}' for v in q)


def kin_of(name):
    return int(name[1:])+1 if name else 0


def hx(s):
    if isinstance(s, int):
        return s
    if isinstance(s, str):
        s = tuple(int(s[i:i+2], 16) for i in (1, 3, 5))
    r, g, b = (min(255, max(0, int(round(float(c))))) for c in s)
    return r | g << 8 | b << 16


class Maker:
    def __init__(self, book, reel, layers, heads, step):
        """layers: body name: (layer, colours it came in); heads: name: layer; step: figure: its true step."""
        self.book, self.reel, self.layers, self.heads, self.step = book, reel, layers, heads, step
        self.rows, self.acts, self.kinds, self.seen, self.said = [], [], [], set(), []
        self.who, self.other = [], {}                       # what is needed to dress somebody again; row: what he has on in summer, in winter, indoors

    @staticmethod
    def bit(mesh, kind, layer=0, sizes=4, ink=(0, 0, 0, 0, 0), gloss=0, when=0):
        o = np.zeros((), BIT)
        o['mesh'], o['how'], o['more'] = mesh, kind | layer << 8 | sizes << 16, gloss << 8 | when << 16
        for k, c in zip('abcde', ink):
            o[k] = hx(c)
        return o

    def solid(self, name, a='#303030', b='#808080', c='#c0c0c0', gloss=60, when=0):
        return self.bit(self.book.names[name], SOLID, 0, 3, (a, b, c, 0, 0), gloss, when)

    def gear(self, name, a='#1b1c22', e='#1b1c22'):
        return self.bit(self.book.names[name], BODY, self.layers['gear'][0], 3, (a, PLAIN, PLAIN, PLAIN, e))

    def inks(self, r, body, wear=None):
        """Colours for the outer garment, what is under it, legs, shoes and trimmings."""
        born, out = self.layers[body][1], []
        for part, choice in zip((1, 2, 3, 4, 5), wear or WEAR.get(body) or WEAR[body.split('+')[0]]):
            if isinstance(choice, (list, tuple)):
                choice = r.choice(choice)
            c = out[0] if choice == '=o' else out[1] if choice == '=i' else choice if choice else born.get(part, PLAIN)
            if not wear and choice and choice not in ('=o', '=i') and part < 4:
                c = another(r, c)
            out.append(c)
        return out

    def soft(self, n, *inks, **more):
        """A hat of wool or cloth: made for every head, so it waits to hear which."""
        return lambda head: self.solid(f'{n}.{head}', *inks, **more)

    def add(self, r, body, head, way=(), wear=None, skin=None, hair=None, hat=None, extra=(), tall=1., build=0., legs=1., cards=True, mien=None, prints=None, like=None, sober=False):
        """One person. wear: colours instead of those the cast has for the body; prints: likewise. like: the row of the one it is, dressed
        otherwise. False when there was one just like it."""
        fam = K.family(body)
        inks, code = self.inks(r, body, wear), 0
        t = r.random()
        for often, outer, lower, one, two, low in () if wear else PRINTS.get(body, ()):
            t -= often
            if t < 0 and sober and outer == SHELL:
                break
            if t < 0:                                       # something printed, woven or sewn on it: print_() of the shaders
                code = outer | lower << 4
                inks[0] = r.choice(one) if one else inks[0]
                inks[2] = inks[0] if low == '=o' else r.choice(low) if low else inks[2]
                inks[4] = r.choice([c for c in two if c != inks[0]])
                break
        if prints:
            code = prints[0] | prints[1] << 4
        skins, hairs, _, _ = FACES[head]
        skin, hair = skin or r.choice(skins), hair or pick(r, hairs)
        layer, hl = self.layers[body][0], self.heads[head]
        knit = (0, 0, int(head in CAPPED), 0, 0)            # what takes the hair's place there is cloth
        k = r.randrange(len(KIN.get(head, ()))+1)
        if like is not None:
            k = self.who[like]['kin']
        kin = f'~{k-1}' if k else ''
        q = [self.bit(self.book.names['body.'+body], BODY, layer, 4, inks, code), self.bit(self.book.names['head.'+head+kin], HEAD, hl, 4, knit)]
        q[0]['how'] |= ALONE*(body in HOODED)
        faces = [q[1]]
        if 'hair.'+head in self.book.names and cards and not hat:
            q.append(self.bit(self.book.names['hair.'+head], HAIR, hl, 3, knit))
            faces.append(q[-1])
        for n, c, k_ in extra:
            q.append(self.solid(n, *c, **k_))
            if n.split('.')[0] in ('glasses', 'bigglasses', 'shades'):
                faces.append(q[-1])
        if hat:
            q.append(hat(head) if callable(hat) else hat)
            faces.append(q[-1])
        for f in faces:
            f['how'] |= FACE
        # Shopping comes out when somebody carries it.
        q.append(self.solid('carrier', r.choice(['#e6e4dc', '#dfe3e8', '#d9c23a', '#c9ccd0', '#c33a30', '#2a6a4a']), gloss=120, when=2))
        q.append(self.solid('carrier_l', r.choice(['#e6e4dc', '#dfe3e8', '#c9ccd0', '#3a5a80']), gloss=120, when=2))
        assert len(q) <= 12, len(q)
        l = np.zeros((), LOOK)
        nominal = dict(man=1.80, woman=1.72, boy=1.47, girl=1.47)[fam]
        l['kind'], l['tall'], l['build'], l['legs'], l['skin'], l['hair'], l['n'], l['r'] = FIGURES.index(fam), tall, build, legs, hx(skin), hx(hair), len(q), 1.35
        # Nobody has quite the same skull: up, forward, across; and how much it smiles.
        l['head'] = r.uniform(.975, 1.03), r.uniform(.98, 1.025), r.uniform(.965, 1.035), (r.uniform(-.10, .28) if mien is None else mien)
        l['shape'] = 0, nominal*tall, self.step[fam], 0
        k = dict(man=1., woman=.955, boy=.93, girl=.93)[fam]
        l['hat'] = k*l['head'][2], k*l['head'][0], k*l['head'][1], 0
        if like is not None:
            for n in ('kind', 'tall', 'build', 'legs', 'skin', 'hair', 'head', 'shape', 'hat'):
                l[n] = self.rows[like][n]
        for i in range(16):
            l['bit'][i] = q[i] if i < len(q) else self.bit(0, SOLID, 0, 0)
        u = pick(r, [('#17181c', 8), ('#1f2c4a', 3), ('#5a1f28', 2), ('#2c4a3a', 2), ('#7c5a2a', 1), ('#b3202c', 1), ('#d9d4c4', 1)])
        l['bit'][12] = self.solid('umbrella.woman' if fam in ('woman', 'girl') else 'umbrella.man', u, gloss=150, when=1)
        l['bit'][13] = self.solid('receiver', r.choice(['#6a3410', '#7a3d10', '#b8781c']), '#e9dcc2', '#d8dde0', gloss=200, when=8)
        l['bit'][14] = self.solid('pram.woman' if fam == 'woman' else 'pram.man', r.choice(['#1d2a4d', '#22303a', '#4b1c2b', '#254a3c']), r.choice(['#1d2a4d', '#c9c2ae', '#4b1c2b']), '#8a8f94', 40, 4)
        l['bit'][15] = self.solid('lead', r.choice(['#5a2d18', '#a01c20', '#1c1c20']), when=128)
        if like is not None:
            l['bit'][12:] = self.rows[like]['bit'][12:]
        clips = dict(USUAL)
        for w in way:
            clips.update(WAYS[w])
        got = {a: r.choice(v) for a, v in clips.items()}
        got['shop'] = got['pram'] = got['dog'] = got['walk']
        key = (body, head+kin, code, hx(skin), hx(hair), tuple(map(hx, inks)), hat is not None)
        fresh = key not in self.seen
        self.seen.add(key)
        self.said.append(f'{body} {head+kin} {code & 15}/{code >> 4}')
        self.rows.append(l)
        self.acts.append([self.reel.clip(got[a], fam) for a in ACTS]+[self.reel.clip(a, fam) for a in LEND] if like is None else list(self.acts[like]))
        self.who.append(dict(body=body, head=head, kin=kin_of(kin), hat=hat is not None, extra=list(extra)))
        return fresh

    def drop(self):
        for q in (self.rows, self.acts, self.said, self.who):
            q.pop()

    def worn(self):
        return [[i]+[self.other.get(i, {}).get(s, i) for s in ('summer', 'winter', 'inside')] for i in range(len(self.rows))]

    def kind(self, name, first):
        self.kinds.append((name, first, len(self.rows)-first))


# ------------------------------------------------------------------------------------------------- the street
BODIES_FOR = {
    ('man', 'grown'): [('Male_Adult_02', 8), ('Male_Adult_03', 4), ('Male_Adult_05', 4), ('Male_Adult_07', 8), ('Male_Adult_08', 4), ('Male_Adult_12', 4), ('Male_Adult_13', 5), ('Male_Adult_14', 4), ('Male_Adult_11', 2), ('Male_Adult_06', 3),
                       ('Delivery_Male_01', 3), ('Medical_Male_02', 9), ('Medical_Male_03', 6), ('Business_Male_04', 2), ('Business_Male_07', 2), ('Male_Adult_04', 2)],
    ('man', 'young'): [('Male_Adult_02', 4), ('Male_Adult_04', 8), ('Male_Adult_06', 6), ('Male_Adult_07', 4), ('Male_Adult_08', 3), ('Male_Adult_09', 4), ('Male_Adult_10', 5), ('Male_Adult_12', 8), ('Male_Adult_11', 3), ('Male_Adult_18', 1.6),
                       ('Medical_Male_02', 5), ('Delivery_Male_01', 3), ('Male_Adult_01', 1), ('Sports_Male_04', .6), ('Sports_Male_02', .6)],
    ('man', 'old'): [('Male_Adult_03', 9), ('Male_Adult_05', 4), ('Male_Adult_13', 6), ('Medical_Male_02', 6), ('Medical_Male_03', 7), ('Male_Adult_02', 4), ('Male_Adult_07', 2), ('Male_Adult_14', 2), ('Business_Male_04', 1)],
    ('man', 'teen'): [('Male_Adult_04', 6), ('Male_Adult_06', 3), ('Male_Adult_09', 4), ('Male_Adult_10', 6), ('Male_Adult_12', 3), ('Male_Adult_18', 2.5), ('Medical_Male_02', 4), ('Male_Adult_02', 1), ('Sports_Male_02', 1)],
    ('woman', 'grown'): [('Female_Adult_01', 3), ('Female_Adult_02', 7), ('Female_Adult_05', 6), ('Female_Adult_07', 5), ('Female_Adult_09', 6), ('Female_Adult_11', 3), ('Female_Adult_14', 6), ('Female_Adult_15', 4), ('Business_Female_02', 5),
                         ('Medical_Female_02', 9), ('Medical_Female_03', 8), ('Business_Female_03', 2), ('Female_Adult_17', 2), ('Female_Adult_04', 3), ('Female_Adult_08', 1)],
    ('woman', 'young'): [('Female_Adult_01', 4), ('Female_Adult_04', 6), ('Female_Adult_05', 5), ('Female_Adult_07', 6), ('Female_Adult_08', 4), ('Female_Adult_12', 2), ('Female_Adult_17', 5), ('Female_Adult_11', 4), ('Medical_Female_03', 4),
                         ('Medical_Female_02', 5), ('Female_Adult_15', 4), ('Female_Adult_09', 3), ('Female_Adult_14', 4)],
    ('woman', 'old'): [('Medical_Female_02', 9), ('Medical_Female_03', 5), ('Business_Female_02', 5), ('Business_Female_03', 3), ('Female_Adult_09', 5), ('Female_Adult_14', 5), ('Female_Adult_02', 5)],
    ('woman', 'teen'): [('Female_Adult_12', 6), ('Female_Adult_08', 4), ('Female_Adult_17', 5), ('Female_Adult_04', 5), ('Female_Adult_01', 2), ('Medical_Female_03', 4)],
}
HOODED = {'Male_Adult_18'}                                   # a hood is up: no hair stands out, no hat goes on
HATLESS = HOODED | {'Male_Adult_04', 'Sports_Male_02', 'Sports_Male_04'}
SCARF = ['Medical_Female_02', 'Female_Adult_09', 'Medical_Female_03', 'Female_Adult_06']     # what a wide headscarf goes over
NO_BAG = {'Male_Adult_05', 'Male_Adult_18', 'Medical_Male_02', 'Medical_Female_03', 'Fire_Male_02', 'Sports_Male_02', 'Sports_Male_04'}
CAPPED = ('Female_Adult_06', 'Male_Adult_15', 'Female_Child_02', 'Delivery_Male_01')
OWN = ('Female_Adult_06', 'Male_Adult_15', 'Female_Child_02')     # heads that come with what they wear on them
# The town is mostly white; a port is not only that.
OFTEN = {'Male_Adult_04': .45, 'Male_Adult_12': .55, 'Male_Adult_10': .45, 'Female_Adult_03': .5, 'Female_Adult_11': .8, 'Business_Female_01': .7, 'Delivery_Male_01': .5}


APRONS = sorted({(b, name == 'cook') for name, two in JOBS.items() for q in two if 'apron' in q[4] for b in q[0]})


def sex_of(head):
    return 'child' if 'Child' in head else 'woman' if 'Female' in head else 'man'


def bags_for(body):
    fam = K.family(body)
    if fam in ('boy', 'girl'):
        return ['rucksack'] if body != 'Female_Child_02' else []
    if body in NO_BAG:
        return ['satchel'] if body == 'Medical_Male_02' else []                     # the postman's
    return ['handbag', 'rucksack'] if fam == 'woman' else ['rucksack', 'satchel']


def hats_for(head):
    return dict(child=['bobble'], man=['flatcap', 'woolly'], woman=['headscarf' if head.startswith('old.') else 'woolly'])[sex_of(head)]


def face_for(r, sex, age, hat=False, hood=False):
    q = [n for n, (_, _, ages, fits) in FACES.items() if age in ages.split() and 'Child' not in n and ('Female' in n) == (sex == 'woman') and (fits or not hat) and n not in OWN]
    if hood:
        q = [n for n in q if n in ('Male_Adult_12', 'Male_Adult_11', 'Male_Adult_16')]
    return pick(r, [(n, OFTEN.get(n, 1.)) for n in q])


def grown_up(m, r, sex, age, body=None, extra=(), way=None, bare_headed=False):
    """Somebody in the clothes of the street."""
    old, teen = age == 'old', age == 'teen'
    longer = r.random()
    head, hat, extra = None, None, list(extra)
    if body is None:
        body = pick(r, BODIES_FOR[sex, age])
        if not teen and r.random() < (.05 if sex == 'woman' else .025):         # from further away
            head = 'Female_Adult_06' if sex == 'woman' else 'Male_Adult_15'
            body = r.choice(SCARF if sex == 'woman' else ['Male_Adult_15', 'Medical_Male_02', 'Male_Adult_03', 'Male_Adult_13'])
    if not teen and longer < LONG.get(body, (0, 0))[old]:
        body += '+long'
    t = r.random()
    if head or bare_headed or body in HATLESS:
        pass
    elif sex == 'man':
        if old and t < .42:
            hat = m.soft('flatcap', r.choice(['#54483a', '#4a4b4d', '#5e5642', '#3b3026', '#6b6a66']), gloss=5)
        elif age in ('young', 'teen') and t < .13:
            hat = m.gear('baseball', r.choice(QUIET+STRONG))
        elif t > .93:
            hat = m.soft('woolly', r.choice(QUIET+MUTED), r.choice(QUIET+MUTED), gloss=5)
    elif old and t < .30:
        hat = m.soft('headscarf', r.choice(['#7f8c94', '#8a6a7a', '#c9b98a', '#5b2430', '#31476b', '#6e7f6a']), gloss=20)
    elif not old and t < .05:
        hat = m.soft('woolly', r.choice(MUTED+STRONG), r.choice(MUTED), gloss=5)
    head = head or face_for(r, sex, age, hat is not None, body in HOODED)
    if head != 'Female_Adult_06' and not teen and r.random() < (.42 if old else .13):
        c = r.choice(['#2a1c14', '#8a7a50', '#1c1c1e', '#7a2a30' if sex == 'woman' else '#3a3a3c'])
        extra.append((f'{r.choice(["glasses", "bigglasses"])}.{sex}', (c,), dict(gloss=150)))
    elif head != 'Female_Adult_06' and r.random() < .04:
        extra.append((f'shades.{sex}', ('#141416',), dict(gloss=160)))
    t = r.random()
    if body not in NO_BAG and not extra[1:]:
        if sex == 'woman':
            if t < (.20 if teen else .50):
                extra.append(('handbag.'+body, (r.choice(['#1b1816', '#3c1f24', '#4a2f1e', '#1d2230', '#8a6a48', '#7f8c94']), r.choice(['#1b1816', '#2a1e17'])), dict(gloss=90)))
            elif t < (.55 if teen else .58):
                extra.append(('rucksack.'+body, (r.choice(QUIET+['#b7305f', '#5a2a77']), r.choice(QUIET)), dict(gloss=40)))
        elif not old and t < (.35 if teen else .10):
            extra.append(('rucksack.'+body, (r.choice(QUIET+STRONG), r.choice(QUIET)), dict(gloss=40)))
        elif not old and t < .16:
            extra.append(('satchel.'+body, (r.choice(QUIET), r.choice(QUIET)), dict(gloss=40)))
    t = r.random()
    if not teen and not any(k.get('when') for _, _, k in extra) and t < (.22 if sex == 'man' else .30):
        plastic = t < .14
        c = r.choice(['#e6e4dc', '#dfe3e8', '#d9c23a', '#c9ccd0', '#c33a30', '#2a6a4a']) if plastic else r.choice(QUIET+MUTED)
        extra.append(('carrier' if plastic else 'tote', (c,), dict(gloss=120 if plastic else 10, when=256)))
    if way is None:
        way = ('old',) if old else ('cool',) if teen and r.random() < .7 else pick(r, [((), 6), (('stroll',), 2), (('brisk',), 2), (('folded',), 1), (('cool',), 1 if age == 'young' else 0)])
    tall = r.gauss(.985 if sex == 'man' else .975, .032)*(.965 if old else .955 if teen else 1.)
    build = r.gauss(.10 if age == 'grown' else .15 if old else -.12, .30)
    hair = pick(r, GREY) if old and head not in OWN and r.random() < .96 else None
    fresh = m.add(r, body, head, way, hair=hair, hat=hat, extra=extra, tall=min(1.09, max(.88, tall)), build=min(.9, max(-.55, build)), legs=r.uniform(.975, 1.03), cards=body not in HOODED, sober=old)
    m.who[-1]['is'] = sex, age, bare_headed                 # bare_headed: those of the offices
    return fresh


def dress(m, r, i, season):
    """The same person in summer, in winter or with the coat on its hook: a row of its own, or the one there is."""
    w, sex, age, desk = m.who[i], *m.who[i]['is']
    body, head, bare = w['body'].split('+')[0], w['head'], season == 'inside'
    bags = [e for e in w['extra'] if e[0].split('.')[0] in ('rucksack', 'satchel', 'handbag') or e[2].get('when')]
    fits = body in LIGHT if season == 'summer' else body in WARM if season == 'winter' else body not in COATS
    if head in OWN or fits and not (w['hat'] and season != 'winter') and not (bare and any(e[2].get('when') or e[0][:8] == 'rucksack' for e in bags)):
        return i
    if not fits:
        lists = DESKS[sex][season] if desk else dict(summer=SUMMER, winter=WINTER, inside=INSIDE)[season][sex, age]
        body = pick(r, lists)
        if age != 'teen' and r.random() < LONG.get(body, (0, 0))[age == 'old']*(1.3 if season == 'winter' else .8):
            body += '+long'
    else:
        body = w['body']
    hat, t = None, r.random()
    if season == 'winter' and body not in HATLESS and FACES[head][3]:
        if sex == 'man' and age == 'old' and t < .65:
            hat = m.soft('flatcap', r.choice(['#54483a', '#4a4b4d', '#5e5642', '#3b3026', '#6b6a66']), gloss=5)
        elif sex == 'woman' and age == 'old' and t < .45:
            hat = m.soft('headscarf', r.choice(['#7f8c94', '#8a6a7a', '#c9b98a', '#5b2430', '#31476b', '#6e7f6a']), gloss=20)
        elif not head.startswith('old.') and t < (.18 if desk else .38):
            hat = m.soft('woolly', r.choice(QUIET+MUTED), r.choice(QUIET+MUTED), gloss=5)
    elif season == 'summer' and sex == 'man' and body not in HATLESS and FACES[head][3] and t < .10:
        hat = m.gear('baseball', r.choice(QUIET+STRONG)) if age != 'old' else m.soft('flatcap', r.choice(['#8f8268', '#6b6a66', '#a0957a']), gloss=5)
    keep = [e for e in w['extra'] if e not in bags]
    if not bare:
        for e in bags:
            n = e[0].split('.')[0]
            if e[2].get('when'):
                keep.append(e)
            elif n in bags_for(body.split('+')[0]):
                keep.append((f'{n}.{body}', *e[1:]))
    m.add(r, body, head, (), hat=hat, extra=keep, cards=body not in HOODED, like=i, sober=age == 'old')
    return len(m.rows)-1


def job(m, r, name, k):
    """In the clothes of a trade: ours, nobody's badge on them."""
    sex, (bodies, wear, over, hats, more) = 'woman' if k else 'man', JOBS[name][k]
    body, age, hat, extra = r.choice(bodies), r.choice(['young', 'grown', 'grown']) if name != 'cleaner' else r.choice(['young', 'grown', 'old']), None, []
    t = r.random()
    for kind, a, b, often in hats:
        t -= often
        if t < 0:
            hat = m.gear(kind, a, b or a) if kind in ('warden', 'police', 'baseball', 'helmet') else m.soft(kind, *([a, b] if b else [a]), gloss=5)
            break
    if 'apron' in more:
        extra.append(('apron.'+body, ('#e2e0da' if name != 'waiter' or r.random() < .7 else '#1b1b20', '#d8d6d0'), dict(gloss=10)))
    head = face_for(r, sex, age, hat is not None)
    if r.random() < .14:
        extra.append((f'glasses.{sex}', (r.choice(['#2a1c14', '#1c1c1e', '#3a3a3c']),), dict(gloss=150)))
    hair = pick(r, GREY) if age == 'old' and head not in OWN else None
    return m.add(r, body, head, ('stroll',) if r.random() < .3 else ('brisk',) if name in ('ambulance', 'waiter') else (), tuple([c] if isinstance(c, str) and c[0] == '#' else c for c in wear) if wear else None,
                 hair=hair, hat=hat, extra=extra, tall=min(1.08, max(.92, r.gauss(1. if sex == 'man' else .985, .03))), build=min(.9, max(-.35, r.gauss(.12, .28))), legs=r.uniform(.98, 1.03), prints=over if any(over) else None)


def office(m, r, sex):
    extra = []
    if sex == 'man':
        body = pick(r, [('Business_Male_01', 7), ('Medical_Male_03', 5), ('Business_Male_04', 1), ('Business_Male_07', 2)])
        if r.random() < .55:
            extra = [('briefcase', (r.choice(['#1b1816', '#2a1e17', '#4a2f1e']),), dict(gloss=110, when=256))]
    else:
        body = pick(r, [('Business_Female_01', 6), ('Business_Female_03', 5), ('Business_Female_02', 3), ('Medical_Female_02', 4), ('Female_Adult_15', 2)])
    return grown_up(m, r, sex, r.choice(['young', 'grown', 'grown']), body, extra, pick(r, [((), 5), (('brisk',), 5)]), True)


def worker(m, r, job):
    helmet = lambda: m.gear('helmet', r.choice(['#e8e6e0', '#e8e6e0', '#d8b820', '#e07020', '#2a5aa0']))
    extra, wear, hat, age = [], None, None, r.choice(['young', 'grown', 'grown', 'grown'])
    if job == 'docker':
        body = pick(r, [('Construction_Male_02', 6), ('Delivery_Male_01', 3), ('Construction_Male_07', 3), ('Fire_Male_02', 2), ('Gardener_Male_01', 2), ('Male_Adult_05', 1)])
        hat = pick(r, [(helmet, 3), (lambda: m.soft('woolly', r.choice(QUIET), r.choice(QUIET), gloss=5), 5), (lambda: m.soft('flatcap', r.choice(['#4a4b4d', '#3b3026']), gloss=5), 2), (lambda: None, 3)])()
    elif job == 'builder':
        body = pick(r, [('Construction_Male_07', 5), ('Construction_Male_04', 4), ('Construction_Male_02', 2)])
        hat = helmet() if r.random() < .8 else None
    elif job == 'gardener':
        body, age = 'Gardener_Male_01', r.choice(['grown', 'old'])
        hat = m.soft('flatcap', '#5e5642', gloss=5) if r.random() < .5 else None
    else:                                                   # the post: a jacket of our own colours, a bag across the shoulder
        body, wear = 'Medical_Male_02', ('#2e4668', '#b8b8b4', '#28324a', '#1b1816', '#1d2230')
        hat = m.gear('baseball', '#28324a') if r.random() < .4 else None
        extra = [('satchel.'+body, ('#7a6a4a', '#4a4032'), dict(gloss=20))]
    q = m.add(r, body, face_for(r, 'man', age, hat is not None), ('stroll',) if r.random() < .3 else (), wear, hat=hat, extra=extra, tall=min(1.08, max(.93, r.gauss(1., .03))), build=min(.9, max(-.2, r.gauss(.25, .25))), legs=r.uniform(.98, 1.03))
    if body == 'Construction_Male_04':
        l = m.rows[-1]
        l['bit'][int(l['n'])] = m.bit(m.book.names['tools'], BODY, m.layers['gear'][0], 3, (PLAIN,)*5)
        l['n'] += 1
    return q


def uniform(m, r, sex, job):
    """Ours: nobody's badge on it. The police's cap has a chequered band, a warden's a yellow one."""
    police = job == 'police'
    wear = None
    if sex == 'woman':
        body, wear = 'Security_Female_01', ('#15171e', '#dcdcdc', '#14161c', '#131211', '#15171e')
    else:
        body = r.choice(['Police_Male_03', 'Police_Male_07'] if police else ['Security_Male_01', 'Police_Male_03'])
    # A stiff cap sits over a knot of hair that a woolly one would show.
    head = r.choice(['Female_Adult_01', 'Female_Adult_02', 'Female_Adult_11', 'Female_Adult_17']) if sex == 'woman' else face_for(r, sex, r.choice(['young', 'grown']), True)
    hat, over, t = m.gear('police' if police else 'warden', '#14161c', '#d8b81c'), None, r.random()
    if police and t < (.62 if sex == 'man' else .75):       # on the beat: the tall helmet, the round hat
        hat = m.solid('custodian.man', '#12141c', '#0e0f14', gloss=25) if sex == 'man' else m.solid('bowler.woman', '#12141c', '#c4c8cc', gloss=25)
    if r.random() < (.22 if police else .35):               # where there is traffic: yellow over the coat
        body, over = 'Medical_Male_02' if sex == 'man' else 'Medical_Female_03', (VEST, 0)
        wear = ('#14161e', '#dcdcdc', '#14161c', '#131211', '#cfd622')
    return m.add(r, body, head, ('stroll',), wear, prints=over, hat=hat, tall=min(1.08, max(.96, r.gauss(1.02 if sex == 'man' else .99, .025))), build=r.uniform(-.1, .5), legs=r.uniform(.98, 1.03), mien=r.uniform(-.1, .1))


def child(m, r, sex, school=False):
    hat, extra, wear = None, [], None
    if school and r.random() < .55:                         # the big ones: grown bodies in uniform
        c, grey = r.choice(SCHOOL), r.choice(['#3a3c40', '#4a4c50', '#23262c'])
        if sex == 'boy':
            body, who, wear = 'Business_Male_01', 'man', (c, '#e4e4e0', grey, '#17130f', r.choice(['#8a1f28', '#c9a227', '#1d3f8f', '#1a5c3c']))
            head = r.choice(['Male_Adult_01', 'Male_Adult_16', 'Business_Male_01', 'Male_Adult_06', 'Male_Adult_10', 'Male_Adult_12'])
        else:
            body, who, wear = r.choice(['Female_Adult_02+school', 'Female_Adult_02+school', 'Business_Female_03+school']), 'woman', (c, '#e4e4e0', grey, '#15140f', None)
            head = r.choice(['Female_Adult_12', 'Female_Adult_17', 'Female_Adult_01', 'Female_Adult_03', 'Female_Adult_08', 'Female_Adult_11'])
        if r.random() < .7:
            extra.append(('rucksack.'+body, (r.choice(['#1d2230', '#a81e2c', '#1f3f93', '#5a2a77', '#1a5c3c']), r.choice(['#1d2230', '#c9a227'])), dict(gloss=40)))
        return m.add(r, body, head, ('cool',) if r.random() < .5 else (), wear, extra=extra, tall=r.uniform(.84, .94), build=r.uniform(-.55, -.25), legs=r.uniform(.98, 1.03))
    if sex == 'boy':
        body = 'Male_Child_01+plain' if school else r.choice(['Male_Child_01', 'Male_Child_01', 'Male_Child_01+plain', 'Male_Child_02'])
        head = pick(r, [('Male_Child_01', 5), ('Male_Child_02', 1.2)]) if body != 'Male_Child_02' else 'Male_Child_02'
    else:
        body = head = 'Female_Child_01' if school or r.random() < .9 else 'Female_Child_02'
    if school:
        c = r.choice(SCHOOL[:3])
        wear = (c, c, r.choice(['#3a3c40', '#4a4c50']), '#1b1816', c)
        extra.append(('rucksack.'+body, (r.choice(['#1d2230', '#a81e2c', '#1f3f93', '#5a2a77', '#1a5c3c']), r.choice(['#1d2230', '#c9a227'])), dict(gloss=40)))
    elif body != 'Female_Child_02':
        t = r.random()
        if t < .16:
            hat = m.soft('bobble', r.choice(STRONG+MUTED), r.choice(STRONG+PALE), gloss=5)
        elif t < .24 and sex == 'boy':
            hat = m.gear('baseball', r.choice(STRONG+QUIET))
        if r.random() < .15:
            extra.append(('rucksack.'+body, (r.choice(STRONG), r.choice(QUIET)), dict(gloss=40)))
    if r.random() < .08 and body != 'Female_Child_02':
        extra.append(('glasses.child', (r.choice(['#2a1c14', '#7a2a30']),), dict(gloss=140)))
    return m.add(r, body, head, ('child',), wear, hat=hat, extra=extra, tall=r.uniform(.80, 1.03), build=min(.6, max(-.3, r.gauss(.05, .25))), legs=r.uniform(.97, 1.02))


def dog(m, r):
    a, b = r.choice([('#2a2018', '#8a6a40'), ('#17130f', '#17130f'), ('#a87c46', '#d8c09a'), ('#d8d2c4', '#8a6a40'), ('#5a4632', '#c9b490'), ('#3a3632', '#e0dcd2')])
    l = np.zeros((), LOOK)
    t = r.uniform(.72, 1.18)
    l['kind'], l['tall'], l['build'], l['legs'], l['n'], l['r'], l['skin'], l['hair'] = 4, t, 0, 1, 1, .9, hx(a), hx(a)
    l['head'], l['shape'], l['hat'] = (1, 1, 1, 0), (0, .72*t, 1, 0), (1, 1, 1, 0)
    for i in range(16):
        l['bit'][i] = m.bit(0, SOLID, 0, 0)
    l['bit'][0] = m.bit(m.book.names['dog'], SOLID, 0, 4, (a, b, r.choice(['#a01c20', '#1c1c20', '#1d3f8f', '#5a2d18']), 0, 0), 20)
    m.said.append('dog')
    m.who.append({})
    m.rows.append(l)
    n = m.reel.names
    m.acts.append([n['dog_walk'] if q in ('walk', 'dog', 'pram', 'shop', 'hurry', 'run', 'flee') else n['dog_stand'] for q in ACTS]+[n['dog_stand']]*4)
    return True


# How many looks of each kind there are: together, without the dogs, they are the street.
CROWD = [('man', grown_up, ('man', 'grown'), 460), ('youngman', grown_up, ('man', 'young'), 400), ('woman', grown_up, ('woman', 'grown'), 480), ('youngwoman', grown_up, ('woman', 'young'), 440), ('oldman', grown_up, ('man', 'old'), 240), ('oldwoman', grown_up, ('woman', 'old'), 260),
         ('teenboy', grown_up, ('man', 'teen'), 220), ('teengirl', grown_up, ('woman', 'teen'), 220), ('boy', child, ('boy',), 140), ('girl', child, ('girl',), 140), ('schoolboy', child, ('boy', True), 100), ('schoolgirl', child, ('girl', True), 100), ('officeman', office, ('man',), 170),
         ('officewoman', office, ('woman',), 150), ('docker', worker, ('docker',), 110), ('builder', worker, ('builder',), 80), ('police', uniform, ('man', 'police'), 40), ('policewoman', uniform, ('woman', 'police'), 20), ('warden', uniform, ('man', 'warden'), 16), ('wardenwoman', uniform, ('woman', 'warden'), 16),
         ('nurse', grown_up, ('woman', 'young', 'Medical_Female_01', (), ('brisk',), True), 30), ('postman', worker, ('post',), 20), ('gardener', worker, ('gardener',), 16)]+[(n, job, (n,), 60 if n in ('waiter', 'cook') else 36) for n in JOBS]+[('dog', dog, (), 40)]
FEW = {'police', 'policewoman', 'warden', 'wardenwoman', 'nurse', 'postman', 'gardener', 'dog'} | set(JOBS)         # some of them may look alike


def everybody(m, r):
    again = 0
    for name, make, how, count in CROWD:
        first, tries = len(m.rows), 0
        if name in JOBS:                                    # men, then women: together, and each by themselves
            women = round(count*(.5 if name in ('doctor', 'waiter', 'cook', 'barber', 'hotel', 'cinema') else .28))
            for i in range(count):
                job(m, r, name, int(i >= count-women))
            m.kinds += [(name, first, count), (name+'.m', first, count-women), (name+'.f', first+count-women, women)]
            continue
        while len(m.rows)-first < count:
            tries += 1
            if not make(m, r, *how) and name not in FEW and tries < count*6:
                m.drop()                                    # nobody twice
                again += 1
        m.kind(name, first)
    for i in range(len(m.rows)):                            # behind everybody: what they have on in other weather
        if m.who[i].get('is') and m.who[i]['body'] != 'Medical_Female_01':
            m.other[i] = {s: dress(m, r, i, s) for s in ('summer', 'winter', 'inside')}
    return again
