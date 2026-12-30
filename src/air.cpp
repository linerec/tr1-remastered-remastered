// Infinite Oxygen: hold Lara's air at its maximum. The maximum differs by setting (0x708 or
// 0xA8C), so we learn it: whenever the engine refills air (surfacing) we remember the highest
// value seen for the current level, and clamp to that while the mod is on.
#include "common.h"
#include "engine.h"
#include "own_things.h" // JOY account

namespace trmod {
namespace tr1 = both;
namespace {

uint8_t* g_last_item = nullptr;
int16_t g_air_max = 0x708;

void top_up() {
    __try {
        uint8_t* item = tr1::lara_item();
        if (!item) return;
        if (item != g_last_item) {  // new level / reload: forget what we learned
            g_last_item = item;
            g_air_max = 0x708;
        }
        auto* air = reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_AIR);
        if (*air > g_air_max) g_air_max = *air;
        if (air_mod.on && *air < g_air_max) *air = g_air_max;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        air_mod.on = false;
        log("air: access violation while touching game memory; disabling");
    }
}

bool air_init() {
    if (!cfg_int(L"air", L"enabled", 1)) return false;
    air_mod.on = cfg_int(L"air", L"default_on", 0) != 0;
    return true;
}

}  // namespace

// JOY account. Only share a breath the engine actually took. Surface refill, saves, and the
// infinite-air switch continue to use the native scale, even when the menu option is disabled.
int account::air_before(){
    if(!bottle || air_mod.on)return 0;
    __try {
        const auto p=tr1::lara_info();
        if(p && *reinterpret_cast<int16_t*>(p+tr1::INFO_WATER_STATUS)==1)
            return *reinterpret_cast<int16_t*>(p+tr1::INFO_AIR);
    } __except(EXCEPTION_EXECUTE_HANDLER){}
    return 0;
}
void account::air_after(int before){
    static Breath breath;
    if(before<=0){breath.extra=false;return;}
    __try {
        auto p=tr1::lara_info();
        if(p)breath.assist(before,*reinterpret_cast<int16_t*>(p+tr1::INFO_AIR),
                           *reinterpret_cast<int16_t*>(p+tr1::INFO_WATER_STATUS)==1);
    } __except(EXCEPTION_EXECUTE_HANDLER){}
}

Mod air_mod = {"air", "Infinite Oxygen", air_init, top_up, nullptr, nullptr, false, false, BOTH_GAMES, true};

}  // namespace trmod
