// The counters of the great hall under Station Square: flowers, tea, papers, lost property, left luggage, a row of telephones, and the green
// door at the end of High Street's platform. Each has a few things to say, in turn, never the same twice running. Words: rooms_words_deep.txt.
#include "city_rooms_play.h"
#include <cmath>

namespace trmod { namespace city { namespace play {
namespace {
struct Counter { const char* use; int lines; const char* sound; const char* after; float wait; bool closes; };      // after: heard when the line is said; closes: nobody there at night
constexpr Counter kCounters[] = {
    {"kd_flowers", 5, "paper_bag", nullptr, .7f, true},
    {"kd_tea", 5, "coin_in", "cups", 1.5f, true},
    {"kd_news", 5, "coin_in", "paper_bag", .8f, true},
    {"kd_lost", 6, "d_drawer", nullptr, 1.2f, true},
    {"kd_luggage", 4, "room_latch", nullptr, .9f, true},
    {"kd_phone", 5, "coin_in", "phone_desk", 1.6f, false},
    {"kd_door", 3, "room_latch", nullptr, .5f, false},
};
class Served final : public Thing {
    const Counter& c_;
    float at_[3];
    int next_ = -1;
    float t_ = 0;
public:
    Served(const Counter& c, const float* p) : c_(c), at_{p[0], p[1], p[2]} {}
    void begin(Play& p) override {
        t_ = 0;
        if (c_.closes && (p.hour >= 21 || p.hour < 6)) { p.say("kd_counter_shut"); t_ = c_.wait; return; }
        next_ = next_ < 0 ? int(p.unit() * float(c_.lines)) % c_.lines : (next_ + 1) % c_.lines;
        p.sound(c_.sound, at_, .8f);
    }
    bool step(Play& p, bool, uint32_t, uint32_t, float dt) override {
        const float was = t_;
        t_ += dt;
        if (was >= c_.wait) return false;
        if (t_ < c_.wait) return true;
        if (c_.after) p.sound(c_.after, at_, .8f);
        p.say(std::string(c_.use) + "_" + std::to_string(next_));
        return false;
    }
};
std::unique_ptr<Thing> make_kd(const std::string& what, const float* p) {
    for (const Counter& c : kCounters) if (what == c.use) return std::make_unique<Served>(c, p);
    return nullptr;
}
const Registered kDeep("kd_", make_kd);
}
} } }
