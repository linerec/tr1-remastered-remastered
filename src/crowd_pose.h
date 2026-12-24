// Included once by home_motion.inl: how she bears herself among people (city_crowd_play.h) laid over the frame of her own
// walk or run, after her feet have been planted. The legs stay the engine's; chest, arms and head come from Kimodo's clips
// (crowd.* of the pose bank, made by BODY to the very step she is in), and the one palm goes to its place by contact_ik.h.
#pragma once
#include "city_crowd_play.h"
#include "contact_ik.h"
#include "crowd_clips.h"
#include "pose_bank.h"

namespace trmod { namespace crowdpose {
using street::Frame;
using street::Rig;
using street::V;

inline uint32_t turned(uint32_t rot, float yaw) {           // about the upright, in the parent's axes; + to her right
    const uint32_t y = uint32_t(int(std::lround(yaw * 512 / street::pi))) & 1023u;
    return street::encode(street::decode(y << 10) * street::decode(rot));
}
// Chest, arms and head of another clip over this body; the chest is turned over from that one's hips to hers.
inline void upper(Frame& f, const Frame& clip, float w, int from = 7, int to = 14) {
    if (w <= 0 || clip.n != 15 || f.n != 15) return;
    Frame k = clip, r = f;
    k.rot[7] = street::encode(street::decode(f.rot[0]).inv() * street::decode(clip.rot[0]) * street::decode(clip.rot[7]));
    street::blend(r, f, k, w);
    for (int j = from; j <= to; ++j) f.rot[j] = r.rot[j];
}
inline float soft(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

// The take of a hand for the step she is in (crowd_clips.h): of the two for that side the one whose palm comes nearest to the
// moment it is wanted. It is played on the frame of her own cycle, never on a clock of its own: chest and arms belong to that step.
struct Reach { const poses::Clip* clip = nullptr; float at = 0; int leave = 0, frames = 0; };
inline Reach pick(bool runs, int side, float key, float wait) {          // side as in kHands; wait: frames until the palm should be there
    using namespace crowd_clips;
    const float cycle = float(kCycle[runs]);
    Reach best;
    float least = 1e9f;
    for (const Hand& h : kHands) {
        if ((h.gait == Run) != runs || h.side != side) continue;
        const poses::Clip* const c = poses::bank().find(0, h.name);
        if (!c) continue;
        // The frames of it that fit her step lie a cycle apart: the one nearest to where it ought to be.
        const float ought = float(h.touch) - wait, fits = key - float(h.begins);
        const float off = std::remainder(fits - ought, cycle);
        if (std::fabs(off) < least && ought + off >= 0) { least = std::fabs(off); best = {c, ought + off, h.leave, h.frames}; }
    }
    return best;
}

struct Layer {
    float hand[2] = {}, slip = 0, turn = 0, hit = 0, pair = 0;
    Reach part;                                             // both palms at once, walking
    // How much of the arm is the take's, and how much goes to the point on him. Coming, both together; going, the point lets go first
    // and the take draws the arm back: together they would send it across her chest.
    float arm[2] = {}, aim[2] = {};
    float last = 0;                                         // the frame of the cycle a step ago
    Reach reach[2];

    void reset() { *this = Layer(); }
    // rig: all fourteen joints, joint[7..9] her right arm. at: where she stands. key: the frame of the cycle she is shown in.
    void lay(Frame& f, const Rig& rig, street::Pose at, int anim, float key) {
        const auto& p = city::crowd_pose();
        const auto near_to = [](float a, float b, float s) { return a < b ? (std::min)(a + s, b) : (std::max)(a - s, b); };
        if (!p.on && slip <= 0 && hit <= 0 && hand[0] <= 0 && hand[1] <= 0 && std::fabs(turn) < .01f) { reset(); return; }
        const bool runs = anim == 0;
        const float cycle = float(crowd_clips::kCycle[runs]), gone = std::remainder(key - last, cycle);
        last = key;
        const auto whole = [&](const Frame& g, float w) {
            Frame r = f;
            street::blend(r, f, g, w);
            for (int k = 0; k < 3; ++k) f.root[k] = r.root[k];
            for (int j = 0; j < 15; ++j) f.rot[j] = r.rot[j];
        };
        // ---- hands: chest, both arms and head are the take's
        float most = 0;
        for (int k = 0; k < 2; ++k) {
            const crowd::Hand& h = p.shape.hand[k];
            if (h.w > 0 && hand[k] <= 0) reach[k] = pick(runs, k ? -1 : 1, key, runs ? 4.5f : 6.6f);
            else if (h.w > 0 && reach[k].clip) {            // on with her step; while the palm lies on him not past the moment it leaves
                reach[k].at += (std::max)(0.f, gone);
                if (h.on) reach[k].at = (std::min)(reach[k].at, float(reach[k].leave));
            }
            const bool back = h.w < hand[k];
            hand[k] = h.w;
            arm[k] = near_to(arm[k], back ? soft(h.w / .55f) : soft(h.w), .25f);
            aim[k] = near_to(aim[k], back ? soft((h.w - .55f) / .45f) : soft(h.w), .25f);
            if (h.w <= 0) { reach[k] = Reach(); arm[k] = aim[k] = 0; continue; }
            const float w = arm[k];
            const Frame g = reach[k].clip ? reach[k].clip->sample((std::min)(reach[k].at, float(reach[k].frames - 1))) : Frame{};
            const bool first = most <= 0;
            most = (std::max)(most, w);
            if (reach[k].clip) { if (first) upper(f, g, w); else upper(f, g, w, k ? 11 : 8, k ? 13 : 10); }
        }
        // Somebody on either side at once: one take for both arms, over the two.
        const bool two = !runs && p.shape.hand[0].w > 0 && p.shape.hand[1].w > 0;
        if (two && pair <= 0) part = pick(false, 0, key, 6.6f); else if (part.clip) part.at += (std::max)(0.f, gone);
        if (part.clip && two && (p.shape.hand[0].on || p.shape.hand[1].on)) part.at = (std::min)(part.at, float(part.leave));
        pair = near_to(pair, two && part.clip ? 1.f : 0.f, .15f);
        if (pair > 0) upper(f, part.clip->sample((std::min)(part.at, float(part.frames - 1))), soft(pair) * (std::max)(most, .01f));
        else part = Reach();
        // ---- a shoulder ahead; the eyes stay on the way. The takes turn the chest by themselves
        turn += (p.shape.turned - turn) * .5f;
        const float chest = (turn < -.75f ? -.75f : turn > .75f ? .75f : turn) * (1 - .6f * most) * (1 - soft(slip));
        if (std::fabs(chest) > .01f) { f.rot[7] = turned(f.rot[7], -chest); f.rot[14] = turned(f.rot[14], chest * .85f); }
        // ---- the one palm to its place. The middle of the palm lies thirty units beyond the wrist, the way the forearm points;
        // where that is one knows only when the arm lies there: so twice, the second time with the forearm of the first.
        const Frame before = f;
        for (int round = 0; round < 2; ++round) {
            motionkit::Goals goals;
            bool any = false;
            for (int k = 0; k < 2; ++k) {
                const crowd::Hand& h = p.shape.hand[k];
                if (aim[k] <= 0) continue;
                const V to = motion::local(at, {h.x, h.y, h.z});
                auto& g = goals.arm[k];
                const int s = 7 + 3 * k;
                const V shoulder = motionkit::joint(before, rig, s), elbow = motionkit::joint(before, rig, s + 1);
                const float l = street::norm(to - shoulder);
                if (l < 40) continue;
                const V fore = street::unit(round ? motionkit::joint(f, rig, s + 2) - motionkit::joint(f, rig, s + 1) : to - shoulder);
                // Between the wrist the take has and the one on him it goes in a line: two folds of an arm mixed by their angles would
                // send it anywhere in between.
                const V own = motionkit::joint(before, rig, s + 2), there = to - fore * (std::min)(30.f, l * .2f);
                g.target = own + (there - own) * aim[k];
                g.pole = reach[k].clip ? elbow : shoulder + V{k ? -110.f : 110.f, 150, -70};      // as the take has it; else it hangs, a little out and back
                g.weight = 1;
                any = true;
            }
            if (!any) break;
            Frame r = before;
            if (motionkit::solve(r, rig, goals)) f = r;
        }
        // ---- sideways through a gap: the whole body, by the way she has gone
        slip = near_to(slip, p.shape.slip, .15f);
        if (slip > 0)
            if (const poses::Clip* const c = poses::bank().find(0, p.shape.which > 0 ? "crowd.slip_r" : "crowd.slip_l"))
                whole(c->sample(std::fmod(p.gone / crowd_clips::kSlipUnits * crowd_clips::kSlipFrames, float(crowd_clips::kSlipFrames))), soft(slip));
        // ---- head on into somebody at a dash
        const float t = p.shape.stagger * 30;               // frames since the bump
        const float end = float(crowd::kStaggers);
        hit = near_to(hit, p.shape.stagger > 0 && t < end - 5 ? 1.f : 0.f, .25f);
        if (hit > 0) if (const poses::Clip* const c = poses::bank().find(0, "crowd.stagger")) whole(c->sample((std::min)(crowd_clips::kBump + (p.shape.stagger > 0 ? t : end), crowd_clips::kBump + end)), soft(hit));
    }
};
} }
