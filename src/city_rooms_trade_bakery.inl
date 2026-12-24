// Part of city_rooms_trade.cpp: Pennington & Son. The bread comes at six and has gone by three; a roll is eaten at the ledge in the
// window, where somebody small keeps an account; and one loaf a day is held back for whoever comes last.
namespace bread {
// How much of it there is at an hour: the oven gives twice, the town takes all day. The same table in laras_home/city/trade_bakery.py.
constexpr float kDay[][2] = {{5, 0}, {6, .75f}, {6.6f, .94f}, {7.7f, .94f}, {9, .55f}, {9.8f, .42f}, {10.2f, .80f}, {11.5f, .72f}, {13.2f, .28f}, {14.2f, .10f}, {15, 0}};
constexpr int kPoints = int(sizeof kDay / sizeof kDay[0]), kShelves = 5, kSlots = 5, kLoaves = kShelves * kSlots * 3;
constexpr float kSlot = .625f;
bool sunday(int day) { return (day + 3) % 7 == 0; }
float share(float hour, int day) {
    if (sunday(day) || hour <= kDay[0][0] || hour >= kDay[kPoints - 1][0]) return 0;
    int i = 0;
    while (hour > kDay[i + 1][0]) ++i;
    return mix(kDay[i][1], kDay[i + 1][1], (hour - kDay[i][0]) / (kDay[i + 1][0] - kDay[i][0]));
}
int left(float hour, int day) { return int(std::lround(float(kLoaves) * share(hour, day))); }
bool warm(float hour) { return (hour > 5.9f && hour < 7.8f) || (hour > 10 && hour < 11); }

std::atomic<float> door{0};                         // of the upper deck: 0 shut .. 1 open
std::atomic<int> given{-1};                         // the day on which the kept loaf went

void dress(int room, float hour, int day, float, std::vector<roomgl::Extra>& out) {
    struct Marks { Mark shelf[5], c[4], w[6], r[3], door, light, clock, night; bool there = false; };
    static Marks m;
    const auto of = [](const char* n, int i = -1) { return mark_of("penningtons", i < 0 ? std::string(n) : n + std::to_string(i)); };
    const Mark now = of("pn_door");
    if (!m.there || memcmp(now.p, m.door.p, sizeof now.p)) {
        for (int i = 0; i < 5; ++i) m.shelf[i] = of("pn_s", i);
        for (int i = 0; i < 4; ++i) m.c[i] = of("pn_c", i);
        for (int i = 0; i < 6; ++i) m.w[i] = of("pn_w", i);
        for (int i = 0; i < 3; ++i) m.r[i] = of("pn_r", i);
        m.door = now; m.light = of("pn_light"); m.clock = of("pn_clock"); m.night = of("pn_night");
        m.there = now.there;
    }
    if (!m.there) return;
    static const char* const kind[5] = {"tin", "bloom", "cott", "cob", "plait"};
    const float q = share(hour, day);
    const int n = left(hour, day);
    const bool baked = !sunday(day) && hour >= 5 && hour < 20;       // the trays are still about
    for (int i = 0; i < kShelves; ++i) for (int j = 0; j < kSlots; ++j) {
        int c = 0;
        for (int k = 0; k < 3; ++k) c += (i * 15 + j * 3 + k) * 29 % kLoaves < n;
        if (c) put(out, thing_at(room, ("pn_" + std::string(kind[i]) + std::to_string(c) + ((i + j) % 2 ? "b" : "a")).c_str(), m.shelf[i], kSlot * float(j), 0, 0, about(0, .122f)));
    }
    if (!n && (hour > 12 || sunday(day))) {
        put(out, thing_at(room, "pn_sold", m.shelf[2], kSlot * 1.5f, .02f, .08f));
        if (!sunday(day) && hour < 20 && given.load() != day) put(out, thing_at(room, "pn_keptloaf", m.shelf[3], kSlot * 3.4f, .002f, .0f));
    }
    if (baked) {
        put(out, thing_at(room, q > .5f ? "pn_rolls" : q > .06f ? "pn_rolls_half" : "pn_tray", m.c[0], 0, 0, 0));
        put(out, thing_at(room, q > .10f && hour > 6.5f ? "pn_cakes" : "pn_tray", m.c[1], 0, 0, 0));
        put(out, thing_at(room, q > .20f && hour > 6.5f ? "pn_pasties" : "pn_tray", m.c[2], 0, 0, 0));
        put(out, thing_at(room, q > .30f && hour > 7.f ? "pn_cakes" : "pn_tray", m.c[3], 0, 0, 0));
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 9; j += hour < 12 ? 3 : 9) put(out, thing_at(room, hour < 12 && (i + j) % 2 == 0 ? "pn_rolls" : "pn_tray", m.r[i], 0, .155f * float(j + i % 2), 0));
    }
    if (q > .15f) {
        static const char* const w[6] = {"pn_cob3a", "pn_bloom3a", "pn_rolls", "pn_cott2a", "pn_plait3b", "pn_batons"};
        for (int i = 0; i < 6; ++i) put(out, thing_at(room, w[i], m.w[i], 0, 0, 0));
    }
    put(out, thing_at(room, "pn_ovendoor", m.door, 0, 0, 0, about(0, 1.62f * smooth(door.load()))));
    put(out, thing_at(room, hour > 8 && hour < 17 ? "pn_pane2" : hour > 6 && hour < 19.5f ? "pn_pane1" : "pn_pane0", m.light, 0, 0, 0));
    static const float from[7] = {24, 3.9f, 3.9f, 3.9f, 3.9f, 3.9f, 3.9f}, until[7] = {0, 15.5f, 15.5f, 15.5f, 15.5f, 15.5f, 15.5f};
    if (left_alone(hour, day, from, until)) put(out, thing_at(room, "pn_night", m.night, 0, 0, 0));     // the lamp over the photograph
    const float h = std::fmod(hour + 24, 12.f), minute = h - std::floor(h);
    put(out, thing_at(room, "d_hand_h", m.clock, 0, 0, 0, about(2, -h / 12 * 2 * kPi), 0xFFFFFFFF, .43f));
    put(out, thing_at(room, "d_hand_m", m.clock, 0, 0, .006f, about(2, -minute * 2 * kPi), 0xFFFFFFFF, .43f));
}
const Dressed kDress("penningtons", dress);
}

// ---- what is hers
struct Bought {
    int bites = -1;                                 // -1 nothing, 0 whole, 1, 2, 3 crumbs
    bool warm = false, loaf = false;                // loaf: the one that was kept
    bool any() const { return bites >= 0 || loaf; }
} bought_;

// ------------------------------------------------------------------------------------------------ over the counter
class Roll final : public Thing {
    Mark desk_;
    float t_ = 99;
    bool loaf_ = false, done_ = false;
    static constexpr float kEnd = 4.6f;
    void give(Play& p) {
        if (done_) return;
        done_ = true;
        bought_ = Bought();
        bought_.bites = loaf_ ? 1 : 0; bought_.loaf = loaf_; bought_.warm = !loaf_ && bread::warm(p.hour);
        if (loaf_) { bread::given = p.day; p.say("pn_kept_2"); return; }
        p.sound("till", desk_.p, .6f);
        static const char* const his[3] = {"pn_roll_1", "pn_roll_2", "pn_roll_3"};
        p.say(bought_.warm ? "pn_roll_warm" : p.keeper ? his[(p.day + int(p.hour)) % 3] : "pn_roll_o");
    }
public:
    void begin(Play& p) override {
        desk_ = p.mark("pn_desk");
        t_ = 99; done_ = true;
        if (!desk_.there) return;
        if (bread::sunday(p.day) || p.hour < 5.5f) { p.say("pn_early"); return; }
        if (bought_.any() && bought_.bites < 3) { p.say("pn_have"); return; }
        loaf_ = bread::left(p.hour, p.day) == 0;
        if (loaf_ && bread::given == p.day) { p.say("pn_gone"); return; }
        t_ = 0; done_ = false;
        if (loaf_) p.say("pn_kept_1");
        p.sound("paper_bag", desk_.p, .9f);
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        if (t_ > kEnd) return false;
        const float was = t_;
        t_ += dt;
        if (was < 1.25f && t_ >= 1.25f) p.sound(loaf_ ? "paper_bag" : "pn_crust", desk_.p, .8f);
        if (was < 2.4f && t_ >= 2.4f) give(p);
        if (t_ > .4f && (fresh & WALK)) { give(p); t_ = 99; return false; }
        return t_ <= kEnd;
    }
    void idle(Play& p, float) override {
        t_ = 99;
        if (!p.music.empty()) return;
        // From June there is a girl at the table in the back, and she sings at four in the morning. The dough likes it.
        const Mark m = p.mark("pn_peel");
        if (!m.there || p.day < 152 || bread::sunday(p.day) || p.hour < 4 || p.hour > 7.5f) return;
        p.music = "pn_hum"; p.music_gain = .5f;
        memcpy(p.music_p, m.p, sizeof p.music_p);
    }
    bool view(float* from, float* look) override {
        if (t_ > kEnd || !desk_.there) return false;
        const float k = smooth(t_ / 2.2f);
        at(desk_, mix(.12f, .05f, k), mix(.44f, .33f, k), mix(.62f, .46f, k), from);
        at(desk_, 0, .025f, -.02f, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (t_ > kEnd) return;
        const float down = 1 - smooth((t_ - .15f) / .5f), drop = 1 - smooth((t_ - .75f) / .5f);
        if (loaf_) { if (t_ > .6f) put(e, thing_at(p.at, "pn_keptloaf", desk_, 0, .16f * drop * drop, -.12f * drop, about(1, -.35f))); return; }
        if (t_ > .15f) put(e, thing_at(p.at, "pn_bag", desk_, 0, .10f * down, -.05f * down, about(1, .20f)));
        if (t_ > .75f) put(e, thing_at(p.at, "pn_roll0", desk_, .004f, .006f + .20f * drop * drop, -.10f * drop, about(1, .5f)));
        if (t_ > 1.4f && bread::warm(p.hour)) put(e, thing_at(p.at, "pn_steam", desk_, .004f, .045f + .012f * std::fmod(t_, 1.6f), 0, about(1, t_ * .7f), 0xFFFFFFFF, .8f + .25f * std::sin(t_ * 2.3f)));
    }
};

class Ask final : public Thing {                    // what is left? He counts
    int k_ = 0;
public:
    void begin(Play& p) override {
        const int n = bread::left(p.hour, p.day);
        if (bread::sunday(p.day) || p.hour < 5.5f) p.say("pn_early");
        else if (!n) p.say(bread::given == p.day ? "pn_gone" : "pn_ask_none");
        else if (p.hour < 8) p.say("pn_ask_all", std::to_wstring(n));
        else { static const char* const k[3] = {"pn_ask_1", "pn_ask_2", "pn_ask_3"}; p.say(k[k_++ % 3], std::to_wstring(n)); }
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};
class Talk final : public Thing {
    int k_ = 0, o_ = 0;
public:
    void begin(Play& p) override {
        if (!p.keeper) { static const char* const k[3] = {"pn_olive_1", "pn_olive_2", "pn_olive_3"}; p.say(k[o_++ % 3]); return; }
        static const char* const spring[5] = {"pn_talk_1", "pn_talk_2", "pn_talk_3", "pn_talk_4", "pn_talk_5"};
        static const char* const summer[5] = {"pn_talk_1", "pn_talk_6", "pn_talk_3", "pn_talk_4", "pn_talk_2"};
        p.say((p.day < 152 ? spring : summer)[k_++ % 5]);
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};

// ------------------------------------------------------------------------------------------------ the ledge, and who has an account there
class Ledge final : public Thing {
    Mark m_;
    float t_ = 0, bite_ = -1;
    bool on_ = false, fed_ = false, told_ = false;
    int lines_ = 0;
    // The sparrow. Way: where it is on its round: < 0 not here; seconds since it left the door frame.
    float bird_ = -1, next_ = 9;
    int crumbs_ = 0;                                // what lies there for it, 0 .. 4 pecks
    static constexpr float kIn = 1.9f, kPeck = .62f;
    struct Pose { float x, y, z, yaw; int model; bool there; };
    float stay() const { return kIn + kPeck * float((std::max)(2, crumbs_)) + .7f; }
    Pose pose() const {
        Pose q = {0, 0, 0, 0, 0, false};
        if (bird_ < 0) return q;
        q.there = true;
        const float home[3] = {.62f, .95f, .25f}, spot[3] = {.045f, 0, -.055f};         // the top of the door; beside her roll
        if (bird_ < 1.f) {                          // down it comes
            const float k = smooth(bird_);
            q.x = mix(home[0], .24f, k); q.y = home[1] * (1 - k) + .05f * std::sin(k * kPi); q.z = mix(home[2], -.08f, k);
            q.yaw = -1.5f; q.model = 2;
        } else if (bird_ < kIn) {                   // three hops, with a look between them
            const float s = (bird_ - 1) / (kIn - 1) * 3, h = s - std::floor(s), k = smooth(h / .45f);
            const int i = (std::min)(2, int(s));
            const float a = (float(i) + k) / 3;
            q.x = mix(.24f, spot[0], a); q.z = mix(-.08f, spot[2], a); q.y = h < .45f ? .022f * std::sin(h / .45f * kPi) : 0;
            q.yaw = -1.5f + (h > .6f ? .5f * float(i % 2 ? -1 : 1) : 0.f); q.model = h < .45f ? 2 : 0;
        } else if (bird_ < stay() - .7f) {
            const float s = std::fmod(bird_ - kIn, kPeck) / kPeck;
            q.x = spot[0]; q.z = spot[2]; q.yaw = -1.35f + .25f * std::sin(bird_ * 3);
            q.model = crumbs_ && s > .30f && s < .62f ? 1 : 0;
        } else {                                    // and off
            const float k = (bird_ - stay() + .7f) / .7f;
            q.x = mix(spot[0], .85f, k * k); q.y = 1.1f * k * k + .05f * k; q.z = mix(spot[2], .45f, k); q.yaw = 1.4f; q.model = 2;
        }
        return q;
    }
    void bird(Play& p, float dt) {
        if (bird_ < 0) return;
        const float was = bird_;
        bird_ += dt;
        if (was < .05f && bird_ >= .05f) p.sound("pn_chirp", m_.p, .8f);
        if (crumbs_ > 0) for (int i = 0; i < crumbs_; ++i) if (const float s = kIn + kPeck * (float(i) + .42f); was < s && bird_ >= s) p.sound("pn_peck", m_.p, .7f);
        if (bird_ > stay()) { bird_ = -1; next_ = 18 + 25 * p.unit(); if (crumbs_) { crumbs_ = 0; if (on_) fed_ = true; } p.sound("pn_chirp", m_.p, .6f); }
    }
public:
    void begin(Play& p) override {
        m_ = p.mark("pn_ledge0");
        t_ = 0; bite_ = -1; on_ = true; fed_ = told_ = false; bird_ = -1; lines_ = 0;
        p.sound("room_chair", m_.p, .6f);
        if (bought_.bites == 3) bought_ = Bought();
        p.say(!bought_.any() ? "pn_ledge_none" : bought_.loaf ? "pn_ledge_loaf" : bought_.warm ? "pn_ledge_warm" : "pn_ledge_1");
        next_ = 7;
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t, float dt) override {
        if (!m_.there) { on_ = false; return false; }
        t_ += dt;
        if (bite_ >= 0) {
            const float was = bite_;
            bite_ += dt;
            if (was < .8f && bite_ >= .8f) { p.sound("pn_crust", m_.p, 1); ++bought_.bites; }
            if (bite_ >= 2.f) {
                bite_ = -1;
                if (bought_.bites == 1) p.say("pn_bite_1");
                else if (bought_.bites == 2) p.say("pn_bite_2");
                else { bought_.loaf = false; p.say("pn_crumbs"); crumbs_ = 4; bird_ = 0; }         // the rest is not hers
            }
        } else if (bird_ < 0) {
            const bool bread_ = bought_.bites >= 0 && bought_.bites < 3;
            p.hints.push_back({L"E", bread_ ? "pn_key_bite" : "pn_key_watch"});
            if (!pressed || t_ <= .5f) {}
            else if (bread_) bite_ = 0;
            else { static const char* const k[4] = {"pn_street_1", "pn_street_2", "pn_street_3", "pn_street_4"}; p.say(k[(lines_++ + p.day) % 4]); }
        }
        if (bird_ < 0 && bite_ < 0 && !fed_ && bought_.bites != 3 && (next_ -= dt) <= 0) { bird_ = 0; crumbs_ = 0; if (!told_) { told_ = true; p.say("pn_bird_look"); } }        // it looks in, in case
        bird(p, dt);
        if (fed_) { fed_ = false; next_ = 60; p.say("pn_fed"); bought_ = Bought(); }
        return true;
    }
    void idle(Play& p, float dt) override {
        if (!m_.there) m_ = p.mark("pn_ledge0");
        on_ = false; bite_ = -1;
        const bool near_ = std::hypot(p.lara[0] - m_.p[0], p.lara[2] - m_.p[2]) < 1.3f;
        if (near_ && bird_ >= 0 && bird_ < stay() - .7f) bird_ = stay() - .7f;            // it keeps its distance unless one sits
        if (bird_ < 0 && !near_ && p.hour > 6 && p.hour < 19 && (next_ -= dt) <= 0) { bird_ = 0; crumbs_ = 2; }
        bird(p, dt);
    }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        if (!m_.there) return false;
        const float s = std::sin(t_ * .7f) * .006f, down = bite_ >= 0 ? smooth(bite_ / .5f) * (1 - smooth((bite_ - 1.2f) / .7f)) : 0.f, low = (std::max)(down, bird_ >= 0 ? smooth((bird_ - .6f) / .8f) * (1 - smooth((bird_ - stay() + .5f) / .5f)) : 0.f);
        at(m_, .03f, .40f + s - .06f * low, .47f, from);
        at(m_, .02f + .05f * std::sin(t_ * .21f) * (1 - low), mix(.16f, .02f, low), mix(-.75f, -.10f, low), look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!m_.there) return;
        if (on_ && bought_.any()) {
            put(e, thing_at(p.at, "pn_bag", m_, -.02f, 0, 0, about(1, .25f)));
            const float up = bite_ >= 0 ? smooth(bite_ / .55f) * (1 - smooth((bite_ - 1.1f) / .6f)) : 0.f;
            const std::string roll = "pn_roll" + std::to_string((std::min)(3, (std::max)(0, bought_.bites)));
            const float x = -.02f, y = .006f;
            put(e, thing_at(p.at, bought_.bites == 3 && crumbs_ == 0 && bird_ >= 0 ? "" : roll.c_str(), m_, mix(x, .02f, up), mix(y, .24f, up), mix(0, .24f, up), about(1, bought_.bites == 3 ? 0.f : -.7f) * about(0, -.5f * up)));
            if (bought_.loaf) put(e, thing_at(p.at, "pn_keptloaf", m_, -.24f, 0, -.02f, about(1, .5f)));
            if (bought_.warm && !up && bought_.bites < 2) put(e, thing_at(p.at, "pn_steam", m_, x, .046f + .012f * std::fmod(t_, 1.7f), 0, about(1, t_ * .6f), 0xFFFFFFFF, .7f + .25f * std::sin(t_ * 2.1f)));
        }
        const Pose q = pose();
        if (q.there) { static const char* const n[3] = {"pn_sparrow0", "pn_sparrow1", "pn_sparrow2"}; put(e, thing_at(p.at, n[q.model], m_, q.x, q.y, q.z, about(1, q.yaw))); }
        // Flour in the light of the window, on a morning that has any
        const float sun = p.rain > .2f ? 0.f : smooth((p.hour - 5.6f) / .8f) * (1 - smooth((p.hour - 10) / 1.5f));
        for (int i = 0; i < int(12 * sun + .5f); ++i) {
            const float a = float(i) * 2.39996f, w = t_ + float(clock_) + float(i) * 7.3f;
            const Q turn = about(1, w * .4f);
            put(e, thing_at(p.at, "pn_mote", m_, .95f + 1.1f * std::sin(a + w * .031f), .30f + .75f * std::sin(a * 1.7f + w * .043f), .75f + .60f * std::sin(a * 2.3f + w * .037f), turn, 0xFFFFFFFF, .9f + .5f * std::sin(a)));
        }
        clock_ += 1 / 30.;
    }
private:
    double clock_ = 0;
};

// ------------------------------------------------------------------------------------------------ through the arch, into the fire
class Oven final : public Thing {
    Mark door_, peel_;
    float t_ = 99;
    static constexpr float kEnd = 9.4f;
public:
    void begin(Play& p) override {
        door_ = p.mark("pn_door"); peel_ = p.mark("pn_peel");
        t_ = 99;
        if (!door_.there || bread::sunday(p.day) || p.hour >= 13 || p.hour < 4) { p.say("pn_oven_cold"); return; }
        t_ = 0;
        p.say("pn_oven_1");
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        if (t_ > kEnd) return false;
        const float was = t_;
        t_ += dt;
        const auto passes = [&](float when) { return was < when && t_ >= when; };
        if (passes(1.1f)) p.sound("pn_iron", door_.p, 1);
        if (passes(2.9f)) p.sound("pn_scrape", door_.p, .8f);
        if (passes(5.0f)) p.say("pn_oven_2");
        if (passes(6.9f)) p.sound("pn_iron", door_.p, .9f);
        bread::door = smooth((t_ - 1.f) / .9f) * (1 - smooth((t_ - 6.4f) / .7f));
        if (t_ > .5f && (fresh & WALK)) t_ = 99;
        if (t_ > kEnd) { bread::door = 0; return false; }
        return true;
    }
    void idle(Play&, float dt) override { t_ = 99; bread::door = toward(bread::door.load(), 0, dt * 1.6f); }
    bool view(float* from, float* look) override {
        if (t_ > kEnd || !door_.there) return false;
        const float k = smooth(t_ / 2.6f);
        at(door_, mix(.55f, .62f, k), mix(.42f, .32f, k), mix(3.4f, 1.75f, k), from);
        at(door_, mix(-.05f, -.04f, k), mix(.10f, .06f, k), mix(.0f, .15f, k), look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (t_ > kEnd || !peel_.there) return;
        const float in = smooth((t_ - 2.1f) / .9f), out = smooth((t_ - 3.5f) / 1.5f), side = smooth((t_ - 5.2f) / 1.2f);
        if (t_ < 1.6f || t_ > 7.6f) return;
        const float z = mix(.95f, -.35f, in) + 1.35f * out;
        put(e, thing_at(p.at, t_ > 3.3f ? "pn_peel_loaves" : "pn_peel", peel_, -.10f - .75f * side, .006f + .05f * out - .30f * side, z + .15f * side, about(1, -.45f * side)));
    }
};

std::unique_ptr<Thing> make_pn(const std::string& what, const float* p) {
    const auto is = [&](const char* s) { return what == s; };
    if (is("h_pn_roll")) return std::make_unique<Roll>();
    if (is("h_pn_ask")) return std::make_unique<Ask>();
    if (is("pn_talk")) return std::make_unique<Talk>();
    if (is("pn_ledge")) return std::make_unique<Ledge>();
    if (is("pn_oven")) return std::make_unique<Oven>();
    if (is("pn_photo")) return std::make_unique<Says>(std::vector<std::string>{"pn_photo_1", "pn_photo_2"}, nullptr, p);
    return nullptr;
}
const Registered kBakery("pn_", make_pn), kBakeryOrders("h_pn_", make_pn);
