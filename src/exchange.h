// Kingsmere's telephone exchange and everything that hangs on it: one clock, one table of numbers, the tones, the
// money, who is in at which hour, answerphones, the paging bureau, and the list of what happened that teletext and the
// radio read from. No game access, no drawing, no sound: test/exchange_test.cpp drives it, machines.cpp plays it.
//
// Facts of the network (tones, cadences, services) are those of Britain in 1997; every name and number is ours. The
// numbers lie in the range kept free for drama (01632 960000 to 960999).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace trmod { namespace exchange {

// ---------------------------------------------------------------------------------------------------- the one clock
struct Now {
    int day = 87;                     // days since 1 January 1997 (almanac.h); goes on past the year's end
    double second = 8 * 3600.;        // of that day
    int hour() const { return int(second) / 3600; }
    int minute() const { return int(second) / 60 % 60; }
    int stamp() const { return day * 1440 + int(second) / 60; }        // minutes, for saving
};
struct Air {                          // what the city's sky is doing (home_weather.h, almanac.h)
    float rain = 0, snow = 0, wet = 0, cover = 0;
    bool ko = false;                  // the notes are in Korean
    uint8_t road = 0, road_street = 0;                  // the roads now, for the radio: tape::Road, and the street's number plus one
    float wind = .2f, fog = 0, cloud = 0, warm = 12;    // 0 calm .. 1 storm; degrees
};

// ---------------------------------------------------------------------------------------------------- tones
enum class Tone : uint8_t { None, Dial, Ringing, Engaged, Congestion, Unobtainable, Information, Pay, Howl };
struct Beep { float a = 0, b = 0, level = 0; };           // two frequencies; level 0: silence just now
Beep sounding(Tone t, double seconds);                    // so long after the tone began
Beep key_tone(char key);                                  // 0-9 * #

// ---------------------------------------------------------------------------------------------------- money
enum Coin : uint8_t { C2, C10, C20, C50, C50new, C100, kCoins };
constexpr int kPence[kCoins] = {2, 10, 20, 50, 50, 100};
struct Card { uint8_t picture = 0; int16_t units = 0; };  // units of 5p; picture 0: an empty place in the wallet
constexpr int kWallet = 12, kPictures = 13;               // pictures 1..12, and the one that was never sold

// ---------------------------------------------------------------------------------------------------- who is there
enum class Kind : uint8_t { Home, Shop, Office, Service, Box, Own };
enum class Flag : uint8_t {
    None,
    RAIN,
    ROOM,
    DEREK,
    DEREKTOLD,
    TAPE,
    UNDERTOW,
    DROPPED,
    PLAYED,
    REQUEST,
    PAGER,
    P777,
    CARD,
    CALLED,
    kCount,
    // Not kept here: Q_ says that a story of the quests asks for that call, T_ that it has been had (kStory has the names).
    Q_LAMPS = 64, T_LAMPS, Q_CLARINET, T_CLARINET, Q_WRONG, T_WRONG, kStoryEnd
};
constexpr const char* kStory[] = {"lamps", "lamps_told", "clarinet", "clarinet_told", "wrong", "wrong_told"};
static_assert(sizeof kStory / sizeof *kStory == size_t(Flag::kStoryEnd) - size_t(Flag::Q_LAMPS), "every word of the stories has its name");
struct Hours { uint8_t week, from, to; };                 // days as bits from Monday; half hours
struct Voice { float hz = 120, size = 1, pace = 1, loud = 1; };
struct PersonRow {
    int number;
    Kind kind;
    const wchar_t* name;
    const char* street;
    int door;
    Voice voice;
    Hours hours[4];
    bool machine;
    float busy;
};
int people();
const PersonRow& person(int i);
int find(int number);                                     // -1 none
bool at_home(const PersonRow& p, const Now& t);
bool engaged(const PersonRow& p, const Now& t);           // by the clock: the same minute always gives the same answer

// A line of speech. What is heard follows the English; what is read follows the game's language.
struct Saying {
    unsigned serial = 0;                                  // 0: nothing
    std::wstring en, ko;
    Voice voice;
    bool lara = false, machine = false;                   // machine: from a tape or a recorded announcement
    double age = 0, length = 0;
};
double speech_seconds(const std::wstring& text, float pace = 1.f);        // reckoned
double seconds_of(const Voice& v, const std::wstring& text);              // of its recording (voice_lines.h), else reckoned

// ---------------------------------------------------------------------------------------------------- what is kept
constexpr int kBoxes = 64, kEvents = 40, kPages = 8, kNotes = 12, kSides = 12, kCuts = 24;
enum class Event : uint8_t {
    None,
    FirstCall,
    CoinJam,
    BoxRang,
    Swim,
    Knock,
    Crash,
    Speeding,
    Climb,
    Shots,
    Lost,
    Found,
    TapePlayed,
    Request,
    Storm,
    Aired,
    kCount
};
struct Happened { uint8_t what = 0, b = 0; int16_t a = 0; int32_t when = 0; };       // a: a box or a street
struct Note {
    uint8_t what = 0, heard = 0;
    int16_t from = 0;
    int32_t when = 0;
};    // what: a [note] of exchange_words.txt, 200 Lara's own voice
struct Page {
    uint8_t what = 0, state = 0;
    int16_t number = 0;
    int32_t when = 0;
};    // state 0 on its way, 1 in the pager, 2 read, 3 never came
struct Cut {
    uint8_t station = 0, hour = 0;
    int16_t day = 0;
    float at = 0, length = 0;
    uint32_t told = 0;
    double air = 0;
};    // a piece of a tape: no sound, only what was on when
struct Side { uint8_t used = 0, blank = 1; uint16_t label = 0; Cut cut[kCuts]; };
struct Saved {
    uint32_t magic = 0, bytes = 0, version = 0;
    int32_t purse[kCoins] = {};
    Card wallet[kWallet];
    uint32_t flags = 0;
    uint32_t called[2] = {};                              // times each person was reached: 2 bits each, enough to vary
    uint32_t said[4] = {};                                // `once` talks already had
    int32_t last_number[kBoxes] = {}, last_when[kBoxes] = {};  // 1471 for every box; [kBoxes-1] is Lara's own line
    uint8_t tray[kBoxes] = {};                            // coins somebody left, tens of pence
    Happened event[kEvents];
    Note note[kNotes];
    Page page[kPages];
    int32_t page_serial = 11;                             // the bureau's count
    int32_t callback_box = -1, callback_from = 0, callback_when = 0;
    int32_t dish_day = -1;                                // when Mrs Pell last filled the dish
    int32_t played_day = -1;                              // when Undertow broadcast her tape
    double air = 0;                                       // seconds the stations have been on
    double tape_air = 0;                                  // when Undertow began her tape
    Side side[kSides];                                    // six cassettes of two sides
    uint8_t deck = 0, deck_side = 0, keep_books = 0, has_pager = 0;
    float deck_at = 0;                                    // seconds from the start of the side
    int32_t reserve[14] = {};    // 2 3 waits, 4 the car radio, 5 the cassette in her pocket, 6 hers has come back, 7
                                 // sides that lie up, 8..13 where each cassette stands
    uint32_t checksum = 0;
};
constexpr uint32_t kMagic = 0x534D474B, kVersion = 1;     // "KGMS"
void seal(Saved& s);
bool sound(const Saved& s);                               // ours, whole, and of this version
Saved fresh();

// ---------------------------------------------------------------------------------------------------- a call
enum class Cue : uint8_t {    // for whoever makes the noises
    None,
    Lift,
    Hang,
    Key,
    CoinDrop,
    CoinBad,
    CoinTray,
    CardIn,
    CardRead,
    CardBad,
    CardOut,
    Relay,
    Clear,
    Bell,
    BellStop,
    TapeBeep,
    Pip,
    DoorBell
};
struct Noise { Cue cue; int arg; };
class Exchange;

class Call {                                              // one receiver, from the lift to the click
public:
    enum State : uint8_t { OnHook, Open, Dialling, Routing, Ringing, Talking, Tones, Howling };
    void lift(Exchange& x, int line);                     // line: a box, or kOwnLine
    void answer(Exchange& x, int line);                   // it was ringing
    void hang(Exchange& x);
    void key(Exchange& x, char c);
    void speak();                                         // Lara opens her mouth
    void tick(Exchange& x, double dt, bool funds);        // funds: a paid call may begin
    State state() const { return state_; }
    bool up() const { return state_ != OnHook; }
    Tone tone() const { return tone_; }
    double tone_age() const { return tone_age_; }
    const Saying& saying() const { return say_; }
    bool listening() const { return listen_ > 0; }        // the other side waits for her
    bool charged() const { return charged_; }             // this call costs money
    bool connected() const { return state_ == Talking; }
    const std::string& dialled() const { return dialled_; }
    int number() const { return number_; }                // whom she reached, 0 nobody
    bool begging() const { return begging_; }             // reached somebody, and no money
    void cut(Exchange& x);                                // the credit is gone
    std::vector<Noise> noises;                            // emptied by whoever plays them
private:
    friend class Exchange;
    struct Step { char kind; std::wstring en, ko; Voice voice; double wait; int arg; };
    // kind: K they speak, L Lara speaks, ? wait for her (arg: steps to skip if she does), . pause, B beep, X hang up, !
    // do (arg), P pip
    void next(Exchange& x);
    void route(Exchange& x);
    void connect(Exchange& x);
    void put(char kind, const std::wstring& en = L"", const std::wstring& ko = L"", double wait = 0, int arg = 0);
    void say(const wchar_t* en, const wchar_t* ko) { put('K', en, ko); }
    void talk(Exchange& x, int row);
    void service(Exchange& x);
    void set(State s, Tone t = Tone::None) { state_ = s; tone_ = t; tone_age_ = 0; age_ = 0; }
    State state_ = OnHook;
    Tone tone_ = Tone::None;
    double tone_age_ = 0, age_ = 0, wait_ = 0, listen_ = 0;
    std::string dialled_, extra_;                         // extra: keys pressed while connected
    int line_ = 0, number_ = 0, person_ = -1, stage_ = 0, rings_ = 0, silent_skip_ = 0;
    bool charged_ = false, begging_ = false, spoke_ = false, incoming_ = false, machine_ = false, reverse_ = false,
         tape_ = false;
    Saying say_;
    unsigned serial_ = 0;
    std::vector<Step> todo_;
    size_t at_ = 0;
    Voice voice_;
    int answer_after_ = 3;
};
constexpr int kOwnLine = kBoxes - 1, kOwnNumber = 960113, kBoxNumber = 960200;

// ---------------------------------------------------------------------------------------------------- the payphone
class Payphone {
public:
    void lift(Exchange& x, int box);
    void hang(Exchange& x);
    void key(Exchange& x, char c) { if (call.up()) call.key(x, c); }
    bool coin(Exchange& x, Coin c);                       // from her purse; false: she has none
    bool card(Exchange& x, int place);                    // from her wallet; the one that is in comes out first
    void take(Exchange& x);                               // what lies in the tray
    void tick(Exchange& x, double dt);
    const char* display() const { return shown_; }        // digits, and a point
    bool flashing() const { return flash_; }
    bool (*charge)(int)=nullptr; // JOY account: debit a whole coin only when first used
    int credit() const { return credit_; }
    int tray() const { return tray_pence_; }
    int card_in() const { return place_; }                // place in the wallet, -1 none
    bool warned() const { return call.connected() && pay_ > 0; }
    Call call;
private:
    int box_ = 0, credit_ = 0, tray_pence_ = 0, place_ = -1;
    std::vector<Coin> held_, dropped_;
    double run_ = 0, pay_ = 0, read_ = 0;
    bool taken_ = false, flash_ = false;
    char shown_[8] = "";
    bool use(int amount);
    void refund(Exchange& x);
    void show();
};

// ---------------------------------------------------------------------------------------------------- the exchange
class Exchange {
public:
    Exchange();
    Saved s;
    Now now;
    Air air;
    // The boxes as they stand in the city: city blocks of the corner's own frame.
    struct Box { float x = 0, z = 0; int street = -1, cross = -1; };
    std::vector<Box> boxes;
    void place_boxes(const std::vector<Box>& list);
    const char* street(int i) const;                      // "" for none
    std::string box_street(int box) const {
        return box >= 0 && box < int(boxes.size()) ? street(boxes[box].street) : "";
    }
    // What the presenter knew when the three minutes that run now began (citytape.cpp keeps it), and a record Lara has chosen.
    struct Aired { long long block = -1; int day = 0, hour = 12; bool rain = false; unsigned told = 0; double air = 0; int stamp = 0; };
    mutable Aired aired;
    struct Wish { int record = -1; unsigned way = 0; double from = -1; } wish;         // from: seconds of s.air when it starts
    int tape_box() const { return tape_box_; }            // where Derek left it
    int drop_box() const { return drop_box_; }            // where Undertow empties the shelf
    int card_box() const { return card_box_; }

    void tick(double dt);                                 // seconds of real time; `now` is set by the owner
    uint32_t story = 0;                                   // bits of kStory
    bool has(Flag f) const { return f == Flag::RAIN ? air.rain > .15f : f >= Flag::Q_LAMPS ? (story >> (unsigned(f) - unsigned(Flag::Q_LAMPS))) & 1u : (s.flags >> unsigned(f)) & 1u; }
    void set(Flag f, bool on = true);
    void happened(Event e, int a = 0, int b = 0);
    const Happened* latest(Event e) const;
    void give(Coin c, int n = 1) { s.purse[c] += n > 9999-s.purse[c] ? 9999-s.purse[c] : n; } // excess stays in the account
    int purse() const;
    void change(int balance,int price=0); // JOY account: physical coins are a subset of the balance
    bool spend(int pence);                                // over a counter, change and all; false: she has not got it

    int ringing() const { return ringing_; }              // the box that rings in the street, -1 none
    double ringing_for() const { return ring_age_; }
    bool ring_out(int box, int talk);                     // talk: owner number in exchange_words.inl, negative
    void lara_at(int box, double seconds_near);           // she stands about near one: things may ring

    void leave_note(int what, int from);
    int unheard() const;
    bool note_line(const Note& q, size_t i, std::wstring& en, std::wstring& ko,
        Voice& v) const;    // what the tape says, line by line; the hour last
    void send_page(int what, int number);                 // goes out in a moment; lost where there is no signal
    void signal(bool good) { signal_ = good; }
    int page_arrived();                                   // once for each: its place in s.page, else -1
    std::wstring page_text(const Page& p, bool ko) const;
    void behind_directory(int box);                       // she looked: takes what lies there
    int hidden(int box) const;    // 0 nothing, 1 Derek's tape, 2 the card, 3 her own tape waiting
    bool drop_tape(int box, int side);                    // side: cassette * 2 + side

    std::wstring fill(const std::wstring& t, bool ko, int box) const;
    std::wstring weather(bool ko) const;
    int pick(int owner, bool machine);                    // the talk for it now, -1 none; marks nothing
    void used(int talk);
    int sunset() const;                                   // minutes of the day
    double moon() const;                                  // 0..1 lit
    struct Sailing { int at; const char* to; bool gone, cancelled; };
    std::vector<Sailing> sailings() const;                // of today
    std::string lost(int i, bool ko, std::wstring* w) const;  // things in the Lost Property Office
    uint32_t random(uint32_t salt) const;                 // the same all day
    std::vector<Noise> street_noises;                     // the bell of a box: Bell / BellStop, arg the box
private:
    friend class Call;
    int ringing_ = -1, ring_talk_ = 0, tape_box_ = -1, drop_box_ = -1, card_box_ = -1, arrived_ = -1;
    double ring_age_ = 0, wait_ = 0, near_ = 0;
    int near_box_ = -1;
    bool signal_ = true;
};

}  }  // namespace trmod::exchange
