// The Refreshment Room of Kingsmere Central; a part of city_rooms_rail.cpp (namespace play, unnamed), after city_rooms_rail_hall.inl.
// Tea is served there at a temperature known to the railway: it can be drunk when the train has gone. The train is a real one.

struct { int cup = -1, sips = 0, bites = 0; bool hot = false, plate = false, carried = false; float since = 0; bool any() const { return cup >= 0 || plate; } } tea;
float dome_up = 0;                                          // of the glass over the sandwich, 0..1
bool under_dome = true;                                     // there is one under it
const char* cup_now() { return tea.sips >= 3 ? "rf_cup" : tea.sips == 2 ? "rf_cup2" : tea.sips == 1 ? "rf_cup1" : "rf_cup_done"; }

// ------------------------------------------------------------------------------------------------ at the counter
class Serves final : public Thing {
    const bool tea_;                                        // else the sandwich
    Mark tap_, tray_, dome_;
    float t_ = 99;
    bool set_ = false, hers_ = true;                        // hers: who serves is the one whose urn it is
    static constexpr float kFill = .9f, kFull = 3.4f, kCup = 4.3f, kUp = .5f, kTaken = 1.3f, kDown = 2.1f, kPlate = 2.4f;
    void find(Play& p) { if (!tray_.there) { tap_ = p.mark("rf_tap"); tray_ = p.mark("rf_tray"); dome_ = p.mark("rf_domed"); } }
    float end() const { return tea_ ? 5.6f : 3.7f; }
    void give(Play& p) {
        if (set_) return;
        set_ = true;
        if (tea.carried && (tea.cup < 0 || tea.sips <= 0) && (!tea.plate || tea.bites <= 0)) { tea.cup = -1; tea.plate = false; }        // the old things have been cleared
        tea.carried = false;
        if (tea_) { tea.cup = 0; tea.sips = 3; tea.hot = true; tea.since = 0; } else { tea.plate = true; tea.bites = 3; }
        p.sound(tea_ ? "cups" : "plates", tray_.p, .7f);
        static const char* const said[2][3] = {{"rf_sand_1", "rf_sand_2", "rf_sand_3"}, {"rf_tea_1", "rf_tea_2", "rf_tea_3"}};
        const int k = (p.day + int(p.unit() * 5.99f)) % 3;
        p.say(hers_ ? said[tea_][k] : tea_ ? "rf_o_tea" : "rf_o_sand", tea_ ? oclock(times.at(times.first(), 0)) : L"");
    }
public:
    explicit Serves(bool t) : tea_(t) { if (t) { tea = {}; under_dome = true; dome_up = 0; } }
    void begin(Play& p) override {
        find(p);
        set_ = false; hers_ = p.keeper; t_ = 99;
        if (tea_ ? tea.cup >= 0 && tea.sips > 0 : tea.plate && tea.bites > 0) { p.say(tea_ ? "rf_have" : "rf_have_sand"); return; }
        t_ = 0;
        if (!tea_) under_dome = true;                       // there is always another one
        p.say(tea_ ? "rf_tea" : "rf_sand");
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        if (t_ >= end() || !tray_.there) return false;
        const float was = t_;
        t_ += dt;
        const auto at = [&](float s) { return was < s && t_ >= s; };
        if (tea_ && at(kFill - .4f)) p.sound("pr_urn", tap_.p, 1);
        if (!tea_) {
            if (at(kUp) || at(kDown + .2f)) p.sound("pr_dome", dome_.p, .8f);
            dome_up = ease((t_ - kUp) / .6f) * (1 - ease((t_ - kDown) / .5f));
            if (at(kTaken)) under_dome = false;
        }
        if (at(tea_ ? kCup : kPlate)) give(p);
        if ((fresh & WALK) && t_ > .3f) { give(p); t_ = 99; }                    // paid is paid
        if (t_ < end()) return true;
        if (!tea_) { dome_up = 0; under_dome = false; }
        p.sound("till", tray_.p, .5f);
        return false;
    }
    void idle(Play& p, float dt) override {
        find(p);
        if (!tea_) { dome_up = 0; return; }                 // the tea looks after the rest
        tea.since += dt;
        if (tea.any() && !tea.carried && tray_.there && std::hypot(p.lara[0] - tray_.p[0], p.lara[2] - tray_.p[2]) > 1.8f) tea.carried = true;
    }
    bool view(float* from, float* look) override {
        if (t_ >= end() || !tray_.there) return false;
        if (tea_ && t_ < kFull + .3f && tap_.there) {       // the urn from as near as one gets without an apron
            const float k = ease(t_ / 3.f);
            at_mark(tap_, mix(-.62f, -.30f, k), mix(.42f, .26f, k), mix(1.10f, .72f, k), from); at_mark(tap_, .10f, mix(.18f, .07f, k), 0, look);
            return true;
        }
        if (!tea_ && t_ < kDown + .1f && dome_.there) {
            const float k = ease(t_ / 2.f);
            at_mark(dome_, mix(.22f, .16f, k), mix(.32f, .26f, k), mix(.56f, .54f, k), from); at_mark(dome_, 0, .06f, 0, look);
            return true;
        }
        at_mark(tray_, .10f, .44f, .50f, from); at_mark(tray_, 0, .04f, 0, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!tea_) return;
        float c[3];
        if (tap_.there && t_ < kCup) {
            at_mark(tap_, 0, -.004f, .012f, c);
            const float k = (t_ - kFill) / (kFull - kFill);
            put(e, p.at, k < .1f ? "rf_cup_done" : k < .45f ? "rf_cup1" : k < .85f ? "rf_cup2" : "rf_cup", c, tap_.yaw + .6f);
            if (k > 0 && k < 1) { c[1] += .020f; put(e, p.at, "rf_stream", c, tap_.yaw); }
        }
        if (!tray_.there || !tea.any() || tea.carried) return;
        if (tea.cup >= 0) { at_mark(tray_, .06f, 0, 0, c); put(e, p.at, cup_now(), c, tray_.yaw + .5f); }
        if (tea.plate) { at_mark(tray_, -.14f, 0, .02f, c); put(e, p.at, "rf_plate", c, tray_.yaw); put(e, p.at, "rf_sand", c, tray_.yaw + .4f); }
    }
};

// The dome stands there for the street as well.
void dome_show(int room, float hour, int, float, std::vector<roomgl::Extra>& out) {
    hands("buffet", 1.75f, room, hour, out);
    const Mark d = mark_of("buffet", "rf_domed");
    if (!d.there) return;
    float c[3];
    at_mark(d, 0, 0, 0, c);
    put(out, room, under_dome ? "rf_sand" : "rf_crumbs", c, d.yaw + .4f);
    at_mark(d, -.20f * dome_up, -.004f + .24f * dome_up, .02f * dome_up, c);
    put(out, room, "rf_dome", c, d.yaw, .30f * dome_up);
}
const Dressed kDome("buffet", dome_show);

// ------------------------------------------------------------------------------------------------ the table beside the door
class Sits final : public Thing {
    Mark spot_;
    float t_ = 0, lift_ = -1;
    int line_ = 0, burnt_ = 0;
    bool bite_ = false, sat_ = false, tried_ = false;       // tried: it was too hot
    void remark(Play& p) {
        static const char* const wet[] = {"rf_rain_1", "rf_rain_2"};
        static const char* const day[] = {"rf_day_1", "rf_day_2", "rf_day_3", "rf_day_4", "rf_day_5", "rf_day_6"};
        const int k = line_++;
        if (p.rain > .3f && k < 2) p.say(wet[k]); else p.say(day[(k + p.day) % 6]);
    }
public:
    void begin(Play& p) override {
        spot_ = p.mark("rf_spot");
        t_ = 0; lift_ = -1; line_ = burnt_ = 0; sat_ = true; tried_ = false;
        p.sound("room_chair", spot_.p, .7f);
        if (tea.any()) tea.carried = true;
        const bool drink = tea.cup >= 0 && tea.sips > 0, eat = tea.plate && tea.bites > 0;
        if (drink && tea.hot) p.say("rf_sit_hot", oclock(times.at(times.first(), 0)));
        else p.say(drink ? "rf_sit" : eat ? "rf_sit_sand" : "rf_none");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t, float dt) override {
        if (!spot_.there) { sat_ = false; return false; }
        t_ += dt;
        if (tea.hot && tea.cup >= 0 && tea.since > 6 && (times.gone < 1.f || tea.since > 95)) {        // the law of railway tea, and its court of appeal
            tea.hot = false;
            p.say(times.gone < 1.f ? "rf_cool" : "rf_cool_late", oclock(times.left_at));
        }
        if (lift_ >= 0) {
            const float was = lift_;
            lift_ += dt;
            if (was < .75f && lift_ >= .75f && !tried_) p.sound(bite_ ? "rf_bite" : "tea_sip", spot_.p, .9f);
            if (was < 1.45f && lift_ >= 1.45f && !tried_) --(bite_ ? tea.bites : tea.sips);
            if (lift_ < 2.5f) return true;
            lift_ = -1;
            p.sound("mug_down", spot_.p, bite_ ? .35f : .6f);
            if (tried_) return true;
            static const char* const bit[] = {"rf_bit_3", "rf_bit_2", "rf_bit_1"};
            if ((tea.cup < 0 || tea.sips <= 0) && (!tea.plate || tea.bites <= 0)) p.say("rf_done");
            else if (bite_) p.say(bit[(std::max)(0, (std::min)(2, tea.bites))]);
            else remark(p);
            return true;
        }
        const bool drink = tea.cup >= 0 && tea.sips > 0, eat = tea.plate && tea.bites > 0, bread = eat && (!drink || tea.hot || tea.bites >= tea.sips);
        p.hints = {{L"{use}", bread ? "rf_key_bite" : drink ? "rf_key_sip" : "rf_key_look"}, {L"{leftright}", "leave"}};
        if (!pressed || t_ < .5f) return true;
        tried_ = false;
        if (bread) { bite_ = true; lift_ = 0; }
        else if (drink) {
            bite_ = false; lift_ = 0;
            if (tea.hot) {
                static const char* const hot[] = {"rf_hot_1", "rf_hot_2", "rf_hot_3"};
                tried_ = true;
                p.say(hot[burnt_++ % 3], oclock(times.at(times.first(), 0)));
            }
        } else remark(p);
        return true;
    }
    void idle(Play&, float) override { sat_ = false; lift_ = -1; }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        if (!spot_.there) return false;
        const float s = std::sin(t_ * .5f) * .010f, down = lift_ >= 0 && bite_ ? ease(lift_ / .5f) * (1 - ease((lift_ - .9f) / .6f)) : 0.f;
        float out[3], plate[3];
        at_mark(spot_, .72f, .60f + s, -.46f, from);        // the cup before her, the forecourt behind the glass: both in one look
        at_mark(spot_, -.35f + std::sin(t_ * .13f) * .22f, -.03f + s, .90f, out);
        at_mark(spot_, -.14f, .02f, .02f, plate);
        for (int i = 0; i < 3; ++i) look[i] = mix(out[i], plate[i], .75f * down);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (!tea.any() || !tea.carried || !spot_.there || (!sat_ && !line_)) return;          // still in her hands
        const bool sip = lift_ >= 0 && !bite_;
        const float up = sip ? (tried_ ? .55f : 1.f) * ease(lift_ / .75f) * (1 - ease((lift_ - 1.6f) / .75f)) : 0.f;       // so far, and if it is too hot no farther
        const float tip = sip && !tried_ ? ease((lift_ - .6f) / .4f) * (1 - ease((lift_ - 1.5f) / .4f)) : 0.f;
        float c[3];
        if (tea.cup >= 0) { at_mark(spot_, mix(.04f, .42f, up), .34f * up, mix(.10f, -.03f, up), c); put(e, p.at, cup_now(), c, spot_.yaw + .9f, 0, -.5f * tip); }
        if (tea.plate) {
            at_mark(spot_, -.17f, 0, -.02f, c);
            put(e, p.at, "rf_plate", c, spot_.yaw);
            put(e, p.at, tea.bites >= 3 ? "rf_sand" : tea.bites == 2 ? "rf_sand1" : tea.bites == 1 ? "rf_sand2" : "rf_crumbs", c, spot_.yaw + .4f);
        }
    }
};
