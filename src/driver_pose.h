// Seated NPC car driver pose transitioning through startled side-pivot to standing.
#pragma once
#include "get_up.h"

namespace trmod { namespace street {

namespace driver_pose_detail {

struct PoseSpec {
    float torsoPitch, torsoYaw, headPitch, headYaw;
    float nearLat, farLat, thighFwd, thighDown;
    float shinLat, shinFwd;
    float armLat, armOut, armFwd, armDown;
    float foreUp, foreLat, foreFwd, foreOut;
};

inline Frame makePose(const Frame& idle, const Rig& rig,
                      const Mat* idleW, const V* idlePts,
                      V up, V fwd, V lat, float sideSign, const PoseSpec& p) {
    Frame f = idle;
    const int n = int(rig.n);
    Mat w[27];
    const Mat rTorso =
        swing(fwd, fwd * std::cos(p.torsoYaw) + lat * std::sin(p.torsoYaw)) *
        swing(up, up * std::cos(p.torsoPitch) + fwd * std::sin(p.torsoPitch));
    for (int i = 0; i < n; ++i) w[i] = rTorso * idleW[i];

    auto applySeg = [&](int k, Mat rot, bool includeEnd) {
        int idx = rig.bones[rig.joint[k + 1]].parent;
        while (idx > 0) {
            w[idx] = rot * idleW[idx];
            if (idx == rig.joint[k]) break;
            idx = rig.bones[idx].parent;
        }
        if (includeEnd) w[rig.joint[k + 1]] = idleW[rig.joint[k + 1]];
    };
    auto aim = [&](int j, V dir) {
        return swing(idlePts[rig.joint[j + 1]] - idlePts[rig.joint[j]], dir);
    };

    for (int j : {1, 4}) {
        const bool isNear = dot(idlePts[rig.joint[j]] - idlePts[rig.joint[5-j]],lat)>0;
        const V outside = unit(idlePts[rig.joint[j]] - idlePts[rig.joint[5 - j]],
                               lat * ((j == 1 ? 1.f : -1.f) * sideSign));
        const float latW = isNear ? p.nearLat : p.farLat;
        const float fwdW = isNear ? p.thighFwd : (p.thighFwd + 0.22f * std::fabs(p.nearLat - p.farLat));
        applySeg(j, aim(j, fwd * fwdW + lat * latW + up * (-p.thighDown) + outside * 0.12f), false);
        applySeg(j + 1, aim(j + 1, up * (-0.95f) + lat * (isNear ? p.shinLat : p.shinLat * 0.5f) + fwd * p.shinFwd), true);
    }

    for (int j : {7, 10}) {
        const V outside = unit(idlePts[rig.joint[j]] - idlePts[rig.joint[17 - j]],
                               lat * ((j == 7 ? 1.f : -1.f) * sideSign));
        applySeg(j, aim(j, fwd * p.armFwd + lat * p.armLat + outside * p.armOut + up * (-p.armDown)), false);
        const Mat fore = aim(j + 1, up * p.foreUp + fwd * p.foreFwd + lat * p.foreLat + outside * p.foreOut);
        applySeg(j + 1, fore, false);
        w[rig.joint[j + 2]] = fore * idleW[rig.joint[j + 2]];
    }

    const Mat rHead =
        swing(fwd, fwd * std::cos(p.headYaw) + lat * std::sin(p.headYaw)) *
        swing(up, up * std::cos(p.headPitch) + fwd * std::sin(p.headPitch));
    w[rig.joint[13]] = rHead * idleW[rig.joint[13]];

    f.rot[0] = encode(w[0]);
    for (int i = 1; i < n; ++i) {
        const int parent = rig.bones[i].parent;
        f.rot[i] = (parent >= 0 && parent < n) ? encode(w[parent].inv() * w[i]) : idle.rot[i];
    }
    return f;
}

} // namespace driver_pose_detail

inline void driverPose(Frame& out, const Frame& idle, const Rig& rig, float progress, int side) {
    if (progress >= 1.f || rig.n < 14 || rig.n > 27 || idle.n != rig.n) {
        out = idle;
        return;
    }
    const float t = progress <= 0.f ? 0.f : progress;
    const float s = side < 0 ? -1.f : 1.f;

    V idlePts[27];
    Mat idleW[27];
    get_up_detail::fkFloor(idle, rig, idlePts, idleW);

    const V rightAxis = unit(idlePts[rig.joint[10]] - idlePts[rig.joint[7]], {1.f, 0.f, 0.f});
    const V up = unit(idlePts[rig.joint[13]] - idlePts[rig.joint[0]], {0.f, -1.f, 0.f});
    V fwd = unit(cross(rightAxis, up), {0.f, 0.f, 1.f});
    if (fwd.z < 0.f) fwd = fwd * -1.f;
    const V lat = unit(cross(fwd, up), {1.f, 0.f, 0.f}) * s;

    using driver_pose_detail::PoseSpec;
    static const PoseSpec seated{
        -0.08f, 0.00f,  0.05f, 0.00f,
         0.00f, 0.00f,  0.96f, 0.22f,
         0.00f, 0.34f,
         0.00f,-0.10f,  0.88f, 0.42f,
         0.48f, 0.00f,  0.80f,-0.24f
    };
    static const PoseSpec startled{
        -0.14f, 0.38f, -0.08f, 0.65f,
         0.88f, 0.62f,  0.42f, 0.24f,
         0.28f, 0.12f,
         0.45f, 0.50f,  0.25f, 0.30f,
         0.78f, 0.35f,  0.35f, 0.10f
    };
    static const PoseSpec rising{
         0.26f, 0.18f,  0.10f, 0.20f,
         0.20f, 0.20f,  0.48f, 0.84f,
         0.08f, 0.10f,
         0.00f, 0.26f,  0.22f, 0.86f,
        -0.82f, 0.00f,  0.46f, 0.08f
    };

    const Frame p0 = driver_pose_detail::makePose(idle, rig, idleW, idlePts, up, fwd, lat, s, seated);
    const Frame p1 = driver_pose_detail::makePose(idle, rig, idleW, idlePts, up, fwd, lat, s, startled);
    const Frame p2 = driver_pose_detail::makePose(idle, rig, idleW, idlePts, up, fwd, lat, s, rising);

    out = idle;
    if (t < 0.30f) {
        blend(out, p0, p1, get_up_detail::smoothstep(t / 0.30f));
    } else if (t < 0.68f) {
        blend(out, p1, p2, get_up_detail::smoothstep((t - 0.30f) / 0.38f));
    } else {
        blend(out, p2, idle, get_up_detail::smoothstep((t - 0.68f) / 0.32f));
    }
}

}} // namespace trmod::street
