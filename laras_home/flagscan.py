import re, struct, sys
p = r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered\1\tomb1_orig.dll'
b = open(p, 'rb').read()
# PE sections for file offset -> RVA
pe = struct.unpack_from('<I', b, 0x3c)[0]
ns = struct.unpack_from('<H', b, pe + 6)[0]; osz = struct.unpack_from('<H', b, pe + 20)[0]
secs = []
for i in range(ns):
    o = pe + 24 + osz + i * 40
    name = b[o:o+8].rstrip(b'\0'); vs, va, rs, ra = struct.unpack_from('<IIII', b, o + 8)
    secs.append((name, va, ra, rs))
def rva(fo):
    for n, va, ra, rs in secs:
        if ra <= fo < ra + rs: return va + fo - ra
pats = {
 'test byte [r+0x67],1': rb'\xf6[\x40-\x47]\x67\x01',
 'test word [r+0x66],0x100': rb'\x66\xf7[\x40-\x47]\x66\x00\x01',
 'test byte [r+0x66],8': rb'\xf6[\x40-\x47]\x66\x08',
 'test byte [r+0x66],1': rb'\xf6[\x40-\x47]\x66\x01',
 'bt/and word +0x66': rb'\x0f\xb7[\x40-\x7f]\x66',
}
for k, pat in pats.items():
    hits = [hex(0x180000000 + rva(m.start())) for m in re.finditer(pat, b)]
    print(k, len(hits), hits[:20])
