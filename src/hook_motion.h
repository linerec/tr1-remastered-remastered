#pragma once
#include <cstdint>

namespace trmod::moves {
enum Move : uint8_t { None, WallIdle, WallMove, WallLunge, WallSlip, WallRest, TurnOut, TurnIn, Mantle, OverEave, LeapOff, Catch, LedgeIdle, LedgeMove,
                      AimHook, FireHook, RopeHang, RopeClimb, RopeDown, RopeSwing, RopeLeap, WallRunL, WallRunR, WallStand, WallPush, SlideLine, FlyUp, FlyDown, Land };
struct Want {
    Move move = None;
    float phase = -1;               // 0..1 where the caller drives it (a step on the wall, the swing's angle); -1: by time
    float dir[2] = {};              // where to: right, up; -1..1
    float speed = 1;
    float body[3] = {}, yaw = 0, pitch = 0, roll = 0;   // where the hips are to be, level units, y down; how she is turned
    float hand[2][3] = {}, foot[2][3] = {};             // left, right: what they are to touch
    uint8_t held = 0;               // bits: 1 left hand 2 right hand 4 left foot 8 right foot are fixed there
    float normal[3] = {};           // of the wall
    float tired = 0;                // 0 fresh .. 1 spent
};
inline void want(const Want&) {}
struct Tells { bool done; float phase; uint8_t plant; float reach[4]; };   // plant: a limb has just landed (bits as held); reach: how far each is off its mark, units
inline Tells tells() { return {}; }
}
