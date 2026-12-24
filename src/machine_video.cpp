#include "machine_video.h"
#if __has_include("city_rooms_trade.h")
#include <chrono>
#include <future>
#include <utility>
#include <vector>

#include "city_rooms_trade.h"
#include "shortage.h"

namespace trmod { namespace videotape {
namespace tapes = city::tapes;
namespace {
struct Made { int film = -1, turn = -1; bool there = false; std::vector<uint32_t> rgba; };
struct State { std::future<Made> next; Made now; };
State& st() { static auto* s = new State; return *s; }      // the last picture may still be under way when the game ends
}
int lent() { return tapes::lent().film; }
double length() { return tapes::length(); }
const uint32_t* frame(int film, double seconds, bool& over) {
    State& s = st();
    over = seconds >= tapes::length();
    const int turn = int(seconds * 12);
    if (s.next.valid() && s.next.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        if (!shortage::spare(shortage::Pages, [&] { s.now = s.next.get(); })) { s.now = Made(); s.now.film = film; s.now.turn = turn; }      // this one is not seen
    if (over) return nullptr;
    if (!s.next.valid() && (s.now.film != film || s.now.turn != turn))
        shortage::spare(shortage::Pages, [&] { s.next = std::async(std::launch::async, [film, turn] {
            Made m;
            m.film = film; m.turn = turn;
            m.there = tapes::picture(film, turn / 12. + .001, m.rgba) && m.rgba.size() >= 320u * 240u;
            return m;
        }); });
    return s.now.there && s.now.film == film && s.now.turn <= turn + 1 && s.now.turn > turn - 12 ? s.now.rgba.data() : nullptr;
}
std::wstring words(int film, double seconds, bool ko) {
    if (seconds < tapes::length()) return tapes::caption(seconds, ko);
    return seconds < tapes::length() + 7 ? tapes::verdict(film, ko) : std::wstring();
}
void saw() { tapes::saw(); }
} }
#else
namespace trmod { namespace videotape {
int lent() { return -1; }
double length() { return 0; }
const uint32_t* frame(int, double, bool& over) { over = true; return nullptr; }
std::wstring words(int, double, bool) { return {}; }
void saw() {}
} }
#endif
