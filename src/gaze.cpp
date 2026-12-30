// See gaze.h. The mouse turns the game's look inside its input poll (+4 the yaw, +0xC the pitch of the poll's block); what the poll has added
// there is what the hand has asked for this tick, whatever the sensitivity, and a stick's turn arrives the same way.
#include "gaze.h"

#include <cstring>

#include "common.h"
#include "engine.h"
#include "pause.h"

namespace trmod {
namespace tr1 = both;
namespace gaze {
namespace {
constexpr size_t kYaw = 4, kPitch = 4 + 8;           // in the poll's block
Look g_yaw, g_pitch;
Neck g_neck;
int16_t g_gave[2] = {}; bool g_given = false;        // the look as this left it
constexpr double kLevel = .11;                      // the lens at rest looks down a little: her head is upright then

template <class T> T& at(uint8_t* p, size_t off) { return *reinterpret_cast<T*>(p + off); }
double weight() {
    const double w = camera_mod.on ? weight_.load() * .01 : 0;
    return aim_mode_now() ? w * .3 : w;              // with a gun in her hand the hand must be quick
}
// Standing, walking, running, turning, stepping aside, landing, in the air off a jump: her neck is free. Everything else has her head.
double free_neck(uint8_t* item, uint8_t* info, double& most) {
    static constexpr uint64_t free_ = 1ull << 0 | 1ull << 1 | 1ull << 2 | 1ull << 3 | 1ull << 5 | 1ull << 6 | 1ull << 7 | 1ull << 14 | 1ull << 15 | 1ull << 16 | 1ull << 20 | 1ull << 21 | 1ull << 22 | 1ull << 28;
    const int state = at<int16_t>(item, tr1::ITEM_STATE);
    most = deg(state == 2 ? 74 : state == 0 || state == 6 || state == 7 ? 62 : state == 1 ? 46 : 38);
    if (state < 0 || !((state < 64 && (free_ >> state & 1)) || state == 65)) return 0;
    if (at<int16_t>(item, tr1::ITEM_HITPOINTS) <= 0 || at<int16_t>(info, tr1::INFO_GUN_STATUS) != 0) return 0;
    const int water = at<int16_t>(info, tr1::INFO_WATER_STATUS); if (water != 0 && water != 4) return 0;      // (4: wading)
    const int type = *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_TYPE); if (type != 0 && type != 3) return 0;
    if (bike_riding() || input_gate_active() || camera_look_on()) return 0;
    return pause::busy() ? .3 : 1;
}
}

void init() {
    close_ = cfg_int(L"camera", L"close", 1) != 0; head_ = cfg_int(L"camera", L"head", 1) != 0;
    near_ = std::clamp(cfg_int(L"camera", L"near", 720), 450, 1400); place_ = std::clamp(cfg_int(L"camera", L"place", 41), 25, 50);
    weight_ = std::clamp(cfg_int(L"camera", L"weight", 50), 0, 100);
    log("gaze: the lens %s, %d behind her, she at %d of a hundred across; weight of the look %d (%.0f ms behind the hand); her head goes first: %s", close_ ? "close" : "as before", near_.load(), place_.load(), weight_.load(), behind(weight_ * .01) * 1000, head_ ? "yes" : "no");
}
void save() {
    cfg_set_int(L"camera", L"close", close_ ? 1 : 0); cfg_set_int(L"camera", L"head", head_ ? 1 : 0);
    cfg_set_int(L"camera", L"near", near_); cfg_set_int(L"camera", L"place", place_); cfg_set_int(L"camera", L"weight", weight_);
}
int g_hand[3] = {};
void hand(int yaw, int pitch, int ticks) { g_hand[0] = yaw; g_hand[1] = pitch; g_hand[2] = ticks; }
void rest() { g_yaw.drop(); g_pitch.drop(); g_given = false; }
double wanted() { return g_yaw.owed; }

void poll(void* block, int16_t yaw, int16_t pitch) {
    uint8_t* const b = static_cast<uint8_t*>(block); if (!b || !g_base) return;
    const uint8_t* const face = *reinterpret_cast<uint8_t* const*>(g_base + tr1::RVA_IFACE_PTR);
    if (!face || !(face[tr1::IFACE_FLAGS] & 2)) { rest(); return; }          // the old controls have their own camera
    int16_t &y = at<int16_t>(b, kYaw), &p = at<int16_t>(b, kPitch);
    // Somebody else has turned the view since: a warp, a scene, a vehicle. A small turn goes on beside the hand's, a jump ends it.
    if (g_given && std::abs(int(int16_t(yaw - g_gave[0]))) > int(deg(20))) { g_yaw.drop(); g_pitch.drop(); }
    if (g_hand[2] > 0) { y = int16_t(y + g_hand[0]); p = int16_t(std::clamp(p + g_hand[1], -kPitchMost, kPitchMost)); }
    const double w = weight();
    const int dy = g_yaw.step(int16_t(y - yaw), w);
    double up = int16_t(p - pitch);                                         // no farther than the game lets it: nothing piles up behind the end
    up = std::clamp(pitch + g_pitch.owed + up * gain(w), double(-kPitchMost), double(kPitchMost)) - pitch - g_pitch.owed; up /= gain(w);
    const int dp = g_pitch.step(up, w);
    y = int16_t(yaw + dy); p = int16_t(std::clamp(pitch + dp, -kPitchMost, kPitchMost));
    g_gave[0] = y; g_gave[1] = p; g_given = true;
}

void after() {
    turns = false; if (!g_base || eng::three()) return;
    uint8_t* const item = tr1::lara_item(); if (!item) { g_neck.drop(); return; }
    uint8_t* const info = tr1::lara_info(); double most = 0;
    const double share = camera_mod.on && head_ && close_ ? free_neck(item, info, most) : 0;
    const int16_t yaw = *reinterpret_cast<const int16_t*>(g_base + tr1::RVA_CAMERA_INPUT);
    const uint8_t* const face = *reinterpret_cast<uint8_t* const*>(g_base + tr1::RVA_IFACE_PTR);
    const bool modern = face && (face[tr1::IFACE_FLAGS] & 2);
    g_neck.step(yaw + g_yaw.owed - at<int16_t>(item, tr1::ITEM_ROT_Y), (sight + kLevel) * (kTurn / 6.283185307) + g_pitch.owed, most ? most : deg(40), modern ? share : 0);
    if (g_hand[2] > -20) {                           // (a test asked for it)
        if (g_hand[2]) log("gaze: view %.1f owed %.1f her %.1f head %.1f shoulders %.1f nod %.1f", yaw / deg(1), g_yaw.owed / deg(1), at<int16_t>(item, tr1::ITEM_ROT_Y) / deg(1), g_neck.out[0] / deg(1), g_neck.out[2] / deg(1), g_neck.out[1] / deg(1));
        if (g_hand[2]) --g_hand[2];
    }
    if (g_neck.hold.x < .002) return;
    for (int i = 0; i < 4; ++i) turned[i] = float(g_neck.out[i] * (6.283185307 / kTurn));
    turns = true;
}
} }
