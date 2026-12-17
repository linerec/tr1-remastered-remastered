// Home-only unarmed animation sequencing and reactions. One step per LaraControl tick.
#pragma once
#include "street_ragdoll.h"

namespace trmod { namespace spar {
enum Move { Rest = -1, Raise, Guard, Lower, Left, Right, Body, SlapLeft, SlapRight, WeaveLeft, WeaveRight, Kick, Count };
constexpr int first = 1396;
constexpr int length[] = {7, 48, 7, 15, 17, 21, 20, 20, 7, 7, 30};
constexpr int contact[] = {-1, -1, -1, 6, 7, 9, 8, 8, -1, -1, 12};
constexpr const char* names[] = {"raise", "guard", "lower", "left", "right", "body", "slap-left", "slap-right", "weave-left", "weave-right", "kick"};
inline bool slap(Move m) { return m == SlapLeft || m == SlapRight; }

enum Style { Original, Hook, Uppercut, Backfist, SideKick, RoundKick };
struct Target {
    int item = -1;
    float distance = 0, bearing = 0; // positive to the player's right
    bool inReach() const {
        return item >= 0 && distance >= 128 && distance <= 940 && std::fabs(bearing) <= 1.72f;
    }
    float score() const { return distance + 110 * std::fabs(bearing); }
    bool touches(Move move) const {
        return inReach() && std::fabs(bearing) < .38f && distance <= (move == Kick ? 415 : 376);
    }
};
inline Target relative(street::Pose from, street::Pose to, int item) {
    if (std::fabs(to.y - from.y) > 106) return {};
    auto p = street::relative(from, to.x, to.z);
    return {item, std::sqrt(p.u*p.u + p.v*p.v), std::atan2(p.u, p.v)};
}

// Score fresh presses from the actual contact tick, so the approach time never changes the rhythm.
// The second press chooses a path. The third slow hit or fifth syncopated hit is a finisher.
enum Rhythm { Open, Quick, Even };
struct Sequence {
    Move move = Rest, pending = Rest;
    Rhythm rhythm = Open;
    int tick = 0, locked = -1, pause = 0, hits = 0, beat = -1;
    bool queued = false, spoiled = false;
    bool weaving() const { return move == WeaveLeft || move == WeaveRight; }
    bool striking() const { return (move >= Left && move <= SlapRight) || move == Kick; }
    bool holds(int i) const { return locked == i && hits > 0 && (beat >= 0 || striking() || weaving()); }
    int end() const { return rhythm == Quick ? (hits == 4 ? 13 : 9) : 24; }
    Rhythm window() const {
        if (beat < 0 || beat > end()) return Open;
        if (rhythm != Quick && beat >= 17) return Even;
        if (rhythm != Even && beat >= (hits == 2 || hits == 3 ? 4 : 8) && beat <= 13) return Quick;
        return Open;
    }
    void break_chain() { beat = -1; hits = 0; rhythm = Open; }
    void start(Move m) { move = m; tick = 0; }
    void choose(Move attack, Target target) {
        locked = target.inReach() ? target.item : -1;
        queued = spoiled = false;
        if (locked >= 0 && (target.distance > 361 || std::fabs(target.bearing) > .44f)) {
            pending = attack;
            start(target.bearing < 0 ? WeaveLeft : WeaveRight);
        } else start(attack);
    }
    void confirm(bool success, bool aim) {
        if (success) pause = move == Kick ? 4 : move == Body ? 3 : 2;
        if (!success || !aim || spoiled || slap(move) || move == Kick) { break_chain(); return; }
        ++hits;
        beat = 0;
    }
    // True on the contact tick only. A frozen pose, held button or extra poll cannot repeat an event.
    bool step(bool aim, bool pressed, Target target) {
        if (!aim) { break_chain(); queued = false; }
        if (beat >= 0) {
            ++beat;
            if (beat > end() || !target.inReach() || target.item != locked) break_chain();
            else if (pressed) {
                auto timing = window();
                if (timing == Open) {
                    break_chain();
                    spoiled = true;
                    pressed = false;
                } else {
                    rhythm = timing;
                    beat = -1;
                    Move next = hits == 1 ? Right : rhythm == Even || hits == 4 ? Kick : hits == 2 ? Body : Left;
                    choose(next,target);
                    return false;
                }
            }
        } else if (pressed && (weaving() || (striking() && tick < contact[move]))) {
            spoiled = true;
            break_chain();
        }
        if (pause) { --pause; return false; }
        if (move == Rest) {
            if (aim) { start(Raise); queued = pressed; }
            else if (pressed && target.inReach()) choose(target.bearing < 0 ? SlapLeft : SlapRight, target);
            return false;
        }
        if (aim && pressed && move == Raise) {
            if (queued) spoiled = true;
            queued = true;
        }
        if (++tick >= length[move]) {
            if (move == Lower) { *this = {}; return false; }
            if (weaving()) { start(pending); return false; }
            start(Guard);
        }
        if (weaving() || striking()) return tick == contact[move];
        if (move == Lower) return false;
        if (!aim) {
            int reverse = move == Raise ? length[Raise] - 1 - tick : 0;
            start(Lower);
            tick = reverse;
        } else if (move == Guard && (queued || pressed)) {
            bool extra = queued && spoiled;
            choose(Left,target);
            spoiled = extra;
        }
        return false;
    }
};

// Walk is a fresh guard tap while aiming. Holding it cannot parry a second blow.
struct Defence {
    bool held=false;
    int active=0, recovery=0, reply=0, attacker=-1, warning=0, span=0;
    void step(bool ready,bool walk) {
        warning=span=0;
        if (active) --active;
        if (recovery) --recovery;
        if (reply && !--reply) attacker=-1;
        if (!ready) {active=reply=0;attacker=-1;}
        if (ready && walk && !held && !recovery && !reply) {
            active=6;
            recovery=21;
        }
        held=walk;
    }
    void warn(int left,int total) {
        if (left>0 && (!warning || left<warning)) {warning=left;span=total;}
    }
    bool parry(int item,bool facing) {
        if (!active || !facing) return false;
        active=0;
        reply=18;
        attacker=item;
        return true;
    }
    bool answer(int item) {
        if (!reply || attacker!=item) return false;
        reply=0;
        attacker=-1;
        return true;
    }
};

enum Mood { Calm, Watch, Angry, Rush, Flee, Return };
struct Mind {
    Mood mood = Calm;
    int life = 0, cooldown = 0, hits = 0, wind = 0, blocked = 0;
    int choice = 0, strikes = 0, gait = 0, separation = 0;
    float travel = 0, dangerX=0, dangerZ=0;
    bool fromIncident=false;
    int x = 0, z = 0;
    int16_t yaw = 0;
    bool hostile() const { return mood == Angry || mood == Rush; }
};

inline float ease(float x) {
    float t = std::fmin(1.f, std::fmax(0.f, x));
    return t*t*(3-2*t);
}

// Use the actual joint parents, even when the head and arms live on different branches.
// Apply each offset in actor space so a rotated local bind pose cannot reverse a reaction.
struct Reaction {
    Move move = Rest;
    int age = 0;
    Style style=Original;
    float fromYaw = 0;
    street::Frame base{}, idle{};
    int duration() const { return slap(move) ? 26 : move == Body ? 29 : 19; }
    void pose(const street::Rig& rig, street::Frame& out) const {
        using namespace street;
        out = base;
        blend(out, base, idle, ease(float(age) / duration()));
        const float a = ease((age + 1) / 4.f) * (1 - ease((age - 5.f) / (duration() - 5)));
        float b = ease((age + 1) / 2.f) * (1 - ease((age - 3.f) / (duration() - 3)));
        const float side = move == Left || move == SlapLeft || move == Body ? -1.f : 1.f;
        const bool low = move == Body && style!=Uppercut;
        const float yaw = side * (slap(move) ? .94f : style==Hook || style==Backfist ? .65f : low ? .09f : .36f);
        const float tilt = low ? -.52f : style==Uppercut ? .49f : slap(move) ? .12f : .26f;
        const int head = rig.joint[13];
        int spine = rig.bones[head].parent;
        while (spine > 0 && rig.bones[spine].parent > 0) spine = rig.bones[spine].parent;
        Mat world[27];
        for (int i = 0; i < rig.n; ++i) {
            Mat parent = i ? world[rig.bones[i].parent] : Mat{};
            Mat r = parent * decode(out.rot[i]);
            float pitch = 0, twist = 0, roll = 0;
            if (i == spine) {
                float gain = i ? 1.f : .25f;
                pitch = tilt * a * gain;
                twist = yaw * a * gain * .41f;
                roll = -.11f * side * a * gain;
            } else if (i == head) {
                pitch = (low ? -.22f : .24f) * b;
                twist = yaw * b;
                roll = -.19f * side * b;
            } else if (i == rig.joint[7] || i == rig.joint[10]) {
                pitch = (low ? .69f : -.31f) * a;
            } else if (i == rig.joint[8] || i == rig.joint[11]) {
                pitch = (low ? .68f : .42f) * a;
            }
            if (pitch || twist || roll) {
                auto angle = [](float x) { return uint32_t(std::lround(x * 512 / pi)) & 1023; };
                Mat dir = decode(angle(fromYaw) << 10);
                Mat change = decode((angle(pitch) << 20) | (angle(twist) << 10) | angle(roll));
                r = dir * change * dir.inv() * r;
                out.rot[i] = encode(parent.inv() * r);
            }
            world[i] = r;
        }
    }
};
} } // namespace trmod::spar
