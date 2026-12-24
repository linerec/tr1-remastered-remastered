"""The films' sounds: what is made for each name a script calls, and how a take becomes a file (src/film_sound.h plays them).

As for the opening reel (cinema_foley.py) every one is a take made here on the PC from its description (Stable Audio 3, a worker outside
this checkout), chosen by measure out of several and cut to its event. Nothing of any film or game is in them. Some names are the
player's own samples, by number; a few are reckoned.

    python -B foley.py jobs OUT.json [names ...]          what the worker is to make (seeds, seconds, words)
    python -B foley.py cut TAKES OUT [names ...]          chooses, cuts, levels: OUT/NAME.wav (NAME_1.wav ..) and OUT/sounds.txt

    python -B foley.py radio IN.wav OUT.wav [ROUND.wav]    a spoken line as it comes out of a headset, with the machine round him

What a name is, how long, how loud and how it is described stands in foley.txt.
"""
import json
import sys
import wave
from pathlib import Path

import numpy as np
from scipy.ndimage import maximum_filter1d, uniform_filter1d
from scipy.signal import butter, resample_poly, sosfilt

SR = 44100
STILL = ' No music, no voices'
BIRDS = ('lark', 'crow', 'rook', 'gull', 'hawk')


def table():
    """foley.txt: name -> (kind, seconds, vol, takes, words)"""
    out = {}
    for l in (Path(__file__).resolve().parent/'foley.txt').read_text('utf8').splitlines():
        if l.strip() and not l.startswith('#'):
            name, kind, seconds, vol, takes, words = (q.strip() for q in l.split('|', 5))
            assert name not in out, name
            takes, _, chosen = takes.partition('=')
            if chosen:
                CHOSEN[name] = [int(q) for q in chosen.split(',')]
            out[name] = (kind, float(seconds), float(vol), int(takes) if kind != 'sfx' else [int(q) for q in words.split()], words)
    return out


CHOSEN = {}                                                   # by eye, where the measure was wrong
SOUNDS = table()
PARTS = tuple(n for n, q in SOUNDS.items() if q[0] == 'part')
VOL = {'light_silence': -12, 'drum_alone': -5, 'doors_stone': -2, 'hill_tear': -1, 'rotor_comes': -2, 'doors_knock': -6, 'crack_air': -27, 'kneel_snow': -15, 'hand_snow': -21, 'doors_closing': -3}
# How far the great doors stand open, a value every tenth of a second, as the script moves them (shots 7, 8 and 30 of before_caves.film)
OPENING = [0]+[.12*(k/17)**1.6 for k in range(1, 18)]+[.12+.88*(1-(1-(k/26))**1.7) for k in range(1, 27)]
# They close in one sound over two shots, five seconds, and stop a hand's breadth of light short of shut: there they knock and rest (doors_knock).
CLOSING = [1-.97*(k/50)**1.25 for k in range(51)]


def jobs(out, names):
    todo = []
    for i, (name, (kind, seconds, vol, takes, words)) in enumerate(SOUNDS.items()):
        if kind in ('sfx', 'music', 'laid') or names and name not in names:
            continue
        many = 3 if takes == 1 else takes+2
        for k in range(many):
            todo.append(dict(out=f'{name}.{k}.wav', prompt='TrackType: SFX. '+words+'.'+STILL+('.' if any(b in words for b in BIRDS) else ', no birds.'), seconds=seconds+(1.5 if kind == 'hit' else 4 if kind in ('bed', 'shot', 'part') else 0), seed=31000+sum(map(ord, name))*7+k))
    Path(out).write_text(json.dumps(todo, indent=1), 'utf8')
    print(len(todo), 'takes for', len({q['out'].split('.')[0] for q in todo}), 'names')


# ------------------------------------------------------------------------------------------------- from takes to files
def load(path):
    with wave.open(str(path), 'rb') as w:
        x = np.frombuffer(w.readframes(w.getnframes()), '<i2').reshape(-1, w.getnchannels()).astype(float)/32768
        sr = w.getframerate()
    x = np.repeat(x, 2, 1) if x.shape[1] == 1 else x
    return x if sr == SR else resample_poly(x, SR//100, sr//100, axis=0)


def heard(x):
    """As the ear weighs it (K, near enough): the deep taken off, the presence lifted."""
    y = sosfilt(butter(2, 60, 'high', fs=SR, output='sos'), x, axis=0)
    return y+.58*sosfilt(butter(1, 1700, 'high', fs=SR, output='sos'), y, axis=0)


def env(x, seconds=.01):
    n = int(seconds*SR)
    m = len(x)//n
    return np.sqrt((x[:m*n].reshape(m, n, -1)**2).mean((1, 2)))+1e-9


def loudest(x):
    e = env(np.r_[heard(x), np.zeros((SR//8, x.shape[1]))], .125)
    return 20*np.log10(e.max())


def hit(x, keep):
    e = env(heard(x))
    p = int(e.argmax())
    s = p
    while s > 0 and p-s < 45 and e[s-1] > e[p]*.12:
        s -= 1
    end = p
    while end < min(len(e)-1, p+int(keep*100)) and not (e[end:end+15] < e[p]*.012).all():
        end += 1
    a, b = max(0, s*441-300), min(len(x), (end+6)*441)
    rest = np.r_[e[:max(0, s-3)], e[end+8:]]
    score = -2.5*max(0., (rest.max() if rest.size else 0)/e[p]-.3)-2*float(e[max(0, s-10):s].mean()/e[p] if s else 0)-.6*max(0, .12-(end-s)/100)*10
    y = x[a:b].copy()
    f = min(len(y)//3, 5300)
    y[-f:] *= np.linspace(1, 0, f)[:, None]**1.5
    y[:80] *= np.linspace(0, 1, 80)[:, None]
    return y, score


def long(x, seconds):
    e = env(heard(x), .02)
    live = np.flatnonzero(e > e.max()*.03)
    a = max(0, int(live[0]*.02*SR)-400) if live.size else 0
    y = x[a:a+int((seconds+.3)*SR)].copy()                  # what the model goes on with after the time it was given is not wanted
    f = int(min(1.2, seconds*.2)*SR)
    y[-f:] *= np.linspace(1, 0, f)[:, None]**1.5
    y[:200] *= np.linspace(0, 1, 200)[:, None]
    return y, float((e > e.max()*.05).mean())-.5*float(e[-10:].mean()/e.max())


def level(x): return sosfilt(butter(2, 28, 'high', fs=SR, output='sos'), x-x.mean(0), axis=0)


TICKS = ('crater_bed', 'air_field', 'air_room', 'inside_wood', 'hull_drips', 'neon_hum', 'snake_slide')        # what is meant to tick may do so


def smooth(x, may):
    """What goes round must not have a scratch in it that comes back every time: a hard tick is brought down to `may` dB over what is round it."""
    h = sosfilt(butter(2, 1500, 'high', fs=SR, output='sos'), x, axis=0)
    round_ = np.sqrt(uniform_filter1d((h**2).mean(1), int(.3*SR)))+1e-6
    over = maximum_filter1d(np.abs(h).max(1), int(.004*SR))/(round_*10**(may/20))
    return x*uniform_filter1d(1/np.maximum(1, over), int(.003*SR))[:, None]


def bed(x):
    """Its last three seconds are laid over its first three; the levels of both ends are drawn together before."""
    x = level(x)[int(.4*SR):len(x)-int(.4*SR)]              # before it is joined: a filter that begins at the seam would click there
    n = 3*SR
    body, tail = x[:-n].copy(), x[-n:]
    t = np.linspace(0, np.pi/2, n)[:, None]
    k = np.sqrt((body[:n]**2).mean()/((tail**2).mean()+1e-12))
    body[:n] = body[:n]*np.sin(t)+tail*np.clip(k, .5, 2)**np.linspace(0, 1, n)[:, None]*np.cos(t)
    e = env(body, .25)
    r = np.abs(np.diff(np.r_[e, e[0]])).max()/e.mean()
    return body, -float(e.std()/e.mean())-.3*float(r)


def doors(grind, stop, share, inside):
    """The scrape goes as fast as the leaves do, and is deeper the slower they are; where they come to rest it is the stop that is heard."""
    end = (len(share)-1)/10
    n = int((end+(0 if inside else 3.4))*SR)
    t = np.arange(n)/SR
    pace = np.abs(np.gradient(np.interp(t, np.arange(len(share))/10, share)))*SR
    pace = sosfilt(butter(1, 5, fs=SR, output='sos'), pace)
    much = np.clip(pace/np.percentile(pace, 95), 0, 1.15)
    x = np.tile(grind, (n//len(grind)+1, 1))[:n]
    dark = sosfilt(butter(1, 240, fs=SR, output='sos'), x, axis=0)*1.5
    y = (dark*(1-much[:, None])+x*much[:, None])*(np.where(much > .02, much, 0)**.55)[:, None]
    y[:3000] *= np.linspace(0, 1, 3000)[:, None]
    if not inside:
        i = int((end-.06)*SR)
        s = stop[:n-i]*1.5*np.abs(y).max()/np.abs(stop).max()
        y[i:i+len(s)] += s
        y[-9000:] *= np.linspace(1, 0, 9000)[:, None]
    else:
        y *= (1-.68*np.clip((t-1.8)/.45, 0, 1))[:, None]          # from here on she thinks
        y[-1500:] *= np.linspace(1, .1, 1500)[:, None]       # doors_knock takes it from here
    return y


def silence(r):
    """The flash: everything is gone but a thin high tone, and the blood in one's ears."""
    n = int(4*SR)
    t = np.arange(n)/SR
    x = np.zeros((n, 2))
    for c, d in ((0, 1.), (1, 1.0009)):
        x[:, c] = np.sin(2*np.pi*3790*d*t)+.35*np.sin(2*np.pi*5230*d*t+1)+.25*np.sin(2*np.pi*3802*d*t)
    x *= (np.minimum(1, t/.015)*np.exp(-t/2.6)*np.minimum(1, (4-t)/.8))[:, None]
    low = sosfilt(butter(2, (25, 70), 'band', fs=SR, output='sos'), r.standard_normal((n, 2)), axis=0)
    return x*.5+low*3*(np.minimum(1, t/.4)*np.minimum(1, (4-t)/.8))[:, None]


def even(y, goes_on=False):
    """All files alike: the loudest eighth of a second at -15 dB, to the ear. What goes on is as loud as it mostly is; a single clank in it may
    stand out by six."""
    y = y if goes_on else level(y)
    much = loudest(y)
    if goes_on:
        much = max(much-6, 20*np.log10(np.percentile(env(heard(y), .125), 75)))
    return y*10**((-15-much)/20)


def drum_alone(r):
    """A drum that nobody has beaten: it comes from nowhere, one deep note, and does not fade; it beats a little against itself. After five seconds
    it is gone: what is said then is said into nothing."""
    n = int(5*SR)
    t = np.arange(n)/SR
    x = np.zeros((n, 2))
    for f, a, w in ((52., 1., .13), (52.41, .8, .19), (82.7, .34, .23), (110.9, .20, .31), (139.6, .10, .41), (171., .06, .53)):
        for c in (0, 1):
            x[:, c] += a*np.sin(2*np.pi*f*t+r.uniform(0, 6))*(1+.35*np.sin(2*np.pi*w*t+c*1.3+r.uniform(0, 1)))
    skin = sosfilt(butter(2, (90, 700), 'band', fs=SR, output='sos'), r.standard_normal((n, 2)), axis=0)*.35
    return (x+skin*(.4+.6*np.sin(2*np.pi*.21*t)[:, None]**2))*np.minimum(1, (t/1.3)[:, None])**2*np.minimum(1, (5-t)/.7)[:, None]


def swallowed(x):
    """The wave comes over the plain, is there after 1.55 s, and a quarter of a second later one is in it: the roar shuts to a dull one, and
    only the grit is near, on the glass."""
    r = np.random.default_rng(1945)
    t = np.arange(len(x))/SR
    far, near, shut = (sosfilt(butter(2, hz, fs=SR, output='sos'), x, axis=0) for hz in (420, 5200, 260))
    come = np.clip(t/1.55, 0, 1)[:, None]**2.2
    gone = np.clip((t-1.8)/1.5, 0, 1)[:, None]
    gone = gone*gone*(3-2*gone)
    y = (far*(1-come)*.7+x*come*(1-.5*come)+near*come*.5)*(.05+.95*come)
    y = y*(1-gone)+shut*.62*gone*np.exp(-np.maximum(0, t-3.4)/2.6)[:, None]
    grit = sosfilt(butter(2, (2200, 9000), 'band', fs=SR, output='sos'), (r.random((len(x), 2)) < .0016)*r.exponential(1., (len(x), 2)), axis=0)
    much = np.clip((t-1.5)/.3, 0, 1)*np.exp(-np.maximum(0, t-2.2)/1.7)
    y = sosfilt(butter(2, 42, 'high', fs=SR, output='sos'), y, axis=0)
    y = np.tanh(1.9*y/np.percentile(np.abs(y), 99.5))        # nobody has a speaker for all of its depth: what is too much is pressed into what one hears
    return y+grit/np.abs(grit).max()*1.6*much[:, None]


def awake(x):
    """It has four seconds to wake, not eight: from where the hum begins to have a voice."""
    x = x[int(2.7*SR):]
    return x*(np.clip(np.arange(len(x))/SR/3.4, 0, 1)[:, None]**1.6*.95+.05)*np.minimum(1, np.arange(len(x))/SR/.4)[:, None]


def rocks(x):
    """One clank becomes a hoop that comes to rest: four smaller knocks, sooner and sooner, each a little higher."""
    y = np.zeros((int(1.3*SR), 2))
    for at, gain, high in ((0, 1, 1), (.21, .42, 1.12), (.36, .27, 1.19), (.465, .17, 1.24), (.54, .10, 1.28)):
        q = np.stack([np.interp(np.arange(0, len(x)-1, high), np.arange(len(x)), x[:, c]) for c in (0, 1)], 1)*gain
        y[int(at*SR):int(at*SR)+len(q)] += q
    return y


# before it is cut: a canyon whose wind whistled one long note
FIRST = {'day_canyon': lambda x: x-.9*sosfilt(butter(1, (560, 1150), 'band', fs=SR, output='sos'), x, axis=0)}
def rising(x):
    """The ring is already half way up when the picture begins: it slides one more second and locks at 1.15 s."""
    x = x[int(1.05*SR):].copy()
    n = int(.05*SR)
    x[:n] *= np.linspace(0, 1, n)[:, None]
    return x


WORKED = {'ring_down': rising, 'blast_wave': swallowed, 'capsule_hum': awake, 'hoop_slip': rocks}


def tears(crackle, boom, slabs):
    """A hill's skin: the crack runs over it for a third of a second, then it gives, from below, and the pieces follow."""
    y = np.zeros((int(4.2*SR), 2))
    for x, at, gain in ((crackle, 0., 1.1), (boom, .30, 1.5), (crackle[int(.5*SR):], .34, .8), (slabs, .52, .9)):
        i = int(at*SR)
        x = x/np.abs(x).max()*gain
        y[i:i+len(x)] += x[:len(y)-i]
    y = np.tanh(1.3*y)
    n = int(1.2*SR)
    y[-n:] *= np.linspace(1, 0, n)[:, None]**1.5
    return y


def comes(x, speed=28., near=4., when=4.7, ridge=1.1):
    """The helicopter comes out from behind a mountain a hundred metres off, straight at the lens, and is past it, four metres to one side, at 4.7 s."""
    r = np.random.default_rng(28)
    t = np.arange(int(8*SR))/SR
    d = np.sqrt((speed*(t-when))**2+near**2)
    src = np.clip((t-d/343+.4)*SR, 0, None) % (len(x)-2)     # what is heard now left it a while ago: that is the falling pitch
    y = np.interp(src, np.arange(len(x)), x.mean(1))
    bands = [sosfilt(butter(1, hz, fs=SR, output='sos'), y) for hz in (330, 1100, 4200)]
    seen = np.clip((t-ridge)/.6, 0, 1)
    seen = seen*seen*(3-2*seen)
    k = np.clip(np.log(d/near)/np.log(110/near), 0, 1)       # 0: beside us, 1: as far as the ridge
    y = bands[0]*(1-seen)*.5+seen*(bands[1]*k+bands[2]*(1-k)+y*np.clip(1-3*k, 0, 1)*.6)
    y = y*(near/d)**.78*np.clip((t-.7)/.5, 0, 1)
    wash = sosfilt(butter(1, (90, 1500), 'band', fs=SR, output='sos'), r.standard_normal(len(t)))*np.exp(-((t-when-.12)/.30)**2)*np.abs(y).max()*.9
    side = near/d*.85
    y = np.stack([(y+wash)*np.sqrt(.5*(1-side)), (y+wash)*np.sqrt(.5*(1+side))], 1)
    y[-SR:] *= np.linspace(1, 0, SR)[:, None]
    return y


def touch(stop):
    """Stone against stone: they meet, and rest. No boom, no hall."""
    e = env(heard(stop))
    i = max(0, int(e.argmax())*441-900)
    x = sosfilt(butter(1, 2600, fs=SR, output='sos'), stop[i:i+int(.42*SR)], axis=0)
    x *= np.exp(-np.arange(len(x))/SR/.13)[:, None]
    y = np.zeros((int(.75*SR), 2))
    for at, gain in ((0, 1.), (.105, .30), (.17, .12)):
        k = int(at*SR)
        y[k:k+len(x)] += x*gain
    y[-3000:] *= np.linspace(1, 0, 3000)[:, None]
    return y


def crack(x):
    """What comes through a crack of two fingers: narrow, and hardly there."""
    y = sosfilt(butter(2, (520, 2400), 'band', fs=SR, output='sos'), x[:7*SR], axis=0)
    t = np.arange(len(y))/SR
    return y*(np.minimum(1, t/.5)*np.minimum(1, (t[-1]-t)/1.)*(1+.35*np.sin(2*np.pi*.23*t)))[:, None]


def pressed(takes, *at):
    """Knees or a hand that sink into snow: a step without its weight."""
    y = np.zeros((int(1.3*SR), 2))
    for k, (t, gain, hz) in enumerate(at):
        x = sosfilt(butter(1, hz, fs=SR, output='sos'), takes[k % len(takes)][:int(.45*SR)], axis=0)*gain
        x[:900] *= np.linspace(0, 1, 900)[:, None]
        x[-6000:] *= np.linspace(1, 0, 6000)[:, None]
        y[int(t*SR):int(t*SR)+len(x)] += x
    return y


def radio(x):
    """A voice in a headset: a narrow band, pressed, a breath of noise under it, a click before and after."""
    y = sosfilt(butter(3, (420, 2900), 'band', fs=SR, output='sos'), x, axis=0)
    y = np.tanh(y/(np.abs(y).max()+1e-9)*4.2)*.5
    y = sosfilt(butter(2, (380, 3300), 'band', fs=SR, output='sos'), y, axis=0)
    r = np.random.default_rng(27)
    pad = np.zeros((int(.09*SR), 2))
    y = np.r_[pad, y, pad]
    hiss = sosfilt(butter(2, (700, 3200), 'band', fs=SR, output='sos'), r.standard_normal(len(y)))[:, None]
    y += hiss*.012
    for at in (0, len(y)-900):
        y[at:at+500] += (r.standard_normal(500)*np.exp(-np.arange(500)/60)*.16)[:, None]
    return y


def save(path, x):
    x = np.clip(x*min(1, .97/np.abs(x).max()), -1, 1)
    with wave.open(str(path), 'wb') as w:
        w.setnchannels(2), w.setsampwidth(2), w.setframerate(SR)
        w.writeframes((x*32767).astype('<i2').tobytes())


def cut(takes, out, names):
    takes, out = Path(takes), Path(out)
    out.mkdir(parents=True, exist_ok=True)
    old = {l.split()[0]: l for l in (out/'sounds.txt').read_text('utf8').splitlines() if l.split()} if (out/'sounds.txt').exists() else {}
    text = ['# What the names of the films\' scripts are (src/film_sound.h). Written by laras_home/films/foley.py']
    for name, (kind, seconds, vol, many, words) in SOUNDS.items():
        if kind == 'sfx':
            text.append(f'{name} vol {vol:g} sfx '+' '.join(str(k) for k in many))
            continue
        if kind in ('music', 'laid'):
            text.append(f'{name} vol {10**(vol/20):.3f}')
            continue
        found = sorted(takes.glob(name+'.*.wav')) or sorted(takes.glob({'hill_crackle': 'hill_tear'}.get(name, name)+'.*.wav'))
        if not found:
            print('no take of', name)
            continue
        if not names or name in names:
            ranked = []
            for p in found:
                x = FIRST.get(name, lambda q: q)(load(p))
                if kind in ('bed', 'shot'):
                    x = smooth(x, 27 if name in TICKS else 16)
                if not np.isfinite(x).all() or np.abs(x).max() < 1e-3:
                    continue
                y, s = hit(x, seconds) if kind == 'hit' or name == 'stone_stop' else bed(x) if kind in ('bed', 'shot', 'part') and name != 'hill_crackle' else long(x, seconds)
                ranked.append((s, p.name, WORKED.get(name, lambda q: q)(y)))
            ranked.sort(key=lambda q: -q[0])
            if name in CHOSEN:
                at = {f'{name}.{k}.wav': i for i, k in enumerate(CHOSEN[name])}
                ranked.sort(key=lambda q: at.get(q[1], 99))
            ranked = [(s, file, even(y, kind in ('bed', 'shot'))) for s, file, y in ranked[:many]]
            room = min([1.]+[.97/np.abs(y).max() for s, file, y in ranked])       # a deep wind has more height than loudness: it lies lower in its file, and vol makes up for it
            peak = max(np.abs(y).max()*room for s, file, y in ranked)
            for k, (s, file, y) in enumerate(ranked, 1):
                y = y*room
                save(out/(f'{name}_{k}.wav' if many > 1 else f'{name}.wav'), y)
                print(f'{name:18s} {file:26s} {s:6.2f}  {len(y)/SR:5.2f} s  peak {np.abs(y).max():.2f}')
        elif name in old:
            text.append(old[name])
            continue
        else:
            room = 1.
        if name not in PARTS:
            text.append(f'{name}{" loop" if kind == "bed" else " loop shot" if kind == "shot" else ""} vol {min(10**(vol/20)/room, 1.15/peak):.3f}')
    made = {'light_silence': silence(np.random.default_rng(1945)), 'drum_alone': drum_alone(np.random.default_rng(7))}
    if all((out/(p+'.wav')).exists() for p in PARTS):
        grind, stop = (load(out/(p+'.wav')) for p in ('stone_grind', 'stone_stop'))
        made['doors_stone'], made['doors_closing'] = doors(grind, stop, OPENING, False), doors(grind, stop, CLOSING, True)
        made['doors_knock'] = touch(stop)
    if (out/'wind_far.wav').exists():
        made['crack_air'] = crack(load(out/'wind_far.wav'))
    if all((out/(p+'.wav')).exists() for p in ('hill_crackle', 'doors_shut', 'stone_fall_deep')):
        made['hill_tear'] = tears(*(load(out/(p+'.wav')) for p in ('hill_crackle', 'doors_shut', 'stone_fall_deep')))
    snow = [load(p) for p in sorted(out.glob('step_snow_*.wav'))]
    if len(snow) > 3:
        made['kneel_snow'] = pressed(snow[1:], (0, 1, 3200), (.31, .7, 2600))
        made['hand_snow'] = pressed(snow[3:], (0, 1, 2200))[:int(.6*SR)]
    if (out/'rotor_hover.wav').exists():
        made['rotor_comes'] = comes(load(out/'rotor_hover.wav'))
    for name, y in made.items():
        save(out/(name+'.wav'), y*10**((-15-loudest(y))/20))
        text.append(f'{name} vol {10**(VOL[name]/20):.3f}')
    text += [l for name, l in old.items() if name[0] != '#' and name not in SOUNDS and name not in made]        # what others have put there (bike.py) stays
    (out/'sounds.txt').write_text('\n'.join(text)+'\n', 'utf8', newline='\n')


if __name__ == '__main__':
    if sys.argv[1] == 'jobs':
        jobs(sys.argv[2], sys.argv[3:])
    elif sys.argv[1] == 'radio':
        y = radio(load(sys.argv[2]))
        if len(sys.argv) > 4:                                # and what goes on round him, through the same microphone
            y += radio(np.resize(load(sys.argv[4]), y.shape))[:len(y)]*.16*np.minimum(1, np.minimum(np.arange(len(y)), np.arange(len(y))[::-1])/(.03*SR))[:, None]
        save(sys.argv[3], y*.86/np.abs(y).max())
    else:
        cut(sys.argv[2], sys.argv[3], sys.argv[4:])
