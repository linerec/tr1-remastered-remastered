// Offline test for testctl.h: the key names a `hold` takes, and the PNG it writes (checked byte by byte where the
// format fixes them; build\testctl_test.png is left for a viewer).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../src/testctl.h"

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

static uint32_t be32(const std::vector<uint8_t>& b, size_t at) {
    return static_cast<uint32_t>(b[at]) << 24 | b[at + 1] << 16 | b[at + 2] << 8 | b[at + 3];
}

int main() {
    uint32_t k = 0;
    check(testctl::parse_keys("fwd", k) && k == 1, "fwd = 1");
    check(testctl::parse_keys("fwd+jump", k) && k == 0x11, "fwd+jump = 0x11");
    check(testctl::parse_keys("action", k) && k == (0x40 | 0x2000000), "action: the classic and the Modern Controls bit");
    check(testctl::parse_keys("0x880", k) && k == 0x880, "a hex mask");
    check(!testctl::parse_keys("fwd+fly", k) && !testctl::parse_keys("", k) && !testctl::parse_keys("0xZZ", k),
          "unknown names, nothing, bad hex: refused");

    const int w = 300, h = 250;   // 300 * 4 + 1 = 1201 bytes a row: several stored blocks of 65535
    std::vector<uint8_t> px(static_cast<size_t>(w) * h * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint8_t* p = &px[(static_cast<size_t>(y) * w + x) * 4];
            p[0] = static_cast<uint8_t>(x); p[1] = static_cast<uint8_t>(y); p[2] = 128; p[3] = 255;
        }
    std::vector<uint8_t> png;
    testctl::png_encode(w, h, px.data(), png);
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    check(png.size() > 8 && memcmp(png.data(), sig, 8) == 0, "PNG signature");
    check(be32(png, 8) == 13 && memcmp(&png[12], "IHDR", 4) == 0 && be32(png, 16) == w && be32(png, 20) == h &&
              png[24] == 8 && png[25] == 6,
          "IHDR: 300 x 250, 8-bit RGBA");
    const size_t idat = 8 + 25;
    const size_t raw = static_cast<size_t>(h) * (w * 4 + 1), blocks = (raw + 65534) / 65535;
    check(memcmp(&png[idat + 4], "IDAT", 4) == 0 && be32(png, idat) == 2 + raw + blocks * 5 + 4,
          "IDAT: zlib header, the rows in stored blocks, adler32");
    check(png.size() == idat + 12 + be32(png, idat) + 12 && memcmp(&png[png.size() - 8], "IEND", 4) == 0, "IEND last");
    FILE* f = nullptr;
    if (fopen_s(&f, "build\\testctl_test.png", "wb") == 0 && f) {
        fwrite(png.data(), 1, png.size(), f);
        fclose(f);
    }
    printf(g_fail ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
