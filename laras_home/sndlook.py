#!/usr/bin/env python3
"""Analyze WAV files (PCM16 or IMA ADPCM) and save diagnostic PNG plots.

Usage:
    python sndlook.py <file_or_dir> [--pics-dir DIR] [--loop] [--no-png]
"""

import argparse
import math
import os
import struct
import sys
import numpy as np
from PIL import Image, ImageDraw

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

LOOP_NAMES = {"wind.wav", "birds.wav", "sea.wav", "cave.wav", "organ.wav"}
NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def decode_ima_adpcm(data, channels, block_align, samples_per_block, fact_samples=None):
    """Decode Microsoft WAV IMA ADPCM (format 0x0011) into float64 [-1, 1], shape (N, ch)."""
    n_blocks = len(data) // block_align
    if n_blocks == 0:
        return np.zeros((0, channels), dtype=np.float64)
    raw = np.frombuffer(data[:n_blocks * block_align], dtype=np.uint8).reshape(n_blocks, block_align)

    hdr_bytes = 4 * channels
    pred = np.zeros((n_blocks, channels), dtype=np.int32)
    idx = np.zeros((n_blocks, channels), dtype=np.int32)
    for c in range(channels):
        off = 4 * c
        lo = raw[:, off].astype(np.int32)
        hi = raw[:, off + 1].astype(np.int32)
        val = lo | (hi << 8)
        val = np.where(val >= 32768, val - 65536, val)
        pred[:, c] = val
        idx[:, c] = np.clip(raw[:, off + 2].astype(np.int32), 0, 88)

    body = raw[:, hdr_bytes:]
    words_per_block = body.shape[1] // (4 * channels)
    n_coded = words_per_block * 8
    total_spb = 1 + n_coded
    if samples_per_block and samples_per_block < total_spb:
        total_spb = samples_per_block

    # Reshape to (n_blocks, words_per_block, channels, 4) -> nibbles (n_blocks, n_coded, channels)
    words = body[:, :words_per_block * 4 * channels].reshape(n_blocks, words_per_block, channels, 4)
    nibbles = np.empty((n_blocks, words_per_block, channels, 8), dtype=np.int32)
    nibbles[:, :, :, 0::2] = words & 0x0F
    nibbles[:, :, :, 1::2] = (words >> 4) & 0x0F
    nibbles = nibbles.transpose(0, 1, 3, 2).reshape(n_blocks, n_coded, channels)

    out = np.empty((n_blocks, total_spb, channels), dtype=np.int32)
    out[:, 0, :] = pred

    for i in range(total_spb - 1):
        code = nibbles[:, i, :]
        step = IMA_STEP_TABLE[idx]
        diff = step >> 3
        diff += np.where((code & 4) != 0, step, 0)
        diff += np.where((code & 2) != 0, step >> 1, 0)
        diff += np.where((code & 1) != 0, step >> 2, 0)
        pred = np.where((code & 8) != 0, pred - diff, pred + diff)
        pred = np.clip(pred, -32768, 32767)
        idx = np.clip(idx + IMA_INDEX_TABLE[code], 0, 88)
        out[:, i + 1, :] = pred

    flat = out.reshape(n_blocks * total_spb, channels)
    if fact_samples is not None and 0 < fact_samples < flat.shape[0]:
        flat = flat[:fact_samples]
    return flat.astype(np.float64) / 32768.0


def read_wav(path):
    """Read PCM16 (0x0001) or IMA ADPCM (0x0011) WAV. Returns (audio_f64, info_dict)."""
    with open(path, "rb") as f:
        blob = f.read()
    if len(blob) < 12 or blob[:4] != b"RIFF" or blob[8:12] != b"WAVE":
        raise ValueError(f"{path}: not a RIFF/WAVE file")

    pos = 12
    fmt = None
    fact_samples = None
    data = None
    while pos + 8 <= len(blob):
        cid = blob[pos:pos + 4]
        csz = struct.unpack_from("<I", blob, pos + 4)[0]
        body = blob[pos + 8:pos + 8 + csz]
        pos += 8 + csz + (csz & 1)
        if cid == b"fmt ":
            tag, ch, sr, avg_bps, align, bps = struct.unpack_from("<HHIIHH", body, 0)
            spb = 0
            if len(body) >= 20:
                cb_size, spb = struct.unpack_from("<HH", body, 16)
            fmt = {
                "tag": tag,
                "channels": ch,
                "sr": sr,
                "avg_bps": avg_bps,
                "block_align": align,
                "bits_per_sample": bps,
                "samples_per_block": spb,
            }
        elif cid == b"fact" and len(body) >= 4:
            fact_samples = struct.unpack_from("<I", body, 0)[0]
        elif cid == b"data":
            data = body

    if fmt is None or data is None:
        raise ValueError(f"{path}: missing fmt or data chunk")

    ch = fmt["channels"]
    if fmt["tag"] == 1:
        if fmt["bits_per_sample"] != 16:
            raise ValueError(f"{path}: unsupported PCM bit depth {fmt['bits_per_sample']}")
        n = (len(data) // (2 * ch)) * ch
        pcm = np.frombuffer(data[:n * 2], dtype="<i2").reshape(-1, ch)
        audio = pcm.astype(np.float64) / 32768.0
        fmt_name = "PCM16"
    elif fmt["tag"] == 0x11:
        audio = decode_ima_adpcm(data, ch, fmt["block_align"], fmt["samples_per_block"], fact_samples)
        fmt_name = "IMA_ADPCM"
    else:
        raise ValueError(f"{path}: unsupported WAV format tag 0x{fmt['tag']:04x}")

    info = {
        "path": path,
        "name": os.path.basename(path),
        "size_bytes": len(blob),
        "format": fmt_name,
        "tag": fmt["tag"],
        "channels": ch,
        "sr": fmt["sr"],
        "block_align": fmt["block_align"],
        "samples_per_block": fmt["samples_per_block"],
        "fact_samples": fact_samples,
        "frames": audio.shape[0],
        "duration": audio.shape[0] / float(fmt["sr"]),
    }
    return audio, info


def k_weight_filter(x, sr):
    """Apply ITU-R BS.1770-4 K-weighting in the frequency domain (exact for periodic/long audio)."""
    n = x.shape[0]
    freqs = np.fft.rfftfreq(n, d=1.0 / sr)
    # Stage 1: high shelf (+4 dB above ~1.5 kHz), Stage 2: 2nd-order HPF (~38 Hz)
    # Exact analog prototypes evaluated on j*w
    w = 2.0 * math.pi * freqs
    s = 1j * w

    # Stage 1 analog shelf (ITU BS.1770-4): f0=1681.97 Hz, G=4.0 dB, Q=0.707175
    f1 = 1681.974450955533
    w1 = 2.0 * math.pi * f1
    q1 = 0.7071752369554196
    vh = 10.0 ** (3.999843853973347 / 20.0)
    vb = vh ** 0.4996667741545416
    # High-shelf transfer H1(s) = (vh*s^2 + (vb*w1/q1)*s + w1^2) / (s^2 + (w1/q1)*s + w1^2)
    h1 = (vh * s * s + (vb * w1 / q1) * s + w1 * w1) / (s * s + (w1 / q1) * s + w1 * w1)

    # Stage 2 RLB high-pass: f2=38.13547 Hz, Q=0.500327
    f2 = 38.13547087602444
    w2 = 2.0 * math.pi * f2
    q2 = 0.5003270373238773
    h2 = (s * s) / (s * s + (w2 / q2) * s + w2 * w2)

    h = h1 * h2
    out = np.empty_like(x)
    for c in range(x.shape[1]):
        out[:, c] = np.fft.irfft(np.fft.rfft(x[:, c]) * h, n=n)
    return out


def db(val, floor=-120.0):
    if val <= 10.0 ** (floor / 20.0):
        return floor
    return 20.0 * math.log10(val)


def freq_to_note(freq):
    if freq <= 15.0:
        return "---"
    midi = 69.0 + 12.0 * math.log2(freq / 440.0)
    nearest = int(round(midi))
    cents = (midi - nearest) * 100.0
    name = NOTE_NAMES[nearest % 12]
    octave = (nearest // 12) - 1
    return f"{name}{octave}({cents:+.0f}c)"


def analyze_audio(audio, info, is_loop=False):
    sr = info["sr"]
    ch = info["channels"]
    n = audio.shape[0]
    mono = audio.mean(axis=1)

    peak = float(np.max(np.abs(audio))) if n > 0 else 0.0
    peak_db = db(peak)
    clip_count = int(np.sum(np.abs(audio) >= (32766.5 / 32768.0)))
    dc = [float(np.mean(audio[:, c])) for c in range(ch)]
    rms_all = float(np.sqrt(np.mean(audio ** 2)))
    rms_db = db(rms_all)
    crest_db = peak_db - rms_db

    # K-weighted LUFS-like loudness: -0.691 + 10*log10(sum_c mean(y_c^2))
    kw = k_weight_filter(audio, sr)
    mean_sq_sum = float(np.sum(np.mean(kw ** 2, axis=0)))
    if ch == 1:
        # Mono playback on stereo bus adds +0 dB or dual-mono; report standard BS.1770 single-channel LUFS
        pass
    lufs = -0.691 + 10.0 * math.log10(max(mean_sq_sum, 1e-12))

    # Short-term loudness over time (0.5 s windows for short files, 1.0 s for >= 10 s)
    win_sec = 1.0 if info["duration"] >= 10.0 else 0.1
    hop_sec = 0.25 if info["duration"] >= 10.0 else 0.025
    win = max(16, int(sr * win_sec))
    hop = max(8, int(sr * hop_sec))
    times = []
    st_rms_db = []
    st_lufs = []
    for start in range(0, max(1, n - win + 1), hop):
        seg = audio[start:start + win]
        seg_k = kw[start:start + win]
        times.append((start + win * 0.5) / sr)
        st_rms_db.append(db(float(np.sqrt(np.mean(seg ** 2))), floor=-90.0))
        ms = float(np.sum(np.mean(seg_k ** 2, axis=0)))
        st_lufs.append(max(-90.0, -0.691 + 10.0 * math.log10(max(ms, 1e-12))))
    st_rms_arr = np.array(st_rms_db)
    silence_frac = float(np.mean(st_rms_arr < -55.0)) if len(st_rms_arr) else 1.0

    # Stereo compatibility
    stereo_corr = None
    lr_diff_db = None
    mid_side_db = None
    if ch == 2:
        l, r = audio[:, 0], audio[:, 1]
        l_rms = float(np.sqrt(np.mean(l ** 2)))
        r_rms = float(np.sqrt(np.mean(r ** 2)))
        lr_diff_db = db(l_rms) - db(r_rms)
        denom = math.sqrt(float(np.sum(l * l) * np.sum(r * r)))
        stereo_corr = float(np.sum(l * r) / denom) if denom > 1e-18 else 1.0
        mid_rms = float(np.sqrt(np.mean((0.5 * (l + r)) ** 2)))
        side_rms = float(np.sqrt(np.mean((0.5 * (l - r)) ** 2)))
        mid_side_db = db(mid_rms) - db(side_rms)

    # Loop seam check
    seam = None
    if is_loop and n > 4:
        diffs = np.abs(np.diff(audio, axis=0))
        step_rms = float(np.sqrt(np.mean(diffs ** 2)))
        step_p99 = float(np.percentile(diffs, 99.0))
        seam_jump = float(np.max(np.abs(audio[0] - audio[-1])))
        d2 = np.abs(np.diff(audio, n=2, axis=0))
        d2_rms = float(np.sqrt(np.mean(d2 ** 2)))
        seam_d2 = float(np.max(np.abs((audio[1] - audio[0]) - (audio[-1] - audio[-2]))))
        edge_len = min(int(0.5 * sr), n // 4)
        rms_start = db(float(np.sqrt(np.mean(audio[:edge_len] ** 2))), floor=-90.0)
        rms_end = db(float(np.sqrt(np.mean(audio[-edge_len:] ** 2))), floor=-90.0)
        seam = {
            "jump": seam_jump,
            "step_rms": step_rms,
            "step_p99": step_p99,
            "ratio_rms": seam_jump / max(step_rms, 1e-12),
            "ratio_p99": seam_jump / max(step_p99, 1e-12),
            "slope_ratio": seam_d2 / max(d2_rms, 1e-12),
            "level_diff_db": rms_start - rms_end,
        }

    # Average PSD via Welch-style Hann windows
    nfft = 8192 if sr >= 44100 else 4096
    nfft = min(nfft, 1 << max(8, int(math.log2(max(256, n)))))
    whop = nfft // 2
    window = np.hanning(nfft)
    win_pow = float(np.sum(window ** 2))
    psd = np.zeros(nfft // 2 + 1, dtype=np.float64)
    n_win = 0
    for start in range(0, max(1, n - nfft + 1), whop):
        seg = mono[start:start + nfft]
        if len(seg) < nfft:
            seg = np.pad(seg, (0, nfft - len(seg)))
        spec = np.fft.rfft(seg * window)
        psd += (spec.real ** 2 + spec.imag ** 2) / win_pow
        n_win += 1
    if n_win > 0:
        psd /= n_win
    freqs = np.fft.rfftfreq(nfft, d=1.0 / sr)
    total_e = float(np.sum(psd)) + 1e-30

    def band_pct(f0, f1):
        mask = (freqs >= f0) & (freqs < f1)
        return 100.0 * float(np.sum(psd[mask])) / total_e

    bands = {
        "sub_80": band_pct(0, 80),
        "low_80_250": band_pct(80, 250),
        "lmid_250_1k": band_pct(250, 1000),
        "mid_1k_3k": band_pct(1000, 3000),
        "high_3k_plus": band_pct(3000, sr * 0.5 + 1),
        "b_30_120": band_pct(30, 120),
        "b_120_300": band_pct(120, 300),
        "b_300_800": band_pct(300, 800),
        "b_800_2k": band_pct(800, 2000),
        "b_2k_5k": band_pct(2000, 5000),
        "b_800_3k": band_pct(800, 3000),
    }
    centroid = float(np.sum(freqs * psd) / total_e)

    # Top tonal peaks (local maxima in PSD above 40 Hz, separated by >= 25 Hz)
    psd_db = 10.0 * np.log10(np.maximum(psd, 1e-20))
    peaks = []
    min_bin = int(math.ceil(40.0 * nfft / sr))
    for i in range(max(2, min_bin), len(psd) - 2):
        if psd[i] > psd[i - 1] and psd[i] > psd[i + 1] and psd[i] > psd[i - 2] and psd[i] > psd[i + 2]:
            # Parabolic interpolation on log PSD
            y0, y1, y2 = psd_db[i - 1], psd_db[i], psd_db[i + 1]
            denom = (y0 - 2.0 * y1 + y2)
            delta = 0.5 * (y0 - y2) / denom if abs(denom) > 1e-9 else 0.0
            f_peak = (i + max(-0.5, min(0.5, delta))) * sr / nfft
            peaks.append((psd_db[i], f_peak))
    peaks.sort(reverse=True)
    top_peaks = []
    for p_db, fp in peaks:
        if all(abs(fp - qf) > max(18.0, 0.03 * fp) for _, qf in top_peaks):
            top_peaks.append((p_db, fp))
        if len(top_peaks) >= 8:
            break

    # Reverb / tail decay estimate (for non-loop files with a clear decay tail, e.g. bell)
    rt60_est = None
    if not is_loop and info["duration"] >= 3.0:
        # Look at energy decay curve after the last strong peak (last 45% of file)
        env_win = int(0.05 * sr)
        env_hop = int(0.01 * sr)
        env = []
        et = []
        for s in range(0, n - env_win, env_hop):
            env.append(float(np.mean(mono[s:s + env_win] ** 2)))
            et.append(s / sr)
        env = np.array(env)
        et = np.array(et)
        if len(env) > 20:
            # Find last local peak above 25% of global max
            thresh = 0.25 * np.max(env)
            above = np.where(env >= thresh)[0]
            if len(above):
                idx0 = int(above[-1])
                tail_e = env[idx0:]
                tail_t = et[idx0:] - et[idx0]
                if len(tail_e) > 10 and tail_t[-1] > 1.0:
                    # Schroeder backward integration
                    edc = np.cumsum(tail_e[::-1])[::-1]
                    edc_db = 10.0 * np.log10(np.maximum(edc / max(edc[0], 1e-30), 1e-12))
                    mask = (edc_db <= -5.0) & (edc_db >= -30.0)
                    if np.sum(mask) >= 5:
                        slope, _ = np.polyfit(tail_t[mask], edc_db[mask], 1)
                        if slope < -0.5:
                            rt60_est = -60.0 / slope

    return {
        "peak_db": peak_db,
        "clip_count": clip_count,
        "dc": dc,
        "rms_db": rms_db,
        "lufs": lufs,
        "crest_db": crest_db,
        "st_times": np.array(times),
        "st_rms_db": st_rms_arr,
        "st_lufs": np.array(st_lufs),
        "st_min_db": float(np.min(st_rms_arr)) if len(st_rms_arr) else -90.0,
        "st_med_db": float(np.median(st_rms_arr)) if len(st_rms_arr) else -90.0,
        "st_max_db": float(np.max(st_rms_arr)) if len(st_rms_arr) else -90.0,
        "silence_frac": silence_frac,
        "stereo_corr": stereo_corr,
        "lr_diff_db": lr_diff_db,
        "mid_side_db": mid_side_db,
        "seam": seam,
        "bands": bands,
        "centroid": centroid,
        "top_peaks": top_peaks,
        "rt60_est": rt60_est,
        "freqs": freqs,
        "psd_db": psd_db,
    }


def make_colormap():
    """256x3 RGB magma-inspired perceptual colormap."""
    stops = [
        (0.00, (10, 10, 22)),
        (0.20, (42, 18, 92)),
        (0.45, (128, 36, 122)),
        (0.70, (218, 82, 74)),
        (0.88, (250, 175, 64)),
        (1.00, (254, 246, 185)),
    ]
    lut = np.zeros((256, 3), dtype=np.uint8)
    for i in range(256):
        t = i / 255.0
        for k in range(len(stops) - 1):
            t0, c0 = stops[k]
            t1, c1 = stops[k + 1]
            if t0 <= t <= t1:
                u = (t - t0) / max(t1 - t0, 1e-9)
                for ch in range(3):
                    lut[i, ch] = int(round(c0[ch] + u * (c1[ch] - c0[ch])))
                break
    return lut


COLORMAP = make_colormap()


def render_png(audio, info, metrics, out_path, is_loop=False):
    W, H = 1400, 920
    img = Image.new("RGB", (W, H), (18, 20, 26))
    draw = ImageDraw.Draw(img)

    # Header bar
    draw.rectangle([0, 0, W, 62], fill=(26, 30, 40))
    title = (
        f"{info['name']}  |  {info['format']}  {info['sr']} Hz  {info['channels']}ch  "
        f"{info['duration']:.2f} s  ({info['size_bytes']/1024:.1f} KB)"
    )
    draw.text((16, 10), title, fill=(235, 240, 250))

    line2 = (
        f"RMS {metrics['rms_db']:.1f} dBFS  |  LUFS {metrics['lufs']:.1f}  |  "
        f"Peak {metrics['peak_db']:.1f} dBFS  |  Clips {metrics['clip_count']}  |  "
        f">3kHz {metrics['bands']['high_3k_plus']:.1f}%  |  Centroid {metrics['centroid']:.0f} Hz"
    )
    if metrics["stereo_corr"] is not None:
        line2 += f"  |  Corr {metrics['stereo_corr']:+.2f}"
    if metrics["seam"] is not None:
        s = metrics["seam"]
        line2 += f"  |  Seam {s['ratio_rms']:.2f}x RMS ({s['level_diff_db']:+.1f} dB)"
    if metrics["rt60_est"] is not None:
        line2 += f"  |  Tail RT60 ~{metrics['rt60_est']:.2f} s"
    draw.text((16, 34), line2, fill=(175, 195, 220))

    # Panel 1: Waveform (left 1060px if loop else full width) + Seam zoom inset
    wf_x0, wf_y0, wf_h = 64, 82, 190
    wf_w = 1020 if is_loop else (W - 88)
    draw.rectangle([wf_x0, wf_y0, wf_x0 + wf_w, wf_y0 + wf_h], fill=(12, 14, 20), outline=(55, 62, 78))
    mid_y = wf_y0 + wf_h // 2
    draw.line([wf_x0, mid_y, wf_x0 + wf_w, mid_y], fill=(45, 52, 65))
    draw.text((wf_x0 + 6, wf_y0 + 4), "Waveform (L=cyan, R=amber)", fill=(160, 175, 195))

    n = audio.shape[0]
    scale = max(0.05, min(1.0, float(np.max(np.abs(audio))) * 1.15))
    draw.text((wf_x0 + wf_w - 105, wf_y0 + 4), f"+/-{scale:.3f}", fill=(140, 155, 175))
    ch = audio.shape[1]
    colors = [(70, 210, 240), (245, 175, 70)]
    for c in range(ch):
        col = colors[c % 2]
        x_arr = audio[:, c]
        for px in range(wf_w):
            i0 = int(px * n / wf_w)
            i1 = max(i0 + 1, int((px + 1) * n / wf_w))
            seg = x_arr[i0:min(i1, n)]
            if len(seg) == 0:
                continue
            lo = float(np.min(seg)) / scale
            hi = float(np.max(seg)) / scale
            y_hi = int(mid_y - max(-1.0, min(1.0, hi)) * (wf_h * 0.45))
            y_lo = int(mid_y - max(-1.0, min(1.0, lo)) * (wf_h * 0.45))
            draw.line([wf_x0 + px, y_hi, wf_x0 + px, y_lo], fill=col)

    if is_loop:
        sx0, sy0, sw, sh = wf_x0 + wf_w + 18, wf_y0, W - (wf_x0 + wf_w + 42), wf_h
        draw.rectangle([sx0, sy0, sx0 + sw, sy0 + sh], fill=(12, 14, 20), outline=(55, 62, 78))
        smid = sy0 + sh // 2
        draw.line([sx0, smid, sx0 + sw, smid], fill=(45, 52, 65))
        draw.line([sx0 + sw // 2, sy0, sx0 + sw // 2, sy0 + sh], fill=(220, 75, 75))
        draw.text((sx0 + 6, sy0 + 4), "Loop Seam (+/-15ms)", fill=(235, 140, 140))
        half = min(int(0.015 * info["sr"]), n // 2)
        seam_sig = np.concatenate([audio[-half:, 0], audio[:half, 0]])
        s_scale = max(0.01, float(np.max(np.abs(seam_sig))) * 1.25)
        pts = []
        for px in range(sw):
            idx = int(px * (len(seam_sig) - 1) / max(1, sw - 1))
            yy = int(smid - (seam_sig[idx] / s_scale) * (sh * 0.42))
            pts.append((sx0 + px, max(sy0 + 2, min(sy0 + sh - 2, yy))))
        if len(pts) > 1:
            draw.line(pts, fill=(100, 230, 250))

    # Panel 2: Spectrogram (log frequency 30 Hz .. min(11000, sr/2))
    sp_x0, sp_y0, sp_w, sp_h = 64, 294, W - 88, 300
    draw.rectangle([sp_x0 - 1, sp_y0 - 1, sp_x0 + sp_w, sp_y0 + sp_h], outline=(55, 62, 78))
    mono = audio.mean(axis=1)
    sr = info["sr"]
    f_min, f_max = 30.0, min(11000.0, sr * 0.49)
    nfft = 2048 if sr >= 44100 else 1024
    if n < nfft:
        nfft = 1 << max(6, int(math.log2(max(64, n))))
    window = np.hanning(nfft)
    win_norm = float(np.sum(window)) * 0.5
    spec_cols = sp_w
    starts = np.linspace(0, max(0, n - nfft), spec_cols).astype(np.int64)
    # Compute STFT columns
    stft_mag = np.empty((nfft // 2 + 1, spec_cols), dtype=np.float64)
    for col_i, st in enumerate(starts):
        seg = mono[st:st + nfft]
        if len(seg) < nfft:
            seg = np.pad(seg, (0, nfft - len(seg)))
        stft_mag[:, col_i] = np.abs(np.fft.rfft(seg * window)) / win_norm

    stft_db = 20.0 * np.log10(np.maximum(stft_mag, 1e-6))
    # Map rows to log-frequency
    y_freqs = f_max * ((f_min / f_max) ** (np.arange(sp_h) / max(1, sp_h - 1)))
    bin_pos = np.clip(y_freqs * nfft / sr, 0, nfft // 2 - 1.001)
    b0 = bin_pos.astype(np.int32)
    frac = (bin_pos - b0)[:, None]
    grid_db = stft_db[b0, :] * (1.0 - frac) + stft_db[b0 + 1, :] * frac
    norm = np.clip((grid_db + 92.0) / 82.0, 0.0, 1.0)
    idx_img = (norm * 255.0).astype(np.uint8)
    rgb = COLORMAP[idx_img]
    spec_pil = Image.fromarray(rgb, mode="RGB")
    img.paste(spec_pil, (sp_x0, sp_y0))

    draw = ImageDraw.Draw(img)
    draw.text((sp_x0 + 6, sp_y0 + 4), "Spectrogram (log Hz, -92 to -10 dBFS)", fill=(235, 240, 250))
    for f_tick in [50, 100, 250, 500, 1000, 2000, 4000, 8000]:
        if f_min <= f_tick <= f_max:
            u = math.log(f_tick / f_max) / math.log(f_min / f_max)
            yy = int(sp_y0 + u * (sp_h - 1))
            draw.line([sp_x0 - 5, yy, sp_x0, yy], fill=(140, 150, 170))
            draw.line([sp_x0, yy, sp_x0 + sp_w, yy], fill=(45, 50, 62))
            lbl = f"{f_tick // 1000}k" if f_tick >= 1000 else str(f_tick)
            draw.text((12, yy - 6), lbl, fill=(170, 180, 200))

    # Time ticks below spectrogram
    dur = info["duration"]
    n_ticks = 8
    for ti in range(n_ticks + 1):
        t = dur * ti / n_ticks
        xx = int(sp_x0 + (sp_w - 1) * ti / n_ticks)
        draw.line([xx, sp_y0 + sp_h, xx, sp_y0 + sp_h + 5], fill=(140, 150, 170))
        draw.text((xx - 14, sp_y0 + sp_h + 7), f"{t:.1f}s", fill=(160, 170, 190))

    # Panel 3 (bottom-left): Short-term loudness over time
    ld_x0, ld_y0, ld_w, ld_h = 64, 628, 630, 260
    draw.rectangle([ld_x0, ld_y0, ld_x0 + ld_w, ld_y0 + ld_h], fill=(12, 14, 20), outline=(55, 62, 78))
    draw.text((ld_x0 + 6, ld_y0 + 4), "Loudness over time (cyan=RMS, gold=K-LUFS)", fill=(175, 190, 210))
    db_lo, db_hi = -80.0, -5.0
    for g_db in [-70, -60, -50, -40, -30, -20, -10]:
        yy = int(ld_y0 + ld_h - ((g_db - db_lo) / (db_hi - db_lo)) * ld_h)
        draw.line([ld_x0, yy, ld_x0 + ld_w, yy], fill=(32, 37, 48))
        draw.text((14, yy - 6), f"{g_db}dB", fill=(150, 160, 180))
    if len(metrics["st_times"]) > 1:
        for arr, col in [(metrics["st_rms_db"], (80, 210, 240)), (metrics["st_lufs"], (245, 190, 75))]:
            pts = []
            for t, v in zip(metrics["st_times"], arr):
                xx = int(ld_x0 + (t / max(dur, 1e-6)) * (ld_w - 1))
                vv = max(db_lo, min(db_hi, float(v)))
                yy = int(ld_y0 + ld_h - ((vv - db_lo) / (db_hi - db_lo)) * (ld_h - 4) - 2)
                pts.append((xx, yy))
            draw.line(pts, fill=col, width=2)

    # Panel 4 (bottom-right): Long-term PSD + top peaks
    ps_x0, ps_y0, ps_w, ps_h = 726, 628, W - 750, 260
    draw.rectangle([ps_x0, ps_y0, ps_x0 + ps_w, ps_y0 + ps_h], fill=(12, 14, 20), outline=(55, 62, 78))
    draw.text((ps_x0 + 6, ps_y0 + 4), "Average Spectrum (30 Hz .. Nyquist)", fill=(175, 190, 210))
    freqs = metrics["freqs"]
    psd_db = metrics["psd_db"]
    p_hi = float(np.max(psd_db[freqs >= 30.0])) + 6.0 if np.any(freqs >= 30.0) else 0.0
    p_lo = p_hi - 80.0
    f_hi_psd = sr * 0.49
    for f_tick in [50, 100, 250, 500, 1000, 3000, 8000]:
        if 30.0 <= f_tick <= f_hi_psd:
            u = math.log(f_tick / 30.0) / math.log(f_hi_psd / 30.0)
            xx = int(ps_x0 + u * (ps_w - 1))
            draw.line([xx, ps_y0, xx, ps_y0 + ps_h], fill=(32, 37, 48))
            lbl = f"{f_tick // 1000}k" if f_tick >= 1000 else str(f_tick)
            draw.text((xx - 10, ps_y0 + ps_h + 4), lbl, fill=(150, 160, 180))

    pts = []
    for px in range(ps_w):
        f = 30.0 * ((f_hi_psd / 30.0) ** (px / max(1, ps_w - 1)))
        bi = int(np.clip(round(f * (len(freqs) - 1) / (sr * 0.5)), 0, len(freqs) - 1))
        vv = max(p_lo, min(p_hi, float(psd_db[bi])))
        yy = int(ps_y0 + ps_h - ((vv - p_lo) / (p_hi - p_lo)) * (ps_h - 18) - 2)
        pts.append((ps_x0 + px, yy))
    if len(pts) > 1:
        draw.line(pts, fill=(130, 235, 160), width=2)

    # Annotate top 5 spectral peaks
    pk_y = ps_y0 + 22
    for rank, (pdb, fp) in enumerate(metrics["top_peaks"][:5]):
        txt = f"#{rank+1} {fp:6.1f} Hz {freq_to_note(fp)}"
        draw.text((ps_x0 + ps_w - 185, pk_y + rank * 14), txt, fill=(235, 225, 165))

    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    img.save(out_path)


def print_report(info, metrics):
    print(f"=== {info['name']} ===")
    print(
        f"  format={info['format']} sr={info['sr']} ch={info['channels']} "
        f"dur={info['duration']:.3f}s frames={info['frames']} size={info['size_bytes']} B ({info['size_bytes']/1024:.1f} KB)"
    )
    print(
        f"  RMS={metrics['rms_db']:.2f} dBFS  LUFS={metrics['lufs']:.2f}  "
        f"Peak={metrics['peak_db']:.2f} dBFS  Crest={metrics['crest_db']:.1f} dB  "
        f"Clips={metrics['clip_count']}  DC={[round(x, 6) for x in metrics['dc']]}"
    )
    print(
        f"  ST-RMS min/med/max = {metrics['st_min_db']:.1f} / {metrics['st_med_db']:.1f} / {metrics['st_max_db']:.1f} dBFS  "
        f"silence(<-55dB)={metrics['silence_frac']*100:.1f}%"
    )
    if metrics["stereo_corr"] is not None:
        print(
            f"  Stereo: corr={metrics['stereo_corr']:+.3f}  L-R={metrics['lr_diff_db']:+.2f} dB  "
            f"M-S={metrics['mid_side_db']:+.2f} dB"
        )
    if metrics["seam"] is not None:
        s = metrics["seam"]
        print(
            f"  Loop seam: jump={s['jump']:.6f} ({s['ratio_rms']:.2f}x step_rms, {s['ratio_p99']:.2f}x p99)  "
            f"slope={s['slope_ratio']:.2f}x  edge_dB={s['level_diff_db']:+.2f}"
        )
    b = metrics["bands"]
    print(
        f"  Bands(%): <80Hz={b['sub_80']:.1f}  80-250={b['low_80_250']:.1f}  "
        f"250-1k={b['lmid_250_1k']:.1f}  1k-3k={b['mid_1k_3k']:.1f}  >3k={b['high_3k_plus']:.1f}  "
        f"centroid={metrics['centroid']:.0f} Hz"
    )
    print(
        f"  Detail(%): 30-120={b['b_30_120']:.1f}  120-300={b['b_120_300']:.1f}  "
        f"300-800={b['b_300_800']:.1f}  800-2k={b['b_800_2k']:.1f}  2k-5k={b['b_2k_5k']:.1f}  "
        f"(800-3k={b['b_800_3k']:.1f})"
    )
    pks = ", ".join(f"{fp:.1f}Hz[{freq_to_note(fp)}]" for _, fp in metrics["top_peaks"][:6])
    print(f"  Peaks: {pks}")
    if metrics["rt60_est"] is not None:
        print(f"  Tail RT60 est: {metrics['rt60_est']:.2f} s")


def main():
    ap = argparse.ArgumentParser(description="Inspect synthesized WAV files.")
    ap.add_argument("target", help="WAV file or directory containing WAV files")
    ap.add_argument("--pics-dir", default=None, help="Output directory for PNG plots")
    ap.add_argument("--loop", action="store_true", help="Force loop-seam analysis on all targets")
    ap.add_argument("--no-png", action="store_true", help="Skip PNG generation")
    args = ap.parse_args()

    if os.path.isdir(args.target):
        files = [
            os.path.join(args.target, f)
            for f in sorted(os.listdir(args.target))
            if f.lower().endswith(".wav")
        ]
    else:
        files = [args.target]

    total_bytes = 0
    for path in files:
        audio, info = read_wav(path)
        total_bytes += info["size_bytes"]
        is_loop = args.loop or (info["name"].lower() in LOOP_NAMES)
        metrics = analyze_audio(audio, info, is_loop=is_loop)
        print_report(info, metrics)
        if not args.no_png and args.pics_dir:
            stem = os.path.splitext(info["name"])[0]
            png_path = os.path.join(args.pics_dir, f"{stem}.png")
            render_png(audio, info, metrics, png_path, is_loop=is_loop)

    if len(files) > 1:
        print(f"\nTOTAL: {len(files)} files, {total_bytes} B ({total_bytes / (1024 * 1024):.2f} MB)")


if __name__ == "__main__":
    main()
