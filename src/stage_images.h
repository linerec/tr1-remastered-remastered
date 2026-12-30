// Several stages in memory at once (docs/STAGES.md, "Resident stages").
//
// Everything a loaded stage is, apart from what lies on the graphics card, is the .data of tomb1_orig.dll and its part
// of the level memory pool. The pool is ours (proxy.cpp, 512 MiB): each resident stage has a piece of its own there,
// so nothing in it ever moves. The .data (4 MiB) is copied out when a stage is laid aside and back in when it is
// taken up again. On the card a stage has its own meshes (their handles are in the .data) and its own three texture
// arrays (their names are in the exe).
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "trek_gate.h"
#include <functional>

namespace trmod {
namespace images {

// proxy.cpp: where the next level start takes its memory pool from.
extern uint8_t* g_pool;          // the block, null: the pool is still the exe's
extern uint8_t* g_pool_at;       // what a level start gets
constexpr uint32_t POOL_SIZE = 0x20000000;
bool pool_grant(int slot);       // memory behind a piece of the pool, which is only reserved until somebody needs it; 0: the first and large one

bool ready();                    // the pieces are there: a stage can be laid aside
int here();                      // the level whose stage is live (-1 none yet)
bool resident(int level);        // laid aside (not the live one)
int wears(int level);            // the outfit she has on in a stage laid aside: the player's choice for it; 0: it is not there

// A level is about to start the game's own way: what it loads becomes the live stage. The others are let go unless
// `keep`.
void starting(int level, bool keep);
// Loads `level` beside the live stage, which is as before afterwards. From its beginning, or from `block`, a save
// block of 0x6800 bytes. Takes as long as the files do (0.05 to 0.2 s). False: not loaded. `finish` runs while the
// new stage is the live one.
bool load(int level, const uint8_t* block, void (*finish)(int level) = nullptr);
// The live stage aside, the resident `level` live. What belongs to the run and not to a stage stays (k_run).
bool take(int level);
// The resident `level` live for a look, and back; what was changed in between is forgotten.
bool peek(int level);
void unpeek();
bool peeking();
// stage_two.inl: a stage of Tomb Raider II in the middle of a tick, and back. The live stage is the same to the byte afterwards.
struct Visit {
    trek::Trip* trip = nullptr;    // null for the single-level test
    std::function<void()> checkpoint;
    int level = 1;
    std::vector<uint8_t> block;   // that stage as she left it (TR2's own save block), empty: from its beginning
    uint8_t kit[0x30] = {};       // what she has, a start record of the first game: there and back
    int health = 1000, outfit = 0;
    const wchar_t *home_words = L"", *save_words = L"";   // the way home; that she cannot save there
    int seconds = 0;              // a test: she comes back after so long, a picture every three seconds
    bool finish = false;          // ... by finishing the stage
    std::string shots;
    uint32_t ticks = 0, kills = 0, secrets = 0;          // finished: what that game has written of it (secrets: bits)
    enum End { NotThere, Back, Finished, Out } end = NotThere;
};
#ifdef STAGE_BOX
inline bool two_own_way = false;  // the next visit plays the game's own sequence, to compare with
#endif
trek::Access check_two(const regions::Region& r, bool refresh);
#ifdef STAGE_BOX
trek::Access test_files(const wchar_t* dll, const wchar_t* root, const regions::Region& r);
#endif
bool two_there();                 // tomb2.dll is the known one
bool visit_two(Visit& v);
void film_of_two(const char* name);   // one of TR2's old films, while a stage of the first game is live
// One row per supported visitor. Unknown games never fall through to another engine.
struct Visitor {
    int game;
    trek::Access (*check)(const regions::Region&, bool refresh);
    bool (*open)();
    bool (*run)(Visit&);
    void (*film)(const char*);
    bool (*refuse)();
};
const Visitor* visitor(int game);
bool save_refused();              // she is away from Home and wants to save: it is not written, and the prompt says so
void drop(int level);
void drop_all();
const uint8_t* data(int level);  // its .data as laid aside: data(n) + (rva - DATA_LO)
uint8_t* data_mut(int level);
constexpr uint32_t DATA_LO = 0x105000, DATA_HI = 0x4FBB98;

}  // namespace images
}  // namespace trmod
