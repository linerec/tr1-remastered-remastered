#!/usr/bin/env python3
"""Synthesize all Lara's Home sounds from scratch (numpy only, fixed seeds).

Usage:
    python homesound.py [out_dir] [--only name1,name2]
"""

import argparse
import math
import os
import struct
import sys
import time
import numpy as np

SR_HI = 44100
SR_LO = 22050
SPB = 1017  # Samples per block for Microsoft IMA ADPCM (blockAlign 1024 stereo, 512 mono)

IMA_STEP_TABLE = np.array([
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
], dtype=np.int32)

IMA_INDEX_TABLE = np.array([
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
], dtype=np.int32)


# ---------------------------------------------------------------------------
# WAV I/O: PCM16 and Microsoft IMA ADPCM (format 0x0011)
# ---------------------------------------------------------------------------

def float_to_pcm16(audio, rng=None):
    """Convert float64 [-1, 1] array (N, ch) to int16 with subtle TPDF dither."""
    if audio.ndim == 1:
        audio = audio[:, None]
    scaled = audio * 32767.0
    if rng is not None:
        dither = rng.uniform(-0.5, 0.5, size=scaled.shape) + rng.uniform(-0.5, 0.5, size=scaled.shape)
        scaled = scaled + dither
    return np.clip(np.rint(scaled), -32768, 32767).astype(np.int16)


def write_pcm16_wav(path, audio, sr, rng=None):
    """Write standard PCM16 WAV (format 0x0001)."""
    pcm = float_to_pcm16(audio, rng=rng)
    n_frames, ch = pcm.shape
    raw = pcm.astype("<i2").tobytes()
    block_align = ch * 2
    byte_rate = sr * block_align
    fmt_chunk = struct.pack("<4sIHHIIHH", b"fmt ", 16, 1, ch, sr, byte_rate, block_align, 16)
    data_chunk = struct.pack("<4sI", b"data", len(raw)) + raw
    riff = struct.pack("<4sI4s", b"RIFF", 4 + len(fmt_chunk) + len(data_chunk), b"WAVE")
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "wb") as f:
        f.write(riff)
        f.write(fmt_chunk)
        f.write(data_chunk)
    return len(riff) + len(fmt_chunk) + len(data_chunk)


def encode_ima_adpcm_bytes(pcm_i16):
    """Encode int16 (N, ch) into Microsoft WAV IMA ADPCM blocks (wSamplesPerBlock=1017).

    Returns (data_bytes, block_align, samples_per_block, n_frames).
    """
    if pcm_i16.ndim == 1:
        pcm_i16 = pcm_i16[:, None]
    n_frames, ch = pcm_i16.shape
    n_blocks = (n_frames + SPB - 1) // SPB
    padded_len = n_blocks * SPB
    if padded_len > n_frames:
        pad = np.repeat(pcm_i16[-1:, :], padded_len - n_frames, axis=0)
        samples = np.concatenate([pcm_i16, pad], axis=0).astype(np.int32)
    else:
        samples = pcm_i16.astype(np.int32)
    blocks = samples.reshape(n_blocks, SPB, ch)

    pred = blocks[:, 0, :].copy()
    # Estimate initial step index per block from first few sample deltas
    init_delta = np.mean(np.abs(blocks[:, 1:5, :] - blocks[:, 0:4, :]), axis=1)
    idx = np.clip(np.searchsorted(IMA_STEP_TABLE, init_delta.astype(np.int32)), 0, 88).astype(np.int32)
    init_idx = idx.copy()

    n_coded = SPB - 1  # 1016
    codes = np.empty((n_blocks, n_coded, ch), dtype=np.uint8)

    for i in range(n_coded):
        target = blocks[:, i + 1, :]
        delta = target - pred
        neg = delta < 0
        ad = np.where(neg, -delta, delta)
        step = IMA_STEP_TABLE[idx]

        c = np.where(neg, 8, 0)
        diff = step >> 3

        b4 = ad >= step
        c = np.where(b4, c | 4, c)
        ad = np.where(b4, ad - step, ad)
        diff = np.where(b4, diff + step, diff)

        s2 = step >> 1
        b2 = ad >= s2
        c = np.where(b2, c | 2, c)
        ad = np.where(b2, ad - s2, ad)
        diff = np.where(b2, diff + s2, diff)

        s4 = step >> 2
        b1 = ad >= s4
        c = np.where(b1, c | 1, c)
        diff = np.where(b1, diff + s4, diff)

        pred = np.where(neg, pred - diff, pred + diff)
        pred = np.clip(pred, -32768, 32767)
        idx = np.clip(idx + IMA_INDEX_TABLE[c], 0, 88)
        codes[:, i, :] = c.astype(np.uint8)

    # Pack headers (4 bytes per channel) + body (127 words of 4*ch bytes)
    words_per_block = n_coded // 8  # 127
    block_align = 4 * ch + words_per_block * 4 * ch  # 512 mono, 1024 stereo
    out = np.zeros((n_blocks, block_align), dtype=np.uint8)

    p0 = blocks[:, 0, :]
    for c in range(ch):
        off = 4 * c
        u16 = p0[:, c] & 0xFFFF
        out[:, off] = (u16 & 0xFF).astype(np.uint8)
        out[:, off + 1] = ((u16 >> 8) & 0xFF).astype(np.uint8)
        out[:, off + 2] = init_idx[:, c].astype(np.uint8)
        out[:, off + 3] = 0

    # Pack 8 nibbles -> 4 bytes per channel per word, low nibble first
    # codes shape: (n_blocks, words_per_block, 8, ch)
    c4 = codes.reshape(n_blocks, words_per_block, 4, 2, ch)
    packed = (c4[:, :, :, 0, :] | (c4[:, :, :, 1, :] << 4)).astype(np.uint8)
    # Transpose to (n_blocks, words_per_block, ch, 4)
    body = packed.transpose(0, 1, 3, 2).reshape(n_blocks, words_per_block * 4 * ch)
    out[:, 4 * ch:] = body
    return out.tobytes(), block_align, SPB, n_frames


def decode_ima_adpcm_bytes(data, ch, block_align, spb, n_frames):
    """Vectorized Microsoft WAV IMA ADPCM decoder -> int16 (n_frames, ch)."""
    n_blocks = len(data) // block_align
    raw = np.frombuffer(data[:n_blocks * block_align], dtype=np.uint8).reshape(n_blocks, block_align)
    pred = np.zeros((n_blocks, ch), dtype=np.int32)
    idx = np.zeros((n_blocks, ch), dtype=np.int32)
    for c in range(ch):
        off = 4 * c
        v = raw[:, off].astype(np.int32) | (raw[:, off + 1].astype(np.int32) << 8)
        pred[:, c] = np.where(v >= 32768, v - 65536, v)
        idx[:, c] = np.clip(raw[:, off + 2].astype(np.int32), 0, 88)

    body = raw[:, 4 * ch:]
    words_per_block = body.shape[1] // (4 * ch)
    words = body.reshape(n_blocks, words_per_block, ch, 4)
    nib = np.empty((n_blocks, words_per_block, ch, 8), dtype=np.int32)
    nib[:, :, :, 0::2] = words & 0x0F
    nib[:, :, :, 1::2] = (words >> 4) & 0x0F
    nib = nib.transpose(0, 1, 3, 2).reshape(n_blocks, words_per_block * 8, ch)

    out = np.empty((n_blocks, spb, ch), dtype=np.int32)
    out[:, 0, :] = pred
    for i in range(spb - 1):
        code = nib[:, i, :]
        step = IMA_STEP_TABLE[idx]
        diff = step >> 3
        diff += np.where((code & 4) != 0, step, 0)
        diff += np.where((code & 2) != 0, step >> 1, 0)
        diff += np.where((code & 1) != 0, step >> 2, 0)
        pred = np.where((code & 8) != 0, pred - diff, pred + diff)
        pred = np.clip(pred, -32768, 32767)
        idx = np.clip(idx + IMA_INDEX_TABLE[code], 0, 88)
        out[:, i + 1, :] = pred

    return out.reshape(n_blocks * spb, ch)[:n_frames].astype(np.int16)


def write_ima_adpcm_wav(path, audio, sr, rng=None):
    """Write Microsoft IMA ADPCM WAV (0x0011) with fact chunk and return (size_bytes, snr_db, max_err)."""
    pcm = float_to_pcm16(audio, rng=rng)
    n_frames, ch = pcm.shape
    raw, block_align, spb, n_frames = encode_ima_adpcm_bytes(pcm)
    avg_bps = (sr * block_align) // spb
    fmt_chunk = struct.pack("<4sIHHIIHHHH", b"fmt ", 20, 0x0011, ch, sr, avg_bps, block_align, 4, 2, spb)
    fact_chunk = struct.pack("<4sII", b"fact", 4, n_frames)
    data_chunk = struct.pack("<4sI", b"data", len(raw)) + raw
    riff = struct.pack("<4sI4s", b"RIFF", 4 + len(fmt_chunk) + len(fact_chunk) + len(data_chunk), b"WAVE")
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "wb") as f:
        f.write(riff)
        f.write(fmt_chunk)
        f.write(fact_chunk)
        f.write(data_chunk)

    dec = decode_ima_adpcm_bytes(raw, ch, block_align, spb, n_frames)
    err = dec.astype(np.float64) - pcm.astype(np.float64)
    sig_pow = float(np.mean(pcm.astype(np.float64) ** 2)) + 1e-12
    err_pow = float(np.mean(err ** 2)) + 1e-12
    snr_db = 10.0 * math.log10(sig_pow / err_pow)
    err_dbfs = 10.0 * math.log10(err_pow / (32768.0 ** 2))
    max_err = int(np.max(np.abs(err)))
    total_sz = len(riff) + len(fmt_chunk) + len(fact_chunk) + len(data_chunk)
    return total_sz, snr_db, err_dbfs, max_err


def measure_adpcm_error(audio, sr, rng=None):
    """Measure IMA ADPCM round-trip SNR and noise floor without writing a file."""
    pcm = float_to_pcm16(audio, rng=rng)
    n_frames, ch = pcm.shape
    raw, block_align, spb, n_frames = encode_ima_adpcm_bytes(pcm)
    dec = decode_ima_adpcm_bytes(raw, ch, block_align, spb, n_frames)
    err = dec.astype(np.float64) - pcm.astype(np.float64)
    sig_pow = float(np.mean(pcm.astype(np.float64) ** 2)) + 1e-12
    err_pow = float(np.mean(err ** 2)) + 1e-12
    snr_db = 10.0 * math.log10(sig_pow / err_pow)
    err_dbfs = 10.0 * math.log10(err_pow / (32768.0 ** 2))
    max_err = int(np.max(np.abs(err)))
    return snr_db, err_dbfs, max_err


def self_test_adpcm():
    """Verify vectorized IMA ADPCM codec against a reference scalar decoder."""
    rng = np.random.default_rng(1234)
    t = np.arange(SPB * 2) / 44100.0
    sig = np.stack([
        0.5 * np.sin(2 * math.pi * 440 * t) + 0.1 * rng.standard_normal(len(t)),
        0.4 * np.sin(2 * math.pi * 660 * t + 0.7) + 0.1 * rng.standard_normal(len(t)),
    ], axis=1)
    pcm = float_to_pcm16(sig)
    raw, align, spb, n_frames = encode_ima_adpcm_bytes(pcm)
    dec_vec = decode_ima_adpcm_bytes(raw, 2, align, spb, n_frames)

    # Scalar reference decoder for block 0
    dec_ref = np.zeros((spb, 2), dtype=np.int16)
    pred = [0, 0]
    idx = [0, 0]
    for c in range(2):
        p, ix, _ = struct.unpack_from("<hBB", raw, 4 * c)
        pred[c] = p
        idx[c] = ix
        dec_ref[0, c] = p
    pos = 8
    sample_i = 1
    while sample_i < spb:
        for c in range(2):
            for b in range(4):
                byte = raw[pos]
                pos += 1
                for shift in (0, 4):
                    code = (byte >> shift) & 0x0F
                    step = int(IMA_STEP_TABLE[idx[c]])
                    diff = step >> 3
                    if code & 4:
                        diff += step
                    if code & 2:
                        diff += step >> 1
                    if code & 1:
                        diff += step >> 2
                    pred[c] = pred[c] - diff if (code & 8) else pred[c] + diff
                    pred[c] = max(-32768, min(32767, pred[c]))
                    idx[c] = max(0, min(88, idx[c] + int(IMA_INDEX_TABLE[code])))
                    si = sample_i + b * 2 + (shift // 4)
                    if si < spb:
                        dec_ref[si, c] = pred[c]
        sample_i += 8

    assert np.array_equal(dec_vec[:spb], dec_ref), "Vectorized ADPCM decoder differs from scalar reference!"


# ---------------------------------------------------------------------------
# DSP Utilities (pure numpy, circularly periodic where needed)
# ---------------------------------------------------------------------------

def align_loop_len(seconds, sr, spb=SPB):
    """Choose loop frame count as a 5-smooth multiple of spb for fast exact FFTs and clean ADPCM blocks."""
    target = max(1, int(round(seconds * sr / spb)))
    best = target
    best_err = 1e9
    # Enumerate 5-smooth numbers (2^a * 3^b * 5^c) near target
    a = 1
    while a <= target * 2:
        b = a
        while b <= target * 2:
            c = b
            while c <= target * 2:
                err = abs(c - target)
                if err < best_err:
                    best_err = err
                    best = c
                c *= 5
            b *= 3
        a *= 2
    return best * spb


def fft_filter(x, sr, response_fn):
    """Apply zero-phase frequency response to 1D or 2D (N, ch) array via FFT (circular)."""
    is_1d = (x.ndim == 1)
    arr = x[:, None] if is_1d else x
    n = arr.shape[0]
    freqs = np.fft.rfftfreq(n, d=1.0 / sr)
    h = response_fn(freqs)
    out = np.empty_like(arr, dtype=np.float64)
    for c in range(arr.shape[1]):
        out[:, c] = np.fft.irfft(np.fft.rfft(arr[:, c]) * h, n=n)
    return out[:, 0] if is_1d else out


def lp_resp(f, fc, order=2):
    return 1.0 / np.sqrt(1.0 + (f / max(fc, 1e-3)) ** (2 * order))


def hp_resp(f, fc, order=2):
    f_safe = np.maximum(f, 1e-6)
    h = 1.0 / np.sqrt(1.0 + (fc / f_safe) ** (2 * order))
    h[0] = 0.0
    return h


def smooth_random_loop(n, sr, f_lo, f_hi, rng, slope=1.0):
    """Generate a C-infinity periodic zero-mean unit-std smooth random curve."""
    dur = n / float(sr)
    k_lo = max(1, int(math.floor(f_lo * dur)))
    k_hi = max(k_lo + 1, int(math.ceil(f_hi * dur)))
    spec = np.zeros(n // 2 + 1, dtype=np.complex128)
    ks = np.arange(k_lo, min(k_hi + 1, len(spec)))
    if len(ks) == 0:
        return np.zeros(n, dtype=np.float64)
    amps = 1.0 / ((ks / float(k_lo)) ** slope)
    # Soft cosine taper on upper edge
    taper = np.sin(math.pi * np.linspace(0.05, 0.95, len(ks)))
    amps *= taper
    phases = rng.uniform(0.0, 2.0 * math.pi, size=len(ks))
    spec[ks] = amps * np.exp(1j * phases)
    sig = np.fft.irfft(spec, n=n)
    std = float(np.std(sig))
    return sig / std if std > 1e-12 else sig


def add_circular(buf, start_idx, sig):
    """Add 1D or 2D signal into circular buffer buf starting at start_idx."""
    n = buf.shape[0]
    m = sig.shape[0]
    s = int(start_idx) % n
    if s + m <= n:
        buf[s:s + m] += sig
    else:
        first = n - s
        buf[s:] += sig[:first]
        rem = m - first
        if rem <= n:
            buf[:rem] += sig[first:]
        else:
            # Signal longer than buffer: fold completely
            pos = first
            while pos < m:
                chunk = min(n, m - pos)
                buf[:chunk] += sig[pos:pos + chunk]
                pos += chunk


def pan_stereo(mono, pan, sr, max_itd_s=0.00035):
    """Equal-power stereo pan in [-1, 1] with optional subtle natural ITD."""
    pan = max(-1.0, min(1.0, float(pan)))
    ang = (pan + 1.0) * 0.25 * math.pi
    gl, gr = math.cos(ang), math.sin(ang)
    delay_samps = int(round(abs(pan) * max_itd_s * sr))
    n = len(mono)
    out = np.zeros((n, 2), dtype=np.float64)
    if delay_samps == 0:
        out[:, 0] = mono * gl
        out[:, 1] = mono * gr
    elif pan > 0:
        out[:, 1] = mono * gr
        out[delay_samps:, 0] = mono[:-delay_samps] * gl
    else:
        out[:, 0] = mono * gl
        out[delay_samps:, 1] = mono[:-delay_samps] * gr
    return out


def compute_k_lufs(audio, sr):
    """Compute ITU-R BS.1770-4 K-weighted LUFS (approximate, exact in freq domain)."""
    if audio.ndim == 1:
        audio = audio[:, None]
    n = audio.shape[0]
    freqs = np.fft.rfftfreq(n, d=1.0 / sr)
    s = 1j * 2.0 * math.pi * freqs
    w1 = 2.0 * math.pi * 1681.974450955533
    q1 = 0.7071752369554196
    vh = 10.0 ** (3.999843853973347 / 20.0)
    vb = vh ** 0.4996667741545416
    h1 = (vh * s * s + (vb * w1 / q1) * s + w1 * w1) / (s * s + (w1 / q1) * s + w1 * w1)
    w2 = 2.0 * math.pi * 38.13547087602444
    q2 = 0.5003270373238773
    h2 = (s * s) / (s * s + (w2 / q2) * s + w2 * w2)
    h = h1 * h2
    ms_sum = 0.0
    for c in range(audio.shape[1]):
        y = np.fft.irfft(np.fft.rfft(audio[:, c]) * h, n=n)
        ms_sum += float(np.mean(y * y))
    return -0.691 + 10.0 * math.log10(max(ms_sum, 1e-12))


def scale_to_rms(audio, target_rms_db, peak_limit_db=-12.0):
    """Scale audio to target RMS dBFS while respecting peak_limit_db."""
    cur_rms = math.sqrt(float(np.mean(audio ** 2))) + 1e-12
    target_rms = 10.0 ** (target_rms_db / 20.0)
    out = audio * (target_rms / cur_rms)
    peak = float(np.max(np.abs(out)))
    max_peak = 10.0 ** (peak_limit_db / 20.0)
    if peak > max_peak and peak > 1e-12:
        out = out * (max_peak / peak)
    return out


def scale_to_lufs(audio, sr, target_lufs, peak_limit_db=-12.0):
    """Scale audio to target K-weighted LUFS while respecting peak_limit_db."""
    cur = compute_k_lufs(audio, sr)
    gain = 10.0 ** ((target_lufs - cur) / 20.0)
    out = audio * gain
    peak = float(np.max(np.abs(out)))
    max_peak = 10.0 ** (peak_limit_db / 20.0)
    if peak > max_peak and peak > 1e-12:
        out = out * (max_peak / peak)
    return out


def make_fdn_ir(sr, rt60=2.5, damp_hz=2800.0, ir_sec=5.0, early_taps=None, predelay_ms=18.0, seed=7):
    """Synthesize a stereo impulse response using an 8-channel Hadamard FDN with damping.

    Block-stepped by min_delay for exact sample-accurate FDN execution at C-like numpy speed.
    Returns stereo IR array of shape (N_ir, 2) and estimated RT60.
    """
    rng = np.random.default_rng(seed)
    n_ir = int(round(ir_sec * sr))
    # 8 mutually prime delay lengths in ms (spanning ~29..67 ms, scaled to sr)
    base_ms = [29.3, 33.7, 38.9, 43.1, 49.7, 55.3, 61.9, 68.3]
    delays = [int(round(ms * 0.001 * sr)) for ms in base_ms]
    # Make odd/distinct to avoid common factors
    for k in range(len(delays)):
        if delays[k] % 2 == 0:
            delays[k] += 1
    d_min = min(delays)
    d_max = max(delays)

    # 8x8 normalized Hadamard orthogonal mixing matrix
    H = np.array([[1.0]])
    for _ in range(3):
        H = np.block([[H, H], [H, -H]])
    H /= math.sqrt(8.0)

    # Per-line RT60 feedback gain and 1-pole low-pass damping coefficient
    gains = np.array([10.0 ** (-3.0 * (d / float(sr)) / rt60) for d in delays], dtype=np.float64)
    # 1-pole LPF: y[n] = (1-a)*x[n] + a*y[n-1], cutoff at damp_hz
    a_damp = math.exp(-2.0 * math.pi * damp_hz / sr)
    # Slightly different damping per line for natural modal density
    a_lines = np.clip(a_damp * rng.uniform(0.92, 1.06, size=8), 0.05, 0.97)

    # Ring buffers: store history for each line
    buf_len = d_max + d_min + 16
    lines = np.zeros((8, buf_len), dtype=np.float64)
    lp_state = np.zeros(8, dtype=np.float64)

    # Input injection: diffuse short burst at predelay to seed all 8 lines cleanly
    ir = np.zeros((n_ir, 2), dtype=np.float64)
    pd = int(round(predelay_ms * 0.001 * sr))

    # Build a short stereo excitation pulse (4 ms diffused noise burst for rich initial density)
    ex_len = min(d_min, int(0.004 * sr))
    ex = np.zeros((8, d_min), dtype=np.float64)
    for ch_i in range(8):
        env = np.hanning(ex_len)
        ex[ch_i, :ex_len] = rng.standard_normal(ex_len) * env * 0.35
        ex[ch_i, 0] += (1.0 if ch_i % 2 == 0 else -1.0) * 0.35

    # Output tap weights for L and R (positive low-end correlation + wide mid/high diffusion)
    w_l = np.array([1.0,  0.75,  0.90, -0.70,  0.85,  0.65, -0.75,  0.80]) / math.sqrt(8.0)
    w_r = np.array([0.80, -0.70,  0.85,  0.75,  0.90, -0.65,  0.80,  0.75]) / math.sqrt(8.0)

    write_pos = 0
    out_pos = pd
    first_block = True

    while out_pos < n_ir:
        step = min(d_min, n_ir - out_pos)
        # Read `step` samples from each delay line
        read_blk = np.empty((8, step), dtype=np.float64)
        for k in range(8):
            r0 = (write_pos - delays[k]) % buf_len
            if r0 + step <= buf_len:
                read_blk[k] = lines[k, r0:r0 + step]
            else:
                p1 = buf_len - r0
                read_blk[k, :p1] = lines[k, r0:]
                read_blk[k, p1:] = lines[k, :step - p1]

        # Write stereo output from read block
        ir[out_pos:out_pos + step, 0] += w_l @ read_blk
        ir[out_pos:out_pos + step, 1] += w_r @ read_blk

        # Mix via Hadamard matrix, apply per-line gain and 1-pole damping
        mixed = (H @ read_blk) * gains[:, None]
        if first_block:
            mixed[:, :step] += ex[:, :step]
            first_block = False

        # Apply 1-pole LPF along time axis (step samples, ~600 samples)
        # Fast exact recurrence in small inner loop over `step`? No, vectorized FFT or small chunk?
        # Since step ~ 600 and n_ir/step ~ 160, a tiny recurrence over 8 lines at once takes <15ms!
        # Even faster: filter with impulse response (a^n) via cumsum/geom or just 1D numpy loop over step:
        # Actually step*160 = 100k scalar iterations in Python is ~0.25s. Let's use exact power-series block LPF!
        # y[t] = (1-a) * sum_{j=0..t} a^(t-j) x[j] + a^(t+1) y[-1]  -> exact via FFT/convolve in 0.005s!
        damped = np.empty_like(mixed)
        idx_t = np.arange(step, dtype=np.float64)
        for k in range(8):
            ak = a_lines[k]
            pows = ak ** idx_t
            # Exact causal convolution with (1-a)*a^t
            kern = (1.0 - ak) * pows
            # Use numpy.convolve (implemented in C!)
            conv = np.convolve(mixed[k], kern)[:step]
            damped[k] = conv + (lp_state[k] * ak) * pows
            lp_state[k] = damped[k, -1]

        # Write damped block back to ring buffers
        if write_pos + step <= buf_len:
            lines[:, write_pos:write_pos + step] = damped
        else:
            p1 = buf_len - write_pos
            lines[:, write_pos:] = damped[:, :p1]
            lines[:, :step - p1] = damped[:, p1:]

        write_pos = (write_pos + step) % buf_len
        out_pos += step

    # Add early reflections if specified: list of (time_ms, gain_l, gain_r)
    if early_taps:
        for t_ms, gl, gr in early_taps:
            ti = int(round(t_ms * 0.001 * sr))
            if 0 <= ti < n_ir:
                ir[ti, 0] += gl
                ir[ti, 1] += gr

    # Smooth fade-out on final 5% of IR so truncation is zero-click
    fade_n = max(64, int(0.06 * n_ir))
    ir[-fade_n:] *= np.linspace(1.0, 0.0, fade_n)[:, None] ** 2

    # Gentle DC block + realistic acoustic low-frequency mono convergence (<240 Hz in-phase)
    ir = fft_filter(ir, sr, lambda f: hp_resp(f, 35.0, order=2))
    ir_mid = 0.5 * (ir[:, 0] + ir[:, 1])
    ir_side = 0.5 * (ir[:, 0] - ir[:, 1])
    ir_side = fft_filter(ir_side, sr, lambda f: hp_resp(f, 240.0, order=2))
    ir[:, 0] = ir_mid + ir_side
    ir[:, 1] = ir_mid - ir_side
    ir_energy = math.sqrt(float(np.sum(ir ** 2)) / 2.0)
    if ir_energy > 1e-12:
        ir /= ir_energy

    # Measure actual RT60 via Schroeder backward integration of diffuse tail
    mono_ir = ir.mean(axis=1)
    start_m = int(round((predelay_ms + 30.0) * 0.001 * sr))
    tail = mono_ir[start_m:] ** 2
    edc = np.cumsum(tail[::-1])[::-1]
    edc_db = 10.0 * np.log10(np.maximum(edc / max(edc[0], 1e-30), 1e-12))
    t_axis = np.arange(len(edc)) / float(sr)
    mask = (edc_db <= -5.0) & (edc_db >= -30.0)
    est_rt60 = rt60
    if np.sum(mask) > 10:
        slope, _ = np.polyfit(t_axis[mask], edc_db[mask], 1)
        if slope < -0.5:
            est_rt60 = -60.0 / slope

    return ir, est_rt60


def convolve_stereo_circular(audio, ir):
    """Circularly convolve stereo (N, 2) audio with stereo (M, 2) IR (perfect seamless loop)."""
    n = audio.shape[0]
    m = ir.shape[0]
    ir_pad = np.zeros((n, 2), dtype=np.float64)
    if m <= n:
        ir_pad[:m] = ir
    else:
        add_circular(ir_pad, 0, ir)
    out = np.empty_like(audio)
    for c in range(2):
        out[:, c] = np.fft.irfft(np.fft.rfft(audio[:, c]) * np.fft.rfft(ir_pad[:, c]), n=n)
    return out


def convolve_mono_linear(audio, ir):
    """Linearly convolve 1D audio with 1D IR, returning length len(audio)."""
    n = len(audio)
    m = len(ir)
    nfft = 1 << int(math.ceil(math.log2(n + m)))
    y = np.fft.irfft(np.fft.rfft(audio, n=nfft) * np.fft.rfft(ir, n=nfft), n=nfft)
    return y[:n]


# ---------------------------------------------------------------------------
# 1. wind.wav — Soft, warm countryside air + irregular gusts + light leaves
# ---------------------------------------------------------------------------

def synth_wind():
    rng = np.random.default_rng(101)
    sr = SR_HI
    n = align_loop_len(60.0, sr)

    def make_stereo_noise(corr_weight=0.52):
        common = rng.standard_normal(n)
        ind_l = rng.standard_normal(n)
        ind_r = rng.standard_normal(n)
        a = corr_weight
        b = math.sqrt(max(0.0, 1.0 - a * a))
        return np.stack([a * common + b * ind_l, a * common + b * ind_r], axis=1)

    # Smooth non-periodic master gust envelope (0.02 .. 0.14 Hz, slow rolling countryside air)
    g_core = smooth_random_loop(n, sr, 0.025, 0.13, rng, slope=1.25)
    g_slow = smooth_random_loop(n, sr, 0.016, 0.06, rng, slope=1.0)
    # Subtle L/R spatial breeze drift (~0.8 s phase offset + gentle cross-breeze)
    shift = int(0.85 * sr)
    g_l = 0.72 * g_core + 0.28 * g_slow + 0.18 * smooth_random_loop(n, sr, 0.04, 0.18, rng, slope=1.2)
    g_r = 0.72 * np.roll(g_core, shift) + 0.28 * np.roll(g_slow, -shift // 2) + 0.18 * smooth_random_loop(n, sr, 0.04, 0.18, rng, slope=1.2)
    # Soft positive gust strength in [0.18, 1.14] with natural ~7 dB calm-to-breeze swell
    gust_l = 0.18 + 0.96 * (1.0 / (1.0 + np.exp(-1.45 * g_l)))
    gust_r = 0.18 + 0.96 * (1.0 / (1.0 + np.exp(-1.45 * g_r)))
    gust = np.stack([gust_l, gust_r], axis=1)

    # Layer A: Warm base air bed (35..240 Hz, very stable and comforting)
    base = make_stereo_noise(corr_weight=0.70)
    base = fft_filter(base, sr, lambda f: hp_resp(f, 36.0, 2) * lp_resp(f, 230.0, 2))
    base_env = 0.42 + 0.58 * gust

    # Layer B: Broad overlapping wind bands (NO narrow resonant peaks -> ZERO whistling!)
    # Band 1: 90..380 Hz (body of gusts)
    b1 = make_stereo_noise(corr_weight=0.58)
    b1 = fft_filter(b1, sr, lambda f: hp_resp(f, 90.0, 2) * lp_resp(f, 380.0, 2))
    e1 = 0.20 + 0.96 * (gust ** 1.35)

    # Band 2: 220..860 Hz (air rush during gusts, slightly lagged by 0.35 s)
    b2 = make_stereo_noise(corr_weight=0.45)
    b2 = fft_filter(b2, sr, lambda f: hp_resp(f, 230.0, 2) * lp_resp(f, 860.0, 2))
    gust_lag = np.roll(gust, int(0.35 * sr), axis=0)
    e2 = 0.08 + 0.90 * (np.clip(gust_lag - 0.22, 0.0, 2.0) ** 1.65)

    # Band 3: 550..1850 Hz (airy mid-band breath during gusts)
    b3 = make_stereo_noise(corr_weight=0.36)
    b3 = fft_filter(b3, sr, lambda f: hp_resp(f, 560.0, 2) * lp_resp(f, 1850.0, 2))
    gust_lag2 = np.roll(gust, int(0.55 * sr), axis=0)
    e3 = 0.04 + 0.68 * (np.clip(gust_lag2 - 0.30, 0.0, 2.0) ** 1.75)

    # Layer C1: Leaf rustle following gusts (800..2200 Hz)
    # Fine natural flutter modulation (3..12 Hz) gives organic rustling leaves, never static hiss
    leaves = make_stereo_noise(corr_weight=0.26)
    leaves = fft_filter(leaves, sr, lambda f: hp_resp(f, 820.0, 2) * lp_resp(f, 2150.0, 3))
    flut_l = 0.50 + 0.50 * np.clip(0.5 + 0.38 * smooth_random_loop(n, sr, 2.5, 11.5, rng, slope=0.8), 0.0, 1.35)
    flut_r = 0.50 + 0.50 * np.clip(0.5 + 0.38 * smooth_random_loop(n, sr, 2.5, 11.5, rng, slope=0.8), 0.0, 1.35)
    # Independent tree-patch slow drift so rustling shifts subtly left/right
    patch_l = 0.35 + 0.65 * (1.0 / (1.0 + np.exp(-1.3 * smooth_random_loop(n, sr, 0.05, 0.22, rng))))
    patch_r = 0.35 + 0.65 * (1.0 / (1.0 + np.exp(-1.3 * smooth_random_loop(n, sr, 0.05, 0.22, rng))))
    leaf_env = np.stack([
        (np.clip(gust_lag[:, 0] - 0.22, 0.0, 2.0) ** 1.65) * flut_l * patch_l,
        (np.clip(gust_lag[:, 1] - 0.22, 0.0, 2.0) ** 1.65) * flut_r * patch_r,
    ], axis=1)

    # Layer C2: Soft dry-grass & open-air shimmer (2000..4600 Hz), strictly gust-driven (never constant hiss)
    grass = make_stereo_noise(corr_weight=0.22)
    grass = fft_filter(grass, sr, lambda f: hp_resp(f, 1950.0, 3) * lp_resp(f, 4400.0, 3))
    g_flut_l = 0.45 + 0.55 * np.clip(0.5 + 0.42 * smooth_random_loop(n, sr, 3.5, 14.0, rng, slope=0.75), 0.0, 1.4)
    g_flut_r = 0.45 + 0.55 * np.clip(0.5 + 0.42 * smooth_random_loop(n, sr, 3.5, 14.0, rng, slope=0.75), 0.0, 1.4)
    grass_env = np.stack([
        (np.clip(gust_lag[:, 0] - 0.24, 0.0, 2.0) ** 1.75) * g_flut_l * (0.4 + 0.6 * patch_r),
        (np.clip(gust_lag[:, 1] - 0.24, 0.0, 2.0) ** 1.75) * g_flut_r * (0.4 + 0.6 * patch_l),
    ], axis=1)

    # Normalize each band before mixing so relative balance matches real wind-in-grass spectrum
    def norm_rms(x):
        return x / (math.sqrt(float(np.mean(x * x))) + 1e-12)

    mix = (
        0.92 * norm_rms(base) * base_env
        + 0.78 * norm_rms(b1) * e1
        + 0.40 * norm_rms(b2) * e2
        + 0.40 * norm_rms(b3) * e3
        + 1.18 * norm_rms(leaves) * leaf_env
        + 0.60 * norm_rms(grass) * grass_env
    )

    # Clean sub-30 Hz cut and gentle open-air top roll-off above 5.4 kHz (keeps 800-2k ~6%, 2k-5k ~1.5%)
    mix = fft_filter(mix, sr, lambda f: hp_resp(f, 32.0, 2) * lp_resp(f, 5400.0, 3))

    # Master at -27.0 dBFS RMS with transparent soft ceiling below -12.0 dBFS
    cur_rms = math.sqrt(float(np.mean(mix ** 2))) + 1e-12
    mix = mix * (10.0 ** (-27.0 / 20.0) / cur_rms)
    # Soft tanh knee only on rare transient peaks above -13.8 dBFS (keeps peaks < -12 dBFS cleanly)
    ceil_lin = 10.0 ** (-12.2 / 20.0)
    knee = 10.0 ** (-14.0 / 20.0)
    ab = np.abs(mix)
    over = ab > knee
    if np.any(over):
        excess = (ab[over] - knee) / max(ceil_lin - knee, 1e-9)
        mix[over] = np.sign(mix[over]) * (knee + (ceil_lin - knee) * np.tanh(excess))
    # Tiny final RMS touch-up (within 0.1 dB of -27.0 dBFS, still below -12 dBFS peak)
    mix = scale_to_rms(mix, target_rms_db=-27.0, peak_limit_db=-12.1)
    return mix, sr


# ---------------------------------------------------------------------------
# 2. birds.wav — Sparse distant English countryside birds (wood pigeon & songbirds)
# ---------------------------------------------------------------------------

def synth_wood_pigeon(sr, rng, base_freq=520.0, repeats=2):
    """Synthesize a soft, distant English wood pigeon ('coo-COO-oo-coo, coo-coo')."""
    # Classic 5-syllable cadence: (start_s, dur_s, pitch_ratios, amp)
    # 1: short pickup, 2: long accented rise-fall, 3: medium fall, 4: short, 5: soft ending
    phrase_len = 1.65
    total_dur = repeats * phrase_len + 0.35
    n = int(round(total_dur * sr))
    sig = np.zeros(n, dtype=np.float64)

    syllables = [
        (0.00, 0.16, 0.90, 0.95, 0.55),
        (0.21, 0.34, 1.00, 1.13, 1.00),
        (0.58, 0.24, 1.04, 0.90, 0.72),
        (0.95, 0.16, 0.93, 0.98, 0.58),
        (1.16, 0.22, 0.96, 0.87, 0.65),
    ]

    for rep in range(repeats):
        t_off = rep * phrase_len + (0.02 if rep == 0 else rng.uniform(-0.03, 0.03))
        rep_gain = 1.0 if rep == 0 else rng.uniform(0.75, 0.92)
        for st, dur, r0, r1, amp in syllables:
            d = dur * rng.uniform(0.94, 1.06)
            m = int(round(d * sr))
            i0 = max(0, int(round((t_off + st) * sr)))
            if i0 + m > n:
                continue
            t = np.arange(m) / float(sr)
            u = t / d
            # Smooth arched pitch glide
            if amp >= 0.95:
                # Accented COO-oo: rises swiftly then droops gently
                f_inst = base_freq * (r0 + (r1 - r0) * np.sin(math.pi * (u ** 0.7)))
            else:
                f_inst = base_freq * (r0 + (r1 - r0) * (0.5 - 0.5 * np.cos(math.pi * u)))
            # Subtle warm coo flutter (~30 Hz tiny amplitude/pitch modulation)
            flutter = 1.0 + 0.012 * np.sin(2.0 * math.pi * 28.0 * t)
            phase = 2.0 * math.pi * np.cumsum(f_inst * flutter) / sr
            # Very soft flute/coo timbre (pure fundamental + faint 2nd harmonic + breath)
            tone = np.sin(phase) + 0.08 * np.sin(2.0 * phase + 0.4) + 0.02 * np.sin(3.0 * phase)
            # Soft rounded envelope (gentle attack/release)
            env = np.sin(math.pi * u) ** 1.15
            # Faint airy coo breath
            breath = rng.standard_normal(m)
            breath = fft_filter(breath, sr, lambda f: hp_resp(f, base_freq * 0.7, 2) * lp_resp(f, base_freq * 2.2, 2))
            breath /= (float(np.std(breath)) + 1e-9)
            sig[i0:i0 + m] += (tone + 0.045 * breath) * env * amp * rep_gain

    return sig


def synth_blackbird_phrase(sr, rng, base_freq=1850.0, n_notes=5):
    """Synthesize a distant mellow flute-like Eurasian blackbird song phrase."""
    # Authentic blackbird: rich, slow, low-pitched fluty intervals + soft ornamental ending
    ratios = [1.0, 1.15, 1.28, 1.38, 1.20, 0.92, 0.86, 1.08]
    cur_t = 0.0
    notes = []
    idx = int(rng.integers(0, 4))
    for k in range(n_notes):
        is_last = (k == n_notes - 1)
        dur = rng.uniform(0.18, 0.34) if not is_last else rng.uniform(0.24, 0.38)
        gap = rng.uniform(0.05, 0.16)
        r_start = ratios[idx % len(ratios)]
        idx += int(rng.choice([-2, -1, 1, 2]))
        r_end = ratios[idx % len(ratios)] if (is_last or rng.random() < 0.6) else r_start * rng.uniform(0.95, 1.07)
        amp = rng.uniform(0.60, 1.0) * (0.72 if is_last else 1.0)
        notes.append((cur_t, dur, base_freq * r_start, base_freq * r_end, amp, is_last))
        cur_t += dur + gap

    n = int(round((cur_t + 0.25) * sr))
    sig = np.zeros(n, dtype=np.float64)
    for st, dur, f0, f1, amp, is_last in notes:
        m = int(round(dur * sr))
        i0 = int(round(st * sr))
        if i0 + m >= n:
            continue
        t = np.arange(m) / float(sr)
        u = t / dur
        # Expressive curved pitch slur + subtle natural syrinx trill on final note
        f_inst = f0 + (f1 - f0) * (0.5 - 0.5 * np.cos(math.pi * (u ** 0.85)))
        if is_last:
            f_inst *= (1.0 + 0.024 * np.sin(2.0 * math.pi * 22.0 * t) * (u ** 1.4))
        else:
            f_inst *= (1.0 + 0.010 * np.sin(2.0 * math.pi * 7.5 * t))
        phase = 2.0 * math.pi * np.cumsum(f_inst) / sr
        tone = np.sin(phase) + 0.14 * np.sin(2.0 * phase + 0.35) + 0.03 * np.sin(3.0 * phase)
        # Soft syrinx breathiness so it sounds like a living bird, not a pure sine
        br = rng.standard_normal(m)
        br = fft_filter(br, sr, lambda f, fc=f0: hp_resp(f, fc * 0.65, 2) * lp_resp(f, fc * 1.9, 2))
        br /= (float(np.std(br)) + 1e-12)
        atk = np.minimum(1.0, u / 0.18)
        rel = np.minimum(1.0, (1.0 - u) / 0.28)
        env = (atk * rel) ** 1.15
        sig[i0:i0 + m] += (tone + 0.055 * br) * env * amp
    return sig


def synth_distant_robin(sr, rng, base_freq=2950.0):
    """Synthesize a delicate, wispy far-off songbird motif (soft falling/rising droplets)."""
    n_notes = int(rng.integers(3, 6))
    cur_t = 0.0
    notes = []
    for k in range(n_notes):
        dur = rng.uniform(0.075, 0.14)
        gap = rng.uniform(0.035, 0.09)
        f0 = base_freq * rng.uniform(0.84, 1.18)
        f1 = f0 * rng.uniform(0.82, 1.16)
        amp = rng.uniform(0.5, 0.95) * (1.0 - 0.12 * k)
        notes.append((cur_t, dur, f0, f1, amp))
        cur_t += dur + gap

    n = int(round((cur_t + 0.15) * sr))
    sig = np.zeros(n, dtype=np.float64)
    for st, dur, f0, f1, amp in notes:
        m = int(round(dur * sr))
        i0 = int(round(st * sr))
        if i0 + m >= n:
            continue
        t = np.arange(m) / float(sr)
        u = t / dur
        f_inst = f0 * ((f1 / f0) ** (u ** 0.85))
        phase = 2.0 * math.pi * np.cumsum(f_inst) / sr
        tone = np.sin(phase) + 0.06 * np.sin(2.0 * phase)
        env = np.sin(math.pi * u) ** 1.25
        sig[i0:i0 + m] += tone * env * amp
    return sig


def apply_outdoor_distance(mono_sig, sr, dist_factor=0.6, rng=None):
    """Apply air absorption and faint open-air early reflections (treeline/ground)."""
    # Air absorption LPF: farther = duller
    fc = 4200.0 - 1800.0 * dist_factor
    damped = fft_filter(mono_sig, sr, lambda f: hp_resp(f, 180.0, 2) * lp_resp(f, fc, 3))

    # Build sparse outdoor reflection IR (0.45 s)
    ir_len = int(round(0.45 * sr))
    ir = np.zeros(ir_len, dtype=np.float64)
    ir[0] = 1.0
    # Ground bounce + distant walls/trees (soft, sparse, darker each time)
    echoes = [
        (0.014, 0.16 * dist_factor),
        (0.058, 0.11 * dist_factor),
        (0.118, 0.075 * dist_factor),
        (0.195, 0.045 * dist_factor),
        (0.285, 0.025 * dist_factor),
    ]
    for t_s, g in echoes:
        jitter = rng.uniform(-0.004, 0.004) if rng is not None else 0.0
        ti = max(1, min(ir_len - 1, int(round((t_s + jitter) * sr))))
        ir[ti] += g * (1.0 if (rng is None or rng.random() > 0.5) else -1.0)
    # Darken the echoes relative to direct sound
    wet_ir = ir.copy()
    wet_ir[0] = 0.0
    wet_ir = fft_filter(wet_ir, sr, lambda f: lp_resp(f, 1750.0, 2))
    wet_ir[0] = 1.0

    # Pad mono_sig for echo tail
    padded = np.pad(damped, (0, ir_len))
    return convolve_mono_linear(padded, wet_ir)


def synth_birds():
    rng = np.random.default_rng(202)
    sr = SR_HI
    n = align_loop_len(90.0, sr)
    buf = np.zeros((n, 2), dtype=np.float64)

    # Sparse, natural schedule across 90 seconds (~11 gentle events, mostly silence;
    # fewer wood pigeons and more distant songbirds so 300-800 Hz does not dominate)
    # (time_s, kind, pan, distance_0..1, level)
    schedule = [
        (4.5,  "blackbird",  0.60, 0.62, 0.74),
        (13.2, "robin",     -0.44, 0.68, 0.62),
        (21.8, "pigeon",    -0.58, 0.76, 0.46),
        (30.6, "blackbird", -0.68, 0.56, 0.78),
        (39.4, "robin",      0.52, 0.64, 0.60),
        (48.0, "blackbird",  0.26, 0.65, 0.72),
        (56.5, "robin",     -0.28, 0.72, 0.58),
        (65.2, "pigeon",     0.46, 0.78, 0.44),
        (73.4, "blackbird", -0.58, 0.64, 0.70),
        (80.8, "robin",      0.70, 0.66, 0.56),
        (86.6, "blackbird",  0.34, 0.72, 0.62),
    ]

    for t_s, kind, pan, dist, lvl in schedule:
        if kind == "pigeon":
            f0 = rng.uniform(490.0, 540.0)
            call = synth_wood_pigeon(sr, rng, base_freq=f0, repeats=1)
        elif kind == "blackbird":
            f0 = rng.uniform(1720.0, 2240.0)
            nn = int(rng.integers(4, 7))
            call = synth_blackbird_phrase(sr, rng, base_freq=f0, n_notes=nn)
        else:
            f0 = rng.uniform(2550.0, 3250.0)
            call = synth_distant_robin(sr, rng, base_freq=f0)

        # Normalize call peak before distance & level scaling
        pk = float(np.max(np.abs(call))) + 1e-12
        call = call / pk
        dist_call = apply_outdoor_distance(call, sr, dist_factor=dist, rng=rng)
        # Equal-power pan without large ITD so high songbird tones stay mono-compatible
        st_call = pan_stereo(dist_call * lvl, pan, sr, max_itd_s=0.0)
        # Add subtle diffuse opposite-side outdoor reflection for natural width
        refl = np.roll(st_call[:, ::-1], int(0.065 * sr), axis=0) * 0.14
        add_circular(buf, int(round(t_s * sr)), st_call + refl)

    # Master ~5 dB louder than original (-41 dBFS -> ~ -36 dBFS RMS, peaks ~ -14.5 dBFS)
    pk = float(np.max(np.abs(buf))) + 1e-12
    target_pk = 10.0 ** (-14.5 / 20.0)
    buf *= target_pk / pk
    return buf, sr


# ---------------------------------------------------------------------------
# 3. sea.wav — Wide distant sea: irregular overlapping swells, roar + foam hiss
# ---------------------------------------------------------------------------

def synth_sea():
    rng = np.random.default_rng(303)
    sr = SR_HI
    n = align_loop_len(60.0, sr)
    dur = n / float(sr)

    # Continuous distant ocean bed (deep surf rumble along the whole shoreline)
    c_n = rng.standard_normal(n)
    l_n = rng.standard_normal(n)
    r_n = rng.standard_normal(n)
    undertow = np.stack([0.65 * c_n + 0.76 * l_n, 0.65 * c_n + 0.76 * r_n], axis=1)
    undertow = fft_filter(undertow, sr, lambda f: hp_resp(f, 34.0, 2) * lp_resp(f, 210.0, 2))
    u_env_l = 0.70 + 0.30 * smooth_random_loop(n, sr, 0.03, 0.10, rng)
    u_env_r = 0.70 + 0.30 * smooth_random_loop(n, sr, 0.03, 0.10, rng)
    undertow[:, 0] *= np.clip(u_env_l, 0.25, 1.35)
    undertow[:, 1] *= np.clip(u_env_r, 0.25, 1.35)
    undertow /= (math.sqrt(float(np.mean(undertow ** 2))) + 1e-12)

    # Individual overlapping waves along a wide coastline
    buf = 0.42 * undertow

    # Generate two staggered irregular wave trains (~12 grander, slower overlapping swells)
    wave_times = []
    t_cur = 1.5
    while t_cur < dur - 2.5:
        wave_times.append((t_cur, rng.uniform(-0.85, 0.20)))
        t_cur += rng.uniform(7.2, 11.2)
    t_cur = 5.4
    while t_cur < dur - 2.5:
        wave_times.append((t_cur, rng.uniform(-0.20, 0.85)))
        t_cur += rng.uniform(7.6, 11.8)

    for t_start, pan0 in wave_times:
        w_dur = rng.uniform(8.8, 12.8)
        m = int(round(w_dur * sr))
        t = np.arange(m) / float(sr)
        u = t / w_dur

        # Swell & breaker roar envelope (peaks around u=0.33)
        roar_env = (u ** 1.8) * np.exp(-((u - 0.33) / 0.22) ** 2)
        roar_env /= (float(np.max(roar_env)) + 1e-12)
        roar_env *= np.sin(math.pi * np.clip(u, 0.0, 1.0)) ** 0.5

        # Withdrawing water / foam hiss envelope (peaks after crest around u=0.55, silky tail)
        hiss_u = np.clip((u - 0.22) / 0.78, 0.0, 1.0)
        hiss_env = (hiss_u ** 0.80) * ((1.0 - hiss_u) ** 2.0)
        hiss_env /= (float(np.max(hiss_env)) + 1e-12)
        # Subtle rolling foam texture
        foam_mod = 0.82 + 0.18 * np.sin(2.0 * math.pi * rng.uniform(0.8, 2.0) * t + rng.uniform(0, 6.28))

        # Two independent noises for roar (low-mid) and receding wash (mid-high, rolled off for distance)
        n_roar = rng.standard_normal(m)
        fc_roar = rng.uniform(310.0, 500.0)
        roar = fft_filter(n_roar, sr, lambda f, fc=fc_roar: hp_resp(f, 50.0, 2) * lp_resp(f, fc, 2))
        roar /= (float(np.std(roar)) + 1e-12)

        n_hiss = rng.standard_normal(m)
        fc_hiss = rng.uniform(2100.0, 3000.0)
        hiss = fft_filter(n_hiss, sr, lambda f, fc=fc_hiss: hp_resp(f, 420.0, 2) * lp_resp(f, fc, 3))
        hiss /= (float(np.std(hiss)) + 1e-12)

        strength = rng.uniform(0.65, 1.18)
        mono_wave = strength * (0.95 * roar * roar_env + 0.42 * hiss * hiss_env * foam_mod)

        # Gentle lateral sweep as wave rolls along the cove
        pan1 = max(-0.9, min(0.9, pan0 + rng.uniform(-0.35, 0.35)))
        pan_curve = pan0 + (pan1 - pan0) * u
        ang = (pan_curve + 1.0) * 0.25 * math.pi
        st_wave = np.stack([mono_wave * np.cos(ang), mono_wave * np.sin(ang)], axis=1)

        # Add a tiny decorrelated opposite-shore wash for natural stereo breadth
        st_wash = np.roll(st_wave[:, ::-1], int(rng.uniform(0.08, 0.22) * sr), axis=0) * 0.22
        add_circular(buf, int(round(t_start * sr)), st_wave + st_wash)

    # Distant sea warmth: roll off extreme highs gently above 3.2 kHz
    buf = fft_filter(buf, sr, lambda f: hp_resp(f, 34.0, 2) * lp_resp(f, 3200.0, 3))
    # Master ~4 dB louder (RMS ~ -26.5 dBFS, LUFS ~ -24.5, peaks safely below -8 dBFS)
    buf = scale_to_lufs(buf, sr, target_lufs=-24.4, peak_limit_db=-8.5)
    return buf, sr


# ---------------------------------------------------------------------------
# 4. cave.wav — Quiet subterranean air + rare water drips with long cave echo
# ---------------------------------------------------------------------------

def synth_water_drip(sr, rng, f_start=1450.0, chirp_ratio=1.36, dur=0.018):
    """Minnaert bubble-resonance water drip: brief upward pitch chirp + soft splash."""
    m = int(round(dur * sr))
    t = np.arange(m) / float(sr)
    u = t / dur
    # Upward pitch sweep characteristic of collapsing air bubble in water
    f_inst = f_start * (1.0 + (chirp_ratio - 1.0) * (u ** 0.75))
    phase = 2.0 * math.pi * np.cumsum(f_inst) / sr
    # Fast attack (0.8 ms), clean exponential decay
    atk = np.minimum(1.0, t / 0.0008)
    dec = np.exp(-t / (dur * 0.28))
    bubble = np.sin(phase) * atk * dec
    # Tiny muted impact click at t=0
    click_m = min(m, int(0.0025 * sr))
    click = np.zeros(m, dtype=np.float64)
    click[:click_m] = rng.standard_normal(click_m) * np.exp(-np.arange(click_m) / (0.0006 * sr))
    click = fft_filter(click, sr, lambda f: hp_resp(f, 400.0, 2) * lp_resp(f, 2800.0, 2))
    return bubble + 0.14 * click


def synth_cave():
    rng = np.random.default_rng(404)
    sr = SR_HI
    n = align_loop_len(45.0, sr)

    # Very quiet, deep subterranean air movement
    c_n = rng.standard_normal(n)
    l_n = rng.standard_normal(n)
    r_n = rng.standard_normal(n)
    air = np.stack([0.75 * c_n + 0.66 * l_n, 0.75 * c_n + 0.66 * r_n], axis=1)

    # Dark stone cavern filter with two subtle broad tunnel resonances (~64 Hz and ~122 Hz)
    def cave_air_resp(f):
        base = hp_resp(f, 32.0, 2) * lp_resp(f, 240.0, 3)
        r1 = 0.35 * np.exp(-0.5 * ((f - 64.0) / 14.0) ** 2)
        r2 = 0.22 * np.exp(-0.5 * ((f - 122.0) / 22.0) ** 2)
        return base * (1.0 + r1 + r2)

    air = fft_filter(air, sr, cave_air_resp)
    env_l = 0.72 + 0.28 * smooth_random_loop(n, sr, 0.03, 0.10, rng)
    env_r = 0.72 + 0.28 * smooth_random_loop(n, sr, 0.03, 0.10, rng)
    air[:, 0] *= np.clip(env_l, 0.35, 1.3)
    air[:, 1] *= np.clip(env_r, 0.35, 1.3)
    air /= (math.sqrt(float(np.mean(air ** 2))) + 1e-12)
    air *= 10.0 ** (-41.5 / 20.0)  # Very hushed cave air bed around -41.5 dBFS

    # Very faint airy subterranean draught (800..2600 Hz) so cave air reads on small speakers
    d_c = rng.standard_normal(n)
    d_l = rng.standard_normal(n)
    d_r = rng.standard_normal(n)
    draught = np.stack([0.52 * d_c + 0.85 * d_l, 0.52 * d_c + 0.85 * d_r], axis=1)
    draught = fft_filter(draught, sr, lambda f: hp_resp(f, 750.0, 2) * lp_resp(f, 2350.0, 3))
    d_env_l = 0.65 + 0.35 * smooth_random_loop(n, sr, 0.04, 0.14, rng)
    d_env_r = 0.65 + 0.35 * smooth_random_loop(n, sr, 0.04, 0.14, rng)
    draught[:, 0] *= np.clip(d_env_l, 0.3, 1.35)
    draught[:, 1] *= np.clip(d_env_r, 0.3, 1.35)
    draught /= (math.sqrt(float(np.mean(draught ** 2))) + 1e-12)
    draught *= 10.0 ** (-50.5 / 20.0)  # Very faint airy whisper (~9 dB under low rumble, gentle not hissy)
    air = air + draught

    # Rare water drips (3 across 45 s) passed through a long stone-cave FDN reverb (~3.8 s)
    drip_dry = np.zeros((n, 2), dtype=np.float64)
    drips = [
        (7.4,  -0.45, 1380.0, 1.34, 0.019, 0.90),
        (22.9,  0.52, 1680.0, 1.40, 0.016, 0.78),
        (23.06, 0.48, 2050.0, 1.32, 0.012, 0.24),  # faint rebound micro-drop
        (37.6, -0.18, 1180.0, 1.30, 0.021, 0.85),
    ]
    for t_s, pan, f0, ratio, d, amp in drips:
        dr = synth_water_drip(sr, rng, f_start=f0, chirp_ratio=ratio, dur=d)
        dr /= (float(np.max(np.abs(dr))) + 1e-12)
        add_circular(drip_dry, int(round(t_s * sr)), pan_stereo(dr * amp, pan, sr))

    # Stone cave early reflections + 3.8 s dark FDN reverb
    cave_early = [
        (19.0, 0.35, 0.18),
        (34.0, 0.16, 0.32),
        (58.0, 0.24, 0.20),
        (87.0, 0.14, 0.22),
        (124.0, 0.15, 0.13),
    ]
    cave_ir, cave_rt60 = make_fdn_ir(
        sr, rt60=4.3, damp_hz=2100.0, ir_sec=7.0, early_taps=cave_early, predelay_ms=24.0, seed=409
    )
    drip_wet = convolve_stereo_circular(drip_dry, cave_ir)
    # Mix direct drip (quiet/distant) + long cave echo
    drips_mix = 0.22 * drip_dry + 0.85 * drip_wet
    pk_d = float(np.max(np.abs(drips_mix))) + 1e-12
    drips_mix *= (10.0 ** (-18.0 / 20.0)) / pk_d

    mix = air + drips_mix
    return mix, sr, cave_rt60


# ---------------------------------------------------------------------------
# 5. bell.wav — Distant English tenor church bell (4 slow tolls, ~12.5 s)
# ---------------------------------------------------------------------------

def synth_bell():
    rng = np.random.default_rng(505)
    sr = SR_HI
    dur = 13.85  # 4 tolls ~2.23 s apart (last at 6.84 s) + ~7.0 s ringing tail
    n = int(round(dur * sr))
    sig = np.zeros(n, dtype=np.float64)

    # Village-church half-ton English tenor bell, strike note G4 (392.0 Hz)
    # Real cast bronze bells stretch upper partials slightly sharp (inharmonic shimmer).
    f_prime = 392.0
    # (ratio, amp, tau_s, split_hz, strike_boost, strike_tau_s)
    partials = [
        (0.5000, 0.56, 3.85, 0.35, 0.10, 0.28),  # Hum (G3 = 196.0 Hz, longest warm ring)
        (1.0000, 0.74, 2.55, 0.55, 0.25, 0.22),  # Prime (G4 = 392.0 Hz)
        (1.1892, 0.68, 2.15, 0.78, 0.25, 0.20),  # Tierce (minor 3rd, Bb4 = 466.2 Hz)
        (1.4983, 0.36, 1.55, 1.05, 0.22, 0.18),  # Quint (D5 = 587.3 Hz)
        (2.0000, 1.05, 1.40, 1.35, 0.80, 0.28),  # Nominal (G5 = 784.0 Hz, carries strike!)
        (2.5350, 0.38, 0.95, 1.70, 0.45, 0.20),  # Deciem (slightly stretched ~994 Hz)
        (2.6950, 0.24, 0.78, 1.95, 0.35, 0.18),  # Undeciem (~1056 Hz)
        (3.0150, 0.68, 0.92, 2.15, 0.75, 0.24),  # Superquint (~1182 Hz, stretched)
        (4.0250, 0.60, 0.66, 2.65, 0.72, 0.20),  # Octave nominal (~1578 Hz, stretched)
        (5.1200, 0.36, 0.44, 3.20, 0.58, 0.15),  # Upper stretched bronze (~2007 Hz)
        (5.5800, 0.26, 0.34, 3.65, 0.48, 0.12),  # (~2187 Hz)
        (6.2400, 0.24, 0.28, 4.10, 0.44, 0.10),  # (~2446 Hz)
        (7.4200, 0.14, 0.18, 4.70, 0.32, 0.08),  # (~2909 Hz)
    ]

    # 4 slow tolls ~2.23 s apart with slight natural bell-rope timing & strength differences
    tolls = [
        (0.15, 0.91),
        (2.38, 1.00),
        (4.61, 0.94),
        (6.84, 1.05),
    ]

    for t0, vel in tolls:
        i0 = int(round(t0 * sr))
        m = n - i0
        t = np.arange(m) / float(sr)
        # Soft distant attack (~4.5 ms rise: heard from ~100+ m outdoors, not close-up clang)
        rise = 1.0 - np.exp(-t / 0.0045)
        strike = np.zeros(m, dtype=np.float64)

        for ratio, amp, tau, split_hz, boost, b_tau in partials:
            f1 = f_prime * ratio * rng.uniform(0.9997, 1.0003)
            f2 = f1 + split_hz
            ph1 = rng.uniform(0.0, 2.0 * math.pi)
            ph2 = rng.uniform(0.0, 2.0 * math.pi)
            # Split doublet (asymmetric bronze casting -> authentic English bell beating)
            osc = 0.58 * np.sin(2.0 * math.pi * f1 * t + ph1) + 0.42 * np.sin(2.0 * math.pi * f2 * t + ph2)
            env = np.exp(-t / tau) + boost * np.exp(-t / b_tau)
            strike += amp * osc * env

        # Soft dull clapper impact thump (heard from ~100-150 m across the churchyard)
        cl_len = min(m, int(0.08 * sr))
        ct = np.arange(cl_len) / float(sr)
        cl_noise = rng.standard_normal(cl_len) * np.exp(-ct / 0.012)
        cl_noise = fft_filter(cl_noise, sr, lambda f: hp_resp(f, 220.0, 2) * lp_resp(f, 1550.0, 3))
        cl_noise /= (float(np.max(np.abs(cl_noise))) + 1e-12)
        cl_thump = 0.28 * np.sin(2.0 * math.pi * 240.0 * ct) * np.exp(-ct / 0.015)
        strike[:cl_len] += 0.45 * cl_noise + cl_thump

        sig[i0:] += strike * rise * vel

    # Outdoor distance air-absorption: preserve 700..2500 Hz strike clarity while rolling off >3.8 kHz
    sig = fft_filter(sig, sr, lambda f: hp_resp(f, 95.0, 2) * lp_resp(f, 3800.0, 2))

    # Open-air reflections (belfry louvres + churchyard wall + distant manor/hills)
    ir_len = int(round(1.15 * sr))
    ir = np.zeros(ir_len, dtype=np.float64)
    ir[0] = 1.0
    taps = [
        (0.016, 0.20), (0.034, -0.14), (0.072, 0.14),
        (0.130, 0.16), (0.220, -0.11), (0.350, 0.09),
        (0.510, 0.06), (0.710, -0.04), (0.930, 0.025),
    ]
    for ts, g in taps:
        ir[int(round(ts * sr))] += g
    echo_only = ir.copy()
    echo_only[0] = 0.0
    echo_only = fft_filter(echo_only, sr, lambda f: lp_resp(f, 1850.0, 2))
    echo_only[0] = 1.0
    sig = convolve_mono_linear(sig, echo_only)

    # Clean fade-out on final 0.65 s so the ~7 s final toll ends smoothly without truncation
    fade_n = int(round(0.65 * sr))
    sig[-fade_n:] *= (0.5 + 0.5 * np.cos(math.pi * np.linspace(0.0, 1.0, fade_n)))

    # Normalize peak cleanly to -4.5 dBFS (mono one-shot; engine applies 3D distance + volume)
    pk = float(np.max(np.abs(sig))) + 1e-12
    sig *= (10.0 ** (-4.5 / 20.0)) / pk
    return sig[:, None], sr


# ---------------------------------------------------------------------------
# 6. organ.wav — Original 4-voice English evening voluntary (32 bars, ~106.7 s)
# ---------------------------------------------------------------------------

def build_voluntary_score():
    """Original 32-bar 4-voice English evening voluntary in F major (4/4, 128 beats).

    Returns dict of voice -> list of (midi_note, duration_beats).
    Each voice sums to exactly 128.0 beats; bar 32 leads smoothly into bar 1.
    Includes 4-3, 7-6, and 9-8 suspensions, a D minor / Bb major middle section,
    and verified classical 4-part voice leading (no parallel 5ths/8ves).
    """
    # Note helper (MIDI): F2=41, G2=43, A2=45, Bb2=46, C3=48, D3=50, E3=52, F3=53,
    # G3=55, A3=57, Bb3=58, C4=60, C#4=61, D4=62, E4=64, F4=65, G4=67, A4=69,
    # Bb4=70, C5=72, D5=74, E5=76
    F2, G2, A2, Bb2, C3, D3, E3, F3 = 41, 43, 45, 46, 48, 50, 52, 53
    G3, A3, Bb3, C4, Cs4, D4, E4, F4 = 55, 57, 58, 60, 61, 62, 64, 65
    G4, A4, Bb4, C5, D5 = 67, 69, 70, 72, 74

    # Each bar is written as 4 beats (split cleanly by voice for genuine tied suspensions).
    # Verified bar-by-bar for harmony, spacing, and zero parallel 5ths/8ves.

    # Section A (Bars 1-8): F major calm pastoral opening
    # B1: F(2) -> F/A(2)
    # B2: Bb(2) -> F(2) [Alto holds D4->C4; Soprano D5->C5]
    # B3: Gm/Bb(2) -> C(2) [Tenor 4-3 susp F3->E3 on beats 3-4!]
    # B4: F(2) -> C(2) (warm half cadence)
    # B5: F(2) -> Dm(2)
    # B6: Bb(2) -> Gm(2) [Soprano 7-6/step suspension]
    # B7: F/C(2) -> C(2) [Alto 4-3 susp F4->E4 on beats 3-4!]
    # B8: F(4) (peaceful tonic rest)

    # Section B (Bars 9-16): Middle section in D minor (vi) and Bb major (IV)
    # B9:  Dm(2) -> Dm/C(2)
    # B10: Bb(2) -> Gm(2)
    # B11: A(2) [4-3 susp D4->C#4 in Alto!] -> Dm(2)
    # B12: Dm(2) -> F/C(2)
    # B13: Bb(2) -> F/A(2)
    # B14: Gm(2) -> Dm/F(2)
    # B15: Gm/Bb(2) -> C(2) [Soprano 4-3 susp F4->E4? No, Alto F4->E4]
    # B16: Am(2) -> C(2) (open dominant bridge back to F major)

    # Section A' (Bars 17-24): Return in F major with gentle melodic arch
    # B17: F(2) -> Dm(2)
    # B18: Bb(2) -> C/E(2)
    # B19: F(2) -> Bb/D(2)
    # B20: C(2) [4-3 susp F4->E4] -> F(2)
    # B21: Dm(2) -> Gm(2)
    # B22: C/E(2) -> F(2)
    # B23: Bb(2) -> C(2) [9-8 susp D5->C5 in Soprano!]
    # B24: F(4)

    # Section C / Coda (Bars 25-32): Plagal warmth leading seamlessly back to Bar 1 (F)
    # B25: F(2) -> Bb/D(2)
    # B26: F/A(2) -> Gm(2)
    # B27: Bb(2) -> F/C(2)
    # B28: C(2) -> Dm(2) (gentle deceptive cadence)
    # B29: Bb(2) -> Gm/Bb(2)
    # B30: F/A(2) -> Bb(2)
    # B31: F(2) -> Bb/F(2) (plagal pedal over F2!)
    # B32: F(2) -> C/E(2) (bass E3->F2? No, E2->F2! Soft V6 leading cleanly into Bar 1 F!)

    E2 = 40

    soprano = [
        # Section A (Bars 1-8)
        (A4, 2), (C5, 2),                       # B1: F -> F/A
        (D5, 2), (C5, 1), (A4, 1),              # B2: Bb -> F
        (Bb4, 2), (A4, 1), (G4, 1),             # B3: Gm/Bb -> C
        (A4, 2), (G4, 2),                       # B4: F -> C
        (A4, 2), (A4, 1), (F4, 1),              # B5: F -> Dm
        (Bb4, 2), (A4, 1), (G4, 1),             # B6: Bb -> Gm (passing 9-8)
        (A4, 2), (G4, 2),                       # B7: F/C -> C
        (F4, 4),                                # B8: F
        # Section B (Bars 9-16, D minor & Bb major)
        (A4, 2), (A4, 1), (F4, 1),              # B9: Dm -> Dm/C
        (F4, 2), (G4, 2),                       # B10: Bb -> Gm/Bb
        (E4, 2), (F4, 2),                       # B11: A -> Dm
        (F4, 2), (A4, 2),                       # B12: Dm -> F/C
        (Bb4, 2), (C5, 2),                      # B13: Bb -> F/A
        (D5, 2), (A4, 2),                       # B14: Gm -> Dm/F
        (Bb4, 2), (G4, 2),                      # B15: Gm/Bb -> C
        (A4, 2), (G4, 2),                       # B16: Am -> C
        # Section A' (Bars 17-24, F major)
        (A4, 2), (A4, 2),                       # B17: F -> Dm
        (Bb4, 2), (C5, 2),                      # B18: Bb -> C/E
        (C5, 2), (D5, 2),                       # B19: F -> Bb
        (C5, 2), (A4, 2),                       # B20: C -> F
        (A4, 2), (Bb4, 2),                      # B21: Dm -> Gm
        (G4, 2), (A4, 2),                       # B22: C/E -> F
        (D5, 3), (C5, 1),                       # B23: Bb/D -> C (9-8 suspension D5->C5!)
        (C5, 4),                                # B24: F (serene resolution)
        # Section C / Coda (Bars 25-32, plagal serenity -> seamless return to Bar 1)
        (A4, 2), (Bb4, 2),                      # B25: F -> Bb/D
        (C5, 2), (Bb4, 2),                      # B26: F/A -> Gm
        (Bb4, 2), (A4, 2),                      # B27: Bb -> F/C
        (G4, 2), (F4, 2),                       # B28: C7 -> Dm (deceptive cadence!)
        (Bb4, 2), (G4, 2),                      # B29: Bb -> Gm/Bb
        (C5, 2), (Bb4, 2),                      # B30: F/A -> Bb
        (A4, 2), (Bb4, 1), (G4, 1),             # B31: F -> Bb/F
        (A4, 2), (G4, 2),                       # B32: F -> C (leads smoothly to A4 in B1!)
    ]

    alto = [
        # Section A (Bars 1-8)
        (F4, 2), (F4, 2),                       # B1
        (F4, 2), (F4, 2),                       # B2
        (G4, 2), (F4, 1), (E4, 1),              # B3: 4-3 suspension F4->E4 over C
        (F4, 2), (E4, 2),                       # B4
        (F4, 2), (F4, 2),                       # B5
        (F4, 2), (D4, 2),                       # B6
        (F4, 3), (E4, 1),                       # B7: tied 4-3 suspension F4->E4 over C
        (C4, 4),                                # B8
        # Section B (Bars 9-16)
        (F4, 2), (F4, 2),                       # B9
        (D4, 2), (D4, 2),                       # B10
        (D4, 1), (Cs4, 1), (D4, 2),             # B11: tied 4-3 suspension D4->C#4 over A
        (D4, 2), (F4, 2),                       # B12
        (F4, 2), (F4, 2),                       # B13
        (D4, 2), (D4, 2),                       # B14
        (G4, 2), (F4, 1), (E4, 1),              # B15: 4-3 suspension F4->E4 over C
        (E4, 2), (E4, 2),                       # B16
        # Section A' (Bars 17-24)
        (F4, 2), (F4, 2),                       # B17
        (F4, 2), (G4, 2),                       # B18
        (A4, 2), (F4, 2),                       # B19
        (F4, 1), (E4, 1), (F4, 2),              # B20: tied 4-3 suspension F4->E4 over C
        (F4, 2), (D4, 2),                       # B21
        (C4, 2), (F4, 2),                       # B22
        (F4, 2), (E4, 2),                       # B23
        (F4, 4),                                # B24
        # Section C / Coda (Bars 25-32)
        (F4, 2), (F4, 2),                       # B25
        (F4, 2), (G4, 2),                       # B26
        (F4, 2), (F4, 2),                       # B27
        (E4, 2), (F4, 2),                       # B28 (E4->F4 leading tone up!)
        (F4, 2), (D4, 2),                       # B29
        (F4, 2), (F4, 2),                       # B30
        (F4, 2), (F4, 2),                       # B31
        (F4, 3), (E4, 1),                       # B32: tied 4-3 susp F4->E4 -> resolves to F4 in B1!
    ]

    tenor = [
        # Section A (Bars 1-8)
        (C4, 2), (C4, 2),                       # B1
        (Bb3, 2), (A3, 2),                      # B2
        (D4, 2), (C4, 2),                       # B3
        (C4, 2), (C4, 2),                       # B4
        (C4, 2), (D4, 2),                       # B5
        (D4, 2), (Bb3, 2),                      # B6
        (C4, 2), (C4, 2),                       # B7
        (A3, 4),                                # B8
        # Section B (Bars 9-16)
        (D4, 2), (D4, 2),                       # B9
        (Bb3, 2), (G3, 2),                      # B10
        (A3, 2), (A3, 2),                       # B11
        (A3, 2), (C4, 2),                       # B12
        (D4, 2), (C4, 2),                       # B13
        (Bb3, 2), (A3, 2),                      # B14
        (D4, 2), (C4, 2),                       # B15
        (C4, 2), (C4, 2),                       # B16
        # Section A' (Bars 17-24)
        (C4, 2), (D4, 2),                       # B17
        (D4, 2), (C4, 2),                       # B18
        (F4, 2), (D4, 2),                       # B19
        (G3, 2), (A3, 2),                       # B20
        (A3, 2), (G3, 2),                       # B21
        (G3, 2), (C4, 2),                       # B22
        (Bb3, 2), (G3, 2),                      # B23
        (A3, 4),                                # B24
        # Section C / Coda (Bars 25-32)
        (C4, 2), (D4, 2),                       # B25
        (C4, 2), (D4, 2),                       # B26
        (D4, 2), (C4, 2),                       # B27
        (Bb3, 2), (A3, 2),                      # B28 (C7 seventh Bb3->A3!)
        (D4, 2), (Bb3, 2),                      # B29
        (C4, 2), (D4, 2),                       # B30
        (C4, 2), (D4, 2),                       # B31
        (C4, 2), (C4, 2),                       # B32 (common tone C4 into B1!)
    ]

    bass = [
        # Section A (Bars 1-8)
        (F2, 2), (A2, 2),                       # B1: F -> F/A
        (Bb2, 2), (F2, 2),                      # B2: Bb -> F
        (Bb2, 2), (C3, 2),                      # B3: Gm/Bb -> C
        (F2, 2), (C3, 2),                       # B4: F -> C
        (F2, 2), (D3, 2),                       # B5: F -> Dm
        (D3, 2), (G2, 2),                       # B6: Bb/D -> Gm
        (C3, 2), (C3, 2),                       # B7: F/C -> C
        (F2, 4),                                # B8: F
        # Section B (Bars 9-16)
        (D3, 2), (C3, 2),                       # B9: Dm -> Dm/C
        (Bb2, 2), (Bb2, 2),                     # B10: Bb -> Gm/Bb
        (A2, 2), (D3, 2),                       # B11: A -> Dm
        (D3, 2), (C3, 2),                       # B12: Dm -> F/C
        (Bb2, 2), (A2, 2),                      # B13: Bb -> F/A
        (G2, 2), (F2, 2),                       # B14: Gm -> Dm/F
        (Bb2, 2), (C3, 2),                      # B15: Gm/Bb -> C
        (A2, 2), (C3, 2),                       # B16: Am -> C
        # Section A' (Bars 17-24)
        (F2, 2), (D3, 2),                       # B17: F -> Dm
        (Bb2, 2), (E2, 2),                      # B18: Bb -> C/E
        (F2, 2), (Bb2, 2),                      # B19: F -> Bb
        (C3, 2), (F2, 2),                       # B20: C -> F
        (D3, 2), (G2, 2),                       # B21: Dm -> Gm
        (E2, 2), (F2, 2),                       # B22: C/E -> F
        (D3, 2), (C3, 2),                       # B23: Bb/D -> C
        (F2, 4),                                # B24: F
        # Section C / Coda (Bars 25-32)
        (F2, 2), (D3, 2),                       # B25: F -> Bb/D
        (A2, 2), (G2, 2),                       # B26: F/A -> Gm
        (Bb2, 2), (C3, 2),                      # B27: Bb -> F/C
        (C3, 2), (D3, 2),                       # B28: C7 -> Dm
        (Bb2, 2), (Bb2, 2),                     # B29: Bb -> Gm/Bb
        (A2, 2), (Bb2, 2),                      # B30: F/A -> Bb
        (F2, 2), (F2, 2),                       # B31: F -> Bb/F
        (F2, 2), (C3, 2),                       # B32: F -> C (V->I cleanly into B1!)
    ]

    voices = {"S": soprano, "A": alto, "T": tenor, "B": bass}
    for name, v in voices.items():
        tot = sum(d for _, d in v)
        assert abs(tot - 128.0) < 1e-9, f"Voice {name} length {tot} != 128"
    return voices


def check_voice_leading(voices):
    """Verify classical 4-voice rules across all 128 beats (including loop wrap B32->B1)."""
    # Sample active pitch at every beat 0..127
    grid = {}
    for vn, seq in voices.items():
        arr = []
        for note, dur in seq:
            for _ in range(int(round(dur))):
                arr.append(note)
        grid[vn] = arr

    issues = []
    names = ["S", "A", "T", "B"]
    for b in range(128):
        p = [grid[vn][b] for vn in names]
        # Voice crossing check
        if not (p[0] >= p[1] >= p[2] >= p[3]):
            issues.append(f"beat {b}: voice crossing {p}")
        # Parallel 5ths / 8ves with previous beat (wrapping 127 -> 0)
        q = [grid[vn][(b - 1) % 128] for vn in names]
        for i in range(4):
            for j in range(i + 1, 4):
                iv_prev = (q[i] - q[j]) % 12
                iv_now = (p[i] - p[j]) % 12
                if iv_prev == iv_now and iv_now in (0, 7):
                    if p[i] != q[i] and p[j] != q[j]:
                        issues.append(f"beat {b}: parallel {'8ve' if iv_now == 0 else '5th'} {names[i]}-{names[j]} ({q[i]},{q[j]}->{p[i]},{p[j]})")
    return issues


def synth_organ_note(midi, dur_s, sr, rank, pipe_rng, wind_wobble_slice):
    """Synthesize one flue organ pipe note by additive synthesis + chiff onset."""
    # Release tail beyond nominal duration (key release ~55 ms)
    rel_s = 0.065
    total_s = dur_s + rel_s
    m = int(round(total_s * sr))
    t = np.arange(m) / float(sr)

    # Deterministic per-pipe tuning (±2.5 cents) & level (±0.5 dB)
    p_seed = 7000 + midi * 31 + (0 if rank == "manual" else 997)
    prng = np.random.default_rng(p_seed)
    cents = prng.uniform(-2.6, 2.6)
    pipe_lvl = 10.0 ** (prng.uniform(-0.55, 0.55) / 20.0)
    f0 = 440.0 * (2.0 ** ((midi - 69.0 + cents / 100.0) / 12.0))

    # Windchest pitch wobble (±1.5 cents)
    wob = wind_wobble_slice[:m]
    if len(wob) < m:
        wob = np.pad(wob, (0, m - len(wob)), mode="edge")
    f_inst = f0 * (2.0 ** (wob * 1.5 / 1200.0))
    base_phase = 2.0 * math.pi * np.cumsum(f_inst) / sr

    # Additive flue-pipe harmonic spectra (warm English village church organ, calm!)
    if rank == "manual":
        # 8' Stopped/Open Diapason blend + soft 4' Flute (gentle 2nd/4th, warm odd harmonics)
        # (harmonic_k, amplitude, attack_ms)
        harmonics = [
            (1, 1.00, 32.0),   # 8' fundamental
            (2, 0.52, 24.0),   # 4' flute + 8' 2nd
            (3, 0.28, 20.0),   # 8' stopped diapason warmth
            (4, 0.18, 18.0),   # 4' 2nd harmonic
            (5, 0.085, 16.0),
            (6, 0.055, 15.0),
            (7, 0.022, 14.0),
            (8, 0.020, 13.0),
            (9, 0.010, 12.0),
        ]
    else:
        # Soft 16' Pedal Bourdon (octave below bass note: f0 * 0.5) + gentle 8' Bass Flute
        harmonics = [
            (0.5, 0.56, 65.0),  # 16' Bourdon fundamental (soft, warm, slow speech!)
            (1.0, 0.68, 42.0),  # 8' Bass Flute fundamental
            (1.5, 0.14, 35.0),  # 16' 3rd harmonic (stopped wooden pipe character!)
            (2.0, 0.18, 30.0),
            (3.0, 0.065, 26.0),
            (4.0, 0.028, 22.0),
        ]

    nyq = sr * 0.46
    sig = np.zeros(m, dtype=np.float64)
    # Note release envelope (smooth cosine ramp over final rel_s)
    rel_n = int(round(rel_s * sr))
    rel_env = np.ones(m, dtype=np.float64)
    if rel_n > 0 and rel_n < m:
        rel_env[-rel_n:] = 0.5 + 0.5 * np.cos(math.pi * np.linspace(0.0, 1.0, rel_n))

    for hk, amp, atk_ms in harmonics:
        fh = f0 * hk
        if fh >= nyq:
            continue
        ph0 = prng.uniform(0.0, 2.0 * math.pi)
        atk_s = atk_ms * 0.001
        atk_env = 1.0 - np.exp(-t / atk_s)
        # Gentle high-frequency rolloff for higher notes so soprano never turns shrill
        bright_damp = 1.0 / (1.0 + (fh / 3100.0) ** 2)
        sig += (amp * bright_damp) * np.sin(hk * base_phase + ph0) * atk_env

    # Subtle pipe speech "chiff" at note onset (edge-tone burst ~35 ms near 2.8x f0 + soft breath)
    if rank == "manual" and f0 * 3.0 < nyq:
        ch_len = min(m, int(round(0.065 * sr)))
        ct = np.arange(ch_len) / float(sr)
        ch_env = (ct / 0.007) * np.exp(-ct / 0.014)
        ch_env /= (float(np.max(ch_env)) + 1e-12)
        # Edge tone slightly sharp/breathy near 3rd harmonic (classic tracker flute chiff)
        f_chiff = f0 * prng.uniform(2.92, 3.08)
        chiff_tone = np.sin(2.0 * math.pi * f_chiff * ct + prng.uniform(0, 6.28))
        chiff_air = pipe_rng.standard_normal(ch_len)
        chiff_air = fft_filter(
            chiff_air, sr,
            lambda f, fc=f_chiff: hp_resp(f, max(150.0, fc * 0.5), 2) * lp_resp(f, min(nyq, fc * 1.6), 2)
        )
        chiff_air /= (float(np.std(chiff_air)) + 1e-12)
        sig[:ch_len] += (0.045 * chiff_tone + 0.028 * chiff_air) * ch_env

    # Subtle windchest amplitude breath
    amp_wob = 1.0 + 0.018 * wob
    return sig * rel_env * pipe_lvl * amp_wob


def synth_organ():
    rng = np.random.default_rng(606)
    sr = SR_LO  # 22050 Hz stereo PCM16 (clean, warm, zero ADPCM grit, fits easily under 25 MB)
    voices = build_voluntary_score()
    issues = check_voice_leading(voices)
    if issues:
        raise ValueError(f"Organ voice-leading issues found: {issues[:5]}")

    bpm = 72.0  # Calm evening voluntary tempo -> 128 beats = 106.67 s
    beat_s = 60.0 / bpm
    total_s = 128.0 * beat_s
    n = int(round(total_s * sr))

    # Shared slow windchest pressure wobble (circularly periodic across the full 106.7 s loop)
    wobble = smooth_random_loop(n, sr, 0.12, 0.34, rng, slope=1.0)
    wobble = np.clip(wobble * 0.55, -1.2, 1.2)

    dry = np.zeros((n, 2), dtype=np.float64)

    # Slight natural pipe-chest stereo placement (bass slightly center-wide, voices subtly spread)
    voice_cfg = {
        "S": ("manual",  0.18, 1.00),
        "A": ("manual", -0.22, 0.78),
        "T": ("manual",  0.24, 0.76),
        "B": ("pedal",  -0.06, 0.92),
    }

    for vn, (rank, pan_base, v_gain) in voice_cfg.items():
        cur_beat = 0.0
        for midi, dur_b in voices[vn]:
            t_start = cur_beat * beat_s
            # Tiny legato overlap (0.018 s) like real church organ finger-substitution
            dur_s = dur_b * beat_s + 0.018
            i0 = int(round(t_start * sr))
            # Extract circular wobble slice
            need = int(round((dur_s + 0.1) * sr))
            w_idx = (np.arange(need) + i0) % n
            note_sig = synth_organ_note(midi, dur_s, sr, rank, rng, wobble[w_idx])
            # Slight per-pipe position on the organ windchest (C-side / C#-side alternate slightly)
            pipe_pan = pan_base + (0.12 if (midi % 2 == 0) else -0.12)
            st_note = pan_stereo(note_sig * v_gain, pipe_pan, sr)
            add_circular(dry, i0, st_note)
            cur_beat += dur_b

    # Stone-church reverb (~2.5 s RT60, warm stone damping, early nave/vault reflections)
    church_early = [
        (16.0, 0.28, 0.14),
        (29.0, 0.15, 0.27),
        (46.0, 0.22, 0.19),
        (68.0, 0.16, 0.21),
        (92.0, 0.14, 0.15),
    ]
    church_ir, est_rt60 = make_fdn_ir(
        sr, rt60=2.95, damp_hz=2500.0, ir_sec=5.6, early_taps=church_early, predelay_ms=22.0, seed=609
    )
    wet = convolve_stereo_circular(dry, church_ir)

    # Quiet village church blend (natural distance in the nave: mostly stone room + clear direct)
    mix = 0.36 * dry + 0.88 * wet
    # Gentle warm roll-off near top and clean sub-28 Hz cut
    mix = fft_filter(mix, sr, lambda f: hp_resp(f, 28.0, 2) * lp_resp(f, 6500.0, 2))

    # Calm, gentle evening level (~ -23 LUFS, peaks comfortably around -11 dBFS)
    mix = scale_to_lufs(mix, sr, target_lufs=-23.5, peak_limit_db=-10.5)
    return mix, sr, est_rt60


# ---------------------------------------------------------------------------
# 7. babble_a..d.wav — Cheerful cartoon gibberish (mono 22050 Hz IMA ADPCM)
# ---------------------------------------------------------------------------

VOWELS = {
    # Warm cute-toy formants: (F1, F2, F3, BW1, BW2, BW3)
    "a": (780.0, 1280.0, 2650.0, 110.0, 140.0, 220.0),
    "e": (550.0, 1920.0, 2720.0,  95.0, 150.0, 220.0),
    "i": (370.0, 2200.0, 2950.0,  85.0, 160.0, 240.0),
    "o": (510.0,  980.0, 2550.0,  95.0, 125.0, 210.0),
    "u": (380.0,  860.0, 2450.0,  85.0, 120.0, 210.0),
}


def apply_formant_filter(sig, sr, f1, f2, f3, bw1, bw2, bw3):
    """Apply 3 parallel resonant vocal-tract formants with clear F2 vowel definition."""
    n = len(sig)
    freqs = np.fft.rfftfreq(n, d=1.0 / sr)

    def res(fc, bw):
        s = 1j * freqs
        p1 = -0.5 * bw + 1j * fc
        p2 = -0.5 * bw - 1j * fc
        return (fc * bw) / ((s - p1) * (s - p2))

    # Boost F2/F3 relative to F1 so distinct vowel shapes ('a/e/i/o/u') speak clearly
    h_tot = 0.85 * res(f1, bw1) + 1.45 * res(f2, bw2) + 0.50 * res(f3, bw3)
    # Soft warmth cap above 3.6 kHz so cartoon voice stays cute, never shrill
    h_tot *= lp_resp(freqs, 3600.0, 3) * hp_resp(freqs, 160.0, 2)
    return np.fft.irfft(np.fft.rfft(sig) * h_tot, n=n)


def synth_babble_clip(seed, syllables):
    """Synthesize one cheerful gibberish clip from a list of (v_start, v_end, dur_s, f0_a, f0_b, amp)."""
    rng = np.random.default_rng(seed)
    sr = SR_LO
    gap_s = 0.026
    total_s = 0.025 + sum(s[2] + gap_s for s in syllables) + 0.035
    n = int(round(total_s * sr))
    sig = np.zeros(n, dtype=np.float64)

    cur = int(round(0.025 * sr))
    for v0, v1, dur_s, f0_a, f0_b, amp in syllables:
        m = int(round(dur_s * sr))
        if cur + m >= n:
            break
        t = np.arange(m) / float(sr)
        u = t / dur_s

        # Cheerful bouncy pitch scoop + slight joyful vibrato inside each syllable
        f_inst = f0_a + (f0_b - f0_a) * (u ** 0.70) + 22.0 * np.sin(math.pi * u)
        phase = 2.0 * math.pi * np.cumsum(f_inst) / sr

        # Lively warm glottal pulse source (1/k^0.95 gives rich harmonics for F2/F3 formants)
        src = np.zeros(m, dtype=np.float64)
        for k in range(1, 16):
            if np.max(f_inst) * k >= sr * 0.44:
                break
            src += (1.0 / (k ** 0.95)) * np.sin(k * phase + 0.12 * k)

        # Tiny soft voiced consonant lip-pop / puff at syllable onset
        pop_n = min(m, int(round(0.010 * sr)))
        src[:pop_n] += 0.25 * rng.standard_normal(pop_n) * np.exp(-np.arange(pop_n) / (0.0032 * sr))

        # Diphthong crossfade between start vowel v0 and target vowel v1 -> toy-like spoken articulation!
        src_pad = np.pad(src, (0, 512))
        jitter = rng.uniform(0.96, 1.04)
        f1a, f2a, f3a, bw1a, bw2a, bw3a = VOWELS[v0]
        syl_a = apply_formant_filter(src_pad, sr, f1a * jitter, f2a * jitter, f3a, bw1a, bw2a, bw3a)[:m]
        if v1 != v0:
            f1b, f2b, f3b, bw1b, bw2b, bw3b = VOWELS[v1]
            syl_b = apply_formant_filter(src_pad, sr, f1b * jitter, f2b * jitter, f3b, bw1b, bw2b, bw3b)[:m]
            blend = 0.5 - 0.5 * np.cos(math.pi * np.clip((u - 0.10) / 0.55, 0.0, 1.0))
            syl = (1.0 - blend) * syl_a + blend * syl_b
        else:
            syl = syl_a

        # Snappy cheerful syllable envelope with clean pauses between syllables
        atk = np.minimum(1.0, u / 0.13)
        rel = np.minimum(1.0, (1.0 - u) / 0.26)
        env = (atk * rel) ** 0.95
        syl = syl * env
        syl /= (float(np.sqrt(np.mean(syl ** 2))) + 1e-12)
        sig[cur:cur + m] += syl * amp
        cur += m + int(round((gap_s + rng.uniform(-0.006, 0.008)) * sr))

    # Gentle warmth & modest level (cute, quiet, not shrill: peak ~ -12.5 dBFS)
    sig = fft_filter(sig, sr, lambda f: hp_resp(f, 165.0, 2) * lp_resp(f, 3800.0, 3))
    pk = float(np.max(np.abs(sig))) + 1e-12
    sig *= (10.0 ** (-12.5 / 20.0)) / pk
    return sig[:, None], sr


def synth_babbles():
    """Return dict of babble_a..d -> (audio, sr), 0.6..1.1 s each, 5..8 syllables."""
    patterns = {
        # 5 syllables (~0.74 s): buoyant greeting bounce ('wa-be-di-bo-ya!')
        "babble_a": (701, [
            ("u", "a", 0.11, 275, 335, 0.86),
            ("o", "e", 0.09, 325, 295, 0.78),
            ("e", "i", 0.10, 315, 375, 0.96),
            ("u", "o", 0.11, 345, 285, 0.88),
            ("i", "a", 0.14, 285, 340, 0.92),
        ]),
        # 7 syllables (~0.94 s): chatty cosy village cadence
        "babble_b": (702, [
            ("u", "o", 0.09, 280, 320, 0.80),
            ("o", "a", 0.10, 325, 365, 0.92),
            ("i", "u", 0.08, 310, 280, 0.76),
            ("a", "e", 0.10, 295, 345, 0.88),
            ("e", "i", 0.09, 350, 390, 0.96),
            ("o", "a", 0.10, 335, 290, 0.85),
            ("u", "o", 0.13, 290, 255, 0.82),
        ]),
        # 6 syllables (~0.84 s): inquisitive lilting lift at the end
        "babble_c": (703, [
            ("u", "e", 0.10, 290, 335, 0.84),
            ("a", "o", 0.09, 315, 280, 0.78),
            ("u", "a", 0.11, 275, 340, 0.92),
            ("o", "u", 0.09, 320, 295, 0.80),
            ("a", "e", 0.10, 305, 355, 0.88),
            ("e", "i", 0.13, 330, 405, 0.95),
        ]),
        # 8 syllables (~1.04 s): cheerful enthusiastic chatter
        "babble_d": (704, [
            ("u", "a", 0.09, 285, 335, 0.85),
            ("e", "o", 0.09, 315, 285, 0.78),
            ("a", "i", 0.09, 315, 370, 0.92),
            ("u", "a", 0.10, 340, 300, 0.86),
            ("o", "e", 0.09, 295, 350, 0.90),
            ("i", "u", 0.08, 325, 290, 0.76),
            ("a", "o", 0.10, 300, 345, 0.88),
            ("e", "a", 0.13, 325, 270, 0.84),
        ]),
    }
    return {name: synth_babble_clip(seed, syls) for name, (seed, syls) in patterns.items()}


# ---------------------------------------------------------------------------
# Main build pipeline
# ---------------------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser(description="Synthesize all Lara's Home WAV files.")
    ap.add_argument("out_dir", nargs="?", default="out", help="Output directory (default: out/)")
    ap.add_argument("--only", default=None, help="Comma-separated subset: wind,birds,sea,cave,bell,organ,babble")
    args = ap.parse_args()

    self_test_adpcm()
    os.makedirs(args.out_dir, exist_ok=True)
    selected = None if not args.only else {s.strip().lower() for s in args.only.split(",")}

    def want(name):
        return selected is None or name in selected

    t_all = time.time()
    total_bytes = 0
    dither_rng = np.random.default_rng(9999)

    if want("wind"):
        t0 = time.time()
        audio, sr = synth_wind()
        path = os.path.join(args.out_dir, "wind.wav")
        sz, snr, err_db, max_e = write_ima_adpcm_wav(path, audio, sr, rng=dither_rng)
        total_bytes += sz
        print(f"wind.wav      {len(audio)/sr:6.2f}s  IMA_ADPCM {sr}Hz 2ch  {sz/1024:7.1f} KB  ADPCM SNR={snr:.1f}dB err={err_db:.1f}dBFS max={max_e}  ({time.time()-t0:.1f}s)")

    if want("birds"):
        t0 = time.time()
        audio, sr = synth_birds()
        path = os.path.join(args.out_dir, "birds.wav")
        sz, snr, err_db, max_e = write_ima_adpcm_wav(path, audio, sr, rng=dither_rng)
        total_bytes += sz
        print(f"birds.wav     {len(audio)/sr:6.2f}s  IMA_ADPCM {sr}Hz 2ch  {sz/1024:7.1f} KB  ADPCM SNR={snr:.1f}dB err={err_db:.1f}dBFS max={max_e}  ({time.time()-t0:.1f}s)")

    if want("sea"):
        t0 = time.time()
        audio, sr = synth_sea()
        path = os.path.join(args.out_dir, "sea.wav")
        sz, snr, err_db, max_e = write_ima_adpcm_wav(path, audio, sr, rng=dither_rng)
        total_bytes += sz
        print(f"sea.wav       {len(audio)/sr:6.2f}s  IMA_ADPCM {sr}Hz 2ch  {sz/1024:7.1f} KB  ADPCM SNR={snr:.1f}dB err={err_db:.1f}dBFS max={max_e}  ({time.time()-t0:.1f}s)")

    if want("cave"):
        t0 = time.time()
        audio, sr, rt60 = synth_cave()
        path = os.path.join(args.out_dir, "cave.wav")
        sz, snr, err_db, max_e = write_ima_adpcm_wav(path, audio, sr, rng=dither_rng)
        total_bytes += sz
        print(f"cave.wav      {len(audio)/sr:6.2f}s  IMA_ADPCM {sr}Hz 2ch  {sz/1024:7.1f} KB  ADPCM SNR={snr:.1f}dB err={err_db:.1f}dBFS max={max_e}  reverb_RT60={rt60:.2f}s  ({time.time()-t0:.1f}s)")

    if want("bell"):
        t0 = time.time()
        audio, sr = synth_bell()
        snr, err_db, max_e = measure_adpcm_error(audio, sr, rng=dither_rng)
        path = os.path.join(args.out_dir, "bell.wav")
        # Pure decaying partials expose ADPCM noise on tail -> write PCM16
        sz = write_pcm16_wav(path, audio, sr, rng=dither_rng)
        total_bytes += sz
        print(f"bell.wav      {len(audio)/sr:6.2f}s  PCM16     {sr}Hz 1ch  {sz/1024:7.1f} KB  (ADPCM check: SNR={snr:.1f}dB err={err_db:.1f}dBFS -> PCM16)  ({time.time()-t0:.1f}s)")

    if want("organ"):
        t0 = time.time()
        audio, sr, rt60 = synth_organ()
        snr, err_db, max_e = measure_adpcm_error(audio, sr, rng=dither_rng)
        path = os.path.join(args.out_dir, "organ.wav")
        # Quiet sustained flue pipes expose ADPCM quantization grit -> write 22050 Hz stereo PCM16
        sz = write_pcm16_wav(path, audio, sr, rng=dither_rng)
        total_bytes += sz
        print(f"organ.wav     {len(audio)/sr:6.2f}s  PCM16     {sr}Hz 2ch  {sz/1024:7.1f} KB  reverb_RT60={rt60:.2f}s  (ADPCM check: SNR={snr:.1f}dB err={err_db:.1f}dBFS -> PCM16)  ({time.time()-t0:.1f}s)")

    if want("babble"):
        t0 = time.time()
        babbles = synth_babbles()
        for name, (audio, sr) in babbles.items():
            path = os.path.join(args.out_dir, f"{name}.wav")
            sz, snr, err_db, max_e = write_ima_adpcm_wav(path, audio, sr, rng=dither_rng)
            total_bytes += sz
            print(f"{name}.wav  {len(audio)/sr:6.2f}s  IMA_ADPCM {sr}Hz 1ch  {sz/1024:7.1f} KB  ADPCM SNR={snr:.1f}dB err={err_db:.1f}dBFS max={max_e}")
        print(f"babble total time: {time.time()-t0:.1f}s")

    print(f"Done in {time.time()-t_all:.1f}s. Written: {total_bytes / (1024*1024):.2f} MB -> {os.path.abspath(args.out_dir)}")


def write(out_dir, say=print):
    """For build_home.py: make the WAVs in out_dir, unless they are there and this file has not changed since."""
    import hashlib
    with open(os.path.abspath(__file__), "rb") as f:
        want = hashlib.sha256(f.read()).hexdigest()
    stamp = os.path.join(out_dir, "homesound.stamp")
    if os.path.exists(stamp):
        with open(stamp, encoding="ascii") as f:
            if f.read() == want:
                say("homesound: WAVs up to date")
                return
    argv, sys.argv = sys.argv, [__file__, out_dir]
    try:
        main()
    finally:
        sys.argv = argv
    with open(stamp, "w", encoding="ascii") as f:
        f.write(want)
    say("homesound: WAVs made")


if __name__ == "__main__":
    main()
