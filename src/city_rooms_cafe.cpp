// The Copper Kettle: tea, coffee from Gina, cake, the table in the window, the leak that is none
// (laras_home/city/places_cafe.py makes the room). What the story may ask of it: city_rooms_cafe.h.
#include "city_rooms_cafe.h"
#include "city_rooms_play.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace trmod { namespace city {
namespace cafe {
namespace {
std::atomic<bool> g_kept{false}, g_quiet{false}, g_clear{false}, g_waits{false};
std::atomic<int> g_drops{0};
}
void reserve(bool on, bool at_once) { g_kept = on; g_clear = on && at_once; }
void hush(bool on) { g_quiet = on; if (!on) g_drops = 0; }
void wait_up(bool on) { g_waits = on; }
void drip() { ++g_drops; }
bool reserved() { return g_kept.load(); }
bool hushed() { return g_quiet.load(); }
bool waiting() { return g_waits.load(); }
bool cleared() { return g_clear.exchange(false); }
static bool dripped() { int n = g_drops.load(); while (n > 0) if (g_drops.compare_exchange_weak(n, n - 1)) return true; return false; }
}
namespace play {
namespace {
constexpr float kPi = 3.14159265f;
float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
void world(const Mark& m, float x, float y, float z, float* out) {      // from the frame a mark stands in to the room's
    const float c = std::cos(m.yaw), s = std::sin(m.yaw);
    out[0] = m.p[0] + x * c + z * s; out[1] = m.p[1] + y; out[2] = m.p[2] + z * c - x * s;
}
roomgl::Extra extra(const Play& p, const char* name, const float* at, float yaw = 0, float tilt = 0, float scale = 1) {     // first tilted, then turned
    roomgl::Extra e;
    e.room = p.at; e.model = model(name); e.scale = scale;
    memcpy(e.p, at, sizeof e.p);
    const float a = tilt * .5f, b = yaw * .5f;
    e.q[0] = std::sin(a) * std::cos(b); e.q[1] = std::cos(a) * std::sin(b); e.q[2] = -std::sin(a) * std::sin(b); e.q[3] = std::cos(a) * std::cos(b);
    return e;
}
void add(std::vector<roomgl::Extra>& out, const roomgl::Extra& e) { if (e.model >= 0) out.push_back(e); }

// ---- what is hers: it stands on the counter until she walks off with it, then on the table in the window
struct Hers {
    int cup = -1;                                   // -1 none, 0 tea, 1 coffee
    int left = 0, cake = 0;                         // sips, bites
    bool plate = false, carried = false;
    bool any() const { return cup >= 0 || plate; }
} hers;
const char* cup_model() {
    if (hers.left <= 0) return "ck_cup_done";
    return hers.cup == 0 ? "ck_cup" : hers.left == 1 ? "ck_coffee1" : hers.left == 2 ? "ck_coffee2" : "ck_coffee3";
}

// ------------------------------------------------------------------------------------------------ at the counter
class Order final : public Thing {
    int what_;                                      // 0 tea, 1 coffee, 2 cake
    Mark tray_, gina_, case_;
    float t_ = 99, wait_ = 0;
    bool set_ = false, his_ = true;                 // his: Len serves; else his sister
    float end() const { return what_ == 1 ? 7.6f : what_ == 0 ? 5.0f : 3.6f; }
    float there() const { return what_ == 1 ? 6.3f : what_ == 0 ? 3.7f : 1.9f; }           // on the tray
    void give(Play& p) {
        if (set_) return;
        set_ = true;
        if (hers.carried && (hers.left <= 0 || hers.cup < 0) && !(hers.plate && hers.cake > 0)) hers = Hers();         // the old things have been cleared
        hers.carried = false;
        if (what_ == 2) { hers.plate = true; hers.cake = 3; } else { hers.cup = what_; hers.left = 3; }
        p.sound(what_ == 2 ? "plates" : "cups", tray_.p, .7f);
        static const char* const len[3][3] = {{"ck_tea_1", "ck_tea_2", "ck_tea_3"}, {"ck_coffee_1", "ck_coffee_2", "ck_coffee_3"}, {"ck_cake_1", "ck_cake_2", "ck_cake_3"}};
        static const char* const june[3][2] = {{"ck_j_tea_1", "ck_j_tea_2"}, {"ck_j_coffee_1", "ck_j_coffee_2"}, {"ck_j_cake_1", "ck_j_cake_2"}};
        const int k = p.day + int(p.unit() * 5.99f);
        p.say(his_ ? len[what_][k % 3] : june[what_][k % 2]);
    }
    void find(Play& p) {
        if (tray_.there) return;
        tray_ = p.mark("ck_tray"); gina_ = p.mark("ck_gina"); case_ = p.mark("ck_case");
    }
public:
    explicit Order(int what) : what_(what) { hers = Hers(); }
    void begin(Play& p) override {
        find(p);
        set_ = false;
        his_ = p.keeper;
        if (what_ < 2 ? hers.cup >= 0 && hers.left > 0 : hers.plate && hers.cake > 0) { p.say(what_ < 2 ? "ck_have" : "ck_have_cake"); t_ = 99; return; }
        t_ = 0;
        if (!his_) p.say(what_ == 0 ? "ck_j_tea" : what_ == 1 ? "ck_j_coffee" : "ck_j_cake");
        else if (what_ == 1 && p.hour >= 11) { static const char* const late[] = {"ck_late_1", "ck_late_2"}; p.say(late[p.day & 1]); }
        else p.say(what_ == 0 ? "ck_tea" : what_ == 1 ? "ck_coffee" : "ck_cake");
        p.sound(what_ == 2 ? "plates" : "cups", what_ == 2 ? case_.p : tray_.p, .8f);
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        if (t_ >= end() || !tray_.there) return false;
        const float was = t_;
        t_ += dt;
        const auto at = [&](float s) { return was < s && t_ >= s; };
        if (what_ == 0 && at(.9f)) p.sound("tea_pour", tray_.p, .8f);
        if (what_ == 1 && at(.25f)) p.sound("ck_gina", gina_.p, 1);
        if (at(there())) give(p);
        if (fresh & 15u) { give(p); t_ = 99; }                                     // paid is paid
        if (t_ >= end()) { p.sound("till", tray_.p, .5f); return false; }
        return true;
    }
    void idle(Play& p, float) override {
        find(p);
        if (what_) return;                          // one of the three looks after this
        if (hers.any() && !hers.carried && tray_.there && std::hypot(p.lara[0] - tray_.p[0], p.lara[2] - tray_.p[2]) > 1.7f) hers.carried = true;
        const Mark r = p.mark("radio");
        if (!r.there) return;
        p.music = "@wireless";                      // the same station as Nell's, a better set
        p.music_gain = cafe::hushed() ? .10f : .55f;
        memcpy(p.music_p, r.p, sizeof p.music_p);
    }
    bool over_counter() const { return what_ == 1 && t_ < 5.7f && gina_.there; }
    bool onlooker() const override { return over_counter(); }                       // from behind it one sees her stand there
    bool view(float* from, float* look) override {
        if (t_ >= end() || !tray_.there) return false;
        float a[3], b[3];
        world(tray_, -.10f, .52f, .72f, a); world(tray_, 0, .03f, -.02f, b);
        if (over_counter()) {                                                       // over Gina's shoulder, where Len stands
            const float k = ease(t_ / 5.7f);
            world(gina_, mix(.40f, .34f, k), .40f, mix(.54f, .46f, k), from); world(gina_, .20f, mix(.24f, .19f, k), .14f, look);
            return true;
        }
        if (what_ == 2 && t_ < 1.7f && case_.there) {
            const float k = ease(t_ / 1.7f);
            world(case_, mix(-.35f, .10f, k), .50f, .66f, from); world(case_, mix(-.55f, -.10f, k), .12f, -.26f, look);
            return true;
        }
        const float k = what_ == 0 ? ease((t_ - 2.6f) / .9f) : 1.f;                 // he pours beside the till
        for (int i = 0; i < 3; ++i) { from[i] = a[i]; look[i] = b[i]; }
        look[1] += .16f * (1 - k);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!what_ && gina_.there) lever(p, e, 1, 0);                               // the one that is not used
        if (what_ == 1 && gina_.there) {
            const float t = t_ < 5.8f ? t_ : 99.f;
            lever(p, e, 0, t > 9 ? 0.f : ease((t - .3f) / .6f) * (1 - ease((t - 1.3f) / 3.6f)));       // she pulls herself up again: that is the spring
            if (t < 9) {
                float c[3];
                world(gina_, .20f, .1432f, .150f, c);
                add(e, extra(p, t < 1.9f ? "ck_coffee0" : t < 3.4f ? "ck_coffee1" : "ck_coffee2", c, gina_.yaw + .7f));
                if (t > 1.25f && t < 4.9f) { c[1] += .046f; add(e, extra(p, "ck_stream", c, gina_.yaw)); }
            }
        }
        if (what_) return;
        if (!hers.any() || hers.carried || !tray_.there) return;
        float c[3];
        if (hers.cup >= 0) { world(tray_, -.07f, .004f, .01f, c); add(e, extra(p, cup_model(), c, tray_.yaw + .5f)); }
        if (hers.cup == 0) { world(tray_, -.17f, .001f, -.13f, c); add(e, extra(p, "ck_teapot", c, tray_.yaw - .4f)); }
        if (hers.plate) { world(tray_, .13f, .004f, .02f, c); add(e, extra(p, "ck_slice", c, tray_.yaw + 1.9f)); }
    }
private:
    void lever(Play& p, std::vector<roomgl::Extra>& e, int which, float down) const {        // stands up on its piston, comes over to Len
        float c[3];
        world(gina_, which ? -.20f : .20f, .705f, .150f, c);
        add(e, extra(p, "ck_lever", c, gina_.yaw, down * 1.9f));
    }
};

// ------------------------------------------------------------------------------------------------ the table in the window
class Table final : public Thing {
    Mark spot_;                                     // between her and the window, on the marble
    float t_ = 0, lift_ = -1;
    int line_ = 0;
    bool bite_ = false, sat_ = false;
    void remark(Play& p) {
        static const char* const wet[] = {"ck_rain_1", "ck_rain_2", "ck_rain_3"};
        static const char* const early[] = {"ck_early_1", "ck_early_2"};
        static const char* const late[] = {"ck_dusk_1", "ck_dusk_2"};
        static const char* const day[] = {"ck_day_1", "ck_day_2", "ck_day_3", "ck_day_4", "ck_day_5", "ck_day_6"};
        const int k = line_++;
        if (p.rain > .3f && k < 3) p.say(wet[k]);
        else if (p.hour < 9 && k < 2) p.say(early[k]);
        else if (p.hour > 17 && k < 2) p.say(late[k]);
        else p.say(day[(k + p.day) % 6]);
    }
public:
    void begin(Play& p) override {
        spot_ = p.mark("ck_spot");
        t_ = 0; lift_ = -1; line_ = 0; sat_ = true;
        p.sound("room_chair", spot_.p, .7f);
        if (hers.any()) hers.carried = true;
        p.say(hers.cup >= 0 && hers.left > 0 ? "ck_sit" : hers.plate && hers.cake > 0 ? "ck_sit_cake" : hers.any() ? "ck_empty" : "ck_none");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t, float dt) override {
        if (!spot_.there) { sat_ = false; return false; }
        t_ += dt;
        if (lift_ >= 0) {
            const float was = lift_;
            lift_ += dt;
            if (was < .75f && lift_ >= .75f && !bite_) p.sound("tea_sip", spot_.p, .8f);
            if (was < 1.45f && lift_ >= 1.45f) --(bite_ ? hers.cake : hers.left);
            if (lift_ >= 2.5f) {
                lift_ = -1;
                p.sound("mug_down", spot_.p, bite_ ? .35f : .6f);
                if ((hers.cup < 0 || hers.left <= 0) && (!hers.plate || hers.cake <= 0)) p.say("ck_done"); else remark(p);
            }
        } else if (pressed && t_ > .5f) {
            const bool drink = hers.cup >= 0 && hers.left > 0, eat = hers.plate && hers.cake > 0;
            if (drink || eat) { bite_ = eat && (!drink || hers.cake >= hers.left); lift_ = 0; }
            else remark(p);
        }
        return true;
    }
    void idle(Play&, float) override { sat_ = false; lift_ = -1; }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        if (!spot_.there) return false;
        const float s = std::sin(t_ * .5f) * .010f, down = lift_ >= 0 && bite_ ? ease(lift_ / .5f) * (1 - ease((lift_ - .9f) / .6f)) : 0.f;
        const float up = lift_ >= 0 && !bite_ ? ease(lift_ / .75f) * (1 - ease((lift_ - 1.6f) / .75f)) : 0.f;
        float far_[3], plate[3];
        world(spot_, .60f, .50f + s, -.30f, from);          // the marble before her, the crossing behind the glass
        world(spot_, -2.2f + std::sin(t_ * .13f) * .7f, -.34f + s + .55f * up, 2.6f, far_);
        world(spot_, -.16f, .02f, .10f, plate);
        for (int i = 0; i < 3; ++i) look[i] = mix(far_[i], plate[i], .75f * down);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!hers.any() || !hers.carried || !spot_.there || (!sat_ && !line_)) return;          // still in her hands
        const float up = lift_ >= 0 && !bite_ ? ease(lift_ / .75f) * (1 - ease((lift_ - 1.6f) / .75f)) : 0.f, tip = lift_ >= 0 && !bite_ ? ease((lift_ - .6f) / .4f) * (1 - ease((lift_ - 1.5f) / .4f)) : 0.f;
        float c[3];
        if (hers.cup >= 0) {
            world(spot_, mix(.02f, .37f, up), mix(0.f, .34f, up), mix(.02f, -.17f, up), c);
            add(e, extra(p, cup_model(), c, spot_.yaw + .9f, -.55f * tip));
        }
        if (hers.cup == 0) { world(spot_, -.20f, 0, -.13f, c); add(e, extra(p, "ck_teapot", c, spot_.yaw + .5f)); }
        if (hers.plate) { world(spot_, -.16f, 0, .10f, c); add(e, extra(p, hers.cake > 0 ? "ck_slice" : "ck_slice_done", c, spot_.yaw + .6f * float(hers.cake))); }
    }
};

// ------------------------------------------------------------------------------------------------ "Doesn't leak." (plink) "Much."
class Leak final : public Thing {
    Mark up_, down_;
    float t_ = -1, next_ = 3, since_ = 99;          // t_: how long it has been falling; since_: since the last one arrived
public:
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override {
        if (!up_.there) { up_ = p.mark("ck_leak0"); down_ = p.mark("ck_leak1"); }
        if (!up_.there || !down_.there) return;
        since_ += dt;
        const bool told = cafe::dripped();
        next_ -= cafe::hushed() ? 0.f : dt;
        if (t_ < 0 && (told || next_ <= 0)) {
            t_ = 0;
            next_ = p.rain > .2f ? 2.2f + 4 * p.unit() : 8 + 15 * p.unit();        // it is not the rain, says the Department of Works
        }
        if (t_ >= 0 && (t_ += dt) >= cafe::kFall) { t_ = -1; since_ = 0; p.sound("ck_plink", down_.p, .9f); }
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!up_.there || !down_.there) return;
        const float high = up_.p[1] - down_.p[1];
        float c[3] = {down_.p[0], up_.p[1] - .004f, down_.p[2]};
        if (t_ < 0 && next_ < 1.1f && !cafe::hushed()) add(e, extra(p, "ck_drop", c, 0, 0, .35f + .6f * (1 - next_ / 1.1f)));       // it gathers
        if (t_ >= 0) { const float k = t_ / cafe::kFall; c[1] = up_.p[1] - high * k * k; add(e, extra(p, "ck_drop", c, 0, 0, 1.25f)); }
        for (int i = 0; i < 2; ++i) {
            const float t = since_ - .11f * float(i);
            if (t > 0 && t < .8f) { c[1] = down_.p[1] + .001f + .0004f * float(i); auto q = extra(p, "ck_ripple", c, 0, 0, .008f + .100f * std::sqrt(t / .8f)); add(e, q); }
        }
        if (since_ < .20f) { c[1] = down_.p[1] + .10f * since_ * (.20f - since_) * 25; add(e, extra(p, "ck_crown", c, 0, 0, .7f + 2 * since_)); }
    }
};

// ------------------------------------------------------------------------------------------------ a word; something on the wall
class Told final : public Thing {
    std::vector<std::string> lines_;
    const char* sound_;
    float p_[3];
    size_t k_ = 0;
public:
    Told(std::vector<std::string> l, const char* sound, const float* p) : lines_(std::move(l)), sound_(sound) { memcpy(p_, p, 12); }
    void begin(Play& p) override { p.say(lines_[(k_++ + size_t(p.day)) % lines_.size()]); if (sound_) p.sound(sound_, p_, .7f); }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};
class Look final : public Thing {                   // until a key says otherwise
    std::string key_;
    float at_[3], t_ = 0;
    bool on_ = false;
public:
    Look(std::string key, const float* p) : key_(std::move(key)) { memcpy(at_, p, 12); }
    void begin(Play& p) override { on_ = true; t_ = 0; p.say(key_); }
    bool step(Play&, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (t_ > .5f && (pressed || (fresh & 15u))) on_ = false;
        return on_;
    }
    void idle(Play&, float) override { on_ = false; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        const float k = ease(t_ / 1.4f);
        for (int i = 0; i < 3; ++i) from[i] = look[i] = at_[i];
        from[2] += mix(.95f, .52f, k); from[0] += .06f * (1 - k);
        return true;
    }
};

std::unique_ptr<Thing> make_ck(const std::string& what, const float* p) {
    const auto is = [&](const char* s) { return what == s; };
    if (is("ck_tea")) return std::make_unique<Order>(0);
    if (is("ck_coffee")) return std::make_unique<Order>(1);
    if (is("ck_cake")) return std::make_unique<Order>(2);
    if (is("ck_window")) return std::make_unique<Table>();
    if (is("ck_leak")) return std::make_unique<Leak>();
    if (is("ck_letter")) return std::make_unique<Look>("ck_letter_1", p);
    if (is("ck_papers")) return std::make_unique<Told>(std::vector<std::string>{"ck_paper_1", "ck_paper_2", "ck_paper_3", "ck_paper_4"}, "paper_big", p);
    if (is("ck_len")) return std::make_unique<Told>(std::vector<std::string>{"ck_len_1", "ck_len_2", "ck_len_3", "ck_len_4", "ck_len_5"}, nullptr, p);
    return nullptr;
}
const Registered kCafe("ck_", make_ck);
}
} } }
