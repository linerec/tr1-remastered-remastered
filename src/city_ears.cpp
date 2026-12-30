// Kingsmere's sound in the game, and that of the country before it: city_sound.h fed with the camera, the clock, the weather and Lara's
// feet on the control thread, city_mix.h run on the thread that fills the game's own sound buffers (sound.cpp calls mix()).
//
// [sound] city = 0..100 in trr.ini is its loudness (100); the game's sound slider applies as well. The bank is
// trr_city\city.snd beside city.trc. Without it, or without the map in the city file, the city is as silent as before.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "tide_bay.h" // JOY tide
#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include "city_gunplay.h" // GUNS
#include "dagger_play_gong.h" // DAGGER play
#include "city_reports.h" // BANG
#include "speech.h"
#include "city_hum_audio.h"
#include "vehicle_foley.h"
#include "almanac.h"
#include "city_game.h"
#include "city_gl.h"
#include "city_life.h"
#include "street_life.h"
#include "city_moves.h"
#include "city_physics.h"
#include "city_rooms.h"
#include "city_sound.h"
#include "boat.h" // JOY boat
#include "seaplane.h" // JOY seaplane
#include "ropeway.h" // JOY rope
#include "feelsound.h" // JOY sound
#include "city_tops.h" // JOY sound
#include "city_traffic.h"
#include "city_walkers.h"
#include "cyclists.h"
#include "city_wild.h"
#include "common.h"
#include "country_floor.h"
#include "strip_link.h" // JOY strip
#include "country_life.h"
#include "game_tr1.h"
#include "sound.h"
#include "town_day.h"
#include "shortage.h"
#include "vehicle_pool.h"
#include "weather.h"

namespace trmod {
int today_1997();                                       // rock.cpp
namespace city {
namespace {
constexpr float kX0 = kX * 1024.f, kZ0 = kZ * 1024.f, kY0 = 2560.f;
constexpr int kFrom = 90;                               // blocks before the edge from which the town can be heard, when no GYM.LND tells of the country
template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }

// One bank for the session: the audio thread may still be reading it when a level ends.
std::atomic<const citymix::Bank*> g_bank{nullptr};
std::atomic<bool> g_loading{false}, g_failed{false};
char g_why[96] = "";
// JOY net. The files have different limits, even when they use the same decoder.
constexpr int kCityBytes = 200 << 20, kCryBytes = 184 << 20, kStreetBytes = 192 << 20;
constexpr int kDeepBytes = 60 << 20, kGunBytes = 104 << 20;
constexpr int kStepBytes = 8 << 20, kFightBytes = 64 << 20, kJoyBytes = 24 << 20;
void refused(const char* name, long long bytes, int limit, const char* why = "") {
    log("city: %s.snd refused (%lld bytes, limit %d bytes) %s", name, bytes, limit, why);
}
void read_it() {
    speech::open((std::wstring(module_dir()) + L"\\trr_city\\voices.trv").c_str(), trmod::log); // JOY net
    log("city: %s", speech::story().c_str());
    auto bank = std::make_unique<citymix::Bank>();
    bank->real_people(cfg_int(L"sound", L"real_people", 1) != 0);       // the town's calls and murmur; 0: the reckoned ones
    std::string why = "no file";
    const std::wstring path = std::wstring(module_dir()) + L"\\trr_city\\city.snd";
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    LARGE_INTEGER n{};
    std::vector<uint8_t> raw;
    if (f != INVALID_HANDLE_VALUE) why = "read failed";
    bool ok = f != INVALID_HANDLE_VALUE && GetFileSizeEx(f, &n) && n.QuadPart > 32 && n.QuadPart < kCityBytes;
    if (ok) {
        DWORD got = 0;
        raw.resize(size_t(n.QuadPart));
        ok = ReadFile(f, raw.data(), DWORD(raw.size()), &got, nullptr) && got == raw.size() && bank->load(raw.data(), raw.size(), why);
    }
    if (f != INVALID_HANDLE_VALUE) {
        CloseHandle(f);
        if (!ok) refused("city", n.QuadPart, kCityBytes, why.c_str());
    }
    if (ok) {
        // Reuse the loader's buffer. An absent or broken add-on must not silence the town.
        for (int kind : {0,1,2,3}) { // JOY sound
            const bool rewind=kind==1, guns=kind==2;
            const bool joy=kind==3; // JOY sound
            const std::wstring steps = std::wstring(module_dir()) + (joy?L"\\trr_city\\joy.snd":guns?L"\\trr_city\\fight.snd":rewind?L"\\trr_city\\rewind.snd":L"\\trr_city\\footsteps.snd"); // JOY sound
            const HANDLE pack = CreateFileW(steps.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (pack != INVALID_HANDLE_VALUE) {
                DWORD got = 0;
                const int limit = joy ? kJoyBytes : guns ? kFightBytes : kStepBytes;
                n = {};
                const bool sizeOk = GetFileSizeEx(pack, &n) && n.QuadPart > 32 && n.QuadPart <= limit;
                why = "read failed";
                bool loaded = false;
                try {
                    if (sizeOk) {
                        raw.resize(size_t(n.QuadPart));
                        loaded = ReadFile(pack, raw.data(), DWORD(raw.size()), &got, nullptr) && got == raw.size() &&
                                 (joy ? bank->joy(raw.data(),got,why) : guns ? bank->fight(raw.data(),got,why) : bank->footsteps(raw.data(), got, why, rewind)); // JOY sound
                    }
                } catch (const std::bad_alloc&) { why = "no memory"; }
                CloseHandle(pack);
                const char* label=joy?"joy":guns?"fight":rewind?"rewind":"footsteps"; // JOY sound
                if (loaded) log("city: %s recordings loaded",label); // JOY sound
                else refused(label, n.QuadPart, limit, why.c_str());
            }
        }
        // The sounds of single stories: a new one is a name here and a file beside the others. VENICE
        for (const wchar_t* name : {L"venice", L"ropeway"}) {
            const HANDLE pack = CreateFileW((std::wstring(module_dir()) + L"\\trr_city\\" + name + L".snd").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (pack == INVALID_HANDLE_VALUE) continue;
            bool loaded = false;
            n = {};
            why = "read failed";
            try {
                DWORD got = 0;
                if (GetFileSizeEx(pack, &n) && n.QuadPart > 32 && n.QuadPart <= kJoyBytes) {
                    raw.resize(size_t(n.QuadPart));
                    loaded = ReadFile(pack, raw.data(), DWORD(raw.size()), &got, nullptr) && got == raw.size() && bank->tale(raw.data(), got, why);
                }
            } catch (const std::bad_alloc&) { why = "no memory"; }
            CloseHandle(pack);
            log("city: %ls.snd %s%s", name, loaded ? "loaded" : "refused: ", loaded ? "" : why.c_str());
        }
        // CRY: optional, once, before publication.
        const auto cries = std::wstring(module_dir()) + L"\\trr_city\\cry.snd";
        HANDLE file = CreateFileW(cries.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        if(file!=INVALID_HANDLE_VALUE) {
            try {
                n = {};
                if(GetFileSizeEx(file,&n) && n.QuadPart>32 && n.QuadPart<kCryBytes) {
                    DWORD got=0;
                    raw.resize(size_t(n.QuadPart));
                    if(ReadFile(file,raw.data(),DWORD(raw.size()),&got,nullptr) && got==raw.size() &&
                       bank->cries(raw.data(),got,why)) {
                        outcry_audio::bind(*bank);
                        log("city: cries loaded");
                    } else refused("cry", n.QuadPart, kCryBytes);
                } else refused("cry", n.QuadPart, kCryBytes);
            } catch(const std::bad_alloc&) { refused("cry", n.QuadPart, kCryBytes, "no memory"); }
            CloseHandle(file);
        }
        file=CreateFileW((std::wstring(module_dir())+L"\\trr_city\\street.snd").c_str(),
                        GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        if(file!=INVALID_HANDLE_VALUE) {
            try {
                n = {};
                if(GetFileSizeEx(file,&n) && n.QuadPart>16 && n.QuadPart<=kStreetBytes) {
                    DWORD got=0;
                    raw.resize(size_t(n.QuadPart));
                    if(ReadFile(file,raw.data(),DWORD(raw.size()),&got,nullptr) && got==raw.size() && bank->street(raw)) {
                        hum_audio::bind(*bank);
                        log("city: street voices loaded");
                    } else refused("street", n.QuadPart, kStreetBytes);
                } else refused("street", n.QuadPart, kStreetBytes);
            } catch(const std::bad_alloc&) { log("city: no room for street voices"); }
            CloseHandle(file);
        }
        g_bank.store(bank.release(), std::memory_order_release);
    }
    else { strncpy_s(g_why, why.c_str(), _TRUNCATE); g_failed.store(true, std::memory_order_release); }
}
DWORD WINAPI read_bank(void*) {
    if (!shortage::spare(shortage::Sounds, [] { read_it(); })) { strncpy_s(g_why, "no memory", _TRUNCATE); g_failed.store(true, std::memory_order_release); }
    return 0;
}

}
// A recording of the bank by its name, for a loudspeaker of machines.cpp: it stays where it is until the game ends.
bool ears_clip(const char* name, const int16_t*& pcm, uint32_t& frames, uint32_t& rate) {
    const citymix::Bank* const b = g_bank.load(std::memory_order_acquire);
    const int g = b ? b->find(name) : -1;
    if (g < 0 || !b->groups()[size_t(g)].count) return false;
    const auto& c = b->clip(int(b->groups()[size_t(g)].first));
    pcm = b->pcm(c); frames = c.frames; rate = c.rate;
    return true;
}
namespace {
// Scenes go to the audio thread through a ring; it takes the newest and never waits.
// The reader hands ownership to control. A later surface order must have
// reached the mixer AND the last tail must have stopped before we free it.
struct Order { citymix::Scene scene; uint64_t tick = 0, number = 0; };
std::atomic<uint64_t> drained{0};
uint64_t posted = 0, last_deep = 0;
std::unique_ptr<citymix::Bank> lower;
std::atomic<citymix::Bank*> loaded{nullptr};
std::atomic<bool> reading{false};
bool tried = false;
DWORD WINAPI read_lower(void*) {
    HANDLE file = INVALID_HANDLE_VALUE;
    try {
        const std::wstring path = std::wstring(module_dir()) + L"\\trr_city\\deep.snd";
        file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        LARGE_INTEGER n{};
        if (file != INVALID_HANDLE_VALUE && GetFileSizeEx(file,&n) && n.QuadPart > 32 && n.QuadPart <= kDeepBytes) {
            std::vector<uint8_t> raw(size_t(n.QuadPart));
            DWORD got = 0;
            auto b = std::make_unique<citymix::Bank>();
            std::string why;
            if (ReadFile(file,raw.data(),DWORD(raw.size()),&got,nullptr) && got == raw.size() &&
                b->load(raw.data(),raw.size(),why) && b->bytes() <= (60u << 20))
                loaded.store(b.release(),std::memory_order_release);
            else refused("deep", n.QuadPart, kDeepBytes, why.c_str());
        } else if (file != INVALID_HANDLE_VALUE) refused("deep", n.QuadPart, kDeepBytes);
    } catch (const std::bad_alloc&) {}                  // optional, even on a small machine
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    reading.store(false,std::memory_order_release);
    return 0;
}
void lower_bank(bool down, bool crossing) {
    if (!reading.load(std::memory_order_acquire)) {
        if (auto* b = loaded.exchange(nullptr)) lower.reset(b);
        if (!down && !crossing) {
            tried = false;
            if (!last_deep || drained.load(std::memory_order_acquire) > last_deep) {
                citysound::underground(nullptr);
                lower.reset();
                last_deep = 0;
            }
        } else if (!lower && !tried) {
            tried = true;
            reading.store(true);
            if (HANDLE t = CreateThread(nullptr,0,read_lower,nullptr,0,nullptr)) CloseHandle(t);
            else reading.store(false);
        }
    }
    citysound::underground(down ? lower.get() : nullptr);
}
Order g_ring[8];
std::atomic<unsigned> g_in{0}, g_out{0};
Order g_now;                                            // the audio thread's
citymix::Mixer& mixer() { static auto* m = new citymix::Mixer; return *m; }
std::atomic<double> g_other{0};                         // what the game itself plays, squared: for the log
std::atomic<uint64_t> g_others{0};

// The test channel's ear: trr_rec.txt beside the DLL, or `ears tape 20`, gives a number of seconds; that much of what goes to the
// loudspeaker, the game's own sounds and all, ends as trr_rec.wav (from the channel: trr_rec1.wav, trr_rec2.wav ..). The control thread owns the memory whenever g_rec is 0 or 2.
std::vector<int16_t> g_tape;
size_t g_taped = 0;
std::atomic<int> g_rec{0};                              // 1 the audio thread writes, 2 full
std::atomic<int> g_ask{0};                              // seconds the test channel wants
int g_tapes = 0;
// BANG. The command and control threads claim the tape before touching its storage.
std::wstring destination;
void start_tape(int seconds,const std::wstring& path) {
    try {
        destination=path;
        g_tape.assign(size_t(seconds)*88200,0);
        g_taped=0;
        log("ear: recording %d s to %ls",seconds,path.c_str());
        g_rec.store(1,std::memory_order_release);
    } catch (...) { g_rec.store(0); log("ear: no memory"); }
}
void tape() {
    int full=2;
    if (g_rec.compare_exchange_strong(full,3)) {
        const uint32_t n = uint32_t(g_tape.size() * 2), h[11] = {0x46464952, 36 + n, 0x45564157, 0x20746d66, 16, 1 | 2 << 16, 44100, 176400, 4 | 16 << 16, 0x61746164, n};
        FILE* f=nullptr;
        bool ok=false;
        if (!_wfopen_s(&f,destination.c_str(),L"wb") && f) {
            ok=fwrite(h,1,44,f)==44 && fwrite(g_tape.data(),1,n,f)==n;
            ok=fclose(f)==0 && ok;
        }
        log("ear: %s %ls",ok?"wrote":"failed",destination.c_str());
        std::vector<int16_t>().swap(g_tape);
        g_rec.store(0);
    }
    static int tick=0;
    if (++tick%15 || g_rec.load()) return;
    std::wstring name=std::wstring(module_dir())+L"\\trr_rec";
    int idle=0;
    if (!g_rec.compare_exchange_strong(idle,3)) return;
    int seconds=g_ask.exchange(0);
    FILE* f=nullptr;
    if (seconds>0) name+=std::to_wstring(++g_tapes);
    else if (!_wfopen_s(&f,(name+L".txt").c_str(),L"r") && f) {
        if (fscanf_s(f,"%d",&seconds)!=1) seconds=0;
        fclose(f);
        _wremove((name+L".txt").c_str());
    }
    if (seconds>0 && seconds<=300) start_tape(seconds,name+L".wav");
    else g_rec.store(0);
}

// What is under her in the rooms the country's field knows nothing of: the house, its grounds, the church, the mountain. Outside
// by GYM.SRF, inside by the pictures on the floors.
veh_rt::SrfMap g_srf;
citysound::Sole sole_of(int room, float x, float z) {
    using namespace citysound;
    if (z >= kZ0 || country::field().has(room)) return Natural;
    switch (room) {
    case 7: case 10: return Carpet;
    case 8: case 9: case 100: return Boards;
    case 11: case 12: case 13: case 97: return Tiles;
    case 19: case 98: case 99: case 105: case 106: case 108: case 110: return Slabs;
    default: break;
    }
    switch (g_srf.sample(room, x, z, veh::Surface::Asphalt)) {
    case veh::Surface::Gravel: return Gravel;
    case veh::Surface::Grass: return Turf;
    case veh::Surface::Sand: return Sand;
    case veh::Surface::Snow: return Snow;
    case veh::Surface::Water: return Water;
    default: return Slabs;
    }
}
// How the rooms with walls answer her steps: seconds by Sabine from the level's volumes and surfaces, and a share by how hard they are.
struct Hall { int room; float tail, echo; };
const Hall kHalls[] = {{7, .6f, .07f}, {8, 1.3f, .13f}, {9, 1.9f, .15f}, {10, .55f, .06f}, {11, 1.1f, .16f}, {12, 2.2f, .22f}, {13, 2.8f, .34f}, {14, 2.8f, .34f}, {19, 1.4f, .24f}, {56, .8f, .2f}, {62, .8f, .2f},
                       {97, 1.5f, .19f}, {98, 3.4f, .32f}, {99, 2.8f, .30f}, {100, .4f, .05f}, {105, 2.4f, .30f}, {106, 2.f, .28f}, {108, 2.6f, .28f}, {109, 1.6f, .28f}, {110, 2.2f, .28f}};
std::atomic<uint64_t> g_own{0};                         // when the country was last heard

struct Feet { bool good = false, air = false; float fall = 0; } feet;
float stepWeight=0, apex=0; // JOY sound
int surfaceAtFeet(const float* p) { // JOY sound
    if (tops::on_something()) return footing().on==Footing::Rail?cityphys::WOOD:int(feelsound::Car);
    const auto u=cityphys::under(p[0],p[1],p[2],60,38);
    if (u.kind==cityphys::BUILDING && u.index>=0 && u.matter!=cityphys::WOOD && u.matter!=cityphys::STEEL)
        return feelsound::Slate;
    return u.matter;
}
int g_step_hook = 0;                                    // 1: the engine's own steps are taken over
bool g_here = false;
using EffectFn = void(__fastcall*)(int, int32_t*, int);
EffectFn g_effect = nullptr;
unsigned g_soles = 0;                                   // how many of her steps have been heard
float closed_foot = 0;

// Lara's animations know the frame in which a sole touches: they ask the engine for sample 0. In the city that sample
// is ours, made of what lies there; everybody else's steps and every other sound go their old way.
// BANG. MAIN.SFX is keyed by sample. Only the playback details are level-local.
citymix::Reports reports;
bool replaceGuns=true;
ULONGLONG lastGun=0;
std::atomic<const citymix::Bank*> standalone{nullptr};
DWORD WINAPI read_guns(void*) {
    try {
        auto bank=std::make_unique<citymix::Bank>();
        const auto path=std::wstring(module_dir())+L"\\trr_city\\fight.snd";
        std::vector<uint8_t> bytes;
        FILE* f=nullptr;
        if (_wfopen_s(&f,path.c_str(),L"rb") || !f) return 0;
        std::unique_ptr<FILE,decltype(&fclose)> file(f,fclose);
        fseek(f,0,SEEK_END);
        long n=ftell(f);
        if (n<32 || n>kGunBytes) { refused("fight", n, kGunBytes); return 0; }
        rewind(f);
        bytes.resize(n);
        std::string why;
        if (fread(bytes.data(),1,bytes.size(),f)==bytes.size() && bank->fight(bytes.data(),bytes.size(),why))
            standalone.store(bank.release(),std::memory_order_release);
        else refused("fight", n, kGunBytes, why.c_str());
    } catch (...) { log("guns: using the level samples"); }
    return 0;
}
std::atomic<ULONGLONG> lastBuffer{0};
constexpr int shots[] = {0,8,44,43,45,43,8};
int firing=0, shells=0;
unsigned delivered=0;
bool arm(int sample) {
    auto* map = &at<int16_t>(g_base,tr1::RVA_SOUND_MAP);
    static uint32_t seen = ~0u;
    if (cfg_testing() && seen!=level_lifecycle_gen()) {
        seen=level_lifecycle_gen();
        log("guns: raw map 8=%d 44=%d 43=%d 45=%d",map[8],map[44],map[43],map[45]);
    }
    // Older level files: borrow a mapped one-shot (landing before steps).
    if (map[8]<0) for (int id:{44,43,45,4,0,1,2,3}) if (map[id]>=0) { map[8]=map[id]; break; }
    for (int i=0;map[8]<0 && i<256;++i) if (map[i]>=0) map[8]=map[i];
    if (map[sample]<0) map[sample]=map[8];
    return map[sample]>=0;
}
void discharge(fight::Gun gun,const float* p,bool hers,bool left) {
    const int sample=shots[gun];
    lastGun=GetTickCount64();
    const bool mapped=arm(sample);
    const auto* b=g_bank.load(std::memory_order_acquire);
    if (!b || b->shot("gun_pistol_blow")<0) b=standalone.load(std::memory_order_acquire);
    const auto last=lastBuffer.load();
    citymix::Field field;
    auto* it=tr1::lara_item();
    field.walls=it && at<int>(g_base,tr1::RVA_LEVEL_NUMBER)==0 && at<int16_t>(it,tr1::ITEM_ROOM)==253 && cityphys::ready();
    if (it) {
        const auto* pos=&at<int32_t>(it,tr1::ITEM_POS_X);
        field.ear[0]=float(pos[0])-kX0;
        field.ear[1]=kY0-float(pos[1])+620;
        field.ear[2]=float(pos[2])-kZ0;
        const float yaw=at<int16_t>(it,tr1::ITEM_ROT_Y)*.0000958738f;
        field.right[0]=std::cos(yaw); field.right[1]=-std::sin(yaw);
    }
    if (field.walls) field.place=rooms_below()?citymix::Field::Tunnel:rooms_here()>=0?citymix::Field::Inside:
        p[2]<94*1024?citymix::Field::Beach:citymix::Field::Street;
    else {
        field.decay=sound::gun_decay();
        if (it && at<int>(g_base,tr1::RVA_LEVEL_NUMBER)==0)
            for (const Hall& h:kHalls) if (h.room==at<int16_t>(it,tr1::ITEM_ROOM)) field.decay=h.tail;
        field.place=field.decay>2.45f?citymix::Field::Tunnel:field.decay>0?citymix::Field::Inside:citymix::Field::Open;
    }
    const bool custom=replaceGuns && b && sound_mod.on && last && GetTickCount64()-last<250 &&
                      reports.fire(*b,gun,left,sound_volume(false),hers,field,p);
    if (!custom && mapped) {
        auto native=g_effect ? g_effect : reinterpret_cast<EffectFn>(g_base+tr1::RVA_SOUND_EFFECT);
        native(sample,nullptr,2);
    }
    if (hers && g_here) { highstreet::shot(); citysound::bang(p,custom); }
    if (cfg_testing()) log("guns: %d %s",int(gun),custom?"pack":mapped?"native":"no details");
}
void __fastcall effect_hook(int sample, int32_t* pos, int flags) {
    uint8_t* const it = tr1::lara_item();
    const bool hers = it && pos == &at<int32_t>(it, tr1::ITEM_POS_X);
    // BANG. Includes the interceptor's stack position. A later caller may repeat her sample.
    for (int w=1;w<=4;++w) if (shots[w]==sample) {
        if (firing==w || ((hers || !pos) && (delivered & (1u<<w)))) return;
        arm(sample);
        break;
    }
    if (g_here && hers && cfg_testing()) {
        static uint32_t seen[16] = {};
        if (sample >= 0 && sample < 512 && !(seen[sample / 32] >> (sample % 32) & 1)) { seen[sample / 32] |= 1u << (sample % 32); log("city: sound %d of hers", sample); }
    }
    if (hers && sample == 0) ++g_soles;
    if (g_here && hers && sample == 0 && g_step_hook == 1) {
        const float weight = (std::min)(1.f, .42f + float(std::abs(at<int16_t>(it, tr1::ITEM_SPEED))) / 80.f);
        if (wild::here()) { closed_foot = weight; return; }
        const float p[3] = {float(pos[0]) - kX0, kY0 - float(pos[1]), float(pos[2]) - kZ0};
        if (feelsound::active() && p[2]>=0) { stepWeight=weight; return; } // JOY sound: settle after the catch
        if (const auto what = sole_of(at<int16_t>(it, tr1::ITEM_ROOM), float(pos[0]), float(pos[2])); what != citysound::Natural) citysound::sole(what);
        citysound::foot(p, weight);
        return;
    }
    if (g_here && hers && sample == 4 && g_step_hook == 1) return;             // her landing: feet_of() saw it
    g_effect(sample, pos, flags);
}
void feet_of(uint8_t* it, float x, float y, float z,const citysound::World& world) { // JOY sound
    const bool air = (at<uint16_t>(it, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) != 0;
    const float fall = float(at<int16_t>(it, tr1::ITEM_FALL_SPEED));
    const float p[3] = {x, y, z};
    const bool body=z>=0 && feelsound::active(); // JOY sound
    if (!feet.good || !feet.air) apex=y; else apex=(std::max)(apex,y); // JOY sound
    if (body && air) feelsound::air(std::hypot(fall,float(at<int16_t>(it,tr1::ITEM_SPEED)))/cityphys::kPerStep); // JOY sound
    if (feet.good && feet.air && !air && feet.fall > 20) {
        if (const auto what = sole_of(at<int16_t>(it, tr1::ITEM_ROOM), x + kX0, z + kZ0); what != citysound::Natural) citysound::sole(what);
        if (!body || !feelsound::land(surfaceAtFeet(p),(apex-y)/434)) citysound::land(p, feet.fall / cityphys::kPerStep); // JOY sound
    } else if (stepWeight && !air) { // JOY sound
        const bool natural=world.barefoot || world.cover>.3f || world.wet>.15f; // JOY sound
        if (!body || !feelsound::foot(surfaceAtFeet(p),stepWeight,natural)) citysound::foot(p,stepWeight); // JOY sound
    }
    feet.good = true; feet.air = air; feet.fall = air ? fall : 0;
}
}

// BANG
void begin_shot(int weapon) { firing=weapon; }
void end_shot(int weapon,bool fired,bool left) {
    firing=0;
    if (!fired || (weapon==fight::Shotgun && shells++%6)) return;
    auto* it=tr1::lara_item();
    if (!it) return;
    const auto* pos=&at<int32_t>(it,tr1::ITEM_POS_X);
    const float p[]={float(pos[0])-kX0,kY0-float(pos[1])+600,float(pos[2])-kZ0};
    discharge(fight::Gun(weapon),p,true,left);
    delivered|=1u<<weapon;
}
void other_shot(fight::Gun gun,const float* p) { discharge(gun,p,false,false); }
void level_shot(uint8_t* item) {
    if (!replaceGuns || !item) return;
    const auto* pos=&at<int32_t>(item,tr1::ITEM_POS_X);
    float p[]={float(pos[0])-kX0,kY0-float(pos[1])+570,float(pos[2])-kZ0};
    int id=at<int16_t>(item,tr1::ITEM_OBJECT);
    other_shot(id==30?fight::Uzis:id==32?fight::Shotgun:fight::ServicePistol,p);
}
void gun_mix(int16_t* out,size_t n,bool enabled) {
    lastBuffer.store(enabled?GetTickCount64():0);
    if (enabled) reports.render(out,n);
    else reports.clear();
}
unsigned ears_soles() { return g_soles; }
void ears_install() {
    replaceGuns=cfg_int(L"sound",L"guns",1)!=0; // BANG
    shot_hooks_install(); // BANG
    vehiclefoley::output() = [](float x,float y,float z,bool opening,bool inside) {
        const float at_[3]={x-kX0,kY0-y+350,z-kZ0};
        const char* clip=opening ? "car_latch" : inside ? "car_cabin" : "car_outside";
        const bool played=citysound::play(clip,at_);
        if (played && cfg_testing()) log("recording: %s",clip);
        return played;
    };
    static const uint8_t expect[] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x44, 0x89, 0x44, 0x24, 0x18, 0x55, 0x56, 0x57};
    void* orig = nullptr;
    if (!install_entry_hook(g_base + tr1::RVA_SOUND_EFFECT, expect, sizeof expect, 5, reinterpret_cast<void*>(&effect_hook), &orig)) return;
    g_effect = reinterpret_cast<EffectFn>(orig);
    g_step_hook = 1;
    log("city: the engine's sounds +0x%X hooked (her steps)", tr1::RVA_SOUND_EFFECT);
}

void listen() {
    delivered=0; shells=0; // BANG
    reports.step(); // BANG
    if (cfg_testing()) tape();
    const float foot = closed_foot;
    closed_foot = 0;
    static bool told = false;
    static int loud = cfg_int(L"sound", L"city", 100);
    // BANG. Original levels never need to load the city.
    static bool triedGuns=false;
    if (replaceGuns && sound_mod.on && !triedGuns && !g_bank.load() && (!ready() || !cityphys::ready() || loud<=0 || g_failed.load())) {
        triedGuns=true;
        if (HANDLE t=CreateThread(nullptr,0,read_guns,nullptr,0,nullptr)) CloseHandle(t);
    }
    g_here = false;
    uint8_t* const it = tr1::lara_item();
    auto* const host = at<uint8_t*>(g_base, tr1::RVA_IFACE_PTR);
    if (!ready() || !cityphys::ready() || !it || !host || loud <= 0 || !sound_mod.on) {
        feelsound::bind(nullptr); stepWeight=0; // JOY sound
        if (!ready() && citysound::ready()) citysound::close();
        feet.good = false;
        return;
    }
    const auto* eye = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
    const auto* aim = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
    const float north = float(eye[2]) / 1024.f - float(kZ - kFrom);
    const bool land = citysound::country();
    if (!land && citysound::ready() && north < 0) { feet.good = false; feelsound::bind(nullptr); stepWeight=0; return; } // JOY sound
    const citymix::Bank* bank = g_bank.load(std::memory_order_acquire);
    if (!bank) {
        if (!g_loading.exchange(true)) { if (const HANDLE t = CreateThread(nullptr, 0, read_bank, nullptr, 0, nullptr)) CloseHandle(t); else shortage::leave(shortage::Sounds, shortage::NoMemory, "no thread"); }
        if (g_failed.load(std::memory_order_acquire) && !told) { told = true; log("city: no sounds (%s)", g_why); }
        return;
    }
    if (!citysound::ready()) {
        std::string why;
        if (told) return;
        if (!citysound::open(&section, why)) { told = true; log("city: silent, %s", why.c_str()); return; }
        citysound::bank(bank);
        mixer();
        citysound::land(&country::field());
        if (!g_srf.loaded()) g_srf.load_file((std::wstring(module_dir()) + L"\\DATA\\GYM.SRF").c_str());
        log("city: sounds on, %zu kinds, %zu MB; the country %s", bank->groups().size(), bank->bytes() >> 20, citysound::country() ? "too" : "is silent (no GYM.LND)");
    }
    lower_bank(rooms_below() || wild::here() || rooms_aboard(), rooms_descending());
    citysound::World w;
    w.ear[0] = float(eye[0]) - kX0; w.ear[1] = kY0 - float(eye[1]); w.ear[2] = float(eye[2]) - kZ0;
    const float lx = float(aim[0] - eye[0]), lz = float(aim[2] - eye[2]), l = std::sqrt(lx * lx + lz * lz);
    if (l > 1) { w.look[0] = lx / l; w.look[1] = lz / l; }
    Ground g;
    if (w.ear[2] < 0) w.under = sound::drowned();
    else w.under = ground(float(eye[0]), float(eye[1]), float(eye[2]), g) && g.water && w.ear[1] < tide::sea(w.ear[0],w.ear[2]) - 20;
    const int ticks = daylight::clock_ticks().load(std::memory_order_relaxed), shown = weather::light_ticks(ticks);
    w.hour = (float(town::minutes(shown) % 1440) + float(shown % 90) / 90.f) / 60;
    w.minutes = float(town::minutes(ticks) % 1440) + float(ticks % 90) / 90.f;
    const int wears = at<int32_t>(host, tr1::IFACE_OUTFIT);
    w.barefoot = wears == 2 || wears < 1 || wears > 14;     // at home she has nothing on her feet; in all the others there are boots
    static float inside = 0, spoken = 0;
    inside += ((w.ear[2] < 0 && !sound::open_air() ? 1.f : 0.f) - inside) * .14f;
    const float says = sound::speaking();
    spoken += (says - spoken) * (says > spoken ? .20f : .035f);
    static Hall hall{};
    if (w.ear[2] < 0) for (const Hall& q : kHalls) if (q.room == at<int16_t>(g_base, tr1::RVA_CAMERA_ROOM)) hall = q;
    w.tail = hall.tail; w.echo = hall.echo;
    w.indoors = inside < .01f ? 0.f : inside; w.speech = spoken < .01f ? 0.f : spoken;
    w.day = today_1997() % almanac::kDays;
    const auto fall = weather::effective(ticks);
    w.rain = fall.rate; w.wet = fall.wet; w.snow = weather::snow(); w.cover = weather::snow_cover();
    w.wind = weather::wind();
    w.from[0] = weather::state().from_x; w.from[1] = weather::state().from_z;
    const float edge = land ? 1.f : (std::max)(0.f, (std::min)(1.f, north / 60));
    w.volume = float((std::min)(100, loud)) / 100 * (std::min)(10, (std::max)(0, int(at<int16_t>(host, 0x85C)))) / 10 * edge * edge;
    const bool city = land || north > float(kFrom - 20);
    feelsound::bind(city && !wild::here() && !w.under && g_step_hook && feelsound::setting.load()?bank:nullptr); // JOY sound
    if (land) g_own.store(GetTickCount64(), std::memory_order_relaxed);
    if (city && at<int16_t>(g_base + tr1::RVA_LARA_INFO, tr1::INFO_WATER_STATUS) == 0)
        feet_of(it, float(at<int32_t>(it, tr1::ITEM_POS_X)) - kX0, kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y)), float(at<int32_t>(it, tr1::ITEM_POS_Z)) - kZ0,w); // JOY sound
    else feet.good = false;
    g_here = city;
    stepWeight=0; // JOY sound
    TrainAt t[3];
    citysound::Train heard[3];
    const int trains = moves_heard(w.ear, t);
    for (int i = 0; i < trains; ++i) heard[i] = {t[i].train, {t[i].p[0], t[i].p[1], t[i].p[2]}, t[i].speed, t[i].wait};
    if (trains >= 0) citysound::trains(heard, trains);
    if (land) {                                         // whoever grazes, drives and flies out there calls from where he is drawn
        static country::Animal herd[160];
        static citysound::Animal calls[160];
        static bool lives = false;
        const int n = country::life_animals(herd, 160);
        for (int i = 0; i < n; ++i) calls[i] = {uint32_t(herd[i].id), uint8_t(herd[i].kind), {herd[i].p[0], herd[i].p[1], herd[i].p[2]}, herd[i].loud};
        lives |= n > 0;
        if (lives) citysound::animals(calls, n);
    }
    static citymix::Scene scene;
    citysound::step(w, scene);
    boat::mix(scene,*bank); // JOY boat
    if(city && !w.under) seaplane::mix(scene,*bank,w.ear,w.look); // JOY seaplane
    if(city && !w.under) rope::mix(scene,*bank,w.ear,w.look); // JOY rope
    if(strip::hooks.mix) strip::hooks.mix(scene,*bank,w.ear,w.look); // JOY strip
    rooms_hear(scene, *bank, w.ear, w.look, foot);
    feelsound::mix(scene,w.ear,w.look); // JOY sound
    // BANG
    scene.armed=replaceGuns && (at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)==4 ||
                          (lastGun && GetTickCount64()-lastGun<6000));
    const unsigned in = g_in.load(std::memory_order_relaxed);
    if (in - g_out.load(std::memory_order_acquire) < 8) {
        g_ring[in % 8].number = ++posted;
        if (scene.deep) last_deep = posted;
        g_ring[in % 8].scene = scene;
        g_ring[in % 8].tick = GetTickCount64();
        g_in.store(in + 1, std::memory_order_release);
    }
    if (cfg_testing()) {
        static int n = 0;
        ++n;
        if (n % 150 == 0) {
            const auto s = citysound::stats();
            const auto m = mixer().meter();
            const double other = game_loudness();
            log("city: sound %.3f ms (most %.3f), %d shots %d hums %d voices, mixing %.2f ms; dB beds %.0f things %.0f feet %.0f road %.0f echo %.0f wind %.0f all %.1f peak %.1f "
                "limiter %.1f, the game %.1f; day %d %.2f h rain %.2f wind %.2f; %s| %s", s.ms, s.most, s.shots, s.hums, s.plays, m.ms, m.rms[0], m.rms[1], m.rms[2], m.rms[3], m.rms[4],
                m.rms[5], m.rms[6], m.peak, m.reduced, other, w.day, w.hour, w.rain, w.wind, s.beds, s.loud);
        }
    }
}

// What drives and who walks where it can be heard.
void hear_town(const traffic::Traffic& cars, const walkers::Walkers& folk) {
    if (!citysound::ready()) return;
    static std::vector<citysound::Car> list;
    static std::vector<citysound::Passer> near_;
    list.clear();
    near_.clear();
    for (int i = 0; i < cars.size(); ++i) {
        const auto& v = cars[i];
        if (v.doing == traffic::Nothing || v.doing == traffic::Parked) continue;
        static const uint8_t kind[traffic::Kinds] = {0, 0, 0, 1, 1, 2, 2, 0, 1, 2, 0, 2, 2, 2};
        citysound::Car c;
        c.id = v.id;
        c.voice = v.kind == traffic::Ambulance ? 1 : 0;
        c.p[0] = v.now.x; c.p[1] = v.now.y + 200; c.p[2] = v.now.z;
        c.v[0] = v.now.x - v.was.x; c.v[1] = 0; c.v[2] = v.now.z - v.was.z;
        c.kind = kind[v.kind % traffic::Kinds];
        c.load = v.lamps & traffic::BrakeLamp ? 0.f : .55f;
        c.siren = (v.lamps & traffic::BlueLamp) != 0 && v.doing == traffic::Driving;
        list.push_back(c);
    }
    citysound::cars(list.data(), int(list.size()));
    for (const auto& e : cars.events()) {
        if (e.slot < 0 || e.slot >= cars.size()) continue;
        const auto& v = cars[e.slot];
        const float at_[3] = {e.x, v.now.y + 350, e.z};
        const bool bus = v.kind == traffic::BusK;
        if (e.what == traffic::Horn) citysound::play(e.much < .35f ? "horn_toot" : "horn_car", at_, e.much < .35f ? 1.f : .8f + .4f * e.much);
        else if (e.what == traffic::Bell) citysound::play("bell_bus", at_);
        else if (e.what == traffic::Cranks) citysound::play("engine_crank", at_);
        else if (e.what == traffic::DoorsOpen || e.what == traffic::DoorsShut) {
            if (bus) citysound::play("air_brake",at_);
            else if (!citysound::play(e.what == traffic::DoorsOpen ? "car_latch" : "car_outside",at_))
                citysound::play("car_door",at_);
        }
        else if (e.what == traffic::Rammed) citysound::hit(at_, cityphys::STEEL, 60.f + std::fabs(e.much) * 2, 1200, false);
    }
    for (const auto& e : cyclists::events()) {
        const float at_[3] = {e.x, e.y + 420.f, e.z};
        citysound::play(e.bell ? "bell_cycle" : "horn_toot", at_, e.bell ? .9f : .65f);
    }
    const auto* eye = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
    const float x = float(eye[0]) - kX0, z = float(eye[2]) - kZ0;
    for (int i = 0; i < folk.size(); ++i) {
        const auto& p = folk[i];
        if (p.doing != walkers::Walk && p.doing != walkers::Hurry && p.doing != walkers::Run) continue;
        const float dx = p.now.x - x, dz = p.now.z - z;
        if (dx * dx + dz * dz < 6.2e7f) near_.push_back({p.id, {p.now.x, p.now.y, p.now.z}, p.phase * 2, p.doing == walkers::Run ? .6f : .4f});
    }
    citysound::passers(near_.data(), int(near_.size()));
}

bool ears_own() { const uint64_t now = GetTickCount64(), was = g_own.load(std::memory_order_relaxed); return was && now >= was && now - was < 500; }
// BANG
void ear(int seconds,const char* name) {
    if (!cfg_testing()) return;
    std::wstring path=std::wstring(module_dir())+L"\\";
    for (;*name;++name) path+=wchar_t(*name);
    path+=L".wav";
    int idle=0;
    if (g_rec.compare_exchange_strong(idle,3)) start_tape(seconds,path);
    else log("ear: already recording");
}
void ears_tape(int seconds) { g_ask.store((std::max)(0, seconds)); }
double game_loudness() { return 10 * std::log10(g_other.exchange(0) / double((std::max)(uint64_t(1), g_others.exchange(0))) / (32768. * 32768.) + 1e-12); }
// The audio thread. on: the mod's sounds are on and a level is being played.
void mix(int16_t* stereo, size_t frames, bool on) {
    if (cfg_testing()) {                                // (before all the rest: the city may never have been heard yet)
        double s = 0;
        for (size_t i = 0; i < frames * 2; ++i) s += double(stereo[i]) * stereo[i];
        g_other.store(g_other.load() + s); g_others.store(g_others.load() + frames * 2);
    }
    unsigned out = g_out.load(std::memory_order_relaxed);
    const unsigned in = g_in.load(std::memory_order_acquire);
    if (!in) return;
    if (out != in) { g_now = g_ring[(in - 1) % 8]; g_out.store(in, std::memory_order_release); }
    const citymix::Bank* bank = g_bank.load(std::memory_order_acquire);
    if (!bank) return;
    const uint64_t now = GetTickCount64();
    const bool live = on && g_now.tick && now >= g_now.tick && now - g_now.tick <= 250;
    static bool quiet = true;
    if (live || !quiet || !mixer().silent()) mixer().render(stereo, frames, *bank, g_now.scene, live);
    silk::ring(stereo,frames,live ? g_now.scene.master : 0.f); // DAGGER play
    quiet = !live;
    if (!g_now.scene.deep && !mixer().below()) drained.store(g_now.number,std::memory_order_release);
}
// The audio thread, when everybody has had his say.
void taped(const int16_t* stereo, size_t frames) {
    if (g_rec.load(std::memory_order_acquire) == 1) {
        const size_t n = (std::min)(frames * 2, g_tape.size() - g_taped);
        memcpy(g_tape.data() + g_taped, stereo, n * 2);
        if ((g_taped += n) == g_tape.size()) g_rec.store(2, std::memory_order_release);
    }
}
} }
