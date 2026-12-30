// The weight of the look (gaze.h): nothing lost, nothing added, no overshoot, her neck before the lens and never past what a neck does.
#include <cstdio>
#include <cstdlib>
#include "../src/gaze_pose.h"
using namespace trmod::gaze;
static int bad = 0;
static void check(bool ok, const char* what, double v = 0) { if (!ok) { printf("FAILED: %s (%g)\n", what, v); ++bad; } }
int main() {
    for (double w : {0., .25, .5, 1.}) {                     // a turn of the hand, then stillness
        Look l; double asked = 0; int given = 0, back = 0, first = 0, most = 0, settled = -1;
        for (int t = 0; t < 60; ++t) { const double d = t < 6 ? 900 : 0; asked += d * (w < .01 ? 1 : gain(w)); const int m = l.step(d, w); if (!t) first = m; if (m < 0) ++back; most = (std::max)(most, m); given += m; if (settled < 0 && t >= 6 && std::fabs(asked - given) < deg(.5)) settled = t - 5; }
        check(std::fabs(asked - given) <= 1, "the view ends where the hand put it", asked - given); check(back == 0, "it never swings back", back);
        check(w < .01 ? first == 900 : first < 900 * gain(w) && first > 900 * .05, "it sets off softly, and at once", first); check(settled >= 0 && settled <= 1 + 30 * 3.6 * behind(w), "it comes to rest soon", settled);
        printf("weight %.2f: first tick %d of 900, at rest %d ticks after the hand\n", w, first, settled);
    }
    { Look l; long sum = 0; for (int t = 0; t < 3000; ++t) sum += l.step(1, .5); check(std::labs(sum - long(3000 * gain(.5))) < 4, "the slowest turn is not lost", double(sum)); }
    { Look l; int s = 0; for (int t = 0; t < 40; ++t) s += l.step(t < 4 ? 500 : 0, t < 5 ? .5 : 0.); check(std::abs(s - int(2000 * gain(.5))) <= 1, "a gun drawn in the middle of a turn loses nothing", s); }
    {                                                         // her head goes before the lens
        Look l; Neck n; double hand = 0, view = 0, lead = 0; for (int t = 0; t < 30; ++t) n.step(0, 0, deg(74), 1);
        for (int t = 0; t < 12; ++t) { hand += t < 8 ? deg(5) * gain(.5) : 0; view += l.step(t < 8 ? deg(5) : 0, .5); n.step(view + l.owed, 0, deg(74), 1); if (t > 0 && t < 8) lead += (n.out[0] + n.out[2] - view) / 7; }
        check(lead > deg(1), "her head is ahead of the lens", lead * 360 / 65536); check(std::fabs(n.out[0] + n.out[2] - hand) < deg(1.5), "and ends where it looks", (n.out[0] + n.out[2] - hand) * 360 / 65536); printf("her head is %.1f degrees ahead\n", lead * 360 / 65536);
    }
    {
        Neck n; int most = 0, step_ = 0, last = 0; for (int t = 0; t < 400; ++t) { n.step(deg(t * 3), deg(40), deg(74), 1); const int all = n.out[0] + n.out[2]; most = (std::max)(most, std::abs(all)); step_ = (std::max)(step_, std::abs(all - last)); last = all; }
        check(most <= deg(75), "no farther than a neck goes", most * 360. / 65536); check(step_ <= deg(16), "and never a jerk", step_ * 360. / 65536);
        for (int t = 0; t < 60; ++t) n.step(deg(180), 0, deg(74), 1); check(std::abs(n.out[0]) < deg(1), "what is behind her is not looked at", n.out[0]);
    }
    {
        Trail r; double p[3] = {}, o[3]; for (int t = 0; t < 60; ++t) { p[0] += 47; r.step(p, .07, 118, kTick, o); } const double lag = p[0] - o[0];
        check(lag > 60 && lag < 119, "she runs a hand's breadth ahead", lag); for (int t = 0; t < 20; ++t) { const double w = o[0]; r.step(p, .07, 118, kTick, o); check(o[0] >= w - .001 && o[0] <= p[0] + .001, "it settles without a swing", o[0] - p[0]); }
        check(std::fabs(o[0] - p[0]) < 1, "at her", o[0] - p[0]); p[0] += 5000; r.step(p, .07, 118, kTick, o); check(o[0] == p[0], "a warp is a warp"); r.step(p, .07, 118, 0, o); check(o[0] == p[0], "no time, no way");
    }
    {                                                         // her pose: chest a little, head the rest, everything keeps its length
        using namespace trmod; using street::V; posture::Joint j[posture::Pieces]; j[posture::Chest].p = {0, -430, 0}; j[posture::Head].p = {0, -640, 6}; j[posture::ArmR].p = {58, -600, 0}; j[posture::ArmR + 2].p = {70, -330, 30};
        const float t[4] = {float(deg(30) * 6.2831853 / kTurn), .2f, .2f, 0}; const V hand = j[posture::ArmR + 2].p - j[posture::ArmR].p; gaze::lay(j, t);
        const V face = j[posture::Head].r.z; check(face.x > .5f && face.z > 0, "right is right", face.x); check(face.y < -.15f && face.y > -.25f, "up is up", face.y);
        check(std::fabs(street::norm(j[posture::ArmR + 2].p - j[posture::ArmR].p) - street::norm(hand)) < .01f, "her arm is as long as before"); check(j[posture::ArmR].p.z < 0, "her right shoulder goes back when she turns right", j[posture::ArmR].p.z);
        check(std::fabs(street::norm(face) - 1) < 1e-4f && std::fabs(street::dot(j[posture::Head].r.x, j[posture::Head].r.y)) < 1e-4f, "a turn is a turn");
    }
    printf(bad ? "%d FAILED\n" : "gaze: all good\n", bad); return bad != 0;
}
