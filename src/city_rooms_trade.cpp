// What Lara can do in Victory Video, at Pennington's the baker's and in Tolliver's Toys (laras_home/city/trade_*.py makes the
// rooms, things_trade_*.py the models). See city_rooms_play.h.
#define NOMINMAX
#include "city_rooms_play.h"
#include "city_rooms_trade.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <future>
#include <mutex>
#include <thread>

#include "city_rooms_trade_film.h"
#include "common.h"
#include "game_tr1.h"
#include "machine_paint.h"

namespace trmod { namespace city {
namespace play {
namespace {
constexpr uint32_t FWD = 1, BACK = 2, LEFT = 4, RIGHT = 8, WALK = 15;
constexpr float kPi = 3.14159265f;
float unit01(float x) { return (std::min)(1.f, (std::max)(0.f, x)); }
float smooth(float x) { x = unit01(x); return x * x * (3 - 2 * x); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
float toward(float now, float want, float step) { return now < want ? (std::min)(want, now + step) : (std::max)(want, now - step); }

struct Q { float x = 0, y = 0, z = 0, w = 1; };
Q operator*(const Q& a, const Q& b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
Q about(int axis, float a) { Q q; const float s = std::sin(a * .5f); (axis == 0 ? q.x : axis == 1 ? q.y : q.z) = s; q.w = std::cos(a * .5f); return q; }
// A point in a mark's own frame: x to the right as one looks at it, y up, z towards whoever looks.
void at(const Mark& m, float x, float y, float z, float* out) {
    const float c = std::cos(m.yaw), s = std::sin(m.yaw);
    out[0] = m.p[0] + x * c + z * s; out[1] = m.p[1] + y; out[2] = m.p[2] + z * c - x * s;
}
roomgl::Extra thing_at(int room, const char* name, const Mark& m, float x, float y, float z, const Q& q = Q(), uint32_t tint = 0xFFFFFFFF, float scale = 1) {
    roomgl::Extra e;
    e.room = room; e.model = model(name); e.tint = tint; e.scale = scale;
    at(m, x, y, z, e.p);
    const Q r = about(1, m.yaw) * q;
    e.q[0] = r.x; e.q[1] = r.y; e.q[2] = r.z; e.q[3] = r.w;
    return e;
}
void put(std::vector<roomgl::Extra>& list, const roomgl::Extra& e) { if (e.model >= 0) list.push_back(e); }
constexpr uint32_t dye(int r, int g, int b) { return 0xFF000000u | uint32_t(b) << 16 | uint32_t(g) << 8 | uint32_t(r); }

// Is it dark in the street? By the sun of this latitude, an hour later while the clocks say summer.
bool dark(float hour, int day) {
    const float noon = day >= 88 && day < 298 ? 13.1f : 12.1f, half = 6.1f + 2.3f * std::cos(2 * kPi * float(day - 172) / 365);
    return std::fabs(std::fmod(hour + 24, 24.f) - noon) > half + .3f;
}
// Nobody in, and dark: then each of the three has one light that somebody has left on. from, until: when people are in, by the day of the week, Sunday first.
bool left_alone(float hour, int day, const float (&from)[7], const float (&until)[7]) {
    const int d = ((day + 3) % 7 + 7) % 7;
    const float h = std::fmod(hour + 24, 24.f);
    return (h < from[d] || h > until[d] + .1f) && dark(h, day);
}

// Pixels that somebody is still at: a painter knows only values, never the Thing itself.
using Pixels = std::vector<uint32_t>;
class Later {
    std::future<Pixels> way_;
public:
    bool busy() const { return way_.valid(); }
    void ask(std::function<Pixels()> f) {
        shortage::spare(shortage::Pages, [&] {       // what the painter throws goes into the future
            std::packaged_task<Pixels()> work(std::move(f));
            way_ = work.get_future();               // of a task: letting go of it waits for nobody
            std::thread(std::move(work)).detach();
        });
    }
    bool take(Pixels& px) {                         // true once: here it is
        if (!way_.valid() || way_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
        return shortage::spare(shortage::Pages, [&] { px = way_.get(); });          // no memory for it: the picture before stays
    }
};
// A picture the file carries as plain pixels (raw= of a place), copied: whoever paints beside the game must not look into the file.
struct Raw { int w = 0, h = 0; Pixels px; };
Raw raw(const std::string& name) {
    Raw r;
    const rooms::File* const f = roomgl::file();
    size_t n = 0;
    const uint8_t* const s = f ? f->get<uint8_t>("RAWP", n) : nullptr;
    for (size_t i = 0; s && i + 32 <= n;) {
        uint32_t q[4];
        memcpy(q, s + i + 16, 16);
        if (q[2] > n - i - 32) break;
        if (!strncmp(reinterpret_cast<const char*>(s + i), name.c_str(), 16) && q[2] == q[0] * q[1] * 4) {
            r.w = int(q[0]); r.h = int(q[1]); r.px.resize(size_t(q[0]) * q[1]);
            memcpy(r.px.data(), s + i + 32, q[2]);
            break;
        }
        i += 32 + size_t(q[2]);
    }
    return r;
}
// Part of a picture (0 .. 1) onto a sheet, as large as wanted.
void lay(Pixels& to, int w, int x, int y, int ww, int hh, const Raw& r, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1) {
    if (r.px.empty()) return;
    for (int j = 0; j < hh; ++j) for (int i = 0; i < ww; ++i) {
        const float u = (std::min)(float(r.w) - 1.001f, (std::max)(0.f, (u0 + (u1 - u0) * (float(i) + .5f) / float(ww)) * float(r.w) - .5f)), v = (std::min)(float(r.h) - 1.001f, (std::max)(0.f, (v0 + (v1 - v0) * (float(j) + .5f) / float(hh)) * float(r.h) - .5f));
        const int a = int(u), b = int(v);
        const uint32_t* const p = &r.px[size_t(b) * size_t(r.w) + size_t(a)];
        const float g = .965f + .07f * float((uint32_t(i * 7919 + j * 104729) * 2654435761u) >> 24) / 255.f;       // print has a grain
        uint32_t o = 0xFF000000u;
        for (int s = 0; s < 24; s += 8) {
            const auto c = [&](int k) { return float(p[k] >> s & 255); };
            o |= uint32_t((std::min)(255.f, g * mix(mix(c(0), c(1), u - float(a)), mix(c(r.w), c(r.w + 1), u - float(a)), v - float(b)))) << s;
        }
        to[size_t((y + j) * w + x + i)] = o;
    }
}
uint64_t g_stamp = 1;                               // no picture is like another

class Says final : public Thing {                   // somebody says one of several things
    std::vector<std::string> keys_;
    const char* sound_;
    float p_[3];
    size_t k_ = 0;
public:
    Says(std::vector<std::string> keys, const char* sound, const float* p) : keys_(std::move(keys)), sound_(sound) { memcpy(p_, p, 12); }
    void begin(Play& p) override { p.say(keys_[k_++ % keys_.size()]); if (sound_) p.sound(sound_, p_, .7f); }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};

#include "city_rooms_trade_video.inl"
#include "city_rooms_trade_bakery.inl"
#include "city_rooms_trade_toys.inl"
}
}
// ------------------------------------------------------------------------------------------------ for other televisions
namespace tapes {
using play::kept_;
Lent lent() { const std::lock_guard<std::mutex> hold(kept_.gate); return kept_.lent; }
void lend(int film, int day) { const std::lock_guard<std::mutex> hold(kept_.gate); kept_.lent = {film, day, false}; }
void saw() { const std::lock_guard<std::mutex> hold(kept_.gate); kept_.lent.seen = true; }
void back() { const std::lock_guard<std::mutex> hold(kept_.gate); kept_.lent = {}; }
std::wstring name(int film, bool ko) { return play::title_of(film, ko); }
double length() { return film::length(film::LastChip) + play::kCard; }
bool picture(int k, double seconds, std::vector<uint32_t>& rgba) {
    const double chip = film::length(film::LastChip);
    if (seconds < chip) { film::frame(film::LastChip, seconds, .7f, rgba); return true; }
    if (k < 0 || k >= play::kStock || seconds >= length()) return false;
    film::card(play::kFilms[k].card, play::kFilms[k].colour, seconds - chip, rgba);
    return true;
}
std::wstring caption(double s, bool ko) {
    if (s >= 3.6 && s < 8.6) return ko ? L"\u2018\ub9c8\uc9c0\ub9c9 \uac10\uc790\ud280\uae40\u2019, \uac10\ub3c5 K. \uc624\uc5b4." : L"'The Last Chip', a film by K. Orr.";
    if (s >= 56.6 && s < 61) return ko ? L"\ub2e4\uce5c \ubb3c\uace0\uae30\ub294 \uc5c6\uc2b5\ub2c8\ub2e4. \ud55c \ub9c8\ub9ac\ub294 \ubc30\ubd88\ub9ac \uba39\uc5c8\uc2b5\ub2c8\ub2e4." : L"No fish were harmed. One was fed.";
    return L"";
}
std::wstring verdict(int k, bool ko) { return k < 0 || k >= play::kStock ? L"" : ko ? play::kFilms[k].verdict_ko : play::kFilms[k].verdict; }
}
} }
