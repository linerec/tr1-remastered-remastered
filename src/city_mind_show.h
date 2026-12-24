// "Show minds": a word over their heads, and a panel beside the one she looks at. Paints pictures (machine_paint.h) and says
// where they stand; knows nothing of the game, so that a viewer can show it as well.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "city_mind.h"
#include "city_people.h"
#include "city_walkers.h"
#include "machine_gl.h"
#include "machine_paint.h"

namespace trmod { namespace mindshow {
struct Tag {                                               // somebody over whose head something stands
    uint32_t who = ~0u;
    float was[3] = {}, now[3] = {};                        // just over his hair, city units
    float metres = 0;
    bool sees = false, focus = false, tells = false, hides = false;       // no wall is between; the one looked at; there is something to tell
    uint8_t tone = 0;                                      // the Mood whose colour the word has
    minds::State s = {};
    minds::Bond b = {0, 0, 0, 0, 0, 0, -1};
    int age = 0;
    std::wstring name, word, inner, why, doing, heard, from, mix; // mix: two feelings at once, for her, have a name
};
uint32_t colour(uint8_t mood);                             // 0xAARRGGBB
// Painted at the size of the screen: k is its height over 1080, at least 1. Returns the width used.
struct Size { int w, h; };
Size word_size(float k);
Size panel_size(float k);
int paint_word(paint::Canvas& c, const Tag& t, float k, bool whole, bool ko);          // whole: with the reason
int paint_panel(paint::Canvas& c, const Tag& t, float k, bool ko);                     // returns the height used

// ---- control thread. How one of them stands, walks and looks: own is what his doing asks for if the mind wants nothing.
void dress(int slot, const walkers::Walker& w, city::Act own, double seconds, const minds::Now& now, city::PersonState& s);
// Whoever may have something over his head just now, nearest first; of them at most kTags are shown. Once a step, after the walkers'.
constexpr int kTags = 12;
void gather(const walkers::Walkers& folk, const minds::Now& now, const minds::World& world, float ey, int level, bool ko, std::vector<Tag>& out);
// ---- render thread. The pictures over the picture. level: 1 a word, 2 the panel as well; rows, proj: the view's (city_gl.h);
// share: how far between the last two steps; base: where the city's corner lies in the view's level.
void sprites(const std::vector<Tag>& tags, int level, bool ko, const float* rows, const float* proj, const double* base, float share, int width, int height, double seconds,
             std::vector<machgl::Sprite>& out);
// Right after the scene, with its depth still there: is anything before their heads?
void probe(const std::vector<Tag>& tags, const float* rows, const float* proj, const double* base, float share, int width, int height);
void forget_pictures();                                    // the context is gone
} }
