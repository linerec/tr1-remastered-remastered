// The book of the regions: how long she was in one of them from its first door to its last, how many of its secrets she
// found, and the best there has been on this computer. It stands apart from every save: a new game does not empty it, and
// nothing in it changes a level's own statistics. The museum's stands and the talk of who meets her read it.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "regions.h"

namespace trmod { namespace regions {

int secrets_of(int region);                        // all there are

struct Level { uint32_t ticks = 0, kills = 0, secrets = 0; };        // as the game's record of a level has them (secrets: bits)
struct Sum {
    uint32_t ticks = 0;                            // 30 a second
    uint16_t kills = 0, secrets = 0;
    bool whole = false;                            // every level of the region has a time
};
Sum add(int region, const Level* levels);          // levels[0] is the region's first

struct Best { uint32_t ticks = 0; uint16_t secrets = 0, times = 0; };       // the shortest, the most, how often finished
struct Book { Best best[kInTheBook]; };
enum : int { Fastest = 1, MostSecrets = 2, First = 4 };
int enter(Book& book, int region, const Sum& sum); // what of it is new
std::vector<uint8_t> write(const Book& book);
bool read(const std::vector<uint8_t>& bytes, Book* book);           // false: nothing of ours, the book stays as it is

std::wstring clock(uint32_t ticks, bool ko);       // "1 h 12 min", "12 min 30 s"
std::wstring best_line(int region, const Best& best, bool ko);                            // what the book says; empty: nothing yet
std::wstring line(int region, const Sum& sum, const Best& before, int news, bool ko);     // one note on the screen

} }
