// What the machines in the Lucky Tide are made of: a picture to draw into, letters, small pictures out of letters, a table
// of the best, and the life of a cabinet between two coins. No game, no graphics card (test/rooms_games_test.cpp).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace trmod { namespace cabinet {
constexpr uint32_t rgb(int r, int g, int b) { return 0xFF000000u | uint32_t(b) << 16 | uint32_t(g) << 8 | uint32_t(r); }
constexpr uint32_t BLACK = rgb(0, 0, 0), WHITE = rgb(252, 252, 248), RED = rgb(232, 40, 44), YELLOW = rgb(252, 214, 60), CYAN = rgb(84, 220, 240), GREY = rgb(140, 148, 160),
                   ORANGE = rgb(248, 140, 40), GREEN = rgb(96, 214, 96), PINK = rgb(250, 120, 170), NAVY = rgb(14, 22, 56);

struct Dice {
    uint32_t s = 1;
    float unit() { s = s * 1664525u + 1013904223u; return float(s >> 8) / 16777216.f; }
    float in(float a, float b) { return a + (b - a) * unit(); }
    int of(int n) { return (std::min)(n - 1, int(unit() * float(n))); }
};
inline uint32_t mix(uint32_t a, uint32_t b, float t) {
    const auto c = [&](int k) { const float x = float(a >> k & 255), y = float(b >> k & 255); return uint32_t(x + (y - x) * t) << k; };
    return 0xFF000000u | c(0) | c(8) | c(16);
}
// The colours of small pictures.
inline uint32_t ink(char c) {
    switch (c) {
        case 'k': return rgb(12, 12, 18); case 'w': return WHITE; case 'l': return rgb(204, 210, 216); case 'g': return GREY; case 'd': return rgb(78, 84, 98);
        case 'r': return RED; case 'R': return rgb(136, 18, 34); case 'o': return ORANGE; case 'y': return YELLOW; case 'Y': return rgb(190, 130, 24);
        case 'b': return rgb(60, 120, 232); case 'B': return rgb(26, 46, 128); case 'c': return CYAN; case 'C': return rgb(24, 122, 150);
        case 'v': return rgb(168, 84, 214); case 'V': return rgb(88, 34, 128); case 'p': return PINK; case 'n': return rgb(150, 92, 48); case 'N': return rgb(84, 48, 28);
        case 'G': return GREEN; case 'H': return rgb(24, 104, 58); case 's': return rgb(240, 186, 140); case 't': return rgb(216, 184, 130);
        default: return 0;
    }
}

struct Pic {
    int w, h;
    std::vector<uint32_t> px;
    Pic(int w_, int h_) : w(w_), h(h_), px(size_t(w_) * size_t(h_), BLACK) {}
    void dot(int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < w && y < h) px[size_t(y) * size_t(w) + size_t(x)] = c; }
    uint32_t at(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h ? px[size_t(y) * size_t(w) + size_t(x)] : BLACK; }
    void rect(int x0, int y0, int x1, int y1, uint32_t c) {         // the last ones are not in it
        x0 = (std::max)(0, x0); y0 = (std::max)(0, y0); x1 = (std::min)(w, x1); y1 = (std::min)(h, y1);
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) px[size_t(y) * size_t(w) + size_t(x)] = c;
    }
    void clear(uint32_t c) { std::fill(px.begin(), px.end(), c); }
    void ring(int x0, int y0, int x1, int y1, uint32_t c) { rect(x0, y0, x1, y0 + 1, c); rect(x0, y1 - 1, x1, y1, c); rect(x0, y0, x0 + 1, y1, c); rect(x1 - 1, y0, x1, y1, c); }
    void disc(float cx, float cy, float r, uint32_t c) {
        if (!(r > 0) || r > 400) return;
        for (int y = int(cy - r); y <= int(cy + r); ++y) {
            const float d = r * r - (float(y) + .5f - cy) * (float(y) + .5f - cy);
            if (d > 0) { const float q = std::sqrt(d); rect(int(cx - q + .5f), y, int(cx + q + .5f), y + 1, c); }
        }
    }
    void line(float x0, float y0, float x1, float y1, uint32_t c) {
        const int n = (std::min)(600, int((std::max)(std::fabs(x1 - x0), std::fabs(y1 - y0))) + 1);
        for (int i = 0; i <= n; ++i) dot(int(x0 + (x1 - x0) * float(i) / float(n)), int(y0 + (y1 - y0) * float(i) / float(n)), c);
    }
    void dim(float k) { for (uint32_t& p : px) p = 0xFF000000u | uint32_t(float(p & 255) * k) | uint32_t(float(p >> 8 & 255) * k) << 8 | uint32_t(float(p >> 16 & 255) * k) << 16; }
};

// A small picture: rows of letters (ink), the middle at x y.
struct Art { int w, h; const char* p; };
inline void put(Pic& o, const Art& a, float x, float y, bool flip = false, uint32_t all = 0, bool head_down = false) {
    const int x0 = int(std::floor(x - float(a.w) * .5f + .5f)), y0 = int(std::floor(y - float(a.h) * .5f + .5f));
    for (int j = 0; j < a.h; ++j) for (int i = 0; i < a.w; ++i) {
        const char c = a.p[(head_down ? a.h - 1 - j : j) * a.w + (flip ? a.w - 1 - i : i)];
        if (c != '.') o.dot(x0 + i, y0 + j, all ? all : ink(c));
    }
}
// The same in any size, standing on x y; nothing below the line cut.
inline void stand(Pic& o, const Art& a, float x, float y, float k, int cut, bool flip = false, float fog = 0, uint32_t mist = 0) {
    const float w = float(a.w) * k, h = float(a.h) * k;
    if (w < 1 || h < 1 || w > 900) return;
    const int x0 = int(x - w * .5f), y0 = int(y - h), x1 = int(x + w * .5f), y1 = (std::min)(int(y), cut);
    for (int j = (std::max)(0, y0); j < (std::min)(o.h, y1); ++j) {
        const int v = (std::min)(a.h - 1, int(float(j - y0) / k));
        for (int i = (std::max)(0, x0); i < (std::min)(o.w, x1); ++i) {
            const int u = (std::min)(a.w - 1, int(float(i - x0) / k));
            const char c = a.p[v * a.w + (flip ? a.w - 1 - u : u)];
            if (c != '.') o.px[size_t(j) * size_t(o.w) + size_t(i)] = fog > 0 ? mix(ink(c), mist, fog) : ink(c);
        }
    }
}

// ------------------------------------------------------------------------------------------------ letters, 5 x 7 in 6 x 8
inline const uint8_t* glyph(char c) {
    static const uint8_t f[][7] = {
        {0, 0, 0, 0, 0, 0, 0},           {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {14, 17, 16, 16, 16, 17, 14}, {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31},
        {31, 16, 16, 30, 16, 16, 16},    {14, 17, 16, 23, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17}, {14, 4, 4, 4, 4, 4, 14},      {1, 1, 1, 1, 17, 17, 14},     {17, 18, 20, 24, 20, 18, 17},
        {16, 16, 16, 16, 16, 16, 31},    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17}, {14, 17, 17, 17, 17, 17, 14}, {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13},
        {30, 17, 17, 30, 20, 18, 17},    {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},       {17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 17, 10, 4},  {17, 17, 17, 21, 21, 27, 17},
        {17, 17, 10, 4, 10, 17, 17},     {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31},     {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14},      {14, 17, 1, 6, 8, 16, 31},
        {30, 1, 1, 14, 1, 1, 30},        {2, 6, 10, 18, 31, 2, 2},     {31, 16, 30, 1, 1, 17, 14},   {6, 8, 16, 30, 17, 17, 14},   {31, 1, 2, 4, 8, 8, 8},       {14, 17, 17, 14, 17, 17, 14},
        {14, 17, 17, 15, 1, 2, 12},      {0, 0, 0, 0, 0, 12, 12},      {4, 4, 4, 4, 4, 0, 4},        {14, 17, 1, 6, 4, 0, 4},      {0, 0, 0, 14, 0, 0, 0},       {0, 12, 12, 0, 12, 12, 0},
        {4, 4, 8, 0, 0, 0, 0},           {1, 2, 2, 4, 8, 8, 16},       {14, 16, 16, 28, 16, 16, 31}, {0, 4, 4, 31, 4, 4, 0},       {0, 10, 4, 31, 4, 10, 0},     {0, 0, 0, 0, 4, 4, 8}};
    if (c >= 'a' && c <= 'z') c = char(c - 32);
    if (c >= 'A' && c <= 'Z') return f[1 + c - 'A'];
    if (c >= '0' && c <= '9') return f[27 + c - '0'];
    static const char other[] = ".!?-:'/$+*,";                       // $ is a pound sign here
    for (int i = 0; other[i]; ++i) if (other[i] == c) return f[37 + i];
    return f[0];
}
inline int wide(const char* s, int k = 1) { return int(strlen(s)) * 6 * k - k; }
inline void text(Pic& o, int x, int y, const char* s, uint32_t c, int k = 1, uint32_t shade = 0) {
    for (; *s; ++s, x += 6 * k) {
        const uint8_t* const g = glyph(*s);
        for (int j = 0; j < 7; ++j) for (int i = 0; i < 5; ++i) if (g[j] >> (4 - i) & 1) {
            if (shade) o.rect(x + i * k + k, y + j * k + k, x + i * k + 2 * k, y + j * k + 2 * k, shade);
            o.rect(x + i * k, y + j * k, x + i * k + k, y + j * k + k, c);
        }
    }
}
inline void middle(Pic& o, int y, const char* s, uint32_t c, int k = 1, uint32_t shade = 0) { text(o, (o.w - wide(s, k)) / 2, y, s, c, k, shade); }
// Letters that go from one colour to another downwards, with a rim: a title.
inline void title(Pic& o, int y, const char* s, int k, uint32_t top, uint32_t foot, uint32_t rim) {
    const int x = (o.w - wide(s, k)) / 2;
    for (int dx = -2; dx <= 2; ++dx) for (int dy = -1; dy <= 3; ++dy) if (dx * dx + dy * dy > 1) text(o, x + dx, y + dy, s, rim, k);
    int at = x;
    for (const char* q = s; *q; ++q, at += 6 * k) {
        const uint8_t* const g = glyph(*q);
        for (int j = 0; j < 7 * k; ++j) for (int i = 0; i < 5 * k; ++i) if (g[j / k] >> (4 - i / k) & 1) {
            const float t = float(j) / float(7 * k);
            o.dot(at + i, y + j, t > .44f && t < .52f ? WHITE : mix(top, foot, t));
        }
    }
}

// ------------------------------------------------------------------------------------------------ the best eight
struct Best {
    struct Row { char name[4]; int score; } row[8];
    int place(int score) const { for (int i = 0; i < 8; ++i) if (score > row[i].score) return i; return -1; }
    int add(const char* name, int score) {
        const int k = place(score);
        if (k < 0) return -1;
        for (int i = 7; i > k; --i) row[i] = row[i - 1];
        for (int i = 0; i < 3; ++i) row[k].name[i] = name[i];
        row[k].name[3] = 0;
        row[k].score = score;
        return k;
    }
};

enum Key : uint8_t { Up = 1, Down = 2, Left = 4, Right = 8, Fire = 16 };
struct In {
    uint8_t held = 0, fresh = 0;
    bool on(Key k) const { return (held & k) != 0; }
    bool hit(Key k) const { return (fresh & k) != 0; }
};

// ------------------------------------------------------------------------------------------------ between two coins
class Cabinet {
public:
    enum State : uint8_t { Attract, Ready, Playing, Over, Name, Thanks };
    const int w, h;
    std::vector<const char*> heard;                                   // sounds since the last step
    Cabinet(int w_, int h_, Best& best) : w(w_), h(h_), best_(best) {}
    virtual ~Cabinet() = default;
    bool playing() const { return state_ != Attract; }
    State state() const { return state_; }
    int score() const { return score_; }
    void coin(uint32_t seed) {
        dice_.s = seed | 1u;
        demo_ = false;
        score_ = 0;
        next_life_ = life_at();
        lives_ = 3;
        fresh_game();
        go(Ready);
        say("cab_start");
    }
    void walk_away() { demo_ = true; go(Attract); }
    // False when the game is over and everything is written down.
    bool step(In in, float dt) {
        heard.clear();
        dt = (std::min)(.1f, (std::max)(0.f, dt));
        t_ += dt;
        clock_ += dt;
        bool more = true;
        switch (state_) {
            case Attract: {
                const float at = std::fmod(clock_, 27.f);
                const int page = at < 6 ? 0 : at < 21 ? 1 : 2;
                if (page == 1) {
                    if (page_ != 1) { demo_ = true; score_ = 0; lives_ = 1; next_life_ = 1 << 30; dice_.s = uint32_t(clock_ * 1000) | 1u; fresh_game(); }
                    if (lives_ > 0) run(In(), dt);
                }
                page_ = page;
                heard.clear();                                        // it is quiet until it has been paid
                return true;
            }
            case Ready:
                if (t_ > 1.5f) go(Playing);
                break;
            case Playing:
                run(in, dt);
                if (score_ >= next_life_) { next_life_ += life_step(); lives_ = (std::min)(lives_ + 1, 6); say("cab_life"); }
                if (lives_ <= 0) { go(Over); say("cab_over"); }
                break;
            case Over:
                if (t_ > 2.4f) {
                    if (best_.place(score_) >= 0) { go(Name); letter_ = 0; memcpy(name_, "AAA", 4); }
                    else go(Thanks);
                }
                break;
            case Name: {
                const int step = (in.hit(Up) || in.hit(Right) ? 1 : 0) - (in.hit(Down) || in.hit(Left) ? 1 : 0);
                if (step) { name_[letter_] = char('A' + (name_[letter_] - 'A' + 26 + step) % 26); say("cab_letter"); }
                const bool late = t_ > 40;
                if (in.hit(Fire) || late) {
                    say("cab_pearl");
                    if (++letter_ > 2 || late) { row_ = best_.add(name_, score_); go(Thanks); say("cab_power"); }
                    else name_[letter_] = name_[letter_ - 1];
                }
                break;
            }
            case Thanks:
                if (t_ > 3.4f || (t_ > .8f && in.hit(Fire))) { more = false; demo_ = true; clock_ = 0; page_ = 0; go(Attract); }
                break;
        }
        return more;
    }
    void draw(Pic& o) {
        switch (state_) {
            case Attract:
                if (page_ == 0) { cover(o); if (std::fmod(clock_, 1.f) < .62f) middle(o, o.h - 26, "INSERT 20P", WHITE); middle(o, o.h - 12, "ONE COIN  ONE PLAY", GREY); }
                else if (page_ == 1) { picture(o); if (std::fmod(clock_, 1.2f) < .7f) middle(o, o.h / 2 - 4, "INSERT 20P", WHITE, 1, BLACK); }
                else table(o);
                break;
            case Ready:
                picture(o);
                middle(o, o.h / 2 - 16, "GET READY", YELLOW, 2, BLACK);
                break;
            case Playing: picture(o); break;
            case Over:
                picture(o);
                middle(o, o.h / 2 - 16, "GAME OVER", RED, 2, BLACK);
                break;
            case Name: names(o); break;
            case Thanks: table(o); break;
        }
    }

protected:
    Best& best_;
    Dice dice_;
    State state_ = Attract;
    bool demo_ = true;
    int score_ = 0, lives_ = 3, next_life_ = 10000;
    float t_ = 0, clock_ = 0;
    void say(const char* s) { if (heard.size() < 5) heard.push_back(s); }
    int top() const { return (std::max)(best_.row[0].score, demo_ ? 0 : score_); }

    virtual void fresh_game() = 0;                                    // a new game from its beginning
    virtual void play(const In& in, float dt) = 0;                    // sixty times a second
    virtual In think() = 0;                                           // what the machine does when nobody plays
    virtual void picture(Pic& o) = 0;
    virtual void cover(Pic& o) = 0;
    virtual int life_at() const { return 10000; }
    virtual int life_step() const { return 30000; }

private:
    int page_ = -1, letter_ = 0, row_ = -1;
    float rest_ = 0;
    char name_[4] = "AAA";
    void go(State s) { state_ = s; t_ = 0; if (s != Thanks) row_ = -1; }
    void run(In in, float dt) {
        rest_ = (std::min)(rest_ + dt, .1f);
        while (rest_ >= 1 / 60.f - 1e-4f && lives_ > 0) {
            rest_ -= 1 / 60.f;
            play(demo_ ? think() : in, 1 / 60.f);
            in.fresh = 0;
        }
    }
    void table(Pic& o) {
        o.clear(NAVY);
        for (int y = 0; y < o.h; y += 8) o.rect(0, y, o.w, y + 1, rgb(20, 32, 76));
        const int gap = o.h > 250 ? 20 : 17, y0 = o.h > 250 ? 78 : 58;
        middle(o, y0 - 36, "THE KEENEST EIGHT", YELLOW, 1, BLACK);
        middle(o, y0 - 22, "OF KINGSMERE", CYAN, 1, BLACK);
        for (int i = 0; i < 8; ++i) {
            char s[40];
            sprintf_s(s, "%d  %s  %6d", i + 1, best_.row[i].name, best_.row[i].score);
            const bool ours = i == row_;
            if (ours && std::fmod(t_, .4f) < .2f) continue;
            middle(o, y0 + i * gap, s, ours ? WHITE : mix(YELLOW, RED, float(i) / 8));
        }
    }
    void names(Pic& o) {
        table(o);
        o.dim(.35f);
        const int y = o.h / 2 - 50;
        o.rect(16, y - 14, o.w - 16, y + 100, NAVY);
        o.ring(16, y - 14, o.w - 16, y + 100, YELLOW);
        middle(o, y, "YOUR THREE LETTERS", YELLOW);
        for (int i = 0; i < 3; ++i) {
            char s[2] = {i <= letter_ ? name_[i] : '-', 0};
            const int x = o.w / 2 - 54 + i * 40;
            text(o, x, y + 26, s, i == letter_ && std::fmod(t_, .5f) < .3f ? WHITE : CYAN, 5);
            if (i == letter_) o.rect(x, y + 66, x + 25, y + 68, WHITE);
        }
        char s[32];
        sprintf_s(s, "%d POINTS", score_);
        middle(o, y + 80, s, WHITE);
    }
};
} }
