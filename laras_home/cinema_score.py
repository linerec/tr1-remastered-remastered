"""Physically informed original piano and strings cinema score synthesizer."""

import numpy as np

# Reusable 4-note motif in semitones from D: (0, 3, 7, 2) -> D, F, A, E
MOTIF = (0, 3, 7, 2)
D_MIDI = 62  # D4


def _midi_hz(midi):
    return 440.0 * (2.0 ** ((midi - 69.0) / 12.0))


def _fft_filter(x, rate, f_lo=0.0, f_hi=None, formants=None):
    n = x.size
    if n == 0:
        return x
    spec = np.fft.rfft(x)
    freqs = np.fft.rfftfreq(n, 1.0 / rate)
    gain = np.ones_like(freqs)
    if f_lo > 0.0:
        gain *= 1.0 / np.sqrt(1.0 + (f_lo / np.maximum(freqs, 1e-6)) ** 4)
    if f_hi is not None:
        gain *= 1.0 / np.sqrt(1.0 + (freqs / f_hi) ** 4)
    if formants:
        body = np.zeros_like(freqs)
        for fc, bw, w in formants:
            body += w / (1.0 + ((freqs - fc) / bw) ** 2)
        gain *= 0.25 + body
    return np.fft.irfft(spec * gain, n=n)


def _add(buf, sig, start_s, rate):
    n = buf.size
    i0 = int(round(start_s * rate))
    if i0 >= n or sig.size == 0:
        return
    if i0 < 0:
        sig = sig[-i0:]
        i0 = 0
    m = min(sig.size, n - i0)
    if m > 0:
        buf[i0 : i0 + m] += sig[:m]


def _piano(midi, dur, rate, vel=0.7, seed=0):
    n = int(round(max(dur, 0.05) * rate))
    t = np.arange(n, dtype=np.float64) / rate
    f0 = _midi_hz(midi)
    k = np.arange(1, 13, dtype=np.float64)[:, None]
    # String stiffness inharmonicity & frequency-dependent damping
    inharm = 1.4e-4 * (f0 / 261.63) ** 0.7
    fk = f0 * k * np.sqrt(1.0 + inharm * k * k)
    valid = (fk[:, 0] < 0.45 * rate)
    k, fk = k[valid], fk[valid]
    if k.size == 0:
        return np.zeros(n, dtype=np.float64)
    brightness = 0.6 + 0.7 * vel
    amp = (1.0 / (k ** (1.35 - 0.3 * vel))) * np.exp(-0.08 * (k - 1.0) / brightness)
    decay_fast = 1.1 + 0.35 * (k ** 1.65) * (f0 / 261.63) ** 0.35
    decay_slow = 0.32 + 0.06 * (k ** 1.35)
    env = 0.68 * np.exp(-decay_fast * t) + 0.32 * np.exp(-decay_slow * t)
    # Slight detuned unison string pair for chorus warmth
    phase = 2.0 * np.pi * fk * t
    sig = np.sum(amp * env * (np.sin(phase) + 0.42 * np.sin(phase * 1.00055 + 0.4)), axis=0)
    # Felt hammer strike transient
    rng = np.random.default_rng(seed + int(round(midi * 17)))
    thump_n = min(n, int(0.025 * rate))
    if thump_n > 8:
        th = rng.standard_normal(thump_n) * np.exp(-np.arange(thump_n) / (0.004 * rate))
        sig[:thump_n] += 0.14 * vel * _fft_filter(th, rate, 120.0, 1400.0 + 1200.0 * vel)
    att = min(n, max(1, int(0.004 * rate)))
    sig[:att] *= np.linspace(0.0, 1.0, att)
    rel = min(n, max(1, int(0.08 * rate)))
    sig[-rel:] *= np.linspace(1.0, 0.0, rel)
    return sig * (0.28 * vel)


def _bowed_string(midi, dur, rate, vel=0.5, bright=0.5, vib=0.004, attack=0.35, gritty=0.0, seed=0):
    n = int(round(max(dur, 0.05) * rate))
    t = np.arange(n, dtype=np.float64) / rate
    f0 = _midi_hz(midi)
    k = np.arange(1, 15, dtype=np.float64)[:, None]
    valid = (k[:, 0] * f0 < 0.44 * rate)
    k = k[valid]
    if k.size == 0:
        return np.zeros(n, dtype=np.float64)
    # Delayed expressive vibrato
    vib_env = np.clip((t - 0.25) / 0.5, 0.0, 1.0)
    vib_lfo = vib * vib_env * np.sin(2.0 * np.pi * (4.9 + 0.4 * ((seed % 5) / 4.0)) * t)
    inst_phase = 2.0 * np.pi * f0 * (t + np.cumsum(vib_lfo) / rate)
    # Helmholtz bow spectrum with ensemble detuning
    roll = 1.45 - 0.65 * bright
    amp = ((-1.0) ** (k + 1.0)) / (k ** roll)
    sig = np.zeros(n, dtype=np.float64)
    for det, ph in ((1.0, 0.0), (1.0018, 1.1), (0.9983, 2.3)):
        sig += np.sum(amp * np.sin(k * inst_phase * det + ph), axis=0)
    sig /= 3.0
    # Bow hair rosin noise
    rng = np.random.default_rng(seed + int(round(midi * 31)))
    rosin = _fft_filter(rng.standard_normal(n), rate, 900.0, 4800.0)
    sig += (0.018 + 0.06 * gritty) * rosin
    # Wood body resonances (cello vs violin scaling)
    if f0 < 180.0:
        formants = [(110.0, 45.0, 0.9), (240.0, 70.0, 0.8), (560.0, 140.0, 0.5)]
    else:
        formants = [(280.0, 75.0, 0.7), (520.0, 130.0, 0.9), (1250.0, 320.0, 0.55)]
    sig = _fft_filter(sig, rate, 45.0, 3200.0 + 3800.0 * bright, formants=formants)
    att_n = min(n // 2, max(1, int(attack * rate)))
    rel_n = min(n // 2, max(1, int(min(0.45, dur * 0.35) * rate)))
    env = np.ones(n, dtype=np.float64)
    env[:att_n] = np.sin(0.5 * np.pi * np.linspace(0.0, 1.0, att_n)) ** 1.4
    env[-rel_n:] = np.cos(0.5 * np.pi * np.linspace(0.0, 1.0, rel_n)) ** 1.4
    return sig * env * (0.24 * vel)


def _upright_bass(midi, dur, rate, vel=0.75, seed=0):
    n = int(round(max(dur, 0.05) * rate))
    t = np.arange(n, dtype=np.float64) / rate
    f0 = _midi_hz(midi)
    # String pluck pitch relaxation
    pitch_env = 1.0 + 0.014 * np.exp(-t / 0.035)
    phase = 2.0 * np.pi * f0 * np.cumsum(pitch_env) / rate
    k = np.arange(1, 7, dtype=np.float64)[:, None]
    amp = np.array([[1.0], [0.58], [0.28], [0.14], [0.07], [0.03]])
    dec = np.array([[1.9], [3.6], [6.5], [10.0], [15.0], [22.0]])
    sig = np.sum(amp * np.exp(-dec * t) * np.sin(k * phase), axis=0)
    rng = np.random.default_rng(seed + int(round(midi * 13)))
    plk = min(n, int(0.02 * rate))
    if plk > 4:
        p = rng.standard_normal(plk) * np.exp(-np.arange(plk) / (0.004 * rate))
        sig[:plk] += 0.16 * _fft_filter(p, rate, 90.0, 650.0)
    sig = _fft_filter(sig, rate, 35.0, 900.0, formants=[(95.0, 40.0, 0.8), (210.0, 65.0, 0.5)])
    att = min(n, max(1, int(0.006 * rate)))
    sig[:att] *= np.linspace(0.0, 1.0, att)
    return sig * (0.42 * vel)


def _brushes(seconds, rate, tempo=92.0, seed=12):
    n = int(round(seconds * rate))
    if n <= 0:
        return np.zeros(0, dtype=np.float64)
    rng = np.random.default_rng(seed)
    beat = 60.0 / tempo
    raw = _fft_filter(rng.standard_normal(n), rate, 2200.0, 9500.0)
    t = np.arange(n, dtype=np.float64) / rate
    # Continuous circular brush swish on quarter-note pulse
    swish = 0.028 * (0.45 + 0.55 * np.sin(np.pi * t / beat) ** 2) * raw
    # Swung brush tap accents (1, 2, 2-and-triplet, 3, 4)
    out = swish.copy()
    k = 0
    while k * beat < seconds:
        for off, gain, dec in ((0.0, 0.07, 0.035), (0.66, 0.045, 0.025)):
            ts = (k + off) * beat
            if ts < seconds:
                m = min(int(0.09 * rate), n - int(ts * rate))
                if m > 4:
                    env = np.exp(-np.arange(m) / (dec * rate))
                    tap = _fft_filter(rng.standard_normal(m), rate, 3400.0, 11000.0) * env
                    _add(out, gain * tap, ts, rate)
        k += 1
    return out


def _rain_bed(seconds, rate, level=0.018, seed=8):
    n = int(round(seconds * rate))
    if n <= 0:
        return np.zeros(0, dtype=np.float64)
    rng = np.random.default_rng(seed)
    bed = _fft_filter(rng.standard_normal(n), rate, 500.0, 5200.0)
    t = np.arange(n, dtype=np.float64) / rate
    mod = 0.8 + 0.2 * np.sin(2.0 * np.pi * 0.17 * t + 0.5)
    return bed * mod * level


def _hall_reverb(x, rate, rt60=1.8, wet=0.32, seed=99):
    n = x.size
    if n < 16 or wet <= 0.0:
        return x
    ir_n = min(int(rt60 * rate), max(int(0.6 * rate), n))
    rng = np.random.default_rng(seed)
    t = np.arange(ir_n, dtype=np.float64) / rate
    ir = rng.standard_normal(ir_n) * np.exp(-6.9 * t / rt60)
    ir = _fft_filter(ir, rate, 120.0, 3600.0)
    # Early reflection taps
    for d_ms, g in ((19, 0.45), (37, 0.35), (61, 0.28), (89, 0.22)):
        idx = int(d_ms * 0.001 * rate)
        if idx < ir_n:
            ir[idx] += g
    ir /= np.sqrt(np.sum(ir * ir) + 1e-12)
    m = 1 << int(np.ceil(np.log2(n + ir_n - 1)))
    rev = np.fft.irfft(np.fft.rfft(x, m) * np.fft.rfft(ir, m), m)[:n]
    return (1.0 - wet) * x + wet * rev


def _render_cue(shot, seconds, rate, anchor=None):
    n = int(round(seconds * rate))
    buf = np.zeros(n, dtype=np.float64)

    if shot == 8:
        # Sparse rain omen: 3 piano notes (motif fragment) + dark cello
        buf += _rain_bed(seconds, rate, level=0.014, seed=8)
        _add(buf, _bowed_string(38, seconds * 0.96, rate, vel=0.68, bright=0.22, attack=0.6, seed=81), 0.02, rate)
        _add(buf, _bowed_string(45, seconds * 0.72, rate, vel=0.26, bright=0.18, attack=0.9, seed=82), seconds * 0.2, rate)
        notes = (D_MIDI, D_MIDI + MOTIF[1], D_MIDI + MOTIF[3])  # D4, F4, E4
        times = (seconds * 0.14, seconds * 0.44, seconds * 0.70)
        for idx, (m, ts) in enumerate(zip(notes, times)):
            _add(buf, _piano(m, max(1.4, seconds - ts), rate, vel=0.52 - 0.05 * idx, seed=80 + idx), ts, rate)
        return _hall_reverb(buf, rate, rt60=2.4, wet=0.42, seed=8), 0.34

    if shot in (12, 13):
        # Wet asphalt jazz bass & brushes + smoky motif piano voicings
        buf += _rain_bed(seconds, rate, level=0.012, seed=shot)
        tempo = 88.0 if shot == 12 else 94.0
        beat = 60.0 / tempo
        buf += _brushes(seconds, rate, tempo=tempo, seed=shot + 100)
        walk = (38, 41, 43, 44, 45, 48, 47, 45) if shot == 12 else (43, 45, 46, 47, 45, 43, 41, 40)
        k = 0
        while k * beat < seconds:
            m = walk[k % len(walk)]
            _add(buf, _upright_bass(m, beat * 1.15, rate, vel=0.72 if k % 2 == 0 else 0.58, seed=shot * 10 + k), k * beat, rate)
            k += 1
        # Sparse jazz piano comping derived from motif
        voicing = (50, 53, 57, 60, 64) if shot == 12 else (53, 57, 59, 64)
        for c_i, c_beat in enumerate((0.5, 3.66, 6.5)):
            ts = c_beat * beat
            if ts < seconds:
                for j, m in enumerate(voicing):
                    _add(buf, _piano(m, 1.5, rate, vel=0.28, seed=shot * 20 + c_i * 7 + j), ts + j * 0.018, rate)
        return _hall_reverb(buf, rate, rt60=1.0, wet=0.22, seed=shot), 0.36

    if shot == 21:
        # Sinister connection: gritty tritone cello drone + darkened motif
        _add(buf, _bowed_string(38, seconds, rate, vel=0.75, bright=0.35, gritty=0.85, attack=0.4, seed=211), 0.0, rate)
        _add(buf, _bowed_string(44, seconds * 0.85, rate, vel=0.45, bright=0.42, gritty=0.95, attack=0.7, seed=212), seconds * 0.12, rate)
        _add(buf, _bowed_string(74, seconds * 0.65, rate, vel=0.18, bright=0.65, vib=0.007, attack=0.9, seed=213), seconds * 0.3, rate)
        dark_motif = (50, 51, 56, 49)  # D3, Eb3, Ab3, C#3
        step = max(0.35, seconds / 5.0)
        for i, m in enumerate(dark_motif):
            ts = 0.18 + i * step
            if ts < seconds:
                _add(buf, _piano(m, max(1.2, seconds - ts), rate, vel=0.58, seed=210 + i), ts, rate)
        return _hall_reverb(buf, rate, rt60=2.2, wet=0.38, seed=21), 0.38

    if shot == 26:
        # Brief grandeur: noble orchestral bloom + resonant motif
        chord = (38, 45, 50, 54, 57, 62)
        for i, m in enumerate(chord):
            _add(buf, _bowed_string(m, seconds * 0.95, rate, vel=0.42 if i < 2 else 0.32, bright=0.62, attack=min(0.45, seconds * 0.25), seed=260 + i), 0.0, rate)
        grand = (62, 69, 66, 74)  # D4, A4, F#4, D5
        step = max(0.22, seconds / 4.8)
        for i, m in enumerate(grand):
            ts = 0.08 + i * step
            if ts < seconds:
                _add(buf, _piano(m, max(1.1, seconds - ts), rate, vel=0.68, seed=265 + i), ts, rate)
        return _hall_reverb(buf, rate, rt60=2.1, wet=0.36, seed=26), 0.41

    if shot in (27, 28):
        # The room goes still on the name. Answer the spoken word with one
        # piano harmonic, leaving room for her echo. Resolve only on the reply.
        reveal = (seconds*.80 if anchor is None else anchor) if shot == 27 else seconds*.68
        for i, m in enumerate((38, 45, 52, 57)):
            _add(buf, _bowed_string(m, seconds*.99, rate, vel=.23, bright=.43, attack=1.35,
                                    seed=shot*10+i), .02*i, rate)
        t = np.arange(n)/rate
        if shot == 27:
            buf *= 1-.72*np.exp(-((t-reveal)/.86)**2)
            notes = [(reveal+.51,74,.29)]
        else:
            notes = [(seconds*.27,69,.19),(reveal+.18,74,.28),(reveal+.94,76,.21)]
        for i,(ts,m,vel) in enumerate(notes):
            if ts < seconds:
                _add(buf, _piano(m, max(1.8, seconds-ts), rate, vel=vel, seed=shot*30+i), ts, rate)
        return _hall_reverb(buf,rate,rt60=2.3,wet=.34,seed=shot), .23

    if shot in (29, 30):
        # Suspense / dread: pulsing dark cello ostinato + rising dissonant clusters
        pulse = 0.42 if shot == 29 else 0.30
        k = 0
        while k * pulse < seconds:
            m = 38 if (k % 4 != 3) else 39  # D2 -> Eb2 dread pulse
            _add(buf, _bowed_string(m, pulse * 0.92, rate, vel=0.55 + 0.15 * (shot == 30), bright=0.30, gritty=0.7, attack=0.05, seed=shot * 10 + k), k * pulse, rate)
            k += 1
        cluster = (56, 57, 63) if shot == 29 else (56, 62, 63, 68)
        for i, m in enumerate(cluster):
            _add(buf, _bowed_string(m, seconds * 0.85, rate, vel=0.22 + 0.08 * (shot == 30), bright=0.52, gritty=0.8, vib=0.008, attack=min(1.0, seconds * 0.4), seed=shot * 20 + i), seconds * 0.12, rate)
        pings = (74, 75, 68) if shot == 29 else (75, 74, 68, 63)
        step = max(0.35, seconds / (len(pings) + 1.0))
        for i, m in enumerate(pings):
            ts = 0.22 + i * step
            if ts < seconds:
                _add(buf, _piano(m, max(1.0, seconds - ts), rate, vel=0.44, seed=shot * 40 + i), ts, rate)
        return _hall_reverb(buf, rate, rt60=2.3, wet=0.40, seed=shot), 0.40

    if shot == 37:
        # Adventure resolution: warm triumphant D major strings + major motif cadence
        t_mid = seconds * 0.48
        # Subdominant Gmaj7 -> Dominant A -> Tonic D major warmth
        for i, m in enumerate((43, 50, 55, 59)):
            _add(buf, _bowed_string(m, t_mid + 0.25, rate, vel=0.34, bright=0.58, attack=0.35, seed=370 + i), 0.0, rate)
        for i, m in enumerate((38, 45, 50, 54, 57, 62)):
            _add(buf, _bowed_string(m, seconds - t_mid + 0.1, rate, vel=0.40 if i < 2 else 0.34, bright=0.68, attack=0.4, seed=380 + i), t_mid - 0.1, rate)
        melody = (62, 66, 69, 76, 74)  # Major resolution of motif: D4, F#4, A4, E5, D5
        step = max(0.28, seconds / 6.2)
        for i, m in enumerate(melody):
            ts = 0.12 + i * step
            if ts < seconds:
                _add(buf, _piano(m, max(1.6, seconds - ts), rate, vel=0.64 + 0.04 * (i == 4), seed=390 + i), ts, rate)
        return _hall_reverb(buf, rate, rt60=2.2, wet=0.36, seed=37), 0.42

    return buf, 0.0


def score(shot, seconds, rate=44100, *, anchor=None):
    """Return mono float64 array of length round(seconds * rate) with peak <= 0.45."""
    n = int(round(seconds * rate))
    if n <= 0:
        return np.zeros(0, dtype=np.float64)
    try:
        shot_id = int(shot)
    except (TypeError, ValueError):
        return np.zeros(n, dtype=np.float64)

    y, target_peak = _render_cue(shot_id, float(seconds), int(rate), anchor)
    if target_peak <= 0.0:
        return np.zeros(n, dtype=np.float64)

    # Smooth edge fades to avoid clicks
    fade_in = min(n // 4, max(1, int(0.015 * rate)))
    fade_out = min(n // 3, max(1, int(0.08 * rate)))
    y[:fade_in] *= np.linspace(0.0, 1.0, fade_in)
    y[-fade_out:] *= np.linspace(1.0, 0.0, fade_out)

    # Normalize safely to target_peak (always <= 0.45)
    peak = float(np.max(np.abs(y)))
    if peak > 1e-12:
        y = y * (min(target_peak, 0.44) / peak)
    return np.ascontiguousarray(y, dtype=np.float64)
