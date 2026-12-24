// Offline test for land_tiles.h: every triangle is there once, and none that a point of the picture could show is left out.
#include "../src/land_tiles.h"
#include <cstdio>
#include <cstring>
#include <random>
#include <set>
using namespace trmod;
static int bad = 0;
static void check(bool ok, const char* what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
int main() {
    const unsigned W = 95, H = 143;
    std::mt19937 dice(7);
    std::uniform_real_distribution<float> any(0, 1);
    std::vector<float> y(W * H);
    for (unsigned i = 0; i < W * H; ++i) y[i] = 4000 * std::sin(i % W * .11f) * std::cos(i / W * .07f) + 900 * any(dice);
    const auto at = [&](unsigned i, float* q) { q[0] = float(i % W) * 2048; q[1] = y[i]; q[2] = float(i / W) * 2048; };
    std::vector<unsigned> idx;
    std::vector<land::Tile> t;
    land::tiles(W, H, 24, at, idx, t);
    std::set<std::vector<unsigned>> all, plain;
    for (size_t i = 0; i < idx.size(); i += 3) all.insert({idx[i], idx[i + 1], idx[i + 2]});
    for (unsigned p = W; p < W * H; ++p) if (p % W) { plain.insert({p - W - 1, p - W, p}); plain.insert({p - W - 1, p, p - 1}); }
    check(all == plain && idx.size() == plain.size() * 3, "the same triangles as before, each once");
    unsigned sum = 0;
    bool dense = true;
    for (const auto& q : t) { dense &= q.first == sum; sum += q.count; }
    check(dense && sum == idx.size(), "the squares lie one after another");
    size_t drawn = 0, shown = 0, missed = 0, looks = 400;
    for (size_t n = 0; n < looks; ++n) {
        const float a = any(dice) * 6.283f, b = (any(dice) - .5f) * 1.6f, eye[3] = {any(dice) * W * 2048, -3000 - 20000 * any(dice), any(dice) * H * 2048};
        const float f[3] = {std::sin(a) * std::cos(b), std::sin(b), std::cos(a) * std::cos(b)}, r[3] = {std::cos(a), 0, -std::sin(a)};
        const float u[3] = {f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0]};
        float view[16] = {}, proj[16] = {};
        for (int k = 0; k < 3; ++k) { view[k] = r[k]; view[4 + k] = u[k]; view[8 + k] = -f[k]; view[4 * k + 3] = eye[k]; }
        const float tall = 1 / std::tan(.54f), zn = 32, zf = 3e6f;
        proj[0] = tall * 9 / 16 * (n % 3 ? 1.f : -1.f); proj[5] = n % 5 ? tall : -tall; proj[10] = -(zf + zn) / (zf - zn); proj[11] = -1; proj[14] = -2 * zf * zn / (zf - zn);
        std::vector<land::Run> runs;
        land::seen(t, view, proj, runs);
        std::vector<bool> on(idx.size() / 3, false);
        for (const auto& q : runs) { drawn += q.count / 3; for (unsigned i = q.first / 3; i < (q.first + q.count) / 3; ++i) on[i] = true; }
        for (size_t i = 0; i < idx.size() / 3; ++i) {
            float mid[3] = {};
            for (int c = 0; c < 3; ++c) { float q[3]; at(idx[3 * i + c], q); for (int k = 0; k < 3; ++k) mid[k] += (q[k] - eye[k]) / 3; }
            const float x = mid[0] * r[0] + mid[1] * r[1] + mid[2] * r[2], v = mid[0] * u[0] + mid[1] * u[1] + mid[2] * u[2], z = mid[0] * f[0] + mid[1] * f[1] + mid[2] * f[2];
            if (z < zn || std::fabs(x * proj[0]) > z || std::fabs(v * proj[5]) > z) continue;
            ++shown;
            missed += !on[i];
        }
    }
    printf("     %zu looks: %.1f %% of the sheet drawn, %.1f %% in the picture, %zu missed\n", looks, 100. * drawn / looks / (idx.size() / 3), 100. * shown / looks / (idx.size() / 3), missed);
    check(!missed, "nothing in the picture is missing");
    check(drawn < looks * (idx.size() / 3) / 2, "less than half of it is drawn");
    printf(bad ? "%d FAILED\n" : "land tiles: all right\n", bad);
    return bad;
}
