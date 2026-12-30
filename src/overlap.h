// Do the processor and the card take turns, or work side by side? (rock.cpp, overlap.inl)
//
// Nothing unfinished may come on the monitor, so at Home the picture is handed over only when the card is done with it. As long as the
// processor stood and waited for that, the two took turns: 9 ms of the one and 14 of the other made 23, and a monitor that asks every 16.7
// got 44 pictures a second instead of 60. Side by side, the town's next moment is worked out and its picture begun while the card still
// paints the last one, which goes over when it is done. That can cost a part of a picture of delay, so it is done only where turns do not fit.
// No GL and no Windows: test/overlap_test.cpp.
#pragma once
#include <algorithm>

namespace trmod {
class Overlap {
public:
    double cpu = 0, gpu = 0;                     // milliseconds a picture, smoothed
    bool on() const { return on_; }
    void rest() { cpu = gpu = 0; tight_ = loose_ = 0; on_ = false; }
    // Once for every picture: what the processor did without its waiting, what the card did (0: not known), the monitor's time for one. True: it changed.
    bool frame(double c, double g, double period) {
        if (!(c > 0) || c > 120) return false;                                       // a level loads
        cpu = cpu > 0 ? cpu + (c - cpu) / 16. : c;
        if (g > 0 && g < 250) gpu = gpu > 0 ? gpu + (g - gpu) / 16. : g;
        if (!(gpu > 0)) return false;
        if (!(period > 2) || period > 60) period = 1000. / 60.;
        const double both = cpu + gpu;
        tight_ = both > .9 * period ? tight_ + 1 : 0;
        loose_ = both < .72 * period ? loose_ + 1 : 0;
        if (!on_ && tight_ >= 10) { on_ = true; loose_ = 0; return true; }
        if (on_ && loose_ >= 300) { on_ = false; tight_ = 0; return true; }
        return false;
    }
private:
    int tight_ = 0, loose_ = 0;
    bool on_ = false;
};
}
