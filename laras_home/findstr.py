import struct, sys
p = r'C:/Program Files (x86)/Steam/steamapps/common/Tomb Raider I-III Remastered/1/tomb1_orig.dll'
b = open(p,'rb').read()
pe = struct.unpack_from('<I', b, 0x3c)[0]
nsec = struct.unpack_from('<H', b, pe+6)[0]
opt = pe+24; sz = struct.unpack_from('<H', b, pe+20)[0]
secs=[]
for i in range(nsec):
    s = pe+24+sz+40*i
    name=b[s:s+8].rstrip(b'\0'); vs,va,rs,ra = struct.unpack_from('<IIII', b, s+8)
    secs.append((name,va,vs,ra,rs))
def rva(off):
    for n,va,vs,ra,rs in secs:
        if ra<=off<ra+rs: return va+off-ra
for pat in sys.argv[1:]:
    pb = pat.encode() if not pat.startswith('hex:') else bytes.fromhex(pat[4:])
    i=-1
    while True:
        i=b.find(pb,i+1)
        if i<0: break
        r=rva(i); print(pat, hex(i), 'rva', hex(r) if r else None, b[max(0,i-16):i+24])
