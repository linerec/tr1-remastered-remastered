"""One tune of the stories, the same as in the jukebox of the Crossed Keys afterwards: python -B house_sounds.py OUT

Made here, with the town's sound kit (city/sound_kit.py). Writes OUT/story_clarinet.wav and house.sound. (The doors: door_sound.py.)
"""
from pathlib import Path
import sys
import wave

import numpy as np
from scipy.signal import resample_poly

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE/'city'))
from sound_short import SR  # noqa: E402

RATE = 44100
TEXT = '''; What the night programme plays for a man in a telephone box (laras_home/house_sounds.py).
[sound story_clarinet]
file = story_clarinet.wav
at = 102.91 853.69 1300
range = 3 34
bus = sfx
volume = 85
'''


def write(path, x):
    x = resample_poly(x-np.mean(x), RATE//100, SR//100)            # src/sound_mix.cpp reads 22050 and 44100 only
    x[-600:] *= np.linspace(1, 0, 600)
    x = x/np.max(np.abs(x))*.82
    with wave.open(str(path), 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((x*32767).astype('<i2').tobytes())


def main(out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    from sound_rooms_a import juke_clarinet
    write(out/'story_clarinet.wav', juke_clarinet(np.random.default_rng(1110), 0)[0])
    (out/'house.sound').write_text(TEXT, 'utf8', newline='\n')


if __name__ == '__main__':
    main(sys.argv[1])
