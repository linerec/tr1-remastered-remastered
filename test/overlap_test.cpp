// cl /EHsc /std:c++17 test\overlap_test.cpp: when the two work side by side (src/overlap.h).
#include "../src/overlap.h"
#include <cstdio>
int bad = 0;
void is(bool ok, const char* what) { printf("%s %s\n", ok ? "ok " : "BAD", what); bad += !ok; }
int main() {
    trmod::Overlap o;
    for (int i = 0; i < 600; ++i) o.frame(4, 6, 16.7);
    is(!o.on(), "a light place: in turns, as before");
    int n = 0;
    while (!o.on() && n < 600) { o.frame(9, 14, 16.7); ++n; }
    is(o.on() && n < 40, "a heavy place: side by side within a second");
    int changes = 0;
    for (int i = 0; i < 2000; ++i) changes += o.frame(i & 1 ? 12 : 3, 6, 16.7);
    is(!changes && o.on(), "between the two nothing goes to and fro");
    for (int i = 0; i < 1200; ++i) changes += o.frame(4, 5, 16.7);
    is(changes == 1 && !o.on(), "light again for some seconds: back, once");
    is(!o.frame(400, 5, 16.7), "a level that loads counts for nothing");
    for (int i = 0; i < 100; ++i) o.frame(9, 0, 16.7);
    is(!o.on(), "a hundred pictures whose card nobody could time");
    return bad;
}
