// See city_rooms_play.h. Here: what the public houses offer, and what several places share.
#include "city_rooms_play.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

#include "almanac.h"
#include "common.h"
#include "game_tr1.h"

namespace trmod { namespace city { namespace play {
namespace {
struct Known {
    std::map<std::string, int> picture, model;
    std::map<std::string, std::map<std::string, Mark>> marks, uses;  // by room
} known;
std::mutex known_gate;
std::vector<std::pair<std::string, Maker>>& makers() { static std::vector<std::pair<std::string, Maker>> m; return m; }
void turned(float yaw, float x, float z, float* out) { out[0] = x * std::cos(yaw) + z * std::sin(yaw); out[1] = z * std::cos(yaw) - x * std::sin(yaw); }
std::wstring money(int pence) {
    wchar_t s[24];
    if (pence < 100) swprintf_s(s, L"%dp", pence); else swprintf_s(s, L"\u00a3%d.%02d", pence / 100, pence % 100);
    return s;
}
}
Registered::Registered(const char* prefix, Maker m) { makers().push_back({prefix, m}); }
namespace { std::map<std::string, Dress>& dresses() { static std::map<std::string, Dress> m; return m; } }
Dressed::Dressed(const char* room, Dress f) { dresses()[room] = f; }
void dress(int room, const std::string& name, float hour, int day, float seconds, std::vector<roomgl::Extra>& out) {
    const auto i = dresses().find(name);
    if (i == dresses().end()) return;
    const size_t was = out.size();
    i->second(room, hour, day, seconds, out);
    if (out.size() > was + 60) out.resize(was + 60);
    for (size_t k = was; k < out.size(); ++k) out[k].room = room;
    out.erase(std::remove_if(out.begin() + ptrdiff_t(was), out.end(), [](const roomgl::Extra& e) { return e.model < 0; }), out.end());
}

void open(const std::map<std::string, int>& pictures, const rooms::File& file) {
    const std::lock_guard<std::mutex> hold(known_gate);
    known = Known();
    known.picture = pictures;
    size_t nm, np, nu;
    const auto* m = file.get<rooms::Model>("MODL", nm);
    for (size_t i = 0; i < nm; ++i) known.model[std::string(m[i].name, strnlen(m[i].name, 16))] = int(i);
    const auto* plan = file.get<rooms::Plan>("PLAN", np);
    const auto* use = file.get<rooms::Use>("USES", nu);
    for (size_t i = 0; i < np; ++i)
        for (uint32_t k = 0; k < plan[i].uses[1]; ++k) {
            const auto& u = use[plan[i].uses[0] + k];
            Mark q;
            memcpy(q.p, u.p, sizeof q.p);
            if (u.reach > -500) {                           // the others are marks: their yaw hides behind the reach
                known.uses[std::string(plan[i].name, strnlen(plan[i].name, 16))][std::string(u.name, strnlen(u.name, 16))] = q;
                continue;
            }
            q.yaw = (-1000.f - u.reach) * .01745329f;
            q.there = true;
            known.marks[std::string(plan[i].name, strnlen(plan[i].name, 16))][std::string(u.name, strnlen(u.name, 16))] = q;
        }
}
namespace { void forget(); }
void close() { const std::lock_guard<std::mutex> hold(known_gate); known = Known(); forget(); }
namespace {
struct Sheet { int id = -1, w = 0, h = 0; uint64_t stamp = 0; bool fresh = false; std::vector<uint32_t> px; };
std::map<std::string, Sheet> sheets;
void forget() { sheets.clear(); }
}
int canvas(const std::string& name, int w, int h, const std::vector<uint32_t>& rgba, uint64_t stamp) {
    const std::lock_guard<std::mutex> hold(known_gate);
    Sheet& s = sheets[name];
    if (rgba.size() >= size_t(w) * h && (s.stamp != stamp || s.w != w || s.h != h || s.px.empty())) {
        if (s.w != w || s.h != h) s.id = -1;
        s.w = w; s.h = h; s.stamp = stamp; s.fresh = true;
        s.px.assign(rgba.begin(), rgba.begin() + ptrdiff_t(w) * h);
    }
    return s.id;
}
void paint(double) {
    const std::lock_guard<std::mutex> hold(known_gate);
    for (auto& q : sheets) {
        Sheet& s = q.second;
        if (!s.fresh) continue;
        if (s.id < 0) s.id = roomgl::picture(s.w, s.h);
        roomgl::repaint(s.id, s.px.data());
        s.fresh = false;
    }
}
int picture(const std::string& name) {
    const std::lock_guard<std::mutex> hold(known_gate);
    const auto i = known.picture.find(name);
    return i == known.picture.end() ? -1 : i->second;
}
int model(const std::string& name) {
    const std::lock_guard<std::mutex> hold(known_gate);
    const auto i = known.model.find(name);
    return i == known.model.end() ? -1 : i->second;
}

// ------------------------------------------------------------------------------------------------ one at a time
Mark Play::mark(const std::string& n) const { return mark_of(name, n); }
Mark mark_of(const std::string& room, const std::string& n) {
    const std::lock_guard<std::mutex> hold(known_gate);
    const auto r = known.marks.find(room);
    if (r == known.marks.end()) return {};
    const auto i = r->second.find(n);
    return i == r->second.end() ? Mark() : i->second;
}
void shut_cards(int room, const std::string& name, std::vector<roomgl::Extra>& out) {
    std::vector<std::pair<std::string, Mark>> cards;
    {
        const std::lock_guard<std::mutex> hold(known_gate);
        const auto r = known.marks.find(name);
        if (r != known.marks.end()) for (auto i = r->second.lower_bound("shut_"); i != r->second.end() && !i->first.compare(0, 5, "shut_"); ++i) cards.push_back(*i);
    }
    for (const auto& c : cards) {
        roomgl::Extra e;
        e.room = room; e.model = model(c.first); e.tint = 0xFFFFFFFF; e.scale = 1;
        memcpy(e.p, c.second.p, sizeof e.p);
        e.q[1] = std::sin(c.second.yaw * .5f); e.q[3] = std::cos(c.second.yaw * .5f);
        if (e.model >= 0) out.push_back(e);
    }
}
void Play::enter(int room, const std::string& name_) {
    stop();
    music.clear(); music_gain = 1;
    thing_.clear();
    at = room;
    name = name_;
    const std::lock_guard<std::mutex> hold(known_gate);
    const auto u = known.uses.find(name_);
    if (u != known.uses.end()) for (const auto& q : u->second) if (auto t = make(q.first, q.second.p)) thing_[q.first] = std::move(t);
}
void Play::stop() { now_ = nullptr; hush = 0; lens = 1; }         // what a juke box plays goes on
bool Play::seated() const { return now_ && now_->seated(); }
bool Play::start(const std::string& what, const float* p) {
    auto& t = thing_[what];
    if (!t) t = make(what, p);
    if (!t) return false;
    now_ = t.get();
    now_->begin(*this);
    return true;
}
void Play::step(bool pressed, uint32_t keys, uint32_t fresh, float dt) {
    music.clear(); music_gain = 1; hush = 0; lens = 1; hints.clear();
    for (auto& t : thing_) if (t.second && t.second.get() != now_) t.second->idle(*this, dt);
    if (!now_) return;
    if (now_->seated() && (fresh & 15u)) { stop(); return; }
    if (!now_->step(*this, pressed, keys, fresh, dt)) stop();
}
bool Play::view(float* from, float* look) const { return now_ && now_->view(from, look); }
void Play::show(std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>& s) { for (auto& t : thing_) if (t.second) t.second->show(*this, e, s); }
bool Play::page(std::vector<uint32_t>& rgba, int& w, int& h, uint64_t& of) { return now_ && now_->page(rgba, w, h, of); }

namespace {
// ------------------------------------------------------------------------------------------------ Lucky Tide
class Fruit final : public Thing {
    float turn_[3] = {.0f, .125f * 3, .125f * 6}, left_ = 0, flash_ = 0;
    int stop_[3] = {}, done_ = 3;
    Mark reel_[3];
    std::string which_;
public:
    explicit Fruit(std::string which) : which_(std::move(which)) {}
    void begin(Play& p) override {
        for (int i = 0; i < 3; ++i) reel_[i] = p.mark("reel" + std::to_string(i));
        // Seventy-four pence of every pound, as the glass says.
        const float r = p.unit();
        const int same = r < .004f ? 7 : r < .02f ? 1 : r < .05f ? 0 : r < .09f ? 6 : r < .14f ? 5 : -1;
        for (int i = 0; i < 3; ++i) stop_[i] = same >= 0 ? same : int(p.unit() * 7.999f);
        if (same < 0 && stop_[0] == stop_[1] && stop_[1] == stop_[2]) stop_[2] = (stop_[2] + 3) % 8;
        left_ = 2.6f; done_ = 0; flash_ = 0;
        p.sound("coin_in", reel_[1].p, .9f);
        p.sound("fruit_spin", reel_[1].p, .9f);
    }
    bool step(Play& p, bool, uint32_t, uint32_t, float dt) override {
        left_ -= dt;
        for (int i = 0; i < 3; ++i) {
            const float until = 1.1f - i * .55f;            // the first one stops first
            if (left_ > until) turn_[i] += dt * 2.3f;
            else if (done_ == i) {
                turn_[i] = stop_[i] * .125f;
                ++done_;
                p.sound("fruit_stop", reel_[i].p, .9f);
            }
        }
        if (left_ > -1.1f) return true;
        const int k = stop_[0];
        if (stop_[1] != k || stop_[2] != k) { p.say("fruit_none"); return false; }
        static const int pays[8] = {240, 400, 80, 80, 80, 120, 160, 1000};
        const int won = pays[k];
        p.sound("fruit_pay", reel_[1].p, 1);
        flash_ = 6;
        if (won == 1000) p.say("fruit_jack"); else p.say("fruit_win", money(won));
        return false;
    }
    void idle(Play& p, float dt) override {
        flash_ = (std::max)(0.f, flash_ - dt);
        if (!reel_[0].there) for (int i = 0; i < 3; ++i) reel_[i] = p.mark("reel" + std::to_string(i));
    }
    bool view(float* from, float* look) override {
        if (!reel_[1].there) return false;
        float d[2];
        turned(reel_[1].yaw, 0, 1, d);
        for (int i = 0; i < 3; ++i) look[i] = reel_[1].p[i];
        look[1] += .10f;
        from[0] = reel_[1].p[0] + d[0] * .92f; from[1] = reel_[1].p[1] + .32f; from[2] = reel_[1].p[2] + d[1] * .92f;
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        const int pic = picture("reel");
        for (int i = 0; i < 3 && pic >= 0; ++i) {
            if (!reel_[i].there) continue;
            const float w = .100f, h = .132f, cs = std::cos(reel_[i].yaw), sn = std::sin(reel_[i].yaw);
            roomgl::Screen c;
            c.room = p.at; c.picture = pic;
            const float x = -w * .5f;
            c.o[0] = reel_[i].p[0] + x * cs; c.o[1] = reel_[i].p[1] - h * .5f; c.o[2] = reel_[i].p[2] - x * sn;
            c.u[0] = w * cs; c.u[1] = 0; c.u[2] = -w * sn;
            c.v[0] = 0; c.v[1] = h; c.v[2] = 0;
            const float t = turn_[i] - std::floor(turn_[i]);
            c.t0 = t - .02f; c.t1 = t + .145f; c.s0 = 0; c.s1 = 1;
            c.glow = .55f + (flash_ > 0 && std::fmod(flash_, .4f) < .2f ? .8f : 0.f);
            c.rough = .2f;
            s.push_back(c);
        }
    }
};

// ------------------------------------------------------------------------------------------------ a seat with a view
class Seat_ final : public Thing {
    float p_[3], look_[3];
    float t_ = 0;
public:
    Seat_(const float* p, const float* look) { memcpy(p_, p, 12); memcpy(look_, look, 12); }
    void begin(Play& p) override { t_ = 0; p.sound("room_chair", p_, .8f); }
    bool step(Play&, bool, uint32_t, uint32_t, float dt) override { t_ += dt; return true; }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        const float s = std::sin(t_ * .5f) * .012f, r = std::sin(t_ * .13f) * .5f;       // she breathes, and looks about
        for (int i = 0; i < 3; ++i) { from[i] = p_[i]; look[i] = look_[i]; }
        from[1] += s; look[0] += r; look[1] += s;
        return true;
    }
};

// ------------------------------------------------------------------------------------------------ darts
class Darts final : public Thing {
    Mark board_;
    struct Flown { float x, y, z, t; };
    std::vector<Flown> dart_;
    float t_ = 0, wait_ = 0, aim_[2] = {};
    int thrown_ = 0, score_ = 0;
    static int value(float x, float y) {                    // metres from the middle, as one looks at it
        static const int ring[20] = {20, 1, 18, 4, 13, 6, 10, 15, 2, 17, 3, 19, 7, 16, 8, 11, 14, 9, 12, 5};
        const float r = std::hypot(x, y);
        if (r < .0071f) return 50;
        if (r < .0157f) return 25;
        if (r > .168f) return 0;
        const float a = std::atan2(x, y) * 57.29578f + 369.f;
        const int n = ring[int(a / 18.f) % 20];
        return r > .158f ? 2 * n : r > .098f && r < .108f ? 3 * n : n;
    }
public:
    void begin(Play& p) override {
        board_ = p.mark("board");
        dart_.clear();
        thrown_ = score_ = 0; t_ = 0; wait_ = .3f;
        p.say("darts_aim", L"1");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt; wait_ -= dt;
        // A hand is never still: two slow swings and a tremor.
        const float calm = .055f;
        aim_[0] = calm * (std::sin(t_ * 1.9f) + .5f * std::sin(t_ * 3.1f + 1)) + .004f * std::sin(t_ * 17);
        aim_[1] = .06f + calm * (std::cos(t_ * 1.4f) + .5f * std::sin(t_ * 2.6f + 2)) + .004f * std::cos(t_ * 19);
        for (Flown& d : dart_) d.t = (std::min)(1.f, d.t + dt * 4.2f);
        if (thrown_ == 3) {
            if (wait_ > 0) return true;
            if (score_ == 180) p.say("darts_180"); else p.say("darts_end", std::to_wstring(score_));
            return false;
        }
        if (fresh & 15u) return false;
        if (!pressed || wait_ > 0) return true;
        const float x = aim_[0] + (p.unit() - .5f) * .02f, y = aim_[1] + (p.unit() - .5f) * .02f;
        dart_.push_back({x, y, 0, 0});
        score_ += value(x, y);
        ++thrown_;
        wait_ = thrown_ == 3 ? 1.6f : .55f;
        p.sound("dart", board_.p, .9f);
        if (thrown_ < 3) p.say("darts_aim", std::to_wstring(thrown_ + 1));
        return true;
    }
    bool view(float* from, float* look) override {
        if (!board_.there) return false;
        float d[2];
        turned(board_.yaw, 0, 1, d);
        for (int i = 0; i < 3; ++i) look[i] = board_.p[i];
        from[0] = board_.p[0] + d[0] * 1.75f; from[1] = board_.p[1] - .02f; from[2] = board_.p[2] + d[1] * 1.75f;
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        const int m = model("dart");
        if (m < 0 || !board_.there) return;
        const auto put = [&](float x, float y, float z, float droop) {
            roomgl::Extra q;
            float d[2];
            turned(board_.yaw, x, z, d);
            q.room = p.at; q.model = m;
            q.p[0] = board_.p[0] + d[0]; q.p[1] = board_.p[1] + y; q.p[2] = board_.p[2] + d[1];
            const float a = droop * .5f, b = board_.yaw * .5f;          // tilt, then turn
            q.q[0] = std::sin(a) * std::cos(b); q.q[1] = std::cos(a) * std::sin(b); q.q[2] = -std::sin(a) * std::sin(b); q.q[3] = std::cos(a) * std::cos(b);
            e.push_back(q);
        };
        for (const Flown& d : dart_) {
            const float k = d.t, z = (1 - k) * 1.3f, y = d.y - .10f * (1 - k) + .16f * k * (1 - k);
            put(d.x * k + .10f * (1 - k), y, z, .12f * (1 - 2 * k) - .05f);
        }
        if (thrown_ < 3 && wait_ < .2f && t_ > 0) put(aim_[0] * .32f + .02f, aim_[1] * .32f - .045f, 1.30f, -.10f);
    }
};

// ------------------------------------------------------------------------------------------------ a word, or a warm hand
class Word final : public Thing {
    std::vector<std::string> keys_;
    size_t k_ = 0;
    const char* sound_;
    float p_[3];
public:
    Word(std::vector<std::string> keys, const char* sound, const float* p) : keys_(std::move(keys)), sound_(sound) { memcpy(p_, p, 12); }
    void begin(Play& p) override { p.say(keys_[k_++ % keys_.size()]); if (sound_) p.sound(sound_, p_, .8f); }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};
}

std::unique_ptr<Thing> make(const std::string& what, const float* p) {
    const auto is = [&](const char* s) { return what.compare(0, strlen(s), s) == 0; };
    for (const auto& m : makers()) if (what.compare(0, m.first.size(), m.first) == 0) return m.second(what, p);
    if (is("fruit")) return std::make_unique<Fruit>(what);
    if (is("darts")) return std::make_unique<Darts>();
    if (is("window")) {
        const float from[3] = {p[0], 1.12f + (p[1] > 2 ? p[1] - .9f : 0.f), p[2] - .30f}, look[3] = {p[0] * .6f, from[1] + .12f, 6.f};
        return std::make_unique<Seat_>(from, look);
    }
    if (is("fire")) return std::make_unique<Word>(std::vector<std::string>{"fire_1"}, nullptr, p);
    if (is("bar")) return std::make_unique<Word>(std::vector<std::string>{"bar_1", "bar_2", "bar_3"}, nullptr, p);
    return nullptr;
}
} } }
