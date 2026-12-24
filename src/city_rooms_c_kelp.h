// KELP MAZE, 224 x 288: a diver, a hundred and sixty pearls, four animals with ideas of their own, and a tide that turns
// and carries everybody along. Every maze is a new one: grown, mirrored, without dead ends. Our own.
#pragma once
#include "city_rooms_c_patrol.h"

namespace trmod { namespace cabinet {
namespace kelp {
ART(diver0, 13, 13,
    "....YYYYY...."
    "...YyyyyyY..."
    "..YyyCCCyyY.."
    "..YyCccwCyY.."
    "..YyCcccCyY.."
    "...YyCCCyY..."
    "....YYYYY...."
    "..nRRrrrRRn.."
    ".nnRrrrrrRnn."
    ".n.RRrrrRR.n."
    "....RR.RR...."
    "...NN...NN..."
    "...NN...NN...");
ART(diver1, 13, 13,
    "....YYYYY...."
    "...YyyyyyY..."
    "..YyyCCCyyY.."
    "..YyCccwCyY.."
    "..YyCcccCyY.."
    "...YyCCCyY..."
    "....YYYYY...."
    ".nnRRrrrRRnn."
    "nn.RrrrrrR.nn"
    "...RRrrrRR..."
    "....RR.RRN..."
    "...NN...NN..."
    "..NN.........");
ART(eel0, 13, 13,
    "....HHHHH...."
    "...HGGGGGH..."
    "..HGGwkGwkH.."
    "..HGGwwGwwH.."
    "..HGGGGGGGH.."
    "...HGwwwwGH.."
    "....HGGGGH..."
    "...HGGGHH...."
    "..HGGGH......"
    "..HGGGHHH...."
    "...HGGGGGHH.."
    "....HHGGGGGH."
    "......HHHHH..");
ART(eel1, 13, 13,
    "....HHHHH...."
    "...HGGGGGH..."
    "..HGGwkGwkH.."
    "..HGGwwGwwH.."
    "..HGGGGGGGH.."
    "..HGwkwkwGH.."
    "...HGGGGH...."
    "....HGGGH...."
    ".....HGGGH..."
    "...HHHGGGH..."
    ".HHGGGGGH...."
    "HGGGGGHH....."
    ".HHHHH.......");
ART(crab0, 13, 13,
    ".RR.......RR."
    "RrrR.....RrrR"
    "Rr.R.....R.rR"
    ".RrR.w.w.RrR."
    "..Rr.k.k.rR.."
    "...RRrRrRR..."
    "..RrrrrrrrR.."
    ".RrrrrrrrrrR."
    ".RrrkkkkkrrR."
    "..RrrrrrrrR.."
    ".R.RRRRRRR.R."
    "R..R.R.R.R..R"
    "..R..R.R..R..");
ART(crab1, 13, 13,
    "............."
    ".RRR.....RRR."
    "Rr.rR...Rr.rR"
    ".RrrRw.wRrrR."
    "..RR.k.k.RR.."
    "...RRrRrRR..."
    "..RrrrrrrrR.."
    ".RrrrrrrrrrR."
    ".RrrrkkkrrrR."
    "..RrrrrrrrR.."
    "..RRRRRRRRR.."
    ".R..R.R.R..R."
    ".R..R.R.R..R.");
ART(jelly0, 13, 13,
    "....VVVVV...."
    "..VVvvvvvVV.."
    ".VvvwvvvvvvV."
    ".VvwvvvvvvvV."
    "VvvvkkvkkvvvV"
    "VvvvkwvkwvvvV"
    "VvvvvvvvvvvvV"
    "VVvVVvVvVVvVV"
    ".v.v.v.v.v.v."
    ".v.v..v..v.v."
    "..v.v.v.v.v.."
    "..v..v..v...."
    ".....v.......");
ART(jelly1, 13, 13,
    "............."
    "...VVVVVVV..."
    ".VVvvvvvvvVV."
    "VvvwvvvvvvvvV"
    "VvwvkkvkkvvvV"
    "VvvvkwvkwvvvV"
    "VVvvvvvvvvvVV"
    ".VvVVvVvVVvV."
    ".v..v.v.v..v."
    "..v.v..v.v..."
    "..v..v.v..v.."
    "...v.v..v.v.."
    ".......v.....");
ART(pike0, 13, 13,
    "............."
    ".....BB......"
    "....BbbB....."
    "..BBbbbbBB..B"
    ".BbbbbbbbbBBb"
    "BbwkbbbbbbbbB"
    "BbwwbbbcbbbbB"
    ".kkkkbbbbbbbB"
    ".wbwbbbcbbBBb"
    "..BBbbbbBB..B"
    "....BbbB....."
    ".....BB......"
    ".............");
ART(pike1, 13, 13,
    "............."
    ".....BB......"
    "....BbbB....B"
    "..BBbbbbBB.Bb"
    ".BbbbbbbbbBbB"
    "BbwkbbbbbbbB."
    "BkkkkbbcbbbB."
    ".w.w.bbbbbbB."
    ".kkkkbbcbbBbB"
    "..BBbbbbBB.Bb"
    "....BbbB....B"
    ".....BB......"
    ".............");
ART(scared0, 13, 13,
    "....lllll...."
    "..llwwwwwll.."
    ".lwwwwwwwwwl."
    ".lwkkwwwkkwl."
    "lwwkkwwwkkwwl"
    "lwwwwwwwwwwwl"
    "lwwwwkkkwwwwl"
    "lwwwkwwwkwwwl"
    ".lwwwwwwwwwl."
    ".lwwwwwwwwwl."
    "..llwwwwwll.."
    "....lllll...."
    ".............");
ART(chest, 13, 11,
    "..NNNNNNNNN.."
    ".NnnnnnnnnnN."
    "NnnnnnnnnnnnN"
    "NYYYYYYYYYYYN"
    "NyywyyyyywyyN"
    "NNNNNYYYNNNNN"
    "NnnnnYkYnnnnN"
    "NnnnnYYYnnnnN"
    "NnnnnnnnnnnnN"
    "NnnnnnnnnnnnN"
    "NNNNNNNNNNNNN");
}

class Kelp : public Cabinet {
public:
    static constexpr int kW = 17, kH = 19, kT = 13, kX0 = 1, kY0 = 24;
    explicit Kelp(Best& b) : Cabinet(224, 288, b), floor_(224, 288) {}
    bool sound() const {
        const auto good = [&](const Actor& a) { return a.x >= 0 && a.x < kW && a.y >= 0 && a.y < kH && open(a.x, a.y) && a.f >= 0 && a.f < 1.f && a.d >= -1 && a.d < 4; };
        bool ok = good(me_) && pearls_ >= 0 && pearls_ < kW * kH;
        for (const Actor& a : fish_) ok = ok && good(a);
        return ok;
    }
    int level() const { return level_; }
    // For the test: every pearl can be reached, there is no dead end.
    bool good_maze() const {
        int d[kW * kH];
        flood(me_.x, me_.y, d);
        for (int y = 0; y < kH; ++y) for (int x = 0; x < kW; ++x) {
            if (!open(x, y)) continue;
            int ways = 0;
            for (int k = 0; k < 4; ++k) ways += open(wrap(x + dx(k)), y + dy(k));
            if (d[y * kW + x] < 0 || ways < 2) return false;
        }
        return pearls_ > 90;
    }

protected:
    struct Actor { int x = 1, y = 1, d = -1; float f = 0; int mode = 0; float wait = 0; int home = 0; };     // mode of a fish: 0 about, 1 a bubble on its way home
    uint8_t tile_[kH][kW] = {}, food_[kH][kW] = {};                   // 1 kelp; 1 pearl, 2 lamp
    Actor me_, fish_[4];
    int want_ = -1, level_ = 0, pearls_ = 0, eaten_ = 0, catch_ = 0, chest_x_ = 8, chest_y_ = 9;
    float fear_ = 0, tide_ = 0, pause_ = 0, chest_ = 0, dead_ = 0, note_ = 0, beat_ = 0;
    int push_ = 0;
    char line_[24] = "";
    Pic floor_;

    static int dx(int k) { return k == 2 ? -1 : k == 3 ? 1 : 0; }     // up down left right
    static int dy(int k) { return k == 0 ? -1 : k == 1 ? 1 : 0; }
    static uint32_t noise(uint32_t a) { a ^= a >> 15; a *= 0x2C1B3C6Du; a ^= a >> 12; a *= 0x297A2D39u; return a ^ a >> 15; }
    static int back(int k) { return k < 0 ? -1 : k ^ 1; }
    static int wrap(int x) { return x < 0 ? kW - 1 : x >= kW ? 0 : x; }
    bool open(int x, int y) const { return y >= 0 && y < kH && x >= 0 && x < kW && !tile_[y][x]; }
    void flood(int x0, int y0, int* d) const {
        for (int i = 0; i < kW * kH; ++i) d[i] = -1;
        int queue[kW * kH], a = 0, b = 0;
        queue[b++] = y0 * kW + x0;
        d[y0 * kW + x0] = 0;
        while (a < b) {
            const int q = queue[a++], x = q % kW, y = q / kW;
            for (int k = 0; k < 4; ++k) {
                const int u = wrap(x + dx(k)), v = y + dy(k);
                if (!open(u, v) || d[v * kW + u] >= 0) continue;
                d[v * kW + u] = d[q] + 1;
                queue[b++] = v * kW + u;
            }
        }
    }
    void grow() {
        for (auto& r : tile_) for (uint8_t& t : r) t = 1;
        const auto both = [&](int x, int y) { tile_[y][x] = 0; tile_[y][kW - 1 - x] = 0; };
        // The left half: a tree through four by nine chambers.
        bool seen[4][9] = {};
        int stack[40], n = 0;
        stack[n++] = 0; seen[0][0] = true; both(1, 1);
        while (n) {
            const int c = stack[n - 1], i = c % 4, j = c / 4;
            int way[4], m = 0;
            for (int k = 0; k < 4; ++k) { const int u = i + dx(k), v = j + dy(k); if (u >= 0 && u < 4 && v >= 0 && v < 9 && !seen[u][v]) way[m++] = k; }
            if (!m) { --n; continue; }
            const int k = way[dice_.of(m)], u = i + dx(k), v = j + dy(k);
            seen[u][v] = true;
            both(2 * i + 1 + dx(k), 2 * j + 1 + dy(k));
            both(2 * u + 1, 2 * v + 1);
            stack[n++] = v * 4 + u;
        }
        for (int j : {0, 4, 8}) tile_[2 * j + 1][8] = 0;              // the halves meet
        tile_[2 * (1 + dice_.of(3)) + 1][8] = 0;
        tile_[2 * (5 + dice_.of(3)) + 1][8] = 0;
        const int out = 2 * (2 + dice_.of(5)) + 1;                    // in at one side, out at the other
        both(0, out);
        for (int round = 0; round < 3; ++round)                       // no dead ends
            for (int j = 0; j < 9; ++j) for (int i = 0; i < 4; ++i) {
                const int x = 2 * i + 1, y = 2 * j + 1;
                int ways = 0, shut[4], m = 0;
                for (int k = 0; k < 4; ++k) {
                    const int u = x + dx(k), v = y + dy(k);
                    if (!tile_[v][u]) ++ways;
                    else if (u > 0 && v > 0 && v < kH - 1) shut[m++] = k;
                }
                if (m && (ways < 2 || (round == 2 && dice_.unit() < .16f))) { const int k = shut[dice_.of(m)]; both(x + dx(k), y + dy(k)); }
            }
        pearls_ = 0;
        for (int y = 0; y < kH; ++y) for (int x = 0; x < kW; ++x) { food_[y][x] = !tile_[y][x]; pearls_ += food_[y][x]; }
        for (int x : {1, kW - 2}) for (int y : {3, kH - 4}) if (food_[y][x]) food_[y][x] = 2;
        for (int x = 7; x < 10; ++x) if (food_[9][x]) { food_[9][x] = 0; --pearls_; }
        eaten_ = 0;
        paint();
    }
    void places() {
        me_ = Actor();
        me_.x = 8; me_.y = 17;
        if (food_[17][8]) { food_[17][8] = 0; --pearls_; }
        want_ = -1;
        for (int i = 0; i < 4; ++i) { fish_[i] = Actor(); fish_[i].x = 7 + i % 3; fish_[i].y = 9; fish_[i].wait = .6f + 2.6f * float(i); fish_[i].home = i; }
        fear_ = 0; dead_ = 0; push_ = 0; tide_ = 13; pause_ = 1.1f;
    }
    void fresh_game() override { level_ = 0; chest_ = 0; grow(); places(); sprintf_s(line_, "DIVE 1"); note_ = 2; }

    float pace(const Actor& a, float s) const { return push_ && a.d >= 2 ? s * (dx(a.d) == push_ ? 1.4f : .62f) : s; }
    float px(const Actor& a) const { float x = float(a.x) + (a.d >= 0 ? float(dx(a.d)) * a.f : 0.f); return x; }
    float py(const Actor& a) const { return float(a.y) + (a.d >= 0 ? float(dy(a.d)) * a.f : 0.f); }
    void eat() {
        uint8_t& q = food_[me_.y][me_.x];
        if (q) {
            score_ += q == 2 ? 50 : 10;
            say(q == 2 ? "cab_power" : "cab_pearl");
            if (q == 2) { fear_ = (std::max)(2.4f, 6.5f - .5f * float(level_)); catch_ = 0; for (Actor& f : fish_) if (!f.mode && f.d >= 0) { f.x = wrap(f.x + dx(f.d)); f.y += dy(f.d); f.f = 1 - f.f; f.d = back(f.d); if (f.f >= 1) f.f = .999f; } }
            q = 0;
            --pearls_;
            if (++eaten_ == 55 || eaten_ == 110) { chest_ = 9; chest_x_ = 8; chest_y_ = 9; }
        }
        if (chest_ > 0 && me_.x == chest_x_ && me_.y == chest_y_) { chest_ = 0; score_ += 500 * (level_ + 1); sprintf_s(line_, "%d", 500 * (level_ + 1)); note_ = 1.4f; say("cab_life"); }
    }
    void play(const In& in, float dt) override {
        note_ -= dt;
        if (dead_ > 0) { if ((dead_ -= dt) <= 0) { if (--lives_ > 0) places(); } return; }
        if (pearls_ <= 0) {
            if (pause_ <= 0) { pause_ = 1.6f; say("cab_life"); score_ += 1000; }
            if ((pause_ -= dt) <= 0) { ++level_; grow(); places(); sprintf_s(line_, "DIVE %d", level_ + 1); note_ = 2; }
            return;
        }
        const int k = in.on(Up) ? 0 : in.on(Down) ? 1 : in.on(Left) ? 2 : in.on(Right) ? 3 : -1;
        if (k >= 0) want_ = k;
        if (in.hit(Up)) want_ = 0; if (in.hit(Down)) want_ = 1; if (in.hit(Left)) want_ = 2; if (in.hit(Right)) want_ = 3;
        if (pause_ > 0) { pause_ -= dt; return; }
        chest_ -= dt;
        fear_ = (std::max)(0.f, fear_ - dt);
        // ---- the tide
        if ((tide_ -= dt) <= 0) {
            if (push_) { push_ = 0; tide_ = 12; }
            else { push_ = dice_.unit() < .5f ? -1 : 1; tide_ = 5; say("cab_tide"); }
        }
        // ---- the diver
        if (me_.d >= 0 && want_ == back(me_.d) && me_.f > 0) { me_.x = wrap(me_.x + dx(me_.d)); me_.y += dy(me_.d); me_.d = want_; me_.f = (std::min)(.999f, 1 - me_.f); }
        if (me_.d < 0) { if (want_ >= 0 && open(wrap(me_.x + dx(want_)), me_.y + dy(want_))) me_.d = want_; else want_ = me_.d < 0 && k < 0 ? -1 : want_; }
        if (me_.d >= 0) {
            me_.f += pace(me_, 5.4f + .12f * float((std::min)(level_, 6))) * dt;
            if (me_.f >= 1) {
                me_.f -= 1;
                me_.x = wrap(me_.x + dx(me_.d)); me_.y += dy(me_.d);
                eat();
                if (want_ >= 0 && open(wrap(me_.x + dx(want_)), me_.y + dy(want_))) me_.d = want_;
                else if (!open(wrap(me_.x + dx(me_.d)), me_.y + dy(me_.d))) { me_.d = -1; me_.f = 0; }
            }
        }
        // ---- the others
        beat_ += dt;
        const bool hunt = std::fmod(beat_, 26.f) > 6;
        for (Actor& f : fish_) {
            if (f.wait > 0) { f.wait -= dt; continue; }
            const bool pale = fear_ > 0 && !f.mode;
            if (f.d < 0) turn(f, hunt, pale);
            if (f.d < 0) continue;
            f.f += pace(f, f.mode ? 10.f : pale ? 2.9f : (std::min)(5.7f, 4.3f + .22f * float(level_) + (f.home == 0 ? .25f : 0.f))) * dt;
            if (f.f >= 1) {
                f.f = (std::min)(.999f, f.f - 1);
                f.x = wrap(f.x + dx(f.d)); f.y += dy(f.d);
                if (f.mode && f.x == 8 && f.y == 9) { f.mode = 0; f.wait = 1.2f; f.d = -1; f.f = 0; continue; }
                turn(f, hunt, pale);
            }
            float ax = std::fabs(px(f) - px(me_));
            ax = (std::min)(ax, std::fabs(ax - kW));
            if (!f.mode && ax + std::fabs(py(f) - py(me_)) < .72f) {
                if (fear_ > 0) {
                    f.mode = 1;
                    const int won = 200 << (std::min)(catch_++, 3);
                    score_ += won;
                    sprintf_s(line_, "%d", won);
                    note_ = 1;
                    say("cab_hit");
                } else { dead_ = 1.7f; say("cab_lose"); return; }
            }
        }
    }
    void turn(Actor& f, bool hunt, bool pale) {
        int tx = me_.x, ty = me_.y;
        if (f.mode) { tx = 8; ty = 9; }
        else if (!hunt) { tx = f.home & 1 ? kW - 2 : 1; ty = f.home & 2 ? kH - 2 : 1; }
        else if (f.home == 1) { tx += 4 * (me_.d >= 0 ? dx(me_.d) : 0); ty += 4 * (me_.d >= 0 ? dy(me_.d) : 0); }                    // the crab cuts her off
        else if (f.home == 2) { if (std::abs(f.x - me_.x) + std::abs(f.y - me_.y) < 5) { tx = 1; ty = kH - 2; } }                         // the jelly loses heart
        else if (f.home == 3) { tx = kW - 1 - me_.x; }                                                                                 // the pike comes from the other side
        int d[kW * kH];
        if (f.mode) flood(8, 9, d);
        int best = -1;
        float least = 1e9f;
        for (int k = 0; k < 4; ++k) {
            const int u = wrap(f.x + dx(k)), v = f.y + dy(k);
            if (!open(u, v)) continue;
            float c = float((u - tx) * (u - tx) + (v - ty) * (v - ty));
            if (f.mode) c = float(d[v * kW + u]);
            else if (pale) c = -float(std::abs(u - me_.x) + std::abs(v - me_.y)) + 6 * dice_.unit();
            else if (f.home == 2 && dice_.unit() < .25f) c *= dice_.unit();
            if (!f.mode && f.d >= 0 && k == back(f.d)) c += 1e6f;
            if (c < least) { least = c; best = k; }
        }
        f.d = best;
    }
    In think() override {
        In in;
        if (me_.d >= 0 && me_.f > .12f && me_.f < .88f) return in;
        const int x = me_.d >= 0 && me_.f > .5f ? wrap(me_.x + dx(me_.d)) : me_.x, y = me_.d >= 0 && me_.f > .5f ? me_.y + dy(me_.d) : me_.y;
        int d[kW * kH];
        float best = 1e9f;
        int go = -1;
        for (int k = 0; k < 4; ++k) {
            const int u = wrap(x + dx(k)), v = y + dy(k);
            if (!open(u, v)) continue;
            flood(u, v, d);
            float c = 99;
            for (int i = 0; i < kW * kH; ++i) if (food_[i / kW][i % kW] && d[i] >= 0) c = (std::min)(c, float(d[i]));
            for (const Actor& f : fish_) if (!f.mode) { const int e = d[f.y * kW + f.x]; if (e < 5) c += (fear_ > 1 ? -9.f : 30.f) / float(e + 1); }
            if (k == back(me_.d)) c += 1.2f;
            if (c < best) { best = c; go = k; }
        }
        if (go >= 0) in.held = uint8_t(1 << go);
        return in;
    }

    // ---------------------------------------------------------------------------------------------- pictures
    void paint() {
        static const uint32_t weed[3][3] = {{rgb(12, 66, 46), rgb(26, 112, 62), rgb(92, 176, 84)}, {rgb(82, 18, 48), rgb(140, 34, 66), rgb(228, 110, 120)}, {rgb(86, 60, 14), rgb(140, 102, 26), rgb(230, 190, 84)}};
        const auto& c = weed[level_ % 3];
        for (int y = 0; y < floor_.h; ++y) {                          // water, and grains in it
            const uint32_t deep = mix(rgb(10, 26, 72), rgb(6, 12, 40), float(y) / float(floor_.h));
            floor_.rect(0, y, floor_.w, y + 1, deep);
            uint32_t n = uint32_t(y * 104729 + level_ * 31 + 7);
            for (int k = 0; k < 6; ++k) { n = noise(n + 5u); floor_.dot(int(n % 224u), y, n >> 16 & 1 ? rgb(46, 78, 128) : rgb(24, 44, 88)); }
        }
        for (int y = 0; y < kH; ++y) for (int x = 0; x < kW; ++x) {
            if (!tile_[y][x]) continue;
            const int X = kX0 + x * kT, Y = kY0 + y * kT;
            const auto kin = [&](int u, int v) { return u < 0 || v < 0 || u >= kW || v >= kH || tile_[v][u]; };
            const bool l = kin(x - 1, y), r = kin(x + 1, y), u = kin(x, y - 1), d = kin(x, y + 1);
            for (int j = 0; j < kT; ++j) for (int i = 0; i < kT; ++i) {
                const int a = l ? 9 : i, b = r ? 9 : kT - 1 - i, e = u ? 9 : j, f = d ? 9 : kT - 1 - j;
                const int m = (std::min)((std::min)(a, b), (std::min)(e, f)), corner = (std::min)(a, b) + (std::min)(e, f);
                if (m < 2 || corner < 6) continue;
                const int wx = X + i, wy = Y + j;
                const float s = std::sin(float(wx) * .9f + 2.2f * std::sin(float(wy) * .16f + float(x)));
                uint32_t q = s > .55f ? c[2] : s > -.35f ? c[1] : c[0];
                if (m == 2 || corner == 6) q = mix(c[0], BLACK, .35f);
                if (s > .55f && (wy + x * 5) % 7 < 2) q = c[1];
                floor_.dot(wx, wy, q);
            }
        }
    }
    void picture(Pic& o) override {
        using namespace kelp;
        o.px = floor_.px;
        const bool blink = pearls_ <= 0 && std::fmod(clock_, .3f) < .15f;
        if (blink) for (uint32_t& p : o.px) p = mix(p, CYAN, .25f);
        const auto at = [&](const Actor& a, float& x, float& y) { x = float(kX0) + (px(a) + .5f) * kT; y = float(kY0) + (py(a) + .5f) * kT; };
        for (int y = 0; y < kH; ++y) for (int x = 0; x < kW; ++x) {
            const int X = kX0 + x * kT + kT / 2, Y = kY0 + y * kT + kT / 2;
            if (food_[y][x] == 1) { o.rect(X - 1, Y - 1, X + 2, Y + 2, rgb(196, 200, 226)); o.dot(X - 1, Y - 1, WHITE); o.dot(X + 1, Y + 1, rgb(120, 124, 170)); }
            if (food_[y][x] == 2) { const float r = 4 + 1.3f * std::sin(clock_ * 6); o.disc(float(X) + .5f, float(Y) + .5f, r + 1.4f, rgb(120, 84, 30)); o.disc(float(X) + .5f, float(Y) + .5f, r, YELLOW); o.disc(float(X) + .5f, float(Y) + .5f, r * .5f, WHITE); }
        }
        if (chest_ > 0) put(o, chest, float(kX0 + chest_x_ * kT + kT / 2 + 1), float(kY0 + chest_y_ * kT + kT / 2 + 1) + std::sin(clock_ * 6));
        if (push_) for (int i = 0; i < 46; ++i) {                     // the water runs
            const float y = float(kY0 + (i * 53) % (kH * kT)), x = std::fmod(float(i * 97) + clock_ * float(push_) * (90 + float(i % 5) * 14) + 2240 * 50, 224.f);
            for (int k = 0; k < 5; ++k) o.dot(int(x) + k, int(y), mix(rgb(20, 40, 100), CYAN, .55f));
        }
        const bool step = std::fmod(clock_, .3f) < .15f;
        float x, y;
        for (const Actor& f : fish_) {
            at(f, x, y);
            if (f.mode) { o.disc(x, y, 5, rgb(120, 200, 240)); o.disc(x, y, 4, rgb(12, 28, 76)); o.rect(int(x) - 3, int(y) - 1, int(x) - 1, int(y) + 1, WHITE); o.rect(int(x) + 1, int(y) - 1, int(x) + 3, int(y) + 1, WHITE); continue; }
            if (fear_ > 0) { put(o, scared0, x, y + (step ? 1.f : 0.f), false, fear_ < 1.6f && std::fmod(clock_, .36f) < .16f ? RED : 0); continue; }
            static const Art* const art[4][2] = {{&eel0, &eel1}, {&crab0, &crab1}, {&jelly0, &jelly1}, {&pike0, &pike1}};
            put(o, *art[f.home][step], x, y, f.home == 3 ? f.d == 3 : f.home == 0 && f.d == 2);
        }
        at(me_, x, y);
        if (dead_ > 0) {
            const float t = 1.7f - dead_;
            for (int i = 0; i < 9; ++i) { const float a = float(i) * .7f; o.disc(x + std::cos(a) * t * 16, y - t * 22 + std::sin(a) * t * 9, 2.5f - t, CYAN); }
            if (t < .8f) put(o, diver0, x, y - t * 12, int(t * 12) & 1);
        } else if (lives_ > 0) {
            put(o, me_.d >= 0 && step ? diver1 : diver0, x, y, me_.d == 2);
            const float t = std::fmod(clock_, 1.1f);
            o.dot(int(x) + 3, int(y - 7 - t * 9), CYAN); o.dot(int(x) + 5, int(y - 5 - t * 7), CYAN);
        }
        char s[40];
        o.rect(0, 0, w, 22, BLACK);
        sprintf_s(s, "%06d", score_);
        text(o, 4, 2, "1UP", RED); text(o, 4, 12, s, WHITE);
        sprintf_s(s, "%06d", top());
        text(o, 94, 2, "HIGH", RED); text(o, 88, 12, s, WHITE);
        sprintf_s(s, "DIVE %d", level_ + 1);
        text(o, 220 - wide(s), 2, s, CYAN);
        o.rect(0, 272, w, 288, BLACK);
        for (int i = 0; i < (std::min)(5, lives_ - 1); ++i) put(o, diver0, 10.f + float(i) * 15, 280);
        if (push_ || tide_ < 1.6f) { const bool on = push_ || std::fmod(clock_, .3f) < .18f; if (on) text(o, 134, 277, push_ < 0 ? "-- TIDE OUT" : push_ > 0 ? "TIDE IN --" : "TIDE TURNS", push_ ? CYAN : YELLOW); }
        if (note_ > 0 && line_[0]) middle(o, 150, line_, YELLOW, 1, BLACK);
    }
    void cover(Pic& o) override {
        for (int y = 0; y < h; ++y) o.rect(0, y, w, y + 1, mix(rgb(16, 80, 130), rgb(4, 8, 34), float(y) / float(h)));
        for (int i = 0; i < 15; ++i) {                                // weed that sways
            const float x0 = float(i) * 16 + 4, tall = 120 + 50 * std::sin(float(i) * 2.3f);
            const uint32_t c = mix(rgb(16, 74, 52), rgb(84, 170, 84), .5f + .5f * std::sin(float(i) * 1.7f));
            for (float y = 0; y < tall; y += 1) {
                const float x = x0 + std::sin(y * .045f + clock_ * 1.4f + float(i)) * y * .11f, r = 2.4f + 1.6f * std::sin(y * .33f);
                o.rect(int(x - r), h - int(y), int(x + r) + 1, h - int(y) + 1, mix(c, rgb(6, 20, 40), .5f * (1 - y / tall)));
            }
        }
        title(o, 52, "KELP", 7, rgb(190, 255, 130), rgb(20, 120, 60), rgb(4, 30, 26));
        title(o, 112, "MAZE", 7, YELLOW, ORANGE, rgb(80, 30, 8));
        using namespace kelp;
        const bool step = std::fmod(clock_, .3f) < .15f;
        const float x = std::fmod(clock_ * 46, 330.f) - 40;
        put(o, step ? diver1 : diver0, x + 30, 188);
        put(o, step ? eel1 : eel0, x, 189); put(o, step ? crab1 : crab0, x - 18, 189); put(o, step ? jelly1 : jelly0, x - 36, 187); put(o, step ? pike1 : pike0, x - 54, 188, true);
        for (int i = int(x + 44) / 12 + 1; i < 19; ++i) if (i > 0) o.disc(float(i) * 12, 189, 1.8f, WHITE);
    }
};
} }
