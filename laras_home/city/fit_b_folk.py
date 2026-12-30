"""run.py fit_b_folk OLD NEW. Eight RGBA swatches for year_gl's moving cloth."""
from pathlib import Path
import os
import sys
import struct
import tempfile
import numpy as np
from PIL import Image, ImageDraw, ImageFont

SWATCHES = ('stripe_deck_1', 'stripe_deck_2', 'stripe_wind_1', 'stripe_wind_2', 'rug_tartan', 'towel_3', 'towel_1', 'towel_2')

def pony(old, stream):
    # The town dog's bind skeleton, in the same joint order as people97.dog_rows.
    # A longer barrel, high withers, straight forelegs and a lower hock.
    with (old/'people.trp').open('rb') as f:
        magic, n, _ = struct.unpack('<8sII', f.read(16))
        assert magic == b'TRPEOP01'
        table = [struct.unpack('<4sIQQ', f.read(24)) for _ in range(n)]
        at = next(pos for tag, _, pos, size in table if tag == b'BONE' and size >= 5*42*64)
        f.seek(at+4*42*64)
        joints = -np.frombuffer(f.read(30*64), '<f4').reshape(30, 4, 4)[:, 1:, 3]
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'films'))
    from sculpt import Clay
    clay = Clay()
    hips, chest = joints[[0, 3]]*[1.65, 1.86, 1.72]
    clay.ball(hips, (.228, .267, .294), .108)
    clay.ball(chest+[0, 0, .162], (.21, .252, .314), .11)
    clay.ball((0, .851, -.084), (.238, .252, .536), .16)
    clay.cone((0, .95, .27), (0, 1.34, .571), .181, .103, .115)
    clay.ball((0, 1.326, .60), (.125, .134, .144), .055)
    clay.cone((0, 1.33, .645), (0, 1.074, .84), .115, .077, .059)
    clay.ball((0, 1.067, .848), (.096, .076, .093), .042)
    for side in (-1, 1):
        clay.line([(side*.047, 1.416, .565), (side*.093, 1.584, .55),
                   (side*.134, 1.702, .54)], [.022, .042, .011], .018)
    for a in (7, 15, 22, 26):
        leg = joints[a:a+4]*[1.68, 1.98, 1.7]
        hind = a >= 22
        leg[:, 1] = [.85, .58, .32, .112]
        base = leg[0, 2]+(.035 if not hind else -.032)
        leg[:, 2] = base+np.array([0, .088, -.09, -.061] if hind else [0, -.018, .019, 0])
        leg[:, 2] += np.sign(leg[0, 0])*np.array([0, .008, .031, .048])
        toe = leg[-1]+[0, -.077, .041]
        clay.line([*leg, toe], [.153 if hind else .117, .081, .043, .032, .049], .047)
        clay.ball(toe, (.053, .045, .076), .014)
    v, faces = clay.mesh(.034)
    normal = clay.N
    x, y, z = v.T
    shade = np.clip(.76+.24*normal[:, 1]+.05*np.sin(y*395+z*90), .62, 1.1)
    fur = np.full_like(v, [171, 155, 135])
    fur[(z>.766) & (y<1.2)] = [230, 213, 181]
    fur[(np.abs(x)<.104) & (y>1.5)] = [84, 65, 55]
    fur[y<.091] = [65, 53, 44]
    fur[(y>.09) & (y<.25)] *= 1.18
    v[:, 1] -= v[:, 1].min()
    stream.write(struct.pack('<II', len(v), faces.size))
    stream.write(np.column_stack((434*v, normal, fur*shade[:, None])).astype('<f4').tobytes())
    stream.write(faces.astype('<u4').tobytes())
    print('Donkey', len(v), len(faces), 'triangles')


def newspaper(art):
    # The station photograph in the town's historical exhibition.
    page = Image.new('RGBA', (512, 512), '#eee9d7')
    ink = '#292422'
    draw = ImageDraw.Draw(page)
    def type_(x, y, text, size):
        draw.text((x, y), text, fill=ink, font=ImageFont.load_default(size=size))
    type_(16, 5, 'KINGSMERE POST', 50)
    draw.rectangle((14, 62, 490, 67), ink)
    type_(16, 72, "THE DAY THE TRAIN CAME", 32)
    type_(18, 115, "Rare picture found behind the booking hall", 17)
    with Image.open(art.parents[1]/'job_prints'/'print1908.png') as photograph:
        page.paste(photograph.convert('RGB').resize((316, 245), Image.Resampling.LANCZOS), (18, 144))
    type_(345, 149, 'ON THE PIER', 18)
    type_(19, 391, 'A LOOK BACK', 18)
    for col in range(3):
        for i in range(33 if col==2 else 8):
            x, y = 18+col*163, (179 if col==2 else 418)+i*9
            for word in range(5 if i%6 else 3):
                start=x+word*30
                draw.rectangle((start,y,start+14+(col*23+i*17+word*5)%14,y+3), '#736958')
    return page


def cloth(old, new):
    # Shared stock beside the work trees, also when all steps run from lead.
    art = Path(__file__).resolve().parents[3] / 'job_b_mats' / 'art'
    new.mkdir(parents=True, exist_ok=True)
    out = new / 'beach.cloth'
    with tempfile.NamedTemporaryFile(dir=new, delete=False) as stream:
        tmp = Path(stream.name)
        for name in SWATCHES:
            with Image.open(art / (name + '.png')) as im:
                tile = im.convert('RGBA')
                if name.startswith('towel'):
                    tile = tile.transpose(Image.Transpose.ROTATE_90)
                stream.write(tile.resize((512, 512), Image.Resampling.LANCZOS).tobytes())
        stream.write(newspaper(art).tobytes())
        pony(old, stream)
    os.replace(tmp, out)
    print(len(SWATCHES), 'cloths', out.stat().st_size, 'bytes')


if __name__ == '__main__':
    cloth(*map(Path, sys.argv[1:3]))
