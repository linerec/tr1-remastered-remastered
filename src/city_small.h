// Small talk without a companion: what the people of Kingsmere say to what anybody asks anybody, out of the same tables and by the
// same rules as laras_home/world/townsfolk/small.py (city_small_words.inl is made of them by world/small_words.py). What stands in
// citizens.dat, his name, his worries, his years, stays citizens::Citizens' to say; this has the rest: the weather, the match, the
// day, the town, and a question back. No game, no renderer. Control thread. test/city_small_test.cpp.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "city_citizens.h"
#include "city_thought.h"

namespace trmod {
namespace minds { struct State; struct Bond; }
namespace small {
// All that holds at the minute she speaks to him; the caller fills it (city_life.cpp).
struct Now {
    uint32_t citizen = ~0u;
    int day = 0, minute = 0;                                // days since 29 March 1997; the town's clock, 0..1439
    bool ko = false, rain = false, fog = false, snow = false, hot = false, holiday = false;      // holiday: the schools are shut on a weekday
    const citizens::Place* at = nullptr;                    // the net's places, and the one he stands by
    int here = -1;
    const walkers::Line* doing = nullptr;                   // what his day has him at; null: not known
    bool there = false;                                     // he has arrived
    const minds::State* state = nullptr;
    const minds::Bond* bond = nullptr;
    uint8_t knows = 1;                                      // of Lara: 1 not even a name, 2 the name, 3 he would know her face
    std::wstring tale;                                      // what he has heard of her
    std::wstring deed[2], told[2];                          // what she did, English and Korean as minds::deed_words() has it: with his own eyes, and told
    std::wstring mine;                                      // what she has done to him himself, as he says it to her face (minds::to_her)
    std::wstring met;                                       // and after that, if she asks whether they have met (minds::met_her)
    float deed_ago = 0;                                     // minutes
    bool deed_good = false;
    std::wstring teller;                                    // who told him, as he calls him
    bool waiting_together = false;
    bool panel = true;                                      // she has the rows for an answer, should he ask her something
    const thought::On* on = nullptr;                        // the occasions with somebody in the street now (small_hints.txt)
    int on_n = 0;
    uint8_t car = 0;                                        // of her open car (small_car.txt): CarHere ..
    std::wstring carsrc;                                    // who close to him has seen it, as he calls him; only if he has not
    uint32_t carfrom = ~0u;                                 // and which citizen that is
};
// His answer, or "" if citizens.dat knows it better (his name, his worry). deep: as in Citizens::answer.
std::wstring answer(const citizens::Citizens& book, const Now& now, const wchar_t* question, int& deep);
// What she can say to him now: at most three rows; while he waits for her answer, the answers.
std::vector<std::wstring> rows(const citizens::Citizens& book, const Now& now);
// Two who stand and talk, overheard (small_pairs.txt): who says what, in turn; a and b may change places. Empty: nothing fits, or one of them is a child.
std::vector<std::pair<uint32_t, std::wstring>> pair(const citizens::Citizens& book, const Now& a, const Now& b);
// He and Lara have touched in the street (small_touch.txt, "touch_by" ..): what he says, "" nothing. times: how often they have met like that
// lately; seconds: of a clock that only runs. No line comes twice within ten minutes, whoever says it, and in a throng there is a breath between two.
std::wstring touch(const citizens::Citizens& book, const Now& now, const char* key, int times, double seconds);
// ---- her open car of 1935 (small_car.txt)
enum CarIs : uint8_t { CarHere = 1, CarStop = 2, CarMarket = 4 };                // it stands or runs near by; by a bus stop; in the market
void car_seen(uint32_t citizen, double minute);             // with his own eyes, just now
bool car_known(uint32_t citizen, double minute);            // he has seen it, before or now
// What he says to her about it in the street: key "car_pass" "car_boys" "car_year" "car_kerb" "car_law" "car_rival" "car_ear". "" if he has had his
// say within the day, or nothing fits. And "car_horn", whenever she has sounded it.
std::wstring car(const citizens::Citizens& book, const Now& now, const char* key);
// Which of the seven he would say, by what he is; eager: how much he wants to, 0 not at all. stands: it is parked; idles: its engine can be heard at rest.
const char* car_role(const citizens::Citizens& book, uint32_t citizen, bool stands, bool idles, float& eager);
uint32_t car_teller(const citizens::Citizens& book, uint32_t citizen, int day, double minute);      // who of those close to him has seen it, ~0 nobody; not if he has himself
// For the companion: 1 seen before, 2 and spoken of it, 4 heard of it; of the whole town: 1 the mechanic's word has gone round, 2 the constable's, 4 the rival's.
uint8_t car_bits(uint32_t citizen, double minute);
uint8_t car_talk(double minute);
bool waits(uint32_t citizen);                               // he has asked her something
// How he has said the last of what answer() gave, or would say what it left to citizens.dat: his gesture, his face, his ear for her. serial 0: nothing yet.
const thought::Shown& shown();
// Somebody who is in town on an occasion, asked in her own words (small_guests.txt). rows: what his [chat] has, asked or not: the
// question, the answer. Which of them she means, -1 none; and what he says when it is none of them, "" if he is not to be asked.
int guest_row(const std::wstring& question, const std::vector<std::pair<std::wstring, std::wstring>>& rows, bool ko);
std::wstring guest_answer(const char* npc, const std::wstring& question, bool ko);
bool guest_talks(const char* npc);
// What she has answered the people, kept behind the minds in their file (city_mind_play.cpp): save() adds it to the bytes, load() reads it off
// their end and gives how many bytes are the minds'; of a file without it all of them.
void save(std::vector<uint8_t>& out);
size_t load(const uint8_t* bytes, size_t n);
void forget();                                              // everybody, everything: another town, or a test

// ---- for the test
// The key of the topic a question comes to, "" none; plain: it can hardly mean anything else.
const char* matched(const std::wstring& question, bool ko, bool& plain);
std::wstring line(const citizens::Citizens& book, const Now& now, const char* topic);
bool holds(const char* conditions, const std::vector<std::string>& tags, int age, int doy, int hour, int date);
std::wstring of_you(const std::wstring& deed);              // the deed in Korean as it is told, "Lara-ga ...-ssda" -> what one says to her face, before an ending: "...-syeoss"; "" if she is not the one who did it
void particles(std::wstring& s);
int saturday(int doy);                                      // as in city_mind.cpp
int topics();
const char* topic_key(int i);
} }
