// Feather Fall: like the potion in Prince of Persia. Short hops stay exactly as they are, but once a fall gets faster
// than a normal jump ever does (trigger), her fall speed is eased down to float_speed and held there until she lands,
// so she drifts down instead of plummeting and never takes fall damage.
//
// Engine (tomb1_orig.dll, D): the landing check LaraLandedBad (0x26800) hurts her only when fall_speed > 140 (0x8C)
// and kills her outright above 154; lara_as_forwardjump / compress switch to FAST_FALL (the scream) above 133 (0x85).
// A running jump that lands on its own level reaches about 104. Gravity adds 6 per tick (1 per tick above 128).
// Applied before and after LaraControl, so even the tick that lands sees the low speed.
#include <cstdlib>

#include "common.h"
#include "game_tr1.h"

namespace trmod {
namespace {

int g_trigger = 110;   // a fall faster than this (units/tick) becomes a float
int g_float = 40;      // fall speed held while floating
int g_ease = 8;        // how much the speed drops per call while easing into the float (pre and post both apply)
bool g_floating = false;
int g_logged = 0;

bool featherfall_init() {
    if (!cfg_int(L"featherfall", L"enabled", 1)) return false;
    g_trigger = cfg_int(L"featherfall", L"trigger", 110);
    g_float = cfg_int(L"featherfall", L"float_speed", 40);
    g_ease = cfg_int(L"featherfall", L"ease", 8);
    if (g_trigger < 20) g_trigger = 20;
    if (g_trigger > 130) g_trigger = 130;   // must stay under the FAST_FALL switch (133) and the damage (140)
    if (g_float < 8) g_float = 8;
    if (g_float > g_trigger) g_float = g_trigger;
    if (g_ease < 1) g_ease = 1;
    featherfall_mod.on = cfg_int(L"featherfall", L"default_on", 0) != 0;
    log("featherfall: trigger %d, float speed %d, ease %d per call, default_on=%d", g_trigger, g_float, g_ease,
        (int)featherfall_mod.on);
    return true;
}

void featherfall_tick() {
    if (!featherfall_mod.on) { g_floating = false; return; }
    __try {
        uint8_t* item = tr1::lara_item();
        if (!item || *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) < 1 ||
            *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_WATER_STATUS) != 0 ||
            (*reinterpret_cast<uint16_t*>(item + tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) == 0) {
            g_floating = false;   // landed, swimming, dead or between levels
            return;
        }
        auto* fs = reinterpret_cast<int16_t*>(item + tr1::ITEM_FALL_SPEED);
        if (!g_floating && *fs > g_trigger) {
            g_floating = true;
            if (g_logged++ < 50) log("featherfall: floating (fall speed %d)", static_cast<int>(*fs));
        }
        if (g_floating && *fs > g_float) {
            const int v = *fs - g_ease;
            *fs = static_cast<int16_t>(v < g_float ? g_float : v);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        featherfall_mod.on = false;
        g_floating = false;
        log("featherfall: access violation while touching game memory; disabling");
    }
}

}  // namespace

Mod featherfall_mod = {"featherfall", "Feather Fall (no fall damage)", featherfall_init, featherfall_tick, featherfall_tick,
                       nullptr, false, false};

}  // namespace trmod
