// The block between minds and thoughts, both halves, without a companion and without a game. thoughtwire.py is held to the
// same numbers by laras_home/world/test_thought.py.
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <memory>

#include "../src/city_mind.h"
#include "../src/city_thought.h"
#include "../src/year.h"

namespace trmod {                                           // what city_fame.cpp asks of the rest of the game
uint8_t* g_base = nullptr;
void log(const char*, ...) {}
bool cfg_testing() { return true; }
int cfg_int(const wchar_t*, const wchar_t*, int d) { return d; }
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
namespace year {
Kept g_kept;
Kept& kept() { return g_kept; }
void keep() {}
int today() { return 100; }
}
}
using namespace trmod;
using namespace trmod::thought;
namespace {
int bad = 0;
#define CHECK(x) do { if (!(x)) { if (++bad < 30) std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)
}

int main() {
    auto b = std::make_unique<Block>();
    std::memset(b.get(), 0, sizeof(Block));
    static_assert(offsetof(Block, on) == 26492 && offsetof(Block, frame) == 26876 && offsetof(Block, give) == 28836 && offsetof(Block, ready) == 28852 && offsetof(Block, shown) == 34732 &&
                  offsetof(Block, breath) == 34788 && offsetof(Block, more) == 34852 && offsetof(Block, moved) == 36420 &&
                  offsetof(Block, waits) == 36868 && offsetof(Block, budget) == 37188, "as in thoughtwire.py");

    Now now;
    now.minute = 840; now.tick = 5; now.with = 7; now.flags = Rain;
    const On town[1] = {{"cider", 12}};
    now.on = town; now.on_n = 1;
    sleeping(true);
    write(*b, now);
    CHECK(!std::strcmp(b->on[0].id, "cider") && b->on[0].place == 12 && !b->on[1].id[0]);
    sleeping(false);
    CHECK(b->ask.magic == kMagic && b->ask.minute == 840 && b->ask.flags == (Rain | Sleeping));
    CHECK(b->near_[0].citizen == 7 && b->near_[0].mood < minds::Moods && b->near_[1].citizen == kNobody);
    CHECK(b->near_[0].since < 0);

    // No companion: nothing is said, and nothing is made up.
    wchar_t line[96];
    CHECK(read(*b) == 0 && !ready(7) && !shown(3));
    budget_text(line, 96, false);
    CHECK(!line[0]);

    b->give = {kMagic, 77, 3, 0};
    for (Ready& r : b->ready) r.citizen = kNobody;
    b->ready[0].citizen = 7;
    wcscpy_s(b->ready[0].ask[0], L"What's on your mind?");
    b->ready[0].ask[2][95] = L'x';
    b->shown.serial = 3; b->shown.act = 33;
    b->beat.serial = 4;
    wcscpy_s(b->breath, L"Hm.");
    b->moved[0] = {7, {4, 2, 0, 0, 0}, minds::Talked, minds::Gift, minds::Helped, {20, 0, 0, 0, 0, 0, 10, 0}, 5000.f, 12};
    b->moved[1] = {7, {4, 2, 0, 0, 0}, 200, 0, 0, {}, 0.f, kNobody};           // nonsense is passed over
    b->moved[2] = {7, {-26, -20, -12, 0, 0}, minds::Revealed, 0, minds::Harmed, {}, 9.f, 12};
    b->waits[0] = {7, 900, 960, 12, Promised};
    b->waits[1].citizen = kNobody;
    b->budget = {Spent, 90000, 90000, 100000, 400000, 60, 63, 2};
    CHECK(read(*b) == 3 && read(*b) == 0);                  // each once
    const wchar_t* breath = nullptr;
    CHECK(ready(7) && !ready(8) && !wcscmp(ready(7)->ask[0], L"What's on your mind?") && !ready(7)->ask[2][95]);
    CHECK(shown(3) && shown(3)->act == 33 && !shown(4) && beat(4, &breath) && !wcscmp(breath, L"Hm.") && !more(1));
    int n = 0;
    CHECK(waits(n) && n == 1);
    budget_text(line, 96, false);
    CHECK(!wcscmp(line, L"spent, hour 100%, day 25%, 63% without AI"));
    b->give.moved = 40;                                     // it was away for long: what the ring no longer has is lost
    CHECK(read(*b) == kMoves);
    b->give = {kMagic, 78, 1, 0};                           // another companion
    CHECK(read(*b) == 1);
    b->give.magic = 0;
    CHECK(read(*b) == 0 && !ready(7) && budget().state == Off);
    std::printf("%s: %d failed\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}

#include "stubs_fight.h"
