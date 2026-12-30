// A player's face in a film: the expressions of the reel over the shot, the mouth by how loud she speaks, and in a set of ours her lids and
// where she looks. film_live.inl gives it to the game's own head, film_gl.cpp to the thirty joints of the same head in a set.
#pragma once
#include "dialogue_pose.h"
#include "film.h"

namespace trmod { namespace filmface {
using Loud = const uint8_t* (*)(const char* who, const char* words, int* steps);        // how loud a line is, every 20 ms, 0..255; null: not known
constexpr int kJoints = 30, kSkull = 2;                            // of the player's own HEAD_IDLE
constexpr float kShut = 2.8f, kEyes = 12.8f, kEyesUp = 9.2f;      // the lids' value for closed; degrees the eyes go for a whole `look` and `up`

// The same takes play in both cuts. Count from the take, even across a cut
// or a seek. The left hand has the book before the head starts up.
inline bool waking(acting::Pose& p, const films::Playing& play) {
    if (!play.now) return false;
    if (play.now->clip == "t_seat_aim") p.lid = kShut;
    else if (play.now->clip == "fit_reach") {
        const float t = play.at;
        const auto ease = [](float x) { return films::eased(x, films::Both); };
        const auto blink = [&](float start) {
            const float u = t - start;
            return ease(u / .18f) * (1 - ease((u - .23f) / .32f));
        };
        p.lid = kShut * (1 - ease((t - 1.93f) / .40f) + blink(2.54f) + blink(3.39f));
    } else return false;
    return true;
}

inline acting::Pose face(const films::Shot& s, const std::string& who, float ms, Loud loud) {
    std::vector<acting::Beat> beats;
    acting::Beat b;
    for (const films::Face& f : s.faces) if (f.who == who && acting::direction(f.face.c_str(), b.pose)) { b.line = 0; b.at = int(f.f * float(s.total)); beats.push_back(b); }
    acting::Pose p = beats.empty() ? acting::Pose{} : acting::sample(beats, 0, int(ms));
    for (size_t i = 0; loud && i < s.lines.size(); ++i) {
        if (s.lines[i].thought || s.lines[i].who != who || ms < float(s.begin[i]) || ms >= float(s.begin[i] + s.lasts[i])) continue;
        int steps = 0;
        const uint8_t* l = loud(s.lines[i].who.c_str(), s.lines[i].en.c_str(), &steps);
        const int k = int((ms - float(s.begin[i])) / 20.f);
        if (l && k < steps) { const float v = l[k] / 255.f, w = k > 2 ? l[k - 3] / 255.f : v; p.jaw = (std::min)(1.f, v * 1.25f); p.wide = .35f * (v - w); p.round = .30f * (std::max)(0.f, w - v); }
    }
    return p;
}
inline bool still(const films::Shot& s, const std::string& who) { for (const films::Face& f : s.faces) if (f.who == who && f.face == "still") return true; return false; }
// She is known for small faces: seen close, by a long lens or from near, half of what the reel says. near: the lens over the metres to her head.
inline void closer(acting::Pose& p, float lens, float near_) {
    const float k = 1 - .5f * (std::max)(films::eased((lens - 1.4f) / 1.f, films::Both), films::eased((near_ - .8f) / .8f, films::Both));
    for (float* v : {&p.lift, &p.smile, &p.nod, &p.turn, &p.tilt, &p.lean, &p.shoulder}) *v *= k;
    if (p.lid < 1) p.lid *= k;                                       // (closed is closed)
}
// How far the lids are closed by themselves: a blink of a sixth of a second every two to five seconds, never in a shot's first half second
// and not on the last word of what she says.
inline float blink(const films::Shot& s, const std::string& who, uint32_t seed, float ms) {
    for (size_t i = 0; i < s.lines.size(); ++i) if (s.lines[i].who == who && ms > float(s.begin[i] + s.lasts[i] - 1000) && ms < float(s.begin[i] + s.lasts[i])) return 0;
    float at = 500;
    for (uint32_t k = 0; k < 64 && at <= ms; ++k) {
        seed = seed * 1664525u + 1013904223u;
        at += float(seed >> 16) / 65536.f * (k ? 2900.f : 1900.f) + (k ? 2100.f : 0.f);
        const float t = ms - at;
        if (t >= 0 && t < 170) return t < 60 ? films::eased(t / 60, films::Both) : 1 - films::eased((t - 60) / 110, films::Both);
    }
    return 0;
}
} }
