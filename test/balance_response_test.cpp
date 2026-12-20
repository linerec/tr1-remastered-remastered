#include "../src/balance_response.h"
#include <cstdio>
#include <limits>

using namespace trmod::motionkit;

static bool near(const Balance& a, const Balance& b, float tolerance) {
    return std::fabs(a.x - b.x) <= tolerance && std::fabs(a.z - b.z) <= tolerance &&
           std::fabs(a.drop - b.drop) <= tolerance &&
           std::fabs(a.pitch - b.pitch) <= tolerance && std::fabs(a.roll - b.roll) <= tolerance;
}

int main() {
    int fails = 0;
    auto check = [&](bool ok, const char* name) {
        if (!ok) { ++fails; std::printf("FAIL %s\n", name); }
    };
    const float nan = std::numeric_limits<float>::quiet_NaN();
    check(near(recover(-1, 1), {}, 0) && near(recover(0, 1), {}, 0) &&
          near(recover(29, 1), {}, 0) && near(recover(99, 1), {}, 0) &&
          near(recover(nan, 1), {}, 0) && near(recover(5, nan), {}, 0), "finite support");
    const Balance pull = recover(5, 1);
    check(near(recover(5, 2), pull, 0) && near(recover(5, -1), {}, 0) &&
          near(recover(5, 0), {}, 0) && recover(5, .5f).x == pull.x * .5f, "pull strength");
    check(pull.x > 50 && pull.roll > .2f && pull.x > recover(10, 1).x &&
          recover(10, 1).z > pull.z && recover(10, 1).z > 45, "outward then forward");
    check(recover(leadPlant, 1).drop == 0 && recover(12, 1).drop > 35 &&
          recover(trailPlant, 1).drop < recover(12, 1).drop &&
          recover(20, 1).roll < 0, "leading knee absorbs load then weight shifts back");

    bool bounded = true, smooth = true;
    Balance prev{};
    for (int i = 1; i <= 29 * 100; ++i) {
        const Balance a = recover(float(i) / 100.f, 1);
        bounded &= a.x >= 0 && a.x <= 60 && a.z >= 0 && a.z <= 55 &&
                   a.drop >= 0 && a.drop <= 48 && std::fabs(a.pitch) <= .35f &&
                   std::fabs(a.roll) <= .35f;
        smooth &= near(a, prev, .21f) && std::fabs(a.pitch - prev.pitch) < .001f &&
                  std::fabs(a.roll - prev.roll) < .001f;
        prev = a;
    }
    check(bounded, "no translation overshoot or excessive lean");
    check(smooth && near(recover(.001f, 1), {}, .0001f) &&
          near(recover(28.999f, 1), {}, .0001f), "continuous contacts and quiet endpoints");
    if (!fails) std::puts("ALL PASS");
    return fails;
}
