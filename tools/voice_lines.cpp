// Every line a machine of Kingsmere can say, for whoever records it (laras_home/city/voices.py): built and run by run.py voices.
//   voice_lines CITY.TRC > lines.tsv       hertz, size * 100, kind, where it comes from, the words
// kind: W recorded as a whole, S sentence by sentence (something is filled in), P in parts (a clock, a number read out)
// It includes the sources themselves, so that a line that is changed there is changed here.
#define _ALLOW_KEYWORD_MACROS                              // it looks into classes: a tool may
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cwctype>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#define private public
#include "../src/exchange.cpp"
#include "../src/citytape.cpp"
#include "../src/teletext.cpp"
#undef private
#include "../src/city_data.h"
#include "../src/city_gl.h"
#include "../src/machine_places.h"

namespace trmod { namespace city {
static File g_file;
const void* section(const char* tag, size_t& bytes) { return g_file.get<uint8_t>(tag, bytes); }
bool thing(unsigned row, Moving& out) {
    size_t n = 0;
    const auto* t = g_file.get<Thing>("THNG", n);
    if (!t || row >= n) return false;
    out = {};
    out.mesh = t[row].mesh - g_file.first_prop;
    return true;
}
int prop(const char* name) {
    size_t n = 0;
    const char* s = g_file.get<char>("PNAM", n);
    int k = 0;
    for (size_t at = 0; s && at < n; ++k) {
        const size_t l = strnlen(s + at, n - at);
        if (l == strlen(name) && !memcmp(s + at, name, l)) return k;
        at += l + 1;
    }
    return -1;
}
} }
using namespace trmod;
using exchange::Voice;
static std::set<std::string> g_seen;
static void out(const Voice& v, char kind, const std::string& where, const std::wstring& text) {
    if (text.empty()) return;
    std::string t;
    for (wchar_t c : text) t += c < 128 ? char(c) : '?';
    const auto put = [&](const std::string& s) {
        char head[64];
        snprintf(head, sizeof head, "%d\t%d\t%c\t", int(v.hz + .5f), int(v.size * 100 + .5f), kind);
        if (g_seen.insert(head + s).second) printf("%s%s\t%s\n", head, where.c_str(), s.c_str());
    };
    if (kind != 'S') { put(t); return; }
    for (const auto& s : voice::sentences(text)) put(t.substr(s.at, s.n));
}

// ---- telephones
static void telephones(exchange::Exchange& x) {
    using namespace exchange;
    const auto name = [](int owner) { return owner >= 0 ? std::to_string(kPerson[owner].number) : "ring" + std::to_string(-owner); };
    for (int i = 0; i < kTalks; ++i) {
        const TalkRow& t = kTalk[i];
        Voice v;
        if (t.owner >= 0) v = kPerson[t.owner].voice;
        else {                                                       // as Call::answer and note_line choose it
            const int note[] = {960114, 960199, 960147, 960377};
            v = t.owner == RING_LIGHT ? kRecorded : t.owner == RING_BUS ? Voice{255, .84f, 1.05f, 1}
              : t.owner == RING_LAMPS ? kPerson[find(960456)].voice : t.owner == RING_WRONG ? kPerson[find(960188)].voice
              : t.owner <= NOTE_FIRST && t.owner >= NOTE_LAST ? kPerson[find(note[NOTE_FIRST - t.owner])].voice : Voice{128, 1.04f, 1.02f, 1};
        }
        for (int k = 0; k < (t.n & 255); ++k) {
            const TurnRow& w = kTurn[t.first + k];
            const std::wstring en = w.en;
            const Voice& who = w.who == 'L' ? kLara : v;
            const std::string tag = name(t.owner) + "/" + std::to_string(i) + "/" + std::to_string(k) + (w.who == 'L' ? "L" : w.who == 'S' ? "S" : "K") + (t.n & 256 ? "m" : "");
            if (en.find(L'{') == std::wstring::npos) { out(who, 'W', tag, en); continue; }
            // Whatever is filled in: every box, every quarter of an hour of the days it belongs to, dry and wet.
            const bool sky = en.find(L"{moon}") != std::wstring::npos || en.find(L"{comet}") != std::wstring::npos;
            if (sky || en.find(L"{lost}") != std::wstring::npos || en.find(L"{part}") != std::wstring::npos)
                for (int day = t.d0; day <= t.d1; ++day) for (int q = t.h0; q < t.h1; q += sky ? 1 : 24) {
                    x.now.day = day; x.now.second = q * 900.;
                    if (t.owner >= 0 && !at_home(kPerson[t.owner], x.now)) continue;
                    out(who, 'S', tag, x.fill(en, false, 0));
                }
            else for (int b = 0; b < int(x.boxes.size()); ++b) for (float rain : {0.f, .5f}) { x.air.rain = rain; out(who, 'S', tag, x.fill(en, false, b)); }
            x.air.rain = 0;
        }
        if (t.owner == RING_BACK) for (const auto& p : {960109, 960199, 960147, 960377}) if (const int k = find(p); k >= 0) for (int q = 0; q < (t.n & 255); ++q) if (kTurn[t.first + q].who != 'L') out(kPerson[k].voice, 'W', "back" + std::to_string(p), kTurn[t.first + q].en);
    }
    // The services: every stage of each, at every hour of a year, with every box behind them.
    const auto take = [&](Call& c, char kind, const std::string& tag) {
        for (const auto& s : c.todo_) if (s.kind == 'K' || s.kind == 'L' || s.kind == 'S') out(s.voice, s.kind == 'L' && kind == 'P' ? 'S' : kind, tag + (s.kind == 'L' ? "L" : ""), s.en);
    };
    const auto run = [&](int number, int stage, const char* keys, char kind, const std::string& tag, int line = 0) {
        Call c; c.state_ = Call::Talking; c.number_ = number; c.stage_ = stage; c.extra_ = keys; c.line_ = line;
        const Saved keep = x.s;
        c.service(x); take(c, kind, tag);
        x.s = keep;
    };
    x.now.day = 100; x.now.second = 43200;
    for (int k = 0; k < 4320; ++k) { x.now.second = k * 10.; if (k % 7 < 2 || k < 720) run(SPEAKING_CLOCK, 0, "", 'P', "clock"); }
    x.now.second = 43200;
    run(OPERATOR, 0, "", 'W', "operator");
    { Call c; c.state_ = Call::Talking; c.number_ = OPERATOR; c.stage_ = 1; c.age_ = 30; c.service(x); take(c, 'W', "operator"); }
    for (int h = 0; h < 24; ++h) for (int p = -1; p < kPersons; ++p) for (int m = 0; m < 60; m += 4) { x.now.second = h * 3600. + m * 60; run(OPERATOR, 1, p < 0 ? "960999" : std::to_string(kPerson[p].number).c_str(), 'W', "operator"); }
    for (int d = 0; d < 365; ++d) { x.now.day = d; run(FAULTS, 0, "", 'S', "faults"); }
    for (int b = 0; b < int(x.boxes.size()); ++b) out(kFaults, 'S', "faults", L"The box on " + widen(x.box_street(b)) + L".");
    run(ENQUIRIES, 0, "", 'W', "enquiries"); run(EMERGENCY, 0, "", 'W', "emergency");
    x.s.last_number[0] = 0; run(LAST_CALLER, 0, "", 'W', "1471");
    std::vector<int> numbers;
    for (int p = 0; p < kPersons; ++p) numbers.push_back(kPerson[p].number);
    for (int b = 0; b < int(x.boxes.size()); ++b) numbers.push_back(kBoxNumber + b);
    numbers.push_back(kOwnNumber);
    for (size_t i = 0; i < numbers.size() || i < 1440; ++i) {
        x.now.day = 100; x.s.last_number[0] = numbers[i % numbers.size()]; x.s.last_when[0] = (i % 2 ? 100 : 99) * 1440 + int(i * 7 % 1440);
        run(LAST_CALLER, 0, "", 'P', "1471");
    }
    for (int d = 0; d < 365; d += 3) for (int q = 0; q < 96; q += 2) for (float rain : {0.f, .9f}) { x.now.day = d; x.now.second = q * 900.; x.air.rain = rain; run(FERRY, 0, "", 'S', "ferry"); }
    for (int d = 0; d < 365; ++d) for (int w = 0; w < 9; ++w) {
        x.now.day = d; x.now.second = 43200; x.air = Air();
        (w == 1 ? x.air.rain = .9f : w == 2 ? x.air.rain = .3f : w == 3 ? x.air.snow = .5f : w == 4 ? x.air.wind = .8f : w == 5 ? x.air.fog = .8f : w == 6 ? x.air.cover = .8f : w == 7 ? x.air.wet = .8f : w == 8 ? x.air.cloud = .9f : x.air.rain) += 0;
        run(WEATHER, 0, "", 'S', "weather"); run(PICTURES, 0, "", 'S', "pictures");
    }
    x.air = Air(); x.now.day = 100;
    run(BUREAU, 0, "", 'W', "bureau"); run(BUREAU, 1, "2", 'W', "bureau"); run(BUREAU, 60, "", 'W', "bureau"); run(BUREAU, 1, "1", 'S', "bureau");
    for (int n = 0; n < 60; ++n) for (int st : {2, 3}) for (int w = 1; w < kPageTexts; ++w) { x.s.page[0] = {uint8_t(w), uint8_t(st), int16_t(n + 12), 0}; run(BUREAU, 1, "1", 'S', "bureau"); }
    x.s.page[0] = Page();
    run(kOwnNumber, 0, "", 'W', "own"); run(kOwnNumber, 1, "7", 'W', "own");
    for (int m = 0; m < 1440; ++m) out(kRecorded, 'P', "stamp", clock_words(m / 60, m % 60) + L".");
    // A box somebody answers in the street, and what she leaves on a machine.
    for (int b = 0; b < int(x.boxes.size()); ++b) for (int t = 0; t < 400; ++t) {
        x.now.day = t; Call c; c.state_ = Call::Ringing; c.number_ = kBoxNumber + b; c.line_ = (b + 1) % int(x.boxes.size()); c.connect(x); take(c, 'S', "passer");
    }
    for (int b = 0; b <= int(x.boxes.size()); ++b) {
        Call c; c.state_ = Call::Ringing; c.number_ = 960109; c.person_ = find(960109); c.machine_ = true; c.line_ = b < int(x.boxes.size()) ? b : kOwnLine; c.connect(x);
        for (const auto& s : c.todo_) if (s.kind == 'L') out(s.voice, 'S', "message", s.en);
    }
    for (const wchar_t* t : {L"Please insert ten pence, or a phonecard. Not a button.", L"All lines out of Kingsmere are engaged. There are two.", L"The number you have dialled has not been recognised. Nor have you."}) out(kRecorded, 'W', "network", t);
}

// ---- the radio
static void radio() {
    using namespace tape;
    const auto host_of = [](int show) { return int(kShow[show].voice); };
    const std::vector<int> all{0, 1, 2, 3, 4};
    for (int i = 0; i < kRows; ++i) {
        const Row& q = kRow[i];
        static const char* const kinds[] = {"open", "sign", "talk", "sky", "road", "ad"};
        const std::string tag = std::string("radio/") + (q.show == kAny ? "any" : std::to_string(q.show)) + "/" + kinds[q.kind] + "/" + std::to_string(i);
        if (q.voice >= 0) out(kHost[q.voice].v, 'W', tag, q.en);
        else if (q.show != kAny) out(kHost[host_of(q.show)].v, 'W', tag, q.en);
        else for (int h : all) out(kHost[h].v, 'W', tag, q.en);
        if (q.show < kAny && kShow[q.show].from == 0) out(kHost[4].v, 'W', tag, q.en);         // that week, whoever's hour it is
    }
    std::vector<std::wstring> streets{L"The A37", L"The river"};
    for (int i = 0; i < city::kStreets; ++i) streets.push_back(widen(city::kStreet[i].name));
    for (int h : all) {
        for (const auto& s : streets) out(kHost[h].v, 'S', "street", s + L".");
        const auto fill = [](std::wstring t) { if (const size_t i = t.find(L"{s}. "); i != std::wstring::npos) t.erase(i, 5); return t; };
        for (const auto& q : kJam) out(kHost[h].v, std::wstring(q.en).find(L"{s}") != std::wstring::npos ? 'S' : 'W', "jam", fill(q.en));
        for (const auto& q : kWish) out(kHost[h].v, 'W', "wish", q.en);
        for (const auto& q : kChoose) out(kHost[h].v, 'W', "choose", q.en);
        // What happened in the town (kingsmere(), news).
        exchange::Exchange x;
        for (int e = 1; e < int(exchange::Event::kCount); ++e) {
            Ctx c; c.day = 100; c.told = unsigned(e) << 1 | 1u << 8;
            for (int hour = 0; hour < 24; ++hour) for (int day = 100; day < 107; ++day) {
                c.day = day; c.hour = hour;
                if (kShow[show_at(day, hour)].voice != h) continue;
                Programme p; double into = 0;
                for (int block = 0; block < 4; ++block) for (double t = 0; t < 100; t += 2) {
                    const Piece& q = p.at(x, KINGSMERE, block * kBlock + t, c, into);
                    if (q.kind == Piece::Speech && q.host == h && q.en.find(widen(city::kStreet[0].name)) != std::wstring::npos) out(q.voice, 'S', "event", q.en);
                    else if (q.kind == Piece::Speech && q.host == h) out(q.voice, 'W', "event", q.en);
                }
                break;
            }
        }
        { Ctx c; c.told = 1; for (int hour = 0; hour < 24; ++hour) for (int day = 100; day < 107; ++day) { c.day = day; c.hour = hour; if (kShow[show_at(day, hour)].voice != h) continue; Programme p; double into; for (double t = 0; t < 100; t += 2) { const Piece& q = p.at(x, KINGSMERE, t, c, into); if (q.kind == Piece::Speech && q.host == h) out(q.voice, 'W', "event", q.en); } } }
    }
    for (int a = 0; a + 1 < int(sizeof kArea / sizeof *kArea); a += 2) out(kHost[4].v, 'S', "ships", std::wstring(kArea[a].en) + L", " + kArea[a + 1].en + L".");
    for (const auto& d : kShips) if (d.kind == 1) for (const auto& w : kShips) if (w.kind == 0) { std::wstring b = std::wstring(d.en) + L", " + w.en + L"."; b[0] = wchar_t(towupper(b[0])); out(kHost[4].v, 'S', "ships", b); }
    for (const auto& e : kShips) if (e.kind == 2) out(kHost[4].v, 'W', "ships", e.en);
    // Undertow, Derek's tape, Mr Pell's tape.
    exchange::Exchange x;
    for (const auto& q : kUnder) out(kSkipper, 'W', "undertow", q.en);
    out(kSkipper, 'W', "undertow", L"Undertow, nine o'clock. This came to us behind a telephone directory. We haven't touched it.");
    out(kSkipper, 'W', "undertow", L"That was somebody. Bring us another.");
    for (int s : {int(DEREK), int(PELL)}) { Programme p; Ctx c; double into; for (double t = 0; t < 60; t += .5) { const Piece& q = p.at(x, s, t, c, into); if (q.kind == Piece::Speech) out(q.voice, 'W', "tape", q.en); } }
}

// ---- the television, and what she has done (exploits.txt), as the newsreaders and the hosts say it
struct FameRow { uint8_t chapter, kind, sort, step; const wchar_t *en, *ko; };
static const FameRow kFame[] = {
#define FAME_ROWS
#include "../src/fame_words.inl"
#undef FAME_ROWS
};
static void television(exchange::Exchange& x) {
    const Voice v1 = teletext::tv_voice(1), v3 = teletext::tv_voice(3);
    for (int day = 0; day < 365; ++day) for (int e = 0; e < int(exchange::Event::kCount); ++e) {
        x.s = exchange::fresh(); x.now.day = day; x.now.second = 72000;
        if (e) x.happened(exchange::Event(e), 0);
        if (e && day % 60) continue;
        for (int i = 0; i < 12; ++i) for (int ch : {1, 3}) { const std::string s = teletext::tv_line(x, ch, i); out(ch == 1 ? v1 : v3, 'W', "tv" + std::to_string(ch), exchange::widen(s)); }
    }
    for (int i = 0; i < 400; ++i) for (int ch : {2, 5}) out(teletext::tv_voice(ch), 'W', "tv" + std::to_string(ch), exchange::widen(teletext::tv_line(x, ch, i)));
    std::map<int, bool> bulletin;
    for (const auto& r : kFame) if (r.kind == 6) bulletin[r.chapter] = true;
    std::set<int> stood;
    for (const auto& r : kFame) {
        if (r.kind == 7) for (int h = 0; h < 5; ++h) out(tape::kHost[h].v, 'W', "fame" + std::to_string(r.chapter), r.en);
        if (r.kind != 6 && !(r.kind == 4 && !bulletin[r.chapter] && stood.insert(r.chapter).second)) continue;
        const std::wstring t = r.en;                                 // as city_fame.cpp cuts it, a sentence of forty letters at a time
        for (size_t i = 0; i < t.size();) {
            size_t k = i;
            do { k = t.find_first_of(L".?!", k); if (k == std::wstring::npos) { k = t.size(); break; } ++k; while (k < t.size() && (t[k] == L'"' || t[k] == L'\'' || t[k] == L'.')) ++k; } while (k < t.size() && k - i < 40);
            for (const auto& v : {v1, v3}) out(v, 'W', "fametv" + std::to_string(r.chapter), t.substr(i, k - i));
            i = k;
            while (i < t.size() && t[i] == L' ') ++i;
        }
    }
}
struct YearRow { const char* key; float hz, size, pace; const wchar_t *who, *who_ko, *en, *ko; };
static const YearRow kYear[] = {
#include "../src/year_words.inl"
};
int main(int n, char** a) {
    if (n < 2) return 2;
    std::string why;
    const std::string p = a[1];
    if (!city::g_file.load(std::wstring(p.begin(), p.end()).c_str(), why)) { fprintf(stderr, "%s: %s\n", a[1], why.c_str()); return 1; }
    exchange::Exchange x;
    std::vector<exchange::Exchange::Box> b;
    for (const auto& q : places::find().box) b.push_back({float(q.x / 1024), float(q.z / 1024)});
    x.place_boxes(b);
    fprintf(stderr, "%zu boxes\n", b.size());
    telephones(x); radio(); television(x);
    for (const auto& r : kYear) if (r.hz > 0) out({r.hz, r.size, r.pace, 1}, 'W', std::string("year/") + r.key, r.en);
    return 0;
}
