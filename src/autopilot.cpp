// Diagnostic autopilot ([debug] autopilot=1; off by default, no menu entry). Once a level is running it turns on the
// Modern Camera, Face Forward and God Mode, draws the weapons and then plays a fixed sequence of movement inputs
// (all eight directions, quick switches, stops), logging Lara's state every tick. Used to look at the aim-mode
// movement without anyone at the keyboard: the trace goes to trmod.log ("ap:" lines), screenshots are taken from
// outside. It only writes the input flags in its pre(), which runs before every other mod's pre().
#include <cstdio>

#include "common.h"
#include "game_tr1.h"

namespace trmod {

void facing_debug(int16_t* hips, int16_t* move, bool* hips_valid);

namespace {

constexpr uint32_t F = 0x1, B = 0x2, L = 0x4, R = 0x8;

struct Step { uint32_t bits; int ticks; const char* name; };
const Step k_script[] = {
    {0, 30, "idle"},
    {F, 30, "W"}, {F | R, 30, "WD"}, {R, 30, "D"}, {B | R, 30, "SD"}, {B, 30, "S"}, {B | L, 30, "SA"}, {L, 30, "A"},
    {F | L, 30, "WA"}, {0, 25, "idle"},
    {F, 9, "W"}, {R, 9, "D"}, {B, 9, "S"}, {L, 9, "A"}, {F, 9, "W"}, {L, 9, "A"}, {B, 9, "S"}, {R, 9, "D"},
    {0, 25, "idle"},
    {R, 40, "D"}, {L, 40, "A"}, {0, 20, "idle"}, {B, 40, "S"}, {F, 40, "W"}, {0, 25, "idle"},
    {F, 20, "W"}, {F | R, 12, "WD"}, {F | L, 12, "WA"}, {F | R, 12, "WD"}, {F, 20, "W"}, {0, 30, "idle"},
};
constexpr int k_steps = sizeof(k_script) / sizeof(k_script[0]);

bool g_enabled = false;
int g_phase = 0;        // 0 wait for a level, 1 draw, 2 script, 3 done
int g_wait = 0;
int g_step = 0;
int g_left = 0;
int g_tick = 0;
uint32_t g_inject = 0;
const char* g_name = "";

bool autopilot_init() {
    g_enabled = cfg_int(L"debug", L"autopilot", 0) != 0;
    if (g_enabled) log("autopilot: ON - will drive Lara through the aim-mode test sequence once a level runs");
    return g_enabled;
}

void autopilot_pre() {
    if (!g_enabled || g_phase == 3) return;
    __try {
        uint8_t* item = tr1::lara_item();
        if (!item || *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) < 1) { g_wait = 0; return; }
        if (menu_is_open()) return;
        auto* in = reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
        const int16_t gun = *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_GUN_STATUS);
        ++g_tick;
        if (g_phase == 0) {
            if (++g_wait < 60) return;
            camera_mod.on = true;
            facing_mod.on = true;
            god_mod.on = true;
            // Lara's Home has no guns: give everything (giveall's pre runs right after this one) and pick the pistols.
            auto* req = reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_REQUEST_GUN);
            if (*reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_GUN_TYPE) == 0 && *req == 0) {
                if (giveall_mod.available && giveall_mod.on_toggle) giveall_mod.on_toggle(true);
                *req = 1;
            }
            g_phase = 1;
            g_wait = 0;
            log("autopilot: level running; camera/facing/god on, drawing weapons (gun type %d, request %d)",
                *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_GUN_TYPE), *req);
        }
        if (g_phase == 1) {
            ++g_wait;
            if (gun == 4 || g_wait > 120) {
                g_phase = 2;
                g_step = 0;
                g_left = k_script[0].ticks;
                g_tick = 0;
                log("autopilot: gun_status %d after %d ticks; script starts (%d steps)", gun, g_wait, k_steps);
            } else {
                g_inject = 0x20u;   // Modern Controls: weapons stay out only while the aim/draw bit is held (0x28160)
                g_name = "draw";
                *in = (*in & ~0xFFu) | g_inject;
                return;
            }
        }
        if (g_left <= 0) {
            if (++g_step >= k_steps) {
                g_phase = 3;
                *in &= ~0xFFu;
                log("autopilot: done");
                return;
            }
            g_left = k_script[g_step].ticks;
        }
        --g_left;
        g_inject = k_script[g_step].bits | 0x20u;   // keep aiming
        g_name = k_script[g_step].name;
        *in = (*in & ~0xCAFu) | g_inject;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_enabled = false;
        log("autopilot: access violation; stopped");
    }
}

void autopilot_post() {
    if (!g_enabled || g_phase != 2) return;
    __try {
        uint8_t* item = tr1::lara_item();
        if (!item) return;
        uint8_t* info = tr1::lara_info();
        auto s16 = [](const uint8_t* p, uint32_t o) { return static_cast<int>(*reinterpret_cast<const int16_t*>(p + o)); };
        auto s32 = [](const uint8_t* p, uint32_t o) { return *reinterpret_cast<const int32_t*>(p + o); };
        int16_t hips = 0, move = 0;
        bool hv = false;
        facing_debug(&hips, &move, &hv);
        const int yaw = s16(item, tr1::ITEM_ROT_Y);
        const int ref = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
        auto deg = [](int a) { return static_cast<int16_t>(a) * 360 / 65536; };
        log("ap: t%04d %-4s in=%03X st=%2d goal=%2d anim=%3d fr=%4d yaw=%4d ref=%4d move=%4d hips=%4d%s x=%6d z=%6d spd=%3d gun=%d torso=%4d arms=%4d/%4d",
            g_tick, g_name, g_inject, s16(item, tr1::ITEM_STATE), s16(item, tr1::ITEM_GOAL), s16(item, tr1::ITEM_ANIM),
            s16(item, tr1::ITEM_FRAME), deg(yaw), deg(ref), deg(move - yaw), deg(hips - yaw), hv ? "" : "?",
            s32(item, tr1::ITEM_POS_X), s32(item, tr1::ITEM_POS_Z), s16(item, tr1::ITEM_SPEED),
            s16(info, tr1::INFO_GUN_STATUS), deg(s16(info, tr1::INFO_TORSO_Y_ROT)), deg(s16(info, tr1::INFO_LEFT_ARM_Y)),
            deg(s16(info, tr1::INFO_RIGHT_ARM_Y)));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

}  // namespace

Mod autopilot_mod = {"autopilot", nullptr, autopilot_init, autopilot_pre, autopilot_post, nullptr, true, false};

}  // namespace trmod
