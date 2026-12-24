// Part of city_rooms_trade.cpp: Victory Video. One takes a box from the shelf, Kelvin winds the tape back in a red sports car, and
// one watches it: in the front row at the back of the shop, or on whatever television asks city_rooms_trade.h.
struct Film {
    const char *key, *card;
    uint32_t colour;
    int year, minutes;
    const wchar_t *cert, *genre, *genre_ko, *title_ko, *box, *box_ko, *note, *note_ko, *verdict, *verdict_ko;
};
#include "city_rooms_trade_films.inl"
constexpr int kStock = int(sizeof kFilms / sizeof kFilms[0]);
constexpr double kCard = 7;                         // seconds the card of the film stands after "The Last Chip"

struct Kept { std::mutex gate; tapes::Lent lent; } kept_;
int hand_ = -1;                                     // the box she carries about the shop
std::wstring title_of(int film, bool ko) {
    if (film < 0 || film >= kStock) return L"";
    if (ko) return kFilms[film].title_ko;
    std::wstring s;
    bool first = true;
    for (const char* c = kFilms[film].card; *c; ++c) {      // THE MAN WHO|RETURNED A DRILL
        if (*c == '|' || *c == ' ') { s += L' '; first = true; continue; }
        s += first || *c < 'A' ? wchar_t(*c) : wchar_t(*c + 32);
        first = false;
    }
    for (const wchar_t* w : {L" And ", L" A ", L" Of ", L" The ", L" Who "}) if (const size_t i = s.find(w); i != std::wstring::npos) s[i + 1] = wchar_t(s[i + 1] + 32);
    return s;
}
std::wstring weekday(int day) {                     // of 1997: the first of January was a Wednesday
    static const wchar_t* const en[7] = {L"Sunday", L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday"};
    static const wchar_t* const ko[7] = {L"\uc77c\uc694\uc77c", L"\uc6d4\uc694\uc77c", L"\ud654\uc694\uc77c", L"\uc218\uc694\uc77c", L"\ubaa9\uc694\uc77c", L"\uae08\uc694\uc77c", L"\ud1a0\uc694\uc77c"};
    return (quest_in_korean() ? ko : en)[(day + 3) % 7];
}

// ------------------------------------------------------------------------------------------------ the backs of the boxes
class Boxes final : public Thing {
    float at_[3], t_ = 0;
    int now_, asked_ = -1, there_ = -1;
    bool ko_ = false, on_ = false;
    Later work_;
    Pixels px_;
    uint64_t stamp_ = 0;
    static constexpr int W = 1176, H = 900;
    static Pixels paint_(int k, bool ko, const Raw& front) {
        const Film& f = kFilms[k];
        paint::Canvas c(W, H);
        const uint32_t back = 0xFF000000u | f.colour, plastic = 0xFF17161A, cream = 0xFFF6F0E0;
        // the case, open like a book: its face on the left, its back on the right
        c.box(24, 24, 1128, 776, 0x60000000, 16);
        c.box(16, 14, 1128, 776, plastic, 14);
        c.box(40, 36, 408, 732, back);
        c.box(460, 14, 22, 776, 0xFF0C0B0E);
        c.box(496, 36, 624, 732, 0xFFEFE8D6);
        const wchar_t* const serif = ko ? L"Malgun Gothic" : L"Georgia";
        wchar_t line[64];
        swprintf_s(line, ko ? L"%d\ub144   %d\ubd84" : L"%d    %d minutes", f.year, f.minutes);
        c.box(496, 36, 624, 58, back);
        c.text(ko ? f.genre_ko : f.genre, ko ? L"Malgun Gothic" : L"Impact", 30, cream, 524, 46, 300, paint::Canvas::LEFT, ko);
        c.text(line, ko ? L"Malgun Gothic" : L"Arial", 24, cream, 796, 52, 300, paint::Canvas::RIGHT, true);
        const float high = c.text(title_of(k, ko), serif, 40, 0xFF1E1A1E, 524, 116, 570, paint::Canvas::LEFT, true, false, true);
        const float deep = c.text(ko ? f.box_ko : f.box, serif, ko ? 29.f : 31.f, 0xFF3A343A, 524, 140 + high, 566, paint::Canvas::LEFT, false, false, true);
        const int y = (std::max)(330, int(140 + high + deep) + 22), hh = (std::min)(190, 560 - y);
        c.box(520, float(y) - 4, 268, float(hh) + 8, 0xFF1A181C);
        c.box(806, float(y) - 4, 290, float(hh) + 8, 0xFF1A181C);
        for (int i = 0; i < 3; ++i) for (float x = 536; x < 1080;) { const float w = (std::min)(1080 - x, 16 + float((i * 37 + int(x)) * 7 % 46)); c.box(x, 716 + float(i) * 14, w, 6, 0xFFB9B09C); x += w + 9; }
        Pixels px = c.rgba();
        lay(px, W, 40, 36, 408, 732, front);
        if (hh > 60) {                              // two pictures out of it, as on every such box: the best two
            const float t = float(front.h) / (std::max)(1.f, float(front.w));
            lay(px, W, 524, y, 260, hh, front, .04f, .50f, .66f, .50f + .62f * float(hh) / 260 / t);
            lay(px, W, 810, y, 282, hh, front, .52f, .42f, .98f, .42f + .46f * float(hh) / 282 / t);
        }
        paint::Canvas n(W, H);                      // what Kelvin has stuck on it, over all of that
        n.turn(-3.5f, 900, 640);
        n.box(660, 556, 450, 150, 0x50000000);
        n.box(654, 548, 450, 150, 0xFFFFF08A);
        n.text(ko ? f.note_ko : f.note, ko ? L"Malgun Gothic" : L"Segoe Print", ko ? 26.f : 27.f, 0xFF242C78, 676, 562, 410, paint::Canvas::LEFT, false, false, true);
        const Pixels& top = n.rgba();
        for (size_t i = 0; i < px.size(); ++i) if (const uint32_t v = top[i] >> 24) {
            uint32_t o = (std::max)(px[i] & 0xFF000000u, v << 24);
            for (int s = 0; s < 24; s += 8) o |= ((top[i] >> s & 255) * v + (px[i] >> s & 255) * (255 - v)) / 255 << s;
            px[i] = o;
        }
        return px;
    }
    void ask() { if (!work_.busy() && asked_ != now_) { asked_ = now_; work_.ask([k = now_, ko = ko_, r = raw(std::string("vvr_") + kFilms[now_].key)] { return paint_(k, ko, r); }); } }
public:
    Boxes(int first, const float* p) : now_(first) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        on_ = true; t_ = 0; ko_ = quest_in_korean(); asked_ = there_ = -1;
        if (hand_ >= 0) now_ = hand_;
        ask();
        p.sound("vv_box", at_, .8f);
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (work_.take(px_)) { there_ = asked_; stamp_ = ++g_stamp; }
        ask();
        p.hints.push_back({L"\u2190 \u2192", "vv_key_next"});
        if (there_ == now_) p.hints.push_back({L"E", "vv_key_take"});
        p.hints.push_back({L"{down}", "book_shut"});
        if (t_ > .35f && (fresh & (LEFT | RIGHT))) { now_ = (now_ + (fresh & RIGHT ? 1 : kStock - 1)) % kStock; p.sound("vv_box", at_, .5f); }
        if (t_ > .45f && pressed && there_ == now_) {
            hand_ = now_; on_ = false;
            p.sound("vv_box", at_, .9f);
            p.say(tapes::lent().film >= 0 ? "vv_take_two" : "vv_take", title_of(hand_, ko_));
            return false;
        }
        if (t_ > .35f && (fresh & (BACK | FWD))) {
            on_ = false;
            if (hand_ >= 0) { hand_ = -1; p.say("vv_put"); }
            p.sound("vv_box", at_, .6f);
            return false;
        }
        return true;
    }
    void idle(Play&, float) override { on_ = false; }
    bool page(Pixels& px, int& w, int& h, uint64_t& of) override {
        if (!on_ || there_ < 0) return false;
        w = W; h = H; of = stamp_;
        px = px_;
        return true;
    }
};

// ------------------------------------------------------------------------------------------------ over the counter
class Lend final : public Thing {
    Mark desk_, car_;
    float t_ = 99;
    int film_ = -1;
    bool done_ = false;
    static constexpr float kEnd = 8.6f;
    void sign(Play& p) {                            // however it ended: it is hers for three nights
        if (done_) return;
        done_ = true;
        tapes::lend(film_, p.day);
        hand_ = -1;
        const std::wstring d = weekday(p.day + 3);
        if (!p.keeper) p.say("vv_lend_c", d);
        else { static const char* const k[3] = {"vv_lend_1", "vv_lend_2", "vv_lend_3"}; p.say(k[(p.day + film_) % 3], d); }
        p.sound("till", desk_.p, .7f);
    }
public:
    void begin(Play& p) override {
        desk_ = p.mark("vv_desk"); car_ = p.mark("vv_car");
        t_ = 99; done_ = true;
        if (tapes::lent().film >= 0) { p.say("vv_have"); return; }
        if (!desk_.there || !car_.there) return;
        film_ = hand_;
        if (film_ < 0) {                            // she has not made up her mind: he has
            const bool wet = p.rain > .25f, late = p.hour >= 19 || p.hour < 4, noon = p.hour < 14;
            film_ = wet ? 7 : late ? 3 : noon ? 10 : 1;
            p.say(wet ? "vv_pick_rain" : late ? "vv_pick_late" : noon ? "vv_pick_noon" : "vv_pick_day");
        } else p.say("vv_open", title_of(film_, quest_in_korean()));
        t_ = 0; done_ = false;
        p.sound("vv_box", desk_.p, .9f);
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        if (t_ > kEnd) return false;
        const float was = t_;
        t_ += dt;
        const auto passes = [&](float when) { return was < when && t_ >= when; };
        if (passes(1.35f)) p.sound("vv_slot", car_.p, .8f);
        if (passes(1.9f)) p.sound("vv_whirr", car_.p, 1);
        if (passes(3.2f) && p.keeper) p.say("vv_wound");
        if (passes(5.5f)) p.sound("vv_slot", car_.p, .7f);
        if (passes(6.9f)) p.sound("vv_box", desk_.p, .8f);
        if (passes(7.2f)) sign(p);
        if (t_ > .4f && (fresh & WALK)) { sign(p); t_ = 99; return false; }        // paid is paid
        return t_ <= kEnd;
    }
    void idle(Play&, float) override { t_ = 99; }
    bool view(float* from, float* look) override {
        if (t_ > kEnd || !desk_.there) return false;
        const float k = smooth(t_ / 1.6f) * (1 - smooth((t_ - 6.0f) / 1.4f));
        at(desk_, mix(.04f, .22f, k), mix(.46f, .38f, k), mix(.74f, .62f, k), from);
        at(desk_, mix(.0f, .38f, k), mix(.08f, .03f, k), mix(.0f, .02f, k), look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (t_ > kEnd || film_ < 0) return;
        const std::string box = std::string("vv_b_") + kFilms[film_].key;
        put(e, thing_at(p.at, box.c_str(), desk_, -.10f, 0, -.02f, about(1, .22f) * about(0, -.10f)));
        // the cassette: out of the box, into the car, round and round, and back again
        const float out = smooth((t_ - .45f) / .8f), down = smooth((t_ - 1.2f) / .35f), up = smooth((t_ - 5.45f) / .35f), home = smooth((t_ - 5.9f) / .9f);
        const float a = out - home, sunk = down - up;
        if (sunk > .97f || t_ > 6.9f || t_ < .35f) return;
        float lies[3], over[3];
        at(desk_, .07f, .004f, .08f, lies); at(car_, 0, .115f, .02f, over);
        roomgl::Extra q = thing_at(p.at, "vv_tape", car_, 0, 0, 0, about(1, kPi * .5f));
        const float lift = std::sin(a * kPi) * .05f;
        for (int i = 0; i < 3; ++i) q.p[i] = mix(lies[i], over[i], a);
        q.p[1] += lift - .085f * sunk;
        const float turn = mix(desk_.yaw + .3f, car_.yaw + kPi * .5f, a);
        const Q r = about(1, turn);
        q.q[0] = r.x; q.q[1] = r.y; q.q[2] = r.z; q.q[3] = r.w;
        put(e, q);
    }
};
class GiveBack final : public Thing {
    float at_[3];
public:
    explicit GiveBack(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        const tapes::Lent l = tapes::lent();
        if (l.film < 0) { p.say("vv_none"); return; }
        const int nights = p.day - l.day, late = nights - 3;
        p.sound("vv_box", at_, .9f);
        if (late > 0) {
            wchar_t s[24];
            if (late == 1) swprintf_s(s, quest_in_korean() ? L"50\ud39c\uc2a4" : L"Fifty pence"); else if (quest_in_korean()) swprintf_s(s, late % 2 ? L"%d\ud30c\uc6b4\ub4dc 50\ud39c\uc2a4" : L"%d\ud30c\uc6b4\ub4dc", late / 2); else swprintf_s(s, L"\u00a3%d.%s", late / 2, late % 2 ? L"50" : L"00");
            p.say("vv_back_late", s);
            p.sound("till", at_, .5f);
        } else p.say(!l.seen ? "vv_back_unseen" : nights < 3 ? "vv_back_early" : "vv_back_good");
        tapes::back();
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};

// ------------------------------------------------------------------------------------------------ the sets, and the front row
class FrontRow final : public Thing {
    struct Tube { Later work; Pixels px; uint64_t stamp = 0; long long asked = -1; } tube_[2];
    Mark set_[2], seat_, slot_;
    double reel_ = 0, run_ = 0;                     // of the trailers; since the key went down
    float t_ = 0, hush_ = 0;
    int film_ = -1, said_ = 0;
    bool there_ = false, on_ = false, wind_ = false, loud_ = false;
    void find(Play& p) {
        if (there_) return;
        there_ = true;
        set_[0] = p.mark("vv_tv0"); set_[1] = p.mark("vv_tv1"); seat_ = p.mark("vv_seat"); slot_ = p.mark("vv_slot");
    }
    void ask(int i, long long number, std::function<Pixels()> f) {
        Tube& u = tube_[i];
        if (u.work.take(u.px)) u.stamp = ++g_stamp;
        if (!u.work.busy() && u.asked != number) { u.asked = number; u.work.ask(std::move(f)); }
    }
    void sets(float dt) {
        reel_ = std::fmod(reel_ + dt, film::length(film::Trailers));
        ask(0, (long long)(reel_ * film::kRate), [r = reel_] { Pixels px; film::frame(film::Trailers, r, .35f, px); return px; });
        if (!on_) ask(1, -2, [] { Pixels px; film::card("PRESS|PLAY", 0x1430C0, 1.2, px); return px; });
        else if (t_ < 1.6f) ask(1, (long long)(1000000 + t_ * 12), [t = double(t_)] { Pixels px; film::snow(t, px); return px; });
        else ask(1, 2000000 + (long long)(run_ * film::kRate), [r = run_, f = film_, w = wind_] {
            Pixels px;
            if (!tapes::picture(f, r, px)) film::snow(r, px);
            if (w) for (int y = 0; y < film::kHigh; ++y) if ((y + int(r * 40)) % 60 < 14) for (int x = 0; x < film::kWide; ++x) { uint32_t& v = px[size_t(y * film::kWide + x)]; v = 0xFF000000u | ((v >> 1 & 0x7F7F7F) + 0x5A5A5A); }
            return px;
        });
    }
public:
    void begin(Play& p) override {
        find(p);
        on_ = true; wind_ = false; t_ = 0; run_ = 0; said_ = 0;
        const tapes::Lent l = tapes::lent();
        film_ = l.film >= 0 ? l.film : hand_;
        p.sound("room_chair", seat_.p, .9f);
        p.say("vv_sit");
        p.say("vv_watch_how");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t, float dt) override {
        if (!set_[1].there || !seat_.there) { on_ = false; return false; }
        const float was = t_;
        t_ += dt;
        const auto passes = [&](float when) { return was < when && t_ >= when; };
        if (passes(.7f)) p.sound("vv_slot", slot_.p, .9f);
        p.lens = 1 + .72f * smooth((t_ - .5f) / 2.4f);
        const double end = film_ >= 0 ? tapes::length() : film::length(film::LastChip);
        if (t_ >= 1.6f) {
            if (t_ > 2.4f && run_ < film::length(film::LastChip) - 1) p.hints.push_back({L"E", wind_ ? "vv_key_play" : "vv_key_wind"});
            if (pressed && t_ > 2.4f && run_ < film::length(film::LastChip) - 1) { wind_ = !wind_; p.sound("vv_slot", slot_.p, .5f); if (wind_) p.sound("vv_whirr", slot_.p, .35f); }
            const double before = run_;
            run_ += dt * (wind_ ? 9 : 1);
            const double chip = film::length(film::LastChip);
            if (wind_ && run_ >= chip) { run_ = chip; wind_ = false; }
            const auto comes = [&](double when) { return before < when && run_ >= when; };
            if (!wind_ && run_ < chip) { p.music = "vv_chip"; p.music_gain = 1; memcpy(p.music_p, set_[1].p, sizeof p.music_p); }
            if (comes(3.6)) p.say("vv_chip_1");
            if (comes(56.6) && !wind_) p.say("vv_chip_2");
            if (film_ >= 0 && comes(chip + 1.8)) { p.say("vv_verdict", tapes::verdict(film_, quest_in_korean())); if (tapes::lent().film == film_) tapes::saw(); }
            if (film_ < 0 && comes(chip - .4)) p.say("vv_minute");
        }
        hush_ = toward(hush_, .75f, dt);
        p.hush = hush_;
        sets(dt);
        if (t_ >= 1.6f && run_ > end) { p.sound("vv_whirr", slot_.p, .6f); on_ = false; return false; }
        return true;
    }
    void idle(Play& p, float dt) override {
        find(p);
        on_ = false;
        hush_ = toward(hush_, 0, dt * 2);
        if (!loud_) reel_ = 0;                      // the set over the counter and its loudspeaker begin together
        loud_ = true;
        if (set_[0].there) { p.music = "vv_reel"; p.music_gain = .55f; memcpy(p.music_p, set_[0].p, sizeof p.music_p); }
        sets(dt);
    }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        if (!on_ || !seat_.there || !set_[1].there) return false;
        const float b = std::sin(t_ * .8f) * .004f;
        from[0] = seat_.p[0]; from[1] = 1.13f + b; from[2] = seat_.p[2];
        const float k = smooth((t_ - .4f) / 1.6f);
        for (int i = 0; i < 3; ++i) look[i] = set_[1].p[i];
        look[1] += .30f * (1 - k) + b * .5f;
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        find(p);
        loud_ = loud_ && !on_;                      // the clip starts anew after she has got up
        static const char* const names[2] = {"vv0", "vv1"};
        static const float size[2][2] = {{.38f, .33f}, {.56f, .47f}};
        for (int i = 0; i < 2; ++i) {
            const Tube& u = tube_[i];
            if (!set_[i].there || !u.stamp) continue;
            const int pic = canvas(names[i], film::kWide, film::kHigh, u.px, u.stamp);
            if (pic < 0) continue;
            const float a = size[i][0] * .845f, b = size[i][1] * .795f, lean = i ? 0.f : 8 * kPi / 180;      // trade_video.py hangs the small one leaning out
            const float c = std::cos(set_[i].yaw), n = std::sin(set_[i].yaw), cl = std::cos(lean), sl = std::sin(lean);
            const float right[3] = {c, 0, -n}, up[3] = {n * sl, cl, c * sl};
            roomgl::Screen q;
            q.room = p.at; q.picture = pic;
            for (int k = 0; k < 3; ++k) { q.u[k] = right[k] * a; q.v[k] = up[k] * b; q.o[k] = set_[i].p[k] - right[k] * a * .5f - up[k] * b * .5f; }
            q.glow = i && on_ ? 1.35f : 1.1f; q.rough = .16f; q.tube = true;
            s.push_back(q);
        }
    }
};

std::unique_ptr<Thing> make_vv(const std::string& what, const float* p) {
    const auto is = [&](const char* s) { return what == s; };
    if (is("vv_shelf")) return std::make_unique<Boxes>(1, p);
    if (is("vv_shelf2")) return std::make_unique<Boxes>(7, p);
    if (is("vv_red")) return std::make_unique<Boxes>(0, p);
    if (is("vv_watch")) return std::make_unique<FrontRow>();
    if (is("vv_talk")) return std::make_unique<Says>(std::vector<std::string>{"vv_talk_1", "vv_talk_2", "vv_talk_3", "vv_talk_4", "vv_talk_5"}, nullptr, p);
    if (is("h_vv_lend")) return std::make_unique<Lend>();
    if (is("h_vv_back")) return std::make_unique<GiveBack>(p);
    return nullptr;
}
const Registered kVideo("vv_", make_vv), kVideoOrders("h_vv_", make_vv);
// From the longest day on the best shelf is his: the sign goes up that evening.
const Dressed kVideoDress("victory_video", [](int room, float hour, int day, float, std::vector<roomgl::Extra>& out) {
    static const float from[7] = {12, 10, 10, 10, 10, 10, 10}, until[7] = {20, 21, 21, 21, 21, 22, 22};
    if (left_alone(hour, day, from, until)) if (const Mark n = mark_of("victory_video", "vv_night"); n.there) put(out, thing_at(room, "vv_night", n, 0, 0, 0));   // the set nobody turns off
    if (day < 171) return;
    const Mark m = mark_of("victory_video", "vv_ask");
    if (m.there) put(out, thing_at(room, "vv_ask", m, 0, 0, 0));
});
