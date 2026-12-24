// "Show minds" and the test channel's way in, for files that also stand alone in tests.
#pragma once
#include <atomic>

namespace trmod { namespace mindplay {
enum Show : int { ShowNothing, ShowWord, ShowGauges, Shows };
struct Hooks {
    std::atomic<int> show{ShowNothing};                                            // the menu's row; off unless asked for
    std::atomic<bool> killing{false};                                              // "Citizens can be killed": off unless asked for, and never children
    std::atomic<void (*)(const char*)> test{nullptr};                              // the test channel: mind <...>
};
inline Hooks& hooks() { static Hooks h; return h; }
} }
