// Pre-flight check without launching the game: loads the proxy + original tomb1 DLL from a
// directory and verifies that (1) the export forwarders resolve to the original, and
// (2) the `call LaraControl` site now goes through a trampoline into the proxy's hook.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) { printf("usage: harness <dir with tomb1.dll + tomb1_orig.dll>\n"); return 2; }
    wchar_t p[MAX_PATH];
    swprintf_s(p, L"%s\\tomb1.dll", argv[1]);
    HMODULE proxy = LoadLibraryW(p);
    printf("LoadLibrary(proxy): %p (err %lu)\n", (void*)proxy, proxy ? 0 : GetLastError());
    check(proxy != nullptr, "proxy DLL loads");
    if (!proxy) return 1;
    HMODULE orig = GetModuleHandleW(L"tomb1_orig.dll");
    check(orig != nullptr, "proxy loaded tomb1_orig.dll");
    if (!orig) return 1;

    // Each export ends in a stub `jmp qword ptr [rip+disp32]` (FF 25) through a pointer that
    // DllMain filled with the original function's address.
    auto stub_target = [](FARPROC f, bool prepares_home = false) -> void* {
        uint8_t* b = (uint8_t*)f;
        if (b[0] == 0xE9) { int32_t r; memcpy(&r, b + 1, 4); b = b + 5 + r; }  // skip incremental-link thunk
        if (prepares_home) {
            // The call is outside DllMain. Require the paired 0x88 byte
            // stack adjustment before following the original tail jump.
            if (memcmp(b, "\x48\x81\xec\x88\0\0\0", 7) || b[0x2f] != 0xe8 ||
                memcmp(b+0x5c, "\x48\x81\xc4\x88\0\0\0", 7)) return nullptr;
            b += 0x63;
        }
        if (b[0] != 0xFF || b[1] != 0x25) return nullptr;
        int32_t d; memcpy(&d, b + 2, 4);
        return *(void**)(b + 6 + d);
    };
    check(stub_target(GetProcAddress(proxy, "run"), true) == (void*)GetProcAddress(orig, "run"),
          "export 'run' jumps to the original's run");
    check(stub_target(GetProcAddress(proxy, "patchSaveIfNeeded")) == (void*)GetProcAddress(orig, "patchSaveIfNeeded"),
          "export 'patchSaveIfNeeded' jumps to the original's");

    uint8_t* base = (uint8_t*)orig;
    uint8_t* site = base + 0x90CE;
    check(site[0] == 0xE8, "call site still an E8 call");
    int32_t rel; memcpy(&rel, site + 1, 4);
    uint8_t* target = site + 5 + rel;

    if (argc >= 3 && wcscmp(argv[2], L"refuse") == 0) {
        // tomb1_orig.dll here is not the supported build (one byte appended): the proxy must forward the exports and
        // leave every byte of the game code alone.
        check(target == base + 0x299D0, "refused: the call still goes straight to LaraControl");
        static const uint8_t look_orig[5] = {0x48, 0x89, 0x5C, 0x24, 0x08};
        check(memcmp(base + 0x74A40, look_orig, 5) == 0, "refused: LookAt entry untouched");
        check(base[0x29440] == 0x40 && base[0x137D0] == 0x40, "refused: FireWeapon and DrawLara entries untouched");
        check(memcmp(base + 0x2A15A, "\xFF\x90\x88\x02\x00\x00", 6) == 0 && base[0x174C0] == 0x48,
              "refused: sound reverb call and level loop untouched");
        check(memcmp(base + 0x93EB4, "\x41\x81\xFE\x00\x00\x00\x04", 7) == 0 && memcmp(base + 0x971D4, "\xE8\xF7\xCB\xFF\xFF", 5) == 0,
              "refused: LoadTRG's 64 MiB check and its call untouched");
        printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
        return g_fail ? 1 : 0;
    }

    check(target != base + 0x299D0, "call no longer goes straight to LaraControl");
    check(target[0] == 0x48 && target[1] == 0xB8 && target[10] == 0xFF && target[11] == 0xE0,
          "call goes to a mov rax,imm64 / jmp rax trampoline");
    uint64_t imm; memcpy(&imm, target + 2, 8);
    MODULEINFO mi{};
    GetModuleInformation(GetCurrentProcess(), proxy, &mi, sizeof(mi));
    uint8_t* pb = (uint8_t*)mi.lpBaseOfDll;
    check((uint8_t*)imm >= pb && (uint8_t*)imm < pb + mi.SizeOfImage, "trampoline target lies inside the proxy DLL");
    uint8_t* reverb = base + 0x2A15A;
    bool sound_call = reverb[0] == 0xE8 && reverb[5] == 0x90;
    if (sound_call) {
        int32_t relative; memcpy(&relative, reverb + 1, 4);
        uint8_t* stub = reverb + 5 + relative;
        uint64_t hook; memcpy(&hook, stub + 2, 8);
        sound_call = stub[0] == 0x48 && stub[1] == 0xB8 && stub[10] == 0xFF && stub[11] == 0xE0 &&
                     (uint8_t*)hook >= pb && (uint8_t*)hook < pb + mi.SizeOfImage;
    }
    check(sound_call, "sound reverb indirect call replaced by checked call into proxy");
    // The .TRG size patch needs tomb123.exe (its buffers and GL upload): in this harness.exe it must stay off.
    check(memcmp(base + 0x93EB4, "\x41\x81\xFE\x00\x00\x00\x04", 7) == 0 && memcmp(base + 0x971D4, "\xE8\xF7\xCB\xFF\xFF", 5) == 0,
          "LoadTRG's 64 MiB check left alone outside tomb123.exe");
    printf("  orig=%p proxy=%p hook=%p trampoline=%p\n", (void*)base, (void*)pb, (void*)imm, (void*)target);

    // LookAt entry hook (camera): entry is now `jmp rel32` to a stub that jumps into the proxy,
    // and the trampoline right before the stub replays the 5 stolen bytes and jumps back.
    uint8_t* look = base + 0x74A40;
    check(look[0] == 0xE9, "LookAt entry patched with jmp rel32");
    int32_t lr; memcpy(&lr, look + 1, 4);
    uint8_t* lstub = look + 5 + lr;
    check(lstub[0] == 0x48 && lstub[1] == 0xB8 && lstub[10] == 0xFF && lstub[11] == 0xE0, "LookAt stub is mov rax,imm64 / jmp rax");
    uint64_t limm; memcpy(&limm, lstub + 2, 8);
    check((uint8_t*)limm >= pb && (uint8_t*)limm < pb + mi.SizeOfImage, "LookAt stub target lies inside the proxy DLL");
    uint8_t* ltramp = lstub - 32;
    static const uint8_t stolen[5] = {0x48, 0x89, 0x5C, 0x24, 0x08};
    check(memcmp(ltramp, stolen, 5) == 0, "LookAt trampoline replays the stolen instruction");
    uint64_t lback; memcpy(&lback, ltramp + 7, 8);
    check((uint8_t*)lback == look + 5 && ltramp[5] == 0x48 && ltramp[6] == 0xB8 && ltramp[15] == 0xFF && ltramp[16] == 0xE0,
          "LookAt trampoline jumps back to entry+5");
    check(memcmp(look + 5, "\x48\x89\x74\x24\x10", 5) == 0, "rest of LookAt prologue untouched");

    // DrawLara entry hook (facing split body): 6 stolen bytes (push rbx; sub rsp,40h), so entry+5 becomes a nop.
    uint8_t* dl = base + 0x137D0;
    check(dl[0] == 0xE9 && dl[5] == 0x90, "DrawLara entry patched with jmp rel32 + nop");
    int32_t dr; memcpy(&dr, dl + 1, 4);
    uint8_t* dstub = dl + 5 + dr;
    check(dstub[0] == 0x48 && dstub[1] == 0xB8 && dstub[10] == 0xFF && dstub[11] == 0xE0, "DrawLara stub is mov rax,imm64 / jmp rax");
    uint64_t dimm; memcpy(&dimm, dstub + 2, 8);
    check((uint8_t*)dimm >= pb && (uint8_t*)dimm < pb + mi.SizeOfImage, "DrawLara stub target lies inside the proxy DLL");
    uint8_t* dtramp = dstub - 32;
    static const uint8_t dstolen[6] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40};
    check(memcmp(dtramp, dstolen, 6) == 0, "DrawLara trampoline replays the stolen instructions");
    uint64_t dback; memcpy(&dback, dtramp + 8, 8);
    check((uint8_t*)dback == dl + 6 && dtramp[6] == 0x48 && dtramp[7] == 0xB8 && dtramp[16] == 0xFF && dtramp[17] == 0xE0,
          "DrawLara trampoline jumps back to entry+6");
    check(dl[6] == 0x8B && dl[7] == 0x05, "rest of DrawLara untouched");

    // Fireproof entry hooks: LavaBurn (5 stolen), flame control (8), lava drop control (5).
    struct Entry { uint32_t rva; size_t stolen; const char* name; uint8_t bytes[12]; };
    static const Entry entries[] = {
        {0x174C0, 5, "sound level loop (restore acoustics at exit)", {0x48, 0x89, 0x5C, 0x24, 0x08}},
        {0x48120, 5, "LavaBurn", {0x48, 0x89, 0x4C, 0x24, 0x08}},
        {0x47B60, 8, "flame control", {0x40, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x30}},
        {0x48470, 5, "lava drop control", {0x48, 0x89, 0x5C, 0x24, 0x10}},
        {0x289B0, 7, "LaraTargetInfo (modern aiming)", {0x40, 0x55, 0x41, 0x55, 0x48, 0x8B, 0xEC}},
        {0x28BE0, 5, "LaraGetNewTarget (modern aiming)", {0x48, 0x89, 0x4C, 0x24, 0x08}},
        {0x266A0, 10, "TestLaraSlide (no slide)", {0x40, 0x53, 0x44, 0x0F, 0xBE, 0x9A, 0x88, 0x00, 0x00, 0x00}},
        {0x6890, 5, "GetCollisionInfo (no slide)", {0x40, 0x53, 0x55, 0x56, 0x57}},
        {0x43E60, 8, "GetSpheres (hit mesh)", {0x40, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x68}},
        {0x29440, 6, "FireWeapon (hits, headshots)", {0x40, 0x55, 0x53, 0x57, 0x41, 0x54}},
        {0x4DAD0, 5, "ControlBodyPart (flying heads)", {0x48, 0x89, 0x5C, 0x24, 0x10}},
        {0x1F20, 8, "AIInfo (fair combat: notice)", {0x40, 0x53, 0x55, 0x57, 0x48, 0x83, 0xEC, 0x20}},
        {0x32A0, 10, "CreatureAnimation (fair combat: movement)", {0x66, 0x89, 0x54, 0x24, 0x10, 0x66, 0x89, 0x4C, 0x24, 0x08}},
        {0x35050, 6, "ShotLara (fair combat: ranged)", {0x66, 0x44, 0x89, 0x4C, 0x24, 0x20}},
        {0x5AEF0, 9, "DamageLara (fair combat: grace)", {0x40, 0x53, 0x56, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20}},
        {0x8CF0, 5, "control phase (weapon wheel: slow motion)", {0x48, 0x89, 0x5C, 0x24, 0x08}},
        {0x8750, 5, "hotkeys (weapon wheel: the choice)", {0x48, 0x89, 0x5C, 0x24, 0x10}},
    };
    for (const Entry& e : entries) {
        char what[256];
        uint8_t* fn = base + e.rva;
        int32_t erel; memcpy(&erel, fn + 1, 4);
        uint8_t* stub = fn + 5 + erel;
        uint64_t etarget; memcpy(&etarget, stub + 2, 8);
        uint8_t* tramp = stub - 32;
        uint64_t back; memcpy(&back, tramp + e.stolen + 2, 8);
        bool nops = true;
        for (size_t i = 5; i < e.stolen; ++i) nops = nops && fn[i] == 0x90;
        sprintf_s(what, "%s: jmp to a stub into the proxy, trampoline replays %zu bytes and jumps back", e.name, e.stolen);
        check(fn[0] == 0xE9 && nops && stub[0] == 0x48 && stub[1] == 0xB8 && (uint8_t*)etarget >= pb &&
                  (uint8_t*)etarget < pb + mi.SizeOfImage && memcmp(tramp, e.bytes, e.stolen) == 0 &&
                  (uint8_t*)back == fn + e.stolen,
              what);
    }

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
