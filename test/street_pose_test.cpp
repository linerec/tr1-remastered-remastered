#include "../src/bystander_pose.h"
#include "../src/driver_pose.h"

namespace {
using namespace trmod::street;

Rig makeRig(bool withSpacers) {
    Rig r{};
    if (!withSpacers) {
        r.n = 14;
        for (uint8_t i = 0; i < 14; ++i) r.joint[i] = i;
        r.bones[1] = {0, -90, 20, 0}; r.bones[2] = {1, 0, 380, 0}; r.bones[3] = {2, 0, 370, 0};
        r.bones[4] = {0, 90, 20, 0}; r.bones[5] = {4, 0, 380, 0}; r.bones[6] = {5, 0, 370, 0};
        r.bones[7] = {0, -140, -440, 0}; r.bones[8] = {7, 0, 250, 0}; r.bones[9] = {8, 0, 240, 0};
        r.bones[10] = {0, 140, -440, 0}; r.bones[11] = {10, 0, 250, 0}; r.bones[12] = {11, 0, 240, 0};
        r.bones[13] = {0, 0, -520, 0};
    } else {
        r.n = 17;
        const uint8_t map[14] = {0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 12, 13, 14, 16};
        for (int i = 0; i < 14; ++i) r.joint[i] = map[i];
        r.bones[1] = {0, -90, 20, 0}; r.bones[2] = {1, 0, 380, 0}; r.bones[3] = {2, 0, 370, 0};
        r.bones[4] = {0, 90, 20, 0}; r.bones[5] = {4, 0, 380, 0}; r.bones[6] = {5, 0, 370, 0};
        r.bones[7] = {0, 0, -220, 0}; r.bones[8] = {7, -140, -220, 0}; r.bones[9] = {8, 0, 250, 0}; r.bones[10] = {9, 0, 240, 0};
        r.bones[11] = {7, 0, 0, 0}; r.bones[12] = {11, 140, -220, 0}; r.bones[13] = {12, 0, 250, 0}; r.bones[14] = {13, 0, 240, 0};
        r.bones[15] = {7, 0, -240, 0}; r.bones[16] = {15, 0, -60, 0};
    }
    return r;
}

bool sameFrame(const Frame& a, const Frame& b) {
    return std::memcmp(&a, &b, sizeof(Frame)) == 0;
}
} // namespace

int main() {
    constexpr int count=GestureCount;
    Gesture gestures[count];
    for(int i=0;i<count;++i)gestures[i]=Gesture(i);
    for (bool spaced : {false, true}) {
        const Rig rig = makeRig(spaced);
        Frame stand{};
        stand.n = int16_t(rig.n);
        stand.root[1] = -816;
        for (int i = 0; i < rig.n; ++i) stand.rot[i] = encode(Mat{});
        V pts0[27], pts[27]; Mat w[27];
        const float floor0 = get_up_detail::fkFloor(stand, rig, pts0, w);

        Frame seated{}, left{}, right{}, up{};
        driverPose(seated,stand,rig,0,1);
        driverPose(left,stand,rig,.30f,-1);
        driverPose(right,stand,rig,.30f,1);
        driverPose(up,stand,rig,1,1);
        if (sameFrame(seated,stand) || sameFrame(left,right) || !sameFrame(up,stand)) return 6;
        Frame duck{};
        gesturePose(duck,stand,rig,Shield,.45f,1,true);
        for (int j=7;j<=12;++j)
            if (duck.rot[rig.joint[j]]!=stand.rot[rig.joint[j]])return 7;
        if (sameFrame(duck,stand))return 8;
        Frame peaks[count]{};
        for (int gi = 0; gi < count; ++gi) {
            Frame f0{}, f1{}, fA{}, fB{}, fNeg{};
            gesturePose(f0, stand, rig, gestures[gi], 0.f, 1);
            gesturePose(f1, stand, rig, gestures[gi], 1.f, -1);
            if (!sameFrame(f0, stand) || !sameFrame(f1, stand)) return 1;

            gesturePose(peaks[gi], stand, rig, gestures[gi], 0.45f, 1);
            gesturePose(fA, stand, rig, gestures[gi], 0.45f, 1);
            gesturePose(fNeg, stand, rig, gestures[gi], 0.45f, -1);
            gesturePose(fB, stand, rig, gestures[gi], 0.55f, 1);
            if (!sameFrame(peaks[gi], fA) || sameFrame(peaks[gi], stand) ||
                sameFrame(peaks[gi], fNeg) || sameFrame(peaks[gi], fB)) return 2;

            for (int k = 0; k <= 30; ++k) {
                Frame step{};
                gesturePose(step, stand, rig, gestures[gi], float(k) / 30.f, 1);
                const float fl = get_up_detail::fkFloor(step, rig, pts, w);
                if (std::fabs(fl - floor0) > 1.5f) return 3;
                for (int b = 1; b < rig.n; ++b) {
                    const float l0 = norm(pts0[b] - pts0[rig.bones[b].parent]);
                    const float l1 = norm(pts[b] - pts[rig.bones[b].parent]);
                    if (std::fabs(l1 - l0) > 0.5f) return 4;
                }
            }
        }
        for (int i = 0; i < count; ++i)
            for (int j = i + 1; j < count; ++j)
                if (sameFrame(peaks[i], peaks[j])) return 5;
    }
    std::printf("ALL PASS\n");
    return 0;
}
