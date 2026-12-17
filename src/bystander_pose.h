#pragma once
#include "get_up.h"

namespace trmod { namespace street {

enum Gesture { LookBack, Flinch, Protest, Attend, Shield, Sidestep, HandsUp, KeepBack, Nod,
    WatchTime, Sigh, Survey, ReadSign, Consider, Shade, RubHands, Dust, WipeBrow, Stretch, BentRest, Yawn, Fold, Inspect, Bow, Wave, Beckon, Present, Listen, Point, Shrug, ShakeHead, Chuckle, Emphasise, CalmDown, GestureCount };
// Both butler objects have a tray attached to their hands.
inline bool carriesTray(int object) { return object==149 || object==184; }

namespace gesture_detail {

struct Spec {
    float inDur, outDur;
    float pitch, yaw, roll;
    float knee, shin;
    V head;
    V actU, actF, offU, offF;
    float armMix;
};

// Targets in the actor's own frame. The upper arm and forearm describe
// independent directions. The hand follows the forearm on every skeleton.
inline Spec everyday(Gesture g,float t) {
    const float phase=2.f*pi*t;
    const float sw=std::sin(phase), twice=std::sin(phase*2), pulse=std::sin(phase*3);
    Spec p={.24f,.29f,.015f,.08f,.025f,.07f,.04f,
            {.03f,.98f,.06f}, {.17f,-.96f,.10f},{-.06f,-.81f,.33f},
            {-.18f,-.97f,.08f},{.05f,-.9f,.27f},.91f};
    switch(g){
    case WatchTime:
        p.head={.13f,.68f,.73f};p.pitch=.16f;p.yaw=-.14f;
        p.actU={.33f,-.54f,.8f};p.actF={-.95f,.26f+.09f*sw,.21f};break;
    case Sigh:
        p.head={-.13f,.85f,.32f-.3f*sw};p.pitch=.09f-.13f*sw;p.roll=-.07f;
        p.actU.x=.32f+.12f*sw;p.offU.x=-p.actU.x;break;
    case Survey:
        p.head={.36f*sw,.98f,-.19f};p.yaw=.54f*sw;p.roll=-.04f;
        p.actU={.37f,-.93f,-.3f};p.actF={-.5f,-.14f,.42f};break;
    case ReadSign:
        p.head={.16f,.7f,-.63f};p.pitch=-.18f;p.yaw=.26f*sw;p.roll=.12f;break;
    case Consider:
        p.head={-.21f,.9f,.21f};p.roll=.1f;p.yaw=.15f+.12f*sw;p.pitch=.07f;break;
    case Shade:
        p.head={-.1f,.9f,-.26f};p.yaw=.45f*sw;
        p.actU={.59f,.25f,.84f};p.actF={-.73f,.8f,-.24f};break;
    case RubHands:
        p.head={.03f,.93f,.43f};p.pitch=.12f;p.roll=.04f*twice;
        p.actU={.1f,-.82f,.58f};p.offU={-.1f,-.82f,.58f};
        p.actF={-.83f,.42f+.21f*pulse,.47f};p.offF={.83f,.42f-.21f*pulse,.47f};break;
    case Dust:
        p.head={-.34f,.78f,.53f};p.yaw=-.25f;p.pitch=.18f;
        p.offU={.03f,-.68f,.73f};p.offF={.5f,.07f,.86f};
        p.actU={-.48f,-.6f,.67f};p.actF={-.85f,.21f+.36f*twice,-.24f+.26f*twice};break;
    case WipeBrow:
        p.head={-.19f,.92f,.21f};p.pitch=.13f;p.yaw=-.2f;
        p.actU={.35f+.41f*sw,.25f,.72f};p.actF={-.77f,.55f,-.35f};break;
    case Stretch:
        p.head={.04f,.82f,-.45f};p.pitch=-.25f;p.roll=.16f*sw;
        p.actU={.59f,.7f,-.16f};p.actF={.03f,.96f,.12f};
        p.offU={-.59f,.7f,-.16f};p.offF={-.03f,.96f,.12f};break;
    case BentRest:
        p.head={-.07f,.89f,.42f};p.pitch=.64f+.07f*twice;p.knee=.42f;p.shin=.32f;
        p.actU={.16f,-.92f,-.22f};p.offU={-.16f,-.92f,-.22f};
        p.actF={-.18f,-.97f,-.12f};p.offF={.18f,-.97f,-.12f};break;
    case Yawn:
        p.head={.07f,.91f,-.45f};p.pitch=-.08f;p.yaw=.21f;
        p.actU={-.17f,-.43f,.85f};p.actF={-.3f,.72f,-.57f};break;
    case Fold:
        p.pitch=-.06f;p.roll=.07f;p.head={.19f,.94f,.23f};
        p.actU={-.15f,-.73f,.54f};p.offU={.09f,-.66f,.6f};
        p.actF={-.92f,.25f,-.09f};p.offF={.96f,.46f,-.22f};break;
    case Inspect:
        p.head={-.08f,.48f,.87f};p.pitch=.39f;p.yaw=.28f*sw;p.knee=.24f;p.shin=.15f;
        p.actU.z=-.24f;p.offU.z=-.24f;break;
    case Bow:
        p.head={.04f,.8f,.54f};p.pitch=.34f;p.roll=.02f;p.yaw=-.04f;
        p.actU={-.1f,-.9f,.35f};p.actF={-.86f,.32f,.22f};break;
    case Wave:
        p.head={-.15f,.97f,.1f};p.roll=-.1f;
        p.actU={.9f,.12f,.35f};p.actF={.51f*twice,.91f,.27f};break;
    case Beckon:
        p.head={.03f,.86f,.18f*twice};p.pitch=.13f;
        p.actU={.23f,-.28f,.88f};p.actF={-.22f,.54f,.18f+.73f*twice};break;
    case Present:
        p.head={.24f,.94f,.14f};p.yaw=.35f;p.pitch=.11f;
        p.actU={.59f,-.68f,.51f};p.actF={.32f,.12f+.24f*sw,.92f};break;
    case Listen:
        p.head={.36f,.92f,.04f+.15f*sw};p.pitch=.22f;p.roll=.13f;p.yaw=-.19f;
        p.offU.z=-.29f;break;
    case Point:
        p.head={.27f,.93f,-.15f};p.yaw=.52f;p.roll=-.11f;
        p.actU={.73f,.03f,.62f};p.actF={.59f,.24f+.08f*twice,.81f};break;
    case Shrug:
        p.head={-.27f,.91f,.16f};p.roll=.12f;p.pitch=-.14f;
        p.actU={.52f,-.81f,.15f};p.actF={.49f,.56f,.72f};
        p.offU={-.52f,-.81f,.15f};p.offF={-.49f,.56f,.72f};break;
    case ShakeHead:
        p.head={.29f*twice,.96f,.22f};p.pitch=-.09f;p.yaw=.22f*twice;p.roll=-.08f;break;
    case Chuckle:
        p.head={.09f,.9f,-.1f+.25f*pulse};p.pitch=.1f+.15f*pulse;p.knee=.14f+.09f*pulse;
        p.actU={.45f,-.8f,.41f};p.actF={-.9f,.11f,.09f};break;
    case Emphasise:
        p.head={-.16f,.95f,.19f+.15f*twice};p.pitch=.14f+.05f*twice;
        p.actU={.16f,-.71f,.63f};p.actF={-.22f,.51f+.43f*twice,.74f};break;
    case CalmDown:
        p.head={.07f,.91f,.22f};p.pitch=.18f;p.knee=.2f;
        p.actU={.43f,-.42f,.89f};p.offU={-.43f,-.42f,.89f};
        p.actF={-.2f,.14f+.34f*twice,.96f};p.offF={.2f,.14f+.34f*twice,.96f};break;
    default:break;
    }
    return p;
}

inline Spec gestureSpec(Gesture g,float t) {
    if(g>=WatchTime)return everyday(g,t);
    switch (g) {
    case Nod:
        return {.34f,.45f,.095f,.01f,.03f,.05f,.04f,
                {.0f,.81f,.58f},
                {.19f,-.84f,.26f},{-.14f,-.52f,.63f},
                {-.22f,-.85f,.09f},{.11f,-.74f,.44f},.29f};
    case LookBack:
        return {0.20f, 0.28f, -0.06f, 0.45f, 0.05f, 0.10f, 0.08f,
                {0.27f, 0.96f, -0.12f},
                {0.25f, -0.90f, 0.20f}, {0.15f, -0.35f, 0.75f},
                {-0.20f, -0.92f, 0.15f}, {0.10f, -0.75f, 0.45f}, 0.55f};
    case Flinch:
        return {0.13f, 0.34f, -0.30f, -0.22f, -0.14f, 0.28f, 0.22f,
                {-0.22f, 0.94f, -0.32f},
                {0.35f, -0.35f, 0.80f}, {-0.25f, 0.85f, 0.45f},
                {-0.35f, -0.35f, 0.80f}, {0.25f, 0.85f, 0.45f}, 1.0f};
    case Protest:
        return {0.18f, 0.28f, 0.14f, 0.22f, 0.06f, 0.12f, 0.08f,
                {0.28f, 0.94f, 0.26f},
                {0.68f, 0.28f, 0.65f}, {0.42f, 0.72f, 0.55f},
                {-0.45f, -0.78f, 0.15f}, {0.40f, -0.25f, 0.55f}, 1.0f};
    case Attend:
        return {0.24f, 0.30f, 0.68f, 0.18f, 0.04f, 0.56f, 0.42f,
                {0.16f, 0.96f, 0.18f},
                {0.15f, -0.76f, 0.60f}, {-0.20f, -0.45f, 0.85f},
                {-0.15f, -0.76f, 0.60f}, {0.20f, -0.45f, 0.85f}, 1.0f};
    case Sidestep:
        return {.23f,.36f,.06f,.46f,.16f,.25f,.23f,
                {-.32f,.95f,.11f},
                {.57f,-.67f,.32f},{-.18f,-.11f,.88f},
                {-.33f,-.75f,.31f},{.29f,.62f,.7f},.82f};
    case HandsUp:
        return {.19f,.32f,-.13f,.20f,-.04f,.21f,.17f,
                {.05f,.91f,.22f},
                {.31f,-.46f,.86f},{-.35f,.81f,.58f},
                {-.33f,-.56f,.66f},{.32f,.86f,.22f},1.f};
    case KeepBack:
        return {.23f,.37f,-.19f,-.21f,.06f,.19f,.15f,
                {-.14f,.96f,.13f},
                {.24f,-.32f,.95f},{-.31f,.48f,.88f},
                {-.17f,-.93f,.16f},{.18f,.03f,.69f},.89f};
    case Shield:
    default:
        return {0.16f, 0.30f, 0.40f, -0.35f, -0.18f, 0.38f, 0.28f,
                {-0.35f, 0.74f, 0.36f},
                {-0.25f, 0.45f, 0.68f}, {-0.78f, 0.55f, 0.28f},
                {-0.18f, -0.72f, 0.48f}, {0.75f, 0.25f, 0.55f}, 1.0f};
    }
}

} // namespace gesture_detail

inline void gesturePose(Frame& out, const Frame& standing, const Rig& rig,
                        Gesture g, float t, int side, bool tray=false, bool oneHand=false) {
    if (t <= 0.f || t >= 1.f || rig.n < 14 || rig.n > 27 || standing.n != rig.n) {
        out = standing;
        return;
    }
    const int n = int(rig.n);
    const float sgn = side < 0 ? -1.f : 1.f;
    const gesture_detail::Spec sp = gesture_detail::gestureSpec(g,t);
    const float env = get_up_detail::smoothstep(t / sp.inDur) *
                      get_up_detail::smoothstep((1.f - t) / sp.outDur);
    const float breath = env * std::sin(t * 2.f * pi * 1.76f);

    V idlePts[27], pts[27];
    Mat idleW[27], w[27], tmpW[27];
    const float idleFloor = get_up_detail::fkFloor(standing, rig, idlePts, idleW);

    const V right = unit(idlePts[rig.joint[10]] - idlePts[rig.joint[7]], {1.f, 0.f, 0.f});
    const V up = unit(idlePts[rig.joint[13]] - idlePts[rig.joint[0]], {0.f, -1.f, 0.f});
    V fwd = unit(cross(up, right), {0.f, 0.f, 1.f});
    if (fwd.z<0) fwd=fwd*-1.f;
    const V lat = right * sgn;
    auto toWorld = [&](V c) { return lat * c.x + up * c.y + fwd * c.z; };

    const float pitch = sp.pitch * env + 0.025f * breath;
    const float yaw = sp.yaw * env * sgn;
    const float roll = sp.roll * env * sgn;
    const Mat rYaw = swing(fwd, unit(fwd * std::cos(yaw) + lat * std::sin(yaw)));
    const Mat rPitch = swing(up, unit(up * std::cos(pitch) + fwd * std::sin(pitch) - right * roll));
    // Keep the tray level and duck with the legs. The head can still turn.
    const Mat rTorso = tray ? Mat{} : rYaw * rPitch;
    for (int i = 0; i < n; ++i) w[i] = rTorso * idleW[i];

    auto applySeg = [&](int k, Mat rot, bool keepEnd) {
        int idx = rig.bones[rig.joint[k + 1]].parent;
        while (idx > 0) {
            w[idx] = rot * idleW[idx];
            if (idx == rig.joint[k]) break;
            idx = rig.bones[idx].parent;
        }
        if (keepEnd) w[rig.joint[k + 1]] = idleW[rig.joint[k + 1]];
    };
    auto aimBlend = [&](int j, V target, float mix) {
        V base = idlePts[rig.joint[j + 1]] - idlePts[rig.joint[j]];
        return swing(base, unit(unit(base) * (1.f - mix) + unit(target) * mix));
    };

    for (int j : {1, 4}) {
        const float kAng = sp.knee * env, sAng = sp.shin * env;
        const V outLeg = unit(idlePts[rig.joint[j]] - idlePts[rig.joint[5 - j]], right);
        applySeg(j, aimBlend(j, up * (-std::cos(kAng)) + fwd * std::sin(kAng) + outLeg * (0.08f * env), env), false);
        applySeg(j + 1, aimBlend(j + 1, up * (-std::cos(sAng)) - fwd * std::sin(sAng), env), true);
    }

    const int act = sgn > 0.f ? 10 : 7;
    const float armW = env * sp.armMix;
    const V lift = up * (0.04f * breath);
    auto poseArm = [&](int j, V uDir, V fDir) {
        Mat fRot = aimBlend(j + 1, toWorld(fDir) + lift, armW);
        applySeg(j, aimBlend(j, toWorld(uDir) + lift * 0.5f, armW), false);
        applySeg(j + 1, fRot, false);
        w[rig.joint[j + 2]] = fRot * idleW[rig.joint[j + 2]];
    };
    if (!tray) {
        poseArm(act, sp.actU, sp.actF);
        if(!oneHand)poseArm(17 - act, sp.offU, sp.offF);
    }

    const float hMix = g == LookBack ? get_up_detail::smoothstep(env * 1.15f) : env;
    w[rig.joint[13]] = swing(up, unit(up * (1.f - hMix) + unit(toWorld(sp.head) + lift) * hMix)) * idleW[rig.joint[13]];

    out = standing;
    out.n = int16_t(n);
    out.rot[0] = encode(w[0]);
    for (int i = 1; i < n; ++i) out.rot[i] = encode(w[rig.bones[i].parent].inv() * w[i]);

    const float curFloor = get_up_detail::fkFloor(out, rig, pts, tmpW);
    out.root[1] = int16_t(int(standing.root[1]) + std::lround(idleFloor - curFloor));
}

}} // namespace trmod::street
