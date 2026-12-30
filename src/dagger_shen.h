// The tea room's window chair uses the town's bench motions. Same controls, except
// that the first fresh press while seated takes a drink if she has paid for one.
#pragma once
namespace trmod { namespace city { namespace shen {
inline bool chair = false, sipping = false;
inline float lift = 0;
struct Cup { float forward, left, height, tip; };
inline Cup cup() {
    const auto ramp = [](float v) { return v<=0 ? 0.f : v>=1 ? 1.f : v*v*(3-2*v); };
    const float up = sipping ? ramp(lift/.75f)*(1-ramp((lift-1.6f)/.75f)) : 0.f;
    return {.18f+.01f*up,.43f-.39f*up,.775f+.40f*up,.55f*up};
}
inline bool drink(bool ready, bool action, bool paid) {
    if (!chair || !ready || !action) return false;
    if (!sipping && paid) { sipping = true; lift = 0; }
    return sipping;
}
} } }
