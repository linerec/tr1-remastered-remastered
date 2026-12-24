// What is left out when memory is short, or a file of the mod is refused. The game goes on without it.
//
// Every loader and every thread of ours goes through one of two doors:
//   shortage::open(what, megabytes, open, close)   opens a part: asks first whether so much memory can be had at all, catches what
//                                                  is thrown, calls close() to give back what was begun, and does not try again
//                                                  until the next level (anew()). True: it is open.
//   shortage::spare(what, f)                       a tick, a job, a hook: what is thrown ends this one, the next one comes as ever.
// One line in trr.log for each part and level; one plain sentence for the player (shortage_say.h), the gravest first.
// Checked by a build that lets every single request for memory fail once (TRR_SHORT, test/shortage_rig.cpp).
// Any thread. Header only, for the tests that stand alone.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <new>
#include <system_error>

namespace trmod {
#ifdef TRR_SHORT
bool short_refuses(size_t bytes);                          // test/shortage_rig.cpp
#endif
namespace shortage {
enum What : uint8_t { City, Folk, Rooms, Year, Machines, Physics, Lives, Loose, Country, Shapes, Relief, Sky, Sea, Sounds, Map, Pages, Stage, Shaders, Quests, Screen, Tick, Picture, Whats };
enum Why : uint8_t { NoMemory, BadFile, Fault, Card };           // Card: the graphics card cannot do it. No new installation helps there
enum Line : uint8_t { NoCity, NoFolk, NoRooms, SomePart, TownBroken, PartBroken, OldCard, Lines };        // the sentences
constexpr size_t kKeep = 300;                              // megabytes that stay free for the game itself and the graphics driver
struct Name { const char* name; Line line; };
inline const Name& name_of(What w) {
    static const Name k[] = {
        {"Kingsmere", NoCity}, {"its people", NoFolk}, {"its rooms", NoRooms}, {"the year in town", SomePart}, {"telephones and televisions", SomePart},
        {"what stands and falls in town", SomePart}, {"traffic and people's days", NoFolk}, {"trains, goods and other loose things", SomePart},
        {"the country's own ground", SomePart}, {"shapes, mist and light of the level", SomePart}, {"the depth of walls", SomePart}, {"the sky", SomePart},
        {"the sea", SomePart}, {"sounds", SomePart}, {"the map", SomePart}, {"a page", SomePart}, {"a stage beside this one", SomePart},
        {"a shader", SomePart}, {"the quests", SomePart}, {"something on the screen", SomePart}, {"a tick", SomePart}, {"a picture", SomePart}};
    static_assert(sizeof k / sizeof *k == Whats && Whats <= 32, "one name for each");
    return k[w];
}
struct State {
    std::atomic<uint32_t> out{0}, told{0};                 // What by bits: left out in this level; in the log already
    std::atomic<uint32_t> wait{0};                         // Line by bits: something for the player
    std::atomic<void (*)(const char*)> log{nullptr};       // proxy.cpp
};
inline State& state() { static State s; return s; }

// Could so much be had now? Asks for it and gives it back. (What a PC says of its free memory is without what its page file may yet grow to.)
inline bool room_for(size_t megabytes) {
#ifdef TRR_SHORT
    if (short_refuses(megabytes << 20)) return false;
#endif
    void* const p = VirtualAlloc(nullptr, megabytes << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (p) VirtualFree(p, 0, MEM_RELEASE);
    return p != nullptr;
}
// Another level: everything may be tried again. keep: What by bits, already asked for in this new one (rock.cpp, level_tick()).
inline void anew(uint32_t keep = 0) {
    State& s = state();
    const uint32_t left = s.out.fetch_and(keep) & keep;
    s.told.fetch_and(keep);
    uint32_t lines = 0;
    for (int w = 0; w < Whats; ++w) if (left >> w & 1) lines |= 1u << name_of(What(w)).line | 1u << PartBroken | 1u << OldCard;
    s.wait.fetch_and(lines);
}
inline bool out(What w) { return (state().out.load(std::memory_order_relaxed) >> w & 1) != 0; }
inline void leave(What w, Why why, const char* more = "") {                    // takes no memory
    State& s = state();
    const uint32_t bit = 1u << w;
    if (w < Quests) s.out |= bit;                          // a tick or a picture comes again by itself
    if (why == NoMemory) s.wait |= 1u << name_of(w).line;
    else if (why == Card) s.wait |= w == City ? 1u << OldCard : 0u;
    else if (w < Shapes) s.wait |= 1u << (w == City ? TownBroken : PartBroken);
    if (s.told.fetch_or(bit) & bit) return;
    static const char* const kWhy[] = {"not enough memory", "a file is refused", "it failed", "this graphics card cannot"};
    char line[300];
    const bool m = more && *more;
    _snprintf_s(line, _TRUNCATE, "shortage: %s: %s%s%s%s; left out, the game goes on", name_of(w).name, kWhy[why], m ? " (" : "", m ? more : "", m ? ")" : "");
    if (const auto f = s.log.load()) f(line);
}
inline Why reason(const std::exception_ptr& e, char* more, size_t n) {
    try {
        std::rethrow_exception(e);
    } catch (const std::bad_alloc&) {
        return NoMemory;
    } catch (const std::system_error& x) {                 // a thread that cannot be started
        strncpy_s(more, n, x.what(), _TRUNCATE);
        return NoMemory;
    } catch (const std::exception& x) {
        strncpy_s(more, n, x.what(), _TRUNCATE);
    } catch (...) {
    }
    return Fault;
}

template <class Open, class Close> bool open(What w, size_t megabytes, Open&& open_, Close&& close_) {
    if (out(w)) return false;
    if (megabytes && !room_for(megabytes + kKeep)) { leave(w, NoMemory, "asked beforehand"); return false; }
    try {
        return open_();
    } catch (...) {
        char more[96] = "";
        const Why y = reason(std::current_exception(), more, sizeof more);
        leave(w, y, more);
    }
    try { close_(); } catch (...) {}
    return false;
}
template <class F> bool spare(What w, F&& f) {
    try {
        f();
        return true;
    } catch (...) {
        char more[96] = "";
        const Why y = reason(std::current_exception(), more, sizeof more);
        leave(w, y, more);
    }
    return false;
}
// The same for a lock of Windows: let go of however one leaves.
struct Hold {
    SRWLOCK* l;
    bool shared;
    explicit Hold(SRWLOCK& k, bool look = false) : l(&k), shared(look) { if (look) AcquireSRWLockShared(l); else AcquireSRWLockExclusive(l); }
    void done() { if (!l) return; if (shared) ReleaseSRWLockShared(l); else ReleaseSRWLockExclusive(l); l = nullptr; }
    ~Hold() { done(); }
    Hold(const Hold&) = delete;
    Hold& operator=(const Hold&) = delete;
};
} }
