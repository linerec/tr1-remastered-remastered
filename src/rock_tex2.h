// Rough Rock: the class of the HD textures of Tomb Raider II's rooms (2\TEX\<id>.DDS), as rock_tex.h has them for the first
// game, whose numbers mean other pictures. The Great Wall's so far, picked by looking at each one; a stage whose textures
// are not in here keeps the game's own look (rock.cpp, kTwoFile).
#pragma once
#include "rock_tex.h"

namespace trmod {
namespace rocktex {

constexpr int kTwoFirst = 107;
constexpr const char kTwoClass[] = "RRRRRRMRMRMRRRRPPPPPGGGMNOOOMGGGGOGOOROROOOOOMO";     // 107 .. 153: all the faces' own
static_assert(sizeof kTwoClass == 153 - kTwoFirst + 2, "one letter for each");
// What only the remastered meshes use. Any other is an O, as in the first game.
constexpr TextureRange kTwoMore[] = {
    {220, 220, 'N'},   {237, 237, 'N'},   {335, 335, 'P'},   {1471, 1471, 'P'}, {1474, 1474, 'N'}, {1566, 1566, 'N'},
    {1567, 1570, 'P'}, {2000, 2025, 'N'}, {4002, 4004, 'R'}, {4005, 4005, 'N'},
};
// `face`: of the classic faces, which give the shape: what is not in the first list is masonry there, which keeps its place.
inline int class_of_two(int id, bool face) {
    char c = face ? 'M' : 'O';
    if (id >= kTwoFirst && id <= 153) c = kTwoClass[id - kTwoFirst];
    else if (!face)
        for (const TextureRange& r : kTwoMore) if (id >= r.from && id <= r.to) c = r.cls;
    for (int i = 0; kClassLetters[i]; ++i) if (kClassLetters[i] == c) return i;
    return 4;
}

}  // namespace rocktex
}  // namespace trmod
