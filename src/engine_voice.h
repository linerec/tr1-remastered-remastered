// The motorbike's engine as the sound mixer plays it (sound_mix.cpp): an old parallel twin made of its own firing
// pulses, at any speed and load, so there is no recording to loop or stretch. Audio thread only, except EngineSound,
// which the game thread fills in (sound::engine).
#pragma once
#include <cstddef>
#include <cstdint>

namespace trmod {

struct EngineSound {
    bool on = false;
    float rpm = 1000, load = 0;    // crankshaft turns a minute; the throttle 0..1
    float gain = 1, pan = 0;       // how loud where the listener is; -1 left .. 1 right
    // Legacy street cars send their own engine and road parameters.
    int car_model = 0, gear = 0;
    float speed = 0, top_speed = 220, redline = 6500, slip = 0;
    bool shifting = false;
};

class EngineVoice {
public:
    // Adds `frames` samples at 44100 Hz (in 16-bit units) to left / right. Silent and cheap while it is off.
    void render(float* left, float* right, size_t frames, const EngineSound& e);

private:
    struct Band { float b0 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0; void set(float hz, float q); float run(float x); };
    float noise();
    float on_ = 0, rpm_ = 1000, load_ = 0, gain_ = 0, pan_ = 0;
    double turn_ = 0;                      // the crank, in turns of the two-turn cycle (0..2)
    float bang_ = 0, bang_gain_ = 1, puff_ = 0, rise_ = 0, suck_ = 0, tick_ = 0, pop_ = 0;
    float pipe_[512] = {};                 // the exhaust: what comes back from its open end
    unsigned at_ = 0;
    float back_ = 0, low_ = 0, hiss_ = 0, dc_ = 0, out_ = 0;
    Band body_[4], intake_, valve_;
    bool ready_ = false;
    uint32_t seed_ = 0x2545F491;
};

}  // namespace trmod
