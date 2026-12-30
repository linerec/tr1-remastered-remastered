// What the pieces of the stage server share (server.cpp). A figure: somebody of the film with his bones, and the hands laid on them.
#pragma once
#include <string>
#include <vector>

#include "../../src/film_face.h"

namespace stage {
struct M34 { float m[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}; };
// bone: its number, -1 the whole figure. q: turned so far more, in the bone's own axes (the whole one: y is up). p: metres of the set, whole only.
struct Touch { int bone = -1; float q[4] = {0, 0, 0, 1}, p[3] = {}; };
struct Figure {
    std::string id, rig;                                  // rig: whose names and parents (rigs())
    int number = -1;                                      // in the list the town's people were given last
    std::vector<Touch> touch;
    std::vector<M34> world;                               // metres of the set, y up, afterwards
};
inline void turned(const float* q, float (*r)[3]) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float m[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)}, {2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)}, {2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)}};
    for (int i = 0; i < 3; ++i) for (int k = 0; k < 3; ++k) r[i][k] = m[i][k];
}
// The turn round a bone's own axes as a turn of the space it stands in, about its joint; f(bone) for it and all that hang on it.
struct Turn {
    float r[3][3], at[3];
    Turn(const M34& bone, const float* q) {
        float o[3][3], b[3][3];
        turned(q, o);
        for (int k = 0; k < 3; ++k) {
            float l = 0;
            for (int i = 0; i < 3; ++i) l += bone.m[i][k] * bone.m[i][k];
            l = l > 1e-12f ? 1 / std::sqrt(l) : 0;
            for (int i = 0; i < 3; ++i) b[i][k] = bone.m[i][k] * l;
        }
        for (int i = 0; i < 3; ++i) { at[i] = bone.m[i][3]; for (int k = 0; k < 3; ++k) { r[i][k] = 0; for (int a = 0; a < 3; ++a) for (int c = 0; c < 3; ++c) r[i][k] += b[i][a] * o[a][c] * b[k][c]; } }
    }
    void on(float (*m)[4]) const {
        float o[3][4];
        for (int i = 0; i < 3; ++i) for (int k = 0; k < 4; ++k) { o[i][k] = k == 3 ? at[i] : 0; for (int a = 0; a < 3; ++a) o[i][k] += r[i][a] * (m[a][k] - (k == 3 ? at[a] : 0)); }
        for (int i = 0; i < 3; ++i) for (int k = 0; k < 4; ++k) m[i][k] = o[i][k];
    }
};
// The hands laid on a figure at a moment of a shot (server.cpp keeps them).
std::vector<Touch> touches(int shot, const std::string& who, float ms);
extern std::vector<Figure> town;                         // the people of the picture that comes, in the order of filmstage's list
extern float eye[3];                                      // the lens of that picture, metres of the set
const char* town_bone(int k);
int town_parent(int k);
constexpr int kTownBones = 30;

// Lara in the live level, as the game has her there: fifteen pieces behind her root, metres, y up, from her feet (lara.cpp).
bool lara_open(const std::wstring& data, const std::wstring& clips, std::string& why);
struct Hers { bool there = false; M34 bone[16]; trmod::acting::Pose face; };
void lara_things(float hour, bool there);                                  // tells the study's telephone where her hand and her ear are; there: she is in the picture
bool lara_home(const trmod::films::Shot& s, float ms, const trmod::films::Pose& at, const std::string& wears, Hers& out);
int lara_state(int move);                                                  // the state of one of the game's own moves of hers; -1: there is none
}
