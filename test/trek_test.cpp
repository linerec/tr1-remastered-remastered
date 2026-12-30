#include "../src/trek.h"
#include <cassert>
#include <cstdio>
using namespace trmod;
int main() {
    const int v = regions::find("venice");
    trek::Life life, other;
    auto& t = life.trips[v];
    assert(!t.begin(-1, 1, {}) && !t.begin(v, 5, {}) && t.begin(v, 2, {123, 8, 20, 11, 0}));
    assert(t.finish({100, 2, 3}) && t.level == 3 && !t.bring(1));
    t.bag[10] = 49;
    t.things[6] = 2;
    assert(!t.back({}) && t.back(std::vector<uint8_t>(trek::BlockSize, 4)));
    auto data = trek::write(life);
    assert(!trek::read(data.data(), data.size() - 1, other) && other.empty());
    assert(trek::read(data.data(), data.size(), other));
    auto& q = other.trips[v];
    assert(q.waiting() && !q.begin(v, 2, {}) && q.begin(v, 3, {}));
    assert(q.door.x == 123 && q.bag[10] == 49 && q.things[6] == 2 && q.block.front() == 4);
    assert(q.finish({200, 3, 1}) && q.finish({300, 4, 7}) && q.state == trek::Finished && q.block.empty());
    assert(q.bring(47) && !q.bring(48) && q.brought && q.receipt == 47);
    const auto sum = regions::add(v, q.results);
    assert(sum.whole && sum.ticks == 600 && sum.kills == 9 && sum.secrets == 6);
    assert(t.waiting() && !t.brought && other.seen(v, 4));
    other.legacy(1u << 24, 1u << 30);
    assert(other.finished(1) && !other.finished(2) && other.trips[regions::find("wall")].brought);
    for (unsigned n = 1; n <= 18; ++n) life.remember(int(n), {30 * n, 21 - n, n & 7});
    data = trek::write(life);
    assert(trek::read(data.data(), data.size(), other));
    for (unsigned n = 1; n <= 18; ++n) {
        auto l = other.last[n];
        assert(other.finished(int(n)) && l.ticks == 30 * n && l.kills == 21 - n && l.secrets == (n & 7));
    }
    assert(!other.finished(0) && !other.finished(19));
    puts("RESULT: ALL PASS");
}
