"""Install / remove the extended Lara's Home in the game.

  python install_home.py install   back up the original GYM.PHD/TRG/TEX once (backup\\, with sha256), copy build\\ in
  python install_home.py restore   put the originals back and delete the added 1\\TEX\\<id>.DDS files
  python install_home.py status    which version is in the game
"""
import hashlib
import json
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import GAME  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
BUILD = os.path.join(HERE, 'build')
BACKUP = os.path.join(HERE, 'backup')
DATA = os.path.join(GAME, '1', 'DATA')
TEX = os.path.join(GAME, '1', 'TEX')
ITEM = os.path.join(GAME, '1', 'ITEM')
QUESTS_SRC = os.path.join(HERE, 'quests')               # the NPC / dialogue content (the TRR proxy reads it)
QUESTS = os.path.join(GAME, '1', 'trr_quests')
SOUNDS_SRC = [os.path.join(HERE, 'sounds'), os.path.join(BUILD, 'SOUND')]   # home.sound, and the WAVs homesound.py makes
SOUNDS = os.path.join(GAME, '1', 'trr_sounds')
FILES = ['GYM.PHD', 'GYM.TRG', 'GYM.TEX', 'GYM.PDP', 'GYM.MAP', 'MAIN.SFX']
DATA_ADDED = ['GYM.CLB', 'GYM.BIK']                    # new files in 1\\DATA (no original): climbable walls, motorbike


def gpath(f):
    """where a file of ours lives in the game: MAIN.SFX (all TR1 sounds) in 1\\SFX, the level in 1\\DATA"""
    return os.path.join(GAME, '1', 'SFX', f) if f == 'MAIN.SFX' else os.path.join(DATA, f)


def sha(p):
    return hashlib.sha256(open(p, 'rb').read()).hexdigest()


def manifest():
    p = os.path.join(BACKUP, 'manifest.json')
    return json.load(open(p)) if os.path.exists(p) else None


def install():
    procs = [ln.split('","')[0].strip('"').lower() for ln in os.popen('tasklist /fo csv /nh').read().splitlines()]
    if 'tomb123.exe' in procs:                         # the image name: each line's first field
        sys.exit('the game is running; close it first')
    m = manifest()
    if m is None:
        os.makedirs(BACKUP, exist_ok=True)
        m = {'files': {}, 'added_tex': []}
        for f in FILES:
            shutil.copyfile(gpath(f), os.path.join(BACKUP, f))
            m['files'][f] = sha(os.path.join(BACKUP, f))
        json.dump(m, open(os.path.join(BACKUP, 'manifest.json'), 'w'), indent=1)
        print('originals backed up to', BACKUP)
    else:
        for f in FILES:                       # files added to the build later: back up their originals now
            if f not in m['files']:
                shutil.copyfile(gpath(f), os.path.join(BACKUP, f))
                m['files'][f] = sha(os.path.join(BACKUP, f))
                print('backed up', f)
        for f in FILES:                       # the game file must be the original or one of our builds
            cur = sha(gpath(f))
            if cur != m['files'][f] and cur != m.get('installed', {}).get(f):
                sys.exit(f'{f} in the game is neither the original nor our build; not touching it')
    added = set(m['added_tex'])
    for f in sorted(os.listdir(os.path.join(BUILD, 'TEX'))):
        dst = os.path.join(TEX, f)
        if os.path.exists(dst) and f not in added:
            sys.exit(f'1\\TEX\\{f} already exists and is not ours')
        shutil.copyfile(os.path.join(BUILD, 'TEX', f), dst)
        added.add(f)
    items = set(m.get('added_item', []))
    for f in sorted(os.listdir(os.path.join(BUILD, 'ITEM'))) if os.path.isdir(os.path.join(BUILD, 'ITEM')) else []:
        dst = os.path.join(ITEM, f)
        if os.path.exists(dst) and f not in items:
            sys.exit(f'1\\ITEM\\{f} already exists and is not ours')
        shutil.copyfile(os.path.join(BUILD, 'ITEM', f), dst)
        items.add(f)
    m['added_item'] = sorted(items)
    quests = set(m.get('added_quest', []))
    os.makedirs(QUESTS, exist_ok=True)
    for f in sorted(os.listdir(QUESTS_SRC)) if os.path.isdir(QUESTS_SRC) else []:
        if not f.endswith('.quest'):
            continue
        dst = os.path.join(QUESTS, f)
        if os.path.exists(dst) and f not in quests:
            sys.exit(f'1\\trr_quests\\{f} already exists and is not ours')
        shutil.copyfile(os.path.join(QUESTS_SRC, f), dst)
        quests.add(f)
    m['added_quest'] = sorted(quests)
    sounds = set(m.get('added_sound', []))
    os.makedirs(SOUNDS, exist_ok=True)
    for d in SOUNDS_SRC:
        for f in sorted(os.listdir(d)) if os.path.isdir(d) else []:
            if not f.endswith(('.sound', '.wav')):
                continue
            dst = os.path.join(SOUNDS, f)
            if os.path.exists(dst) and f not in sounds:
                sys.exit(f'1\\trr_sounds\\{f} already exists and is not ours')
            shutil.copyfile(os.path.join(d, f), dst)
            sounds.add(f)
    m['added_sound'] = sorted(sounds)
    data = set(m.get('added_data', []))
    for f in DATA_ADDED:
        if not os.path.exists(os.path.join(BUILD, f)):
            continue
        dst = os.path.join(DATA, f)
        if os.path.exists(dst) and f not in data:
            sys.exit(f'1\\DATA\\{f} already exists and is not ours')
        shutil.copyfile(os.path.join(BUILD, f), dst)
        data.add(f)
    m['added_data'] = sorted(data)
    m['installed'] = {}
    for f in FILES:
        shutil.copyfile(os.path.join(BUILD, f), gpath(f))
        m['installed'][f] = sha(gpath(f))
    m['added_tex'] = sorted(added)
    json.dump(m, open(os.path.join(BACKUP, 'manifest.json'), 'w'), indent=1)
    print('installed', FILES, 'and', len(added), 'textures,', len(quests), 'quest files,', len(sounds), 'sound files')


def restore():
    m = manifest()
    if m is None:
        sys.exit('no backup')
    for f in FILES:
        if f not in m['files']:               # never installed: the game still has the original
            continue
        src = os.path.join(BACKUP, f)
        assert sha(src) == m['files'][f], f
        shutil.copyfile(src, gpath(f))
    for f in m['added_tex']:
        p = os.path.join(TEX, f)
        if os.path.exists(p):
            os.remove(p)
    for f in m.get('added_item', []):
        p = os.path.join(ITEM, f)
        if os.path.exists(p):
            os.remove(p)
    for f in m.get('added_quest', []):
        p = os.path.join(QUESTS, f)
        if os.path.exists(p):
            os.remove(p)
    for f in m.get('added_sound', []):
        p = os.path.join(SOUNDS, f)
        if os.path.exists(p):
            os.remove(p)
    for f in m.get('added_data', []):
        p = os.path.join(DATA, f)
        if os.path.exists(p):
            os.remove(p)
    m['installed'] = {}
    m['added_tex'] = []
    m['added_item'] = []
    m['added_quest'] = []
    m['added_sound'] = []
    m['added_data'] = []
    json.dump(m, open(os.path.join(BACKUP, 'manifest.json'), 'w'), indent=1)
    print('originals restored')


def status():
    m = manifest()
    for f in FILES:
        cur = sha(gpath(f))
        what = 'original' if m and cur == m['files'].get(f) else 'extended' if m and cur == m.get('installed', {}).get(f) \
            else 'unknown'
        print(f, what)


if __name__ == '__main__':
    {'install': install, 'restore': restore, 'status': status}[sys.argv[1] if len(sys.argv) > 1 else 'status']()
