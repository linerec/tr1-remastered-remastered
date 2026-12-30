// Stages that touch: the end of one is the beginning of the next, the same hall in both files. Lara walks through
// instead of being taken there (stages.cpp). This header is the sum of it: which halls, and how a place, a direction
// and a heading of one stage read in the other.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace trmod {
namespace stages {

// The earlier stage's frame into the later one's: `k` quarter turns (heading +0x4000 each), then `dx`, `dz` sectors
// of 1024 and `dy` clicks of 256. Found by matching the floors of all stages (docs/STAGES.md).
struct Rect { int x0, z0, x1, z1; };   // sectors, both ends in it
inline bool in(const Rect& r, int x, int z) {
    return (x >> 10) >= r.x0 && (x >> 10) <= r.x1 && (z >> 10) >= r.z0 && (z >> 10) <= r.z1;
}
struct Join {
    int from, to;       // the game's level numbers
    int k, dx, dz, dy;
    int x, z;           // the end trigger: its sector in the earlier stage
    // The rest in the earlier stage's sectors too. With both stages in memory she changes over where the hall is still
    // common to both and the camera behind her too: `on` into the later stage, `back` into the earlier one.
    Rect on, back;
    int shut_from[3];   // doors at that end of the hall that only one stage has (item numbers, -1 none): the dead front
    int shut_to[3];     // doors of the next stage, and the ones behind her in the next
    int room_from, room_to;   // the hall's room in each
    Rect mouth_on, mouth_in;  // the sectors at its ends that only the later, only the earlier stage has open
    bool by_to;         // the later stage draws the hall (else the earlier one)
    // A place where the game itself lets a fixed camera look on: she is gone from its picture, and the next one is a new
    // camera behind her. Nothing has to look alike, neither stage is drawn from the other. One way, as in the game.
    bool cut = false;
    bool begins = false;      // and she stands where the next stage begins (a shaft she drops into: no way to fall)
    int below = -128;         // clicks: only once she is so deep
};
constexpr int GATE_ROOM = 95, GATE_TUNNEL = 105;   // Lara's Home: an empty room of the sky, the mountain's tunnel

// Tomb Raider I. Chain by chain: Home and Peru, Greece, Egypt.
constexpr Join k_joins[] = {
    // Lara's Home, Caves: the mountain's tunnel, then the first cave (stage_gate.cpp gives Home its floor)
    {0, 1, 1, 53, 151, 78, 149, 19, {136, 18, 142, 21}, {144, 18, 150, 21}, {-1, -1, -1}, {-1, -1, -1},
     GATE_ROOM, 0, {148, 18, 148, 21}, {149, 18, 149, 21}, true},
    // Caves, City of Vilcabamba: the hall with the two doors
    {1, 2, 0, 34, -69, -32, 41, 81, {41, 82, 42, 83}, {41, 78, 42, 80}, {12, 13, -1}, {90, 91, -1},
     11, 90, {41, 84, 42, 84}, {41, 78, 42, 78}, false},
    // City of Vilcabamba, Lost Valley: the corridor with the bend
    {2, 3, 3, 54, 66, 3, 9, 28, {8, 27, 8, 27}, {10, 28, 10, 28}, {-1, -1, -1}, {1, -1, -1},
     87, 0, {8, 26, 8, 26}, {11, 28, 11, 28}, false},
    // Lost Valley, Tomb of Qualopec: the stair behind the waterfall
    {3, 4, 0, 5, -11, 0, 42, 72, {42, 69, 45, 72}, {37, 69, 40, 73}, {-1, -1, -1}, {32, -1, -1},
     50, 19, {46, 71, 46, 71}, {36, 73, 36, 73}, false},
    // St. Francis' Folly, Colosseum
    {5, 6, 1, 40, 61, -91, 27, 37, {26, 37, 26, 37}, {28, 37, 30, 37}, {91, -1, -1}, {55, -1, -1},
     46, 59, {25, 37, 25, 37}, {30, 37, 30, 37}, false},
    // Colosseum, Palace Midas: a long passage
    {6, 7, 0, 15, -63, 0, 34, 85, {34, 89, 34, 96}, {34, 80, 34, 86}, {-1, -1, -1}, {-1, -1, -1},
     58, 0, {34, 97, 34, 97}, {34, 80, 34, 80}, false},
    // Palace Midas, Cistern: the shaft behind the door of the three keys. Its floor is where the Cistern begins, its roof
    // the roof there; the turn is free.
    {7, 8, 1, 26, 89, -39, 15, 19, {15, 19, 15, 19}, {17, 19, 17, 19}, {-1, -1, -1}, {-1, -1, -1},
     1, 137, {15, 19, 15, 19}, {16, 19, 16, 19}, false, true, true, -2},
    // Cistern, Tomb of Tihocan: the flooded shaft and the tunnel at its bottom. It fills behind her.
    {8, 9, 1, 35, 40, 0, 38, 21, {38, 21, 38, 21}, {39, 21, 39, 21}, {-1, -1, -1}, {-1, -1, -1},
     70, 20, {38, 21, 38, 21}, {39, 21, 39, 21}, false, true},
    // City of Khamoon, Obelisk of Khamoon: the hall behind the locked double door (it leads back through that door only)
    {10, 11, 0, 4, -11, 0, 39, 48, {38, 50, 41, 52}, {40, 44, 40, 44}, {-1, -1, -1}, {25, 26, 27},
     49, 24, {42, 50, 42, 51}, {40, 43, 40, 43}, false},
    // Obelisk of Khamoon, Sanctuary of the Scion: the hall with double doors at both ends
    {11, 12, 2, 32, 68, -3, 23, 20, {19, 19, 21, 22}, {24, 19, 27, 22}, {0, 1, -1}, {69, 70, -1},
     9, 60, {18, 20, 18, 21}, {27, 20, 27, 21}, false},
};
constexpr int k_join_count = static_cast<int>(sizeof(k_joins) / sizeof(k_joins[0]));

static_assert(k_join_count <= 16, "stage_view.cpp keeps a bit for each");
inline const Join* join_from(int level) {
    for (const Join& j : k_joins)
        if (j.from == level) return &j;
    return nullptr;
}
// Where a stage begins: Lara's item in its file, x y z, room, quarter turns.
struct Begin { int x, y, z, room, yaw; };
constexpr Begin k_begin[] = {
    {0, 0, 0, -1, 0},
    {75264, 3072, 3584, 0, 0}, {78336, -1024, 12800, 90, 0}, {27136, -256, 77312, 0, 2}, {46592, 6272, 64000, 19, 1},     // Peru
    {17920, 0, 40448, 55, 1}, {79360, 0, 34304, 59, 0}, {50688, -512, 18944, 0, 0}, {46592, -8448, 76288, 137, 2},        // Greece
    {57856, -3328, 1536, 19, 0},
    {27136, 0, 6656, 0, 0}, {45568, 0, 37376, 24, 0}, {9728, -512, 49664, 60, 1},                                         // Egypt
    {49664, -5504, 1536, 86, 0}, {57856, 10240, 11776, 12, 0}, {58880, -15616, 11776, 36, 1},                             // the island
    {38400, -12928, 9728, 0, 0}, {96768, -1152, 57856, 26, 3}, {51712, -31232, 64000, 15, 1}, {32256, -3584, 44544, 17, 2},   // Unfinished Business
};
constexpr int k_begin_count = static_cast<int>(sizeof(k_begin) / sizeof(k_begin[0]));
// Is a point of the earlier stage at its end? (A level can end elsewhere too: the game's own cheat, the editor.)
inline bool at_end(const Join& j, int x, int z) {
    const int dx = (x >> 10) - j.x, dz = (z >> 10) - j.z;
    return dx >= -2 && dx <= 2 && dz >= -2 && dz <= 2;
}
inline const Join* join_to(int level) {
    for (const Join& j : k_joins)
        if (j.to == level) return &j;
    return nullptr;
}

struct Way {   // a join, walked in either direction
    int k = 0, x = 0, y = 0, z = 0;   // quarter turns, then units
    static Way on(const Join& j) { return {j.k & 3, j.dx * 1024, j.dy * 256, j.dz * 1024}; }
    static Way back(const Join& j) {
        Way w;
        w.k = (4 - (j.k & 3)) & 3;
        int32_t p[3] = {0, 0, 0};
        on(j).point(p);
        w.point(p);             // the turn undone: what is left is the shift
        w.x = -p[0];
        w.y = -p[1];
        w.z = -p[2];
        return w;
    }
    void point(int32_t* p) const {
        for (int i = 0; i < k; ++i) {
            const int32_t x0 = p[0];
            p[0] = p[2];
            p[2] = 1024 - x0;
        }
        p[0] += x;
        p[1] += y;
        p[2] += z;
    }
    void direction(int32_t* d) const {
        for (int i = 0; i < k; ++i) {
            const int32_t x0 = d[0];
            d[0] = d[2];
            d[2] = -x0;
        }
    }
    int16_t heading(int16_t yaw) const { return static_cast<int16_t>(static_cast<uint16_t>(yaw + k * 0x4000)); }
};

inline Way then(const Way& a, const Way& b) {   // a, and then b
    Way w;
    w.k = (a.k + b.k) & 3;
    int32_t p[3] = {0, 0, 0}, q[3] = {0, 0, 0};
    a.point(p);
    b.point(p);
    w.point(q);
    w.x = p[0] - q[0];
    w.y = p[1] - q[1];
    w.z = p[2] - q[2];
    return w;
}

inline Way inverse(const Way& a) {
    Way w;
    w.k = (4 - a.k) & 3;
    int32_t p[3] = {0, 0, 0};
    a.point(p);
    w.point(p);                // the turn undone: what is left is the shift
    w.x = -p[0];
    w.y = -p[1];
    w.z = -p[2];
    return w;
}

// proxy.cpp, once: hooks the level runner's surroundings. False: [stages] enabled=0, or something is not as expected;
// the game's own flow stays.
bool install();
// Before the game's level runner starts a level (0x19: the one in the save block): what the runner is to be given.
// 0 for another number: it is Lara's Home that starts.
int starting(int number);
// After the game's level runner returned: the stage she goes on into (0: home), or -1 (the result stands).
bool after_the_end();
int film(const char* name, bool live = false);         // an old film of the first game is due: ours instead, or the old one (film_hook.h)
int next_stage(int result);
// A test's start: the level's films are left out.
bool quiet_start();
// Do stages touch in this run: [stages] enabled and resident (stage_near.inl).
bool joined();
// The level whose air she is in: in a hall that two stages share the one that draws it, else the live one.
int air_level();
// A level's places into those of the first stage of its chain: what is made from noise by place goes on unbroken.
Way to_base(int level);
// What belongs to the run and not to the game's own save: which levels she has been in and finished, and how many of
// each one's kills are in the total already.
struct Run {
    int32_t kills[32] = {};
    uint32_t finished = 0, seen = 0;
    uint8_t kit[0x30] = {};    // her weapons and packs while she is at home (a start record), all zero: none
    int32_t left_x = 0, left_z = 0;           // where in Kingsmere her last journey began: there she steps off again
    int16_t left_room = -1, left_yaw = 0;     // -1: none yet
};
Run run_now();
bool been_in(int level);
bool been_on_the_wall();          // she has gone through the tower's door to the Great Wall in this life (behind its films). Any thread
bool on_foot(int level);          // that stage lies beside the live one: she walks there, nothing has to end

// stage_saves.cpp: the stages left behind, in a file beside the save slot. Blocks are the game's save blocks, by level.
using Blocks = std::map<int, std::vector<uint8_t>>;
void saves_tick();                                     // the hook on the slot's writing
bool slot_test(int slot, const uint8_t* block);        // testctl: the same way the game writes slot N, but for its file
bool write_beside(int slot, const uint8_t* block);
bool read_beside(const uint8_t* block, Run* run);      // the block that is being loaded: finds its file
const uint8_t* block_of(int level);                    // from that file, null: she has not been there
void forget_block(int level);                          // -1: all
void keep_home();                                      // she comes home: the stages into home.trs
bool recall_home(Run* run);                            // Home starts: from there, or from what recall_from() has read
void keep_beside(const std::wstring& dir, unsigned long long id);    // home_resume.inl: beside a save of Home's journal
void recall_from(const std::wstring& dir, unsigned long long id);    // and before such a save is loaded
bool recalling();
void lay_by();                                         // the stages leave memory, what she did in them does not
void note_entry();                                     // she has come into the live stage on foot: where she starts if she dies in it
bool entry_known(int level);
bool finished(int level);                              // she has come past the end of that stage in this life
bool finished_two(int level);                          // ... a stage of Tomb Raider II
std::wstring region_done(const char* region, bool ko); // stage_saves.cpp: into the book of the regions, what to say of it
void record_of_two(int level, uint32_t* ticks, uint32_t* kills, uint32_t* secrets);  // of a stage she finished in this life (1 to 18)
void record_of(int level, uint32_t* ticks, uint32_t* kills, uint32_t* secrets);      // as the game keeps it
std::vector<uint8_t> two_block(int level);             // a stage of Tomb Raider II as she left it, empty: not been there
bool has_two(int level);                               // there is one
void keep_two(int level, const std::vector<uint8_t>& block);
bool start_as_entered(int level);                      // the save block for the runner's level 0x19
bool start_as_left(int level);
void run_part_back();

// stage_view.cpp: both stages of a join drawn while their hall is seen.
bool view_install();
bool open_view(const Join& j);   // both are in memory
void close_views();
bool build_gate(const Join& j);  // stage_gate.cpp: Home's part of the first join
void warm_view(int level);       // a stage laid aside, drawn once unseen
bool view_test(const char* cmd);
// quest.cpp, "chapter wall": through the tower's door into Tomb Raider II's Great Wall and back ([stages] great_wall=0: another game, as in the original).
// False: that is off, or cannot be: the exe changes over to the other game as before.
bool to_the_wall();
bool depart(int region, int level, bool testing);      // a row of regions.h; level -1: where she left off, or its first
bool leaving();                                        // a journey has been asked for and has not begun: its film is still running
// testctl: `stage ...` (stages.cpp).
bool test(const char* cmd);
// Only in a test: out of the running Home, what a choice in the menu does. 0: Lara's Home (its film, Home, the story from its
// beginning); 1: New Game (its films, Caves). Nothing is saved. Any thread, taken with the next tick; false: not now.
bool from_the_menu(int number);
// A step of such a start for the log, with the milliseconds since the choice; without one nothing. Any thread.
void menu_step(const char* what);

}  // namespace stages
}  // namespace trmod
