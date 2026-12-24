// The penny falls: two shelves of coppers, the upper one goes to and fro under a fixed board. Discs that may not lie in
// one another, nothing with speed of its own, so it cannot blow up. Metres: x across, z towards the player, 0 the edge
// over the tray; the board stands at kBack.
#pragma once
#include "city_rooms_c_kit.h"

namespace trmod { namespace cabinet {
class Penny {
public:
    static constexpr float kR = .0155f, kThick = .0024f, kHalf = .225f, kBack = -.300f, kIn = -.190f, kOut = -.130f, kUp = .062f, kPeriod = 3.4f, kToken = .0200f;
    static constexpr int kMost = 150;
    enum Where : uint8_t { Drop, Shelf, Bed, Tray, House };
    struct Coin { float x, z, y, t, px, pz; uint8_t where, lay, kind; uint8_t face; };       // kind 1: a token, not a coin
    std::vector<Coin> coin;
    float slot = 0;                                                   // where the next one goes in, -1..1
    float shelf = kIn;                                                // the upper shelf's front edge
    int purse = 0, won = 0, lost = 0, tokens = 0;
    std::vector<const char*> heard;

    explicit Penny(uint32_t seed = 5) { dice_.s = seed | 1; fill(); }
    static float radius(const Coin& c) { return c.kind ? kToken : kR; }
    void fill() {
        coin.clear();
        t_ = 0; purse = won = lost = tokens = 0;
        for (int i = 0; i < 46; ++i) add(Bed, dice_.in(-kHalf + kR, kHalf - kR), dice_.in(-.125f, -.016f), 0);
        for (int i = 0; i < 34; ++i) add(Shelf, dice_.in(-kHalf + kR, kHalf - kR), dice_.in(kBack + kR, kIn - .02f), 0);
        add(Bed, .07f, -.046f, 1);
        add(Shelf, -.10f, -.235f, 1);
        for (int i = 0; i < 900; ++i) step(1 / 30.f);                 // what lies badly falls before anybody comes
        won = lost = tokens = 0;
        heard.clear();
    }
    bool drop() {
        if (purse <= 0 || coin.size() >= size_t(kMost)) return false;
        --purse;
        Coin c = {};
        c.x = slot * (kHalf - kR * 1.4f); c.z = kBack + kR + .006f; c.y = .34f; c.where = Drop; c.face = uint8_t(dice_.of(8));
        c.px = c.x; c.pz = c.z;
        coin.push_back(c);
        heard.push_back("penny_slot");
        return true;
    }
    bool rests() const { for (const Coin& c : coin) if (c.where == Drop || c.where == Tray) return false; return true; }
    float phase() const { return t_ / kPeriod - std::floor(t_ / kPeriod); }

    void step(float dt) {
        heard.clear();
        dt = (std::min)(.05f, (std::max)(0.f, dt));
        rest_ += dt;
        for (int k = 0; k < 3 && rest_ >= 1 / 60.f - 1e-4f; ++k) { rest_ -= 1 / 60.f; move(1 / 60.f); }
    }
    // For the test.
    bool sound() const {
        bool ok = coin.size() <= size_t(kMost) + 4 && purse >= 0;
        for (const Coin& c : coin) ok = ok && std::isfinite(c.x) && std::isfinite(c.z) && std::isfinite(c.y) && std::fabs(c.x) <= kHalf + .02f && c.z > kBack - .01f && c.z < .12f && c.y > -.7f && c.y < .5f && c.lay < 4;
        return ok;
    }
    float worst() const {                                             // how far two of one layer lie in each other
        float w = 0;
        for (size_t i = 0; i < coin.size(); ++i) for (size_t j = 0; j < i; ++j)
            if (coin[i].where == coin[j].where && (coin[i].where == Shelf || coin[i].where == Bed) && coin[i].lay == coin[j].lay)
                w = (std::max)(w, radius(coin[i]) + radius(coin[j]) - std::hypot(coin[i].x - coin[j].x, coin[i].z - coin[j].z));
        return w;
    }

private:
    Dice dice_;
    float t_ = 0, rest_ = 0;
    void add(Where w, float x, float z, int kind) {
        Coin c = {};
        c.x = c.px = x; c.z = c.pz = z; c.where = uint8_t(w); c.kind = uint8_t(kind); c.face = uint8_t(dice_.of(8)); c.lay = 0;
        coin.push_back(c);
    }
    void land(Coin& c, Where w) {                                     // on top of whatever lies there
        c.where = uint8_t(w); c.t = 0; c.lay = 0;
        for (const Coin& o : coin)
            if (&o != &c && o.where == c.where && std::hypot(o.x - c.x, o.z - c.z) < (radius(o) + radius(c)) * .82f) c.lay = uint8_t((std::max)(int(c.lay), (std::min)(3, o.lay + 1)));
        heard.push_back("penny_land");
    }
    void move(float dt) {
        t_ += dt;
        const float was = shelf;
        shelf = kIn + (kOut - kIn) * (.5f - .5f * std::cos(6.2831853f * t_ / kPeriod));
        const float ds = shelf - was;
        for (Coin& c : coin) {
            c.px = c.x; c.pz = c.z;
            if (c.where == Shelf) c.z += ds;                          // it rides
        }
        // Those on top go with the ones below them, or slip off to where nobody holds them.
        for (Coin& c : coin) {
            if (!c.lay || (c.where != Shelf && c.where != Bed)) continue;
            float n = 0, sx = 0, sz = 0;
            for (const Coin& o : coin) {
                if (&o == &c || o.where != c.where || o.lay != c.lay - 1) continue;
                const float dx = o.x - c.x, dz = o.z - c.z, d = std::hypot(dx, dz), r = radius(o) + radius(c);
                if (d < r * .97f) { const float q = 1 - d / r; n += q; sx += dx * q; sz += dz * q; }
            }
            if (n < .06f) { if (dice_.unit() < .3f) --c.lay; continue; }       // nothing under it
            sx /= n; sz /= n;
            const float lean = std::hypot(sx, sz);
            if (lean > kR * .30f) { const float go = (std::min)(.09f, .02f + lean * 4) * dt; c.x -= sx / lean * go; c.z -= sz / lean * go; }
        }
        for (int round = 0; round < 7; ++round) {
            for (size_t i = 0; i < coin.size(); ++i) {
                Coin& a = coin[i];
                if (a.where != Shelf && a.where != Bed) continue;
                for (size_t j = 0; j < i; ++j) {
                    Coin& b = coin[j];
                    if (b.where != a.where || b.lay != a.lay) continue;
                    float dx = a.x - b.x, dz = a.z - b.z;
                    const float r = radius(a) + radius(b);
                    if (std::fabs(dx) >= r || std::fabs(dz) >= r) continue;
                    float d = std::hypot(dx, dz);
                    if (d >= r) continue;
                    if (d < 1e-5f) { dx = 1e-4f * float(int(i % 3) - 1); dz = 1e-4f; d = std::hypot(dx, dz); }
                    const float k = (std::min)(.0011f, (r - d) * .5f) / d;
                    a.x += dx * k; a.z += dz * k; b.x -= dx * k; b.z -= dz * k;
                }
            }
            for (Coin& c : coin) {
                if (c.where != Shelf && c.where != Bed) continue;
                const float r = radius(c);
                c.x = (std::min)(kHalf - r, (std::max)(r - kHalf, c.x));
                c.z = (std::max)((c.where == Shelf ? kBack : shelf) + r, c.z);       // the board above, the shelf's own front below
            }
        }
        for (Coin& c : coin) {
            switch (c.where) {
                case Drop: {                                          // down behind the glass, from peg to peg
                    c.t += dt;
                    const float y = .34f - .62f * c.t - .8f * c.t * c.t;
                    if (int(c.t * 16) != int((c.t - dt) * 16)) c.x += dice_.in(-.011f, .011f);
                    c.x = (std::min)(kHalf - kR, (std::max)(kR - kHalf, c.x));
                    c.y = y;
                    if (y <= kUp + kThick) land(c, Shelf);
                    break;
                }
                case Shelf:
                    c.y = kUp + kThick * float(c.lay);
                    if (c.z > shelf) { c.where = Bed; c.t = .12f; c.lay = 0; const float x = c.x, z = c.z + kR * .5f; c.x = x; c.z = z; land(c, Bed); c.t = .16f; }
                    break;
                case Bed: {
                    c.t = (std::max)(0.f, c.t - dt);                  // still on its way down
                    const float k = c.t / .16f;
                    c.y = kThick * float(c.lay) + kUp * k * (2 - k);
                    if (c.z > 0) {
                        const bool side = std::fabs(c.x) > kHalf - kR * 1.55f;       // the gap at the side belongs to the house
                        c.where = side ? House : Tray; c.t = 0;
                    }
                    break;
                }
                case Tray: case House:
                    c.t += dt;
                    c.z += .10f * dt;
                    c.y = -4.9f * c.t * c.t;
                    break;
            }
        }
        for (size_t i = 0; i < coin.size();) {
            Coin& c = coin[i];
            if ((c.where == Tray || c.where == House) && c.t > .26f) {
                if (c.where == Tray) {
                    if (c.kind) ++tokens; else { ++won; ++purse; }
                    heard.push_back("penny_win");
                } else ++lost;
                const bool token = c.kind != 0;
                coin[i] = coin.back();
                coin.pop_back();
                if (token) { add(Shelf, dice_.in(-.15f, .15f), kBack + kToken + .002f, 1); coin.back().lay = 0; }             // the next one is put in at the back
                continue;
            }
            ++i;
        }
    }
};
} }
