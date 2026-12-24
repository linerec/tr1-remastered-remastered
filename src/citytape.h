// What is on the air in Kingsmere, and the cassettes that catch it. A recording holds no sound: it holds which station
// it was and when, and the schedule says again what that was. So a tape costs a few bytes, and a tape of a tape works.
// Pure: test/citytape_test.cpp. machine_synth.cpp makes a Piece audible.
#pragma once
#include "exchange.h"

namespace trmod { namespace tape {
using exchange::Exchange;
using exchange::Voice;

enum Station : int {
    HISS,
    KINGSMERE,
    UNDERTOW,
    STREET,
    LINE,
    DEREK,
    PELL,
    kStations,
    WISH = 16             // and up to 21: a record she chose herself, as a tape has it (`told`: which words went with it)
};    // STREET: the little microphone; LINE: held to a telephone
const char* call_sign(int station);                       // the eight letters a car shows
struct Ctx {
    int day = 0, hour = 12;
    bool rain = false;
    unsigned told = 0;    // 0 a wish, 1..6 what happened, 8..15 where; 16..19 the roads (Road), 20..27 which street
};    // what the presenter could know when the block began
Ctx context(const Exchange& x);
enum Road : unsigned char { Clear, Queue, Broken, Works, Closed, BridgeUp, LateBus, Ice, kRoads };
// Radio Kingsmere's day (laras_home/city/radio.txt).
constexpr int kHosts = 5;                                 // the first five voices are the station's own
struct Show { int number = 0, host = 0; const wchar_t *en = L"", *ko = L"", *who = L"", *who_ko = L""; };
Show show(int day, int hour);
const wchar_t* street_ko(const char* street);             // as the town's signs are read in Korean; "" unknown
bool wished_now(const Exchange& x);
double wish_length(int record, unsigned way);             // seconds from her finger to the usual programme
bool wish(Exchange& x, int record);                       // false: one is on its way, or on
constexpr double kBlock = 180;                            // seconds of programme laid out at a time

struct Piece {
    enum Kind : unsigned char { Quiet, Music, Speech, Jingle, Tones, Outside, Carrier } kind = Quiet;
    int id = 0;    // the tune (+ 256: somebody talks over its end); for Outside what is heard; Jingle: 0 the station's, 1..3 before an advertisement, 4 the late one
    int host = -1;                                        // Speech: whose voice (radio.txt); -1 none of the station's
    bool advert = false;
    double from = 0, length = 1;                          // within the block
    std::wstring en, ko;                                  // Speech; Tones: the digits
    Voice voice;
};
bool on_now(int station, int hour);                       // Undertow keeps to the night
class Programme {                                         // one listener's view of it; remembers the block it is in
public:
    Programme() = default;
    Programme(const Programme&) = delete;
    Programme& operator=(const Programme&) = delete;
    ~Programme() { delete inner_; }
    const Piece& at(const Exchange& x, int station, double air, const Ctx& c, double& into);
private:
    std::vector<Piece> list_;
    long long key_ = -1;
    int depth_ = 0;
    Programme* inner_ = nullptr;
    void lay(const Exchange& x, int station, long long block, const Ctx& c);
    void kingsmere(const Exchange& x, long long block, const Ctx& c);
};

// ---------------------------------------------------------------------------------------------------- the recorder
constexpr double kSideLength = 300, kLeader = 5,
                 kWind = 25;    // seconds; clear leader records nothing; how much faster it winds
enum class Key : unsigned char { Play, Rec, Rewind, Forward, Stop, Pause };
struct Mechanics {
    float left = 0, right = 0, left_turn = 0, right_turn = 0;
    int counter = 0;
};    // radii in cm, turns in radians
class Deck {
public:
    enum State : unsigned char { Stopped, Playing, Ready, Recording, Winding, Unwinding, Chewed };
    enum class Click : unsigned char { None, KeyDown, KeyUp, Blocked, Slam, Lid, LidShut, Start, Pencil };
    bool press(Exchange& x, Key k);                       // false: the key does not go down
    void lid(Exchange& x, bool open);
    void insert(Exchange& x, int cassette, int side);     // cassette 1..6, 0 takes it out
    void pencil();                                        // one turn
    void tick(Exchange& x, double dt, int station);       // station: what the radio is tuned to, or STREET, LINE
    State state() const { return state_; }
    bool open() const { return lid_; }
    bool paused() const { return pause_; }
    int loose() const { return loose_; }                  // turns still hanging out
    // What comes out of the loudspeaker now: a piece, how far into it, and at what speed. level 0: only hiss.
    struct Out {
        const Piece* piece = nullptr;
        double into = 0;
        float speed = 0, level = 0, hiss = 0;
        bool radio = false;
    };
    const Out& out() const { return out_; }
    Mechanics mechanics(const Exchange& x) const;
    std::vector<Click> clicks;
private:
    State state_ = Stopped;
    bool lid_ = false, pause_ = false;
    int loose_ = 0, open_cut_ = -1;
    double turn_[2] = {}, run_ = 0, counter_ = 0;
    long long block_ = -1;
    Out out_;
    Programme heard_, radio_;
    void stop(bool slam);
    void write(Exchange& x, int station, double dt);
};
exchange::Side* side_in(Exchange& x);                     // null: no cassette
bool guarded(const Exchange& x, int side);                // the tab is broken out
void cover_tab(Exchange& x, int side);
std::wstring label(const Exchange& x, int side);          // what is written on it, in ink (English)
std::vector<std::wstring> contents(
    const Exchange& x, int side);    // piece by piece: "0:12 the brisk one (he talks at the end)"
void stock(Exchange& x);    // Mr Pell's cassette, Derek's, and an empty one, on a new store
double used_length(const exchange::Side& s);
}  }  // namespace trmod::tape
