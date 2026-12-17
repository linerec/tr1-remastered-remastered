#include "../src/street_ragdoll.h"
#include <cmath>
#include <cstdio>

using trmod::street::Body;
using trmod::street::Contact;
using trmod::street::Frame;
using trmod::street::Rig;
using trmod::street::V;
using trmod::street::norm;

static int gFailures = 0;

static void check(bool cond, const char* name, int step = -1) {
    if (!cond) {
        if (step >= 0) std::printf("FAIL [step %d]: %s\n", step, name);
        else std::printf("FAIL: %s\n", name);
        ++gFailures;
    }
}

static bool finiteV(V v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

static Rig makeRig() {
    Rig r{};
    r.n = 14;
    for (int i = 0; i < 14; ++i) r.joint[i] = static_cast<uint8_t>(i);
    r.bones[0] = {0, 0, 0, 0};
    r.bones[1] = {0, -95, 20, 0};    // L hip
    r.bones[2] = {1, 0, 380, 0};     // L knee
    r.bones[3] = {2, 0, 380, 0};     // L ankle
    r.bones[4] = {0, 95, 20, 0};     // R hip
    r.bones[5] = {4, 0, 380, 0};     // R knee
    r.bones[6] = {5, 0, 380, 0};     // R ankle
    r.bones[7] = {0, -170, -430, 0}; // L shoulder
    r.bones[8] = {7, -30, 280, 0};   // L elbow
    r.bones[9] = {8, 0, 260, 25};    // L wrist
    r.bones[10] = {0, 170, -430, 0}; // R shoulder
    r.bones[11] = {10, 30, 280, 0};  // R elbow
    r.bones[12] = {11, 0, 260, 25};  // R wrist
    r.bones[13] = {0, 0, -450, 0};   // chest/neck
    return r;
}

static Frame makeFrame(int16_t rootX, int16_t rootY, int16_t rootZ) {
    Frame f{};
    f.root[0] = rootX;
    f.root[1] = rootY;
    f.root[2] = rootZ;
    f.n = 14;
    return f;
}

static V comPos(const Body& b) {
    V sum{0, 0, 0};
    float total = 0.f;
    for (int i = 0; i < 15; ++i) {
        float m = Body::mass(i);
        sum = sum + b.p[i] * m;
        total += m;
    }
    return sum * (1.f / total);
}

static void checkCommon(const Body& b, float floorY, float maxLinkErr, const char* tag, int step) {
    for (int i = 0; i < 15; ++i) {
        check(finiteV(b.p[i]) && finiteV(b.last[i]), tag, step);
        float maxY = floorY - b.radius(i) + 0.5f;
        check(b.p[i].y <= maxY, tag, step);
    }
    for (int k = 0; k < b.count; ++k) {
        const auto& l = b.links[k];
        if (l.weight < 0.99f) continue;
        float cur = norm(b.p[l.b] - b.p[l.a]);
        float err = std::fabs(cur - l.len) / (l.len > 1.f ? l.len : 1.f);
        check(err <= maxLinkErr, tag, step);
    }
}

static void zeroVelAndPlaceOnFloor(Body& b, float floorY) {
    float lowest = -1e9f;
    for (int i = 0; i < 15; ++i) {
        float bottom = b.p[i].y + b.radius(i);
        if (bottom > lowest) lowest = bottom;
    }
    float dy = floorY - lowest;
    for (int i = 0; i < 15; ++i) {
        b.p[i].y += dy;
        b.last[i] = b.p[i];
    }
}

static void testAtRest() {
    Rig rig = makeRig();
    Frame f = makeFrame(0, 0, 0);
    Body b;
    b.startPose(rig, f, Contact{0, 0, 0, 0}, 0.f);
    const float floorY = 1000.f;
    // Lay the rig on its back with at least three contacts.
    for (int i = 0; i < 15; ++i) {
        float y = b.p[i].y;
        b.p[i].y = b.p[i].z;
        b.p[i].z = -y;
        b.bind[i] = b.p[i];
    }
    zeroVelAndPlaceOnFloor(b, floorY);

    auto floorFn = [floorY](V&, V) -> float { return floorY; };
    for (int s = 0; s < 60; ++s) {
        b.step(floorFn);
        checkCommon(b, floorY, 0.02f, "at_rest_settle", s);
    }
    check(b.sleeping, "at_rest: should sleep after settling");

    V snap[15];
    for (int i = 0; i < 15; ++i) snap[i] = b.p[i];
    for (int s = 0; s < 20; ++s) {
        b.step(floorFn);
        for (int i = 0; i < 15; ++i) {
            check(norm(b.p[i] - snap[i]) < 1e-4f, "at_rest: sleeping body must not drift", s);
        }
    }

    // Drop floor -> body must wake and fall
    const float lowerFloor = 2000.f;
    auto dropFloor = [lowerFloor](V&, V) -> float { return lowerFloor; };
    b.step(dropFloor);
    check(!b.sleeping, "at_rest: should wake when floor drops");
    check(b.comVelocity().y > 0.f, "at_rest: should fall after floor drops");
}

static void testFreeFallAndLanding() {
    Rig rig = makeRig();
    Frame f = makeFrame(0, 0, 0);
    Body b;
    b.startPose(rig, f, Contact{0, 0, 0, 0}, 0.f);
    for (int i = 0; i < 15; ++i) {
        b.p[i].y -= 600.f;
        b.last[i] = b.p[i];
    }
    const float floorY = 1200.f;
    auto floorFn = [floorY](V&, V) -> float { return floorY; };

    float prevComY = comPos(b).y;
    for (int s = 0; s < 10; ++s) {
        b.step(floorFn);
        float curComY = comPos(b).y;
        check(curComY > prevComY, "free_fall: COM y must increase", s);
        check(b.groundedMask == 0, "free_fall: airborne must have groundedMask == 0", s);
        check(!b.sleeping, "free_fall: airborne must not sleep", s);
        checkCommon(b, floorY, 0.02f, "free_fall_air", s);
        prevComY = curComY;
    }

    for (int s = 10; s < 160; ++s) {
        b.step(floorFn);
        checkCommon(b, floorY, 0.02f, "free_fall_land", s);
    }
    check(b.sleeping, "free_fall: should sleep after landing");
    check(b.maxSpeed() < 0.01f, "free_fall: zero speed when sleeping");
}

static void testMovingSlide() {
    Rig rig = makeRig();
    Frame f = makeFrame(0, 0, 0);
    Body b;
    b.startPose(rig, f, Contact{0, 0, 0, 0}, 0.f);
    for (int i = 0; i < 15; ++i) {
        float y = b.p[i].y;
        b.p[i].y = b.p[i].z;
        b.p[i].z = -y;
        b.bind[i] = b.p[i];
    }
    const float floorY = 1000.f;
    zeroVelAndPlaceOnFloor(b, floorY);
    const V initVel{32.f, 0.f, -16.f};
    for (int i = 0; i < 15; ++i) b.last[i] = b.p[i] - initVel;

    V startCom = comPos(b);
    auto floorFn = [floorY](V&, V) -> float { return floorY; };
    float prevHoriz = std::sqrt(initVel.x * initVel.x + initVel.z * initVel.z);

    for (int s = 0; s < 120; ++s) {
        b.step(floorFn);
        checkCommon(b, floorY, 0.02f, "moving_slide", s);
        V v = b.comVelocity();
        float horiz = std::sqrt(v.x * v.x + v.z * v.z);
        check(horiz <= prevHoriz + 0.5f, "moving_slide: horizontal speed must not grow", s);
        prevHoriz = horiz;
    }
    V endCom = comPos(b);
    check(endCom.x > startCom.x + 50.f, "moving_slide: should travel in +x");
    check(endCom.z < startCom.z - 25.f, "moving_slide: should travel in -z");
    check(b.sleeping, "moving_slide: friction should bring body to sleep");
}

static void testImpactTrajectory() {
    Rig rig = makeRig();
    Frame f = makeFrame(0, 0, 0);
    Body b;
    b.startPose(rig, f, Contact{1.f, 0.f, 160.f, 1.f}, 0.35f);
    const float floorY = 850.f;
    auto floorFn = [floorY](V&, V) -> float { return floorY; };

    V startCom = comPos(b);
    for (int s = 0; s < 200; ++s) {
        b.step(floorFn);
        checkCommon(b, floorY, 0.03f, "impact", s);
        float flexL = 0.f, sideL = 0.f, flexR = 0.f, sideR = 0.f;
        if (b.kneeAngles(1, flexL, sideL)) {
            check(flexL >= -0.25f && flexL <= 2.6f, "impact: L knee flex in bounds", s);
        }
        if (b.kneeAngles(4, flexR, sideR)) {
            check(flexR >= -0.25f && flexR <= 2.6f, "impact: R knee flex in bounds", s);
        }
    }
    V endCom = comPos(b);
    check(norm(endCom - startCom) > 100.f, "impact: body should displace significantly");
    check(b.sleeping, "impact: should eventually settle to sleep");

    // Secondary impulse should wake and move body again
    b.impulse(Contact{0.f, 1.f, 90.f, -1.f}, 0.f);
    b.step(floorFn);
    check(!b.sleeping, "impact: secondary impulse should wake body");
    check(b.maxSpeed() > 5.f, "impact: secondary impulse should impart velocity");
}

int main() {
    testAtRest();
    testFreeFallAndLanding();
    testMovingSlide();
    testImpactTrajectory();
    if (gFailures == 0) {
        std::printf("ALL PASS\n");
        return 0;
    }
    std::printf("%d FAILURE(S)\n", gFailures);
    return 1;
}
