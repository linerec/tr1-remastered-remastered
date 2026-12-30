"""Refit named groups without recompiling a city. See fit_sound.py for inputs."""
import os
import struct
import zlib
from functools import lru_cache
from pathlib import Path

import numpy as np
from scipy import fft, ndimage, signal
from scipy.io import wavfile

import sound_kit as k

SR = 16000
HOME = Path(__file__).resolve().parents[1]
LIB = Path(os.environ.get('ONECITY', 'build/onecity'))
OWN = int.from_bytes(b'own\0', 'little')   # reserved group word, applies to every variant
FITTED = int.from_bytes(b'q26\0', 'little')


def unit(x):
    return x/(x.std()+1.e-10)


def band(x, lo, hi):
    return signal.sosfilt(signal.butter(3, (lo, hi), 'bandpass', fs=SR, output='sos'), x)


def trim(x, attack=.008, release=.04):
    x = x.copy()
    a, b = min(len(x)//2, round(SR*attack)), min(len(x)//2, round(SR*release))
    x[:a] *= np.linspace(0, 1, a)**2
    x[-b:] *= np.linspace(1, 0, b)**2
    return x


def join(x, rate):
    # Equal power overlap across the boundary, then a quiet crossing for the decoder.
    n = min(len(x)//6, int(.073*rate))
    a = np.linspace(0, np.pi/2, n)
    y = np.r_[x[n:-n], x[-n:]*np.cos(a)+x[:n]*np.sin(a)]
    y -= y.mean()
    return np.roll(y, -int(np.argmin(abs(y[:-1])+abs(y[1:])))-1)


def scatter(x, rate, r, width):
    # Keep transient positions and broad formants. Redistribute narrow lines
    # locally in frequency with independent phases on overlapping windows.
    n = 2*round(.076*rate)
    _, _, z = signal.stft(x, rate, nperseg=n, noverlap=3*n//4)
    power = abs(z)**2
    avg = ndimage.gaussian_filter1d(power, width, axis=0)
    diffuse = np.sqrt(avg)*np.exp(2j*np.pi*r.random(z.shape))
    gain = np.minimum(1., np.sqrt(1.65*avg/(power+1.e-20)))
    z = z*gain + diffuse*np.sqrt(np.maximum(0, 1-gain**2)+.09)
    return signal.istft(z, rate, nperseg=n, noverlap=3*n//4)[1][:len(x)]


class Stock:
    """Read the local sound list, then pick its takes from the installed file."""
    def __init__(self):
        import sys
        sys.path.insert(0, str(HOME/'assetlib'))
        from readers import read_level
        root = Path(os.getenv('TR123_GAME') or 'C:/Program Files (x86)/Steam/steamapps/common/Tomb Raider I-III Remastered')/'3'
        level = read_level(root/'DATA/SEWER.TR2')
        self.blob = (root/'SFX/MAIN.SFX').read_bytes()
        self.offsets = []
        at = 740
        while at < len(self.blob):
            at = self.blob.find(b'RIFF', at)
            if at < 0:
                break
            self.offsets.append(at)
            at += 8+struct.unpack_from('<I', self.blob, at+4)[0]
        ids = np.frombuffer(level.sampleidx[1], '<u4')
        self.takes = {}
        for slot, i in enumerate(np.frombuffer(level.soundmap, '<i2')):
            if i >= 0:
                first, flags = struct.unpack_from('<H4xH', level.sounddetails[1], 8*int(i))
                self.takes[slot] = ids[first:first+((flags >> 2) & 15)]
        for slot, index in [(148,149), (295,317), (296,318), (298,320), (332,370)]:
            if self.takes[slot][0] != index:
                raise ValueError('different installed sound list')

    @lru_cache(None)
    def read(self, source):
        if isinstance(source, int):
            at = self.offsets[self.takes[source][0]]
            fmt, channels, rate, _, _, bits = struct.unpack_from('<HHIIHH', self.blob, at+20)
            if (fmt, channels, bits) != (1, 1, 16) or self.blob[at+36:at+40] != b'data':
                raise ValueError('expected mono PCM')
            n = struct.unpack_from('<I', self.blob, at+40)[0]//2
            x = np.frombuffer(self.blob, '<i2', n, at+44)
        else:
            folder = 'w2/sound/town_voices' if source.startswith('murmur_') else 'films/sound/sounds'
            rate, x = wavfile.read(LIB/folder/(source+'.wav'))
            if x.ndim > 1:
                x = x.mean(1)
        x = signal.resample_poly(x.astype(float), SR, rate)
        return unit(x-x.mean())


def bank(path):
    raw = path.read_bytes()
    assert raw[:8] == b'TRCSND01'
    ng, nc = struct.unpack_from('<II', raw, 8)
    groups = np.frombuffer(raw, k.GROUP, ng, 32)
    clips = np.frombuffer(raw, k.CLIP, nc, 32+56*ng)
    return {g['name'].decode(): (g.copy(), [(q.copy(), raw[int(q['at']):int(q['at'])+int(q['bytes'])])
                                          for q in clips[int(g['first']):int(g['first']+g['count'])]]) for g in groups}


def encode(x, rate, cycles=0, ima=False):
    peak = abs(x).max()
    assert peak > 1.e-8 and np.isfinite(peak)
    q = np.rint(x*(31000/peak)).astype(np.int64)
    data = k.ima(q, k.STEP, k.TURN).tobytes() if ima else q.astype('<i2').tobytes()
    row = np.array((rate, len(x), int(ima), len(data), 0, peak/31000*32768, cycles), dtype=k.CLIP)
    return row, data


def save(file, groups):
    ng = len(groups)
    nc = sum(len(rows) for g, rows in groups.values())
    head = struct.pack('<8s6I', b'TRCSND01', ng, nc, 0, 0, 0, 0)
    at = 32+56*ng+32*nc
    table, clips, audio = [], [], []
    decoded = 0
    for g, rows in groups.values():
        g['first'], g['count'] = len(clips), len(rows)
        table.append(g.tobytes())
        for row, data in rows:
            row['at'] = at
            clips.append(row.tobytes())
            at += len(data)
            decoded += 2*(int(row['frames'])+5)
            audio.append(data)
    limit = 60000000 if file.name == 'deep.snd' else 256 << 20
    assert max(decoded, at) <= limit
    file.parent.mkdir(parents=True, exist_ok=True)
    # Never truncate another folder's hard link.
    if file.exists() and file.stat().st_nlink > 1:
        raise ValueError('linked destination')
    with file.open('wb') as f:
        f.write(head)
        f.writelines(table+clips+audio)
    print(file.name, ng, 'groups', nc, 'clips', at, 'bytes', decoded, 'decoded')


def soften(x, rate, r, pulses):
    # A short-window cut alone leaves the mains line sitting above the
    # neighbouring bins. Compare against a second, longer window. Diffuse
    # just the excess across the surrounding band and, for pulse trains,
    # neighbouring instants. Retain the phase of the quieter detail.
    hop = min(len(x)//8, round(rate*.04))
    n = 8*hop
    _, _, z = signal.stft(x, rate, nperseg=n, noverlap=n-hop)
    power = abs(z)**2
    wide = ndimage.gaussian_filter1d(power, 19, axis=0)
    mask = np.minimum(1., np.sqrt(.63*wide/(power+1.e-24)))
    if pulses:
        mask *= .53
    tail = power*(1-mask**2)
    if pulses:
        tail = ndimage.gaussian_filter1d(tail, 3, axis=1)
    diffuse = ndimage.gaussian_filter1d(tail, 16, axis=0)
    z = mask*z+np.sqrt(diffuse)*np.exp(2j*np.pi*r.random(z.shape))
    y = signal.istft(z, rate, nperseg=n, noverlap=n-hop)[1][:len(x)]
    return signal.sosfilt(signal.butter(2, 42, 'highpass', fs=rate, output='sos'), y)


def town(old, new):
    groups = bank(old/'city.snd')
    for name, (g, rows) in groups.items():
        if name not in TONES | BURSTS | JOINS | RESIDUAL or g['pad'] == FITTED:
            continue
        r = np.random.default_rng(zlib.crc32(name.encode()))
        for i, (q, raw) in enumerate(rows):
            rate = int(q['rate'])
            x = (k.unima(np.frombuffer(raw, 'u1'), int(q['frames']), k.STEP, k.TURN)
                 if q['coding'] else np.frombuffer(raw, '<i2')).astype(float)*q['gain']/32768
            rms = x.std()
            if name in TONES:
                x = scatter(x, rate, r, 7)
            if name in BURSTS:
                # Reduce the crest of a repeated stroke and fan out its attack.
                dry = x.copy()
                for j in range(9):
                    x += np.roll(dry, int(rate*r.uniform(.004, .145)))*r.uniform(.21, .44)
                env = ndimage.uniform_filter1d(x*x, rate//55, mode='wrap')
                x *= (x.std()**2/(env+.14*x.std()**2))**.36
            if name in RESIDUAL:
                x = soften(x, rate, r, name in PULSES)
            x *= rms/(x.std()+1.e-12)
            if name in RESIDUAL:
                x *= .82
            if name == 'train_idle':
                x *= .63
            # Rotate a quiet point to the start, taper a few ms through IMA's zero predictor.
            where = ndimage.uniform_filter1d(x*x, max(3,rate//66), mode='wrap').argmin()
            x = np.roll(x, -int(where))
            n = int(rate*.008)
            edge = np.sin(np.linspace(0, np.pi/2, n))**2
            x[:n] *= edge
            x[-n:] *= edge[::-1]
            rows[i] = encode(x, rate, int(q['cycles']), bool(q['coding']))
        g['pad'] = FITTED
    save(new/'city.snd', groups)

# Names from the original minute sweep. Never identify groups by their index.
TONES = set("""amb_concourse amb_toys arcade bed_kids bed_shops bed_works bees bell_burglar brook d_hymn
fan_chip hum_mains kc_hum kc_walk kd_iron kd_motors kd_vent milk_float organ plane pn_hum pub_in pub_in_r
roll_steel rookery room_arcade scrape_steel tv_in winch wires""".split())
BURSTS = set("""cat_purr crickets eng_bike eng_bus eng_diesel flag fry_sizzle generator kc_pass kc_tick kd_iron
kd_joints kd_stairs kd_tiles lark milker projector rain_canvas room_fire ship_hum tractor train_idle tt_run0 tt_run1""".split())
JOINS = set("""bed_market_r bed_shops_r pub_in_r room_talk_r room_arcade bed_wash bed_market bed_homes
bed_lanes bed_port bed_kids fan_chip organ plant ship_hum winch train_idle rain_canvas gutter roll_plastic
brook tractor milker room_talk room_hum amb_station amb_concourse amb_bakery amb_radio""".split())
PULSES = set("""cat_purr eng_bus eng_diesel generator gutter kc_tick kc_walk room_fire ship_hum
tractor train_idle""".split())
RESIDUAL = PULSES | set("""amb_toys bed_market bees bell_burglar d_hymn hum_mains kc_hum kd_iron
kd_motors kd_vent milk_float milker organ plane pn_hum room_arcade room_talk_r tv_in winch""".split())


# Columns are two different microphones/materials, bottom, top and playback speed.
# Numbers are sound slots, not global sample numbers. No music tracks.
BEDS = {
    'ud_wheels': (295, 148, 44, 1200, 1.0),
    'ud_joint': (148, 'stone_grind', 295, 4200, .94),
    'ud_motor': ('crane_lift', 298, 74, 1100, 1.19),
    'ud_idle': ('office_night', 332, 90, 1850, .72),
    'ub_rail': (148, 295, 165, 2200, .78),
    'ub_rumble': (295, 'ship_engine_far', 37, 330, .81),
    'ub_wind': ('wind_rush', 332, 94, 4650, .87),
    'ud_rush': ('wind_rush', 'office_night', 80, 2500, 1.05),
    'kc_pass': (295, 148, 52, 2350, 1.05),
    'kd_iron': (148, 'anchor', 65, 1730, .66),
    'kd_stairs': ('crane', 298, 135, 2250, .87),
    'ud_slew': ('crane_lift', 298, 108, 1270, .95),
    'ud_load': ('anchor', 'rope_creak', 260, 3200, .82),
    'ud_rats': ('snake_slide', 'steps_gravel', 580, 5200, 1.34),
    'ud_crowd': ('steps_stone', 'steps_deck', 142, 2460, 1.),
    'ud_heart': ('hull_knock', 'ship_engine_far', 34, 152, .67),
    'ud_spindle': ('snake_slide', 'rain_glass', 860, 4300, 1.1),
}
for i, stop in enumerate('square high south sea ocean dock'.split()):
    BEDS['ud_'+stop] = ('office_night', 332, 63+i*8, 1350+i*105, .73+i*.069)
for i, name in enumerate('barriers news well glass wood mast'.split()):
    BEDS['ud_'+name] = (['crane', 'crane_lift', 'air_room', 'rain_glass', 'wheel_wood', 'rope_creak'][i],
                        'steps_stone', 190+i*31, 2000+i*220, .9+i*.044)
ROOMS = {
    'duct': ('office_night', 'ship_engine_far'), 'rotor': ('crane', 'ship_engine'),
    'motor': ('crane_lift', 'ship_engine'), 'wind': ('wind_rush', 'office_night'),
    'flex': ('rope_creak', 'cable_groan'), 'wash': ('hull_drips', 'rain_first'),
    'lung': ('ship_engine_far', 'wind_rush'), 'hiss': ('rain_glass', 'wind_rush'),
    'paper': ('snake_slide', 'cloth_soft'), 'embers': ('rain_first', 'ice_takes'),
    'drip': ('hull_drips', 'rain_glass'), 'bubbles': ('water_off', 'hull_drips')
}


def layer(x, n, speed, r):
    # Overlap non-synchronous lengths from the actual takes. No artificial room.
    out = np.zeros(n)
    at = 0
    while at < n:
        ratio = speed*r.uniform(.90, 1.08)
        size = min(int(SR*r.uniform(1.9, 5.3)), int((len(x)-2)/ratio))
        start = r.uniform(0, len(x)-size*ratio-1)
        z = np.interp(start+ratio*np.arange(size), np.arange(len(x)), x)
        fade = size//4
        ramp = np.sin(np.linspace(0, np.pi/2, fade))
        z[:fade] *= ramp
        z[-fade:] *= ramp[::-1]
        end = min(n, at+size)
        out[at:end] += z[:end-at]*r.uniform(.71, 1.)
        at += size-fade
    return out


def bed(stock, name, spec, seconds, r):
    one, two, lo, hi, pitch = spec
    n = round((seconds+1.1)*SR)
    def take(source, speed):
        y = layer(stock.read(source), n, speed, r)
        return unit(band(y, lo, hi))

    x = take(one, pitch)+.58*take(two, pitch*.913)
    if name == 'ud_crowd':
        # Already recorded by the town. Bury the words in many distant conversations.
        people = np.zeros(n)
        for i in range(1, 21):
            people += layer(stock.read('murmur_%02d'%i), n, r.uniform(.96, 1.035), r)
        x = unit(band(people, 139, 1780))+.22*unit(x)
    elif name == 'ud_heart':
        # A muffled double beat under water with a wandering interval.
        thump = stock.read(one)
        a = max(0, abs(thump).argmax()-400)
        x = unit(x)*.19
        at = 0
        while at+SR < n:
            for off, gain in [(0, 1), (.153, .49)]:
                y = trim(thump[a:a+3100], .006, .11)
                j = at+round(SR*off)
                x[j:j+len(y)] += gain*y
            at += int(SR*r.uniform(.72, .86))
        x = band(x, lo, hi)
    # Keep the floor present between transients without regularising the rhythm.
    x = scatter(x, SR, r, 6)
    floor = unit(band(layer(stock.read('wind_rush'), n, .81, r), lo, hi))
    x = unit(x)+(.15 if name in ('ud_wheels', 'ud_motor', 'ud_crowd') else .32)*floor
    env = ndimage.uniform_filter1d(x*x, 800)
    x /= (.15+env)**.34
    x = np.tanh(.36*x)
    if name in ('ud_blade', 'ud_lock'):
        x = soften(x, SR, r, False)
    return join(x[SR//2:-SR//2], SR)


def cut(x, secs, speed, r, peak=False):
    n = round(secs*SR)
    m = min(len(x), round(n*speed*r.uniform(.92, 1.08)))
    start = r.integers(0, len(x)-m+1)
    if peak:
        start = np.clip(abs(x).argmax()-int(.09*m), 0, len(x)-m)
    return unit(signal.resample(x[start:start+m], n))


# Sound edges. Keep the visual cause, not the old resonating plates.
EDGES = {
    'ud_axle': (297, 161, .158, 1.38), 'ud_points': (161, 'chain', .62, 1),
    'ud_paper': (114, 'cloth_soft', .94, .94), 'ud_steps': ('steps_stone', 290, 2.43, .95),
    'ud_far': (295, 148, 6.8, .8), 'kd_drip': ('hull_drips', 288, .53, 1.02),
    'kd_strap': ('rope_creak', 'cloth_soft', .61, 1.2), 'df_flutter': (112, 'cloth_soft', .84, 1.05),
    'df_heel': (290, 'steps_stone', .29, .91), 'df_sole': (291, 'steps_stone', .28, .86),
    'df_board': (292, 'steps_deck', .36, .82), 'kd_door': (162, 'hull_knock', 1.07, 1.),
    'whistle_guard': ('chime', 'office_night', .86, 1.12),
    'air_brake': (296, 'cable_groan', 1.91, 1.), 'ub_brake': (296, 'cable_groan', 2.23, 1.),
    'ub_horn': ('ferry_horn', 296, 1.14, 1.64), 'ub_hit': ('boots_roof', 297, .63, .74),
    'lift_doors': (161, 296, 1.15, .97), 'slam_train': (162, 296, 1.15, .94),
    'ud_gull': ('gulls_first', 'wind_rush', 1.54, 1.),
}
for names, recipe in [
    ('ud_lever ud_knife ud_bolt ud_grid kc_stop bt_return_light', ('hammer', 297, .43, 1.1)),
    ('ub_spark kc_spark bt_blackout', ('ice_takes', 114, .26, 1.65)),
    ('ud_slot ud_wire bt_ticket bt_button', (114, 'hammer', .32, 1.37)),
    ('ud_five bt_five', ('hammer', 297, 2.03, 1.28)),
    ('ud_valve ud_paddle ud_gate kc_bang', ('wheel_wood', 298, 2.34, 1.)),
    ('ud_table ud_crane ud_chain ud_rung', ('chain', 161, .74, 1.03)),
    ('ud_crunch ud_ballast ud_dust ud_shards', ('steps_gravel', 'ice_takes', .45, 1.08)),
    ('ud_break ud_plate bt_plate bt_punch', ('boots_roof', 297, .76, .84)),
    ('ud_wet bt_step', (288, 'wet_steps', .43, 1.)),
    ('ud_splash bt_wave bt_bite bt_release bt_withdraw', ('splash_near', 288, 1.67, 1.)),
    ('ud_gasp ud_flue bt_sit bt_sweep', ('wind_rush', 'cloth_soft', .96, 1.)),
    ('bt_sleeve bt_stagger bt_fold', ('cloth_heavy', 'cloth_soft', .65, 1.22)),
    ('bt_clap bt_snap', ('rope_cut', 'boots_roof', .49, 1.02)),
    ('bt_stride', ('step_bronze_1', 297, .61, .74)),
    ('ud_drainpipe', ('hull_drips', 288, .67, .97)),
    ('ud_porcelain', ('glass_step_2', 'chain', .36, 1.4)),
    ('kc_record', ('snake_slide', 'hammer', 1.56, .88)),
    ('kc_phone kc_chime', ('chime', 'hammer', 1.16, 1.04))
]:
    for name in names.split():
        EDGES[name] = recipe


def edge(stock, name, spec, r):
    one, two, seconds, speed = spec
    a, b = stock.read(one), stock.read(two)
    if name == 'ud_far':
        n = round(seconds*SR)
        x = layer(a, n, .87, r)+.57*layer(b, n, .82, r)
        return trim(band(x, 58, 830), 2.7, 3.3)
    if name in ('ud_five', 'bt_five'):
        x = np.zeros(round(seconds*SR))
        for j in range(5):
            y = trim(cut(a, .26, speed, r, True)+.67*cut(b, .26, speed, r), .003)
            at = round(SR*j*.372)
            x[at:at+len(y)] += y
        return x
    if name in ('lift_doors', 'slam_train'):
        # Pneumatic travel with a latch at the end of the 1.1 s opening.
        x = .38*trim(band(cut(b, seconds, .92, r), 800, 6100), .12, .36)
        x += .55*trim(cut(stock.read(298), seconds, 1.22, r), .09, .39)
        latch = trim(cut(a, .42, 1.11, r, True), .006)
        x[-len(latch):] += latch*(1.07 if name == 'slam_train' else .72)
        return x
    if name in ('air_brake', 'ub_brake'):
        x = trim(cut(a, seconds, .71, r), .43, .34)
        y = trim(cut(b, .61, 1.71, r, True), .21, .18)
        x[-len(y):] += y*.46
        return scatter(band(x, 278, 4800), SR, r, 7)
    if name == 'ud_steps':
        x = cut(a, seconds, speed, r)
        x[:SR//5] += .13*trim(cut(b, .2, .88, r))
        return trim(band(x, 72, 1700), .16, .47)
    x = cut(a, seconds, speed, r, True)
    y = cut(b, seconds, speed*.94, r, True)
    if name == 'whistle_guard':
        return trim(x+.07*y, .016, .51)
    if name == 'ub_horn':
        return trim(scatter(x+.34*y, SR, r, 5), .08, .24)
    if name == 'ud_axle':
        x = band(x+.48*y, 65, r.uniform(740, 1800))
        return trim(x, .006, .12)
    if name == 'ud_paper':
        x = band(y+.23*x, 380, 5600)
        return trim(x, .087, .31)
    if name in ('kd_drip', 'ud_drainpipe'):
        return trim(band(x+.28*y, 186, 2800), .02, .18)
    x = band(x+.46*y, 47, 4200)
    return trim(scatter(x, SR, r, 5) if seconds>.42 else x, .005, min(.19, seconds*.31))


def underground(old, new):
    import deep_sounds
    groups = bank(old/'deep.snd')
    stock = Stock()
    beds = BEDS.copy()
    for name, (kind, _, _, hz, _) in deep_sounds.table().items():
        if name not in beds and kind in ROOMS:
            low, high = max(38, .43*hz), min(6200, 3.1*hz+235)
            beds[name] = (*ROOMS[kind], low, high, .78+.35*((hz*7)%101)/100)
    durations = {'ud_crowd': 26.7, 'ud_high': 16.8, 'ud_news': 19.8,
                 'ud_motor': 12.1, 'ud_wheels': 14.9, 'ud_joint': 12.7}
    gains = {'ud_axle': -4, 'ud_idle': -6, 'kd_stairs': -6, 'ud_steps': -3,
             'ud_paper': -4, 'ud_far': -2, 'kd_drip': -6, 'whistle_guard': -4,
             'air_brake': -7, 'lift_doors': -4, 'slam_train': -4, 'ub_rail': -5,
             'ub_rumble': -7, 'ud_joint': -6, 'ud_wheels': -4, 'ub_wind': -4}
    counts = {'ud_axle': 12, 'df_heel': 7, 'kd_drip': 5, 'ud_steps': 4, 'ud_paper': 4}
    source = ['group\tvariants\trights\tinputs']
    for name, spec in {**beds, **EDGES}.items():
        loop = name in beds
        if name in groups:
            g, _ = groups[name]
        else:
            g = np.zeros((), k.GROUP)
            g['name'] = name.encode()
            g['level'], g['near'], g['reach'], g['bend'] = 1., 3., 62., .04
        if name in gains:
            g['level'] = k.db(gains[name])
        g['flags'] = k.LOOP if loop else 0
        own = any(isinstance(s, int) for s in spec[:2])
        g['pad'] = OWN if own else FITTED
        rows = []
        count = 1 if loop else counts.get(name, 3)
        for i in range(count):
            r = np.random.default_rng([zlib.crc32(name.encode()), i])
            if loop:
                x = bed(stock, name, spec, durations.get(name, r.uniform(10.4, 15.7)), r)
            else:
                x = edge(stock, name, spec, r)
            x *= k.db(k.TARGET-k.loudness(x, SR, loop))
            rows.append(encode(x, SR))
        groups[name] = g, rows
        def label(s):
            return ('slot %d / RIFF %d'%(s, stock.takes[s][0])) if isinstance(s, int) else s
        what = ', '.join(map(label, spec[:2]))
        if loop:
            what += ', wind_rush'
        if name == 'ud_crowd':
            what += ', murmur_01..20'
        if name in ('lift_doors', 'slam_train'):
            what += ', slot 298 / RIFF 320'
        source.append('%s\t%d\t%s\t%s'%(name, count, 'own' if own else 'project', what))
    save(new/'deep.snd', groups)
    (new/'deep.sources.tsv').write_text('\n'.join(source)+'\n', encoding='utf8', newline='\n')

