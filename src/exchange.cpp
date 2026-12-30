// See exchange.h.
#include "exchange.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwctype>

#include "almanac.h"
#include "city_address.h"
#include "voice_lines.h"

namespace trmod { namespace exchange {
namespace {
struct TalkRow {
    int owner;
    int16_t d0, d1;
    uint8_t h0, h1, week;
    Flag need, no, set;
    bool once;
    int16_t first, n;
};    // n + 256: a machine speaks
struct TurnRow { char who; const wchar_t *en, *ko; };
#include "exchange_words.inl"
constexpr int kTalks = int(sizeof kTalk / sizeof *kTalk), kPersons = int(sizeof kPerson / sizeof *kPerson);
static_assert(kPersons <= 32 && kTalks <= 128, "the bits in Saved");
constexpr double kPaid = 20;                              // seconds for ten pence, or two units
constexpr int RING_DEREK = -1, RING_LIGHT = -2, RING_BUS = -3, RING_BACK = -4, NOTE_FIRST = -5, NOTE_LAST = -8,
              RING_LAMPS = -9, RING_WRONG = -10;                                    // in the order of exchange_words.txt

// Services: numbers that are not a person's.
enum : int {
    SPEAKING_CLOCK = 123,
    OPERATOR = 100,
    FAULTS = 151,
    ENQUIRIES = 192,
    EMERGENCY = 999,
    LAST_CALLER = 1471,
    TRUNK = 1,
    NOBODY = 2,
    FERRY = 960101,
    WEATHER = 960104,
    PICTURES = 960433,
    BUREAU = 960900
};
const Voice kClock{168, 1.f, .90f, 1}, kRecorded{190, .97f, .94f, 1}, kMoira{204, .96f, 1.04f, 1},
    kHallett{98, 1.12f, .88f, 1.05f}, kHarbour{110, 1.08f, .94f, 1}, kFaults{116, 1.05f, .92f, .95f},
    kLara{212, .95f, 1.f, .8f}, kPasser{140, 1.02f, 1.05f, .9f};

uint32_t mix(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16); }
int weekday(int day) { return almanac::date(day).weekday; }

std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }
const wchar_t* const kOnes[20] = {L"oh", L"one", L"two", L"three", L"four", L"five", L"six", L"seven", L"eight",
    L"nine", L"ten", L"eleven", L"twelve", L"thirteen", L"fourteen", L"fifteen", L"sixteen", L"seventeen", L"eighteen",
    L"nineteen"};
std::wstring words(int n) {
    static const wchar_t* const tens[] = {L"", L"", L"twenty", L"thirty", L"forty", L"fifty"};
    if (n < 20) return kOnes[n];
    return n % 10 ? std::wstring(tens[n / 10]) + L"-" + kOnes[n % 10] : tens[n / 10];
}
std::wstring digits(int n) {                              // "nine six oh, one one four"
    std::wstring o;
    const std::string s = std::to_string(n);
    for (size_t i = 0; i < s.size(); ++i) o += (i ? (i == 3 ? L", " : L" ") : L"") + std::wstring(kOnes[s[i] - '0']);
    return o;
}
std::wstring clock_words(int h, int m) {
    if (m == 0) return h % 12 == 0 ? (h ? L"twelve noon" : L"midnight") : std::wstring(kOnes[h % 12]) + L" o'clock";
    return std::wstring(h % 12 ? kOnes[h % 12] : L"twelve") + L" " +
           (m < 10 ? std::wstring(L"oh ") + kOnes[m] : words(m));
}
std::wstring f(const wchar_t* fmt, ...) {
    wchar_t t[400];
    va_list a;
    va_start(a, fmt);
    const int n = _vsnwprintf_s(t, _TRUNCATE, fmt, a);
    va_end(a);
    return n < 0 ? std::wstring(t) : std::wstring(t, size_t(n));
}
void swap_in(std::wstring& t, const wchar_t* key, const std::wstring& with) {
    for (size_t at = t.find(key); at != std::wstring::npos; at = t.find(key, at + with.size()))
        t.replace(at, wcslen(key), with);
}
struct Thing { const wchar_t *en, *ko; };
const Thing kLost[] = {{L"one left shoe", L"\uc67c\ucabd \uc2e0\ubc1c \ud55c \uc9dd"},
    {L"a glass eye, brown", L"\uac08\uc0c9 \uc758\uc548 \ud55c \uac1c"},
    {L"a trombone, no slide", L"\uc2ac\ub77c\uc774\ub4dc \uc5c6\ub294 \ud2b8\ub86c\ubcf8"},
    {L"half a wedding cake", L"\uacb0\ud63c\uc2dd \ucf00\uc774\ud06c \ubc18\ucabd"},
    {L"a tin of keys, none of them ours", L"\uc5f4\uc1e0 \ud55c \ud1b5, \uc6b0\ub9ac \uac83\uc740 \uc5c6\uc74c"},
    {L"a parrot's cage, still swinging", L"\uc544\uc9c1 \ud754\ub4e4\ub9ac\ub294 \uc575\ubb34\uc0c8 \uc0c8\uc7a5"},
    {L"a map of somewhere else", L"\ub2e4\ub978 \ub3c4\uc2dc \uc9c0\ub3c4"},
    {L"a false beard, damp", L"\uc816\uc740 \uac00\uc9dc \uc218\uc5fc"},
    {L"a pager that won't stop", L"\uba48\ucd94\uc9c0 \uc54a\ub294 \uc090\uc090"},
    {L"a school egg, very hungry", L"\ubab9\uc2dc \ubc30\uace0\ud508 \uc7a5\ub09c\uac10 \uc54c"},
    {L"one roller skate, with an apology",
        L"\ub864\ub7ec\uc2a4\ucf00\uc774\ud2b8 \ud55c \uc9dd\uacfc \uc0ac\uacfc \ud3b8\uc9c0"},
    {L"a set of teeth, smiling", L"\uc6c3\uace0 \uc788\ub294 \ud2c0\ub2c8"},
    {L"a cello, in a pram", L"\uc720\ubaa8\ucc28\uc5d0 \uc2e4\ub9b0 \uccbc\ub85c"},
    {L"a stuffed pike, signed", L"\uc11c\uba85\ub41c \uac15\uaf2c\uce58\uace0\uae30 \ubc15\uc81c"},
    {L"a bag of new fifty pences, refused",
        L"\uae30\uacc4\uac00 \ubc49\uc5b4 \ub0b8 \uc0c8 50\ud39c\uc2a4 \ud55c \ubd09\uc9c0"},
    {L"a compass that points at the door", L"\ubb38\ub9cc \uac00\ub9ac\ud0a4\ub294 \ub098\uce68\ubc18"}};
constexpr int kLostThings = int(sizeof kLost / sizeof *kLost);

const Thing kPageText[] = {{L"", L""},
    {L"WELCOME TO KINGSMERE PAGING. THIS IS A TEST. KEEP DRY.",
        L"\ud0b9\uc2a4\ubbf8\uc5b4 \ud638\ucd9c\uad6d\uc785\ub2c8\ub2e4. \uc2dc\ud5d8 \ud638\ucd9c\uc785\ub2c8\ub2e4. "
        L"\ubb3c\uc5d0 \ub123\uc9c0 \ub9c8\uc2ed\uc2dc\uc624."},
    {L"RING 960377. LET IT SPEAK FIRST.",
        L"960377\ub85c \uc804\ud654\ud558\uc138\uc694. \uba3c\uc800 \ub9d0\ud558\uac8c \ub450\uc138\uc694."},
    {L"YOUR MACHINE IS BLINKING. PELL.", L"\uc751\ub2f5\uae30\uac00 \uae5c\ube61\uc5ec\uc694. \ud3a0."},
    {L"WE PLAY IT TONIGHT AT NINE. OPEN A WINDOW. U.",
        L"\uc624\ub298 \ubc24 \uc544\ud649 \uc2dc\uc5d0 \ud2c9\ub2c8\ub2e4. \ucc3d\ubb38\uc744 \uc5f4\uc5b4 "
        L"\ub450\uc138\uc694. U."},
    {L"PAGE 777. IT IS NOT IN THE INDEX. U.",
        L"\ubb38\uc790\ubc29\uc1a1 777\ucabd. \ucc28\ub840\uc5d0\ub294 \uc5c6\uc2b5\ub2c8\ub2e4. U."},
    {L"LAST SAILING CANCELLED. SORRY. HARBOUR OFFICE.",
        L"\ub9c8\uc9c0\ub9c9 \ubc30 \uacb0\ud56d. \uc8c4\uc1a1\ud569\ub2c8\ub2e4. \ud56d\ub9cc \uc0ac\ubb34\uc18c."},
    {L"SOMEBODY IN A TELEPHONE BOX IS THINKING OF YOU.",
        L"\uacf5\uc911\uc804\ud654 \uc548\uc758 \ub204\uad70\uac00\uac00 \ub2f9\uc2e0\uc744 "
        L"\uc0dd\uac01\ud569\ub2c8\ub2e4."}};
constexpr int kPageTexts = int(sizeof kPageText / sizeof *kPageText);

int complete(const std::string& all, int& number) {       // 1 a whole number, 0 not yet, -1 no such thing
    std::string d = all;
    for (const char* p : {"141", "1470"}) if (d.compare(0, strlen(p), p) == 0) d.erase(0, strlen(p));
    if (d.empty()) return 0;
    if (d[0] == '*' || d[0] == '#') return -1;
    if (d[0] == '1' || d.compare(0, 3, "999") == 0) {
        if (d.size() < 3) return 0;
        const std::string t = d.substr(0, 3);
        if (t == "147") { if (d.size() < 4) return 0; number = LAST_CALLER; return d == "1471" ? 1 : -1; }
        number = atoi(t.c_str());
        return t == "123" || t == "100" || t == "151" || t == "192" || t == "999" ? 1 : -1;
    }
    if (d[0] == '0') {
        if (d.size() < 11) return 0;
        number = d.compare(0, 5, "01632") == 0 ? atoi(d.c_str() + 5) : int(TRUNK);
        return 1;
    }
    if (d == "112" ) { number = EMERGENCY; return 1; }
    if (d.size() < 6) return 0;
    number = atoi(d.c_str());
    return 1;
}
}

// ---------------------------------------------------------------------------------------------------- tones
Beep sounding(Tone t, double s) {
    const auto in = [&](std::initializer_list<double> list) {        // which piece of a repeating pattern
        double sum = 0;
        for (double d : list) sum += d;
        double q = std::fmod(s, sum);
        int i = 0;
        for (double d : list) { if (q < d) return i; q -= d; ++i; }
        return 0;
    };
    switch (t) {
    case Tone::Dial: return {350, 440, 1};
    case Tone::Ringing: return {400, 450, in({.4, .2, .4, 2.}) % 2 ? 0.f : 1.f};
    case Tone::Engaged: return {400, 0, in({.375, .375}) ? 0.f : 1.f};
    case Tone::Congestion: {
        const int i = in({.4, .35, .225, .525});
        return {400, 0, i == 0 ? .5f : i == 2 ? 1.f : 0.f};
    }
    case Tone::Unobtainable: return {400, 0, 1};
    case Tone::Information:
        return s < .33 ? Beep{950, 0, 1} : s < .66 ? Beep{1400, 0, 1} : s < .99 ? Beep{1800, 0, 1} : Beep{};
    case Tone::Pay: return {400, 0, in({.125, .125}) ? 0.f : 1.f};
    case Tone::Howl: { const float q = float(std::fmod(s * 1.8, 1.)); return {800.f + 2400.f * q, 0, 1.3f}; }
    default: return {};
    }
}
Beep key_tone(char key) {
    static const char rows[] = "123456789*0#";
    static const float low[4] = {697, 770, 852, 941}, high[3] = {1209, 1336, 1477};
    const char* p = key ? strchr(rows, key) : nullptr;
    if (!p) return {};
    const int i = int(p - rows);
    return {low[i / 3], high[i % 3], 1};
}

// ---------------------------------------------------------------------------------------------------- people
int people() { return kPersons; }
const PersonRow& person(int i) { return kPerson[i]; }
int find(int number) {
    for (int i = 0; i < kPersons; ++i) if (kPerson[i].number == number) return i;
    return -1;
}
bool at_home(const PersonRow& p, const Now& t) {
    const int half = int(t.second / 1800), bit = 1 << weekday(t.day);
    for (const Hours& h : p.hours) if ((h.week & bit) && half >= h.from && half < h.to) return true;
    return false;
}
bool engaged(const PersonRow& p, const Now& t) {
    float busy = p.busy;
    if (p.number == 960158 && t.hour() == 23) busy = .6f;            // the pubs are out
    return at_home(p, t) &&
           float(mix(uint32_t(p.number) * 31u + uint32_t(t.stamp() / 4) * 2654435u) & 0xFFFF) < busy * 65536.f;
}
double speech_seconds(const std::wstring& text, float pace) {
    double s = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        const wchar_t c = text[i];
        if (c == L'.' || c == L'?' || c == L'!') s += i + 1 < text.size() && text[i + 1] == c ? .17 : .36;
        else if (c == L',' || c == L';' || c == L':') s += .20;
        else if (c == L' ') s += .035;
        else if (c >= L'0' && c <= L'9') s += .26;
        else s += .058;
    }
    return s / (pace > .1f ? pace : 1.f) + .12;
}

double seconds_of(const Voice& v, const std::wstring& text) {
    const double s = voice::length(v.hz, v.size, text);
    return s > 0 ? s : speech_seconds(text, v.pace);
}

// ---------------------------------------------------------------------------------------------------- the store
static uint32_t check(const Saved& s) {
    uint32_t h = 2166136261u;
    const auto* p = reinterpret_cast<const uint8_t*>(&s);
    for (size_t i = 0; i < offsetof(Saved, checksum); ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}
void seal(Saved& s) { s.magic = kMagic; s.bytes = sizeof(Saved); s.version = kVersion; s.checksum = check(s); }
bool sound(const Saved& s) {
    if (s.magic != kMagic || s.bytes != sizeof(Saved) || s.version != kVersion || s.checksum != check(s)) return false;
    for (int n : s.purse) if (n < 0 || n > 9999) return false;
    for (const Side& d : s.side) if (d.used > kCuts) return false;
    return s.deck < kSides / 2 + 1 && s.deck_side < 2 && s.deck_at >= 0 && s.air >= 0;
}
Saved fresh() {
    Saved s;
    memset(static_cast<void*>(&s), 0, sizeof s);                     // padding too: it is in the checksum
    s.purse[C2] = 1; s.purse[C10] = 3; s.purse[C20] = 2; s.purse[C50] = 1;
    s.wallet[0] = {1, 20};
    s.page_serial = 11;
    s.callback_box = s.dish_day = s.played_day = -1;
    for (Side& d : s.side) d.blank = 1;
    return s;
}

// ---------------------------------------------------------------------------------------------------- a call
void Call::put(char kind, const std::wstring& en, const std::wstring& ko, double wait, int arg) {
    todo_.push_back({kind, en, ko, kind == 'L' ? kLara : voice_, wait, arg});
}
void Call::lift(Exchange& x, int line) {
    const bool rang = x.ringing_ == line;
    *this = Call();
    line_ = line;
    noises.push_back({Cue::Lift, 0});
    if (rang) { answer(x, line); return; }
    set(Open, Tone::Dial);
}
void Call::answer(Exchange& x, int line) {
    line_ = line;
    incoming_ = true;
    if (x.ringing_ >= 0) x.street_noises.push_back({Cue::BellStop, x.ringing_});
    x.ringing_ = -1;
    noises.push_back({Cue::Relay, 0});
    set(Talking);
    voice_ = x.ring_talk_ == RING_LIGHT ? kRecorded
             : x.ring_talk_ == RING_BUS ? Voice{255, .84f, 1.05f, 1}
             : x.ring_talk_ == RING_LAMPS || x.ring_talk_ == RING_WRONG ? kPerson[(std::max)(0, find(x.ring_talk_ == RING_LAMPS ? 960456 : 960188))].voice
                                        : Voice{128, 1.04f, 1.02f, 1};
    if (x.ring_talk_ == RING_BACK && x.s.callback_from) {
        const int p = find(x.s.callback_from);
        if (p >= 0) voice_ = kPerson[p].voice;
        x.s.callback_from = 0;
        x.s.callback_box = -1;
    }
    const int row = x.pick(x.ring_talk_, false);
    if (row >= 0) talk(x, row); else put('X');
    put('X');
}
void Call::hang(Exchange&) {
    if (state_ == OnHook) return;
    std::vector<Noise> keep = std::move(noises);
    const unsigned serial = serial_;
    *this = Call();
    serial_ = serial;
    noises = std::move(keep);
    noises.push_back({Cue::Hang, 0});
}
void Call::cut(Exchange&) {
    if (state_ != Talking) return;
    todo_.clear(); at_ = 0; listen_ = 0;
    say_.serial = 0;
    put('X');
}
void Call::speak() { if (listen_ > 0) spoke_ = true; }
void Call::key(Exchange& x, char c) {
    noises.push_back({Cue::Key, c});
    if (state_ == Open || state_ == Dialling) {
        if (state_ == Open) set(Dialling);
        age_ = 0;
        dialled_ += c;
        int n = 0;
        const int r = complete(dialled_, n);
        if (!r) return;
        number_ = r > 0 ? n : int(NOBODY);
        set(Routing);
        wait_ = 1.;
        return;
    }
    if (state_ == Talking) { extra_ += c; (void)x; }
}
void Call::route(Exchange& x) {
    person_ = find(number_);
    machine_ = false;
    const bool box = number_ >= kBoxNumber && number_ < kBoxNumber + int(x.boxes.size());
    const bool service = number_ == FERRY || number_ == WEATHER || number_ == PICTURES || number_ == BUREAU;
    charged_ = line_ != kOwnLine &&
               (person_ >= 0 || box || service || number_ == kOwnNumber || number_ == SPEAKING_CLOCK);
    if (box && number_ - kBoxNumber == line_) { set(Tones, Tone::Engaged); return; }       // one cannot ring oneself
    if (number_ == kOwnNumber && line_ == kOwnLine) { set(Tones, Tone::Engaged); return; }
    if (person_ >= 0 && engaged(kPerson[person_], x.now)) { set(Tones, Tone::Engaged); return; }
    const uint32_t h = mix(uint32_t(number_) + uint32_t(x.now.stamp()) * 7u);
    if (number_ == TRUNK || number_ == NOBODY ||
        (person_ < 0 && !box && !service && number_ > 2000 && number_ != kOwnNumber)) {
        if (number_ != TRUNK) number_ = NOBODY;
        set(Tones, Tone::Information);
        return;
    }
    if (person_ < 0 && !box) {
        answer_after_ = number_ == kOwnNumber                                        ? (x.unheard() ? 2 : 4)
                        : number_ < 2000 && number_ != OPERATOR && number_ != FAULTS ? 1
                                                                                     : 2;
    } else if (box) answer_after_ = x.now.hour() >= 8 && x.now.hour() < 23 && h % 10 < 4 ? 5 + int(h % 5) : 1000;
    else if (at_home(kPerson[person_], x.now)) answer_after_ = 2 + int(h % 4);
    else if (kPerson[person_].machine) { answer_after_ = 4; machine_ = true; }
    else answer_after_ = 1000;
    set(Ringing, Tone::Ringing);
    if (box) x.street_noises.push_back({Cue::Bell, number_ - kBoxNumber});
}
void Call::connect(Exchange& x) {
    noises.push_back({Cue::Relay, 0});
    const bool box = number_ >= kBoxNumber && number_ < kBoxNumber + int(x.boxes.size());
    if (box) x.street_noises.push_back({Cue::BellStop, number_ - kBoxNumber});
    set(Talking);
    todo_.clear(); at_ = 0;
    extra_.clear();
    stage_ = 0;
    if (!x.has(Flag::CALLED)) { x.set(Flag::CALLED); x.happened(Event::FirstCall, line_); }
    if (box) {
        voice_ = kPasser;
        const int b = number_ - kBoxNumber;
        static const Thing hello[] = {
            {L"Hello? This is a telephone box, love.",
                L"\uc5ec\ubcf4\uc138\uc694? \uc5ec\uae30 \uacf5\uc911\uc804\ud654\uc608\uc694."},
            {L"Yes? I was only sheltering.",
                L"\ub124? \uc804 \ube44\ub9cc \ud53c\ud558\uace0 \uc788\uc5c8\ub294\ub370\uc694."},
            {L"Hello! I don't live here.", L"\uc5ec\ubcf4\uc138\uc694! \uc800 \uc5ec\uae30 \uc548 \uc0b4\uc544\uc694."},
            {L"Is that you, Pauline?", L"\ud3f4\ub9b0\uc774\ub2c8?"}};
        static const Thing after[] = {
            {L"There's nobody here but me, and I'm going.",
                L"\uc800 \ub9d0\uace0 \uc544\ubb34\ub3c4 \uc5c6\uace0, \uc800\ub3c4 \uac08 \uac70\uc608\uc694."},
            {L"Do you want me to write something on the wall?",
                L"\ubcbd\uc5d0 \ubb50\ub77c\uace0 \uc368 \ub4dc\ub9b4\uae4c\uc694?"},
            {L"It smells of chips in here. I thought you'd want to know.",
                L"\uc5ec\uae30 \uac10\uc790\ud280\uae40 \ub0c4\uc0c8\ub098\uc694. \uad81\uae08\ud558\uc2e4 \uac83 "
                L"\uac19\uc544\uc11c."},
            {L"I'll tell Pauline you rang.",
                L"\ud3f4\ub9b0\ud55c\ud14c \uc804\ud654 \uc654\uc5c8\ub2e4\uace0 \ud560\uac8c\uc694."}};
        const uint32_t h = mix(uint32_t(b) * 97u + uint32_t(x.now.stamp() / 3));
        say(hello[h % 4].en, hello[h % 4].ko);
        put('?', L"", L"", 6, 0);
        put('L', L"Which street are you in?", L"\uac70\uae30\uac00 \ubb34\uc2a8 \uac70\ub9ac\uc8e0?");
        const std::wstring s = widen(x.box_street(b));
        put('K', s + L". It says so on the wall. " + after[h / 4 % 4].en,
            s + L"\uc694. \ubcbd\uc5d0 \uc4f0\uc5ec \uc788\uc5b4\uc694. " + after[h / 4 % 4].ko);
        put('X');
        put('S', L"There's nobody on it. Typical.", L"\uc544\ubb34\ub3c4 \uc5c6\ub124. \ub298 \uc774\ub798.");
        put('X');
        return;
    }
    if (person_ >= 0) {
        const PersonRow& p = kPerson[person_];
        voice_ = p.voice;
        const uint32_t shift = uint32_t(person_ % 16) * 2;
        const int row = x.pick(person_, machine_);
        if (row >= 0) talk(x, row);
        if (machine_) {
            put('B');
            put('?', L"", L"", 9, 0);
            const std::wstring b = line_ == kOwnLine ? L"nine six oh, one one three" : digits(kBoxNumber + line_),
                               s = widen(x.box_street(line_));
            if (line_ == kOwnLine)
                put('L', L"It's Lara Croft. I'm at Mrs Pell's, on nine six oh, one one three.",
                    L"\ub77c\ub77c \ud06c\ub85c\ud504\ud2b8\uc608\uc694. \ud3a0 \ubd80\uc778 \ub301, "
                    L"960113\ubc88\uc774\uc5d0\uc694.");
            else
                put('L', L"It's Lara Croft. I'm in the box on " + s + L". It's " + b + L".",
                    L"\ub77c\ub77c \ud06c\ub85c\ud504\ud2b8\uc608\uc694. " + s +
                        L" \uacf5\uc911\uc804\ud654\uc608\uc694. " + std::to_wstring(kBoxNumber + line_) +
                        L"\ubc88\uc774\uc694.");
            put('!', L"", L"", 0, 1000);                             // they will ring back
            put('X');
            put('S', L"", L"");
            put('X');
        } else put('X');
        uint32_t& w = x.s.called[person_ / 16];
        if (!machine_) w = (w & ~(3u << shift)) | ((((w >> shift) + 1) & 3u) << shift);
        return;
    }
    service(x);
}
void Call::talk(Exchange& x, int row) {
    const TalkRow& t = kTalk[row];
    std::vector<const TurnRow*> silent;
    machine_ = (t.n & 256) != 0;
    const int n = t.n & 255;
    bool asked = false;
    for (int i = 0; i < n; ++i) {
        const TurnRow& w = kTurn[t.first + i];
        if (w.who == 'S') { silent.push_back(&w); continue; }
        if (w.who == 'L') { put('?', L"", L"", asked ? 9 : 7, 0); asked = true; }
        const int box = line_ == kOwnLine ? -1 : line_;
        put(w.who, x.fill(w.en, false, box), x.fill(w.ko, true, box));
    }
    put('!', L"", L"", 0, row);
    if (silent.empty()) return;
    put('X');
    for (const TurnRow* w : silent) put('S', x.fill(w->en, false, line_), x.fill(w->ko, true, line_));
    if (t.need >= Flag::Q_LAMPS) put('!', L"", L"", 0, row);             // a story's call says all of it to a listener too: she has been told
}
// The numbers that are not people. Called whenever everything has been said.
void Call::service(Exchange& x) {
    todo_.clear(); at_ = 0;
    const int s = stage_++;
    const auto wait_digits = [&](size_t n) { return extra_.size() >= n; };
    switch (number_) {
    case SPEAKING_CLOCK: {
        voice_ = kClock;
        machine_ = true;
        // The third drop falls on the ten seconds that leave time to say so.
        const int now = int(x.now.second);
        const int at = (int(now + 9.5) / 10 + 1) * 10, h = at / 3600 % 24, m = at / 60 % 60, sec = at % 60;
        const std::wstring tail = sec ? L", and " + words(sec) + L" seconds." : L", precisely.";
        put('K', L"By the Minster, at the third drop, it will be " + clock_words(h, m) + tail,
            f(L"\ub300\uc131\ub2f9 \uc2dc\uacc4\ub85c, \uc138 \ubc88\uc9f8 \ubb3c\ubc29\uc6b8\uc774 \ub5a8\uc5b4\uc9c8 "
              L"\ub54c %s %d\uc2dc %d\ubd84 %d\ucd08\uc785\ub2c8\ub2e4.",
                h < 12 ? L"\uc624\uc804" : L"\uc624\ud6c4", h % 12 ? h % 12 : 12, m, sec));
        for (int i = 2; i >= 0; --i) put('P', L"", L"", 0, at - i);
        return;
    }
    case OPERATOR:
        voice_ = kMoira;
        if (s == 0) {
            say(L"Operator. What number do you want, caller?",
                L"\uad50\ud658\uc785\ub2c8\ub2e4. \uc5b4\ub290 \ubc88\ud638\ub85c \uc5f0\uacb0\ud574 "
                L"\ub4dc\ub9b4\uae4c\uc694?");
            extra_.clear();
            return;
        }
        if (!wait_digits(6)) {
            stage_ = 1;
            if (age_ > 26) {
                say(L"I have other people in boxes, caller.",
                    L"\ub2e4\ub978 \uacf5\uc911\uc804\ud654 \uc190\ub2d8\ub3c4 \uacc4\uc154\uc11c\uc694.");
                put('X');
                return;
            }
            put('.', L"", L"", .4);
            return;
        }
        {
            const int n = atoi(extra_.substr(extra_.size() - 6).c_str()), p = find(n);
            say(L"And who shall I say is calling?", L"\ub204\uad6c\uc2dc\ub77c\uace0 \ud560\uae4c\uc694?");
            put('?', L"", L"", 8, 0);
            put('L', L"Lara Croft. I've no change.",
                L"\ub77c\ub77c \ud06c\ub85c\ud504\ud2b8\uc694. \uc794\ub3c8\uc774 \uc5c6\uc5b4\uc694.");
            say(L"Nobody has. Trying to connect you.",
                L"\ub2e4\ub4e4 \uadf8\ub798\uc694. \uc5f0\uacb0 \uc911\uc785\ub2c8\ub2e4.");
            put('.', L"", L"", 2.6);
            if (p < 0) {
                say(L"There is no such number, caller. I did look.",
                    L"\uc5c6\ub294 \ubc88\ud638\uc785\ub2c8\ub2e4. \ucc3e\uc544\ub294 \ubd24\uc5b4\uc694.");
                put('X');
            } else if (engaged(kPerson[p], x.now)) {
                say(L"They're engaged, caller. I can hear them. It's about a sofa.",
                    L"\ud1b5\ud654 \uc911\uc785\ub2c8\ub2e4. \ub2e4 \ub4e4\ub824\uc694. \uc18c\ud30c "
                    L"\uc598\uae30\ub124\uc694.");
                put('X');
            } else if (!at_home(kPerson[p], x.now)) {
                say(L"No reply, caller. It's a nice bell, though.",
                    L"\uc548 \ubc1b\uc2b5\ub2c8\ub2e4. \ubca8 \uc18c\ub9ac\ub294 \uc88b\ub124\uc694.");
                put('X');
            } else {
                const std::wstring who = kPerson[p].name;
                const bool yes = kPerson[p].kind == Kind::Home || n == 960199 || n == 960131 || n == 960193;
                put('K', L"I have a Miss Croft in a telephone box, and she'd like you to pay for it.",
                    L"\uacf5\uc911\uc804\ud654\uc758 \ud06c\ub85c\ud504\ud2b8 \uc591\uc778\ub370, \uc694\uae08\uc744 "
                    L"\ub0b4 \uc8fc\uc168\uc73c\uba74 \ud55c\ub2f5\ub2c8\ub2e4.");
                put('.', L"", L"", 1.2);
                if (yes) {
                    say(L"They'll pay. Go ahead, caller.",
                        L"\ub0b4 \uc8fc\uc2e0\ub2f5\ub2c8\ub2e4. \ub9d0\uc500\ud558\uc138\uc694.");
                    put('!', L"", L"", 0, 2000 + p);
                } else {
                    say(L"They'd rather not. They asked me how much it was, first.",
                        L"\uc2eb\uc73c\uc2dc\ub2f5\ub2c8\ub2e4. \uc5bc\ub9c8\uc778\uc9c0\ub294 \uba3c\uc800 "
                        L"\ubb3c\uc5b4\ubcf4\uc168\uc5b4\uc694.");
                    put('X');
                }
            }
            put('S', L"A shy one. Goodnight, caller.",
                L"\uc218\uc90d\uc73c\uc2dc\uad70\uc694. \uc548\ub155\ud788 \uacc4\uc138\uc694.");
            put('X');
        }
        return;
    case FAULTS: {
        voice_ = kFaults;
        static const Thing what[] = {{L"The receiver has been eaten. We think a dog.",
                                         L"\uc218\ud654\uae30\uac00 \uba39\ud614\uc2b5\ub2c8\ub2e4. \uac1c\ub85c "
                                         L"\ucd94\uc815\ud569\ub2c8\ub2e4."},
            {L"The light is on, but only for moths.",
                L"\uc804\ub4f1\uc740 \ub4e4\uc5b4\uc624\ub294\ub370, \ub098\ubc29 \uc804\uc6a9\uc785\ub2c8\ub2e4."},
            {L"It rings, but only at weddings.",
                L"\ubca8\uc740 \uc6b8\ub9ac\ub294\ub370, \uacb0\ud63c\uc2dd \ub54c\ub9cc \uc6b8\ub9bd\ub2c8\ub2e4."},
            {L"Somebody has moved in.", L"\ub204\uac00 \uc0b4\uae30 \uc2dc\uc791\ud588\uc2b5\ub2c8\ub2e4."},
            {L"There is a fault. We can't find it. It has been very quiet.",
                L"\uace0\uc7a5\uc774 \uc788\uc2b5\ub2c8\ub2e4. \ubabb \ucc3e\uaca0\uc2b5\ub2c8\ub2e4. \uc544\uc8fc "
                L"\uc870\uc6a9\ud55c \ub188\uc785\ub2c8\ub2e4."}};
        const int n = int(x.boxes.size());
        const int a = n ? int(x.random(5) % uint32_t(n)) : 0;
        const Thing& w = what[x.random(9) % 5];
        say(L"Kingsmere Telephones, faults. Which one is it?",
            L"\ud0b9\uc2a4\ubbf8\uc5b4 \uc804\ud654\uad6d \uace0\uc7a5 \uc2e0\uace0\uc785\ub2c8\ub2e4. \uc5b4\ub5a4 "
            L"\uace0\uc7a5\uc774\uc8e0?");
        put('?', L"", L"", 7, 0);
        put('L', L"Which ones do you have?", L"\uc5b4\ub5a4 \uac8c \uc788\ub294\ub370\uc694?");
        put('K', L"The box on " + widen(x.box_street(a)) + L". " + w.en + L" Otherwise it's a good day.",
            widen(x.box_street(a)) + L" \uacf5\uc911\uc804\ud654\uc694. " + w.ko +
                L" \uadf8\uac83\ub9cc \ube7c\uba74 \uc88b\uc740 \ub0a0\uc785\ub2c8\ub2e4.");
        put('X');
        put('S', L"Silence. That's fault eleven. I'll put it down.",
            L"\ubb34\uc74c. 11\ubc88 \uace0\uc7a5\uc774\uad70\uc694. \uc801\uc5b4 \ub450\uaca0\uc2b5\ub2c8\ub2e4.");
        put('X');
        return;
    }
    case ENQUIRIES:
        voice_ = kMoira;
        say(L"Directory enquiries. Is there a directory in the box, caller?",
            L"\ubc88\ud638 \uc548\ub0b4\uc785\ub2c8\ub2e4. \uacf5\uc911\uc804\ud654 \uc548\uc5d0 "
            L"\uc804\ud654\ubc88\ud638\ubd80\uac00 \uc788\ub098\uc694?");
        put('?', L"", L"", 7, 0);
        put('L', L"There is.", L"\uc788\ub124\uc694.");
        say(L"Then you have the same one as me. Mine's got tea on it.",
            L"\uadf8\ub7fc \uc800\ub791 \uac19\uc740 \ucc45\uc774\ub124\uc694. \uc81c \uac74 \ucc3b\ubb3c\uc774 "
            L"\ubb3b\uc5c8\uc5b4\uc694.");
        put('X');
        put('S', L"I'll look up nobody for you. ... Page forty.",
            L"'\uc544\ubb34\ub3c4'\ub97c \ucc3e\uc544 \ub4dc\ub9ac\uc8e0. ... 40\ucabd\uc774\uc694.");
        put('X');
        return;
    case EMERGENCY:
        voice_ = kMoira;
        say(L"Emergency. Which service do you require?",
            L"\uae34\uae09 \uc804\ud654\uc785\ub2c8\ub2e4. \uc5b4\ub514\ub85c \uc5f0\uacb0\ud560\uae4c\uc694?");
        put('?', L"", L"", 5, 0);
        put('L', L"None. I'm sorry, my mistake.",
            L"\uc544\ub2c8\uc5d0\uc694. \uc8c4\uc1a1\ud569\ub2c8\ub2e4, \uc798\ubabb \ub20c\ub800\uc5b4\uc694.");
        say(L"Then please put the receiver down. There's a lady behind you with a chimney on fire.",
            L"\uadf8\ub7fc \ub04a\uc5b4 \uc8fc\uc138\uc694. \ub4a4\uc5d0 \uad74\ub69d\uc5d0 \ubd88\uc774 \ub09c "
            L"\ubd84\uc774 \uae30\ub2e4\ub9bd\ub2c8\ub2e4.");
        put('X');
        put('S', L"If you cannot speak, we shall send a man to look at you. ... Oh, it's a finger on the button.",
            L"\ub9d0\uc500\uc744 \ubabb \ud558\uc2dc\uba74 \uc0ac\ub78c\uc744 \ubcf4\ub0b4\uaca0\uc2b5\ub2c8\ub2e4. "
            L"... \uc544, \uc190\uac00\ub77d\uc774 \uc798\ubabb \ub20c\ub800\uad70\uc694.");
        put('X');
        return;
    case LAST_CALLER: {
        voice_ = kRecorded;
        machine_ = true;
        const int n = x.s.last_number[line_], t = x.s.last_when[line_];
        if (s == 0) {
            if (!n) {
                say(L"You have not been called. We did check.",
                    L"\uac78\ub824 \uc628 \uc804\ud654\uac00 \uc5c6\uc2b5\ub2c8\ub2e4. \ud655\uc778\uc740 "
                    L"\ud588\uc2b5\ub2c8\ub2e4.");
                put('X');
                return;
            }
            const bool today = t / 1440 == x.now.day;
            const int h = t / 60 % 24, m = t % 60;
            put('K',
                L"Telephone number " + digits(n) + L" called " + (today ? L"today" : L"on another day") + L", at " +
                    (h ? words(h) : std::wstring(L"oh")) + L" " + (m ? words(m) : std::wstring(L"hundred")) +
                    L" hours. To return the call, press three.",
                f(L"%d\ubc88\uc774 %s %d\uc2dc %02d\ubd84\uc5d0 \uc804\ud654\ud588\uc2b5\ub2c8\ub2e4. \ub2e4\uc2dc "
                  L"\uac78\ub824\uba74 3\ubc88\uc744 \ub204\ub974\uc138\uc694.",
                    n, today ? L"\uc624\ub298" : L"\ub2e4\ub978 \ub0a0", h, m));
            return;
        }
        if (extra_.find('3') != std::string::npos) {
            dialled_ = std::to_string(n);
            number_ = n;
            machine_ = false;
            extra_.clear();
            set(Routing);
            wait_ = 1;
            return;
        }
        if (s > 60) { put('X'); return; }
        put('.', L"", L"", .25);
        return;
    }
    case FERRY: {
        voice_ = kHarbour;
        machine_ = true;
        if (s >= 2) { put('X'); return; }
        const auto list = x.sailings();
        const int now = int(x.now.second / 60);
        const Exchange::Sailing* next = nullptr;
        int off = 0;
        for (const auto& q : list) { if (!next && !q.cancelled && q.at >= now) next = &q; off += q.cancelled; }
        if (s == 0)
            say(L"This is the Harbour Office. Sailings of the Lady Constance, from Old Bridge steps, today.",
                L"\ud56d\ub9cc \uc0ac\ubb34\uc18c\uc785\ub2c8\ub2e4. \uc61b \ub2e4\ub9ac "
                L"\uacc4\ub2e8\uc5d0\uc11c \ub5a0\ub098\ub294 \ub808\uc774\ub514 \ucf58\uc2a4\ud134\uc2a4\ud638 "
                L"\uc624\ub298 \uc6b4\ud56d \uc548\ub0b4\uc785\ub2c8\ub2e4.");
        if (off)
            say(L"It is blowing. Some boats have thought better of it.",
                L"\ubc14\ub78c\uc774 \ubd91\ub2c8\ub2e4. \uba87 \ud3b8\uc740 \ub9c8\uc74c\uc744 "
                L"\uace0\uccd0\uba39\uc5c8\uc2b5\ub2c8\ub2e4.");
        if (next)
            put('K',
                L"The next is the " + clock_words(next->at / 60, next->at % 60) + L" for " + widen(next->to) +
                    L". It leaves on the minute. It arrives when it arrives.",
                f(L"\ub2e4\uc74c \ubc30\ub294 %d\uc2dc %02d\ubd84, %ls\ud589\uc785\ub2c8\ub2e4. \ucd9c\ubc1c\uc740 "
                  L"\uc815\uc2dc, \ub3c4\ucc29\uc740 \ub3c4\ucc29\ud560 \ub54c\uc785\ub2c8\ub2e4.",
                    next->at / 60, next->at % 60, widen(next->to).c_str()));
        else
            say(L"There are no more today. There is a bench.",
                L"\uc624\ub298\uc740 \ub354 \uc5c6\uc2b5\ub2c8\ub2e4. \ubca4\uce58\ub294 \uc788\uc2b5\ub2c8\ub2e4.");
        say(L"All sailings are on page four hundred and seven.",
            L"\uc804\uccb4 \uc2dc\uac04\ud45c\ub294 \ubb38\uc790\ubc29\uc1a1 407\ucabd\uc5d0 "
            L"\uc788\uc2b5\ub2c8\ub2e4.");
        return;
    }
    case WEATHER: {
        voice_ = kHallett;
        machine_ = true;
        if (s >= 1) { put('X'); return; }
        say(L"Kingsmere weather, by Commander Hallett, who has looked out of the window.",
            L"\ud0b9\uc2a4\ubbf8\uc5b4 \ub0a0\uc528, \ucc3d\ubc16\uc744 \ub0b4\ub2e4\ubcf8 \ud57c\ub9bf "
            L"\uc911\ub839\uc785\ub2c8\ub2e4.");
        put('K', x.weather(false), x.weather(true));
        const int e = (x.sunset() + 7) / 15 * 15, q = e % 60 / 15, near_ = e / 60 + (q == 3);   // he looked out of the window: to the quarter
        static const wchar_t* const part[4] = {L"", L"a quarter past ", L"half past ", L"a quarter to "};
        put('K', std::wstring(L"The sun goes in at about ") + part[q] + kOnes[near_ % 12 ? near_ % 12 : 12] + (q ? L". " : L" o'clock. ") + x.fill(L"{moon}", false, -1),
            (e % 60 ? f(L"\ud574\ub294 %d\uc2dc %d\ubd84\ucbe4 \uc9d1\ub2c8\ub2e4. ", e / 60, e % 60) : f(L"\ud574\ub294 %d\uc2dc\ucbe4 \uc9d1\ub2c8\ub2e4. ", e / 60)) +
                x.fill(L"{moon}", true, -1));
        if (x.has(Flag::RAIN))
            say(L"I have brought the chair in.",
                L"\uc758\uc790\ub294 \uc548\uc73c\ub85c \ub4e4\uc5ec\ub1a8\uc2b5\ub2c8\ub2e4.");
        else
            say(L"I shall be in the chair.",
                L"\uc800\ub294 \uc758\uc790\uc5d0 \ub098\uac00 \uc788\uaca0\uc2b5\ub2c8\ub2e4.");
        return;
    }
    case PICTURES: {
        voice_ = kRecorded;
        machine_ = true;
        if (s >= 1) { put('X'); return; }
        static const Thing film[12] = {{L"The Man Who Mended Fog", L"\uc548\uac1c\ub97c \uace0\uce5c \ub0a8\uc790"},
            {L"A Wedding at the Wrong Hotel", L"\uc5c9\ub6b1\ud55c \ud638\ud154\uc758 \uacb0\ud63c\uc2dd"},
            {L"Low Tide Two", L"\uc370\ubb3c 2"},
            {L"The Lighthouse Keeper's Other Wife", L"\ub4f1\ub300\uc9c0\uae30\uc758 \ub2e4\ub978 \uc544\ub0b4"},
            {L"Dinner With the Landslides", L"\uc0b0\uc0ac\ud0dc \uc528\ub124 \uc800\ub141 \uc2dd\uc0ac"},
            {L"Rain: The Motion Picture", L"\ube44, \uadf9\uc7a5\ud310"},
            {L"Volcano in a Teacup", L"\ucc3b\uc794 \uc18d\uc758 \ud654\uc0b0"},
            {L"The Last Deckchair", L"\ub9c8\uc9c0\ub9c9 \uc811\uc774\uc758\uc790"},
            {L"Somebody Else's Brass Band", L"\ub0a8\uc758 \ube0c\ub77c\uc2a4 \ubc34\ub4dc"},
            {L"The Quiet Accountant", L"\uc870\uc6a9\ud55c \ud68c\uacc4\uc0ac"},
            {L"Fireworks Are Not Toys", L"\ubd88\uaf43\ub180\uc774\ub294 \uc7a5\ub09c\uac10\uc774 \uc544\ub2c8\ub2e4"},
            {L"Santa's Solicitor", L"\uc0b0\ud0c0\uc758 \ubcc0\ud638\uc0ac"}};
        const Thing& a = film[almanac::date(x.now.day).month - 1];
        put('K', std::wstring(L"The Regent, Victoria Street. This week, ") + a.en + L", at two, five and eight.",
            std::wstring(L"\ube45\ud1a0\ub9ac\uc544 \uc2a4\ud2b8\ub9ac\ud2b8 \ub9ac\uc820\ud2b8 "
                         L"\uadf9\uc7a5\uc785\ub2c8\ub2e4. \uc774\ubc88 \uc8fc \uc0c1\uc601\uc791\uc740 ") +
                a.ko + L", \ub450 \uc2dc, \ub2e4\uc12f \uc2dc, \uc5ec\ub35f \uc2dc\uc785\ub2c8\ub2e4.");
        say(L"It is a hundred and four minutes long. The seats are from nineteen thirty-six. Bring something to sit "
            L"on.",
            L"\uc0c1\uc601 \uc2dc\uac04\uc740 104\ubd84\uc785\ub2c8\ub2e4. \uc88c\uc11d\uc740 "
            L"1936\ub144\uc0b0\uc785\ub2c8\ub2e4. \uae54\uace0 \uc549\uc744 \uac83\uc744 "
            L"\uac00\uc838\uc624\uc138\uc694.");
        return;
    }
    case BUREAU: {
        voice_ = {198, .97f, 1.02f, 1};
        if (s == 0) {
            say(L"Paging Bureau. If it's your own pager, press one, and I'll read you what you missed.",
                L"\ud638\ucd9c\uad6d\uc785\ub2c8\ub2e4. \ubcf8\uc778 \uc090\uc090\uba74 1\ubc88\uc744 "
                L"\ub204\ub974\uc138\uc694. \ub193\uce58\uc2e0 \uac78 \uc77d\uc5b4 \ub4dc\ub9b4\uac8c\uc694.");
            say(L"If it's to send somebody a message, press two, and keep it clean.",
                L"\ub0a8\uc5d0\uac8c \ubcf4\ub0b4\uc2e4 \uac70\uba74 2\ubc88\uc774\uc694. \uc810\uc796\uc740 "
                L"\ub9d0\ub85c\uc694.");
            extra_.clear();
            return;
        }
        if (extra_.find('1') != std::string::npos && s < 200) {
            stage_ = 200;
            int n = 0;
            for (int k = kPages - 1; k >= 0 && n < 3; --k) {
                const Page& p = x.s.page[k];
                if (!p.what || !p.state) continue;
                ++n;
                put('K',
                    L"Number " + words(p.number % 60) +
                        (p.state == 3 ? L". You didn't get that one, it's marked. " : L". ") + x.page_text(p, false),
                    f(L"%d\ubc88. ", p.number) +
                        (p.state == 3 ? L"\uc774\uac74 \ubabb \ubc1b\uc73c\uc168\ub124\uc694, \ud45c\uc2dc\uac00 "
                                        L"\uc788\uc5b4\uc694. "
                                      : L"") +
                        x.page_text(p, true));
                x.s.page[k].state = 2;
            }
            if (!n)
                say(L"Nothing. Not one. I'm sure they're busy.",
                    L"\uc5c6\uc5b4\uc694. \ud55c \ud1b5\ub3c4\uc694. \ub2e4\ub4e4 \ubc14\uc05c \uac70\uaca0\uc8e0.");
            say(L"That's the lot. If there's a gap in the numbers, that was us, or it was water.",
                L"\uc774\uac8c \uc804\ubd80\uc608\uc694. \ubc88\ud638\uac00 \uac74\ub108\ub6f0\uc5c8\uc73c\uba74, "
                L"\uc6b0\ub9ac \ud0d3\uc774\uac70\ub098 \ubb3c \ud0d3\uc774\uc5d0\uc694.");
            put('X');
            return;
        }
        if (extra_.find('2') != std::string::npos && s < 200) {
            stage_ = 200;
            say(L"Which pager, and what shall I say?",
                L"\uc5b4\ub290 \uc090\uc090\uc5d0, \ubb50\ub77c\uace0 \ud560\uae4c\uc694?");
            put('?', L"", L"", 8, 0);
            put('L', L"Mine. Say that somebody in a telephone box is thinking of me.",
                L"\uc81c \uac70\uc694. \uacf5\uc911\uc804\ud654 \uc548\uc758 \ub204\uad70\uac00\uac00 "
                L"\uc0dd\uac01\ud558\uace0 \uc788\ub2e4\uace0\uc694.");
            say(L"... I'll send it now. Lots of people do, you know.",
                L"... \uc9c0\uae08 \ubcf4\ub0bc\uac8c\uc694. \uadf8\ub7ec\uc2dc\ub294 \ubd84 \ub9ce\uc544\uc694.");
            put('!', L"", L"", 0, 3007);
            put('X');
            put('S', L"I can't send that. It's under the minimum.",
                L"\uadf8\uac74 \ubabb \ubcf4\ub0b4\uc694. \ucd5c\uc18c \uae00\uc790 \uc218 "
                L"\ubbf8\ub2ec\uc774\uc5d0\uc694.");
            put('X');
            return;
        }
        if (s > 48 && s < 200) {
            say(L"I'll take that as neither.", L"\ub458 \ub2e4 \uc544\ub2cc \uac78\ub85c \ud560\uac8c\uc694.");
            put('X');
            return;
        }
        if (s >= 200) { put('X'); return; }
        put('.', L"", L"", .25);
        return;
    }
    case kOwnNumber: {
        machine_ = true;
        if (s == 0) {
            voice_ = kPerson[find(960114)].voice;
            say(L"This is Miss Croft's machine. Miss Croft is out. I can hear that she's out.",
                L"\ud06c\ub85c\ud504\ud2b8 \uc591\uc758 \uc751\ub2f5\uae30\uc785\ub2c8\ub2e4. \ud06c\ub85c\ud504\ud2b8 "
                L"\uc591\uc740 \uc678\ucd9c \uc911\uc774\uc5d0\uc694. \uc18c\ub9ac\ub9cc \ub4e4\uc5b4\ub3c4 "
                L"\uc54c\uc544\uc694.");
            put('B');
            return;
        }
        voice_ = kRecorded;
        if (extra_.find('7') != std::string::npos && s < 200) {      // the remote code is on the machine's lid
            stage_ = 200;
            int n = 0;
            for (Note& q : x.s.note) {
                std::wstring en, ko;
                bool any = false;
                for (size_t i = 0; x.note_line(q, i, en, ko, voice_); ++i) { put('K', en, ko); any = true; }
                if (!any) continue;
                put('B');
                q.heard = 1;
                ++n;
            }
            if (!n)
                say(L"There are no messages. The tape is very clean.",
                    L"\uba54\uc2dc\uc9c0\uac00 \uc5c6\uc2b5\ub2c8\ub2e4. \ud14c\uc774\ud504\uac00 \uc544\uc8fc "
                    L"\uae68\ub057\ud569\ub2c8\ub2e4.");
            put('B');
            put('X');
            return;
        }
        if (s > 34 || s >= 200) { put('X'); return; }
        put('.', L"", L"", .25);
        return;
    }
    default: put('X');
    }
}
void Call::next(Exchange& x) {
    while (state_ == Talking) {
        if (at_ >= todo_.size()) {
            if (person_ >= 0 || incoming_ || (number_ >= kBoxNumber && number_ < kBoxNumber + kBoxes)) {
                todo_.clear();
                at_ = 0;
                put('X');
            } else service(x);
            if (todo_.empty()) return;
        }
        Step& s = todo_[at_];
        switch (s.kind) {
        case 'K': case 'L': case 'S':
            ++at_;
            if (s.en.empty()) continue;
            say_.serial = ++serial_;
            say_.en = s.en; say_.ko = s.ko; say_.voice = s.voice;
            say_.lara = s.kind == 'L';
            say_.machine = machine_ && s.kind != 'L';
            say_.age = 0;
            say_.length = seconds_of(s.voice, s.en);
            wait_ = say_.length + .32;
            return;
        case '?': listen_ = s.wait; spoke_ = false; wait_ = 0; return;
        case '.': wait_ = s.wait; ++at_; return;
        case 'B': noises.push_back({Cue::TapeBeep, 0}); wait_ = .9; ++at_; return;
        case 'P': wait_ = 0; return;                                  // (tick watches the clock)
        case '!': {
            const int a = s.arg;
            ++at_;
            if (a < 1000) x.used(a);
            else if (a == 1000) {
                x.s.callback_box = line_ == kOwnLine ? -1 : line_;
                x.s.callback_from = number_;
                int wait = 25;                                       // when they are next in
                for (; wait < 1440 * 7; wait += 15) {
                    Now t = x.now;
                    t.second += wait * 60.;
                    t.day += int(t.second / 86400);
                    t.second = std::fmod(t.second, 86400.);
                    if (at_home(kPerson[person_], t)) break;
                }
                x.s.callback_when = x.now.stamp() + wait;
            } else if (a >= 3000) x.send_page(a - 3000, 0);
            else if (a >= 2000) {                                    // the operator puts her through
                number_ = kPerson[a - 2000].number; person_ = a - 2000; reverse_ = true; charged_ = false;
                connect(x);
                return;
            }
            continue;
        }
        default:                                                     // X: they put the receiver down
            todo_.clear(); at_ = 0;
            say_.serial = 0;
            listen_ = 0;
            noises.push_back({Cue::Clear, 0});
            charged_ = false; person_ = -1; incoming_ = false; number_ = 0; dialled_.clear(); reverse_ = false;
            set(Routing);                                            // silence, then the dial tone again
            wait_ = 1.4;
            return;
        }
    }
}
void Call::tick(Exchange& x, double dt, bool funds) {
    if (state_ == OnHook) return;
    age_ += dt; tone_age_ += dt;
    if (say_.serial) { say_.age += dt; if (say_.age > say_.length + .9) say_.serial = 0; }
    switch (state_) {
    case Open:
        if (age_ > 30) set(Howling, Tone::Howl);
        break;
    case Dialling:
        if (age_ > 9) { number_ = NOBODY; set(Tones, Tone::Unobtainable); }
        break;
    case Routing:
        if ((wait_ -= dt) > 0) break;
        if (!number_) { set(Open, Tone::Dial); break; }
        route(x);
        if (state_ == Ringing && charged_ && !funds) {
            begging_ = true;
            wait_ = 0;
        }
        break;
    case Ringing:
        if (begging_) {                                              // no money: a voice says so, once
            tone_ = Tone::None;
            if (funds) { begging_ = false; set(Ringing, Tone::Ringing); break; }
            if (wait_ == 0) {
                say_.serial = ++serial_; say_.voice = kRecorded; say_.lara = false; say_.machine = true; say_.age = 0;
                say_.en = L"Please insert ten pence, or a phonecard. Not a button.";
                say_.ko = L"10\ud39c\uc2a4\ub098 \uc804\ud654 \uce74\ub4dc\ub97c \ub123\uc5b4 \uc8fc\uc138\uc694. "
                          L"\ub2e8\ucd94\ub294 \uc548 \ub429\ub2c8\ub2e4.";
                say_.length = seconds_of(kRecorded, say_.en);
                wait_ = 1;
            }
            if (age_ > 14) { begging_ = false; set(Tones, Tone::Unobtainable); }
            break;
        }
        if (tone_age_ > answer_after_ * 3. - 1.9) connect(x);
        break;
    case Tones:
        if (tone_ == Tone::Information && age_ > 1.1 && say_.serial == 0 && age_ < 30) {
            if (age_ < 1.6) {
                say_.serial = ++serial_; say_.voice = kRecorded; say_.lara = false; say_.machine = true; say_.age = 0;
                if (number_ == TRUNK) {
                    say_.en = L"All lines out of Kingsmere are engaged. There are two.";
                    say_.ko = L"\ud0b9\uc2a4\ubbf8\uc5b4 \ubc16\uc73c\ub85c \ub098\uac00\ub294 \ud68c\uc120\uc774 "
                              L"\ubaa8\ub450 \ud1b5\ud654 \uc911\uc785\ub2c8\ub2e4. \ub450 \uac1c\uc785\ub2c8\ub2e4.";
                } else {
                    say_.en = L"The number you have dialled has not been recognised. Nor have you.";
                    say_.ko = L"\uac70\uc2e0 \ubc88\ud638\ub294 \ud655\uc778\ub418\uc9c0 \uc54a\uc2b5\ub2c8\ub2e4. "
                              L"\uac70\uc2e0 \ubd84\ub3c4\uc694.";
                }
                say_.length = seconds_of(kRecorded, say_.en);
            } else set(Tones, Tone::Unobtainable);
        }
        if (age_ > 60) set(Howling, Tone::Howl);
        break;
    case Talking:
        if (listen_ > 0) {
            if (spoke_) { listen_ = 0; ++at_; next(x); break; }
            if ((listen_ -= dt) <= 0) {                              // not a word: on to what they say then
                listen_ = 0;
                while (at_ < todo_.size() && todo_[at_].kind != 'S') ++at_;
                next(x);
            }
            break;
        }
        if (at_ < todo_.size() && todo_[at_].kind == 'P') {
            const double late = x.now.second - todo_[at_].arg;
            if (late >= 0 && late < 43200) { noises.push_back({Cue::Pip, int(todo_.size() - at_)}); ++at_; }
            else if (late > -43200 && late < -60) ++at_;             // midnight, or the clock was put back
            if (at_ >= todo_.size()) { wait_ = .9; put('.', L"", L"", .9); }
            break;
        }
        if ((wait_ -= dt) <= 0) next(x);
        break;
    default: break;
    }
}

// ---------------------------------------------------------------------------------------------------- the payphone
void Payphone::lift(Exchange& x, int box) { box_ = box; run_ = pay_ = 0; taken_ = false; call.lift(x, box); show(); }
bool Payphone::coin(Exchange& x, Coin c) {
    if (c >= kCoins || x.s.purse[c] <= 0) return false;
    --x.s.purse[c];
    if (!call.up()) {
        call.noises.push_back({Cue::CoinBad, c});
        dropped_.push_back(c);
        tray_pence_ += kPence[c];
        return true;
    }
    // Coppers it never took; the new fifty not every box has been told about; and now and then one falls straight
    // through.
    const bool old_box = c == C50new && mix(uint32_t(box_) * 131u) % 2 && x.now.day % 365 < 320;
    const bool falls = mix(uint32_t(x.now.stamp()) * 73u + uint32_t(held_.size() * 7 + box_)) % 100 < 6;
    if (c == C2 || old_box || falls) {
        call.noises.push_back({Cue::CoinBad, c});
        dropped_.push_back(c);
        tray_pence_ += kPence[c];
        return true;
    }
    call.noises.push_back({Cue::CoinDrop, c});
    held_.push_back(c);
    credit_ += kPence[c];
    pay_ = 0;
    show();
    return true;
}
bool Payphone::card(Exchange& x, int place) {
    if (place_ >= 0) {                                               // the button that gives it back
        call.noises.push_back({Cue::CardOut, place_});
        const bool same = place == place_;
        place_ = -1;
        read_ = 0;
        show();
        if (same || place < 0) return true;
    }
    if (place < 0 || place >= kWallet || !x.s.wallet[place].picture) return false;
    call.noises.push_back({Cue::CardIn, place});
    place_ = place;
    read_ = 1.3;
    return true;
}
void Payphone::take(Exchange& x) {
    for (Coin c : dropped_) x.give(c);
    if (box_ < kBoxes && x.s.tray[box_]) { x.give(C10, x.s.tray[box_]); x.s.tray[box_] = 0; }
    if (!dropped_.empty() || tray_pence_) call.noises.push_back({Cue::CoinTray, -1});
    dropped_.clear();
    tray_pence_ = 0;
}
void Payphone::refund(Exchange&) {
    // Whole coins only, the last one in first out; what a started coin still held stays with the telephone company.
    int left = credit_;
    while (!held_.empty() && kPence[held_.back()] <= left) {
        left -= kPence[held_.back()];
        dropped_.push_back(held_.back());
        tray_pence_ += kPence[held_.back()];
        call.noises.push_back({Cue::CoinTray, held_.back()});
        held_.pop_back();
    }
    held_.clear();
    credit_ = 0;
}
void Payphone::hang(Exchange& x) {
    if (!call.up()) return;
    call.hang(x);
    refund(x);
    if (place_ >= 0) { call.noises.push_back({Cue::CardOut, place_}); place_ = -1; }
    show();
}
void Payphone::show() {
    flash_ = false;
    if (!call.up()) { shown_[0] = 0; return; }
    if (place_ >= 0 && read_ <= 0) { return; }
    if (credit_ > 0) {
        if (credit_ >= 100) snprintf(shown_, sizeof shown_, "%d.%02d", credit_ / 100, credit_ % 100);
        else snprintf(shown_, sizeof shown_, "%d", credit_);
        return;
    }
    if (call.connected() && !call.charged()) { strcpy_s(shown_, "----"); return; }
    strcpy_s(shown_, "10");
    flash_ = !call.connected() || !call.charged();
}
// JOY account. Whole coins still in the return mechanism belong to her. Start the oldest first.
bool Payphone::use(int amount){
    if(amount>credit_)return false;
    int left=credit_-amount;
    for(auto i=held_.rbegin();i!=held_.rend();++i){
        if(left>=kPence[*i]){left-=kPence[*i];continue;}
        if(charge && !charge(kPence[*i]))return false;
        held_.erase(i.base()-1);
        break;
    }
    credit_-=amount;
    return true;
}
void Payphone::tick(Exchange& x, double dt) {
    int units = place_ >= 0 && read_ <= 0 ? x.s.wallet[place_].units : 0;
    if (place_ >= 0 && read_ > 0) {
        read_ -= dt;
        if (read_ <= 0) {
            units = x.s.wallet[place_].units;
            call.noises.push_back({units > 0 ? Cue::CardRead : Cue::CardBad, units});
        }
    }
    const bool paying = call.connected() && call.charged();
    call.tick(x, dt, credit_ >= 10 || units >= 2 || (taken_ && (run_ > 0 || pay_ > 0)));
    if (paying) {
        if (!taken_) {                                               // the smallest charge falls when somebody answers
            taken_ = true;
            run_ = kPaid;
            if (units >= 2) x.s.wallet[place_].units = int16_t(units -= 2); else if(!use(10)){hang(x);return;}
        }
        run_ -= dt;
        while (run_ <= 0 && (units > 0 || credit_ > 0)) {
            if (units > 0) {
                x.s.wallet[place_].units = int16_t(--units);
                run_ += kPaid / 2;
            } else {
                if(!use(1)){hang(x);return;}
                run_ += kPaid / 10;
            }
            pay_ = 0;
        }
        if (run_ <= 0) {
            if (pay_ <= 0) pay_ = 11 + mix(uint32_t(x.now.stamp() + box_)) % 3;
            if ((pay_ -= dt) <= 0) { call.cut(x); pay_ = 0; }
        }
    } else { taken_ = false; pay_ = 0; run_ = 0; }
    if (!call.up()) { shown_[0] = 0; flash_ = false; return; }
    show();
    if (place_ >= 0 && read_ <= 0) {
        snprintf(shown_, sizeof shown_, "%03d", (std::max)(0, int(x.s.wallet[place_].units)));
        flash_ = units <= 2;
    } else if (place_ >= 0) {
        strcpy_s(shown_, "----");
        flash_ = false;
    }
}

// ---------------------------------------------------------------------------------------------------- the exchange
Exchange::Exchange() : s(fresh()) {}
const char* Exchange::street(int i) const { return i >= 0 && i < city::kStreets ? city::kStreet[i].name : ""; }
uint32_t Exchange::random(uint32_t salt) const { return mix(uint32_t(now.day) * 2654435761u ^ salt * 40503u); }
void Exchange::place_boxes(const std::vector<Box>& list) {
    boxes = list;
    if (boxes.size() > size_t(kBoxes - 2)) boxes.resize(size_t(kBoxes - 2));
    for (Box& b : boxes) city::streets_at(b.x, b.z, b.street, b.cross);
    // Addresses that lead somewhere name a street with one box in it.
    const auto by = [&](std::initializer_list<const char*> names) {
        for (const char* n : names) for (int i = 0; i < int(boxes.size()); ++i) {
            if (strcmp(street(boxes[i].street), n)) continue;
            int same = 0;
            for (const Box& b : boxes) same += b.street == boxes[i].street;
            if (same == 1) return i;
        }
        return boxes.empty() ? -1 : 0;
    };
    tape_box_ = by({"High Street", "Embankment", "North Road"});
    drop_box_ = by({"Cheap Street", "Abbey Road", "Alder Road"});
    card_box_ = by({"The Walls", "St Agnes Road", "Dock Road"});
}
void Exchange::set(Flag f, bool on) {
    if (f == Flag::None || f == Flag::RAIN) return;
    if (f >= Flag::Q_LAMPS) {
        const uint32_t q = 1u << (unsigned(f) - unsigned(Flag::Q_LAMPS));
        story = on ? story | q : story & ~q;
        return;
    }
    const uint32_t b = 1u << unsigned(f);
    s.flags = on ? s.flags | b : s.flags & ~b;
}
void Exchange::happened(Event e, int a, int b) {
    for (const Happened& h : s.event)
        if (h.what == uint8_t(e) && h.a == a && now.stamp() - h.when < 10 && now.stamp() >= h.when)
            return;    // the same thing still
    memmove(s.event + 1, s.event, sizeof s.event - sizeof s.event[0]);
    s.event[0] = {uint8_t(e), uint8_t(b), int16_t(a), now.stamp()};
}
const Happened* Exchange::latest(Event e) const {
    for (const Happened& h : s.event) if (h.what == uint8_t(e)) return &h;
    return nullptr;
}
int Exchange::purse() const {
    int n = 0;
    for (int i = 0; i < kCoins; ++i) n += s.purse[i] * kPence[i];
    return n;
}
// JOY account. Return odd pennies to the balance. On the street she can always get small change.
void Exchange::change(int balance,int price){
    if(balance<0)return;
    if(price>0)spend((std::min)(purse(),price)&~1);
    const bool usable=s.purse[C10] || s.purse[C20] || s.purse[C50] || s.purse[C100];
    if(purse()>balance || (!usable && balance>=10 && balance-purse()<10)){
        for(auto& count:s.purse)count=0;
    }else if(purse()>=50 && usable)return;
    int left=balance-purse();
    for(Coin c:{C10,C10,C10,C20,C20,C50,C100})
        if(left>=kPence[c]){give(c);left-=kPence[c];}
}
bool Exchange::spend(int pence) {
    if (pence <= 0 || (pence&1) || purse() < pence) return false;
    // The big pieces first as far as they go, then one piece more; what that is too much comes back in small ones.
    for (int i = kCoins - 1; i >= 0; --i) while (s.purse[i] > 0 && kPence[i] <= pence) { --s.purse[i]; pence -= kPence[i]; }
    for (int i = 0; i < kCoins && pence > 0; ++i) if (s.purse[i] > 0 && kPence[i] > pence) { --s.purse[i]; pence -= kPence[i]; }
    for (int i = kCoins - 1; i >= 0; --i) while (-pence >= kPence[i]) { ++s.purse[i]; pence += kPence[i]; }
    return true;
}
int Exchange::pick(int owner, bool machine) {
    int found[16], n = 0;
    const int day = ((now.day % 365) + 365) % 365, quarter = int(now.second / 900), week = 1 << weekday(now.day);
    for (int i = 0; i < kTalks && n < 16; ++i) {
        const TalkRow& t = kTalk[i];
        if (t.owner != owner || ((t.n & 256) != 0) != machine || day < t.d0 || day > t.d1 || quarter < t.h0 ||
            quarter >= t.h1 || !(t.week & week))
            continue;
        if ((t.need != Flag::None && !has(t.need)) || (t.no != Flag::None && has(t.no))) continue;
        if (t.once && (s.said[i / 32] >> (i % 32) & 1u)) continue;
        found[n++] = i;
    }
    if (!n) return -1;
    if (machine || owner < 0) return found[0];
    return found[(s.called[owner / 16] >> (owner % 16 * 2) & 3u) % uint32_t(n)];
}
void Exchange::used(int talk) {
    if (talk < 0 || talk >= kTalks) return;
    if (kTalk[talk].once) s.said[talk / 32] |= 1u << (talk % 32);
    set(kTalk[talk].set);
    if (kTalk[talk].set == Flag::REQUEST) happened(Event::Request, -1);
}
bool Exchange::ring_out(int box, int talk) {
    if (ringing_ >= 0 || box < 0 || box >= int(boxes.size()) || pick(talk, false) < 0) return false;
    ringing_ = box;
    ring_talk_ = talk;
    ring_age_ = 0;
    static const int from[] = {0, 960147, 960150, 960181, 0};
    s.last_number[box] = talk == RING_BACK ? s.callback_from : talk == RING_LAMPS ? 960456 : talk == RING_WRONG ? 960188 : from[-talk];
    s.last_when[box] = now.stamp();
    street_noises.push_back({Cue::Bell, box});
    return true;
}
void Exchange::lara_at(int box, double seconds_near) {
    near_ = box == near_box_ ? near_ + seconds_near : 0;
    near_box_ = box;
}
void Exchange::leave_note(int row, int from) {
    memmove(s.note + 1, s.note, sizeof s.note - sizeof s.note[0]);
    s.note[0] = {uint8_t(row + 1), 0, int16_t(from ? from - 960000 : 0), now.stamp()};
    s.last_number[kOwnLine] = from;
    s.last_when[kOwnLine] = now.stamp();
    if (has(Flag::PAGER)) send_page(3, 0);
}
bool Exchange::note_line(const Note& q, size_t i, std::wstring& en, std::wstring& ko, Voice& v) const {
    const int row = q.what - 1;
    if (row < 0 || row >= kTalks) return false;
    for (int k = 0; k < (kTalk[row].n & 255); ++k) {
        const TurnRow& w = kTurn[kTalk[row].first + k];
        if (w.who != 'K' || i--) continue;
        v = q.from ? kPerson[(std::max)(0, find(q.from + 960000))].voice : kPasser;
        en = fill(w.en, false, -1); ko = fill(w.ko, true, -1);
        return true;
    }
    if (i) return false;
    const int h = q.when / 60 % 24, m = q.when % 60;
    v = kRecorded; en = clock_words(h, m) + L"."; ko = f(L"%d\uc2dc %02d\ubd84.", h, m);
    return true;
}
int Exchange::unheard() const {
    int n = 0;
    for (const Note& q : s.note) n += q.what && !q.heard;
    return n;
}
void Exchange::send_page(int what, int) {
    if (what <= 0 || what >= kPageTexts) return;
    memmove(s.page, s.page + 1, sizeof s.page - sizeof s.page[0]);
    if (arrived_ > 0) --arrived_;
    ++s.page_serial;
    s.page[kPages - 1] = {uint8_t(what), 0, int16_t(s.page_serial), now.stamp()};
}
std::wstring Exchange::page_text(const Page& p, bool ko) const {
    if (!p.what || p.what >= kPageTexts) return L"";
    return ko ? kPageText[p.what].ko : kPageText[p.what].en;
}
int Exchange::page_arrived() { const int k = arrived_; arrived_ = -1; return k; }
int Exchange::hidden(int box) const {
    if (box < 0) return 0;
    if (box == tape_box_ && has(Flag::DEREK) && !has(Flag::TAPE)) return 1;
    if (box == card_box_ && has(Flag::P777) && !has(Flag::CARD)) return 2;
    if (box == drop_box_ && has(Flag::DROPPED) && !has(Flag::PLAYED)) return 3;
    return 0;
}
void Exchange::behind_directory(int box) {
    switch (hidden(box)) {
    case 1: set(Flag::TAPE); happened(Event::Found, box, 1); break;
    case 2:
        set(Flag::CARD);
        for (Card& c : s.wallet) if (!c.picture) { c = {uint8_t(kPictures), 200}; break; }
        happened(Event::Found, box, 2);
        break;
    default: break;
    }
}
bool Exchange::drop_tape(int box, int side) {
    if (box != drop_box_ || !has(Flag::UNDERTOW) || side < 0 || side >= kSides || !s.side[side].used) return false;
    set(Flag::DROPPED);
    set(Flag::PLAYED, false);
    s.keep_books = uint8_t(side + 1);
    send_page(4, 0);
    return true;
}
void Exchange::tick(double dt) {
    s.air += dt;
    if (ringing_ >= 0) {
        ring_age_ += dt;
        if (ring_age_ > 36) {                                        // twelve rings, and they give up
            street_noises.push_back({Cue::BellStop, ringing_});
            happened(Event::BoxRang, ringing_, 1);
            if (ring_talk_ == RING_BACK) { s.callback_box = -1; s.callback_from = 0; }
            ringing_ = -1;
            wait_ = 90;
        }
        return;
    }
    if (wait_ > 0) wait_ -= dt;
    const int t = now.stamp();
    if (s.callback_box >= 0 && t >= s.callback_when) {
        if (ring_out(s.callback_box, RING_BACK)) return;
        s.callback_box = -1;
    }
    if (near_box_ >= 0 && near_ > .7 && wait_ < 78)                   // a story does not wait its turn
        for (int owner : {RING_LAMPS, RING_WRONG}) if (ring_out(near_box_, owner)) return;
    if (near_box_ >= 0 && near_ > 3 && wait_ <= 0) {
        wait_ = 70;
        if (!has(Flag::DEREK)) { if (ring_out(near_box_, RING_DEREK)) return;
        } else if (random(uint32_t(t / 40) * 17u + uint32_t(near_box_)) % 7 == 0) {
            if (ring_out(near_box_, random(uint32_t(t)) % 2 ? RING_LIGHT : RING_BUS)) return;
        }
    }
    if (has(Flag::PAGER) && !s.reserve[1]) { s.reserve[1] = 1; send_page(1, 0); }
    // Lara's own machine: one message at a time, a while apart.
    if (t - s.reserve[0] > 24 || t < s.reserve[0]) {
        static const int from[] = {960114, 960199, 960147, 960377};
        for (int owner = NOTE_FIRST; owner >= NOTE_LAST; --owner) {
            if (owner == NOTE_FIRST - 1 && (!has(Flag::DEREK) || has(Flag::TAPE))) continue;
            const int row = pick(owner, false);
            if (row < 0) continue;
            used(row);
            leave_note(row, from[NOTE_FIRST - owner]);
            s.reserve[0] = t;
            break;
        }
    }
    // The bureau: sent once, and gone if she cannot be reached just then.
    for (int k = 0; k < kPages && arrived_ < 0; ++k) {
        Page& p = s.page[k];
        if (!p.what || p.state || t - p.when < 2) continue;
        if (!has(Flag::PAGER)) { p.state = 3; continue; }
        p.state = signal_ ? 1 : 3;
        if (signal_) arrived_ = k;
        break;
    }
    if (has(Flag::PAGER) && has(Flag::TAPE) && !has(Flag::UNDERTOW) && !s.reserve[2]) s.reserve[2] = t;
    if (s.reserve[2] > 1 && t - s.reserve[2] > 720 && !has(Flag::UNDERTOW)) { s.reserve[2] = 1; send_page(2, 0); }
    // Nine o'clock: Undertow plays what was behind the directory.
    if (has(Flag::DROPPED) && !has(Flag::PLAYED) && now.hour() == 21) {
        s.played_day = now.day;
        s.tape_air = s.air;
        set(Flag::PLAYED);
        happened(Event::TapePlayed, drop_box_);
        s.reserve[3] = t;
    }
    if (s.reserve[3] && t - s.reserve[3] > 150 && !has(Flag::P777) && has(Flag::PAGER)) {
        s.reserve[3] = 0;
        set(Flag::P777);
        send_page(5, 0);
    }
    if (air.rain > .85f && !latest(Event::Storm)) happened(Event::Storm, 0);
}

// ---------------------------------------------------------------------------------------------------- live words
int Exchange::sunset() const {
    static int day = -1, at = 0;
    if (day == now.day) return at;
    day = now.day;
    for (at = 15 * 60; at < 22 * 60; ++at)
        if (almanac::look(almanac::sun(almanac::julian(day % 365, at / 60.)), almanac::julian(day % 365, at / 60.)).el <
            -.0145)
            break;
    return at;
}
double Exchange::moon() const { return almanac::moon_lit(almanac::julian(now.day % 365, now.second / 3600.)); }
std::vector<Exchange::Sailing> Exchange::sailings() const {
    static const struct {
        int at;
        const char* to;
    } list[] = {{430, "St Orrin"}, {520, "Far Quay"}, {620, "St Orrin"}, {725, "Holm Spit"}, {855, "Far Quay"},
        {990, "St Orrin"}, {1060, "Holm Spit"}, {1165, "Far Quay"}, {1310, "St Orrin"}};
    std::vector<Sailing> out;
    const bool gale = air.rain > .7f || now.day % 365 == 357;
    for (const auto& q : list)
        out.push_back({q.at, q.to, q.at < int(now.second / 60), gale && (random(uint32_t(q.at)) % 2 || q.at == 1310)});
    return out;
}
std::string Exchange::lost(int i, bool ko, std::wstring* w) const {
    const Thing& t = kLost[(mix(uint32_t(now.day / 3)) + uint32_t(i) * 5u) % kLostThings];
    if (w) *w = ko ? t.ko : t.en;
    std::string a;
    for (const wchar_t* p = t.en; *p; ++p) a += char(*p);
    return a;
}
std::wstring Exchange::weather(bool ko) const {
    const int m = almanac::date(now.day).month;
    if (air.snow > .1f)
        return m >= 4 && m <= 10
                   ? (ko ? L"\ub208\uc774 \uc635\ub2c8\ub2e4. \ub2ec\ub825\ub3c4 \ud655\uc778\ud588\uc2b5\ub2c8\ub2e4. "
                           L"\uadf8\ub798\ub3c4 \ub208\uc785\ub2c8\ub2e4."
                         : L"It is snowing. I have checked the calendar. It is still snowing.")
                   : (ko ? L"\ub208\uc774 \uc635\ub2c8\ub2e4. \uc870\uc6a9\ud558\uace0, "
                           L"\ube44\uc2a4\ub4ec\ud569\ub2c8\ub2e4."
                         : L"Snow, falling quietly and at an angle.");
    if (air.rain > .6f)
        return ko ? L"\ube44\uac00 \ub9ce\uc774 \uc635\ub2c8\ub2e4. \ubc30\uc218\uad6c\uac00 \ub9d0\ub300\uafb8\ub97c "
                    L"\ud569\ub2c8\ub2e4."
                  : L"Heavy rain. The drains are answering back.";
    if (air.rain > .1f)
        return ko ? L"\ube44\uac00 \uc870\uae08 \uc635\ub2c8\ub2e4. \uc6b0\uc0b0\uc744 \ub4e4\uae4c \ub9d0\uae4c "
                    L"\ud560 \ub9cc\ud07c\ub9cc."
                  : L"Light rain. Just enough to make you carry something.";
    if (air.wind > .62f)
        return ko ? L"\uac15\ud48d\uc785\ub2c8\ub2e4. \ub0a0\uc544\uac00\ub3c4 \ub418\ub294 \uac83\ub9cc \ubc16\uc5d0 \ub450\uc2ed\uc2dc\uc624."
                  : L"A gale. Leave outside only what you can spare.";
    if (air.fog > .35f)
        return ko ? L"\uc548\uac1c\uc785\ub2c8\ub2e4. \uc81c \ubc30\uac00 \uc5b4\ub514 \uc788\ub294\uc9c0 \ubcf4\uc774\uba74 \uc54c\ub824 \uc8fc\uc2ed\uc2dc\uc624."
                  : L"Fog. If you can see my ship, do ring back.";
    if (air.cover > .3f)
        return ko ? L"\ub208\uc774 \uc313\uc600\uace0, \uadf8\ucce4\uc2b5\ub2c8\ub2e4. \ubc1c\ubc11\ub9cc \ubcf4\uace0 "
                    L"\uac77\uac8c \ub429\ub2c8\ub2e4."
                  : L"Snow lying, none falling. Everyone is looking at their feet.";
    if (air.wet > .3f)
        return ko ? L"\ube44\ub294 \uadf8\ucce4\uc2b5\ub2c8\ub2e4. \ub545\uc740 \uc544\uc9c1 \ubaa8\ub985\ub2c8\ub2e4."
                  : L"It has stopped raining. The ground hasn't been told.";
    if (air.cloud > .7f)
        return ko ? L"\ud750\ub9bd\ub2c8\ub2e4. \ube44\ub294 \uc548 \uc635\ub2c8\ub2e4. \ub354 \ud560 \ub9d0\uc774 \uc5c6\uc2b5\ub2c8\ub2e4."
                  : L"Dull, and dry. There is no more to say about it, and I have tried.";
    if (m >= 7 && m <= 8)
        return ko ? L"\ub9d1\uace0 \ub365\uc2b5\ub2c8\ub2e4. \ub2e4\ub4e4 \uadf8 \uc598\uae30\ub9cc \ud569\ub2c8\ub2e4."
                  : L"Clear and warm. Nobody is talking about anything else.";
    if (m <= 2 || m == 12)
        return ko ? L"\ub9d1\uace0 \ucda5\uc2b5\ub2c8\ub2e4. \uc785\uae40\uc774 \ubcf4\uc785\ub2c8\ub2e4."
                  : L"Clear and cold. You can see what people are saying.";
    return ko ? L"\ub9d1\uc2b5\ub2c8\ub2e4. \uc624\ub798\uac00\uc9c4 \uc54a\uaca0\uc9c0\ub9cc, \ub9d0\uc740 \ud574 "
                L"\ub461\ub2c8\ub2e4."
              : L"Clear. It won't last, but there it is.";
}
std::wstring Exchange::fill(const std::wstring& text, bool ko, int box) const {
    if (text.find(L'{') == std::wstring::npos) return text;
    std::wstring t = text;
    const int year = now.day % 365;
    const double jd = almanac::julian(year, now.second / 3600.);
    const auto st = [&](int b) { return b >= 0 ? widen(box_street(b)) : std::wstring(L"Bankside"); };
    if (t.find(L"{moon}") != std::wstring::npos) {
        const double lit = almanac::moon_lit(jd), later = almanac::moon_lit(jd + .5);
        const bool more = later > lit;
        std::wstring w;
        if (lit > .97)
            w = ko ? L"\ubcf4\ub984\ub2ec\uc785\ub2c8\ub2e4. \ucc3d\ud2c0\uc5d0 \ucc45\uc744 \uc62c\ub824 \ub450\uba74 "
                     L"\uc77d\ud799\ub2c8\ub2e4."
                   : L"There's a full moon. You could read by it.";
        else if (lit < .03)
            w = ko ? L"\ub2ec\uc774 \uc5c6\uc2b5\ub2c8\ub2e4. \uc788\uae30\ub294 \ud55c\ub370 \ub4f1\uc744 "
                     L"\ub3cc\ub838\uc2b5\ub2c8\ub2e4."
                   : L"There's no moon. There is, but it has its back to us.";
        else if (lit > .5)
            w = more ? (ko ? L"\ub2ec\uc774 \ubc18 \ub118\uac8c \ucc28\uc11c \uc810\uc810 \ucee4\uc9d1\ub2c8\ub2e4."
                           : L"The moon is past half and filling.")
                     : (ko ? L"\ub2ec\uc774 \uc774\uc9c0\ub7ec\uc9c0\uace0 \uc788\uc2b5\ub2c8\ub2e4. "
                             L"\uc5b4\uc81c\ubcf4\ub2e4 \ub2a6\uac8c \ub739\ub2c8\ub2e4."
                           : L"The moon is on the wane, and rises later every night.");
        else
            w = more
                    ? (ko ? L"\ucd08\uc800\ub141 \uc11c\ucabd\uc5d0 \uac00\ub294 \ub2ec\uc774 \uc788\uc2b5\ub2c8\ub2e4."
                          : L"There's a thin moon in the west after dark.")
                    : (ko ? L"\uc0c8\ubcbd\uc5d0\ub9cc \ubcf4\uc774\ub294 \uac00\ub294 \ub2ec\uc785\ub2c8\ub2e4."
                          : L"There's a thin moon, but only before breakfast.");
        swap_in(t, L"{moon}", w);
    }
    if (t.find(L"{comet}") != std::wstring::npos) {
        const auto c = almanac::look(almanac::comet(jd).at, jd);
        const auto sun = almanac::look(almanac::sun(jd), jd);
        static const wchar_t* const en[] = {
            L"north", L"north-east", L"east", L"south-east", L"south", L"south-west", L"west", L"north-west"};
        static const wchar_t* const kr[] = {L"\ubd81\ucabd", L"\ubd81\ub3d9\ucabd", L"\ub3d9\ucabd",
            L"\ub0a8\ub3d9\ucabd", L"\ub0a8\ucabd", L"\ub0a8\uc11c\ucabd", L"\uc11c\ucabd", L"\ubd81\uc11c\ucabd"};
        const int k = int(c.az / almanac::kPi * 4 + .5) % 8,
                  fists = (std::max)(1, int(c.el / almanac::kDeg / 10. + .5));
        std::wstring w;
        if (sun.el > -.1)
            w = ko ? L"\ud574\uac00 \uc9c4 \ub4a4 \ubd81\uc11c\ucabd \ud558\ub298\uc5d0 \uc788\uc2b5\ub2c8\ub2e4."
                   : L"After dark, look north-west.";
        else if (c.el < .05)
            w = ko ? L"\uc9c0\uae08\uc740 \uc9c0\ud3c9\uc120 \uc544\ub798\uc5d0 \uc788\uc2b5\ub2c8\ub2e4."
                   : L"It has set. It keeps better hours than I do.";
        else
            w = ko ? f(L"\uc9c0\uae08 %ls, \uc9c0\ubd95 \uc704\ub85c \uc8fc\uba39 %d\uac1c "
                       L"\ub192\uc774\uc785\ub2c8\ub2e4.",
                         kr[k], fists)
                   : f(L"Look %ls, %ls %ls above the roofs.", en[k], words(fists).c_str(),
                         fists == 1 ? L"fist" : L"fists");
        swap_in(t, L"{comet}", w);
    }
    if (t.find(L"{weather}") != std::wstring::npos) {
        const bool wet = air.rain > .1f || air.snow > .1f;
        swap_in(t, L"{weather}",
            ko ? (wet ? L"\uad6c\ub984\ubc16\uc5d0 \uc5c6\uc5b4\uc694."
                      : L"\ub9d1\uc544\uc694. \ubcc4\ub3c4 \uc880 \ubcf4\uc774\uace0\uc694.")
               : (wet ? L"Nothing but." : L"It's clear. One or two stars."));
    }
    if (t.find(L"{lost}") != std::wstring::npos) {
        std::wstring a, b;
        lost(0, ko, &a); lost(1, ko, &b);
        if (!ko && !a.empty()) a[0] = wchar_t(towupper(a[0]));
        swap_in(t, L"{lost}", ko ? a + L", " + b : a + L", " + b);
    }
    const int m = int(now.second / 60);
    if (t.find(L"{sunset}") != std::wstring::npos) {
        const int e = sunset();
        swap_in(t, L"{sunset}", ko ? f(L"%d\uc2dc %02d\ubd84", e / 60, e % 60) : clock_words(e / 60, e % 60));
    }
    swap_in(t, L"{time}", ko ? f(L"%d\uc2dc %02d\ubd84", m / 60, m % 60) : clock_words(m / 60, m % 60));
    swap_in(t, L"{part}", m < 720 ? L"morning" : m < 1080 ? L"afternoon" : L"evening");
    swap_in(t, L"{box}", ko ? std::to_wstring(200 + (std::max)(0, box)) : digits(200 + (std::max)(0, box)));
    swap_in(t, L"{street}", st(box));
    swap_in(t, L"{cross}", box >= 0 && box < int(boxes.size()) ? widen(street(boxes[box].cross)) : L"Wharf Road");
    swap_in(t, L"{tape}", st(tape_box_));
    swap_in(t, L"{drop}", st(drop_box_));
    return t;
}
}  }  // namespace trmod::exchange
