// See citytape.h.
#include "citytape.h"
#include "city_roads.h"
#include "fame_hooks.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwctype>

#include "almanac.h"
#include "year_air.h"

namespace trmod { namespace tape {
namespace {
using exchange::Cut;
using exchange::Event;
using exchange::Side;
struct Line { const wchar_t *en, *ko; };
const Voice kSkipper{102, 1.10f, 1.04f, 1.05f},
    kPell{104, 1.09f, .88f, .9f}, kDorothy{214, .96f, 1.0f, .45f}, kDerek{132, 1.02f, 1.12f, .7f};
uint32_t mix(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16); }

const Line kUnder[] = {{L"Undertow. From a roof. I'm not saying which.",
                           L"\uc5b8\ub354\ud1a0. \uc5b4\ub290 \uc9c0\ubd95 \uc704\uc5d0\uc11c. "
                           L"\uc5b4\ub514\uc778\uc9c0\ub294 \ub9d0 \uc548 \ud569\ub2c8\ub2e4."},
    {L"This is Undertow. If the van goes past your window, flash your lights twice.",
        L"\uc5b8\ub354\ud1a0\uc785\ub2c8\ub2e4. \ub2e8\uc18d \ucc28\uac00 \ucc3d\ubc16\uc744 \uc9c0\ub098\uac00\uba74 "
        L"\ubd88\uc744 \ub450 \ubc88 \uae5c\ube61\uc5ec \uc8fc\uc138\uc694."},
    {L"Undertow. We've one microphone and it's a headphone.",
        L"\uc5b8\ub354\ud1a0. \ub9c8\uc774\ud06c\uac00 \ud558\ub098 \uc788\ub294\ub370, \uc6d0\ub798\ub294 "
        L"\ud5e4\ub4dc\ud3f0\uc785\ub2c8\ub2e4."},
    {L"You're under. Stay there.", L"\uc544\ub798\ucabd\uc785\ub2c8\ub2e4. \uadf8\ub300\ub85c \uc788\uc5b4\uc694."},
    {L"That's all the electricity. No, it's back. Undertow.",
        L"\uc804\uae30\uac00 \ub2e4 \ub5a8\uc5b4\uc84c\ub124\uc694. \uc544, \ub3cc\uc544\uc654\ub2e4. "
        L"\uc5b8\ub354\ud1a0."}};

// ---- Radio Kingsmere, out of laras_home/city/radio.txt
struct Host { Voice v; const wchar_t *en, *ko; };
const Host kHost[] = {
#define RADIO_VOICES
#include "radio_words.inl"
#undef RADIO_VOICES
};
struct ShowRow { uint8_t days, from, to, voice; const wchar_t *en, *ko; };
const ShowRow kShow[] = {
#define RADIO_SHOWS
#include "radio_words.inl"
#undef RADIO_SHOWS
};
constexpr int kAny = int(sizeof kShow / sizeof *kShow) - 1;          // `any` is the last
enum RowKind : uint8_t { Open, Sign, Talk, Sky, RoadLine, Ad };
struct Row { uint8_t show, kind; int16_t first, last; uint8_t days, air, from, to; int8_t voice; const wchar_t *en, *ko; uint8_t more; };
const Row kRow[] = {
#define RADIO_ROWS
#include "radio_words.inl"
#undef RADIO_ROWS
};
constexpr int kRows = int(sizeof kRow / sizeof *kRow);
const Line kArea[] = {
#define RADIO_AREAS
#include "radio_words.inl"
#undef RADIO_AREAS
};
struct ShipRow { uint8_t kind; char what; const wchar_t *en, *ko; };
const ShipRow kShips[] = {
#define RADIO_SHIPS
#include "radio_words.inl"
#undef RADIO_SHIPS
};
const Line kJam[] = {                                     // by Road, from Queue on, two of each
#define RADIO_JAMS
#include "radio_words.inl"
#undef RADIO_JAMS
};
const Line kWish[] = {                                    // before each of the six records, then three for after (radio.txt)
#define RADIO_WISHES
#include "radio_words.inl"
#undef RADIO_WISHES
};
const Line kChoose[] = {                                  // three before any of them, three after (press.txt)
#define PRESS_CHOOSE
#include "press_words.inl"
#undef PRESS_CHOOSE
};
struct StreetName { const char* en; const wchar_t* ko; };
const StreetName kStreetKo[] = {
#define RADIO_STREETS
#include "radio_words.inl"
#undef RADIO_STREETS
};
int week_of(int day) { return year::holiday(day) ? 6 : almanac::date(day).weekday; }         // a bank holiday is a Sunday
int show_at(int day, int hour) {
    const int w = week_of(day);
    for (int i = 0; i < kAny; ++i) if (kShow[i].days >> w & 1 && hour >= kShow[i].from && hour < kShow[i].to) return i;
    return 0;
}
// The day's weather in the table's words; what falls is what falls on her.
unsigned air_of(const Ctx& c) {
    const int day = c.day % 365;
    const auto a = year::air(day, float(c.hour) + .5f);
    unsigned m = 0;
    if (a.snow > .04f) m |= 2;
    if (c.rain && !(m & 2)) m |= 1;
    if (a.fog > .25f) m |= 4;
    if (a.wind > .62f) m |= 8;
    if (a.warm > 24) m |= 16;
    if (a.warm < 3) m |= 32;
    if (!(m & 11)) m |= 64;
    if (year::school(day)) m |= 128;
    return m;
}
void add(std::vector<Piece>& l, Piece::Kind k, int id, double length) {
    Piece p;
    p.kind = k; p.id = id; p.length = length;
    p.from = l.empty() ? 0 : l.back().from + l.back().length;
    l.push_back(p);
}
void speak(std::vector<Piece>& l, const Voice& v, const std::wstring& en, const std::wstring& ko) {
    add(l, Piece::Speech, 0, exchange::seconds_of(v, en) + .5);
    l.back().en = en; l.back().ko = ko; l.back().voice = v;
}
template <size_t N> const Line& one(const Line (&list)[N], uint32_t r) { return list[r % N]; }
std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }
}

const char* call_sign(int s) {
    static const char* const n[] = {"--------", "KINGSMRE", "UNDERTOW", "MIC     ", "LINE    ", "TAPE    ", "TAPE    "};
    return n[s >= 0 && s < kStations ? s : 0];
}
bool on_now(int s, int hour) { return s == KINGSMERE || (s == UNDERTOW && (hour >= 21 || hour < 3)); }
namespace {
Ctx fresh(const Exchange& x) {
    Ctx c;
    c.day = x.now.day; c.hour = x.now.hour(); c.rain = x.air.rain > .15f;
    const auto roads = unsigned(x.air.road & 15) << 16 | unsigned(x.air.road_street) << 20;
    // The newest thing worth saying, if it is of today: what, and where.
    const int now = x.now.stamp();
    if (const auto* r = x.latest(Event::Request))
        if (now - r->when < 90 && now >= r->when) {
            c.told = 1u | unsigned(r->a + 1) << 8 | roads;
            return c;
        }
    for (const auto& e : x.s.event) {
        if (!e.what || now - e.when > 600 || now < e.when || e.what == uint8_t(Event::Request) ||
            e.what == uint8_t(Event::FirstCall))
            continue;
        c.told = unsigned(e.what) << 1 | unsigned(e.a + 1 & 255) << 8;
        break;
    }
    c.told |= roads;
    return c;
}
}
// All radios say the same, whenever they were switched on: what counts is what the presenter knew when these three minutes began. Only
// something that has just happened in the town may still come in, before he gets to it.
Ctx context(const Exchange& x) {
    const Ctx now = fresh(x);
    const long long block = static_cast<long long>(std::floor(x.s.air / kBlock));
    auto& a = x.aired;
    // A day in 24 minutes gives a minute of the town for a second of ours; more than that is a clock somebody has put forward.
    const int stamp = x.now.stamp();
    const bool slept = std::abs(stamp - a.stamp) > (x.s.air - a.air) + 12;
    a.air = x.s.air; a.stamp = stamp;
    if (a.block != block || slept) { a.block = block; a.day = now.day; a.hour = now.hour; a.rain = now.rain; a.told = now.told; }
    else if ((a.told ^ now.told) & 0xFFFFu && x.s.air - double(block) * kBlock < 44) a.told = (a.told & ~0xFFFFu) | (now.told & 0xFFFFu);
    Ctx c;
    c.day = a.day; c.hour = a.hour; c.rain = a.rain; c.told = a.told;
    return c;
}
Show show(int day, int hour) {
    Show o;
    o.number = show_at(day % 365, hour);
    const ShowRow& s = kShow[o.number];
    o.host = s.voice; o.en = s.en; o.ko = s.ko; o.who = kHost[s.voice].en; o.who_ko = kHost[s.voice].ko;
    return o;
}
const wchar_t* street_ko(const char* street) {
    for (const auto& q : kStreetKo) if (!strcmp(q.en, street)) return q.ko;
    return L"";
}
// ---- a record she has picked: a line, a minute of it, a line. way: whose shift, which line before, which after.
namespace {
void wished(std::vector<Piece>& l, int record, unsigned way) {
    const int host = int(way & 7) % kHosts;
    const auto say = [&](const Line& w) { speak(l, kHost[host].v, w.en, w.ko); l.back().host = host; };
    const unsigned before = way >> 3 & 3, after = (way >> 5 & 7) % 6;
    say(before < 3 ? kChoose[before] : kWish[record % 6]);
    add(l, Piece::Music, record % 6, 62);
    say(after < 3 ? kChoose[3 + after] : kWish[3 + after]);
}
}
bool wished_now(const Exchange& x) { return x.wish.record >= 0 && x.s.air >= x.wish.from && x.s.air < x.wish.from + wish_length(x.wish.record, x.wish.way); }
double wish_length(int record, unsigned way) {
    std::vector<Piece> l;
    wished(l, record, way);
    return l.back().from + l.back().length;
}
bool wish(Exchange& x, int record) {
    if (record < 0 || record > 5) return false;
    if (x.wish.record >= 0 && x.s.air < x.wish.from + wish_length(x.wish.record, x.wish.way)) return false;
    const Ctx c = context(x);
    static Programme p;                                    // where the sentence now said ends
    double into = 0;
    x.wish.record = -1;
    const Piece& q = p.at(x, KINGSMERE, x.s.air, c, into);
    const double rest = q.kind == Piece::Speech || q.kind == Piece::Jingle ? q.length - into : 1.2;
    x.wish.way = unsigned(show(c.day, c.hour).host) | (mix(uint32_t(x.s.air)) & 31) << 3;
    x.wish.from = x.s.air + (std::max)(.3, rest);
    x.wish.record = record;
    return true;
}
// Three minutes of Radio Kingsmere: its call, the host, a record, what there is to tell, an advertisement, a record, the roads and the sky, the
// last words. Which lines follows from the block and the day alone, so that nothing comes twice before the rest has been said.
void Programme::kingsmere(const Exchange& x, long long block, const Ctx& c) {
    const uint32_t r = mix(uint32_t(block) * 2654435761u + uint32_t(KINGSMERE) * 977u);
    const auto end = [&] { return list_.empty() ? 0. : list_.back().from + list_.back().length; };
    const int day = c.day % 365, no = show_at(day, c.hour);
    const ShowRow& s = kShow[no];
    const bool still = day >= 242 && day <= 248, night = s.from == 0, late = s.from == 22;     // that week the radio played quiet music and said little
    const int v0 = s.voice;
    const unsigned air = air_of(c);
    const auto say = [&](int voice, const std::wstring& en, const std::wstring& ko) {
        speak(list_, kHost[voice].v, en, ko);
        list_.back().host = voice < kHosts ? voice : -1;
        list_.back().advert = voice >= 10;
    };
    const auto fits = [&](const Row& q, int show, int kind) {
        return !q.more && q.show == show && q.kind == kind && day >= q.first && day <= q.last && (q.days >> week_of(day) & 1) && c.hour >= q.from && c.hour < q.to &&
               (!q.air || (q.air & air)) ;
    };
    const auto pick = [&](int show, int kind, uint32_t turn) {      // a row, or -1; one with a date goes first, but not every time if it is there for long
        int all = 0, dated = 0, brief = 0;
        for (const Row& q : kRow) if (fits(q, show, kind)) { ++all; if (q.last - q.first < 364) { ++dated; if (q.last - q.first < 4) ++brief; } }
        const bool only = brief || (dated && turn % 2 == 0);
        const int n = brief ? brief : only ? dated : all;
        if (!n) return -1;
        int k = int(turn / (dated && !brief ? 2u : 1u) % uint32_t(n));
        for (int i = 0; i < kRows; ++i) if (fits(kRow[i], show, kind) && (!only || kRow[i].last - kRow[i].first < (brief ? 4 : 364)) && k-- == 0) return i;
        return -1;
    };
    const auto read = [&](int i) {                                  // the whole of a talk; true if there was one
        if (i < 0) return false;
        do say(kRow[i].voice < 0 ? v0 : kRow[i].voice, kRow[i].en, kRow[i].ko); while (++i < kRows && kRow[i].more);
        return true;
    };
    const uint32_t turn = uint32_t(block) + uint32_t(day) * 7u;
    const auto weather = [&] {
        if (no == 0) {                                              // the ships: two areas a time, by the wind of the day
            const auto a = year::air(day, 12);
            const int force = year::word_of(day).wind;
            const float from = std::atan2(a.from[0], a.from[1]);    // east, north
            const int q = int(std::floor((from + 6.2831853f + .7853982f) / 1.5707963f)) % 4;
            const auto word = [](int kind, auto what) { const ShipRow* best = nullptr; for (const auto& w : kShips) if (w.kind == kind && what(w.what)) best = &w; return best; };
            const auto* w = word(0, [&](char f) { return f <= force; });
            const auto* d = word(1, [&](char f) { return f == "nesw"[q]; });
            const auto* e = word(2, [&](char f) { return f == (a.snow > .03f ? 's' : a.fog > .2f || year::fog(day, 6) > .2f ? 'g' : c.rain || a.rain > .05f ? 'r' : 'f'); });
            const Line &m = kArea[turn % 3 * 2], &n = kArea[turn % 3 * 2 + 1];
            if (w && d) {                                              // two sentences: the places, and then what blows there
                std::wstring blow = std::wstring(d->en) + L", " + w->en + L".";
                blow[0] = wchar_t(towupper(blow[0]));
                say(v0, std::wstring(m.en) + L", " + n.en + L". " + blow, std::wstring(m.ko) + L", " + n.ko + L". " + d->ko + L", " + w->ko + L".");
            }
            if (e) say(v0, e->en, e->ko);
        } else read(pick(kAny, Sky, turn / 2 + r / 77 % 3));
    };
    const auto news = [&] {                                         // what was asked for, what happened; false: nothing
        if (fame::Item n; !night && fame::news(day, float(c.hour) + .5f, fame::OnWireless, unsigned(block % 3), n)) { say(v0, n.en, n.ko); return true; }
        const int what = int(c.told >> 1) & 63, where = int(c.told >> 8 & 255) - 1;
        const char* const at = where >= 0 ? x.street(where) : "";
        const std::wstring box = *at ? widen(at) : L"The river", box_ko = *street_ko(at) ? std::wstring(street_ko(at)) : *at ? box : std::wstring(L"\uac15\uac00");
        const auto is = [&](Event e) { return what == int(e); };
        if (c.told & 1)
            say(v0, L"This is for whoever is standing in a telephone box, from somebody who has met them.",
                L"\uc9c0\uae08 \uacf5\uc911\uc804\ud654 \uc548\uc5d0 \uc11c \uc788\ub294 \ubd84\uaed8, \ubcf8 "
                L"\uc801\uc774 \uc788\ub2e4\ub294 \ubd84\uc774 \ubcf4\ub0b4\ub294 "
                L"\uc2e0\uccad\uace1\uc785\ub2c8\ub2e4.");
        else if (is(Event::BoxRang))
            say(v0, L"If you are missing a call, it was a telephone box. " + box + L". It rang for a good while. We could hear it from here.",
                L"\uc804\ud654\ub97c \ub193\uce58\uc2e0 \ubd84, \uacf5\uc911\uc804\ud654\uc600\uc2b5\ub2c8\ub2e4. " + box_ko + L". \ud55c\ucc38 \uc6b8\ub838\uc5b4\uc694. \uc5ec\uae30\uae4c\uc9c0 \ub4e4\ub838\uc2b5\ub2c8\ub2e4.");
        else if (is(Event::Swim))
            say(v0, L"A woman has been seen swimming in the river. The river is not open.",
                L"\uac15\uc5d0\uc11c \uc218\uc601\ud558\ub294 \uc5ec\uc131\uc774 \ubaa9\uaca9\ub410\uc2b5\ub2c8\ub2e4. "
                L"\uac15\uc740 \uac1c\uc7a5\ud558\uc9c0 \uc54a\uc558\uc2b5\ub2c8\ub2e4.");
        else if (is(Event::Crash))
            say(v0, L"Traffic. " + box + L". Somebody has met a lamp post. The lamp post is comfortable.",
                L"\uad50\ud1b5 \uc815\ubcf4\uc785\ub2c8\ub2e4. " + box_ko + L". \ub204\uad70\uac00 \uac00\ub85c\ub4f1\uc744 \ub9cc\ub0ac\uc2b5\ub2c8\ub2e4. \uac00\ub85c\ub4f1\uc740 \uc548\uc815\uc744 \ucc3e\uc558\uc2b5\ub2c8\ub2e4.");
        else if (is(Event::Knock))
            say(v0, box + L". If you own a bin there, it has gone on ahead of you.", box_ko + L". \uac70\uae30 \uc4f0\ub808\uae30\ud1b5 \ub450\uc2e0 \ubd84, \ud1b5\uc774 \uba3c\uc800 \uac14\uc2b5\ub2c8\ub2e4.");
        else if (is(Event::Speeding))
            say(v0, box + L". To the motorist: we all heard you. The hat was found.", box_ko + L". \uac70\uae30 \uc6b4\uc804\uc790\ubd84, \ub2e4\ub4e4 \ub4e4\uc5c8\uc2b5\ub2c8\ub2e4. \ubaa8\uc790\ub294 \ucc3e\uc558\uc2b5\ub2c8\ub2e4.");
        else if (is(Event::Shots))
            say(v0, box + L". The bangs were a car. We are saying it was a car.", box_ko + L". \ud3ed\uc74c\uc740 \uc790\ub3d9\ucc28\uc600\uc2b5\ub2c8\ub2e4. \uc790\ub3d9\ucc28\uc600\ub358 \uac78\ub85c \ud558\uaca0\uc2b5\ub2c8\ub2e4.");
        else if (is(Event::TapePlayed))
            say(v0, L"We are aware of another station. We thought the pauses were very good.",
                L"\ub2e4\ub978 \ubc29\uc1a1\uad6d\uc774 \uc788\ub2e4\ub294 \uac74 \uc54c\uace0 "
                L"\uc788\uc2b5\ub2c8\ub2e4. \uc26c\ub294 \ubd80\ubd84\uc774 \uc544\uc8fc \uc88b\ub354\uad70\uc694.");
        else return false;
        return true;
    };
    const auto roads = [&] {
        const int kind = int(c.told >> 16 & 15), where = int(c.told >> 20 & 255) - 1;
        const char* const at = where == roadnews::kCountry ? "The A37" : where >= 0 ? x.street(where) : "";
        if (kind > Clear && kind < kRoads && (*at || kind == BridgeUp || kind == LateBus || kind == Ice)) {
            const Line& q = kJam[(kind - 1) * 2 + int(block & 1)];
            const auto put = [](std::wstring t, const std::wstring& name) { for (size_t i = 0; (i = t.find(L"{s}", i)) != std::wstring::npos; i += name.size()) t.replace(i, 3, name); return t; };
            say(v0, put(q.en, widen(at)), put(q.ko, where == roadnews::kCountry ? std::wstring(L"A37 \ub3c4\ub85c") : *street_ko(at) ? std::wstring(street_ko(at)) : widen(at)));
        } else read(pick(kAny, RoadLine, turn / 3 + 1));
    };
    const auto ads = [&](int n) {
        for (int k = 0; k < n; ++k) {
            const int i = pick(kAny, Ad, turn * 3 + uint32_t(k) * 17u);
            if (i < 0) break;
            if (!k) add(list_, Piece::Jingle, 1 + int(r / 5 % 3), 1.7);
            read(i);
        }
    };
    if (still || night) {                                           // nobody says much
        int calm = 0;                                               // the show of the small hours
        while (calm < kAny && kShow[calm].from) ++calm;
        const Row* a = nullptr;
        for (const Row& q : kRow) if (q.show == calm && q.kind == Open) a = &q;
        if (!still) add(list_, Piece::Jingle, 4, 3.4);
        if (a) say(still ? 4 : v0, a->en, a->ko);
        const int first = 4 + int(r / 7 % 2);
        add(list_, Piece::Music, first, 74);
        if (still && !night) for (int i = 0; i < kRows; ++i) if (fits(kRow[i], no, Talk) && kRow[i].last - kRow[i].first < 8) { read(i); break; }
        add(list_, Piece::Music, 9 - first, 10);
        list_.back().length = kBlock - list_.back().from;
        return;
    }
    const bool yule = day >= almanac::day_of(12, 1) && day <= almanac::day_of(12, 26) && r / 11 % 2;
    const int first = late ? 4 + int(r / 7 % 2) : yule ? 9 + int(r / 7 % 3) : int(r / 7 % 6),
              second = late ? 9 - first : first >= 9 ? int(r / 41 % 6) : (first + 1 + int(r / 41 % 5)) % 6;
    const bool rush = no && ((c.hour >= 7 && c.hour < 9) || (c.hour >= 16 && c.hour < 18)), jam = (c.told >> 16 & 15) != 0;
    const bool turned = r / 1013 % 2 != 0;                          // now and then the talk comes before the first record
    add(list_, Piece::Jingle, late ? 4 : 0, 3.4);
    read(pick(no, Open, turn));
    if (!turned) add(list_, Piece::Music, first, late ? 52 : 36);
    if (!news()) {
        const int day_s = pick(kAny, Talk, turn / 2);                // what belongs to a day whoever is on
        read(day_s >= 0 && turn % 2 == 0 ? day_s : pick(no, Talk, turn));
    }
    if (late) { weather(); }
    else {
        if (turned) add(list_, Piece::Music, first, 36);
        ads(end() < 88 ? 2 : 1);
        if ((rush || jam || r / 19 % 2) && no) { roads(); if (rush || end() < 104) weather(); } else weather();
        if (!no) read(pick(no, Talk, turn + 3));
    }
    const int bye = pick(no, Sign, turn / 2);
    const double tail = bye < 0 ? 0 : exchange::seconds_of(kHost[v0].v, kRow[bye].en) + .5;
    const bool over = !late && r / 1009 % 3 != 0;                   // he talks over the end of it, two times in three
    add(list_, Piece::Music, second | (over ? 256 : 0), (std::max)(14., kBlock - end() - tail));
    if (bye >= 0) say(v0, kRow[bye].en, kRow[bye].ko);
}
// Three minutes of a station. Everything comes from the arguments, so the same three minutes come out again for a tape.
void Programme::lay(const Exchange& x, int station, long long block, const Ctx& c) {
    list_.clear();
    const uint32_t r = mix(uint32_t(block) * 2654435761u + uint32_t(station) * 977u);
    const auto end = [&] { return list_.empty() ? 0. : list_.back().from + list_.back().length; };
    if (station == KINGSMERE) { kingsmere(x, block, c); return; }
    if (station >= WISH) { wished(list_, station - WISH, c.told); return; }
    if (station == UNDERTOW) {
        if (!on_now(station, c.hour)) { add(list_, Piece::Carrier, 0, kBlock); return; }
        const Line &a = one(kUnder, r), &b = one(kUnder, r / 5 + 1);
        add(list_, Piece::Carrier, 1, 1.2);
        speak(list_, kSkipper, a.en, a.ko);
        add(list_, Piece::Music, 6 + int(r / 13 % 3), 84);
        speak(list_, kSkipper, b.en, b.ko);
        add(list_, Piece::Music, 6 + int(r / 13 + 1) % 3, kBlock - end());
        return;
    }
    if (station == DEREK) {                                          // the very end of his second side
        speak(list_, kDerek,
            L"Right. This is the number. I'm not going to say it. I'm going to hold it up to the thing.",
            L"\uc88b\uc544. \uc774\uac8c \uadf8 \ubc88\ud638\uc57c. \ub9d0\ub85c\ub294 \uc548 \ud574. \uc774\uac78 "
            L"\uae30\uacc4\uc5d0 \ub300\uace0 \ub4e4\ub824\uc904\uac8c.");
        add(list_, Piece::Tones, 0, 6 * .28 + 1.);
        list_.back().en = L"960377";
        speak(list_, kDerek, L"There. Now nobody knows it. Not even me.",
            L"\ub410\ub2e4. \uc774\uc81c \uc544\ubb34\ub3c4 \ubab0\ub77c. \ub098\ub3c4.");
        add(list_, Piece::Quiet, 0, kBlock);
        return;
    }
    if (station == PELL) {
        speak(list_, kPell, L"Testing. Testing. It's the fourth of June. Dorothy, say something.",
            L"\uc2dc\ud5d8 \uc911. \uc2dc\ud5d8 \uc911. \uc624\ub298\uc740 6\uc6d4 4\uc77c. \ub3c4\ub7ec\uc2dc, "
            L"\ubb50\ub77c\uace0 \ub9d0\ud574 \ubd10\uc694.");
        speak(list_, kDorothy, L"I'm doing the potatoes, Harold.",
            L"\uac10\uc790 \uae4e\uace0 \uc788\uc5b4\uc694, \ud574\ub7f4\ub4dc.");
        speak(list_, kPell, L"She's doing the potatoes. ... It's a very good microphone. You can hear the potatoes.",
            L"\uac10\uc790\ub97c \uae4e\uace0 \uc788\ub2f5\ub2c8\ub2e4. ... \ub9c8\uc774\ud06c\uac00 \uc544\uc8fc "
            L"\uc88b\uc544\uc694. \uac10\uc790 \uc18c\ub9ac\ub3c4 \ub4e4\ub9bd\ub2c8\ub2e4.");
        speak(list_, kDorothy, L"Is it still on?", L"\uc544\uc9c1 \ucf1c\uc838 \uc788\uc5b4\uc694?");
        speak(list_, kPell, L"I thought we'd keep it.", L"\ub0a8\uaca8 \ub450\ub824\uace0\uc694.");
        add(list_, Piece::Quiet, 0, kBlock);
        return;
    }
    add(list_, station == STREET ? Piece::Outside : Piece::Quiet,
        c.rain                       ? 1
        : c.hour < 6 || c.hour >= 22 ? 2
                                     : 0,
        kBlock);
}
const Piece& Programme::at(const Exchange& x, int station, double air, const Ctx& c, double& into) {
    static const Piece none;
    into = 0;
    if (station <= HISS || (station >= kStations && (station < WISH || station > WISH + 5)) || air < 0) return none;
    // The night her own tape is played: Undertow says two words, and then it runs.
    const double from = x.s.tape_air;
    if (station == UNDERTOW && from > 0 && x.s.keep_books && depth_ < 2) {
        const Side& s = x.s.side[x.s.keep_books - 1];
        const double lead = 8, length = used_length(s) - kLeader, t = air - from;
        if (t >= 0 && t < lead + length + 7) {
            if (t < lead || t >= lead + length) {
                const long long k = t < lead ? -100 : -101;
                if (key_ != k) {
                    key_ = k;
                    list_.clear();
                    if (t < lead)
                        speak(list_, kSkipper,
                            L"Undertow, nine o'clock. This came to us behind a telephone directory. We haven't touched "
                            L"it.",
                            L"\uc5b8\ub354\ud1a0, \uc544\ud649 \uc2dc\uc785\ub2c8\ub2e4. "
                            L"\uc804\ud654\ubc88\ud638\ubd80 \ub4a4\ub85c \uc628 \ud14c\uc774\ud504\uc608\uc694. "
                            L"\uc190\ub300\uc9c0 \uc54a\uc558\uc2b5\ub2c8\ub2e4.");
                    else
                        speak(list_, kSkipper, L"That was somebody. Bring us another.",
                            L"\ub204\uad70\uac00\uc758 \ud14c\uc774\ud504\uc600\uc2b5\ub2c8\ub2e4. \ub610 "
                            L"\uac00\uc838\uc640\uc694.");
                    add(list_, Piece::Carrier, 1, 30);
                }
                into = t < lead ? t : t - lead - length;
                for (const Piece& p : list_) if (into < p.from + p.length) { into -= p.from; return p; }
                return list_.back();
            }
            const double at = kLeader + t - lead;
            for (int i = 0; i < s.used; ++i) {
                const Cut& q = s.cut[i];
                if (at < q.at || at >= double(q.at) + q.length) continue;
                if (!inner_) { inner_ = new Programme; inner_->depth_ = depth_ + 1; }
                Ctx d;
                d.day = q.day; d.hour = q.hour & 63; d.rain = (q.hour & 128) != 0; d.told = q.told;
                return inner_->at(x, q.station, q.air + (at - q.at), d, into);
            }
            into = at;
            return none;
        }
    }
    unsigned way = c.told;
    if (station == KINGSMERE && !depth_ && std::fabs(air - x.s.air) < 1 && wished_now(x)) {
        station = WISH + x.wish.record;
        air -= x.wish.from;
        way = x.wish.way;
    }
    if (station >= WISH) {                                           // on a tape: air counts from its first word
        const long long k = -1000 - (station - WISH) * 256 - long(way & 255);
        if (k != key_) { key_ = k; list_.clear(); wished(list_, station - WISH, way); }
        into = air;
        for (const Piece& p : list_) if (into < p.from + p.length) { into -= p.from; return p; }
        return none;
    }
    const long long block = static_cast<long long>(std::floor(air / kBlock));
    const long long k = (block * 8 + station) * 65536 + (c.hour * 2 + int(c.rain)) * 1024 +
                        ((c.told * 2654435761u) >> 22) + (static_cast<long long>(c.day) << 46);
    if (k != key_) { key_ = k; lay(x, station, block, c); }
    into = air - double(block) * kBlock;
    for (const Piece& p : list_) if (into < p.from + p.length) { into -= p.from; return p; }
    if (list_.empty()) return none;
    into -= list_.back().from;
    return list_.back();
}

// ---------------------------------------------------------------------------------------------------- the recorder
double used_length(const Side& s) {
    double e = kLeader;
    for (int i = 0; i < s.used; ++i) e = (std::max)(e, double(s.cut[i].at) + s.cut[i].length);
    return e;
}
Side* side_in(Exchange& x) { return x.s.deck ? &x.s.side[(x.s.deck - 1) * 2 + x.s.deck_side] : nullptr; }
bool guarded(const Exchange& x, int side) { return side >= 0 && side < exchange::kSides && !x.s.side[side].blank; }
void cover_tab(Exchange& x, int side) { if (side >= 0 && side < exchange::kSides) x.s.side[side].blank = 1; }
void stock(Exchange& x) {
    Side* s = x.s.side;
    const auto put = [](Side& d, int station, float at, float length, double air, int day, int hour) {
        Cut& c = d.cut[d.used++];
        c.station = uint8_t(station);
        c.hour = uint8_t(hour);
        c.day = int16_t(day);
        c.at = at;
        c.length = length;
        c.air = air;
        c.told = 0;
    };
    const bool first = !s[0].used && s[0].blank;
    if (first) { put(s[0], PELL, 5, 40, 0, 154, 18); s[0].blank = 0; s[1].blank = 0; s[0].label = s[1].label = 1; }
    if (!s[2].used && !s[3].used) {
        put(s[2], KINGSMERE, 5, 175, 180 * 41, 60, 15);
        put(s[2], KINGSMERE, 186, 100, 180 * 57, 62, 16);
        put(s[3], UNDERTOW, 5, 172, 180 * 23, 61, 22);
        put(s[3], DEREK, 244, 24, 0, 61, 23);
        s[2].label = 2; s[3].label = 3;
        x.s.reserve[7 + 2] = 86000;    // he stopped it a little before the end of the second side
    }
    if (first) { x.s.deck = 1; x.s.deck_side = 0; x.s.deck_at = 0; }
}
std::wstring label(const Exchange& x, int side) {
    static const wchar_t* const n[] = {L"", L"KEEP. H.P.", L"MIXED (D.)", L"SIDE B - PRIVATE"};
    const Side& s = x.s.side[side];
    if (s.label && s.label < 4) return n[s.label];
    if (!s.used) return L"";
    bool r = false, u = false, m = false;
    for (int i = 0; i < s.used; ++i) {
        r |= s.cut[i].station == KINGSMERE || s.cut[i].station >= WISH;
        u |= s.cut[i].station == UNDERTOW;
        m |= s.cut[i].station == STREET;
    }
    std::wstring t = r && u ? L"both stations"
                     : u    ? L"Undertow"
                     : r    ? L"off the radio"
                     : m    ? L"the street"
                            : L"a telephone";
    if (m && (r || u)) t += L" + street";
    const auto d = almanac::date(s.cut[0].day);
    return t + L" " + std::to_wstring(d.day) + L"/" + std::to_wstring(d.month);
}
std::vector<std::wstring> contents(const Exchange& x, int side) {
    std::vector<std::wstring> out;
    const Side& s = x.s.side[side];
    static const wchar_t* const tune[] = {L"the one with the trumpet", L"the brisk one", L"the one about nothing",
        L"the seaside one", L"the slow one", L"the very slow one", L"the cellar one", L"the one that goes round",
        L"the long one", L"the one with bells in it", L"the one for a cold street", L"the one everybody sings wrong"};
    Programme p;
    for (int i = 0; i < s.used; ++i) {
        const Cut& q = s.cut[i];
        Piece was;
        bool any = false;
        double from = 0;
        Ctx d;
        d.day = q.day; d.hour = q.hour & 63; d.rain = (q.hour & 128) != 0; d.told = q.told;
        const auto close = [&](double t, bool cut) {
            if (!any || t - from < .6) return;
            wchar_t at[16];
            const int sec = int(q.at + from - kLeader);
            swprintf_s(at, L"%d:%02d ", sec / 60, sec % 60);
            std::wstring w = at;
            if (was.kind == Piece::Music) {
                w += tune[(was.id & 255) % 12];
                if (cut) w += L" (cut off)"; else if (was.id & 256) w += L" (he talks at the end)";
            } else if (was.kind == Piece::Speech) w += L"somebody talking";
            else if (was.kind == Piece::Outside) w += L"outside";
            else if (was.kind == Piece::Tones) w += L"six notes";
            else return;
            out.push_back(w);
        };
        for (double t = 0; t < q.length; t += .25) {
            double into = 0;
            const Piece& n = p.at(x, q.station, q.air + t, d, into);
            if (any && n.kind == was.kind && n.from == was.from && n.id == was.id) continue;
            close(t, false);
            was = n; any = true; from = t;
        }
        close(q.length, was.kind == Piece::Music);
    }
    return out;
}
void Deck::stop(bool slam) {
    if (state_ == Stopped || state_ == Chewed) return;
    clicks.push_back(slam ? Click::Slam : Click::KeyUp);
    state_ = Stopped;
    pause_ = false;
    open_cut_ = -1;
    run_ = 0;
}
bool Deck::press(Exchange& x, Key k) {
    Side* const s = side_in(x);
    if (k == Key::Stop) {
        if (state_ != Stopped && state_ != Chewed) { stop(false); return true; }
        lid(x, !lid_);
        return true;
    }
    if (lid_ || !s || state_ == Chewed) { clicks.push_back(Click::Blocked); return false; }
    if (k == Key::Pause) {
        pause_ = !pause_;
        clicks.push_back(pause_ ? Click::KeyDown : Click::KeyUp);
        if (state_ == Recording && pause_) { state_ = Ready; open_cut_ = -1; }
        else if (state_ == Ready && !pause_) { state_ = Recording; open_cut_ = -1; clicks.push_back(Click::Start); }
        return true;
    }
    if (k == Key::Rec) {
        if (guarded(x, (x.s.deck - 1) * 2 + x.s.deck_side)) {
            clicks.push_back(Click::Blocked);
            return false;
        }    // the little hole: the key will not go down
        if (state_ == Recording || state_ == Ready) return true;
        if (state_ != Stopped) {
            clicks.push_back(Click::Blocked);
            return false;
        }    // not while it plays or winds
        state_ = pause_ ? Ready : Recording;
        clicks.push_back(Click::KeyDown);
        open_cut_ = -1;
        run_ = 0;
        s->label = 0;
        return true;
    }
    if (state_ == Recording || state_ == Ready) { clicks.push_back(Click::Blocked); return false; }
    const State want = k == Key::Play ? Playing : k == Key::Rewind ? Unwinding : Winding;
    if (state_ == want) return true;
    const bool held = pause_;
    stop(false);
    pause_ = held && want == Playing;
    state_ = want;
    run_ = 0;
    clicks.push_back(Click::KeyDown);
    return true;
}
void Deck::lid(Exchange&, bool open) {
    if (open == lid_) return;
    if (state_ != Stopped && state_ != Chewed) stop(false);
    lid_ = open;
    clicks.push_back(open ? Click::Lid : Click::LidShut);
    if (state_ == Chewed && open) { state_ = Stopped; loose_ = 6; }                    // a loop of tape hangs out
}
void Deck::insert(Exchange& x, int cassette, int side) {
    if (!lid_ || (cassette && loose_)) return;
    if (cassette < 0 || cassette > exchange::kSides / 2) return;
    // A cassette keeps its place when it is taken out, counted from the start of its first side in thousandths of a
    // second.
    int32_t* const place = x.s.reserve + 7;
    if (x.s.deck) place[x.s.deck] = int32_t((x.s.deck_side ? kSideLength - x.s.deck_at : x.s.deck_at) * 1000 + .5);
    x.s.deck = uint8_t(cassette);
    x.s.deck_side = uint8_t(side & 1);
    x.s.deck_at = !cassette ? 0.f : float(side & 1 ? kSideLength - place[cassette] * .001 : place[cassette] * .001);
    counter_ = 0;
}
void Deck::pencil() { if (loose_ > 0) { --loose_; clicks.push_back(Click::Pencil); } }
// The recording head: erases what lay there and notes what comes in.
void Deck::write(Exchange& x, int station, double dt) {
    Side& s = *side_in(x);
    const double at = x.s.deck_at, to = at + dt;
    const Ctx c = context(x);
    const bool hers = station == KINGSMERE && wished_now(x);          // her record: the tape keeps which, and how far into it
    const unsigned told = hers ? x.wish.way : c.told;
    const double air = hers ? x.s.air - x.wish.from : x.s.air;
    const long long block = hers ? -2 : static_cast<long long>(std::floor(x.s.air / kBlock));
    if (hers) station = WISH + x.wish.record;
    const auto drop = [&](int i) {
        memmove(s.cut + i, s.cut + i + 1, size_t(s.used - i - 1) * sizeof(Cut));
        --s.used;
        if (open_cut_ > i) --open_cut_; else if (open_cut_ == i) open_cut_ = -1;
    };
    for (int i = 0; i < s.used; ++i) {
        if (i == open_cut_) continue;
        Cut& q = s.cut[i];
        const double a = q.at, b = double(q.at) + q.length;
        if (b <= at || a >= to) continue;
        if (a < at && b > to) {                                      // over the middle: two pieces are left
            if (s.used < exchange::kCuts) {
                memmove(s.cut + i + 2, s.cut + i + 1, size_t(s.used - i - 1) * sizeof(Cut));
                s.cut[i + 1] = s.cut[i];
                s.cut[i + 1].at = float(to); s.cut[i + 1].length = float(b - to); s.cut[i + 1].air += to - a;
                ++s.used;
                if (open_cut_ > i) ++open_cut_;
            }
            s.cut[i].length = float(at - a);
        } else if (a < at) q.length = float(at - a);
        else if (b > to) { q.air += to - a; q.length = float(b - to); q.at = float(to); }
        else { drop(i); --i; }
    }
    if (at < kLeader) return;
    if (open_cut_ >= 0 && (s.cut[open_cut_].station != station || block_ != block || s.cut[open_cut_].told != told)) open_cut_ = -1;
    if (open_cut_ < 0) {
        if (s.used >= exchange::kCuts) return;                       // so many joins no tape of ours holds
        int i = 0;
        while (i < s.used && s.cut[i].at < at) ++i;
        memmove(s.cut + i + 1, s.cut + i, size_t(s.used - i) * sizeof(Cut));
        ++s.used;
        Cut& q = s.cut[i];
        q = Cut();
        q.station = uint8_t(station); q.hour = uint8_t(c.hour | (c.rain ? 128 : 0)); q.day = int16_t(c.day);
        q.at = float(at); q.length = 0; q.air = air; q.told = told;
        open_cut_ = i;
        block_ = block;
    }
    s.cut[open_cut_].length = float(to - s.cut[open_cut_].at);
}
void Deck::tick(Exchange& x, double dt, int station) {
    out_ = Out();
    Side* const s = side_in(x);
    const Mechanics m = mechanics(x);
    double v = 0;                                                    // seconds of tape a second
    if (s && !lid_) {
        if (state_ == Playing && !pause_) v = (std::min)(1., run_ / .3);
        if (state_ == Recording) v = 1;
        if (state_ == Winding || state_ == Unwinding)
            v = (std::min)(kWind, kWind * run_ / .8) * (state_ == Winding ? 1 : -1);
    }
    run_ += dt;
    if (state_ == Recording && v > 0) write(x, station, dt);
    if (state_ == Playing && s && v > 0) {
        out_.speed = float(v);
        out_.hiss = 1;
        const double at = x.s.deck_at;
        for (int i = 0; i < s->used; ++i) {
            const Cut& q = s->cut[i];
            const double end = double(q.at) + q.length;
            if (at < q.at || at >= end) continue;
            Ctx d;
            d.day = q.day; d.hour = q.hour & 63; d.rain = (q.hour & 128) != 0; d.told = q.told;
            out_.piece = &heard_.at(x, q.station, q.air + (at - q.at), d, out_.into);
            out_.level = at - q.at < .04 || end - at < .04 ? .3f : 1.f;    // a dip and a tick at the joins
        }
        if (at < kLeader) out_.hiss = .15f;
        // An old recorder: now and then it takes a loop of tape for itself.
        if (run_ > 20 && at > 30 && std::fmod(at, 7.) < dt &&
            x.random(uint32_t(at / 7) * 91u + uint32_t(x.now.hour())) % 211 == 0) {
            state_ = Chewed;
            pause_ = false;
            clicks.push_back(Click::Slam);
        }
    }
    if (v != 0) {
        const double cm = 4.76 * v * dt;
        turn_[0] += cm / m.left; turn_[1] += cm / m.right;
        counter_ += cm / m.right / 6.2831853 * .55;
        const double to = x.s.deck_at + v * dt;
        x.s.deck_at = float((std::max)(0., (std::min)(kSideLength, to)));
        if (to >= kSideLength || to <= 0) stop(true);
    }
    if ((state_ == Stopped || state_ == Ready || state_ == Recording) && station > HISS) {      // the radio plays on
        out_.piece = &radio_.at(x, station, x.s.air, context(x), out_.into);
        out_.level = out_.speed = 1;
        out_.radio = true;
    }
}
Mechanics Deck::mechanics(const Exchange& x) const {
    Mechanics m;
    const double thick = .0018, hub = 1.1, all = kSideLength * 4.76, done = x.s.deck_at * 4.76;
    m.left = float(std::sqrt(hub * hub + (all - done) * thick / 3.14159265));
    m.right = float(std::sqrt(hub * hub + done * thick / 3.14159265));
    m.left_turn = float(std::fmod(turn_[0], 6.2831853)); m.right_turn = float(std::fmod(turn_[1], 6.2831853));
    m.counter = ((int(std::floor(counter_)) % 1000) + 1000) % 1000;
    return m;
}
}  }  // namespace trmod::tape
