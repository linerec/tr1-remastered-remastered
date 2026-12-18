// Multi-timbre 44.1 kHz procedural vehicle synthesizer and bounded discrete SoundCue mixer.
#pragma once
#include <cstdint>
#include "vehicle_def.h"
#include "vehicle_sim.h"

namespace trmod { namespace veh {

enum class SoundCue : uint8_t {
    CrashThud, MetalScrape, GlassShatter, StarterCrank, TyreBurst,
    PanelRattle, SuspThud, FireRoar, ExplosionBoom, BailRoll, CycleBell
};

struct SoundTrigger { SoundCue cue; float intensity = 1.f; float pan = 0.f; };

struct AudioParams {
    bool on = false;
    Timbre timbre = Timbre::Inline4;
    HornKind horn = HornKind::DualTone;
    float rpm = 850, redline = 6500, load = 0, speed = 0, top_speed = 220;
    float turbo = 0, skid_slip = 0, rim_spark = 0, fire_intensity = 0, gain = 0.85f, pan = 0;
    Surface surface = Surface::Asphalt;
    float wet = 0;
    bool shift_dip = false, backfire = false, misfire = false, rev_cut = false;
    bool horn_on = false, alarm_on = false, nitrous = false, open_air = false;
};

class VehicleAudio {
public:
    void reset();
    void set(const AudioParams& p);
    void trigger(SoundCue cue, float intensity = 1.f, float pan = 0.f);
    void render(float* left, float* right, int frames, float sample_rate = 44100.f);
private:
    AudioParams cur_{}, target_{};
    static constexpr int kCueVoices = 8;
    struct CueVoice { SoundCue cue{}; float t = 0, dur = 0, amp = 0, pan = 0, phase = 0; bool active = false; };
    CueVoice cues_[kCueVoices]{};
    float phase_ = 0, turbo_phase_ = 0, horn_phase_ = 0, horn_phase2_ = 0;
    float alarm_clock_ = 0, skid_phase_ = 0, freewheel_phase_ = 0, wind_lp_ = 0, out_lp_ = 0;
    float pipe_[512] = {};
    int pipe_idx_ = 0;
    uint32_t rng_ = 0x12345678u;
    struct Biquad { float b0=0,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0; };
    Biquad res_[4]{};

    // Internal synthesis envelopes & filter configuration cache
    float on_env_ = 0, bang_ = 0, bang_gain_ = 1, rise_ = 0, puff_ = 0, pop_ = 0;
    float back_ = 0, hiss_ = 0, dc_ = 0, prev_turbo_ = 0, flutter_env_ = 0;
    float fire_lp_ = 0, skid_lp_ = 0, rim_lp_ = 0, rev_clock_ = 0;
    bool prev_backfire_ = false, prev_bell_horn_ = false;
    int res_timbre_ = -1;
    float res_rate_ = 0;
};

}} // namespace trmod::veh
