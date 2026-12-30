// People for cityview's pictures: a crowd that keeps to the pavements by looking where it steps, pairs that talk,
// benches
// that are sat on. Only for looking at the renderer; the game's walkers know where they are going (city_walkers.h).
//   crowd N RADIUS          N people within RADIUS blocks of the views that follow; 0 takes them away
//   weather RAIN WET SNOW   umbrellas go up in the rain
//   parade U V YAW KIND ACT N APART    a row of them, facing YAW; KIND - for anybody or #LOOK, ACT of city::Act
//   figure U V YAW KIND ACT SEED       one more, walking on by itself
// mood MANNER MIEN FELT [SEED]       of the parades and figures that follow, numbers of the enums, 0 to 255; -1:
// anybody's
// moods U V YAW KIND ACT APART [MANNER..]    a row with one of every manner, or of these, and the face that goes with
// it
//   seen U V METRES                    what they look at from now on; seen 0: nothing
//   say LOUD                           they speak: 0 by themselves, to 255; -1: they do not
//   beside KIND ACT RIGHT AHEAD [TURN] one more beside whoever came last, in metres, and turned so many degrees
//   again SECONDS                      what happens once happens again after so long; 0: no more
//   lend FILE.ppl                       a film's motions; parade and figure then take their names for ACT
//   her U V                            Lara is there and the lens follows her: who comes too near it makes way
//   bent TURNED RIGHT AHEAD            the last one's shoulders turned, his upper body knocked: -127 to 127
//   bears MUCH                         of their manner, 1 to 255; 0: all
//   with BITS                          PersonState flags of whoever came last
//   change ACT SECONDS [DEGREES]       whoever came last goes over into ACT and back every so often, and turns so far round
//   turns DEGREES                      they all turn on the spot, so far in a second
#pragma once
#include "../src/city_data.h"
#include "../src/city_people.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

namespace crowd {
using namespace trmod;
inline std::vector<city::Person> others;                     // people somebody else puts out: the keepers of the market
struct Man {
    city::Person e{};
    float aim = 0, speed = 0, side = 0;
    bool walks = false, own = false;        // own: put there by "figure", stays when the crowd changes
    int keeper = -1;            // a dog's, or whoever this one walks beside: so far to the right and ahead
    float right = 182, ahead = 290;
    uint8_t bits = 0;           // flags of its own
    int other = -1;             // what it does in turn with its act, how long each, and how far round it turns then
    float every = 0, round_ = 0, left = 0;
};
struct {
    std::vector<Man> men;
    std::vector<city::Person> out;
    std::vector<int> cell;
    float rain = 0, wet = 0, snow = 0, radius = 60;
    int want = 0;
    bool fresh = false;
    double at = -1;
    uint32_t dice = 97;
    int manner = 0, mien = 0, felt = 0, say = -1, bears = 0;
    float again = 0, turning = 0;
    float seen[3] = {};
    bool sees = false;
} me;

inline float rnd() { me.dice = me.dice * 1664525u + 1013904223u; return float(me.dice >> 8) / 16777216.f; }
inline bool path(float x, float z) { return city::lies(x, z) == 1; }
inline bool clear(float x, float z, float yaw, float far_) {
    const float s = sinf(yaw), c = cosf(yaw);
    for (float d = 180; d <= far_; d += 180)
        if (!path(x + s * d + c * 130, z + c * d - s * 130)
            || !path(x + s * d - c * 130, z + c * d + s * 130)) return false;
    return true;
}
// The nearest way that does not lead off the pavement.
inline float choose(float x, float z, float yaw, float far_) {
    for (int k = 0; k < 13; ++k)
        for (int s = -1; s <= 1; s += 2) {
            const float a = yaw + s * k * .24f;
            if (clear(x, z, a, k > 9 ? far_ * .4f : far_)) return a;
        }
    return yaw + 3.14f;
}
inline const char* anybody() {
    static const struct { const char* kind; int share; } mix[] = {{"man", 15}, {"youngman", 13}, {"woman", 16},
        {"youngwoman", 14}, {"oldman", 6}, {"oldwoman", 7}, {"teenboy", 6}, {"teengirl", 6}, {"boy", 3}, {"girl", 3},
        {"schoolboy", 2}, {"schoolgirl", 2}, {"officeman", 7}, {"officewoman", 6}, {"docker", 3}, {"builder", 2},
            {"police", 1}, {"warden", 1}};
    int all = 0;
    for (const auto& m : mix) all += m.share;
    int t = int(rnd() * all);
    for (const auto& m : mix) if ((t -= m.share) < 0) return m.kind;
    return "man";
}
// The ground is given at the height of the pavements: a carriageway lies lower.
inline float floor_(float x, float z) {
    const auto l = city::lies(x, z);
    return city::height(x, z) - (l & 8 && l < 16 ? 48.f : 0.f);
}
inline Man person(const char* kind, city::Act act, float x, float z, float yaw) {
    Man m;
    m.e.look = uint16_t(kind[0] == '#' ? atoi(kind + 1) : city::people_look(kind, uint32_t(rnd() * 1e9f)));
    if (kind[0] != '#') m.e.wears = city::people_wears(m.e.look, uint32_t(rnd() * 1e9f));
    m.e.now.act = m.e.was.act = m.e.before = act;
    m.e.now.p[0] = x; m.e.now.p[2] = z; m.e.now.p[1] = floor_(x, z);
    m.e.now.yaw = m.aim = yaw;
    m.e.now.since = city::people_lasts(m.e.look, act) > 0 ? 0.f : 9.f;
    m.e.now.walked = rnd() * 40;
    m.e.now.manner = m.e.before_manner = uint8_t(me.manner < 0 ? int(rnd() * city::kManners) : me.manner);
    m.e.now.mien = uint8_t(me.mien < 0 ? int(rnd() * city::kMiens) : me.mien);
    m.e.now.felt = uint8_t(me.felt < 0 ? int(rnd() * 256) : me.felt);
    m.e.now.bears = uint8_t(me.bears);
    m.speed = city::people_pace(m.e.look, act, city::Manner(m.e.now.manner)) * 434.f * (.92f + .16f * rnd());
    m.walks = m.speed > 1;
    m.e.was = m.e.now;
    return m;
}
inline void dog_for(int keeper) {
    const Man& k = me.men[size_t(keeper)];
    Man d = person("dog", k.walks ? city::ActWalk : city::ActStand, k.e.now.p[0], k.e.now.p[2], k.e.now.yaw);
    d.keeper = keeper;
    d.walks = false;
    me.men.push_back(d);
}
inline void populate(float cx, float cz) {
    me.men.erase(std::remove_if(me.men.begin(), me.men.end(), [](const Man& m) { return !m.own; }), me.men.end());
    me.fresh = false;
    if (!me.want) return;
    // Benches first: two sit better than one.
    size_t n = 0;
    const auto* t = static_cast<const city::Thing*>(city::section("THNG", n));
    n /= sizeof(city::Thing);
    size_t bytes = 0;
    (void)bytes;
    const int bench = city::prop("bench");
    const float R = me.radius * 1024;
    size_t first = 0;
    { size_t mods = 0; city::section("MODS", mods); first = mods / 8; }
    for (size_t i = 0; t && i < n; ++i) {
        const float dx = t[i].p[0] - cx, dz = t[i].p[2] - cz;
        if (bench < 0 || t[i].mesh != first + size_t(bench) || dx * dx + dz * dz > R * R) continue;
        const float a = t[i].yaw * 6.2831853f / 65536.f;            // as modelled the front is to the south
        const float fx = sinf(a), fz = -cosf(a), rx = cosf(a), rz = sinf(a);
        const int k = rnd() < .75f ? 1 + (rnd() < .5f) : 0;
        for (int j = 0; j < k; ++j) {
            const float o = (j ? 1.f : -1.f) * 210.f;
            Man m = person(anybody(), k == 2 ? (j ? city::ActSitTalk : city::ActSit)
                : (rnd() < .3f ? city::ActSitRead : city::ActSit), t[i].p[0] + rx * o + fx * 60, t[i].p[2] + rz * o
                    + fz * 60, atan2f(fx, fz));
            m.e.now.p[1] = m.e.was.p[1] = t[i].p[1];
            me.men.push_back(m);
        }
    }
    for (int tries = 0; int(me.men.size()) < me.want && tries < me.want * 60; ++tries) {
        const float a = rnd() * 6.2831853f, r = sqrtf(rnd()) * R, x = cx + r * cosf(a), z = cz + r * sinf(a);
        bool ok = path(x, z);
        for (int k = 0; k < 8 && ok; ++k) ok = path(x + 200 * cosf(k * .785f), z + 200 * sinf(k * .785f));
        for (const Man& m : me.men) { const float dx = m.e.now.p[0] - x,
            dz = m.e.now.p[2] - z; if (dx * dx + dz * dz < 330 * 330) { ok = false; break; } }
        if (!ok) continue;
        const float way = rnd() * 6.2831853f, p = rnd();
        if (p < .12f) {                                             // two or three in talk
            const int k = rnd() < .7f ? 2 : 3;
            for (int j = 0; j < k; ++j) {
                const float b = way + 6.2831853f * j / k, d = k == 2 ? 200.f : 240.f;
                const float px = x + sinf(b) * d, pz = z + cosf(b) * d;
                if (!path(px, pz)) continue;
                me.men.push_back(person(anybody(), j == 0 ? city::ActTalk : rnd() < .25f ? city::ActLaugh
                    : city::ActListen, px, pz, b + 3.14159f + (rnd() - .5f) * .3f));
            }
        } else if (p < .21f) {
            const city::Act acts[] = {city::ActWait, city::ActStand, city::ActWait, city::ActSmoke, city::ActEat,
                city::ActRead, city::ActBrowse, city::ActStand};
            me.men.push_back(person(anybody(), acts[int(rnd() * 7.99f)], x, z, choose(x, z, way, 500)));
        } else {
            const float yaw = choose(x, z, way, 5000);
            city::Act act = rnd() < .06f ? city::ActHurry : city::ActWalk;
            const float q = rnd();
            if (q < .07f) act = city::ActShop; else if (q < .095f) act = city::ActPram; else if (q < .12f) act =
                city::ActDog;
            const char* kind = act == city::ActPram ? (rnd() < .8f ? "youngwoman" : "youngman") : act == city::ActShop
                || act == city::ActDog ? (rnd() < .5f ? "woman" : "oldman") : anybody();
            me.men.push_back(person(kind, act, x, z, yaw));
            if (act == city::ActDog) dog_for(int(me.men.size()) - 1);
        }
    }
    printf("crowd: %zu people\n", me.men.size());
}
inline void step(float dt) {
    for (size_t i = 0; i < me.men.size(); ++i) {
        Man& m = me.men[i];
        city::Person& e = m.e;
        e.was = e.now;
        e.now.since += dt;
        if (me.again > 0 && e.now.since > me.again && city::people_lasts(e.look, city::Act(e.now.act)) > 0) {
            e.now.since = 0;
            e.before = city::ActStand;
        }
        e.now.flags = me.rain > .15f && ((e.look * 2654435761u) >> 24) % 100 < 62 ? city::PersonUmbrella : 0;
        if (me.sees) { e.now.flags |= city::PersonLooks; for (int k = 0; k < 3; ++k) e.now.look[k] = me.seen[k]; }
        if (me.say >= 0) { e.now.flags |= city::PersonSpeaks; e.now.loud = uint8_t(me.say * rnd()); }
        e.now.flags |= m.bits;
        if (m.other >= 0 && e.now.since > m.every) {
            e.before = e.now.act; e.now.act = uint8_t(m.other); m.other = e.before; e.now.since = 0; m.left = m.round_;
            m.speed = city::people_pace(e.look, city::Act(e.now.act), city::Manner(e.now.manner)) * 434.f;
        }
        const float way = (std::max)(-2.8f * dt, (std::min)(2.8f * dt, m.left)) + me.turning * dt;
        m.left -= way - me.turning * dt;
        e.now.yaw += way;
        if (m.every > 0 && !m.walks) {
            const float d = m.speed * dt;
            e.now.p[0] += sinf(e.now.yaw) * d; e.now.p[2] += cosf(e.now.yaw) * d; e.now.walked += d / 434.f;
            e.now.p[1] = floor_(e.now.p[0], e.now.p[2]);
        }
        if (m.keeper >= 0) {
            const city::PersonState& k = me.men[size_t(m.keeper)].e.now;
            const float s = sinf(k.yaw), c = cosf(k.yaw), r = m.right, f = m.ahead;
            const float x = k.p[0] + c * r + s * f, z = k.p[2] - s * r + c * f;
            e.now.walked += sqrtf((x - e.now.p[0]) * (x - e.now.p[0]) + (z - e.now.p[2]) * (z - e.now.p[2])) / 434.f
                * (e.was.since > 9.01f);
            e.now.p[0] = x; e.now.p[2] = z; e.now.p[1] = floor_(x, z); e.now.yaw = k.yaw + m.side;
            continue;
        }
        if (!m.walks) continue;
        float* p = e.now.p;
        float shove = 0, slow = 1;
        const float s0 = sinf(e.now.yaw), c0 = cosf(e.now.yaw);
        for (size_t j = 0; j < me.men.size(); ++j) {                // whoever is in the way is passed on the right
            if (j == i || me.men[j].keeper >= 0) continue;
            const float dx = me.men[j].e.now.p[0] - p[0], dz = me.men[j].e.now.p[2] - p[2], f = dx * s0 + dz * c0,
                r = dx * c0 - dz * s0;
            if (f > 0 && f < 1100 && fabsf(r) < 330) { shove -= (r > -60 ? 1.f : -1.f) * (1 - f / 1100) * .9f;
                if (f < 420) slow = (std::min)(slow, f < 260 ? .25f : .65f); }
        }
        if (!clear(p[0], p[2], m.aim, 900)) m.aim = choose(p[0], p[2], m.aim, 2200);
        const float want = m.aim + (clear(p[0], p[2], m.aim + shove, 500) ? shove : 0);
        e.now.yaw += (std::max)(-2.6f * dt, (std::min)(2.6f * dt, remainderf(want - e.now.yaw, 6.2831853f)));
        const float d = m.speed * slow * dt;
        p[0] += sinf(e.now.yaw) * d; p[2] += cosf(e.now.yaw) * d;
        const float y = floor_(p[0], p[2]);
        p[1] += (y - p[1]) * (std::min)(1.f, dt * 9);
        e.now.walked += d / 434.f;
    }
}
// Before every picture: the crowd as it is at that second, seen from (x, z).
inline void advance(city::View& v, bool submit = true) {
    v.rain = me.rain; v.wet = me.wet; v.snow = me.snow;
    if (!city::people_ready()) return;
    if (me.fresh) { populate(v.rows[3] - v.rows[8] * me.radius * 400, v.rows[11] - v.rows[10] * me.radius * 400);
        me.at = v.seconds; for (int k = 0; k < 40; ++k) step(1 / 30.f); }
    int n = 0;
    while (me.at < v.seconds && n++ < 90) { step(1 / 30.f); me.at += 1 / 30.; }
    me.out.clear();
    for (const Man& m : me.men) me.out.push_back(m.e);
    me.out.insert(me.out.end(), others.begin(), others.end());
    if (submit) city::people(me.out.data(), unsigned(me.out.size()), float(1 - (me.at - v.seconds) * 30));
}
inline bool command(const std::string& name, std::istringstream& s) {
    if (name == "her") {
        float u = 0, w = 0, rows[30][4] = {};
        if (!(s >> u >> w)) { city::figure(nullptr); return true; }
        for (auto& r : rows) { r[0] = u * 1024; r[1] = -floor_(u * 1024, w * 1024); r[2] = w * 1024; r[3] = 1; }
        city::figure(rows, true);
        return true;
    }
    if (name == "crowd") { s >> me.want >> me.radius; me.fresh = true; me.dice = 97; if (!me.want) me.men.clear();
        return true; }
    if (name == "lend") {                                // a film's motions: parade and figure take their names
        std::string path;
        std::getline(s >> std::ws, path);
        std::ifstream f(path, std::ios::binary);
        const std::string all((std::istreambuf_iterator<char>(f)), {});
        printf("lend %s: %s\n", path.c_str(), city::people_lend(all.data(), all.size()) ? "yes" : "no");
        return true;
    }
    if (name == "mood") { s >> me.manner >> me.mien >> me.felt; return true; }
    if (name == "say") { s >> me.say; return true; }
    if (name == "bears") { s >> me.bears; return true; }
    if (name == "again") { s >> me.again; return true; }
    if (name == "bent") {
        int v[3] = {0, 0, 0};
        s >> v[0] >> v[1] >> v[2];
        if (!me.men.empty()) for (auto* p : {&me.men.back().e.was, &me.men.back().e.now}) {
            p->turned = int8_t(v[0]); p->sway[0] = int8_t(v[1]); p->sway[1] = int8_t(v[2]);
        }
        return true;
    }
    if (name == "with") { int b = 0; s >> b; if (!me.men.empty()) me.men.back().bits = uint8_t(b); return true; }
    if (name == "turns") { s >> me.turning; me.turning *= .01745329f; return true; }
    if (name == "change") {
        int act = 0;
        float t = 3, r = 0;
        s >> act >> t >> r;
        if (!me.men.empty()) { Man& m = me.men.back(); m.other = act; m.every = t; m.round_ = r * .01745329f; m.walks = false; }
        return true;
    }
    if (name == "beside") {
        std::string kind;
        int act = 0;
        float right = 0, ahead = 0, turn = 0;
        if (!(s >> kind >> act >> right >> ahead) || me.men.empty()) return true;
        s >> turn;
        size_t k = me.men.size() - 1;
        while (me.men[k].keeper >= 0) k = size_t(me.men[k].keeper);
        const city::PersonState at = me.men[k].e.now;
        const float a = at.yaw, x = at.p[0] + (cosf(a) * right + sinf(a) * ahead) * 434,
            z = at.p[2] + (cosf(a) * ahead - sinf(a) * right) * 434;
        Man m = person(kind.c_str(), city::Act(act), x, z, a + turn * .01745329f);
        m.keeper = int(k); m.right = right * 434; m.ahead = ahead * 434; m.side = turn * .01745329f;
        m.walks = false; m.own = true;
        me.men.push_back(m);
        return true;
    }
    if (name == "seen") {
        float u = 0, w = 0, h = 0;
        me.sees = bool(s >> u >> w >> h);
        me.seen[0] = u * 1024; me.seen[2] = w * 1024; me.seen[1] = city::height(u * 1024, w * 1024) + h * 434;
        return true;
    }
    if (name == "moods") {
        float u, w, yaw, apart = 1;
        std::string kind;
        int act = 0;
        if (!(s >> u >> w >> yaw >> kind >> act)) return true;
        s >> apart;
        std::vector<int> some;
        for (int k; s >> k;) if (k >= 0 && k < city::kManners) some.push_back(k);
        if (some.empty()) for (int k = 0; k < city::kManners; ++k) some.push_back(k);
        // the face that goes with it
        static const uint8_t face[city::kManners] = {0, 0, city::MienTired, city::MienSorrow, city::MienAnger,
            city::MienJoy,
            city::MienFear, city::MienTired, city::MienPain, city::MienFondness, 0};
        const float a = yaw * .01745329f;
        const int manner = me.manner, mien = me.mien, felt = me.felt, n = int(some.size());
        me.men.clear(); me.fresh = false; me.want = 0; me.dice = 5;
        for (int i = 0; i < n; ++i) {
            const float o = (i - (n - 1) * .5f) * apart * 434;
            me.manner = some[size_t(i)]; me.mien = face[me.manner]; me.felt = me.mien ? 255 : 0;
            Man m = person(kind == "-" ? "" : kind.c_str(), city::Act(act), u * 1024 + cosf(a) * o,
                w * 1024 - sinf(a) * o, a);
            m.own = true;
            m.e.now.p[1] = m.e.was.p[1] = floor_(m.e.now.p[0], m.e.now.p[2]);
            me.men.push_back(m);
        }
        me.manner = manner; me.mien = mien; me.felt = felt;
        return true;
    }
    if (name == "weather") { s >> me.rain >> me.wet >> me.snow; return true; }
    if (name == "parade" || name == "figure") {
        float u, w, yaw, apart = 1;
        std::string kind, what;
        int act = 0, n = 1;
        if (!(s >> u >> w >> yaw >> kind >> what >> n)) return true;
        act = isdigit(uint8_t(what[0])) ? std::stoi(what) : (std::max)(0, city::people_lent(what.c_str()));
        s >> apart;
        const float a = yaw * .01745329f;
        if (kind == "-") kind = "";
        if (name == "parade") { me.men.clear(); me.fresh = false; me.want = 0; me.dice = 5 + act; } else { me.dice =
            uint32_t(n) * 7919u; n = 1; }
        for (int i = 0; i < n; ++i) {
            const float o = (i - (n - 1) * .5f) * apart * 434;
            Man m = person(kind.c_str(), city::Act(act), u * 1024 + cosf(a) * o, w * 1024 - sinf(a) * o, a);
            if (name == "parade") m.walks = false;
            m.e.now.p[1] = m.e.was.p[1] = floor_(m.e.now.p[0], m.e.now.p[2]);
            m.own = name == "figure";
            me.men.push_back(m);
            if (act == city::ActDog && m.own) { dog_for(int(me.men.size()) - 1); me.men.back().own = true; }
        }
        return true;
    }
    return false;
}
// N of a kind, one after another, change between two acts and turn round meanwhile: how far a shoe that is down goes, and
// the furthest a hand or the head gets in one sixtieth of a second.
template<class Draw> void shoes(const char* kind, int act, int other, float degrees, int n, Draw draw) {
    double slid = 0, down_ = 0;
    float worst = 0, jump = 0, was_jump = 0;
    for (int k = 0; k < n; ++k) {
        me.men.clear();
        me.want = 0; me.fresh = false; me.dice = uint32_t(k) * 7919u + 3u;
        Man m = person(kind, city::Act(act), 204 * 1024.f, 186 * 1024.f, 0);
        m.walks = false; m.other = other; m.every = 2.2f; m.round_ = degrees * .01745329f * (k & 1 ? 1.f : -1.f);
        m.speed = city::people_pace(m.e.look, city::Act(act)) * 434.f;
        me.men.push_back(m);
        float last[5][3] = {}, mine = 0, lowest[2] = {1e9f, 1e9f};
        for (int i = 0; i < 400; ++i) {
            const double t = 100 + k * 20 + i / 60.;
            if (!i) me.at = t;
            draw(t);
            const int which[5] = {0, 1, 5, 9, 17};
            for (int j = 0; j < 5; ++j) {
                float a[3] = {};
                city::people_foot(0, which[j], a);
                const float d = hypotf(a[0] - last[j][0], a[2] - last[j][2]) / .434f;
                if (j < 2) lowest[j] = (std::min)(lowest[j], a[1]);
                if (i > 60 && j < 2 && a[1] - lowest[j] < 4 && last[j][1] - lowest[j] < 4) { slid += d; mine += d; down_ += 1 / 60.; }
                const float all = d + fabsf(a[1] - last[j][1]) / .434f;
                if (i > 60 && j > 1) { jump = (std::max)(jump, all); was_jump += all > 60; }
                memcpy(last[j], a, sizeof a);
            }
        }
        worst = (std::max)(worst, mine);
    }
    printf("shoes %-8s %d and %d, %.0f degrees: %.1f mm a second while down, %.0f mm in six seconds at worst; a hand or the head"
        " goes %.0f mm in a frame at most, over 60 mm %.0f times\n", kind, act, other, degrees, slid / down_, worst, jump, was_jump);
}
// Walks n of a kind straight on over level ground at their own pace and follows the balls of their feet on the card.
template<class Draw> void feet(const char* kind, int act, int n, Draw draw) {
    float worst = 0, sum = 0, by = 0;
    int steps = 0;
    for (int k = 0; k < n; ++k) {
        me.men.clear();
        me.want = 0; me.fresh = false; me.dice = uint32_t(k) * 7919u + 3u;
        Man m = person(kind, city::Act(act), 204 * 1024.f, 186 * 1024.f, 0);
        const float y = m.e.now.p[1];
        const unsigned look = m.e.look;
        const float pace = city::people_pace(look, city::Act(act));
        m.walks = false;
        me.men.push_back(m);
        struct At { float x, y, z; };
        std::vector<At> path[2];
        for (int i = 0; i < 240; ++i) {
            const double t = 100 + i / 60.;
            city::Person& e = me.men[0].e;
            const float gone = pace * float(i / 60.);
            e.now.p[2] = 186 * 1024.f + gone * 434; e.now.p[1] = y; e.now.walked = 7.3f + gone;
            e.was = e.now;
            me.at = t;
            draw(t);
            for (int s = 0; s < 2; ++s) { At a{}; city::people_foot(0, s, &a.x); path[s].push_back(a); }
        }
        float mine = 0;
        for (auto& p : path) {
            float low = 1e9f;
            for (const At& a : p) low = (std::min)(low, a.y);
            // while the ball is down and still, the shoe should be too
            for (size_t i = 1; i < p.size();) {
                size_t j = i;
                const auto down = [&](size_t q) { return p[q].y < low + 5 && fabsf(p[q].z - p[q - 1].z) * 60 < 434
                    * .25f; };
                while (j < p.size() && down(j)) ++j;
                if (j - i > 8) {
                    float a = 1e9f, b = -1e9f, c = 1e9f, d = -1e9f;
                    for (size_t q = i; q < j; ++q) { a = (std::min)(a, p[q].z); b = (std::max)(b, p[q].z); c =
                        (std::min)(c, p[q].x); d = (std::max)(d, p[q].x); }
                    const float w = hypotf(b - a, d - c) / .434f;
                    mine = (std::max)(mine, w); sum += w; ++steps;
                }
                i = j + 1;
            }
        }
        worst = (std::max)(worst, mine);
        by += pace;
    }
    printf("feet %-10s act %d: %d people at %.2f m/s, %d steps, a planted shoe wanders %.1f mm on average, %.1f at worst\n",
        kind, act, n, by / n, steps, steps ? sum / steps : 0, worst);
}
}
