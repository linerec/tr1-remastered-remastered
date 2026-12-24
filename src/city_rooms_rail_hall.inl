// The booking hall of Kingsmere Central; a part of city_rooms_rail.cpp (namespace play, unnamed). The trains are the real ones
// (city_moves.h): the board shows them, the loudspeaker calls them, and with a ticket Lara can sit in one (city_bus.cpp) as far as
// the tunnel.

// ------------------------------------------------------------------------------------------------ what a station knows of its trains
// A service keeps its identity across midnight, speed changes and long absences.
// The timetable and the loudspeaker use the very same snapshot of the railway.
struct Timetable {
    static constexpr float kRound = TrainClock::period;
    TrainClock rail, anchor;
    float next[2] = {158, 348};                             // until each leaves
    float wait[2] = {-1, -1}, pace[2] = {};                 // standing: until it leaves; metres a second, below 0 as it leaves
    bool there[2] = {};                                     // out of the hill
    float gone = 999, left_at = 0;                          // seconds since the last one left, and at what o'clock
    float rate = 20 / 3600.f;                               // hours of the town in one second
    float hour = -1;
    int number[2] = {-1, -1};                               // of the departure that comes next
    float due[2][4] = {};                                   // at what o'clock the next four leave
    // At what o'clock it is so many seconds of the railway later: they run on into the night as far as the stop, and wait there.
    float later(float s) const {
        double h = (std::max)(0.f, hour);
        float run = anchor.until(TrainClock::hold);
        while (s > run) {
            h += double(run) * rate; s -= run; run = kRound;
            const float at_ = float(std::fmod(h, 24.));
            if (TrainClock::night(at_)) h += 5.2 - at_;
        }
        return float(std::fmod(h + double(s) * rate, 24.));
    }
    void step(Play& pl, float dt) {
        const float speed = float(year::rate()) * 20 / 3600;
        TrainAt t[3];
        const float o[3] = {};
        const int n = moves_heard(o, t, &rail);
        if (n < 0) rail.advance(dt, pl.hour);               // standalone rooms without a railway
        // A held sky stops the town clock, not the trains. Measure the service from the
        // first sample at that hour so its posted time cannot creep backwards.
        const bool reset = hour != pl.hour || speed != rate || rail.rounds < anchor.rounds
                        || (rail.rounds == anchor.rounds && rail.phase < anchor.phase);
        if (reset) anchor = rail;
        hour = pl.hour;
        rate = speed;
        bool went = false;
        for (int i = 0; i < 2; ++i) {
            there[i] = false; wait[i] = -1; pace[i] = 0;
            for (int k = 0; k < n; ++k) if (t[k].train == i) { there[i] = true; wait[i] = t[k].wait; pace[i] = t[k].speed; }
            next[i] = rail.until(TrainClock::departure[i]);
            const int now = rail.count(i);
            const int past = number[i] < 0 || now < number[i] ? 4 : now - number[i];
            went = went || past != 0;
            number[i] = now;
            if (!reset && !past) continue;
            const int elapsed = now - anchor.count(i);
            // Keep sub-minute drift from flipping a leaf back and forth at a rounding boundary.
            for (int k = 0; k < 4; ++k) {
                const float real = later(anchor.until(TrainClock::departure[i]) + kRound * float(elapsed + k));
                const float said = past + k < 4 ? due[i][past + k] : -1.f;
                due[i][k] = said >= 0 && std::fabs(std::remainder(real - said, 24.f)) < .0125f ? said : real;
            }
        }
        gone = kRound - (std::max)(next[0], next[1]);
        if (went) left_at = std::fmod(hour - gone * rate + 24, 24.f);
    }
    int first() const { return next[0] < next[1] ? 0 : 1; }
    float at(int i, int k) const { return due[i][k & 3]; }  // the k-th departure of train i from now on: at what o'clock, 0..24
    int to(int i, int k) const { return i * 4 + ((number[i] + k) * 3 + i + 4) % 4; }      // and where it goes
} times;
struct Town { const char* board; const wchar_t *en, *ko; float fare; const wchar_t *end_en, *end_ko; };
const Town kTo[8] = {
    {"MARSH END", L"Marsh End", L"\ub9c8\uc2dc\uc5d4\ub4dc", 1.80f, L"Marsh End, 24 minutes. The platform is very fine. Everything else is under water until Thursday.",
        L"\ub9c8\uc2dc\uc5d4\ub4dc, 24\ubd84. \uc2b9\uac15\uc7a5\uc740 \ud6cc\ub96d\ud558\ub2e4. \ub098\uba38\uc9c0\ub294 \ubaa9\uc694\uc77c\uae4c\uc9c0 \ubb3c\uc5d0 \uc7a0\uaca8 \uc788\ub2e4."},
    {"SHIPLEY HALT", L"Shipley Halt", L"\uc2dc\ud50c\ub9ac \ud640\ud2b8", 2.10f, L"Shipley Halt, 31 minutes. One bench, one timetable, one sheep. They had been expecting somebody else.",
        L"\uc2dc\ud50c\ub9ac \ud640\ud2b8, 31\ubd84. \ubca4\uce58 \ud558\ub098, \uc2dc\uac04\ud45c \ud558\ub098, \uc591 \ud55c \ub9c8\ub9ac. \ub2e4\ub978 \uc0ac\ub78c\uc744 \uae30\ub2e4\ub9ac\ub358 \ub208\uce58\ub2e4."},
    {"UPPER BARROW", L"Upper Barrow", L"\uc5b4\ud37c \ubc30\ub85c", 3.60f, L"Upper Barrow, 48 minutes. The barrow is prehistoric, sealed and signposted. She behaved.",
        L"\uc5b4\ud37c \ubc30\ub85c, 48\ubd84. \uc120\uc0ac \uc2dc\ub300 \ubb34\ub364\uc740 \ubd09\ud574\uc838 \uc788\uace0 \uc548\ub0b4\ud310\ub3c4 \uc788\ub2e4. \uc774\ubc88\uc5d0\ub294 \uc58c\uc804\ud788 \uad6c\uacbd\ub9cc \ud588\ub2e4."},
    {"ST ORRIN", L"St Orrin", L"\uc138\uc778\ud2b8 \uc624\ub9b0", 1.20f, L"St Orrin, 9 minutes. The saint is not in on weekdays.", L"\uc138\uc778\ud2b8 \uc624\ub9b0, 9\ubd84. \uc131\uc778\uc740 \ud3c9\uc77c\uc5d0 \uc790\ub9ac\ub97c \ube44\uc6b4\ub2e4."},
    {"LONDON", L"London", L"\ub7f0\ub358", 14.50f, L"London, two hours and ten minutes. It rained and nobody spoke. She had missed nothing.",
        L"\ub7f0\ub358, \ub450 \uc2dc\uac04 \uc2ed \ubd84. \ube44\uac00 \uc654\uace0 \uc544\ubb34\ub3c4 \ub9d0\uc744 \uac78\uc9c0 \uc54a\uc558\ub2e4. \uadf8\ub300\ub85c\uc600\ub2e4."},
    {"WESTBOROUGH", L"Westborough", L"\uc6e8\uc2a4\ud2b8\ubc84\ub7ec", 1.60f, L"Westborough, 17 minutes. She walked round it. It took the time between two trains.",
        L"\uc6e8\uc2a4\ud2b8\ubc84\ub7ec, 17\ubd84. \ud55c \ubc14\ud034 \ub3cc\uc558\ub2e4. \uae30\ucc28 \ud55c \ub300\uc640 \ub2e4\uc74c \uae30\ucc28 \uc0ac\uc774\uba74 \ucda9\ubd84\ud588\ub2e4."},
    {"COLDHARBOUR", L"Coldharbour", L"\ucf5c\ub4dc\ud558\ubc84", 3.20f, L"Coldharbour, 42 minutes. It is a harbour, and otherwise as described.", L"\ucf5c\ub4dc\ud558\ubc84, 42\ubd84. \ud56d\uad6c\uac00 \ub9de\uace0, \uc774\ub984\ub300\ub85c \ucd94\uc6e0\ub2e4."},
    {"NETHERFOLD", L"Netherfold", L"\ub124\ub354\ud3f4\ub4dc", 2.40f, L"Netherfold, 26 minutes. There was a fete. She won a marrow and left it on the luggage rack.",
        L"\ub124\ub354\ud3f4\ub4dc, 26\ubd84. \ub9c8\uc744 \uc794\uce58\uac00 \uc788\uc5c8\ub2e4. \uacbd\ud488\uc73c\ub85c \ud0c4 \ud638\ubc15\uc740 \uc120\ubc18\uc5d0 \ub450\uace0 \ub0b4\ub838\ub2e4."}};
std::wstring town(int i) { return ko() ? kTo[i & 7].ko : kTo[i & 7].en; }
std::wstring oclock(float h) {
    const int m = (int(std::lround(h * 60)) % 1440 + 1440) % 1440;
    wchar_t s[16];
    swprintf_s(s, L"%d.%02d", m / 60, m % 60);
    return s;
}

// ------------------------------------------------------------------------------------------------ the loudspeaker; it also keeps the timetable
class Announcer final : public Thing {
    Mark horn_;
    float quiet_ = 20, due_ = -1, speaks_ = -9;             // speaks: the voice, for so long yet
    bool came_[2] = {}, goes_[2] = {};                      // called already, this time
    std::string key_;
    int town_ = 0;
    bool call(Play& p, const char* key, int to) {
        if (quiet_ > 0 || due_ >= 0) return false;
        key_ = key; town_ = to & 7; due_ = 1.7f; quiet_ = 12;
        p.sound("pr_dong", horn_.p, .8f);
        return true;
    }
    // Recorded, in English whatever the text is in (speech.h): a station waits for nobody, so it speaks to whoever is busy as well.
    // The line stands on the screen when she can read it, and where there is no recording it is all there is.
    void speak(Play& p) {
        std::string line = key_ + "|";
        for (const wchar_t* c = kTo[town_].en; *c; ++c) line += char(*c);
        float o[3] = {};
        speaks_ = 0;
        if (p.outside && horn_.there) {
            p.outside(p.ctx, horn_.p[0], horn_.p[1], horn_.p[2], o);
            const float level[3] = {float(kX) * 1024 + o[0], 2560 - o[1], float(kZ) * 1024 + o[2]};
            speaks_ = float(speech::announce(speech::key("station", line.c_str()), level, p.name == "booking_hall" ? 1.f : .3f)) / 1000;
            quiet_ = (std::max)(quiet_, speaks_ + 2);       // never two at once, however long it is
        }
        const bool read = !p.busy() || p.seated();
        if (read) p.say(key_, town(town_));
        // A turn of the test brings no sound home: that the recording was found and begun stands here, how it sounds only an ear can say.
        if (cfg_testing()) log("rooms: the loudspeaker of %s: %s, %d ms%s, %.1f m from her, %s", p.name.c_str(), line.c_str(), int(speaks_ * 1000 + .5f), speaks_ > 0 ? "" : " (no recording)",
            std::hypot(std::hypot(horn_.p[0] - p.lara[0], horn_.p[1] - p.lara[1] - 1.6f), horn_.p[2] - p.lara[2]), read ? "with its text" : "without text, she is busy");
    }
public:
    ~Announcer() override {                                 // she leaves the room; what was said last may still be ringing
        if (speaks_ > -2) speech::hush_hall(600);
        if (speaks_ > 0 && cfg_testing()) log("rooms: the loudspeaker: she leaves, it is silenced %.1f s before its end", speaks_);
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override {
        if (!horn_.there) horn_ = p.mark("bh_horn");
        times.step(p, dt);
        if (p.name == "booking_hall") { p.music = "amb_concourse"; p.music_gain = .8f; memcpy(p.music_p, horn_.p, sizeof p.music_p); }
        quiet_ -= dt; speaks_ -= dt;
        if (due_ >= 0 && (due_ -= dt) < 0) { due_ = -1; speak(p); }
        for (int i = 0; i < 2; ++i) {
            // Each train twice in its six minutes: as it brakes, and half a minute before it goes. It is out of the hill a whole minute
            // before it is here, and what cannot be called at once, because the other one is being called, is called after that.
            const float w = times.wait[i];
            if (!times.there[i]) came_[i] = goes_[i] = false;
            else if (w < 0 && times.pace[i] > 0 && times.pace[i] < 14.5f && !came_[i]) came_[i] = call(p, i ? "bh_ann_in2" : "bh_ann_in1", times.to(i, 0));
            else if (w > 9 && w < 35 && !goes_[i] && !TrainClock::night(p.hour)) goes_[i] = call(p, i ? "bh_ann_go2" : "bh_ann_go1", times.to(i, 0));
        }
    }
};

// ------------------------------------------------------------------------------------------------ the flap board
std::vector<std::string> board_rows(float rain) {           // o'clock, where to, platform, and what one thinks of it: the next five
    struct Go { float s; int i, k; } go[8];
    for (int i = 0; i < 2; ++i) for (int k = 0; k < 4; ++k) go[i * 4 + k] = {times.next[i] + Timetable::kRound * float(k), i, k};
    std::sort(go, go + 8, [](const Go& a, const Go& b) { return a.s < b.s; });
    std::vector<std::string> out;
    for (int r = 0; r < 5; ++r) {
        const Go& g = go[r];
        const int to = times.to(g.i, g.k), m = (int(std::lround(times.at(g.i, g.k) * 60)) % 1440 + 1440) % 1440;
        const float w = g.k ? -1.f : times.wait[g.i];
        static const char* const more[] = {"ON TIME", "NEARLY", "ON TIME", "SHEEP", "ON TIME", "HOPEFUL", "ON TIME"};
        const char* const note = w >= 0 && w < 12 ? "DOORS" : w >= 0 && w < 45 ? "LEAVING" : w >= 0 ? "WAITING" : rain > .5f && g.k == 0 ? "WET" : more[(to * 5 + m / 60) % 7];
        char s[48];
        snprintf(s, sizeof s, "%02d.%02d  %-13s  %d    %-9s", m / 60, m % 60, kTo[to].board, g.i + 1, note);
        out.push_back(s);
    }
    return out;
}
class Board final : public Thing {
    static constexpr int kCols = 34, kRows = 5, kCw = 24, kCh = 50, kW = kCols * kCw, kH = kRows * kCh;
    static const char* leaves() { return " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,'"; }
    Mark at_;
    uint8_t now_[kRows][kCols] = {}, want_[kRows][kCols] = {};
    float tick_ = 0, think_ = 0, rattle_ = 0;
    bool stale_ = true, fresh_ = true;
    std::vector<uint8_t> glyph_;                            // coverage, one leaf beside the other
    std::vector<uint32_t> px_;
    uint64_t of_ = 1;
    static int leaf(char c) { const char* const q = c ? strchr(leaves(), c) : nullptr; return q ? int(q - leaves()) : 0; }
    void letters() {
        if (!glyph_.empty()) return;
        const int n = int(strlen(leaves()));
        paint::Canvas c(kCw * n, kCh, 0xFF000000);
        for (int i = 0; i < n; ++i) c.text(std::wstring(1, wchar_t(leaves()[i])), L"Arial", 35, 0xFFFFFFFF, float(i * kCw) - 10, 4, float(kCw) + 20, paint::Canvas::CENTRE, true, false, false, .82f);
        const auto& px = c.rgba();
        glyph_.assign(size_t(kCw) * size_t(n) * kCh, 0);
        for (size_t i = 0; i < glyph_.size() && i < px.size(); ++i) glyph_[i] = uint8_t(px[i] & 255);
    }
    void think(Play& p) {                                   // what ought to stand there
        const auto rows = board_rows(p.rain);
        for (int r = 0; r < kRows; ++r) for (int c = 0; c < kCols; ++c) want_[r][c] = uint8_t(leaf(c < int(rows[size_t(r)].size()) ? rows[size_t(r)][size_t(c)] : ' '));
        if (fresh_) {                                       // she comes in while it is turning: no two leaves have the same way to go
            fresh_ = false;
            const int n = int(strlen(leaves()));
            for (int r = 0; r < kRows; ++r) for (int c = 0; c < kCols; ++c) if (want_[r][c]) now_[r][c] = uint8_t((want_[r][c] + n - 5 - (r * 11 + c * 17) % 23) % n);
        }
    }
    void draw() {
        letters();
        px_.resize(size_t(kW) * kH);
        const int n = int(strlen(leaves()));
        for (int r = 0; r < kRows; ++r) for (int c = 0; c < kCols; ++c) {
            const bool time = c < 5, note = c > 26;
            const int fr = time ? 255 : note ? 250 : 244, fg = time ? 206 : note ? 214 : 242, fb = time ? 74 : note ? 150 : 232;
            const int g = now_[r][c] % n;
            const bool turning = now_[r][c] != want_[r][c];
            for (int y = 0; y < kCh; ++y) {
                const int q = turning && y > kCh / 2 ? (g + n - 1) % n : g;        // while it turns the lower half still shows the leaf before
                const float shade = y < 3 || y > kCh - 4 ? 0.f : y == kCh / 2 || y == kCh / 2 + 1 ? .25f : y < kCh / 2 ? 1.f : .90f;
                for (int x = 0; x < kCw; ++x) {
                    const bool gap = x < 1 || x > kCw - 2;
                    const float k = float(glyph_[size_t(y) * size_t(kCw * n) + size_t(q * kCw + x)]) / 255.f, b = gap ? 6.f : 26.f * shade + 4;
                    const auto m = [&](int f) { return uint32_t((std::min)(255.f, b + (float(f) - b) * k * (gap ? .2f : shade))); };
                    px_[size_t(r * kCh + y) * kW + size_t(c * kCw + x)] = 0xFF000000u | m(fb) << 16 | m(fg) << 8 | m(fr);
                }
            }
        }
        ++of_;
    }
public:
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override {
        if (!at_.there) at_ = p.mark("bh_flap");
        rattle_ -= dt;
        if ((think_ -= dt) <= 0) { think_ = .5f; think(p); }
        if ((tick_ += dt) < 1 / 16.f) return;
        tick_ = 0;
        const int n = int(strlen(leaves()));
        int turning = 0;
        for (int r = 0; r < kRows; ++r) for (int c = 0; c < kCols; ++c) if (now_[r][c] != want_[r][c]) { now_[r][c] = uint8_t((now_[r][c] + 1) % n); ++turning; }
        if (turning > 4 && rattle_ <= 0) { rattle_ = 1.2f; float m[3]; at_mark(at_, 2.6f, .8f, 0, m); p.sound("pr_flap", m, turning > 40 ? 1.f : .6f); }
        if (turning) stale_ = true;
        if (stale_ || px_.empty()) { draw(); stale_ = turning > 0; }
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        if (!at_.there || px_.empty()) return;
        roomgl::Screen q;
        q.room = p.at; q.picture = canvas("bh_flap", kW, kH, px_, of_);
        if (q.picture < 0) return;
        float b[3], c[3];
        at_mark(at_, 0, 0, 0, q.o); at_mark(at_, 5.30f, 0, 0, b); at_mark(at_, 0, 1.62f, 0, c);
        for (int k = 0; k < 3; ++k) { q.u[k] = b[k] - q.o[k]; q.v[k] = c[k] - q.o[k]; }
        q.glow = .42f; q.rough = .5f;
        s.push_back(q);
    }
};

// ------------------------------------------------------------------------------------------------ a ticket
std::atomic<int> ticket{-1};                                // where to; -1 none
int ticket_day = -1;                                        // it is good for the day it was sold on
#if __has_include("city_bus.h") || defined(ROOMS_RAIL_BOARDS)
constexpr bool kBoards = true;                              // there is somebody who carries her (city_bus.cpp)
#else
constexpr bool kBoards = false;
#endif
class Buy final : public Thing {
    static constexpr int kPw = 760, kPh = 420;
    int to_ = 1, stage_ = 9;                                // 0 she chooses, 1 it is printed, 9 nothing
    float t_ = 0, at_[3];
    std::vector<uint32_t> px_;
    uint64_t of_ = 0;
    int day_ = 0;
    void draw() {
        using paint::Canvas;
        Canvas c(kPw, kPh);
        const Town& q = kTo[to_ & 7];
        const uint32_t ink = 0xFF2C221C;
        c.box(0, 0, kPw, kPh, to_ == 4 ? 0xFFDDE6D2 : 0xFFE6CC94, 14);
        c.speckle(uint32_t(to_) + 40, .09f);
        c.box(0, 150, kPw, 58, to_ == 4 ? 0xFFB9CDB0 : 0xFFD69A5C);
        c.text(L"SOUTH MERE RAILWAY", L"Georgia", 34, ink, 0, 22, kPw, Canvas::CENTRE, true);
        c.text(L"KINGSMERE CENTRAL  to", L"Georgia", 24, ink, 0, 76, kPw, Canvas::CENTRE);
        c.text(std::wstring(q.board, q.board + strlen(q.board)), L"Georgia", 46, ink, 0, 150, kPw, Canvas::CENTRE, true);
        wchar_t s[32];
        c.text(L"STANDARD CLASS", L"Arial", 20, ink, 44, 230, 300, Canvas::LEFT, true);
        c.text(L"SINGLE", L"Arial", 20, ink, 44, 258, 300, Canvas::LEFT, true);
        swprintf_s(s, L"\u00a3%.2f", q.fare);
        c.text(s, L"Georgia", 42, ink, 400, 226, 316, Canvas::RIGHT, true);
        c.text(L"Available on the day of issue only. Not transferable to persons, dogs or purposes.", L"Georgia", 15, ink, 0, 304, kPw, Canvas::CENTRE, false, true);
        swprintf_s(s, L"%05d", 4100 + day_ * 7 + to_);
        c.text(s, L"Courier New", 30, 0xFF9A2A22, 0, 346, kPw - 40, Canvas::RIGHT, true);
        c.text(s, L"Courier New", 30, 0xFF9A2A22, 40, 346, 300, Canvas::LEFT, true);
        if (stage_ == 1) {                                  // the date, pressed through the card
            const auto d = almanac::date(day_);
            swprintf_s(s, L"%02d.%02d.97", d.day, d.month);
            c.turn(-90, 736, 200);
            c.text(s, L"Courier New", 26, 0xC0281E2A, 616, 190, 240, Canvas::CENTRE, true);
        }
        px_ = c.rgba();
        ++of_;
    }
public:
    explicit Buy(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        t_ = 0; day_ = p.day; stage_ = 9;
        if (!kBoards) { p.say("bh_ticket_shut"); return; }
        if (ticket >= 0 && ticket_day != p.day) ticket = -1;
        if (ticket >= 0) { p.say("bh_ticket_have", town(ticket)); return; }
        stage_ = 0;
        to_ = times.to(times.first(), 0);                   // the one that goes next is on top
        draw();
        p.say("bh_ticket_pick");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (stage_ == 9) return false;
        if (stage_ == 1) { if (t_ < 1.6f || (t_ < 6 && !pressed && !(fresh & WALK))) return true; stage_ = 9; return false; }
        if ((fresh & (FWD | BACK)) && t_ > .3f) { stage_ = 9; return false; }
        p.hints = {{L"{leftright}", "bh_key_town"}, {L"{use}", "bh_key_buy"}};
        if (const int go = (fresh & RIGHT ? 1 : 0) - (fresh & LEFT ? 1 : 0)) { to_ = (to_ + go + 8) & 7; p.sound("pr_card", at_, .6f); draw(); }
        if (pressed && t_ > .35f) {
            stage_ = 1; t_ = 0;
            ticket = to_; ticket_day = p.day;
            p.sound("pr_ticket", at_, 1);
            static const char* const said[] = {"bh_sold_1", "bh_sold_2", "bh_sold_3"};
            p.say(to_ == 4 ? "bh_sold_london" : said[(to_ + p.day) % 3]);
            draw();
        }
        return true;
    }
    bool page(std::vector<uint32_t>& rgba, int& w, int& h, uint64_t& of) override {
        if (stage_ == 9 || px_.size() != size_t(kPw) * kPh) return false;
        rgba = px_; w = kPw; h = kPh; of = of_;
        return true;
    }
};

// ------------------------------------------------------------------------------------------------ and the train that goes with it
// Of the doors under the arch: which platform, and that one gets there by the great stair.
class Arch final : public Thing {
public:
    void begin(Play& p) override {
        const int to = ticket_day == p.day ? ticket.load() : -1;
        if (!kBoards) p.say("bh_ride_shut");
        else if (to < 0) p.say("bh_ride_none");
        else p.say(to >> 2 ? "bh_ride_on2" : "bh_ride_on1", oclock(times.at(to >> 2, 0)));
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};
constexpr int kPw = 960, kPh = 540;
std::vector<uint32_t> glass() {                             // the window of a carriage from within: what is not frame is empty
    using paint::Canvas;
    Canvas c(kPw, kPh);
    const uint32_t wall = 0xFF6E5C46, dim = 0xFF2A2420, alu = 0xFF9FA3A2;
    c.box(0, 0, kPw, 70, 0xFF4A3E32); c.box(0, 446, kPw, kPh - 446, wall);
    c.box(0, 60, 78, 400, 0xFF5E4E3C); c.box(kPw - 78, 60, 78, 400, 0xFF5E4E3C);
    c.frame(56, 48, kPw - 112, 422, wall, 24, 62);
    c.frame(66, 58, kPw - 132, 402, dim, 9, 46);
    c.frame(74, 66, kPw - 148, 386, alu, 8, 40);
    c.box(82, 142, kPw - 164, 7, alu); c.box(82, 149, kPw - 164, 3, dim);            // the part that slides, and has not since Easter
    c.box(kPw * .5f - 40, 126, 80, 18, alu, 6);
    c.box(150, 476, kPw - 300, 64, 0xFFB9B2A0, 8); c.box(150, 532, kPw - 300, 8, dim, 4);                  // the little table
    c.box(560, 488, 92, 34, 0xFFE6CC94, 3); c.box(560, 500, 92, 9, 0xFFD69A5C);                              // her ticket on it
    c.box(100, 384, 176, 52, 0xF0F4EFE0, 4);
    c.text(L"DO NOT LEAN OUT", L"Arial", 15, 0xFF9A2A22, 100, 389, 176, Canvas::CENTRE, true);
    c.text(L"The hedges have complained.", L"Arial", 11, 0xFF2C221C, 100, 411, 176, Canvas::CENTRE);
    return c.rgba();
}
std::vector<uint32_t> dark(int to, bool words) {            // the tunnel, and what the place was like
    paint::Canvas c(kPw, kPh, 0xFF050506);
    if (words) c.text(ko() ? kTo[to & 7].end_ko : kTo[to & 7].end_en, ko() ? L"Malgun Gothic" : L"Georgia", 25, 0xFFE8DEC8, 130, 214, kPw - 260, paint::Canvas::CENTRE, false, false, true);
    return c.rgba();
}

// ------------------------------------------------------------------------------------------------ four pictures in four minutes
// The eye of the booth is hers for a moment; what is on the screen when it flashes is the photograph (over(), render thread).
constexpr int kSnapW = 168, kSnapH = 200;
struct Snap { int want = -1; bool done[4] = {}; std::vector<uint32_t> px[4]; };
std::mutex snap_gate;
Snap snap;
class Booth final : public Thing {
    static constexpr int kPw = 200, kPh = 892;
    static constexpr float kFirst = 2.6f, kGap = 1.7f, kOver = kFirst + 4 * kGap;
    Mark eye_, sit_, strip_;
    float t_ = 99, home_[3] = {};
    bool in_ = false, there_ = false, page_ = false, have_ = false;            // in_: before the lens; there_: her body is in the booth
    int16_t turned_ = 0;
    std::vector<uint32_t> px_;
    uint64_t of_ = 1;
    static void want(int i) { const std::lock_guard<std::mutex> hold(snap_gate); snap.want = i; }
    void place(Play& p, const float* to, bool turn, float yaw) {               // Lara herself, in metres of the room
        uint8_t* const item = tr1::lara_item();
        if (!item || !p.outside) return;
        float a[3], b[3], c[3];
        p.outside(p.ctx, 0, 0, 0, a); p.outside(p.ctx, to[0], to[1], to[2], b); p.outside(p.ctx, p.lara[0], p.lara[1], p.lara[2], c);
        for (int k = 0; k < 3; ++k) {
            int32_t& q = *reinterpret_cast<int32_t*>(item + tr1::ITEM_POS_X + 4 * k);
            q += int32_t(std::lround(k == 1 ? c[1] - b[1] : b[k] - c[k]));       // the level's y points down
        }
        memcpy(p.lara, to, sizeof p.lara);
        if (turn) {
            p.outside(p.ctx, std::sin(yaw), 0, std::cos(yaw), b);
            *reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y) = int16_t(std::lround(std::atan2(b[0] - a[0], b[2] - a[2]) * 32767.f / kPi));
        }
        *reinterpret_cast<int16_t*>(item + tr1::ITEM_SPEED) = 0;
    }
    // Back to where she stood, and only when this thing is over: as long as it has her eyes the rooms hold her body where it is
    // (city_rooms.cpp), and whoever moves her earlier leaves her in the booth.
    void out(Play& p) {
        if (in_) { in_ = false; want(-1); }
        if (!there_) return;
        there_ = false;
        if (std::hypot(p.lara[0] - sit_.p[0], p.lara[2] - sit_.p[2]) > 1.f) return;           // somebody has taken her away: she is his
        place(p, home_, false, 0);
        if (uint8_t* const item = tr1::lara_item()) *reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y) = turned_;
    }
    void strip() {                                          // the four, one under the other, on their paper
        px_.assign(size_t(kPw) * kPh, 0xFFE6F0F2u);
        const std::lock_guard<std::mutex> hold(snap_gate);
        for (int i = 0; i < 4; ++i)
            for (int y = 0; y < kSnapH; ++y) for (int x = 0; x < kSnapW; ++x)
                px_[size_t(18 + i * 217 + y) * kPw + size_t(16 + x)] = snap.done[i] ? snap.px[i][size_t(y) * kSnapW + size_t(x)] : 0xFF54585Cu;
        ++of_;
    }
public:
    bool exact() const override { return true; }            // the strip is taken from the screen
    bool onlooker() const override { return in_; }            // and she is on it
    void begin(Play& p) override {
        eye_ = p.mark("bh_eye"); sit_ = p.mark("bh_sit"); strip_ = p.mark("bh_strip");
        t_ = 99; page_ = false;
        if (!eye_.there || !sit_.there) return;
        { const std::lock_guard<std::mutex> hold(snap_gate); snap = Snap(); }
        t_ = 0; have_ = false; in_ = there_ = true;
        memcpy(home_, p.lara, sizeof home_);
        if (const uint8_t* const item = tr1::lara_item()) turned_ = *reinterpret_cast<const int16_t*>(item + tr1::ITEM_ROT_Y);
        const float seat[3] = {sit_.p[0], p.lara[1], sit_.p[2]};
        place(p, seat, true, sit_.yaw);
        p.sound("coin_in", eye_.p, .8f);
        p.say("bh_booth_go");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        if (t_ > 60) return false;
        const float was = t_;
        t_ += dt;
        const auto at = [&](float s) { return was < s && t_ >= s; };
        if (in_ && (fresh & (WALK | JUMP)) && t_ > .6f) { out(p); t_ = 99; p.say("bh_booth_quit"); return false; }
        for (int i = 0; in_ && i < 4; ++i) {
            const float s = kFirst + kGap * float(i);
            if (at(s - .62f)) p.sound("pr_flash", eye_.p, 1);
            if (at(s)) want(i);
        }
        if (in_ && t_ >= kOver) {
            in_ = false; want(-1);
            { const std::lock_guard<std::mutex> hold(snap_gate); have_ = snap.done[0] || snap.done[1] || snap.done[2] || snap.done[3]; }
            if (!have_) { out(p); t_ = 99; p.say("bh_booth_out"); return false; }  // it takes the money and thinks about it
            p.sound("pr_strip", strip_.p, 1);
            p.say("bh_booth_wait");
        }
        if (at(kOver + 3.6f)) { strip(); page_ = true; p.say("bh_booth_done"); }
        if (page_ && t_ > kOver + 4.4f && (pressed || (fresh & WALK) || t_ > kOver + 24)) { out(p); page_ = false; t_ = 99; return false; }
        return true;
    }
    void idle(Play& p, float) override { out(p); page_ = false; t_ = 99; }
    bool view(float* from, float* look) override {
        if (t_ > 60 || !eye_.there) return false;
        if (!in_) {                                         // outside, at the slot
            const float k = ease((t_ - kOver) / .8f);
            at_mark(strip_, .25f, .55f + .1f * k, 1.25f - .3f * k, from); at_mark(strip_, 0, .1f, 0, look);
            return true;
        }
        // One she is ready for; one while she looks for the light; one from much too near; one of the top of her head.
        static const float pose[4][4] = {{.0f, 1.57f, .92f, 1.55f}, {.20f, 1.60f, .86f, 1.56f}, {.04f, 1.62f, .52f, 1.60f}, {-.03f, 1.98f, .74f, 1.66f}};     // aside, high, before her; where it looks
        const int i = (std::max)(0, (std::min)(3, int((t_ - kFirst + 1.0f) / kGap)));
        at_mark(sit_, pose[i][0], pose[i][1], pose[i][2], from);
        at_mark(sit_, i == 1 ? .06f : 0.f, pose[i][3], 0, look);
        return true;
    }
    bool page(std::vector<uint32_t>& rgba, int& w, int& h, uint64_t& of) override {
        if (!page_ || px_.size() != size_t(kPw) * kPh) return false;
        rgba = px_; w = kPw; h = kPh; of = of_;
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        if (!have_ || in_ || !strip_.there || px_.empty()) return;             // what she has looked at sticks out of the slot
        roomgl::Screen q;
        q.room = p.at; q.picture = canvas("bh_strip", kPw, kPh, px_, of_);
        if (q.picture < 0) return;
        float b[3], c[3];
        at_mark(strip_, -.021f, -.02f, .006f, q.o); at_mark(strip_, .021f, -.02f, .006f, b); at_mark(strip_, -.021f, .167f, -.004f, c);
        for (int k = 0; k < 3; ++k) { q.u[k] = b[k] - q.o[k]; q.v[k] = c[k] - q.o[k]; }
        q.rough = .3f;
        s.push_back(q);
    }
};

// ------------------------------------------------------------------------------------------------ the scales
class Scales final : public Thing {
    Mark card_;
    float t_ = 99;
    int n_ = 0;
public:
    void begin(Play& p) override { card_ = p.mark("bh_card"); t_ = 0; p.sound("pr_weigh", card_.p, 1); }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        const float was = t_;
        t_ += dt;
        if (was < 2.5f && t_ >= 2.5f) {
            static const char* const said[] = {"bh_weigh_1", "bh_weigh_2", "bh_weigh_3", "bh_weigh_4", "bh_weigh_5"};
            static const wchar_t* const w[2][5] = {{L"9 st 2 lb", L"9 st 11 lb", L"9 st 2 lb", L"10 st 6 lb", L"9 st 1 lb"}, {L"58kg", L"62kg", L"58kg", L"66kg", L"57kg"}};
            const int k = (n_++ + p.day) % 5;
            p.say(said[k], w[ko()][k]);
        }
        return t_ < 5.5f && !((fresh & WALK) && t_ > 3);    // the coin is in: it will be told
    }
    void idle(Play&, float) override { t_ = 99; }
    bool view(float* from, float* look) override {
        if (!card_.there || t_ > 5.5f) return false;
        const float k = ease((t_ - 1.9f) / .8f);
        at_mark(card_, .10f, mix(.94f, .16f, k), mix(.62f, .38f, k), from); at_mark(card_, 0, mix(.89f, .05f, k), mix(-.05f, 0, k), look);     // the dial, then what comes out below it
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!card_.there || t_ < 2.35f || t_ > 60) return;
        float c[3];
        at_mark(card_, 0, .055f - .055f * ease((t_ - 2.35f) / .12f), .006f, c);
        put(e, p.at, "bh_card", c, card_.yaw, .06f, .12f);
    }
};
