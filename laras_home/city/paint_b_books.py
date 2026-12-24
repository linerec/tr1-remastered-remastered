"""Marlowe Books: four shelves full of spines one can read, cards in an old man's hand, a few covers, a board that needs regilding."""
import math
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import Pen, arr, cloud, etching, font, mixc, periodic, picture, tile

BLUE, GILT = (30, 48, 78), (214, 172, 90)

# title | author, all of them ours
TITLES = '''A Short History of Fog|Pym
Knots for Gentlemen|Cdr Haste
The Vicar Dissents|A. Colley
Eels: a Defence|Lamb
Murder at Low Tide|V. Strand
Murder at High Tide|V. Strand
Murder, Tide Uncertain|V. Strand
Bridges I Have Doubted|Ormerod
Marrows and Men|Dobbs
The Admiral's Teeth|Fane
Sermons for Wet Sundays|Dr Mould
More Sermons, Wetter|Dr Mould
Teach Yourself Patience|Wick
Kingsmere: a Guide|1911
The Weather, Its Cause|Hobday
Soup|Mrs Allardyce
Further Soup|Mrs Allardyce
The Man Who Sold Hull|Tate
Barometers of Europe|Glass
A Spy in Worthing|Rook
Forty Years a Dentist|Pullen
Lighthouse Cookery|Keeper
Tunnels|Mole
The Ferryman's Wife|E. Quill
The Ferryman's Other Wife|E. Quill
Concrete, Its Joys|Mason
On Sitting Still|Prof. Settle
Trams of the North|Volt
Trams of the South|Volt
Poems, Mostly Rain|Drew
A Ladder to the Moon|Coyle
Rope|Hemp
The Dog It Was|Barker
Ships That Did Not Sink|Dull
Moths by Lamplight|Wing
The Duke's Trousers|Lace
Love Among the Ledgers|Penny
Drains of Antiquity|Sir J. Bogg
Chess for the Bereaved|Knight
Sheep|Ewart
The Silent Organist|Stopps
Bacon Without Tears|Rind
A Year in a Shed|Potter
Crime and Wallpaper|Paste
The Third Umbrella|Rook
War Department Jam|H.M.S.O.
Cloud Spotting, Vol. II|Hobday
Small Boats, Large Men|Haste
The Pier Mystery|V. Strand
Dead Letters|Post
Geology of the Bus Route|Stone
How to Fold a Map|Creese
The Bishop's Gambit|Mitre
Nettles and Their Uses|Dock
The Last Tram but One|Volt
Uncle Ernest in Peru|Llama
The Butler Was Out|Bell
Wool|Ewart
Hymns, Unsingable|Dr Mould
An Atlas of Puddles|Drew
Bell-Ringing Injuries|Tull
Teeth of the Empire|Pullen
The Red Kettle|Ember
Bees, a Warning|Comb
Lost Property|Findlay
A Portrait of My Aunt|Gore
Practical Glue|Paste
The Night Mail|Post
Economics Made Damp|Marsh
My Life in Gravel|Pitt
The Quiet Harbour|E. Quill
Fishwives of the World|Finn
A Handbook of Handles|Knobbs
Regrets of a Locksmith|Wards
Paper and Its Enemies|Moth
Down Our Alley|Sproat
Up Our Alley|Sproat
Ghosts of the Council|Chambers
Turnips in Wartime|Dobbs
The Sad Accordion|Reed
Tea: the Reckoning|Urn
Astronomy for Cooks|Starr
Heraldry of Pubs|Arms
Uses for Old Rope|Hemp
Violins and Violence|Bow
The Curate's Egg|Shell
A Fear of Geese|Gander
What the Tide Left|E. Quill
Buttons|Mrs Hook
The Unposted Letter|Post
Sundials in Shade|Gnomon
The Minister Is Out|Plumb
Rabbits|Warren
The Long Weekend|Rook
Mud Larks|Finn
Silence in Class|Miss Birch
Songs of the Gasworks|Drew
Upright Pianos|Keys
Who Was Who Was That|Anon.
A Walk to the Shops|Strider
The Moral Trout|Lamb
Marsh Birds, Mostly Brown|Wing
Signals|Volt
The Clockmaker's Alibi|V. Strand
Hats Off|Lace
The Other Shoe|Last
Ventilation|Sir J. Bogg
The Cook Regrets|Rind
The Sinking Feeling|Dull
Wives of the Lighthouse|Keeper
Tact, in 12 Volumes  Vol. 9|Wick
On the Buses, 1931|Volt
Corks|Glass
Trial by Jelly|Mould
The Wrong Cathedral|A. Colley
Dust|Moth
Night Classes|Miss Birch
Fifty Walks, All Uphill|Strider
The Emperor's Plumber|Plumb
Cats Who Knew Me|Marlowe
A Bore's Guide to Bores|Drill
Clouds Over Swindon|Hobday
Rhubarb|Dobbs'''.split('\n')

STRIP_W, STRIP_H, STRIPS = 1024, 186, []
TALL = .262                                                   # metres a strip is high
CLOTHS = [(94, 26, 24), (30, 46, 74), (34, 60, 46), (122, 94, 50), (56, 42, 36), (152, 142, 122), (112, 60, 26), (72, 74, 84), (142, 36, 32), (40, 76, 88), (26, 26, 30), (86, 34, 62), (180, 160, 120), (60, 72, 40)]
JACKETS = [(238, 232, 214), (236, 120, 40), (240, 200, 60), (200, 40, 36), (60, 130, 160), (236, 236, 232), (100, 150, 90), (30, 34, 44), (226, 160, 170), (140, 100, 160)]


def _plan():
    r = Random(1979)
    deck = TITLES[:]
    r.shuffle(deck)
    k = 0
    for s in range(4):
        x, out = 0, []
        while x < STRIP_W-9:
            title, who = deck[k % len(deck)].split('|')
            k += 1
            kind = r.choice(('cloth', 'cloth', 'jacket', 'paper'))
            many = 3 if r.random() < .05 and kind == 'cloth' else 1                          # a set
            w = int(r.uniform(13, 21) if kind == 'paper' else r.uniform(19, 44))
            h = r.uniform(.176, .186) if kind == 'paper' else r.uniform(.19, .258)
            c = r.choice(JACKETS if kind != 'cloth' else CLOTHS)
            if kind == 'paper' and r.random() < .5:
                c = (236, 120, 40) if r.random() < .5 else (90, 150, 110)
            c = tuple(int(v*r.uniform(.86, 1.06)) for v in c)
            for q in range(many):
                e = min(x+w, STRIP_W)
                if STRIP_W-e < 11:
                    e = STRIP_W
                out.append(dict(x0=x, x1=e, h=h, c=c, kind=kind, title=title+(f' {"I"*(q+1)}' if many > 1 else ''), who=who, seed=k*7+q))
                x = e
                if x >= STRIP_W-9:
                    break
        STRIPS.append(out)


_plan()


def _spine(b):
    """One back, standing: drawn lying down and turned."""
    w, h = b['x1']-b['x0'], int(b['h']/TALL*STRIP_H)
    r = Random(b['seed'])
    c = b['c']
    p = Pen(h, w, c, b['seed'])                               # its head to the left
    light = sum(c) > 400
    ink = (40, 30, 28) if light else ((226, 190, 110) if b['kind'] == 'cloth' else (240, 236, 224))
    d = p.d
    f = r.choice(('BASKVILL.TTF', 'GARABD.TTF', 'timesbd.ttf', 'BOD_B.TTF', 'ROCKB.TTF')) if b['kind'] == 'cloth' else r.choice(('gill', 'GILB____.TTF', 'ROCKB.TTF', 'arialbd.ttf', 'COOPBL.TTF', 'BRITANIC.TTF', 'georgiab.ttf'))
    if b['kind'] == 'cloth':
        for x in (int(h*.05), int(h*.09), int(h*.90), int(h*.95)):
            d.line([(x, 0), (x, w)], fill=ink, width=1)
        if r.random() < .35:                                  # a label of leather
            d.rectangle([h*.12, 1, h*.66, w-2], fill=mixc(c, (20, 10, 10), .55))
            ink = (226, 190, 110)
    elif b['kind'] == 'paper':
        d.rectangle([h*.10, 0, h*.72, w], fill=(240, 234, 216))
        ink = (30, 26, 26)
    elif r.random() < .5:
        d.rectangle([0, 0, h*r.uniform(.08, .2), w], fill=r.choice(JACKETS))
    p.words(b['title'], (h*.13, max(1, w*.13), h*.67, w-max(2, w*.13)), f, ink, 24)
    p.words(b['who'], (h*.71, max(2, w*.22), h*.89, w-max(2, w*.22)), f, ink if b['kind'] != 'paper' else ((240, 234, 216) if not light else ink), 15)
    a = np.asarray(p.im, np.float32)
    round_ = 1-.34*np.abs(np.linspace(-1, 1, w))**3           # a back is not flat
    g = np.random.default_rng(b['seed'])
    fade = 1.02+.34*cloud(h, w, g, 2, 3)[..., None]
    a = (a*.94+10)*round_[:, None, None]*fade
    a[:, :3] = a[:, :3]*.6+60
    return arr(a).rotate(-90, expand=True)


def _strip(i):
    @picture(f'books_b{i}', STRIP_W, STRIP_H)
    def _(p):
        p.d.rectangle([0, 0, STRIP_W, STRIP_H], fill=(20, 15, 12))
        for b in STRIPS[i]:
            im = _spine(b)
            p.im.paste(im, (b['x0'], STRIP_H-im.height))


for _i in range(4):
    _strip(_i)


@tile('paper_marlowe')
def _(n):
    """A wallpaper of 1931: small sprigs, brown where hands and chairs have been. .7 m."""
    im = Image.new('RGB', (n, n), (206, 190, 150))
    d = ImageDraw.Draw(im)
    q = n//6
    for i in range(7):
        for j in range(7):
            x, y = i*q+(j % 2)*q//2, j*q
            for ox in (-n, 0, n):
                d.line([(x+ox, y+q*.32), (x+ox, y-q*.1)], fill=(126, 140, 96), width=2)
                for s in (-1, 1):
                    d.ellipse([x+ox+s*7-6, y+4, x+ox+s*7+6, y+12], fill=(140, 152, 104))
                for k in range(5):
                    a = math.tau*k/5
                    d.ellipse([x+ox+6*math.cos(a)-4, y-q*.16+6*math.sin(a)-4, x+ox+6*math.cos(a)+4, y-q*.16+6*math.sin(a)+4], fill=(176, 96, 84))
    im = im.transpose(Image.FLIP_TOP_BOTTOM)                  # v runs upwards on a wall
    g = np.random.default_rng(8)
    return arr(np.asarray(im, np.float32)*(.80+.30*periodic(n, g, 2)[..., None])*(.96+.08*g.random((n, n, 1))))


@picture('fascia_marlowe', 1024, 104)
def _(p):
    p.cloudy(BLUE, .3, 4)
    p.words('MARLOWE  BOOKS', (170, 8, 854, 96), 'BASKVILL.TTF', GILT, shade=(10, 16, 30))
    p.words('BOUGHT\n& SOLD', (24, 22, 150, 82), 'BASKVILL.TTF', GILT)
    p.words('LENT\nUNWISELY', (874, 22, 1000, 82), 'BASKVILL.TTF', GILT)
    p.d.line([(12, 6), (1012, 6)], fill=GILT, width=2)
    p.d.line([(12, 98), (1012, 98)], fill=GILT, width=2)
    a = np.asarray(p.im, np.float32)                          # gilding that comes off
    w = cloud(1024, 104, np.random.default_rng(3), 30, 4)
    k = np.clip((w-.60)*9, 0, .8)[..., None]
    p.take(arr(a*(1-k)+np.array(BLUE, np.float32)*1.1*k))


CARDS = ['SEA', 'MURDER', 'GOD', 'COOKERY & WAR', 'RAILWAYS', 'LOCAL', 'POETRY\nupstairs, sit down first', 'NOVELS A - most of H', 'FRENCH, or damaged', 'GHOSTS\n(not guaranteed)', 'UNSORTED\nsince 1979', 'MIND THE STAIR.\nMind the books on the stair.',
         'If you drop it\nyou have read it.', 'BIRDS, etc.', 'ALL 50p\nexcept what is good', 'The cat is not for sale.\nHe is the owner.']
for _i, _t in enumerate(CARDS):
    def _card(p, t=_t, i=_i):
        p.d.rectangle([0, 0, 164, 56], fill=((236, 226, 196), (240, 236, 222), (226, 206, 160))[i % 3])
        p.words(t, (8, 5, 156, 51), 'segoeprb.ttf' if i % 2 else 'LHANDW.TTF', (24, 34, 90) if i % 3 else (120, 20, 24))
        p.fade(.10, .16, i)
    picture(f'card_b{_i}', 164, 56)(_card)


# ---------------------------------------------------------------------------------------------------- covers for the window and the paperbacks
COVERS = [('MURDER AT\nLOW TIDE', 'V. Strand', 'tide'), ('EELS', 'a Defence', 'eel'), ('THE THIRD\nUMBRELLA', 'Rook', 'umbrella'), ('LIGHTHOUSE\nCOOKERY', 'Keeper', 'light'), ('A FEAR OF\nGEESE', 'Gander', 'goose'),
          ('MOTHS BY\nLAMPLIGHT', 'Wing', 'moth'), ('THE FERRYMAN\'S\nOTHER WIFE', 'E. Quill', 'boat'), ('TRAMS OF\nTHE SOUTH', 'Volt', 'tram')]


def _cover(i, title, who, what):
    @picture(f'cover_b{i}', 92, 140)
    def _(p):
        q = Pen(276, 420, (0, 0, 0), i+3)
        d, r = q.d, q.r
        back, ink = [((24, 40, 60), (230, 210, 150)), ((210, 200, 160), (40, 60, 50)), ((170, 30, 34), (240, 230, 210)), ((60, 120, 150), (250, 240, 200)), ((226, 216, 190), (30, 50, 90)), ((40, 30, 46), (236, 200, 120)),
                     ((80, 110, 100), (240, 226, 190)), ((230, 150, 50), (50, 24, 20))][i]
        d.rectangle([0, 0, 276, 420], fill=back)
        if what == 'tide':
            for k in range(9):
                y = 250+k*18
                d.line([(x, y+8*math.sin(x/22+k)) for x in range(0, 280, 6)], fill=mixc(back, ink, .3+.05*k), width=4)
            d.ellipse([170, 150, 230, 210], fill=ink)
            d.line([(60, 330), (96, 246)], fill=(200, 60, 50), width=12)          # an arm
            d.ellipse([90, 226, 112, 250], fill=(200, 60, 50))
        elif what == 'eel':
            d.line([(138+80*math.sin(k/9), 130+k*2.2) for k in range(110)], fill=ink, width=20, joint='curve')
            d.ellipse([124, 112, 156, 146], fill=ink)
            d.ellipse([140, 122, 147, 129], fill=back)
        elif what == 'umbrella':
            for k, x in enumerate((70, 138, 206)):
                y = 200+k % 2*50
                d.pieslice([x-46, y-40, x+46, y+44], 180, 360, fill=ink if k < 2 else (20, 14, 16))
                d.line([(x, y), (x, y+66)], fill=ink if k < 2 else (20, 14, 16), width=5)
        elif what == 'light':
            d.polygon([(116, 360), (160, 360), (150, 190), (126, 190)], fill=(240, 240, 230))
            for k in range(3):
                d.rectangle([116+k*3, 320-k*50, 160-k*3, 342-k*50], fill=(200, 40, 36))
            d.polygon([(138, 176), (0, 120), (0, 220)], fill=ink)
            d.polygon([(138, 176), (276, 120), (276, 220)], fill=ink)
            d.rectangle([124, 160, 152, 190], fill=(30, 30, 34))
        elif what == 'goose':
            d.ellipse([70, 240, 220, 350], fill=(250, 250, 246), outline=ink, width=5)
            d.line([(100, 270), (80, 200), (92, 150)], fill=ink, width=36, joint='curve')
            d.line([(100, 270), (80, 200), (92, 150)], fill=(250, 250, 246), width=26, joint='curve')
            d.ellipse([70, 120, 118, 166], fill=(250, 250, 246), outline=ink, width=5)
            d.polygon([(74, 136), (30, 146), (74, 156)], fill=(230, 130, 40))
            d.ellipse([84, 134, 93, 143], fill=ink)
        elif what == 'moth':
            for s in (-1, 1):
                d.polygon([(138, 220), (138+s*110, 160), (138+s*96, 250), (138, 250)], fill=ink)
                d.polygon([(138, 246), (138+s*84, 260), (138+s*50, 320)], fill=mixc(back, ink, .7))
                d.ellipse([138+s*70-12, 186, 138+s*70+12, 210], fill=back)
            d.ellipse([128, 200, 148, 310], fill=mixc(back, ink, .4))
        elif what == 'boat':
            d.polygon([(30, 300), (246, 300), (206, 340), (70, 340)], fill=ink)
            d.line([(120, 300), (120, 160)], fill=ink, width=6)
            d.polygon([(126, 166), (210, 280), (126, 280)], fill=mixc(back, ink, .75))
            for k in range(4):
                d.line([(20+k*8, 356+k*12), (256-k*8, 356+k*12)], fill=mixc(back, ink, .4), width=4)
        else:
            d.rounded_rectangle([40, 190, 236, 330], 12, fill=ink)
            for k in range(4):
                d.rectangle([56+k*44, 206, 90+k*44, 250], fill=(250, 230, 180))
            d.rectangle([40, 268, 236, 282], fill=(250, 230, 180))
            for x in (84, 192):
                d.ellipse([x-20, 316, x+20, 356], fill=ink, outline=back, width=5)
            d.line([(138, 190), (180, 120)], fill=ink, width=6)
        q.words(title, (14, 14, 262, 100), ('FRAHV.TTF', 'ROCKB.TTF', 'BRITANIC.TTF', 'gill')[i % 4], ink)
        q.words(who, (60, 384, 216, 410), 'gill', ink)
        q.fade(.14, .16, i)
        p.take(q.im.resize((92, 140), Image.LANCZOS))


for _i, _c in enumerate(COVERS):
    _cover(_i, *_c)


@picture('map_marlowe', 236, 300)
def _(p):
    """Kingsmere as a man on foot drew it in 1746: river, walls, a sea serpent for the empty corner."""
    ink, paper = (70, 48, 30), (222, 204, 164)
    p.cloudy(paper, .25, 4)
    d, r = p.d, p.r
    shore = [(0, 196+10*math.sin(0))]+[(x, 200+12*math.sin(x/28)+6*math.sin(x/9)) for x in range(4, 240, 4)]
    for k in range(6):
        d.line([(x, y+4+k*4) for x, y in shore], fill=mixc(paper, ink, .5-.07*k))
    d.line(shore, fill=ink, width=2)
    river = [(120+26*math.sin(y/34), y) for y in range(0, 204, 4)]
    d.line(river, fill=mixc(paper, ink, .35), width=9)
    d.line(river, fill=paper, width=6)
    for k in range(150):
        x, y = 118+r.gauss(0, 44), 118+r.gauss(0, 34)
        if y < 190 and abs(x-(120+26*math.sin(y/34))) > 8:
            d.rectangle([x, y, x+r.uniform(4, 10), y+r.uniform(3, 7)], fill=mixc(paper, (150, 60, 40), .6), outline=ink)
    d.ellipse([56, 66, 186, 184], outline=ink, width=2)
    d.line([(174, 246), (184, 238), (194, 250), (204, 240), (214, 252)], fill=ink, width=4, joint='curve')
    p.words('A PLAN of KINGSMERE', (14, 8, 222, 28), 'BASKVILL.TTF', ink)
    p.words('surveyed on Foot by T. Creese, 1746', (14, 28, 222, 42), 'PERI____.TTF', ink)
    p.words('THE MERE SEA', (20, 256, 150, 276), 'PERI____.TTF', ink)
    p.border(3, ink, 2)


@picture('hours_marlowe', 150, 188)
def _(p):
    p.cloudy((238, 228, 200), .12, 3)
    p.words('OPEN', (10, 8, 140, 44), 'BASKVILL.TTF', (120, 20, 24))
    p.words('Ten until half past five.\nNot Sundays.\nNot when it says otherwise.', (10, 50, 140, 112), 'LHANDW.TTF', (24, 34, 90))
    p.words('Bell does not work.\nNeither do I much.\nCome in.', (10, 118, 140, 180), 'LHANDW.TTF', (24, 34, 90))


@picture('leaves_b', 200, 140)
def _(p):
    """A book lying open."""
    p.d.rectangle([0, 0, 200, 140], fill=(232, 222, 196))
    for x in range(100):
        v = int(60*math.exp(-abs(x-0)/7.))
        for s in (99-x, 100+x):
            p.d.line([(s, 0), (s, 140)], fill=(232-v, 222-v, 196-v))
    p.lines((14, 14, 88, 126), 13, (90, 80, 70), 1)
    p.d.rectangle([116, 14, 184, 60], outline=(90, 80, 70))
    p.im.paste(etching(66, 44, 5, 'ship').resize((66, 44)), (117, 15))
    p.lines((112, 70, 186, 126), 7, (90, 80, 70), 1)


@picture('rug_b', 192, 288)
def _(p):
    """A rug from somewhere east of Port Road."""
    red, blue, sand = (120, 34, 30), (34, 44, 74), (206, 172, 120)
    d = p.d
    d.rectangle([0, 0, 192, 288], fill=red)
    for k, c in ((6, sand), (9, blue), (24, sand), (27, red)):
        d.rectangle([k, k, 191-k, 287-k], fill=c)
    for i in range(12):
        for x in (13, 172):
            d.polygon([(x+3, 30+i*20), (x+8, 38+i*20), (x+3, 46+i*20), (x-2, 38+i*20)], fill=sand)
    for i in range(7):
        for y in (13, 268):
            d.polygon([(36+i*20, y-2), (44+i*20, y+3), (36+i*20, y+8), (28+i*20, y+3)], fill=sand)
    for cy in (84, 144, 204):
        for r, c in ((40, blue), (32, sand), (26, red), (14, sand), (8, blue)):
            d.polygon([(96, cy-r), (96+r*1.3, cy), (96, cy+r), (96-r*1.3, cy)], fill=c)
    g = np.random.default_rng(4)
    a = np.asarray(p.im, np.float32)*(.70+.4*g.random((288, 192, 1)))
    k = np.clip((cloud(192, 288, g, 3, 4)-.5)*3, 0, .55)[..., None]
    p.take(arr(a*(1-k)+np.array([124, 104, 84], np.float32)*k))


@picture('fur_b', 128, 96)
def _(p):
    """A tabby from end to end: stripes across, a dark line down the back, pale underneath."""
    g = np.random.default_rng(5)
    y, x = np.mgrid[0:96, 0:128].astype(np.float32)
    v, u = y/96, x/128
    back = np.exp(-((v-.25)/.035)**2)
    belly = np.exp(-((np.abs(v-.75))/.13)**2)
    n = cloud(128, 96, g, 5, 4)
    s = np.clip((np.sin(u*58+n*5+np.abs(v-.25)*5)-.05)*1.7, 0, 1)*(1-belly)
    a = np.array([150, 130, 112], np.float32)*(1-belly[..., None])+np.array([216, 204, 186], np.float32)*belly[..., None]
    k = np.clip(s*.82+back*.8, 0, 1)[..., None]
    a = a*(1-k)+np.array([58, 48, 44], np.float32)*k
    hair = np.asarray(arr(g.random((96, 32))*255).resize((128, 96)), np.float32)/255
    p.take(arr(a*(.80+.38*hair[..., None])))


@picture('face_b', 64, 64)
def _(p):
    """His head from above and in front: the M on the brow, the pale muzzle low down."""
    g = np.random.default_rng(6)
    p.take(arr(np.array([146, 126, 108], np.float32)*(.84+.3*g.random((64, 64, 1)))))
    d, dark = p.d, (60, 50, 46)
    for q in (-14, -7, 0, 7, 14):
        d.line([(32+q*.8, 24), (32+q, 40)], fill=dark, width=2)
    for q in (-1, 1):
        d.line([(32+q*14, 40), (32+q*30, 34)], fill=dark, width=2)
        d.line([(32+q*16, 46), (32+q*30, 46)], fill=dark, width=2)
    d.rectangle([20, 0, 44, 8], fill=(216, 204, 186))


@picture('post_b', 120, 90)
def _(p):
    p.cloudy((240, 234, 214), .1, 2)
    p.words('Gone to a funeral\n(book sale after).\nBack Thursday.', (8, 8, 112, 82), 'LHANDW.TTF', (24, 34, 90))


assert font and ImageFilter
