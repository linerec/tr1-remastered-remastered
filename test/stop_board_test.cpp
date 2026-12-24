// The number on a bus stop's flag (stop_board.h): is it the right way round for whoever comes along the road, does it stay on
// its plate, and can one tell the figures apart from a good way off. PICTURE=file.ppm: what one sees.
#define _CRT_SECURE_NO_WARNINGS
#include "../src/stop_board.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
using namespace trmod;
using kit::V3;
static int bad = 0;
static void must(bool ok, const char* what) { printf("  %s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }

struct View { int w, h; std::vector<uint32_t> px; std::vector<float> z; };
// Seen from far away along `way` (the town's axes: x east, y up, z north; right of somebody who looks north is east).
static void draw(View& v, const kit::Mesh& m, const kit::Mat& at, V3 mid, V3 way, float units) {
    const V3 right{way.z, 0, -way.x};
    for (size_t k = 0; k + 2 < m.i.size(); k += 3) {
        float x[3], y[3], z[3];
        for (int j = 0; j < 3; ++j) {
            const auto& q = m.v[m.i[k + size_t(j)]].p;
            const V3 p = at({q[0], q[1], q[2]}) - mid;
            x[j] = float(v.w) * .5f + dot(p, right) / units; y[j] = float(v.h) * .5f - p.y / units; z[j] = dot(p, way);
        }
        const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
        if (std::fabs(area) < 1e-6f) continue;
        const auto& c = m.v[m.i[k]].c;
        for (int b = 0; b < v.h; ++b) for (int a = 0; a < v.w; ++a) {
            const float px = float(a) + .5f, py = float(b) + .5f;
            const float s = ((x[1] - px) * (y[2] - py) - (x[2] - px) * (y[1] - py)) / area, t = ((x[2] - px) * (y[0] - py) - (x[0] - px) * (y[2] - py)) / area, u = 1 - s - t;
            if (s < 0 || t < 0 || u < 0) continue;
            const float d = s * z[0] + t * z[1] + u * z[2];
            float& was = v.z[size_t(b * v.w + a)];
            if (d >= was) continue;
            was = d;
            v.px[size_t(b * v.w + a)] = uint32_t(c[0]) << 16 | uint32_t(c[1]) << 8 | c[2];
        }
    }
}
static View sees(const uint8_t* no, int n, float yaw, bool against, int size, float units) {
    View v{size, size, std::vector<uint32_t>(size_t(size * size), 0x88AACC), std::vector<float>(size_t(size * size), 1e9f)};
    const V3 mid = stopboard::middle(yaw), way = V3{std::sin(yaw), 0, std::cos(yaw)} * (against ? -1.f : 1.f);
    kit::Mat to = stopboard::face(yaw, 0);
    to.t = mid;
    draw(v, stopboard::plate(), to, mid, way, units);
    for (const auto& g : stopboard::layout(no, n)) for (int side = 0; side < 2; ++side) {
        kit::Mat f = stopboard::face(yaw, side);
        f.t = mid;
        draw(v, stopboard::figure(g.figure), f * kit::move({g.x, g.y, stopboard::kOut + 2}) * kit::scale(g.size, g.size, 1), mid, way, units);
    }
    return v;
}

int main() {
    const uint8_t nine[1] = {9};
    bool left = true, same = true;
    for (float yaw : {0.f, .7f, 1.9f, -2.4f}) {
        const View a = sees(nine, 1, yaw, false, 90, 3.6f), b = sees(nine, 1, yaw, true, 90, 3.6f);
        // A 9: its stem is at the right, its ring above. Left below there is nothing.
        int r[4] = {};
        for (int j = 0; j < 90; ++j) for (int i = 0; i < 90; ++i) if (a.px[size_t(j * 90 + i)] == stopboard::kInk) ++r[(j > 45) * 2 + (i > 45)];
        left &= r[3] > 2 * r[2] && r[0] + r[1] > r[2] + r[3] && r[0] > 40;
        int other = 0;                                      // (a point at an edge may fall to either side)
        for (size_t k = 0; k < a.px.size(); ++k) other += a.px[k] != b.px[k];
        same &= other < 200;
        if (std::getenv("LOUD")) printf("  yaw %.1f: %d %d %d %d, %d points otherwise from behind\n", yaw, r[0], r[1], r[2], r[3], other);
    }
    must(left, "a 9 reads as a 9 for whoever comes along the road, whichever way it goes");
    must(same, "and the same from behind");
    // Everything stays on the cream.
    bool in = true;
    for (int set = 0; set < 60; ++set) {
        const uint8_t no[4] = {uint8_t(1 + set * 7 % 99), uint8_t(1 + set * 13 % 120), uint8_t(1 + set * 29 % 99), 8};
        for (const auto& g : stopboard::layout(no, 1 + set % 4)) {
            const float e = .07f * g.size, x = stopboard::kHalf - 14, y = stopboard::kHalfUp - 14;       // a point or a corner stands out by that much
            in &= g.x - e >= -x && g.x + stopboard::kWide * g.size + e <= x && g.y - e >= -y && g.y + g.size + e <= y;
        }
    }
    for (int d = 0; d < 10; ++d) {
        float lo[2] = {9, 9}, hi[2] = {-9, -9};
        for (const auto& q : stopboard::figure(d).v) for (int k = 0; k < 2; ++k) { lo[k] = (std::min)(lo[k], q.p[k]); hi[k] = (std::max)(hi[k], q.p[k]); }
        const bool fits = lo[0] > -.07f && hi[0] < stopboard::kWide + .07f && lo[1] > -.07f && hi[1] < 1.07f;
        if (!fits || std::getenv("LOUD")) printf("  %d: %.3f to %.3f, %.3f to %.3f up\n", d, lo[0], hi[0], lo[1], hi[1]);
        in &= fits;
    }
    must(in, "all numbers stay on their plate");
    // 45 m away in a picture 1080 high with 60 degrees: 21 units a point. No two figures look alike.
    float least = 1e9f;
    int who[2] = {};
    std::vector<View> f;
    for (int d = 0; d < 10; ++d) { const uint8_t no[1] = {uint8_t(d ? d : 10)}; f.push_back(sees(no, 1, .3f, false, 14, 21)); }
    for (int a = 1; a < 10; ++a) for (int b = 1; b < a; ++b) {
        float apart = 0;
        for (size_t k = 0; k < f[0].px.size(); ++k) apart += float(f[size_t(a)].px[k] != f[size_t(b)].px[k]);
        if (apart < least) { least = apart; who[0] = a; who[1] = b; }
    }
    char text[160];
    snprintf(text, sizeof text, "45 m away the two most alike, %d and %d, differ in %.0f points of the picture", who[0], who[1], least);
    must(least >= 6, text);
    if (const char* path = std::getenv("PICTURE")) {
        std::ofstream o(path, std::ios::binary);
        o << "P6\n1600 640\n255\n";
        std::vector<uint32_t> all(1600 * 640, 0x88AACC);
        const auto put = [&](const View& v, int x, int y) { for (int j = 0; j < v.h; ++j) for (int i = 0; i < v.w; ++i) all[size_t((y + j) * 1600 + x + i)] = v.px[size_t(j * v.w + i)]; };
        for (int d = 0; d < 10; ++d) { const uint8_t no[1] = {uint8_t(d ? d : 10)}; put(sees(no, 1, .3f, false, 155, 2.1f), (d % 10) * 160, 0); }
        const uint8_t a[4] = {9, 4, 12, 27};
        for (int n = 1; n < 5; ++n) put(sees(a, n, .3f, n % 2 != 0, 380, .85f), (n - 1) * 400, 200);
        for (uint32_t c : all) { const char q[3] = {char(c >> 16), char(c >> 8), char(c)}; o.write(q, 3); }
    }
    printf("RESULT %s\n", bad ? "FAIL" : "PASS");
    return bad != 0;
}
