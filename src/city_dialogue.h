// The third small block between the game and the companion (laras_home/world/talkdesk.py): one talk that a model holds. The
// game says whose turn it is, what she has said and what is about them; the companion says what he answers, beat by beat while
// it is being written, how he looks with each, three things she might say next, what he adds when she is silent, his goodbye,
// and whether he stays. The companion makes the block; without one nothing here does anything, and the tables answer
// (city_ground.h). The caller holds the companion's lock. No game, no renderer, no network.
#pragma once
#include <cstdint>

#include "city_thought.h"

namespace trmod { namespace dialogue {
constexpr uint32_t kMagic = 0x314b4c54;                     // "TLK1"
constexpr int kWills = 2, kCast = 4;                         // things he chooses to do in one answer; people asked about one event
constexpr int kBeats = 4, kRows = 3, kSilent = 4, kBye = 5; // Live::how and line: his beats, what he adds, his goodbye
// First: he has spoken to her; Silent: he has said what he had ready; Before: somebody stands before her, no talk yet; Instead:
// table is what she heard in the place of the last turn's beats, else it was said beside them. Guest: somebody of an occasion:
// event is his name in the quest files, tags the rows of his [chat] that hold now (a0 a3), deed what he is called. Home, beside
// Guest: one of the people round the house: he is in residents.json, and turn 0 is his to open. Walked and Broke stand without On, for
// a second and a half after a talk: she has walked away from him while he was thinking or speaking; she has ended it before he had answered.
enum : uint32_t { Korean = 1, On = 2, First = 4, Silent = 8, Typed = 16, Before = 32, Instead = 64, Guest = 128, Home = 256, Walked = 512, Broke = 1024 };
constexpr uint32_t kAlien = 0xff00;                         // citizen of a Guest whom the town's book does not have
enum State : uint32_t { Nothing, Writing, Whole, Failed };
struct Word {
    uint32_t magic, talk, turn, citizen, flags, heard, minute, place;
    char tags[192], purpose[32], event[40];                 // tags: talkdesk.TAGS
    wchar_t text[256], table[256], deed[80];
    // What he could do here and now (townsfolk/wills.txt), for the companion to put before him: "walk_with;take_her_there=City Library|Nell's Cafe;
    // call_friend=Karen". did: what has become of what he chose last, and how it stands: "fetch_tea done", "take_her_there going", "sit_with_her refused".
    char can[1024], did[96];
};
// name: a will of the list, "" none; to: one of the names that stood after its =; beat: he begins it with this line of his (kBeats: after the last).
struct Chosen { char name[24], to[48]; uint32_t beat; };
struct Live {
    uint32_t magic, owner, able, talk, turn, state, next, beats, rows, goal, settled, spare;       // next: thought::Next; goal: a place and one; settled: his request, 1 yes, 2 no
    thought::Shown how[kBeats + 2];
    wchar_t line[kBeats + 2][192], row[kRows][80];
    Chosen will[kWills];
};
// Something has happened before several people, and each of them is asked once what he does about it. The game has already had them start, look
// or duck; what they choose comes a few seconds later, as it does with people. No answer: the list's own weights choose (city_will.h).
struct Actor { uint32_t citizen; float metres; char role[16], can[512]; };                 // role: city_focus.h; citizen kNobody: this place is empty
struct Scene { uint32_t magic, serial, minute, place, flags; char tags[128]; wchar_t event[160]; Actor cast[kCast]; };
struct Does { uint32_t citizen; Chosen will; thought::Shown how; wchar_t line[96]; };       // line: what he says as he goes, "" nothing
struct Answered { uint32_t magic, serial, state, spare; Does cast[kCast]; };
struct Block { Word word; Live live; Scene scene; Answered answered; };

bool exchange(const Word& word, Live& live);                // false, and live empty: nobody holds a block
bool take(const Live& from, Live& to);                      // what stands there, every text ended and every number in its bounds; false: no companion's
} }
