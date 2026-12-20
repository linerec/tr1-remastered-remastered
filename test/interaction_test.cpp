#include "../src/fight_style.h"
#include "../src/crowd_response.h"
#include "../src/street_traffic.h"
#include <cstdio>

namespace {
int g_fail = 0;
void check(int id, bool ok, const char* msg) {
    if (!ok) {
        std::printf("FAIL #%d: %s\n", id, msg);
        ++g_fail;
    }
}

void stepAttack(trmod::spar::Sequence& seq, trmod::spar::Target tgt, bool aim, bool pressOnGuard = false) {
    for (int i = 0; i < 60; ++i) {
        bool p = pressOnGuard && i == 0;
        if (seq.step(aim, p, tgt)) return;
    }
}
} // namespace

int main() {
    using namespace trmod;
    using namespace trmod::street;

    // 1. yieldSpeed: car side deceleration (positive & negative available)
    {
        Pose car{0.f, 0.f, 0.f, 0.f};
        int timer = 0;
        int v1 = yieldSpeed(car, 137, {600.f, 0.f, 508.f, 0.f}, 80, timer, true);
        int v2 = yieldSpeed(car, 137, {600.f, 0.f, 208.f, 0.f}, 80, timer, true);
        int v3 = yieldSpeed(car, 137, {600.f, 0.f, 138.f, 0.f}, 80, timer, true);
        check(1, v1 > 0 && v1 < 80 && v2 > 0 && v2 < v1 && v3 == 0 && timer == 1,
              "yieldSpeed side deceleration");
        int vOff = yieldSpeed(car, 137, {600.f, 0.f, 138.f, 0.f}, 80, timer, false);
        check(2, vOff == 80 && timer == 0, "yieldSpeed unavailable resets timer");
    }

    // 2. yieldSpeed: timeout & cooldown
    {
        Pose car{0.f, 0.f, 0.f, 0.f}, ped{600.f, 0.f, 138.f, 0.f};
        int timer = 0;
        bool held = true;
        for (int i = 0; i < 135; ++i)
            if (yieldSpeed(car, 137, ped, 80, timer, true) != 0) held = false;
        int expired = yieldSpeed(car, 137, ped, 80, timer, true);
        check(3, held && expired == 80 && timer == -48, "yieldSpeed timeout at 136th tick");
        bool cooled = true;
        for (int i = 0; i < 48; ++i)
            if (yieldSpeed(car, 137, ped, 80, timer, true) != 80) cooled = false;
        int resumed = yieldSpeed(car, 137, ped, 80, timer, true);
        check(4, cooled && timer == 1 && resumed == 0, "yieldSpeed cooldown resumes yield");
    }

    // 3. yieldSpeed: wrong height & out-of-lane negative tests
    {
        Pose car{0.f, 0.f, 0.f, 0.f};
        int timer = 5;
        int vH = yieldSpeed(car, 137, {600.f, 161.f, 138.f, 0.f}, 80, timer, true);
        check(5, vH == 80 && timer == 0, "yieldSpeed ignores wrong height");
        timer = 5;
        int vIn = yieldSpeed(car, 137, {400.f, 0.f, 138.f, 0.f}, 80, timer, true);
        int vOut = yieldSpeed(car, 137, {1300.f, 0.f, 138.f, 0.f}, 80, timer, true);
        int vFar = yieldSpeed(car, 137, {600.f, 0.f, 1050.f, 0.f}, 80, timer, true);
        check(6, vIn == 80 && vOut == 80 && vFar == 80 && timer == 0, "yieldSpeed lane/ahead bounds");
    }

    // 4. yieldSpeed + bumper collision preserved
    {
        Pose carA{0.f, 0.f, 0.f, 0.f}, carB{0.f, 0.f, 80.f, 0.f}, ped{0.f, 0.f, 982.f, 0.f};
        int timer = 0;
        int v = yieldSpeed(carA, 137, ped, 80, timer, true);
        Contact hit{};
        bool bHit = bumper(carA, carB, 137, ped, hit);
        Contact away{};
        bool bAway = bumper(carB, carA, 137, ped, away);
        check(7, v == 80 && bHit && hit.speed >= 27.f && !bAway, "bumper collision preserved");
    }

    // 5. occupant eligibility & owned
    {
        reset();
        auto& s = state();
        check(8, occupant(84) == -1 && occupant(wagon) == -1, "occupant empty/non-fleet");
        s.drivers[2].car = 84;
        s.drivers[2].outside = false;
        check(9, occupant(84) == firstDriver + 2, "occupant inside fleet car");
        s.drivers[2].outside = true;
        s.drivers[0].car = wagon;
        s.drivers[0].outside = false;
        check(10, occupant(84) == -1 && occupant(wagon) == -1, "occupant outside or wagon");
        s.ready = true;
        s.parked[84] = true;
        check(11, owned(84) && !owned(85) && !owned(wagon), "owned checks ready and fleet");
    }

    // 6. doorsShut
    {
        reset();
        auto& s = state();
        s.ready = true;
        s.active = 84;
        s.parked[84] = true;
        s.door = 0.8f;
        s.driverDoor = 0.6f;
        s.passenger = 242;
        s.transfer = 19;
        s.doorSide = -1;
        s.rider = {{1.f, 2.f, 3.f, 0.f}, 45.f, 137};
        doorsShut();
        check(12, s.door == 0.f && s.driverDoor == 0.f && s.passenger == 0 && s.transfer == 0 &&
              s.doorSide == 0 && s.rider.model == 0 && s.rider.speed == 0.f &&
              s.ready && s.active == 84 && s.parked[84], "doorsShut resets door state only");
    }

    // 7. crowd_response
    {
        using namespace trmod::crowd;
        Reaction r;
        Profile p{30, 10, 10};
        check(13, !r.see(NearMiss, p, 1, -1.f, 0.f, 0.f, false) &&
                  !r.see(NearMiss, p, 1, 23.f, 0.f, 0.f, false), "crowd_response distance bounds");
        Reaction drv;
        check(14, drv.see(Takeover, p, 1, 5.f, 1.f, 2.f, true) && drv.response == Scatter,
              "crowd_response cautious driver escapes after Takeover");
        check(15, r.see(NearMiss, p, 2, 10.f, 0.f, 0.f, false) && r.response == Glance,
              "crowd_response ped NearMiss Glance");
        check(16, !r.see(NearMiss, p, 2, 10.f, 0.f, 0.f, false), "crowd_response same-rank blocked");
        check(17, r.see(Noise, p, 2, 10.f, 3.f, 4.f, false) && r.response == Scatter,
              "crowd_response escalates to Scatter");
        int activeTicks = r.delay + r.span;
        for (int i = 0; i < activeTicks; ++i) r.tick();
        check(18, r.response == Ignore && !r.see(Noise, p, 2, 10.f, 0.f, 0.f, false),
              "crowd_response cooldown blocks repeat");
        int cd = r.cooldown;
        for (int i = 0; i < cd; ++i) r.tick();
        check(19, r.see(Noise, p, 2, 10.f, 0.f, 0.f, false), "crowd_response accepts after cooldown");
    }

    // 8. fight_style variation selection & combo
    {
        using namespace trmod::spar;
        check(20, variation(Left, Quick, 2, false) == Original &&
                  variation(Left, Quick, 3, false) == Hook &&
                  variation(Right, Even, 1, false) == Backfist &&
                  variation(Right, Quick, 1, false) == Original &&
                  variation(spar::Body, Open, 0, true) == Uppercut &&
                  variation(spar::Body, Quick, 2, false) == Uppercut &&
                  variation(Kick, Quick, 4, false) == RoundKick &&
                  variation(Kick, Even, 2, false) == SideKick, "fight_style variation table");

        Sequence seq;
        Target tgt{5, 250.f, 0.f};
        seq.step(true, false, tgt); // Rest -> Raise
        for (int i = 0; i < 10; ++i) seq.step(true, false, tgt); // -> Guard
        stepAttack(seq, tgt, true, true); // Left
        Style s1 = variation(seq.move, seq.rhythm, seq.hits, false);
        seq.confirm(true, true);
        for (int i = 0; i < 10; ++i) seq.step(true, false, tgt); // wait for Quick window
        seq.step(true, true, tgt); // -> Right
        stepAttack(seq, tgt, true);
        seq.confirm(true, true);
        for (int i = 0; i < 6; ++i) seq.step(true, false, tgt); // Quick window (hits==2)
        seq.step(true, true, tgt); // -> spar::Body
        Style s3 = variation(seq.move, seq.rhythm, seq.hits, false);
        seq.confirm(true, true);
        for (int i = 0; i < 7; ++i) seq.step(true, false, tgt); // Quick window (hits==3)
        seq.step(true, true, tgt); // -> Left (Hook)
        Style s4 = variation(seq.move, seq.rhythm, seq.hits, false);
        seq.confirm(true, true);
        for (int i = 0; i < 11; ++i) seq.step(true, false, tgt); // Quick window (hits==4)
        seq.step(true, true, tgt); // -> Kick (RoundKick)
        Style s5 = variation(seq.move, seq.rhythm, seq.hits, false);
        seq.confirm(true, true);
        check(21, s1 == Original && s3 == Uppercut && s4 == Hook && s5 == RoundKick && seq.hits == 0,
              "fight_style 5-hit Quick combo");

        s1 = variation(Kick, Even, 2, false);
        check(22, styled(firstStyle+int(s1)-1) && styledMoves[int(s1)-1] == Kick &&
              !styled(firstStyle+5), "even finisher selects a dedicated kick clip");
    }

    if (g_fail) return 1;
    std::printf("ALL PASS\n");
    return 0;
}
