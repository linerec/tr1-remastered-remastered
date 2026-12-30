// See city_nods.h.
#include "city_nods.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

#include "almanac.h"
#include "city_data.h"
#include "city_bloom.h" // JOY bloom
#include "city_market.h"
#include "weather.h"
#include "year.h"

namespace trmod { namespace city {
namespace {
constexpr uint32_t kWhen = 0x2000;      // WHEN of nods.py
constexpr float kX0 = kX * 1024.f, kZ0 = kZ * 1024.f, kY0 = 2560.f, kPi = 3.14159265f, kM = 434.f;
constexpr float kNear = 130.f * 1024.f; // beyond this nothing moves

enum Kind { PLAIN, SCARF, BAG, TOP, SWING, BALLOON, DRESS, SPOUT, LANTERN, PICTURE, CROW };
struct Name { const char* prop; Kind kind; };
constexpr Name kNames[] = {{"nod_scarf", SCARF}, {"nod_bag", BAG}, {"nod_top", TOP}, {"nod_swing_hat", SWING}, {"nod_red_balloon", BALLOON},
                           {"nod_wedding_dress", DRESS}, {"nod_spout", SPOUT}, {"nod_lantern", LANTERN}, {"nod_lantern_out", LANTERN},
                           {"nod_tv_picture0", PICTURE}, {"nod_tv_picture1", PICTURE}, {"nod_crow", CROW}};
struct Row {
    uint32_t thing, seed;
    Kind kind;
    float p[3], yaw;                    // city units, y up; yaw as Thing has it
    int turn;                           // which of two pictures, which door, which crow
};
struct State {                          // what the control thread tells the render thread
    std::vector<uint8_t> show;          // by row: 0 hidden, 1 as it lies in the file, 2 moving
    double tick = 0;
    float swing = .035f, gust = 1;
    float pushed = 0, speed = 0, last = 0; // JOY bots
    bool touching = false;
    float ball[3] = {}, ball0[3] = {};
    bool away = false;                  // the balloon is off its lamp
};
std::mutex gate;
const void* file_ = nullptr;
std::vector<Row> rows;
State now;
Air sky;
// control thread only
struct { float p[3], v[3]; int mode, still; } ball;     // mode 0 tied, 1 follows, 2 goes home
int crows = 0, unseen = 0;
bool saw = false, wet_enough = false, spouts = false;
// The market's bare frames, by pitch (city_market_plan.h): up -1 not known yet, wait: ticks it has been kept back while she looks.
struct Frame { uint32_t thing; unsigned pitch; float p[3]; int8_t up; int wait; };
std::vector<Frame> frames;
int frames_day = -1;
float frames_hour = -9;
// render thread only
std::vector<uint8_t> hidden;
const void* hidden_of = nullptr;

struct Q { float x, y, z, w; };
Q mul(Q a, Q b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
Q about(int axis, float a) { Q q = {0, 0, 0, std::cos(a / 2)}; (&q.x)[axis] = std::sin(a / 2); return q; }

// The rows of the open city file; gate held.
bool table() {
    size_t bytes = 0;
    const void* f = section("THNG", bytes);
    if (f == file_) return f != nullptr;
    file_ = f;
    rows.clear();
    now = State{};
    ball.mode = 0;
    crows = 0;
    if (!f) return false;
    int number[sizeof kNames / sizeof kNames[0]];
    for (size_t i = 0; i < sizeof kNames / sizeof kNames[0]; ++i) number[i] = prop(kNames[i].prop);
    const auto* t = static_cast<const Thing*>(f);
    const uint32_t first = first_prop();
    for (size_t i = 0; i < bytes / sizeof(Thing); ++i) {
        if (!(t[i].flags & kWhen)) continue;
        // ocean.py (SHIP.flag) shares bit 0x2000 with nods.py (kWhen); never let seasonal nods hide the liner or its berth gear.
        if (t[i].p[0] > 440.f * 1024.f && t[i].p[2] > 150.f * 1024.f && t[i].p[2] < 300.f * 1024.f) continue;
        Row r = {uint32_t(i), t[i].seed, PLAIN, {t[i].p[0], t[i].p[1], t[i].p[2]}, t[i].yaw * (2 * kPi / 65536), int(t[i].seed >> 25)};
        for (size_t k = 0; k < sizeof kNames / sizeof kNames[0]; ++k)
            if (int(t[i].mesh - first) == number[k]) {
                r.kind = kNames[k].kind;
                if (r.kind == PICTURE) r.turn = kNames[k].prop[14] - '0';
            }
        if (r.kind == BALLOON) std::memcpy(ball.p, r.p, sizeof ball.p);
        if (r.kind == CROW) crows = (std::max)(crows, 0);
        rows.push_back(r);
    }
    std::memcpy(now.ball, ball.p, sizeof now.ball);
    std::memcpy(now.ball0, ball.p, sizeof now.ball0);
    now.show.assign(rows.size(), 1);
    frames.clear();
    frames_day = -1;
    const int stall = prop("stall");
    for (size_t i = 0; stall >= 0 && i < bytes / sizeof(Thing); ++i)
        if (int(t[i].mesh - first) == stall) frames.push_back({uint32_t(i), 0, {t[i].p[0], t[i].p[1], t[i].p[2]}, -1, 0});
    std::vector<size_t> by(frames.size());              // the same order as city_market.cpp counts them in
    for (size_t i = 0; i < by.size(); ++i) by[i] = i;
    std::sort(by.begin(), by.end(), [](size_t a, size_t b) { return market::along_rows(frames[a].p[0], frames[a].p[2]) < market::along_rows(frames[b].p[0], frames[b].p[2]); });
    for (size_t i = 0; i < by.size(); ++i) frames[by[i]].pitch = unsigned(i);
    return true;
}

bool in_season(uint32_t seed, const Air& a) {
    // fit_s_goods3: loose boxes follow their own keeper, even on a missed day.
    if (seed >> 24 == 0x6du) {
        const auto p = market::pitch(seed & 0xffffu, a.day, a.hour, a.rain, year::holiday(a.day));
        return p.keeper;
    }
    if (seed >> 24 == 0x6fu)
        return unsigned(almanac::date(a.day).weekday) == (seed & 7u) && a.hour < 13.f;
    if (seed & (1u << 31)) {
        if (!within_days(seed, a.day)) return false; // JOY bloom
        const int h0 = int(seed >> 18 & 31u), h1 = int(seed >> 23 & 31u);
        if (h0 != h1) {
            const bool hin = h0 < h1 ? (a.hour >= float(h0) && a.hour < float(h1)) : (a.hour >= float(h0) || a.hour < float(h1));
            if (!hin) return false;
        }
        return true;
    }
    const int month = seed >> 10 & 15, day = seed >> 14 & 31;
    const float from = float(seed & 31) + (seed & (1u << 22) ? .5f : 0.f);
    const float to = float(seed >> 5 & 31) + (seed & (1u << 23) ? .5f : 0.f);
    if (from != to) {
        const bool in = from < to ? a.hour >= from && a.hour < to : a.hour >= from || a.hour < to;
        if (!in) return false;
    }
    if (month) {
        const auto d = almanac::date(a.day);
        if (d.month != month || (day && d.day != day)) return false;
    }
    if (seed >> 19 & 1 && !wet_enough) return false;
    if (seed >> 20 & 1 && a.snow < .25f) return false;
    if (seed >> 21 & 1 && (a.rain > .05f || a.wet > .4f)) return false;
    return true;
}

// It rises to the end of its string beside her, a little behind, and lags as a balloon does.
void follow(const Row& r, const float her[3], const Walker& w, Blocked blocked) {
    const float dx = her[0] - r.p[0], dz = her[2] - r.p[2], home = std::hypot(dx, dz), speed = std::hypot(w.vx, w.vz);
    const float off = std::hypot(her[0] - ball.p[0], her[2] - ball.p[2]);
    if (ball.mode == 0 && home < 2.4f * kM && speed > 6.f && speed < 90.f && !w.riding) { ball.mode = 1; ball.still = 0; ball.v[0] = ball.v[1] = ball.v[2] = 0; }
    if (ball.mode == 1) {
        ball.still = speed < 3.f ? ball.still + 1 : 0;
        if (w.riding || off > 30.f * kM || home > 95.f * 1024.f || ball.still > 30 * 45) ball.mode = 2;
    }
    if (ball.mode == 2 && home < 5.f * kM && !w.riding && speed > 6.f && std::hypot(ball.p[0] - r.p[0], ball.p[2] - r.p[2]) > 6.f * kM) ball.mode = 1;
    if (ball.mode == 0) return;
    float want[3];
    if (ball.mode == 1) {
        const float t = float(now.tick) / 30.f, l = (std::max)(1.f, std::hypot(w.lx, w.lz)), sx = w.lz / l, sz = -w.lx / l;
        want[0] = her[0] - w.lx / l * .9f * kM + sx * .8f * kM + 40.f * std::sin(t * .9f);
        want[1] = her[1] + 2.05f * kM + 45.f * std::sin(t * 1.3f);
        want[2] = her[2] - w.lz / l * .9f * kM + sz * .8f * kM + 40.f * std::cos(t * .7f);
    } else {
        const float d = std::hypot(ball.p[0] - r.p[0], ball.p[2] - r.p[2]);
        want[0] = r.p[0]; want[2] = r.p[2];
        want[1] = r.p[1] + (d > 2.f * kM ? 5.5f * kM : 0.f);        // home over the roofs of stalls and cars
        if (d < 12.f && std::fabs(ball.p[1] - r.p[1]) < 12.f) { ball.mode = 0; std::memcpy(ball.p, r.p, sizeof ball.p); return; }
    }
    const float most = (ball.mode == 1 ? 4.2f : 1.6f) * kM / 30.f;
    for (int k = 0; k < 3; ++k) ball.v[k] += (want[k] - ball.p[k]) * .012f - ball.v[k] * .13f;
    const float v = std::sqrt(ball.v[0] * ball.v[0] + ball.v[1] * ball.v[1] + ball.v[2] * ball.v[2]);
    if (v > most) for (float& q : ball.v) q *= most / v;
    float to[3] = {ball.p[0] + ball.v[0], ball.p[1] + ball.v[1], ball.p[2] + ball.v[2]};
    if (blocked && v > .5f) {                                        // it nudges along walls and up them
        const float ahead[3] = {ball.p[0] + ball.v[0] / v * 90.f, ball.p[1] + 110.f, ball.p[2] + ball.v[2] / v * 90.f}, from[3] = {ball.p[0], ball.p[1] + 110.f, ball.p[2]};
        if (blocked(from, ahead)) { to[0] = ball.p[0]; to[2] = ball.p[2]; to[1] = ball.p[1] + 14.f; ball.v[0] *= -.3f; ball.v[2] *= -.3f; ball.v[1] = 8.f; }
    }
    std::memcpy(ball.p, to, sizeof ball.p);
}
}

void nods_air(const Air& air) {
    const std::lock_guard<std::mutex> hold(gate);
    sky = air;
    sky.day = (air.day % almanac::kDays + almanac::kDays) % almanac::kDays;
}
void nods_step(const Walker& w, Blocked blocked, SetOut set_out) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!table()) return;
    // Keep date, hour and weather current even before the first draw() calls nods_air().
    const int yday = year::today();
    sky.day = (yday % almanac::kDays + almanac::kDays) % almanac::kDays;
    sky.hour = year::hour();
    sky.rain = weather::rain();
    sky.wet = weather::wet();
    sky.snow = weather::snow_cover();
    const Air& air = sky;
    now.tick += 1;
    if (air.rain > .45f && air.wet > .5f) wet_enough = true;
    if (air.wet < .3f) wet_enough = false;
    const float her[3] = {w.x - kX0, kY0 - w.y, w.z - kZ0}, eye[3] = {w.ex - kX0, kY0 - w.ey, w.ez - kZ0};
    const bool slow = int(now.tick) % 10 == 1;                      // three times a second is enough for the clock
    now.gust = .55f + .45f * std::sin(float(now.tick) * .011f) * std::sin(float(now.tick) * .0047f + 1.f) + .8f * air.rain;
    now.swing += ((air.snow > .25f ? .26f : .035f * (1 + now.gust)) - now.swing) * .004f;
    std::memcpy(now.ball0, ball.p, sizeof now.ball0);
    float flock[3] = {};
    int birds = 0;
    for (size_t i = 0; i < rows.size(); ++i) {
        const Row& r = rows[i];
        if (r.kind == BALLOON) follow(r, her, w, blocked);
        if (r.kind == CROW) { for (int k = 0; k < 3; ++k) flock[k] += r.p[k]; ++birds; }
    }
    std::memcpy(now.ball, ball.p, sizeof now.ball);
    now.away = ball.mode != 0;
    if (birds) {                                                    // each time she turns her back on them there are more
        for (float& q : flock) q /= float(birds);
        const float dx = flock[0] - eye[0], dz = flock[2] - eye[2], d = std::hypot(dx, dz), l = (std::max)(1.f, std::hypot(w.lx, w.lz));
        const bool sees = d < 70.f * 1024.f && dx * w.lx + dz * w.lz > .55f * d * l;
        if (sees) { saw = true; unseen = 0; }
        else if (saw && ++unseen > 45) { crows = (std::min)(crows + 9, birds); saw = false; }
        if (d > 160.f * 1024.f) { crows = 0; saw = false; }
    }
    const bool jump = air.day != frames_day || std::fabs(air.hour - frames_hour) > .25f;
    if (!slow && !jump) return;
    {   // The market men put a frame up or away while nobody looks at it; a new day or a jump of the clock at once.
        const bool holiday = year::holiday(air.day);
        frames_day = air.day; frames_hour = air.hour;
        const float l = (std::max)(1.f, std::hypot(w.lx, w.lz));
        for (Frame& f : frames) {
            const int8_t want = market::standing(f.pitch, air.day, air.hour, holiday) ? 1 : 0;
            if (want == f.up) {
                f.wait = 0;
                if (!want && set_out) set_out(int(f.thing), false);            // until the world has it: it may come later
                continue;
            }
            const float dx = f.p[0] - eye[0], dz = f.p[2] - eye[2], d = std::hypot(dx, dz);
            const bool seen = d < 70.f * kM && dx * w.lx + dz * w.lz > .2f * d * l;
            if (!jump && f.up >= 0 && seen && ++f.wait < 3 * 60 * 25) continue;   // not under her eyes, for twenty-five minutes
            f.up = want; f.wait = 0;
            if (set_out) set_out(int(f.thing), want != 0);
            market::frame_up(f.pitch, want != 0);
        }
    }
    const int evening = air.hour < 4.f ? (air.day + almanac::kDays - 1) % almanac::kDays : air.day;
    const bool dusk = air.hour >= 16.5f || air.hour < 1.f;
    int nth = 0;
    for (size_t i = 0; i < rows.size(); ++i) {
        const Row& r = rows[i];
        uint8_t s = in_season(r.seed, air) ? 1 : 0;
        const float d = std::hypot(r.p[0] - eye[0], r.p[2] - eye[2]);
        const bool near_ = d < kNear;
        switch (r.kind) {
        case SCARF: case BAG: case TOP: case DRESS: if (s && near_) s = 2; break;
        case SWING: { // JOY bots
            if (s && near_) s = 2;
            float x=her[0]-r.p[0], z=her[2]-r.p[2], y=her[1]-r.p[1]+765;
            float c=std::cos(r.yaw), sn=std::sin(r.yaw), along=sn*x-c*z;
            bool touch=s && std::abs(c*x+sn*z)<221 && std::abs(along-765*now.pushed)<175 && y>-740 && y<50;
            if (touch && !now.touching && std::abs(along-now.last)<280)
                now.speed+=std::clamp((along-now.last)*.0006f,-.033f,.033f);
            now.touching=touch; now.last=along;
            now.speed=(now.speed-.006f*now.pushed)*.979f;
            now.pushed=std::clamp(now.pushed+now.speed,-.53f,.53f);
            break;
        }
        case BALLOON: s = near_ || now.away ? 2 : 1; break;
        case PICTURE: if (s && near_) s = 2; break;
        case SPOUT: {                                               // turned on for visitors
            const float a = std::hypot(r.p[0] - her[0], r.p[2] - her[2]);
            spouts = a < (spouts ? 21.f : 14.f) * kM;
            s = spouts ? 1 : 0;
            break;
        }
        case LANTERN: {
            const bool lit = r.seed >> 24 & 1, mine = dusk && (r.turn & 7) == evening % 4 + 1;
            s = lit == mine ? 1 : 0;
            break;
        }
        case CROW: s = nth++ < crows ? 1 : 0; break;
        default: break;
        }
        const bool phys_bit = (r.seed & (1u << 31)) ? ((r.seed & (1u << 28)) != 0) : ((r.seed & (1u << 24)) != 0);
        if (set_out && r.kind == PLAIN && phys_bit && (now.show[i] != s || !s))
            set_out(int(r.thing), s != 0);
        now.show[i] = s;
    }
}

void nods_draw(std::vector<Moving>& out, float share) {
    static std::vector<Row> list;
    static State s;
    const void* f = nullptr;
    {
        const std::lock_guard<std::mutex> hold(gate);
        if (!table()) return;
        f = file_;
        if (hidden_of != f) list = rows;
        s = now;
    }
    if (hidden_of != f) { hidden_of = f; hidden.assign(list.size(), 0); }
    const float t = float(std::fmod(s.tick + share, 30. * 60 * 20)) / 30.f;       // seconds; twenty minutes and round again
    for (size_t i = 0; i < list.size() && i < s.show.size(); ++i) {
        const Row& r = list[i];
        const uint8_t gone = s.show[i] == 1 ? 0 : 1;
        if (hidden[i] != gone) { hide(r.thing, gone != 0); hidden[i] = gone; }
        if (s.show[i] != 2) continue;
        Moving m;
        if (!thing(r.thing, m)) continue;
        std::memcpy(m.p, r.p, sizeof m.p);
        const float c = std::cos(r.yaw), n = std::sin(r.yaw);       // its own x runs along (c, n), its front along (n, -c)
        const auto shift = [&](float x, float y, float z) { m.p[0] += (c * x + n * z) * kM; m.p[1] += y * kM; m.p[2] += (n * x - c * z) * kM; };
        Q q = about(1, -r.yaw);
        switch (r.kind) {
        case SCARF: {                                               // it lies on the air; now and then a train goes by below
            const float train = std::exp(-std::pow((std::fmod(t, 47.f) - 9.f) / 2.6f, 2.f));
            shift(.10f * std::sin(t * .8f), .16f * std::sin(t * 1.15f) + .10f * std::sin(t * 2.7f) + .55f * train, .08f * std::cos(t * .63f));
            q = mul(q, mul(about(1, .45f * std::sin(t * .37f) + .5f * train), mul(about(0, .22f * std::sin(t * 1.9f)), about(2, .20f * std::sin(t * 1.4f + 1.f)))));
            break;
        }
        case BAG: {                                                 // before its wall: up, round, down, a rest, up again
            const float g = .5f + .5f * std::sin(t * .21f), lift = g * g * (3 - 2 * g), a = t * 1.1f + 1.7f * std::sin(t * .33f);
            shift(1.1f * std::sin(t * .47f) * (.3f + .7f * lift), .02f + lift * (.65f + .45f * std::sin(t * .9f)), .15f * std::cos(a) * lift);
            q = mul(q, mul(about(1, a), mul(about(0, .5f * std::sin(t * 1.7f) * lift + .9f * (1 - lift)), about(2, .45f * std::cos(t * 1.3f) * lift))));
            break;
        }
        case TOP: {                                                 // on and on, with the least tremble
            const float lean = .035f + .015f * std::sin(t * .7f), slow = t * 2.1f;
            q = mul(mul(about(1, slow), about(0, lean)), about(1, -slow + t * 61.f));
            break;
        }
        case SWING: q = mul(q, about(0, s.swing * std::sin(t * 2.33f)+s.pushed)); break; // JOY bots
        case BALLOON: {
            for (int k = 0; k < 3; ++k) m.p[k] = s.ball0[k] + (s.ball[k] - s.ball0[k]) * share;
            const float vx = s.ball[0] - s.ball0[0], vz = s.ball[2] - s.ball0[2];
            const auto lean = [](float v) { return (std::max)(-.5f, (std::min)(.5f, v * .012f)); };
            if (!s.away) { m.p[0] += 9.f * std::sin(t * .8f) * s.gust; m.p[2] += 9.f * std::cos(t * .67f) * s.gust; }
            q = mul(mul(about(0, lean(vz) + .05f * std::sin(t * 1.1f)), about(2, -lean(vx) + .06f * std::sin(t * .9f))), about(1, t * .15f));
            break;
        }
        case DRESS:
            shift(.35f * std::sin(t * .11f), .10f * std::sin(t * .31f), .5f * std::sin(t * .083f));
            q = mul(q, mul(about(1, .35f * std::sin(t * .13f)), mul(about(0, .14f * std::sin(t * .41f)), about(2, .20f * std::sin(t * .29f)))));
            break;
        case PICTURE: if ((int(t * 9.f) + int(t * 23.f) & 1) != r.turn) continue; break;
        default: break;
        }
        m.q[0] = q.x; m.q[1] = q.y; m.q[2] = q.z; m.q[3] = q.w;
        out.push_back(m);
    }
}

void nods_shut() {
    const std::lock_guard<std::mutex> hold(gate);
    file_ = nullptr;
    rows.clear();
    now = State{};
}
NodStats nods_stats() {
    const std::lock_guard<std::mutex> hold(gate);
    NodStats n;
    n.rows = int(rows.size());
    for (const uint8_t s : now.show) { n.shown += s != 0; n.moving += s == 2; }
    n.crows = crows;
    n.follows = ball.mode == 1;
    return n;
}
} }
