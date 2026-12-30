// Where the flat things stand (flat.h). Level units, y down; the place is the middle of the picture's foot, as in the level files.
#pragma once
#include <cstdint>

namespace trmod::flat {
enum Picture : int { Fern, Bush, Leaves, Vine, Mummy, Medipack, Rock, Boulder, Sack, Sacks, Bag, Kettle, Bottle, Bowls, Jug, Pot, Idol, Fuse, Gold, Weed, Vase, Ankh, Key, Relic, PictureCount };
struct Source { const char* name; const wchar_t* file; int id; };
constexpr Source sources[PictureCount] = {
    {"fern", L"LEVEL1", 193}, {"bush", L"LEVEL1", 195}, {"leaves", L"LEVEL1", 194}, {"vine", L"LEVEL1", 191}, {"mummy", L"LEVEL1", 233}, {"medipack", L"LEVEL1", 94},
    {"rock", L"LEVEL1", 212}, {"boulder", L"LEVEL1", 213}, {"sack", L"LEVEL2", 200}, {"sacks", L"LEVEL2", 204}, {"bag", L"LEVEL2", 215}, {"kettle", L"LEVEL2", 216},
    {"bottle", L"LEVEL2", 217}, {"bowls", L"LEVEL2", 236}, {"jug", L"LEVEL2", 238}, {"pot", L"LEVEL2", 239}, {"idol", L"LEVEL2", 110}, {"fuse", L"LEVEL2", 151},
    {"gold", L"LEVEL6", 110}, {"weed", L"LEVEL7A", 193}, {"vase", L"LEVEL8A", 231}, {"ankh", L"LEVEL8C", 110}, {"key", L"LEVEL4", 131}, {"relic", L"LEVEL1", 143},
};
struct Stand { Picture picture; int x, y, z; };
constexpr Stand stands[] = {
#include "flat_stands.inl"
};
constexpr int kStands = int(sizeof stands / sizeof *stands);
static_assert(kStands <= 32, "a bit for each");
}
