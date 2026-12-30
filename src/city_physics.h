// What is solid in the city and what can be knocked about. Jolt Physics works behind this; nothing of it shows here.
//
// Everything is in city units (x east, y up from the quays, z north, 1024 to a block, 434 to a metre) with velocities
// in units per control step of 1/30 s, masses in kg and impulses in kg m/s. A level position is x = city x - 180*1024,
// y = 2560 - city y, z = city z + 488*1024.
//
// All of it belongs to the control thread, except moved(), which belongs to the render thread and never waits. Calls
// before load() and after close() are safe: nothing is hit and nothing moves.
#pragma once
#include "hill.h" // JOY grid
#include <cstddef>
#include <cstdint>
#include <string>

namespace trmod { namespace cityphys {

constexpr float kFoothold = 125.f;      // a prop narrower than this carries nobody: 29 cm
constexpr float kUnits = 434.f, kPerStep = 434.f / 30.f;        // to a metre; units per step in one metre per second

// What was hit. The ground's are SURF's own numbers, the rest is laras_home/city/bodies.py's MATTER.
enum Matter : uint8_t { ASPHALT, COBBLES, GRAVEL, GRASS, SAND, SNOW, WATER,
                        STONE = 8, BRICK, WOOD, STEEL, PLASTIC, GLASS, PAPER, LEAVES, CLOTH, RUBBER, EARTH };
// With an index: the row in PLAT (-1: not on stairs), PRSM, WALL (then CLMB), THNG.
enum Kind : uint8_t { NOTHING, GROUND, BUILDING, WALL, PROP };

// The city file's sections; city::section of city_gl.h fits. They are read in place: close() before the file goes.
using Section = const void* (*)(const char* tag, size_t& bytes);
bool load(Section get, std::string& why);
void liner(bool there);                 // before load(): is she at Ocean Quay (laras_home/city/ocean.py)?
void close();                           // not from DllMain: it waits for the worker
bool ready();
// JOY grid. False outside the floating point terrain or on a raised tread.
bool incline(float x,float y,float z,Hill::Grade& grade);
// In the air her boots have come under the open slope: where it is.
bool under_slope(float x,float y,float z,float& top);
namespace walls { struct Outline; }
// Extra BUILDING outlines (index <= -2) and the vertical limits of the occupied
// underground room. Empty interval restores the street, including terrain rays.
void machinery(const walls::Outline* boxes, size_t count, float low, float high, float x=0, float z=0);

// Once per control step, after the step's slide(), push_box() and impulse() calls.
void step(const float focus[3]);

// ---- whoever walks
struct Walk {
    float from[3] = {}, to[3] = {};     // his feet, before and as wished; heights are the caller's business
    float radius = 110, height = 760, climb = 110;
    int who = 0;                        // tells walkers apart; loose things bump into them. -1: nothing does
    int pass[8] = {}, passes = 0;       // props that do not stop him: cars he is on, or high enough to land on
};
struct Stand {
    float pos[3] = {};                  // where he may stand
    float normal[3] = {};               // of the wall that stopped him, away from it
    float done = 1;                     // the part of the way he got
    int index = -1, pushed = -1;        // what stopped him; the prop he pushes, if any
    Kind kind = NOTHING;                // NOTHING: free, or only light things in the way
    uint8_t matter = 0;
    float top = 0;                      // how high that reaches
    bool stuck = false;                 // no room for him where he stood
    // What he came into by going up or down, not by walking: it does not push him aside, the caller ends his rise or sets him on it.
    float over = 1e9f;                  // the underside of a house above him; less than his height over his feet: his head is in it
    float on = -1e9f;                   // a roof he sinks into: its top
};
Stand slide(const Walk& w);
// Read-only tests for a climber. The exposed rims near her, and clearance even
// inside the middle of a house, where a ray starting inside would see nothing.
struct Rim { float ax, az, bx, bz, nx, nz, y; Kind kind; int index; };
int rims(float x, float y, float z, Rim* out, int room);
bool space(float x, float y, float z, float height, float radius);
// Nearest faces on either side of a swimmer, including the underside of
// a tread. Start with the basin bed and the waterline or vault as bounds.
void channel(float x, float y, float z, float radius, float& bed, float& roof);

// The top of whatever carries feet at this height: ground, or a prop or wall no higher than `climb` above them.
struct Under { float y = 0; int index = -1; Kind kind = NOTHING; uint8_t matter = 0; };
Under under(float x, float y, float z, float climb = 110, float radius = 30);
// JOY mend: keep the horizontal part of a step while the boots clear
// a crate or a bonnet. The street below is a landing, not a stair.
inline bool step_off(float x,float y,float z,float next,bool car) {
    // A seat or single stair is still a step. A car's deck can finish
    // inside its collision box, so use the lower running step there.
    if (y-next<=(car ? 195.3f : 256.f)) return false;
    if (car) return true;
    const auto s=under(x,y,z,12,40);
    return s.kind==PROP && s.y>=y-24;
}
void treads(float x,float y,float z,float climb,float& best);
// The same without the ground and without those props: a bench, a crate, a garden wall, a roof; nothing too thin to stand on. NOTHING: none.
Under over(float x, float y, float z, float climb, float radius, const int* pass, int passes);

// ---- cars
struct Box {
    float from[3] = {}, to[3] = {};     // its middle, before and after the caller's own step
    float turn[4] = {0, 0, 0, 1};       // quaternion x y z w, in city axes: yaw a about y is (0, sin a/2, 0, cos a/2)
    float half[3] = {400, 260, 900};    // local x y z, without the wheels; what ends within 50 over its belly is passed
    float vel[3] = {}, spin = 0;        // units per step; radians per step about y
    float mass = 1200;
    int who = 0;                        // its own number, the same every step
};
struct Touch {
    float at[3], normal[3];             // on the box; away from what it hit
    float impulse;                      // that the box received along the normal, kg m/s
    int index;
    Kind kind;
    uint8_t matter;
    bool gave;                          // the thing broke off or flew
};
struct Push {
    float pos[3] = {}, vel[3] = {}, spin = 0;   // where the box may be and how it goes on
    bool stuck = false;                 // it does not fit as it is turned: put it back where and how it was
    int count = 0;
    Touch touch[8];
};
Push push_box(const Box& b);

// ---- rays and blows
struct Ray {
    bool hit = false;
    float t = 1, at[3] = {}, normal[3] = {};    // t: from 0 at `from` to 1 at `to`
    Kind kind = NOTHING;
    uint8_t matter = 0;
    int index = -1;
};
enum : unsigned { SEE_ALL = ~0u, SEE_FIXED = ~32u, SEE_STEMS = 1u << 30 };            // a mask of 1 << Kind; bit 5: loose props; bit 30: the trunks of a wood
Ray ray(const float from[3], const float to[3], unsigned see = SEE_ALL);
// Station window. A shot is the only event that opens it; aim rays are read-only.
bool shatter_window(const Ray& contact);
void open_windows(float (*rows)[4]);
void impulse(int thing, const float at[3], const float push[3]);        // kg m/s
// A bullet of `power` kg m/s that flies along `way` (unit) has met a prop at `at`. What is loose gets more of it than a
// real one would, the heavier the more; what is bolted down or weighs as much as a car stands: false.
bool shot(int thing, const float at[3], const float way[3], float power);
// power: kg m/s on each square metre at the middle
void blast(const float at[3], float radius, float power);

// ---- for the ear (city_sound.cpp). Metres a second, kg, city units; matter 0: the ground or a wall there.
struct Heard { float at[3], speed, mass; int thing; uint8_t matter, other; bool broke; };
int heard(Heard* out, int room);        // the blows of the steps since the last call, 32 at most
int struck(Heard* out, int room);       // the same blows for whoever else wants them, right after step(); those of that step only
struct Rolling { int thing; float at[3], speed, spin, mass; uint8_t matter; bool round, down; };
int rolling(Rolling* out, int room);    // what is awake and on its way

// ---- for the renderer
// A prop that is not where the city file says. Rotation is about its foot, scale stays. The meshes are mirrored
// (city_shaders.h), so a vertex v of the prop goes to p + rotate(q, vec3(v.x, v.y, -v.z)*scale).
enum : uint32_t { BROKEN = 1, AWAKE = 2, TAKEN = 4 };   // TAKEN: do not draw it at all
struct Moved {
    uint32_t thing, state;              // row in THNG
    float p[3], q[4], p0[3], q0[4];     // now, and one step before
};
struct Snapshot {
    uint32_t step = 0;                  // counts published steps
    int count = 0;
    int64_t when = 0;                   // QueryPerformanceCounter at the step
    Moved item[512];
};
const Snapshot& moved();                // the latest; valid until the render thread's next call
bool where(int thing, float p[3], float q[4]);  // as moved() would say; false: taken, or no such prop
int strays(int* out, int room);         // the things that no longer stand where the city file has them
// Source of an improvised weapon. Only intact, named street props are eligible.
int salvage(const float at[3], int& type, float p[3]);
bool take(int thing);                   // out of the world for good: the caller has it now
void put(int thing, const float p[3], const float q[4]);    // and back, asleep, wherever that is
void fling(int thing, const float vel[3], float spin);      // units and radians per step
void restore(int thing = -1);           // back to where the city file has it; -1: all

struct Stats {
    // the last step; its parts; the calls since the one before
    float ms = 0, stream_ms = 0, solve_ms = 0, calls_ms = 0;
    float build_ms = 0;                 // the worker's time for the last piece of ground
    int chunks = 0, waiting = 0;        // loaded; still to come
    int bodies = 0, awake = 0, moved = 0;
    uint32_t lost = 0;                  // bodies that fell through the ground and were put back, since load()
    uint32_t allocs = 0;                // by the control thread in the last step and its calls
    size_t bytes = 0;                   // Jolt's memory
};
Stats stats();
float ground(float x, float y, float z);        // city::ground of city_gl.h in city units: the floor under a point
} }
