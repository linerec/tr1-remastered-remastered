// One key, one thing. Everything that could happen when she presses the action key says so once a tick, with how squarely she
// faces it and how far it is; one of them has the key, and only that one shows a prompt and answers the press. Nobody
// else looks at the key meanwhile. The rule, the same in the street, in a house, beside a car and before Winston:
//   1. what she is already in or on (a saddle, a seat, a box, an open panel, a scene) goes before everything she could begin;
//   2. a place the story has marked for her, and she stands in it;
//   3. what she faces most squarely, in fans of eleven degrees; within a fan a person before a thing, then the nearer;
//   4. whoever has the key keeps it a little beyond its own, so that it does not flicker.
// What is held here was said a tick ago: the prompt she saw is what the press does. Game thread only. No game in it:
// test/action_key_test.cpp.
#pragma once
#include <cmath>
#include <cstdint>

namespace trmod { namespace actkey {
enum Who { Nobody, Story, Person, Thing, Machine, Vehicle };        // quests; citizens; a room's; telephones and the year's things
enum Rank { Within, Marked, Facing };                               // 1, 2 and 3 above
struct Claim {
    Who who = Nobody;
    int id = 0;                             // which of them, for the one that says it
    Rank rank = Facing;
    bool face = false;                      // somebody's face, not a thing
    float off = 9, metres = 9;              // from straight ahead of her, radians; and how far
    uint32_t of = ~0u;                      // a citizen: the one who hands it to her. If she can speak to him, that goes before
};
constexpr float kFan = .2f, kKeeps = .12f, kKeepsNear = .25f;
inline bool same(const Claim& a, const Claim& b) { return a.who != Nobody && a.who == b.who && a.id == b.id; }
inline int fan(const Claim& a, bool held) { return int(std::fmax(0.f, a.off - (held ? kKeeps : 0.f)) / kFan); }
inline bool before(const Claim& a, const Claim& b, const Claim& held) {
    if (a.rank != b.rank) return a.rank < b.rank;
    const bool ha = same(a, held), hb = same(b, held);
    const int fa = fan(a, ha), fb = fan(b, hb);
    if (fa != fb) return fa < fb;
    if (a.face != b.face) return a.face;
    const float ma = a.metres - (ha ? kKeepsNear : 0.f), mb = b.metres - (hb ? kKeepsNear : 0.f);
    if (ma != mb) return ma < mb;
    return a.who != b.who ? a.who < b.who : a.id < b.id;
}

struct Board {
    static constexpr int kMost = 64;    // a market street in the rush has forty
    Claim said[kMost], holder;
    int n = 0, most = 0;
    uint32_t turns = 0;
    void claim(const Claim& c) {
        if (c.who == Nobody || !(c.off < 7.f) || n >= kMost) return;
        said[n++] = c;
    }
    // Once a tick, before anybody asks. What was said since the last time is judged and forgotten.
    void turn() {
        const Claim was = holder;
        holder = Claim();
        ++turns;
        for (int i = 0; i < n; ++i) {
            const Claim& c = said[i];
            bool his = false;               // his own wares, when he himself can be spoken to
            for (int k = 0; k < n && c.who == Thing && c.of != ~0u; ++k) his |= said[k].who == Person && said[k].of == c.of && said[k].rank <= c.rank;
            if (!his && (holder.who == Nobody || before(c, holder, was))) holder = c;
        }
        most = n;
        n = 0;
    }
    bool mine(Who w) const { return holder.who == w; }
    bool mine(Who w, int id) const { return holder.who == w && holder.id == id; }
};
inline Board& board() { static Board b; return b; }
inline void turn() { board().turn(); }
inline void claim(Who who, int id, float off, float metres, Rank rank = Facing, bool face = false, uint32_t of = ~0u) {
    Claim c;
    c.who = who; c.id = id; c.off = off; c.metres = metres; c.rank = rank; c.face = face; c.of = of;
    board().claim(c);
}
inline void within(Who who, int id = 0) { claim(who, id, 0, 0, Within); }      // she is in it, or on it
inline bool mine(Who who) { return board().mine(who); }
inline bool mine(Who who, int id) { return board().mine(who, id); }
inline const Claim& holder() { return board().holder; }
// From her facing (radians, 0 along z, turning to x) to a point dx dz from her.
inline float off_by(float yaw, float dx, float dz) {
    return std::hypot(dx, dz) < 20.f ? 0.f : std::fabs(std::remainder(std::atan2(dx, dz) - yaw, 6.2831853f));
}
} }
