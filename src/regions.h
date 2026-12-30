// The regions of the three games: the one table of them. The museum's stands, the book of times, the quests, the ways that
// lead there and the town's talk read it, so that a new region is a row here and nothing else (docs/ADDING.md, "A region").
//
// A row's place is for good: it is the region's place in the book on the player's disk and its stand in the gallery. New ones
// go behind. `name` stands in saves and quest files. Levels are the numbers of the game itself; between the games a level is
// one number, as eng:: has it: the first game's own, 200 + the second's, 400 + the third's.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>

namespace trmod { namespace regions {

enum Way : uint8_t { Hill, Ship, Door, Air };      // behind the house; from the quays; the tower's door at the building site; the airstrip
struct Region {
    const char* name;
    int first, last;
    const wchar_t *en, *ko;
    int game;
    const char* also;                              // an older spelling of it, read as the same
    int chapter;                                   // fame::Chapter
    Way way;
    bool open;                                     // she can go there
    int after;                                     // the region whose find lies in the gallery before this one's turn comes; -1 the first
    const char* laid;                              // the flag that says that its find lies there
    uint8_t secrets[6];                            // of each of its levels: counted in the games' files (triggers; pieces of jade, gold and stone in the second)
};
constexpr Region k_regions[] = {
    {"peru", 1, 4, L"Peru", L"\ud398\ub8e8", 1, "", 0, Hill, true, -1, "relic_peru", {3, 3, 5, 3}},
    {"greece", 5, 9, L"Greece", L"\uadf8\ub9ac\uc2a4", 1, "", 1, Ship, true, 0, "relic_greece", {4, 3, 3, 3, 2}},
    {"egypt", 10, 12, L"Egypt", L"\uc774\uc9d1\ud2b8", 1, "", 2, Ship, true, 1, "relic_egypt", {3, 3, 1}},
    {"island", 13, 15, L"The island", L"\uc12c", 1, "atlantis", 3, Ship, true, 2, "relic_island", {3, 3, 3}},
    {"wall", 1, 1, L"The Great Wall", L"\ub9cc\ub9ac\uc7a5\uc131", 2, "", 6, Door, true, 0, "wall_home", {3}},
    {"venice", 2, 4, L"Venice", L"\ubca0\ub124\uce58\uc544", 2, "", 7, Air, true, 4, "relic_venice", {3, 3, 3}},
    {"rig", 5, 10, L"The rig", L"\ud574\uc0c1 \uad74\ucc29 \uae30\uc9c0", 2, "", 8, Air, true, 5, "relic_rig", {3, 3, 3, 3, 3, 3}},
    {"tibet", 11, 14, L"Tibet", L"\ud2f0\ubca0\ud2b8", 2, "", 9, Air, false, 6, "relic_tibet", {3, 3, 3, 3}},
    {"china", 15, 17, L"China", L"\uc911\uad6d", 2, "xian", 10, Air, false, 7, "relic_china", {3, 3, 0}},
    {"india", 1, 4, L"India", L"\uc778\ub3c4", 3, "", 14, Air, false, 8, "relic_india", {6, 4, 5, 0}},
    {"pacific", 5, 8, L"The South Pacific", L"\ub0a8\ud0dc\ud3c9\uc591", 3, "", 15, Air, false, 9, "relic_pacific", {4, 3, 3, 1}},
    {"london", 9, 12, L"London", L"\ub7f0\ub358", 3, "", 16, Air, false, 9, "relic_london", {5, 5, 6, 1}},
    {"desert", 13, 15, L"Nevada", L"\ub124\ubc14\ub2e4", 3, "nevada", 17, Air, false, 9, "relic_desert", {3, 2, 3}},
    {"ice", 16, 19, L"Antarctica", L"\ub0a8\uadf9", 3, "antarctica", 18, Air, false, 10, "relic_ice", {3, 3, 3, 0}},
    // Two of the first game's add-on: in the book, without a stand of their own.
    {"cat", 16, 17, L"The Temple of the Cat", L"\uace0\uc591\uc774 \uc2e0\uc804", 1, "", 4, Ship, true, 3, "", {3, 3}},
    {"hive", 18, 19, L"The Hive", L"\ub465\uc9c0", 1, "", 5, Ship, true, 3, "", {3, 3}},
};
constexpr int kRegions = static_cast<int>(sizeof k_regions / sizeof *k_regions);
constexpr int kInTheBook = 16;                     // places in the file of the book: another one needs a new version of it
static_assert(kRegions <= kInTheBook, "region_book.h: the book has no more places");
constexpr bool whole() {
    for (int i = 0; i < kRegions; ++i) {
        const Region& r = k_regions[i];
        if (r.first < 1 || r.last < r.first || r.last - r.first >= 6 || r.game < 1 || r.game > 3 || r.after >= i) return false;
        for (int k = 0; k < i; ++k) if (k_regions[k].game == r.game && k_regions[k].last >= r.first && k_regions[k].first <= r.last) return false;
    }
    return true;
}
static_assert(whole(), "a region's levels");

inline int find(const char* name) {                // -1: none of that name
    for (int i = 0; name && *name && i < kRegions; ++i) if (!strcmp(name, k_regions[i].name) || !strcmp(name, k_regions[i].also)) return i;
    return -1;
}
inline int find(const std::string& name) { return find(name.c_str()); }
constexpr int one_number(int game, int level) { return (game - 1) * 200 + level; }
constexpr int levels_of(int region) { return k_regions[region].last - k_regions[region].first + 1; }
inline int of_level(int number) {                  // the region a level belongs to, by the one number; -1 none
    for (int i = 0; i < kRegions; ++i) if (number >= one_number(k_regions[i].game, k_regions[i].first) && number <= one_number(k_regions[i].game, k_regions[i].last)) return i;
    return -1;
}

} }
