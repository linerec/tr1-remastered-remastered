// The last net under the picture's rate: when the card cannot make its pictures in the time the monitor leaves for one, the
// finest details give way, one step at a time, and come back when there is room. What a step gives up is the renderers' business
// (city_gl.cpp, rock.cpp); here is only when. No GL and no Windows: test/governor_test.cpp.
#pragma once
#include <algorithm>

namespace trmod {
// What a step takes away, by step: the rock's and ground's pieces get longer on the screen, things and people change to their coarser shapes
// nearer. Besides, in the finish and the city: fewer samples (1), paint for two points at once far off (2), everywhere (3), for four (4).
constexpr float kLongerPieces[5] = {1.f, 1.25f, 1.6f, 2.f, 2.5f}, kNearer[5] = {1.f, 1.f, .8f, .65f, .5f};

class Governor {
public:
    static constexpr int kSteps = 4;
    int step = 0;                                   // 0: everything
    // Is it the card that holds the picture up? With V-sync one that needs 17 ms makes a picture every 33. One that has less than that share of the
    // time to do waits for the processor; it clocks itself down meanwhile and only looks slow, and nothing it gives up makes the picture come sooner.
    static bool brakes(double ms, double whole) { return !(whole > 0) || ms > .42 * whole; }
    // Once for every picture whose time is known: the card's milliseconds, the monitor's for one picture, and how long after the last one it came
    // (0 not known). True: the step changed.
    bool frame(double ms, double period, double whole = 0) {
        if (!(ms > 0) || ms > 250) return false;    // a level loads
        if (!(period > 2) || period > 60) period = 1000. / 60.;
        mean_ = mean_ > 0 ? mean_ + (ms - mean_) / 24. : ms;
        since_ = (std::min)(since_ + 1, 1 << 20);
        const bool brake = brakes(ms, whole);
        late_ = (late_ << 1 | (brake && ms > .95 * period ? 1u : 0u)) & 0xFFFFFFFFu;
        idle_ = (std::max)(0, (std::min)(240, idle_ + (brake ? -4 : 1)));
        if (since_ < kSettle) return false;         // the times read now are still those from before
        if (since_ == kSettle && was_ > 0 && down_) share_[step - 1] = (std::min)(1., (std::max)(.5, mean_ / was_));
        int n = 0;
        for (unsigned v = late_; v; v &= v - 1) ++n;
        if (n >= 20) {                              // most of the last 32 were late: it is no hitch
            calm_ = 0;
            if (step == kSteps) return false;
            if (!down_ && since_ < 600 && moved_) wait_ = (std::min)(wait_ * 2, 7200);      // it had only just come back
            return go(step + 1, true);
        }
        if (n > 2) { calm_ = 0; return false; }
        ++calm_;
        if (!step) { if (calm_ > 3600) wait_ = kWait; return false; }
        // Back up as soon as it would surely fit. A card with little to do clocks itself down and then looks busy: so once in a
        // while it is simply tried.
        const bool fits = idle_ > 200 || mean_ / share_[step - 1] < .84 * period;
        return calm_ >= (fits ? wait_ : wait_ * 8) && go(step - 1, false);
    }
    void rest() { mean_ = 0; late_ = 0; calm_ = 0; since_ = 0; was_ = 0; }          // menus, loading: what comes then is another picture
private:
    static constexpr int kSettle = 30, kWait = 240;
    bool go(int to, bool down) {
        was_ = mean_;
        step = to; down_ = down; moved_ = true;
        since_ = 0; late_ = 0; calm_ = 0; mean_ = 0;
        return true;
    }
    double mean_ = 0, was_ = 0, share_[kSteps] = {.85, .85, .85, .85};
    unsigned late_ = 0;
    int since_ = 0, calm_ = 0, wait_ = kWait, idle_ = 0;
    bool down_ = false, moved_ = false;
};
}
