// Where the city's vehicles have their driver's cushion and their headlamps: level units from the middle of the model on the road, right, up and ahead.
// From drive.py's kingsmere.vehicle (23 December); a kind that is not here has nobody drawn in it.
#pragma once
#include <cstring>

namespace trmod { namespace city {
struct CarSeat { const char* kind; float right, up, ahead, tall, lamp_right, lamp_up, lamp_ahead; };
inline const CarSeat* car_seat(const char* kind) {
    static const CarSeat all[] = {
        {"hatch80", 143, 226, -26, 590, 252, 285, 827},
        {"hatch90", 145, 228, -30, 610, 276, 317, 798},
        {"city", 130, 217, -52, 590, 231, 284, 733},
        {"saloon", 145, 226, -17, 598, 246, 299, 875},
        {"executive", 152, 230, -13, 606, 206, 314, 941},
        {"estate", 145, 226, -22, 606, 267, 294, 872},
        {"people", 161, 252, 143, 728, 285, 335, 877},
        {"coupe", 145, 208, -69, 549, 267, 279, 865},
        {"van_small", 145, 228, 17, 765, 258, 293, 873},
        {"taxi", 148, 256, 82, 797, 226, 321, 853},
        {"police", 145, 226, -17, 656, 246, 299, 875},
        {"van_large", 191, 334, 282, 975, 278, 347, 967},
        {"ambulance", 191, 334, 347, 1228, 278, 347, 1032},
        {"milk_float", 148, 334, 703, 924, 243, 312, 1006},
        {"lorry_box", 239, 421, 734, 1406, 334, 340, 1281},
        {"lorry_tipper", 271, 516, 799, 1194, 378, 436, 1403},
        {"lorry_skip", 266, 508, 777, 1247, 372, 427, 1377},
        {"fire_engine", 271, 490, 907, 1402, 378, 410, 1542},
        {"motorcoach", 269, 512, 1714, 1402, 366, 343, 2173},
        {"minibus", 191, 334, 282, 975, 278, 347, 967},
        {"ice_van", 191, 334, 282, 1548, 278, 347, 967},
        {"breakdown", 248, 447, 690, 1233, 347, 366, 1238},
        {"tractor", -0, 651, -278, 1115, 322, 414, 746},
        {"tourer", 125, 278, -265, 587, 252, 284, 929},
        {"bus_single", 269, 499, 1736, 1293, 383, 312, 2171},
        {"bus_double", 269, 542, 1671, 1879, 365, 317, 2093},
    };
    for (const CarSeat& s : all) if (!std::strcmp(s.kind, kind)) return &s;
    return nullptr;
}
} }
