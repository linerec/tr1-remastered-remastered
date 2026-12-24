// Where the machines of Kingsmere come into files that also stand alone in tests: null until the city has opened.
#pragma once
#include <atomic>

namespace trmod { namespace machines {
struct Hooks {
    std::atomic<bool (*)(int*, int*, int*, int*, int*, int*)> camera{nullptr};     // LookAt's eye and target
    std::atomic<void (*)(short*, int)> sound{nullptr};                             // the audio thread's buffer
    std::atomic<void (*)(const char*)> test{nullptr};                              // the test channel: machine <...>
    std::atomic<bool> carRadio{false};  // only the outlet of her own vehicle, not passing radios
    std::atomic<float> lens{1.f};    // the picture drawn closer, 1 as it is
    std::atomic<float> close{0.f};    // 0 in the street .. 1 an arm's length from things
};
inline Hooks& hooks() { static Hooks h; return h; }
inline bool eye(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    const auto f = hooks().camera.load();
    return f && f(x, y, z, tx, ty, tz);
}
} }
