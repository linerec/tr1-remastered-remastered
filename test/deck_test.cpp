// src/deck.h and src/home_decks.cpp: what can be stood on is read rightly from a mesh, and a broken level file harms nobody.
//   deck_test [GYM.PHD]      with a level: Home's own cars have roofs and bonnets
#include "../src/home_decks.h"

#include <cstdint>
#include <cstdio>
#include <string>

using trmod::Deck;
static int bad = 0;
static void check(bool ok, const char* what, double got = 0) {
    if (!ok) { ++bad; std::printf("FAILED: %s (%g)\n", what, got); }
}
static void quad(Deck& d, float x0, float z0, float x1, float z1, float y0, float y1) {      // rises from y0 at z0 to y1 at z1
    const float a[3] = {x0, y0, z0}, b[3] = {x1, y0, z0}, c[3] = {x1, y1, z1}, e[3] = {x0, y1, z1};
    d.add(a, b, c); d.add(a, c, e);
}

int main(int n, char** a) {
    Deck d;
    check(!d.begin(0, 10, 0, 10), "a deck of a hand's breadth");
    check(d.begin(-400, 400, -900, 900), "a deck");
    quad(d, -400, 200, 400, 900, 400, 400);                 // a bonnet
    quad(d, -400, -100, 400, 200, 700, 400);                // a windscreen
    quad(d, -400, -900, 400, -100, 700, 700);               // a roof
    quad(d, -20, -900, 20, -100, 1000, 1000);               // a rail along it
    d.done();
    float x, z;
    check(std::fabs(d.at(0, 600) - 400) < 1, "the bonnet", d.at(0, 600));
    check(std::fabs(d.at(200, -500) - 700) < 1, "the roof", d.at(200, -500));
    check(std::fabs(d.at(0, -500) - 700) < 1, "nobody stands on a rail", d.at(0, -500));
    check(std::fabs(d.at(0, 50) - 550) < 12, "half way up the glass", d.at(0, 50));
    d.rise(0, 50, x, z);
    check(std::fabs(z + 1) < .1f && std::fabs(x) < .05f, "the glass falls to the front", z);
    d.rise(0, 600, x, z);
    check(std::fabs(z) < .01f, "the bonnet is level", z);
    d.rise(0, 880, x, z);
    check(std::fabs(z) < .01f, "an edge is no slope", z);
    check(d.at(3000, 0) < -1e8f, "beside it is nothing");

    const std::wstring path = L"deck_test.tmp";
    for (int k = 0; k < 40; ++k) {                          // noise, and a level that breaks off
        FILE* f = nullptr;
        if (_wfopen_s(&f, path.c_str(), L"wb") || !f) return 1;
        const uint32_t head[3] = {32, uint32_t(k % 3), 0};
        std::fwrite(head, 4, 3, f);
        uint32_t s = 77u + uint32_t(k);
        for (int i = 0; i < 4000 + 9000 * (k % 5); ++i) { s = s * 1664525u + 1013904223u; const uint16_t w = uint16_t(k & 1 ? s >> 16 & 7 : s >> 16); std::fwrite(&w, 2, 1, f); }
        std::fclose(f);
        trmod::home_decks_forget();
        trmod::home_deck(path.c_str(), 140);
    }
    _wremove(path.c_str());
    trmod::home_decks_forget();
    check(!trmod::home_deck(L"no such file", 140), "a deck out of nothing");
    if (n > 1) {
        const std::string s = a[1];
        const std::wstring w(s.begin(), s.end());
        for (int object : {137, 139, 140}) {
            trmod::home_decks_forget();
            const Deck* const c = trmod::home_deck(w.c_str(), object);
            check(c != nullptr, "one of Home's cars", object);
            if (c) check(c->at(0, -200) > 450 && c->at(0, -200) < 1100 && c->at(0, 600) > 250 && c->at(0, 600) < 700, "its roof and its bonnet", c->at(0, -200));
        }
    }
    std::printf("deck_test: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
