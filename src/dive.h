#pragma once
#include <atomic>
#include <vector>
#include <cstdint>

namespace trmod {
namespace city { struct Moving; }
namespace dive {
// Control thread. Keep the quest and test readers usable on their own.
inline const wchar_t* (*offer)(bool action,bool korean)=nullptr;
inline void (*inspect)(const char*)=nullptr;
inline std::atomic<float> reflection{};
void tick(uint8_t* item,float x,float y,float z,bool swim);
void draw(std::vector<city::Moving>& list,float x,float z,double seconds);
} }
