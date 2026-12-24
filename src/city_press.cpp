// See city_press.h.
#define NOMINMAX
#include "city_press.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "citytape.h"
#include "city_fame.h"
#include "exchange.h"
#include "fame_hooks.h"
#include "year.h"

namespace trmod {
void log(const char* fmt, ...);
namespace press {
namespace {
struct Words { const wchar_t *en, *ko; const wchar_t* in(bool k) const { return k ? ko : en; } };
const Words kRecord[] = {                                  // title, who plays it
#define PRESS_RECORDS
#include "press_words.inl"
#undef PRESS_RECORDS
};
const Words kSaying[] = {                                  // as she says it, as it is printed, the correction
#define PRESS_SAYINGS
#include "press_words.inl"
#undef PRESS_SAYINGS
};
const Words kBox[] = {
#define PRESS_BOXES
#include "press_words.inl"
#undef PRESS_BOXES
};
struct Reply { Words says, stands; };
struct Question { int8_t chapter; int16_t first, last; uint8_t least, most; Words text; Reply reply[3]; };
const Question kAsk[] = {
#define PRESS_QUESTIONS
#include "press_words.inl"
#undef PRESS_QUESTIONS
};
constexpr int kAsks = int(sizeof kAsk / sizeof *kAsk);
const Words kHello[] = {
#define PRESS_HELLO
#include "press_words.inl"
#undef PRESS_HELLO
};
const Words kGateHello[] = {
#define PRESS_GATE
#include "press_words.inl"
#undef PRESS_GATE
};
const Words kBye[] = {
#define PRESS_BYE
#include "press_words.inl"
#undef PRESS_BYE
};
template <size_t N> const Words& one(const Words (&l)[N], uint32_t r) { return l[r % N]; }

// kept().news: 0 her sentence for the editor: line + 1 | the paper's day << 8; 1 the day of the last interview + 1; 2 3 what stands of it: question + 1 | reply << 8
// | the paper's day << 12; 4 which questions have been asked, bits; 5 how many interviews.
enum { kSentence, kLast, kStands, kStands2, kAsked, kTimes };
std::atomic<int> g_gate{-1};
int32_t& kept(int i) { return year::kept().news[i]; }
int paper_day() { return year::hour() < 5 ? year::count() : year::count() + 1; }          // what is said now stands in the paper of that day

// ------------------------------------------------------------------------------------------------ the air
struct Snap {
    OnAir air[2];                                          // English, Korean
    std::vector<Order> order[2];
    std::wstring board[2][6], wire[2][8], front[2];
    Chosen chosen;
};
std::mutex gate;
Snap shown;
struct Live {
    tape::Programme programme;
    const tape::Piece* piece = nullptr;
    double from = -1;
    long long block = -2;
    int day = -1, hour = -1, changes = -1;
    float left = 0, right = 0;
    double heard = -9, now = 0;
    exchange::Exchange* x = nullptr;
} live;
What what_of(const tape::Piece& p) {
    using K = tape::Piece;
    return p.kind == K::Music ? Music : p.kind == K::Speech ? (p.advert ? Advert : Speech) : p.kind == K::Jingle ? Jingle : Silence;
}
std::wstring named(const tape::Piece& p, bool ko) {        // for the sheet on the desk
    using K = tape::Piece;
    if (p.kind == K::Music) {
        const int t = p.id & 255;
        if (t < 6) return std::wstring(kRecord[t * 2].in(ko)) + L", " + kRecord[t * 2 + 1].in(ko);
        return ko ? L"\uce90\ub7f4 \ud55c \uace1" : L"A carol";
    }
    if (p.kind == K::Jingle) return p.id == 0 || p.id == 4 ? (ko ? L"\ubc29\uc1a1\uad6d \uc74c\uc545" : L"Our jingle") : (ko ? L"\uad11\uace0 \uc54c\ub9bc\uc74c" : L"Sting");
    return ko ? p.ko : p.en;
}
void on_the_air(exchange::Exchange& x) {
    const tape::Ctx c = tape::context(x);
    double into = 0;
    const tape::Piece& p = live.programme.at(x, tape::KINGSMERE, x.s.air, c, into);
    const auto show = tape::show(c.day, c.hour);
    // The running order: this list from its first piece on. Asked for by walking through it, a second listener's programme.
    const long long block = static_cast<long long>(std::floor(x.s.air / tape::kBlock));
    const bool fresh = &p != live.piece || p.from != live.from;
    std::vector<Order> list[2];
    if (fresh || block != live.block) {
        static tape::Programme walk;
        const double begin = tape::wished_now(x) ? x.wish.from : double(block) * tape::kBlock;
        const double long_ = tape::wished_now(x) ? tape::wish_length(x.wish.record, x.wish.way) : tape::kBlock;
        for (double t = 0; t < long_ - .05;) {
            double in = 0;
            const tape::Piece* q = nullptr;
            if (tape::wished_now(x)) { tape::Ctx d; d.told = x.wish.way; q = &walk.at(x, tape::WISH + x.wish.record, t, d, in); }
            else q = &walk.at(x, tape::KINGSMERE, begin + t + .001, c, in);
            if (q->kind == tape::Piece::Quiet || q->length < .1) break;
            for (int k = 0; k < 2; ++k) list[k].push_back({float(begin + q->from), float(q->length), what_of(*q), false, named(*q, k != 0)});
            t = q->from + q->length + .002;
        }
    }
    const std::lock_guard<std::mutex> hold(gate);
    for (int k = 0; k < 2; ++k) {
        OnAir& a = shown.air[k];
        a.what = what_of(p); a.music = a.what == Music; a.tune = a.music ? p.id & 255 : -1;
        a.into = float(into); a.length = float(p.length);
        a.other = p.kind == tape::Piece::Speech && p.host < 0;
        if (fresh || live.hour != c.hour) {
            a.host = show.host;
            a.who = k ? show.who_ko : show.who;
            a.show = k ? show.ko : show.en;
            a.line = p.kind == tape::Piece::Speech ? k ? p.ko : p.en : std::wstring();
        }
        if (!list[k].empty()) shown.order[k] = std::move(list[k]);
    }
    const auto& w = x.wish;
    shown.chosen = Chosen();
    if (w.record >= 0) {
        const double t = x.s.air - w.from;
        if (t < tape::wish_length(w.record, w.way)) shown.chosen = {w.record, float(t)};
    }
    live.piece = &p; live.from = p.from; live.block = block; live.hour = c.hour;
}

// ------------------------------------------------------------------------------------------------ the newsroom
std::wstring cut(const std::wstring& s, size_t most) {
    if (s.size() <= most) return s;
    size_t i = s.rfind(L' ', most);
    return s.substr(0, i == std::wstring::npos || i < most / 2 ? most : i) + L" ..";
}
void newsroom(const exchange::Exchange& x) {
    const int today = year::today(), tomorrow = (today + 1) % year::kDays;
    const bool still = tomorrow >= 242 && tomorrow <= 248;
    Snap s;
    for (int k = 0; k < 2; ++k) {
        const bool ko = k != 0;
        // ---- the board: what is planned for tomorrow. On the thirtieth of August nobody there knows what is coming.
        int n = 0;
        const auto put = [&](const std::wstring& t) { if (n < 6 && !t.empty()) s.board[k][n++] = t; };
        fame::Story f[4];
        const int m = fame::stories(tomorrow, 8.f, f, 4);
        for (int i = 0; i < m && !still; ++i) if (f[i].stage == fame::FrontPage) put((ko ? L"1\uba74: " : L"p1: ") + fame::print(f[i].chapter, fame::Headline, 0, ko));
        std::wstring h, t;
        if (fame::level_news(tomorrow, ko, h, t)) put((ko ? L"1\uba74 \uc544\ub798: " : L"p1 foot: ") + h);
        std::vector<std::wstring> v;
        if (interview(tomorrow, ko, h, v)) put((ko ? L"\ud1a0\ube44: " : L"Toby: ") + h + (ko ? L" (\uc774\ub984 \ud655\uc778!)" : L" (check the NAME)"));
        if (box(tomorrow, ko, h, t)) put(h + L": " + cut(t, ko ? 26 : 44));
        const year::Marked* list = nullptr;
        year::marked(&list);
        if (const int d = year::marked_on(tomorrow); d >= 0 && !still) put((ko ? L"\uc0ac\uc9c4: " : L"Pictures: ") + std::wstring(list[d].name));
        const auto w = year::word_of(tomorrow);
        put(ko ? (w.sky == 'S' || w.sky == 'w' || w.sky == 'L' ? L"\ub208 \uc0ac\uc9c4 (\uc791\ub144 \uac83 \ub9d0\uace0)" : w.mark == 'F' ? L"\uc548\uac1c \uc0ac\uc9c4: \uc548 \ubcf4\uc774\uba74 \uc548 \uc2e4\uc74c" : w.warm >= 8 ? L"\ub354\uc704: \uc544\uc774\uc2a4\ud06c\ub9bc \uc0ac\uc9c4 \ub610" : L"\ub0a0\uc528: \ucc3d\ubc16 \ubcf4\uace0 \uc4f8 \uac83")
               : (w.sky == 'S' || w.sky == 'w' || w.sky == 'L' ? L"Snow picture (not last year's)" : w.mark == 'F' ? L"Fog picture: only if one can see it" : w.warm >= 8 ? L"Heat: ice-cream picture, again" : L"Weather: look out of the window"));
        // ---- the ticker, newest first
        n = 0;
        const auto wire = [&](const std::wstring& q) { if (n < 8 && !q.empty()) s.wire[k][n++] = q; };
        fame::Item a;
        if (fame::news(today, year::hour(), fame::OnText, 0, a)) { std::wstring l = ko ? a.ko : a.en; for (size_t i; (i = l.find(L" / ")) != std::wstring::npos;) l.replace(i, 3, L" "); wire(cut(l, ko ? 60 : 110)); }
        if (x.air.road && x.air.road < tape::kRoads) {
            static const wchar_t* const en[] = {L"", L"QUEUE", L"BREAKDOWN", L"ROAD WORKS", L"ROAD CLOSED", L"BRIDGE UP", L"BUS 9 LATE", L"ICE"};
            static const wchar_t* const kr[] = {L"", L"\uc815\uccb4", L"\uace0\uc7a5 \ucc28", L"\ub3c4\ub85c \uacf5\uc0ac", L"\ud1b5\ud589 \uae08\uc9c0", L"\ub2e4\ub9ac \uc62c\ub9bc", L"9\ubc88 \ubc84\uc2a4 \uc9c0\uc5f0", L"\ub3c4\ub85c \uacb0\ube59"};
            const char* const at = x.street(int(x.air.road_street) - 1);
            wire(std::wstring(ko ? kr[x.air.road] : en[x.air.road]) + (*at ? L" " + (ko ? std::wstring(tape::street_ko(at)) : std::wstring(at, at + strlen(at))) : L""));
        }
        const auto air = year::now();
        wchar_t b[120];
        swprintf_s(b, ko ? L"\uae30\uc628 %d\ub3c4, \ubc14\ub78c %d, %ls" : L"%d DEGREES, WIND FORCE %d, %ls", int(std::lround(air.warm)), year::word_of(today).wind,
            air.snow > .04f ? (ko ? L"\ub208" : L"SNOW") : air.rain > .04f ? (ko ? L"\ube44" : L"RAIN") : air.fog > .25f ? (ko ? L"\uc548\uac1c" : L"FOG") : (ko ? L"\ube44 \uc5c6\uc74c" : L"DRY"));
        wire(b);
        const auto sun = year::sun_hours(today);
        swprintf_s(b, ko ? L"\ud574 \ub728\ub294 \uc2dc\uac01 %d:%02d, \uc9c0\ub294 \uc2dc\uac01 %d:%02d" : L"SUN UP %d:%02d DOWN %d:%02d", int(sun.rise), int(sun.rise * 60) % 60, int(sun.set), int(sun.set * 60) % 60);
        wire(b);
        wire(ko ? L"\ud0b9\uc2a4\ubbf8\uc5b4 \ud56d: \ub4e4\uc5b4\uc628 \ubc30\ub294 \ub2e4 \ub098\uac14\uace0 \ub098\uac04 \ubc30\ub294 \ub2e4 \ub4e4\uc5b4\uc634" : L"PORT OF KINGSMERE: ALL SHIPS IN THAT WERE OUT AND OUT THAT WERE IN");
        // ---- today's
        for (int i = 0, m2 = today >= 242 && today <= 248 ? 0 : fame::stories(today, 8.f, f, 4); i < m2; ++i) if (f[i].stage == fame::FrontPage) s.front[k] = fame::print(f[i].chapter, fame::Headline, 0, ko);
    }
    const std::lock_guard<std::mutex> hold(gate);
    for (int k = 0; k < 2; ++k) { for (int i = 0; i < 6; ++i) shown.board[k][i] = std::move(s.board[k][i]); for (int i = 0; i < 8; ++i) shown.wire[k][i] = std::move(s.wire[k][i]); shown.front[k] = std::move(s.front[k]); }
}

// ------------------------------------------------------------------------------------------------ the reporter
struct Talk { int at = -1; int ask[3] = {}, n = 0; int kept[3] = {}; } talk;           // at: -1 not talking, 0 hello, 1.. the question that is open
bool fits(int i, int day) {
    const Question& q = kAsk[i];
    return day >= q.first && day <= q.last && fame::step() >= q.least && fame::step() <= q.most && (q.chapter < 0 || fame::finished(fame::Chapter(q.chapter)));
}
void choose_questions() {
    const int day = year::today();
    uint32_t asked = uint32_t(kept(kAsked));
    talk = Talk();
    const auto take = [&](auto good) {
        int found = -1, n = 0;
        for (int i = 0; i < kAsks; ++i) {
            if ((asked >> i & 1) || !fits(i, day) || !good(kAsk[i])) continue;
            if ((uint32_t(year::count()) * 2654435761u ^ uint32_t(i) * 40503u) % uint32_t(++n) == 0) found = i;
        }
        if (found < 0 || talk.n >= 3) return false;
        asked |= 1u << found;
        talk.ask[talk.n++] = found;
        return true;
    };
    // The newest thing she has done first, then the season, then what is on his hand.
    int newest = -1;
    double when = -1;
    for (int i = 0; i < kAsks; ++i) if (kAsk[i].chapter >= 0 && !(asked >> i & 1) && fits(i, day)) { const double b = fame::broke(kAsk[i].chapter); if (b >= when) { when = b; newest = i; } }
    if (newest >= 0) take([&](const Question& q) { return &q == &kAsk[newest]; });
    take([](const Question& q) { return q.last - q.first < 364; });
    const auto any = [](const Question& q) { return q.chapter < 0 && q.last - q.first == 364; };
    while (talk.n < 2) {
        if (take(any)) continue;
        for (int i = 0; i < kAsks; ++i) if (any(kAsk[i]) && i != talk.ask[0]) asked &= ~(1u << i);          // all asked: he begins again
        if (!take(any)) break;
    }
    kept(kAsked) = int32_t(asked);
}
Asking question(bool ko) {
    Asking a;
    const Question& q = kAsk[talk.ask[talk.at - 1]];
    a.line = q.text.in(ko);
    for (const Reply& r : q.reply) a.rows.push_back(r.says.in(ko));
    return a;
}
}

// ==================================================================================================== the calls
OnAir on_air(bool ko) { const std::lock_guard<std::mutex> hold(gate); return shown.air[ko]; }
int order(Order* out, int room, bool ko) {
    const std::lock_guard<std::mutex> hold(gate);
    const auto& l = shown.order[ko];
    const float now = float(live.now);
    int n = 0;
    for (const Order& q : l) if (n < room) { out[n] = q; out[n].at = q.at - now; out[n].now = out[n].at <= 0 && out[n].at + q.length > 0; ++n; }
    return n;
}
bool choose(int record) { return live.x && tape::wish(*live.x, record); }
Chosen chosen() { const std::lock_guard<std::mutex> hold(gate); return shown.chosen; }
void loudspeaker(float left, float right) { live.left = left; live.right = right; live.heard = live.now; }
bool speaker(float& left, float& right) { left = live.left; right = live.right; return live.now - live.heard < .3 && live.now >= live.heard; }

std::wstring front(bool ko) { const std::lock_guard<std::mutex> hold(gate); return shown.front[ko]; }
std::wstring board(int i, bool ko) { const std::lock_guard<std::mutex> hold(gate); return i >= 0 && i < 6 ? shown.board[ko][i] : std::wstring(); }
std::wstring wire(int i, bool ko) { const std::lock_guard<std::mutex> hold(gate); return i >= 0 && i < 8 ? shown.wire[ko][i] : std::wstring(); }
std::wstring saying(int line, bool ko) { return line >= 0 && line < 6 ? kSaying[line * 3].in(ko) : std::wstring(); }
int given() { const int32_t v = year::kept().news[kSentence]; return v && (v >> 8) == paper_day() ? (v & 255) - 1 : -1; }
bool print_tomorrow(int line) {
    if (line < 0 || line > 5 || given() >= 0) return false;
    kept(kSentence) = (line + 1) | paper_day() << 8;
    year::keep();
    return true;
}
bool box(int day, bool ko, std::wstring& head, std::wstring& text) {
    const int32_t v = year::kept().news[kSentence];
    if (!v) return false;
    const int line = (v & 255) - 1, on = v >> 8, off = (day - on % year::kDays + year::kDays) % year::kDays;
    if (off > 1 || std::abs(on - year::count()) > 40 || line > 5) return false;
    head = kBox[off].in(ko);
    text = kSaying[line * 3 + 1 + off].in(ko);
    return true;
}

int gate_wish() { return g_gate; }
bool asks() {
    if (talk.at >= 0) return true;
    const int today = year::count(), last = kept(kLast) - 1;
    if (last < 0 || today - last >= 2 || today < last) return !(year::today() >= 242 && year::today() <= 248);
    return false;
}
Asking begin(bool ko, bool out_there) {
    choose_questions();
    talk.at = 0;
    Asking a;
    if (!talk.n) { talk.at = -1; a.over = true; return a; }
    a.line = out_there && kept(kTimes) ? one(kGateHello, uint32_t(kept(kTimes) - 1)).in(ko) : one(kHello, uint32_t(kept(kTimes))).in(ko);
    a.rows = {ko ? L"\ubb3c\uc5b4\ubcf4\uc138\uc694." : L"Ask away.", ko ? L"\uc9c0\uae08\uc740 \uc880 \uadf8\ub807\ub124\uc694." : L"Not just now."};
    return a;
}
Asking answer(int row, bool ko) {
    Asking a;
    if (talk.at < 0) { a.over = true; return a; }
    if (talk.at == 0) {
        if (row != 0) { talk.at = -1; a.over = true; a.line = ko ? L"\ub124, \uadf8\ub7fc \ub2e4\uc74c\uc5d0\uc694. \uc190 \uc548 \uc53b\uace0 \uc788\uc744\uac8c\uc694." : L"Another time, then. I won't wash my hand."; return a; }
        talk.at = 1;
        return question(ko);
    }
    talk.kept[talk.at - 1] = row < 0 || row > 2 ? 0 : row;
    if (++talk.at <= talk.n) return question(ko);
    // ---- it goes into the paper: the first two of them that are not for himself
    const int on = paper_day();
    kept(kStands) = kept(kStands2) = 0;
    for (int i = 0, n = 0; i < talk.n && n < 2; ++i) kept(kStands + n++) = (talk.ask[i] + 1) | talk.kept[i] << 8 | on << 12;
    kept(kLast) = year::count() + 1;
    a.line = one(kBye, uint32_t(kept(kTimes)++)).in(ko);
    a.over = true;
    talk.at = -1;
    year::keep();
    return a;
}
bool interview(int day, bool ko, std::wstring& head, std::vector<std::wstring>& text) {
    text.clear();
    for (int i = 0; i < 2; ++i) {
        const int32_t v = year::kept().news[kStands + i];
        const int q = (v & 255) - 1, r = v >> 8 & 15, on = v >> 12;
        if (!v || on % year::kDays != day || std::abs(on - year::count()) > 40 || q >= kAsks || r > 2) continue;
        text.push_back(kAsk[q].reply[r].stands.in(ko));
    }
    head = ko ? L"\ud06c\ub85c\ud504\ud2b8 \uc591\uc5d0\uac8c \ubb3b\ub2e4" : L"MISS CROFT ANSWERS";
    return !text.empty();
}
int stamp() { const auto& n = year::kept().news; return int((uint32_t(fame::changes()) * 2654435761u ^ uint32_t(n[kTimes]) * 40503u ^ uint32_t(n[kSentence]) * 977u) & 0x7FFFFFFFu); }
void tick(exchange::Exchange& x, float dt) {
    (void)dt;
    live.x = &x;
    live.now = x.s.air;
    on_the_air(x);
    static double next = -1;
    const int today = year::today();
    if (live.now >= next || live.now < next - 20 || today != live.day || fame::changes() != live.changes) { next = live.now + 5; live.day = today; live.changes = fame::changes(); newsroom(x); }
}
bool test(const char* cmd) {
    int a = 0, b = 0;
    const auto utf = [](const std::wstring& s) { std::string o; for (wchar_t c : s) o += c < 128 ? char(c) : '?'; return o; };
    const auto tell = [&](const Asking& q) { log("press: %s%s", utf(q.line).c_str(), q.over ? " (over)" : ""); for (const auto& r : q.rows) log("press:   - %s", utf(r).c_str()); };
    if (sscanf_s(cmd, "gate %d", &a) == 1) g_gate = a;
    else if (sscanf_s(cmd, "choose %d", &a) == 1) log("press: record %d %s", a, choose(a) ? "is on its way" : "has to wait");
    else if (!strncmp(cmd, "ask", 3)) tell(begin(false));
    else if (sscanf_s(cmd, "answer %d", &a) == 1) tell(answer(a, false));
    else if (sscanf_s(cmd, "print %d", &a) == 1) log("press: %d", int(print_tomorrow(a)));
    else if (sscanf_s(cmd, "level %d %d", &a, &b) == 2) fame::rehearse_level(a - 1, b);
    else if (!strncmp(cmd, "sees", 4)) {
        const OnAir o = on_air(false);
        log("press: %s, %s: %s (%d, tune %d, %.1f of %.1f)", utf(o.who).c_str(), utf(o.show).c_str(), utf(o.line).c_str(), int(o.what), o.tune, o.into, o.length);
        for (int i = 0; i < 6; ++i) if (const auto t = board(i, false); !t.empty()) log("press: board %s", utf(t).c_str());
        for (int i = 0; i < 8; ++i) if (const auto t = wire(i, false); !t.empty()) log("press: wire %s", utf(t).c_str());
    } else return false;
    return true;
}
} }
