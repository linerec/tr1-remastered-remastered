// Offline test for sha256.cpp against the FIPS 180-4 / NIST example vectors, plus a file hash.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>

#include "../src/sha256.h"

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
static std::string hex(const uint8_t* d) {
    static const char* k = "0123456789abcdef";
    std::string s;
    for (int i = 0; i < 32; ++i) { s += k[d[i] >> 4]; s += k[d[i] & 15]; }
    return s;
}
static std::string of(const std::string& m) {
    Sha256 s;
    uint8_t d[32];
    s.update(m.data(), m.size());
    s.finish(d);
    return hex(d);
}

int main() {
    printf("== SHA-256 ==\n");
    check(of("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "empty message");
    check(of("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "\"abc\"");
    check(of("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1", "448-bit message (padding spills into a second block)");
    {
        Sha256 s;
        uint8_t d[32];
        const std::string chunk(1000, 'a');
        for (int i = 0; i < 1000; ++i) s.update(chunk.data(), chunk.size());   // one million 'a', fed in uneven pieces
        s.finish(d);
        check(hex(d) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "one million 'a'");
    }
    {
        Sha256 s;
        uint8_t d[32];
        const std::string m = "The quick brown fox jumps over the lazy dog";
        for (char c : m) s.update(&c, 1);   // byte at a time
        s.finish(d);
        check(hex(d) == "d7a8fbb307d7809469ca9abcb0082e4f8d5651e46d3cdb762d02d0bf37c9e592", "fed one byte at a time");
    }

    printf("== file ==\n");
    wchar_t p[MAX_PATH];
    GetTempPathW(MAX_PATH, p);
    wcscat_s(p, L"trr_sha256_test.bin");
    {
        std::string big(200000, 'x');   // spans several read buffers' worth of blocks
        for (size_t i = 0; i < big.size(); ++i) big[i] = static_cast<char>(i * 7 + 3);
        HANDLE f = CreateFileW(p, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        DWORD w = 0;
        WriteFile(f, big.data(), static_cast<DWORD>(big.size()), &w, nullptr);
        CloseHandle(f);
        uint8_t d[32];
        check(sha256_file(p, d) && hex(d) == of(big), "sha256_file equals the in-memory hash");
        DeleteFileW(p);
        check(!sha256_file(p, d), "a missing file reports failure");
    }

    printf(g_fail ? "\nRESULT: FAIL (%d)\n" : "\nRESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
