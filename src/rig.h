// "Four pulls": what its parts tell one another and the quest. The parts: the rescue off the slip (rescue.h), the pressure chamber
// (chamber.h), the ballroom on the sea bed (dive.h), the sea plane's run (seaplane.h).
#pragma once
#include <atomic>
#include <cstring>

namespace trmod { namespace rig {
// What has happened, set by the part it happened in, once and for good. quest.cpp keeps each as a flag of this name.
enum Mark { Line, Up, Bag, Float, Marks };
constexpr const char* k_marks[Marks] = {"rig_line", "rig_up", "rig_bag", "rig_float"};
inline std::atomic<unsigned> done{0};
inline void happened(Mark m) { done.fetch_or(1u << m); }
inline bool has(Mark m) { return done.load() >> m & 1; }

// How far the story is, written by the quest every tick (or by the test word `rig now BITS`). A part offers its piece only then;
// the ballroom's sea stays open for ever, the chamber and the practice launch once their piece is played.
enum Now : unsigned {
    Storm = 1,      // rockets over the town: the lifeboat lies off her slip with a man in her
    Sick = 2,       // Will Rudd lies in the chamber, Cuthbert Lowe is at the window
    Lost = 4,       // the bag hangs on the conductor's stand
    Ninth = 8,      // the sea plane is on the water off Shipley Wharf
    Told = 16,      // the journey is over and told: "Saved forty-two"
};
inline std::atomic<unsigned> now{0}, test{0};
inline bool is(Now n) { return (now.load() & n) != 0; }
// Which stop the chamber stands at and which of Will's answers is due: written by chamber, read by the quest for its lines.
inline std::atomic<int> stop{0};                                        // 1..4: flags rig_stop_1 ...
constexpr const char* k_stop[] = {"rig_stop_1", "rig_stop_2", "rig_stop_3", "rig_stop_4"};
// How often the sea plane has come round again because she missed it: flag rig_late_1.
inline std::atomic<int> late{0};
constexpr const char* k_late[] = {"rig_late_1"};
// Asked for from the list of places (warps.h): a piece is there at once, however far the story is, and nothing of it goes into the story.
inline std::atomic<unsigned> guest{0};
inline std::atomic<bool> called{false};
inline void call(unsigned pieces) { guest = pieces; called = true; }
inline bool visiting(Now n) { return (guest.load() & n) != 0; }
// She hangs on the strut and the machine has left the water: the journey may begin (quest.cpp gives it, float calls it once).
inline bool (*may_leave)() = nullptr;
inline void (*leave)() = nullptr;

// One tick of the quest's: what has happened becomes a flag of the story, but nothing that a guest of the list did. Gives what `now` is to be.
struct Book {
    unsigned played = 0;                                                    // done as a guest
    template <class Flags, class Note> unsigned step(Flags& flags, bool anew, Note note) {
        if (anew) { done = 0; stop = 0; late = 0; guest = 0; called = false; played = 0; }
        const auto on = [&](const char* f) { return flags.count(f) != 0; };
        const auto told = [&] {
            unsigned n = 0;
            if (on("rig_call") && !on("rig_line")) n |= Storm;
            if (on("rig_school") && !on("rig_up")) n |= Sick;
            if (on("rig_pier") && !on("rig_bag")) n |= Lost;
            if (on("rig_dark") && !on("rig_done")) n |= Ninth;              // whoever comes home without having been there may go again
            if (on("rig_home")) n |= Told;
            return n | test.load();
        };
        const unsigned visit = guest.load() & ~told();                      // what the story itself does not offer now
        const bool again = called.exchange(false);
        constexpr unsigned piece[Marks] = {Storm, Sick, Lost, Ninth};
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
        if (told() & Sick) for (int i = 0; i < 4 && i < stop.load(); ++i) flags.insert(k_stop[i]);
        if (told() & Ninth && late.load() > 0) flags.insert(k_late[0]);
        return told() | visit;
    }
};
}}
