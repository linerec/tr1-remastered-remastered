// The Lucky Tide, the launderette and the barber's: what Lara can do there (laras_home/city/places_c.py). The arcade's
// games are plain classes of their own (city_rooms_c_*.h, test/rooms_games_test.cpp); here they get tubes, keys and noise.
#define NOMINMAX
#include "city_rooms_play.h"

#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "city_rooms_c_penny.h"
#include "city_rooms_c_road.h"
#include "common.h"
#include "game_tr1.h"

namespace trmod { namespace city { namespace play {
namespace {
constexpr float kPi = 3.14159265f;
uint64_t g_stamp = 1;                                       // no picture is like another

struct Q { float x = 0, y = 0, z = 0, w = 1; };
Q operator*(const Q& a, const Q& b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
Q about(int axis, float a) { Q q; const float s = std::sin(a * .5f); (axis == 0 ? q.x : axis == 1 ? q.y : q.z) = s; q.w = std::cos(a * .5f); return q; }
// A point given in a mark's own frame: x to the right as one looks at it, z towards the viewer.
void at(const Mark& m, float x, float y, float z, float* out) {
    const float c = std::cos(m.yaw), s = std::sin(m.yaw);
    out[0] = m.p[0] + x * c + z * s; out[1] = m.p[1] + y; out[2] = m.p[2] + z * c - x * s;
}
roomgl::Extra thing_at(int room, int model, const Mark& m, float x, float y, float z, const Q& q = Q(), uint32_t tint = 0xFFFFFFFF, float scale = 1) {
    roomgl::Extra e;
    e.room = room; e.model = model; e.tint = tint; e.scale = scale;
    at(m, x, y, z, e.p);
    const Q r = about(1, m.yaw) * q;
    e.q[0] = r.x; e.q[1] = r.y; e.q[2] = r.z; e.q[3] = r.w;
    return e;
}
void put(std::vector<roomgl::Extra>& list, const roomgl::Extra& e) { if (e.model >= 0 && list.size() < 900) list.push_back(e); }
// A picture on a flat that leans back by tilt, its middle at the mark.
roomgl::Screen flat(int room, int picture, const Mark& m, float w, float h, float tilt, float off, float x = 0, float y = 0) {
    roomgl::Screen s;
    const float c = std::cos(m.yaw), n = std::sin(m.yaw), ct = std::cos(tilt), st = std::sin(tilt);
    const float f[3] = {n * ct, st, c * ct}, v[3] = {-n * st, ct, -c * st}, u[3] = {c, 0, -n};
    s.room = room; s.picture = picture;
    for (int k = 0; k < 3; ++k) {
        s.u[k] = u[k] * w; s.v[k] = v[k] * h;
        s.o[k] = m.p[k] + f[k] * off + u[k] * (x - w * .5f) + v[k] * (y - h * .5f);
    }
    return s;
}
uint32_t dye(int r, int g, int b) { return cabinet::rgb(r, g, b); }

// Arrows steer, action fires. The look key or Escape lets go.
struct Hands {
    bool esc = true, e_was = true;
    void begin() { esc = e_was = true; }
    bool leaves(uint32_t fresh) {
        const bool now = !cfg_testing() && game_focused() && (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0, hit = now && !esc;
        esc = now;
        return hit || (fresh & tr1::IN_LOOK) != 0;
    }
    cabinet::In read(bool pressed, uint32_t keys, uint32_t fresh) {
        const uint32_t action = tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN;
        const bool e = !cfg_testing() && game_focused() && (GetAsyncKeyState('E') & 0x8000) != 0;
        cabinet::In in;
        in.held = uint8_t(keys & 15u) | uint8_t((keys & action) || e || pressed ? cabinet::Fire : 0);
        in.fresh = uint8_t(fresh & 15u) | uint8_t(pressed || (e && !e_was) ? cabinet::Fire : 0);
        e_was = e;
        return in;
    }
};

// ==================================================================================================== the Lucky Tide
cabinet::Best g_best[3] = {
    {{{"WIN", 30000}, {"KAZ", 21000}, {"TED", 15000}, {"JOE", 11000}, {"ANN", 8000}, {"MUM", 5000}, {"SID", 2500}, {"DOG", 100}}},
    {{{"MUM", 19400}, {"TED", 14000}, {"ANN", 9600}, {"WIN", 7200}, {"JOE", 5000}, {"KAZ", 3200}, {"SID", 1600}, {"DOG", 10}}},
    {{{"KAZ", 33900}, {"WIN", 26000}, {"JOE", 17000}, {"SID", 11500}, {"TED", 8000}, {"MUM", 5200}, {"ANN", 3000}, {"DOG", 40}}}};

class Machine final : public Thing {
    enum Which { PatrolBoat, KelpMaze, CoastRoad };
    Which which_;
    std::unique_ptr<cabinet::Cabinet> game_;
    cabinet::Pic pic_;
    Mark tube_[2];
    Hands hands_;
    uint64_t stamp_ = 0;
    int beat_ = 0, rev_ = 0;
    bool there_ = false, on_ = false;
    static std::unique_ptr<cabinet::Cabinet> build(Which w) {
        if (w == PatrolBoat) return std::make_unique<cabinet::Patrol>(g_best[0]);
        if (w == KelpMaze) return std::make_unique<cabinet::Kelp>(g_best[1]);
        return std::make_unique<cabinet::Road>(g_best[2]);
    }
    bool wide() const { return which_ == CoastRoad; }
    float tilt() const { return (wide() ? 12.f : 23.86f) * kPi / 180; }                              // things_c.py: RACE, TILT
    void find(Play& p) {
        if (there_) return;
        static const char* const names[3][2] = {{"tube_patrol", ""}, {"tube_kelp", ""}, {"tube_road0", "tube_road1"}};
        for (int i = 0; i < 2; ++i) if (names[which_][i][0]) tube_[i] = p.mark(names[which_][i]);
        there_ = true;
    }
    void draw() { game_->draw(pic_); stamp_ = ++g_stamp; }
public:
    explicit Machine(const std::string& what) : which_(what == "lt_patrol" ? PatrolBoat : what == "lt_kelp" ? KelpMaze : CoastRoad), game_(build(which_)), pic_(game_->w, game_->h) {}
    void begin(Play& p) override {
        find(p);
        hands_.begin();
        p.dice = p.dice * 1664525u + 1013904223u + uint32_t(GetTickCount64());
        game_->coin(p.dice);
        p.sound("coin_in", tube_[0].p, .8f);
        p.sound("cab_start", tube_[0].p);
        p.say(which_ == PatrolBoat ? "lt_patrol_1" : which_ == KelpMaze ? "lt_kelp_1" : "lt_road_1");
        on_ = true; rev_ = 0;
        draw();
    }
    bool step(Play& p, bool pressed, uint32_t keys, uint32_t fresh, float dt) override {
        if (hands_.leaves(fresh)) { game_->walk_away(); on_ = false; p.say("lt_left"); return false; }
        const bool more = game_->step(hands_.read(pressed, keys, fresh), dt);
        for (const char* s : game_->heard) p.sound(s, tube_[0].p, .85f);
        if (game_->state() == cabinet::Cabinet::Playing) {            // a tune, or an engine that knows how fast it goes
            memcpy(p.music_p, tube_[0].p, sizeof p.music_p);
            if (wide()) {
                static const char* const revs[] = {"cab_engine0", "cab_engine1", "cab_engine2", "cab_engine3", "cab_engine4", "cab_engine5"};
                const float v = static_cast<const cabinet::Road&>(*game_).speed() * 5.4f;
                if (std::fabs(v - (float(rev_) + .5f)) > .72f) rev_ = (std::min)(5, (std::max)(0, int(v)));
                p.music = revs[rev_]; p.music_gain = .8f;
            } else { p.music = which_ == PatrolBoat ? "tune_patrol" : "tune_kelp"; p.music_gain = .55f; }
        }
        p.lens = wide() ? 1.3f : 1.25f;
        draw();
        if (!more) { on_ = false; p.say("lt_over", std::to_wstring(game_->score())); }
        return more;
    }
    void idle(Play& p, float dt) override {
        find(p);
        on_ = false;
        game_->step(cabinet::In(), dt);
        if (beat_++ % 3 == int(which_)) draw();                       // ten pictures a second will do while nobody plays
    }
    bool view(float* from, float* look) override {
        if (!tube_[0].there) return false;
        const float t = tilt();
        if (wide()) { at(tube_[0], 0, .10f, .64f, from); at(tube_[0], 0, -.02f, 0, look); return true; }
        at(tube_[0], 0, std::sin(t) * .50f + .015f, std::cos(t) * .50f, from);
        at(tube_[0], 0, 0, 0, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        if (!stamp_) return;
        static const char* const names[3] = {"lt_patrol", "lt_kelp", "lt_road"};
        const int id = canvas(names[which_], pic_.w, pic_.h, pic_.px, stamp_);
        if (id < 0) return;
        for (const Mark& m : tube_) {
            if (!m.there) continue;
            roomgl::Screen c = wide() ? flat(p.at, id, m, .404f, .354f, tilt(), -.012f) : flat(p.at, id, m, .300f, .386f, tilt(), -.014f);
            c.glow = on_ ? 1.15f : 1.f; c.rough = .35f; c.tube = true;
            s.push_back(c);
        }
    }
};

// The other titles: two pictures each, turned over by turns. And the booth, where one can ask.
class Change final : public Thing {
    std::vector<std::pair<Mark, int>> tube_;
    bool there_ = false;
    float t_ = 0;
    size_t said_ = 0;
    float p_[3];
public:
    explicit Change(const float* p) { memcpy(p_, p, sizeof p_); }
    void begin(Play& p) override {
        static const char* const lines[] = {"lt_change_1", "lt_change_2", "lt_change_3", "lt_change_4"};
        p.say(lines[said_++ % 4]);
        p.sound("coin_in", p_, .8f);
    }
    bool step(Play& p, bool, uint32_t, uint32_t, float dt) override { idle(p, dt); return false; }
    void idle(Play& p, float dt) override {
        t_ += dt;
        if (there_) return;
        there_ = true;
        static const char* const titles[] = {"clipper", "gull", "dan", "alley"};
        for (int i = 0; i < 4; ++i) for (int k = 0; k < 6; ++k) {
            const Mark m = p.mark("anim_" + std::string(titles[i]) + std::to_string(k));
            if (m.there) tube_.push_back({m, i});
        }
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        const int id = picture("cab_frames");
        if (id < 0) return;
        int k = 0;
        for (const auto& q : tube_) {
            roomgl::Screen c = flat(p.at, id, q.first, .300f, .386f, 23.86f * kPi / 180, -.014f);
            const int f = int(t_ * 2.3f + float(k++) * .7f) % 2;
            c.s0 = q.second * .25f + .002f; c.s1 = (q.second + 1) * .25f - .002f; c.t0 = f * .5f + .002f; c.t1 = (f + 1) * .5f - .002f;
            c.glow = 1.f; c.rough = .35f; c.tube = true;
            s.push_back(c);
        }
    }
};

// ------------------------------------------------------------------------------------------------ penny falls
class Falls final : public Thing {
    cabinet::Penny heap_{77};
    cabinet::Pic sign_{96, 20};
    Mark m_;
    Hands hands_;
    uint64_t stamp_ = 0;
    float wait_ = 0, still_ = 0, clock_ = 0, lucky_ = 0;
    int shown_ = -1, won_ = 0, run_ = 0, tokens_ = 0;
    bool on_ = false;
    void sign() {
        const int n = on_ ? heap_.purse : -2;
        if (n == shown_) return;
        shown_ = n;
        sign_.clear(cabinet::rgb(20, 6, 6));
        char s[24];
        if (on_) sprintf_s(s, "COPPERS %d", n); else sprintf_s(s, "TWO PENCE");
        cabinet::middle(sign_, 7, s, cabinet::rgb(255, 90, 40));
        stamp_ = ++g_stamp;
    }
    void sounds(Play& p) {
        int k = 0;
        for (const char* s : heap_.heard) if (k++ < 3) p.sound(s, m_.p, .9f);
    }
public:
    void begin(Play& p) override {
        m_ = p.mark("penny");
        hands_.begin();
        on_ = true; wait_ = .4f; still_ = 0; run_ = 0;
        heap_.purse = 25;
        won_ = heap_.won; tokens_ = heap_.tokens;
        p.sound("coin_in", m_.p, .8f);
        p.say("lt_penny_1", L"25");
    }
    bool step(Play& p, bool pressed, uint32_t keys, uint32_t fresh, float dt) override {
        clock_ += dt; wait_ -= dt; lucky_ -= dt;
        const cabinet::In in = hands_.read(pressed, keys, fresh);
        const bool leave = hands_.leaves(fresh) || in.hit(cabinet::Down);
        heap_.slot += ((in.on(cabinet::Right) ? 1.f : 0.f) - (in.on(cabinet::Left) ? 1.f : 0.f)) * dt * 1.15f;
        heap_.slot = (std::min)(1.f, (std::max)(-1.f, heap_.slot));
        std::vector<const char*> more;
        if (in.hit(cabinet::Fire) && wait_ <= 0 && heap_.drop()) { wait_ = .22f; more = heap_.heard; heap_.heard.clear(); }
        heap_.step(dt);
        heap_.heard.insert(heap_.heard.begin(), more.begin(), more.end());
        sounds(p);
        if (heap_.won > won_) { run_ += heap_.won - won_; won_ = heap_.won; lucky_ = 1.2f; if (run_ >= 4) { p.say("lt_penny_run", std::to_wstring(run_)); run_ = -99; } }
        if (lucky_ <= 0) run_ = 0;
        if (heap_.tokens > tokens_) { tokens_ = heap_.tokens; p.say("lt_penny_token"); p.sound("cab_life", m_.p, .6f); }
        still_ = heap_.purse <= 0 && heap_.rests() ? still_ + dt : 0;
        sign();
        if (still_ > 5.f) { on_ = false; p.say("lt_penny_end"); return false; }
        if (leave) { on_ = false; p.say(heap_.purse ? "lt_penny_out" : "lt_penny_end", std::to_wstring(heap_.purse)); heap_.purse = 0; return false; }
        return true;
    }
    void idle(Play& p, float dt) override {
        if (!m_.there) m_ = p.mark("penny");
        on_ = false;
        clock_ += dt;
        heap_.step(dt);
        sign();
    }
    bool view(float* from, float* look) override {
        if (!m_.there) return false;
        at(m_, heap_.slot * .03f, .60f, .42f, from);
        at(m_, heap_.slot * .015f, .07f, -.10f, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>& s) override {
        using cabinet::Penny;
        static const uint32_t copper[8] = {dye(206, 112, 58), dye(168, 84, 42), dye(226, 140, 78), dye(140, 76, 42), dye(190, 100, 50), dye(120, 70, 44), dye(214, 122, 64), dye(156, 90, 52)};
        if (!m_.there) return;
        const int coin = model("penny_coin"), token = model("penny_token"), shelf = model("penny_shelf");
        put(e, thing_at(p.at, shelf, m_, 0, 0, heap_.shelf));
        for (const Penny::Coin& c : heap_.coin) {
            Q q = about(1, float(c.face) * .8f);
            if (c.where == Penny::Drop) q = about(2, c.t * 7) * about(0, kPi * .5f);
            else if (c.where == Penny::Tray || c.where == Penny::House) q = about(0, c.t * 9) * q;
            else if (c.lay) q = about(0, .06f * float(c.face % 3 - 1)) * about(2, .05f * float(c.face % 5 - 2)) * q;
            put(e, thing_at(p.at, c.kind ? token : coin, m_, c.x, c.y, c.z, q, copper[c.face & 7]));
        }
        if (on_ && heap_.purse > 0)                                   // the next one, waiting over the board
            put(e, thing_at(p.at, coin, m_, heap_.slot * (Penny::kHalf - Penny::kR * 1.4f), .372f + .003f * std::sin(clock_ * 7), Penny::kBack + .022f, about(0, kPi * .5f), copper[2]));
        if (stamp_) {
            const int id = canvas("lt_coppers", sign_.w, sign_.h, sign_.px, stamp_);
            if (id >= 0) {
                roomgl::Screen c = flat(p.at, id, m_, .216f, .045f, 0, Penny::kBack + .006f, 0, .102f);
                c.glow = 1.2f; c.rough = .3f;
                s.push_back(c);
            }
        }
    }
};
}

namespace {
Registered r_tide("lt_", [](const std::string& what, const float* p) -> std::unique_ptr<Thing> {
    if (what == "lt_penny") return std::make_unique<Falls>();
    if (what == "lt_change") return std::make_unique<Change>(p);
    return std::make_unique<Machine>(what);
});
}
namespace {
// ==================================================================================================== the launderette
struct Load {                                               // something that goes round behind glass
    Mark m;
    uint32_t cloth[5] = {}, water = 0xFFFFFFFF;
    float t = 0, turn = 1, level = 0, spin = 0;             // level: 0 dry .. 1 water and foam; spin: 0 tumbles .. 1 clings to the wall
    int n = 4;
    bool dryer = false, sock = false;
    void step(float dt) { t += dt * (1 + 5 * spin); }
    // Up the side with the drum, over, and down through the middle.
    void place(int i, float& x, float& y, float& a) const {
        const float r = dryer ? .200f : .112f, phase = t / (dryer ? 1.15f : 1.7f) + float(i) / float(n) + .13f * float(i % 2), k = phase - std::floor(phase);
        const float from = -1.75f, top = .75f + .25f * float(i % 3);
        float px, py;
        if (k < .62f) { const float b = from + (top - from) * k / .62f; px = r * std::cos(b); py = r * std::sin(b); }
        else {
            const float q = (k - .62f) / .38f, x0 = r * std::cos(top), y0 = r * std::sin(top), x1 = r * std::cos(from), y1 = r * std::sin(from);
            px = x0 + (x1 - x0) * q; py = y0 + (y1 - y0) * q * q + .03f * q * (1 - q);
        }
        if (spin > 0) { const float b = t * 2.6f + 6.2832f * float(i) / float(n); px += (r * 1.12f * std::cos(b) - px) * spin; py += (r * 1.12f * std::sin(b) - py) * spin; }
        x = px * turn; y = py; a = turn * (phase * 3.3f + float(i));
    }
    void show(int room, std::vector<roomgl::Extra>& e) const {
        if (!m.there) return;
        static const char* const names[2] = {"lump", "sock"};
        const int lump = model(names[0]), odd = model(names[1]);
        for (int i = 0; i < n; ++i) {
            float x, y, a;
            place(i, x, y, a);
            const float deep = dryer ? -.34f + .05f * float(i % 3) : -.16f + .035f * float(i % 3);
            put(e, thing_at(room, lump, m, x, y, deep, about(2, a) * about(0, a * .7f), cloth[i], dryer ? 1.5f : 1.f + .12f * float(i % 2)));
        }
        if (sock) { float x, y, a; place(n, x, y, a); put(e, thing_at(room, odd, m, x * .9f, y * .9f, -.075f, about(2, a))); }
        if (level > .02f) {
            const float down = -.125f * (1 - level) + .006f * std::sin(t * 2.1f);
            put(e, thing_at(room, model("water"), m, 0, down, -.100f, about(2, .05f * std::sin(t * 1.9f)), water));
            put(e, thing_at(room, model("suds"), m, 0, down, 0, about(2, .07f * std::sin(t * 1.9f)), water));
        }
    }
};

class Washday final : public Thing {
    std::vector<Load> others_;
    Load hers_;
    Hands hands_;
    enum { Empty, Loading, Turning, Done } state_ = Empty;
    float t_ = 0, door_ = 1, hum_ = 0;
    int said_ = 0, times_ = 0;
    bool there_ = false, at_ = false;
    static uint32_t whites(int i) { static const uint32_t c[4] = {dye(240, 238, 230), dye(228, 232, 238), dye(244, 240, 226), dye(232, 230, 226)}; return c[i & 3]; }
    void find(Play& p) {
        if (there_) return;
        there_ = true;
        hers_.m = p.mark("wash_hers");
        static const uint32_t loads[6][5] = {
            {dye(60, 90, 150), dye(40, 50, 90), dye(190, 200, 210), dye(90, 120, 170), 0}, {dye(170, 50, 60), dye(120, 40, 60), dye(210, 120, 60), dye(90, 40, 50), 0}, {dye(90, 140, 100), dye(220, 214, 190), dye(60, 90, 70), dye(180, 190, 120), 0},
            {dye(230, 190, 90), dye(90, 120, 180), dye(220, 220, 214), dye(200, 90, 90), dye(80, 80, 90)}, {dye(150, 200, 220), dye(240, 236, 226), dye(120, 170, 200), dye(240, 240, 240), dye(200, 220, 230)}, {dye(90, 60, 110), dye(60, 60, 70), dye(160, 120, 170), dye(40, 40, 50), dye(120, 90, 140)}};
        for (int i = 0; i < 6; ++i) {
            Load l;
            l.m = p.mark((i < 3 ? "wash" : "dry") + std::to_string(i % 3));
            if (!l.m.there) continue;
            memcpy(l.cloth, loads[i], sizeof l.cloth);
            l.dryer = i > 2; l.n = l.dryer ? 5 : 4; l.t = float(i) * 3.7f; l.turn = i % 2 ? 1.f : -1.f;
            l.level = l.dryer ? 0.f : i == 0 ? .95f : i == 1 ? .55f : .8f;
            l.water = i == 1 ? dye(226, 206, 206) : dye(226, 232, 238);
            others_.push_back(l);
        }
    }
    void say_once(Play& p, int k) { if (at_ && said_ < k) { said_ = k; p.say("wash_" + std::to_string(k)); } }
    void go_on(Play& p, float dt) {
        find(p);
        for (Load& l : others_) l.step(dt);
        if ((hum_ -= dt) <= 0 && !others_.empty()) { hum_ = 7.9f; if (!at_) p.sound("wash_turn", others_[0].m.p, .5f); }
        if (state_ == Empty) { door_ = (std::min)(1.f, door_ + dt * .8f); return; }
        const float was = t_;
        t_ += dt;
        const auto passes = [&](float when) { return was < when && t_ >= when; };
        if (state_ == Loading) {
            hers_.n = (std::min)(4, int(t_ / .32f));
            if (t_ > 1.5f) door_ = (std::max)(0.f, door_ - dt * 1.7f);
            if (passes(2.05f)) p.sound("wash_door", hers_.m.p);
            if (passes(2.5f)) p.sound("wash_fill", hers_.m.p);
            if (t_ > 2.9f) { state_ = Turning; t_ = 0; }
            return;
        }
        if (state_ == Turning) {
            hers_.turn = std::fmod(t_, 24.f) < 12 ? 1.f : -1.f;
            hers_.sock = t_ > 7;
            hers_.level = t_ < 27 ? (std::min)(1.f, t_ / 4.f) : (std::max)(0.f, 1 - (t_ - 27) / 2.5f);
            hers_.spin = t_ < 29.5f ? 0.f : (std::min)(1.f, (t_ - 29.5f) / 2);
            const float pink = (std::min)(1.f, (std::max)(0.f, (t_ - 10) / 14));
            for (int i = 0; i < 4; ++i) hers_.cloth[i] = cabinet::mix(whites(i), dye(244, 128 + 6 * i, 160), pink);
            hers_.water = cabinet::mix(dye(238, 242, 244), dye(250, 172, 190), pink);
            hers_.step(dt);
            if (t_ > 7.6f) say_once(p, 2);
            if (t_ > 13) say_once(p, 3);
            if (t_ > 20) say_once(p, 4);
            if (passes(29)) p.sound("wash_spin", hers_.m.p);
            if (t_ > 36) { state_ = Done; t_ = 0; hers_.spin = 0; hers_.sock = false; p.sound("wash_done", hers_.m.p); say_once(p, 5); ++times_; }
            return;
        }
        door_ = (std::min)(1.f, door_ + dt * .9f);                    // everything comes out, pink and folded
        hers_.n = 0;
        if (t_ > 90) { state_ = Empty; hers_.n = 0; }
    }
public:
    void begin(Play& p) override {
        find(p);
        at_ = true;
        hands_.begin();
        if (state_ == Loading || state_ == Turning) { p.say("wash_busy"); return; }
        state_ = Loading; t_ = 0; said_ = 0;
        const Mark m = hers_.m;
        hers_ = Load();
        hers_.m = m; hers_.n = 0;
        for (int i = 0; i < 4; ++i) hers_.cloth[i] = whites(i);
        p.sound("coin_in", m.p, .8f);
        p.say("wash_1");
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        at_ = true;
        go_on(p, dt);
        if (state_ == Turning && t_ < 29) { p.music = "wash_turn"; p.music_gain = .9f; memcpy(p.music_p, hers_.m.p, sizeof p.music_p); }
        return !hands_.leaves(fresh) && !(fresh & 15u) && !(state_ == Done && t_ > 5);
    }
    void idle(Play& p, float dt) override { at_ = false; go_on(p, dt); }
    bool view(float* from, float* look) override {
        if (!hers_.m.there) return false;
        at(hers_.m, .10f, .26f, .92f, from);
        at(hers_.m, 0, state_ == Done ? .16f : .0f, -.06f, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        for (const Load& l : others_) l.show(p.at, e);
        if (!hers_.m.there) return;
        const float a = door_ * door_ * (3 - 2 * door_) * 1.95f;      // hung on its left
        put(e, thing_at(p.at, model("washer_door"), hers_.m, -.225f, 0, .008f, about(1, -a)));
        if (state_ == Loading || state_ == Turning) hers_.show(p.at, e);
        if (state_ == Done) put(e, thing_at(p.at, model("folded_pink"), hers_.m, 0, .462f, -.30f, about(1, .1f)));
    }
};

class Feel final : public Thing {                           // a hand in an empty drum
    float p_[3], t_ = 0;
    int n_ = 0;
public:
    explicit Feel(const float* p) { memcpy(p_, p, sizeof p_); }
    void begin(Play& p) override { t_ = 0; p.sound("wash_find", p_); }
    bool step(Play& p, bool, uint32_t, uint32_t, float dt) override {
        const float was = t_;
        t_ += dt;
        if (was < 1.1f && t_ >= 1.1f) p.say("feel_" + std::to_string(1 + n_++ % 5));
        return t_ < 1.2f;
    }
};
class Words final : public Thing {                          // somebody says one of several things
    std::string key_;
    int n_, k_ = 0;
public:
    Words(std::string key, int n) : key_(std::move(key)), n_(n) {}
    void begin(Play& p) override { p.say(key_ + std::to_string(1 + k_++ % n_)); }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};
Registered r_wash("wash_", [](const std::string& what, const float* p) -> std::unique_ptr<Thing> {
    if (what == "wash_put") return std::make_unique<Washday>();
    if (what == "wash_feel") return std::make_unique<Feel>(p);
    return std::make_unique<Words>("washtalk_", 3);
});

// ==================================================================================================== the barber's
class Chair final : public Thing {
    struct Lock { float x, z, y, v, a; uint32_t seed; };
    Mark m_, glass_;
    float t_ = 0, snip_ = 2.6f, cut_ = 0, sx_ = 0, sy_ = 0, hx_ = .9f, hy_ = 0, hz_ = 0;
    int said_ = 0;
    bool in_ = false;
    std::vector<Lock> hair_;
    static roomgl::Extra mirrored(roomgl::Extra e, float plane) { e.p[0] = 2 * plane - e.p[0]; e.q[1] = -e.q[1]; e.q[2] = -e.q[2]; return e; }
public:
    void begin(Play& p) override {
        m_ = p.mark("bchair"); glass_ = p.mark("looking");
        t_ = 0; snip_ = 3.4f; cut_ = 0; said_ = 0; in_ = true; hx_ = .9f;
        p.sound("barber_chair", m_.p, .8f);
    }
    bool step(Play& p, bool, uint32_t, uint32_t, float dt) override {
        const float was = t_;
        t_ += dt;
        p.lens = 1 + .28f * (std::min)(1.f, t_ / 3);
        const auto passes = [&](float when) { return was < when && t_ >= when; };
        if (passes(1.4f)) p.sound("barber_cape", m_.p);
        static const float when[8] = {3, 11, 19, 28, 37, 46, 56, 63};
        if (said_ < 8 && t_ > when[said_]) p.say("barber_" + std::to_string(++said_));
        const bool work = t_ > 3 && t_ < 55;
        const float head[3] = {m_.p[0], 1.4f, m_.p[2]};
        if (passes(33) || passes(42)) p.sound("barber_buzz", head, .8f);
        if (passes(8) || passes(50)) p.sound("barber_spray", head, .8f);
        const bool buzz = (t_ > 32.6f && t_ < 36) || (t_ > 41.6f && t_ < 45);
        if (work && !buzz && (snip_ -= dt) <= 0) {
            snip_ = .9f + p.unit() * 1.1f;
            cut_ = .55f;
            sx_ = (p.unit() - .5f) * .10f; sy_ = p.unit() * .11f;
            p.sound("barber_snip", head, .9f);
            if (hair_.size() < 26) hair_.push_back({sx_ + (p.unit() - .5f) * .5f, -.05f - p.unit() * .32f, 1.30f, 0, p.unit() * 6.28f, uint32_t(p.unit() * 9999)});
        }
        cut_ -= dt;
        // The hand comes to her ear, goes up and down there, and leaves when it is done.
        const float k = (std::min)(1.f, dt * 5);
        hx_ += ((work ? cut_ > 0 ? .118f + .012f * std::sin(cut_ * 40) : .150f : .95f) - hx_) * k * (work ? 1.f : .4f);
        hy_ += (sy_ - hy_) * k; hz_ += (sx_ - hz_) * k;
        for (Lock& h : hair_) if (h.y > .003f) { h.v = (std::min)(.75f, h.v + 5 * dt); h.y = (std::max)(.003f, h.y - h.v * dt); h.a += dt * 3; }
        return true;
    }
    bool seated() const override { return true; }
    void idle(Play& p, float dt) override {
        in_ = false;
        if (!m_.there) { m_ = p.mark("bchair"); glass_ = p.mark("looking"); }
        for (Lock& h : hair_) h.y = (std::max)(.003f, h.y - .6f * dt);
    }
    bool view(float* from, float* look) override {
        if (!m_.there) return false;
        const float up = .055f * (std::min)(1.f, t_ / 1.6f), k = t_ < 5 ? 0.f : (std::min)(1.f, (t_ - 5) / 3), roam = std::sin(t_ * .21f) * .16f * k;
        at(m_, 0, 1.31f + up + .004f * std::sin(t_ * 1.7f), .13f, from);
        const float down = .34f * (std::max)(0.f, 1 - (std::max)(0.f, t_ - 2.4f) / 2.2f);      // first at the cape, then at herself
        at(m_, roam, 1.18f - down + up + .05f * std::sin(t_ * .13f) * k, 1.6f, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!m_.there) return;
        const int hair = model("hair_c");
        for (const Lock& h : hair_) put(e, thing_at(p.at, hair, m_, h.x, h.y, h.z, about(1, h.a), dye(74, 38, 24), .42f));
        if (!in_) return;
        const float up = .055f * (std::min)(1.f, t_ / 1.6f), on = (std::min)(1.f, (std::max)(0.f, (t_ - 1.4f) / .7f));
        const auto both = [&](const roomgl::Extra& q, bool here) { if (here) put(e, q); if (glass_.there) put(e, mirrored(q, glass_.p[0])); };
        if (on > 0) both(thing_at(p.at, model("cape"), m_, 0, up - .35f * (1 - on), .02f, Q(), dye(150, 170, 176), .86f + .14f * on), true);
        both(thing_at(p.at, model("towel_head"), m_, 0, up, 0), false);
        if (hx_ < .85f) {                                   // a white sleeve and what it holds; the same before and behind, so the glass turns it about
            const roomgl::Extra arm = thing_at(p.at, model("barber_arm"), m_, hx_, 1.315f + up + hy_, .01f + hz_, about(2, -.10f));
            put(e, arm);
            if (glass_.there) {
                roomgl::Extra o = mirrored(arm, glass_.p[0]);
                const Q q = Q{o.q[0], o.q[1], o.q[2], o.q[3]} * about(1, kPi);
                o.q[0] = q.x; o.q[1] = q.y; o.q[2] = q.z; o.q[3] = q.w;
                put(e, o);
            }
        }
    }
};
Registered r_barber("barber_", [](const std::string& what, const float*) -> std::unique_ptr<Thing> {
    if (what == "barber_chair") return std::make_unique<Chair>();
    return what == "barber_card" ? std::make_unique<Words>("card_", 3) : std::make_unique<Words>("talk_", 3);
});
}
} } }
