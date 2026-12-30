// The pieces of "The other half" as the story offers them, and as the list of places does: a guest leaves nothing in the story.
#include "../src/venice.h"
#include <cstdio>
#include <set>
#include <string>
using namespace trmod::venice;
static int failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL %d: %s\n", __LINE__, #x); ++failed; } } while (0)
int main() {
    std::set<std::string> f;
    Book book;
    const auto tick = [&](bool anew = false) { return book.step(f, anew, [](const char*) {}); };
    CHECK(tick(true) == 0);
    // As a guest, before anything of it: played to the end, and the story still knows nothing.
    call(Tray);
    CHECK(tick() == Tray && !has(Stage));
    happened(Stage);
    tick(); tick();
    CHECK(f.empty() && has(Stage));
    call(Tray);                                             // asked for once more: from the beginning
    tick();
    CHECK(!has(Stage) && f.empty());
    happened(Stage);
    tick();
    // The story comes there itself: it is to be played for good.
    f.insert("venice_parlour");
    CHECK((tick() & Tray) && !has(Stage) && !f.count("venice_stage"));
    happened(Stage);
    tick();
    CHECK(f.count("venice_stage") && !(tick() & ~unsigned(Tray)));
    // The boat and the bet.
    call(Lent | Bet);
    CHECK(tick() == (Lent | Bet));
    late = 2; happened(Lock);
    tick();
    CHECK(!f.count("venice_lock") && !f.count("venice_late_1") && late == 0);
    guest = 0;
    tick();
    CHECK(!has(Lock) && !f.count("venice_lock"));
    f.insert("venice_boat"); f.insert("venice_bet");
    CHECK(tick() == (Lent | Bet));
    late = 1; happened(Lock);
    tick();
    CHECK(f.count("venice_lock") && f.count("venice_late_1"));
    // What is done stays done, and a guest may see it again all the same.
    call(Tray);
    tick();
    CHECK(!has(Stage) && f.count("venice_stage"));
    guest = 0;
    tick();
    CHECK(has(Stage));
    // The flight.
    call(Aboard);
    CHECK(tick() == (Lent | Aboard) && !f.count("venice_go"));
    // Another level or a loaded game: the guest is gone.
    CHECK(tick(true) == Lent && !guest);
    printf(failed ? "venice_test: %d FAILED\n" : "venice_test: all passed\n", failed);
    return failed != 0;
}
