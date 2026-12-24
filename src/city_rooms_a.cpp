// What Lara can do in the Crossed Keys, in Nell's Cafe and at the Golden Fry (laras_home/city/places_a.py makes the rooms).
#include "city_rooms_play.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { bool quest_flag(const char* name); }      // quest.cpp: what a story has left behind
namespace trmod { namespace city { namespace play {
namespace {
constexpr float kPi = 3.14159265f;
struct P2 { float x = 0, z = 0; };
P2 operator+(P2 a, P2 b) { return {a.x + b.x, a.z + b.z}; }
P2 operator-(P2 a, P2 b) { return {a.x - b.x, a.z - b.z}; }
P2 operator*(P2 a, float k) { return {a.x * k, a.z * k}; }
float dot(P2 a, P2 b) { return a.x * b.x + a.z * b.z; }
float len(P2 a) { return std::sqrt(dot(a, a)); }
P2 unit(P2 a) { const float l = len(a); return l > 1e-6f ? a * (1 / l) : P2{0, -1}; }
P2 turned(P2 a, float t) { const float c = std::cos(t), s = std::sin(t); return {a.x * c + a.z * s, a.z * c - a.x * s}; }
float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
// From the frame a mark stands in to the room's.
void world(const Mark& m, float x, float y, float z, float* out) {
    const P2 q = turned({x, z}, m.yaw);
    out[0] = m.p[0] + q.x; out[1] = m.p[1] + y; out[2] = m.p[2] + q.z;
}
// First tilted, then turned.
void spin(roomgl::Extra& e, float yaw, float tilt) {
    const float a = tilt * .5f, b = yaw * .5f;
    e.q[0] = std::sin(a) * std::cos(b); e.q[1] = std::cos(a) * std::sin(b); e.q[2] = -std::sin(a) * std::sin(b); e.q[3] = std::cos(a) * std::cos(b);
}
roomgl::Extra extra(const Play& p, const char* name, const float* at, float yaw = 0, float tilt = 0, uint32_t tint = 0xFFFFFFFF) {
    roomgl::Extra e;
    e.room = p.at; e.model = model(name); e.tint = tint;
    memcpy(e.p, at, sizeof e.p);
    spin(e, yaw, tilt);
    return e;
}
constexpr uint32_t rgb(uint32_t r, uint32_t g, uint32_t b) { return r | g << 8 | b << 16 | 0xFF000000u; }
// How much day comes through a pane at an hour of March.
float daylight(const Play& p) { return ease((p.hour - 6.f) / 2.f) * (1 - ease((p.hour - 17.f) / 2.2f)) * (1 - .4f * p.rain); }

// ================================================================================================ the Crossed Keys: pool
// Three reds and the black. The line swings, E holds it; the cue draws back and forth, E lets it go. Metres of the table:
// x across, z along it, the money goes in at +z.
class Pool final : public Thing {
    static constexpr float kW = .465f, kL = .93f, kR = .0254f, kGap = .062f;
    struct Ball { P2 p, v, w; float sunk = -1; uint32_t paint = 0; bool in = false; };      // w: how fast it rolls
    enum Phase { Aim, Force, Strike, Run, Done };
    Mark table_;
    std::vector<Ball> ball_;                                // 0 the white, 3 of red, the black
    Phase phase_ = Done;
    float t_ = 0, wait_ = 0, swing_ = 0, pull_ = 0, sight_ = 0, line_ = 0, clicked_ = 0, up_ = 0;
    int shots_ = 0, potted_ = 0;
    bool told_ = false, foul_ = false, over_ = false;
    P2 eye_, look_;

    static P2 pocket(int k) { return k < 4 ? P2{(k & 1 ? 1.f : -1.f) * (kW + .018f), (k & 2 ? 1.f : -1.f) * (kL + .018f)} : P2{(k & 1 ? 1.f : -1.f) * (kW + .034f), 0}; }
    static P2 mouth(int k) { return k < 4 ? P2{(k & 1 ? 1.f : -1.f) * (kW - .016f), (k & 2 ? 1.f : -1.f) * (kL - .016f)} : P2{(k & 1 ? 1.f : -1.f) * kW, 0}; }
    bool clear_way(P2 a, P2 b, int but, int but2) const {   // nothing within a ball's width of the way
        const P2 d = b - a;
        const float l = len(d);
        if (l < 1e-4f) return true;
        for (int i = 0; i < int(ball_.size()); ++i) {
            if (i == but || i == but2 || ball_[size_t(i)].in) continue;
            const float t = (std::min)(1.f, (std::max)(0.f, dot(ball_[size_t(i)].p - a, d) / (l * l)));
            if (len(ball_[size_t(i)].p - (a + d * t)) < 2 * kR) return false;
        }
        return true;
    }
    bool on(int i) const {                                  // may it be played?
        if (ball_[size_t(i)].in) return false;
        return i < 4 || potted_ >= 3;
    }
    void sight() {                                          // what a regular would play
        float best = 1e9f;
        P2 way{0, -1};
        for (int i = 1; i < int(ball_.size()); ++i) {
            if (!on(i)) continue;
            const P2 b = ball_[size_t(i)].p, c = ball_[0].p;
            if (best > 50) { best = 50; way = unit(b - c); }
            for (int k = 0; k < 6; ++k) {
                const P2 out = unit(mouth(k) - b), ghost = b - out * (2 * kR), in = unit(ghost - c);
                const float cut = dot(in, out);
                if (cut < .25f || (k > 3 && std::fabs(out.x) < .5f)) continue;
                float cost = (1 - cut) * 3 + len(mouth(k) - b) * .8f + len(ghost - c) * .3f;
                if (!clear_way(c, ghost, 0, i) || !clear_way(b, mouth(k), i, 0)) cost += 8;
                if (cost < best) { best = cost; way = in; }
            }
        }
        sight_ = std::atan2(way.x, way.z);
        phase_ = Aim;
        t_ = 0;
    }
    P2 way() const { return {std::sin(line_), std::cos(line_)}; }
    void rack(Play& p) {
        ball_.assign(5, Ball());
        const auto near_ = [&](float a) { return a + (p.unit() - .5f) * .10f; };
        ball_[0].p = {near_(.02f), near_(.52f)}; ball_[0].paint = rgb(240, 234, 214);
        ball_[1].p = {near_(-.25f), near_(-.22f)}; ball_[2].p = {near_(.24f), near_(-.40f)}; ball_[3].p = {near_(-.12f), near_(-.72f)};
        ball_[4].p = {0, -.52f}; ball_[4].paint = rgb(18, 18, 20);
        for (int i = 1; i < 4; ++i) ball_[size_t(i)].paint = rgb(186, 22, 24);
        shots_ = potted_ = 0;
        over_ = foul_ = false;
    }
    void drop(Play& p, Ball& b) {
        if (b.in) return;
        b.in = true; b.sunk = 0;
        b.v = b.v * .4f;
        float at[3];
        world(table_, b.p.x, 0, b.p.z, at);
        p.sound("pool_pot", at, .9f);
        const int i = int(&b - ball_.data());
        if (i == 0) { foul_ = true; return; }
        if (i == 4) { over_ = true; return; }
        ++potted_;
    }
    bool roll(Play& p, float dt) {                          // false: everything lies still
        bool moving = false;
        for (Ball& b : ball_) {
            if (b.sunk >= 0 && b.sunk < 1) { b.sunk = (std::min)(1.f, b.sunk + dt * 5); b.p = b.p + b.v * dt; moving = true; }
            moving |= !b.in && (len(b.v) > .004f || len(b.w) > .004f);
        }
        if (!moving) return false;
        const int steps = 48;
        const float h = dt / steps;
        for (int s = 0; s < steps; ++s) {
            for (Ball& b : ball_) {
                if (b.in) continue;
                const P2 u = b.v - b.w;                     // how it slips on the cloth
                const float slip = len(u);
                if (slip > .02f) { const P2 e = u * (1 / slip); b.v = b.v - e * (1.9f * h); b.w = b.w + e * (4.75f * h); }
                else {
                    const float v = len(b.v);
                    const float now = (std::max)(0.f, v - (.17f + .10f * v) * h);
                    b.v = v > 1e-5f ? b.v * (now / v) : P2();
                    b.w = b.v;
                }
                b.p = b.p + b.v * h;
                for (int k = 0; k < 6; ++k) if (len(b.p - pocket(k)) < (k < 4 ? .056f : .050f)) { drop(p, b); break; }
                if (b.in) continue;
                // Cushions: the nearest point of each; their ends are the jaws.
                for (int k = 0; k < 6; ++k) {
                    P2 q;
                    if (k < 4) {
                        const float sx = k & 1 ? 1.f : -1.f, sz = k & 2 ? 1.f : -1.f;
                        q = {sx * kW, sz * (std::min)(kL - kGap, (std::max)(kGap, b.p.z * sz))};
                    } else q = {(std::min)(kW - kGap, (std::max)(-kW + kGap, b.p.x)), k & 1 ? kL : -kL};
                    P2 n = b.p - q;
                    float d = len(n);
                    if (d > kR) continue;
                    if (k < 4 ? std::fabs(b.p.x) > kW : std::fabs(b.p.z) > kL) { n = n * -1.f; d = -d; }     // already past it
                    n = d != 0 && len(n) > 1e-6f ? unit(n) : k < 4 ? P2{k & 1 ? -1.f : 1.f, 0} : P2{0, k & 1 ? -1.f : 1.f};
                    b.p = q + n * (kR + 1e-5f);
                    const float in = dot(b.v, n);
                    if (in >= 0) continue;
                    b.v = b.v - n * (in * 1.74f);
                    b.w = b.w - n * (dot(b.w, n) * 1.3f);
                    if (-in > .12f && clicked_ <= 0) {
                        float at[3];
                        world(table_, b.p.x, 0, b.p.z, at);
                        p.sound("pool_cushion", at, (std::min)(1.f, -in * .5f));
                        clicked_ = .05f;
                    }
                }
                if (std::fabs(b.p.x) > kW + .08f || std::fabs(b.p.z) > kL + .08f) drop(p, b);
            }
            for (size_t i = 0; i < ball_.size(); ++i) for (size_t j = i + 1; j < ball_.size(); ++j) {
                Ball &a = ball_[i], &b = ball_[j];
                if (a.in || b.in) continue;
                P2 n = b.p - a.p;
                const float d = len(n);
                if (d >= 2 * kR || d < 1e-6f) continue;
                n = n * (1 / d);
                const float over = kR - d * .5f + 1e-5f;
                a.p = a.p - n * over; b.p = b.p + n * over;
                const float in = dot(a.v - b.v, n);
                if (in <= 0) continue;
                const P2 k = n * (in * .975f);
                a.v = a.v - k; b.v = b.v + k;
                if (in > .03f && clicked_ <= 0) {
                    float at[3];
                    world(table_, a.p.x, 0, a.p.z, at);
                    p.sound("pool_click", at, (std::min)(1.f, .15f + in * .45f));
                    clicked_ = .04f;
                }
            }
        }
        return true;
    }
    float first_touch() const {                             // how far the white goes along the line before it meets something
        const P2 d = way(), c = ball_[0].p;
        float far_ = 2.4f;
        for (size_t i = 1; i < ball_.size(); ++i) {
            if (ball_[i].in) continue;
            const P2 e = ball_[i].p - c;
            const float t = dot(e, d), s2 = dot(e, e) - t * t;
            if (t > 0 && s2 < 4 * kR * kR) far_ = (std::min)(far_, t - std::sqrt(4 * kR * kR - s2));
        }
        if (d.x > 1e-4f) far_ = (std::min)(far_, (kW - kR - c.x) / d.x);
        if (d.x < -1e-4f) far_ = (std::min)(far_, (-kW + kR - c.x) / d.x);
        if (d.z > 1e-4f) far_ = (std::min)(far_, (kL - kR - c.z) / d.z);
        if (d.z < -1e-4f) far_ = (std::min)(far_, (-kL + kR - c.z) / d.z);
        return (std::max)(0.f, far_);
    }
public:
    void begin(Play& p) override {
        table_ = p.mark("pool");
        if (!table_.there) return;
        if (ball_.empty() || over_ || shots_ >= 9 || phase_ == Done) {
            rack(p);
            p.sound("coin_in", table_.p, .9f);
            p.sound("pool_rack", table_.p, 1);
        }
        told_ = false;
        up_ = 0;
        wait_ = .5f;
        for (Ball& b : ball_) b.v = b.w = P2();
        sight();
        eye_ = ball_[0].p - P2{std::sin(sight_), std::cos(sight_)} * .8f;
        look_ = ball_[0].p;
        p.say("pool_aim");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        if (!table_.there) return false;
        if (fresh & 15u) { for (Ball& b : ball_) b.v = b.w = P2(); return false; }           // she straightens up; the balls stay
        t_ += dt; wait_ -= dt; clicked_ -= dt;
        up_ = (std::min)(1.f, up_ + dt * 1.4f);
        const P2 s{std::sin(sight_), std::cos(sight_)};
        const bool playing = phase_ == Aim || phase_ == Force || phase_ == Strike;
        const P2 eye = playing ? ball_[0].p - s * .62f : eye_, look = playing ? ball_[0].p + s * .46f : P2{0, -.05f};
        const float k = 1 - std::exp(-dt * 3.2f);
        eye_ = eye_ + (eye - eye_) * k; look_ = look_ + (look - look_) * k;
        switch (phase_) {
        case Aim:
            swing_ = std::sin(t_ * 1.75f) * .15f + std::sin(t_ * .71f + 1) * .03f;
            line_ = sight_ + swing_;
            pull_ = .06f + .01f * std::sin(t_ * 5);
            if (pressed && wait_ <= 0) { phase_ = Force; t_ = 0; wait_ = .12f; if (!told_) p.say("pool_force"); }
            return true;
        case Force:
            pull_ = .05f + .30f * (.5f - .5f * std::cos(t_ * 3.4f));
            if (pressed && wait_ <= 0) { phase_ = Strike; t_ = 0; force_ = .55f + 3.1f * (pull_ - .05f) / .30f; told_ = true; }
            return true;
        case Strike:
            pull_ -= dt * (1.f + force_ * 1.6f);
            if (pull_ > kR) return true;
            ball_[0].v = way() * force_;
            ball_[0].w = P2();
            ++shots_;
            foul_ = false;
            was_ = potted_;
            { float at[3]; world(table_, ball_[0].p.x, 0, ball_[0].p.z, at); p.sound("pool_strike", at, .4f + .16f * force_); }
            phase_ = Run;
            t_ = 0;
            return true;
        case Run:
            if (roll(p, dt) && t_ < 16) return true;
            for (Ball& b : ball_) b.v = b.w = P2();
            if (over_) {
                p.say(potted_ < 3 ? "pool_early" : foul_ ? "pool_both" : "pool_won", std::to_wstring(shots_));
                phase_ = Done; wait_ = 1.8f;
                return true;
            }
            if (foul_) {                                    // the white comes back from below
                Ball& w = ball_[0];
                w.in = false; w.sunk = -1; w.p = {0, .52f};
                for (int i = 0; i < 12 && !clear_way(w.p, w.p + P2{0, .001f}, 0, 0); ++i) w.p.x += (i & 1 ? 1.f : -1.f) * .06f * float(i + 1);
                p.say("pool_white");
            } else if (shots_ < 9) p.say(potted_ > was_ ? (potted_ == 3 ? "pool_black" : "pool_in") : "pool_miss", std::to_wstring(9 - shots_));
            if (shots_ >= 9) { p.say("pool_end"); phase_ = Done; wait_ = 1.8f; return true; }
            sight();
            wait_ = .5f;
            return true;
        case Done: return wait_ > 0;
        }
        return false;
    }
    bool view(float* from, float* look) override {
        if (!table_.there) return false;
        const bool run = phase_ == Run || phase_ == Done;
        high_ += ((run ? .70f : .50f) - high_) * .06f;
        world(table_, eye_.x, high_, eye_.z, from);
        world(table_, look_.x, .02f, look_.z, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!table_.there) return;
        float at[3];
        for (const Ball& b : ball_) {
            if (b.sunk >= 1) continue;
            world(table_, b.p.x, kR - (b.sunk > 0 ? .10f * b.sunk * b.sunk : 0.f), b.p.z, at);
            e.push_back(extra(p, "pool_ball", at, 0, 0, b.paint));
        }
        if (up_ <= 0 || (phase_ != Aim && phase_ != Force && phase_ != Strike)) return;
        const P2 d = way(), tip = ball_[0].p - d * (kR + pull_);
        world(table_, tip.x, kR + .004f, tip.z, at);
        e.push_back(extra(p, "cue", at, table_.yaw + line_ + kPi, -.115f));      // its butt a little higher than its tip
        if (phase_ == Strike) return;
        const float far_ = first_touch();
        for (float t = .10f; t < far_; t += .075f) {
            const P2 q = ball_[0].p + d * t;
            world(table_, q.x, .0015f, q.z, at);
            e.push_back(extra(p, "aim_dot", at));
        }
        const P2 g = ball_[0].p + d * far_;
        world(table_, g.x, .0015f, g.z, at);
        auto o = extra(p, "aim_ring", at);
        e.push_back(o);
    }
private:
    float force_ = 0, high_ = .50f;
    int was_ = 0;
};

// ================================================================================================ the Crossed Keys: the jukebox
struct Record { const char* clip; const wchar_t* title; float seconds; };
constexpr Record kRecords[] = {{"juke_bus", L"Last Bus to the Harbour \u2014 The Ring Road Four", 40.8f}, {"juke_scarf", L"You Left Your Scarf \u2014 Pearl Popple", 42.f},
                               {"juke_lido", L"Twist at the Lido \u2014 Vic Pargeter & the Longboats", 36.3f}, {"juke_round", L"Disco Roundabout \u2014 Third Exit", 36.8f},
                               {"juke_clarinet", L"Ten Past Eleven \u2014 Dora Vane, clarinet", 45.3f}};     // the last one only when somebody has asked for it (the story of the clarinet)
class Jukebox final : public Thing {
    Mark box_, pane_[2][12];
    int next_ = -1, panes_ = -1;
    float wait_ = 0, left_ = 0, beat_ = 0;
    bool loud_ = false, told_ = false;
    void turn(Play& p, float dt) {                          // every step she is in the room
        if (!box_.there) box_ = p.mark("juke");
        beat_ += dt;
        if (wait_ > 0 && (wait_ -= dt) <= 0) { left_ = kRecords[next_].seconds; beat_ = 0; }
        if (wait_ > 0 || left_ <= 0) { loud_ = false; return; }
        left_ -= dt;
        loud_ = true;
        p.music = kRecords[next_].clip;
        p.music_gain = 1;
        memcpy(p.music_p, box_.p, sizeof p.music_p);
        if (left_ <= 0) p.sound("juke_mech", box_.p, .7f);
    }
public:
    void begin(Play& p) override {
        box_ = p.mark("juke");
        const int records = quest_flag("juke_clarinet") ? 5 : 4;
        if (records == 5 && !told_) { told_ = true; next_ = 4; }           // the new one first
        else if (next_ < 0) next_ = int(p.unit() * 3.99f); else next_ = (next_ + 1) % records;
        left_ = 0;
        wait_ = 2.4f;
        p.sound("coin_in", box_.p, .8f);
        p.sound("juke_mech", box_.p, 1);
        p.say("juke_play", kRecords[next_].title);
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override { turn(p, dt); }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        if (panes_ < 0) {
            panes_ = 0;
            for (int i = 0; i < 12; ++i) {
                pane_[0][i] = p.mark("fa" + std::to_string(i)); pane_[1][i] = p.mark("fb" + std::to_string(i));
                if (pane_[0][i].there && pane_[1][i].there) panes_ = i + 1; else break;
            }
        }
        const float day = daylight(p) * .62f;                // ground glass is bright by day
        const int frost = picture("etched_big");
        for (int i = 0; i < panes_ && frost >= 0 && day > .02f; ++i) {
            roomgl::Screen c;
            c.room = p.at; c.picture = frost;
            for (int k = 0; k < 3; ++k) c.o[k] = pane_[0][i].p[k];
            c.u[0] = pane_[1][i].p[0] - c.o[0]; c.u[1] = 0; c.u[2] = pane_[1][i].p[2] - c.o[2];
            c.v[0] = 0; c.v[1] = pane_[1][i].p[1] - c.o[1]; c.v[2] = 0;
            c.glow = day; c.rough = .6f;
            s.push_back(c);
        }
        const int sign = picture("juke_name");
        if (loud_ && sign >= 0 && box_.there) {             // its name beats time
            const float cs = std::cos(box_.yaw), sn = std::sin(box_.yaw), w = .72f;
            float at[3];
            world(box_, -w * .5f, -.78f, .106f, at);
            roomgl::Screen c;
            c.room = p.at; c.picture = sign;
            memcpy(c.o, at, sizeof at);
            c.u[0] = w * cs; c.u[1] = 0; c.u[2] = -w * sn;
            c.v[0] = 0; c.v[1] = .216f; c.v[2] = 0;
            c.glow = .75f + .45f * std::sin(beat_ * 6.6f) * std::exp(-std::fmod(beat_, 1.f));
            s.push_back(c);
        }
    }
};

// ================================================================================================ what the landlord says
class Told final : public Thing {
    std::vector<std::string> lines_;
    size_t k_ = 0;
public:
    explicit Told(std::vector<std::string> l) : lines_(std::move(l)) {}
    void begin(Play& p) override { p.say(lines_[k_++ % lines_.size()]); }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};

// ================================================================================================ Nell's Cafe
struct Tea { int level = -1; bool carried = false; } tea;       // of the mug that is hers, -1 none; both things know it
void radio(Play& p) {
    const Mark r = p.mark("radio");
    if (!r.there) return;
    p.music = "@wireless";
    p.music_gain = .8f;
    memcpy(p.music_p, r.p, sizeof p.music_p);
}
class Order final : public Thing {                          // at the counter: a mug is filled at the urn and set before her
    Mark cup_, urn_;
    float t_ = 9;
    bool poured_ = false;
public:
    Order() { tea = Tea(); }
    void begin(Play& p) override {
        cup_ = p.mark("teacup"); urn_ = p.mark("urn");
        if (tea.level > 0) { p.say("tea_have"); t_ = 9; return; }
        t_ = 0; poured_ = false;
        tea = Tea();
        p.say("tea_order");
        p.sound("cups", urn_.p, .9f);
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        if (t_ >= 9 || !cup_.there) return false;
        const float was = t_;
        t_ += dt;
        if (was < .7f && t_ >= .7f) p.sound("tea_pour", urn_.p, 1);
        if (!poured_ && t_ >= 4.1f) {
            poured_ = true;
            tea.level = 4;
            p.sound("cups", cup_.p, .7f);
            p.say("tea_ready");
        }
        if (t_ >= 5.4f || (fresh & 15u)) {
            if (!poured_) { tea.level = 4; p.say("tea_ready"); }                // paid is paid
            t_ = 9;
            return false;
        }
        return true;
    }
    void idle(Play& p, float) override {
        radio(p);
        if (!cup_.there) cup_ = p.mark("teacup");
        if (tea.level > 0 && !tea.carried && cup_.there && std::hypot(p.lara[0] - cup_.p[0], p.lara[2] - cup_.p[2]) > 1.25f) tea.carried = true;
    }
    bool view(float* from, float* look) override {
        if (t_ >= 9 || !cup_.there) return false;
        const float k = ease((t_ - 3.4f) / .7f);
        from[0] = cup_.p[0]; from[1] = 1.56f; from[2] = cup_.p[2] + .72f;
        for (int i = 0; i < 3; ++i) look[i] = mix(urn_.p[i], cup_.p[i], k);
        look[1] += mix(.10f, .04f, k);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (tea.level > 0 && !tea.carried && cup_.there) e.push_back(extra(p, "nell_mug4", cup_.p, .6f));
        if (t_ < 4.1f && t_ > .5f && urn_.there) {          // under the tap
            const float at[3] = {urn_.p[0], cup_.p[1], urn_.p[2]};
            e.push_back(extra(p, t_ < 1.6f ? "nell_mug0" : t_ < 2.4f ? "nell_mug1" : t_ < 3.1f ? "nell_mug2" : t_ < 3.7f ? "nell_mug3" : "nell_mug4", at, .6f));
        }
    }
};
class Ledge final : public Thing {                          // the stool in the window
    Mark spot_;
    float t_ = 0, lift_ = -1, deep_ = 0;
    int line_ = 0;
    bool read_ = false, sat_ = false;
    void remark(Play& p) {
        static const char* const wet[] = {"tea_rain1", "tea_rain2"};
        static const char* const early[] = {"tea_early1", "tea_early2"};
        static const char* const day[] = {"tea_day1", "tea_day2", "tea_day3", "tea_day4"};
        const int k = line_++;
        if (p.rain > .3f && k < 2) p.say(wet[k]);
        else if (p.hour < 9 && k < 2) p.say(early[k]);
        else p.say(day[(k + p.day) % 4]);
    }
public:
    void begin(Play& p) override {
        spot_ = p.mark("ledge");
        t_ = 0; lift_ = -1; deep_ = 0; line_ = 0; read_ = false; sat_ = true;
        p.sound("room_chair", spot_.p, .7f);
        p.say(tea.level > 0 ? "tea_sit" : tea.level == 0 ? "tea_empty" : "tea_none");
        if (tea.level > 0) tea.carried = true;
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t, float dt) override {
        if (!spot_.there) { sat_ = false; return false; }
        t_ += dt;
        const bool look_in = tea.level == 0 && lift_ < 0 && read_;
        deep_ += ((look_in ? 1.f : 0.f) - deep_) * (1 - std::exp(-dt * 3));
        p.lens = 1 + .5f * deep_;
        if (lift_ >= 0) {
            const float was = lift_;
            lift_ += dt;
            if (was < .75f && lift_ >= .75f) p.sound("tea_sip", spot_.p, .8f);
            if (was < 1.45f && lift_ >= 1.45f) --tea.level;
            if (lift_ >= 2.5f) {
                lift_ = -1;
                p.sound("mug_down", spot_.p, .7f);
                if (tea.level > 0) remark(p); else p.say("tea_leaves");
            }
        } else if (pressed && t_ > .5f) {
            if (tea.level > 0) lift_ = 0;
            else if (tea.level == 0 && !read_) {
                static const char* const fate[] = {"leaf1", "leaf2", "leaf3", "leaf4", "leaf5", "leaf6"};
                read_ = true;
                p.say(fate[int(p.unit() * 5.99f)]);
            }
        }
        return true;
    }
    void idle(Play& p, float) override { radio(p); sat_ = false; lift_ = -1; }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        if (!spot_.there) return false;
        const float s = std::sin(t_ * .5f) * .010f, up = lift_ >= 0 ? ease(lift_ / .7f) * (1 - ease((lift_ - 1.6f) / .7f)) : 0.f;
        from[0] = spot_.p[0] - .10f * deep_; from[1] = 1.33f + s + .13f * deep_; from[2] = spot_.p[2] - .47f + .35f * deep_;
        const float far_[3] = {spot_.p[0] * .5f + std::sin(t_ * .13f) * .7f, 1.25f + s + .5f * up, 6.f}, cup[3] = {spot_.p[0] - .10f, spot_.p[1] + .02f, spot_.p[2] - .02f};
        for (int i = 0; i < 3; ++i) look[i] = mix(far_[i], cup[i], deep_);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (tea.level < 0 || !tea.carried || !spot_.there) return;
        if (!sat_ && lift_ < 0 && tea.level > 0 && !line_) return;                 // still in her hand
        static const char* const mug[] = {"nell_mug0", "nell_mug1", "nell_mug2", "nell_mug3", "nell_mug4"};
        const float up = lift_ >= 0 ? ease(lift_ / .75f) * (1 - ease((lift_ - 1.6f) / .75f)) : 0.f, tip = lift_ >= 0 ? ease((lift_ - .6f) / .4f) * (1 - ease((lift_ - 1.5f) / .4f)) : 0.f;
        const float at[3] = {mix(spot_.p[0] - .10f, spot_.p[0] - .012f, up), mix(spot_.p[1], 1.195f, up), mix(spot_.p[2], spot_.p[2] - .27f, up)};
        e.push_back(extra(p, mug[(std::min)(4, tea.level)], at, kPi - .5f * (1 - up), .85f * tip * (1.2f - .16f * float(tea.level))));
    }
};

// ================================================================================================ the Golden Fry
class Chips final : public Thing {                          // a small bag, wrapped before her eyes
    enum Phase { Rest, Paper, Scoop, Ask, Salt, Vinegar, Fold, Push, Mine };
    Mark wrap_, heap_, salt_, mine_, tank_;
    Phase phase_ = Rest;
    float t_ = 0, bite_ = -1, swim_ = 0, near_ = 0, lens_ = 1;
    int left_ = 0;
    bool open_ = false, both_ = false, known_ = false;
    void find(Play& p) {
        if (known_) return;
        known_ = true;
        wrap_ = p.mark("wrap"); heap_ = p.mark("scuttle"); salt_ = p.mark("salt"); mine_ = p.mark("mine"); tank_ = p.mark("tank");
    }
    void hum(Play& p) {
        if (!heap_.there) return;
        p.music = "fry_sizzle";
        p.music_gain = .9f;
        memcpy(p.music_p, heap_.p, sizeof p.music_p);
    }
    void go(Phase q) { phase_ = q; t_ = 0; }
public:
    void begin(Play& p) override {
        find(p);
        open_ = both_ = false; bite_ = -1; left_ = 0; near_ = 0; lens_ = 1;
        go(Paper);
        p.say("chips_order");
        p.sound("paper_bag", wrap_.p, .8f);
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        hum(p);
        swim_ += dt;
        if (!wrap_.there || !heap_.there || !mine_.there) { phase_ = Rest; return false; }
        if (fresh & 15u) { phase_ = Rest; return false; }
        const float was = t_;
        t_ += dt;
        near_ += ((phase_ == Mine ? 1.f : 0.f) - near_) * (1 - std::exp(-dt * 3));
        lens_ += ((phase_ >= Ask && phase_ <= Fold ? 1.45f : phase_ == Mine ? 1.15f : 1.f) - lens_) * (1 - std::exp(-dt * 2.5f));
        p.lens = lens_;
        switch (phase_) {
        case Paper: if (t_ > 1.1f) { go(Scoop); p.sound("chips_scoop", heap_.p, 1); } return true;
        case Scoop:
            if (t_ > 2.3f) { go(Ask); p.say("chips_salt"); }
            return true;
        case Ask:
            if (pressed) { both_ = true; go(Salt); p.sound("salt_shake", wrap_.p, 1); p.say("chips_yes"); }
            else if (t_ > 5) { go(Fold); p.say("chips_no"); p.sound("paper_bag", wrap_.p, 1); }
            return true;
        case Salt: if (t_ > 1.5f) { go(Vinegar); p.sound("vinegar_shake", wrap_.p, 1); } return true;
        case Vinegar: if (t_ > 1.6f) { go(Fold); p.sound("paper_bag", wrap_.p, 1); } return true;
        case Fold:
            if (was < .8f && t_ >= .8f) p.sound("paper_bag", wrap_.p, .8f);
            if (t_ > 1.5f) go(Push);
            return true;
        case Push:
            if (was < .1f && t_ >= .1f) p.sound("till", heap_.p, .7f);
            if (t_ > 1.f) { go(Mine); p.say("chips_yours"); }
            return true;
        case Mine:
            if (bite_ >= 0) {
                const float b = bite_;
                bite_ += dt;
                if (b < .85f && bite_ >= .85f) p.sound("chip_crunch", mine_.p, .9f);
                if (bite_ < 1.25f) return true;
                bite_ = -1;
                if (--left_ <= 0) { p.say(both_ ? "chips_gone" : "chips_gone_dry"); t_ = 0; return true; }
                static const char* const say[] = {nullptr, "chips_2", nullptr, "chips_4", "chips_5", nullptr};
                if (left_ < 6 && say[left_]) p.say(both_ || left_ != 5 ? say[left_] : "chips_5_dry");
                return true;
            }
            if (open_ && left_ <= 0) { if (t_ < 2.2f) return true; phase_ = Rest; return false; }
            if (!pressed) return true;
            if (!open_) { open_ = true; left_ = 6; p.sound("paper_bag", mine_.p, 1); p.say("chips_open"); return true; }
            bite_ = 0;
            return true;
        default: return false;
        }
    }
    void idle(Play& p, float dt) override { find(p); hum(p); swim_ += dt; phase_ = Rest; }
    bool view(float* from, float* look) override {
        if (phase_ == Rest || !wrap_.there) return false;
        world(wrap_, 0, mix(.50f, .46f, near_), mix(.66f, .50f, near_), from);
        const float a = phase_ == Scoop ? ease(t_ / .4f) * (1 - ease((t_ - .9f) / .7f)) * .55f : 0.f;
        for (int i = 0; i < 3; ++i) look[i] = mix(mix(wrap_.p[i], heap_.p[i], a), mine_.p[i], near_);
        look[1] += .05f;
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!wrap_.there) return;
        float at[3];
        const float yaw = wrap_.yaw;
        const auto put = [&](const char* m, const float* q, float turn = 0, float tilt = 0) { e.push_back(extra(p, m, q, yaw + turn, tilt)); };
        // Salt and vinegar stand by until they are wanted.
        const auto pour = [&](const char* m, float x, bool now, float over) {
            float rest[3], up[3];
            world(salt_, x, 0, 0, rest);
            const float k = now ? ease(t_ / .35f) * (1 - ease((t_ - over + .35f) / .35f)) : 0.f;
            world(wrap_, .03f + .035f * std::sin(t_ * 5.f), .23f + .018f * std::fabs(std::sin(t_ * 16.f)), -.03f, up);
            for (int i = 0; i < 3; ++i) at[i] = mix(rest[i], up[i], k);
            put(m, at, 0, 2.35f * k);
        };
        if (salt_.there) { pour("salt_big", 0, phase_ == Salt, 1.5f); pour("vinegar", .09f, phase_ == Vinegar, 1.6f); }
        if (phase_ == Paper && t_ > .35f) { world(wrap_, 0, .12f * (1 - ease((t_ - .35f) / .4f)), 0, at); put("chip_paper", at, .15f); }
        if (phase_ == Scoop) {
            put(t_ < 1.75f ? "chip_paper" : "chips_3", wrap_.p, .15f);
            const float k = ease((t_ - .25f) / 1.15f), over = ease((t_ - 1.4f) / .3f), off = ease((t_ - 1.85f) / .4f);
            float up[3];
            world(wrap_, -.02f, .17f, -.02f, up);
            for (int i = 0; i < 3; ++i) at[i] = mix(heap_.p[i], up[i], k);
            at[1] += .22f * std::sin(k * kPi) + .25f * off;
            if (t_ < 2.2f) put("scoop", at, kPi * .9f, -.35f * std::sin((std::min)(1.f, t_ / .3f) * kPi) + 1.1f * over);
        }
        if (phase_ == Ask || phase_ == Salt || phase_ == Vinegar) put("chips_3", wrap_.p, .15f);
        if (phase_ == Fold) put(t_ < .8f ? "chip_half" : "chip_parcel", wrap_.p, t_ < .8f ? 0.f : -.5f * (1 - ease((t_ - .8f) / .5f)));
        if (phase_ == Push) {
            const float k = ease(t_ / .7f);
            for (int i = 0; i < 3; ++i) at[i] = mix(wrap_.p[i], mine_.p[i], k);
            put("chip_parcel", at, .12f * k);
        }
        if (phase_ == Mine) {
            const int n = left_ - (bite_ > .25f ? 1 : 0);
            put(!open_ ? "chip_parcel" : n >= 5 ? "chips_3" : n >= 3 ? "chips_2" : n == 2 ? "chips_1" : n == 1 ? "chips_0" : "chip_paper", mine_.p, .12f);
            if (bite_ >= .1f && bite_ < .95f) {             // up on its fork
                float mouth[3];
                world(mine_, 0, .30f, .22f, mouth);
                const float k = ease((bite_ - .1f) / .75f);
                for (int i = 0; i < 3; ++i) at[i] = mix(mine_.p[i] + (i == 1 ? .06f : 0.f), mouth[i], k);
                put("chip_fork", at, kPi, -.5f + .2f * k);
            }
        }
        if (tank_.there) for (int i = 0; i < 5; ++i) {      // the fish have seen it all
            const float w = .11f + .03f * float(i % 3), a = swim_ * w * 2 + float(i) * 1.9f, x = .34f * std::sin(a), z = .09f * std::cos(a * 1.7f + float(i)), y = .20f + .045f * float(i % 4) + .02f * std::sin(a * 2.3f);
            world(tank_, x, y, z, at);
            const uint32_t paint[] = {rgb(230, 110, 30), rgb(236, 140, 40), rgb(222, 200, 180), rgb(230, 90, 26), rgb(60, 60, 66)};
            auto f = extra(p, "fish_gold", at, tank_.yaw + (std::cos(a) > 0 ? 0.f : kPi) + .3f * std::sin(a * 1.7f + float(i)), 0, paint[i]);
            f.scale = 1 + .25f * float(i % 2);
            e.push_back(f);
        }
    }
};

const Registered kPool("pool", [](const std::string&, const float*) -> std::unique_ptr<Thing> { return std::make_unique<Pool>(); });
const Registered kJuke("jukebox", [](const std::string&, const float*) -> std::unique_ptr<Thing> { return std::make_unique<Jukebox>(); });
const Registered kKeys("keysbar", [](const std::string&, const float*) -> std::unique_ptr<Thing> { return std::make_unique<Told>(std::vector<std::string>{"keys_1", "keys_2", "keys_3", "keys_4", "keys_5"}); });
const Registered kChips("chips", [](const std::string&, const float*) -> std::unique_ptr<Thing> { return std::make_unique<Chips>(); });
const Registered kTea("tea", [](const std::string&, const float*) -> std::unique_ptr<Thing> { return std::make_unique<Order>(); });
const Registered kLedge("nellseat", [](const std::string&, const float*) -> std::unique_ptr<Thing> { return std::make_unique<Ledge>(); });
}
} } }
