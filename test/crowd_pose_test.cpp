// Lara's hand and shoulders over her own walk and run (crowd_pose.h): does the palm get to its place, and what is the rest of her doing?
//   crowd_pose_test [RIG.BIN [OUT.TXT]]      RIG.BIN: her bones, the frames of her gaits, clips of the pose bank (jobs: crowd_rig.py)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../src/home_motion.h"
#include "../src/crowd_pose.h"

using namespace trmod;
namespace {
int bad = 0;
#define CHECK(x) do { if (!(x)) { ++bad; std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)
city::CrowdPose now;
}
namespace trmod { namespace city { const CrowdPose& crowd_pose() { return now; } } }

int main(int argc, char** argv) {
    // What needs no file: a turn of the chest goes to her left when the right shoulder leads.
    {
        const street::Mat m = street::decode(crowdpose::turned(0, .5f));
        CHECK(std::fabs(m.z.x - std::sin(.5f)) < .01f && std::fabs(m.z.z - std::cos(.5f)) < .01f);
    }
    if (argc < 2) { std::printf("%s: %d failed (no rig given)\n", bad ? "FAIL" : "ALL PASS", bad); return bad != 0; }
    FILE* f = nullptr;
    if (fopen_s(&f, argv[1], "rb") || !f) { std::printf("FAIL: no rig\n"); return 1; }
    int many = 0;
    std::fread(&many, 4, 1, f);
    street::Rig rig{};
    rig.n = 15;
    for (int j = 0; j < 15; ++j) { int b[4]; std::fread(b, 4, 4, f); rig.bones[j] = {int16_t((std::max)(b[0], 0)), int16_t(b[1]), int16_t(b[2]), int16_t(b[3])}; }
    for (int j = 1; j <= 6; ++j) rig.joint[j] = uint8_t(j);
    for (int j = 7; j <= 12; ++j) rig.joint[j] = uint8_t(j + 1);
    rig.joint[13] = 14;
    std::map<std::string, std::vector<street::Frame>> gait;
    for (int i = 0; i < many; ++i) {
        char name[33] = {};
        int n = 0;
        std::fread(name, 1, 32, f); std::fread(&n, 4, 1, f);
        std::vector<street::Frame> all(static_cast<size_t>(n));
        for (auto& k : all) { std::memset(&k, 0, sizeof k); std::fread(&k, 1, 80, f); k.n = 15; }
        if (std::string(name) == "run" || std::string(name) == "walk") gait[name] = all;
        else { auto& c = poses::bank().clips[name][0]; c.frames = all; c.loop = std::string(name).find("slip") != std::string::npos; }
    }
    std::fclose(f);
    FILE* out = nullptr;
    if (argc > 2) fopen_s(&out, argv[2], "w");
    for (const bool runs : {false, true}) for (const int side : {0, 1}) for (const float beside : {.30f, .42f, .48f}) {
        crowdpose::Layer layer;
        crowd::Lara her;
        const auto& keys = gait[runs ? "run" : "walk"];
        const float speed = runs ? 47.f : 15.f, cycle = runs ? 22.f : 36.f, start = 7;
        const float s = side ? -1.f : 1.f;
        crowd::Body he = crowd::grown(s * beside * crowd::kM, 3 * crowd::kM, .4f);     // back or shoulder towards her
        he.who = 1;
        float x = 0, z = 0, worst = 0, jump = 0, on = 0;
        street::V was{};
        for (int k = 0; k < (runs ? 40 : 130); ++k) {
            crowd::Going g; g.x0 = x; g.z0 = z; g.x1 = x; g.z1 = z + speed;
            crowd::Outcome o;
            her.step(g, &he, 1, crowd::Way(), 1 / 30.f, o);
            for (int q = 0; q < o.n; ++q) { he.x += o.push[q].dx / 30; he.z += o.push[q].dz / 30; }
            x = o.x; z = o.z;
            now = {};
            now.shape = her.shape();
            now.on = true;
            for (auto& h : now.shape.hand) h.y = -h.y;
            const float key = std::fmod(start + float(k), cycle);
            const int at = runs ? int(key) : int(key) / 2;
            street::Frame p = keys[size_t(at)], plain = p;
            const street::Pose root{x, 0, z, 0};
            layer.lay(p, rig, root, runs ? 0 : 1, key);
            const crowd::Hand& h = now.shape.hand[side];
            const street::V wrist = motionkit::joint(p, rig, 9 + 3 * side), elbow = motionkit::joint(p, rig, 8 + 3 * side);
            if (k == 0) for (const auto& q : crowd_clips::kHands) CHECK(poses::bank().find(0, q.name) != nullptr);
            const street::V fore = wrist - elbow, palm = wrist + fore * (30 / (std::max)(1.f, street::norm(fore)));
            if (h.on) { const street::V want = motion::local(root, {h.x, h.y, h.z}); worst = (std::max)(worst, street::norm(want - palm)); on += 1; }
            if (k) jump = (std::max)(jump, street::norm(palm - was));
            was = palm;
            if (out && beside == .42f) {
                std::fprintf(out, "F %d %d %d %.0f %.0f %.0f %.0f %.2f %.2f", int(runs), side, k, x, z, he.x, he.z, he.yaw, h.w);
                for (int j = 0; j <= 13; ++j) { const auto v = motionkit::joint(p, rig, j); std::fprintf(out, " %.0f %.0f %.0f", v.x, v.y, v.z); }
                for (int j = 0; j <= 13; ++j) { const auto v = motionkit::joint(plain, rig, j); std::fprintf(out, " %.0f %.0f %.0f", v.x, v.y, v.z); }
                std::fprintf(out, "\n");
            }
        }
        std::printf("%s, %s hand, he stands %.2f m aside: on him %.2f s, the palm is never further from its place than %.0f mm, quickest move %.0f mm a step, he moved %.2f m\n", runs ? "running" : "walking", side ? "left" : "right", beside,
                    on / 30, worst / .434f, jump / .434f, std::hypot(he.x - s * beside * crowd::kM, he.z - 3 * crowd::kM) / crowd::kM);
        CHECK(on > (runs ? 1 : 8) || (runs && beside < .35f));
        CHECK(worst < 45 * .434f);
        CHECK(jump < (runs ? 230 : 200) * .434f);          // no twitch: the most is where the arm sets out; her own run moves a wrist by up to 169
    }
    if (out) std::fclose(out);
    std::printf("%s: %d failed\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}
