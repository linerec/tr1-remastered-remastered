// The voice of an open car of 1935 (vehicle_audio.cpp): six long-stroke cylinders into one pipe of three metres, two carburettors, straight-cut
// lower gears, a starter that takes its time and a bulb horn. Nothing recorded: every cylinder breathes for itself, so it is lumpy when it idles
// (the fifth misses now and then), sulks and coughs while it is cold, is deep and even as soon as it pulls, and crackles when she lifts her foot.
// Audio thread only.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>

namespace trmod { namespace veh {

class OldSix {
public:
    struct In { bool on = false, dip = false; float rpm = 600, redline = 4200, load = 0; int gear = 0; };
    bool sleeping() const { return level_ == 0 && !started_; }
    float cold() const { return cold_; }
    void quiet() { level_ = 0; started_ = false; crank_ = cough_ = over_ = whine_ = pair_ = bulb_ = suck_ = 0; pair_on_ = pressed_ = false; }
    int missed() const { return missed_; }

    // One sample of the car, about as loud as the other engines of vehicle_audio.cpp. side: what is left of the middle.
    float next(const In& in, float dt, float& side) {
        if (dt != dt_) tune(dt);
        if (in.on && !started_) {                         // ten minutes in the coach house and she has to be asked again
            using namespace std::chrono;
            if (stood_.time_since_epoch().count()) cold_ = (std::min)(1.f, cold_ + duration<float>(steady_clock::now() - stood_).count() / 900);
            started_ = true; crank_ = cold_ > .5f ? 1.25f : .62f; clunk_ = 1; cough_in_ = 5 + 8 * std::fabs(noise());
        }
        if (!in.on && started_) { started_ = false; crank_ = 0; stood_ = std::chrono::steady_clock::now(); }
        const float n = noise();
        level_ += ((started_ ? 1.f : 0.f) - level_) * (started_ ? .002f : .0009f);
        if (!started_ && level_ < 1e-4f) level_ = 0;
        cold_ = (std::min)(1.f, (std::max)(0.f, cold_ - dt * (started_ ? (1 + 1.6f * in.load) / 110 : 0.f)));
        if (level_ == 0) return 0;

        // It turns over first, 150 turns a minute with a wheeze at every compression; then it catches, flares a little and settles.
        float turning = in.rpm;
        const bool cranking = crank_ > 0;
        if (cranking) {
            crank_ -= dt;
            if (in.load > .3f) crank_ -= dt * .8f;
            turning = 150 + 26 * std::cos(6 * kPi * turn_);
            if (crank_ <= 0) { flare_ = 1; clunk_ = .5f; }
        }
        flare_ *= flare_fall_;
        slow_ += (n - slow_) * hunt_k_;
        const float idle = (std::max)(0.f, 1 - (std::max)(0.f, turning - 780) / 420) * (1 - (std::min)(1.f, in.load * 3));      // 1 idling, 0 from a gentle pull upwards
        float rps = (std::max)(90.f, turning) / 60 * (1 + sag_) * (1 + .22f * flare_ * idle) * (1 + idle * (.9f * slow_ * (.6f + cold_)));
        sag_ *= sag_fall_;
        rps_ += (rps - rps_) * .01f;
        const float share = (std::min)(1.2f, (std::max)(0.f, (in.rpm - 600) / (std::max)(1000.f, in.redline - 600)));

        load_ += ((in.dip ? .05f : in.load) - load_) * load_k_;
        if (in.load > .45f) held_ = (std::min)(1.f, held_ + dt * 2.5f);
        else if (held_ > .5f && in.load < .12f && share > .33f && !in.dip) { over_ = (std::min)(1.f, .35f + share); held_ = 0; }
        else held_ = (std::max)(0.f, held_ - dt);
        over_ *= over_fall_;
        if (in.load > .2f) over_ *= .999f;

        // ---- the crank: a cylinder opens every third of a turn, 1 5 3 6 2 4
        const float was = turn_;
        turn_ += rps_ * dt;
        const int slot = int(turn_ * 3) % 6;
        if (int(was * 3) != int(turn_ * 3) && !cranking) {
            static const float strong[6] = {1.f, .80f, .94f, 1.05f, .90f, 1.02f};       // in firing order; the second to open is number five
            static const float late[6] = {0, .0011f, .0003f, .0005f, .0002f, .0009f};   // how far each has to the pipe, seconds
            bool miss = false;
            if (slot == 1 && idle > .3f) miss = chance(idle * (.075f + .30f * cold_));  // 10 breaths a second at most: every two to four seconds when warm
            if (cold_ > .5f && idle > .3f && slot == 4) miss = miss || chance(.10f * cold_);
            Puff& p = puff_[slot];
            p.age = -late[slot] - (idle * .0009f + .0001f) * std::fabs(noise());
            p.strong = miss ? .03f : (1 - idle * (1 - strong[slot]) * 2.1f - (1 - idle) * (1 - strong[slot]) * .8f) * (1 + (.18f * idle + .05f) * n) * (.66f - .20f * share + .54f * load_);
            p.sharp = 0;
            if (miss) { sag_ -= .050f; ++missed_; if (chance(.35f)) over_ = (std::max)(over_, .25f); }
            if (over_ > .06f && chance(.34f * over_)) { p.sharp = (.8f + 1.3f * std::fabs(noise())) * (std::min)(1.f, .5f + over_); }
            knock_ = .5f + .5f * std::fabs(n);
        }
        if (turn_ >= 2) turn_ -= 2;

        // ---- what comes out of the ports
        const float k = 1 / (.0011f + .058f / (std::max)(5.f, rps_));                     // how fast a cylinder empties: by the crank, and a little by itself
        float blow = 0, sharp = 0, open_now = 0;
        for (Puff& p : puff_) {
            p.age += dt;
            if (p.age <= 0 || p.strong + p.sharp < 1e-4f) continue;
            const float t = p.age * k;
            if (t > 9) { p.strong = p.sharp = 0; continue; }
            const float open = (1 - std::exp(-t * 7)) * std::exp(-t);
            blow += open * p.strong;
            open_now += open * open * p.strong;
            if (p.sharp > 0) sharp += p.sharp * (std::exp(-p.age * 1100) * (.6f + 1.2f * n) + .5f * std::exp(-p.age * 190) * hiss_ * 2);
        }
        hiss_ += (n - hiss_) * .34f;
        // Three metres of pipe: what comes back from the far end meets the next breath.
        const float back = pipe_[(at_ - run_) & kMask];
        echo_ += (back - echo_) * echo_k_;
        const float wave = blow * 1.5f + sharp * 2.6f - .52f * echo_;
        pipe_[at_] = wave;
        at_ = (at_ + 1) & kMask;
        dc_ += (wave - dc_) * dc_k_;
        const float x = std::tanh((wave - dc_) * 1.6f) * .8f;                            // loud gas is not a clean wave
        // The silencer lets the deep part through and leaks a little of the rest; the tail pipe has notes of its own.
        box_ += (x - box_) * box_k_; box2_ += (box_ - box2_) * box_k_;
        const float leak = .22f + .26f * load_ + .16f * share;
        const float chuff = chuff_[0].run(n * open_now) * .9f + chuff_[1].run(n * open_now) * (.35f + .9f * load_);     // the breath itself: puh, puh, puh
        float tail = body_[0].run(x) * 1.10f + body_[1].run(x) * .95f + body_[2].run(x) * (.65f + .35f * load_) + body_[3].run(x) * (.32f + .55f * load_ + .2f * share) + box2_ * .40f + (x - box_) * leak + sharp * .9f + chuff * (.75f + .35f * share + 1.5f * idle);

        // ---- the front of the car: two carburettors, tappets, the timing gears, and what each blow does to the bulkhead
        const float draw = .5f - .5f * std::cos(2 * kPi * 3 * turn_ + .9f);
        air_ += (n - air_) * air_k_;
        float front = throat_[0].run(air_ * draw) * (.10f + 2.3f * load_ * load_) + throat_[1].run(air_ * draw) * (.06f + 1.5f * load_);
        front += .16f * load_ * std::sin(2 * kPi * 3 * turn_ + .4f) + .10f * std::sin(2 * kPi * turn_ + 1);
        knock_ *= knock_fall_;
        front += thump_.run(knock_ * n) * (.35f + .35f * load_ + .25f * cold_);
        const int tap = int(turn_ * 6);
        if (tap != tap_) { tap_ = tap; tick_ = (.35f + .65f * std::fabs(noise())) * (tap % 4 == 1 ? 1.5f : 1.f); }
        tick_ *= tick_fall_;
        front += valve_.run(tick_ * n) * (.34f + .26f * cold_) * (1 - .45f * load_);
        if (cranking) front += starter(n, dt) ;

        // ---- straight teeth: the constant pair turns with the engine, the second pair slower; top gear is driven straight through
        const int g = in.gear < 0 ? 1 : in.gear;
        const float bite = g == 1 ? 1.f : g == 2 ? .80f : g == 3 ? .30f : 0.f;
        whine_ += (((in.dip || g == 0) ? 0.f : bite * (.30f + .70f * std::fabs(load_ - .18f)) * (std::min)(1.f, share * 3 + .12f)) - whine_) * whine_k_;
        mesh_ += rps_ * 17 * dt; mesh_ -= std::floor(mesh_);
        mesh2_ += rps_ * (g == 1 ? 8.21f : g == 2 ? 11.72f : 14.1f) * dt; mesh2_ -= std::floor(mesh2_);
        const float a = 2 * kPi * mesh_, b = 2 * kPi * mesh2_, shaft = 1 + .28f * std::sin(2 * kPi * turn_) + .3f * slow_ * 4;
        const float teeth = (std::sin(a + .35f * std::sin(b)) + .38f * std::sin(2 * a + 1) + .13f * std::sin(3 * a)) * .55f + (std::sin(b) + .55f * std::sin(2 * b + .7f) + .25f * std::sin(3 * b + .2f) + .10f * std::sin(4 * b)) * .75f;
        front += .30f * whine_ * shaft * teeth;
        if (in.dip != dip_) { dip_ = in.dip; if (!dip_) clunk_ = (std::max)(clunk_, .45f); }
        if (clunk_ > 1e-3f) { clunk_ *= clunk_fall_; front += clunky_.run(clunk_ * n) * 1.3f; }

        // ---- it clears its throat once, through the carburettor
        if (started_ && !cranking && cough_in_ > 0) {
            if (cold_ < .35f) cough_in_ = 0;
            else if ((cough_in_ -= dt * (1 + 2 * (std::max)(0.f, in.load - load_was_) * 30)) <= 0) { cough_ = 1; sag_ -= .16f; cough_in_ = 18 + 20 * std::fabs(noise()); }
        }
        load_was_ += (in.load - load_was_) * .0004f;
        if (cough_ > 1e-3f) { cough_ *= cough_fall_; front += throat_[2].run(hiss_ * cough_ * 5.2f) + cough_ * cough_ * .5f * std::sin(2 * kPi * 62 * dt * float(cough_age_++)); } else { cough_ = 0; cough_age_ = 0; }

        const float drive = tail * (.55f + .30f * load_) + front * .62f;
        rumble_ += (drive - rumble_) * rumble_k_;                                       // under forty hertz it only shakes the loudspeaker
        const float full = (drive - rumble_) * (1 + .5f * idle), y = full / (1 + .38f * std::fabs(full)) * level_;
        side = (tail * .10f - front * .12f) * level_;                                   // the pipe is on her left, the carburettors on the right
        return y;
    }

    // The bulb horn. Held down only for a moment it goes parp, once, however long the bulb lasts; then the pair under the headlamps come in.
    float horn(bool down, float dt) {
        if (dt != dt_) tune(dt);
        if (down && !pressed_) { squeeze_ = 0; bulb_ = 1; }
        if (!down && pressed_) { pair_on_ = false; if (bulb_ > 0) suck_ = 1; }
        pressed_ = down;
        const float n = noise();
        float y = 0;
        if (bulb_ > 0) {
            squeeze_ += dt;
            const bool blowing = squeeze_ < .40f && (down || squeeze_ < .20f);
            wind_ += ((blowing ? 1.f : 0.f) - wind_) * (blowing ? horn_up_ : horn_down_);
            const float f = 318 * (1 - .13f * std::exp(-squeeze_ * 38) - .09f * (1 - wind_) - .05f * (std::max)(0.f, squeeze_ - .22f) / .2f);
            reed_ += f * dt; reed_ -= std::floor(reed_);
            const float q = reed_ < .32f ? std::sin(kPi * reed_ / .32f) : 0.f;           // the tongue beats: open a third of the time
            const float puff = (q * q - .16f) * (1 + .10f * n) * wind_ * wind_;
            y += bell_[0].run(puff) * 1.5f + bell_[1].run(puff) * 1.25f + bell_[2].run(puff) * .8f + puff * .16f;
            if (!blowing && wind_ < .02f) { bulb_ = 0; suck_ = 1; }
            if (down && squeeze_ > .55f) pair_on_ = true;
        } else if (down && (squeeze_ += dt) > .55f) pair_on_ = true;
        if (suck_ > 1e-3f) { suck_ *= suck_fall_; y += breath_.run(n) * suck_ * (1 - suck_) * .55f; }
        pair_ += ((pair_on_ && down ? 1.f : 0.f) - pair_) * (pair_on_ ? pair_up_ : horn_down_);
        if (pair_ > 1e-3f) {
            lo_ += 311 * dt; lo_ -= std::floor(lo_);
            hi_ += 392 * dt; hi_ -= std::floor(hi_);
            const auto plate = [](float p) { const float s = std::sin(2 * kPi * p); return std::tanh(3.2f * s + 1.1f * std::sin(4 * kPi * p + .6f)) + .35f * std::sin(2 * kPi * 7 * p) * (std::max)(0.f, s); };
            const float two = plate(lo_) + .9f * plate(hi_);
            y += (.42f * two + bell_[1].run(two) * .22f) * pair_ * .42f;
        }
        return y * .80f;
    }

private:
    static constexpr float kPi = 3.14159265f;
    static constexpr unsigned kMask = 1023;
    struct Band {
        float b = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void set(float hz, float q, float dt) { const float w = 2 * kPi * hz * dt, al = std::sin(w) / (2 * q), a0 = 1 + al; b = al / a0; a1 = -2 * std::cos(w) / a0; a2 = (1 - al) / a0; }
        float run(float x) { const float y = b * x + z1; z1 = z2 - a1 * y; z2 = -b * x - a2 * y; return y; }
    };
    struct Puff { float age = 1, strong = 0, sharp = 0; };
    float noise() { seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5; return float(int32_t(seed_)) * (1 / 2147483648.f); }
    bool chance(float p) { return .5f + .5f * noise() < p; }
    float starter(float n, float dt) {          // an electric motor geared to the flywheel, pulling and easing with every compression
        const float hz = 520 * rps_ / 2.5f;
        cog_ += hz * dt; cog_ -= std::floor(cog_);
        const float pull = .75f + .45f * std::cos(6 * kPi * turn_);
        return (std::sin(2 * kPi * cog_) * .30f + std::sin(4 * kPi * cog_ + .5f) * .22f + n * .05f + air_ * 1.6f) * pull * .40f;
    }
    void tune(float dt) {
        dt_ = dt;
        const auto k = [&](float hz) { return 1 - std::exp(-2 * kPi * hz * dt); };
        const auto fall = [&](float s) { return std::exp(-dt / s); };
        run_ = (std::min)(kMask, unsigned(2 * 3.1f / 480 / dt));
        echo_k_ = k(760); dc_k_ = k(14); rumble_k_ = k(52); box_k_ = k(330); air_k_ = k(1500); whine_k_ = k(6); load_k_ = k(9); hunt_k_ = k(.8f);
        flare_fall_ = fall(.45f); sag_fall_ = fall(.24f); over_fall_ = fall(.75f); knock_fall_ = fall(.0035f); tick_fall_ = fall(.0009f); clunk_fall_ = fall(.012f); cough_fall_ = fall(.045f); suck_fall_ = fall(.16f);
        horn_up_ = k(26); horn_down_ = k(16); pair_up_ = k(9);
        body_[0].set(76, 1.9f, dt); body_[1].set(152, 2.4f, dt); body_[2].set(268, 2.6f, dt); body_[3].set(610, 1.8f, dt);
        chuff_[0].set(330, .7f, dt); chuff_[1].set(1100, .7f, dt);
        throat_[0].set(235, 1.6f, dt); throat_[1].set(560, 1.7f, dt); throat_[2].set(410, 1.1f, dt);
        thump_.set(640, 1.f, dt); valve_.set(3300, 1.3f, dt); clunky_.set(420, 1.4f, dt); breath_.set(2600, .9f, dt);
        bell_[0].set(640, 3.f, dt); bell_[1].set(1290, 3.6f, dt); bell_[2].set(2350, 3.f, dt);
    }

    float dt_ = 0, level_ = 0, cold_ = 1, crank_ = 0, flare_ = 0, slow_ = 0, sag_ = 0, rps_ = 5, load_ = 0, load_was_ = 0, held_ = 0, over_ = 0, turn_ = 0;
    std::chrono::steady_clock::time_point stood_{};
    bool started_ = false, dip_ = false, pressed_ = false, pair_on_ = false;
    Puff puff_[6]{};
    float pipe_[kMask + 1]{};
    unsigned at_ = 0, run_ = 500;
    int tap_ = 0, missed_ = 0, cough_age_ = 0;
    float echo_ = 0, dc_ = 0, box_ = 0, box2_ = 0, hiss_ = 0, air_ = 0, knock_ = 0, tick_ = 0, whine_ = 0, mesh_ = 0, mesh2_ = 0, clunk_ = 0, cough_ = 0, cough_in_ = 0, cog_ = 0;
    float squeeze_ = 9, bulb_ = 0, wind_ = 0, reed_ = 0, suck_ = 0, pair_ = 0, lo_ = 0, hi_ = 0;
    float rumble_ = 0, rumble_k_ = 0, echo_k_ = 0, dc_k_ = 0, box_k_ = 0, air_k_ = 0, whine_k_ = 0, load_k_ = 0, hunt_k_ = 0, flare_fall_ = 0, sag_fall_ = 0, over_fall_ = 0, knock_fall_ = 0, tick_fall_ = 0, clunk_fall_ = 0, cough_fall_ = 0, suck_fall_ = 0,
        horn_up_ = 0, horn_down_ = 0, pair_up_ = 0;
    Band body_[4], chuff_[2], throat_[3], thump_, valve_, clunky_, breath_, bell_[3];
    uint32_t seed_ = 0x1935E6A5u;
};

}} // namespace trmod::veh
