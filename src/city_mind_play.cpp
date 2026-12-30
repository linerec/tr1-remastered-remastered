// See city_mind_play.h.
#include "city_gunplay.h" // GUNS
#include "city_folk_joy.h" // JOY folk
#include "nights.h" // JOY night
#include "city_mind_play.h"
#include "city_will.h"
#include "city_body.h" // BODY
#include "city_last_train.h"
#include "city_focus.h"
#include "city_outcry.h"
#include "city_hum_audio.h"
#include "torch.h" // JOY torch
#include "sound.h"
#include "speech.h"
#include "city_feel.h" // FEEL
#include "city_world.h"
#include "city_climb.h"
#include "hook.h"
#if __has_include("city_ground.h")
#include "city_ground.h"
#define FOCUS_PANEL 1
#endif

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <sstream>

#include "city_citizens.h"
#include "city_sound.h"
#include "city_outbreak.h"
#include "city_orders.h"
#include "city_reaction.h"
#include "grip.h"
#include "keys.h"
#include "city_crowd_play.h"
#include "city_game.h"
#include "city_life.h"
#include "city_mind_show.h"
#include "city_small.h"
#include "machines.h"
#include "hud.h"
#include "city_net.h"
#include "city_physics.h"
#include "city_rooms.h"
#include "city_rooms_data.h"
#include "city_trifle.h"
#include "city_tops.h"
#include "city_watch.h"
#include "city_brawl.h" // BRAWL
#include "common.h"
#include "game_tr1.h"
#include "home_daylight.h"
#include "kept_file.h"
#include "pace.h"
#include "shortage.h"
#include "town_day.h"
#include "weather.h"
#include "year.h"
#if __has_include("city_fame.h")             // how far her name has got, by what the player has really finished; city_life.cpp opens it and turns its clock
#include "city_fame.h"
#define MINDS_FAME 1
#endif
#if __has_include("city_rooms_care.cpp")      // the station and the ward have an inside
#include "city_rooms_care.h"
#define MINDS_CELL 1
#endif
#if __has_include("action_key.h")            // who has the action key, and whether she is being carried off just now
#include "action_key.h"
#define MINDS_KEY 1
#endif
#if __has_include("city_thought.h")          // who looks out for her, as the companion has it
#include "city_thought.h"
#define MINDS_WAITS 1
#endif

namespace trmod {
namespace city { unsigned life_look(const walkers::Walker& w); }              // city_life.cpp
namespace mindplay {
void signed_answer(uint32_t,const char*,const char*);       // she has signed, or said no
namespace {
constexpr float kM = 434;
constexpr uint32_t kMagic = 0x464D594B, kVersion = 1, kWatch = 0x48435457;      // "KYMF", "WTCH"
struct Head { uint32_t magic, version, bytes, check; };

struct {
    bool on = false, loaded = false, locked = false;
    walkers::Walkers* folk = nullptr;
    minds::World world;
    minds::Now now;
    double born = -1, saved = 0;
    std::wstring path, later;
    uint32_t with = minds::kNobody;
    double with_until = 0;
    std::vector<double> hurt, laying;                      // by slot: when she last did something to him; since when he has been laying a coat over somebody
    double shot = -1e9, stunt = -1e9, swim = -1e9;
    int fists = 0, held = 0;
    uint32_t talks_with = minds::kNobody;                   // whom she stands and talks with, and since when
    double talks_since = 0;
    bool stepped = false;                                   // the clock has been read once
    bool flash = false;
    ground::Measure measure;
    uint32_t asks=minds::kNobody, shy=minds::kNobody, friend_=minds::kNobody;
    uint32_t encouraged_by=minds::kNobody;
    double asks_until=0, pushed=-1e9, tried=-1e9;
    int shot_day=-1;
    // What somebody will say as soon as he stands before her or beside his neighbour; and who has his mouth open just now.
    Said word;
    odd::Watch watch;
    focus::Crowd* caption = nullptr;
    uint8_t word_how = 0;                                  // fame::Meeting; 0 he may say it at once
    double word_until = 0, speaks_until = 0;
    uint32_t speaks = minds::kNobody;
    uint32_t deeds = 0;
} t;
// Who was killed lies where he fell until they have fetched him: out of the walkers' hands, only a picture.
struct Body { uint32_t id; float x, y, z, yaw; uint8_t act; uint16_t look; double at, minute; bool alive = false; };       // at: seconds; alive: only hurt
std::vector<Body> bodies;
std::vector<mindshow::Tag> made;                           // control thread
struct Shared { std::vector<mindshow::Tag> tags; double when = 0; bool ko = false; } shown;
std::mutex gate;
std::vector<Out> put_out;                                  // under `gate`
struct { float rows[16], proj[16]; float share; double when = 0; int width = 0, height = 0; } g_eye_;

double seconds() {
    LARGE_INTEGER a, r;
    QueryPerformanceCounter(&a);
    QueryPerformanceFrequency(&r);
    return double(a.QuadPart) / double(r.QuadPart);
}
bool wall(const float a[3], const float b[3]) { return cityphys::ray(a, b, cityphys::SEE_FIXED & ~(1u << cityphys::PROP)).hit; }
template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }

// ---- the file
bool write(const std::wstring& path, bool old = true) {
    if (path.empty() || !minds::ready()) return false;
    static std::vector<uint8_t> out;
    // The minds, what the police have against her, and small: THOUGHT, what she has answered them. All or nothing: half of it would be
    // written over the good file. read_in() takes them off again from the end.
    if (!shortage::spare(shortage::Tick, [] {
            minds::save(out);
            fight::keep_signs(out); // BODY
            std::vector<uint8_t> more;
            watch::save(more);
            const uint32_t tail[2] = {uint32_t(more.size()), kWatch};
            out.insert(out.end(), more.begin(), more.end());
            out.insert(out.end(), reinterpret_cast<const uint8_t*>(tail), reinterpret_cast<const uint8_t*>(tail) + sizeof tail);
            small::save(out);
            ground::save(ground::memory(), out);
        })) return false;
    Head h = {kMagic, kVersion, uint32_t(out.size()), 2166136261u};
    for (uint8_t b : out) h.check = (h.check ^ b) * 16777619u;
    return kept::write(path, &h, sizeof h, out.data(), out.size(), old);
}
bool g_not_ours = false;
bool read_in(const std::wstring& path) {
    std::vector<uint8_t> in;
    int was = 0;
    g_not_ours = false;
    const auto looks = [](const std::vector<uint8_t>& v) {
        Head h = {};
        if (v.size() < sizeof h) return kept::Broken;
        std::memcpy(&h, v.data(), sizeof h);
        if (h.magic == kMagic && h.version > kVersion) return kept::Later;
        if (h.magic != kMagic || h.version != kVersion || h.bytes != v.size() - sizeof h) return kept::Broken;
        uint32_t c = 2166136261u;
        for (size_t i = sizeof h; i < v.size(); ++i) c = (c ^ v[i]) * 16777619u;
        return c == h.check ? kept::Whole : kept::Broken;
    };
    kept::Found f = kept::None;
    if (path == t.path) f = kept::read(path, in, 1 << 20, looks, &was);
    else if (kept::bytes(path, in, 1 << 20) == 1 && looks(in) == kept::Whole) f = kept::Good;      // (beside a save: it is only read)
    if (was) log("minds: the file was broken and lies aside; %s", was == 1 ? "the one before it is read" : "they begin anew");
    if (f == kept::NotOurs) { g_not_ours = true; log("minds: a file that is held, or of a later version, is left alone"); }
    if (f != kept::Good) return false;
    const uint8_t* const data = in.data() + sizeof(Head);
    size_t whole = small::load(data, ground::load(ground::memory(), data, in.size() - sizeof(Head)));                          // what stands last is taken off first
    uint32_t tail[2] = {};
    if (whole > sizeof tail) std::memcpy(tail, data + whole - sizeof tail, sizeof tail);
    if (tail[1] == kWatch && tail[0] <= whole - sizeof tail) { whole -= sizeof tail + tail[0]; watch::load(data + whole, tail[0]); }          // since 23 December: what the police still have against her
    else watch::load(nullptr, 0);                           // a file from before: nothing
    whole=fight::read_signs(data,whole); // BODY
    if (minds::load(data, whole)) { t.watch = {}; return true; }
    fight::read_signs(nullptr,0);
    small::forget(); ground::load(ground::memory(), nullptr, 0);
    watch::load(nullptr, 0);
    log("minds: what they remembered was of another town");
    return false;
}
bool read(const std::wstring& path) {
    // Until it is wholly read nothing may be written over it, also when what follows ends early (no memory).
    const bool mine = path == t.path, locked = t.locked;
    if (mine) t.locked = true;
    const bool good = read_in(path);
    if (mine && !g_not_ours) t.locked = locked;
    return good;
}
std::wstring beside(const std::wstring& folder, unsigned long long save) {
    wchar_t s[40];
    swprintf_s(s, L"\\%016llX.kmn", save);
    return folder + s;
}
void find_file() {
    wchar_t root[MAX_PATH] = {};
    if (cfg_testing()) {
        const DWORD n = GetTempPathW(MAX_PATH, root);
        const int id = cfg_int(L"test", L"minds", 0);
        if (n && n < MAX_PATH - 40 && id > 0) t.path = std::wstring(root) + L"TRR-minds-test-" + std::to_wstring(id) + L".bin";
        return;
    }
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", root, MAX_PATH);
    if (!n || n >= MAX_PATH - 40) return;
    t.path = std::wstring(root) + L"\\TRR";
    if (!CreateDirectoryW(t.path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) t.path.clear();
    else t.path += L"\\Kingsmere-minds.bin";
}

void put_her(int x, int y, int z, int room, float yaw);    // city_mind_arrest.inl
void does(uint8_t kind, uint32_t to, float x, float z, uint8_t size = 0) {
    minds::deed({minds::kLara, to, kind, x, z, t.now.minute, size});
    ++t.deeds;
    if (cfg_testing()) log("minds: %s to %d", minds::deed_name(kind), to == minds::kNobody ? -1 : int(minds::as_citizen(to)));
}
// BODY: give the street to the ambulance as before. A knockout stays a walker.
// speed: metres a second of the car. Past 20 it is the legs that meet it, with a force nothing holds against.
bool impact_at(int slot, uint8_t how, float x, float z, bool hurt = false, float speed = 0) {
    const auto& w = minds::body(slot);
    const float dx = w.now.x-x, dz = w.now.z-z, d = (std::max)(1.f,std::hypot(dx,dz));
    const float power = hurt ? 80.f : 100.f + (std::max)(0.f,speed-12.5f)*10.7f;
    return fight::strike(w.id,{minds::kLara,power < 180 ? fight::Chest : w.id&1 ? fight::LegL : fight::LegR,how == 2 ? fight::ByCar : fight::Bullet,
        power,{dx/d,0,dz/d},{w.now.x,w.now.y+520,w.now.z}});
}
}
bool lay_down(int slot, uint32_t from, uint8_t how, bool alive) {
    if (!t.on || slot < 0 || slot >= t.folk->size()) return false;
    const auto w = (*t.folk)[slot];
    const uint32_t who = from == minds::kLara || from == minds::kNobody ? from : minds::as_who(from);
    if (alive ? !minds::run_down(w.id,who,t.now.minute,w.now.x,w.now.z)
              : !minds::killed(w.id,who,t.now.minute,w.now.x,w.now.z,how)) return false;
    ++t.deeds;
    Body b = {w.id,w.now.x,w.now.y,w.now.z,w.now.yaw,city::ActHitBack,uint16_t(city::life_look(w)),t.now.seconds,t.now.minute,alive};
    walkers::Handover h;
    t.folk->take(slot,h);
    bodies.push_back(b);
    watch::lies(w.id,minds::latest(),b.x,b.z,b.yaw,alive);
    return true;
}
} }
#include "sea_play.inl"
namespace trmod { namespace mindplay { namespace {
#include "city_episode.inl"
#include "city_odd_play.inl"
// mind fame BITS [SETTING] | mind deed KIND [METRES] | mind show 0..2 | mind killing 0..1 | mind kill [METRES] | mind scene | mind law | mind small | mind mishap bag|purse | mind to item|owner | mind hurt [METRES] | mind errand | mind who | mind state
void test(const char* cmd) {
    std::istringstream in(cmd);
    std::string op, name;
    in >> op;
    if (op == "rewind") { episode::test(in); return; }
    if (op == "show") { int n = 0; in >> n; hooks().show = n; }
#ifdef MINDS_FAME
    else if (op == "fame") { unsigned bits = 0; int setting = -1; in >> bits >> setting; fame::rehearse(bits, setting); }       // as if these chapters were finished; for tests
#endif
    else if (op == "sea") { seaplay::test(in); return; }
    else if (op == "killing") { int n = 0; in >> n; hooks().killing = n != 0; }
    else if (op == "blood") { int n = 0; in >> n; fight::blood = (std::clamp)(n, 0, 3); }
    else if (op == "takes" && t.folk && t.world.book) {       // mind takes HOW [METRES]: the nearest grown one does it to her (brawl::Choice)
        int how = brawl::Threat, best = -1;
        float reach = 6;
        in >> how >> reach;
        for (int i = 0; i < t.folk->size(); ++i) {
            const auto& w = (*t.folk)[i];
            const float d = std::hypot(w.now.x - t.now.x, w.now.z - t.now.z) / kM;
            if (w.doing != walkers::Away && d < reach && t.world.book->age(w.id) >= 20 && t.world.book->age(w.id) < 60) { reach = d; best = i; }
        }
        log("minds: takes %d by %d at %.1f m: %d", how, best < 0 ? -1 : int((*t.folk)[best].id), reach, best >= 0 && brawl::takes((*t.folk)[best].id, brawl::Choice(how)));
        return;
    }
    else if (op == "mishap") { in >> name; trifle::rehearse(name == "purse" ? trifle::Purse : trifle::Bag); return; }
    else if (op == "to" && t.folk && tr1::lara_item()) {    // to item | to owner: beside it, looking at it
        in >> name;
        trifle::Item list[8];
        float x = 0, z = 0;
        if (name == "owner") {
            const int s = trifle::whose() == ~0u ? -1 : t.folk->slot_of(trifle::whose());
            if (s < 0) { log("minds: nobody has lost anything"); return; }
            x = (*t.folk)[s].now.x; z = (*t.folk)[s].now.z;
        } else {
            if (!trifle::items(list, 8)) { log("minds: nothing lies about"); return; }
            x = list[0].x; z = list[0].z;
        }
        const float u = x - 1.1f * kM * t.now.lx, v = z - 1.1f * kM * t.now.lz;
        put_her(int(u) + city::kX * 1024, int(2560 - t.world.net->height(u, v)) - 8, int(v) + city::kZ * 1024, at<int16_t>(tr1::lara_item(), tr1::ITEM_ROOM), std::atan2(x - u, z - v));
        return;
    }
    else if (op == "small") { log("minds: small: %s", trifle::tell()); return; }
    else if (op == "law") { log("minds: law %.0f s: %s", t.now.seconds, watch::tell().c_str()); return; }
    else if (op == "hurt" && t.folk) {                     // the nearest grown one is knocked down, as by a car
        int best = -1;
        float reach = 6;
        in >> reach;
        for (int i = 0; i < t.folk->size(); ++i) { const auto& w = (*t.folk)[i]; const float d = std::hypot(w.now.x - t.now.x, w.now.z - t.now.z) / kM; if (w.doing != walkers::Away && d < reach && t.world.book->age(w.id) >= 18) { reach = d; best = i; } }
        if (best < 0 || !impact_at(best, 2, t.now.x, t.now.z, true)) log("minds: nobody is hurt");
    }
    else if (op == "scene" && t.folk && !bodies.empty()) {     // where they are round the last one who fell, and what falls to them
        const Body& b = bodies.back();
        int in_[6] = {}, lot[128] = {}, walk = 0, run = 0;
        for (int i = 0; i < t.folk->size(); ++i) {
            const auto& w = (*t.folk)[i];
            const float d = std::hypot(w.now.x - b.x, w.now.z - b.z) / kM;
            if (w.doing == walkers::Away || d > 30) continue;
            int phase = 0;
            ++in_[d < 4 ? 0 : d < 8 ? 1 : d < 13 ? 2 : d < 20 ? 3 : 4];
            ++lot[uint8_t(minds::lot_name(i, phase)[0]) & 127];
            walk += w.doing == walkers::Walk || w.doing == walkers::Hurry;
            run += w.doing == walkers::Run;
        }
        log("minds: scene %.0f s: under 4 m %d, 8 m %d, 13 m %d, 20 m %d, 30 m %d; walk %d run %d; ring %d off %d child %d flees %d help %d keep %d call %d late %d", t.now.seconds - b.at, in_[0], in_[1], in_[2], in_[3], in_[4], walk, run, lot[int('r')], lot[int('o')], lot[int('c')], lot[int('f')], lot[int('h')], lot[int('k')], lot[int('p')], lot[int('l')]);
        return;
    }
    else if ((op == "deed" || op == "kill") && minds::ready() && t.folk) {
        float reach = 6;
        if (op == "deed") in >> name;
        in >> reach;
        int best = -1;
        for (int i = 0; i < t.folk->size(); ++i) { const auto& w = (*t.folk)[i]; const float d = std::hypot(w.now.x - t.now.x, w.now.z - t.now.z) / kM; if (w.doing != walkers::Away && d < reach && (op == "deed" || t.world.book->age(w.id) >= 18)) { reach = d; best = i; } }
        if (op == "kill") { if (best < 0 || !impact_at(best, 1, t.now.x, t.now.z)) log("minds: nobody is killed"); }
        for (int k = 1; k < minds::DeedKinds; ++k) if (name == minds::deed_name(uint8_t(k))) does(uint8_t(k), best < 0 ? minds::kNobody : minds::as_who((*t.folk)[best].id), t.now.x, t.now.z);
    }
    const auto s = minds::stats();
    minds::Candidate six[6];
    const int n = minds::candidates(six, 6);
    log("minds: %.3f ms a step, worst %.2f; %d watched, %d near, %d traces, %d words of news, %d scenes, %u deeds of hers; %.1f MB; six:", s.ms, s.worst, s.watched, s.near_, s.traces, s.news, s.played, t.deeds, double(s.bytes) / 1048576);
    for (int i = 0; i < n; ++i) {
        const auto f = minds::state(six[i].citizen, t.now.minute);
        const std::wstring w = minds::mood_word(f.mood, false) + L"; " + minds::why_words(six[i].citizen, f, false);
        log("minds:   k%05u %.0f %ls", six[i].citizen, six[i].score, w.c_str());
    }
}
}

namespace {
ground::Want wants(uint32_t who){
    const auto& b=*t.world.book;
    const auto& n=t.now;
    ground::Want h;
    h.age=b.age(who);h.courtesy=b.courtesy(who);
    if(auto tr=b.temper(who)){h.courage=tr[1];h.talk=tr[3];}
    minds::Glance here{};
    const auto bond=minds::glance(minds::slot_of(who),here) && here.bond?*here.bond:minds::bond(who);
    h.met=bond.talks>0;h.liking=bond.liking;h.admiration=bond.admiration;
    h.busy=n.riding || n.talking || n.busy;h.armed=n.armed;h.runs=std::hypot(n.vx,n.vz)>3.2f*kM;
    h.rain=n.rain>.3f;h.fame=fame::step();
    const int slot=minds::slot_of(who);
    if(slot>=0){
        const auto& w=minds::body(slot);
        h.hurry=w.doing==walkers::Hurry;
        h.company=w.with>=0 && w.with<minds::bodies() && minds::body(w.with).doing!=walkers::Away;
    }
    return h;
}
uint32_t dispute(uint32_t who){
    const auto& a=ground::memory();
    const auto& b=*t.world.book;
    const int day=citizens::day_of_year(int(t.now.minute/1440));
    for(int i=a.n-1;i>=0;--i){
        const auto& own=a.kept[i];
        if(own.citizen!=who || !own.about || (own.claim!=ground::Hot && own.claim!=ground::Slipped))continue;
        if(t.now.minute-own.minute>7*1440 || t.now.minute-own.minute<60)return 0;
        for(int j=a.n-1;j>=0;--j){
            const auto& other=a.kept[j];
            if(other.about!=own.about || other.claim==own.claim || other.subject!=ground::Event ||
               (other.claim!=ground::Hot && other.claim!=ground::Slipped) || t.now.minute-other.minute<60 ||
               t.now.minute-other.minute>7*1440 || other.citizen>=uint32_t(b.citizens()))continue;
            if(b.has(who,other.citizen,citizens::RMarriedTo,day) || b.has(who,other.citizen,citizens::RHasForBestFriend,day) ||
               b.has(who,other.citizen,citizens::RSiblingOf,day))return own.about;
        }
        break;
    }
    return 0;
}
float wish(uint32_t c,const char* key,int strength){
    if(!t.measure.permits(t.now.seconds,true))return 0;
    auto h=wants(c);
    h.urgency=strength;
    const auto result=ground::weigh(h,key);
    return result.dare?float(result.drive-result.cost):0;
}
}
#include "city_hum_play.inl"
void open(const wchar_t* folder, const traffic::Net& net, walkers::Walkers& folk, citizens::Citizens& book, traffic::Traffic* cars, const walkers::Indoor* (*within)(int& n)) {
    close();
    t.world.book = &book;
    t.world.approach = &wish;
    t.world.dispute = &dispute;
    t.world.told = &book;
    t.world.net = &net;
    t.world.folk = &folk;
    t.world.wall = &wall;
    t.world.indoors = within;
#ifdef MINDS_FAME
    t.world.exposure = &fame::exposure;
    t.world.known = &fame::step;
#endif
#ifdef MINDS_WAITS
    t.world.waits = [](minds::Waiting* out, int room) {
        int n = 0;
        const thought::Wait* const w = thought::waits(n);
        n = w ? (std::min)(n, room) : 0;
        for (int i = 0; i < n; ++i) out[i] = {w[i].citizen, w[i].from, w[i].to, w[i].place, w[i].why};
        return n;
    };
#endif
    watch::World w;
    w.book = &book; w.net = &net; w.cars = cars; w.folk = &folk;
    watch::open(w);
    watch::join(t.world);
    trifle::World s;
    s.book = &book; s.net = &net; s.folk = &folk;
    s.pay = [](int pence) { return machines::pay(pence); }; // JOY account
    trifle::open(s);
    trifle::join(t.world);
    brawl::join(t.world); // BRAWL
    if (!minds::open(folder, t.world, trmod::log)) { trifle::close(); watch::close(); return; } // JOY net
    t.folk = &folk;
    // GUNS: two shooters can seek cover between bursts.
    folk.think_with({&fight::move, &fight::where, &minds::called, &minds::altered, &city::folk::clearances, &minds::duty}); // JOY folk
    t.on = true;
    humTick=nearCount=0;
    hum::reset(book.citizens(),391,chat_person);
    hum_audio::feed={hum::recordings,hum::sounding,hum::groups,hum::master,city::folk::recordings,city::folk::sounding};
    outcry_audio::feed={outcry::recordings,outcry::sounding,outcry::crowd,fight::shock};
    fight::street(&t.world,&t.now); // BODY
    t.born = seconds();
    find_file();
    if (!t.path.empty()) read(t.path);
    if (!t.later.empty()) { read(t.later); t.later.clear(); }
    t.saved = 0;                    // n.seconds counts from t.born
    hooks().test = &test;
    log("minds: on, %.1f MB, %d cards", double(minds::stats().bytes) / 1048576, minds::cards());
}
namespace { void night_over(); }
bool outbreak_hit(const fight::Hit& h,const float* d) { // GUNS: the outbreak keeps its own rules
    if(!episode::e.g.hostile(int(h.citizen))) return false;
    const int i=t.folk->slot_of(h.citizen);
    if(i<0) return false;
    episode::impact(i,reaction::Zone(int(h.part)+1),d[0],d[2],t.now.x,t.now.z);
    return true;
}
void episode_tick() { if (t.on) episode::clock_step(); }
bool struggling() {
    const auto& g = episode::e.g;
    return g.active() && (g.grip >= 0 || g.ticks < episode::e.afterGrip);
}
bool no_conversation(uint32_t citizen) {
    if (brawl::leaves(citizen)) return true; // BRAWL
    const auto& g = episode::e.g;
    return g.active() && g.valid(int(citizen)) &&
           (g.people[citizen].state == outbreak::Turned || g.people[citizen].state == outbreak::Down);
}
void close() {
    hum_audio::feed={};hum::recordings(nullptr);city::folk::recordings(nullptr);
    outcry_audio::feed={};
    fight::street(nullptr,nullptr); // BODY
    fight::streets(nullptr,nullptr); // GUNS
    episode::reset();
    if (t.on && !t.locked) write(t.path);              // (says no when there is no memory for it: kept_file.h, write())
    night_over();
    if (t.folk) t.folk->think_with({});
    brawl::reset(); // BRAWL
    minds::close();
    ground::load(ground::memory(),nullptr,0);
    trifle::close();
    seaplay::close();
    watch::close();
    const std::wstring later = t.later;
    t = {};
    t.later = later;
    const std::lock_guard<std::mutex> hold(gate);
    shown.tags.clear();
    bodies.clear();
}
namespace {
bool train_remark() {
    static double next = 0;
    const auto& n = t.now;
    if (next > n.seconds + 100) next = 0;
    if (n.seconds < next || n.busy || n.riding || n.room >= 0 || n.armed || t.word.who != minds::kNobody) return false;
    next = n.seconds + 4;
    if (!lasttrain::stage.leaves && lasttrain::book.gift != lasttrain::Courier) return false;
    for (int i = 0; i < t.folk->size(); ++i) {
        const auto& w = (*t.folk)[i];
        if (w.doing == walkers::Away || std::abs(w.now.y-n.y) > 600 || std::hypot(w.now.x-n.x,w.now.z-n.z) > 2.8f*kM) continue;
        const int k = lasttrain::passing(w.id,int(n.minute));
        if (k < 0) continue;
        t.word = {w.id,lasttrain::word(k,quest_in_korean()),false,true};
        next += 90;
        return true;
    }
    return false;
}
// The twelve original recordings share the street dialogue channel.
void old_voice() {
    static uint32_t key=0,handle=0,who=~0u;
    const auto* c=outcry::mouth(who);
    if(handle && (!c || c->key!=key || t.now.busy)) {speech::stop(handle,18);handle=0;}
    if(!handle) c=outcry::caption();
    if(!c || c->line<outcry::GetDown || t.now.busy) return;
    float p[]={c->p[0]+city::kX*1024,2560-c->p[1],c->p[2]+city::kZ*1024};
    if(handle) {speech::move(handle,p);return;}
    if(key==c->key) return;
    key=c->key;who=c->id;
    const char* v=c->voice<6?"woman":c->voice<8?"older_woman":c->voice<14?"man":"older_man";
    char bytes[128];
    if(WideCharToMultiByte(CP_UTF8,0,outcry::lines[c->line].en,-1,bytes,sizeof bytes,nullptr,nullptr)) {
        auto line=speech::key(v,bytes);
        outcry::legacy_length(key,speech::length_ms(line));
        handle=speech::say(line,p,speech::Face);
    }
}
void somebody_says() {                                      // the police first, then whoever has his purse back; before anybody's remark about the weather
    watch::Said s;
    trifle::Said q;
    if (watch::says(s)) t.word = {s.who, quest_in_korean() ? s.ko : s.en, s.loud, true};
    else if (brawl::says(s.who,s.en,s.ko)) t.word = {s.who, quest_in_korean() ? s.ko : s.en, true, true}; // BRAWL
    else if (trifle::says(q)) t.word = {q.who, quest_in_korean() ? q.ko : q.en, false, true};
    else {
        const wchar_t* text=nullptr;uint32_t who;
        if(will::caption(who,text,quest_in_korean())) t.word={who,text,false,true};
        else if(!train_remark()) return;
    }
    t.word_how = 0;
    t.word_until = t.now.seconds + 5;
}
void small_things(const Her& her, const minds::Now& n) {
    trifle::Her h;
    h.x = her.x; h.z = her.z; h.vx = her.vx; h.vz = her.vz; h.yaw = her.yaw;
    h.riding = her.riding; h.armed = n.armed; h.rain = n.rain;
    const city::Footing f = city::footing();
    h.on_car = !her.riding && (f.on == city::Footing::Parked || f.on == city::Footing::InTraffic || f.on == city::Footing::Home);
    h.room = city::rooms_here();
    h.roof = h.room >= 0 || will::shelter() ||  city::shelter() > .5f;
    if (h.room >= 0) { uint32_t who[12]; h.guests = city::rooms_near(her.x + city::kX * 1024.f, 2560 - her.y, her.z + city::kZ * 1024.f, 20 * kM, who, 12); }
    if (uint8_t* const lara = tr1::lara_item()) {           // a jump of any kind, a roll, a swallow dive, a handstand
        static bool was = false;
        const int s = at<int16_t>(lara, tr1::ITEM_STATE);
        const bool up = s == tr1::ST_FORWARD_JUMP || (s >= tr1::ST_BACK_JUMP && s <= tr1::ST_UP_JUMP) || s == 23 || s == 45 || s == 52 || s == 54;
        const bool climbs=city::climb::busy() || s==tr1::ST_HANG || s==tr1::ST_HANG_UP || (s>=59 && s<=64);
        will::posture(s==tr1::ST_STOP && at<int16_t>(lara,tr1::ITEM_GOAL)==tr1::ST_STOP,
                      s==tr1::ST_RUN,climbs || up);
        h.leaps = up && !was;
        will::observed(h.leaps && (s==23 || s==45 || s==52 || s==54));
        was = up;
    }
    trifle::step(h, n);
}
}
void before(const Her& her, const walkers::Scene& scene) {
    if (!t.on) return;
    minds::Now& n = t.now;
    const int ticks = daylight::clock_ticks().load(std::memory_order_relaxed), lit = weather::light_ticks(ticks);
    // By the calendar the year keeps, wherever it has been turned to. If the clock is held, feelings still pass: three seconds are a minute.
    if (scene.minute == n.minute) { if (++t.held >= 90) { t.held = 0; minds::pass(1); } } else t.held = 0;
    if (t.stepped && std::fabs(scene.minute - n.minute) > 40) {              // she has slept, or waited for an hour: what was going on in the street is long over
        t.watch = {};
        minds::leapt();
        watch::leapt();
        brawl::reset(); // BRAWL
        trifle::leapt();
        fight::clear_bodies(); // BODY
        bodies.clear();
    }
    t.stepped = true;
    n.minute = scene.minute;
    auto& view = focus::street();
    n.seconds = view.seconds ? view.seconds() : seconds() - t.born;
    view.killing = hooks().killing.load(std::memory_order_relaxed);
    view.can = city::life_can;
    if (auto info = tr1::lara_info()) n.armed = at<int16_t>(info,tr1::INFO_GUN_STATUS)==4;
    n.x = her.x; n.y = her.y; n.z = her.z; n.vx = her.vx; n.vz = her.vz; n.yaw = her.yaw;
    n.ex = her.ex; n.ez = her.ez; n.lx = her.lx; n.lz = her.lz;
    n.rain = scene.rain; n.snow = weather::snow(); n.fog = weather::fog(); n.wind = weather::wind();
    n.dark = (std::min)(1.f, daylight::sample(lit).lamps * 1.2f);
    n.riding = her.riding;
    n.room = city::rooms_here();
    n.talking = n.seconds < t.with_until;
    n.with = n.talking ? t.with : minds::kNobody;
    n.busy = n.talking || quest_staged() || machines::busy();
    // Somebody one has stood and talked with is no stranger the day after. A companion writes more than that into him (city_thought.cpp), and then this is not needed.
    if (n.talking) { if (t.talks_with != t.with) { t.talks_with = t.with; t.talks_since = n.seconds; } }
    else if (t.talks_with != minds::kNobody) {
        const minds::Bond b = minds::bond(t.talks_with);
        if (n.seconds - t.talks_since > 8 && !(b.talks && n.minute - b.last < 30 && n.minute >= b.last)) {
            minds::Talk said = {};
            said.trust = said.respect = 1; said.liking = b.liking < -12 ? 4 : 3;        // that she has come up to him at all
            said.feel[minds::Joy] = 5; said.feel[minds::Fondness] = 5;
            said.kind = minds::Talked;
            minds::talked(t.talks_with, n.minute, said);
        }
        t.talks_with = minds::kNobody;
    }
    small_things(her, n);
    view.lost = trifle::whose();
    if (n.room >= 0) { // FEEL
        const char* room = city::rooms_name(n.room);
        if (room && (!std::strcmp(room,"kc_drain") || !std::strcmp(room,"kc_storm"))) fight::stained(fight::Stench,1);
    }
    outcry::clock(n.seconds,n.x,n.z,n.armed,outcry::strong_words.load());
    minds::step(n);
    fight::body_step(1.f/30); // BODY
    fight::stained(fight::BloodOnHer, fight::on_her);
    if (!t.folk->diverted) t.folk->diverted = [](const walkers::Walker& w) { return fight::still(w.id); };
    if (!t.folk->injury) t.folk->injury = [](uint32_t id) {
        hum::Role role;
        float scale=hum::role(id,role) && role.phone?(role.stop?0.f:.78f):1.f;
        return fight::pace(id)*scale;
    };
    fight::streets(&t.world,&n); // GUNS
    fight::guns_step(1.f/30);
    neighbours();
    watch::step(n);
    brawl::step(1.f/30); // BRAWL
    seaplay::tick(n, her.yaw);
    outcry::step();
    conversations(scene);
    old_voice();
    somebody_says();
    if (n.seconds > t.saved + 120) {
        t.saved = n.seconds;
        static bool told = false;
        if (!t.locked && !t.path.empty() && !write(t.path) && !told) { log("minds: could not save (%lu); tried again every two minutes", GetLastError()); told = true; }
    }
}
#ifdef MINDS_FAME
void will_say(uint32_t who, const std::wstring& text, uint8_t how) {
    if (text.empty()) return;
    t.word = {who, text};
    t.word_how = how;
    t.word_until = t.now.seconds + (how ? 16 : 5);         // he may have to walk up to her first; after that the moment is gone
}
// Stillness is not consent. The caller reports the choice once on closing the panel.
void signed_answer(uint32_t c,const char*,const char* answer){
    if(std::strcmp(answer,"signed") && std::strcmp(answer,"refused"))return;
    const bool yes=!std::strcmp(answer,"signed");
    does(yes?minds::Signed:minds::Refused,minds::as_who(c),t.now.x,t.now.z);
    fame::signed_(c,t.now.minute,yes);
}
void recognised(const Her& her) {
    auto& stage=focus::town();
    if(t.now.armed || stage.active() || stage.bad_day==int(t.now.minute/1440))return;
    const double now=t.now.seconds;
    const float speed=std::hypot(her.vx,her.vz)/kM;
    if(const auto* err=minds::errand();err && *err->purpose){
        if(!t.now.busy && !t.now.armed && !t.now.talking && !her.riding && speed<3.2f &&
           t.measure.permits(now,true) && ground::invite(err->citizen,"",err->purpose,
               minds::why_kind(err->why)==minds::WhyDeed?minds::why_what(err->why):0,nullptr)){
            t.measure.spoken(now,true);
            minds::errand_done(true);
        }
        return;
    }
    if(t.asks!=minds::kNobody){
        const int i=minds::slot_of(t.asks);
        if(i<0 || t.now.armed || t.now.busy || t.now.talking || t.shot_day==int(t.now.minute/1440) || now>t.asks_until || speed>=3.2f || her.riding)t.asks=minds::kNobody;
        else if(t.measure.permits(now,fame::step()<3) && std::hypot(minds::body(i).now.x-her.x,minds::body(i).now.z-her.z)<2.5f*kM &&
                ground::invite(t.asks,"famous_face","autograph",0,signed_answer)){
            t.measure.spoken(now,fame::step()<3);t.asks=minds::kNobody;
        }
        return;
    }
    if(now-t.tried<.32)return;
    t.tried=now;
    if(t.friend_!=minds::kNobody && now-t.pushed>2){
        if(!t.now.armed && !t.now.busy)will_say(t.shy,quest_in_korean()?L"\ubabb \ud574. \ubc14\uc058\uc2e0 \uac83 \uac19\uc544.":L"I can't. She's busy.",0);
        t.friend_=minds::kNobody;
    }
    int crowd = 0, best = -1;
    float least = 12;
    static uint32_t turn = 0;
    ++turn;
    for (int i = 0; i < minds::bodies(); ++i) {
        const auto& w = minds::body(i);
        if (w.doing == walkers::Away || minds::indoors(i) != (t.now.room >= 0)) continue;       // not through the wall
        const float d = std::hypot(w.now.x - her.x, w.now.z - her.z) / kM;
        if (d > 12) continue;
        ++crowd;
        const float ahead = std::sin(w.now.yaw) * (her.x - w.now.x) + std::cos(w.now.yaw) * (her.z - w.now.z);
        if (ahead < 0 && d > 2) continue;                   // she is behind him
        const float score = d + 6 * float((uint32_t(w.id) * 2654435761u + turn * 40503u) >> 24) / 255;          // not always the nearest
        if (score < least) { least = score; best = i; }
    }
    if (best < 0) return;
    fame::Her h;
    h.x = her.x; h.z = her.z; h.speed = speed; h.riding = her.riding; h.talking = t.now.talking; h.armed = t.now.armed;
    fame::Sight sight;
    sight.metres = std::hypot(minds::body(best).now.x - her.x, minds::body(best).now.z - her.z) / kM;
    sight.rain = t.now.rain; sight.dark = t.now.dark; sight.fog = t.now.fog; sight.crowd = crowd; sight.helmet = her.riding;
    const uint32_t who = minds::body(best).id;
    const fame::Meeting how = fame::meeting(who, t.now.minute, now, h, sight);
    if(how==fame::NoMeeting)return;
    if(how==fame::Glance || how==fame::ChildStares){
        if(minds::recognises(best,uint8_t(how)))fame::met(who,t.now.minute,how);
        return;
    }
    if(!t.measure.permits(now,fame::step()<3))return;
    auto want=wants(who);
    want.fan=t.world.book->fan(who,citizens::FigLara);
    want.recognises=true;
    want.exposure=int(100*fame::exposure(who,t.now.minute));
    want.unsafe=t.shot_day==int(t.now.minute/1440);
    want.nudged=who==t.shy && want.company && t.encouraged_by==minds::body(minds::body(best).with).id &&
        now-t.pushed>=120 && now-t.pushed<300;
    const auto decision=ground::weigh(want,"autograph");
    // Friends who nudge each other, or a fan with nobody by: the street plays it, and the panel opens when he asks.
    if((decision.dare || (decision.hesitate && want.company)) && minds::bond(who).admiration>=75 && t.world.book->age(who)>=18 &&
       !t.now.busy && speed<1.5f && stage.open({"famous_face",stage.now.her,0,who},stage.now)){
        fame::met(who,t.now.minute,how);
        t.measure.spoken(now,fame::step()<3);
        return;
    }
    if(!decision.dare){
        if(!decision.hesitate || (t.shy==who && now-t.pushed<300))return;
        t.shy=who;t.pushed=now;t.encouraged_by=minds::kNobody;
        minds::Perform p;
        p.act=city::ActThink;p.then=city::ActLookRound;p.look=minds::LookLara;p.passing=true;p.first=1;p.seconds=2;
        minds::perform(who,p);
        if(want.company){
            const auto other=minds::body(minds::body(best).with).id;
            const int day=citizens::day_of_year(int(t.now.minute/1440));
            if(t.world.book->has(who,other,citizens::RFriendOf,day) || t.world.book->has(who,other,citizens::RHasForBestFriend,day)){
                t.encouraged_by=other;
                t.friend_=other;
                will_say(other,quest_in_korean()?L"\uac00\uc11c \ubb3c\uc5b4\ubd10.":L"Go on, ask her.",0);
            }
        }
        return;
    }
    if(!minds::recognises(best,fame::AsksName))return;
    fame::met(who,t.now.minute,fame::AsksName);
    t.asks=who;t.asks_until=now+18;
    if(cfg_testing())log("talk: k%05u autograph because fan drive %d > cost %d",who,decision.drive,decision.cost);
}
#endif
namespace { bool night_step(); void the_houses(); void hold_her(bool on); }
void after(const Her& her) {
    if (!t.on) return;
    episode::play(her);
    const auto& folk = *t.folk;
    const double now = t.now.seconds;
    if (t.hurt.size() != size_t(minds::bodies())) { t.laying.assign(size_t(folk.size()), -1); t.hurt.assign(size_t(minds::bodies()), -1e9); }
    for (int i = 0; i < folk.size() && !bodies.empty(); ++i) {              // the coat leaves his arm when he is well into it
        double& since = t.laying[size_t(i)];
        if (folk[i].doing == walkers::Away || folk[i].act != city::ActCover) { since = -1; continue; }
        if (since < 0) since = now;
        if (now - since > .6 * city::people_lasts(city::life_look(folk[i]), city::ActCover))
            for (const Body& b : bodies) if (std::hypot(b.x - folk[i].now.x, b.z - folk[i].now.z) < 4 * kM) minds::cover(b.id);
    }
    const float speed = std::hypot(her.vx, her.vz);
    int close_ = 0, neighbour = -1;
    bool bump = false;
    float least = 5*kM;
    for (int i = 0; i < minds::bodies(); ++i) {
        const auto& w = minds::body(i);
        if (w.doing == walkers::Away || minds::indoors(i) != (t.now.room >= 0)) continue;
        const float dx = w.now.x - her.x, dz = w.now.z - her.z, d = std::hypot(dx, dz);
        if (d > 16 * kM || std::fabs(w.now.y - her.y) > 2 * kM) continue;
        if (episode::e.g.hostile(int(w.id))) {
            if (her.riding && w.struck && speed > 4*kM) episode::e.g.strike(int(w.id),4,false,true);
            continue;
        }
        ++close_;
        if (d < least) { least=d; neighbour=i; }
        if (now - t.hurt[size_t(i)] < 9) continue;
        const auto to = minds::as_who(w.id);
        if (her.riding) {
            if (w.struck && speeds::old(speed) > 12.5f * kM && impact_at(i, 2, her.x, her.z, false, speeds::old(speed) / kM)) { t.hurt[size_t(i)] = now + 20; continue; }
            // At a walking pace he is only cross; above that he does not get up by himself. A child always gets out of the way in time.
            if (w.struck && speeds::old(speed) > 6.5f * kM && impact_at(i, 2, her.x, her.z, true)) { t.hurt[size_t(i)] = now + 20; continue; }
            if (w.struck) { t.hurt[size_t(i)] = now + 20; does(minds::NearMiss, to, w.now.x, w.now.z); }
            else if (w.leapt) { t.hurt[size_t(i)] = now; does(minds::NearMiss, to, w.now.x, w.now.z, uint8_t((std::min)(80.f, 24 + 3 * speeds::old(speed) / kM))); }
            else if (her.wet > .5f && speed > 7 * kM && d < 3.4f * kM && d > 1.1f * kM) { t.hurt[size_t(i)] = now + 10; does(minds::Splashed, to, w.now.x, w.now.z); }
        } else if (t.world.book->age(w.id) < 18) continue; // BRAWL
        else if (w.touch == 2 || (city::crowd_strength() <= 0 && d < .66f * kM && speed > 2.3f * kM && dx * her.vx + dz * her.vz > .3f * d * speed)) {       // she runs into him
            t.hurt[size_t(i)] = now;
            bump=true;
            does(minds::Shove, to, w.now.x, w.now.z, uint8_t((std::min)(44.f, 12 + 7 * speed / kM)));
        } else if (w.touch == 1 && t.world.book->age(w.id) >= 18) {                          // a shoulder, a hand: nothing. The fourth on the same man in twenty seconds is meant for him
            static struct { uint32_t who; int n; double from; } brushed[12];
            auto* q = brushed;
            for (auto& o : brushed) { if (o.who == w.id && now - o.from < 20) { q = &o; break; } if (o.from < q->from) q = &o; }
            if (q->who != w.id || now - q->from >= 20) { q->who = w.id; q->n = 0; q->from = now; }
            if (++q->n >= 4 || hum::enough(w.id)) { q->n = 0; t.hurt[size_t(i)] = now; does(minds::Shove, to, w.now.x, w.now.z, 14); }
        }
    }
    // What she does that anybody can see.
    uint8_t* const it = tr1::lara_item();
    uint8_t* const info = tr1::lara_info();
    const int gun = at<int16_t>(info, tr1::INFO_GUN_STATUS), state = at<int16_t>(it, tr1::ITEM_STATE);
    t.now.armed = gun == 4;
    const bool flash = at<int16_t>(info, tr1::INFO_RIGHT_FLASH) > 0 && gun == 4;
    if (flash && !t.flash) {
        t.shot_day=int(t.now.minute/1440);
        if (!episode::defence() && now<=t.shot+14) focus::town().fired(now);
        // GUNS: FireWeapon has already traced every round, including her left hand.
    }
    t.flash = flash;
    if (flash && !episode::defence() && now > t.shot + 3) {
        if (now > t.shot + 14) does(minds::Shot, minds::kNobody, her.x, her.z);
        t.shot = now;
    }
    oddities(her,it,info,state,gun,neighbour,bump);
    if (state == 54 && close_ && now > t.stunt + 40) { t.stunt = now; does(minds::Stunt, minds::kNobody, her.x, her.z); }
    if (focus::street().submerged && now > t.swim + 90) { t.swim = now; does(minds::Swim, minds::kNobody, her.x, her.z); }
#ifdef MINDS_FAME
    recognised(her);
#endif
    hold_her(night_step());
    the_houses();
    for (int i = 0; i < 6; ++i) {                          // the doors of their cars, while somebody gets out or in
        int slot = -1;
        uint8_t bits = 0;
        if (int(t.now.seconds * 30) % 6 == 0 && watch::doors(i, slot, bits)) city::life_doors(slot, bits);
    }
    if (int(t.now.seconds * 30) % 6 == 0 && watch::stats().officers) for (int i = 0; i < folk.size(); ++i) {              // those of them who are on the carriageway: the drivers are told
        const auto& w = folk[i];
        const int l = w.doing != walkers::Away && watch::busy_with(w.id) ? t.world.net->lies(w.now.x, w.now.z) : -1;
        if (l >= 0 && l & 8) city::life_block(0x77000000u + w.id, w.now.x + city::kX * 1024.f, w.now.z + city::kZ * 1024.f, .5f * kM, .5f);
    }
    {   // cones and tape, for whoever draws them
        watch::Thing list[40];
        const int n = watch::things(list, 40);
        for (int i=0;i<n && list[i].length<0;++i) // BRAWL
            city::life_block(0x78000000u+i,list[i].x+city::kX*1024.f,list[i].z+city::kZ*1024.f,.54f*kM,.3f,false);
        const std::lock_guard<std::mutex> hold(gate);
        put_out.clear();
        for (int i = 0; i < n; ++i) put_out.push_back({list[i].kind, {list[i].x, t.world.net->height(list[i].x, list[i].z), list[i].z}, list[i].yaw, list[i].length});
        Out gear={}; // BRAWL
        gear.kind=uint8_t(brawl::equipment(gear.p,gear.yaw));
        if (gear.kind) put_out.push_back(gear);
        trifle::Item things[8];
        const int m = trifle::items(things, 8);
        for (int i = 0; i < m; ++i) put_out.push_back({uint8_t(8 + things[i].kind), {things[i].x, t.world.net->height(things[i].x, things[i].z), things[i].z}, things[i].yaw, 0});
    }
    // Over their heads.
    if (hooks().show.load(std::memory_order_relaxed) > ShowNothing) {
        const bool ko = quest_in_korean();
        mindshow::gather(folk, t.now, t.world, her.ey, hooks().show.load(std::memory_order_relaxed), ko, made);
        const std::lock_guard<std::mutex> hold(gate);
        std::swap(made, shown.tags);
        shown.ko = ko;
        shown.when = seconds();
    } else if (!shown.tags.empty()) {
        const std::lock_guard<std::mutex> hold(gate);
        shown.tags.clear();
        shown.when = seconds();
    }
}
void cry_face(uint32_t id,city::PersonState& s) {
    const auto* c=outcry::mouth(id);
    if(!c) return;
    s.flags|=city::PersonSpeaks;
    s.loud=uint8_t((std::clamp)(c->mouth*255,4.f,255.f));
    if(c->kind==outcry::Last || c->kind==outcry::Agony || c->kind==outcry::Moan) return;
    float x,z;
    if(c->kind==outcry::Rage || (c->line>=41 && c->line<=46)) {x=t.now.x;z=t.now.z;}
    else if(!fight::place(fight::origin+int(id),x,z)) return;
    s.flags|=city::PersonLooks;
    s.look[0]=x;s.look[1]=s.p[1]+(c->kind==outcry::Sob?90:580);s.look[2]=z;
}
void dress(int slot, const walkers::Walker& w, city::Act own, city::PersonState& s) {
    if (t.on && episode::dress(w, s)) return;
    if (t.on) mindshow::dress(slot, w, own, t.now.seconds, t.now, s);
    else s.act = uint8_t(own);
    if (t.on) { // FEEL
        const float f = fight::fear(w.id), d = fight::disgust(w.id);
        if ((std::max)(f,d) >= .2f) { s.mien = f > d ? city::MienFear : city::MienDisgust; s.felt = uint8_t(245*(std::max)(f,d)); }
    }
    if(t.on) {chat_face(w,s);cry_face(w.id,s);}
    if (t.on && w.id == t.speaks && t.now.seconds < t.speaks_until) s.flags |= city::PersonSpeaks;
}
#include "city_mind_arrest.inl"
float person_ahead(const float from[3], const float way[3], float reach) {
    if (!t.on || !t.folk || t.now.room >= 0) return reach;
    float best = reach / kM;
    reaction::Zone part;
    return episode::ahead(from[0], from[1], from[2], way[0], way[1], way[2], best, part) >= 0 ? best * kM : reach;
}
bool chased() { return t.on && (watch::state() >= watch::Approached || stage()); }
bool stage() { return t.on && night.at != NoScene && night.at != Cell && night.at != Walks; }
bool offered(std::wstring& prompt) {
    trifle::Offer o;
    if (t.on && seaplay::offered(prompt)) return true;
    if (!t.on || !trifle::offers(o)) return false;
#ifdef MINDS_KEY
    constexpr int kLost = 910000;                          // above every room's number (city_rooms_offer.h) and the stalls' 900000
    actkey::claim(actkey::Thing, kLost, 0, o.metres, actkey::Marked);      // what somebody has lost goes before a word with him
    if (!actkey::mine(actkey::Thing, kLost)) return false;
#endif
    prompt = quest_in_korean() ? o.ko : o.en;
    return true;
}
bool takes() { return t.on && (seaplay::takes() || trifle::takes()); }
int out_there(Out* out, int room) {
    const std::lock_guard<std::mutex> hold(gate);
    const int n = (std::min)(room, int(put_out.size()));
    for (int i = 0; i < n; ++i) out[i] = put_out[size_t(i)];
    return n;
}
void lay(std::vector<city::Person>& out) {
    if (!t.on) return;
    for (size_t i = 0; i < bodies.size();) {
        Body& b = bodies[i];
        if (fight::resting(b.id,b.x,b.y,b.z,b.yaw)) b.act = city::ActLieBack; // BODY
        float chest[3];                                     // whoever kneels to him puts the hands there
        if (b.alive && fight::chest(b.id,chest)) for (auto& c : focus::town().groups) if (c.type && c.down && c.event.subject == b.id) c.event.p = {chest[0]/kM,chest[2]/kM};
        const float dx = b.x - t.now.ex, dz = b.z - t.now.ez, d = std::hypot(dx, dz) / kM;
        bool theirs = false;                                // they are on their way to him, or busy with him
        for (int k = 0; k < 3; ++k) theirs = theirs || watch::tended(k) == b.id;
        if (watch::fetched(b.id) && !theirs) { fight::fetched(b.id); bodies.erase(bodies.begin() + ptrdiff_t(i)); continue; }
        const double lain = (t.now.seconds - b.at) / 3;     // minutes of the town, also when its clock is held
        // An hour of the town's clock at most, and nobody is taken away before her eyes.
        if (lain < 0 || (!b.alive && !minds::gone(b.id)) || (theirs ? d > 150 : lain > 25 && (d > 70 || (d > 12 && dx * t.now.lx + dz * t.now.lz < 0))) || (!theirs && lain > 60 && d > 30)) { minds::taken_away(b.id); fight::fetched(b.id); bodies.erase(bodies.begin() + ptrdiff_t(i)); continue; }
        ++i;
        if (out.size() >= city::kPeople) continue;
        city::Person q = {};
        q.now.p[0] = b.x; q.now.p[1] = b.y; q.now.p[2] = b.z;
        q.now.yaw = b.yaw;
        q.now.act = b.act;
        q.now.since = float(t.now.seconds - b.at);
        q.now.mien = 0;
        float x, z, yaw, up, much;
        if (watch::carried(b.id, x, z, yaw, up, much)) {    // from the ground onto it, and away
            const float turn = std::remainder(yaw - b.yaw, 6.2831853f);
            q.now.p[0] += (x - b.x) * much; q.now.p[1] = b.y + (t.world.net->height(x, z) + up - b.y) * much; q.now.p[2] += (z - b.z) * much;
            q.now.yaw = b.yaw + turn * much;
            if (much > .5f) q.now.act = city::ActLieBack;
        }
        if (!b.alive && minds::covered(b.id) && b.act != city::ActHitWall) q.now.flags = city::PersonCovered;
        q.was = q.now;
        q.was.since = (std::max)(0.f, q.now.since - 1 / 30.f);
        q.before = city::ActStand;
        q.look = b.look; q.wears = city::people_wears(q.look, b.id);
        if (b.alive && t.speaks==b.id && t.now.seconds<t.speaks_until) q.now.flags|=city::PersonSpeaks;
        cry_face(b.id,q.now);
        fight::dress(-1,b.id,q); // BODY
        out.push_back(q);
    }
    fight::publish();
}
const wchar_t* street_caption(bool ko,bool free,bool& reply) {
    if(!t.on) return L"";
    const hum::Speech* list;
    int n=hum::sounding(list);
    const hum::Speech* best=nullptr;
    float limit=5.5f*kM;
    for(int i=0;i<n;++i) {
        const auto& v=list[i];
        if(v.line<0) continue;
        if(v.kind>=hum::Bump) {
            if(!reply || v.start>best->start) {best=&v;reply=true;}
            continue;
        }
        if(!free || reply || t.now.busy) continue;
        float x=v.p[0]-t.now.x,z=v.p[2]-t.now.z;
        if(x*std::sin(t.now.yaw)+z*std::cos(t.now.yaw)<0) continue;
        float d=std::hypot(x,z);
        const float ear[]={t.now.x,t.now.y+655,t.now.z};
        if(d>=limit || std::abs(v.p[1]-ear[1])>2*kM || wall(ear,v.p)) continue;
        limit=d;best=&v;
    }
    if(free && !reply && !t.now.busy && !t.now.armed && t.now.room<0) // JOY night
        if(const auto* local=nights::caption(ko)) return local; // JOY night
    if(free && !reply && !t.now.busy && !t.now.armed && t.now.room<0) // JOY folk
        if(const auto* local=city::folk::caption(ko)) return local; // JOY folk
    if(!best) return L"";
    const auto& line=hum::lines[best->line];
    return ko?line.ko:line.en;
}
bool says(Said& out) {
    t.caption=nullptr;
    static uint32_t shownCry;
    if(t.on && !t.now.busy) if(const auto c=outcry::caption()) {
        if(c->key<=shownCry) return false;
        const auto& line=outcry::lines[c->line];
        const bool ko=quest_in_korean();
        if(!line.ko || !*line.ko) return false;
        shownCry=c->key;
        out={c->id,ko?line.ko:line.en,!line.quiet,true,
             ko?L"\uac70\ub9ac\uc758 \ubaa9\uc18c\ub9ac":L"A voice in the street",line.en,nullptr};
        return true;
    }
    if(t.on && !t.now.busy) for(auto& c:focus::town().groups) {
        auto& v=c.voice;
        if(!c.type || !v.line || v.shown || t.now.seconds>v.until) continue;
        const auto& p=c.m[v.speaker].human;
        if(hum::engaged(p.id) || (p.age<18 && (c.danger || c.down))) continue;
        const int slot=minds::slot_of(p.id);
        if(slot<0) continue;
        auto& w=minds::body(slot);
        bool ko=quest_in_korean();
        const wchar_t* en=p.age<16?(p.woman?L"A girl":L"A boy"):p.police?L"A constable":
            w.act==city::ActPram?(p.woman?L"A woman with a pram":L"A man with a pram"):
            w.extra&walkers::Umbrella?(p.woman?L"A woman with an umbrella":L"A man with an umbrella"):
            w.extra&walkers::Bag?(p.woman?L"A woman with a bag":L"A man with a bag"):
            p.age>64?(p.woman?L"An older woman":L"An older man"):p.woman?L"A woman":L"A man";
        const wchar_t* kr=p.age<16?(p.woman?L"\uc5ec\uc790\uc544\uc774":L"\ub0a8\uc790\uc544\uc774"):
            p.police?L"\uacbd\ucc30\uad00":w.act==city::ActPram?L"\uc720\ubaa8\ucc28\ub97c \ubbf8\ub294 \uc0ac\ub78c":
            w.extra&walkers::Umbrella?L"\uc6b0\uc0b0 \uc4f4 \uc0ac\ub78c":w.extra&walkers::Bag?L"\uac00\ubc29 \ub4e0 \uc0ac\ub78c":
            p.age>64?(p.woman?L"\ud560\uba38\ub2c8":L"\ud560\uc544\ubc84\uc9c0"):p.woman?L"\uc5ec\uc790":L"\ub0a8\uc790";
        out={p.id,ko?v.line->ko:v.line->en,true,false,ko?kr:en,v.line->en,
             p.age<16?(p.woman?"girl":"boy"):p.age>64?(p.woman?"older_woman":"older_man"):p.woman?"woman":"man"};
        t.caption=&c;return true;
    }
    if(focus::town().active() && !t.word.first) return false;
    if (!t.on || t.word.who == minds::kNobody) return false;
    const int s = minds::slot_of(t.word.who);
    if ((s < 0 && !t.word.description) || t.now.seconds > t.word_until) { t.word = {}; return false; }
#ifdef MINDS_FAME
    if (t.word_how) {
        const auto& w = minds::body(s);
        const bool talks = w.act == city::ActTalkRelaxed || w.act == city::ActTalkNervous || w.act == city::ActTalkExcited || w.act == city::ActTalkSure || w.act == city::ActAskName;
        const float d = std::hypot(w.now.x - t.now.x, w.now.z - t.now.z) / kM;
        switch (t.word_how) {
        case fame::Nudge: if (!talks) return false; break;                       // to his neighbour
        case fame::AsksName: case fame::KnowAll: case fame::Reporter: case fame::Photograph: if (!talks || d > 5) return false; break;
        default: if (w.act == minds::kActNone || d > 6) return false;            // he has stopped
        }
    }
#endif
    if(hum::engaged(t.word.who)) return false;
    out = t.word;
    return true;
}
void said(float seconds) {
    if(!t.caption && outcry::caption()) return;
    if(t.caption && t.caption->voice.line) {
        auto& v=t.caption->voice;
        v.shown=true; v.until=t.now.seconds+seconds;
        t.caption->pause=v.until+.15;
        t.speaks=t.caption->m[v.speaker].human.id;
        t.speaks_until=v.until;
        if(cfg_testing()) log("focus: %s because %s -> %s -> %s",t.caption->event.key,v.cause,v.line->key,focus::name(t.caption->m[v.speaker].role));
        t.caption=nullptr;
        return;
    }
    seaplay::shown(t.word.who);
    t.speaks = t.word.who;
    t.speaks_until = t.now.seconds + (std::min)(seconds * .7f, 7.f);
    t.word = {};
}
void spoken(uint32_t citizen) { t.with = citizen; t.with_until = t.now.seconds + 2.5; }

void keep_beside(const std::wstring& folder, unsigned long long save) { if (t.on) write(beside(folder, save), false); }
void recall_from(const std::wstring& folder, unsigned long long save) {
    brawl::reset(); watch::leapt(); // BRAWL
    episode::reset();
    if (t.on) { fight::clear_bodies(); fight::read_signs(nullptr,0); bodies.clear(); } // BODY
    const std::wstring path = beside(folder, save);
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) { if (t.on) { minds::forget(); watch::load(nullptr, 0); small::forget(); ground::load(ground::memory(), nullptr, 0); night_over(); } return; }       // from before anybody remembered
    if (t.on) { night_over(); read(path); } else t.later = path;
}

// ------------------------------------------------------------------------------------------------ render thread
void eye(const city::View& v, float share) {
    std::memcpy(g_eye_.rows, v.rows, sizeof v.rows);
    std::memcpy(g_eye_.proj, v.proj, sizeof v.proj);
    g_eye_.share = share;
    g_eye_.width = v.width;
    g_eye_.height = v.height;
    g_eye_.when = seconds();
    if (!machgl::ready()) { mindshow::forget_pictures(); return; }
    if (hooks().show.load(std::memory_order_relaxed) <= ShowNothing) return;
    static std::vector<mindshow::Tag> tags;
    { const std::lock_guard<std::mutex> hold(gate); tags = shown.tags; }
    double base[3] = {};
    city::origin(base);
    mindshow::probe(tags, v.rows, v.proj, base, share, v.width, v.height);
}
namespace {
#include "city_brawl_hud.inl" // BRAWL
// The black of the night at the station. Its words are the game's own (hud.h), in windows above it. Render thread.
void draw_curtain(int width, int height, std::vector<machgl::Sprite>& list) {
    static int black = -1;
    float dark;
    { const std::lock_guard<std::mutex> hold(gate); dark = seconds() - curtain.when < .5 ? curtain.dark : 0.f; }
    if (dark <= 0) return;
    if (black < 0) { const uint32_t p[4] = {0xFF000000, 0xFF000000, 0xFF000000, 0xFF000000}; black = machgl::picture(2, 2, p, false); }
    list.push_back({black, 0, 0, float(width), float(height), dark});
}
}
void overlay(HDC dc) {
    const int level = hooks().show.load(std::memory_order_relaxed);
    static Shared now;
    bool dark = false;
    { const std::lock_guard<std::mutex> hold(gate); dark = curtain.dark > 0 && seconds() - curtain.when < .5; }
    if ((level <= ShowNothing && now.tags.empty() && !dark && !brawl::helmets()) || !machgl::ready() || (seconds() - g_eye_.when > .2 && !dark) || menu_is_open() || map_is_open()) return;
    RECT rc = {};
    const HWND w = WindowFromDC(dc);
    if (!w || !GetClientRect(w, &rc) || rc.right <= 0 || rc.bottom <= 0) return;
    { const std::lock_guard<std::mutex> hold(gate); now = shown; }
    if (seconds() - now.when > .7) now.tags.clear();
    double base[3] = {};
    city::origin(base);
    static std::vector<machgl::Sprite> list;
    list.clear();
    mindshow::sprites(now.tags, level, now.ko, g_eye_.rows, g_eye_.proj, base, g_eye_.share, rc.right, rc.bottom, seconds(), list);
    helmets(rc.right,rc.bottom,list); // BRAWL
    draw_curtain(rc.right, rc.bottom, list);
    if (list.empty()) return;
    using Get = void(__stdcall*)(unsigned, int*);
    using Bind = void(__stdcall*)(unsigned, unsigned);
    static const Get get = reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "glGetIntegerv")));
    static const auto load = reinterpret_cast<void*(__stdcall*)(const char*)>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "wglGetProcAddress")));
    static const Bind bind = load ? reinterpret_cast<Bind>(load("glBindFramebuffer")) : nullptr;
    int was = 0;
    if (get && bind) { get(0x8CA6, &was); if (was) bind(0x8CA9, 0); }
    machgl::overlay(list, rc.right, rc.bottom);
    if (was && bind) bind(0x8CA9, unsigned(was));
}
} }
