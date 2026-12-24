// Rewind, 1997. Optional street episode. One simulation tick = 1/30 second of play.
// No pointers to walkers: their slots get reused. The overlay is never written to the town's permanent records.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace trmod { namespace outbreak {
enum State : uint8_t { Well, Bitten, Turned, Down, Immune };
enum Move : uint8_t { Drift, Rush, Spring, Claw, Grab, Reel, Fallen };
enum Stage : uint8_t { Quiet, Alert, Serum, Broadcast, Clear };
enum Tool : uint8_t { Hands, Lid, Plank, Brick, Bat, Gong, Maul, Buckler, Tools };
constexpr int fps = 30, incubation = 300 * fps, fatal = 600 * fps;
struct Case {
    int due = 0, last = -100, rest = 0, until = 0, next = 0;
    int prey = -2;
    uint8_t state = Well, move = Drift, hp = 4, hits = 0, fall = 0;
    bool adult = false, officer = false;
    float direction = 0, speed = 0, gait = 0;
    int began = 0, voice = 0, hand = 1;
    float pushX=0, pushZ=0;
    int pauseTo=0, thrustTo=0, drawnTo=0;
    bool striking() const { return move==Spring || move==Claw || move==Grab; }
    bool committed(int now) const { return striking() && now<=until+12; }
};
struct Game {
    Stage stage = Quiet;
    std::vector<Case> people;
    std::vector<int> streets;
    int nextTurn = 0, ticks = 0, deadline = 0, grip = -1, escape = 0, taps = 0, safe = 0;
    int ill = 0, roaming = 0, down = 0, saved = 0, patient = -1, pulse = 0, cursor = 0;
    bool alive = true;
    bool active() const { return stage >= Alert && stage <= Broadcast; }
    bool valid(int id) const { return id >= 0 && size_t(id) < people.size() && people[id].adult; }
    bool hostile(int id) const { return valid(id) && people[id].state == Turned; }
    bool start(int id) {
        if (stage != Quiet || !valid(id)) return false;
        stage = Alert; patient = id; people[id].state = Turned; roaming = 1;
        people[id].rest = 60;
        return true;
    }
    bool bite(int id) {
        if (!active() || !valid(id) || people[id].state != Well) return false;
        Case& c = people[id];
        c.state = Bitten; c.due = ticks + incubation; if (!ill) nextTurn = c.due;
        ++ill;
        return true;
    }
    bool save(int id) {
        if (stage != Serum || !valid(id)) return false;
        Case& c = people[id];
        if (c.state != Bitten && c.state != Turned) return false;
        if (c.state == Bitten) --ill; else --roaming;
        c.state = Immune; c.move = Reel; c.until = ticks + fps; ++saved;
        if (grip == id) release();
        return true;
    }
    void release() { grip = -1; safe = ticks + 90; taps = 0; }
    bool seize(int id) {
        if (!hostile(id) || grip >= 0 || safe > ticks || !alive) return false;
        grip = id; escape = ticks + 72; taps = 0; return true;
    }
    bool tap() {
        if (grip < 0 || ++taps < 5) return false;
        Case& c = people[grip]; c.move = Reel; c.until = ticks + 45; c.rest = ticks + 75;
        release(); return true;
    }
    bool strike(int id, int damage, bool head = false, bool side = false) {
        if (!hostile(id) || damage < 1) return false;
        Case& c = people[id];
        if (grip == id) release();
        c.rest = ticks + 32; c.until = ticks + 16;
        if (head || damage >= c.hp) {
            c.state = Down; c.move = Fallen; c.fall = head ? 0 : side ? 2 : 1;
            c.hp = 0; ++down; --roaming; return true;
        }
        c.hp = uint8_t(c.hp - damage); c.move = Reel; return false;
    }
    void dose() {
        if (stage != Alert) return;
        stage = Serum; deadline = 0; release();
    }
    void broadcast() { if (stage == Serum) { stage = Broadcast; pulse = ticks + fps * 15; } }
    // Seconds of playable Home time, never the accelerated calendar, wall clock, or rendered frames.
    void advance() {
        if (!active()) return;
        ++ticks;
        if (grip >= 0 && ticks >= escape) {
            if (stage == Alert && !deadline) deadline = ticks + fatal;
            people[grip].rest = ticks + 85;
            release();
        }
        if (deadline && ticks >= deadline) alive = false;
        if (stage == Broadcast && ticks >= pulse) {
            stage = Clear; people.clear(); streets.clear();
            deadline = roaming = ill = down = 0; return;
        }
        if (ill && ticks >= nextTurn) {
            nextTurn = ticks + incubation;
            for (Case& c : people) if (c.state == Bitten) {
                if (c.due > ticks) { nextTurn = (std::min)(nextTurn, c.due); continue; }
                c.state = Turned; --ill; ++roaming;
            }
        }
    }
    // Three off-camera contacts per carrier per minute in household/street order.
    // Never assign an unseen bite to someone the player can currently watch.
    template<class Visible> void district(Visible visible) {
        if (!active() || stage == Broadcast || !roaming || !ticks || ticks % (20 * fps) || streets.empty()) return;
        int budget = roaming;
        for (size_t seen = 0; seen < streets.size() && budget; ++seen) {
            if (size_t(cursor) >= streets.size()) cursor = 0;
            const int id = streets[cursor++];
            if (valid(id) && !visible(id) && bite(id)) --budget;
        }
    }
};
inline Move attack(float metres, unsigned turn) {
    return metres > 1.3f && metres <= 3.6f ? Spring : turn % 3 == 1 ? Claw : Grab;
}
// Closest part of an upright figure intersected by the crosshair. Relative to the feet, in metres.
inline float shot(float x, float y, float z, float dx, float dy, float dz, bool& head) {
    const float d = x*dx + z*dz, horizontal = dx*dx + dz*dz;
    if (d <= 0 || horizontal < .01f) return -1;
    const float f = d / horizontal, across = std::hypot(x - f*dx, z - f*dz), height = f*dy - y;
    head = std::hypot(across, height - 1.61f) < .18f;
    return head || (across < .30f && height > .04f && height < 1.48f) ? f : -1;
}
} }
