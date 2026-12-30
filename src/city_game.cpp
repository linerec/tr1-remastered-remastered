// See city_game.h.
#include "tide_bay.h" // JOY tide
#include "city_game.h"
#include "plane.h"
#include "strip_share.h" // JOY strip
#include "stride.h" // JOY stride
#include "snowball.h" // JOY winter
#include "litter.h" // JOY leaves
#include "flats.h" // JOY flats
#include "snow_marks.h"
#include "pause.h" // JOY pause
#if defined(WITH_BEASTS) && __has_include("stage.h")
#include "beasts_pose.h"
#include "charge.h" // underground pack cues
#include "lamp.h"
#include "stage.h"
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

#include "city_bus.h"
#include "city_cars.h"
#include "city_climb.h"
#include "over.h" // JOY over
#include "dive.h" // JOY dive
#include "lock.h" // VENICE lock
#include "city_bench.h" // JOY bench
#include "dagger_shen.h" // DAGGER shen
#include "parlour.h" // VENICE parlour
#include "chamber.h" // JOY chamber
#include "city_wild_detail.h"
#include "city_crowd_play.h"
#include "city_data.h"
#include "city_sight.h"
#include "ropeway.h" // JOY rope
#include "city_gl.h"
#include "city_hurt.h"
#include "city_life.h"
#include "city_moves.h"
#include "city_loose.h"
#include "city_mind_play.h"
#include "city_nods.h"
#include "city_play.h"
#include "city_physics.h"
#include "city_rooms.h"
#include "city_rides.h"
#include "toys.h" // JOY toys
#include "city_sound.h"
#include "city_tops.h"
#include "city_twos.h"
#include "country_life.h"
#include "film_play.h"
#include "common.h"
#include "gaze.h"
#include "game_tr1.h"
#include "city_wild_water.h"
#include "city_wild_slide.h"
#include "pace.h"
#include "shortage.h"
#include "vehicle_rt.h"
#include "city_market.h"
#include "swash.h"
#include "murk.h"
#include "tide_bay.h"
#include "street_life.h"
#include "country_floor.h"
#include "year.h"
#include "year_show.h"
#include "city_harbour_show.inl"
#include "city_quay.inl"

namespace trmod { namespace city {
namespace {
constexpr float kX0 = kX * 1024.f, kZ0 = kZ * 1024.f, kY0 = 2560.f;
constexpr int kNear = 24;               // blocks before the edge from which the city's walls count
constexpr int16_t STAND = 2;

template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }
bool here(float z) { return cityphys::ready() && z > (kZ - kNear) * 1024.f; }

int32_t g_eye[3] = {};                  // the camera as it was drawn last
struct Was { bool good = false; float x = 0, y = 0, z = 0; } was, stood;      // stood: the same wherever she is in this level, for who is near her

// States in which her animation carries her over an edge, or holds her to one: the wall is hers then.
bool holds(int state) {
    static const uint8_t list[] = {8 /*death*/, 10 /*hang*/, 19 /*pull up*/, 30, 31 /*shimmy*/, 54 /*handstand*/, 55 /*out of the water*/, 56};
    return state >= 57 || std::find(std::begin(list), std::end(list), state) != std::end(list);
}
// ---- what she can stand on besides the ground: city_tops.cpp
using tops::kLeap;
using tops::kStep;
bool her_turn = false;                              // the engine is moving her now
bool airborne(uint8_t* it) { return (at<uint16_t>(it, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) != 0; }
bool on_foot() { return !bus_aboard() && !bike_riding() && !veh_rt::is_riding() && !veh_rt::is_bailing(); }
}

#include "city_wild_game.inl"

namespace {
void walk(uint8_t* it) {
    float x = float(at<int32_t>(it, tr1::ITEM_POS_X)), y = float(at<int32_t>(it, tr1::ITEM_POS_Y)), z = float(at<int32_t>(it, tr1::ITEM_POS_Z));
    const float gone = std::hypot(x - was.x, z - was.z);
    if (!was.good || gone > 700.f) return;
    if ((wild::here() || bay(position_in_city(it))) && (water_status()==1 || water_status()==2)) {
        swim_step(it);
        return;
    }
    if (std::fabs(y - was.y) > 900.f || holds(at<int16_t>(it, tr1::ITEM_STATE))) return;
    cityphys::Walk w;
    w.from[0] = was.x - kX0; w.from[1] = kY0 - was.y; w.from[2] = was.z - kZ0;
    w.to[0] = x - kX0; w.to[1] = kY0 - y; w.to[2] = z - kZ0;
    w.who = 1;
    // JOY mend: start the fall before sampling the sides of the old support.
    if (!airborne(it) && !water_status() && !wild::here() &&
        cityphys::step_off(w.from[0],w.from[1],w.from[2],w.to[1],tops::on_something())) {
        w.to[1] = w.from[1];
        at<int32_t>(it,tr1::ITEM_POS_Y) = int32_t(was.y);
        at<uint16_t>(it,tr1::ITEM_FLAGS) |= tr1::ITEM_AIRBORNE;
        at<int16_t>(it,tr1::ITEM_FALL_SPEED) = 0;
    }
    int slots[8], ns = 0;
    const float climb = airborne(it) ? kLeap : kStep;
    tops::passes(w.to[0], w.to[1], w.to[2], climb, w.pass, w.passes, slots, ns);
    city::Ground under;                                     // below the water and dry: the liner's stokehold
    const bool swims = !wild::here() && water_status() && tide::sea(w.to[0],w.to[2]) + 40.f > w.to[1] && (!city::ground(x, y - 200.f, z, under) || under.water);
    if (wild::here() && !airborne(it)) {
        wild::Water a;
        const P p{w.from[0],w.from[1],w.from[2]};
        if (wild::water(p,a) && p.y<a.surface) {
            const float k=wild::pace();
            w.to[0]=p.x+(w.to[0]-p.x)*k+a.drift.x;
            w.to[2]=p.z+(w.to[2]-p.z)*k+a.drift.z;
        }
    }
    if (!wild::here() && !airborne(it) && !water_status() && bay(position_in_city(it)) && (!city::ground(x, y - 200.f, z, under) || under.water)) {
        // Follow the breaking wave for resistance only. Swimming transitions
        // use the stable tide level, so the wave cannot toggle the pose.
        const float still=tide::sea(w.from[0],w.from[2]);
        const auto wave=swash::at(w.from[0],w.from[2]);
        const float crest=wave.valid ? std::clamp(wave.surface-still,-100.f,100.f) : 0.f;
        const float k=tide::slow(still+.5f*crest-w.from[1]);
        w.to[0]=w.from[0]+(w.to[0]-w.from[0])*k; w.to[2]=w.from[2]+(w.to[2]-w.from[2])*k;
    }
    if (swims) { w.height = 260; w.from[1] -= 130; w.to[1] -= 130; w.climb = 0; }
    const bool guided = !swims && stride::walk(it,w); // JOY stride
    const auto s = cityphys::slide(w);
    if (guided) stride::touch(it,w,s); // JOY stride
    float nx = s.stuck ? was.x : s.pos[0] + kX0, nz = s.stuck ? was.z : s.pos[2] + kZ0;
    if (!swims && s.over < w.to[1] + w.height) {            // her head has met an archway, a passage, the floor of a storey that juts out
        const float before = kY0 - was.y;
        if (airborne(it)) {
            at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(kY0 - (std::max)((std::min)(before, w.to[1]), s.over - w.height - 4)));
            int16_t& fall = at<int16_t>(it, tr1::ITEM_FALL_SPEED);
            if (fall < 1) fall = 1;
        } else if (w.to[1] > before + 1) { nx = was.x; nz = was.z; at<int16_t>(it, tr1::ITEM_SPEED) = 0; }      // uphill it gets too low
    }
    if (s.on > w.to[1] && airborne(it) && at<int16_t>(it, tr1::ITEM_FALL_SPEED) >= 0) at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(kY0 - s.on));      // a roof: the engine lands her
    // A jump up a slope ends where her boots meet it, also while she still rises: the engine lands her next tick.
    if (!swims && airborne(it) && !tops::on_something()) {
        float top;
        if (cityphys::under_slope(std::round(nx)-kX0,kY0-float(at<int32_t>(it,tr1::ITEM_POS_Y)),std::round(nz)-kZ0,top)) {
            at<int32_t>(it,tr1::ITEM_POS_Y)=int32_t(std::lround(kY0-top));
            int16_t& fall=at<int16_t>(it,tr1::ITEM_FALL_SPEED);
            if (fall<1) fall=1;
        }
    }
    // JOY grid. Steering and stride can shorten a native step. Sample
    // again under the final, rounded boot position, not the old endpoint.
    if (!swims && !airborne(it) && !tops::on_something()) {
        Hill::Grade g;
        const float px=std::round(nx)-kX0,pz=std::round(nz)-kZ0;
        if (cityphys::incline(w.from[0],w.from[1],w.from[2],g)) {
            float groundY=cityphys::ground(px,w.from[1],pz);
            cityphys::treads(px,w.from[1],pz,195.3f,groundY);
            if (std::fabs(groundY-w.from[1])<=195.3f && std::fabs(groundY-w.to[1])<96)
                at<int32_t>(it,tr1::ITEM_POS_Y)=int32_t(std::lround(kY0-groundY));
        }
    }
    if (std::fabs(nx - x) < .75f && std::fabs(nz - z) < .75f) return;
    at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(nx));
    at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(nz));
    // Head on, she stops as at one of the game's own walls; at a slant she goes along it.
    if (guided || gone < 4.f || s.kind == cityphys::NOTHING) return; // JOY stride
    const float into = -((x - was.x) * s.normal[0] + (z - was.z) * s.normal[2]) / gone;
    if (into < .70f) return;
    if (airborne(it)) {
        // On her way up against something she will clear, she keeps her speed: she goes over its edge as soon as she can.
        const float fall = float(at<int16_t>(it, tr1::ITEM_FALL_SPEED)), peak = w.to[1] + (fall < 0 ? fall * fall / 12.f : 0.f) + kLeap;
        float top = s.top;
        if (s.kind == cityphys::PROP) top = tops::rim(s.index, w.to[0], w.to[2], top);
        if (fall >= 0 || top > peak) at<int16_t>(it, tr1::ITEM_SPEED) = int16_t(at<int16_t>(it, tr1::ITEM_SPEED) / 4);
    }
    else if (!swims) { at<int16_t>(it, tr1::ITEM_SPEED) = 0; at<int16_t>(it, tr1::ITEM_GOAL) = STAND; }
}
}

bool crowd_she_was(float p[3]) {
    uint8_t* const it = tr1::lara_item();
    if (!stood.good || !it || !on_foot() || holds(at<int16_t>(it, tr1::ITEM_STATE)) || std::fabs(float(at<int32_t>(it, tr1::ITEM_POS_Y)) - stood.y) > 300.f) return false;
    p[0] = stood.x; p[1] = stood.y; p[2] = stood.z;
    return true;
}
void before_lara() {
    hill_rooms(true); // JOY grid
    if(strip::flying) { her_turn=false; was.good=stood.good=false; return; } // JOY strip
    static Brace caught;
    if (uint8_t* const she=tr1::lara_item()) {
        const auto p=position_in_city(she);
        const int state=at<int16_t>(she,tr1::ITEM_STATE);
        caught.slides(state==tr1::ST_SLIDE || state==tr1::ST_SLIDE_BACK,p.x,p.z);
    }
    wild::chute()=[](uint8_t* item,int8_t& x,int8_t& z) {
        if (caught.on) return false;
        if (wild::here()) return !wild::poolGrid.count && wild::slope(position_in_city(item),x,z);
        const auto p=position_in_city(item);
        const int state=at<int16_t>(item,tr1::ITEM_STATE);
        Hill::Grade g;
        return cityphys::incline(p.x,p.y,p.z,g) &&
            Hill::tilt(g,state==tr1::ST_SLIDE || state==tr1::ST_SLIDE_BACK,x,z);
    };
    bus_before();
    uint8_t* const it = tr1::lara_item();
    was.good = it && here(float(at<int32_t>(it, tr1::ITEM_POS_Z)));
    stood.good = it && *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) == 0;
    if (stood.good) { stood.x = float(at<int32_t>(it, tr1::ITEM_POS_X)); stood.y = float(at<int32_t>(it, tr1::ITEM_POS_Y)); stood.z = float(at<int32_t>(it, tr1::ITEM_POS_Z)); }
    if (was.good) lock::tick(it); // VENICE lock: before she is asked where she stands
    if (was.good) { was.x = float(at<int32_t>(it, tr1::ITEM_POS_X)); was.y = float(at<int32_t>(it, tr1::ITEM_POS_Y)); was.z = float(at<int32_t>(it, tr1::ITEM_POS_Z)); }
    her_turn = it && on_foot() && (was.good || *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) == 0);
    if (her_turn) tops::look(it, was.good); else tops::nobody();
    toys::before(it,was.good && her_turn && !quest_staged() && !rides::aboard() && rooms_here()<0); // JOY toys
    climb::before(it, her_turn && (was.good || climb::coast(it)) && !quest_staged() && !rides::aboard() && (rooms_here() < 0 || wild::here() || rooms_track()));
    bench::before(it, was.good && her_turn && !toys::busy() && !quest_staged() && !rides::aboard() && (rooms_here()<0 || shen::chair || parlour::chair)); // JOY bench, DAGGER shen
    over::before(it, !bench::busy() && !toys::busy() && her_turn && !quest_staged() && !rides::aboard() && (rooms_here() < 0 || wild::here()), was.good, climb::busy()); // JOY over
}
bool her_move() { return her_turn; }
int her_floor(int x, int z, int floor) {
    if (!her_turn) return floor;
    uint8_t* const it = tr1::lara_item();
    if (!it || std::abs(x - at<int32_t>(it, tr1::ITEM_POS_X)) > 700 || std::abs(z - at<int32_t>(it, tr1::ITEM_POS_Z)) > 700) return floor;
    const float cx = float(x) - kX0, cz = float(z) - kZ0, feet = kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y));
    float best = kY0 - float(floor);
    if (wild::here()) {
        float low,high;
        wild::limits(low,high);
        if (best>high && feet>=low && feet<=high) best=low;
    }
    if (was.good && rooms_floor(cx, feet, cz, best)) return int(std::lround(kY0 - best));
    int things[32], n = 0;
    tops::floor(cx, cz, feet, airborne(it), best, things, n);
    if (was.good) {
        if (!airborne(it)) playground::support(cx, cz, feet, best);
        const auto u = cityphys::over(cx, feet, cz, airborne(it) ? kLeap : stride::link().single ? 195.3f : kStep, 40.f, things, n); // JOY stride
        if (u.kind != cityphys::NOTHING && u.y > best) best = u.y;
        climb::floor(cx, feet, cz, airborne(it), best);
        over::support(cx,feet,cz,airborne(it),best); // JOY over
        toys::floor(cx,feet,cz,airborne(it),best); // JOY toys
    }
    return int(std::lround(kY0 - best));
}
namespace {
std::atomic<float> roof{0.f};
// Five looks up from the camera, one a tick: what is over it keeps the rain off.
void look_up(float soles) {
    static bool hit[5] = {};
    static int turn = 0;
    static float x = 0, z = 0;
    const float at_[3] = {float(g_eye[0]) - kX0, kY0 - float(g_eye[1]), float(g_eye[2]) - kZ0};
    const bool cut = std::hypot(at_[0] - x, at_[2] - z) > 1400.f;
    x = at_[0]; z = at_[2];
    for (int k = cut ? 0 : turn; k < (cut ? 5 : turn + 1); ++k) {
        const float a = k * 1.5708f, r = k < 4 ? 190.f : 0.f;
        const float from[3] = {x + r * std::cos(a), at_[1], z + r * std::sin(a)}, to[3] = {from[0], at_[1] + 26000.f, from[2]};
        hit[k] = cityphys::ray(from, to, cityphys::SEE_FIXED).hit;
    }
    turn = (turn + 1) % 5;
    // Glass and iron over a station have nothing to stand on, but the sky's shape knows them.
    const float dim = 1.f - (sky_over(float(g_eye[0]), (std::max)(soles, float(g_eye[1])), float(g_eye[2])) - .22f) / .14f;
    const float want = sunk(float(g_eye[0]), float(g_eye[1]), float(g_eye[2])) ? 1.f : (std::min)(1.f, (std::max)(dim, (hit[0] + hit[1] + hit[2] + hit[3] + hit[4]) * .2f)), now = roof.load(std::memory_order_relaxed);
    roof.store(cut ? want : now + (std::max)(-.06f, (std::min)(.06f, want - now)), std::memory_order_relaxed);
}
}
float shelter() { return roof.load(std::memory_order_relaxed); }

namespace {
std::atomic<float> sunlit{1.f}, her_x{0.f}, her_y{0.f}, her_z{0.f};
std::atomic<RoomLight> rooms{nullptr};
float lit[4] = {1, 1, 1, 0}, leans[4] = {};
// Is the sun on her? Two looks, at the hips and the head, one a tick.
void look_sun(uint8_t* it) {
    static bool hit[2] = {};
    static int turn = 0;
    static float sun[3];
    static int day = -1;
    if (const int now = year::today(); now != day) { day = now; sun_of(day, sun); sun[1] = -sun[1]; }
    const float x = float(at<int32_t>(it, tr1::ITEM_POS_X)), y = float(at<int32_t>(it, tr1::ITEM_POS_Y)), z = float(at<int32_t>(it, tr1::ITEM_POS_Z));
    turn ^= 1;
    const float from[3] = {x - kX0, kY0 - y + (turn ? 680.f : 380.f), z - kZ0};
    const float to[3] = {from[0] + sun[0] * 40000.f, from[1] + sun[1] * 40000.f, from[2] + sun[2] * 40000.f};
    hit[turn] = cityphys::ray(from, to, cityphys::SEE_FIXED).hit;
    const float want = hit[0] ? hit[1] ? 0.f : .5f : hit[1] ? .5f : 1.f, now = sunlit.load(std::memory_order_relaxed);
    sunlit.store(now + (std::max)(-.14f, (std::min)(.14f, want - now)), std::memory_order_relaxed);
    her_x.store(x, std::memory_order_relaxed); her_y.store(y, std::memory_order_relaxed); her_z.store(z, std::memory_order_relaxed);
}
}
// Her limbs as the last picture had them, from the joints the engine keeps of it.
void cast_her(bool there) {
    uint8_t* const it = there ? tr1::lara_item() : nullptr;
    if (!it) { figure(nullptr); return; }
    static const auto joint = reinterpret_cast<void(__fastcall*)(uint8_t*, int32_t*, int)>(g_base + tr1::RVA_JOINT_ABS_POS);
    struct Limb { int a, b; int16_t end[3]; float ra, rb; };        // b < 0: a point in a's own space
    static const Limb limb[15] = {
        {0, 7, {}, 104, 92}, {7, 14, {}, 96, 74}, {14, -1, {0, -96, 8}, 66, 70},
        {1, 2, {}, 70, 50}, {2, 3, {}, 50, 36}, {3, -1, {0, 52, 96}, 32, 26},
        {4, 5, {}, 70, 50}, {5, 6, {}, 50, 36}, {6, -1, {0, 52, 96}, 32, 26},
        {8, 9, {}, 40, 32}, {9, 10, {}, 31, 25}, {10, -1, {0, 74, 0}, 26, 18},
        {11, 12, {}, 40, 32}, {12, 13, {}, 31, 25}, {13, -1, {0, 74, 0}, 26, 18}};
    float rows[30][4];
    int32_t p[15][3];
    for (int i = 0; i < 15; ++i) { p[i][0] = p[i][1] = p[i][2] = 0; joint(it, p[i], i); }
    const float x = float(at<int32_t>(it, tr1::ITEM_POS_X)), z = float(at<int32_t>(it, tr1::ITEM_POS_Z));
    if (std::hypot(float(p[0][0]) - x, float(p[0][2]) - z) > 1500.f) { figure(nullptr); return; }     // of another place
    for (int i = 0; i < 15; ++i) {
        const Limb& l = limb[i];
        int32_t e[3] = {l.end[0], l.end[1], l.end[2]};
        if (l.b < 0) joint(it, e, l.a); else for (int k = 0; k < 3; ++k) e[k] = p[l.b][k];
        for (int k = 0; k < 3; ++k) { rows[2 * i][k] = float(p[l.a][k]); rows[2 * i + 1][k] = float(e[k]); }
        rows[2 * i][3] = l.ra; rows[2 * i + 1][3] = l.rb;
    }
    const int lens = at<int32_t>(reinterpret_cast<uint8_t*>(g_base), tr1::RVA_CAMERA_TYPE);
    figure(rows, lens != 1 && lens != 4 && !quest_scene_on());
}
namespace {
void(__fastcall* g_show)(uint8_t*) = nullptr;
void __fastcall show_hook(uint8_t* it) {
    if (it == tr1::lara_item() && she_is_in_the_way()) return;      // her shadow stays
    if (it == tr1::lara_item() && (bus_hides_her() || rooms_hides_her() || filmplay::without_her())) return;
    g_show(it);
}
}
void her_install() {
    static const uint8_t expect[] = {0x40, 0x55, 0x41, 0x54, 0x48, 0x83, 0xEC, 0x48};
    void* orig = nullptr;
    if (!install_entry_hook(g_base + tr1::RVA_SHOW_LARA, expect, sizeof expect, sizeof expect, reinterpret_cast<void*>(&show_hook), &orig)) return;
    g_show = reinterpret_cast<void(__fastcall*)(uint8_t*)>(orig);
    log("city: her picture +0x%X hooked (she is left out where one sees with her eyes)", tr1::RVA_SHOW_LARA);
}
void room_light(RoomLight f) { rooms.store(f); }
const float* her_light() { return lit; }
const float* her_lean() { return leans; }
void light_her(const View& v) {
    const float p[3] = {her_x.load(std::memory_order_relaxed), her_y.load(std::memory_order_relaxed) - 480.f, her_z.load(std::memory_order_relaxed)};
    cast_her(here(p[2]) && ready() && !bus_hides_her() && !rooms_hides_her() && !filmplay::without_her() && !(veh_rt::is_riding() && !veh_rt::is_bailing()));
    if (!here(p[2]) || !ready()) { lit[3] = 0; return; }
    float rgb[3];
    const RoomLight f = rooms.load();
    float lean[3] = {};
    const bool room = f && f(p, rgb, lean);
    if (!room) glow(v, p, sunlit.load(std::memory_order_relaxed), rgb);
    for (int k = 0; k < 3; ++k) leans[k] = lit[3] > 1.5f ? leans[k] + (lean[k] - leans[k]) * .15f : lean[k];
    for (int k = 0; k < 3; ++k) lit[k] = lit[3] > 0 ? lit[k] + (rgb[k] - lit[k]) * .15f : rgb[k];
    lit[3] = room ? 2.f : 1.f;
}

namespace {
// South of the city the A37 has its drivers, but no physics: the engine's own floor and walls hold her there.
void on_the_road(uint8_t* it) {
    static float px = 0, pz = 0;
    Watch w;
    w.x = float(at<int32_t>(it, tr1::ITEM_POS_X)); w.y = float(at<int32_t>(it, tr1::ITEM_POS_Y)); w.z = float(at<int32_t>(it, tr1::ITEM_POS_Z));
    const bool jump = std::hypot(w.x - px, w.z - pz) > 1500.f;
    w.vx = jump ? 0.f : w.x - px; w.vz = jump ? 0.f : w.z - pz;
    px = w.x; pz = w.z;
    w.yaw = float(at<int16_t>(it, tr1::ITEM_ROT_Y)) * (6.2831853f / 65536.f);
    w.ex = float(g_eye[0]); w.ey = float(g_eye[1]); w.ez = float(g_eye[2]);
    const float lx = w.x - w.ex, lz = w.z - w.ez, l = std::hypot(lx, lz);
    w.lx = l > 1 ? lx / l : 0.f; w.lz = l > 1 ? lz / l : 1.f;
    w.riding = bus_aboard() || bike_riding() || (veh_rt::is_riding() && !veh_rt::is_bailing());
    if (w.riding) { w.half = 370; w.front = w.rear = 860; }
    float slim, half_long;
    if (two_riding(&slim, &half_long)) { w.half = slim; w.front = w.rear = half_long; }
    w.bus = bus_slot();
    life_step(w);
    bus_after(it);
    if (w.riding || quest_staged()) return;
    float turned = 0;
    if (tops::carry(w.x, w.y, w.z, turned)) {               // what she stands on takes her along
        at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(w.x));
        at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(w.y));
        at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(w.z));
        at<int16_t>(it, tr1::ITEM_ROT_Y) = int16_t(at<int16_t>(it, tr1::ITEM_ROT_Y) + int(turned * (65536.f / 6.2831853f)));
        px = w.x; pz = w.z;
    }
    float x = w.x, z = w.z;
    Touch touch;
    int things[8], nt = 0, slots[8], ns = 0;
    tops::follow();
    tops::passes(x - kX0, kY0 - w.y, z - kZ0, airborne(it) ? kLeap : kStep, things, nt, slots, ns);
    if (!life_push(x, w.y, z, 105.f, touch, slots, ns)) return;
    // Out of its way, but never into a wall or down a bank.
    float was_ = 0, now = 0;
    const auto& f = country::field();
    const bool there = country::height(f, x, z, now);
    if (there && (!country::height(f, w.x, w.z, was_) || std::fabs(now - was_) < 220.f)) {
        at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(x));
        at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(z));
    }
    const float v = std::hypot(touch.vx, touch.vz);
    if (!touch.ahead || v < 2.4f * 434.f) return;
    const float ax = touch.vx / v, az = touch.vz / v, off = (std::min)(60.f, 14.f + v / 120.f) * touch.side;
    if (veh_rt::knock_lara(it, touch.vx * .8f / 30.f + az * off, touch.vz * .8f / 30.f - ax * off, v / 30.f)) log("city: Lara hit on the road at %.1f m/s", v / 434.f);
}
}

#if defined(WITH_BEASTS) && __has_include("stage.h")
#include "beasts_game.inl"
#endif
void after_lara() {
    if(strip::flying) { her_turn=false; roof=0.f; return; } // JOY strip
    mindplay::episode_tick();
    if (!ready()) { roof.store(0.f, std::memory_order_relaxed); return; }
    if (!cityphys::ready()) {
        // Walls that do not hold are no town: without them all of it is left out (city_pass.inl), and it is asked for once.
        if (shortage::out(shortage::City)) return;
        std::string why;
        if (!shortage::open(shortage::Physics, 60, [&] { return cityphys::load(&section, why); }, [] { cityphys::close(); })) {
            shortage::leave(shortage::City, why.empty() || why == "no memory" ? shortage::NoMemory : shortage::BadFile, why.empty() ? "its walls" : why.c_str());
            return;
        }
        log("city: physics on");
    }
    uint8_t* const it = tr1::lara_item();
    if (!it) return;
    const float z = float(at<int32_t>(it, tr1::ITEM_POS_Z));
    crowd_missed(it);                                       // on the footpaths of the country, too
    if (!here(z)) {
        if (chamber::playing || parlour::playing || parlour::serving.left || parlour::serving.lift) rooms_lara(nullptr); // VENICE parlour, JOY chamber
        playground::leave();
        climb::after(it, her_turn && !quest_staged() && climb::coast(it));
        if (her_turn && !climb::busy()) tops::after(it);
        her_turn = false;
        roof.store(0.f, std::memory_order_relaxed);
        if (!climb::busy()) on_the_road(it);
        return;
    }
    look_up(float(at<int32_t>(it, tr1::ITEM_POS_Y)));
    look_sun(it);
    her_turn = false;
    const bool staged = quest_staged() || rides::aboard();  // the scene has her on its marks, on a seat among them; or she sits on a wooden horse
    rides::control(it, !staged && on_foot() && !climb::busy() && rooms_here() < 0);
    if (!toys::busy() && !staged && !climb::busy() && !rooms_aboard() && !bus_aboard() && !bike_riding() && (!veh_rt::is_riding() || veh_rt::is_bailing())) walk(it); // JOY toys
    if (!staged && !wild::here() && on_foot()) dive::tick(it,was.x,was.y,was.z,was.good && water_status()==1); // JOY dive
    if (wild::here()) wild::swimmer(water_status(),at<int16_t>(tr1::lara_info(),tr1::INFO_AIR));
    rooms_lara(it);
#if defined(WITH_BEASTS) && __has_include("stage.h")
    beasts::control(it);
#endif
    if (!staged) bench::after(it); // JOY bench
    toys::after(it,on_foot() && !staged && !climb::busy() && rooms_here()<0); // JOY toys
    climb::after(it, !toys::busy() && on_foot() && !staged && (rooms_here() < 0 || wild::here() || rooms_track()));
    if (!toys::busy() && on_foot() && !rides::aboard() && !climb::busy()) tops::after(it); else tops::nobody(); // JOY toys
    snowball::step(it,on_foot() && !staged && !climb::busy() && rooms_here()<0 && !bench::busy()); // JOY winter
    pause::step(it,on_foot() && !staged && !rides::aboard() && rooms_here()<0); // JOY pause
    const float focus[3] = {float(at<int32_t>(it, tr1::ITEM_POS_X)) - kX0, kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y)), float(at<int32_t>(it, tr1::ITEM_POS_Z)) - kZ0};
    {   // the town goes about its business round her, before anything is pushed
        static float px = 0, py = 0, pz = 0;
        Watch w;
        w.x = focus[0] + kX0; w.y = kY0 - focus[1]; w.z = focus[2] + kZ0;
        const bool jump = std::hypot(w.x - px, w.z - pz) > 1500.f;
        w.vx = jump ? 0.f : w.x - px; w.vz = jump ? 0.f : w.z - pz;
        px = w.x; py = w.y; pz = w.z;
        w.yaw = float(at<int16_t>(it, tr1::ITEM_ROT_Y)) * (6.2831853f / 65536.f);
        const int32_t* const eye_ = g_eye;
        w.ex = float(eye_[0]); w.ey = float(eye_[1]); w.ez = float(eye_[2]);
        const float lx = w.x - w.ex, lz = w.z - w.ez, l = std::hypot(lx, lz);
        w.lx = l > 1 ? lx / l : 0.f; w.lz = l > 1 ? lz / l : 1.f;
        w.riding = bus_aboard() || bike_riding() || (veh_rt::is_riding() && !veh_rt::is_bailing());
        if (w.riding) { w.half = 370; w.front = w.rear = 860; }
        float slim, half_long;
        if (two_riding(&slim, &half_long)) { w.half = slim; w.front = w.rear = half_long; }
        snowmarks::floor_at = cityphys::ground;
        if (w.riding && !bus_aboard()) flats::wheels(focus,w.vx,w.vz,w.half<200 ? 0.f : w.half*.82f); // JOY flats
        if (w.riding && !bus_aboard()) snowmarks::wheels(focus[0],focus[1],focus[2],w.vx,w.vz,w.half<200 ? 0.f : w.half*.82f,w.half<200 ? 24.f : 44.f);
        if (litter::active) { // JOY leaves
            int anim=at<int16_t>(it,tr1::ITEM_ANIM);
            bool slide=(anim>=146 && anim<=148) || anim==151 || anim==70 || anim==104;
            litter::player(focus,w.vx,w.vz,w.yaw,on_foot() && !staged && !climb::busy() && rooms_here()<0,
                airborne(it),slide,w.riding && !bus_aboard() ? (w.half<200 ? 0.f : w.half*.82f) : -1.f,citysound::play);
        }
        w.bus = bus_slot();
        life_step(w);
        bus_after(it);
        float turned = 0;
        if (tops::carry(w.x, w.y, w.z, turned)) {               // what she stands on takes her along
            at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(w.x));
            at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(w.y));
            at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(w.z));
            at<int16_t>(it, tr1::ITEM_ROT_Y) = int16_t(at<int16_t>(it, tr1::ITEM_ROT_Y) + int(turned * (65536.f / 6.2831853f)));
            px = w.x; py = w.y; pz = w.z;
        }
        Walker her;
        her.x = w.x; her.y = w.y; her.z = w.z; her.vx = w.vx; her.vz = w.vz; her.ex = w.ex; her.ey = w.ey; her.ez = w.ez; her.lx = w.lx; her.lz = w.lz;
        her.riding = w.riding;
        playground::step(it, focus, w.yaw, w.riding || staged);
        nods_step(her, [](const float a[3], const float b[3]) { return cityphys::ray(a, b, cityphys::SEE_FIXED & ~(1u << cityphys::PROP)).hit; },
                  [](int row, bool out) { if (!trmod::loose::set_out(row, out)) { if (out) cityphys::restore(row); else cityphys::take(row); } });
        trmod::loose::step(focus, w.yaw, !w.riding && !staged && !climb::busy(), w.riding);
        if (!w.riding && !staged && !climb::busy()) {
            float x = w.x, z1 = w.z;
            Touch touch;
            float cx = x - kX0, cz = z1 - kZ0;
            const bool rail = moves_push(cx, kY0 - w.y, cz, 105.f, touch) | yearshow::push(cx, kY0 - w.y, cz, 105.f);
            if (rail) { x = cx + kX0; z1 = cz + kZ0; }
            int things[8], nt = 0, slots[8], ns = 0;
            tops::follow();
            tops::passes(cx, kY0 - w.y, cz, airborne(it) ? kLeap : kStep, things, nt, slots, ns);
            if (life_push(x, w.y, z1, 105.f, touch, slots, ns) || rail) {
                // Pushed as far as the walls let her, never through a parapet.
                cityphys::Walk k;
                k.from[0] = w.x - kX0; k.from[1] = k.to[1] = kY0 - w.y; k.from[2] = w.z - kZ0;
                k.to[0] = x - kX0; k.to[2] = z1 - kZ0;
                k.who = 1;
                std::copy(things, things + nt, k.pass); k.passes = nt;
                const auto s = cityphys::slide(k);
                if (!s.stuck) {
                    at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(s.pos[0] + kX0));
                    at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(s.pos[2] + kZ0));
                }
                // Faster than a jog it throws her, on the way it goes and out of its way.
                const float v = std::hypot(touch.vx, touch.vz);
                if (touch.ahead && v > 2.4f * 434.f && !veh_rt::is_riding()) {
                    const float ax = touch.vx / v, az = touch.vz / v, off = (std::min)(60.f, 14.f + v / 120.f) * touch.side;
                    if (veh_rt::knock_lara(it, touch.vx * .8f / 30.f + az * off, touch.vz * .8f / 30.f - ax * off, v / 30.f))
                        log("city: Lara hit at %.1f m/s", v / 434.f);
                }
            }
        }
    }
    cityphys::step(focus);
    {
        cityphys::Heard h[32];
        const int n = cityphys::struck(h, 32);
        for (int i = 0; i < n; ++i) if (h[i].thing >= 0 && h[i].mass > 400) car_struck(h[i].thing, h[i].at, nullptr, speeds::old(h[i].speed));
    }
    if (cfg_testing()) {
        static int n = 0;
        if (++n % 300 == 0) {
            const auto s = cityphys::stats();
            log("city: physics %.2f ms (calls %.2f), %d pieces of ground, %d bodies, %d awake, %d moved, %u lost", s.ms, s.calls_ms, s.chunks, s.bodies, s.awake, s.moved, s.lost);
            const Life l = life_stats();
            log("city: %d cars on the move, %d waiting, %d people, %.2f ms", l.cars, l.parked, l.people, l.ms);
            log("city: trains %s", moves_story());
            log("city: %s", life_near(focus[0] + kX0, kY0 - focus[1], focus[2] + kZ0).c_str());
        }
    }
}

Knock ride(const Ride& r) {
    Knock k;
    if (!here(*r.z)) return life_ride(r);
    cityphys::Box b;
    const float sn = std::sin(*r.yaw), cs = std::cos(*r.yaw), mid = (r.front - r.rear) * .5f, tall = (std::max)(120.f, (r.height - 70.f) * .5f);
    b.to[0] = *r.x + sn * mid - kX0; b.to[1] = kY0 - *r.y + 70.f + tall; b.to[2] = *r.z + cs * mid - kZ0;
    b.from[0] = r.x0 + std::sin(r.yaw0) * mid - kX0; b.from[1] = kY0 - r.y0 + 70.f + tall; b.from[2] = r.z0 + std::cos(r.yaw0) * mid - kZ0;
    b.turn[1] = std::sin(*r.yaw * .5f); b.turn[3] = std::cos(*r.yaw * .5f);
    b.half[0] = r.half_width; b.half[1] = tall; b.half[2] = (r.front + r.rear) * .5f;
    b.vel[0] = *r.vx; b.vel[1] = -(*r.y - r.y0); b.vel[2] = *r.vz;
    b.spin = *r.yaw_rate;
    b.mass = r.mass;
    b.who = r.who;
    if (life_hit(b.to, b.turn, b.half, b.vel, b.mass)) log("city: ran into somebody's car");
    const auto p = cityphys::push_box(b);
    if (!p.count && !p.stuck) return life_ride(r);
    const float vx = *r.vx, vz = *r.vz;
    if (p.stuck) { *r.x = r.x0; *r.z = r.z0; *r.yaw = r.yaw0; }
    else { *r.x += p.pos[0] - b.to[0]; *r.z += p.pos[2] - b.to[2]; }
    *r.vx = p.vel[0]; *r.vz = p.vel[2];
    *r.yaw_rate = p.stuck ? 0.f : p.spin;
    *r.speed = *r.vx * sn + *r.vz * cs;
    k.dv = std::hypot(*r.vx - vx, *r.vz - vz);
    float best = -1.f;
    for (int i = 0; i < p.count && i < 8; ++i) {
        const auto& t = p.touch[i];
        if (t.impulse > 400.f || t.gave) citysound::hit(t.at, t.matter, t.impulse, t.kind == cityphys::PROP ? 100.f : 2000.f, false, (1 << 20) + t.index);
        if (t.kind == cityphys::PROP && t.impulse > 1000.f) {
            // Two cars take the same blow: what the lighter one of them would lose by it.
            const float in[3] = {-t.normal[0], -t.normal[1], -t.normal[2]};
            car_struck(t.index, t.at, in, speeds::old(t.impulse / (std::min)(r.mass, 1500.f)));
        }
        if (t.impulse <= best) continue;
        best = t.impulse;
        k.nx = -t.normal[0]; k.nz = -t.normal[2];
        const float dx = t.at[0] + kX0 - *r.x, dz = t.at[2] + kZ0 - *r.z;
        k.lx = dx * cs - dz * sn; k.lz = dx * sn + dz * cs;
        k.solid = !t.gave;
    }
    // Those the drivers still have: a nudge, or no spare wreck left to make of them.
    const Knock soft = life_ride(r);
    return soft.dv > k.dv ? soft : k;
}

bool open_spot(float x, float y, float z) {
    if (!here(z)) return true;
    cityphys::Walk w;
    w.from[0] = w.to[0] = x - kX0; w.from[1] = w.to[1] = kY0 - y; w.from[2] = w.to[2] = z - kZ0;
    w.who = -1;
    const auto s = cityphys::slide(w);
    return !s.stuck && s.over >= w.to[1] + w.height && std::hypot(s.pos[0] - w.to[0], s.pos[2] - w.to[2]) < 2.f;
}
bool free_spot(float x, float y, float z) {
    if (!here(z)) return true;
    cityphys::Walk w;
    w.from[0] = w.to[0] = x - kX0; w.from[1] = w.to[1] = kY0 - y; w.from[2] = w.to[2] = z - kZ0;
    w.radius = 80;
    w.who = -1;
    return !cityphys::slide(w).stuck;
}

// The pitches one sees are not all in the physics, which has flat tops and the strips she walks on. For the lens over a climb
// their triangles are gone through as well: ten thousand in the whole town, by cells of eight blocks.
static float roof_sight(const float from[3], const float to[3]) {
    struct Tri { float a[3], u[3], v[3]; };
    constexpr float kCell = 8192.f;
    constexpr int kAcross = 128; // JOY grid
    static std::vector<Tri> tris;
    static std::vector<int> cells[kAcross * kAcross];
    static const uint8_t* of = nullptr;
    const File* f = file();
    if (!f) return 1.f;
    if (of != f->raw.data()) {
        of = f->raw.data();
        tris.clear();
        for (auto& c : cells) c.clear();
        size_t nm = 0, nc = 0, nv = 0, ni = 0, nn = 0;
        const Mesh* mesh = f->get<Mesh>("MESH", nm);
        const Chunk* chunk = f->get<Chunk>("CHNK", nc);
        const Vertex* vert = f->get<Vertex>("VERT", nv);
        const uint32_t* index = f->get<uint32_t>("INDX", ni);
        const char* names = f->get<char>("MATS", nn);
        if (!mesh || !chunk || !vert || !index || !names || nc != size_t(f->size/f->chunk)*(f->size/f->chunk)) return 1.f;
        bool pitch[256] = {};
        for (size_t at = 0, k = 0; at < nn && k < 256; ++k) {
            const std::string s(names + at, strnlen(names + at, nn - at));
            pitch[k] = s == "tiles" || s == "slate" || s == "felt" || s == "copper";
            at += s.size() + 1;
        }
        for (size_t c = 0; c < nc; ++c) {
            if (chunk[c].mesh >= nm) continue;
            const Mesh& m = mesh[chunk[c].mesh];
            const float o[3] = {(float(c / (f->size/f->chunk)) + .5f) * 32768.f, float(f->middle), (float(c % (f->size/f->chunk)) + .5f) * 32768.f};
            if (size_t(m.first[0]) + m.count[0] > ni) continue;
            for (uint32_t i = 0; i + 2 < m.count[0]; i += 3) {
                const Vertex* q[3];
                bool ok = true;
                for (int k = 0; k < 3; ++k) {
                    const size_t at = size_t(m.base) + index[m.first[0] + i + k];
                    if (at >= nv) { ok = false; break; }
                    q[k] = vert + at;
                }
                if (!ok || q[0]->mat > 255 || !pitch[q[0]->mat] || q[0]->n[1] < 40) continue;
                Tri t;
                float p[3][3], lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
                for (int k = 0; k < 3; ++k) {
                    for (int j = 0; j < 3; ++j) p[k][j] = q[k]->p[j] * m.scale + o[j];
                    lo[0] = (std::min)(lo[0], p[k][0]); hi[0] = (std::max)(hi[0], p[k][0]);
                    lo[1] = (std::min)(lo[1], p[k][2]); hi[1] = (std::max)(hi[1], p[k][2]);
                }
                for (int j = 0; j < 3; ++j) { t.a[j] = p[0][j]; t.u[j] = p[1][j] - p[0][j]; t.v[j] = p[2][j] - p[0][j]; }
                const int x0 = (std::max)(0, int(lo[0] / kCell)), x1 = (std::min)(kAcross - 1, int(hi[0] / kCell));
                const int z0 = (std::max)(0, int(lo[1] / kCell)), z1 = (std::min)(kAcross - 1, int(hi[1] / kCell));
                for (int x = x0; x <= x1; ++x) for (int z = z0; z <= z1; ++z) cells[x * kAcross + z].push_back(int(tris.size()));
                tris.push_back(t);
            }
        }
        log("city: %d pitches of roofs for the lens", int(tris.size()));
    }
    const float d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    float open = 1.f;
    const int x0 = (std::max)(0, int((std::min)(from[0], to[0]) / kCell)), x1 = (std::min)(kAcross - 1, int((std::max)(from[0], to[0]) / kCell));
    const int z0 = (std::max)(0, int((std::min)(from[2], to[2]) / kCell)), z1 = (std::min)(kAcross - 1, int((std::max)(from[2], to[2]) / kCell));
    for (int x = x0; x <= x1; ++x) for (int z = z0; z <= z1; ++z) for (const int i : cells[x * kAcross + z]) {
        const Tri& t = tris[i];
        const float h[3] = {d[1] * t.v[2] - d[2] * t.v[1], d[2] * t.v[0] - d[0] * t.v[2], d[0] * t.v[1] - d[1] * t.v[0]};
        const float det = t.u[0] * h[0] + t.u[1] * h[1] + t.u[2] * h[2];
        if (std::fabs(det) < 1.f) continue;
        const float s[3] = {from[0] - t.a[0], from[1] - t.a[1], from[2] - t.a[2]};
        const float a = (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]) / det;
        if (a < 0.f || a > 1.f) continue;
        const float q[3] = {s[1] * t.u[2] - s[2] * t.u[1], s[2] * t.u[0] - s[0] * t.u[2], s[0] * t.u[1] - s[1] * t.u[0]};
        const float b = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) / det;
        if (b < 0.f || a + b > 1.f) continue;
        const float w = (t.v[0] * q[0] + t.v[1] * q[1] + t.v[2] * q[2]) / det;
        if (w > .02f && w < open) open = w;
    }
    return open;
}

void seen_from(int x, int y, int z) { g_eye[0] = x; g_eye[1] = y; g_eye[2] = z; }
namespace {
std::atomic<unsigned long long> g_at_her{0};             // when the lens was last so near that her head would fill the picture; ms
}
bool she_is_in_the_way() { return GetTickCount64() - g_at_her.load() < 120; }
namespace {
// In the aeroplane (JOY strip). The engine's camera comes after her by a share of the way a tick, which at 120 m/s is thirty metres: it would
// stand behind the tail. Here it hangs from her seat as that is drawn, and looks where the mouse looks. What the engine adds to the mouse's
// height is taken from the last picture on the ground.
void aboard(double her[3], int& x, int& y, int& z, int& tx, int& ty, int& tz) {
    static float add = 0;
    const int16_t* const mouse = reinterpret_cast<const int16_t*>(g_base + tr1::RVA_CAMERA_INPUT);
    constexpr float turn = 3.14159265f / 32768.f;
    float yaw = mouse[0] * turn, pitch = mouse[tr1::CAMERA_INPUT_PITCH / 2] * turn;
    if (!strip::flying) {
        const float up = std::atan2(float(y - ty), std::hypot(float(tx - x), float(tz - z)));
        add += ((std::max)(-.35f, (std::min)(.35f, up - pitch)) - add) * .1f;
        return;
    }
    const plane::Machine craft = plane::read(strip::share());
    const uint8_t* const face = *reinterpret_cast<uint8_t* const*>(g_base + tr1::RVA_IFACE_PTR);
    if (!face || !(face[tr1::IFACE_FLAGS] & 2)) yaw = craft.yaw + strip::yaw - 3.14159265f / 2, pitch = -.12f, add = 0;    // the old controls: behind her, out of the door
    const auto at = strip::level(plane::Flight().seat(craft) + kit::V3{0, .34f, 0});
    const float tip = (std::max)(-1.4f, (std::min)(1.4f, pitch + add)), flat = std::cos(tip);
    const float d[3] = {std::sin(yaw) * flat, -std::sin(tip), std::cos(yaw) * flat}, far_ = 3.1f * strip::m;
    her[0] = at.x; her[1] = at.y; her[2] = at.z;
    tx = int(std::lround(at.x)); ty = int(std::lround(at.y)); tz = int(std::lround(at.z));
    x = int(std::lround(at.x - d[0] * far_)); y = int(std::lround(at.y - d[1] * far_)); z = int(std::lround(at.z - d[2] * far_));
}
}
// While she has her head over the water the lens has it too: looking up from the sea it floats a hand over it, and rides on what comes in. The view
// is only lifted, never turned; and it goes under when she does.
void dry_lens(sight::V& e, sight::V& at, float seconds) {
    static float dry = 1, crest = 0;
    const bool under = *reinterpret_cast<const int16_t*>(static_cast<const uint8_t*>(tr1::lara_info()) + tr1::INFO_WATER_STATUS) == 1;
    dry = (std::max)(0.f, (std::min)(1.f, dry + (under ? -4.f : 3.f) * seconds));
    const float cx = e.x - kX0, cz = e.z - kZ0, up = kY0 - e.y, still = tide::sea(cx, cz);
    if (up > still + 900 || up < still - 1400) { crest = 0; return; }
    float wave = 0;
    if (murk::felt.good(cx / 434.f, cz / 434.f)) wave = (std::max)(0.f, murk::felt.crest * 434.f - 2560.f - still);
    else if (const auto w = swash::at(cx, cz); w.valid && w.depth > .06f) wave = (std::max)(0.f, w.surface - still);
    crest += (std::max)(-40.f * seconds, (std::min)(700.f * seconds, wave - crest));
    const float over = (still + crest + 95.f - up) * dry;
    if (over <= 0 || !sunk(e.x, kY0 - still + 60.f, e.z)) return;
    e.y -= over; at.y -= over;
}
// One rule for all of the town (city_sight.h): the mouse says where one looks, and what is in the way brings the lens nearer.
void eye(const double about[3], int& x, int& y, int& z, int& tx, int& ty, int& tz) {
    double her[3] = {about[0], about[1], about[2]};
    aboard(her, x, y, z, tx, ty, tz);
    struct Keep { int &x, &y, &z; ~Keep() { g_eye[0] = x; g_eye[1] = y; g_eye[2] = z; } } keep{x, y, z};
    static sight::State state;
    static float raised = 0;
    static unsigned long long when = 0;
    static bool hidden = false;
    const unsigned long long now = GetTickCount64();
    const float seconds = (std::min)(.1f, float(now - when) * .001f);
    when = now;
    const int hx = int(her[0]), hz = int(her[2]);
    // With a gun in her hand the lens is where the crosshair wants it; else what holds her says how far off it is.
    const bool high = !camera_at_shoulder() && climb::camera(hx, int(her[1]), hz, x, y, z);
    gaze::farther = high ? 1.62f : 1.f;
    const bool town = here(float(hz)) || here(float(z));
    const auto city = [](const sight::V& p, float* q) { q[0] = p.x - kX0; q[1] = kY0 - p.y; q[2] = p.z - kZ0; };
    const sight::V middle{float(her[0]), float(her[1]), float(her[2])};
    sight::V e{float(x), float(y), float(z)}, at{float(tx), float(ty), float(tz)};
    float a[3], most = 9000.f;
    city(middle, a);
    const bool inside = town && rooms_inside(a, sight::len(e - middle), most), wild_ = inside && wild::here(), aboard = inside && rooms_aboard();
    // (a trunk goes by before the lens as it does before the eyes: in a wood it would jump at every step)
    const unsigned see = (wild_ ? cityphys::SEE_FIXED : cityphys::SEE_FIXED & ~(1u << cityphys::PROP)) & ~cityphys::SEE_STEMS;
    const auto world = [&](const sight::V& p, const sight::V& q) {
        const float from[3] = {p.x, p.y, p.z}, to[3] = {q.x, q.y, q.z};
        if (!town) return (std::min)(life_sight(from, to), ready() ? Shed().open(from, to) : 1.f);     // in the yard the engine keeps to its own walls
        float s[3], o[3];
        city(p, s); city(q, o);
        float open = inside ? rooms_seen(s, o) : life_sight(from, to);         // a bus or a lorry beside her is a wall as well
        open = (std::min)(open, rope::sight(s, o));                             // JOY rope: so is a cabin that comes by
        if (aboard) return open;
        const auto r = cityphys::ray(s, o, see);
        if (r.hit && !inside && r.kind == cityphys::GROUND && r.matter == cityphys::WATER) {        // the sea is no wall: the lens goes through it (dry_lens says when)
            const float below[3] = {r.at[0], r.at[1] - 6, r.at[2]};
            const auto bed = cityphys::ray(below, o, see);
            if (bed.hit) open = (std::min)(open, r.t + (1 - r.t) * bed.t);
        }
        else if (r.hit) open = (std::min)(open, r.t);
        return high && !inside ? (std::min)(open, roof_sight(s, o)) : open;
    };
    const plane::Machine craft = strip::flying ? plane::read(strip::share()) : plane::Machine();          // JOY strip: the airframe about her
    const auto way = [&](const sight::V& p, const sight::V& q) {
        const float open = world(p, q);
        return strip::flying ? (std::min)(open, craft.sight(strip::here(p.x, p.y, p.z), strip::here(q.x, q.y, q.z))) : open;
    };
    // What stands behind her on the street, a parked car, heads in a throng: the whole view rises a little, still looking the same way.
    float lift = 0;
    if (town && !inside) {
        const float p[3] = {x - kX0, kY0 - y, z - kZ0}, far_ = (std::max)(1.f, std::hypot(p[0] - a[0], p[2] - a[2]));
        const float rx = (p[2] - a[2]) / far_, rz = -(p[0] - a[0]) / far_;
        for (const float o : {0.f, 80.f, -80.f}) {
            const float over[3] = {p[0] + rx * o, p[1] + 900.f, p[2] + rz * o}, on[3] = {over[0], p[1] - 60.f, over[2]};
            const float head[3] = {a[0], a[1] + 170.f, a[2]};           // only what comes between her and the lens: not the parasol both stand under
            if (!cityphys::ray(head, on).hit) continue;
            const auto r = cityphys::ray(over, on);
            if (r.hit && r.kind == cityphys::PROP && r.t > .02f) lift = (std::max)(lift, r.at[1] + 80.f - p[1]);
        }
        lift = (std::min)(260.f, (std::max)(lift, crowd_heads(p, a)));
    }
    raised += (std::max)(-240.f * seconds, (std::min)(420.f * seconds, lift - raised));
    if (raised > 1.f) { e.y -= raised; at.y -= raised; }
    if (town && !inside && !strip::flying) dry_lens(e, at, seconds);
    const float off = sight::behind(middle, e, at, state, seconds, most, way);
    x = int(std::lround(e.x)); y = int(std::lround(e.y)); z = int(std::lround(e.z));
    tx = int(std::lround(at.x)); ty = int(std::lround(at.y)); tz = int(std::lround(at.z));
    hidden = state.on && off < (hidden ? .60f : .48f) * sight::kM;
    if (hidden) g_at_her = now;
    if (inside) { const float q[3] = {x - kX0, kY0 - y, z - kZ0}; rooms_lens(q); }
}

// At the manor there is nothing of the town but the cars she has there.
void draw_hers() {
    static std::vector<Moving> list;
    list.clear();
    hurt_rows_begin();
    cars_draw(list, (std::min)(1.f, (std::max)(0.f, float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f)));
    move(list.data(), unsigned(list.size()));
}
void draw_loose(const View& view) {
    static std::vector<uint32_t> hidden;
    static std::vector<Moving> list;
    list.clear();
    hurt_rows_begin();
    if (!ready()) { hidden.clear(); return; }
    static const cityphys::Snapshot none{};
    const cityphys::Snapshot& s = cityphys::ready() ? cityphys::moved() : none;
    LARGE_INTEGER now, rate;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&rate);
    const float f = s.count ? (std::min)(1.f, (std::max)(0.f, float(double(now.QuadPart - s.when) / double(rate.QuadPart) * 30.))) : 1.f;
    static std::vector<uint32_t> still;
    still.clear();
    for (int i = 0; i < s.count; ++i) {
        const auto& m = s.item[i];
        Moving v;
        if (!thing(m.thing, v)) continue;
        still.push_back(m.thing);
        if (std::find(hidden.begin(), hidden.end(), m.thing) == hidden.end()) { hide(m.thing, true); hidden.push_back(m.thing); }
        if (m.state & cityphys::TAKEN) continue;
        float n = 0, d = 0;
        for (int k = 0; k < 4; ++k) d += m.q[k] * m.q0[k];
        for (int k = 0; k < 3; ++k) v.p[k] = m.p0[k] + (m.p[k] - m.p0[k]) * f;
        for (int k = 0; k < 4; ++k) { v.q[k] = m.q0[k] * (d < 0 ? -1.f : 1.f) * (1 - f) + m.q[k] * f; n += v.q[k] * v.q[k]; }
        n = 1.f / std::sqrt((std::max)(n, 1e-9f));
        for (float& q : v.q) q *= n;
        market::moved(m.thing, v);
        if (!car_worn(list, int(m.thing), v)) list.push_back(v);
    }
    for (size_t i = 0; i < hidden.size();) {
        if (std::find(still.begin(), still.end(), hidden[i]) != still.end()) { ++i; continue; }
        hide(hidden[i], false);
        hidden[i] = hidden.back();
        hidden.pop_back();
    }
    cars_give(list, still);
    const float share = (std::min)(1.f, (std::max)(0.f, float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f));
    static std::vector<Person> more;
    more.clear();
    yearshow::before(view, list, more);
    {   // the country before the town
        uint8_t* const it = tr1::lara_item();
        const float her[3] = {it ? float(at<int32_t>(it, tr1::ITEM_POS_X)) : 0.f, it ? float(at<int32_t>(it, tr1::ITEM_POS_Y)) : 0.f, it ? float(at<int32_t>(it, tr1::ITEM_POS_Z)) : 0.f};
        country::life_before(view, it ? her : nullptr, list);
    }
    market::draw(view, list);
    auto& folk = life_draw(list, share);
    nods_draw(list, share);
    trmod::loose::draw(view, list, share);
    story_draw(list);
    moves_draw(list, {view.seconds, view.hour, view.rain, view.rows[3] - kX0, view.rows[11] - kZ0, view.wind, view.lamps});
    twos_draw(list, share);
    cars_draw(list, (std::min)(1.f, (std::max)(0.f, float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f)));
    highstreet::Visitor visitor;
    if (uint8_t* it = tr1::lara_item()) {
        visitor.feet = {float(at<int32_t>(it, tr1::ITEM_POS_X)) - kX0, kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y)), float(at<int32_t>(it, tr1::ITEM_POS_Z)) - kZ0};
        visitor.brisk = airborne(it) || std::abs(at<int16_t>(it, tr1::ITEM_SPEED)) > 35;
    }
    highstreet::draw(view, visitor, yearshow::warmth(), yearshow::ears, folk, list);
    highstreet::join(folk);
    rides::passengers(folk);
    moments::play(view,view.rows[3]-kX0,view.rows[11]-kZ0,visitor.feet,list,folk);
    quay::draw(view,view.rows[3]-kX0,view.rows[11]-kZ0,list,folk);
    dive::draw(list,view.rows[3]-kX0,view.rows[11]-kZ0,view.seconds); // JOY dive
    lock::draw(list,view.rows[3]-kX0,view.rows[11]-kZ0,view.seconds); // VENICE lock
    if (people_ready()) people(folk.data(), unsigned(folk.size()), share);
    if (!highstreet::items().empty()) yearshow::more(highstreet::items(), {}, {});
    yearshow::halos(list);
    move(list.data(), unsigned(list.size()));
}
void shut() { hill_rooms(false); hurt_clear(); citysound::close(); life_shut(); moves_shut(); trmod::loose::shut(); nods_shut(); playground::shut(); cityphys::close(); }
} }
