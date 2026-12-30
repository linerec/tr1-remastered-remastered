// The book of the regions (region_book.h): sums, what is new, the file, the line on the screen.
#include "../src/region_book.h"
#include <cstdio>
using namespace trmod::regions;
static int bad = 0;
#define CHECK(x) do { if (!(x)) { ++bad; std::printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)
int main() {
    CHECK(find("peru") == 0 && find("island") == 3 && find("atlantis") == 3 && find("xian") == find("china") && find("mars") == -1 && find("") == -1);
    CHECK(secrets_of(0) == 14 && secrets_of(1) == 15 && secrets_of(2) == 7 && secrets_of(3) == 9 && secrets_of(kRegions) == 0 && secrets_of(find("rig")) == 18 && secrets_of(find("india")) == 15);
    CHECK(find("wall") == 4 && secrets_of(4) == 3 && k_regions[4].game == 2);
    const Level wall[1] = {{30u * 754, 11, 5}};
    CHECK(line(4, add(4, wall), Best{}, First, false) == L"The Great Wall: 12 min 34 s, secrets 2/3. The first entry in the book.");
    CHECK(of_level(4) == 0 && of_level(5) == 1 && of_level(203) == find("venice") && of_level(401) == find("india") && of_level(0) == -1 && of_level(218) == -1);
    Level l[4] = {{30u * 600, 5, 7}, {30u * 900, 9, 1}, {30u * 1200, 3, 0x1F}, {30u * 750, 4, 0xFFFF}};
    const Sum a = add(0, l);
    CHECK(a.whole && a.ticks == 30u * 3450 && a.kills == 21 && a.secrets == 3 + 1 + 5 + 3);       // (never more than there are)
    Book b;
    CHECK(enter(b, 0, a) == (First | Fastest | MostSecrets) && b.best[0].times == 1);
    CHECK(line(0, a, Best{}, First | Fastest | MostSecrets, false) == L"Peru: 57 min 30 s, secrets 12/14. The first entry in the book.");
    Level q[4] = {{30u * 300, 0, 0}, {30u * 300, 0, 0}, {30u * 300, 0, 0}, {30u * 300, 0, 0}};
    Best before = b.best[0];
    const Sum f = add(0, q);
    const int news = enter(b, 0, f);
    CHECK(news == Fastest && b.best[0].ticks == 30u * 1200 && b.best[0].secrets == 12 && b.best[0].times == 2);
    CHECK(line(0, f, before, news, false) == L"Peru: 20 min 0 s, secrets 0/14. Your fastest yet. Before: 57 min 30 s.");
    before = b.best[0];
    CHECK(enter(b, 0, a) == 0 && line(0, a, before, 0, false).find(L"Your fastest: 20 min 0 s.") != std::wstring::npos);
    CHECK(best_line(1, b.best[1], false).empty());
    CHECK(best_line(0, b.best[0], false) == L"Peru: fastest 20 min 0 s, secrets 12/14, 3 times there and back.");
    q[2].ticks = 0;                                                  // a level she was put past: no time for the whole
    CHECK(!add(0, q).whole && enter(b, 0, add(0, q)) == 0 && line(0, add(0, q), before, 0, true).empty() && b.best[0].times == 3);
    CHECK(clock(30u * 3600 * 2 + 30u * 61, false) == L"2 h 1 min");
    Book c;
    CHECK(read(write(b), &c) && c.best[0].ticks == b.best[0].ticks && c.best[0].times == 3 && !c.best[1].times);
    std::vector<uint8_t> w = write(b);
    w[0] = 'X';
    CHECK(!read(w, &c) && !read({}, &c));
    std::printf(bad ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", bad);
    return bad != 0;
}
