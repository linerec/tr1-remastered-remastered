"""Offline test. Arguments JOB CITY.SND [other source or rules files / directories]."""
import csv
import math
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'laras_home'/'city'))
import deep_sounds as synth
from deep_sounds import k


def groups(path):
    with open(path, 'rb') as f:
        magic, ng, nc = struct.unpack('<8sII', f.read(16))
        assert magic == b'TRCSND01' and ng <= 4096 and nc <= 65535
        f.seek(32)
        return np.fromfile(f, k.GROUP, ng), np.fromfile(f, k.CLIP, nc)


def scan(job, known, extra):
    used = defaultdict(set)
    paths = [ROOT/'src', ROOT/'laras_home'/'city', *extra]
    for folder in paths:
        for p in ([folder] if folder.is_file() else folder.rglob('*')):
            if folder.name == 'src' and folder.parent.name == 'w_st_beasts' and not p.name.startswith('beasts'):
                continue
            if p.suffix not in ('.h', '.inl', '.cpp', '.rules'):
                continue
            for i, line in enumerate(p.read_text('utf-8', errors='replace').splitlines(), 1):
                def note(name):
                    if name.startswith('kd_pa_'):
                        name = 'kd_horn_'+name[6:]
                    used[name].add(f'{p.parent.parent.name}/{p.name}:{i}')

                if p.suffix == '.rules':
                    for name in re.findall(r'\bsound\s+(\w+)', line.partition('#')[0]):
                        note(name)
                    continue
                line = line.partition('//')[0]
                if 'filmshoot::cue(' in line:
                    continue  # command tags in an edit decision list
                if p.name == 'city_ears.cpp' and 'const char* clip=' in line:
                    for name in re.findall(r'"(car_\w+)"', line):
                        note(name)
                if p.name == 'city_sound.cpp' and 'X(' in line:
                    for name in re.findall(r'\bX\((\w+)\)', line):
                        if len(name) > 1:
                            note(name)
                for name in re.findall(r'"((?:ud|bt)_\w+)"', line):
                    if not re.fullmatch(r'bt_(?:rat|coat|inspector|brolly|fish)_\d+', name):
                        note(name)
                if p.name in ('city_deep_sound.cpp', 'city_closed_sound.cpp'):
                    for name in re.findall(r'"((?:kc|kd|df)_\w+)"', line):
                        if name != 'df_busker':
                            note(name)
                if p.name == 'city_deep_folk.cpp' and re.search(r',\s*\d+,\s*"\w+"\s*\}', line):
                    note(re.findall(r'"(\w+)"', line)[-1])
                if p.name == 'city_closed.cpp':
                    for name in re.findall(r'\{[A-Z]\w*,"kc_\w+","kc_\w+","(kc_\w+)"\}', line):
                        note(name)
                    for name in re.findall(r'\bset\([^,]+,"(kc_\w+)"', line):
                        note(name)
                if p.name == 'city_rooms_deep.cpp' and line.strip().startswith('{"kd_'):
                    for name in re.findall(r'"(\w+)"', line)[1:]:
                        note(name)
                for match in re.finditer(r'(?:(?:citysound::play|\.sound|\.cue|cue62|\bcue|\bevent)\s*\(|\bnoise\s*=(?!=))\s*([^;)]*)', line):
                    if match.group().startswith('event') and 'beast' not in p.name:
                        continue
                    for name in re.findall(r'"(\w+)"', match[1].split(',')[0]):
                        note(name)

    missing = sorted(set(used)-known)
    with open(job/'cues.txt', 'w', encoding='utf-8', newline='\n') as f:
        print('Missing literal cues in supplied banks, including optional surface packs', file=f)
        for n in missing:
            print(n, *sorted(used[n]), file=f)
        print('\nResolved', file=f)
        for n in sorted(set(used) & known):
            print(n, *sorted(used[n]), file=f)
    print(len(used), 'literal cues. Missing', *missing)
    assert not [n for n in missing if n.startswith(('bt_', 'ud_', 'kc_'))]


def spec(x, sr, w=346, h=113):
    # Uniform time and log frequency. Average power within the displayed bin.
    n = 2048
    at = np.linspace(0, len(x)-n, w*3).astype(int)
    z = np.fft.rfft(x[at[:, None]+np.arange(n)]*np.hanning(n))
    power = np.square(abs(z)).reshape(w, 3, -1).mean(1)
    f = np.geomspace(7900, 32, h)
    v = 10*np.log10(1.e-12+power[:, np.rint(f*n/sr).astype(int)]).T
    scale = np.clip((v-v.max()+65)/65, 0, 1)
    palette = np.array([[10, 20, 35], [18, 54, 81], [37, 128, 147], [143, 201, 182], [255, 215, 119], [255, 252, 231]])
    return Image.fromarray(np.stack([np.interp(scale*5, np.arange(6), a) for a in palette.T], 2).astype('uint8'))


def chart(out, title, cells):
    paper = Image.new('RGB', (1164, 88+197*math.ceil(len(cells)/3)), '#101d2a')
    d = ImageDraw.Draw(paper)
    def font(n):
        try:
            return ImageFont.truetype('consola.ttf', n)
        except OSError:
            return ImageFont.load_default()
    d.text((24, 14), title, fill='#f8da91', font=font(23))
    d.text((24, 46), '32 Hz to 7.9 kHz upwards   /   time across   /   65 dB per panel   /   RMS and crest in dB', font=font(15))
    for i, (name, caption, x, sr) in enumerate(cells):
        a, b = 24+i%3*382, 83+i//3*197
        rms = 10*np.log10((x*x).mean()+1e-16)
        crest = 20*np.log10(abs(x).max()+1e-12)-rms
        d.text((a, b), name, fill='#faf7e8', font=font(17))
        paper.paste(spec(x, sr), (a, b+26))
        d.text((a, b+143), caption, fill='#98cfcd', font=font(14))
        d.text((a, b+162), f'{len(x)/sr:.2f}s   RMS {rms:.1f}   crest {crest:.1f}', fill='#d5b875', font=font(13))
    paper.save(out)


def main(job, city, *extra):
    path = job/'data'/'deep.snd'
    groups_, clips = groups(path)
    rows = synth.table()
    assert [g['name'].decode() for g in groups_] == list(rows)
    decoded = sum(int(c['frames']+5)*2 for c in clips)
    assert decoded < 60000000
    selected = {}
    seams, levels, crests, peaks = [], [], [], {}
    with open(job/'clips.csv', 'w', newline='') as f, open(path, 'rb') as data:
        w = csv.writer(f, lineterminator='\n')
        w.writerow('name take seconds Hz RMS_dBFS K_dBFS peak_dBFS crest_dB seam dominant_Hz'.split())
        for g in groups_:
            name = g['name'].decode()
            body, db, reach, hz, seconds = rows[name]
            loop = body in synth.BEDS
            assert g['count'] >= (1 if loop else 3)
            assert bool(g['flags'] & k.LOOP) == loop
            assert abs(float(g['level'])-k.db(db)) < 1e-5 and g['reach'] == reach
            seen = set()
            for i in range(int(g['count'])):
                c = clips[int(g['first'])+i]
                sr, n = int(c['rate']), int(c['frames'])
                assert c['coding'] == 0 and c['bytes'] == n*2 and int(c['at'])+2*n <= path.stat().st_size
                data.seek(int(c['at']))
                raw = data.read(2*n)
                assert raw not in seen
                seen.add(raw)
                x = np.frombuffer(raw, '<i2').astype(float)*c['gain']/32768
                if i == 0:
                    selected[name] = (x, sr)
                seam = k.seam(x)
                if loop:
                    seams.append(seam)
                    assert seam < 1, (name, seam)
                else:
                    assert x[0] == x[-1] == 0
                rms = 10*np.log10((x*x).mean())
                peak = 20*np.log10(abs(x).max())
                loud = k.loudness(x, sr, loop)
                levels.append(loud)
                crests.append(peak-rms)
                assert abs(loud-k.TARGET) < .02, (name, loud)
                dominant = np.argmax(abs(np.fft.rfft(x)))*sr/n
                if loop:
                    peaks[name] = dominant
                w.writerow([name, i, round(n/sr, 4), sr, *[round(q, 4) for q in
                            (rms, loud, peak, peak-rms, seam if loop else 0, dominant)]])
    print(len(groups_), 'groups', len(clips), 'clips', decoded, 'bytes PCM',
          round(sum(float(c['frames'])/c['rate'] for c in clips), 2), 'seconds')
    print('K', min(levels), max(levels), 'crest', min(crests), max(crests), 'worst seam', max(seams))
    pairs = dict.fromkeys(re.findall(r'\{"(ud_\w+)","(ud_\w+)",(?=\{|[.\d])',
            ''.join((ROOT/'src'/p).read_text() for p in ('city_closed_sound.cpp','city_deep_sound.cpp'))))
    with open(job/'registers.txt', 'w', newline='\n') as f:
        for a, b in pairs:
            octaves = abs(math.log2(peaks[a]/peaks[b]))
            print(a, round(peaks[a]), b, round(peaks[b]), round(octaves, 2), 'octaves', file=f)
            assert octaves > 1
    assert len(pairs) == 24
    for key, title, notes in [
        ('works', '01    /    From the hand to the floor below', {
         'ud_valve':'Tight first turns, then a free spindle', 'ud_knife':'Blade, contact bounce and short arc',
         'ud_slot':'Brass drops between two guides', 'ud_five':'Five separate pins release',
         'ud_gate':'Rollers lift the grille to its stop', 'ud_crane':'Slack links come taut',
         'ud_crunch':'Fine fractures before the lip goes', 'ud_plate':'Torn plate, fall, then two rebounds',
         'ud_shards':'Heel displaces small glass fragments'}),
        ('close', '02    /    Just beyond the lamp', {
         'bt_sleeve':'Wet wool brushes, then drains', 'bt_button':'A brass button loses bounce height',
         'bt_clap':'Cloth stretches over eight ribs', 'bt_stride':'Floor travels before the boot lands',
         'bt_plate':'Punch shears an iron skin', 'bt_sit':'Air pressed out of the folded coats',
         'bt_wave':'Displaced water over a long back', 'ud_rats':'Scattered pairs of small paws',
         'ud_heart':'Two impulses within each heartbeat'}),
        ('space', '03    /    What carries through the room', {
         'ud_feed':'Loaded winding at twice mains frequency', 'ud_kiln':'Small bursts behind the pillars',
         'ud_fall':'Spray and entrained air at the foot', 'ud_well':'Returns across a 22 metre well',
         'ud_sea':'Slow pressure behind the glass', 'ud_wood':'Wood tread and follower on the cam',
         'ud_dock':'Gusts down a broad stone shaft', 'ud_joint':'Two axles cross the same rail joint',
         'air_brake':'Friction fades into exhaust air'})]:
        chart(job/(key+'.png'), title, [(n, desc, *selected[n]) for n, desc in notes.items()])
    scan(job, set(rows) | {g['name'].decode() for g in groups(city)[0]}, extra)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
