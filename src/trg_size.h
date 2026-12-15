// A level's HD geometry file (<LEVEL>.TRG) up to 2 GiB - 1 instead of 64 MiB (proxy.cpp trg_size_patch()).
//
// tomb1_orig.dll LoadTRG (0x93DD0) takes the file's size from ftell, refuses anything over 64 MiB (`cmp r14d,
// 0x4000000; jg` at 0x93EB4: it returns 0 and the level is drawn from the classic rooms with <LEVEL>.TEX instead,
// which has no sky room: a black sky and no sea in Lara's Home), and reads the file into the buffer the exe hands
// out through its interface table, +0x30. That buffer is a static 64 MiB array in tomb123.exe (RVA 0x269F230); the
// next 64 MiB (+0x38, 0x669F230) hold the sounds of MAIN.SFX for the whole session, the 32 MiB after that the level
// memory pool (+0x28, 0xA69F230). So the 64 MiB check is real: a bigger file would overwrite the sounds.
//
// Past the file buffer nothing has a smaller limit: the geometry goes to the GPU through the exe's +0x180 (0x10210:
// glBufferData of nidx * 4 and nvert * 20 bytes, both counted in int32, 32-bit indices), and is drawn through +0x170
// (0xFBF0: glDrawElements with a 32-bit byte offset). The file size itself is a 32-bit ftell. So with its own
// buffer for a big file LoadTRG takes up to 2 GiB - 1: up to 536,870,911 indices and 107,374,182 vertices.
//
// The patch: the size check and the buffer fetch (23 bytes at 0x93EB4) become a call to trg_buffer(size, file),
// which gives files up to 64 MiB the game's own buffer as before and bigger ones a buffer of their own (freed when
// LoadTRG returns), and returns null to refuse a file (then LoadTRG returns 0 as for a too big file before).
#pragma once
#include <cstdint>
#include <cstring>

namespace trmod {
namespace trg {

constexpr uint32_t RVA_LOAD = 0x93DD0;          // D: int LoadTRG(const char* level): <level>.TRG, 1 = loaded
constexpr uint32_t RVA_LOAD_CALL = 0x971D4;     // D: its only call (E8 rel32), in the level loader 0x97180
constexpr uint32_t RVA_SIZE_CHECK = 0x93EB4;    // D: the 23 bytes replaced (see k_old)
constexpr uint32_t RVA_REFUSE = 0x94305;        // D: LoadTRG's `xor eax, eax`: return 0
constexpr uint32_t RVA_FCLOSE = 0xA8A40;        // D: the DLL's own fclose (LoadTRG closes the file with it)
constexpr uint32_t RVA_POOL_USED = 0x3C7900;    // D: int32 bytes of the level memory pool in use
constexpr uint32_t RVA_POOL_LEFT = 0x3E9F0C;    // D: int32 bytes left in it (32 MiB at each level start)
constexpr uint32_t IFACE_SCRATCH = 0x30;        // the exe's interface table: void* scratch() (64 MiB)

// tomb123.exe, Steam build 25209630: the build whose buffers and GL upload are described above.
constexpr uint32_t EXE_TIMESTAMP = 0x6AA156AA;
constexpr uint32_t EXE_IMAGE_SIZE = 0xC973000;

constexpr int32_t GAME_BUFFER = 0x4000000;      // the exe's own buffer: what LoadTRG took before
constexpr int64_t CHUNK = 0x100000;             // LoadTRG reads whole 1 MiB chunks: (size - 1) / 1 MiB + 1 of them
constexpr size_t PATCH_LEN = 23;

// at 0x93EB4: cmp r14d, 0x4000000 / jg 0x94305 / mov rcx, [rip -> iface table] / call [rcx + 0x30]
constexpr uint8_t k_old[PATCH_LEN] = {0x41, 0x81, 0xFE, 0x00, 0x00, 0x00, 0x04, 0x0F, 0x8F, 0x44, 0x04, 0x00,
                                      0x00, 0x48, 0x8B, 0x0D, 0xA8, 0xCE, 0x38, 0x00, 0xFF, 0x51, 0x30};

// The buffer a file of `size` bytes (ftell's value: -1 when it does not fit 32 bits) is read into: 0 = the game's
// own (as without TRR), -1 = none (refuse it), otherwise the bytes of one of its own: whole chunks, as read.
inline int64_t buffer_bytes(int32_t size) {
    if (size <= 0) return -1;
    if (size <= GAME_BUFFER) return 0;
    return ((static_cast<int64_t>(size) - 1) / CHUNK + 1) * CHUNK;
}

// The 23 bytes at `at` (where RVA_SIZE_CHECK is in memory) after the patch; `stub` jumps on to trg_buffer and must be
// within +-2 GB:
//   mov ecx, r14d ; mov rdx, rbp ; call stub ; test rax, rax ; jz RVA_REFUSE ; nop x3
// (r14d holds the size, rbp the FILE*; rbx takes rax after the patch as before.)
inline bool build_patch(uintptr_t at, uintptr_t stub, uint8_t out[PATCH_LEN]) {
    const int64_t call = static_cast<int64_t>(stub) - static_cast<int64_t>(at + 11);
    if (call > INT32_MAX || call < INT32_MIN) return false;
    const int32_t c = static_cast<int32_t>(call);
    const int32_t j = static_cast<int32_t>(RVA_REFUSE - (RVA_SIZE_CHECK + 20));
    const uint8_t code[PATCH_LEN] = {0x44, 0x89, 0xF1,                                   // mov ecx, r14d
                                     0x48, 0x89, 0xEA,                                   // mov rdx, rbp
                                     0xE8, 0, 0, 0, 0,                                   // call stub
                                     0x48, 0x85, 0xC0,                                   // test rax, rax
                                     0x0F, 0x84, 0, 0, 0, 0,                             // jz refuse
                                     0x90, 0x90, 0x90};
    memcpy(out, code, PATCH_LEN);
    memcpy(out + 7, &c, 4);
    memcpy(out + 16, &j, 4);
    return true;
}

}  // namespace trg
}  // namespace trmod
