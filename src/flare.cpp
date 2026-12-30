// Chest-mounted tactical flashlight (replaces Flare): mounted on Lara's sternum (torso joint 7). The light
// is off when the game starts.
// Press the key ([flare] key, F) or select Flashlight on the weapon wheel to switch it on or off while exploring dark
// caves. The beam follows her torso orientation with gentle camera elevation tracking, casts a volumetric cone through
// cave mist and directional spotlight relief across rough rock (via FlashlightState read by rock.cpp), and adds a
// single-bounce light where the beam meets a wall through the engine's dynamic light list. Nothing lights Lara from
// behind: a light at her back lit her back, hair and arms brightly, which a lamp on her chest cannot do.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

#include "common.h"
#include "engine.h"
#include "torch.h" // JOY torch
#include "city_physics.h"
#include "city_rooms.h"
#include "country_floor.h"
#include "own_things.h"

namespace trmod {
namespace tr1 = both;
#include "torch_trace.inl" // JOY torch
namespace {

constexpr double kPi = 3.14159265358979323846;

UINT g_vk = 'F';
bool g_was_down = false;
bool g_sound = true;
bool g_on = false;               // flashlight switch: off until the player presses the key
int g_full_logged = 0;
volatile int g_brightness = 100; // [flare] brightness, 10..100 % (weapon wheel dimmer)

bool g_smooth_ok = false;
float g_spos[3] = {};
float g_sdir[3] = {0.0f, 0.06f, 1.0f};

std::mutex g_state_mx;
FlashlightState g_state = {};

template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }

// One soft light in the engine's dynamic light list for this tick (scaled by brightness dimmer).
bool push_light(int x, int y, int z, int falloff, int r, int g, int b) {
    const int pct = g_brightness;
    if (pct < 100) {
        r = r * pct / 100;
        g = g * pct / 100;
        b = b * pct / 100;
        falloff = falloff * (200 + pct) / 300;
    }
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    auto& count = at<int32_t>(g_base + tr1::RVA_DYN_COUNT, 0);
    if (count < 0 || count >= tr1::DYN_MAX) {
        if (g_full_logged++ < 3) log("flashlight: the dynamic light list is full (%d); no light this tick", count);
        return false;
    }
    uint8_t* e = g_base + tr1::RVA_DYN_LIGHTS + static_cast<size_t>(count) * tr1::DYN_STRIDE;
    at<int32_t>(e, tr1::DYN_X) = x;
    at<int32_t>(e, tr1::DYN_Y) = y;
    at<int32_t>(e, tr1::DYN_Z) = z;
    at<uint16_t>(e, tr1::DYN_FALLOFF) = static_cast<uint16_t>(falloff);
    e[tr1::DYN_TYPE] = *(g_base + tr1::RVA_DYN_TYPE);
    e[tr1::DYN_ON] = 1;
    e[tr1::DYN_R] = static_cast<uint8_t>(r);
    e[tr1::DYN_G] = static_cast<uint8_t>(g);
    e[tr1::DYN_B] = static_cast<uint8_t>(b);
    ++count;
    return true;
}

// The engine's floor lookups write two globals the game's own collision relies on; put them back.
struct ProbeGuard {
    int32_t height_type;
    void* trigger_index;
    ProbeGuard()
        : height_type(at<int32_t>(g_base + tr1::RVA_HEIGHT_TYPE, 0)),
          trigger_index(at<void*>(g_base + tr1::RVA_TRIGGER_INDEX, 0)) {}
    ~ProbeGuard() {
        at<int32_t>(g_base + tr1::RVA_HEIGHT_TYPE, 0) = height_type;
        at<void*>(g_base + tr1::RVA_TRIGGER_INDEX, 0) = trigger_index;
    }
};

// March along the flashlight beam using TR1's own room/floor/ceiling probes to estimate the first wall or floor hit.
float probe_beam_hit(const float pos[3], const float dir[3], int16_t start_room, float limit) {
    const ProbeGuard guard;
    auto get_floor = reinterpret_cast<tr1::GetFloorFnT>(g_base + tr1::RVA_GET_FLOOR);
    auto get_height = reinterpret_cast<tr1::GetHeightFnT>(g_base + tr1::RVA_GET_HEIGHT);
    auto get_ceiling = reinterpret_cast<tr1::GetHeightFnT>(g_base + tr1::RVA_GET_CEILING);
    int16_t room = start_room;
    float prev_t = 80.0f;
    const int steps = int(std::ceil(limit/256.f));
    for (int i = 1; i <= steps; ++i) {
        const float t = (std::min)(limit,float(i)*256.f);
        const int x = static_cast<int>(std::lround(pos[0] + dir[0] * t));
        const int y = static_cast<int>(std::lround(pos[1] + dir[1] * t));
        const int z = static_cast<int>(std::lround(pos[2] + dir[2] * t));
        int16_t r = room;
        void* floor = get_floor(x, y, z, &r);
        if (!floor) return prev_t;
        const int h = get_height(floor, x, y, z);
        if (h == tr1::NO_HEIGHT || y >= h - 16) {
            // Refine halfway between prev_t and t for smoother bounce light placement
            const float mid = 0.5f * (prev_t + t);
            int16_t rm = room;
            const int mx = static_cast<int>(std::lround(pos[0] + dir[0] * mid));
            const int my = static_cast<int>(std::lround(pos[1] + dir[1] * mid));
            const int mz = static_cast<int>(std::lround(pos[2] + dir[2] * mid));
            void* mf = get_floor(mx, my, mz, &rm);
            const int mh = mf ? get_height(mf, mx, my, mz) : tr1::NO_HEIGHT;
            return (mh == tr1::NO_HEIGHT || my >= mh - 16) ? (0.5f * (prev_t + mid)) : mid;
        }
        const int c = get_ceiling(floor, x, y, z);
        if (c != tr1::NO_HEIGHT && y <= c + 16) return 0.5f * (prev_t + t);
        room = r;
        prev_t = t;
    }
    return limit;
}

// Compute chest mount position (sternum on torso joint 7) and beam direction (torso forward + gentle camera pitch).
void compute_chest_beam(uint8_t* lara, float pos[3], float dir[3]) {
    const float lx = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X));
    const float ly = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y));
    const float lz = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z));

    bool have_joint = false;
    const int32_t* m = reinterpret_cast<const int32_t*>(lara + tr1::ITEM_JOINT_MATRICES +
                                                        tr1::JOINT_TORSO * tr1::JOINT_STRIDE);
    if ((m[3] | m[7] | m[11]) != 0) {
        const float k = 1.0f / 16384.0f;
        const float up[3] = {-m[1] * k, -m[5] * k, -m[9] * k};
        const float fwd[3] = {m[2] * k, m[6] * k, m[10] * k};
        const float fl = std::sqrt(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]);
        const float piv[3] = {lx + static_cast<float>(m[3] >> 14), ly + static_cast<float>(m[7] >> 14),
                              lz + static_cast<float>(m[11] >> 14)};
        if (fl > 0.5f && fl < 1.5f && std::fabs(piv[0] - lx) < 1500.0f && std::fabs(piv[2] - lz) < 1500.0f) {
            const float inv = 1.0f / fl;
            dir[0] = fwd[0] * inv;
            dir[1] = fwd[1] * inv;
            dir[2] = fwd[2] * inv;
            // Mount right on Lara's upper chest harness / sternum, clear of her torso mesh
            pos[0] = piv[0] + up[0] * 115.0f + dir[0] * 54.0f;
            pos[1] = piv[1] + up[1] * 115.0f + dir[1] * 54.0f;
            pos[2] = piv[2] + up[2] * 115.0f + dir[2] * 54.0f;
            have_joint = true;
        }
    }
    if (!have_joint) {
        const double yaw = static_cast<double>(at<int16_t>(lara, tr1::ITEM_ROT_Y)) * (2.0 * kPi / 65536.0);
        dir[0] = static_cast<float>(std::sin(yaw));
        dir[1] = 0.06f;
        dir[2] = static_cast<float>(std::cos(yaw));
        const float l = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        dir[0] /= l; dir[1] /= l; dir[2] /= l;
        pos[0] = lx + dir[0] * 54.0f;
        pos[1] = ly - 520.0f;
        pos[2] = lz + dir[2] * 54.0f;
    }

    // Gently blend in camera vertical pitch so looking up at cave ceilings or down into pits tilts the beam naturally
    const float cx = static_cast<float>(at<int32_t>(g_base + tr1::RVA_CAMERA_POS_X, 0));
    const float cy = static_cast<float>(at<int32_t>(g_base + tr1::RVA_CAMERA_POS_X + 4, 0));
    const float cz = static_cast<float>(at<int32_t>(g_base + tr1::RVA_CAMERA_POS_X + 8, 0));
    const float tx = static_cast<float>(at<int32_t>(g_base + tr1::RVA_CAMERA_TARGET_X, 0));
    const float ty = static_cast<float>(at<int32_t>(g_base + tr1::RVA_CAMERA_TARGET_X + 4, 0));
    const float tz = static_cast<float>(at<int32_t>(g_base + tr1::RVA_CAMERA_TARGET_X + 8, 0));
    const float cdx = tx - cx, cdy = ty - cy, cdz = tz - cz;
    const float cdist = std::sqrt(cdx * cdx + cdy * cdy + cdz * cdz);
    if (cdist > 16.0f && cdist < 65536.0f) {
        if (account::halogen) {
            const float h = std::hypot(dir[0],dir[2]);
            dir[1] = h*(cdy/(std::max)(.36f*cdist,std::hypot(cdx,cdz)));
        } else {
            const float pitch_y = std::clamp(cdy / cdist,-.52f,.58f);
            dir[1] = dir[1] * 0.50f + (pitch_y + 0.05f) * 0.50f;
        }
    } else {
        dir[1] += 0.05f;
    }
    const float dl = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (dl > 1e-4f) { dir[0] /= dl; dir[1] /= dl; dir[2] /= dl; }
}

void publish_off(const float* pos = nullptr) {
    torch::burning = false; // JOY torch
    torch::carried = -1;
    g_smooth_ok = false;
    std::lock_guard<std::mutex> lk(g_state_mx);
    g_state.on = false;
    g_state.power = 0.0f;
    if (pos) {
        std::memcpy(g_state.pos, pos, sizeof g_state.pos);
        g_state.range = -1.0f;   // marks pos as valid Lara chest position even while flashlight is OFF
    } else {
        g_state.range = 0.0f;
    }
}

void publish_state(const float pos[3], const float dir[3], float range, float power) {
    std::lock_guard<std::mutex> lk(g_state_mx);
    g_state.on = true;
    std::memcpy(g_state.pos, pos, sizeof g_state.pos);
    std::memcpy(g_state.dir, dir, sizeof g_state.dir);
    g_state.range = range;
    g_state.power = power;
}

DWORD WINAPI click_beep_thread(LPVOID p) {
    const DWORD freq = static_cast<DWORD>(reinterpret_cast<uintptr_t>(p));
    Beep(freq, 18);
    return 0;
}

void play_click(bool on) {
    if (!g_sound) return;
    HANDLE h = CreateThread(nullptr, 0, &click_beep_thread,
                            reinterpret_cast<LPVOID>(static_cast<uintptr_t>(on ? 1350 : 920)), 0, nullptr);
    if (h) CloseHandle(h);
}

bool flare_init() {
    if (!cfg_int(L"flare", L"enabled", 1)) return false;
    g_vk = cfg_vk(L"flare", L"key", L"F");
    g_sound = cfg_int(L"flare", L"sound", 1) != 0;
    const int pct = cfg_int(L"flare", L"brightness", 100);
    g_brightness = pct < 10 ? 10 : (pct > 100 ? 100 : pct);
    g_on = false;   // the light is off when the game starts; the key switches it on
    publish_off();
    flare_mod.on = cfg_int(L"flare", L"default_on", 1) != 0;
    log("flashlight: chest-mounted PLS, key vk=0x%02X, sound=%d, brightness %d%%, default_on=%d, starts off",
        g_vk, (int)g_sound, g_brightness, (int)flare_mod.on);
    return true;
}

void flare_post() {
    const bool down = (GetAsyncKeyState(static_cast<int>(g_vk)) & 0x8000) != 0 && game_focused() && !town_editing() && !menu_is_open();
    const bool pressed = down && !g_was_down;
    g_was_down = down;
    __try {
        if (!flare_mod.on) {
            publish_off();
            return;
        }
        if (pressed) flare_press_key();
        flare_tick();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        flare_mod.on = false;
        publish_off();
        log("flashlight: access violation; switched off");
    }
}

}  // namespace

int flare_brightness() { return g_brightness; }

// The weapon wheel's dimmer (overlay thread): applies from the next tick on and is kept in trr.ini.
void flare_set_brightness(int percent) {
    percent = percent < 10 ? 10 : (percent > 100 ? 100 : percent);
    if (percent == g_brightness) return;
    g_brightness = percent;
    cfg_set_int(L"flare", L"brightness", percent);
    log("flashlight: brightness %d%%", percent);
}

// The key (F) or weapon wheel slot was activated: toggle the chest flashlight on or off.
void flare_press_key() {
    uint8_t* lara = tr1::lara_item();
    if (!lara || at<int16_t>(lara, tr1::ITEM_HITPOINTS) < 1) return;
    g_on = !g_on;
    play_click(g_on);
    log("flashlight: %s", g_on ? "ON" : "OFF");
}

// One game tick of the chest flashlight: update world beam state for rock.cpp and emit soft fill/bounce lights.
void flare_tick() {
    uint8_t* lara = tr1::lara_item();
    if (!lara || at<int16_t>(lara, tr1::ITEM_HITPOINTS) < 1) {
        publish_off();
        return;
    }
    float pos[3], dir[3];
    compute_chest_beam(lara, pos, dir);
    if (!flare_mod.on || !g_on) {
        publish_off(pos);
        return;
    }
    const int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
    // JOY torch
    const bool home = tr1::level() == 0;
    const bool town = home && cityphys::ready() && pos[2] > (city::kZ-24)*1024.f;
    const bool halogen = account::halogen;

    const float jump = g_smooth_ok
                           ? std::sqrt((pos[0] - g_spos[0]) * (pos[0] - g_spos[0]) +
                                       (pos[1] - g_spos[1]) * (pos[1] - g_spos[1]) +
                                       (pos[2] - g_spos[2]) * (pos[2] - g_spos[2]))
                           : 9999.0f;
    if (!g_smooth_ok || jump > 600.0f) {
        std::memcpy(g_spos, pos, sizeof pos);
        std::memcpy(g_sdir, dir, sizeof dir);
        g_smooth_ok = true;
    } else {
        for (int i = 0; i < 3; ++i) {
            g_spos[i] += (pos[i] - g_spos[i]) * 0.65f;
            g_sdir[i] += (dir[i] - g_sdir[i]) * 0.38f;
        }
        const float dl = std::sqrt(g_sdir[0] * g_sdir[0] + g_sdir[1] * g_sdir[1] + g_sdir[2] * g_sdir[2]);
        if (dl > 1e-4f) { g_sdir[0] /= dl; g_sdir[1] /= dl; g_sdir[2] /= dl; }
    }

    const float power = static_cast<float>(g_brightness) * 0.01f;
    // JOY torch
    float bulb[3];
    std::memcpy(bulb,g_spos,sizeof bulb);
    if (halogen) {
        const auto grip = torch::handle();
        if (grip.held && torch::carried==room && jump<600) {
            const auto feet = reinterpret_cast<const int32_t*>(lara+tr1::ITEM_POS_X);
            for (int i=0; i<3; ++i) bulb[i]=float(feet[i])+grip.hand[i]+g_sdir[i]*84;
        } else {
            for (int i=0; i<3; ++i) bulb[i]+=g_sdir[i]*65;
        }
        torch::mount(room,bulb,g_sdir);
    } else torch::carried = -1;
    if (town || (home && country::field().has(room))) {
        const auto b = torch::trace(bulb,g_sdir,power,halogen);
        torch::show(b);
        if (town) {
            publish_state(bulb,g_sdir,b.way[3],power);
            return;
        }
    } else torch::burning = false;
    const float range = probe_beam_hit(bulb,g_sdir,room,torch::reach(halogen));
    publish_state(bulb, g_sdir, range, power);

    // Gentle single-bounce indirect cave GI where the beam hits a nearby wall or floor (kept soft to avoid blowout)
    if (range < 2800.0f) {
        const float bd = range > 220.0f ? range - 120.0f : 100.0f;
        const float att = 1.0f / (1.0f + (range / 1700.0f) * (range / 1700.0f));
        push_light(static_cast<int>(std::lround(bulb[0] + g_sdir[0] * bd)),
                   static_cast<int>(std::lround(bulb[1] + g_sdir[1] * bd)),
                   static_cast<int>(std::lround(bulb[2] + g_sdir[2] * bd)),
                   11 << 8, static_cast<int>(std::lround(105.0f * att)),
                   static_cast<int>(std::lround(100.0f * att)), static_cast<int>(std::lround(92.0f * att)));
    }
}

bool flashlight_state(FlashlightState* out) {
    if (!out) return false;
    std::lock_guard<std::mutex> lk(g_state_mx);
    *out = g_state;
    return g_state.on && g_state.power > 0.001f;
}

bool flashlight_is_on() {
    std::lock_guard<std::mutex> lk(g_state_mx);
    return g_state.on && g_state.power > 0.001f;
}

Mod flare_mod = {"flare", "Flashlight (F: on / off)", flare_init, nullptr, flare_post, nullptr, false, false, BOTH_GAMES};

}  // namespace trmod
