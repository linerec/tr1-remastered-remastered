// What the people of the Kingsmere Courier and of Radio Kingsmere are at: tomorrow's front page, the board, the ticker, what is
// on the air and in what order, a record Lara has chosen, a sentence of hers that will stand in the paper. For the newsroom, the
// studio and whoever else wants to know. Pure data; every call from any thread unless it says otherwise.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace trmod {
namespace exchange { class Exchange; }
namespace press {
// ---- on the air (laras_home/city/radio.txt, citytape.cpp)
enum What : uint8_t { Silence, Music, Speech, Jingle, Advert };
struct OnAir {
    What what = Silence;
    bool music = false;
    int tune = -1;                                          // 0..8 of machine_synth.h, 9 and up: Christmas; -1 none
    float into = 0, length = 1;                             // of the present piece, seconds
    int host = -1;                                          // whose shift: 0 Marjorie Keel, 1 Toby Lark, 2 Ines Holt, 3 Gordon Mossop, 4 Prudence Amery
    bool other = false;                                     // it is not the host who speaks now: a caller, an advertisement
    std::wstring who, show, line;                           // the host, the programme, and the sentence now said (empty: none)
};
OnAir on_air(bool ko);
struct Order { float at = 0, length = 0; What what = Silence; bool now = false; std::wstring text; };       // at: seconds from now, below 0: begun
int order(Order* out, int room, bool ko);                   // these three minutes as they lie on the producer's desk
// She picks one of six records (tunes 0..5). false: one is on its way already. It begins when the sentence now said is over: a line, the
// record, a line; every radio of the town has it, and a tape that runs.
bool choose(int record);
struct Chosen { int record = -1; float seconds = 0; };      // below 0: until it starts; then its age; record -1: none, or over
Chosen chosen();
void loudspeaker(float left, float right);                  // control thread, every step: the programme in a room, dry; silent .3 s after the last call

// ---- the paper
std::wstring front(bool ko);                                // the headline that is out now
std::wstring board(int i, bool ko);                         // 0..5: what is chalked up for tomorrow; empty: the line is free
std::wstring wire(int i, bool ko);                          // 0 the newest of what the ticker has: ships, sky, roads, the town, her
// Six sentences to choose from (press.txt): one of them stands on tomorrow's front page with a misprint, and the day after there is a correction.
bool print_tomorrow(int line);                              // false: there is one for tomorrow
int given();                                                // which, -1 none
std::wstring saying(int line, bool ko);                     // the sentence itself, 0..5
// A page of the Courier of that day, as she reads it (courier's own size). lead false: the space of the main story is left free.
std::vector<uint32_t> sheet(int page, int day, bool lead, int& w, int& h);

// ---- Toby Ferris of the Courier has a question or two (laras_home/city/interview.txt). Control thread.
constexpr uint32_t kReporter = 1352;                        // of the citizens' book
bool asks();                                                // today he has something to ask: two days since the last time, or there is news of her
struct Asking {
    std::wstring line;                                      // what he says
    std::vector<std::wstring> rows;                         // what she can answer
    bool over = false;                                      // that was his last word
};
Asking begin(bool ko, bool gate = false);                  // gate: he has come out to the manor
Asking answer(int row, bool ko);                            // the row she has chosen; what he says to that
// What is made of it, in the paper of that day (0..364): a headline, one or two paragraphs. false: nothing.
bool interview(int day, bool ko, std::wstring& head, std::vector<std::wstring>& text);
// Her sentence at the editor's desk, in a frame: the day after with its misprint, one day later the correction.
bool box(int day, bool ko, std::wstring& head, std::wstring& text);
int gate_wish();                                            // tests: 1 he waits at the manor's gate now, 0 he does not, -1 by the calendar
int stamp();                                                // another number whenever something in the paper may have changed

// ---- the machines (control thread)
void tick(exchange::Exchange& x, float dt);
bool speaker(float& left, float& right);                    // what loudspeaker() asked for
bool test(const char* cmd);                                 // the test channel: press choose N | ask | answer N | print N | level G L | sees
} }
