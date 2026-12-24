// What is left out when memory is short (src/shortage.h), what the log says of it and what the player is told (shortage_say.h).
#include <cstdio>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "../src/shortage_say.h"
using namespace trmod::shortage;
namespace {
int bad = 0;
void check(bool ok, const char* what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
std::vector<std::string> lines;
const auto nothing = [] {};
bool none() { throw std::bad_alloc(); }
}
int main() {
    state().log = [](const char* s) { lines.push_back(s); };
    int opened = 0, closed = 0;
    // ---- a part
    check(open(City, 0, [&] { ++opened; return true; }, [&] { ++closed; }) && !out(City) && !closed, "a part that opens is there");
    check(!open(Folk, 0, [&] { ++opened; return none(); }, [&] { ++closed; }) && out(Folk) && closed == 1, "no memory: what was begun is given back, it is left out");
    check(!open(Folk, 0, [&] { ++opened; return true; }, nothing) && opened == 2, "and not tried again in this level");
    check(!open(Rooms, size_t(1) << 40, [&] { ++opened; return true; }, nothing) && out(Rooms) && opened == 2, "what can never be had is not even begun");
    check(lines.size() == 2 && lines[0].find("its people: not enough memory") != std::string::npos, "one line for each");
    leave(Folk, NoMemory);
    check(lines.size() == 2, "and only one");
    check(!open(Year, 0, [&]() -> bool { throw std::runtime_error("odd"); }, [&] { throw std::bad_alloc(); }) && lines.back().find("it failed (odd)") != std::string::npos,
          "another fault is called one, and a close that throws harms nobody");
    check(!open(Sky, 0, [] { return false; }, nothing) && !out(Sky), "a file that is refused is its owner's to tell");
    // ---- a tick
    int ticks = 0;
    for (int i = 0; i < 3; ++i) spare(Tick, [&] { ++ticks; none(); });
    check(ticks == 3 && !out(Tick) && spare(Tick, nothing), "a tick that ends early comes again");
    // ---- a lock
    SRWLOCK lock = SRWLOCK_INIT;
    spare(Tick, [&] { const Hold hold(lock); none(); });
    const bool open_ = TryAcquireSRWLockExclusive(&lock) != 0;
    if (open_) ReleaseSRWLockExclusive(&lock);
    check(open_, "a lock is let go of however one leaves");
    { Hold hold(lock, true); hold.done(); hold.done(); }
    // ---- from other threads
    std::vector<std::thread> crew;
    std::atomic<int> no{0};
    for (int i = 0; i < 4; ++i) crew.emplace_back([&] { for (int k = 0; k < 500; ++k) no += !spare(Tick, [] { none(); }); });
    for (auto& t : crew) t.join();
    check(no == 2000, "from four threads at once");
    // ---- the player: the gravest first, one at a time, twice at most
    uint64_t ms = 1000;
    const wchar_t* a = say(false, ms);
    check(a && wcsstr(a, L"streets"), "the empty streets before the shut doors");
    check(!say(false, ms + 100), "one at a time");
    const wchar_t* b = say(true, ms + 9500);
    check(b && b[0] > 0x3000, "then the doors, in Korean if she plays in Korean");
    leave(City, NoMemory);
    const wchar_t* c = say(false, ms + 19000);
    check(c && wcsstr(c, L"for Kingsmere"), "who has no town is told that");
    check(!say(false, ms + 29000), "and nothing smaller besides");
    check(say(false, ms + 80000) != nullptr && !say(false, ms + 200000), "a second time after a minute, not a third");
    // ---- another level
    anew();
    check(!out(City) && !out(Folk) && !state().out, "in another level all may be tried again");
    check(!say(false, ms + 400000), "and nothing of the last one is told");
    leave(Country, BadFile, "cut short");
    leave(Folk, NoMemory);
    anew(1u << Country);
    check(out(Country) && !out(Folk), "but not what was asked for in this one already");
    const wchar_t* d = say(false, ms + 500000);
    check(d && wcsstr(d, L"install the mod again") && wcsstr(d, L"part of"), "and that is still told");
    anew();
    leave(City, Card, "needs OpenGL 4.5");
    check(out(City) && lines.back().find("this graphics card cannot") != std::string::npos, "an old card is no damaged file");
    const wchar_t* e = say(false, ms + 900000);
    check(e && wcsstr(e, L"graphics card") && !wcsstr(e, L"install"), "and nobody is sent to install again");
    anew();
    check(!say(false, ms + 910000), "and who has no town for it is told nothing smaller");
    anew();
    leave(Folk, Card, "shaders");
    check(!say(false, ms + 990000), "a part the card refuses is only in the log");
    for (int i = 0; i < Whats; ++i) if (!name_of(What(i)).name[0] || name_of(What(i)).line >= Lines) check(false, "every part has a name and a line");
    check(second_game(true)[0] > 0x3000 && wcsstr(second_game(false), L"not saved"), "a second game says so");
    printf("RESULT: %s\n", bad ? "FAILED" : "ALL PASS");
    return bad != 0;
}
