// Part of city_rooms_trade.cpp: Tolliver's Toys. Harold's line runs round the ceiling, stops at his Halt, and may be driven, as seen
// from the cab; the horse in the window rocks; and Mrs Finnis plays Last Boat Home on the counter. She wins first, and says why.
namespace toys {
constexpr float kBend = .45f, kArc = kBend * kPi * .5f;           // BEND in laras_home/city/trade_toys.py
struct Way {                                        // the middle of the line, seen from above: marks tt_l0 .. tt_l3 are its corners
    float ax = 0, z0 = 0, z1 = 0, y = 0, cx = 0, a = 0, b = 0, halt = 0;     // a, b: the straights along the walls and across
    bool there = false;
    float length() const { return 2 * (a + b) + 4 * kArc; }
    void at(float s, float* p, float* d) const {    // p: x y z; d: x z, the way it goes
        s = std::fmod(s, length()); if (s < 0) s += length();
        float x, z, u, v;
        const auto turn = [&](float mx, float mz, float from) { const float g = from - (s / kBend); x = mx + kBend * std::cos(g); z = mz + kBend * std::sin(g); u = std::sin(g); v = -std::cos(g); };
        if (s < a) { x = -ax; z = z0 + kBend + s; u = 0; v = 1; }
        else if ((s -= a) < kArc) turn(-ax + kBend, z1 - kBend, kPi);
        else if ((s -= kArc) < b) { x = -ax + kBend + s; z = z1; u = 1; v = 0; }
        else if ((s -= b) < kArc) turn(ax - kBend, z1 - kBend, kPi * .5f);
        else if ((s -= kArc) < a) { x = ax; z = z1 - kBend - s; u = 0; v = -1; }
        else if ((s -= a) < kArc) turn(ax - kBend, z0 + kBend, 0);
        else if ((s -= kArc) < b) { x = ax - kBend - s; z = z0; u = -1; v = 0; }
        else { s -= b; turn(-ax + kBend, z0 + kBend, -kPi * .5f); }
        p[0] = x + cx; p[1] = y; p[2] = z;
        if (d) { d[0] = u; d[1] = v; }
    }
    bool bend(float s) const {
        s = std::fmod(s, length()); if (s < 0) s += length();
        for (float straight : {a, b, a, b}) { if (s < straight) return false; s -= straight; if (s < kArc) return true; s -= kArc; }
        return false;
    }
};
Way way() {
    Way w;
    const Mark a = mark_of("tollivers", "tt_l0"), c = mark_of("tollivers", "tt_l2"), h = mark_of("tollivers", "tt_halt");
    if (!a.there || !c.there || !h.there) return w;
    w.ax = (c.p[0] - a.p[0]) * .5f; w.cx = (c.p[0] + a.p[0]) * .5f; w.z0 = a.p[2]; w.z1 = c.p[2]; w.y = a.p[1];
    w.a = w.z1 - w.z0 - 2 * kBend; w.b = 2 * w.ax - 2 * kBend;
    w.halt = w.a + kArc + w.b + kArc + (w.z1 - kBend - h.p[2]) + .46f;             // the engine stands beyond the platform, the coaches along it
    w.there = w.a > 0 && w.b > 0;
    return w;
}
struct Train {
    std::atomic<float> pos{2.f}, speed{0.f}, want{0.f};
    std::atomic<bool> driven{false};
    float waits = 0, last = -1;
    bool leaving = false;
    // by itself: once round, a stop at the Halt, once round again
    void run(const Way& w, float dt, bool open) {
        float v = speed;
        const float all = w.length(), ahead = std::fmod(w.halt - std::fmod(pos.load(), all) + all, all);
        if (driven) v = toward(v, want.load(), dt * (want < v ? .75f : .34f));
        else {
            want = 0;
            if (waits > 0) { waits -= dt; v = 0; if (waits <= 0 && open) leaving = true; else if (!open) waits = 1; }
            else {
                if (leaving && ahead > .5f && ahead < all - .5f) leaving = false;
                const float top = open ? .38f : .20f;
                v = toward(v, leaving ? top : (std::min)(top, std::sqrt(.16f * ahead) + .012f), dt * .3f);
                if (!leaving && ahead < .02f) { v = 0; waits = 7; }
            }
        }
        speed = v;
        pos = std::fmod(pos + v * dt, all);
    }
} train_;
std::atomic<float> rock_{0}, swing_{0};             // the horse: how far it goes, and where in it he is
constexpr struct { const char* name; float back; } kTrain[] = {{"tt_loco", 0}, {"tt_coach0", .285f}, {"tt_coach1", .555f}, {"tt_truck_mouse", .770f}, {"tt_truck_coal", .930f}, {"tt_van", 1.090f}};

void dress(int room, float hour, int day, float seconds, std::vector<roomgl::Extra>& out) {
    const Way w = way();
    if (!w.there) return;
    const float dt = train_.last < 0 || seconds < train_.last ? 0.f : (std::min)(.2f, seconds - train_.last);
    train_.last = seconds;
    train_.run(w, dt, (day + 3) % 7 != 0 && hour >= 9 && hour < 17.75f);
    const float s = train_.pos, v = train_.speed;
    for (const auto& q : kTrain) {
        float a[3], b[3];
        w.at(s - q.back - .07f, a, nullptr); w.at(s - q.back + .07f, b, nullptr);
        Mark m;
        for (int i = 0; i < 3; ++i) m.p[i] = (a[i] + b[i]) * .5f;
        m.yaw = std::atan2(b[0] - a[0], b[2] - a[2]);
        const float lean = v > .8f ? .02f * std::sin(seconds * 21 + q.back * 9) : 0;
        put(out, thing_at(room, q.name, m, 0, 0, 0, about(2, lean)));
    }
    for (int i = 0; i < 3 && v > .06f; ++i) {       // cotton wool
        const float age = std::fmod(seconds * .9f + float(i) / 3, 1.f);
        Mark m;
        w.at(s + .092f - age * v * .75f, m.p, nullptr);
        put(out, thing_at(room, "tt_puff", m, .01f * std::sin(age * 9 + float(i)), .145f + .13f * age, 0, about(1, age * 2 + float(i)), 0xFFFFFFFF, .45f + 1.1f * age));
    }
    rock_ = rock_ * std::exp(-dt / 4.5f); swing_ = swing_ + dt * 2 * kPi / 1.7f;
    if (const Mark h = mark_of("tollivers", "tt_horse"); h.there) {
        const float a = rock_ * std::sin(swing_);
        put(out, thing_at(room, "tt_horse", h, 0, a * a, 0, about(0, a)));
    }
    static const float from[7] = {24, 9, 9, 9, 9, 9, 9}, until[7] = {0, 17.5f, 17.5f, 17.5f, 17.5f, 17.5f, 18};
    if (left_alone(hour, day, from, until)) {       // the dolls sit up; and the lighthouse on Harold's shelf does what lighthouses do: two, and a wait
        if (const Mark n = mark_of("tollivers", "tt_night"); n.there) put(out, thing_at(room, "tt_night", n, 0, 0, 0));
        const float t = std::fmod(seconds, 8.f);
        if (t < .45f || (t > 1.3f && t < 1.75f)) if (const Mark b = mark_of("tollivers", "tt_beam"); b.there) put(out, thing_at(room, "tt_beam", b, 0, 0, 0));
    }
    if (const Mark c = mark_of("tollivers", "tt_card"); c.there) put(out, thing_at(room, day < 170 ? "tt_noegg" : "tt_free", c, 0, 0, 0));
}
const Dressed kDress("tollivers", dress);
}

// ------------------------------------------------------------------------------------------------ on the footplate
class Drive final : public Thing {
    toys::Way w_;
    float at_[3], t_ = 0, moved_ = 0, was_ = 0, quiet_ = 0;
    bool on_ = false, fast_ = false, stood_ = true, quick_ = false;
    int halts_ = 0;
    void sound_of(Play& p, float gain) {            // rails under small wheels: two paces of it
        const float v = toys::train_.speed;
        if (v < .05f || !w_.there) return;
        if (v > .66f) quick_ = true; else if (v < .54f) quick_ = false;
        p.music = quick_ ? "tt_run1" : "tt_run0";
        p.music_gain = gain * (std::min)(1.f, .35f + v);
        w_.at(toys::train_.pos, p.music_p, nullptr);
    }
public:
    bool exact() const override { return true; }            // nothing to read, and the rails ahead
    explicit Drive(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        w_ = toys::way();
        on_ = w_.there; t_ = 0; moved_ = 0; fast_ = false; stood_ = true; halts_ = 0; quiet_ = 0;
        was_ = toys::train_.pos;
        toys::train_.want = toys::train_.speed.load();
        toys::train_.driven = on_;
        p.sound("tt_lever", at_, .9f);
        p.say("tt_drive_1"); p.say("tt_drive_2");
    }
    bool step(Play& p, bool pressed, uint32_t keys, uint32_t fresh, float dt) override {
        if (!on_) return false;
        t_ += dt;
        auto& t = toys::train_;
        const auto off = [&] { on_ = false; t.driven = false; t.waits = 0; t.leaving = true; p.sound("tt_lever", at_, .8f); p.say("tt_drive_end"); return false; };
        if (t_ > .6f && (fresh & (LEFT | RIGHT))) return off();
        p.hints.push_back({L"\u2191 \u2193", "tt_key_speed"});
        p.hints.push_back({L"E", "tt_key_whistle"});
        p.hints.push_back({L"\u2190 \u2192", "tt_key_down"});
        quiet_ = (keys & WALK) || pressed ? 0 : quiet_ + dt;
        if (quiet_ > 90) return off();              // nobody at the regulator
        if (t_ > .3f && (keys & FWD)) t.want = (std::min)(1.15f, t.want + dt * .42f);
        if (t_ > .3f && (keys & BACK)) t.want = (std::max)(0.f, t.want - dt * .85f);
        float here[3];
        w_.at(t.pos, here, nullptr);
        if (pressed && t_ > .5f) p.sound("tt_whistle", here, 1);
        const float all = w_.length(), pos = t.pos, v = t.speed;
        moved_ += std::fmod(pos - was_ + all, all) < 1 ? std::fmod(pos - was_ + all, all) : 0;
        was_ = pos;
        if (v > .06f) stood_ = false;
        if (!stood_ && v < .012f && t.want < .02f && moved_ > 1.5f) {              // she has stopped: where?
            stood_ = true;
            float d = std::fabs(std::fmod(pos, all) - w_.halt);
            d = (std::min)(d, all - d);
            if (d < .24f) {
                static const char* const k[3] = {"tt_halt_1", "tt_halt_2", "tt_halt_3"};
                p.say(k[(std::min)(2, halts_++)]);
                p.sound("tt_bell", here, .9f);
                moved_ = 0;
            } else if (d < 1.3f) p.say("tt_halt_miss");
        }
        if (!fast_ && v > .98f && w_.bend(pos)) { fast_ = true; p.say("tt_fast"); }
        sound_of(p, 1.f);
        p.lens = .82f;                              // small people have wide eyes
        return true;
    }
    void idle(Play& p, float) override {
        if (on_) { toys::train_.driven = false; toys::train_.leaving = true; toys::train_.waits = 0; }
        on_ = false;
        if (!w_.there) w_ = toys::way();
        if (p.music.empty()) sound_of(p, .5f);
    }
    ~Drive() override { if (on_) { toys::train_.driven = false; toys::train_.leaving = true; } }
    bool onlooker() const override { return true; }           // from the footplate one sees who stands there at the lever, as tall as the church
    bool view(float* from, float* look) override {
        if (!on_) return false;
        const float s = toys::train_.pos, v = toys::train_.speed, k = smooth(t_ / 1.2f);
        float a[3], b[3];
        w_.at(s - .055f, a, nullptr); w_.at(s + .55f, b, nullptr);
        from[0] = a[0]; from[2] = a[2]; from[1] = a[1] + .152f + .0012f * v * std::sin(t_ * 23) + .35f * (1 - k) * 0;
        look[0] = b[0]; look[1] = b[1] + .085f; look[2] = b[2];
        return true;
    }
};

// ------------------------------------------------------------------------------------------------ the horse
class Push final : public Thing {
    float at_[3];
    int k_ = 0;
public:
    explicit Push(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        toys::rock_ = (std::min)(.17f, toys::rock_ + .13f);
        if (toys::rock_ < .14f) toys::swing_ = 0;
        p.sound("tt_creak", at_, .9f);
        static const char* const k[4] = {"tt_horse_1", "tt_horse_2", "tt_horse_3", "tt_horse_4"};
        p.say(k[k_++ % 4]);
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};

// ------------------------------------------------------------------------------------------------ a word, and something wound up for whoever cannot decide
class Chat final : public Thing {
    Mark a_, b_;
    float walk_ = -1, next_ = 5;
    int k_ = 0;
    static constexpr float kPace = .085f;
public:
    void begin(Play& p) override {
        if (!p.keeper) { static const char* const k[2] = {"tt_help_1", "tt_help_2"}; p.say(k[k_++ % 2]); return; }
        static const char* const spring[5] = {"tt_talk_1", "tt_talk_2", "tt_talk_3", "tt_talk_4", "tt_talk_5"};
        static const char* const summer[5] = {"tt_talk_1", "tt_talk_6", "tt_talk_3", "tt_talk_4", "tt_talk_2"};
        p.say((p.day < 170 ? spring : summer)[k_++ % 5]);
        if (walk_ < 0) next_ = 0;
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override {
        if (!a_.there) { a_ = p.mark("tt_walk0"); b_ = p.mark("tt_walk1"); }
        if (!a_.there || !b_.there) return;
        const float mid[2] = {(a_.p[0] + b_.p[0]) * .5f, (a_.p[2] + b_.p[2]) * .5f}, long_ = std::fabs(a_.p[2] - b_.p[2]);
        const bool near_ = std::hypot(p.lara[0] - mid[0], p.lara[2] - mid[1]) < 2.6f;
        if (walk_ < 0) { if (near_ && (next_ -= dt) <= 0) { walk_ = 0; p.sound("tt_wind", a_.p, .8f); } return; }
        const float was = walk_;
        walk_ += dt;
        if (int(was / .9f) != int(walk_ / .9f) && walk_ > 1) p.sound("tt_tick", a_.p, .5f);
        if (walk_ > 1 + long_ / kPace + 1.5f) { walk_ = -1; next_ = 25 + 30 * p.unit(); }
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (walk_ < 0 || !a_.there || !b_.there) return;
        const float long_ = std::fabs(a_.p[2] - b_.p[2]), gone = (std::min)(long_, (std::max)(0.f, walk_ - 1) * kPace);
        Mark m = a_;
        m.p[2] += (b_.p[2] > a_.p[2] ? 1 : -1) * gone;
        m.yaw = b_.p[2] > a_.p[2] ? 0.f : kPi;
        const bool goes = gone > 0 && gone < long_;
        put(e, thing_at(p.at, goes && std::fmod(walk_, .36f) < .18f ? "tt_walk0" : "tt_walk1", m, 0, 0, 0, about(1, goes ? .10f * std::sin(walk_ * 8.7f) : 0)));
    }
};

// ------------------------------------------------------------------------------------------------ Last Boat Home
// Three quays with three, four and five boats. One takes as many as one likes from one of them, or lets the tide have one from every quay
// that still has any; whoever takes the last is home. Harold Finnis thought of it, and of the tide first of all.
struct Harbour {
    static constexpr int kTide = 3;                 // in the place of a quay
    int pile[3] = {3, 4, 5};
    int left() const { return pile[0] + pile[1] + pile[2]; }
    int quays() const { return int(pile[0] > 0) + int(pile[1] > 0) + int(pile[2] > 0); }
    bool may(int quay) const { return quay == kTide ? quays() > 1 : pile[quay] > 0; }
    void take(int quay, int n) { if (quay == kTide) { for (int& p : pile) p -= p > 0; } else pile[quay] -= n; }
    // Harbours from which somebody gets home, all hundred and twenty of them.
    static bool home(int a, int b, int c) {
        static const std::array<bool, 120> all = [] {
            std::array<bool, 120> w{};
            const auto at_ = [](int x, int y, int z) { return size_t((x * 5 + y) * 6 + z); };
            for (int x = 0; x < 4; ++x) for (int y = 0; y < 5; ++y) for (int z = 0; z < 6; ++z) {
                bool good = int(x > 0) + int(y > 0) + int(z > 0) > 1 && !w[at_(x - (x > 0), y - (y > 0), z - (z > 0))];
                for (int n = 1; n <= x; ++n) good = good || !w[at_(x - n, y, z)];
                for (int n = 1; n <= y; ++n) good = good || !w[at_(x, y - n, z)];
                for (int n = 1; n <= z; ++n) good = good || !w[at_(x, y, z - n)];
                w[at_(x, y, z)] = good;
            }
            return w;
        }();
        return all[size_t((a * 5 + b) * 6 + c)];
    }
    // The move that leaves the other one no way home; the tide before any other. false: there is none, and this is a polite one.
    bool best(int& quay, int& n) const {
        for (int q = kTide; q >= 0; --q) for (int k = 1; may(q) && k <= (q == kTide ? 1 : pile[q]); ++k) {
            Harbour h = *this;
            h.take(q, k);
            if (!home(h.pile[0], h.pile[1], h.pile[2])) { quay = q; n = k; return true; }
        }
        quay = pile[0] >= pile[1] && pile[0] >= pile[2] ? 0 : pile[1] >= pile[2] ? 1 : 2;
        n = 1;
        return false;
    }
};
int g_lost = 0, g_won = 0;                          // against Mrs Finnis, as long as the game runs
class LastBoat final : public Thing {
    enum Phase { Out, Rules, Hers, Sail, Mine, Over } phase_ = Out;
    Harbour h_;
    Mark m_;
    float t_ = 0, quiet_ = 0, all_ = 0;
    int quay_ = 0, n_ = 1, moved_ = 0, turn_ = 0;   // moved_: how many are on their way
    struct { int quay, slot; } gone_[5] = {};       // from where
    bool lara_ = false, esc_ = true;                // lara_: she made the last move
    static constexpr float kEach = .24f, kSail = 1.7f;
    bool leaves(uint32_t fresh) {
#ifdef _WIN32
        const bool now = !cfg_testing() && (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0, hit = now && !esc_;
        esc_ = now;
        return hit || (fresh & tr1::IN_LOOK) != 0;
#else
        return (fresh & 0x40000000u) != 0;
#endif
    }
    static void place(int quay, float slot, float* xz) { xz[0] = (.215f + .125f * slot - .5f) * .512f; xz[1] = (.155f + .195f * float(quay) - .375f) * .512f; }
    void sail(Play& p, int quay, int n, bool lara) {
        moved_ = 0; lara_ = lara;
        for (int i = 0; i < 3; ++i) {
            const int k = quay == Harbour::kTide ? int(h_.pile[i] > 0) : i == quay ? n : 0;
            for (int j = 0; j < k && moved_ < 5; ++j) gone_[moved_++] = {i, h_.pile[i] - 1 - j};
        }
        h_.take(quay, n);
        phase_ = Sail; t_ = 0;
        p.sound("tt_cast", m_.p, .8f);
    }
    void mine() {                                   // the first quay that has any
        phase_ = Mine; t_ = 0; quiet_ = 0;
        if (!h_.may(quay_)) for (int i = 0; i < 3; ++i) if (h_.pile[i]) { quay_ = i; break; }
        n_ = 1;
    }
public:
    void begin(Play& p) override {
        m_ = p.mark("tt_game");
        phase_ = m_.there ? Rules : Out;
        h_ = Harbour(); t_ = 0; quiet_ = 0; turn_ = 0; moved_ = 0; quay_ = 0; n_ = 1; esc_ = true; all_ = 0;
        if (phase_ == Out) return;
        p.sound("tt_box", m_.p, .8f);
        if (g_lost + g_won == 0) { p.say("tt_rules_1"); p.say("tt_rules_2"); }
        else p.say(g_won ? "tt_again_w" : g_lost == 1 ? "tt_again_1" : "tt_again_2");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        if (phase_ == Out) return false;
        t_ += dt; all_ += dt;
        if (all_ > .5f && leaves(fresh)) { phase_ = Out; p.say("tt_leave"); return false; }
        if (phase_ == Mine) {
            p.hints.push_back({L"\u2191 \u2193", "tt_key_quay"});
            if (quay_ != Harbour::kTide && h_.pile[quay_] > 1) p.hints.push_back({L"\u2190 \u2192", "tt_key_many"});
            p.hints.push_back({L"E", "tt_key_sail"});
        } else if (phase_ == Rules) p.hints.push_back({L"E", "tt_key_begin"});
        if (phase_ != Over) p.hints.push_back({L"{look}", "tt_key_up"});
        switch (phase_) {
        case Rules:
            if (t_ > (g_lost + g_won ? 2.2f : 8.5f) || (pressed && t_ > .8f)) {
                if (g_lost + g_won == 0) { p.said.clear(); p.say("tt_first"); phase_ = Hers; t_ = 0; }     // the first time she begins: shop's rules
                else { p.said.clear(); p.say("tt_yours"); mine(); }
            }
            break;
        case Hers:
            if (t_ > 1.5f + .5f * float(turn_ % 3)) {
                int q, n;
                h_.best(q, n);
                // The first is hers. After that she lets one off now and then, the oftener one has lost; and once beaten she is a little careless, out of joy.
                if (g_lost + g_won > 0 && p.unit() < (g_won ? .22f : g_lost > 2 ? .42f : .10f * float(g_lost))) { do q = int(p.unit() * 2.999f); while (!h_.pile[q]); n = 1 + int(p.unit() * (float(h_.pile[q]) - .001f)); }
                if (turn_ && h_.left() > n) { static const char* const k[4] = {"tt_h_1", "tt_h_2", "tt_h_3", "tt_h_4"}; p.say(k[(turn_ + p.day) % 4]); }
                sail(p, q, n, false);
            }
            break;
        case Sail:
            if (t_ > kSail + kEach * float(moved_ - 1) + .15f) {
                moved_ = 0; ++turn_; t_ = 0;
                if (!h_.left()) {
                    phase_ = Over;
                    if (lara_) { ++g_won; p.sound("tt_topspin", m_.p, 1); p.say(g_won == 1 ? "tt_win_1" : "tt_win_2"); }
                    else { ++g_lost; p.sound("tt_bell", m_.p, .7f); p.say(g_lost == 1 ? "tt_why_1" : g_lost == 2 ? "tt_why_2" : "tt_why_3"); if (g_lost == 1) p.say("tt_why_1b"); }
                } else if (lara_) phase_ = Hers; else mine();
            }
            break;
        case Mine: {
            quiet_ += dt;
            if (quiet_ > 80) { phase_ = Out; p.say("tt_idle"); return false; }
            if (fresh & WALK) quiet_ = 0;
            if (fresh & (FWD | BACK)) {
                const int d = fresh & BACK ? 1 : 3;
                int q = quay_;
                for (int i = 0; i < 4; ++i) { q = (q + d) % 4; if (h_.may(q)) break; }
                if (q != quay_) { quay_ = q; n_ = q == Harbour::kTide ? 1 : (std::min)(n_, h_.pile[q]); p.sound("tt_tick", m_.p, .7f); }
            }
            if (fresh & LEFT && quay_ != Harbour::kTide && n_ < h_.pile[quay_]) { ++n_; p.sound("tt_tick", m_.p, .7f); }
            if (fresh & RIGHT && n_ > 1) { --n_; p.sound("tt_tick", m_.p, .7f); }
            if (pressed && t_ > .25f) sail(p, quay_, n_, true);
            break;
        }
        case Over:
            if (t_ > (lara_ ? 8.f : 9.5f) || (t_ > 2.f && (pressed || (fresh & WALK)))) { phase_ = Out; h_ = Harbour(); return false; }
            break;
        default: break;
        }
        return true;
    }
    void idle(Play& p, float) override {
        if (!m_.there) m_ = p.mark("tt_game");
        if (phase_ != Out) { phase_ = Out; h_ = Harbour(); moved_ = 0; }
    }
    bool view(float* from, float* look) override {
        if (phase_ == Out || !m_.there) return false;
        const float k = smooth(all_ / 1.3f);
        at(m_, 0, mix(.62f, .47f, k), mix(.62f, .315f, k), from);
        at(m_, 0, 0, mix(.0f, -.012f, k), look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!m_.there) return;
        static const char* const ship[3] = {"tt_ship0", "tt_ship1", "tt_ship2"};
        float q[2];
        for (int i = 0; i < 3; ++i) for (int j = 0; j < h_.pile[i]; ++j) {
            place(i, float(j), q);
            const bool meant = phase_ == Mine && (i == quay_ || quay_ == Harbour::kTide) && j >= h_.pile[i] - n_;
            put(e, thing_at(p.at, ship[i], m_, q[0], meant ? .006f + .002f * std::sin(t_ * 5 + float(j)) : 0.f, q[1], about(1, .05f * std::sin(float(i * 5 + j * 3)))));
            if (meant) put(e, thing_at(p.at, "tt_ring", m_, q[0], .0004f, q[1]));
        }
        for (int k = 0; k < moved_ && phase_ == Sail; ++k) {                      // out along the quay, round the corner, and gone
            const float u = (t_ - kEach * float(k)) / kSail;
            if (u >= 1) continue;
            place(gone_[k].quay, float(gone_[k].slot), q);
            const float road[4][2] = {{q[0], q[1]}, {(.845f - .5f) * .512f, q[1]}, {(.895f - .5f) * .512f, (.38f - .375f) * .512f}, {(1.035f - .5f) * .512f, (.38f - .375f) * .512f}};
            float part[3], sum = 0;
            for (int i = 0; i < 3; ++i) sum += part[i] = std::hypot(road[i + 1][0] - road[i][0], road[i + 1][1] - road[i][1]);
            const auto on = [&](float s, float* o) {
                int i = 0;
                s = (std::max)(0.f, (std::min)(sum - 1e-4f, s));
                while (i < 2 && s > part[i]) s -= part[i++];
                const float f = s / (std::max)(1e-4f, part[i]);
                o[0] = mix(road[i][0], road[i + 1][0], f); o[1] = mix(road[i][1], road[i + 1][1], f);
            };
            const float s = sum * unit01(u) * (.35f + .65f * unit01(u));
            float a[2], b[2], c[2];
            on(s, a); on(s - .018f, b); on(s + .018f, c);
            put(e, thing_at(p.at, ship[gone_[k].quay], m_, a[0], .0015f * std::sin(t_ * 9 + float(k)), a[1], about(1, std::atan2(-(c[1] - b[1]), c[0] - b[0]))));
        }
        if (phase_ == Over && lara_) {              // the prize: it is hers for as long as it stands
            const float up = 1 - smooth((t_ - 6.2f) / 1.4f), w = mix(.42f, .05f, up);
            put(e, thing_at(p.at, "tt_top0", m_, .02f * std::sin(t_ * 1.3f), 0, .015f * std::cos(t_ * 1.1f), about(1, t_ * 3.1f) * about(0, w) * about(1, t_ * 38 * up), 0xFFFFFFFF, .62f));
        }
    }
};

std::unique_ptr<Thing> make_tt(const std::string& what, const float* p) {
    const auto is = [&](const char* s) { return what == s; };
    if (is("tt_train")) return std::make_unique<Drive>(p);
    if (is("tt_horse")) return std::make_unique<Push>(p);
    if (is("tt_talk")) return std::make_unique<Chat>();
    if (is("h_tt_game")) return std::make_unique<LastBoat>();
    if (is("tt_hospital")) return std::make_unique<Says>(std::vector<std::string>{"tt_ward_1", "tt_ward_2", "tt_ward_3"}, nullptr, p);
    return nullptr;
}
const Registered kToys("tt_", make_tt), kToysOrders("h_tt_", make_tt);
