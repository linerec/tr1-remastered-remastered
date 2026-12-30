// The third engine in the middle of a live Home tick. No window, card or save files.
// Run with the original DLLs in place. TR123_GAME may name the installation root.
#include "stage_box.h"
#include "../src/game_tr3.h"
#include "../src/sha256.h"
#include "../src/stage_images.cpp"

#include "../src/keys.h"
#include "../src/own_things.h"
#include "../src/testctl.h"

namespace trmod {
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
namespace pause { bool busy() { return false; } }
void input_camera_hold(bool) {}
void wheel_camera_mouse(bool) {}
void menu_suppress_game_input() {}
bool menu_is_open() { return false; }
bool game_focused() { return true; }
double game_aspect() { return 16.0 / 9.0; }
bool aim_mode_now() { return both::on_land() && both::armed() && !both::in_vehicle(); }
void cfg_str(const wchar_t*, const wchar_t* key, const wchar_t* def, wchar_t* out, int n) {
    wcscpy_s(out, n, !wcscmp(key, L"blend_ms") ? L"0" : def);
}
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return VK_SHIFT; }
namespace keys { unsigned binding_vk(Key) { return VK_SHIFT; } }
bool sprint = false;
namespace testctl { DashKey dash_key() { return sprint ? DashKey::Left : DashKey::None; } }
bool editor_active() { return false; }
bool quest_camera(int*, int*, int*, int*, int*, int*) { return false; }
bool editor_camera(int*, int*, int*, int*, int*, int*) { return false; }
namespace film_home { bool camera(int*, int*, int*, int*, int*, int*) { return false; } }
namespace city {
bool rooms_camera(int*, int*, int*, int*, int*, int*) { return false; }
bool bus_camera(int*, int*, int*, int*, int*, int*) { return false; }
void eye(const double her[3], int&, int&, int&, int&, int&, int&) { (void)her; }
namespace playground { bool camera(int&, int&, int&, int&, int&, int&) { return false; } }
}
}

using namespace box;
namespace {
using namespace tr3;
struct Start { int index, room, x, y, z, yaw, rooms, items; };
// Object zero in each installed level, in script order. Check before control moves her.
constexpr Start starts[] = {
    {3, 4, 28160, -256, 28160, 0, 165, 142},
    {15, 18, 94720, -384, 26112, -16384, 224, 229},
    {0, 1, 84480, -256, 58880, 0, 177, 117},
    {24, 20, 3584, -15360, 47616, 16384, 25, 33},
    {13, 7, 18944, 2304, 13824, 0, 198, 178},
    {145, 90, 11776, -5376, 74240, -24576, 98, 148},
    {48, 50, 73216, -25984, 55808, -32768, 146, 135},
    {0, 0, 46592, -9344, 60928, -32768, 30, 65},
    {49, 52, 41472, -21504, 41472, 16384, 190, 217},
    {241, 157, 71168, -12160, 98816, -16384, 163, 248},
    {36, 36, 81408, -17920, 39424, -16384, 210, 212},
    {7, 4, 51712, 0, 50688, -16384, 20, 44},
    {0, 0, 23040, -2176, 4608, 0, 181, 154},
    {3, 2, 16896, 0, 24064, 16384, 186, 246},
    {54, 31, 64000, 3072, 52736, 0, 156, 242},
    {1, 12, 32256, -3712, 4608, 0, 204, 152},
    {36, 40, 59904, 1024, 25088, 16384, 199, 186},
    {5, 9, 98816, 0, 69120, -16384, 233, 202},
    {20, 5, 61952, -512, 62976, -16384, 44, 51},
};
uint8_t* third = nullptr;
int wanted = 0, pictures = 0, loops = 0, polls = 0, moved = 0;
bool forward = false, playing = false;
enum Plan { Finish, BackHome, Resume, Out, Restart, Route, Mods };
int draw_time = 0, distance = 0;
int forbidden = 0;
int muted = 0, stopped = 0, volume = -1;
void mute(int n) { if (n == -1) ++muted; }
void silence() { ++stopped; }
void loudness(int n) { volume = n; }
void wrong_game() { ++forbidden; }
std::vector<int> route;
int die = 0, stop = 0;
Plan plan = Finish;
images::Visit kept;
int health = 0, kits = 0, keys = 0, timer = 0;
bool asked = false, denied = false;
template<class T> T& var(uint32_t rva) { return at<T>(third, rva); }
template<class F> F call(uint32_t rva) { return reinterpret_cast<F>(third + rva); }
int count(int object) { return call<int(*)(int)>(RVA_INV_REQUEST)(object); }
uint8_t* player() { return var<uint8_t*>(RVA_LARA_ITEM_PTR); }
int16_t field(uint32_t off) { return at<int16_t>(player(), off); }
int& pos(uint32_t off) { return at<int>(player(), off); }

LONG WINAPI fault(EXCEPTION_POINTERS* e) {
    auto* r = e->ExceptionRecord;
    const uintptr_t base = reinterpret_cast<uintptr_t>(third);
    const uintptr_t ip = reinterpret_cast<uintptr_t>(r->ExceptionAddress) - base;
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && ip < 0x142000) {
        say("third +%llX access %llX level %d loop %d picture %d\n", ip, r->ExceptionInformation[1], wanted, loops, pictures);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
uint32_t __fastcall poll3(void* block, int demo) {
    const auto original = i_poll(block, demo);
    if (block != third + RVA_INPUT_AXES || !playing || g_page) return original;
    ++polls;
    if (plan == Mods) {
        if (polls >= 20 && polls <= 60) at<int16_t>(block, 4) = 0x4000;
        if (polls == 70) return 0x20;
        if (polls >= 120 && polls <= 150) return AHEAD;
        return 0;
    }
    if (plan == Route) {
        if (wanted == die && polls > 70) return ACTION;
        if (wanted == stop && polls > 60 && g_prompt == L"Back home") return ACTION;
    }
    if (plan == Restart && loops == 1 && polls > 70) return ACTION;
    if (plan == Out && polls == 16) return 0x100;
    if ((plan == BackHome || plan == Restart) && polls > 20 && !g_prompt.empty()) {
        asked = g_prompt == kept.home_words;
        if (asked) return ACTION;
    }
    return forward ? AHEAD : 0;
}
using Loop = int(__fastcall*)(int);
Loop loop = nullptr;
int __fastcall enter(int demo) {
    ++loops;
    if (plan == Route) {
        wanted = var<int>(RVA_LEVEL_NUMBER);
        g_page = polls = pictures = 0;
        route.push_back(wanted);
    }
    check(other_game() && i_game() == 2 && var<void*>(RVA_IFACE_PTR) == g_iface &&
          (wanted > 4 || (var<int>(RVA_MUSIC) == (wanted == 4 ? 30 : 34) && var<int>(RVA_RAIN) == (wanted == 1 || wanted == 3))),
          "third title and script ran, music %d rain %d", var<int>(RVA_MUSIC), var<int>(RVA_RAIN));
    health = field(ITEM_HITPOINTS);
    kits = count(O_MEDI);
    keys = count(O_KEY1 + 3);
    timer = var<int>(RVA_LEVEL_TIMER);
    const Start& s = starts[wanted - 1];
    if (!player()) { check(false, "no Lara in level %d", wanted); ExitProcess(2); }
    auto* const anim = var<uint8_t*>(RVA_ANIMS_PTR);
    auto* const object = third + RVA_OBJECTS + OBJ_BODY_PART * OBJECT_STRIDE;
    check(anim && at<int16_t>(anim, 46 * tr1::ANIM_STRIDE + tr1::ANIM_NEXT_ANIM) == ANIM_TURN_GRAB_SPIN &&
          at<uint8_t*>(object, tr1::OBJECT_CONTROL) == third + RVA_BODY_PART_CONTROL,
          "animation 46 leads to 313 and the body part has its measured controller");
    check(player() && player() == var<uint8_t*>(RVA_ITEMS_PTR) + s.index * ITEM_STRIDE &&
          field(ITEM_OBJECT) == 0 && field(ITEM_ROOM) == s.room && pos(ITEM_POS_X) == s.x &&
          pos(ITEM_POS_Y) == s.y && pos(ITEM_POS_Z) == s.z && field(ITEM_ROT_Y) == s.yaw,
          "level %d starts on item %d, room %d, at %d %d %d yaw %d", wanted, s.index,
          field(ITEM_ROOM), pos(ITEM_POS_X), pos(ITEM_POS_Y), pos(ITEM_POS_Z), field(ITEM_ROT_Y));
    check(!demo && var<int>(RVA_LEVEL_NUMBER) == wanted && var<int16_t>(RVA_ROOM_COUNT) == s.rooms &&
          var<int>(RVA_ITEM_COUNT) == s.items && at<void*>(player(), ITEM_CREATURE) == third + RVA_LARA_INFO &&
          var<int16_t>(RVA_LARA_INFO + INFO_VEHICLE) == -1 && var<int16_t>(RVA_LARA_INFO + INFO_SPRINT) == SPRINT_MAX &&
          var<int16_t>(RVA_LARA_INFO + INFO_EXPOSURE) == EXPOSURE_MAX,
          "%d rooms, %d items, sprint %d exposure %d", var<int16_t>(RVA_ROOM_COUNT), var<int>(RVA_ITEM_COUNT),
          var<int16_t>(RVA_LARA_INFO + INFO_SPRINT), var<int16_t>(RVA_LARA_INFO + INFO_EXPOSURE));
    if (plan == Route) {
        if (wanted >= 2 && wanted <= 4)
            check(kits == 2 && count(O_SHOTGUN) && var<int>(RVA_LARA_INFO + INFO_SHOTGUN_AMMO) == 12 &&
                  count(O_ROCKET) == 1 && count(O_FLARE) == 10, "one shared and one local kit at %d", wanted);
        if (wanted == 9 || wanted == 13)
            check(kits == 2 && count(O_SHOTGUN) && var<int>(RVA_LARA_INFO + INFO_SHOTGUN_AMMO) == 12 &&
                  !count(O_ROCKET) && !count(O_FLARE), "only the shared supplies leave India");
        if (wanted == 14)
            check(!count(O_SHOTGUN) && var<uint16_t>(RVA_BLOCK + 0x8C4) == 13, "Compound holds the shotgun and its twelve rounds");
        if (wanted == 1) for (int o : {O_MEDI, O_SHOTGUN, O_ROCKET, O_FLARES}) call<int(*)(int)>(RVA_INV_ADD_ITEM)(o);
    }
    playing = true;
    const int result = loop(demo);
    playing = false;
    return result;
}
void features() {
    const int x = pos(ITEM_POS_X), y = pos(ITEM_POS_Y) - 500, z = pos(ITEM_POS_Z);
    if (pictures == 5) {
        check(eng::active_three() && both::level() == 401 && both::lara_item() == player() && both::lara_info() == third + RVA_LARA_INFO &&
              !both::RVA_OBJECTS.at() && !(both::RVA_OBJECTS + 8).at() && both::O_DOOR1 == -1, "no first game fallback");
        auto look = call<void(*)(int, int, int, int, int, int, int)>(RVA_LOOKAT);
        const auto eye_z = [] { return var<int>(0x3638C8); };
        var<int>(RVA_CAMERA_FIXED) = 0;
        var<int>(RVA_CAMERA_TYPE) = 0;
        look(x, y, z - 1500, x, y, z, 0);
        check(camera_render_eye() && camera_render_eye()[2] == eye_z() && eye_z() > z - 1500 && eye_z() < z, "native LookAt receives the closer eye");
        other_game() = false;
        look(x, y, z - 1500, x, y, z, 0);
        check(!eng::active_three() && eye_z() == z - 1500 && !both::lara_item(), "direct play unchanged after travel");
        eng::state().direct = true;
        look(x, y, z - 1500, x, y, z, 0);
        check(eng::active_three() && eye_z() > z - 1500, "direct play opt-in");
        eng::state().direct = false;
        other_game() = true;
        god_mod.on = air_mod.on = featherfall_mod.on = true;
        at<int16_t>(player(), ITEM_HITPOINTS) = 100;
        var<int16_t>(RVA_LARA_INFO + INFO_AIR) = 100;
    }
    if (pictures == 6) {
        check(field(ITEM_HITPOINTS) == 1000 && var<int16_t>(RVA_LARA_INFO + INFO_AIR) >= 1800, "god and air on the native tick");
        at<int16_t>(player(), ITEM_HITPOINTS) = 0;
    }
    if (pictures == 7) {
        check(field(ITEM_HITPOINTS) == 1000 && field(ITEM_STATE) == 2, "revived on foot");
        auto& flags = at<uint16_t>(player(), ITEM_FLAGS);
        const auto saved = flags;
        auto& speed = at<int16_t>(player(), ITEM_FALL_SPEED);
        flags |= tr1::ITEM_AIRBORNE;
        speed = 120;
        featherfall_mod.pre();
        check(speed == 112, "feather fall eases the native speed");
        flags = saved;
        speed = 0;
        god_mod.on = air_mod.on = featherfall_mod.on = false;
        // The spare bottle halves what the engine takes under water, here as at home.
        auto& air = var<int16_t>(RVA_LARA_INFO + INFO_AIR);
        auto& water = var<int16_t>(RVA_LARA_INFO + INFO_WATER_STATUS);
        const auto air_was = air, water_was = water;
        int left[3];
        for (int i = 0; i < 3; ++i) {
            account::bottle = i > 0;
            water = i < 2;
            air = 1000;
            for (int n = 0; n < 10; ++n) eng::tick_control([](uintptr_t) { --var<int16_t>(RVA_LARA_INFO + INFO_AIR); }, 0);
            left[i] = air;
        }
        check(left[0] == 990 && left[1] == 995 && left[2] == 990, "the spare bottle under water, and only there");
        account::bottle = false;
        air = air_was;
        water = water_was;
    }
    if (pictures == 55)
        check(var<int16_t>(RVA_MOVE_REF_YAW) == 0x4000 && both::RVA_MOVE_REF_YAW.at() == third + RVA_INPUT_AXES + 4,
              "poll supplied a quarter turn");
    if (pictures == 55)
        say("yaw %d at %d pos %d %d eye %d %d\n", var<int16_t>(RVA_MOVE_REF_YAW), pictures, x, z, var<int>(RVA_CAMERA_POS_X), var<int>(RVA_CAMERA_POS_X + 8));
    if (pictures >= 70 && !draw_time && var<int16_t>(RVA_LARA_INFO + INFO_GUN_STATUS) == 4) draw_time = pictures - 69;
    if (pictures == 105) {
        var<int>(RVA_CAMERA_TYPE) = var<int>(RVA_CAMERA_FIXED) = 0;
        const auto height = var<int>(RVA_HEIGHT_TYPE);
        const auto trigger = var<void*>(RVA_TRIGGER_INDEX);
        call<void(*)(int, int, int, int, int, int, int)>(RVA_LOOKAT)(x, y, z - 1500, x, y, z, 0);
        double origin[3], dir[3];
        check(aim_ray(origin, dir) && dir[2] > 0.99 && height == var<int>(RVA_HEIGHT_TYPE) &&
              trigger == var<void*>(RVA_TRIGGER_INDEX), "armed camera probes leave the floor and trigger alone");
    }
    if (pictures == 150) {
        distance = std::abs(x - starts[0].x) + std::abs(z - starts[0].z);
        say("mods sprint %d draw %d distance %d\n", sprint, draw_time, distance);
        var<int>(RVA_COMPLETE) = 1;
    }
}
int __fastcall draw() {
    ++pictures;
    if (plan == Mods) features();
    const int ticks = var<int>(RVA_LEVEL_TIMER);
    if (plan == Route && wanted == die && pictures == 5) at<int16_t>(player(), ITEM_HITPOINTS) = 0;
    if (plan == Route && pictures == 180) {
        check(g_prompt == L"Back home", "way home in level %d", wanted);
        const auto& f = *images::three::start(wanted);
        check(f.room == field(ITEM_ROOM) && f.state == field(ITEM_STATE) && f.x == pos(ITEM_POS_X) &&
              f.y == pos(ITEM_POS_Y) && f.z == pos(ITEM_POS_Z), "landing %d after 180 pictures", wanted);
        var<int>(RVA_COMPLETE) = 1;
        return 1;
    }
    static int x, z;
    if (pictures == 1) x = pos(ITEM_POS_X), z = pos(ITEM_POS_Z);
    if (plan == BackHome && pictures == 8) {
        at<int16_t>(player(), ITEM_HITPOINTS) = 652;
        call<int(*)(int)>(RVA_INV_ADD_ITEM)(O_KEY1 + 3);  // Jungle has the fourth key.
    }
    if (plan == Resume && pictures == 10) {
        check(at<void*(*)(int)>(g_iface, 0xE0)(3) != g_slot.data(), "passport reads an empty slot");
        const auto before = g_slot;
        const auto saved = call<int64_t(*)(int)>(RVA_WRITE_SLOT)(3);
        denied = !saved && g_slot == before;
    }
    if (plan == Resume && pictures == 14) {
        denied = denied && g_prompt == kept.save_words;
        check(stages::test("save") && stages::test("slot 3") && !stages::test("end"), "test channel cannot save or end the parked stage");
    }
    if (plan == Restart && loops == 1 && pictures == 5) at<int16_t>(player(), ITEM_HITPOINTS) = 0;
    if (ticks >= 300) {
        moved = std::abs(pos(ITEM_POS_X) - x) + std::abs(pos(ITEM_POS_Z) - z);
        say("level %d ticks %d polls %d moved %d hp %d state %d at %d %d %d\n", wanted, ticks, polls, moved,
            field(ITEM_HITPOINTS), field(ITEM_STATE), pos(ITEM_POS_X), pos(ITEM_POS_Y), pos(ITEM_POS_Z));
        if (plan == Finish && forward) {
            var<uint32_t>(RVA_KILL_STAT) = 7;
            var<uint16_t>(RVA_SECRET_STAT) = 5;
        }
        var<int>(RVA_COMPLETE) = 1;
    }
    if (pictures > 500) { check(false, "timer stopped at %d", ticks); ExitProcess(2); }
    return 1;
}
int __fastcall menu(int why) {
    if (plan == Route && wanted == die && why == 5) {
        die = 0;
        var<int>(RVA_PAGE) = 1;
        var<int>(RVA_RING) = 5;
        return wanted;
    }
    if (plan == Out || (plan == Restart && why == 5)) {
        var<int>(RVA_PAGE) = plan == Out ? 2 : 1;
        var<int>(RVA_RING) = 5;
        return plan == Out ? 0x500 : 1;
    }
    check(false, "unexpected passport %d at picture %d hp %d", why, pictures, field(ITEM_HITPOINTS));
    ExitProcess(2);
}
void replace(uint32_t rva, void* hook) {
    uint8_t* const one = g_base;
    g_base = third;
    jump_to(rva, hook);
    g_base = one;
}
void* hook_entry(uint32_t rva, void* hook) {
    void* orig = nullptr;
    for (auto e : k_entries) if (rva == e.rva && install_entry_hook(third + rva, third + rva, 16, e.steal, hook, &orig)) return orig;
    check(false, "hook +%X", rva);
    ExitProcess(2);
}

int pages = 0, scenes = 0;
int __fastcall scene() { ++scenes; return 4; }
void __fastcall page(uint32_t, int) { ++pages; g_page = 1; }
void visit() {
    images::Visit fresh;
    images::Visit& v = plan == Finish ? fresh : kept;
    v.level = wanted;
    pages = scenes = 0;
    const bool ok = images::visit_three(v);
    g_page = 0;
    if (plan != Finish) {
        say("visit %d end %d health %d kits %d keys %d start tick %d kit out %d bytes %zu\n",
            plan, v.end, health, kits, keys, timer, v.kit[8], v.block.size());
        if (plan == Out) check(ok && v.end == images::Visit::Out && v.block.empty(), "passport exits without a snapshot");
        if (plan == BackHome) check(ok && asked && v.end == images::Visit::Back && v.block.size() == BLOCK_SIZE &&
            kits == 3 && v.kit[8] == 3 && v.health == 652, "back with the kit and snapshot");
        if (plan == Resume) check(ok && v.end == images::Visit::Finished && timer >= 20 && kits == 2 &&
            health == 523 && keys == 1 && denied && v.block.empty(), "resume with a local key, updated health and kit, save refused %d", denied);
        if (plan == Restart) check(ok && loops == 2 && v.end == images::Visit::Back, "death restarts before coming home");
        return;
    }
    check(ok && v.end == images::Visit::Finished && v.ticks == 300 && (!forward || (v.kills == 7 && v.secrets == 5)) && pages && (wanted > 2 || scenes),
          "level %d finished, ticks %u kills %u secrets %X scenes %d pages %d", wanted, v.ticks, v.kills, v.secrets, scenes, pages);
}
void inside(bool before) {
    if (!before || !wanted) return;
    check(level() == 0 && her() && images::ready(), "Home is live");
    const auto same = [](uint8_t* ptr, size_t size) { return std::vector<uint8_t>(ptr, ptr + size); };
    const auto data = same(g_base + images::DATA_LO, images::DATA_HI - images::DATA_LO);
    // Compare every committed piece of the first pool, including other resident slots.
    struct Piece { uint8_t* p; std::vector<uint8_t> bytes; };
    std::vector<Piece> pieces;
    size_t total = 0;
    for (auto* p = images::g_pool; p < images::g_pool + images::POOL_SIZE; ) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(p, &m, sizeof m) || !m.RegionSize) { check(false, "query first pool"); ExitProcess(2); }
        if (m.State == MEM_COMMIT) {
            pieces.push_back({p, same(p, m.RegionSize)});
            total += m.RegionSize;
        }
        p += m.RegionSize;
    }
    for (auto* p : {g_scratch, g_sounds, static_cast<uint8_t*>(i_enemies(0))}) {
        const size_t n = p == g_scratch || p == g_sounds ? 0x4000000 : 0x1100000;
        pieces.push_back({p, same(p, n)});
        total += n;
    }
    const auto shared = same(g_iface, sizeof g_iface);
    pictures = loops = polls = moved = 0;
    muted = stopped = 0;
    volume = -1;
    uint32_t tex[images::CLASSES];
    memcpy(tex, images::names(), sizeof tex);
    const auto depth = images::slices();

    visit();
    if (plan == Finish) check(loops == 1 && polls == 300 && (!forward || moved > 128),
          "run returned, loop %d polls %d movement %d", loops, polls, moved);
    const int loud = at<int16_t>(g_iface, 0x85E);
    check(!images::save_refused() && g_prompt.empty() && muted >= 2 && stopped >= 2 && volume == (loud ? loud * 25 + 5 : 0) &&
          depth == images::slices() && !memcmp(tex, images::names(), sizeof tex), "sound, names, depth and prompt returned to Home");
    bool unchanged = true;
    for (const auto& piece : pieces) {
        if (memcmp(piece.p, piece.bytes.data(), piece.bytes.size())) {
            unchanged = false;
            say("changed first game memory (%zu bytes, scratch %d, sounds %d)\n", piece.bytes.size(), piece.p == g_scratch, piece.p == g_sounds);
        }
    }
    check(unchanged && !memcmp(data.data(), g_base + images::DATA_LO, data.size()) &&
          !memcmp(shared.data(), g_iface, shared.size()) && i_game() == 0 && !at<int>(g_exe, 0x41F1C4),
          "Home data, pool, buffers and interface unchanged (%zu bytes)", data.size() + total + shared.size());
    wanted = 0;
}
bool known(const std::wstring& path, const uint8_t* expect) {
    uint8_t sum[32];
    return sha256_file(path.c_str(), sum) && !memcmp(sum, expect, sizeof sum);
}
}  // namespace

int wmain() {
    wchar_t path[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"TR123_GAME", path, MAX_PATH);
    const std::wstring root = n && n < MAX_PATH ? path : L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Tomb Raider I-III Remastered";
    const std::wstring one = root + L"\\1\\tomb1_orig.dll", three = root + L"\\3\\tomb3.dll";
    if (!n && (GetFileAttributesW(one.c_str()) == INVALID_FILE_ATTRIBUTES || GetFileAttributesW(three.c_str()) == INVALID_FILE_ATTRIBUTES)) {
        say("SKIP stage_three_test needs an installation with the original engines\n");
        return 0;
    }
    if (!known(one, tr1::EXPECTED_DLL_SHA256) || !known(three, tr3::EXPECTED_DLL_SHA256)) {
        say("Original engines missing or unknown\n");
        return 2;
    }
    if (!box::open(one.c_str(), (root + L"\\1").c_str()) || !install_stages()) return 2;
    const auto& gate = regions::k_regions[regions::find("india")];
    const auto data_root = root + L"\\3";
    check(images::visitor(3)->check(gate, true) == trek::Missing &&
          images::test_files(one.c_str(), data_root.c_str(), gate) == trek::Different &&
          images::test_files(three.c_str(), L"missing", gate) == trek::Missing &&
          images::test_files(three.c_str(), data_root.c_str(), gate) == trek::Ready, "missing engine, wrong hash and missing files refused before hooking");
    third = reinterpret_cast<uint8_t*>(LoadLibraryW(three.c_str()));
    if (!third || !GetProcAddress(reinterpret_cast<HMODULE>(third), "run")) return 2;
    AddVectoredExceptionHandler(1, &fault);
    replace(RVA_DRAW_PHASE, reinterpret_cast<void*>(&draw));
    replace(0xE1620, reinterpret_cast<void*>(&i_nothing));
    replace(0x4CBF0, reinterpret_cast<void*>(&menu));
    loop = reinterpret_cast<Loop>(hook_entry(RVA_LOOP, reinterpret_cast<void*>(&enter)));
    replace(0x13AD0, reinterpret_cast<void*>(&scene));
    replace(0xF0870, reinterpret_cast<void*>(&page));
    for (uint32_t r : {0xF0670, 0x50C80, 0x10EA00, 0xE1B90, 0x10B250}) replace(r, reinterpret_cast<void*>(&i_nothing));
    at<void*>(g_iface, tr1::IFACE_POLL) = reinterpret_cast<void*>(&poll3);
    if (!start(0)) return 2;
    run(10);
    testctl::background_window() = true;
    Mod untested = {"untested", nullptr, nullptr, wrong_game, wrong_game, nullptr, true, true, BOTH_GAMES};
    Mod* mods[] = {&untested, &camera_mod, &air_mod, &god_mod, &featherfall_mod, &weapon_mod, &dash_mod};
    for (auto* m : mods) m->available = !m->init || m->init();
    eng::start(mods, int(std::size(mods)));
    check(!eng::state().direct && !eng::state().third, "no direct TR3 hooks by default");
    if (!images::three_there()) return 2;
    check(eng::look_three().done && eng::await_three(&at<int>(g_exe, eng::EXE_GAME)), "same verified engine through the direct loader");
    int scripts = 0;
    for (int i = 0; i < LEVEL_COUNT; ++i) scripts += images::three::Script{}.read(i);
    check(scripts == LEVEL_COUNT, "%d complete scripts", scripts);
    images::Visit bad;
    bad.block.resize(BLOCK_SIZE - 1);
    check(!images::visit_three(bad) && bad.end == images::Visit::NotThere, "short snapshot refused");
    bad.block.push_back(0);
    at<int16_t>(bad.block.data(), BLOCK_LEVEL) = 2;
    check(!images::visit_three(bad) && bad.end == images::Visit::NotThere, "wrong level refused");
    at<void(*)(int)>(g_iface, 0x268) = &mute;
    at<void(*)()>(g_iface, 0x2A8) = &silence;
    at<void(*)(int)>(g_iface, 0x2B0) = &loudness;
    at<int16_t>(g_iface, 0x85E) = 4;
    g_look_on = &inside;
    for (int i = 1; i <= 4; ++i) {
        forward = false;
        wanted = i;
        run(1);
        const int idle = moved;
        forward = true;
        wanted = i;
        run(1);
        check(moved > idle + 128, "level %d displacement with and without forward %d / %d", i, moved, idle);
        check(!wanted && g_running && level() == 0 && her(), "Home tick resumes after %d", i);
    }
    forward = false;
    kept.home_words = L"Back home";
    kept.save_words = L"No saving here";
    kept.kit[8] = 2;
    kept.kit[0x2C] = 3;
    for (Plan p : {Out, BackHome, Resume, Restart}) {
        plan = p;
        wanted = 1;
        if (p == Resume) kept.kit[8] = 2, kept.health = 523;
        run(1);
    }
    plan = Mods;
    int slow = 0, walk = 0;
    for (bool fast : {false, true}) {
        sprint = weapon_mod.on = fast;
        wanted = 1;
        kept.block.clear();
        kept.kit[0x2C] = 3;
        kept.kit[0xC] = 1;
        draw_time = distance = 0;
        run(1);
        if (!fast) slow = draw_time, walk = distance;
    }
    check(!forbidden && slow > draw_time && draw_time > 0 && distance > walk && walk > 0, "draw and dash, no untested ticks");
    sprint = false;
    g_look_on = nullptr;
    g_home_file = 1;
    plan = Route;
    int closed = 0;
    for (const auto& r : regions::k_regions) if (r.game == 3 && !r.open) ++closed;
    check(closed == 5 && !images::save_refused(), "all five regions remain closed and Home can save");
    auto go = [](const char* cmd, std::vector<int> expected) {
        route.clear();
        const bool ok = stages::test(cmd);
        if (ok) { run(1); g_page = 0; run(3); }
        check(ok && route == expected && level() == 0, "%s, %zu level starts", cmd, route.size());
    };
    check(!stages::test("trek india 5") && !stages::test("trek india 0"), "India spans only 1 to 4");
    die = 2;
    stop = 3;
    go("trek india 1", {1, 2, 2, 3});
    const auto& india = trek::current().trips[regions::find("india")];
    check(india.state == trek::Away && india.level == 3 && !india.brought, "waiting in India");
    start(0); run(5);
    check(india.state == trek::Away && india.block.size() == BLOCK_SIZE && !stages::test("trek india 1"), "waiting after restart");
    stop = 0;
    go("trek india", {3, 4});
    check(india.brought && india.done[0] && india.done[1] && india.done[2] && india.done[3], "India complete after restart");
    go("trek london", {9, 10, 11, 12});
    go("trek desert", {13, 14, 15});
    go("trek pacific", {5, 6, 7, 8});
    go("trek ice", {16, 17, 18, 19});
    for (const char* name : {"india", "pacific", "london", "desert", "ice"}) {
        const auto& t = trek::current().trips[regions::find(name)];
        check(t.brought && !regions::k_regions[t.region].open && !stages::region_done((std::string("=") + name).c_str(), false).empty(), "%s in the book", name);
    }
    say("RESULT %d checks %d failed\n", g_said, g_fail);
    return g_fail ? 1 : 0;
}
