// Offline test for snow_tracks.h: the shapes pressed into lying snow by tyres and soles.
#include <cmath>
#include <cstdio>

#include "../src/snow_tracks.h"

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
static bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

int main() {
    // a contact patch
    check(snowtracks::patch(0, 0, 74, 30).press == 1.f, "the middle of a tyre patch is pressed flat");
    check(snowtracks::patch(0, 0, 74, 30).rim == 0.f, "nothing is pushed up inside it");
    check(snowtracks::patch(0, 60, 74, 30).press == 0.f, "30 units beside it the snow is untouched");
    check(snowtracks::patch(0, 46, 74, 30).rim > 0.9f, "a ridge runs along its side");
    check(snowtracks::patch(200, 0, 74, 30).press == 0.f && snowtracks::patch(200, 0, 74, 30).rim == 0.f,
          "far ahead of it: nothing");
    const float a = snowtracks::patch(0, 28, 74, 30).press, b = snowtracks::patch(0, 36, 74, 30).press;
    check(a > b && b > 0.f && a <= 1.f, "its edge slopes");
    check(near(snowtracks::patch(10, 5, 27, 10).press, snowtracks::patch(-10, -5, 27, 10).press), "it is symmetric");
    // wheels: a car at the origin heading +z (dx 0, dz 1), half track 280, length 900
    float x[4], z[4];
    for (int i = 0; i < 4; ++i) snowtracks::wheel(i, 0, 0, 0, 1, 280, 900, x[i], z[i]);
    check(near(z[0], 306) && near(z[1], -306), "front and back wheels lie 0.34 of the length from the middle");
    check(near(x[0], 240.8f) && near(x[2], -240.8f), "left and right wheels lie 0.86 of the half track out");
    check(near(x[0], x[1]) && near(z[0], z[2]), "the four of them make a rectangle");
    // heading +x: the same rectangle turned
    snowtracks::wheel(0, 100, 200, 1, 0, 280, 900, x[0], z[0]);
    check(near(x[0], 406) && near(z[0], 200 - 240.8f), "turned with the vehicle and moved with it");
    // feet
    float lx, lz, rx, rz;
    snowtracks::foot(0, 0, 0, 0, 1, lx, lz);
    snowtracks::foot(1, 0, 0, 0, 1, rx, rz);
    check(near(lx, -17) && near(rx, 17) && near(lz, 0) && near(rz, 0), "prints fall left and right of the line in turn");
    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
