// Where the old films are due, and the way in for films of our own (docs/STAGES.md, "Films").
//
// A film of ours announces itself once:   film::player() = &mine;
// and is asked at every place below, before the old film would play and again on each later visit:
//   true:  it was shown, skipped by her key, or left out on purpose. The old film stays away.
//   false: nothing was shown. The old film plays, if one is due; on a later visit nothing does.
// All on the game's own thread.
#pragma once
#include <atomic>
#include <cstdint>

namespace trmod { namespace film {
struct Place {
    const char *place, *old;     // the old film's file name, "" none
    int8_t game, before, behind; // 1 or 2; the level that begins behind it; the level that has just ended (-1 none)
};
constexpr Place k_places[] = {
    {"home", "MANSION.FMV", 1, 0, -1},           // Home begins from the menu
    {"town_hall", "CAFE.FMV", 1, -1, -1},        // Home's story, in the middle of play
    {"study", "", 1, -1, -1},                    // Home's story begins: the telephone (quests: do = film study); no old film
    {"mountain_gate", "", 1, 1, 0},              // on foot out of Home, the first time she steps into the tunnel; no old film
    {"caves", "CAFE.FMV", 1, 1, -1},             // a new game
    {"caves", "SNOW.FMV", 1, 1, -1},             // straight behind it
    {"folly", "LIFT.FMV", 1, 5, -1},
    {"khamoon", "VISION.FMV", 1, 10, -1},
    {"mines", "CANYON.FMV", 1, 13, -1},
    {"atlantis", "PYRAMID.FMV", 1, 14, -1},
    {"atlantis_end", "PRISON.FMV", 1, -1, 14},   // then the game's own scene and the statistics
    {"pyramid_end", "END.FMV", 1, -1, 15},       // behind the statistics, before the credits
    {"return_to_egypt", "", 1, 16, -1},          // by ship
    {"stronghold", "", 1, 18, -1},               // by ship
    {"wall", "ANCIENT.FMV", 2, 1, -1},           // The Great Wall, by the tower's door
    {"wall", "MODERN.FMV", 2, 1, -1},            // straight behind it
};
struct Due {
    const char *place, *old;     // as in the table: the place, and which of its films
    bool first;                  // she has not been there in this life
    bool due;                    // the old film plays if the answer is no
    bool live;                   // Home is live and this is the middle of its tick; else we are between two levels
    bool seen;                   // town_hall, mountain_gate, caves: one of ours was shown at one of the three in this life
};
using Player = bool (*)(const Due&);
inline std::atomic<Player>& player() {
    static std::atomic<Player> p{nullptr};
    return p;
}
inline bool ours(const Due& d) {
    const Player p = player();
    return p && p(d);
}
}}  // namespace trmod::film
