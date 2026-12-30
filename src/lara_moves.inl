// Shared with movesview and the offline test. A pose has world axes and is
// relative to the item's position, just like ITEM_JOINT_MATRICES.
#pragma once
#include "lara_moves.h"
#include "posture.h"
#include <cstdio>
#include <vector>

namespace trmod { namespace moves { namespace detail {
using posture::Joint;
using street::V;
using street::Mat;
using street::blend_detail::Quat;
constexpr int parent[] = {-1, 0, 1, 2, 0, 4, 5, 0, 7, 8, 9, 7, 11, 12, 7};
constexpr int limb[] = {11, 8, 1, 4};
struct Rig { V bone[15]; };
struct Pose { Joint j[15]; };
struct Frame {
    int16_t q[15][4], root[3];        // wxyz; the original travel for inspection
    uint8_t plant, pad;
};
struct Header {
    uint8_t move;
    int8_t x, y;
    uint8_t flags;                    // cycle, rope
    uint16_t count, wall;
    char name[24];
};
static_assert(sizeof(Header)==32 && sizeof(Frame)==128, "LMV1");
struct Clip { Header h; unsigned first; };
struct Bank {
    std::vector<Clip> clips;
    std::vector<Frame> frames;
    bool read(FILE* f);
};
struct Turns { Mat r[15]; };
using Native = bool (*)(const Want&, float phase, Turns&);
Bank& bank();
V contact(const Pose& pose, int i, Grip grip = Own);
bool tick(const Rig& rig, Pose& engine, V origin, float yaw, Native native = nullptr);
void reset();
} } }
