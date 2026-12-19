// Header-only audio bridge between TR1 vehicle runtime and sound_mix.cpp.
// Keeps src/sound.h completely untouched per CONTRACT.md.
#pragma once
#include <cstdint>
#include <mutex>
#include "vehicle_audio.h"

namespace trmod { namespace veh_audio {

constexpr int kCueQueueCap = 32;

struct CueEvent {
    veh::SoundTrigger trig{};
    bool              positioned = false;
    float             pos[3] = {0.0f, 0.0f, 0.0f}; // world blocks (x, y, z) when positioned
};

struct Snapshot {
    bool              active = false;
    bool              reset_pending = false;
    veh::AudioParams  params{};
    float             pos[3] = {0.0f, 0.0f, 0.0f}; // world blocks (x, y, z)
    float             volume_scale = 0.85f;
};

struct BridgeState {
    std::mutex mu;
    Snapshot   snap{};
    CueEvent   cues[kCueQueueCap]{};
    int        cue_count = 0;
};

inline BridgeState& state() {
    static BridgeState s;
    return s;
}

inline void publish(const veh::AudioParams& p, float x_blk, float y_blk, float z_blk, float volume_scale = 0.85f) {
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    s.snap.active = p.on || p.horn_on || p.alarm_on || p.fire_intensity > 0.02f || p.skid_slip > 0.05f || p.rim_spark > 0.05f;
    s.snap.params = p;
    s.snap.pos[0] = x_blk;
    s.snap.pos[1] = y_blk;
    s.snap.pos[2] = z_blk;
    s.snap.volume_scale = volume_scale;
}

inline void push_cue(veh::SoundCue cue, float intensity = 1.0f, float pan = 0.0f) {
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    if (s.cue_count < kCueQueueCap) {
        CueEvent e{};
        e.trig = veh::SoundTrigger{cue, intensity, pan};
        e.positioned = false;
        s.cues[s.cue_count++] = e;
    }
}

inline void push_cue_3d(veh::SoundCue cue, float intensity, float x_blk, float y_blk, float z_blk) {
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    if (s.cue_count < kCueQueueCap) {
        CueEvent e{};
        e.trig = veh::SoundTrigger{cue, intensity, 0.0f};
        e.positioned = true;
        e.pos[0] = x_blk;
        e.pos[1] = y_blk;
        e.pos[2] = z_blk;
        s.cues[s.cue_count++] = e;
    }
}

inline void reset() {
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    s.snap = Snapshot{};
    s.snap.reset_pending = true;
    s.cue_count = 0;
}

inline int drain(Snapshot& out_snap, CueEvent* out_cues, int max_cues) {
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    out_snap = s.snap;
    s.snap.reset_pending = false;
    const int n = (s.cue_count < max_cues) ? s.cue_count : max_cues;
    for (int i = 0; i < n; ++i) out_cues[i] = s.cues[i];
    if (n < s.cue_count) {
        for (int i = n; i < s.cue_count; ++i) s.cues[i - n] = s.cues[i];
        s.cue_count -= n;
    } else {
        s.cue_count = 0;
    }
    return n;
}

}} // namespace trmod::veh_audio
