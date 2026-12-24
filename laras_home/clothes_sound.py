"""She changes her clothes while she runs (stages: the mountain's gate):  python -B clothes_sound.py OUT

Half a second out of doors, close to her: the prong of a buckle finds its hole, the strap is pulled through, a second buckle snaps, and the
coat settles. Nothing recorded. Writes OUT/change_clothes.wav; [sound change_clothes] stands in sounds/home.sound."""
from pathlib import Path
import sys
import wave

import numpy as np
from scipy.signal import resample_poly

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE/'city'))
from sound_crowd import sleeve  # noqa: E402
from sound_kit import bp, loudness, lp, struck  # noqa: E402
from sound_short import SR, burst, late, thud  # noqa: E402

RATE = 44100


def buckle(r, n, size, hard):
    """Brass and steel no longer than a thumb: a dozen notes from two thousand hertz up, gone in thirty milliseconds; the leather under it damps it."""
    f = size*np.array((2140., 2890., 3710., 4660., 5930., 7420., 9100., 11200.))*r.uniform(.96, 1.04, 8)
    return struck(r, n, SR, f, (1., .8, .9, .6, .55, .4, .3, .2), (.020, .017, .015, .011, .009, .007, .005, .004), .00022, .03)*hard+burst(r, n, 1800, 9000, .0025, .0002)*.8*hard+thud(r, n, 190, .012)*.22


def change(r):
    n = int(.62*SR)
    x = np.zeros(n)
    x = late(x, sleeve(r, .20, 500, 3400, 90, 900, 1), .0, .13)[:n]                            # the old coat goes
    x = late(x, buckle(r, int(.12*SR), 1., .85), .050)[:n]                                      # the prong
    strap = bp(r.standard_normal(int(.075*SR)), SR, 700, 4200)*np.hanning(int(.075*SR))         # leather through a loop: it squeaks a little
    strap *= .6+.4*np.sign(np.sin(2*np.pi*np.cumsum(np.linspace(210, 330, len(strap)))/SR))
    x = late(x, strap, .075, .36)[:n]
    x = late(x, buckle(r, int(.12*SR), .86, 1.15), .148)[:n]                                    # and the second one snaps shut
    x = late(x, sleeve(r, .34, 340, 2400, 60, 500, 2), .185, .27)[:n]                           # what she has on now, settling
    x = late(x, lp(thud(r, int(.15*SR), 120, .03), SR, 400), .20, .20)[:n]
    return x*np.minimum(1, np.arange(n)[::-1]/(.09*SR))


def main(out):
    x = resample_poly(change(np.random.default_rng(1996)), RATE//100, SR//100)
    x *= .86/np.abs(x).max()
    print(f'{len(x)/RATE:.2f} s, {loudness(x, RATE, False):.1f} dB')
    Path(out).mkdir(parents=True, exist_ok=True)
    with wave.open(str(Path(out)/'change_clothes.wav'), 'wb') as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(RATE)
        w.writeframes((x*32767).astype('<i2').tobytes())


if __name__ == '__main__':
    main(sys.argv[1])
