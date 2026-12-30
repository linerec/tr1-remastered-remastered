// Offline test for hitfx.cpp (hits from the FireWeapon / GetSpheres hooks) and headshot.cpp (headshot damage, head
// knocked off, flying head) against a fake game image. Engine functions at their RVAs are "mov rax, imm64; jmp rax"
// stubs into fakes here; the hooks are captured from install_entry_hook and called directly.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <vector>

#include "../src/common.h"
#include "../src/game_tr1.h"

static int __fastcall orig_fire(int, uint8_t*, uint8_t*, int16_t*);
static int __fastcall orig_spheres(uint8_t*, int32_t*, int);

namespace trmod {
uint8_t* g_base = nullptr;
static bool g_quiet = false;
void log(const char* fmt, ...) {
    if (g_quiet) return;
    va_list a;
    va_start(a, fmt);
    printf("    log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
// Settings: the first part of the test runs the old-style setup (x10 damage, heads knocked off); g_defaults = true
// then re-reads everything with the shipped defaults.
static bool g_defaults = false;
int cfg_int(const wchar_t* sec, const wchar_t* key, int def) {
    if (!g_defaults && wcscmp(sec, L"headshot") == 0 && wcscmp(key, L"knock_off") == 0) return 1;
    return def;
}
void cfg_str(const wchar_t* sec, const wchar_t* key, const wchar_t* def, wchar_t* out, int n) {
    if (!g_defaults && wcscmp(sec, L"headshot") == 0 && wcscmp(key, L"damage") == 0) def = L"10";
    wcscpy_s(out, n, def);
}
static double g_kick = 0.0;
static int g_kicks = 0;
void camera_kick(double s) { g_kick = s; ++g_kicks; }
bool gunfire_air_wanted() { return false; }   // (the air is rock.cpp's; not in this test)
void gunfire_air(int, const float*, const float*, float) {}
static bool g_aim = false;
bool aim_ray(double o[3], double d[3]) {   // from her shoulder straight along +z at the head's height
    if (!g_aim) return false;
    o[0] = 0; o[1] = -600; o[2] = 0;
    d[0] = 0; d[1] = 0; d[2] = 1;
    return true;
}
using FireFn = int(__fastcall*)(int, uint8_t*, uint8_t*, int16_t*);
using SpheresFn = int(__fastcall*)(uint8_t*, int32_t*, int);
using PartFn = void(__fastcall*)(int16_t);
static FireFn g_fire_hook = nullptr;
static SpheresFn g_spheres_hook = nullptr;
static PartFn g_part_hook = nullptr;
static int g_orig_part_calls = 0;
static void __fastcall orig_part(int16_t) { ++g_orig_part_calls; }
// The game's bone-matrix fill for the remastered renderer: every float 1, joints untouched (set by the test).
using SkinFn = void(__fastcall*)(uint8_t*);
static SkinFn g_skin_hook = nullptr;
static int g_orig_skin_calls = 0;
static void __fastcall orig_skin(uint8_t*) {
    ++g_orig_skin_calls;
    float* out = reinterpret_cast<float*>(g_base + tr1::RVA_SKIN_MATRICES);
    for (int i = 0; i < tr1::SKIN_MAX_BONES * 12; ++i) out[i] = 1.0f;
}
bool install_entry_hook(uint8_t* fn, const uint8_t* expect, size_t, size_t stolen, void* hook, void** orig_out) {
    const uint32_t rva = static_cast<uint32_t>(fn - g_base);
    if (rva == tr1::RVA_FIRE_WEAPON && stolen == 6 && expect[0] == 0x40 && expect[5] == 0x54) {
        g_fire_hook = reinterpret_cast<FireFn>(hook); *orig_out = reinterpret_cast<void*>(&::orig_fire); return true;
    }
    if (rva == tr1::RVA_GET_SPHERES && stolen == 8 && expect[7] == 0x68) {
        g_spheres_hook = reinterpret_cast<SpheresFn>(hook); *orig_out = reinterpret_cast<void*>(&::orig_spheres); return true;
    }
    if (rva == tr1::RVA_BODY_PART_CONTROL && stolen == 5 && expect[4] == 0x10) {
        g_part_hook = reinterpret_cast<PartFn>(hook); *orig_out = reinterpret_cast<void*>(&orig_part); return true;
    }
    if (rva == tr1::RVA_SKIN_BONES && stolen == 7 && expect[0] == 0x4C && expect[6] == 0x10) {
        g_skin_hook = reinterpret_cast<SkinFn>(hook); *orig_out = reinterpret_cast<void*>(&orig_skin); return true;
    }
    return false;
}
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
template <class T> static void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }
template <class T> static T get(const uint8_t* p, size_t off) { T v; memcpy(&v, p + off, sizeof(T)); return v; }

static uint8_t* g_items = nullptr;
static uint8_t* g_fx = nullptr;
static uint8_t* item(int n) { return g_items + static_cast<size_t>(n) * tr1::ITEM_STRIDE; }
static uint8_t* fx(int n) { return g_fx + static_cast<size_t>(n) * tr1::FX_STRIDE; }

// --- the fake game ---
static int g_view_hit = -1;   // the mesh the gun's ray hits (view space), -1 = none
static int __fastcall orig_spheres(uint8_t* it, int32_t* out, int world) {
    for (int i = 0; i < 8; ++i) {
        int32_t* s = out + i * 4;
        if (world) {   // mesh i centred above the item's feet, 100 units apart
            s[0] = get<int32_t>(it, tr1::ITEM_POS_X);
            s[1] = get<int32_t>(it, tr1::ITEM_POS_Y) - 100 * i;
            s[2] = get<int32_t>(it, tr1::ITEM_POS_Z);
            s[3] = 80;
        } else if (i == g_view_hit) {
            s[0] = 0; s[1] = 0; s[2] = 1000; s[3] = 100;
        } else {
            s[0] = 500; s[1] = 500; s[2] = 900; s[3] = 50;
        }
    }
    return 8;
}
// FireWeapon: asks GetSpheres (through the hook, as the real one does), applies the gun's 2 damage on a hit.
static int __fastcall orig_fire(int, uint8_t* t, uint8_t*, int16_t*) {
    int32_t list[64][4];
    g_spheres_hook(t, &list[0][0], 0);
    if (g_view_hit < 0) return -1;
    put<int16_t>(t, tr1::ITEM_HITPOINTS, static_cast<int16_t>(get<int16_t>(t, tr1::ITEM_HITPOINTS) - 2));
    return 1;
}
static std::vector<uint32_t> g_explode_bits;
static int __fastcall fake_explode(int16_t idx, uint32_t bits, int16_t dmg) {
    g_explode_bits.push_back(bits);
    uint8_t* it = item(idx);
    for (int m = 1; m < 32; ++m) {
        if (!(bits >> m & 1) || !(get<uint32_t>(it, tr1::ITEM_MESH_BITS) >> m & 1)) continue;
        const int16_t f = get<int16_t>(g_base, tr1::RVA_FX_FREE);
        if (f >= 0) {
            put<int16_t>(g_base, tr1::RVA_FX_FREE, get<int16_t>(fx(f), tr1::FX_NEXT));
            put<int32_t>(fx(f), tr1::FX_X, get<int32_t>(it, tr1::ITEM_POS_X));
            put<int32_t>(fx(f), tr1::FX_Y, get<int32_t>(it, tr1::ITEM_POS_Y) - 650);
            put<int32_t>(fx(f), tr1::FX_Z, get<int32_t>(it, tr1::ITEM_POS_Z));
            put<int16_t>(fx(f), tr1::FX_ROOM, get<int16_t>(it, tr1::ITEM_ROOM));
            put<int16_t>(fx(f), tr1::FX_OBJECT, tr1::OBJ_BODY_PART);
            put<int16_t>(fx(f), tr1::FX_FRAME, static_cast<int16_t>(100 + m));
            put<int16_t>(fx(f), tr1::FX_SPEED, 50);
            put<int16_t>(fx(f), tr1::FX_FALL_SPEED, -50);
            put<int16_t>(fx(f), tr1::FX_COUNTER, dmg);
        }
        put<uint32_t>(it, tr1::ITEM_MESH_BITS, get<uint32_t>(it, tr1::ITEM_MESH_BITS) & ~(1u << m));
    }
    return 0;
}
static int g_blood = 0;
static int16_t __fastcall fake_blood(int, int, int, int16_t, int16_t, int16_t) { ++g_blood; return -1; }
static std::vector<int> g_killed_fx;
static void __fastcall fake_kill_fx(int16_t f) { g_killed_fx.push_back(f); }
static int g_new_room = 0;
static void __fastcall fake_new_room(int16_t, int16_t) { ++g_new_room; }
static uint8_t g_floor_dummy[16];
static void* __fastcall fake_get_floor(int, int, int, int16_t*) { return g_floor_dummy; }
static int __fastcall fake_get_height(void*, int x, int, int) { return x > 5000 ? tr1::NO_HEIGHT : 0; }
static int __fastcall fake_get_ceiling(void*, int, int, int) { return -4000; }
static void stub(uint32_t rva, void* fn) {
    uint8_t* p = g_base + rva;
    p[0] = 0x48; p[1] = 0xB8;
    memcpy(p + 2, &fn, 8);
    p[10] = 0xFF; p[11] = 0xE0;
}

static void setup_object(int16_t obj, int nmeshes, int bone_index) {
    uint8_t* o = g_base + tr1::RVA_OBJECTS + static_cast<size_t>(obj) * tr1::OBJECT_STRIDE;
    put<int16_t>(o, tr1::OBJECT_NMESHES, static_cast<int16_t>(nmeshes));
    put<int16_t>(o, tr1::OBJECT_MESH_INDEX, 100);
    put<int32_t>(o, tr1::OBJECT_BONE_INDEX, bone_index);
}
static void enemy(int n, int16_t obj, int16_t hp) {
    uint8_t* it = item(n);
    put<int16_t>(it, tr1::ITEM_OBJECT, obj);
    put<int16_t>(it, tr1::ITEM_HITPOINTS, hp);
    put<uint32_t>(it, tr1::ITEM_MESH_BITS, 0xFF);
    put<int32_t>(it, tr1::ITEM_POS_X, 0);
    put<int32_t>(it, tr1::ITEM_POS_Y, 0);
    put<int32_t>(it, tr1::ITEM_POS_Z, 3000);
    put<int16_t>(it, tr1::ITEM_ROOM, 1);
    int32_t m[12] = {16384, 0, 0, 0, 0, 16384, 0, -600 * 16384, 0, 0, 16384, 0};   // joint 6 (neck): 600 up
    memcpy(it + tr1::ITEM_JOINT_MATRICES + 6 * tr1::JOINT_STRIDE, m, sizeof(m));
}
static int16_t hp(int n) { return get<int16_t>(item(n), tr1::ITEM_HITPOINTS); }
static int shoot(int n, int view_hit) {
    Sleep(280);   // let the last marker (130 ms, 260 ms for a kill or a headshot) go out
    g_view_hit = view_hit;
    int16_t angles[2] = {0, 0};
    const int r = g_fire_hook(1, item(n), item(0), angles);
    hitfx_mod.post();
    return r;
}
// The kind of the shot just fired (1 hit, 2 kill, 3 headshot, 4 headshot kill; 0 = none), read back from the marker.
static int last_impact_kind() { return hit_marker(); }

int main() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x500000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    g_items = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ITEM_STRIDE * 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_fx = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::FX_STRIDE * 16, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    static int32_t bones[64];
    put<uint8_t*>(g_base, tr1::RVA_ITEMS_PTR, g_items);
    put<uint8_t*>(g_base, tr1::RVA_EFFECTS_PTR, g_fx);
    put<int32_t*>(g_base, tr1::RVA_BONES_PTR, bones);
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, item(0));
    put<int16_t>(g_base, tr1::RVA_FX_FREE, 3);
    for (int f = 0; f < 16; ++f) put<int16_t>(fx(f), tr1::FX_NEXT, static_cast<int16_t>(f < 15 ? f + 1 : -1));
    stub(tr1::RVA_EXPLODING_DEATH, reinterpret_cast<void*>(&fake_explode));
    stub(tr1::RVA_BLOOD_SPLAT, reinterpret_cast<void*>(&fake_blood));
    stub(tr1::RVA_KILL_EFFECT, reinterpret_cast<void*>(&fake_kill_fx));
    stub(tr1::RVA_EFFECT_ROOM, reinterpret_cast<void*>(&fake_new_room));
    stub(tr1::RVA_GET_FLOOR, reinterpret_cast<void*>(&fake_get_floor));
    stub(tr1::RVA_GET_HEIGHT, reinterpret_cast<void*>(&fake_get_height));
    stub(tr1::RVA_GET_CEILING, reinterpret_cast<void*>(&fake_get_ceiling));
    // Skeleton (8 meshes): 0 hips; 1-2 left leg (push hips); 3-4 right leg (pop, push); 5 torso (pop: on the hips);
    // 6 head on the torso, turned by the head angles (flag 8); 7 jaw on the head.
    const uint32_t flags[7] = {2, 0, 3, 0, 1, 2 | 8, 0};
    for (int i = 0; i < 7; ++i) bones[i * 4] = static_cast<int32_t>(flags[i]);
    // and one without any turned bone (a "wolf" here), from bones[32]
    for (int i = 0; i < 7; ++i) bones[32 + i * 4] = static_cast<int32_t>(flags[i] & 3);
    setup_object(27, 8, 0);   // Larson
    setup_object(33, 8, 0);   // Natla
    setup_object(6, 8, 0);    // Lara's double
    setup_object(7, 8, 32);   // "wolf": no head flag
    put<int32_t>(item(0), tr1::ITEM_POS_X, 0);
    put<int32_t>(item(0), tr1::ITEM_POS_Z, 0);

    printf("== hooks ==\n");
    check(hitfx_mod.init() && hitfx_mod.on, "hitfx init, on by default");
    check(headshot_mod.init() && headshot_mod.on, "headshot init, on by default");
    check(g_fire_hook && g_spheres_hook && g_part_hook, "FireWeapon, GetSpheres and body part hooks taken");

    printf("== hits ==\n");
    enemy(1, 27, 50);
    g_kicks = 0;
    check(shoot(1, 2) == 1 && hp(1) == 48, "body hit: the gun's damage only (50 -> 48)");
    check(g_kicks == 0 && hit_marker() == 1 && last_impact_kind() == 1, "hit: a marker (and no sound), the camera stays still");
    check(shoot(1, -1) == -1 && hp(1) == 48 && g_kicks == 0 && last_impact_kind() == 0, "miss: nothing");
    check(shoot(1, 6) == 1 && hp(1) == 28, "headshot by the bullet path: x10 (48 -> 46 - 18 = 28)");
    check(hit_marker() == 3 && last_impact_kind() == 3 && g_kicks == 0, "headshot (pistols): its own marker kind, no kick");
    g_aim = true;
    check(shoot(1, 2) == 1 && hp(1) == 8, "aim mode, crosshair on the head, bullet lower: still a headshot (28 -> 8)");
    g_aim = false;
    const int32_t kills0 = get<int32_t>(g_base, tr1::RVA_KILL_STAT);
    check(shoot(1, 7) == 1 && hp(1) == -12, "the jaw is part of the head: headshot (8 -> -12)");
    check(last_impact_kind() == 4 && get<int32_t>(g_base, tr1::RVA_KILL_STAT) == kills0 + 1, "headshot kill: kill stat +1");

    printf("== head knocked off ==\n");
    g_blood = 0;
    headshot_mod.pre();
    check(g_explode_bits.size() == 2 && g_explode_bits[0] == 0x40 && g_explode_bits[1] == 0x80,
          "a tick later: ExplodingDeath for the head and the jaw, one at a time");
    check(get<uint32_t>(item(1), tr1::ITEM_MESH_BITS) == 0x3F, "head and jaw gone from the body (mesh_bits 0xFF -> 0x3F)");
    const int16_t sp = get<int16_t>(fx(3), tr1::FX_SPEED), fs = get<int16_t>(fx(3), tr1::FX_FALL_SPEED);
    const int16_t yaw = get<int16_t>(fx(3), tr1::FX_ROT_Y);
    check(sp >= 16 && sp < 34 && fs <= -56 && fs > -78 && yaw > -0x0E01 && yaw < 0x0E01,
          "the head flies up and away from Lara (+z), not the game's random direction");
    check(get<int16_t>(fx(4), tr1::FX_OBJECT) == tr1::OBJ_BODY_PART && get<int16_t>(fx(3), tr1::FX_COUNTER) == 0,
          "both parts are body parts that do not hurt Lara");
    check(g_blood >= 14, "a burst of blood");
    const int b0 = g_blood;
    headshot_mod.pre();
    check(g_blood >= b0 + 2, "blood spurts from the neck on the next ticks");
    check(shoot(1, 6) == 1 && hp(1) == -14, "the headless body: no more headshots");

    printf("== remastered graphics: the lost head is not drawn on the body ==\n");
    check(g_skin_hook != nullptr, "bone-matrix fill hooked");
    {
        uint8_t* o = g_base + tr1::RVA_OBJECTS + 27 * tr1::OBJECT_STRIDE;
        float* out = reinterpret_cast<float*>(g_base + tr1::RVA_SKIN_MATRICES);
        float* joints = reinterpret_cast<float*>(g_base + tr1::RVA_SKIN_JOINTS);
        static int32_t map[10] = {0, 1, 2, 3, 4, 5, 6, 6, 7, 5};   // a skinned model: 10 bones on the 8 meshes
        put<int32_t>(o, tr1::OBJECT_SKIN_BONES, 10);
        put<int32_t*>(o, tr1::OBJECT_SKIN_MAP, map);
        joints[6 * 16 + 12] = 11.0f; joints[6 * 16 + 13] = 22.0f; joints[6 * 16 + 14] = 33.0f;   // neck joint
        joints[7 * 16 + 12] = 44.0f; joints[7 * 16 + 13] = 55.0f; joints[7 * 16 + 14] = 66.0f;   // jaw joint
        g_skin_hook(item(1));
        auto collapsed = [&](int k, float x, float y, float z) {
            const float* b = out + k * 12;
            return b[0] == 0 && b[1] == 0 && b[2] == 0 && b[4] == 0 && b[5] == 0 && b[6] == 0 && b[8] == 0 &&
                   b[9] == 0 && b[10] == 0 && b[3] == x && b[7] == y && b[11] == z;
        };
        auto untouched = [&](int k) {
            for (int i = 0; i < 12; ++i) if (out[k * 12 + i] != 1.0f) return false;
            return true;
        };
        bool body = true;
        for (int k : {0, 1, 2, 3, 4, 5, 9}) body = body && untouched(k);
        check(g_orig_skin_calls == 1, "the game's own fill runs first");
        check(collapsed(6, 11, 22, 33) && collapsed(7, 11, 22, 33) && collapsed(8, 44, 55, 66),
              "skinned: the head's bones (two on the head, one on the jaw) shrink to their joints");
        check(body, "skinned: the body's bones are left alone");
        enemy(2, 27, 10);   // all meshes
        g_skin_hook(item(2));
        bool whole = true;
        for (int k = 0; k < 10; ++k) whole = whole && untouched(k);
        check(whole, "a body with its head: nothing changed");
        put<int32_t>(o, tr1::OBJECT_SKIN_BONES, 0);   // a rigid model: one bone per mesh
        g_skin_hook(item(1));
        bool rigid = untouched(5) && untouched(0);
        for (int k : {6, 7}) rigid = rigid && collapsed(k, 1, 1, 1);
        check(rigid, "one bone per mesh: head and jaw lose their size, the rest stays");
        put<uint32_t>(item(2), tr1::ITEM_MESH_BITS, 0x7F);   // e.g. the game's own explosion took mesh 7 only
        put<int32_t>(o, tr1::OBJECT_SKIN_BONES, 10);
        g_skin_hook(item(2));
        check(untouched(6) && untouched(7) && collapsed(8, 44, 55, 66), "only the head meshes that are gone");
        put<int16_t>(item(2), tr1::ITEM_OBJECT, 7);   // the "wolf" without a head bone
        put<uint32_t>(item(2), tr1::ITEM_MESH_BITS, 0x3F);
        g_skin_hook(item(2));
        whole = true;
        for (int k = 0; k < 10; ++k) whole = whole && untouched(k);
        check(whole, "an object without a known head: nothing changed");
        put<int32_t>(o, tr1::OBJECT_SKIN_BONES, 0);
        put<int32_t*>(o, tr1::OBJECT_SKIN_MAP, nullptr);
    }

    printf("== the flying head ==\n");
    g_quiet = true;
    int peak = 0, ticks = 0;
    int16_t rx0 = get<int16_t>(fx(3), tr1::FX_ROT_X);
    bool spun = false;
    g_blood = 0;
    for (; ticks < 400; ++ticks) {
        g_part_hook(3);
        const int y = get<int32_t>(fx(3), tr1::FX_Y);
        if (y < peak) peak = y;
        if (get<int16_t>(fx(3), tr1::FX_ROT_X) != rx0) spun = true;
        if (get<int16_t>(fx(3), tr1::FX_SPEED) == 0 && get<int16_t>(fx(3), tr1::FX_FALL_SPEED) == 0) break;
    }
    g_quiet = false;
    printf("    rested after %d ticks; highest y %d; at z %d\n", ticks, peak, get<int32_t>(fx(3), tr1::FX_Z));
    check(peak < -850 && spun, "rises well above where it came off (y -650), tumbling");
    check(ticks < 200 && get<int32_t>(fx(3), tr1::FX_Y) == -64 && get<int32_t>(fx(3), tr1::FX_Z) > 3300,
          "bounces and comes to rest on the floor (y 0 - 64), further away");
    check(g_blood >= 10, "trails blood while flying");
    check(g_orig_part_calls == 0, "the game's own body-part control is not used for it");
    g_part_hook(6);
    check(g_orig_part_calls == 1, "other body parts: the game's control");
    // the jaw into a wall: comes back
    put<int32_t>(fx(4), tr1::FX_X, 4990);
    put<int32_t>(fx(4), tr1::FX_Y, -300);
    put<int16_t>(fx(4), tr1::FX_ROT_Y, 0x4000);
    put<int16_t>(fx(4), tr1::FX_SPEED, 30);
    g_part_hook(4);
    const int16_t jy = get<int16_t>(fx(4), tr1::FX_ROT_Y);
    check(get<int32_t>(fx(4), tr1::FX_X) == 4990 && (jy < -0x3000 || jy > 0x5000 || jy == 0) && get<int16_t>(fx(4), tr1::FX_SPEED) == 15,
          "a wall ahead: it bounces back (turned round, half speed)");
    g_quiet = true;
    for (int i = 0; i < 30 * 30 + 5; ++i) g_part_hook(3);
    g_quiet = false;
    check(g_killed_fx.size() == 1 && g_killed_fx[0] == 3, "lies there for [headshot] linger (30 s), then goes");
    const int before = g_orig_part_calls;
    g_part_hook(3);
    check(g_orig_part_calls == before + 1, "after that the slot is the game's again");

    printf("== who loses a head ==\n");
    g_explode_bits.clear();
    enemy(2, 33, 10);
    shoot(2, 6);
    headshot_mod.pre();
    check(hp(2) == -10 && g_explode_bits.empty(), "Natla: headshot damage, but her head stays (her death is a phase change)");
    enemy(3, 6, 1000);
    check(shoot(3, 6) == 1 && hp(3) == 998 && last_impact_kind() == 1, "Lara's double: no headshot (it would hurt Lara)");
    enemy(4, 7, 20);
    check(shoot(4, 6) == 1 && hp(4) == 18, "an enemy without a turned head bone: no headshot");
    enemy(5, 27, 10);
    shoot(5, 6);
    put<int16_t>(item(5), tr1::ITEM_HITPOINTS, 40);   // e.g. Pierre running off instead of dying
    headshot_mod.pre();
    check(g_explode_bits.empty() && get<uint32_t>(item(5), tr1::ITEM_MESH_BITS) == 0xFF, "not dead a tick later: head stays on");

    printf("== shotgun: a kill or a headshot kicks the view a little ==\n");
    put<int16_t>(tr1::lara_info(), tr1::INFO_GUN_TYPE, 4);
    g_kicks = 0;
    enemy(1, 27, 50);
    shoot(1, 2);
    check(g_kicks == 0, "ordinary hit with the shotgun: no kick");
    check(shoot(1, 6) == 1 && g_kicks == 1 && g_kick > 0.89 && g_kick < 1.01, "headshot with the shotgun: one small kick");
    put<int16_t>(tr1::lara_info(), tr1::INFO_GUN_TYPE, 1);

    printf("== the shipped defaults: x3, x1.5 for big enemies, a burst of the game's blood, heads stay on ==\n");
    g_defaults = true;
    check(headshot_mod.init() && headshot_mod.on, "headshot init with the defaults");
    g_explode_bits.clear();
    enemy(1, 27, 50);
    int blood0 = g_blood;
    check(shoot(1, 6) == 1 && hp(1) == 44, "headshot x3: 50 - 2 = 48, then 48 - 2 * 2 = 44");
    check(g_blood - blood0 == 5, "a burst of 5 blood splats on the head (the game's own DoBloodSplat)");
    enemy(6, 27, 200);
    shoot(6, 2);
    check(hp(6) == 198, "a big enemy (200 hit points): a body hit as usual");
    check(shoot(6, 6) == 1 && hp(6) == 195, "headshot x1.5 on it: 196 - 1 = 195 (not the x3 of a small one)");
    enemy(7, 27, 3);
    blood0 = g_blood;
    shoot(7, 6);
    const int burst = g_blood - blood0;   // before pre(): old neck fountains of the knock-off part would add to it
    headshot_mod.pre();
    check(hp(7) < 1 && burst == 8 && g_explode_bits.empty(),
          "a killing headshot: 8 splats, and the head stays on (knock_off is off by default)");

    printf("== switched off ==\n");
    headshot_mod.on = false;
    enemy(1, 27, 50);
    check(shoot(1, 6) == 1 && hp(1) == 48, "Headshots off: the gun's damage only");
    headshot_mod.on = true;
    hitfx_mod.on = false;
    g_kicks = 0;
    enemy(1, 27, 50);
    check(shoot(1, 6) == 1 && hp(1) == 44 && g_kicks == 0 && hit_marker() == 0, "Hit Feedback off: headshot damage still, no feedback");

    printf(g_fail ? "\nRESULT: FAIL (%d)\n" : "\nRESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}

#include "stubs_fight.h"
