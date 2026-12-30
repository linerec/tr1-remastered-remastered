// Which pass the card is at: for the measuring line (rock.cpp, [rock] profile=1) and tools/cityview.cpp. A pass says part(Name)
// as it begins and part(None) at its end; the time until the next word is its own. Nobody listening, it costs a comparison.
#pragma once
#include <atomic>
#include <chrono>
#include <cstring>
namespace trmod { namespace card {
enum Part : int { None, Lists, ShadowNear, ShadowMid, ShadowFar, Depth, Plain, Windows, Special, Leaves, Moving, Fronts, People, Hair, Panes, Loose, Rooms, Glass, Year,
                  Machines, SkyCopy, SceneCopy, Occlusion, Fill, Bloom, Smooth, Finish, Froxels, Sea, Country, Sheet, Overlay, Overhead, Bounce, Parts };
inline const char* const kName[Parts] = {"the game and its rooms", "lists and poses", "shadow near", "shadow mid", "shadow far", "depth first", "plain", "windows", "special", "leaves", "moving", "far fronts",
    "people", "hair", "car windows", "loose", "rooms", "room glass", "year", "machines", "sky copy", "scene copy", "occlusion", "sky and haze", "bloom",
    "edges", "last pass", "froxels", "sea", "country", "sheet", "overlay", "from above", "bounced light"};
inline void (*listener)(int) = nullptr;
// For comparing on one spot ("trial N" on the test channel, "trials A B" in cityview); 0 is what players have.
// 1: the city's old way, one program for everything and no depth beforehand; 2: the finish reads a copy of the picture, the sky behind it is as large as the picture;
// 4: the governor keeps its hands off, as it must while one measures; 8: things vanish and change their mesh as near as at 1080 lines;
// 16 32 48 64: as if the governor had taken one to four steps (cityview only); in the game 32: all of the country's ground, also behind her;
// 64: the sea, whether any of it is in the picture or not; 512: every point painted by itself (city_rate.inl); 256: Kingsmere without its bounced light and the finish that goes with it.
inline std::atomic<int> trial{0};
// "card N" on the test channel: the governor and Auto believe that a picture took the card N percent of what it did. A weaker card, on this one.
inline std::atomic<int> percent{100};
// "card N T": and as if Auto had chosen quality T for it (0 Lowest to 4 Ultra). Not kept in trr.ini; -1: nothing asked.
inline std::atomic<int> tier{-1};
inline void (*between)() = nullptr;             // whoever has something to see to between two passes (overlap.inl)
inline void part(int p) { if (between) between(); if (listener) listener(p); }

// A ring of four pictures' timestamps, read when they are there and never waited for.
struct Clock {
    using Gen = void(__stdcall*)(int, unsigned*);
    using Count = void(__stdcall*)(unsigned, unsigned);
    using Int = void(__stdcall*)(unsigned, unsigned, int*);
    using Long = void(__stdcall*)(unsigned, unsigned, unsigned long long*);
    Gen gen = nullptr; Count count = nullptr; Int get = nullptr; Long time = nullptr;
    enum { Marks = 512, Ring = 4 };       // at Home the 128 of before ran out, and all that came after went to the last one's account
    unsigned query[Ring][Marks] = {};
    int what[Ring][Marks] = {}, n[Ring] = {}, slot = 0;
    double sum[Parts] = {}, last[Parts] = {};   // milliseconds, over `pictures`; of the last one read
    unsigned pictures = 0;
    bool fresh = false;             // turn() has read one
    // The processor's share of the same: from one word to the next on this thread. None: the game itself, its drawing, our hooks in it.
    double busy[Parts] = {}, wait = 0;      // wait: from stop() to turn(), the handing over and the monitor
    unsigned rounds = 0;
    std::chrono::steady_clock::time_point since{};
    int doing = -2;
    void hand(int p) {
        const auto now = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(now - since).count();
        if (doing >= 0) busy[doing] += ms; else if (doing == -1) wait += ms;
        since = now;
        doing = p;
    }
    bool ok() const { return gen && count && get && time; }
    void mark(int p) {
        if (doing != p) hand(p);
        if (!ok() || n[slot] >= Marks) return;
        if (!query[0][0]) for (auto& q : query) gen(Marks, q);
        if (n[slot] && what[slot][n[slot] - 1] == p) return;
        count(query[slot][n[slot]], 0x8E28);
        what[slot][n[slot]++] = p;
    }
    void stop() { mark(-1); }       // the picture is done: what follows is nobody's
    // Between two pictures.
    void turn() {
        if (!ok()) return;
        stop();
        slot = (slot + 1) % Ring;
        const int m = n[slot];
        int there = 0;
        if (m > 1) get(query[slot][m - 1], 0x8867, &there);
        fresh = there != 0;
        if (there) {
            memset(last, 0, sizeof last);
            unsigned long long was = 0, now = 0;
            time(query[slot][0], 0x8866, &was);
            for (int i = 1; i < m; ++i, was = now) {
                time(query[slot][i], 0x8866, &now);
                if (now > was && what[slot][i - 1] >= 0) last[what[slot][i - 1]] += double(now - was) * 1e-6;
            }
            for (int i = 0; i < Parts; ++i) sum[i] += last[i];
            ++pictures;
        }
        n[slot] = 0;
        ++rounds;
        mark(None);
    }
    void clear() { memset(sum, 0, sizeof sum); memset(busy, 0, sizeof busy); wait = 0; pictures = rounds = 0; }
};
} }
