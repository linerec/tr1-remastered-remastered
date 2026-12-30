// The cable car as one sees and hears it, and who rides in it (ropeway.h moves it).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "ropeway.h"
#include "zip.h"
#include "action_key.h"
#include "city_bench.h"
#include "city_data.h"
#include "city_gl.h"
#include "city_mix.h"
#include "city_people.h"
#include "common.h"
#include "feelsound.h"
#include "game_tr1.h"
#include <algorithm>
#include <cstring>
#include <mutex>

namespace trmod { namespace rope {
namespace {
constexpr float kDeck = .20f;                           // the platforms lie so far under a cabin's floor
struct Turn {
    float x = 0, y = 0, z = 0, w = 1;
    Turn() = default;
    Turn(V axis, float a) : x(axis.x * std::sin(a * .5f)), y(axis.y * std::sin(a * .5f)), z(axis.z * std::sin(a * .5f)), w(std::cos(a * .5f)) {}
    Turn operator*(const Turn& b) const {
        Turn o;
        o.x = w * b.x + x * b.w + y * b.z - z * b.y; o.y = w * b.y - x * b.z + y * b.w + z * b.x;
        o.z = w * b.z + x * b.y - y * b.x + z * b.w; o.w = w * b.w - x * b.x - y * b.y - z * b.z;
        return o;
    }
};
// From hanging plumb to hanging as it does.
Turn leaning(V hang) {
    const V d = Line::down(hang);
    Turn q;
    q.x = -d.z; q.y = 0; q.z = d.x; q.w = 1 - d.y;
    const float n = 1 / std::sqrt(q.x * q.x + q.z * q.z + q.w * q.w);
    q.x *= n; q.z *= n; q.w *= n;
    return q;
}
V mixed(V a, V b, float f) { return a + (b - a) * f; }
uint32_t hash(uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ v >> 16; }
struct Models {
    const city::File* file = nullptr;
    int shell = -1, cab = -1, leaf = -1, grip = -1, wheel = -1;
    bool load() {
        const city::File* const f = city::file();
        if (f == file) return shell >= 0;
        file = f;
        shell = cab = leaf = grip = wheel = -1;
        size_t n = 0;
        const char* s = f ? f->get<char>("PNAM", n) : nullptr;
        for (int i = 0; s && n; ++i) {
            const size_t k = strnlen(s, n);
            if (!std::strncmp(s, "cable_", 6)) {
                const char* const w = s + 6;
                if (!std::strcmp(w, "shell")) shell = i;
                if (!std::strcmp(w, "cab")) cab = i;
                if (!std::strcmp(w, "leaf")) leaf = i;
                if (!std::strcmp(w, "grip")) grip = i;
                if (!std::strcmp(w, "wheel")) wheel = i;
            }
            const size_t gone = (std::min)(n, k + 1);
            s += gone; n -= gone;
        }
        return shell >= 0;
    }
} models;
constexpr unsigned rgb(int r, int g, int b) { return unsigned(r + 256 * g + 65536 * b) | 0xff000000u; }
// Mint, rose, custard, sky, lilac, cream: ten summers in the sun.
constexpr unsigned kPaint[] = {rgb(140, 190, 168), rgb(214, 148, 148), rgb(222, 194, 122), rgb(138, 176, 202), rgb(174, 156, 192), rgb(226, 214, 186)};
// The great wheels stand in the middle of the bends where the platform lies outside.
struct Wheel { V at; float a = 0; };
void wheels(const Route& r, std::vector<Wheel>& out) {
    for (const Stop& s : r.stops) {
        if (s.side != Right) continue;
        const V a = r.place(s.from).p, b = r.place(s.to).p, far_ = r.place((s.from + s.to) * .5f).p, mid = (a + b) * .5f;
        V in = mid - far_;
        in.y = 0;
        out.emplace_back().at = far_ + unit(in) * (len(V{a.x - b.x, 0, a.z - b.z}) * .5f);
    }
}
}

namespace {
void keep_places();
struct Shown { zip::Frame wire; std::vector<Cabin> cabin; double now = 0; std::vector<Wheel> wheel; int inside = -1; } shown;
float drawn = 1;                                         // the share of the last picture
std::mutex gate;
}
void publish() {
    const Line& l = line();
    keep_places();
    const std::lock_guard<std::mutex> hold(gate);
    shown.wire = zip::frame();
    shown.cabin = l.cabin;
    shown.now = l.now;
    shown.inside = l.on_roof ? -1 : l.aboard;
    shown.wheel.clear();
    for (size_t i = 0; i < l.lines(); ++i) wheels(l.way(i), shown.wheel);
}
void draw(std::vector<city::Moving>& out, float share) {
    if (!models.load()) return;
    const std::lock_guard<std::mutex> hold(gate);
    const Shown& l = shown;
    drawn = share;
    zip::draw(l.wire,out,share);
    const auto put = [&](int mesh, V p, const Turn& q, unsigned tint, uint32_t seed) {
        if (mesh >= 0) out.push_back({{p.x, p.y, p.z}, {q.x, q.y, q.z, q.w}, uint32_t(mesh), tint, seed, 0, 1.f});
    };
    for (size_t k = 0; k < l.cabin.size(); ++k) {
        const Cabin& c = l.cabin[k];
        if (c.fresh) continue;
        const V p = mixed(c.was.p, c.now.p, share), way = unit(mixed(c.was.way, c.now.way, share));
        const float a = std::atan2(way.x, way.z) + kPi;                 // modelled with the front to -z
        const Turn yaw({0, 1, 0}, a), q = leaning(mixed(c.hung, c.hang, share)) * yaw;
        const unsigned paint = kPaint[k % (sizeof kPaint / sizeof *kPaint)];
        const uint32_t seed = hash(uint32_t(k) + 88);
        put(models.shell, p, q, paint, seed);
        put(models.cab, p, q, ~0u, seed);
        put(models.grip, p, yaw * Turn({1, 0, 0}, std::asin((std::max)(-1.f, (std::min)(1.f, way.y)))), ~0u, seed);
        for (int s = 0; s < 2; ++s) {
            const float open = c.shut[s] + (c.door[s] - c.shut[s]) * share;
            // The leaf is modelled on its +x, which is the left of a way along -z.
            put(models.leaf, p, q * Turn({0, 1, 0}, (s == Left ? 0 : kPi) + .87f * open), paint, seed);
        }
    }
    static double turned = 0, then = 0;
    const double now = l.now + (share - 1) / 30.;
    if (now > then && now - then < 1) turned = std::fmod(turned + (now - then) * 4.6 / 2.6, 2. * kPi);
    then = now;
    for (const auto& w : l.wheel) put(models.wheel, w.at, Turn({0, 1, 0}, float(-turned)), ~0u, 0);
}

// The globe and the bulbs of each cabin, in a breath of its own paint: seen across the whole town and in the fog. Hers lights her.
void lights(std::vector<city::GuestLamp>& air, std::vector<city::GuestLamp>& near_, const float eye[3]) {
    const std::lock_guard<std::mutex> hold(gate);
    for (size_t k = 0; k < shown.cabin.size(); ++k) {
        const Cabin& c = shown.cabin[k];
        if (c.fresh) continue;
        const V p = Line::below(mixed(c.was.p, c.now.p, drawn), mixed(c.hung, c.hang, drawn), 3.f);
        const V at{p.x + city::kX * 1024.f, 2560 - p.y, p.z + city::kZ * 1024.f}, d = V{eye[0], eye[1], eye[2]} - at;
        const unsigned paint = kPaint[k % (sizeof kPaint / sizeof *kPaint)];
        city::GuestLamp a{};
        const float warm[3] = {.79f, .50f, .24f};
        for (int i = 0; i < 3; ++i) {
            const float own = float(paint >> (8 * i) & 255u) / 255.f;
            a.rgb[i] = warm[i] * .55f + own * own * .36f;
        }
        const float far_ = len(d);
        const V to = far_ > 1.6f * M ? at + d * (1.2f * M / far_) : at;     // on this side of its own glass
        a.at[0] = to.x; a.at[1] = to.y; a.at[2] = to.z;
        a.reach = 900; a.power = 1.5f;
        if (int(k) != shown.inside) { air.push_back(a); continue; }
        const V up = Line::below(mixed(c.was.p, c.now.p, drawn), mixed(c.hung, c.hang, drawn), 2.55f);
        a.at[0] = up.x + city::kX * 1024.f; a.at[1] = 2560 - up.y; a.at[2] = up.z + city::kZ * 1024.f;
        a.rgb[0] = 1; a.rgb[1] = .74f; a.rgb[2] = .44f; a.reach = 1500; a.power = -.55f;
        near_.push_back(a);
    }
}

// ------------------------------------------------------------------------------------------------ who rides
namespace {
// Four seats, two on each bench. At the two ends everybody gets out and others get in; in between nobody does.
constexpr int kSeats = 4;
constexpr float kPlace[kSeats][2] = {{-kSeatSide,kSeatDepth}, {kSeatSide,kSeatDepth}, {kSeatSide,-kSeatDepth}, {-kSeatSide,-kSeatDepth}};
struct Half { int64_t number = 0; float into = -1, last = 0; bool out = false; };     // which half round; where in the stop at an end
Half half(const Route& r, double when) {
    Half h;
    const double lap = std::floor(when / r.round);
    const float t = float(when - lap * r.round);
    int before = 0, ends = 0;
    for (const Stop& s : r.stops) {
        if (s.side != Right) continue;
        ++ends;
        const float mid = (s.from + s.to) * .5f;
        if (t >= (mid >= r.round ? mid - r.round : mid)) ++before;
        float d = t - s.from;
        if (d < 0) d += r.round;
        if (d < s.to - s.from) { h.into = d; h.last = s.to - s.from; h.out = d < h.last * .5f; }
    }
    h.number = int64_t(lap) * ends + before;
    return h;
}
const char* who(uint32_t h, float hour) {
    static const char* const day[] = {"woman", "man", "youngwoman", "youngman", "oldwoman", "oldman", "officewoman", "officeman", "docker", "woman", "gardener", "cleaner.f"};
    static const char* const late[] = {"youngwoman", "youngman", "woman", "man", "officewoman", "waiter.f"};
    return hour > 20 || hour < 5 ? late[h % 6] : day[h % 12];
}
bool taken(uint32_t cabin, int64_t trip, int seat, float hour) {
    const uint32_t h = hash(uint32_t(trip) * 2654435761u + cabin * 977u + uint32_t(seat) * 31u);
    const float full = hour < 5.5f ? .05f : hour < 7 ? .22f : hour < 9.5f ? .55f : hour < 16 ? .36f : hour < 19 ? .55f : hour < 23 ? .32f : .12f;
    return float(h & 1023u) < full * 1024.f;
}
// Where she sits when others get in nobody else sits down, for as long as those are in.
struct Kept { int cabin; int64_t trip; int seats; };
std::vector<Kept> kept;
void keep_places() {
    const Line& l = line();
    int cabin = -1, which = 0;
    float along = 0;
    const bool sits = city::bench::riding(cabin, which, along) && cabin < int(l.cabin.size());
    if (!l.route.row || (!sits && kept.empty())) return;
    const auto trip = [&](int k) { return half(l.trip(k), l.now + l.cabin[size_t(k)].phase).number; };
    for (size_t i = 0; i < kept.size();) {
        Kept& q = kept[i];
        const int64_t now = q.cabin < int(l.cabin.size()) ? trip(q.cabin) : q.trip + 2;
        if (now > q.trip || now + 2 < q.trip) { q = kept.back(); kept.pop_back(); continue; }
        if (now < q.trip) q.seats = 0;
        ++i;
    }
    if (!sits) return;
    int seats = 0;
    for (int s = 0; s < kSeats; ++s) if ((kPlace[s][1] < 0) == (which != 0) && std::fabs(kPlace[s][0] - (which ? along : -along) / M) < .6f) seats |= 1 << s;
    for (Kept& q : kept) if (q.cabin == cabin && q.trip == trip(cabin) + 1) { q.seats = seats; return; }
    kept.push_back({cabin, trip(cabin) + 1, seats});
}
bool sits_there(size_t k, int64_t trip, int seat, float hour) {
    for (const Kept& q : kept) if (q.cabin == int(k) && q.trip == trip && (q.seats >> seat & 1)) return false;
    return taken(uint32_t(k), trip, seat, hour);
}
// Somebody at a moment: in the seat, or on the way between it and the platform. False: not there.
bool stands(const Line& l, size_t k, int seat, bool before, city::PersonState& s, float hour, uint32_t& look) {
    const Cabin& c = l.cabin[k];
    const double when = l.now + c.phase - (before ? 1. / 30 : 0.);
    const Half h = half(l.trip(k), when);
    if (!sits_there(k, h.number, seat, hour)) return false;
    look = hash(uint32_t(h.number) * 7919u + uint32_t(k) * 131u + uint32_t(seat));
    const Place& p = before ? c.was : c.now;
    const V hang = before ? c.hung : c.hang, at = Line::below(p.p, hang, l.floor), ahead = unit(V{p.way.x, 0, p.way.z}), side = right(ahead);
    const float a = std::atan2(ahead.x, ahead.z);
    float x = kPlace[seat][0], z = kPlace[seat][1], turn = z > 0 ? kPi : 0, low = 0, fade = 1;
    uint8_t act = look % 5 == 0 ? city::ActSitRead : look % 5 == 1 ? city::ActChairThink : city::ActSit;
    float since = 3 + float(look % 50) + float(std::fmod(when, 400.));
    s = {};
    if (h.into >= 0) {
        // Seconds before he is out of the door, or since he has come in by it: the same way there and back.
        const float t = h.out ? h.into - 3.2f - 1.7f * seat : h.last - 4.6f - 1.7f * seat - h.into;
        if (t > 0) {
            constexpr float rise = 1.25f, pace = 1.05f;
            const float exit = c.line ? 2.55f : 4.6f;
            const V way[] = {{x, 0, z}, {x * .4f, 0, z * .15f}, {1.25f, 0, z > 0 ? .1f : -.1f}, {exit, 0, z * 2.6f}};
            if (t < rise) { act = h.out ? city::ActStandUp : city::ActSitDown; since = h.out ? t : rise - t; x += (way[1].x - x) * .35f * ease(t / rise); z += (way[1].z - z) * .35f * ease(t / rise); }
            else {
                float gone = (t - rise) * pace, far_ = gone;
                int i = 0;
                V from = {x + (way[1].x - x) * .35f, 0, z + (way[1].z - z) * .35f};
                for (; i < 2 && gone > len(way[i + 1] - from); ++i) { gone -= len(way[i + 1] - from); from = way[i + 1]; }
                const V d = unit(way[i + 1] - from), q = from + d * gone;
                const float all = len(way[3] - way[2]);
                if (i == 2 && gone > all) return false;
                x = q.x; z = q.z;
                turn = std::atan2(d.x, d.z) + (h.out ? 0 : kPi);
                act = city::ActWalk; since = far_;
                s.walked = h.out ? far_ : 40 - far_;
                low = kDeck * ease((x - .9f) / .45f);
                if (i == 2) fade = unit((all - gone) / .9f);
            }
        }
    }
    const V q = at + side * (x * M) + ahead * (z * M);
    s.p[0] = q.x; s.p[1] = Line::level(at, hang, q.x, q.z) - low * M; s.p[2] = q.z;
    s.yaw = a + turn;
    s.act = act; s.since = since;
    if (fade < 1) s.signs = uint8_t(uint8_t(std::lround(127 * (1 - fade))) * city::SignFade);
    // Boots on the roof, or somebody who has jumped in on them.
    if (l.aboard == int(k) && act != city::ActWalk) {
        const float wild = std::hypot(c.rate.x, c.rate.z) + std::hypot(c.hang.x, c.hang.z);
        if (h.into < 0 && wild > .16f) s.act = city::ActChairNervous;
        else if (l.on_roof || look % 3 == 0) {
            const V eyes = Line::below(p.p, hang, l.on_roof ? l.roof : l.floor - 1.4f);
            s.flags |= city::PersonLooks;
            s.look[0] = eyes.x; s.look[1] = eyes.y; s.look[2] = eyes.z;
        }
    }
    const auto& body=c.rider[seat];
    if (body.trip==h.number && body.remaining<=0) {
        if (act==city::ActWalk || act==city::ActStandUp || act==city::ActSitDown) return false;
        s.act=city::ActChairThink;
        s.since=2.25f;
        s.flags=0;
        s.p[1]-=.13f*M*ease(float(l.now-body.struck)*2.5f);
    } else if (body.trip==h.number && l.now-body.struck<1.6 && act!=city::ActWalk) {
        s.act=city::ActChairNervous;
        s.since=float(l.now-body.struck);
    }
    return true;
}
}
// Trace the same adult passengers as join(), including their walk to the door.
RiderHit target(const float* start,const float* direction,float farthest) {
    const Line& l=line();
    RiderHit result;
    if (!l.route.row || !city::people_ready()) return result;
    const V o{start[0],start[1],start[2]},d{direction[0],direction[1],direction[2]};
    for (size_t k=0;k<l.cabin.size();++k) {
        const Cabin& c=l.cabin[k];
        if (c.fresh) continue;
        const V delta=l.middle(int(k),l.floor)-o;
        const float t=dot(delta,d);
        if (t < -6*M || t > farthest+6*M || len(delta-d*t)>6*M) continue;
        const auto trip=half(l.trip(k),l.now+c.phase).number;
        for(int i=0;i<kSeats;++i) {
            const auto& body=c.rider[i];
            if (body.trip==trip && body.remaining<=0) continue;
            city::PersonState state{};
            uint32_t look=0;
            if(!stands(l,k,i,false,state,l.hour,look)) continue;
            const V feet{state.p[0],state.p[1],state.p[2]};
            const bool up=state.act==city::ActWalk;
            for(int j=0;j<4;++j) {
                const bool head=j==3;
                const float height=(up?.77f:.565f)+j*(up?.265f:.212f);
                const V q=feet+V{0,height*M,0}-o;
                const float projection=dot(q,d),radius=(head?.146f:.207f)*M;
                const V error=q-d*projection;
                const float disc=radius*radius-dot(error,error);
                if(disc<0 || projection<=0) continue;
                const float at=std::fmax(0.f,projection-std::sqrt(disc));
                if(at>=farthest) continue;
                farthest=at;
                result={int(k),i,trip,at,head};
            }
        }
    }
    return result;
}
bool injure(const RiderHit& hit,float damage) {
    auto& l=line();
    if(hit.cabin<0 || size_t(hit.cabin)>=l.cabin.size() || unsigned(hit.seat)>=kSeats) return false;
    auto& c=l.cabin[size_t(hit.cabin)];
    if(half(l.trip(hit.cabin),l.now+c.phase).number!=hit.trip) return false;
    auto& body=c.rider[hit.seat];
    body.hurt(hit.trip,hit.head?100.f:damage,l.now);
    return body.remaining<=0;
}
void join(std::vector<city::Person>& out, float ex, float ez) {
    const Line& l = line();
    if (!l.route.row || !models.load() || !city::people_ready()) return;
    for (size_t k = 0; k < l.cabin.size(); ++k) {
        const Cabin& c = l.cabin[k];
        if (c.fresh || std::hypot(c.now.p.x - ex, c.now.p.z - ez) > 95 * M) continue;
        for (int seat = 0; seat < kSeats && out.size() + 1 < city::kPeople; ++seat) {
            city::Person p{};
            uint32_t look = 0, was = 0;
            if (!stands(l, k, seat, false, p.now, l.hour, look)) continue;
            if (!stands(l, k, seat, true, p.was, l.hour, was) || was != look) p.was = p.now;
            p.look = uint16_t(city::people_look(who(look >> 7, l.hour), look));
            p.before = p.now.act;
            out.push_back(p);
        }
    }
}

// ------------------------------------------------------------------------------------------------ her hand
static int cabin_place(const Line& l, int best, bool roof, double out[4]) {
    if (best < 0 || l.cabin[size_t(best)].fresh) return -1;
    const Cabin& c = l.cabin[size_t(best)];
    const V way = unit(V{c.now.way.x, 0, c.now.way.z}), at = l.middle(best, roof ? l.roof : l.floor) + c.now.way * (c.now.speed * M / 15) - way * (roof ? .5f * M : 0);
    out[0] = at.x + city::kX * 1024.; out[1] = 2560. - at.y - 6; out[2] = at.z + city::kZ * 1024.; out[3] = std::atan2(way.x, way.z) * 180 / kPi;
    return best;
}
int hill_cabin(int local, double out[4]) {
    const Line& l = line();
    return cabin_place(l, l.number(1, local), false, out);
}
int near_to(float seconds, bool roof, double out[4]) {
    const Line& l = line();
    int best = -1;
    float least = 1e9f;
    for (size_t k = 0; k < l.cabin.size(); ++k) {
        if (l.cabin[k].line) continue;
        float d = std::fabs(l.route.wrap(l.now + l.cabin[k].phase) - l.route.wrap(seconds));
        d = (std::min)(d, l.route.round - d);
        if (d < least) { least = d; best = int(k); }
    }
    if (best < 0) return -1;
    return cabin_place(l, best, roof, out);
}
bool rode_on_top() {
    Line& l = line();
    const bool out = l.aboard >= 0 && l.on_roof && l.trip(l.aboard).guided(l.trip(l.aboard).wrap(l.now + l.cabin[size_t(l.aboard)].phase)) <= 0;
    l.up_there = out ? l.up_there + 1.f / 30 : 0;
    return l.up_there > 6;
}
float sight(const float from[3], const float to[3]) {
    const std::lock_guard<std::mutex> hold(gate);
    const V a{from[0], from[1], from[2]}, b{to[0], to[1], to[2]};
    float open = 1;
    for (size_t k = 0; k < shown.cabin.size(); ++k) {
        const Cabin& c = shown.cabin[k];
        if (c.fresh || int(k) == shown.inside) continue;
        const V p = mixed(c.was.p, c.now.p, drawn);
        if (std::hypot(p.x - a.x, p.z - a.z) > 14 * M) continue;
        const V hang = mixed(c.hung, c.hang, drawn), at = Line::below(p, hang, 3.4f);
        open = (std::min)(open, open_before(a, b, at, 1.14f * M, at.y - 1.3f * M, at.y + 1.2f * M));
    }
    return open;
}
bool offer(uint8_t* lara, bool act, bool ko, std::wstring& prompt) {
    Line& l = line();
    if (!lara || l.aboard < 0 || l.on_roof || city::bench::busy()) return false;
    const auto at = [&](uint32_t off) { return float(*reinterpret_cast<const int32_t*>(lara + off)); };
    const V feet{at(tr1::ITEM_POS_X) - city::kX * 1024.f, 2560 - at(tr1::ITEM_POS_Y), at(tr1::ITEM_POS_Z) - city::kZ * 1024.f};
    const float face = *reinterpret_cast<const int16_t*>(lara + tr1::ITEM_ROT_Y) * (kPi / 32768.f);
    constexpr int kDoorKey = 0x720000, kBenchKey = 0x720010;
    float off = 9, metres = 9;
    const int side = l.door_at(feet, face, &off, &metres);
    if (side >= 0) actkey::claim(actkey::Machine, kDoorKey + side, off, metres);
    for (int i = 0; i < 2; ++i) {
        V edge, out;
        l.bench(l.aboard, i, edge, out);
        float x[kSeats];
        int n = 0;
        const int64_t trip = half(l.trip(l.aboard), l.now + l.cabin[size_t(l.aboard)].phase).number;
        for (int k = 0; k < kSeats; ++k) if ((kPlace[k][1] < 0) == (i != 0) && sits_there(size_t(l.aboard), trip, k, l.hour)) x[n++] = kPlace[k][0];
        const city::bench::Seat s{edge.x - out.x * .18f * M, edge.y, edge.z - out.z * .18f * M, out.x, out.z, .18f * M, .60f * M, full(i, x, n)};
        const float her[3] = {feet.x, feet.y, feet.z};
        if (!city::bench::offers(s, her)) continue;
        const V d = edge - feet;
        actkey::claim(actkey::Machine, kBenchKey + i, actkey::off_by(face, d.x, d.z), std::hypot(d.x, d.z) / M);
        if (!actkey::mine(actkey::Machine, kBenchKey + i)) continue;
        prompt = ko ? L"{use} \uc549\uae30" : L"{use} Sit down";
        if (act) { city::bench::sit(s, lara, l.aboard, i); prompt.clear(); }
        return true;
    }
    if (side < 0 || !actkey::mine(actkey::Machine, kDoorKey + side)) return false;
    Cabin& c = l.cabin[size_t(l.aboard)];
    prompt = c.wants[side] ? (ko ? L"{use} \ubb38 \ub2eb\uae30" : L"{use} Close door") : (ko ? L"{use} \ubb38 \uc5f4\uae30" : L"{use} Open door");
    if (act) { c.wants[side] = !c.wants[side]; prompt.clear(); }
    return true;
}

// ------------------------------------------------------------------------------------------------ its sound
namespace {
struct Shot { citymix::Play play; float at[3] = {}, left = 0, reach = 40; bool hers = false; };
Shot shots[12];
uint32_t serial = 0;
}
void mix(citymix::Scene& scene, const citymix::Bank& bank, const float* ear, const float* look) {
    Line& l = line();
    if (!l.route.row || l.cabin.empty()) return;
    // How loud at the ear, and from where. Nearer than five metres it only fills the head.
    const auto place = [&](citymix::Play& p, const float* at, float reach) {
        const float x = (at[0] - ear[0]) / M, y = (at[1] - ear[1]) / M, z = (at[2] - ear[2]) / M, d = std::sqrt(x * x + y * y + z * z);
        p.side = (x * look[1] - z * look[0]) / (std::max)(1.6f, d);
        p.ahead = (x * look[0] + z * look[1]) / (std::max)(1.6f, d);
        p.gain *= 5 / (std::max)(5.f, d) * unit((reach - d) / (reach * .4f));
        p.cut /= 1 + d / 60;
    };
    const auto send = [&](const citymix::Play& p) { if (p.gain > .002f && scene.count < citymix::kPlays) scene.play[scene.count++] = p; };
    const auto loop = [&](const char* name, uint32_t key, float volume, float pitch, const float* at, float reach, float echo) {
        const int g = bank.find(name);
        if (g < 0) return;
        citymix::Play p;
        p.key = 0x43420000u + key; p.clip = uint16_t(bank.groups()[size_t(g)].first); p.flags = citymix::Loop;
        p.gain = bank.groups()[size_t(g)].level * volume; p.pitch = pitch; p.send = echo;
        if (at) place(p, at, reach);
        send(p);
    };
    const auto once = [&](const char* name, float volume, V at, float reach, bool hers = false) {
        const int g = bank.find(name);
        if (g < 0) return;
        Shot* s = shots;
        for (Shot& o : shots) if (o.left < s->left) s = &o;
        const auto& group = bank.groups()[size_t(g)];
        const uint32_t dice = hash(++serial * 40503u);
        *s = {};
        s->play.key = 0x43430000u + (serial & 0xffffu);
        s->play.clip = uint16_t(group.first + dice % (std::max)(1u, unsigned(group.count)));
        s->play.gain = group.level * volume * (.82f + .36f * float(dice >> 8 & 255) / 255);
        s->play.pitch = .95f + .1f * float(dice >> 16 & 255) / 255;
        s->play.send = .3f;
        s->at[0] = at.x; s->at[1] = at.y; s->at[2] = at.z; s->reach = reach; s->hers = hers;
        const auto& clip = bank.clip(s->play.clip);
        s->left = float(clip.frames) / clip.rate / s->play.pitch;
    };
    const auto wire = zip::frame();
    const auto& runway = wire.wire;
    const float rush = zip::speed();
    static bool aboard = false, braked = false;
    if (rush > 0 && !aboard && wire.at < 1)
        once(bank.find("zip_gate") >= 0 ? "zip_gate" : "rope_clamp", .68f, {runway.x*M, runway.high*M, runway.z*M}, 25, true);
    aboard = rush > 0;
    const bool at_end = aboard && wire.at >= runway.length-1.;
    if (at_end && !braked)
        once(bank.find("zip_tyres") >= 0 ? "zip_tyres" : "rope_sheave", .82f,
             {(runway.x+runway.length*runway.dx)*M, runway.low*M, (runway.z+runway.length*runway.dz)*M}, 28, true);
    braked = at_end;
    if (wire.returning > 0) {
        const float d = float(wire.returning);
        const float at[] = {(runway.x+runway.dx*d)*M, float(runway.height(d)+.38)*M, (runway.z+runway.dz*d)*M};
        loop(bank.find("zip_back") >= 0 ? "zip_back" : "rope_ride", 11, .17f*unit(d/6), 1.14f, at, 32, .16f);
    }
    if (rush > 0) {
        const float v = unit(rush / 28);
        loop(bank.find("zip_sing") >= 0 ? "zip_sing" : "rope_ride", 10, .78f * v, .55f + 1.16f * v, nullptr, 0, .14f);
        feelsound::air(rush);
    }
    // The engine house at either end, and the tune the festival left behind.
    static std::vector<Wheel> w;
    w.clear();
    for (size_t i = 0; i < l.lines(); ++i) wheels(l.way(i), w);
    for (size_t i = 0; i < w.size(); ++i) {
        const uint32_t key = i < 2 ? uint32_t(i) : 10 + 8 * uint32_t(i);
        const float at[3] = {w[i].at.x, w[i].at.y - M, w[i].at.z};
        loop("rope_house", 1 + key, .8f, 1, at, 55, .4f);
        if (l.hour > 7 && l.hour < 22.5f) loop("rope_tune", 5 + key, .42f, 1, at, 42, .55f);
    }
    for (size_t k = 0; k < l.cabin.size(); ++k) {
        Cabin& c = l.cabin[k];
        const Route& path = l.trip(k);
        if (c.fresh) continue;
        const float dx = c.now.p.x - ear[0], dy = c.now.p.y - ear[1], dz = c.now.p.z - ear[2];
        if (dx * dx + dy * dy + dz * dz > 70 * M * 70 * M) continue;
        const bool hers = int(k) == l.aboard;
        const float t = path.wrap(l.now + c.phase), then = path.wrap(l.now + c.phase - 1. / 30);
        for (const float b : path.bumps) if (then < b && t >= b) once("rope_sheave", hers ? .9f : .6f, c.now.p, 60, hers);
        const V floor = Line::below(c.now.p, c.hang, l.floor - 1);
        for (int s = 0; s < 2; ++s) {
            if (c.shut[s] <= .02f && c.door[s] > .02f) once("rope_door", .7f, floor, 30, hers);
            if (c.shut[s] >= .5f && c.door[s] < .5f) once("rope_door", .55f, floor, 30, hers);
        }
        float into = 0;
        if (path.stop(t, &into) && into < .034f) once("rope_clamp", .75f, c.now.p, 45, hers);
        // The hanger groans when it swings through.
        const float swing = std::hypot(c.rate.x, c.rate.z), aside = std::hypot(c.hang.x, c.hang.z);
        c.quiet = (std::max)(0.f, c.quiet - 1.f / 30);
        if (c.quiet <= 0 && swing > .09f && aside < .03f) {
            once("rope_creak", (std::min)(1.f, .3f + 2.4f * swing), c.now.p, 28, hers);
            c.quiet = 1.4f;
        }
    }
    if (l.aboard >= 0) {
        const Cabin& c = l.cabin[size_t(l.aboard)];
        const float v = c.now.speed / 4.6f, open = (std::max)(c.door[0], c.door[1]);
        loop("rope_ride", 9, l.on_roof ? .30f * v : .62f * v, .8f + .25f * v, nullptr, 0, .1f);
        if (l.on_roof || open > .3f) feelsound::air((l.on_roof ? 10.f : 7.f * open) * v);
    }
    for (Shot& s : shots) if (s.left > 0) {
        citymix::Play p = s.play;
        if (!s.hers) place(p, s.at, s.reach);
        send(p);
        s.left -= 1.f / 30;
    }
}
} }
