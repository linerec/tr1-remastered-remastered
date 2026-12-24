// Infinite Oxygen: hold Lara's air at its maximum. The maximum differs by setting (0x708 or
// 0xA8C), so we learn it: whenever the engine refills air (surfacing) we remember the highest
// value seen for the current level, and clamp to that while the mod is on.
#include "common.h"
#include "engine.h"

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

Mod air_mod = {"air", "Infinite Oxygen", air_init, top_up, nullptr, nullptr, false, false, BOTH_GAMES};

}  // namespace trmod
