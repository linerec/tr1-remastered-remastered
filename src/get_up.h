// Recover on the same ground as the last physics pose. The two intermediate
// poses use the actor's own segment axes, even for rigs with joint spacers.
#pragma once
#include "street_ragdoll.h"

namespace trmod { namespace street {

namespace get_up_detail {

inline float smoothstep(float u) {
    if (u <= 0.f) return 0.f;
    if (u >= 1.f) return 1.f;
    return u * u * (3.f - 2.f * u);
}

inline float fkFloor(const Frame& f, const Rig& rig, V* pts, Mat* w) {
    static const float rad[14] = {85,68,51,46,68,51,46,69,41,35,69,41,35,72};
    const int n = rig.n < 27 ? int(rig.n) : 27;
    pts[0] = {float(f.root[0]), float(f.root[1]), float(f.root[2])};
    w[0] = decode(f.rot[0]);
    for (int i = 1; i < n; ++i) {
        const Bone& b = rig.bones[i];
        pts[i] = pts[b.parent] + w[b.parent] * V{float(b.x), float(b.y), float(b.z)};
        w[i] = w[b.parent] * decode(f.rot[i]);
    }
    float low = -1e9f;
    for (int j = 0; j < 14; ++j) {
        const int idx = rig.joint[j];
        if (idx < n) {
            const float y = pts[idx].y + rad[j];
            if (y > low) low = y;
        }
    }
    return low;
}

inline Frame makePhase(const Frame& idle, const Rig& rig,
                       const Mat* idleW, const V* idlePts, V up, V fwd, float floorY,
                       float torsoPitch, float hipFlex,
                       float kneeBack, float reach, float headPitch) {
    Frame f = idle;
    const int n = rig.n < 27 ? int(rig.n) : 27;
    f.n = int16_t(n);
    Mat w[27];
    const Mat rTorso = swing(up, up * std::cos(torsoPitch) + fwd * std::sin(torsoPitch));
    for (int i = 0; i < n; ++i) w[i] = rTorso * idleW[i];

    const Mat rHead = swing(up, up * std::cos(headPitch) - fwd * std::sin(headPitch));

    auto applySeg = [&](int k, Mat rot, bool includeEnd) {
        if (k + 1 >= 14) return;
        int idx = rig.bones[rig.joint[k + 1]].parent;
        while (idx > 0) {
            w[idx] = rot * idleW[idx];
            if (idx == rig.joint[k]) break;
            idx = rig.bones[idx].parent;
        }
        if (includeEnd) w[rig.joint[k + 1]] = idleW[rig.joint[k + 1]];
    };
    auto aim = [&](int j, V dir) {
        return swing(idlePts[rig.joint[j+1]]-idlePts[rig.joint[j]],dir);
    };
    // One knee under the chest, the other foot trailing. Move the weight
    // forward over the feet before straightening the legs.
    for (int j : {1, 4}) {
        float side=j==1 ? 1.f : -1.f;
        float thigh=hipFlex + side*reach*.17f;
        float shin=kneeBack - side*reach*.33f;
        V outward{side*.1f*reach,0,0};
        applySeg(j, aim(j,up*(-std::cos(thigh))+fwd*std::sin(thigh)+outward),false);
        applySeg(j+1, aim(j+1,up*(-std::cos(shin))-fwd*std::sin(shin)),true);
    }
    // Brace with bent arms. On the second pose, bring the forearms ahead
    // to balance the torso as the centre of mass rises.
    for (int j : {7, 10}) {
        const V outside=unit(idlePts[rig.joint[j]]-idlePts[rig.joint[17-j]]);
        applySeg(j,aim(j,up*(-1.f)+outside*.24f-fwd*.14f),false);
        Mat fore=aim(j+1,up*(-reach)+fwd*(1.32f-reach)-outside*.18f);
        applySeg(j+1,fore,false);
        w[rig.joint[j+2]]=fore*idleW[rig.joint[j+2]];
    }
    if (rig.joint[13] < n) w[rig.joint[13]] = rHead * w[rig.joint[13]];

    f.rot[0] = encode(w[0]);
    for (int i = 1; i < n; ++i) f.rot[i] = encode(w[rig.bones[i].parent].inv() * w[i]);

    V pts[27];
    Mat tmpW[27];
    const float curFloor = fkFloor(f, rig, pts, tmpW);
    f.root[1] = int16_t(int(f.root[1]) + std::lround(floorY - curFloor));
    return f;
}

// Fold the shins behind the knees before shifting the weight onto the
// soles. A straight blend lets the heels lever the chest off the ground
// before either hand can support it.
inline void tuck(Frame& f, const Rig& rig, V forward, float phase, float prone) {
    const float weight=prone*smoothstep(phase/.38f)*smoothstep((1.f-phase)/.43f);
    if (weight<=0.f) return;
    V pts[27];
    Mat world[27];
    fkFloor(f,rig,pts,world);
    const V back=unit(V{-forward.x,0,-forward.z});
    const V vertical{0,1,0};
    for (int j : {2,5}) {
        const int knee=rig.joint[j], ankle=rig.joint[j+1];
        const int parent=rig.bones[knee].parent;
        if (parent<0 || parent>=knee) continue;
        const V shin=unit(pts[ankle]-pts[knee]);
        const float angle=std::atan2(shin.y,dot(shin,back));
        if (angle<=.12f) continue;
        // Ease off on a supine fall. Never flip the ankle between two
        // opposing arcs when the leg is pointing straight ahead.
        const float fold=weight*(angle-.12f)*(1.f-smoothstep((angle-1.57f)/1.55f));
        const Mat bend=swing(vertical,vertical*std::cos(fold)+back*std::sin(fold));
        f.rot[knee]=encode(world[parent].inv()*bend*world[knee]);
    }
}

} // namespace get_up_detail

inline void get_up(Frame& out, const Frame& down, const Frame& idle, const Rig& rig, float t) {
    if (t <= 0.f || rig.n < 14 || rig.n > 27 || idle.n != rig.n || down.n != rig.n) { out = down; return; }
    if (t >= 1.f) { out = idle; return; }

    V downPts[27], idlePts[27];
    Mat downW[27], idleW[27];
    const float downFloor = get_up_detail::fkFloor(down, rig, downPts, downW);
    const float idleFloor = get_up_detail::fkFloor(idle, rig, idlePts, idleW);

    const V side = unit(idlePts[rig.joint[10]] - idlePts[rig.joint[7]], {1.f, 0.f, 0.f});
    const V up = unit(idlePts[rig.joint[13]] - idlePts[rig.joint[0]], {0.f, -1.f, 0.f});
    V fwd = unit(cross(side, up), {0.f, 0.f, 1.f});
    if (fwd.z < 0) fwd = fwd * -1.f;


    const Frame brace = get_up_detail::makePhase(
        idle, rig, idleW, idlePts, up, fwd, downFloor + (idleFloor - downFloor) * 0.45f,
        1.30f, 1.48f, 0.68f, 1.0f, 0.45f);
    const Frame crouch = get_up_detail::makePhase(
        idle, rig, idleW, idlePts, up, fwd, downFloor + (idleFloor - downFloor) * 0.76f,
        0.52f, 0.85f, 0.20f, 0.45f, 0.25f);

    if (t < 0.45f) {
        const float phase=t/.45f;
        blend(out,down,brace,get_up_detail::smoothstep(phase));
        Frame hands{};
        blend(hands,down,brace,get_up_detail::smoothstep(phase*1.46f));
        for (int j : {7,10}) {
            int k=rig.joint[j+2];
            while (k>=rig.joint[j] && k>0) {
                out.rot[k]=hands.rot[k];
                if (k==rig.joint[j]) break;
                k=rig.bones[k].parent;
            }
        }
        const V torso=unit(downPts[rig.joint[13]]-downPts[rig.joint[0]]);
        const float prone=get_up_detail::smoothstep(.50f+.67f*dot(torso,fwd));
        get_up_detail::tuck(out,rig,fwd,phase,prone);
    } else if (t < 0.76f) {
        blend(out, brace, crouch, get_up_detail::smoothstep((t - 0.45f) / 0.31f));
    } else {
        blend(out, crouch, idle, get_up_detail::smoothstep((t - 0.76f) / 0.24f));
    }

    // Horizontal weight transfer is continuous through both pose changes.
    for (int i : {0,2})
        out.root[i]=int16_t(std::lround(down.root[i]+(idle.root[i]-down.root[i])*get_up_detail::smoothstep(t)));
    out.n = idle.n;
    for (int i = 0; i < 6; ++i) {
        out.bounds[i] = int16_t(std::lround(float(down.bounds[i]) + float(idle.bounds[i] - down.bounds[i]) * t));
    }
    const float targetFloor = downFloor + (idleFloor - downFloor) * get_up_detail::smoothstep(t);
    const float curFloor = get_up_detail::fkFloor(out, rig, downPts, downW);
    out.root[1] = int16_t(int(out.root[1]) + std::lround(targetFloor - curFloor));
}

}} // namespace trmod::street
