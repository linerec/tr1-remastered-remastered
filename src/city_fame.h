// Lara's fame in Kingsmere: what she has really finished in the three games, how far that has got about, and who of the
// town would know her face, her name, or one of the things she did. laras_home/world/townsfolk/exploits.txt has the words.
//
// The one law: nothing of a chapter she has not finished is ever said, shown or hinted at, not even to somebody who asks.
// Every text that comes out of here belongs to a finished chapter; ask here and nowhere else.
//
// Nothing is ticked and nothing is stored about a citizen: what he knows is reckoned when asked, and twice asked is the same.
// The game's ledger is only read (interface + 0xAA8), the achievements only asked for. Any thread, unless said otherwise.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace trmod { namespace citizens { class Citizens; }
namespace fame {
// ---- the chapters, in the order of the three games. Bits of a uint32_t: bit(c).
enum Chapter : uint8_t {
    Peru, Greece, Egypt, Atlantis, Cat, Hive,                            // I; the two of its add-on
    GreatWall, Venice, Rig, Tibet, Xian, HomeAgain, Mask, Vegas,         // II; the two of its add-on
    India, Pacific, London, Nevada, Antarctica, Hallows, Artifact,       // III; a night's extra; its add-on
    Before,                                                              // five small journeys of hers, long over, before the first game: always finished
    Chapters
};
constexpr uint32_t bit(int c) { return 1u << c; }
const char* chapter_name(int c);                                         // "peru", as in exploits.txt; for tests and cards

uint32_t finished();                                                     // what may be spoken of: bits. A chapter is finished when its last level is
uint32_t under_way();                                                    // begun, some of its levels done: she is said to be there, nothing more (line Bound)
bool finished(Chapter c);
uint32_t done();                                                         // the same whatever the town may speak of: for doors, not for talk
uint32_t begun();                                                        // and what she has at least begun
// 0 the rich young lady from the big house who goes to such places and has written two books about it, 1 a column in the paper, 2 known in the
// county, 3 in the national news, 4 a face people know, 5 nobody asks who that is
int step();
float share();                                                           // of the grown-ups who would know her face on a good day, 0..1: .05 .09 .17 .30 .50 .80
float named();                                                           // who have heard of her: .25 from the start
double broke(int c);                                                     // the town's minute at which the news of it broke; below 0: known for long

// ---- the setting (panel, trr.ini [city] fame=)
enum Setting : uint8_t { ByProgress, Nobody, World, Settings };          // Nobody: they take her for somebody's niece; World: everybody knows her face, and still nobody tells what she has not done
int setting();
void set_setting(int i);
int changes();                                                           // counts up whenever anything above has changed: throw away what you keep

// ---- who knows what of her
enum Sort : uint8_t { Anybody, Pupil, Scholar, Docker, Clergy, Police, Dealer, Press, Shop, Old, Young, Traveller, Envious, Sorts };      // how he takes it; exploits.txt has a voice for each
enum Way : uint8_t { NoWay, BySet, ByPaper, ByWireless, ByTalk, ByTrade, ByBook, BySchool, Neighbour };        // how he came to know
struct Knows {
    bool name = false;                                                   // he has heard of a Lara Croft
    bool face = false;                                                   // he would know her if she stood before him
    uint32_t chapters = 0;                                               // which of the finished ones he has heard of; never another
    uint8_t best = 0xFF;                                                 // the Chapter he would bring up first; 0xFF none
    uint8_t wrong = 0xFF;                                                // the Chapter he has got wrong, as the papers did; 0xFF none
    uint8_t sort = Anybody, way = NoWay;
    uint8_t depth = 0;                                                   // 0 a name, 1 the headline, 2 has read it, 3 could give a talk about it
    float exposure = 0;                                                  // 0..1, before any temper: knows_of(citizen, Lara)
};
Knows knows(uint32_t citizen, double minute);                            // minute: the town's, as in city_mind.h
float exposure(uint32_t citizen, double minute);                         // knows().exposure alone: a look into a table, the same between two values of changes()
// Does he know her as she stands there now? The same answer for the rest of that hour.
struct Sight { float metres = 4, rain = 0, dark = 0, fog = 0; int crowd = 0; bool helmet = false, poster = false, back = false; };
bool recognises(uint32_t citizen, double minute, const Sight& s);

// ---- words, always whole and in the language asked for; empty: he has nothing to say to that
enum Ask : uint8_t {
    WhoIsShe,      // "Do you know who that is?" asked about her, she does not hear it
    ToHer,         // the first thing he says when he does speak to her
    AboutIt,       // she asks him what he has heard: his best chapter, right or wrong as he has it
    Doubt,         // he does not believe it (nobody can know what she saw alone)
    Sign,          // he would like her name on something: a bus ticket, a beer mat, a plaster
    Thanks,        // she has signed
    Pity,          // she has not, and he is polite about it
    Aside,         // to his neighbour, when she has gone by
    Bound,         // where she is said to be busy: a chapter she is in the middle of, the place and nothing more
    Asks
};
std::wstring line(uint32_t citizen, double minute, Ask what, bool ko);
// For a model: at most three facts of what HE knows, a line each, with "true", "as the papers had it" or "he doubts it" before it, and at
// the end what must not be said. Empty for somebody who has not heard of her.
std::wstring facts(uint32_t citizen, double minute, bool ko);
// Does this text name a place, a person or a find of a chapter she has not finished? (exploits.txt, names:) For whatever a model has written.
bool spoils(const wchar_t* text);

// ---- meeting her in the street: how often it may happen at all (third part: they glance once more and say nothing)
float meetings();                                                        // expected in a quarter of an hour of walking: .12 .25 .5 1 2 4
enum Meeting : uint8_t { NoMeeting, Glance, Nudge, AsksName, Photograph, ChildStares, KnowAll, Disapproves, Reporter, Meetings };
// Control thread. Asked about somebody close to her; what he would do if it were up to him, NoMeeting mostly. It keeps the measure by itself:
// never the same one twice in a day, never a second within two minutes, none while she rides, runs, or is in a talk.
struct Her { float x = 0, z = 0, speed = 0; bool riding = false, talking = false, armed = false, inside = false; };
Meeting meeting(uint32_t citizen, double minute, double seconds, const Her& her, const Sight& s);
void met(uint32_t citizen, double minute, Meeting what);                 // it was really played: counts against the measure
std::wstring words(uint32_t citizen, double minute, Meeting how, bool ko);        // what he says as it begins; Nudge: to his neighbour, she is past; empty: nothing (Glance)
void signed_(uint32_t citizen, double minute, bool yes);                 // the deeds "signed" and "refused": he keeps it, and tells it

// ---- the news of it: the evening half past six, the next morning the front page, a week of talk, letters, a shop window
enum Stage : uint8_t { Long, Tonight, FrontPage, Talk, Letters, Window };
struct Story { uint8_t chapter = 0xFF, stage = Long; double broke = -1; };
int stories(int day, float hour, Story* out, int room);                  // what is news at that moment, the freshest first; day of the year
enum Page : uint8_t { Headline, Standfirst, Letter, Bulletin, Wireless, Teletext, Card, Cutting, Book, Inside, Pages };
// Bulletin: read on television. Teletext: TITLE / line / line, 38 letters each, always English; the Korean is a caption. Card: in a shop window.
// Cutting, Book: only of Before, for the wall of the paper's office, for the library and the bookshop. Inside: the second paragraph.
std::wstring print(int chapter, Page where, int which, bool ko);         // which: 0.. while it is not empty

// ---- given in by others (null: a guess is made from his age, trade and hours)
struct Habits { uint8_t set = 0, paper = 0, wireless = 0, talk = 0, books = 0, trade = 0; uint8_t sort = Anybody; bool known = false; };    // 0..100 each
using Reader = bool (*)(uint32_t citizen, Habits& out);
void reader(Reader r);                                                   // CITIZENS: knows_of's channels

// ---- the machine behind it
void open(const citizens::Citizens* book);                // control thread, with the city
void close();
bool fed();                                                              // somebody has called tick() within the last second
void tick(double minute, double seconds);                                // control thread: looks at the ledger every two seconds
void rehearse(uint32_t bits, int setting);                               // tests and the test channel: as if these were finished; ~0u, -1: the truth again
void rehearse_news(int chapter, double minute);                          // after that: the news of it breaks now
struct Slot { uint32_t number = 0; uint8_t level = 0; };                   // a saved game: the how many-th of its game, and where; number 0: none
constexpr int kSlots = 32;                                               // each game has so many
// The game's book to chapters. slots: 3 x kSlots of the saved games, null: could not be read. III's London, islands and Nevada may be taken
// in any order, and the game marks all levels before the furthest save: without the slots such a chapter is only begun.
uint32_t from_bits(const uint32_t bits[3], const uint32_t whole[3], uint32_t* begun = nullptr, const Slot* slots = nullptr);
void rehearse_book(uint32_t one, uint32_t two, uint32_t three, const Slot* slots = nullptr);      // as rehearse(), with the game's own words, a bit a level
// A line or two for each level she has finished that does not close a chapter (levels.txt), in the paper of the next morning. day: of the year.
bool level_news(int day, bool ko, std::wstring& head, std::wstring& text);
int level_of(int game, int level);                                       // which chapter; -1
void rehearse_level(int game, int level);                                // tests: finished just now (game 0..2)
std::string story();                                                     // for the log
} }
