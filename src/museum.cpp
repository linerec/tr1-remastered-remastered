// The gallery on the game's thread: the old tables make room, the new stands stand in her way, what she brings home is laid down by
// her own hand, and the drawing thread is told how things are. What is drawn: museum_pass.inl. What is said: quests/museum.quest.
#include "museum.h"
#include "museum_play.h"
#include "regions.h"
#include "common.h"
#include "engine.h"
#include "lara_moves.h"
#include "sound.h"
#include "museum_contacts.h"
#include "year.h"
#include <atomic>
#include <cstring>
#include <string>

namespace trmod { namespace museum {
namespace {
template <class T> T& at(uint8_t* p, size_t off) { return *reinterpret_cast<T*>(p + off); }
constexpr int kRoom = 97, kFrom = 34, kInto = 36, kWide = 11, kLong = 12;      // blocks
constexpr int k_tables[10][2] = {{36, 43}, {37, 43}, {36, 39}, {37, 39}, {41, 43}, {42, 43}, {41, 39}, {42, 39}, {39, 41}, {39, 38}};
using regions::k_regions;
constexpr bool same(const char* a, const char* b) { for (; *a && *a == *b; ++a, ++b) {} return *a == *b; }
static_assert(same(k_regions[Peru].name, "peru") && same(k_regions[Wall].name, "wall") && same(k_regions[China].name, "china") && same(k_regions[Ice].name, "ice"), "a stand stands where its row does");
constexpr const char k_first[] = "nsesssesesssse";       // how it stands before she has been anywhere

struct Sector { uint8_t* p; uint8_t was[tr1::SECTOR_STRIDE], open[tr1::SECTOR_STRIDE]; };
struct Exhibit { int item; uint16_t flags; };
struct Hall {
    bool here = false, ours = false;                     // this Home has the room; the new furniture stands
    Sector table[10] = {};
    Exhibit old[24] = {};
    int olds = 0;
    bool was[Regions] = {};                              // laid when last looked at
    float laid[Regions] = {}, used[kThings] = {};
    int uses[kThings] = {}, visits = 0;
    bool inside = false;
    int lay = -1, tick = 0;                              // the stand she lays something on, and for how long already
    float even = .21f;
    const void* lit = nullptr;                           // the lights that have been turned down
    uint32_t mark = 0;
} hall;
std::atomic<unsigned> g_life{1}, g_cleared{0};           // which loading of the room; the one whose tables the pass has taken away

// What the things wish to be heard: from the drawing thread to this one.
struct Wish { const char* name; float gain; };
Wish g_wish[16];
std::atomic<unsigned> g_said{0}, g_heard{0};
void hear(void*, const char* name, float gain, float) {
    const unsigned n = g_said.load(std::memory_order_relaxed);
    if (n - g_heard.load(std::memory_order_acquire) >= 16) return;
    g_wish[n % 16] = {name, gain};
    g_said.store(n + 1, std::memory_order_release);
}

uint8_t* room() {
    if (*reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT) <= kRoom) return nullptr;
    uint8_t* const r = tr1::rooms() + size_t(kRoom) * tr1::ROOM_STRIDE;
    return at<int32_t>(r, tr1::ROOM_X) == kFrom * 1024 && at<int32_t>(r, tr1::ROOM_Z) == kInto * 1024 &&
           at<int16_t>(r, tr1::ROOM_NX) == kWide && at<int16_t>(r, tr1::ROOM_NZ) == kLong ? r : nullptr;
}
uint8_t* sector(uint8_t* r, int x, int z) {
    return at<uint8_t*>(r, tr1::ROOM_SECTORS) + size_t((z - kInto) + (x - kFrom) * kLong) * tr1::SECTOR_STRIDE;
}
uint8_t* item(int i) { return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR) + size_t(i) * tr1::ITEM_STRIDE; }

void furniture_changes(bool ours) {
    if (hall.ours == ours) return;
    hall.ours = ours;
    for (auto& s : hall.table) if (s.p) std::memcpy(s.p, ours ? s.open : s.was, sizeof s.was);
    for (int i = 0; i < hall.olds; ++i) {
        auto& f = at<uint16_t>(item(hall.old[i].item), tr1::ITEM_FLAGS);
        f = ours ? uint16_t(f | tr1::ITEM_STATUS_MASK) : uint16_t((f & ~tr1::ITEM_STATUS_MASK) | (hall.old[i].flags & tr1::ITEM_STATUS_MASK));
    }
}

// The lights that fall on HER: as far down as the room itself is taken (museum_scene.inl, `even`).
void lights_down(uint8_t* r) {
    uint8_t* const list = at<uint8_t*>(r, 0x70);
    uint32_t* const cubes = at<uint32_t*>(r, 0x88);
    const int n = at<int32_t>(r, 0x68), cells = kWide * kLong * 6;
    const auto sum = [&] { return cubes ? contacts::hashBytes(cubes, size_t(cells) * 4) : 0u; };
    if (hall.lit == cubes && hall.mark == sum()) return;                       // (this very loading of it is dark already)
    constexpr float k = .42f;
    for (int i = 0; list && n < 64 && i < n; ++i) for (int c = 0; c < 3; ++c) at<float>(list + i * 28, 12 + c * 4) *= k;
    for (int i = 0; cubes && i < cells; ++i) {
        uint8_t* const c = reinterpret_cast<uint8_t*>(cubes + i);
        for (int q = 0; q < 3; ++q) c[q] = uint8_t(c[q] * k);
    }
    hall.lit = cubes;
    hall.mark = sum();
}

bool laid(int k) { return quest_flag(k_regions[k].laid); }
Show shown(int k) {
    if (hall.was[k]) return Filled;
    const regions::Region& r = k_regions[k];
    const bool ready = r.open && (r.after < 0 || hall.was[r.after] || (r.game == 1 && quest_finished(r.chapter)));      // (all others: only by their story)
    return ready ? Next : k_first[k] == 's' ? Sheeted : k_first[k] == 'n' ? Next : Empty;
}
int thing_named(const std::string& id) {
    for (int k = 0; k < kThings; ++k) if (id == thing(k).id) return k;
    return -1;
}

// She sets it down: a step's worth of turning, then both hands to the glass. The keys are hers again the moment it lies there.
constexpr int kTurn = 9, kLay = 44;
void lay_it(uint8_t* lara) {
    if (hall.lay < 0) return;
    const Spot s = region_spot(hall.lay);
    const float dx = s.x - at<int32_t>(lara, tr1::ITEM_POS_X), dz = s.z - at<int32_t>(lara, tr1::ITEM_POS_Z);
    if (++hall.tick > kTurn + kLay || std::hypot(dx, dz) > 1300 || at<int16_t>(lara, tr1::ITEM_STATE) != tr1::AS_STOP) {
        if (!hall.laid[hall.lay]) hall.laid[hall.lay] = clock();
        hall.lay = -1;
        return;
    }
    const float to = std::atan2(dx, dz), now = at<int16_t>(lara, tr1::ITEM_ROT_Y) * .00009587379924f;
    const float turn = std::remainder(to - now, 6.2831853f);
    at<int16_t>(lara, tr1::ITEM_ROT_Y) = int16_t(at<int16_t>(lara, tr1::ITEM_ROT_Y) + int(turn / .00009587379924f * (hall.tick < kTurn ? .24f : .5f)));
    if (hall.tick == kTurn + kLay * 11 / 20) {
        hall.laid[hall.lay] = clock();
        sound::play("museum_lay");                                         // on the felt, and then the little door
    }
    if (hall.tick <= kTurn) return;
    moves::Want w;
    w.move = moves::HandOver;
    w.phase = float(hall.tick - kTurn) / kLay;
    w.yaw = at<int16_t>(lara, tr1::ITEM_ROT_Y) * .00009587379924f;
    w.body[0] = float(at<int32_t>(lara, tr1::ITEM_POS_X));
    w.body[1] = float(at<int32_t>(lara, tr1::ITEM_POS_Y)) - 392;
    w.body[2] = float(at<int32_t>(lara, tr1::ITEM_POS_Z));
    moves::want(w);
}
}  // namespace

float clock() {
    static LARGE_INTEGER f{}, from{};
    LARGE_INTEGER now;
    if (!f.QuadPart) { QueryPerformanceFrequency(&f); QueryPerformanceCounter(&from); }
    QueryPerformanceCounter(&now);
    return 1 + float(double(now.QuadPart - from.QuadPart) / double(f.QuadPart));
}
Ear ear() { return {nullptr, hear}; }
unsigned life() { return g_life.load(); }
void cleared(unsigned life) { g_cleared = life; }

void chapter(bool home) {
    const void* const lit = hall.lit;
    const uint32_t mark = hall.mark;
    hall = {};
    hall.lit = lit; hall.mark = mark;
    g_heard = g_said.load();
    ++g_life;
    publish({});
    uint8_t* const r = home ? room() : nullptr;
    if (!r) return;
    const uint8_t* const floor = sector(r, 40, 40);
    if (int8_t(floor[tr1::SECTOR_FLOOR]) == tr1::SECTOR_WALL) return;
    for (int i = 0; i < 10; ++i) {
        Sector& s = hall.table[i];
        s.p = sector(r, k_tables[i][0], k_tables[i][1]);
        std::memcpy(s.was, s.p, sizeof s.was);
        if (int8_t(s.p[tr1::SECTOR_FLOOR]) != tr1::SECTOR_WALL) {              // (left open by the life before this one)
            s.was[tr1::SECTOR_FLOOR] = s.was[tr1::SECTOR_CEILING] = uint8_t(tr1::SECTOR_WALL);
            s.was[0] = s.was[1] = 0;
        }
        std::memcpy(s.open, floor, sizeof s.open);
        s.open[0] = s.open[1] = 0;                                             // (no trigger lies there)
    }
    for (int i = at<int16_t>(r, tr1::ROOM_ITEM_LIST), guard = 0; i >= 0 && guard < 1024 && hall.olds < 24; ++guard, i = at<int16_t>(item(i), tr1::ITEM_NEXT_ITEM)) {
        uint8_t* const it = item(i);
        const float x = at<int32_t>(it, tr1::ITEM_POS_X) / 1024.f, z = at<int32_t>(it, tr1::ITEM_POS_Z) / 1024.f;
        const int o = at<int16_t>(it, tr1::ITEM_OBJECT);
        if (o < 99 || o > 150 || x < 35.4f || x > 43.6f || z < 37.4f || z > 45.6f) continue;
        hall.old[hall.olds++] = {i, at<uint16_t>(it, tr1::ITEM_FLAGS)};
    }
    const int bare = contacts::field().remove(kRoom, 36163, 38195, 44749, 46797);   // (35.3 .. 43.7 by 37.3 .. 45.7 blocks)
    obstacles(contacts::field(), kRoom); // JOY inside
    lights_down(r);
    for (int k = 0; k < Regions; ++k) hall.was[k] = laid(k);
    hall.here = true;
    if (cfg_testing()) log("museum: the room is there, %d old exhibits, %d strips gone, %zu now", hall.olds, bare, contacts::field().size());
}

void before() {                                          // the keys are not hers while her hands are full
    if (!hall.here || hall.lay < 0) return;
    auto& keys = *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
    keys = 0;
}

void tick(uint8_t* lara) {
    if (!hall.here || !lara) return;
    const auto* const ui = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    const bool gone = g_cleared.load() == g_life.load();                       // (the drawn tables; until then the old ones stand)
    furniture_changes(rock_mod.on && ui && (ui[tr1::IFACE_FLAGS] & tr1::IFACE_NEW_GFX) && gone);
    const bool inside = at<int16_t>(lara, tr1::ITEM_ROOM) == kRoom;
    if (inside && !hall.inside) ++hall.visits;
    hall.inside = inside;
    const float now = clock();
    for (int k = 0; k < Regions; ++k) {
        const bool is = laid(k);
        if (is && !hall.was[k] && inside && k != Wall && hall.ours) { hall.lay = k; hall.tick = 0; hall.laid[k] = 0; }
        hall.was[k] = is;
    }
    lay_it(lara);
    for (int k = 0; k < kThings; ++k) {
        const std::string f = std::string("museum_at_") + thing(k).id;
        if (!quest_flag(f.c_str())) continue;
        quest_set_flag(f.c_str(), false);
        hall.used[k] = now;
        ++hall.uses[k];
    }
    while (g_heard.load() != g_said.load()) {
        const Wish w = g_wish[g_heard.load() % 16];
        ++g_heard;
        if (inside && w.name) sound::play((std::string("museum_") + w.name).c_str(), w.gain);
    }
    State s;
    s.on = hall.ours || !gone;
    s.korean = quest_in_korean();
    s.table = quest_flag("dagger_dragon");
    s.ticket = quest_flag("wall_home");                  // (it lay in her pocket until the first thing was done)
    for (int k = 0; k < Regions; ++k) {
        s.stand[k] = hall.lay == k && !hall.laid[k] ? Next : shown(k);
        s.laid[k] = hall.laid[k];
    }
    for (int k = 0; k < kThings; ++k) s.used[k] = hall.used[k], s.uses[k] = hall.uses[k];
    s.visits = hall.visits;
    s.even = hall.even;
    s.time = now;
    s.hour = year::hour();
    publish(s);
}

void test(const std::string& what) {                     // testctl "museum ...": lay NAME | take NAME | at THING | even .21
    const auto q = what.find(' ');
    const std::string v = q == std::string::npos ? "" : what.substr(q + 1), k = what.substr(0, q);
    if (k == "lay" || k == "take") { if (const int r = regions::find(v); r >= 0) quest_set_flag(k_regions[r].laid, k == "lay"); }
    if (k == "at" && thing_named(v) >= 0) quest_set_flag(("museum_at_" + v).c_str(), true);
    if (k == "even") hall.even = float(atof(v.c_str()));
    if (k == "state") {
        std::string s;
        for (int i = 0; i < Regions; ++i) s += "sEnF"[shown(i)];
        log("museum: here %d ours %d life %u cleared %u stands %s visits %d", hall.here, hall.ours, g_life.load(), g_cleared.load(), s.c_str(), hall.visits);
    }
}
}  }  // namespace trmod::museum
