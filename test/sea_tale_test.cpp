// The way to the thing in the fog, played through by somebody who only follows what she is told.
#include "../src/sea_tale.h"
#include <cstdio>
#include <set>
using namespace trmod::seatale;
static int bad;
#define CHECK(x) do { if (!(x)) { ++bad; std::printf("line %d: %s\n", __LINE__, #x); } } while (0)
// She does what WHAT says at that place and hour. Seconds until it comes; -1: it did not within three minutes.
static float tries(Book& b, int where, float hour, int what, float seconds = 180) {
    Try t; Her h; const At a = kAt[where];
    h.day = 10; h.minute = 20000; h.hour = hour;
    const float back = a.out + 180;
    float left = 90;                                                 // she comes from the land side, ninety metres
    for (float s = 0; s < seconds; s += 1 / 30.f) {
        const float pace = left > 0 ? 1.5f : 0.f; left -= pace / 30;
        const float r = (std::max)(left, 0.f) * kMetre, rad = back * 3.14159265f / 180;
        h.u = a.u + std::sin(rad) * r; h.v = a.v + std::cos(rad) * r; h.speed = pace;
        h.yaw = a.out; h.face = what == TurnBack ? back : a.out;
        h.horn = std::fmod(s, 30.f) < 1 / 30.f; h.press = left <= 0 && t.fog > .9f && std::fmod(s, 1.f) < 1 / 30.f && t.offer != NoOffer;
        const Cue c = step(b, t, h, 1 / 30.f);
        if (c == CueBegin) return s;
    }
    return -1;
}
static float middle(int when, int day) { for (float h = 0; h < 24; h += .05f) if (until(Hour(when), day, h) == 0 && until(Hour(when), day, std::fmod(h + .5f, 24.f)) == 0) return h; return -1; }
int main() {
    std::set<int> ways[Pieces], courses;
    for (uint32_t seed = 1; seed <= 400; ++seed) {
        Book b; begin(b, seed, 7);
        for (int round = 0; round < 3; ++round) {
            int right[Pieces] = {}, wrong[Pieces] = {};
            for (const Keeper& k : b.keeper) ++(k.says == b.way[k.piece] ? right : wrong)[k.piece];
            for (int p = 0; p < Pieces; ++p) { CHECK(right[p] == 2 && wrong[p] == 1); ways[p].insert(b.way[p]); }
            const Course c = next_course(b); CHECK(c != b.last); courses.insert(c);
            seen(b, c, 100 * round);
            CHECK(!b.knows() && !may_tell(b, 100 * round + 4000) && may_tell(b, 100 * round + 4400));
        }
        Book r; CHECK(unpack(pack(b), r) && !std::memcmp(&r, &b, sizeof b));
    }
    for (int p = 0; p < Pieces; ++p) CHECK(int(ways[p].size()) == kMany[p]);
    CHECK(courses.size() == 3);
    for (int day = 0; day < 365; ++day) { const float t = turn_of_tide(day); // Real turns drift across the old 21.00 cut-off.
        const trmod::tide::Page table(day);
        const int first=table.row[0].minute, last=table.row[table.count-1].minute;
        const int nearest=first<1440-last ? first : last;
        CHECK(nearest%1440==trmod::tide::minute(t));
        // A three-turn day can leave both 05.30 and 18.10 on the page.
        CHECK(t>=17.5f || t<=6.5f);
        for (int w = 0; w < Hours; ++w) CHECK(middle(w, day) >= 0); }
    int came = 0; float longest = 0;
    for (int where = 0; where < Spots; ++where) for (int what = 0; what < Deeds; ++what) for (int when = 0; when < Hours; ++when) {
        Book b; begin(b, 5, 7);
        b.way[Where] = uint8_t(where); b.way[When] = uint8_t(when); b.way[What] = uint8_t(what);
        for (Keeper& k : b.keeper) if (k.piece == What) k.says = uint8_t(what);
        const float hour = middle(when, 10);
        CHECK(tries(b, where, hour, what) < 0);                      // nobody has told her: nothing
        for (int i = 0; i < 9; ++i) CHECK(hears(b, 100 + i));
        CHECK(b.heard == 7);
        const float s = tries(b, where, hour, what);
        CHECK(s > 0); came += s > 0; longest = (std::max)(longest, s);
        CHECK(tries(b, (where + 1) % Spots, hour, what, 120) < 0);    // the wrong place
        CHECK(tries(b, where, std::fmod(hour + 9, 24.f), what, 120) < 0 || until(Hour(when), 10, std::fmod(hour + 9, 24.f)) == 0);
    }
    Book b; begin(b, 9, 7);                        // by accident: the third pair at the latest
    int n = 0; while (!overhears(b, 100 + n % 9, 500)) ++n;
    CHECK(n <= 2); CHECK(hears(b, 100 + n % 9) && b.knows() && !hears(b, 100 + n % 9));
    CHECK(!overhears(b, 100 + n % 9, 500) && overhears(b, 5000, 500));
    const Keeper* other = seat(b, 5000); CHECK(other && !(b.heard >> other->piece & 1) && seat(b, 5000) == other);
    CHECK(other->says == b.way[other->piece]);
    Told l[16]; CHECK(told(b, l, 16) == 1);
    std::printf("%d of %d ways lead there, the longest %.0f s after ninety metres' walk; %d faults\n", came, Spots * Deeds * Hours, longest, bad);
    return bad != 0;
}
