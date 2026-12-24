// Header-only audio bridge between TR1 vehicle runtime and sound_mix.cpp.
// Keeps src/sound.h completely untouched per CONTRACT.md. The game's threads take turns among themselves; the audio thread
// (drain) never waits for any of them: it takes the newest snapshot of three and what has come in on a ring.
#pragma once
#include <atomic>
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
    std::mutex mu;                                      // among those who tell; never taken by drain()
    Snapshot   snap{}, slot[3]{};                       // theirs; one of theirs, one between, one of the audio thread
    unsigned   back = 0, front = 2;                     // front is the audio thread's
    std::atomic<unsigned> middle{1};                    // 4: not yet seen
    CueEvent   cues[kCueQueueCap * 2]{};
    std::atomic<unsigned> in{0}, out{0}, skip{0};       // cues before skip are forgotten
    std::atomic<unsigned> resets{0};
    unsigned   seen = 0;
};

inline BridgeState& state() {
    static BridgeState s;
    return s;
}
inline void hand_over(BridgeState& s) {                 // under mu
    s.slot[s.back] = s.snap;
    s.back = s.middle.exchange(s.back | 4, std::memory_order_acq_rel) & 3;
}
inline void push(BridgeState& s, const CueEvent& e) {   // under mu
    const unsigned w = s.in.load(std::memory_order_relaxed);
    if (w - s.out.load(std::memory_order_acquire) >= unsigned(kCueQueueCap)) return;
    s.cues[w % unsigned(kCueQueueCap * 2)] = e;
    s.in.store(w + 1, std::memory_order_release);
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
    hand_over(s);
}

inline void push_cue(veh::SoundCue cue, float intensity = 1.0f, float pan = 0.0f) {
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    CueEvent e{};
    e.trig = veh::SoundTrigger{cue, intensity, pan};
    push(s, e);
}

inline void push_cue_3d(veh::SoundCue cue, float intensity, float x_blk, float y_blk, float z_blk) {
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    CueEvent e{};
    e.trig = veh::SoundTrigger{cue, intensity, 0.0f};
    e.positioned = true;
    e.pos[0] = x_blk;
    e.pos[1] = y_blk;
    e.pos[2] = z_blk;
    push(s, e);
}

inline void reset() {
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    s.snap = Snapshot{};
    s.skip.store(s.in.load(std::memory_order_relaxed), std::memory_order_release);
    hand_over(s);
    s.resets.fetch_add(1, std::memory_order_release);
}

inline int drain(Snapshot& out_snap, CueEvent* out_cues, int max_cues) {
    auto& s = state();
    const unsigned resets = s.resets.load(std::memory_order_acquire);
    if (s.middle.load(std::memory_order_acquire) & 4) s.front = s.middle.exchange(s.front, std::memory_order_acq_rel) & 3;
    out_snap = s.slot[s.front];
    out_snap.reset_pending = resets != s.seen;
    s.seen = resets;
    const unsigned skip = s.skip.load(std::memory_order_acquire), w = s.in.load(std::memory_order_acquire);
    unsigned r = s.out.load(std::memory_order_relaxed);
    if (int(skip - r) > 0) r = skip;
    int n = 0;
    for (; r != w && n < max_cues; ++r) out_cues[n++] = s.cues[r % unsigned(kCueQueueCap * 2)];
    s.out.store(r, std::memory_order_release);
    return n;
}

} }  // namespace trmod::veh_audio
