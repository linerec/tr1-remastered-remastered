// The Toll House Museum on the old bridge as a room: what people wanted kept comes home to its hook or shelf as Lara finds it,
// the Tuesday she brought lies where the paper was, the day-book has today's weather. The curator's talk and all that is said
// of the things are the year's own (year_play.cpp, museum_ask). laras_home/city/places_toll.py leaves the marks, things_toll.py
// the models. See city_rooms_play.h.
#include "city_rooms_play.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "common.h"
#include "year.h"
#include "year_paint.h"
#include "year_play.h"

namespace trmod { namespace city { namespace play {
namespace {
constexpr uint32_t WALK = 15;
constexpr int kThings = 15, kTuesdays = 8;
float smooth(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
// A place in a mark's own frame: x along, y up, z out of it.
void at_mark(const Mark& m, float x, float y, float z, float* out) {
    const float c = std::cos(m.yaw), s = std::sin(m.yaw);
    out[0] = m.p[0] + x * c + z * s; out[1] = m.p[1] + y; out[2] = m.p[2] - x * s + z * c;
}

// ================================================================================================ what lies and hangs there
class Things final : public Thing {
    Mark tag_[kThings], up_, tuesday_, moon_, book_;
    bool looked_ = false;
    void find(Play& p) {
        if (looked_) return;
        looked_ = true;
        for (int i = 0; i < kThings; ++i) tag_[i] = p.mark("tag" + std::to_string(i));
        up_ = p.mark("tag3_up"); tuesday_ = p.mark("toll_tues"); moon_ = p.mark("toll_moon"); book_ = p.mark("daybook");
    }
    // The models are four times their size, for the sake of their small parts (things_toll.py).
    static void put(std::vector<roomgl::Extra>& e, int room, const std::string& name, const Mark& m, float tilt = 0) {
        roomgl::Extra x;
        x.room = room; x.model = m.there ? model(name) : -1; x.scale = .25f;
        if (x.model < 0) return;
        memcpy(x.p, m.p, 12);
        const float a = m.yaw * .5f, b = tilt * .5f;        // leaned out of its wall, then turned with it
        x.q[0] = std::cos(a) * std::sin(b); x.q[1] = std::sin(a) * std::cos(b); x.q[2] = -std::sin(a) * std::sin(b); x.q[3] = std::cos(a) * std::cos(b);
        e.push_back(x);
    }
public:
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>& s) override {
        find(p);
        const year::Kept& kept = year::kept();
        for (int i = 0; i < kThings; ++i) {
            if (!(kept.tags[0] >> i & 1)) continue;
            float tilt = 0;                                 // the station's sign hangs on the slope of the roof
            if (i == 3 && up_.there) tilt = std::atan2(std::hypot(up_.p[0] - tag_[i].p[0], up_.p[2] - tag_[i].p[2]), up_.p[1] - tag_[i].p[1]);
            put(e, p.at, "toll_t" + std::to_string(i), tag_[i], tilt);
        }
        const int had = kept.brought;
        put(e, p.at, had >= 0 && had < kTuesdays ? "toll_tue" + std::to_string(had) : std::string("toll_space"), tuesday_);
        if (kept.words[0] >= 0) put(e, p.at, "toll_moon", moon_);
        page(p, s);
    }
private:
    void page(Play& p, std::vector<roomgl::Screen>& s) {    // the day-book: the air decides, as in year_play.cpp's about()
        if (!book_.there) return;
        const year::Air air = year::now();
        const int sky = air.rain > .04f ? 0 : air.fog > .25f ? 1 : air.snow > .04f || air.cover > .2f ? 2 : air.warm > 25 ? 3 : 4, day = year::today();
        constexpr int w = 800, h = 536;
        static std::vector<uint32_t> px;
        static int of = -1;
        if (of != day * 8 + sky) {
            of = day * 8 + sky;
            paint::Canvas c(w, h);
            paint::daybook(c, day, sky);
            px = c.rgba();
        }
        const int id = canvas("toll_page", w, h, px, uint64_t(of) + 1);
        if (id < 0) return;
        roomgl::Screen q = {};
        q.room = p.at; q.picture = id; q.s1 = q.t1 = 1; q.rough = .8f;
        float right[3], far_[3];
        at_mark(book_, -.146f, 0, .098f, q.o);
        at_mark(book_, .146f, 0, .098f, right);
        at_mark(book_, -.146f, 0, -.098f, far_);
        for (int k = 0; k < 3; ++k) { q.u[k] = right[k] - q.o[k]; q.v[k] = far_[k] - q.o[k]; }
        s.push_back(q);
    }
};

// ================================================================================================ to ask, and to look closely
enum What { TALK, CASE, MUGS, LADY, BOOK };
class Ask final : public Thing {
    const What what_;
    float t_ = 0, from_[3] = {}, look_[3] = {};
    bool on_ = false;
    Mark a_;
    // Where her eyes go in this moment; false: they stay where they are.
    bool eyes(float* lens) {
        if (what_ == LADY && a_.there) {                    // face to face, and a step nearer
            const float q = smooth(t_ / 6);
            at_mark(a_, mix(.16f, .07f, q), -.07f, mix(1.12f, .86f, q), from_);
            at_mark(a_, 0, mix(-.10f, .0f, q), -.05f, look_);
            *lens = mix(1.f, 1.9f, q);
            return true;
        }
        if (what_ == CASE && a_.there) {                    // along the glass, from the buttons to the Tuesday, and it stays there
            const float q = smooth((t_ - .8f) / 5.5f), x = mix(-.72f, -.02f, q);
            at_mark(a_, x * .8f, .55f, .27f, from_);        // over the glass, before her own hands
            at_mark(a_, x, .03f, -.03f, look_);
            *lens = mix(.92f, 1.28f, q);
            return true;
        }
        if (what_ == BOOK && a_.there) {
            at_mark(a_, 0, .47f, .30f, from_);
            at_mark(a_, 0, 0, .015f, look_);
            *lens = 1.35f;
            return true;
        }
        return false;
    }
public:
    explicit Ask(What w) : what_(w) {}
    void begin(Play& p) override {
        t_ = 0;
        a_ = p.mark(what_ == LADY ? "lady" : what_ == CASE ? "toll_tues" : "daybook");
        float lens = 1;
        on_ = eyes(&lens);
        // The one who is asked stands before her; what she says of the things comes from the middle of so small a room.
        float room[3] = {0, 1.5f, -2.7f}, at[3];
        if (what_ == TALK) { room[0] = p.lara[0] + .8f * std::sin(p.yaw); room[1] = p.lara[1] + 1.5f; room[2] = p.lara[2] + .8f * std::cos(p.yaw); }
        if (!p.outside) return;
        p.outside(p.ctx, room[0], room[1], room[2], at);
        yearplay::museum_ask(what_, at);
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (!on_) return t_ < .5f;
        float lens = 1;
        eyes(&lens);
        p.lens = lens;
        if (t_ > .6f && (pressed || (fresh & WALK))) on_ = false;
        return on_;
    }
    void idle(Play&, float) override { on_ = false; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        memcpy(from, from_, 12); memcpy(look, look_, 12);
        return true;
    }
};

std::unique_ptr<Thing> make_toll(const std::string& what, const float*) {
    static const char* const name[5] = {"toll_talk", "toll_case", "toll_mugs", "toll_lady", "toll_book"};
    for (int i = 0; i < 5; ++i) if (what == name[i]) return std::make_unique<Ask>(What(i));
    if (what == "toll_things") return std::make_unique<Things>();
    return nullptr;
}
const Registered r1("toll_", make_toll);
}
} } }
