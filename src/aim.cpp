// Aim Assist: a wider and steadier auto-aim, by scaling the game's own weapon table.
//
// With weapons out Lara auto-targets enemies inside a cone in front of her and her arms track them. The numbers live
// in a table in the game DLL's .data section (found with REA/Ghidra; see game_tr1.h): per weapon (pistols, magnums,
// uzis, shotgun) the target-lock angles, the arm limits, the arm tracking speed, the shot spread and the range. We
// verify that table against the exact values it ships with, keep a copy, and write scaled values while the mod is on
// (the menu toggle restores the originals). Damage is not touched.
//   lock_scale        wider lock cone and arm limits (1.3 = +-60 degrees becomes +-78)
//   range_scale       longer lock range
//   aim_speed_scale   arms swing to the target faster
//   accuracy_scale    shot spread; smaller = tighter (the shotgun has none to begin with)
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "common.h"
#include "engine.h"

namespace trmod {
namespace tr1 = both;
namespace {

struct Saved { uint8_t raw[tr1::WEAPON_STRIDE]; };
// The weapon table of either game, as shipped. ready: it matched and is saved.
struct Table { uint8_t* at; int n; bool ready; Saved orig[::tr2::WEAPON_COUNT]; };
Table g_table[2] = {};
double g_lock = 1.3, g_range = 1.25, g_speed = 1.5, g_acc = 0.6;

uint8_t* entry(const Table& t, int k) { return t.at + static_cast<size_t>(k) * tr1::WEAPON_STRIDE; }

// Pistols, magnums, uzis, shotgun exactly as shipped: lock yaw +-10920 (60 degrees at 182 units/degree), range 8192, and
// the sample numbers 8, 44, 43, 45. Anything else (another game build) leaves the table alone.
// The second game: automatic pistols for the magnums (21), then M16 (range 12288), grenade launcher and harpoon gun.
bool table_matches(const Table& t) {
    static const int16_t kSample[2][::tr2::WEAPON_COUNT] = {{8, 44, 43, 45}, {8, 21, 43, 45, 0, 0, 0}};
    for (int k = 0; k < t.n; ++k) {
        const uint8_t* e = entry(t, k);
        if (*reinterpret_cast<const int16_t*>(e + tr1::WI_LOCK) != -10920) return false;
        if (*reinterpret_cast<const int16_t*>(e + tr1::WI_LOCK + 2) != 10920) return false;
        if (*reinterpret_cast<const int32_t*>(e + tr1::WI_TARGET_DIST) != (k == ::tr2::GUN_M16 - 1 ? 12288 : 8192)) return false;
        if (*reinterpret_cast<const int16_t*>(e + tr1::WI_SAMPLE) != kSample[&t - g_table][k]) return false;
    }
    return true;
}

int16_t scaled(int16_t v, double s, int limit) {
    double x = v * s;
    if (x > limit) x = limit;
    if (x < -limit) x = -limit;
    return static_cast<int16_t>(std::lround(x));
}

double read_scale(const wchar_t* key, const wchar_t* def, double lo, double hi) {
    wchar_t buf[24];
    cfg_str(L"aim", key, def, buf, 24);
    double v = _wtof(buf);
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return v;
}

// Write the scaled values (on) or the saved originals (off).
void apply(Table& t, bool on) {
    if (!t.ready) return;
    __try {
        for (int k = 0; k < t.n; ++k) {
            uint8_t* e = entry(t, k);
            memcpy(e, t.orig[k].raw, tr1::WEAPON_STRIDE);
            if (!on) continue;
            // 12 angles: lock, left arm, right arm; each is yaw min, yaw max, pitch min, pitch max
            for (int i = 0; i < 12; ++i) {
                auto* a = reinterpret_cast<int16_t*>(e + 2 * i);
                const int limit = (i % 4 < 2) ? 32000 : 16000;     // yaw may go nearly all the way round, pitch stays below 90 degrees
                *a = scaled(*a, g_lock, limit);
            }
            auto* speed = reinterpret_cast<int16_t*>(e + tr1::WI_AIM_SPEED);
            *speed = scaled(*speed, g_speed, 8000);
            auto* spread = reinterpret_cast<int16_t*>(e + tr1::WI_ACCURACY);
            *spread = scaled(*spread, g_acc, 8000);
            auto* dist = reinterpret_cast<int32_t*>(e + tr1::WI_TARGET_DIST);
            *dist = static_cast<int32_t>(std::lround(*dist * g_range));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("aim: access violation while writing the weapon table; giving up");
        t.ready = false;
    }
}

// Saves the table of the game that is on. False: it is not the known one.
bool take(Table& t) {
    t.at = g_base + tr1::RVA_WEAPON_TABLE;
    t.n = tr1::WEAPON_COUNT;
    __try {
        if (!table_matches(t)) {
            log("aim: weapon table does not look like the known build; aim assist unavailable");
            return false;
        }
        for (int k = 0; k < t.n; ++k) memcpy(t.orig[k].raw, entry(t, k), tr1::WEAPON_STRIDE);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("aim: access violation while reading the weapon table; aim assist unavailable");
        return false;
    }
    return t.ready = true;
}

bool aim_init() {
    g_table[0].ready = false;
    if (!cfg_int(L"aim", L"enabled", 1) || !take(g_table[0])) return false;
    g_lock = read_scale(L"lock_scale", L"1.3", 1.0, 2.0);
    g_range = read_scale(L"range_scale", L"1.25", 1.0, 2.0);
    g_speed = read_scale(L"aim_speed_scale", L"1.5", 1.0, 4.0);
    g_acc = read_scale(L"accuracy_scale", L"0.6", 0.0, 1.0);
    aim_mod.on = cfg_int(L"aim", L"default_on", 1) != 0;
    apply(g_table[0], aim_mod.on);
    log("aim: lock x%.2f range x%.2f aim speed x%.2f spread x%.2f default_on=%d", g_lock, g_range, g_speed, g_acc, (int)aim_mod.on);
    return true;
}

void aim_toggle(bool on) {
    for (Table& t : g_table) apply(t, on);
}

// The second game's table, once: its DLL comes after the mods have started.
void aim_pre() {
    static bool tried = false;
    if (!eng::two() || tried) return;
    tried = true;
    if (take(g_table[1])) apply(g_table[1], aim_mod.on);
}

}  // namespace

Mod aim_mod = {"aim", "Aim Assist (wider lock-on, steadier aim)", aim_init, aim_pre, nullptr, aim_toggle, false, false, BOTH_GAMES};

}  // namespace trmod
