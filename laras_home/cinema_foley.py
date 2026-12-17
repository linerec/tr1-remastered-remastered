import numpy as np


def heel_strikes(path,seconds):
    """Match stride_frame and the two foot plants in the 30-frame stride."""
    distance=0.
    next_heel=165.
    for a,b in zip(path,path[1:]):
        span=seconds*(b[0]-a[0])
        length=1024.*np.hypot(b[1]-a[1],b[2]-a[2])
        if span<=0 or length<=180.*span:
            continue
        while next_heel<=distance+length:
            yield seconds*a[0]+span*(next_heel-distance)/length
            next_heel+=330.
        distance+=length


def inn_steps(signal,shot,seconds,rate):
    """Render the walkers separately so either mark can change with the edit."""
    if shot.slate not in (14,15,16,18,19,33,36,37):
        return
    for host,path in enumerate((shot.path,shot.peer)):
        rng=np.random.default_rng(100*shot.slate+host)
        for step,when in enumerate(heel_strikes(path,seconds)):
            start=round(when*rate)
            n=min(len(signal)-start,round(.22*rate))
            if n<2:
                continue
            t=np.arange(n)/rate
            wet=shot.slate in (14,37)
            rug=shot.slate in (15,19,33)
            pitch=(93 if host else 128)*rng.uniform(.96,1.04)
            heel=np.sin(2*np.pi*(pitch*t+1.24*t**.55))*np.exp(-t*36)
            room=np.sin(2*np.pi*184*t)*np.exp(-t*23)
            noise=rng.standard_normal(n)
            toe=(t-.064).clip(0)
            scuff=noise*(np.exp(-t*123)+.34*(1-np.exp(-toe*380))*np.exp(-toe*38))
            if wet:
                scuff+=.26*np.diff(noise,prepend=0)*np.exp(-t*17)
            strength=(.045 if rug else .082)*(1.1 if host else 1.)*(.87 if step%2 else 1.)
            sound=strength*(heel+.29*room+(.17 if host else .25)*scuff)
            fade=min(n,rate//200)
            sound[-fade:]*=np.linspace(1.,0.,fade)
            signal[start:start+n]+=sound


def foley(shot, seconds, rate=44100):
    """Synthesize quiet physical mono foley audio for a given shot.

    Parameters
    ----------
    shot : int or str
        Shot identifier (active shots: 4, 10, 19, 23, 32, 37; others silent).
    seconds : float
        Duration in seconds.
    rate : int, optional
        Sample rate in Hz (default 44100).

    Returns
    -------
    numpy.ndarray
        1D float64 mono waveform of length round(seconds * rate) with peak <= 0.45.
    """
    n = max(0, int(round(float(seconds) * float(rate))))
    if n == 0 or rate <= 0:
        return np.zeros(0, dtype=np.float64)

    try:
        shot_id = int(str(shot).strip())
    except (TypeError, ValueError):
        shot_id = None

    if shot_id not in (4, 10, 19, 23, 32, 37):
        return np.zeros(n, dtype=np.float64)

    fs = float(rate)
    dur = n / fs
    out = np.zeros(n, dtype=np.float64)

    def place(buf, start_s, seg):
        if seg.size == 0:
            return
        i0 = int(round(start_s * fs))
        s0 = max(0, -i0)
        d0 = max(0, i0)
        count = min(seg.size - s0, buf.size - d0)
        if count > 0:
            buf[d0 : d0 + count] += seg[s0 : s0 + count]

    def fft_shape(sig, low_hz=None, high_hz=None, order=2, tilt=0.0):
        m = sig.size
        if m == 0:
            return sig
        pad = min(m, int(round(0.08 * fs)))
        n_fft = m + pad
        spec = np.fft.rfft(sig, n=n_fft)
        freqs = np.fft.rfftfreq(n_fft, d=1.0 / fs)
        gain = np.ones_like(freqs)
        if low_hz is not None and low_hz > 0.0:
            safe_f = np.maximum(freqs, 1e-6)
            gain /= np.sqrt(1.0 + (low_hz / safe_f) ** (2 * order))
            gain[0] = 0.0
        if high_hz is not None and high_hz > 0.0:
            gain /= np.sqrt(1.0 + (freqs / high_hz) ** (2 * order))
        if tilt != 0.0:
            gain *= (np.maximum(freqs, 20.0) / 100.0) ** tilt
            if low_hz is None:
                gain[0] = 0.0
        return np.fft.irfft(spec * gain, n=n_fft)[:m]

    def modal_sum(seg_s, freqs_hz, decays_s, amps, phases, attack_s=0.0008):
        m = max(1, int(round(seg_s * fs)))
        t = np.arange(m, dtype=np.float64) / fs
        f = np.asarray(freqs_hz, dtype=np.float64)[None, :]
        d = np.asarray(decays_s, dtype=np.float64)[None, :]
        a = np.asarray(amps, dtype=np.float64)[None, :]
        p = np.asarray(phases, dtype=np.float64)[None, :]
        wave = np.sin(2.0 * np.pi * t[:, None] * f + p)
        env = np.exp(-t[:, None] / np.maximum(d, 1e-5))
        if attack_s > 0.0:
            env *= 1.0 - np.exp(-t[:, None] / attack_s)
        return np.sum(wave * env * a, axis=1)

    def normalize_rms(sig):
        rms = float(np.sqrt(np.mean(sig * sig)))
        return sig / rms if rms > 1e-12 else sig

    def raindrop_glass(rng, gain):
        seg_s = 0.11
        m = max(1, int(round(seg_s * fs)))
        t = np.arange(m, dtype=np.float64) / fs

        # Tiny water-impact click and splash micro-burst
        click = fft_shape(rng.standard_normal(m), low_hz=2400.0, high_hz=9500.0, order=2)
        click = normalize_rms(click) * np.exp(-t / 0.0018) * 0.42
        splash = fft_shape(rng.standard_normal(m), low_hz=1800.0, high_hz=6200.0, order=2)
        splash = normalize_rms(splash) * np.exp(-t / 0.014) * (1.0 - np.exp(-t / 0.0015)) * 0.18

        # Meniscus micro-cavity upward chirp
        f_bub = rng.uniform(1650.0, 2350.0) * (1.0 + 0.45 * (1.0 - np.exp(-t / 0.010)))
        phase_bub = 2.0 * np.pi * np.cumsum(f_bub) / fs
        bubble = np.sin(phase_bub) * np.exp(-t / 0.0085) * (1.0 - np.exp(-t / 0.0005)) * 0.36

        # Localized windowpane glass modes
        jitter = rng.uniform(0.95, 1.05, size=5)
        freqs = np.array([510.0, 920.0, 1430.0, 2240.0, 3450.0]) * jitter
        decays = np.array([0.055, 0.042, 0.032, 0.022, 0.014]) * rng.uniform(0.88, 1.12, size=5)
        amps = np.array([0.22, 0.28, 0.24, 0.18, 0.11])
        phases = rng.uniform(0.0, 2.0 * np.pi, size=5)
        glass = modal_sum(seg_s, freqs, decays, amps, phases, attack_s=0.0006)

        drop = (click + splash + bubble + glass) * gain
        fade = max(1, min(m, int(round(0.01 * fs))))
        drop[-fade:] *= np.linspace(1.0, 0.0, fade)
        return drop

    def synth_shot_4():
        rng = np.random.default_rng(404)
        times = (1.25, 2.16, 3.07)
        gains = (0.19, 0.16, 0.21)
        for ts, g in zip(times, gains):
            place(out, ts, raindrop_glass(rng, g))

    def synth_shot_10():
        rng = np.random.default_rng(1010)
        half_n = n // 2
        if half_n < 8:
            return
        half_s = half_n / fs

        # Intermittent word-like writing bursts inside [0, 0.5 * seconds]
        env_scratch = np.zeros(half_n, dtype=np.float64)
        env_bright = np.zeros(half_n, dtype=np.float64)
        env_body = np.zeros(half_n, dtype=np.float64)

        t_cur = min(0.18, 0.08 * half_s)
        t_end = half_s * 0.96
        while t_cur < t_end - 0.08:
            burst_s = float(rng.uniform(0.28, 0.78))
            burst_end = min(t_cur + burst_s, t_end)
            st = t_cur
            stroke_idx = 0
            while st < burst_end - 0.03:
                dur_s = float(rng.uniform(0.045, 0.105))
                if st + dur_s > burst_end:
                    break
                i0 = int(round(st * fs))
                m = max(4, int(round(dur_s * fs)))
                i1 = min(half_n, i0 + m)
                m = i1 - i0
                if m >= 4:
                    u = np.linspace(0.0, 1.0, m, endpoint=False)
                    shape = np.sin(np.pi * u) ** 1.15 * (0.75 + 0.5 * (1.0 - u))
                    amp = float(rng.uniform(0.55, 1.0))
                    # Alternate warmer downstrokes and crisper upstrokes
                    if stroke_idx % 2 == 0:
                        env_scratch[i0:i1] += shape * amp
                        env_bright[i0:i1] += shape * amp * 0.35
                    else:
                        env_scratch[i0:i1] += shape * amp * 0.65
                        env_bright[i0:i1] += shape * amp * 0.85
                    env_body[i0:i1] += np.sin(np.pi * u) * amp * 0.45
                st += dur_s + float(rng.uniform(0.012, 0.045))
                stroke_idx += 1
            t_cur = burst_end + float(rng.uniform(0.22, 0.65))

        if np.max(env_scratch) <= 0.0 and np.max(env_bright) <= 0.0:
            return

        mid_band = normalize_rms(fft_shape(rng.standard_normal(half_n), low_hz=1900.0, high_hz=4800.0, order=2))
        hi_band = normalize_rms(fft_shape(rng.standard_normal(half_n), low_hz=3600.0, high_hz=8200.0, order=2))
        body_band = normalize_rms(fft_shape(rng.standard_normal(half_n), low_hz=320.0, high_hz=1100.0, order=2))

        pen = 0.048 * env_scratch * mid_band + 0.035 * env_bright * hi_band + 0.020 * env_body * body_band
        fade = max(1, min(half_n, int(round(0.03 * fs))))
        pen[-fade:] *= np.linspace(1.0, 0.0, fade)
        out[:half_n] += pen

    def synth_shot_19():
        rng = np.random.default_rng(1919)

        # 1) Dry leather stick-slip creak at 8.35s
        creak_s = 0.56
        m_c = max(8, int(round(creak_s * fs)))
        tc = np.arange(m_c, dtype=np.float64) / fs
        # Organic sweeping stick-slip pulse rate
        rate_hz = (
            48.0
            + 28.0 * np.sin(2.0 * np.pi * tc / 0.48)
            - 16.0 * (tc / creak_s)
            + 9.0 * np.sin(2.0 * np.pi * tc / 0.17 + 0.7)
        )
        rate_hz = np.maximum(rate_hz, 24.0)
        cycles = np.cumsum(rate_hz) / fs
        imp_mask = np.diff(np.floor(cycles), prepend=0.0) > 0.0
        macro_env = (1.0 - np.exp(-tc / 0.045)) * np.exp(-((tc - 0.18) / 0.22) ** 2)
        fade_c = max(1, min(m_c, int(round(0.05 * fs))))
        macro_env[-fade_c:] *= np.linspace(1.0, 0.0, fade_c)

        impulses = np.zeros(m_c, dtype=np.float64)
        n_imp = int(np.sum(imp_mask))
        impulses[imp_mask] = rng.uniform(0.65, 1.25, size=n_imp) * macro_env[imp_mask]

        ir_s = 0.06
        m_ir = max(4, int(round(ir_s * fs)))
        ir_freqs = np.array([170.0, 325.0, 560.0, 990.0, 1680.0, 2650.0])
        ir_decays = np.array([0.028, 0.022, 0.017, 0.012, 0.009, 0.006])
        ir_amps = np.array([0.36, 0.44, 0.34, 0.22, 0.13, 0.07])
        ir_phases = np.array([0.0, 0.9, 1.7, 0.4, 2.3, 1.1])
        leather_ir = modal_sum(ir_s, ir_freqs, ir_decays, ir_amps, ir_phases, attack_s=0.0004)

        n_conv = m_c + m_ir - 1
        creak_body = np.fft.irfft(np.fft.rfft(impulses, n=n_conv) * np.fft.rfft(leather_ir, n=n_conv), n=n_conv)[:m_c]
        rub_noise = normalize_rms(fft_shape(rng.standard_normal(m_c), low_hz=700.0, high_hz=3200.0, order=2))
        creak = creak_body * 0.15 + rub_noise * macro_env * 0.028
        place(out, 8.35, creak)

        # 2) Water drop in bucket at 9.15s
        drop_s = 0.32
        m_d = max(8, int(round(drop_s * fs)))
        td = np.arange(m_d, dtype=np.float64) / fs

        plop = normalize_rms(fft_shape(rng.standard_normal(m_d), low_hz=900.0, high_hz=3400.0, order=2))
        plop *= np.exp(-td / 0.0022) * 0.14

        # Minnaert bubble upward chirp
        f_chirp = 610.0 + 820.0 * (1.0 - np.exp(-td / 0.026))
        phase_chirp = 2.0 * np.pi * np.cumsum(f_chirp) / fs
        bubble = np.sin(phase_chirp) * np.exp(-td / 0.017) * (1.0 - np.exp(-td / 0.0008)) * 0.52

        # Hollow bucket enclosure and wall modes
        b_freqs = np.array([248.0, 435.0, 725.0, 1150.0, 1690.0])
        b_decays = np.array([0.135, 0.115, 0.085, 0.058, 0.036])
        b_amps = np.array([0.14, 0.19, 0.13, 0.08, 0.045])
        b_phases = np.array([0.2, 1.4, 2.5, 0.7, 1.9])
        bucket_ring = modal_sum(drop_s, b_freqs, b_decays, b_amps, b_phases, attack_s=0.0012)

        drop_bucket = (plop + bubble + bucket_ring) * 0.34
        fade_d = max(1, min(m_d, int(round(0.02 * fs))))
        drop_bucket[-fade_d:] *= np.linspace(1.0, 0.0, fade_d)
        place(out, 9.15, drop_bucket)

    def synth_shot_23():
        rng = np.random.default_rng(2323)

        # Thin paper. Let the amount register in silence, then snap the
        # edge on release. Times follow the wrist and the landing in Home.
        def paper(start, length, volume, high, attack):
            t = np.arange(max(2,round(length*fs)))/fs
            air = normalize_rms(fft_shape(rng.standard_normal(t.size), low_hz=720, high_hz=high))
            envelope = (1-np.exp(-t/attack))*np.exp(-5*t/length)
            flutter = .76+.24*np.cos(2*np.pi*(19*t+35*t*t))
            place(out,start,volume*air*envelope*flutter)

        paper(1.08, .46, .054, 4900, .024)
        paper(1.32, .21, .037, 6400, .006)
        paper(2.21, .28, .036, 5800, .017)
        paper(5.36, .38, .081, 4300, .032)
        paper(5.635, .14, .16, 7900, .002)
        paper(5.68, .40, .084, 5400, .012)
        paper(6.12, .27, .039, 3500, .009)
        paper(6.84, .21, .13, 7100, .002)
        paper(6.88, .29, .055, 3800, .011)
        desk = modal_sum(.12, [158.,353.,820.], [.026,.013,.006], [.059,.027,.014],
                         [0.,.5,1.], attack_s=.001)
        place(out,6.85,desk)

    def synth_shot_32():
        rng = np.random.default_rng(3232)
        t_close = min(0.82 * dur, max(0.22 * dur, dur - 0.65))

        # 1) Subtle lid-hinge air sweep leading into closure
        sweep_s = 0.14
        m_s = max(4, int(round(sweep_s * fs)))
        ts = np.arange(m_s, dtype=np.float64) / fs
        u_s = ts / sweep_s
        sweep = normalize_rms(fft_shape(rng.standard_normal(m_s), low_hz=280.0, high_hz=1500.0, order=2))
        sweep *= (u_s ** 2.0) * np.sin(np.pi * np.minimum(u_s, 1.0)) * 0.025
        place(out, t_close - sweep_s, sweep)

        # 2) Main chassis shut thud + rubber-bumper/latch snap
        shut_s = 0.09
        m_c = max(4, int(round(shut_s * fs)))
        tc = np.arange(m_c, dtype=np.float64) / fs
        c_freqs = np.array([98.0, 185.0, 355.0, 1140.0, 2420.0, 4250.0])
        c_decays = np.array([0.036, 0.024, 0.016, 0.009, 0.006, 0.004])
        c_amps = np.array([0.34, 0.28, 0.16, 0.19, 0.15, 0.09])
        c_phases = np.array([0.1, 1.2, 2.1, 0.6, 1.8, 0.4])
        shut = modal_sum(shut_s, c_freqs, c_decays, c_amps, c_phases, attack_s=0.0005)
        clack = normalize_rms(fft_shape(rng.standard_normal(m_c), low_hz=700.0, high_hz=5500.0, order=2))
        clack *= np.exp(-tc / 0.0022) * 0.22
        place(out, t_close, (shut + clack) * 0.34)

        # 3) Tiny secondary latch/bezel settle click
        settle = modal_sum(
            0.035,
            np.array([150.0, 1380.0, 3050.0]),
            np.array([0.015, 0.006, 0.004]),
            np.array([0.16, 0.14, 0.09]),
            np.array([0.5, 1.7, 2.8]),
            attack_s=0.0004,
        )
        place(out, t_close + 0.038, settle * 0.18)

    def synth_shot_37():
        rng = np.random.default_rng(3737)
        t = np.arange(n, dtype=np.float64) / fs
        u = t / max(dur, 1e-6)

        # Multiple delayed pressure-wave swells from distant lightning channel
        centers = np.array([0.24, 0.38, 0.56, 0.72])
        rises = np.array([0.055, 0.070, 0.095, 0.110])
        decays = np.array([0.16, 0.21, 0.26, 0.22])
        weights = np.array([0.55, 1.00, 0.78, 0.45])

        env = np.zeros(n, dtype=np.float64)
        for c, r, d, w in zip(centers, rises, decays, weights):
            dt = u - c
            swell = np.where(dt >= 0.0, np.exp(-dt / d), np.exp(-((dt / r) ** 2)))
            env += w * swell

        # Smooth entry and exit inside shot 37
        edge_in = np.minimum(1.0, u / 0.10)
        edge_out = np.minimum(1.0, np.maximum(0.0, (0.98 - u) / 0.14))
        env *= edge_in * edge_out
        peak_env = float(np.max(env))
        if peak_env > 1e-12:
            env /= peak_env

        sub_rumble = normalize_rms(fft_shape(rng.standard_normal(n), low_hz=22.0, high_hz=95.0, order=3, tilt=-0.7))
        mid_roll = normalize_rms(fft_shape(rng.standard_normal(n), low_hz=55.0, high_hz=210.0, order=3, tilt=-0.6))
        thunder = (0.065 * sub_rumble + 0.035 * mid_roll) * env
        out[:] += thunder

    handlers = {
        4: synth_shot_4,
        10: synth_shot_10,
        19: synth_shot_19,
        23: synth_shot_23,
        32: synth_shot_32,
        37: synth_shot_37,
    }
    handlers[shot_id]()

    peak = float(np.max(np.abs(out)))
    if peak > 0.45:
        out *= 0.45 / peak
    return out
