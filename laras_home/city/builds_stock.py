"""One shared sheet of small tray photographs, using the town's wares sampler."""
import os
from pathlib import Path
import struct
import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt
import art
import textures
import market_paint

TRAYS = ('apples_red oranges pears_plums cheese_wedges fish_whole_on_ice shellfish_on_ice '
         'flowers_buckets_mixed chops_joints bread_loaves buns_cakes eggs_trays nuts_dried_fruit '
         'books_spines_up jumpers_folded sweets_loose crockery_plates').split()
BACKUP = 'apple orange plum cheese fish ice floral tomato bread bread lemon onion spines knit strawberry plate'.split()
SHEET = 'hall_trays'


def stock(town,old,new):
    sec = town.s
    names = sec[b'MATS'].decode().split('\0')
    town.tray = {}
    root = Path(__file__).resolve().parents[3]/'job_s_cx_goods/art'
    folders = [root]+[p/'job_s_cx_goods/art' for p in old.resolve().parents]
    folder = next((p for p in folders if p.is_dir()),None)
    need = [n for n in TRAYS if n not in names and folder and (folder/(n+'.png')).exists()]
    if need and SHEET not in names and (old/'city.tex').exists():
        # This is fit_s_art's append format. A tray occupies a quarter of a sheet along each axis.
        raw = (old/'city.tex').read_bytes()
        head = list(struct.unpack_from('<8I',raw))
        _,side,layers,mips = head[:4]
        assert side == textures.N and layers < 512 and len(names)<=255
        colour = Image.new('RGBA',(side,side))
        for n in need:
            i = TRAYS.index(n)
            im = Image.open(folder/(n+'.png')).convert('RGBA')
            if im.getextrema()[3][0] < 230:
                a = np.array(im)
                bad = a[:,:,3] < 230
                row,col = distance_transform_edt(bad,return_distances=False,return_indices=True)
                a[bad,:3] = a[row[bad],col[bad],:3]
                im = Image.fromarray(a)
            colour.paste(im.resize((side//4,side//4),Image.Resampling.LANCZOS),(i%4*side//4,i//4*side//4))
        tc = os.environ.get('TEXCONV',str(Path.home()/'tools/texconv/texconv.exe'))
        a = np.asarray(colour,dtype=float)[:,:,:3].mean(2)/255
        bump = textures.bumps(a,1.8,.66,.61+.39*a)
        head[2] += 1
        with (new/'city.tex').open('wb') as out:
            out.write(struct.pack('<8I',*head))
            pos = 32
            for im,srgb in [(colour,True),(textures.image(bump),False)]:
                data = textures.encode([im],tc,srgb)[0]
                for i in range(mips):
                    size = max(1,((side>>i)+3)//4)**2*16*layers
                    out.write(memoryview(raw)[pos:pos+size])
                    out.write(data[i])
                    pos += size
            out.write(raw[pos:])
        row = np.frombuffer(sec[b'MTAB'],'<f4').reshape(-1,8)[art.number(sec,'wares')].copy()
        row[0] = layers
        sec[b'MATS'] += (SHEET+'\0').encode()
        sec[b'MTAB'] += row.tobytes()
        names.append(SHEET)
    for i,n in enumerate(TRAYS):
        if n in names:
            mat = art.number(sec,n)
            table = np.frombuffer(sec[b'MTAB'],'<f4').reshape(-1,8).copy()
            table[mat,7] = 32769
            sec[b'MTAB'] = table.tobytes()
            town.tray[i] = mat,(.01,.01,.99,.99)
        elif SHEET in names and (not folder or n in need):
            x,y = i%4/4,1-i//4/4
            town.tray[i] = art.number(sec,SHEET),(x+.004,y-.246,x+.246,y-.004)
        else:
            food = BACKUP[i] in market_paint.GOODS
            town.tray[i] = ('goods' if food else 'wares'),market_paint.uv(BACKUP[i])
    print('Tray photographs',sum(isinstance(m,int) for m,uv in town.tray.values()),'of',len(TRAYS))


def tray(k,x,y,z,i):
    m,(u,v,a,b) = k.town.tray[i]
    k.box(x-.49,y-.12,z-.48,x+.49,y+.01,z+.48,'planks','d')
    k.poly([(x-.46,y+.03,z+.45),(x+.46,y+.03,z+.45),(x+.46,y+.03,z-.45),(x-.46,y+.03,z-.45)],
           m,uv=[(u,v),(a,v),(a,b),(u,b)])
