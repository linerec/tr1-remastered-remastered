// Lara's walk in the scenes (laras_home/motions/lara_walk.json, cinema_motion.py): stage.walk_in out of the stand of
// stage.poise, or stage.push through a double door; the loop stage.stride; stage.walk_out back into the stand. One
// function says where she is and which frame that is: moved like that, her feet stay where they stand. The frames lie
// so close together that the nearest one is taken as it is; mixing two rounds them once more, and she trembles.
// Written by a tool out of the motion file.
#pragma once
#include <cmath>
#include <cstdint>

namespace trmod { namespace lara_walk {

// The loop: how many frames, where walk_in ends in it, where walk_out begins; units it gets her, seconds it takes.
constexpr int kFrames = 432, kInto = 336, kFrom = 36;
constexpr double kUnits = 610.4, kLoop = 1.2;
constexpr int kRate = 120;      // frames a second of the other two
// tenths of a unit gone at each of their frames
constexpr uint16_t kIn[] = {
    0, 3, 6, 8, 11, 15, 19, 22, 26, 31, 35, 40, 45, 51, 56, 62, 68, 75, 83, 90, 97, 106, 114, 123, 132, 142, 152, 162,
    173, 185, 196, 208, 220, 234, 248, 262, 275, 291, 306, 322, 338, 355, 372, 390, 407, 427, 446, 465, 485, 506, 527,
    547, 568, 590, 613, 635, 657, 682, 706, 730, 754, 781, 808, 834, 861, 890, 919, 948, 977, 1009, 1041, 1073, 1105,
    1139, 1173, 1208, 1242, 1279, 1315, 1352, 1389, 1428, 1467, 1505, 1544, 1585, 1625, 1666, 1706, 1748, 1790, 1832,
    1874, 1916, 1959, 2002, 2045, 2088, 2131, 2174, 2217, 2260, 2303, 2346, 2389, 2432, 2475, 2518, 2561, 2604, 2646,
    2689, 2731, 2774, 2816, 2858, 2900, 2942, 2984, 3026, 3067, 3109, 3151, 3193, 3234, 3276, 3318, 3359, 3401, 3443,
    3485, 3527, 3569, 3611, 3654, 3696, 3738, 3781, 3824, 3866, 3909, 3951, 3994, 4036, 4079};
constexpr uint16_t kOut[] = {
    0, 43, 85, 128, 171, 213, 256, 299, 342, 385, 427, 470, 513, 555, 597, 640, 682, 724, 766, 808, 851, 892, 934,
    976, 1018, 1060, 1102, 1144, 1185, 1227, 1269, 1311, 1353, 1395, 1437, 1479, 1521, 1564, 1606, 1648, 1691, 1733,
    1776, 1819, 1862, 1905, 1948, 1991, 2035, 2078, 2122, 2165, 2209, 2253, 2296, 2340, 2384, 2428, 2472, 2515, 2559,
    2603, 2646, 2690, 2733, 2776, 2819, 2861, 2904, 2946, 2987, 3029, 3070, 3110, 3150, 3189, 3229, 3267, 3304, 3342,
    3380, 3415, 3450, 3485, 3520, 3552, 3584, 3617, 3649, 3679, 3708, 3738, 3768, 3795, 3822, 3849, 3876, 3901, 3926,
    3951, 3976, 3998, 4021, 4044, 4066, 4087, 4107, 4127, 4148, 4166, 4184, 4203, 4221, 4237, 4254, 4270, 4287, 4302,
    4316, 4331, 4346, 4359, 4372, 4385, 4398, 4410, 4422, 4434, 4445, 4456, 4466, 4476, 4487, 4496, 4505, 4514, 4524,
    4532, 4540, 4548, 4556, 4563, 4570, 4577, 4584, 4590, 4596, 4603, 4609, 4614, 4619, 4625, 4630, 4635, 4639, 4644,
    4649, 4652, 4656, 4660, 4664, 4668, 4671, 4674, 4678, 4680, 4683, 4686, 4689, 4691, 4693, 4696, 4698, 4700, 4702,
    4704, 4706, 4707, 4709, 4710, 4712, 4713, 4714, 4715, 4716};
// Both palms push a double door open and she walks on through: the closed leaves 520 units before where she
// stood, the palms 560 over the floor and 120 left and right of her middle. How far she has gone; how far
// the palms have pushed, from frame kTouch on, when they come to the wood, to kLeave, when they let go: from there the
// leaves go on by themselves.
constexpr int kThrough = 120, kTouch = 132, kLeave = 192;
constexpr uint16_t kPush[] = {
    0, 3, 6, 9, 11, 15, 19, 23, 26, 31, 36, 41, 45, 51, 57, 63, 69, 76, 84, 91, 98, 107, 116, 125, 134, 145, 155, 166,
    176, 189, 201, 214, 226, 241, 256, 270, 285, 301, 318, 335, 351, 370, 389, 408, 427, 448, 469, 490, 511, 535, 558,
    582, 605, 631, 656, 682, 707, 735, 763, 791, 818, 848, 878, 908, 938, 969, 1001, 1033, 1064, 1098, 1132, 1165,
    1199, 1234, 1269, 1304, 1339, 1376, 1413, 1450, 1487, 1525, 1563, 1601, 1639, 1679, 1718, 1758, 1797, 1838, 1878,
    1919, 1959, 2001, 2042, 2084, 2125, 2168, 2210, 2253, 2295, 2338, 2381, 2424, 2467, 2511, 2554, 2598, 2641, 2685,
    2729, 2773, 2817, 2861, 2905, 2949, 2993, 3037, 3081, 3125, 3169, 3213, 3257, 3301, 3344, 3388, 3432, 3475, 3519,
    3562, 3605, 3648, 3692, 3734, 3777, 3820, 3862, 3905, 3947, 3989, 4031, 4073, 4114, 4156, 4198, 4239, 4280, 4321,
    4362, 4403, 4443, 4484, 4524, 4564, 4605, 4645, 4685, 4725, 4765, 4805, 4845, 4885, 4924, 4964, 5004, 5044, 5083,
    5123, 5163, 5203, 5242, 5282, 5322, 5362, 5402, 5442, 5482, 5523, 5563, 5603, 5644, 5684, 5725, 5766, 5807, 5848,
    5889, 5930, 5971, 6012, 6054, 6095, 6137, 6178, 6220, 6261, 6303, 6345, 6386, 6428, 6470, 6512, 6553, 6595, 6637,
    6678, 6720, 6761, 6803, 6844, 6885, 6927, 6968, 7009, 7050, 7091, 7133, 7174, 7214, 7255, 7296, 7337, 7378, 7419,
    7460, 7501, 7541, 7582, 7623, 7664, 7705, 7746, 7786, 7827, 7868, 7909, 7950, 7992, 8033, 8074, 8115, 8157, 8198,
    8240, 8281, 8323, 8365, 8407, 8449, 8491, 8533, 8575, 8617, 8659, 8701, 8743, 8786, 8828, 8870, 8913, 8955, 8998,
    9040, 9083, 9125, 9168, 9210, 9253, 9296, 9338, 9381, 9423, 9466, 9508, 9551, 9593, 9636, 9679, 9721, 9764, 9806,
    9849, 9891, 9934, 9977, 10019, 10062, 10104, 10147, 10190, 10232, 10275, 10318, 10361, 10404, 10446, 10489, 10532,
    10575, 10618, 10661, 10703, 10746, 10789, 10832, 10875, 10917, 10960, 11002};
constexpr uint16_t kPalms[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 43, 85, 128, 171, 213, 255, 297, 340, 381, 423, 464, 506,
    547, 588, 629, 670, 711, 752, 792, 833, 873, 913, 953, 993, 1033, 1073, 1113, 1153, 1193, 1233, 1273, 1312, 1352,
    1392, 1432, 1471, 1511, 1551, 1591, 1631, 1671, 1711, 1751, 1791, 1831, 1871, 1912, 1952, 1993, 2034, 2074, 2115,
    2156, 2197, 2238, 2279, 2321, 2362, 2404, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445,
    2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445,
    2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445,
    2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445,
    2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445,
    2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445,
    2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445, 2445};
constexpr int kPushFrames = int(sizeof kPush / sizeof *kPush);
constexpr double kPushUnits = kPush[kPushFrames - 1] * .1;
constexpr int kInFrames = int(sizeof kIn / sizeof *kIn), kOutFrames = int(sizeof kOut / sizeof *kOut);
constexpr double kInUnits = kIn[kInFrames - 1] * .1, kOutUnits = kOut[kOutFrames - 1] * .1;

enum Clip { Poise, In, Loop, Out, Push };
constexpr const char* kNames[] = {"stage.poise", "stage.walk_in", "stage.stride", "stage.walk_out", "stage.push"};
struct Now { Clip clip; int frame; double gone; };     // gone: units along the way

// The loops of a way of so many units, from a stand or already walking, to a stand or on. Between two stands she has to
// come out with whole steps: the loop is stretched for that by up to a tenth. Without one it is not.
// A way shorter than what it begins and ends with together (walk_in and walk_out 880 units, push
// and walk_out 1570) is walked to the end of those, further than was asked.
struct Plan {
    double in = 0, loop = 0, out = 0;                   // units
    double turns = 0, first = 0;                        // loops, the frame it begins at
    double seconds = 0;
    bool door = false;                                  // she begins with stage.push
};
inline Plan plan(double units, bool from_stand, bool to_stand, bool door = false) {
    Plan p;
    p.door = door; from_stand = from_stand || door;
    const int into = door ? kThrough : kInto, frames = door ? kPushFrames : kInFrames;
    p.in = door ? kPushUnits : from_stand ? kInUnits : 0; p.out = to_stand ? kOutUnits : 0;
    p.loop = units - p.in - p.out > 0 ? units - p.in - p.out : 0;
    p.turns = p.loop / kUnits; p.first = from_stand ? into : 0;
    if (from_stand && to_stand) {
        const double part = double((kFrom - into + kFrames) % kFrames) / kFrames;
        double whole = std::floor(p.turns - part + .5);
        if (whole < 0) whole = 0;
        p.turns = whole + part;
    } else if (to_stand) p.first = kFrom - p.turns * kFrames;
    p.seconds = p.turns * kLoop + ((from_stand ? frames - 1 : 0) + (to_stand ? kOutFrames - 1 : 0)) / double(kRate);
    return p;
}
inline Now at(const Plan& p, double seconds) {
    if (seconds < 0) seconds = 0;
    if (p.in > 0) {
        const int k = int(seconds * kRate + .5), frames = p.door ? kPushFrames : kInFrames;
        if (k < frames - 1) return {p.door ? Push : In, k, (p.door ? kPush : kIn)[k] * .1};
        seconds -= double(frames - 1) / kRate;
    }
    if (seconds < p.turns * kLoop || p.out <= 0) {
        const double t = p.turns > 0 && seconds < p.turns * kLoop ? seconds / kLoop : p.turns;
        const int k = int(std::floor(t * kFrames + .5));
        int f = (int(std::floor(p.first + .5)) + k) % kFrames;
        if (f < 0) f += kFrames;
        return {Loop, f, p.in + (p.turns > 0 ? p.loop * k / (p.turns * kFrames) : 0)};
    }
    const int k = int((seconds - p.turns * kLoop) * kRate + .5);
    const double so_far = p.in + p.loop;
    return k < kOutFrames ? Now{Out, k, so_far + kOut[k] * .1} : Now{Poise, 0, so_far + p.out};
}
} }
