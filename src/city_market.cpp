#include "city_market.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

#include "city_citizens.h"
#include "city_data.h"
#include "city_life.h"
#include "year.h"

namespace trmod { namespace market {
namespace {
constexpr float kFar = 90 * 1024.f, kGoods = 70 * 1024.f, kFolk = 60 * 1024.f, kM = 434.f;
struct Stall {
    uint32_t row = 0;
    city::Moving at = {};                                  // the frame, as the file has it
    unsigned pitch = 0;
    int lamp = -1;                                         // its bulbs among the lamps of the file, and whether they burn
    bool burns = false;
    int upset = -1;                                        // the day somebody ran into it, and how much is left on it since
    float left = 1, angry = 0;
    uint32_t seen = 0;                                     // the frame it was moved in
    city::Moving now = {};
    float v[3] = {}, prev[3] = {};                         // its way then, units a second; where it was a picture ago
    struct Keeper { uint8_t act = 0, before = 0; float since = 0, turn = 0; int beat = -1; bool there = false; city::PersonState was = {}; } man[2];
};
struct Bit { int mesh = -1, day = -1; float p[3] = {}, v[3] = {}, q[4] = {0, 0, 0, 1}, w[3] = {}, r = 16; bool lies = false, flat = false; };
struct Post { float x, y, z, fx, fz; unsigned pitch; Trade trade; };
struct State {
    const void* file = nullptr;
    size_t size = 0;
    std::vector<Stall> stalls;
    int top = -1, half = -1, sheet = -1, packed = -1, goods[Trades][2][2] = {};       // [late][winter]
    int loose[Trades][3] = {};
    std::vector<Bit> bits;
    size_t next = 0;
    std::vector<city::Person> folk;
    uint32_t frame = 1;
    double last = -1, now = 0;
    Stats out;
} st;
std::mutex gate;
std::vector<Post> posts;                                   // for the control thread: who sells at this moment
std::vector<Stand> manned;                                 // and where they stand
std::atomic<bool> others[128];                             // pitch * 2 + which: somebody else draws that one
constexpr size_t kBits = 240;

void turned(const float* q, const float* v, float* o) {
    const float c[3] = {q[1] * v[2] - q[2] * v[1] + q[3] * v[0], q[2] * v[0] - q[0] * v[2] + q[3] * v[1], q[0] * v[1] - q[1] * v[0] + q[3] * v[2]};
    o[0] = v[0] + 2 * (q[1] * c[2] - q[2] * c[1]); o[1] = v[1] + 2 * (q[2] * c[0] - q[0] * c[2]); o[2] = v[2] + 2 * (q[0] * c[1] - q[1] * c[0]);
}

void open_file(const city::File& f) {
    st.file = &f; st.size = f.raw.size();
    st.stalls.clear(); st.bits.clear();
    const int frame = city::prop("stall");
    size_t n = 0, nl = 0;
    const auto* t = f.get<city::Thing>("THNG", n);
    const auto* l = f.get<city::Lamp>("LAMP", nl);
    for (size_t i = 0; t && frame >= 0 && i < n; ++i) {
        if (t[i].mesh != f.first_prop + uint32_t(frame)) continue;
        Stall s;
        s.row = uint32_t(i);
        city::thing(s.row, s.at);
        memcpy(s.at.p, t[i].p, sizeof s.at.p);
        const float a = t[i].yaw * (6.28318531f / 65536.f);
        s.at.q[1] = std::sin(-a / 2); s.at.q[3] = std::cos(a / 2);
        for (size_t k = 0; l && k < nl; ++k)
            if (l[k].power == 0 && std::hypot(l[k].x - s.at.p[0], l[k].z - s.at.p[2]) < 200.f) s.lamp = int(k);
        st.stalls.push_back(s);
    }
    // Pitches are counted along the rows, whatever order the file has them in.
    std::vector<size_t> by(st.stalls.size());
    for (size_t i = 0; i < by.size(); ++i) by[i] = i;
    const auto place = [](const Stall& s) { return s.at.p[0] * .83f + s.at.p[2] * 2.9f; };
    std::sort(by.begin(), by.end(), [&](size_t a, size_t b) { return place(st.stalls[a]) < place(st.stalls[b]); });
    for (size_t i = 0; i < by.size(); ++i) st.stalls[by[i]].pitch = unsigned(i);
    static const char* const kName[Trades] = {"fruit", "veg", "fish", "bread", "cheese", "flowers", "cloth", "crockery", "books", "records", "tools"};
    static const char* const kLoose[Trades][3] = {{"apple", "orange", "tray"}, {"potato", "cabbage", "tomato"}, {"fish", "fish", "tray"}, {"loaf", "loaf", "tray"}, {"cheese", "cheese", "plate"},
        {"bunch", "bunch", "bunch"}, {"cloth", "cloth", "book"}, {"plate", "plate", "plate"}, {"book", "book", "book"}, {"record", "record", "tray"}, {"spanner", "spanner", "spanner"}};
    for (int k = 0; k < Trades; ++k) {
        for (int late = 0; late < 2; ++late) for (int cold = 0; cold < 2; ++cold) {
            std::string name = std::string("market_") + kName[k];
            if (cold && (k == Fruit || k == Flowers)) name += "_winter";
            if (late) name += "_late";
            st.goods[k][late][cold] = city::prop(name.c_str());
        }
        for (int i = 0; i < 3; ++i) st.loose[k][i] = city::prop((std::string("loose_") + kLoose[k][i]).c_str());
    }
    st.top = city::prop("stall_top"); st.half = city::prop("stall_half"); st.sheet = city::prop("market_sheeted"); st.packed = city::prop("market_packed");
}

// share of what is still on the boards goes with the blow: up, and on the way the stall was pushed.
void strew(Stall& s, const city::Moving& at, Trade trade, float share, const float* way, int day) {
    const int n = int(34 * share * s.left);
    for (int i = 0; i < n; ++i) {
        const uint32_t r = mix(uint32_t(i) * 7919u ^ s.row * 104729u ^ st.frame);
        Bit b;
        b.mesh = st.loose[trade][r % 3];
        if (b.mesh < 0) continue;
        b.day = day;
        const float in[3] = {(2.4f * roll(r + 1) - 1.2f) * kM, (.95f + .45f * roll(r + 2)) * kM, (.5f - 1.2f * roll(r + 3)) * kM};
        float d[3];
        turned(at.q, in, d);
        const float up = .8f + 2.6f * roll(r + 4), a = 6.2832f * roll(r + 5), out = (.4f + 1.8f * roll(r + 6)) * kM, along = .35f + .5f * roll(r + 7);
        for (int k = 0; k < 3; ++k) b.p[k] = at.p[k] + d[k];
        b.v[0] = way[0] * along + std::cos(a) * out; b.v[1] = up * kM; b.v[2] = way[2] * along + std::sin(a) * out;
        for (int k = 0; k < 3; ++k) b.w[k] = 9.f * (roll(r + 8u + uint32_t(k)) - .5f);
        const bool round = trade == Fruit || trade == Veg;
        b.flat = !round || r % 3 == 2;
        b.r = b.flat ? 14.f : 16.f + 4.f * roll(r + 11);
        if (st.bits.size() < kBits) st.bits.push_back(b); else st.bits[st.next++ % kBits] = b;
    }
    s.left *= 1 - share;
    s.upset = day;
    s.angry = 150;
}
void fall(Bit& b, float dt, double ox, double oz) {
    if (b.lies || dt <= 0) return;
    b.v[1] -= 9.81f * kM * dt;
    for (int k = 0; k < 3; ++k) b.p[k] += b.v[k] * dt;
    const float floor = city::height(float(b.p[0] + ox), float(b.p[2] + oz)) + b.r;
    if (b.p[1] < floor) {
        b.p[1] = floor;
        const float fast = std::hypot(b.v[0], b.v[2]);
        b.v[1] = b.v[1] < -1.2f * kM ? -b.v[1] * (b.flat ? .12f : .34f) : 0.f;
        const float hold = (std::max)(0.f, 1 - (b.flat ? 7.f : 1.1f) * dt - (b.flat ? 260.f : 38.f) * dt / (std::max)(fast, 1.f));
        b.v[0] *= hold; b.v[2] *= hold;
        if (b.flat) { for (float& w : b.w) w *= .6f; }
        else { b.w[0] = b.v[2] / b.r; b.w[1] = 0; b.w[2] = -b.v[0] / b.r; }      // it rolls as far as it goes
        if (fast < 14.f && b.v[1] == 0) {
            b.lies = true;
            if (b.flat) { const float yaw = std::atan2(b.q[1], b.q[3]); b.q[0] = b.q[2] = 0; b.q[1] = std::sin(yaw); b.q[3] = std::cos(yaw); }
        }
    }
    const float l = std::sqrt(b.w[0] * b.w[0] + b.w[1] * b.w[1] + b.w[2] * b.w[2]);
    if (l > .01f && !b.lies) {
        const float s = std::sin(l * dt / 2) / l, d[4] = {b.w[0] * s, b.w[1] * s, b.w[2] * s, std::cos(l * dt / 2)}, q[4] = {b.q[0], b.q[1], b.q[2], b.q[3]};
        b.q[0] = d[3] * q[0] + d[0] * q[3] + d[1] * q[2] - d[2] * q[1]; b.q[1] = d[3] * q[1] - d[0] * q[2] + d[1] * q[3] + d[2] * q[0];
        b.q[2] = d[3] * q[2] + d[0] * q[1] - d[1] * q[0] + d[2] * q[3]; b.q[3] = d[3] * q[3] - d[0] * q[0] - d[1] * q[1] - d[2] * q[2];
    }
}
}

void moved(uint32_t row, const city::Moving& at) {
    for (Stall& s : st.stalls) if (s.row == row) { s.now = at; s.seen = st.frame; return; }
}

void draw(const city::View& v, std::vector<city::Moving>& list) {
    std::vector<city::Person>& folk = st.folk;
    folk.clear();
    const city::File* f = city::file();
    if (!f) { st.stalls.clear(); st.bits.clear(); st.file = nullptr; const std::lock_guard<std::mutex> hold(gate); posts.clear(); manned.clear(); return; }
    if (f != st.file || f->raw.size() != st.size) open_file(*f);
    st.out = {};
    st.out.stalls = int(st.stalls.size());
    double o[3];
    city::origin(o);
    const float eye[3] = {float(v.rows[3] - o[0]), float(o[1] - v.rows[7]), float(v.rows[11] - o[2])};
    const float dt = st.last < 0 ? 0.f : float((std::min)(.05, (std::max)(0., v.seconds - st.last)));
    st.last = v.seconds;
    const bool holiday = year::holiday(v.day);
    static std::vector<Post> selling;
    static std::vector<Stand> manning;
    selling.clear(); manning.clear();
    for (Stall& s : st.stalls) {
        const bool shoved = s.seen == st.frame;
        const city::Moving& at = shoved ? s.now : s.at;
        const float far_ = std::hypot(at.p[0] - eye[0], at.p[2] - eye[2]);
        const Pitch p = pitch(s.pitch, v.day, v.hour, v.rain, holiday);
        if (s.upset != v.day) { s.upset = -1; s.left = 1; s.angry = 0; }
        s.angry = (std::max)(0.f, s.angry - dt);
        if (p.sight >= Open) ++st.out.open;
        const bool burns = p.sight != Folded && v.lamps > .2f;
        if (burns != s.burns && s.lamp >= 0) { s.burns = burns; city::lamp_power(unsigned(s.lamp), burns ? 1.5f : 0.f); }
        if (!shoved) { std::copy(s.at.p, s.at.p + 3, s.prev); std::fill(s.v, s.v + 3, 0.f); }
        if (far_ > kFar) continue;
        if (shoved && dt > 0) {
            // A shove is a change of its way within a tick or two; and what leans too far lets everything slide.
            float now[3];
            for (int k = 0; k < 3; ++k) now[k] = (at.p[k] - s.prev[k]) / (std::max)(dt, .004f);
            const float blow = std::sqrt((now[0] - s.v[0]) * (now[0] - s.v[0]) + (now[2] - s.v[2]) * (now[2] - s.v[2])) / kM;
            const float up = 1 - 2 * (at.q[0] * at.q[0] + at.q[2] * at.q[2]);
            if (p.sight >= Open && s.left > .05f && blow < 60.f && (blow > 1.3f || up < .86f)) strew(s, at, p.trade, up < .86f ? 1.f : (std::min)(1.f, (blow - .9f) / 3.2f), now, v.day);
            for (int k = 0; k < 3; ++k) { s.v[k] = now[k]; s.prev[k] = at.p[k]; }
        }
        const auto put = [&](int mesh, const city::Moving& where, bool canvas = false) {
            if (mesh < 0) return;
            city::Moving m = where;
            m.mesh = uint32_t(mesh); m.flags = canvas && burns ? 1u : 0u; m.scale = 1.f;
            if (!canvas) m.tint = 0xFFFFFFFFu;
            list.push_back(m);
            ++st.out.drawn;
        };
        if (p.trade >= 0) {
            if (p.sight != Folded) put(st.top, at, true); else if (p.halfway) put(st.half, at, true);
            // Strawberries have their months, and so have firs.
            const bool cold = p.trade == Fruit ? v.day < 135 || v.day > 270 : v.day >= 330 && v.day < 359;
            if (far_ < kGoods) {
                if (p.sight >= Open && s.left > .3f) put(st.goods[p.trade][p.sight == Late || s.left < .75f][cold], at);
                else if (p.sight == Sheeted) put(st.sheet, at);
                if (p.packed) put(st.packed, s.at);
            }
        }
        if (p.sight >= Open && s.left > .3f && !shoved && far_ < 12 * 1024.f) {
            float n[3];
            const float face[3] = {0, 0, -1};
            turned(s.at.q, face, n);
            selling.push_back({float(s.at.p[0] + o[0]), float(o[1] - s.at.p[1]), float(s.at.p[2] + o[2]), n[0], n[2], s.pitch, p.trade});
        }
        // Behind the boards: one, or two where there is much to weigh on a Saturday.
        const int men = !p.keeper || far_ > kFolk ? 0 : almanac::date(v.day).weekday == 5 && (p.trade == Fruit || p.trade == Veg || p.trade == Fish) ? 2 : 1;
        for (int k = 0; k < 2; ++k) {
            Stall::Keeper& w = s.man[k];
            if (k >= men) { w.there = false; continue; }
            const uint32_t who = mix(s.pitch * 31u + uint32_t(k) * 7u + 977u);
            // Every quarter of a minute or so something else, whoever they are and whatever the hour.
            const int beat = int((v.seconds + double(who % 97)) / (11. + who % 9)) + (s.angry > 149 ? 1 : 0);
            if (beat != w.beat || !w.there) {
                const uint32_t r = mix(who ^ uint32_t(beat) * 2654435761u);
                static const uint8_t busy[] = {city::ActServe, city::ActCounter, city::ActTalk, city::ActServe, city::ActCounter, city::ActStand, city::ActReach, city::ActTalkRelaxed},
                                     slow[] = {city::ActStand, city::ActWait, city::ActDrink, city::ActCounter, city::ActStand, city::ActTalkRelaxed, city::ActWait, city::ActRead},
                                     early[] = {city::ActStoop, city::ActHandsOn, city::ActHigh, city::ActCounter},
                                     cross[] = {city::ActAghast, city::ActTalkAngry, city::ActStoop, city::ActHearAngry};
                uint8_t act = s.angry > 0 ? cross[r % 4] : p.halfway ? uint8_t(city::ActHigh) : p.sight < Open ? early[r % 4] : p.sight == Late || !market_day(v.day) ? slow[r % 8] : busy[r % 8];
                w.before = w.there ? w.act : act;
                if (act != w.act || !w.there) w.since = w.there ? 0.f : 5.f + float(r % 60);
                w.act = act; w.beat = beat;
            }
            w.since += dt;
            w.turn += (.25f * (roll(who + uint32_t(w.beat)) - .5f) - w.turn) * (std::min)(1.f, 2 * dt);
            const float x = men == 2 ? (k ? 270.f : -250.f) : 60.f * (roll(who) - .5f) + (p.trade == Fish ? 150.f : -40.f);
            const float in[3] = {x, 0, 505.f + 25.f * roll(who + 1)}, face[3] = {0, 0, -1};     // the city's own axes: the front looks to -z
            float d[3], n[3];
            turned(s.at.q, in, d); turned(s.at.q, face, n);
            city::Person e = {};
            for (int i = 0; i < 3; ++i) e.now.p[i] = s.at.p[i] + d[i];
            const float floor = city::height(float(e.now.p[0] + o[0]), float(e.now.p[2] + o[2]));
            if (std::fabs(floor - e.now.p[1]) < 150) e.now.p[1] = floor;
            e.now.yaw = std::atan2(n[0], n[2]) + w.turn;
            Stand here;
            here.pitch = int(s.pitch); here.which = k; here.yaw = std::atan2(n[0], n[2]); here.now = p;
            std::copy(e.now.p, e.now.p + 3, here.p);
            manning.push_back(here);
            if (s.pitch < 64 && others[s.pitch * 2 + unsigned(k)].load(std::memory_order_relaxed)) { w.there = false; continue; }
            e.now.since = w.since; e.now.act = w.act;
            e.now.flags = w.act == city::ActDrink ? city::PersonMug : 0;
            e.now.manner = uint8_t(s.angry > 0 ? city::MannerCross : v.hour < 7.5f ? city::MannerTired : city::MannerPlain); e.now.bears = 120;
            e.now.mien = uint8_t(s.angry > 0 ? city::MienAnger : city::MienPlain); e.now.felt = uint8_t(s.angry > 0 ? 180 : 0);
            if (!w.there) w.was = e.now;
            e.was = w.was; e.was.act = e.now.act;
            w.was = e.now;
            e.before = w.before;
            const char* kind = p.trade == Flowers || (who >> 8) % 5 < 2 ? ((who >> 4) % 3 ? "woman" : "oldwoman") : (who >> 4) % 3 ? "man" : p.trade == Records ? "youngman" : "oldman";
            const auto* const book = city::life_book();    // whoever has the pitch, if the town knows him
            const int c = book ? book->pitch(int(s.pitch), k) : -1;
            e.look = uint16_t(c >= 0 ? city::life_face(uint32_t(c)) : city::people_look(kind, who));
            e.wears = c >= 0 ? city::people_wears(e.look, uint32_t(c)) : uint16_t(0);      // the same coat near and far
            folk.push_back(e);
            w.there = true;
            ++st.out.keepers;
        }
    }
    for (Bit& b : st.bits) {
        if (b.day != v.day) continue;
        fall(b, dt, o[0], o[2]);
        if (std::hypot(b.p[0] - eye[0], b.p[2] - eye[2]) > 45 * 1024.f) continue;
        city::Moving m = {};
        std::copy(b.p, b.p + 3, m.p); std::copy(b.q, b.q + 4, m.q);
        m.mesh = uint32_t(b.mesh); m.tint = 0xFFFFFFFFu; m.scale = 1.f;
        list.push_back(m);
        ++st.out.strewn;
    }
    ++st.frame;
    const std::lock_guard<std::mutex> hold(gate);
    posts.swap(selling);
    manned.swap(manning);
}
void join(std::vector<city::Person>& folk) { folk.insert(folk.end(), st.folk.begin(), st.folk.end()); }
Stats stats() { return st.out; }
int stands(Stand* out, int room, float x, float z, float reach) {
    const std::lock_guard<std::mutex> hold(gate);
    int n = 0;
    for (const Stand& s : manned) if (n < room && std::hypot(s.p[0] - x, s.p[2] - z) < reach) out[n++] = s;
    return n;
}
void kept(int pitch, int which, bool on) {
    if (pitch >= 0 && pitch < 64 && which >= 0 && which < 2) others[size_t(pitch) * 2 + size_t(which)].store(on, std::memory_order_relaxed);
}

// ---------------------------------------------------------------------------------------------- over the counter
namespace {
struct Good { int pence, health; const wchar_t *en, *ko, *like, *like_ko; };
const Good kGood[Trades] = {
    {10, 30, L"Buy an apple, 10p", L"\uc0ac\uacfc \ud558\ub098 \uc0ac\uae30, 10\ud39c\uc2a4", L"A Cox, cold from the night. Gone in five bites.", L"\ubc24\uacf5\uae30\uc5d0 \ucc28\uac00\uc6cc\uc9c4 \uc0ac\uacfc. \ub2e4\uc12f \uc785\uc5d0 \ub05d\ub0ac\ub2e4."},
    {10, 25, L"Buy a carrot, 10p", L"\ub2f9\uadfc \ud558\ub098 \uc0ac\uae30, 10\ud39c\uc2a4", L"Wiped on a sleeve. One sees better in the dark, they say.", L"\uc18c\ub9e4\uc5d0 \uc4f1 \ub2e6\uc740 \ub2f9\uadfc. \ubc24\ub208\uc774 \ubc1d\uc544\uc9c4\ub2e4\uace0\ub4e4 \ud55c\ub2e4."},
    {100, 70, L"Buy a tub of cockles, \u00a31", L"\uaf2c\ub9c9 \ud55c \ucef5 \uc0ac\uae30, 1\ud30c\uc6b4\ub4dc", L"Vinegar and a wooden fork. The sea, in short.", L"\uc2dd\ucd08\uc5d0 \ub098\ubb34 \ud3ec\ud06c. \uac04\ub2e8\ud788 \ub9d0\ud574 \ubc14\ub2e4\ub2e4."},
    {20, 45, L"Buy a bap, 20p", L"\ub465\uadfc \ube75 \ud558\ub098 \uc0ac\uae30, 20\ud39c\uc2a4", L"Still warm underneath. The flour stays on her gloves until Tuesday.", L"\uc544\ub798\ucabd\uc740 \uc544\uc9c1 \ub530\ub73b\ud558\ub2e4. \uc7a5\uac11\uc5d0 \ubb3b\uc740 \ubc00\uac00\ub8e8\ub294 \ud654\uc694\uc77c\uae4c\uc9c0 \uac04\ub2e4."},
    {50, 60, L"Buy a piece of cheese, 50p", L"\uce58\uc988 \ud55c \uc870\uac01 \uc0ac\uae30, 50\ud39c\uc2a4", L"The strong one. The keeper nods: well chosen.", L"\uc13c \ub188\uc73c\ub85c \uace8\ub790\ub2e4. \uc8fc\uc778\uc774 \uace0\uac1c\ub97c \ub044\ub355\uc778\ub2e4."},
    {200, 0, L"Buy a bunch of flowers, \u00a32", L"\uaf43 \ud55c \ub2e4\ubc1c \uc0ac\uae30, 2\ud30c\uc6b4\ub4dc", L"What was left of the week. It will look well in Winston's pantry.", L"\uc774\ubc88 \uc8fc\uc5d0 \ub0a8\uc740 \uaf43. \uc708\uc2a4\ud134\uc758 \uc2dd\ub8cc\uc2e4\uc5d0 \ub450\uba74 \uc81c\ubc95 \uc5b4\uc6b8\ub9b4 \uac83\uc774\ub2e4."},
    {50, 0, L"Buy a handkerchief, 50p", L"\uc190\uc218\uac74 \ud558\ub098 \uc0ac\uae30, 50\ud39c\uc2a4", L"With somebody else's initials. Cheaper that way.", L"\ub0a8\uc758 \uba38\ub9ac\uae00\uc790\uac00 \uc218\ub193\uc5ec \uc788\ub2e4. \uadf8\ub798\uc11c \uc2f8\ub2e4."},
    {50, 0, L"Buy a mug, 50p", L"\uba38\uadf8\uc794 \ud558\ub098 \uc0ac\uae30, 50\ud39c\uc2a4", L"One of a pair. The other one went in 1981.", L"\uc6d0\ub798\ub294 \ud55c \uc30d\uc774\uc5c8\ub2e4. \ub098\uba38\uc9c0\ub294 1981\ub144\uc5d0 \uae68\uc84c\ub2e4\uace0 \ud55c\ub2e4."},
    {50, 0, L"Buy a paperback, 50p", L"\ubb38\uace0\ubcf8 \ud55c \uad8c \uc0ac\uae30, 50\ud39c\uc2a4", L"The last page is missing. The keeper knows how it ends and will not say.", L"\ub9c8\uc9c0\ub9c9 \uc7a5\uc774 \uc5c6\ub2e4. \uc8fc\uc778\uc740 \uacb0\ub9d0\uc744 \uc544\ub294\ub370 \ub9d0\ud574 \uc8fc\uc9c0 \uc54a\ub294\ub2e4."},
    {50, 0, L"Buy a single, 50p", L"\uc2f1\uae00 \uc74c\ubc18 \ud55c \uc7a5 \uc0ac\uae30, 50\ud39c\uc2a4", L"The other side is the better one, says the keeper. It always is.", L"\uc8fc\uc778 \ub9d0\ub85c\ub294 \ub4b7\uba74\uc774 \ub0ab\ub2e4\uace0 \ud55c\ub2e4. \ub298 \uadf8\ub807\ub2e4."},
    {100, 0, L"Buy a spanner, \u00a31", L"\uc2a4\ud328\ub108 \ud558\ub098 \uc0ac\uae30, 1\ud30c\uc6b4\ub4dc", L"It fits nothing she owns. But it was a pound.", L"\ub9de\ub294 \ub370\ub294 \uc5c6\ub2e4. \uadf8\ub798\ub3c4 1\ud30c\uc6b4\ub4dc\uc600\ub2e4."}};
}
bool offer(float x, float y, float z, float yaw, Sale& out) {
    const std::lock_guard<std::mutex> hold(gate);
    for (const Post& p : posts) {
        const float dx = x - p.x, dz = z - p.z, ahead = dx * p.fx + dz * p.fz, side = dx * p.fz - dz * p.fx;
        if (std::fabs(y - p.y) > 200 || ahead < 380 || ahead > 900 || std::fabs(side) > 640) continue;
        if (std::sin(yaw) * p.fx + std::cos(yaw) * p.fz > -.6f) continue;                   // she looks at it
        if (std::fabs(side) < 210) continue;                                                // before the keeper himself
        out = {int(p.pitch), p.trade, kGood[p.trade].pence, p.x + p.fx * 260 + p.fz * side, p.z + p.fz * 260 - p.fx * side};
        return true;
    }
    return false;
}
const wchar_t* words(const Sale& s, bool ko) { return ko ? kGood[s.trade].ko : kGood[s.trade].en; }
std::wstring bought(const Sale& s, bool ko, int& health) {
    health = kGood[s.trade].health;
    return ko ? kGood[s.trade].like_ko : kGood[s.trade].like;
}
const wchar_t* short_of(bool ko) { return ko ? L"\uc794\ub3c8\uc774 \ubaa8\uc790\ub780\ub2e4. \uc8fc\uc778\uc774 \ud558\ub298\uc744 \ubcf8\ub2e4." : L"Not enough change. The keeper studies the sky."; }
} }
