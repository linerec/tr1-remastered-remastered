// The numbers on the flags of the bus stops, in the street (stop_board.h has the plates).
#pragma once
#include <cstdint>
#include <vector>

namespace trmod { namespace stopboard {
struct Stop { float x, y, z, yaw; uint8_t n, no[4]; };      // the pole's foot in city units, the road's direction, the numbers
void show(const std::vector<Stop>& stops);                  // render thread, between yearshow::before() and draw()
void shut();                                                // any thread
} }
