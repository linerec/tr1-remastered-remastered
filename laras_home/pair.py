"""Side-by-side before/after: python pair.py before.png after.png out.png [width of each half] [label_a] [label_b]."""
import sys

from PIL import Image, ImageDraw, ImageFont

a, b, out = sys.argv[1:4]
w = int(sys.argv[4]) if len(sys.argv) > 4 else 960
la = sys.argv[5] if len(sys.argv) > 5 else 'before'
lb = sys.argv[6] if len(sys.argv) > 6 else 'after'
ims = []
for p in (a, b):
    im = Image.open(p).convert('RGB')
    ims.append(im.resize((w, round(im.height * w / im.width)), Image.LANCZOS))
h = max(i.height for i in ims)
sheet = Image.new('RGB', (2 * w + 8, h), (20, 20, 20))
sheet.paste(ims[0], (0, 0))
sheet.paste(ims[1], (w + 8, 0))
d = ImageDraw.Draw(sheet)
try:
    font = ImageFont.truetype('C:/Windows/Fonts/malgunbd.ttf', 36)
except OSError:
    font = ImageFont.load_default()
for x, t in ((12, la), (w + 20, lb)):
    d.rectangle((x - 6, 8, x + 12 + d.textlength(t, font=font), 56), fill=(0, 0, 0))
    d.text((x, 10), t, fill=(255, 220, 120), font=font)
sheet.save(out, quality=88)
print('ok', out, sheet.size)
