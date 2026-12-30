"""street.tex: what stands behind the glass of the shops and the dirt on the walls. Pictures that are missing yet lend their place to another.

python streetart.py ROOMS WINDOWS HOMES MORE texconv.exe OUT     (four folders of pictures)"""
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).parent))
from textures import encode  # noqa: E402

N, MAGIC = 1024, 0x54525453
# The order the shaders know (city_shaders.h, kBehind and kDisplay).
ROOMS = 'books bakery music records tailor toys antiques chemist cafe ship grocer tv pub florist shoes travel'.split()
SHOWS = 'books bakery music records tailor toys antiques chemist ship grocer tv florist shoes travel camera hats'.split()
HOMES = 'parlour bed kitchen study piano attic office hall nursery store club green'.split()
# Trades that came later, each with a room and a window, and whose they have while their own are missing.
MORE = {'dairy': 'grocer', 'butcher': 'grocer', 'cycles': 'ship', 'optician': 'chemist', 'hair': 'tailor', 'jeweller': 'antiques', 'gallery': 'antiques',
        'ironmonger': 'ship'}
MASKS = (('streaks', 'soot', 'damp', 'peel'), ('road', 'puddle', None, None))


def cut_out(im):
    """Goods before one flat colour: the colour becomes the way through, and its glow on the edges goes."""
    a = np.asarray(im.convert('RGB'), np.float32)/255
    edge = np.concatenate([a[:8].reshape(-1, 3), a[:a.shape[0]//2, :6].reshape(-1, 3), a[:a.shape[0]//2, -6:].reshape(-1, 3)])
    key = np.median(edge, 0)
    if key[1] > key[0]:                                       # green
        over = a[..., 1]-np.maximum(a[..., 0], a[..., 2])
        full = key[1]-max(key[0], key[2])
    else:                                                     # magenta
        over = np.minimum(a[..., 0], a[..., 2])-a[..., 1]
        full = min(key[0], key[2])-key[1]
    through = np.clip((over/full-.12)/.62, 0, 1)
    c = a.copy()
    spill = np.clip(over, 0, None)
    if key[1] > key[0]:
        c[..., 1] -= spill
    else:
        c[..., 0] -= spill
        c[..., 2] -= spill
    alpha = 1-through
    # What cannot be seen takes the colour of its neighbours, or every small copy would carry a dark rim.
    small = [(c*alpha[..., None], alpha)]
    im1 = Image.fromarray((np.clip(c, 0, 1)*255).astype(np.uint8))
    for r in (4, 16, 64):
        w, h = max(1, im1.width//r), max(1, im1.height//r)
        p = [np.asarray(Image.fromarray(((q if q.ndim == 2 else q[..., k])*255).astype(np.uint8)).resize((w, h), Image.BOX).resize(im1.size, Image.BILINEAR), np.float32)/255
             for q in small[0] for k in range(1 if q.ndim == 2 else 3)]
        near = np.stack(p[:3], -1)/np.maximum(p[3], .004)[..., None]
        hole = (alpha < .02) & (p[3] > .02) & (c.sum(-1) < 9) if r == 4 else (alpha < .02) & (p[3] > .02) & ~done
        c[hole] = near[hole]
        done = hole if r == 4 else done | hole
    stands = alpha[:, alpha.shape[1]//8:-alpha.shape[1]//8].mean(1) > .5             # nothing below the board they stand on
    low = len(stands)-int(np.argmax(stands[::-1]))
    im = Image.fromarray((np.clip(np.dstack([c, alpha]), 0, 1)*255+.5).astype(np.uint8), 'RGBA').crop((0, 0, im.width, low))
    out = Image.new('RGBA', (im.width, round(im.width*9/16)), (0, 0, 0, 0))
    out.paste(im, (0, out.height-im.height))
    return out


def hollows():
    """How an old street lies: broad soft hollows that join, every height as common as every other, without a seam."""
    r = np.random.default_rng(1997)
    f = np.hypot(*np.meshgrid(np.fft.fftfreq(N)*N, np.fft.fftfreq(N)*N))
    a = np.fft.ifft2(np.fft.fft2(r.standard_normal((N, N)))*np.exp(-(f/9.)**2)*(1+f*.35)).real
    b = np.fft.ifft2(np.fft.fft2(r.standard_normal((N, N)))*np.exp(-(f/38.)**2)).real
    a = a/a.std()+.16*b/b.std()
    rank = np.empty(N*N)
    rank[np.argsort(a.ravel())] = np.linspace(0, 255, N*N)
    return rank.reshape(N, N).astype(np.uint8)


def main(rooms, shows, homes, more, texconv, out):
    rooms, shows, homes, more = Path(rooms), Path(shows), Path(homes), Path(more)
    colour, have = [], 0
    def take(folder, head, names, how):
        nonlocal have
        there = [n for n in names if (folder/f'{head}_{n}.png').exists()]
        for i, n in enumerate(names):
            if there:
                p = folder/f'{head}_{n if n in there else there[i % len(there)]}.png'
                colour.append(how(Image.open(p)).resize((N, N), Image.LANCZOS))
            else:
                colour.append(Image.new('RGBA', (N, N), (0, 0, 0, 0)))
        print(head, len(there), 'of', len(names), [n for n in names if n not in there], flush=True)
        return len(there)
    a = take(rooms, 'shop', ROOMS, lambda im: im.convert('RGBA'))
    b = take(shows, 'show', SHOWS, cut_out)
    h = take(homes, 'home', HOMES, lambda im: im.convert('RGBA'))
    for head, old, how in (('shop', rooms, lambda im: im.convert('RGBA')), ('show', shows, cut_out)):
        own = [n for n in MORE if (more/f'{head}_{n}.png').exists()]
        for n, lent in MORE.items():
            colour.append(how(Image.open(more/f'{head}_{n}.png' if n in own else old/f'{head}_{lent}.png')).resize((N, N), Image.LANCZOS))
        print('more', head, len(own), 'of', len(MORE), [n for n in MORE if n not in own], flush=True)
    masks = []
    for four in MASKS:
        planes = []
        for n in four:
            p = rooms/f'mask_{n}.png'
            g = np.asarray(Image.open(p).convert('L').resize((N, N), Image.LANCZOS), np.float32) if n and p.exists() else np.zeros((N, N), np.float32)
            if n and p.exists() and n != 'peel':              # every one uses the whole of its range
                lo, hi = np.percentile(g, (2, 99.5))
                g = np.clip((g-lo)/max(hi-lo, 1), 0, 1)*255
            planes.append(hollows() if n == 'puddle' else g.astype(np.uint8))
        masks.append(Image.fromarray(np.dstack(planes), 'RGBA'))
    c, m = encode(colour, texconv, True), encode(masks, texconv, False)
    with open(out, 'wb') as f:
        f.write(struct.pack('<8I', MAGIC, N, len(c), len(m), 11, a, b, h))
        for arr in (c, m):
            for level in range(11):
                for q in arr:
                    f.write(q[level])
    print(Path(out).stat().st_size//1000000, 'MB')


if __name__ == '__main__':
    main(*sys.argv[1:7])

# The second stock of windows. Keep every room, print sheet and mask at its old index.
def refit(old, new, folder, texconv):
    with Path(old).open('rb') as f:
        if struct.unpack('<8I',f.read(32))[2] == 124:
            return  # fit_s_fronts supplied the complete array
    windows = {0:'books', 1:'baker', 3:'records', 4:'menswear', 5:'toys', 6:'antiques',
               7:'chemist', 9:'greengrocer', 10:'electrical_tv', 11:'florist', 12:'shoes',
               13:'travel_agent', 15:'ladieswear', 37:'butcher', 38:'bicycles',
               39:'optician', 41:'jeweller', 43:'ironmonger'}
    pictures, keys = [], []
    for show, name in windows.items():
        path = Path(folder)/'job_s_cx_shops/art'/('win_'+name+'.png')
        if not path.exists():
            continue
        with Image.open(path) as src:
            # These are full shop photographs. Let the room behind show above the goods.
            im = src.convert('RGBA')
            high = round(im.width*9/16)
            im = im.crop((0, im.height-high, im.width, im.height)).resize((N, N), Image.LANCZOS)
        mask = np.clip((np.arange(N, dtype=np.float32)/N-.02)*3., 0, 1)
        im.putalpha(Image.fromarray(np.broadcast_to((255*mask).astype('u1')[:, None], (N, N))))
        pictures.append(im)
        keys.append(16+show)
    if not pictures:
        return
    raw = bytearray(Path(old).read_bytes())
    magic, side, layers, _, mips = struct.unpack_from('<5I', raw)
    if (magic, side, mips) != (MAGIC, N, 11) or layers < 60:
        raise ValueError('unexpected street.tex')
    data = encode(pictures, texconv, True)
    at = 32
    for m in range(mips):
        size = len(data[0][m])
        for k, picture in zip(keys, data):
            raw[at+k*size:at+(k+1)*size] = picture[m]
        at += layers*size
    Path(new).write_bytes(raw)
    print('street.tex replaced display layers', keys)


# Round two: use the existing room slots and keep printed sheets 60..92.
FRONT = """win_menswear win_tea_room win_baker win_butcher win_records
win_bank win_restaurant win_travel_agent win_pub_lounge workshop_tailor
win_books win_shoes win_cafe win_chemist win_jeweller
win_ironmonger win_dry_cleaner win_furniture win_musical_instruments win_greengrocer
win_chip_shop win_computers_1997 win_antiques win_florist win_toys
win_sweets win_optician win_electrical_tv win_sewing_wool win_off_licence
solicitor win_building_society win_estate_agent win_bicycles win_newsagent
win_barber win_charity win_fishing_tackle office_files office_meeting
office_desks_1997 office_desks_1997_day office_drawing_board win_cameras win_hats
win_beds win_hairdresser workshop_garage room_sitting_floral room_bedroom_double
room_kitchen_pine room_study_books room_dining room_bedroom_teenager room_sitting_modern_1997
room_sitting_old_lady room_nursery room_kitchen_1970s room_student room_stairs_hall""".split()
EXTRA = """room_sitting_floral_day room_bedroom_double_day room_kitchen_pine_day room_bedroom_child
room_empty_being_decorated room_christmas_tree""".split()
# Original rooms with matching cut-outs, plus the independent counter
# displays. Retain their complete BC7 mip chains without another encode.
STOCK = {17:12,116:44,118:52,119:9,120:24,121:50,122:58,123:19,
         31:16,45:20,46:21,47:23,29:25,44:28}


def placard(i, folder):
    from PIL import ImageDraw, ImageFont
    import art
    if i < 10:
        path = folder/'job_s_pic_gables/art'/('ghost_%d.png' % (i+1))
        a = np.array(Image.open(path).convert('RGB'),np.float32)/255
        c, alpha = art.through(a)
        # Keep the ink and wear. The real mortar lies under it.
        light = np.clip((c.mean(2)-.42)*2.5,0,1)
        return Image.fromarray((np.dstack((c, alpha*(.24+.76*light)))*255).astype('u1'))
    r = np.random.default_rng(i)
    names = 'FENMILL TEALBY HARTFEN GRATLEY ASHMERE TARNWICK PENLOW MEREBANK RILLFORD BELLGARTH'.split()
    goods = ['FINE MALT', 'SOAP WORKS', 'PRINTING INKS', 'ROLLER FLOUR']
    j = i-10
    im = Image.new('RGBA',(512,312),[(93,44,31),(38,66,73),(57,78,51)][i%3])
    d = ImageDraw.Draw(im)
    d.rectangle((8,8,503,303),outline=(224,202,156),width=5)
    for row,s in enumerate((names[j%10],goods[j//10])):
        path = Path('C:/Windows/Fonts')/('georgiab.ttf' if (i+row)%2 else 'arialbd.ttf')
        font = ImageFont.truetype(str(path),100)
        font = ImageFont.truetype(str(path),min(92,int(45500/font.getlength(s))))
        d.text((256,90+row*130),s,anchor='mm',fill=(246,227,178),font=font)
    a = r.uniform(.25,1.,(42,70))
    edge = np.minimum.outer(np.minimum(np.arange(312),np.arange(311,-1,-1)),np.minimum(np.arange(512),np.arange(511,-1,-1)))
    age = np.asarray(Image.fromarray(a.astype('f')).resize(im.size,Image.BICUBIC))
    im.putalpha(Image.fromarray((255*np.clip(age*1.6-.35,0,1)*np.clip(edge/20,0,1)).astype('u1')))
    return im


def fronts(old, new, folder, texconv):
    import art
    import os
    folder = Path(folder)
    raw = Path(old).read_bytes()
    h = list(struct.unpack_from('<8I', raw))
    if h[:5] != [MAGIC,N,93,2,11]:
        raise ValueError('fronts need the 93-layer printed town')
    pages = {}
    for i, name in list(enumerate(FRONT))+list(enumerate(EXTRA,110))+[(117,'win_ladieswear')]:
        if i in STOCK:
            continue
        path = folder/'job_s_cx_shops/art'/(name+'.png')
        with Image.open(path) as src:
            pages[i] = src.convert('RGB').resize((N,N),Image.LANCZOS).convert('RGBA')
    for i in range(68):
        if i < 20:
            key = 'objects' if i < 16 else 'gables'
            name = 'door_%02d'%(i+1) if i < 16 else ('alarm_box','ivy_1','ivy_2','ivy_bare')[i-16]
            src = Image.open(folder/('job_s_cx_'+key)/'art'/(name+'.png')).convert('RGBA')
            if i < 16:
                src = src.crop(src.getchannel('A').point(lambda x:255 if x>155 else 0).getbbox())
        else:
            src = placard(i-20,folder)
        # Bleed before reducing. PIL's RGBA filtering premultiplies, so
        # resize the straight colour and coverage separately.
        a = np.asarray(src,np.float32)/255
        c,alpha = art.bleed(a[...,:3],a[...,3])
        rect = Image.fromarray((c*255).astype('u1')).resize((496,496),Image.LANCZOS)
        rect.putalpha(Image.fromarray((alpha*255).astype('u1')).resize((496,496),Image.LANCZOS))
        tile = Image.fromarray(np.pad(np.asarray(rect),((8,8),(8,8),(0,0)),mode='edge'))
        if i%4 == 0:
            page = pages[93+i//4] = Image.new('RGBA',(N,N))
        page.paste(tile,(512*(i%2),512*(i//2%2)))
    assert set(pages)|set(STOCK)==set(range(60))|set(range(93,124))
    output = {}
    while pages:
        ids = sorted(pages)[:12]
        output.update(zip(ids,encode([pages.pop(i) for i in ids],texconv,True)))
        print('front pictures', len(output),flush=True)
    h[2] = 124
    tmp = Path(new).with_suffix('.tex.new')
    with tmp.open('wb') as f:
        f.write(struct.pack('<8I',*h))
        at = 32
        for level in range(11):
            size = len(output[0][level])
            for i in range(124):
                k = STOCK.get(i,i)
                f.write(output[i][level] if i in output else raw[at+k*size:at+(k+1)*size])
            at += 93*size
        f.write(raw[at:])
    added = tmp.stat().st_size-len(raw)
    assert 0 < added < 90000000
    os.replace(tmp,new)
    print('street.tex added bytes',added,flush=True)
