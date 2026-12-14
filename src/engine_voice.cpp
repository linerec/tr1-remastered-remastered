// The motorbike's engine. See engine_voice.h.
//
// Both cylinders of a 360-degree twin fire once in two turns, half a cycle apart: one bang a turn, 17 a second at
// idle, 108 a second near the red line. Each bang is a short rise and fall of pressure with some roar in it; it runs
// down a pipe whose open end sends part of it back upside down, and rings the silencer and the air round it (four
// resonances). The cylinders are not quite alike and no two bangs are, which is what makes it an engine and not an
// organ pipe. The throttle makes the bangs stronger and sharper and opens the intake's breath; on a closed throttle
// at speed the pipe pops.
#include "engine_voice.h"

#include <cmath>

namespace trmod {
namespace {
constexpr float kRate = 44100.0f;
float ease(float& v, float to, float ms) { v += (to - v) * (1 - std::exp(-1000.0f / (kRate * ms))); return v; }
float decay(float ms) { return std::exp(-1000.0f / (kRate * ms)); }
}

void EngineVoice::Band::set(float hz, float q) {
    const float w = 6.2831853f * hz / kRate, al = std::sin(w) / (2 * q), a0 = 1 + al;
    b0 = al / a0;
    a1 = -2 * std::cos(w) / a0;
    a2 = (1 - al) / a0;
}
float EngineVoice::Band::run(float x) {   // band pass, its peak at 1
    const float y = b0 * x + z1;
    z1 = z2 - a1 * y;
    z2 = -b0 * x - a2 * y;
    return y;
}
float EngineVoice::noise() {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return static_cast<float>(static_cast<int32_t>(seed_)) / 2147483648.0f;
}

void EngineVoice::render(float* left, float* right, size_t frames, const EngineSound& e) {
    if (!e.on && on_ < 0.001f) {
        on_ = 0;
        return;
    }
    if (!ready_) {
        ready_ = true;
        body_[0].set(88, 1.6f);
        body_[1].set(172, 2.2f);
        body_[2].set(395, 2.6f);
        body_[3].set(880, 2.0f);
        intake_.set(310, 1.2f);
        valve_.set(3300, 2.5f);
    }
    const float d_bang = decay(5.2f), d_puff = decay(8.5f), d_tick = decay(1.3f), d_pop = decay(14);
    for (size_t i = 0; i < frames; ++i) {
        ease(on_, e.on ? 1.0f : 0.0f, e.on ? 60.0f : 110.0f);
        ease(rpm_, e.rpm, 45);
        ease(load_, e.load, 40);
        ease(gain_, e.gain, 50);
        ease(pan_, e.pan, 50);
        const float revs = rpm_ / 60.0f, high = (rpm_ - 1000) / 5500;

        const double was = turn_;
        turn_ += revs / kRate;
        if ((was < 1 && turn_ >= 1) || turn_ >= 2) {
            const bool second = turn_ < 2;
            if (turn_ >= 2) turn_ -= 2;
            // the second cylinder is a little weaker, and every charge burns differently: more so at idle
            const float uneven = 0.07f + 0.20f * (1 - load_) * (1 - 0.7f * high);
            bang_gain_ = (second ? 0.84f : 1.0f) * (1 + uneven * noise()) * (0.60f + 0.40f * load_);
            bang_ = rise_ = 1;
            puff_ = bang_gain_;
            if (load_ < 0.12f && high > 0.22f && noise() > 0.80f) pop_ = 0.5f + 0.5f * std::fabs(noise());
            tick_ = 0.7f + 0.3f * noise();
        }
        if ((was < 0.5 && turn_ >= 0.5) || (was < 1.5 && turn_ >= 1.5)) { suck_ = 1; tick_ = 0.5f; }
        bang_ *= d_bang;
        rise_ *= 0.955f;
        puff_ *= d_puff;
        suck_ *= d_puff;
        tick_ *= d_tick;
        pop_ *= d_pop;

        const float n = noise();
        hiss_ += (n - hiss_) * (0.10f + 0.35f * load_);
        float blow = (bang_ - rise_) * bang_gain_ * 2.4f;                       // the pressure from the valve
        blow += hiss_ * puff_ * (0.35f + 0.65f * load_) + hiss_ * pop_ * 1.6f;
        // the pipe: there and back in 6 ms, the wave turned over and dulled at the open end
        const unsigned len = 262;
        const float ret = pipe_[(at_ - len) & 511];
        back_ += (ret - back_) * 0.42f;
        const float in = blow - 0.52f * back_;
        pipe_[at_ & 511] = in;
        ++at_;
        dc_ += (in - dc_) * 0.0016f;
        const float wave = in - dc_;

        float s = body_[0].run(wave) * 1.5f + body_[1].run(wave) * 1.25f + body_[2].run(wave) * (0.7f + 0.5f * load_) +
                  body_[3].run(wave) * (0.35f + 0.6f * load_) + wave * (0.10f + 0.16f * load_);
        s += intake_.run(hiss_ * suck_) * 1.5f * load_;
        s += valve_.run(n * tick_) * (0.10f + 0.10f * high);
        s = std::tanh(s * (1.25f + 0.75f * load_));
        const float cut = 0.16f + 0.34f * load_ + 0.12f * high;                 // a closed throttle is duller
        low_ += (s - low_) * cut;
        const float loud = 5600 * (0.78f + 0.14f * load_ + 0.10f * high) * on_ * gain_;
        out_ = low_ * loud;
        left[i] += out_ * std::sqrt((1 - pan_) * 0.5f) * 1.4142f;
        right[i] += out_ * std::sqrt((1 + pan_) * 0.5f) * 1.4142f;
    }
}

}  // namespace trmod
