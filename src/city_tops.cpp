#include "city_tops.h"
#include "stride.h" // JOY stride

#include <algorithm>
#include <cmath>

#include "city_life.h"
#include "city_moves.h"
#include "city_physics.h"
#include "city_sound.h"
#include "feelsound.h" // JOY sound
#include "common.h"
#include "game_tr1.h"
#include "home_decks.h"
#include "vehicle_rt.h"

namespace trmod { namespace city {
namespace {
constexpr float kX0 = kX * 1024.f, kZ0 = kZ * 1024.f, kY0 = 2560.f, kHer = 62.f;       // she and what she carries, kilos
template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }
bool airborne(uint8_t* it) { return (at<uint16_t>(it, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) != 0; }

CarPose round_[32];                                 // near her, as they were when her turn began
int round_n = 0;
CarPose perch;                                      // under her feet
Footing foot;
float falling = 0;                                  // her fall in the tick before, units
bool swims = false;
bool in_town = false;

void homes(float x, float y, float z) {
    veh_rt::Standing s[16];
    const int n = veh_rt::standing(s, 16);
    static std::wstring file;
    if (n && file.empty()) file = std::wstring(module_dir()) + L"\\DATA\\GYM.PHD";
    for (int i = 0; i < n && round_n < 32; ++i) {
        if (std::fabs(s[i].x - kX0 - x) > 1800.f || std::fabs(s[i].z - kZ0 - z) > 1800.f || std::fabs(kY0 - s[i].y - y) > 2600.f) continue;
        Moving own = {};
        const bool city_ = s[i].city >= 0 && thing(unsigned(s[i].city), own);
        const Deck* const d = city_ ? nullptr : home_deck(file.c_str(), s[i].object);
        if (!d && !city_) continue;
        CarPose& c = round_[round_n++];
        car_pose(s[i].x - kX0, kY0 - s[i].y, s[i].z - kZ0, s[i].yaw, s[i].pitch, c);
        c.home = s[i].item; c.deck = d;
        if (city_) c.number = int(own.mesh);                          // (its skin is the city's: city_cars.cpp)
    }
}
bool on_top(const CarTop& top, float feet, float climb) { return (top.on ? (std::min)(top.top, top.rim) : top.rim) <= feet + climb; }
}

namespace tops {
const CarPose* nearby(int& count) { count = round_n; return round_; } // JOY over
void nobody() { round_n = 0; perch = {}; foot.on = Footing::Nothing; falling = 0; in_town = false; }
bool on_something() { return perch.any(); }

void look(uint8_t* it, bool town) {
    in_town = town;
    const float x = float(at<int32_t>(it, tr1::ITEM_POS_X)) - kX0, y = kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y)), z = float(at<int32_t>(it, tr1::ITEM_POS_Z)) - kZ0;
    round_n = 0;
    if (town) {
        round_n = cars_round(x, y, z, 3000.f, round_, 14);
        round_n += life_round(x, y, z, 3000.f, round_ + round_n, 22 - round_n);
        round_n += moves_round(x, y, z, 1500.f, round_ + round_n, 28 - round_n);
    }
    homes(x, y, z);
    falling = airborne(it) ? float(at<int16_t>(it, tr1::ITEM_FALL_SPEED)) : 0.f;
    swims = at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) == 2;
}
void passes(float x, float y, float z, float climb, int* things, int& nt, int* slots, int& ns) {
    nt = ns = 0;
    for (int i = 0; i < round_n; ++i) {
        const CarPose& c = round_[i];
        if (c.thing < 0 && c.slot < 0) continue;
        const auto top = car_top(c, x, z);
        if ((top.rim <= 0 && !top.on) || !on_top(top, y, climb)) continue;
        if (c.thing >= 0 && nt < 8) things[nt++] = c.thing;
        if (c.slot >= 0 && ns < 8) slots[ns++] = c.slot;
    }
}
bool over(int item) {
    uint8_t* const it = tr1::lara_item();
    if (!it) return false;
    const float x = float(at<int32_t>(it, tr1::ITEM_POS_X)) - kX0, y = kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y)), z = float(at<int32_t>(it, tr1::ITEM_POS_Z)) - kZ0;
    for (int i = 0; i < round_n; ++i) if (round_[i].home == item) {
        const auto top = car_top(round_[i], x, z);
        return (top.on || top.rim > 0) && on_top(top, y, airborne(it) ? kLeap : kStep);
    }
    return false;
}
float rim(int thing, float x, float z, float otherwise) {
    for (int i = 0; i < round_n; ++i) if (round_[i].thing == thing) return car_top(round_[i], x, z).rim;
    return otherwise;
}
bool floor(float x, float z, float feet, bool air, float& best, int* things, int& n) {
    // On a car a windscreen is a step, not a wall; from the street the same height is out of reach. Out of the water she pulls herself
    // up as at a quay.
    const float climb = air ? kLeap : swims ? 520.f : perch.any() ? 250.f : kStep;
    if (in_town && !swims) cityphys::treads(x,feet,z,air ? kLeap : stride::link().single ? 195.3f : kStep,best); // JOY stride
    bool any = false;
    for (int i = 0; i < round_n; ++i) {
        const CarPose& c = round_[i];
        if (c.thing >= 0) things[n++] = c.thing;
        if (swims && c.rail < 0) continue;
        const auto top = car_top(c, x, z);
        if (top.on && top.top <= feet + climb && top.top > best) { best = top.top; any = true; }
    }
    return any;
}
bool lean(int lx, int lz, int8_t& tx, int8_t& tz) {
    if (!perch.any()) return false;
    float gx, gz;
    if (!car_top(perch, lx - kX0, lz - kZ0).on || !car_rise(perch, lx - kX0, lz - kZ0, gx, gz)) return false;
    const auto quarter = [](float g) { return int8_t((std::max)(-12.f, (std::min)(12.f, std::round(g * 4)))); };
    tx = quarter(gx); tz = quarter(gz);
    return true;
}
void follow() { for (int i = 0; i < round_n; ++i) if (round_[i].slot >= 0) life_pose(round_[i].slot, round_[i]); }

bool carry(float& x, float& y, float& z, float& turned) {
    turned = 0;
    CarPose now;
    if (perch.slot >= 0 ? !life_pose(perch.slot, now) : perch.rail < 0 || !moves_pose(perch.rail, now)) return false;
    if (now.number != perch.number) return false;
    const float yaw0 = 2 * std::atan2(perch.q[1], perch.q[3]), yaw1 = 2 * std::atan2(now.q[1], now.q[3]);
    const float a = std::remainder(yaw1 - yaw0, 6.2831853f), cs = std::cos(a), sn = std::sin(a), dx = x - kX0 - perch.p[0], dz = z - kZ0 - perch.p[2];
    const float nx = now.p[0] + dx * cs + dz * sn, nz = now.p[2] - dx * sn + dz * cs;
    if (std::hypot(nx + kX0 - x, nz + kZ0 - z) >= 700.f) return false;
    x = nx + kX0; z = nz + kZ0;
    const auto top = car_top(now, nx, nz);
    if (top.on) y = kY0 - top.top;
    turned = a;
    perch = now;
    return true;
}

void after(uint8_t* it) {
    const CarPose before = perch;
    const float x = float(at<int32_t>(it, tr1::ITEM_POS_X)) - kX0, y = kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y)), z = float(at<int32_t>(it, tr1::ITEM_POS_Z)) - kZ0;
    perch = {};
    if (!airborne(it) && !swims) for (int i = 0; i < round_n; ++i) {
        const auto top = car_top(round_[i], x, z);
        if (top.on && std::fabs(top.top - y) < 60.f) perch = round_[i];
    }
    if (!perch.any()) { foot.on = Footing::Nothing; cars_springs(); return; }
    const bool fresh = !before.any() || !before.same(perch) || falling > 0;
    foot.x = x + kX0; foot.y = kY0 - y; foot.z = z + kZ0;
    foot.seconds += 1 / 30.f;
    car_weigh(perch, x, z, kHer);
    if (fresh) {
        const float speed = falling * 30.f / 434.f;
        if (!before.any() || !before.same(perch)) foot.seconds = 0;
        foot.on = perch.thing >= 0 ? Footing::Parked : perch.slot >= 0 ? Footing::InTraffic : perch.home >= 0 ? Footing::Home : Footing::Rail;
        foot.thing = perch.thing; foot.slot = perch.slot; foot.row = perch.rail; foot.item = perch.home;
        foot.speed = speed; foot.dented = false;
        ++foot.landings;
        const float p[3] = {x, y, z};
        if (!in_town || !feelsound::land(foot.on==Footing::Rail?int(cityphys::WOOD):int(feelsound::Car),speed*speed/25)) // JOY sound
            citysound::hit(p, foot.on == Footing::Rail ? cityphys::WOOD : cityphys::STEEL, 500.f + 320.f * speed, 60.f, false,
                       (1 << 21) + (perch.thing >= 0 ? perch.thing : 100000 + (std::max)(perch.slot, perch.rail)));
        car_drop(perch, x, z, kHer, speed);
        // From a first floor a roof keeps the mark of her boots. A jump on the spot does nothing to it.
        if (perch.thing >= 0 && speed > 5.f) {
            const float down[3] = {0, -1, 0};
            car_struck(perch.thing, p, down, 1.6f + (std::min)(3.2f, (speed - 5.f) * .55f));
            foot.dented = true;
        }
        char kind[24] = "car";
        if (perch.home < 0) car_kind(perch.number, kind, sizeof kind);
        static const char* const where[] = {"", "parked", "in the traffic", "of Home", "afloat or on rails"};
        log("city: Lara on a %s %s, %.0f up, down at %.1f m/s", kind, where[foot.on], y - perch.p[1], speed);
    }
    cars_springs();
}
}
Footing footing() { return foot; }
} }
