import sys, os, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from PIL import Image
T = read_trg(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build', 'GYM.TRG'), False)
G = r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered\1\TEX'
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', 'texpeek')
lays = [int(a) for a in sys.argv[1:]]
ims = []
for l in lays:
    i = T['ids'][l]
    png = os.path.join(out, f'{i}.png')
    if not os.path.exists(png):
        subprocess.run([(os.environ.get('TEXCONV') or os.path.expanduser(r'~\tools\texconv\texconv.exe')), '-nologo', '-y', '-ft', 'png', '-f', 'R8G8B8A8_UNORM', '-m', '1', '-o', out, os.path.join(G, f'{i}.DDS')], capture_output=True)
    print(l, i)
    ims.append(Image.open(png).convert('RGB').resize((160, 160)))
o = Image.new('RGB', (160 * len(ims), 160))
for k, im in enumerate(ims): o.paste(im, (160 * k, 0))
o.save(os.path.join(out, 'lays.png'))
