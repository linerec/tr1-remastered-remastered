// What Lara can do in Mere Records (a listening post), Marlowe Books (books to leaf through) and at Oxley the tobacconist's
// (the Kingsmere Courier of the day, which also lies about in the pub and the library). See city_rooms_play.h.
#include "account.h" // JOY tide
#include "own_things.h" // JOY tide
#include "tide_tables.h" // JOY tide
#include "city_rooms_play.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <future>
#include <mutex>
#include <thread>

#include "city_citizens.h"
#include "city_fame.h"
#include "city_last_train.h"
#include "city_mind.h"
#include "city_press.h"
#include "dagger_shen_news.h" // DAGGER shen
#include "almanac.h"
#include "common.h"
#include "game_tr1.h"
#include "machine_paint.h"
#include "year.h"
#if __has_include("city_watch.h")             // what the police had to do yesterday (city_rooms_b_paper.inl)
#include "city_watch.h"
#endif

namespace trmod { namespace city { namespace play {
namespace {
constexpr uint32_t FWD = 1, BACK = 2, LEFT = 4, RIGHT = 8;
constexpr float kTurn = 6.2831853f;
float toward(float now, float want, float step) { return now < want ? (std::min)(want, now + step) : (std::max)(want, now - step); }
float smooth(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
// A place of a thing's own frame (its mark: x to the right of whoever faces it, y up, z towards him) in the room.
void near_mark(const Mark& m, float x, float y, float z, float* out) {
    const float c = std::cos(m.yaw), s = std::sin(m.yaw);
    out[0] = m.p[0] + x * c + z * s; out[1] = m.p[1] + y; out[2] = m.p[2] - x * s + z * c;
}
bool far_from(const Play& p, const float* at, float reach) { return std::hypot(p.lara[0] - at[0], p.lara[2] - at[2]) > reach || std::fabs(p.lara[1] + 1 - at[1]) > 1.6f; }

// ------------------------------------------------------------------------------------------------ the listening post
// Five records on one deck. The headphones leave their hook, the shop goes quiet, the disc turns, the arm walks inwards.
class Listen final : public Thing {
    static constexpr int kRecords = 5;
    Mark sleeve_, phones_, disc_, arm_, lamp_[kRecords];
    float at_[3];
    bool on_ = false;
    int now_ = 0, seen_ = 0;                        // which record; which sleeve is in the clip
    float slide_ = 0;                               // from the last sleeve to this one, 1 .. 0
    float wait_ = 0, t_ = 0, played_ = 0;           // until the music; since she began; seconds of this record
    float hush_ = 0, turn_ = 0, speed_ = 0, reach_ = 0;     // the disc's angle and speed; the arm: 0 on its rest, 1 over the record
    void marks(Play& p) {
        if (sleeve_.there) return;
        sleeve_ = p.mark("post_sleeve"); phones_ = p.mark("post_phones"); disc_ = p.mark("post_disc"); arm_ = p.mark("post_arm");
        for (int i = 0; i < kRecords; ++i) lamp_[i] = p.mark("post_lamp" + std::to_string(i));
    }
    void choose(Play& p, int k) {
        slide_ = 1; seen_ = now_;
        now_ = (k + kRecords) % kRecords;
        wait_ = 1.25f; played_ = 0;
        p.sound("needle", disc_.there ? disc_.p : at_, .8f);
        static const char* const kSay[kRecords] = {"listen_0", "listen_1", "listen_2", "listen_3", "listen_4"};
        p.say(kSay[now_]);
    }
    void machinery(float dt) {
        speed_ = toward(speed_, on_ ? 1.f : 0.f, dt / (on_ ? .7f : 1.6f));
        turn_ = std::fmod(turn_ + dt * speed_ * 33.3333f / 60.f * kTurn, kTurn);
        reach_ = toward(reach_, on_ && wait_ < .55f ? 1.f : 0.f, dt * 2.2f);
        slide_ = toward(slide_, 0, dt * 2.8f);
    }
public:
    explicit Listen(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        marks(p);
        on_ = true; t_ = 0;
        choose(p, now_);
        slide_ = 0; seen_ = now_;
        wait_ = 1.7f;
        p.said.insert(p.said.begin(), {"listen_how", L""});
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (far_from(p, at_, 1.35f) || (fresh & (FWD | BACK)) || (pressed && t_ > .5f)) {
            on_ = false;
            p.said.clear();
            p.say("listen_end");
            p.sound("needle", at_, .35f);
            return false;
        }
        if (slide_ < .3f && (fresh & (LEFT | RIGHT))) { p.said.clear(); choose(p, now_ + (fresh & RIGHT ? 1 : -1)); }
        wait_ -= dt;
        hush_ = toward(hush_, 1, dt * 1.8f);
        p.hush = hush_;
        if (wait_ <= 0) {
            static const char* const kPlay[kRecords] = {"rec_sluice", "rec_halyards", "rec_straker", "rec_vale", "rec_barnaby"};
            static const float kLong[kRecords] = {28.5f, 28.9f, 27.9f, 32.1f, 28.9f};
            p.music = kPlay[now_];
            p.music_gain = 1;
            memcpy(p.music_p, at_, 12);
            played_ += dt;
            if (played_ > kLong[now_]) played_ = 0;
        }
        machinery(dt);
        return true;
    }
    void idle(Play& p, float dt) override {
        marks(p);
        on_ = false;                                // however it ended
        hush_ = toward(hush_, 0, dt * 2.5f);
        p.hush = (std::max)(p.hush, hush_);
        machinery(dt);
    }
    bool view(float* from, float* look) override {
        if (!sleeve_.there) return false;
        // Her head keeps the time, more or less.
        static const float kBeat[kRecords] = {82, 128, 80, 66, 74};
        const float nod = wait_ <= 0 ? std::fabs(std::sin(played_ * kBeat[now_] / 60.f * kTurn * .5f)) * .007f * (std::min)(1.f, played_ * .2f) : 0.f;
        near_mark(sleeve_, .09f, .30f - nod, .68f, from);
        near_mark(sleeve_, .035f, .035f - nod * .6f, 0, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!sleeve_.there) return;
        const auto put = [&](const char* name, const Mark& m, float yaw, const float* at) {
            const int k = model(name);
            if (k < 0) return;
            roomgl::Extra q;
            q.room = p.at; q.model = k;
            memcpy(q.p, at ? at : m.p, 12);
            const float b = (m.yaw + yaw) * .5f;
            q.q[0] = 0; q.q[1] = std::sin(b); q.q[2] = 0; q.q[3] = std::cos(b);
            e.push_back(q);
        };
        if (!on_) put("phones_b", phones_, .05f, nullptr);
        put("disc12", disc_, -turn_, nullptr);
        const float over = smooth(reach_) * (.45f + .16f * (std::min)(1.f, played_ / 32.f));
        put("arm_b", arm_, -over, nullptr);
        if (on_ && lamp_[now_].there) put("led_b", lamp_[now_], 0, nullptr);
        // The new sleeve comes down in front of the old one, which stays until it is hidden.
        static const char* const kSleeve[kRecords] = {"post_lp0", "post_lp1", "post_lp2", "post_lp3", "post_lp4"};
        const float k = 1 - smooth(1 - slide_);
        float spot[3];
        near_mark(sleeve_, .02f * k, .42f * k * k, .03f * k, spot);
        put(kSleeve[now_], sleeve_, .25f * k, spot);
        if (k > .01f) put(kSleeve[seen_], sleeve_, 0, nullptr);
    }
};

// ------------------------------------------------------------------------------------------------ what somebody behind a counter says
class Says final : public Thing {
    std::vector<std::string> keys_;
    size_t k_ = 0;
public:
    explicit Says(std::vector<std::string> keys) : keys_(std::move(keys)) {}
    void begin(Play& p) override { p.say(keys_[k_++ % keys_.size()]); }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};

#include "city_rooms_b_books.inl"
#include "city_rooms_b_paper.inl"

static Registered r_listen("mere_listen", [](const std::string&, const float* p) -> std::unique_ptr<Thing> { return std::make_unique<Listen>(p); });
// Whoever answers: three or four lines in turn.
template <int N> std::unique_ptr<Thing> says(const char* const (&k)[N]) { return std::make_unique<Says>(std::vector<std::string>(k, k + N)); }
static Registered r_till("mere_till", [](const std::string&, const float*) { static const char* const k[] = {"till_1", "till_2", "till_3"}; return says(k); });
static Registered r_talk("marlowe_talk", [](const std::string&, const float*) { static const char* const k[] = {"marlowe_1", "marlowe_2", "marlowe_3"}; return says(k); });
static Registered r_oxley("oxley_talk", [](const std::string&, const float*) { static const char* const k[] = {"oxley_1", "oxley_2", "oxley_3", "oxley_4"}; return says(k); });
static Registered r_board("oxley_board", [](const std::string&, const float*) { static const char* const k[] = {"board_1", "board_2", "board_3", "board_4"}; return says(k); });

// A line for the draw: six numbers of forty-nine, and on the two evenings what became of them.
class Flutter final : public Thing {
    float at_[3];
public:
    explicit Flutter(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        bool on[50] = {};
        for (int n = 0; n < 6;) { const int k = 1 + int(p.unit() * 48.999f); if (!on[k]) { on[k] = true; ++n; } }
        std::wstring s;
        for (int k = 1; k < 50; ++k) if (on[k]) s += (s.empty() ? L"" : L"  ") + std::to_wstring(k);
        p.sound("coin_in", at_, .7f);
        p.say("flutter_line", s);
        p.say(p.unit() < .5f ? "flutter_1" : "flutter_2");
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};
static Registered r_flutter("oxley_flutter", [](const std::string&, const float* p) -> std::unique_ptr<Thing> { return std::make_unique<Flutter>(p); });
}
} } }
// For the newsroom's wall (city_press.h).
namespace trmod { namespace press {
std::vector<uint32_t> sheet(int page, int day, bool lead, int& w, int& h) {
    namespace courier = city::play::courier;
    w = courier::W; h = courier::H;
    paint::Canvas c(w, h);
    courier::sheet(c, page, day);
    if (page == 0) courier::front(c, day, lead); else if (page == 1) courier::town(c, day); else courier::useful(c, day);
    c.speckle(uint32_t(day * 3 + page), .05f);
    return c.rgba();
}
} }
