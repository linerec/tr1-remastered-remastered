"""The coast's sound: surf on the beach and on the rocks, wind over the headland, geese overhead, gulls at the cliffs.

TR1R plays every sound from 1\\SFX\\MAIN.SFX (tomb1_orig Sound_Effect 0x180088480): a 256 x int16 header maps a sound
id to its first RIFF (the variants follow it), and the level's sound map / details give the volume, the chance, the
mode and the number of variants. The range is 10 sectors and the volume falls off with the square of the distance.
Mode (flags & 3): 0 = wait, 1 = restart, 2 = looped (one channel per sound, as loud as its nearest source).
The chance is per call: a source calls its sound every frame (30 a second), so 30 * chance / 32768 a second.

Ids 220..225 are free in every TR1 level (MAIN.SFX's header is -1 from 178 on), so appending RIFFs and filling
those header slots changes nothing for the other levels.
"""
import os
import struct
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
CLIPS = os.path.join(HERE, 'out', 'snd', 'clips')
S = 1024
SL = 5120                     # the sea's surface

# id: (clips, volume, chance, mode, flags)   flags 0x2000 = random pitch, 0x4000 = random volume
# Measured in game: a source calls its sound about 30 times a second, so a chance c fires about every
# 32768 / (30 * (c + 1)) s per source in range (c 8: ~2 min, c 30: ~35 s); wait mode keeps one clip at a time.
SOUNDS = {
    220: (['surf_beach'], 29000, 0, 2, 0),         # the cove's surf, close
    221: (['surf_rocks'], 30000, 0, 2, 0),         # breakers at the cliff feet
    222: (['wind'], 26000, 0, 2, 0),               # wind over the downs and the headland
    223: (['geese_a', 'geese_b'], 30000, 6, 0, 0x2000),
    224: (['gull_a', 'gull_b', 'gull_c'], 26000, 30, 0, 0x6000),
    225: (['surf_far'], 22000, 0, 2, 0),           # the sea's low roar heard from the crest and the downs
}


def sources():
    """(x, y, z, id): x, z in sectors, y in world units. Every sound reaches 10 sectors and fades with the
    square of the distance; a looped sound plays once, as loud as its nearest source."""
    out = []
    for z in (81.8, 84.5, 87.4, 90.4):                 # the surf on the cove's beach, at the waterline
        out.append((167.6, SL - 200, z, 220))
    for x, z in ((172.4, 67.5), (172.4, 72.5), (172.4, 77.5), (170.2, 80.6),   # breakers below the headland at
                 (175.5, 90.5), (177.0, 95.0), (176.5, 62.0)):                 # half the cliff's height, so the
        out.append((x, 1000, z, 221))                                         # clifftop hears them too
    for x, y, z in ((144.0, -2000, 84.5), (147.0, -1500, 85.0), (147.5, -2600, 74.0), (155.0, -2600, 72.0), (157.0, 0, 85.5),
                    (163.0, -2600, 73.0), (152.0, -1800, 92.0)):
        out.append((x, y, z, 225))                     # the distant roar: from the lane's end it rises to the crest
    for x, y, z in ((144.0, -4400, 74.5), (154.0, -4600, 71.5), (164.0, -4600, 73.0), (169.5, -4200, 77.0),
                    (143.5, -3600, 86.0), (152.0, -3200, 92.5), (162.0, -2000, 92.0)):
        out.append((x, y, z, 222))                     # wind over the downs, the headland and the north ridge
    for x, y, z in ((158.0, -20800, 47.0), (164.5, -16800, 45.0), (159.0, -21400, 37.5), (152.0, -11500, 55.0),
                    (161.0, -12500, 52.5)):
        out.append((x, y, z, 222))                     # wind on the mountain track and the gateway's forecourt
    for x, y, z in ((146.0, -7000, 80.0), (158.0, -7000, 75.0), (166.0, -7000, 76.0), (157.0, -1500, 86.0)):
        out.append((x, y, z, 223))                     # geese passing high over the downs, the headland, the cove
    for x, y, z in ((171.0, -2000, 70.0), (171.5, -2400, 76.5), (175.4, -200, 71.6), (168.5, 1500, 89.0),
                    (169.0, 1000, 80.5), (177.6, -1200, 91.8), (157.0, -6000, 73.0), (158.0, -1000, 84.0)):
        out.append((x, y, z, 224))                     # gulls off the headland's edge, on the stacks, in the cove
    return [(int(x * S), int(y), int(z * S), i) for x, y, z, i in out]


def _riff(name):
    p = os.path.join(CLIPS, name + '.wav')
    with wave.open(p) as w:
        assert (w.getnchannels(), w.getframerate(), w.getsampwidth()) == (1, 44100, 2), p
        pcm = w.readframes(w.getnframes())
    fmt = struct.pack('<HHIIHH', 1, 1, 44100, 88200, 2, 16)
    body = b'WAVE' + b'fmt ' + struct.pack('<I', len(fmt)) + fmt + b'data' + struct.pack('<I', len(pcm)) + pcm
    return b'RIFF' + struct.pack('<I', len(body)) + body


def write_sfx(base_path, out_path, say=print):
    """MAIN.SFX with the coast's clips appended and header slots 220..224 pointing at them"""
    data = open(base_path, 'rb').read()
    hdr = list(struct.unpack_from('<256h', data, 0))
    n, i = 0, 512
    while i < len(data):
        assert data[i:i + 4] == b'RIFF', i
        i += struct.unpack_from('<I', data, i + 4)[0] + 8
        n += 1
    for sid in SOUNDS:
        assert hdr[sid] == -1, f'MAIN.SFX header {sid} is {hdr[sid]}: not the original file'
    extra = []
    for sid, (clips, *_r) in sorted(SOUNDS.items()):
        hdr[sid] = n + len(extra)
        extra += [_riff(c) for c in clips]
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    open(out_path, 'wb').write(struct.pack('<256h', *hdr) + data[512:] + b''.join(extra))
    say(f'MAIN.SFX: {n} + {len(extra)} sounds, {os.path.getsize(out_path) >> 20} MiB')


def apply(L, say=print):
    """sound map entries, details and sources for the coast in the level"""
    sm = list(struct.unpack('<256h', L.soundmap))
    nd, det = L.sounddetails
    det = bytearray(det)
    # BANG. One variant, full volume, always restart.
    for sid in (8, 44, 43, 45):
        if sm[sid] < 0:
            sm[sid] = nd
            det += struct.pack('<hhhH', 0, 32767, 0, 5)
            nd += 1
    for sid, (clips, vol, chance, mode, flags) in sorted(SOUNDS.items()):
        assert sm[sid] == -1, sid
        sm[sid] = nd
        det += struct.pack('<hhhH', 0, vol, chance, mode | (len(clips) << 2) | flags)
        nd += 1
    L.soundmap = struct.pack('<256h', *sm)
    L.sounddetails = (nd, bytes(det))
    ns, src = L.soundsrc
    src = bytearray(src)
    for x, y, z, sid in sources():
        src += struct.pack('<iiiHH', x, y, z, sid, 192)       # 192: in both flip states
        ns += 1
    L.soundsrc = (ns, bytes(src))
    say(f'coast sound: ids {sorted(SOUNDS)}, {ns} sound sources')
