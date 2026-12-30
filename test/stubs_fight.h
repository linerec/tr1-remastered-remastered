// Include once in the test program. No shooting, no alarm, ordinary walking.
#pragma once
#include "../src/city_gunplay.h"
#include "../src/city_feel.h"

namespace trmod::fight {
bool aim(float*) { return false; }
bool in_town() { return false; }
void fired(int, const float*, const float*, bool) {}
int spread(int) { return 0; }
void feels(uint32_t, Cause, float, float, float) {}
void volley(float, float, uint32_t) {}
void clear_feelings() {}
void witness(uint32_t, const minds::Deed&, bool, float) {}
void nearby(const int*, int, uint8_t*) {}
bool reaction(int, minds::Move&, bool) { return false; }
void tending(uint32_t, minds::Move&) {}
float berth() { return 0; }
bool place(int, float&, float&) { return false; }
void grieve(uint32_t, float, float) {}
bool flight(uint32_t, float, float, float, const walkers::Scene&, const walkers::Walker*, Flight&) { return false; }
bool fleeing(uint32_t) { return false; }
bool footfall(uint32_t, float, float, float, float, const walkers::Scene&) { return true; }
void stride(uint32_t, float) {}
}
namespace trmod::city {
void begin_shot(int) {}
void end_shot(int, bool, bool) {}
void level_shot(unsigned char*) {}
}
