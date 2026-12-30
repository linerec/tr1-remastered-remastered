// Proxy for tomb1.dll (Tomb Raider I Remastered game logic).
//
// tomb123.exe loads "1\tomb1.dll" and calls its two exports, `run` and `patchSaveIfNeeded`.
// We ship as tomb1.dll, forward both exports to the renamed original (tomb1_orig.dll, see
// tomb1.def), and from DllMain patch the single `call LaraControl` in the game's per-tick
// loop so it goes through our hook. No hooking library is needed: the patched call is a
// plain E8 rel32, redirected via a tiny trampoline allocated within +-2GB of the call site.
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <locale.h>
#include <share.h>

#include "lamp.h"
#include "home_tone.h"
#include "stall.h"
#include "stride.h" // JOY stride
#include "grace.h"
#include "strip_link.h" // JOY strip
#include "common.h"
#include "account.h" // JOY account
#include "own_things.h" // JOY account
#include "report.h"
#include "update_net.h"
#include "film_play.h"
#include "city_gl.h"
#include "city_game.h"
#include "machines.h"
#include "flat.h"
#include "game_tr1.h"
#include "engine.h"
#include "hook.h"
#include "action_key.h"
#include "keys.h"
#include "dash_input.h"
#include "room_visibility.h"
#include "film_home.h"
#include "sha256.h"
#include "trg_size.h"
#include "test_guard.h"
#include "testctl.h"
#include "home_story.h"
#include "vehicle_rt.h"
#include <string>
#include "wide_tex.h"
#include "editor.h"
#include "stages.h"
#include "kept_file.h"
#include "shortage.h"
#include "stage_images.h"
#include "posture_skin.h"

// Targets of the exported stubs in stubs.asm (jmp [g_fwd_*]). Until the original DLL is found they point
// at missing_original(), so a broken install shows a message instead of jumping to address 0.
extern "C" {
static void missing_original() {
    MessageBoxW(nullptr,
                L"Tomb Raider I Remastered Remastered (mod): the game's original tomb1.dll was not found as "
                L"tomb1_orig.dll in the game's \"1\" folder, so Tomb Raider I cannot start.\n\n"
                L"Fix: run Uninstall.bat from the mod download, or let Steam restore the game "
                L"(Library > right-click the game > Properties > Installed Files > Verify integrity), "
                L"then run Install.bat again.",
                L"Tomb Raider I Remastered Remastered", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
    ExitProcess(1);
}
void* g_fwd_run = reinterpret_cast<void*>(&missing_original);
void* g_fwd_patch = reinterpret_cast<void*>(&missing_original);
}

namespace trmod {

uint8_t* g_base = nullptr;

namespace {

FILE* g_log = nullptr;
wchar_t g_dir[MAX_PATH];
wchar_t g_ini[MAX_PATH];
wchar_t g_test_ini[MAX_PATH];   // trr_test.ini beside it, when there: a test run's overrides (cfg_int, cfg_str)
bool g_test_ini_on = false;

// post() runs in reverse order, so mods that spend extra Lara steps (dash, weapon) are listed after
// the ones that must wrap them (fly restores its room flag, god/air heal, facing restores her yaw) - those then run later.
// featherfall sits early so its post() clamps the fall speed after the extra steps of dash/weapon; infjump comes after
// facing so its pre() can redirect the air direction facing set up for the tick. wheel comes before the movement mods:
// while it is open its pre() holds the camera angles still and takes fire / action out of the input. quest is second
// so its post() runs nearly last: its barriers and NPCs correct where she ended up after everyone else moved her.
Mod* const k_mods[] = {&bike_mod, &autopilot_mod, &sound_mod, &quest_mod, &kofont_mod, &giveall_mod, &hook_mod, &lamp_mod, &quiet_mod, &wheel_mod, &map_mod, &minimap_mod, &fly_mod, &god_mod, &air_mod, &featherfall_mod, &noslide_mod, &grab_mod, &facing_mod,
                       &dash_mod, &weapon_mod, &jump_mod, &infjump_mod, &camera_mod, &aim_mod, &fireproof_mod,
                       &flare_mod, &aimfire_mod, &fair_mod, &hitfx_mod, &headshot_mod, &rock_mod, &climb_mod};
constexpr int k_mod_count = sizeof(k_mods) / sizeof(k_mods[0]);

// What changes how she moves on foot has nothing to do while she is on the motorbike.
bool on_foot_only(const Mod* m) {
    static const Mod* const k_foot[] = {&fly_mod, &dash_mod, &weapon_mod, &jump_mod, &facing_mod, &grab_mod, &featherfall_mod,
                                        &noslide_mod, &aimfire_mod, &wheel_mod};
    for (const Mod* k : k_foot)
        if (k == m) return true;
    return false;
}

eng::LaraControlFn g_orig_lara_control = nullptr;
void __fastcall native_lara(uintptr_t arg) { if(!strip::flying || *reinterpret_cast<int32_t*>(g_base+tr1::RVA_LEVEL_NUMBER)!=0) city::native_lara(g_orig_lara_control,arg); } // JOY strip

void __fastcall lara_control_hook(uintptr_t arg) {
    menu_suppress_game_input();  // no-op unless the menu is open
    // What one of ours throws (no memory) must not run through the game's frames: it ends that one's tick, nothing else.
    const auto ours = [](auto f) { shortage::spare(shortage::Tick, f); };
    ours([] { filmplay::tick(); });               // a film in the live level: its clock, before anything of the game moves
    ours([] { city::before_lara(); });
    ours([] { actkey::turn(); });                  // whose the action key is this tick
    eng::tick_begins();
    stall::beat(stall::Plays);
    bool riding = false;         // decided by the bike's own pre(), the first; the same for every pre and post
    for (int i = 0; i < k_mod_count; ++i) {
        if (k_mods[i]->available && k_mods[i]->pre && !(riding && on_foot_only(k_mods[i]))) ours([i] { k_mods[i]->pre(); });
        if (i == 0) riding = bike_riding();
    }
    ours([] { stride::before(); }); // JOY stride
    eng::tick_control(native_lara, arg);
    ours([] { stride::after(); }); // JOY stride
    for (int i = k_mod_count - 1; i >= 0; --i)
        if (k_mods[i]->available && k_mods[i]->post && !(riding && on_foot_only(k_mods[i]))) ours([i] { k_mods[i]->post(); });
    ours([] { city::after_lara(); });
    ours([] { stride::finish(); }); // JOY stride
    ours([] { grace::tick(); }); // GRACE
    ours([] { city::listen(); });
    ours([] { machines::tick(); });
    ours([] { flat::tick(); });
    eng::tick_ends();
}

// Find executable memory within +-2GB of `target` so a rel32 call can reach it.
void* alloc_near(void* target, size_t size) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    const uintptr_t gran = si.dwAllocationGranularity;
    const uintptr_t t = reinterpret_cast<uintptr_t>(target);
    for (uintptr_t d = gran; d < 0x70000000u; d += gran) {
        for (int dir = 0; dir < 2; ++dir) {
            uintptr_t a = dir ? t + d : (t > d ? t - d : 0);
            if (!a) continue;
            a &= ~(gran - 1);
            void* p = VirtualAlloc(reinterpret_cast<void*>(a), size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
            if (p) return p;
        }
    }
    return nullptr;
}

// Lara's Home -> Caves. When a level ends (the end-level trigger) the game's level runner 0x17180 returns the next
// option: level | 0x140 (statistics, then the next level) for a real level, but 0x100 (the title) for Lara's Home
// (level 0, after its achievement check at 0x17326). Three byte edits there make Lara's Home return 1 instead: the
// run loop then starts level 1 exactly as New Game does (opening FMVs, level 1's start kit), and Caves leads on to
// Vilcabamba as usual. An extended home level with an end-level trigger (trr_home's mountain entrance) becomes the way
// into the game. Vanilla Lara's Home has no end-level trigger, but it does end by itself: the tutorial's last line
// (CD track 50, on the pool's rim) arms a countdown (0xB0BC: 4 s after its one-shot flag, LevelComplete), which with
// this patch starts level 1 instead of going back to the title. trr_home's build drops those track-50 triggers.
bool home_exit_patch() {
    struct Edit { uint32_t rva; uint8_t len; uint8_t old_[6]; uint8_t new_[6]; };
    static const Edit k_edits[] = {
        {0x17338, 2, {0x75, 0x86}, {0x75, 0x24}},                                        // jnz 0x172C0 -> jnz 0x1735E
        {0x17348, 6, {0x0F, 0x85, 0x72, 0xFF, 0xFF, 0xFF}, {0x0F, 0x85, 0x10, 0, 0, 0}},  // the same
        {0x1735E, 5, {0xB8, 0x00, 0x01, 0x00, 0x00}, {0xB8, 0x01, 0x00, 0x00, 0x00}},     // mov eax,0x100 -> mov eax,1
    };
    for (const Edit& e : k_edits)
        if (memcmp(g_base + e.rva, e.old_, e.len) != 0) {
            log("home exit: bytes at +0x%X differ; Lara's Home ends at the title as before", e.rva);
            return false;
        }
    uint8_t* lo = g_base + 0x17338;
    const SIZE_T n = 0x17363 - 0x17338;
    DWORD old;
    if (!VirtualProtect(lo, n, PAGE_EXECUTE_READWRITE, &old)) {
        log("home exit: VirtualProtect failed (%lu)", GetLastError());
        return false;
    }
    for (const Edit& e : k_edits) memcpy(g_base + e.rva, e.new_, e.len);
    VirtualProtect(lo, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), lo, n);
    log("home exit: an end-level trigger in Lara's Home now starts level 1");
    return true;
}

// SetRoomBounds, guarded (see game_tr1.h RVA_SET_ROOM_BOUNDS): "go on into the room behind this portal" only when the
// room is new to the draw list or its screen box grew. Recursing again into an unchanged box would set exactly the
// same bounds below it (each room's matrix is absolute, the clip is against the parent's box), so nothing visible is
// lost, and every portal cycle ends at its first revisit. A depth cap 4 matrices short of the stack's end as well.
using SetRoomBoundsFn = int (*)(void* portal, int16_t room, void* parent);
SetRoomBoundsFn g_orig_set_room_bounds = nullptr;

int set_room_bounds_hook(void* portal, int16_t room, void* parent) {
    uint8_t* const rooms = tr1::rooms();
    const int16_t count = *reinterpret_cast<const int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    if (!rooms || room < 0 || room >= count) return g_orig_set_room_bounds(portal, room, parent);
    uint8_t* const r = rooms + static_cast<ptrdiff_t>(room) * tr1::ROOM_STRIDE;
    auto at = [r](uint32_t off) { return *reinterpret_cast<const int16_t*>(r + off); };
    const bool was_active = r[tr1::ROOM_BOUND_ACTIVE] != 0;
    // The draw list holds 200 rooms and a larger level has more: a full list ends the walk here.
    if (!was_active && *reinterpret_cast<const int32_t*>(g_base + 0x420C34) >= DRAW_LIST_MAX) return 0;
    const int16_t l = at(tr1::ROOM_BOUND_LEFT), rt = at(tr1::ROOM_BOUND_RIGHT), t = at(tr1::ROOM_BOUND_TOP),
                  b = at(tr1::ROOM_BOUND_BOTTOM);
    if (!g_orig_set_room_bounds(portal, room, parent)) return 0;
    const uintptr_t mx = *reinterpret_cast<const uintptr_t*>(g_base + tr1::RVA_PHD_MXPTR);
    const uintptr_t cap = reinterpret_cast<uintptr_t>(g_base + tr1::RVA_MATRIX_STACK) +
                          (tr1::MATRIX_STACK_SLOTS - 4) * tr1::MATRIX_STRIDE;
    const bool grew = at(tr1::ROOM_BOUND_LEFT) < l || at(tr1::ROOM_BOUND_RIGHT) > rt ||
                      at(tr1::ROOM_BOUND_TOP) < t || at(tr1::ROOM_BOUND_BOTTOM) > b;
    if (room >= tr1::MAX_ROOMS_SANITY) return mx < cap && (!was_active || grew);
    // The first activation overwrites any deferred visit from a previous
    // frame. Never push past the matrix stack, even on a retry.
    static PortalExpansion expansion[tr1::MAX_ROOMS_SANITY];
    return expansion[room].visit(was_active, grew, mx >= cap);
}

void room_bounds_guard() {
    static const uint8_t expect[] = {0x66, 0x89, 0x54, 0x24, 0x10, 0x53, 0x55, 0x56, 0x57};
    void* orig = nullptr;
    if (install_entry_hook(g_base + tr1::RVA_SET_ROOM_BOUNDS, expect, sizeof(expect), 5,
                           reinterpret_cast<void*>(&set_room_bounds_hook), &orig)) {
        g_orig_set_room_bounds = reinterpret_cast<SetRoomBoundsFn>(orig);
        log("room bounds: SetRoomBounds +0x%X guarded (portal cycles end, matrix stack capped)", tr1::RVA_SET_ROOM_BOUNDS);
    }
}

#include "room_links.inl"

// Lara's braid beyond 128 blocks (see game_tr1.h RVA_HAIR_STORE_X): no original level is that large, Lara's Home with
// its coast is. The low 18 bits of a wrapped coordinate are right, and a segment is never far from the one before it,
// so: value = previous + sign_extend_18(value - previous). Within 128 blocks this changes nothing.
void hair_range_patch() {
    struct Site { uint32_t rva; uint8_t old_[7]; uint8_t len; uint8_t code[32]; };
    static const Site k_sites[] = {
        {tr1::RVA_HAIR_STORE_X, {0x41, 0xC1, 0xF8, 0x0E, 0x45, 0x89, 0x06}, 29,
         {0x41, 0xC1, 0xF8, 0x0E,                            // sar r8d, 14
          0x45, 0x2B, 0x86, 0x6C, 0xFF, 0xFF, 0xFF,          // sub r8d, [r14 - 0x94]
          0x41, 0xC1, 0xE0, 0x0E, 0x41, 0xC1, 0xF8, 0x0E,    // shl r8d, 14; sar r8d, 14
          0x45, 0x03, 0x86, 0x6C, 0xFF, 0xFF, 0xFF,          // add r8d, [r14 - 0x94]
          0x45, 0x89, 0x06}},                                // mov [r14], r8d
        {tr1::RVA_HAIR_STORE_Z, {0xC1, 0xF9, 0x0E, 0x41, 0x89, 0x4E, 0x08}, 27,
         {0xC1, 0xF9, 0x0E,                                  // sar ecx, 14
          0x41, 0x2B, 0x8E, 0x74, 0xFF, 0xFF, 0xFF,          // sub ecx, [r14 - 0x8C]
          0xC1, 0xE1, 0x0E, 0xC1, 0xF9, 0x0E,                // shl ecx, 14; sar ecx, 14
          0x41, 0x03, 0x8E, 0x74, 0xFF, 0xFF, 0xFF,          // add ecx, [r14 - 0x8C]
          0x41, 0x89, 0x4E, 0x08}},                          // mov [r14 + 8], ecx
    };
    for (const Site& s : k_sites)
        if (memcmp(g_base + s.rva, s.old_, sizeof(s.old_)) != 0) {
            log("braid: bytes at +0x%X differ; left as it is", s.rva);
            return;
        }
    uint8_t* const blk = static_cast<uint8_t*>(alloc_near(g_base + tr1::RVA_HAIR_STORE_X, 128));
    if (!blk) { log("braid: no executable memory near the game's code"); return; }
    uint8_t* const lo = g_base + tr1::RVA_HAIR_STORE_X;
    const SIZE_T n = tr1::RVA_HAIR_STORE_Z + 7 - tr1::RVA_HAIR_STORE_X;
    DWORD old;
    if (!VirtualProtect(lo, n, PAGE_EXECUTE_READWRITE, &old)) {
        log("braid: VirtualProtect failed (%lu)", GetLastError());
        return;
    }
    uint8_t* out = blk;
    for (const Site& s : k_sites) {
        uint8_t* const at = g_base + s.rva;
        memcpy(out, s.code, s.len);
        out[s.len] = 0xE9;                                   // and back behind the two instructions
        const int32_t back = static_cast<int32_t>((at + 7) - (out + s.len + 5));
        memcpy(out + s.len + 1, &back, 4);
        const int32_t there = static_cast<int32_t>(out - (at + 5));
        at[0] = 0xE9;
        memcpy(at + 1, &there, 4);
        at[5] = at[6] = 0x90;
        out += 64;
    }
    VirtualProtect(lo, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), lo, n);
    FlushInstructionCache(GetCurrentProcess(), blk, 128);
    log("braid: Lara's hair works beyond 128 blocks");
}

// A film puts her where the level has no floor for her: her braid hangs there as in the game's own cut scenes.
// Set down far away in one turn (the list of places, a lift, a ride's end) it hangs anew: every link does three quarters of what it did
// before, and after two kilometres of that her braid stood on end for a second.
void hair_control(int scene, int object) {
    if (const uint8_t* her = tr1::lara_item()) {
        static int32_t was[3] = {};
        int32_t p[3];
        memcpy(p, her + tr1::ITEM_POS_X, sizeof p);
        bool far_off = false;
        for (int i = 0; i < 3; ++i) far_off = far_off || std::llabs(int64_t(p[i]) - was[i]) > 2048;
        memcpy(was, p, sizeof was);
        if (far_off) reinterpret_cast<void (*)(int)>(g_base + tr1::RVA_HAIR_ANEW)(object);
    }
    reinterpret_cast<void (*)(int, int)>(g_base + tr1::RVA_HAIR_CONTROL)(filmplay::live() || city::under_sea(tr1::lara_item()) ? 1 : scene, object);
}

// Redirect the `call expected` at `site` to `hook`. Refuses to patch if the bytes
// don't match, so an unexpected game build is left untouched.
bool patch_call(uint8_t* site, void* expected, void* hook) {
    if (site[0] != 0xE8) {
        log("patch: no E8 opcode at call site (found 0x%02X)", site[0]);
        return false;
    }
    int32_t rel;
    memcpy(&rel, site + 1, 4);
    if (site + 5 + rel != static_cast<uint8_t*>(expected)) {
        log("patch: call site targets %p, expected %p", static_cast<void*>(site + 5 + rel), expected);
        return false;
    }
    uint8_t* stub = static_cast<uint8_t*>(alloc_near(site, 32));
    if (!stub) {
        log("patch: no executable memory near call site");
        return false;
    }
    stub[0] = 0x48; stub[1] = 0xB8;           // mov rax, imm64
    memcpy(stub + 2, &hook, 8);
    stub[10] = 0xFF; stub[11] = 0xE0;         // jmp rax
    intptr_t d = stub - (site + 5);
    if (d > INT32_MAX || d < INT32_MIN) {
        log("patch: trampoline out of rel32 range");
        return false;
    }
    int32_t nrel = static_cast<int32_t>(d);
    DWORD old;
    if (!VirtualProtect(site + 1, 4, PAGE_EXECUTE_READWRITE, &old)) {
        log("patch: VirtualProtect failed (%lu)", GetLastError());
        return false;
    }
    memcpy(site + 1, &nrel, 4);
    VirtualProtect(site + 1, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    return true;
}

// A level's HD geometry (<LEVEL>.TRG) up to 2 GiB - 1 instead of 64 MiB: see trg_size.h.
using LoadTrgFn = uint64_t (*)(const char* level);
LoadTrgFn g_load_trg = nullptr;
uint8_t* g_trg_big = nullptr;   // a file over 64 MiB is read into this while LoadTRG runs
int32_t g_trg_size = 0;         // the size LoadTRG saw last (0: it found no file)

// In LoadTRG in place of its size check and the exe's buffer (rcx = the size, rdx = the open FILE*). Null refuses
// the file: LoadTRG then returns 0 as it did for a file over 64 MiB, and the level is drawn without its HD geometry.
void* trg_buffer(int32_t size, void* file) {
    g_trg_size = size;
    const int64_t bytes = trg::buffer_bytes(size);
    if (bytes == 0) {   // the game's own 64 MiB buffer, as without TRR
        uint8_t* const iface = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
        return reinterpret_cast<void* (*)()>(*reinterpret_cast<void**>(iface + trg::IFACE_SCRATCH))();
    }
    if (bytes > 0) {
        g_trg_big = static_cast<uint8_t*>(
            VirtualAlloc(nullptr, static_cast<SIZE_T>(bytes), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (g_trg_big) return g_trg_big;
        log("trg: no %lld MiB of memory for the level's HD geometry (%lu); the level is drawn without it",
            static_cast<long long>(bytes >> 20), GetLastError());
    } else {
        log("trg: the level's .TRG is empty or 2 GiB or more; the level is drawn without its HD geometry");
    }
    reinterpret_cast<int (*)(void*)>(g_base + trg::RVA_FCLOSE)(file);
    return nullptr;
}

#include "home_flow.inl"

// Without the campaign's hook (home_flow.inl level()) the map editor's reload in place still needs the runner wrapped.
int __fastcall editor_level_runner(int number) {
    for (;;) {
        editor_level_starting(number);
        const int option = stages::starting(number);
        if (!option) number = 0;
        const int r = reinterpret_cast<int(__fastcall*)(int)>(g_base + 0x17180)(option);
        if (const int on = stages::next_stage(r); on >= 0) {
            number = on;
            continue;
        }
        if (!editor_reload_take(number)) return r;
    }
}

// The title that would follow the credits: who has a home in this life goes there instead (stages.cpp). 0 is Lara's Home.
int __fastcall title_or_home() {
    return stages::after_the_end() ? 0 : reinterpret_cast<int(__fastcall*)()>(g_base + 0x42fb0)();
}

// The level runner's opening film (0x171BE: MANSION.FMV for Lara's Home...), not shown for the editor's reload.
int __fastcall editor_level_film(const char* name) {
    if (stages::quiet_start()) return 0;
    if (story::state().resuming && !_stricmp(name,"MANSION.FMV")) return 0;
    if (editor_skip_film()) {
        log("editor: %s skipped (reload in place)", name);
        return 0;
    }
    return stages::film(name);
}
int __fastcall any_film(const char* name) { return stages::film(name); }

// LoadTRG, then the big buffer goes: everything it keeps is copied out (the geometry to the GPU, the records into
// the level memory pool) by the time it returns.
uint64_t load_trg_hook(const char* level) {
    g_trg_size = 0;
    const uint64_t ok = g_load_trg(level);
    if (ok) tone::loaded(g_base, level);
    if (g_trg_size > 0) {
        const int32_t used = *reinterpret_cast<const int32_t*>(g_base + trg::RVA_POOL_USED);
        const int32_t left = *reinterpret_cast<const int32_t*>(g_base + trg::RVA_POOL_LEFT);
        log("trg: %s.TRG, %.1f MiB%s: %s; level memory pool %.1f MiB used, %.1f MiB left", level ? level : "?",
            g_trg_size / 1048576.0, g_trg_big ? " (a buffer of its own)" : "", ok ? "loaded" : "NOT loaded",
            used / 1048576.0, left / 1048576.0);
    }
    if (g_trg_big) {
        VirtualFree(g_trg_big, 0, MEM_RELEASE);
        g_trg_big = nullptr;
    }
    return ok;
}

// The level memory pool: 512 MiB of our own instead of the exe's 32, reserved; what a level or a stage beside it needs is granted
// (images::pool_grant). A level's
// rooms take 12 bytes a sector and its light 24 more: Kingsmere, one room of 264,196 sectors, broke the 32. Three places (one a kind of level start) fetch the buffer with
//   call [rax+28h] ; xor ebx, ebx ; mov dword [POOL_LEFT], 2000000h
// The first two become a call to a stub that does the same with our buffer. It is never freed: the exe outlives this DLL.
void level_pool_patch() {
    constexpr uint32_t sites[] = {0x936A9, 0x939FD, 0x93C12};
    constexpr uint32_t big = 0x20000000, old_size = 0x2000000;
    static const uint8_t expect[] = {0xFF, 0x50, 0x28, 0x33, 0xDB, 0xC7, 0x05};
    for (const uint32_t r : sites) {
        int32_t rel;
        memcpy(&rel, g_base + r + 7, 4);
        if (memcmp(g_base + r, expect, sizeof expect) || memcmp(g_base + r + 11, &old_size, 4) || r + 15 + rel != trg::RVA_POOL_LEFT) {
            log("pool: the level start's bytes differ at +0x%X; the level memory stays at 32 MiB", r);
            return;
        }
    }
    void* const pool = VirtualAlloc(nullptr, big, MEM_RESERVE, PAGE_READWRITE);
    images::g_pool = static_cast<uint8_t*>(pool);
    auto* const stub = pool && images::pool_grant(0) ? static_cast<uint8_t*>(alloc_near(g_base + sites[0], 16)) : nullptr;
    if (!stub) { images::g_pool = nullptr; log("pool: no memory; the level memory stays at 32 MiB"); return; }
    images::g_pool = images::g_pool_at = static_cast<uint8_t*>(pool);
    void* const where = &images::g_pool_at;
    stub[0] = 0x48; stub[1] = 0xA1;            // mov rax, [images::g_pool_at]: a stage laid beside gets its own part
    memcpy(stub + 2, &where, 8);
    stub[10] = 0x33; stub[11] = 0xDB;          // xor ebx, ebx
    stub[12] = 0xC3;                           // ret
    for (const uint32_t r : sites) {
        uint8_t* const at = g_base + r;
        const int32_t rel = static_cast<int32_t>(stub - (at + 5));
        DWORD was;
        if (!VirtualProtect(at, 15, PAGE_EXECUTE_READWRITE, &was)) continue;
        at[0] = 0xE8;
        memcpy(at + 1, &rel, 4);
        memcpy(at + 11, &big, 4);
        VirtualProtect(at, 15, was, &was);
        FlushInstructionCache(GetCurrentProcess(), at, 15);
    }
    log("pool: level memory %u MiB, 128 of them granted", big >> 20);
}

void trg_size_patch() {
    auto* exe = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(exe + reinterpret_cast<IMAGE_DOS_HEADER*>(exe)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != trg::EXE_TIMESTAMP || nt->OptionalHeader.SizeOfImage != trg::EXE_IMAGE_SIZE) {
        log("trg: the game's exe is not the supported build (time stamp %08lX, size %lX); .TRG files stay at 64 MiB",
            nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage);
        return;
    }
    uint8_t* const at = g_base + trg::RVA_SIZE_CHECK;
    uint8_t* const call = g_base + trg::RVA_LOAD_CALL;
    int32_t rel;
    memcpy(&rel, call + 1, 4);
    if (memcmp(at, trg::k_old, trg::PATCH_LEN) != 0 || call[0] != 0xE8 || call + 5 + rel != g_base + trg::RVA_LOAD) {
        log("trg: LoadTRG's bytes differ; .TRG files stay at 64 MiB");
        return;
    }
    uint8_t* const stub = static_cast<uint8_t*>(alloc_near(at, 16));
    uint8_t code[trg::PATCH_LEN];
    if (!stub || !trg::build_patch(reinterpret_cast<uintptr_t>(at), reinterpret_cast<uintptr_t>(stub), code)) {
        log("trg: no executable memory near LoadTRG; .TRG files stay at 64 MiB");
        return;
    }
    void* const fn = reinterpret_cast<void*>(&trg_buffer);
    stub[0] = 0x48; stub[1] = 0xB8;           // mov rax, imm64
    memcpy(stub + 2, &fn, 8);
    stub[10] = 0xFF; stub[11] = 0xE0;         // jmp rax
    FlushInstructionCache(GetCurrentProcess(), stub, 16);
    g_load_trg = reinterpret_cast<LoadTrgFn>(g_base + trg::RVA_LOAD);
    if (!patch_call(call, g_base + trg::RVA_LOAD, reinterpret_cast<void*>(&load_trg_hook))) {
        log("trg: LoadTRG's call not hooked; .TRG files stay at 64 MiB");
        return;
    }
    DWORD old;
    if (!VirtualProtect(at, trg::PATCH_LEN, PAGE_EXECUTE_READWRITE, &old)) {
        log("trg: VirtualProtect failed (%lu); .TRG files stay at 64 MiB", GetLastError());
        return;
    }
    memcpy(at, code, trg::PATCH_LEN);
    VirtualProtect(at, trg::PATCH_LEN, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, trg::PATCH_LEN);
    log("trg: a level's .TRG may be up to 2 GiB - 1 (was 64 MiB); one over 64 MiB gets a buffer of its own");
}

static bool start_mods();
static bool pending_home = false;

bool init(HINSTANCE self) {
    update::wait_for_last();                               // its log is ours now
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(self, path, MAX_PATH);
    wcscpy_s(g_dir, path);
    wchar_t* slash = wcsrchr(g_dir, L'\\');
    if (slash) *slash = 0;

    wchar_t logp[MAX_PATH], log1[MAX_PATH], log2[MAX_PATH];
    swprintf_s(logp, L"%s\\trr.log", g_dir);
    swprintf_s(log1, L"%s\\trr.1.log", g_dir);
    swprintf_s(log2, L"%s\\trr.2.log", g_dir);
    MoveFileExW(log1, log2, MOVEFILE_REPLACE_EXISTING);   // the last two sessions' logs are kept: trr.1.log, trr.2.log
    MoveFileExW(logp, log1, MOVEFILE_REPLACE_EXISTING);
    g_log = _wfsopen(logp, L"w", _SH_DENYNO);  // readable while the game runs
    swprintf_s(g_ini, L"%s\\trr.ini", g_dir);
    const bool legacy_ini = GetFileAttributesW(g_ini) == INVALID_FILE_ATTRIBUTES;
    if (legacy_ini) swprintf_s(g_ini, L"%s\\trmod.ini", g_dir);   // the 1.x name: keeps old settings working
    log("TRR proxy starting, version %s, dir=%ls", TRMOD_VERSION, g_dir);
    shortage::state().log = [](const char* line) { log("%s", line); };
    log("settings: %ls%s", g_ini, legacy_ini ? " (1.x file name; rename it to trr.ini)" : "");
    swprintf_s(g_test_ini, L"%s\\trr_test.ini", g_dir);
    g_test_ini_on = GetFileAttributesW(g_test_ini) != INVALID_FILE_ATTRIBUTES;
    if (g_test_ini_on) {   // Never in the game somebody plays: a test belongs in a copy outside Steam's library.
        wchar_t low[MAX_PATH];
        wcscpy_s(low, g_dir);
        _wcslwr_s(low);
        if (wcsstr(low, L"\\steamapps\\common\\")) {
            g_test_ini_on = false;
            log("settings: a trr_test.ini lies here, but this is the installed game: left alone");
        }
    }
    if (g_test_ini_on) {
        log("settings: test overrides from %ls", g_test_ini);
        wchar_t host[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, host, MAX_PATH);
        const wchar_t* const name = wcsrchr(host, L'\\');
        if (name && !_wcsicmp(name, L"\\tomb123.exe") && !guard::program(reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)))) {
            log("test: this tomb123.exe is not the one known: the player's saves and achievements cannot be kept out of a test, so there is none");
            TerminateProcess(GetCurrentProcess(), 3);
        }
    } else if (!kept::claim(L"Local\\TRR-one-game")) {
        kept::second() = true;
        log("another Tomb Raider I with TRR runs already: what is done in Kingsmere, the map and the garage are not written from this one");
    }

    update::begin();                                       // before a file of TRR is read: an update that was broken off goes back

    // Load the real game DLL by full path and point the export stubs (stubs.asm) at it.
    wchar_t origp[MAX_PATH];
    swprintf_s(origp, L"%s\\tomb1_orig.dll", g_dir);
    HMODULE orig = LoadLibraryW(origp);
    if (!orig) {
        log("LoadLibrary(tomb1_orig.dll) failed: %lu", GetLastError());
        return false;
    }
    void* run = reinterpret_cast<void*>(GetProcAddress(orig, "run"));
    void* patch = reinterpret_cast<void*>(GetProcAddress(orig, "patchSaveIfNeeded"));
    if (!run || !patch) {
        log("tomb1_orig.dll is missing expected exports (run=%p patchSaveIfNeeded=%p)", run, patch);
        return false;
    }
    g_fwd_run = run;
    g_fwd_patch = patch;
    log("tomb1_orig.dll loaded at %p, exports forwarded", static_cast<void*>(orig));

    // Only patch the exact build this was reverse-engineered against: the SHA-256 of tomb1_orig.dll must match.
    // Anything else (a game update, a different edition) runs the game as it is, with the mods off.
    {
        uint8_t sum[32];
        if (!sha256_file(origp, sum)) {
            log("tomb1_orig.dll could not be read for the version check; mods disabled, game runs unmodded");
            return false;
        }
        if (memcmp(sum, tr1::EXPECTED_DLL_SHA256, sizeof(sum)) != 0) {
            char hex[65];
            for (int i = 0; i < 32; ++i) sprintf_s(hex + i * 2, 3, "%02x", sum[i]);
            log("tomb1_orig.dll is not the build TRR supports (Steam build 25209630): sha256 %s; "
                "mods disabled, game runs unmodded", hex);
            return false;
        }
        log("tomb1_orig.dll matches the supported build (Steam build 25209630)");
    }
    g_base = reinterpret_cast<uint8_t*>(orig);
    // Read new quest and vehicle definitions only after a successful first
    // install or recovery. Keep the normal path for the standalone DLL.
    wchar_t recipe[MAX_PATH], journal[MAX_PATH];
    swprintf_s(recipe, L"%ls\\trr_home\\home.recipe", g_dir);
    swprintf_s(journal, L"%ls\\trr_home_cache\\pending", g_dir);
    pending_home = GetFileAttributesW(recipe) != INVALID_FILE_ATTRIBUTES ||
                   GetFileAttributesW(journal) != INVALID_FILE_ATTRIBUTES;
    return pending_home || start_mods();
}

extern "C" void trr_build_home();
extern "C" void trr_prepare_home() {
    update::at_start();
    if (!pending_home) return;
    pending_home = false;
    trr_build_home();
    start_mods();
}

static bool start_mods() {
    if (home_exit_patch()) campaign::install();
    if (!story::state().installed &&
        patch_call(g_base + 0x43c56, g_base + 0x17180, reinterpret_cast<void*>(&editor_level_runner)))
        log("editor: the level runner wrapped (reload in place)");
    if (!patch_call(g_base + 0x171be, g_base + 0x73a60, reinterpret_cast<void*>(&editor_level_film)))
        log("editor: the level's film stays on a reload in place");
    // The film behind Atlantis; and where the campaign has not put its own (home_flow.inl) those before Caves and at the end.
    bool films = patch_call(g_base + 0x179c3, g_base + 0x73a60, reinterpret_cast<void*>(&any_film));
    if (!story::state().installed)
        films = patch_call(g_base + 0x171da, g_base + 0x73a60, reinterpret_cast<void*>(&any_film)) &&
                patch_call(g_base + 0x17a9d, g_base + 0x73a60, reinterpret_cast<void*>(&any_film)) && films;
    if (!films) log("films: not every place could be reached; there the old ones play");
    room_bounds_guard();
    room_links();
    city::ground_install();
    city::ears_install();
    city::her_install();
    hair_range_patch();
    if (!patch_call(g_base + tr1::RVA_HAIR_CALL, g_base + tr1::RVA_HAIR_CONTROL, reinterpret_cast<void*>(&hair_control))) log("braid: in films it asks for the floor as in play");
    trg_size_patch();
    level_pool_patch();
    if (stages::install() && !patch_call(g_base + 0x43c60, g_base + 0x42fb0, reinterpret_cast<void*>(&title_or_home)))
        log("stages: behind the credits comes the title");
    wide::setup();
    shortage::spare(shortage::Picture, [] { filmplay::open(); });
    account::start(); // JOY account
    testctl::install();   // (only with trr_test.ini; before rock, whose SwapBuffers hook goes around it)

    for (int i = 0; i < k_mod_count; ++i) {
        k_mods[i]->available = k_mods[i]->init ? k_mods[i]->init() : true;
        log("mod '%s': %s", k_mods[i]->name, k_mods[i]->available ? "available" : "not listed (disabled, or applied at start-up)");
    }
    posture::skin_begin();                               // after Face Forward, which has read [lara] upright
    editor_init();
    wide::hook_shaders();   // after rock's hooks: the room shaders are linked again before it copies them

    g_orig_lara_control = reinterpret_cast<eng::LaraControlFn>(g_base + tr1::RVA_LARA_CONTROL);
    if (!patch_call(g_base + tr1::RVA_LARA_CALL, g_base + tr1::RVA_LARA_CONTROL,
                    reinterpret_cast<void*>(&lara_control_hook))) {
        log("hook NOT installed; game runs unmodded");
        return false;
    }
    log("hook installed at tomb1_orig+0x%X", tr1::RVA_LARA_CALL);
    eng::start(k_mods, k_mod_count);
    remote_mouse_init();
    {   // what the prompts call the mod's own keys (keys.h), and where a pad has them
        using namespace keys;
        bind(Signal, cfg_vk(L"signal", L"key", L"Y"));  // railway signal
        bind(Map, cfg_vk(L"map", L"key", L"M")); bind(Wheel, cfg_vk(L"wheel", L"key", L"MButton")); bind(Menu, cfg_vk(L"menu", L"cheat_key", L"F11"));
        bind(Features, cfg_vk(L"menu", L"key", L"Home")); bind(Dash, cfg_vk(L"dash", L"key", L"Shift")); bind(Torch, cfg_vk(L"flare", L"key", L"F"));
        if (cfg_int(L"menu", L"pad", 1)) { bind(Map, OnPad | PadRB); bind(Wheel, OnPad | PadRB); bind(Wheel, OnPad | WithBack | PadBack);
            bind(Map, OnPad | WithBack | PadU); bind(Menu, OnPad | WithBack | PadD); bind(Lights, OnPad | WithBack | PadR);
            bind(Garage, OnPad | Shared | PadLB); bind(Station, OnPad | Shared | PadLB); bind(Pager, OnPad | Shared | PadLB); bind(Horn, OnPad | Shared | PadL3); bind(Reset, OnPad | Shared | PadX); }
    }
    mod_list() = {k_mods, k_mod_count};
    report::install();
    menu_start(k_mods, k_mod_count);
    return true;
}

UINT parse_vk(const wchar_t* s) {
    while (*s == L' ' || *s == L'\t') ++s;
    if (s[0] == L'0' && (s[1] == L'x' || s[1] == L'X')) return static_cast<UINT>(wcstoul(s, nullptr, 16));
    struct Named { const wchar_t* n; UINT vk; };
    static const Named names[] = {
        {L"shift", VK_SHIFT}, {L"insert", VK_INSERT}, {L"delete", VK_DELETE}, {L"home", VK_HOME}, {L"end", VK_END},
        {L"pageup", VK_PRIOR}, {L"pagedown", VK_NEXT}, {L"pause", VK_PAUSE}, {L"scrolllock", VK_SCROLL},
        {L"numlock", VK_NUMLOCK}, {L"backspace", VK_BACK}, {L"tab", VK_TAB}, {L"capslock", VK_CAPITAL},
        {L"num0", VK_NUMPAD0}, {L"num1", VK_NUMPAD1}, {L"num2", VK_NUMPAD2}, {L"num3", VK_NUMPAD3},
        {L"num4", VK_NUMPAD4}, {L"num5", VK_NUMPAD5}, {L"num6", VK_NUMPAD6}, {L"num7", VK_NUMPAD7},
        {L"num8", VK_NUMPAD8}, {L"num9", VK_NUMPAD9},
        {L"mbutton", VK_MBUTTON}, {L"middlemouse", VK_MBUTTON}, {L"mouse3", VK_MBUTTON},
        {L"xbutton1", VK_XBUTTON1}, {L"mouse4", VK_XBUTTON1}, {L"xbutton2", VK_XBUTTON2}, {L"mouse5", VK_XBUTTON2},
    };
    for (const auto& e : names)
        if (_wcsicmp(s, e.n) == 0) return e.vk;
    if ((s[0] == L'F' || s[0] == L'f') && s[1]) {
        int n = _wtoi(s + 1);
        if (n >= 1 && n <= 24) return VK_F1 + n - 1;
    }
    if (s[0] && !s[1]) {
        wchar_t c = static_cast<wchar_t>(towupper(s[0]));
        if ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9')) return static_cast<UINT>(c);
    }
    return 0;
}

}  // namespace

bool install_entry_hook(uint8_t* fn, const uint8_t* expect, size_t expect_len, size_t stolen,
                        void* hook, void** orig_out) {
    if (stolen < 5 || stolen > 16 || expect_len < stolen) return false;
    if (memcmp(fn, expect, expect_len) != 0) {
        log("entry hook: code at %p does not match the expected prologue; not patching", static_cast<void*>(fn));
        return false;
    }
    // One block near `fn`: [0..32) trampoline (stolen bytes + jump back), [32..64) stub jumping to the hook.
    uint8_t* blk = static_cast<uint8_t*>(alloc_near(fn, 64));
    if (!blk) { log("entry hook: no executable memory near %p", static_cast<void*>(fn)); return false; }
    memcpy(blk, fn, stolen);
    const uint64_t back = reinterpret_cast<uint64_t>(fn + stolen);
    blk[stolen] = 0x48; blk[stolen + 1] = 0xB8;          // mov rax, imm64 (rax is a scratch register at entry)
    memcpy(blk + stolen + 2, &back, 8);
    blk[stolen + 10] = 0xFF; blk[stolen + 11] = 0xE0;    // jmp rax
    uint8_t* stub = blk + 32;
    stub[0] = 0x48; stub[1] = 0xB8;
    memcpy(stub + 2, &hook, 8);
    stub[10] = 0xFF; stub[11] = 0xE0;

    const intptr_t d = stub - (fn + 5);
    if (d > INT32_MAX || d < INT32_MIN) { log("entry hook: stub out of rel32 range"); return false; }
    DWORD old;
    if (!VirtualProtect(fn, stolen, PAGE_EXECUTE_READWRITE, &old)) {
        log("entry hook: VirtualProtect failed (%lu)", GetLastError());
        return false;
    }
    const int32_t rel = static_cast<int32_t>(d);
    fn[0] = 0xE9;
    memcpy(fn + 1, &rel, 4);
    for (size_t i = 5; i < stolen; ++i) fn[i] = 0x90;
    VirtualProtect(fn, stolen, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, stolen);
    *orig_out = blk;
    return true;
}

const wchar_t* module_dir() { return g_dir; }

int fault_here(const char* what, const EXCEPTION_POINTERS* e) {
    HMODULE m = nullptr;
    wchar_t name[MAX_PATH] = L"";
    const auto* const at = static_cast<const char*>(e->ExceptionRecord->ExceptionAddress);
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<const wchar_t*>(at), &m)) GetModuleFileNameW(m, name, MAX_PATH);
    const wchar_t* const leaf = wcsrchr(name, L'\\');
    static int told = 0;
    if (++told <= 40) log("%s: fault %08lX at %ls+0x%llX", what, e->ExceptionRecord->ExceptionCode, leaf ? leaf + 1 : L"?", static_cast<unsigned long long>(at - reinterpret_cast<const char*>(m)));
    return EXCEPTION_EXECUTE_HANDLER;
}

void log(const char* fmt, ...) {
    if (!g_log) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    // (a locale of its own: in the C locale a line ends at the first letter of a path that is not English, a Korean folder's)
    static const _locale_t letters = _create_locale(LC_CTYPE, ".UTF8");
    fprintf(g_log, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    _vfprintf_l(g_log, fmt, letters, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
}

// A test run can override values without touching trr.ini: a trr_test.ini beside it (same sections and keys) wins
// over it. (Only read; a panel that saves still writes what it shows into trr.ini.)
bool cfg_testing() { return g_test_ini_on; }
int cfg_int(const wchar_t* section, const wchar_t* key, int def) {
    if (g_test_ini_on) {
        const int v = static_cast<int>(GetPrivateProfileIntW(section, key, INT_MIN, g_test_ini));
        if (v != INT_MIN) {
            static int logged = 0;
            if (logged < 32) {
                ++logged;
                log("config: [%ls] %ls = %d (trr_test.ini)", section, key, v);
            }
            return v;
        }
    }
    return static_cast<int>(GetPrivateProfileIntW(section, key, def, g_ini));
}

void cfg_str(const wchar_t* section, const wchar_t* key, const wchar_t* def, wchar_t* out, int out_len) {
    if (g_test_ini_on && GetPrivateProfileStringW(section, key, L"", out, out_len, g_test_ini) > 0) {
        log("config: [%ls] %ls = %ls (trr_test.ini)", section, key, out);
    } else {
        GetPrivateProfileStringW(section, key, def, out, out_len, g_ini);
    }
    // Keep labels, key prompts and gameplay in sync for installations with the old default.
    if (out_len >= 6 && !_wcsicmp(section, L"dash") && !_wcsicmp(key, L"key") && dash_input::old_default(out))
        wcscpy_s(out, out_len, L"Shift");
}

void cfg_set_int(const wchar_t* section, const wchar_t* key, int value) {
    wchar_t buf[16];
    swprintf_s(buf, L"%d", value);
    if (!WritePrivateProfileStringW(section, key, buf, g_test_ini_on ? g_test_ini : g_ini)) log("config: could not write [%ls] %ls (%lu)", section, key, GetLastError());
}

void cfg_set_str(const wchar_t* section, const wchar_t* key, const wchar_t* value) {
    if (!WritePrivateProfileStringW(section, key, value, g_test_ini_on ? g_test_ini : g_ini)) log("config: could not write [%ls] %ls (%lu)", section, key, GetLastError());
}

const wchar_t* cfg_dir() { return g_dir; }

UINT cfg_vk(const wchar_t* section, const wchar_t* key, const wchar_t* def_name) {
    wchar_t buf[64];
    cfg_str(section, key, def_name, buf, 64);
    UINT vk = parse_vk(buf);
    if (!vk) {
        log("config: unrecognized key '%ls' for [%ls] %ls, using '%ls'", buf, section, key, def_name);
        vk = parse_vk(def_name);
    }
    return vk;
}

bool game_focused() {
    if (testctl::background_window()) return false;   // test commands own input even during a window transition
    HWND fg = GetForegroundWindow();
    if (!fg || editor_owns_window(fg) || fg == report::window().load()) return false;   // (typing into the editor's prompt is not playing)
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

static DWORD WINAPI beep_thread(LPVOID p) {
    Beep(static_cast<DWORD>(reinterpret_cast<uintptr_t>(p)), 70);
    return 0;
}

void beep_async(int freq_hz) {
    HANDLE t = CreateThread(nullptr, 0, beep_thread, reinterpret_cast<LPVOID>(static_cast<uintptr_t>(freq_hz)), 0, nullptr);
    if (t) CloseHandle(t);
}

}  // namespace trmod

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        trmod::init(self);
    } else if (reason == DLL_PROCESS_DETACH) {
        trmod::veh_rt::shutdown(reserved != nullptr);
    }
    return TRUE;
}
