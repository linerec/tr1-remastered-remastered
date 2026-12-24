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
    case Timbre::OldSix:                                    // speaks for itself (old_six.h)
    case Timbre::PedalSilent:
    default:
        return {0, 128, {120.f, 240.f, 480.f, 960.f}, {1.5f, 1.5f, 1.5f, 1.5f}, {0.f, 0.f, 0.f, 0.f}, 0.f, 1.0f, 0.f};
    }
}

constexpr float kWind = .62f, kTyre = 1.55f, kSix = .62f;        // at 380 units a tick, 95 km/h; the engine of the open car beside the others

struct Motor {
    float idle, base, sweep, engine, exhaust, shift, cutoff, uneven;
};
constexpr Motor motors[] = {
    {820, .64f, 1.23f, .108f,.079f,.092f,385,.035f},
    {820, .70f, 1.23f, .106f,.085f,.103f,340,.14f},
    {720, .71f, 1.01f, .125f,.094f,.141f,280,.09f},
    {950, .74f, 1.53f, .116f,.086f,.114f,610,.02f},
    {950, .80f, 1.64f, .119f,.123f,.121f,760,.06f},
    {620, .67f, 1.12f, .121f,.108f,.162f,250,.10f},
    {1050,.64f, 1.27f, .103f,.112f,.112f,590,.27f}
};

float sample_at(const DriveBank::PCM& x, double pos) {
    const size_t a = static_cast<size_t>(pos);
    const size_t b = a + 1 == x.size() ? 0 : a + 1;
    return (x[a] + (x[b] - x[a]) * static_cast<float>(pos - a)) / 32768.f;
}

int effect(SoundCue cue, int variant) {
    switch (cue) {
    case SoundCue::CrashThud: return variant;
    case SoundCue::Dent: return 2 + variant;
    case SoundCue::Crush: return 4 + variant;
    case SoundCue::MetalScrape: return 6;
    case SoundCue::GlassShatter: return 7;
    case SoundCue::LampBreak: return 8;
    case SoundCue::PanelTear: return 9;
    case SoundCue::TyreBurst: return 10;
    case SoundCue::SuspThud: return 11;
    case SoundCue::FireRoar: return 12;
    case SoundCue::ExplosionBoom: return 13;
    case SoundCue::BikeSlide: return 14;
    case SoundCue::DoorClunk: return 15;
    case SoundCue::GlassCrack: return 16;
    default: return -1;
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
    case SoundCue::DoorClunk:
    case SoundCue::DoorThin:      return 0.34f;
    default:                      return 0.25f;
    }
}

} // namespace

bool DriveBank::decode(const std::vector<uint8_t>& bytes) {
    // TRV1: little-endian clip count, then (frame count, mono PCM16 at 44100 Hz).
    if (bytes.size() < 8 || bytes.size() > 16 * 1024 * 1024 || std::memcmp(bytes.data(), "TRV1", 4)) return false;
    size_t at = 4;
    auto word = [&]() {
        uint32_t n;
        std::memcpy(&n, bytes.data() + at, 4);
        at += 4;
        return n;
    };
    static_assert(models * layers + effects <= 64, "clip start mask capacity");
    if (word() != clips_.size()) return false;
    DriveBank staged;
    for (auto& x : staged.clips_) {
        if (bytes.size() - at < 4) return false;
        const uint32_t n = word();
        if (n < 256 || n > 44100 * 6 || n > (bytes.size() - at) / 2) return false;
        x.resize(n);
        std::memcpy(x.data(), bytes.data() + at, n * 2);
        at += n * 2;
    }
    if (at != bytes.size()) return false;
    clips_.swap(staged.clips_);
    return true;
}

int drive_model(int object, const char* id) {
    if (id && !std::strcmp(id, "aldwych_special")) return 4;
    switch (object) {
    case 139: return 0;
    case 137: return 1;
    case 140: return 2;
    case 119: return 3;
    case 138: return 5;
    case 182: return 6;
    default: return -1;
    }
}

SoundCue impact_sound(float loss, bool two_wheels) {
    if (loss < 32.f) return SoundCue::CrashThud;
    if (two_wheels) return SoundCue::BikeSlide;
    return loss < 85.f ? SoundCue::Dent : SoundCue::Crush;
}

BreakSounds break_sounds(const VehicleDef& def, const DamageEvents& ev) {
    auto bit = [](int i) { return i > 0 && i < 32 ? 1u << i : 0u; };
    uint32_t lamps = 0, tyres = 0;
    for (int i = 0; i < def.light_count; ++i) lamps |= bit(def.lights[i].bone);
    for (int i = 0; i < def.wheel_count; ++i) tyres |= bit(def.wheels[i].tyre_bone);
    return {(ev.shattered_glass & lamps) != 0, (ev.shattered_glass & ~lamps) != 0,
            (ev.detached_bones & ~tyres) != 0};
}

void VehicleAudio::bind(const DriveBank* bank) {
    if (bank && !bank->ready()) bank = nullptr;
    if (bank_ == bank) return;
    bank_ = bank;
    reset();
}

void VehicleAudio::reset() {
    drive_ = Drive{};
    variation_ = 17;
    starts_ = 0;
    cur_ = AudioParams{};
    target_ = AudioParams{};
    for (int i = 0; i < kCueVoices; ++i) cues_[i] = CueVoice{};
    intake_ = road_ = tread_ = scrub_ = wobble_ = 0.f;
    crosswind_ = gust_ = shift_env_ = 0.f;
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
    six_.quiet();
    horn_tail_ = 0;
    res_timbre_ = -1;
    res_rate_ = 0.f;
}

void VehicleAudio::set(const AudioParams& p) {
    AudioParams clean = p;
    clean.rpm = clampf(san(p.rpm, 850.f), 0.f, 18000.f);
    clean.redline = clampf(san(p.redline, 6500.f), 1000.f, 18000.f);
    clean.load = clampf(san(p.load, 0.f), 0.f, 1.f);
    clean.speed = clampf(san(p.speed, 0.f), -500.f, 900.f);
    clean.top_speed = clampf(san(p.top_speed, 220.f), 20.f, 900.f);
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
    const bool powered_on = (clean.on && clean.timbre != Timbre::PedalSilent && clean.timbre != Timbre::OldSix);
    if (powered_on && clean.backfire && !prev_backfire_) {
        pop_ = std::max(pop_, 0.95f);
    }
    prev_backfire_ = (powered_on && clean.backfire);

    if (powered_on && clean.timbre == Timbre::Turbo6 &&
        (prev_turbo_ - clean.turbo > 0.14f || (clean.shift_dip && prev_turbo_ > 0.25f))) {
        flutter_env_ = std::max(flutter_env_, std::min(1.f, prev_turbo_));
    }
    prev_turbo_ = powered_on ? clean.turbo : 0.f;

    // Short driveline take-up when torque returns after a loaded shift.
    if (powered_on && target_.on && target_.shift_dip && !clean.shift_dip)
        shift_env_ = clean.load;
    if (bank_ && powered_on && clean.model >= 0 && clean.model < DriveBank::models) {
        if (drive_.model != clean.model) {
            drive_ = Drive{};
            drive_.model = clean.model;
        } else if (target_.on && clean.shift_dip && clean.gear > 0 && clean.gear != target_.gear) {
            const bool up = clean.gear > target_.gear;
            drive_.shift = clean.model * DriveBank::layers + (up ? 3 : 4);
            drive_.shift_pos = 0;
            drive_.shift_gain = (up ? 1.14f : .34f) + .035f * next_noise(variation_);
        }
    } else if (powered_on) drive_.model = -1;
    if (!powered_on) drive_.shift = -1;
    target_ = clean;
}

void VehicleAudio::trigger(SoundCue cue, float intensity, float pan) {
    // Drop non-positive or non-finite triggers before reserving a voice slot
    if (!std::isfinite(intensity) || intensity <= 1e-4f) return;
    const float amp = clampf(intensity, 0.f, 1.5f);
    const float pn = clampf(san(pan, 0.f), -1.f, 1.f);

    // A parked car can absorb a single hit over several physics ticks.
    // Keep its dominant impact and each distinct material, even if the
    // following ticks fall into a lighter damage band.
    auto impact = [](SoundCue c) {
        return c == SoundCue::CrashThud || c == SoundCue::Dent ||
               c == SoundCue::Crush || c == SoundCue::BikeSlide;
    };
    const bool material = cue == SoundCue::LampBreak || cue == SoundCue::PanelTear ||
        cue == SoundCue::GlassShatter || cue == SoundCue::GlassCrack || cue == SoundCue::TyreBurst;
    const float hold = cue == SoundCue::MetalScrape ? .46f : impact(cue) ? .135f : material ? .085f : 0.f;
    for (const auto& v : cues_) {
        if (!v.active || v.t >= hold || std::fabs(v.pan - pn) >= .28f) continue;
        if ((v.cue == cue || (impact(cue) && impact(v.cue))) && amp <= 1.25f * v.amp) return;
    }
    int slot = -1;
    float best_age = -1.f;
    for (int i = 0; i < kCueVoices; ++i) {
        if (!cues_[i].active) { slot = i; break; }
        const float prog = (cues_[i].dur > 0.f) ? (cues_[i].t / cues_[i].dur) : 1.f;
        if (prog > best_age) { best_age = prog; slot = i; }
    }
    if (slot < 0) slot = 0;
    auto& v = cues_[slot];
    v = {cue, 0.f, cue_duration(cue), amp, pn, 0.f, true};
    const int fx = bank_ ? effect(cue, next_noise(variation_) > 0 ? 1 : 0) : -1;
    if (fx >= 0) {
        v.sample = DriveBank::models * DriveBank::layers + fx;
        v.rate = 1.f + .056f * next_noise(variation_);
        v.dur = static_cast<float>(bank_->clip(v.sample).size()) / (44100.f * v.rate);
    } else {
        if (cue == SoundCue::LampBreak || cue == SoundCue::GlassCrack) { v.cue = SoundCue::GlassShatter; v.amp *= .55f; }
        if (cue == SoundCue::Dent || cue == SoundCue::Crush) v.cue = SoundCue::CrashThud;
        if (cue == SoundCue::PanelTear) v.cue = SoundCue::PanelRattle;
        if (cue == SoundCue::BikeSlide) v.cue = SoundCue::MetalScrape;
    }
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
    const bool six = target_.timbre == Timbre::OldSix && (target_.on || !six_.sleeping());
    const bool engine_want = (target_.on && target_.timbre != Timbre::PedalSilent && !six);
    const bool bulb = target_.horn == HornKind::Bulb;
    if (bulb && target_.horn_on) horn_tail_ = .8f;
    const bool horn_cont = (target_.horn_on && target_.horn != HornKind::CycleBell && !bulb);
    const bool any_cont = engine_want || six || horn_tail_ > 0 || on_env_ > 1e-4f || horn_cont || target_.alarm_on ||
                          target_.fire_intensity > 1e-3f || cur_.fire_intensity > 1e-3f ||
                          target_.skid_slip > 0.05f || cur_.skid_slip > 1e-3f ||
                          target_.rim_spark > 1e-3f || cur_.rim_spark > 1e-3f ||
                          std::fabs(target_.speed) > 2.f || std::fabs(cur_.speed) > 0.5f ||
                          pop_ > 1e-4f || flutter_env_ > 1e-4f || skid_lp_ > 1e-4f;

    if (!any_cue && !any_cont) {
        // Clear dormant continuous envelopes cleanly before sleeping so waking on a cue cannot replay stale state
        on_env_ = pop_ = flutter_env_ = skid_lp_ = wind_lp_ = fire_lp_ = rim_lp_ = out_lp_ = 0.f;
        intake_ = road_ = tread_ = scrub_ = wobble_ = 0.f;
        crosswind_ = gust_ = shift_env_ = 0.f;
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

    const Motor* motor = bank_ && drive_.model >= 0 ? &motors[drive_.model] : nullptr;
    if (motor && engine_want && drive_.pos[0] == 0)
        starts_ |= uint64_t{7} << (drive_.model * DriveBank::layers);
    const float pipe_cut = motor ? 1.f - std::exp(-kTwoPi * motor->cutoff * dt) : 0.f;
    const float low_cut = 1.f - std::exp(-kTwoPi * 37.f * dt);
    const float e_on_up = ease_coeff(sr, 40.f);
    const float e_on_dn = ease_coeff(sr, 80.f);
    const float e_param = ease_coeff(sr, 35.f);
    // The transmission already moves the crank into the new ratio.
    // Unload the exhaust briefly, then bring torque back under tension.
    const float load = target_.load * (target_.shift_dip ? 0.12f : 1.f);
    const float e_load = ease_coeff(sr, target_.shift_dip ? 15.f : 48.f);
    const float d_shift = decay_coeff(sr, 54.f);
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
        cur_.load += (load - cur_.load) * e_load;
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
        const float under = 1.f - .16f * clampf(std::fabs(cur_.speed) / 380.f, 0.f, 1.f);       // the air takes over from the engine
        float mono = 0.f, side = 0.f;
        if (shift_env_ > .0001f) shift_env_ *= d_shift;
        else shift_env_ = 0.f;

        // 1. Engine synthesis (5 powered timbres)
        if (on_env_ > 1e-4f && prof.firings_per_2rev > 0) {
            const float eff_rpm = std::max(250.f, cur_.rpm);
            const float eff_load = cur_.load;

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
            const float in_pipe = blow - 0.34f * back_;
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
                const float t_hz = 1100.f + 1720.f * clampf(cur_.turbo, 0.f, 1.2f);
                turbo_phase_ += kTwoPi * t_hz * dt;
                if (turbo_phase_ > kTwoPi) turbo_phase_ -= kTwoPi;
                eng += (std::sin(turbo_phase_) * 0.027f + hiss_ * 0.10f) * cur_.turbo;
                if (flutter_env_ > 1e-4f) {
                    const float flut_mod = 0.5f + 0.5f * std::sin(rev_clock_ * kTwoPi * 18.0f);
                    eng += hiss_ * flutter_env_ * flut_mod * 0.45f;
                }
            }

            // Crank and firing orders share the two-revolution phase with
            // the exhaust. Keep the intake pulse through overrun, with a
            // deeper induction growl as the throttle opens under load.
            const float crank = kTwoPi * phase_;
            const float firing = crank * (0.5f * prof.firings_per_2rev);
            const float pulse = std::sin(firing);
            intake_ += (n - intake_) * (0.022f + 0.036f*high);
            const float induction = std::sin(crank - 0.6f) * (0.17f + prof.uneven)
                                  + pulse * 0.23f + intake_ * (1.35f + pulse);
            eng = eng * (0.48f + 0.20f*eff_load) + induction *
                  (0.26f + 0.74f*eff_load) * (spark_cut ? 0.22f : 1.f);
            eng += shift_env_ * (1.f - shift_env_) * (0.68f * std::sin(crank) + intake_);
            eng = std::tanh(eng * prof.drive);
            const float lp_cut = 0.085f + 0.14f * eff_load + 0.085f * high;
            out_lp_ += (eng - out_lp_) * lp_cut;
            if (!motor) {
                mono += out_lp_ * (0.30f + 0.18f * eff_load + 0.05f * high) * on_env_ * under;
            } else {
                // Continuous fractional cursors. Only the crank and firing orders are
                // phase locked. The three microphone layers drift independently.
                auto& d = drive_;
                const int index = d.model * DriveBank::layers;
                const float h = clampf((eff_rpm - motor->idle) / std::max(1000.f, target_.redline - motor->idle), 0.f, 1.f);
                auto loop = [&](int layer, float ratio) {
                    const auto& pcm = bank_->clip(index + layer);
                    double& cursor = d.pos[layer];
                    const float out = sample_at(pcm, cursor);
                    cursor += ratio * 44100.0 / sr;
                    if (cursor >= pcm.size()) cursor -= static_cast<double>(pcm.size());
                    return out / .35f;
                };
                const float bay = loop(0, motor->base + motor->sweep * h);
                const float tail = loop(1, .61f + 1.18f * h);
                const float bed = loop(2, .77f + .83f * h);
                const float half = .5f * crank;
                const float z = firing + motor->uneven * std::sin(half) + .036f * std::sin(half * 3 + .45f);
                float wave_out = std::sin(z) + (.25f + .22f*eff_load) * std::sin(2*z - .69f)
                    + (.1f + .14f*eff_load) * std::sin(3*z + .5f) + .23f * std::sin(crank + .81f);
                if (d.model == 6) wave_out += .68f*std::sin(half-.41f) + .48f*std::sin(3*half-.55f)
                    + .37f*std::sin(5*half+.2f) + .26f*std::sin(7*half)*eff_load;
                d.pipe += (wave_out - d.pipe) * pipe_cut;
                d.low += (d.pipe - d.low) * low_cut;
                const float pipe = 1.45f * std::tanh((d.pipe - d.low) * (1.1f + .95f*eff_load));
                const float exhaust = d.model == 6 ? .93f*pipe + .29f*tail + .49f*bed :
                    d.model == 3 ? .92f*pipe + .32f*tail + .32f*bed : .65f*pipe + .63f*tail + .39f*bed;
                const float cam = std::sin(crank + .5f) + .32f*std::sin(2*crank) + .24f*std::sin(half);
                const bool diesel = d.model == 2 || d.model == 5;
                const float engine = .94f*bay + (diesel ? .16f : .32f)*cam + (diesel ? .55f : .29f)*out_lp_;
                float body = engine * motor->engine * (.39f + .23f*h + .46f*eff_load)
                           + exhaust * motor->exhaust * (.31f + .15f*h + .66f*eff_load);
                if (spark_cut) body *= .28f;
                if (d.shift >= 0) {
                    if (d.shift_pos == 0) starts_ |= uint64_t{1} << d.shift;
                    const auto& x = bank_->clip(d.shift);
                    body += sample_at(x, d.shift_pos) * motor->shift * d.shift_gain;
                    d.shift_pos += 44100.0 / sr;
                    if (d.shift_pos >= x.size()) d.shift = -1;
                }
                mono += body * on_env_ * 1.33f * under;
                side += d.width[d.head] * on_env_ * .13f;
                d.width[d.head] = body;
                if (++d.head == 395) d.head = 0;
            }
        }

        if (six) {
            float beside = 0;
            mono += kSix * six_.next({target_.on, target_.shift_dip, cur_.rpm, target_.redline, cur_.load, target_.gear}, dt, beside);
            side += kSix * beside;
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
            mono += wind_lp_ * clampf(abs_spd / 110.f, 0.f, 1.f) * 0.055f;
        } else if (skid_lp_ > 0.f && cur_.skid_slip <= 0.12f) {
            skid_lp_ *= d_fw;
            if (skid_lp_ < 1e-4f) skid_lp_ = 0.f;
        }

        // 3. Tyre screech, loose surface crunch, wet spray & bare-rim grind
        const float road_speed = clampf(abs_spd / target_.top_speed, 0.f, 1.35f);
        const float pace = clampf(abs_spd / 380.f, 0.f, 1.7f);
        if (cur_.skid_slip > 0.20f) {
            const float slip_amt = clampf((cur_.skid_slip - 0.20f) / 0.80f, 0.f, 1.f);
            scrub_ += (n - scrub_) * 0.23f;
            if (target_.surface == Surface::Asphalt || target_.surface == Surface::Cobbles) {
                // The tyre chatters in and out of grip. No fixed whistle
                // and no discontinuous fractional harmonic on phase wrap.
                wobble_ += (n - wobble_) * 0.006f;
                const float hz = 520.f + 185.f*road_speed + 145.f*slip_amt + 900.f*wobble_;
                skid_phase_ += kTwoPi * hz * dt;
                if (skid_phase_ > kTwoPi) skid_phase_ -= kTwoPi;
                const float sc = std::sin(skid_phase_) * (0.30f + 2.f*wobble_) + 1.55f*scrub_;
                mono += sc * slip_amt * (1.f - 0.50f*target_.wet) * 0.19f;
            } else {
                mono += (scrub_ + n*0.18f) * slip_amt * 0.30f;
            }
        }
        if (target_.wet > 0.10f && abs_spd > 15.f) {
            const float sp = (std::min)(1.6f, std::pow(pace, 1.2f)) * target_.wet;
            mono += (n - hiss_) * sp * 0.052f;
        }
        if (cur_.rim_spark > 0.02f) {
            rim_lp_ += (n - rim_lp_) * 0.35f;
            const float grind = (n - rim_lp_) * 0.6f + std::sin(skid_phase_ * 2.7f) * 0.4f;
            mono += grind * cur_.rim_spark * 0.24f;
        }

        // 4. Speed-scaled wind rush
        if (abs_spd > 20.f) {
            const float v_n = clampf(abs_spd / target_.top_speed, 0.f, 1.5f);
            wind_lp_ += (n - wind_lp_) * (.030f + .018f * pace);        // the faster, the brighter
            const float open_mul = target_.open_air || target_.timbre == Timbre::OldSix ? 1.35f : 1.0f;
            // A centred motor with a wider air stream around it. Share
            // the wind between ears at low speed and open it up at pace.
            if (target_.timbre != Timbre::PedalSilent) {
                // By the speed itself, not by its share of what the car can do: 380 units a tick are 95 km/h in a saloon as in a van.
                crosswind_ += (next_noise(rng_) - crosswind_) * .075f;
                gust_ += (crosswind_ - gust_) * .008f;
                const float rush = kWind * std::pow(pace, 1.9f) * open_mul * (1.f + 1.6f * gust_);
                side += (crosswind_ - gust_) * .46f * rush;
                mono += wind_lp_ * rush;
            } else {
                mono += wind_lp_ * (v_n * v_n) * 0.24f * open_mul;
            }
            if (target_.timbre != Timbre::PedalSilent) {
                const float noise = next_noise(rng_);
                road_ += (noise - road_) * 0.025f;
                tread_ += (noise - tread_) * 0.115f;
                const float rough = target_.surface == Surface::Asphalt ? 0.09f : 0.22f;
                mono += (road_ * 0.48f + (tread_ - road_) * rough) * kTyre * std::pow(pace, 1.25f);
            }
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
        if (horn_tail_ > 0) { mono += six_.horn(target_.horn_on && bulb, dt); horn_tail_ -= dt; }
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
        if ((mono != 0.f || side != 0.f) && cur_.gain > 1e-4f) {
            const float p = clampf(cur_.pan, -1.f, 1.f);
            const float gl = std::sqrt((1.f - p) * 0.5f) * kSqrt2;
            const float gr = std::sqrt((1.f + p) * 0.5f) * kSqrt2;
            out_l = (mono + side) * cur_.gain * gl;
            out_r = (mono - side) * cur_.gain * gr;
        }

        // 7. Bounded discrete SoundCue voices (precomputed constant-power pan gains)
        if (any_cue) {
            for (int c = 0; c < kCueVoices; ++c) {
                CueVoice& v = cues_[c];
                if (!v.active) continue;
                const float u = v.t / std::max(0.01f, v.dur);
                if (u >= 1.0f) { v.active = false; continue; }

                if (v.sample >= 0) {
                    if (v.t == 0) starts_ |= uint64_t{1} << v.sample;
                    const auto& x = bank_->clip(v.sample);
                    const double pos = v.t * 44100.0 * v.rate;
                    if (pos >= x.size()) { v.active = false; continue; }
                    const float y = sample_at(x, pos) * v.amp;
                    out_l += y * cue_gl[c];
                    out_r += y * cue_gr[c];
                    v.t += dt;
                    continue;
                }
                float s_cue = 0.f;
                const float env = std::exp(-u * 4.2f);
                switch (v.cue) {
                default: break;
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
                case SoundCue::DoorClunk:
                case SoundCue::DoorThin: {
                    // A few notes of the panel, the latch, and the latch again as the leaf comes back. The old one: ash and thin steel, no window, no seal.
                    struct Tone { float hz, amp, fall; };
                    static const Tone heavy[6] = {{74, 1.f, 26}, {131, .62f, 34}, {212, .34f, 48}, {355, .20f, 70}, {760, .10f, 120}, {1480, .05f, 190}};
                    static const Tone thin[6] = {{168, .55f, 46}, {294, .62f, 52}, {471, .48f, 60}, {835, .34f, 84}, {1390, .24f, 110}, {2420, .15f, 150}};
                    const bool old = v.cue == SoundCue::DoorThin;
                    const Tone* const q = old ? thin : heavy;
                    const float again = old ? .046f : .031f, t2 = v.t - again;
                    for (int k = 0; k < 6; ++k) {
                        s_cue += q[k].amp * std::exp(-q[k].fall * v.t) * std::sin(kTwoPi * q[k].hz * v.t);
                        if (t2 > 0) s_cue += .42f * q[k].amp * std::exp(-1.3f * q[k].fall * t2) * std::sin(kTwoPi * q[k].hz * 1.06f * t2);
                    }
                    v.phase += (n - v.phase) * (old ? .55f : .30f);
                    s_cue += v.phase * (std::exp(-v.t * 420.f) * .8f + (t2 > 0 ? std::exp(-t2 * 520.f) * .6f : 0.f) + (old ? .10f * std::exp(-v.t * 24.f) * (.5f + .5f * std::sin(kTwoPi * 41.f * v.t)) : .16f * std::exp(-v.t * 40.f)));
                    s_cue *= old ? .42f : .46f;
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
