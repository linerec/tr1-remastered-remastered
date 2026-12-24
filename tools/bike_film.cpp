// bike_film OUT_DIR: the motorbike's own engine (src/engine_voice.cpp) in what the films ask of it: raw runs, one WAV each; laras_home/films/bike.py
// does the rest (distance, speed past the lens, a canyon's walls). A run is points of time, revolutions, throttle.
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../src/engine_voice.h"

using namespace trmod;
struct Point { float t, rpm, load; };
struct Run { const char* name; std::vector<Point> p; float off = 1e9f; };        // off: when the engine is switched off
int main(int n, char** a) {
    if (n < 2) return 1;
    const std::vector<Run> runs = {
        {"wakes", {{0, 700, .4f}, {.25f, 2300, .7f}, {.7f, 3000, .35f}, {1.2f, 1500, 0}, {2.f, 1150, 0}, {2.6f, 3600, .8f}, {3.2f, 1500, 0}, {4.5f, 1080, 0}}},
        {"idle", {{0, 1060, 0}, {14, 1060, 0}}},
        {"full", {{0, 5450, .95f}, {4, 5600, 1}, {8, 5380, .92f}, {12, 5560, 1}, {16, 5450, .95f}}},
        {"cruise", {{0, 3700, .55f}, {5, 3850, .6f}, {10, 3650, .5f}, {16, 3700, .55f}}},
        {"air", {{0, 5400, 1}, {.12f, 6600, .55f}, {1.f, 6750, .4f}, {1.2f, 6700, .4f}}},
        {"lands", {{0, 6500, .3f}, {.06f, 4300, .8f}, {.4f, 4700, 1}, {1.8f, 5500, 1}, {2.4f, 5600, 1}}},
        {"brakes", {{0, 5300, .3f}, {.3f, 4700, 0}, {1.0f, 3100, 0}, {1.12f, 4000, .25f}, {1.8f, 2300, 0}, {2.4f, 1300, 0}, {3.4f, 1080, 0}}},
        {"off", {{0, 1060, 0}, {.8f, 1060, 0}, {1.5f, 1000, 0}}, .8f},
        {"away", {{0, 4300, .8f}, {1.4f, 5500, 1}, {1.6f, 4200, .3f}, {1.8f, 4300, .9f}, {4.2f, 5600, 1}, {4.4f, 4400, .3f}, {4.6f, 4500, .9f}, {9, 5500, .95f}, {12, 5500, .9f}}},
    };
    for (const Run& r : runs) {
        EngineVoice voice;
        EngineSound e;
        e.on = true;
        const float seconds = r.p.back().t;
        std::vector<int16_t> out;
        for (size_t at = 0; at < size_t(seconds * 44100); at += 441) {
            const float t = float(at) / 44100;
            size_t k = 1;
            while (k + 1 < r.p.size() && r.p[k].t < t) ++k;
            const Point &p = r.p[k - 1], &q = r.p[k];
            const float f = q.t > p.t ? (t - p.t) / (q.t - p.t) : 1;
            e.rpm = p.rpm + (q.rpm - p.rpm) * f; e.load = p.load + (q.load - p.load) * f; e.on = t < r.off;
            float l[441] = {}, right[441] = {};
            voice.render(l, right, 441, e);
            for (float x : l) out.push_back(int16_t(x < -32000 ? -32000 : x > 32000 ? 32000 : x));
        }
        FILE* f = nullptr;
        fopen_s(&f, (std::string(a[1]) + "/" + r.name + ".wav").c_str(), "wb");
        if (!f) return 1;
        const uint32_t m = uint32_t(out.size() * 2), h[11] = {0x46464952, 36 + m, 0x45564157, 0x20746D66, 16, 1 | 1 << 16, 44100, 88200, 2 | 16 << 16, 0x61746164, m};
        fwrite(h, 4, 11, f); fwrite(out.data(), 2, out.size(), f); fclose(f);
    }
    return 0;
}
