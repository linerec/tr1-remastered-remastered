// Offline test for relief.cpp: made-up textures. A brick wall's joints become grooves and the bricks rise from them;
// wide dark stains, small pits and plain plaster do not; the map tiles across its edges like the texture.
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../src/relief.h"

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

constexpr int N = 512;   // the game's textures are 512 x 512
static uint32_t grey(int v) {
    v = v < 0 ? 0 : (v > 255 ? 255 : v);
    return 0xFF000000u | (v << 16) | (v << 8) | v;
}
// a little noise, as a real texture has (fixed seed)
static int noise() { return rand() % 13 - 6; }

// bricks 128 x 64 texels, joints 8 wide (dark), every other row shifted by half a brick
static bool joint(int x, int y) {
    const int row = y / 64;
    const int xs = (x + (row & 1) * 64) % N;
    return y % 64 < 8 || xs % 128 < 8;
}

int main() {
    srand(7);
    const int S = kReliefSize, f = N / S;
    std::vector<uint32_t> tex(N * N);
    std::vector<uint8_t> h(S * S);

    printf("bricks\n");
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) tex[y * N + x] = grey((joint(x, y) ? 60 : 170) + noise());
    float gr = relief_height(tex.data(), N, h.data());
    printf("  grooves %.1f%%\n", gr * 100);
    check(gr > 0.08f && gr < 0.3f, "the joints are grooves (about their share of the wall)");
    int low_joint = 0, joints = 0, high_mid = 0, mids = 0;
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            const int X = x * f, Y = y * f;
            const int row = Y / 64, xs = (X + (row & 1) * 64) % N;
            const bool in_joint = Y % 64 >= 2 && Y % 64 < 6;   // (the joint rows are 0 .. 7 of every 64)
            const bool mid = Y % 64 > 28 && Y % 64 < 44 && xs % 128 > 48 && xs % 128 < 88;
            if (in_joint) { ++joints; low_joint += h[y * S + x] < 40; }
            if (mid) { ++mids; high_mid += h[y * S + x] > 200; }
        }
    check(joints > 0 && low_joint > joints * 9 / 10, "the middle of the horizontal joints is at the bottom");
    check(mids > 0 && high_mid > mids * 9 / 10, "the middle of every brick is at the top");
    // tiling: the first and last columns / rows of the map are neighbours, as in the texture
    int jump = 0;
    for (int i = 0; i < S; ++i) {
        jump = abs(h[i * S] - h[i * S + S - 1]) > jump ? abs(h[i * S] - h[i * S + S - 1]) : jump;
    }
    check(jump < 120, "no cliff where the map wraps around (left edge to right edge)");

    printf("a grate (the bricks with see-through holes)\n");
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            if (x % 64 < 20 && y % 64 < 20) tex[y * N + x] &= 0x00FFFFFFu;
    gr = relief_height(tex.data(), N, h.data());
    check(gr == 0.0f && h[S / 2 * S + S / 2] == 255, "flat: its holes must not swim");

    printf("plain plaster\n");
    for (int i = 0; i < N * N; ++i) tex[i] = grey(150 + noise());
    gr = relief_height(tex.data(), N, h.data());
    printf("  grooves %.1f%%\n", gr * 100);
    check(gr < 0.01f, "no grooves");

    printf("plaster with a wide dark stain and small pits\n");
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            int v = 150 + noise();
            const int dx = x - 256, dy = y - 256;
            if (dx * dx + dy * dy < 90 * 90) v = 70 + noise();                 // a stain 180 texels across
            if ((x % 96) < 6 && (y % 80) < 6 && (dx * dx + dy * dy > 100 * 100)) v = 40;   // pits 6 x 6
            tex[y * N + x] = grey(v);
        }
    gr = relief_height(tex.data(), N, h.data());
    printf("  grooves %.1f%%\n", gr * 100);
    check(gr < 0.01f, "neither the stain nor the pits are grooves");
    check(h[(S / 2) * S + S / 2] > 160, "the middle of the stain is not sunk");

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
