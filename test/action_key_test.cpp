// Whose the action key is (src/action_key.h): one prompt, one answer, whatever stands together.
//   cl /EHsc /W4 test\action_key_test.cpp
#include <cstdio>
#include <vector>
#include "../src/action_key.h"

using namespace trmod::actkey;
static int bad = 0;
#define OK(x) do { if (!(x)) { ++bad; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static Claim make(Who who, int id, float off, float metres, Rank rank = Facing, bool face = false, uint32_t of = ~0u) {
    Claim c;
    c.who = who; c.id = id; c.off = off; c.metres = metres; c.rank = rank; c.face = face; c.of = of;
    return c;
}
static Claim judge(Board& b, const std::vector<Claim>& all) {
    for (const auto& c : all) b.claim(c);
    b.turn();
    return b.holder;
}
// She turns on the spot between a person, a car and a door: always one, never none, no flicker, and at some angle each.
static void turning() {
    struct Spot { Who who; int id; float x, z; bool face; };
    const Spot spot[] = {{Person, 7, 0, 500, true}, {Vehicle, 0, 480, 0, false}, {Thing, 3, -420, -60, false}, {Machine, 1, 60, -520, false}};
    Board b;
    int seen[6] = {}, changes = 0;
    Claim last;
    for (int step = 0; step <= 3600; ++step) {
        const float yaw = step * 6.2831853f / 3600;
        for (const auto& s : spot) b.claim(make(s.who, s.id, off_by(yaw, s.x, s.z), std::hypot(s.x, s.z) / 434, Facing, s.face));
        b.turn();
        OK(b.holder.who != Nobody);
        // He whom she looks at squarely has it.
        for (const auto& s : spot) if (off_by(yaw, s.x, s.z) < .02f) OK(b.holder.who == s.who);
        if (step && !same(b.holder, last)) ++changes;
        last = b.holder;
        ++seen[b.holder.who];
    }
    OK(seen[Person] && seen[Vehicle] && seen[Thing] && seen[Machine]);
    OK(changes <= 6);
    // A hand that trembles at the border: the one who has it keeps it.
    changes = 0;
    for (int step = 0; step < 400; ++step) {
        const float yaw = .76f + (step & 1 ? .03f : -.03f);
        for (const auto& s : spot) b.claim(make(s.who, s.id, off_by(yaw, s.x, s.z), std::hypot(s.x, s.z) / 434, Facing, s.face));
        b.turn();
        if (step > 1 && !same(b.holder, last)) ++changes;
        last = b.holder;
    }
    OK(changes == 0);
}
int main() {
    Board b;
    OK(judge(b, {}).who == Nobody);
    // A car beside a person beside a door.
    const Claim car = make(Vehicle, 0, .1f, .3f), man = make(Person, 5, .15f, 1.8f, Facing, true, 5), door = make(Thing, 9, .05f, .6f), box = make(Machine, 1, .05f, .9f);
    OK(judge(b, {car, man, door, box}).who == Person);              // all squarely before her: the face
    b = Board();
    OK(judge(b, {car, door, box}).who == Vehicle);                  // of things the nearest
    b = Board();
    OK(judge(b, {make(Vehicle, 0, 2.4f, 0), door}).who == Thing);   // the car behind her does not take the door from her
    b = Board();
    OK(judge(b, {make(Vehicle, 0, 2.4f, 0)}).who == Vehicle);       // but alone it may be had from any side
    b = Board();
    OK(judge(b, {make(Person, 5, .5f, 1, Facing, true, 5), make(Vehicle, 0, .1f, .6f)}).who == Vehicle);      // he stands aside, the car is before her
    // What the story has marked, and what she is in already.
    b = Board();
    OK(judge(b, {man, car, make(Story, 2, 0, 0, Marked)}).who == Story);
    OK(judge(b, {man, make(Story, 2, 0, 0, Marked), make(Vehicle, 0, 0, 0, Within)}).who == Vehicle);
    // The keeper's own wares give way to him, in whatever fan they lie; another's do not; a gift goes before.
    b = Board();
    OK(judge(b, {make(Person, 5, .5f, 1.9f, Facing, true, 5), make(Thing, 9, .05f, .6f, Facing, true, 5)}).who == Person);
    b = Board();
    OK(judge(b, {make(Person, 5, .5f, 1.9f, Facing, true, 5), make(Thing, 9, .05f, .6f, Facing, true, 6)}).who == Thing);
    b = Board();
    OK(judge(b, {make(Person, 5, .1f, 1.f, Facing, true, 5), make(Thing, 9, .6f, 2.f, Marked, true, 5)}).who == Thing);
    // Nobody keeps what he does not ask for any more, and nothing is left from the tick before.
    b = Board();
    judge(b, {car});
    OK(b.mine(Vehicle) && !b.mine(Thing));
    OK(judge(b, {door}).who == Thing && b.mine(Thing, 9) && !b.mine(Thing, 8));
    OK(judge(b, {}).who == Nobody);
    // What has it keeps it by a little, not for ever.
    b = Board();
    judge(b, {make(Thing, 1, .19f, .6f), make(Thing, 2, .5f, .6f)});
    OK(judge(b, {make(Thing, 1, .25f, .6f), make(Thing, 2, .19f, .6f)}).id == 1);
    OK(judge(b, {make(Thing, 1, .45f, .6f), make(Thing, 2, .19f, .6f)}).id == 2);
    // Too many, and nonsense.
    b = Board();
    for (int i = 0; i < 100; ++i) b.claim(make(Thing, i, .1f, 1.f + i));
    b.claim(make(Thing, 200, NAN, 0));
    b.turn();
    OK(b.mine(Thing, 0));
    // An order: never both ways, and through three.
    std::vector<Claim> all;
    for (int i = 0; i < 48; ++i) all.push_back(make(Who(1 + i % 5), i, .043f * float(i * 7 % 48), .11f * float(i * 11 % 17), i % 11 == 0 ? Marked : Facing, i % 3 == 0));
    for (int h : {-1, 5, 21}) {
        const Claim held = h < 0 ? Claim() : all[size_t(h)];
        for (const auto& p : all) for (const auto& q : all) {
            OK(&p == &q ? !before(p, q, held) : before(p, q, held) != before(q, p, held));
            for (const auto& r : all) if (before(p, q, held) && before(q, r, held)) OK(before(p, r, held));
        }
    }
    turning();
    printf(bad ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", bad);
    return bad != 0;
}
