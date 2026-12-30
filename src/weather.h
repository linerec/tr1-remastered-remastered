// The weather and the hour the player chose (Customize, [weather] in trr.ini, the test channel), laid over
// the year's weather and the town's clock (home_weather.h, home_daylight.h). Header only; every value is an atomic, so
// the render thread, the sound thread and the game thread may all read. tick() belongs to the render thread.
#pragma once
#include <atomic>
#include <cmath>
#include "home_weather.h"
#include "strip_link.h" // JOY strip

namespace trmod { namespace weather {
enum Kind : int { Clear = 0, Rain = 1, Snow = 2, Fog = 4 };
constexpr int kAuto = 3, kModes = 5;           // 3: the day decides (year_air.h)
constexpr float kHours[5] = {-1.f, 7.f, 12.5f, 18.6f, 23.f};   // Auto, Morning, Noon, Evening, Night

struct State {
    std::atomic<int> mode{kAuto};
    std::atomic<bool> visit{false};            // the thing in the fog brings its own weather (sea_show.h): the day decides, with that over it
    // The panel displays the requested mode. The mixer, tyres and renderer
    // follow the mode that actually produced the latest precipitation.
    std::atomic<int> applied{kAuto};
    std::atomic<int> time{0};                  // index into kHours
    std::atomic<float> rain{0}, snow{0}, wet{0}, cover{0};
    std::atomic<float> pools{0};                // 0..1 how much water stands: slow to gather, slower to go
    std::atomic<float> shown{-1.f};            // the hour on show while the player's choice is in force (-1: the clock)
    std::atomic<float> forecast_rate{0}, forecast_wet{0}, forecast_snow{0}, forecast_cover{0};
    std::atomic<float> cloud{0}, fog{0}, wind{.2f}, from_x{-.7f}, from_z{-.7f};    // as the day has them, whatever falls
    std::atomic<float> low{0}, fret{1};          // mist on the water; how far the sea's fog has come in (year_air.h)
    std::atomic<float> here{1}, top{40}, creep{0}, warm{12}, damp{.8f};   // how much of the fog is where the lens is; how high it reaches (m); mist to the knees; degrees, 0..1
    std::atomic<int> sort{0};                    // of the fog (year::Fogs)
    std::atomic<float> thick{0};                 // the fog as it is now: it gathers and goes by degrees
    std::atomic<bool> hurry{false};            // the date was changed: everything at once
    // the Lara's Home panel's settings
    std::atomic<float> strength{1.f};          // how hard the rain or the snow the player chose falls (0.1..1)
    std::atomic<int> speed{1};                 // how fast it all changes: 0 slow, 1 natural, 2 fast, 3 at once
    std::atomic<float> wet_scale{1.f};         // the wet ground and its pools, as drawn (0..1.5)
    std::atomic<bool> tracks{true};            // cars and walkers cut tracks in the snow
};
inline State& state() { static State s; return s; }

inline int mode() { return state().visit.load(std::memory_order_relaxed) ? kAuto : state().mode.load(std::memory_order_relaxed); }
inline void set_mode(int m) { state().mode.store(m < 0 || m >= kModes ? kAuto : m, std::memory_order_relaxed); }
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
    state().pools.store(0.f, std::memory_order_relaxed);
}

inline float rain() { return state().rain.load(std::memory_order_relaxed); }         // 0..1 falling now
inline float snow() { return state().snow.load(std::memory_order_relaxed); }         // 0..1 falling now
inline float wet() { return state().wet.load(std::memory_order_relaxed); }           // 0..1 ground wetness
inline float pools() { return state().pools.load(std::memory_order_relaxed); }       // 0..1 standing water
// The same in the streets and on the hill, where it is a skin and no layer: a light snow, too, closes over them in time.
inline float street_cover(float c) { return c <= 0 ? 0.f : std::fmin(1.f, c * (4.1f - 3.1f * c)); }
inline float snow_cover() { return state().cover.load(std::memory_order_relaxed); }  // 0..1 snow lying
inline Kind kind() {
    const int m = mode();
    if (m != kAuto) return static_cast<Kind>(m);
    return rain() > 0.02f ? Rain : state().thick.load(std::memory_order_relaxed) > .25f ? Fog : Clear;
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
inline void feed(float rate, float water, float snow_ = 0.f, float lying = 0.f) {
    state().forecast_rate.store(rate, std::memory_order_relaxed);
    state().forecast_wet.store(water, std::memory_order_relaxed);
    state().forecast_snow.store(snow_, std::memory_order_relaxed);
    state().forecast_cover.store(lying, std::memory_order_relaxed);
}
// Cloud without rain, fog and wind. A sky the player chose is the sky he chose; the wind is the day's all the same.
inline float cloud() { if(strip::evening()) return strip::deck; /* JOY strip */ return mode() == kAuto ? state().cloud.load(std::memory_order_relaxed) : 0.f; }
// The fog in the whole town, and at the lens; one the player asked for is everywhere. How high it is, and what hangs over the ground alone.
inline float fog_all() { if(float a=strip::mist.load(); a>0) return a; /* JOY strip */ return state().thick.load(std::memory_order_relaxed); }
inline float fret() { return mode() == kAuto ? state().fret.load(std::memory_order_relaxed) : 1.f; }
inline float fog() { if(float a=strip::mist.load(); a>0) return a; /* JOY strip */ return fog_all() * (mode() == kAuto ? state().here.load(std::memory_order_relaxed) : 1.f); }
inline float fog_top() {
    if(strip::flying && strip::mist>.3f) return 36.f+360.f*(strip::mist.load()-.3f); // JOY strip
    return mode() == kAuto ? state().top.load(std::memory_order_relaxed) : 40.f;
}
inline float creep() { return mode() == kAuto ? state().creep.load(std::memory_order_relaxed) : mode() == Fog ? .35f : 0.f; }
inline float low() { return mode() == kAuto ? state().low.load(std::memory_order_relaxed) : 0.f; }
inline float wind() { return state().wind.load(std::memory_order_relaxed); }

inline float toward(float x, float goal, float step) {
    return x < goal ? std::fmin(goal, x + step) : std::fmax(goal, x - step);
}

// Rain starts in a few seconds; the ground takes longer to soak and much longer to dry. Snow settles slowly, melts
// slowly in the dry and quickly in the rain. dt in seconds.
inline void tick(float dt, int m = mode()) {
    if (!(dt > 0)) return;
    if (dt > 0.25f) dt = 0.25f;
    static const float kPace[kSpeeds] = {.35f, 1.f, 4.f, 1e4f};   // (at once: every goal reached in this tick)
    State& s = state();
    dt *= s.hurry.exchange(false) ? 1e4f : kPace[speed()];
    const float str = strength();
    float r = s.rain.load(std::memory_order_relaxed), n = s.snow.load(std::memory_order_relaxed);
    float w = s.wet.load(std::memory_order_relaxed), c = s.cover.load(std::memory_order_relaxed);
    if (m == kAuto) {
        r = toward(r, s.forecast_rate.load(std::memory_order_relaxed), dt / 3.f);
        n = toward(n, s.forecast_snow.load(std::memory_order_relaxed), dt / 5.f);
        w = toward(w, s.forecast_wet.load(std::memory_order_relaxed), dt / 6.f);
    } else {
        r = toward(r, m == Rain ? str : 0.f, dt / 4.f);
        n = toward(n, m == Snow ? str : 0.f, dt / 5.f);
        if (r > 0.05f) w = toward(w, 1.f, dt * r / 18.f);          // soaked after some 18 s of full rain
        else w = toward(w, c > 0.2f ? 0.15f : 0.f, dt / (n > 0.05f ? 25.f : 90.f));   // dries in a minute and a half
    }
    const float lying = s.forecast_cover.load(std::memory_order_relaxed);
    if (m == kAuto) {                                            // what lies is the day's too; a May flurry only greys the grass
        const float goal_ = std::fmax(lying, n > 0.05f ? .10f : 0.f);
        c = toward(c, goal_, dt / (goal_ > c ? 12.f : 20.f));
    } else if (n > 0.05f) { if (c < str) c = toward(c, str, dt * n / 45.f); }   // a full cover after some 45 s of snow
    else c = toward(c, 0.f, dt * (r > 0.05f ? 1.f / 20.f : 1.f / 120.f));
    if (c > 0 && n <= 0.05f) w = std::fmax(w, std::fmin(0.6f, c));   // melting snow leaves the ground wet
    {   // Water runs together only once the ground is soaked, and stands when the tar round it is dry again.
        const float p = s.pools.load(std::memory_order_relaxed);
        s.pools.store(r > .05f && w > .5f ? toward(p, std::fmin(1.f, .25f + r), dt * r / 45.f) : toward(p, 0.f, dt / 260.f), std::memory_order_relaxed);
    }
    {   // Fog rolls in within some ten seconds and takes longer to go.
        const float f = s.thick.load(std::memory_order_relaxed), to = m == kAuto ? s.fog.load(std::memory_order_relaxed) : m == Fog ? .35f + .65f * str : 0.f;
        s.thick.store(toward(f, to, dt / (to > f ? 11.f : 16.f)), std::memory_order_relaxed);
    }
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
// The clock the light is taken from: the player's own choice wins in every scene, as the weather's does; then a scene's hour, then
// the town's. (A scene's hour came first: with Night chosen, the telephone in the study lit up an afternoon and rang off into night.)
inline int light_ticks(int ticks) {
    if(strip::evening()) return int((strip::lastLight-8)*5400); // JOY strip
    if(strip::mist>0) return 15*60*90; // JOY strip
    float h = test_hour().load(std::memory_order_relaxed);
    if (h < 0) {
        h = state().shown.load(std::memory_order_relaxed);
        const int scene = exposure().load();
        if (h < 0) return scene >= 0 ? scene : ticks;
    }
    int t = static_cast<int>((h * 60.f - 480.f) * 90.f);
    if (t < 0) t += 1440 * 90;
    return t;
}
} }
