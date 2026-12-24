// The market's plan, through the whole of 1997.
#include "../src/city_market_plan.h"

#include <cstdio>

using namespace trmod;
using namespace trmod::market;

static int bad = 0;
static void check(bool ok, const char* what, int day, double got) {
    if (ok) return;
    ++bad;
    std::printf("FAILED: %s, day %d: %g\n", what, day, got);
}

int main() {
    constexpr int kStalls = 33;
    int trades[Trades] = {};
    double share[7] = {}, days[7] = {};
    for (int day = 0; day < 365; ++day) {
        const int w = almanac::date(day).weekday;
        int open = 0;
        for (unsigned n = 0; n < kStalls; ++n) {
            const Pitch noon = pitch(n, day, 11.5f, 0, false);
            if (noon.sight == Open) { ++open; if (w == 5) ++trades[noon.trade]; check(noon.keeper, "goods and nobody there", day, n); }
            check(!pitch(n, day, 3.f, 0, false).keeper && pitch(n, day, 21.f, 0, false).sight == Folded, "somebody at night", day, n);
            check(pitch(n, day, 11.5f, 0, true).sight == Folded, "open on a holiday", day, n);
            check(pitch(n, day, 11.5f, 1, false).sight != Open || !paper(noon.trade), "paper in the rain", day, n);
            // Up in the morning, down in the evening, nothing out of turn, and whoever sells stands there.
            static const int order[] = {Folded, Canvas, Sheeted, Open, Late, Sheeted, Canvas, Folded};
            size_t at = 0;
            for (float h = 0; h < 24; h += 1 / 60.f) {
                const Pitch p = pitch(n, day, h, 0, false);
                size_t next = at;
                while (next < 8 && order[next] != p.sight) ++next;
                check(next < 8 && next - at <= 2, "out of turn", day, h);
                if (next < 8) at = next;
                check(p.sight == Folded || p.keeper, "an awning by itself", day, h);
            }
        }
        share[w] += double(open) / kStalls; ++days[w];
        if (w == 6 || day == 248) check(!open, "open on a day of rest", day, open);
    }
    for (int w = 0; w < 7; ++w) { share[w] /= days[w]; std::printf("%d: %.2f  ", w, share[w]); }
    check(share[5] > .85, "a thin Saturday", 5, share[5]);
    check(share[2] > .55 && share[4] > .55, "a thin market day", 2, share[2]);
    for (int w : {0, 1, 3}) check(share[w] > .12 && share[w] < .5, "a weekday", w, share[w]);
    for (int k = 0; k < Trades; ++k) check(trades[k] > 40, "a trade that never comes", k, trades[k]);
    std::printf("\ncity_market_test: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
