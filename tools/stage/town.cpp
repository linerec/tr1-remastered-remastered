// The townspeople of the stage server: the city's own, with a hand on their joints between their pose and their picture.
#define PEOPLE_TOUCH
#include "../../src/city_people.cpp"
#include "../../src/film_face.h"
#include "stage.h"

namespace stage {
std::vector<Figure> town;
float eye[3];
static const char* const kNames[kTownBones] = {"Hips", "Spine1", "Spine2", "Chest", "Neck", "Head", "LeftShoulder", "LeftArm", "LeftForeArm", "LeftHand", "LeftFingers", "LeftTips", "LeftThumb", "LeftThumbTip",
    "RightShoulder", "RightArm", "RightForeArm", "RightHand", "RightFingers", "RightTips", "RightThumb", "RightThumbTip", "LeftLeg", "LeftShin", "LeftFoot", "LeftToes", "RightLeg", "RightShin", "RightFoot", "RightToes"};
// As the program that poses them has it (UP), then what hangs on them: things in the hands, hat, chest, root, face, cloth before and behind the legs, what turns with a hand.
static const int kUp[42] = {-1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 9, 10, 9, 12, 3, 14, 15, 16, 17, 18, 17, 20, 0, 22, 23, 24, 0, 26, 27, 28, 9, 17, 5, 3, -1, -2, 22, 26, 22, 26, 9, 17};
const char* town_bone(int k) { return kNames[k]; }
int town_parent(int k) { return kUp[k]; }
}

namespace trmod { namespace city {
void people_touch() {
    size_t n = 0;
    const auto* all = section<float>("BONE", n);
    if (!st.ok || !all) return;
    for (auto& f : stage::town) {
        f.world.clear();
        if (f.number < 0 || unsigned(f.number) >= st.whose_n) continue;
        const unsigned who = st.whose[f.number];
        float m[kSlots][3][4];
        static_assert(sizeof m == kSlots * 48, "Palette");
        gl.GetNamedBufferSubData(st.palette, GLintptr(size_t(who) * sizeof m), sizeof m, m);
        const float* const joint = all + size_t(st.looks[st.folk[who].row[3] & 0xFFFF].kind & 255) * kSlots * 16;
        // Of a joint: where it is and how it stands, city units round the lens; the cards' matrices begin at the tailor's dummy.
        const auto stands = [&](int k) {
            const float* j = joint + size_t(k) * 16;
            stage::M34 o;
            float p[3] = {};
            for (int a = 0; a < 3; ++a) for (int r = 0; r < 3; ++r) p[a] -= j[4 + 4 * r + a] * j[7 + 4 * r];
            for (int i = 0; i < 3; ++i) {
                for (int c = 0; c < 3; ++c) o.m[i][c] = m[k][i][0] * j[4 + 4 * c] + m[k][i][1] * j[5 + 4 * c] + m[k][i][2] * j[6 + 4 * c];
                o.m[i][3] = m[k][i][0] * p[0] + m[k][i][1] * p[1] + m[k][i][2] * p[2] + m[k][i][3];
            }
            return o;
        };
        const auto hangs = [](int k, int on) { while (k >= 0 && k != on) k = stage::kUp[k]; return k == on; };
        for (const auto& t : f.touch) {
            if (t.bone < 0) {
                stage::M34 root;
                const auto hips = stands(0);
                for (int i = 0; i < 3; ++i) root.m[i][3] = hips.m[i][3];
                const stage::Turn turn(root, t.q);
                for (int k = 0; k < int(kSlots); ++k) if (k != 35) { turn.on(m[k]); for (int i = 0; i < 3; ++i) m[k][i][3] += t.p[i] * 434.f; }
            } else if (t.bone < stage::kTownBones) {
                const stage::Turn turn(stands(t.bone), t.q);
                for (int k = 0; k < int(kSlots); ++k) if (k != 35 && hangs(k, t.bone)) turn.on(m[k]);
            }
        }
        if (!f.touch.empty()) gl.NamedBufferSubData(st.palette, GLintptr(size_t(who) * sizeof m), sizeof m, m);
        f.world.resize(stage::kTownBones);
        for (int k = 0; k < stage::kTownBones; ++k) {
            f.world[size_t(k)] = stands(k);
            for (int i = 0; i < 3; ++i) { for (float& x : f.world[size_t(k)].m[i]) x /= 434.f; f.world[size_t(k)].m[i][3] += stage::eye[i]; }
        }
    }
}
} }
