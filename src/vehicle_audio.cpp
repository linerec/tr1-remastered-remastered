// Multi-timbre 44.1 kHz procedural vehicle synthesizer and discrete SoundCue renderer.
#include "vehicle_audio.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { namespace veh {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kSqrt2 = 1.41421356237309504880f;

float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

float san(float v, float fallback) {
    return std::isfinite(v) ? v : fallback;
}

float ease_coeff(float sr, float ms) {
    return 1.0f - std::exp(-1000.0f / std::max(1.0f, sr * ms));
}

float decay_coeff(float sr, float ms) {
    return std::exp(-1000.0f / std::max(1.0f, sr * ms));
}

float next_noise(uint32_t& rng) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return static_cast<float>(static_cast<int32_t>(rng)) / 2147483648.0f;
}

struct TimbreProfile {
    int firings_per_2rev;
    int pipe_len;
    float hz[4];
    float q[4];
    float w[4];
    float uneven;
    float drive;
    float clatter;
};

TimbreProfile profile_for(Timbre t) {
    switch (t) {
    case Timbre::Inline4:
        return {4, 210, {96.f, 198.f, 440.f, 960.f}, {1.6f, 2.2f, 2.4f, 2.0f}, {1.35f, 1.15f, 0.75f, 0.45f}, 0.06f, 1.35f, 0.05f};
    case Timbre::Turbo6:
        return {6, 178, {128.f, 256.f, 590.f, 1340.f}, {1.8f, 2.4f, 2.6f, 2.2f}, {1.25f, 1.25f, 0.90f, 0.65f}, 0.04f, 1.55f, 0.04f};
    case Timbre::Diesel4x4:
        return {4, 290, {72.f, 148.f, 340.f, 1850.f}, {1.5f, 2.0f, 2.2f, 3.0f}, {1.55f, 1.20f, 0.70f, 0.55f}, 0.14f, 1.45f, 0.24f};
    case Timbre::BusDiesel:
        return {6, 380, {54.f, 112.f, 240.f, 640.f}, {1.5f, 2.0f, 2.2f, 1.9f}, {1.65f, 1.35f, 0.65f, 0.35f}, 0.11f, 1.30f, 0.18f};
    case Timbre::TwinBike:
        return {2, 262, {88.f, 172.f, 395.f, 880.f}, {1.6f, 2.2f, 2.6f, 2.0f}, {1.50f, 1.25f, 0.75f, 0.40f}, 0.18f, 1.45f, 0.08f};
    case Timbre::PedalSilent:
    default:
        return {0, 128, {120.f, 240.f, 480.f, 960.f}, {1.5f, 1.5f, 1.5f, 1.5f}, {0.f, 0.f, 0.f, 0.f}, 0.f, 1.0f, 0.f};
    }
}

float cue_duration(SoundCue c) {
    switch (c) {
    case SoundCue::CrashThud:     return 0.35f;
    case SoundCue::MetalScrape:   return 0.42f;
    case SoundCue::GlassShatter:  return 0.46f;
    case SoundCue::StarterCrank:  return 0.75f;
    case SoundCue::TyreBurst:     return 0.30f;
    case SoundCue::PanelRattle:   return 0.24f;
    case SoundCue::SuspThud:      return 0.20f;
    case SoundCue::FireRoar:      return 0.62f;
    case SoundCue::ExplosionBoom: return 1.40f;
    case SoundCue::BailRoll:      return 0.38f;
    case SoundCue::CycleBell:     return 0.68f;
    default:                      return 0.25f;
    }
}

} // namespace

void VehicleAudio::reset() {
    cur_ = AudioParams{};
    target_ = AudioParams{};
    for (int i = 0; i < kCueVoices; ++i) cues_[i] = CueVoice{};
    phase_ = turbo_phase_ = horn_phase_ = horn_phase2_ = 0.f;
    alarm_clock_ = skid_phase_ = freewheel_phase_ = wind_lp_ = out_lp_ = 0.f;
    std::memset(pipe_, 0, sizeof(pipe_));
    pipe_idx_ = 0;
    rng_ = 0x12345678u;
    for (int i = 0; i < 4; ++i) res_[i] = Biquad{};
    on_env_ = bang_ = rise_ = puff_ = pop_ = 0.f;
    bang_gain_ = 1.f;
    back_ = hiss_ = dc_ = prev_turbo_ = flutter_env_ = 0.f;
    fire_lp_ = skid_lp_ = rim_lp_ = rev_clock_ = 0.f;
    prev_backfire_ = prev_bell_horn_ = false;
    res_timbre_ = -1;
    res_rate_ = 0.f;
}

void VehicleAudio::set(const AudioParams& p) {
    AudioParams clean = p;
    clean.rpm = clampf(san(p.rpm, 850.f), 0.f, 18000.f);
    clean.redline = clampf(san(p.redline, 6500.f), 1000.f, 18000.f);
    clean.load = clampf(san(p.load, 0.f), 0.f, 1.f);
    clean.speed = clampf(san(p.speed, 0.f), -500.f, 600.f);
    clean.top_speed = clampf(san(p.top_speed, 220.f), 20.f, 600.f);
    clean.turbo = clampf(san(p.turbo, 0.f), 0.f, 2.f);
    clean.skid_slip = clampf(san(p.skid_slip, 0.f), 0.f, 1.5f);
    clean.rim_spark = clampf(san(p.rim_spark, 0.f), 0.f, 1.f);
    clean.fire_intensity = clampf(san(p.fire_intensity, 0.f), 0.f, 1.5f);
    clean.gain = clampf(san(p.gain, 0.85f), 0.f, 2.f);
    clean.pan = clampf(san(p.pan, 0.f), -1.f, 1.f);
    clean.wet = clampf(san(p.wet, 0.f), 0.f, 1.f);

    // Automatic CycleBell horn respects vehicle gain attenuation (muted gain=0 drops silently)
    if (clean.horn_on && clean.horn == HornKind::CycleBell && !prev_bell_horn_) {
        trigger(SoundCue::CycleBell, 0.85f * clean.gain, clean.pan);
    }
    prev_bell_horn_ = (clean.horn_on && clean.horn == HornKind::CycleBell);

    // Engine-only transients (backfire / turbo flutter) trigger only when powered engine is active
    const bool powered_on = (clean.on && clean.timbre != Timbre::PedalSilent);
    if (powered_on && clean.backfire && !prev_backfire_) {
        pop_ = std::max(pop_, 0.95f);
    }
    prev_backfire_ = (powered_on && clean.backfire);

    if (powered_on && clean.timbre == Timbre::Turbo6 &&
        (prev_turbo_ - clean.turbo > 0.14f || (clean.shift_dip && prev_turbo_ > 0.25f))) {
        flutter_env_ = std::max(flutter_env_, std::min(1.f, prev_turbo_));
    }
    prev_turbo_ = powered_on ? clean.turbo : 0.f;

    target_ = clean;
}

void VehicleAudio::trigger(SoundCue cue, float intensity, float pan) {
    // Drop non-positive or non-finite triggers before reserving a voice slot
    if (!std::isfinite(intensity) || intensity <= 1e-4f) return;
    const float amp = clampf(intensity, 0.f, 1.5f);
    const float pn = clampf(san(pan, 0.f), -1.f, 1.f);

    int slot = -1;
    float best_age = -1.f;
    for (int i = 0; i < kCueVoices; ++i) {
        if (!cues_[i].active) { slot = i; break; }
        const float prog = (cues_[i].dur > 0.f) ? (cues_[i].t / cues_[i].dur) : 1.f;
        if (prog > best_age) { best_age = prog; slot = i; }
    }
    if (slot < 0) slot = 0;
    cues_[slot] = {cue, 0.f, cue_duration(cue), amp, pn, 0.f, true};
}

void VehicleAudio::render(float* left, float* right, int frames, float sample_rate) {
    if (!left || !right || frames <= 0) return;
    const float sr = clampf(san(sample_rate, 44100.f), 8000.f, 192000.f);
    const float dt = 1.0f / sr;

    // Precompute active cues and their constant-power pan gains once outside the sample loop
    bool any_cue = false;
    float cue_gl[kCueVoices] = {};
    float cue_gr[kCueVoices] = {};
    for (int i = 0; i < kCueVoices; ++i) {
        if (!cues_[i].active) continue;
        any_cue = true;
        const float cp = clampf(cues_[i].pan, -1.f, 1.f);
        cue_gl[i] = std::sqrt((1.f - cp) * 0.5f) * kSqrt2;
        cue_gr[i] = std::sqrt((1.f + cp) * 0.5f) * kSqrt2;
    }

    // Engine-active check excludes PedalSilent so stationary bicycles sleep at ~0.004 ms/s
    const bool engine_want = (target_.on && target_.timbre != Timbre::PedalSilent);
    const bool horn_cont = (target_.horn_on && target_.horn != HornKind::CycleBell);
    const bool any_cont = engine_want || on_env_ > 1e-4f || horn_cont || target_.alarm_on ||
                          target_.fire_intensity > 1e-3f || cur_.fire_intensity > 1e-3f ||
                          target_.skid_slip > 0.05f || cur_.skid_slip > 1e-3f ||
                          target_.rim_spark > 1e-3f || cur_.rim_spark > 1e-3f ||
                          std::fabs(target_.speed) > 2.f || std::fabs(cur_.speed) > 0.5f ||
                          pop_ > 1e-4f || flutter_env_ > 1e-4f || skid_lp_ > 1e-4f;

    if (!any_cue && !any_cont) {
        // Clear dormant continuous envelopes cleanly before sleeping so waking on a cue cannot replay stale state
        on_env_ = pop_ = flutter_env_ = skid_lp_ = wind_lp_ = fire_lp_ = rim_lp_ = out_lp_ = 0.f;
        cur_.skid_slip = cur_.rim_spark = cur_.fire_intensity = cur_.speed = cur_.turbo = 0.f;
        return;
    }

    const int timbre_id = static_cast<int>(target_.timbre);
    const TimbreProfile prof = profile_for(target_.timbre);
    if (res_timbre_ != timbre_id || std::fabs(res_rate_ - sr) > 1.f) {
        res_timbre_ = timbre_id;
        res_rate_ = sr;
        for (int k = 0; k < 4; ++k) {
            const float f = std::min(prof.hz[k], sr * 0.42f);
            const float w = kTwoPi * f / sr;
            const float al = std::sin(w) / (2.0f * std::max(0.5f, prof.q[k]));
            const float a0 = 1.0f + al;
            res_[k] = {al / a0, 0.f, -al / a0, (-2.0f * std::cos(w)) / a0, (1.0f - al) / a0, 0.f, 0.f};
        }
    }

    auto run_biquad = [](Biquad& b, float x) -> float {
        const float y = b.b0 * x + b.z1;
        b.z1 = b.z2 - b.a1 * y;
        b.z2 = b.b2 * x - b.a2 * y;
        return y;
    };

    const float e_on_up = ease_coeff(sr, 40.f);
    const float e_on_dn = ease_coeff(sr, 80.f);
    const float e_param = ease_coeff(sr, 35.f);
    const float d_bang = decay_coeff(sr, 5.2f);
    const float d_puff = decay_coeff(sr, 8.5f);
    const float d_pop = decay_coeff(sr, 16.f);
    const float d_flut = decay_coeff(sr, 140.f);
    const float d_fw = decay_coeff(sr, 2.2f);

    for (int i = 0; i < frames; ++i) {
        const float want_on = engine_want ? 1.0f : 0.0f;
        on_env_ += (want_on - on_env_) * (want_on > on_env_ ? e_on_up : e_on_dn);
        if (on_env_ < 1e-4f && want_on == 0.f) on_env_ = 0.f;

        cur_.rpm += (target_.rpm - cur_.rpm) * e_param;
        cur_.load += (target_.load - cur_.load) * e_param;
        cur_.speed += (target_.speed - cur_.speed) * e_param;
        if (std::fabs(target_.speed) <= 2.f && std::fabs(cur_.speed) < 0.25f) cur_.speed = 0.f;

        cur_.turbo += (target_.turbo - cur_.turbo) * e_param;
        if (target_.turbo < 1e-3f && cur_.turbo < 1e-3f) cur_.turbo = 0.f;

        cur_.skid_slip += (target_.skid_slip - cur_.skid_slip) * e_param;
        if (target_.skid_slip < 1e-3f && cur_.skid_slip < 1e-3f) cur_.skid_slip = 0.f;

        cur_.rim_spark += (target_.rim_spark - cur_.rim_spark) * e_param;
        if (target_.rim_spark < 1e-3f && cur_.rim_spark < 1e-3f) cur_.rim_spark = 0.f;

        cur_.fire_intensity += (target_.fire_intensity - cur_.fire_intensity) * e_param;
        if (target_.fire_intensity < 1e-3f && cur_.fire_intensity < 1e-3f) cur_.fire_intensity = 0.f;

        cur_.gain += (target_.gain - cur_.gain) * e_param;
        cur_.pan += (target_.pan - cur_.pan) * e_param;

        // Always decay transient envelopes outside engine branch so they never latch awake
        if (pop_ > 0.f) { pop_ *= d_pop; if (pop_ < 1e-4f) pop_ = 0.f; }
        if (flutter_env_ > 0.f) { flutter_env_ *= d_flut; if (flutter_env_ < 1e-4f) flutter_env_ = 0.f; }

        const float n = next_noise(rng_);
        float mono = 0.f;

        // 1. Engine synthesis (5 powered timbres)
        if (on_env_ > 1e-4f && prof.firings_per_2rev > 0) {
            float eff_rpm = std::max(250.f, cur_.rpm);
            float eff_load = cur_.load;
            if (target_.shift_dip) { eff_rpm *= 0.88f; eff_load *= 0.20f; }

            rev_clock_ += dt;
            if (rev_clock_ > 100.f) rev_clock_ -= 100.f;
            bool spark_cut = false;
            if (target_.rev_cut && std::fmod(rev_clock_ * 14.0f, 1.0f) < 0.42f) spark_cut = true;
            if (target_.misfire && std::fmod(rev_clock_ * 7.5f, 1.0f) < 0.30f) spark_cut = true;

            const float step_turn = (eff_rpm / 60.0f) * dt;
            const float prev_p = phase_;
            phase_ += step_turn;
            const float fire_spacing = 2.0f / static_cast<float>(prof.firings_per_2rev);
            const int prev_slot = static_cast<int>(std::floor(prev_p / fire_spacing));
            const int cur_slot = static_cast<int>(std::floor(phase_ / fire_spacing));
            if (phase_ >= 2.0f) phase_ -= 2.0f;

            const float high = clampf((eff_rpm - 800.f) / std::max(1000.f, target_.redline - 800.f), 0.f, 1.f);
            if (cur_slot != prev_slot && !spark_cut) {
                const float uneven = prof.uneven * (0.4f + 0.6f * (1.f - eff_load));
                const bool alt = (cur_slot & 1) != 0;
                bang_gain_ = (alt ? 0.90f : 1.0f) * (1.0f + uneven * n) * (0.58f + 0.42f * eff_load);
                bang_ = rise_ = 1.0f;
                puff_ = bang_gain_;
            }

            bang_ *= d_bang;
            rise_ *= 0.955f;
            puff_ *= d_puff;
            hiss_ += (n - hiss_) * (0.12f + 0.34f * eff_load);

            float blow = (bang_ - rise_) * bang_gain_ * 2.2f;
            blow += hiss_ * puff_ * (0.30f + 0.60f * eff_load) + hiss_ * pop_ * 1.9f;
            if (prof.clatter > 0.f) blow += n * rise_ * prof.clatter * 1.4f;

            const int ret_idx = (pipe_idx_ - prof.pipe_len) & 511;
            back_ += (pipe_[ret_idx] - back_) * 0.42f;
            const float in_pipe = blow - 0.50f * back_;
            pipe_[pipe_idx_ & 511] = in_pipe;
            pipe_idx_ = (pipe_idx_ + 1) & 511;
            dc_ += (in_pipe - dc_) * 0.0018f;
            const float wave = in_pipe - dc_;

            float eng = run_biquad(res_[0], wave) * prof.w[0]
                      + run_biquad(res_[1], wave) * prof.w[1]
                      + run_biquad(res_[2], wave) * prof.w[2] * (0.75f + 0.45f * eff_load)
                      + run_biquad(res_[3], wave) * prof.w[3] * (0.45f + 0.55f * eff_load)
                      + wave * (0.10f + 0.14f * eff_load);

            if (target_.nitrous) eng += hiss_ * 0.38f + std::sin(turbo_phase_ * 2.f) * 0.08f;

            if (cur_.turbo > 0.02f || flutter_env_ > 1e-4f) {
                const float t_hz = 2100.f + 3800.f * clampf(cur_.turbo, 0.f, 1.2f);
                turbo_phase_ += kTwoPi * t_hz * dt;
                if (turbo_phase_ > kTwoPi) turbo_phase_ -= kTwoPi;
                eng += std::sin(turbo_phase_) * cur_.turbo * 0.14f;
                if (flutter_env_ > 1e-4f) {
                    const float flut_mod = 0.5f + 0.5f * std::sin(rev_clock_ * kTwoPi * 18.0f);
                    eng += hiss_ * flutter_env_ * flut_mod * 0.45f;
                }
            }

            eng = std::tanh(eng * (prof.drive + 0.65f * eff_load));
            const float lp_cut = clampf(0.16f + 0.32f * eff_load + 0.12f * high, 0.05f, 0.90f);
            out_lp_ += (eng - out_lp_) * lp_cut;
            mono += out_lp_ * 0.46f * (0.76f + 0.14f * eff_load + 0.10f * high) * on_env_;
        }

        // 2. Bicycle freewheel ratchet clicks & soft tyre hum (PedalSilent)
        const float abs_spd = std::fabs(cur_.speed);
        if (target_.timbre == Timbre::PedalSilent && abs_spd > 4.f) {
            if (cur_.load < 0.10f) {
                const float click_hz = clampf(abs_spd * 0.65f, 4.f, 65.f);
                const float prev_fw = freewheel_phase_;
                freewheel_phase_ += click_hz * dt;
                if (freewheel_phase_ >= 1.f) freewheel_phase_ -= 1.f;
                if (freewheel_phase_ < prev_fw) {
                    skid_lp_ = 0.58f;
                }
                skid_lp_ *= d_fw;
                if (skid_lp_ < 1e-4f) skid_lp_ = 0.f;
                mono += skid_lp_ * std::sin(freewheel_phase_ * kTwoPi * 26.f) * 0.34f;
            } else if (skid_lp_ > 0.f) {
                skid_lp_ *= d_fw;
                if (skid_lp_ < 1e-4f) skid_lp_ = 0.f;
            }
            wind_lp_ += (n - wind_lp_) * 0.06f;
            mono += wind_lp_ * clampf(abs_spd / 90.f, 0.f, 1.f) * 0.045f;
        } else if (skid_lp_ > 0.f && cur_.skid_slip <= 0.12f) {
            skid_lp_ *= d_fw;
            if (skid_lp_ < 1e-4f) skid_lp_ = 0.f;
        }

        // 3. Tyre screech, loose surface crunch, wet spray & bare-rim grind
        if (cur_.skid_slip > 0.12f) {
            const float slip_amt = clampf((cur_.skid_slip - 0.12f) / 0.88f, 0.f, 1.f);
            if (target_.surface == Surface::Asphalt || target_.surface == Surface::Cobbles) {
                const float screech_hz = 890.f + 220.f * slip_amt;
                skid_phase_ += kTwoPi * screech_hz * dt;
                if (skid_phase_ > kTwoPi) skid_phase_ -= kTwoPi;
                const float sc = 0.55f * std::sin(skid_phase_) + 0.35f * std::sin(skid_phase_ * 1.31f + 0.4f * n) + 0.20f * n;
                mono += sc * slip_amt * (1.f - 0.45f * target_.wet) * 0.24f;
            } else {
                skid_lp_ += (n - skid_lp_) * 0.22f;
                mono += (n - skid_lp_) * slip_amt * 0.28f;
            }
        }
        if (target_.wet > 0.10f && abs_spd > 15.f) {
            const float sp = clampf(abs_spd / target_.top_speed, 0.f, 1.f) * target_.wet;
            mono += (n - hiss_) * sp * 0.10f;
        }
        if (cur_.rim_spark > 0.02f) {
            rim_lp_ += (n - rim_lp_) * 0.35f;
            const float grind = (n - rim_lp_) * 0.6f + std::sin(skid_phase_ * 2.7f) * 0.4f;
            mono += grind * cur_.rim_spark * 0.24f;
        }

        // 4. Speed-scaled wind rush
        if (abs_spd > 20.f) {
            const float v_n = clampf(abs_spd / target_.top_speed, 0.f, 1.5f);
            wind_lp_ += (n - wind_lp_) * 0.045f;
            const float open_mul = target_.open_air ? 1.35f : 1.0f;
            mono += wind_lp_ * (v_n * v_n) * 0.14f * open_mul;
        }

        // 5. Continuous fire roar
        if (cur_.fire_intensity > 0.01f) {
            fire_lp_ += (n - fire_lp_) * 0.055f;
            const float crackle = (std::fabs(n) > 0.96f) ? (n * 0.45f) : 0.f;
            mono += (fire_lp_ * 1.6f + crackle) * clampf(cur_.fire_intensity, 0.f, 1.2f) * 0.30f;
        }

        // 6. Vehicle horns & pulsing car alarm
        if (horn_cont) {
            float f1 = 410.f, f2 = 515.f, amp = 0.24f;
            switch (target_.horn) {
            case HornKind::DualTone: f1 = 410.f; f2 = 515.f; amp = 0.24f; break;
            case HornKind::Truck:    f1 = 285.f; f2 = 352.f; amp = 0.28f; break;
            case HornKind::AirHorn:  f1 = 220.f; f2 = 277.f; amp = 0.32f; break;
            case HornKind::Sport:    f1 = 485.f; f2 = 610.f; amp = 0.24f; break;
            case HornKind::BikeBeep: f1 = 560.f; f2 = 560.f; amp = 0.20f; break;
            default: break;
            }
            horn_phase_ += kTwoPi * f1 * dt;
            horn_phase2_ += kTwoPi * f2 * dt;
            if (horn_phase_ > kTwoPi) horn_phase_ -= kTwoPi;
            if (horn_phase2_ > kTwoPi) horn_phase2_ -= kTwoPi;
            const float h = std::tanh((std::sin(horn_phase_) + std::sin(horn_phase2_)) * 1.25f);
            mono += h * amp;
        }
        if (target_.alarm_on) {
            alarm_clock_ += dt;
            if (alarm_clock_ > 10.f) alarm_clock_ -= 10.f;
            const float cyc = std::fmod(alarm_clock_ * 2.2f, 1.0f);
            if (cyc < 0.45f) {
                horn_phase_ += kTwoPi * 780.f * dt;
                if (horn_phase_ > kTwoPi) horn_phase_ -= kTwoPi;
                mono += std::tanh(std::sin(horn_phase_) * 1.4f) * 0.22f;
            }
        }

        float out_l = 0.f, out_r = 0.f;
        if (mono != 0.f && cur_.gain > 1e-4f) {
            const float p = clampf(cur_.pan, -1.f, 1.f);
            const float gl = std::sqrt((1.f - p) * 0.5f) * kSqrt2;
            const float gr = std::sqrt((1.f + p) * 0.5f) * kSqrt2;
            out_l = mono * cur_.gain * gl;
            out_r = mono * cur_.gain * gr;
        }

        // 7. Bounded discrete SoundCue voices (precomputed constant-power pan gains)
        if (any_cue) {
            for (int c = 0; c < kCueVoices; ++c) {
                CueVoice& v = cues_[c];
                if (!v.active) continue;
                const float u = v.t / std::max(0.01f, v.dur);
                if (u >= 1.0f) { v.active = false; continue; }

                float s_cue = 0.f;
                const float env = std::exp(-u * 4.2f);
                switch (v.cue) {
                case SoundCue::CrashThud: {
                    const float hz = 115.f * (1.f - 0.65f * u);
                    v.phase += kTwoPi * hz * dt;
                    s_cue = (std::sin(v.phase) * 0.70f + n * 0.50f * std::exp(-u * 8.f)) * env * 0.65f;
                    break;
                }
                case SoundCue::MetalScrape: {
                    v.phase += kTwoPi * (1450.f + 420.f * std::sin(v.t * 45.f)) * dt;
                    s_cue = (std::sin(v.phase + 0.6f * n) * 0.5f + n * 0.4f) * (1.f - u) * 0.38f;
                    break;
                }
                case SoundCue::GlassShatter: {
                    const float f1 = 2950.f + 900.f * std::sin(v.t * 95.f);
                    const float f2 = 5420.f + 1200.f * std::cos(v.t * 130.f);
                    v.phase += kTwoPi * f1 * dt;
                    const float burst = std::exp(-u * 6.5f) * 0.65f + (std::fabs(n) > 0.72f ? 0.35f : 0.f) * (1.f - u);
                    s_cue = (std::sin(v.phase) * 0.45f + std::sin(v.t * kTwoPi * f2) * 0.35f + n * 0.45f) * burst * 0.46f;
                    break;
                }
                case SoundCue::StarterCrank: {
                    const float pulse = 0.55f + 0.45f * std::sin(v.t * kTwoPi * 6.2f);
                    v.phase += kTwoPi * (190.f + 60.f * pulse) * dt;
                    s_cue = (std::tanh(std::sin(v.phase) * 1.5f) * 0.65f + n * 0.25f) * pulse * (1.f - 0.4f * u) * 0.35f;
                    break;
                }
                case SoundCue::TyreBurst: {
                    const float bang = std::exp(-u * 18.f) * std::sin(v.t * kTwoPi * 160.f);
                    const float air = std::exp(-u * 4.5f) * n * 0.55f;
                    s_cue = (bang * 0.85f + air) * 0.60f;
                    break;
                }
                case SoundCue::PanelRattle: {
                    const float cl = 0.5f + 0.5f * std::sin(v.t * kTwoPi * 24.f);
                    v.phase += kTwoPi * 620.f * dt;
                    s_cue = (std::sin(v.phase) * 0.5f + n * 0.45f) * cl * (1.f - u) * 0.32f;
                    break;
                }
                case SoundCue::SuspThud: {
                    const float hz = 78.f * (1.f - 0.55f * u);
                    v.phase += kTwoPi * hz * dt;
                    s_cue = std::sin(v.phase) * std::exp(-u * 5.5f) * 0.55f;
                    break;
                }
                case SoundCue::FireRoar: {
                    const float swell = std::sin(u * 3.14159265f);
                    v.phase += kTwoPi * 140.f * dt;
                    s_cue = (n * 0.65f + std::sin(v.phase + 0.8f * n) * 0.35f) * swell * 0.48f;
                    break;
                }
                case SoundCue::ExplosionBoom: {
                    const float hz = 92.f * std::exp(-u * 2.2f) + 22.f;
                    v.phase += kTwoPi * hz * dt;
                    const float shock = std::sin(v.phase) * std::exp(-u * 3.2f);
                    const float blast = n * std::exp(-u * 2.6f) * 0.85f;
                    s_cue = std::tanh((shock * 1.25f + blast) * 1.4f) * 0.72f;
                    break;
                }
                case SoundCue::BailRoll: {
                    const float beat = 0.5f + 0.5f * std::sin(v.t * kTwoPi * 9.f);
                    v.phase += kTwoPi * 95.f * dt;
                    s_cue = (std::sin(v.phase) * 0.55f + n * 0.55f) * beat * (1.f - u) * 0.42f;
                    break;
                }
                case SoundCue::CycleBell: {
                    v.phase += kTwoPi * 2420.f * dt;
                    const float p2 = v.t * kTwoPi * 4985.f;
                    const float p3 = v.t * kTwoPi * 2431.f;
                    const float ring = (0.55f * std::sin(v.phase) + 0.30f * std::sin(p3) + 0.25f * std::sin(p2));
                    s_cue = ring * std::exp(-u * 4.8f) * 0.45f;
                    break;
                }
                }

                if (v.phase > kTwoPi * 100.f) v.phase -= kTwoPi * 100.f;
                v.t += dt;

                out_l += s_cue * v.amp * cue_gl[c];
                out_r += s_cue * v.amp * cue_gr[c];
            }
        }

        left[i]  = clampf(left[i]  + std::tanh(out_l), -1.0f, 1.0f);
        right[i] = clampf(right[i] + std::tanh(out_r), -1.0f, 1.0f);
    }
}

}} // namespace trmod::veh
