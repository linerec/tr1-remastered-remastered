// The block of an open talk, without a companion and without a game. talkdesk.py is held to the same numbers by test_talk.py.
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <memory>

#include "../src/city_dialogue.h"
using namespace trmod::dialogue;
namespace {
int bad = 0;
#define CHECK(x) do { if (!(x)) { ++bad; std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)
}
int main() {
    static_assert(offsetof(Word, tags) == 32 && offsetof(Word, purpose) == 224 && offsetof(Word, event) == 256 && offsetof(Word, text) == 296 &&
                  offsetof(Word, table) == 808 && offsetof(Word, deed) == 1320 && offsetof(Word, can) == 1480 &&
                  offsetof(Word, did) == 2504 && offsetof(Block, live) == 2600 && offsetof(Live, how) == 48 &&
                  offsetof(Live, line) == 216 && offsetof(Live, row) == 2520 && offsetof(Live, will) == 3000 &&
                  offsetof(Block, scene) == 5752 && offsetof(Block, answered) == 8364 && sizeof(Block) == 9580, "as in talkdesk.py");
    auto a = std::make_unique<Live>(), b = std::make_unique<Live>();
    std::memset(a.get(), 0, sizeof(Live));
    CHECK(!take(*a, *b));                                   // nobody has written
    a->magic = kMagic; a->able = 1; a->talk = 5; a->turn = 2; a->state = Whole; a->beats = 9; a->rows = 7;
    for (auto& l : a->line) std::wmemset(l, L'x', 192);
    for (auto& r : a->row) std::wmemset(r, L'y', 80);
    CHECK(take(*a, *b) && b->beats == 4 && b->rows == 3 && std::wcslen(b->line[5]) == 191 && std::wcslen(b->row[2]) == 79);
    a->next = 3;
    CHECK(!take(*a, *b) && !b->magic && !b->beats);
    Word w = {};
    CHECK(!exchange(w, *b));                                // no companion in a test
    std::printf(bad ? "%d failed\n" : "open talk block: all passed\n", bad);
    return bad != 0;
}
