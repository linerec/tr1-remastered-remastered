// See home_tone.h.
#include "home_tone.h"

#include "common.h"
#include "game_tr1.h"

namespace trmod { namespace tone {
namespace {
enum Sort { Other, Old, Neutral };
int sort_ = Other;                                          // Home's: the other stages are read after it, while it waits
bool always_ = false;
float now_ = 1;
float own_[3] = {};                                         // where the level has its sun
}
bool always() { return always_; }
float of_the_hour() { return now_; }
void loaded(uint8_t* base, const char* level) {
    if (!base || !level || !std::strstr(level, "GYM")) return;
    sort_ = Other;
    now_ = 1;
    always_ = cfg_int(L"sky", L"gold_always", 0) != 0;
    const float* const sun = reinterpret_cast<const float*>(base + RVA_SUN) + 3;
    std::memcpy(own_, sun - 3, sizeof own_);
    if (!neutral(sun) && !golden(sun)) return;              // the game's own Home, or somebody's: it is as it is
    sort_ = neutral(sun) ? Neutral : Old;
    if (always_) { log("tone: Home's light stays as it was ([sky] gold_always)"); return; }
    // The cubes of light of all rooms lie in one piece, the first room's first.
    uint8_t* const rooms = *reinterpret_cast<uint8_t**>(base + tr1::RVA_ROOMS_PTR);
    const int n = *reinterpret_cast<const int16_t*>(base + tr1::RVA_ROOM_COUNT);
    const auto cubes = [&](int i) { return *reinterpret_cast<uint8_t**>(rooms + i * tr1::ROOM_STRIDE + 0x88); };
    size_t sectors = 0;
    bool whole = rooms && n > 0;
    for (int i = 0; whole && i < n; ++i) {
        const uint8_t* const r = rooms + i * tr1::ROOM_STRIDE;
        whole = cubes(i) == cubes(0) + sectors * 24;
        sectors += size_t(*reinterpret_cast<const int16_t*>(r + tr1::ROOM_NZ)) * size_t(*reinterpret_cast<const int16_t*>(r + tr1::ROOM_NX));
    }
    if (!whole) { log("tone: the rooms' cubes of light do not lie as expected; they stay as they are"); return; }
    const Cured c = cure(cubes(0), sectors, sort_ == Old);
    log("tone: Home's light is %s; of %zu cubes of light %zu of the country and %zu of the rooms turned", sort_ == Neutral ? "neutral" : "golden in its data", sectors, c.country, c.rooms);
}
float tick(uint8_t* base, bool home, float hour, float she, const float* town) {
    if (!home || sort_ == Other) return -1;
    float* const to = reinterpret_cast<float*>(base + RVA_SUN), * const sun = to + 3;
    if (always_) {
        if (sort_ == Old) return -1;
        sun_of(1, 0, sun);
        return 3;
    }
    const float g = gold(hour);
    const float k = in_town(she);
    sun_of(g, k, sun);
    if (town) turn(own_, town, k, to);
    now_ = g;
    return sort_ == Neutral ? 2 + g : g;
}
} }
