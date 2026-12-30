// Street reflexes. All positions are in city units, on the minds' clock.
#pragma once
#include "city_fight.h"
#include "city_mind.h"

namespace trmod { namespace walkers { struct Scene; } namespace fight {
struct Flight { float x, z, pace; uint8_t act; bool first, done, family; };
bool flight(uint32_t id, float x,float y,float z, const walkers::Scene& scene, const walkers::Walker* leader, Flight& step);
bool fleeing(uint32_t id);
bool footfall(uint32_t id,float x,float z,float u,float v,const walkers::Scene& s);
float duck(uint32_t id);
float glance_back(uint32_t id);
void stride(uint32_t id,float speed);
void volley(float x,float z,uint32_t from);
void clear_feelings();
void witness(uint32_t who, const minds::Deed& d, bool saw, float metres);
void nearby(const int* slots, int count, uint8_t* wake);
bool reaction(int slot, minds::Move& m, bool reserved);
void tending(uint32_t who, minds::Move& m);
void stained(Cause what, float amount);                  // Stench or BloodOnHer, zero washes it off
float berth();
constexpr int origin = minds::kDutyAt | 0x100000;             // separate from focus, will and brawl
bool place(int at, float& x, float& z);
const char* response(uint32_t who);
void grieve(uint32_t id,float x,float z);
} }
