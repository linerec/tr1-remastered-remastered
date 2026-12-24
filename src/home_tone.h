// The colour of daylight in Lara's Home. The remade level was lit for one golden morning: the sun on everything that moves, the
// light baked into the ground, the cube of light over every sector of the country, all of it gold, at noon as at seven. Here the
// day is white and the gold belongs to its hours:
//   - the engine's own sun (two vectors of tomb1.dll) is written once a frame by the hour;
//   - the level's data are neutral (laras_home; the builder writes kNeutral as the level's sun, which is how one is known);
//     home_night.inl puts the gold back while it is time, with the very factors that were taken out, so seven o'clock stays;
//   - an older level, golden in its data, is cured of what falls on her and on things: its cubes of light, at the load.
// The rooms of the house stay warm by their lamps, only not so that a face turns orange.
// [sky] gold_always = 1 has it all as it was. Pure but for loaded() and sun(): test/home_tone_test.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace trmod { namespace tone {
constexpr float kNeutral[3] = {.320f, .308f, .286f}, kGold[3] = {.42f, .29f, .16f};
// Linear. What is taken out of the country's cube of light, and what the shader puts back on her and on things in the golden hours (less
// red and blue than that: the six sides were pulled together besides). The ground has factors of its own (home_night.inl, rk_gold).
constexpr float kPressed = .15f;     // (the hue of the coast's suns to this power, as bright as before: laras_home/whitelight.py, pale)
constexpr float kCube[3] = {1.2306f, 1.f, .612f}, kBack[3] = {1.17f, 1.f, .68f};
constexpr uint32_t RVA_SUN = 0x3002E0;                      // D: float[6]: towards the sun, level axes, y down; its colour, linear. Read anew for every item drawn

inline float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
// How golden the hour is, by the painted sun (it is up from 6.17 to 19.08): whole from sunrise to seven, gone at eight, and the same before sunset.
inline float gold(float hour) {
    const float s = std::fabs(hour - 12.625f);
    return ease((s - 4.6f) / 1.f) * (1 - ease((s - 6.45f) / .75f));
}
// The sun on what moves, g: how golden the hour. At Home the shader turns everything on her by kBack; what goes in is reckoned back. In
// Kingsmere (town 1) the town's own light is laid over it instead (city_game.cpp, her_light), mostly the sky's: so much gold in the sun
// makes her as warm as the people beside her.
inline void sun_of(float g, float town, float* rgb) {
    for (int i = 0; i < 3; ++i) {
        const float home = kGold[i] / kBack[i], there = kNeutral[i] + (kGold[i] - kNeutral[i]) * .8f;
        rgb[i] = kNeutral[i] + (home + (there - home) * town - kNeutral[i]) * g;
    }
}
inline bool neutral(const float* sun) { return std::fabs(sun[0] - kNeutral[0]) < .002f && std::fabs(sun[1] - kNeutral[1]) < .002f && std::fabs(sun[2] - kNeutral[2]) < .002f; }
inline bool golden(const float* sun) { return std::fabs(sun[0] - kGold[0]) < .002f && std::fabs(sun[1] - kGold[1]) < .002f && std::fabs(sun[2] - kGold[2]) < .002f; }

// One side of a cube of light (sRGB-like bytes, exponent 2.2).
constexpr float kWarmest = 1.30f, kCoolest = .80f;         // red over blue. The game's own rooms in the open have .83
// Toward grey of the same brightness, by so much.
inline void paler(uint8_t* c, float by) {
    float l[3];
    for (int i = 0; i < 3; ++i) l[i] = std::pow(c[i] / 255.f, 2.2f);
    const float lum = .2126f * l[0] + .7152f * l[1] + .0722f * l[2];
    for (int i = 0; i < 3; ++i) c[i] = uint8_t((std::min)(255.f, 255.f * std::pow(l[i] + (lum - l[i]) * by, 1 / 2.2f) + .5f));
}
// Not redder than so much, as bright as before.
inline bool cooler(uint8_t* c) {
    const float r = c[0], b = (std::max)(1.f, float(c[2]));
    if (r < 24 || r / b <= kWarmest) return false;
    const auto lin = [](float v) { return std::pow(v / 255.f, 2.2f); };
    const float l[3] = {lin(r), lin(c[1]), lin(b)}, lum = .2126f * l[0] + .7152f * l[1] + .0722f * l[2];
    const float want = std::pow(kWarmest + .10f * (std::min)(1.f, (r / b - kWarmest) * .4f), 2.2f);       // of what was redder a little is left
    // Toward grey of the same brightness until red over blue is as wanted: (lum + (r - lum) a) = want (lum + (b - lum) a)
    const float a = (std::max)(0.f, (std::min)(1.f, lum * (want - 1) / ((l[0] - lum) - want * (l[2] - lum))));
    for (int i = 0; i < 3; ++i) c[i] = uint8_t((std::min)(255.f, 255.f * std::pow((std::max)(0.f, lum + (l[i] - lum) * a), 1 / 2.2f) + .5f));
    return true;
}
// The cubes of a level: six sides of four bytes a sector. One was copied over all the country, the commonest by far: it loses the gold
// if the level's data are old, and its sides must not be too far from each other (it came from a corner by a warm wall: blue from
// above, orange from the side).
struct Cured { size_t country = 0, rooms = 0; };
inline Cured cure(uint8_t* cubes, size_t sectors, bool old) {
    Cured n;
    if (!cubes || !sectors) return n;
    // The commonest: whoever has the most votes of a sample is counted.
    const uint8_t* best = nullptr;
    int votes = 0;
    for (size_t i = 0; i < sectors; i += 7) {
        const uint8_t* const c = cubes + i * 24;
        if (!votes) best = c, votes = 1;
        else votes += std::memcmp(best, c, 24) ? -1 : 1;
    }
    uint8_t common[24], turned[24];
    std::memcpy(common, best, 24);
    std::memcpy(turned, best, 24);
    bool far = false;
    for (int s = 0; s < 6; ++s) {
        for (int i = 0; old && i < 3; ++i) turned[s * 4 + i] = uint8_t((std::min)(255.f, float(common[s * 4 + i]) * std::pow(1 / kCube[i], 1 / 2.2f) + .5f));
        const float q = turned[s * 4] / (std::max)(1.f, float(turned[s * 4 + 2]));
        far = far || q < kCoolest || q > kWarmest;
    }
    for (int s = 0; far && s < 6; ++s) paler(turned + s * 4, .6f);
    for (size_t i = 0; i < sectors; ++i) {
        uint8_t* const c = cubes + i * 24;
        if (!std::memcmp(c, common, 24)) { if (old || far) { std::memcpy(c, turned, 24); ++n.country; } continue; }
        bool any = false;
        for (int s = 0; s < 6; ++s) any = cooler(c + s * 4) || any;
        n.rooms += any;
    }
    return n;
}

void loaded(uint8_t* base, const char* level);              // LoadTRG has just returned: is it Home, and which sort
// How much Kingsmere's sun is hers already: the last stretch of the road into the town turns it.
inline float in_town(float she) { return ease((she / 1024.f - 470) / 18); }
inline void turn(const float* own, const float* town, float k, float* to) {
    float n = 0;
    for (int i = 0; i < 3; ++i) to[i] = own[i] + (town[i] - own[i]) * k, n += to[i] * to[i];
    n = std::sqrt((std::max)(n, 1e-6f));
    for (int i = 0; i < 3; ++i) to[i] /= n;
}
// Once a frame. hour: the painted sun's; she: how far north she is, level units; town: towards Kingsmere's sun of the day. What the
// shader wants to know of it: below 0 all as it always was; the golden hour 0..1; and 2 more if the level's own light is neutral.
float tick(uint8_t* base, bool home, float hour, float she, const float* town);
bool always();                                              // [sky] gold_always
float of_the_hour();                                        // 0..1, as of the last tick; 1 where nothing is changed: for the finish and the shafts
} }
