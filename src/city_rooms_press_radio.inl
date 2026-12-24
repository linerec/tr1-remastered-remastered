// A part of city_rooms_press.cpp: the studio of Radio Kingsmere 97.1. Everything on the table follows what is really sent
// (press::on_air): faders, needles, the disc, the red eye, the sign over the door. At the second microphone Lara goes through the
// eleven records; the one she takes is the next one on every radio in the town (press::choose).
namespace trmod { namespace city { namespace play { namespace {
constexpr int kEleven = 11, kPlayable = 6;                    // the first six are tunes 0..5; what the others are is written on them

// What the table shows, whoever is in the room: one for all things in there.
struct Air {
    press::OnAir now;
    float fader[10] = {.05f, .05f, .05f, .05f, .05f, .05f, .05f, 0, .05f, .05f};
    float needle[2] = {}, turn[2] = {}, speed[2] = {}, arm[2] = {}, reel = 0, eye = 0, seconds = 0, chatter = 0;
    int deck = 0, tune = -1;
    bool live = false, sang = false;                          // the microphone is open: the host speaks; there was music a moment ago
    void step(float dt) {
        now = press::on_air(ko());
        seconds += dt;
        using press::What;
        live = now.what == press::Speech && !now.other;
        if (now.music && (!sang || now.tune != tune)) deck ^= 1;       // every record comes from the other one
        tune = now.music ? now.tune : -1;
        sang = now.music;
        const float left = now.length - now.into;
        const bool guest = press::chosen().record >= 0 && live;
        const float want[10] = {live ? .86f : .04f, guest ? .55f : .04f, now.music && deck == 0 ? (left < 3 ? .25f + .20f * left : .9f) : .03f, now.music && deck == 1 ? (left < 3 ? .25f + .20f * left : .9f) : .03f,
            now.what == press::Jingle || now.what == press::Advert ? .82f : .04f, now.other && now.what == press::Speech ? .5f : .05f, now.other && now.what == press::Speech ? .8f : .05f, 0.f, .05f, .12f};
        for (int i = 0; i < 10; ++i) fader[i] = toward(fader[i], want[i], dt * (want[i] > fader[i] ? 2.6f : 1.5f));
        // The needles: no sound is measured here. Words come in bursts, a tune has its beat.
        chatter = std::fmod(chatter + dt, 1000.f);
        float level = 0;
        if (now.what == press::Speech) level = .30f + .46f * std::fabs(std::sin(chatter * 9.1f) * std::sin(chatter * 3.7f + 1)) + .10f * std::sin(chatter * 23);
        else if (now.music) level = .42f + .26f * std::exp(-std::fmod(now.into, .52f) * 5) + .12f * std::sin(chatter * 2.3f);
        else if (now.what == press::Jingle || now.what == press::Advert) level = .62f + .16f * std::sin(chatter * 7);
        for (int i = 0; i < 2; ++i) needle[i] += (std::min)(1.f, dt * 9) * ((std::max)(0.f, level + (i ? .05f : -.03f) * std::sin(chatter * 5 + i)) - needle[i]);
        for (int i = 0; i < 2; ++i) {
            const bool on = now.music && deck == i;
            speed[i] = toward(speed[i], on ? 1.f : 0.f, dt * (on ? 1.6f : .5f));
            turn[i] = std::fmod(turn[i] + speed[i] * dt * 3.49f, kTurn);
            const float at = on ? .55f + .45f * (std::min)(1.f, now.into / (std::max)(1.f, now.length)) : 0.f;       // 0 on its rest, .55 the first groove, 1 the last
            arm[i] = toward(arm[i], at, dt * .7f);
        }
        reel = std::fmod(reel + dt * 1.15f, kTurn);
        eye = toward(eye, live ? 1.f : 0.f, dt * 9);
    }
} air;

// ================================================================================================ the second microphone
class Mike final : public Thing {
    Mark guest_, rack_, eye_, disc_[2], arm_[2], fa_, fb_, vu_[2], lamp_, clock_, sheet_, spool_[2];
    bool found_ = false, here_ = false, picking_ = true, done_ = false;
    int now_ = 0;
    float t_ = 0, lift_ = 0, slide_ = 0, cut_ = -1;
    float since_ = 99;                                        // of her record: below 0 the words before it, then the record itself
    bool sung_ = false;
    std::wstring said_;
    Pixels dial_, order_;
    Later dialling_, ordering_;                             // painted beside the game
    bool dials_ = false, orders_ = false;
    int dialled_ = -1;
    float ordered_ = 9;
    uint64_t order_stamp_ = 0, dial_stamp_ = 0;
    void find(Play& p) {
        if (found_) return;
        found_ = true;
        guest_ = p.mark("ra_guest"); rack_ = p.mark("ra_rack"); eye_ = p.mark("ra_eye"); lamp_ = p.mark("air_lamp"); clock_ = p.mark("air_clock"); sheet_ = p.mark("air_sheet");
        fa_ = p.mark("ra_fa"); fb_ = p.mark("ra_fb");
        for (int i = 0; i < 2; ++i) { const auto n = std::to_string(i); disc_[i] = p.mark("ra_disc" + n); arm_[i] = p.mark("ra_arm" + n); vu_[i] = p.mark("ra_vu" + n); spool_[i] = p.mark("ra_spool0" + n); }
    }
    bool inside(const Play& p) const {                        // she is in the crate
        if (!guest_.there) return false;
        const float dx = p.lara[0] - guest_.p[0], dz = p.lara[2] - guest_.p[2];
        return dx > -.90f && dx < 3.2f && dz > -1.85f && dz < 1.70f;
    }
    void hear(Play& p) {
        if (!guest_.there) return;
        const float d = std::hypot(p.lara[0] - guest_.p[0] - 1.2f, p.lara[2] - guest_.p[2]);
        const bool in = here_ || inside(p);
        const float v = in ? .62f : .34f / (1 + .25f * (std::max)(0.f, d - 2));                // the monitors; through two panes and a door that stands open
        press::loudspeaker(v, v * .94f);
        if (in) p.hush = (std::max)(p.hush, .92f);            // felt and foam: the street is gone
    }
    void name(Play& p) { p.say("ra_rec_" + std::to_string(now_)); }
public:
    void begin(Play& p) override {
        find(p);
        here_ = true; t_ = 0; lift_ = 0; cut_ = -1; since_ = 99; said_.clear(); done_ = false;
        picking_ = press::chosen().record < 0;
        p.sound("room_chair", guest_.p, .8f);
        p.say(picking_ ? "ra_sit" : "ra_sit_on");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        air.step(dt);
        hear(p);
        set_pictures(p, dt);
        if (!guest_.there || !rack_.there) { here_ = false; return false; }
        t_ += dt;
        lift_ = toward(lift_, picking_ && t_ > .8f ? 1.f : 0.f, dt * 2.5f);
        slide_ = toward(slide_, float(now_), dt * (4.f + 2.f * std::fabs(float(now_) - slide_)));
        if (fresh & (FWD | BACK)) { here_ = false; p.sound("room_chair", guest_.p, .6f); return false; }
        const auto c = press::chosen();
        const bool hers = c.record >= 0 && c.seconds >= 0 && air.now.music && air.now.tune == c.record;
        sung_ = c.record >= 0 && (sung_ || hers);
        since_ = hers ? air.now.into : c.record >= 0 && c.seconds >= 0 && !sung_ && !air.now.music ? air.now.into - air.now.length : 99.f;
        if (picking_) {
            const int to = now_ + (fresh & RIGHT ? 1 : 0) - (fresh & LEFT ? 1 : 0);
            if (to != now_ && to >= 0 && to < kEleven) { now_ = to; p.sound("ra_sleeve", rack_.p, .8f); name(p); }
            else if (pressed && t_ > .9f) {
                if (now_ >= kPlayable) p.say("ra_no_" + std::to_string(now_));
                else if (press::choose(now_)) { picking_ = false; done_ = true; cut_ = 0; p.sound("ra_sleeve", rack_.p, 1); p.say("ra_yes_" + std::to_string(1 + now_ % 3)); }
                else p.say("ra_wait");
            } else if (t_ > 1.f && t_ - dt <= 1.f) name(p);
            p.hints.push_back({kSides, "ra_key_next"}); p.hints.push_back({kAct, "ra_key_take"}); p.hints.push_back({kDown, "ra_key_up"});
        } else {
            if (c.record < 0) p.hints.push_back({kAct, "ra_key_again"});
            p.hints.push_back({kDown, "ra_key_up"});
            if (cut_ >= 0) cut_ += dt;
            if (c.record < 0 && cut_ > 4) { cut_ = -1; if (done_) { done_ = false; p.say("ra_over"); } }
            if (pressed && t_ > .5f) { if (c.record < 0) { picking_ = true; t_ = .2f; } else p.say("ra_listen"); }
            if (air.now.what == press::Speech && !air.now.line.empty() && air.now.line != said_) { said_ = air.now.line; p.say(air.now.other ? "ra_other" : "ra_line", said_); }
        }
        return true;
    }
    void idle(Play& p, float dt) override {
        find(p);
        here_ = false;
        air.step(dt);
        hear(p);
        set_pictures(p, dt);
    }
    bool seated() const override { return here_ && !picking_; }
    bool view(float* from, float* look) override {
        if (!here_ || !guest_.there || !rack_.there) return false;
        const float breath = std::sin(t_ * .5f) * .008f;
        float a[3], b[3];
        world(guest_, .02f, 1.17f + breath, .06f, from); world(guest_, .02f + std::sin(t_ * .11f) * .18f, 1.02f, 2.3f, look);               // over the table at whoever has the programme
        const float k = ease(t_ / .9f) * lift_;
        if (k > 0) {
            world(rack_, .24f, .52f, .74f, a); world(rack_, .02f, .21f, .02f, b);
            for (int i = 0; i < 3; ++i) { from[i] = mix(from[i], a[i], k); look[i] = mix(look[i], b[i], k); }
        }
        // When hers begins: the disc, the arm, the needle going down, all from her side of the table; then the faders; then back to him.
        if (since_ > -3.f && since_ < 9.f && disc_[air.deck].there && fa_.there) {
            const int d = since_ < 0 ? air.deck ^ 1 : air.deck;
            const float in = d ? .22f : -.22f;                // over the desk, between the carts and the tower of them
            if (since_ < 4.5f) { world(disc_[d], in, .62f, .46f, from); world(disc_[d], .02f, .02f, -.02f, look); }
            else { for (int i = 0; i < 3; ++i) look[i] = fa_.p[i] * .5f + fb_.p[i] * .5f; look[2] -= .376f; from[0] = look[0] + .46f; from[1] = look[1] + .62f; from[2] = look[2] + .16f - .06f * (since_ - 4.5f); }
        }
        return true;
    }
    void set_pictures(Play& p, float dt) {
        // The studio clock: a ring of sixty red points that fills in a minute, the hour in the middle.
        const float h = p.hour;
        const int sec = int(air.seconds) % 60, key = int(h * 60) * 64 + sec;
        if (const Pixels* q = dials_ ? dialling_.get() : nullptr) { dial_ = *q; dials_ = false; ++dial_stamp_; }
        if (const Pixels* q = orders_ ? ordering_.get() : nullptr) { order_ = *q; orders_ = false; ++order_stamp_; }
        if (key != dialled_ && !dials_) {
            dialled_ = key; dials_ = true;
            dialling_.ask([h, sec]() {
            Canvas c(256, 256, 0xFF0A0A0C);
            for (int i = 0; i < 60; ++i) { const float a = kTurn * i / 60; const bool on = i <= sec; c.disc(128 + 108 * std::sin(a), 128 - 108 * std::cos(a), on ? 4.6f : 3.f, on ? 4.6f : 3.f, on ? 0xFFFF3A24 : 0xFF3A1210); if (i % 5 == 0) c.disc(128 + 120 * std::sin(a), 128 - 120 * std::cos(a), 3.4f, 3.4f, 0xFFFF3A24); }
            wchar_t s[8];
            swprintf_s(s, L"%02d:%02d", int(h) % 24, int(h * 60) % 60);
            c.text(s, L"Consolas", 58, 0xFFFF4A2C, 28, 92, 200, Canvas::CENTRE, true);
            return c.rgba();
            });
        }
        if ((ordered_ += dt) > .5f && !orders_) {
            ordered_ = 0; orders_ = true;
            ordering_.ask([rows = the_order()]() { Canvas c(300, 260, 0xFFF4F0E2); running_order(c, 300, 13.f, rows); return c.rgba(); });
        }
    }
    static std::vector<press::Order> the_order() { std::vector<press::Order> o(8); o.resize(size_t((std::max)(0, press::order(o.data(), 8, ko())))); return o; }
    static void running_order(Canvas& c, float w, float px, const std::vector<press::Order>& o) {              // these three minutes as they lie on the producer's desk
        const bool k = ko();
        c.text(k ? L"\uc9c4\ud589\ud45c" : L"RUNNING ORDER", type_(), px * 1.3f, 0xFF2A2628, w * .06f, px, w * .6f, Canvas::LEFT, true);
        c.text(L"97.1", type_(), px * 1.3f, 0xFF8A2420, w * .6f, px, w * .34f, Canvas::RIGHT, true);
        c.line(w * .06f, px * 3, w * .94f, px * 3, 0xFF2A2628, px * .12f);
        float y = px * 3.6f;
        for (size_t i = 0; i < o.size(); ++i) {
            const float step = px * 2.1f;
            if (o[i].now) c.box(w * .04f, y - px * .3f, w * .92f, step, 0xFFF6E27A);
            wchar_t t[16];
            const int s = int(std::fabs(o[i].at));
            swprintf_s(t, L"%ls%d:%02d", !s ? L" " : o[i].at < 0 ? L"-" : L"+", s / 60, s % 60);
            c.text(t, type_(), px, 0xFF35509A, w * .06f, y, w * .16f);
            std::wstring line = o[i].text;
            const float room = w * .70f;
            while (line.size() > 4 && c.width(line, type_(), px) > room) line.resize(line.size() - 1);
            if (line.size() < o[i].text.size()) line.back() = L'\u2026';
            c.text(line, type_(), px, 0xFF2A2628, w * .24f, y, room + 10, Canvas::LEFT, o[i].now);
            y += step;
        }
        if (px < 20) return;                                  // on the desk one reads no more than that; in her hand there is the rest
        for (float ln = y + px * 1.2f; ln < px * 19; ln += px * 2.1f) c.line(w * .06f, ln, w * .94f, ln, 0x5090A8C0, 1.5f);
        c.turn(-2.f, w * .5f, px * 21);
        c.text(k ? L"\ub113\uce58\uba74 \ub274\uc2a4\ub97c \uc904\uc77c \uac83. \ub274\uc2a4\ub294 \ubd88\ud3c9\uc774 \uc5c6\ub2e4." : L"If we overrun, shorten the news. It never complains.", hand(), px * .95f, 0xFF3A58B0, w * .10f, px * 19.6f, w * .80f);
        c.text(k ? L"\uc804\ubd80 \uc815\uac01. \uc2dc\uacc4\uac00 \ud2c0\ub838\uc744 \ub54c\ub9cc \ube7c\uace0." : L"Everything on time, except the clock.", hand(), px * .95f, 0xFFB04030, w * .30f, px * 21.8f, w * .62f, Canvas::RIGHT);
        c.turn(0, 0, 0);
        c.ring(w * .84f, px * 15.f, px * 2.6f, 0x30906A40, px * .3f);                                   // where a mug has stood
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>& s) override {
        if (!guest_.there) return;
        float c[3];
        if (eye_.there && air.eye > .4f) add(e, p, "ra_eye_on", eye_.p);
        for (int i = 0; i < 2; ++i) {
            if (disc_[i].there) add(e, p, "ra_platter", disc_[i].p, air.turn[i]);
            // Out from its rest over the first groove at 25 degrees to the last at 46.
            const float k = air.arm[i], a = k < .55f ? .04f + .40f * k / .55f : .44f + .36f * (k - .55f) / .45f;
            if (arm_[i].there) { memcpy(c, arm_[i].p, 12); add(e, p, "ra_arm", c, arm_[i].yaw + kPi + a, k > .5f ? 0.f : -.05f); }
            if (vu_[i].there) add(e, p, "ra_needle", vu_[i].p, vu_[i].yaw, -.321f, .80f - 1.52f * (std::min)(1.f, air.needle[i]), 1.4f);
            if (spool_[i].there) add(e, p, "ra_spool", spool_[i].p, spool_[i].yaw, -1.082f, air.reel);
        }
        static const uint32_t cap[5] = {0xFF2228C8, 0xFFBE5A28, 0xFFECF0F0, 0xFFECF0F0, 0xFF32C8FA};
        if (fa_.there && fb_.there) for (int i = 0; i < 10; ++i) {
            for (int q = 0; q < 3; ++q) c[q] = mix(fa_.p[q], fb_.p[q], air.fader[i]);
            c[2] -= .0835f * float(i);
            add(e, p, "ra_fader", c, fa_.yaw, 0, 0, 1, cap[(std::min)(4, i)]);
        }
        if (rack_.there) for (int i = 0; i < kEleven; ++i) {   // the one she looks at stands in front; what she has seen goes over the others to the back
            const float d = float(i) - slide_, over = (std::min)(1.f, (std::max)(0.f, -d));
            const float slot = d >= 0 ? d : over < 1 ? ease(over) * float(kEleven - 1) : float(kEleven) + d;
            const float up = here_ && picking_ && i == now_ ? lift_ : 0.f;
            if (!picking_ && here_ && i == now_ && done_) continue;                              // out of its sleeve, on the deck
            world(rack_, .002f * float((i * 7) % 5 - 2), .016f + .36f * std::sin(over * 3.14159f), .135f - .024f * slot + .024f * up * (1 - over), c);
            add(e, p, ("ra_sleeve" + std::to_string(i)).c_str(), c, rack_.yaw + .06f * up, -.12f + .02f * up);
        }
        if (clock_.there && !dial_.empty()) if (const int id = canvas("ra_dial", 256, 256, dial_, dial_stamp_); id >= 0) { auto q = sheet_at(p, clock_, id, .54f, .54f); q.glow = .85f; q.rough = .3f; s.push_back(q); }
        if (sheet_.there && !order_.empty()) if (const int id = canvas("ra_order", 300, 260, order_, order_stamp_); id >= 0) s.push_back(sheet_at(p, sheet_, id, .28f, .243f, true));
        if (const int id = picture("ra_onair"); id >= 0 && lamp_.there) { auto q = sheet_at(p, lamp_, id, .80f, .235f); q.glow = .55f + 1.25f * air.eye; q.rough = .3f; s.push_back(q); }
    }
};

// ================================================================================================ the running order, held up; the kettle
class Order_ final : public Thing {
    float at_[3], t_ = 0;
    int drawn_ = -1;
    uint64_t shown_ = 0, given_ = 0;
    bool asked_ = false;
    Later next_;
    Pixels px_;
public:
    explicit Order_(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override { t_ = 0; drawn_ = -1; asked_ = false; px_.clear(); p.sound("paper_big", at_, .6f); p.say("ra_order"); }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if ((pressed && t_ > .4f) || (fresh & 15u) || away(p, at_, 2.2f)) { px_.clear(); return false; }
        if (const Pixels* q = asked_ ? next_.get() : nullptr) { px_ = *q; asked_ = false; ++shown_; }
        if (int(t_ * 2) != drawn_ && !asked_) {               // it goes on while she reads
            drawn_ = int(t_ * 2); asked_ = true;
            next_.ask([rows = Mike::the_order()]() {
            Canvas c(900, 710);
            c.box(20, 14, 868, 690, 0x70000000); c.box(12, 6, 868, 690, 0xFFF4F0E2);
            Mike::running_order(c, 880, 25.f, rows);
            return c.rgba();
            });
        }
        p.hints.push_back({kAct, "put_down"});
        return true;
    }
    bool page(std::vector<uint32_t>& px, int& w, int& h, uint64_t& of) override {
        if (px_.empty()) return false;
        w = 900; h = 710;
        const uint64_t k = 0xA000000ull + shown_;
        if (given_ != k || px.size() != px_.size()) px = px_;
        of = given_ = k;
        return true;
    }
};
class Kettle final : public Thing {                           // it clicks, and the whole town hears it
    Mark kettle_;
    float t_ = 99;
    int cups_ = 0;
public:
    void begin(Play& p) override {
        kettle_ = p.mark("ra_kettle");
        if (air.live) { t_ = 99; p.say("ra_kettle_no"); return; }
        t_ = 0;
        p.sound("ra_switch", kettle_.p, .8f);
        p.sound("ra_boil", kettle_.p, .8f);
        p.say("ra_kettle_on");
    }
    bool step(Play& p, bool, uint32_t, uint32_t, float dt) override { return run(p, dt); }
    void idle(Play& p, float dt) override { run(p, dt); }     // it goes on when she walks off: that is what kettles do
    bool run(Play& p, float dt) {
        if (t_ > 20) return false;
        const float was = t_;
        t_ += dt;
        if (was < 9.f && t_ >= 9.f) { p.sound("ra_click", kettle_.p, 1); p.say(air.live ? "ra_kettle_air" : "ra_kettle_1"); ++cups_; }
        if (was < 11.f && t_ >= 11.f && std::hypot(p.lara[0] - kettle_.p[0], p.lara[2] - kettle_.p[2]) < 2.2f) p.sound("tea_pour", kettle_.p, .7f);
        if (t_ >= 13.f) { t_ = 99; return false; }
        return false;                                         // nobody has to stand and watch it
    }
};
class Look_ final : public Thing {                            // something on a wall, until a key says otherwise
    std::string key_;
    float at_[3], out_[2], t_ = 0;
    bool on_ = false;
public:
    Look_(std::string key, const float* p, float dx, float dz) : key_(std::move(key)) { memcpy(at_, p, 12); out_[0] = dx; out_[1] = dz; }
    void begin(Play& p) override { on_ = true; t_ = 0; p.say(key_); }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if ((t_ > .5f && pressed) || (fresh & 15u) || away(p, at_, 2.4f)) on_ = false;
        if (on_) p.hints.push_back({kAct, "np_key_leave"});
        return on_;
    }
    void idle(Play&, float) override { on_ = false; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        const float k = mix(.85f, .46f, ease(t_ / 1.4f));
        for (int i = 0; i < 3; ++i) from[i] = look[i] = at_[i];
        from[0] += out_[0] * k; from[2] += out_[1] * k;
        return true;
    }
};
std::unique_ptr<Thing> make_ra(const std::string& what, const float* p) {
    const auto is = [&](const char* s) { return what == s; };
    if (is("ra_mike")) return std::make_unique<Mike>();
    if (is("ra_sheet")) return std::make_unique<Order_>(p);
    if (is("ra_kettle")) return std::make_unique<Kettle>();
    if (is("ra_names")) return std::make_unique<Look_>("ra_names", p, -1.f, 0.f);
    if (is("ra_shelf")) return std::make_unique<Told>(std::vector<std::string>{"ra_shelf_1", "ra_shelf_2", "ra_shelf_3", "ra_shelf_4"}, nullptr, p);
    if (is("h_ra_ask")) return std::make_unique<Told>(std::vector<std::string>{"ra_ask_1", "ra_ask_2", "ra_ask_3", "ra_ask_4", "ra_ask_5"}, nullptr, p);
    return nullptr;
}
const Registered kRadio("ra_", make_ra), kRadioHand("h_ra_", make_ra);
} } } }
