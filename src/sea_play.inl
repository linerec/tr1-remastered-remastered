// The thing in the fog among the people of the town (contract SEA.md): who by the water speaks of it and when she hears it, what
// the place answers while she tries (sea_tale.h), and the hundred and ten seconds of it (sea_event.h, sea_show.h). Until she has
// heard of it by accident there is nothing: no fog, no sound, no question about it. Part of city_mind_play.cpp, control thread.
#include "sea_play.h"
#include "sea_show.h"
#include "sea_tale.h"
#include "sea_voice.h"
#include "sea_words.h"

namespace trmod {
std::string quest_flag_like(const char* prefix);            // quest.cpp: the first flag that begins so, "" none
void quest_note(const std::wstring& text);                  // a line she reads for a moment
namespace seaplay {
using namespace seatale;
namespace {
struct {
    Book book;
    std::string kept;                                       // as it stands among the flags
    bool begun = false, press = false, watched = false, staged = false;
    int call = -1;                                          // the place it has been called to from the cheats, 4 * place + course
    double called = 0, waits = 0;                          // seconds she has stood there; since the call
    int sign = 0;                                           // what has been heard of it before it comes, and after
    bool alarmed=false;
    bool note = false;                                      // the line for having seen it is still to come
    float eve = 0;
    Try trial;
    Course course = Passes;
    double looked = -1, shore = 0, remark = 0, horn = -1e9, last = -1;
    uint32_t telling = kNobody;                             // his remark waits to be shown
    uint32_t named = kNobody;                               // the last who spoke of it in a talk
    int minute = 0, day = 0;
    float hour = 12;
} p;
const wchar_t* in(const Said& s, bool ko) { return ko ? s.ko : s.en; }
float block_u(float x) { return x / 1024.f; }               // of the town's own x and z
// The front with the beach and the pier, the harbour with its quays and the mole.
bool by_water(float x, float z) {
    const float u = block_u(x), v = block_u(z);
    return (v > -45 && v < 118 && u > 318) || (v >= 118 && v < 216 && u > 332);
}
bool grown(uint32_t c) { return mindplay::t.world.book && c < uint32_t(mindplay::t.world.book->citizens()) && mindplay::t.world.book->age(c) >= 18; }
std::wstring clock_words(int day, bool ko) {
    const float h = turn_of_tide(day);
    int m = tide::minute(h) % 1440;
    wchar_t s[32];
    if (ko) swprintf_s(s, m < 60 ? L"\ubc24 12\uc2dc %d\ubd84" : m < 300 ? L"\uc0c8\ubcbd %d\uc2dc %d\ubd84" : L"\ubc24 %d\uc2dc %d\ubd84", m < 60 ? m : m / 60 % 12, m % 60);
    else swprintf_s(s, L"%d.%02d", (m / 60 + 11) % 12 + 1, m % 60);
    return s;
}
std::wstring filled(const wchar_t* words, bool ko) {
    std::wstring s = words;
    const size_t k = s.find(L"%s");
    if (k != s.npos) s.replace(k, 2, clock_words(p.day, ko));
    return s;
}
std::wstring tells(const Keeper& k, bool ko) { return filled(in(kTell[k.piece][k.says], ko), ko); }
void store() {
    const std::string s = pack(p.book);
    if (s == p.kept) return;
    if (!p.kept.empty()) quest_set_flag(p.kept.c_str(), false);
    quest_set_flag(s.c_str(), true);
    p.kept = s;
}
void sync() {                                               // a save that has been loaded, a new game
    const std::string f = quest_flag_like("sea1_");
    if (p.begun && f == p.kept) return;
    Book b;
    if (!f.empty() && unpack(f, b)) p.book = b;
    else begin(p.book, uint32_t(seashow::now() / 1000) | 1u);
    p.begun = true; p.kept = f; p.trial = {}; p.telling = kNobody;
    if (p.book.again > p.minute + 4 * 1440) p.book.again = p.minute;
}
// She has it of him now.
void heard(uint32_t who, bool ko) {
    const bool first = !p.book.knows();
    if (!hears(p.book, who)) return;
    const Keeper* k = p.book.of(who);
    store();
    if (first) quest_note(in(kFirst, ko));
    else quest_note(std::wstring(in(kTitle, ko)) + L". " + in(k->piece == Where ? kWhere_ : k->piece == When ? kWhen_ : kWhat_, ko) + filled(in(kShort[k->piece][k->says], ko), ko));
    log("sea: k%05u has told her piece %d, %d%s", who, k->piece, k->says, k->says == p.book.way[k->piece] ? "" : " (not so)");
}
void rest() {                                               // nothing of it
    auto& s = seashow::shared();
    s.on.store(false, std::memory_order_release); s.hush.store(0); s.eve.store(0); s.been.store(false);
    p.trial = {}; p.eve = 0; p.sign = 0; p.note = false;
}
// The town's air goes over to it in some twenty seconds and comes back in three quarters of a minute. Nothing of it is ever switched.
void gathers(float to, float dt) {
    auto& s = seashow::shared();
    p.eve += (std::max)(-dt / 48, (std::min)(dt / 20, to - p.eve));
    if (p.eve <= 0 && !s.on.load(std::memory_order_relaxed)) { p.eve = 0; s.been.store(false); p.sign = 0; }
    s.eve.store(p.eve);
}
void comes(int spot, Course c, float from = 0) {
    auto& s = seashow::shared();
    p.alarmed=false;
    p.course = c; p.watched = p.staged = false; p.sign = 0; s.been.store(false);
    s.x.store(kAt[spot].u * 1024); s.z.store(kAt[spot].v * 1024); s.out.store(kAt[spot].out); s.course.store(int(c));
    s.tick.store(seashow::now()); s.born.store(seashow::now() - (long long)(double(from) * 1e6));
    s.on.store(true, std::memory_order_release);
    log("sea: it comes, course %d, before spot %d", int(c), spot);
}
void horn(float gain) {
    const float at[3] = {407.4f * 1024, 40 * 434.f, 182.f * 1024};
    citysound::play("horn_fog", at, gain);
}
void far_thunder(int spot, float gain) {                    // out over the open sea
    const float a = kAt[spot].out * 3.14159265f / 180;
    const float at[3] = {kAt[spot].u * 1024 + std::sin(a) * 900 * 434, 300 * 434.f, kAt[spot].v * 1024 - std::cos(a) * 900 * 434};
    citysound::play("thunder", at, gain);
}
// Somebody by the water says it half to himself as she goes by.
void remarks(const minds::Now& n, bool ko) {
    auto& t = mindplay::t;
    if (p.telling != kNobody && t.word.who != p.telling && t.speaks != p.telling) p.telling = kNobody;      // the moment was gone
    if (t.word.who != minds::kNobody || n.seconds < p.remark || !may_tell(p.book, p.minute)) return;
    p.remark = n.seconds + 2;
    if (p.shore < (p.book.knows() ? 40 : 18)) return;
    for (int i = 0; i < t.folk->size(); ++i) {
        const auto& w = (*t.folk)[i];
        if (w.doing == walkers::Away || w.doing == walkers::Run || w.doing == walkers::Hurry || !grown(w.id)) continue;
        if (std::fabs(w.now.y - n.y) > 600 || std::hypot(w.now.x - n.x, w.now.z - n.z) > 6.f * 434 || !by_water(w.now.x, w.now.z)) continue;
        if (p.book.spare & 1) {                             // it has been; one word is enough
            p.book.spare = 0; store();
            t.word = {w.id, in(kWell, ko), false, true};
        } else {
            if (!overhears(p.book, w.id, p.minute)) { p.remark = n.seconds + 14; return; }
            const Keeper* k = seat(p.book, w.id);
            if (!k || (k->told & 1)) { p.remark = n.seconds + 60; return; }
            t.word = {w.id, (p.book.knows() ? std::wstring() : std::wstring(in(kOpen, ko)) + L" ") + tells(*k, ko), true, true};
            p.telling = w.id;
        }
        t.word_how = 0; t.word_until = n.seconds + 6;
        p.remark = n.seconds + 150; p.shore = 0;
        return;
    }
}
}

// Every tick of the town, before anybody opens his mouth.
void tick(const minds::Now& n, float yaw) {
    const bool ko = quest_in_korean();
    const float dt = p.last < 0 || n.seconds < p.last || n.seconds > p.last + 1 ? 1 / 30.f : float(n.seconds - p.last);
    p.last = n.seconds;
    p.minute = int(n.minute); p.day = p.minute / 1440; p.hour = float(std::fmod(n.minute, 1440.)) / 60;
    if (n.seconds > p.looked + 1 || n.seconds < p.looked) { p.looked = n.seconds; sync(); }
    if (!p.begun) return;
    const bool shore = n.room < 0 && by_water(n.x, n.z);
    seavoice::shore(shore);                                // JOY voice
    p.shore = shore && !n.busy ? p.shore + dt : (std::max)(0., p.shore - dt * .2);
    if (p.book.knows() && shore) seavoice::load(std::wstring(module_dir()) + L"\\trr_city\\sea");
    auto& s = seashow::shared();
    const long long now = seashow::now();
    const float bearing = std::atan2(n.lx, n.lz) - (s.on.load() ? s.out.load() : 90.f) * 3.14159265f / 180; // JOY voice: the whale is due east
    seavoice::turned(-std::sin(bearing), std::cos(bearing));
    if (s.on.load(std::memory_order_relaxed)) {             // it is there; the town goes on, and nothing takes the lens from her
        const long long was = s.tick.load(std::memory_order_relaxed);
        if (now - was > 120000) s.born.store(s.born.load() + (now - was) - 33000);        // the game stood
        s.tick.store(now);
        const float at = seashow::clock();
        const float away = std::hypot(n.x - s.x.load(), n.z - s.z.load()) / 434;
        if(!p.alarmed && shore && away<260 &&
           seaevent::weather(at,{0,0,s.out.load(),int(p.course)}).seen>.16f) {
            p.alarmed=true;
            fight::shock(outcry::Sea,n.x,n.z,~0u,s.out.load()*3.14159265f/180);
        }
        if (at > 57 && at < 80 && away < 260) p.watched = true;
        p.trial.fog = p.trial.hush = p.trial.cold = 0;
        s.hush.store(0);
        gathers(1, dt);
        if (at >= seaevent::kLength) {
            s.been.store(true);                             // the fog, the drizzle and the dark stay, and go by themselves
            s.on.store(false, std::memory_order_release);
            p.trial = {}; p.sign = 10;
            if (p.watched && !p.staged) { seen(p.book, p.course, p.minute); store(); p.note = true; }
            log("sea: it is gone, %s", p.watched ? "she has seen it" : "she was not there");
        }
        return;
    }
    s.tick.store(now);
    if (p.call >= 0) {
        const int spot = p.call / 4;
        const bool there = std::hypot(n.x - kAt[spot].u * 1024, n.z - kAt[spot].v * 1024) < 30 * 434;
        p.waits += dt; if (there) p.called += dt;
        gathers(there && p.called > 1.5 ? 1.f : 0.f, dt);   // she stands there in a quiet night first
        if (p.sign < 1 && p.eve > .26f) { p.sign = 1; horn(.55f); }
        if (p.sign < 2 && p.eve > .66f) { p.sign = 2; far_thunder(spot, .8f); }
        if (p.eve > .92f && there) { comes(spot, Course(p.call % 4)); p.staged = true; p.call = -1; }
        else if (p.waits > 60) p.call = -1;
        return;
    }
    if (p.sign == 10 && p.eve < .72f) { p.sign = 11; horn(.5f); if (p.note) { p.note = false; quest_note(in(kSeen, ko)); } }
    if (shore && !n.busy && !n.riding && !n.armed) remarks(n, ko);
    Her h;
    h.u = block_u(n.x); h.v = block_u(n.z);
    h.yaw = std::atan2(n.lx, n.lz) * 180 / 3.14159265f; h.face = yaw * 180 / 3.14159265f;
    h.speed = std::hypot(n.vx, n.vz) / 434; h.day = p.day; h.minute = p.minute; h.hour = p.hour;
    h.foot = !n.riding && !n.busy && n.room < 0;
    h.press = p.press; p.press = false;
    if (n.seconds < p.horn - 60) p.horn = -1e9;
    const bool calls = p.book.way[What] == AnswerHorn;
    if (p.trial.fog > .4f && p.trial.wait < 0 && n.seconds > p.horn + (calls ? 24 : 42)) { p.horn = n.seconds; horn(calls ? 1.f : .7f); }
    h.horn = n.seconds > p.horn + 3.6 && n.seconds < p.horn + 4.6;
    const Cue cue = step(p.book, p.trial, h, dt);
    s.hush.store(p.trial.hush); gathers(s.been.load() ? 0.f : p.trial.wait >= 0 ? 1.f : p.trial.fog, dt);
    switch (cue) {
    case CueCoin: seavoice::play(seavoice::Coin, .8f); break;
    case CueKnock: seavoice::play(seavoice::Knock, .9f); break;
    case CueCall: seavoice::play(seavoice::Call, .8f); break;
    case CueAnswer: seavoice::play(seavoice::Answer, 1.f); break;
    case CueBegin: comes(p.book.way[Where], next_course(p.book)); break;
    default: break;
    }
    if (cue && cfg_testing()) log("sea: cue %d at spot %d, fog %.2f", int(cue), p.trial.spot, p.trial.fog);
}
void call(int spot, int course) {
    if (spot < 0 || spot >= Spots || course < 0 || course >= Courses) return;
    seavoice::load(std::wstring(module_dir()) + L"\\trr_city\\sea");
    rest();
    p.call = 4 * spot + course; p.called = p.waits = 0;
    const float h = year::hour();
    if (h > 1.8f && (h < 4.6f || h > 5.7f)) year::sleep_until(4.8f);        // the dead of night, or the hour before it gets light
}
void close() { seavoice::shore(false); rest(); p.call = -1; p.begun = false; p.kept.clear(); p.press = false; p.last = -1; } // JOY voice
// A remark is up on the screen.
void shown(uint32_t who) { if (who != kNobody && who == p.telling) { heard(who, quest_in_korean()); p.telling = kNobody; } }

// ---- the action key
constexpr int kKey = 910001;
bool offered(std::wstring& prompt) {
    if (!p.trial.offer || seashow::shared().on.load(std::memory_order_relaxed)) return false;
    actkey::claim(actkey::Thing, kKey, 0, 1.2f, actkey::Marked);
    if (!actkey::mine(actkey::Thing, kKey)) return false;
    prompt = in(p.trial.offer == OfferCoin ? kCoin : p.trial.offer == OfferKnock ? kKnock : kCall, quest_in_korean());
    return true;
}
bool takes() { if (!p.trial.offer || !actkey::mine(actkey::Thing, kKey)) return false; p.press = true; return true; }

// ---- talk (city_talk.inl): x and z of the level
bool shore_at(float x, float z) { return by_water(x - city::kX * 1024.f, z - city::kZ * 1024.f); }
// Two by the water, and she within hearing.
bool overheard(uint32_t a, uint32_t b, float x, float z, bool ko, std::vector<std::pair<uint32_t, std::wstring>>& pages) {
    if (!p.begun || !shore_at(x, z) || !grown(a) || !grown(b) || !overhears(p.book, a, p.minute)) return false;
    const bool first = !p.book.knows();
    const Keeper* k = seat(p.book, a);
    if (!k || (k->told & 1)) return false;
    pages.clear();
    if (first) pages.push_back({a, in(kOpen, ko)});
    pages.push_back({a, tells(*k, ko)});
    pages.push_back({b, in(kReply[mix(a, b) % (sizeof kReply / sizeof *kReply)], ko)});
    heard(a, ko);
    return true;
}
bool may_ask(uint32_t who) { return p.begun && p.book.knows() && grown(who); }
std::wstring question(bool ko) { return in(kAsk, ko); }
// Her question about it, by the row or typed; "" it is none, or a model may say it better.
std::wstring answer(uint32_t who, float x, float z, const std::wstring& text, bool ko) {
    if (!may_ask(who) || (text != in(kAsk, false) && text != in(kAsk, true))) return {};
    if (!may_tell(p.book, p.minute)) return in(kLater, ko);
    if (const Keeper* k = p.book.of(who)) if (k->told & 1) return tells(*k, ko);
    if (shore_at(x, z) && mix(who, 11) % 5) {
        if (Keeper* k = seat(p.book, who)) { const std::wstring s = tells(*k, ko); heard(who, ko); return s; }
        return in(kAskNone, ko);
    }
    // Somebody he can point to: who is by the water now, and has not been asked.
    auto& t = mindplay::t;
    uint32_t best = kNobody;
    float near_ = 1e9f;
    for (int i = 0; t.folk && i < t.folk->size(); ++i) {
        const auto& w = (*t.folk)[i];
        if (w.doing == walkers::Away || w.id == who || !grown(w.id) || !by_water(w.now.x, w.now.z) || !(mix(w.id, 11) % 5)) continue;
        if (const Keeper* k = p.book.of(w.id)) if (k->told & 1) continue;
        const float d = std::hypot(w.now.x - t.now.x, w.now.z - t.now.z);
        if (d < near_) { near_ = d; best = w.id; }
    }
    if (best == kNobody) return in(kAskQuay, ko);
    std::wstring s = in(kAskWho, ko);
    const size_t k = s.find(L"%s");
    if (k != s.npos) s.replace(k, 2, t.world.book->name(best, ko));
    return s;
}
// What a model that speaks for him is to know (laras_home/world/talkdesk.py): sea_PS his piece, with the hour of the tide behind it.
std::string tag(uint32_t who, float x, float z) {
    if (!p.begun || !grown(who)) return {};
    if (!may_tell(p.book, p.minute)) return p.book.knows() || p.book.seen ? "sea_later" : "";
    if (!shore_at(x, z)) return p.book.knows() ? "sea_quay" : "";
    if (!p.book.of(who) && mix(who, 11) % 5 == 0) return p.book.knows() ? "sea_none" : "";
    const Keeper* k = seat(p.book, who);
    if (!k) return "sea_none";
    char s[40];
    const int m = tide::minute(turn_of_tide(p.day)) % 1440;
    sprintf_s(s, "sea_%d%d_%02d%02d%s", int(k->piece), int(k->says), m / 60, m % 60, k->told & 1 ? "_told" : "");
    return s;
}
// He has said something of his own: is his piece in it?
void words_of(uint32_t who, const std::wstring& words) {
    const Keeper* k = p.begun ? p.book.of(who) : nullptr;
    if (!k || (k->told & 1) || !may_tell(p.book, p.minute)) return;
    std::wstring s = words;
    for (auto& c : s) if (c >= L'A' && c <= L'Z') c = wchar_t(c + 32);
    // It must be of that he speaks; he may have named it a line before.
    if (s.find(L"landlord") != s.npos || s.find(L"\uc9d1\uc8fc\uc778") != s.npos || s.find(L"fog") != s.npos || s.find(L"\uc548\uac1c") != s.npos) p.named = who;
    if (!p.book.knows() && p.named != who) return;
    for (const wchar_t* a = kKeys[k->piece][k->says]; *a;) {
        const wchar_t* const e = wcschr(a, L'|');
        const std::wstring key(a, e ? size_t(e - a) : wcslen(a));
        if (!key.empty() && s.find(key) != s.npos) { heard(who, quest_in_korean()); return; }
        if (!e) return;
        a = e + 1;
    }
}
// ---- her list (home_objectives.h)
int list(wchar_t (*row)[96], int room, bool ko) {
    if (!p.begun || room < 2 || (!p.book.knows() && !p.book.seen)) return 0;
    int n = 0;
    wcscpy_s(row[n++], in(kTitle, ko));
    if (!p.book.knows()) { if (may_tell(p.book, p.minute)) return 0; wcsncpy_s(row[n++], 96, in(kSeenList, ko), _TRUNCATE); return n; }
    Told all[16];
    const int many = told(p.book, all, 16);
    static const Said* const head[Pieces] = {&kWhere_, &kWhen_, &kWhat_};
    for (int k = 0; k < Pieces && n < room; ++k) {
        int had = 0;
        for (int i = 0; i < many && n < room; ++i) if (all[i].piece == k) {
            std::wstring s = std::wstring(in(*head[k], ko)) + filled(in(kShort[k][all[i].says], ko), ko);
            if (all[i].voices > 1) { wchar_t v[48]; swprintf_s(v, in(kVoices, ko), int(all[i].voices)); s += v; }
            wcsncpy_s(row[n++], 96, s.c_str(), _TRUNCATE); ++had;
        }
        if (!had) wcsncpy_s(row[n++], 96, (std::wstring(in(*head[k], ko)) + in(kUnknown, ko)).c_str(), _TRUNCATE);
    }
    return n;
}
// mind sea way W H D | hear | tell | come [COURSE [SECOND]] | stop
void test(std::istringstream& s) {
    std::string op;
    s >> op;
    sync();
    if (op == "way") { int w = 0, h = 0, d = 0; s >> w >> h >> d; p.book.way[0] = uint8_t(w % Spots); p.book.way[1] = uint8_t(h % Hours); p.book.way[2] = uint8_t(d % Deeds);
        for (Keeper& k : p.book.keeper) if (!(k.told & 1)) k.says = p.book.way[k.piece]; }
    else if (op == "hear") { for (uint32_t i = 0; i < 3; ++i) heard(3 + i, quest_in_korean()); }
    else if (op == "come") { int c = 0; float at = 0; s >> c >> at; seavoice::load(std::wstring(module_dir()) + L"\\trr_city\\sea"); comes(p.book.way[Where], Course(c % Courses), at); }
    else if (op == "stop") rest();
    else if (op == "tell") { p.shore = 99; p.remark = 0; p.book.passed = 9; }       // the next one by the water says it
    store();
    log("sea: way %d %d %d, heard %d, seen %d, again in %d minutes; the hour is in %.1f h; fog %.2f hush %.2f; spot %d; shore %.0f s", p.book.way[0], p.book.way[1], p.book.way[2],
        p.book.heard, p.book.seen, (std::max)(0, p.book.again - p.minute), until(Hour(p.book.way[When]), p.day, p.hour), p.trial.fog, p.trial.hush, p.trial.spot, p.shore);
}
} }
