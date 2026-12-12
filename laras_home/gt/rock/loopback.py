"""Record what the speakers play (WASAPI loopback) for N seconds; print loudness per second and band levels.
usage: loopback.py seconds out.wav"""
import sys, wave
import numpy as np
import soundcard as sc

secs = float(sys.argv[1]); out = sys.argv[2]
SR = 48000
spk = sc.default_speaker()
mic = sc.get_microphone(id=str(spk.name), include_loopback=True)
with mic.recorder(samplerate=SR, channels=2) as rec:
    a = rec.record(numframes=int(SR * secs))
a = np.nan_to_num(a)
with wave.open(out, 'wb') as w:
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
    w.writeframes((np.clip(a, -1, 1) * 32767).astype('<i2').tobytes())
m = a.mean(1)
db = lambda x: 20 * np.log10(np.sqrt(np.mean(x ** 2)) + 1e-9)
print('speaker', spk.name, 'peak %.3f' % np.abs(a).max(), 'rms dB %.1f' % db(m))
print('per second dB:', ' '.join('%.0f' % db(m[i * SR:(i + 1) * SR]) for i in range(int(secs))))
S = np.abs(np.fft.rfft(m * np.hanning(len(m)))) ** 2
f = np.fft.rfftfreq(len(m), 1 / SR)
for lo, hi in ((20, 150), (150, 600), (600, 2500), (2500, 8000), (8000, 16000)):
    e = S[(f >= lo) & (f < hi)].sum()
    print(f'  {lo}-{hi} Hz: {10 * np.log10(e + 1e-9):.1f}')
