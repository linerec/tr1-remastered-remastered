#pragma once
#include "city_fight.h"
#include <atomic>
#include <vector>

namespace trmod {
namespace walkers { struct Walker; }
namespace minds { struct World; struct Now; }
namespace city { struct Person; }
namespace fight {
inline std::atomic<int> blood{1};       // [city] blood, 0..3
inline std::atomic<float> on_her{0};
void freeze(uint32_t citizen, float ms); // for GUNS::hold; shots also get 40 ms in strike
void street(const minds::World* world, const minds::Now* now);
void clear_bodies();
void keep_signs(std::vector<uint8_t>& out);
size_t read_signs(const uint8_t* data,size_t size);
void dress(int slot, uint32_t id, city::Person& p);
void publish();
bool still(uint32_t id);
float pace(uint32_t id);
void fetched(uint32_t id);
bool resting(uint32_t id, float& x, float& y, float& z, float& yaw);
bool chest(uint32_t id, float* at);                    // of somebody hurt
} }
