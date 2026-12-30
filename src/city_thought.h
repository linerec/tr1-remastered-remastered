// The second small block between the game and the companion (laras_home/world/thoughtwire.py): minds one way, thoughts the
// other. The game says who is near Lara and how they are, out of minds::; the companion says first words and three questions
// for each of them, how an answer looks and sounds, what it has moved (which is handed to minds:: here), who will wait where,
// and what its models have used. The companion makes the block; without one nothing here does anything. The caller holds the
// companion's lock (residents.inl Channel). Control thread. No game, no renderer, no network.
#pragma once
#include <cstdint>

namespace trmod { namespace thought {
constexpr uint32_t kMagic = 0x33485454, kNobody = ~0u;      // "TTH3"
constexpr int kNear = 7, kMoves = 16, kWaits = 16, kOn = 16; // near: [0] the one she speaks to, then at most six candidates
enum : uint32_t { Sleeping = 1, Listening = 2, Rain = 4, Fog = 8, Snow = 16, Korean = 32, CarTalk = 64 };          // CarTalk times small::car_talk()
enum Next : uint8_t { Stay, Go, Along };                    // after an answer: he stays, goes on, walks a little way with her
enum Why : uint32_t { NoReason, Promised, Seeks, Brings, Avoids };
enum Governor : uint32_t { Off, Ready_, Low, Spent, Resting };

struct Words { wchar_t en[80], ko[80]; };
struct Ask { uint32_t magic, tick, minute, flags, pair[2]; float listened; uint32_t finished; };
struct Mind {
    uint32_t citizen;                                       // kNobody: this place is empty
    float score;
    uint8_t need[8], feel[8], stress, energy, mood, why_need;
    int8_t bond[5];                                         // trust liking respect fear debt
    uint8_t knows;                                          // Lara, from what is told of her: 1 not even the name, 2 the name, 3 the face; and Now::car times 4
    uint16_t talks;
    float since;                                            // minutes since they last spoke; below 0: never
    int8_t more[3]; uint8_t fame;                           // admiration envy wariness; how much he had seen of her, of 100
    Words why;
    struct Seen { float ago; uint8_t source, depth, feeling, strength; Words what; } seen[4];
    struct News { float ago; uint32_t from; uint8_t hops, lara, twist, pad; Words what; } news[2];
    // fame::facts, and fame::line of what he has heard (to somebody he takes for a stranger) and of the first thing he says to her
    wchar_t facts[402], tale[190], greet[128];
};
struct On { char id[20]; uint32_t place; };                 // an occasion (quest.h) with somebody in the street now, and the place he is nearest to
struct Give { uint32_t magic, owner, moved, spare; };       // moved: how many so far; the last kMoves stand in the ring
struct Ready { uint32_t citizen, language;                   // 1 Korean; +256: she has been told his name
    wchar_t first[128], ask[3][96]; };
// Act, Manner and Mien are city_people.h's, look is minds::Look's. act while he says it, then once or while he listens.
struct Shown {
    uint32_t serial, citizen;
    uint8_t act, then, hear, manner, mien, felt, look, next, tone, tells, source, state;
    int16_t voice[4];                                       // speed %, pitch in tenths of a semitone, loudness %, pause in ms
};
struct Line { uint32_t who; wchar_t text[192]; };
struct More { uint32_t pair[2], serial, spare; Line line[4]; };                 // how a talk overheard goes on
// due: the minute of what she has promised; of a secret given away (minds::Revealed), the citizen she has told
struct Moved { uint32_t citizen; int8_t scale[5]; uint8_t deed, promise, outcome, feel[8]; float due; uint32_t matter; };
struct Wait { uint32_t citizen, from, to, place, why; };
struct Budget { uint32_t state, hour, hour_most, day, day_most, requests, share, price; };        // tokens; share: % without a model
// Last six moves, claim sources, legal answer and legal rows. Metadata is ASCII, words UTF-16.
struct Frame {
    uint32_t serial,citizen;
    char meta[512];
    wchar_t line[192],claims[3][96],rows[3][80];
};
static_assert(sizeof(Frame)==1960,"thoughtwire frame");
bool connected();
struct Block {
    Ask ask;
    Mind near_[kNear];
    On on[kOn];
    Frame frame;
    Give give;
    Ready ready[kNear];
    Shown shown, beat;                                      // beat: the breath while a model writes
    wchar_t breath[32];
    More more;
    Moved moved[kMoves];
    Wait waits[kWaits];
    Budget budget;
};
static_assert(sizeof(Mind) == 3780 && sizeof(Ready) == 840 && sizeof(Shown) == 28 && sizeof(Moved) == 28 &&
              sizeof(Block) == 37220, "thoughtwire.py has the same layout");

struct Now {
    double minute = 0, town = 0;                            // of the minds, by the calendar; and town::minutes, by which her fame goes
    uint32_t tick = 0, flags = 0, with = kNobody;           // with: the citizen she speaks to
    uint32_t pair[2] = {kNobody, kNobody};                  // two she listens to, and for how long already
    float listened = 0;
    const Frame* frame = nullptr;
    const On* on = nullptr;
    int on_n = 0;
    uint32_t finished = 1u << 21;                                // chapters of the games: fame::finished()
    uint8_t (*car)(uint32_t citizen) = nullptr;             // of her open car: 1 he has seen it before, 2 and spoken of it, 4 heard of it, 8 it stands near him
};
void exchange(const Now& now);                              // opens the block if a companion holds one, writes, reads, applies
void lost();                                                // the companion is gone
void sleeping(bool on);                                     // she lies down in her lodging: the night belongs to those she met

// What the companion last said; null or zero without one.
const Ready* ready(uint32_t citizen);
const Shown* shown(uint32_t serial);
const Shown* beat(uint32_t serial, const wchar_t** breath = nullptr);
const More* more(uint32_t serial);
const Wait* waits(int& n);
Budget budget();                                            // any thread
void budget_text(wchar_t* out, int n, bool ko);             // one line of it for a menu; "" without a companion. Any thread.

// For tests: the two halves without a mapping.
void write(Block& b, const Now& now);
int read(const Block& b);                                   // how many of Moved were new and are applied
} }
