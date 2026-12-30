#pragma once
#include <cstdint>

// Positions and marks in level space, Y down. Absolute YXZ angles in radians.
// Call once per control tick. Hands and boots refer to the grip and ball.
namespace trmod { namespace moves {
enum Move : uint8_t { None, WallIdle, WallMove, WallLunge, WallSlip, WallRest, TurnOut, TurnIn, Mantle, OverEave, LeapOff, Catch, LedgeIdle, LedgeMove,
                      AimHook, FireHook, RopeHang, RopeClimb, RopeDown, RopeSwing, RopeLeap, WallRunL, WallRunR, WallStand, WallPush, SlideLine, FlyUp, FlyDown, Land, // JOY stride
                      HurdleLow, HurdleLeft, HurdleRight, StepOn, HipSlide, BentRun, QuickPull, WallTwo, BalanceWalk, BalanceWobble, BalanceRun, Roll, Touch,
                      RunStop, DashStop, RunTurn, LandBend, LandRun, WallHands, ToySeat, ToyRail, ToyThrow, ToyBar, ToyRelease, ToyHook, ToySoft, ToyTilt,
                      SitDown, SitTurn, SitIdle, SitUp, // JOY bench
                      // JOY round 3
                      IceGlide = 60, IceStride, IceSpin, IceStop, IceWobble, SledOn, SledRide, SledOff, HookOn, WheelPull, JibDrop, HandOver, TakeChest, CatchHigh, SnowScoop, SnowThrow,
                      // JOY pause
                      ShadeEyes, LookOver, DustHands, FistPump, ShakeWater, RubArms, Stretch, CatchBreath, WaveBack, TubRecoil, CableStart, ChuteOut,
                      // VENICE: at the wheel of the boat; the strip's lamps, generator and cart; in the open door of the aeroplane; a thread of the little theatre
                      BoatDrive, BoatBrace, LampCarry, LampSet, CrankTurn, CartPush, DoorSeat, ThreadPull,
                      // GRACE: drawn over the games' own animations (grace.cpp, GRACE.md)
                      SoftLand, HardLand, RollOn, RollTurn, LeapRun, LeapStand, FallOpen, StandEasy, SwimKick, SwimGlide, TreadDeep, TreadTop, SwimTop,
                      PullUp, StepUp, SwingUp, WaterOut, HangEasy, LastMove = HangEasy };
static_assert(BoatDrive == 88 && ThreadPull == 95 && SoftLand == 96 && HangEasy == 113, "the numbers stand in lara_moves.bin");
bool available(Move); // JOY winter
// What the held hands close on decides how they lie.
enum Grip : uint8_t { Own,      // as the clip has them
                      Edge,     // a ledge or sill: palms down on it, the fingers side by side along it
                      Seam,     // a joint between stones: palms to the wall, fingertips in
                      Rung,     // a level bar or rung: palms forward, fingers over the top
                      Pole,     // a hanging rope or a thin pole: in the fist, palms from both sides, thumbs up
                      Thick };  // a pipe no fist goes round: the palm against its side, the fingers hooked behind it
// GRACE. Where her hips are: Given: body[]. Rooted: body[] is the floor under the item, the clip says the rest. Travels: the same, but the
// item does the travelling. Engines: where the game's own animation has them.
enum Hips : uint8_t { Given, Rooted, Travels, Engines };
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
    uint8_t guided = 0;             // wall recovery arcs, separate from loaded contacts
    bool stride = false;            // controller has already shifted the pelvis
    bool stand = false;             // JOY pause: the clip says how high the hips are: its lower boot stands on `ground`
    float ground = 0;
    float easy = -1;                // 0..1: hips and legs are those of her easy stand at this point of it; the clip has what is above
    bool climb_body = false; // JOY climb: one spring in the controller
    float coil = 0, look_side = 0, look_up = 0;
    float lean_out = 0, compression = 0, knee_room = 0; // JOY climb
    float pull_room = 24; // JOY climb
    float lead = 0;                 // climb: which knee is up, -1 the left .. 1 the right
    Grip grip = Own;
    Hips hips = Given;
    bool mirror = false;            // the clip's other side
    uint8_t arms = 0;               // bits: 1 left 2 right arm stays as the game has it (guns, a flare)
    bool tread = false;             // the boots stand on rungs, level, not against a wall
};
constexpr float climb_toe = 58;     // climb: a boot's ball stays so far off the stone when its toe stands against it
void want(const Want&);
bool asked();                       // somebody wants a pose of her this tick
struct Tells { bool done; float phase; uint8_t plant; float reach[4]; };   // plant: a limb has just landed (bits as held); reach: how far each is off its mark, units
Tells tells();
struct Palms { Grip grip; float closed[2]; };                         // what her hands lie on just now, and how far each is closed round it: 0..1, left, right
Palms palms();
void draw(uint8_t* item);
} }
