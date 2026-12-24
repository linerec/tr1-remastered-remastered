// HARBOUR PATROL, 224 x 288: a police launch against the smugglers of Kingsmere. Upwards, and shoot. Our own.
#pragma once
#include "city_rooms_c_kit.h"

namespace trmod { namespace cabinet {
#define ART(name, W, H, ...) static constexpr char name##_p[] = __VA_ARGS__; static_assert(sizeof(name##_p) == W * H + 1, #name); static constexpr Art name{W, H, name##_p}
namespace patrol {
ART(launch, 15, 22,
    ".......w......."
    "......wlw......"
    ".....wlllw....."
    ".....wlllw....."
    "....wllgllw...."
    "....wlgdglw...."
    "...wllgdgllw..."
    "...wlbbbbblw..."
    "..wllbcwcbllw.."
    "..wlbbcccbblw.."
    "..wlbBBBBBblw.."
    "..wlbbwrwbblw.."
    "..wllbbbbbllw.."
    "..wllllglbllw.."
    "..wlggglgggdw.."
    "..wlgdglgdgdw.."
    "..wlggglgggdw.."
    "..dllllllllld.."
    "..dllllllllld.."
    "...dkkdddkkd..."
    "...dkkd.dkkd..."
    "....dd...dd....");
ART(skiff, 13, 16,
    "....RRRRR...."
    "...RnnnnnR..."
    "..RnttttnnR.."
    "..RnttttnnR.."
    "..RnnnnnnnR.."
    "..RntkkktnR.."
    "..RnnssnnnR.."
    "..RnnssnnnR.."
    "..RntttttnR.."
    "...RnnnnnR..."
    "...RnttnnR..."
    "...RnnnnnR..."
    "....RntnR...."
    "....RnnnR...."
    ".....RnR....."
    "......R......");
ART(runner, 13, 18,
    "...kk...kk..."
    "..kddk.kddk.."
    "..vVVVVVVVv.."
    ".vVpppppppVv."
    ".vVpVVVVVpVv."
    ".vVpVyyyVpVv."
    ".vVpVyyyVpVv."
    ".vVpVVVVVpVv."
    ".vVpppppppVv."
    ".vVcccccccVv."
    ".vVckkkkkcVv."
    "..vVpppppVv.."
    "..vVpVVVpVv.."
    "...vVpVpVv..."
    "...vVpppVv..."
    "....vVpVv...."
    ".....vVv....."
    "......v......");
ART(plane, 21, 15,
    "........ooooo........"
    ".........ooo........."
    "..........o.........."
    ".........oRo........."
    ".........odo........."
    "RRR......odo......RRR"
    "RrrRRRRRRodoRRRRRRrrR"
    "RrrrrrrrrodorrrrrrrrR"
    "RwwrrrrrrckcrrrrrrwwR"
    "RwwrrrrrrcccrrrrrrwwR"
    "RrrRRRRRRodoRRRRRRrrR"
    "RRR..dd..odo..dd..RRR"
    ".....dd..ooo..dd....."
    ".....dd...o...dd....."
    ".....d..lllll..d.....");
ART(mine, 13, 13,
    "......g......"
    "..g..kkk..g.."
    "...kkdddkk..."
    "...kddllddk.."
    "..kddlwlddk.."
    ".gkddlllddkg."
    "gkkdddrdddkkg"
    ".gkddrrrddkg."
    "..kdddrdddk.."
    "..kkdddddkk.."
    "..g.kkkkk.g.."
    "...g..g..g..."
    "......g......");
ART(barge, 27, 44,
    "..........NNNNNNN.........."
    ".......NNNnnnnnnnNNN......."
    ".....NNnnnnnnnnnnnnnNN....."
    "...NNnnnttttttttttnnnnNN..."
    "..NnnnttttttttttttttnnnnN.."
    "..NnnNNNNNNNNNNNNNNNNNnnN.."
    ".NnnNddddddddddddddddddNnN."
    ".NnnNdgggggdggggggdggggNnN."
    ".NnnNdgHHHgdgHHHHgdgHHgNnN."
    ".NnnNdgHGHgdgHGGHgdgHGgNnN."
    ".NnnNdgHHHgdgHHHHgdgHHgNnN."
    ".NnnNdgggggdggggggdggggNnN."
    ".NnnNddddddddddddddddddNnN."
    ".NnnNdgggggggdgggggggggNnN."
    ".NnnNdgnnnnngdgnnnnnnngNnN."
    ".NnnNdgntttngdgntttttngNnN."
    ".NnnNdgnnnnngdgnnnnnnngNnN."
    ".NnnNdgggggggdgggggggggNnN."
    ".NnnNddddddddddddddddddNnN."
    ".NnnNNNNNNNNNNNNNNNNNNNNnN."
    ".NnntttttttttttttttttttnnN."
    ".NnntttttttttttttttttttnnN."
    ".NnntttttttttttttttttttnnN."
    ".NnntttttttttttttttttttnnN."
    ".NnntttttttttttttttttttnnN."
    ".NnntttttttttttttttttttnnN."
    ".NnntttttttttttttttttttnnN."
    ".NnntttttttttttttttttttnnN."
    ".NnntttttttttttttttttttnnN."
    ".NnnNNNNNNNNNNNNNNNNNNNnnN."
    ".NnnNRRRRRRRRRRRRRRRRRNnnN."
    ".NnnNRrrrrrrrrrrrrrrrRNnnN."
    ".NnnNRrcccrrcccrrcccrRNnnN."
    ".NnnNRrckcrrckcrrckcrRNnnN."
    ".NnnNRrrrrrrrrrrrrrrrRNnnN."
    ".NnnNRRRRRRRRRRRRRRRRRNnnN."
    "..NnnNNNNNNNNNNNNNNNNNnnN.."
    "..NnnnttttttttttttttnnnnN.."
    "...NnnnttttttttttttnnnnN..."
    "....NnnnnttttttttnnnnnN...."
    ".....NNnnnnnnnnnnnnnNN....."
    ".......NNNnnnnnnnNNN......."
    "..........NNNNNNN.........."
    "............NNN............");
ART(crate, 14, 14,
    "NNNNNNNNNNNNNN"
    "NttttttttttttN"
    "NtNNNNNNNNNNtN"
    "NtNyyyyyyyyNtN"
    "NtNyyyyyyyyNtN"
    "NtNyyyyyyyyNtN"
    "NtNyyyyyyyyNtN"
    "NtNyyyyyyyyNtN"
    "NtNyyyyyyyyNtN"
    "NtNyyyyyyyyNtN"
    "NtNyyyyyyyyNtN"
    "NtNNNNNNNNNNtN"
    "NttttttttttttN"
    "NNNNNNNNNNNNNN");
}

class Patrol : public Cabinet {
public:
    explicit Patrol(Best& b) : Cabinet(224, 288, b) {}
    // For the test: nothing may leave its place.
    bool sound() const {
        bool ok = x_ >= 0 && x_ <= w && y_ >= 0 && y_ <= h && mine_.size() <= 40 && shot_.size() <= 160 && foe_.size() <= 48 && bang_.size() <= 60 && crate_.size() <= 8;
        for (const auto& f : foe_) ok = ok && std::isfinite(f.x) && std::isfinite(f.y) && std::fabs(f.x) < 700 && std::fabs(f.y) < 700;
        for (const auto& s : shot_) ok = ok && std::isfinite(s.x) && std::isfinite(s.y);
        return ok;
    }
    int stage() const { return stage_; }

protected:
    enum Kind : uint8_t { Skiff, Runner, Plane, Mine, Barge, Trawler };
    struct Foe { float x, y, vx, vy, t, fire; int hp; uint8_t kind; int8_t group; float hurt; };
    struct Shot { float x, y, vx, vy; };
    struct Bang { float x, y, t; float big; };
    struct Crate { float x, y, vx; uint8_t what; };
    std::vector<Foe> foe_;
    std::vector<Shot> mine_, shot_;                                   // hers, theirs
    std::vector<Bang> bang_;
    std::vector<Crate> crate_;
    float x_ = 112, y_ = 240, way_ = 0, fire_ = 0, safe_ = 0, wave_ = 0, note_ = 0, quiet_ = 0, lean_ = 0;
    int stage_ = 0, waves_ = 0, arms_ = 0, last_ = -1;
    bool shield_ = false, boss_ = false;
    int group_[8] = {}, whole_[8] = {}, next_group_ = 0;
    char line_[32] = "";

    static uint32_t noise(uint32_t a) { a ^= a >> 15; a *= 0x2C1B3C6Du; a ^= a >> 12; a *= 0x297A2D39u; return a ^ a >> 15; }
    // Where the quay ends on either side, from how far up the harbour one is.
    int quay(int row, int side) const {
        const int k = row >> 5;
        const float a = float(noise(uint32_t(k * 2 + side) * 977u + uint32_t(stage_) * 31u) % 27), b = float(noise(uint32_t((k + 1) * 2 + side) * 977u + uint32_t(stage_) * 31u) % 27);
        const float t = (std::min)(1.f, float(row & 31) / 6.f);
        const float open = stage_ % 4 == 2 ? .35f : 1.f;              // out at sea there is little to run into
        return int((8 + a + (b - a) * t) * open);
    }
    float hard() const { return 1 + .28f * float((std::min)(stage_, 8)); }

    void fresh_game() override {
        foe_.clear(); mine_.clear(); shot_.clear(); bang_.clear(); crate_.clear();
        x_ = 112; y_ = 240; way_ = 0; fire_ = 0; safe_ = 2; arms_ = 0; shield_ = false;
        stage_ = -1;
        next_stage();
    }
    void next_stage() {
        ++stage_;
        waves_ = 0; wave_ = 1.6f; boss_ = false; last_ = -1;
        static const char* const names[4] = {"THE INNER HARBOUR", "MERE REACH AT DUSK", "THE OPEN SEA", "THE BAR BY NIGHT"};
        sprintf_s(line_, "%d  %s", stage_ + 1, names[stage_ % 4]);
        note_ = 2.6f;
    }
    void spawn(uint8_t kind, float x, float y, float vx, float vy, int hp, int group = -1, float t = 0) {
        if (foe_.size() >= 48) return;
        foe_.push_back({x, y, vx, vy, t, dice_.in(.5f, 1.8f), hp, kind, int8_t(group), 0});
        if (group >= 0) ++whole_[group];
    }
    int new_group() { next_group_ = (next_group_ + 1) % 8; group_[next_group_] = 0; whole_[next_group_] = 0; return next_group_; }
    void send_wave() {
        int k = dice_.of(stage_ ? 6 : waves_ < 2 ? 2 : 5);
        if (k == last_) k = (k + 1) % 5;
        last_ = k;
        const float s = hard();
        switch (k) {
            case 0: {                                                 // seaplanes on a string
                const int g = new_group();
                const float x = dice_.in(60, 164), side = dice_.unit() < .5f ? -1.f : 1.f;
                for (int i = 0; i < 6; ++i) spawn(Plane, x, -18.f - 22.f * float(i), side, 78 + 6 * s, 1, g, -.28f * float(i));
                break;
            }
            case 1:                                                   // skiffs side by side
                for (int i = 0; i < 3 + (std::min)(2, stage_); ++i) spawn(Skiff, 50 + 31.f * float(i), -14.f - 9.f * float(i % 2), 0, 44 + 5 * s, 1, -1, float(i));
                break;
            case 2:                                                   // fast ones from the quays
                for (int i = 0; i < 4; ++i) { const bool left = i % 2 == 0; spawn(Runner, left ? -12.f : 236.f, 18.f + 20.f * float(i), left ? 62.f + 6 * s : -62.f - 6 * s, 26, 2, -1, -.5f * float(i)); }
                break;
            case 3:
                for (int i = 0; i < 6 + (std::min)(4, stage_); ++i) spawn(Mine, dice_.in(38, 186), -12.f - 24.f * float(i), 0, 34, 1);
                break;
            case 4:
                spawn(Barge, dice_.in(62, 162), -30, 0, 25, 8 + 2 * (std::min)(stage_, 6));
                spawn(Skiff, 44, -40, 0, 50, 1);
                spawn(Skiff, 180, -40, 0, 50, 1);
                break;
            default: {                                                // seaplanes that aim
                const int g = new_group();
                for (int i = 0; i < 5; ++i) spawn(Plane, 112 + 26.f * float(i - 2), -18.f - 13.f * float(std::abs(i - 2)), 0, 96 + 6 * s, 1, g, 9);
            }
        }
        ++waves_;
        wave_ = (std::max)(2.1f, 4.3f - .3f * float(stage_));
    }
    void shoot(float x, float y, float angle, float speed) { if (shot_.size() < 150) shot_.push_back({x, y, std::sin(angle) * speed, std::cos(angle) * speed}); }
    float aim(float x, float y) const { return std::atan2(x_ - x, y_ - y); }
    void burst(float x, float y, float big) { if (bang_.size() < 60) bang_.push_back({x, y, 0, big}); }
    static void half(uint8_t kind, float& a, float& b) {
        static const float s[6][2] = {{5, 7}, {5, 8}, {9, 6}, {5, 5}, {12, 20}, {33, 17}};
        a = s[kind][0]; b = s[kind][1];
    }
    void sunk(Foe& f) {
        static const int pays[6] = {100, 150, 80, 50, 600, 5000};
        score_ += pays[f.kind] * (f.kind == Trawler ? stage_ + 1 : 1);
        burst(f.x, f.y, f.kind == Trawler ? 3.f : f.kind == Barge ? 2.f : 1.f);
        say(f.kind >= Barge ? "cab_boom" : "cab_hit");
        if (f.kind == Barge) { for (int i = 0; i < 4; ++i) burst(f.x + dice_.in(-10, 10), f.y + dice_.in(-18, 18), 1); drop(f.x, f.y); }
        if (f.kind == Trawler) {
            for (int i = 0; i < 14; ++i) burst(f.x + dice_.in(-32, 32), f.y + dice_.in(-16, 16), 1 + dice_.unit());
            shot_.clear();
            quiet_ = 3.2f;
        }
        if (f.group >= 0 && ++group_[f.group] == whole_[f.group]) { score_ += 500; drop(f.x, f.y); }
    }
    void drop(float x, float y) { if (crate_.size() < 8) crate_.push_back({x, y, dice_.unit() < .5f ? -18.f : 18.f, uint8_t(arms_ >= 3 ? (shield_ ? 2 : 1) : dice_.unit() < .72f ? 0 : 1)}); }
    void struck() {
        if (safe_ > 0) return;
        burst(x_, y_, 1.5f);
        if (shield_) { shield_ = false; safe_ = 1.2f; say("cab_hit"); return; }
        say("cab_lose");
        --lives_;
        for (int i = 0; i < 5; ++i) burst(x_ + dice_.in(-9, 9), y_ + dice_.in(-10, 10), 1);
        arms_ = (std::max)(0, arms_ - 1);
        shot_.clear();
        safe_ = 2.8f;
        x_ = 112; y_ = 252;
    }
    void play(const In& in, float dt) override {
        way_ += 42 * dt;
        note_ -= dt; safe_ -= dt; fire_ -= dt;
        // ---- her boat
        const float go = 118 * dt, dx = (in.on(Right) ? 1.f : 0.f) - (in.on(Left) ? 1.f : 0.f), dy = (in.on(Down) ? 1.f : 0.f) - (in.on(Up) ? 1.f : 0.f), k = dx != 0 && dy != 0 ? .75f : 1.f;
        x_ += dx * go * k; y_ += dy * go * k;
        lean_ += (dx - lean_) * .2f;
        const int row = int(way_ + float(h) - y_);
        x_ = (std::min)(float(w - quay(row, 1)) - 7.f, (std::max)(float(quay(row, 0)) + 7.f, x_));
        y_ = (std::min)(270.f, (std::max)(96.f, y_));
        if (in.on(Fire) && fire_ <= 0 && mine_.size() < 34) {
            fire_ = .14f;
            const auto one = [&](float ox, float a) { mine_.push_back({x_ + ox, y_ - 11, std::sin(a) * 330, -std::cos(a) * 330}); };
            if (arms_ == 0) one(0, 0);
            if (arms_ >= 1) { one(-4, 0); one(4, 0); }
            if (arms_ >= 2) { one(-5, -.16f); one(5, .16f); }
            if (arms_ >= 3) { one(-6, -.34f); one(6, .34f); }
            say("cab_shot");
        }
        for (Shot& s : mine_) { s.x += s.vx * dt; s.y += s.vy * dt; }
        for (Shot& s : shot_) { s.x += s.vx * dt; s.y += s.vy * dt; }
        // ---- who comes
        if (quiet_ > 0) { quiet_ -= dt; if (quiet_ <= 0) next_stage(); }
        else if (!boss_ && (wave_ -= dt) <= 0) {
            if (waves_ < 11 + (std::min)(stage_, 4)) send_wave();
            else if (foe_.empty()) { boss_ = true; spawn(Trawler, 112, -30, 0, 0, 62 + 26 * (std::min)(stage_, 8)); sprintf_s(line_, "THE BLACK TRAWLER"); note_ = 2.4f; say("cab_tide"); }
        }
        const float s = hard();
        for (Foe& f : foe_) {
            f.t += dt; f.hurt -= dt; f.fire -= dt;
            float a, b;
            half(f.kind, a, b);
            const bool sees = f.y > 8 && f.y < y_ - 34;               // nobody shoots at her from right beside her
            switch (f.kind) {
                case Skiff:
                    f.y += f.vy * dt; f.x += std::sin(f.t * 2.4f) * 38 * dt;
                    if (f.fire <= 0 && sees) { f.fire = 2.8f / s; shoot(f.x, f.y + 8, aim(f.x, f.y), 78 + 8 * s); }
                    break;
                case Runner:
                    if (f.t > 0) { f.x += f.vx * dt; f.y += f.vy * dt; if ((f.x < 30 && f.vx < 0) || (f.x > 194 && f.vx > 0)) f.vx = -f.vx; }
                    if (f.fire <= 0 && sees) { f.fire = 2.1f / s; shoot(f.x, f.y + 8, aim(f.x, f.y), 90 + 8 * s); }
                    break;
                case Plane:
                    if (f.t > 8) { f.y += f.vy * dt; f.x += (std::max)(-34.f, (std::min)(34.f, x_ - f.x)) * dt; }
                    else { f.y += f.vy * dt; f.x += f.vx * std::cos(f.t * 2.f) * 92 * dt; }
                    if (f.fire <= 0 && sees && f.t > 8) { f.fire = 9; shoot(f.x, f.y + 8, aim(f.x, f.y), 96 + 8 * s); }
                    break;
                case Mine: f.y += f.vy * dt; f.x += std::sin(f.t * 1.3f + f.y * .02f) * 9 * dt; break;
                case Barge:
                    f.y += f.vy * dt;
                    if (f.fire <= 0 && sees) { f.fire = 2.3f / s; for (int i = -1; i <= 1; ++i) shoot(f.x, f.y + 10, aim(f.x, f.y) + .27f * float(i), 74 + 7 * s); say("cab_letter"); }
                    break;
                default: {
                    f.y += ((std::min)(54.f, 54.f + 10 * std::sin(f.t * .8f)) - f.y) * dt * 1.1f;
                    f.x = 112 + 58 * std::sin((std::max)(0.f, f.t - 1.5f) * .62f);
                    if (f.fire <= 0 && f.t > 2) {
                        const int turn = int(f.t / 4.2f) % 3;
                        if (turn == 0) { f.fire = 1.05f / s; for (int i = -2; i <= 2; ++i) shoot(f.x, f.y + 16, aim(f.x, f.y) + .24f * float(i), 84 + 6 * s); }
                        else if (turn == 1) { f.fire = .19f; shoot(f.x + (int(f.t * 5) % 2 ? 26.f : -26.f), f.y + 10, std::sin(f.t * 2.1f) * .95f, 92 + 5 * s); }
                        else { f.fire = 1.5f / s; for (int i = 0; i < 12; ++i) shoot(f.x, f.y, 6.2832f * float(i) / 12 + f.t, 66 + 5 * s); }
                        say("cab_letter");
                    }
                }
            }
            // ---- shots that sit, boats that meet
            for (Shot& q : mine_)
                if (f.hp > 0 && f.y > -b && std::fabs(q.x - f.x) < a + 2 && std::fabs(q.y - f.y) < b + 4) {
                    q.y = -999;
                    f.hurt = .08f;
                    if (--f.hp <= 0) sunk(f); else if (f.kind == Trawler) score_ += 10;
                }
            if (f.hp > 0 && std::fabs(x_ - f.x) < a + 2 && std::fabs(y_ - f.y) < b + 5 && safe_ <= 0) {
                struck();
                if (f.kind < Barge) { f.hp = 0; burst(f.x, f.y, 1); }
            }
            if (f.y > 330 || (f.t > 14 && f.kind != Trawler)) f.hp = 0;
        }
        for (size_t i = 0; i < shot_.size(); ++i)
            if (std::fabs(shot_[i].x - x_) < 3.4f && std::fabs(shot_[i].y - y_) < 5.5f && safe_ <= 0) { shot_[i].y = 999; struck(); break; }       // struck() may have cleared them
        for (Crate& c : crate_) {
            c.y += 40 * dt; c.x += c.vx * dt;
            if (c.x < 44 || c.x > 180) { c.vx = -c.vx; c.x = (std::min)(180.f, (std::max)(44.f, c.x)); }
            if (std::fabs(c.x - x_) < 13 && std::fabs(c.y - y_) < 16) {
                c.y = 999;
                score_ += 200;
                if (c.what == 0) { arms_ = (std::min)(3, arms_ + 1); sprintf_s(line_, "BIGGER GUNS"); }
                else if (c.what == 1) { shield_ = true; sprintf_s(line_, "A CORK FENDER"); }
                else { score_ += 1800; sprintf_s(line_, "CONFISCATED  2000"); }
                note_ = 1.3f;
                say("cab_power");
            }
        }
        for (Bang& q : bang_) q.t += dt;
        const auto sweep = [](auto& v, auto gone) { v.erase(std::remove_if(v.begin(), v.end(), gone), v.end()); };
        sweep(foe_, [](const Foe& f) { return f.hp <= 0; });
        sweep(mine_, [](const Shot& q) { return q.y < -10 || q.x < -10 || q.x > 234; });
        sweep(shot_, [](const Shot& q) { return q.y < -20 || q.y > 296 || q.x < -10 || q.x > 234; });
        sweep(crate_, [](const Crate& c) { return c.y > 300; });
        sweep(bang_, [](const Bang& q) { return q.t > .5f; });
    }
    In think() override {
        In in;
        in.held = Fire;
        float go = 0, up = 0, best = 1e9f;
        for (const Foe& f : foe_) if (f.y > 0 && f.y < y_ - 20 && std::fabs(f.x - x_) < best) { best = std::fabs(f.x - x_); go = f.x - x_; }
        for (const Crate& c : crate_) if (std::fabs(c.y - y_) < 90) go = c.x - x_;
        for (const Shot& q : shot_) {
            const float dx = x_ - q.x, dy = y_ - q.y;
            if (dy > -8 && dy < 62 && std::fabs(dx) < 15) { go = dx >= 0 ? 60.f : -60.f; if (x_ < 40) go = 60; if (x_ > 184) go = -60; }
        }
        for (const Foe& f : foe_) if (std::fabs(f.y - y_) < 46 && std::fabs(f.x - x_) < 26) go = x_ > f.x ? 50.f : -50.f;
        if (y_ < 236) up = 1;
        in.held |= uint8_t(go > 4 ? Right : go < -4 ? Left : 0) | uint8_t(up > 0 ? Down : 0);
        return in;
    }

    // ---------------------------------------------------------------------------------------------- pictures
    void sea(Pic& o) const {
        static const uint32_t deep[4] = {rgb(16, 74, 108), rgb(74, 58, 104), rgb(10, 92, 126), rgb(8, 22, 52)}, light[4] = {rgb(48, 124, 156), rgb(226, 132, 96), rgb(76, 172, 190), rgb(70, 96, 150)};
        const int c = stage_ < 0 ? 0 : stage_ % 4;
        const uint32_t d2 = mix(deep[c], light[c], .16f);
        const int go = int(way_);
        for (int y = 0; y < h; ++y) {
            const int row = go + h - y;
            uint32_t* const p = &o.px[size_t(y) * size_t(w)];
            const uint32_t n = noise(uint32_t(row) * 7u);
            for (int x = 0; x < w; ++x) p[x] = ((x + int(6 * std::sin(float(row) * .05f)) + int(n & 1)) >> 4 & 1) ^ (row >> 4 & 1) ? deep[c] : d2;
            for (int k = 0; k < 3; ++k) {                             // crests
                const uint32_t q = noise(uint32_t(row) * 13u + uint32_t(k) * 101u);
                if ((q & 3) != 0) continue;
                const int x = int((q >> 4) % 240) - 8 + int(3 * std::sin(clock_ * 2 + float(row))), l = 4 + int(q >> 12 & 7);
                for (int i = 0; i < l; ++i) if (x + i >= 0 && x + i < w) p[x + i] = i == 0 || i == l - 1 ? mix(deep[c], light[c], .6f) : light[c];
            }
            for (int side = 0; side < 2; ++side) {                    // stone, with its wet foot
                const int q = quay(row, side), course = row / 8 % 2 * 6;
                for (int i = -3; i < q; ++i) {
                    const int x = side ? w - 1 - (q - 1 - i) : q - 1 - i;
                    if (x < 0 || x >= w) continue;
                    const int in_ = i;                                // from the edge inland
                    uint32_t s;
                    if (in_ < 0) s = mix(deep[c], BLACK, .45f);
                    else if (in_ < 2) s = rgb(188, 176, 152);
                    else if (in_ < 5) s = rgb(134, 124, 108);
                    else s = row % 8 == 0 || (in_ + course) % 12 == 0 ? rgb(84, 80, 76) : rgb(112, 106, 98);
                    if (c == 3) s = mix(s, NAVY, .55f);
                    if (c == 1) s = mix(s, rgb(90, 50, 70), .35f);
                    p[x] = s;
                }
            }
        }
        for (int k = go / 64 - 1; k < (go + h) / 64 + 2; ++k)         // bollards, crates, a rope
            for (int side = 0; side < 2; ++side) {
                const uint32_t q = noise(uint32_t(k) * 53u + uint32_t(side) * 7u + 3u);
                const int row = k * 64 + int(q % 40), y = go + h - row, d = quay(row, side), x = side ? w - d + 4 : d - 5;
                if (d < 12) continue;
                o.disc(float(x), float(y), 2.6f, rgb(30, 30, 34));
                o.dot(x - 1, y - 1, GREY);
                if ((q >> 8 & 3) == 0 && d > 20) {
                    const int bx = side ? w - 10 : 2;
                    o.rect(bx, y - 6, bx + 9, y + 5, rgb(128, 84, 46));
                    o.ring(bx, y - 6, bx + 9, y + 5, rgb(76, 46, 28));
                }
            }
    }
    void wake(Pic& o, float x, float y, float s) const {
        for (int i = 0; i < 9; ++i) {
            const float k = std::fmod(float(i) + clock_ * 14, 9.f);
            const int a = int(2 + k * .75f), r = int(y + k * 2.6f * s);
            const uint32_t c = mix(WHITE, rgb(60, 130, 160), k / 9);
            o.dot(int(x) - a, r, c); o.dot(int(x) + a, r, c);
            if (i % 2) { o.dot(int(x) - a / 2, r, c); o.dot(int(x) + a / 2, r, c); }
        }
    }
    void trawler(Pic& o, const Foe& f) const {
        const int x = int(f.x), y = int(f.y);
        const bool hit = f.hurt > 0;
        const auto c = [&](uint32_t q) { return hit ? mix(q, WHITE, .7f) : q; };
        for (int i = -36; i <= 36; ++i) {                             // the hull lies across
            const float t = std::fabs(float(i)) / 36;
            const int b = int(17 * std::sqrt((std::max)(0.f, 1 - t * t * t)));
            o.rect(x + i, y - b, x + i + 1, y + b, c(rgb(22, 22, 28)));
            if (b > 3) { o.rect(x + i, y - b + 2, x + i + 1, y + b - 2, c((i & 3) ? rgb(74, 56, 48) : rgb(58, 42, 38))); }
            if (b > 1) { o.dot(x + i, y - b, c(rgb(150, 34, 34))); o.dot(x + i, y + b - 1, c(rgb(150, 34, 34))); }
        }
        o.rect(x - 12, y - 9, x + 9, y + 9, c(rgb(154, 150, 140)));
        o.ring(x - 12, y - 9, x + 9, y + 9, c(rgb(60, 58, 60)));
        o.rect(x - 9, y + 5, x + 6, y + 8, c(rgb(250, 210, 90)));
        o.disc(float(x) - 2, float(y) - 2, 5, c(rgb(30, 30, 34)));
        o.disc(float(x) - 2, float(y) - 2, 3, c(rgb(170, 60, 40)));
        for (int s = -1; s <= 1; s += 2) {
            const float a = aim(f.x + 26.f * float(s), f.y);
            o.disc(f.x + 26.f * float(s), f.y, 6, c(rgb(56, 62, 70)));
            o.disc(f.x + 26.f * float(s), f.y, 3.6f, c(rgb(120, 126, 136)));
            for (int i = 3; i < 11; ++i) o.disc(f.x + 26.f * float(s) + std::sin(a) * float(i), f.y + std::cos(a) * float(i), 1.6f, c(rgb(30, 32, 38)));
        }
        const float full = float(62 + 26 * (std::min)(stage_, 8));
        o.rect(62, 22, 162, 26, rgb(40, 12, 16));
        o.rect(62, 22, 62 + int(100 * (std::max)(0.f, float(f.hp)) / full), 26, RED);
        o.ring(61, 21, 163, 27, WHITE);
    }
    void bang(Pic& o, const Bang& b) const {
        const float t = b.t / .5f, r = (4 + 13 * t) * b.big * (1 - .35f * t);
        const uint32_t c[3] = {mix(WHITE, YELLOW, t), mix(YELLOW, RED, t), mix(ORANGE, rgb(60, 30, 40), t)};
        if (t < .75f) { o.disc(b.x, b.y, r, c[2]); o.disc(b.x, b.y, r * .72f, c[1]); o.disc(b.x, b.y, r * .42f * (1 - t), c[0]); }
        for (int i = 0; i < 7; ++i) { const float a = float(i) * .9f + b.x; o.dot(int(b.x + std::cos(a) * r * 1.35f), int(b.y + std::sin(a) * r * 1.35f), c[1]); }
    }
    void picture(Pic& o) override {
        using namespace patrol;
        sea(o);
        for (const Crate& c : crate_) { put(o, crate, c.x, c.y + std::sin(clock_ * 5) * 1.5f); const char s[2] = {"GF+"[c.what], 0}; text(o, int(c.x) - 2, int(c.y) - 3 + int(std::sin(clock_ * 5) * 1.5f), s, rgb(120, 40, 20)); }
        for (const Foe& f : foe_) {
            const uint32_t all = f.hurt > 0 ? WHITE : 0;
            switch (f.kind) {
                case Skiff: put(o, skiff, f.x, f.y, int(f.t * 6) & 1, all, true); break;
                case Runner: put(o, runner, f.x, f.y, false, all); break;
                case Plane: for (int i = -8; i <= 8; ++i) for (int j = -3; j <= 3; ++j) if ((i + j) & 1) o.dot(int(f.x) + 9 + i, int(f.y) + 15 + j, rgb(8, 30, 50)); put(o, plane, f.x, f.y, false, all, false); break;
                case Mine: put(o, mine, f.x, f.y, false, all); if (std::fmod(f.t, .6f) < .15f) o.disc(f.x, f.y, 2.2f, RED); break;
                case Barge: {
                    put(o, barge, f.x, f.y, false, all);
                    o.disc(f.x, f.y + 4, 5, rgb(50, 54, 60)); o.disc(f.x, f.y + 4, 3, GREY);
                    const float a = aim(f.x, f.y + 4);
                    for (int i = 2; i < 9; ++i) o.disc(f.x + std::sin(a) * float(i), f.y + 4 + std::cos(a) * float(i), 1.4f, rgb(24, 26, 30));
                    break;
                }
                default: trawler(o, f);
            }
        }
        if (lives_ > 0 && (safe_ <= 0 || std::fmod(clock_, .16f) < .1f)) {
            wake(o, x_ - lean_ * 2, y_ + 10, 1);
            put(o, launch, x_, y_);
            if (std::fmod(clock_, .5f) < .25f) { o.rect(int(x_) - 1, int(y_) - 1, int(x_) + 1, int(y_) + 1, rgb(90, 160, 255)); }
            if (shield_) { const float r = 15 + std::sin(clock_ * 7); for (int i = 0; i < 40; ++i) { const float a = float(i) * .157f; o.dot(int(x_ + r * std::cos(a)), int(y_ + r * std::sin(a)), i & 1 ? ORANGE : WHITE); } }
        }
        for (const Shot& q : mine_) { o.rect(int(q.x) - 1, int(q.y) - 5, int(q.x) + 1, int(q.y) + 3, YELLOW); o.rect(int(q.x) - 1, int(q.y) - 5, int(q.x) + 1, int(q.y) - 2, WHITE); }
        for (const Bang& b : bang_) bang(o, b);
        for (const Shot& q : shot_) { o.disc(q.x, q.y, 3.4f, std::fmod(clock_, .12f) < .06f ? RED : PINK); o.disc(q.x, q.y, 1.7f, WHITE); }
        // ---- the count
        char s[40];
        o.rect(0, 0, w, 18, BLACK);
        sprintf_s(s, "%06d", score_);
        text(o, 4, 1, "1UP", RED); text(o, 4, 10, s, WHITE);
        sprintf_s(s, "%06d", top());
        text(o, 94, 1, "HIGH", RED); text(o, 88, 10, s, WHITE);
        for (int i = 0; i < (std::min)(5, lives_ - 1); ++i) { const int x = 214 - i * 10; o.rect(x - 1, 5, x + 2, 15, WHITE); o.rect(x - 3, 9, x + 4, 15, rgb(204, 210, 216)); o.rect(x - 1, 9, x + 2, 12, rgb(60, 120, 232)); }
        if (note_ > 0 && line_[0] && !(demo_ && state() == Attract)) middle(o, 100, line_, YELLOW, 1, BLACK);
    }
    void cover(Pic& o) override {
        if (stage_ < 0) { stage_ = 3; }
        const int keep = stage_;
        const float at = way_;
        stage_ = 3; way_ = clock_ * 42;
        sea(o);
        stage_ = keep; way_ = at;
        // a searchlight goes round
        const float a = std::sin(clock_ * .7f) * .7f;
        for (int y = 60; y < 246; ++y) {
            const float d = float(246 - y), mid = 112 + d * std::tan(a), half_ = 3 + d * .13f;
            for (int x = int(mid - half_); x < int(mid + half_); ++x) if (x >= 0 && x < w) { uint32_t& p = o.px[size_t(y) * size_t(w) + size_t(x)]; p = mix(p, rgb(240, 236, 190), .30f * (1 - d / 240)); }
        }
        title(o, 58, "HARBOUR", 5, rgb(120, 210, 255), rgb(20, 70, 190), NAVY);
        title(o, 104, "PATROL", 5, YELLOW, RED, rgb(60, 8, 20));
        using namespace patrol;
        put(o, runner, 58 + 30 * std::sin(clock_ * 1.3f), 176);
        put(o, runner, 168 + 30 * std::sin(clock_ * 1.1f + 2), 166);
        put(o, plane, 112 + 70 * std::sin(clock_ * .9f), 150);
        wake(o, 112, 236, 1.2f);
        put(o, launch, 112, 226);
    }
};
} }
