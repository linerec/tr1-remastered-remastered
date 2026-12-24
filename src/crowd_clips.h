// Lara among people (laras_home/motions/crowd.json, bank rig 0): the takes and their moments. Written by a tool out of
// the motion file. 30 frames a second. Where she uses her hands the takes go in step with the game's walk and run:
// lay pieces 7 to 14 over that step, whatever carries her. So such a clip is played by the cycle, not by a clock.
#pragma once
#include <cstdint>

namespace trmod { namespace crowd_clips {

enum Gait : uint8_t { Walk, Run };
constexpr int kCycle[2] = {36, 22};                         // frames of her walk (anim 1) and of her run (anim 0)
struct Hand {
    const char* name;
    Gait gait;
    uint8_t begins;                                         // the frame of the cycle its first frame belongs to
    uint8_t frames, touch, leave;                           // the palm comes to somebody and leaves him: its frames
    int8_t side;                                            // 1 her right hand, -1 the left one, 0 both
};
// Twice for each hand, half a cycle apart: the next touch is never further off than a quarter of a cycle either way.
// As they are, the palm is 174 units before the hips, 108 aside and 542 high when it comes, and 30 before and
// 169 aside when it leaves.
constexpr Hand kHands[] = {
    {"crowd.hand_r0", Walk, 0, 52, 18, 33, 1},
    {"crowd.hand_l0", Walk, 0, 52, 18, 33, -1},
    {"crowd.hand_r1", Walk, 18, 52, 18, 33, 1},
    {"crowd.hand_l1", Walk, 18, 52, 18, 33, -1},
    {"crowd.run_r0", Run, 11, 29, 11, 17, 1},
    {"crowd.run_l0", Run, 11, 29, 11, 17, -1},
    {"crowd.run_r1", Run, 0, 29, 11, 17, 1},
    {"crowd.run_l1", Run, 0, 29, 11, 17, -1},
    {"crowd.part0", Walk, 0, 55, 18, 36, 0},
    {"crowd.part1", Walk, 18, 55, 18, 36, 0},
};
// crowd.slip_r, crowd.slip_l: sideways between two people, that shoulder ahead; a loop of two steps by the way she has
// really gone. Turned by about 75 degrees against her way, which stays the actor's yaw.
constexpr int kSlipFrames = 35;
constexpr float kSlipUnits = 398.8f;
// crowd.stagger: out of the run head on into somebody (frame kBump), a step back, hands out. Units gone at each frame.
constexpr int kStaggerFrames = 49, kBump = 8;
constexpr int16_t kStagger[] = {
    0, 23, 51, 81, 109, 134, 152, 166, 175, 178, 178, 173, 166, 156, 144, 130,
    116, 101, 86, 71, 56, 43, 31, 20, 10, 2, -4, -10, -14, -17, -19, -20,
    -21, -22, -22, -21, -20, -19, -18, -17, -16, -14, -13, -12, -10, -9, -8, -7,
    -6};
static_assert(sizeof kStagger / sizeof *kStagger == kStaggerFrames, "a way for each frame");

} }
