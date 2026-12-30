// Measurements only. Distances in metres, seconds on the control clock. No game headers.
#pragma once
#include <cstdint>

namespace trmod { namespace odd {
enum Kind : uint8_t {
    In, Out, Drips, Front, Roof, Edge, Rope, Beside, Fall, Limp, Gun,
    Car, Stall, Bench, Statue, Stare, Circle, Follow, Blocks, Jump, Crouch, Bump, Doors, Bell, Pavement, Rain,
    Faint, Cry, Mutter, Drunk, Row, Lost, Drop, Alone, Kinds
};
enum Fact : unsigned {
    Ran = 1, Fell = 2, Dived = 4, Hanging = 8, Pipe = 16, Above = 32, High = 64, NearGround = 128,
    Winter = 256, Steps = 512, Ladder = 1024, ByCar = 2048, Wet = 4096, Slip = 8192,
    Hers = 16384, His = 32768, SheFell = 65536, HeFell = 131072, CrashHit = 262144,
    NearMissed = 524288, WildDriving = 1048576, OnPavement = 2097152, Repeated = 4194304
};
struct Sample {
    double time = 0;
    float x = 0, z = 0, above = 0, speed = 0, down = 0, rain = 0;
    int state = 2, water = 0, gun = 0, life = 1000;
    bool ground = true, climbing = false, rope = false, edge = false, roof = false, riding = false;
    bool road = false, pave = false, bump = false, crouch = false, bell = false;
    int door = -1;
    Kind on = Kinds;
    unsigned facts = 0;
    uint32_t near_id = ~0u;
    float range = 100, facing = 0, bearing = 0, behind = 0, along = 0;
    bool citizen = false, faint = false, cries = false, mutters = false, drunk = false;
    bool quarrel = false, lost = false, dropped = false, alone = false;
};
struct Notice {
    Kind kind;
    uint8_t count, deed;
    unsigned facts;
    const char *name, *event;
    bool look;
};
struct Result { Notice item[12]; int n = 0; };
struct Watch {
    struct Mark { double last = -1e6, since = -1; uint8_t count = 0; bool held = false; } mark[Kinds];
    double prev = -1, wet = -1e6, rang = -1e6, jumped = -1e6, dive = -1e6;
    float bearing = 0, arc = 0, peak = 0, x = 0, z = 0, takeoff = 0;
    uint32_t near_id = ~0u;
    int doors[3] = {-1,-1,-1}, next = 0;
    bool water = false, air = false, leap = false;
    Result read(const Sample& s);
};
void tried(int door, bool bell);                 // city_play, once on the stroke
int doorstep(bool& bell);
} }
