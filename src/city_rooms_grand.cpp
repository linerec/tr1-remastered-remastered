// The Grand Hotel: the bell, the register, the lift that has been between two floors since Easter, a clock two minutes slow,
// and afternoon tea with four small cakes nobody has ever managed (laras_home/city/places_grand.py makes the room).
#include "city_rooms_play.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { namespace city { namespace play {
namespace {
constexpr float kPi = 3.14159265f;
float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
void world(const Mark& m, float x, float y, float z, float* out) {      // from the frame a mark stands in to the room's
    const float c = std::cos(m.yaw), s = std::sin(m.yaw);
    out[0] = m.p[0] + x * c + z * s; out[1] = m.p[1] + y; out[2] = m.p[2] + z * c - x * s;
}
// roll: about the axis that looks at one, against the clock; then turned.
void add(std::vector<roomgl::Extra>& out, int room, const char* name, const float* at, float yaw = 0, float roll = 0, float tilt = 0) {
    roomgl::Extra e;
    e.room = room; e.model = model(name);
    if (e.model < 0) return;
    memcpy(e.p, at, sizeof e.p);
    const float b = yaw * .5f, a = (roll != 0 ? roll : tilt) * .5f, sb = std::sin(b), cb = std::cos(b), sa = std::sin(a), ca = std::cos(a);
    if (roll != 0) { e.q[0] = sb * sa; e.q[1] = sb * ca; e.q[2] = cb * sa; e.q[3] = cb * ca; }
    else { e.q[0] = sa * cb; e.q[1] = ca * sb; e.q[2] = -sa * sb; e.q[3] = ca * cb; }
    out.push_back(e);
}

// ------------------------------------------------------------------------------------------ what moves without her
float g_lift = 99;                                  // seconds since somebody pressed the button
void dress(int room, float hour, int, float seconds, std::vector<roomgl::Extra>& out) {
    static float last = -1;
    const float dt = last < 0 || seconds < last ? 0.f : (std::min)(.2f, seconds - last);
    last = seconds;
    g_lift = (std::min)(99.f, g_lift + dt);
    const Mark arrow = mark_of("grand_hotel", "gr_arrow"), clock = mark_of("grand_hotel", "gr_clock"), pend = mark_of("grand_hotel", "gr_pend");
    if (arrow.there) {                              // up to three, a moment's hope, and back
        const float floor_ = 2.5f + .5f * ease((g_lift - .8f) / 2.4f) * (1 - ease((g_lift - 4.4f) / 3.f)) + .03f * std::sin(seconds * 2.3f) * std::sin(seconds * .7f);
        add(out, room, "gr_arrow", arrow.p, arrow.yaw, -(floor_ - 3) * kPi / 7);
    }
    if (clock.there) {
        const float h = std::fmod(hour - 2.f / 60 + 24.f, 12.f), min = (h - std::floor(h)) * 60;
        add(out, room, "gr_hand_h", clock.p, clock.yaw, -(h / 12 * 2 * kPi + 1e-4f));
        add(out, room, "gr_hand_m", clock.p, clock.yaw, -(min / 60 * 2 * kPi + 1e-4f));
    }
    if (pend.there) add(out, room, "gr_pendulum", pend.p, pend.yaw, .055f * std::sin(seconds * kPi) + 1e-4f);
}
const Dressed kDress("grand_hotel", dress);

// ------------------------------------------------------------------------------------------ a word; something to look at
class Told : public Thing {
protected:
    std::vector<std::string> lines_;
    const char* sound_;
    float p_[3];
    size_t k_ = 0;
public:
    Told(std::vector<std::string> l, const char* sound, const float* p) : lines_(std::move(l)), sound_(sound) { memcpy(p_, p, 12); }
    void begin(Play& p) override { p.say(lines_[(k_++ + size_t(p.day)) % lines_.size()]); if (sound_) p.sound(sound_, p_, .7f); }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};
class Lift final : public Told {
public:
    using Told::Told;
    void begin(Play& p) override { Told::begin(p); if (g_lift > 8) { g_lift = 0; p.sound("lift_run", p_, .35f); } }
};
class Clock final : public Told {
    float beat_ = 0;
public:
    using Told::Told;
    void idle(Play& p, float dt) override { if ((beat_ += dt) >= 1) { beat_ = std::fmod(beat_, 1.f); p.sound("d_tick", p_, .35f); } }
};
class See final : public Told {                     // her eyes go there until a key says otherwise; E for the next line
    const char* mark_;
    float off_, up_, t_ = 0;
    bool on_ = false;
    Mark m_;
public:
    See(std::vector<std::string> l, const char* mark, float off, float up, const char* sound, const float* p) : Told(std::move(l), sound, p), mark_(mark), off_(off), up_(up) {}
    void begin(Play& p) override { m_ = p.mark(mark_); on_ = m_.there; t_ = 0; Told::begin(p); }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (t_ > .5f && (fresh & 15u)) on_ = false;
        else if (t_ > .8f && pressed) { if (k_ % lines_.size() == 0) on_ = false; else Told::begin(p); }
        return on_;
    }
    void idle(Play&, float) override { on_ = false; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        const float k = ease(t_ / 1.4f);
        world(m_, .08f * (1 - k), up_ * mix(1.3f, 1.f, k), off_ * mix(1.5f, 1.f, k), from);
        world(m_, 0, 0, 0, look);
        return true;
    }
};

// ------------------------------------------------------------------------------------------ one is enough
class Bell final : public Thing {
    float p_[3], since_ = 99;
    int rung_ = 0;
public:
    explicit Bell(const float* p) { memcpy(p_, p, 12); }
    void begin(Play& p) override {
        rung_ = since_ < 12 ? rung_ + 1 : 1;
        since_ = 0;
        p.sound("gr_bell", p_, .8f);
        p.say(rung_ == 1 ? "gr_bell_1" : rung_ == 2 ? "gr_bell_2" : "gr_bell_3");
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play&, float dt) override { since_ += dt; }
};

// ------------------------------------------------------------------------------------------ afternoon tea
struct { float brought = -1; int sips = 0, bites = 0; } tea;            // brought: seconds since she asked; -1 not
constexpr float kBrought = 6;
constexpr int kSips = 4, kBites = 6;
bool laid() { return tea.brought >= kBrought; }

class Ask final : public Thing {                    // the waiter brings it to the table by the ferns
public:
    Ask() { tea.brought = -1; }
    void begin(Play& p) override {
        if (tea.brought >= 0) { p.say("gr_tea_again"); return; }
        tea.brought = 0; tea.sips = kSips; tea.bites = kBites;
        p.say("gr_tea");
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override {
        if (tea.brought < 0 || laid()) return;
        tea.brought += dt;
        if (!laid()) return;
        const Mark m = p.mark("gr_mine");
        p.sound("cups", m.p, .8f);
        p.say("gr_tea_there");
    }
};

class Table final : public Thing {
    Mark m_;
    float t_ = 0, act_ = -1;
    bool on_ = false, bite_ = false;
    int said_ = 0;
    void remark(Play& p) {
        static const char* const sip[] = {"gr_sip_1", "gr_sip_2", "gr_sip_3", "gr_sip_4"};
        static const char* const bite[] = {"gr_bite_1", "gr_bite_2", "gr_bite_3", "gr_bite_4", "gr_bite_5", "gr_bite_6"};
        if (bite_) p.say(bite[(std::min)(kBites - 1, kBites - 1 - tea.bites)]);
        else p.say(sip[(std::min)(kSips - 1, kSips - 1 - tea.sips)]);
    }
public:
    void begin(Play& p) override {
        m_ = p.mark("gr_mine");
        on_ = m_.there; t_ = 0; act_ = -1; said_ = 0;
        p.sound("room_chair", m_.p, .5f);
        p.say(laid() && (tea.sips > 0 || tea.bites > 0) ? "gr_sit" : "gr_sit_none");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t, float dt) override {
        if (!on_) return false;
        t_ += dt;
        if (act_ >= 0) {
            const float was = act_;
            act_ += dt;
            if (!bite_ && was < .8f && act_ >= .8f) p.sound("tea_sip", m_.p, .8f);
            if (was < 1.5f && act_ >= 1.5f) { --(bite_ ? tea.bites : tea.sips); remark(p); }
            if (act_ >= 2.6f) {
                act_ = -1;
                if (!bite_) p.sound("mug_down", m_.p, .3f);
                if (tea.sips <= 0 && tea.bites <= 0) { p.say("gr_done"); p.sound("plates", m_.p, .6f); tea.brought = -1; }
            }
        } else if (pressed && t_ > .5f && laid()) {
            bite_ = tea.bites > 0 && (tea.sips <= 0 || tea.bites * kSips >= tea.sips * kBites);      // turn and turn about
            act_ = 0;
        }
        return true;
    }
    void idle(Play&, float) override { on_ = false; act_ = -1; }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        const float sway = std::sin(t_ * .5f) * .010f, down = act_ >= 0 && bite_ ? ease(act_ / .5f) * (1 - ease((act_ - 1.1f) / .6f)) : 0.f;
        float far_[3], near_[3];
        world(m_, .27f, .43f + sway, .74f, from);
        world(m_, -.5f + .5f * std::sin(t_ * .13f), .10f, -2.6f, far_);
        world(m_, 0, .05f, 0, near_);
        for (int i = 0; i < 3; ++i) look[i] = mix(far_[i], near_[i], .30f + .60f * down);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!laid()) return;
        if (!m_.there) m_ = p.mark("gr_mine");
        if (!m_.there) return;
        float c[3];
        world(m_, -.06f, 0, -.05f, c); add(e, p.at, "gr_stand", c, m_.yaw + .3f);
        world(m_, .20f, 0, -.18f, c); add(e, p.at, "gr_pot", c, m_.yaw + 2.6f);
        const float up = act_ >= 0 && !bite_ ? ease(act_ / .75f) * (1 - ease((act_ - 1.6f) / .75f)) : 0.f;
        world(m_, mix(.17f, .25f, up), .30f * up, mix(.17f, .56f, up), c);
        add(e, p.at, "gr_cup", c, m_.yaw - .6f, 0, -.5f * ease((up - .7f) / .3f));
    }
};

std::unique_ptr<Thing> make_gr(const std::string& what, const float* p) {
    using L = std::vector<std::string>;
    const auto is = [&](const char* s) { return what == s; };
    if (is("gr_bell")) return std::make_unique<Bell>(p);
    if (is("gr_book")) return std::make_unique<See>(L{"gr_book_1", "gr_book_2", "gr_book_3", "gr_book_4"}, "gr_book", .30f, .42f, "page_turn", p);
    if (is("gr_founder")) return std::make_unique<See>(L{"gr_founder_1", "gr_founder_2"}, "gr_founder", 1.55f, -.35f, nullptr, p);
    if (is("gr_events")) return std::make_unique<See>(L{"gr_events_1", "gr_events_2"}, "gr_events", .95f, .10f, nullptr, p);
    if (is("gr_lift")) return std::make_unique<Lift>(L{"gr_lift_1", "gr_lift_2"}, nullptr, p);
    if (is("gr_rope")) return std::make_unique<Told>(L{"gr_rope_1", "gr_rope_2"}, nullptr, p);
    if (is("gr_clock")) return std::make_unique<Clock>(L{"gr_clock_1", "gr_clock_2"}, nullptr, p);
    if (is("gr_papers")) return std::make_unique<Told>(L{"gr_paper_1", "gr_paper_2"}, "paper_big", p);
    if (is("gr_sit")) return std::make_unique<Table>();
    if (is("h_gr_tea")) return std::make_unique<Ask>();
    if (is("h_gr_room")) return std::make_unique<Told>(L{"gr_room_1", "gr_room_2", "gr_room_3"}, nullptr, p);
    return nullptr;
}
const Registered kGrand("gr_", make_gr), kHand("h_gr_", make_gr);
}
} } }
