// The weather and the hour the player chose (Customize, [weather] in trr.ini, the test channel), laid over
// Westborough's own forecast and clock (home_weather.h, home_daylight.h). Header only; every value is an atomic, so
// the render thread, the sound thread and the game thread may all read. tick() belongs to the render thread.
#pragma once
#include <atomic>
#include <cmath>
#include "home_weather.h"

namespace trmod { namespace weather {
enum Kind : int { Clear = 0, Rain = 1, Snow = 2 };
constexpr int kAuto = 3;                       // the forecast decides (rain showers; it never snows by itself)
constexpr float kHours[5] = {-1.f, 7.f, 12.5f, 18.6f, 23.f};   // Auto, Morning, Noon, Evening, Night

struct State {
    std::atomic<int> mode{kAuto};
    // The panel displays the requested mode. The mixer, tyres and renderer
    // follow the mode that actually produced the latest precipitation.
    std::atomic<int> applied{kAuto};
    std::atomic<int> time{0};                  // index into kHours
    std::atomic<float> rain{0}, snow{0}, wet{0}, cover{0};
    std::atomic<float> shown{-1.f};            // the hour on show while the player's choice is in force (-1: the clock)
    std::atomic<float> forecast_rate{0}, forecast_wet{0};
    // the Lara's Home panel's settings
    std::atomic<float> strength{1.f};          // how hard the rain or the snow the player chose falls (0.1..1)
    std::atomic<int> speed{1};                 // how fast it all changes: 0 slow, 1 natural, 2 fast, 3 at once
    std::atomic<float> wet_scale{1.f};         // the wet ground and its pools, as drawn (0..1.5)
    std::atomic<bool> tracks{true};            // cars and walkers cut tracks in the snow
};
inline State& state() { static State s; return s; }

inline int mode() { return state().mode.load(std::memory_order_relaxed); }
inline void set_mode(int m) { state().mode.store(m < 0 || m > kAuto ? kAuto : m, std::memory_order_relaxed); }
inline int time_choice() { return state().time.load(std::memory_order_relaxed); }
inline void set_time_choice(int i) { state().time.store(i < 0 || i > 4 ? 0 : i, std::memory_order_relaxed); }

constexpr int kSpeeds = 4;
inline float strength() { return state().strength.load(std::memory_order_relaxed); }
inline void set_strength(float s) { state().strength.store(s < .1f ? .1f : (s > 1.f ? 1.f : s), std::memory_order_relaxed); }
inline int speed() { return state().speed.load(std::memory_order_relaxed); }
inline void set_speed(int i) { state().speed.store(i < 0 || i >= kSpeeds ? 1 : i, std::memory_order_relaxed); }
inline float wet_scale() { return state().wet_scale.load(std::memory_order_relaxed); }
inline void set_wet_scale(float s) { state().wet_scale.store(s < 0.f ? 0.f : (s > 1.5f ? 1.5f : s), std::memory_order_relaxed); }
inline bool tracks() { return state().tracks.load(std::memory_order_relaxed); }
inline void set_tracks(bool on) { state().tracks.store(on, std::memory_order_relaxed); }
// The ground at once dry and bare (what falls goes on falling).
inline void clear_ground() {
    state().cover.store(0.f, std::memory_order_relaxed);
    state().wet.store(0.f, std::memory_order_relaxed);
}

inline float rain() { return state().rain.load(std::memory_order_relaxed); }         // 0..1 falling now
inline float snow() { return state().snow.load(std::memory_order_relaxed); }         // 0..1 falling now
inline float wet() { return state().wet.load(std::memory_order_relaxed); }           // 0..1 ground wetness
inline float snow_cover() { return state().cover.load(std::memory_order_relaxed); }  // 0..1 snow lying
inline Kind kind() {
    const int m = mode();
    if (m != kAuto) return static_cast<Kind>(m);
    return rain() > 0.02f ? Rain : Clear;
}
inline void set(Kind k) { set_mode(k); }
// 0..24 fixes the hour, below 0 lets the clock run. (The panel's five choices go through set_time_choice.)
inline void set_time(float hour) {
    if (hour < 0) { state().time.store(0, std::memory_order_relaxed); return; }
    int best = 1;
    for (int i = 2; i < 5; ++i)
        if (std::fabs(kHours[i] - hour) < std::fabs(kHours[best] - hour)) best = i;
    state().time.store(best, std::memory_order_relaxed);
}

// The forecast's rain as it is now (Auto follows it). Fed by the render thread before tick().
inline void feed(float rate, float water) {
    state().forecast_rate.store(rate, std::memory_order_relaxed);
    state().forecast_wet.store(water, std::memory_order_relaxed);
}

inline float toward(float x, float goal, float step) {
    return x < goal ? std::fmin(goal, x + step) : std::fmax(goal, x - step);
}

// Rain starts in a few seconds; the ground takes longer to soak and much longer to dry. Snow settles slowly, melts
// slowly in the dry and quickly in the rain. dt in seconds.
inline void tick(float dt, int m = mode()) {
    if (!(dt > 0)) return;
    if (dt > 0.25f) dt = 0.25f;
    static const float kPace[kSpeeds] = {.35f, 1.f, 4.f, 1e4f};   // (at once: every goal reached in this tick)
    dt *= kPace[speed()];
    State& s = state();
    const float str = strength();
    float r = s.rain.load(std::memory_order_relaxed), n = s.snow.load(std::memory_order_relaxed);
    float w = s.wet.load(std::memory_order_relaxed), c = s.cover.load(std::memory_order_relaxed);
    if (m == kAuto) {
        r = toward(r, s.forecast_rate.load(std::memory_order_relaxed), dt / 3.f);
        n = toward(n, 0.f, dt / 5.f);
        w = toward(w, s.forecast_wet.load(std::memory_order_relaxed), dt / 6.f);
    } else {
        r = toward(r, m == Rain ? str : 0.f, dt / 4.f);
        n = toward(n, m == Snow ? str : 0.f, dt / 5.f);
        if (r > 0.05f) w = toward(w, 1.f, dt * r / 18.f);          // soaked after some 18 s of full rain
        else w = toward(w, c > 0.2f ? 0.15f : 0.f, dt / (n > 0.05f ? 25.f : 90.f));   // dries in a minute and a half
    }
    if (n > 0.05f) { if (c < str) c = toward(c, str, dt * n / 45.f); }   // a full cover after some 45 s of snow
    else c = toward(c, 0.f, dt * (r > 0.05f ? 1.f / 20.f : 1.f / 120.f));
    if (c > 0 && n <= 0.05f) w = std::fmax(w, std::fmin(0.6f, c));   // melting snow leaves the ground wet
    s.rain.store(r, std::memory_order_relaxed); s.snow.store(n, std::memory_order_relaxed);
    s.wet.store(w, std::memory_order_relaxed); s.cover.store(c, std::memory_order_relaxed);

    // The hour: moves the short way round the clock towards the chosen one, a few hours a second.
    const float goal = kHours[time_choice()];
    float h = s.shown.load(std::memory_order_relaxed);
    if (goal < 0) h = -1.f;
    else if (h < 0) h = goal;
    else {
        float d = goal - h;
        if (d > 12.f) d -= 24.f;
        if (d < -12.f) d += 24.f;
        const float step = dt * 4.f;
        h += std::fabs(d) <= step ? d : (d > 0 ? step : -step);
        if (h < 0) h += 24.f;
        if (h >= 24.f) h -= 24.f;
    }
    s.shown.store(h, std::memory_order_relaxed);
    s.applied.store(m, std::memory_order_release);
}

// What the renderer and the mixer use: the player's explicit choice (Clear, Rain, Snow) wins everywhere and in every
// scene; only Auto lets a scene's scripted shower, a test override, or the forecast decide.
inline Fall effective(int ticks) {
    if (state().applied.load(std::memory_order_acquire) != kAuto) return Fall{rain(), wet()};
    const Mode test = override_mode().load();
    const float scene = shower().load();
    if (scene >= 0 || test != Mode::Auto) return current(ticks, test);
    return Fall{rain(), wet()};
}
// The clock the light is taken from: a scene's own hour, the player's, or the town's.
inline int light_ticks(int ticks) {
    float h = test_hour().load(std::memory_order_relaxed);
    if (h < 0) {
        const int scene = exposure().load();
        if (scene >= 0) return scene;
        h = state().shown.load(std::memory_order_relaxed);
        if (h < 0) return ticks;
    }
    int t = static_cast<int>((h * 60.f - 480.f) * 90.f);
    if (t < 0) t += 1440 * 90;
    return t;
}
} }
