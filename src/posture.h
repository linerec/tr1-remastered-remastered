// How she carries herself: chest open, shoulders back, the arms hanging from there. Laid over a finished pose, whoever made it, on the
// places and turns of her fifteen pieces (x to her right, y down, z ahead; 434 units are a metre). No game's memory here; posture_play.h
// lays it over the pose the engine has just made, film_gl.cpp over the one of a film's own set.
//
// Her figure has no collarbones: the shoulder joints are fixed points of the chest, so no turn of a joint can draw a shoulder back, and
// what the clips' own skeletons did with their collarbones is lost on the way to her. Measured, always at her own size (hip joints to head
// joint), the shoulders against the line from the hip joints to the ear holes, plus is ahead:
//     the game's stand -.6 cm, stage.poise -.6, stage.stride -.5
//     a captured actress who stands, nine takes: -3.5 to -4.7, the middle one -4.4; Kimodo's skeleton, standing -3.2 to -5.9, walking -4.4
// Her shoulder joints are 26.7 cm apart (34.1 and 30.6), and 19.7 cm under the ear holes (22.5 and 24). A hand that hangs is .08 of an
// arm's length ahead of its shoulder, the arm stretched to .985 of its length; in stage.poise it was .22, in the game's stand -.05. (Hers
// is stretched to .993, an elbow of 14 degrees: with more she seems about to draw.)
// In every one of the outfits the arm is a piece for itself, with no corner in common with the chest. So it may move only as far as its
// round end still covers what lies behind it: kBack, kOut and kDown are what looked whole in all the outfits, not the whole of the
// way: with the chest's turn her shoulders come 3 cm back and 1 cm apart, -2 cm against that line. Sleeves cover less than bare
// shoulders do: kClothes. With the skin that goes along (posture_skin.h) sleeves are as free as bare shoulders, and an arm that reaches
// up or ahead takes its shoulder as far as people's go.
// That is the ground of all she does. From there the shoulders work: they go with the arms as collarbones take them (collar()), and a hand
// that holds or touches something stays where it is.
#pragma once
#include <string>
#include "street_ragdoll.h"

namespace trmod { namespace posture {
using street::Mat;
using street::V;

constexpr float kTurn = 4.f * street::pi / 180;            // the chest, back about its joint at the waist
constexpr float kBack = 4.5f, kOut = 2, kDown = 1;         // the shoulders, in the chest's own axes
constexpr float kNeck = 3;                                 // the head's joint, ahead: it goes back with the chest, not as far
constexpr float kAhead = .08f, kSide = .15f, kHangs = .993f, kHang = .8f;            // a hand that hangs, and how much of the way there it goes
constexpr float kUp = 14, kAhead_ = 12;                    // how far a shoulder may go up and ahead before one sees behind the arm's round end

// A hand at her head goes where the head goes: to an ear, a brow, the eyes behind glasses. Told by how far the wrist is from the middle of the
// head, all of it within two thirds. kTouches: any hand (17 to 26 cm); kGestures: in moves of ours, in all of which a hand so near means the
// head (24 to 31 cm: a chin, a telephone); kHolds: with a thing in it, a receiver, a flask before her eyes.
constexpr float kTouches = 113, kGestures = 195, kHolds = 252;
constexpr V kMiddle{0, -45, 8};                            // of the head, from its joint

constexpr float kHolster = 66, kHand = 11;                 // its outer side from the thigh's joint, and half a hand with the air beside it

struct Joint { V p; Mat r; };
enum { ThighL = 1, ThighR = 4, Chest = 7, ArmR = 8, ArmL = 11, Head = 14, Pieces = 15 };       // an arm is three pieces: upper arm, forearm, hand

// What the one who knows says: each 0 to 1.
struct Way {
    float body = 1;                                        // the open chest and the shoulders that go with it
    float loose = 1;                                       // hands that hang may go along with the shoulders; 0: they stay to the hair, wherever they are
    float stands = 0;                                      // she stands and does nothing: hanging hands go to where hands hang
    float cloth = 1;                                       // how far these clothes let a shoulder go
    float hip = 0;                                         // how far out from the thigh's joint a holster reaches, 0 none
    float works = 1;                                       // the shoulders go with the arms
    float skin = 0;                                        // the skin at her shoulders goes with them (posture_skin.h): then they may go farther
    float near_[2] = {0, 0};                               // right and left: from how near a hand goes with the head; 0: it holds on to something else
};

inline float soft(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
inline float cosine(V a, V b) { const float n = street::norm(a) * street::norm(b); return n > 1e-3f ? street::dot(a, b) / n : 1; }

// Bare shoulders and armholes: all of it. Sleeves, armour and jackets, whose round end is dark: less. In the order of both games' lists,
// OUTFIT_TR1_CLASSIC the first; from GREEK on each has three colours.
struct Cloth { const char* name; float far_; bool bare = false; };        // bare: no holsters at her thighs
constexpr Cloth kClothes[] = {{"TR1_CLASSIC", 1}, {"TR1_GYM", 1, true}, {"TR2_CLASSIC", 1}, {"TR2_GYM", 1, true}, {"TR2_SWIM", .6f}, {"TR2_TIBET", .6f}, {"TR2_HOME", .4f, true},
    {"TR3_GYM", 1}, {"TR3_NEVADA", 1}, {"TR3_COAST", 1}, {"TR3_CATSUIT", .6f}, {"TR3_ANTARC", .6f}, {"TR1_BLOODY", 1}, {"TR2_VEGAS", .6f},
    {"GREEK", .6f}, {"EXPLORER", .6f}, {"ATLANTEAN", .6f}, {"VENICE", .6f}, {"WETSUIT", .8f}, {"DRAGON", .6f}, {"RUNNER", 1}, {"AREA51", .6f}, {"BIKER", .6f}, {"ICE", .6f}};
inline Cloth cloth(int number) {                           // 1 to 44
    const int k = number <= 14 ? number - 1 : 14 + (number - 15) / 3;
    return k >= 0 && k < int(sizeof kClothes / sizeof *kClothes) ? kClothes[k] : Cloth{"", .6f};
}
inline Cloth cloth(const std::string& outfit) {            // the file: OUTFIT_TR1_CLASSIC; none: that one
    for (const Cloth& c : kClothes) if (outfit.find(c.name) != std::string::npos) return c;
    return outfit.empty() ? kClothes[0] : Cloth{"", .6f};
}
inline void dress(Way& w, const Cloth& c) { w.cloth = c.far_; w.hip = c.bare ? 0 : kHolster; }

inline Mat square(const Mat& m) {
    const V z = street::unit(m.z, {0, 0, 1}), x = street::unit(street::cross(m.y, z), {1, 0, 0});
    return {x, street::cross(z, x), z};
}
inline Mat spin(V k, float a) {                            // about a unit axis
    const float c = std::cos(a), s = std::sin(a);
    const auto turned = [&](V p) { return p * c + street::cross(k, p) * s + k * (street::dot(k, p) * (1 - c)); };
    return {turned({1, 0, 0}), turned({0, 1, 0}), turned({0, 0, 1})};
}
inline float between(V from, V to, V axis) {               // how far one lies round the axis from the other
    from = from - axis * street::dot(from, axis);
    to = to - axis * street::dot(to, axis);
    return std::atan2(street::dot(street::cross(from, to), axis), street::dot(from, to));
}
// One arm after its shoulder has gone from `was` to `now`: the elbow keeps its side, and its bend as far as the hand allows.
inline void arm(Joint* a, V was, V now, V hand, V behind, float along) {
    const V elbow = a[1].p, wrist = a[2].p, upper = elbow - was, lower = wrist - elbow;
    const float l1 = street::norm(upper), l2 = street::norm(lower);
    V way = hand - now;
    float d = street::norm(way);
    if (l1 < 2 || l2 < 2 || d < 2) return;
    way = way * (1 / d);
    d = (std::fmin)(d, (std::fmin)((std::fmax)((l1 + l2) * .9995f, street::norm(wrist - was)), (l1 + l2) * .99999f));
    d = (std::fmax)(d, std::fabs(l1 - l2) + .1f);
    const V old = street::unit(wrist - was, way);
    V side = upper - old * street::dot(old, upper) + behind;
    side = street::unit(side - way * street::dot(side, way), street::unit(behind - way * street::dot(behind, way)));
    side = street::unit(side - way * street::dot(side, way));             // (of a straight arm so little is left that it is no longer square)
    const float x = (l1 * l1 - l2 * l2 + d * d) / (2 * d), y = std::sqrt((std::fmax)(0.f, l1 * l1 - x * x));
    const V bend = now + way * x + side * y, end = now + way * d;
    const Mat first = street::swing(upper, bend - now), second = street::swing(lower, end - bend);
    a[0] = {now, first * a[0].r};
    a[1] = {bend, second * a[1].r};
    a[2].p = end;
    if (along <= 0) return;
    // A hand that hangs goes on in line with its forearm, and both turn about themselves so far that the elbow bends in its own plane, about
    // a piece's x: these arms were all but straight, there was no plane yet. The forearm follows the hand half way.
    using namespace street::blend_detail;
    a[2].r = quatToMat(slerpQuat({1, 0, 0, 0}, matToQuat(second), along)) * a[2].r;
    const V u = street::unit(bend - now), f = street::unit(end - bend);
    a[2].r = quatToMat(slerpQuat({1, 0, 0, 0}, matToQuat(street::swing(a[2].r.y, f)), .75f * along)) * a[2].r;        // (the game's stand holds the fingers off, as before a draw)
    V hinge = street::cross(u, f);
    const float bent = street::norm(hinge);
    if (bent < .02f) return;
    hinge = hinge * (1 / bent);
    const float sure = along * soft((bent - .1f) / .15f);
    a[0].r = spin(u, between(a[0].r.x, hinge, u) * sure) * a[0].r;
    a[1].r = spin(f, (between(a[1].r.x, hinge, f) + .5f * between(hinge, a[2].r.x, f)) * sure) * a[1].r;
}

inline bool& skins() { static bool s = true; return s; }   // [lara] skin in trr.ini
inline bool& sewn() { static bool s = false; return s; }   // an outfit with its skin on her shoulders has been loaded (posture_skin.cpp)
inline float& much() { static float m = 1; return m; }      // [lara] upright in trr.ini: 0 as the game has her, 1 as it is meant

// Where the shoulder goes with the arm, as a collarbone takes it: by the way the upper arm points in the chest's own axes, x out from her
// side, y down, z ahead. Units, out down ahead, against an arm that hangs. One law of the third order over the sphere, fitted to 390,000
// arms: 1,934 free takes of Kimodo's (its skeleton has collarbones) and 471 captured ones, each source with a middle of its own; what it
// leaves is 1.5, 4.5 and 5 units. 45 degrees ahead: 10 ahead, 6 up; level ahead 11 and 19; straight up 8 and 22; behind her 6 up.
constexpr float kCollar[15][3] = {{2.40f, 1.05f, .52f}, {1.22f, 13.35f, -5.28f}, {1.78f, 4.99f, 5.40f}, {2.07f, 1.46f, 3.81f}, {-.80f, -.06f, 1.88f}, {-.91f, 1.95f, -2.84f},
    {.11f, -2.19f, 1.69f}, {-.16f, -5.14f, 2.72f}, {-.55f, .81f, -2.60f}, {-.84f, -.72f, -1.35f}, {.93f, 1.69f, .97f}, {-.20f, .98f, -2.90f}, {.05f, 2.47f, -1.39f},
    {.78f, 3.46f, 2.90f}, {-.92f, 1.42f, -4.67f}};
constexpr float kHanging[3] = {1.87f, 17.41f, -6.20f};
inline V collar(V u) {
    const float x = u.x, y = u.y, z = u.z;
    const float b[15] = {x, y, z, x * y, y * z, x * z, x * x - y * y, 3 * z * z - 1, y * (3 * x * x - y * y), x * y * z, y * (5 * z * z - 1), z * (5 * z * z - 3), x * (5 * z * z - 1),
        z * (x * x - y * y), x * (x * x - 3 * y * y)};
    float o[3] = {-kHanging[0], -kHanging[1], -kHanging[2]};
    for (int i = 0; i < 15; ++i) for (int k = 0; k < 3; ++k) o[k] += b[i] * kCollar[i][k];
    return {o[0], o[1], o[2]};
}
// Softly held between two bounds, the one below 0, the other above.
inline float held(float v, float least, float most) { return v < 0 ? least * std::tanh(v / least) : most * std::tanh(v / most); }
inline float apart(float l1, float l2, float bend) { return std::sqrt((std::fmax)(1.f, l1 * l1 + l2 * l2 + 2 * l1 * l2 * std::cos(bend))); }

// A body that is bent round itself, in a crouch, before a blow, in fright, does not open its chest: how much is left of it, by how far the
// chest is bent ahead against the hips (upright 5 degrees back, running up to 24 ahead, on a bicycle 30; from 44 on nothing).
inline float open(const Joint* j) {
    const V up{-j[Chest].r.y.x, -j[Chest].r.y.y, -j[Chest].r.y.z};
    const float ahead = std::atan2(street::dot(up, j[0].r.z), -street::dot(up, j[0].r.y));
    return 1 - soft((ahead - .42f) / .35f);
}

// False: nothing has been touched.
inline bool lay(Joint* j, const Way& w) {
    if (!(w.body > .001f)) return false;
    const V spine = j[Chest].p - j[Head].p;                // down her back
    // Between two of its frames the engine mixes the matrices themselves, so they may be shorter than turns are: the axes are made square,
    // and what is written is the engine's own, turned on.
    const Mat chest = square(j[Chest].r), back = chest.inv();
    const float c = std::cos(kTurn * w.body), s = std::sin(kTurn * w.body);
    const Mat r = chest * Mat{{1, 0, 0}, {0, c, s}, {0, -s, c}}, in = r.inv();
    const V ahead = street::unit({r.z.x, 0, r.z.z}, {0, 0, 1}), right{ahead.z, 0, -ahead.x};
    const V head = j[Chest].p + r * (back * (j[Head].p - j[Chest].p) + V{0, 0, kNeck * w.body}), nod = head - j[Head].p, face = j[Head].p + j[Head].r * kMiddle;
    for (int k = 0; k < 2; ++k) {
        Joint* const a = j + (k ? ArmL : ArmR);
        const float side = k ? -1.f : 1.f;
        const V was = a[0].p, hand = a[2].p, upper = a[1].p - was;
        const float l1 = street::norm(upper), l2 = street::norm(hand - a[1].p), len = l1 + l2, reach = street::norm(hand - was);
        if (l1 < 2 || l2 < 2) continue;
        const V kept = hand + nod * (w.near_[k] > 0 ? 1 - soft(3 * street::norm(hand - face) / w.near_[k] - 2) : 0);
        const float hangs = w.loose * soft((cosine(hand - was, spine) - .5f) / .35f) * soft((reach / len - .75f) / .15f);
        // How much of a hand goes to where hands hang: as long as the arm is still about where it hung, one that sets out to swing is not
        // held back.
        const float rest = w.stands * kHang * (std::fmin)(1.f, w.body * 1.25f) * (1 - soft((std::fabs(street::dot(hand - was, ahead)) / len - .24f) / .16f));
        // Her carriage, and what the arm does to the shoulder (nothing, where it will hang in the end).
        V u = in * (upper * (1 / l1));
        u.x *= side;
        const V by = collar(u) * (w.works * (std::fmin)(1.f, 2 * w.body) * (1 - rest * hangs));
        const float far_ = w.cloth + (1 - w.cloth) * w.skin;
        const V at{held(kOut * w.body * far_ + by.x, -4, 5), held(kDown * w.body * far_ + by.y, -kUp - 10 * w.skin, 4), held(-kBack * w.body * far_ + by.z, -8, kAhead_ + 5 * w.skin)};
        const V rest_ = back * (was - j[Chest].p);
        const auto place = [&](V q) { return j[Chest].p + r * (rest_ + V{side * q.x, q.y, q.z}); };
        V now = place(at);
        // A hand that stays: the shoulder comes no nearer to it and goes no farther from it than twelve degrees of the elbow make.
        if (hangs < 1) {
            const float bend = std::acos((std::fmin)(1.f, (std::fmax)(-1.f, (reach * reach - l1 * l1 - l2 * l2) / (2 * l1 * l2))));
            const float least = apart(l1, l2, (std::fmin)(bend + .21f, 3.f)), most = (std::fmax)(reach, apart(l1, l2, (std::fmax)(bend - .21f, .2f)));
            const V way = kept - now;
            const float d = street::norm(way), to = (std::fmin)((std::fmax)(d, least), most);
            if (d > 1) now = now + way * ((1 - to / d) * (1 - hangs));
        }
        V goal = kept;
        if (hangs > 0) {                                   // as bent as it was, towards where it was
            V low = now + street::unit(hand - now, spine) * reach;
            if (rest > 0) {
                const float x = side * kSide * len, z = kAhead * len, l = kHangs * len;
                const V hung = now + right * x + ahead * z + V{0, std::sqrt((std::fmax)(1.f, l * l - x * x - z * z)), 0};
                low = low + (hung - low) * rest;
                if (w.hip > 0) {                           // beside the holster, not in it: the middle of the hand, seen from her thigh
                    const Joint& thigh = j[k ? ThighL : ThighR];
                    const V hand_ = low + street::unit(low - now, {0, 1, 0}) * 34 - thigh.p;
                    const float out_ = (w.hip + kHand - side * street::dot(thigh.r.x, hand_)) * (1 - soft((std::fabs(street::dot(thigh.r.z, hand_) + 3) - 30) / 24));
                    if (out_ > 0) {                        // out, and as bent as before
                        const V arm_ = low - now, out = arm_ + right * (side * out_ * w.stands);
                        const float level = out.x * out.x + out.z * out.z, all = street::dot(arm_, arm_);
                        if (level < all) low = now + V{out.x, std::sqrt(all - level), out.z};
                    }
                }
            }
            goal = goal + (low - goal) * hangs;
        }
        // The elbow of an arm that hangs lies behind and a little in: the forearm goes out past the holster from there.
        arm(a, was, now, goal, (ahead * -.9f + right * (-.43f * side)) * (w.body + 14 * rest * hangs), rest * hangs);
    }
    j[Head].p = head;
    j[Chest].r = r * back * j[Chest].r;
    return true;
}
} }  // namespace trmod::posture
