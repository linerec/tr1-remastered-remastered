#pragma once
#include <atomic>
namespace trmod::city::charge {
// The driver owns the clock. DrawLara borrows only the right arm.
constexpr int ready=7, release=12, finish=21;
inline std::atomic<int> arm{0};
inline std::atomic<bool> holster{false};
}
