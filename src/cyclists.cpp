// Kingsmere on two wheels. The front wheel follows a lane on its left,
// returns towards its line at junctions, asks the same lights as cars,
// rings the bell and gives people room (or gets off and pushes in a crowd).
#include "cyclists.h"
#include "cyclists_guard.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { namespace cyclists {
namespace {
using namespace traffic;
constexpr float M = kMetre, X = city::kX * kBlock, Z = city::kZ * kBlock;
constexpr int Count = 24;
enum Job { Local, Worker, Mail, Meals, Retired, Biker };
struct Pose {
    float x = 0, y = 0, z = 0, yaw = 0, pitch = 0, lean = 0, steer = 0;
    float wheel = 0, crank = 0, foot = 0, arm = 0, glance = 0;
};
struct RiderState {
    Pose was, now;
    int lane = -1, next = -1, kind = -1, profile = 0;
    uint32_t seed = 0, tint = 0, hint = 0, id = 0;
    uint16_t look = 0, wears = 0;
    Job job = Local;
    float at = 0, speed = 0, cruise = 0, scale = 1, age = 0, wait = 0, stop = 0, round = 0;
    float swerve = 0, want_swerve = 0, bell_cd = 0, bell_on = 0, push_hold = 0;
    float walked = 0, was_walked = 0;
    bool braking = false, pushing = false, was_pushing = false;
    int direction = 0;
};
struct Ped {
    float x, y, z, vx, vz, r;
    bool lara;
};
struct Fleet {
    RiderState riders[Count];
    city::TwoKind kinds[16];
    int types = 0, ticks = 0;
    uint32_t next_id = 1;
    float x = -1e6f, z = -1e6f;
    Dice dice{1997};
    std::vector<uint16_t> roads;
    std::vector<Ped> peds;
    std::vector<Machine> machines;
    std::vector<Event> events;
} town;

float sq(float v) { return v * v; }
float distance(const Pose& p, float x, float z) { return sq(p.x - x) + sq(p.z - z); }
bool hidden(const Scene& s, const Pose& p) {
    float dx = p.x - s.ex, dz = p.z - s.ez;
    return dx * s.lx + dz * s.lz < -.15f * sqrtf(dx * dx + dz * dz) || distance(p, s.ex, s.ez) > sq(84 * kBlock);
}
int model(const char* name) {
    for (int j = 0; j < town.types; ++j) if (!std::strcmp(town.kinds[j].name, name)) return j;
    return -1;
}
bool on_left(const Lane& l) { return l.left < 0 && !(l.flags & (Country | Yard | Leaves)); }

void box_of(int profile, float& front, float& rear, float& half) {
    if (profile == 1) { front = rear = 1.05f * M; half = .38f * M; }
    else if (profile == 2) { front = rear = .925f * M; half = .34f * M; }
    else { front = rear = .875f * M; half = .275f * M; }
}

void pusher_pos(const Pose& p, float& px, float& pz) {
    const float sn = sinf(p.yaw), cs = cosf(p.yaw);
    px = p.x - cs * .42f * M - sn * .10f * M;
    pz = p.z + sn * .42f * M - cs * .10f * M;
}

bool safe_ground(const Net& n, float from_y, float x, float z,
                 const walkers::Scene::Box* stalls, int nstalls, float half) {
    const int s = n.lies(x, z);
    if (s < 0 || (s & 16) || (s & 7) == 6) return false;
    const float y = n.height(x, z) - ((s & 8) ? kKerb : 0.f);
    if (fabsf(y - from_y) > .48f * M) return false;
    for (int i = 0; i < nstalls; ++i) {
        const auto& b = stalls[i];
        const float rx = x - b.x, rz = z - b.z;
        if (rx * rx + rz * rz > sq(b.hw + b.hd + half + .20f * M)) continue; // JOY wheels
        const float f = rx * b.fx + rz * b.fz, side = rx * b.fz - rz * b.fx;
        if (fabsf(f) < b.hd + half + .20f * M && fabsf(side) < b.hw + half + .20f * M) return false;
    }
    return true;
}

void route(RiderState& r, const Net& n, int avoid = -1) {
    const Lane& l = n.lanes[r.lane];
    r.next = -1;
    r.direction = 0;
    if (!l.nnext) return;
    const int pick = town.dice.below(l.nnext);
    int fallback = -1;
    for (int j = 0; j < l.nnext; ++j) {
        const int i = n.links[l.next + (pick + j) % l.nnext];
        const Lane& a = n.lanes[i];
        if (a.flags & (Country | Yard)) continue;
        if (i == avoid) { if (fallback < 0) fallback = i; continue; }
        r.next = i;
        if (on_left(a)) break;
    }
    if (r.next < 0) r.next = fallback;
    if (r.next < 0 || l.kind != Road) return;
    const auto& q = n.lanes[r.next];
    const float angle = turn_to(n.points[l.first + l.count - 1].yaw, n.points[q.first + q.count - 1].yaw);
    if (fabsf(angle) > .32f) r.direction = angle > 0 ? 1 : -1;
}

float base_offset(const RiderState& r, const Net& n) {
    const auto& l = n.lanes[r.lane];
    if (l.kind == Road && on_left(l)) {
        const float room = l.kerb - (l.flags & HasParking ? 2.85f : .89f) * M;
        const float side = clampf(room, 0, 1.05f * M) * (r.profile == 1 || r.profile == 2 ? .24f : 1.f);
        const float w = clampf((std::min)(r.at, l.length - r.at) / (9 * M), 0, 1);
        return w * w * (3 - 2 * w) * side;
    }
    return 0.f;
}

Spot line(const RiderState& r, const Net& n, float swerve_val) {
    auto hint = r.hint;
    Spot p = n.at(r.lane, r.at, hint);
    const float off = base_offset(r, n) + swerve_val;
    p.x -= cosf(p.yaw) * off;
    p.z += sinf(p.yaw) * off;
    return p;
}

void road(Pose& p, const RiderState& r, const Net& n) {
    const float half = town.kinds[r.kind].axle * r.scale, x = sinf(p.yaw) * half, z = cosf(p.yaw) * half;
    const auto y = [&](float a, float b) { return n.height(a, b) - ((n.lies(a, b) & 8) ? kKerb : 0.f); };
    // JOY wheels. The contact points move inwards when the machine pitches.
    const float span = cosf(p.pitch);
    const float f = y(p.x + span*x, p.z + span*z), b = y(p.x - span*x, p.z - span*z);
    p.y = (f + b) * .5f;
    p.pitch = atan2f(f - b, 2 * half);
}

bool obb_hit(float ax, float az, float ayaw, float af, float ar, float ah,
             float bx, float bz, float byaw, float bf, float br, float bh, float margin) {
    const float dx = ax - bx, dz = az - bz;
    const float max_r = af + ar + bf + br + ah + bh + margin + 20.f;
    if (fabsf(dx) > max_r || fabsf(dz) > max_r) return false;
    const float sn = sinf(byaw), cs = cosf(byaw);
    const float a = fabsf(sinf(ayaw - byaw)), h = fabsf(cosf(ayaw - byaw));
    const float amid = (af - ar) * .5f, alen = (af + ar) * .5f;
    const float cx = dx + sinf(ayaw) * amid, cz = dz + cosf(ayaw) * amid;
    const float along = cx * sn + cz * cs;
    const float side = fabsf(cx * cs - cz * sn);
    if (side >= bh + (ah * h + alen * a) + margin) return false;
    const float lim = (along > 0 ? bf : br) + (alen * h + ah * a) + margin;
    if (fabsf(along) >= lim) return false;
    // Also test along A's axes
    const float asn = sinf(ayaw), acs = cosf(ayaw);
    const float bmid = (bf - br) * .5f, blen = (bf + br) * .5f;
    const float dx2 = bx + sn * bmid - ax, dz2 = bz + cs * bmid - az;
    const float along2 = dx2 * asn + dz2 * acs;
    const float side2 = fabsf(dx2 * acs - dz2 * asn);
    if (side2 >= ah + (bh * h + blen * a) + margin) return false;
    const float lim2 = (along2 > 0 ? af : ar) + (blen * h + bh * a) + margin;
    return fabsf(along2) < lim2;
}

bool clear_of_cars(const Pose& p, int profile, const Traffic& cars, float margin) {
    float rf, rr, rh;
    box_of(profile, rf, rr, rh);
    for (int j = 0; j < cars.size(); ++j) {
        const auto& c = cars[j];
        if (c.doing == Nothing || distance(p, c.now.x, c.now.z) > sq(15 * M)) continue;
        const auto& b = shape(c.kind);
        if (obb_hit(p.x, p.z, p.yaw, rf, rr, rh,
                    c.now.x, c.now.z, c.now.yaw, b.base * .5f + b.front, b.base * .5f + b.rear, b.half, margin))
            return false;
    }
    return true;
}

bool clear_of_parked(const Pose& p, int profile, const walkers::Scene::Parked* parked, int nparked, float margin) {
    if (!parked || nparked <= 0) return true;
    float rf, rr, rh;
    box_of(profile, rf, rr, rh);
    for (int j = 0; j < nparked; ++j) {
        const auto& c = parked[j];
        if (fabsf(p.y - c.y) > 700.f || distance(p, c.x, c.z) > sq(12 * M)) continue;
        if (obb_hit(p.x, p.z, p.yaw, rf, rr, rh,
                    c.x, c.z, c.yaw, c.front, c.rear, c.half, margin))
            return false;
    }
    return true;
}

bool clear_of_riders(const RiderState& r, const Pose& p, bool pushing, float margin) {
    float rf, rr, rh;
    box_of(r.profile, rf, rr, rh);
    float px = 0, pz = 0;
    if (pushing) pusher_pos(p, px, pz);
    for (const auto& b : town.riders) {
        if (&b == &r || b.lane < 0 || distance(p, b.now.x, b.now.z) > sq(6 * M)) continue;
        float bf, br, bh;
        box_of(b.profile, bf, br, bh);
        if (obb_hit(p.x, p.z, p.yaw, rf, rr, rh,
                    b.now.x, b.now.z, b.now.yaw, bf, br, bh, margin))
            return false;
        if (pushing) {
            const float sn = sinf(b.now.yaw), cs = cosf(b.now.yaw);
            const float dx = px - b.now.x, dz = pz - b.now.z;
            const float along = dx * sn + dz * cs, side = fabsf(dx * cs - dz * sn);
            if (side < bh + .24f * M + margin && along > -br - .24f * M - margin && along < bf + .24f * M + margin)
                return false;
        }
        if (b.pushing) {
            float bpx, bpz;
            pusher_pos(b.now, bpx, bpz);
            const float sn = sinf(p.yaw), cs = cosf(p.yaw);
            const float dx = bpx - p.x, dz = bpz - p.z;
            const float along = dx * sn + dz * cs, side = fabsf(dx * cs - dz * sn);
            if (side < rh + .24f * M + margin && along > -rr - .24f * M - margin && along < rf + .24f * M + margin)
                return false;
            if (pushing && hypotf(px - bpx, pz - bpz) < .52f * M)
                return false;
        }
    }
    return true;
}

// Minimum signed clearance from bike (and pusher if pushing) to any pedestrian in peds.
float ped_clearance(const Pose& p, int profile, bool pushing, const std::vector<Ped>& peds) {
    float rf, rr, rh;
    box_of(profile, rf, rr, rh);
    const float sn = sinf(p.yaw), cs = cosf(p.yaw);
    float px = 0, pz = 0;
    if (pushing) pusher_pos(p, px, pz);
    float least = 1e9f;
    for (const auto& q : peds) {
        if (fabsf(p.y - q.y) > 700.f) continue;
        const float dx = q.x - p.x, dz = q.z - p.z;
        if (fabsf(dx) > 4.5f * M || fabsf(dz) > 4.5f * M) continue;
        const float along = dx * sn + dz * cs;
        const float side = fabsf(dx * cs - dz * sn);
        const float e_long = along > 0 ? along - rf : -along - rr;
        const float e_side = side - rh;
        float gap = 0.f;
        if (e_long > 0.f && e_side > 0.f) gap = hypotf(e_long, e_side) - q.r;
        else gap = (std::max)(e_long, e_side) - q.r;
        if (gap < least) least = gap;
        if (pushing) {
            const float pg = hypotf(q.x - px, q.z - pz) - (.22f * M + q.r);
            if (pg < least) least = pg;
        }
    }
    return least;
}

bool clear_of_things(const Pose& p, int profile, const std::vector<Obstacle>& things, float extra) {
    float rf, rr, rh;
    box_of(profile, rf, rr, rh);
    for (const auto& o : things) {
        if (o.person == Rider) break;
        if (o.person == 1) continue;                        // handled with peds
        if (distance(p, o.x, o.z) > sq(12 * M)) continue;
        if (obb_hit(p.x, p.z, p.yaw, rf, rr, rh,
                    o.x, o.z, o.yaw, o.front, o.rear, o.half, extra))
            return false;
    }
    return true;
}

void gather_peds(const RiderState* self, const Pose& p, const walkers::Walkers* folk, const std::vector<Obstacle>& things, float reach) {
    town.peds.clear();
    if (folk) {
        int slots[64];
        const int n = folk->near_walkers(p.x, p.z, reach, slots, 64);
        for (int i = 0; i < n; ++i) {
            const auto& w = (*folk)[slots[i]];
            if (w.doing == walkers::Away || w.hid) continue;
            if (fabsf(w.now.y - p.y) > 700.f) continue;
            const float vx = clampf((w.now.x - w.was.x) * 30.f, -5.f * M, 5.f * M);
            const float vz = clampf((w.now.z - w.was.z) * 30.f, -5.f * M, 5.f * M);
            town.peds.push_back({w.now.x, w.now.y, w.now.z, vx, vz, .20f * M, false});
            const bool pram = w.as == city::ActPram || w.act == city::ActPram;
            const bool trolley = w.as == city::ActTrolley || w.act == city::ActTrolley;
            if (pram || trolley) {
                const float off = (pram ? .62f : .75f) * M;
                const float wx = w.now.x + sinf(w.now.yaw) * off;
                const float wz = w.now.z + cosf(w.now.yaw) * off;
                town.peds.push_back({wx, w.now.y, wz, vx, vz, .46f * M, false});
            }
        }
    }
    for (const auto& o : things) {
        if (o.person == Rider) break;
        if (o.person != 1) continue;
        if (distance(p, o.x, o.z) > sq(reach)) continue;
        town.peds.push_back({o.x, p.y, o.z, o.vx, o.vz, (std::max)(o.half, .22f * M), true});
    }
    for (const auto& b : town.riders) {
        if (&b == self || b.lane < 0 || !b.pushing) continue;
        float px, pz;
        pusher_pos(b.now, px, pz);
        if (sq(px - p.x) + sq(pz - p.z) > sq(reach) || fabsf(b.now.y - p.y) > 700.f) continue;
        const float vx = clampf((b.now.x - b.was.x) * 30.f, -3.f * M, 3.f * M);
        const float vz = clampf((b.now.z - b.was.z) * 30.f, -3.f * M, 3.f * M);
        town.peds.push_back({px, b.now.y, pz, vx, vz, .24f * M, false});
    }
}

bool room_spawn(const RiderState& r, const Pose& p, const Traffic& cars, const std::vector<Obstacle>& things,
                const walkers::Scene::Parked* parked, int nparked,
                const walkers::Scene::Box* stalls, int nstalls, const Net& n, float extra) {
    float rf, rr, rh;
    box_of(r.profile, rf, rr, rh);
    if (!safe_ground(n, p.y, p.x, p.z, stalls, nstalls, rh)) return false;
    if (!clear_of_cars(p, r.profile, cars, extra)) return false;
    if (!clear_of_parked(p, r.profile, parked, nparked, .35f * M)) return false;
    if (!clear_of_things(p, r.profile, things, extra)) return false;
    if (!clear_of_riders(r, p, false, extra + .6f * M)) return false;
    if (ped_clearance(p, r.profile, false, town.peds) < extra + .4f * M) return false;
    return true;
}

bool join(RiderState& r, Job job, const Net& n, const Scene& s, const Traffic& cars,
          const std::vector<Obstacle>& things, const walkers::Walkers* folk,
          const walkers::Scene::Parked* parked, int nparked,
          const walkers::Scene::Box* stalls, int nstalls) {
    auto& dice = town.dice;
    if (town.roads.empty()) return false;
    r = {};
    r.lane = town.roads[dice.below(int(town.roads.size()))];
    const auto& l = n.lanes[r.lane];
    r.at = dice.between(6 * M, l.length - 7 * M);
    auto p = line(r, n, 0.f);
    r.now.x = p.x; r.now.z = p.z; r.now.yaw = p.yaw;
    r.now.y = n.height(p.x, p.z) - ((n.lies(p.x, p.z) & 8) ? kKerb : 0.f);
    const float d = distance(r.now, s.ex, s.ez);
    if (d < sq(7 * M) || d > sq(69 * kBlock) || (town.ticks > 45 && !hidden(s, r.now) && d < sq(57 * kBlock)) ||
        !(n.lies(p.x, p.z) & 8)) { r.lane = -1; return false; }
    gather_peds(&r, r.now, folk, things, 10.f * M);
    if (!room_spawn(r, r.now, cars, things, parked, nparked, stalls, nstalls, n, 2.2f * M)) { r.lane = -1; return false; }
    r.job = job;
    r.seed = dice.next();
    r.id = town.next_id++;
    bool male = (r.seed & 1) != 0;
    const char* who = job == Mail ? "postman" : job == Retired ? (male ? "oldman" : "oldwoman") :
                      job == Worker ? (male ? "officeman" : "officewoman") : job == Meals ? "youngman" : job == Biker ? "docker" :
                      male ? "man" : "woman";
    r.look = uint16_t(city::people_look(who, r.seed));
    r.wears = city::people_wears(r.look, r.seed);
    const char* style = job == Mail ? "post" : job == Meals ? "moped" : job == Biker ? "motorcycle" :
                        job == Retired ? "shopper" : dice.below(4) == 0 ? "trail" : dice.below(3) == 0 ? "shopper" : "bicycle";
    r.kind = model(style);
    if (r.kind < 0) r.kind = model("bicycle");
    if (r.kind < 0) { r.lane = -1; return false; }
    const auto& k = town.kinds[r.kind];
    r.profile = k.pedals ? (!std::strcmp(k.name, "trail") ? 3 : 0) : k.mass > 150 ? 1 : 2;
    r.scale = k.pedals ? clampf(city::people_height(r.look) / 1.84f, .84f, 1.02f) : 1.f;
    const uint32_t paint[] = {0xfa301b87, 0xfd574327, 0xf82e5232, 0xf4222427, 0xfc916023, 0xfc136dbc, 0xfdabbbb9, 0xf9272174};
    r.tint = job == Mail ? 0xff1a1db2 : paint[dice.below(8)];
    r.cruise = M * (job == Biker ? 9.5f : job == Meals ? 7.5f : job == Retired ? 3.1f : dice.between(3.6f, 5.9f));
    r.round = dice.between(23, 58) * M;
    r.speed = r.cruise * .75f;
    r.now.crank = dice.between(0, 6.28f);
    p = line(r, n, 0.f);
    r.now.x = p.x; r.now.z = p.z;
    if (!room_spawn(r, r.now, cars, things, parked, nparked, stalls, nstalls, n, 1.6f * M)) { r.lane = -1; return false; }
    road(r.now, r, n);
    r.was = r.now;
    route(r, n);
    return true;
}

void move(RiderState& r, Net& n, const Traffic& cars, const std::vector<Obstacle>& things,
          const walkers::Walkers* folk, const walkers::Scene::Parked* parked, int nparked,
          const walkers::Scene::Box* stalls, int nstalls) {
    const auto& l = n.lanes[r.lane];
    const auto& k = town.kinds[r.kind];
    float rf, rr, rh;
    box_of(r.profile, rf, rr, rh);
    r.was = r.now;
    r.was_walked = r.walked;
    r.was_pushing = r.pushing;
    r.age += kStep;
    r.bell_cd = (std::max)(0.f, r.bell_cd - kStep);
    r.bell_on = (std::max)(0.f, r.bell_on - kStep);
    r.push_hold = (std::max)(0.f, r.push_hold - kStep);

    const float left = l.length - r.at;
    float limit = r.cruise;
    float free = 1e6f;
    const auto stop = [&](float d) { free = (std::min)(free, (std::max)(0.f, d)); };

    // 1. Junctions, signals, give-way
    if (r.next < 0) stop(left - 1.4f * M);
    else if (left < 27 * M) {
        const auto& q = n.lanes[r.next];
        if (q.control == Signal && q.joint >= 0 && q.stage < 8) {
            n.lamps[q.joint].calls |= uint8_t(1u << q.stage);
            if (n.aspect(q.joint, q.stage) != Green && left > 1.12f * M) stop(left - 1.25f * M);
        }
        if (q.control == Give && left < 6 * M && left > 1.15f * M) {
            for (int j = 0; j < q.nconf; ++j) {
                const auto& cf = n.conflicts[q.conf + j];
                if (!cf.yields) continue;
                for (int i = 0; i < cars.size(); ++i)
                    if (cars[i].doing == Driving && cars[i].lane == cf.other) stop(left - 1.22f * M);
            }
        }
    }

    // 2. Mail / Meals stops
    if (r.job == Mail || r.job == Meals) {
        if (r.stop > 0) { r.stop -= kStep; stop(0); }
        else if (l.kind == Road && left > 10 * M && r.at > 8 * M && r.round < 9 * M) {
            stop(r.round);
            if (r.round < 8) { r.stop = 3 + float(r.seed % 4); r.round = (r.job == Mail ? 54.f : 130.f) * M; }
        }
    }

    const float sn = sinf(r.now.yaw), cs = cosf(r.now.yaw);

    // 3. Cars, static parked cars, vehicle obstacles, and other riders ahead
    for (int i = 0; i < cars.size(); ++i) {
        const auto& c = cars[i];
        if (c.doing == Nothing || distance(r.now, c.now.x, c.now.z) > sq(26 * M)) continue;
        const float dx = c.now.x - r.now.x, dz = c.now.z - r.now.z, d = sn * dx + cs * dz;
        if (d < 0) continue;
        const auto& b = shape(c.kind);
        const float a = fabsf(sinf(c.now.yaw - r.now.yaw)), h = cosf(c.now.yaw - r.now.yaw);
        const float len = b.base * .5f + (h > 0 ? b.rear : b.front);
        if (fabsf(cs * dx - sn * dz) < (rh + .20f * M + b.half * fabsf(h) + a * len))
            stop(d - fabsf(h) * len - b.half * a - rf - .85f * M);
    }
    const float base_off = base_offset(r, n);
    // Lateral swerve range relative to base_off (positive = left, negative = right)
    const float max_left_off = l.kind == Road ? (std::max)(base_off, l.kerb - rh - .32f * M) : .6f * M;
    const float road_right = l.kind == Road
        ? (l.facing >= 0 ? (std::min)(l.over - rh - .30f * M, n.middle[r.lane] - rh - .25f * M) : l.over - rh - .30f * M)
        : .6f * M;
    const float max_right_off = -(std::max)(0.f, road_right);
    const float swerve_lo = (std::min)(0.f, max_right_off - base_off);
    const float swerve_hi = (std::max)(0.f, max_left_off - base_off);
    float park_swerve = 0.f;
    for (int i = 0; i < nparked; ++i) {
        const auto& c = parked[i];
        if (fabsf(r.now.y - c.y) > 700.f || distance(r.now, c.x, c.z) > sq(18 * M)) continue;
        const float dx = c.x - r.now.x, dz = c.z - r.now.z, d = sn * dx + cs * dz;
        if (d < -rr) continue;
        const float a = fabsf(sinf(c.yaw - r.now.yaw)), h = cosf(c.yaw - r.now.yaw);
        const float len = h > 0 ? c.rear : c.front;
        const float lat_c = -dx * cs + dz * sn;            // positive = parked car is on our left
        const float need_w = rh + .20f * M + c.half * fabsf(h) + a * len;
        if (fabsf(lat_c) < need_w) {
            if (lat_c >= 0.f && d > 0.f && d < 14.f * M) {
                const float want_r = clampf(r.swerve + lat_c - need_w - .25f * M, swerve_lo, swerve_hi);
                if (want_r < park_swerve) park_swerve = want_r;
            }
            if (d > 0.f && fabsf(lat_c) < rh + .14f * M + c.half * fabsf(h) + a * len)
                stop(d - fabsf(h) * len - c.half * a - rf - .65f * M);
        }
    }
    for (const auto& o : things) {
        if (o.person == Rider) break;
        if (o.person == 1 || distance(r.now, o.x, o.z) > sq(20 * M)) continue;
        const float dx = o.x - r.now.x, dz = o.z - r.now.z, d = sn * dx + cs * dz;
        if (d < 0) continue;
        const float a = fabsf(sinf(o.yaw - r.now.yaw)), h = fabsf(cosf(o.yaw - r.now.yaw));
        const float len = (o.front + o.rear) * .5f;
        // JOY wheels. Warn the person working the deck and ease round its
        // nearer end. The same ground, people and traffic guards still apply.
        if ((o.id >> 24) == 0xea && l.kind == Road && d < 12*M) {
            const float side = -dx*cs + dz*sn, room = rh + o.half*h + a*len + .40f*M;
            if (fabsf(side) < room && d > rf) {
                const float right = r.swerve + side - room, left_ = r.swerve + side + room;
                if (right >= swerve_lo && (left_ > swerve_hi || side >= 0)) park_swerve = right;
                else if (left_ <= swerve_hi) park_swerve = left_;
                limit = (std::min)(limit, 2.6f*M);
                if (k.pedals && !r.pushing && r.speed > M && d < 7*M && r.bell_cd <= 0) {
                    town.events.push_back({r.now.x, r.now.y+400, r.now.z, true});
                    r.bell_cd = 4.5f; r.bell_on = 1.4f;
                }
            }
        }
        if (fabsf(cs * dx - sn * dz) < (rh + .26f * M + o.half * h + a * len))
            stop(d - h * len - o.half * a - rf - .85f * M);
    }
    for (const auto& b : town.riders) {
        if (&b == &r || b.lane < 0 || distance(r.now, b.now.x, b.now.z) > sq(14 * M)) continue;
        const float dx = b.now.x - r.now.x, dz = b.now.z - r.now.z, d = sn * dx + cs * dz;
        float bf, br, bh;
        box_of(b.profile, bf, br, bh);
        const float extra_p = (r.pushing || b.pushing) ? .50f * M : 0.f;
        if (d > -rr && fabsf(cs * dx - sn * dz) < rh + bh + .55f * M + extra_p)
            stop(d - rf - br - 1.10f * M);
    }

    // 4. Crossings on current lane AND next lane: yield, keep crossing clear, and report oncoming eta
    const auto check_lane_crossings = [&](int li, float base_d) {
        if (li < 0) return;
        const auto& ln = n.lanes[li];
        for (int j = 0; j < ln.ncross; ++j) {
            const auto ci = n.cover_of[ln.cross + j];
            const auto& cover = n.covers[ci];
            auto& x = n.cross[n.cover_cross[ci]];
            const float d0 = base_d + cover.s0 - rf;
            const float d1 = base_d + cover.s1 - rf;
            if (d0 > -.25f * M && d0 < 28.f * M) {
                if ((x.on || x.waiting) && x.relief <= 0)
                    stop(d0 - .95f * M);
                // Keep crossing clear when a stopped car/signal ahead would trap us across the crosswalk
                if (free > d0 - .4f * M && free < d1 + 1.8f * M && r.wait < 12.f)
                    stop(d0 - .95f * M);
            }
        }
    };
    check_lane_crossings(r.lane, -r.at);
    if (r.next >= 0 && left < 18.f * M) check_lane_crossings(r.next, left);

    // 5. Pedestrians (all walkers + Lara): 6 m lookahead, bell, 0.8 m swerve, walking-pace follow, or dismount & push
    const float look_p = (std::max)(6.5f * M, r.speed * 1.9f + 3.0f * M);
    gather_peds(&r, r.now, folk, things, look_p + 4.f * M);

    int crowd_near = 0, crowd_ahead = 0;
    bool near_market = false;
    for (int i = 0; i < nstalls; ++i) {
        if (stalls[i].stall && distance(r.now, stalls[i].x, stalls[i].z) < sq(18.f * M)) {
            near_market = true;
            break;
        }
    }

    const bool rider_on_road = (n.lies(r.now.x, r.now.z) & 8) != 0;
    bool need_avoid = false;
    bool ped_blocking = false;
    float worst_ped_lon = 1e9f, worst_ped_lat = 0.f, worst_ped_vlon = 0.f, worst_ped_r = .20f * M;
    for (const auto& q : town.peds) {
        const float dx = q.x - r.now.x, dz = q.z - r.now.z;
        const float d2 = dx * dx + dz * dz;
        const float lon = dx * sn + dz * cs;
        const float lat = -dx * cs + dz * sn;               // positive = left of rider
        const float v_lon = q.vx * sn + q.vz * cs;
        const float v_lat = -q.vx * cs + q.vz * sn;
        const bool ped_on_road = (n.lies(q.x, q.z) & 8) != 0;
        const bool ped_entering = !ped_on_road && (n.lies(q.x + q.vx * .5f, q.z + q.vz * .5f) & 8) != 0;
        const bool shared = !rider_on_road || ped_on_road || ped_entering || q.lara;
        const float close_v = (std::max)(r.speed - v_lon, .8f * M);
        const float tc = clampf((std::max)(0.f, lon - rf) / close_v, 0.f, 1.5f);
        const float lon1 = lon + v_lon * tc;
        const float lat1 = lat + v_lat * tc;
        // A pedestrian calmly walking on the pavement beside a carriageway does not halt road cyclists
        if (!shared && fabsf(lat) > rh + q.r + .28f * M && fabsf(lat1) > rh + q.r + .28f * M) continue;
        if (d2 < sq(7.f * M)) ++crowd_near;
        if (lon > 0.f && lon < 6.f * M && fabsf(lat) < 2.2f * M) ++crowd_ahead;
        if (lon < -rr - q.r - .2f * M || lon > look_p) continue;
        const float pass_w = rh + q.r + .80f * M;
        const bool crosses = lat * lat1 <= 0.f && lon1 > -rr && lon1 < look_p;
        if (fabsf(lat) < pass_w || fabsf(lat1) < pass_w || crosses) {
            need_avoid = true;
            // Ring the bell (pedal bicycles only) when approaching a pedestrian ahead
            if (k.pedals && !r.pushing && r.speed > 1.4f * M && lon > 1.0f * M && lon < 7.5f * M &&
                (fabsf(lat) < pass_w + .25f * M || fabsf(lat1) < pass_w + .25f * M)) {
                if (r.bell_cd <= 0.f) {
                    town.events.push_back({r.now.x, r.now.y + 400.f, r.now.z, true});
                    r.bell_cd = 4.5f;
                    r.bell_on = 1.4f;
                }
            }
            if (lon > -rr && lon < worst_ped_lon) {
                worst_ped_lon = lon;
                worst_ped_lat = fabsf(lat1) < fabsf(lat) ? lat1 : lat;
                worst_ped_vlon = v_lon;
                worst_ped_r = q.r;
            }
        }
    }

    // Dismount and push in dense markets, pedestrian passages, or tight crowds (pedal bikes only)
    if (k.pedals) {
        const bool off_road = !rider_on_road;
        const bool narrow = l.kind == Road && (l.kerb + l.over < 3.4f * M) && crowd_ahead >= 2;
        const bool should_push = (near_market && crowd_near >= 4) ||
                                 (off_road && crowd_near >= 2) ||
                                 narrow ||
                                 (crowd_ahead >= 4);
        if (should_push && !r.pushing) {
            r.pushing = true;
            r.push_hold = 3.5f;
        } else if (r.pushing && r.push_hold <= 0.f && !off_road && (!near_market || crowd_near < 3) &&
                   crowd_ahead == 0 && !need_avoid && free > 4.5f * M) {
            r.pushing = false;
        }
    }

    // Evaluate swerve around pedestrians with 0.8 m room if the way is free
    r.want_swerve = park_swerve;
    if (need_avoid) {
        const float need_room = r.pushing ? .42f * M : .80f * M;
        const float sep = rh + worst_ped_r + need_room;
        const float cand_r = clampf(r.swerve + worst_ped_lat - sep, swerve_lo, swerve_hi);
        const float cand_l = clampf(r.swerve + worst_ped_lat + sep, swerve_lo, swerve_hi);
        const float cands[7] = {cand_r, cand_l, 0.f, swerve_lo, swerve_hi, (cand_r + swerve_lo) * .5f, (cand_l + swerve_hi) * .5f};
        float best_sw = 1e9f;
        float best_cost = 1e9f;
        for (int ci = 0; ci < 7; ++ci) {
            const float cand = clampf(cands[ci], swerve_lo, swerve_hi);
            const float dlat = cand - r.swerve;
            bool ok = true;
            // Must clear EVERY pedestrian ahead along the shifted path
            for (const auto& q : town.peds) {
                const float dx = q.x - r.now.x, dz = q.z - r.now.z;
                const float lon = dx * sn + dz * cs;
                if (lon < -rr - q.r || lon > (std::min)(look_p, 7.5f * M)) continue;
                const float lat = -dx * cs + dz * sn;
                const float v_lon = q.vx * sn + q.vz * cs;
                const float v_lat = -q.vx * cs + q.vz * sn;
                const float tc = clampf((std::max)(0.f, lon - rf) / (std::max)(r.speed - v_lon, .8f * M), 0.f, 1.3f);
                const float lat_s0 = lat - dlat;
                const float lat_s1 = lat + v_lat * tc - dlat;
                const float req = rh + q.r + need_room;
                if (fabsf(lat_s0) < req || fabsf(lat_s1) < req) { ok = false; break; }
                if (r.pushing && (fabsf(lat_s0 - .42f * M) < .24f * M + q.r + .25f * M ||
                                  fabsf(lat_s1 - .42f * M) < .24f * M + q.r + .25f * M)) { ok = false; break; }
            }
            if (!ok) continue;
            // Verify shifted corridor ahead is free of walls, water, quay drops, cars, parked cars, other riders
            for (float probe : {0.f, 2.2f * M, 4.4f * M}) {
                Pose test = r.now;
                test.x = r.now.x + sn * probe - cs * dlat;
                test.z = r.now.z + cs * probe + sn * dlat;
                if (!safe_ground(n, r.now.y, test.x, test.z, stalls, nstalls, rh) ||
                    !clear_of_cars(test, r.profile, cars, .45f * M) ||
                    !clear_of_parked(test, r.profile, parked, nparked, .35f * M) ||
                    !clear_of_things(test, r.profile, things, .45f * M) ||
                    !clear_of_riders(r, test, r.pushing, .45f * M)) { ok = false; break; }
                if (r.pushing) {
                    float px, pz;
                    pusher_pos(test, px, pz);
                    if (!safe_ground(n, r.now.y, px, pz, stalls, nstalls, .24f * M)) { ok = false; break; }
                }
            }
            if (!ok) continue;
            // Prefer minimal deviation from current swerve, slight bias to pass on the right (cand <= r.swerve)
            const float cost = fabsf(dlat) + fabsf(cand) * .25f + (dlat > 0.f ? .25f * M : 0.f);
            if (cost < best_cost) { best_cost = cost; best_sw = cand; }
        }

        if (best_sw < 1e8f) {
            r.want_swerve = best_sw;
            if (worst_ped_lon < 4.5f * M) limit = (std::min)(limit, 3.2f * M);
        } else {
            ped_blocking = true;
            // No free 0.8 m swerve: roll behind at walking pace if going the same way, else brake and put a foot down
            if (worst_ped_vlon > .35f * M && worst_ped_lon > rf + worst_ped_r + .85f * M) {
                limit = (std::min)(limit, (std::max)(.55f * M, worst_ped_vlon * .92f));
                stop(worst_ped_lon - rf - worst_ped_r - 1.35f * M);
            } else {
                stop(worst_ped_lon - rf - worst_ped_r - .95f * M);
            }
        }

        // Immediate corridor protection while swerving (don't clip before lateral offset is reached!)
        for (const auto& q : town.peds) {
            const float dx = q.x - r.now.x, dz = q.z - r.now.z;
            const float lon = dx * sn + dz * cs;
            if (lon < -rr * .5f || lon > look_p) continue;
            const float lat = -dx * cs + dz * sn;
            const float v_lon = q.vx * sn + q.vz * cs;
            const float v_lat = -q.vx * cs + q.vz * sn;
            const float tc = clampf((std::max)(0.f, lon - rf) / (std::max)(r.speed - v_lon, .8f * M), 0.f, .9f);
            const float lat1 = lat + v_lat * tc;
            const float tight = rh + q.r + .36f * M;
            const bool close_now = fabsf(lat) < tight;
            const bool close_soon = fabsf(lat1) < tight || (lat * lat1 <= 0.f && lon + v_lon * tc > 0.f);
            if (close_now || close_soon) {
                const float g = lon - rf - q.r - .75f * M;
                if (g < 3.5f * M) stop(g);
            }
            if (r.pushing) {
                float px, pz;
                pusher_pos(r.now, px, pz);
                const float pdx = q.x - px, pdz = q.z - pz;
                const float plon = pdx * sn + pdz * cs, plat = -pdx * cs + pdz * sn;
                if (plon > 0.f && plon < 2.2f * M && fabsf(plat) < .24f * M + q.r + .28f * M)
                    stop(plon - .24f * M - q.r - .40f * M);
            }
        }
    }

    // If blocked behind pedestrians for > 3 s, pedal cyclist dismounts to push gently past
    if (k.pedals && !r.pushing && ped_blocking && worst_ped_lon < 4.5f * M && r.wait > 3.0f) {
        r.pushing = true;
        r.push_hold = 3.5f;
    }

    // 12-second deadlock escape: find another way
    if (r.wait > 12.f) {
        if (left < 8.f * M && l.nnext > 1) route(r, n, r.next);
        if (k.pedals && !r.pushing) { r.pushing = true; r.push_hold = 4.0f; }
        // Try drifting toward whichever side of the lane has more free room
        if (fabsf(r.want_swerve - r.swerve) < .1f * M)
            r.want_swerve = (fabsf(swerve_lo) > fabsf(swerve_hi)) ? swerve_lo * .8f : swerve_hi * .8f;
    }

    if (r.pushing) limit = (std::min)(limit, 1.15f * M);

    const float check = clampf((16 * M - left) / (3 * M), 0, 1) * clampf((left - 8 * M) / (3 * M), 0, 1);
    const float arm = clampf((11 * M - left) / (3 * M), 0, 1) * clampf((left - 2 * M) / (3 * M), 0, 1);
    r.now.glance = ease(r.now.glance, r.direction * check, .12f);
    r.now.arm = ease(r.now.arm, k.pedals && !r.pushing ? r.direction * arm : 0.f, .09f);
    if (l.kind != Road || (r.direction && left < 8 * M)) limit = (std::min)(limit, 3.6f * M);
    const float decel = r.pushing ? 4.5f * M : 3.2f * M;
    limit = (std::min)(limit, sqrtf(2.f * decel * free));
    r.braking = limit < r.speed - .4f * M;
    r.speed = ease(r.speed, limit, (r.speed > limit ? 4.6f : 1.45f) * M * kStep);
    const float delta = (std::min)(free, r.speed * kStep);

    // Ease swerve smoothly proportional to forward motion (no lateral teleporting when stopped!)
    const float prev_swerve = r.swerve;
    const float lat_step = r.pushing ? (std::max)(delta * .7f, .35f * M * kStep) : delta * .55f;
    const float next_swerve = ease(r.swerve, r.want_swerve, lat_step);

    int lane = r.lane;
    const float prev_at = r.at;
    const uint32_t prev_hint = r.hint;
    r.at += delta;
    if (r.at >= l.length && r.next >= 0) {
        r.lane = r.next;
        r.at -= l.length;
        r.hint = 0;
    }
    const auto p = line(r, n, next_swerve);
    Pose q = r.now;
    q.x = p.x; q.z = p.z;
    float dx = q.x - r.now.x, dz = q.z - r.now.z, travel = hypotf(dx, dz);
    float turn = travel > .05f ? clampf(turn_to(q.yaw, atan2f(dx, dz)) * .33f, -.084f, .084f) : 0.f;
    q.yaw += turn;
    road(q, r, n);

    // Final safety & non-penetration guard on candidate pose q
    const float ped_now = ped_clearance(r.now, r.profile, r.pushing, town.peds);
    const float ped_next = ped_clearance(q, r.profile, r.pushing, town.peds);
    const bool ped_ok = ped_next >= .16f * M || (ped_now < .16f * M && ped_next > ped_now + 1.f);
    const bool ground_ok = safe_ground(n, r.now.y, q.x, q.z, stalls, nstalls, rh) &&
                           safe_ground(n, r.now.y, (r.now.x + q.x) * .5f, (r.now.z + q.z) * .5f, stalls, nstalls, rh);
    bool pusher_ok = true;
    if (r.pushing) {
        float px, pz;
        pusher_pos(q, px, pz);
        pusher_ok = safe_ground(n, r.now.y, px, pz, stalls, nstalls, .24f * M);
    }
    const bool space_ok = clear_of_cars(q, r.profile, cars, .05f * M) &&
                          clear_of_parked(q, r.profile, parked, nparked, .08f * M) &&
                          clear_of_things(q, r.profile, things, .05f * M) &&
                          clear_of_riders(r, q, r.pushing, .22f * M);
    if (!ground_ok || !pusher_ok || !space_ok || !ped_ok || travel > 2 * M) {
        r.at = prev_at;
        r.lane = lane;
        r.hint = prev_hint;
        r.swerve = prev_swerve;
        r.speed = travel = turn = 0;
    } else {
        r.swerve = next_swerve;
        if (lane != r.lane) {
            route(r, n);
            r.swerve *= .7f;
        }
        r.now = q;
        if (delta < .1f) r.speed = 0;
        r.round -= travel;
        if (r.pushing) r.walked += travel / M;
    }

    auto& a = r.now;
    r.wait = r.speed < .25f * M ? r.wait + kStep : 0.f;
    a.foot = r.pushing ? 0.f : ease(a.foot, clampf(1 - r.speed / (.85f * M), 0, 1), .13f);
    a.lean = r.pushing ? ease(a.lean, -.09f, .05f)
                       : ease(a.lean, clampf(atanf(r.speed * turn * 30 / (9.81f * M)), -.38f, .38f) - .075f * a.foot, .032f);
    a.steer = ease(a.steer, clampf(atan2f(turn * 2 * k.axle, (std::max)(travel, 10.f)), -.46f, .46f), .055f);
    a.wheel += travel / (k.radius * r.scale);
    if (k.pedals && !r.braking && !r.pushing) a.crank += travel / (340 * r.scale);
    if (a.crank > 2 * kPi) { a.crank -= 2 * kPi; r.was.crank -= 2 * kPi; }
    if (a.wheel > 2 * kPi) { a.wheel -= 2 * kPi; r.was.wheel -= 2 * kPi; }
    road(a, r, n);
}
} // namespace

void clear() { town = Fleet{}; }

void mark_crossings(Net& n) {
    for (const auto& r : town.riders) {
        if (r.lane < 0 || r.pushing || r.speed < .5f * M) continue;
        float rf, rr, rh;
        box_of(r.profile, rf, rr, rh);
        const float left = n.lanes[r.lane].length - r.at;
        const auto mark_lane = [&](int li, float base_d) {
            if (li < 0) return;
            const auto& ln = n.lanes[li];
            for (int j = 0; j < ln.ncross; ++j) {
                const auto ci = n.cover_of[ln.cross + j];
                const auto& cover = n.covers[ci];
                const float d0 = base_d + cover.s0 - rf;
                if (d0 <= 0.f || d0 > 35.f * M) continue;
                const float eta = d0 / (std::max)(r.speed, 1.5f * M);
                auto& x = n.cross[n.cover_cross[ci]];
                float& come = x.come[cover.c0 + cover.c1 > 0 ? 0 : 1];
                come = (std::min)(come, eta);
            }
        };
        mark_lane(r.lane, -r.at);
        if (r.next >= 0 && left < 22.f * M) mark_lane(r.next, left);
    }
}

const std::vector<Machine>& machines() { return town.machines; }
const std::vector<Event>& events() { return town.events; }

void step(Net& n, const Traffic& cars, const Scene& s, std::vector<Obstacle>& things,
          const walkers::Walkers* folk, const walkers::Scene::Parked* parked, int nparked,
          const walkers::Scene::Box* stalls, int nstalls) {
    town.machines.clear();
    town.events.clear();
    if (!town.types) {
        while (town.types < 16 && city::two_kind(town.types, town.kinds[town.types])) ++town.types;
        if (!town.types) return;
    }
    if (town.peds.capacity() < 64) town.peds.reserve(64);
    if (town.machines.capacity() < Count) town.machines.reserve(Count);
    if (town.events.capacity() < 16) town.events.reserve(16);
    if (sq(town.x - s.ex) + sq(town.z - s.ez) > sq(10 * kBlock)) {
        if (sq(town.x - s.ex) + sq(town.z - s.ez) > sq(85 * kBlock)) {
            town.ticks = 0;
            for (auto& r : town.riders) r.lane = -1;
        }
        if (town.roads.capacity() < n.lanes.n) town.roads.reserve(n.lanes.n);
        town.x = s.ex; town.z = s.ez;
        town.roads.clear();
        for (uint32_t i = 0; i < n.lanes.n; ++i) {
            const auto& l = n.lanes[i];
            if (l.kind != Road || !l.nnext || !on_left(l) || l.length < 18 * M) continue;
            const auto& p = n.points[l.first + l.count / 2];
            if (sq(p.x - s.ex) + sq(p.z - s.ez) < sq(74 * kBlock)) town.roads.push_back(uint16_t(i));
        }
    }
    ++town.ticks;
    const bool work = s.day >= 1 && s.day <= 5;
    const bool rush = work && ((s.hour >= 7 && s.hour < 9.5f) || (s.hour >= 16.5f && s.hour < 18.5f));
    const bool night = s.hour < 6 || s.hour >= 21.5f;
    const int want = int((night ? 4 : rush ? 22 : work ? 16 : 12) * (1 - .54f * s.rain) * (1 - .7f * s.snow) + .5f);
    int attempts = town.ticks <= 45 ? 12 : 3;
    for (int i = 0; i < Count; ++i) {
        auto& r = town.riders[i];
        if (r.lane >= 0 && (distance(r.now, s.ex, s.ez) > sq(92 * kBlock) ||
            ((i >= want || r.wait > 18.f || r.next < 0) && hidden(s, r.now)))) r.lane = -1;
        const Job job = i == 0 && s.hour >= 7 && s.hour < 10 && s.day != 0 ? Mail :
                        i == 1 && ((s.hour >= 11.5f && s.hour < 14) || (s.hour >= 17 && s.hour < 21.5f)) ? Meals :
                        i == 2 && (s.day % 2 || night) ? Biker : !night && (i == 5 || i == 12) ? Retired : rush && i % 3 ? Worker : Local;
        if (r.lane >= 0 && r.job != job && hidden(s, r.now)) r.lane = -1;
        if (r.lane < 0 && i < want) {
            while (attempts > 0 && r.lane < 0) {
                --attempts;
                join(r, job, n, s, cars, things, folk, parked, nparked, stalls, nstalls);
            }
        }
        if (r.lane < 0) continue;
        move(r, n, cars, things, folk, parked, nparked, stalls, nstalls);
        const auto& a = r.now;
        float rf, rr, rh;
        box_of(r.profile, rf, rr, rh);
        Obstacle o = {};
        o.x = a.x; o.z = a.z; o.yaw = a.yaw; o.vx = (a.x - r.was.x) * 30; o.vz = (a.z - r.was.z) * 30;
        o.half = r.pushing ? .78f * M : .58f * M;
        o.rear = o.front = (std::max)(rf, 1.15f * M);
        o.person = Rider; o.id = 0xec000000u + uint32_t(i);
        things.push_back(o);
        Machine m = {};
        m.x = a.x; m.y = a.y; m.z = a.z; m.yaw = a.yaw; m.vx = o.vx; m.vz = o.vz;
        m.front = rf; m.rear = rr; m.half = rh;
        m.id = r.id;
        m.kind = r.pushing ? uint8_t(2) : (r.profile == 1 || r.profile == 2 ? uint8_t(1) : uint8_t(0));
        m.bell = r.bell_on > 0.f;
        town.machines.push_back(m);
    }
}

void show(std::vector<Picture>& list, std::vector<city::Person>& people, bool dark) {
    list.clear();
    for (const auto& r : town.riders) {
        if (r.lane < 0 || people.size() >= city::kPeople) continue;
        const auto& a = r.now;
        const auto& b = r.was;
        city::Person p = {};
        p.look = r.look; p.wears = r.wears;
        if (r.pushing) {
            const uint8_t act = r.speed > .12f * M ? uint8_t(city::ActWalk) : uint8_t(city::ActStand);
            p.before = act;
            auto walking = [&](city::PersonState& o, const Pose& q, float walked, float age) {
                float px, pz;
                pusher_pos(q, px, pz);
                o.p[0] = px; o.p[1] = q.y; o.p[2] = pz;
                o.yaw = q.yaw; o.act = act; o.walked = walked; o.since = age + 5;
            };
            walking(p.was, b, r.was_walked, r.age - kStep);
            walking(p.now, a, r.walked, r.age);
        } else {
            p.before = city::ActChairStill;
            auto seated = [&](city::PersonState& o, const Pose& q, float age) {
                o.p[0] = q.x; o.p[1] = q.y; o.p[2] = q.z;
                o.yaw = q.yaw; o.act = p.before; o.since = age + 5;
                o.motion[0] = town.kinds[r.kind].helmet ? -1.f : 0.f;
                o.motion[1] = q.crank; o.motion[2] = -r.scale; o.motion[3] = float(-2 - r.profile);
                o.injury[0] = q.pitch; o.injury[1] = q.lean; o.injury[2] = q.steer; o.injury[3] = q.foot;
                o.rides[0] = q.arm; o.rides[1] = q.glance;
            };
            seated(p.was, b, r.age - kStep);
            seated(p.now, a, r.age);
        }
        people.push_back(p);
        Picture pic{};
        pic.kind = r.kind; pic.seed = r.seed; pic.tint = r.tint;
        auto& d = pic.bike;
        d.p0[0] = b.x + X; d.p0[1] = 2560 - b.y; d.p0[2] = b.z + Z;
        d.p[0] = a.x + X; d.p[1] = 2560 - a.y; d.p[2] = a.z + Z;
        d.yaw0 = b.yaw; d.yaw = a.yaw; d.pitch0 = b.pitch; d.pitch = a.pitch; d.roll0 = b.lean; d.roll = a.lean;
        d.steer0 = b.steer; d.steer = a.steer; d.stand0 = d.stand = 0; d.scale = r.scale;
        d.front0 = d.rear0 = b.wheel; d.front = d.rear = a.wheel; d.crank0 = b.crank; d.crank = a.crank;
        d.helmet = !r.pushing && town.kinds[r.kind].helmet;
        d.courier = r.job == Meals;
        d.foot0 = b.foot; d.foot = a.foot; d.glance0 = b.glance; d.glance = a.glance;
        d.flags = dark ? 1u : 0u;
        if (!town.kinds[r.kind].pedals) {
            if (r.braking || a.foot > .2f) d.flags |= 2;
            if (r.direction && fabsf(a.glance) > .1f && town.ticks % 24 < 12) d.flags |= r.direction > 0 ? 8 : 4;
        }
        list.push_back(pic);
    }
}

void draw(const std::vector<Picture>& list, std::vector<city::Moving>& out, float f) {
    for (const auto& p : list) city::two_draw(out, p.bike, p.kind, p.tint, p.seed, f);
}
} }
