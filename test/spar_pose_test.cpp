// The fists up (src/spar_pose.h): no bone changes its length, every turn stays a turn, the fists stand under her eyes, the boots on the
// ground, no knee out like a frog's; and what a blow hits is where its own keys have it.
#include <cstdio>
#include "../src/spar_pose.h"
#include "../src/grace_legs.h"
using namespace trmod;
using posture::Joint; using street::V;
static int bad = 0;
static void check(bool ok, const char* what, double v = 0) { if (!ok) { ++bad; printf("FAILED %s (%.3f)\n", what, v); } }
static void stand(Joint* j) {                                                      // the level's own sizes, arms and legs a little bent
    const V p[15] = {{0, -400, 0}, {-36, -384, 0}, {-38, -205, 14}, {-40, -55, 0}, {36, -384, 0}, {38, -205, 14}, {40, -55, 0}, {0, -430, 0},
        {58, -600, 0}, {64, -488, -8}, {66, -392, 8}, {-58, -600, 0}, {-64, -488, -8}, {-66, -392, 8}, {0, -640, 6}};
    for (int i = 0; i < 15; ++i) { j[i] = Joint{}; j[i].p = p[i]; j[i].r = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; }
}
int main() {
    const int bone[][2] = {{0, 1}, {1, 2}, {2, 3}, {0, 4}, {4, 5}, {5, 6}, {0, 7}, {8, 9}, {9, 10}, {11, 12}, {12, 13}, {7, 14}};
    Joint base[15]; stand(base);
    for (int move = spar::Raise; move < spar::Count; ++move) {
        spar::Shown s; if (move != spar::Raise) s.legs = s.chest = s.hand[0] = s.hand[1] = 1;
        V last[15]; double jerk = 0;
        for (int t = 0; t < spar::length[move]; ++t) {
            Joint j[15]; stand(j); spar::follow(s, spar::Move(move), t); spar::lay(j, s, {0, 0, 1});
            for (const auto& b : bone) { const float d = street::norm(j[b[1]].p - j[b[0]].p), was = street::norm(base[b[1]].p - base[b[0]].p); check(std::fabs(d - was) < .6f, "a bone keeps its length", d - was); }
            for (const Joint& i : j) check(std::fabs(street::norm(i.r.x) - 1) < .01f && std::fabs(street::dot(i.r.x, i.r.y)) < .01f && street::dot(street::cross(i.r.x, i.r.y), i.r.z) > .98f, "a turn is a turn");
            check(grace::legs(j).frog <= grace::kFrog, spar::names[move], grace::legs(j).frog);
            for (int k = 0; k < 15; ++k) { if (t) jerk = (std::max)(jerk, double(street::norm(j[k].p - last[k]))); last[k] = j[k].p; }
            if (move == spar::Guard) {
                for (int h : {posture::ArmR, posture::ArmL}) { const V fist = j[h + 2].p + j[h + 2].r.y * 40, eyes = j[posture::Head].p + j[posture::Head].r * V{0, -50, 40}; check(fist.y > eyes.y + 8 && fist.y < j[posture::Head].p.y + 40, "the fists between chin and eyes", fist.y - eyes.y); check(fist.z > j[posture::Head].p.z + 40, "before her face", fist.z); }
                for (int f : {3, 6}) check(std::fabs((j[f].p + j[f].r.y * 55 + j[f].r.z * 40).y) < 1, "the boots on the ground", (j[f].p + j[f].r.y * 55 + j[f].r.z * 40).y);
            }
            if (t == spar::contact[move]) {                                         // the fist or the boot that hits
                const int k = move == spar::Kick ? 6 : move == spar::Right || move == spar::SlapRight ? 10 : 13;
                check(street::norm(j[k].p - base[k].p) < 14, "a blow lands where its keys have it", street::norm(j[k].p - base[k].p));
            }
        }
        check(jerk < 125, "nothing jumps", jerk);
    }
    spar::Shown s; s.legs = s.chest = s.hand[0] = s.hand[1] = 1; int n = 0; while (spar::any(s) && n < 40) { spar::follow(s, spar::Rest, 0); ++n; } check(n <= 9, "and it is over", n);
    Joint j[15]; stand(j); spar::lay(j, s, {0, 0, 1}); double most = 0; for (int k = 0; k < 15; ++k) most = (std::max)(most, double(street::norm(j[k].p - base[k].p))); check(most < .5, "without it nothing is touched", most);
    printf(bad ? "%d FAILED\n" : "spar pose: all good\n", bad); return bad != 0;
}
