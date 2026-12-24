// See machine_synth.h.
#include "machine_synth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <mutex>

#include "exchange.h"

namespace trmod { namespace machsnd {
namespace {
constexpr float kPi = 3.14159265f, kTau = 6.2831853f;
constexpr int kTable = 4096;
struct Sines {
    float v[kTable + 1];
    Sines() {
        for (int i = 0; i <= kTable; ++i) v[i] = std::sin(kTau * i / kTable);
    }
} const sines;
inline float wave(double cycles) { cycles -= std::floor(cycles); return sines.v[int(cycles * kTable)]; }
inline uint32_t mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
inline float dice(uint32_t& s) { s = s * 1664525u + 1013904223u; return float(int32_t(s)) * (1.f / 2147483648.f); }
inline float clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float fall(float t, float rate) { return t < 0 ? 0.f : std::exp(-t * rate); }

// ==================================================================================================== tunes
enum Inst : uint8_t {
    KICK,
    SNARE,
    HAT,
    OPEN,
    SHAKER,
    CLAP,
    RIM,
    BASS,
    SUB,
    KEYS,
    PLUCK,
    PAD,
    BRASS,
    ORGAN,
    SQUARE,
    VIBES
};
struct Note { float at, length, hz, loud; Inst i; };
struct Tune {
    std::vector<Note> n;
    std::vector<int> from;
    float length = 1;
};    // from: the first note that can still sound in each half second
float hz(int midi) { return 440.f * std::pow(2.f, float(midi - 69) / 12.f); }

float voice_of(const Note& e, float t, uint32_t grain) {
    if (t < 0) return 0;
    const float n = float(int32_t(mix(grain))) * (1.f / 2147483648.f);
    const float gate = t < e.length ? 1.f : fall(t - e.length, 26.f);
    switch (e.i) {
    case KICK:
        return (wave(46. * t + 5.2 * (1 - std::exp(-24. * t))) * fall(t, 7.f) + n * fall(t, 260.f) * .25f) * 1.05f;
    case SNARE: return n * fall(t, 15.f) * .55f + wave(188. * t) * fall(t, 22.f) * .5f;
    case HAT: {
        const float m = float(int32_t(mix(grain + 1))) * (1.f / 2147483648.f);
        return (n - m) * .5f * fall(t, 48.f);
    }
    case OPEN: {
        const float m = float(int32_t(mix(grain + 1))) * (1.f / 2147483648.f);
        return (n - m) * .45f * fall(t, 9.f);
    }
    case SHAKER: return n * .4f * clamp(t * 40, 0, 1) * fall(t, 28.f);
    case CLAP:
        return n * .6f *
               (fall(t, 90.f) + (t > .011f ? fall(t - .011f, 90.f) : 0) + (t > .023f ? fall(t - .023f, 22.f) : 0));
    case RIM: return (wave(1720. * t) + .6f * wave(2570. * t)) * fall(t, 75.f) * .6f;
    case BASS:
        return (wave(e.hz * double(t)) + .55f * wave(2. * e.hz * t) * fall(t, 3.5f) +
                   .22f * wave(3. * e.hz * t) * fall(t, 8.f)) *
               clamp(t * 180, 0, 1) * gate * fall(t, .9f) * .62f;
    case SUB: return wave(e.hz * double(t)) * clamp(t * 60, 0, 1) * gate * .85f;
    case KEYS: {
        const double p = e.hz * double(t);
        return wave(p + .20 * std::exp(-3.2 * t) * wave(p) + .05 * std::exp(-9. * t) * wave(p * 14)) * fall(t, 1.3f) *
               (1 + .12f * wave(5.1 * t)) * clamp(t * 220, 0, 1) * gate * .50f;
    }
    case PLUCK: {
        float s = 0;
        for (int k = 1; k <= 7; ++k)
            s += wave(double(k) * e.hz * t * (1 + .00016 * k * k)) * sines.v[(k * kTable / 11) % kTable] *
                 fall(t, 1.6f + 1.1f * k) / std::sqrt(float(k));
        return s * clamp(t * 400, 0, 1) * gate * .42f;
    }
    case PAD: {
        float s = 0;
        for (int k = 1; k <= 5; ++k)
            s += (wave(double(k) * e.hz * 1.0035 * t) + wave(double(k) * e.hz * .9966 * t + .3)) /
                 float(k * k > 6 ? k * k : k + 1);
        const float up = clamp(t / .45f, 0, 1);
        return s * up * (t < e.length ? 1.f : fall(t - e.length, 4.f)) * .30f;
    }
    case BRASS: {
        const double v = t > .22f ? .0038 * wave(5.3 * t) : 0;
        const double p = e.hz * double(t) + v * e.hz / 5.3 * .6;
        const float open_ = .35f + .65f * clamp(t * 16, 0, 1) * (.65f + .35f * fall(t, 3.f));
        float s = 0, w = 1;
        for (int k = 1; k <= 7; ++k) {
            s += wave(p * k) * w / std::sqrt(float(k));
            w *= open_;
        }
        return s * clamp(t * 45, 0, 1) * gate * .30f;
    }
    case ORGAN: {
        const float tr = 1 + .16f * wave(6.3 * t);
        return (wave(e.hz * double(t)) + .7f * wave(2. * e.hz * t) + .35f * wave(3. * e.hz * t) +
                   .22f * wave(4. * e.hz * t)) *
               tr * clamp(t * 120, 0, 1) * gate * .26f;
    }
    case SQUARE: {
        float s = 0;
        for (int k = 1; k <= 7; k += 2) s += wave(double(k) * e.hz * t) / float(k) * (k > 3 ? fall(t, 6.f) : 1.f);
        return s * clamp(t * 200, 0, 1) * gate * fall(t, 1.8f) * .36f;
    }
    default:
        return (wave(e.hz * double(t)) + .35f * wave(4. * e.hz * t) * fall(t, 6.f)) * (1 + .3f * wave(4.6 * t)) *
               fall(t, 1.5f) * clamp(t * 300, 0, 1) * .5f;
    }
}

struct Writer {                                                      // puts notes into bars
    Tune& t;
    float beat, swing;
    int per;                                                         // beats a bar
    uint32_t r;
    float when(int bar, float b) const {
        const float half = std::floor(b * 2) * .5f, off = b - half;
        const bool late = int(b * 2) % 2 == 1;
        return (float(bar * per) + half + (late ? swing : 0) + off) * beat;
    }
    void hit(Inst i, int bar, float b, float loud) { t.n.push_back({when(bar, b), .1f, 0, loud, i}); }
    void note(Inst i, int bar, float b, float beats, int midi, float loud) {
        t.n.push_back({when(bar, b), beats * beat * .94f, hz(midi), loud, i});
    }
    void chord(Inst i, int bar, float b, float beats, const std::array<int, 4>& c, float loud, float roll = 0) {
        for (int k = 0; k < 4; ++k)
            if (c[size_t(k)]) {
                note(i, bar, b, beats, c[size_t(k)], loud);
                t.n.back().at += roll * float(k);
            }
    }
    // A line above the chords: chord notes on the strong beats, steps between them, the same shape again after four
    // bars.
    void line(Inst i, int bar, int bars, const std::vector<std::array<int, 4>>& ch, const std::vector<int>& scale,
        int low, int high, std::initializer_list<std::initializer_list<float>> rhythm, float loud, uint32_t seed) {
        std::vector<std::vector<float>> shape(rhythm.begin(), rhythm.end());
        int last = (low + high) / 2;
        for (int k = 0; k < bars; ++k) {
            uint32_t s = seed + uint32_t(k % 4 == 3 && k >= 4 ? 99 : k % 4) * 7919u;
            const auto& beats = shape[size_t(k) % shape.size()];
            const auto& c = ch[size_t(bar + k) % ch.size()];
            for (size_t n = 0; n < beats.size(); ++n) {
                const float b = beats[n], next = n + 1 < beats.size() ? beats[n + 1] : float(per);
                const bool strong = std::fabs(b - std::round(b)) < .01f && int(b) % 2 == 0;
                int best = last, score = 1 << 20;
                for (int m = low; m <= high; ++m) {
                    const int pc = m % 12;
                    bool in = false;
                    if (strong) {
                        for (int q : c) in = in || (q && q % 12 == pc);
                    } else
                        for (int q : scale) in = in || q % 12 == pc;
                    if (!in) continue;
                    s = s * 1664525u + 1013904223u;
                    const int leap = std::abs(m - last),
                              sc = leap * 3 + int(s >> 29) * 2 + (leap == 0 ? 7 : 0) + (m > high - 3 ? 4 : 0);
                    if (sc < score) { score = sc; best = m; }
                }
                if (k == bars - 1 && n + 1 == beats.size()) {
                    for (int m = last - 5; m <= last + 5; ++m)
                        if (m % 12 == scale[0] % 12) best = m;
                }
                note(i, bar + k, b, (std::min)(next - b, 2.f), best, loud * (strong ? 1.f : .84f));
                last = best;
            }
        }
    }
    void done(int bars) {
        t.length = float(bars * per) * beat;
        std::stable_sort(t.n.begin(), t.n.end(), [](const Note& a, const Note& b) { return a.at < b.at; });
        t.from.assign(size_t(t.length * 2) + 2, 0);
        for (size_t h = 0; h < t.from.size(); ++h) {
            size_t k = 0;
            while (k < t.n.size() && t.n[k].at + (std::min)(t.n[k].length + 1.1f, 4.f) < float(h) * .5f) ++k;
            t.from[h] = int(k);
        }
    }
};
std::array<int, 4> ch(int a, int b, int c, int d = 0) { return {a, b, c, d}; }
Tune g_tune[kTunes];
std::once_flag g_written;
std::atomic<bool> g_ready{false};
void write_tunes() {
    using V = std::vector<std::array<int, 4>>;
    {   // 0  the one with the trumpet: brass over a walking beat, G
        Writer w{g_tune[0], 60.f / 112, .54f, 4, 1};
        const V c = {ch(55, 59, 62, 67), ch(52, 55, 59, 64), ch(48, 52, 55, 60), ch(50, 54, 57, 62), ch(55, 59, 62, 67),
            ch(47, 50, 54, 59), ch(48, 52, 55, 60), ch(50, 54, 57, 62)};
        for (int b = 0; b < 32; ++b) {
            const auto& q = c[size_t(b % 8)];
            for (int k = 0; k < 4; ++k) {
                w.hit(k % 2 ? SNARE : KICK, b, float(k), k % 2 ? .55f : .8f);
                w.hit(HAT, b, float(k), .30f);
                w.hit(HAT, b, k + .5f, .42f);
            }
            if (b % 8 == 7) w.hit(OPEN, b, 3.5f, .4f);
            const int root = q[0] - 12;
            w.note(BASS, b, 0, 1, root, .8f);
            w.note(BASS, b, 1, 1, root + 7, .62f);
            w.note(BASS, b, 2, 1, root + 12, .7f);
            w.note(BASS, b, 3, .5f, root + 9, .6f);
            w.note(BASS, b, 3.5f, .5f, root + 11, .55f);
            if (b >= 4) {
                w.chord(PLUCK, b, .5f, .4f, q, .32f, .006f);
                w.chord(PLUCK, b, 1.5f, .4f, q, .36f, .006f);
                w.chord(PLUCK, b, 2.5f, .4f, q, .32f, .006f);
            }
            if (b >= 16 && b < 24) w.chord(ORGAN, b, 0, 4, q, .20f);
        }
        for (int s : {4, 12, 24})
            w.line(BRASS, s, 8, c, {67, 69, 71, 72, 74, 76, 78}, 67, 81,
                {{0, 1, 1.5f, 2, 3}, {0, .5f, 1, 2}, {0, 1, 2, 2.5f, 3, 3.5f}, {0, 2}}, .62f, 41);
        for (int k = 0; k < 8; ++k)
            if (k % 2) {
                w.note(BRASS, 16 + k, 2, .45f, c[size_t(k)][3], .4f);
                w.note(BRASS, 16 + k, 2.5f, .45f, c[size_t(k)][3] + 2, .4f);
                w.note(BRASS, 16 + k, 3, .9f, c[size_t(k)][3] + 4, .45f);
            }
        w.done(32);
    }
    {   // 1  the brisk one: guitars, E
        Writer w{g_tune[1], 60.f / 138, .5f, 4, 2};
        const V c = {ch(52, 59, 64, 68), ch(52, 59, 64, 68), ch(57, 61, 64, 69), ch(47, 54, 59, 63), ch(52, 59, 64, 68),
            ch(49, 56, 61, 64), ch(57, 61, 64, 69), ch(47, 54, 59, 63)};
        for (int b = 0; b < 40; ++b) {
            const auto& q = c[size_t(b % 8)];
            const bool full = b >= 4;
            w.hit(KICK, b, 0, .85f);
            w.hit(KICK, b, 1.5f, .6f);
            w.hit(KICK, b, 2.5f, .75f);
            w.hit(SNARE, b, 1, .7f);
            w.hit(SNARE, b, 3, .72f);
            for (int k = 0; k < 8; ++k) {
                w.hit(HAT, b, k * .5f, k % 2 ? .28f : .42f);
                if (full) w.note(BASS, b, k * .5f, .45f, q[0] - 12, k ? .62f : .78f);
                w.chord(PLUCK, b, k * .5f, .42f, q, (full ? .34f : .42f) * (k % 2 ? .75f : 1.f), .004f);
            }
        }
        for (int s : {4, 12, 20, 32})
            w.line(s == 20 ? SQUARE : PLUCK, s, 8, c, {64, 66, 68, 69, 71, 73, 75}, 64, 83,
                {{0, .5f, 1, 2, 3}, {0, 1, 1.5f, 2.5f, 3}, {0, .5f, 1.5f, 2, 3.5f}, {0, 1, 2}}, .72f, s == 20 ? 7 : 19);
        w.done(40);
    }
    {   // 2  the one about nothing: a small bossa, C
        Writer w{g_tune[2], 60.f / 96, .5f, 4, 3};
        const V c = {ch(48, 55, 59, 64), ch(48, 55, 59, 64), ch(50, 57, 60, 65), ch(43, 53, 59, 62), ch(52, 55, 59, 62),
            ch(45, 55, 61, 64), ch(50, 57, 60, 65), ch(43, 53, 57, 62)};
        for (int b = 0; b < 24; ++b) {
            const auto& q = c[size_t(b % 8)];
            for (int k = 0; k < 8; ++k) w.hit(SHAKER, b, k * .5f, k % 2 ? .45f : .28f);
            w.hit(RIM, b, 0, .3f);
            w.hit(RIM, b, 1.5f, .3f);
            if (b % 2) {
                w.hit(RIM, b, 1, .28f);
                w.hit(RIM, b, 2.5f, .3f);
            } else w.hit(RIM, b, 3, .3f);
            w.hit(KICK, b, 0, .45f); w.hit(KICK, b, 1.5f, .3f); w.hit(KICK, b, 2, .4f); w.hit(KICK, b, 3.5f, .3f);
            w.note(BASS, b, 0, 1.4f, q[0] - 12, .6f);
            w.note(BASS, b, 1.5f, .5f, q[0] - 5, .45f);
            w.note(BASS, b, 2, 1.4f, q[0] - 5, .55f);
            w.note(BASS, b, 3.5f, .5f, q[0] - 12, .42f);
            for (float k : {.5f, 1.5f, 3.f}) w.chord(PLUCK, b, k, .8f, ch(0, q[1], q[2], q[3]), .34f, .007f);
        }
        for (int s : {4, 12})
            w.line(VIBES, s, 8, c, {60, 62, 64, 65, 67, 69, 71}, 67, 84,
                {{0, 1.5f, 2, 3}, {.5f, 1, 2.5f}, {0, 1.5f, 2, 3.5f}, {0}}, .52f, 77);
        w.done(24);
    }
    {   // 3  the seaside one: organ, in three, F
        Writer w{g_tune[3], 60.f / 156, .5f, 3, 4};
        const V c = {ch(53, 57, 60, 65), ch(53, 57, 60, 65), ch(55, 58, 62, 67), ch(48, 55, 58, 64), ch(48, 52, 58, 60),
            ch(48, 55, 58, 64), ch(53, 57, 60, 65), ch(48, 52, 58, 60)};
        for (int b = 0; b < 56; ++b) {
            const auto& q = c[size_t(b % 8)];
            w.note(BASS, b, 0, .9f, (b % 2 ? q[0] - 5 : q[0]) - 12, .7f);
            w.chord(ORGAN, b, 1, .4f, ch(0, q[1], q[2], q[3]), .34f);
            w.chord(ORGAN, b, 2, .4f, ch(0, q[1], q[2], q[3]), .30f);
            w.hit(KICK, b, 0, .5f);
            w.hit(HAT, b, 1, .4f);
            w.hit(HAT, b, 2, .4f);
            if (b % 8 == 7) {
                w.hit(SNARE, b, 1, .4f);
                w.hit(SNARE, b, 2, .5f);
            }
        }
        for (int s = 8; s < 56; s += 8)
            w.line(ORGAN, s, 8, c, {65, 67, 69, 70, 72, 74, 76}, s % 16 ? 65 : 72, s % 16 ? 79 : 86,
                {{0, 1, 2}, {0, 2}, {0, .5f, 1, 2}, {0}}, .62f, s == 24 || s == 48 ? 5 : 23);
        w.done(56);
    }
    {   // 4  the slow one: electric piano, D
        Writer w{g_tune[4], 60.f / 72, .5f, 4, 5};
        const V c = {ch(50, 57, 61, 66), ch(47, 54, 57, 62), ch(43, 54, 57, 59), ch(45, 52, 55, 61), ch(50, 57, 61, 66),
            ch(42, 52, 57, 61), ch(43, 54, 57, 59), ch(45, 55, 59, 62)};
        for (int b = 0; b < 16; ++b) {
            const auto& q = c[size_t(b % 8)];
            w.chord(KEYS, b, 0, 1.9f, q, .46f, .012f);
            w.chord(KEYS, b, 2.5f, 1.4f, ch(0, q[1], q[2], q[3]), .34f, .01f);
            if (b >= 2) {
                w.note(BASS, b, 0, 1.8f, q[0] - 12, .55f);
                w.note(BASS, b, 2.5f, 1.2f, q[0] - 12, .4f);
                w.hit(KICK, b, 0, .5f);
                w.hit(KICK, b, 2.5f, .36f);
                w.hit(RIM, b, 1, .28f);
                w.hit(RIM, b, 3, .3f);
                for (int k = 0; k < 8; ++k) w.hit(HAT, b, k * .5f, .16f);
            }
            if (b >= 8) w.chord(PAD, b, 0, 4, ch(q[1], q[2], q[3], 0), .16f);
        }
        w.line(KEYS, 2, 6, c, {62, 64, 66, 67, 69, 71, 73}, 69, 85,
            {{0, 1.5f, 2, 3}, {.5f, 1, 2}, {0, 1, 2.5f}, {0, 2}}, .55f, 11);
        w.line(VIBES, 8, 8, c, {62, 64, 66, 67, 69, 71, 73}, 69, 86, {{0, 1.5f, 2, 3}, {.5f, 2}, {0, 1, 2.5f, 3}, {0}},
            .45f, 11);
        w.done(16);
    }
    {   // 5  the very slow one: long chords and one far bell, A flat
        Writer w{g_tune[5], 60.f / 58, .5f, 4, 6};
        const V c = {ch(44, 51, 55, 60), ch(41, 51, 56, 60), ch(37, 53, 56, 60), ch(39, 51, 55, 58)};
        for (int b = 0; b < 12; ++b) {
            const auto& q = c[size_t(b % 4)];
            w.chord(PAD, b, 0, 4.2f, ch(q[1], q[2], q[3], q[3] + 12), .34f);
            w.note(SUB, b, 0, 3.8f, q[0], .34f);
            if (b % 2) w.note(VIBES, b, 2.5f, 2, q[3] + 12, .22f);
        }
        w.line(KEYS, 2, 10, c, {56, 58, 60, 61, 63, 65, 67}, 63, 80, {{0, 2}, {1, 3}, {0, 1.5f}, {0}}, .42f, 3);
        w.done(12);
    }
    {   // 6  the cellar one: a dusty beat, D minor
        Writer w{g_tune[6], 60.f / 84, .58f, 4, 7};
        const V c = {ch(50, 53, 57, 60), ch(50, 53, 57, 60), ch(46, 53, 57, 62), ch(45, 52, 55, 61)};
        for (int b = 0; b < 28; ++b) {
            const auto& q = c[size_t(b % 4)];
            w.hit(KICK, b, 0, 1.f);
            w.hit(KICK, b, 1.75f, .6f);
            w.hit(KICK, b, 2.5f, .85f);
            w.hit(SNARE, b, 1, .85f);
            w.hit(SNARE, b, 3, .9f);
            if (b % 4 == 3) w.hit(SNARE, b, 3.75f, .4f);
            for (int k = 0; k < 8; ++k) w.hit(HAT, b, k * .5f, k % 2 ? .45f : .26f);
            w.note(BASS, b, 0, .9f, q[0] - 24 + 12, .9f);
            w.note(BASS, b, 1.5f, .5f, q[0] - 12, .6f);
            w.note(BASS, b, 2.5f, .9f, q[0] - 12 + (b % 2 ? 7 : 3), .7f);
            w.note(BASS, b, 3.5f, .4f, q[0] - 14, .5f);
            if (b >= 4) {
                w.chord(KEYS, b, .5f, .5f, ch(0, q[1] + 12, q[2] + 12, q[3] + 12), .32f, .004f);
                if (b % 2) w.chord(KEYS, b, 2, .4f, ch(0, q[1] + 12, q[2] + 12, q[3] + 12), .26f, .004f);
            }
            if (b >= 12) w.chord(PAD, b, 0, 4, ch(q[1], q[2], q[3], 0), .16f);
        }
        for (int s : {8, 20})
            w.line(BRASS, s, 8, c, {62, 64, 65, 67, 69, 70, 72}, 62, 77, {{.5f, 1, 2.5f}, {}, {0, 1.5f, 2, 3}, {.5f}},
                .42f, 13);
        w.done(28);
    }
    {   // 7  the one that goes round: four to the floor, A minor
        Writer w{g_tune[7], 60.f / 124, .5f, 4, 8};
        const V c = {ch(45, 57, 60, 64), ch(45, 57, 60, 64), ch(41, 57, 60, 65), ch(43, 55, 59, 62)};
        for (int b = 0; b < 40; ++b) {
            const auto& q = c[size_t(b / 2 % 4)];
            for (int k = 0; k < 4; ++k) {
                w.hit(KICK, b, float(k), 1.f);
                if (b >= 4) w.hit(OPEN, b, k + .5f, .42f);
                if (b >= 8 && k % 2) w.hit(CLAP, b, float(k), .6f);
            }
            for (int k = 0; k < 16; ++k) {
                const int up[4] = {q[1], q[2], q[3], q[2] + 12};
                w.note(SQUARE, b, k * .25f, .22f, up[(k * 3 + b) % 4] + 12,
                    (b < 8 ? .22f + .03f * float(b) : .42f) * (k % 4 == 0 ? 1.f : .72f));
                if (b >= 16) w.hit(SHAKER, b, k * .25f, .22f);
            }
            if (b >= 8) for (float k : {.5f, 1.5f, 2.5f, 3.5f}) w.note(BASS, b, k, .4f, q[0] - 12, .8f);
            if (b >= 16 && b < 32) w.chord(PAD, b, 0, 4, ch(q[1], q[2], q[3], 0), .26f);
        }
        w.line(KEYS, 24, 16, V{ch(45, 57, 60, 64), ch(45, 57, 60, 64), ch(41, 57, 60, 65), ch(43, 55, 59, 62)},
            {57, 59, 60, 62, 64, 65, 67}, 69, 84, {{0, 1.5f, 2.5f}, {0, .5f, 1.5f, 3}, {0, 1.5f, 3}, {0}}, .55f, 29);
        w.done(40);
    }
    {   // 8  the long one: half time, a lot of nothing between the notes, E minor
        Writer w{g_tune[8], 60.f / 140, .5f, 4, 9};
        const V c = {ch(40, 55, 59, 64), ch(40, 55, 59, 64), ch(48, 55, 60, 64), ch(47, 54, 59, 62)};
        for (int b = 0; b < 40; ++b) {
            const auto& q = c[size_t(b / 2 % 4)];
            w.hit(KICK, b, 0, 1.f);
            if (b % 2) w.hit(KICK, b, 2.5f, .7f);
            w.hit(SNARE, b, 2, .9f);
            w.hit(RIM, b, 3.5f, .3f);
            for (int k = 0; k < 8; ++k) w.hit(HAT, b, k * .5f, k % 4 == 2 ? .42f : .2f);
            if (b >= 4) {
                w.note(SUB, b, 0, 1.4f, q[0] - 12 + (q[0] < 44 ? 12 : 0), .8f);
                w.note(SUB, b, 1.5f, .8f, q[0] - 12 + (q[0] < 44 ? 12 : 0), .6f);
                w.note(SUB, b, 3, .8f, q[0] - 5, .6f);
            }
            for (int k = 0; k < 4; ++k)
                w.chord(KEYS, b, 1 + k * .75f, .3f, ch(0, q[1], q[2], q[3]), .44f * std::pow(.52f, float(k)),
                    .003f);    // an echo of itself
        }
        w.line(VIBES, 12, 24, c, {52, 54, 55, 57, 59, 60, 62}, 64, 79, {{0, 3}, {1.5f}, {0, 1.5f, 3}, {}}, .5f, 31);
        w.done(40);
    }
    // ---- Christmas, three tunes of our own. The melody is written out: midi, beats; 0 rests.
    using M = std::vector<std::array<float, 2>>;
    const auto sing = [](Writer& w, Inst i, int bar, const M& m, float loud, int up = 0) {
        float b = 0;
        for (const auto& n : m) {
            if (n[0] > 0) w.note(i, bar + int(b) / w.per, float(int(b) % w.per) + b - std::floor(b), n[1], int(n[0]) + up, loud);
            b += n[1];
        }
    };
    {   // 9  the one with bells in it: brass band in the open air, G
        Writer w{g_tune[9], 60.f / 104, .5f, 4, 11};
        const V c = {ch(43, 55, 59, 62), ch(40, 55, 59, 64), ch(48, 55, 60, 64), ch(50, 54, 57, 62), ch(43, 55, 59, 62), ch(47, 54, 59, 62), ch(48, 55, 57, 60), ch(50, 54, 57, 60)};
        const M a = {{67, 1}, {71, 1}, {74, 1.5f}, {72, .5f}, {71, 1}, {67, 1}, {69, 2}, {72, 1}, {76, 1}, {74, 1.5f}, {72, .5f}, {69, 1}, {71, 1}, {66, 2},
                     {67, 1}, {71, 1}, {74, 1.5f}, {76, .5f}, {78, 1}, {74, 1}, {71, 2}, {72, .5f}, {74, .5f}, {76, 1}, {72, 1}, {69, 1}, {66, 1}, {69, 1}, {67, 2}};
        for (int s : {4, 12, 20}) {
            sing(w, BRASS, s, a, .52f);
            sing(w, BRASS, s, a, s == 20 ? .34f : .22f, -12);
            if (s == 20) sing(w, VIBES, s, a, .30f, 12);
        }
        for (int b = 0; b < 28; ++b) {
            const auto& q = c[size_t(b % 8)];
            w.note(BRASS, b, 0, 1.8f, q[0], .34f);
            w.note(BRASS, b, 2, 1.8f, q[0] + (b % 2 ? 0 : 7), .28f);
            for (float k : {1.f, 3.f}) { w.note(BRASS, b, k, .5f, q[2], .18f); w.note(BRASS, b, k, .5f, q[3], .18f); }
            for (int k = 0; k < 8; ++k) w.hit(SHAKER, b, k * .5f, k % 2 ? .2f : .34f);
            if (b < 4) for (int k = 0; k < 4; ++k) w.note(VIBES, b, float(k), 1, std::array<int, 4>{79, 74, 76, 71}[size_t(k)] - (b % 2 ? 2 : 0), .30f);
        }
        w.done(28);
    }
    {   // 10  the one for a cold street: four voices, no band, D minor, in three
        Writer w{g_tune[10], 60.f / 84, .5f, 3, 12};
        const V c = {ch(38, 53, 57, 62), ch(43, 53, 58, 62), ch(45, 52, 57, 61), ch(38, 53, 57, 62), ch(41, 53, 57, 60), ch(36, 52, 55, 60), ch(45, 52, 57, 61), ch(38, 50, 57, 62)};
        const M a = {{62, 1}, {65, 1}, {69, 1}, {70, 2}, {67, 1}, {69, 1}, {67, 1}, {64, 1}, {65, 3}, {69, 1}, {72, 1}, {69, 1}, {67, 2}, {64, 1}, {65, 1}, {62, 1}, {61, 1}, {62, 3}};
        const M b2 = {{72, 2}, {69, 1}, {70, 2}, {67, 1}, {69, 1}, {67, 1}, {65, 1}, {64, 3}, {65, 1}, {67, 1}, {69, 1}, {70, 1}, {69, 1}, {67, 1}, {69, 1}, {65, 1}, {61, 1}, {62, 3}};
        for (int s : {0, 8, 24}) { sing(w, PAD, s, a, .62f); sing(w, PAD, s, a, .22f, s ? -12 : 12); }
        sing(w, PAD, 16, b2, .62f);
        for (int b = 0; b < 32; ++b) {
            const auto& q = c[size_t(b % 8)];
            if (b < 8) continue;                               // one voice first
            w.note(PAD, b, 0, 3, q[0], .34f);
            w.note(PAD, b, 0, 3, q[1], .24f);
            w.note(PAD, b, 0, 3, q[2], .22f);
        }
        w.done(32);
    }
    {   // 11  the one everybody sings wrong: a hand organ and a bell, F
        Writer w{g_tune[11], 60.f / 126, .5f, 4, 13};
        const V c = {ch(41, 57, 60, 65), ch(46, 58, 62, 65), ch(48, 55, 58, 64), ch(41, 57, 60, 65), ch(50, 57, 62, 65), ch(43, 55, 58, 62), ch(48, 55, 58, 64), ch(41, 57, 60, 65)};
        const M a = {{72, 1}, {72, .5f}, {74, .5f}, {72, 1}, {69, 1}, {70, 1}, {70, .5f}, {72, .5f}, {70, 1}, {67, 1}, {64, 1}, {67, 1}, {70, 1}, {72, .5f}, {70, .5f}, {69, 2}, {65, 1}, {0, 1},
                     {74, 1}, {74, .5f}, {76, .5f}, {77, 1}, {74, 1}, {70, 1}, {72, 1}, {74, 2}, {72, 1}, {70, .5f}, {69, .5f}, {67, 1}, {64, 1}, {65, 3}, {0, 1}};
        for (int s : {2, 10, 18}) { sing(w, ORGAN, s, a, .60f); if (s != 10) sing(w, VIBES, s, a, .28f, 12); }
        for (int b = 0; b < 26; ++b) {
            const auto& q = c[size_t((b + 6) % 8)];
            w.note(ORGAN, b, 0, .9f, q[0], .34f);
            w.note(ORGAN, b, 2, .9f, q[0] + (b % 2 ? 7 : 0), .30f);
            for (float k : {1.f, 3.f}) for (int n = 1; n < 4; ++n) w.note(ORGAN, b, k, .4f, q[size_t(n)], .16f);
            w.hit(SHAKER, b, 1, .3f); w.hit(SHAKER, b, 3, .3f);
        }
        w.done(26);
    }
    g_ready = true;
}
}
double tune_length(int id) {
    std::call_once(g_written, write_tunes);
    return g_tune[(id % kTunes + kTunes) % kTunes].length;
}
float tune(int id, double seconds) {
    if (!g_ready.load(std::memory_order_acquire)) return 0;
    const Tune& t = g_tune[(id % kTunes + kTunes) % kTunes];
    const float s = float(std::fmod(seconds, double(t.length)));
    if (s < 0) return 0;
    const uint32_t grain = uint32_t(s * kRate);
    float y = 0;
    for (size_t k = size_t(t.from[size_t(s * 2)]); k < t.n.size() && t.n[k].at <= s; ++k) {
        const Note& n = t.n[k];
        const float a = s - n.at;
        if (a > n.length + 1.1f && a > .9f) continue;
        y += voice_of(n, a, grain + uint32_t(k) * 65537u) * n.loud;
    }
    y *= .34f;
    return y / (1 + std::fabs(y) * .55f);
}

// ==================================================================================================== the mixer
namespace {
struct Hit { uint8_t kind; float left, right, arg; };
std::array<Hit, 64> g_hits;
std::atomic<unsigned> g_hit_in{0}, g_hit_out{0};
Scene g_scenes[3];
std::atomic<int> g_middle{1};                                        // the scene that waits; + 4 when it is new
int g_back = 0, g_front = 2;                                         // the writer's own, the reader's own
std::atomic<bool> g_reset{false};
std::atomic<float> g_peak{0}, g_rms{0};

struct Low {
    float y = 0, k = .1f;
    void set(float f, float rate) { k = 1 - std::exp(-kTau * f / rate); }
    float operator()(float x) { return y += (x - y) * k; }
};
struct BandPass {                                                    // two poles each way
    Low l1, l2, h1, h2;
    void set(float lo, float hi, float rate) {
        l1.set(hi, rate);
        l2.set(hi * 1.15f, rate);
        h1.set(lo, rate);
        h2.set(lo * .8f, rate);
    }
    float operator()(float x) { x = l2(l1(x)); x -= h1(x); return x - h2(x); }
};
struct Player {                                                      // one channel
    Channel c;
    double at = 0;
    float gain = 0;
    uint32_t noise = 9176;
    float crowd = 0;
    BandPass out[4];                                                 // one for each band
    Low sea;
    void take(const Channel& n) {
        const bool other = n.serial != c.serial || n.kind != c.kind;
        c = n;
        if (other || std::fabs(at - n.into) > .12) {
            at = n.into;
            if (other) gain = 0;
        }
    }
    float next() {
        gain += (c.level - gain) * .004f;
        const double step = double(c.speed) / kRate *
                            (1. + (c.wow > 0 ? .0022 * c.wow * wave(at * 1.4) + .0007 * c.wow * wave(at * 7.3) : 0.));
        at += step;
        float y = 0;
        switch (c.kind) {
        case 1:
            y = tune(c.id & 255, at);
            if (at < .5) y *= float(at * 2);
            if (c.length > 1 && at > c.length - 2.2) y *= clamp(float((c.length - at) / 2.2), 0, 1);
            break;
        case 3: {                                                    // three notes and a ripple
            // 0 the station's own; 1 to 3 before somebody sells something; 4 the station late at night
            static const float call[5][5] = {{523.25f, 659.26f, 783.99f, 1046.5f, 783.99f}, {783.99f, 1046.5f, 1318.5f, 0, 0}, {880.f, 698.46f, 880.f, 1174.7f, 0},
                                             {587.33f, 587.33f, 783.99f, 0, 0}, {523.25f, 392.f, 329.63f, 261.63f, 0}};
            static const float pace[5] = {.26f, .13f, .15f, .19f, .42f};
            const int which = c.id >= 0 && c.id < 5 ? c.id : 0;
            const float* const n = call[which];
            for (int k = 0; k < 5; ++k) {
                if (!n[k]) break;
                const float t = float(at) - float(k) * pace[which];
                if (t > 0)
                    y += (wave(n[k] * double(t)) + .4f * wave(2.01 * n[k] * t) +
                             .15f * wave(5.4 * n[k] * t) * fall(t, 9)) *
                         fall(t, 2.2f) * .2f;
            }
            break;
        }
        case 4: {                                                    // keys pressed one after another; text holds them
            const int k = int(at / .28);
            if (at >= 0 && k < int(strlen(c.text)) && at - k * .28 < .17) {
                const auto b = exchange::key_tone(c.text[k]);
                y = (wave(b.a * at) + wave(b.b * at)) * .24f;
            }
            break;
        }
        case 5: {                                                    // the street through a small microphone
            const float n = dice(noise);
            crowd += (n - crowd) * (c.id == 1 ? .5f : .05f);
            y = crowd * (c.id == 1 ? .22f : .5f) + sea(n) * .3f;
            const double b = std::fmod(at, 23.);
            if (c.id == 0 && b < 2.4)
                y += wave((180 + 60 * b) * at * .5) * .03f * float(std::sin(b * 1.3));    // something drives by
            break;
        }
        case 6: y = dice(noise) * (c.id ? .10f : .15f) + wave(60. * at) * .02f; break;
        case 7: {
            const float n = dice(noise);
            crowd += (n - crowd) * .12f;
            y = crowd * (.35f + .25f * wave(at * .13) + .12f * wave(at * .71));
            break;
        }
        case 8: y = wave(1000. * at) * .10f; break;
        case 9: {
            const double q = at * double(c.rate);
            const auto k = size_t((std::max)(0., q));
            if (c.clip && at >= 0 && k + 1 < c.frames) { const float w = float(q - double(k)); y = (float(c.clip[k]) * (1 - w) + float(c.clip[k + 1]) * w) / 32768.f; }
            break;
        }
        default: break;
        }
        y *= gain;
        if (c.hiss > 0) y += dice(noise) * .012f * c.hiss;
        return y;
    }
};
struct Ring {                                                        // something struck, dropped or clicked
    uint8_t kind = 255;
    float left = 0, right = 0, arg = 0;
    float t = 0;
    uint32_t noise = 1;
};
struct Mixer {
    Scene s;
    Player player[kChannels];
    std::array<Ring, 24> ring;
    float muffle = 0, dull[2][2] = {}, tone_gain = 0, line = 0, key_gain = 0, bell[2] = {}, reel = 0, whine = 0,
          lamp = 0;
    double tone_at = 0, tone_seen = -1, key_at = 0, bell_at = 0, hum = 0, reel_at = 0, whine_at = 0;
    char key = 0;
    uint8_t tone = 0;
    BandPass ear;
    Low bell_low;
    uint32_t noise = 4711;
    float last[2] = {};                                              // the sample before, for doubling the rate
    bool set = false;
} m;

float bell_sound(double t) {    // two gongs, struck in turn, twenty times a second, in pairs
    const double c = std::fmod(t, 3.);
    if (!(c < .4 || (c >= .6 && c < 1.))) {
        const float q = float(c < .6 ? c - .4 : c - 1.);
        return (wave(1340. * t) + .6f * wave(1595. * t)) * fall(q, 9) * .16f;
    }
    const double k = std::fmod(c < .4 ? c : c - .6, .1);
    const float a = fall(float(k), 16), b = fall(float(k < .05 ? k + .05 : k - .05), 16);
    return (wave(1340. * t) + .5f * wave(2790. * t) + .3f * wave(4430. * t)) * a * .22f +
           (wave(1595. * t) + .5f * wave(3310. * t) + .3f * wave(5170. * t)) * b * .22f;
}
float struck(Ring& r) {                                              // one sample; ends by setting kind 255
    const float t = r.t, n = dice(r.noise);
    r.t += 1.f / kRate;
    const auto ping = [&](float at, float f, float rate, float loud) {
        const float q = t - at;
        return q > 0 ? wave(double(f) * q) * fall(q, rate) * loud : 0.f;
    };
    const auto tap = [&](float at, float rate, float loud) {
        const float q = t - at;
        return q > 0 ? n * fall(q, rate) * loud : 0.f;
    };
    const auto coin = [&](float at, float pitch, float loud) {
        return ping(at, 5150 * pitch, 26, .20f * loud) + ping(at, 7920 * pitch, 34, .16f * loud) +
               ping(at, 11300 * pitch < 10500 ? 11300 * pitch : 9600, 48, .10f * loud) + tap(at, 420, .16f * loud);
    };
    float y = 0, end = .5f;
    switch (r.kind) {
    case LIFT:
        y = tap(0, 160, .35f) + ping(0, 310, 38, .30f) + tap(.045f, 260, .22f) + ping(.05f, 940, 60, .12f);
        break;
    case HANG:
        y = tap(0, 120, .50f) + ping(0, 210, 30, .42f) + ping(0, 640, 45, .18f) + tap(.07f, 220, .25f) +
            ping(.07f, 260, 40, .2f);
        break;
    case KEY: y = tap(0, 420, .20f) + ping(0, 1500 + 60 * r.arg, 130, .12f) + tap(.075f, 520, .11f); end = .15f; break;
    case COIN: {                                                     // three taps on the way down and a thud in the box
        const float p = r.arg > 0 ? r.arg : 1;
        y = coin(0, p, .8f) + coin(.11f, p * 1.03f, .7f) + coin(.23f, p * .98f, .6f) + ping(.35f, 165, 26, .38f) +
            tap(.35f, 110, .22f) + coin(.35f, p * .9f, .35f);
        end = .9f;
        break;
    }
    case COIN_BAD: {
        const float p = r.arg > 0 ? r.arg : 1;
        y = coin(0, p, .7f);
        for (int k = 0; k < 6; ++k) y += coin(.10f + .055f * k, p * (1 + .02f * k), .55f);
        y += coin(.60f, p, 1.f) + ping(.60f, 420, 24, .22f);
        end = 1.2f;
        break;
    }
    case COIN_TRAY: {
        const float p = r.arg > 0 ? r.arg : 1;
        y = coin(0, p, 1.f) + ping(0, 430, 22, .24f) + coin(.07f, p * 1.02f, .5f) + coin(.12f, p * 1.01f, .3f);
        break;
    }
    case COIN_TAKE:
        for (int k = 0; k < 4; ++k) y += coin(.05f * k, 1.f + .05f * (k % 3), .4f);
        y += tap(0, 30, .06f);
        break;
    case CARD_IN:
        y = n * .10f * clamp(t * 14, 0, 1) * (t < .38f ? 1.f : fall(t - .38f, 60)) + ping(.40f, 520, 60, .20f) +
            tap(.40f, 200, .22f);
        break;
    case CARD_READ: y = (wave(118. * t) > 0 ? .05f : -.05f) * (t < .34f ? 1.f : 0.f) + tap(.36f, 300, .15f); break;
    case CARD_BAD: y = (t < .5f ? wave(330. * t) * .10f : 0.f); end = .55f; break;
    case CARD_OUT:
        y = n * .09f * (t < .24f ? 1.f : fall(t - .24f, 70)) +
            (std::fmod(t, .5f) < .09f && t < 1.6f && t > .3f ? wave(1900. * t) * .08f : 0.f);
        end = 1.7f;
        break;
    case RELAY: y = tap(0, 700, .5f) + ping(0, 2300, 180, .25f) + tap(.012f, 900, .25f); end = .08f; break;
    case CLEAR: y = tap(0, 500, .5f) + ping(0, 900, 120, .2f) + tap(.09f, 700, .3f); end = .2f; break;
    case DOOR_OPEN: {
        const float f = 210 + 90 * wave(1.3 * t) + 30 * wave(7. * t);
        y = tap(0, 90, .30f) + ping(0, 150, 26, .30f) +
            (t > .12f && t < 1.05f
                    ? wave(f * double(t)) * n * .10f + wave(f * 2.3 * t) * .035f * std::sin(kPi * (t - .12f) / .93f)
                    : 0.f);
        end = 1.15f;
        break;
    }
    case DOOR_SHUT:
        y = (t < .5f ? wave((190 - 60 * t) * t) * .035f * std::sin(kPi * t / .5f) : 0.f) + ping(.52f, 74, 11, .75f) +
            ping(.52f, 142, 17, .4f) + tap(.52f, 60, .40f) + tap(.62f, 220, .25f) + ping(.62f, 780, 60, .14f);
        end = 1.2f;
        break;
    case PAPER: {
        const float g = std::fabs(wave(3.1 * t)) * std::fabs(wave(11.7 * t + .2));
        y = n * g * .28f * std::sin(kPi * clamp(t / .38f, 0, 1));
        end = .4f;
        break;
    }
    case BEEP: y = t < .55f ? wave(1000. * t) * .28f : 0; end = .6f; break;
    case PIP: y = t < .1f ? wave(1000. * t) * .30f * clamp(t * 400, 0, 1) : 0; end = .12f; break;
    case RUBBER: y = tap(0, 300, .10f) + ping(0, 420, 90, .12f) + tap(.05f, 500, .05f); end = .12f; break;
    case DECK_DOWN:
        y = tap(0, 150, .40f) + ping(0, 290, 34, .34f) + ping(0, 1180, 60, .20f) + ping(.028f, 2140, 70, .13f) +
            tap(.03f, 240, .30f);
        break;
    case DECK_UP:
        y = tap(0, 190, .36f) + ping(0, 360, 40, .26f) + ping(.01f, 1620, 65, .18f) + tap(.02f, 300, .2f);
        break;
    case DECK_BLOCKED: y = tap(0, 260, .18f) + ping(0, 520, 80, .2f); end = .15f; break;
    case DECK_SLAM:
        y = tap(0, 80, .62f) + ping(0, 170, 20, .62f) + ping(0, 930, 34, .30f) + ping(.02f, 2380, 50, .18f) +
            ping(.05f, 610, 40, .18f);
        end = .7f;
        break;
    case DECK_LID:
        y = tap(0, 200, .24f) + ping(.0f, 700, 50, .16f) + (t < .32f ? n * .03f : 0) + tap(.32f, 160, .2f) +
            ping(.32f, 340, 45, .2f);
        break;
    case DECK_LID_SHUT: y = tap(0, 130, .36f) + ping(0, 410, 38, .28f) + ping(0, 1350, 60, .16f); break;
    case DECK_START: y = tap(0, 260, .22f) + ping(0, 760, 60, .18f); end = .2f; break;
    case PENCIL:
        for (int k = 0; k < 6; ++k) y += tap(.045f * k, 420, .10f) + ping(.045f * k, 1900 + 130.f * (k % 2), 140, .07f);
        end = .35f;
        break;
    case PAGER: {
        const float q = std::fmod(t, .78f);
        const int k = int(q / .12f);
        y = k < 4 && std::fmod(q, .12f) < .06f ? (wave(2700. * t) > 0 ? .13f : -.13f) : 0;
        end = r.arg > 0 ? r.arg : 8.f;
        break;
    }
    case PAGER_KEY: y = tap(0, 600, .12f) + (t < .05f ? wave(2700. * t) * .06f : 0); end = .1f; break;
    case TV_ON:
        y = tap(0, 240, .3f) + ping(0, 380, 50, .25f) +
            (t > .1f ? wave(100. * t) * fall(t - .1f, 5) * .28f + n * fall(t - .1f, 12) * .08f : 0);
        end = .9f;
        break;
    case TV_OFF: y = tap(0, 240, .3f) + ping(0, 330, 50, .25f) + n * fall(t, 10) * .05f; break;
    case KNOCK:
        for (int k = 0; k < 3; ++k) y += ping(.19f * k, 190, 26, .5f) + tap(.19f * k, 150, .3f);
        end = .9f;
        break;
    default: end = 0;
    }
    if (t >= end) r.kind = 255;
    return y;
}
void prepare() {
    m.ear.set(300, 3400, kRate);
    for (Player& p : m.player) {
        p.out[EAR].set(300, 3400, kRate);
        p.out[ROOM].set(130, 6400, kRate);
        p.out[OUTSIDE].set(210, 4200, kRate);
        p.out[WALL].set(110, 720, kRate);
        p.sea.set(180, kRate);
    }
    m.bell_low.set(1800, kRate);
    m.set = true;
}
}
void publish(const Scene& s) {
    std::call_once(g_written, write_tunes);
    g_scenes[g_back] = s;
    g_back = g_middle.exchange(g_back | 4, std::memory_order_acq_rel) & 3;
}
void shot(Shot k, float left, float right, float arg) {
    const unsigned i = g_hit_in.load(std::memory_order_relaxed);
    if (i - g_hit_out.load(std::memory_order_acquire) >= g_hits.size()) return;
    g_hits[i % g_hits.size()] = {k, left, right, arg};
    g_hit_in.store(i + 1, std::memory_order_release);
}
void reset() { g_reset = true; }
Meters meters() { return {g_peak.load(), g_rms.load()}; }

void render(int16_t* out, int frames) {
    if (!m.set) prepare();
    if (g_reset.exchange(false)) {
        m.s = Scene();
        for (Player& p : m.player) {
            p.c = Channel();
            p.gain = 0;
        }
        for (Ring& r : m.ring) r.kind = 255;
    }
    if (g_middle.load(std::memory_order_acquire) & 4) {
        g_front = g_middle.exchange(g_front, std::memory_order_acq_rel) & 3;
        m.s = g_scenes[g_front];
        for (int i = 0; i < kChannels; ++i) m.player[i].take(m.s.channel[i]);
        if (m.s.tone != m.tone || std::fabs(m.tone_at - m.s.tone_age) > .15) {
            m.tone = m.s.tone;
            m.tone_at = m.s.tone_age;
        }
    }
    unsigned r = g_hit_out.load(std::memory_order_relaxed);
    const unsigned w = g_hit_in.load(std::memory_order_acquire);
    for (; r != w; ++r) {
        const Hit h = g_hits[r % g_hits.size()];
        Ring* to = &m.ring[0];
        for (Ring& q : m.ring) { if (q.kind == 255) { to = &q; break; } if (q.t > to->t) to = &q; }
        *to = Ring();
        to->kind = h.kind; to->left = h.left; to->right = h.right; to->arg = h.arg; to->noise = 77u + r * 7919u;
    }
    g_hit_out.store(r, std::memory_order_release);
    const Scene& s = m.s;
    if (!s.active && m.muffle < .001f) {
        bool any = false;
        for (const Ring& q : m.ring) any = any || q.kind != 255;
        if (!any) { g_peak = 0; g_rms = 0; return; }
    }
    bool used[kChannels] = {};
    for (const Outlet& o : s.outlet) if (o.left > 0 || o.right > 0) used[o.channel % kChannels] = true;
    float peak = 0, power = 0;
    for (int f = 0; f < frames; f += 2) {
        float l = 0, rr = 0;
        // ---- the loudspeakers
        for (int i = 0; i < kChannels; ++i) {
            if (!used[i] || !m.player[i].c.kind) continue;
            Player& p = m.player[i];
            const float y = p.next();
            float band[4];
            bool have[4] = {};
            for (const Outlet& o : s.outlet) {
                if (o.channel != i || (o.left <= 0 && o.right <= 0)) continue;
                const int b = o.band & 3;
                if (!have[b]) {
                    have[b] = true;
                    band[b] = p.out[b](y);
                    if (b == EAR) band[b] = clamp(band[b] * 1.7f, -.55f, .55f);
                }
                l += band[b] * o.left; rr += band[b] * o.right;
            }
        }
        // ---- the receiver: its tone, its line, its keys
        float e = 0;
        m.tone_at += 1. / kRate;
        if (s.tone) {
            const auto q = exchange::sounding(exchange::Tone(s.tone), m.tone_at);
            m.tone_gain += (q.level * s.tone_level - m.tone_gain) * .02f;
            if (q.a > 0) m.hum = q.a, m.last[1] = q.b;
        } else m.tone_gain += (0 - m.tone_gain) * .02f;
        if (m.tone_gain > .0005f)
            e += (wave(m.hum * m.tone_at) + (m.last[1] > 0 ? wave(double(m.last[1]) * m.tone_at) : 0.f)) * .16f *
                 m.tone_gain;
        if (s.key && s.hold > 0) m.key = s.key;
        m.key_gain += ((s.key ? s.hold : 0) - m.key_gain) * .02f;
        m.key_at += 1. / kRate;
        if (m.key_gain > .001f) {
            const auto q = exchange::key_tone(m.key);
            e += (wave(q.a * m.key_at) + wave(q.b * m.key_at)) * .15f * m.key_gain;
        }
        m.line += (s.line - m.line) * .0008f;
        if (m.line > .0005f) {
            const float n = dice(m.noise);
            e += (n * .010f + wave(50. * m.key_at) * .004f +
                     (mix(uint32_t(m.key_at * 41.)) % 97 == 0 ? n * .035f : 0.f)) *
                 m.line;
        }
        e = m.ear(e);
        l += e * 1.0f; rr += e * .62f;                               // the receiver is at her left ear
        // ---- a box ringing
        for (int k = 0; k < 2; ++k) m.bell[k] += (s.bell[k] - m.bell[k]) * .004f;
        if (m.bell[0] + m.bell[1] > .0008f) {
            m.bell_at += 1. / kRate;
            float b = bell_sound(m.bell_at);
            const float d = m.bell_low(b);
            b += (d - b) * s.bell_far;
            l += b * m.bell[0];
            rr += b * m.bell[1];
        } else m.bell_at = 0;
        // ---- motors, tubes
        m.reel += (s.reel - m.reel) * .002f;
        if (m.reel > .0005f) {
            m.reel_at += (60. + 260. * s.reel_pitch) / kRate;
            const float n = dice(m.noise);
            const float y = (wave(m.reel_at) * .06f + wave(m.reel_at * 7.02) * .022f * s.reel_pitch +
                                n * .018f * (.2f + s.reel_pitch)) *
                            m.reel;
            l += y;
            rr += y;
        }
        m.whine += (s.whine - m.whine) * .001f;
        m.lamp += (s.lamp - m.lamp) * .001f;
        if (m.lamp > .0005f) {
            const float y = (wave(100. * m.key_at) * .010f + wave(300. * m.key_at) * .004f) * m.lamp;
            l += y;
            rr += y;
        }
        for (Ring& q : m.ring) if (q.kind != 255) { const float y = struck(q); l += y * q.left; rr += y * q.right; }
        // ---- the world outside: duller and quieter as the door shuts, then what is above on top; at twice the rate
        for (int half = 0; half < 2; ++half) {
            const int i = f + half;
            if (i >= frames) break;
            m.muffle += (s.muffle - m.muffle) * .0002f;
            m.whine_at += 15625. / 44100.;                           // 625 lines, 25 times a second: the young hear it
            const float high = m.whine > .0005f ? wave(m.whine_at) * .004f * m.whine : 0.f;
            const float add[2] = {
                (half ? l : (l + m.dull[0][1]) * .5f) + high, (half ? rr : (rr + m.dull[1][1]) * .5f) + high};
            for (int c = 0; c < 2; ++c) {
                float g = float(out[2 * i + c]) / 32768.f;
                if (m.muffle > .001f) {
                    m.dull[c][0] += (g - m.dull[c][0]) * .055f;
                    g += (m.dull[c][0] * .62f - g) * m.muffle;
                } else m.dull[c][0] = g;
                float y = g + add[c] * .82f;
                peak = (std::max)(peak, std::fabs(add[c])); power += add[c] * add[c];
                y = y > .9f    ? .9f + (y - .9f) / (1 + (y - .9f) * 10)
                    : y < -.9f ? -.9f + (y + .9f) / (1 - (y + .9f) * 10)
                               : y;
                out[2 * i + c] = int16_t(clamp(y, -1, 1) * 32767.f);
            }
        }
        m.dull[0][1] = l; m.dull[1][1] = rr;
    }
    g_peak = peak;
    g_rms = std::sqrt(power / float((std::max)(1, frames * 2)));
}
}  }  // namespace trmod::machsnd
