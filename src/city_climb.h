// Kingsmere, control thread. City units (y up), 30 ticks to a second.
#pragma once
#include <cstddef>
#include <cstdint>

namespace trmod { namespace city {
struct PersonState;
namespace climb {
enum Kind { Ledge, Pipe, Ladder, Bar, Line, Awning, Beam, Rope, Masonry };
enum Flag { Top = 1, Hands = 2, Loose = 4, Wet = 8, Sound = 16, Route = 32 };
struct Point { float x = 0, y = 0, z = 0; };
struct Hold {
    Point a, b;
    float nx = 0, nz = 0;
    uint16_t kind = Ledge, flags = 0;
    float room = 0;
    uint32_t owner = ~0u;
    uint32_t pad = 0;
};
static_assert(sizeof(Hold) == 48, "HOLD");
struct Now {
    int kind = -1, row = -1, roof = -1;       // PRSM. A grip found by feel has row -1.
    float height = 0, seconds = 0, metres = 0;
    float landing = 0;                        // last impact, m/s
    unsigned landings = 0, pulls = 0;
    int rope = -1;                            // row of last pull
    bool slipping = false;
    float strength = 1;                        // bare wall, 0 starts a controlled descent
};
Now now();
bool near_ladder(Point p);
using Remark = void (*)(uint32_t citizen, const char* key);
void remarks(Remark say);                     // words.json list "climb"
void notice(uint32_t who, float x, float y, float z, PersonState& wants);

// Pure. A mapped table with offsets, or a small unsorted set from the walls near her.
struct Table {
    const void* rows = nullptr;
    const uint32_t* first = nullptr;
    int count = 0, side = 0, stride = 48;
    const Hold* moving = nullptr;
    int extra = 0;
    float low = -1e9f, high = 1e9f;
    bool bind(const void* holds, size_t bytes, const void* cells, size_t size);
    bool read(int i, Hold& h) const;
};
struct Contact {
    Point at, n;
    float quality = 0, relief = 0, slope = 0;
    int matter = 0, material = -1;
    bool ivy = false;
};
float hold(const Contact& point);
using Sections = const void* (*)(const char*,size_t&);
void fronts(Sections get);                    // once per city load, nullptr to forget
bool finish_surface(Contact& point);
struct Space {
    Table table;
    bool (*clear)(Point from, Point to) = nullptr;
    bool (*fits)(Point feet, float height) = nullptr;
    bool (*floor)(Point feet) = nullptr;
    bool (*probe)(Point from, Point to, Contact& hit) = nullptr;
    float (*floor_y)(Point feet, float rise) = nullptr;
};
struct Keys {
    bool action = false, modern = false, roll = false, jump = false, slow = false, wet = false;
    int side = 0, up = 0;
    bool dash = false;
};
enum Move { Free, Hang, Clinging, Riding, Swing, Pull, Vault, Spring, Wall };
struct Tick {
    Point p, face;
    float fall = 0, speed = 0, hand = 870;
    bool air = false, towards = false, done = false, wall_moves = true;
    bool run = false, chalk = false, from_rope = false, hook = false;
    Keys key;
    bool swim = false;
};
struct Grip { Hold h; Point at, n; int row = -1; };
struct Sample { Point p, face; };
struct Bend {
    Point root, joint, end, plane, tip;
    float first = 0, second = 0;
};
struct Plants {
    Point hips, point[4];
    Bend limb[4];
    unsigned fixed = 0, moving = 0, support = 0;
};
bool bend(Point hips, Point face, Point goal, int limb, Bend& out);
constexpr bool zone(int level,int room,bool coast_rock) {
    return level == 0 && (room == 253 || coast_rock);
}
struct Effort {
    float strength = 1, rough = 1;
    int lunge = 0, slide = 0, wet = 0, round = 0, edge = 0, beat = 0, rest = 0;
    bool spent = false, ivy = false, sound = false, easing = false, running = false;
    int matter = 0;
    Plants plants;
    Point centre, direction;
    Point start[4], goal[4], travel;
    float progress = 0;
    int recover = 0;
    float lean = 0;
};
// JOY climb. All distances here are visual, relative to the current grip.
struct Load {
    int gather = 0, duration = 0, chain = 0, catch_left = 0;
    int side = 0, up = 0, hand = -1;
    float sink = 0, velocity = 0, impact = 0, peak = 0, reach = 0;
    Point aim, boots[2];
    unsigned planted = 0;
};
// JOY climb. Depth is measured out from the plane of the current grip.
struct Stance {
    Point anchor, facing, sole[2], start[2], goal[2];
    float depth = 0, chest = 0, knee = 0, palm = 0, band = 0;
    int source = 0, handSource = 0, step[2] = {}, ticks[2] = {};
    unsigned fixed = 0;
    float low = 0, lean = 0;         // the hips hang so far below the controller's; radians, shoulders in
    float lead = 1;                  // eased towards the side of the raised knee, -1 left .. 1 right
    int high = 1;                    // whose knee is up
    bool live = false;
};
// What she climbs hand over hand: from its foot to its head, however many rows it is cut into.
// Her two hands along a ledge or a bar: one stays where it is while the other goes on, and at rest both come to lie as wide as her shoulders.
struct Shuffle {
    Point mark[2], from[2];
    int step[2]{}, ticks[2]{};
    bool live = false;
};
struct Column {
    Point a, b;
    float first = 0, pitch = 0;      // the lowest rung and from one to the next; 0: no rungs
    float busy = 0;                  // 0 at rest, both hands closed .. 1 under way
    bool live = false;
    float rung(float y) const;       // the nearest one
};
struct Motion {
    Effort effort;
    Column column;
    Shuffle shuffle;
    Point reach_along(int i, Point rest, Point across);
    Move move = Free;
    Grip grip;
    Grip corner;
    int turning = 0;
    Point p, face, exit;
    float speed = 0, fall = 0, angle = 0, spin = 0, progress = 0, tilt = 0;
    int age = 0, ignore = 0, side = 0, up = 0, clicks = 0, grace = 0, jump = 0;
    int broken[16] = {}, lost = 0;
    int bounce = 0, cross = 0;
    int caught = 0; // JOY over, grace for the run up a wall
    bool lowering = false, stepping = false, walking = false;
    Point descent;
    float sill_y = 0;
    float ladder_hand = 0;
    Sample trail[4];
    bool high = false, launch = false, stand = false, ring = false, tug = false, slid = false;
    Load load; // JOY climb
    Stance stance; // JOY climb
    void fit(const Space& w);
    bool held() const { return move != Free; }
    void step(const Space& world, const Tick& t);
    void control(const Space& world, const Tick& t); // JOY climb
    bool take_wall(const Space& w, const Tick& t);
    void climb_wall(const Space& w, const Tick& t, bool preview = false); // JOY climb
    void targets();
    void measure(const Space& w);
};
bool surface(const Table& table, Point p, float above, float below, Grip& g, bool beams);
float distance(Point p, const Hold& h);

// Game and test channel.
bool enabled();
bool body_enabled(); // JOY climb
void enable_body(bool on);
void enable(bool on);
void before(uint8_t* it, bool allowed);
void after(uint8_t* it, bool allowed);
bool owns(uint8_t* it);
bool last_chance(uint8_t* it);
bool busy();
int work();                                   // negative number of the moving rim in her hands, or -1
void carry(Point from, Point to, float turn);  // across a neck, or with the rim
void dry_land(uint8_t* it);
void overlay(int width, int height);
float projection();
bool coast(uint8_t* it);
void chalk(bool have);
void floor(float x, float y, float z, bool air, float& best);
bool camera(int tx, int ty, int tz, int& x, int& y, int& z);
bool test(const char* command, int to[4]);
int animations();                              // climb.cpp: -1 if this is not the extended Home
bool installed();
bool vault(uint8_t* it, int clicks);
} } }

// Control-thread handover. The hook installs its ownership query at init,
// and calls from_rope on release towards masonry. Empty until installed.
namespace trmod { namespace hook {
struct WallLink {
    bool (*attached)() = nullptr;
    bool (*chalk)() = nullptr;
    bool returning = false;
};
inline WallLink& wall_link() { static WallLink link; return link; }
inline void from_rope() { wall_link().returning = true; }
} }
