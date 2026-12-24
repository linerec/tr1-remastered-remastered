// Her carriage (posture.h): hands stay, nothing jumps while it comes and goes, off is off.
//   posture_test [RIG.BIN OUT.BIN]      RIG.BIN: her bones and frames of clips; OUT.BIN: every frame before and after, to draw and to measure
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../src/posture_play.h"
#include "../src/posture_skin.h"

namespace trmod {
uint8_t* g_base = nullptr;
int cfg_int(const wchar_t*, const wchar_t*, int def) { return def; }
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, size_t(n), def); }
void log(const char*, ...) {}
bool bike_riding() { return false; }
}
using namespace trmod;
using posture::Joint;
using posture::Way;
using street::Mat;
using street::V;
namespace {
int bad = 0;
#define CHECK(x) do { if (!(x)) { ++bad; std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)
constexpr float kDeg = street::pi / 180;
Mat about(int axis, float deg) {
    const float c = std::cos(deg * kDeg), s = std::sin(deg * kDeg);
    if (axis == 0) return {{1, 0, 0}, {0, c, s}, {0, -s, c}};
    if (axis == 1) return {{c, 0, -s}, {0, 1, 0}, {s, 0, c}};
    return {{c, s, 0}, {-s, c, 0}, {0, 0, 1}};
}
const int up[15] = {-1, 0, 1, 2, 0, 4, 5, 0, 7, 8, 9, 7, 11, 12, 7};
// A dummy about her size.
const V bone[15] = {{0, 0, 0}, {-40, 20, 0}, {0, 185, 0}, {0, 190, 0}, {40, 20, 0}, {0, 185, 0}, {0, 190, 0}, {0, -50, 10}, {58, -142, -12}, {0, 98, 0}, {0, 100, 0}, {-58, -142, -12}, {0, 98, 0}, {0, 100, 0}, {0, -198, -22}};
struct Pose { Joint j[15]; };
// Arms as in life: ahead and out from hanging, and how far the elbow is bent; the other arm hangs.
Pose dummy(float ahead, float out, float elbow, float bow = 0, float yaw = 0, float other = 0) {
    Mat own[15];
    own[0] = about(1, yaw);
    own[7] = about(0, -bow);
    own[8] = about(2, -out) * about(0, ahead);
    own[9] = about(0, elbow);
    own[11] = about(2, 14) * about(0, other);
    own[12] = about(0, 12);
    Pose p;
    p.j[0] = {{0, -440, 0}, own[0]};
    for (int k = 1; k < 15; ++k) p.j[k] = {p.j[up[k]].p + p.j[up[k]].r * bone[k], p.j[up[k]].r * own[k]};
    return p;
}
float off(const Pose& a, const Pose& b) {                 // the farthest any point of her has gone: joints, and points a hand's breadth from them
    float far_ = 0;
    for (int k = 0; k < 15; ++k) for (const V q : {V{0, 0, 0}, V{0, 40, 0}, V{0, 0, 40}, V{40, 0, 0}}) far_ = (std::max)(far_, street::norm(a.j[k].p + a.j[k].r * q - b.j[k].p - b.j[k].r * q));
    return far_;
}
Pose laid(Pose p, const Way& w) { posture::lay(p.j, w); return p; }
bool sound(const Pose& a, const Pose& b) {                // limbs as long as they were, turns that are turns, legs untouched
    for (int k : {9, 10, 12, 13}) if (std::fabs(street::norm(a.j[k].p - a.j[k - 1].p) - street::norm(b.j[k].p - b.j[k - 1].p)) > .06f) return false;
    for (int k = 0; k < 15; ++k) {
        const Mat& r = b.j[k].r;
        if (std::fabs(street::dot(r.x, r.x) - 1) + std::fabs(street::dot(r.y, r.y) - 1) + std::fabs(street::dot(r.z, r.z) - 1) + std::fabs(street::dot(r.x, r.y)) + std::fabs(street::dot(r.y, r.z)) > 1e-4f) return false;
        if (street::dot(street::cross(r.x, r.y), r.z) < .99f) return false;
    }
    return !std::memcmp(a.j, b.j, 7 * sizeof(Joint));
}
}

int main(int argc, char** argv) {
    const Pose stand = dummy(3, 16, 14);
    // ---- off
    {
        Pose p = stand;
        CHECK(!posture::lay(p.j, {0, 1, 1, 1}) && !std::memcmp(&p, &stand, sizeof p));
        std::vector<uint8_t> item(::tr1::ITEM_STRIDE);
        for (size_t k = 0; k < item.size(); ++k) item[k] = uint8_t(k * 37);
        const auto was = item;
        posture::much() = 0;
        g_base = item.data();
        posture::lay(item.data(), true);
        CHECK(item == was);
        posture::much() = 1;
        CHECK(!posture::read(item.data(), p.j));            // what is no pose is left alone
        g_base = nullptr;
    }
    // ---- a pose goes into the item's matrices and comes out as it went in; only chest, arms and head are written
    {
        std::vector<uint8_t> item(::tr1::ITEM_STRIDE, 0);
        posture::write(item.data(), stand.j);
        int32_t* const m = reinterpret_cast<int32_t*>(item.data() + ::tr1::ITEM_JOINT_MATRICES);
        for (int k = 0; k < 7 * 12; ++k) CHECK(m[k] == 0);
        for (int k = 0; k < 7; ++k) m[12 * k] = m[12 * k + 5] = m[12 * k + 10] = 16384;
        Pose p{};
        CHECK(posture::read(item.data(), p.j));
        for (int k = 7; k < 15; ++k) CHECK(street::norm(p.j[k].p - stand.j[k].p) < .001f && street::norm(p.j[k].r.z - stand.j[k].r.z) < .001f && street::norm(p.j[k].r.x - stand.j[k].r.x) < .001f);
        std::vector<uint8_t> again = item;
        posture::write(again.data(), p.j);
        CHECK(again == item);
    }
    // ---- what it is for: the shoulders go back and apart, the head hardly; her look stays level; the hand hangs a little ahead
    {
        const Pose p = laid(stand, {1, 1, 1, 1});
        CHECK(sound(stand, p));
        for (int k : {8, 11}) CHECK(stand.j[k].p.z - p.j[k].p.z > 10 && std::fabs(stand.j[k].p.y - p.j[k].p.y) < 5);
        CHECK(p.j[8].p.x - p.j[11].p.x > stand.j[8].p.x - stand.j[11].p.x + 3);
        CHECK(stand.j[14].p.z - p.j[14].p.z < 12);
        CHECK(!std::memcmp(&stand.j[14].r, &p.j[14].r, sizeof(Mat)));
        for (int k : {8, 11}) { const float a = p.j[k + 2].p.z - p.j[k].p.z; CHECK(a > 0 && a < 30); }
        const Pose half = laid(stand, {1, 1, 1, .6f});
        CHECK(p.j[8].p.z < half.j[8].p.z && half.j[8].p.z < stand.j[8].p.z);
    }
    // ---- a hand on something stays to a third of a millimetre, wherever the arm is; its own turn, too
    for (float ahead = -40; ahead <= 170; ahead += 5) for (float out : {-20.f, 0.f, 20.f, 50.f, 90.f}) for (float elbow : {0.f, 5.f, 30.f, 80.f, 130.f}) for (float bow : {-10.f, 0.f, 25.f}) {
        const Pose a = dummy(ahead, out, elbow, bow), b = laid(a, {1, 0, 0, 1});
        CHECK(sound(a, b));
        for (int k : {10, 13}) CHECK(street::norm(a.j[k].p - b.j[k].p) < .15f && !std::memcmp(&a.j[k].r, &b.j[k].r, sizeof(Mat)));
        const Pose c = laid(a, {1, 1, 0, 1});              // free to go along: one that is up stays all the same, one that hangs goes no farther than a hand's breadth
        CHECK(sound(a, c));
        const float far_ = street::norm(a.j[10].p - c.j[10].p);
        CHECK(far_ < 16);
        const V arm = a.j[10].p - a.j[8].p;
        if (street::dot(arm, a.j[7].p - a.j[14].p) < .5f * street::norm(arm) * street::norm(a.j[7].p - a.j[14].p)) CHECK(far_ < .15f);
    }
    // ---- a hand at her head goes with it: at an ear, a brow, with a thing in it from farther off; a hand on a ledge beside it stays there
    {
        const auto wrist = [](const Pose& p, bool face) { return street::norm(p.j[10].p - p.j[14].p - p.j[14].r * posture::kMiddle * float(face)); };
        Pose ear = stand, far_ = stand;
        for (float a = 0; a < 120; a += 5) for (float e = 60; e < 150; e += 5) {
            const Pose p = dummy(a, 24, e);
            if (std::fabs(wrist(p, true) - 70) < std::fabs(wrist(ear, true) - 70)) ear = p;
            if (std::fabs(wrist(p, true) - 160) < std::fabs(wrist(far_, true) - 160)) far_ = p;
        }
        CHECK(wrist(ear, true) < 75 && wrist(far_, true) > 150 && wrist(far_, true) < 168);
        const auto with = [&](const Pose& p, float near_) { Way w{1, 1, 0, 1}; w.near_[0] = near_; return laid(p, w); };
        const auto apart = [](const Pose& a, const Pose& b) { return street::norm((b.j[10].p - b.j[14].p) - (a.j[10].p - a.j[14].p)); };
        CHECK(apart(ear, with(ear, posture::kTouches)) < .1f && apart(far_, with(far_, posture::kHolds)) < .1f && sound(ear, with(ear, posture::kTouches)));
        CHECK(apart(ear, with(ear, 0)) > 5 && street::norm(with(ear, 0).j[10].p - ear.j[10].p) < .1f && street::norm(with(far_, posture::kTouches).j[10].p - far_.j[10].p) < .1f);
        // the arm comes up to it and goes down again
        float worst = 0;
        for (const float near_ : {posture::kTouches, posture::kGestures, posture::kHolds}) {
            Pose a = dummy(0, 24, 5), b = with(a, near_);
            for (float t = .5f; t < 150; t += .5f) { const Pose c = dummy(t * .6f, 24, 5 + t * .9f), d = with(c, near_); worst = (std::max)(worst, off(b, d) - 2 * off(a, c)); a = c; b = d; }
        }
        CHECK(worst < 3);
    }
    // ---- it comes and goes without a jump, from nothing on
    for (const Pose& a : {stand, dummy(10, 18, 3), dummy(90, 0, 2), dummy(60, 10, 90), dummy(-25, 12, 30), dummy(20, 20, 4)}) for (const float stands : {0.f, 1.f}) for (const float loose : {0.f, 1.f}) {
        Pose was = a;
        for (int k = 1; k <= 200; ++k) {
            const Pose now = laid(a, {k / 200.f, loose, stands, 1});
            CHECK(off(now, was) < 1.5f);
            was = now;
        }
        was = laid(a, {1, 0, stands, 1});
        for (int k = 1; k <= 200; ++k) { const Pose now = laid(a, {1, k / 200.f, stands, 1}); CHECK(off(now, was) < 1.5f); was = now; }
        was = laid(a, {1, loose, 0, 1});
        for (int k = 1; k <= 200; ++k) { const Pose now = laid(a, {1, loose, k / 200.f, 1}); CHECK(off(now, was) < 1.5f); was = now; }
    }
    // ---- and while an arm goes up, she bends down or turns: never faster than twice the pose itself, and a little
    {
        float worst = 0;
        for (const float elbow : {4.f, 20.f, 90.f}) for (const Way& w : {Way{1, 1, 0, 1}, Way{1, 0, 0, 1}, Way{1, 1, 1, 1}}) {
            Pose a = dummy(-45, 10, elbow), b = laid(a, w);
            for (float t = -44.5f; t < 178; t += .5f) {
                const Pose c = dummy(t, 10, elbow), d = laid(c, w);
 worst = (std::max)(worst, off(b, d) - 2 * off(a, c));
                a = c; b = d;
            }
            a = dummy(5, 14, elbow, -20); b = laid(a, w);
            for (float t = -19.5f; t < 95; t += .5f) { const Pose c = dummy(5, 14, elbow, t), d = laid(c, w); worst = (std::max)(worst, off(b, d) - 2 * off(a, c)); a = c; b = d; }
        }
        std::printf("the most a point goes beyond twice the pose's own step: %.2f\n", worst);
        CHECK(worst < 3);
    }
    // ---- who is bent round herself does not open her chest
    CHECK(posture::open(dummy(0, 10, 10, -5).j) == 1 && posture::open(dummy(0, 10, 10, 22).j) > .99f && posture::open(dummy(0, 10, 10, 34).j) < .6f && posture::open(dummy(0, 10, 10, 46).j) == 0);
    // ---- no pose is special by where she looks
    {
        const Pose a = laid(dummy(20, 15, 25, 5, 0), {1, 1, 1, 1}), b = laid(dummy(20, 15, 25, 5, 130), {1, 1, 1, 1});
        const Mat t = about(1, 130);
        for (int k = 0; k < 15; ++k) CHECK(street::norm(t * a.j[k].p - b.j[k].p) < .02f);
    }
    // ---- the shoulders work: against the chest they go ahead with an arm that reaches, up with one that goes over her head, and back in the end
    {
        const auto at = [](const Pose& p, int k) { return street::V(p.j[7].r.inv() * (p.j[k].p - p.j[7].p)); };
        const V low = at(laid(dummy(2, 10, 14), {1, 1, 0, 1}), 8), out = at(laid(dummy(70, 5, 12), {1, 0, 0, 1}), 8), high = at(laid(dummy(150, 5, 60), {1, 0, 0, 1}), 8);
        CHECK(out.z > low.z + 6 && out.y < low.y - 5 && high.y < low.y - 8 && high.z > low.z - 1);
        CHECK(street::norm(posture::collar(street::unit(V{.15f, .98f, -.08f}))) < .3f);
        for (int i = 0; i < 2000; ++i) {                   // whatever it does, the law stays in bounds a body has
            const float t = i * .0031415f, h = 2.39996f * i;
            const V v = posture::collar({std::sin(t) * std::cos(h), std::cos(t), std::sin(t) * std::sin(h)});
            CHECK(std::fabs(v.x) < 8 && v.y > -40 && v.y < 4 && v.z > -14 && v.z < 21);
        }
    }
    // ---- the skin at her shoulders: what lies at the arm goes most of the way, what is far from it or in her middle stays, and no corner loses weight
    {
        posture::Corner c[5] = {{{60, -205, 0}, {}, 1, {7, 0, 0}, 0, {255, 0, 0}, 0}, {{-60, -175, 5}, {}, 1, {7, 0, 0}, 0, {255, 0, 0}, 0}, {{0, -190, 20}, {}, 1, {7, 0, 0}, 0, {255, 0, 0}, 0},
                                {{60, -150, 0}, {}, 1, {8, 0, 0}, 0, {255, 0, 0}, 0}, {{34, -210, 0}, {}, 1, {14, 7, 0}, 0, {55, 200, 0}, 0}};
        CHECK(posture::hers(c, 5) && posture::sew(c, 5, 30) == 3 && !posture::hers(c, 5));
        CHECK(c[0].bone[2] == 30 && c[0].weight[2] > 220 && c[0].weight[0] + c[0].weight[2] == 255 && c[1].bone[2] == 31 && c[1].weight[2] > 205 && c[2].weight[0] == 255 && c[3].weight[0] == 255);
        CHECK(c[4].weight[0] == 55 && c[4].weight[1] + c[4].weight[2] == 200 && c[4].weight[2] > 40);
        CHECK(posture::sew(c, 5, 30) == 0);                 // once
        const float pack[3] = {50, -200, -32}, strap[3] = {40, -212, 5};
        CHECK(posture::with_shoulder(pack, 0) == 0 && posture::with_shoulder(strap, 0) > .5f);      // the backpack stays whole, its strap goes along
        // what she has on her back: a bag with its pocket by themselves behind the chest; a strap before it, the shirt it touches nowhere, and an arm stay
        {
            const auto at = [](float x, float y, float z, uint8_t hangs_on) { return posture::Corner{{x, y, z}, {}, 1, {hangs_on, 0, 0}, 0, {255, 0, 0}, 0}; };
            std::vector<posture::Corner> b = {at(-40, -200, -30, 7), at(40, -200, -30, 7), at(0, -130, -80, 7),  at(40, -200, -30, 7), at(0, -130, -80, 7), at(45, -200, -28, 7),      // the bag: two triangles, joined by places only
                                              at(44, -170, -40, 7), at(56, -170, -40, 7), at(50, -140, -62, 7),                                                                     // a pocket
                                              at(20, -220, -40, 7), at(30, -220, 20, 7), at(30, -140, -40, 7),                                                                        // a strap
                                              at(-60, -200, -35, 7), at(60, -200, -35, 7), at(0, -20, 10, 0),                                                                         // the shirt
                                              at(-58, -190, -90, 8), at(-60, -100, -90, 8), at(-70, -190, -90, 8)};                                                                   // an arm held behind her
            const uint16_t t[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17};
            const int n = int(b.size());
            std::vector<posture::Corner> bare(b.begin() + 6, b.end());                                       // without a bag the pocket is a costume's clasp
            CHECK(posture::strap_on(bare.data(), n - 6, t, n - 6) == 0 && bare[0].bone[0] == 7);
            CHECK(posture::hers(b.data(), n) && posture::strap_on(b.data(), n, t, n) == 9);
            for (int i = 0; i < n; ++i) CHECK((b[size_t(i)].bone[0] == posture::kPack) == (i < 9) && b[size_t(i)].weight[0] == 255);
            CHECK(posture::strap_on(b.data(), n, t, n) == 0);                                                 // once
            CHECK(posture::room_for_pack(15) && posture::room_for_pack(29) && !posture::room_for_pack(30) && !posture::room_for_pack(0));      // her face has thirty and does not say so
            const float m[12] = {0, 0, 1, 100, 0, 1, 0, 200, -1, 0, 0, 300};                                 // a chest that has turned
            float on[12], off[12];
            posture::pack(m, true, on); posture::pack(m, false, off);
            CHECK(!memcmp(m, on, sizeof m) && off[0] == 0 && off[5] == 0 && off[10] == 0 && off[3] == 105 && off[7] == 15 && off[11] == 300);      // the chest's own; or all in one place within her
        }
        // chest turned and moved, the right shoulder 5 ahead of where the chest has it: the collarbone brings the joint there, and turns as the chest
        const Mat t = about(1, 30) * about(0, 12);
        const V at{10, -480, 7}, ball{posture::kBall[0][0], posture::kBall[0][1], posture::kBall[0][2]}, gone = at + t * ball + V{0, 0, 5};
        const auto rows = [](const Mat& m, V p, float* o) { const float r[12] = {m.x.x, m.y.x, m.z.x, p.x, m.x.y, m.y.y, m.z.y, p.y, m.x.z, m.y.z, m.z.z, p.z}; std::memcpy(o, r, sizeof r); };
        float chest[12], arm[2][12], out[2][12];
        const Mat lifted = about(0, 80);
        rows(t, at, chest); rows(lifted, gone - lifted * ball, arm[0]); std::memcpy(arm[1], chest, sizeof chest);
        const float* const arms[2] = {arm[0], arm[1]};
        float* const outs[2] = {out[0], out[1]};
        posture::collars(chest, arms, outs);
        const V got{out[0][0] * ball.x + out[0][1] * ball.y + out[0][2] * ball.z + out[0][3], out[0][4] * ball.x + out[0][5] * ball.y + out[0][6] * ball.z + out[0][7], out[0][8] * ball.x + out[0][9] * ball.y + out[0][10] * ball.z + out[0][11]};
        CHECK(street::norm(got - gone) < .01f && out[0][0] == chest[0] && out[0][6] == chest[6] && std::fabs(out[1][3] - chest[3]) < .001f);
    }
    CHECK(posture::cloth(1).far_ == 1 && posture::cloth(7).far_ < .5f && posture::cloth(20).name == posture::cloth("OUTFIT_TRX_EXPLORER_3").name && posture::cloth("").far_ == 1 && posture::cloth(44).name == posture::cloth("OUTFIT_TRX_ICE_3").name);
    if (argc > 2) {
        // int bones[15][4], int clips; each: char name[32], int frames, float body, loose, stands, cloth, hip, works, skin, near right and left, then street::Frame's 80 bytes a frame
        FILE *f = nullptr, *o = nullptr;
        if (fopen_s(&f, argv[1], "rb") || !f || fopen_s(&o, argv[2], "wb") || !o) { std::printf("FAIL: no file\n"); return 1; }
        int b[15][4], many = 0;
        std::fread(b, 4, 60, f); std::fread(&many, 4, 1, f);
        for (int c = 0; c < many; ++c) {
            char name[32]; int n = 0; Way w;
            std::fread(name, 1, 32, f); std::fread(&n, 4, 1, f); std::fread(&w, 4, 9, f);
            for (int i = 0; i < n; ++i) {
                street::Frame k{};
                std::fread(&k, 1, 80, f);
                Pose p;
                p.j[0] = {{float(k.root[0]), float(k.root[1]), float(k.root[2])}, street::decode(k.rot[0])};
                for (int j = 1; j < 15; ++j) { const Joint& on = p.j[up[j]]; p.j[j] = {on.p + on.r * V{float(b[j][1]), float(b[j][2]), float(b[j][3])}, on.r * street::decode(k.rot[j])}; }
                std::fwrite(&p, 1, sizeof p, o);
                p = laid(p, w);
                std::fwrite(&p, 1, sizeof p, o);
            }
        }
        std::fclose(f); std::fclose(o);
    }
    std::printf("%s: %d failed\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}
