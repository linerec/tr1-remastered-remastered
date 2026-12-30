// "The other half": what its parts tell one another and the quest. The parts: boat (boat.h), lock (lock.h),
// strip and aeroplane (strip.h, plane.h), the parlour's little theatre (parlour.h).
#pragma once
#include <atomic>
#include <cstring>

namespace trmod { namespace venice {
// What has happened, set by the part it happened in, once and for good. quest.cpp keeps each as a flag of this name.
enum Mark { Stage, Lock, Strip, Landed, Marks };
constexpr const char* k_marks[Marks] = {"venice_stage", "venice_lock", "venice_strip", "venice_landed"};
inline std::atomic<unsigned> done{0};
inline void happened(Mark m) { done.fetch_or(1u << m); }
inline bool has(Mark m) { return done.load() >> m & 1; }

// How far the story is, written by the quest every tick (or by the test word `venice now BITS`). A part offers its piece only then,
// except the boat: once lent she is Lara's to use for ever.
enum Now : unsigned {
    Tray = 1,       // Signora Bassi has set the tray on the marble
    Lent = 2,       // Danny has lent the boat
    Bet = 4,        // the keeper has made his bet: from the yellow buoys through his gate in nineteen seconds
    Night = 8,      // the lamps lie at the strip and the aeroplane is on its way
    Aboard = 16,    // she may go aboard: the flight
};
inline std::atomic<unsigned> now{0}, test{0};
// How often the keeper's gate has shut before her. A word of his for each of the first three: flags venice_late_1 ...
constexpr const char* k_late[] = {"venice_late_1", "venice_late_2", "venice_late_3"};
inline std::atomic<int> late{0};
inline bool is(Now n) { return (now.load() & n) != 0; }
// Asked for from the list of places (warps.h): a piece is there at once, however far the story is, and nothing of it goes into the story.
inline std::atomic<unsigned> guest{0};
inline std::atomic<bool> called{false};
inline void call(unsigned pieces) { guest = pieces; called = true; }
inline bool visiting(Now n) { return (guest.load() & n) != 0; }
// One tick of the quest's: what has happened becomes a flag of the story, but nothing that a guest of the list did. Gives what `now` is to be.
struct Book {
    unsigned played = 0;                                                    // done as a guest
    template <class Flags, class Note> unsigned step(Flags& flags, bool anew, Note note) {
        if (anew) { done = 0; late = 0; guest = 0; called = false; played = 0; }
        const auto on = [&](const char* f) { return flags.count(f) != 0; };
        const auto told = [&] {
            unsigned n = 0;
            if (on("venice_parlour") && !on("venice_stage")) n |= Tray;
            if (on("venice_boat")) n |= Lent;
            if (on("venice_bet") && !on("venice_lock")) n |= Bet;
            if (on("venice_night") && !on("venice_landed")) n |= Night;
            if (on("venice_go")) n |= Aboard;
            return n | test.load();
        };
        const unsigned visit = guest.load() & ~told();                      // what the story itself does not offer now
        const bool again = called.exchange(false);
        constexpr unsigned piece[Marks] = {Tray, Bet, Night, Night};
        for (int i = 0; i < Marks; ++i) {
            const unsigned bit = 1u << i;
            if (visit & piece[i]) {
                if (again) done.fetch_and(~bit);
                if (has(Mark(i))) played |= bit;
                continue;
            }
            if (played & bit) { done.fetch_and(~bit); played &= ~bit; }
            if (has(Mark(i)) && flags.insert(k_marks[i]).second) note(k_marks[i]);
            if (on(k_marks[i])) happened(Mark(i));
        }
        if (visit & Bet) late = 0;
        for (int i = 0; i < 3 && i < late.load(); ++i) flags.insert(k_late[i]);
        return told() | visit;
    }
};
// Asked at the aeroplane's door, before the flight and not behind it: can she go from here? What stands in the way it says itself.
inline bool (*may_leave)() = nullptr;
} }
