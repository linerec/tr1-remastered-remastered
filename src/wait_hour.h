// Waiting for an hour. A story somebody has begun goes on at a certain place and only at certain hours: after eleven at the
// plots, from ten in Candlewick Lane. An hour of the town is three minutes at the desk, so that alone would be half an hour of
// standing about. Here: whether her next step wants nothing but the hour, when that comes, whom she would miss by it, and who
// must not see her then. No game in it: test/wait_hour_test.cpp asks every story at every hour; wait_here.inl offers it.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

#include "quest.h"

namespace trmod { namespace quest { namespace waiting {
constexpr double kMost = 14 * 24.;                          // no further than two weeks
inline Moment later(const Moment& now, double hours) {
    const double h = now.hour + hours;
    const int days = int(std::floor(h / 24 + 1e-9));
    return {(now.day + days) % 365, now.count + days, (std::max)(0., h - days * 24.)};
}
// A condition at another time: what the clock and the calendar say then, all the rest as it is.
inline bool holds_at(const Cond& c, const World& w, const Moment& m) {
    if (c.kind == Cond::kIs) {
        const State q = state_of(c.arg);
        bool is = false;
        switch (q.what) {
        case State::Hour: is = clock_between(m.hour, q.from, q.to); break;
        case State::Night: is = clock_between(m.hour, 21, 30); break;
        case State::Dates: is = q.from <= q.to ? m.day >= q.from && m.day <= q.to : m.day >= q.from || m.day <= q.to; break;
        case State::Days: is = (q.days >> ((m.day + 2) % 7) & 1u) || ((q.days >> 7 & 1u) && rest_day(m.day)); break;      // the first of January 1997 was a Wednesday
        default: return holds({c}, w);
        }
        return is != c.neg;
    }
    return holds({c}, w);
}
inline bool holds_at(const std::vector<Cond>& when, const World& w, const Moment& m) {
    for (const Cond& c : when) if (!holds_at(c, w, m)) return false;
    return true;
}
// The cast somebody belongs to at that time: as occasions::today() gives it.
inline const Cast* cast_at(const Script& s, int level, const std::string& npc, const World& w, const Moment& m) {
    for (const Occasion& o : s.occasions) for (const Cast& c : o.cast)
        if (c.npc == npc && (o.level < 0 || o.level == level) && due(o, m, w)) return &c;
    return nullptr;
}
inline bool keeps_hours(const Script& s, const std::string& npc) {      // else he goes by his own diary, which is not in here
    for (const Occasion& o : s.occasions) for (const Cast& c : o.cast) if (c.npc == npc) return true;
    return false;
}
inline bool with_somebody(const Talk& t) { return t.on == Trigger::kTalk || t.on == Trigger::kHear; }
// Can it be played at that time, as far as the clock has a say?
inline bool open_at(const Script& s, int level, const Talk& t, const World& w, const Moment& m) {
    if ((t.level >= 0 && t.level != level) || (t.once && w.seen(t.id)) || !holds_at(t.when, w, m)) return false;
    return !with_somebody(t) || !keeps_hours(s, t.target) || cast_at(s, level, t.target, w, m);
}
// Every hour at which something begins or ends, from now on, in hours.
inline std::vector<double> turns(const Script& s, const Talk& t, const Moment& now) {
    std::vector<double> out;
    const auto add = [&](double from, double to) {
        for (int k = -1; k <= int(kMost / 24); ++k) for (double h : {from, to}) { const double in = k * 24. + h - now.hour; if (in > 0 && in < kMost) out.push_back(in); }
    };
    for (const Cond& c : t.when) if (c.kind == Cond::kIs) {
        const State q = state_of(c.arg);
        if (q.what == State::Hour) add(q.from, q.to);
        if (q.what == State::Night) add(21, 30);
        if (q.what == State::Days || q.what == State::Dates) add(0, 24);
    }
    if (with_somebody(t)) for (const Occasion& o : s.occasions) for (const Cast& c : o.cast) if (c.npc == t.target) for (const auto& h : o.hours) add(h.from, h.to);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end(), [](double a, double b) { return b - a < 1e-6; }), out.end());
    return out;
}
// In how many hours it opens (0 it is open, -1 not because of the clock), or shuts (0 it is shut, -1 never).
inline double opens(const Script& s, int level, const Talk& t, const World& w, const Moment& now) {
    if (open_at(s, level, t, w, now)) return 0;
    for (double in : turns(s, t, now)) if (open_at(s, level, t, w, later(now, in + 1e-4))) return in;
    return -1;
}
inline double shuts(const Script& s, int level, const Talk& t, const World& w, const Moment& now) {
    if (!open_at(s, level, t, w, now)) return 0;
    for (double in : turns(s, t, now)) if (!open_at(s, level, t, w, later(now, in + 1e-4))) return in;
    return -1;
}
// The talk that takes an errand on: its next step, or another with the same person that leads there. -1: none by any clock.
inline int next_talk(const Script& s, int level, const Errand& e, const World& w, const Moment& now, double& in) {
    in = -1;
    const int step = errand_step(e, w);
    if (!step || step >= int(e.steps.size()) || (e.level >= 0 && e.level != level)) return -1;
    const int main = s.talk_index(e.steps[size_t(step)]);
    if (main < 0) return -1;
    const Talk& t = s.talks[size_t(main)];
    if (t.on == Trigger::kAuto || t.on == Trigger::kCall) return -1;             // it comes to her
    in = opens(s, level, t, w, now);
    if (in >= 0) return main;
    int best = -1;
    for (size_t i = 0; i < s.talks.size(); ++i) {
        const Talk& o = s.talks[i];
        if (int(i) == main || o.on != t.on || o.target != t.target) continue;
        const double d = opens(s, level, o, w, now);
        if (d >= 0 && (best < 0 || d < in)) { best = int(i); in = d; }
    }
    return best;
}

struct Offer {
    int errand = -1, talk = -1;
    double x = 0, z = 0;                                    // where it goes on, blocks
    double hours = 0;                                       // from now
    Moment then;
    const Strain* watch = nullptr;                          // somebody there must not see her
    const Cast* seer = nullptr;
    int missed = -1;                                        // the errand of somebody who could be spoken to now and goes before that
    double gone = 0;                                        // in so many hours
    int guest = -1;                                         // the occasion of somebody who is in town now, has something to say to her and will not be back for days
    double guest_gone = 0, guest_back = 0;
    bool on() const { return talk >= 0; }
};
// Could that talk be had about there at all? Asked first: the clock is much more work.
inline bool about(const Script& s, const Talk& t, double x, double z, double near_) {
    if (!with_somebody(t)) {
        const int k = s.zone_index(t.target);
        return k >= 0 && std::hypot((s.zones[size_t(k)].x0 + s.zones[size_t(k)].x1) / 2 - x, (s.zones[size_t(k)].z0 + s.zones[size_t(k)].z1) / 2 - z) <= near_;
    }
    for (const Occasion& o : s.occasions) for (const Cast& c : o.cast) if (c.npc == t.target && c.placed && std::hypot(c.x - x, c.z - z) <= near_) return true;
    return false;
}
// Somebody who comes on certain days only and whom the journal names: the talk she wants of him, and when he is there next.
struct Coming { int talk = -1; double hours = 0; const Cast* cast = nullptr; };
inline Coming coming(const Script& s, int level, const std::string& talk, const World& w, const Moment& now) {
    Coming c;
    const int t = s.talk_index(talk);
    if (t < 0) return c;
    const double in = opens(s, level, s.talks[size_t(t)], w, now);
    if (in <= 0) return c;
    c.cast = cast_at(s, level, s.talks[size_t(t)].target, w, later(now, in + 1e-3));
    if (!c.cast || !c.cast->placed) return Coming();
    c.talk = t; c.hours = in;
    return c;
}
// What goes on where she stands, within so many blocks, if only the hour came. guests: the talks the journal wants besides the errands'.
inline Offer offer(const Script& s, int level, const World& w, const Moment& now, double x, double z, double near_, const std::vector<std::string>& guests = {}) {
    Offer best;
    for (const std::string& id : guests) {
        const int t = s.talk_index(id);
        if (t < 0 || !about(s, s.talks[size_t(t)], x, z, near_)) continue;
        const Coming c = coming(s, level, id, w, now);
        if (c.talk < 0 || std::hypot(c.cast->x - x, c.cast->z - z) > near_ || (best.on() && best.hours <= c.hours)) continue;
        best = Offer();
        best.talk = c.talk; best.x = c.cast->x; best.z = c.cast->z; best.hours = c.hours; best.then = later(now, c.hours + 1e-6);
    }
    for (size_t i = 0; i < s.errands.size(); ++i) {
        const int step = errand_step(s.errands[i], w);
        if (!step || step >= int(s.errands[i].steps.size())) continue;
        const int main = s.talk_index(s.errands[i].steps[size_t(step)]);
        if (main < 0 || !about(s, s.talks[size_t(main)], x, z, near_ + 2)) continue;
        Offer o;
        double in = -1;
        o.talk = next_talk(s, level, s.errands[i], w, now, in);
        if (o.talk < 0 || in <= 0) continue;
        o.errand = int(i);
        const Talk& t = s.talks[size_t(o.talk)];
        // The next full quarter, if it is open then too: nobody waits until 22:42.
        const double full = std::ceil((now.hour + in) * 4 - 1e-6) / 4 - now.hour;
        o.hours = open_at(s, level, t, w, later(now, full + 1e-3)) ? full : in + .02;
        o.then = later(now, o.hours + 1e-6);
        if (with_somebody(t)) {
            const Cast* c = cast_at(s, level, t.target, w, later(now, o.hours + 1e-3));
            if (!c || !c->placed) continue;
            o.x = c->x; o.z = c->z;
        } else {
            const int k = s.zone_index(t.target);
            if (k < 0) continue;
            o.x = (s.zones[size_t(k)].x0 + s.zones[size_t(k)].x1) / 2; o.z = (s.zones[size_t(k)].z0 + s.zones[size_t(k)].z1) / 2;
        }
        if (std::hypot(o.x - x, o.z - z) > near_ || (best.on() && best.hours <= o.hours)) continue;
        best = o;
    }
    if (!best.on()) return best;
    const Moment then = later(now, best.hours + 1e-3);
    for (const Strain& q : s.watches) {
        if (q.seer.empty() || (q.level >= 0 && q.level != level) || w.flag(q.over)) continue;
        bool on = true;
        for (const Cond& c : q.when) if (c.kind != Cond::kIs) on = on && holds({c}, w);     // how near she is and what time it is: that comes with the hour
        const Cast* c = on ? cast_at(s, level, q.seer, w, then) : nullptr;
        if (c && c->placed && std::hypot(c->x - best.x, c->z - best.z) < 26) { best.watch = &q; best.seer = c; break; }
    }
    for (size_t i = 0; i < s.errands.size(); ++i) {
        double in = -1;
        const int t = int(i) == best.errand ? -1 : next_talk(s, level, s.errands[i], w, now, in);
        if (t < 0 || in != 0) continue;
        const double d = shuts(s, level, s.talks[size_t(t)], w, now);
        if (d > 0 && d < best.hours && (best.missed < 0 || d < best.gone)) { best.missed = int(i); best.gone = d; }
    }
    if (w.flag("casting")) for (size_t i = 0; i < s.occasions.size(); ++i) {
        const Occasion& o = s.occasions[i];
        if ((o.level >= 0 && o.level != level) || (!o.days && o.dates.empty()) || !due(o, now, w)) continue;
        bool wants = false;
        for (const Cast& c : o.cast) for (const Talk& t : s.talks)
            wants = wants || (t.on == Trigger::kTalk && t.target == c.npc && t.id == c.npc && t.once && !w.seen(t.id) && holds_at(t.when, w, now));    // an audition bears the name of its actor
        if (!wants) continue;
        double gone = -1, back = -1;
        for (double in = .25; in < kMost && back < 0; in += .25) {
            const bool there = due(o, later(now, in), w);
            if (gone < 0 && !there) gone = in;
            if (gone >= 0 && there) back = in;
        }
        if (gone > 0 && gone < best.hours && (back < 0 || back > best.hours) && (best.guest < 0 || gone < best.guest_gone)) { best.guest = int(i); best.guest_gone = gone; best.guest_back = back; }
    }
    return best;
}
} } }
