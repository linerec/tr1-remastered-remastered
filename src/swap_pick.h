// Which way the frames go to the screen (rock.cpp, swap_before): our even way, or the game's own when that is faster.
//
// The even way waits for the graphics card and then for Windows, one after the other. Most computers have the time for
// it; on some (seen with a virtual display beside the real one, the card saving power) every second picture is missed:
// 27 frames a second where the game's own way makes 60. So the frames are timed. When they come late for two or three
// seconds, the game's own way is tried for one, and the faster one stays. Later, less and less often, the even way gets
// another short try. No GL and no Windows in here: test/swap_test.cpp.
#pragma once
#include <algorithm>

namespace trmod {

class SwapPick {
public:
    enum State { EVEN, TRY_OWN, OWN, TRY_EVEN };
    State state = EVEN;
    double even_ms = 0, own_ms = 0;   // a frame, as last measured each way

    bool even() const { return state == EVEN || state == TRY_EVEN; }
    void reset() { *this = SwapPick(); }
    // Once a frame: the time since the frame before and the screen's time per picture, ms. True when the state changed.
    bool frame(double ms, double period) {
        if (!(ms > 0) || ms > 250) return false;   // a level loads, the game was stopped
        if (wait_ > 0) wait_ -= ms;
        if (state == OWN) {
            if (wait_ > 0) return false;
            return go(TRY_EVEN);
        }
        if (skip_ > 0) { --skip_; return false; }
        t_[n_++] = ms;
        if (n_ < (state == TRY_EVEN ? SHORT : LONG)) return false;
        const double mean = typical();
        n_ = 0;
        if (state == EVEN) {
            even_ms = mean;
            late_ = mean > 1.2 * period && wait_ <= 0 ? late_ + 1 : 0;
            return late_ >= 2 && go(TRY_OWN);
        }
        if (state == TRY_OWN) {
            own_ms = mean;
            if (own_ms < 0.88 * even_ms) return hold(OWN);
            return hold(EVEN);                     // a slow computer, or the game's own pace: no better either way
        }
        even_ms = mean;
        if (even_ms > 1.1 * own_ms) return hold(OWN);
        next_ = FIRST;
        return go(EVEN);
    }

private:
    static constexpr int LONG = 60, SHORT = 20;
    static constexpr double FIRST = 120e3, LAST = 1920e3;
    double t_[LONG] = {}, wait_ = 0, next_ = FIRST;
    int n_ = 0, skip_ = 0, late_ = 0;

    bool go(State s) {
        state = s;
        n_ = 0;
        late_ = 0;
        skip_ = s == TRY_EVEN ? 4 : 12;            // the change itself is not measured
        return true;
    }
    bool hold(State s) {                           // no other try for a while, longer each time
        wait_ = next_;
        next_ = (std::min)(next_ * 2, LAST);
        return go(s);
    }
    double typical() {                             // the mean without the slowest tenth (hitches)
        std::sort(t_, t_ + n_);
        const int k = n_ - n_ / 10;
        double sum = 0;
        for (int i = 0; i < k; ++i) sum += t_[i];
        return sum / k;
    }
};

}  // namespace trmod
