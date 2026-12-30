// See machines.h.
#define NOMINMAX
#include <windows.h>

#include "machines.h"
#include "city_pier.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <sstream>
#include <vector>

#include "action_key.h"
#include "almanac.h"
#include "citytape.h"
#include "city_address.h"
#include "city_data.h"
#include "city_physics.h"
#include "common.h"
#include "exchange.h"
#include "account.h" // JOY account
#include "game_tr1.h"
#include "hud.h"
#include "keys.h"
#include "home_daylight.h"
#include "kept_file.h"
#include "machine_gl.h"
#include "machine_models.h"
#include "machine_paint.h"
#include "machine_places.h"
#include "machine_show.h"
#include "machine_synth.h"
#include "speech.h"
#include "machine_video.h"
#include "teletext.h"
#include "town_day.h"
#include "vehicle_rt.h"
#include "weather.h"
#include "year.h"
#include "year_play.h"
#include "year_show.h"
#include "city_fame.h"
#include "city_press.h"
#include "city_roads.h"
#include "city_traffic.h"
#if __has_include("city_watch.h")
#include "city_watch.h"
#endif
#include "fame_hooks.h"

#if __has_include("city_traffic_out.inl")
namespace trmod { namespace city { traffic::Traffic* life_traffic(); } }          // city_life.cpp
#endif
namespace trmod { namespace city { bool ears_clip(const char* name, const int16_t*& pcm, uint32_t& frames, uint32_t& rate); } }  // city_ears.cpp
namespace trmod { namespace machines {
namespace {
using exchange::Call;
using exchange::Cue;
using exchange::Event;
using exchange::Exchange;
using exchange::Flag;
using exchange::Saying;
using kit::Mat;
using kit::V3;
using show::Show;
constexpr float kX0 = city::kX * 1024.f, kZ0 = city::kZ * 1024.f, kY0 = 2560.f;      // the city's corner in the level
constexpr double kTick = 1 / 30.;
template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }
double seconds() {
    static LARGE_INTEGER f = [] {
        LARGE_INTEGER q;
        QueryPerformanceFrequency(&q);
        return q;
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) / double(f.QuadPart);
}

// What can be touched, in the order the hand looks for it.
enum Spot : int {
    KEY = 0,
    RECEIVER = 12,
    SLOT,
    EJECT,
    LOUD,
    TRAY,
    BOOK,
    BEHIND,
    NOTICE,
    PLAN,
    COINS = 24,
    CARDS = 32,
    LEFT_PAGE = 40,
    RIGHT_PAGE,
    TELLY = 50,
    HOUSE,
    ANSWERER,
    RECORDER,
    DISH,
    PAGER,
    SHEET,
    LYING,
    WINDOW = 60,
    HKEY = 70,
    HRECEIVER = 82,
    APLAY,
    AERASE,
    AAWAY,
    RKEY = 90,
    DKEY = 110,
    LID = 116,
    TUNE,
    VOLUME,
    PENCIL,
    CASSETTE,
    WELL,
    LAY,
    CALENDAR = 124,
    PAGE_,
    CLOCK,
    ALARM_,
    PAD = 130,
    SCREEN = 149
};
struct Touch { int id; V3 at; float r; };
struct Step { V3 at; show::HandPose pose; int holds; float press; float time; int event; int arg; };
enum : int {
    NONE_ = 0,
    KEY_DOWN,
    KEY_UP,
    LIFT_,
    HANG_,
    COIN_IN,
    CARD_IN_,
    CARD_OUT_,
    LOUD_,
    TAKE_,
    OPEN_BOOK,
    TIP_BOOK,
    FOUND_,
    TURN_LEAF,
    TV_KEY,
    TV_UP,
    DECK_,
    DECK_UP,
    LID_,
    INSERT_,
    TAKE_TAPE,
    OUT_TAPE,
    LAY_,
    PENCIL_,
    DISH_,
    PAGER_,
    ANSWER_,
    ANSWER_UP,
    HLIFT,
    HHANG,
    HKEY_DOWN,
    HKEY_UP,
    LEAVE_TAPE,
    TEAR_,
    TEAR_ON,
    SLEEP_
};
enum Focus : int { WIDE, ON_TV, ON_PHONE, ON_DECK, ON_CAL, ON_CLOCK };

struct Source { float x, y, z; };                                     // a loudspeaker in the street, city units

struct Game {
    bool here = false, loaded = false, placed = false, read_only = false;
    std::wstring path;
    double save_at = 0;
    Exchange x;
    exchange::Payphone pay;
    Call house;                                                       // the telephone in the lodging
    tape::Deck deck;
    std::shared_ptr<teletext::Set> set[2];
    places::Found place;
    std::vector<Source> source;                                       // shops with a radio
    // ---- where she is
    show::Where mode = show::STREET;
    int box = -1, focus = WIDE, near_box = -1, offer = 0;             // offer: 1 box, 2 door, 3 shop
    double since = 0;                                                 // when she stepped in, or out
    bool leaving = false;
    int32_t from[3] = {};                                             // where she stood
    int16_t from_yaw = 0;
    float door = 0, black = 0, black_to = 0;
    // ---- hand
    float u = 0, v = 0;                                               // where the eye rests in the picture, -1..1
    int on = -1;                                                      // the spot under the hand
    int carry = 0, carry_side = 0;                                    // the cassette in her fingers
    float lean = 0;                                                   // towards what she takes from the table
    double near_at = 0;                                               // when the hand last had something to do
    std::deque<Step> steps;
    float step_left = 0;
    V3 tip;
    show::HandPose pose = show::POINT;
    int holds = 0;
    float press = 0;
    std::string typed;                                                // keys that wait for the hand
    int key = -1, button = -1, hkey = -1, rkey = -1;
    double key_since = 0;
    bool book_tipped = false;
    int page = 0, look = -1;                                          // look: a notice, a plan she leans towards
    double leaf_at = -9;
    int leaf_way = 0;
    float alarm = 7;                                                  // what the clock on the table is set to
    double sleep_at = 0;                                              // asleep since
    int torn = -1;
    double torn_at = -9;
    float needle = .455f, volume = .6f;
    double deck_key_at[6] = {};
    int held_ticks = 0;
    double held = 0;                                                  // seconds the clock stood while she was busy
    std::wstring note;
    double note_at = -99;
    bool pager_up = false;
    bool rode = false;
    double radio_at = -99;    // the car's radio was switched, or she has just got in
    int pager_page = 7;
    double pager_at = 0;
    // ---- the answerphone talking
    std::vector<int> play;                                            // rows of notes still to be heard
    double play_at = 0;
    Saying answer;
    size_t play_line = 0;
    int play_note = -1;
    std::string dialling;                                             // tones the tape has given to the telephone
    // ---- input
    bool was[256] = {};
    uint32_t was_flags = 0;
    // ---- the town remembers
    double wet_for = 0, roof_for = 0;
    float last[3] = {}, speed = 0;
    int knocked = 0;
    unsigned tv_line[2] = {}, serial = 0;
    std::string tv_said[2];
    double tv_from[2] = {};
    bool auto_speak = false, press_pager = false;                     // the test channel's
    unsigned piece_serial[3] = {};
    const tape::Piece* piece[3] = {};
    double piece_from[3] = {-1, -1, -1};
    tape::Programme air[2];
    unsigned said_serial = 0;
    bool bells[2] = {};
    int bell_box = -1;
};
std::unique_ptr<Game> G;
std::mutex g_lock;                                                    // guards g_show
Show g_show;
std::atomic<bool> g_busy{false}, g_ready{false},
    g_drawn{false};    // she is at one; the state is good; the renderer is there
std::atomic<float> g_tick_ms{0}, g_draw_ms{0}, g_tick_top{0},
    g_draw_top{0};    // what it costs the processor: about, and at most
std::atomic<double> g_beat{0};    // the last tick, for silence when the game stands still
std::atomic<float> g_px{1.f}, g_py{1.75f};                            // the picture's projection
std::vector<unsigned> g_hidden;
std::atomic<uint64_t> g_fallen{0};                                    // boxes a car has knocked down
struct Eye { bool on = false, cut = false; float high = 0; V3 e, t; double base[3] = {}; Mat m; };
std::mutex g_eye_lock;
Eye g_eye;                                                            // where the camera wants to be (place's own axes)

int g_ko = -1, g_shift = 0;    // the test channel: a language, minutes added to the town's clock
bool ko() { return g_ko >= 0 ? g_ko != 0 : quest_in_korean(); }
const wchar_t* say(const wchar_t* en, const wchar_t* kr) { return ko() ? kr : en; }
bool fallen(int box) { return box >= 0 && box < 64 && (g_fallen.load() >> box & 1); }
void note(const std::wstring& t) { G->note = t; G->note_at = seconds(); }
double real() { return seconds(); }

// ==================================================================================================== the store
std::wstring g_later;    // a save of the home that was read before the city was reached
void read(const std::wstring& path) {
    std::vector<uint8_t> in;
    static exchange::Saved s;
    int was = 0;
    const auto looks = [](const std::vector<uint8_t>& v) {
        if (v.size() >= 12) memcpy(static_cast<void*>(&s), v.data(), (std::min)(v.size(), sizeof s));
        if (v.size() >= 12 && s.magic == exchange::kMagic && s.version > exchange::kVersion) return kept::Later;
        return v.size() == sizeof s && exchange::sound(s) ? kept::Whole : kept::Broken;
    };
    kept::Found f = kept::None;
    if (path == G->path) f = kept::read(path, in, 1 << 20, looks, &was);
    else if (kept::bytes(path, in, 1 << 20) == 1 && looks(in) == kept::Whole) f = kept::Good;      // (beside a save: it is only read)
    if (was) log("machines: the state file was broken and lies aside; %s", was == 1 ? "the one before it is read" : "it begins anew");
    if (f == kept::Good) { G->x.s = s; log("machines: state read back (%u bytes)", unsigned(sizeof s)); }
    if (f == kept::NotOurs) { G->read_only = true; log("machines: a state file that is held, or of a later version, is left alone"); }
}
std::wstring beside(const std::wstring& folder, unsigned long long save) {
    wchar_t s[40];
    swprintf_s(s, L"\\%016llX.kgm", save);
    return folder + s;
}
void load() {
    Game& g = *G;
    if (g.loaded) return;
    g.loaded = true;
    if (cfg_testing()) {
        wchar_t root[MAX_PATH] = {};
        const DWORD n = GetTempPathW(MAX_PATH, root);
        const int id = cfg_int(L"test", L"machines", 0);
        if (n && n < MAX_PATH - 40 && id > 0)
            g.path = std::wstring(root) + L"TRR-Kingsmere-test-" + std::to_wstring(id) + L".bin";
    } else {
        wchar_t root[MAX_PATH] = {};
        const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", root, MAX_PATH);
        if (n && n < MAX_PATH - 40) {
            g.path = std::wstring(root) + L"\\TRR";
            if (!CreateDirectoryW(g.path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) g.path.clear();
            else g.path += L"\\Kingsmere.bin";
        }
    }
    if (!g.path.empty()) read(g.path);
    if (!g_later.empty()) { read(g_later); g_later.clear(); }
    tape::stock(g.x);
}
bool write(const std::wstring& path, exchange::Saved& s, bool old = true) {
    if (path.empty()) return false;
    exchange::seal(s);
    return kept::write(path, &s, sizeof s, nullptr, 0, old);
}
void save() {
    Game& g = *G;
    if (!g.loaded || g.read_only || g.path.empty()) return;
    static bool told = false;
    if (!write(g.path, g.x.s) && !told) { log("machines: could not save (%lu); tried again every twenty seconds", GetLastError()); told = true; }
}

// ==================================================================================================== places
// Points of a place's own axes in the level, and back.
struct Ground { const show::Place* p; Mat m; };
Ground ground(const show::Place& p) { return {&p, show::frame(p)}; }
void level_of(const show::Place& p, V3 q, double* out) {
    const V3 w = show::frame(p)(q);
    out[0] = p.x + w.x + kX0;
    out[1] = kY0 - (p.y + w.y);
    out[2] = p.z + w.z + kZ0;
}
V3 local_of(const show::Place& p, double lx, double ly, double lz) {
    const Mat m = show::frame(p);
    const V3 d{float(lx - kX0 - p.x), float(kY0 - ly - p.y), float(lz - kZ0 - p.z)};
    return {
        m.m[0][0] * d.x + m.m[1][0] * d.y + m.m[2][0] * d.z, d.y, m.m[0][2] * d.x + m.m[1][2] * d.y + m.m[2][2] * d.z};
}
const show::Place* own() {
    Game& g = *G;
    switch (g.mode) {
    case show::IN_BOX: case show::AT_BOOK: return g.box >= 0 ? &g.place.box[size_t(g.box)] : nullptr;
    case show::IN_ROOM: return &g.place.room;
    case show::AT_SHOP: return &g.place.shop;
    default: return nullptr;
    }
}
void settle() {                                                       // once, when the city is there
    Game& g = *G;
    if (g.placed) return;
    g.placed = true;
    g.place = places::find();
    if (g.place.box.size() > size_t(exchange::kBoxes - 1))
        g.place.box.resize(size_t(exchange::kBoxes - 1));    // the last number is the lodging's
    std::vector<Exchange::Box> b;
    for (const auto& p : g.place.box) b.push_back({float(p.x / 1024), float(p.z / 1024)});
    g.x.place_boxes(b);
    // Radios: a shop in seven has one on, by its door.
    size_t bytes = 0, nk = 0, ng = 0;
    const auto* f = static_cast<const city::Facade*>(city::section("FACD", bytes));
    const auto* k = static_cast<const float*>(city::section("KEYS", nk));
    const auto* c = static_cast<const uint16_t*>(city::section("GRID", ng));
    for (size_t i = 0; f && k && c && i < bytes / sizeof(city::Facade); ++i) {
        const auto& w = f[i];
        if (!w.cols || w.cell[1] < 1300 || (w.grid + w.cols) * 2ull > ng || c[w.grid] == 0xFFFF || c[w.grid] < 37 ||
            c[w.grid] >= 49 || w.seed % 7)
            continue;
        const float a = w.cell[0] * .5f;
        g.source.push_back(
            {w.o[0] + w.along[0] * a + w.along[1] * 60, w.o[1] + 700, w.o[2] + w.along[1] * a - w.along[0] * 60});
    }
    if (g.place.shop_there)
        g.source.insert(g.source.begin(), {float(g.place.shop.x), float(g.place.shop.y) + 900, float(g.place.shop.z)});
    log("machines: %zu telephone boxes, the lodging %s, the shop %s, %zu radios, %zu name plates", g.place.box.size(),
        g.place.room_there ? "there" : "MISSING", g.place.shop_there ? "there" : "MISSING", g.source.size(),
        g.place.plate.size());
    log("machines: tape behind the directory of 960%d (%s), left at 960%d (%s), the card at 960%d (%s)",
        200 + g.x.tape_box(), g.x.box_street(g.x.tape_box()).c_str(), 200 + g.x.drop_box(),
        g.x.box_street(g.x.drop_box()).c_str(), 200 + g.x.card_box(), g.x.box_street(g.x.card_box()).c_str());
}

// ==================================================================================================== the hand
Mat phone_at() { return kit::move({model::kPhoneX, model::kPhoneY, model::kPhoneZ}); }
Mat table_at() { return kit::move({0, 330, -430}); }
Mat remote_at() { return show::remote_held(); }
Mat deck_at() { return table_at() * kit::move(model::kDeck) * kit::ry(-.24f); }
Mat house_at() { return table_at() * kit::move(model::kHouse) * kit::ry(.22f); }
Mat answer_at() { return table_at() * kit::move(model::kAnswer) * kit::ry(-.05f); }
// The purse as it lies on the shelf: at most eight pieces, the small ones first.
void purse(int* out) {
    int n = 0;
    static const int order[] = {
        exchange::C10, exchange::C20, exchange::C50, exchange::C50new, exchange::C100, exchange::C2};
    for (int i = 0; i < 8; ++i) out[i] = -1;
    int left[exchange::kCoins];
    for (int i = 0; i < exchange::kCoins; ++i) left[i] = G->x.s.purse[i];
    for (int c : order) {
        const int most = c == exchange::C10 ? 3 : c == exchange::C2 ? 1 : 2;
        for (int k = 0; k < most && n < 8 && left[c] > 0; ++k, --left[c]) out[n++] = c;
    }
}
int wallet(int k) {
    int n = 0;
    for (int i = 0; i < exchange::kWallet; ++i)
        if (G->x.s.wallet[i].picture && i != G->pay.card_in() && n++ == k) return i;
    return -1;
}
int pocket() { return G->x.s.reserve[5]; }                            // a cassette she carries, 0 none
bool away(int cassette) {
    return G->x.s.keep_books && (G->x.s.keep_books - 1) / 2 + 1 == cassette && !G->x.s.reserve[6];
}    // Undertow has it
int side_up(int c) { return G->x.s.reserve[7] >> (c - 1) & 1; }
void lay_side(int c, int side) { G->x.s.reserve[7] = (G->x.s.reserve[7] & ~(1 << (c - 1))) | side << (c - 1); }
int lying(int k) {                                                    // cassettes on the table
    int n = 0;
    for (int c = 1; c <= 3; ++c) {
        if (c == G->x.s.deck || c == G->carry || c == pocket() || away(c) || (c == 2 && !G->x.has(Flag::TAPE)))
            continue;
        if (n++ == k) return c;
    }
    return 0;
}
constexpr const char* kRemote = "RGYB123t456h789rs0mp", *kPad = "123456789t0h";
V3 remote_key(int i) { return remote_at()({-8.2f + 5.5f * float(i % 4), 8.4f, -28 + 8.2f * float(i / 4)}); }
V3 pad_key(int i) {    // as the picture in machine_show.cpp has them: 504 x 672 over 84 x 112
    float x, y;
    if (i < 12) { x = 110 + 140.f * float(i % 3); y = 137 + 96.f * float(i / 3); }
    else if (i < 16) { x = 93 + 105.f * float(i - 12); y = 512; }
    else { x = 110 + 140.f * float(i - 16); y = 578; }
    return {186 - 42 + x / 6, 556 + 56 - y / 6, 233};
}
std::vector<Touch> spots() {
    Game& g = *G;
    std::vector<Touch> s;
    const Mat p = phone_at();
    if (g.mode == show::IN_BOX) {
        for (int i = 0; i < 12; ++i) s.push_back({KEY + i, p(model::key_place(i) + V3{0, 0, 2.6f}), 8});
        s.push_back({RECEIVER, g.pay.call.up() ? p({-46, 63, 56}) : p({-46, 8, 80}), 26});
        s.push_back({SLOT, p(model::kSlot + V3{0, 0, 4}), 11});
        s.push_back({EJECT, p(model::kEject + V3{0, 0, 3}), 8});
        s.push_back({LOUD, p(model::kLoud + V3{0, 0, 3}), 8});
        s.push_back({TRAY, p(model::kTray + V3{0, 0, 10}), 20});
        s.push_back({BOOK, {model::kBook.x, 600, -142}, 34}); s.push_back({BEHIND, {model::kBook.x, 674, -160}, 24});
        s.push_back({NOTICE, {-66, 900, -170}, 60}); s.push_back({PLAN, {114, 775, -168}, 44});
        int c[8];
        purse(c);
        for (int i = 0; i < 8; ++i)
            if (c[i] >= 0)
                s.push_back({COINS + i, {-140 + 15.5f * float(i), model::kShelfY + 3, model::kShelfZ + 27}, 8});
        for (int i = 0; i < 4; ++i)
            if (wallet(i) >= 0)
                s.push_back({CARDS + i, {12.f + 11.f * float(i), model::kShelfY + 3, model::kShelfZ + 30}, 14});
    } else if (g.mode == show::AT_BOOK) {
        s.push_back({LEFT_PAGE, {-28, model::kShelfY + 54, -84}, 44});
        s.push_back({RIGHT_PAGE, {70, model::kShelfY + 54, -84}, 44});
    } else if (g.mode == show::IN_ROOM) {
        const Mat t = table_at(), h = house_at() * kit::rx(.16f), a = answer_at() * kit::rx(.10f), d = deck_at();
        if (g.focus == WIDE) {
            s.push_back({TELLY, t({-235, 100, -10}), 90});
            s.push_back({HOUSE, t({-160, 26, 95}), 44});
            s.push_back({ANSWERER, t({-62, 24, 50}), 40});
            s.push_back({RECORDER, t({85, 64, -40}), 100});
            s.push_back({DISH, t({255, 14, 60}), 36});
            if (!g.x.has(Flag::PAGER)) s.push_back({PAGER, t({188, 8, 105}), 24});
            s.push_back({SHEET, t({-58, 4, 122}), 30});
            s.push_back({CALENDAR, model::kCalendar + V3{0, -200, 12}, 100});
            s.push_back({CLOCK, t(model::kAlarm + V3{0, 40, 0}), 34});
            for (int i = 0; i < 3; ++i)
                if (lying(i)) s.push_back({LYING + i, t({-18.f + 52.f * float(i), 6, 128.f - 6.f * float(i)}), 20});
        } else if (g.focus == ON_CAL) s.push_back({PAGE_, model::kCalendar + V3{22, -276, 26}, 80});
        else if (g.focus == ON_CLOCK) s.push_back({ALARM_, t(model::kAlarm + V3{0, 84, 4}), 40});
        else if (g.focus == ON_TV) { for (int i = 0; i < 20; ++i) s.push_back({RKEY + i, remote_key(i), 5}); }
        else if (g.focus == ON_PHONE) {
            for (int i = 0; i < 12; ++i)
                s.push_back({HKEY + i, h({-17 + 17.f * float(i % 3), 25, -1.5f + 11.6f * float(i / 3)}), 8});
            s.push_back({HRECEIVER, house_at()({0, 48, -36}), 30});
            for (int i = 0; i < 3; ++i) s.push_back({APLAY + i, a({-34 + 24.f * float(i), 24, 24}), 10});
            s.push_back({SHEET, t({-58, 4, 122}), 28});
        } else {
            static const float x[6] = {-50, -30, -10, 10, 30, 50};
            for (int i = 0; i < 6; ++i) s.push_back({DKEY + i, d({x[i], 137, 6}), 10});
            s.push_back({LID, d({0, 70, 34}), 18});
            s.push_back({TUNE, d({88, 102, 42}), 15});
            s.push_back({VOLUME, d({110, 102, 38}), 11});
            if (g.carry) {
                if (g.deck.open() && !g.x.s.deck && !g.deck.loose()) s.push_back({WELL, d({0, 44, 46}), 34});
                s.push_back({LAY, t({70, 6, 118}), 90});
                return s;
            }
            if (g.deck.open() && g.x.s.deck) s.push_back({CASSETTE, d({0, 40, 50}), 26});
            if (g.deck.loose()) s.push_back({PENCIL, t({322, 74, -40}), 26});
            for (int i = 0; i < 3; ++i)
                if (lying(i)) s.push_back({LYING + i, t({-18.f + 52.f * float(i), 6, 128.f - 6.f * float(i)}), 22});
        }
    } else if (g.mode == show::AT_SHOP) {
        for (int i = 0; i < 19; ++i) s.push_back({PAD + i, pad_key(i), 8});
        s.push_back({SCREEN, {0, 564, 210}, 90});
    }
    return s;
}
// Where the eye is and looks, and half the picture's height at a distance of one. The eye rests while the hand moves:
// the game's camera stands on whole units, and that shows so close to things.
float aimed(V3& e, V3& t) {
    Game& g = *G;
    const float u = g.u, v = g.v;
    switch (g.mode) {
    case show::IN_BOX:
        if (g.book_tipped) { e = {84, 742, -30}; t = {110, 586, -172}; return .53f; }
        if (g.look == NOTICE) { e = {-60, 892, -20}; t = {-66, 903, -174}; return .50f; }
        if (g.look == PLAN) { e = {106, 764, -20}; t = {114, 761, -174}; return .50f; }
        e = {-4, 704, 36}; t = {-6 + u * 78, 690 + v * (v < 0 ? 140.f : 104.f), -172};
        return .53f;
    case show::AT_BOOK: e = {22, 742, 2}; t = {22 + u * 46, 594 + v * 44, -100}; return .53f;
    case show::IN_ROOM:
        if (g.focus == ON_TV) { e = {-160, 560, -190}; t = {-178 + u * 40, 430 + v * 40, -470}; return .50f; }
        if (g.focus == ON_PHONE) { e = {-110, 560, -170}; t = {-108 + u * 40, 338 + v * 30, -366}; return .50f; }
        if (g.focus == ON_DECK) { e = {104, 520, -180}; t = {92 + u * 50, 398 + v * 50, -500}; return .50f; }
        if (g.focus == ON_CAL) { e = {472, 590, -300}; t = {492 + u * 16, 560 + v * 16, -619}; return .50f; }
        if (g.focus == ON_CLOCK) { e = {262, 470, -110}; t = {288 + u * 14, 374 + v * 14, -308}; return .50f; }
        if (g.look == SHEET) { e = {-52, 480, -250}; t = {-58, 332, -312}; return .50f; }
        e = {0, 690, 60}; t = {u * (u > 0 ? 300.f : 200.f), 470 + v * 130, -470};
        if (g.lean > 0) { const V3 to = kit::lerp(e, g.tip, .42f * g.lean); e = {to.x, to.y + 40 * g.lean, to.z}; }
        return .61f;
    case show::AT_SHOP: e = {84, 600, 500}; t = {70 + u * 70, 562 + v * 40, 200}; return .47f;
    default: return 0;
    }
}
// A page, a card, a notice, the television: something to read. It stands in the upper part of the picture, her keys and what a voice
// says under it (hud.h, reading).
bool reads() {
    const Game& g = *G;
    switch (g.mode) {
    case show::IN_BOX: return g.book_tipped || g.look == NOTICE || g.look == PLAN;
    case show::AT_BOOK: case show::AT_SHOP: return true;
    case show::IN_ROOM: return g.focus == ON_TV || g.focus == ON_CAL || g.focus == ON_CLOCK || g.look == SHEET;
    default: return false;
    }
}
float wish(V3& e, V3& t) {
    float high = aimed(e, t);
    if (high <= 0 || !reads()) return high;
    high *= hud::kNearOut;
    const V3 d = t - e, f = kit::unit(d), r = kit::unit(kit::cross(f, {0, 1, 0})), up = kit::cross(r, f);
    t = t + up * (-hud::kNearUp * high * std::sqrt(kit::dot(d, d)));
    return high;
}
struct View { V3 e, f, r, up; float px, py; };
View view() {
    View w;
    V3 t;
    wish(w.e, t);
    w.f = kit::unit(t - w.e); w.r = kit::unit(kit::cross(w.f, {0, 1, 0})); w.up = kit::cross(w.r, w.f);
    w.px = g_px.load(); w.py = g_py.load();
    return w;
}
bool seen(const View& w, V3 p, float& u, float& v) {
    const V3 d = p - w.e;
    const float z = kit::dot(d, w.f);
    if (z < 8) return false;
    u = kit::dot(d, w.r) / z * w.px; v = kit::dot(d, w.up) / z * w.py;
    return true;
}
void aim() {    // the hand goes where the cursor is, and a little to what is there
    Game& g = *G;
    const View w = view();
    const V3 ray = kit::unit(w.f + w.r * (g.u / w.px) + w.up * (g.v / w.py));
    float best = 1e9f;
    const Touch* near_ = nullptr;
    static std::vector<Touch> list;
    list = spots();
    int hit = -1;
    float hit_d = 1e9f;
    for (const Touch& s : list) {
        const V3 d = s.at - w.e;
        const float z = kit::dot(d, ray);
        if (z < 8) continue;
        const float off = kit::length(d - ray * z), k = off / s.r;
        if (off / z < best) { best = off / z; near_ = &s; }
        if (k < 1.15f && k * (s.id >= KEY && s.id < 12 ? .8f : 1.f) < hit_d) { hit_d = k; hit = int(&s - list.data()); }
    }
    g.on = hit >= 0 ? list[size_t(hit)].id : -1;
    if (!g.steps.empty()) return;
    if (hit >= 0) {
        const Touch& s = list[size_t(hit)];
        const float z = kit::dot(s.at - w.e, ray);
        const V3 on_ray = w.e + ray * z;
        g.tip = s.at + (on_ray - s.at) * (s.r > 15 ? .75f : .30f);
        g.pose = s.id == BOOK || s.id == BEHIND || s.id == TRAY || s.id == DISH || s.id == RECEIVER || s.id == HRECEIVER
                     ? show::REST
                 : (s.id >= COINS && s.id < CARDS + 4) || (s.id >= LYING && s.id < LYING + 3) || s.id == TUNE ||
                         s.id == VOLUME || s.id == PENCIL || s.id == CASSETTE || s.id == WELL || s.id == LAY
                     ? show::PINCH
                     : show::POINT;
    } else if (near_) { g.tip = w.e + ray * (std::max)(60.f, kit::dot(near_->at - w.e, ray)); g.pose = show::REST; }
    if (hit >= 0 || best < .16f) g.near_at = real();
    // From her chair she only points.
    const V3 way = g.tip - w.e;
    const float far_ = kit::length(way);
    if (g.mode == show::IN_ROOM && g.focus == WIDE && far_ > 290) {
        g.tip = w.e + way * (290 / far_);
        g.pose = show::POINT;
    }
}
void hop(int dx, int dy) {    // stick and arrow keys: to the next thing that way
    Game& g = *G;
    const View w = view();
    float best = 1e9f;
    V3 to;
    for (const Touch& s : spots()) {
        float u, v;
        if (!seen(w, s.at, u, v)) continue;
        const float du = u - g.u, dv = v - g.v, along = du * float(dx) + dv * float(dy),
                    side = std::fabs(du * float(dy)) + std::fabs(dv * float(dx));
        if (along < .025f || s.id == g.on) continue;
        const float score = along + side * 2.6f;
        if (score < best) { best = score; to = s.at; }
    }
    if (best < 1e8f) {
        // The picture goes along with the hand: where the two meet is found by halves.
        for (int i = 0; i < 16; ++i) {
            float u, v;
            if (!seen(view(), to, u, v)) break;
            g.u = (std::max)(-1.f, (std::min)(1.f, (g.u + u) * .5f));
            g.v = (std::max)(-1.f, (std::min)(1.f, (g.v + v) * .5f));
        }
    } else {
        g.u = (std::max)(-1.f, (std::min)(1.f, g.u + .16f * float(dx)));
        g.v = (std::max)(-1.f, (std::min)(1.f, g.v + .16f * float(dy)));
    }
}
V3 place_of(int id) { for (const Touch& s : spots()) if (s.id == id) return s.at; return G->tip; }
void step(V3 at_, show::HandPose pose, float press, float time, int event = NONE_, int arg = 0, int holds = 0) {
    if (G->steps.size() < 48) G->steps.push_back({at_, pose, holds, press, time, event, arg});
}
void press_at(int id, int down, int up, int arg, float hold = .075f) {
    const V3 p = place_of(id);
    step(p, show::POINT, 0, G->steps.empty() ? .10f : .07f);
    step(p, show::POINT, 1, .045f, down, arg);
    step(p, show::POINT, 1, hold);
    step(p, show::POINT, 0, .035f, up, arg);
}

// ==================================================================================================== noises
void noise(machsnd::Shot k, float loud = 1, float arg = 0, float pan = 0) {
    machsnd::shot(k, loud * (1 - (std::max)(0.f, pan)), loud * (1 + (std::min)(0.f, pan)), arg);
}
void cues(std::vector<exchange::Noise>& list, bool home) {
    for (const auto& n : list) {
        static const float pitch[exchange::kCoins] = {.82f, 1.f, 1.16f, .72f, .84f, .95f};
        const float c = n.arg >= 0 && n.arg < exchange::kCoins ? pitch[n.arg] : 1.f;
        switch (n.cue) {
        case Cue::Lift: noise(machsnd::LIFT, .75f); break;
        case Cue::Hang: noise(machsnd::HANG, .8f); break;
        case Cue::Key: noise(machsnd::KEY, home ? .35f : .5f, float(n.arg % 10)); break;
        case Cue::CoinDrop: noise(machsnd::COIN, .6f, c); break;
        case Cue::CoinBad: noise(machsnd::COIN_BAD, .6f, c); break;
        case Cue::CoinTray: noise(n.arg < 0 ? machsnd::COIN_TAKE : machsnd::COIN_TRAY, .6f, c); break;
        case Cue::CardIn: noise(machsnd::CARD_IN, .7f); break;
        case Cue::CardRead: noise(machsnd::CARD_READ, .6f); break;
        case Cue::CardBad: noise(machsnd::CARD_BAD, .6f); break;
        case Cue::CardOut: noise(machsnd::CARD_OUT, .7f); break;
        case Cue::Relay: noise(machsnd::RELAY, .35f); break;
        case Cue::Clear: noise(machsnd::CLEAR, .35f); break;
        case Cue::TapeBeep: noise(machsnd::BEEP, .30f); break;
        case Cue::Pip: noise(machsnd::PIP, .34f); break;
        default: break;
        }
    }
    list.clear();
}

// ==================================================================================================== deeds
void enter(show::Where mode, int box) {
    Game& g = *G;
    uint8_t* const l = tr1::lara_item();
    g.from[0] = at<int32_t>(l, tr1::ITEM_POS_X);
    g.from[1] = at<int32_t>(l, tr1::ITEM_POS_Y);
    g.from[2] = at<int32_t>(l, tr1::ITEM_POS_Z);
    g.from_yaw = at<int16_t>(l, tr1::ITEM_ROT_Y);
    g.mode = mode; g.box = box; g.focus = WIDE; g.leaving = false; g.since = real();
    g.u = mode == show::IN_BOX ? .08f : mode == show::AT_SHOP ? .5f : 0;
    g.v = mode == show::IN_BOX ? -.05f : -.05f;
    g.lean = 0;
    g.on = -1;
    g.look = -1;
    g.steps.clear();
    g.typed.clear();
    g.book_tipped = false;
    g.holds = 0;
    g.press = 0;
    g.pager_up = false;
    g.tip = {40, 600, -60};
    if (mode == show::IN_BOX) noise(machsnd::DOOR_OPEN, .7f);
    if (mode == show::IN_ROOM) {
        noise(machsnd::KNOCK, .0f); noise(machsnd::DOOR_OPEN, .5f); g.black = 1;
        if (!g.x.has(Flag::ROOM)) g.x.set(Flag::ROOM);
        if (pocket()) {
            note(std::wstring(say(L"You put the cassette on the table.",
                L"\uce74\uc138\ud2b8\ub97c \ud0c1\uc790\uc5d0 \uc62c\ub824\ub193\uc558\ub2e4.")));
            g.x.s.reserve[5] = 0;
        }
        if (g.x.s.keep_books && !g.x.s.reserve[6] && g.x.has(Flag::PLAYED) && g.x.s.air > g.x.s.tape_air + 420) {
            g.x.s.reserve[6] = 1;
            note(say(L"Somebody has put your cassette through the letterbox.",
                L"\ub204\uac00 \uc6b0\ud3b8 \ud22c\uc785\uad6c\ub85c \uce74\uc138\ud2b8\ub97c "
                L"\ub3cc\ub824\uc8fc\uc5c8\ub2e4."));
        }
    }
    for (bool& w : g.was) w = true;                                   // what is still held does not count
    input_gate_set(GATE_MACHINE, true);
    log("machines: in, mode %d box %d", int(mode), box);
}
void leave() {
    Game& g = *G;
    if (g.mode == show::STREET || g.leaving) return;
    if (g.pay.call.up()) { g.pay.hang(g.x); g.pay.take(g.x); }
    g.pay.take(g.x);
    if (g.house.up()) g.house.hang(g.x);
    cues(g.pay.call.noises, false); cues(g.house.noises, true);
    g.steps.clear(); g.typed.clear();
    if (g.carry) { lay_side(g.carry, g.carry_side); g.carry = 0; }
    g.leaving = true; g.since = real();
    if (g.mode == show::IN_BOX || g.mode == show::AT_BOOK) { g.mode = show::IN_BOX; noise(machsnd::DOOR_OPEN, .7f); }
    if (g.mode == show::IN_ROOM) noise(machsnd::DOOR_OPEN, .5f);
}
void back_outside() {
    Game& g = *G;
    uint8_t* const l = tr1::lara_item();
    if (l) {
        at<int32_t>(l, tr1::ITEM_POS_X) = g.from[0];
        at<int32_t>(l, tr1::ITEM_POS_Y) = g.from[1];
        at<int32_t>(l, tr1::ITEM_POS_Z) = g.from[2];
        at<int16_t>(l, tr1::ITEM_ROT_Y) = g.from_yaw;
    }
    if (g.mode == show::IN_BOX) noise(machsnd::DOOR_SHUT, .7f);
    g.mode = show::STREET; g.leaving = false; g.since = real(); g.play.clear(); g.play_note = -1; g.answer = Saying();
    input_gate_set(GATE_MACHINE, false);
    log("machines: out, purse %d, flags %x, events %d", g.x.purse(), g.x.s.flags, int(g.x.s.event[0].what));
    save();
}
void act(int id);
void escape() {    // one step back: the pager, the notice, the book, the machine, the door
    Game& g = *G;
    if (g.pager_up) { g.pager_up = false; return; }
    if (g.look >= 0) { g.look = -1; return; }
    if (g.book_tipped) { g.book_tipped = false; noise(machsnd::PAPER, .5f); return; }
    if (g.mode == show::AT_BOOK) { g.mode = show::IN_BOX; noise(machsnd::PAPER, .6f); return; }
    if (g.carry) { act(LAY); return; }
    if (g.mode == show::IN_ROOM && g.focus != WIDE) {
        if (g.house.up()) g.house.hang(g.x);
        g.focus = WIDE;
        g.u = g.v = 0;
        return;
    }
    leave();
}
char key_char(int i) { return "123456789*0#"[i]; }
int key_index(char c) { const char* p = strchr("123456789*0#", c); return p && c ? int(p - "123456789*0#") : -1; }
int coin_choice() {
    int c[8];
    purse(c);
    for (int i = 0; i < 8; ++i)
        if (c[i] >= 0 && c[i] != exchange::C2) return i;
    return c[0] >= 0 ? 0 : -1;
}

void event(const Step& s) {
    Game& g = *G;
    Exchange& x = g.x;
    switch (s.event) {
    case KEY_DOWN:
        g.key = s.arg;
        g.key_since = real();
        g.pay.key(x, key_char(s.arg));
        if (!g.pay.call.up()) noise(machsnd::KEY, .5f, float(s.arg));
        break;
    case KEY_UP: g.key = -1; break;
    case LIFT_: g.pay.lift(x, g.box); break;
    case HANG_: g.pay.hang(x); break;
    case COIN_IN: {
        int c[8];
        purse(c);
        if (s.arg >= 0 && s.arg < 8 && c[s.arg] >= 0) g.pay.coin(x, exchange::Coin(c[s.arg]));
        g.holds = 0;
        break;
    }
    case CARD_IN_: g.pay.card(x, s.arg); g.holds = 0; break;
    case CARD_OUT_: g.button = s.arg; if (s.arg == 0) g.pay.card(x, -1); noise(machsnd::KEY, .4f, 3); break;
    case LOUD_: g.button = -1; break;
    case TAKE_: g.pay.take(x); if (x.s.tray[g.box] == 0) {} break;
    case OPEN_BOOK: g.mode = show::AT_BOOK; g.u = .2f; g.v = 0; noise(machsnd::PAPER, .8f); break;
    case TIP_BOOK: g.book_tipped = true; noise(machsnd::PAPER, .6f); break;
    case FOUND_: {
        const int h = x.hidden(g.box);
        if (h == 1) {
            x.behind_directory(g.box);
            x.s.reserve[5] = 2;
            note(say(L"You pocket the cassette. SIDE B - PRIVATE, it says.",
                L"\uce74\uc138\ud2b8\ub97c \uc8fc\uba38\ub2c8\uc5d0 \ub123\uc5c8\ub2e4. '\ub4b7\uba74 - "
                L"\uc0ac\uc801\uc784'\uc774\ub77c\uace0 \uc4f0\uc5ec \uc788\ub2e4."));
            noise(machsnd::PENCIL, .5f);
        } else if (h == 2) {
            x.behind_directory(g.box);
            note(say(L"A phonecard. No. 13 of 12: The Swan That Was Not There.",
                L"\uc804\ud654 \uce74\ub4dc\ub2e4. 12\uc7a5 \uc911 13\ubc88: \uac70\uae30 \uc5c6\uc5c8\ub358 "
                L"\ubc31\uc870."));
            noise(machsnd::PAPER, .5f);
        } else if (h == 3)
            note(say(L"Your cassette is still there. They come before nine.",
                L"\uce74\uc138\ud2b8\uac00 \uc544\uc9c1 \uc788\ub2e4. \uc544\ud649 \uc2dc \uc804\uc5d0 "
                L"\uac00\uc9c0\ub7ec \uc628\ub2e4."));
        else if (pocket() && g.box == x.drop_box() && x.has(Flag::UNDERTOW)) {
            // Her own tape goes where they said. The side with more of her on it.
            const int a = (pocket() - 1) * 2, side = x.s.side[a + 1].used && x.s.side[a + 1].label == 0 &&
                                                             !(x.s.side[a].used && x.s.side[a].label == 0)
                                                         ? a + 1
                                                         : a;
            if (x.drop_tape(g.box, side)) {
                x.s.reserve[5] = 0;
                x.s.reserve[6] = 0;
                note(say(L"You leave your cassette behind the directory.",
                    L"\uc804\ud654\ubc88\ud638\ubd80 \ub4a4\uc5d0 \uce74\uc138\ud2b8\ub97c \ub450\uc5c8\ub2e4."));
                noise(machsnd::PENCIL, .5f);
            } else
                note(say(L"There is nothing on it yet.",
                    L"\uc544\uc9c1 \uc544\ubb34\uac83\ub3c4 \ub179\uc74c\ub418\uc9c0 \uc54a\uc558\ub2e4."));
        } else note(say(L"Nothing but wall.", L"\ubcbd\ubfd0\uc774\ub2e4."));
        break;
    }
    case TURN_LEAF: {
        const int n = paint::directory_pages(x), to = g.page + 2 * s.arg;
        if (to < 0 || to >= n) break;
        g.page = to;
        g.leaf_way = s.arg;
        g.leaf_at = real();
        noise(machsnd::PAPER, .7f);
        break;
    }
    case TV_KEY: {
        const int k = g.mode == show::AT_SHOP ? 1 : 0;
        g.rkey = s.arg & 255;
        if (g.set[k]) {
            const bool was = g.set[k]->on;
            g.set[k]->press(char(s.arg >> 8));
            if (was != g.set[k]->on) noise(was ? machsnd::TV_OFF : machsnd::TV_ON, .6f);
        }
        noise(machsnd::RUBBER, .5f);
        break;
    }
    case TV_UP: g.rkey = -1; break;
    case DECK_: {
        static const tape::Key k[6] = {
            tape::Key::Rec, tape::Key::Play, tape::Key::Rewind, tape::Key::Forward, tape::Key::Stop, tape::Key::Pause};
        const auto was = g.deck.state();
        const bool went = g.deck.press(x, k[s.arg]);
        g.deck_key_at[s.arg] = real();
        if (!went && s.arg == 0 && x.s.deck && tape::guarded(x, (x.s.deck - 1) * 2 + x.s.deck_side) &&
            was == tape::Deck::Stopped && !g.deck.open())
            note(say(L"The key will not go down. Somebody broke the tab out of this one, so that it would be kept.",
                L"\ub179\uc74c \ub2e8\ucd94\uac00 \uc548 \ub20c\ub9b0\ub2e4. \uc9c0\uc6cc\uc9c0\uc9c0 \uc54a\uac8c "
                L"\ub204\uac00 \ud0ed\uc744 \ubd80\ub7ec\ub728\ub824 \ub1a8\ub2e4."));
        break;
    }
    case LID_: g.deck.lid(x, !g.deck.open()); break;
    case TAKE_TAPE: g.carry = s.arg; g.carry_side = side_up(s.arg); noise(machsnd::PENCIL, .4f); break;
    case OUT_TAPE:
        g.carry = x.s.deck;
        g.carry_side = x.s.deck_side;
        g.deck.insert(x, 0, 0);
        noise(machsnd::PENCIL, .5f);
        break;
    case INSERT_:
        if (g.carry && g.deck.open() && !x.s.deck) {
            g.deck.insert(x, g.carry, g.carry_side);
            if (x.s.deck) g.carry = 0;
            noise(machsnd::DECK_START, .6f);
        }
        break;
    case LAY_: if (g.carry) { lay_side(g.carry, g.carry_side); g.carry = 0; noise(machsnd::PENCIL, .4f); } break;
    case PENCIL_: g.deck.pencil(); break;
    case DISH_: {
        if (x.s.dish_day == x.now.day) {
            note(say(L"The dish is empty until tomorrow.",
                L"\uc811\uc2dc\ub294 \ub0b4\uc77c\uae4c\uc9c0 \ube44\uc5b4 \uc788\ub2e4."));
            break;
        }
        if(!account::dish(x.now.day,x.now.day%365>=243?280:230))break; // JOY account
        x.s.dish_day = x.now.day;
        x.give(exchange::C10, 4);
        x.give(exchange::C20, 2);
        x.give(exchange::C50, 1);
        x.give(exchange::C100, 1);
        if (x.now.day % 365 >= 243) x.give(exchange::C50new, 1);
        bool any = false;
        for (const auto& c : x.s.wallet) any = any || (c.picture && c.units > 4);
        if (!any)
            for (auto& c : x.s.wallet)
                if (!c.picture || c.units <= 0) {
                    c = {uint8_t(2 + x.random(3) % 11), 40};
                    break;
                }
        noise(machsnd::COIN_TAKE, .8f);
        note(say(L"Change for the telephone.", L"\uc804\ud654\ud560 \uc794\ub3c8\uc744 \ucc59\uacbc\ub2e4."));
        break;
    }
    case PAGER_:
        x.set(Flag::PAGER);
        noise(machsnd::PAGER_KEY, .7f);
        note(say(L"The pager is on your belt. O looks at it.",
            L"\uc090\uc090\ub97c \ud5c8\ub9ac\uc5d0 \ucc3c\ub2e4. O \ud0a4\ub85c \ubcf8\ub2e4."));
        break;
    case ANSWER_:
        g.button = s.arg; noise(machsnd::DECK_DOWN, .3f);
        if (s.arg == 0) {
            if (!g.play.empty() || g.play_note >= 0) { g.play.clear(); g.play_note = -1; g.answer = Saying(); break; }
            for (int i = exchange::kNotes - 1; i >= 0; --i)
                if (x.s.note[i].what && (!x.s.note[i].heard || !x.unheard()))
                    g.play.push_back(i);    // new ones; with none new, all of them again
            if (g.play.empty()) note(say(L"No messages.", L"\uba54\uc2dc\uc9c0\uac00 \uc5c6\ub2e4."));
            g.play_at = real() + .8;
        } else if (s.arg == 1) {
            bool all = true;
            for (auto& n : x.s.note) all = all && (!n.what || n.heard);
            if (all) {
                for (auto& n : x.s.note) n = exchange::Note();
                noise(machsnd::BEEP, .2f);
            } else
                note(say(L"Not before you have heard them.",
                    L"\uc544\uc9c1 \ub4e3\uc9c0 \uc54a\uc740 \uba54\uc2dc\uc9c0\uac00 \uc788\ub2e4."));
        }
        break;
    case ANSWER_UP: g.button = -1; break;
    case HLIFT: g.house.lift(x, exchange::kOwnLine); break;
    case HHANG: g.house.hang(x); break;
    case HKEY_DOWN:
        g.hkey = s.arg;
        g.key_since = real();
        if (g.house.up()) g.house.key(x, key_char(s.arg));
        else noise(machsnd::KEY, .35f, float(s.arg));
        break;
    case HKEY_UP: g.hkey = -1; break;
    case TEAR_: case TEAR_ON: {
        const year::Marked* list;
        year::marked(&list);
        const int was = year::today(), to = s.event == TEAR_ ? was + 1 : list[year::next_marked(was)].first;
        g.torn = was;
        g.torn_at = real();
        year::go(to);
        for (int i = 0; i < (s.event == TEAR_ ? 1 : 3); ++i) noise(machsnd::PAPER, .9f - .2f * float(i));
        break;
    }
    case SLEEP_: g.sleep_at = real(); noise(machsnd::PENCIL, .5f); break;
    default: break;
    }
}
// What a touch means. Queues the hand's way there; the thing itself happens when it arrives.
void act(int id) {
    Game& g = *G;
    if (id < 0 || g.leaving) return;
    const V3 p = place_of(id);
    if (g.look >= 0 && id != SHEET) { g.look = -1; return; }
    if (id >= KEY && id < KEY + 12) { press_at(id, KEY_DOWN, KEY_UP, id - KEY); return; }
    if (id == RECEIVER) {
        step(p, show::GRIP, 0, .12f);
        step(p, show::GRIP, .6f, .06f, g.pay.call.up() ? HANG_ : LIFT_);
        step(p + V3{0, 10, 24}, show::REST, 0, .12f);
        return;
    }
    if (id == SLOT) {
        const int c = coin_choice();
        if (c >= 0) act(COINS + c);
        else
            note(say(L"No coins. The operator is on 100, and she can ask them to pay.",
                L"\ub3d9\uc804\uc774 \uc5c6\ub2e4. \uad50\ud658\uc740 100\ubc88, \uc0c1\ub300\uac00 \uc694\uae08\uc744 "
                L"\ub0b4\uac8c \ud560 \uc218 \uc788\ub2e4."));
        return;
    }
    if (id == EJECT || id == LOUD) { press_at(id, CARD_OUT_, LOUD_, id == LOUD); return; }
    if (id == TRAY) {
        step(p, show::REST, 0, .14f);
        step(p + V3{0, -4, -6}, show::REST, 1, .12f, TAKE_);
        step(p + V3{0, 12, 22}, show::REST, 0, .14f);
        return;
    }
    if (id == BOOK) { step(p, show::REST, .4f, .18f, OPEN_BOOK); return; }
    if (id == BEHIND) {
        if (g.book_tipped) {
            step({108, 640, -128}, show::REST, 0, .16f);
            step({106, 582, -163}, show::PINCH, .5f, .26f, FOUND_);
            step({100, 640, -110}, show::REST, 0, .16f);
        } else step(p, show::REST, .6f, .22f, TIP_BOOK);
        return;
    }
    if (id == NOTICE || id == PLAN || id == SHEET) { g.look = g.look == id ? -1 : id; return; }
    if (id >= COINS && id < COINS + 8) {
        int c[8];
        purse(c);
        if (c[id - COINS] < 0) return;
        const int holds = 1 | c[id - COINS] << 8;
        const V3 slot = phone_at()(model::kSlot + V3{0, 0, 9});
        step(p, show::PINCH, .5f, .12f);
        step(p + V3{0, 34, 30}, show::PINCH, 0, .10f, NONE_, 0, holds);
        step(slot, show::PINCH, 0, .16f, NONE_, 0, holds);
        step(slot + V3{0, 0, -6}, show::PINCH, .6f, .06f, COIN_IN, id - COINS, holds);
        step(slot + V3{4, -8, 22}, show::PINCH, 0, .08f);
        return;
    }
    if (id >= CARDS && id < CARDS + 4) {
        const int w = wallet(id - CARDS);
        if (w < 0) return;
        const int holds = 2 | g.x.s.wallet[w].picture << 8;
        const V3 slot = phone_at()(model::kCardSlot + V3{0, 1, 26});
        step(p, show::PINCH, .5f, .14f);
        step(p + V3{0, 40, 34}, show::PINCH, 0, .12f, NONE_, 0, holds);
        step(slot, show::PINCH, 0, .20f, NONE_, 0, holds);
        step(slot + V3{0, 0, -14}, show::PINCH, .7f, .20f, CARD_IN_, w, holds);
        step(slot + V3{6, -14, 20}, show::REST, 0, .10f);
        return;
    }
    if (id == LEFT_PAGE || id == RIGHT_PAGE) {
        step(
            p + V3{id == LEFT_PAGE ? -30.f : 30.f, 10, 0}, show::PINCH, .5f, .12f, TURN_LEAF, id == LEFT_PAGE ? -1 : 1);
        step(p, show::REST, 0, .24f);
        return;
    }
    if (id == CALENDAR) { g.focus = ON_CAL; g.u = .1f; g.v = -.3f; return; }
    if (id == CLOCK) { g.focus = ON_CLOCK; g.u = 0; g.v = .2f; return; }
    if (id == PAGE_) {
        step(p, show::PINCH, .5f, .16f);
        step(p + V3{0, -10, 26}, show::PINCH, 0, .10f, TEAR_, 0);
        step(p + V3{40, -40, 60}, show::REST, 0, .20f);
        return;
    }
    if (id == ALARM_) { step(p, show::POINT, 0, .12f); step(p, show::POINT, 1, .10f, SLEEP_); step(p, show::POINT, 0, .2f); return; }
    if (id == TELLY) {
        g.focus = ON_TV;
        g.u = .42f;
        g.v = -.40f;
        if (g.set[0] && !g.set[0]->on) {
            g.set[0]->on = true;
            noise(machsnd::TV_ON, .6f);
        }
        return;
    }
    if (id == HOUSE || id == ANSWERER) { g.focus = ON_PHONE; g.u = id == HOUSE ? -.2f : .3f; g.v = 0; return; }
    if (id == RECORDER) { g.focus = ON_DECK; g.u = 0; g.v = .3f; return; }
    if (id == DISH) { step(p, show::REST, .6f, .20f, DISH_); step(p + V3{0, 30, 20}, show::REST, 0, .16f); return; }
    if (id == PAGER) { step(p, show::PINCH, .6f, .18f, PAGER_); step(p + V3{0, 60, 60}, show::GRIP, 0, .20f); return; }
    if (id >= LYING && id < LYING + 3) {
        const int c = lying(id - LYING);
        if (!c) return;
        if (g.focus == ON_DECK) {
            step(p, show::PINCH, .5f, .14f, TAKE_TAPE, c); step(p + V3{0, 44, 24}, show::PINCH, 0, .14f);
        } else {
            g.x.s.reserve[5] = c;
            noise(machsnd::PENCIL, .4f);
            std::wstring w = say(L"In your pocket: ", L"\uc8fc\uba38\ub2c8 \uc18d: ");
            for (int k = 0; k < 2; ++k) {
                const auto t = tape::label(g.x, (c - 1) * 2 + k);
                w += (k ? L" / " : L"") + (t.empty() ? std::wstring(L"-") : t);
            }
            note(w);
        }
        return;
    }
    if (id >= HKEY && id < HKEY + 12) { press_at(id, HKEY_DOWN, HKEY_UP, id - HKEY); return; }
    if (id == HRECEIVER) {
        step(p, show::GRIP, 0, .12f);
        step(p, show::GRIP, .6f, .06f, g.house.up() ? HHANG : HLIFT);
        return;
    }
    if (id >= APLAY && id <= AAWAY) { press_at(id, ANSWER_, ANSWER_UP, id - APLAY); return; }
    if (id >= RKEY && id < RKEY + 20) { press_at(id, TV_KEY, TV_UP, (id - RKEY) | kRemote[id - RKEY] << 8); return; }
    if (id >= DKEY && id < DKEY + 6) { press_at(id, DECK_, NONE_, id - DKEY, .09f); return; }
    if (id == LID) { step(p, show::PINCH, .5f, .14f, LID_); return; }
    if (id == CASSETTE && g.deck.open()) {
        step(p, show::PINCH, .5f, .14f, OUT_TAPE);
        step(p + V3{0, 30, 46}, show::PINCH, 0, .18f);
        return;
    }
    if (id == WELL) {
        step(p + V3{0, 12, 30}, show::PINCH, 0, .14f);
        step(p, show::PINCH, .5f, .16f, INSERT_);
        step(p + V3{0, 10, 34}, show::REST, 0, .12f);
        return;
    }
    if (id == LAY) { step(p, show::PINCH, .5f, .16f, LAY_); step(p + V3{0, 26, 16}, show::REST, 0, .12f); return; }
    if (id == PENCIL) {
        const V3 hub = deck_at()({-9, 44, 46});
        step(p, show::PINCH, .5f, .16f);
        step(hub, show::PINCH, 0, .22f, NONE_, 0, 4);
        for (int i = 0; i < 6; ++i) { step(hub + V3{3.f * float(i % 2), 0, 0}, show::PINCH, .5f, .20f, PENCIL_, 0, 4); }
        return;
    }
    if (id >= PAD && id < PAD + 19) {
        const char* k = "123456789t0hRGYBrsm";
        press_at(id, TV_KEY, TV_UP, (id - PAD) | k[id - PAD] << 8);
        return;
    }
    if (id == TUNE || id == VOLUME) {
        note(say(L"Turn it: left and right.", L"\uc88c\uc6b0\ub85c \ub3cc\ub9b0\ub2e4."));
        return;
    }
}
void turn(int id, float by) {    // knobs: with the wheel, or left and right while the hand is on them
    Game& g = *G;
    if (id == TUNE) {
        const float was = g.needle;
        g.needle = (std::max)(0.f, (std::min)(1.f, g.needle + by));
        if (std::fabs(was - g.needle) > 1e-6f && int(was * 100) != int(g.needle * 100)) noise(machsnd::PENCIL, .08f);
    }
    if (id == VOLUME) g.volume = (std::max)(0.f, (std::min)(1.f, g.volume + by));
}
float mhz(float needle) { return 88 + 20 * needle; }
int station(float needle, float* strength) {                          // 97.1 and 104.9
    const float f = mhz(needle), a = std::fabs(f - 97.1f), b = std::fabs(f - 104.9f);
    const auto s = [](float d) { return (std::max)(0.f, (std::min)(1.f, 1.25f - d / .45f)); };
    if (strength) *strength = (std::max)(s(a), s(b));
    return s(a) > 0 ? tape::KINGSMERE : s(b) > 0 ? tape::UNDERTOW : tape::HISS;
}

// ==================================================================================================== what was heard,
// for a test: machine wav SECONDS FILE
struct Reel { std::vector<short> s; std::atomic<size_t> at{0}; std::atomic<bool> on{false}; std::string file; } g_reel;
void reel_done() {
    if (g_reel.s.empty() || g_reel.on.load() || g_reel.file.empty()) return;
    FILE* f = nullptr;
    if (!fopen_s(&f, g_reel.file.c_str(), "wb") && f) {
        const uint32_t n = uint32_t(g_reel.at.load() * 2), head[11] = {0x46464952, n + 36, 0x45564157, 0x20746D66, 16,
                                                               0x00020001, 44100, 176400, 0x00100004, 0x61746164, n};
        fwrite(head, 4, 11, f); fwrite(g_reel.s.data(), 2, g_reel.at.load(), f); fclose(f);
        log("machines: heard %u bytes", n);
    }
    g_reel.file.clear();
}

// ==================================================================================================== input
bool down(int vk) { return game_focused() && (GetAsyncKeyState(vk) & 0x8000) != 0; }
bool edge(int vk) { const bool d = down(vk), e = d && !G->was[vk]; G->was[vk] = d; return e; }
keys::Pad g_pad;
bool page_waits() { for (const auto& p : G->x.s.page) if (p.state == 1) return true; return false; }
std::deque<std::string> g_test;                                       // the test channel's commands, taken one a tick
std::mutex g_test_lock;
void speak() { Game& g = *G; if (g.pay.call.listening()) g.pay.call.speak(); if (g.house.listening()) g.house.speak(); }
void type(char c) {                                                   // a key of the keyboard as a key of the machine
    Game& g = *G;
    const int k = key_index(c);
    if (g.mode == show::IN_BOX && k >= 0) { g.look = -1; act(KEY + k); }
    else if (g.mode == show::IN_ROOM && g.focus == ON_PHONE && k >= 0) act(HKEY + k);
    else if (g.mode == show::IN_ROOM && g.focus == ON_TV) {
        const char* p = c ? strchr(kRemote, c) : nullptr;
        if (p) act(RKEY + int(p - kRemote));
    } else if (g.mode == show::AT_SHOP) {
        static const char* const all = "123456789t0hRGYBrsm";
        const char* p = c ? strchr(all, c) : nullptr;
        if (p) act(PAD + int(p - all));
    } else if (g.mode == show::IN_ROOM && g.focus == ON_DECK && c >= '1' && c <= '6') act(DKEY + c - '1');
    else if (g.mode == show::IN_ROOM && g.focus == WIDE && c >= '1' && c <= '3')
        act(c == '1' ? TELLY : c == '2' ? HOUSE : RECORDER);
    else if (g.mode == show::IN_ROOM && g.focus == WIDE && (c == '4' || c == '5')) act(c == '4' ? CALENDAR : CLOCK);
}
void input() {
    Game& g = *G;
    const uint32_t flags = input_gate_take_shut(), fresh = flags & ~g.was_flags;
    g.was_flags = flags;
    int dx = 0, dy = 0;
    input_gate_mouse(&dx, &dy);
    const bool knob = g.on == TUNE || g.on == VOLUME;
    if (dx || dy) {
        const bool turning = knob && down(VK_LBUTTON);
        if (turning) turn(g.on, float(dx) * (g.on == TUNE ? .0006f : .004f));
        else {
            g.u = (std::max)(-1.f, (std::min)(1.f, g.u + float(dx) * .0021f));
            g.v = (std::max)(-1.f, (std::min)(1.f, g.v - float(dy) * .0030f));
        }
    }
    const auto way = [&](int vk, uint32_t bit) { return edge(vk) || (fresh & bit); };
    const bool l = way(VK_LEFT, 4), r = way(VK_RIGHT, 8), up = way(VK_UP, 1), dn = way(VK_DOWN, 2);
    if (knob && (down(VK_LEFT) || down(VK_RIGHT)))
        turn(g.on, (down(VK_RIGHT) ? 1.f : -1.f) * (g.on == TUNE ? .0016f : .02f));
    else if (g.mode == show::AT_BOOK && (l || r)) act(l ? LEFT_PAGE : RIGHT_PAGE);
    else if (g.focus == ON_CLOCK && (l || r)) { g.alarm = std::fmod(g.alarm + (r ? .5f : 23.5f), 24.f); noise(machsnd::PENCIL, .15f); }
    else if (l || r || up || dn) hop(int(r) - int(l), int(up) - int(dn));
    if (edge(VK_LBUTTON) || edge(VK_RETURN) || edge('E') ||
        (fresh & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN))) {
        if (g.on >= 0) act(g.on);
        else if (g.look >= 0) g.look = -1;
        else speak();
    }
    if (edge(VK_ESCAPE) || edge(VK_RBUTTON) || (fresh & 0x1000)) { escape(); return; }
    if (edge(VK_SPACE) || (fresh & tr1::IN_JUMP)) speak();
    const bool shift = down(VK_SHIFT);
    for (int i = 0; i < 10; ++i) {
        const bool a = edge('0' + i), b = edge(VK_NUMPAD0 + i);
        if (a || b) type(a && shift && i == 8 ? '*' : a && shift && i == 3 ? '#' : char('0' + i));
    }
    if (edge(VK_MULTIPLY)) type('*');
    if (edge(VK_DIVIDE)) type('#');
    if (g.mode == show::IN_BOX) {
        if (edge('H')) act(RECEIVER);
        if (edge('C')) act(SLOT);
        if (edge('K')) { if (g.pay.card_in() >= 0) act(EJECT); else act(CARDS); }
        if (edge('B')) act(BOOK);
        if (edge('V')) act(BEHIND);
        if (edge('T')) act(TRAY);
    } else if (g.mode == show::AT_BOOK) {
        if (edge(VK_NEXT)) act(RIGHT_PAGE);
        if (edge(VK_PRIOR)) act(LEFT_PAGE);
        if (edge('B')) escape();
    } else if (g.mode == show::IN_ROOM || g.mode == show::AT_SHOP) {
        if (g.focus == ON_PHONE) { if (edge('H')) act(HRECEIVER); if (edge('A')) act(APLAY); }
        else { for (const char* p = "THRS"; *p; ++p) if (edge(*p)) type(char(*p + 32)); if (edge('X')) type('m'); }
        if (g.focus == ON_CAL && edge('N')) step(place_of(PAGE_), show::PINCH, .5f, .14f, TEAR_ON);
        if (g.focus == ON_DECK) {
            if (edge('L')) act(LID);
            if (edge('N') && g.carry) {
                g.carry_side ^= 1;
                noise(machsnd::PENCIL, .5f);
            }
        }
    }
}

// ==================================================================================================== each tick
void clock() {
    Game& g = *G;
    const int ticks = daylight::clock_ticks().load(std::memory_order_relaxed), minutes = town::minutes(ticks) + g_shift;
    g.x.now.day = g_shift ? 87 + minutes / 1440 : year::count();
    g.x.now.second = (minutes % 1440) * 60. + (ticks % 90) * (60. / 90) + g.held;
    g.x.air.ko = ko();
    g.x.air.rain = weather::rain();
    g.x.air.snow = weather::snow();
    g.x.air.wet = weather::wet();
    g.x.air.cover = weather::snow_cover();
    g.x.air.wind = weather::wind();
    g.x.air.fog = weather::fog();
    g.x.air.cloud = weather::cloud();
    g.x.air.warm = year::now().warm;
}
int g_road = -1;                                           // for tests: machine road KIND STREET
// The roads as they are, for the wireless (city_roads.h).
void roads() {
    if (g_road >= 0) { G->x.air.road = uint8_t(g_road & 15); G->x.air.road_street = uint8_t(g_road >> 4); return; }
    static roadnews::Watcher watcher;
    static double next = 0;
    if (real() < next) return;
    next = real() + 1;
    static std::vector<roadnews::Car> cars;
    cars.clear();
    float broken[2], closed[2];
    bool is_broken = false, is_closed = false;
#if __has_include("city_traffic_out.inl")
    if (const auto* const t = city::life_traffic()) {
        for (int i = 0; i < t->size(); ++i) if (const auto& c = (*t)[i]; c.doing == traffic::Driving && c.why != traffic::ForSirens) cars.push_back({c.now.x / 1024, c.now.z / 1024, std::fabs(c.speed)});
        static std::vector<traffic::Sign> sign;
        t->signs(sign);
        if (!sign.empty()) { broken[0] = sign[0].x / 1024; broken[1] = sign[0].z / 1024; is_broken = true; }
    }
#endif
#if __has_include("city_watch.h")
    watch::Thing thing[12];
    for (int i = 0, n = watch::things(thing, 12); i < n && !is_closed; ++i) if (thing[i].kind == watch::Tape) { closed[0] = thing[i].x / 1024; closed[1] = thing[i].z / 1024; is_closed = true; }
#endif
    Game& g = *G;
    const bool ice = g.x.air.warm <= 0 && (g.x.air.wet > .15f || g.x.air.cover > .05f);
    const auto n = watcher.step(cars.data(), int(cars.size()), is_broken ? broken : nullptr, is_closed ? closed : nullptr, ice);
    g.x.air.road = n.road; g.x.air.road_street = n.street;
}
int street_here(float x, float z) { int a, b; city::streets_at(x / 1024, z / 1024, a, b); return a; }
void town_remembers(uint8_t* l) {
    Game& g = *G;
    const float x = float(at<int32_t>(l, tr1::ITEM_POS_X)) - kX0, y = kY0 - float(at<int32_t>(l, tr1::ITEM_POS_Y)),
                z = float(at<int32_t>(l, tr1::ITEM_POS_Z)) - kZ0;
    const float v = std::hypot(x - g.last[0], z - g.last[2]);
    const bool ride = veh_rt::is_riding() || bike_riding();
    const bool swims = at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) != 0;
    g.wet_for = swims ? g.wet_for + kTick : 0;
    if (g.wet_for > 2.5 && g.wet_for < 2.5 + kTick * 1.5) g.x.happened(Event::Swim, street_here(x, z));
    if (v < 900) {
        if (ride && v > 380) g.x.happened(Event::Speeding, street_here(x, z));
        if (ride && g.speed > 230 && v < g.speed * .35f) g.x.happened(Event::Crash, street_here(x, z));
        g.speed = v;
    } else g.speed = 0;
    if (at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) == 4 &&
        (raw_input_flags() & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN)))
        g.x.happened(Event::Shots, street_here(x, z));
    const int moved = cityphys::ready() ? cityphys::stats().moved : 0;
    if (moved > g.knocked && !swims) g.x.happened(Event::Knock, street_here(x, z));
    g.knocked = moved;
    city::Ground gr;
    const bool roof = !ride && !swims && city::ground(x + kX0, kY0 - y, z + kZ0, gr) && gr.built &&
                      y > gr.height + 1500;
    g.roof_for = roof ? g.roof_for + kTick : 0;
    if (g.roof_for > 4 && g.roof_for < 4 + kTick * 1.5) g.x.happened(Event::Climb, street_here(x, z));
    // A pager hears nothing under water, nor under a bridge.
    g.x.signal(!swims && !(city::ground(x + kX0, kY0 - y, z + kZ0, gr) && gr.water && y < -city::kDeck));
    g.last[0] = x; g.last[1] = y; g.last[2] = z;
}
yearplay::Her g_guest;                                               // what the test channel does with it
void offers(uint8_t* l) {
    Game& g = *G;
    g.offer = 0;
    const double x = at<int32_t>(l, tr1::ITEM_POS_X), y = at<int32_t>(l, tr1::ITEM_POS_Y),
                 z = at<int32_t>(l, tr1::ITEM_POS_Z);
    int near_ = -1;
    float best = 1e9f;
    for (int i = 0; i < int(g.place.box.size()); ++i) {
        if (fallen(i)) continue;
        const V3 q = local_of(g.place.box[size_t(i)], x, y, z);
        const float d = std::hypot(q.x, q.z);
        if (d < best && std::fabs(q.y) < 700) {
            best = d;
            near_ = i;
        }
    }
    g.near_box = near_;
    g.x.lara_at(near_ >= 0 && best < 5200 ? near_ : -1, kTick);
    const int state = at<int16_t>(l, tr1::ITEM_STATE);
    const uint32_t raw = raw_input_flags(), fresh = raw & ~g.was_flags;
    g.was_flags = raw;
    const bool pressed = edge('E') || (fresh & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN));
    // Up against a wall she stands and walks by turns; what is offered must not go with that.
    const bool feet = state == tr1::ST_STOP || state == 0 || state == 1 || state == 5 || state == 6 || state == 7 || (state >= 20 && state <= 22);
    const bool free_ = feet && !input_gate_active() && !veh_rt::is_riding() && !bike_riding() &&
                       at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) == 0 &&
                       at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) == 0 &&
                       at<int16_t>(l, tr1::ITEM_HITPOINTS) > 0 && !quest_scene_on() && real() - g.since > .5;
    if (near_ >= 0) { const V3 q = local_of(g.place.box[size_t(near_)], x, y, z); 
        const float a = float(at<int16_t>(l, tr1::ITEM_ROT_Y)) * (3.14159265f / 32768);
        const V3 to = show::frame(g.place.box[size_t(near_)]).turn(V3{0, 0, 0} - V3{q.x, 0, q.z - 60});
        if (std::hypot(q.x, q.z - 420) < 430 && q.z > 120 &&
            (std::sin(a) * to.x + std::cos(a) * to.z) > .35f * kit::length(to))
            g.offer = 1;
    }
    if (!g.offer && g.place.room_there) {
        const V3 q = local_of(g.place.door, x, y, z);
        if (std::fabs(q.x - 40) < 420 && q.z > 0 && q.z < 900 && std::fabs(q.y) < 500) g.offer = 2;
    }
    if (!g.offer && g.place.shop_there) {
        const V3 q = local_of(g.place.shop, x, y, z);
        if (std::fabs(q.x) < 760 && q.z > 150 && q.z < 1000 && std::fabs(q.y) < 500) g.offer = 3;
    }
    enum { TheYears = 9 };                                            // beside 1, 2 and 3
    const float yaw = float(at<int16_t>(l, tr1::ITEM_ROT_Y)) * (3.14159265f / 32768);
    if (!free_ || g.pager_up) g.offer = 0;
    if (const auto* msg = pier::tick(float(x)-kX0, kY0-float(y), float(z)-kZ0, yaw, !g.pager_up && !menu_is_open() && !input_gate_active() && !quest_scene_on() && !veh_rt::is_riding() && !bike_riding() && at<int16_t>(l,tr1::ITEM_HITPOINTS)>0, pressed, ko())) { note(msg); noise(machsnd::KEY,.38f,3); }
    if (g.offer) {
        const show::Place& p = g.offer == 1 ? g.place.box[size_t(near_)] : g.offer == 2 ? g.place.door : g.place.shop;
        const V3 q = local_of(p, x, y, z), to = show::frame(p).turn(V3{-q.x, 0, -q.z});
        actkey::claim(actkey::Machine, g.offer, actkey::off_by(yaw, float(to.x), float(to.z)), std::hypot(float(q.x), float(q.z)) / 434);
        if (!actkey::mine(actkey::Machine, g.offer)) g.offer = 0;      // somebody or something she faces more squarely
    }
    {                                                                 // the year's own things (year_play.h)
        const bool within = yearplay::inside() && !menu_is_open();
        yearplay::Her her;
        her.x = float(x) - kX0; her.y = kY0 - float(y); her.z = float(z) - kZ0; her.yaw = yaw;
        her.free = free_ && !g.pager_up;
        her.mine = actkey::mine(actkey::Machine, TheYears);
        her.action = pressed;
        her.back = within && (edge(VK_ESCAPE) || edge(VK_BACK) || (fresh & tr1::IN_JUMP) != 0);
        her.side = within ? (edge(VK_RIGHT) || edge('D') || (fresh & 8u) != 0) - (edge(VK_LEFT) || edge('A') || (fresh & 4u) != 0) : 0;
        for (int i = 0; i < 3; ++i) if (edge('1' + i)) her.choice = i + 1;
        if (!yearplay::hints().empty() && yearplay::hints()[0].key == L"1") for (int i = 0; i < 3; ++i) if (g_pad.hit(i == 0 ? keys::PadL : i == 1 ? keys::PadU : keys::PadR)) her.choice = i + 1;
        const int32_t* e = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
        her.ears[0] = float(e[0]) - kX0; her.ears[1] = kY0 - float(e[1]); her.ears[2] = float(e[2]) - kZ0;
        her.action = her.action || g_guest.action; her.back = her.back || (within && g_guest.back);
        if (within && g_guest.side) her.side = g_guest.side;
        if (g_guest.choice) her.choice = g_guest.choice;
        her.mine = her.mine || g_guest.action || g_guest.choice;      // the test channel stands for her
        g_guest = yearplay::Her();
        yearplay::step(her, real());
        float off = 0, metres = 0;
        bool face = false;
        if (yearplay::inside()) { actkey::within(actkey::Machine, TheYears); g.offer = 0; return; }
        if (yearplay::offered(&off, &metres, &face)) actkey::claim(actkey::Machine, TheYears, off, metres, actkey::Facing, face);
    }
    if (g.offer && pressed)
        enter(g.offer == 1 ? show::IN_BOX : g.offer == 2 ? show::IN_ROOM : show::AT_SHOP, g.offer == 1 ? near_ : -1);
}
void hold_visitor(uint8_t* l) {                                       // the same in the museum's one room, and at a telescope
    float p[3], yaw = 0;
    if (yearplay::standing(p, yaw)) {
        at<int32_t>(l, tr1::ITEM_POS_X) = int32_t(std::lround(p[0] + kX0));
        at<int32_t>(l, tr1::ITEM_POS_Y) = int32_t(std::lround(kY0 - p[1]));
        at<int32_t>(l, tr1::ITEM_POS_Z) = int32_t(std::lround(p[2] + kZ0));
        at<int16_t>(l, tr1::ITEM_ROT_Y) = int16_t(std::lround(yaw * 32768 / 3.14159265));
    }
    at<int16_t>(l, tr1::ITEM_SPEED) = 0; at<int16_t>(l, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(l, tr1::ITEM_FLAGS) &= uint16_t(~tr1::ITEM_AIRBORNE);
}
void hold_lara(uint8_t* l) {    // she stands where she stepped to, whatever her own tick made of it
    Game& g = *G;
    const show::Place* p = own();
    if (!p) return;
    const double t = real() - g.since;
    V3 q;
    if (g.mode == show::IN_ROOM) q = {0, 0, 360};
    else if (g.mode == show::AT_SHOP) q = {90, 0, 760};
    else q = {-6, 50, 104};
    if (g.leaving || (t < .70 && g.mode != show::IN_ROOM))    // the eye goes over her head, both ways
    {
        at<int32_t>(l, tr1::ITEM_POS_X) = g.from[0];
        at<int32_t>(l, tr1::ITEM_POS_Y) = g.from[1];
        at<int32_t>(l, tr1::ITEM_POS_Z) = g.from[2];
    } else {
        double w[3];
        level_of(*p, q, w);
        at<int32_t>(l, tr1::ITEM_POS_X) = int32_t(std::lround(w[0]));
        at<int32_t>(l, tr1::ITEM_POS_Y) = g.mode == show::AT_SHOP ? g.from[1] : int32_t(std::lround(w[1]));
        at<int32_t>(l, tr1::ITEM_POS_Z) = int32_t(std::lround(w[2]));
    }
    // She faces away from us, towards the machine.
    const Mat m = show::frame(*p);
    const V3 f = m.turn({0, 0, -1});
    at<int16_t>(l, tr1::ITEM_ROT_Y) = int16_t(std::lround(std::atan2(f.x, f.z) * 32768 / 3.14159265));
    at<int16_t>(l, tr1::ITEM_SPEED) = 0; at<int16_t>(l, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(l, tr1::ITEM_FLAGS) &= uint16_t(~tr1::ITEM_AIRBORNE);
}
void answerphone() {                                                  // reads its tape aloud
    Game& g = *G;
    if (g.play.empty() && g.play_note < 0) return;
    const double t = real();
    if (g.answer.serial) g.answer.age = t - g.play_at;
    if (t < g.play_at || (g.answer.serial && g.answer.age < g.answer.length + .35)) return;
    if (g.play_note < 0) { g.play_note = g.play.front(); g.play.erase(g.play.begin()); g.play_line = 0; }
    auto& n = g.x.s.note[g.play_note];
    std::wstring en, kr;
    exchange::Voice v;
    if (g.x.note_line(n, g.play_line, en, kr, v)) {
        ++g.play_line;
        g.answer.serial = ++g.said_serial + 100000;
        g.answer.en = en;
        g.answer.ko = kr;
        g.answer.voice = v;
        g.answer.machine = true;
        g.answer.age = 0;
        g.answer.length = exchange::seconds_of(v, en);
        g.play_at = t;
        return;
    }
    n.heard = 1;
    noise(machsnd::BEEP, .22f);
    g.answer.serial = 0;
    g.play_note = -1;
    g.play_at = t + 1.1;
}
void recorder(double dt) {
    Game& g = *G;
    float strong = 0;
    const int st = station(g.needle, &strong);
    // What it hears: the radio if that is turned up, else the little microphone; the telephone, if one is off its hook
    // beside it.
    const int in = g.volume > .03f && st != tape::HISS ? st : g.house.connected() ? int(tape::LINE) : int(tape::STREET);
    g.deck.tick(g.x, dt, in);
    for (const auto c : g.deck.clicks) {
        using C = tape::Deck::Click;
        const auto k = c == C::KeyDown   ? machsnd::DECK_DOWN
                       : c == C::KeyUp   ? machsnd::DECK_UP
                       : c == C::Blocked ? machsnd::DECK_BLOCKED
                       : c == C::Slam    ? machsnd::DECK_SLAM
                       : c == C::Lid     ? machsnd::DECK_LID
                       : c == C::LidShut ? machsnd::DECK_LID_SHUT
                       : c == C::Pencil  ? machsnd::PENCIL
                                         : machsnd::DECK_START;
        if (g.mode == show::IN_ROOM) noise(k, .55f);
    }
    if (g.deck.state() == tape::Deck::Chewed && g.mode == show::IN_ROOM)
        note(say(L"It has chewed the tape. Open the lid; there are pencils.",
            L"\ud14c\uc774\ud504\uac00 \uc539\ud614\ub2e4. \ub69c\uaed1\uc744 \uc5f4\uc790. \uc5f0\ud544\uc740 "
            L"\uc800\uae30 \uc788\ub2e4."));
    g.deck.clicks.clear();
    // Tones are only sound: played beside an open line, they dial.
    const auto& o = g.deck.out();
    if (o.piece && o.piece->kind == tape::Piece::Tones && !o.radio) {
        const int k = int(o.into / .28);
        if (k >= 0 && k < int(o.piece->en.size()) && int(g.dialling.size()) == k) {
            g.dialling += char(o.piece->en[size_t(k)]);
            if (g.house.up() && (g.house.state() == Call::Open || g.house.state() == Call::Dialling))
                g.house.key(g.x, g.dialling.back());
        }
    } else g.dialling.clear();
}

// ==================================================================================================== sound
// While Undertow plays her tape every radio in the town is tuned to it.
bool on_air_tonight() {
    const auto& s = G->x.s;
    return s.tape_air > 0 && s.air > s.tape_air && s.air < s.tape_air + 330;
}
// The radio of the car she drives: 0 Kingsmere, 1 Undertow, -1 off, or no car.
int car_station() {
    const int set = G->x.s.reserve[4];
    return !veh_rt::is_riding() || set < 0 || set >= 2 ? -1 : on_air_tonight() ? 1 : set;
}
void car_radio() {
    Game& g = *G;
    const bool ride = veh_rt::is_riding();
    if (ride && !g.rode) g.radio_at = real();
    g.rode = ride;
    if (ride && !menu_is_open() && !map_is_open() && (edge('N') || (g_pad.tapped(keys::PadLB) && !veh_rt::at_garage() && !quest_drive_offer()))) {
        g.x.s.reserve[4] = (g.x.s.reserve[4] + 1) % 3;
        g.radio_at = real();
        noise(machsnd::RUBBER, .5f);
    }
}
// The recording of a line (speech.h), as the loudspeaker's: the machines' own bands, hiss and flutter are put on while it plays.
// What has no recording is not heard: its words are read, and the line or the tape goes on with its little noise.
void recorded(machsnd::Channel& c, const exchange::Voice& v, const std::wstring& en, float level) {
    speech::Clip k;
    if (speech::find(v.hz, v.size, en, k) == speech::There) {
        c.kind = 9; c.clip = k.pcm; c.frames = k.frames; c.rate = k.rate;
        c.level = level * (.55f + .45f * (std::min)(1.f, v.loud));
    } else { c.kind = 0; c.level = 0; }
}
void say_into(machsnd::Channel& c, const Saying& s, float level) {
    c.serial = s.serial * 2 + 1;
    c.into = float(s.age);
    c.length = float(s.length);
    recorded(c, s.voice, s.en, level);
}
void piece_into(machsnd::Channel& c, const tape::Piece& p, double into, int slot, float speed, float level) {
    Game& g = *G;
    // A new number for every new piece, also when the same words come again.
    if (&p != g.piece[slot] || p.from != g.piece_from[slot]) {
        g.piece[slot] = &p;
        g.piece_from[slot] = p.from;
        ++g.piece_serial[slot];
    }
    using K = tape::Piece;
    c.kind = uint8_t(p.kind == K::Music     ? 1
                     : p.kind == K::Speech  ? 2
                     : p.kind == K::Jingle  ? 3
                     : p.kind == K::Tones   ? 4
                     : p.kind == K::Outside ? 5
                     : p.kind == K::Carrier ? 6
                                            : 0);
    c.id = int16_t(p.id);
    c.serial = g.piece_serial[slot] * 8 + unsigned(slot) + 4000000;
    c.into = float(into);
    c.length = float(p.length);
    c.speed = speed;
    c.level = level;
    if (p.kind == K::Speech) { recorded(c, p.voice, p.en, level); return; }
    size_t n = 0;                                              // the digits of Tones
    for (wchar_t w : p.en) if (n + 1 < sizeof c.text) c.text[n++] = w < 128 ? char(w) : ' ';
    c.text[n] = 0;
}
void ear(
    float x, float y, float z, float reach, float& left, float& right, float* far_ = nullptr) {    // level coordinates
    const int32_t *e = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X),
                  *t = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
    const float dx = x - float(e[0]), dy = y - float(e[1]), dz = z - float(e[2]),
                d = std::sqrt(dx * dx + dy * dy + dz * dz);
    left = right = 0;
    if (far_) *far_ = (std::min)(1.f, d / reach);
    if (d >= reach) return;
    const float k = (1 - d / reach), gain = k * k / (1 + d / 1600);
    const float fx = float(t[0] - e[0]), fz = float(t[2] - e[2]), l = std::hypot(fx, fz) + 1e-3f,
                side = d > 1 ? (dx * fz - dz * fx) / (l * d) : 0;    // right of the view: positive
    left = gain * (1 - .55f * (std::max)(0.f, side)); right = gain * (1 + .55f * (std::min)(0.f, side));
}
void sounds() {
    Game& g = *G;
    machsnd::Scene s;
    bool inCar = false;
    s.active = true;
    const bool box = g.mode == show::IN_BOX || g.mode == show::AT_BOOK, room = g.mode == show::IN_ROOM,
               shop = g.mode == show::AT_SHOP;
    const double t = real() - g.since;
    const bool shut = (box || room) && !g.leaving && t > .75;
    s.muffle = shut ? room ? .96f : .86f : box ? .3f : 0;
    const Call& c = room ? g.house : g.pay.call;
    if (c.up()) {
        s.tone = uint8_t(c.tone()); s.tone_age = float(c.tone_age()); s.tone_level = 1; s.line = 1;
        if (g.pay.warned() && !room) {
            s.tone = uint8_t(exchange::Tone::Pay);
            s.tone_age = float(std::fmod(real(), 100.));
        }
        const int k = room ? g.hkey : g.key;
        if (k >= 0) { s.key = key_char(k); s.hold = 1; }
        const Saying& q = c.saying();
        if (q.serial) {
            say_into(s.channel[4], q, q.lara ? .75f : 1.f);
            s.outlet[0] = {
                4, uint8_t(q.lara ? machsnd::ROOM : machsnd::EAR), q.lara ? .55f : 1.f, q.lara ? .55f : .55f};
        }
    } else if (const auto& y = yearplay::line(); y.serial && y.hz > 0 && g.mode == show::STREET) {
        Saying z;
        z.serial = 700000 + y.serial; z.en = y.en; z.voice = {y.hz, y.size, y.pace, 1}; z.age = y.age; z.length = y.length;
        if (z.age < z.length + .3) say_into(s.channel[4], z, y.lara ? .75f : 1.f);
        float a = .6f, b = .6f;
        if (!y.close) { ear(y.at[0] + kX0, kY0 - y.at[1], y.at[2] + kZ0, y.reach, a, b); a *= 1.7f; b *= 1.7f; }
        s.outlet[0] = {4, uint8_t(y.wall ? machsnd::WALL : y.close ? machsnd::ROOM : machsnd::OUTSIDE), (std::min)(1.f, a), (std::min)(1.f, b)};
        if (yearplay::inside() && y.close) s.muffle = .35f;
    } else if (g.answer.serial && room) {
        say_into(s.channel[4], g.answer, 1);
        s.channel[4].hiss = 1;
        s.outlet[0] = {4, machsnd::EAR, .7f, .8f};
    }
    s.lamp = box && g_show.box[0].light ? 1.f : 0.f;
    // ---- a box that rings: at its place, or in her ears when she stands in it
    const int ring = g.x.ringing() >= 0 ? g.x.ringing() : g.bell_box;
    if (ring >= 0 && ring < int(g.place.box.size())) {
        double w[3];
        level_of(g.place.box[size_t(ring)], {0, 700, 0}, w);
        ear(float(w[0]), float(w[1]), float(w[2]), 26000, s.bell[0], s.bell[1], &s.bell_far);
        if (box && ring == g.box) {
            s.bell[0] = s.bell[1] = .8f;
            s.bell_far = 0;
        }
    }
    // ---- the recorder and its radio
    int outs = 1;
    if (room) {
        const auto& o = g.deck.out();
        machsnd::Channel& d = s.channel[0];
        float strong = 0;
        station(g.needle, &strong);
        if (o.piece) { piece_into(d, *o.piece, o.into, 0, o.speed, o.level * (o.radio ? strong : 1.f)); }
        else d.kind = 0;
        if (o.speed > 0 || o.radio || (g.volume > .03f && strong < 1)) {
            if (!d.kind) { d.kind = 6; d.id = 0; d.level = 0; d.serial = 77; }
            d.hiss = o.radio ? (1 - strong) * 5 : o.speed > 0 ? 1.6f * o.hiss : (1 - strong) * 5;
            d.wow = o.radio ? 0.f : 1.f;
        }
        const float v = g.volume * .95f;
        s.outlet[outs++] = {0, machsnd::ROOM, v * .85f, v};
        const auto st = g.deck.state();
        s.reel = st == tape::Deck::Stopped || st == tape::Deck::Chewed      ? 0.f
                 : st == tape::Deck::Playing || st == tape::Deck::Recording ? .35f
                                                                            : 1.f;
        s.reel_pitch = st == tape::Deck::Winding     ? .5f + .5f * g.x.s.deck_at / 300
                       : st == tape::Deck::Unwinding ? 1 - .5f * g.x.s.deck_at / 300
                                                     : .05f;
    }
    // ---- the televisions
    if (room || shop) {
        const int k = shop ? 1 : 0;
        const teletext::Set& q = *g.set[k];
        machsnd::Channel& d = s.channel[3];
        if (q.on) {
            s.whine = .8f;
            const std::string say_ = q.saying(g.x);
            if (q.snow(g.x)) { d.kind = 6; d.id = 0; d.serial = 90; d.level = .9f; }
            else if (q.closed(g.x)) { d.kind = 8; d.serial = 91; d.level = .5f; }
            else if (q.video()) {                           // the tape's own music, from the town's bank
                static const int16_t* pcm = nullptr;
                static uint32_t frames = 0, rate = machsnd::kRate;
                if (pcm || city::ears_clip("vv_chip", pcm, frames, rate)) {
                    d.kind = 9; d.serial = 97; d.clip = pcm; d.frames = frames; d.rate = rate; d.speed = 1;
                    d.into = float(q.film_at); d.length = float(frames) / float(rate); d.level = .9f;
                }
            }
            else if (q.channel == 4) { d.kind = 5; d.id = 1; d.serial = 92; d.level = .7f; }
            else {
                if (say_ != g.tv_said[k]) { g.tv_said[k] = say_; ++g.tv_line[k]; g.tv_from[k] = real(); }
                Saying z;
                z.serial = 500000 + g.tv_line[k];
                z.en.assign(say_.begin(), say_.end());
                z.voice = teletext::tv_voice(q.channel);
                z.length = exchange::seconds_of(z.voice, z.en); z.age = real() - g.tv_from[k];
                if (z.age < z.length + .3) say_into(d, z, .8f);
                if (q.channel == 2 || q.channel == 5) {
                    s.channel[2].kind = 7;
                    s.channel[2].serial = 93;
                    s.channel[2].level = .8f;
                }
            }
            const float v = shop ? .34f : .30f;
            s.outlet[outs++] = {3, uint8_t(shop ? machsnd::WALL : machsnd::ROOM), v * 1.1f, v * .8f};
            if (s.channel[2].kind == 7)
                s.outlet[outs++] = {2, uint8_t(shop ? machsnd::WALL : machsnd::ROOM), v * .6f, v * .45f};
        }
    }
    if (const auto w = yearplay::tune(); w.id >= 0 && !room && !shop) {      // the wireless on the sill
        machsnd::Channel& d = s.channel[3];
        d.kind = 1; d.id = int16_t(w.id); d.serial = 95; d.into = float(w.into); d.length = 60; d.level = w.level; d.hiss = 1.2f; d.speed = 1;
        float a, b;
        ear(w.at[0] + kX0, kY0 - w.at[1], w.at[2] + kZ0, 7000, a, b);
        s.outlet[outs++] = {3, machsnd::OUTSIDE, a * 1.5f, b * 1.5f};
    } else if (const auto sung = yearshow::carol(); sung.on && !room && !shop) {   // nine singers under the market's tree
        machsnd::Channel& d = s.channel[3];
        d.kind = 1; d.id = int16_t(sung.tune); d.serial = 96; d.into = float(sung.into); d.length = 62; d.level = .8f * (std::min)(1.f, float(sung.into) / .6f); d.speed = 1;
        float a, b;
        ear(sung.at[0] + kX0, kY0 - sung.at[1], sung.at[2] + kZ0, 13000, a, b);
        s.outlet[outs++] = {3, machsnd::OUTSIDE, a * 1.7f, b * 1.7f};
    }
    // ---- the town's radios: one programme, many loudspeakers
    if (!room) {
        const int hour = g.x.now.hour();
        const bool tonight = on_air_tonight();
        const tape::Ctx now = tape::context(g.x);
        bool use[2] = {};
        const int32_t* e = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
        const auto tuned = [&](size_t i) { return tonight ? 1 : (hour >= 21 || hour < 3) && i % 3 == 0 ? 1 : 0; };
        const auto open_ = [&](size_t i) { return tonight || i == 0 || (hour >= 7 && hour < 23) || i % 4 == 0; };
        struct Near { size_t i; float d; } near_[4];
        int n = 0;
        for (size_t i = 0; i < g.source.size(); ++i) {
            if (!open_(i)) continue;
            const float d = std::hypot(g.source[i].x + kX0 - float(e[0]), g.source[i].z + kZ0 - float(e[2]));
            if (d > 9000) continue;
            if (n == 4 && near_[3].d <= d) continue;
            int k = n < 4 ? n++ : 3;
            while (k > 0 && near_[k - 1].d > d) { near_[k] = near_[k - 1]; --k; }
            near_[k] = {i, d};
        }
        if (const int k = car_station(); k >= 0) {
            inCar = true;
            use[k] = true;
            s.outlet[outs++] = {uint8_t(1 + k), machsnd::ROOM, .30f, .34f};
        }
        if (float l, r; press::speaker(l, r)) {             // the studio itself, or a set in a room that has the true programme
            const int k = tonight ? 1 : 0;
            use[k] = true;
            s.outlet[outs++] = {uint8_t(1 + k), machsnd::ROOM, l, r};
            n = 0;                                          // not from the street as well
        }
        for (int i = 0; i < n && outs < machsnd::kOutlets - 1; ++i) {
            const Source& q = g.source[near_[i].i];
            const int k = tuned(near_[i].i);
            float a, b;
            ear(q.x + kX0, kY0 - q.y, q.z + kZ0, 9000, a, b);
            if (a + b < .01f) continue;
            use[k] = true;
            const float v = (tonight ? 2.1f : 1.4f) * (box ? .35f : 1.f);
            s.outlet[outs++] = {
                uint8_t(1 + k), uint8_t(near_[i].i % 2 && !tonight ? machsnd::WALL : machsnd::OUTSIDE), a * v, b * v};
        }
        for (int k = 0; k < 2; ++k)
            if (use[k] && !(k == 1 && s.channel[2].kind == 7)) {
                double into = 0;
                const tape::Piece& p = g.air[k].at(g.x, k ? tape::UNDERTOW : tape::KINGSMERE, g.x.s.air, now, into);
                piece_into(s.channel[1 + k], p, into, 1 + k, 1, 1);
            }
    }
    machsnd::publish(s);
    hooks().carRadio = inCar;
}

// ==================================================================================================== what is seen
void words(Show& s) {
    Game& g = *G;
    const bool room = g.mode == show::IN_ROOM;
    const Call& c = room ? g.house : g.pay.call;
    const Saying* q = c.up() && c.saying().serial ? &c.saying() : g.answer.serial ? &g.answer : nullptr;
    if (q) {
        s.words = s.ko ? q->ko : q->en;
        s.said = q->length > 0 ? float((std::min)(1., q->age / q->length)) : 1.f;
        s.ink = q->lara ? 0xFFF3DDA0 : q->machine ? 0xFFCFE0E8 : 0xFFF6F2E4;
        s.who = q->lara ? say(L"Lara", L"\ub77c\ub77c") : L"";
        return;
    }
    if (const auto& y = yearplay::line(); y.serial && g.mode == show::STREET) {
        const float d = std::hypot(y.at[0] - g.last[0], y.at[2] - g.last[2]);
        if (y.close || d < y.reach * .8f) {
            s.words = s.ko ? y.ko : y.en; s.who = s.ko ? y.who_ko : y.who; s.said = float((std::min)(1., y.age / y.length));
            s.ink = y.lara ? 0xFFF3DDA0 : y.hz > 0 ? 0xFFF6F2E4 : 0xFFCFE0E8;
            return;
        }
    }
    if (const wchar_t* board = yearplay::reads(); board && s.ko && g.mode == show::STREET) {
        s.words = board; s.who = L""; s.said = 1; s.ink = 0xFFCFD6E8;
        return;
    }
    // The radio: beside it, or in the car.
    const tape::Piece* p = nullptr;
    double into = 0;
    if (room && g.volume > .03f) { const auto& o = g.deck.out(); p = o.piece; into = o.into;
    } else if (g.mode == show::STREET &&
               (car_station() >= 0 ||
                   (!veh_rt::is_riding() && !g.source.empty() &&
                       std::hypot(g.source[0].x - g.last[0], g.source[0].z - g.last[2]) < 2600))) {
        const int k = car_station() >= 0 ? car_station() : on_air_tonight() ? 1 : 0;
        p = &g.air[k].at(g.x, k ? tape::UNDERTOW : tape::KINGSMERE, g.x.s.air, tape::context(g.x), into);
    }
    if (p && p->kind == tape::Piece::Speech && into < p->length - .4) {
        s.words = s.ko ? p->ko : p->en;
        s.said = float((std::min)(1., into / (std::max)(.5, p->length - .5)));
        s.ink = 0xFFCFE0E8;
        s.who = L"";
    }
}
void hints(Show& s) {
    Game& g = *G;
    const auto h = [&](const wchar_t* k, const wchar_t* en, const wchar_t* kr) {
        s.hint.push_back({k, s.ko ? kr : en});
    };
    if (g.leaving) return;
    if (g.pager_up) {
        h(L"O", L"Older", L"\uc774\uc804 \uba54\uc2dc\uc9c0");
        h(L"Esc", L"Put it back", L"\ub123\uae30");
        return;
    }
    switch (g.mode) {
    case show::STREET:
        if (veh_rt::is_riding() && real() - g.radio_at < 7) {
            static const wchar_t* const en[3] = {L"Radio: Kingsmere 97.1", L"Radio: 104.9", L"Radio: off"};
            static const wchar_t* const kr[3] = {
                L"\ub77c\ub514\uc624: Kingsmere 97.1", L"\ub77c\ub514\uc624: 104.9", L"\ub77c\ub514\uc624: \ub054"};
            const int k = (std::max)(0, (std::min)(2, int(g.x.s.reserve[4])));
            s.note = std::wstring(L"{station}  ") + (s.ko ? kr[k] : en[k]);          // what is on, not a key to press: at the top
            s.note_age = float(real() - g.radio_at) * .7f;
        }
        for (const auto& y : yearplay::hints()) h(y.key.c_str(), y.en, y.ko);
        if (pier::hint.en) h(L"{use}", pier::hint.en, pier::hint.ko);
        if (g.offer == 1)
            h(L"E", g.x.ringing() == g.near_box ? L"Answer it" : L"Step into the box",
                g.x.ringing() == g.near_box ? L"\uc804\ud654 \ubc1b\uc73c\ub7ec \ub4e4\uc5b4\uac00\uae30"
                                            : L"\uacf5\uc911\uc804\ud654\uc5d0 \ub4e4\uc5b4\uac00\uae30");
        if (g.offer == 2) h(L"E", L"Number 31: your room", L"31\ubc88\uc9c0: \uc790\uae30 \ubc29\uc73c\ub85c");
        if (g.offer == 3)
            h(L"E", L"Try the pad on the glass",
                L"\uc720\ub9ac\uc5d0 \ubd99\uc740 \ubc88\ud638\ud310 \ub20c\ub7ec \ubcf4\uae30");
        break;
    case show::IN_BOX:
        if (g.book_tipped) {
            h(L"E", L"Reach behind it", L"\ub4a4\ub85c \uc190 \ub123\uae30");
            h(L"Esc", L"Let it fall back", L"\ub3c4\ub85c \uc138\uc6b0\uae30");
            break;
        }
        if (g.pay.call.listening()) h(L"Space", L"Say something", L"\ub9d0\ud558\uae30");
        else if (!g.pay.call.up())
            h(L"H", g.x.ringing() == g.box ? L"Answer" : L"Lift the receiver",
                g.x.ringing() == g.box ? L"\ubc1b\uae30" : L"\uc218\ud654\uae30 \ub4e4\uae30");
        else {
            h(L"0-9", L"Press the keys", L"\ubc88\ud638 \ub204\ub974\uae30");
            h(L"C", L"Coin", L"\ub3d9\uc804");
            h(L"K", g.pay.card_in() >= 0 ? L"Card back" : L"Card",
                g.pay.card_in() >= 0 ? L"\uce74\ub4dc \ube7c\uae30" : L"\uce74\ub4dc");
            h(L"H", L"Hang up", L"\ub04a\uae30");
        }
        h(L"B", L"Directory", L"\uc804\ud654\ubc88\ud638\ubd80"); h(L"Esc", L"Step out", L"\ub098\uac00\uae30");
        break;
    case show::AT_BOOK:
        h(L"\u2190 \u2192", L"Turn the page", L"\ucc45\uc7a5 \ub118\uae30\uae30");
        h(L"Esc", L"Put it back", L"\uaf42\uc544 \ub450\uae30");
        break;
    case show::IN_ROOM:
        if (g.focus == ON_TV) {
            h(L"0-9", L"Page or channel", L"\ucabd \ubc88\ud638, \ucc44\ub110");
            h(L"T", L"Text", L"\ubb38\uc790\ubc29\uc1a1");
            if (g.set[0]->film >= 0) h(L"0", g.set[0]->video() ? L"Video, from the start" : L"Video", g.set[0]->video() ? L"\ube44\ub514\uc624 \ucc98\uc74c\ubd80\ud130" : L"\ube44\ub514\uc624");
            h(L"H", L"Hold", L"\uba48\ucda4");
            h(L"R", L"Reveal", L"\ub4dc\ub7ec\ub0b4\uae30");
        } else if (g.focus == ON_PHONE) {
            if (g.house.listening()) h(L"Space", L"Say something", L"\ub9d0\ud558\uae30");
            h(L"H", g.house.up() ? L"Hang up" : L"Lift the receiver",
                g.house.up() ? L"\ub04a\uae30" : L"\uc218\ud654\uae30 \ub4e4\uae30");
            h(L"A", L"Messages", L"\uba54\uc2dc\uc9c0 \ub4e3\uae30");
        } else if (g.focus == ON_DECK) {
            h(L"1-6", L"Rec Play Rew FF Stop Pause",
                L"\ub179\uc74c \uc7ac\uc0dd \ub418\uac10\uae30 \ube68\ub9ac \uc815\uc9c0 \uba48\ucda4");
            h(L"L", L"Lid", L"\ub69c\uaed1");
            if (g.carry) h(L"N", L"Turn it over", L"\ub4a4\uc9d1\uae30");
            if (g.on == TUNE || g.on == VOLUME) h(L"\u2190 \u2192", L"Turn", L"\ub3cc\ub9ac\uae30");
        } else if (g.focus == ON_CAL) {
            h(L"E", L"Tear off today", L"\uc624\ub298 \uc7a5 \ub72f\uae30");
            const int d = year::today();
            const bool week = d >= almanac::day_of(8, 30) && d <= almanac::day_of(9, 6);
            h(L"N", week && d >= almanac::day_of(8, 31) ? L"On to the 7th, past this week" : L"On to the next ringed day",
                week && d >= almanac::day_of(8, 31) ? L"\uc774\ubc88 \uc8fc\ub97c \uac74\ub108\ub6f0\uace0 7\uc77c\ub85c" : L"\ud45c\uc2dc\ud574 \ub454 \ub2e4\uc74c \ub0a0\ub85c");
        } else if (g.focus == ON_CLOCK) {
            wchar_t t[40];
            swprintf_s(t, s.ko ? L"%d\uc2dc %02d\ubd84\uae4c\uc9c0 \uc790\uae30" : L"Sleep until %d:%02d", int(g.alarm), int(g.alarm * 60 + .5f) % 60);
            h(L"E", t, t);
            h(L"\u2190 \u2192", L"Set it", L"\uc2dc\uac01 \ub9de\ucd94\uae30");
        } else h(L"E", L"Go to it", L"\uac00\uae4c\uc774 \uac00\uae30");
        h(L"Esc", g.focus == WIDE ? L"Go out" : L"Sit back",
            g.focus == WIDE ? L"\ub098\uac00\uae30" : L"\ubb3c\ub7ec\ub098\uae30");
        break;
    case show::AT_SHOP:
        h(L"0-9", L"Page or channel", L"\ucabd \ubc88\ud638, \ucc44\ub110");
        h(L"T", L"Text", L"\ubb38\uc790\ubc29\uc1a1");
        h(L"H", L"Hold", L"\uba48\ucda4");
        h(L"Esc", L"Step back", L"\ubb3c\ub7ec\uc11c\uae30");
        break;
    }
}
void show_it(uint8_t* l) {
    Game& g = *G;
    static double copied = -1;
    Show s;
    s.serial = ++g.serial;
    s.ko = ko();
    s.where = g.mode;
    const double t = real();
    const double x = at<int32_t>(l, tr1::ITEM_POS_X), z = at<int32_t>(l, tr1::ITEM_POS_Z);
    const float lamps = year::light(daylight::clock_ticks().load(std::memory_order_relaxed)).lamps;
    // The nearest boxes; her own first.
    std::vector<std::pair<double, int>> order;
    for (int i = 0; i < int(g.place.box.size()); ++i) {
        const auto& b = g.place.box[size_t(i)];
        const double d = std::hypot(b.x + kX0 - x, b.z + kZ0 - z);
        if (!fallen(i) && (d < 62000 || i == g.box))
            order.push_back({i == g.box && g.mode != show::STREET ? -1. : d, i});
    }
    std::sort(order.begin(), order.end());
    for (const auto& q : order) {
        if (s.boxes >= 6) break;
        auto& b = s.box[s.boxes];
        b.at = g.place.box[size_t(q.second)];
        b.index = q.second;
        b.light = lamps > .25f;
        b.ringing = g.x.ringing() == q.second;
        if (q.second == g.box) b.door = g.door;
        if (q.second == g.box && (g.mode == show::IN_BOX || g.mode == show::AT_BOOK)) s.use = s.boxes;
        ++s.boxes;
    }
    const auto close_to = [&](const show::Place& p, double d) { return std::hypot(p.x + kX0 - x, p.z + kZ0 - z) < d; };
    s.shop = g.place.shop; s.shop_there = g.place.shop_there && close_to(g.place.shop, 90000);
    s.room = g.place.room; s.door = g.place.door; s.room_there = g.place.room_there && close_to(g.place.room, 60000);
    std::vector<std::pair<double, int>> plates;
    for (int i = 0; i < int(g.place.plate.size()); ++i) {
        const auto& p = g.place.plate[size_t(i)];
        const double d = std::hypot(p.at.x + kX0 - x, p.at.z + kZ0 - z);
        if (d < 46000) plates.push_back({d, i});
    }
    std::sort(plates.begin(), plates.end());
    for (const auto& q : plates) {
        if (s.plates >= 10) break;
        auto& d = s.plate[s.plates++];
        const auto& p = g.place.plate[size_t(q.second)];
        d.at = p.at;
        d.at.y = city::height(float(p.at.x + kX0), float(p.at.z + kZ0));
        d.street = p.street;
    }
    // ---- the telephone
    s.lifted = g.pay.call.up(); strcpy_s(s.figures, g.pay.display()); s.flash = g.pay.flashing();
    for (int i = 0; i < 4; ++i) {
        const int w = wallet(i);
        s.cards[i] = w >= 0 ? g.x.s.wallet[w].picture : 0;
        s.units[i] = w >= 0 ? g.x.s.wallet[w].units : 0;
    }
    s.card_in = g.pay.card_in() >= 0 ? g.x.s.wallet[g.pay.card_in()].picture : 0;
    purse(s.coins);
    s.tray = g.pay.tray() ? (std::min)(5, 1 + g.pay.tray() / 25) : 0;
    s.key = g.key;
    s.button = g.button;
    s.book = g.book_tipped ? 1.f : 0.f;
    s.behind = g.box >= 0 ? g.x.hidden(g.box) : 0;
    s.page = g.page;
    { const double a = (t - g.leaf_at) / .42; s.turning = a < 1 ? float(g.leaf_way * (std::max)(0., a)) : 0; }
    // ---- the lodging
    s.house_lifted = g.house.up();
    s.house_key = g.hkey;
    s.unheard = g.x.unheard();
    s.answer_plays = g.play_note >= 0;
    s.dish = g.x.s.dish_day != g.x.now.day;
    s.pager_there = !g.x.has(Flag::PAGER);
    const auto st = g.deck.state();
    s.deck_keys = (st == tape::Deck::Recording || st == tape::Deck::Ready ? 3 : 0) |
                  (st == tape::Deck::Playing ? 2 : 0) | (st == tape::Deck::Unwinding ? 4 : 0) |
                  (st == tape::Deck::Winding ? 8 : 0) | (g.deck.paused() ? 32 : 0);
    for (int i = 0; i < 6; ++i) if (t - g.deck_key_at[i] < .16) s.deck_keys |= 1 << i;
    s.lid = g.deck.open() ? 1.f : 0.f;
    s.reels = g.deck.mechanics(g.x);
    s.cassette = g.x.s.deck;
    s.cassette_side = g.x.s.deck_side;
    s.recording = st == tape::Deck::Recording || (st == tape::Deck::Ready && std::fmod(t, .8) < .4);
    for (int i = 0; i < 3; ++i) { const int c = lying(i); s.lying[i] = c ? c | side_up(c) << 8 : 0; }
    s.needle = g.needle;
    s.volume = g.volume;
    s.loose = float(g.deck.loose()) + (st == tape::Deck::Chewed ? 1.f : 0.f);
    s.remote_key = g.mode == show::IN_ROOM ? g.rkey : -1;
    s.remote_up = g.mode == show::IN_ROOM && g.focus == ON_TV;
    s.day = year::today();
    s.torn = g.torn; s.torn_age = float(t - g.torn_at);
    s.clock = float(g.x.now.second / 3600); s.alarm = g.alarm;
    // ---- hand, words
    const double inside = t - g.since;
    s.hand.there = g.mode != show::STREET && !g.leaving && inside > (g.mode == show::IN_ROOM ? .35 : 1.05) &&
                   g.look < 0 && !g.pager_up && (!g.steps.empty() || t - g.near_at < .45);
    s.hand.tip = g.tip; s.hand.pose = g.pose; s.hand.press = g.press; s.hand.holds = g.holds;
    {
        const uint8_t* i = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
        const int outfit = i ? *reinterpret_cast<const int32_t*>(i + tr1::IFACE_OUTFIT) : 0;
        s.gloves = outfit != 2 && outfit != 3;
    }
    words(s); hints(s);
    if (g.mode == show::IN_ROOM && g.focus == ON_CAL && s.words.empty() && s.ko) {     // what she has pencilled there
        const year::Marked* list;
        year::marked(&list);
        const int k = year::marked_on(s.day);
        if (k >= 0 && list[k].first == s.day) { s.words = list[k].ko; s.said = 1; s.ink = 0xFFCFD6E8; }
    }
    if (g.mode == show::IN_ROOM && s.words.empty() && g.set[0]->on && !g.tv_said[0].empty()) {       // half past six, and it is about her
        fame::Item n;
        for (unsigned i = 0; i < 16; ++i) {
            if (!fame::news(g.x.now.day % 365, float(g.x.now.second / 3600), fame::OnSet, i, n)) break;
            if (fame::ascii(n.en) != g.tv_said[0]) continue;
            s.words = s.ko ? n.ko : n.en; s.said = 1;
            break;
        }
    }
    if (g.mode == show::IN_ROOM && s.words.empty() && g.set[0]->on && g.set[0]->video() && g.set[0]->mode() == teletext::Set::Picture) {
        s.words = videotape::words(g.set[0]->film, g.set[0]->film_at, s.ko);
        if (!s.words.empty()) s.said = 1;
    }
    if (t - g.note_at < 5) { s.note = g.note; s.note_age = float(t - g.note_at); }
    s.pager_up = g.pager_up;
    if (g.pager_up && g.pager_page >= 0) {
        const auto& p = g.x.s.page[g.pager_page];
        s.pager_line = g.x.page_text(p, false); s.pager_number = p.what ? p.number : 0;
        s.pager_scroll = float((std::max)(0., t - g.pager_at - 1.2) * 150);
        if (s.ko && p.what) { s.words = g.x.page_text(p, true); s.said = 1; s.ink = 0xFFCFE0E8; }
    }
    for (int i = 0; i < exchange::kPages; ++i) s.pager_waiting += g.x.s.page[i].state == 1;
    s.black = g.black;
    s.reads = g.mode != show::STREET && reads();
    if (!g_show.x || g.mode != show::STREET || t - copied > 1.) {
        copied = t;
        s.x = std::make_shared<Exchange>(g.x);
    } else s.x = g_show.x;
    for (int i = 0; i < 2; ++i)
        s.set[i] = (g.mode == show::IN_ROOM) == (i == 0) || !g_show.set[i] ? std::make_shared<teletext::Set>(*g.set[i])
                                                                           : g_show.set[i];
    // ---- the eye
    Eye e;
    if (g.mode != show::STREET && !(g.leaving && inside > (g.mode == show::IN_ROOM ? .30 : .12)) &&
        !(g.mode == show::IN_BOX && !g.leaving && inside < .18)) {
        const show::Place* p = own();
        if (p) {
            e.on = true;
            e.cut = g.mode == show::IN_ROOM;
            e.high = wish(e.e, e.t);
            e.m = show::frame(*p);
            e.base[0] = p->x + kX0;
            e.base[1] = p->y;
            e.base[2] = p->z + kZ0;
        }
    }
    if (const auto y = yearplay::look(); y.on && !e.on) {
        e.on = e.cut = true;
        e.high = y.high;
        e.base[0] = y.eye[0] + kX0; e.base[1] = y.eye[1]; e.base[2] = y.eye[2] + kZ0;
        e.t = {y.to[0] - y.eye[0], y.to[1] - y.eye[1], y.to[2] - y.eye[2]};
    }
    { std::lock_guard<std::mutex> k(g_eye_lock); g_eye = e; }
    std::lock_guard<std::mutex> k(g_lock);
    g_show = std::move(s);
}
void pager() {
    Game& g = *G;
    const int k = g.x.page_arrived();
    if (k >= 0) {
        noise(machsnd::PAGER, g.mode == show::STREET ? .7f : .5f, 5);
        g.pager_page = k;
        if (g.mode == show::STREET)
            note(
                say(L"{pager}  Your pager", L"{pager}  \uc090\uc090\uac00 \uc6b8\ub9b0\ub2e4"));
    }
    if (!g.x.has(Flag::PAGER) || menu_is_open() || map_is_open()) return;
    if (edge('O') || g.press_pager || (g_pad.tapped(keys::PadLB) && !veh_rt::is_riding() && (g.pager_up || page_waits()))) {
        g.press_pager = false;
        noise(machsnd::PAGER_KEY, .6f);
        if (!g.pager_up) {
            g.pager_up = true;
            g.pager_page = exchange::kPages - 1;
            for (int i = 0; i < exchange::kPages; ++i) if (g.x.s.page[i].state == 1) { g.pager_page = i; break; }
        } else {
            int i = g.pager_page - 1;
            while (i >= 0 && (!g.x.s.page[i].what || g.x.s.page[i].state == 3)) --i;
            if (i < 0) g.pager_up = false;
            else g.pager_page = i;
        }
        if (g.pager_up) {
            while (g.pager_page > 0 && g.x.s.page[g.pager_page].state == 3) --g.pager_page;
            if (g.x.s.page[g.pager_page].state == 1) g.x.s.page[g.pager_page].state = 2;
        }
        g.pager_at = real();
    }
    if (g.pager_up && (real() - g.pager_at > 16 || (g.mode == show::STREET && down(VK_ESCAPE)))) g.pager_up = false;
}
void tests() {
    Game& g = *G;
    std::string c;
    { std::lock_guard<std::mutex> k(g_test_lock); if (g_test.empty()) return; c = g_test.front(); g_test.pop_front(); }
    std::istringstream in(c);
    std::string op;
    in >> op;
    Exchange& x = g.x;
    uint8_t* const l = tr1::lara_item();
    const auto stand = [&](const show::Place& p, V3 q) {
        double w[3];
        level_of(p, q, w);
        at<int32_t>(l, tr1::ITEM_POS_X) = int32_t(w[0]);
        at<int32_t>(l, tr1::ITEM_POS_Y) = int32_t(w[1]) - 20;
        at<int32_t>(l, tr1::ITEM_POS_Z) = int32_t(w[2]);
        const V3 f = show::frame(p).turn({0, 0, -1});
        at<int16_t>(l, tr1::ITEM_ROT_Y) = int16_t(std::lround(std::atan2(f.x, f.z) * 32768 / 3.14159265));
        log("machines: stand at %d %d %d", int(w[0]), int(w[1]), int(w[2]));
    };
    if (op == "guest") {                                            // the year's things: go tag|tuesday|museum|scope|man N, act, left, right, back, 1..3, sees
        std::string w, what;
        int n = 0;
        in >> w;
        if (w == "go") {
            in >> what >> n;
            const auto p = yearplay::where(what.c_str(), n);
            if (p.there) stand({p.p[0], p.p[1], p.p[2], p.yaw}, {0, 0, p.away});
        } else if (w == "act") g_guest.action = true;
        else if (w == "back") g_guest.back = true;
        else if (w == "left" || w == "right") g_guest.side = w == "left" ? -1 : 1;
        else if (w == "sees") log("year: %s", yearplay::story().c_str());
        else if (w == "press") { std::string rest; std::getline(in, rest); if (!press::test(rest.c_str() + (rest.empty() ? 0 : 1))) log("press: ?"); }        // press choose N | ask | answer N | print N | level G L | sees
        else if (w == "fame") {                                      // fame truth | sees | BITS [SETTING] | book I II III | news CHAPTER | who CITIZEN
            const double minute = double(town::minutes(daylight::clock_ticks().load(std::memory_order_relaxed)));
            in >> what;
            if (what == "truth") fame::rehearse(~0u, -1);
            else if (what == "book") { std::string a[3]; in >> a[0] >> a[1] >> a[2]; fame::rehearse_book(uint32_t(strtoul(a[0].c_str(), nullptr, 0)), uint32_t(strtoul(a[1].c_str(), nullptr, 0)), uint32_t(strtoul(a[2].c_str(), nullptr, 0))); }
            else if (what == "news") { in >> n; fame::rehearse_news(n, minute); }
            else if (what == "who") { in >> n; const auto k = fame::knows(uint32_t(n), minute); log("fame: citizen %d: name %d face %d chapters %X best %s sort %d", n, k.name, k.face, k.chapters, fame::chapter_name(k.best), k.sort); }
            else if (what != "sees") { n = -1; in >> n; fame::rehearse(uint32_t(strtoul(what.c_str(), nullptr, 0)), n); }
            log("fame: %s", fame::story().c_str());
        }
        else g_guest.choice = atoi(w.c_str());
    } else if (op == "go") {
        std::string w;
        int n = 0;
        in >> w >> n;
        if (w == "box" && n >= 0 && n < int(g.place.box.size())) stand(g.place.box[size_t(n)], {0, 0, 520});
        else if (w == "door") stand(g.place.door, {40, 0, 420});
        else if (w == "shop") stand(g.place.shop, {90, 0, 760});
    } else if (op == "enter") {
        if (g.offer)
            enter(g.offer == 1   ? show::IN_BOX
                  : g.offer == 2 ? show::IN_ROOM
                                 : show::AT_SHOP,
                g.offer == 1 ? g.near_box : -1);
        else log("machines: nothing to enter here");
    } else if (op == "act") {
        int id = -1;
        in >> id;
        act(id);
    } else if (op == "type") {
        std::string k;
        in >> k;
        for (char q : k) type(q);
    } else if (op == "speak") speak();
    else if (op == "escape") escape();
    else if (op == "leave") leave();
    else if (op == "look") { in >> g.u >> g.v; }
    else if (op == "hop") { int a = 0, b = 0; in >> a >> b; hop(a, b); }
    else if (op == "at") in >> x.s.deck_at;
    else if (op == "radio") in >> x.s.reserve[4];
    else if (op == "knock") {
        int b = 0;
        in >> b;
        if (b < 0 || b >= int(g.place.box.size())) return;
        // A car of a tonne and a half comes at it from the front at sixty miles an hour.
        const auto& p = g.place.box[size_t(b)];
        const Mat m = show::frame(p);
        cityphys::Box car;
        const V3 from = m({0, 200, 620}), to = m({0, 200, 330}), v = m.turn({0, 0, -390});
        const double at_[3] = {p.x, p.y, p.z};
        const float f[3] = {from.x, from.y, from.z}, o[3] = {to.x, to.y, to.z}, w[3] = {v.x, v.y, v.z};
        for (int k = 0; k < 3; ++k) {
            car.from[k] = float(at_[k]) + f[k];
            car.to[k] = float(at_[k]) + o[k];
            car.vel[k] = w[k];
        }
        car.turn[1] = std::sin(-p.yaw * .5f); car.turn[3] = std::cos(p.yaw * .5f);
        car.half[0] = 170; car.half[1] = 120; car.half[2] = 300;
        car.mass = 1500; car.who = 3;
        const auto hit = cityphys::push_box(car);
        log("machines: a car against box %d: %d touched, stuck %d", b, hit.count, int(hit.stuck));
    }
    else if (op == "turn") { if (g.carry) g.carry_side ^= 1; }
    else if (op == "tune") { float f = 97.1f; in >> f; g.needle = (f - 88) / 20; }
    else if (op == "volume") in >> g.volume;
    else if (op == "pager") g.press_pager = true;
    else if (op == "page") { int w = 0; in >> w; x.send_page(w, 0); }
    else if (op == "give") { int w = 1, n = 1; in >> w >> n; x.give(exchange::Coin(w), n); }
    else if (op == "flag") { int f = 0, v = 1; in >> f >> v; x.set(Flag(f), v != 0);
    } else if (op == "ring") {
        int b = -1, w = -1;
        in >> b >> w;
        log("machines: ring %d", int(x.ring_out(b < 0 ? g.near_box : b, w)));
    } else if (op == "event") {
        int e = 0, a = 0;
        in >> e >> a;
        x.happened(Event(e), a);
    } else if (op == "fresh") {
        x.s = exchange::fresh();
        tape::stock(x);
    } else if (op == "auto") in >> g.auto_speak;
    else if (op == "road") { int k = -1, w = 0; in >> k >> w; g_road = k < 0 ? -1 : k | w << 4; }
    else if (op == "lang") { std::string w; in >> w; g_ko = w == "ko" ? 1 : w == "en" ? 0 : -1;
    } else if (op == "hour") {
        int h = 0, m = 0, d = -1;
        in >> h >> m >> d;
        const int now = town::minutes(daylight::clock_ticks().load());
        g_shift = (d >= 0 ? (d - 87) * 1440 : now / 1440 * 1440) + h * 60 + m - now;
        clock();
    } else if (op == "state") {
        const Call& q = g.mode == show::IN_ROOM ? g.house : g.pay.call;
        log("machines: mode %d focus %d box %d on %d | day %d %02d:%02d:%02d | call state %d tone %d number %d "
            "listening %d saying \"%ls\" | figures '%s' credit %d purse %d card %d tray %d | flags %x unheard %d "
            "ringing %d | deck %d at %.1f side %d/%d | page %d shown %d waiting %d | picture %.3f x %.3f lens %.3f | "
            "sound peak %.3f rms %.3f | gpu %.2f ms, tick %.3f (most %.2f), draw %.3f (most %.2f)",
            int(g.mode), g.focus, g.box, g.on, x.now.day, x.now.hour(), x.now.minute(), int(x.now.second) % 60,
            int(q.state()), int(q.tone()), q.number(), int(q.listening()),
            q.saying().serial ? q.saying().en.c_str() : L"", g.pay.display(), g.pay.credit(), x.purse(),
            g.pay.card_in(), g.pay.tray(), x.s.flags, x.unheard(), x.ringing(), int(g.deck.state()), x.s.deck_at,
            x.s.deck, x.s.deck_side, g.set[g.mode == show::AT_SHOP]->page(), g.set[g.mode == show::AT_SHOP]->shown(),
            int(g.set[g.mode == show::AT_SHOP]->waiting()), 1 / g_px.load(), 1 / g_py.load(), hooks().lens.load(),
            machsnd::meters().peak, machsnd::meters().rms, show::milliseconds(), g_tick_ms.load(),
            g_tick_top.exchange(0), g_draw_ms.load(), g_draw_top.exchange(0));
    } else if (op == "tapes") {
        for (int i = 0; i < exchange::kSides; ++i)
            if (x.s.side[i].used) {
                log("machines: side %d \"%ls\"", i, tape::label(x, i).c_str());
                for (const auto& w : tape::contents(x, i)) log("machines:    %ls", w.c_str());
            }
    } else if (op == "keep" || op == "recall") {
        std::string d;
        unsigned long long id = 0;
        in >> d >> id;
        const std::wstring dir(d.begin(), d.end());
        if (op == "keep") keep_beside(dir, id); else recall_from(dir, id);
    }
    else if (op == "save") save();
    else if (op == "wav") {
        double n = 10;
        in >> n >> g_reel.file;
        g_reel.s.assign(size_t((std::min)(120., n) * 44100) * 2, 0);
        g_reel.at = 0;
        g_reel.on = true;
    } else log("machines: test? %s", c.c_str());
}
void tick_inner() {
    g_pad.read();
    uint8_t* const l = tr1::lara_item();
    const bool here = l && g_drawn.load() && *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) == 0 &&
                      city::ready() && float(at<int32_t>(l, tr1::ITEM_POS_Z)) > kZ0 - 24 * 1024;
    if (!here) {
        if (G && G->here) {
            // Another level, or this one from its start: her place is no longer ours to give back.
            if (G->mode != show::STREET) {
                G->mode = show::STREET;
                G->leaving = false;
                G->carry = 0;
                input_gate_set(GATE_MACHINE, false);
            }
            save();
            G->here = false;
            std::lock_guard<std::mutex> k(g_lock);
            g_show = Show();
            g_ready = false; hooks().carRadio = false;
        }
        if (yearplay::inside()) input_gate_set(GATE_MACHINE, false);
        yearplay::quit();
        g_busy = false;
        return;
    }
    if (!G) {
        G = std::make_unique<Game>();
        for (auto& s : G->set) s = std::make_shared<teletext::Set>();
        G->set[1]->press('t');
    }
    Game& g = *G;
    load(); settle();
    g.pay.charge=account::spend; // JOY account
    if(g.mode==show::STREET)g.x.change(account::money());
    g.here = true;
    clock();
    roads();
    if (cfg_testing()) { tests(); reel_done(); }
    town_remembers(l);
    // ---- in and out
    const double t = real(), inside = t - g.since;
    if (g.mode == show::STREET) {
        const bool was = yearplay::inside();
        offers(l);
        if (yearplay::inside()) {
            hold_visitor(l);
            input_gate_set(GATE_MACHINE, true);
            if (at<int16_t>(l, tr1::ITEM_HITPOINTS) <= 0) yearplay::quit();
        } else if (was) input_gate_set(GATE_MACHINE, false);
    }
    else {
        if (at<int16_t>(l, tr1::ITEM_HITPOINTS) <= 0 || (g.mode == show::IN_BOX && fallen(g.box))) leave();
        if (g.leaving && inside > (g.mode == show::IN_BOX ? .95 : g.mode == show::AT_SHOP ? .80 : .45)) back_outside();
        else if (!g.leaving && inside > .30 && !menu_is_open()) input();
        if (g.mode != show::STREET) {
            hold_lara(l);
            input_gate_set(GATE_MACHINE, true);      // again: overlay() opens it when this tick stays away
        }
    }
    const bool boxed = g.mode == show::IN_BOX || g.mode == show::AT_BOOK;
    const float want = boxed && (g.leaving ? inside < .85 : inside < .95) ? 1.f : 0.f;
    if (boxed && !g.leaving && g.door > .3f && want == 0 && g.door - .07f <= .3f) noise(machsnd::DOOR_SHUT, .55f);
    g.door += (std::max)(-.07f, (std::min)(.10f, want - g.door));
    g.black_to = g.mode == show::IN_ROOM && g.leaving ? 1.f : 0.f;
    if (g.sleep_at > 0) {                                             // the light goes out, the day turns, the clock rings
        const double a = t - g.sleep_at;
        g.black_to = a < 3.1 ? 1.f : 0.f;
        if (a > .9 && a - kTick <= .9) year::sleep_until(g.alarm);
        if (a > 1.4 && a - kTick <= 1.4) {
            static const wchar_t* const en[] = {L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday", L"Sunday"};
            static const wchar_t* const month[] = {L"January", L"February", L"March", L"April", L"May", L"June", L"July", L"August", L"September", L"October", L"November", L"December"};
            static const wchar_t kr[] = L"\uc6d4\ud654\uc218\ubaa9\uae08\ud1a0\uc77c";
            const auto d = almanac::date(year::today());
            wchar_t w[60];
            if (ko()) swprintf_s(w, L"%d\uc6d4 %d\uc77c %c\uc694\uc77c", d.month, d.day, kr[d.weekday]);
            else swprintf_s(w, L"%s, %d %s", en[d.weekday], d.day, month[d.month - 1]);
            note(w);
        }
        if (a > 3.0) { g.sleep_at = 0; g.focus = WIDE; for (int i = 0; i < 5; ++i) noise(machsnd::KEY, .5f, 3); }
    }
    g.black += (std::max)(-.09f, (std::min)(.12f, g.black_to - g.black));
    // ---- the hand on its way
    if (g.mode != show::STREET) {
        aim();
        const float lean = g.mode == show::IN_ROOM && g.focus == WIDE && !g.steps.empty() ? 1.f : 0.f;
        g.lean += (lean - g.lean) * .16f;
        double left = kTick;
        while (!g.steps.empty() && left > 0) {
            Step& s = g.steps.front();
            g.tip = s.at; g.pose = s.pose; g.press = s.press; g.holds = s.holds;
            if (s.time > left) { s.time -= float(left); left = 0; break; }
            left -= s.time;
            const Step done = s;
            g.steps.pop_front();
            event(done);
        }
        if (g.steps.empty()) { g.press = 0; g.holds = 0; }
        if (g.carry && !g.holds) {
            g.holds = 3 | g.carry << 8 | g.carry_side << 16;
            g.near_at = t;
            if (g.steps.empty()) g.pose = show::PINCH;
        }
        if (g.auto_speak && (g.pay.call.listening() || g.house.listening())) speak();
    }
    // ---- the machines themselves
    g.x.tick(kTick);
    for (const auto& n : g.x.street_noises) {
        if (n.cue == Cue::Bell && g.x.ringing() < 0) g.bell_box = n.arg;
        if (n.cue == Cue::BellStop) g.bell_box = -1;
    }
    g.x.street_noises.clear();
    g.pay.tick(g.x, kTick); cues(g.pay.call.noises, false);
    g.house.tick(g.x, kTick, true); cues(g.house.noises, true);
    recorder(kTick);
    answerphone();
    for (auto& s : g.set) {
        s->quality = 1 - .30 * (std::min)(1.f, g.x.air.rain);
        if (&s == &g.set[0]) {                              // the lodging's: with a cassette of Victory Video there is a recorder under it
            static bool told = false;
            const double was = s->film_at;
            s->cassette(videotape::lent());
            teletext::film_frame = &videotape::frame;
            s->tick(g.x, kTick);
            if (g.mode != show::IN_ROOM) s->film_at = was;  // it waits for her
            if (s->film_at < 1) told = false;
            if (s->video() && !told && s->film_at > was && s->film_at >= videotape::length()) { told = true; videotape::saw(); }
        } else s->tick(g.x, kTick);
        s->clicks.clear();
    }
    pager();
    car_radio();
    press::tick(g.x, float(kTick));
    sounds();
    show_it(l);
    g_busy = g.mode != show::STREET || yearplay::inside();
    if (g.mode != show::STREET) actkey::within(actkey::Machine);
    g_ready = true;
    g_beat = t;
    if (t > g.save_at) { g.save_at = t + 20; if (g.mode == show::STREET) save(); }
}
bool g_dead = false;
int fell(const EXCEPTION_POINTERS* e) {                                // where, for the map file of the linker
    HMODULE m = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<const wchar_t*>(&fell), &m);
    log("machines: %08lX at +0x%llX", e->ExceptionRecord->ExceptionCode, static_cast<unsigned long long>(static_cast<const char*>(e->ExceptionRecord->ExceptionAddress) - reinterpret_cast<const char*>(m)));
    return EXCEPTION_EXECUTE_HANDLER;
}
void tick_guarded() {
    __try {
        shortage::spare(shortage::Tick, tick_inner);
    } __except (fell(GetExceptionInformation())) {
        g_dead = true;
        g_busy = false;
        g_ready = false; hooks().carRadio = false;
        input_gate_set(GATE_MACHINE, false);
        log("machines: access violation; the machines stand still for this run");
    }
}
}

static void cost(std::atomic<float>& about, std::atomic<float>& top, double from) {
    const float ms = float((seconds() - from) * 1000);
    about = about.load() * .97f + ms * .03f;
    if (ms > top.load()) top = ms;
}
void tick() {
    if (g_dead) return;
    const double from = seconds();
    tick_guarded();
    cost(g_tick_ms, g_tick_top, from);
}
bool busy() { return g_busy.load(); }
int station() { return G ? car_station() + 1 : 0; }
namespace {
int story_word(const char* word) {
    for (size_t i = 0; i < sizeof exchange::kStory / sizeof *exchange::kStory; ++i) if (!strcmp(word, exchange::kStory[i])) return int(i);
    return -1;
}
}
void phone(const char* word, bool on) {
    const int i = story_word(word);
    if (G && i >= 0) G->x.set(exchange::Flag(int(exchange::Flag::Q_LAMPS) + i), on);
}
bool told(const char* word) {
    const int i = story_word(word);
    return G && i >= 0 && G->x.has(exchange::Flag(int(exchange::Flag::Q_LAMPS) + i));
}
int purse() { return account::money(); }
bool pay(int pence) {
    if(!account::spend(pence))return false;
    if(G && G->loaded)G->x.change(account::money(),pence);
    return true;
}
bool holds_clock() {
    if (!g_busy.load() || !G) { if (G) { G->held = 0; G->held_ticks = 0; } return false; }
    // Twenty of our ticks are one of the town's: seconds are seconds while she waits for a page or a voice.
    if (++G->held_ticks >= 20) { G->held_ticks = 0; G->held = 0; return false; }
    G->held = G->held_ticks * (60. / 90 / 20);
    return true;
}
void keep_beside(const std::wstring& folder, unsigned long long save) {
    if (G && G->loaded) write(beside(folder, save), G->x.s, false);
}
void recall_from(const std::wstring& folder, unsigned long long save) {
    const std::wstring path = beside(folder, save);
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return;       // a save from before the city
    if (G && G->loaded) { read(path); tape::stock(G->x); } else g_later = path;
}

static bool camera(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    static bool was = false;
    static double e[3], t[3], from[3], look[3], last = 0, in = 0, out = 0, high = 0;      // y down
    const double now = seconds(), dt = (std::min)(.1, (std::max)(0., now - last));
    const auto soft = [](double q) { q = (std::max)(0., (std::min)(1., q)); return q * q * (3 - 2 * q); };
    last = now;
    Eye q;
    { std::lock_guard<std::mutex> k(g_eye_lock); q = g_eye; }
    const double own_ = *reinterpret_cast<const float*>(g_base + tr1::RVA_FOV_TAN),
                 tan_ = own_ > .2 && own_ < 2.5 ? own_ : .629;
    int* const at_[6] = {x, y, z, tx, ty, tz};
    const bool on = q.on && g_busy.load();
    if (!on) {
        if (!was) return false;
        out -= dt / .75;                                              // back to where the game has it
        if (out <= 0) { was = false; hooks().lens = 1.f; hooks().close = 0.f; return false; }
        const double k = soft(out), up = 240 * std::sin(3.14159265 * k);
        for (int i = 0; i < 3; ++i) {
            *at_[i] = int(std::lround(*at_[i] + (e[i] - *at_[i]) * k - (i == 1 ? up : 0)));
            *at_[3 + i] = int(std::lround(*at_[3 + i] + (t[i] - *at_[3 + i]) * k));
        }
        hooks().lens = float(1 + (tan_ / high - 1) * k);
        hooks().close = float(k);
        return true;
    }
    const V3 a = q.m(q.e), b = q.m(q.t);
    const double we[3] = {q.base[0] + a.x, kY0 - (q.base[1] + a.y), q.base[2] + a.z},
                 wt[3] = {q.base[0] + b.x, kY0 - (q.base[1] + b.y), q.base[2] + b.z};
    if (!was || std::hypot(we[0] - e[0], we[2] - e[2]) > 6000) {
        was = true;
        in = q.cut ? 1 : 0;
        high = q.high;
        for (int i = 0; i < 3; ++i) { e[i] = we[i]; t[i] = wt[i]; from[i] = *at_[i]; look[i] = *at_[3 + i]; }
    }
    out = 1;
    in = (std::min)(1., in + dt / .95);
    const double k = 1 - std::exp(-dt * 6.5), s = soft(in), up = q.cut ? 0 : 240 * std::sin(3.14159265 * s),
                 turned = soft(in * 1.3);
    for (int i = 0; i < 3; ++i) {
        e[i] += (we[i] - e[i]) * k; t[i] += (wt[i] - t[i]) * k;
        if (std::fabs(we[i] - e[i]) < .6) e[i] = we[i];
    }
    high += (q.high - high) * k;
    double p[3], d[3];
    for (int i = 0; i < 3; ++i) {
        p[i] = from[i] + (e[i] - from[i]) * s - (i == 1 ? up : 0);
        d[i] = look[i] + (t[i] - look[i]) * turned - p[i];
    }
    // The target goes further out along the line, so the turn stays smooth on whole units.
    const double l = 6000 / (std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) + 1);
    for (int i = 0; i < 3; ++i) { *at_[i] = int(std::lround(p[i])); *at_[3 + i] = int(std::lround(p[i] + d[i] * l)); }
    hooks().lens = float(1 + (tan_ / high - 1) * s);
    hooks().close = float(s);
    return true;
}

// ==================================================================================================== render thread
static void (__stdcall* g_bind)(unsigned, unsigned) = nullptr;
static void (__stdcall* g_ask)(unsigned, int*) = nullptr;
static bool camera(int* x, int* y, int* z, int* tx, int* ty, int* tz);
static void sound(short* stereo, int frames);
static void test(const char* cmd);
bool open(city::Loader gl, std::string& why) {
    g_bind = reinterpret_cast<decltype(g_bind)>(gl("glBindFramebuffer"));
    g_ask = reinterpret_cast<decltype(g_ask)>(gl("glGetIntegerv"));
    const double from = seconds();
    if (!show::open(gl, module_dir(), why)) return false;
    g_hidden.clear();
    hooks().camera = &camera; hooks().sound = &sound; hooks().test = &test;
    g_drawn = true;
    log("machines: models, hands and shaders in %.0f ms", (seconds() - from) * 1000);
    return true;
}
void close() { g_drawn = false; show::close(); g_hidden.clear(); }
void draw(const city::View& v) {
    if (!show::ready() || !g_ready.load()) return;
    g_px = std::fabs(v.proj[0]); g_py = std::fabs(v.proj[5]);
    static Show s;
    { std::lock_guard<std::mutex> k(g_lock); s = g_show; }
    // The city's own boxes stand back where ours are drawn.
    static std::vector<unsigned> rows, want;
    static std::vector<show::Place> at_;
    if (rows.empty()) { const auto f = places::find(); rows = f.row; at_ = f.box; }
    // One that was knocked down is the city's again: city_game.cpp moves it.
    static const cityphys::Snapshot none{};
    const cityphys::Snapshot& loose = cityphys::ready() ? cityphys::moved() : none;
    uint64_t down_ = 0;
    for (int i = 0; i < loose.count; ++i)
        for (size_t k = 0; k < rows.size() && k < 64; ++k)
            if (loose.item[i].thing == rows[k]) down_ |= 1ull << k;
    g_fallen = down_;
    for (int i = 0; i < s.boxes;) {
        if (s.box[i].index < 64 && (down_ >> s.box[i].index & 1)) {
            for (int k = i; k + 1 < s.boxes; ++k) s.box[k] = s.box[k + 1];
            --s.boxes;
            s.use = s.use == i ? -1 : s.use > i ? s.use - 1 : s.use;
        } else ++i;
    }
    want.clear();
    for (int i = 0; i < s.boxes; ++i)
        if (s.box[i].index < int(rows.size())) want.push_back(rows[size_t(s.box[i].index)]);
    for (unsigned r : want)
        if (std::find(g_hidden.begin(), g_hidden.end(), r) == g_hidden.end()) {
            city::hide(r, true);
            g_hidden.push_back(r);
        }
    for (size_t i = 0; i < g_hidden.size();) {
        if (std::find(want.begin(), want.end(), g_hidden[i]) != want.end()) {
            ++i;
            continue;
        }
        const auto k = std::find(rows.begin(), rows.end(), g_hidden[i]) - rows.begin();
        if (!(k < 64 && (down_ >> k & 1))) city::hide(g_hidden[i], false);
        g_hidden[i] = g_hidden.back();
        g_hidden.pop_back();
    }
    const double from = seconds();
    show::draw(v, s, seconds());
    cost(g_draw_ms, g_draw_top, from);
}
void overlay(HDC dc) {
    const double still = seconds() - g_beat.load();
    if (still > 1.5 && g_busy.load())
        input_gate_set(GATE_MACHINE, false);    // her tick no longer comes: the title, a film
    if (!show::ready() || !g_ready.load() || still > .6 || menu_is_open() || map_is_open()) return;
    RECT rc = {};
    const HWND w = WindowFromDC(dc);
    if (!w || !GetClientRect(w, &rc) || rc.right <= 0 || rc.bottom <= 0) return;
    static Show s;
    { std::lock_guard<std::mutex> k(g_lock); s = g_show; }
    int was = 0;
    g_ask(0x8CA6, &was);
    if (was) g_bind(0x8CA9, 0);
    show::overlay(s, seconds(), rc.right, rc.bottom);
    if (g_busy.load()) hud::away();
    if (s.reads) hud::reading(0);
    hud::say(hud::Machine, {s.who, s.words, s.said, s.ink & 0xFFFFFFu});     // drawn with everybody's (quest_ui.cpp)
    hud::keys_for(hud::Machine, s.hint);
    hud::note(s.note_age < 5 ? s.note : std::wstring(), s.note_age);
    if (was) g_bind(0x8CA9, unsigned(was));
}
static void sound(short* stereo, int frames) {
    static bool quiet = true;
    if (g_ready.load() && seconds() - g_beat.load() < .5) { machsnd::render(stereo, frames); quiet = false; }
    else if (!quiet) { machsnd::reset(); quiet = true; }
    if (g_reel.on.load()) {
        const size_t at_ = g_reel.at.load(), n = (std::min)(size_t(frames) * 2, g_reel.s.size() - at_);
        memcpy(g_reel.s.data() + at_, stereo, n * 2);
        g_reel.at = at_ + n;
        if (at_ + n >= g_reel.s.size()) g_reel.on = false;
    }
}
static void test(const char* cmd) {
    std::lock_guard<std::mutex> k(g_test_lock);
    if (g_test.size() < 200) g_test.push_back(cmd);
}
} }
