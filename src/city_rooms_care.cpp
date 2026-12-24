// The front desk of the police and casualty (laras_home/city/places_care.py makes the rooms, rooms_words_care.txt the words):
// what one can hand in, ask for, read, be cured of. What the town may ask of the two: city_rooms_care.h.
#include "city_rooms_care.h"
#include "city_rooms_play.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

#include "city_rooms_c_kit.h"
#ifndef CARE_ALONE                                          // drawn without the game: she is well, and nobody wants her
#include "city_citizens.h"
#include "city_mind.h"
#include "city_rooms.h"
#include "common.h"
#include "game_tr1.h"
#include "year.h"
#if __has_include("city_watch.h")                         // she can walk in and say what she did
#include "city_watch.h"
#define CARE_WATCH 1
#endif
#endif

namespace trmod { namespace city {
namespace care {
namespace {
enum Night : int { Free, Shut, Asleep, Morning, Tray };
std::atomic<int> g_night{Free};
std::atomic<bool> g_back{false}, g_paid{false};
std::atomic<int> g_alone{0};                                // steps since the cell last knew of her: a game loaded in the middle of the night leaves nobody in it
std::atomic<uint32_t> g_visited{~0u}, g_patient{~0u};
std::mutex g_gate;
int g_pounds = 0;
std::wstring g_what[2], g_name, g_hurt[2];                  // English, Korean
#ifdef CARE_ALONE
bool g_sought = false;
int16_t g_health = 400;
#endif
}
bool ready() {
#ifdef CARE_ALONE
    return true;
#else
    float p[3], yaw;
    return rooms_mark("police_desk", "pd_cell", p, yaw);
#endif
}
void lock_up() {                                            // a night here settles whatever fine there was
    { const std::lock_guard<std::mutex> hold(g_gate); g_pounds = 0; }
    g_back = false; g_alone = 0; g_night = Shut;
}
bool asleep() { return g_night.load() == Asleep; }
void morning() { if (g_night.load() != Free) g_night = Morning; }
bool returned() {
#ifndef CARE_ALONE
    static int gone = 0;                                    // she is not in the house any more, however she left it: he has sent them after her
    if (g_night.load() != Tray || !strcmp(rooms_name(rooms_here()), "police_desk")) gone = 0;
    else if (++gone > 90) { gone = 0; g_night = Free; g_back = true; }
#endif
    return g_back.exchange(false);
}
void fine(int pounds, const std::wstring& what, const std::wstring& ko) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (g_paid.load()) return;                              // the town says every second what is open: this one is paid, and it has not asked yet
    g_pounds = pounds; g_what[0] = what; g_what[1] = ko;
}
bool fine_paid() { return g_paid.exchange(false); }
void patient(uint32_t citizen, const std::wstring& name, const std::wstring& what, const std::wstring& ko) {
    const std::lock_guard<std::mutex> hold(g_gate);
    g_patient = name.empty() ? ~0u : citizen;
    g_name = name; g_hurt[0] = what; g_hurt[1] = ko;
}
bool visited(uint32_t& citizen) { citizen = g_visited.exchange(~0u); return citizen != ~0u; }
bool test(const std::string& word, std::string& says) {
    static const char* const now[] = {"free", "shut in", "asleep", "morning", "her things wait in the tray"};
    if (word == "lock") lock_up();
    else if (word == "morning") morning();
    else if (word == "fine") fine(12, L"Running through a cafe.", L"\uce74\ud398\uc5d0\uc11c \ub6f0\uc5b4\ub2e4\ub2d8.");
    else if (word == "hurt") patient(7, L"Lorna Pilbeam", L"A ladder, and a cat that did not need rescuing.", L"\uc0ac\ub2e4\ub9ac, \uadf8\ub9ac\uace0 \uad6c\ud574 \uc904 \ud544\uc694\uac00 \uc5c6\ub358 \uace0\uc591\uc774.");
    else if (word == "home") patient(~0u, L"", L"", L"");
#ifdef CARE_ALONE
    else if (word == "sought") g_sought = true;
#endif
    else if (word != "state") return false;
    float p[3] = {}, yaw = 0;
#ifndef CARE_ALONE
    rooms_mark("police_desk", "pd_cell", p, yaw);           // where to put her before "lock"
#endif
    char s[200];
    snprintf(s, sizeof s, "care: %s, things %s, fine %s; the cell: tp %d %d %d 253 %d", now[g_night.load()], g_back.load() ? "just given back" : "-", g_paid.load() ? "just paid" : g_pounds ? "open" : "none",
        int(p[0]), int(p[1]), int(p[2]), int(std::fmod(yaw * 57.29578f + 720.f, 360.f)));
    says = s;
    return true;
}
}
namespace play {
namespace {
constexpr float kPi = 3.14159265f;
constexpr uint32_t FWD = 1, BACK = 2, LEFT = 4, RIGHT = 8, WALK = 15;
float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
void world(const Mark& m, float x, float y, float z, float* out) {      // from the frame a mark stands in to the room's
    const float c = std::cos(m.yaw), s = std::sin(m.yaw);
    out[0] = m.p[0] + x * c + z * s; out[1] = m.p[1] + y; out[2] = m.p[2] + z * c - x * s;
}
roomgl::Extra extra(int room, const char* name, const float* at, float yaw = 0, float tilt = 0, float scale = 1, float roll = 0) {     // rolled, tilted, turned
    roomgl::Extra e;
    e.room = room; e.model = model(name); e.scale = scale;
    memcpy(e.p, at, sizeof e.p);
    const float a = tilt * .5f, b = yaw * .5f, c = roll * .5f;
    const float t[4] = {std::sin(a) * std::cos(b), std::cos(a) * std::sin(b), -std::sin(a) * std::sin(b), std::cos(a) * std::cos(b)}, z = std::sin(c), w = std::cos(c);
    e.q[0] = t[0] * w + t[1] * z; e.q[1] = t[1] * w - t[0] * z; e.q[2] = t[2] * w + t[3] * z; e.q[3] = t[3] * w - t[2] * z;
    return e;
}
void add(std::vector<roomgl::Extra>& out, const roomgl::Extra& e) { if (e.model >= 0) out.push_back(e); }
roomgl::Screen flat(int room, int picture, const Mark& m, float w, float h, float ahead = 0) {        // upright, its middle at the mark
    roomgl::Screen s;
    s.room = room; s.picture = picture;
    float a[3], b[3], c[3];
    world(m, -w * .5f, -h * .5f, ahead, a); world(m, w * .5f, -h * .5f, ahead, b); world(m, -w * .5f, h * .5f, ahead, c);
    for (int i = 0; i < 3; ++i) { s.o[i] = a[i]; s.u[i] = b[i] - a[i]; s.v[i] = c[i] - a[i]; }
    return s;
}
std::string key(const char* k, int n) { return k + std::to_string(n); }
constexpr int kWell = 1000;                                 // her health when nothing is wrong with her
int16_t* hitpoints() {
#ifdef CARE_ALONE
    return &care::g_health;
#else
    static_assert(kWell == tr1::LARA_MAX_HITPOINTS, "she has another measure of health");
    uint8_t* const i = tr1::lara_item();
    return i ? reinterpret_cast<int16_t*>(i + tr1::ITEM_HITPOINTS) : nullptr;
#endif
}
int health() { const int16_t* const h = hitpoints(); return h ? *h : kWell; }
void mend(int by) {                                         // never past what she has when she is well, and nobody is raised from the dead here
    int16_t* const h = hitpoints();
    if (!h) return;
    if (*h > 0 && *h < kWell) *h = int16_t((std::min)(kWell, (std::max)(1, *h + by)));
    else if (*h >= kWell && by < 0) *h = int16_t(*h + by);
}
float hands(float hour) { return std::fmod(hour + 24.f, 12.f); }
bool sought(const Play& p) {                                // by the police, for something grave
#ifdef CARE_ALONE
    (void)p;
    return care::g_sought;
#else
    const int days = year::count() - citizens::day_of_year(0);      // the town's own clock: city_life.cpp, town_minute()
    return minds::wanted((days < 0 ? days + 365 : days) * 1440.0 + p.hour * 60) > .1f;
#endif
}
bool can_give_up(const Play& p) {
#if defined CARE_ALONE || defined CARE_WATCH
    return sought(p);
#else
    (void)p;
    return false;
#endif
}
void give_up() {
#ifdef CARE_ALONE
    care::g_sought = false;
#elif defined CARE_WATCH
    watch::gives_up();
#endif
}
void clock(int room, const Mark& m, float hour, float scale, std::vector<roomgl::Extra>& e) {
    if (!m.there) return;
    const float h = hands(hour), min = (h - std::floor(h)) * 60;
    float a[3], b[3];
    world(m, 0, 0, .001f, a); world(m, 0, 0, .004f, b);
    add(e, extra(room, "d_hand_h", a, m.yaw, 0, scale, -h / 12 * 2 * kPi));
    add(e, extra(room, "d_hand_m", b, m.yaw, 0, scale, -min / 60 * 2 * kPi));
}

// ================================================================================================ the station
const char* const kFound[7] = {"pd_glove", "pd_whale", "pd_rabbit", "pd_harp", "pd_shoe", "pd_libbook", "pd_flask"};
struct {
    int day = -1;                                           // the day all this is about
    int found = 0;                                          // 0 under the bench, 1 in her pocket, 2 on the shelf
    bool glasses = false;                                   // hers, and back with her
    int rings = 0, nicks = 0;
    std::atomic<float> door{1.f};                           // of the middle cell: 1 open
} desk;
void today(int day) { if (desk.day != day) { desk.day = day; desk.found = 0; } }

void police(int room, float hour, int day, float, std::vector<roomgl::Extra>& e) {
    today(day);
    if (const int n = care::g_night.load(); (n == care::Shut || n == care::Asleep || n == care::Morning) && ++care::g_alone > 300) { care::g_night = care::Free; care::g_back = true; }
    if (const Mark h = mark_of("police_desk", "pd_hinge"); h.there) add(e, extra(room, "pd_celldoor", h.p, h.yaw - 2.93f * ease(desk.door)));      // it goes out into the corridor
    clock(room, mark_of("police_desk", "pd_clock"), hour, .150f, e);
    if (const Mark m = mark_of("police_desk", "pd_lost2"); m.there && !desk.glasses) { float p[3]; world(m, 0, -.119f, 0, p); add(e, extra(room, "pd_glasses", p, m.yaw - .2f)); }
    if (const Mark m = mark_of("police_desk", "pd_floor"); m.there && desk.found == 0) add(e, extra(room, kFound[day % 7], m.p, m.yaw + .7f * float(day % 5)));
    if (const Mark m = mark_of("police_desk", "pd_fresh"); m.there && desk.found == 2) {
        add(e, extra(room, kFound[day % 7], m.p, m.yaw + .4f));
        float p[3];
        world(m, .05f, -.003f, .205f, p);
        add(e, extra(room, "pd_tag", p, m.yaw + .1f));
    }
    const Mark w = mark_of("police_desk", "pd_wall");
    for (int i = 0; i < desk.nicks && w.there; ++i) {       // four, and one across; the plaster has room for fifty
        const int five = i / 5, k = i % 5;
        float p[3];
        world(w, .125f * float(five % 5) + (k < 4 ? .020f * float(k) : .030f), -.10f * float(five / 5), .0052f, p);
        add(e, extra(room, "pd_nick", p, w.yaw, 0, 1, k < 4 ? .06f * float((i * 7) % 5 - 2) : 1.15f));
    }
    if (care::g_night.load() == care::Tray) if (const Mark m = mark_of("police_desk", "pd_tray"); m.there) add(e, extra(room, "pd_tray", m.p, m.yaw + .12f));
}

// ---- one thing after another, with left and right: a shelf, a board
class Along : public Thing {
protected:
    std::string marks_, words_;
    int n_, at_ = 0;
    float t_ = 0, far_, up_;
    bool on_ = false;
    float eye_[3] = {}, look_[3] = {};
    std::vector<Mark> m_;
    virtual bool chosen(Play&) { return true; }              // action: false ends it
    virtual void told(Play& p) { p.say(key(words_.c_str(), at_)); }
    void where(int k, float* from, float* look) const { world(m_[size_t(k)], 0, up_, far_, from); world(m_[size_t(k)], 0, 0, 0, look); }
public:
    Along(const char* marks, const char* words, int n, float away, float up) : marks_(marks), words_(words), n_(n), far_(away), up_(up) {}
    void begin(Play& p) override {
        if (m_.empty()) for (int i = 0; i < n_; ++i) m_.push_back(p.mark(key(marks_.c_str(), i)));
        on_ = m_[0].there;
        t_ = 0;
        if (!on_) return;
        if (at_ >= n_) at_ = 0;
        where(at_, eye_, look_);
        told(p);
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        if (!on_) return false;
        t_ += dt;
        if (fresh & (FWD | BACK)) { on_ = false; return false; }
        const int go = (fresh & RIGHT ? 1 : 0) - (fresh & LEFT ? 1 : 0);
        if (go) { at_ = (at_ + go + n_) % n_; t_ = (std::min)(t_, .5f); told(p); }
        if (pressed && t_ > .4f && !chosen(p)) { on_ = false; return false; }
        float from[3], look[3];
        where(at_, from, look);
        const float k = (std::min)(1.f, dt * 5.5f);
        for (int i = 0; i < 3; ++i) { eye_[i] += (from[i] - eye_[i]) * k; look_[i] += (look[i] - look_[i]) * k; }
        return true;
    }
    void idle(Play&, float) override { on_ = false; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        const float s = std::sin(t_ * .6f) * .004f;
        for (int i = 0; i < 3; ++i) { from[i] = eye_[i]; look[i] = look_[i]; }
        from[1] += s;
        return true;
    }
};
class Shelf final : public Along {
    int asked_ = 0, no_ = 0;
    void told(Play& p) override {
        asked_ = 0;
        if (at_ == 2 && desk.glasses) p.say("pd_lost2c"); else p.say(key("pd_lost", at_));
    }
    bool chosen(Play& p) override {
        if (at_ != 2 || desk.glasses) { p.say(key("pd_not", no_++ % 4)); return true; }
        if (asked_++ == 0) { p.say("pd_lost2a"); return true; }      // she has to say what is special about them
        desk.glasses = true;
        p.sound("stamp", m_[2].p, .7f);
        p.say("pd_lost2b");
        return true;
    }
public:
    Shelf() : Along("pd_lost", "pd_lost", 10, .74f, .10f) {}
};
class Wanted final : public Along {
    void told(Play& p) override {
        if (at_ == 3 && sought(p)) { p.say("pd_want3b"); return; }
        p.say(key("pd_want", at_));
    }
public:
    Wanted() : Along("pd_want", "pd_want", 6, .62f, 0.f) {}
};

// ---- what lies by the bench in the window
class Drop final : public Thing {
    Mark m_;
    float t_ = 9;
public:
    void begin(Play& p) override {
        m_ = p.mark("pd_floor");
        today(p.day);
        if (desk.found) { p.say(desk.found == 1 ? "pd_pocket" : "pd_dust"); return; }
        t_ = 0;
        p.say(key("pd_drop", p.day % 7));
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        if (t_ > 2.3f || !m_.there) return false;
        const float was = t_;
        t_ += dt;
        if ((was < 1.5f && t_ >= 1.5f) || (fresh & WALK)) { desk.found = 1; p.sound("hit_cloth", m_.p, .5f); }
        return !(fresh & WALK) && t_ <= 2.3f;
    }
    void idle(Play&, float) override { t_ = 9; }
    bool view(float* from, float* look) override {
        if (t_ > 2.3f || !m_.there) return false;
        const float k = ease(t_ / 1.3f), u = ease((t_ - 1.6f) / .7f);
        from[0] = m_.p[0] + .25f; from[1] = mix(1.25f, .62f, k) + .5f * u; from[2] = m_.p[2] - mix(.85f, .52f, k);
        look[0] = m_.p[0]; look[1] = .05f + .5f * u; look[2] = m_.p[2] + .05f;
        return true;
    }
};

// ---- across the counter: her things, a fine, something found; or only a word
class Counter final : public Thing {
    enum { None, Things, Fine, Found, Self } what_ = None;
    bool said_ = false;                                     // Self: she has said it
    Mark tray_;
    float t_ = 9;
    int none_ = 0, item_ = 0;
    float end() const { return what_ == Things ? 4.4f : what_ == Fine ? 3.4f : what_ == Self ? said_ ? 4.6f : 9.f : 4.0f; }
public:
    void begin(Play& p) override {
        tray_ = p.mark("pd_tray");
        today(p.day);
        t_ = 9;
        what_ = None;
        said_ = false;
        if (!tray_.there) return;
        int pounds;
        std::wstring why;
        {
            const std::lock_guard<std::mutex> hold(care::g_gate);
            pounds = care::g_pounds;
            why = care::g_what[ko() ? 1 : 0];
        }
        if (care::g_night.load() == care::Tray) { what_ = Things; p.say("pd_back"); }
        else if (pounds > 0) { what_ = Fine; p.say("pd_fine", std::to_wstring(pounds)); if (!why.empty()) p.say("pd_fine_for", why); }
        else if (desk.found == 1) { what_ = Found; item_ = p.day % 7; p.say(key("pd_hand", item_)); }
        else if (can_give_up(p)) { what_ = Self; t_ = 0; p.say("pd_self"); return; }
        else { p.say(key("pd_none", (none_++ + p.day) % 5)); return; }
        t_ = 0;
        p.sound("pen_scratch", tray_.p, .8f);
    }
    bool step(Play& p, bool press, uint32_t, uint32_t fresh, float dt) override {
        if (t_ >= end()) return false;
        if (what_ == Self && !said_) {                      // nobody says it for her
            t_ += dt;
            if (press) { said_ = true; t_ = 0; p.sound("pen_scratch", tray_.p, .8f); }
            else if (fresh & WALK) { t_ = end(); p.say("pd_self_no"); }
            return t_ < end();
        }
        const float was = t_;
        t_ = fresh & WALK ? end() : t_ + dt;                  // whoever hurries has signed all the same
        const auto at = [&](float s) { return was < s && t_ >= s; };
        if (at(1.5f)) p.sound(what_ == Fine ? "till" : "stamp", tray_.p, .8f);
        if (at(2.2f)) {
            if (what_ == Things) { care::g_night = care::Free; care::g_back = true; p.say("pd_back_2"); }
            if (what_ == Fine) {
                const std::lock_guard<std::mutex> hold(care::g_gate);
                care::g_pounds = 0; care::g_paid = true;
                p.say("pd_fine_2");
            }
            if (what_ == Found) { desk.found = 2; p.say("pd_hand_2"); }
            if (what_ == Self) { give_up(); p.say("pd_self_2"); }
        }
        return t_ < end();
    }
    void idle(Play&, float) override { t_ = 9; }
    bool view(float* from, float* look) override {
        if (what_ == None || t_ >= end()) return false;
        const float k = ease(t_ / 1.2f);
        float a[3], b[3];
        world(tray_, .05f, .62f, .86f, a); world(tray_, 0, .34f, -.3f, b);
        world(tray_, .02f, mix(.60f, .46f, k), mix(.84f, .46f, k), from);
        world(tray_, 0, .03f, 0, look);
        for (int i = 0; i < 3; ++i) look[i] = mix(b[i], look[i], k);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (what_ != Found || t_ >= end() || desk.found == 2) return;
        float c[3];
        world(tray_, .02f, .004f + .16f * (1 - ease(t_ / .9f)), .03f, c);
        add(e, extra(p.at, kFound[item_], c, tray_.yaw + .5f));
    }
private:
    static bool ko() {
#ifdef CARE_ALONE
        return false;
#else
        return quest_in_korean();
#endif
    }
};

class Bell final : public Thing {
    float t_ = 9;
public:
    void begin(Play& p) override {
        const Mark m = p.mark("pd_bell");
        const int k = (std::min)(5, desk.rings++);
        p.sound(k < 5 ? "pd_bell" : "pd_bell_hand", m.p, .9f);
        p.say(key("pd_ring", k));
        t_ = 0;
    }
    bool step(Play&, bool, uint32_t, uint32_t, float dt) override { return (t_ += dt) < .35f; }
    void idle(Play&, float) override {}
};

// ---- cell 2: for a quiet minute, or for the night
class Cell final : public Thing {
    Mark hinge_, cell_, bunk_;
    float t_ = 0, still_ = 0, wall_ = 0, busy_ = 0;      // wall_: how far she has sat up to it, busy_: seconds she stays there
    int line_ = 0, was_ = care::Free;
    bool on_ = false, night_ = false, tea_ = false;
    float len(float a, float b) const { return ease((t_ - a) / (b - a)); }
    void find(Play& p) { if (!bunk_.there) { hinge_ = p.mark("pd_hinge"); cell_ = p.mark("pd_cell"); bunk_ = p.mark("pd_bunk"); } }
    void lying(float* from, float* look) const {            // on her back; now and then her eyes go to the wall beside her
        const float s = std::sin(t_ * .5f) * .010f, w = ease((std::sin(t_ * .21f) - .35f) * 4);
        from[0] = bunk_.p[0] - .02f; from[1] = bunk_.p[1] + .16f + s; from[2] = bunk_.p[2];
        const float up[3] = {bunk_.p[0] - .75f, 3.0f, bunk_.p[2] - .06f}, wall[3] = {bunk_.p[0] - .9f, 1.12f, bunk_.p[2] - .45f};
        for (int i = 0; i < 3; ++i) look[i] = mix(up[i], wall[i], w);
    }
public:
    void begin(Play& p) override {
        find(p);
        on_ = bunk_.there && hinge_.there && cell_.there;
        t_ = 0; still_ = 0; line_ = 0; tea_ = false; wall_ = busy_ = 0;
        night_ = care::g_night.load() == care::Shut;
        if (!on_) return;
        if (night_) p.say("pd_night_1");
        else { p.sound("hit_cloth", bunk_.p, .6f); p.say("pd_rest"); }
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        if (!on_) return false;
        care::g_alone = 0;
        const float was = t_;
        t_ += dt;
        const auto at = [&](float s) { return was < s && t_ >= s; };
        if (!night_) {                                      // nobody shuts the door on a guest
            busy_ -= dt;
            wall_ += ((busy_ > 0 ? 1.f : 0.f) - wall_) * (std::min)(1.f, dt * 3.2f);
            if (t_ > .8f && pressed) {
                busy_ = 5;
                if (desk.nicks < 50) ++desk.nicks;
                p.sound("pd_scratch", bunk_.p, .7f);
                p.say(key("pd_nick", (std::min)(5, line_++)));
            }
            return on_;
        }
        const int now = care::g_night.load();
        if (now == care::Shut) {
            desk.door = 1 - len(1.0f, 1.9f);
            if (at(1.75f)) p.sound("cell_door", hinge_.p, 1);
            if (at(3.4f)) p.sound("keys_ring", hinge_.p, .7f);
            if (at(8.0f)) { p.sound("cell_hatch", hinge_.p, .9f); p.say("pd_night_2"); }
            if (!tea_ && ((t_ > 8.6f && pressed) || at(15.f))) { tea_ = true; still_ = t_; p.sound("tea_sip", bunk_.p, .7f); p.say(pressed ? "pd_night_3" : "pd_night_3b"); return true; }
            if (tea_ && t_ > still_ + 4 && was <= still_ + 4) p.say("pd_night_4");
            if (tea_ && t_ > still_ + 6 && (pressed || t_ > still_ + 22)) { care::g_night = care::Asleep; still_ = t_; p.say("pd_night_5"); }
        } else if (now == care::Asleep) {
            if (t_ > still_ + 45) care::g_night = care::Morning;       // nobody came with a new day: the sergeant does
        } else if (now == care::Morning) {
            if (was_ != care::Morning) { t_ = 0; p.sound("keys_ring", hinge_.p, .8f); }
            if (at(1.2f)) p.sound("cell_open", hinge_.p, 1);
            desk.door = len(1.6f, 3.4f);
            if (at(2.2f)) p.say("pd_day");
            if (t_ > 5.2f || (t_ > 3.4f && (fresh & WALK))) { care::g_night = care::Tray; desk.door = 1; on_ = false; }
        } else { desk.door = 1; on_ = false; }
        was_ = now;
        return on_;
    }
    void idle(Play& p, float dt) override {
        find(p);
        on_ = false;
        const int now = care::g_night.load();
        if ((now == care::Shut || now == care::Morning) && bunk_.there) { p.start("pd_cot", bunk_.p); return; }       // she has just been put here
        desk.door = (std::min)(1.f, desk.door + dt);
    }
    bool seated() const override { return on_ && !night_; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        const int now = care::g_night.load();
        const float door[3] = {hinge_.p[0] + .1f, 1.35f, hinge_.p[2] + .46f}, stand[3] = {cell_.p[0] - .12f, 1.58f, cell_.p[2] - .03f}, sit[3] = {bunk_.p[0] - .75f, 1.16f, bunk_.p[2] + .16f};
        float a[3], b[3];
        lying(a, b);
        if (!night_) {
            const float k = len(0, 1.6f);
            const Mark w = mark_of("police_desk", "pd_wall");
            float c[3] = {a[0], a[1], a[2]}, d[3] = {b[0], b[1], b[2]};
            if (w.there) { world(w, .27f, -.14f, .82f, c); world(w, .25f, -.10f, 0, d); }
            for (int i = 0; i < 3; ++i) { from[i] = mix(mix(sit[i], a[i], k), c[i], wall_); look[i] = mix(mix(door[i], b[i], k), d[i], wall_); }
            return true;
        }
        if (now == care::Morning) {                         // up on an elbow
            const float k = len(.6f, 2.2f);
            for (int i = 0; i < 3; ++i) { from[i] = mix(a[i], sit[i], k); look[i] = mix(b[i], door[i], k); }
            return true;
        }
        const float s = len(4.2f, 6.2f), l = now == care::Asleep ? 1.f : tea_ ? ease((t_ - still_ - 3.2f) / 2.f) : 0.f;
        for (int i = 0; i < 3; ++i) { from[i] = mix(mix(stand[i], sit[i], s), a[i], l); look[i] = mix(door[i], b[i], l); }
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!on_ || !night_ || t_ < 8.2f || care::g_night.load() != care::Shut || (tea_ && t_ > still_ + 3.4f)) return;
        float hatch[3] = {hinge_.p[0] + .13f, 1.235f, hinge_.p[2] + .46f}, near_[3] = {bunk_.p[0] - 1.02f, .98f, bunk_.p[2] + .26f}, c[3];
        const float k = tea_ ? ease((t_ - still_) / .9f) : 0.f;
        for (int i = 0; i < 3; ++i) c[i] = mix(hatch[i], near_[i], k);
        add(e, extra(p.at, "pd_mug", c, 1.2f));
    }
};
// Whoever walks out without his things gets them all the same.
class Leaving final : public Thing {
public:
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override {
        if (care::g_night.load() == care::Tray && p.lara[2] > -1.0f) { care::g_night = care::Free; care::g_back = true; p.say("pd_forgot"); }
        p.music = "amb_station"; p.music_gain = .8f;          // the room as such, and now and then a voice from car 2
        p.music_p[0] = -1; p.music_p[1] = 2; p.music_p[2] = -6;
        if (!told_ && p.lara[2] < -6.9f && p.lara[0] < 3.3f && p.lara[0] > -5.6f) { told_ = true; p.say("pd_behind"); }      // round the counter: once is enough
        if ((next_ -= dt) > 0) return;
        next_ = 35 + 60 * p.unit();
        const Mark m = p.mark("pd_radio");
        if (m.there) p.sound("radio_police", m.p, .5f);
    }
private:
    float next_ = 12;
    bool told_ = false;
};

// ================================================================================================ casualty
struct {
    int day = -1, ticket = -1, now = 0, called = -1;        // her number; the one on the board; the one that has just been shown
    int stage = 0;
    float next = 9, bong = 9;
    int given = -999, biscuits = 0, treats = -1;            // the day she gave blood; what she is owed; the day somebody took pity
    float scare = 0;                                        // of the fish
    std::vector<int> line;                                  // numbers still to come before hers
} ward;

const Mark& tank() { static Mark m; if (!m.there) m = mark_of("casualty", "cs_tank"); return m; }
void casualty(int room, float hour, int, float seconds, std::vector<roomgl::Extra>& e) {
    clock(room, mark_of("casualty", "cs_clock"), hour, .150f, e);
    const Mark m = mark_of("casualty", "cs_tank"), air = mark_of("casualty", "cs_air");
    if (!m.there) return;
    static const struct { const char* n; float w, h, p, y, s; } fish[] = {{"cs_fish0", .31f, .47f, 0, .27f, 1.15f}, {"cs_fish1", .23f, .39f, 2, .38f, 1.f}, {"cs_fish2", .39f, .29f, 4, .16f, .9f},
        {"cs_fish1", .27f, .43f, 5, .31f, .78f}, {"cs_fish3", .17f, .61f, 1, .10f, .85f}};
    const float fright = ward.scare;
    for (const auto& f : fish) {
        const auto path = [&](float t, float* o) {
            o[0] = .53f * std::sin(t * f.w + f.p) * (.75f + .25f * std::sin(t * .13f + f.p));
            o[1] = f.y + .055f * std::sin(t * f.h + f.p * 2);
            o[2] = .115f * std::sin(t * f.w * 1.7f + f.p * 1.3f);
        };
        const float t = seconds + 6 * fright * fright;
        float a[3], b[3], w[3];
        path(t, a); path(t + .12f, b);
        world(m, a[0], a[1], a[2], w);
        const float dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2];
        add(e, extra(room, f.n, w, m.yaw + std::atan2(-dz, dx) + .16f * std::sin(t * 7 + f.p), 0, f.s, .5f * std::atan2(dy, std::hypot(dx, dz) + .01f)));
    }
    for (int i = 0; i < 9 && air.there; ++i) {               // from the stone in the corner
        const float t = std::fmod(seconds * .62f + float(i) / 9.f, 1.f);
        float w[3];
        world(air, .012f * std::sin(t * 17 + i), .02f + .49f * t, .012f * std::cos(t * 13 + i * 2), w);
        add(e, extra(room, "cs_bubble", w, 0, 0, .6f + .8f * t));
    }
}

// ---- the drum, the board, the call. This one lives as long as she is in the room
void digits(cabinet::Pic& o, int n) {                       // seven strokes a figure, red
    static const uint8_t on[10] = {0x77, 0x24, 0x5D, 0x6D, 0x2E, 0x6B, 0x7B, 0x25, 0x7F, 0x6F};
    o.clear(cabinet::rgb(22, 8, 8));
    for (int k = 0; k < 2; ++k) {
        const int d = k ? n % 10 : n / 10 % 10, x = 8 + k * 42;
        const int seg[7][4] = {{4, 4, 28, 9}, {2, 7, 7, 27}, {25, 7, 30, 27}, {4, 25, 28, 30}, {2, 28, 7, 48}, {25, 28, 30, 48}, {4, 46, 28, 51}};
        for (int i = 0; i < 7; ++i) o.rect(x + seg[i][0], seg[i][1] + 2, x + seg[i][2], seg[i][3] + 2, on[d] >> i & 1 ? cabinet::rgb(255, 52, 36) : cabinet::rgb(46, 12, 12));
    }
}
class Ticket final : public Thing {
    Mark drum_, board_;
    float t_ = 9;
    void find(Play& p) {
        if (!drum_.there) { drum_ = p.mark("cs_drum"); board_ = p.mark("cs_number"); }
        if (ward.day != p.day) { ward.day = p.day; ward.ticket = -1; ward.now = 21 + p.day * 13 % 60; ward.line.clear(); ward.stage = 0; ward.next = 30; }
    }
public:
    void begin(Play& p) override {
        find(p);
        t_ = 9;
        if (!drum_.there) return;
        if (ward.ticket >= 0) { p.say(ward.now == ward.ticket ? "cs_called" : "cs_have", std::to_wstring(ward.ticket)); return; }
        t_ = 0;
        ward.ticket = (ward.now + 3) % 100;
        const int odd = (ward.now + 61) % 100;               // somebody who has been here since Tuesday
        ward.line = {(ward.now + 1) % 100, odd, (ward.now + 2) % 100, ward.ticket};
        ward.stage = 0;
        ward.next = 9;
        p.sound("cs_ticket", drum_.p, .9f);
        p.say("cs_ticket", std::to_wstring(ward.ticket));
    }
    bool step(Play&, bool, uint32_t, uint32_t fresh, float dt) override { return (t_ += dt) < 2.2f && !(fresh & WALK); }
    void idle(Play& p, float dt) override { find(p); t_ = 9; go_on(p, dt); }
    void go_on(Play& p, float dt) {
        ward.bong += dt;
        if ((ward.next -= dt) > 0) return;
        if (ward.ticket < 0) { ward.next = 45 + 30 * p.unit(); ward.now = (ward.now + 1) % 100; }
        else if (!ward.line.empty()) {
            ward.now = ward.line.front();
            ward.line.erase(ward.line.begin());
            ward.next = ward.line.empty() ? 40.f : 7.5f + 3 * p.unit();
            if (ward.now == ward.ticket) p.say("cs_yours", std::to_wstring(ward.ticket));
            else if (++ward.stage == 2) p.say("cs_odd", std::to_wstring(ward.now));
        } else { ward.next = 40; if (ward.now == ward.ticket) p.say("cs_again", std::to_wstring(ward.ticket)); }
        ward.bong = 0;
        if (board_.there) p.sound("cs_bong", board_.p, .9f);
    }
    bool view(float* from, float* look) override {
        if (t_ >= 2.2f || !drum_.there) return false;
        const float k = ease(t_ / .8f);
        world(drum_, .05f, mix(.62f, .42f, k), mix(1.0f, .62f, k), from);
        world(drum_, 0, .06f, .06f, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        if (!board_.there) return;
        static cabinet::Pic o(90, 56);
        static int of = -1;
        const int n = ward.bong < 1.4f && std::fmod(ward.bong, .36f) > .24f ? 100 + ward.now : ward.now;      // it winks when it changes
        if (of != n) { of = n; if (n >= 100) o.clear(cabinet::rgb(22, 8, 8)); else digits(o, n); }
        const int id = canvas("cs_led", 90, 56, o.px, uint64_t(of) + 1);
        if (id < 0) return;
        roomgl::Screen q = flat(p.at, id, board_, .50f, .311f);
        q.glow = 1.5f; q.rough = .3f;
        s.push_back(q);
    }
};

// ---- an orange chair with a view of the number
class Wait final : public Thing {
    Mark seat_, board_, tube_;
    float t_ = 0, next_ = 6;
    int line_ = 0;
    bool on_ = false;
    void remark(Play& p) { p.say(key("cs_wait", (line_++ + p.day) % 9)); next_ = 11 + 5 * p.unit(); }
public:
    void begin(Play& p) override {
        seat_ = p.mark("cs_seat"); board_ = p.mark("cs_number"); tube_ = p.mark("cs_tube");
        on_ = seat_.there && board_.there;
        t_ = 0; next_ = 9;
        p.sound("room_chair", seat_.p, .7f);
        p.say(ward.ticket < 0 ? "cs_sit_none" : ward.now == ward.ticket ? "cs_called" : "cs_sit", std::to_wstring((std::max)(0, ward.ticket)));
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t, float dt) override {
        t_ += dt;
        next_ -= dt;
        if ((pressed && t_ > .6f) || (next_ <= 0 && ward.bong > 3 && ward.next > 3)) remark(p);
        if (ward.now == ward.ticket && ward.bong > 4.5f && ward.bong < 5.f && t_ > 6) on_ = false;       // up she gets
        return on_;
    }
    void idle(Play&, float) override { on_ = false; }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        world(seat_, 0, .74f + std::sin(t_ * .5f) * .010f, .06f, from);
        const float tv = ward.bong < 4 ? 0.f : ease((std::sin(t_ * .19f) - .2f) * 3);        // when it bongs, everybody looks
        for (int i = 0; i < 3; ++i) look[i] = mix(board_.p[i] - (i == 1 ? .75f : 0.f), tube_.there ? tube_.p[i] : board_.p[i], tv);
        look[0] += std::sin(t_ * .13f) * .3f;
        return true;
    }
};

// ---- cubicle 2
class Treat final : public Thing {
    Mark couch_;
    float t_ = 9;
    int line_ = 0;
    bool hurt_ = false, on_ = false;
public:
    void begin(Play& p) override {
        couch_ = p.mark("cs_couch");
        on_ = false;
        if (!couch_.there) return;
        if (ward.ticket < 0) { p.say(key("cs_noticket", line_++ % 3)); return; }
        if (ward.now != ward.ticket) { p.say("cs_notyet", std::to_wstring(ward.now)); return; }
        on_ = true; t_ = 0;
        hurt_ = health() < 960;
        ward.ticket = -1;
        ward.next = 25;
        p.sound("hit_cloth", couch_.p, .6f);
        p.say(hurt_ ? "cs_treat_1" : "cs_well_1");
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        if (!on_) return false;
        const float was = t_;
        t_ += dt;
        const auto at = [&](float s) { return was < s && t_ >= s; };
        if (at(4.5f)) { p.sound("curtain", couch_.p, .8f); p.say(hurt_ ? "cs_treat_2" : "cs_well_2"); }
        if (hurt_ && t_ > 4.5f) mend(int(1000 * dt / 7.f) + 1);
        if (hurt_ && at(9.5f)) { p.sound("paper_bag", couch_.p, .5f); p.say(key("cs_plaster", (p.day + line_++) % 3)); }
        if (t_ > (hurt_ ? 13.5f : 8.5f) || (t_ > 5 && (fresh & WALK))) { if (hurt_) mend(1000); on_ = false; }       // whoever leaves early is mended as well
        return on_;
    }
    void idle(Play&, float) override { on_ = false; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        const float k = ease(t_ / 1.5f), up = ease((t_ - 5.f) / 1.4f) * (1 - ease((t_ - 9.f) / 1.2f));       // she sits on the edge; then she is told to look at the ceiling
        world(couch_, .05f, mix(.86f, .60f, k), mix(1.5f, .62f, k), from);
        float a[3], b[3];
        world(couch_, .75f, .72f, 3.6f, a); world(couch_, -.2f, 2.0f, 1.9f, b);
        for (int i = 0; i < 3; ++i) look[i] = mix(a[i], b[i], up);
        look[0] += .2f * std::sin(t_ * .4f);
        return true;
    }
};

// ---- the visitors' bed
class Visit final : public Thing {
    Mark bed_, side_;
    float t_ = 0;
    int stage_ = 0, line_ = 0;
    uint32_t who_ = ~0u;
    bool on_ = false;
public:
    void begin(Play& p) override {
        bed_ = p.mark("cs_bed"); side_ = p.mark("cs_bedside");
        std::wstring name, what;
        {
            const std::lock_guard<std::mutex> hold(care::g_gate);
            who_ = care::g_patient.load();
            name = care::g_name;
#ifdef CARE_ALONE
            what = care::g_hurt[0];
#else
            what = care::g_hurt[quest_in_korean() ? 1 : 0];
#endif
        }
        on_ = false;
        if (!bed_.there || !side_.there) return;
        if (who_ == ~0u) { p.say(key("cs_nobody", line_++ % 3)); return; }
        on_ = true; t_ = 0; stage_ = 0;
        p.sound("room_chair", side_.p, .7f);
        p.say("cs_visit_1", name);
        if (!what.empty()) p.say("cs_visit_2", what);
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t, float dt) override {
        t_ += dt;
        if (on_ && pressed && t_ > 1.2f) {
            t_ = 1;
            if (stage_ == 0) care::g_visited = who_;
            if (stage_ < 3) p.say(key("cs_sitby", (stage_ + p.day) % 5)); else { p.say("cs_visit_end"); on_ = false; }
            ++stage_;
        }
        return on_;
    }
    void idle(Play&, float) override { on_ = false; }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        world(side_, 0, 1.18f + std::sin(t_ * .5f) * .008f, 0, from);
        world(bed_, .10f, .16f, .30f, look);
        return true;
    }
};

// ---- one arm, one cup
class Blood final : public Thing {
    Mark chair_, table_;
    float t_ = 0;
    bool on_ = false;
public:
    void begin(Play& p) override {
        chair_ = p.mark("cs_donor"); table_ = p.mark("cs_table");
        on_ = false;
        if (!chair_.there) return;
        if (p.day - ward.given < 84 && ward.given >= 0 && p.day >= ward.given) { p.say(p.day == ward.given ? "cs_bled_today" : "cs_bled"); return; }
        if (health() < 350) { p.say("cs_pale"); return; }
        on_ = true; t_ = 0;
        p.sound("hit_cloth", chair_.p, .7f);
        p.say("cs_blood_1");
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        if (!on_) return false;
        const float was = t_;
        t_ += dt;
        const auto at = [&](float s) { return was < s && t_ >= s; };
        if (at(5.5f)) p.say("cs_blood_2");
        if (at(11.f)) p.say("cs_blood_3");
        if (t_ > 3 && (fresh & WALK)) { p.say("cs_blood_off"); on_ = false; }
        if (t_ > 16) {
            ward.given = p.day; ward.biscuits = 2;
            mend(-40);                                      // two biscuits' worth
            p.say("cs_blood_4");
            on_ = false;
        }
        return on_;
    }
    void idle(Play&, float) override { on_ = false; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        const float k = ease(t_ / 2.f), over = ease((t_ - 5.6f) / 1.4f) * (1 - ease((t_ - 9.5f) / 1.4f)), tea = ease((t_ - 12.f) / 1.6f);
        const float s = std::sin(t_ * .5f) * .010f, z = chair_.p[2];
        from[0] = chair_.p[0]; from[1] = mix(1.50f, 1.22f, k) + s; from[2] = mix(z + .7f, z - .10f, k);
        const float up[3] = {chair_.p[0], 2.94f, z + 1.1f}, bag[3] = {chair_.p[0] - .9f, .5f, z + .75f};
        for (int i = 0; i < 3; ++i) look[i] = mix(mix(up[i], bag[i], over), table_.there ? table_.p[i] + (i == 1 ? .1f : 0) : up[i], tea);
        return true;
    }
};
class Biscuit final : public Thing {
    Mark plate_;
    float t_ = 9;
    int line_ = 0;
public:
    void begin(Play& p) override {
        plate_ = p.mark("cs_plate");
        t_ = 9;
        if (!plate_.there) return;
        if (ward.biscuits > 0) { --ward.biscuits; p.say(ward.biscuits ? "cs_biscuit_1" : "cs_biscuit_2"); }
        else if (ward.treats != p.day) { ward.treats = p.day; p.say("cs_biscuit_pity"); }
        else { p.say(key("cs_biscuit_no", line_++ % 2)); return; }
        t_ = 0;
        p.sound("plates", plate_.p, .5f);
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        const float was = t_;
        t_ += dt;
        if (was < 1.3f && t_ >= 1.3f) { p.sound("chip_crunch", plate_.p, .7f); mend(20); }
        return t_ < 2.2f && !(fresh & WALK);
    }
    void idle(Play&, float) override { t_ = 9; }
    bool view(float* from, float* look) override {
        if (t_ >= 2.2f) return false;
        const float k = ease(t_ / .7f);
        from[0] = plate_.p[0] - .18f; from[1] = plate_.p[1] + mix(.78f, .52f, k); from[2] = plate_.p[2] + mix(.78f, .48f, k);
        for (int i = 0; i < 3; ++i) look[i] = plate_.p[i];
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (t_ < .4f || t_ > 1.5f) return;
        const float k = ease((t_ - .4f) / .9f);
        const float c[3] = {plate_.p[0] + mix(.0f, -.14f, k), plate_.p[1] + mix(.024f, .44f, k), plate_.p[2] + mix(.0f, .40f, k)};
        add(e, extra(p.at, "cs_biscuit", c, .4f, 1.1f * k));
    }
};

// ---- HOT DRINKS
class Vend final : public Thing {
    Mark nozzle_, coin_;
    float t_ = 99;
    int which_ = -1, cups_ = 0;
    bool stuck_ = false, there_ = false;
public:
    void begin(Play& p) override {
        nozzle_ = p.mark("cs_nozzle"); coin_ = p.mark("cs_coin");
        t_ = 99;
        if (!nozzle_.there) return;
        t_ = 0; there_ = false;
        which_ = (which_ + 1 + (cups_ == 0 ? p.day : 0)) % 6;
        stuck_ = ++cups_ % 3 == 2;                          // the second, the fifth
        p.sound("cs_coin", coin_.p, .9f);
        p.say(key("cs_vend", which_));
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        if (t_ > 50) return false;
        const float was = t_;
        t_ += dt;
        const auto at = [&](float s) { return was < s && t_ >= s; };
        if (stuck_) {
            if (at(1.6f)) p.say("cs_stuck");
            if ((t_ > 2.f && pressed) || at(9.f)) { stuck_ = false; t_ = 1.2f; p.sound("cs_thump", nozzle_.p, 1); return true; }
            return !(fresh & WALK);
        }
        if (at(1.5f)) { there_ = true; p.sound("cs_cup", nozzle_.p, .9f); }
        if (at(2.0f)) p.sound("cs_pour", nozzle_.p, .8f);
        if (at(6.2f)) p.say(key("cs_taste", which_));
        if (at(7.4f)) { p.sound("tea_sip", nozzle_.p, .8f); mend(10); }
        if (t_ > 8.6f || (t_ > 5.4f && (fresh & WALK))) { there_ = false; t_ = 99; return false; }
        return true;
    }
    void idle(Play&, float) override { t_ = 99; there_ = false; }
    bool view(float* from, float* look) override {
        if (t_ > 50) return false;
        const float k = ease(t_ / 1.0f), d = stuck_ ? 0.f : ease((t_ - 5.4f) / 1.2f);
        world(nozzle_, .10f, mix(1.10f, .42f, k), mix(1.15f, .62f, k), from);
        world(nozzle_, 0, mix(.75f, .08f, k) + .28f * d, 0, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!there_ || t_ > 50) return;
        float c[3];
        const float lift = ease((t_ - 5.4f) / 1.2f);
        world(nozzle_, .07f * lift, .001f + .34f * lift, .02f + .34f * lift, c);
        add(e, extra(p.at, t_ < 3.4f ? "cs_cup" : which_ == 3 ? "cs_tea" : which_ == 5 ? "cs_water" : "cs_soup", c, nozzle_.yaw, -.35f * ease((t_ - 7.f) / .5f)));
        if (t_ > 2.05f && t_ < 5.f) { world(nozzle_, 0, .150f, .02f, c); add(e, extra(p.at, "cs_stream", c, nozzle_.yaw)); }
    }
};

// ---- at the glass
class Fish final : public Thing {
    float t_ = 0, look_[3] = {};
    int line_ = 0;
    bool on_ = false;
public:
    void begin(Play& p) override { on_ = tank().there; t_ = 0; line_ = 0; p.say("cs_fish_0"); }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        ward.scare = (std::max)(0.f, ward.scare - dt * .45f);
        if (fresh & WALK) on_ = false;
        if (pressed && t_ > .5f) {                          // it says do not tap
            ward.scare = 1;
            p.sound("cs_tap", tank().p, .8f);
            p.say(key("cs_fish_", 1 + line_++ % 4));
        }
        return on_;
    }
    void idle(Play& p, float dt) override {
        on_ = false;
        ward.scare = (std::max)(0.f, ward.scare - dt * .45f);
        beat_ += dt;
        if (beat_ > 2.9f && tank().there) { beat_ = 0; p.sound("cs_pump", tank().p, .5f); }
    }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        world(tank(), .16f * std::sin(t_ * .21f), .30f, mix(1.05f, .66f, ease(t_ / 1.4f)), from);
        world(tank(), .10f * std::sin(t_ * .17f + 1), .25f, 0, look);
        return true;
    }
private:
    float beat_ = 0;
};

// ---- films on the light box: a hand, an ankle, and what the children's corner sent in
class Films final : public Thing {
    Mark box_;
    float t_ = 0;
    int at_ = 0;
    bool on_ = false;
    int film() const { static const int all[] = {2, 3, 0, 1}; return all[at_ % 4]; }
public:
    void begin(Play& p) override { box_ = p.mark("cs_film"); on_ = box_.there; t_ = 0; at_ = 0; p.say(key("cs_film", film())); }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (fresh & (FWD | BACK)) on_ = false;
        const int go = (pressed && t_ > .4f) || (fresh & RIGHT) ? 1 : fresh & LEFT ? 3 : 0;
        if (go && on_) { at_ = (at_ + go) % 4; t_ = .5f; p.sound("cs_film", box_.p, .8f); p.say(key("cs_film", film())); }
        return on_;
    }
    void idle(Play& p, float) override { on_ = false; if (!box_.there) box_ = p.mark("cs_film"); }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        const float k = ease(t_ / 1.2f);
        world(box_, -.16f, .02f, mix(1.05f, .74f, k), from); world(box_, -.14f, 0, 0, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        const int id = box_.there ? picture(key("cs_film", film())) : -1;
        if (id < 0) return;
        const float in = on_ && t_ > .5f && t_ < .8f ? (.8f - t_) * .2f : 0.f;       // it slides up into its clips
        roomgl::Screen q = flat(p.at, id, box_, .40f, .50f);
        q.o[1] -= in; q.glow = 1.1f; q.rough = .2f;
        s.push_back(q);
    }
};

// ---- the television nobody here has the knob of: no sound, and the wrong subtitles
class Telly final : public Thing {
    Mark tube_;
    float t_ = 0, beat_ = 0;
    static void scene(cabinet::Pic& o, int n, int f) {
        using namespace cabinet;
        const auto words = [&](const char* s) { o.rect(0, 100, 160, 118, BLACK); middle(o, 105, s, YELLOW); };
        if (n == 0) {                                       // the forecast: a man, a map, one cloud too many
            for (int y = 0; y < 120; ++y) o.rect(0, y, 160, y + 1, cabinet::mix(rgb(40, 90, 150), rgb(20, 50, 100), float(y) / 120));
            o.disc(104, 40, 22, rgb(90, 160, 90)); o.disc(112, 66, 16, rgb(90, 160, 90)); o.disc(96, 82, 9, rgb(90, 160, 90));
            for (int i = 0; i < 3; ++i) { const float x = 80.f + 22 * float(i) + float(f % 8); o.disc(x, 34.f + 18 * float(i % 2), 8, WHITE); o.disc(x + 9, 37.f + 18 * float(i % 2), 6, GREY); }
            o.rect(26, 52, 46, 120, rgb(60, 60, 76)); o.disc(36, 42, 10, rgb(230, 180, 140)); o.rect(46, 62, 66 + f % 3 * 2, 67, rgb(60, 60, 76));
            words("[ LAUGHTER ]");
        } else if (n == 1) {                                // snooker
            o.clear(rgb(20, 16, 18));
            o.rect(12, 20, 148, 92, rgb(96, 52, 28)); o.rect(18, 26, 142, 86, rgb(24, 120, 66));
            static const uint32_t c[] = {RED, RED, RED, YELLOW, PINK, rgb(40, 60, 190), BLACK};
            for (int i = 0; i < 7; ++i) o.disc(90.f + 9 * float(i % 4), 40.f + 12 * float(i / 4) + float(i % 3) * 5, 3.4f, c[i]);
            o.disc(38.f + 5 * float((std::min)(f, 8)), 58, 3.4f, WHITE);
            o.line(4, 62, 30.f + float(f < 2 ? f * 3 : 0), 59, rgb(220, 180, 110));
            words("- AND I LOVED HIM.");
        } else if (n == 2) {                                // gardening
            for (int y = 0; y < 120; ++y) o.rect(0, y, 160, y + 1, y < 50 ? rgb(150, 190, 220) : rgb(90, 66, 44));
            for (int i = 0; i < 8; ++i) { o.rect(10 + i * 19, 48 - i % 3 * 4, 13 + i * 19, 74, rgb(40, 120, 50)); o.disc(11.f + 19 * float(i), 46.f - float(i % 3 * 4), 6, GREEN); }
            o.disc(120 - float(f), 82, 5, rgb(120, 90, 60)); o.disc(127 - float(f), 84, 4, rgb(150, 116, 80));
            words("SLUGS: YOUR LETTERS");
        } else {                                            // the page with the clock
            o.clear(BLACK);
            for (int i = 0; i < 8; ++i) { static const uint32_t c[] = {WHITE, YELLOW, CYAN, GREEN, PINK, RED, rgb(40, 60, 220), BLACK}; o.rect(i * 20, 0, i * 20 + 20, 74, c[i]); }
            o.disc(80, 56, 34, rgb(30, 34, 44)); middle(o, 50, "MERE", WHITE, 2);
            words("BACK SOON. SO WE SAID.");
        }
    }
public:
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override {
        t_ += dt;
        if (!tube_.there) tube_ = p.mark("cs_tube");
        p.music = "amb_ward"; p.music_gain = .8f;             // the house as such; and a machine by the third bed that has nothing to report
        p.music_p[0] = 0; p.music_p[1] = 2; p.music_p[2] = -9;
        if ((beat_ += dt) < .833f) return;
        beat_ = 0;
        const Mark m = p.mark("cs_bed");
        if (m.there && std::hypot(p.lara[0] - m.p[0], p.lara[2] - m.p[2]) < 6) p.sound("monitor_beep", m.p, .35f);
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        if (!tube_.there) return;
        static cabinet::Pic o(160, 120);
        static int of = -1;
        const int f = int(t_ * 2.5f) % 100, n = f / 25;      // ten seconds each
        if (of != f) { of = f; scene(o, n, f % 25); }
        const int id = canvas("cs_tv", 160, 120, o.px, uint64_t(of) + 1);
        if (id < 0) return;
        Mark m = tube_;
        world(tube_, -.03f, -.01f, -.010f, m.p);
        roomgl::Screen q = flat(p.at, id, m, .45f, .385f);
        q.glow = 1.f; q.rough = .35f; q.tube = true;
        s.push_back(q);
    }
};

// ================================================================================================ words; who makes what
class Told final : public Thing {
    std::string key_;
    int n_, k_ = 0;
    const char* sound_;
    float p_[3], t_ = 0;
public:
    Told(const char* k, int n, const char* sound, const float* p) : key_(k), n_(n), sound_(sound) { memcpy(p_, p, 12); }
    void begin(Play& p) override { t_ = 0; p.say(key(key_.c_str(), (k_++ + p.day) % n_)); if (sound_) p.sound(sound_, p_, .7f); }
    bool step(Play&, bool, uint32_t, uint32_t, float dt) override { return (t_ += dt) < .3f; }
};

std::unique_ptr<Thing> make_care(const std::string& what, const float* p) {
    const auto is = [&](const char* s) { return what == s; };
    if (is("pd_lost")) return std::make_unique<Shelf>();
    if (is("pd_board")) return std::make_unique<Wanted>();
    if (is("pd_drop")) return std::make_unique<Drop>();
    if (is("pd_hand")) return std::make_unique<Counter>();
    if (is("pd_bellpush")) return std::make_unique<Bell>();
    if (is("pd_cot")) return std::make_unique<Cell>();
    if (is("pd_leaving")) return std::make_unique<Leaving>();
    if (is("pd_kell")) return std::make_unique<Told>("pd_kell", 6, nullptr, p);
    if (is("cs_ticket")) return std::make_unique<Ticket>();
    if (is("cs_wait")) return std::make_unique<Wait>();
    if (is("cs_treat")) return std::make_unique<Treat>();
    if (is("cs_visit")) return std::make_unique<Visit>();
    if (is("cs_blood")) return std::make_unique<Blood>();
    if (is("cs_biscuit")) return std::make_unique<Biscuit>();
    if (is("cs_vend")) return std::make_unique<Vend>();
    if (is("cs_fish")) return std::make_unique<Fish>();
    if (is("cs_films")) return std::make_unique<Films>();
    if (is("cs_telly")) return std::make_unique<Telly>();
    if (is("cs_boots")) return std::make_unique<Told>("cs_boots", 3, "cs_snore", p);
    if (is("cs_talk")) return std::make_unique<Told>("cs_talk", 6, nullptr, p);
    return nullptr;
}
const Registered r1("pd_", make_care), r2("cs_", make_care);
const Dressed d1("police_desk", police), d2("casualty", casualty);
}
} } }
