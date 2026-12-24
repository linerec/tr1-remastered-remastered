// Whom or what E means in a room (src/city_rooms_offer.h).
//   cl /std:c++17 /EHsc /W4 test\rooms_offer_test.cpp
#include "../src/city_rooms_offer.h"
#include <cstdio>
#include <vector>

using namespace trmod::city::offer;
static int bad = 0;
#define OK(x) do { if (!(x)) { ++bad; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static int first(std::vector<Facing> all, int held = -1) {
    std::sort(all.begin(), all.end(), [&](const Facing& a, const Facing& b) { return before(a, b, held); });
    return all.front().use;
}
int main() {
    OK(off_by(0, 0, 1) < .001f);
    OK(std::fabs(off_by(0, 1, 0) - 1.5708f) < .001f);
    OK(std::fabs(off_by(3.1f, 0, -1) - .0416f) < .001f);             // over the seam
    OK(off_by(2, 0, 0) == 0);
    const auto thing = [](int use, float off, float metres) { Facing f; f.use = use; f.off = off; f.metres = metres; return f; };
    const auto person = [&](int use, float off, float metres) { Facing f = thing(use, off, metres); f.person = true; return f; };
    OK(first({thing(1, .5f, .4f), thing(2, .05f, 1.2f)}) == 2);     // squarer, though farther
    OK(first({thing(1, .05f, 1.2f), thing(2, .15f, .4f)}) == 2);    // both squarely: the nearer
    OK(first({thing(1, .05f, .4f), person(2, .15f, 1.9f)}) == 2);   // both squarely: the person
    OK(first({thing(1, .05f, .4f), person(2, .45f, 1.f)}) == 1);
    OK(first({thing(1, .19f, .6f), thing(2, .21f, .5f)}) == 1);
    OK(first({thing(1, .19f, .6f), thing(2, .21f, .5f)}, 2) == 2);  // it had the key
    OK(first({thing(1, .02f, .6f), thing(2, .60f, .5f)}, 2) == 1);  // not for ever
    Facing gift = person(3, .9f, 2.f);
    gift.first = true;
    OK(first({thing(1, 0, .4f), gift}) == 3);
    // An order: nobody before himself, and never both ways, whoever has the key.
    std::vector<Facing> all;
    for (int i = 0; i < 40; ++i) { Facing f = i % 3 ? thing(i, .037f * float(i * 7 % 40), .11f * float(i * 11 % 17)) : person(i, .037f * float(i * 7 % 40), .11f * float(i * 11 % 17)); all.push_back(f); }
    for (int held : {-1, 5, 21})
        for (const auto& a : all) for (const auto& b : all) {
            OK(!(before(a, b, held) && before(b, a, held)));
            if (&a == &b) OK(!before(a, b, held));
            for (const auto& c : all) if (before(a, b, held) && before(b, c, held)) OK(before(a, c, held));
        }
    OK(by_hand("tea") && by_hand("bar") && !by_hand("barber_chair") && !by_hand("teacup"));
    int room = -1, use = -1;
    OK(number(number(0, 0), room, use) && room == 0 && use == 0);
    OK(number(number(16, 27), room, use) && room == 16 && use == 27);
    OK(!number(-1, room, use) && !number(27, room, use));
    printf(bad ? "%d bad\n" : "ALL PASS\n", bad);
    return bad != 0;
}
