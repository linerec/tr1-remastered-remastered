// The motorbike's riding model (Mod bike_mod, bike.cpp): no game access, so test/bike_test.cpp drives it offline.
//
// One step is one game tick (1/30 s). World units as the game's: 1024 to a block, y grows downward, yaw 0 faces +z and
// turns towards +x. Lengths, speeds (units a tick) and angles (radians) are floats here; bike.cpp turns them into the
// game's integers.
//
// It starts from TR3's quad bike (two axles that follow the ground and fall on their own, a body pushed out of walls
// probe by probe, a direction of travel that lags behind the nose) and replaces what made that one hard to ride: the
// steering is proportional (a stick, or keys that build up), its sharpness follows the speed (a turning circle when
// slow, a limit on the side force when fast), the throttle and the brakes are proportional too, the bike leans into
// its bends, slides along a wall it meets at an angle instead of stopping dead, and stays on the ground over crests.
#pragma once

namespace trmod {
namespace bike {

constexpr float kAxle = 322.0f;        // the wheels stand this far before and behind the middle
constexpr float kPi = 3.14159265f;

struct Ground {
    float floor = 0;     // the floor's y there
    bool wall = false;   // nothing to ride on: a wall, water, or no room for the rider
    bool steep = false;  // a slope the game calls steep (Lara slides down it)
};
// What the bike asks of the level.
struct World {
    virtual ~World() {}
    // the ground at (x, z) for something standing about y
    virtual Ground at(float x, float y, float z) = 0;
    // A solid thing (a tree, a lamp post, a person) round the point: true, with the shortest way out of it.
    virtual bool solid(float x, float y, float z, float* dx, float* dz) = 0;
};

struct Input {
    float gas = 0, brake = 0;   // 0..1
    float steer = 0;            // -1 left .. 1 right
    bool hand = false;          // the rear brake: the back steps out
};

struct Tuning {
    float top = 210, reverse = 24;             // speeds, units a tick (210 is about 6 blocks a second)
    float accel = 5.6f, brake = 6.5f, hand = 3.0f, coast = 0.5f;
    float circle = 800;                        // the smallest turning radius
    float side = 9.5f;                         // the most side force, units a tick squared
    float lean_g = 11.0f, lean_max = 0.68f;    // the lean for a side force, and its limit (39 degrees)
    float climb = 280, drop = 2600;            // a step it rides up (TR's step is 256), a fall it will not take
    float tyre = 0;                    // town machines: roll a round tyre over a kerb
    float gravity = 6.0f, stick = 52;          // a tick squared; how far the ground may drop away and be followed
};

struct State {
    float x = 0, z = 0, yaw = 0;
    float axle = kAxle;
    float reach = 0;                   // horizontal projection of axle on a steep ramp
    float yf = 0, yr = 0;             // the heights of the two axles' contact points
    float vf = 0, vr = 0;             // and their vertical speeds
    bool gf = true, gr = true;        // on the ground
    float speed = 0;                  // along `dir`; negative: backwards
    float dir = 0;                    // the direction of travel
    float steer = 0, turn = 0;        // the handlebars as they are now; the yaw's change a tick
    float lean = 0;                   // + to the right
    float spin_f = 0, spin_r = 0;     // how far the wheels have rolled (units)
    int back_wait = 0;                // ticks the brake has been held standing still
    // engine, for the sound
    float rpm = 0, load = 0;
    int gear = 0, shift = 0;
    // what happened in the last step (0: nothing)
    float crash = 0;                  // speed lost against something
    int crash_side = 0;               // 0 front, 1 rear, 2 left, 3 right
    float landed = 0;                 // vertical speed taken by the landing

    float y() const { return (yf + yr) * 0.5f; }
    float pitch() const;              // + nose up
    bool ground() const { return gf || gr; }
};

// Puts it down at rest. The heights come from the world.
void place(State& s, World& w, float x, float y, float z, float yaw, float axle = kAxle);
Ground wheel(World& w, const State& s, const Tuning& t, bool front);
void resettle(State& s, World& w, const Tuning& t);
// One tick of riding. idle_lean: what it leans to standing still (her foot is down).
void step(State& s, const Input& in, World& w, const Tuning& t, float idle_lean);
// The controls for coming to a stand, whichever way it rolls (the brake alone, held at a stand, walks it back).
Input halt(const State& s);
// Is there room for her to stand at `side` (-1 left, 1 right), `out` units from the middle? *y: the floor there.
bool room_beside(const State& s, World& w, int side, float out, float* y);

float wrap(float a);                  // to -pi..pi

}  // namespace bike
}  // namespace trmod
