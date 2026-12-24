// Kingsmere's sound in the game, and that of the country before it: city_sound.h fed with the camera, the clock, the weather and Lara's
// feet on the control thread, city_mix.h run on the thread that fills the game's own sound buffers (sound.cpp calls mix()).
//
// [sound] city = 0..100 in trr.ini is its loudness (100); the game's sound slider applies as well. The bank is
// trr_city\city.snd beside city.trc. Without it, or without the map in the city file, the city is as silent as before.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include "speech.h"
#include "vehicle_foley.h"
#include "almanac.h"
#include "city_game.h"
#include "city_gl.h"
#include "city_life.h"
#include "city_moves.h"
#include "city_physics.h"
#include "city_rooms.h"
#include "city_sound.h"
#include "city_traffic.h"
#include "city_walkers.h"
#include "common.h"
#include "country_floor.h"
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
void read_it() {
    speech::open((std::wstring(module_dir()) + L"\\trr_city\\voices.trv").c_str());
    log("city: %s", speech::story().c_str());
    auto bank = std::make_unique<citymix::Bank>();
    bank->real_people(cfg_int(L"sound", L"real_people", 1) != 0);       // the town's calls and murmur; 0: the reckoned ones
    std::string why = "no file";
    const std::wstring path = std::wstring(module_dir()) + L"\\trr_city\\city.snd";
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    LARGE_INTEGER n{};
    std::vector<uint8_t> raw;
    bool ok = f != INVALID_HANDLE_VALUE && GetFileSizeEx(f, &n) && n.QuadPart > 32 && n.QuadPart < 200 << 20;
    if (ok) {
        DWORD got = 0;
        raw.resize(size_t(n.QuadPart));
        ok = ReadFile(f, raw.data(), DWORD(raw.size()), &got, nullptr) && got == raw.size() && bank->load(raw.data(), raw.size(), why);
    }
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    if (ok) {
        // Reuse the loader's buffer. An absent or broken add-on must not silence the town.
        for (bool rewind : {false,true}) {
            const std::wstring steps = std::wstring(module_dir()) + (rewind?L"\\trr_city\\rewind.snd":L"\\trr_city\\footsteps.snd");
            const HANDLE pack = CreateFileW(steps.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (pack != INVALID_HANDLE_VALUE) {
                DWORD got = 0;
                const bool sizeOk = GetFileSizeEx(pack, &n) && n.QuadPart > 32 && n.QuadPart <= (8 << 20);
                why = "read failed";
                bool loaded = false;
                try {
                    if (sizeOk) {
                        raw.resize(size_t(n.QuadPart));
                        loaded = ReadFile(pack, raw.data(), DWORD(raw.size()), &got, nullptr) && got == raw.size() &&
                                 bank->footsteps(raw.data(), got, why, rewind);
                    }
                } catch (const std::bad_alloc&) { why = "no memory"; }
                CloseHandle(pack);
                if (loaded) log(rewind?"city: rewind recordings loaded":"city: footstep recordings loaded");
                else log("city: ignoring %s pack (%s)", rewind?"rewind":"footstep",why.c_str());
            }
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
struct Order { citymix::Scene scene; uint64_t tick = 0; };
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
void tape() {
    const std::wstring name = std::wstring(module_dir()) + L"\\trr_rec";
    FILE* f = nullptr;
    if (g_rec.load() == 0) if (const int seconds = g_ask.exchange(0)) {
        g_tape.assign(size_t((std::min)(300, seconds)) * 88200, 0); g_taped = 0; ++g_tapes;
        g_rec.store(1, std::memory_order_release);
        return;
    }
    if (g_rec.load(std::memory_order_acquire) == 2) {
        const uint32_t n = uint32_t(g_tape.size() * 2), h[11] = {0x46464952, 36 + n, 0x45564157, 0x20746d66, 16, 1 | 2 << 16, 44100, 176400, 4 | 16 << 16, 0x61746164, n};
        if (!_wfopen_s(&f, (name + (g_tapes ? std::to_wstring(g_tapes) : L"") + L".wav").c_str(), L"wb") && f) { fwrite(h, 1, 44, f); fwrite(g_tape.data(), 2, g_tape.size(), f); fclose(f); log("city: taped %.0f s", n / 176400.); }
        g_tape = std::vector<int16_t>();
        g_rec.store(0, std::memory_order_release);
    } else if (g_rec.load() == 0 && !_wfopen_s(&f, (name + L".txt").c_str(), L"r") && f) {
        int seconds = 0;
        const bool ok = fscanf_s(f, "%d", &seconds) == 1 && seconds > 0 && seconds <= 300;
        fclose(f);
        _wremove((name + L".txt").c_str());
        if (ok) { g_tape.assign(size_t(seconds) * 88200, 0); g_taped = 0; g_rec.store(1, std::memory_order_release); }
    }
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
int g_step_hook = 0;                                    // 1: the engine's own steps are taken over
bool g_here = false;
using EffectFn = void(__fastcall*)(int, int32_t*, int);
EffectFn g_effect = nullptr;
unsigned g_soles = 0;                                   // how many of her steps have been heard

// Lara's animations know the frame in which a sole touches: they ask the engine for sample 0. In the city that sample
// is ours, made of what lies there; everybody else's steps and every other sound go their old way.
// Lara's Home was made for a Lara without guns: its list of sounds knows the pistols' shot and none of the others. The
// recordings themselves are found by the sound's own number, so a gun the level does not know shares the pistols' entry.
void arm(int sample) {
    int16_t* const map = &at<int16_t>(g_base, tr1::RVA_SOUND_MAP);
    if (map[sample] < 0 && map[8] >= 0) { map[sample] = map[8]; log("sound: this level does not know the shot %d; it shares the pistols' entry", sample); }
}
void __fastcall effect_hook(int sample, int32_t* pos, int flags) {
    uint8_t* const it = tr1::lara_item();
    const bool hers = it && pos == &at<int32_t>(it, tr1::ITEM_POS_X);
    if (hers && sample > 0 && sample < 256) for (int i = 0; i < tr1::WEAPON_COUNT; ++i)
        if (sample == at<int16_t>(g_base + tr1::RVA_WEAPON_TABLE + size_t(i) * tr1::WEAPON_STRIDE, tr1::WI_SAMPLE)) arm(sample);
    if (g_here && hers && cfg_testing()) {
        static uint32_t seen[16] = {};
        if (sample >= 0 && sample < 512 && !(seen[sample / 32] >> (sample % 32) & 1)) { seen[sample / 32] |= 1u << (sample % 32); log("city: sound %d of hers", sample); }
    }
    if (hers && sample == 0) ++g_soles;
    if (g_here && hers && sample == 0 && g_step_hook == 1) {
        const float p[3] = {float(pos[0]) - kX0, kY0 - float(pos[1]), float(pos[2]) - kZ0};
        if (const auto what = sole_of(at<int16_t>(it, tr1::ITEM_ROOM), float(pos[0]), float(pos[2])); what != citysound::Natural) citysound::sole(what);
        citysound::foot(p, (std::min)(1.f, .42f + float(std::abs(at<int16_t>(it, tr1::ITEM_SPEED))) / 80.f));
        return;
    }
    if (g_here && hers) for (int i = 0; i < tr1::WEAPON_COUNT; ++i)
        if (sample == at<int16_t>(g_base + tr1::RVA_WEAPON_TABLE + size_t(i) * tr1::WEAPON_STRIDE, tr1::WI_SAMPLE)) {
            const float p[3] = {float(pos[0]) - kX0, kY0 - float(pos[1]) + 600, float(pos[2]) - kZ0};
            citysound::bang(p);
            break;
        }
    if (g_here && hers && sample == 4 && g_step_hook == 1) return;             // her landing: feet_of() saw it
    g_effect(sample, pos, flags);
}
void feet_of(uint8_t* it, float x, float y, float z) {
    const bool air = (at<uint16_t>(it, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) != 0;
    const float fall = float(at<int16_t>(it, tr1::ITEM_FALL_SPEED));
    const float p[3] = {x, y, z};
    if (feet.good && feet.air && !air && feet.fall > 20) {
        if (const auto what = sole_of(at<int16_t>(it, tr1::ITEM_ROOM), x + kX0, z + kZ0); what != citysound::Natural) citysound::sole(what);
        citysound::land(p, feet.fall / cityphys::kPerStep);
    }
    feet.good = true; feet.air = air; feet.fall = air ? fall : 0;
}
}

unsigned ears_soles() { return g_soles; }
void ears_install() {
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
    static bool told = false;
    static int loud = cfg_int(L"sound", L"city", 100);
    g_here = false;
    uint8_t* const it = tr1::lara_item();
    auto* const host = at<uint8_t*>(g_base, tr1::RVA_IFACE_PTR);
    if (!ready() || !cityphys::ready() || !it || !host || loud <= 0 || !sound_mod.on) {
        if (!ready() && citysound::ready()) citysound::close();
        feet.good = false;
        return;
    }
    const auto* eye = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
    const auto* aim = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
    const float north = float(eye[2]) / 1024.f - float(kZ - kFrom);
    const bool land = citysound::country();
    if (!land && citysound::ready() && north < 0) { feet.good = false; return; }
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
        mixer();                                        // its memory is had here, not on the thread that must never wait
        citysound::land(&country::field());
        if (!g_srf.loaded()) g_srf.load_file((std::wstring(module_dir()) + L"\\DATA\\GYM.SRF").c_str());
        log("city: sounds on, %zu kinds, %zu MB; the country %s", bank->groups().size(), bank->bytes() >> 20, citysound::country() ? "too" : "is silent (no GYM.LND)");
    }
    citysound::World w;
    w.ear[0] = float(eye[0]) - kX0; w.ear[1] = kY0 - float(eye[1]); w.ear[2] = float(eye[2]) - kZ0;
    const float lx = float(aim[0] - eye[0]), lz = float(aim[2] - eye[2]), l = std::sqrt(lx * lx + lz * lz);
    if (l > 1) { w.look[0] = lx / l; w.look[1] = lz / l; }
    Ground g;
    if (w.ear[2] < 0) w.under = sound::drowned();
    else w.under = ground(float(eye[0]), float(eye[1]), float(eye[2]), g) && g.water && w.ear[1] < kWater - 20;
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
    if (land) g_own.store(GetTickCount64(), std::memory_order_relaxed);
    if (city && at<int16_t>(g_base + tr1::RVA_LARA_INFO, tr1::INFO_WATER_STATUS) == 0)
        feet_of(it, float(at<int32_t>(it, tr1::ITEM_POS_X)) - kX0, kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y)), float(at<int32_t>(it, tr1::ITEM_POS_Z)) - kZ0);
    else feet.good = false;
    g_here = city;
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
    rooms_hear(scene, *bank, w.ear);
    const unsigned in = g_in.load(std::memory_order_relaxed);
    if (in - g_out.load(std::memory_order_acquire) < 8) {
        g_ring[in % 8].scene = scene;
        g_ring[in % 8].tick = GetTickCount64();
        g_in.store(in + 1, std::memory_order_release);
    }
    if (cfg_testing()) {
        static int n = 0;
        if (++n % 15 == 0) tape();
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
    if (!live && quiet && mixer().silent()) return;     // elsewhere in the world: no work
    quiet = !live;
    mixer().render(stereo, frames, *bank, g_now.scene, live);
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
