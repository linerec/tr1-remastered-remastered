// Her neck's turn (gaze.h) laid over the finished pose of a tick, whoever made it: the game's own drawing knows her head's angles, but the
// moves of ours are whole poses and would paint them out. The chest goes a little of the way with all that hangs on it, the head the rest,
// each about the upright through its own joint; the nod about her own ears.
#pragma once
#include "gaze.h"
#include "posture.h"

namespace trmod { namespace gaze {
// v, m: x to her right, y down, z ahead at yaw 0, as the pose has it. Right is plus.
inline street::Mat about(street::V a, float by) {           // by radians about the unit axis a, as the right hand has it
    const float c = std::cos(by), s = std::sin(by), k = 1 - c;
    return street::Mat{{c + a.x * a.x * k, a.y * a.x * k + a.z * s, a.z * a.x * k - a.y * s}, {a.x * a.y * k - a.z * s, c + a.y * a.y * k, a.z * a.y * k + a.x * s},
                       {a.x * a.z * k + a.y * s, a.y * a.z * k - a.x * s, c + a.z * a.z * k}};
}
inline void lay(posture::Joint* j, const float turn[4]) {   // head yaw, head pitch (up = +), chest yaw, chest pitch: radians
    using street::Mat; using street::V;
    const V up{0, 1, 0};
    const Mat body = about(up, turn[2]) * about(j[posture::Chest].r.x, turn[3]);
    const V root = j[posture::Chest].p;
    for (int i = posture::Chest; i < posture::Pieces; ++i) { j[i].p = root + body * (j[i].p - root); j[i].r = body * j[i].r; }
    posture::Joint& head = j[posture::Head];
    head.r = about(up, turn[0]) * about(head.r.x, turn[1]) * head.r;
}
} }
