// Offline test for machine_synth.cpp: the tones are the right ones, nothing clips or sticks, a recording goes through
// the machine's band and ends, the tunes go round. machine_synth_test wav DIR writes everything as WAV files to listen to.
#define NOMINMAX
#include <windows.h>
#include "../src/machine_synth.h"
#include "../src/exchange.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace trmod;
using namespace trmod::machsnd;
static int bad = 0;
static void expect(bool ok, const char* what, double got = 0) {
    if (!ok || got) printf("%s %-78s %.4f\n", ok ? "ok  " : "BAD ", what, got);
    else printf("ok   %s\n", what);
    bad += !ok;
}
static void wav(const std::string& path, const std::vector<int16_t>& v, int rate, int ch) {
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") || !f) return;
    const uint32_t n = uint32_t(v.size() * 2);
    uint32_t h[11] = {0x46464952, 36 + n, 0x45564157, 0x20746D66, 16, uint32_t(1 | ch << 16), uint32_t(rate),
        uint32_t(rate * ch * 2), uint32_t(ch * 2 | 16 << 16), 0x61746164, n};
    fwrite(h, 4, 11, f); fwrite(v.data(), 2, v.size(), f); fclose(f);
}
static double power_at(const std::vector<int16_t>& v, double hz) {       // left channel, 44.1 kHz stereo
    double re = 0, im = 0; const size_t n = v.size() / 2;
    for (size_t i = 0; i < n; ++i) {
        const double w = .5 - .5 * std::cos(6.283185307 * i / n), a = 6.283185307 * hz * i / 44100.;
        re += v[2 * i] * w * std::cos(a);
        im += v[2 * i] * w * std::sin(a);
    }
    return std::sqrt(re * re + im * im) / n;
}
static std::vector<int16_t> play(const Scene& s, double seconds, bool settle = true) {
    publish(s);
    if (settle) { std::vector<int16_t> a(2 * 2205); render(a.data(), 2205); }
    std::vector<int16_t> v(size_t(seconds * 44100) * 2);
    for (size_t at = 0; at < v.size() / 2; at += 735)
        render(v.data() + at * 2, int((std::min)(size_t(735), v.size() / 2 - at)));
    return v;
}
static double loud(const std::vector<int16_t>& v) {
    double s = 0;
    for (int16_t x : v) s += double(x) * x;
    return std::sqrt(s / (v.size() + 1)) / 32768;
}
static int top(const std::vector<int16_t>& v) {
    int m = 0;
    for (int16_t x : v) m = (std::max)(m, std::abs(int(x)));
    return m;
}
// A recording as the machines play one (speech.h gives it): here a buzz with every harmonic up to ten kilohertz, 24000 a second.
static std::vector<int16_t> recorded(double seconds, float level, Band b) {
    static std::vector<int16_t> clip;
    clip.resize(size_t(seconds * 24000));
    for (size_t i = 0; i < clip.size(); ++i) { double y = 0; for (int h = 1; h < 50; ++h) y += std::sin(6.283185307 * 200 * h * double(i) / 24000) / h; clip[i] = int16_t(y * 6000); }
    reset();
    Scene s; s.active = true;
    Channel& c = s.channel[0];
    static unsigned serial = 0;
    c.kind = 9; c.serial = ++serial; c.length = float(seconds); c.level = level;
    c.clip = clip.data(); c.frames = uint32_t(clip.size()); c.rate = 24000;
    s.outlet[0] = {0, uint8_t(b), 1, 1};
    std::vector<int16_t> out(size_t((seconds + .2) * 44100) * 2);
    for (size_t at = 0; at < out.size() / 2; at += 735) {
        c.into = float(double(at) / 44100);
        publish(s);
        render(out.data() + at * 2, int((std::min)(size_t(735), out.size() / 2 - at)));
    }
    return out;
}
int main(int argc, char** a) {
    tune_length(0);
    if (argc > 2 && !strcmp(a[1], "wav")) {
        const std::string d = a[2];
        for (int t = 0; t < kTunes; ++t) {
            std::vector<int16_t> v;
            for (double s = 0; s < tune_length(t); s += 1. / kRate)
                v.push_back(int16_t((std::max)(-1.f, (std::min)(1.f, tune(t, s))) * 32000));
            wav(d + "/tune" + std::to_string(t) + ".wav", v, kRate, 1);
        }
        for (int k = 0; k < kShots; ++k) {
            reset();
            shot(Shot(k), 1, 1, k == PAGER ? 2.f : 0.f);
            Scene s;
            s.active = true;
            wav(d + "/shot" + std::to_string(k) + ".wav", play(s, 2, false), 44100, 2);
        }
        return 0;
    }
    using exchange::Tone;
    // ---- tones, through the receiver
    {
        reset(); Scene s; s.active = true; s.tone = uint8_t(Tone::Dial); s.tone_level = 1;
        const auto v = play(s, 1);
        const double p350 = power_at(v, 350), p440 = power_at(v, 440), p450 = power_at(v, 450);
        expect(p350 > 100 && std::fabs(p440 / p350 - 1) < .15 && p450 < p440 * .05, "dial tone: 350 and 440, not 450",
            p440 / p350);
        s.tone = uint8_t(Tone::Ringing);
        s.tone_age = 0;
        const auto w = play(s, 3, false);
        expect(power_at(w, 400) > 5 * power_at(w, 350), "ringing: 400 and 450", power_at(w, 450) / power_at(w, 400));
        Scene k;
        k.active = true;
        k.key = '5';
        k.hold = 1;
        reset();
        const auto x = play(k, .5);
        expect(power_at(x, 770) > 50 && power_at(x, 1336) > 50 && power_at(x, 852) < power_at(x, 770) * .05,
            "key 5: 770 and 1336", power_at(x, 1336) / power_at(x, 770));
        expect(top(v) < 20000 && top(v) > 2500, "at a level one can bear", top(v));
    }
    {
        reset();
        Scene s;
        publish(s);
        std::vector<int16_t> v(4410, 1234);
        render(v.data(), 2205);
        bool same = true;
        for (int16_t x : v) same = same && x == 1234;
        expect(same, "nothing playing: the game's sound is not touched");
    }
    {
        reset();
        Scene s;
        s.active = true;
        s.muffle = 1;
        publish(s);
        std::vector<int16_t> v(88200 * 2);
        for (size_t i = 0; i < v.size() / 2; ++i)
            v[2 * i] = v[2 * i + 1] = int16_t(
                6000 * (std::sin(6.2831853 * 200 * i / 44100.) + std::sin(6.2831853 * 5000 * i / 44100.)));
        render(v.data(), int(v.size() / 2));
        std::vector<int16_t> t(v.end() - 44100, v.end());
        expect(power_at(t, 5000) < .15 * power_at(t, 200) && power_at(t, 200) > 500,
            "behind the door the street is dull", power_at(t, 5000) / power_at(t, 200));
    }
    // ---- shots end, and none is far too loud
    {
        bool ends = true, fair = true, sounds = true;
        for (int k = 0; k < kShots; ++k) {
            reset();
            shot(Shot(k), 1, 1, k == PAGER ? 2.f : 0.f);
            Scene s;
            s.active = true;
            const auto v = play(s, 2.2, false);
            std::vector<int16_t> tail(v.end() - 8820, v.end());
            ends = ends && top(tail) < 30;
            fair = fair && top(v) < 32700;
            if (top(v) < 500) {
                sounds = false;
                printf("  shot %d is silent\n", k);
            }
        }
        expect(ends, "every noise ends");
        expect(fair && sounds, "and can be heard");
    }
    // ---- tunes
    {
        bool ok = true;
        for (int t = 0; t < kTunes; ++t) {
            double s2 = 0;
            float hi = 0;
            int n = 0;
            for (double s = 0; s < tune_length(t); s += .00091) {
                const float y = tune(t, s);
                s2 += y * y;
                hi = (std::max)(hi, std::fabs(y));
                ++n;
            }
            const double r = std::sqrt(s2 / n);
            printf("       tune %d  %5.1f s  rms %.3f  top %.2f\n", t, tune_length(t), r, hi);
            ok = ok && r > .035 && r < .30 && hi < 1.2;
        }
        expect(ok, "nine tunes of one loudness, more or less");
    }
    // ---- recordings
    {
        const auto v = recorded(1.5, 1, ROOM);
        size_t last = 0;
        for (size_t i = 0; i < v.size() / 2; ++i) if (std::abs(int(v[2 * i])) > 300) last = i;
        expect(std::fabs(last / 44100. - 1.5) < .05, "a recording ends when it ends", last / 44100.);
        expect(loud(v) > .02 && top(v) < 32000, "loud enough, not too loud", loud(v));
        expect(loud(recorded(1, .4f, ROOM)) < .55 * loud(v), "a quiet one is quiet");
        const auto e = recorded(1.5, 1, EAR);
        double high = 0, mid = 0;
        for (int h = 5000; h < 9000; h += 400) high += power_at(e, h);
        for (int h = 600; h < 2600; h += 200) mid += power_at(e, h);
        expect(high < mid * .1, "the line carries 300 to 3400", high / mid);
    }
    // ---- cost
    {
        reset();
        Scene s;
        s.active = true;
        s.tone = uint8_t(Tone::Ringing);
        s.tone_level = 1;
        s.line = 1;
        s.lamp = 1;
        s.bell[0] = s.bell[1] = .5f;
        for (int i = 0; i < 4; ++i) {
            Channel& c = s.channel[i];
            c.kind = uint8_t(i == 3 ? 9 : 1);
            c.id = int16_t(i * 2 + 1);
            c.serial = 50u + i;
            c.length = 60;
            c.hiss = 1;
            if (i == 3) { static std::vector<int16_t> clip(24000 * 60, int16_t(900)); c.clip = clip.data(); c.frames = uint32_t(clip.size()); c.rate = 24000; }
            s.outlet[i] = {uint8_t(i), uint8_t(i), .3f, .3f};
            s.outlet[i + 5] = {uint8_t(i), OUTSIDE, .1f, .2f};
        }
        for (int i = 0; i < 4; ++i) s.channel[i].into = 20;
        publish(s);
        std::vector<int16_t> v(11760);
        const auto used = [] { FILETIME a, b, k, u; GetThreadTimes(GetCurrentThread(), &a, &b, &k, &u); return (double(u.dwHighDateTime) * 4294967296. + u.dwLowDateTime) / 10000.; };      // the processor's time, not the clock's: the PC may be busy
        const double t0 = used();
        for (int i = 0; i < 60; ++i) render(v.data(), 5880);
        const double ms = used() - t0;
        expect(ms / (60 * 5880 / 44.1) < .30, "share of one processor with everything on at once",
            ms / (60 * 5880 / 44.1));
    }
    printf("RESULT %s (%d bad)\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}
