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

// Only a run of complete Home frames can arm this. Keep the current front
// buffer through a single missing world submission. Never stall simulation,
// consecutive frames, menus or a deliberate transition to a different view.
struct HomePresent {
    unsigned good = 0, previous = 0;
    bool hold(bool playing, bool complete, unsigned rooms, bool same_view) {
        const bool collapsed = same_view && previous >= 12 && rooms < (previous + 7) / 8;
        const bool missing = !complete || !rooms || collapsed;
        const bool keep = playing && good >= 4 && missing;
        good = playing && !missing ? (std::min)(good + 1, 4u) : 0;
        previous = playing && complete ? rooms : 0;
        return keep;
    }
};

// When both desktop composition and driver sync stall, even a cheap draw
// can jump by 5-8 simulation ticks. Count only time inside SwapBuffers,
// AFTER glFinish, never a heavy draw, load, shader build or screenshot.
class DriverWait {
    int history_ = 0, count_ = 0, probe_ = 0;
    double remaining_ = 0;
public:
    bool timed() const { return remaining_ > 0; }
    bool sample(double ms, double period) {
        if (timed()) return false;
        history_ = ((history_ << 1) | int(ms >= (std::max)(80., 4 * period))) & 0xffff;
        int stalls = 0;
        for (int v = history_; v; v &= v - 1) ++stalls;
        // Once identified, abort a failed probe on its first blocked swap.
        const int threshold = probe_ > 0 ? 1 : 3;
        if (probe_ > 0) --probe_;
        if (stalls < threshold) return false;
        history_ = 0;
        // Retry sync after 30 s, then less often if the display stays asleep.
        remaining_ = 30000. * (1 << count_);
        if (count_ < 3) ++count_;
        return true;
    }
    void elapsed(double ms, bool moving = false) {
        if (!timed() || !(ms > 0)) return;
        remaining_ -= ms;
        // Recovery is optional. Never schedule a blocking probe mid-pan.
        if (moving) remaining_ = (std::max)(500., remaining_);
        if (!timed()) probe_ = 16;
    }
};

class SwapPick {
public:
    enum State { EVEN, TRY_OWN, OWN, TRY_EVEN };
    State state = EVEN;
    double even_ms = 0, own_ms = 0;   // a frame, as last measured each way

    bool even() const { return state == EVEN || state == TRY_EVEN; }
    void reset() { *this = SwapPick(); }
    // Some desktop compositors stall for ~170 ms on every flush when a display
    // sleeps. The whole frame then exceeds the 250 ms loading filter below.
    // Time only DwmFlush, never a level load, shader compilation or a slow draw.
    bool composition(double ms, double period) {
        if (!even() || ms < (std::max)(80.0, 4.0 * period)) {
            stalls_ = 0;
            return false;
        }
        // Do not spend another three missed frames probing an already slow
        // compositor. When running normally, still require sustained evidence.
        if (++stalls_ < 3 && state != TRY_EVEN) return false;
        stalls_ = 0;
        n_ = 0;
        if (state != TRY_EVEN) own_ms = 0;  // No A/B comparison yet.
        return hold(OWN);
    }
    // Once a frame: the time since the frame before and the screen's time per picture, ms. True when the state changed.
    bool frame(double ms, double period) {
        if (!(ms > 0) || ms > 250) return false;   // a level loads, the game was stopped
        if (wait_ > 0) wait_ -= ms;
        if (state == OWN) {
            own_ms = own_ms > 0 ? own_ms + (ms - own_ms) / 60.0 : ms;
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
        if (own_ms > 0 && even_ms > 1.1 * own_ms) return hold(OWN);
        next_ = FIRST;
        return go(EVEN);
    }

private:
    static constexpr int LONG = 60, SHORT = 20;
    static constexpr double FIRST = 120e3, LAST = 1920e3;
    double t_[LONG] = {}, wait_ = 0, next_ = FIRST;
    int n_ = 0, skip_ = 0, late_ = 0, stalls_ = 0;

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
