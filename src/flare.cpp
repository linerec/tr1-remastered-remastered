// Flare: TR3's flare for TR1, as light only (TR1 has no flare model or flare animations). Menu toggle, off by default.
// Press the key ([flare] key, F) to light one in her left hand; press it again to throw it. A flare burns for 30 s.
//
// From tomb3.dll (docs/FLARE_RESEARCH.md):
//   DoFlareLight 0x6C600: the light's colour, radius and flicker by age (see flare_light below), 900 ticks.
//   DoFlareInHand 0x6C9D0: light at the left hand (mesh 13) + (11, -64, 41), age + 1 per tick, burn sound every tick.
//   CreateFlare 0x6CF60: thrown from the left hand + (-16, 32, 42) (her position if that point is in a wall). Speed is
//       her speed + 50 and fall is her fall - 50; dropped it is +10 and +50.
//   FlareControl 0x6D660: moves along its yaw, gravity 6 (under water both speeds ease toward 5), bounces
//       (DoProperDetection), light and sound every tick, gone once it is out (900) and lies still.
// In TR1 the light goes into the engine's own dynamic light list (RVA_DYN_LIGHTS, the one the flame effect uses), so
// the remastered graphics light the level with it. The bounce is a simple version of DoProperDetection: walls send it
// back at half speed, the floor takes a quarter of a fast fall back up and slows it down, the ceiling stops it.
#include <cmath>

#include "common.h"
#include "game_tr1.h"

namespace trmod {
namespace {

constexpr int kAge = 900;        // ticks a flare burns (30 s)
constexpr int kMaxThrown = 8;    // upper bound of [flare] max_thrown
constexpr double kPi = 3.14159265358979323846;

using JointPosFn = void(__fastcall*)(uint8_t* item, int32_t* vec, int joint);
using SoundFn = void(__fastcall*)(int sample, int32_t* pos, int flags);
using StopSoundFn = void(__fastcall*)(int sample);

struct Flare {
    bool used;
    int32_t pos[3];
    int16_t room;
    int16_t yaw;
    int speed;
    int fall;
    int age;
};

UINT g_vk = 'F';
bool g_was_down = false;
bool g_sound = true;
int g_max_thrown = 4;
bool g_hand = false;            // a flare burns in her left hand
int g_hand_age = 0;
Flare g_thrown[kMaxThrown] = {};
bool g_burning = false;         // something was lit last tick (the fire sound plays)
uint32_t g_seed = 0x2545F491u;  // own random numbers: the game's are left alone
int g_full_logged = 0;
volatile int g_brightness = 100; // [flare] brightness, %: scales the light's colour and part of its reach (the dimmer)

uint32_t next_rand() {
    g_seed = g_seed * 0x41C64E6Du + 0x3039u;
    return g_seed;
}

template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }

bool new_graphics() {
    uint8_t* iface = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    return iface && (iface[tr1::IFACE_FLAGS] & tr1::IFACE_NEW_GFX) != 0;
}

// One light in the engine's list for this tick. False when the list is full. The dimmer ([flare] brightness) scales
// the colour (TR3's values are bytes; negative ones wrap, as in TR3) and a third of the reach.
bool push_light(int x, int y, int z, int falloff, int r, int g, int b) {
    const int pct = g_brightness;
    if (pct < 100) {
        r = (r & 0xFF) * pct / 100;
        g = (g & 0xFF) * pct / 100;
        b = (b & 0xFF) * pct / 100;
        falloff = falloff * (200 + pct) / 300;
    }
    auto& count = at<int32_t>(g_base, tr1::RVA_DYN_COUNT);
    if (count < 0 || count >= tr1::DYN_MAX) {
        if (g_full_logged++ < 3) log("flare: the dynamic light list is full (%d); no light this tick", count);
        return false;
    }
    uint8_t* e = g_base + tr1::RVA_DYN_LIGHTS + static_cast<size_t>(count) * tr1::DYN_STRIDE;
    at<int32_t>(e, tr1::DYN_X) = x;
    at<int32_t>(e, tr1::DYN_Y) = y;
    at<int32_t>(e, tr1::DYN_Z) = z;
    at<uint16_t>(e, tr1::DYN_FALLOFF) = static_cast<uint16_t>(falloff);
    e[tr1::DYN_TYPE] = g_base[tr1::RVA_DYN_TYPE];
    e[tr1::DYN_ON] = 1;
    e[tr1::DYN_R] = static_cast<uint8_t>(r);
    e[tr1::DYN_G] = static_cast<uint8_t>(g);
    e[tr1::DYN_B] = static_cast<uint8_t>(b);
    ++count;
    return true;
}

// TR3's DoFlareLight. Age 0-3 ignites, 4-15 flares up, 16-809 burns (radius 16, red-orange), 810-875 sputters (1 tick in
// 4 dim and random), 876-899 dies down (radius 16 -> 4, flickering), 900 out. True when it shone this tick.
bool flare_light(const int32_t p[3], int age) {
    if (age >= kAge) return false;
    const uint32_t u13 = next_rand() >> 10;
    const uint32_t u5 = u13 & 0x7FFF;
    int x = p[0], y = p[1], z = p[2];
    if (new_graphics()) {
        y -= 128;
    } else {   // the classic graphics get a jitter of up to 120 on each axis
        x += static_cast<int>(u13 & 0xF) * 8;
        y += static_cast<int>((u5 >> 1) & 0x78);
        z += static_cast<int>((u5 >> 5) & 0x78);
    }
    const int b2 = static_cast<int>(u13 & 0xFF), b3 = static_cast<int>((u5 >> 8) & 0xFF);
    int r, g, b, radius;
    if (age < 4) {
        r = age * 16 - 0x60 + (b2 & 0x1F);
        g = static_cast<int>((u5 >> 4) & 0x1F) + (age + 4) * 8;
        b = (b3 & 0x1F) + age * 16;
        radius = static_cast<int>(u13 & 3) + (age + 1) * 4;
        if (radius > 16) radius -= static_cast<int>((u5 >> 12) & 3);
    } else if (age < 16) {
        r = age * 4 - 0x80 + (b2 & 0x3F);
        g = age * 4 + 0x40 + static_cast<int>((u5 >> 4) & 0x1F);
        b = age * 4 + 0x10 + (b3 & 0x1F);
        radius = age + 2 + static_cast<int>(u13 & 1);
    } else {
        if (age < 810) {
            g = static_cast<int>((u5 >> 4) & 0x1F) + 0x80;
        } else if (age > 875) {   // dying
            const uint32_t s1 = next_rand() >> 10, s2 = next_rand() >> 10, s3 = next_rand() >> 10;
            push_light(x, y, z, (16 - ((age - 876) >> 1)) << 8, static_cast<int>(s1 & 0x3F) - 0x40,
                       static_cast<int>(s2 & 0x3F) + 0x40, static_cast<int>(s3 & 0x1F));
            return (u13 & 1) != 0;
        } else if (u5 < 0x2001) {   // sputtering: a dim, random tick
            const uint32_t s1 = next_rand() >> 10, s2 = next_rand() >> 10, s3 = next_rand() >> 10, s4 = next_rand() >> 10;
            push_light(x, y, z, (static_cast<int>(s4 & 6) + 8) << 8, static_cast<int>(s1 & 0x3F) - 0x40,
                       static_cast<int>(s2 & 0x3F) + 0x40, static_cast<int>(s3 & 0x7F));
            return false;
        } else {
            g = static_cast<int>((u5 >> 4) & 0x1F) + 0x40;
        }
        r = (b2 & 0x3F) - 0x40;
        b = (b3 & 0x20) + static_cast<int>((u5 >> 5) & 0x20);
        radius = 16;
    }
    push_light(x, y, z, radius << 8, r, g, b);
    return true;
}

void play_fire(const int32_t p[3]) {
    if (!g_sound) return;
    int32_t pos[5] = {p[0], p[1], p[2], 0, 0};   // PHD_3DPOS: x y z, then the rotation the sound code ignores
    reinterpret_cast<SoundFn>(g_base + tr1::RVA_SOUND_EFFECT)(tr1::SFX_FIRE, pos, 0);
}

void stop_fire() {
    if (g_sound && g_burning) reinterpret_cast<StopSoundFn>(g_base + tr1::RVA_STOP_SOUND)(tr1::SFX_FIRE);
    g_burning = false;
}

void hand_pos(uint8_t* lara, int ox, int oy, int oz, int32_t out[3]) {
    out[0] = ox;
    out[1] = oy;
    out[2] = oz;
    reinterpret_cast<JointPosFn>(g_base + tr1::RVA_JOINT_ABS_POS)(lara, out, tr1::JOINT_HAND_L);
}

bool underwater(int16_t room) {
    uint8_t* rs = tr1::rooms();
    if (!rs || room < 0) return false;
    return (at<uint16_t>(rs + static_cast<size_t>(room) * tr1::ROOM_SIZE, tr1::ROOM_FLAGS) & 1) != 0;
}

// The engine's floor lookups write two globals the game's own collision relies on; put them back.
struct ProbeGuard {
    int32_t height_type;
    void* trigger_index;
    ProbeGuard()
        : height_type(at<int32_t>(g_base, tr1::RVA_HEIGHT_TYPE)), trigger_index(at<void*>(g_base, tr1::RVA_TRIGGER_INDEX)) {}
    ~ProbeGuard() {
        at<int32_t>(g_base, tr1::RVA_HEIGHT_TYPE) = height_type;
        at<void*>(g_base, tr1::RVA_TRIGGER_INDEX) = trigger_index;
    }
};

int floor_at(int x, int y, int z, int16_t* room, void** floor_out) {
    void* floor = reinterpret_cast<tr1::GetFloorFnT>(g_base + tr1::RVA_GET_FLOOR)(x, y, z, room);
    if (floor_out) *floor_out = floor;
    return floor ? reinterpret_cast<tr1::GetHeightFnT>(g_base + tr1::RVA_GET_HEIGHT)(floor, x, y, z) : tr1::NO_HEIGHT;
}

// One tick of a thrown flare (FlareControl's movement, with a simple bounce).
void move(Flare& f) {
    const ProbeGuard guard;
    const int ox = f.pos[0], oy = f.pos[1], oz = f.pos[2];
    const double a = f.yaw * (2.0 * kPi / 65536.0);
    int x = ox + static_cast<int>(std::lround(std::sin(a) * f.speed));
    int z = oz + static_cast<int>(std::lround(std::cos(a) * f.speed));
    if (underwater(f.room)) {
        f.fall += (5 - f.fall) / 2;
        f.speed += (5 - f.speed) / 2;
    } else {
        f.fall += 6;
        if (f.fall > 160) f.fall = 160;
    }
    int y = oy + f.fall;
    int16_t room = f.room;
    void* floor = nullptr;
    int h = floor_at(x, y, z, &room, &floor);
    if (h == tr1::NO_HEIGHT || h < oy - 128) {   // a wall or a step up ahead: back the way it came, at half speed
        x = ox;
        z = oz;
        f.yaw = static_cast<int16_t>(f.yaw + 0x8000);
        f.speed /= 2;
        room = f.room;
        h = floor_at(x, y, z, &room, &floor);
    }
    if (floor) {
        const int c = reinterpret_cast<tr1::GetHeightFnT>(g_base + tr1::RVA_GET_CEILING)(floor, x, y, z);
        if (c != tr1::NO_HEIGHT && y < c) {
            y = c;
            if (f.fall < 0) f.fall = 0;
        }
    }
    if (h != tr1::NO_HEIGHT && y >= h) {
        y = h;
        if (f.fall > 16) {   // bounce: a quarter of the fall back up
            f.fall = -(f.fall / 4);
            f.speed = f.speed * 3 / 4;
        } else {             // on the floor: it slides to a stop
            f.fall = 0;
            f.speed -= f.speed / 4 + 1;
            if (f.speed < 0) f.speed = 0;
        }
    }
    f.pos[0] = x;
    f.pos[1] = y;
    f.pos[2] = z;
    f.room = room;
}

void clear_all() {
    stop_fire();
    g_hand = false;
    for (Flare& f : g_thrown) f.used = false;
}

// The flare in her hand leaves it: thrown (key) or dropped (she died).
void release_hand(uint8_t* lara, bool thrown) {
    g_hand = false;
    if (g_max_thrown <= 0) return;
    Flare* slot = nullptr;
    for (int i = 0; i < g_max_thrown; ++i) {
        if (!g_thrown[i].used) { slot = &g_thrown[i]; break; }
        if (!slot || g_thrown[i].age > slot->age) slot = &g_thrown[i];   // all taken: the oldest makes way
    }
    Flare f = {};
    f.used = true;
    f.age = g_hand_age;
    f.room = at<int16_t>(lara, tr1::ITEM_ROOM);
    hand_pos(lara, -16, 32, 42, f.pos);
    {
        const ProbeGuard guard;
        int16_t room = f.room;
        const int h = floor_at(f.pos[0], f.pos[1], f.pos[2], &room, nullptr);
        if (h == tr1::NO_HEIGHT || h < f.pos[1]) {   // the hand is in a wall or below the floor: start from her
            f.pos[0] = at<int32_t>(lara, tr1::ITEM_POS_X);
            f.pos[2] = at<int32_t>(lara, tr1::ITEM_POS_Z);
            if (h != tr1::NO_HEIGHT && h < f.pos[1]) f.pos[1] = h;
        } else {
            f.room = room;
        }
    }
    f.yaw = at<int16_t>(lara, tr1::ITEM_ROT_Y);
    const int speed = at<int16_t>(lara, tr1::ITEM_SPEED), fall = at<int16_t>(lara, tr1::ITEM_FALL_SPEED);
    f.speed = speed + (thrown ? 50 : 10);
    f.fall = fall + (thrown ? -50 : 50);
    *slot = f;
    log("flare: %s at age %d (%d, %d, %d)", thrown ? "thrown" : "dropped", f.age, f.pos[0], f.pos[1], f.pos[2]);
}

bool flare_init() {
    if (!cfg_int(L"flare", L"enabled", 1)) return false;
    g_vk = cfg_vk(L"flare", L"key", L"F");
    g_sound = cfg_int(L"flare", L"sound", 1) != 0;
    g_max_thrown = cfg_int(L"flare", L"max_thrown", 4);
    if (g_max_thrown < 0) g_max_thrown = 0;
    if (g_max_thrown > kMaxThrown) g_max_thrown = kMaxThrown;
    g_seed ^= GetTickCount();
    clear_all();
    const int pct = cfg_int(L"flare", L"brightness", 100);
    g_brightness = pct < 10 ? 10 : (pct > 100 ? 100 : pct);
    flare_mod.on = cfg_int(L"flare", L"default_on", 0) != 0;
    log("flare: key vk=0x%02X, sound=%d, max_thrown=%d, brightness %d%%, default_on=%d; lights go to the dynamic light "
        "list +0x%X", g_vk, (int)g_sound, g_max_thrown, g_brightness, (int)flare_mod.on, tr1::RVA_DYN_LIGHTS);
    return true;
}

void flare_post() {
    const bool down = (GetAsyncKeyState(static_cast<int>(g_vk)) & 0x8000) != 0 && game_focused() && !menu_is_open();
    const bool pressed = down && !g_was_down;
    g_was_down = down;
    __try {
        if (!flare_mod.on) {   // switched off in the menu: every flare goes out
            clear_all();
            return;
        }
        if (pressed) flare_press_key();
        flare_tick();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        flare_mod.on = false;
        g_hand = false;
        for (Flare& f : g_thrown) f.used = false;
        log("flare: access violation; switched off");
    }
}

}  // namespace

int flare_brightness() { return g_brightness; }

// The weapon wheel's dimmer (overlay thread): applies from the next light on and is kept in trr.ini.
void flare_set_brightness(int percent) {
    percent = percent < 10 ? 10 : (percent > 100 ? 100 : percent);
    if (percent == g_brightness) return;
    g_brightness = percent;
    cfg_set_int(L"flare", L"brightness", percent);
    log("flare: brightness %d%%", percent);
}

// The key was pressed (game thread): light a flare in her hand, or throw the one she holds.
void flare_press_key() {
    uint8_t* lara = tr1::lara_item();
    if (!lara || at<int16_t>(lara, tr1::ITEM_HITPOINTS) < 1) return;
    if (!g_hand) {
        g_hand = true;
        g_hand_age = 0;
        log("flare: lit in her hand");
    } else {
        release_hand(lara, true);
    }
}

// One game tick of every flare: the one in her hand, then the thrown ones.
void flare_tick() {
    uint8_t* lara = tr1::lara_item();
    if (!lara) {   // between levels
        clear_all();
        return;
    }
    bool burning = false;
    if (g_hand) {
        if (at<int16_t>(lara, tr1::ITEM_HITPOINTS) < 1) {
            release_hand(lara, false);
        } else {
            int32_t p[3];
            hand_pos(lara, 11, -64, 41, p);
            flare_light(p, g_hand_age);
            play_fire(p);
            burning = true;
            if (++g_hand_age >= kAge) {
                g_hand = false;
                log("flare: the one in her hand burnt out");
            }
        }
    }
    for (int i = 0; i < kMaxThrown; ++i) {
        Flare& f = g_thrown[i];
        if (!f.used) continue;
        move(f);
        if (f.age < kAge) {
            ++f.age;
            flare_light(f.pos, f.age);
            play_fire(f.pos);
            burning = true;
        } else if (f.speed == 0 && f.fall == 0) {
            f.used = false;
        }
    }
    if (!burning) stop_fire();
    g_burning = burning;
}

Mod flare_mod = {"flare", "Flare (F: light / throw)", flare_init, nullptr, flare_post, nullptr, false, false};

}  // namespace trmod
