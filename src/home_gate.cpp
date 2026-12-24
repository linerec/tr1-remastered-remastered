// See home_gate.h.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "home_gate.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <string>
#include <vector>

#include "common.h"
#include "film_gl.h"
#include "film_play.h"
#include "film_stage.h"
#include "game_tr1.h"
#include "shortage.h"
#include "stages.h"

namespace trmod { namespace home_gate {
namespace {
constexpr double kAt[3] = {161280, -19456, 34816};                 // the middle of the threshold
constexpr double kTower[3] = {153088, -19456, 34816};              // the door of the Great Wall's cliff tower, 19 m to the west (films/models/towerdoor.py)
constexpr float kNear = 90.f * 1024.f, kFar = 900.f * 1024.f;       // the entrance (its things end at 190 m), and the summit
constexpr int kSlot = 2;                                           // of the Backlot: what stands in the live level
constexpr float kOpens = 7.6f;                                     // seconds the leaves take
std::atomic<int> g_how{ByThemselves};
std::atomic<bool> g_tower{false};
struct State {
    bool up = false, broken = false, open = false;
    ULONGLONG since = 0;                                           // the leaves began to move
    int how = ByThemselves;
    float near_ = -1;                                              // she looks from near enough to see into it
} s;

bool stand(city::Loader gl) {
    if (s.up || s.broken) return s.up;
    if (filmstage::folder().empty()) filmstage::root((std::wstring(module_dir()) + L"\\trr_films").c_str());
    std::string why;
    const city::Backlot here(kSlot);
    bool there = false;
    shortage::spare(shortage::Picture, [&] { there = city::open((filmstage::folder() + L"\\sets\\home_gate").c_str(), gl, why) && filmgl::open(gl, why); });
    if (!there) {                                                  // once, not in every picture
        s.broken = true;
        city::close();
        log("home_gate: %s", why.empty() ? "no memory" : why.c_str());
        return false;
    }
    city::place(float(kAt[0]) - filmstage::kHalf, float(kAt[1]), float(kAt[2]) - filmstage::kHalf);
    return s.up = true;
}
// Metres from the threshold to her: 5 m inside, where the film leaves her, the doors stay shut behind her.
bool she_comes() {
    const uint8_t* const it = tr1::lara_item();
    if (!it) return false;
    int32_t p[3];
    memcpy(p, it + tr1::ITEM_POS_X, sizeof p);
    const double x = (p[0] - kAt[0]) / 434, y = (p[1] - kAt[1]) / 434, z = (p[2] - kAt[2]) / 434;
    return std::fabs(x) < 5.5 && std::fabs(y) < 4 && z > -3.6 && z < 6.5;
}
struct Brings { bool gate = false, tower = false; };                // what a film that plays in the live level has in its cast: it moves those itself
const Brings& film_brings() {
    static int asked = -1;
    static Brings has;
    if (!filmplay::live()) { asked = -1; has = {}; return has; }
    if (asked != filmplay::begun()) {
        asked = filmplay::begun();
        has = {};
        std::vector<films::Cast> all;
        if (filmplay::cast(all)) for (const auto& c : all) { has.gate = has.gate || c.model == "peak_doors"; has.tower = has.tower || c.model == "towerdoor"; }
    }
    return has;
}
void doors() {
    const int how = g_how.load(std::memory_order_relaxed);
    const ULONGLONG now = GetTickCount64();
    if (how != s.how) {
        s.how = how;
        s.open = how == Open || how == Slowly;
        s.since = how == Slowly ? now : 0;
    }
    const Brings& film = film_brings();
    filmgl::Standing d[2];
    size_t n = 0;
    if (film.gate) s.open = false;                                   // and behind it they stand shut
    else {
        if (how == ByThemselves && !s.open && !filmplay::live() && she_comes()) { s.open = true; s.since = now; }
        d[n].model = "peak_doors";
        d[n].clip = s.open ? "open" : "closed";
        d[n].seconds = s.open ? (std::min)(kOpens, float(now - s.since) * .001f) : 0;
        for (int k = 0; k < 3; ++k) d[n].at[k] = kAt[k];
        ++n;
    }
    size_t tower = 0;                                                // its bit in the list
    if (!film.tower) {                                               // shut behind the site's barrier until she has been on the Wall; then ajar
        d[n].model = "towerdoor";
        d[n].clip = stages::been_on_the_wall() ? "ajar" : "shut";
        for (int k = 0; k < 3; ++k) d[n].at[k] = kTower[k];
        tower = size_t(1) << n;
        ++n;
    }
    const size_t there = filmgl::pose_standing(d, n);
    if (tower) g_tower.store((there & tower) != 0, std::memory_order_relaxed);
}
}   // namespace

bool in_sight(float x, float y, float z, bool indoors) {
    const float dx = x - float(kAt[0]), dy = y - float(kAt[1]), dz = z - float(kAt[2]);
    const float r = indoors ? kNear : kFar;
    return dx * dx + dy * dy + dz * dz < r * r && dz > -26.f * 1024.f;
}
void draw(const city::View& v, city::Loader gl) {
    if (!stand(gl)) return;
    const city::Backlot here(kSlot);
    filmgl::pose_standing(nullptr, 0);
    const float dx = v.rows[3] - float(kAt[0]), dz = v.rows[11] - float(kAt[2]);
    s.near_ = dx * dx + dz * dz < kNear * kNear ? 1.f : -1.f;
    if (s.near_ > 0) doors();
    city::look_at(0);                                              // the shadow maps lie on the forecourt
    {
        // (back whatever is thrown; the town's rooms stay out of it, for here they would be drawn, and counted dry, from the gate's corner)
        struct Lent {
            decltype(city::also_cast(nullptr)) was = city::also_cast(&filmgl::cast);
            decltype(city::among) rooms = city::among;
            Lent() { city::among = nullptr; }
            ~Lent() { city::also_cast(was); city::among = rooms; }
        } lent;
        city::draw(v);
    }
    filmgl::solid_now(v);
}
bool tower_stands() { return g_tower.load(std::memory_order_relaxed); }
void leaves(Leaves how) { g_how = int(how); }
void close() {
    if (!s.up) return;
    const city::Backlot here(kSlot);
    city::close();
    s.up = false;
    s.near_ = -1;
    g_tower.store(false, std::memory_order_relaxed);
}
// No rain and no snow falls in there: 7.1 m wide and high, 28 m into the mountain. It begins under the front of the lintel.
int dry(float (*rows)[4], int most) {
    if (s.near_ < 0) return 0;
    static const float box[2][6] = {{-3.6f, -.4f, -.6f, 3.6f, 7.2f, 28.4f}, {-23.f, -6.5f, 27.f, 19.f, 7.4f, 60.f}};      // the passage, the hall behind it: lo, hi; z counts southwards
    const int n = (std::min)(most, 2);
    for (int i = 0; i < n; ++i) {
        const float r[4][4] = {{float(kAt[0]), float(kAt[1]), float(kAt[2]), 1}, {box[i][0], box[i][1], box[i][2], 0}, {box[i][3], box[i][4], box[i][5], 0}, {}};
        memcpy(rows + 4 * i, r, sizeof r);
    }
    return n;
}
double milliseconds() { const city::Backlot here(kSlot); return city::stats().gpu_ms; }
} }
