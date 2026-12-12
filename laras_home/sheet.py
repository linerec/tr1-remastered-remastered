import sys, os
from PIL import Image
d = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'gt', 'rock', 'shots')
names, out = sys.argv[1:-1], sys.argv[-1]
W, H = 789, 472
cols = 2; rows = (len(names) + 1) // 2
o = Image.new('RGB', (W * cols, H * rows))
for i, n in enumerate(names):
    o.paste(Image.open(os.path.join(d, n + '.png')).convert('RGB').resize((W, H)), ((i % 2) * W, (i // 2) * H))
o.save(os.path.join(d, out + '.png'))
