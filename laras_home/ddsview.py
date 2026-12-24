import sys, os
from PIL import Image
tex = r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered\1\TEX'
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out')
ims = []
for i in sys.argv[1:]:
    p = os.path.join(tex, f'{i}.DDS')
    try:
        im = Image.open(p).convert('RGB').resize((256, 256))
    except Exception as e:
        print(i, 'fail', e); im = Image.new('RGB', (256, 256), (255, 0, 255))
    ims.append(im)
o = Image.new('RGB', (256 * len(ims), 256))
for k, im in enumerate(ims): o.paste(im, (k * 256, 0))
o.save(os.path.join(out, 'ddsview.png')); print('ok')
