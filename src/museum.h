// The gallery behind the library (Home, room 97): fourteen stands for what she brings home, and twelve things that were
// there before. Level units, 434 to a metre. A stand has a space of its own: x to the right for whoever stands before
// it, y up from the floor, z towards them.
#pragma once
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#include "machine_kit.h"
#include "machine_paint.h"
#include <cstdint>
#include <mutex>
#pragma pop_macro("min")
#pragma pop_macro("max")

namespace trmod { namespace museum {
using kit::V3;
using kit::Mat;

// What the gallery's light makes of a surface (kit::Paint::kind). PLAIN, PAPER, CLOTH and PRINT (the thing's own sheet
// over the colour, where the sheet is opaque) are as elsewhere. `rough` and `metal` count for all of them; `open` is how
// openly a place lies: put the darkness of folds and joints there.
constexpr kit::Kind WOOD = kit::WALLS;      // grain along the longest way, pores, polish
constexpr kit::Kind STONE = kit::SKIN;      // grain and pits
constexpr kit::Kind CAST = kit::HAMMER;     // metal from a mould or under a hammer: uneven, dark in its hollows
constexpr kit::Kind WAX = kit::SHADE;       // light comes through: wax, amber, thin horn, alabaster
constexpr kit::Kind WATER = kit::SCREEN;    // moves by itself; goes into the glass pass
// GLASS goes into the glass pass too: its colour is its tint, white is clear. LAMP shines by itself, times Pose::glow.

struct Ear {                                             // for a thing that makes a noise; may be called at any time
    void* at = nullptr;
    void (*play)(void* at, const char* name, float gain, float pitch) = nullptr;
    void operator()(const char* name, float gain = 1, float pitch = 1) const { if (play) play(at, name, gain, pitch); }
};
struct Look {                                            // what a thing knows, each frame
    float time = 0, dt = 0;                              // seconds since the level began; of this frame (never above .1)
    V3 her, eye;                                         // her head and the camera, in the thing's own space
    float away = 1e9f;                                   // from her to the stand, along the floor
    bool seen = false;                                   // it is in the picture now
    float unseen = 0;                                    // for so many seconds nobody has looked at it; 0 while seen
    float used = 1e9f;                                   // seconds since she last used it (Action)
    int uses = 0, visits = 0;                            // how often she has; how often she has come into the gallery
    float hour = 12;                                     // the town's clock, 0 to 24
    V3 next{0, 0, 1};                                    // in the thing's own space: the way to the next empty lit stand
    bool korean = false;
    Ear ear;
};
struct Pose {                                            // of one part, in the thing's own space
    Mat at;
    bool shown = true;
    float glow = 1;                                      // of what is LAMP in it
};
constexpr int kParts = 16;
struct Thing {
    const char* id;                                      // small letters; its zone in museum.quest is museum_ID
    float w, d, h;                                       // the room it needs over the top of its stand
    int parts;                                           // at most kParts
    // Origin: the middle of the stand's top. lod 0 near, 1 across the room, 2 from the door. Runs once, on a worker thread.
    void (*make)(int part, int lod, kit::Mesh& m);
    // Each frame, on the drawing thread: no allocation, no file, no GL. Parts stand at the origin unless it says otherwise.
    void (*pose)(const Look& look, Pose* parts);
    void (*paint)(paint::Canvas& c, bool korean);        // its sheet for PRINT, 1024 x 1024; null: it has none. Worker thread.
};
extern const Thing things_a[6];                          // museum_a.cpp: helmet orrery hand clay mask compass
extern const Thing things_b[6];                          // museum_b.cpp: jar crate amber cast figurehead stone

// Where everything stands.
enum Side { East, West, South, North };                  // which wall it has behind it
enum Region { Peru, Greece, Egypt, Island, Wall, Venice, Rig, Tibet, China, India, Pacific, London, Desert, Ice, Regions };
constexpr int kThings = 12;
constexpr float kFloor = -1280, kX0 = 35 * 1024, kX1 = 44 * 1024, kZ0 = 37 * 1024, kZ1 = 46 * 1024, kTop = -4352;
constexpr float kStand = 424, kCounter = 404;            // how high their tops are
struct Spot { float x, z; Side side; float top; };       // top: of the stand, over the floor
Spot region_spot(int region);
Spot thing_spot(int thing);                              // 0..5 things_a, 6..11 things_b
const Thing& thing(int n);
Mat frame(V3 at, Side side);                             // a stand's space -> the level's
Mat table();                                             // the lamp table: the middle of its glass, y up, x to the right for who stands at its long side
constexpr float kGlassW = 520, kGlassD = 348;

// What the game's thread tells the drawing one.
enum Show : uint8_t { Sheeted, Empty, Next, Filled };
struct State {
    bool on = false, korean = false, table = false;      // table: its lamp is lit
    bool ticket = false;                                 // half an opera ticket waits on the stand of Venice
    Show stand[Regions] = {};
    float laid[Regions] = {};                            // when its relic was laid there (Look::time); 0: before she came
    float used[kThings] = {};
    int uses[kThings] = {}, visits = 0;
    float time = 0, hour = 12;
    float even = .21f;                                   // how much of the room's own light the evening leaves
};
struct Channel { std::mutex lock; State state; };
inline Channel& channel() { static Channel c; return c; }
inline void publish(const State& s) { auto& c = channel(); std::lock_guard<std::mutex> g(c.lock); c.state = s; }
inline State read() { auto& c = channel(); std::lock_guard<std::mutex> g(c.lock); return c.state; }

// The furniture (museum_room.cpp).
enum Part { Stand, Case, CaseGlass, Dust, Arm, Counter, CounterGlass, Bench, BenchGlass, Frame, Canvas, Plate, Base, Parts };
void furnish(Part part, int lod, kit::Mesh& m);
void relic(int region, int part, int lod, kit::Mesh& m); // what lies on a stand: part 0 solid, 1 glass
void hide(uint32_t* sheet);                              // the shadow dragon's plates, 1024 x 1024 RGBA with holes: head, scale, tail, claw, heart
constexpr int kPlatesW = 1024, kPlatesH = 1024;
void plates(paint::Canvas& c, bool korean);              // the brass plates: 4 across, 8 down; 0..13 the regions, 14..25 the things
constexpr float kPaintW = 1440, kPaintH = 960, kPaintY = 1680;    // the paintings: size, the middle's height over the floor
}  }  // namespace trmod::museum
