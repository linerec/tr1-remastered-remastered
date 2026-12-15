// Offline test for trg_size.h: which buffer a .TRG of each size is read into, and the 23 bytes that replace LoadTRG's
// 64 MiB check, run for real: a small function around them in executable memory hands them the size and the FILE*
// as LoadTRG does (r14d, rbp), and the stub they call leads to a stand-in for the proxy's trg_buffer.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>

#include "../src/trg_size.h"

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

static int32_t g_seen_size = 0;
static void* g_seen_file = nullptr;
static void* g_give = nullptr;
static void* fake_buffer(int32_t size, void* file) {
    g_seen_size = size;
    g_seen_file = file;
    return g_give;
}

int main() {
    // which buffer
    check(trg::buffer_bytes(-1) == -1, "ftell failed (a file of 2 GiB or more): refused");
    check(trg::buffer_bytes(0) == -1, "an empty file: refused");
    check(trg::buffer_bytes(1) == 0 && trg::buffer_bytes(65612944) == 0 && trg::buffer_bytes(0x4000000) == 0,
          "up to 64 MiB (today's GYM.TRG, 65,612,944 bytes): the game's own buffer, as without TRR");
    check(trg::buffer_bytes(0x4000001) == 0x4100000, "64 MiB + 1: a buffer of its own, 65 MiB");
    check(trg::buffer_bytes(300000000) == 287 * 0x100000, "300 MB: 287 MiB");
    check(trg::buffer_bytes(0x7FFFFFFF) == 0x80000000LL, "2 GiB - 1: 2 GiB");
    bool chunks = true;   // LoadTRG reads (size - 1) / 1 MiB + 1 whole chunks of 1 MiB: they all fit
    for (int64_t s = 0x4000001; s <= 0x7FFFFFFF; s += 0x7FFFF) {
        const int64_t b = trg::buffer_bytes(static_cast<int32_t>(s));
        const int64_t n = (static_cast<uint32_t>(s - 1) >> 20) + 1;
        chunks = chunks && b >= n * trg::CHUNK && b < s + trg::CHUNK;
    }
    check(chunks, "every size over 64 MiB: room for all the chunks LoadTRG reads, less than 1 MiB more");

    // the patch, run
    uint8_t* blk = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!blk) { printf("no executable memory\n"); return 1; }
    memset(blk, 0xCC, 0x1000);
    static const uint8_t pro[] = {0x55,                     // push rbp
                                  0x41, 0x56,               // push r14
                                  0x48, 0x83, 0xEC, 0x28,   // sub rsp, 0x28
                                  0x41, 0x89, 0xCE,         // mov r14d, ecx (the size, as LoadTRG holds it)
                                  0x48, 0x89, 0xD5};        // mov rbp, rdx (the FILE*)
    static const uint8_t epi[] = {0x48, 0x83, 0xC4, 0x28, 0x41, 0x5E, 0x5D, 0xC3};
    static const uint8_t no[] = {0x48, 0xC7, 0xC0, 0xFF, 0xFF, 0xFF, 0xFF};   // mov rax, -1 (LoadTRG's return 0)
    memcpy(blk, pro, sizeof pro);
    uint8_t* const at = blk + sizeof pro;                     // where 0x93EB4 would be
    uint8_t* const back = at + trg::PATCH_LEN;                // 0x93ECB: mov rbx, rax and on
    uint8_t* const refuse = at + (trg::RVA_REFUSE - trg::RVA_SIZE_CHECK);
    uint8_t* const stub = blk + 0xE00;
    memcpy(back, epi, sizeof epi);
    memcpy(refuse, no, sizeof no);
    memcpy(refuse + sizeof no, epi, sizeof epi);
    void* fn = reinterpret_cast<void*>(&fake_buffer);
    stub[0] = 0x48; stub[1] = 0xB8;
    memcpy(stub + 2, &fn, 8);
    stub[10] = 0xFF; stub[11] = 0xE0;
    uint8_t code[trg::PATCH_LEN];
    check(trg::build_patch(reinterpret_cast<uintptr_t>(at), reinterpret_cast<uintptr_t>(stub), code), "patch built");
    check(!trg::build_patch(0x180093EB4ull, 0x180093EB4ull + 0x90000000ull, code) &&
              !trg::build_patch(0x280093EB4ull, 0x180093EB4ull, code),
          "a stub out of rel32 reach: no patch");
    trg::build_patch(reinterpret_cast<uintptr_t>(at), reinterpret_cast<uintptr_t>(stub), code);
    memcpy(at, code, trg::PATCH_LEN);
    FlushInstructionCache(GetCurrentProcess(), blk, 0x1000);
    int32_t jz;
    memcpy(&jz, at + 16, 4);
    check(at + 20 + jz == refuse && jz == 0x43D, "jz lands on LoadTRG's return 0 (0x94305)");
    check(at[20] == 0x90 && at[21] == 0x90 && at[22] == 0x90 && back[0] == epi[0], "ends at 0x93ECB with nops");

    using Run = void* (*)(int32_t size, void* file);
    const Run run = reinterpret_cast<Run>(blk);
    static char buffer[16];
    g_give = buffer;
    void* got = run(0x5000000, reinterpret_cast<void*>(0x1234567890ull));
    check(g_seen_size == 0x5000000 && g_seen_file == reinterpret_cast<void*>(0x1234567890ull),
          "trg_buffer gets the size (r14d) and the FILE* (rbp)");
    check(got == buffer, "its buffer comes back in rax and LoadTRG goes on reading");
    g_give = nullptr;
    got = run(-1, nullptr);
    check(g_seen_size == -1 && got == reinterpret_cast<void*>(-1ll), "a null buffer: LoadTRG returns 0");

    // the original bytes the proxy expects, for the record: cmp r14d, 0x4000000 / jg +0x444 / mov rcx, [rip] / call
    // [rcx + 0x30]
    check(trg::k_old[3] == 0 && trg::k_old[6] == 4 && trg::k_old[9] == 0x44 && trg::k_old[22] == trg::IFACE_SCRATCH &&
              trg::RVA_SIZE_CHECK + 13 + 0x444 == trg::RVA_REFUSE,
          "the 64 MiB check jumps to 0x94305 as the patch's jz does");

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
