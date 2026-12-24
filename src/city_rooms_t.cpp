// Things Lara can do in the council tower and under the railway (places_tower.py, places_arch.py). See city_rooms_play.h.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "city_rooms_play.h"
#include "common.h"
#include "game_tr1.h"

namespace trmod { namespace city { namespace play {
namespace {
// ------------------------------------------------------------------------------------------------ the telescope of Kestrel House
class Scope final : public Thing {
    Mark at_;
    float yaw_ = -.35f, pitch_ = -.04f, in_ = 0, t_ = 0, near_ = 14, left_ = 0, click_ = 0;
    bool on_ = false;
    int seen_ = 0;
public:
    void begin(Play& p) override {
        at_ = p.mark("scope");
        on_ = true; in_ = 0; left_ = 1.2f;
        p.sound("scope_brass", at_.p, .8f);
        p.say("scope_how");
    }
    bool step(Play& p, bool pressed, uint32_t keys, uint32_t, float dt) override {
        t_ += dt; left_ -= dt;
        in_ = (std::min)(1.f, in_ + dt * 1.6f);
        const float s = dt * 4.2f / near_;                  // the closer it draws, the slower it goes
        const float x = float((keys & 8u) != 0) - float((keys & 4u) != 0), y = float((keys & 1u) != 0) - float((keys & 2u) != 0);
        yaw_ = (std::min)(1.05f, (std::max)(-1.05f, yaw_ - x * s));
        pitch_ = (std::min)(.30f, (std::max)(-.34f, pitch_ + y * s * .7f));
        if (x != 0 || y != 0) { if ((click_ -= dt) < 0) { click_ = .55f; p.sound("scope_turn", at_.p, .5f); } }
        const float k = in_ * in_ * (3 - 2 * in_);
        p.lens = 1 + (near_ - 1) * k;
        if (left_ < -9 && seen_ < 3) { static const char* const say[] = {"scope_1", "scope_2", "scope_3"}; p.say(say[seen_++]); left_ = 4; }
        if (pressed && left_ < 0) { on_ = false; return false; }
        return true;
    }
    void idle(Play& p, float dt) override {
        if (!at_.there) at_ = p.mark("scope");
        on_ = false; t_ += dt;
    }
    bool view(float* from, float* look) override {
        if (!at_.there) return false;
        const float b = .0010f * std::sin(t_ * 1.1f), c = .0008f * std::sin(t_ * 1.7f + 1);      // the tower sways, she breathes
        const float x = std::sin(yaw_ + b) * std::cos(pitch_ + c), y = std::sin(pitch_ + c), z = std::cos(yaw_ + b) * std::cos(pitch_ + c);
        const float out = .42f + 1.1f * (std::min)(1.f, in_ * 1.6f);             // through the window with the front lens, past the balcony's edge
        from[0] = at_.p[0] + x * out; from[1] = at_.p[1] + y * out + .02f; from[2] = at_.p[2] + z * out;
        look[0] = from[0] + x * 5; look[1] = from[1] + y * 5; look[2] = from[2] + z * 5;
        return true;
    }
    bool page(std::vector<uint32_t>& px, int& w, int& h, uint64_t& of) override {           // what a brass tube leaves of the world
        w = 1280; h = 720; of = 0x5C09Eull;
        if (px.size() == size_t(w) * h && px[0] == 0xFF020202u) return true;
        px.assign(size_t(w) * h, 0xFF020202u);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const float d = std::hypot(x - w * .5f, y - h * .5f) / (h * .47f);
                const float a = (std::min)(1.f, (std::max)(0.f, (d - .965f) / .03f)), rim = .55f * (std::max)(0.f, d - .6f) / .4f;
                const float all = (std::max)(a, (std::min)(.55f, rim * rim * 1.4f));
                px[size_t(y) * w + x] = uint32_t(all * 255) << 24 | 0x020202u;
            }
        px[0] = 0xFF020202u;
        return true;
    }
    bool whole() const override { return true; }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        const int m = model("telescope_tube");
        if (m < 0 || !at_.there || (on_ && in_ > .2f)) return;
        roomgl::Extra q;
        q.room = p.at; q.model = m;
        memcpy(q.p, at_.p, sizeof q.p);
        const float a = -pitch_ * .5f, b = yaw_ * .5f;       // tilt, then turn
        q.q[0] = std::sin(a) * std::cos(b); q.q[1] = std::cos(a) * std::sin(b); q.q[2] = -std::sin(a) * std::sin(b); q.q[3] = std::cos(a) * std::cos(b);
        e.push_back(q);
    }
};

// ------------------------------------------------------------------------------------------------ what people say when asked
class Told final : public Thing {
    std::string key_;
    int n_, k_ = 0;
public:
    Told(std::string key, int n) : key_(std::move(key)), n_(n) {}
    void begin(Play& p) override { p.say(key_ + "_" + std::to_string(1 + k_)); k_ = (k_ + 1) % n_; }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};

// ------------------------------------------------------------------------------------------------ a piano without its front
// The tune is the town's own. She has the keys, the time is hers: every press is the next note, held as long as she likes.
struct Note { int8_t key[3]; };                             // half tones over the c below the middle, -1 none
const Note kTune[] = {{{12, 0, -1}}, {{16, -1, -1}}, {{19, 7, -1}}, {{21, -1, -1}}, {{19, 4, -1}}, {{16, -1, -1}}, {{14, 7, -1}}, {{16, -1, -1}},
                      {{17, 5, -1}}, {{21, -1, -1}}, {{24, 9, -1}}, {{23, -1, -1}}, {{21, 5, -1}}, {{19, -1, -1}}, {{19, 7, 11}},
                      {{21, 5, -1}}, {{17, -1, -1}}, {{16, 7, -1}}, {{12, -1, -1}}, {{14, 7, -1}}, {{16, -1, -1}}, {{12, 0, 7}}};
constexpr int kNotes = int(sizeof kTune / sizeof kTune[0]);
class Piano final : public Thing {
    Mark keys_;
    float down_[88] = {}, t_ = 0, since_ = 0;
    int k_ = 0;
    bool on_ = false;
public:
    void begin(Play& p) override { keys_ = p.mark("keys"); k_ = 0; t_ = since_ = 0; on_ = true; p.sound("room_chair", keys_.p, .7f); p.say("piano_how"); }
    bool step(Play& p, bool pressed, uint32_t, uint32_t, float dt) override {
        t_ += dt; since_ += dt;
        for (float& d : down_) d = (std::max)(0.f, d - dt * 3.f);
        if (k_ >= kNotes) {
            if (since_ < 2.6f) return true;
            p.say("piano_end");
            on_ = false;
            return false;
        }
        if (since_ > 25) { on_ = false; return false; }
        if (!pressed || t_ < .35f) return true;
        for (int8_t n : kTune[k_].key) {
            if (n < 0) continue;
            char name[16];
            sprintf_s(name, "piano_%02d", int(n));
            const float at[3] = {keys_.p[0] + (n - 12) * .0137f, keys_.p[1], keys_.p[2]};
            p.sound(name, at, n < 12 ? .75f : 1.f);
            down_[(std::min)(87, 27 + int(n))] = 1;
        }
        ++k_; since_ = 0;
        return true;
    }
    void idle(Play& p, float dt) override { if (!keys_.there) keys_ = p.mark("keys"); on_ = false; for (float& d : down_) d = (std::max)(0.f, d - dt * 3.f); }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        if (!keys_.there) return false;
        const float c = std::cos(keys_.yaw), s = std::sin(keys_.yaw), sway = .02f * std::sin(t_ * .8f);
        const auto put = [&](float x, float y, float z, float* o) { o[0] = keys_.p[0] + x * c + z * s; o[1] = keys_.p[1] + y; o[2] = keys_.p[2] - x * s + z * c; };
        put(sway, .46f, .52f, from);
        put(sway * .4f, .10f, -.12f, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {      // the hammers go
        const int m = model("hammer_up");
        if (m < 0 || !keys_.there || p.name != "arch_pianos") return;       // only an upright shows them
        const float c = std::cos(keys_.yaw), s = std::sin(keys_.yaw);
        for (int i = 20; i < 60; ++i) {
            if (down_[i] <= 0) continue;
            const float x = (i - 39) * .0137f, k = down_[i] > .8f ? (1 - down_[i]) * 5 : down_[i] / .8f, a = -.55f * k * .5f, b = keys_.yaw * .5f;
            roomgl::Extra q;
            q.room = p.at; q.model = m;
            q.p[0] = keys_.p[0] + x * c - .20f * s; q.p[1] = keys_.p[1] + .16f; q.p[2] = keys_.p[2] - x * s - .20f * c;
            q.q[0] = std::sin(a) * std::cos(b); q.q[1] = std::cos(a) * std::sin(b); q.q[2] = -std::sin(a) * std::sin(b); q.q[3] = std::cos(a) * std::cos(b);
            e.push_back(q);
        }
    }
};

// A train goes over, and every string in the arch answers.
class Strings final : public Thing {
    float last_ = 0, p_[3];
    int heard_ = 0;
public:
    explicit Strings(const float* p) { memcpy(p_, p, 12); }
    void begin(Play& p) override { p.say("strings_ask"); }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float) override {
        if (cfg_testing() && last_ < .15f && p.train >= .15f) log("rooms: a train goes over the arch");
        if (last_ < .35f && p.train >= .35f) { p.sound("strings_hum", p_, 1); if (heard_++ % 3 == 0) p.say("strings_1"); }
        if (last_ < .15f && p.train >= .15f) p.sound("arch_train", p_, 1);
        last_ = p.train;
    }
};

std::unique_ptr<Thing> tower(const std::string& what, const float* p) {
    if (what == "scope") return std::make_unique<Scope>();
    if (what == "stan") return std::make_unique<Told>("stan", 4);
    if (what == "eastwick") return std::make_unique<Told>("eastwick", 4);
    if (what == "piano") return std::make_unique<Piano>();
    if (what == "strings") return std::make_unique<Strings>(p);
    return nullptr;
}
const Registered a_("scope", tower), b_("stan", tower), c_("eastwick", tower), d_("piano", tower), e_("strings", tower);
}
} } }
